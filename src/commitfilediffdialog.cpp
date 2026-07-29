#include "commitfilediffdialog.h"

#include <QFontDatabase>
#include <QLabel>
#include <QList>
#include <QPalette>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScrollBar>
#include <QSizePolicy>
#include <QSplitter>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFormat>
#include <QVBoxLayout>

namespace {

struct PendingDiffLine
{
    int number = 0;
    QString text;
};

struct AlignedDiffRow
{
    int oldNumber = 0;
    int newNumber = 0;
    QString oldText;
    QString newText;
    bool oldChanged = false;
    bool newChanged = false;
    bool separator = false;
};

class ElidedLabel : public QLabel
{
public:
    explicit ElidedLabel(const QString &text, QWidget *parent = nullptr)
        : QLabel(parent),
          m_fullText(text)
    {
        setToolTip(text);
    }

protected:
    void resizeEvent(QResizeEvent *event) override
    {
        QLabel::resizeEvent(event);
        setText(fontMetrics().elidedText(m_fullText,
                                         Qt::ElideMiddle,
                                         qMax(20, width() - 20)));
    }

private:
    QString m_fullText;
};

QList<AlignedDiffRow> parseUnifiedDiff(const QString &content)
{
    QList<AlignedDiffRow> rows;
    QList<PendingDiffLine> removedLines;
    QList<PendingDiffLine> addedLines;
    int oldLineNumber = 0;
    int newLineNumber = 0;
    bool insideHunk = false;

    const auto flushChangedLines = [&]() {
        const int rowCount = qMax(removedLines.size(), addedLines.size());
        for (int rowIndex = 0; rowIndex < rowCount; ++rowIndex) {
            AlignedDiffRow row;
            if (rowIndex < removedLines.size()) {
                row.oldNumber = removedLines.at(rowIndex).number;
                row.oldText = removedLines.at(rowIndex).text;
                row.oldChanged = true;
            }
            if (rowIndex < addedLines.size()) {
                row.newNumber = addedLines.at(rowIndex).number;
                row.newText = addedLines.at(rowIndex).text;
                row.newChanged = true;
            }
            rows.append(row);
        }
        removedLines.clear();
        addedLines.clear();
    };

    const QRegularExpression hunkExpression(
                QStringLiteral("^@@ -(\\d+)(?:,\\d+)? \\+(\\d+)(?:,\\d+)? @@"));
    const QStringList lines = content.split(QLatin1Char('\n'), QString::KeepEmptyParts);
    for (QString line : lines) {
        if (line.endsWith(QLatin1Char('\r'))) {
            line.chop(1);
        }

        if (line.startsWith(QStringLiteral("diff --git "))) {
            flushChangedLines();
            insideHunk = false;
            continue;
        }

        if (line.startsWith(QStringLiteral("@@ "))) {
            flushChangedLines();
            const QRegularExpressionMatch match = hunkExpression.match(line);
            if (!match.hasMatch()) {
                insideHunk = false;
                continue;
            }
            if (!rows.isEmpty()) {
                AlignedDiffRow separator;
                separator.separator = true;
                rows.append(separator);
            }
            oldLineNumber = match.captured(1).toInt();
            newLineNumber = match.captured(2).toInt();
            insideHunk = true;
            continue;
        }
        if (!insideHunk || line.startsWith(QStringLiteral("\\ No newline"))) {
            continue;
        }

        if (line.startsWith(QLatin1Char(' '))) {
            flushChangedLines();
            AlignedDiffRow row;
            row.oldNumber = oldLineNumber++;
            row.newNumber = newLineNumber++;
            row.oldText = line.mid(1);
            row.newText = row.oldText;
            rows.append(row);
        } else if (line.startsWith(QLatin1Char('-'))) {
            PendingDiffLine removed;
            removed.number = oldLineNumber++;
            removed.text = line.mid(1);
            removedLines.append(removed);
        } else if (line.startsWith(QLatin1Char('+'))) {
            PendingDiffLine added;
            added.number = newLineNumber++;
            added.text = line.mid(1);
            addedLines.append(added);
        }
    }
    flushChangedLines();
    return rows;
}

int numberWidth(const QList<AlignedDiffRow> &rows, bool oldSide)
{
    int maximum = 1;
    for (const AlignedDiffRow &row : rows) {
        maximum = qMax(maximum, oldSide ? row.oldNumber : row.newNumber);
    }
    return qMax(3, QString::number(maximum).size());
}

QString renderRows(const QList<AlignedDiffRow> &rows, bool oldSide)
{
    const int width = numberWidth(rows, oldSide);
    QStringList rendered;
    rendered.reserve(rows.size());
    for (const AlignedDiffRow &row : rows) {
        if (row.separator) {
            rendered.append(QString(width + 3, QLatin1Char(' ')) + QStringLiteral("..."));
            continue;
        }
        const int number = oldSide ? row.oldNumber : row.newNumber;
        const QString numberText = number > 0
                ? QString::number(number).rightJustified(width, QLatin1Char(' '))
                : QString(width, QLatin1Char(' '));
        rendered.append(QStringLiteral("%1 | %2")
                        .arg(numberText, oldSide ? row.oldText : row.newText));
    }
    return rendered.join(QLatin1Char('\n'));
}

void applyHighlights(QPlainTextEdit *editor,
                     const QList<AlignedDiffRow> &rows,
                     bool oldSide,
                     const QColor &changedColor,
                     const QColor &separatorColor)
{
    QList<QTextEdit::ExtraSelection> selections;
    for (int rowIndex = 0; rowIndex < rows.size(); ++rowIndex) {
        const AlignedDiffRow &row = rows.at(rowIndex);
        const bool changed = oldSide ? row.oldChanged : row.newChanged;
        if (!changed && !row.separator) {
            continue;
        }

        const QTextBlock block = editor->document()->findBlockByNumber(rowIndex);
        if (!block.isValid()) {
            continue;
        }
        QTextEdit::ExtraSelection selection;
        selection.cursor = QTextCursor(block);
        selection.format.setProperty(QTextFormat::FullWidthSelection, true);
        if (row.separator) {
            selection.format.setForeground(separatorColor);
        } else {
            selection.format.setBackground(changedColor);
        }
        selections.append(selection);
    }
    editor->setExtraSelections(selections);
}

QWidget *createDiffPane(const QString &labelText,
                        QPlainTextEdit *editor,
                        QWidget *parent)
{
    QWidget *pane = new QWidget(parent);
    QVBoxLayout *layout = new QVBoxLayout(pane);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    QLabel *label = new ElidedLabel(labelText, pane);
    label->setObjectName(QStringLiteral("diffPaneHeader"));
    label->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    label->setMinimumWidth(0);
    layout->addWidget(label);
    layout->addWidget(editor, 1);
    return pane;
}

} // namespace

CommitFileDiffDialog::CommitFileDiffDialog(const QString &title,
                                           const QString &oldLabel,
                                           const QString &newLabel,
                                           const QString &content,
                                           bool truncated,
                                           QWidget *parent)
    : QDialog(parent),
      m_oldTextEdit(new QPlainTextEdit(this)),
      m_newTextEdit(new QPlainTextEdit(this))
{
    setWindowTitle(title);
    setMinimumSize(820, 520);
    resize(1220, 760);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(8, 8, 8, 8);
    mainLayout->setSpacing(6);
    if (truncated) {
        QLabel *warning = new QLabel(
                    QStringLiteral("差异内容超过 16 MB，当前窗口只显示已读取部分；仓库数据未被修改。"),
                    this);
        warning->setObjectName(QStringLiteral("warningLabel"));
        mainLayout->addWidget(warning);
    }

    const QFont fixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    const QList<QPlainTextEdit *> editors = QList<QPlainTextEdit *>()
            << m_oldTextEdit << m_newTextEdit;
    for (QPlainTextEdit *editor : editors) {
        editor->setObjectName(QStringLiteral("commitDiffPane"));
        editor->setReadOnly(true);
        editor->setLineWrapMode(QPlainTextEdit::NoWrap);
        editor->setFont(fixedFont);
        editor->setCenterOnScroll(false);
    }

    const QList<AlignedDiffRow> rows = parseUnifiedDiff(content);
    if (rows.isEmpty()) {
        // 二进制文件、仅权限变化或空差异没有 @@ 文本块，保留原始 Git 输出
        // 方便用户判断具体原因，右栏给出明确说明。
        m_oldTextEdit->setPlainText(content.isEmpty()
                                    ? QStringLiteral("没有可显示的文本差异。")
                                    : content);
        m_newTextEdit->setPlainText(
                    QStringLiteral("未检测到可并排显示的文本行。\n"
                                   "该变更可能是二进制文件、空文件或文件模式变化。"));
    } else {
        m_oldTextEdit->setPlainText(renderRows(rows, true));
        m_newTextEdit->setPlainText(renderRows(rows, false));

        const bool darkTheme = palette().color(QPalette::Base).lightness() < 128;
        const QColor deletedColor = darkTheme
                ? QColor(120, 35, 35, 150) : QColor(255, 215, 218);
        const QColor addedColor = darkTheme
                ? QColor(35, 95, 50, 150) : QColor(214, 247, 221);
        const QColor separatorColor = palette().color(QPalette::Mid);
        applyHighlights(m_oldTextEdit, rows, true, deletedColor, separatorColor);
        applyHighlights(m_newTextEdit, rows, false, addedColor, separatorColor);
    }

    QSplitter *splitter = new QSplitter(Qt::Horizontal, this);
    splitter->setChildrenCollapsible(false);
    splitter->addWidget(createDiffPane(oldLabel, m_oldTextEdit, splitter));
    splitter->addWidget(createDiffPane(newLabel, m_newTextEdit, splitter));
    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 1);
    splitter->setSizes(QList<int>() << 600 << 600);
    mainLayout->addWidget(splitter, 1);

    // 两侧保持相同纵向位置，横向滚动也同步，便于逐行比较长代码。
    connect(m_oldTextEdit->verticalScrollBar(), &QScrollBar::valueChanged,
            this, [this](int value) {
        if (m_newTextEdit->verticalScrollBar()->value() != value) {
            m_newTextEdit->verticalScrollBar()->setValue(value);
        }
    });
    connect(m_newTextEdit->verticalScrollBar(), &QScrollBar::valueChanged,
            this, [this](int value) {
        if (m_oldTextEdit->verticalScrollBar()->value() != value) {
            m_oldTextEdit->verticalScrollBar()->setValue(value);
        }
    });
    connect(m_oldTextEdit->horizontalScrollBar(), &QScrollBar::valueChanged,
            this, [this](int value) {
        if (m_newTextEdit->horizontalScrollBar()->value() != value) {
            m_newTextEdit->horizontalScrollBar()->setValue(value);
        }
    });
    connect(m_newTextEdit->horizontalScrollBar(), &QScrollBar::valueChanged,
            this, [this](int value) {
        if (m_oldTextEdit->horizontalScrollBar()->value() != value) {
            m_oldTextEdit->horizontalScrollBar()->setValue(value);
        }
    });
}
