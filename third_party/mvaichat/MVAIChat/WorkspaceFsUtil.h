#ifndef WORKSPACEFSUTIL_H
#define WORKSPACEFSUTIL_H

#include <QJsonObject>
#include <QSharedPointer>
#include <QString>
#include <QStringList>

class IRemoteFileSystem;
class FileToolEngine;

// Shared filesystem primitives for the workspace panel bridge.
//
// Two callers rely on this file and they must never disagree about what a directory
// contains: the Web panel bridge (WorkspaceBridge) and the QFileSystemWatcher that keeps
// it in sync. The ignore policy therefore lives here once, not in either caller.
namespace WorkspaceFsUtil {

// Single-layer listing cap. Same spirit as AIChatHelper::kDirTreeMaxEntries, but the flat
// list is consumed incrementally by the front end, so a slightly larger window is safe.
constexpr int kMaxEntriesPerDir = 500;

// "Heavy directory" ignore policy: build outputs, package caches, VCS internals. These are
// the trees that turn one refresh into tens of thousands of stat calls, and watching them
// produces event storms that drown the real changes.
//
// Scope is deliberately narrow -- only *directory names* are matched. Dot files and
// user-defined name filters stay on the front end so there is exactly one place where
// visibility rules are decided (two filters would drift apart immediately).
bool isIgnoredDirName(const QString& name);

// True when the entry (given its name and directory flag) should be skipped entirely by
// the lister. Files are never filtered here: a file whose name matches a heavy directory
// name (a file literally called "build") is a legitimate entry.
bool isIgnoredEntry(const QString& name, bool isDir);

// One level of a local directory.
// { ok, exists, isDir, path, truncated, entries: [
//     { name, path, type: "file"|"directory", size, mtime, isSymlink, hidden } ] }
// `truncated` means the level held more than kMaxEntriesPerDir entries.
QJsonObject listLocalDirectory(const QString& dirPath);

// Same shape as listLocalDirectory, backed by SFTP instead of QDir.
// remote->listDir() blocks on a network round trip and RemoteFileSystem refuses to run on
// the GUI thread, so this must only ever be called from a worker thread.
QJsonObject listRemoteDirectory(const QSharedPointer<IRemoteFileSystem>& remote,
                                const QString& dirPath);

// The directory that a create/paste/rename bookkeeping step should treat as the parent.
// Empty input yields an empty string (callers must not turn that into the process CWD).
QString parentDirOf(const QString& path);

// Last path component, with the same tolerance as parentDirOf for trailing separators.
QString fileNameOf(const QString& path);

// Comparison key for "are these two paths the same directory?" questions. Case folding is
// applied only on case-insensitive filesystems.
QString pathKey(const QString& path, bool remote = false);

// True when `child` is `dir` itself or lives underneath it. Uses separator-aware matching
// so "/a/bc" is not treated as a child of "/a/b".
bool isUnderDir(const QString& dir, const QString& child, bool remote = false);

} // namespace WorkspaceFsUtil

#endif // WORKSPACEFSUTIL_H
