#ifndef GITSERVERMANAGER_H
#define GITSERVERMANAGER_H

#include <QObject>
#include <QString>
#include <QtGlobal>

class QProcess;

// 管理一个长时间运行的只读 git daemon。与一次性 GitService 命令不同，
// 此进程需要显式启动、停止并在应用退出时回收。
class GitServerManager : public QObject
{
    Q_OBJECT

public:
    explicit GitServerManager(QObject *parent = nullptr);
    ~GitServerManager() override;

    bool startReadOnly(const QString &bareRoot,
                       const QString &listenAddress,
                       quint16 port);
    void stop();
    bool isRunning() const;
    QString bareRoot() const;
    QString listenAddress() const;
    quint16 port() const;

signals:
    void runningChanged(bool running);
    void logMessage(const QString &message);
    void serverError(const QString &message);

private:
    QProcess *m_process;
    QString m_bareRoot;
    QString m_listenAddress;
    quint16 m_port;
    bool m_stopping;
    // git daemon 不经过 GitService，因此单独保存日志编号并接入统一终端。
    quint64 m_logCommandId;
};

#endif // GITSERVERMANAGER_H
