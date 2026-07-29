#ifndef GITTYPES_H
#define GITTYPES_H

#include <QDateTime>
#include <QList>
#include <QMetaType>
#include <QString>
#include <QStringList>

// 文件在 Git 工作区中的展示分组。一个文件可能同时存在索引状态和工作区状态，
// 这里的分类用于界面分组，不替代 Git 原始的 XY 状态码。
enum class FileCategory
{
    Staged,
    Unstaged,
    Untracked,
    Conflict
};

struct GitFileStatus
{
    // path 是相对仓库根目录的路径，originalPath 用于重命名/复制时保存旧路径。
    QString path;
    QString originalPath;
    // indexStatus 和 workTreeStatus 对应 git status --porcelain(v1) 的 X/Y 状态。
    QChar indexStatus = QLatin1Char('.');
    QChar workTreeStatus = QLatin1Char('.');
    FileCategory category = FileCategory::Unstaged;
};

struct CommitInfo
{
    // 提交图绘制和详情请求都使用完整哈希；短哈希只用于界面显示。
    QString hash;
    QStringList parents;
    QString decorations;
    QString author;
    QString date;
    QString subject;

    QString shortHash() const
    {
        return hash.left(8);
    }
};

// 某次提交中的单个文件变更。status 使用 Git name-status 的首字母，
// 例如 A=新增、M=修改、D=删除、R=重命名、C=复制。
struct CommitFileChange
{
    QChar status;
    QString path;
    // 重命名或复制时保存提交前的路径，普通变更保持为空。
    QString originalPath;
};

struct DeploymentRecord
{
    // 部署记录由 QSettings 持久化，id 用于删除单条配置。
    QString id;
    QString name;
    QString sourcePath;
    QString barePath;
    QString mode;
    QString host;
    quint16 port = 0;
    QString cloneUrl;
    QDateTime deployedAt;
};

Q_DECLARE_METATYPE(GitFileStatus)
Q_DECLARE_METATYPE(QList<GitFileStatus>)
Q_DECLARE_METATYPE(CommitInfo)
Q_DECLARE_METATYPE(QList<CommitInfo>)
Q_DECLARE_METATYPE(CommitFileChange)
Q_DECLARE_METATYPE(QList<CommitFileChange>)
Q_DECLARE_METATYPE(DeploymentRecord)

#endif // GITTYPES_H
