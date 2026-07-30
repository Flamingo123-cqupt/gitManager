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
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    QStyleOptionViewItem viewOption(option);
    initStyleOption(&viewOption, index);
    const QStyle *style = viewOption.widget ? viewOption.widget->style() : QApplication::style();
    style->drawPrimitive(QStyle::PE_PanelItemViewItem, &viewOption, painter, viewOption.widget);

    if (index.data(CommitModel::NodeTypeRole).toInt() == CommitModel::FileNode) {
        const QRect rect = option.rect.adjusted(8, 2, -8, -2);
        const int iconSize = 14;
        const int statusWidth = 20;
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
        const int textLeft = rect.left() + iconSize + 8;
        const int textWidth = qMax(20, rect.width() - iconSize - statusWidth - 14);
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

    const QRect rect = option.rect.adjusted(10, 5, -10, -5);
    const int graphX = rect.left() + 14;
    const int centerY = rect.center().y();
    const int nodeRadius = 4;
    const QColor graphColor(QStringLiteral("#5a9fd4"));
    const QColor graphColorDark(QStringLiteral("#3a7fbf"));

    painter->setRenderHint(QPainter::Antialiasing, true);

    // Draw connection lines above and below the node
    QPen linePen(graphColor, 1.5);
    painter->setPen(linePen);
    if (index.row() > 0) {
        painter->drawLine(graphX, rect.top() - 5, graphX, centerY - nodeRadius - 2);
    }
    painter->drawLine(graphX, centerY + nodeRadius + 2, graphX, rect.bottom() + 5);

    // Draw filled commit node with subtle border
    painter->setBrush(graphColor);
    painter->setPen(QPen(graphColorDark, 1.5));
    painter->drawEllipse(QPoint(graphX, centerY), nodeRadius, nodeRadius);

    // Draw merge branch line for merge commits
    const QStringList parents = index.data(CommitModel::ParentsRole).toStringList();
    if (parents.size() > 1) {
        QPen mergePen(graphColor, 1.2);
        mergePen.setStyle(Qt::DotLine);
        painter->setPen(mergePen);
        QPainterPath mergePath;
        mergePath.moveTo(graphX + nodeRadius, centerY);
        mergePath.cubicTo(graphX + 18, centerY + 8,
                          graphX + 18, rect.bottom() + 1,
                          graphX + 32, rect.bottom() + 5);
        painter->setBrush(Qt::NoBrush);
        painter->drawPath(mergePath);
    }

    // Draw commit text
    const int textLeft = graphX + 30;
    const int availableWidth = qMax(20, rect.right() - textLeft);

    // Subject line
    QFont subjectFont = option.font;
    subjectFont.setBold(true);
    subjectFont.setPointSize(qMin(subjectFont.pointSize(), 11));
    painter->setFont(subjectFont);
    const bool selected = option.state.testFlag(QStyle::State_Selected);
    painter->setPen(selected
                    ? option.palette.highlightedText().color()
                    : option.palette.text().color());
    const QFontMetrics subjectMetrics(subjectFont);
    const QString subject = subjectMetrics.elidedText(
                index.data(CommitModel::SubjectRole).toString(),
                Qt::ElideRight, availableWidth);
    painter->drawText(QRect(textLeft, rect.top(), availableWidth, 22),
                      Qt::AlignLeft | Qt::AlignVCenter, subject);

    // Author / date / hash line
    QFont detailFont = option.font;
    detailFont.setPointSize(qMax(8, detailFont.pointSize() - 1));
    painter->setFont(detailFont);
    const QColor mutedColor = selected
            ? option.palette.highlightedText().color().darker(120)
            : option.palette.mid().color();
    painter->setPen(mutedColor);
    QString detail = QStringLiteral("%1  %2  %3")
            .arg(index.data(CommitModel::ShortHashRole).toString(),
                 index.data(CommitModel::AuthorRole).toString(),
                 index.data(CommitModel::DateRole).toString());
    if (index.data(CommitModel::FilesLoadingRole).toBool()) {
        detail.append(QStringLiteral("  正在读取更改..."));
    }
    painter->drawText(QRect(textLeft, rect.top() + 22, availableWidth, 18),
                      Qt::AlignLeft | Qt::AlignVCenter,
                      QFontMetrics(detailFont).elidedText(detail, Qt::ElideRight, availableWidth));

    // Decorations line (tags/branches)
    const QString decorations = index.data(CommitModel::DecorationsRole).toString();
    if (!decorations.isEmpty()) {
        painter->setPen(QColor(QStringLiteral("#4EC9B0")));
        painter->drawText(QRect(textLeft, rect.top() + 40, availableWidth, 16),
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
        return QSize(option.rect.width(), 28);
    }
    return QSize(option.rect.width(), 64);
}