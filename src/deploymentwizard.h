#ifndef DEPLOYMENTWIZARD_H
#define DEPLOYMENTWIZARD_H

#include <QDialog>

class BareRepositoryManager;
class GitServerManager;
class NetworkInterfaceModel;
class QComboBox;
class QLabel;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QStackedWidget;

// 一键部署向导，按“选择工程 -> 创建裸仓库/配置服务 -> 显示克隆地址”分步工作。
// 对话框只编排页面和用户反馈，实际 Git 步骤由 BareRepositoryManager 执行。
class DeploymentWizard : public QDialog
{
    Q_OBJECT

public:
    DeploymentWizard(const QString &initialRepository,
                     GitServerManager *serverManager,
                     QWidget *parent = nullptr);

protected:
    // 部署进行中禁止直接关闭，避免用户误以为裸仓库已完整推送。
    void reject() override;

private:
    // 三个页面分别负责输入、服务参数和部署结果，返回值由 QStackedWidget 接管。
    QWidget *createRepositoryPage();
    QWidget *createServicePage();
    QWidget *createResultPage();
    void chooseSourceRepository();
    void chooseBareRoot();
    void updateDefaultBareRoot();
    void updateServiceFields();
    void goBack();
    void goNext();
    void startDeployment();
    void appendLog(const QString &message);
    void copyCloneUrl();
    QString buildCloneUrl(const QString &bareRepository) const;
    QString selectedMode() const;

    GitServerManager *m_serverManager;
    BareRepositoryManager *m_bareManager;
    NetworkInterfaceModel *m_networkModel;
    QStackedWidget *m_pages;
    QLineEdit *m_sourceEdit;
    QLineEdit *m_bareRootEdit;
    QLineEdit *m_remoteNameEdit;
    QComboBox *m_modeCombo;
    QComboBox *m_addressCombo;
    QSpinBox *m_portSpin;
    QLabel *m_sshStatusLabel;
    QLabel *m_userLabel;
    QLineEdit *m_sshUserEdit;
    QPlainTextEdit *m_logEdit;
    QLineEdit *m_cloneUrlEdit;
    QPushButton *m_backButton;
    QPushButton *m_nextButton;
    QPushButton *m_copyButton;
    QPushButton *m_closeButton;
    bool m_deploymentRunning;
};

#endif // DEPLOYMENTWIZARD_H
