#ifndef THEMEMANAGER_H
#define THEMEMANAGER_H

#include <QObject>

class QApplication;

// 应用级主题管理器。主题由资源中的 QSS 提供，QSettings 只保存用户选择。
class ThemeManager : public QObject
{
    Q_OBJECT

public:
    enum class Theme
    {
        Dark,
        Light
    };

    explicit ThemeManager(QApplication *application);

    Theme currentTheme() const;
    // 启动时读取 ui/theme，未保存时默认使用深色主题。
    void applySavedTheme();
    // 加载对应 QSS、更新设置并发出 themeChanged。
    void applyTheme(Theme theme);

signals:
    void themeChanged(ThemeManager::Theme theme);

private:
    QApplication *m_application;
    Theme m_currentTheme;
};

#endif // THEMEMANAGER_H
