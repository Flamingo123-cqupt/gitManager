#ifndef GITTERMINALWIDGET_H
#define GITTERMINALWIDGET_H

#include <QByteArray>
#include <QHash>
#include <QStringList>
#include <QWidget>
#include <QtGlobal>

class QColor;
class QEvent;
class QLineEdit;
class QPlainTextEdit;

// GitTerminalWidget 只负责终端的显示和输入交互。
// Git 命令的校验、工作目录选择和异步执行由 GitRepositoryManager/GitService 完成，
// 从而避免把业务逻辑或耗时操作放进界面类。
class GitTerminalWidget : public QWidget
{
    Q_OBJECT

public:
    explicit GitTerminalWidget(QWidget *parent = nullptr);

    // 以下三个函数对应一条命令的开始、流式输出和结束事件。
    void appendCommand(quint64 commandId,
                       const QString &workingDirectory,
                       const QString &commandLine,
                       const QString &purpose);
    void appendOutput(quint64 commandId,
                      const QByteArray &data,
                      bool standardError);
    void finishCommand(quint64 commandId, int exitCode, bool truncated);

    void appendSystemMessage(const QString &message, bool error = false);
    void clearTerminal();
    void focusCommandInput();
    void refreshThemeColors();

signals:
    void commandSubmitted(const QString &commandLine);

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void submitCurrentCommand();
    void drainOutputBuffer(quint64 commandId, bool standardError, bool flushRemainder);
    void appendOutputLine(quint64 commandId,
                          const QByteArray &line,
                          bool standardError);
    void appendLine(const QString &text, const QColor &color, bool bold = false);
    QColor commandColor() const;
    QColor standardTextColor() const;
    QColor errorColor() const;
    QColor successColor() const;
    QColor secondaryColor() const;

    QPlainTextEdit *m_outputEdit;
    QLineEdit *m_inputEdit;
    QStringList m_history;
    int m_historyIndex;

    // 标准输出和标准错误分开缓存，直到读到换行符或命令结束。
    // 这样 QByteArray 即使刚好在 UTF-8 多字节字符中间分段，也不会显示乱码。
    QHash<quint64, QByteArray> m_standardOutputBuffers;
    QHash<quint64, QByteArray> m_standardErrorBuffers;
    QHash<quint64, QString> m_commandPurposes;
};

#endif // GITTERMINALWIDGET_H
