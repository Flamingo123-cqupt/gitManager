#include "networkinterfacemodel.h"

#include <QAbstractSocket>
#include <QHostAddress>
#include <QNetworkInterface>
#include <QSet>

NetworkInterfaceModel::NetworkInterfaceModel(QObject *parent)
    : QStringListModel(parent)
{
    refresh();
}

void NetworkInterfaceModel::refresh()
{
    QStringList addresses;
    QSet<QString> uniqueAddresses;

    const QList<QHostAddress> allAddresses = QNetworkInterface::allAddresses();
    for (const QHostAddress &address : allAddresses) {
        // 部署向导只需要局域网 IPv4 地址，过滤 IPv6、回环和重复网卡结果。
        if (address.protocol() != QAbstractSocket::IPv4Protocol || address.isLoopback()) {
            continue;
        }
        const QString text = address.toString();
        if (!text.isEmpty() && !uniqueAddresses.contains(text)) {
            uniqueAddresses.insert(text);
            addresses.append(text);
        }
    }

    if (addresses.isEmpty()) {
        // 没有可用网卡时仍给出可绑定的回环地址，保证向导可以继续编辑配置。
        addresses.append(QStringLiteral("127.0.0.1"));
    }
    setStringList(addresses);
}
