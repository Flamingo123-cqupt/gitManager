#ifndef BAREREPOSITORYMANAGER_H
#define BAREREPOSITORYMANAGER_H

#include <QObject>
#include <QString>

class GitService;

// 裸仓库部署状态机。部署步骤必须串行执行，因为后一步依赖前一步创建的裸仓库、
// 远程名称或推送结果；GitService 只负责进程，状态机负责业务顺序和失败收口。
class BareRepositoryManager : public QObject
{
    Q_OBJECT

public:
    explicit BareRepositoryManager(QObject *parent = nullptr);

    // sourceRepository 是普通工作仓库，bareRoot 是工程目录外的存放根目录。
    // 函数只启动异步流程，结果通过 deploymentCompleted/deploymentFailed 返回。
    void deploy(const QString &sourceRepository,
                const QString &bareRoot,
                const QString &remoteName,
                bool replaceExistingRemote = false);
    bool isRunning() const;

signals:
    void progress(const QString &message);
    void deploymentCompleted(const QString &sourceRepository,
                             const QString &bareRepository,
                             const QString &remoteName);
    void deploymentFailed(const QString &message);
    void remoteConflict(const QString &remoteName,
                        const QString &currentUrl,
                        const QString &proposedUrl);

private:
    // 每个枚举值表示当前正在等待的 Git 命令，commandFinished 到达时据此决定下一步。
    enum class Step
    {
        Idle,
        VerifyRepository,
        VerifyHead,
        ReadSourceBranch,
        CheckRemote,
        UpdateRemote,
        InitializeBare,
        AddRemote,
        PushBranches,
        PushTags,
        SetBareHead
    };

    bool validatePaths(const QString &sourceRepository,
                       const QString &bareRoot,
                       QString *errorMessage);
    void runStep(const QString &workingDirectory,
                 const QStringList &arguments,
                 Step step,
                 const QString &description,
                 int timeoutMs = 120000);
    void initializeBareRepository();
    void fail(const QString &message);

    GitService *m_gitService;
    Step m_step;
    int m_requestId;
    QString m_sourceRepository;
    QString m_bareRoot;
    QString m_bareRepository;
    QString m_remoteName;
    QString m_sourceBranch;
    bool m_replaceExistingRemote;
    bool m_remoteAlreadyConfigured;
};

#endif // BAREREPOSITORYMANAGER_H
