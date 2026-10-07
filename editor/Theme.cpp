#include "Theme.h"

#include <QApplication>
#include <QCoreApplication>
#include <QColor>
#include <QEvent>
#include <QFile>
#include <QMenu>
#include <QPalette>
#include <QSettings>
#include <QStyleFactory>

namespace ladderapp {

namespace {

const char* kThemeKey = "ui/theme";
Theme g_theme = Theme::Dark;

// 深色调色板（原 main.cpp ApplyDarkTheme；Disabled 组提亮是为 Fusion 灰化
// 禁用图标准备的基准色，见原注释）
QPalette DarkPalette()
{
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(30, 30, 30));
    pal.setColor(QPalette::WindowText, QColor(236, 236, 236));
    pal.setColor(QPalette::Base, QColor(27, 27, 27));
    pal.setColor(QPalette::AlternateBase, QColor(36, 36, 36));
    pal.setColor(QPalette::Text, QColor(236, 236, 236));
    pal.setColor(QPalette::Button, QColor(45, 45, 45));
    pal.setColor(QPalette::ButtonText, QColor(236, 236, 236));
    pal.setColor(QPalette::Highlight, QColor(9, 71, 113));
    pal.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    pal.setColor(QPalette::ToolTipBase, QColor(43, 43, 43));
    pal.setColor(QPalette::ToolTipText, QColor(236, 236, 236));
    pal.setColor(QPalette::PlaceholderText, QColor(120, 120, 120));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor(154, 154, 154));
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(154, 154, 154));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(154, 154, 154));
    pal.setColor(QPalette::Disabled, QPalette::Base, QColor(36, 36, 36));
    return pal;
}

// 浅色调色板（VS Code Light+ 风格：白底面板 + #f3f3f3 窗口 + 蓝色高亮）
QPalette LightPalette()
{
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(243, 243, 243));
    pal.setColor(QPalette::WindowText, QColor(31, 31, 31));
    pal.setColor(QPalette::Base, QColor(255, 255, 255));
    pal.setColor(QPalette::AlternateBase, QColor(248, 248, 248));
    pal.setColor(QPalette::Text, QColor(31, 31, 31));
    pal.setColor(QPalette::Button, QColor(233, 233, 233));
    pal.setColor(QPalette::ButtonText, QColor(31, 31, 31));
    pal.setColor(QPalette::Highlight, QColor(0, 102, 191));
    pal.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    pal.setColor(QPalette::ToolTipBase, QColor(250, 250, 250));
    pal.setColor(QPalette::ToolTipText, QColor(31, 31, 31));
    pal.setColor(QPalette::PlaceholderText, QColor(150, 150, 150));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor(155, 155, 155));
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(155, 155, 155));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(155, 155, 155));
    pal.setColor(QPalette::Disabled, QPalette::Base, QColor(245, 245, 245));
    return pal;
}

void ApplyQss(QApplication& app, Theme t)
{
    QFile f(t == Theme::Dark ? QStringLiteral(":/dark.qss")
                             : QStringLiteral(":/light.qss"));
    if (f.open(QIODevice::ReadOnly | QIODevice::Text))
        app.setStyleSheet(QString::fromUtf8(f.readAll()));
}

// 圆角菜单黑角修复：见 Theme.h 说明。全局过滤器兜住所有 QMenu —— 菜单栏
// 下拉、子菜单、各处右键菜单都是独立创建的弹窗，逐点设置容易漏。
//
// 只设 WA_TranslucentBackground 不够：Qt 6 的 Windows 平台插件仅在
// “有 alpha 缓冲 + 无原生边框”时才把窗口建成 WS_EX_LAYERED 分层窗口，
// 纯 Qt::Popup 不满足后半条，QSS 圆角外依旧是没有像素填充的黑底。补一个
// FramelessWindowHint（弹窗本就没有边框，纯开关，无副作用）才真逐像素透明。
//
// 还需关掉系统弹窗阴影（NoDropShadowWindowHint）：Qt 默认给弹窗挂的
// CS_DROPSHADOW 是沿窗口矩形描出来的直角 L 形影，不跟 QSS 的 8px 圆角走，
// 圆角外侧的透明区会被这块深影衬出一角“白边”。关掉后只剩设计的 1px 描边。
class MenuCornerFilter : public QObject
{
public:
    using QObject::QObject;
    bool eventFilter(QObject* obj, QEvent* ev) override
    {
        if (ev->type() != QEvent::Polish)
            return false;
        auto* m = qobject_cast<QMenu*>(obj);
        if (m == nullptr || !m->isWindow())
            return false;
        m->setAttribute(Qt::WA_TranslucentBackground);
        Qt::WindowFlags f = m->windowFlags();
        if (!f.testFlag(Qt::FramelessWindowHint))
            f |= Qt::FramelessWindowHint;
        f |= Qt::NoDropShadowWindowHint;
        m->setWindowFlags(f);
        return false;
    }
};

} // namespace

Theme CurrentTheme() { return g_theme; }

void ApplySavedTheme(QApplication& app)
{
    app.setStyle(QStyleFactory::create("Fusion"));
    // 过滤器走 new + 以 app 为父：**只有一条销毁路径**（app 析构时连子对象一起删）。
    // 对比 MDialog::InstallAutoChrome 曾经踩的坑：那边是函数内 static 对象挂到 qApp
    // 名下，于是 qApp 删一次、atexit 静态析构又删一次 —— 双重释放，进程干完活才以
    // 0xC0000374 退出。装全局事件过滤器时，"谁负责删"必须只有一处。
    app.installEventFilter(new MenuCornerFilter(&app));  // app 生命周期，无需释放
    const QSettings s;
    g_theme = s.value(kThemeKey, QStringLiteral("dark")).toString() ==
                      QStringLiteral("light")
                  ? Theme::Light
                  : Theme::Dark;
    app.setPalette(g_theme == Theme::Dark ? DarkPalette() : LightPalette());
    ApplyQss(app, g_theme);
}

void SwitchTheme(Theme t)
{
    if (t == g_theme)
        return;
    g_theme = t;
    {
        QSettings s;
        s.setValue(kThemeKey, t == Theme::Dark ? QStringLiteral("dark")
                                               : QStringLiteral("light"));
    }
    auto* app = qobject_cast<QApplication*>(QCoreApplication::instance());
    if (app == nullptr)
        return;
    app->setPalette(t == Theme::Dark ? DarkPalette() : LightPalette());
    ApplyQss(*app, t);
}

} // namespace ladderapp
