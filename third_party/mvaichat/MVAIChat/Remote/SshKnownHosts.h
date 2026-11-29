#ifndef SSHKNOWNHOSTS_H
#define SSHKNOWNHOSTS_H

#include <QString>
#include <QByteArray>
#include <QList>
#include "MVAIChat_global.h"

// 已知主机密钥表（AppDataLocation/ssh_known_hosts），TOFU 语义。
//
// 为什么必须自己实现这一层：libssh2 的 session_startup / handshake 只做密钥
// 协商，**不会**校验服务器身份。不校验就直接认证的话，中间人可以终止 SSH 后
// 冒充服务器收下我们发出的密码/私钥签名——而这个应用还会往远端写文件，
// 一旦连错主机就是数据投毒。所以 SshClient 在握手之后、认证之前强制查这张表，
// Unknown 一律拒绝，只有用户显式确认过（verify == Trusted）才继续。
//
// 存的是 hostkey 原始 blob 的 base64，而不是 OpenSSH 的指纹字符串：与
// libssh2_session_hostkey() 的返回逐字节比对即可，省掉一套指纹编码/解析，
// 也避免了不同指纹算法（MD5/SHA256、hex/colon/base64）互相不一致的问题。
// 代价是与 ~/.ssh/known_hosts 不互通——首次连接由用户确认，而不是继承系统信任。
namespace SshKnownHosts {

enum class Decision {
    Trusted,     // 表里有同一条目且逐字节相同
    Unknown,     // 表里没有该 host:port —— 需要用户确认
    Mismatch,    // 表里有但内容不同：可能是中间人，也可能是服务器重装了密钥
};

struct Entry {
    QString hostPort;      // "host:22"，非默认端口才带端口号
    QString keyType;       // "ssh-ed25519" 等，仅用于展示
    QByteArray keyBlob;
};

MVAICHAT_EXPORT QString storePath();

MVAICHAT_EXPORT Decision verify(const QString& host, int port,
                                const QByteArray& keyBlob, QString* outKeyTypeName = nullptr);

// 写入/覆盖一条信任。仅在用户明确点"信任此主机"后调用。
MVAICHAT_EXPORT bool trust(const QString& host, int port,
                           const QByteArray& keyBlob, const QString& keyTypeName);

MVAICHAT_EXPORT bool remove(const QString& hostPort);
MVAICHAT_EXPORT QList<Entry> entries();

// SHA256 指纹，形如 OpenSSH 的 "SHA256:AbC...=" （无 padding），仅用于 UI 展示与
// 让用户跟服务器管理员口述核对。不参与比对逻辑。
MVAICHAT_EXPORT QString fingerprint(const QByteArray& keyBlob);

}   // namespace SshKnownHosts

#endif  // SSHKNOWNHOSTS_H
