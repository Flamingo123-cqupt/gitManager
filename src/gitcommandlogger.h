#ifndef GITCOMMANDLOGGER_H
#define GITCOMMANDLOGGER_H

#include <QByteArray>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QtGlobal>

// GitCommandLogger 是进程级的 Git 命令日志总线。
//
// 程序中仓库操作和裸仓库部署分别持有自己的 GitService。使用统一日志总线后，
// 主窗口终端无需了解这些业务对象的生命周期，也能完整接收所有命令及其输出。
// 日志对象本身不执行命令，只传递信息，因此不会改变原有 Git 操作流程。
class GitCommandLogger : public QObject
{
    Q_OBJECT

public:
    // 返回进程内唯一的日志对象。该对象在程序退出时自动销毁。
    static GitCommandLogger *instance();

    // 为一条新命令分配全局唯一编号并发布命令行。
    quint64 beginCommand(const QString &workingDirectory,
                         const QString &commandLine,
                         const QString &purpose);

    // 发布命令运行期间产生的一段标准输出或标准错误。
    void publishOutput(quint64 commandId,
                       const QByteArray &data,
                       bool standardError);

    // 发布命令结束状态。truncated 表示输出达到保护上限而被截断。
    void finishCommand(quint64 commandId, int exitCode, bool truncated);

    // 仅用于日志显示，将程序和参数格式化为便于阅读的命令行。
    // 实际执行仍使用 QProcess::setProgram/setArguments，不经过 Shell。
    static QString formatCommandLine(const QString &program,
                                     const QStringList &arguments);

signals:
    void commandStarted(quint64 commandId,
                        const QString &workingDirectory,
                        const QString &commandLine,
                        const QString &purpose);
    void commandOutput(quint64 commandId,
                       const QByteArray &data,
                       bool standardError);
    void commandFinished(quint64 commandId, int exitCode, bool truncated);

private:
    explicit GitCommandLogger(QObject *parent = nullptr);

    quint64 m_nextCommandId;
};

#endif // GITCOMMANDLOGGER_H
