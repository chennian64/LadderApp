#ifndef BACKUPMANAGER_H
#define BACKUPMANAGER_H
#include <QObject>
#include <QString>
#include <QStringList>
#include "mddefines.h"

struct BackupResult {
    bool success{false};
    QString backupPath;
    QString errorMessage;
};

class MDLIB_EXPORT BackupManager : public QObject {
    Q_OBJECT
public:
    explicit BackupManager(QObject *parent = nullptr);

    BackupResult createBackup(const QString& filePath);
    bool verifyBackup(const QString& originalPath, const QString& backupPath);

    QList<BackupResult> backupForRefactor(const QStringList& files);

    static bool isBuildArtifact(const QString& filePath);

private:
    QString generateBackupPath(const QString& filePath);
    bool checkDiskSpace(const QStringList& files);
};
#endif
