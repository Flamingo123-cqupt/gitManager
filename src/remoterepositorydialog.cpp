#include "remoterepositorydialog.h"

#include "platformutils.h"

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
      m_branchEdit(new QLineEdit(this)),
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
                    "请选择本次 Push 的目标仓库。可以连接另一台电脑，也可以选择本机的裸仓库。");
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
    const bool branchMode = fetchMode || pullMode;
    // 只有 Fetch/Pull 会把分支输入框加入布局；其余模式必须显式隐藏，避免显示在窗口左上角。
    m_branchEdit->setHidden(!branchMode);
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
    // Fetch/Pull 使用独立历史记录；首次打开时回退到常用 Push 远端，减少重复输入。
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
    const QString normalizedCurrentBranch = currentBranch.startsWith(QStringLiteral("HEAD"))
            ? QString() : currentBranch.trimmed();
    m_branchEdit->setText(settings.value(
                branchKey,
                normalizedCurrentBranch).toString());
    m_branchEdit->setPlaceholderText(QStringLiteral("例如：main"));

    QWidget *sourceWidget = new QWidget(this);
    QHBoxLayout *sourceLayout = new QHBoxLayout(sourceWidget);
    sourceLayout->setContentsMargins(0, 0, 0, 0);
    sourceLayout->setSpacing(6);
    sourceLayout->addWidget(m_remoteUrlEdit, 1);
    sourceLayout->addWidget(m_browseButton);

    QFormLayout *form = new QFormLayout;
    form->addRow(QStringLiteral("远端名称"), m_remoteNameEdit);
    form->addRow(QStringLiteral("仓库类型"), modeWidget);
    form->addRow(QStringLiteral("仓库地址"), sourceWidget);
    if (branchMode) {
        form->addRow(QStringLiteral("远端分支"), m_branchEdit);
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
    connect(m_branchEdit, &QLineEdit::textChanged,
            this, [this](const QString &) { updateConfirmState(); });
    connect(buttons, &QDialogButtonBox::accepted,
            this, [this]() { validateAndAccept(); });
    connect(buttons, &QDialogButtonBox::rejected,
            this, &QDialog::reject);

    updateSourceMode();
    updateConfirmState();
    m_remoteUrlEdit->setFocus();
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
    return m_branchEdit->text().trimmed();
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
}

void RemoteRepositoryDialog::updateConfirmState()
{
    m_confirmButton->setEnabled(!remoteName().isEmpty()
                                && !m_remoteUrlEdit->text().trimmed().isEmpty()
                                && ((m_mode != Mode::Fetch && m_mode != Mode::Pull)
                                    || !remoteBranch().isEmpty()));
}

void RemoteRepositoryDialog::validateAndAccept()
{
    if (remoteName().isEmpty() || m_remoteUrlEdit->text().trimmed().isEmpty()
            || ((m_mode == Mode::Fetch || m_mode == Mode::Pull)
                && remoteBranch().isEmpty())) {
        QMessageBox::warning(this,
                             windowTitle(),
                             (m_mode == Mode::Fetch || m_mode == Mode::Pull)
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
    const bool branchMode = fetchMode || pullMode;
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
    if (branchMode) {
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
