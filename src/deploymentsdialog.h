#ifndef DEPLOYMENTSDIALOG_H
#define DEPLOYMENTSDIALOG_H

#include "gittypes.h"

#include <QDialog>

class GitServerManager;
class QLabel;
class QPushButton;
class QTableWidget;

// 已部署仓库管理对话框。记录由 DeploymentStore 读取，运行中的 daemon 由主窗口共享。
class DeploymentsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit DeploymentsDialog(GitServerManager *serverManager,
                               QWidget *parent = nullptr);

private:
    // reload 会同时刷新表格和当前 daemon 的运行状态。
    void reload();
    int selectedRow() const;
    DeploymentRecord selectedRecord() const;
    void copyAddress();
    void openBareRepository();
    void toggleServer();
    void removeConfiguration();
    void updateServerButton();

    GitServerManager *m_serverManager;
    QList<DeploymentRecord> m_records;
    QTableWidget *m_table;
    QLabel *m_statusLabel;
    QPushButton *m_serverButton;
};

#endif // DEPLOYMENTSDIALOG_H
