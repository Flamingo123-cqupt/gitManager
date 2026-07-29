#ifndef GITSERVICE_H
#define GITSERVICE_H

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QString>
#include <QStringList>

class QProcess;
class QTimer;

// GitService 是所有短生命周期 Git/外部命令的异步执行层。
// 每条命令拥有独立 QProcess、超时计时器和有限输出缓冲；QObject 父子关系负责
// 回收进程对象，业务层只使用 requestId 关联请求，不直接操作 QProcess。
class GitService : public QObject
{
    Q_OBJECT

public:
    explicit GitService(QObject *parent = nullptr);
    ~GitService() override;

    // 异步执行 Git。函数立即返回 requestId，完成结果通过信号返回，
    // 因此网络和大仓库操作不会阻塞 Qt 主线程。
    int runGit(const QString &workingDirectory,
               const QStringList &arguments,
               const QString &purpose,
               int timeoutMs = 120000,
               int outputLimitBytes = 16 * 1024 * 1024,
               const QString &sshPrivateKeyPath = QString());

    // 通用异步进程入口。displayCommandLine 只影响终端日志，不参与实际执行。
    int runProgram(const QString &program,
                   const QString &workingDirectory,
                   const QStringList &arguments,
                   const QString &purpose,
                   int timeoutMs = 120000,
                   int outputLimitBytes = 16 * 1024 * 1024,
                   const QString &displayCommandLine = QString(),
                   const QString &sshPrivateKeyPath = QString());

    bool isGitAvailable() const;
    QString gitExecutable() const;
    void cancelAll();

signals:
    void commandStarted(int requestId, const QString &purpose);
    void commandFinished(int requestId,
                         const QString &purpose,
                         int exitCode,
                         const QByteArray &standardOutput,
                         const QByteArray &standardError,
                         bool truncated);

private:
    struct CommandContext
    {
        int requestId = -1;
        quint64 logCommandId = 0;
        QString purpose;
        QByteArray standardOutput;
        QByteArray standardError;
        int outputLimitBytes = 0;
        bool truncated = false;
        bool timedOut = false;
        QTimer *timer = nullptr;
    };

    // 同时完成输出限流、结果缓存和终端流式发布，保证三者数据一致。
    void captureOutput(CommandContext *context,
                       QByteArray &target,
                       const QByteArray &data,
                       bool standardError);
    void finalizeProcess(QProcess *process, int exitCode);

    QHash<QProcess *, CommandContext *> m_contexts;
    int m_nextRequestId;
};

#endif // GITSERVICE_H
