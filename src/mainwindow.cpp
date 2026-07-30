#include "mainwindow.h"

#include "clonedialog.h"
#include "commitfilediffdialog.h"
#include "commitgraphdelegate.h"
#include "commitmodel.h"
#include "createrepositorydialog.h"
#include "deploymentsdialog.h"
#include "deploymentwizard.h"
#include "diffdialog.h"
#include "filestatusmodel.h"
#include "gitcommandlogger.h"
#include "gitrepositorymanager.h"
#include "gitservermanager.h"
#include "gitterminalwidget.h"
#include "platformutils.h"
#include "remoterepositorydialog.h"
#include "sshauthenticationdialog.h"
#include "thememanager.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCloseEvent>
#include <QColor>
#include <QComboBox>
#include <QDockWidget>
#include <QDialog>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QPixmap>
#include <QSet>
#include <QSettings>
#include <QShortcut>
#include <QSignalBlocker>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

namespace {

QIcon createCodiconIcon(ushort codePoint, const QColor &color)
{
    // Codicon 字体来自 VS Code。字体只加载一次，之后按常用图标尺寸生成不同
    // 分辨率的 QPixmap，让 Windows 与麒麟的普通/高 DPI 工具栏都保持清晰。
    static bool fontLoadAttempted = false;
    static QString fontFamily;
    if (!fontLoadAttempted) {
        fontLoadAttempted = true;
        const int fontId = QFontDatabase::addApplicationFont(
                    QStringLiteral(":/icons/codicon.ttf"));
        if (fontId >= 0) {
            const QStringList families = QFontDatabase::applicationFontFamilies(fontId);
            if (!families.isEmpty()) {
                fontFamily = families.constFirst();
            }
        }
    }

    if (fontFamily.isEmpty()) {
        return QIcon();
    }

    QIcon icon;
    const QList<int> sizes = QList<int>() << 16 << 20 << 24 << 32;
    for (int size : sizes) {
        QPixmap pixmap(size, size);
        pixmap.fill(Qt::transparent);

        QPainter painter(&pixmap);
        painter.setRenderHint(QPainter::TextAntialiasing, true);
        painter.setPen(color);
        QFont font(fontFamily);
        font.setPixelSize(size);
        painter.setFont(font);
        painter.drawText(pixmap.rect(),
                         Qt::AlignCenter,
                         QString(QChar(codePoint)));
        painter.end();
        icon.addPixmap(pixmap);
    }
    return icon;
}

bool isMissingPushDestinationError(const QString &message)
{
    // Git 在“没有任何推送目标”和“当前分支尚未关联上游”时使用不同文案，
    // 两种情况都可以通过设置远端并执行 push --set-upstream 修复。
    return message.contains(QStringLiteral("No configured push destination"),
                            Qt::CaseInsensitive)
            || message.contains(QStringLiteral("has no upstream branch"),
                                Qt::CaseInsensitive)
            || message.contains(QStringLiteral("未配置推送目标"),
                                Qt::CaseInsensitive)
            || message.contains(QStringLiteral("没有上游分支"),
                                Qt::CaseInsensitive);
}

} // namespace

MainWindow::MainWindow(ThemeManager *themeManager, QWidget *parent)
    : QMainWindow(parent),
      m_themeManager(themeManager),
      m_repositoryManager(new GitRepositoryManager(this)),
      m_serverManager(new GitServerManager(this)),
      m_fileModel(new FileStatusModel(this)),
      m_commitModel(new CommitModel(this)),
      m_repositoryLabel(nullptr),
      m_changeCountLabel(nullptr),
      m_gitVersionLabel(nullptr),
      m_branchCombo(nullptr),
      m_commitEdit(nullptr),
      m_commitButton(nullptr),
      m_stageAllButton(nullptr),
      m_unstageAllButton(nullptr),
      m_fileTree(nullptr),
      m_commitTree(nullptr),
      m_loadMoreButton(nullptr),
      m_progressBar(nullptr),
      m_terminalDock(nullptr),
      m_terminalWidget(nullptr),
      m_createRepositoryAction(nullptr),
      m_openAction(nullptr),
      m_cloneAction(nullptr),
      m_refreshAction(nullptr),
      m_commitAction(nullptr),
      m_stageAllAction(nullptr),
      m_unstageAllAction(nullptr),
      m_fetchAction(nullptr),
      m_pullAction(nullptr),
      m_pushAction(nullptr),
      m_addRemoteAction(nullptr),
      m_deployAction(nullptr),
      m_deploymentsAction(nullptr),
      m_newBranchAction(nullptr),
      m_mergeBranchAction(nullptr),
      m_deleteBranchAction(nullptr),
      m_terminalAction(nullptr),
      m_darkThemeAction(nullptr),
      m_lightThemeAction(nullptr),
      m_pendingCommitFollowUp(CommitFollowUp::None),
      m_busy(false)
{
    // 构造顺序保持为：动作/菜单 -> 中央视图和 Dock -> 信号 -> 持久化状态。
    // 这样 restoreState 能找到所有带稳定 objectName 的控件。
    setWindowTitle(QStringLiteral("Git Manager"));
    setMinimumSize(900, 650);
    resize(1280, 820);

    createActions();
    createMenus();
    createToolBar();
    createCentralWidget();
    createTerminalDock();
    createStatusBar();
    connectManagerSignals();
    restoreApplicationState();

    // 设置默认分割比例：40% 变更区，60% 提交历史
    if (QSplitter *splitter = findChild<QSplitter *>(QStringLiteral("mainSplitter"))) {
        splitter->setStretchFactor(0, 2);
        splitter->setStretchFactor(1, 3);
    }
    setThemeActions();
    updateRepositoryActions();

    m_repositoryManager->checkGitVersion();

    QSettings settings;
    const QString lastRepository = settings.value(QStringLiteral("repository/lastPath")).toString();
    if (!lastRepository.isEmpty() && QFileInfo(lastRepository).isDir()) {
        QTimer::singleShot(0, this, [this, lastRepository]() {
            m_repositoryManager->openRepository(lastRepository);
        });
    }
}

void MainWindow::closeEvent(QCloseEvent *event)
{
    QSettings settings;
    settings.setValue(QStringLiteral("window/geometry"), saveGeometry());
    settings.setValue(QStringLiteral("window/state"), saveState());
    if (m_serverManager->isRunning()) {
        m_serverManager->stop();
    }
    QMainWindow::closeEvent(event);
}

void MainWindow::createActions()
{
    // QAction 是菜单和工具栏共享的唯一命令入口，避免同一操作维护两套槽函数。
    m_createRepositoryAction = new QAction(
                style()->standardIcon(QStyle::SP_FileDialogNewFolder),
                QStringLiteral("新建仓库…"), this);
    m_createRepositoryAction->setShortcut(QKeySequence::New);
    m_openAction = new QAction(style()->standardIcon(QStyle::SP_DirOpenIcon),
                               QStringLiteral("打开仓库…"), this);
    m_openAction->setShortcut(QKeySequence::Open);
    // 克隆图标在 setThemeActions() 中使用 VS Code Codicon 的 repo-clone 字形生成，
    // 以便深色/浅色主题切换时同步调整图标前景色。
    m_cloneAction = new QAction(QStringLiteral("克隆仓库…"), this);
    m_refreshAction = new QAction(style()->standardIcon(QStyle::SP_BrowserReload),
                                  QStringLiteral("刷新"), this);
    m_refreshAction->setShortcut(Qt::Key_F5);
    m_commitAction = new QAction(QStringLiteral("提交"), this);
    m_stageAllAction = new QAction(QStringLiteral("全部暂存"), this);
    m_unstageAllAction = new QAction(QStringLiteral("全部取消暂存"), this);
    m_fetchAction = new QAction(style()->standardIcon(QStyle::SP_ArrowDown),
                                QStringLiteral("Fetch"), this);
    m_pullAction = new QAction(style()->standardIcon(QStyle::SP_ArrowDown),
                               QStringLiteral("Pull"), this);
    m_pushAction = new QAction(style()->standardIcon(QStyle::SP_ArrowUp),
                               QStringLiteral("Push"), this);
    m_addRemoteAction = new QAction(style()->standardIcon(QStyle::SP_DriveNetIcon),
                                    QStringLiteral("新增远端仓库…"), this);
    m_deployAction = new QAction(style()->standardIcon(QStyle::SP_DriveNetIcon),
                                 QStringLiteral("一键部署服务端…"), this);
    m_deploymentsAction = new QAction(QStringLiteral("已部署仓库…"), this);
    m_newBranchAction = new QAction(QStringLiteral("新建分支…"), this);
    m_mergeBranchAction = new QAction(QStringLiteral("合并分支…"), this);
    m_deleteBranchAction = new QAction(QStringLiteral("删除分支…"), this);
    m_terminalAction = new QAction(QStringLiteral("终端"), this);
    m_terminalAction->setCheckable(true);
    m_terminalAction->setChecked(true);
    m_terminalAction->setShortcut(QKeySequence(Qt::CTRL | Qt::Key_QuoteLeft));
    m_terminalAction->setShortcutContext(Qt::ApplicationShortcut);

    m_darkThemeAction = new QAction(QStringLiteral("深色"), this);
    m_lightThemeAction = new QAction(QStringLiteral("浅色"), this);
    m_darkThemeAction->setCheckable(true);
    m_lightThemeAction->setCheckable(true);

    m_repositoryActions << m_refreshAction << m_commitAction
                        << m_stageAllAction << m_unstageAllAction
                        << m_fetchAction << m_pullAction << m_pushAction << m_addRemoteAction
                        << m_newBranchAction << m_mergeBranchAction << m_deleteBranchAction;

    connect(m_createRepositoryAction, &QAction::triggered,
            this, &MainWindow::createRepository);
    connect(m_openAction, &QAction::triggered, this, &MainWindow::chooseRepository);
    connect(m_cloneAction, &QAction::triggered, this, &MainWindow::cloneRepository);
    connect(m_refreshAction, &QAction::triggered, m_repositoryManager,
            &GitRepositoryManager::refresh);
    connect(m_commitAction, &QAction::triggered, this, &MainWindow::commitChanges);
    connect(m_stageAllAction, &QAction::triggered, m_repositoryManager,
            &GitRepositoryManager::stageAll);
    connect(m_unstageAllAction, &QAction::triggered, m_repositoryManager,
            &GitRepositoryManager::unstageAll);
    // Fetch、Pull 与 Push 都先让用户确认来源/目标仓库，避免隐式依赖旧 upstream。
    connect(m_fetchAction, &QAction::triggered,
            this, &MainWindow::promptForFetchRemote);
    connect(m_pullAction, &QAction::triggered,
            this, &MainWindow::promptForPullRemote);
    // Push 是一个需要明确目标仓库的操作。无论工具栏还是菜单触发同一个 QAction，
    // 都先显示远端仓库窗口，避免直接执行 git push 后才用英文错误补救。
    connect(m_pushAction, &QAction::triggered,
            this, &MainWindow::promptForPushRemote);
    connect(m_addRemoteAction, &QAction::triggered,
            this, &MainWindow::addRemoteRepository);
    connect(m_deployAction, &QAction::triggered, this, &MainWindow::deployRepository);
    connect(m_deploymentsAction, &QAction::triggered, this, &MainWindow::showDeployments);
    connect(m_newBranchAction, &QAction::triggered, this, &MainWindow::createBranch);
    connect(m_mergeBranchAction, &QAction::triggered, this, &MainWindow::mergeBranch);
    connect(m_deleteBranchAction, &QAction::triggered, this, &MainWindow::deleteBranch);
    connect(m_terminalAction, &QAction::toggled, this, [this](bool visible) {
        if (!m_terminalDock) {
            return;
        }
        m_terminalDock->setVisible(visible);
        if (visible) {
            m_terminalDock->raise();
            m_terminalWidget->focusCommandInput();
        }
    });
    connect(m_darkThemeAction, &QAction::triggered, this, [this]() {
        m_themeManager->applyTheme(ThemeManager::Theme::Dark);
    });
    connect(m_lightThemeAction, &QAction::triggered, this, [this]() {
        m_themeManager->applyTheme(ThemeManager::Theme::Light);
    });
}

void MainWindow::createMenus()
{
    QMenu *fileMenu = menuBar()->addMenu(QStringLiteral("文件"));
    fileMenu->addAction(m_createRepositoryAction);
    fileMenu->addAction(m_openAction);
    fileMenu->addAction(m_cloneAction);
    fileMenu->addSeparator();
    fileMenu->addAction(m_deployAction);
    fileMenu->addAction(m_deploymentsAction);
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("退出"), qApp, &QApplication::quit,
                        QKeySequence::Quit);

    QMenu *repositoryMenu = menuBar()->addMenu(QStringLiteral("仓库"));
    repositoryMenu->addAction(m_refreshAction);
    repositoryMenu->addSeparator();
    repositoryMenu->addAction(m_stageAllAction);
    repositoryMenu->addAction(m_unstageAllAction);
    repositoryMenu->addSeparator();
    repositoryMenu->addAction(m_addRemoteAction);
    repositoryMenu->addSeparator();
    repositoryMenu->addAction(m_fetchAction);
    repositoryMenu->addAction(m_pullAction);
    repositoryMenu->addAction(m_pushAction);

    QMenu *branchMenu = menuBar()->addMenu(QStringLiteral("分支"));
    branchMenu->addAction(m_newBranchAction);
    branchMenu->addAction(m_mergeBranchAction);
    branchMenu->addAction(m_deleteBranchAction);

    QMenu *viewMenu = menuBar()->addMenu(QStringLiteral("视图"));
    viewMenu->addAction(m_terminalAction);
    viewMenu->addSeparator();
    QMenu *themeMenu = viewMenu->addMenu(QStringLiteral("主题"));
    QActionGroup *themeGroup = new QActionGroup(this);
    themeGroup->setExclusive(true);
    themeGroup->addAction(m_darkThemeAction);
    themeGroup->addAction(m_lightThemeAction);
    themeMenu->addAction(m_darkThemeAction);
    themeMenu->addAction(m_lightThemeAction);

    QMenu *helpMenu = menuBar()->addMenu(QStringLiteral("帮助"));
    helpMenu->addAction(QStringLiteral("关于"), this, [this]() {
        QMessageBox::about(this,
                           QStringLiteral("关于 Git Manager"),
                           QStringLiteral("Git Manager 1.0\n"
                                          "基于 Qt 5.12.12 的跨平台 Git 图形管理工具。"));
    });
}

void MainWindow::createToolBar()
{
    QToolBar *toolBar = addToolBar(QStringLiteral("主工具栏"));
    toolBar->setObjectName(QStringLiteral("mainToolBar"));
    toolBar->setMovable(false);
    toolBar->setToolButtonStyle(Qt::ToolButtonIconOnly);
    toolBar->addAction(m_createRepositoryAction);
    toolBar->addAction(m_openAction);
    toolBar->addAction(m_cloneAction);
    toolBar->addAction(m_refreshAction);
    toolBar->addSeparator();
    toolBar->addAction(m_fetchAction);
    toolBar->addAction(m_pullAction);
    toolBar->addAction(m_pushAction);
    toolBar->addSeparator();
    toolBar->addAction(m_deployAction);

    QWidget *spacer = new QWidget(toolBar);
    spacer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    toolBar->addWidget(spacer);
    toolBar->addWidget(new QLabel(QStringLiteral("分支："), toolBar));
    m_branchCombo = new QComboBox(toolBar);
    m_branchCombo->setMinimumWidth(180);
    m_branchCombo->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
    toolBar->addWidget(m_branchCombo);

    connect(m_branchCombo,
            static_cast<void (QComboBox::*)(const QString &)>(&QComboBox::activated),
            m_repositoryManager,
            &GitRepositoryManager::checkoutBranch);
}

void MainWindow::createCentralWidget()
{
    // 中央区域采用垂直 QSplitter：上方显示工作区更改，下方显示提交图表。
    QWidget *central = new QWidget(this);
    QVBoxLayout *centralLayout = new QVBoxLayout(central);
    centralLayout->setContentsMargins(0, 0, 0, 0);
    centralLayout->setSpacing(0);

    QSplitter *splitter = new QSplitter(Qt::Vertical, central);
    splitter->setObjectName(QStringLiteral("mainSplitter"));
    splitter->setChildrenCollapsible(false);

    QWidget *changesPanel = new QWidget(splitter);
    changesPanel->setObjectName(QStringLiteral("panel"));
    QVBoxLayout *changesLayout = new QVBoxLayout(changesPanel);
    changesLayout->setContentsMargins(12, 10, 12, 8);
    changesLayout->setSpacing(8);

    QHBoxLayout *repositoryHeader = new QHBoxLayout;
    repositoryHeader->setSpacing(2);
    QLabel *sourceControlTitle = new QLabel(QStringLiteral("更改"), changesPanel);
    sourceControlTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_repositoryLabel = new QLabel(QStringLiteral("未打开仓库"), changesPanel);
    m_repositoryLabel->setObjectName(QStringLiteral("secondaryLabel"));
    m_repositoryLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    repositoryHeader->addWidget(sourceControlTitle);
    repositoryHeader->addWidget(m_repositoryLabel, 1);

    // 顶部动作使用图标按钮，和 VS Code 的源代码管理标题栏保持一致。
    // QAction 仍是唯一命令源，因此按钮、菜单和工具栏不会出现行为分叉。
    QToolButton *commitChangesButton = new QToolButton(changesPanel);
    commitChangesButton->setObjectName(QStringLiteral("changesActionButton"));
    commitChangesButton->setAutoRaise(true);
    commitChangesButton->setDefaultAction(m_commitAction);
    commitChangesButton->setToolTip(QStringLiteral("提交更改"));

    m_stageAllButton = new QToolButton(changesPanel);
    m_stageAllButton->setObjectName(QStringLiteral("changesActionButton"));
    m_stageAllButton->setAutoRaise(true);
    m_stageAllButton->setDefaultAction(m_stageAllAction);
    m_stageAllButton->setToolTip(QStringLiteral("全部暂存"));

    m_unstageAllButton = new QToolButton(changesPanel);
    m_unstageAllButton->setObjectName(QStringLiteral("changesActionButton"));
    m_unstageAllButton->setAutoRaise(true);
    m_unstageAllButton->setDefaultAction(m_unstageAllAction);
    m_unstageAllButton->setToolTip(QStringLiteral("全部取消暂存"));

    QToolButton *refreshChangesButton = new QToolButton(changesPanel);
    refreshChangesButton->setObjectName(QStringLiteral("changesActionButton"));
    refreshChangesButton->setAutoRaise(true);
    refreshChangesButton->setDefaultAction(m_refreshAction);
    refreshChangesButton->setToolTip(QStringLiteral("刷新更改"));

    repositoryHeader->addWidget(commitChangesButton);
    repositoryHeader->addWidget(m_stageAllButton);
    repositoryHeader->addWidget(m_unstageAllButton);
    repositoryHeader->addWidget(refreshChangesButton);
    changesLayout->addLayout(repositoryHeader);

    m_commitEdit = new QPlainTextEdit(changesPanel);
    m_commitEdit->setObjectName(QStringLiteral("commitMessageEdit"));
    m_commitEdit->setPlaceholderText(QStringLiteral("消息（Ctrl+Enter 提交）"));
    m_commitEdit->setMinimumHeight(36);
    m_commitEdit->setMaximumHeight(48);
    changesLayout->addWidget(m_commitEdit);

    m_commitButton = new QPushButton(QStringLiteral("提交"), changesPanel);
    m_commitButton->setObjectName(QStringLiteral("commitSplitButton"));
    m_commitButton->setMinimumHeight(32);
    m_commitButton->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);

    // 右侧下拉按钮保留提交区域的扩展入口，菜单中的命令复用已有 QAction。
    QToolButton *commitOptionsButton = new QToolButton(changesPanel);
    commitOptionsButton->setObjectName(QStringLiteral("commitOptionsButton"));
    commitOptionsButton->setArrowType(Qt::DownArrow);
    commitOptionsButton->setToolTip(QStringLiteral("提交选项"));
    commitOptionsButton->setPopupMode(QToolButton::InstantPopup);
    QMenu *commitMenu = new QMenu(commitOptionsButton);
    // 下拉菜单按 VS Code 的样式仅显示命令文字；标题栏中的 m_commitAction
    // 继续保留 Codicon 提交图标，两处入口最终调用同一提交逻辑。
    commitMenu->addAction(QStringLiteral("提交"),
                          this,
                          &MainWindow::commitChanges);
    commitMenu->addAction(QStringLiteral("提交(修改)"),
                          this,
                          &MainWindow::amendCommit);
    commitMenu->addSeparator();
    commitMenu->addAction(QStringLiteral("提交和推送"),
                          this,
                          &MainWindow::commitAndPush);
    commitMenu->addAction(QStringLiteral("提交和同步"),
                          this,
                          &MainWindow::commitAndSync);
    commitOptionsButton->setMenu(commitMenu);
    QHBoxLayout *commitLayout = new QHBoxLayout;
    commitLayout->setSpacing(0);
    commitLayout->setContentsMargins(0, 0, 0, 0);
    commitLayout->addWidget(m_commitButton, 1);
    commitLayout->addWidget(commitOptionsButton);
    changesLayout->addLayout(commitLayout);

    QHBoxLayout *changesHeader = new QHBoxLayout;
    QLabel *changesTitle = new QLabel(QStringLiteral("更改"), changesPanel);
    changesTitle->setObjectName(QStringLiteral("subsectionTitle"));
    m_changeCountLabel = new QLabel(QStringLiteral("0"), changesPanel);
    m_changeCountLabel->setObjectName(QStringLiteral("countBadge"));
    changesHeader->addWidget(changesTitle);
    changesHeader->addWidget(m_changeCountLabel);
    changesHeader->addStretch();
    changesLayout->addLayout(changesHeader);

    m_fileTree = new QTreeView(changesPanel);
    m_fileTree->setObjectName(QStringLiteral("fileTree"));
    m_fileTree->setModel(m_fileModel);
    m_fileTree->setRootIsDecorated(true);
    m_fileTree->setAlternatingRowColors(false);
    m_fileTree->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_fileTree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_fileTree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_fileTree->setUniformRowHeights(true);
    m_fileTree->setIndentation(16);
    m_fileTree->setHeaderHidden(true);
    m_fileTree->header()->setStretchLastSection(false);
    m_fileTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_fileTree->setColumnHidden(1, true);
    m_fileTree->header()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_fileTree->setColumnWidth(2, 28);
    changesLayout->addWidget(m_fileTree, 1);

    QWidget *graphPanel = new QWidget(splitter);
    graphPanel->setObjectName(QStringLiteral("panel"));
    QVBoxLayout *graphLayout = new QVBoxLayout(graphPanel);
    graphLayout->setContentsMargins(12, 8, 12, 10);
    graphLayout->setSpacing(6);

    QHBoxLayout *graphHeader = new QHBoxLayout;
    QLabel *graphTitle = new QLabel(QStringLiteral("图表"), graphPanel);
    graphTitle->setObjectName(QStringLiteral("sectionTitle"));
    m_loadMoreButton = new QPushButton(QStringLiteral("加载更多"), graphPanel);
    m_loadMoreButton->setFlat(true);
    graphHeader->addWidget(graphTitle);
    graphHeader->addStretch();
    graphHeader->addWidget(m_loadMoreButton);
    graphLayout->addLayout(graphHeader);

    m_commitTree = new QTreeView(graphPanel);
    m_commitTree->setObjectName(QStringLiteral("commitTree"));
    m_commitTree->setHeaderHidden(true);
    m_commitTree->setRootIsDecorated(true);
    m_commitTree->setItemsExpandable(true);
    m_commitTree->setExpandsOnDoubleClick(false);
    m_commitTree->setIndentation(18);
    m_commitTree->setUniformRowHeights(false);
    m_commitTree->setModel(m_commitModel);
    m_commitTree->setItemDelegate(new CommitGraphDelegate(m_commitTree));
    m_commitTree->setContextMenuPolicy(Qt::CustomContextMenu);
    graphLayout->addWidget(m_commitTree, 1);

    splitter->addWidget(changesPanel);
    splitter->addWidget(graphPanel);
    splitter->setStretchFactor(0, 3);
    splitter->setStretchFactor(1, 2);
    splitter->setSizes(QList<int>() << 500 << 300);
    centralLayout->addWidget(splitter);
    setCentralWidget(central);

    connect(m_commitButton, &QPushButton::clicked, this, &MainWindow::commitChanges);
    QShortcut *commitShortcut = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), this);
    connect(commitShortcut, &QShortcut::activated, this, &MainWindow::commitChanges);
    connect(m_fileTree, &QTreeView::customContextMenuRequested,
            this, &MainWindow::showFileContextMenu);
    // 文件节点双击统一进入差异查看器；未跟踪文件显示新增内容，已跟踪文件调用 git diff。
    connect(m_fileTree, &QTreeView::doubleClicked, this, [this](const QModelIndex &index) {
        if (m_fileModel->isFileIndex(index)) {
            showDiff(m_fileModel->statusAt(index));
        }
    });
    connect(m_commitTree, &QTreeView::customContextMenuRequested,
            this, &MainWindow::showCommitContextMenu);
    connect(m_commitTree, &QTreeView::doubleClicked, this, [this](const QModelIndex &index) {
        const CommitInfo commit = m_commitModel->commitAt(index);
        if (commit.hash.isEmpty()) {
            return;
        }

        if (m_commitModel->isCommitIndex(index)) {
            if (index.data(CommitModel::FilesLoadingRole).toBool()) {
                return;
            }
            if (index.data(CommitModel::FilesLoadedRole).toBool()) {
                if (m_commitModel->rowCount(index) == 0) {
                    statusBar()->showMessage(QStringLiteral("该提交没有可显示的文件变更。"),
                                             5000);
                    return;
                }
                m_commitTree->setExpanded(index, !m_commitTree->isExpanded(index));
                return;
            }

            m_commitModel->setFilesLoading(commit.hash, true);
            const QString parentHash = commit.parents.isEmpty()
                    ? QString() : commit.parents.constFirst();
            m_repositoryManager->requestCommitFiles(commit.hash, parentHash);
            return;
        }

        const CommitFileChange change = m_commitModel->fileChangeAt(index);
        const QString parentHash = commit.parents.isEmpty()
                ? QString() : commit.parents.constFirst();
        m_repositoryManager->requestCommitFileDiff(commit.hash, parentHash, change);
    });
    connect(m_loadMoreButton, &QPushButton::clicked,
            m_repositoryManager, &GitRepositoryManager::loadMoreHistory);
}

void MainWindow::createTerminalDock()
{
    // 使用 QDockWidget 构建与 VS Code 相似的底部工具区域。对象名必须稳定，
    // QMainWindow::saveState/restoreState 才能恢复终端高度、位置和可见状态。
    m_terminalDock = new QDockWidget(QStringLiteral("终端"), this);
    m_terminalDock->setObjectName(QStringLiteral("terminalDock"));
    m_terminalDock->setAllowedAreas(Qt::BottomDockWidgetArea);
    m_terminalDock->setFeatures(QDockWidget::DockWidgetClosable
                                | QDockWidget::DockWidgetMovable
                                | QDockWidget::DockWidgetFloatable);
    m_terminalDock->setMinimumHeight(140);

    m_terminalWidget = new GitTerminalWidget(m_terminalDock);
    m_terminalDock->setWidget(m_terminalWidget);
    addDockWidget(Qt::BottomDockWidgetArea, m_terminalDock);
    resizeDocks(QList<QDockWidget *>() << m_terminalDock,
                QList<int>() << 230,
                Qt::Vertical);

    connect(m_terminalDock, &QDockWidget::visibilityChanged,
            this, [this](bool visible) {
        const QSignalBlocker blocker(m_terminalAction);
        m_terminalAction->setChecked(visible);
    });
    connect(m_terminalWidget, &GitTerminalWidget::commandSubmitted,
            m_repositoryManager, &GitRepositoryManager::executeTerminalCommand);
    connect(m_repositoryManager, &GitRepositoryManager::terminalCommandRejected,
            this, [this](const QString &message) {
        m_terminalWidget->appendSystemMessage(message, true);
        if (!m_terminalDock->isVisible()) {
            m_terminalDock->show();
        }
    });

    // GitCommandLogger 汇集所有 GitService 实例，因此裸仓库部署等对话框中
    // 触发的命令也会保留在主终端，不会随着临时业务对象销毁而丢失。
    GitCommandLogger *logger = GitCommandLogger::instance();
    connect(logger, &GitCommandLogger::commandStarted,
            m_terminalWidget, &GitTerminalWidget::appendCommand);
    connect(logger, &GitCommandLogger::commandOutput,
            m_terminalWidget, &GitTerminalWidget::appendOutput);
    connect(logger, &GitCommandLogger::commandFinished,
            m_terminalWidget, &GitTerminalWidget::finishCommand);
}

void MainWindow::createStatusBar()
{
    m_gitVersionLabel = new QLabel(QStringLiteral("正在检查 Git…"), this);
    m_progressBar = new QProgressBar(this);
    m_progressBar->setRange(0, 0);
    m_progressBar->setFixedWidth(120);
    m_progressBar->setTextVisible(false);
    m_progressBar->setVisible(false);
    statusBar()->addWidget(m_gitVersionLabel);
    statusBar()->addPermanentWidget(m_progressBar);
    statusBar()->showMessage(QStringLiteral("就绪"));
}

void MainWindow::connectManagerSignals()
{
    // 这里集中完成业务层到视图层的连接。业务对象不直接持有 QWidget，便于测试和复用。
    connect(m_repositoryManager, &GitRepositoryManager::gitVersionReady,
            this, [this](const QString &version) {
        m_gitVersionLabel->setText(QStringLiteral("%1 · %2")
                                   .arg(version, PlatformUtils::platformName()));
    });
    connect(m_repositoryManager, &GitRepositoryManager::repositoryOpened,
            this, [this](const QString &path) {
        m_repositoryLabel->setText(path);
        m_repositoryLabel->setToolTip(path);
        QSettings().setValue(QStringLiteral("repository/lastPath"), path);
        updateRepositoryActions();
        statusBar()->showMessage(QStringLiteral("已打开仓库：%1").arg(path), 5000);
    });
    connect(m_repositoryManager, &GitRepositoryManager::repositoryCleared,
            this, [this]() {
        m_repositoryLabel->setText(QStringLiteral("未打开仓库"));
        m_fileModel->setStatuses(QList<GitFileStatus>());
        m_commitModel->setCommits(QList<CommitInfo>(), false);
        m_branchCombo->clear();
        updateRepositoryActions();
    });
    connect(m_repositoryManager, &GitRepositoryManager::statusUpdated,
            this, [this](const QList<GitFileStatus> &statuses, const QString &branch) {
        // 每次状态刷新都按路径重新计算数量，避免同一文件同时 staged/unstaged 时重复计数。
        m_fileModel->setStatuses(statuses);

        // Qt 5 在模型结构变化后可能重新计算 section；这里再次声明三列策略，确保
        // 文件名始终占满可用宽度，隐藏的路径列不会挤占显示空间。
        m_fileTree->setColumnHidden(1, true);
        m_fileTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        m_fileTree->header()->setSectionResizeMode(2, QHeaderView::Fixed);
        m_fileTree->setColumnWidth(2, 28);
        m_fileTree->expandAll();
        QSet<QString> paths;
        for (const GitFileStatus &status : statuses) {
            paths.insert(status.path);
        }
        m_changeCountLabel->setText(QString::number(paths.size()));
        if (!branch.isEmpty()) {
            setWindowTitle(QStringLiteral("Git Manager - %1 [%2]")
                           .arg(QFileInfo(m_repositoryManager->repositoryPath()).fileName(), branch));
        }
    });
    connect(m_repositoryManager, &GitRepositoryManager::branchesUpdated,
            this, [this](const QStringList &branches, const QString &current) {
        m_branches = branches;
        const QSignalBlocker blocker(m_branchCombo);
        m_branchCombo->clear();
        m_branchCombo->addItems(branches);
        const int currentIndex = m_branchCombo->findText(current);
        if (currentIndex >= 0) {
            m_branchCombo->setCurrentIndex(currentIndex);
        }
    });
    connect(m_repositoryManager, &GitRepositoryManager::commitsUpdated,
            this, [this](const QList<CommitInfo> &commits, bool append, bool hasMore) {
        m_commitModel->setCommits(commits, append);
        m_loadMoreButton->setEnabled(hasMore);
        m_loadMoreButton->setVisible(hasMore || append);
    });
    connect(m_repositoryManager, &GitRepositoryManager::commitFilesReady,
            this, [this](const QString &hash,
                         const QList<CommitFileChange> &files) {
        const QModelIndex commitIndex = m_commitModel->setCommitFiles(hash, files);
        if (!commitIndex.isValid()) {
            return;
        }
        if (files.isEmpty()) {
            statusBar()->showMessage(QStringLiteral("该提交没有可显示的文件变更。"), 5000);
        } else {
            m_commitTree->expand(commitIndex);
            statusBar()->showMessage(QStringLiteral("已读取 %1 个文件变更。")
                                     .arg(files.size()), 5000);
        }
    });
    connect(m_repositoryManager, &GitRepositoryManager::commitFilesFailed,
            this, [this](const QString &hash, const QString &) {
        m_commitModel->setFilesLoading(hash, false);
    });
    connect(m_repositoryManager, &GitRepositoryManager::diffReady,
            this, [this](const QString &title, const QString &content, bool truncated) {
        DiffDialog dialog(title, content, truncated, this);
        dialog.exec();
    });
    connect(m_repositoryManager, &GitRepositoryManager::commitDetailsReady,
            this, [this](const QString &title, const QString &content, bool truncated) {
        DiffDialog dialog(title, content, truncated, this);
        dialog.exec();
    });
    connect(m_repositoryManager, &GitRepositoryManager::commitFileDiffReady,
            this,
            [this](const QString &title,
                   const QString &oldLabel,
                   const QString &newLabel,
                   const QString &content,
                   bool truncated) {
        CommitFileDiffDialog dialog(title,
                                    oldLabel,
                                    newLabel,
                                    content,
                                    truncated,
                                    this);
        dialog.exec();
    });
    connect(m_repositoryManager, &GitRepositoryManager::cloneCompleted,
            this, [this](const QString &targetPath) {
        m_repositoryManager->openRepository(targetPath);
    });
    connect(m_repositoryManager, &GitRepositoryManager::sshAuthenticationRequired,
            this,
            [this](const QString &repositoryUrl,
                   const QString &targetPath,
                   const QString &errorMessage,
                   const QString &previousPrivateKey) {
        statusBar()->showMessage(QStringLiteral("SSH 身份验证失败，请重新选择认证信息。"),
                                 10000);
        // 等管理器完成旧请求的 busy 状态更新后再进入模态对话框，避免嵌套事件循环
        // 中立即启动第二条 clone 命令。
        QTimer::singleShot(
                    0,
                    this,
                    [this, repositoryUrl, targetPath, errorMessage, previousPrivateKey]() {
            SshAuthenticationDialog dialog(repositoryUrl,
                                           errorMessage,
                                           previousPrivateKey,
                                           this);
            if (dialog.exec() == QDialog::Accepted) {
                m_repositoryManager->cloneRepository(repositoryUrl,
                                                     targetPath,
                                                     dialog.privateKeyPath());
            } else {
                statusBar()->showMessage(QStringLiteral("已取消 SSH 认证和克隆。"), 6000);
            }
        });
    });
    connect(m_repositoryManager, &GitRepositoryManager::operationSucceeded,
            this, [this](const QString &operation, const QString &message) {
        statusBar()->showMessage(message, 6000);
        if (operation == QStringLiteral("提交")
                || operation == QStringLiteral("修改提交")) {
            m_commitEdit->clear();
        }

        if (operation == QStringLiteral("提交")) {
            if (m_pendingCommitFollowUp == CommitFollowUp::PushAfterCommit) {
                m_pendingCommitFollowUp = CommitFollowUp::None;
                // 使用零延时队列退出当前完成回调后再启动下一条命令，避免嵌套处理
                // GitService 的完成信号。
                QTimer::singleShot(0, this, [this]() {
                    promptForPushRemote();
                });
            } else if (m_pendingCommitFollowUp == CommitFollowUp::PullAfterCommit) {
                m_pendingCommitFollowUp = CommitFollowUp::PushAfterPull;
                QTimer::singleShot(0, this, [this]() {
                    promptForPullRemote();
                });
            }
        } else if (operation == QStringLiteral("Pull")
                   && m_pendingCommitFollowUp == CommitFollowUp::PushAfterPull) {
            m_pendingCommitFollowUp = CommitFollowUp::None;
            QTimer::singleShot(0, this, [this]() {
                promptForPushRemote();
            });
        }
        if (operation == QStringLiteral("删除分支")) {
            m_pendingDeleteBranch.clear();
        }
    });
    connect(m_repositoryManager, &GitRepositoryManager::operationError,
            this, [this](const QString &operation, const QString &message) {
        statusBar()->showMessage(QStringLiteral("%1失败：%2").arg(operation, message), 10000);
        if (operation == QStringLiteral("提交")
                || operation == QStringLiteral("修改提交")
                || (operation == QStringLiteral("Pull")
                    && m_pendingCommitFollowUp == CommitFollowUp::PushAfterPull)
                || (operation == QStringLiteral("设置拉取远端")
                    && m_pendingCommitFollowUp == CommitFollowUp::PushAfterPull)) {
            // 任一步失败都终止组合操作，禁止继续 Push，确保远端不会收到半完成流程。
            m_pendingCommitFollowUp = CommitFollowUp::None;
        }

        if (operation == QStringLiteral("Push")
                && isMissingPushDestinationError(message)) {
            // 原始英文错误对普通用户缺少可操作性。退出 Git 完成回调后再打开设置
            // 对话框，避免在 GitRepositoryManager 更新 busy 状态期间进入嵌套事件循环。
            statusBar()->showMessage(QStringLiteral("Push失败：当前仓库尚未设置推送远端。"),
                                     10000);
            QTimer::singleShot(0, this, [this]() {
                promptForPushRemote();
            });
            return;
        }

        const bool isUnmergedBranchDelete =
                operation == QStringLiteral("删除分支")
                && !m_pendingDeleteBranch.isEmpty()
                && message.contains(QStringLiteral("not fully merged"), Qt::CaseInsensitive);
        if (isUnmergedBranchDelete) {
            const QString branch = m_pendingDeleteBranch;
            const QMessageBox::StandardButton answer = QMessageBox::warning(
                        this,
                        QStringLiteral("强制删除分支"),
                        QStringLiteral("分支“%1”还没有完全合并。\n\n"
                                       "强制删除会移除该分支指针，分支上未合并的提交可能不再容易找回。\n"
                                       "确定要强制删除吗？")
                        .arg(branch),
                        QMessageBox::Yes | QMessageBox::No,
                        QMessageBox::No);
            if (answer == QMessageBox::Yes) {
                m_repositoryManager->deleteBranch(branch, true);
            } else {
                m_pendingDeleteBranch.clear();
            }
            return;
        }
        if (operation == QStringLiteral("删除分支")) {
            m_pendingDeleteBranch.clear();
        }
        if (operation == QStringLiteral("合并分支")) {
            m_repositoryManager->refresh();
            const bool mergeConflict = message.contains(QStringLiteral("CONFLICT"),
                                                         Qt::CaseInsensitive)
                    || message.contains(QStringLiteral("conflict"), Qt::CaseInsensitive)
                    || message.contains(QStringLiteral("Automatic merge failed"),
                                        Qt::CaseInsensitive)
                    || message.contains(QStringLiteral("unmerged"), Qt::CaseInsensitive);
            if (mergeConflict) {
                // 合并冲突时 Git 会保留冲突状态。立即刷新文件树，让用户能从“冲突”分组
                // 继续处理；这里不自动执行 merge --abort，避免替用户丢掉冲突现场。
                QMessageBox::warning(
                            this,
                            QStringLiteral("合并未完成"),
                            QStringLiteral("Git 没有完成合并，可能存在冲突。请先处理“更改”中的冲突文件，"
                                           "解决后提交；如需撤销本次合并，请在终端执行 git merge --abort。\n\n%1")
                            .arg(message));
            } else {
                QMessageBox::critical(this,
                                       QStringLiteral("合并分支失败"),
                                       message);
            }
            return;
        }
        if (operation != QStringLiteral("读取提交历史")) {
            QMessageBox::critical(this,
                                  QStringLiteral("%1失败").arg(operation),
                                  message);
        }
    });
    connect(m_repositoryManager, &GitRepositoryManager::busyChanged,
            this, [this](bool busy) {
        // busy 只控制不能并发的 GUI 操作；终端仍可保留输入，命令结果按日志编号显示。
        m_busy = busy;
        m_progressBar->setVisible(busy);
        updateRepositoryActions();
    });
    connect(m_themeManager, &ThemeManager::themeChanged,
            this, [this](ThemeManager::Theme) {
        setThemeActions();
        m_terminalWidget->refreshThemeColors();
    });
    connect(m_serverManager, &GitServerManager::serverError,
            this, [this](const QString &message) {
        statusBar()->showMessage(message, 10000);
    });
}

void MainWindow::restoreApplicationState()
{
    // 几何和 Dock 状态由 Qt 序列化，缺少旧版本数据时保留构造函数中的默认布局。
    QSettings settings;
    const QByteArray geometry = settings.value(QStringLiteral("window/geometry")).toByteArray();
    const QByteArray state = settings.value(QStringLiteral("window/state")).toByteArray();
    if (!geometry.isEmpty()) {
        restoreGeometry(geometry);
    }
    if (!state.isEmpty()) {
        restoreState(state);
    }
}

void MainWindow::chooseRepository()
{
    QSettings settings;
    const QString initial = m_repositoryManager->hasRepository()
            ? m_repositoryManager->repositoryPath()
            : settings.value(QStringLiteral("repository/lastBrowsePath")).toString();
    const QString directory = QFileDialog::getExistingDirectory(
                this, QStringLiteral("选择 Git 仓库"), initial);
    if (!directory.isEmpty()) {
        settings.setValue(QStringLiteral("repository/lastBrowsePath"), directory);
        m_repositoryManager->openRepository(directory);
    }
}

void MainWindow::createRepository()
{
    CreateRepositoryDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        m_repositoryManager->createRepository(dialog.targetPath(),
                                              dialog.initialBranch(),
                                              dialog.createReadme());
    }
}

void MainWindow::cloneRepository()
{
    CloneDialog dialog(this);
    if (dialog.exec() == QDialog::Accepted) {
        m_repositoryManager->cloneRepository(dialog.repositoryUrl(),
                                             dialog.targetPath(),
                                             dialog.selectedBranch());
    }
}

void MainWindow::addRemoteRepository()
{
    RemoteRepositoryDialog dialog(RemoteRepositoryDialog::Mode::Add,
                                  m_repositoryManager->currentBranch(),
                                  this);
    if (dialog.exec() == QDialog::Accepted) {
        m_repositoryManager->configureRemote(dialog.remoteName(), dialog.remoteUrl());
    }
}

void MainWindow::deployRepository()
{
    DeploymentWizard wizard(m_repositoryManager->repositoryPath(), m_serverManager, this);
    wizard.exec();
}

void MainWindow::showDeployments()
{
    DeploymentsDialog dialog(m_serverManager, this);
    dialog.exec();
}

void MainWindow::commitChanges()
{
    startCommit(CommitFollowUp::None);
}

void MainWindow::amendCommit()
{
    // 修改提交允许消息为空；此时 GitRepositoryManager 使用 --no-edit 保留原消息。
    m_pendingCommitFollowUp = CommitFollowUp::None;
    m_repositoryManager->amendCommit(m_commitEdit->toPlainText());
}

void MainWindow::commitAndPush()
{
    startCommit(CommitFollowUp::PushAfterCommit);
}

void MainWindow::commitAndSync()
{
    startCommit(CommitFollowUp::PullAfterCommit);
}

void MainWindow::startCommit(CommitFollowUp followUp)
{
    const QString message = m_commitEdit->toPlainText().trimmed();
    if (message.isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("提交"),
                             QStringLiteral("请输入提交信息。"));
        return;
    }
    m_pendingCommitFollowUp = followUp;
    m_repositoryManager->commit(message);
}

void MainWindow::promptForPushRemote()
{
    RemoteRepositoryDialog dialog(RemoteRepositoryDialog::Mode::Push,
                                  m_repositoryManager->currentBranch(),
                                  this);
    if (dialog.exec() == QDialog::Accepted) {
        m_repositoryManager->configurePushRemoteAndPush(
                    dialog.remoteName(),
                    dialog.remoteUrl());
    }
}

void MainWindow::promptForFetchRemote()
{
    RemoteRepositoryDialog dialog(RemoteRepositoryDialog::Mode::Fetch,
                                  m_repositoryManager->currentBranch(),
                                  this);
    if (dialog.exec() == QDialog::Accepted) {
        m_repositoryManager->configureFetchRemoteAndFetch(
                    dialog.remoteName(),
                    dialog.remoteUrl(),
                    dialog.remoteBranch());
    }
}

void MainWindow::promptForPullRemote()
{
    RemoteRepositoryDialog dialog(RemoteRepositoryDialog::Mode::Pull,
                                  m_repositoryManager->currentBranch(),
                                  this);
    if (dialog.exec() == QDialog::Accepted) {
        m_repositoryManager->configurePullRemoteAndPull(
                    dialog.remoteName(),
                    dialog.remoteUrl(),
                    dialog.remoteBranch());
    } else if (m_pendingCommitFollowUp == CommitFollowUp::PushAfterPull) {
        // “提交和同步”在 Pull 选择窗口被取消后必须终止，不能继续执行 Push。
        m_pendingCommitFollowUp = CommitFollowUp::None;
    }
}

void MainWindow::createBranch()
{
    bool accepted = false;
    const QString name = QInputDialog::getText(this,
                                               QStringLiteral("新建分支"),
                                               QStringLiteral("分支名称"),
                                               QLineEdit::Normal,
                                               QString(),
                                               &accepted).trimmed();
    if (accepted && !name.isEmpty()) {
        m_repositoryManager->createBranch(name);
    }
}

void MainWindow::mergeBranch()
{
    // 合并目标必须是非当前分支，避免把“当前分支合并到自身”交给 Git 后再弹出无效错误。
    QStringList candidates = m_branches;
    candidates.removeAll(m_repositoryManager->currentBranch());
    if (candidates.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("合并分支"),
                                 QStringLiteral("没有可以合并到当前分支的其他本地分支。"));
        return;
    }

    bool accepted = false;
    const QString branch = QInputDialog::getItem(
                this,
                QStringLiteral("合并分支"),
                QStringLiteral("选择要合并到“%1”的分支")
                .arg(m_repositoryManager->currentBranch()),
                candidates,
                0,
                false,
                &accepted);
    if (!accepted || branch.isEmpty()) {
        return;
    }

    const QMessageBox::StandardButton answer = QMessageBox::question(
                this,
                QStringLiteral("确认合并"),
                QStringLiteral("确定将分支“%1”合并到当前分支“%2”吗？")
                .arg(branch, m_repositoryManager->currentBranch()),
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        m_repositoryManager->mergeBranch(branch);
    }
}

void MainWindow::deleteBranch()
{
    // 先要求用户选择非当前分支，第一次使用安全删除；只有 Git 提示未合并时才询问强制删除。
    QStringList candidates = m_branches;
    candidates.removeAll(m_repositoryManager->currentBranch());
    if (candidates.isEmpty()) {
        QMessageBox::information(this,
                                 QStringLiteral("删除分支"),
                                 QStringLiteral("没有可以删除的非当前分支。"));
        return;
    }
    bool accepted = false;
    const QString branch = QInputDialog::getItem(this,
                                                 QStringLiteral("删除分支"),
                                                 QStringLiteral("选择分支"),
                                                 candidates,
                                                 0,
                                                 false,
                                                 &accepted);
    if (!accepted || branch.isEmpty()) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
                this,
                QStringLiteral("删除分支"),
                QStringLiteral("确定删除分支“%1”吗？未合并分支不会被强制删除。")
                .arg(branch));
    if (answer == QMessageBox::Yes) {
        m_pendingDeleteBranch = branch;
        m_repositoryManager->deleteBranch(branch);
    }
}

void MainWindow::showFileContextMenu(const QPoint &position)
{
    // 右键菜单只对文件节点生效，分组节点没有 GitFileStatus，避免误操作整个分组。
    const QModelIndex index = m_fileTree->indexAt(position);
    if (!m_fileModel->isFileIndex(index)) {
        return;
    }
    const GitFileStatus status = m_fileModel->statusAt(index);
    QMenu menu(this);
    if (status.category == FileCategory::Staged) {
        menu.addAction(QStringLiteral("取消暂存"), this, [this, status]() {
            m_repositoryManager->unstageFile(status);
        });
    } else {
        menu.addAction(QStringLiteral("暂存更改"), this, [this, status]() {
            m_repositoryManager->stageFile(status);
        });
    }
    menu.addAction(QStringLiteral("查看差异"), this, [this, status]() { showDiff(status); });
    menu.addSeparator();
    menu.addAction(QStringLiteral("打开所在目录"), this, [this, status]() {
        openFileLocation(status);
    });
    menu.addSeparator();
    QAction *discardAction = menu.addAction(QStringLiteral("丢弃更改"), this, [this, status]() {
        discardFile(status);
    });
    discardAction->setObjectName(QStringLiteral("dangerAction"));
    menu.exec(m_fileTree->viewport()->mapToGlobal(position));
}

void MainWindow::showCommitContextMenu(const QPoint &position)
{
    // 提交菜单使用模型中的完整哈希，复制和签出不依赖被截断的显示文本。
    const QModelIndex index = m_commitTree->indexAt(position);
    if (!m_commitModel->isCommitIndex(index)) {
        return;
    }
    const CommitInfo commit = m_commitModel->commitAt(index);
    if (commit.hash.isEmpty()) {
        return;
    }
    QMenu menu(this);
    menu.addAction(QStringLiteral("复制提交哈希"), this, [commit]() {
        QApplication::clipboard()->setText(commit.hash);
    });
    menu.addSeparator();
    menu.addAction(QStringLiteral("签出此提交"), this, [this, commit]() {
        const QMessageBox::StandardButton answer = QMessageBox::question(
                    this,
                    QStringLiteral("签出提交"),
                    QStringLiteral("签出 %1 将进入分离 HEAD 状态，确定继续吗？")
                    .arg(commit.shortHash()));
        if (answer == QMessageBox::Yes) {
            m_repositoryManager->checkoutCommit(commit.hash);
        }
    });
    menu.exec(m_commitTree->viewport()->mapToGlobal(position));
}

void MainWindow::showDiff(const GitFileStatus &status)
{
    if (status.category == FileCategory::Untracked) {
        showUntrackedFile(status);
    } else {
        m_repositoryManager->requestDiff(status);
    }
}

void MainWindow::showUntrackedFile(const GitFileStatus &status)
{
    const QString absolutePath = QDir(m_repositoryManager->repositoryPath()).filePath(status.path);
    QFile file(absolutePath);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this,
                             QStringLiteral("查看文件"),
                             QStringLiteral("无法读取文件：%1").arg(file.errorString()));
        return;
    }

    const qint64 displayLimit = 512 * 1024;
    const QByteArray data = file.read(displayLimit);
    const bool truncated = file.size() > displayLimit;
    if (data.contains('\0')) {
        DiffDialog dialog(QStringLiteral("未跟踪文件 - %1").arg(status.path),
                          QStringLiteral("这是一个二进制文件，未显示文本内容。\n大小：%1 字节")
                          .arg(file.size()),
                          false,
                          this);
        dialog.exec();
        return;
    }

    const QStringList lines = QString::fromUtf8(data).split(QLatin1Char('\n'));
    QString content;
    content.reserve(data.size() + lines.size());
    for (const QString &line : lines) {
        content.append(QLatin1Char('+'));
        content.append(line);
        content.append(QLatin1Char('\n'));
    }
    DiffDialog dialog(QStringLiteral("未跟踪文件 - %1").arg(status.path),
                      content,
                      truncated,
                      this);
    dialog.exec();
}

void MainWindow::discardFile(const GitFileStatus &status)
{
    const QString warning = status.category == FileCategory::Untracked
            ? QStringLiteral("未跟踪文件“%1”将被永久删除，且无法通过 Git 恢复。确定继续吗？")
              .arg(status.path)
            : QStringLiteral("文件“%1”的本地更改将被永久丢弃。确定继续吗？")
              .arg(status.path);
    const QMessageBox::StandardButton answer = QMessageBox::warning(
                this,
                QStringLiteral("丢弃更改"),
                warning,
                QMessageBox::Yes | QMessageBox::No,
                QMessageBox::No);
    if (answer == QMessageBox::Yes) {
        m_repositoryManager->discardFile(status);
    }
}

void MainWindow::openFileLocation(const GitFileStatus &status)
{
    const QString absolutePath = QDir(m_repositoryManager->repositoryPath()).filePath(status.path);
    PlatformUtils::openInFileManager(absolutePath);
}

void MainWindow::updateRepositoryActions()
{
    // 仓库动作同时受“是否打开仓库”和“是否有后台请求”限制，避免状态尚未更新时重复提交。
    const bool enabled = m_repositoryManager->hasRepository() && !m_busy;
    for (QAction *action : m_repositoryActions) {
        action->setEnabled(enabled);
    }
    m_commitButton->setEnabled(enabled);
    m_stageAllButton->setEnabled(enabled);
    m_unstageAllButton->setEnabled(enabled);
    m_commitEdit->setEnabled(m_repositoryManager->hasRepository());
    m_branchCombo->setEnabled(enabled);
    m_loadMoreButton->setEnabled(enabled && m_loadMoreButton->isVisible());
    m_createRepositoryAction->setEnabled(!m_busy);
    m_openAction->setEnabled(!m_busy);
    m_cloneAction->setEnabled(!m_busy);
    m_deployAction->setEnabled(!m_busy);
    m_deploymentsAction->setEnabled(!m_busy);
}

void MainWindow::setThemeActions()
{
    const bool dark = m_themeManager->currentTheme() == ThemeManager::Theme::Dark;
    m_darkThemeAction->setChecked(dark);
    m_lightThemeAction->setChecked(!dark);

    const QColor actionColor(dark ? QStringLiteral("#C5C5C5")
                                  : QStringLiteral("#424242"));

    // 标题栏动作使用 VS Code Codicons：check=提交、add=全部暂存、remove=全部取消暂存。
    // 语义不同的动作不再共用勾号，用户可以仅凭图标区分操作。
    QIcon commitIcon = createCodiconIcon(0xEAB2, actionColor);
    QIcon stageAllIcon = createCodiconIcon(0xEA60, actionColor);
    QIcon unstageAllIcon = createCodiconIcon(0xEB3B, actionColor);
    if (commitIcon.isNull()) {
        commitIcon = style()->standardIcon(QStyle::SP_DialogApplyButton);
    }
    if (stageAllIcon.isNull()) {
        stageAllIcon = style()->standardIcon(QStyle::SP_DialogApplyButton);
    }
    if (unstageAllIcon.isNull()) {
        unstageAllIcon = style()->standardIcon(QStyle::SP_DialogCancelButton);
    }
    m_commitAction->setIcon(commitIcon);
    m_stageAllAction->setIcon(stageAllIcon);
    m_unstageAllAction->setIcon(unstageAllIcon);

    // U+EB3E 是 VS Code Codicons 中的 repo-clone。若字体资源加载失败，保留
    // Qt 标准图标作为降级方案，避免菜单和工具栏出现空白按钮。
    QIcon cloneIcon = createCodiconIcon(0xEB3E, actionColor);
    if (cloneIcon.isNull()) {
        cloneIcon = style()->standardIcon(QStyle::SP_DialogSaveButton);
    }
    m_cloneAction->setIcon(cloneIcon);
}