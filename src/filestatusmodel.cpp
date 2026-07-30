#include "filestatusmodel.h"

#include <QBrush>
#include <QColor>
#include <QFileInfo>
#include <QPainter>
#include <QPixmap>
#include <QStandardItem>

namespace {

QIcon createStatusCircle(const QColor &color)
{
    const int size = 12;
    QPixmap pixmap(size, size);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.setBrush(color);
    painter.setPen(Qt::NoPen);
    painter.drawEllipse(1, 1, size - 2, size - 2);
    painter.end();
    return QIcon(pixmap);
}

} // namespace

FileStatusModel::FileStatusModel(QObject *parent)
    : QStandardItemModel(parent)
{
    setColumnCount(3);
    setHorizontalHeaderLabels(QStringList()
                              << QStringLiteral("文件")
                              << QStringLiteral("路径")
                              << QStringLiteral("状态"));
}

void FileStatusModel::setStatuses(const QList<GitFileStatus> &statuses)
{
    // 这里只移除旧数据行，不调用 clear()。QStandardItemModel::clear() 会同时清除
    // 表头和列结构，QTreeView 随后可能丢失"路径列隐藏、文件名列拉伸"等设置，
    // 最终出现文件名被压缩而右侧留有大量空白的问题。
    if (rowCount() > 0) {
        removeRows(0, rowCount());
    }

    QList<GitFileStatus> staged;
    QList<GitFileStatus> unstaged;
    QList<GitFileStatus> untracked;
    QList<GitFileStatus> conflicts;

    for (const GitFileStatus &status : statuses) {
        // GitRepositoryManager 已经完成状态分类，模型只负责把分类映射到对应分组。
        switch (status.category) {
        case FileCategory::Staged:
            staged.append(status);
            break;
        case FileCategory::Unstaged:
            unstaged.append(status);
            break;
        case FileCategory::Untracked:
            untracked.append(status);
            break;
        case FileCategory::Conflict:
            conflicts.append(status);
            break;
        }
    }

    const auto addGroup = [this](const QString &title, const QList<GitFileStatus> &items, const QColor &color) {
        if (items.isEmpty()) {
            return;
        }
        QStandardItem *group = createGroup(title, items.size(), color);
        QStandardItem *countItem = new QStandardItem(QString::number(items.size()));
        countItem->setTextAlignment(Qt::AlignCenter);
        countItem->setForeground(QBrush(QColor(QStringLiteral("#9d9d9d"))));
        countItem->setFlags(Qt::ItemIsEnabled);
        appendRow(QList<QStandardItem *>() << group << new QStandardItem << countItem);
        for (const GitFileStatus &status : items) {
            appendStatus(group, status);
        }
    };

    addGroup(QStringLiteral("冲突"), conflicts, QColor(QStringLiteral("#F14C4C")));
    addGroup(QStringLiteral("暂存的更改"), staged, QColor(QStringLiteral("#4EC9B0")));
    addGroup(QStringLiteral("更改"), unstaged, QColor(QStringLiteral("#CCA700")));
    addGroup(QStringLiteral("未跟踪文件"), untracked, QColor(QStringLiteral("#73C991")));
}

GitFileStatus FileStatusModel::statusAt(const QModelIndex &index) const
{
    if (!index.isValid()) {
        return GitFileStatus();
    }
    const QModelIndex firstColumn = index.sibling(index.row(), 0);
    return firstColumn.data(StatusRole).value<GitFileStatus>();
}

bool FileStatusModel::isFileIndex(const QModelIndex &index) const
{
    if (!index.isValid()) {
        return false;
    }
    const QModelIndex firstColumn = index.sibling(index.row(), 0);
    return firstColumn.data(StatusRole).isValid()
            && !firstColumn.data(IsGroupRole).toBool();
}

QStandardItem *FileStatusModel::createGroup(const QString &title, int count, const QColor &color)
{
    Q_UNUSED(count)
    QStandardItem *group = new QStandardItem(title);
    group->setData(true, IsGroupRole);
    group->setFlags(Qt::ItemIsEnabled);
    group->setIcon(createStatusCircle(color));
    QFont font = group->font();
    font.setBold(true);
    group->setFont(font);
    return group;
}

void FileStatusModel::appendStatus(QStandardItem *group, const GitFileStatus &status)
{
    const QFileInfo fileInfo(status.path);
    QStandardItem *nameItem = new QStandardItem(fileInfo.fileName());
    QStandardItem *pathItem = new QStandardItem(fileInfo.path() == QStringLiteral(".")
                                                 ? QString()
                                                 : fileInfo.path());
    QStandardItem *statusItem = new QStandardItem(statusText(status));

    nameItem->setData(QVariant::fromValue(status), StatusRole);
    // 三列共享同一个行结构，但只有第一列存储完整 GitFileStatus，右键菜单统一从第一列读取。
    nameItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    pathItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    statusItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    statusItem->setTextAlignment(Qt::AlignCenter);

    QColor color(QStringLiteral("#4EC9B0"));
    if (status.category == FileCategory::Conflict) {
        color = QColor(QStringLiteral("#F14C4C"));
    } else if (status.category == FileCategory::Unstaged) {
        color = QColor(QStringLiteral("#CCA700"));
    } else if (status.category == FileCategory::Untracked) {
        color = QColor(QStringLiteral("#73C991"));
    }

    statusItem->setForeground(QBrush(color));
    nameItem->setIcon(createStatusCircle(color));
    nameItem->setToolTip(status.path);
    pathItem->setToolTip(status.path);

    group->appendRow(QList<QStandardItem *>() << nameItem << pathItem << statusItem);
}

QString FileStatusModel::statusText(const GitFileStatus &status) const
{
    if (status.category == FileCategory::Conflict) {
        return QStringLiteral("C");
    }
    if (status.category == FileCategory::Untracked) {
        return QStringLiteral("U");
    }
    const QChar marker = status.category == FileCategory::Staged
            ? status.indexStatus
            : status.workTreeStatus;
    return marker == QLatin1Char('.') ? QStringLiteral("M") : QString(marker);
}