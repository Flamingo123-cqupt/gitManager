#ifndef SSHAUTHENTICATIONDIALOG_H
#define SSHAUTHENTICATIONDIALOG_H

#include <QDialog>

class QComboBox;
class QLineEdit;
class QWidget;

// SSH 认证失败后的重试对话框。界面只收集认证方式和私钥文件路径；
// 密码或私钥口令仍由 AskPass 掩码窗口获取，避免凭据进入业务对象和日志。
class SshAuthenticationDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SshAuthenticationDialog(const QString &repositoryUrl,
                                     const QString &errorMessage,
                                     const QString &previousPrivateKey,
                                     QWidget *parent = nullptr);

    // 账号密码/SSH Agent 模式返回空字符串；指定私钥模式返回已校验的绝对路径。
    QString privateKeyPath() const;

public slots:
    void accept() override;

private:
    void choosePrivateKey();
    void updateAuthenticationMode();
    bool usesPrivateKey() const;

    QComboBox *m_methodCombo;
    QLineEdit *m_privateKeyEdit;
    QWidget *m_privateKeyRow;
};

#endif // SSHAUTHENTICATIONDIALOG_H
