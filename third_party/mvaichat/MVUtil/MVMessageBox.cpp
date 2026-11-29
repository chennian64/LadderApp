#include "MVMessageBox.h"
#include "SvgLoader.hpp"
#include "mdialog.h"
#include <QApplication>
#include <QComboBox>
#include <QAbstractItemView>
#include <QProgressDialog>
#include <QScreen>
#include "Config.hpp"
#include <QPushButton>
#include <QToolButton>
#include <QDialogButtonBox>
#include "shadowwidget.h"
#include <QTimer>
#include <QRegularExpression>
namespace {
// 菜单/下拉/提示的圆角兜底：主题 QSS 给 QMenu、QComboBox 的 QAbstractItemView 和
// QToolTip 都画了 border-radius，但这三者都是 Qt 自建的顶层窗口（QMenu /
// QComboBoxPrivateContainer / QTipLabel），窗口本身不透明时圆角外露的是实底，
// 圆角等于没画（QToolTip 那句 "has no effect" 就是这么来的）。这里全局拦
// Polish（窗口尚未建成）统一补 WA_TranslucentBackground。主题热切换会
// unpolish/polish 重发事件，已处理过的跳过，零回归。
//
// ComboBox 下拉还多一步：QSS 的 padding 撑不大它（QComboBox 只按行高算弹窗
// 尺寸），上下那点留白得在 Show 里补，否则最后一项的选中条会贴住下边框。
class MenuCornerFilter : public QObject
{
public:
    using QObject::QObject;
    bool eventFilter(QObject* obj,QEvent* ev) override
    {
        // combo 弹层容器在 QComboBox 构造时就被 polish 过，它自己的 Polish 事件
        // 不会再发（上面的弹层分支永远走不到）；挂在 combo 的 Polish 上给容器补
        // 透明属性——此刻弹层原生窗口尚未建成，属性才能生效。QSS 给
        // QComboBox QAbstractItemView 画的 border-radius 才不会被实底方角盖掉。
        if(ev->type()==QEvent::Polish){
            auto* combo=qobject_cast<QComboBox*>(obj);
            if(combo!=nullptr&&combo->view()!=nullptr){
                if(auto* container=combo->view()->parentWidget();
                   container!=nullptr&&container->isWindow())
                    container->setAttribute(Qt::WA_TranslucentBackground,true);
            }
        }
        auto* wid=qobject_cast<QWidget*>(obj);
        if(wid==nullptr)
            return false;
        // isWindow 先短路：Show/Polish 对每个控件都发，只有弹窗才往下走
        if(wid->isWindow()){
            const bool isComboPopup=wid->inherits("QComboBoxPrivateContainer");
            const bool isTipLabel=wid->inherits("QTipLabel");
            if(isComboPopup&&ev->type()==QEvent::Polish){
                ensureTranslucent(wid);
                return false;
            }
            if(isComboPopup&&ev->type()==QEvent::Show){
                padComboPopup(wid);
                return false;
            }
            if(isTipLabel&&ev->type()==QEvent::Polish){
                ensureTranslucent(wid);
                return false;
            }
        }
        if(ev->type()!=QEvent::Polish)
            return false;
        auto* menu=qobject_cast<QMenu*>(obj);
        if(menu==nullptr||!menu->isWindow())
            return false;
        if(menu->graphicsEffect()!=nullptr
           &&menu->windowFlags().testFlag(Qt::FramelessWindowHint))
            return false;
        MVMessageBox::setMenuBackground(menu);
        return false;
    }
private:
    // 与 Bin/stylesheets 里 `QComboBox QAbstractItemView { padding: 3px 0px; }` 配套：
    // 上下各 3px 的留白靠这里把弹窗撑高，QSS 的 padding 只作用于 view 的内容区。
    static constexpr int kComboPopupExtraHeight=6;
    static void ensureTranslucent(QWidget* wid)
    {
        if(!wid->windowFlags().testFlag(Qt::FramelessWindowHint))
            wid->setWindowFlag(Qt::FramelessWindowHint,true);
        if(!wid->windowFlags().testFlag(Qt::NoDropShadowWindowHint))
            wid->setWindowFlag(Qt::NoDropShadowWindowHint,true);
        if(!wid->testAttribute(Qt::WA_TranslucentBackground))
            wid->setAttribute(Qt::WA_TranslucentBackground,true);
    }
    static void padComboPopup(QWidget* popup)
    {
        auto* combo=qobject_cast<QComboBox*>(popup->parentWidget());
        if(combo==nullptr)
            return;
        QRect geo=popup->geometry();
        if(geo.height()<=kComboPopupExtraHeight)
            return;
        // 顶层窗口的 geometry 已经是屏幕坐标，可直接和 mapToGlobal 比
        const bool opensDown=geo.top()>=combo->mapToGlobal(QPoint(0,0)).y();
        const QScreen* scr=combo->screen();
        const QRect avail=scr!=nullptr?scr->availableGeometry():QRect();
        if(opensDown){
            if(avail.isValid()&&geo.bottom()+kComboPopupExtraHeight>avail.bottom())
                return;  // 下方没地方，保持 Qt 原尺寸，宁可少 3px 留白
            geo.setHeight(geo.height()+kComboPopupExtraHeight);
        }else{
            if(avail.isValid()&&geo.top()-kComboPopupExtraHeight<avail.top())
                return;
            geo.setTop(geo.top()-kComboPopupExtraHeight);
            geo.setHeight(geo.height()+kComboPopupExtraHeight);
        }
        popup->setGeometry(geo);
    }
};
}
void MVMessageBox::installMenuCornerFilter()
{
    static bool installed=false;  // 防重装：同一过滤器装两遍会重复收事件
    if(installed)
        return;
    installed=true;
    auto* app=qobject_cast<QApplication*>(QCoreApplication::instance());
    if(app==nullptr)
        return;
    app->installEventFilter(new MenuCornerFilter(app));  // 以 app 为父，单一销毁路径
}
void MVMessageBox::setMenuBackground(QMenu* menu)
{
    menu->setWindowFlags(menu->windowFlags()|Qt::FramelessWindowHint|Qt::NoDropShadowWindowHint);
    menu->setAttribute(Qt::WA_TranslucentBackground,true);
    CustomShadowEffect *shadow=new CustomShadowEffect(menu);
    shadow->setDistance(-1.5);
    shadow->setColor(QColor(68,68,68));
    shadow->setBlurRadius(3);
    menu->setGraphicsEffect(shadow);
}
CustomShadowEffect* MVMessageBox::setWindowBackground(QWidget* wid,qreal radius,const QColor& color)
{
    Q_UNUSED(wid); Q_UNUSED(radius); Q_UNUSED(color);
    return nullptr;
}
CustomShadowEffect* MVMessageBox::setWindowFrameBackground(QWidget* wid,QFrame* frame,qreal radius,const QColor& color)
{
    wid->setWindowFlag(Qt::FramelessWindowHint,true);
    wid->setWindowFlag(Qt::NoDropShadowWindowHint,true);
    wid->setAttribute(Qt::WA_TranslucentBackground,true);
    CustomShadowEffect *shadow=new CustomShadowEffect(frame);
    shadow->setDistance(-radius/2.0);
    shadow->setColor(color);
    shadow->setBlurRadius(radius);
    frame->setGraphicsEffect(shadow);
    return shadow;
}
void MVMessageBox::resetWindowBackground(QWidget* wid)
{
    wid->setGraphicsEffect(nullptr);
}
void MVMessageBox::setMenuBackground(QList<QMenu*>& menus)
{
    for(auto& m:menus){
        setMenuBackground(m);
    }
}
static void setButtonIcon(QMessageBox* box,QMessageBox::StandardButtons buttons)
{
    if(buttons.testFlag(QMessageBox::Ok)){
        auto bt=box->button(QMessageBox::Ok);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/confirm.svg"));
    }
    if(buttons.testFlag(QMessageBox::Apply)){
        auto bt=box->button(QMessageBox::Apply);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/done.svg"));
    }
    if(buttons.testFlag(QMessageBox::Cancel)){
        auto bt=box->button(QMessageBox::Cancel);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"));
    }
    if(buttons.testFlag(QMessageBox::Yes)){
        auto bt=box->button(QMessageBox::Yes);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/done2.svg"));
    }
    if(buttons.testFlag(QMessageBox::No)){
        auto bt=box->button(QMessageBox::No);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/clear_all.svg"));
    }
    if(buttons.testFlag(QMessageBox::YesToAll)){
        auto bt=box->button(QMessageBox::YesToAll);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/done2.svg"));
    }
    if(buttons.testFlag(QMessageBox::NoToAll)){
        auto bt=box->button(QMessageBox::NoToAll);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/clear_all.svg"));
    }
    if(buttons.testFlag(QMessageBox::Discard)){
        auto bt=box->button(QMessageBox::Discard);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/trash.svg"));
    }
    if(buttons.testFlag(QMessageBox::Close)){
        auto bt=box->button(QMessageBox::Close);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/composeh2d.svg"));
    }
    if(buttons.testFlag(QMessageBox::Open)){
        auto bt=box->button(QMessageBox::Open);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/open.svg"));
    }
    if(buttons.testFlag(QMessageBox::Ignore)){
        auto bt=box->button(QMessageBox::Ignore);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/ignore.svg"));
    }
    if(buttons.testFlag(QMessageBox::Save)){
        auto bt=box->button(QMessageBox::Save);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/save.svg"));
    }
    if(buttons.testFlag(QMessageBox::SaveAll)){
        auto bt=box->button(QMessageBox::SaveAll);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/save_as.svg"));
    }
    if(buttons.testFlag(QMessageBox::Retry)){
        auto bt=box->button(QMessageBox::Retry);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/reset.svg"));
    }
    if(buttons.testFlag(QMessageBox::Reset)){
        auto bt=box->button(QMessageBox::Reset);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/undo.svg"));
    }
    if(buttons.testFlag(QMessageBox::Help)){
        auto bt=box->button(QMessageBox::Help);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/help.svg"));
    }
    if(buttons.testFlag(QMessageBox::Abort)){
        auto bt=box->button(QMessageBox::Abort);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"));
    }
    if(buttons.testFlag(QMessageBox::RestoreDefaults)){
        auto bt=box->button(QMessageBox::RestoreDefaults);
        bt->setIcon(SVGLoader::getPixmapSystem(":/res/svg/redo.svg"));
    }
}

QMessageBox::StandardButton MVMessageBox::information(QWidget *parent, const QString &title,
     const QString &text, QMessageBox::StandardButtons buttons,QMessageBox::StandardButton defaultButton)
{
    auto box=new QMessageBox(QMessageBox::Icon::Information,title,text,buttons,parent);
    setButtonIcon(box,buttons);
    box->setDefaultButton(defaultButton);
    box->setIconPixmap(SVGLoader::getPixmapOffsetSystem(":/res/svg/info.svg",64,64));
    MDialog md(box,false);
    md.setMaximumWidth(300);
    auto ret=md.exec();
    if(ret==-1)
        return QMessageBox::Cancel;
    return box->standardButton(box->clickedButton());
}
QMessageBox::StandardButton MVMessageBox::question(QWidget *parent, const QString &title,
     const QString &text, QMessageBox::StandardButtons buttons,QMessageBox::StandardButton defaultButton)
{
    auto box=new QMessageBox(QMessageBox::Icon::Question,title,text,buttons,parent);
    setButtonIcon(box,buttons);
    box->setDefaultButton(defaultButton);
    box->setIconPixmap(SVGLoader::getPixmapOffsetSystem(":/res/svg/help.svg",64,64));
    MDialog md(box,false);
    md.setMaximumWidth(300);
    auto ret=md.exec();
    if(ret==-1)
        return QMessageBox::Cancel;
    return box->standardButton(box->clickedButton());
}
QMessageBox::StandardButton MVMessageBox::warning(QWidget *parent, const QString &title,
     const QString &text,QMessageBox::StandardButtons buttons,QMessageBox::StandardButton defaultButton)
{
    auto box=new QMessageBox(QMessageBox::Icon::Warning,title,text,buttons,parent);
    setButtonIcon(box,buttons);
    box->setDefaultButton(defaultButton);
    box->setIconPixmap(SVGLoader::getPixmapOffsetSystem(":/res/svg/error.svg",64,64));
    MDialog md(box,false);
    md.setMaximumWidth(300);
    auto ret=md.exec();
    if(ret==-1)
        return QMessageBox::Cancel;
    return box->standardButton(box->clickedButton());
}
QMessageBox::StandardButton MVMessageBox::critical(QWidget *parent, const QString &title,
     const QString &text, QMessageBox::StandardButtons buttons,QMessageBox::StandardButton defaultButton)
{
    auto box=new QMessageBox(QMessageBox::Icon::Critical,title,text,buttons,parent);
    setButtonIcon(box,buttons);
    box->setDefaultButton(defaultButton);
    box->setIconPixmap(SVGLoader::getPixmapOffsetSystem(":/res/svg/esc.svg",64,64));
    MDialog md(box,false);
    md.setMaximumWidth(300);
    auto ret=md.exec();
    if(ret==-1)
        return QMessageBox::Cancel;
    return box->standardButton(box->clickedButton());
}
QMessageBox::StandardButton MVMessageBox::criticalTop(QWidget *parent, const QString &title,
      const QString &text, QMessageBox::StandardButtons buttons,QMessageBox::StandardButton defaultButton)
{
    auto box=new QMessageBox(QMessageBox::Icon::Critical,title,text,buttons,parent);
    setButtonIcon(box,buttons);
    box->setDefaultButton(defaultButton);
    box->setIconPixmap(SVGLoader::getPixmapOffsetSystem(":/res/svg/esc.svg",64,64));
    box->setWindowFlags(box->windowFlags()|Qt::WindowStaysOnTopHint);
    MDialog md(box,false);
    md.setMaximumWidth(300);
    auto ret=md.exec();
    if(ret==-1)
        return QMessageBox::Cancel;
    return box->standardButton(box->clickedButton());
}
void MVMessageBox::about(QWidget *parent, const QString &title, const QString &text)
{
    QMessageBox *msgBox=new QMessageBox(QMessageBox::Information,title,text,QMessageBox::Ok,parent);
    setButtonIcon(msgBox,QMessageBox::Ok);
    QIcon icon=msgBox->windowIcon();
    QSize size=icon.actualSize(QSize(64,64));
    msgBox->setIconPixmap(icon.pixmap(size));
    MDialog md(msgBox,false);
    md.exec();
}
struct ProcessContext
{
    QDialog* dialog{nullptr};
    QProgressDialog* progress{nullptr};
    QTimer* showTimer {nullptr};
};
void* MVMessageBox::_wait=nullptr;
int MVMessageBox::_processCount=0;
void MVMessageBox::beginShowProcess(const QString &title,const QString &cancel,const QString& label)
{
    _wait=beginShowProcessWait(title,cancel,label);
}
void MVMessageBox::endShowProcess()
{
    endShowProcessWait(_wait);
    _wait=nullptr;
}
void* MVMessageBox::beginShowProcessWait(const QString &title,const QString &cancel,const QString& label)
{
    ++_processCount;
    QApplication::setOverrideCursor(Qt::WaitCursor);
    auto processDialog=new QProgressDialog(label.isEmpty()?title:label,
                                             cancel,0,0,nullptr);
    processDialog->setMinimumWidth(300);
    processDialog->setMinimumHeight(100);
    processDialog->setWindowTitle(title);
    if(cancel.isEmpty())
        processDialog->setCancelButton(nullptr);
    processDialog->setMinimumDuration(0);
    auto dialog=new MDialog(processDialog);
    dialog->setWindowFlags(Qt::CustomizeWindowHint | Qt::WindowMinimizeButtonHint);
    //ApplicationModal, not WindowModal: this dialog has no parent, so WindowModal
    //blocks nothing and every button of every window stays clickable while a
    //long operation runs — callers (dialogs driving a worker thread) rely on the
    //wait window to freeze input until begin/end pair closes.
    dialog->setWindowModality(Qt::ApplicationModal);
    auto ctx=new ProcessContext;
    ctx->dialog=dialog;
    ctx->progress=processDialog;
    ctx->showTimer=new QTimer;
    ctx->showTimer->setSingleShot(true);
    QObject::connect(ctx->showTimer,&QTimer::timeout,[ctx](){
        ctx->dialog->show();
    });
    ctx->showTimer->start(200);
    return ctx;
}
void MVMessageBox::endShowProcessWait(void* wait)
{
    if(wait==nullptr){
        QApplication::restoreOverrideCursor();
        return;
    }
    auto ctx=static_cast<ProcessContext*>(wait);
    if(ctx->showTimer!=nullptr){
        if(ctx->showTimer->isActive()){
            ctx->showTimer->stop();
        }
        delete ctx->showTimer;
    }
    if(ctx->dialog){
        if(ctx->dialog->isVisible())
            ctx->dialog->close();
        delete ctx->dialog;
    }
    delete ctx;
    if(_processCount>0)
        --_processCount;
    QApplication::restoreOverrideCursor();
}
bool MVMessageBox::isProcessShowing()
{
    return _processCount>0;
}
static void setIconFileDialog(QFileDialog* fd)
{
    fd->setOption(QFileDialog::DontUseNativeDialog,true);
    auto backButton=fd->findChild<QToolButton*>("backButton");
    auto forwardButton=fd->findChild<QToolButton*>("forwardButton");
    auto listModeButton=fd->findChild<QToolButton*>("listModeButton");
    auto detailModeButton=fd->findChild<QToolButton*>("detailModeButton");
    auto newFolderButton=fd->findChild<QToolButton*>("newFolderButton");
    auto toParentButton=fd->findChild<QToolButton*>("toParentButton");
    if(backButton){
        backButton->setIcon(SVGLoader::getPixmapSystem(":/res/svg/left_line.svg"));
    }
    if(forwardButton){
        forwardButton->setIcon(SVGLoader::getPixmapSystem(":/res/svg/right_line.svg"));
    }
    if(listModeButton){
        listModeButton->setIcon(SVGLoader::getPixmapSystem(":/res/svg/list.svg"));
    }
    if(detailModeButton){
        detailModeButton->setIcon(SVGLoader::getPixmapSystem(":/res/svg/detail.svg"));
    }
    if(newFolderButton){
        newFolderButton->setIcon(SVGLoader::getPixmapSystem(":/res/svg/new_folder_line.svg"));
    }
    if(toParentButton){
        toParentButton->setIcon(SVGLoader::getPixmapSystem(":/res/svg/up_line.svg"));
    }
    auto dbox=fd->findChild<QDialogButtonBox*>();
    if(dbox){
        auto ok=dbox->button(QDialogButtonBox::Ok);
        if(ok){
            ok->setIcon(SVGLoader::getPixmapSystem(":/res/svg/confirm.svg"));
        }
        auto cancel=dbox->button(QDialogButtonBox::Cancel);
        if(cancel){
            cancel->setIcon(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"));
        }
        auto open=dbox->button(QDialogButtonBox::Open);
        if(open){
            open->setIcon(SVGLoader::getPixmapSystem(":/res/svg/open.svg"));
        }
        auto save=dbox->button(QDialogButtonBox::Save);
        if(save){
            save->setIcon(SVGLoader::getPixmapSystem(":/res/svg/save.svg"));
        }
    }
}
void MVMessageBox::setDialogIcon(QDialog* dlg)
{
    auto dbox=dlg->findChild<QDialogButtonBox*>();
    if(dbox){
        auto ok=dbox->button(QDialogButtonBox::Ok);
        if(ok){
            ok->setIcon(SVGLoader::getPixmapSystem(":/res/svg/confirm.svg"));
        }
        auto cancel=dbox->button(QDialogButtonBox::Cancel);
        if(cancel){
            cancel->setIcon(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"));
        }
        auto open=dbox->button(QDialogButtonBox::Open);
        if(open){
            open->setIcon(SVGLoader::getPixmapSystem(":/res/svg/open.svg"));
        }
        auto save=dbox->button(QDialogButtonBox::Save);
        if(save){
            save->setIcon(SVGLoader::getPixmapSystem(":/res/svg/save.svg"));
        }
        auto apply=dbox->button(QDialogButtonBox::Apply);
        if(apply){
            apply->setIcon(SVGLoader::getPixmapSystem(":/res/svg/done.svg"));
        }
        auto yes=dbox->button(QDialogButtonBox::Yes);
        if(yes){
            yes->setIcon(SVGLoader::getPixmapSystem(":/res/svg/done2.svg"));
        }
        auto no=dbox->button(QDialogButtonBox::No);
        if(no){
            no->setIcon(SVGLoader::getPixmapSystem(":/res/svg/clear_all.svg"));
        }
        auto yesToAll=dbox->button(QDialogButtonBox::YesToAll);
        if(yesToAll){
            yesToAll->setIcon(SVGLoader::getPixmapSystem(":/res/svg/done2.svg"));
        }
        auto noToAll=dbox->button(QDialogButtonBox::NoToAll);
        if(noToAll){
            noToAll->setIcon(SVGLoader::getPixmapSystem(":/res/svg/clear_all.svg"));
        }
        auto discard=dbox->button(QDialogButtonBox::Discard);
        if(discard){
            discard->setIcon(SVGLoader::getPixmapSystem(":/res/svg/trash.svg"));
        }
        auto close=dbox->button(QDialogButtonBox::Close);
        if(close){
            close->setIcon(SVGLoader::getPixmapSystem(":/res/svg/composeh2d.svg"));
        }
        auto ignore=dbox->button(QDialogButtonBox::Ignore);
        if(ignore){
            ignore->setIcon(SVGLoader::getPixmapSystem(":/res/svg/ignore.svg"));
        }
        auto saveAll=dbox->button(QDialogButtonBox::SaveAll);
        if(saveAll){
            saveAll->setIcon(SVGLoader::getPixmapSystem(":/res/svg/save_as.svg"));
        }
        auto retry=dbox->button(QDialogButtonBox::Retry);
        if(retry){
            retry->setIcon(SVGLoader::getPixmapSystem(":/res/svg/reset.svg"));
        }
        auto reset=dbox->button(QDialogButtonBox::Reset);
        if(reset){
            reset->setIcon(SVGLoader::getPixmapSystem(":/res/svg/undo.svg"));
        }
        auto help=dbox->button(QDialogButtonBox::Help);
        if(help){
            help->setIcon(SVGLoader::getPixmapSystem(":/res/svg/help.svg"));
        }
        auto abort=dbox->button(QDialogButtonBox::Abort);
        if(abort){
            abort->setIcon(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"));
        }
        auto resetDefaults=dbox->button(QDialogButtonBox::RestoreDefaults);
        if(resetDefaults){
            resetDefaults->setIcon(SVGLoader::getPixmapSystem(":/res/svg/redo.svg"));
        }
    }
}
static void setFontIcon(QFontDialog* fd)
{
    fd->setOption(QFontDialog::DontUseNativeDialog,true);
    auto dbox=fd->findChild<QDialogButtonBox*>();
    if(dbox){
        dbox->button(QDialogButtonBox::Ok)->setIcon(SVGLoader::getPixmapSystem(":/res/svg/confirm.svg"));
        dbox->button(QDialogButtonBox::Cancel)->setIcon(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"));
    }
}
static void setColorIcon(QColorDialog* fd)
{
    fd->setOption(QColorDialog::DontUseNativeDialog,true);
    auto dbox=fd->findChild<QDialogButtonBox*>();
    if(dbox){
        dbox->button(QDialogButtonBox::Ok)->setIcon(SVGLoader::getPixmapSystem(":/res/svg/confirm.svg"));
        dbox->button(QDialogButtonBox::Cancel)->setIcon(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"));
    }
}
QString MVFileDialog::getOpenFileName(QWidget *parent,
                               const QString &caption,
                               const QString &dir,
                               const QString &filter,
                               QString *selectedFilter,
                               QFileDialog::Options options)
{
    Configuration config;
    auto isSystemDialog=config.getBoolean("isSystemDialog",false);
    if(isSystemDialog)
#ifdef Q_OS_WIN
        return QFileDialog::getOpenFileName(parent,caption,dir,filter,selectedFilter,options);
#else
        return QFileDialog::getOpenFileName(parent,caption,dir,filter,selectedFilter,options|QFileDialog::DontUseNativeDialog);
#endif
    auto fd=new QFileDialog(parent,caption,dir,filter);
    fd->setAcceptMode(QFileDialog::AcceptOpen);
    fd->setOptions(options);
    fd->setFileMode(QFileDialog::AnyFile);
    setIconFileDialog(fd);
    if(selectedFilter&&!selectedFilter->isEmpty())
        fd->selectNameFilter(*selectedFilter);
    MDialog md(fd);
    if(md.exec()==QDialog::Accepted){
        if(selectedFilter)
           *selectedFilter=fd->selectedNameFilter();
        auto fileLoad=fd->selectedFiles();
        if(fileLoad.empty())
            return "";
        return fileLoad[0];
    }
    return "";
}
QUrl MVFileDialog::getOpenFileUrl(QWidget *parent,
                               const QString &caption,
                               const QUrl &dir,
                               const QString &filter,
                               QString *selectedFilter,
                               QFileDialog::Options options,
                               const QStringList& supportedSchemes)
{
    Configuration config;
    auto isSystemDialog=config.getBoolean("isSystemDialog",false);
    if(isSystemDialog)
#ifdef Q_OS_WIN
        return QFileDialog::getOpenFileUrl(parent,caption,dir,filter,selectedFilter,options);
#else
        return QFileDialog::getOpenFileUrl(parent,caption,dir,filter,selectedFilter,options|QFileDialog::DontUseNativeDialog);
#endif
    auto fd=new QFileDialog(parent,caption);
    fd->setNameFilter(filter);
    fd->setDirectoryUrl(dir);
    fd->setAcceptMode(QFileDialog::AcceptOpen);
    fd->setOptions(options);
    fd->setFileMode(QFileDialog::AnyFile);
    fd->setSupportedSchemes(supportedSchemes);
    setIconFileDialog(fd);
    if(selectedFilter&&!selectedFilter->isEmpty())
        fd->selectNameFilter(*selectedFilter);
    MDialog md(fd);
    if(md.exec()==QDialog::Accepted){
        if(selectedFilter)
           *selectedFilter=fd->selectedNameFilter();
        auto fileLoad=fd->selectedUrls();
        if(fileLoad.empty())
            return QUrl();
        return fileLoad[0];
    }
    return QUrl();
}
QString MVFileDialog::getSaveFileName(QWidget *parent,
                               const QString &caption,
                               const QString &dir,
                               const QString &filter,
                               QString *selectedFilter,
                               QFileDialog::Options options)
{
    Configuration config;
    auto isSystemDialog=config.getBoolean("isSystemDialog",false);
    if(isSystemDialog)
#ifdef Q_OS_WIN
        return QFileDialog::getSaveFileName(parent,caption,dir,filter,selectedFilter,options);
#else
        return QFileDialog::getSaveFileName(parent,caption,dir,filter,selectedFilter,options|QFileDialog::DontUseNativeDialog);
#endif
    auto fd=new QFileDialog(parent,caption,dir,filter);
    fd->setAcceptMode(QFileDialog::AcceptSave);
    fd->setOptions(options);
    fd->setFileMode(QFileDialog::AnyFile);
    setIconFileDialog(fd);
    if(selectedFilter&&!selectedFilter->isEmpty())
        fd->selectNameFilter(*selectedFilter);
    MDialog md(fd);
    if(md.exec()==QDialog::Accepted){
        auto sf=fd->selectedNameFilter();
        if(selectedFilter)
           *selectedFilter=sf;
        auto fileLoad=fd->selectedFiles();
        if(fileLoad.empty())
            return "";
        auto fn=fileLoad[0];
        QFileInfo info(fn);
        if(info.suffix().isEmpty()){
            static QRegularExpression regex("\\*\\.(\\w+)");
            QStringList suffixes=regex.namedCaptureGroups();
            if(!suffixes.empty()){
                fn+="."+suffixes[0];
            }
        }
        return fn;
    }
    return "";
} 
QUrl MVFileDialog::getSaveFileUrl(QWidget *parent,
                               const QString &caption,
                               const QUrl &dir,
                               const QString &filter,
                               QString *selectedFilter,
                               QFileDialog::Options options,
                               const QStringList& supportedSchemes)
{
    Configuration config;
    auto isSystemDialog=config.getBoolean("isSystemDialog",false);
    if(isSystemDialog)
#ifdef Q_OS_WIN
        return QFileDialog::getSaveFileUrl(parent,caption,dir,filter,selectedFilter,options);
#else
        return QFileDialog::getSaveFileUrl(parent,caption,dir,filter,selectedFilter,options|QFileDialog::DontUseNativeDialog);
#endif
    auto fd=new QFileDialog(parent,caption);
    fd->setNameFilter(filter);
    fd->setDirectoryUrl(dir);
    fd->setAcceptMode(QFileDialog::AcceptSave);
    fd->setOptions(options);
    fd->setFileMode(QFileDialog::AnyFile);
    fd->setSupportedSchemes(supportedSchemes);
    setIconFileDialog(fd);
    if(selectedFilter&&!selectedFilter->isEmpty())
        fd->selectNameFilter(*selectedFilter);
    MDialog md(fd);
    if(md.exec()==QDialog::Accepted){
        if(selectedFilter)
           *selectedFilter=fd->selectedNameFilter();
        auto fileLoad=fd->selectedUrls();
        if(fileLoad.empty())
            return QUrl();
        return fileLoad[0];
    }
    return QUrl();
}
QString MVFileDialog::getExistingDirectory(QWidget *parent,
                                    const QString &caption,
                                    const QString &dir,
                                    QFileDialog::Options options)
{
    Configuration config;
    auto isSystemDialog=config.getBoolean("isSystemDialog",false);
    if(isSystemDialog)
#ifdef Q_OS_WIN
        return QFileDialog::getExistingDirectory(parent,caption,dir,options);
#else
        return QFileDialog::getExistingDirectory(parent,caption,dir,options|QFileDialog::DontUseNativeDialog);
#endif
    auto fd=new QFileDialog(parent,caption,dir);
    fd->setFileMode(QFileDialog::Directory);
    fd->setOptions(options);
    setIconFileDialog(fd);
    MDialog md(fd);
    if(md.exec()==QDialog::Accepted){
        auto fileLoad=fd->selectedFiles();
        if(fileLoad.empty())
            return "";
        return fileLoad[0];
    }
    return "";
}
QUrl MVFileDialog::getExistingDirectoryUrl(QWidget *parent,
                                    const QString &caption,
                                    const QUrl &dir,
                                    QFileDialog::Options options,
                                    const QStringList& supportedSchemes)
{
    Configuration config;
    auto isSystemDialog=config.getBoolean("isSystemDialog",false);
    if(isSystemDialog)
#ifdef Q_OS_WIN
        return QFileDialog::getExistingDirectoryUrl(parent,caption,dir,options);
#else
        return QFileDialog::getExistingDirectoryUrl(parent,caption,dir,options|QFileDialog::DontUseNativeDialog);
#endif
    auto fd=new QFileDialog(parent,caption);
    fd->setDirectoryUrl(dir);
    fd->setFileMode(QFileDialog::Directory);
    fd->setOptions(options);
    fd->setSupportedSchemes(supportedSchemes);
    setIconFileDialog(fd);
    MDialog md(fd);
    if(md.exec()==QDialog::Accepted){
        auto fileLoad=fd->selectedUrls();
        if(fileLoad.empty())
            return QUrl();
        return fileLoad[0];
    }
    return QUrl();
}
QFont MVFileDialog::getFont(bool *ok,
                     const QFont &initial,
                     QWidget *parent,
                     const QString &title,
                     QFontDialog::FontDialogOptions options)
{
    auto dlg=new QFontDialog(parent);
    dlg->setOptions(options);
    dlg->setCurrentFont(initial);
    setFontIcon(dlg);
    if(!title.isEmpty())
        dlg->setWindowTitle(title);
    MDialog md(dlg);
    int ret=(md.exec()||(options&QFontDialog::NoButtons));
    if(ok)
        *ok=!!ret;
    if(ret)
        return dlg->selectedFont();
    return initial;
}
QColor MVFileDialog::getColor(const QColor &initial,
                       QWidget *parent,
                       const QString &title,
                       QColorDialog::ColorDialogOptions options)
{
    auto dlg=new QColorDialog(parent);
    if(!title.isEmpty())
        dlg->setWindowTitle(title);
    dlg->setOptions(options);
    dlg->setCurrentColor(initial);
    setColorIcon(dlg);
    MDialog md(dlg);
    md.setWindowFlags(md.windowFlags()|Qt::WindowStaysOnTopHint);
    md.exec();
    return dlg->selectedColor();
}
QStringList MVFileDialog::getOpenFileNames(QWidget *parent,
                               const QString &caption,
                               const QString &dir,
                               const QString &filter,
                               QString *selectedFilter,
                               QFileDialog::Options options)
{
    Configuration config;
    auto isSystemDialog=config.getBoolean("isSystemDialog",false);
    if(isSystemDialog)
#ifdef Q_OS_WIN
        return QFileDialog::getOpenFileNames(parent,caption,dir,filter,selectedFilter,options);
#else
        return QFileDialog::getOpenFileNames(parent,caption,dir,filter,selectedFilter,options|QFileDialog::DontUseNativeDialog);
#endif
    auto fd=new QFileDialog(parent,caption,dir,filter);
    fd->setAcceptMode(QFileDialog::AcceptOpen);
    fd->setOptions(options);
    fd->setFileMode(QFileDialog::ExistingFiles);
    setIconFileDialog(fd);
    if(selectedFilter&&!selectedFilter->isEmpty())
        fd->selectNameFilter(*selectedFilter);
    MDialog md(fd);
    if(md.exec()==QDialog::Accepted){
        if(selectedFilter)
           *selectedFilter=fd->selectedNameFilter();
        auto fileLoad=fd->selectedFiles();
        return fileLoad;
    }
    return QStringList();
}
void MVFileDialog::ensureDirExist(const QString& path){
    if(path.isEmpty())
        return;
    if(path.endsWith('/')||path.endsWith('\\'))
        QDir().mkpath(path);
    QFileInfo fileInfo(path);
    if(!fileInfo.fileName().isEmpty()&&!fileInfo.fileName().contains('.'))
        QDir().mkpath(path);
    QDir().mkpath(fileInfo.absolutePath());
}
