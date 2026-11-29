#include "BackupManager.h"
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QDateTime>
#include <QStorageInfo>

BackupManager::BackupManager(QObject *parent) : QObject(parent) {}

QString BackupManager::generateBackupPath(const QString& filePath)
{
    QFileInfo fi(filePath);
    QString baseName = fi.completeBaseName();
    QString suffix = fi.suffix();
    QString ts = QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    QString backupName = baseName + QStringLiteral(".") + suffix + QStringLiteral(".bak.") + ts;
    QString projDir = QDir::currentPath();
    QString relPath = fi.absoluteFilePath();
    if (relPath.startsWith(projDir, Qt::CaseInsensitive))
        relPath = relPath.mid(projDir.length() + 1);
    QString backupDir = projDir + QStringLiteral("/.backup/") + QFileInfo(relPath).path();
    QDir().mkpath(backupDir);
    QString fullPath = backupDir + QStringLiteral("/") + backupName;
    int seq = 1;
    while (QFile::exists(fullPath)) {
        fullPath = backupDir + QStringLiteral("/") + backupName + QStringLiteral(".%1").arg(seq++);
    }
    return fullPath;
}

bool BackupManager::isBuildArtifact(const QString& filePath)
{
    static const QStringList buildExts = {
        QStringLiteral("obj"), QStringLiteral("o"), QStringLiteral("pch"),
        QStringLiteral("pdb"), QStringLiteral("ilk"), QStringLiteral("exp"),
        QStringLiteral("lib"), QStringLiteral("dll"), QStringLiteral("exe"),
        QStringLiteral("so"), QStringLiteral("dylib")
    };
    static const QStringList buildDirs = {
        QStringLiteral("/build/"), QStringLiteral("/debug/"), QStringLiteral("/release/"),
        QStringLiteral("/x64/"), QStringLiteral("/Win32/"), QStringLiteral("/.vs/")
    };
    QFileInfo fi(filePath);
    if (buildExts.contains(fi.suffix().toLower()))
        return true;
    QString path = fi.absoluteFilePath().replace('\\', '/');
    for (const auto& d : buildDirs) {
        if (path.contains(d, Qt::CaseInsensitive))
            return true;
    }
    return false;
}

BackupResult BackupManager::createBackup(const QString& filePath)
{
    BackupResult result;
    if (!QFile::exists(filePath)) {
        result.errorMessage = tr("Source file does not exist: %1").arg(filePath);
        return result;
    }
    if (isBuildArtifact(filePath)) {
        result.errorMessage = tr("Skipping build artifact: %1").arg(filePath);
        return result;
    }
    QString backupPath = generateBackupPath(filePath);
    if (!QFile::copy(filePath, backupPath)) {
        result.errorMessage = tr("Backup failed: %1 -> %2").arg(filePath).arg(backupPath);
        return result;
    }
    if (!verifyBackup(filePath, backupPath)) {
        QFile::remove(backupPath);
        result.errorMessage = tr("Backup verification failed: %1").arg(filePath);
        return result;
    }
    result.success = true;
    result.backupPath = backupPath;
    return result;
}

bool BackupManager::verifyBackup(const QString& originalPath, const QString& backupPath)
{
    QFileInfo orig(originalPath);
    QFileInfo bak(backupPath);
    if (!orig.exists() || !bak.exists())
        return false;
    return orig.size() == bak.size();
}

bool BackupManager::checkDiskSpace(const QStringList& files)
{
    qint64 totalSize = 0;
    for (const auto& f : files) {
        QFileInfo fi(f);
        if (fi.exists())
            totalSize += fi.size();
    }
    if (totalSize == 0)
        return true;
    QString backupRoot = QDir::currentPath() + QStringLiteral("/.backup/");
    QStorageInfo storage(backupRoot);
    if (!storage.isValid() || !storage.isReady())
        return true;
    qint64 avail = storage.bytesAvailable();
    return avail >= totalSize * 2;
}

QList<BackupResult> BackupManager::backupForRefactor(const QStringList& files)
{
    QList<BackupResult> results;
    if (!checkDiskSpace(files)) {
        BackupResult err;
        err.errorMessage = tr("Insufficient disk space, cannot create backup");
        results.append(err);
        return results;
    }
    for (const auto& f : files) {
        if (isBuildArtifact(f))
            continue;
        results.append(createBackup(f));
    }
    return results;
}
