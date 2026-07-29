#include "platformutils.h"

#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QUrl>

QString PlatformUtils::platformName()
{
#if defined(Q_OS_WIN)
    return QStringLiteral("Windows");
#elif defined(Q_OS_LINUX)
    return QStringLiteral("Linux/麒麟");
#else
    return QStringLiteral("Unknown");
#endif
}

QString PlatformUtils::normalizedPath(const QString &path)
{
    // 先转绝对路径和统一分隔符，再 cleanPath，保证跨平台路径比较使用同一表示。
    const QString absolutePath = QFileInfo(path).absoluteFilePath();
    return QDir::cleanPath(QDir::fromNativeSeparators(absolutePath));
}

bool PlatformUtils::isSameOrSubPath(const QString &candidate, const QString &parentPath)
{
    QString child = normalizedPath(candidate);
    QString parent = normalizedPath(parentPath);

#if defined(Q_OS_WIN)
    // Windows 默认大小写不敏感，Linux 则保留大小写语义。
    child = child.toLower();
    parent = parent.toLower();
#endif

    if (child == parent) {
        return true;
    }
    if (!parent.endsWith(QLatin1Char('/'))) {
        parent.append(QLatin1Char('/'));
    }
    // 补路径分隔符可避免 /repo2 被误判为 /repo 的子目录。
    return child.startsWith(parent);
}

QString PlatformUtils::defaultBareRoot(const QString &sourceRepository)
{
    const QFileInfo sourceInfo(normalizedPath(sourceRepository));
    return QDir(sourceInfo.absolutePath()).filePath(QStringLiteral("GitServerRepositories"));
}

QString PlatformUtils::repositoryName(const QString &sourceRepository)
{
    QString name = QFileInfo(normalizedPath(sourceRepository)).fileName();
    if (name.isEmpty()) {
        name = QStringLiteral("repository");
    }
    return name;
}

QString PlatformUtils::sshPath(const QString &path)
{
    // SSH URL 使用正斜杠；Windows 盘符需要额外加根路径斜杠。
    QString result = QDir::fromNativeSeparators(normalizedPath(path));
#if defined(Q_OS_WIN)
    if (result.size() > 2 && result.at(1) == QLatin1Char(':')) {
        result.prepend(QLatin1Char('/'));
    }
#endif
    return result;
}

QString PlatformUtils::gitExecutable()
{
    return QStandardPaths::findExecutable(QStringLiteral("git"));
}

QString PlatformUtils::sshExecutable()
{
    return QStandardPaths::findExecutable(QStringLiteral("ssh"));
}

QString PlatformUtils::sshServerExecutable()
{
    return QStandardPaths::findExecutable(QStringLiteral("sshd"));
}

bool PlatformUtils::openInFileManager(const QString &path)
{
    // 文件传给系统文件管理器时使用 QUrl::fromLocalFile，避免手工拼接 file:// URL。
    const QFileInfo info(path);
    const QString target = info.isDir() ? info.absoluteFilePath() : info.absolutePath();
    return QDesktopServices::openUrl(QUrl::fromLocalFile(target));
}
