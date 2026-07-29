#ifndef CREATEREPOSITORYDIALOG_H
#define CREATEREPOSITORYDIALOG_H

#include <QDialog>

class QCheckBox;
class QLineEdit;

// 新建仓库参数对话框。目标是用户选择的工程根目录本身，.git 不会放进二级目录。
class CreateRepositoryDialog : public QDialog
{
    Q_OBJECT

public:
    explicit CreateRepositoryDialog(QWidget *parent = nullptr);

    QString targetPath() const;
    QString initialBranch() const;
    bool createReadme() const;

public slots:
    // 检查目录存在、目录名有效以及目标目录尚未包含 .git。
    void accept() override;

private:
    void chooseRepositoryDirectory();
    void updateRepositoryName();

    QLineEdit *m_directoryEdit;
    QLineEdit *m_nameEdit;
    QLineEdit *m_branchEdit;
    QCheckBox *m_readmeCheck;
};

#endif // CREATEREPOSITORYDIALOG_H
