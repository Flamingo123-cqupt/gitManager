#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include "gittypes.h"

#include <QMainWindow>

class QAction;
class QComboBox;
class QDockWidget;
class QLabel;
class QPlainTextEdit;
class QProgressBar;
class QPushButton;
class QToolButton;
class QTreeView;
class CommitModel;
class FileStatusModel;
class GitRepositoryManager;
class GitServerManager;
class GitTerminalWidget;
class ThemeManager;

// MainWindow 只组织界面、对话框和信号连接。实际 Git 执行与输出解析位于
// GitRepositoryManager，终端显示位于 GitTerminalWidget，保持职责边界清晰。
class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    explicit MainWindow(ThemeManager *themeManager, QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;

private:
    // 组合提交需要等待前一条 Git 命令成功后再启动下一条，状态值用于串联
    // “提交 -> Push”和“提交 -> Pull -> Push”，失败时会立即清空。
    enum class CommitFollowUp
    {
        None,
        PushAfterCommit,
        PullAfterCommit,
        PushAfterPull
    };

    void createActions();
    void createMenus();
    void createToolBar();
    void createCentralWidget();
    void createTerminalDock();
    void createStatusBar();
    void connectManagerSignals();
    void restoreApplicationState();

    void createRepository();
    void chooseRepository();
    void cloneRepository();
    void addRemoteRepository();
    void deployRepository();
    void showDeployments();
    void commitChanges();
    void amendCommit();
    void commitAndPush();
    void commitAndSync();
    void startCommit(CommitFollowUp followUp);
    void promptForFetchRemote();
    void promptForPushRemote();
    void promptForPullRemote();
    void createBranch();
    void mergeBranch();
    void deleteBranch();
    void showFileContextMenu(const QPoint &position);
    void showCommitContextMenu(const QPoint &position);
    void showDiff(const GitFileStatus &status);
    void showUntrackedFile(const GitFileStatus &status);
    void discardFile(const GitFileStatus &status);
    void openFileLocation(const GitFileStatus &status);
    void updateRepositoryActions();
    void setThemeActions();

    ThemeManager *m_themeManager;
    GitRepositoryManager *m_repositoryManager;
    GitServerManager *m_serverManager;
    FileStatusModel *m_fileModel;
    CommitModel *m_commitModel;

    QLabel *m_repositoryLabel;
    QLabel *m_changeCountLabel;
    QLabel *m_gitVersionLabel;
    QComboBox *m_branchCombo;
    QPlainTextEdit *m_commitEdit;
    QPushButton *m_commitButton;
    QToolButton *m_stageAllButton;
    QToolButton *m_unstageAllButton;
    QTreeView *m_fileTree;
    QTreeView *m_commitTree;
    QPushButton *m_loadMoreButton;
    QProgressBar *m_progressBar;
    QDockWidget *m_terminalDock;
    GitTerminalWidget *m_terminalWidget;

    QAction *m_createRepositoryAction;
    QAction *m_openAction;
    QAction *m_cloneAction;
    QAction *m_refreshAction;
    QAction *m_commitAction;
    QAction *m_stageAllAction;
    QAction *m_unstageAllAction;
    QAction *m_fetchAction;
    QAction *m_pullAction;
    QAction *m_pushAction;
    QAction *m_addRemoteAction;
    QAction *m_deployAction;
    QAction *m_deploymentsAction;
    QAction *m_newBranchAction;
    QAction *m_mergeBranchAction;
    QAction *m_deleteBranchAction;
    QAction *m_terminalAction;
    QAction *m_darkThemeAction;
    QAction *m_lightThemeAction;

    QList<QAction *> m_repositoryActions;
    QStringList m_branches;
    QString m_pendingDeleteBranch;
    CommitFollowUp m_pendingCommitFollowUp;
    bool m_busy;
};

#endif // MAINWINDOW_H
