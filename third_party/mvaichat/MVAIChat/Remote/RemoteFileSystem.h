#ifndef REMOTEFILESYSTEM_H
#define REMOTEFILESYSTEM_H

#include <QMutex>
#include <QSet>
#include <QSharedPointer>
#include "IRemoteFileSystem.h"
#include "MVAIChat_global.h"
#include "Remote/SshClient.h"

// IRemoteFileSystem 的 libssh2 实现：把 FileToolEngine 的同步阻塞式调用，翻译成
// SshClient 的 QFuture 调用并在**调用方线程**上等结果。
//
// ── 为什么这里可以阻塞 ────────────────────────────────────────────────
// SshClient 自身永不阻塞调用线程（它只往自己的单线程池里塞任务）。真正等着的
// 是本适配器——而本适配器只允许从工作线程被调用：FileToolEngine 的所有文件/检索
// 工具在 ExecutionStrategyRegistry 里都注册为 AsyncWorkerThread，GUI 线程一次都
// 不该走到这里。ready() 里带守卫，违反时 qWarning（Release 下不崩，但会在日志里
// 留下证据，因为那就意味着"打开 SSH 卡 GUI"这条约束被破坏了）。
//
// ── 为什么不自动重连到每个操作里 ──────────────────────────────────────
// SshClient 的契约是"未连接时报 NotConnected，不静默重连"（见其类注释：静默重连
// 会把连接已死伪装成每个操作都很慢）。补连接的责任落在**本适配器**这一层：
// 每次操作前 ready() 检查原子标志，掉了就在当前工作线程上重连一次。
// 检查与操作之间那一瞬间断线的窄竞态会让当次调用失败一次，下一次调用又会自愈。
//
// ── 主机密钥 ──────────────────────────────────────────────────────────
// 重连走 SshClient::connectTo()，它强制校验 known_hosts：首次见到（Unknown）或
// 指纹变了（Mismatch）都在**认证之前**失败并返回错误。这里原样把错误抛给上层，
// 绝不代用户记指纹——否则中间人攻击可以借"AI 想读个文件"这条路把口令送出去。
class MVAICHAT_EXPORT RemoteFileSystem : public IRemoteFileSystem
{
public:
    // fs：SFTP 角色客户端；cmd：exec 角色客户端。两者是两条独立的 TCP 连接，
    // 由上层（打开远程工程的路径）创建并共享所有权——工具可能正在工作线程上用
    // 它们，切工程不能把底层连接提前析构掉。
    RemoteFileSystem(const QSharedPointer<SshClient>& fs, const QSharedPointer<SshClient>& cmd);

    QString endpointId() const override;
    bool isAvailable() const override;

    RemoteFileInfo stat(const QString& absPath) const override;
    bool read(const QString& absPath, qint64 maxBytes,
              QByteArray* data, bool* truncated, QString* error) const override;
    bool write(const QString& absPath, const QByteArray& data, QString* error) const override;
    bool mkPath(const QString& absDir, QString* error) const override;
    bool remove(const QString& absPath, bool recursive, QString* error) const override;
    bool rename(const QString& absFrom, const QString& absTo, QString* error) const override;
    bool listDir(const QString& absDir, QVector<RemoteDirEntry>* entries, QString* error) const override;
    RemoteExecOutput exec(const QString& command, const QString& cwd, int timeoutMs) const override;

private:
    // 阻塞式重连（只在工作线程上调用）。false 时 err 里是可展示的原因。
    bool reconnect(SshClient* client, QString* err) const;
    // GUI 线程守卫 + 确保 client 在线。
    bool ready(SshClient* client, QString* err) const;
    // mkPath 的幂等结果缓存：没有它，每次写文件都要对整条路径逐级 mkdir 一遍。
    bool ensureParentDirs(const QString& absFile, QString* error) const;

    QSharedPointer<SshClient> _fs;
    QSharedPointer<SshClient> _cmd;
    mutable QMutex _knownDirsMutex;
    mutable QSet<QString> _knownDirs;
};

#endif  // REMOTEFILESYSTEM_H
