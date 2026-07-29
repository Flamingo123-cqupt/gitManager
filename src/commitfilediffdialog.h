#ifndef COMMITFILEDIFFDIALOG_H
#define COMMITFILEDIFFDIALOG_H

#include <QDialog>

class QPlainTextEdit;

// 单个提交文件的左右对比窗口。输入仍是 Git unified diff，窗口只负责把
// 删除行和新增行对齐显示，不修改仓库、索引或工作区。
class CommitFileDiffDialog : public QDialog
{
    Q_OBJECT

public:
    CommitFileDiffDialog(const QString &title,
                         const QString &oldLabel,
                         const QString &newLabel,
                         const QString &content,
                         bool truncated,
                         QWidget *parent = nullptr);

private:
    QPlainTextEdit *m_oldTextEdit;
    QPlainTextEdit *m_newTextEdit;
};

#endif // COMMITFILEDIFFDIALOG_H
