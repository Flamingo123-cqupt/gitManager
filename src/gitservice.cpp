#include "gitservice.h"

#include "gitcommandlogger.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QTimer>
#include <QVariant>

namespace {

QString quoteShellArgument(const QString &value)
{
    QString normalized = QDir::fromNativeSeparators(value);
    // GIT_SSH_COMMAND 由 Shell 解释。使用单引号并转义路径内的单引号，
    // 避免空格或特殊字符把私钥路径拆成额外参数。
    normalized.replace(QLatin1Char('\''), QStringLiteral("'\\''"));
    return QStringLiteral("'") + normalized + QStringLiteral("'");
}

} // namespace

GitService::GitService(QObject *parent)
    : QObject(parent),
      m_nextRequestId(1)
{
    // m_contexts 以 QProcess 指针为键，允许多个 Git 请求并发执行且各自拥有输出缓存。
}

GitService::~GitService()
{
    cancelAll();
}

int GitService::runGit(const QString &workingDirectory,
                       const QStringList &arguments,
                       const QString &purpose,
                       int timeoutMs,
                       int outputLimitBytes,
                       const QString &sshPrivateKeyPath)
{
    const QString executable = gitExecutable();
    if (executable.isEmpty()) {
        return -1;
    }

    QStringList gitArguments;
    gitArguments << QStringLiteral("-c") << QStringLiteral("core.quotepath=false");
    gitArguments << arguments;
    const QString displayCommand = GitCommandLogger::formatCommandLine(
                QStringLiteral("git"), arguments);
    return runProgram(executable,
                      workingDirectory,
                      gitArguments,
                      purpose,
                      timeoutMs,
                      outputLimitBytes,
                      displayCommand,
                      sshPrivateKeyPath);
}

int GitService::runProgram(const QString &program,
                           const QString &workingDirectory,
                           const QStringList &arguments,
                           const QString &purpose,
                           int timeoutMs,
                           int outputLimitBytes,
                           const QString &displayCommandLine,
                           const QString &sshPrivateKeyPath)
{
    if (program.isEmpty()) {
        return -1;
    }

    QProcess *process = new QProcess(this);
    CommandContext *context = new CommandContext;
    context->requestId = m_nextRequestId++;
    context->purpose = purpose;
    context->outputLimitBytes = qMax(1024, outputLimitBytes);
    context->timer = new QTimer(process);
    context->timer->setSingleShot(true);

    // 先登记上下文再连接信号，保证极快结束的进程也能被 finalizeProcess 正确回收。
    m_contexts.insert(process, context);

    const QString effectiveWorkingDirectory = workingDirectory.isEmpty()
            ? QDir::currentPath()
            : QDir::cleanPath(workingDirectory);
    if (!workingDirectory.isEmpty()) {
        process->setWorkingDirectory(workingDirectory);
    }

    QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    // 图形程序没有可交互控制台。关闭终端提示和分页器，防止 Git 子进程
    // 在后台等待输入；认证信息改由下方的图形 AskPass 安全获取。
    environment.insert(QStringLiteral("GIT_TERMINAL_PROMPT"), QStringLiteral("0"));
    environment.insert(QStringLiteral("GIT_PAGER"), QStringLiteral("cat"));
    environment.insert(QStringLiteral("PAGER"), QStringLiteral("cat"));

    const QCoreApplication *application = QCoreApplication::instance();
    const bool isGitCommand = QFileInfo(program).completeBaseName().compare(
                QStringLiteral("git"), Qt::CaseInsensitive) == 0;
    if (isGitCommand
            && application
            && application->property("gitManagerAskPassCapable").toBool()) {
        const QString askPassExecutable = QDir::toNativeSeparators(
                    QCoreApplication::applicationFilePath());
        if (!askPassExecutable.isEmpty() && QFileInfo::exists(askPassExecutable)) {
            // Git 使用 GIT_ASKPASS 获取 HTTPS 凭据，OpenSSH 使用 SSH_ASKPASS 获取
            // SSH 密码、私钥口令及首次连接确认；辅助进程继承模式变量后只显示输入框。
            environment.insert(QStringLiteral("GIT_ASKPASS"), askPassExecutable);
            environment.insert(QStringLiteral("SSH_ASKPASS"), askPassExecutable);
            environment.insert(QStringLiteral("GIT_MANAGER_ASKPASS_MODE"),
                               QStringLiteral("1"));

            // 新版 OpenSSH 可由 force 强制调用 AskPass；旧版 OpenSSH（常随旧 Git
            // 安装）依赖非空 DISPLAY。两项同时设置可兼容 Git 2.7.4 所处环境。
            environment.insert(QStringLiteral("SSH_ASKPASS_REQUIRE"),
                               QStringLiteral("force"));
            if (environment.value(QStringLiteral("DISPLAY")).isEmpty()) {
                environment.insert(QStringLiteral("DISPLAY"), QStringLiteral(":0"));
            }
        }
    }
    if (isGitCommand && !sshPrivateKeyPath.trimmed().isEmpty()) {
        // 私钥只通过本次子进程环境传递，不修改用户 ~/.ssh/config 或 Git 配置；
        // IdentitiesOnly 防止 SSH Agent 中其他密钥干扰用户明确选择的私钥。
        environment.insert(
                    QStringLiteral("GIT_SSH_COMMAND"),
                    QStringLiteral("ssh -i %1 -o IdentitiesOnly=yes")
                        .arg(quoteShellArgument(sshPrivateKeyPath.trimmed())));
    }
    process->setProcessEnvironment(environment);
    process->setProgram(program);
    process->setArguments(arguments);
    process->setProcessChannelMode(QProcess::SeparateChannels);

    const QString loggedCommand = displayCommandLine.isEmpty()
            ? GitCommandLogger::formatCommandLine(QFileInfo(program).fileName(), arguments)
            : displayCommandLine;
    context->logCommandId = GitCommandLogger::instance()->beginCommand(
                effectiveWorkingDirectory, loggedCommand, purpose);

    connect(process, &QProcess::readyReadStandardOutput, this, [this, process]() {
        CommandContext *context = m_contexts.value(process, nullptr);
        if (context) {
            captureOutput(context,
                          context->standardOutput,
                          process->readAllStandardOutput(),
                          false);
        }
    });
    connect(process, &QProcess::readyReadStandardError, this, [this, process]() {
        CommandContext *context = m_contexts.value(process, nullptr);
        if (context) {
            captureOutput(context,
                          context->standardError,
                          process->readAllStandardError(),
                          true);
        }
    });
    connect(process,
            static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
            this,
            [this, process](int exitCode, QProcess::ExitStatus) {
        finalizeProcess(process, exitCode);
    });
    connect(process, &QProcess::errorOccurred, this, [this, process](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart) {
            CommandContext *context = m_contexts.value(process, nullptr);
            if (context) {
                captureOutput(context,
                              context->standardError,
                              process->errorString().toUtf8(),
                              true);
            }
            finalizeProcess(process, -1);
        }
    });
    connect(context->timer, &QTimer::timeout, this, [this, process]() {
        CommandContext *context = m_contexts.value(process, nullptr);
        if (!context) {
            return;
        }
        // 网络命令超时后终止子进程，避免凭据或网络故障长期占用界面状态。
        context->timedOut = true;
        captureOutput(context,
                      context->standardError,
                      QStringLiteral("\n命令执行超时。").toUtf8(),
                      true);
        process->kill();
    });

    emit commandStarted(context->requestId, purpose);
    process->start();
    context->timer->start(qMax(1000, timeoutMs));
    return context->requestId;
}

bool GitService::isGitAvailable() const
{
    return !gitExecutable().isEmpty();
}

QString GitService::gitExecutable() const
{
    return QStandardPaths::findExecutable(QStringLiteral("git"));
}

void GitService::cancelAll()
{
    // 析构时复制 key 列表，避免 finalizeProcess 从 QHash 移除元素时破坏遍历。
    const QList<QProcess *> processes = m_contexts.keys();
    for (QProcess *process : processes) {
        process->kill();
        finalizeProcess(process, -1);
    }
}

void GitService::captureOutput(CommandContext *context,
                               QByteArray &target,
                               const QByteArray &data,
                               bool standardError)
{
    if (!context || data.isEmpty()) {
        return;
    }

    // 限制业务缓存和终端日志的最大数据量，避免 git diff/log 产生无限增长。
    const int remaining = qMax(0, context->outputLimitBytes - target.size());
    const QByteArray accepted = data.left(remaining);
    if (!accepted.isEmpty()) {
        target.append(accepted);
        GitCommandLogger::instance()->publishOutput(context->logCommandId,
                                                    accepted,
                                                    standardError);
    }
    if (data.size() > accepted.size()) {
        context->truncated = true;
    }
}

void GitService::finalizeProcess(QProcess *process, int exitCode)
{
    CommandContext *context = m_contexts.take(process);
    if (!context) {
        return;
    }

    if (context->timer) {
        context->timer->stop();
    }
    // readyRead 与 finished 可能在同一轮事件中到达，结束时再次补读，
    // 防止进程尾部的少量输出滞留在 QProcess 缓冲区。
    captureOutput(context,
                  context->standardOutput,
                  process->readAllStandardOutput(),
                  false);
    captureOutput(context,
                  context->standardError,
                  process->readAllStandardError(),
                  true);

    if (context->timedOut) {
        exitCode = -2;
    }

    // 先结束终端日志，再通知业务层。业务层可能会立即触发 refresh()，这个顺序
    // 能保证旧命令的结束行出现在后续刷新命令之前。
    GitCommandLogger::instance()->finishCommand(context->logCommandId,
                                                exitCode,
                                                context->truncated);
    emit commandFinished(context->requestId,
                         context->purpose,
                         exitCode,
                         context->standardOutput,
                         context->standardError,
                         context->truncated);

    delete context;
    process->deleteLater();
}
