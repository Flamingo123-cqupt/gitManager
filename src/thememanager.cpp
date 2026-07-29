#include "thememanager.h"

#include <QApplication>
#include <QFile>
#include <QSettings>

ThemeManager::ThemeManager(QApplication *application)
    : QObject(application),
      m_application(application),
      m_currentTheme(Theme::Dark)
{
}

ThemeManager::Theme ThemeManager::currentTheme() const
{
    return m_currentTheme;
}

void ThemeManager::applySavedTheme()
{
    // 将设置值收敛到两个合法主题，未知值按深色处理，避免加载不存在的资源路径。
    QSettings settings;
    const QString savedTheme = settings.value(QStringLiteral("ui/theme"),
                                               QStringLiteral("dark")).toString();
    applyTheme(savedTheme == QStringLiteral("light") ? Theme::Light : Theme::Dark);
}

void ThemeManager::applyTheme(Theme theme)
{
    const QString resourcePath = theme == Theme::Dark
            ? QStringLiteral(":/themes/dark.qss")
            : QStringLiteral(":/themes/light.qss");

    QFile styleFile(resourcePath);
    if (!styleFile.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return;
    }

    // QSS 一次性设置到 QApplication，使主窗口、Dock、对话框和新建控件保持统一风格。
    m_application->setStyleSheet(QString::fromUtf8(styleFile.readAll()));
    m_currentTheme = theme;

    QSettings settings;
    settings.setValue(QStringLiteral("ui/theme"),
                      theme == Theme::Dark ? QStringLiteral("dark")
                                           : QStringLiteral("light"));
    emit themeChanged(theme);
}
