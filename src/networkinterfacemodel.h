#ifndef NETWORKINTERFACEMODEL_H
#define NETWORKINTERFACEMODEL_H

#include <QStringListModel>

// 将本机可用 IPv4 地址暴露给部署向导的下拉框，避免网络枚举逻辑进入窗口类。
class NetworkInterfaceModel : public QStringListModel
{
    Q_OBJECT

public:
    explicit NetworkInterfaceModel(QObject *parent = nullptr);
    // refresh 重新枚举网卡地址，并保证列表至少包含回环地址。
    void refresh();
};

#endif // NETWORKINTERFACEMODEL_H
