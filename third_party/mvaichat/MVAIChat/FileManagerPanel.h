#ifndef FILEMANAGERPANEL_H
#define FILEMANAGERPANEL_H

#include <QWidget>
#include <QStringList>
#include <QMap>
#include <QList>
#include <QSet>
#include <QModelIndex>
#include <QJsonArray>
#include "MVAIChat_global.h"

class QTreeView;
class QListView;
class QAbstractItemView;
class QAbstractItemModel;
class QFileSystemModel;
class QStandardItemModel;
class QStandardItem;
class FileTreeFilter;
class QPushButton;
class QMenu;
class GitManager;
class QStyledItemDelegate;
class SshProjectManager;

class MVAICHAT_EXPORT FileManagerPanel : public QWidget
{
    Q_OBJECT
public:
    /// deferInitialRoot=true：不在构造里建默认根（~/Desktop）。给"构造完立刻就会
    /// setRootPath(工程目录)"的宿主用——那两个根各自都要走一次 Windows shell 建节点
    /// （09-28 启动实测 setRootPath 单次 3.67s，栈在 SHCreateItemFromParsingName），
    /// 先建再换等于白付一次。
    explicit FileManagerPanel(QWidget* parent = nullptr, bool deferInitialRoot = false);

    void setRootPath(const QString& path);
    QString rootPath() const;
    void setDarkTheme(bool dark);
    void setProjectDir(const QString& dir);
    void setGitManager(GitManager* gm);
    // 语言切换时刷新工具栏按钮 tooltip（Qt 的 LanguageChange 只覆盖 .ui 控件）
    void retranslateUi();
    // 主题切换时刷新右键菜单 QAction 图标（refreshIcons 只处理 QAbstractButton）
    void refreshMenuIcons();

    // ── 远程（SSH）工程模式 ──
    // QFileSystemModel 只认本机磁盘：喂它一个 POSIX 路径会被解析成 "<盘符>:\home\...",
    // 列出来的是本机目录（或空），而界面看起来一切正常 —— 那比报错更糟。所以远程工程
    // 改用独立的 QStandardItemModel，子项在展开时通过 SshProjectManager 异步拉取。
    void setSshManager(SshProjectManager* m);
    bool isRemoteMode() const { return _remoteMode; }
    // 切到远程模式并把工程根目录展开出来（子项异步拉取，先出"加载中"占位）。
    void setRemoteProject(const QString& projectUri, const QString& rootPath);
    // 切回本地模式（rootPath 为空则保持当前本地根不动）。
    void clearRemoteProject(const QString& localRoot = QString());

Q_SIGNALS:
    void fileOpenRequested(const QString& filePath);
    void fileReferenceRequested(const QString& filePath);
    void directoryChanged(const QString& path);

public Q_SLOTS:
    void refreshGitStatus();

private:
    void navigateToPath(const QString& path);
    QPushButton* mkTBtn(const QString& svg, const QString& tip);
    QAbstractItemView* currentView() const;

    // ── 双模型适配层 ──
    // 本地用 QFileSystemModel、远程用 QStandardItemModel，两者没有共同基类可用来取
    // "这一行的路径 / 它是不是目录"。所有这类读取都必须走下面两个函数，否则远程模式下
    // 直接调 _model->filePath() 拿到的是另一个模型的数据（或空串）。
    QAbstractItemModel* viewModel() const;
    QString pathOf(const QModelIndex& idx) const;
    bool isDirOf(const QModelIndex& idx) const;
    void attachModelsToViews();

    // ── 远程模式 ──
    void expandRemoteIndex(const QModelIndex& idx);
    void loadRemoteChildren(const QString& path);
    void fillRemoteChildren(const QString& path, const QJsonArray& entries, const QString& error);
    void refreshRemoteTree();
    void applyRemoteToolbarState();
    // 按对端路径在模型里找条目：异步回调回来时原来的 QModelIndex 可能已经失效
    // （期间树被重建/切了工程），所以回调一律按路径重新定位，绝不缓存索引。
    QStandardItem* remoteItemForPath(const QString& path) const;

    QTreeView* _tree{nullptr};
    QListView* _list{nullptr};
    QFileSystemModel* _model{nullptr};
    FileTreeFilter* _filter{nullptr};
    QPushButton* _viewToggleBtn{nullptr};
    QList<QPushButton*> _toolbarBtns; // 生成后按顺序存储，供 retranslateUi 刷新 tooltip
    QMenu* _fileMenu{nullptr};        // 文件树右键菜单（重译文本/刷新图标）
    QStringList _menuSvgPaths;        // 右键菜单动作对应的 svg（与 _fileMenu->actions() 非分隔线顺序一致）
    bool _listMode{false};
    QString _projectDir;

    // ── 远程工程状态 ──
    QStandardItemModel* _remoteModel{nullptr};
    SshProjectManager* _ssh{nullptr};
    QMenu* _remoteMenu{nullptr};      // 远程模式专用右键菜单（只读，本地写操作一概不出现在这里）
    QStringList _remoteMenuSvgPaths;
    QString _remoteUri;               // 当前远程工程身份（ssh://user@host:port/path）
    QString _remoteRoot;              // 工程根目录（对端路径）
    bool _remoteMode{false};
    // 正在请求中的目录路径：展开/刷新可能重复触发，去重避免同一目录并发打多次 SFTP
    QSet<QString> _remoteLoading;

    QStringList _clipFiles;
    bool _clipIsCut{false};

    GitManager* _gitManager{nullptr};
    QMap<QString, QString> _gitStatusMap;
    QStyledItemDelegate* _gitDelegate{nullptr};
};

#endif // FILEMANAGERPANEL_H
