#ifndef FILECHANGETRACKER_H
#define FILECHANGETRACKER_H
#include <QObject>
#include <QList>
#include <QString>
#include <QStringList>
#include <QJsonArray>
#include <QReadWriteLock>
#include <QSharedPointer>
#include <QThreadPool>
#include "FileChangeEntry.h"
#include "IRemoteFileSystem.h"
#include "MVAIChat_global.h"

class FileToolEngine;
class FileSnapshotManager;

class MVAICHAT_EXPORT FileChangeTracker : public QObject {
    Q_OBJECT
public:
    explicit FileChangeTracker(FileToolEngine* engine, QObject* parent = nullptr);
    // 析构要等在途的远端撤销做完：工作线程握着的是 m_entries，先死会让它踩空。
    ~FileChangeTracker() override;

    void setSnapshotManager(FileSnapshotManager* mgr) { m_snapMgr = mgr; }

    void trackFileChange(const QString& filePath,
                         const QByteArray& originalContent,
                         int addedLines, int deletedLines,
                         const QByteArray& modifiedContentHash,
                         int historyIndex = -1,
                         const QString& snapshotId = QString(),
                         bool wasCreated = false,
                         bool accepted = false,
                         bool hasOriginalSnapshot = false);

    /// 撤销一个文件。不返回成败：本地是就地做完，远程只是受理（真身在 _ioPool 上跑，
    /// 成败都晚于本函数返回），结果统一由 fileChangesUpdated / undoConflictDetected
    /// 两个信号带回界面。
    Q_INVOKABLE void undoFileChangeAsync(const QString& filePath);
    Q_INVOKABLE void acceptFileChange(const QString& filePath);
    Q_INVOKABLE void acceptAllFileChanges();
    /// 回退到某条消息之后的全部改动。远程工程下同样只"受理"（返回 0），
    /// 本地保持同步返回撤销条数。
    Q_INVOKABLE int undoAllAfterIndex(int historyIndex);
    /// 只摘掉边界之后的记录，**不碰工作区**。给 git checkpoint 回退用：
    /// 文件已经由 git 整份恢复，这里只负责把已回退的条目从列表/落盘里去掉。
    /// keepPaths 里的文件（被 .gitignore 排除、或因冲突没恢复的）留在列表里 ——
    /// 它们没回到目标状态，undo 记录不能跟着一起丢。
    void dropEntriesAfterIndex(int historyIndex, const QStringList& keepPaths = QStringList());
    Q_INVOKABLE void clearAll();
    Q_INVOKABLE void clearEntries();
    Q_INVOKABLE QString getOriginalFileContent(const QString& filePath) const;

    Q_INVOKABLE QJsonArray toJsonArray() const;
    Q_INVOKABLE QJsonArray toJsonArrayFiltered() const;
    /// One lock, one pass, both projections. The group polling path needs "all" and
    /// "pending" for the same tracker every 2s; calling the two getters above would
    /// serialize every entry twice (and take the read lock twice) for the same result.
    void toJsonArrays(QJsonArray* all, QJsonArray* pending) const;
    Q_INVOKABLE QJsonArray listFilesForRewind(int historyIndex) const;
    QList<FileChangeEntry> entries() const;
    bool isEmpty() const;

    void setProjectDir(const QString& dir);
    QString projectDir() const;

    // plan.md Phase 5.1：会话级写锁——同一工程两会话同时改文件时防冲突。
    // 语义：一次仅一个会话可持锁（写工具轮）；同会话重入幂等。
    QString writeLockOwner() const { return m_writeLockOwner; }
    bool acquireWriteLock(const QString& ownerId);
    void releaseWriteLock(const QString& ownerId);

Q_SIGNALS:
    void fileChangesUpdated();
    void undoConflictDetected(const QString& filePath);

private:
    QList<FileChangeEntry> m_entries;
    mutable QReadWriteLock m_rwLock;
    FileToolEngine* m_fileEngine;
    FileSnapshotManager* m_snapMgr{nullptr};
    QString m_projectDir;
    QString m_writeLockOwner;

    // 远端撤销/回退串行排在这一条线程上：既保证 GUI 线程一次都不碰 SFTP，也保证
    // "撤销单个文件"和"回退到某条消息"不会同时改同一个远端文件。
    QThreadPool _ioPool;

    void sortEntries();
    int findEntry(const QString& filePath) const;
    /// 当前工程的后端：null = 本地。撤销/冲突判定都按它分流，一次操作只取一次，
    /// 免得路径来自 A 工程、后端已经切到 B 工程（往另一台机器写文件的经典事故）。
    QSharedPointer<IRemoteFileSystem> currentRemote() const;
    bool undoFileChangeOn(const QString& filePath, const QSharedPointer<IRemoteFileSystem>& remote);
    int undoAllAfterIndexOn(int historyIndex, const QSharedPointer<IRemoteFileSystem>& remote);
    /// 条目里的当前内容与"改后哈希"对不上，且也不是改前内容 = 被外部改过。
    /// 读文件是阻塞 I/O（远端一个往返），所以只在**不持锁**的时候调用。
    bool entryConflictsWithFile(const FileChangeEntry& entry, const QSharedPointer<IRemoteFileSystem>& remote) const;
    // 内存里的改前原文为空时，按 snapshotId 从磁盘增量快照回读。
    static QByteArray originalContentOf(const FileChangeEntry& e, FileSnapshotManager* mgr);
    // accept 时释放在内存常驻的改前原文（磁盘增量快照回读兜底路径已覆盖所有消费方）
    static void releaseOriginalContentIfSnapshotted(FileChangeEntry& e);
    void clearAllImpl();
};
#endif
