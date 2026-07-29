#include "remoterepositorydialog.h"

#include "gitrepositorymanager.h"
#include "platformutils.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QVBoxLayout>
#include <QWidget>

RemoteRepositoryDialog::RemoteRepositoryDialog(Mode mode,
                                               const QString &currentBranch,
                                               QWidget *parent)
    : QDialog(parent),
      m_mode(mode),
      m_remoteNameEdit(new QLineEdit(QStringLiteral("origin"), this)),
      m_networkRadio(new QRadioButton(QStringLiteral("另一台电脑"), this)),
      m_localRadio(new QRadioButton(QStringLiteral("本地裸仓库"), this)),
      m_remoteUrlEdit(new QLineEdit(this)),
      m_branchCombo(new QComboBox(this)),
      m_fetchingLabel(new QLabel(this)),
      m_browseButton(new QPushButton(QStringLiteral("浏览..."), this)),
      m_confirmButton(nullptr)
{
    QString title;
    QString descriptionText;
    QString hintText;
    QString confirmText;
    switch (m_mode) {
    case Mode::Add:
        title = QStringLiteral("新增远端仓库");
        descriptionText = QStringLiteral(
                    "为当前工程添加一个远端仓库。可以填写网络地址，也可以选择本机裸仓库。");
        hintText = QStringLiteral(
                    "同名远端已存在时会更新其地址；新增远端不会自动推送或拉取代码。");
        confirmText = QStringLiteral("保存远端");
        break;
    case Mode::Fetch:
        title = QStringLiteral("选择 Fetch 仓库");
        descriptionText = QStringLiteral(
                    "请选择本次 Fetch 的来源仓库和远端分支。可以连接另一台电脑，也可以选择本机的裸仓库。");
        hintText = QStringLiteral(
                    "确认后会先校验远端与当前工程是否具有共同提交历史；校验通过才会获取远端更新，不会合并到工作区。");
        confirmText = QStringLiteral("设置并获取");
        break;
    case Mode::Push:
        title = QStringLiteral("选择推送仓库");
        descriptionText = QStringLiteral(
                    "请选择本次 Push 的目标仓库和分支。可以连接另一台电脑，也可以选择本机的裸仓库。");
        hintText = QStringLiteral(
                    "同名远端已存在时会更新其地址；确认后将建立当前分支的 upstream 并推送。");
        confirmText = QStringLiteral("设置并推送");
        break;
    case Mode::Pull:
        title = QStringLiteral("选择拉取仓库");
        descriptionText = QStringLiteral(
                    "请选择本次 Pull 的来源仓库和远端分支。可以连接另一台电脑，也可以选择本机裸仓库。");
        hintText = QStringLiteral(
                    "同名远端已存在时会更新其地址；确认后仅以快进方式拉取，不会自动生成合并提交。");
        confirmText = QStringLiteral("设置并拉取");
        break;
    }

    setWindowTitle(title);
    setMinimumWidth(600);

    QVBoxLayout *layout = new QVBoxLayout(this);
    QLabel *description = new QLabel(descriptionText, this);
    description->setWordWrap(true);
    layout->addWidget(description);

    m_remoteNameEdit->setPlaceholderText(QStringLiteral("例如：origin"));

    QWidget *modeWidget = new QWidget(this);
    QHBoxLayout *modeLayout = new QHBoxLayout(modeWidget);
    modeLayout->setContentsMargins(0, 0, 0, 0);
    modeLayout->addWidget(m_networkRadio);
    modeLayout->addWidget(m_localRadio);
    modeLayout->addStretch();
    QSettings settings;
    const bool fetchMode = m_mode == Mode::Fetch;
    const bool pullMode = m_mode == Mode::Pull;
    const bool pushMode = m_mode == Mode::Push;
    const bool branchMode = fetchMode || pullMode || pushMode;
    // 只有 Fetch/Push/Pull 会显示分支选择框
    m_branchCombo->setVisible(branchMode);
    m_fetchingLabel->setVisible(false);
    m_fetchingLabel->setText(QStringLiteral("正在获取分支列表..."));
    m_branchCombo->setEditable(false);
    m_branchCombo->setMinimumWidth(200);

    const QString nameKey = fetchMode
            ? QStringLiteral("repository/lastFetchRemoteName")
            : (pullMode ? QStringLiteral("repository/lastPullRemoteName")
                        : QStringLiteral("repository/lastRemoteName"));
    const QString urlKey = fetchMode
            ? QStringLiteral("repository/lastFetchRemoteUrl")
            : (pullMode ? QStringLiteral("repository/lastPullRemoteUrl")
                        : QStringLiteral("repository/lastRemoteUrl"));
    const QString localKey = fetchMode
            ? QStringLiteral("repository/lastFetchRemoteIsLocal")
            : (pullMode ? QStringLiteral("repository/lastPullRemoteIsLocal")
                        : QStringLiteral("repository/lastRemoteIsLocal"));
    const QString branchKey = fetchMode
            ? QStringLiteral("repository/lastFetchBranch")
            : QStringLiteral("repository/lastPullBranch");
    // Fetch/Pull/Push 使用独立历史记录；首次打开时回退到常用 Push 远端，减少重复输入。
    const bool useLocalRepository = settings.value(
                localKey,
                settings.value(QStringLiteral("repository/lastRemoteIsLocal"), false)).toBool();
    m_localRadio->setChecked(useLocalRepository);
    m_networkRadio->setChecked(!useLocalRepository);
    m_remoteNameEdit->setText(settings.value(
                nameKey,
                settings.value(QStringLiteral("repository/lastRemoteName"),
                               QStringLiteral("origin"))).toString());
    m_remoteUrlEdit->setText(settings.value(
                urlKey,
                settings.value(QStringLiteral("repository/lastRemoteUrl"))).toString());

    // 初始化分支下拉框
    const QString savedBranch = settings.value(branchKey).toString();
    if (savedBranch.isEmpty()) {
        const QString normalizedCurrentBranch = currentBranch.startsWith(QStringLiteral("HEAD"))
                ? QString() : currentBranch.trimmed();
        m_branchCombo->addItem(normalizedCurrentBranch.isEmpty()
                               ? QStringLiteral("默认分支") : normalizedCurrentBranch);
    } else {
        m_branchCombo->addItem(savedBranch);
    }

    QWidget *sourceWidget = new QWidget(this);
    QHBoxLayout *sourceLayout = new QHBoxLayout(sourceWidget);
    sourceLayout->setContentsMargins(0, 0, 0, 0);
    sourceLayout->setSpacing(6);
    sourceLayout->addWidget(m_remoteUrlEdit, 1);
    sourceLayout->addWidget(m_browseButton);

    // 分支选择行
    QWidget *branchWidget = new QWidget(this);
    QHBoxLayout *branchLayout = new QHBoxLayout(branchWidget);
    branchLayout->setContentsMargins(0, 0, 0, 0);
    branchLayout->addWidget(m_branchCombo, 1);
    branchLayout->addWidget(m_fetchingLabel);

    QFormLayout *form = new QFormLayout;
    form->addRow(QStringLiteral("远端名称"), m_remoteNameEdit);
    form->addRow(QStringLiteral("仓库类型"), modeWidget);
    form->addRow(QStringLiteral("仓库地址"), sourceWidget);
    if (branchMode) {
        form->addRow(QStringLiteral("远端分支"), branchWidget);
    }
    layout->addLayout(form);

    QLabel *hint = new QLabel(hintText, this);
    hint->setWordWrap(true);
    layout->addWidget(hint);

    QDialogButtonBox *buttons = new QDialogButtonBox(
                QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                Qt::Horizontal,
                this);
    m_confirmButton = buttons->button(QDialogButtonBox::Ok);
    m_confirmButton->setText(confirmText);
    m_confirmButton->setObjectName(QStringLiteral("primaryButton"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));
    layout->addWidget(buttons);

    connect(m_networkRadio, &QRadioButton::toggled,
            this, [this](bool) { updateSourceMode(); });
    connect(m_localRadio, &QRadioButton::toggled,
            this, [this](bool) { updateSourceMode(); });
    connect(m_browseButton, &QPushButton::clicked,
            this, [this]() { chooseBareRepository(); });
    connect(m_remoteNameEdit, &QLineEdit::textChanged,
            this, [this](const QString &) { updateConfirmState(); });
    connect(m_remoteUrlEdit, &QLineEdit::textChanged,
            this, [this](const QString &) { updateConfirmState(); });
    connect(m_branchCombo, &QComboBox::currentTextChanged,
            this, [this](const QString &) { updateConfirmState(); });
    connect(buttons, &QDialogButtonBox::accepted,
            this, [this]() { validateAndAccept(); });
    connect(buttons, &QDialogButtonBox::rejected,
            this, &QDialog::reject);

    // URL 变化时自动获取远程分支
    connect(m_remoteUrlEdit, &QLineEdit::textChanged,
            this, &RemoteRepositoryDialog::onUrlChanged);

    updateSourceMode();
    updateConfirmState();
    m_remoteUrlEdit->setFocus();

    // 如果已有 URL，自动获取分支列表
    const QString initialUrl = m_remoteUrlEdit->text().trimmed();
    if (!initialUrl.isEmpty() && !m_localRadio->isChecked()) {
        fetchBranches();
    }
}

QString RemoteRepositoryDialog::remoteName() const
{
    return m_remoteNameEdit->text().trimmed();
}

QString RemoteRepositoryDialog::remoteUrl() const
{
    const QString value = m_remoteUrlEdit->text().trimmed();
    return m_localRadio->isChecked()
            ? PlatformUtils::normalizedPath(value)
            : value;
}

QString RemoteRepositoryDialog::remoteBranch() const
{
    // 如果是默认分支选项或为空，返回空字符串
    const QString selected = m_branchCombo->currentText().trimmed();
    if (selected.isEmpty() || selected == QStringLiteral("默认分支")) {
        return QString();
    }
    return selected;
}

void RemoteRepositoryDialog::onUrlChanged(const QString &url)
{
    updateConfirmState();

    // 本地仓库不需要获取远程分支
    if (m_localRadio->isChecked()) {
        return;
    }

    if (!url.trimmed().isEmpty()) {
        fetchBranches();
    } else {
        // 清空分支列表
        m_branchCombo->clear();
        m_branchCombo->addItem(QStringLiteral("默认分支"));
        m_fetchingLabel->setVisible(false);
    }
}

void RemoteRepositoryDialog::fetchBranches()
{
    // 禁用分支选择并显示加载状态
    m_branchCombo->setEnabled(false);
    m_fetchingLabel->setVisible(true);
    m_branchCombo->clear();
    m_branchCombo->addItem(QStringLiteral("正在获取..."));

    // 获取 GitRepositoryManager 实例
    GitRepositoryManager *manager = nullptr;
    QWidget *w = parentWidget();
    while (w && !manager) {
        manager = w->findChild<GitRepositoryManager *>();
        w = w->parentWidget();
    }

    if (manager) {
        connect(manager, &GitRepositoryManager::remoteBranchesReady,
                this, &RemoteRepositoryDialog::onBranchesReady, Qt::UniqueConnection);
        connect(manager, &GitRepositoryManager::fetchRemoteBranchesFailed,
                this, &RemoteRepositoryDialog::onFetchBranchesFailed, Qt::UniqueConnection);
        manager->fetchRemoteBranches(remoteUrl());
    } else {
        m_fetchingLabel->setVisible(false);
        m_branchCombo->setEnabled(true);
        m_branchCombo->clear();
        m_branchCombo->addItem(QStringLiteral("默认分支"));
    }
}

void RemoteRepositoryDialog::onBranchesReady(const QStringList &branches)
{
    updateBranchCombo(branches);
}

void RemoteRepositoryDialog::onFetchBranchesFailed(const QString &errorMessage)
{
    Q_UNUSED(errorMessage);
    // 获取失败时只显示默认选项
    updateBranchCombo(QStringList());
}

void RemoteRepositoryDialog::updateBranchCombo(const QStringList &branches)
{
    m_branchCombo->setEnabled(true);
    m_fetchingLabel->setVisible(false);
    m_branchCombo->clear();

    if (branches.isEmpty()) {
        // 没有获取到分支，使用默认选项
        m_branchCombo->addItem(QStringLiteral("默认分支"));
    } else {
        // 添加所有获取到的分支
        m_branchCombo->addItems(branches);
        // 默认选中第一项
        m_branchCombo->setCurrentIndex(0);
    }
}

void RemoteRepositoryDialog::chooseBareRepository()
{
    QSettings settings;
    const QString initialPath = settings.value(
                QStringLiteral("repository/lastBareRemotePath")).toString();
    const QString directory = QFileDialog::getExistingDirectory(
                this,
                QStringLiteral("选择本地裸仓库"),
                initialPath);
    if (directory.isEmpty()) {
        return;
    }

    settings.setValue(QStringLiteral("repository/lastBareRemotePath"), directory);
    m_remoteUrlEdit->setText(PlatformUtils::normalizedPath(directory));
}

void RemoteRepositoryDialog::updateSourceMode()
{
    const bool localRepository = m_localRadio->isChecked();
    m_browseButton->setVisible(localRepository);
    m_remoteUrlEdit->setPlaceholderText(
                localRepository
                ? QStringLiteral("请选择以 git init --bare 创建的仓库目录")
                : QStringLiteral("例如：user@192.168.1.20:/srv/git/project.git、HTTPS 地址或网络共享路径"));

    // 切换到网络模式时，如果 URL 非空则重新获取分支
    if (!localRepository) {
        const QString url = m_remoteUrlEdit->text().trimmed();
        if (!url.isEmpty()) {
            fetchBranches();
        }
    } else {
        // 本地仓库模式禁用分支下拉框
        m_branchCombo->setEnabled(false);
        m_fetchingLabel->setVisible(false);
    }
}

void RemoteRepositoryDialog::updateConfirmState()
{
    const bool hasBranch = m_branchCombo->isVisible()
            ? !m_branchCombo->currentText().trimmed().isEmpty()
            : true;
    m_confirmButton->setEnabled(!remoteName().isEmpty()
                                && !m_remoteUrlEdit->text().trimmed().isEmpty()
                                && hasBranch);
}

void RemoteRepositoryDialog::validateAndAccept()
{
    const bool branchRequired = (m_mode == Mode::Fetch || m_mode == Mode::Pull);
    if (remoteName().isEmpty() || m_remoteUrlEdit->text().trimmed().isEmpty()
            || (branchRequired && remoteBranch().isEmpty())) {
        QMessageBox::warning(this,
                             windowTitle(),
                             branchRequired
                             ? QStringLiteral("远端名称、仓库地址和远端分支不能为空。")
                             : QStringLiteral("远端名称和仓库地址不能为空。"));
        return;
    }

    if (m_localRadio->isChecked() && !isBareRepository(remoteUrl())) {
        QMessageBox::warning(
                    this,
                    QStringLiteral("不是裸仓库"),
                    QStringLiteral("所选目录不是有效的 Git 裸仓库。请先使用 git init --bare 创建裸仓库，"
                                   "或重新选择目录。"));
        return;
    }

    // Fetch、Pull 与 Push 分别记住上一次选择；每次操作仍然弹窗确认目标仓库。
    QSettings settings;
    const bool fetchMode = m_mode == Mode::Fetch;
    const bool pullMode = m_mode == Mode::Pull;
    const bool branchMode = fetchMode || pullMode || m_mode == Mode::Push;
    settings.setValue(fetchMode
                      ? QStringLiteral("repository/lastFetchRemoteName")
                      : (pullMode ? QStringLiteral("repository/lastPullRemoteName")
                                  : QStringLiteral("repository/lastRemoteName")), remoteName());
    settings.setValue(fetchMode
                      ? QStringLiteral("repository/lastFetchRemoteUrl")
                      : (pullMode ? QStringLiteral("repository/lastPullRemoteUrl")
                                  : QStringLiteral("repository/lastRemoteUrl")), remoteUrl());
    settings.setValue(fetchMode
                      ? QStringLiteral("repository/lastFetchRemoteIsLocal")
                      : (pullMode ? QStringLiteral("repository/lastPullRemoteIsLocal")
                                  : QStringLiteral("repository/lastRemoteIsLocal")),
                      m_localRadio->isChecked());
    if (branchMode && !remoteBranch().isEmpty()) {
        settings.setValue(fetchMode
                          ? QStringLiteral("repository/lastFetchBranch")
                          : QStringLiteral("repository/lastPullBranch"), remoteBranch());
    }

    accept();
}

bool RemoteRepositoryDialog::isBareRepository(const QString &path) const
{
    const QDir directory(path);
    return directory.exists()
            && QFileInfo(directory.filePath(QStringLiteral("HEAD"))).isFile()
            && QFileInfo(directory.filePath(QStringLiteral("objects"))).isDir()
            && QFileInfo(directory.filePath(QStringLiteral("refs"))).isDir();
}