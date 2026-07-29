#ifndef SSHENVIRONMENTCHECKER_H
#define SSHENVIRONMENTCHECKER_H

#include <QString>

// SSH 环境检查结果，既保存布尔结论，也保存用于界面提示的实际程序路径。
struct SshEnvironmentInfo
{
    bool clientAvailable = false;
    bool serverExecutableAvailable = false;
    QString clientPath;
    QString serverPath;
    QString summary;
};

// 只读检查本机 SSH 客户端和服务端程序，不负责安装、启动或修改系统服务。
class SshEnvironmentChecker
{
public:
    static SshEnvironmentInfo inspect();
};

#endif // SSHENVIRONMENTCHECKER_H
