#include "sshauthenticationdialog.h"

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
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

SshAuthenticationDialog::SshAuthenticationDialog(const QString &repositoryUrl,
                                                 const QString &errorMessage,
                                                 const QString &previousPrivateKey,
                                                 QWidget *parent)
    : QDialog(parent),
      m_methodCombo(new QComboBox(this)),
      m_privateKeyEdit(new QLineEdit(this)),
      m_privateKeyRow(new QWidget(this))
{
    setWindowTitle(QStringLiteral("SSH 身份验证"));
    resize(660, 360);

    QLabel *summaryLabel = new QLabel(
                QStringLiteral("远端服务器拒绝了当前认证信息，请选择认证方式后重新克隆。"),
                this);
    summaryLabel->setWordWrap(true);

    QLineEdit *repositoryEdit = new QLineEdit(repositoryUrl, this);
    repositoryEdit->setReadOnly(true);
    repositoryEdit->setCursorPosition(0);
    repositoryEdit->setToolTip(repositoryUrl);

    m_methodCombo->addItem(QStringLiteral("账号密码或 SSH Agent"), false);
    m_methodCombo->addItem(QStringLiteral("指定 OpenSSH 私钥文件"), true);

    QHBoxLayout *keyLayout = new QHBoxLayout(m_privateKeyRow);
    keyLayout->setContentsMargins(0, 0, 0, 0);
    QPushButton *browseButton = new QPushButton(QStringLiteral("浏览…"), m_privateKeyRow);
    keyLayout->addWidget(m_privateKeyEdit, 1);
    keyLayout->addWidget(browseButton);

    if (!previousPrivateKey.trimmed().isEmpty()) {
        m_privateKeyEdit->setText(previousPrivateKey);
        m_methodCombo->setCurrentIndex(1);
    }

    QFormLayout *formLayout = new QFormLayout;
    formLayout->addRow(QStringLiteral("仓库地址"), repositoryEdit);
    formLayout->addRow(QStringLiteral("认证方式"), m_methodCombo);
    formLayout->addRow(QStringLiteral("私钥文件"), m_privateKeyRow);

    QLabel *passwordHint = new QLabel(
                QStringLiteral("选择账号密码后，SSH 请求凭据时会显示掩码输入框；"
                               "加密私钥的口令也通过该输入框获取。"),
                this);
    passwordHint->setWordWrap(true);

    QPlainTextEdit *detailsEdit = new QPlainTextEdit(this);
    detailsEdit->setReadOnly(true);
    detailsEdit->setMaximumHeight(105);
    detailsEdit->setPlainText(errorMessage);

    QDialogButtonBox *buttonBox = new QDialogButtonBox(
                QDialogButtonBox::Cancel | QDialogButtonBox::Ok, this);
    buttonBox->button(QDialogButtonBox::Ok)->setText(QStringLiteral("重新克隆"));
    buttonBox->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("primaryButton"));
    buttonBox->button(QDialogButtonBox::Cancel)->setText(QStringLiteral("取消"));

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(summaryLabel);
    mainLayout->addLayout(formLayout);
    mainLayout->addWidget(passwordHint);
    mainLayout->addWidget(new QLabel(QStringLiteral("Git 返回信息"), this));
    mainLayout->addWidget(detailsEdit);
    mainLayout->addWidget(buttonBox);

    connect(m_methodCombo,
            static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this,
            [this](int) {
        updateAuthenticationMode();
    });
    connect(browseButton, &QPushButton::clicked,
            this, &SshAuthenticationDialog::choosePrivateKey);
    connect(buttonBox, &QDialogButtonBox::accepted,
            this, &SshAuthenticationDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected,
            this, &QDialog::reject);

    updateAuthenticationMode();
}

QString SshAuthenticationDialog::privateKeyPath() const
{
    if (!usesPrivateKey()) {
        return QString();
    }
    return QDir::cleanPath(QFileInfo(m_privateKeyEdit->text().trimmed()).absoluteFilePath());
}

void SshAuthenticationDialog::accept()
{
    if (!usesPrivateKey()) {
        QDialog::accept();
        return;
    }

    const QString path = m_privateKeyEdit->text().trimmed();
    const QFileInfo keyInfo(path);
    if (path.isEmpty() || !keyInfo.exists() || !keyInfo.isFile() || !keyInfo.isReadable()) {
        QMessageBox::warning(this,
                             QStringLiteral("SSH 身份验证"),
                             QStringLiteral("请选择一个存在且可读取的 OpenSSH 私钥文件。"));
        return;
    }
    if (path.endsWith(QStringLiteral(".pub"), Qt::CaseInsensitive)) {
        QMessageBox::warning(this,
                             QStringLiteral("SSH 身份验证"),
                             QStringLiteral(".pub 是公钥文件，请选择对应的私钥文件。"));
        return;
    }
    if (path.endsWith(QStringLiteral(".ppk"), Qt::CaseInsensitive)) {
        QMessageBox::warning(this,
                             QStringLiteral("SSH 身份验证"),
                             QStringLiteral("OpenSSH 不能直接使用 PuTTY 的 .ppk 文件，"
                                            "请先转换为 OpenSSH 私钥格式。"));
        return;
    }

    m_privateKeyEdit->setText(QDir::cleanPath(keyInfo.absoluteFilePath()));
    QDialog::accept();
}

void SshAuthenticationDialog::choosePrivateKey()
{
    const QString initialPath = m_privateKeyEdit->text().trimmed().isEmpty()
            ? QDir::homePath()
            : m_privateKeyEdit->text().trimmed();
    const QString path = QFileDialog::getOpenFileName(
                this,
                QStringLiteral("选择 OpenSSH 私钥"),
                initialPath,
                QStringLiteral("SSH 私钥 (id_* *.pem *.key);;所有文件 (*)"));
    if (!path.isEmpty()) {
        m_privateKeyEdit->setText(QDir::toNativeSeparators(path));
    }
}

void SshAuthenticationDialog::updateAuthenticationMode()
{
    // 保留固定行高，仅切换可编辑状态，防止更改认证方式时对话框布局跳动。
    m_privateKeyRow->setEnabled(usesPrivateKey());
}

bool SshAuthenticationDialog::usesPrivateKey() const
{
    return m_methodCombo->currentData().toBool();
}
