#ifndef COMMITMODEL_H
#define COMMITMODEL_H

#include "gittypes.h"

#include <QAbstractItemModel>

// 提交历史的两层树模型：顶层是提交，子层是该提交包含的文件变更。
// append=true 时只追加分页结果，append=false 时替换整个历史。
class CommitModel : public QAbstractItemModel
{
    Q_OBJECT

public:
    // 自定义角色供 CommitGraphDelegate 和其他视图读取结构化提交字段。
    enum Role
    {
        HashRole = Qt::UserRole + 1,
        ShortHashRole,
        ParentsRole,
        DecorationsRole,
        AuthorRole,
        DateRole,
        SubjectRole,
        NodeTypeRole,
        StatusRole,
        PathRole,
        OriginalPathRole,
        FilesLoadedRole,
        FilesLoadingRole
    };

    enum NodeType
    {
        CommitNode,
        FileNode
    };

    explicit CommitModel(QObject *parent = nullptr);

    QModelIndex index(int row,
                      int column,
                      const QModelIndex &parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex &index) const override;
    int rowCount(const QModelIndex &parent = QModelIndex()) const override;
    int columnCount(const QModelIndex &parent = QModelIndex()) const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex &index) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setCommits(const QList<CommitInfo> &commits, bool append);
    bool isCommitIndex(const QModelIndex &index) const;
    bool isFileIndex(const QModelIndex &index) const;
    // 文件索引返回所属提交，越界索引返回空 CommitInfo。
    CommitInfo commitAt(const QModelIndex &index) const;
    CommitFileChange fileChangeAt(const QModelIndex &index) const;
    QModelIndex indexForCommitHash(const QString &hash) const;
    void setFilesLoading(const QString &hash, bool loading);
    QModelIndex setCommitFiles(const QString &hash,
                               const QList<CommitFileChange> &files);

private:
    struct CommitNodeData
    {
        CommitInfo commit;
        QList<CommitFileChange> files;
        bool filesLoaded = false;
        bool filesLoading = false;
    };

    int commitRowForIndex(const QModelIndex &index) const;

    QList<CommitNodeData> m_commits;
};

#endif // COMMITMODEL_H
