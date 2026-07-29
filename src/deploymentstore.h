#ifndef DEPLOYMENTSTORE_H
#define DEPLOYMENTSTORE_H

#include "gittypes.h"

#include <QList>

// 部署记录的轻量持久化适配器。所有方法都是静态的，不持有窗口或服务对象。
class DeploymentStore
{
public:
    static QList<DeploymentRecord> load();
    static void save(const DeploymentRecord &record);
    static void remove(const QString &id);
};

#endif // DEPLOYMENTSTORE_H
