#include "gitrepositorymanager.h"

#include "gitservice.h"
#include "platformutils.h"

#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QTimer>
#include <QSaveFile>
#include <QSet>

namespace {

QString remoteUrlConfigKey(const QString &remoteName)
{
    // Git 2.7.4 已支持通过配置键读取远端 URL。统一采用这条历史稳定接口，
    // 可减少不同 Git 版本在 remote 子命令能力上的差异。
    return QStringLiteral("remote.%1.url").arg(remoteName);
}

QString outputText(const QByteArray &data)
{
    return QString::fromUtf8(data).trimmed();
}

bool isSshAuthenticationFailure(const QString &message)
{
    return message.contains(QStringLiteral("Permission denied"), Qt::CaseInsensitive)
            || message.contains(QStringLiteral("Authentication failed"), Qt::CaseInsensitive)
            || message.contains(QStringLiteral("publickey,password"), Qt::CaseInsensitive)
            || message.contains(QStringLiteral("Load key"), Qt::CaseInsensitive)
            || message.contains(QStringLiteral("no such identity"), Qt::CaseInsensitive);
}

bool parseTerminalCommand(const QString &commandLine,
                          QStringList *arguments,
                          QString *errorMessage)
{
    QStringList tokens;
    QString currentToken;
    QChar activeQuote;
    bool tokenStarted = false;

    // 只实现 Git 参数需要的引号和反斜杠规则，不解释管道、重定向、&& 等
    // Shell 语法。解析结果会直接交给 QProcess::setArguments()。
    for (int index = 0; index < commandLine.size(); ++index) {
        const QChar character = commandLine.at(index);
        if (!activeQuote.isNull()) {
            if (character == activeQuote) {
                activeQuote = QChar();
                tokenStarted = true;
                continue;
            }
            if (activeQuote == QLatin1Char('"')
                    && character == QLatin1Char('\\')
                    && index + 1 < commandLine.size()) {
                const QChar next = commandLine.at(index + 1);
                if (next == QLatin1Char('"') || next == QLatin1Char('\\')) {
                    currentToken.append(next);
                    ++index;
                    tokenStarted = true;
                    continue;
                }
            }
            currentToken.append(character);
            tokenStarted = true;
            continue;
        }

        if (character.isSpace()) {
            if (tokenStarted) {
                tokens.append(currentToken);
                currentToken.clear();
                tokenStarted = false;
            }
            continue;
        }
        if (character == QLatin1Char('"') || character == QLatin1Char('\'')) {
            activeQuote = character;
            tokenStarted = true;
            continue;
        }
        if (character == QLatin1Char('\\') && index + 1 < commandLine.size()) {
            const QChar next = commandLine.at(index + 1);
            if (next.isSpace() || next == QLatin1Char('"') || next == QLatin1Char('\'')) {
                currentToken.append(next);
                ++index;
                tokenStarted = true;
                continue;
            }
        }
        currentToken.append(character);
        tokenStarted = true;
    }

    if (!activeQuote.isNull()) {
        *errorMessage = QStringLiteral("命令中的引号没有闭合。");
        return false;
    }
    if (tokenStarted) {
        tokens.append(currentToken);
    }
    if (tokens.isEmpty()) {
        *errorMessage = QStringLiteral("请输入 Git 命令。");
        return false;
    }

    // 用户既可以输入完整的“git status”，也可以直接输入“status”。
    const QString executableName = QFileInfo(tokens.constFirst()).fileName();
    if (executableName.compare(QStringLiteral("git"), Qt::CaseInsensitive) == 0
            || executableName.compare(QStringLiteral("git.exe"), Qt::CaseInsensitive) == 0) {
        tokens.removeFirst();
    }
    *arguments = tokens;
    return true;
}

bool isConflictCode(const QByteArray &xy)
{
    static const QSet<QByteArray> conflicts = QSet<QByteArray>()
            << QByteArray("DD") << QByteArray("AU") << QByteArray("UD")
            << QByteArray("UA") << QByteArray("DU") << QByteArray("AA")
            << QByteArray("UU");
    return conflicts.contains(xy);
}

bool isRenameOrCopyCode(char code)
{
    return code == 'R' || code == 'C';
}

bool isChangedCode(char code)
{
    // porcelain v1 使用空格表示该侧没有变化。问号和感叹号分别属于
    // 未跟踪/忽略记录，已在进入普通状态分支前单独处理。
    return code != ' ' && code != '?' && code != '!';
}

QString parsePorcelainV1Branch(const QByteArray &record)
{
    QByteArray summary = record.mid(3);
    const QByteArray noCommitsPrefix("No commits yet on ");
    const QByteArray initialCommitPrefix("Initial commit on ");

    // 新旧 Git 对空仓库使用过两种提示文字，统一只保留真实分支名。
    if (summary.startsWith(noCommitsPrefix)) {
        summary = summary.mid(noCommitsPrefix.size());
    } else if (summary.startsWith(initialCommitPrefix)) {
        summary = summary.mid(initialCommitPrefix.size());
    } else if (summary.startsWith("HEAD (")) {
        return QStringLiteral("HEAD（分离）");
    }

    // 已配置 upstream 时格式为 branch...upstream [ahead N, behind M]。
    // porcelain v1 的分支名不能包含空格或连续两个点，因此可安全截断。
    const int upstreamSeparator = summary.indexOf("...");
    if (upstreamSeparator >= 0) {
        summary.truncate(upstreamSeparator);
    }
    const int detailSeparator = summary.indexOf(' ');
    if (detailSeparator >= 0) {
        summary.truncate(detailSeparator);
    }
    return QString::fromUtf8(summary).trimmed();
}

bool validateRepositoryTarget(const QString &targetPath, QString *errorMessage)
{
    const QFileInfo targetInfo(targetPath);
    if (targetInfo.fileName().isEmpty()) {
        *errorMessage = QStringLiteral("目标仓库路径无效。");
        return false;
    }

    if (!targetInfo.exists() || !targetInfo.isDir() || targetInfo.isSymLink()) {
        *errorMessage = QStringLiteral("请选择一个存在的本地工程文件夹。");
        return false;
    }

    const QFileInfo gitMetadata(QDir(targetPath).filePath(QStringLiteral(".git")));
    if (gitMetadata.exists() || gitMetadata.isSymLink()) {
        *errorMessage = QStringLiteral("所选目录已经包含 .git，请使用“打开仓库”。");
        return false;
    }
    return true;
}

bool writeInitialReadme(const QString &targetPath, QString *errorMessage)
{
    const QString readmePath = QDir(targetPath).filePath(QStringLiteral("README.md"));
    const QFileInfo readmeInfo(readmePath);
    if (readmeInfo.exists() || readmeInfo.isSymLink()) {
        // 初始化已有工程时保留原 README，不覆盖用户文件。
        return true;
    }

    QSaveFile file(readmePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
        *errorMessage = file.errorString();
        return false;
    }

    const QString repositoryName = QFileInfo(targetPath).fileName();
    const QByteArray content = QStringLiteral("# %1\n").arg(repositoryName).toUtf8();
    if (file.write(content) != content.size() || !file.commit()) {
        *errorMessage = file.errorString();
        return false;
    }
    return true;
}

} // namespace

GitRepositoryManager::GitRepositoryManager(QObject *parent)
    : QObject(parent),
      m_gitService(new GitService(this)),
      m_historySkip(0),
      m_fsWatcher(new QFileSystemWatcher(this)),
      m_debounceTimer(new QTimer(this)),
      m_busy(false)
{
    // 状态、分支和历史刷新可以并发执行。每条命令都在 pending 表中保存类型和上下文，
    // 完成信号到达时再按 requestId 分派到对应解析分支。
    qRegisterMetaType<QList<GitFileStatus> >("QList<GitFileStatus>");
    qRegisterMetaType<QList<CommitInfo> >("QList<CommitInfo>");
    qRegisterMetaType<QList<CommitFileChange> >("QList<CommitFileChange>");

    connect(m_gitService,
            &GitService::commandFinished,
            this,
            [this](int requestId,
                   const QString &,
                   int exitCode,
                   const QByteArray &standardOutput,
                   const QByteArray &standardError,
                   bool truncated) {
        if (!m_pendingRequests.contains(requestId)) {
            return;
        }

        const PendingRequest request = m_pendingRequests.take(requestId);
        const QString errorMessage = outputText(standardError).isEmpty()
                ? outputText(standardOutput)
                : outputText(standardError);

        if (exitCode != 0) {
            if (request.type == RequestType::ConfigureRemoteCheck) {
                // config --get 返回非零表示该远端 URL 尚不存在，这是配置流程的正常分支。
                // 直接创建远端，不把探测失败暴露为用户错误。
                PendingRequest saveRequest = request;
                saveRequest.type = RequestType::ConfigureRemoteSave;
                runRequest(m_repositoryPath,
                           QStringList() << QStringLiteral("remote")
                                         << QStringLiteral("add")
                                         << request.value
                                         << request.secondaryValue,
                           saveRequest,
                           30000);
                updateBusyState();
                return;
            }
            // 手动终端命令的标准错误和退出码已经显示在终端中，不再弹出模态
            // 错误框打断连续输入。GUI 按钮触发的业务命令仍保留原错误提示。
            if (request.type == RequestType::TerminalCommand) {
                updateBusyState();
                return;
            }
            // 空仓库执行 git log 会返回非零，这属于正常状态，不应打断用户操作。
            if (request.type == RequestType::History
                    && (errorMessage.contains(QStringLiteral("does not have any commits"),
                                              Qt::CaseInsensitive)
                        || errorMessage.contains(QStringLiteral("bad default revision"),
                                                 Qt::CaseInsensitive)
                        || errorMessage.contains(QStringLiteral("unknown revision"),
                                                 Qt::CaseInsensitive))) {
                m_historySkip = 0;
                emit commitsUpdated(QList<CommitInfo>(), request.append, false);
                updateBusyState();
                return;
            }
            if (request.type == RequestType::Clone
                    && isSshAuthenticationFailure(errorMessage)) {
                // 认证错误交给主窗口打开专用对话框；不再先弹通用错误框。
                // secondaryValue/tertiaryValue 分别保存原 URL 和上次选择的私钥。
                emit sshAuthenticationRequired(request.secondaryValue,
                                               request.value,
                                               errorMessage,
                                               request.tertiaryValue);
                updateBusyState();
                return;
            }
            if (request.type == RequestType::FetchRemoteBranches) {
                // 获取远程分支失败时发送错误信号，让 UI 显示提示。
                emit fetchRemoteBranchesFailed(errorMessage.isEmpty()
                        ? QStringLiteral("无法获取远程分支，请检查仓库地址是否正确。")
                        : errorMessage);
                updateBusyState();
                return;
            }
            if (request.type == RequestType::CommitFiles) {
                const QString message = errorMessage.isEmpty()
                        ? QStringLiteral("无法读取该提交的文件变更。")
                        : errorMessage;
                emit commitFilesFailed(request.value, message);
                emit operationError(request.operation, message);
                updateBusyState();
                return;
            }
            if (request.type == RequestType::OpenRepository) {
                m_repositoryPath.clear();
                m_currentBranch.clear();
                clearFileWatcher();
                emit repositoryCleared();
            }
            emit operationError(request.operation,
                                errorMessage.isEmpty()
                                ? QStringLiteral("Git 命令执行失败，退出码：%1").arg(exitCode)
                                : errorMessage);
            updateBusyState();
            return;
        }

        switch (request.type) {
        case RequestType::GitVersion:
            emit gitVersionReady(outputText(standardOutput));
            break;
        case RequestType::OpenRepository:
            m_repositoryPath = PlatformUtils::normalizedPath(outputText(standardOutput));
            emit repositoryOpened(m_repositoryPath);
            refresh();
            setupFileWatcher(m_repositoryPath);
            break;
        case RequestType::Status: {
            // status 输出是机器可读的 NUL 分隔格式，解析后再交给树模型。
            QString branch;
            const QList<GitFileStatus> statuses = parseStatus(standardOutput, &branch);
            if (!branch.isEmpty()) {
                m_currentBranch = branch;
            }
            emit statusUpdated(statuses, m_currentBranch);
            break;
        }
        case RequestType::Branches: {
            QString currentBranch;
            const QStringList branches = parseBranches(standardOutput, &currentBranch);
            if (!currentBranch.isEmpty()) {
                m_currentBranch = currentBranch;
            }
            emit branchesUpdated(branches, m_currentBranch);
            break;
        }
        case RequestType::History: {
            // 历史分页只把当前批次交给模型，跳过数量按实际解析成功的提交递增。
            const QList<CommitInfo> commits = parseHistory(standardOutput);
            m_historySkip = request.append ? m_historySkip + commits.size() : commits.size();
            emit commitsUpdated(commits, request.append, commits.size() == 100);
            break;
        }
        case RequestType::Diff:
            emit diffReady(request.value,
                           QString::fromUtf8(standardOutput),
                           truncated);
            break;
        case RequestType::CommitDetails:
            emit commitDetailsReady(request.value,
                                    QString::fromUtf8(standardOutput),
                                    truncated);
            break;
        case RequestType::CommitFiles:
            if (truncated) {
                const QString message = QStringLiteral(
                            "该提交的文件清单超过 64 MB，为避免展示不完整数据已停止加载。");
                emit commitFilesFailed(request.value, message);
                emit operationError(request.operation, message);
            } else {
                emit commitFilesReady(request.value, parseCommitFiles(standardOutput));
            }
            break;
        case RequestType::CommitFileDiff:
            emit commitFileDiffReady(request.value,
                                     request.secondaryValue,
                                     request.tertiaryValue,
                                     QString::fromUtf8(standardOutput),
                                     truncated);
            break;
        case RequestType::MutatingOperation:
            emit operationSucceeded(request.operation, request.value);
            refresh();
            break;
        case RequestType::TerminalCommand:
            // 无法可靠地仅凭子命令判断它是否修改了索引、分支或工作区。
            // 成功后统一刷新，可确保界面状态与用户手动执行的 Git 结果一致。
            if (hasRepository()) {
                refresh();
            }
            break;
        case RequestType::ConfigureRemoteCheck: {
            // 同名远端已经存在时显式更新 URL；用户在确认对话框中已经看到该行为说明。
            PendingRequest saveRequest = request;
            saveRequest.type = RequestType::ConfigureRemoteSave;
            runRequest(m_repositoryPath,
                       QStringList() << QStringLiteral("remote")
                                     << QStringLiteral("set-url")
                                     << request.value
                                     << request.secondaryValue,
                       saveRequest,
                       30000);
            break;
        }
        case RequestType::ConfigureRemoteSave: {
            if (request.remoteFollowUp == RemoteFollowUp::None) {
                // 主动新增远端只保存配置，不替用户上传任何提交。
                emit operationSucceeded(
                            QStringLiteral("新增远端仓库"),
                            QStringLiteral("已保存远端“%1”：%2")
                            .arg(request.value, request.secondaryValue));
                break;
            }

            PendingRequest followUpRequest;
            followUpRequest.type = RequestType::MutatingOperation;
            if (request.remoteFollowUp == RemoteFollowUp::Push) {
                // Push 在写入远端后建立当前分支的 upstream。
                followUpRequest.operation = QStringLiteral("Push");
                followUpRequest.value = QStringLiteral("已设置推送远端“%1”并完成推送。")
                        .arg(request.value);
                runRequest(m_repositoryPath,
                           QStringList() << QStringLiteral("push")
                                         << QStringLiteral("--set-upstream")
                                         << request.value
                                         << request.tertiaryValue,
                           followUpRequest,
                           180000);
            } else {
                // Pull 明确指定来源远端和分支，并使用 Git 2.7.4 已支持的 --ff-only，
                // 防止工具在用户不知情时自动创建合并提交。
                followUpRequest.operation = QStringLiteral("Pull");
                followUpRequest.value = QStringLiteral("已从“%1/%2”拉取完成。")
                        .arg(request.value, request.tertiaryValue);
                runRequest(m_repositoryPath,
                           QStringList() << QStringLiteral("pull")
                                         << QStringLiteral("--ff-only")
                                         << request.value
                                         << request.tertiaryValue,
                           followUpRequest,
                           180000);
            }
            break;
        }
        case RequestType::CreateValidateBranch: {
            // 分支校验完成后再次检查目录，避免异步等待期间覆盖新出现的数据。
            QString validationError;
            if (!validateRepositoryTarget(request.value, &validationError)) {
                emit operationError(request.operation, validationError);
                break;
            }

            PendingRequest initializeRequest = request;
            initializeRequest.type = RequestType::CreateInitialize;
            runRequest(request.value,
                       QStringList() << QStringLiteral("init"),
                       initializeRequest,
                       60000);
            break;
        }
        case RequestType::CreateInitialize: {
            PendingRequest branchRequest = request;
            branchRequest.type = RequestType::CreateSetBranch;
            runRequest(request.value,
                       QStringList() << QStringLiteral("symbolic-ref")
                                     << QStringLiteral("HEAD")
                                     << QStringLiteral("refs/heads/%1")
                                        .arg(request.secondaryValue),
                       branchRequest,
                       30000);
            break;
        }
        case RequestType::CreateSetBranch: {
            QString readmeError;
            const bool readmeCreated = !request.flag
                    || writeInitialReadme(request.value, &readmeError);

            m_repositoryPath = request.value;
            m_currentBranch = request.secondaryValue;
            m_historySkip = 0;
            emit repositoryOpened(m_repositoryPath);

            if (readmeCreated) {
                emit operationSucceeded(request.operation,
                                        QStringLiteral("仓库已创建：%1").arg(m_repositoryPath));
            } else {
                emit operationError(request.operation,
                                    QStringLiteral("仓库已创建，但 README.md 写入失败：%1")
                                    .arg(readmeError));
            }
            refresh();
            break;
        }
        case RequestType::Clone:
            emit cloneCompleted(request.value);
            emit operationSucceeded(request.operation, QStringLiteral("仓库克隆完成。"));
            break;
        case RequestType::FetchRemoteBranches: {
            const QStringList branches = parseRemoteBranches(standardOutput);
            emit remoteBranchesReady(branches);
            break;
        }
        }

        updateBusyState();
    });
}

QString GitRepositoryManager::repositoryPath() const
{
    return m_repositoryPath;
}

QString GitRepositoryManager::currentBranch() const
{
    return m_currentBranch;
}

bool GitRepositoryManager::hasRepository() const
{
    return !m_repositoryPath.isEmpty();
}

void GitRepositoryManager::checkGitVersion()
{
    PendingRequest request;
    request.type = RequestType::GitVersion;
    request.operation = QStringLiteral("检查 Git");
    runRequest(QString(), QStringList() << QStringLiteral("--version"), request, 10000);
}

void GitRepositoryManager::openRepository(const QString &path)
{
    if (path.isEmpty()) {
        return;
    }

    PendingRequest request;
    request.type = RequestType::OpenRepository;
    request.operation = QStringLiteral("打开仓库");
    runRequest(path,
               QStringList() << QStringLiteral("rev-parse") << QStringLiteral("--show-toplevel"),
               request,
               30000);
}

void GitRepositoryManager::refresh()
{
    if (!hasRepository()) {
        return;
    }
    // 三类读取互不依赖，因此并发启动可缩短刷新等待时间；各自完成后更新对应模型。
    requestStatus();
    requestBranches();
    requestHistory(false);
}

void GitRepositoryManager::loadMoreHistory()
{
    if (hasRepository()) {
        requestHistory(true);
    }
}

void GitRepositoryManager::stageFile(const GitFileStatus &status)
{
    runMutation(QStringList() << QStringLiteral("add") << QStringLiteral("--") << status.path,
                QStringLiteral("暂存文件"),
                QStringLiteral("已暂存：%1").arg(status.path));
}

void GitRepositoryManager::unstageFile(const GitFileStatus &status)
{
    runMutation(QStringList() << QStringLiteral("reset") << QStringLiteral("HEAD")
                              << QStringLiteral("--") << status.path,
                QStringLiteral("取消暂存"),
                QStringLiteral("已取消暂存：%1").arg(status.path));
}

void GitRepositoryManager::stageAll()
{
    runMutation(QStringList() << QStringLiteral("add") << QStringLiteral("-A"),
                QStringLiteral("全部暂存"),
                QStringLiteral("已暂存全部更改。"));
}

void GitRepositoryManager::unstageAll()
{
    runMutation(QStringList() << QStringLiteral("reset"),
                QStringLiteral("全部取消暂存"),
                QStringLiteral("已取消全部暂存。"));
}

void GitRepositoryManager::discardFile(const GitFileStatus &status)
{
    QStringList arguments;
    if (status.category == FileCategory::Untracked) {
        arguments << QStringLiteral("clean") << QStringLiteral("-f")
                  << QStringLiteral("--") << status.path;
    } else if (status.category == FileCategory::Staged) {
        arguments << QStringLiteral("checkout") << QStringLiteral("HEAD")
                  << QStringLiteral("--") << status.path;
    } else {
        arguments << QStringLiteral("checkout") << QStringLiteral("--") << status.path;
    }
    runMutation(arguments,
                QStringLiteral("丢弃更改"),
                QStringLiteral("已丢弃：%1").arg(status.path));
}

void GitRepositoryManager::commit(const QString &message)
{
    runMutation(QStringList() << QStringLiteral("commit") << QStringLiteral("-m") << message,
                QStringLiteral("提交"),
                QStringLiteral("提交成功。"));
}

void GitRepositoryManager::amendCommit(const QString &message)
{
    QStringList arguments;
    arguments << QStringLiteral("commit") << QStringLiteral("--amend");
    const QString normalizedMessage = message.trimmed();
    if (normalizedMessage.isEmpty()) {
        // 没有输入新消息时沿用上一次提交信息，避免 Git 在无终端环境中启动编辑器。
        arguments << QStringLiteral("--no-edit");
    } else {
        arguments << QStringLiteral("-m") << normalizedMessage;
    }
    runMutation(arguments,
                QStringLiteral("修改提交"),
                QStringLiteral("已修改最近一次提交。"));
}

void GitRepositoryManager::requestDiff(const GitFileStatus &status)
{
    if (!hasRepository()) {
        return;
    }
    PendingRequest request;
    request.type = RequestType::Diff;
    request.operation = QStringLiteral("查看差异");
    request.value = QStringLiteral("差异 - %1").arg(status.path);

    QStringList arguments;
    arguments << QStringLiteral("diff") << QStringLiteral("--no-ext-diff")
              << QStringLiteral("--unified=3");
    if (status.category == FileCategory::Staged) {
        arguments << QStringLiteral("--cached");
    }
    arguments << QStringLiteral("--") << status.path;
    runRequest(m_repositoryPath, arguments, request, 60000, 8 * 1024 * 1024);
}

void GitRepositoryManager::requestCommitDetails(const QString &hash)
{
    if (!hasRepository() || hash.isEmpty()) {
        return;
    }
    PendingRequest request;
    request.type = RequestType::CommitDetails;
    request.operation = QStringLiteral("查看提交");
    request.value = QStringLiteral("提交 - %1").arg(hash.left(8));
    runRequest(m_repositoryPath,
               QStringList() << QStringLiteral("show") << QStringLiteral("--stat")
                             << QStringLiteral("--patch") << QStringLiteral("--no-ext-diff")
                             << hash,
               request,
               60000,
               8 * 1024 * 1024);
}

void GitRepositoryManager::requestCommitFiles(const QString &hash,
                                              const QString &parentHash)
{
    if (!hasRepository() || hash.isEmpty()) {
        return;
    }

    PendingRequest request;
    request.type = RequestType::CommitFiles;
    request.operation = QStringLiteral("读取提交变更");
    request.value = hash;

    QStringList arguments;
    if (parentHash.isEmpty()) {
        // 根提交没有父节点，diff-tree --root 会把整棵初始树按新增文件返回。
        arguments << QStringLiteral("diff-tree") << QStringLiteral("--root")
                  << QStringLiteral("--no-commit-id") << QStringLiteral("--name-status")
                  << QStringLiteral("-r") << QStringLiteral("-z")
                  << QStringLiteral("-M") << QStringLiteral("-C") << hash;
    } else {
        // 合并提交统一与第一父提交比较，这与用户查看一条主线提交时的预期一致，
        // 也避免 -m 对每个父提交重复列出同一文件。
        arguments << QStringLiteral("diff") << QStringLiteral("--name-status")
                  << QStringLiteral("-z") << QStringLiteral("-M")
                  << QStringLiteral("-C") << parentHash << hash
                  << QStringLiteral("--");
    }
    const int requestId = runRequest(m_repositoryPath,
                                     arguments,
                                     request,
                                     60000,
                                     64 * 1024 * 1024);
    if (requestId < 0) {
        // runRequest 已显示启动错误；额外信号用于让提交树退出“正在读取”状态。
        emit commitFilesFailed(hash, QStringLiteral("Git 命令无法启动。"));
    }
}

void GitRepositoryManager::requestCommitFileDiff(const QString &hash,
                                                 const QString &parentHash,
                                                 const CommitFileChange &change)
{
    if (!hasRepository() || hash.isEmpty() || change.path.isEmpty()) {
        return;
    }

    const QString oldPath = change.originalPath.isEmpty()
            ? change.path : change.originalPath;
    PendingRequest request;
    request.type = RequestType::CommitFileDiff;
    request.operation = QStringLiteral("查看提交文件差异");
    request.value = QStringLiteral("%1 - %2").arg(change.path, hash.left(8));
    request.secondaryValue = parentHash.isEmpty()
            || change.status == QLatin1Char('A')
            ? QStringLiteral("%1  （新增前为空）").arg(oldPath)
            : QStringLiteral("%1  (%2)").arg(oldPath, parentHash.left(8));
    request.tertiaryValue = change.status == QLatin1Char('D')
            ? QStringLiteral("%1  （已删除）").arg(change.path)
            : QStringLiteral("%1  (%2)").arg(change.path, hash.left(8));

    QStringList arguments;
    if (parentHash.isEmpty()) {
        arguments << QStringLiteral("show") << QStringLiteral("--format=")
                  << QStringLiteral("--no-color") << QStringLiteral("--no-ext-diff")
                  << QStringLiteral("--unified=3") << QStringLiteral("-M")
                  << QStringLiteral("-C") << hash << QStringLiteral("--")
                  << change.path;
    } else {
        arguments << QStringLiteral("diff") << QStringLiteral("--no-color")
                  << QStringLiteral("--no-ext-diff") << QStringLiteral("--unified=3")
                  << QStringLiteral("-M") << QStringLiteral("-C")
                  << parentHash << hash << QStringLiteral("--") << oldPath;
        if (change.path != oldPath) {
            arguments << change.path;
        }
    }
    runRequest(m_repositoryPath, arguments, request, 60000, 16 * 1024 * 1024);
}

void GitRepositoryManager::fetchAll()
{
    runMutation(QStringList() << QStringLiteral("fetch") << QStringLiteral("--all")
                              << QStringLiteral("--prune"),
                QStringLiteral("Fetch"),
                QStringLiteral("远程信息已更新。"),
                180000);
}

void GitRepositoryManager::pullCurrent()
{
    runMutation(QStringList() << QStringLiteral("pull") << QStringLiteral("--ff-only"),
                QStringLiteral("Pull"),
                QStringLiteral("拉取完成。"),
                180000);
}

void GitRepositoryManager::pushCurrent()
{
    runMutation(QStringList() << QStringLiteral("push"),
                QStringLiteral("Push"),
                QStringLiteral("推送完成。"),
                180000);
}

void GitRepositoryManager::configureRemote(const QString &remoteName,
                                           const QString &remoteUrl)
{
    configureRemoteInternal(remoteName, remoteUrl, RemoteFollowUp::None);
}

void GitRepositoryManager::configurePushRemoteAndPush(const QString &remoteName,
                                                      const QString &remoteUrl)
{
    configureRemoteInternal(remoteName, remoteUrl, RemoteFollowUp::Push);
}

void GitRepositoryManager::configureFetchRemoteAndFetch(const QString &remoteName,
                                                        const QString &remoteUrl,
                                                        const QString &remoteBranch)
{
    configureRemoteInternal(remoteName,
                            remoteUrl,
                            RemoteFollowUp::Fetch,
                            remoteBranch);
}

void GitRepositoryManager::configurePullRemoteAndPull(const QString &remoteName,
                                                      const QString &remoteUrl,
                                                      const QString &remoteBranch)
{
    configureRemoteInternal(remoteName,
                            remoteUrl,
                            RemoteFollowUp::Pull,
                            remoteBranch);
}

void GitRepositoryManager::configureRemoteInternal(const QString &remoteName,
                                                    const QString &remoteUrl,
                                                    RemoteFollowUp followUp,
                                                    const QString &remoteBranch)
{
    QString operation = QStringLiteral("新增远端仓库");
    if (followUp == RemoteFollowUp::Fetch) {
        operation = QStringLiteral("设置获取远端");
    } else if (followUp == RemoteFollowUp::Push) {
        operation = QStringLiteral("设置推送远端");
    } else if (followUp == RemoteFollowUp::Pull) {
        operation = QStringLiteral("设置拉取远端");
    }
    if (!hasRepository()) {
        emit operationError(operation, QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }

    const QString normalizedName = remoteName.trimmed();
    const QString normalizedUrl = remoteUrl.trimmed();
    if (normalizedName.isEmpty() || normalizedUrl.isEmpty()) {
        emit operationError(operation, QStringLiteral("远端名称和远端地址不能为空。"));
        return;
    }

    const QString branch = m_currentBranch.trimmed();
    if (followUp != RemoteFollowUp::None
            && (branch.isEmpty() || branch.startsWith(QStringLiteral("HEAD")))) {
        emit operationError(operation,
                            QStringLiteral("当前未处于有效的本地分支，请先切换到一个分支。"));
        return;
    }

    const QString normalizedRemoteBranch = remoteBranch.trimmed();
    const bool needsRemoteBranch = followUp == RemoteFollowUp::Fetch
            || followUp == RemoteFollowUp::Pull;
    if (needsRemoteBranch && normalizedRemoteBranch.isEmpty()) {
        emit operationError(operation, QStringLiteral("远端分支不能为空。"));
        return;
    }

    PendingRequest request;
    request.type = RequestType::ConfigureRemoteCheck;
    request.operation = operation;
    request.value = normalizedName;
    request.secondaryValue = normalizedUrl;
    request.tertiaryValue = followUp == RemoteFollowUp::Pull
            ? normalizedRemoteBranch : branch;
    request.remoteFollowUp = followUp;
    runRequest(m_repositoryPath,
               QStringList() << QStringLiteral("config")
                             << QStringLiteral("--get")
                             << remoteUrlConfigKey(normalizedName),
               request,
               30000);
}

void GitRepositoryManager::createBranch(const QString &name)
{
    runMutation(QStringList() << QStringLiteral("checkout") << QStringLiteral("-b") << name,
                QStringLiteral("创建分支"),
                QStringLiteral("已创建并切换到分支：%1").arg(name));
}

void GitRepositoryManager::mergeBranch(const QString &name)
{
    const QString branch = name.trimmed();
    if (branch.isEmpty()) {
        emit operationError(QStringLiteral("合并分支"),
                            QStringLiteral("合并目标分支不能为空。"));
        return;
    }
    if (branch == m_currentBranch) {
        emit operationError(QStringLiteral("合并分支"),
                            QStringLiteral("不能将当前分支合并到自身。"));
        return;
    }

    // --no-edit 使用 Git 自动生成的合并提交信息，不启动编辑器，适合 Qt 的异步
    // QProcess 环境；发生冲突时保留 Git 的冲突状态，交给用户处理或手动 abort。
    runMutation(QStringList() << QStringLiteral("merge") << QStringLiteral("--no-edit")
                              << branch,
                QStringLiteral("合并分支"),
                QStringLiteral("已将分支合并到当前分支：%1").arg(branch),
                180000);
}

void GitRepositoryManager::checkoutBranch(const QString &name)
{
    if (name.isEmpty() || name == m_currentBranch) {
        return;
    }
    runMutation(QStringList() << QStringLiteral("checkout") << name,
                QStringLiteral("切换分支"),
                QStringLiteral("已切换到分支：%1").arg(name));
}

void GitRepositoryManager::deleteBranch(const QString &name, bool force)
{
    runMutation(QStringList() << QStringLiteral("branch")
                              << (force ? QStringLiteral("-D") : QStringLiteral("-d"))
                              << name,
                QStringLiteral("删除分支"),
                QStringLiteral("已删除分支：%1").arg(name));
}

void GitRepositoryManager::checkoutCommit(const QString &hash)
{
    runMutation(QStringList() << QStringLiteral("checkout") << hash,
                QStringLiteral("签出提交"),
                QStringLiteral("已签出提交：%1").arg(hash.left(8)));
}

void GitRepositoryManager::executeTerminalCommand(const QString &commandLine)
{
    QStringList arguments;
    QString parseError;
    if (!parseTerminalCommand(commandLine.trimmed(), &arguments, &parseError)) {
        emit terminalCommandRejected(parseError);
        return;
    }

    PendingRequest request;
    request.type = RequestType::TerminalCommand;
    request.operation = QStringLiteral("终端命令");

    // 已打开仓库时始终以仓库根目录运行；没有仓库时使用用户主目录，
    // 仍允许执行 git --version、git clone 或带 -C 的命令。
    const QString workingDirectory = hasRepository()
            ? m_repositoryPath
            : QDir::homePath();
    runRequest(workingDirectory, arguments, request, 300000);
}

void GitRepositoryManager::createRepository(const QString &targetPath,
                                            const QString &initialBranch,
                                            bool createReadme)
{
    const QString normalizedTarget = PlatformUtils::normalizedPath(targetPath);
    const QString branch = initialBranch.trimmed();
    QString validationError;
    if (branch.isEmpty()) {
        emit operationError(QStringLiteral("新建仓库"), QStringLiteral("初始分支名称不能为空。"));
        return;
    }
    if (!validateRepositoryTarget(normalizedTarget, &validationError)) {
        emit operationError(QStringLiteral("新建仓库"), validationError);
        return;
    }

    PendingRequest request;
    request.type = RequestType::CreateValidateBranch;
    request.operation = QStringLiteral("新建仓库");
    request.value = normalizedTarget;
    request.secondaryValue = branch;
    request.flag = createReadme;

    // 从文件系统根目录执行，避免保存位置的上级仓库配置干扰纯分支名校验。
    // check-ref-format 兼容旧版 Git，可先拦截非法分支名且不会创建任何文件。
    runRequest(QDir::rootPath(),
               QStringList() << QStringLiteral("check-ref-format")
                             << QStringLiteral("--branch") << branch,
               request,
               30000);
}

void GitRepositoryManager::cloneRepository(const QString &url,
                                           const QString &targetPath,
                                           const QString &branch,
                                           const QString &sshPrivateKeyPath)
{
    const QFileInfo targetInfo(targetPath);
    const QString parentDirectory = targetInfo.absolutePath();
    const QString directoryName = targetInfo.fileName();
    const QString normalizedUrl = url.trimmed();
    if (normalizedUrl.isEmpty() || directoryName.isEmpty()) {
        emit operationError(QStringLiteral("克隆仓库"), QStringLiteral("克隆地址或目标目录无效。"));
        return;
    }

    QString normalizedPrivateKey;
    if (!sshPrivateKeyPath.trimmed().isEmpty()) {
        const QFileInfo keyInfo(sshPrivateKeyPath.trimmed());
        if (!keyInfo.exists() || !keyInfo.isFile() || !keyInfo.isReadable()) {
            emit operationError(QStringLiteral("克隆仓库"),
                                QStringLiteral("选择的 SSH 私钥不存在或不可读取。"));
            return;
        }
        normalizedPrivateKey = QDir::cleanPath(keyInfo.absoluteFilePath());
    }

    PendingRequest request;
    request.type = RequestType::Clone;
    request.operation = QStringLiteral("克隆仓库");
    request.value = PlatformUtils::normalizedPath(targetPath);
    request.secondaryValue = normalizedUrl;
    request.tertiaryValue = normalizedPrivateKey;
    request.flag = !branch.isEmpty();  // flag 标记是否指定了分支

    QStringList arguments;
    arguments << QStringLiteral("clone");
    if (!branch.isEmpty()) {
        arguments << QStringLiteral("--branch") << branch;
    }
    arguments << normalizedUrl << directoryName;
    runRequest(parentDirectory,
               arguments,
               request,
               300000,
               16 * 1024 * 1024,
               normalizedPrivateKey);
}

void GitRepositoryManager::fetchRemoteBranches(const QString &url,
                                               const QString &sshPrivateKeyPath)
{
    const QString normalizedUrl = url.trimmed();
    if (normalizedUrl.isEmpty()) {
        emit fetchRemoteBranchesFailed(QStringLiteral("仓库地址无效。"));
        return;
    }

    QString normalizedPrivateKey;
    if (!sshPrivateKeyPath.trimmed().isEmpty()) {
        const QFileInfo keyInfo(sshPrivateKeyPath.trimmed());
        if (keyInfo.exists() && keyInfo.isFile() && keyInfo.isReadable()) {
            normalizedPrivateKey = QDir::cleanPath(keyInfo.absoluteFilePath());
        }
    }

    PendingRequest request;
    request.type = RequestType::FetchRemoteBranches;
    request.operation = QStringLiteral("获取远程分支");
    request.value = normalizedUrl;
    runRequest(QString(),
               QStringList() << QStringLiteral("ls-remote")
                             << QStringLiteral("--heads")
                             << normalizedUrl,
               request,
               60000,
               512 * 1024,
               normalizedPrivateKey);
}

int GitRepositoryManager::runRequest(const QString &workingDirectory,
                                     const QStringList &arguments,
                                     const PendingRequest &request,
                                     int timeoutMs,
                                     int outputLimitBytes,
                                     const QString &sshPrivateKeyPath)
{
    // 只有 GitService 启动成功后才写入 pending 表，失败命令不会留下忙碌状态。
    const int requestId = m_gitService->runGit(workingDirectory,
                                                arguments,
                                                request.operation,
                                                timeoutMs,
                                                outputLimitBytes,
                                                sshPrivateKeyPath);
    if (requestId < 0) {
        const QString message = QStringLiteral("未找到 Git，请先安装 Git 并将其加入 PATH。");
        if (request.type == RequestType::TerminalCommand) {
            emit terminalCommandRejected(message);
        } else {
            emit operationError(request.operation, message);
        }
        return -1;
    }

    m_pendingRequests.insert(requestId, request);
    updateBusyState();
    return requestId;
}

void GitRepositoryManager::requestStatus()
{
    PendingRequest request;
    request.type = RequestType::Status;
    request.operation = QStringLiteral("刷新状态");
    runRequest(m_repositoryPath,
               QStringList() << QStringLiteral("status") << QStringLiteral("--porcelain")
                             << QStringLiteral("-z") << QStringLiteral("-b")
                             << QStringLiteral("--untracked-files=all"),
               request,
               60000);
}

void GitRepositoryManager::requestBranches()
{
    PendingRequest request;
    request.type = RequestType::Branches;
    request.operation = QStringLiteral("读取分支");
    runRequest(m_repositoryPath,
               QStringList() << QStringLiteral("for-each-ref")
                             << QStringLiteral("--sort=refname")
                             << QStringLiteral("--format=%(HEAD)%09%(refname:short)")
                             << QStringLiteral("refs/heads"),
               request,
               30000);
}

void GitRepositoryManager::requestHistory(bool append)
{
    PendingRequest request;
    request.type = RequestType::History;
    request.operation = QStringLiteral("读取提交历史");
    request.append = append;

    const int skip = append ? m_historySkip : 0;
    runRequest(m_repositoryPath,
               QStringList() << QStringLiteral("log") << QStringLiteral("--topo-order")
                             << QStringLiteral("--decorate=short")
                             << QStringLiteral("--date=short")
                             << QStringLiteral("--pretty=format:%H%x1f%P%x1f%D%x1f%an%x1f%ad%x1f%s%x1e")
                             << QStringLiteral("-n") << QStringLiteral("100")
                             << QStringLiteral("--skip=%1").arg(skip),
               request,
               60000);
}

void GitRepositoryManager::runMutation(const QStringList &arguments,
                                       const QString &operation,
                                       const QString &successMessage,
                                       int timeoutMs)
{
    if (!hasRepository()) {
        emit operationError(operation, QStringLiteral("请先打开一个 Git 仓库。"));
        return;
    }
    PendingRequest request;
    request.type = RequestType::MutatingOperation;
    request.operation = operation;
    request.value = successMessage;
    runRequest(m_repositoryPath, arguments, request, timeoutMs);
}

void GitRepositoryManager::updateBusyState()
{
    const bool busy = !m_pendingRequests.isEmpty();
    if (busy != m_busy) {
        m_busy = busy;
        emit busyChanged(m_busy);
    }
}

QList<GitFileStatus> GitRepositoryManager::parseStatus(const QByteArray &output,
                                                       QString *branch) const
{
    // Git 2.7.4 不支持 porcelain v2，因此统一解析稳定的 porcelain v1 -z 格式：
    // “XY 路径\0”；重命名/复制记录后再跟一个“原路径\0”。-z 关闭路径转义，
    // 所以中文、空格和特殊字符路径都可以直接按 UTF-8 读取。
    QList<GitFileStatus> result;
    const QList<QByteArray> records = output.split('\0');

    for (int index = 0; index < records.size(); ++index) {
        const QByteArray record = records.at(index);
        if (record.isEmpty()) {
            continue;
        }
        if (record.startsWith("## ")) {
            *branch = parsePorcelainV1Branch(record);
            continue;
        }
        if (record.size() < 4 || record.at(2) != ' ') {
            continue;
        }

        const QByteArray xy = record.left(2);
        GitFileStatus baseStatus;
        baseStatus.path = QString::fromUtf8(record.mid(3));
        baseStatus.indexStatus = QChar::fromLatin1(xy.at(0));
        baseStatus.workTreeStatus = QChar::fromLatin1(xy.at(1));

        if (xy == QByteArray("??")) {
            baseStatus.category = FileCategory::Untracked;
            result.append(baseStatus);
            continue;
        }
        if (xy == QByteArray("!!")) {
            // 当前命令未请求 ignored 项；仍显式忽略它，避免用户通过配置开启后误分类。
            continue;
        }

        if (isRenameOrCopyCode(xy.at(0)) || isRenameOrCopyCode(xy.at(1))) {
            // v1 的 -z 形式先输出目标路径，再用下一个 NUL 字段输出原路径。
            if (index + 1 < records.size() && !records.at(index + 1).isEmpty()) {
                baseStatus.originalPath = QString::fromUtf8(records.at(++index));
            }
        }

        if (isConflictCode(xy)) {
            // 冲突文件只生成一个 Conflict 项，避免同一文件同时出现在 staged/unstaged。
            baseStatus.category = FileCategory::Conflict;
            result.append(baseStatus);
            continue;
        }
        if (isChangedCode(xy.at(0))) {
            // 一个文件可能同时有暂存和未暂存变化，此时分别生成两条展示项。
            GitFileStatus stagedStatus = baseStatus;
            stagedStatus.category = FileCategory::Staged;
            result.append(stagedStatus);
        }
        if (isChangedCode(xy.at(1))) {
            GitFileStatus unstagedStatus = baseStatus;
            unstagedStatus.category = FileCategory::Unstaged;
            result.append(unstagedStatus);
        }
    }
    return result;
}

QStringList GitRepositoryManager::parseBranches(const QByteArray &output,
                                                QString *currentBranch) const
{
    // for-each-ref 输出为“当前标记<TAB>分支名”，不依赖 git branch 的人类化文本。
    QStringList branches;
    const QList<QByteArray> lines = output.split('\n');
    for (const QByteArray &line : lines) {
        if (line.trimmed().isEmpty()) {
            continue;
        }
        const int tabPosition = line.indexOf('\t');
        if (tabPosition < 0) {
            continue;
        }
        const QByteArray marker = line.left(tabPosition).trimmed();
        const QString name = QString::fromUtf8(line.mid(tabPosition + 1)).trimmed();
        if (name.isEmpty()) {
            continue;
        }
        branches.append(name);
        if (marker == QByteArray("*")) {
            *currentBranch = name;
        }
    }
    return branches;
}

QList<CommitInfo> GitRepositoryManager::parseHistory(const QByteArray &output) const
{
    // 提交记录使用 0x1e 分隔记录、0x1f 分隔字段，与提交主题中的普通空格解耦。
    QList<CommitInfo> commits;
    const QList<QByteArray> records = output.split('\x1e');
    for (QByteArray record : records) {
        record = record.trimmed();
        if (record.isEmpty()) {
            continue;
        }
        const QList<QByteArray> fields = record.split('\x1f');
        if (fields.size() < 6) {
            continue;
        }
        CommitInfo commit;
        commit.hash = QString::fromUtf8(fields.at(0));
        commit.parents = QString::fromUtf8(fields.at(1)).split(QLatin1Char(' '),
                                                              QString::SkipEmptyParts);
        commit.decorations = QString::fromUtf8(fields.at(2));
        commit.author = QString::fromUtf8(fields.at(3));
        commit.date = QString::fromUtf8(fields.at(4));
        commit.subject = QString::fromUtf8(fields.at(5));
        commits.append(commit);
    }
    return commits;
}

QList<CommitFileChange> GitRepositoryManager::parseCommitFiles(
        const QByteArray &output) const
{
    QList<CommitFileChange> files;
    const QList<QByteArray> fields = output.split('\0');

    // Git 的 name-status -z 在常见版本中输出”状态\0路径\0”；部分历史版本
    // 会保留”状态<TAB>路径\0”。这里同时接受两种格式，确保 Git 2.7.4 可用。
    for (int index = 0; index < fields.size();) {
        QByteArray statusField = fields.at(index++);
        if (statusField.isEmpty()) {
            continue;
        }

        QByteArray firstPath;
        const int tabPosition = statusField.indexOf('\t');
        if (tabPosition >= 0) {
            firstPath = statusField.mid(tabPosition + 1);
            statusField.truncate(tabPosition);
        } else if (index < fields.size()) {
            firstPath = fields.at(index++);
        }
        if (statusField.isEmpty() || firstPath.isEmpty()) {
            continue;
        }

        CommitFileChange file;
        file.status = QChar::fromLatin1(statusField.at(0));
        if (file.status == QLatin1Char('R') || file.status == QLatin1Char('C')) {
            if (index >= fields.size() || fields.at(index).isEmpty()) {
                continue;
            }
            file.originalPath = QString::fromUtf8(firstPath);
            file.path = QString::fromUtf8(fields.at(index++));
        } else {
            file.path = QString::fromUtf8(firstPath);
        }
        if (!file.path.isEmpty()) {
            files.append(file);
        }
    }
    return files;
}


QStringList GitRepositoryManager::parseRemoteBranches(const QByteArray &output) const
{
    // git ls-remote --heads output format: "<hash>\t<ref>\n"
    // ref format: "refs/heads/<branch>", need to extract branch name.
    QStringList branches;
    const QList<QByteArray> lines = output.split('\n');
    for (const QByteArray &line : lines) {
        const QByteArray trimmed = line.trimmed();
        if (trimmed.isEmpty()) {
            continue;
        }
        const int tabPosition = trimmed.indexOf('\t');
        if (tabPosition < 0) {
            continue;
        }
        const QByteArray ref = trimmed.mid(tabPosition + 1).trimmed();
        const QString refString = QString::fromUtf8(ref);
        // only process heads branches, remove refs/heads/ prefix
        if (refString.startsWith(QLatin1String("refs/heads/"))) {
            const QString branch = refString.mid(11); // length of "refs/heads/" is 11
            if (!branch.isEmpty()) {
                branches.append(branch);
            }
        }
    }
    return branches;
}

void GitRepositoryManager::setupFileWatcher(const QString &path)
{
    clearFileWatcher();

    if (path.isEmpty()) {
        return;
    }

    const QDir rootDir(path);
    if (!rootDir.exists()) {
        return;
    }

    // 递归添加所有子目录到监听列表，跳过 .git 目录以避免 Git 自身操作触发无意义的刷新。
    // QFileSystemWatcher 的 directoryChanged 信号在目录内文件被增删改时都会触发。
    const int maxWatchCount = 500;
    QStringList pending;
    pending.append(rootDir.absolutePath());
    QStringList &dirs = pending;
    dirs.reserve(maxWatchCount);

    while (!dirs.isEmpty() && dirs.size() < maxWatchCount) {
        const QString current = dirs.takeFirst();
        m_fsWatcher->addPath(current);

        QDirIterator it(current, QDir::Dirs | QDir::NoDotAndDotDot,
                        QDirIterator::NoIteratorFlags);
        while (it.hasNext()) {
            it.next();
            const QString subDir = it.filePath();
            // 跳过 .git 目录及其所有子目录
            if (it.fileName() == QStringLiteral(".git")) {
                continue;
            }
            dirs.append(subDir);
        }
    }
}

void GitRepositoryManager::clearFileWatcher()
{
    const QStringList watched = m_fsWatcher->directories();
    if (!watched.isEmpty()) {
        m_fsWatcher->removePaths(watched);
    }
    const QStringList watchedFiles = m_fsWatcher->files();
    if (!watchedFiles.isEmpty()) {
        m_fsWatcher->removePaths(watchedFiles);
    }
}
