#ifndef FILECHANGEENTRY_H
#define FILECHANGEENTRY_H
#include <QString>
#include <QByteArray>
#include <QJsonObject>
#include <QJsonArray>
#include "MVAIChat_global.h"

struct MVAICHAT_EXPORT FileChangeEntry {
    QString filePath;
    int addedLines{0};
    int deletedLines{0};
    QByteArray originalContent;
    QByteArray modifiedContentHash;
    qint64 timestamp{0};
    bool hasOriginalSnapshot{false};
    bool wasCreated{false};       // true: 新建文件（回滚时删除）；false: 编辑已有文件（回滚时恢复原始内容）
    bool accepted{false};        // true: 用户已接受此改动，前端不再显示，但 rewind 仍可撤销
    int historyIndex{-1};
    QString snapshotId;  // 关联的增量快照ID（fs_前缀），用于磁盘清理和恢复

    QJsonObject toJson() const {
        QJsonObject obj;
        obj["filePath"] = filePath;
        obj["addedLines"] = addedLines;
        obj["deletedLines"] = deletedLines;
        obj["timestamp"] = timestamp;
        obj["hasOriginalSnapshot"] = hasOriginalSnapshot;
        obj["wasCreated"] = wasCreated;
        obj["accepted"] = accepted;
        obj["historyIndex"] = historyIndex;
        if (!snapshotId.isEmpty())
            obj["snapshotId"] = snapshotId;
        if (!modifiedContentHash.isEmpty())
            obj["modifiedContentHash"] = QString::fromLatin1(modifiedContentHash.toHex());
        return obj;
    }

    static FileChangeEntry fromJson(const QJsonObject& obj) {
        FileChangeEntry e;
        e.filePath = obj["filePath"].toString();
        e.addedLines = obj["addedLines"].toInt(0);
        e.deletedLines = obj["deletedLines"].toInt(0);
        e.timestamp = obj["timestamp"].toInteger(0);
        e.hasOriginalSnapshot = obj["hasOriginalSnapshot"].toBool(false);
        e.wasCreated = obj["wasCreated"].toBool(false);
        e.accepted = obj["accepted"].toBool(false);
        e.historyIndex = obj["historyIndex"].toInt(-1);
        e.snapshotId = obj["snapshotId"].toString();
        e.modifiedContentHash = QByteArray::fromHex(obj["modifiedContentHash"].toString().toLatin1());
        return e;
    }
};
#endif
