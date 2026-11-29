#include "SshProjectManager.h"

#include <QDebug>
#include <QJsonArray>
#include <QFuture>
#include <QMetaType>
#include <libssh2.h>

namespace {

// SshError → 前端 JSON。SshError::toJson() 已经给了 ok/kind/code/message 和指纹，
// 这里只补一件事：needTrust。UI 只在"点一下信任就能继续"时才需要弹框，其余错误
// 直接把 message 显示出来即可。
QJsonObject errorJson(const SshError& e)
{
    QJsonObject o = e.toJson();
    if ((e.kind == SshError::Kind::HostKeyUnknown || e.kind == SshError::Kind::HostKeyMismatch)
        && !e.hostKeyFingerprint.isEmpty()) {
        o[QStringLiteral("needTrust")] = true;
    }
    return o;
}

QJsonObject failJson(const QString& message, const QString& kind = QStringLiteral("local"))
{
    QJsonObject o;
    o[QStringLiteral("ok")] = false;
    o[QStringLiteral("kind")] = kind;
    o[QStringLiteral("message")] = message;
    return o;
}

void resolve(const std::shared_ptr<QPromise<QJsonObject>>& promise, const QJsonObject& o)
{
    promise->addResult(o);
    promise->finish();
}

// 远程目录规范化：一律以 '/' 开头、结尾不带斜杠。
// 这里**绝不能**用 QDir/QFileInfo 判断绝对性 —— 它们在 Windows 上认为
// "/home/dev/app" 不是绝对路径，会给它补上本机盘符，于是远程工程的项目目录
// 变成 C:\home\dev\app，工具层就把远端路径往本机磁盘写了。
QString remoteDir(const QString& in, QString* err)
{
    const QString p = in.trimmed();
    if (p.isEmpty()) {
        *err = QStringLiteral("远程工程路径不能为空");
        return {};
    }
    if (!p.startsWith(QLatin1Char('/'))) {
        // 故意不做"补一个 / 当作根下路径"的猜测：用户少打一个前缀时，猜错方向
        // 会在错误的目录下建文件。宁可让他显式写全（浏览器的结果本来就已带 '/'）。
        *err = QStringLiteral("远程工程路径必须是服务器上的绝对路径（以 / 开头）：%1").arg(p);
        return {};
    }
    if (p == QLatin1String("/"))
        return p;
    QString cut = p;
    while (cut.size() > 1 && cut.endsWith(QLatin1Char('/')))
        cut.chop(1);
    return cut;
}

// 配置项 → 前端 JSON。不直接回传 SshProfile::toJson() 的 secretBlob：DPAPI 密文
// 虽对本机其他账户无用，但没必要经渲染进程走一趟（渲染端一旦被注入就是离线破解
// 素材的入口）。hasSecret 告诉 UI "这台主机的口令已保存"。
QJsonObject profileJson(const SshProfile& p)
{
    QJsonObject o;
    o[QStringLiteral("id")] = p.id;
    o[QStringLiteral("name")] = p.name;
    o[QStringLiteral("host")] = p.host;
    o[QStringLiteral("port")] = p.port;
    o[QStringLiteral("user")] = p.user;
    o[QStringLiteral("auth")] = SshProfile::authKindToString(p.auth);
    o[QStringLiteral("privateKeyPath")] = p.privateKeyPath;
    o[QStringLiteral("displayName")] = p.displayName();
    o[QStringLiteral("endpointKey")] = p.endpointKey();
    o[QStringLiteral("hasSecret")] = !p.secretBlob.isEmpty() || !p.secret.isEmpty();
    return o;
}

}   // namespace

// ──────────────────────────────────────────────────────────────────────

SshProjectManager::SshProjectManager(QObject* parent)
    : QObject(parent)
{
    // libssh2 1.11 虽会在首次 session_init 时惰性初始化，但那条路径不带锁，
    // 两个 SshClient 首次并发连接时有双初始化竞态。这里在管理器（GUI 线程单例）
    // 构造时显式初始化一次，函数内 static 保证全进程只跑一回。
    static const int libssh2Ready = libssh2_init(0);
    Q_UNUSED(libssh2Ready)
    // connectionLost 经工作线程 emit、GUI 线程排队接收，自定义类型必须注册，
    // 否则 QueuedConnection 拿不到拷贝构造 id，信号会被静默丢弃。
    qRegisterMetaType<SshError>("SshError");

    // 配置表是本地小 JSON，读一次就够（约定同 SshProfileStore：只在 GUI 线程访问）。
    SshProfileStore::instance().loadFromDisk();
}

SshProjectManager::~SshProjectManager()
{
    // 不主动 shutDown：QSharedPointer 归零后 SshClient 的析构自己排空工作线程。
    _endpoints.clear();
}

void SshProjectManager::setRegisterProjectHook(RegisterProjectFn fn)
{
    _registerHook = std::move(fn);
}

// ──────────────────────────────────────────────────────────────────────
//  连接配置 CRUD
// ──────────────────────────────────────────────────────────────────────

QJsonArray SshProjectManager::listProfiles() const
{
    QJsonArray arr;
    const auto& profiles = SshProfileStore::instance().profiles();
    for (const SshProfile& p : profiles) {
        QJsonObject o = profileJson(p);
        const auto ep = _endpoints.value(p.id);
        o[QStringLiteral("connected")] =
            ep && ep->fs->isConnected() && ep->cmd->isConnected();
        arr.append(o);
    }
    return arr;
}

QJsonObject SshProjectManager::saveProfile(const QJsonObject& obj)
{
    SshProfile p = SshProfile::fromJson(obj);
    p.secret.clear();
    p.secretBlob.clear();

    p.host = p.host.trimmed();
    p.user = p.user.trimmed();
    if (p.host.isEmpty() || p.user.isEmpty())
        return failJson(QStringLiteral("主机与用户名不能为空"));
    if (p.port < 1 || p.port > 65535)
        return failJson(QStringLiteral("端口号不合法：%1").arg(p.port));
    if (p.auth == SshAuthKind::PublicKey && p.privateKeyPath.trimmed().isEmpty())
        return failJson(QStringLiteral("公钥认证需要填写私钥文件路径"));

    const QString secret = obj[QStringLiteral("secret")].toString();
    if (secret.isEmpty()) {
        // 表单没带 secret = 只改其他字段，沿用已存凭据。若是新建且从未存过口令，
        // 密码认证就没有可用凭据 —— 直接拒，别让一条连不上的配置进列表。
        const SshProfile* old = SshProfileStore::instance().find(p.id);
        if (old) {
            p.secretBlob = old->secretBlob;
        } else if (p.auth == SshAuthKind::Password) {
            return failJson(QStringLiteral("请填写登录口令"));
        }
    } else {
        // 立刻加密，明文绝不进内存表：store 里的条目一旦带上明文，就会在每次
        // saveToDisk()（哪怕是因为改别的主机而触发）时被反复重新加密回写。
        p.secretBlob = SshSecret::protect(secret);
    }

    SshProfileStore::instance().save(p);

    // 地址/凭据可能已经变了，旧连接里那份 SshProfile 是过期的 —— 拆掉让下次操作
    // 重建。已打开的工程不受影响：它的 RemoteFileSystem 还共享着旧客户端。
    const auto old = _endpoints.take(p.id);
    if (old) {
        old->fs->shutDown();
        old->cmd->shutDown();
    }

    QJsonObject o;
    o[QStringLiteral("ok")] = true;
    o[QStringLiteral("profile")] = profileJson(p);
    return o;
}

QJsonObject SshProjectManager::removeProfile(const QString& profileId)
{
    SshProfileStore::instance().remove(profileId);
    const auto ep = _endpoints.take(profileId);
    if (ep) {
        ep->fs->shutDown();
        ep->cmd->shutDown();
    }
    QJsonObject o;
    o[QStringLiteral("ok")] = true;
    return o;
}

// ──────────────────────────────────────────────────────────────────────
//  端点（一对连接）
// ──────────────────────────────────────────────────────────────────────

QSharedPointer<SshProjectManager::Endpoint> SshProjectManager::endpointFor(
    const QString& profileId, QString* err)
{
    if (auto existing = _endpoints.value(profileId); existing)
        return existing;

    const SshProfile* found = SshProfileStore::instance().find(profileId);
    if (!found) {
        *err = QStringLiteral("未找到该主机配置，请重新保存连接");
        return {};
    }
    SshProfile profile = *found;
    if (profile.secretBlob.isEmpty()) {
        if (profile.auth == SshAuthKind::Password) {
            *err = QStringLiteral("%1 没有保存口令，请在连接设置里重新输入").arg(profile.displayName());
            return {};
        }
    } else {
        profile.secret = SshSecret::unprotect(profile.secretBlob);
        if (profile.secret.isEmpty()) {
            // DPAPI 绑定"本机 + 本账户"，把配置目录拷到别的机器必然走到这里。
            // 这是预期失败，不能退化成"那就明文试试"。
            *err = QStringLiteral("%1 的凭据解密失败（配置目录若从别的机器拷贝过来必然如此），"
                                  "请重新输入口令").arg(profile.displayName());
            return {};
        }
    }
    if (!profile.isValid()) {
        *err = QStringLiteral("该主机配置不完整");
        return {};
    }

    auto ep = QSharedPointer<Endpoint>::create();
    ep->profileId = profileId;
    ep->endpointKey = profile.endpointKey();
    ep->profileName = profile.displayName();
    // 删除器必须是 destroyDeferred：最后一个引用可能在 GUI 线程归零
    // （saveProfile/removeProfile/disconnectHost 都会 erase endpoint），
    // 而析构要等在途命令收尾，直接 delete 会把界面卡住。
    auto makeClient = [&profile](SshClient::Role role) {
        return QSharedPointer<SshClient>(new SshClient(profile, role),
                                         &SshClient::destroyDeferred);
    };
    ep->fs = makeClient(SshClient::Role::FileSystem);
    ep->cmd = makeClient(SshClient::Role::Command);
    ep->remoteFs = QSharedPointer<RemoteFileSystem>::create(ep->fs, ep->cmd);
    _endpoints.insert(profileId, ep);

    connect(ep->fs.data(), &SshClient::connectionLost, this,
            [this](const QString& endpointKey, const SshError& e) {
                qWarning() << "[SshProjectManager] 连接中断" << endpointKey << e.message;
                Q_EMIT endpointLost(endpointKey);
            });
    connect(ep->cmd.data(), &SshClient::connectionLost, this,
            [this](const QString& endpointKey, const SshError& e) {
                qWarning() << "[SshProjectManager] 命令通道中断" << endpointKey << e.message;
                Q_EMIT endpointLost(endpointKey);
            });
    return ep;
}

void SshProjectManager::connectPair(const QSharedPointer<Endpoint>& ep,
                                    const std::shared_ptr<QPromise<QJsonObject>>& promise,
                                    std::function<void()> done)
{
    ep->fs->connectTo().then(this, [this, ep, promise, done](const QFuture<SshConnectResult>& f) {
        const SshConnectResult r = f.result();
        if (r.error) {
            resolve(promise, errorJson(r.error));
            return;
        }
        ep->serverVersion = r.serverVersion;
        // exec 角色连不上也要把刚建好的 SFTP 连接拆掉：留着它，"打开工程"就只剩
        // 半个后端 —— 文件工具能用，一调 exec/终端就 NotConnected，而 UI 上明明
        // 显示"已连接"。要么两条都在，要么一条都不留。
        ep->cmd->connectTo().then(this, [this, ep, promise, done](const QFuture<SshConnectResult>& f2) {
            const SshConnectResult r2 = f2.result();
            if (r2.error) {
                const QJsonObject o = errorJson(r2.error);
                ep->fs->shutDown();
                resolve(promise, o);
                return;
            }
            if (done)
                done();
        });
    });
}

QFuture<QJsonObject> SshProjectManager::connectHost(const QString& profileId)
{
    auto promise = std::make_shared<QPromise<QJsonObject>>();
    promise->start();
    const QFuture<QJsonObject> future = promise->future();

    QString err;
    const auto ep = endpointFor(profileId, &err);
    if (!ep) {
        resolve(promise, failJson(err));
        return future;
    }
    connectPair(ep, promise, [promise, ep]() {
        QJsonObject o;
        o[QStringLiteral("ok")] = true;
        o[QStringLiteral("profileId")] = ep->profileId;
        o[QStringLiteral("endpointKey")] = ep->endpointKey;
        o[QStringLiteral("name")] = ep->profileName;
        o[QStringLiteral("serverVersion")] = ep->serverVersion;
        resolve(promise, o);
    });
    return future;
}

// 用户点了"信任此主机"。把指纹交给持有着它的那个客户端去落盘 —— 只有 SshClient
// 知道 host/port 和上次握手收到的原始 key blob，本层不经手任何密钥材料。
QFuture<QJsonObject> SshProjectManager::trustHostKey(const QString& profileId,
                                                     const QString& fingerprint)
{
    auto promise = std::make_shared<QPromise<QJsonObject>>();
    promise->start();
    const QFuture<QJsonObject> future = promise->future();

    if (fingerprint.trimmed().isEmpty()) {
        resolve(promise, failJson(QStringLiteral("缺少指纹，请重新连接后再确认")));
        return future;
    }
    const auto ep = _endpoints.value(profileId);
    if (!ep) {
        // 待确认的密钥存在 SshClient 的内存里，端点没了就没有可信任的对象。
        // 这里不去按 profile 重建连接：重建会重开一次握手，而"确认"必须针对用户
        // 刚才看过的那把密钥，不能是另一轮协商的结果。
        resolve(promise, failJson(QStringLiteral("确认已超时，请重新连接该主机")));
        return future;
    }
    // 两个角色都要问一遍：指纹对不上的一方会返回 InvalidState 而不写任何东西。
    // 之所以可能两边都持有同一把，是因为 fs 与 cmd 各自独立握手；只要有一边记上
    // 了信任，重试连接时两遍都会通过 known_hosts 校验。
    ep->fs->trustPendingHostKey(fingerprint).then(
        this, [this, ep, promise, fingerprint](const QFuture<SshOpResult>& f) {
            const bool first = f.result().ok;
            ep->cmd->trustPendingHostKey(fingerprint).then(
                this, [promise, first](const QFuture<SshOpResult>& f2) {
                    if (first || f2.result().ok) {
                        QJsonObject o;
                        o[QStringLiteral("ok")] = true;
                        resolve(promise, o);
                        return;
                    }
                    // 两边都没有待确认密钥 = 那轮握手已被覆盖（或端点被重建过），
                    // 此时用户看到的指纹不再对应任何真实密钥，必须让他重新连一次。
                    resolve(promise, failJson(QStringLiteral("该指纹已失效，请重新连接后核对"),
                                              QStringLiteral("invalidState")));
                });
        });
    return future;
}

void SshProjectManager::listAt(const QSharedPointer<Endpoint>& ep, const QString& path,
                               const std::shared_ptr<QPromise<QJsonObject>>& promise)
{
    if (path.trimmed().isEmpty()) {
        // 空路径 = "先看我的家目录"。"." 的 realpath 由 sftp-server 展开成它的起始
        // 工作目录，也就是该用户的 home —— 这样就不用在客户端硬编码 /home/xxx，
        // 也不依赖 exec 通道（浏览时那条通道还没建）。
        ep->fs->realPath(QStringLiteral("."))
            .then(this, [this, ep, promise](const QFuture<SshStatResult>& f) {
                const SshStatResult r = f.result();
                if (r.error) {
                    resolve(promise, errorJson(r.error));
                    return;
                }
                listAt(ep, r.info[QStringLiteral("path")].toString(), promise);
            });
        return;
    }
    ep->fs->listDir(path).then(this, [promise, path, ep](const QFuture<SshListResult>& f) {
        const SshListResult r = f.result();
        if (r.error) {
            resolve(promise, errorJson(r.error));
            return;
        }
        QJsonObject o;
        o[QStringLiteral("ok")] = true;
        o[QStringLiteral("path")] = path;
        o[QStringLiteral("entries")] = r.entries;
        // 状态行顺带报一下对面是什么实现：OpenSSH 的 sftp-server 与 nginx/别的网关
        // 行为差别很大（后者常常 22 端口能握手但不给 sftp 子系统），出问题时第一眼就看这里。
        o[QStringLiteral("serverVersion")] = ep->serverVersion;
        resolve(promise, o);
    });
}

QFuture<QJsonObject> SshProjectManager::listDir(const QString& profileId, const QString& path)
{
    auto promise = std::make_shared<QPromise<QJsonObject>>();
    promise->start();
    const QFuture<QJsonObject> future = promise->future();

    QString err;
    const auto ep = endpointFor(profileId, &err);
    if (!ep) {
        resolve(promise, failJson(err));
        return future;
    }
    // 浏览只需要 SFTP 角色在线；exec 角色留到真正打开工程时再连，免得点几下目录
    // 就在服务器上白挂一条 shell 通道。
    ep->fs->connectTo().then(this, [this, ep, promise, path](const QFuture<SshConnectResult>& f) {
        const SshConnectResult r = f.result();
        if (r.error) {
            resolve(promise, errorJson(r.error));
            return;
        }
        ep->serverVersion = r.serverVersion;
        listAt(ep, path, promise);
    });
    return future;
}

QFuture<QJsonObject> SshProjectManager::openProject(const QString& profileId,
                                                    const QString& remotePath)
{
    auto promise = std::make_shared<QPromise<QJsonObject>>();
    promise->start();
    const QFuture<QJsonObject> future = promise->future();

    QString dirErr;
    const QString dir = remoteDir(remotePath, &dirErr);
    if (dir.isEmpty()) {
        resolve(promise, failJson(dirErr));
        return future;
    }
    QString err;
    const auto ep = endpointFor(profileId, &err);
    if (!ep) {
        resolve(promise, failJson(err));
        return future;
    }
    connectPair(ep, promise, [this, ep, promise, dir]() {
        ep->fs->stat(dir).then(this, [this, ep, promise, dir](const QFuture<SshStatResult>& f) {
            const SshStatResult r = f.result();
            if (r.error) {
                resolve(promise, errorJson(r.error));
                return;
            }
            if (!r.info[QStringLiteral("isDir")].toBool()) {
                resolve(promise, failJson(QStringLiteral("%1 不是目录").arg(dir),
                                          QStringLiteral("notFound")));
                return;
            }
            // 身份三元组：uri 是键、dir 是远端路径、remoteFs 是活的后端，必须一起
            // 交给注册方。钩子返回 false 表示注册被拒，此时一个字节都不该写下去。
            const QString uri = SshProfile::projectUri(ep->endpointKey, dir);
            if (!_registerHook || !_registerHook(uri, dir, ep->remoteFs)) {
                resolve(promise, failJson(QStringLiteral("远程工程注册失败，请检查该目录是否已在其他工程中打开")));
                return;
            }
            QJsonObject o;
            o[QStringLiteral("ok")] = true;
            o[QStringLiteral("uri")] = uri;
            o[QStringLiteral("projectDir")] = dir;
            o[QStringLiteral("endpointKey")] = ep->endpointKey;
            o[QStringLiteral("profileId")] = ep->profileId;
            o[QStringLiteral("name")] = ep->profileName;
            resolve(promise, o);
        });
    });
    return future;
}

QFuture<QJsonObject> SshProjectManager::listDirForUri(const QString& uri, const QString& path)
{
    QString endpointKey;
    QString root;
    if (!SshProfile::parseProjectUri(uri, &endpointKey, &root)) {
        return QtFuture::makeReadyValueFuture(
            failJson(QStringLiteral("不是合法的远程工程标识：%1").arg(uri)));
    }
    const SshProfile* found = SshProfileStore::instance().findByEndpointKey(endpointKey);
    if (!found) {
        return QtFuture::makeReadyValueFuture(
            failJson(QStringLiteral("%1 对应的主机连接配置已删除，请重新添加后再浏览该工程").arg(endpointKey)));
    }
    // 空路径 = 工程根：调用方（文件树）只关心"工程里有什么"，不该自己去拼对端路径。
    return listDir(found->id, path.trimmed().isEmpty() ? root : path);
}

QFuture<QJsonObject> SshProjectManager::openProjectUri(const QString& uri)
{
    QString endpointKey;
    QString path;
    if (!SshProfile::parseProjectUri(uri, &endpointKey, &path)) {
        return QtFuture::makeReadyValueFuture(
            failJson(QStringLiteral("不是合法的远程工程标识：%1").arg(uri)));
    }
    const SshProfile* found = SshProfileStore::instance().findByEndpointKey(endpointKey);
    if (!found) {
        // 分组还在会话列表里、配置却已删除：报错并让用户重加连接。这里若退化成
        // "按同名本地目录打开"，就是拿 D:\home\dev\app 去读写本机磁盘。
        return QtFuture::makeReadyValueFuture(
            failJson(QStringLiteral("%1 对应的主机连接配置已删除，请重新添加后再打开该工程").arg(endpointKey)));
    }
    const QString profileId = found->id;
    return openProject(profileId, path);
}

QFuture<QJsonObject> SshProjectManager::disconnectHost(const QString& profileId)
{
    auto promise = std::make_shared<QPromise<QJsonObject>>();
    promise->start();
    const QFuture<QJsonObject> future = promise->future();

    const auto ep = _endpoints.take(profileId);
    if (ep) {
        ep->fs->shutDown();
        ep->cmd->shutDown();
    }
    // 幂等：没连过也算成功。注意"已打开的工程 + 手动断开"只是暂时断开 ——
    // RemoteFileSystem 共享着同一对客户端，下次工具调用会在自己的工作线程上
    // 重连一次（这是它的契约，见 RemoteFileSystem.h）。真要彻底放手得先关工程。
    QJsonObject o;
    o[QStringLiteral("ok")] = true;
    resolve(promise, o);
    return future;
}

QJsonObject SshProjectManager::connections() const
{
    QJsonObject root;
    for (auto it = _endpoints.constBegin(); it != _endpoints.constEnd(); ++it) {
        const auto& ep = it.value();
        QJsonObject o;
        o[QStringLiteral("endpointKey")] = ep->endpointKey;
        o[QStringLiteral("name")] = ep->profileName;
        o[QStringLiteral("serverVersion")] = ep->serverVersion;
        o[QStringLiteral("fsConnected")] = ep->fs->isConnected();
        o[QStringLiteral("cmdConnected")] = ep->cmd->isConnected();
        o[QStringLiteral("connected")] = ep->fs->isConnected() && ep->cmd->isConnected();
        root[it.key()] = o;
    }
    return root;
}
