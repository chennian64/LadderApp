#ifndef SSHPROFILE_H
#define SSHPROFILE_H

#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QJsonArray>
#include <QByteArray>
#include <QList>
#include "MVAIChat_global.h"

// 一条 SSH 主机连接配置。id 是稳定主键（uuid），profileId + remotePath 唯一
// 确定一个远程项目；host/port/user 可变而不影响已打开项目的归属判定。
enum class SshAuthKind {
    Password,
    PublicKey
};

// 远程项目/连接的机器可读标识。统一走 ssh://[user@]host[:port]/path 形式，
// 解析与生成都只经 SshProfile::endpointKey() / projectUri() 两个出口，
// 避免各处手拼字符串（sanitizePathForDir 那类编码对 @ 和 : 的处理并不一致）。
struct MVAICHAT_EXPORT SshProfile {
    QString id;                        // uuid，落盘主键
    QString name;                      // 展示用别名，可空（空则回退 user@host）
    QString host;
    int port = 22;
    QString user;
    SshAuthKind auth = SshAuthKind::Password;
    QString privateKeyPath;            // PublicKey：私钥文件（支持 OpenSSH 与 PEM 格式）

    // 口令 / 私钥 passphrase。仅驻内存，落盘走 DPAPI 加密后另存 secretBlob。
    QString secret;
    QByteArray secretBlob;             // 从 ssh_profiles.json 读出的加密态

    bool isValid() const { return !host.isEmpty() && !user.isEmpty(); }
    QString displayName() const;

    // "user@host:port" — 连接复用键（同一 profile 的多个角色客户端共享）。
    QString endpointKey() const;

    // 远程项目 URI："ssh://user@host:port/abs/path"（不含 profileId，profileId 另存）。
    static QString projectUri(const QString& endpointKeyPart, const QString& remotePath);
    // 这个字符串是不是一条远程项目 URI。工程身份键、聊天元数据里的 projectUri
    // 都靠它判远程/本地，不要在别处再手写 "ssh://" 前缀比较。
    static bool isProjectUri(const QString& uri);
    // projectUri() 的逆运算：拆出 endpointKey（"user@host:port"，可直接喂给
    // SshProfileStore::findByEndpointKey）与远端绝对路径。解码只走这一个口子 ——
    // 各处手拆字符串的话，一旦某处漏了 '/' 规范化，同一个工程就能被认成两个身份。
    // 非 ssh:// 前缀或结构不完整返回 false 且不出参数。
    static bool parseProjectUri(const QString& uri,
                                QString* endpointKeyPart, QString* remotePath);

    QJsonObject toJson() const;
    // fromJson 不解密 secret（无 UI 上下文），只填 secretBlob，由调用方按需解锁。
    static SshProfile fromJson(const QJsonObject& obj);

    static QString authKindToString(SshAuthKind kind);
    static SshAuthKind authKindFromString(const QString& s);
};

// 主机密码/私钥 passphrase 的加解密落盘（Windows DPAPI，绑当前用户 + 应用熵）。
// 非 Windows 平台无等价物，返回空 QByteArray 并在日志里告警：此时凭据不入库，
// 每次连接需重新输入，而不是静默明文写盘。
namespace SshSecret {
MVAICHAT_EXPORT QByteArray protect(const QString& plain);
MVAICHAT_EXPORT QString unprotect(const QByteArray& blob);
}

// ssh_profiles.json 的读写。GUI 线程专用（文件小、只在设置页与连接管理器里访问）。
class MVAICHAT_EXPORT SshProfileStore {
public:
    static SshProfileStore& instance();

    const QList<SshProfile>& profiles() const { return _profiles; }
    // 未找到返回 nullptr（返回指针指向内部容器，重Load 后失效；调用方按值拷贝用）
    const SshProfile* find(const QString& id) const;
    // 按 "user@host:port" 找（远程项目 URI 只有 endpointKey 时反查配置）
    const SshProfile* findByEndpointKey(const QString& key) const;

    // upsert by id；id 为空则生成 uuid。
    void save(const SshProfile& profile);
    void remove(const QString& id);

    QString storePath() const;
    bool loadFromDisk();
    bool saveToDisk();

private:
    SshProfileStore() = default;
    QList<SshProfile> _profiles;
    bool _loaded = false;
};

#endif // SSHPROFILE_H
