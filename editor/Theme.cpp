#include "Theme.h"

#include <QApplication>
#include <QComboBox>
#include <QCoreApplication>
#include <QColor>
#include <QEvent>
#include <QFile>
#include <QMenu>
#include <QPalette>
#include <QSettings>
#include <QStyleFactory>
#include <QStyledItemDelegate>
#include <QWidget>

namespace ladderapp {

namespace {

const char* kThemeKey = "ui/theme";
Theme g_theme = Theme::Dark;

// 现代深色调色板（精致碳板岩层级 + 工业蓝强调；Disabled 组提亮兼容 Fusion 禁用图标）
QPalette DarkPalette()
{
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0x18, 0x1A, 0x1F));
    pal.setColor(QPalette::WindowText, QColor(0xE6, 0xED, 0xF3));
    pal.setColor(QPalette::Base, QColor(0x1E, 0x21, 0x27));
    pal.setColor(QPalette::AlternateBase, QColor(0x23, 0x27, 0x2F));
    pal.setColor(QPalette::Text, QColor(0xE6, 0xED, 0xF3));
    pal.setColor(QPalette::Button, QColor(0x27, 0x2C, 0x35));
    pal.setColor(QPalette::ButtonText, QColor(0xE6, 0xED, 0xF3));
    pal.setColor(QPalette::Highlight, QColor(0x25, 0x63, 0xEB));
    pal.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    pal.setColor(QPalette::ToolTipBase, QColor(0x25, 0x29, 0x32));
    pal.setColor(QPalette::ToolTipText, QColor(0xE6, 0xED, 0xF3));
    pal.setColor(QPalette::PlaceholderText, QColor(0x7D, 0x85, 0x90));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x8B, 0x94, 0x9E));
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(0x8B, 0x94, 0x9E));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x8B, 0x94, 0x9E));
    pal.setColor(QPalette::Disabled, QPalette::Base, QColor(0x22, 0x26, 0x2E));
    return pal;
}

// 现代浅色调色板（清爽微冷灰壳层 + 纯白工作区 + 鲜明工业蓝强调）
QPalette LightPalette()
{
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0xF3, 0xF5, 0xF8));
    pal.setColor(QPalette::WindowText, QColor(0x1F, 0x23, 0x28));
    pal.setColor(QPalette::Base, QColor(0xFF, 0xFF, 0xFF));
    pal.setColor(QPalette::AlternateBase, QColor(0xF6, 0xF8, 0xFA));
    pal.setColor(QPalette::Text, QColor(0x1F, 0x23, 0x28));
    pal.setColor(QPalette::Button, QColor(0xEA, 0xEE, 0xF2));
    pal.setColor(QPalette::ButtonText, QColor(0x1F, 0x23, 0x28));
    pal.setColor(QPalette::Highlight, QColor(0x09, 0x69, 0xDA));
    pal.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    pal.setColor(QPalette::ToolTipBase, QColor(0xFF, 0xFF, 0xFF));
    pal.setColor(QPalette::ToolTipText, QColor(0x1F, 0x23, 0x28));
    pal.setColor(QPalette::PlaceholderText, QColor(0x8C, 0x95, 0x9F));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x8C, 0x95, 0x9F));
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(0x8C, 0x95, 0x9F));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x8C, 0x95, 0x9F));
    pal.setColor(QPalette::Disabled, QPalette::Base, QColor(0xF3, 0xF5, 0xF8));
    return pal;
}

void ApplyQss(QApplication& app, Theme t)
{
    QFile f(t == Theme::Dark ? QStringLiteral(":/dark.qss")
                             : QStringLiteral(":/light.qss"));
    if (f.open(QIODevice::ReadOnly | QIODevice::Text))
        app.setStyleSheet(QString::fromUtf8(f.readAll()));
}

// 圆角弹窗黑角修复：见 Theme.h 说明。全局过滤器兜住所有 QMenu 和 QComboBox
// 下拉 —— 菜单栏下拉、子菜单、各处右键菜单都是独立创建的弹窗，逐点设置容易漏；
// QComboBox 的下拉更是 Qt 在 showPopup() 里按需创建的内部窗口
// （QComboBoxPrivateContainer，QFrame 子类 + Qt::Popup），只能在 Polish 时兜。
//
// 只设 WA_TranslucentBackground 不够：Qt 6 的 Windows 平台插件仅在
// “有 alpha 缓冲 + 无原生边框”时才把窗口建成 WS_EX_LAYERED 分层窗口，
// 纯 Qt::Popup 不满足后半条，QSS 圆角外依旧是没有像素填充的黑底。补一个
// FramelessWindowHint（弹窗本就没有边框，纯开关，无副作用）才真逐像素透明。
//
// 还需关掉系统弹窗阴影（NoDropShadowWindowHint）：Qt 默认给弹窗挂的
// CS_DROPSHADOW 是沿窗口矩形描出来的直角 L 形影，不跟 QSS 的圆角走，
// 圆角外侧的透明区会被这块深影衬出一角“白边”。关掉后只剩设计的 1px 描边。
// QComboBox 下拉的底板：QComboBoxPrivateContainer::paintEvent 会用 Fusion 的
// PE_PanelMenu 特判（widget->inherits("QComboBoxPrivateContainer") 时
// qDrawPlainRect）画一层直角底板 —— 浅色下是 1px 深灰描边 + 平色填充，
// 内层列表的 6px 圆角就露在这层方底里。这条 QSS 的类型选择器命中不到这个
// Qt 私有类（实测规则不生效；widget 级 setStyleSheet 虽生效但会连子控件一起
// 污染），所以直接拦掉容器自己的 Paint：底板不画，列表 view 及其子控件照常
// 各画各的，弹窗轮廓就只剩列表自己的 1px 描边 + border-radius。
class ComboPopupPaintFilter : public QObject
{
public:
    using QObject::QObject;
    bool eventFilter(QObject*, QEvent* ev) override
    {
        return ev->type() == QEvent::Paint;
    }
};

// QComboBox 下拉的行默认由 QComboMenuDelegate 按“菜单项”画（Fusion 的
// CE_MenuItem）：高亮只是一圈 1px 直角描边，QSS 的 ::item 圆角/选中色都不生效。
// 换成普通 QStyledItemDelegate 后行走 item view 绘制，QSS 里
// QComboBox QAbstractItemView::item 的圆角与选中色才和 QMenu::item:selected 一致。
//
// 另外要吃掉 State_HasFocus：下拉弹出时 view 会拿到键盘焦点，item view 的绘制
// 会在选中行里再画一层“焦点指示”——Qt 6 里它不是一圈虚线，而是一块带渐变的
// 浅色小方块（落在蓝底上就是用户看到的那个“方形小框”）。菜单项不画这层，
// 所以这里同样去掉，只留 ::item 的圆角底色。
class ComboItemDelegate : public QStyledItemDelegate
{
public:
    using QStyledItemDelegate::QStyledItemDelegate;
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override
    {
        QStyledItemDelegate::initStyleOption(option, index);
        option->state &= ~QStyle::State_HasFocus;
    }
};

class MenuCornerFilter : public QObject
{
public:
    using QObject::QObject;
    bool eventFilter(QObject* obj, QEvent* ev) override
    {
        if (ev->type() != QEvent::Polish)
            return false;

        // combo 自身：只换非可编辑的默认菜单式委托（可编辑的是 QComboBoxListView
        // 走 lineEdit 的编辑逻辑，弹窗不吃焦点，保持原样）。
        if (auto* cb = qobject_cast<QComboBox*>(obj)) {
            if (!cb->isEditable() && !qobject_cast<QStyledItemDelegate*>(cb->itemDelegate()))
                cb->setItemDelegate(new ComboItemDelegate(cb));
            return false;
        }

        auto* w = qobject_cast<QWidget*>(obj);
        if (w == nullptr || !w->isWindow())
            return false;
        const bool isMenu = qobject_cast<QMenu*>(w) != nullptr;
        const bool isComboPopup = w->inherits("QComboBoxPrivateContainer");
        if (!isMenu && !isComboPopup)
            return false;
        w->setAttribute(Qt::WA_TranslucentBackground);
        Qt::WindowFlags f = w->windowFlags();
        if (!f.testFlag(Qt::FramelessWindowHint))
            f |= Qt::FramelessWindowHint;
        f |= Qt::NoDropShadowWindowHint;
        w->setWindowFlags(f);
        if (isComboPopup)
            w->installEventFilter(new ComboPopupPaintFilter(w));
        return false;
    }
};

} // namespace

Theme CurrentTheme() { return g_theme; }

void SetCurrentTheme(Theme t) { g_theme = t; }

void ApplyThemeToWidget(QWidget* root, Theme t)
{
    g_theme = t;
    if (root == nullptr) return;
    root->setStyle(QStyleFactory::create("Fusion"));
    root->setPalette(t == Theme::Dark ? DarkPalette() : LightPalette());
    QFile f(t == Theme::Dark ? QStringLiteral(":/dark.qss")
                             : QStringLiteral(":/light.qss"));
    if (f.open(QIODevice::ReadOnly | QIODevice::Text))
        root->setStyleSheet(QString::fromUtf8(f.readAll()));
}

QColor SemanticColor(SemanticRole role)
{
    const bool dark = (g_theme == Theme::Dark);
    switch (role) {
    case SemanticRole::Success:
        return dark ? QColor(0x4A, 0xDE, 0x80) : QColor(0x16, 0x80, 0x3C);
    case SemanticRole::Warning:
        return dark ? QColor(0xFB, 0xBF, 0x24) : QColor(0xB4, 0x53, 0x09);
    case SemanticRole::Error:
        return dark ? QColor(0xFB, 0x71, 0x85) : QColor(0xC8, 0x1E, 0x1E);
    case SemanticRole::Muted:
        return dark ? QColor(0x8B, 0x94, 0x9E) : QColor(0x57, 0x60, 0x6A);
    case SemanticRole::Info:
        return dark ? QColor(0x60, 0xA5, 0xFA) : QColor(0x09, 0x69, 0xDA);
    case SemanticRole::SearchHitBg:
        return dark ? QColor(0x5C, 0x4B, 0x14) : QColor(0xFE, 0xF0, 0x8A);
    case SemanticRole::ErrorRowBg:
        return dark ? QColor(0x4C, 0x1D, 0x24) : QColor(0xFF, 0xE4, 0xE6);
    }
    return dark ? QColor(0xE6, 0xED, 0xF3) : QColor(0x1F, 0x23, 0x28);
}

QString SemanticHex(SemanticRole role)
{
    return SemanticColor(role).name();
}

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
