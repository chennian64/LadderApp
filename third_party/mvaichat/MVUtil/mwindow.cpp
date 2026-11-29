#include "mwindow.h"
#include <QWindow>
#include <QEvent>
#include <QPushButton>
#include <QPainter>
#include <QSpacerItem>
#include <QHBoxLayout>
#include <QWKWidgets/widgetwindowagent.h>
#include "ui_titlebar.h"
#include <QScreen>
#include "MVMessageBox.h"
#include "SvgLoader.hpp"
#include <QCloseEvent>
#include "ICustomResourceManager.hpp"
MWindow* MWindow::_thisWindow=nullptr;
MWindow::MWindow(QMainWindow* mainWindow):
    QWidget(nullptr),
    _centerWidget(mainWindow)
{
    setAttribute(Qt::WA_DontCreateNativeAncestors);
    setupUi();
    _thisWindow=this;
}
MWindow::~MWindow()
{
    delete tui;
    tui=nullptr;
    delete _agent;
    _agent=nullptr;
    if(_centerWidget!=nullptr){
        _centerWidget->disconnect(this);
        delete _centerWidget;
        _centerWidget=nullptr;
    }
    _thisWindow=nullptr;
}
void MWindow::showWindow(bool show)
{
    if(_thisWindow!=nullptr){
        _thisWindow->setVisible(show);
    }
}
void MWindow::showEvent(QShowEvent *event)
{
    QWidget::showEvent(event);
    if(!_isInit){
        QWindow *win=windowHandle();
        Q_ASSERT(win);
        if(!win){
            qFatal("Failed to retrieve the window handle.");
            return;
        }
        _isInit=true;
        connect(win,&QWindow::windowStateChanged,this,
                [this](Qt::WindowState state){
                    if(_isClosing)
                        return;
                    bool isMax=state==Qt::WindowMaximized;
                    bool isMin=state==Qt::WindowMinimized;
                    if(isMax||isFullScreen()){
                        _frameBox->setContentsMargins(0,0,0,0);
                    }else if(!isMin){
                        _frameBox->setContentsMargins(0,0,0,0);
                    }
                    tui->maximizeButton->setChecked(isMax);
                    tui->maximizeButton->setToolTip(isMax?tr("Restore"):tr("Maximize"));
                    update();
                });
    }
}
void MWindow::changeEvent(QEvent *event)
{
    if(_isClosing){
        QWidget::changeEvent(event);
        return;
    }
    QWidget::changeEvent(event);
    if(event->type()==QEvent::WindowStateChange){
        bool isMax=isMaximized();
        if(isMax||isFullScreen()){
            _frameBox->setContentsMargins(0,0,0,0);
        }else if(!isMinimized()){
            _frameBox->setContentsMargins(0,0,0,0);
        }
        tui->maximizeButton->setChecked(isMax);
        tui->maximizeButton->setToolTip(isMax?tr("Restore"):tr("Maximize"));
        update();
    }else if(event->type()==QEvent::ActivationChange){
        update();
    }
}
void MWindow::closeEvent(QCloseEvent* event)
{
    if(_isClosing){
        QWidget::closeEvent(event);
        return;
    }
    if(_centerWidget!=nullptr){
        if(!_centerWidget->close()){
            event->ignore();
            _isClosing=false;
            return;
        }
        _centerWidget->disconnect(this);
        QWindow *win=windowHandle();
        if(win)
            win->disconnect(this);
    }
    _isClosing=true;
    QWidget::closeEvent(event);
}
void MWindow::setupUi()
{
    setContentsMargins(0,0,0,0);
    _frame=new QFrame(this);
    _frame->setObjectName("DialogFrame");
    _frameBox=new QVBoxLayout(this);
    _frameBox->setContentsMargins(0,0,0,0);
    _frameBox->addWidget(_frame);
    setLayout(_frameBox);
    auto menuBar=_centerWidget->menuBar();
    menuBar->setParent(nullptr);
    _centerWidget->setMenuBar(nullptr);
    auto w=new QWidget(this);
    tui=new Ui::TitleBar;
    tui->setupUi(w);
    tui->titleLabel->setAlignment(Qt::AlignLeft|Qt::AlignVCenter);
    tui->horizontalLayout->insertWidget(1,menuBar);
    menuBar->setSizePolicy(QSizePolicy::Maximum,QSizePolicy::Minimum);
    connect(this,&QWidget::windowIconChanged,tui->iconButton,&QPushButton::setIcon);
    connect(this,&QWidget::windowTitleChanged,tui->titleLabel,&QLabel::setText);
    connect(tui->closeButton,&QPushButton::clicked,this,&QMainWindow::close);
    connect(tui->minimizeButton,&QPushButton::clicked,this,&QMainWindow::showMinimized);
    connect(tui->maximizeButton,&QPushButton::clicked,this,[this](){
        if(isMaximized()||isFullScreen()){
            setWindowState(Qt::WindowNoState);
        }else{
            setWindowState(Qt::WindowMaximized);
        }
    });
    connect(_centerWidget,&QMainWindow::windowTitleChanged,this,[this](const QString& title){
        setWindowTitle(title);
    });
    auto size=_centerWidget->size();
    auto rm=ICustomResourceManager::instance();
    if(rm!=nullptr)
        setWindowIcon(rm->getCustomIcon());
    setWindowTitle(_centerWidget->windowTitle());
    QString moi=":/res/svg/button_maximize_black.svg";
    QString mfi=":/res/svg/button_restore_black.svg";
    QString mii=":/res/svg/button_minimize_black.svg";
    QString ci=":/res/svg/button_close_black.svg";
    QString mti=":/res/svg/button_top_black.svg";
    if(SVGLoader::getSystemColor().value()>100){
        moi=":/res/svg/button_maximize_white.svg";
        mfi=":/res/svg/button_restore_white.svg";
        mii=":/res/svg/button_minimize_white.svg";
        ci=":/res/svg/button_close_white.svg";
        mti=":/res/svg/button_top_white.svg";
    }
    QString mci=":/res/svg/button_close_white.svg";
    QIcon icon1;
    icon1.addFile(moi,QSize(),QIcon::Normal,QIcon::Off);
    icon1.addFile(mfi,QSize(),QIcon::Normal,QIcon::On);
    tui->maximizeButton->setIcon(icon1);
    QIcon icon2;
    icon2.addFile(mii,QSize(),QIcon::Normal,QIcon::Off);
    QIcon icon3;
    icon3.addFile(ci,QSize(),QIcon::Normal,QIcon::Off);
    QIcon icon4;
    icon4.addFile(mci,QSize(),QIcon::Normal,QIcon::Off);
    tui->minimizeButton->setIcon(icon2);
    tui->closeButton->setUpIcon(icon3,icon4,icon4);
    auto flg=_centerWidget->windowFlags();
    setWindowFlag(Qt::WindowMinimizeButtonHint, flg & Qt::WindowMinimizeButtonHint);
    setWindowFlag(Qt::WindowMaximizeButtonHint, flg & Qt::WindowMaximizeButtonHint);
    setWindowFlag(Qt::WindowStaysOnTopHint, flg & Qt::WindowStaysOnTopHint);
    if(!(flg&Qt::WindowMinimizeButtonHint)){
        tui->minimizeButton->hide();
    }
    if(!(flg&Qt::WindowMaximizeButtonHint)){
        tui->maximizeButton->hide();
    }
    const auto mainLayout=new QVBoxLayout(_frame);
    mainLayout->setContentsMargins(0,0,0,0);
    mainLayout->setSpacing(0);
    mainLayout->addWidget(w);
    mainLayout->addWidget(_centerWidget);
    _frame->setLayout(mainLayout);
    resize(size);
    _agent=new QWK::WidgetWindowAgent(this);
    _agent->setup(this);
    _agent->setTitleBar(w);
    _agent->setSystemButton(QWK::WindowAgentBase::WindowIcon,tui->iconButton);
    _agent->setSystemButton(QWK::WindowAgentBase::Minimize,tui->minimizeButton);
    _agent->setSystemButton(QWK::WindowAgentBase::Maximize,tui->maximizeButton);
    _agent->setSystemButton(QWK::WindowAgentBase::Close,tui->closeButton);
    _agent->setHitTestVisible(menuBar,true);
}
void MWindow::updateSystemButtonIcons()
{
    auto dark=false;
    if(SVGLoader::getSystemColor().value()>100)
        dark=true;
    const QString suffix=(dark?QStringLiteral("white"):QStringLiteral("black"));
    tui->minimizeButton->setIcon(QIcon(QStringLiteral(":/res/svg/button_minimize_%1.svg").arg(suffix)));
    // 最大化按钮必须带上 Off/On 两个状态：Off=最大化、On=还原。
    // 只设单个（Off）图标会把 setupUi 里的双态图标冲掉，按钮 checked 后 QIcon 回退到 Off，
    // 最大化状态下仍显示最大化图标（表现为"还原图标和最大化图标一样"）。
    QIcon maxIcon;
    maxIcon.addFile(QStringLiteral(":/res/svg/button_maximize_%1.svg").arg(suffix),QSize(),QIcon::Normal,QIcon::Off);
    maxIcon.addFile(QStringLiteral(":/res/svg/button_restore_%1.svg").arg(suffix),QSize(),QIcon::Normal,QIcon::On);
    tui->maximizeButton->setIcon(maxIcon);
    // 图标按 checked 取 On/Off，主题切换时窗口状态可能已变，这里同步一次避免两者脱节
    tui->maximizeButton->setChecked(isMaximized()||isFullScreen());
    // close 是 CloseButton，须用 setUpIcon 同步 hover/pressed 态（恒白色），仅 setIcon 会残留旧 hover 色
    QIcon closeIcon(QStringLiteral(":/res/svg/button_close_%1.svg").arg(suffix));
    QIcon closeHover(QStringLiteral(":/res/svg/button_close_white.svg"));
    tui->closeButton->setUpIcon(closeIcon, closeHover, closeHover);
}