#include "deploymentwizard.h"

#include "barerepositorymanager.h"
#include "deploymentstore.h"
#include "gitservermanager.h"
#include "networkinterfacemodel.h"
#include "platformutils.h"
#include "sshenvironmentchecker.h"

#include <QApplication>
#include <QClipboard>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QProcessEnvironment>
#include <QPushButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTimer>
#include <QUrl>
#include <QUuid>
#include <QVBoxLayout>

DeploymentWizard::DeploymentWizard(const QString &initialRepository,
                                   GitServerManager *serverManager,
                                   QWidget *parent)
    : QDialog(parent),
      m_serverManager(serverManager),
      m_bareManager(new BareRepositoryManager(this)),
      m_networkModel(new NetworkInterfaceModel(this)),
      m_pages(new QStackedWidget(this)),
      m_sourceEdit(nullptr),
      m_bareRootEdit(nullptr),
      m_remoteNameEdit(nullptr),
      m_modeCombo(nullptr),
      m_addressCombo(nullptr),
      m_portSpin(nullptr),
      m_sshStatusLabel(nullptr),
      m_userLabel(nullptr),
      m_sshUserEdit(nullptr),
      m_logEdit(nullptr),
      m_cloneUrlEdit(nullptr),
      m_backButton(new QPushButton(QStringLiteral("上一步"), this)),
      m_nextButton(new QPushButton(QStringLiteral("下一步"), this)),
      m_copyButton(new QPushButton(QStringLiteral("复制克隆地址"), this)),
      m_closeButton(new QPushButton(QStringLiteral("关闭"), this)),
      m_deploymentRunning(false)
{
    // 向导在构造阶段只创建页面和信号连接，真正部署延迟到用户点击“下一步”后。
    setWindowTitle(QStringLiteral("一键部署 Git 服务端"));
    resize(760, 560);

    m_pages->addWidget(createRepositoryPage());
    m_pages->addWidget(createServicePage());
    m_pages->addWidget(createResultPage());

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(m_pages, 1);

    QHBoxLayout *buttonLayout = new QHBoxLayout;
    buttonLayout->addWidget(m_backButton);
    buttonLayout->addStretch();
    buttonLayout->addWidget(m_copyButton);
    buttonLayout->addWidget(m_closeButton);
    buttonLayout->addWidget(m_nextButton);
    mainLayout->addLayout(buttonLayout);

    m_sourceEdit->setText(initialRepository);
    m_remoteNameEdit->setText(QStringLiteral("lan-origin"));
    updateDefaultBareRoot();
    updateServiceFields();
    m_backButton->setEnabled(false);
    m_copyButton->setVisible(false);
    m_closeButton->setVisible(false);
    m_nextButton->setObjectName(QStringLiteral("primaryButton"));

    connect(m_backButton, &QPushButton::clicked, this, &DeploymentWizard::goBack);
    connect(m_nextButton, &QPushButton::clicked, this, &DeploymentWizard::goNext);
    connect(m_copyButton, &QPushButton::clicked, this, &DeploymentWizard::copyCloneUrl);
    connect(m_closeButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_modeCombo,
            static_cast<void (QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
            this,
            &DeploymentWizard::updateServiceFields);
    connect(m_bareManager, &BareRepositoryManager::progress,
            this, &DeploymentWizard::appendLog);
    connect(m_bareManager,
            &BareRepositoryManager::remoteConflict,
            this,
            [this](const QString &remoteName,
                   const QString &currentUrl,
                   const QString &proposedUrl) {
        QMessageBox conflictBox(QMessageBox::Warning,
                                QStringLiteral("远端名称已存在"),
                                QStringLiteral("远端“%1”已经存在，并且指向另一个仓库。")
                                .arg(remoteName),
                                QMessageBox::NoButton,
                                this);
        conflictBox.setInformativeText(
                    QStringLiteral("当前地址：%1\n\n本次部署地址：%2\n\n"
                                   "是否更新该远端地址并继续部署？")
                    .arg(currentUrl, proposedUrl));
        QPushButton *replaceButton = conflictBox.addButton(
                    QStringLiteral("更新远端并继续"),
                    QMessageBox::AcceptRole);
        QPushButton *backButton = conflictBox.addButton(
                    QStringLiteral("返回修改名称"),
                    QMessageBox::RejectRole);
        conflictBox.setDefaultButton(backButton);
        conflictBox.exec();

        if (conflictBox.clickedButton() == replaceButton) {
            appendLog(QStringLiteral("用户确认更新远端“%1”，正在重新校验部署。")
                      .arg(remoteName));
            // 等当前 Git 完成回调完全退出后再重启状态机，避免同一信号栈内嵌套启动命令。
            QTimer::singleShot(0, this, [this]() {
                m_bareManager->deploy(m_sourceEdit->text().trimmed(),
                                      m_bareRootEdit->text().trimmed(),
                                      m_remoteNameEdit->text().trimmed(),
                                      true);
            });
            return;
        }

        m_deploymentRunning = false;
        appendLog(QStringLiteral("部署已暂停，请返回设置并修改远端名称。"));
        m_nextButton->setEnabled(true);
        m_nextButton->setText(QStringLiteral("返回设置"));
        m_backButton->setEnabled(true);
    });
    connect(m_bareManager,
            &BareRepositoryManager::deploymentFailed,
            this,
            [this](const QString &message) {
        m_deploymentRunning = false;
        appendLog(QStringLiteral("部署失败：%1").arg(message));
        m_nextButton->setEnabled(true);
        m_nextButton->setText(QStringLiteral("返回设置"));
        m_backButton->setEnabled(true);
    });
    connect(m_bareManager,
            &BareRepositoryManager::deploymentCompleted,
            this,
            [this](const QString &source, const QString &bare, const QString &) {
        const QString cloneUrl = buildCloneUrl(bare);
        m_cloneUrlEdit->setText(cloneUrl);

        DeploymentRecord record;
        record.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        record.name = PlatformUtils::repositoryName(source);
        record.sourcePath = source;
        record.barePath = bare;
        record.mode = selectedMode();
        record.host = m_addressCombo->currentText().trimmed();
        record.port = static_cast<quint16>(m_portSpin->value());
        record.cloneUrl = cloneUrl;
        record.deployedAt = QDateTime::currentDateTime();
        DeploymentStore::save(record);

        if (selectedMode() == QStringLiteral("daemon")) {
            const QString bareRoot = QFileInfo(bare).absolutePath();
            appendLog(QStringLiteral("正在启动局域网只读服务……"));
            m_serverManager->startReadOnly(bareRoot,
                                           m_addressCombo->currentText().trimmed(),
                                           static_cast<quint16>(m_portSpin->value()));
        } else {
            appendLog(QStringLiteral("SSH 地址已生成。请确认 A 电脑的 SSH Server 和防火墙配置。"));
        }

        m_deploymentRunning = false;
        m_nextButton->setVisible(false);
        m_backButton->setVisible(false);
        m_copyButton->setVisible(true);
        m_closeButton->setVisible(true);
    });
    connect(m_serverManager, &GitServerManager::logMessage,
            this, &DeploymentWizard::appendLog);
    connect(m_serverManager, &GitServerManager::serverError,
            this, [this](const QString &message) {
        appendLog(QStringLiteral("服务启动失败：%1").arg(message));
    });
}

void DeploymentWizard::reject()
{
    // 部署中关闭窗口会让用户看不到后续推送结果，因此要求先等待或明确停止流程。
    if (m_deploymentRunning) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
                    this,
                    QStringLiteral("部署正在进行"),
                    QStringLiteral("部署尚未完成，确定关闭窗口吗？"));
        if (answer != QMessageBox::Yes) {
            return;
        }
    }
    QDialog::reject();
}

QWidget *DeploymentWizard::createRepositoryPage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    QLabel *title = new QLabel(QStringLiteral("1. 选择工程与裸仓库位置"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    QLabel *description = new QLabel(
                QStringLiteral("工程目录保留为普通工作仓库，裸仓库会创建在工程目录之外。"),
                page);
    description->setWordWrap(true);
    layout->addWidget(description);

    QFormLayout *form = new QFormLayout;
    m_sourceEdit = new QLineEdit(page);
    QPushButton *sourceButton = new QPushButton(QStringLiteral("浏览…"), page);
    QWidget *sourceRow = new QWidget(page);
    QHBoxLayout *sourceLayout = new QHBoxLayout(sourceRow);
    sourceLayout->setContentsMargins(0, 0, 0, 0);
    sourceLayout->addWidget(m_sourceEdit, 1);
    sourceLayout->addWidget(sourceButton);
    form->addRow(QStringLiteral("工程文件夹"), sourceRow);

    m_bareRootEdit = new QLineEdit(page);
    QPushButton *rootButton = new QPushButton(QStringLiteral("浏览…"), page);
    QWidget *rootRow = new QWidget(page);
    QHBoxLayout *rootLayout = new QHBoxLayout(rootRow);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->addWidget(m_bareRootEdit, 1);
    rootLayout->addWidget(rootButton);
    form->addRow(QStringLiteral("裸仓库根目录"), rootRow);

    m_remoteNameEdit = new QLineEdit(page);
    form->addRow(QStringLiteral("远程名称"), m_remoteNameEdit);
    layout->addLayout(form);
    layout->addStretch();

    connect(sourceButton, &QPushButton::clicked,
            this, &DeploymentWizard::chooseSourceRepository);
    connect(rootButton, &QPushButton::clicked,
            this, &DeploymentWizard::chooseBareRoot);
    connect(m_sourceEdit, &QLineEdit::editingFinished,
            this, &DeploymentWizard::updateDefaultBareRoot);
    return page;
}

QWidget *DeploymentWizard::createServicePage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    QLabel *title = new QLabel(QStringLiteral("2. 选择服务方式"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    QFormLayout *form = new QFormLayout;
    m_modeCombo = new QComboBox(page);
    m_modeCombo->addItem(QStringLiteral("局域网临时只读服务"), QStringLiteral("daemon"));
    m_modeCombo->addItem(QStringLiteral("SSH 服务（推荐正式使用）"), QStringLiteral("ssh"));
    form->addRow(QStringLiteral("服务方式"), m_modeCombo);

    m_addressCombo = new QComboBox(page);
    m_addressCombo->setEditable(true);
    m_addressCombo->setModel(m_networkModel);
    form->addRow(QStringLiteral("A电脑地址"), m_addressCombo);

    m_portSpin = new QSpinBox(page);
    m_portSpin->setRange(1, 65535);
    m_portSpin->setValue(9418);
    form->addRow(QStringLiteral("端口"), m_portSpin);

    m_userLabel = new QLabel(QStringLiteral("SSH用户名"), page);
    m_sshUserEdit = new QLineEdit(page);
    const QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
    m_sshUserEdit->setText(environment.value(QStringLiteral("USER"),
                                              environment.value(QStringLiteral("USERNAME"))));
    form->addRow(m_userLabel, m_sshUserEdit);
    layout->addLayout(form);

    m_sshStatusLabel = new QLabel(page);
    m_sshStatusLabel->setWordWrap(true);
    m_sshStatusLabel->setObjectName(QStringLiteral("infoLabel"));
    layout->addWidget(m_sshStatusLabel);

    QLabel *securityNote = new QLabel(
                QStringLiteral("临时服务只允许 clone/fetch/pull，不开放匿名 push。"
                               "SSH 模式不会保存密码，也不会静默修改防火墙。"),
                page);
    securityNote->setWordWrap(true);
    securityNote->setObjectName(QStringLiteral("warningLabel"));
    layout->addWidget(securityNote);
    layout->addStretch();
    return page;
}

QWidget *DeploymentWizard::createResultPage()
{
    QWidget *page = new QWidget(this);
    QVBoxLayout *layout = new QVBoxLayout(page);
    QLabel *title = new QLabel(QStringLiteral("3. 部署结果"), page);
    title->setObjectName(QStringLiteral("pageTitle"));
    layout->addWidget(title);

    m_logEdit = new QPlainTextEdit(page);
    m_logEdit->setReadOnly(true);
    layout->addWidget(m_logEdit, 1);

    m_cloneUrlEdit = new QLineEdit(page);
    m_cloneUrlEdit->setReadOnly(true);
    m_cloneUrlEdit->setPlaceholderText(QStringLiteral("部署完成后将在这里显示克隆地址"));
    layout->addWidget(m_cloneUrlEdit);
    return page;
}

void DeploymentWizard::chooseSourceRepository()
{
    const QString directory = QFileDialog::getExistingDirectory(
                this, QStringLiteral("选择工程文件夹"), m_sourceEdit->text());
    if (!directory.isEmpty()) {
        m_sourceEdit->setText(directory);
        updateDefaultBareRoot();
    }
}

void DeploymentWizard::chooseBareRoot()
{
    const QString directory = QFileDialog::getExistingDirectory(
                this, QStringLiteral("选择裸仓库根目录"), m_bareRootEdit->text());
    if (!directory.isEmpty()) {
        m_bareRootEdit->setText(directory);
    }
}

void DeploymentWizard::updateDefaultBareRoot()
{
    if (!m_sourceEdit->text().trimmed().isEmpty()
            && m_bareRootEdit->text().trimmed().isEmpty()) {
        m_bareRootEdit->setText(PlatformUtils::defaultBareRoot(m_sourceEdit->text()));
    }
}

void DeploymentWizard::updateServiceFields()
{
    // daemon 模式需要监听地址和端口，SSH 模式只生成地址并提示系统管理员配置服务。
    const bool sshMode = selectedMode() == QStringLiteral("ssh");
    m_userLabel->setVisible(sshMode);
    m_sshUserEdit->setVisible(sshMode);
    m_portSpin->setValue(sshMode ? 22 : 9418);

    if (sshMode) {
        m_sshStatusLabel->setText(SshEnvironmentChecker::inspect().summary);
    } else {
        m_sshStatusLabel->setText(
                    QStringLiteral("服务仅监听所选地址，并在程序退出时停止。首次启动时系统可能询问防火墙权限。"));
    }
}

void DeploymentWizard::goBack()
{
    if (m_pages->currentIndex() == 1) {
        m_pages->setCurrentIndex(0);
        m_backButton->setEnabled(false);
        m_nextButton->setText(QStringLiteral("下一步"));
    } else if (m_pages->currentIndex() == 2 && !m_deploymentRunning) {
        m_pages->setCurrentIndex(0);
        m_backButton->setEnabled(false);
        m_nextButton->setText(QStringLiteral("下一步"));
    }
}

void DeploymentWizard::goNext()
{
    // 页面推进是一个小型 UI 状态机：输入页校验后进入服务页，服务页启动异步部署。
    if (m_pages->currentIndex() == 0) {
        if (!QFileInfo(m_sourceEdit->text().trimmed()).isDir()
                || m_bareRootEdit->text().trimmed().isEmpty()) {
            QMessageBox::warning(this,
                                 QStringLiteral("部署 Git 服务端"),
                                 QStringLiteral("请选择有效工程目录和裸仓库根目录。"));
            return;
        }
        m_pages->setCurrentIndex(1);
        m_backButton->setEnabled(true);
        m_nextButton->setText(QStringLiteral("开始部署"));
        return;
    }

    if (m_pages->currentIndex() == 1) {
        startDeployment();
    } else if (!m_deploymentRunning) {
        m_pages->setCurrentIndex(0);
        m_backButton->setEnabled(false);
        m_nextButton->setText(QStringLiteral("下一步"));
    }
}

void DeploymentWizard::startDeployment()
{
    // 启动前锁定关键输入，防止部署状态机读取到中途改变的源目录或裸仓库根目录。
    if (m_addressCombo->currentText().trimmed().isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("部署 Git 服务端"),
                             QStringLiteral("请填写 A 电脑可访问的地址。"));
        return;
    }
    if (selectedMode() == QStringLiteral("ssh")
            && m_sshUserEdit->text().trimmed().isEmpty()) {
        QMessageBox::warning(this,
                             QStringLiteral("部署 Git 服务端"),
                             QStringLiteral("请填写 SSH 用户名。"));
        return;
    }

    m_pages->setCurrentIndex(2);
    m_logEdit->clear();
    m_cloneUrlEdit->clear();
    m_backButton->setEnabled(false);
    m_nextButton->setEnabled(false);
    m_nextButton->setText(QStringLiteral("部署中…"));
    m_deploymentRunning = true;
    appendLog(QStringLiteral("部署路径检查已启动。"));
    m_bareManager->deploy(m_sourceEdit->text().trimmed(),
                          m_bareRootEdit->text().trimmed(),
                          m_remoteNameEdit->text().trimmed());
}

void DeploymentWizard::appendLog(const QString &message)
{
    // 部署日志只保留界面反馈，详细 Git 命令和标准输出同时进入主窗口统一终端。
    if (!message.isEmpty()) {
        m_logEdit->appendPlainText(QStringLiteral("[%1] %2")
                                   .arg(QTime::currentTime().toString(QStringLiteral("HH:mm:ss")),
                                        message));
    }
}

void DeploymentWizard::copyCloneUrl()
{
    QApplication::clipboard()->setText(m_cloneUrlEdit->text());
}

QString DeploymentWizard::buildCloneUrl(const QString &bareRepository) const
{
    // 根据 daemon/SSH 模式生成 B 电脑可直接使用的 clone 地址，不修改裸仓库路径。
    const QString host = m_addressCombo->currentText().trimmed();
    const int port = m_portSpin->value();
    if (selectedMode() == QStringLiteral("daemon")) {
        return QStringLiteral("git://%1:%2/%3")
                .arg(host)
                .arg(port)
                .arg(QFileInfo(bareRepository).fileName());
    }

    QUrl url;
    url.setScheme(QStringLiteral("ssh"));
    url.setUserName(m_sshUserEdit->text().trimmed());
    url.setHost(host);
    url.setPort(port);
    url.setPath(PlatformUtils::sshPath(bareRepository));
    return url.toString(QUrl::FullyEncoded);
}

QString DeploymentWizard::selectedMode() const
{
    return m_modeCombo ? m_modeCombo->currentData().toString() : QStringLiteral("daemon");
}
