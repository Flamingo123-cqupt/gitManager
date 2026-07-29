#ifndef CLONEDIALOG_H
#define CLONEDIALOG_H

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;

// 克隆仓库参数对话框。此类只负责收集 URL、父目录、分支和目录名，实际 clone 由管理器执行。
class CloneDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CloneDialog(QWidget *parent = nullptr);

    QString repositoryUrl() const;
    // 返回用户选择的父目录与仓库名拼成的目标路径。
    QString targetPath() const;
    // 返回用户选择的分支名称，若未选择则返回空字符串。
    QString selectedBranch() const;

public slots:
    // 校验 URL、目录和目标路径后才允许关闭对话框并提交参数。
    void accept() override;

private slots:
    void onUrlChanged(const QString &url);
    void onBranchesReady(const QStringList &branches);
    void onFetchBranchesFailed(const QString &errorMessage);

private:
    void chooseParentDirectory();
    void updateSuggestedName();
    void fetchBranches();
    void updateBranchCombo(const QStringList &branches);

    QLineEdit *m_urlEdit;
    QLineEdit *m_parentEdit;
    QLineEdit *m_nameEdit;
    QComboBox *m_branchCombo;
    QLabel *m_branchLabel;
    QLabel *m_fetchingLabel;
};

#endif // CLONEDIALOG_H
