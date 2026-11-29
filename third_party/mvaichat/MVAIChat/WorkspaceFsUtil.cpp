#include "WorkspaceFsUtil.h"
#include "IRemoteFileSystem.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QSet>
#include <algorithm>

namespace WorkspaceFsUtil {
namespace {

// Directory names that are never worth listing. Kept as an exact-match set on purpose: a
// substring or glob rule would start hiding legitimate user folders ("builds", "debugging").
const QSet<QString>& ignoredDirNames()
{
    static const QSet<QString> s_names = {
        QStringLiteral("build"),
        QStringLiteral("Build"),
        QStringLiteral("out"),
        QStringLiteral("node_modules"),
        QStringLiteral(".vs"),
        QStringLiteral(".vscode-server"),
        QStringLiteral("__pycache__"),
        QStringLiteral(".pytest_cache"),
        QStringLiteral("CMakeFiles"),
        QStringLiteral("Debug"),
        QStringLiteral("Release"),
        QStringLiteral("x64"),
        QStringLiteral("obj"),
        QStringLiteral("bin"),
    };
    return s_names;
}

QJsonObject mtimeJson(qint64 msecs)
{
    if (msecs <= 0)
        return QJsonObject{};
    return QJsonObject{
        {QStringLiteral("mtime"),
         QDateTime::fromMSecsSinceEpoch(msecs).toString(Qt::ISODate)}};
}

QString normalizedPath(const QString& path)
{
    if (path.trimmed().isEmpty())
        return QString();
    // Local paths only: QDir::cleanPath keeps the drive letter and separators in the form
    // the rest of the app already uses (QFileSystemModel reports the same spelling).
    return QDir::cleanPath(path);
}

} // namespace

bool isIgnoredDirName(const QString& name)
{
    if (name.isEmpty())
        return false;
    if (ignoredDirNames().contains(name))
        return true;
    // VCS internals are handled by the name set above for ".git"; the object store is
    // additionally matched here because callers pass the leaf name only.
    if (name == QLatin1String(".git"))
        return true;
    return false;
}

bool isIgnoredEntry(const QString& name, bool isDir)
{
    if (!isDir)
        return false;
    if (name == QLatin1String(".") || name == QLatin1String(".."))
        return true;
    return isIgnoredDirName(name);
}

QJsonObject listLocalDirectory(const QString& dirPath)
{
    QJsonObject out;
    const QString path = normalizedPath(dirPath);
    out.insert(QStringLiteral("path"), path);
    if (path.isEmpty()) {
        out.insert(QStringLiteral("ok"), false);
        out.insert(QStringLiteral("exists"), false);
        out.insert(QStringLiteral("entries"), QJsonArray{});
        return out;
    }

    QFileInfo dirInfo(path);
    if (!dirInfo.exists() || !dirInfo.isDir()) {
        // A file path or a deleted directory both land here. Distinguishing them lets the
        // front end drop the node instead of showing an empty folder that never fills up.
        out.insert(QStringLiteral("ok"), false);
        out.insert(QStringLiteral("exists"), dirInfo.exists());
        out.insert(QStringLiteral("isDir"), dirInfo.isDir());
        out.insert(QStringLiteral("entries"), QJsonArray{});
        return out;
    }

    QDir dir(path);
    // Hidden entries are included: the front end owns dot-file visibility (it has the
    // "show hidden" toggle), so filtering here would hide them unconditionally.
    const QFileInfoList entries = dir.entryInfoList(
        QDir::NoDotAndDotDot | QDir::Dirs | QDir::Files | QDir::Hidden | QDir::System,
        QDir::DirsFirst | QDir::Name | QDir::IgnoreCase);

    QJsonArray arr;
    int count = 0;
    bool truncated = false;
    for (const QFileInfo& fi : entries) {
        const bool isDir = fi.isDir();
        if (isIgnoredEntry(fi.fileName(), isDir))
            continue;
        if (++count > kMaxEntriesPerDir) {
            truncated = true;
            break;
        }
        QJsonObject node;
        node.insert(QStringLiteral("name"), fi.fileName());
        node.insert(QStringLiteral("path"), fi.absoluteFilePath());
        node.insert(QStringLiteral("type"),
                    isDir ? QStringLiteral("directory") : QStringLiteral("file"));
        node.insert(QStringLiteral("size"), isDir ? 0.0 : static_cast<double>(fi.size()));
        node.insert(QStringLiteral("isSymlink"), fi.isSymLink());
        node.insert(QStringLiteral("hidden"), fi.isHidden());
        const QJsonObject m = mtimeJson(fi.lastModified().toMSecsSinceEpoch());
        for (auto it = m.begin(); it != m.end(); ++it)
            node.insert(it.key(), it.value());
        arr.append(node);
    }

    out.insert(QStringLiteral("ok"), true);
    out.insert(QStringLiteral("exists"), true);
    out.insert(QStringLiteral("isDir"), true);
    out.insert(QStringLiteral("truncated"), truncated);
    out.insert(QStringLiteral("entries"), arr);
    return out;
}

QJsonObject listRemoteDirectory(const QSharedPointer<IRemoteFileSystem>& remote,
                                const QString& dirPath)
{
    QJsonObject out;
    out.insert(QStringLiteral("path"), dirPath);
    if (!remote || dirPath.trimmed().isEmpty()) {
        out.insert(QStringLiteral("ok"), false);
        out.insert(QStringLiteral("exists"), false);
        out.insert(QStringLiteral("entries"), QJsonArray{});
        return out;
    }
    if (!remote->isAvailable()) {
        out.insert(QStringLiteral("ok"), false);
        out.insert(QStringLiteral("exists"), false);
        out.insert(QStringLiteral("offline"), true);
        out.insert(QStringLiteral("entries"), QJsonArray{});
        return out;
    }

    QVector<RemoteDirEntry> entries;
    QString err;
    if (!remote->listDir(dirPath, &entries, &err)) {
        // Unreadable directory (permissions, deleted, dangling symlink) shows up as an
        // empty level rather than a vanished tree -- same call the remote tree builder makes.
        out.insert(QStringLiteral("ok"), false);
        out.insert(QStringLiteral("exists"), true);
        out.insert(QStringLiteral("error"), err);
        out.insert(QStringLiteral("entries"), QJsonArray{});
        return out;
    }

    std::sort(entries.begin(), entries.end(),
              [](const RemoteDirEntry& a, const RemoteDirEntry& b) {
                  if (a.isDir != b.isDir)
                      return a.isDir;   // directories first, matching QDir::DirsFirst
                  return a.name.compare(b.name, Qt::CaseInsensitive) < 0;
              });

    QJsonArray arr;
    int count = 0;
    bool truncated = false;
    for (const RemoteDirEntry& e : entries) {
        if (isIgnoredEntry(e.name, e.isDir))
            continue;
        if (++count > kMaxEntriesPerDir) {
            truncated = true;
            break;
        }
        QJsonObject node;
        node.insert(QStringLiteral("name"), e.name);
        node.insert(QStringLiteral("path"), e.path);
        node.insert(QStringLiteral("type"),
                    e.isDir ? QStringLiteral("directory") : QStringLiteral("file"));
        node.insert(QStringLiteral("size"),
                    e.isDir ? 0.0 : static_cast<double>(qMax<qint64>(0, e.size)));
        node.insert(QStringLiteral("isSymlink"), e.isSymLink);
        node.insert(QStringLiteral("hidden"), e.name.startsWith(QLatin1Char('.')));
        if (e.mtimeSecs > 0) {
            node.insert(QStringLiteral("mtime"),
                        QDateTime::fromSecsSinceEpoch(e.mtimeSecs).toString(Qt::ISODate));
        }
        arr.append(node);
    }

    out.insert(QStringLiteral("ok"), true);
    out.insert(QStringLiteral("exists"), true);
    out.insert(QStringLiteral("isDir"), true);
    out.insert(QStringLiteral("truncated"), truncated);
    out.insert(QStringLiteral("entries"), arr);
    return out;
}

QString parentDirOf(const QString& path)
{
    if (path.trimmed().isEmpty())
        return QString();
    const QFileInfo fi(path);
    const QString parent = fi.absolutePath();
    return parent == QLatin1String(".") ? QString() : parent;
}

QString fileNameOf(const QString& path)
{
    if (path.trimmed().isEmpty())
        return QString();
    return QFileInfo(path).fileName();
}

QString pathKey(const QString& path, bool remote)
{
    QString key = remote ? path : normalizedPath(path);
    if (remote) {
        // POSIX paths are case sensitive and QDir::cleanPath would re-spell "/home/..."
        // as "<drive>:\\home\\..." on Windows, inventing a path that does not exist.
        while (key.size() > 1 && key.endsWith(QLatin1Char('/')))
            key.chop(1);
        return key;
    }
#ifdef Q_OS_WIN
    return key.toLower();
#else
    return key;
#endif
}

bool isUnderDir(const QString& dir, const QString& child, bool remote)
{
    const QString d = pathKey(dir, remote);
    const QString c = pathKey(child, remote);
    if (d.isEmpty() || c.isEmpty())
        return false;
    if (d == c)
        return true;
    if (!c.startsWith(d))
        return false;
    // Separator boundary: "/a/bc" must not count as living under "/a/b".
    return c.at(d.length()) == QLatin1Char('/') || d.endsWith(QLatin1Char('/'));
}

} // namespace WorkspaceFsUtil
