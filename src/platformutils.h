#ifndef PLATFORMUTILS_H
#define PLATFORMUTILS_H

#include <QString>

// 跨平台路径、可执行文件查找和文件管理器启动工具。
// 业务层通过这里屏蔽 Windows/Linux 的分隔符和程序名差异。
class PlatformUtils
{
public:
    static QString platformName();
    static QString normalizedPath(const QString &path);
    // 判断 candidate 是否等于 parentPath 或位于其子目录，比较前会统一路径格式。
    static bool isSameOrSubPath(const QString &candidate, const QString &parentPath);
    static QString defaultBareRoot(const QString &sourceRepository);
    static QString repositoryName(const QString &sourceRepository);
    static QString sshPath(const QString &path);
    static QString gitExecutable();
    static QString sshExecutable();
    static QString sshServerExecutable();
    static bool openInFileManager(const QString &path);
};

#endif // PLATFORMUTILS_H
