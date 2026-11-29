#include "Util.hpp"
#include <QCollator>
#include "SvgLoader.hpp"
#include <QMimeData>
#include <QDirIterator>
#include <QClipboard>
#include <QApplication>
#include <QUrl>
#include "ICustomResourceManager.hpp"
bool ComapreNaturalString::operator<(const ComapreNaturalString& other)const
{
    QCollator collator;
    collator.setNumericMode(true);
    return collator.compare(_str,other._str)<0;
}
QIcon FileIconProvider::icon(const QFileInfo &info) const
{
    if(!QFileInfo(info.filePath()).isDir()){
        auto sf=info.suffix();
        if(sf.compare("flow",Qt::CaseInsensitive)==0 ||
            sf.compare("floc",Qt::CaseInsensitive)==0){
            QIcon myIcon(SVGLoader::getPixmapSystem(":/res/svg/mv.svg"));
            return myIcon;
        }else if(sf.compare("jpg",Qt::CaseInsensitive)==0||
                 sf.compare("jpeg",Qt::CaseInsensitive)==0||
                   sf.compare("png",Qt::CaseInsensitive)==0||
                   sf.compare("bmp",Qt::CaseInsensitive)==0||
                   sf.compare("tif",Qt::CaseInsensitive)==0||
                   sf.compare("tiff",Qt::CaseInsensitive)==0){
            QIcon myIcon(SVGLoader::getPixmapSystem(":/res/svg/image_circle.svg"));
            return myIcon;
        }
    }
    return QFileIconProvider::icon(info);
};
QSet<QString> FileManagerOperator::findMatchingPaths(const QString& currentPath,
                                                     const QString &searchText)
{
    QSet<QString> result;
    QDirIterator it(currentPath,
                    QStringList()<<"*"+searchText+"*",
                    QDir::AllEntries | QDir::NoDotAndDotDot,
                    QDirIterator::Subdirectories);
    while(it.hasNext()){
        QString filePath=it.next();
        if(QFileInfo(filePath).fileName().contains(searchText,Qt::CaseInsensitive)){
            result.insert(filePath);
        }
    }
    return result;
}
bool FileManagerOperator::hasVisibleChildren(QFileSystemModel* fileModel,
                                        QTreeView* treeView,
                                        const QModelIndex& parent)
{
    auto rowCount=fileModel->rowCount(parent);
    for(qint32 row=0;row<rowCount;++row){
        if(!treeView->isRowHidden(row,parent))
            return true;
        QModelIndex index=fileModel->index(row,0,parent);
        if(fileModel->isDir(index)){
            if(hasVisibleChildren(fileModel,treeView,index))
                return true;
        }
    }
    return false;
}
void FileManagerOperator::setVisibilityByPaths(QFileSystemModel* fileModel,
                                               QTreeView* treeView,
                                               const QModelIndex &parent,
                                               const QSet<QString> &visiblePaths)
{
    auto rowCount=fileModel->rowCount(parent);
    QSet<QString> childVisiblePaths;
    for(qint32 row=0;row<rowCount;++row){
        QModelIndex index=fileModel->index(row,0,parent);
        QString filePath=fileModel->filePath(index);
        if(fileModel->isDir(index)){
            setVisibilityByPaths(fileModel,treeView,index,visiblePaths);
            if (hasVisibleChildren(fileModel,treeView,index))
                childVisiblePaths.insert(filePath);
        }
    }
    for(qint32 row=0;row<rowCount;++row){
        QModelIndex index=fileModel->index(row,0,parent);
        QString filePath=fileModel->filePath(index);
        bool shouldBeVisible=visiblePaths.contains(filePath)||childVisiblePaths.contains(filePath);
        treeView->setRowHidden(row,parent,!shouldBeVisible);
        if(shouldBeVisible&& parent.isValid())
            treeView->expand(parent);
    }
}
void FileManagerOperator::setVisibilityAll(QFileSystemModel* fileModel,
                                           QTreeView* treeView,
                                           const QModelIndex &parent,
                                           bool show)
{
    auto rowCount=fileModel->rowCount(parent);
    for(qint32 row=0;row<rowCount;++row){
        QModelIndex index=fileModel->index(row,0,parent);
        treeView->setRowHidden(row,parent,!show);
        if(show&&fileModel->isDir(index)){
            setVisibilityAll(fileModel,treeView,index,show);
        }
    }
}
bool FileManagerOperator::copyFile(const QString &source,const QString &target)
{
    if(!QFile::exists(source))
        return false;
    return QFile::copy(source,target);
}
bool FileManagerOperator::copyDirectory(const QString &source,
                                        const QString &target)
{
    QDir sourceDir(source);
    if(!sourceDir.exists())
        return false;
    QDir targetDir;
    if(!targetDir.mkpath(target))
        return false;
    QFileInfoList fileList=sourceDir.entryInfoList(QDir::Files|QDir::Dirs|QDir::NoDotAndDotDot);
    for(const QFileInfo &fileInfo:std::as_const(fileList)){
        QString sourceFilePath=fileInfo.absoluteFilePath();
        QString targetFilePath=target+QDir::separator()+fileInfo.fileName();
        if(fileInfo.isDir()){
            if(!copyDirectory(sourceFilePath, targetFilePath))
                return false;
        }else{
            if(!copyFile(sourceFilePath,targetFilePath))
                return false;
        }
    }
    return true;
}
bool FileManagerOperator::performFileOperation(const QString &sourcePath,
                                               const QString &targetPath,
                                               bool isMove)
{
    QFileInfo sourceInfo(sourcePath);
    if(sourceInfo.isDir()){
        if(isMove){
            QDir sourceDir(sourcePath);
            return sourceDir.rename(sourcePath,targetPath);
        }
        return copyDirectory(sourcePath,targetPath);
    }
    if(isMove){
        QFile file(sourcePath);
        return file.rename(targetPath);
    }
    return copyFile(sourcePath,targetPath);
}
void FileManagerOperator::setClipboardData(const QStringList &files,
                                           bool isCut)
{
    QMimeData *mimeData=new QMimeData;
    QList<QUrl> urls;
    for(const QString &filePath:files){
        urls.append(QUrl::fromLocalFile(filePath));
    }
    mimeData->setUrls(urls);
    QString operationStr=isCut?"cut":"copy";
    mimeData->setData("application/x-qfileoperation",operationStr.toUtf8());
    mimeData->setData("application/x-filemanager-app", "MVisionFlowSystem");
    QString textData;
    for(const QString &filePath:files){
        textData+=QDir::toNativeSeparators(filePath)+"\n";
    }
    mimeData->setText(textData);
    qApp->clipboard()->setMimeData(mimeData);
}
QString FileManagerOperator::getClipboardOperation(QStringList &files)
{
    const QMimeData *mimeData=qApp->clipboard()->mimeData();
    if(!mimeData)
        return "";
    if(mimeData->hasUrls()){
        QList<QUrl> urls=mimeData->urls();
        for(const QUrl &url:std::as_const(urls)){
            if(url.isLocalFile()){
                files.append(url.toLocalFile());
            }
        }
    }
    if(files.isEmpty()&&mimeData->hasText()) {
        QString text=mimeData->text();
        QStringList lines=text.split('\n',Qt::SkipEmptyParts);
        for(const QString &line:std::as_const(lines)){
            if(QFileInfo::exists(line)){
                files.append(line);
            }
        }
    }
    if(files.isEmpty())
        return "";
    if(mimeData->hasFormat("application/x-qfileoperation")){
        QByteArray operationData=mimeData->data("application/x-qfileoperation");
        return QString::fromUtf8(operationData);
    }
    return "copy";
}
void TreeWidgetOperator::removeAllChildren(QTreeWidgetItem* parentItem)
{
    if(!parentItem)
        return;
    QList<QTreeWidgetItem*> children=parentItem->takeChildren();
    qDeleteAll(children);
}
void TreeWidgetOperator::removeChildItemsByName(QTreeWidgetItem* parentItem,const QString& name)
{
    for(qint32 i=parentItem->childCount()-1;i>=0;--i){
        QTreeWidgetItem* child=parentItem->child(i);
        if(child->text(0)==name){
            child->takeChildren();
            QTreeWidgetItem* removed=parentItem->takeChild(i);
            delete removed;
        }
    }
}
QString
PathCombine::
pathAppend(const QString& path1,const QString& path2)
{
    return QDir::cleanPath(path1+QDir::separator()+path2);
}
void
PathCombine::
ensureDirExist(const QString& fullPath)
{
    QDir dir(fullPath);
    if(dir.exists())
        return;
    dir.mkpath(fullPath);
}
QString
PathCombine::genSaveDirPath(bool isResult,
                            const QDate& date,
                            const QTime& time,
                            const QString& dateFormat,
                            const QList<QString>& prefix,
                            const QList<QString>& handoverTime,
                            const QString& savePath)
{
    QString dateDir;
    if (isTextValid(dateFormat))
        dateDir=date.toString(dateFormat);
    else
        dateDir=date.toString("yyyy_MM_dd");
    QString head;
    if(prefix.size()==handoverTime.size()&&prefix.size()>1){
        const qint32 size=prefix.size();
        QVector<qint32> start(size);
        QVector<qint32> end(size);
        for(qint32 i=0;i<size;++i){
            auto t=QTime::fromString(handoverTime[i],"HH:mm:ss");
            if(!t.isValid()){
                start[i]=0;
            }else{
                start[i]=t.msecsSinceStartOfDay();
            }
            auto next=(i+1)%size;
            auto tNext=QTime::fromString(handoverTime[next],"HH:mm:ss");
            if(!tNext.isValid()){
                end[i]=0;
            }else{
                end[i]=tNext.msecsSinceStartOfDay();
            }
        }
        auto curTime=time.msecsSinceStartOfDay();
        for(qint32 i=0;i<size;++i){
            auto s=start[i];
            auto e=end[i];
            if(s==e)
                continue;
            bool found=false;
            if(s<e)
                found=(curTime>=s&&curTime<e);
            else
                found=(curTime>=s||curTime<e);
            if(found){
                head=prefix[i];
                break;
            }
        }
    }
    if(head.isEmpty()){
        qWarning()<<"No matching shift found for time:"<<time.toString("HH:mm:ss");
        head="Unknown";
    }
    auto r=ICustomResourceManager::instance();
    auto pdtType=r->curPdtName();
    auto pdtPath=pathAppend(savePath,pdtType);
    auto datePath=pathAppend(pdtPath,dateDir+head);
    auto resultPath=pathAppend(datePath,isResult?"OK":"NG");
    QDir dir(resultPath);
    if(!dir.exists())
        dir.mkpath(resultPath);
    return resultPath;
}
QStringList
PathCombine::
genSavePaths(bool isResult,
             const QStringList& pdtNames,
             const QString&dateFormat,
             const QList<QString>& prefix,
             const QList<QString>& handoverTime,
             const QString& savePath,
             const QString& suffix)
{
    auto time=QTime::currentTime();
    auto resultPath=genSaveDirPath(isResult,
                                     QDate::currentDate(),
                                     time,
                                     dateFormat,
                                     prefix,
                                     handoverTime,
                                     savePath);
    QStringList fileNames;
    for(const auto& pdtName:pdtNames){
        QString fn;
        if(!pdtName.isEmpty()&&isTextValid(pdtName))
            fn+=pdtName;
        fn+=time.toString("HH_mm_ss_zzz");
        fileNames.append(pathAppend(resultPath,fn+suffix));
    }
    return fileNames;
}
QString
PathCombine::
genSavePath(bool isResult,const QDate& date,const QTime& time,const QString& pdtName,const QString&dateFormat,
            const QList<QString>& prefix,const QList<QString>& handoverTime,
            const QString& savePath,const QString& suffix)
{
    auto resultPath=genSaveDirPath(isResult,
                                     date,
                                     time,
                                     dateFormat,
                                     prefix,
                                     handoverTime,
                                     savePath);
    QString fileName;
    if(!pdtName.isEmpty()&&isTextValid(pdtName))
        fileName+=pdtName;
    fileName+=time.toString("HH_mm_ss_zzz");
    return pathAppend(resultPath,fileName+suffix);
}
QString
PathCombine::
genSavePath(bool isResult,const QString& pdtName,const QString&dateFormat,const QList<QString>& prefix,
                const QList<QString>& handoverTime,const QString& savePath,const QString& suffix)
{
    return genSavePath(isResult,QDate::currentDate(),QTime::currentTime(),pdtName,
                       dateFormat,prefix,handoverTime,savePath,suffix);
}
QString
PathCombine::
getDefaultPath(const QString& path)
{
    QString dp;
#ifdef Q_OS_WIN
    dp="D:\\MVision";
#else
    dp="/home/MVision";
#endif
    if(path.isEmpty())
        return dp;
    return pathAppend(dp,path);
}
bool
PathCombine::
isTextValid(const QString& value)
{
    return value!="__null__"&&!value.isNull()&&!value.isEmpty();
}
QVariant VariantConverter::realListToVariant(const QList<qreal>& t)
{
    QVariantList vals;
    for(const auto& v:t){
        vals.append(v);
    }
    return vals;
}
QVariantList VariantConverter::realListToVariantList(const QList<qreal>& t)
{
    QVariantList vals;
    for(const auto& v:t){
        vals.append(v);
    }
    return vals;
}
QList<qreal> VariantConverter::realListFromVariant(const QVariant& t)
{
    QList<qreal> qlist;
    auto type=t.typeId();
    if(type==QMetaType::Int)
        qlist.append(t.toInt());
    else if(type==QMetaType::UInt)
        qlist.append(t.toUInt());
    else if(type==QMetaType::Double)
        qlist.append(t.toDouble());
    else if(type==QMetaType::LongLong)
        qlist.append(t.toLongLong());
    else if(type==QMetaType::ULongLong)
        qlist.append(t.toULongLong());
    if(type!=QMetaType::QVariantList&&type!=QMetaType::QStringList)
        return qlist;
    auto list=t.toList();
    if(list.empty())
        return qlist;
    for(const auto& v:std::as_const(list)){
        qlist.append(v.toReal());
    }
    return qlist;
}
QVariant VariantConverter::stringListToVariant(const QStringList& t)
{
    return t;
}
QStringList VariantConverter::stringListFromVariant(const QVariant& t)
{
    QStringList  qlist;
    auto type=t.typeId();
    if(type==QMetaType::QStringList)
        return t.toStringList();
    if(type==QMetaType::QString){
        qlist.append(t.toString());
        return qlist;
    }
    if(type!=QMetaType::QVariantList)
        return qlist;
    auto list=t.toList();
    if(list.empty())
        return qlist;
    for(const auto& v:std::as_const(list)){
        qlist.append(v.toString());
    }
    return qlist;
}
QVariant VariantConverter::colorListToVariant(const QList<QColor>& t)
{
    QStringList qlist;
    for(const auto& v:t){
        qlist.append(v.name(QColor::HexArgb));
    }
    return qlist;
}
QList<QColor> VariantConverter::colorListFromVariant(const QVariant& t)
{
    QList<QColor> qlist;
    auto type=t.typeId();
    if(type==QMetaType::QString){
        qlist.append(QColor(t.toString()));
        return qlist;
    }
    if(type!=QMetaType::QVariantList&&type!=QMetaType::QStringList)
        return qlist;
    auto list=t.toList();
    if(list.empty())
        return qlist;
    for(const auto& v:std::as_const(list)){
        qlist.append(QColor(v.toString()));
    }
    return qlist;
}
