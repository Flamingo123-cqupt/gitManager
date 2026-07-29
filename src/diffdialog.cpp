#include "diffdialog.h"

#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextDocument>
#include <QVBoxLayout>

DiffDialog::DiffDialog(const QString &title,
                       const QString &content,
                       bool truncated,
                       QWidget *parent)
    : QDialog(parent),
      m_searchEdit(new QLineEdit(this)),
      m_textEdit(new QPlainTextEdit(this))
{
    // 文本使用只读编辑器承载，便于大段 Diff 的滚动、选择和查找；截断提示只影响显示。
    setWindowTitle(title);
    resize(1000, 720);

    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    QHBoxLayout *searchLayout = new QHBoxLayout;
    m_searchEdit->setPlaceholderText(QStringLiteral("在差异中查找"));
    QPushButton *findButton = new QPushButton(QStringLiteral("查找下一个"), this);
    searchLayout->addWidget(m_searchEdit, 1);
    searchLayout->addWidget(findButton);
    mainLayout->addLayout(searchLayout);

    if (truncated) {
        QLabel *warning = new QLabel(
                    QStringLiteral("内容过大，当前仅显示前 8 MB。原始文件和 Git 数据未被修改。"),
                    this);
        warning->setObjectName(QStringLiteral("warningLabel"));
        mainLayout->addWidget(warning);
    }

    m_textEdit->setReadOnly(true);
    m_textEdit->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_textEdit->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    m_textEdit->setPlainText(content.isEmpty()
                             ? QStringLiteral("没有可显示的差异。")
                             : content);
    mainLayout->addWidget(m_textEdit, 1);

    connect(findButton, &QPushButton::clicked, this, &DiffDialog::findNext);
    connect(m_searchEdit, &QLineEdit::returnPressed, this, &DiffDialog::findNext);
}

void DiffDialog::findNext()
{
    // QTextDocument::find 会从当前光标继续查找；到达末尾后回到文档开头形成循环搜索。
    const QString text = m_searchEdit->text();
    if (text.isEmpty()) {
        return;
    }
    if (!m_textEdit->find(text)) {
        QTextCursor cursor = m_textEdit->textCursor();
        cursor.movePosition(QTextCursor::Start);
        m_textEdit->setTextCursor(cursor);
        m_textEdit->find(text);
    }
}
