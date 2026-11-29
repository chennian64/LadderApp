#include "FileSnapshotManager.h"
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QDebug>

bool FileSnapshotManager::saveIncrementalSnapshot(const QString& snapshotId,
                                                    const QString& filePath,
                                                    const QByteArray& originalContent)
{
    if (filePath.isEmpty() || originalContent.isEmpty()) {
        qDebug() << "[FileSnapshotManager] saveIncrementalSnapshot: empty filePath or content, skipping";
        return false;
    }
    if (_snapDir.isEmpty()) {
        qWarning() << "[FileSnapshotManager] saveIncrementalSnapshot: snapDir not set";
        return false;
    }

    QDir().mkpath(_snapDir);

    // 如果已有同名快照文件，先加载再追加；否则新建
    QString snapFile = _snapDir + QStringLiteral("/") + snapshotId + QStringLiteral(".json");
    QJsonObject snap;

    // 尝试加载已有的快照文件，合并内容
    QFile existingSf(snapFile);
    if (existingSf.exists() && existingSf.open(QIODevice::ReadOnly)) {
        auto doc = QJsonDocument::fromJson(existingSf.readAll());
        existingSf.close();
        if (doc.isObject())
            snap = doc.object();
    }

    // 保存原始内容（base64编码）
    snap[filePath] = QString::fromLatin1(originalContent.toBase64());

    QFile sf(snapFile);
    if (sf.open(QIODevice::WriteOnly)) {
        sf.write(QJsonDocument(snap).toJson(QJsonDocument::Compact));
        sf.close();
        return true;
    }
    qWarning() << "[FileSnapshotManager] failed to write incremental snapshot" << snapFile;
    return false;
}

bool FileSnapshotManager::removeIncrementalSnapshot(const QString& snapshotId)
{
    if (snapshotId.isEmpty() || _snapDir.isEmpty()) return false;
    QString snapFile = _snapDir + QStringLiteral("/") + snapshotId + QStringLiteral(".json");
    if (QFile::exists(snapFile)) {
        bool ok = QFile::remove(snapFile);
        if (ok)
            qDebug() << "[FileSnapshotManager] removed incremental snapshot" << snapFile;
        return ok;
    }
    return false;
}

QByteArray FileSnapshotManager::loadIncrementalSnapshot(const QString& snapshotId,
                                                         const QString& filePath) const
{
    if (snapshotId.isEmpty() || filePath.isEmpty() || _snapDir.isEmpty())
        return {};
    QString snapFile = _snapDir + QStringLiteral("/") + snapshotId + QStringLiteral(".json");
    QFile f(snapFile);
    if (!f.exists() || !f.open(QIODevice::ReadOnly))
        return {};
    auto doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    if (!doc.isObject())
        return {};
    QJsonObject obj = doc.object();
    if (!obj.contains(filePath))
        return {};
    return QByteArray::fromBase64(obj[filePath].toString().toLatin1());
}
