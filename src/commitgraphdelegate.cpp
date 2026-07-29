#include "commitgraphdelegate.h"

#include "commitmodel.h"

#include <QApplication>
#include <QFontMetrics>
#include <QPainter>
#include <QStyle>

namespace {

QColor statusColor(const QChar status)
{
    switch (status.toLatin1()) {
    case 'A':
        return QColor(QStringLiteral("#4EC9B0"));
    case 'D':
        return QColor(QStringLiteral("#F14C4C"));
    case 'R':
    case 'C':
        return QColor(QStringLiteral("#4FC1FF"));
    case 'M':
    default:
        return QColor(QStringLiteral("#CCA700"));
    }
}

} // namespace

CommitGraphDelegate::CommitGraphDelegate(QObject *parent)
    : QStyledItemDelegate(parent)
{
}

void CommitGraphDelegate::paint(QPainter *painter,
                                const QStyleOptionViewItem &option,
                                const QModelIndex &index) const
{
    // 委托不修改模型数据，只在当前行矩形内绘制。所有 painter 状态都在函数内保存/恢复，
    // 避免影响 QListView 后续行的字体、画笔和抗锯齿设置。
    painter->save();

    QStyleOptionViewItem viewOption(option);
    initStyleOption(&viewOption, index);
    const QStyle *style = viewOption.widget ? viewOption.widget->style() : QApplication::style();
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &viewOption, painter, viewOption.widget);

    if (index.data(CommitModel::NodeTypeRole).toInt() == CommitModel::FileNode) {
        // 文件子节点采用紧凑单行布局，状态码固定靠右，长路径只压缩中间文本。
        const QRect rect = option.rect.adjusted(6, 2, -8, -2);
        const int iconSize = 16;
        const int statusWidth = 22;
        const bool selected = option.state.testFlag(QStyle::State_Selected);
        const QColor textColor = selected
                ? option.palette.highlightedText().color()
                : option.palette.text().color();

        style->standardIcon(QStyle::SP_FileIcon).paint(
                    painter,
                    QRect(rect.left(), rect.center().y() - iconSize / 2,
                          iconSize, iconSize));

        const QString originalPath = index.data(CommitModel::OriginalPathRole).toString();
        const QString path = index.data(CommitModel::PathRole).toString();
        const QString displayPath = originalPath.isEmpty()
                ? path : QStringLiteral("%1 -> %2").arg(originalPath, path);
        const int textLeft = rect.left() + iconSize + 7;
        const int textWidth = qMax(20, rect.width() - iconSize - statusWidth - 13);
        painter->setFont(option.font);
        painter->setPen(textColor);
        painter->drawText(QRect(textLeft, rect.top(), textWidth, rect.height()),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          QFontMetrics(option.font).elidedText(displayPath,
                                                               Qt::ElideMiddle,
                                                               textWidth));

        const QString statusText = index.data(CommitModel::StatusRole).toString();
        const QChar status = statusText.isEmpty() ? QChar() : statusText.at(0);
        painter->setPen(selected ? textColor : statusColor(status));
        QFont statusFont = option.font;
        statusFont.setBold(true);
        painter->setFont(statusFont);
        painter->drawText(QRect(rect.right() - statusWidth, rect.top(),
                                statusWidth, rect.height()),
                          Qt::AlignRight | Qt::AlignVCenter,
                          QString(status));
        painter->restore();
        return;
    }

    const QRect rect = option.rect.adjusted(8, 4, -8, -4);
    const int graphX = rect.left() + 14;
    const int centerY = rect.center().y();
    const QColor graphColor(QStringLiteral("#3794FF"));

    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->setPen(QPen(graphColor, 2));
    if (index.row() > 0) {
        painter->drawLine(graphX, rect.top() - 4, graphX, centerY - 6);
    }
    painter->drawLine(graphX, centerY + 6, graphX, rect.bottom() + 4);
    painter->setBrush(option.palette.base());
    painter->drawEllipse(QPoint(graphX, centerY), 5, 5);

    const QStringList parents = index.data(CommitModel::ParentsRole).toStringList();
    if (parents.size() > 1) {
        // 多父提交使用一条弯曲支线提示合并关系；普通提交只绘制主线节点。
        QPainterPath mergePath;
        mergePath.moveTo(graphX, centerY + 5);
        mergePath.cubicTo(graphX + 18, centerY + 10,
                          graphX + 18, rect.bottom(),
                          graphX + 30, rect.bottom() + 4);
        painter->drawPath(mergePath);
    }

    const int textLeft = graphX + 28;
    const int availableWidth = qMax(20, rect.right() - textLeft);
    QFont subjectFont = option.font;
    subjectFont.setBold(true);
    painter->setFont(subjectFont);
    painter->setPen(option.palette.text().color());
    const QFontMetrics subjectMetrics(subjectFont);
    const QString subject = subjectMetrics.elidedText(index.data(CommitModel::SubjectRole).toString(),
                                                       Qt::ElideRight,
                                                       availableWidth);
    painter->drawText(QRect(textLeft, rect.top(), availableWidth, 24),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      subject);

    QFont detailFont = option.font;
    detailFont.setPointSize(qMax(8, detailFont.pointSize() - 1));
    painter->setFont(detailFont);
    painter->setPen(option.palette.mid().color());
    QString detail = QStringLiteral("%1  %2  %3")
            .arg(index.data(CommitModel::ShortHashRole).toString(),
                 index.data(CommitModel::AuthorRole).toString(),
                 index.data(CommitModel::DateRole).toString());
    if (index.data(CommitModel::FilesLoadingRole).toBool()) {
        detail.append(QStringLiteral("  正在读取更改..."));
    }
    painter->drawText(QRect(textLeft, rect.top() + 24, availableWidth, 20),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      QFontMetrics(detailFont).elidedText(detail, Qt::ElideRight, availableWidth));

    const QString decorations = index.data(CommitModel::DecorationsRole).toString();
    if (!decorations.isEmpty()) {
        painter->setPen(QColor(QStringLiteral("#4EC9B0")));
        painter->drawText(QRect(textLeft, rect.top() + 43, availableWidth, 18),
                          Qt::AlignLeft | Qt::AlignVCenter,
                          QFontMetrics(detailFont).elidedText(decorations,
                                                             Qt::ElideRight,
                                                             availableWidth));
    }

    painter->restore();
}

QSize CommitGraphDelegate::sizeHint(const QStyleOptionViewItem &option,
                                    const QModelIndex &index) const
{
    if (index.data(CommitModel::NodeTypeRole).toInt() == CommitModel::FileNode) {
        return QSize(option.rect.width(), 30);
    }
    return QSize(option.rect.width(), 70);
}
