#include "CustomWebPage.h"
#include <QFileDialog>
#include <QMimeDatabase>
#include <QWebEngineView>
#include <QKeyEvent>
QStringList CustomWebPage::chooseFiles(FileSelectionMode mode,
                                       const QStringList &oldFiles,
                                       const QStringList &acceptedMimeTypes)
{
#ifndef Q_OS_WIN
    Q_UNUSED(oldFiles);
    QString caption;
    QString filter;
    QFileDialog::FileMode fileMode=QFileDialog::ExistingFile;
    QFileDialog::AcceptMode acceptMode=QFileDialog::AcceptOpen;
    switch(mode){
    case FileSelectOpen:
        caption=tr("Select File");
        fileMode=QFileDialog::ExistingFile;
        break;
    case FileSelectOpenMultiple:
        caption=tr("Select Multiple Files");
        fileMode=QFileDialog::ExistingFiles;
        break;
    case FileSelectUploadFolder:
        caption=tr("Select Folder");
        fileMode=QFileDialog::Directory;
        break;
    case FileSelectSave:
        caption=tr("Save File");
        fileMode=QFileDialog::AnyFile;
        acceptMode=QFileDialog::AcceptSave;
        break;
    }
    if(!acceptedMimeTypes.isEmpty()){
        QMimeDatabase db;
        QStringList filters;
        for(const auto& mime: acceptedMimeTypes){
            auto mt=db.mimeTypeForName(mime);
            if(mt.isValid()){
                filters<<mt.globPatterns().join(' ');
            }
        }
        if(!filters.isEmpty()){
            filter=tr("Supported Files")+" ("+filters.join(" ")+")";
        }
    }
    QWidget *parentWidget=qobject_cast<QWidget *>(this->parent());
    QFileDialog dlg(parentWidget, caption);
    dlg.setFileMode(fileMode);
    dlg.setAcceptMode(acceptMode);
    if(!filter.isEmpty()){
        dlg.setNameFilter(filter);
    }
    dlg.setOption(QFileDialog::DontUseNativeDialog, true);
    dlg.setWindowFlags(dlg.windowFlags()|Qt::WindowStaysOnTopHint);
    QStringList result;
    if(dlg.exec()==QDialog::Accepted){
        result=dlg.selectedFiles();
    }
    return result;
#else
    return QWebEnginePage::chooseFiles(mode,oldFiles,acceptedMimeTypes);
#endif
}
bool CustomWebPage::event(QEvent *e)
{
    if (e->type() == QEvent::ShortcutOverride) {
        auto *keyEvent = static_cast<QKeyEvent*>(e);
        if (keyEvent->key() == Qt::Key_F12) {
            emit devToolsRequested();
            return true;
        }
    }
    return QWebEnginePage::event(e);
}
