#include "FileManagerPanel.h"
#include "FileTreeFilter.h"
#include "GitManager.h"
#include "WorkspaceFileOps.h"   // shared with WorkspaceBridge: one implementation, two panels
#include "Remote/SshProjectManager.h"
#include "CustomWebView.h"   // kRemoteDropMime / kRemoteDropPrefix: drop payload contract
#include "SvgLoader.hpp"
#include "mdialog.h"
#include "MVMessageBox.h"
#include "inputtextdialog.h"
#include <QTreeView>
#include <QListView>
#include <QAbstractItemView>
#include <QFont>
#include <QFileSystemModel>
#include <QStandardItemModel>
#include <QStandardItem>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QPushButton>
#include <QApplication>
#include <QClipboard>
#include <QMenu>
#include <QHeaderView>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QFileIconProvider>
#include <QHash>
#include <QStyledItemDelegate>
#include <QPainter>
#include <QStyle>
#include <QJsonObject>
#include <QJsonArray>
#include <QSet>
#include <QTimer>
#include <QFuture>
#include <algorithm>

// ── 远程树条目的自定义 role ──
// 远程模式用的是 QStandardItemModel，条目上的"对端路径 / 是不是目录 / 子项是否已列出"
// 只能挂在 item 的 data 里。集中在这里定义，避免各处硬编码 Qt::UserRole+n 而错位。
namespace {
constexpr int kRemotePathRole       = Qt::UserRole;      // 对端绝对路径（POSIX）
constexpr int kRemoteIsDirRole      = Qt::UserRole + 1;  // bool：是否目录
constexpr int kRemoteLoadedRole     = Qt::UserRole + 2;  // bool：目录的子项是否已列出
constexpr int kRemotePlaceholderRole= Qt::UserRole + 3;  // bool：这一行是"加载中"占位

// 对端路径拼接：远程一律 POSIX，不能用 QDir（在 Windows 上会把 / 当成本地盘符下的路径）。
QString joinRemotePath(const QString& dir, const QString& name)
{
    if (dir.isEmpty()) return name;
    return dir.endsWith(QLatin1Char('/')) ? dir + name : dir + QLatin1Char('/') + name;
}

// 对端路径取末级名字。QFileInfo 在 Windows 上会把 "/home/dev/app" 解析到当前盘符下，
// 虽然 fileName() 结果碰巧也是 "app"，但这种"碰巧对"不该当作契约，索性自己切。
QString remoteBaseName(const QString& path)
{
    QString s = path;
    while (s.size() > 1 && s.endsWith(QLatin1Char('/'))) s.chop(1);
    const int i = s.lastIndexOf(QLatin1Char('/'));
    return i >= 0 ? s.mid(i + 1) : s;
}

// 远程条目图标：目录与文件走 QFileIconProvider 的**枚举**重载（对不存在的路径也稳定），
// 与本地树 FastFileIconProvider 对目录的处理取自同一来源，两边视觉一致。
QIcon remoteEntryIcon(bool isDir)
{
    static QFileIconProvider provider;
    return provider.icon(isDir ? QFileIconProvider::Folder : QFileIconProvider::File);
}

// 占位子项：目录必须有一个子行，否则 QTreeView 连展开箭头都不画，用户根本点不开，
// 懒加载也就永远不会被触发。真正的内容由 listDir 回调替换掉它。
void appendRemotePlaceholder(QStandardItem* parent)
{
    auto* ph = new QStandardItem(QCoreApplication::translate("FileManagerPanel", "Loading..."));
    ph->setEditable(false);
    ph->setEnabled(false);
    ph->setData(true, kRemotePlaceholderRole);
    parent->appendRow(ph);
}
// The remote rows cannot rely on QStandardItemModel's own drag payload: it only puts the
// item's display text (the bare file name, with no directory) into text/plain, so a drop
// would insert a name that resolves nowhere on either machine. Publish the far-side
// absolute path instead, under the format CustomWebView::dropEvent() recognizes
// (kRemoteDropMime, see CustomWebView.h) — that handler passes it through untouched.
class RemoteTreeItemModel : public QStandardItemModel
{
public:
    explicit RemoteTreeItemModel(QObject* parent = nullptr) : QStandardItemModel(parent) {}

    // Only rows that actually carry a far-side path may be dragged; placeholder and
    // error rows must not be (their mimeData() would be empty and the drag would just
    // abort after the user let go of the mouse button).
    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        Qt::ItemFlags f = QStandardItemModel::flags(index);
        return index.data(kRemotePathRole).toString().isEmpty()
                   ? (f & ~Qt::ItemIsDragEnabled)
                   : (f | Qt::ItemIsDragEnabled);
    }

    QMimeData* mimeData(const QModelIndexList& indexes) const override
    {
        // One chip per drop, exactly like the local file tree (which carries urls().first()):
        // the payload is a single far-side path. Carrying the whole selection would make the
        // outcome depend on which layer handles the drop — the C++ handler could insert one
        // chip per path, while the web page's own drop handler would receive the paths as one
        // newline-joined blob and build a single garbled reference out of it.
        QString path;
        for (const QModelIndex& idx : indexes) {
            if (idx.column() != 0) continue;   // single-column model; guards future columns
            path = idx.data(kRemotePathRole).toString();
            if (!path.isEmpty()) break;
        }
        if (path.isEmpty()) return nullptr;
        auto* md = new QMimeData;
        // text/plain keeps the value usable when a row is dragged into another program.
        md->setText(path);
        md->setData(QLatin1String(kRemoteDropMime), path.toUtf8());
        return md;
    }
};
}  // namespace

// ── Git 状态颜色委托 ──
class GitStatusDelegate : public QStyledItemDelegate {
public:
    QMap<QString, QString>* statusMap;
    QString gitRootLower;  // 仓库根目录（小写），父路径检查不超出此目录

    explicit GitStatusDelegate(QObject* parent = nullptr)
        : QStyledItemDelegate(parent), statusMap(nullptr) {}

    // 已解析状态缓存：key = 模型原始 filePath，value = 状态（含 "ignored" 和否定结论空串）。
    // paint() 在滚动/重绘时对每个可见行逐帧调用，若每次现算 QDir::cleanPath + toLower +
    // QMap 查找 + isUnderIgnoredDir 祖先遍历，约 25~30 行/帧全部重复执行。
    // statusMap 内容只在 refreshGitStatus 重建且真正变化时才需失效，见 clearStatusCache 的
    // 两个调用点（setGitManager / refreshGitStatus）。
    mutable QHash<QString, QString> statusCache;
    void clearStatusCache() const { statusCache.clear(); }

    static bool isUnderIgnoredDir(const QString& filePath, const QMap<QString, QString>& sm,
                                   const QString& gitRootLc) {
        if (filePath.isEmpty() || gitRootLc.isEmpty()) return false;
        QString p = filePath.toLower();
        while (p.endsWith(QLatin1Char('/')))
            p.chop(1);
        // 不能超出 git 仓库根目录（且不是同名字前缀匹配，如 newapp8 不要误匹配 newapp8extra）
        if (p != gitRootLc && !p.startsWith(gitRootLc + QLatin1Char('/'))) return false;
        if (sm.value(p) == QStringLiteral("ignored")) return true;
        int idx;
        while ((idx = p.lastIndexOf(QLatin1Char('/'))) > 0) {
            p = p.left(idx);
            if (p == gitRootLc) break;  // 到仓库根了，不再往上
            if (sm.value(p) == QStringLiteral("ignored")) return true;
        }
        return false;
    }

    // 获取忽略路径对应的 statusMap key（统一 / 分隔符 + 小写）
    static QString ignoreKey(const QString& filePath) {
        return QDir::cleanPath(filePath).toLower();
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        QStyleOptionViewItem opt = option;
        initStyleOption(&opt, index);

        if (statusMap && index.column() == 0) {
            auto* model = qobject_cast<const QFileSystemModel*>(index.model());
            if (model) {
                const QString filePath = model->filePath(index);
                QString status;
                auto it = statusCache.constFind(filePath);
                if (it != statusCache.constEnd()) {
                    status = it.value();
                } else {
                    status = statusMap->value(ignoreKey(filePath));
                    if (status.isEmpty())
                        status = isUnderIgnoredDir(filePath, *statusMap, gitRootLower)
                                 ? QStringLiteral("ignored") : QString();
                    statusCache.insert(filePath, status);
                }
                if (!status.isEmpty()) {
                    if (status == QStringLiteral("ignored"))
                        opt.palette.setColor(QPalette::Text, QColor(140, 140, 140));
                    else if (status == QStringLiteral("added") || status == QStringLiteral("untracked"))
                        opt.palette.setColor(QPalette::Text, QColor(76, 175, 80));
                    else if (status == QStringLiteral("modified"))
                        opt.palette.setColor(QPalette::Text, QColor(230, 138, 46));
                    else if (status == QStringLiteral("deleted"))
                        opt.palette.setColor(QPalette::Text, QColor(239, 68, 68));
                    else if (status == QStringLiteral("renamed"))
                        opt.palette.setColor(QPalette::Text, QColor(100, 149, 237));
                }
            }
        }

        // ── 自绘文本：绕开 QCommonStyle 绘制期逐行 QTextLayout 量字 ──
        // drawRow → CE_ItemViewItem → viewItemLayout → viewItemSize 会对每个可见行
        // 用一次性 QTextLayout 量字 2~3 遍（不走字形缓存），一次全树重绘实测 300~700ms；
        // setUniformRowHeights 只砍了布局阶段，绘制阶段仍在量字。
        // ⚠️ 不能走 QStyledItemDelegate::paint：它内部会重新 initStyleOption() 从 model
        // 恢复 opt.text，清空无效，style 仍会画一遍文本 + 我们 drawText 再画一遍 →
        // 双重重影（截图实锤）。改为直接 style->drawControl，用 "已清空文本" 的 opt
        // 画背景/选中/图标/焦点（不碰文本），文本仅由 drawText 画一次。
        const QString text = opt.text;
        opt.text.clear();
        const QWidget* wid = opt.widget;
        QStyle* st = wid ? wid->style() : QApplication::style();
        st->drawControl(QStyle::CE_ItemViewItem, &opt, painter, wid);
        if (text.isEmpty())
            return;

        const bool sel = opt.state & QStyle::State_Selected;
        QRect textRect = st->subElementRect(QStyle::SE_ItemViewItemText, &opt, wid);
        if (textRect.isNull()) {  // 兜底：按图标占位推算文本矩形
            textRect = opt.rect;
            if (!opt.icon.isNull()) {
                const int iconExtent = opt.icon.actualSize(opt.rect.size(),
                    opt.state & QStyle::State_Enabled ? QIcon::Normal : QIcon::Disabled,
                    sel ? QIcon::On : QIcon::Off).width();
                if (iconExtent > 0)
                    textRect.adjust(iconExtent + 8, 0, 0, 0);
            }
        }
        painter->save();
        // 必须显式 setFont(opt.font)：drawText 不 set 会用 QPainter 默认字体，导致
        // 字体族回退（09-07 曾踩：自绘掉回雅黑，style 路径是 Segoe UI）。
        painter->setFont(opt.font);
        painter->setPen(sel ? opt.palette.color(QPalette::HighlightedText)
                            : opt.palette.color(QPalette::Text));
        painter->drawText(textRect, Qt::AlignVCenter | Qt::AlignLeft, text);
        painter->restore();
    }
};

// 文件树图标 provider：绕开 QFileIconProvider 默认实现的逐行图标请求——
// 其返回的 QAbstractFileIconEngine 在 paint 时会同步等后台图标线程（栈实锤：
// 文件树首绘每行 QWaitCondition::wait，累计数秒主线程卡顿）。
// 改为按类型键（后缀/目录）缓存"已光栅化"的 pixmap 图标：每种后缀首次仍走系统
// 关联图标（一次同步加载），之后全部命中缓存零等待；类型图标完整保留。
class FastFileIconProvider : public QFileIconProvider {
public:
    QIcon icon(const QFileInfo& info) const override
    {
        const QString key = info.isDir() ? QStringLiteral("<dir>")
                                         : info.suffix().toLower();
        auto it = _cache.constFind(key);
        if (it != _cache.constEnd())
            return it.value();
        // 目录用枚举版 Folder 图标（与原 QFileSystemModel 视觉一致）；文件走系统
        // 类型关联图标。统一光栅化 16px 帧（接近树 iconSize(18) 的原版小图标风格）。
        const QIcon real = info.isDir() ? QFileIconProvider::icon(QFileIconProvider::Folder)
                                        : QFileIconProvider::icon(info);
        const QIcon cached(real.pixmap(16, 16));
        _cache.insert(key, cached);
        return cached;
    }
    /// 必须一并覆写：基类 QFileIconProvider::type() 对**文件**走 QMimeDatabase，
    /// 首次调用会把整套 freedesktop mime 定义解析出来（09-28 启动实测 6.9s，栈：
    /// QMimeDatabase::allMimeTypes ← QAbstractFileIconProvider::type ←
    /// QFileInfoGatherer::getInfo，由 QFileSystemModel 在 GUI 线程同步触发，每次
    /// setRootPath 都再来一轮）。本树 setHeaderHidden(true)，Type 列根本不显示，
    /// 类型图标由上面的 icon() 按后缀给，所以这里给个廉价后缀串即可，彻底不碰 mime。
    QString type(const QFileInfo& info) const override
    {
        if (info.isDir())
            return QStringLiteral("Folder");
        const QString suffix = info.suffix();
        return suffix.isEmpty() ? QStringLiteral("File") : suffix.toUpper();
    }
private:
    mutable QHash<QString, QIcon> _cache;
};

FileManagerPanel::FileManagerPanel(QWidget* parent, bool deferInitialRoot)
    : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 2, 0, 2);
    lay->setSpacing(2);

    auto* fileToolBar = new QWidget();
    auto* ftbLay = new QHBoxLayout(fileToolBar);
    ftbLay->setContentsMargins(0, 0, 2, 0);
    ftbLay->setSpacing(2);

    auto* goUpBtn = mkTBtn(":/res/svg/up_circle.svg", tr("Go Up"));
    auto* goDownBtn = mkTBtn(":/res/svg/down_circle.svg", tr("Go Down"));
    auto* goHomeBtn = mkTBtn(":/res/svg/home2.svg", tr("Desktop"));
    auto* goRootBtn = mkTBtn(":/res/svg/folder_root.svg", tr("Root"));
    auto* goProjectDirBtn = mkTBtn(":/res/svg/folder_code.svg", tr("ProjectDir"));
    auto* addPromptBtn = mkTBtn(":/res/svg/add.svg", tr("Add path to prompt"));
    auto* copyPathBtn = mkTBtn(":/res/svg/copy.svg", tr("Copy path"));
    // 按序保存，供语言切换时刷新 tooltip
    _toolbarBtns = { goUpBtn, goDownBtn, goHomeBtn, goRootBtn,
                     goProjectDirBtn, addPromptBtn, copyPathBtn };

    _viewToggleBtn = new QPushButton(SVGLoader::getPixmapSystem(":/res/svg/list.svg"), QString());
    _viewToggleBtn->setProperty("svgPath", ":/res/svg/list.svg"); // 主题切换时按此重刷图标
    _viewToggleBtn->setFixedSize(20, 20);
    _viewToggleBtn->setCheckable(true);
    _viewToggleBtn->setToolTip(tr("Toggle Tree/List"));
    _viewToggleBtn->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:3px}"
                                  "QPushButton:hover{background:rgba(128,128,128,0.2)}"
                                  "QPushButton:checked{background:rgba(128,128,128,0.3)}");

    ftbLay->addWidget(goUpBtn);
    ftbLay->addWidget(goDownBtn);
    ftbLay->addWidget(goHomeBtn);
    ftbLay->addWidget(goRootBtn);
    ftbLay->addWidget(goProjectDirBtn);
    ftbLay->addStretch();
    ftbLay->addWidget(addPromptBtn);
    ftbLay->addWidget(copyPathBtn);
    ftbLay->addWidget(_viewToggleBtn);
    lay->addWidget(fileToolBar);

    _model = new QFileSystemModel(this);
    static FastFileIconProvider* s_fastIconProvider = nullptr;
    if (!s_fastIconProvider)
        s_fastIconProvider = new FastFileIconProvider;
    _model->setIconProvider(s_fastIconProvider);
    _tree = new QTreeView();
    _tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    _tree->setSelectionBehavior(QAbstractItemView::SelectRows);
    _tree->setDragEnabled(true);
    _tree->setDragDropMode(QAbstractItemView::DragOnly);
    _tree->setMinimumWidth(120);
    _tree->setMaximumWidth(600);
    _tree->setHeaderHidden(true);
    _tree->setIconSize(QSize(18, 18));
    // Expand/collapse animation drives ~15 full-viewport repaint passes per
    // expand; each pass repaints every visible row. Zero UX value in a file
    // panel — off.
    _tree->setAnimated(false);
    _tree->setTextElideMode(Qt::ElideNone);
    // With default (varying) row heights QCommonStyle re-measures and re-shapes
    // every visible row's text through a throwaway QTextLayout (HarfBuzz +
    // DirectWrite advances) on each paint. Our delegate only tints colors, so
    // heights are uniform: fixing them skips that per-row work entirely.
    // ([GUI-stall] pinned 300-700ms paint stalls in QTreeView::drawRow →
    // viewItemSize → shapeTextWithHarfbuzzNG, 09-07.)
    _tree->setUniformRowHeights(true);
    _tree->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    // 注意：看似合理的 viewport WA_OpaquePaintEvent 在本项目 QSS 模式下不能加——
    // QSS 背景下视口不保证每像素重绘，声明不透明后 Qt 不再清屏，启动期大目录
    // 行插入/滚动拷贝会把旧像素留在原地（实测出现黑带+文字残影，2026-09-10）。

    _filter = new FileTreeFilter();
    _filter->bind(_model, _tree);
    lay->addWidget(_filter);

    connect(goUpBtn, &QPushButton::clicked, this, [this]() {
        if (_remoteMode) return;   // 远程树以工程根为根，模型里没有它的父节点
        auto cur = _model->rootPath();
        QDir d(cur);
        if (d.cdUp()) navigateToPath(d.absolutePath());
    });
    connect(goDownBtn, &QPushButton::clicked, this, [this]() {
        auto idx = currentView()->currentIndex();
        if (!idx.isValid() || !isDirOf(idx)) return;
        // 远程：进入目录 = 展开，懒加载由 expanded 信号触发
        if (_remoteMode) { _tree->setExpanded(idx, true); return; }
        navigateToPath(_model->filePath(idx));
    });
    connect(goHomeBtn, &QPushButton::clicked, this, [this]() {
        if (_remoteMode) return;   // 本机桌面/盘符根对远程没有意义
        auto home = QDir::homePath() + "/Desktop";
        navigateToPath(home);
    });
    connect(goRootBtn, &QPushButton::clicked, this, [this]() {
        if (_remoteMode) return;
        navigateToPath(QString());
    });
    connect(goProjectDirBtn, &QPushButton::clicked, this, [this]() {
        if (_remoteMode) {
            // 远程的"回到工程目录" = 折起再展开根节点（顺带触发一次刷新）
            const QModelIndex root = _remoteModel->index(0, 0);
            if (root.isValid()) { _tree->setExpanded(root, false); _tree->scrollTo(root); _tree->setExpanded(root, true); }
            return;
        }
        if (!_projectDir.trimmed().isEmpty())
            navigateToPath(_projectDir.trimmed());
    });
    connect(addPromptBtn, &QPushButton::clicked, this, [this]() {
        auto idx = currentView()->currentIndex();
        if (idx.isValid())
            Q_EMIT fileReferenceRequested(pathOf(idx));
    });
    connect(copyPathBtn, &QPushButton::clicked, this, [this]() {
        auto idx = currentView()->currentIndex();
        if (idx.isValid())
            QApplication::clipboard()->setText(pathOf(idx));
    });

    connect(_viewToggleBtn, &QPushButton::toggled, this, [this](bool listMode) {
        // 远程树只有树视图：QListView 没有"展开"这个动作，懒加载就无从触发，列出来的
        // 永远只有根那一层。按钮在远程模式被禁用，这里再兜一道。
        if (_remoteMode && listMode) { _viewToggleBtn->setChecked(false); return; }
        _listMode = listMode;
        _tree->setVisible(!listMode);
        _list->setVisible(listMode);
        if (listMode) {
            auto t = _filter->text().trimmed();
            _model->setNameFilters(t.isEmpty() ? QStringList{} : QStringList{"*" + t + "*"});
        } else {
            _model->setNameFilters(QStringList{});
            _filter->retrigger();
        }
    });

    connect(_filter, &FileTreeFilter::filterTextChanged, this, [this](const QString& t) {
        if (_listMode) {
            auto s = t.trimmed();
            _model->setNameFilters(s.isEmpty() ? QStringList{} : QStringList{"*" + s + "*"});
        }
    });

    const QString defaultPath = QDir::homePath() + QStringLiteral("/Desktop");
    _model->setNameFilterDisables(false);
    _tree->setModel(_model);
    // 根目录：deferInitialRoot=true 时不在构造里建 ~/Desktop，交给宿主紧接着的
    // setRootPath(工程目录)。setRootPath 每次都要走 Windows shell 建节点（09-28 启动
    // 实测单次 3.67s，栈在 SHCreateItemFromParsingName），先建一个再立刻换掉等于白付。
    if (!deferInitialRoot) {
        _model->setRootPath(defaultPath);
        _tree->setRootIndex(_model->index(defaultPath));
    }
    _tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);

    // Git 状态颜色委托
    auto* delegate = new GitStatusDelegate(_tree);
    delegate->statusMap = &_gitStatusMap;
    delegate->gitRootLower = QDir::cleanPath(_gitManager ? _gitManager->workDir() : QString()).toLower();
    _tree->setItemDelegate(delegate);
    _gitDelegate = delegate;

    for (int fi = 1; fi < _model->columnCount(); fi++)
        _tree->setColumnHidden(fi, true);

    _list = new QListView();
    _list->setSelectionMode(QAbstractItemView::ExtendedSelection);
    _list->setSelectionBehavior(QAbstractItemView::SelectRows);
    _list->setDragEnabled(true);
    _list->setDragDropMode(QAbstractItemView::DragOnly);
    _list->setMinimumWidth(120);
    _list->setMaximumWidth(600);
    _list->setIconSize(QSize(18, 18));
    _list->setModelColumn(0);
    _list->setModel(_model);
    if (!deferInitialRoot)
        _list->setRootIndex(_model->index(defaultPath));
    _list->setItemDelegate(delegate);
    _list->setUniformItemSizes(true);  // same rationale as _tree->setUniformRowHeights above
    // 同 _tree：不加 WA_OpaquePaintEvent，QSS 下视口不能承担"每像素重绘"承诺
    _list->setContextMenuPolicy(Qt::CustomContextMenu);
    _list->setVisible(false);

    lay->addSpacing(6);
    lay->addWidget(_tree, 1);
    lay->addWidget(_list, 1);

    _tree->setContextMenuPolicy(Qt::CustomContextMenu);

    auto* fileMenu = new QMenu(_tree);
    MVMessageBox::setMenuBackground(fileMenu);
    auto* fmAddInput = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/add.svg"), tr("AddPrompt"));
    auto* fmCopyPath = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/copy.svg"), tr("CopyPath"));
    fileMenu->addSeparator();
    auto* fmGoUp = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/up_circle.svg"), tr("GoUp"));
    auto* fmGoDown = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/down_circle.svg"), tr("GoDown"));
    auto* fmGoHome = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/home2.svg"), tr("GoHome"));
    auto* fmGoRoot = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/folder_root.svg"), tr("GoRoot"));
    auto* fmGoProjectDir = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/folder_code.svg"), tr("GoProjectDir"));
    auto* fmOpenExplore = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/folder_check.svg"), tr("OpenInExplore"));
    auto* fmJumpTo = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/arrow_dashboard.svg"), tr("JumpTo"));
    auto* fmClearSel = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"), tr("ClearSelection"));
    fileMenu->addSeparator();
    auto* fmOpenFile = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/open.svg"), tr("OpenFile"));
    auto* fmCreateDir = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/folder.svg"), tr("CreateDir"));
    auto* fmRename = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/rename.svg"), tr("Rename"));
    auto* fmDelete = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/trash.svg"), tr("DeleteSelection"));
    fileMenu->addSeparator();
    auto* fmCopy = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/copy.svg"), tr("Copy"));
    auto* fmCut = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/cut.svg"), tr("Cut"));
    auto* fmPaste = fileMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/paste.svg"), tr("Paste"));
    // 保存右键菜单与对应的 svg 路径（与 actions() 非分隔线顺序一致），供重译文本/刷新主题图标
    _fileMenu = fileMenu;
    _menuSvgPaths = { ":/res/svg/add.svg", ":/res/svg/copy.svg", ":/res/svg/up_circle.svg",
        ":/res/svg/down_circle.svg", ":/res/svg/home2.svg", ":/res/svg/folder_root.svg",
        ":/res/svg/folder_code.svg", ":/res/svg/folder_check.svg", ":/res/svg/arrow_dashboard.svg",
        ":/res/svg/cancel.svg", ":/res/svg/open.svg", ":/res/svg/folder.svg",
        ":/res/svg/rename.svg", ":/res/svg/trash.svg", ":/res/svg/copy.svg",
        ":/res/svg/cut.svg", ":/res/svg/paste.svg" };

    auto onMenu = [this, fileMenu, fmAddInput, fmCopyPath, fmGoUp, fmGoDown, fmGoHome, fmGoRoot, fmGoProjectDir,
             fmOpenExplore, fmJumpTo, fmClearSel, fmOpenFile, fmCreateDir, fmRename, fmDelete, fmCopy, fmCut, fmPaste](const QPoint&) {
        if (_remoteMode) return;   // 远程走只读的 showRemoteMenu，本地写操作一概不出现
        auto* v = currentView();
        auto sel = v->selectionModel()->selectedRows();
        auto idx = v->currentIndex();
        auto hs = idx.isValid();
        auto multi = sel.size() > 1;
        fmGoUp->setEnabled(true);
        fmGoDown->setEnabled(hs && _model->isDir(idx));
        fmGoHome->setEnabled(true);
        fmGoRoot->setEnabled(true);
        fmGoProjectDir->setEnabled(true);
        fmOpenExplore->setEnabled(sel.size() > 0);
        fmJumpTo->setEnabled(true);
        fmClearSel->setEnabled(!sel.isEmpty());
        fmOpenFile->setEnabled(hs && !_model->isDir(idx));
        fmCreateDir->setEnabled(hs);
        fmRename->setEnabled(hs && !multi);
        fmDelete->setEnabled(!sel.isEmpty());
        fmAddInput->setEnabled(!sel.isEmpty());
        fmCopyPath->setEnabled(!sel.isEmpty());
        fmPaste->setEnabled(!_clipFiles.isEmpty());
        fmCopy->setEnabled(!sel.isEmpty());
        fmCut->setEnabled(!sel.isEmpty());
        auto act = fileMenu->exec(QCursor::pos());
        if (!act) return;
        auto path = hs ? _model->filePath(idx) : QString();
        if (act == fmGoUp) {
            auto cur = _model->rootPath();
            QDir d(cur);
            if (d.cdUp()) navigateToPath(d.absolutePath());
        } else if (act == fmGoDown) {
            if (hs && _model->isDir(idx))
                navigateToPath(_model->filePath(idx));
        } else if (act == fmGoHome) {
            auto home = QDir::homePath() + "/Desktop";
            navigateToPath(home);
        } else if (act == fmGoRoot) {
            navigateToPath(QString());
        } else if (act == fmGoProjectDir) {
            if (!_projectDir.trimmed().isEmpty())
                navigateToPath(_projectDir.trimmed());
        } else if (act == fmOpenExplore) {
            for (const auto& si : sel) {
                auto sp = _model->filePath(si);
                auto dir = _model->isDir(si) ? sp : QFileInfo(sp).absolutePath();
                QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
            }
        } else if (act == fmJumpTo) {
            // 弹出路径输入框，用户输入路径后跳转
            {
                auto curPath = _model->rootPath();
                auto* itd = new InputTextDialog(curPath);
                MDialog mdd(itd, false);
                if (mdd.exec() == QDialog::Accepted) {
                    auto t = itd->getText().trimmed();
                    if (!t.isEmpty())
                        navigateToPath(t);
                }
            }
        } else if (act == fmClearSel) {
            _tree->clearSelection();
        } else if (act == fmOpenFile) {
            for (const auto& si : sel) {
                auto sp = _model->filePath(si);
                if (!_model->isDir(si))
                    QDesktopServices::openUrl(QUrl::fromLocalFile(sp));
            }
        } else if (act == fmCreateDir) {
            auto base = hs ? (_model->isDir(idx) ? path : QFileInfo(path).absolutePath()) : _model->rootPath();
            auto* itd = new InputTextDialog(QString());
            MDialog mdd(itd, false);   // Don't resize to inner widget — title bar needs space
            if (mdd.exec() == QDialog::Accepted) {
                auto t = itd->getText();
                if (!t.trimmed().isEmpty()) {
                    const auto r = WorkspaceFileOps::createFolder(base, t);
                    if (!r.ok)
                        qWarning() << "[FileManagerPanel] CreateDir failed:" << r.error;
                }
            }
        } else if (act == fmRename) {
            if (hs && !multi) {
                auto oldName = _model->fileName(idx);
                auto* itd = new InputTextDialog(oldName);
                MDialog mdd(itd, false);   // Don't resize to inner widget
                if (mdd.exec() == QDialog::Accepted) {
                    auto t = itd->getText();
                    if (!t.trimmed().isEmpty() && t != oldName) {
                        const auto r = WorkspaceFileOps::renameEntry(path, t);
                        if (!r.ok)
                            qWarning() << "[FileManagerPanel] Rename failed:" << r.error;
                    }
                }
            }
        } else if (act == fmDelete) {
            if (!sel.isEmpty()) {
                QString msg = sel.size() == 1
                    ? tr("Confirm delete '%1'?").arg(_model->fileName(sel[0]))
                    : tr("Delete these %1 items?").arg(sel.size());
                if (MVMessageBox::question(this, tr("Delete"), msg, QMessageBox::Yes | QMessageBox::No) == QMessageBox::Yes) {
                    QStringList paths;
                    for (const auto& si : sel)
                        paths << _model->filePath(si);
                    const auto r = WorkspaceFileOps::removeEntries(paths);
                    if (!r.ok)
                        qWarning() << "[FileManagerPanel] Delete failed:" << r.error;
                }
            }
        } else if (act == fmAddInput) {
            if (!sel.isEmpty()) {
                for (const auto& si : sel) {
                    auto fp = _model->filePath(si);
                    if (!fp.isEmpty())
                        Q_EMIT fileReferenceRequested(fp);
                }
            }
        } else if (act == fmCopyPath) {
            if (!sel.isEmpty()) {
                QStringList paths;
                for (const auto& si : sel)
                    paths.append(_model->filePath(si));
                QApplication::clipboard()->setText(paths.join('\n'));
            }
        } else if (act == fmCopy) {
            if (!sel.isEmpty()) {
                _clipFiles.clear();
                for (const auto& si : sel)
                    _clipFiles.append(_model->filePath(si));
                _clipIsCut = false;
            }
        } else if (act == fmCut) {
            if (!sel.isEmpty()) {
                _clipFiles.clear();
                for (const auto& si : sel)
                    _clipFiles.append(_model->filePath(si));
                _clipIsCut = true;
            }
        } else if (act == fmPaste) {
            if (_clipFiles.isEmpty()) return;
            // 粘贴目标：优先选中目录，否则粘贴到当前浏览的根目录
            auto target = (hs && _model->isDir(idx)) ? path : _model->rootPath();
            // Same implementation the Web panel uses, including the "name_1.ext" rule for
            // colliding names -- two copies of this logic would diverge within a release.
            // The clipboard is only cleared when the operation actually went through, so a
            // failed paste can be retried instead of silently losing the selection.
            const auto r = WorkspaceFileOps::copyEntries(_clipFiles, target, _clipIsCut);
            if (!r.ok) {
                qWarning() << "[FileManagerPanel] Paste failed:" << r.error;
            } else if (_clipIsCut) {
                _clipFiles.clear();
            }
        }
    };
    connect(_tree, &QWidget::customContextMenuRequested, this, onMenu);
    connect(_list, &QWidget::customContextMenuRequested, this, onMenu);

    auto onDouble = [this](const QModelIndex& idx) {
        if (!idx.isValid()) return;
        // 远程：双击目录 = 展开/折叠（树本身就能表达层级，不需要换根；换根后"上一级"
        // 在没有父节点的 QStandardItemModel 里无从落脚）。展开会触发懒加载。
        if (_remoteMode) {
            if (isDirOf(idx)) _tree->setExpanded(idx, !_tree->isExpanded(idx));
            else Q_EMIT fileOpenRequested(pathOf(idx));
            return;
        }
        auto path = _model->filePath(idx);
        if (_model->isDir(idx)) {
            navigateToPath(path);
        } else {
            Q_EMIT fileOpenRequested(path);
        }
    };
    connect(_tree, &QAbstractItemView::doubleClicked, this, onDouble);
    connect(_list, &QAbstractItemView::doubleClicked, this, onDouble);

    // ── 远程（SSH）树 ──
    // 单独一个模型、切换时整体换给视图：本地/远程的"取路径、判断目录、取图标"来源都不同，
    // 在同一个模型里做分支比换模型更容易出错；何况 QFileSystemModel 根本承载不了远程数据。
    _remoteModel = new RemoteTreeItemModel(this);
    connect(_tree, &QTreeView::expanded, this, [this](const QModelIndex& idx) {
        if (_remoteMode) expandRemoteIndex(idx);
    });

    // 远程模式专用右键菜单：**只读**。本地那套（新建目录/重命名/删除/复制粘贴/在资源
    // 管理器中打开）在远程是对另一台机器的操作，混进同一个菜单迟早被误点，所以不给。
    _remoteMenu = new QMenu(_tree);
    MVMessageBox::setMenuBackground(_remoteMenu);
    auto* rmAddInput = _remoteMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/add.svg"), tr("AddPrompt"));
    auto* rmCopyPath = _remoteMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/copy.svg"), tr("CopyPath"));
    auto* rmOpenFile = _remoteMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/open.svg"), tr("OpenFile"));
    _remoteMenu->addSeparator();
    auto* rmRefresh  = _remoteMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/up_circle.svg"), tr("Refresh"));
    auto* rmClearSel = _remoteMenu->addAction(SVGLoader::getPixmapSystem(":/res/svg/cancel.svg"), tr("ClearSelection"));
    _remoteMenuSvgPaths = { ":/res/svg/add.svg", ":/res/svg/copy.svg", ":/res/svg/open.svg",
                            ":/res/svg/up_circle.svg", ":/res/svg/cancel.svg" };

    connect(_tree, &QWidget::customContextMenuRequested, this, [this, rmAddInput, rmCopyPath, rmOpenFile, rmRefresh, rmClearSel](const QPoint& pos) {
        if (!_remoteMode) return;   // 本地走 onMenu
        auto* v = currentView();
        const QModelIndex idx = v->currentIndex();
        const auto sel = v->selectionModel()->selectedRows();
        const bool hs = idx.isValid();
        rmAddInput->setEnabled(!sel.isEmpty());
        rmCopyPath->setEnabled(!sel.isEmpty());
        rmOpenFile->setEnabled(hs && !isDirOf(idx));
        rmRefresh->setEnabled(!_remoteRoot.isEmpty());
        rmClearSel->setEnabled(!sel.isEmpty());
        auto* act = _remoteMenu->exec(QCursor::pos());
        if (!act) return;
        if (act == rmAddInput) {
            for (const auto& si : sel) {
                const QString p = pathOf(si);
                if (!p.isEmpty()) Q_EMIT fileReferenceRequested(p);
            }
        } else if (act == rmCopyPath) {
            QStringList paths;
            for (const auto& si : sel) {
                const QString p = pathOf(si);
                if (!p.isEmpty()) paths.append(p);
            }
            if (!paths.isEmpty()) QApplication::clipboard()->setText(paths.join(QLatin1Char('\n')));
        } else if (act == rmOpenFile) {
            if (hs && !isDirOf(idx)) Q_EMIT fileOpenRequested(pathOf(idx));
        } else if (act == rmRefresh) {
            refreshRemoteTree();
        } else if (act == rmClearSel) {
            _tree->clearSelection();
        }
    });
}

void FileManagerPanel::setRootPath(const QString& path)
{
    // ponytail: 空路径会触发 QFileSystemModel "Empty filename passed to function" 警告，
    // 直接忽略；工程未就绪/切换中间态不应改写文件树根路径。
    if (path.trimmed().isEmpty()) return;
    // 远程模式下面板列的是对端目录：把本机路径喂给 QFileSystemModel 只会列本机目录
    // （或空目录），界面看起来一切正常 —— 比报错更糟。切回本地必须显式走
    // clearRemoteProject()，不能靠这里顺手改根。
    if (_remoteMode) return;
    auto idx = _model->setRootPath(path);
    _tree->setRootIndex(idx);
    _list->setRootIndex(idx);
}

QString FileManagerPanel::rootPath() const
{
    return _remoteMode ? _remoteRoot : _model->rootPath();
}
void FileManagerPanel::setDarkTheme(bool dark)
{
    _filter->setDarkTheme(dark);
    // Row font: applied with setFont() instead of a stylesheet `font-size`, so the
    // self-drawing delegate gets a deterministic opt.font (11px) no matter which
    // application stylesheet is active.
    QFont itemFont = _tree->font();
    itemFont.setPixelSize(11);
    _tree->setFont(itemFont);
    _list->setFont(itemFont);

    // Row color must live in this panel's own QSS, never in a hand-set QPalette.
    // QStyleSheetStyle records the pre-stylesheet palette in customPaletteWidgets and
    // restores it on every unpolish/repolish, so a palette set here is silently rolled
    // back by the next setStyleSheet()/repolish (applySplitterTheme, a host QSS replay,
    // ...) and the rows fall back to the application's default black text on the dark
    // background. Letting the stylesheet own `color`/`selection-color` keeps the view
    // palette correct after every repolish.
    if (dark) {
        _tree->setStyleSheet("QTreeView{background:#252526;border:1px solid #333;color:#cccccc;selection-color:#ffffff}"
                             "QTreeView::item:hover{background:#2a2d2e}"
                             "QTreeView::item:selected{background:#094771;color:#ffffff}");
        _list->setStyleSheet("QListView{background:#252526;border:1px solid #333;color:#cccccc;selection-color:#ffffff}"
                             "QListView::item:hover{background:#2a2d2e}"
                             "QListView::item:selected{background:#094771;color:#ffffff}");
    } else {
        _tree->setStyleSheet("QTreeView{background:#ffffff;border:1px solid #ccc;color:#000000;selection-color:#ffffff}"
                             "QTreeView::item:hover{background:#e8e8e8}"
                             "QTreeView::item:selected{background:#0078d7;color:#ffffff}");
        _list->setStyleSheet("QListView{background:#ffffff;border:1px solid #ccc;color:#000000;selection-color:#ffffff}"
                             "QListView::item:hover{background:#e8e8e8}"
                             "QListView::item:selected{background:#0078d7;color:#ffffff}");
    }
    refreshMenuIcons(); // 右键菜单 QAction 图标随主题深浅刷新
}

// 语言切换时刷新工具栏按钮 tooltip（顺序与构造函数 _toolbarBtns 一致）
void FileManagerPanel::retranslateUi()
{
    const QStringList tips = {
        tr("Go Up"), tr("Go Down"), tr("Desktop"), tr("Root"),
        tr("ProjectDir"), tr("Add path to prompt"), tr("Copy path")
    };
    for (int i = 0; i < _toolbarBtns.size() && i < tips.size(); ++i)
        _toolbarBtns[i]->setToolTip(tips[i]);
    if (_viewToggleBtn)
        _viewToggleBtn->setToolTip(tr("Toggle Tree/List"));
    if (_filter)
        _filter->retranslateUi();
    if (_fileMenu) {
        const QStringList texts = {
            tr("AddPrompt"), tr("CopyPath"), tr("GoUp"), tr("GoDown"), tr("GoHome"), tr("GoRoot"),
            tr("GoProjectDir"), tr("OpenInExplore"), tr("JumpTo"), tr("ClearSelection"), tr("OpenFile"),
            tr("CreateDir"), tr("Rename"), tr("DeleteSelection"), tr("Copy"), tr("Cut"), tr("Paste")
        };
        int k = 0;
        for (auto* a : _fileMenu->actions()) {
            if (a->isSeparator()) continue;
            if (k < texts.size()) a->setText(texts[k++]);
        }
    }
    if (_remoteMenu) {
        const QStringList texts = {
            tr("AddPrompt"), tr("CopyPath"), tr("OpenFile"), tr("Refresh"), tr("ClearSelection")
        };
        int k = 0;
        for (auto* a : _remoteMenu->actions()) {
            if (a->isSeparator()) continue;
            if (k < texts.size()) a->setText(texts[k++]);
        }
    }
}

// 主题切换时重刷右键菜单 QAction 图标（refreshIcons 只处理 QAbstractButton，QAction 需手动）
void FileManagerPanel::refreshMenuIcons()
{
    if (_fileMenu) {
        int k = 0;
        for (auto* a : _fileMenu->actions()) {
            if (a->isSeparator()) continue;
            if (k < _menuSvgPaths.size()) a->setIcon(SVGLoader::getPixmapSystem(_menuSvgPaths[k++]));
        }
    }
    if (_remoteMenu) {
        int k = 0;
        for (auto* a : _remoteMenu->actions()) {
            if (a->isSeparator()) continue;
            if (k < _remoteMenuSvgPaths.size()) a->setIcon(SVGLoader::getPixmapSystem(_remoteMenuSvgPaths[k++]));
        }
    }
}

void FileManagerPanel::setProjectDir(const QString& dir)
{
    _projectDir = dir;
}

void FileManagerPanel::navigateToPath(const QString& path)
{
    if (_remoteMode) return;   // 远程树的导航是"展开节点"，不是换 QFileSystemModel 的根
    auto idx = _model->setRootPath(path);
    _tree->setRootIndex(idx);
    _list->setRootIndex(idx);
    Q_EMIT directoryChanged(path);
    QTimer::singleShot(500, this, &FileManagerPanel::refreshGitStatus);
}

QPushButton* FileManagerPanel::mkTBtn(const QString& svg, const QString& tip)
{
    auto* btn = new QPushButton(SVGLoader::getPixmapSystem(svg), QString());
    btn->setProperty("svgPath", svg); // 主题切换时按此重刷图标
    btn->setFixedSize(20, 20);
    btn->setToolTip(tip);
    btn->setStyleSheet("QPushButton{background:transparent;border:none;border-radius:3px}"
                       "QPushButton:hover{background:rgba(128,128,128,0.2)}");
    return btn;
}

QAbstractItemView* FileManagerPanel::currentView() const
{
    return _listMode ? static_cast<QAbstractItemView*>(_list) : static_cast<QAbstractItemView*>(_tree);
}

void FileManagerPanel::setGitManager(GitManager* gm)
{
    if (_gitManager) {
        disconnect(_gitManager, &GitManager::gitChanged, this, &FileManagerPanel::refreshGitStatus);
    }
    _gitManager = gm;
    if (gm) {
        connect(gm, &GitManager::gitChanged, this, &FileManagerPanel::refreshGitStatus);
        // 同步仓库根目录到委托
        if (_gitDelegate) {
            auto* d = static_cast<GitStatusDelegate*>(_gitDelegate);
            d->gitRootLower = QDir::cleanPath(gm->workDir()).toLower();
            d->clearStatusCache();  // 仓库根/映射来源变化，旧解析结果失效
        }
        // 首次刷新
        QTimer::singleShot(1000, this, &FileManagerPanel::refreshGitStatus);
    }
}

void FileManagerPanel::refreshGitStatus()
{
    if (!_gitManager) return;
    const QMap<QString, QString> oldMap = _gitStatusMap;
    QJsonObject st = _gitManager->status();
    QJsonArray files = st.value(QStringLiteral("files")).toArray();

    _gitStatusMap.clear();

    // GitManager 的 workDir() 是仓库根目录，status() 返回相对此根目录的路径
    QString gitRoot = QDir::cleanPath(_gitManager->workDir());
    if (gitRoot.isEmpty()) {
        if (oldMap != _gitStatusMap) {
            _tree->viewport()->update();
            _list->viewport()->update();
        }
        return;
    }

    for (const auto& fv : files) {
        QJsonObject fo = fv.toObject();
        QString relPath = fo.value(QStringLiteral("path")).toString();
        QString status = fo.value(QStringLiteral("status")).toString();
        if (relPath.isEmpty() || status.isEmpty()) continue;
        QString absPath = QDir(gitRoot).absoluteFilePath(relPath);
        _gitStatusMap[QDir::cleanPath(absPath).toLower()] = status;
    }

    // 添加被 .gitignore 忽略的路径
    // 但如果 ignored 路径下有已被跟踪的文件（status 中有以它为前缀的条目），说明它只是
    // 部分匹配 gitignore 规则但并非真正忽略，跳过它。
    QSet<QString> trackedPrefixes;
    for (auto it = _gitStatusMap.constBegin(); it != _gitStatusMap.constEnd(); ++it) {
        QString p = it.key();
        int slash = p.indexOf(QLatin1Char('/'), gitRoot.length() + 1);
        if (slash > 0) trackedPrefixes.insert(p.left(slash + 1));
    }
    QStringList ignored = _gitManager->ignoredPaths();
    for (const QString& relPath : ignored) {
        QString clean = relPath;
        if (clean.endsWith(QLatin1Char('/')))
            clean.chop(1);
        QString absPath = QDir(gitRoot).absoluteFilePath(clean);
        QString key = QDir::cleanPath(absPath).toLower();
        if (trackedPrefixes.contains(key + QLatin1Char('/')))
            continue;
        if (!_gitStatusMap.contains(key))
            _gitStatusMap[key] = QStringLiteral("ignored");
    }

    // 刷新视图：只重绘 git 状态实际发生变化的可见行。
    // 全量 viewport()->update() 会让每个可见行都走一遍 QCommonStyle 的
    // QTextLayout 量字（单次全树 300~700ms，[GUI-stall] 实锤），而 gitChanged
    // 在每次文件变动都会触发——典型场景只有一个文件变色，按行 update 即可。
    if (oldMap == _gitStatusMap) return;
    const auto* gd = static_cast<const GitStatusDelegate*>(_gitDelegate);
    if (gd) gd->clearStatusCache();  // 映射真正变化，逐路径解析缓存作废
    auto statusOf = [gd](const QMap<QString, QString>& m, const QString& path) {
        QString s = m.value(GitStatusDelegate::ignoreKey(path));
        if (s.isEmpty() && gd && gd->isUnderIgnoredDir(path, m, gd->gitRootLower))
            s = QStringLiteral("ignored");
        return s;
    };
    auto updateChangedRows = [this, &oldMap, &statusOf](QAbstractItemView* view) {
        const auto* fsm = qobject_cast<const QFileSystemModel*>(view->model());
        if (!fsm) return;
        auto rowChanged = [&](const QModelIndex& idx) {
            const QString path = fsm->filePath(idx);
            return statusOf(_gitStatusMap, path) != statusOf(oldMap, path);
        };
        if (auto* tv = qobject_cast<QTreeView*>(view)) {
            // indexBelow walks the visually-next row (handles nesting)
            QModelIndex idx = tv->indexAt(QPoint(0, 0));
            if (!idx.isValid()) { view->viewport()->update(); return; }
            int guard = 0;
            while (idx.isValid() && guard++ < 512) {
                if (rowChanged(idx)) tv->update(idx);
                idx = tv->indexBelow(idx);
            }
        } else {
            QModelIndex top = view->indexAt(QPoint(0, 0));
            if (!top.isValid()) { view->viewport()->update(); return; }
            QModelIndex bottom = view->indexAt(QPoint(0, view->viewport()->height() - 1));
            const int lastRow = bottom.isValid() ? bottom.row() : top.row();
            for (int r = top.row(); r <= lastRow; ++r) {
                const QModelIndex idx = top.siblingAtRow(r);
                if (idx.isValid() && rowChanged(idx)) view->update(idx);
            }
        }
    };
    updateChangedRows(_tree);
    updateChangedRows(_list);
}

// ══════════════════════════════════════════════════════════════════════════
// 远程（SSH）工程模式
//
// 为什么不用 QFileSystemModel：它内部的 QDir/QFileInfo/QFileInfoGatherer 全部走本机
// 文件 API，没有任何可替换数据源的注入点。喂它 "/home/dev/app" 会被解析成
// "<当前盘符>:\home\dev\app"，列出来的是本机目录（或空目录）—— 界面看起来一切正常，
// 这是比报错更糟的失败方式。所以远程单独一个 QStandardItemModel，子项在展开时经
// SshProjectManager 异步拉取（它返回 QFuture，GUI 线程全程不阻塞）。
// ══════════════════════════════════════════════════════════════════════════

QAbstractItemModel* FileManagerPanel::viewModel() const
{
    return _remoteMode ? static_cast<QAbstractItemModel*>(_remoteModel)
                       : static_cast<QAbstractItemModel*>(_model);
}

QString FileManagerPanel::pathOf(const QModelIndex& idx) const
{
    if (!idx.isValid()) return QString();
    if (_remoteMode) return idx.data(kRemotePathRole).toString();
    return _model->filePath(idx);
}

bool FileManagerPanel::isDirOf(const QModelIndex& idx) const
{
    if (!idx.isValid()) return false;
    if (_remoteMode) return idx.data(kRemoteIsDirRole).toBool();
    return _model->isDir(idx);
}

void FileManagerPanel::attachModelsToViews()
{
    _tree->setModel(viewModel());
    if (_remoteMode) {
        // 远程树恒以顶层项（工程根）为起点：QStandardItemModel 里没有父节点的概念，
        // 换过根之后"上一级 / 回到工程目录"就没地方落脚了。
        _tree->setRootIndex(QModelIndex());
    } else {
        const QModelIndex root = _model->index(_model->rootPath());
        _tree->setRootIndex(root);
        _list->setRootIndex(root);
    }
    _tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    for (int fi = 1; fi < _tree->model()->columnCount(); ++fi)
        _tree->setColumnHidden(fi, true);
}

void FileManagerPanel::setSshManager(SshProjectManager* m)
{
    _ssh = m;
}

void FileManagerPanel::setRemoteProject(const QString& projectUri, const QString& rootPath)
{
    const QString uri = projectUri.trimmed();
    QString root = rootPath.trimmed();
    while (root.size() > 1 && root.endsWith(QLatin1Char('/'))) root.chop(1);
    if (uri.isEmpty() || root.isEmpty()) {
        // 拿不到可用的远程身份（主机配置被删、连接已断）：退回本地视图，绝不把对端
        // 路径当本地路径列。调用方通常已经判过一次，这里再兜一道。
        clearRemoteProject();
        return;
    }

    const bool sameProject = _remoteMode && _remoteUri == uri && _remoteRoot == root;
    _remoteUri = uri;
    _remoteRoot = root;
    _remoteMode = true;
    // 远程树只有树视图可用（懒加载靠"展开"触发），顺手把列表模式关掉
    if (_listMode) _viewToggleBtn->setChecked(false);
    applyRemoteToolbarState();

    if (sameProject && _remoteModel->rowCount() > 0) {
        // 同一个工程又被设了一次（切会话时会重复走到这里）：保留已经展开的层级，
        // 别把用户翻了半天的树打回原形，也别白打一轮 SFTP。
        return;
    }

    _remoteModel->clear();
    _remoteModel->setColumnCount(1);
    _remoteLoading.clear();

    auto* rootItem = new QStandardItem(remoteEntryIcon(true), remoteBaseName(root));
    rootItem->setEditable(false);
    rootItem->setData(root, kRemotePathRole);
    rootItem->setData(true, kRemoteIsDirRole);
    rootItem->setData(false, kRemoteLoadedRole);
    rootItem->setToolTip(root);
    appendRemotePlaceholder(rootItem);   // 有子行才画得出展开箭头
    _remoteModel->appendRow(rootItem);

    attachModelsToViews();
    const QModelIndex rootIdx = _remoteModel->index(0, 0);
    // 先自己发起加载（进 _remoteLoading 去重），再展开 —— 视图此刻可能还没显示，
    // 只靠 expanded 信号的话这一轮就白等了。
    loadRemoteChildren(root);
    _tree->setExpanded(rootIdx, true);
}

void FileManagerPanel::clearRemoteProject(const QString& localRoot)
{
    const bool wasRemote = _remoteMode;
    _remoteMode = false;
    _remoteUri.clear();
    _remoteRoot.clear();
    _remoteLoading.clear();
    if (_remoteModel) _remoteModel->clear();

    if (!localRoot.trimmed().isEmpty())
        _model->setRootPath(localRoot);

    if (wasRemote || !localRoot.trimmed().isEmpty()) {
        attachModelsToViews();
        applyRemoteToolbarState();
    }
}

void FileManagerPanel::applyRemoteToolbarState()
{
    // _toolbarBtns 的顺序（见构造函数）：
    //   0 GoUp / 1 GoDown / 2 Desktop / 3 Root / 4 ProjectDir / 5 AddPrompt / 6 CopyPath
    // 远程模式下只有"下钻、回到工程目录、引用到输入框、复制路径"说得通 —— 上一级、
    // 桌面、盘符根都是本机概念，留着会让人以为点了能跳到本机目录。
    static const int kRemoteEnabled[] = {1, 4, 5, 6};
    for (int i = 0; i < _toolbarBtns.size(); ++i) {
        bool on = !_remoteMode;
        if (_remoteMode) {
            for (int k : kRemoteEnabled) {
                if (k == i) { on = true; break; }
            }
        }
        _toolbarBtns[i]->setEnabled(on);
    }
    if (_viewToggleBtn) {
        _viewToggleBtn->setEnabled(!_remoteMode);
        if (_remoteMode && _listMode) _viewToggleBtn->setChecked(false);
    }
    if (_filter) {
        // 过滤框是"扫本地目录树 + 高亮行"实现的（FileTreeFilter 绑死 QFileSystemModel），
        // 远程树没有对应实现，留着输入框只会让人以为能过滤
        _filter->setEnabled(!_remoteMode);
        if (_remoteMode) _filter->clear();
    }
}

void FileManagerPanel::expandRemoteIndex(const QModelIndex& idx)
{
    if (!_remoteMode || !idx.isValid()) return;
    if (!idx.data(kRemoteIsDirRole).toBool()) return;
    if (idx.data(kRemoteLoadedRole).toBool()) return;
    const QString path = idx.data(kRemotePathRole).toString();
    if (!path.isEmpty()) loadRemoteChildren(path);
}

void FileManagerPanel::loadRemoteChildren(const QString& path)
{
    if (!_remoteMode || path.isEmpty()) return;
    if (!_ssh) {
        fillRemoteChildren(path, QJsonArray(), tr("SSH bridge is not ready"));
        return;
    }
    if (_remoteLoading.contains(path)) return;
    _remoteLoading.insert(path);
    // listDirForUri 立即返回 QFuture，远端做完才回调；then(this, …) 把回调投到本对象
    // 所属线程（GUI），与 SshProjectManager 内部一致，这里没有一处等待。
    _ssh->listDirForUri(_remoteUri, path).then(this, [this, path](const QFuture<QJsonObject>& f) {
        _remoteLoading.remove(path);
        const QJsonObject o = f.result();
        QString err;
        if (!o.value(QStringLiteral("ok")).toBool()) {
            err = o.value(QStringLiteral("message")).toString();
            if (err.isEmpty()) {
                const QJsonObject e = o.value(QStringLiteral("error")).toObject();
                err = e.value(QStringLiteral("message")).toString();
            }
            if (err.isEmpty()) err = tr("Cannot list remote directory");
            qWarning() << "[FileManagerPanel] List remote dir failed:" << path << err;
        }
        fillRemoteChildren(path, o.value(QStringLiteral("entries")).toArray(), err);
    });
}

void FileManagerPanel::fillRemoteChildren(const QString& path, const QJsonArray& entries,
                                         const QString& error)
{
    QStandardItem* dirItem = remoteItemForPath(path);
    if (!dirItem) return;   // 树已被重建/切了工程，这一轮结果作废
    dirItem->removeRows(0, dirItem->rowCount());

    if (!error.isEmpty()) {
        // 展开失败要看得见：留一行说明，否则用户看到的是"这个目录是空的"，
        // 而真实原因（连接断了、权限不够）被吞掉。
        auto* item = new QStandardItem(tr("(Failed to load) %1").arg(error));
        item->setEditable(false);
        item->setEnabled(false);
        dirItem->appendRow(item);
        dirItem->setData(true, kRemoteLoadedRole);
        return;
    }

    // 目录在前、名字不区分大小写：SFTP 返回的顺序由服务端决定，不排的话每次展开
    // 看到的顺序都可能不一样。
    QList<QJsonObject> items;
    items.reserve(entries.size());
    for (const auto& v : entries) {
        const QJsonObject o = v.toObject();
        const QString n = o.value(QStringLiteral("name")).toString();
        if (n.isEmpty() || n == QLatin1String(".") || n == QLatin1String("..")) continue;
        items.append(o);
    }
    std::sort(items.begin(), items.end(), [](const QJsonObject& a, const QJsonObject& b) {
        const bool da = a.value(QStringLiteral("isDir")).toBool();
        const bool db = b.value(QStringLiteral("isDir")).toBool();
        if (da != db) return da;
        return a.value(QStringLiteral("name")).toString().compare(
                   b.value(QStringLiteral("name")).toString(), Qt::CaseInsensitive) < 0;
    });

    for (const auto& o : items) {
        const QString name = o.value(QStringLiteral("name")).toString();
        const bool isDir = o.value(QStringLiteral("isDir")).toBool();
        QString p = o.value(QStringLiteral("path")).toString();
        if (p.isEmpty()) p = joinRemotePath(path, name);
        auto* item = new QStandardItem(remoteEntryIcon(isDir), name);
        item->setEditable(false);
        item->setData(p, kRemotePathRole);
        item->setData(isDir, kRemoteIsDirRole);
        item->setData(false, kRemoteLoadedRole);
        item->setToolTip(p);
        if (isDir) appendRemotePlaceholder(item);
        dirItem->appendRow(item);
    }
    dirItem->setData(true, kRemoteLoadedRole);
}

void FileManagerPanel::refreshRemoteTree()
{
    if (!_remoteMode || _remoteRoot.isEmpty()) return;
    _remoteLoading.clear();
    QStandardItem* root = remoteItemForPath(_remoteRoot);
    if (!root) return;
    // 整棵子树作废：子目录也一并回到"未加载"，下次展开时自然重拉，不用逐个失效
    root->removeRows(0, root->rowCount());
    appendRemotePlaceholder(root);
    root->setData(false, kRemoteLoadedRole);
    loadRemoteChildren(_remoteRoot);
    const QModelIndex rootIdx = _remoteModel->index(0, 0);
    if (rootIdx.isValid()) _tree->setExpanded(rootIdx, true);
}

QStandardItem* FileManagerPanel::remoteItemForPath(const QString& path) const
{
    if (!_remoteModel || path.isEmpty()) return nullptr;
    // 异步回调回来时原来的 QModelIndex 早就失效了（期间可能被 clear 过），所以一律
    // 按路径重新定位。树是懒加载的、深度有限，显式栈遍历足够。
    QList<QStandardItem*> stack;
    for (int r = 0; r < _remoteModel->rowCount(); ++r)
        stack.append(_remoteModel->item(r));
    while (!stack.isEmpty()) {
        QStandardItem* it = stack.takeLast();
        if (!it) continue;
        if (it->data(kRemotePathRole).toString() == path) return it;
        for (int r = 0; r < it->rowCount(); ++r)
            stack.append(it->child(r));
    }
    return nullptr;
}
