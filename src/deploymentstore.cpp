#include "deploymentstore.h"

#include <QSettings>

QList<DeploymentRecord> DeploymentStore::load()
{
    QList<DeploymentRecord> records;
    QSettings settings;
    // 使用数组保存多条记录，字段名保持稳定，便于不同平台和后续版本读取。
    const int count = settings.beginReadArray(QStringLiteral("deployments"));
    for (int index = 0; index < count; ++index) {
        settings.setArrayIndex(index);
        DeploymentRecord record;
        record.id = settings.value(QStringLiteral("id")).toString();
        record.name = settings.value(QStringLiteral("name")).toString();
        record.sourcePath = settings.value(QStringLiteral("sourcePath")).toString();
        record.barePath = settings.value(QStringLiteral("barePath")).toString();
        record.mode = settings.value(QStringLiteral("mode")).toString();
        record.host = settings.value(QStringLiteral("host")).toString();
        record.port = static_cast<quint16>(settings.value(QStringLiteral("port")).toUInt());
        record.cloneUrl = settings.value(QStringLiteral("cloneUrl")).toString();
        record.deployedAt = QDateTime::fromString(
                    settings.value(QStringLiteral("deployedAt")).toString(), Qt::ISODate);
        if (!record.id.isEmpty()) {
            records.append(record);
        }
    }
    settings.endArray();
    return records;
}

void DeploymentStore::save(const DeploymentRecord &record)
{
    // QSettings 数组没有按 id 原地更新接口，因此先读出全部记录，再整体写回。
    QList<DeploymentRecord> records = load();
    bool replaced = false;
    for (DeploymentRecord &existing : records) {
        if (existing.id == record.id) {
            existing = record;
            replaced = true;
            break;
        }
    }
    if (!replaced) {
        records.append(record);
    }

    QSettings settings;
    settings.beginWriteArray(QStringLiteral("deployments"));
    for (int index = 0; index < records.size(); ++index) {
        const DeploymentRecord &item = records.at(index);
        settings.setArrayIndex(index);
        settings.setValue(QStringLiteral("id"), item.id);
        settings.setValue(QStringLiteral("name"), item.name);
        settings.setValue(QStringLiteral("sourcePath"), item.sourcePath);
        settings.setValue(QStringLiteral("barePath"), item.barePath);
        settings.setValue(QStringLiteral("mode"), item.mode);
        settings.setValue(QStringLiteral("host"), item.host);
        settings.setValue(QStringLiteral("port"), item.port);
        settings.setValue(QStringLiteral("cloneUrl"), item.cloneUrl);
        settings.setValue(QStringLiteral("deployedAt"), item.deployedAt.toString(Qt::ISODate));
    }
    settings.endArray();
}

void DeploymentStore::remove(const QString &id)
{
    // 删除后重写数组，避免留下旧数组长度和孤立字段。
    QList<DeploymentRecord> records = load();
    for (int index = records.size() - 1; index >= 0; --index) {
        if (records.at(index).id == id) {
            records.removeAt(index);
        }
    }

    QSettings settings;
    settings.remove(QStringLiteral("deployments"));
    settings.beginWriteArray(QStringLiteral("deployments"));
    for (int index = 0; index < records.size(); ++index) {
        const DeploymentRecord &item = records.at(index);
        settings.setArrayIndex(index);
        settings.setValue(QStringLiteral("id"), item.id);
        settings.setValue(QStringLiteral("name"), item.name);
        settings.setValue(QStringLiteral("sourcePath"), item.sourcePath);
        settings.setValue(QStringLiteral("barePath"), item.barePath);
        settings.setValue(QStringLiteral("mode"), item.mode);
        settings.setValue(QStringLiteral("host"), item.host);
        settings.setValue(QStringLiteral("port"), item.port);
        settings.setValue(QStringLiteral("cloneUrl"), item.cloneUrl);
        settings.setValue(QStringLiteral("deployedAt"), item.deployedAt.toString(Qt::ISODate));
    }
    settings.endArray();
}
