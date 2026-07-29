#include "deploymentsdialog.h"

#include "deploymentstore.h"
#include "gitservermanager.h"
#include "platformutils.h"

#include <QApplication>
#include <QClipboard>
#include <QFileInfo>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

DeploymentsDialog::DeploymentsDialog(GitServerManager *serverManager, QWidget *parent)
    : QDialog(parent),
      m_serverManager(serverManager),
      m_table(new QTableWidget(this)),
      m_statusLabel(new QLabel(this)),
      m_serverButton(new QPushButton(QStringLiteral("启动只读服务"), this))
{
    // 表格显示持久化记录，服务按钮只操作主窗口共享的 GitServerManager 实例。
    setWindowTitle(QStringLiteral("已部署仓库"));
    resize(1050, 480);

    m_table->setColumnCount(6);
    m_table->setHorizontalHeaderLabels(QStringList()
                                       << QStringLiteral("工程")
                                       << QStringLiteral("裸仓库")
                                       << QStringLiteral("方式")
                                       << QStringLiteral("地址")
                                       << QStringLiteral("部署时间")
                                       << QStringLiteral("工作仓库"));
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->addWidget(m_table, 1);
    mainLayout->addWidget(m_statusLabel);

    QHBoxLayout *buttonLayout = new QHBoxLayout;
    QPushButton *copyButton = new QPushButton(QStringLiteral("复制克隆地址"), this);
    QPushButton *openButton = new QPushButton(QStringLiteral("打开裸仓库目录"), this);
    QPushButton *removeButton = new QPushButton(QStringLiteral("删除配置"), this);
    QPushButton *closeButton = new QPushButton(QStringLiteral("关闭"), this);
    buttonLayout->addWidget(copyButton);
    buttonLayout->addWidget(openButton);
    buttonLayout->addWidget(m_serverButton);
    buttonLayout->addWidget(removeButton);
    buttonLayout->addStretch();
    buttonLayout->addWidget(closeButton);
    mainLayout->addLayout(buttonLayout);

    connect(copyButton, &QPushButton::clicked, this, &DeploymentsDialog::copyAddress);
    connect(openButton, &QPushButton::clicked, this, &DeploymentsDialog::openBareRepository);
    connect(m_serverButton, &QPushButton::clicked, this, &DeploymentsDialog::toggleServer);
    connect(removeButton, &QPushButton::clicked, this, &DeploymentsDialog::removeConfiguration);
    connect(closeButton, &QPushButton::clicked, this, &QDialog::accept);
    connect(m_serverManager, &GitServerManager::runningChanged,
            this, [this](bool) { updateServerButton(); });
    connect(m_serverManager, &GitServerManager::serverError,
            this, [this](const QString &message) { m_statusLabel->setText(message); });
    connect(m_serverManager, &GitServerManager::logMessage,
            this, [this](const QString &message) { m_statusLabel->setText(message); });

    reload();
}

void DeploymentsDialog::reload()
{
    // 每次打开和服务状态变化都重新读取记录，避免对话框保留已删除或旧地址。
    m_records = DeploymentStore::load();
    m_table->setRowCount(m_records.size());
    for (int row = 0; row < m_records.size(); ++row) {
        const DeploymentRecord &record = m_records.at(row);
        m_table->setItem(row, 0, new QTableWidgetItem(record.name));
        m_table->setItem(row, 1, new QTableWidgetItem(record.barePath));
        m_table->setItem(row, 2, new QTableWidgetItem(
                             record.mode == QStringLiteral("ssh")
                             ? QStringLiteral("SSH") : QStringLiteral("局域网只读")));
        m_table->setItem(row, 3, new QTableWidgetItem(
                             QStringLiteral("%1:%2").arg(record.host).arg(record.port)));
        m_table->setItem(row, 4, new QTableWidgetItem(
                             record.deployedAt.toString(QStringLiteral("yyyy-MM-dd HH:mm"))));
        m_table->setItem(row, 5, new QTableWidgetItem(record.sourcePath));
    }
    if (!m_records.isEmpty()) {
        m_table->selectRow(0);
    }
    m_statusLabel->setText(m_records.isEmpty()
                           ? QStringLiteral("暂无部署记录。")
                           : QStringLiteral("删除配置不会删除裸仓库数据。"));
    updateServerButton();
}

int DeploymentsDialog::selectedRow() const
{
    return m_table->currentRow();
}

DeploymentRecord DeploymentsDialog::selectedRecord() const
{
    const int row = selectedRow();
    if (row < 0 || row >= m_records.size()) {
        return DeploymentRecord();
    }
    return m_records.at(row);
}

void DeploymentsDialog::copyAddress()
{
    const DeploymentRecord record = selectedRecord();
    if (!record.cloneUrl.isEmpty()) {
        QApplication::clipboard()->setText(record.cloneUrl);
        m_statusLabel->setText(QStringLiteral("克隆地址已复制。"));
    }
}

void DeploymentsDialog::openBareRepository()
{
    const DeploymentRecord record = selectedRecord();
    if (!record.barePath.isEmpty()) {
        PlatformUtils::openInFileManager(record.barePath);
    }
}

void DeploymentsDialog::toggleServer()
{
    // daemon 只允许在记录存在且裸仓库目录有效时启动；停止则交给服务管理器优雅收尾。
    if (m_serverManager->isRunning()) {
        m_serverManager->stop();
        return;
    }

    const DeploymentRecord record = selectedRecord();
    if (record.id.isEmpty()) {
        return;
    }
    if (record.mode != QStringLiteral("daemon")) {
        QMessageBox::information(this,
                                 QStringLiteral("SSH 部署"),
                                 QStringLiteral("SSH 服务由操作系统管理，本工具不会静默启动或修改系统服务。"));
        return;
    }
    m_serverManager->startReadOnly(QFileInfo(record.barePath).absolutePath(),
                                   record.host,
                                   record.port);
}

void DeploymentsDialog::removeConfiguration()
{
    // 删除的是本地配置记录，不删除裸仓库目录和其中的 Git 数据。
    const DeploymentRecord record = selectedRecord();
    if (record.id.isEmpty()) {
        return;
    }
    const QMessageBox::StandardButton answer = QMessageBox::question(
                this,
                QStringLiteral("删除部署配置"),
                QStringLiteral("只删除“%1”的部署记录，不会删除裸仓库。确定继续吗？")
                .arg(record.name));
    if (answer != QMessageBox::Yes) {
        return;
    }
    DeploymentStore::remove(record.id);
    reload();
}

void DeploymentsDialog::updateServerButton()
{
    m_serverButton->setText(m_serverManager->isRunning()
                            ? QStringLiteral("停止只读服务")
                            : QStringLiteral("启动只读服务"));
}
