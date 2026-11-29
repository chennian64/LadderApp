#ifndef WORKSPACEBRIDGE_H
#define WORKSPACEBRIDGE_H

#include <QFuture>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QStringList>

#include <functional>

#include "MVAIChat_global.h"
#include "WorkspaceFileOps.h"

class AIChatDialog;
class IRemoteFileSystem;
class QFileSystemWatcher;
class QTimer;

namespace WorkspaceBridgeDetail {

// What one mutating operation produced: the payload the page receives, plus the directories
// whose listing it invalidated. Kept as one value so the file-system work and the decision
// of what to refresh travel together across the thread hop.
//
// Namespace scope rather than a nested type of the bridge, because the worker's return type
// is instantiated by QtConcurrent outside this class -- a private nested type there is an
// access-check landmine.
struct IoOutcome
{
    QJsonObject payload;
    QStringList invalidateDirs;
};

} // namespace WorkspaceBridgeDetail

// Data backend for the Web workspace panel.
//
// Registered on the page's QWebChannel under the name "fileManager" -- the front end has
// been reading `channel.objects.fileManager` since before this object existed (bridge.ts),
// so the name is a fixed contract, not a choice.
//
// Division of labour: this object owns *no UI*. It lists directories, mutates files, and
// broadcasts invalidation. Visibility, mode switching and the native panel's splitter are
// AIChatDialog's business -- the signals at the bottom are requests, not commands.
//
// Threading contract -- every entry point here is called from the GUI thread (QWebChannel
// invokes the method on the object's thread), and *nothing* that can touch the disk for an
// unbounded time may run inside that call:
//   * every listing goes through listDirectoryAsync (QFuture) on workspaceListPool();
//   * every mutation returns QFuture<QJsonObject> and runs on workspaceIoPool(), because a
//     paste or a delete is a recursive copy/remove whose duration is the user's data, not
//     a constant -- a 2 GB folder used to freeze the whole window for its full duration;
//   * only decisions that must not race with a project switch (which root? remote?) are
//     taken synchronously here, then handed to the worker as plain values.
// The two pools are deliberately separate: a long copy must never delay a listing, and a
// burst of listings must never delay anything else in the process.
//
// Invalidation has four sources that all collapse into two exits (dirsChanged for the
// tree, gitStateChanged for the repository):
//   * QFileSystemWatcher on the expanded set (external edits: editor, git, build)
//   * precise self-invalidation after an operation this object performed (path is known,
//     so no watcher round trip is needed)
//   * a slow poll for SSH directories, which have no notification mechanism at all
//   * QFileSystemWatcher on the repository's HEAD/index, which only *other* processes
//     rewrite -- see gitWatchPaths()
class MVAICHAT_EXPORT WorkspaceBridge : public QObject
{
    Q_OBJECT
public:
    explicit WorkspaceBridge(AIChatDialog* owner, QObject* parent = nullptr);
    ~WorkspaceBridge() override;

    // ── Directory ──
    // Local only, and no longer used by the page: returns {ok:false, needAsync:true} so a
    // caller that still holds the synchronous contract is pushed onto the async form. Kept
    // as the compatibility entry point (see listDirectoryAsync).
    Q_INVOKABLE QJsonObject listDirectory(const QString& path);
    // Same payload, resolved on workspaceListPool(). QWebChannel defers the response until
    // the future finishes, so the page awaits it without freezing anything. This is the
    // path the panel uses for *local* directories too: a local path can still be a UNC
    // share or a 200k-entry folder, and enumerating either inside a synchronous
    // QWebChannel call blocks the GUI thread for as long as the device takes to answer.
    Q_INVOKABLE QFuture<QJsonObject> listDirectoryAsync(const QString& path);
    Q_INVOKABLE void expandDirectory(const QString& path);
    Q_INVOKABLE void collapseDirectory(const QString& path);
    Q_INVOKABLE void requestRefresh(const QString& path);
    // { watched:[...], enabled:bool, remote:bool, root:QString, gitDir:QString }
    Q_INVOKABLE QJsonObject getWatchState();

    // ── Overview: recently edited / written documents ──
    // Backed by the active session's FileChangeTracker::toJsonArray(), NOT
    // getFileChanges(): the latter filters out accepted entries, so a file the user already
    // accepted would vanish from "recently edited" even though it *was* just edited.
    // Cheap and synchronous by construction: toJsonArray() only walks an in-memory list
    // under a read lock (the tracker moved every disk access out of that lock).
    Q_INVOKABLE QJsonObject recentEdits(int limit = 50);

    // ── File operations ──
    // Every mutating call returns {ok, needConfirm, error, path, affected:[], conflicts:[]}
    // *through a future*, so the page awaits the same payload it always did while the work
    // happens off the GUI thread.
    //
    // needConfirm=true means "ask the user, then call again with confirmed=true" -- a modal
    // dialog here would nest an event loop inside a QWebChannel call. All three mutating
    // single-target entry points take the same trailing flag; a creation or rename outside
    // the project has to be confirmable too, or the prompt would be a dead end.
    Q_INVOKABLE QFuture<QJsonObject> newFolder(const QString& parentDir, const QString& name,
                                               bool confirmed = false);
    Q_INVOKABLE QFuture<QJsonObject> newFile(const QString& parentDir, const QString& name,
                                             bool confirmed = false);
    Q_INVOKABLE QFuture<QJsonObject> renameEntry(const QString& path, const QString& newName,
                                                 bool confirmed = false);
    Q_INVOKABLE QFuture<QJsonObject> removeEntries(const QString& pathsJson,
                                                   bool confirmed = false);
    Q_INVOKABLE QFuture<QJsonObject> pasteEntries(const QString& pathsJson,
                                                  const QString& targetDir, bool move,
                                                  bool confirmed = false);
    Q_INVOKABLE bool copyPathToClipboard(const QString& pathsJson);
    Q_INVOKABLE void revealPath(const QString& path);
    Q_INVOKABLE void openPath(const QString& path);

    // Hand `paths` to the OS as a real drag, so the user can drop a file straight into
    // Explorer, another app, or a mail composer.
    //
    // The page cancels Blink's own drag before calling this. What a browser puts on the
    // wire for a file drag is a text/uri-list, and Qt WebEngine does not turn that into the
    // Windows CF_HDROP that Explorer reads -- the drop would land as nothing. Going through
    // QDrag instead makes the operating system's own file transfer do the work, and pins
    // the allowed action to CopyAction so a drag can never move a file out of the project.
    //
    // BLOCKING BY DESIGN, and the one deliberate exception to the rule above: QDrag::exec()
    // re-enters the event loop and does not return until the drop is finished. This mirrors
    // what Qt WebEngine itself does in its own StartDragging handler, and it is why the
    // call must arrive while the mouse button is still down (a drag started with no button
    // held is cancelled immediately by OLE). The window is not frozen -- exec() pumps
    // events; it is only this call that does not return yet.
    Q_INVOKABLE void beginNativeDrag(const QString& pathsJson);

    // ── Panel mode / state (persistence is AIChatDialog's; this is the front-end view) ──
    Q_INVOKABLE QJsonObject getPanelState();
    Q_INVOKABLE void setPanelOpen(bool open);
    Q_INVOKABLE void setPanelTab(const QString& tab);
    Q_INVOKABLE void setPanelWidth(int width);
    Q_INVOKABLE void setPanelMode(const QString& mode);

    // Called by AIChatDialog when the authoritative state changes (login gate, mode
    // switch, splitter restore). Pushes panelStateChanged and re-gates the watcher.
    void applyPanelState(const QString& mode, bool open, int width, const QString& tab);
    // Watcher gating: enabled only in Web mode with the panel visible and a user logged in.
    void setWatchEnabled(bool enabled);
    // Precise invalidation for changes this process caused itself (agent wrote a file,
    // an operation through this bridge). Never routed through the watcher.
    void invalidateDirs(const QStringList& dirs, bool immediate = false);
    // The active session's change tracker emitted fileChangesUpdated. Wired in the
    // constructor to the render's fileChangesUpdated signal, which is the session-aware
    // relay (AIChatRender::setFileChangeSource disconnects the previous session's tracker,
    // so a background session cannot poke the foreground overview).
    void notifyRecentEditsChanged();

Q_SIGNALS:
    // { dirs: [{path, exists}], overflow: bool, source: "watch"|"self"|"remote" }
    // overflow=true means "more than 64 directories changed at once" -- the front end
    // should stop patching and rebuild the whole tree instead.
    void dirsChanged(const QJsonObject& batch);
    // The repository's HEAD or index changed, so the changes view is stale. Emitted for
    // writes made by *other* processes (a terminal, another IDE, a git client) as well as
    // this one -- those are exactly the ones nothing else in the app can see. Pairing this
    // with GitManager::refreshStatusAsync() is what makes the refresh immediate rather than
    // "immediate unless a status fetch happened in the last 2 seconds".
    void gitStateChanged();
    void panelStateChanged(const QJsonObject& state);
    void recentEditsChanged();
    // Requests for AIChatDialog to act (it owns the splitter and the persisted keys).
    void panelOpenRequested(bool open);
    void panelTabRequested(const QString& tab);
    void panelWidthRequested(int width);
    void panelModeRequested(const QString& mode);

private:
    // Run `work` on workspaceIoPool() and resolve the returned future with its payload.
    // The invalidation is applied on the GUI thread *before* the future completes, so the
    // page can never observe "the operation finished" while the tree still holds the
    // pre-operation listing (the same ordering GitManager uses for its cache invalidation).
    //
    // An answer that needs no file-system work (a refusal, an empty selection) still goes
    // through here rather than being returned as an already-finished future: QWebChannel
    // resolves the response from the future's finished notification, and taking the one
    // code path that is proven to deliver it beats saving a thread hop on an error branch.
    QFuture<QJsonObject> dispatchIo(std::function<WorkspaceBridgeDetail::IoOutcome()> work);

    // Debounced batch collection. The watcher fires once per affected path and a git
    // checkout can touch hundreds of them, so bursts are merged before reaching the page.
    void enqueueChangedDir(const QString& dir);
    // Flush the directory batch into dirsChanged and, if the repository moved, invalidate
    // GitManager's status cache and emit gitStateChanged.
    void flushPending();
    // Reconcile the watcher's path list with the front end's expansion set.
    void syncWatchPaths();
    void notifyChanged(const QStringList& dirs, bool immediate, const QString& source);
    // A watched regular file changed. Only the repository files are watched as files.
    void onWatchedFileChanged(const QString& path);
    bool isGitWatchPath(const QString& path) const;
    // Absolute paths of the repository files worth watching; empty when not a repository.
    QStringList gitWatchPaths();
    // Resolve (and cache) the repository's git directory for the current project root.
    void resolveGitDir();

    QString projectRoot();
    bool isRemoteProject();
    QSharedPointer<IRemoteFileSystem> remoteFsFor(const QString& path);

private Q_SLOTS:
    // The render's fileChangesUpdated relay. Only exists because the signal is declared on
    // AIChatRender (MarkdownRender.dll) and this translation unit deliberately does not
    // include that header just for one connect; the string-based connect resolves it at
    // run time against the object we are already parented to.
    void onSourceFileChangesUpdated();

private:
    QPointer<AIChatDialog> _owner;
    QFileSystemWatcher* _watcher{nullptr};
    QTimer* _debounce{nullptr};
    // Separate from _debounce: directory notifications and "recently edited" notifications
    // leave through different signals, and a burst of tool writes fires the latter far more
    // often than the former -- each one costs the page a synchronous recentEdits() call.
    // NOT the same timer as _debounce because flushing one must not imply the other.
    QTimer* _recentEditsDebounce{nullptr};
    QSet<QString> _expandedDirs;   // watch set == front end's expansion set (non-recursive)
    QSet<QString> _pendingDirs;    // debounced, not yet broadcast
    bool _watchEnabled{false};

    // A repository write is waiting for the merge window. Kept apart from _pendingDirs
    // because the two exit through different signals.
    bool _gitDirty{false};
    // Resolved once per project root. Empty means "not a repository" *or* "not resolved
    // yet": an empty answer is deliberately not cached *for long*, since `git init` can
    // create a repository in a project that had none. The walk up to the volume root is
    // dozens of stats, and this used to run on every expand/collapse and every
    // getWatchState() call, so a negative result is now remembered for kGitProbeTtlMs
    // instead of costing 64 directory probes each time.
    QString _gitDir;
    QString _gitCacheRoot;
    qint64 _gitProbeMs{0};

    // No "am I still alive" flag, deliberately: an in-flight mutation captures neither this
    // object nor a QPointer to it (the worker only produces a value), and the watcher that
    // collects that value is a child of this, so its handler cannot outlive us. Destroying
    // this object therefore just releases the pending promise -- memory-safe, and a live
    // page cannot be waiting on it, since the page lives in the same render we are a child of.

    // Mirror of the authoritative panel state; AIChatDialog owns the real values.
    QString _mode{QStringLiteral("web")};
    bool _open{true};
    int _width{280};
    QString _tab{QStringLiteral("files")};
};

#endif // WORKSPACEBRIDGE_H
