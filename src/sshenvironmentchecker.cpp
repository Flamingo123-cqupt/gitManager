#include "sshenvironmentchecker.h"

#include "platformutils.h"

SshEnvironmentInfo SshEnvironmentChecker::inspect()
{
    // 这里只做 PATH 查找，不执行 ssh/sshd，避免检查动作产生网络连接或修改系统服务。
    SshEnvironmentInfo info;
    info.clientPath = PlatformUtils::sshExecutable();
    info.serverPath = PlatformUtils::sshServerExecutable();
    info.clientAvailable = !info.clientPath.isEmpty();
    info.serverExecutableAvailable = !info.serverPath.isEmpty();

    if (info.serverExecutableAvailable) {
        info.summary = QStringLiteral("已检测到 SSH 服务端程序：%1").arg(info.serverPath);
    } else if (info.clientAvailable) {
        info.summary = QStringLiteral("已检测到 SSH 客户端，但未检测到 sshd。请由系统管理员安装并启动 SSH Server。");
    } else {
        info.summary = QStringLiteral("未检测到 SSH 环境，请先安装 OpenSSH。");
    }
    return info;
}
