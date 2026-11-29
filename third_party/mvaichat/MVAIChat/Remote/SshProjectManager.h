#ifndef SSHPROJECTMANAGER_H
#define SSHPROJECTMANAGER_H

#include <QObject>
#include <QHash>
#include <QFuture>
#include <QJsonArray>
#include <QJsonObject>
#include <QPromise>
#include <QSharedPointer>
#include <functional>
#include <memory>
#include "MVAIChat_global.h"
#include "IRemoteFileSystem.h"
#include "RemoteFileSystem.h"
#include "SshClient.h"
#include "SshProfile.h"

// 远程主机的"连接池 + 打开工程流程"编排层。
//
// ── 为什么要单开这一层 ──
// 一次"打开 SSH 项目"实际要串起五步：DPAPI 解出凭据 → 建两条 libssh2 连接
// （SFTP 角色 + exec 角色）→ 校验主机密钥（首次要用户确认后再来一遍）→ stat
// 确认那是个目录 → 把 RemoteFileSystem 交给 ProjectRegistry 注册成工程。任何一步
// 失败都必须原样回报，且**不能把半死的连接注册成已打开的工程**（否则工具层拿着
// 一个不可用的后端，会把远程 POSIX 路径当本地路径去写本机磁盘）。这些跨线程回
// 调若散在 AIChatDialog 里会长出十几个 lambda；集中在这里，对话框只留一个
// "注册工程"钩子。
//
// ── 线程模型 ──
// 本对象的槽/方法只在 GUI 线程执行：SshClient 的 QFuture 一律用 then(this, …)
// 投递回来后才碰 _endpoints，所以哈希表无需加锁。真正的阻塞全部留在 SshClient
// 自己的单线程池里（见其类注释）。这里没有一处等待：每个入口立即返回 QFuture，
// 由 QWebChannel 作为延迟响应交给前端的 Promise。
//
// ── 端点键的选择 ──
// 每个 **profileId** 独占一对连接，而不是按 "user@host:port" 共享。理由：两条
// 指向同一台主机但认证方式不同的配置（密码 vs 私钥）若共享一条连接，谁先建就谁
// 生效，用户在设置页改了凭据也换不掉旧连接——表现成"配置没生效"的假象。多一条
// TCP 连接的代价可以忽略（sshd 默认 MaxSessions=10）。工程身份 URI 仍按
// endpointKey 生成，所以两个 profile 打开同一目录会落到同一个 ProjectContainer
// （openRemoteProject 走"复用容器、换后端句柄"那条分支）。
//
// ── 凭据 ──
// 明文口令只在 endpointFor() 里短暂存在：解出来直接塞进 SshProfile，由 SshClient
// 值拷贝持有。任何回给前端的 JSON 都不含 secret / secretBlob（连 DPAPI 密文都不
// 发，渲染进程被注入也不该拿到可离线解密的素材）。
class MVAICHAT_EXPORT SshProjectManager : public QObject
{
    Q_OBJECT
public:
    // 注册远程工程的回调，由 AIChatDialog 安装（它在 GUI 线程上，且是唯一能碰
    // ProjectRegistry 的人）。返回 false 表示注册被拒（例如身份校验没过），
    // openProject 就把它翻译成人能看懂的错误，绝不静默吞掉。
    using RegisterProjectFn = std::function<bool(const QString& uri,
                                                 const QString& projectDir,
                                                 const QSharedPointer<IRemoteFileSystem>& remote)>;

    explicit SshProjectManager(QObject* parent = nullptr);
    ~SshProjectManager() override;

    void setRegisterProjectHook(RegisterProjectFn fn);

    // ── 连接配置 CRUD（同步：本地小 JSON，无网络，GUI 线程约定同 SshProfileStore）──
    // 返回给前端的条目已剥掉 secretBlob，另给 hasSecret 供 UI 显示"已保存凭据"。
    Q_INVOKABLE QJsonArray listProfiles() const;
    // 落盘一条配置。缺 secret 字段时**保留**原有凭据（改个别名不该把口令清空）。
    Q_INVOKABLE QJsonObject saveProfile(const QJsonObject& obj);
    Q_INVOKABLE QJsonObject removeProfile(const QString& profileId);

    // ── 异步操作（全部立即返回 QFuture，GUI 线程零阻塞）──
    // 结果统一形态：{ ok, error?: { kind, code, message, fingerprint?, keyType? },
    //                 needTrust?: true, …各操作自己的字段 }
    // needTrust 只在 kind 为 hostKeyUnknown / hostKeyMismatch 时出现：UI 据此弹
    // 指纹确认框，确认后调 trustHostKey，再重试 connectHost。认证永远发生在信任之后。
    // 方法名带 Host 而非 connect/disconnect：它们是 QObject 的成员函数名，同名会把
    // 继承来的 QObject::connect 整组藏掉（编译期就报 C2660）。
    Q_INVOKABLE QFuture<QJsonObject> connectHost(const QString& profileId);
    Q_INVOKABLE QFuture<QJsonObject> trustHostKey(const QString& profileId,
                                                  const QString& fingerprint);
    // 浏览远端目录（只需 SFTP 角色在线，未连时自动连一次）。path 为空时回落到
    // 用户家目录。返回 { ok, path, entries: [...] }。
    Q_INVOKABLE QFuture<QJsonObject> listDir(const QString& profileId, const QString& path);
    // 打开远程工程：连上两个角色 → stat 确认是目录 → 注册进 ProjectRegistry。
    // 成功返回 { ok, uri, projectDir, endpointKey }。
    Q_INVOKABLE QFuture<QJsonObject> openProject(const QString& profileId, const QString& remotePath);
    // 按工程身份 URI 列目录：左侧文件树只知道工程的 URI（它从 ProjectContainer 那侧拿），
    // 拿不到 profileId；反查配置的逻辑与 openProjectUri 同一条，所以放在这里而不是让
    // 调用方各自去翻 SshProfileStore（两份反查迟早漂移）。
    QFuture<QJsonObject> listDirForUri(const QString& uri, const QString& path);
    // 按工程身份 URI 重开一个远程工程（会话列表里点远程分组走这条）。
    // URI 里没有 profileId，只有 "user@host:port"，所以要先反查配置：查不到就是
    // "那台主机的配置被删了"，此时只能让用户重新添加连接，绝不能拿同名的本地目录顶上。
    Q_INVOKABLE QFuture<QJsonObject> openProjectUri(const QString& uri);
    Q_INVOKABLE QFuture<QJsonObject> disconnectHost(const QString& profileId);

    // 连接状态（原子读，无网络），供前端画徽标：{ "<profileId>": { connected, serverVersion } }
    Q_INVOKABLE QJsonObject connections() const;

signals:
    // 某端点连接断开（SshClient::connectionLost 转发），前端据此把该主机的工程置灰。
    void endpointLost(const QString& endpointKey);

private:
    struct Endpoint {
        QString profileId;
        QString endpointKey;         // "user@host:port"，参与工程 URI
        QString profileName;
        QSharedPointer<SshClient> fs;
        QSharedPointer<SshClient> cmd;
        QSharedPointer<RemoteFileSystem> remoteFs;
        QString serverVersion;
    };

    // 取/建某 profile 的一对连接；失败时 err 里是可展示原因（含凭据解不开）。
    QSharedPointer<Endpoint> endpointFor(const QString& profileId, QString* err);
    // fs + cmd 两条连接串行建立；成功后把 endpoint 存进 _endpoints 并回调 done。
    void connectPair(const QSharedPointer<Endpoint>& ep,
                     const std::shared_ptr<QPromise<QJsonObject>>& promise,
                     std::function<void()> done);
    void listAt(const QSharedPointer<Endpoint>& ep, const QString& path,
                const std::shared_ptr<QPromise<QJsonObject>>& promise);

    QHash<QString, QSharedPointer<Endpoint>> _endpoints;   // key = profileId
    RegisterProjectFn _registerHook;
};

#endif  // SSHPROJECTMANAGER_H
