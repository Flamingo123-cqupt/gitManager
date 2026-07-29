#ifndef DIFFDIALOG_H
#define DIFFDIALOG_H

#include <QDialog>

class QLineEdit;
class QPlainTextEdit;

// Diff/提交详情查看器。大文本只读显示，truncated 用于提示内容受显示上限保护。
class DiffDialog : public QDialog
{
    Q_OBJECT

public:
    DiffDialog(const QString &title,
               const QString &content,
               bool truncated,
               QWidget *parent = nullptr);

private:
    // 在当前光标之后查找下一处匹配，查找到末尾后从文档开头继续。
    void findNext();

    QLineEdit *m_searchEdit;
    QPlainTextEdit *m_textEdit;
};

#endif // DIFFDIALOG_H
