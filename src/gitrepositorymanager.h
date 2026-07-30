#ifndef GITREPOSITORYMANAGER_H
#define GITREPOSITORYMANAGER_H

#include "gittypes.h"

#include <QHash>
#include <QObject>
#include <QStringList>

class QFileSystemWatcher;
class QTimer;

class GitService;

// GitRepositoryManager 负责把界面意图转换为 Git 参数，并将异步输出解析成
// 文件状态、分支和提交模型数据。该类不持有任何 QWidget，可独立用于集成测试。
class GitRepositoryManager : public QObject
{
    Q_OBJECT

public:
    explicit GitRepositoryManager(QObject *parent = nullptr);

    QString repositoryPath() const;
    QString currentBranch() const;
    bool hasRepository() const;

    void checkGitVersion();
    void openRepository(const QString &path);
    void refresh();
    void loadMoreHistory();

    void stageFile(const GitFileStatus &status);
    void unstageFile(const GitFileStatus &status);
    void stageAll();
    void unstageAll();
    void discardFile(const GitFileStatus &status);
    void commit(const QString &message);
    void amendCommit(const QString &message);
    void requestDiff(const GitFileStatus &status);
    void requestCommitDetails(const QString &hash);
    void requestCommitFiles(const QString &hash, const QString &parentHash);
    void requestCommitFileDiff(const QString &hash,
                               const QString &parentHash,
                               const CommitFileChange &change);

    void fetchAll();
    void pullCurrent();
    void pushCurrent();
    void configureRemote(const QString &remoteName,
                         const QString &remoteUrl);
    void configurePushRemoteAndPush(const QString &remoteName,
                                    const QString &remoteUrl);
    void configureFetchRemoteAndFetch(const QString &remoteName,
                                      const QString &remoteUrl,
                                      const QString &remoteBranch);
    void configurePullRemoteAndPull(const QString &remoteName,
                                    const QString &remoteUrl,
                                    const QString &remoteBranch);
    void createBranch(const QString &name);
    void mergeBranch(const QString &name);
    void checkoutBranch(const QString &name);
    void deleteBranch(const QString &name, bool force = false);
    void checkoutCommit(const QString &hash);

    // 执行内置终端提交的 Git 命令。输入可以是“git status”或“status”，
    // 只解析为 Git 参数，不交给系统 Shell，从而避免平台相关的命令拼接行为。
    void executeTerminalCommand(const QString &commandLine);
    void createRepository(const QString &targetPath,
                          const QString &initialBranch,
                          bool createReadme);
    void cloneRepository(const QString &url,
                         const QString &targetPath,
                         const QString &branch,
                         const QString &sshPrivateKeyPath = QString());

    // 异步获取远程仓库的分支列表，失败时返回空列表。
    void fetchRemoteBranches(const QString &url,
                             const QString &sshPrivateKeyPath = QString());

signals:
    void gitVersionReady(const QString &version);
    void repositoryOpened(const QString &path);
    void repositoryCleared();
    void statusUpdated(const QList<GitFileStatus> &statuses, const QString &branch);
    void branchesUpdated(const QStringList &branches, const QString &currentBranch);
    void commitsUpdated(const QList<CommitInfo> &commits, bool append, bool hasMore);
    void diffReady(const QString &title, const QString &content, bool truncated);
    void commitDetailsReady(const QString &title, const QString &content, bool truncated);
    void commitFilesReady(const QString &hash,
                          const QList<CommitFileChange> &files);
    void commitFilesFailed(const QString &hash, const QString &message);
    void commitFileDiffReady(const QString &title,
                             const QString &oldLabel,
                             const QString &newLabel,
                             const QString &content,
                             bool truncated);
    void cloneCompleted(const QString &targetPath);
    void remoteBranchesReady(const QStringList &branches);
    void fetchRemoteBranchesFailed(const QString &errorMessage);
    void sshAuthenticationRequired(const QString &repositoryUrl,
                                   const QString &targetPath,
                                   const QString &errorMessage,
                                   const QString &previousPrivateKey);
    void operationSucceeded(const QString &operation, const QString &message);
    void operationError(const QString &operation, const QString &message);
    void terminalCommandRejected(const QString &message);
    void busyChanged(bool busy);

private:
    enum class RemoteFollowUp
    {
        None,
        Fetch,
        Push,
        Pull
    };

    // 每个 requestId 对应一种完成处理方式。多条刷新命令可并发执行，返回时仍能
    // 根据类型进入正确解析分支，避免依赖命令完成顺序。
    enum class RequestType
    {
        GitVersion,
        OpenRepository,
        Status,
        Branches,
        History,
        Diff,
        CommitDetails,
        CommitFiles,
        CommitFileDiff,
        MutatingOperation,
        TerminalCommand,
        ConfigureRemoteCheck,
        ConfigureRemoteSave,
        CreateValidateBranch,
        CreateInitialize,
        CreateSetBranch,
        Clone,
        FetchRemoteBranches
    };

    struct PendingRequest
    {
        // value/secondaryValue/tertiaryValue/flag 是异步状态机跨步骤携带的小型上下文，
        // 例如新建仓库时保存目标路径、分支名和是否创建 README。
        RequestType type = RequestType::Status;
        QString operation;
        QString value;
        QString secondaryValue;
        QString tertiaryValue;
        bool flag = false;
        bool append = false;
        RemoteFollowUp remoteFollowUp = RemoteFollowUp::None;
    };

    int runRequest(const QString &workingDirectory,
                   const QStringList &arguments,
                   const PendingRequest &request,
                   int timeoutMs = 120000,
                   int outputLimitBytes = 16 * 1024 * 1024,
                   const QString &sshPrivateKeyPath = QString());
    void requestStatus();
    void requestBranches();
    void requestHistory(bool append);
    void runMutation(const QStringList &arguments,
                     const QString &operation,
                     const QString &successMessage,
                     int timeoutMs = 120000);
    void configureRemoteInternal(const QString &remoteName,
                                 const QString &remoteUrl,
                                 RemoteFollowUp followUp,
                                 const QString &remoteBranch = QString());
    void setupFileWatcher(const QString &path);
    void clearFileWatcher();
    void updateBusyState();

    QList<GitFileStatus> parseStatus(const QByteArray &output, QString *branch) const;
    QStringList parseBranches(const QByteArray &output, QString *currentBranch) const;
    QList<CommitInfo> parseHistory(const QByteArray &output) const;
    QList<CommitFileChange> parseCommitFiles(const QByteArray &output) const;
    QStringList parseRemoteBranches(const QByteArray &output) const;

    GitService *m_gitService;
    QHash<int, PendingRequest> m_pendingRequests;
    QString m_repositoryPath;
    QString m_currentBranch;
    int m_historySkip;
    QFileSystemWatcher *m_fsWatcher;
    QTimer *m_debounceTimer;
    bool m_busy;
};

#endif // GITREPOSITORYMANAGER_H
