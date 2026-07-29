#include "gitterminalwidget.h"

#include <QDateTime>
#include <QDir>
#include <QEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QPlainTextEdit>
#include <QStyle>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

// Git 的机器可读输出会使用 NUL、记录分隔符和字段分隔符。终端将记录分隔符
// 当作换行显示，并把字段分隔符转换为可见文本，避免产生一个超长不可读行。
int firstRecordSeparator(const QByteArray &buffer)
{
    int position = -1;
    const char separators[] = {'\n', '\r', '\0', 0x1e};
    for (char separator : separators) {
        const int candidate = buffer.indexOf(separator);
        if (candidate >= 0 && (position < 0 || candidate < position)) {
            position = candidate;
        }
    }
    return position;
}

QString visibleOutputText(const QByteArray &data)
{
    const QString decoded = QString::fromUtf8(data);
    QString visible;
    visible.reserve(decoded.size());
    for (const QChar character : decoded) {
        if (character.unicode() == 0x1f) {
            visible.append(QStringLiteral(" | "));
        } else if (character.unicode() < 0x20 && character != QLatin1Char('\t')) {
            visible.append(QStringLiteral("\\x%1")
                           .arg(character.unicode(), 2, 16, QLatin1Char('0')));
        } else {
            visible.append(character);
        }
    }
    return visible;
}

} // namespace

GitTerminalWidget::GitTerminalWidget(QWidget *parent)
    : QWidget(parent),
      m_outputEdit(new QPlainTextEdit(this)),
      m_inputEdit(new QLineEdit(this)),
      m_historyIndex(0)
{
    setObjectName(QStringLiteral("gitTerminal"));

    const QFont fixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    m_outputEdit->setObjectName(QStringLiteral("terminalOutput"));
    m_outputEdit->setReadOnly(true);
    m_outputEdit->setUndoRedoEnabled(false);
    m_outputEdit->setFont(fixedFont);
    m_outputEdit->document()->setMaximumBlockCount(10000);

    m_inputEdit->setObjectName(QStringLiteral("terminalInput"));
    m_inputEdit->setFont(fixedFont);
    m_inputEdit->setPlaceholderText(QStringLiteral("git status"));
    m_inputEdit->installEventFilter(this);

    QLabel *promptLabel = new QLabel(QStringLiteral("git>"), this);
    promptLabel->setObjectName(QStringLiteral("terminalPrompt"));
    promptLabel->setFont(fixedFont);

    QToolButton *clearButton = new QToolButton(this);
    clearButton->setObjectName(QStringLiteral("terminalClearButton"));
    clearButton->setIcon(style()->standardIcon(QStyle::SP_TrashIcon));
    clearButton->setToolTip(QStringLiteral("清空终端"));
    clearButton->setAutoRaise(true);

    QHBoxLayout *inputLayout = new QHBoxLayout;
    inputLayout->setContentsMargins(8, 4, 6, 6);
    inputLayout->setSpacing(6);
    inputLayout->addWidget(promptLabel);
    inputLayout->addWidget(m_inputEdit, 1);
    inputLayout->addWidget(clearButton);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(0, 0, 0, 0);
    mainLayout->setSpacing(0);
    mainLayout->addWidget(m_outputEdit, 1);
    mainLayout->addLayout(inputLayout);

    connect(m_inputEdit, &QLineEdit::returnPressed,
            this, &GitTerminalWidget::submitCurrentCommand);
    connect(clearButton, &QToolButton::clicked,
            this, &GitTerminalWidget::clearTerminal);
}

void GitTerminalWidget::appendCommand(quint64 commandId,
                                      const QString &workingDirectory,
                                      const QString &commandLine,
                                      const QString &purpose)
{
    m_commandPurposes.insert(commandId, purpose);
    const QString timestamp = QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss"));
    const QString nativeDirectory = QDir::toNativeSeparators(workingDirectory);
    appendLine(QStringLiteral("[%1] [#%2] %3> %4")
               .arg(timestamp)
               .arg(commandId)
               .arg(nativeDirectory, commandLine),
               commandColor(),
               true);
}

void GitTerminalWidget::appendOutput(quint64 commandId,
                                     const QByteArray &data,
                                     bool standardError)
{
    QHash<quint64, QByteArray> &buffers = standardError
            ? m_standardErrorBuffers
            : m_standardOutputBuffers;
    buffers[commandId].append(data);
    drainOutputBuffer(commandId, standardError, false);
}

void GitTerminalWidget::finishCommand(quint64 commandId,
                                      int exitCode,
                                      bool truncated)
{
    // finished 信号到达前 QProcess 已经补读了尾部数据，此处强制刷新无换行的最后一段。
    drainOutputBuffer(commandId, false, true);
    drainOutputBuffer(commandId, true, true);

    if (truncated) {
        appendLine(QStringLiteral("[#%1] 输出超过显示保护上限，后续内容已截断。")
                   .arg(commandId),
                   errorColor());
    }

    const QString purpose = m_commandPurposes.take(commandId);
    const QString label = purpose.isEmpty() ? QStringLiteral("Git 命令") : purpose;
    const QString result = exitCode == 0
            ? QStringLiteral("[#%1] %2完成，退出码 0").arg(commandId).arg(label)
            : QStringLiteral("[#%1] %2失败，退出码 %3")
              .arg(commandId).arg(label).arg(exitCode);
    appendLine(result, exitCode == 0 ? successColor() : errorColor());
}

void GitTerminalWidget::appendSystemMessage(const QString &message, bool error)
{
    appendLine(QStringLiteral("[终端] %1").arg(message),
               error ? errorColor() : secondaryColor());
}

void GitTerminalWidget::clearTerminal()
{
    m_outputEdit->clear();
}

void GitTerminalWidget::focusCommandInput()
{
    m_inputEdit->setFocus(Qt::ShortcutFocusReason);
}

void GitTerminalWidget::refreshThemeColors()
{
    // QTextCharFormat 会保存插入时的前景色。主题切换后统一把历史文本恢复为
    // 新主题的正文色，避免深色主题中的浅色输出在浅色背景上不可见。
    QTextCursor cursor(m_outputEdit->document());
    cursor.select(QTextCursor::Document);
    QTextCharFormat format;
    format.setForeground(m_outputEdit->palette().color(QPalette::Text));
    cursor.mergeCharFormat(format);
}

bool GitTerminalWidget::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_inputEdit && event->type() == QEvent::KeyPress) {
        QKeyEvent *keyEvent = static_cast<QKeyEvent *>(event);
        if (keyEvent->key() == Qt::Key_Up && !m_history.isEmpty()) {
            m_historyIndex = qMax(0, m_historyIndex - 1);
            m_inputEdit->setText(m_history.at(m_historyIndex));
            m_inputEdit->setCursorPosition(m_inputEdit->text().size());
            return true;
        }
        if (keyEvent->key() == Qt::Key_Down && !m_history.isEmpty()) {
            m_historyIndex = qMin(m_history.size(), m_historyIndex + 1);
            m_inputEdit->setText(m_historyIndex < m_history.size()
                                 ? m_history.at(m_historyIndex)
                                 : QString());
            m_inputEdit->setCursorPosition(m_inputEdit->text().size());
            return true;
        }

        // 用户从历史命令中开始编辑后，下一次上方向键应从最新记录重新定位。
        if (keyEvent->key() != Qt::Key_Shift
                && keyEvent->key() != Qt::Key_Control
                && keyEvent->key() != Qt::Key_Alt) {
            m_historyIndex = m_history.size();
        }
    }
    return QWidget::eventFilter(watched, event);
}

void GitTerminalWidget::submitCurrentCommand()
{
    const QString commandLine = m_inputEdit->text().trimmed();
    if (commandLine.isEmpty()) {
        return;
    }

    if (m_history.isEmpty() || m_history.constLast() != commandLine) {
        m_history.append(commandLine);
        if (m_history.size() > 100) {
            m_history.removeFirst();
        }
    }
    m_historyIndex = m_history.size();
    m_inputEdit->clear();

    if (commandLine.compare(QStringLiteral("clear"), Qt::CaseInsensitive) == 0
            || commandLine.compare(QStringLiteral("cls"), Qt::CaseInsensitive) == 0) {
        clearTerminal();
        return;
    }
    emit commandSubmitted(commandLine);
}

void GitTerminalWidget::drainOutputBuffer(quint64 commandId,
                                          bool standardError,
                                          bool flushRemainder)
{
    QHash<quint64, QByteArray> &buffers = standardError
            ? m_standardErrorBuffers
            : m_standardOutputBuffers;
    QByteArray &buffer = buffers[commandId];

    int separatorPosition = firstRecordSeparator(buffer);
    while (separatorPosition >= 0) {
        const char separator = buffer.at(separatorPosition);
        const QByteArray line = buffer.left(separatorPosition);
        int removeLength = separatorPosition + 1;
        if (separator == '\r'
                && removeLength < buffer.size()
                && buffer.at(removeLength) == '\n') {
            ++removeLength;
        }
        buffer.remove(0, removeLength);
        appendOutputLine(commandId, line, standardError);
        separatorPosition = firstRecordSeparator(buffer);
    }

    if (flushRemainder && !buffer.isEmpty()) {
        appendOutputLine(commandId, buffer, standardError);
        buffer.clear();
    }
    if (flushRemainder || buffer.isEmpty()) {
        buffers.remove(commandId);
    }
}

void GitTerminalWidget::appendOutputLine(quint64 commandId,
                                         const QByteArray &line,
                                         bool standardError)
{
    appendLine(QStringLiteral("[#%1] %2")
               .arg(commandId)
               .arg(visibleOutputText(line)),
               standardError ? errorColor() : standardTextColor());
}

void GitTerminalWidget::appendLine(const QString &text,
                                   const QColor &color,
                                   bool bold)
{
    QTextCursor cursor(m_outputEdit->document());
    cursor.movePosition(QTextCursor::End);
    if (!m_outputEdit->document()->isEmpty()) {
        cursor.insertBlock();
    }

    QTextCharFormat format;
    format.setForeground(color);
    format.setFontWeight(bold ? QFont::DemiBold : QFont::Normal);
    cursor.insertText(text, format);
    m_outputEdit->setTextCursor(cursor);
    m_outputEdit->ensureCursorVisible();
}

QColor GitTerminalWidget::commandColor() const
{
    return palette().color(QPalette::Window).lightness() < 128
            ? QColor(QStringLiteral("#4fc1ff"))
            : QColor(QStringLiteral("#005fb8"));
}

QColor GitTerminalWidget::standardTextColor() const
{
    return palette().color(QPalette::Text);
}

QColor GitTerminalWidget::errorColor() const
{
    return palette().color(QPalette::Window).lightness() < 128
            ? QColor(QStringLiteral("#f48771"))
            : QColor(QStringLiteral("#a1260d"));
}

QColor GitTerminalWidget::successColor() const
{
    return palette().color(QPalette::Window).lightness() < 128
            ? QColor(QStringLiteral("#89d185"))
            : QColor(QStringLiteral("#16825d"));
}

QColor GitTerminalWidget::secondaryColor() const
{
    return palette().color(QPalette::Window).lightness() < 128
            ? QColor(QStringLiteral("#b5cea8"))
            : QColor(QStringLiteral("#6a737d"));
}
