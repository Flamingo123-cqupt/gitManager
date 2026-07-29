#include "gitcommandlogger.h"

namespace {

QString quoteForDisplay(const QString &argument)
{
    if (argument.isEmpty()) {
        return QStringLiteral("\"\"");
    }

    bool requiresQuotes = false;
    for (const QChar character : argument) {
        if (character.isSpace() || character == QLatin1Char('"')) {
            requiresQuotes = true;
            break;
        }
    }
    if (!requiresQuotes) {
        return argument;
    }

    // 这里的转义只服务于日志可读性；命令执行时不会重新解析该字符串。
    QString escaped = argument;
    escaped.replace(QStringLiteral("\""), QStringLiteral("\\\""));
    return QStringLiteral("\"%1\"").arg(escaped);
}

} // namespace

GitCommandLogger::GitCommandLogger(QObject *parent)
    : QObject(parent),
      m_nextCommandId(1)
{
}

GitCommandLogger *GitCommandLogger::instance()
{
    // C++11 保证函数内静态对象只初始化一次。本项目所有 GitService 都运行在
    // Qt 主线程，因此编号分配和信号发布不需要额外加锁。
    static GitCommandLogger logger;
    return &logger;
}

quint64 GitCommandLogger::beginCommand(const QString &workingDirectory,
                                       const QString &commandLine,
                                       const QString &purpose)
{
    const quint64 commandId = m_nextCommandId++;
    emit commandStarted(commandId, workingDirectory, commandLine, purpose);
    return commandId;
}

void GitCommandLogger::publishOutput(quint64 commandId,
                                     const QByteArray &data,
                                     bool standardError)
{
    if (!data.isEmpty()) {
        emit commandOutput(commandId, data, standardError);
    }
}

void GitCommandLogger::finishCommand(quint64 commandId,
                                     int exitCode,
                                     bool truncated)
{
    emit commandFinished(commandId, exitCode, truncated);
}

QString GitCommandLogger::formatCommandLine(const QString &program,
                                            const QStringList &arguments)
{
    QStringList parts;
    parts.reserve(arguments.size() + 1);
    parts.append(quoteForDisplay(program));
    for (const QString &argument : arguments) {
        parts.append(quoteForDisplay(argument));
    }
    return parts.join(QLatin1Char(' '));
}
