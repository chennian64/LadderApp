#ifndef FILESNAPSHOTMANAGER_H
#define FILESNAPSHOTMANAGER_H

#include <QObject>
#include <QString>
#include <QByteArray>
#include "MVAIChat_global.h"

/// 管理「单文件原始内容」的增量快照：工具改文件前存一份 <id>.json（path → base64），
/// undo/撤销时按 id 取回。整份工作区快照（saveSnapshot / restoreFromSnapshots /
/// purgeOrphanSnapshots）只服务于已移除的 `/rewind` 命令，已一并删除。
class MVAICHAT_EXPORT FileSnapshotManager : public QObject
{
    Q_OBJECT
public:
    explicit FileSnapshotManager(QObject *parent = nullptr) : QObject(parent) {}

    // ── 配置 ──
    void setSnapDir(const QString& dir) { _snapDir = dir; }
    QString snapDir() const { return _snapDir; }

    // ── 增量快照 ──

    /// 保存增量快照：只保存指定文件的原始内容
    /// @param snapshotId  快照标识（如 "fs_<timestamp>_<counter>"）
    /// @param filePath   被修改的文件路径
    /// @param originalContent  修改前的原始内容
    /// @return 成功返回 true
    bool saveIncrementalSnapshot(const QString& snapshotId,
                                 const QString& filePath,
                                 const QByteArray& originalContent);

    /// 读取增量快照中指定文件的原始内容
    /// @param snapshotId  快照标识
    /// @param filePath    要读取的文件路径（快照 JSON 中的 key）
    /// @return 原始内容，未找到则返回空 QByteArray
    QByteArray loadIncrementalSnapshot(const QString& snapshotId,
                                       const QString& filePath) const;

    /// 删除指定的增量快照文件
    /// @param snapshotId  快照标识
    /// @return 成功返回 true
    bool removeIncrementalSnapshot(const QString& snapshotId);

private:
    QString _snapDir;
};

#endif // FILESNAPSHOTMANAGER_H
