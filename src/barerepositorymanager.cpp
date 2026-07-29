#include "barerepositorymanager.h"

#include "gitservice.h"
#include "platformutils.h"

#include <QDir>
#include <QFileInfo>

BareRepositoryManager::BareRepositoryManager(QObject *parent)
    : QObject(parent),
      m_gitService(new GitService(this)),
      m_step(Step::Idle),
      m_requestId(-1),
      m_replaceExistingRemote(false),
      m_remoteAlreadyConfigured(false)
{
    // GitService 的完成信号统一从这里进入状态机。requestId 检查用于忽略旧任务
    // 的迟到信号，避免上一次部署的进程结果推进当前部署。
    connect(m_gitService,
            &GitService::commandFinished,
            this,
            [this](int requestId,
                   const QString &,
                   int exitCode,
                   const QByteArray &standardOutput,
                   const QByteArray &standardError,
                   bool) {
        if (requestId != m_requestId || m_step == Step::Idle) {
            return;
        }

        const QString output = QString::fromUtf8(standardOutput).trimmed();
        const QString error = QString::fromUtf8(standardError).trimmed();
        const Step completedStep = m_step;
        m_requestId = -1;

        if (completedStep == Step::CheckRemote) {
            // Git 2.7.4 可通过 config --get 读取远端 URL。返回非零代表远端
            // 不存在，这是初始化流程的正常分支；
            // 其他非零结果才是实际错误。
            if (exitCode == 0) {
                m_remoteAlreadyConfigured = true;
                const bool pointsToProposedRepository =
                        PlatformUtils::isSameOrSubPath(output, m_bareRepository)
                        && PlatformUtils::isSameOrSubPath(m_bareRepository, output);
                if (pointsToProposedRepository) {
                    emit progress(QStringLiteral("远端“%1”已指向本次裸仓库，将复用现有配置。")
                                  .arg(m_remoteName));
                    initializeBareRepository();
                    return;
                }

                if (m_replaceExistingRemote) {
                    runStep(m_sourceRepository,
                            QStringList() << QStringLiteral("remote")
                                          << QStringLiteral("set-url")
                                          << m_remoteName
                                          << m_bareRepository,
                            Step::UpdateRemote,
                            QStringLiteral("正在更新已有远端地址……"),
                            30000);
                    return;
                }

                // 暂停本次部署，把旧、新地址交给界面确认。状态先归零，用户同意后
                // DeploymentWizard 会用 replaceExistingRemote=true 重新启动完整校验。
                m_step = Step::Idle;
                emit remoteConflict(m_remoteName, output, m_bareRepository);
                return;
            }
            m_remoteAlreadyConfigured = false;
            initializeBareRepository();
            return;
        }

        if (exitCode != 0) {
            QString message = error.isEmpty() ? output : error;
            if (completedStep == Step::VerifyHead) {
                message = QStringLiteral("工程仓库还没有提交，请先完成首次提交后再部署。");
            } else if (completedStep == Step::ReadSourceBranch) {
                message = QStringLiteral("当前仓库处于分离 HEAD 状态，请先切换到需要作为默认分支的本地分支。");
            } else if (completedStep == Step::SetBareHead) {
                message = QStringLiteral("分支已推送，但设置裸仓库默认分支失败：%1")
                        .arg(message);
            }
            fail(message.isEmpty()
                 ? QStringLiteral("部署命令执行失败，退出码：%1").arg(exitCode)
                 : message);
            return;
        }

        switch (completedStep) {
        case Step::VerifyRepository:
            // 以 Git 返回的真实仓库根目录再次校验，防止用户选择仓库子目录绕过保护。
            m_sourceRepository = PlatformUtils::normalizedPath(output);
            if (PlatformUtils::isSameOrSubPath(m_bareRepository, m_sourceRepository)) {
                fail(QStringLiteral("裸仓库不能创建在工程目录内部。"));
                return;
            }
            runStep(m_sourceRepository,
                    QStringList() << QStringLiteral("rev-parse")
                                  << QStringLiteral("--verify") << QStringLiteral("HEAD"),
                    Step::VerifyHead,
                    QStringLiteral("正在检查首次提交……"),
                    30000);
            break;
        case Step::VerifyHead:
            runStep(m_sourceRepository,
                    QStringList() << QStringLiteral("symbolic-ref")
                                  << QStringLiteral("--short")
                                  << QStringLiteral("HEAD"),
                    Step::ReadSourceBranch,
                    QStringLiteral("正在读取工程当前分支……"),
                    30000);
            break;
        case Step::ReadSourceBranch:
            m_sourceBranch = output.trimmed();
            if (m_sourceBranch.isEmpty()) {
                fail(QStringLiteral("无法确定工程当前分支，部署已停止。"));
                return;
            }
            runStep(m_sourceRepository,
                    QStringList() << QStringLiteral("config") << QStringLiteral("--get")
                                  << QStringLiteral("remote.%1.url").arg(m_remoteName),
                    Step::CheckRemote,
                    QStringLiteral("正在检查远程名称……"),
                    30000);
            break;
        case Step::UpdateRemote:
            initializeBareRepository();
            break;
        case Step::InitializeBare:
            if (m_remoteAlreadyConfigured) {
                runStep(m_sourceRepository,
                        QStringList() << QStringLiteral("push") << m_remoteName
                                      << QStringLiteral("--all"),
                        Step::PushBranches,
                        QStringLiteral("正在推送全部分支……"),
                        300000);
            } else {
                runStep(m_sourceRepository,
                        QStringList() << QStringLiteral("remote") << QStringLiteral("add")
                                      << m_remoteName << m_bareRepository,
                        Step::AddRemote,
                        QStringLiteral("正在添加本地部署远端……"),
                        30000);
            }
            break;
        case Step::AddRemote:
            runStep(m_sourceRepository,
                    QStringList() << QStringLiteral("push") << m_remoteName
                                  << QStringLiteral("--all"),
                    Step::PushBranches,
                    QStringLiteral("正在推送全部分支……"),
                    300000);
            break;
        case Step::PushBranches:
            runStep(m_sourceRepository,
                    QStringList() << QStringLiteral("push") << m_remoteName
                                  << QStringLiteral("--tags"),
                    Step::PushTags,
                    QStringLiteral("正在推送标签……"),
                    300000);
            break;
        case Step::PushTags:
            // git init --bare 使用的默认分支可能与工程当前分支不同，例如裸仓库
            // HEAD 指向 master，而实际只推送了 main。显式更新 HEAD 后，客户端 clone
            // 才能自动签出正确分支，而不会得到“remote HEAD refers to nonexistent ref”。
            runStep(m_sourceRepository,
                    QStringList() << QStringLiteral("--git-dir=%1").arg(m_bareRepository)
                                  << QStringLiteral("symbolic-ref")
                                  << QStringLiteral("HEAD")
                                  << QStringLiteral("refs/heads/%1").arg(m_sourceBranch),
                    Step::SetBareHead,
                    QStringLiteral("正在设置裸仓库默认分支……"),
                    30000);
            break;
        case Step::SetBareHead:
            // 分支、标签和默认 HEAD 都成功写入后才对外报告部署完成。
            m_step = Step::Idle;
            emit progress(QStringLiteral("裸仓库部署完成。"));
            emit deploymentCompleted(m_sourceRepository, m_bareRepository, m_remoteName);
            break;
        case Step::Idle:
        case Step::CheckRemote:
            break;
        }
    });
}

void BareRepositoryManager::deploy(const QString &sourceRepository,
                                   const QString &bareRoot,
                                   const QString &remoteName,
                                   bool replaceExistingRemote)
{
    // 部署期间不接受第二个任务，避免多个状态机共享远程名称和目标裸仓库成员变量。
    if (isRunning()) {
        emit deploymentFailed(QStringLiteral("已有部署任务正在运行。"));
        return;
    }

    QString errorMessage;
    if (!validatePaths(sourceRepository, bareRoot, &errorMessage)) {
        emit deploymentFailed(errorMessage);
        return;
    }

    m_sourceRepository = PlatformUtils::normalizedPath(sourceRepository);
    m_bareRoot = PlatformUtils::normalizedPath(bareRoot);
    m_remoteName = remoteName.trimmed().isEmpty()
            ? QStringLiteral("lan-origin")
            : remoteName.trimmed();
    m_sourceBranch.clear();
    m_replaceExistingRemote = replaceExistingRemote;
    m_remoteAlreadyConfigured = false;
    m_bareRepository = QDir(m_bareRoot).filePath(
                PlatformUtils::repositoryName(m_sourceRepository) + QStringLiteral(".git"));
    m_bareRepository = PlatformUtils::normalizedPath(m_bareRepository);

    // 先创建存放根目录，再由 Git init --bare 创建具体仓库；不会覆盖已有目录内容。
    if (!QDir().mkpath(m_bareRoot)) {
        emit deploymentFailed(QStringLiteral("无法创建裸仓库根目录：%1").arg(m_bareRoot));
        return;
    }

    runStep(m_sourceRepository,
            QStringList() << QStringLiteral("rev-parse") << QStringLiteral("--show-toplevel"),
            Step::VerifyRepository,
            QStringLiteral("正在检查工程仓库……"),
            30000);
}

bool BareRepositoryManager::isRunning() const
{
    return m_step != Step::Idle;
}

bool BareRepositoryManager::validatePaths(const QString &sourceRepository,
                                          const QString &bareRoot,
                                          QString *errorMessage)
{
    // 所有路径保护都在启动 Git 前完成。尤其要阻止 barePath 位于 sourceRepository
    // 内部，否则工程工作区会被自己的裸仓库目录污染。
    const QFileInfo sourceInfo(sourceRepository);
    if (!sourceInfo.exists() || !sourceInfo.isDir()) {
        *errorMessage = QStringLiteral("请选择有效的工程文件夹。" );
        return false;
    }
    if (bareRoot.trimmed().isEmpty()) {
        *errorMessage = QStringLiteral("请选择裸仓库存放根目录。" );
        return false;
    }

    const QString source = PlatformUtils::normalizedPath(sourceRepository);
    const QString root = PlatformUtils::normalizedPath(bareRoot);
    const QString barePath = QDir(root).filePath(
                PlatformUtils::repositoryName(source) + QStringLiteral(".git"));
    if (PlatformUtils::isSameOrSubPath(barePath, source)) {
        *errorMessage = QStringLiteral("裸仓库不能创建在工程目录内部。" );
        return false;
    }

    const QFileInfo bareInfo(barePath);
    if (bareInfo.exists()) {
        if (!bareInfo.isDir()) {
            *errorMessage = QStringLiteral("目标位置已存在同名文件：%1").arg(barePath);
            return false;
        }
        const QDir existingDirectory(barePath);
        if (!existingDirectory.entryList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty()) {
            const bool validBareLayout =
                    QFileInfo(existingDirectory.filePath(QStringLiteral("HEAD"))).isFile()
                    && QFileInfo(existingDirectory.filePath(QStringLiteral("config"))).isFile()
                    && QFileInfo(existingDirectory.filePath(QStringLiteral("objects"))).isDir()
                    && QFileInfo(existingDirectory.filePath(QStringLiteral("refs"))).isDir();
            if (!validBareLayout) {
                *errorMessage = QStringLiteral("目标目录已经存在且不是有效的 Git 裸仓库：%1")
                        .arg(barePath);
                return false;
            }
        }
    }
    return true;
}

void BareRepositoryManager::initializeBareRepository()
{
    // git init --bare 对已存在的合法裸仓库执行“重新初始化”，不会删除已有对象；
    // 因而首次部署和后续重新部署可以共用同一条状态机路径。
    runStep(m_sourceRepository,
            QStringList() << QStringLiteral("init") << QStringLiteral("--bare")
                          << m_bareRepository,
            Step::InitializeBare,
            QStringLiteral("正在创建或检查裸仓库……"));
}

void BareRepositoryManager::runStep(const QString &workingDirectory,
                                    const QStringList &arguments,
                                    Step step,
                                    const QString &description,
                                    int timeoutMs)
{
    // 设置状态后再启动命令，commandFinished 才能知道这次输出应该推进哪一步。
    m_step = step;
    emit progress(description);
    m_requestId = m_gitService->runGit(workingDirectory,
                                       arguments,
                                       description,
                                       timeoutMs,
                                       8 * 1024 * 1024);
    if (m_requestId < 0) {
        fail(QStringLiteral("未找到 Git，请先安装 Git 并将其加入 PATH。"));
    }
}

void BareRepositoryManager::fail(const QString &message)
{
    // 失败时只清理状态机指针，不删除用户数据；已创建的裸仓库和远程配置由用户决定。
    m_step = Step::Idle;
    m_requestId = -1;
    emit deploymentFailed(message);
}
