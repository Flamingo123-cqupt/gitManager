#ifndef COMMITGRAPHDELEGATE_H
#define COMMITGRAPHDELEGATE_H

#include <QStyledItemDelegate>

// 提交历史的纯绘制委托。模型提供提交数据，委托只负责节点、连线和文本布局。
class CommitGraphDelegate : public QStyledItemDelegate
{
    Q_OBJECT

public:
    explicit CommitGraphDelegate(QObject *parent = nullptr);

    // 依据当前行是否为合并提交绘制主线节点、父提交连线和提交摘要。
    void paint(QPainter *painter,
               const QStyleOptionViewItem &option,
               const QModelIndex &index) const override;
    QSize sizeHint(const QStyleOptionViewItem &option,
                   const QModelIndex &index) const override;
};

#endif // COMMITGRAPHDELEGATE_H
