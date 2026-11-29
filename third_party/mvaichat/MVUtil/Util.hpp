#ifndef UTIL_HPP
#define UTIL_HPP
#include <QFileIconProvider>
#include <QFileSystemModel>
#include <QTreeView>
#include <QTreeWidgetItem>
#include "MVUtilGlobal.hpp"
class MVUTIL_EXPORT ComapreNaturalString
{
private:
    QString _str;
public:
    explicit ComapreNaturalString(const QString &str_):_str(str_) {}
    bool operator<(const ComapreNaturalString& other)const;
};
class MVUTIL_EXPORT FileIconProvider:public QFileIconProvider
{
public:
    FileIconProvider()=default;
    QIcon icon(const QFileInfo &info) const override;
};
class AutoResetFlag{
    bool& _flag;
public:
    AutoResetFlag(bool& flag):_flag(flag) {_flag=true;}
    ~AutoResetFlag(){_flag=false;}
};
class MVUTIL_EXPORT FileManagerOperator
{
public:
    static QSet<QString> findMatchingPaths(const QString& currentPath,
                                           const QString &searchText);
    static bool hasVisibleChildren(QFileSystemModel* fileModel,
                                   QTreeView* treeView,
                                   const QModelIndex& parent);
    static void setVisibilityByPaths(QFileSystemModel* fileModel,
                                     QTreeView* treeView,
                                     const QModelIndex &parent,
                                     const QSet<QString> &visiblePaths);
    static void setVisibilityAll(QFileSystemModel* fileModel,
                                 QTreeView* treeView,
                                 const QModelIndex &parent,
                                 bool show);
    static bool copyFile(const QString &source,
                         const QString &target);
    static bool copyDirectory(const QString &source,
                              const QString &target);
    static bool performFileOperation(const QString &sourcePath,
                                     const QString &targetPath,
                                     bool isMove);
    static void setClipboardData(const QStringList &files,
                                 bool isCut);
    static QString getClipboardOperation(QStringList &files);
};
class MVUTIL_EXPORT VariantConverter
{
public:
    static QVariant realListToVariant(const QList<qreal>& t);
    static QVariantList realListToVariantList(const QList<qreal>& t);
    static QList<qreal> realListFromVariant(const QVariant& t);
    static QVariant stringListToVariant(const QStringList& t);
    static QStringList stringListFromVariant(const QVariant& t);
    static QVariant colorListToVariant(const QList<QColor>& t);
    static QList<QColor> colorListFromVariant(const QVariant& t);
};

class MVUTIL_EXPORT TreeWidgetOperator
{
public:
    static void removeAllChildren(QTreeWidgetItem* parentItem);
    static void removeChildItemsByName(QTreeWidgetItem* parentItem,const QString& name);
};
class MVUTIL_EXPORT PathCombine
{
public:
    static bool
    isTextValid(const QString& txt);
    static QString
    pathAppend(const QString& path1,const QString& path2);
    static void
    ensureDirExist(const QString& fullPath);
    static QString
    genSaveDirPath(bool isResult,
                   const QDate& date,
                   const QTime& time,
                   const QString&dateFormat,
                   const QList<QString>& prefix,
                   const QList<QString>& handoverTime,
                   const QString& savePath);
    static QString
    genSavePath(bool isResult,
                const QString& pdtName,
                const QString&dateFormat,
                const QList<QString>& prefix,
                const QList<QString>& handoverTime,
                const QString& savePath,
                const QString& suffix);
    static QString
    genSavePath(bool isResult,
                const QDate& date,
                const QTime& time,
                const QString& pdtName,
                const QString&dateFormat,
                const QList<QString>& prefix,
                const QList<QString>& handoverTime,
                const QString& savePath,
                const QString& suffix);

    static QStringList
    genSavePaths(bool isResult,
                 const QStringList& pdtName,
                 const QString&dateFormat,
                 const QList<QString>& prefix,
                 const QList<QString>& handoverTime,
                 const QString& savePath,
                 const QString& suffix);
    static QString getDefaultPath(const QString& path=QString());
};

#endif // UTIL_HPP
