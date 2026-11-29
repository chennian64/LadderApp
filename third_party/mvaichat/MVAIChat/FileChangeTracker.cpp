#include "FileChangeTracker.h"
#include "FileSnapshotManager.h"
#include "FileToolEngine.h"
#include <QFile>
#include <QDebug>
#include <QDir>
#include <QSet>
#include <QCryptographicHash>
#include <QReadLocker>
#include <QWriteLocker>

FileChangeTracker::FileChangeTracker(FileToolEngine* engine, QObject* parent)
    : QObject(parent)
    , m_fileEngine(engine)
{
    // 单线程：远端撤销按提交顺序排队，两次撤销不会互相踩同一个远端文件。
    _ioPool.setMaxThreadCount(1);
}

FileChangeTracker::~FileChangeTracker()
{
    // 在途任务握着的是 this 的成员，先返回会让工作线程踩在被释放的 QList 上。
    // 最坏等一个 SFTP 往返（远端操作都在 _ioPool 里，GUI 线程从不等它）。
    _ioPool.waitForDone();
}

QSharedPointer<IRemoteFileSystem> FileChangeTracker::currentRemote() const
{
    return m_fileEngine ? m_fileEngine->remoteFs() : QSharedPointer<IRemoteFileSystem>();
}

QByteArray FileChangeTracker::originalContentOf(const FileChangeEntry& e, FileSnapshotManager* mgr)
{
    QByteArray content = e.originalContent;
    if (content.isEmpty() && !e.snapshotId.isEmpty() && mgr)
        content = mgr->loadIncrementalSnapshot(e.snapshotId, e.filePath);
    return content;
}

void FileChangeTracker::trackFileChange(const QString& filePath,
                                         const QByteArray& originalContent,
                                         int addedLines, int deletedLines,
                                         const QByteArray& modifiedContentHash,
                                         int historyIndex,
                                         const QString& snapshotId,
                                         bool wasCreated,
                                         bool accepted,
                                         bool hasOriginalSnapshot)
{
    {
        QWriteLocker locker(&m_rwLock);
        int idx = findEntry(filePath);
    if (idx >= 0) {
        m_entries[idx].addedLines = addedLines;
        m_entries[idx].deletedLines = deletedLines;
        m_entries[idx].modifiedContentHash = modifiedContentHash;
        m_entries[idx].timestamp = QDateTime::currentMSecsSinceEpoch();
        if (!originalContent.isEmpty() && !m_entries[idx].hasOriginalSnapshot) {
            m_entries[idx].originalContent = originalContent;
            m_entries[idx].hasOriginalSnapshot = true;
            if (!snapshotId.isEmpty()) m_entries[idx].snapshotId = snapshotId;
        }
        if (wasCreated) m_entries[idx].wasCreated = true;
        if (m_entries[idx].historyIndex < 0 && historyIndex >= 0)
            m_entries[idx].historyIndex = historyIndex;
        if (accepted) m_entries[idx].accepted = true;
        else if (addedLines > 0 || deletedLines > 0) m_entries[idx].accepted = false;
    } else {
        FileChangeEntry entry;
        entry.filePath = filePath;
        entry.addedLines = addedLines;
        entry.deletedLines = deletedLines;
        entry.originalContent = originalContent;
        entry.modifiedContentHash = modifiedContentHash;
        entry.timestamp = QDateTime::currentMSecsSinceEpoch();
        entry.hasOriginalSnapshot = hasOriginalSnapshot || !originalContent.isEmpty();
        entry.wasCreated = wasCreated;
        entry.accepted = accepted;
        entry.historyIndex = historyIndex;
        entry.snapshotId = snapshotId;
        m_entries.append(entry);
    }
    sortEntries();
    }
    emit fileChangesUpdated();
}

void FileChangeTracker::undoFileChangeAsync(const QString& filePath)
{
    const QSharedPointer<IRemoteFileSystem> remote = currentRemote();
    if (!remote) {
        (void)undoFileChangeOn(filePath, nullptr);   // 本地：微秒级，就地做完
        return;
    }
    // 远端撤销是一个 SFTP 往返，而且 RemoteFileSystem 对 GUI 线程的调用直接拒绝
    // （见其 ready() 守卫），只能排队到 _ioPool 上做。
    _ioPool.start([this, filePath, remote]() { (void)undoFileChangeOn(filePath, remote); });
}

bool FileChangeTracker::undoFileChangeOn(const QString& filePath, const QSharedPointer<IRemoteFileSystem>& remote)
{
    FileChangeEntry entry;
    {
        QReadLocker locker(&m_rwLock);
        const int idx = findEntry(filePath);
        if (idx < 0) return false;
        entry = m_entries[idx];
    }
    // 判冲突要读当前文件、恢复要写文件：这两步都在锁外。压在写锁里，远端一次往返
    // 就能把 GUI 线程的 toJsonArray/改动列表一起卡住 —— 那正是"打开 SSH 卡界面"的复发点。
    if (entryConflictsWithFile(entry, remote)) {
        emit undoConflictDetected(entry.filePath);
        return false;
    }

    bool ok = true;
    QString err;
    if (entry.wasCreated) {
        ok = FileToolEngine::fsRemove(remote, entry.filePath, false, &err);
    } else if (entry.hasOriginalSnapshot) {
        const QByteArray content = originalContentOf(entry, m_snapMgr);
        // 原文取不到（内存副本已释放且快照文件丢失）时维持原行为：什么都不写，
        // 但这条记录照样作废 —— 拿空内容去覆盖用户文件才是真正的数据事故。
        if (!content.isEmpty())
            ok = FileToolEngine::fsWriteAll(remote, entry.filePath, content, &err);
    }
    if (!ok) {
        // 落空就不摘记录：界面上这条改动还在，用户能重试；写成功的判定也已经交给
        // 了 fileChangesUpdated（不 emit → 列表不刷新，行不会凭空消失）。
        qWarning() << "[FileChangeTracker] 撤销失败，保留改动记录:" << entry.filePath << err;
        return false;
    }

    {
        QWriteLocker locker(&m_rwLock);
        const int idx = findEntry(entry.filePath);
        // 期间同一路径的记录被换过（例如又跑了一轮工具）就不是原来那条了，别乱摘。
        if (idx >= 0 && m_entries[idx].snapshotId == entry.snapshotId
            && m_entries[idx].timestamp == entry.timestamp)
            m_entries.removeAt(idx);
    }
    if (!entry.snapshotId.isEmpty() && m_snapMgr)
        m_snapMgr->removeIncrementalSnapshot(entry.snapshotId);

    emit fileChangesUpdated();
    return true;
}

void FileChangeTracker::acceptFileChange(const QString& filePath)
{
    {
        QWriteLocker locker(&m_rwLock);
        int idx = findEntry(filePath);
        if (idx >= 0) {
            m_entries[idx].accepted = true;
            releaseOriginalContentIfSnapshotted(m_entries[idx]);
        }
    }
    emit fileChangesUpdated();
}

void FileChangeTracker::acceptAllFileChanges()
{
    {
        QWriteLocker locker(&m_rwLock);
        for (auto& e : m_entries) {
            e.accepted = true;
            releaseOriginalContentIfSnapshotted(e);
        }
    }
    emit fileChangesUpdated();
}

// 接受改动后释放内存中常驻的整份改前原文（大文件可达数十 MB，且 toJson 不落盘，
// 是"运行期独有、重启即无"的驻留项）。rewind/undo 对 accepted 条目仍有效：
// undoFileChangeOn / undoAllAfterIndexOn / entryConflictsWithFile / getOriginalFileContent
// 都有 originalContent 为空时按 snapshotId 从磁盘增量快照回读的兜底路径，
// 快照文件仅在 undo/rewind/clearAll 时删除，accept 不删——语义等价。
// snapshotId 为空（未落盘快照）时内存副本是唯一数据，保留。
void FileChangeTracker::releaseOriginalContentIfSnapshotted(FileChangeEntry& e)
{
    if (!e.snapshotId.isEmpty()) {
        QByteArray().swap(e.originalContent);
    }
}

int FileChangeTracker::undoAllAfterIndex(int historyIndex)
{
    const QSharedPointer<IRemoteFileSystem> remote = currentRemote();
    if (!remote) return undoAllAfterIndexOn(historyIndex, nullptr);
    // 一次回退要恢复 N 个文件：本地是 N 次写盘，远端是 N 个 SFTP 往返，留在 GUI 线程
    // 就是按秒计的冻结。整段挪进 _ioPool，做完 emit fileChangesUpdated 刷新列表。
    _ioPool.start([this, historyIndex, remote]() { (void)undoAllAfterIndexOn(historyIndex, remote); });
    // 撤回了几个文件要等线程做完才知道。两个调用方（AIChatManager 的 rewind/crop）
    // 都只看信号、不看这个返回值。
    return 0;
}

int FileChangeTracker::undoAllAfterIndexOn(int historyIndex, const QSharedPointer<IRemoteFileSystem>& remote)
{
    QList<FileChangeEntry> targets;
    {
        QReadLocker locker(&m_rwLock);
        for (const auto& e : m_entries) {
            if (e.historyIndex >= historyIndex) targets.append(e);
        }
    }
    // 同一路径的多条改动：恢复取最早那条（条目按时间升序），删除只看是否被创建过。
    // 与原实现用 QMap/QStringList 去重的口径一致。
    QMap<QString, QByteArray> filesToRestore;
    QStringList filesToDelete;
    for (const auto& e : targets) {
        if (e.wasCreated) {
            if (!filesToDelete.contains(e.filePath))
                filesToDelete.append(e.filePath);
        } else if (!filesToRestore.contains(e.filePath) && e.hasOriginalSnapshot) {
            const QByteArray content = originalContentOf(e, m_snapMgr);
            if (!content.isEmpty())
                filesToRestore[e.filePath] = content;
        }
    }

    int undoCount = 0;
    // 冲突判定与写盘/删除全在锁外做，理由同 undoFileChangeOn。
    for (auto it = filesToRestore.constBegin(); it != filesToRestore.constEnd(); ++it) {
        FileChangeEntry entry;
        bool found = false;
        {
            QReadLocker locker(&m_rwLock);
            const int idx = findEntry(it.key());
            if (idx >= 0) { entry = m_entries[idx]; found = true; }
        }
        if (found && entryConflictsWithFile(entry, remote)) continue;
        QString err;
        if (FileToolEngine::fsWriteAll(remote, it.key(), it.value(), &err))
            undoCount++;
        else
            qWarning() << "[FileChangeTracker] 回退写入失败:" << it.key() << err;
    }
    for (const auto& fp : filesToDelete) {
        QString err;
        if (FileToolEngine::fsRemove(remote, fp, false, &err))
            undoCount++;
    }
    {
        QWriteLocker locker(&m_rwLock);
        for (int i = m_entries.size() - 1; i >= 0; --i) {
            if (m_entries[i].historyIndex >= historyIndex) {
                if (!m_entries[i].snapshotId.isEmpty() && m_snapMgr)
                    m_snapMgr->removeIncrementalSnapshot(m_entries[i].snapshotId);
                m_entries.removeAt(i);
            }
        }
    }
    if (undoCount > 0) emit fileChangesUpdated();
    return undoCount;
}

void FileChangeTracker::dropEntriesAfterIndex(int historyIndex, const QStringList& keepPaths)
{
    if (historyIndex < 0) return;
    // 条目路径来自工具、keep 路径来自 git diff：分隔符/大小写不保证一致，统一口径比较
    auto norm = [](const QString& p) {
#ifdef Q_OS_WIN
        return QDir::cleanPath(p).toLower();
#else
        return QDir::cleanPath(p);
#endif
    };
    QSet<QString> keep;
    for (const QString& p : keepPaths)
        if (!p.isEmpty()) keep.insert(norm(p));

    int removed = 0;
    {
        QWriteLocker locker(&m_rwLock);
        for (int i = m_entries.size() - 1; i >= 0; --i) {
            if (m_entries[i].historyIndex < historyIndex) continue;
            if (!keep.isEmpty() && keep.contains(norm(m_entries[i].filePath))) continue;
            if (!m_entries[i].snapshotId.isEmpty() && m_snapMgr)
                m_snapMgr->removeIncrementalSnapshot(m_entries[i].snapshotId);
            m_entries.removeAt(i);
            ++removed;
        }
    }
    if (removed > 0) emit fileChangesUpdated();
}

void FileChangeTracker::clearEntries()
{
    QWriteLocker locker(&m_rwLock);
    m_entries.clear();
}

void FileChangeTracker::clearAll()
{
    {
        QWriteLocker locker(&m_rwLock);
        clearAllImpl();
    }
    emit fileChangesUpdated();
}

void FileChangeTracker::clearAllImpl()
{
    // 不恢复文件内容、不删除文件，仅清理磁盘快照和内存列表
    if (m_snapMgr) {
        for (const auto& entry : m_entries) {
            if (!entry.snapshotId.isEmpty())
                m_snapMgr->removeIncrementalSnapshot(entry.snapshotId);
        }
    }
    m_entries.clear();
}

bool FileChangeTracker::entryConflictsWithFile(const FileChangeEntry& entry,
                                               const QSharedPointer<IRemoteFileSystem>& remote) const
{
    QByteArray currentContent;
    QString err;
    // 读不到（文件已被删/无权限/链路断了）按"无冲突"处理，与原 QFile 分支的
    // !f.exists() 口径一致：撤销正是要把这个文件恢复回来，不该被它挡住。
    if (!FileToolEngine::fsReadAll(remote, entry.filePath, &currentContent, &err))
        return false;

    const QByteArray currentHash = QCryptographicHash::hash(currentContent, QCryptographicHash::Md5);
    if (currentHash == entry.modifiedContentHash) return false;

    const QByteArray origContent = originalContentOf(entry, m_snapMgr);
    if (origContent.isEmpty()) return false;
    const QByteArray origHash = QCryptographicHash::hash(origContent, QCryptographicHash::Md5);
    return currentHash != origHash;
}

QJsonArray FileChangeTracker::toJsonArray() const
{
    QReadLocker locker(&m_rwLock);
    QJsonArray arr;
    for (const auto& e : m_entries)
        arr.append(e.toJson());
    return arr;
}

QJsonArray FileChangeTracker::listFilesForRewind(int historyIndex) const
{
    QReadLocker locker(&m_rwLock);
    QSet<QString> files;
    for (const auto& e : m_entries) {
        if (e.historyIndex >= historyIndex) {
            files.insert(e.filePath);
        }
    }
    QJsonArray arr;
    for (const auto& fp : files)
        arr.append(fp);
    return arr;
}

QJsonArray FileChangeTracker::toJsonArrayFiltered() const
{
    QReadLocker locker(&m_rwLock);
    QJsonArray arr;
    for (const auto& e : m_entries) {
        if (!e.accepted)
            arr.append(e.toJson());
    }
    return arr;
}

void FileChangeTracker::toJsonArrays(QJsonArray* all, QJsonArray* pending) const
{
    QReadLocker locker(&m_rwLock);
    for (const auto& e : m_entries) {
        const QJsonObject j = e.toJson();
        if (all) all->append(j);
        if (pending && !e.accepted) pending->append(j);
    }
}

QList<FileChangeEntry> FileChangeTracker::entries() const
{
    QReadLocker locker(&m_rwLock);
    return m_entries;
}

bool FileChangeTracker::isEmpty() const
{
    QReadLocker locker(&m_rwLock);
    return m_entries.isEmpty();
}

void FileChangeTracker::setProjectDir(const QString& dir)
{
    QWriteLocker locker(&m_rwLock);
    m_projectDir = dir;
}

QString FileChangeTracker::projectDir() const
{
    QReadLocker locker(&m_rwLock);
    return m_projectDir;
}

bool FileChangeTracker::acquireWriteLock(const QString& ownerId)
{
    QWriteLocker locker(&m_rwLock);
    if (m_writeLockOwner.isEmpty() || m_writeLockOwner == ownerId) {
        m_writeLockOwner = ownerId;
        return true;
    }
    return false;
}

void FileChangeTracker::releaseWriteLock(const QString& ownerId)
{
    QWriteLocker locker(&m_rwLock);
    if (m_writeLockOwner == ownerId)
        m_writeLockOwner.clear();
}

void FileChangeTracker::sortEntries()
{
    std::sort(m_entries.begin(), m_entries.end(),
              [](const FileChangeEntry& a, const FileChangeEntry& b) {
                  return a.timestamp < b.timestamp;
              });
}

int FileChangeTracker::findEntry(const QString& filePath) const
{
#ifdef Q_OS_WIN
    // Windows 本地路径大小写不敏感；但以 '/' 开头的 POSIX 路径是远程工程的
    // （本机路径一定带盘符），对端跑的是 Linux，折叠大小写会把 /home/dev/App 和
    // /home/dev/app 认成同一个文件 —— 撤销就会把内容写到另一个文件上。
    const Qt::CaseSensitivity cs = filePath.startsWith(QLatin1Char('/'))
        ? Qt::CaseSensitive : Qt::CaseInsensitive;
#else
    // Linux/macOS 路径大小写敏感
    const Qt::CaseSensitivity cs = Qt::CaseSensitive;
#endif
    for (int i = 0; i < m_entries.size(); ++i) {
        if (m_entries[i].filePath.compare(filePath, cs) == 0) return i;
    }
    return -1;
}

QString FileChangeTracker::getOriginalFileContent(const QString& filePath) const
{
    QReadLocker locker(&m_rwLock);
    int idx = findEntry(filePath);
    if (idx < 0) return QString();

    return QString::fromLatin1(originalContentOf(m_entries[idx], m_snapMgr).toBase64());
}
