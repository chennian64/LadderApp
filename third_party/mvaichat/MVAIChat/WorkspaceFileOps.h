#ifndef WORKSPACEFILEOPS_H
#define WORKSPACEFILEOPS_H

#include <QString>
#include <QStringList>

// File operations for the workspace panel.
//
// Two entry points share this file on purpose: the QWebChannel bridge (`WorkspaceBridge`)
// and the native `FileManagerPanel`. Both modes stay available to the user (see the Web
// migration plan §4), and two independent implementations of "paste with conflict
// handling" would drift apart within a release. Anything that mutates the filesystem goes
// through here.
namespace WorkspaceFileOps {

// Where a write operation lands, from the user's point of view.
enum class WriteScope {
    Inside,     // active project (or the app's own data / temp roots) -- run it
    Outside,    // somewhere else on this machine -- ask first, then run with confirmed=true
    Forbidden,  // system directory / remote endpoint with no write backend -- refuse
};

struct OpResult {
    bool ok = false;
    // Set when the operation was withheld pending user confirmation. The caller shows a
    // prompt and re-invokes with confirmed=true. Keeping this as a return value instead of
    // popping a modal dialog here is deliberate: these calls arrive over QWebChannel while
    // the GUI thread is inside the IPC call, so a nested modal loop would deadlock the page.
    bool needConfirm = false;
    QString error;          // display-ready failure reason (empty when ok)
    QString path;           // primary affected path (the new name after a rename)
    QStringList affected;   // every path created / moved / removed
    QStringList conflicts;  // names that were auto-renamed to avoid overwriting
};

// Decide whether `path` may be written. `remote` marks a POSIX path on the other end of an
// SSH project: those are classified Forbidden because the panel's remote mode is read-only
// (same rule the native panel's remote menu enforces).
WriteScope classifyPath(const QString& path, const QString& projectRoot, bool remote);

// Reject names that would escape the target directory or are invalid on Windows.
bool isValidEntryName(const QString& name);

OpResult createFolder(const QString& parentDir, const QString& name);
OpResult createFile(const QString& parentDir, const QString& name);
OpResult renameEntry(const QString& path, const QString& newName);
// Recursive for directories, matching the native panel's Delete action.
OpResult removeEntries(const QStringList& paths);
// move=false copies, move=true renames. Existing targets are never overwritten; a colliding
// name becomes "name_1.ext" (identical rule to the native panel's Paste action).
OpResult copyEntries(const QStringList& paths, const QString& targetDir, bool move);

// "name.ext" -> "name_1.ext" until the path is free inside targetDir.
QString uniqueTargetPath(const QString& targetDir, const QString& fileName);

} // namespace WorkspaceFileOps

#endif // WORKSPACEFILEOPS_H
