#ifndef SSHCLIENT_H
#define SSHCLIENT_H

#include <QObject>
#include <QString>
#include <QByteArray>
#include <QJsonObject>
#include <QJsonArray>
#include <QFuture>
#include <QThreadPool>
#include <QDateTime>
#include <atomic>
#include <memory>
#include "MVAIChat_global.h"
#include "SshProfile.h"

// 一次远程调用的错误描述。Kind 是给调用方**分支**用的（UI 要靠 HostKeyUnknown
// 弹信任确认框，靠 NotConnected 触发一次重连），message 是给人看的。
struct MVAICHAT_EXPORT SshError {
    enum class Kind {
        None,
        NotConnected,      // 尚未连接或连接已死
        Network,           // TCP/DNS/握手层失败
        Timeout,           // 超时（libssh2_session_set_timeout 触发）
        Auth,              // 认证被拒（含需要 UI 补充凭据）
        HostKeyUnknown,    // 首次见到该主机，需要用户确认指纹
        HostKeyMismatch,   // 与已记录的主机密钥不符，一律拒绝连接
        NotFound,
        Permission,
        Protocol,          // SFTP/Channel 返回的错误码
        InvalidState,      // 用错了角色（在没有 SFTP 的客户端上调 listDir）
        Local              // 本地侧错误（编码转换、缓冲区等）
    };
    Kind kind = Kind::None;
    int code = 0;                 // libssh2 错误码或 SFTP 状态码
    QString message;
    QString hostKeyFingerprint;   // 仅 HostKeyUnknown / HostKeyMismatch
    QString hostKeyType;

    bool isNone() const { return kind == Kind::None; }
    explicit operator bool() const { return kind != Kind::None; }
    QJsonObject toJson() const;
    static SshError none() { return {}; }
};

struct MVAICHAT_EXPORT SshConnectResult {
    SshError error;
    QString serverVersion;      // "SSH-2.0-OpenSSH_8.9" 之类，展示与诊断用
    QString banner;             // 服务端认证前横幅（部分机器放登录提示）
};

struct MVAICHAT_EXPORT SshListResult {
    SshError error;
    QJsonArray entries;         // 每项见 listDir() 注释
};

struct MVAICHAT_EXPORT SshStatResult {
    SshError error;
    QJsonObject info;
};

struct MVAICHAT_EXPORT SshReadResult {
    SshError error;
    QByteArray data;
    qint64 size = -1;
    bool truncated = false;     // 超过 maxBytes，只回了前一段
};

struct MVAICHAT_EXPORT SshOpResult {
    SshError error;
    bool ok = false;
};

struct MVAICHAT_EXPORT SshExecResult {
    SshError error;
    QByteArray stdoutData;
    QByteArray stderrData;
    int exitCode = -1;          // -1 = 服务端未提供退出码
    bool timedOut = false;
};

// 单个 SSH 会话封装（一条 TCP 连接 + 一个 libssh2 session）。
//
// ── 线程模型（本类存在的首要理由）────────────────────────────────────────
// libssh2 的 session 对象**不是**线程安全的，而它的 API 全是阻塞式 socket 读写：
// 一次跨机房链路的连接握手 + 认证要好几秒，一次大文件 read 更久。这些调用一旦
// 落在 GUI 线程上就是整个界面假死（本仓库为消灭这类停顿已经付过很多次代价，
// 见 GitManager 的 status 缓存注释）。
//
// 所以：每个实例自带一个 maxThreadCount(1) 的 QThreadPool。
//   * 单线程  → 所有 libssh2 调用天然串行，session 不需要加锁；
//   * 队列    → 调用顺序即执行顺序，前端 await 的顺序与远端生效顺序一致；
//   * 每实例独占线程 → A 主机的大文件传输不会拖住 B 主机的目录浏览。
// 对外接口一律立即返回 QFuture，libssh2 的阻塞只发生在那条工作线程里。
//
// QFuture 同时是 QWebChannel 的延迟响应载体：前端 invoke 后拿到 Promise，
// 工作线程完成后才回调，GUI 线程全程只做派发。
//
// ── 角色 ────────────────────────────────────────────────────────────────
// FileSystem 客户端开 SFTP 子系统；Command 客户端开 exec channel。两者是**不同
// 的 TCP 连接**：libssh2 不支持 OpenSSH 的 ControlMaster 复用，而交互式 shell /
// 长命令会把同一条 session 的读写循环占住，合并成一个客户端就会互相饿死。
// sshd 默认 MaxSessions/MaxStartups 足够容纳每主机两三条连接。
class MVAICHAT_EXPORT SshClient : public QObject {
    Q_OBJECT
public:
    enum class Role { FileSystem, Command };

    explicit SshClient(const SshProfile& profile, Role role, QObject* parent = nullptr);
    ~SshClient() override;

    // QSharedPointer 删除器：句柄收尾里有阻塞等待，绝不能在 GUI 线程析构。
    // 统一从这里删除，把 delete 投递到专属后台清理线程。
    static void destroyDeferred(SshClient* client);

    SshClient(const SshClient&) = delete;
    SshClient& operator=(const SshClient&) = delete;

    const SshProfile& profile() const { return _profile; }
    Role role() const { return _role; }
    // 原子读，可在任意线程调用（用于快速短路，不代表"下一秒还连着"）。
    bool isConnected() const { return _connected.load(); }
    QString endpointKey() const { return _profile.endpointKey(); }

    // ── 连接生命周期 ──
    // 强制主机密钥校验：握手成功后先查 known_hosts，Unknown/Mismatch 一律**不认证**
    // 直接失败返回（Kind=HostKeyUnknown/HostKeyMismatch，带指纹）。调用方拿到
    // HostKeyUnknown 后经 SshKnownHosts::trust() 记录，再重试本函数。
    // 已连上时直接返回成功（幂等，供"打开项目"路径无脑调用）。
    QFuture<SshConnectResult> connectTo(int timeoutMs = 15000);
    QFuture<SshOpResult> shutDown();

    // 用户在指纹确认框点"信任此主机"后调用：把**上一次连接尝试实际收到的**那把密钥
    // 写进 known_hosts。fingerprint 必须与那次收到的完全一致，否则拒绝——不能让用户
    // 确认的是 A 指纹、写进去的却是 B。
    // 之后调用方重跑 connectTo()：第二次握手仍会与表里逐字节比对，中途换成别的密钥会
    // 得到 HostKeyMismatch，所以"确认—写入—重连"这段窗口不会被利用（TOFU 语义闭合）。
    QFuture<SshOpResult> trustPendingHostKey(const QString& fingerprint);

    // ── 远程文件系统（Role::FileSystem）──
    // entries 每项：{ name, path, isDir, isFile, isSymlink, size, mtime(iso),
    //                permissions(octal), target(symlink 时) }
    // path 一律为远端绝对路径（POSIX 风格 '/'）。
    QFuture<SshListResult> listDir(const QString& path);
    // followLink=false 走 LSTAT 语义：删除前判类型必须用它——对"指向目录的
    // 符号链接"递归 OPENDIR 会穿进链接目标，把目标内容删光（本地 QDir 同样不穿
    // symlink）。普通存在性查询才用 true。
    QFuture<SshStatResult> stat(const QString& path, bool followLink = true);
    // maxBytes <= 0 表示不设上限。超过上限时 truncated=true 且只回前 maxBytes 字节。
    QFuture<SshReadResult> readFile(const QString& path, qint64 maxBytes = -1);
    QFuture<SshOpResult> writeFile(const QString& path, const QByteArray& data, bool append = false);
    QFuture<SshOpResult> makeDirectory(const QString& path, bool createParents = false);
    // isSymlink=true 时无论 isDir 为何都只 unlink 链接本身，防止递归删除穿进
    // 符号链接指向的目录（调用方须用 lstat 语义的 stat(…, false) 取类型）。
    QFuture<SshOpResult> removePath(const QString& path, bool isDir,
                                    bool recursive = false, bool isSymlink = false);
    QFuture<SshOpResult> movePath(const QString& from, const QString& to);

    // 远端 shell 展开路径（glob / ~），用于把用户给的相对或带通配路径规范化。
    QFuture<SshStatResult> realPath(const QString& path);

    // ── 命令执行（Role::Command）──
    // 非交互 exec：等价于 `ssh host 'sh -c "<command>"'`。timeoutMs 到点后主动断开
    // 通道并置 timedOut（远端进程不会被杀，只是我们不再等——与 OpenSSH 行为一致）。
    // stdinData 走通道 stdin，用于给 git/patch 之类喂输入。
    QFuture<SshExecResult> execute(const QString& command,
                                   const QByteArray& stdinData = QByteArray(),
                                   int timeoutMs = 120000);

signals:
    // 连接状态变化（工作线程发出，跨线程投递到接收方所在线程）。
    void connectionLost(const QString& endpointKey, const SshError& error);
    void connectionEstablished(const QString& endpointKey);

private:
    template <typename T>
    QFuture<T> dispatch(std::function<T()> work) const;
    void teardownLocked();   // 仅在工作线程调用

    // 仅在工作线程调用：操作结果若为会话级致命错误（网络断开/超时），立刻拆除
    // 死掉的句柄并通知上层——否则 _connected 永远停在 true，RemoteFileSystem 的
    // 自愈重连永远不触发，之后每个操作都要白等一次超时。
    void handleFatalResult(const SshError& error);

    SshProfile _profile;
    Role _role;
    QThreadPool* _pool;
    std::atomic<bool> _connected{ false };
    std::shared_ptr<std::atomic_bool> _alive{ std::make_shared<std::atomic_bool>(true) };

    // 等用户确认的主机密钥：握手那趟工作线程写，GUI 线程读（弹框）并在确认后据此 trust。
    // 每次连接尝试一开始就清空，只有 Unknown 才填 —— 留着上一次的条目会把旧指纹的
    // 信任记到新密钥头上。
    struct PendingHostKey {
        QByteArray blob;
        QString type;
        QString fingerprint;
    };
    QMutex _pendingHostKeyMutex;
    PendingHostKey _pendingHostKey;   // 由 _pendingHostKeyMutex 保护

    // 只在 _pool 那一条线程上访问（QThreadPool 单线程 ⇒ 无需加锁）。
    // 跨线程可见的是 _connected（atomic）与 _pendingHostKey（mutex）。
    void* _session = nullptr;      // LIBSSH2_SESSION*
    void* _sftp = nullptr;         // LIBSSH2_SFTP*
    long long _sock = -1;          // libssh2_socket_t
};

Q_DECLARE_METATYPE(SshError)
Q_DECLARE_METATYPE(SshConnectResult)
Q_DECLARE_METATYPE(SshListResult)
Q_DECLARE_METATYPE(SshStatResult)
Q_DECLARE_METATYPE(SshReadResult)
Q_DECLARE_METATYPE(SshOpResult)
Q_DECLARE_METATYPE(SshExecResult)

#endif  // SSHCLIENT_H
