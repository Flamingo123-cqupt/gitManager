#include "commitmodel.h"

#include <QSet>

CommitModel::CommitModel(QObject *parent)
    : QAbstractItemModel(parent)
{
}

QModelIndex CommitModel::index(int row,
                               int column,
                               const QModelIndex &parentIndex) const
{
    if (row < 0 || column != 0) {
        return QModelIndex();
    }

    if (!parentIndex.isValid()) {
        if (row >= m_commits.size()) {
            return QModelIndex();
        }
        // internalId=0 表示顶层提交节点。
        return createIndex(row, column, quintptr(0));
    }

    if (!isCommitIndex(parentIndex) || parentIndex.row() >= m_commits.size()
            || row >= m_commits.at(parentIndex.row()).files.size()) {
        return QModelIndex();
    }

    // 子节点用“父提交行号 + 1”作为 internalId。模型分页只在末尾追加，
    // 已有提交行号不会改变，因此不需要保存可能因 QList 扩容而失效的裸指针。
    return createIndex(row, column, quintptr(parentIndex.row() + 1));
}

QModelIndex CommitModel::parent(const QModelIndex &childIndex) const
{
    if (!isFileIndex(childIndex)) {
        return QModelIndex();
    }

    const int commitRow = commitRowForIndex(childIndex);
    if (commitRow < 0 || commitRow >= m_commits.size()) {
        return QModelIndex();
    }
    return createIndex(commitRow, 0, quintptr(0));
}

int CommitModel::rowCount(const QModelIndex &parentIndex) const
{
    if (!parentIndex.isValid()) {
        return m_commits.size();
    }
    if (!isCommitIndex(parentIndex) || parentIndex.row() >= m_commits.size()) {
        return 0;
    }
    return m_commits.at(parentIndex.row()).files.size();
}

int CommitModel::columnCount(const QModelIndex &) const
{
    return 1;
}

QVariant CommitModel::data(const QModelIndex &modelIndex, int role) const
{
    const int commitRow = commitRowForIndex(modelIndex);
    if (commitRow < 0 || commitRow >= m_commits.size()) {
        return QVariant();
    }

    const CommitNodeData &node = m_commits.at(commitRow);
    if (isFileIndex(modelIndex)) {
        if (modelIndex.row() < 0 || modelIndex.row() >= node.files.size()) {
            return QVariant();
        }
        const CommitFileChange &file = node.files.at(modelIndex.row());
        switch (role) {
        case Qt::DisplayRole:
        case PathRole:
            return file.path;
        case NodeTypeRole:
            return FileNode;
        case StatusRole:
            return QString(file.status);
        case OriginalPathRole:
            return file.originalPath;
        case HashRole:
            return node.commit.hash;
        default:
            return QVariant();
        }
    }

    const CommitInfo &commit = node.commit;
    switch (role) {
    case Qt::DisplayRole:
    case SubjectRole:
        return commit.subject;
    case HashRole:
        return commit.hash;
    case ShortHashRole:
        return commit.shortHash();
    case ParentsRole:
        return commit.parents;
    case DecorationsRole:
        return commit.decorations;
    case AuthorRole:
        return commit.author;
    case DateRole:
        return commit.date;
    case NodeTypeRole:
        return CommitNode;
    case FilesLoadedRole:
        return node.filesLoaded;
    case FilesLoadingRole:
        return node.filesLoading;
    default:
        return QVariant();
    }
}

Qt::ItemFlags CommitModel::flags(const QModelIndex &modelIndex) const
{
    if (!modelIndex.isValid()) {
        return Qt::NoItemFlags;
    }
    return Qt::ItemIsEnabled | Qt::ItemIsSelectable;
}

QHash<int, QByteArray> CommitModel::roleNames() const
{
    QHash<int, QByteArray> roles;
    roles.insert(HashRole, "hash");
    roles.insert(ShortHashRole, "shortHash");
    roles.insert(ParentsRole, "parents");
    roles.insert(DecorationsRole, "decorations");
    roles.insert(AuthorRole, "author");
    roles.insert(DateRole, "date");
    roles.insert(SubjectRole, "subject");
    roles.insert(NodeTypeRole, "nodeType");
    roles.insert(StatusRole, "status");
    roles.insert(PathRole, "path");
    roles.insert(OriginalPathRole, "originalPath");
    roles.insert(FilesLoadedRole, "filesLoaded");
    roles.insert(FilesLoadingRole, "filesLoading");
    return roles;
}

void CommitModel::setCommits(const QList<CommitInfo> &commits, bool append)
{
    if (!append) {
        beginResetModel();
        m_commits.clear();
        m_commits.reserve(commits.size());
        for (const CommitInfo &commit : commits) {
            CommitNodeData node;
            node.commit = commit;
            m_commits.append(node);
        }
        endResetModel();
        return;
    }

    QSet<QString> existingHashes;
    for (const CommitNodeData &node : m_commits) {
        existingHashes.insert(node.commit.hash);
    }

    QList<CommitNodeData> newNodes;
    for (const CommitInfo &commit : commits) {
        if (!existingHashes.contains(commit.hash)) {
            existingHashes.insert(commit.hash);
            CommitNodeData node;
            node.commit = commit;
            newNodes.append(node);
        }
    }
    if (newNodes.isEmpty()) {
        return;
    }

    const int first = m_commits.size();
    beginInsertRows(QModelIndex(), first, first + newNodes.size() - 1);
    m_commits.append(newNodes);
    endInsertRows();
}

bool CommitModel::isCommitIndex(const QModelIndex &modelIndex) const
{
    return modelIndex.isValid() && modelIndex.model() == this
            && modelIndex.internalId() == quintptr(0);
}

bool CommitModel::isFileIndex(const QModelIndex &modelIndex) const
{
    return modelIndex.isValid() && modelIndex.model() == this
            && modelIndex.internalId() > quintptr(0);
}

CommitInfo CommitModel::commitAt(const QModelIndex &modelIndex) const
{
    const int row = commitRowForIndex(modelIndex);
    if (row < 0 || row >= m_commits.size()) {
        return CommitInfo();
    }
    return m_commits.at(row).commit;
}

CommitFileChange CommitModel::fileChangeAt(const QModelIndex &modelIndex) const
{
    if (!isFileIndex(modelIndex)) {
        return CommitFileChange();
    }
    const int commitRow = commitRowForIndex(modelIndex);
    if (commitRow < 0 || commitRow >= m_commits.size()
            || modelIndex.row() < 0
            || modelIndex.row() >= m_commits.at(commitRow).files.size()) {
        return CommitFileChange();
    }
    return m_commits.at(commitRow).files.at(modelIndex.row());
}

QModelIndex CommitModel::indexForCommitHash(const QString &hash) const
{
    for (int row = 0; row < m_commits.size(); ++row) {
        if (m_commits.at(row).commit.hash == hash) {
            return createIndex(row, 0, quintptr(0));
        }
    }
    return QModelIndex();
}

void CommitModel::setFilesLoading(const QString &hash, bool loading)
{
    const QModelIndex commitIndex = indexForCommitHash(hash);
    if (!commitIndex.isValid()) {
        return;
    }
    CommitNodeData &node = m_commits[commitIndex.row()];
    if (node.filesLoading == loading) {
        return;
    }
    node.filesLoading = loading;
    emit dataChanged(commitIndex, commitIndex,
                     QVector<int>() << FilesLoadingRole);
}

QModelIndex CommitModel::setCommitFiles(const QString &hash,
                                        const QList<CommitFileChange> &files)
{
    const QModelIndex commitIndex = indexForCommitHash(hash);
    if (!commitIndex.isValid()) {
        return QModelIndex();
    }

    CommitNodeData &node = m_commits[commitIndex.row()];
    if (!node.files.isEmpty()) {
        beginRemoveRows(commitIndex, 0, node.files.size() - 1);
        node.files.clear();
        endRemoveRows();
    }
    if (!files.isEmpty()) {
        beginInsertRows(commitIndex, 0, files.size() - 1);
        node.files = files;
        endInsertRows();
    }
    node.filesLoaded = true;
    node.filesLoading = false;
    emit dataChanged(commitIndex, commitIndex,
                     QVector<int>() << FilesLoadedRole << FilesLoadingRole);
    return commitIndex;
}

int CommitModel::commitRowForIndex(const QModelIndex &modelIndex) const
{
    if (!modelIndex.isValid() || modelIndex.model() != this) {
        return -1;
    }
    if (modelIndex.internalId() == quintptr(0)) {
        return modelIndex.row();
    }
    return int(modelIndex.internalId()) - 1;
}
