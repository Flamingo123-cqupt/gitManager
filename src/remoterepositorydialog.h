#ifndef REMOTEREPOSITORYDIALOG_H
#define REMOTEREPOSITORYDIALOG_H

#include <QDialog>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QRadioButton;

// 统一承载新增远端、选择 Push 目标和选择 Pull 来源三种入口。
// 对话框只负责收集并校验输入，Git 命令仍由 GitRepositoryManager 异步执行。
class RemoteRepositoryDialog : public QDialog
{
    Q_OBJECT

public:
    enum class Mode
    {
        Add,
        Fetch,
        Push,
        Pull
    };

    explicit RemoteRepositoryDialog(Mode mode,
                                    const QString &currentBranch,
                                    QWidget *parent = nullptr);

    QString remoteName() const;
    QString remoteUrl() const;
    QString remoteBranch() const;

private slots:
    void onUrlChanged(const QString &url);
    void onBranchesReady(const QStringList &branches);
    void onFetchBranchesFailed(const QString &errorMessage);

private:
    void chooseBareRepository();
    void updateSourceMode();
    void updateConfirmState();
    void validateAndAccept();
    bool isBareRepository(const QString &path) const;
    void fetchBranches();
    void updateBranchCombo(const QStringList &branches);

    Mode m_mode;
    QLineEdit *m_remoteNameEdit;
    QRadioButton *m_networkRadio;
    QRadioButton *m_localRadio;
    QLineEdit *m_remoteUrlEdit;
    QComboBox *m_branchCombo;
    QLabel *m_fetchingLabel;
    QPushButton *m_browseButton;
    QPushButton *m_confirmButton;
};

#endif // REMOTEREPOSITORYDIALOG_H