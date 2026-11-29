#include "WorkspaceFileOps.h"
#include "AIChatHelper.h"
#include "WorkspaceFsUtil.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStringList>

namespace WorkspaceFileOps {
namespace {

QString msg(const char* text)
{
    return QCoreApplication::translate("WorkspaceFileOps", text);
}

QString withArg(const char* text, const QString& arg)
{
    return QCoreApplication::translate("WorkspaceFileOps", text).arg(arg);
}

bool isWindowsReservedName(const QString& baseName)
{
    static const QStringList s_reserved = {
        QStringLiteral("CON"), QStringLiteral("PRN"), QStringLiteral("AUX"),
        QStringLiteral("NUL"), QStringLiteral("COM1"), QStringLiteral("COM2"),
        QStringLiteral("COM3"), QStringLiteral("COM4"), QStringLiteral("COM5"),
        QStringLiteral("COM6"), QStringLiteral("COM7"), QStringLiteral("COM8"),
        QStringLiteral("COM9"), QStringLiteral("LPT1"), QStringLiteral("LPT2"),
        QStringLiteral("LPT3"), QStringLiteral("LPT4"), QStringLiteral("LPT5"),
        QStringLiteral("LPT6"), QStringLiteral("LPT7"), QStringLiteral("LPT8"),
        QStringLiteral("LPT9"),
    };
    return s_reserved.contains(baseName.toUpper());
}

bool copyRecursive(const QString& src, const QString& dst, QString* error)
{
    const QFileInfo si(src);
    if (!si.exists()) {
        *error = withArg("Path not found: %1", src);
        return false;
    }
    if (si.isDir()) {
        if (!QDir().mkpath(dst)) {
            *error = withArg("Cannot create folder: %1", dst);
            return false;
        }
        const QFileInfoList entries = QDir(src).entryInfoList(
            QDir::NoDotAndDotDot | QDir::Dirs | QDir::Files | QDir::Hidden | QDir::System,
            QDir::DirsFirst | QDir::Name);
        for (const QFileInfo& e : entries) {
            const QString childDst = dst + QLatin1Char('/') + e.fileName();
            if (!copyRecursive(e.absoluteFilePath(), childDst, error))
                return false;
        }
        return true;
    }
    // Symlinks are copied as their target content: the panel never creates links, so
    // preserving them would add a mode nothing in the UI can produce.
    if (!QFile::copy(src, dst)) {
        *error = withArg("Cannot copy %1", src);
        return false;
    }
    return true;
}

bool removePath(const QString& path, QString* error)
{
    const QFileInfo fi(path);
    if (!fi.exists() && !fi.isSymLink())
        return true;    // already gone: deleting is idempotent
    if (fi.isDir() && !fi.isSymLink()) {
        if (!QDir(path).removeRecursively()) {
            *error = withArg("Cannot delete folder: %1", path);
            return false;
        }
        return true;
    }
    if (!QFile::remove(path)) {
        *error = withArg("Cannot delete file: %1", path);
        return false;
    }
    return true;
}

} // namespace

WriteScope classifyPath(const QString& path, const QString& projectRoot, bool remote)
{
    if (path.trimmed().isEmpty())
        return WriteScope::Forbidden;
    if (remote) {
        // Remote mode is read-only in the panel. Reporting Forbidden (rather than Outside)
        // keeps the caller from offering a confirmation prompt for something that has no
        // write backend at all.
        return WriteScope::Forbidden;
    }
    if (AIChatHelper::isSystemDirectory(path, false))
        return WriteScope::Forbidden;
    if (AIChatHelper::isInAppDataOrTempDir(path, false))
        return WriteScope::Inside;
    if (!projectRoot.trimmed().isEmpty()
        && WorkspaceFsUtil::isUnderDir(projectRoot.trimmed(), path, false))
        return WriteScope::Inside;
    return WriteScope::Outside;
}

bool isValidEntryName(const QString& name)
{
    const QString t = name.trimmed();
    if (t.isEmpty() || t == QLatin1String(".") || t == QLatin1String(".."))
        return false;
    // Separators would let a name escape the parent directory; the rest cannot round-trip
    // through the Windows filesystem.
    static const QString s_invalid = QStringLiteral("\\/:*?\"<>|");
    for (const QChar c : t) {
        if (s_invalid.contains(c) || c.unicode() < 0x20)
            return false;
    }
    // Trailing dot/space are silently stripped by Windows, so the created entry would not
    // match the name the user typed.
    if (t.endsWith(QLatin1Char('.')) || t.endsWith(QLatin1Char(' ')))
        return false;
    const QString base = QFileInfo(t).completeBaseName();
    if (isWindowsReservedName(base))
        return false;
    return true;
}

OpResult createFolder(const QString& parentDir, const QString& name)
{
    OpResult r;
    const QString trimmed = name.trimmed();
    if (!isValidEntryName(trimmed)) {
        r.error = msg("Invalid name");
        return r;
    }
    QDir dir(parentDir);
    if (!dir.exists()) {
        r.error = withArg("Folder not found: %1", parentDir);
        return r;
    }
    const QString target = QDir::cleanPath(dir.filePath(trimmed));
    if (QFileInfo::exists(target)) {
        r.error = withArg("'%1' already exists", trimmed);
        return r;
    }
    if (!dir.mkpath(trimmed)) {
        r.error = withArg("Cannot create folder: %1", target);
        return r;
    }
    r.ok = true;
    r.path = target;
    r.affected << target;
    return r;
}

OpResult createFile(const QString& parentDir, const QString& name)
{
    OpResult r;
    const QString trimmed = name.trimmed();
    if (!isValidEntryName(trimmed)) {
        r.error = msg("Invalid name");
        return r;
    }
    QDir dir(parentDir);
    if (!dir.exists()) {
        r.error = withArg("Folder not found: %1", parentDir);
        return r;
    }
    const QString target = QDir::cleanPath(dir.filePath(trimmed));
    if (QFileInfo::exists(target)) {
        r.error = withArg("'%1' already exists", trimmed);
        return r;
    }
    QFile f(target);
    if (!f.open(QIODevice::WriteOnly)) {
        r.error = withArg("Cannot create file: %1", target);
        return r;
    }
    f.close();
    r.ok = true;
    r.path = target;
    r.affected << target;
    return r;
}

OpResult renameEntry(const QString& path, const QString& newName)
{
    OpResult r;
    const QString trimmed = newName.trimmed();
    const QFileInfo fi(path);
    if (!fi.exists() && !fi.isSymLink()) {
        r.error = withArg("Path not found: %1", path);
        return r;
    }
    if (!isValidEntryName(trimmed)) {
        r.error = msg("Invalid name");
        return r;
    }
    if (trimmed == fi.fileName()) {
        // Nothing to do, but not an error: the front end treats ok as "refresh this level".
        r.ok = true;
        r.path = QDir::cleanPath(fi.absoluteFilePath());
        return r;
    }
    const QString target = QDir::cleanPath(fi.absolutePath() + QLatin1Char('/') + trimmed);
    if (QFileInfo::exists(target)) {
        r.error = withArg("'%1' already exists", trimmed);
        return r;
    }
    // Windows rename cannot cross volumes; fall back to copy+delete so a move from another
    // drive still works instead of failing silently.
    if (QFile::rename(fi.absoluteFilePath(), target)) {
        r.ok = true;
        r.path = target;
        r.affected << target;
        return r;
    }
    QString err;
    if (copyRecursive(fi.absoluteFilePath(), target, &err) && removePath(fi.absoluteFilePath(), &err)) {
        r.ok = true;
        r.path = target;
        r.affected << target;
        return r;
    }
    r.error = err.isEmpty() ? withArg("Cannot rename to '%1'", trimmed) : err;
    return r;
}

OpResult removeEntries(const QStringList& paths)
{
    OpResult r;
    if (paths.isEmpty()) {
        r.error = msg("Nothing selected");
        return r;
    }
    for (const QString& p : paths) {
        if (p.trimmed().isEmpty())
            continue;
        QString err;
        if (!removePath(p, &err)) {
            r.error = err;
            // Report what was already deleted so the caller can still refresh those levels.
            return r;
        }
        r.affected << p;
    }
    r.ok = true;
    return r;
}

OpResult copyEntries(const QStringList& paths, const QString& targetDir, bool move)
{
    OpResult r;
    if (paths.isEmpty()) {
        r.error = msg("Nothing selected");
        return r;
    }
    QDir target(targetDir);
    if (!target.exists()) {
        r.error = withArg("Folder not found: %1", targetDir);
        return r;
    }

    for (const QString& src : paths) {
        if (src.trimmed().isEmpty())
            continue;
        const QFileInfo si(src);
        if (!si.exists() && !si.isSymLink()) {
            r.error = withArg("Path not found: %1", src);
            return r;
        }
        // Guard against copying a directory into itself or into its own subtree, which
        // would recurse until the disk fills up.
        if (si.isDir() && WorkspaceFsUtil::isUnderDir(src, targetDir, false)) {
            r.error = withArg("Cannot copy '%1' into itself", si.fileName());
            return r;
        }
        const QString wanted = target.filePath(si.fileName());
        QString dst = wanted;
        if (QFileInfo::exists(dst)) {
            dst = uniqueTargetPath(targetDir, si.fileName());
            r.conflicts << si.fileName();
        }
        QString err;
        if (move) {
            if (QFile::rename(si.absoluteFilePath(), dst)) {
                r.affected << dst;
                continue;
            }
            if (!copyRecursive(si.absoluteFilePath(), dst, &err)) {
                r.error = err;
                return r;
            }
            if (!removePath(si.absoluteFilePath(), &err)) {
                r.error = err;
                return r;
            }
            r.affected << dst;
            continue;
        }
        if (!copyRecursive(si.absoluteFilePath(), dst, &err)) {
            r.error = err;
            return r;
        }
        r.affected << dst;
    }
    r.ok = true;
    if (!r.affected.isEmpty())
        r.path = r.affected.last();
    return r;
}

QString uniqueTargetPath(const QString& targetDir, const QString& fileName)
{
    const QString base = QFileInfo(fileName).completeBaseName();
    const QString ext = QFileInfo(fileName).suffix();
    for (int i = 1; i < 10000; ++i) {
        const QString candidate = ext.isEmpty()
            ? QStringLiteral("%1_%2").arg(base).arg(i)
            : QStringLiteral("%1_%2.%3").arg(base).arg(i).arg(ext);
        const QString full = QDir::cleanPath(targetDir + QLatin1Char('/') + candidate);
        if (!QFileInfo::exists(full))
            return full;
    }
    return QDir::cleanPath(targetDir + QLatin1Char('/') + fileName);
}

} // namespace WorkspaceFileOps
