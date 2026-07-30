#include "mainwindow.h"
#include "thememanager.h"

#include <QApplication>
#include <QCoreApplication>
#include <QIcon>
#include <QImage>
#include <QInputDialog>
#include <QLineEdit>
#include <QMessageBox>
#include <QPainter>
#include <QTextStream>
#include <QTimer>

namespace {

// Git/SSH 会把认证提示作为命令行参数传给 AskPass，并从标准输出读取用户输入。
// 该辅助模式由同一个可执行文件承担，避免额外部署脚本或平台相关程序。
int runGitAskPass(const QStringList &arguments)
{
    QString prompt = arguments.mid(1).join(QLatin1Char(' ')).trimmed();
    if (prompt.isEmpty()) {
        prompt = QStringLiteral("请输入远端仓库的认证信息：");
    }

    QString response;
    const bool isHostConfirmation = prompt.contains(QStringLiteral("yes/no"),
                                                     Qt::CaseInsensitive)
            || prompt.contains(QStringLiteral("continue connecting"),
                               Qt::CaseInsensitive);
    if (isHostConfirmation) {
        const QMessageBox::StandardButton answer = QMessageBox::question(
                    nullptr,
                    QStringLiteral("SSH 主机确认"),
                    QStringLiteral("首次连接该服务器时需要确认主机指纹。\n\n%1")
                        .arg(prompt),
                    QMessageBox::Yes | QMessageBox::No,
                    QMessageBox::No);
        response = answer == QMessageBox::Yes
                ? QStringLiteral("yes")
                : QStringLiteral("no");
    } else {
        // HTTPS 用户名需要明文回显；密码和 SSH 私钥口令统一使用掩码输入。
        const bool isUserNamePrompt = prompt.contains(QStringLiteral("username"),
                                                      Qt::CaseInsensitive)
                || prompt.contains(QStringLiteral("用户名"));
        bool accepted = false;
        response = QInputDialog::getText(
                    nullptr,
                    QStringLiteral("Git 身份验证"),
                    prompt,
                    isUserNamePrompt ? QLineEdit::Normal : QLineEdit::Password,
                    QString(),
                    &accepted);
        if (!accepted) {
            return 1;
        }
    }

    // 认证内容只交给当前 Git/SSH 子进程，不进入应用日志或持久化配置。
    QTextStream output(stdout, QIODevice::WriteOnly);
    output.setCodec("UTF-8");
    output << response << '\n';
    output.flush();
    return output.status() == QTextStream::Ok ? 0 : 1;
}

} // namespace

int main(int argc, char *argv[])
{
    // 先设置高 DPI 属性，再创建 QApplication；Qt 5 会据此选择正确的控件缩放策略。
    QCoreApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QCoreApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);

#ifdef Q_OS_LINUX
    // 自动检测系统输入法框架，Qt 需要 QT_IM_MODULE 来加载对应的
    // platforminputcontext 插件（如 libfcitxplatforminputcontextplugin.so）。
    // 未设置时 QPlainTextEdit/QLineEdit 等控件无法切换到中文输入法。
    if (qEnvironmentVariableIsEmpty("QT_IM_MODULE")) {
        const QString xmodifiers = qEnvironmentVariable("XMODIFIERS");
        const QString gtkIm = qEnvironmentVariable("GTK_IM_MODULE");
        const QString imConfig = qEnvironmentVariable("QT_IM_MODULE_FALLBACK");
        if (xmodifiers.contains(QStringLiteral("fcitx"), Qt::CaseInsensitive)
                || gtkIm.contains(QStringLiteral("fcitx"), Qt::CaseInsensitive)) {
            qputenv("QT_IM_MODULE", "fcitx");
        } else if (xmodifiers.contains(QStringLiteral("ibus"), Qt::CaseInsensitive)
                   || gtkIm.contains(QStringLiteral("ibus"), Qt::CaseInsensitive)) {
            qputenv("QT_IM_MODULE", "ibus");
        } else if (!imConfig.isEmpty()) {
            qputenv("QT_IM_MODULE", imConfig.toLocal8Bit());
        }
        // 如果都检测不到，保持空值；此时依赖系统已全局设置 QT_IM_MODULE。
    }
#endif

    QApplication application(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("LinTools"));
    QCoreApplication::setApplicationName(QStringLiteral("GitManager"));
    QCoreApplication::setApplicationVersion(QStringLiteral("1.0.0"));
    application.setWindowIcon(QIcon(QStringLiteral(":/icons/app.xpm")));

    ThemeManager themeManager(&application);
    // 环境变量用于自动化截图/发布检查，未指定时使用用户在 QSettings 中保存的主题。
    const QString themeOverride = qEnvironmentVariable("GIT_MANAGER_THEME").toLower();
    if (themeOverride == QStringLiteral("light")) {
        themeManager.applyTheme(ThemeManager::Theme::Light);
    } else if (themeOverride == QStringLiteral("dark")) {
        themeManager.applyTheme(ThemeManager::Theme::Dark);
    } else {
        themeManager.applySavedTheme();
    }

    // 被 Git/SSH 作为 AskPass 启动时沿用当前主题，只显示认证对话框，不创建完整主窗口。
    if (qEnvironmentVariable("GIT_MANAGER_ASKPASS_MODE") == QStringLiteral("1")) {
        return runGitAskPass(application.arguments());
    }
    // GitService 通过此属性确认当前程序具备 AskPass 入口，测试程序不会被误当成认证助手。
    application.setProperty("gitManagerAskPassCapable", true);

    MainWindow window(&themeManager);
    window.show();

    QString screenshotPath = qEnvironmentVariable("GIT_MANAGER_SCREENSHOT");
    const QString screenshotPrefix = QStringLiteral("--screenshot=");
    for (const QString &argument : application.arguments()) {
        if (argument.startsWith(screenshotPrefix)) {
            screenshotPath = argument.mid(screenshotPrefix.size());
            break;
        }
    }

    // 截图模式用于自动检查主题布局，不影响正常启动流程；默认模式仍保持常驻事件循环。
    if (!screenshotPath.isEmpty()) {
        QTimer::singleShot(800, &application, [&window, &application, screenshotPath]() {
            QImage image(window.size(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            window.render(&painter);
            painter.end();
            image.save(screenshotPath);
            application.quit();
        });
    } else if (application.arguments().contains(QStringLiteral("--smoke-test"))) {
        // 冒烟测试模式用于验证窗口、资源和对象初始化，随后自动退出。
        QTimer::singleShot(800, &application, &QCoreApplication::quit);
    }

    return application.exec();
}