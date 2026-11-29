#include "WorkspaceBridge.h"
#include "AIChatDialog.h"
#include "AIConfigManager.h"
#include "ChatSession.h"
#include "FileChangeTracker.h"
#include "GitManager.h"
#include "WorkspaceFsUtil.h"

#include <QApplication>
#include <QClipboard>
#include <QCoreApplication>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QDrag>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QHash>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QMimeData>
#include <QPromise>
#include <QSet>
#include <QStyle>
#include <QThreadPool>
#include <QTimer>
#include <QUrl>
#include <QWidget>
#include <QtConcurrent>

#include <algorithm>

namespace {

// Watcher batches are merged for 200ms before reaching the page. A `git checkout` can
// touch hundreds of paths within a few milliseconds; without the merge every one of them
// becomes a separate IPC round trip and a separate React render pass.
constexpr int kDebounceMs = 200;

// The same reasoning for the overview page's recent-edits relay, but the burst pattern is
// different: the directory watcher fires on filesystem activity, while this one fires once
// per tool-made write. Slightly longer window so a multi-file tool round produces one reload.
constexpr int kRecentEditsDebounceMs = 300;

// Above this many changed directories in one batch the front end stops patching node by
// node and rebuilds the tree from scratch (a full re-list is cheaper than 64 round trips).
constexpr int kMaxBatchDirs = 64;

// How long a "this project has no repository" answer is trusted. Positive answers are
// cached until the project changes; the negative one cannot be, because `git init` can
// create a repository in a project that had none -- but re-walking to the volume root on
// every expand/collapse and every getWatchState() cost dozens of directory probes each
// time, which is what this window removes.
constexpr qint64 kGitProbeTtlMs = 5000;

// Resolve a repository's git directory for `startDir`, for the two shapes that occur here:
// a plain repository (`.git` is a directory) and a linked worktree or submodule (`.git` is
// a *file* holding "gitdir: <path>").
//
// File-system only, on purpose. `git rev-parse --git-dir` would be authoritative, but
// spawning git costs ~124ms on this machine (see GitManager) and this is reached from the
// GUI thread while the watch set is reconciled.
QString findGitDir(const QString& startDir)
{
    QString dir = QDir::cleanPath(startDir);
    for (int depth = 0; depth < 64 && !dir.isEmpty(); ++depth) {
        const QString dotGit = QDir(dir).filePath(QStringLiteral(".git"));
        const QFileInfo fi(dotGit);
        if (fi.isDir())
            return fi.absoluteFilePath();
        if (fi.isFile()) {
            QFile f(dotGit);
            if (!f.open(QIODevice::ReadOnly))
                return QString();
            const QByteArray line = f.readLine(4096).trimmed();
            if (!line.startsWith("gitdir:"))
                return QString();
            const QString raw = QString::fromUtf8(line.mid(7)).trimmed();
            if (raw.isEmpty())
                return QString();
            // A relative gitdir is relative to the directory holding the .git file.
            return QDir::cleanPath(QFileInfo(raw).isAbsolute()
                                       ? raw
                                       : QDir(dir).absoluteFilePath(raw));
        }
        const QString parent = QDir::cleanPath(dir + QStringLiteral("/.."));
        if (parent == dir)
            break;   // volume root
        dir = parent;
    }
    return QString();
}

// File-system work pool for mutations. Deliberately separate from both the global pool and
// the listing pool: a paste of a large folder is bounded by the data, not by a constant,
// and it must not be able to delay a directory listing (or anything else in the process).
//
// One thread, on purpose: two overlapping mutations into the same directory would race on
// conflict renaming (both probe for a free `name_1.ext` and both then create it). Mutations
// are user-driven and therefore already serial in practice; making that explicit is free.
QThreadPool* workspaceIoPool()
{
    static QThreadPool* pool = [] {
        auto* p = new QThreadPool;
        p->setMaxThreadCount(1);
        return p;
    }();
    return pool;   // process lifetime, never destroyed: static teardown after DLL unload is
                   // not safe, and the pool holds no state worth reclaiming.
}

// Pool for directory listings: several threads, because expanding a tree issues a burst of
// them, and each one may block on a slow device (a UNC share answers in seconds).
QThreadPool* workspaceListPool()
{
    static QThreadPool* pool = [] {
        auto* p = new QThreadPool;
        p->setMaxThreadCount(4);
        return p;
    }();
    return pool;
}

// The mutating path runs on the IO pool, so it cannot use the bridge's member tr() -- the
// context is spelled out instead. The strings are byte-identical to the ones lupdate has
// already extracted into the WorkspaceBridge context of cn.ts, so the existing translations
// keep applying and no .ts regeneration is needed.
QString bridgeTr(const char* text)
{
    return QCoreApplication::translate("WorkspaceBridge", text);
}

QStringList parsePaths(const QString& pathsJson)
{
    QStringList out;
    if (pathsJson.trimmed().isEmpty())
        return out;
    // A single path is accepted too: the front end sometimes has exactly one target and
    // sending a bare string keeps those call sites simpler.
    if (!pathsJson.startsWith(QLatin1Char('['))) {
        out << pathsJson;
        return out;
    }
    const QJsonArray arr = QJsonDocument::fromJson(pathsJson.toUtf8()).array();
    out.reserve(arr.size());
    for (const QJsonValue& v : arr) {
        const QString p = v.toString();
        if (!p.trimmed().isEmpty())
            out << p;
    }
    return out;
}

QJsonArray toJsonArray(const QStringList& values)
{
    QJsonArray arr;
    for (const QString& v : values)
        arr.append(v);
    return arr;
}

// Wire form of an operation result; see the header for the contract.
QJsonObject toJson(const WorkspaceFileOps::OpResult& r)
{
    QJsonObject o;
    o.insert(QStringLiteral("ok"), r.ok);
    if (r.needConfirm)
        o.insert(QStringLiteral("needConfirm"), true);
    if (!r.error.isEmpty())
        o.insert(QStringLiteral("error"), r.error);
    if (!r.path.isEmpty())
        o.insert(QStringLiteral("path"), r.path);
    if (!r.affected.isEmpty())
        o.insert(QStringLiteral("affected"), toJsonArray(r.affected));
    if (!r.conflicts.isEmpty())
        o.insert(QStringLiteral("conflicts"), toJsonArray(r.conflicts));
    return o;
}

// The levels a mutation touched: the explicit extras (a paste's target directory) plus the
// parent of everything it created, moved or removed. A move contributes two levels, because
// the source's parent is just as stale as the destination's.
QStringList dirsForInvalidation(const WorkspaceFileOps::OpResult& r,
                                const QStringList& extraDirs)
{
    QStringList dirs = extraDirs;
    for (const QString& p : r.affected)
        dirs << WorkspaceFsUtil::parentDirOf(p);
    QSet<QString> unique;
    for (const QString& d : dirs) {
        if (!d.trimmed().isEmpty())
            unique.insert(d);
    }
    return QStringList(unique.begin(), unique.end());
}

// Empty object = the write is allowed; otherwise the payload the caller returns verbatim.
//
// Takes every input as a parameter and reads nothing from the bridge, so it is safe to run
// on the IO pool. The caller snapshots the project root and the remote flag on the GUI
// thread first: those come from the owner, and reading them from a worker would race with a
// project switch.
//
// This is also why the multi-target checks (delete, paste) are not done up front on the GUI
// thread any more: classifyPath() resolves the real path of each candidate, and a 500-file
// selection meant 500 canonicalisations on the GUI thread before the operation even started.
QJsonObject writeRefusal(const QString& path, const QString& root, bool remote, bool confirmed)
{
    if (remote) {
        // The panel's remote mode is read-only, matching the native panel's remote menu.
        // Refusing outright (rather than asking) keeps the front end from offering a
        // confirmation prompt for an operation that has no backend at all.
        QJsonObject o;
        o.insert(QStringLiteral("ok"), false);
        o.insert(QStringLiteral("error"),
                 bridgeTr("Remote projects are read-only in the file panel"));
        return o;
    }
    const WorkspaceFileOps::WriteScope scope =
        WorkspaceFileOps::classifyPath(path, root, false);
    if (scope == WorkspaceFileOps::WriteScope::Forbidden) {
        QJsonObject o;
        o.insert(QStringLiteral("ok"), false);
        o.insert(QStringLiteral("error"), bridgeTr("This location cannot be modified: %1").arg(path));
        return o;
    }
    if (scope == WorkspaceFileOps::WriteScope::Outside && !confirmed) {
        QJsonObject o;
        o.insert(QStringLiteral("ok"), false);
        o.insert(QStringLiteral("needConfirm"), true);
        o.insert(QStringLiteral("outsidePath"), path);
        return o;
    }
    return QJsonObject{};
}

} // namespace

WorkspaceBridge::WorkspaceBridge(AIChatDialog* owner, QObject* parent)
    : QObject(parent), _owner(owner)
{
    _watcher = new QFileSystemWatcher(this);

    // The debounce timer has to be created and started on the GUI thread: Qt silently
    // ignores start() on a timer that lives in another thread, which would make the
    // watcher path look "connected but dead".
    _debounce = new QTimer(this);
    _debounce->setSingleShot(true);
    _debounce->setInterval(kDebounceMs);
    connect(_debounce, &QTimer::timeout, this, &WorkspaceBridge::flushPending);

    // The overview page's "recently edited" list is refetched through a *synchronous*
    // invokable (recentEdits() walks the tracker, dedupes by path and sorts), so the relay
    // below must not forward every single fileChangesUpdated: one AI turn can rewrite a
    // dozen files in a row, and each of those used to be one full reload on the GUI thread.
    _recentEditsDebounce = new QTimer(this);
    _recentEditsDebounce->setSingleShot(true);
    _recentEditsDebounce->setInterval(kRecentEditsDebounceMs);
    connect(_recentEditsDebounce, &QTimer::timeout, this,
            [this] { Q_EMIT recentEditsChanged(); });

    connect(_watcher, &QFileSystemWatcher::directoryChanged, this,
            [this](const QString& path) { enqueueChangedDir(path); });
    // Repository files are watched as *files*, which QFileSystemWatcher reports through a
    // different signal than a directory. It is also the only watch whose target is
    // rewritten in place by a foreign process, hence the re-arm in the handler.
    connect(_watcher, &QFileSystemWatcher::fileChanged, this,
            [this](const QString& path) { onWatchedFileChanged(path); });

    // The overview page's "recently edited or written documents" list is fed by the active
    // session's change tracker. The render is the session-aware relay for it:
    // AIChatRender::setFileChangeSource() disconnects the previous session's tracker, so a
    // background session cannot poke the foreground panel and this class never has to know
    // when sessions switch. The signal is declared in MarkdownRender's header, hence the
    // string-based connect (resolved at run time against the object we are parented to)
    // rather than pulling that header into this translation unit for one connection.
    // QObject::parent() is spelled out on purpose: the constructor parameter `parent`
    // shadows it, so a bare parent() would try to call the argument.
    if (QObject* source = QObject::parent())
        connect(source, SIGNAL(fileChangesUpdated()), this, SLOT(onSourceFileChangesUpdated()));
}

// Nothing to tear down beyond what QObject does: the watcher that collects a finished
// mutation is a child of this object, so it and its connection go away with us, and the
// worker itself holds no reference back.
WorkspaceBridge::~WorkspaceBridge() = default;

// ═══════════════════════════════════════════════════════════════
// Off-thread dispatch
// ═══════════════════════════════════════════════════════════════

QFuture<QJsonObject> WorkspaceBridge::dispatchIo(
    std::function<WorkspaceBridgeDetail::IoOutcome()> work)
{
    using WorkspaceBridgeDetail::IoOutcome;

    auto promise = std::make_shared<QPromise<QJsonObject>>();
    promise->start();
    QFuture<QJsonObject> future = promise->future();

    // The worker captures no `this` and no QPointer: it can only produce a value, which is
    // what makes running it past this object's lifetime harmless. The result is collected by
    // a watcher *parented to this*, so its finished handler runs on the GUI thread and dies
    // with the object; the promise is held by that handler alone.
    auto* watcher = new QFutureWatcher<IoOutcome>(this);
    connect(watcher, &QFutureWatcher<IoOutcome>::finished, this,
            [this, watcher, promise]() {
                const IoOutcome out = watcher->result();
                watcher->deleteLater();
                // Applied before the future resolves, so the page never sees "done" while
                // the tree still holds the pre-operation listing.
                if (!out.invalidateDirs.isEmpty())
                    notifyChanged(out.invalidateDirs, true, QStringLiteral("self"));
                promise->addResult(out.payload);
                promise->finish();
            });
    watcher->setFuture(QtConcurrent::run(workspaceIoPool(), [work = std::move(work)]() -> IoOutcome {
        // Both branches can throw (allocation, or a Qt call that decides to). A worker that
        // dies without a result would leave the QWebChannel response pending forever and
        // the page's promise would never settle, so every failure must come back as a value.
        try {
            return work();
        } catch (const std::exception& e) {
            QJsonObject o;
            o.insert(QStringLiteral("ok"), false);
            o.insert(QStringLiteral("error"), QString::fromUtf8(e.what()));
            return IoOutcome{o, {}};
        } catch (...) {
            QJsonObject o;
            o.insert(QStringLiteral("ok"), false);
            o.insert(QStringLiteral("error"), QStringLiteral("operation failed"));
            return IoOutcome{o, {}};
        }
    }));
    return future;
}

void WorkspaceBridge::onSourceFileChangesUpdated()
{
    notifyRecentEditsChanged();
}

// ═══════════════════════════════════════════════════════════════
// Repository watch: HEAD / index
// ═══════════════════════════════════════════════════════════════

void WorkspaceBridge::resolveGitDir()
{
    const QString root = projectRoot();
    if (root.isEmpty()) {
        _gitDir.clear();
        _gitCacheRoot.clear();
        _gitProbeMs = 0;
        return;
    }
    if (_gitCacheRoot == root) {
        // A positive answer holds until the project changes. A negative one is only
        // remembered for kGitProbeTtlMs: it cannot be cached outright (`git init` can
        // create a repository in a project that had none), but re-walking to the volume
        // root on every expand/collapse was the difference between one stat and up to 64
        // per folder the user opens.
        const bool negativeFresh = _gitDir.isEmpty()
            && (QDateTime::currentMSecsSinceEpoch() - _gitProbeMs) < kGitProbeTtlMs;
        if (!_gitDir.isEmpty() || negativeFresh)
            return;
    }
    _gitDir = findGitDir(root);
    _gitCacheRoot = root;
    _gitProbeMs = _gitDir.isEmpty() ? QDateTime::currentMSecsSinceEpoch() : 0;
}

QStringList WorkspaceBridge::gitWatchPaths()
{
    resolveGitDir();
    if (_gitDir.isEmpty())
        return {};
    // Only these two. Watching `.git` itself would be useless noise: it churns on every git
    // command (index.lock, COMMIT_EDITMSG, logs/), and the panel only cares about two facts
    //   * HEAD  -> branch switch, commit, reset, rebase, checkout
    //   * index -> stage, unstage, discard, and anything that stages on the user's behalf
    const QDir dir(_gitDir);
    QStringList out;
    for (const QString& name : {QStringLiteral("HEAD"), QStringLiteral("index")}) {
        const QString p = dir.filePath(name);
        if (QFileInfo::exists(p))
            out << p;
    }
    return out;
}

bool WorkspaceBridge::isGitWatchPath(const QString& path) const
{
    if (_gitDir.isEmpty())
        return false;
    const QDir dir(_gitDir);
    // Case-insensitive: the path comes back from the watcher spelled however the platform
    // feels like it, and only the tail ever differs in practice.
    return path.compare(dir.filePath(QStringLiteral("HEAD")), Qt::CaseInsensitive) == 0
        || path.compare(dir.filePath(QStringLiteral("index")), Qt::CaseInsensitive) == 0;
}

void WorkspaceBridge::onWatchedFileChanged(const QString& path)
{
    if (!isGitWatchPath(path))
        return;
    // Re-arm. git rewrites HEAD and index by writing a temporary file and renaming it over
    // the target, and Qt stops watching a file it believes has been removed -- so without
    // this only the *first* commit would ever be noticed.
    if (!_watcher->files().contains(path) && QFileInfo::exists(path))
        _watcher->addPath(path);
    _gitDirty = true;
    if (_watchEnabled)
        _debounce->start();   // same merge window as the directory notifications
}

// ═══════════════════════════════════════════════════════════════
// Native drag: hand files to the OS
// ═══════════════════════════════════════════════════════════════

void WorkspaceBridge::beginNativeDrag(const QString& pathsJson)
{
    if (isRemoteProject())
        return;   // the shell cannot reach an SFTP path
    const QStringList paths = parsePaths(pathsJson);
    if (paths.isEmpty())
        return;

    QList<QUrl> urls;
    QFileInfo first;
    for (const QString& p : paths) {
        const QFileInfo fi(p);
        if (!fi.exists())
            continue;   // one missing entry makes Explorer refuse the whole drop
        if (first.filePath().isEmpty())
            first = fi;
        urls << QUrl::fromLocalFile(fi.absoluteFilePath());
    }
    if (urls.isEmpty())
        return;

    // OLE needs an HWND to run the drag loop on, so the source has to be a widget. This
    // class is a plain QObject parented to the render, hence the walk up to it.
    QWidget* dragSource = nullptr;
    for (QObject* o = parent(); o; o = o->parent()) {
        if (auto* w = qobject_cast<QWidget*>(o)) {
            dragSource = w;
            break;
        }
    }
    if (!dragSource)
        dragSource = QApplication::activeWindow();
    if (!dragSource)
        return;

    auto* mime = new QMimeData;   // ownership passes to the drag below
    mime->setUrls(urls);
    // Dropping onto a text field should paste the paths rather than nothing at all.
    mime->setText(paths.join(QLatin1Char('\n')));

    QDrag* drag = new QDrag(dragSource);
    drag->setMimeData(mime);
    // A stock icon rather than QFileIconProvider: the provider asks the shell for the real
    // per-type icon and can take milliseconds, which is the whole budget between this call
    // arriving and OLE requiring the mouse button to still be down.
    QStyle* style = qApp ? qApp->style() : nullptr;
    if (style) {
        const QIcon icon =
            style->standardIcon(first.isDir() ? QStyle::SP_DirIcon : QStyle::SP_FileIcon);
        drag->setPixmap(icon.pixmap(32, 32));
        drag->setHotSpot(QPoint(16, 16));
    }

    // CopyAction only. With MoveAction in the allowed set, a plain drag into Explorer would
    // *move* the file out of the project, and a mis-drop would cost the user the original --
    // a transfer this panel has no way to undo.
    //
    // exec() blocks and re-enters the event loop until the user drops or cancels; that is
    // how QDrag works, and it is bounded by the drag itself. Qt WebEngine's own
    // StartDragging handler does exactly the same thing on the same thread.
    drag->exec(Qt::CopyAction);
    delete drag;   // also owns and deletes the mime data
}

// ═══════════════════════════════════════════════════════════════
// Shared helpers
// ═══════════════════════════════════════════════════════════════

QString WorkspaceBridge::projectRoot()
{
    auto* owner = _owner.data();
    if (!owner)
        return QString();
    auto* cfg = owner->workspaceConfigManager();
    return cfg ? cfg->projectDir().trimmed() : QString();
}

bool WorkspaceBridge::isRemoteProject()
{
    auto* owner = _owner.data();
    if (!owner)
        return false;
    auto* cfg = owner->workspaceConfigManager();
    return cfg && !cfg->projectUri().trimmed().isEmpty();
}

QSharedPointer<IRemoteFileSystem> WorkspaceBridge::remoteFsFor(const QString& path)
{
    auto* owner = _owner.data();
    if (!owner)
        return nullptr;
    return owner->activeRemoteFsFor(path);
}

// ═══════════════════════════════════════════════════════════════
// Invalidation: one exit for watcher / self / remote
// ═══════════════════════════════════════════════════════════════

void WorkspaceBridge::enqueueChangedDir(const QString& dir)
{
    if (dir.trimmed().isEmpty())
        return;
    _pendingDirs.insert(dir);
    if (_pendingDirs.size() >= kMaxBatchDirs) {
        flushPending();
        return;
    }
    _debounce->start();
}

void WorkspaceBridge::flushPending()
{
    // One merge window, two exits. An operation that touches both (a `git checkout`
    // rewrites files *and* HEAD) should cost the page one poke per view, not one per
    // notification.
    if (!_pendingDirs.isEmpty()) {
        const QStringList dirs(_pendingDirs.begin(), _pendingDirs.end());
        _pendingDirs.clear();
        notifyChanged(dirs, true, QStringLiteral("watch"));
    }
    if (_gitDirty) {
        _gitDirty = false;
        // Retire GitManager's status cache first, or the "immediate refresh" this signal
        // exists for is silently swallowed: within its 2s TTL, status() returns the cached
        // object *and* skips scheduling the background rebuild, so the changes view would
        // keep showing the pre-write state until the 30s fallback poll. `git add` followed
        // by `git commit` -- the most ordinary sequence there is -- lands inside that window.
        // refreshStatusAsync() both invalidates and starts the rebuild, which matters when a
        // rebuild is already in flight: discarding it leaves nobody fetching the new state.
        if (auto* owner = _owner.data()) {
            if (auto* git = owner->gitManager())
                git->refreshStatusAsync();
        }
        Q_EMIT gitStateChanged();
    }
}

void WorkspaceBridge::notifyChanged(const QStringList& dirs, bool immediate,
                                    const QString& source)
{
    if (dirs.isEmpty())
        return;
    if (!immediate) {
        for (const QString& d : dirs)
            _pendingDirs.insert(d);
        if (_pendingDirs.size() >= kMaxBatchDirs)
            flushPending();
        else
            _debounce->start();
        return;
    }

    const bool remote = isRemoteProject();
    QJsonArray arr;
    QStringList parents;
    for (const QString& d : dirs) {
        QJsonObject entry;
        entry.insert(QStringLiteral("path"), d);
        // A directory that was deleted or renamed stops producing notifications on
        // Windows -- the watch silently disappears. Reporting exists=false lets the front
        // end drop the node, and the parent notification below makes it re-list.
        const bool exists = remote ? true : QFileInfo(d).isDir();
        entry.insert(QStringLiteral("exists"), exists);
        arr.append(entry);
        if (!exists)
            parents << WorkspaceFsUtil::parentDirOf(d);
    }
    for (const QString& p : parents) {
        if (p.isEmpty())
            continue;
        QJsonObject entry;
        entry.insert(QStringLiteral("path"), p);
        entry.insert(QStringLiteral("exists"), true);
        arr.append(entry);
    }

    // Watches for vanished paths are dead: drop them so a later addPath (the directory may
    // come back with the same name) is not skipped as "already watched". This scan itself
    // stats every watched directory, so it is tempting to skip it when nothing in this batch
    // reported exists=false -- but a deleted directory is reported through its *parent*, so
    // the batch alone cannot tell that a watch died. A silently dead watch is the failure
    // mode this reaping exists to prevent, and it is far more expensive than the stats.
    if (!remote) {
        const QStringList watched = _watcher->directories();
        for (const QString& w : watched) {
            if (!QFileInfo(w).isDir())
                _watcher->removePath(w);
        }
    }

    QJsonObject batch;
    batch.insert(QStringLiteral("dirs"), arr);
    batch.insert(QStringLiteral("overflow"), arr.size() > kMaxBatchDirs);
    batch.insert(QStringLiteral("source"), source);
    Q_EMIT dirsChanged(batch);
}

void WorkspaceBridge::syncWatchPaths()
{
    if (!_watcher)
        return;

    // The watch set is the front end's expansion set, non-recursive, plus the repository
    // files. Expanding always re-lists the level (see expandDirectory), so a missed
    // notification can only make the page learn about a change *later* -- never display
    // something wrong.
    //
    // Built *without* touching the disk. The previous version stat'd every expanded
    // directory here, and this runs on every expand and every collapse, so opening a tree
    // cost O(N) stats per click and therefore O(N^2) for the tree. Whether a candidate is
    // usable is now asked only about the few paths that are actually being added.
    QSet<QString> want;
    if (_watchEnabled && !isRemoteProject()) {
        for (const QString& p : std::as_const(_expandedDirs))
            want.insert(p);
        for (const QString& p : gitWatchPaths())
            want.insert(p);
    }

    // Reconcile directories and files separately: addPath() does not care which one it is,
    // but the watcher reports the two through different signals, so neither list may be
    // dropped wholesale.
    QStringList watched = _watcher->directories();
    watched += _watcher->files();
    for (const QString& p : std::as_const(watched)) {
        if (!want.contains(p))
            _watcher->removePath(p);
    }

    QSet<QString> nowWatched;
    for (const QString& p : _watcher->directories())
        nowWatched.insert(p);
    for (const QString& p : _watcher->files())
        nowWatched.insert(p);
    for (const QString& p : std::as_const(want)) {
        if (nowWatched.contains(p))
            continue;
        // The only stats left on this path. A watched repository file must exist as a file,
        // an expansion entry as a directory; addPath() on a missing path returns false,
        // which is expected while a directory is being recreated, or for `.git/index` in a
        // repository where nothing has been staged yet.
        const bool isRepoFile = isGitWatchPath(p);
        const bool usable = isRepoFile ? QFileInfo::exists(p) : QFileInfo(p).isDir();
        if (!usable)
            continue;
        _watcher->addPath(p);
    }
}

void WorkspaceBridge::setWatchEnabled(bool enabled)
{
    if (_watchEnabled == enabled)
        return;
    _watchEnabled = enabled;
    if (!enabled) {
        _debounce->stop();
        _pendingDirs.clear();
        // Drop the pending repository notification too. Gating means "nobody is looking",
        // and replaying it on the next enable would just re-fetch what the page asks for
        // anyway the moment it becomes visible.
        _gitDirty = false;
    }
    syncWatchPaths();
}

void WorkspaceBridge::invalidateDirs(const QStringList& dirs, bool immediate)
{
    notifyChanged(dirs, immediate, QStringLiteral("self"));
}

void WorkspaceBridge::notifyRecentEditsChanged()
{
    // Coalesced, not direct: see the timer's comment in the constructor. Starting an
    // already-running single-shot timer just restarts its interval, which is exactly the
    // "trailing edge" behaviour wanted here.
    _recentEditsDebounce->start();
}

// ═══════════════════════════════════════════════════════════════
// Directory API
// ═══════════════════════════════════════════════════════════════

QJsonObject WorkspaceBridge::listDirectory(const QString& path)
{
    // Compatibility shim, and deliberately not a listing. Enumerating a directory inside a
    // synchronous QWebChannel call puts a device round trip on the GUI thread -- fine on a
    // warm local SSD, a seconds-long freeze on a UNC share, a disconnected network drive or
    // a folder with six figures of entries. Answering "retry me asynchronously" pushes every
    // caller onto listDirectoryAsync, which is the only path that may touch the disk.
    QJsonObject o;
    o.insert(QStringLiteral("path"), path);
    o.insert(QStringLiteral("ok"), false);
    o.insert(QStringLiteral("needAsync"), true);
    o.insert(QStringLiteral("entries"), QJsonArray{});
    return o;
}

QFuture<QJsonObject> WorkspaceBridge::listDirectoryAsync(const QString& path)
{
    // Both owner-side facts are snapshotted here, on the GUI thread; the worker gets plain
    // values only, and the shared pointer keeps the SSH session alive for the duration.
    const bool remote = isRemoteProject();
    const QSharedPointer<IRemoteFileSystem> fs = remote ? remoteFsFor(path) : nullptr;

    return QtConcurrent::run(workspaceListPool(), [path, remote, fs]() -> QJsonObject {
        // Both branches can throw (allocation, or a Qt call that decides to). A worker that
        // dies without a result leaves the QWebChannel response pending forever and the
        // page's promise never settles, so every failure must come back as a payload.
        try {
            if (remote)
                return WorkspaceFsUtil::listRemoteDirectory(fs, path);
            return WorkspaceFsUtil::listLocalDirectory(path);
        } catch (const std::exception& e) {
            QJsonObject o;
            o.insert(QStringLiteral("path"), path);
            o.insert(QStringLiteral("ok"), false);
            o.insert(QStringLiteral("error"), QString::fromUtf8(e.what()));
            o.insert(QStringLiteral("entries"), QJsonArray{});
            return o;
        } catch (...) {
            QJsonObject o;
            o.insert(QStringLiteral("path"), path);
            o.insert(QStringLiteral("ok"), false);
            o.insert(QStringLiteral("error"), QStringLiteral("list failed"));
            o.insert(QStringLiteral("entries"), QJsonArray{});
            return o;
        }
    });
}

void WorkspaceBridge::expandDirectory(const QString& path)
{
    if (path.trimmed().isEmpty())
        return;
    _expandedDirs.insert(path);
    syncWatchPaths();
    // Expanding re-lists the level unconditionally. That is the safety net for the whole
    // watcher design: even if a notification was missed entirely, opening the folder shows
    // the truth.
    notifyChanged(QStringList{path}, true, QStringLiteral("self"));
}

void WorkspaceBridge::collapseDirectory(const QString& path)
{
    if (path.trimmed().isEmpty())
        return;
    _expandedDirs.remove(path);
    _pendingDirs.remove(path);
    // Freeing the watch is not cosmetic: the watch set is what bounds inotify/handles and,
    // for a deep tree, the number of pending batches.
    syncWatchPaths();
}

void WorkspaceBridge::requestRefresh(const QString& path)
{
    if (path.trimmed().isEmpty())
        return;
    notifyChanged(QStringList{path}, true, QStringLiteral("self"));
}

QJsonObject WorkspaceBridge::getWatchState()
{
    QJsonObject o;
    o.insert(QStringLiteral("enabled"), _watchEnabled);
    o.insert(QStringLiteral("watched"), toJsonArray(QStringList(_expandedDirs.begin(),
                                                               _expandedDirs.end())));
    o.insert(QStringLiteral("remote"), isRemoteProject());
    o.insert(QStringLiteral("root"), projectRoot());
    // Resolved here rather than lazily inside the watcher so that the front end can tell
    // "this project is not a repository" apart from "the bridge has not looked yet".
    resolveGitDir();
    o.insert(QStringLiteral("gitDir"), _gitDir);
    return o;
}

// ═══════════════════════════════════════════════════════════════
// Overview: recently edited documents
// ═══════════════════════════════════════════════════════════════

QJsonObject WorkspaceBridge::recentEdits(int limit)
{
    QJsonObject out;
    out.insert(QStringLiteral("items"), QJsonArray{});
    out.insert(QStringLiteral("total"), 0);

    auto* owner = _owner.data();
    if (!owner)
        return out;
    // Always read the *active* session's tracker. A stale pointer here is exactly the
    // multi-session cross-talk this project keeps hitting: a background session's edits
    // would show up in the foreground conversation's overview.
    auto* session = owner->activeSession();
    if (!session)
        return out;
    auto* tracker = session->fileChangeTracker();
    if (!tracker)
        return out;

    const QJsonArray all = tracker->toJsonArray();
    const bool remote = isRemoteProject();

    QHash<QString, QJsonObject> latest;
    for (const QJsonValue& v : all) {
        const QJsonObject e = v.toObject();
        const QString p = e.value(QStringLiteral("filePath")).toString();
        if (p.isEmpty())
            continue;
        const QString key = WorkspaceFsUtil::pathKey(p, remote);
        const qint64 ts = e.value(QStringLiteral("timestamp")).toVariant().toLongLong();
        auto it = latest.find(key);
        if (it == latest.end()
            || ts >= it->value(QStringLiteral("timestamp")).toVariant().toLongLong()) {
            latest.insert(key, e);
        }
    }

    QList<QJsonObject> items = latest.values();
    std::sort(items.begin(), items.end(), [](const QJsonObject& a, const QJsonObject& b) {
        return a.value(QStringLiteral("timestamp")).toVariant().toLongLong()
             > b.value(QStringLiteral("timestamp")).toVariant().toLongLong();
    });

    if (limit < 1)
        limit = 1;
    if (limit > 500)
        limit = 500;

    QJsonArray arr;
    const int n = qMin(limit, items.size());
    for (int i = 0; i < n; ++i) {
        QJsonObject e = items.at(i);
        const QString p = e.value(QStringLiteral("filePath")).toString();
        e.insert(QStringLiteral("path"), p);
        e.insert(QStringLiteral("name"), WorkspaceFsUtil::fileNameOf(p));
        e.insert(QStringLiteral("dir"), WorkspaceFsUtil::parentDirOf(p));
        arr.append(e);
    }
    out.insert(QStringLiteral("items"), arr);
    out.insert(QStringLiteral("total"), items.size());
    return out;
}

// ═══════════════════════════════════════════════════════════════
// File operations
//
// Every one of these is bounded by the user's data rather than by a constant -- a paste is
// a recursive copy that may be gigabytes, a delete is a recursive removal, a rename across
// volumes is a copy plus a removal. None of that may happen inside the synchronous
// QWebChannel call that is currently running on the GUI thread, so each one snapshots what
// it needs from the owner, hands the work to dispatchIo(), and returns a future the page
// awaits exactly as it awaited the old synchronous answer.
// ═══════════════════════════════════════════════════════════════

QFuture<QJsonObject> WorkspaceBridge::newFolder(const QString& parentDir, const QString& name,
                                                bool confirmed)
{
    const QString root = projectRoot();
    const bool remote = isRemoteProject();
    return dispatchIo([parentDir, name, confirmed, root, remote]() -> WorkspaceBridgeDetail::IoOutcome {
        using WorkspaceBridgeDetail::IoOutcome;
        const QString target = QDir::cleanPath(QDir(parentDir).filePath(name.trimmed()));
        const QJsonObject refused = writeRefusal(target, root, remote, confirmed);
        if (!refused.isEmpty())
            return IoOutcome{refused, {}};
        const WorkspaceFileOps::OpResult r = WorkspaceFileOps::createFolder(parentDir, name);
        return IoOutcome{toJson(r), dirsForInvalidation(r, QStringList{parentDir})};
    });
}

QFuture<QJsonObject> WorkspaceBridge::newFile(const QString& parentDir, const QString& name,
                                              bool confirmed)
{
    const QString root = projectRoot();
    const bool remote = isRemoteProject();
    return dispatchIo([parentDir, name, confirmed, root, remote]() -> WorkspaceBridgeDetail::IoOutcome {
        using WorkspaceBridgeDetail::IoOutcome;
        const QString target = QDir::cleanPath(QDir(parentDir).filePath(name.trimmed()));
        const QJsonObject refused = writeRefusal(target, root, remote, confirmed);
        if (!refused.isEmpty())
            return IoOutcome{refused, {}};
        const WorkspaceFileOps::OpResult r = WorkspaceFileOps::createFile(parentDir, name);
        return IoOutcome{toJson(r), dirsForInvalidation(r, QStringList{parentDir})};
    });
}

QFuture<QJsonObject> WorkspaceBridge::renameEntry(const QString& path, const QString& newName,
                                                  bool confirmed)
{
    const QString root = projectRoot();
    const bool remote = isRemoteProject();
    return dispatchIo([path, newName, confirmed, root, remote]() -> WorkspaceBridgeDetail::IoOutcome {
        using WorkspaceBridgeDetail::IoOutcome;
        // Both ends matter for a rename: a file may move between two directories.
        const QJsonObject refusedSource = writeRefusal(path, root, remote, confirmed);
        if (!refusedSource.isEmpty())
            return IoOutcome{refusedSource, {}};
        const QString target = QDir(WorkspaceFsUtil::parentDirOf(path)).filePath(newName.trimmed());
        const QJsonObject refusedTarget = writeRefusal(target, root, remote, confirmed);
        if (!refusedTarget.isEmpty())
            return IoOutcome{refusedTarget, {}};
        const WorkspaceFileOps::OpResult r = WorkspaceFileOps::renameEntry(path, newName);
        // No extra level: affected already carries the target, whose parent is the level
        // that has to be re-listed (same directory in the common case, which dedupes).
        return IoOutcome{toJson(r), dirsForInvalidation(r, {})};
    });
}

QFuture<QJsonObject> WorkspaceBridge::removeEntries(const QString& pathsJson, bool confirmed)
{
    const QStringList paths = parsePaths(pathsJson);
    const QString root = projectRoot();
    const bool remote = isRemoteProject();
    return dispatchIo([paths, confirmed, root, remote]() -> WorkspaceBridgeDetail::IoOutcome {
        using WorkspaceBridgeDetail::IoOutcome;
        if (paths.isEmpty()) {
            QJsonObject o;
            o.insert(QStringLiteral("ok"), false);
            o.insert(QStringLiteral("error"), bridgeTr("Nothing selected"));
            return IoOutcome{o, {}};
        }
        // Validate every target before deleting anything: a partial delete followed by a
        // refusal would leave the user with half the selection gone and no explanation.
        for (const QString& p : paths) {
            const QJsonObject refused = writeRefusal(p, root, remote, confirmed);
            if (!refused.isEmpty())
                return IoOutcome{refused, {}};
        }
        const WorkspaceFileOps::OpResult r = WorkspaceFileOps::removeEntries(paths);
        return IoOutcome{toJson(r), dirsForInvalidation(r, {})};
    });
}

QFuture<QJsonObject> WorkspaceBridge::pasteEntries(const QString& pathsJson,
                                                   const QString& targetDir, bool move,
                                                   bool confirmed)
{
    const QStringList paths = parsePaths(pathsJson);
    const QString root = projectRoot();
    const bool remote = isRemoteProject();
    return dispatchIo([paths, targetDir, move, confirmed, root, remote]() -> WorkspaceBridgeDetail::IoOutcome {
        using WorkspaceBridgeDetail::IoOutcome;
        if (paths.isEmpty()) {
            QJsonObject o;
            o.insert(QStringLiteral("ok"), false);
            o.insert(QStringLiteral("error"), bridgeTr("Nothing selected"));
            return IoOutcome{o, {}};
        }
        // The target directory is the writable surface; for a move the sources are too (they
        // get removed), so both ends are checked.
        const QJsonObject refusedTarget = writeRefusal(targetDir, root, remote, confirmed);
        if (!refusedTarget.isEmpty())
            return IoOutcome{refusedTarget, {}};
        if (move) {
            for (const QString& p : paths) {
                const QJsonObject refused = writeRefusal(p, root, remote, confirmed);
                if (!refused.isEmpty())
                    return IoOutcome{refused, {}};
            }
        }
        const WorkspaceFileOps::OpResult r = WorkspaceFileOps::copyEntries(paths, targetDir, move);
        // `affected` holds the destinations; the explicit target covers the case where the
        // operation failed after creating nothing.
        return IoOutcome{toJson(r), dirsForInvalidation(r, QStringList{targetDir})};
    });
}

bool WorkspaceBridge::copyPathToClipboard(const QString& pathsJson)
{
    const QStringList paths = parsePaths(pathsJson);
    if (paths.isEmpty())
        return false;
    QGuiApplication::clipboard()->setText(paths.join(QLatin1Char('\n')));
    return true;
}

void WorkspaceBridge::revealPath(const QString& path)
{
    if (path.trimmed().isEmpty() || isRemoteProject())
        return;   // a POSIX path means nothing to the local shell
    // Reveal the containing folder: opening a file path directly would launch the file,
    // which is what openPath() is for.
    const QFileInfo fi(path);
    const QString dir = fi.isDir() ? fi.absoluteFilePath() : fi.absolutePath();
    if (!dir.isEmpty())
        QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
}

void WorkspaceBridge::openPath(const QString& path)
{
    if (path.trimmed().isEmpty() || isRemoteProject())
        return;   // the page opens remote files through the editor bridge instead
    QDesktopServices::openUrl(QUrl::fromLocalFile(path));
}

// ═══════════════════════════════════════════════════════════════
// Panel state
// ═══════════════════════════════════════════════════════════════

QJsonObject WorkspaceBridge::getPanelState()
{
    QJsonObject o;
    o.insert(QStringLiteral("mode"), _mode);
    o.insert(QStringLiteral("open"), _open);
    o.insert(QStringLiteral("width"), _width);
    o.insert(QStringLiteral("tab"), _tab);
    return o;
}

void WorkspaceBridge::setPanelOpen(bool open)
{
    _open = open;
    // Optimistic: the front end gets an immediate state echo, and AIChatDialog's
    // applyPanelState() corrects it if the request cannot be honoured (login page).
    Q_EMIT panelOpenRequested(open);
    Q_EMIT panelStateChanged(getPanelState());
}

void WorkspaceBridge::setPanelTab(const QString& tab)
{
    if (tab.trimmed().isEmpty() || tab == _tab)
        return;
    _tab = tab;
    Q_EMIT panelTabRequested(_tab);
    Q_EMIT panelStateChanged(getPanelState());
}

void WorkspaceBridge::setPanelWidth(int width)
{
    if (width <= 0 || width == _width)
        return;
    _width = width;
    Q_EMIT panelWidthRequested(width);
    Q_EMIT panelStateChanged(getPanelState());
}

void WorkspaceBridge::setPanelMode(const QString& mode)
{
    if (mode != QLatin1String("web") && mode != QLatin1String("native"))
        return;
    if (mode == _mode)
        return;
    _mode = mode;
    Q_EMIT panelModeRequested(_mode);
    Q_EMIT panelStateChanged(getPanelState());
}

void WorkspaceBridge::applyPanelState(const QString& mode, bool open, int width,
                                      const QString& tab)
{
    const bool changed = (_mode != mode) || (_open != open) || (_width != width)
                      || (_tab != tab);
    _mode = mode;
    _open = open;
    if (width > 0)
        _width = width;
    if (!tab.isEmpty())
        _tab = tab;
    if (changed)
        Q_EMIT panelStateChanged(getPanelState());
}
