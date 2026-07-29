#include "createrepositorydialog.h"

#include <QCheckBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QStandardPaths>
#include <QVBoxLayout>

CreateRepositoryDialog::CreateRepositoryDialog(QWidget *parent)
    : QDialog(parent),
      m_directoryEdit(new QLineEdit(this)),
      m_nameEdit(new QLineEdit(this)),
      m_branchEdit(new QLineEdit(QStringLiteral("main"), this)),
      m_readmeCheck(new QCheckBox(QStringLiteral("创建 README.md"), this))
{
    // 目录选择和仓库参数在对话框中完成，实际 .git 创建延迟到管理器异步执行。
    setWindowTitle(QStringLiteral("新建 Git 仓库"));
    setMinimumWidth(620);

    m_directoryEdit->setPlaceholderText(QStringLiteral("请选择需要初始化的工程文件夹"));
    m_nameEdit->setReadOnly(true);
    m_nameEdit->setPlaceholderText(QStringLiteral("自动使用所选文件夹名称"));
    m_branchEdit->setPlaceholderText(QStringLiteral("例如：main"));
    m_readmeCheck->setChecked(true);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    QFormLayout *formLayout = new QFormLayout;

    QWidget *directoryRow = new QWidget(this);
    QHBoxLayout *directoryLayout = new QHBoxLayout(directoryRow);
    directoryLayout->setContentsMargins(0, 0, 0, 0);
    QPushButton *browseButton = new QPushButton(QStringLiteral("浏览..."), directoryRow);
    directoryLayout->addWidget(m_directoryEdit, 1);
    directoryLayout->addWidget(browseButton);

    formLayout->addRow(QStringLiteral("工程目录"), directoryRow);
    formLayout->addRow(QStringLiteral("仓库名称"), m_nameEdit);
    formLayout->addRow(QStringLiteral("初始分支"), m_branchEdit);
    formLayout->addRow(QString(), m_readmeCheck);
    mainLayout->addLayout(formLayout);

    QHBoxLayout *buttonLayout = new QHBoxLayout;
    buttonLayout->addStretch();
    QPushButton *cancelButton = new QPushButton(QStringLiteral("取消"), this);
    QPushButton *createButton = new QPushButton(QStringLiteral("创建仓库"), this);
    createButton->setObjectName(QStringLiteral("primaryButton"));
    buttonLayout->addWidget(cancelButton);
    buttonLayout->addWidget(createButton);
    mainLayout->addStretch();
    mainLayout->addLayout(buttonLayout);

    connect(browseButton, &QPushButton::clicked,
            this, &CreateRepositoryDialog::chooseRepositoryDirectory);
    connect(m_directoryEdit, &QLineEdit::textChanged,
            this, &CreateRepositoryDialog::updateRepositoryName);
    connect(cancelButton, &QPushButton::clicked, this, &QDialog::reject);
    connect(createButton, &QPushButton::clicked, this, &CreateRepositoryDialog::accept);
}

QString CreateRepositoryDialog::targetPath() const
{
    const QString directory = m_directoryEdit->text().trimmed();
    if (directory.isEmpty()) {
        return QString();
    }
    return QDir::cleanPath(QFileInfo(directory).absoluteFilePath());
}

QString CreateRepositoryDialog::initialBranch() const
{
    return m_branchEdit->text().trimmed();
}

bool CreateRepositoryDialog::createReadme() const
{
    return m_readmeCheck->isChecked();
}

void CreateRepositoryDialog::accept()
{
    // 这里只做用户输入层校验；最终路径和 .git 检查仍在 GitRepositoryManager 中再次执行。
    const QString repositoryName = m_nameEdit->text().trimmed();
    if (targetPath().isEmpty() || repositoryName.isEmpty() || initialBranch().isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("新建仓库"),
                             QStringLiteral("请选择工程目录并填写初始分支。"));
        return;
    }

    const QFileInfo targetInfo(targetPath());
    if (!targetInfo.exists() || !targetInfo.isDir() || targetInfo.isSymLink()) {
        QMessageBox::warning(this,
                             QStringLiteral("新建仓库"),
                             QStringLiteral("请选择一个存在的本地工程文件夹。"));
        return;
    }

    const QFileInfo gitMetadata(QDir(targetPath()).filePath(QStringLiteral(".git")));
    if (gitMetadata.exists() || gitMetadata.isSymLink()) {
        QMessageBox::warning(this,
                             QStringLiteral("新建仓库"),
                             QStringLiteral("所选目录已经包含 .git，请使用“打开仓库”。"));
        return;
    }

    QDialog::accept();
}

void CreateRepositoryDialog::chooseRepositoryDirectory()
{
    QString initialDirectory = m_directoryEdit->text().trimmed();
    if (initialDirectory.isEmpty()) {
        initialDirectory = QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
    }
    if (initialDirectory.isEmpty()) {
        initialDirectory = QDir::homePath();
    }
    const QString directory = QFileDialog::getExistingDirectory(
                this,
                QStringLiteral("选择需要初始化的工程文件夹"),
                initialDirectory);
    if (!directory.isEmpty()) {
        m_directoryEdit->setText(directory);
    }
}

void CreateRepositoryDialog::updateRepositoryName()
{
    // 仓库名称取所选目录的最后一级，满足“管理选择的根目录”而不是创建二级目录。
    m_nameEdit->setText(targetPath().isEmpty()
                        ? QString()
                        : QFileInfo(targetPath()).fileName());
}
