#include "clonedialog.h"

#include "gitrepositorymanager.h"

#include <QComboBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

CloneDialog::CloneDialog(QWidget *parent)
    : QDialog(parent),
      m_urlEdit(new QLineEdit(this)),
      m_parentEdit(new QLineEdit(this)),
      m_nameEdit(new QLineEdit(this)),
      m_branchCombo(new QComboBox(this)),
      m_branchLabel(new QLabel(QStringLiteral("分支"), this)),
      m_fetchingLabel(new QLabel(this))
{
    // URL、父目录、目录名和分支选择分开编辑，目标路径由 updateSuggestedName 实时组合。
    setWindowTitle(QStringLiteral("克隆 Git 仓库"));
    resize(620, 260);

    m_urlEdit->setPlaceholderText(QStringLiteral("ssh://、git://、https:// 或本地仓库路径"));
    m_parentEdit->setText(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation));
    m_branchCombo->setEditable(false);
    m_branchCombo->addItem(QStringLiteral("默认分支（master/main）"));
    m_branchCombo->setMinimumWidth(200);
    m_fetchingLabel->setText(QStringLiteral("正在获取分支列表…"));
    m_fetchingLabel->setVisible(false);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    QFormLayout *formLayout = new QFormLayout;
    formLayout->addRow(QStringLiteral("仓库地址"), m_urlEdit);

    QWidget *directoryRow = new QWidget(this);
    QHBoxLayout *directoryLayout = new QHBoxLayout(directoryRow);
    directoryLayout->setContentsMargins(0, 0, 0, 0);
    QPushButton *browseButton = new QPushButton(QStringLiteral("浏览…"), directoryRow);
    directoryLayout->addWidget(m_parentEdit, 1);
    directoryLayout->addWidget(browseButton);
    formLayout->addRow(QStringLiteral("保存位置"), directoryRow);
    formLayout->addRow(QStringLiteral("目录名称"), m_nameEdit);

    // 分支选择行
    QWidget *branchRow = new QWidget(this);
    QHBoxLayout *branchLayout = new QHBoxLayout(branchRow);
    branchLayout->setContentsMargins(0, 0, 0, 0);
    branchLayout->addWidget(m_branchCombo, 1);
    branchLayout->addWidget(m_fetchingLabel);
    formLayout->addRow(m_branchLabel, branchRow);

    mainLayout->addLayout(formLayout);

    QHBoxLayout *buttonLayout = new QHBoxLayout;
    buttonLayout->addStretch();
    QPushButton *cancelButton = new QPushButton(QStringLiteral("取消"), this);
    QPushButton *cloneButton = new QPushButton(QStringLiteral("开始克隆"), this);
    cloneButton->setObjectName(QStringLiteral("primaryButton"));
    buttonLayout->addWidget(cancelButton);
    buttonLayout->addWidget(cloneButton);
    mainLayout->addStretch();
    mainLayout->addLayout(buttonLayout);

    connect(browseButton, &QPushButton::clicked, this, &CloneDialog::chooseParentDirectory);
    connect(m_urlEdit, &QLineEdit::textChanged, this, &CloneDialog::onUrlChanged);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(cloneButton, &QPushButton::clicked, this, &CloneDialog::accept);
}

QString CloneDialog::repositoryUrl() const
{
    return m_urlEdit->text().trimmed();
}

QString CloneDialog::targetPath() const
{
    return QDir(m_parentEdit->text().trimmed()).filePath(m_nameEdit->text().trimmed());
}

QString CloneDialog::selectedBranch() const
{
    const QString selected = m_branchCombo->currentText();
    // 如果用户选择了默认分支选项，返回空字符串让 Git 自动选择。
    if (selected == QStringLiteral("默认分支（master/main）")) {
        return QString();
    }
    return selected;
}

void CloneDialog::accept()
{
    // 关闭前再次校验，防止用户在对话框打开期间把目标目录改成已存在或非空目录。
    if (repositoryUrl().isEmpty() || m_parentEdit->text().trimmed().isEmpty()
            || m_nameEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("克隆仓库"),
                             QStringLiteral("请填写仓库地址、保存位置和目录名称。"));
        return;
    }
    if (!QDir(m_parentEdit->text().trimmed()).exists()) {
        QMessageBox::warning(this,
                             QStringLiteral("克隆仓库"),
                             QStringLiteral("保存位置不存在。"));
        return;
    }
    if (QFileInfo::exists(targetPath())) {
        QMessageBox::warning(this,
                             QStringLiteral("克隆仓库"),
                             QStringLiteral("目标目录已经存在，程序不会覆盖。"));
        return;
    }
    QDialog::accept();
}

void CloneDialog::onUrlChanged(const QString &url)
{
    updateSuggestedName();

    // URL 变化时重新获取分支列表
    if (!url.trimmed().isEmpty()) {
        fetchBranches();
    } else {
        // 清空分支列表并恢复默认选项
        m_branchCombo->clear();
        m_branchCombo->addItem(QStringLiteral("默认分支（master/main）"));
        m_fetchingLabel->setVisible(false);
    }
}

void CloneDialog::fetchBranches()
{
    // 禁用分支选择并显示加载状态
    m_branchCombo->setEnabled(false);
    m_fetchingLabel->setVisible(true);
    m_branchCombo->clear();
    m_branchCombo->addItem(QStringLiteral("正在获取…"));

    // 获取 GitRepositoryManager 实例来获取分支
    // 由于 CloneDialog 由 mainwindow 创建，我们通过 parent 找到它
    GitRepositoryManager *manager = nullptr;
    QWidget *w = parentWidget();
    while (w && !manager) {
        manager = w->findChild<GitRepositoryManager *>();
        w = w->parentWidget();
    }

    if (manager) {
        connect(manager, &GitRepositoryManager::remoteBranchesReady,
                this, &CloneDialog::onBranchesReady, Qt::UniqueConnection);
        connect(manager, &GitRepositoryManager::fetchRemoteBranchesFailed,
                this, &CloneDialog::onFetchBranchesFailed, Qt::UniqueConnection);
        manager->fetchRemoteBranches(repositoryUrl());
    } else {
        m_fetchingLabel->setVisible(false);
        m_branchCombo->setEnabled(true);
        m_branchCombo->clear();
        m_branchCombo->addItem(QStringLiteral("默认分支（master/main）"));
    }
}

void CloneDialog::onBranchesReady(const QStringList &branches)
{
    updateBranchCombo(branches);
}

void CloneDialog::onFetchBranchesFailed(const QString &errorMessage)
{
    Q_UNUSED(errorMessage);
    // 获取失败时只显示默认选项，不弹出错误提示（可能只是临时网络问题）
    updateBranchCombo(QStringList());
}

void CloneDialog::updateBranchCombo(const QStringList &branches)
{
    m_branchCombo->setEnabled(true);
    m_fetchingLabel->setVisible(false);
    m_branchCombo->clear();

    if (branches.isEmpty()) {
        // 没有获取到分支，使用默认选项
        m_branchCombo->addItem(QStringLiteral("默认分支（master/main）"));
    } else {
        // 添加默认选项作为第一项
        m_branchCombo->addItem(QStringLiteral("默认分支（master/main）"));
        // 添加所有获取到的分支
        m_branchCombo->addItems(branches);
        // 默认选中第一项（默认分支）
        m_branchCombo->setCurrentIndex(0);
    }
}

void CloneDialog::chooseParentDirectory()
{
    const QString directory = QFileDialog::getExistingDirectory(
                this,
                QStringLiteral("选择克隆保存位置"),
                m_parentEdit->text());
    if (!directory.isEmpty()) {
        m_parentEdit->setText(directory);
    }
}

void CloneDialog::updateSuggestedName()
{
    // 从 URL 最后一个路径片段推导默认目录名，但允许用户随后手工修改。
    if (!m_nameEdit->text().isEmpty()) {
        return;
    }
    QString url = m_urlEdit->text().trimmed();
    url.replace(QLatin1Char('\\'), QLatin1Char('/'));
    QString name = url.section(QLatin1Char('/'), -1);
    if (name.contains(QLatin1Char(':'))) {
        name = name.section(QLatin1Char(':'), -1);
    }
    if (name.endsWith(QStringLiteral(".git"), Qt::CaseInsensitive)) {
        name.chop(4);
    }
    m_nameEdit->setText(name);
}