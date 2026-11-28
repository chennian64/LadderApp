#include "FramelessShell.h"

#include <QApplication>
#include <QDialog>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QMainWindow>
#include <QMenuBar>
#include <QPushButton>

#include "Theme.h"

#include <QWKWidgets/widgetwindowagent.h>

namespace {

// 标题栏窗口按钮通用外观（40x28，圆角悬停；关闭按钮悬停红色）
void StyleWindowButton(QPushButton* btn)
{
    btn->setFixedSize(40, 28);
    btn->setFocusPolicy(Qt::NoFocus);
    btn->setCursor(Qt::ArrowCursor);
}

} // namespace

//-----------------------------------------------------------------------------
// FramelessTitleBar
//-----------------------------------------------------------------------------
FramelessTitleBar::FramelessTitleBar(QWidget* window, bool windowButtons)
    : QWidget(window), m_win(window)
{
    setObjectName(QStringLiteral("framelessTitleBar"));
    setFixedHeight(32);

    m_iconBtn = new QPushButton(this);
    m_iconBtn->setObjectName(QStringLiteral("titleIcon"));
    m_iconBtn->setFixedSize(32, 28);
    m_iconBtn->setFocusPolicy(Qt::NoFocus);
    m_iconBtn->setFlat(true);
    m_iconBtn->setIconSize(QSize(18, 18));
    connect(m_iconBtn, &QPushButton::clicked, this, &FramelessTitleBar::iconClicked);

    m_title = new QLabel(this);
    m_title->setObjectName(QStringLiteral("titleText"));

    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(4, 2, 0, 2);
    lay->setSpacing(0);
    lay->addWidget(m_iconBtn);

    if (windowButtons) {
        m_minBtn = new QPushButton(this);
        m_minBtn->setObjectName(QStringLiteral("titleMin"));
        StyleWindowButton(m_minBtn);

        m_maxBtn = new QPushButton(this);
        m_maxBtn->setObjectName(QStringLiteral("titleMax"));
        m_maxBtn->setCheckable(true);
        StyleWindowButton(m_maxBtn);

        m_minBtn->setToolTip(tr("最小化"));
        m_maxBtn->setToolTip(tr("最大化"));

        lay->addStretch();
        lay->addWidget(m_title);
        lay->addStretch();

        m_closeBtn = new QPushButton(this);
        m_closeBtn->setObjectName(QStringLiteral("titleClose"));
        m_closeBtn->setToolTip(tr("关闭"));
        StyleWindowButton(m_closeBtn);

        lay->addWidget(m_minBtn);
        lay->addWidget(m_maxBtn);
        lay->addWidget(m_closeBtn);
    } else {
        lay->addSpacing(8);
        lay->addWidget(m_title);
        lay->addStretch();

        m_closeBtn = new QPushButton(this);
        m_closeBtn->setObjectName(QStringLiteral("titleClose"));
        m_closeBtn->setToolTip(tr("关闭"));
        StyleWindowButton(m_closeBtn);
        lay->addWidget(m_closeBtn);
    }

    // 标题/图标跟随窗口；按钮动作转发到窗口
    connect(window, &QWidget::windowTitleChanged, m_title, &QLabel::setText);
    connect(window, &QWidget::windowIconChanged, m_iconBtn, &QPushButton::setIcon);
    connect(m_closeBtn, &QPushButton::clicked, window, &QWidget::close);
    if (m_minBtn) {
        connect(m_minBtn, &QPushButton::clicked, window, &QWidget::showMinimized);
        connect(m_maxBtn, &QPushButton::clicked, window, [this] {
            if (m_win->isMaximized() || m_win->isFullScreen())
                m_win->showNormal();
            else
                m_win->showMaximized();
            // 按钮触发窗口尺寸变化后残留 hover 态，手动发 Leave 修正
            QEvent leave(QEvent::Leave);
            QCoreApplication::sendEvent(m_maxBtn, &leave);
        });
    }
    m_title->setText(window->windowTitle());
    m_iconBtn->setIcon(window->windowIcon());

    // 窗口状态变化同步最大化/还原图标（show 前后都生效）；关闭按钮悬停红底时切白叉
    window->installEventFilter(this);
    m_closeBtn->installEventFilter(this);
    refreshIcons();
}

void FramelessTitleBar::embedMenuBar(QMenuBar* menuBar)
{
    if (menuBar == nullptr)
        return;
    auto* lay = static_cast<QHBoxLayout*>(layout());
    lay->insertWidget(1, menuBar);
    menuBar->setSizePolicy(QSizePolicy::Maximum, QSizePolicy::Minimum);
}

bool FramelessTitleBar::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_win && event->type() == QEvent::WindowStateChange)
        refreshMaxIcon();
    if (watched == m_closeBtn &&
        ladderapp::CurrentTheme() != ladderapp::Theme::Dark) {
        if (event->type() == QEvent::Enter) {
            m_closeBtn->setIcon(QIcon(QStringLiteral(":/res/svg/title_close.svg")));
        } else if (event->type() == QEvent::Leave) {
            m_closeBtn->setIcon(QIcon(QStringLiteral(":/res/svg/title_close_d.svg")));
        }
    }
    return QWidget::eventFilter(watched, event);
}

void FramelessTitleBar::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    // SwitchTheme 换调色板时借此换深/浅色描边图标。Qt 6 里 ApplicationPaletteChange
    // 在 QWidget::event() 内部被 resolvePalette() 消化、不进 changeEvent()，真正
    // 到这里的是 resolve 之后补发的 PaletteChange（两个都听是为兼容不同 Qt 路径）
    if (event->type() == QEvent::ApplicationPaletteChange ||
        event->type() == QEvent::PaletteChange)
        refreshIcons();
}

void FramelessTitleBar::refreshIcons()
{
    const QString suf =
        ladderapp::CurrentTheme() == ladderapp::Theme::Dark
            ? QString()
            : QStringLiteral("_d");
    if (m_minBtn != nullptr)
        m_minBtn->setIcon(QIcon(QStringLiteral(":/res/svg/title_min") + suf +
                                QStringLiteral(".svg")));
    m_closeBtn->setIcon(QIcon(QStringLiteral(":/res/svg/title_close") + suf +
                               QStringLiteral(".svg")));
    refreshMaxIcon();
}

void FramelessTitleBar::refreshMaxIcon()
{
    if (m_maxBtn == nullptr)
        return;
    const bool maxed = m_win->isMaximized() || m_win->isFullScreen();
    const QString suf =
        ladderapp::CurrentTheme() == ladderapp::Theme::Dark
            ? QString()
            : QStringLiteral("_d");
    m_maxBtn->setChecked(maxed);
    m_maxBtn->setIcon(QIcon(QStringLiteral(":/res/svg/title_") +
                            (maxed ? QStringLiteral("restore")
                                   : QStringLiteral("max")) +
                            suf + QStringLiteral(".svg")));
    m_maxBtn->setToolTip(maxed ? tr("还原") : tr("最大化"));
}

//-----------------------------------------------------------------------------
// FramelessShell 安装
//-----------------------------------------------------------------------------
namespace FramelessShell {

FramelessTitleBar* InstallMainWindow(QMainWindow* w, QMenuBar* menuBar)
{
    w->setAttribute(Qt::WA_DontCreateNativeAncestors);

    auto* bar = new FramelessTitleBar(w);
    bar->embedMenuBar(menuBar);

    // agent 挂在窗口上（QObject 父子销毁顺序与官方 example 一致）
    auto* agent = new QWK::WidgetWindowAgent(w);
    agent->setup(w);
    agent->setTitleBar(bar);
    agent->setSystemButton(QWK::WindowAgentBase::WindowIcon, bar->iconButton());
    agent->setSystemButton(QWK::WindowAgentBase::Minimize, bar->minimizeButton());
    agent->setSystemButton(QWK::WindowAgentBase::Maximize, bar->maximizeButton());
    agent->setSystemButton(QWK::WindowAgentBase::Close, bar->closeButton());
    if (menuBar != nullptr)
        agent->setHitTestVisible(menuBar, true);

    // 标题栏替换菜单区，置顶于 central widget 之上。
    // 注意：menuBar 为外部新建对象、从未占用 menuWidget 槽位，
    // setMenuWidget 不会触发 QMainWindowLayout 对旧菜单栏的 deleteLater。
    w->setMenuWidget(bar);
    bar->iconButton()->setToolTip(QObject::tr("关于 LadderApp"));
    return bar;
}

FramelessTitleBar* InstallDialog(QDialog* w)
{
    w->setAttribute(Qt::WA_DontCreateNativeAncestors);

    auto* bar = new FramelessTitleBar(w, false);

    auto* agent = new QWK::WidgetWindowAgent(w);
    agent->setup(w);
    agent->setTitleBar(bar);
    agent->setSystemButton(QWK::WindowAgentBase::Close, bar->closeButton());
    return bar;
}

} // namespace FramelessShell
