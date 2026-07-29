#include "gitservermanager.h"

#include "gitcommandlogger.h"
#include "platformutils.h"

#include <QHostAddress>
#include <QProcess>
#include <QTcpServer>
#include <QTimer>

GitServerManager::GitServerManager(QObject *parent)
    : QObject(parent),
      m_process(nullptr),
      m_port(0),
      m_stopping(false),
      m_logCommandId(0)
{
    // m_process 采用 QObject 父对象管理，停止时通过 terminate + 定时 kill 兜底，
    // 防止 git daemon 在网络连接未关闭时阻塞应用退出。
}

GitServerManager::~GitServerManager()
{
    if (m_process && m_process->state() != QProcess::NotRunning) {
        m_process->kill();
    }
}

bool GitServerManager::startReadOnly(const QString &bareRoot,
                                     const QString &listenAddress,
                                     quint16 port)
{
    // 启动前依次检查运行状态、Git 可执行文件和端口，任何失败都不创建后台进程。
    if (isRunning()) {
        emit serverError(QStringLiteral("已有局域网 Git 服务正在运行。"));
        return false;
    }

    const QString git = PlatformUtils::gitExecutable();
    if (git.isEmpty()) {
        emit serverError(QStringLiteral("未找到 Git，无法启动 git daemon。"));
        return false;
    }

    QTcpServer portProbe;
    if (!portProbe.listen(QHostAddress(listenAddress), port)) {
        emit serverError(QStringLiteral("无法监听 %1:%2，端口可能已占用或地址无效。")
                         .arg(listenAddress).arg(port));
        return false;
    }
    portProbe.close();

    m_bareRoot = PlatformUtils::normalizedPath(bareRoot);
    m_listenAddress = listenAddress;
    m_port = port;
    m_stopping = false;

    m_process = new QProcess(this);
    m_process->setProcessChannelMode(QProcess::MergedChannels);
    connect(m_process, &QProcess::readyRead, this, [this]() {
        if (m_process) {
            const QByteArray data = m_process->readAll();
            GitCommandLogger::instance()->publishOutput(m_logCommandId, data, false);
            const QString message = QString::fromUtf8(data).trimmed();
            if (!message.isEmpty()) {
                emit logMessage(message);
            }
        }
    });
    connect(m_process, &QProcess::started, this, [this]() {
        emit logMessage(QStringLiteral("只读 Git 服务已启动：%1:%2")
                        .arg(m_listenAddress).arg(m_port));
        emit runningChanged(true);
    });
    connect(m_process,
            static_cast<void (QProcess::*)(int, QProcess::ExitStatus)>(&QProcess::finished),
            this,
            [this](int exitCode, QProcess::ExitStatus) {
        // stop() 触发的退出属于预期流程，不向用户显示 daemon 异常；意外退出才报错。
        const bool expectedStop = m_stopping;
        if (m_process) {
            const QByteArray remaining = m_process->readAll();
            GitCommandLogger::instance()->publishOutput(m_logCommandId, remaining, false);
            m_process->deleteLater();
            m_process = nullptr;
        }
        GitCommandLogger::instance()->finishCommand(
                    m_logCommandId, expectedStop ? 0 : exitCode, false);
        m_logCommandId = 0;
        m_stopping = false;
        emit runningChanged(false);
        if (!expectedStop && exitCode != 0) {
            emit serverError(QStringLiteral("git daemon 已退出，退出码：%1").arg(exitCode));
        }
    });
    connect(m_process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError error) {
        if (error == QProcess::FailedToStart && m_process) {
            QProcess *failedProcess = m_process;
            const QString errorString = failedProcess->errorString();
            GitCommandLogger::instance()->publishOutput(
                        m_logCommandId, errorString.toUtf8(), true);
            GitCommandLogger::instance()->finishCommand(m_logCommandId, -1, false);
            m_logCommandId = 0;
            m_process = nullptr;
            failedProcess->deleteLater();
            emit runningChanged(false);
            emit serverError(QStringLiteral("git daemon 启动失败：%1").arg(errorString));
        }
    });

    // 不启用 receive-pack，临时局域网服务只能克隆和拉取，不能匿名推送。
    QStringList arguments;
    arguments << QStringLiteral("daemon")
              << QStringLiteral("--reuseaddr")
              << QStringLiteral("--export-all")
              << QStringLiteral("--verbose")
              << QStringLiteral("--informative-errors")
              << QStringLiteral("--base-path=%1").arg(m_bareRoot)
              << QStringLiteral("--listen=%1").arg(m_listenAddress)
              << QStringLiteral("--port=%1").arg(m_port)
              << m_bareRoot;
    m_logCommandId = GitCommandLogger::instance()->beginCommand(
                m_bareRoot,
                GitCommandLogger::formatCommandLine(QStringLiteral("git"), arguments),
                QStringLiteral("Git 服务"));
    m_process->start(git, arguments);
    return true;
}

void GitServerManager::stop()
{
    if (!isRunning()) {
        return;
    }
    m_stopping = true;
    // 先请求优雅退出，3 秒后仍未结束才强制杀进程，给已有 clone/fetch 连接收尾机会。
    QProcess *process = m_process;
    process->terminate();
    QTimer::singleShot(3000, this, [this, process]() {
        if (m_process == process && process->state() != QProcess::NotRunning) {
            process->kill();
        }
    });
}

bool GitServerManager::isRunning() const
{
    return m_process && m_process->state() != QProcess::NotRunning;
}

QString GitServerManager::bareRoot() const
{
    return m_bareRoot;
}

QString GitServerManager::listenAddress() const
{
    return m_listenAddress;
}

quint16 GitServerManager::port() const
{
    return m_port;
}
