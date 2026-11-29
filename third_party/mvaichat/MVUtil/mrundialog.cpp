#include "mrundialog.h"
#include <QWindow>
#include <QEvent>
#include <QPushButton>
#include <QPainter>
#include <QSpacerItem>
#include <QHBoxLayout>
#include <QWKWidgets/widgetwindowagent.h>
#include "SvgLoader.hpp"
#include "ui_titlebar.h"
#include <QScreen>
#include "MVMessageBox.h"
#include "mwindow.h"
#include "ICustomResourceManager.hpp"
#if defined(Q_OS_WIN)
#include <windows.h>
#endif
MRunDialog::MRunDialog(QDialog* dlg,QWidget* runMenu,
                       bool keepIcon,qint32 maxSize,
                       bool deleteCenter,bool fast,
                       QWidget *parent):
    QDialog(parent),
    _centerWidget(dlg),
    _runMenu(runMenu),
    _keepIcon(keepIcon),
    _toolBarMaxSize(maxSize),
    _deleteCenter(deleteCenter)
{
    setAttribute(Qt::WA_DontCreateNativeAncestors);
    setupUi();
}
MRunDialog::~MRunDialog()
{
    // Destruction order contract (mirrors MDialog): before deleting anything,
    // sever every signal that can call back into this half-destructed object.
    // Otherwise deleting _centerWidget emits finished -> done() -> QDialog::done,
    // and a windowStateChanged lambda may still touch the already deleted tui.
    _isClosing=true;
    QWindow *win=windowHandle();
    if(win!=nullptr)
        win->disconnect(this);
    if(_centerWidget!=nullptr){
        _centerWidget->disconnect(this);
        _centerWidget->setParent(nullptr);
    }
    if(_runMenu!=nullptr)
        _runMenu->disconnect(this);
    delete tui;
    tui=nullptr;
    delete _agent;
    _agent=nullptr;
    if(_deleteCenter){
        if(_centerWidget!=nullptr){
            delete _centerWidget;
            _centerWidget=nullptr;
        }
        if(_runMenu!=nullptr){
            // insertWidget() reparented the menu into the title bar; detach it
            // first so the title bar teardown cannot free it a second time.
            _runMenu->setParent(nullptr);
            delete _runMenu;
            _runMenu=nullptr;
        }
    }else if(_runMenu!=nullptr){
        // The shell does not own the menu in this mode, but the title bar still
        // does. Hide and detach it, otherwise ~QDialog would destroy the caller's
        // menu and a visible orphan QMenuBar would pop up as a top-level window.
        _runMenu->hide();
        _runMenu->setParent(nullptr);
    }
}
void MRunDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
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
                    if(_isClosing||tui==nullptr)
                        return;
                    bool isMax=state==Qt::WindowMaximized;
                    bool isMin=state==Qt::WindowMinimized;
                    if(!isMin){
                        tui->maximizeButton->setChecked(isMax);
                        tui->maximizeButton->setToolTip(isMax?tr("Restore"):tr("Maximize"));
                    }
                    update();
                });
    }
}
void MRunDialog::changeEvent(QEvent *event)
{
    if(_isClosing||tui==nullptr){
        QDialog::changeEvent(event);
        return;
    }
    QDialog::changeEvent(event);
    if(event->type()==QEvent::WindowStateChange){
        bool isMax=isMaximized();
        tui->maximizeButton->setChecked(isMax);
        tui->maximizeButton->setToolTip(isMax?tr("Restore"):tr("Maximize"));
        update();
    }else if(event->type()==QEvent::ActivationChange){
        update();
    }
}
void MRunDialog::done(int result)
{
    // QDialog::finished of the center widget is wired back to this slot. Closing
    // it re-enters done() and used to close/delete the center widget and menu
    // twice, which corrupted the heap on editor shutdown. Mirrors MDialog:
    // gate + sever all inbound connections, then let the base class finish.
    // The actual destruction is owned solely by ~MRunDialog.
    if(_isClosing)
        return;
    _isClosing=true;
    QWindow *win=windowHandle();
    if(win!=nullptr)
        win->disconnect(this);
    if(_centerWidget!=nullptr)
        _centerWidget->disconnect(this);
    if(_runMenu!=nullptr)
        _runMenu->disconnect(this);
    QDialog::done(result);
}
void MRunDialog::closeEvent(QCloseEvent* event)
{
    if(_isClosing){
        QDialog::closeEvent(event);
        return;
    }
    QWindow *win=windowHandle();
    if(win!=nullptr)
        win->disconnect(this);
    if(_centerWidget!=nullptr){
        _centerWidget->disconnect(this);
        _centerWidget->close();
    }
    if(_runMenu!=nullptr){
        _runMenu->disconnect(this);
        _runMenu->close();
    }
    QDialog::closeEvent(event);
}
void MRunDialog::setTitle(const QString& title)
{
    if(tui==nullptr)
        return;
    if(_runMenu==nullptr||_keepIcon){
        tui->titleLabel->setText(title);
    }
}
void MRunDialog::setupUi()
{
    setContentsMargins(0,0,0,0);
    auto frame=new QFrame(this);
    frame->setObjectName("DialogFrame");
    _frameBox=new QVBoxLayout(this);
    _frameBox->setContentsMargins(0,0,0,0);
    _frameBox->addWidget(frame);
    setLayout(_frameBox);
    auto w=new QWidget(this);
    tui=new Ui::TitleBar;
    tui->setupUi(w);
    w->setFixedHeight(_toolBarMaxSize);
    if(_runMenu!=nullptr){
        tui->horizontalLayout->insertWidget(1,_runMenu);
        if(!_keepIcon){
            tui->iconButton->close();
            tui->titleLabel->close();
        }else{
            tui->titleLabel->setText(_centerWidget->windowTitle());
        }
    }else{
        tui->titleLabel->setText(_centerWidget->windowTitle());
    }
    connect(this,&QDialog::windowIconChanged,tui->iconButton,&QPushButton::setIcon);
    connect(this,&QDialog::windowTitleChanged,tui->titleLabel,&QLabel::setText);
    connect(tui->closeButton,&QPushButton::clicked,this,&QDialog::close);
    connect(tui->minimizeButton,&QPushButton::clicked,this,&QDialog::showMinimized);
    connect(tui->maximizeButton,&QPushButton::clicked,this,[this](){
        if(isMaximized()||isFullScreen()){
            setWindowState(Qt::WindowNoState);
        }else{
            setWindowState(Qt::WindowMaximized);
        }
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
    setWindowFlag(Qt::WindowMinimizeButtonHint,flg&Qt::WindowMinimizeButtonHint);
    setWindowFlag(Qt::WindowMaximizeButtonHint,flg&Qt::WindowMaximizeButtonHint);
    setWindowFlag(Qt::WindowStaysOnTopHint,flg&Qt::WindowStaysOnTopHint);
    if(!(flg&Qt::WindowMinimizeButtonHint)){
        tui->minimizeButton->hide();
    }
    if(!(flg&Qt::WindowMaximizeButtonHint)){
        tui->maximizeButton->hide();
    }
    const auto mainLayout=new QVBoxLayout(frame);
    mainLayout->setContentsMargins(0,0,0,0);
    mainLayout->setSpacing(0);
    mainLayout->addWidget(w);
    mainLayout->addWidget(_centerWidget);
    frame->setLayout(mainLayout);
    connect(_centerWidget,&QDialog::finished,this,&MRunDialog::done);
    resize(size);
    update();
    _agent=new QWK::WidgetWindowAgent(this);
    _agent->setup(this);
    _agent->setTitleBar(w);
    _agent->setSystemButton(QWK::WindowAgentBase::WindowIcon,tui->iconButton);
    _agent->setSystemButton(QWK::WindowAgentBase::Minimize,tui->minimizeButton);
    _agent->setSystemButton(QWK::WindowAgentBase::Maximize,tui->maximizeButton);
    _agent->setSystemButton(QWK::WindowAgentBase::Close,tui->closeButton);
    if(_runMenu!=nullptr)
        _agent->setHitTestVisible(_runMenu,true);
}
void MRunDialog::updateSystemButtonIcons()
{
    if(tui==nullptr)
        return;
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