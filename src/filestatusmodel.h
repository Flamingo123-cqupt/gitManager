#ifndef FILESTATUSMODEL_H
#define FILESTATUSMODEL_H

#include "gittypes.h"

#include <QStandardItemModel>

// 将 GitFileStatus 列表转换为“暂存/更改/未跟踪/冲突”分组树模型。
// 模型只保存当前快照，不在内部执行 Git 命令。
class FileStatusModel : public QStandardItemModel
{
    Q_OBJECT

public:
    // 状态对象放入 StatusRole，分组节点用 IsGroupRole 区分，避免依赖列文本判断。
    enum Role
    {
        StatusRole = Qt::UserRole + 1,
        IsGroupRole
    };

    explicit FileStatusModel(QObject *parent = nullptr);

    // setStatuses 替换根节点下的数据行，但保留表头和列结构，避免视图列宽被重置。
    void setStatuses(const QList<GitFileStatus> &statuses);
    GitFileStatus statusAt(const QModelIndex &index) const;
    bool isFileIndex(const QModelIndex &index) const;

private:
    QStandardItem *createGroup(const QString &title, int count, const QColor &color);
    void appendStatus(QStandardItem *group, const GitFileStatus &status);
    QString statusText(const GitFileStatus &status) const;
};

#endif // FILESTATUSMODEL_H
