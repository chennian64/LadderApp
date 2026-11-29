#ifndef MVMESSAGEBOX_H
#define MVMESSAGEBOX_H
#include <QMessageBox>
#include <QFileDialog>
#include <QFontDialog>
#include <QColorDialog>
#include <QMenu>
#include <QFrame>
#include "MVUtilGlobal.hpp"
class CustomShadowEffect;
class MVUTIL_EXPORT MVMessageBox
{
public:
    static QMessageBox::StandardButton information(QWidget *parent, const QString &title,
         const QString &text, QMessageBox::StandardButtons buttons=QMessageBox::Ok,
         QMessageBox::StandardButton defaultButton=QMessageBox::NoButton);
    static QMessageBox::StandardButton question(QWidget *parent, const QString &title,
         const QString &text, QMessageBox::StandardButtons buttons=QMessageBox::StandardButtons(QMessageBox::Yes|QMessageBox::No),
         QMessageBox::StandardButton defaultButton=QMessageBox::NoButton);
    static QMessageBox::StandardButton warning(QWidget *parent, const QString &title,
         const QString &text, QMessageBox::StandardButtons buttons=QMessageBox::Ok,
        QMessageBox::StandardButton defaultButton=QMessageBox::NoButton);
    static QMessageBox::StandardButton critical(QWidget *parent, const QString &title,
         const QString &text, QMessageBox::StandardButtons buttons=QMessageBox::Ok,
         QMessageBox::StandardButton defaultButton=QMessageBox::NoButton);
    static void about(QWidget *parent, const QString &title,const QString &text);
    static void* beginShowProcessWait(const QString &title,const QString &cancel="",const QString& label="");
    static void endShowProcessWait(void* wait);
    static void beginShowProcess(const QString &title,const QString &cancel="",const QString& label="");
    static void endShowProcess();
    // 是否有等待对话框(beginShowProcess / beginShowProcessWait)尚未结束；
    // 调用方据此避免在同一时刻叠出第二个"载入中"提示
    static bool isProcessShowing();
    static void setDialogIcon(QDialog* dlg);
    static void setMenuBackground(QMenu* menu);
    // 全局兜底：给所有顶层 QMenu 补 setMenuBackground 同款处理（圆角透明），
    // 未逐点调用过的菜单也生效；整个进程只需装一次。
    static void installMenuCornerFilter();
    static CustomShadowEffect* setWindowBackground(QWidget* wid,qreal radius=3.0,const QColor& c=QColor(68,68,68));
    static CustomShadowEffect* setWindowFrameBackground(QWidget* wid,QFrame* frame,qreal radius=3.0,const QColor& color=QColor(68,68,68));
    static void resetWindowBackground(QWidget* wid);
    static void setMenuBackground(QList<QMenu*>& menus);
    static QMessageBox::StandardButton criticalTop(QWidget *parent, const QString &title,
                                                const QString &text, QMessageBox::StandardButtons buttons=QMessageBox::Ok,
                                                QMessageBox::StandardButton defaultButton=QMessageBox::NoButton);
private:
    static void* _wait;
    static int _processCount;
};
class MVUTIL_EXPORT MVFileDialog
{
public:
    static QString getOpenFileName(QWidget *parent=nullptr,
                                   const QString &caption=QString(),
                                   const QString &dir=QString(),
                                   const QString &filter=QString(),
                                   QString *selectedFilter=nullptr,
                                   QFileDialog::Options options=QFileDialog::Options());
    static QStringList getOpenFileNames(QWidget *parent=nullptr,
                                   const QString &caption=QString(),
                                   const QString &dir=QString(),
                                   const QString &filter=QString(),
                                   QString *selectedFilter=nullptr,
                                   QFileDialog::Options options=QFileDialog::Options());
    static QString getSaveFileName(QWidget *parent=nullptr,
                                   const QString &caption=QString(),
                                   const QString &dir=QString(),
                                   const QString &filter=QString(),
                                   QString *selectedFilter=nullptr,
                                   QFileDialog::Options options=QFileDialog::Options());
    static QString getExistingDirectory(QWidget *parent=nullptr,
                                        const QString &caption=QString(),
                                        const QString &dir=QString(),
                                        QFileDialog::Options options=QFileDialog::ShowDirsOnly);
    static QUrl getOpenFileUrl(QWidget *parent=nullptr,
                                   const QString &caption=QString(),
                                   const QUrl &dir=QString(),
                                   const QString &filter=QString(),
                                   QString *selectedFilter=nullptr,
                                   QFileDialog::Options options=QFileDialog::Options(),
                                   const QStringList &supportedSchemes=QStringList());
    static QUrl getSaveFileUrl(QWidget *parent=nullptr,
                                   const QString &caption=QString(),
                                   const QUrl &dir=QString(),
                                   const QString &filter=QString(),
                                   QString *selectedFilter=nullptr,
                                   QFileDialog::Options options=QFileDialog::Options(),
                                   const QStringList &supportedSchemes=QStringList());
    static QUrl getExistingDirectoryUrl(QWidget *parent=nullptr,
                                        const QString &caption=QString(),
                                        const QUrl &dir=QString(),
                                        QFileDialog::Options options=QFileDialog::ShowDirsOnly,
                                        const QStringList &supportedSchemes=QStringList());
    static QFont getFont(bool *ok,
                         const QFont &initial,
                         QWidget *parent=nullptr,
                         const QString &title=QString(),
                         QFontDialog::FontDialogOptions options=QFontDialog::FontDialogOptions());
    static QColor getColor(const QColor &initial=Qt::white,
                           QWidget *parent=nullptr,
                           const QString &title=QString(),
                           QColorDialog::ColorDialogOptions options=QColorDialog::ColorDialogOptions());
    static void ensureDirExist(const QString& dir);
};

#endif // MVMESSAGEBOX_H
