#ifndef GITCHECKPOINTSERVICE_H
#define GITCHECKPOINTSERVICE_H

#include <QString>
#include <QStringList>
#include <QVector>
#include <QSet>
#include <QJsonObject>
#include "MVAIChat_global.h"

/// 一次工作区快照（对齐 ZCode `GitCheckpointMeta`）。
///
/// 快照不落在任何分支上：用独立 GIT_INDEX_FILE 把工作区写成 tree，再
/// `commit-tree` 造一个游离 commit，最后挂到 `refs/mvision/checkpoints/<wsHash>/<id>`。
/// 因此它不会动用户的 index / HEAD / stash，删除 ref 即回收。
struct MVAICHAT_EXPORT GitCheckpoint {
    QString checkpointId;
    QString workspacePath;        ///< 工程根（绝对路径，已 clean）
    QString repoRoot;             ///< git 仓库根
    QString workspaceInRepoPath;  ///< 工程根相对仓库根的 pathspec（"." 表示就是仓库根）
    QString refName;              ///< refs/mvision/checkpoints/<hash>/<id>
    QString commitOid;            ///< 快照 commit（游离）
    qint64  createdAt{0};

    bool isValid() const { return !commitOid.isEmpty() && !repoRoot.isEmpty(); }
    QJsonObject toJson() const;
    static GitCheckpoint fromJson(const QJsonObject& obj);
};

/// from → to 之间的一条改动（含义同 `git diff --name-status`）。
struct MVAICHAT_EXPORT GitCheckpointFile {
    QString path;              ///< 绝对路径（重命名时是 to 侧的新路径）
    QString repoRelativePath;  ///< 相对仓库根
    QString originalPath;      ///< 重命名时的 from 侧旧路径（绝对），其余为空
    QString kind;              ///< added / modified / deleted / renamed
    int added{0};
    int removed{0};

    QJsonObject toJson() const;
};

/// 冲突（对齐 ZCode `collectWorkspaceConflicts` 的四种 reason）。
struct MVAICHAT_EXPORT GitCheckpointConflict {
    QString path;    ///< 绝对路径
    QString reason;  ///< content-mismatch / missing-in-worktree / unexpected-file-in-worktree / type-mismatch
    QJsonObject toJson() const;
};

/// 基于 git tree 的工作区快照与回滚（ZCode `createGitCheckpointRepo` 的等价实现）。
///
/// 语义与 ZCode 一致：回退不是「按文件撤销补丁」，而是把 from..to 之间被改过的
/// 路径整份恢复成 to 的内容。因此同一个文件跨多轮被改、文件被删除/重命名、
/// 二进制文件，都能回到确定的某一轮边界；代价是工程必须是 git 仓库。
class MVAICHAT_EXPORT GitCheckpointService
{
public:
    /// git 可执行文件；找不到返回空串（调用方据此判定不可用）
    static QString gitExecutable();
    static bool gitAvailable();

    /// 解析工程所在的 git 仓库。失败时 error 带原因（git 不可用 / 不在仓库内）
    static bool resolveWorkspace(const QString& workspacePath, GitCheckpoint* info,
                                 QString* error = nullptr);

    /// 给工作区打一个快照。checkpointId 由调用方给（必须能安全出现在 ref 里）
    static bool create(const QString& workspacePath, const QString& checkpointId,
                       GitCheckpoint* out, QString* error = nullptr);

    /// from → to 的改动清单（含重命名与行数统计）
    static bool diff(const GitCheckpoint& from, const GitCheckpoint& to,
                     QVector<GitCheckpointFile>* files, QString* error = nullptr);

    /// 把 from..to 之间改过的文件恢复成 to 的样子。
    /// 有冲突（文件被外部改过/缺失/类型不符）时：force=false **整批不动**（对齐 ZCode
    /// `canApply` 硬闸），冲突走 conflicts 带回、restoredPaths 为空；force=true 连冲突
    /// 一起恢复（与 ZCode 的 force 同义）。
    /// 中途失败按 journal 补偿回操作前（对齐 ZCode file-rewind），不留半回退工作区。
    static bool restore(const GitCheckpoint& from, const GitCheckpoint& to, bool force,
                        QStringList* restoredPaths, QVector<GitCheckpointConflict>* conflicts,
                        QString* error = nullptr);

    /// 删除 ref（回收快照；对象留给 git gc）
    static bool removeRef(const GitCheckpoint& ckpt, QString* error = nullptr);

    /// 只做冲突探测，不写文件（预览用）
    static bool probeConflicts(const GitCheckpoint& from, const QVector<GitCheckpointFile>& files,
                               QVector<GitCheckpointConflict>* conflicts,
                               QString* error = nullptr);

    /// absPaths 里被 .gitignore 排除、且当前未被跟踪的那些（原样返回传进来的写法）。
    /// 这类文件不在任何快照里 —— 回退既恢复不了也删不掉，界面据此单独列一组。
    static QStringList ignoredPaths(const GitCheckpoint& ckpt, const QStringList& absPaths,
                                    QString* error = nullptr);

    /// 删掉该工作区名下「不在 liveRefNames 里、且创建超过 minAgeSeconds 秒」的 ref。
    /// 孤儿清理：一条 ref 保活一整棵快照树，会话删了不回收等于仓库只增不减。
    /// 保留 create 到 saveChat 之间的在途快照（时间窗），返回删除条数，出错返回 -1。
    static int pruneRefs(const QString& workspacePath, const QSet<QString>& liveRefNames,
                         int minAgeSeconds, QString* error = nullptr);
};

#endif // GITCHECKPOINTSERVICE_H
