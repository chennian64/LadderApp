#include "SshKnownHosts.h"

#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QSaveFile>
#include <QCryptographicHash>
#include <QStandardPaths>
#include <QLockFile>
#include <QDebug>
#include <libssh2.h>

namespace {

// 条目格式：host:port<TAB>keyType<TAB>base64(hostkey blob)
// '#' 开头为注释。keyType 只是注记，比对一律按 blob —— 让服务器换个算法名
// 自称不会改变身份判定。
QString serializeHostPort(const QString& host, int port)
{
    return port == 22 ? host : QStringLiteral("%1:%2").arg(host).arg(port);
}

// hostkey blob 的第一个字段就是算法名（SSH wire format 的 string），直接取出来
// 比查 libssh2 的 type 枚举更准（type 枚举不区分 ecdsa 的 SHA256/384/521 之外的
// 新算法，而算法名是服务器自己声明的）。
QString algorithmNameFromBlob(const QByteArray& blob)
{
    if (blob.size() < 4)
        return QStringLiteral("unknown");
    const auto u32 = [](const uchar* p) -> quint32 {
        return (quint32(p[0]) << 24) | (quint32(p[1]) << 16) | (quint32(p[2]) << 8) | quint32(p[3]);
    };
    const quint32 len = u32(reinterpret_cast<const uchar*>(blob.constData()));
    if (len == 0 || len > quint32(blob.size() - 4) || len > 64)
        return QStringLiteral("unknown");
    return QString::fromLatin1(blob.mid(4, int(len)));
}

QList<SshKnownHosts::Entry> readEntries()
{
    QList<SshKnownHosts::Entry> out;
    QFile f(SshKnownHosts::storePath());
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text))
        return out;
    while (!f.atEnd()) {
        const QByteArray line = f.readLine().trimmed();
        if (line.isEmpty() || line.startsWith('#'))
            continue;
        const QList<QByteArray> parts = line.split('\t');
        if (parts.size() < 3)
            continue;
        SshKnownHosts::Entry e;
        e.hostPort = QString::fromUtf8(parts.at(0));
        e.keyType = QString::fromUtf8(parts.at(1));
        e.keyBlob = QByteArray::fromBase64(parts.at(2));
        if (e.hostPort.isEmpty() || e.keyBlob.isEmpty())
            continue;
        out.append(e);
    }
    return out;
}

bool writeEntries(const QList<SshKnownHosts::Entry>& list)
{
    const QString path = SshKnownHosts::storePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        qWarning() << "SshKnownHosts: cannot write" << f.errorString();
        return false;
    }
    f.write("# MVisionAIAgent known SSH host keys. One entry per line:\n"
            "#   host:port<TAB>keytype<TAB>base64(hostkey blob)\n"
            "# Delete a line to force re-confirmation of that host.\n");
    for (const SshKnownHosts::Entry& e : list) {
        f.write(e.hostPort.toUtf8());
        f.putChar('\t');
        f.write(e.keyType.toUtf8());
        f.putChar('\t');
        f.write(e.keyBlob.toBase64());
        f.putChar('\n');
    }
    return f.commit();
}

// trust/remove 的"读-改-写"临界区锁：UI 上两个主机的信任确认/删除可能并发，
// 不加锁会互相覆盖丢条目。verify 只读，且 writeEntries 走 QSaveFile 原子 rename，
// 读到旧版或新版完整文件都可接受，故不加锁。
class StoreLock {
public:
    StoreLock()
        : _lock(SshKnownHosts::storePath() + QStringLiteral(".lock"))
    {
        _lock.setStaleLockTime(5000);
        _ok = _lock.tryLock(3000);
    }
    bool isLocked() const { return _ok; }
private:
    QLockFile _lock;
    bool _ok = false;
};

}   // namespace

QString SshKnownHosts::storePath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/ssh_known_hosts");
}

SshKnownHosts::Decision SshKnownHosts::verify(const QString& host, int port,
                                              const QByteArray& keyBlob,
                                              QString* outKeyTypeName)
{
    const QString hp = serializeHostPort(host, port);
    const QString alg = algorithmNameFromBlob(keyBlob);
    if (outKeyTypeName)
        *outKeyTypeName = alg;

    Decision dec = Decision::Unknown;
    for (const Entry& e : readEntries()) {
        if (e.hostPort != hp)
            continue;
        // 同 host:port 允许多条（服务器同时挂 rsa + ed25519 是正常的），
        // 任意一条逐字节相同即认为可信；全不相同才算 Mismatch。
        if (e.keyBlob == keyBlob)
            return Decision::Trusted;
        dec = Decision::Mismatch;
    }
    return dec;
}

bool SshKnownHosts::trust(const QString& host, int port,
                          const QByteArray& keyBlob, const QString& keyTypeName)
{
    Q_UNUSED(keyTypeName);
    if (keyBlob.isEmpty())
        return false;
    StoreLock lock;
    if (!lock.isLocked())
        return false;
    const QString hp = serializeHostPort(host, port);
    // 算法名一律以 blob 首字段为准：传入的 keyTypeName 在旧版本里可能是
    // "ssh-rsa"（libssh2 把 rsa-sha2-256/512 映射成了 RSA 枚举），按旧名匹配
    // 会让同一算法的条目永远覆盖不掉、反复 Mismatch，或不同算法互覆。
    const QString alg = algorithmNameFromBlob(keyBlob);
    QList<Entry> list = readEntries();
    bool replaced = false;
    for (Entry& e : list) {
        if (e.hostPort != hp)
            continue;
        // 同算法条目原地覆盖（同主机允许并存 rsa + ed25519）；blob 已相同的
        // 旧记录也顺手刷新算法名。
        if (e.keyType == alg || e.keyBlob == keyBlob) {
            e.keyType = alg;
            e.keyBlob = keyBlob;
            replaced = true;
            break;
        }
    }
    if (!replaced) {
        Entry e;
        e.hostPort = hp;
        e.keyType = alg;
        e.keyBlob = keyBlob;
        list.append(e);
    }
    return writeEntries(list);
}

bool SshKnownHosts::remove(const QString& hostPort)
{
    StoreLock lock;
    if (!lock.isLocked())
        return false;
    QList<Entry> list = readEntries();
    const int before = list.size();
    QList<Entry> kept;
    for (const Entry& e : list) {
        if (e.hostPort != hostPort)
            kept.append(e);
    }
    if (kept.size() == before)
        return false;
    return writeEntries(kept);
}

QList<SshKnownHosts::Entry> SshKnownHosts::entries()
{
    return readEntries();
}

QString SshKnownHosts::fingerprint(const QByteArray& keyBlob)
{
    if (keyBlob.isEmpty())
        return {};
    // 与 OpenSSH 的 "SHA256:xxx" 同形：标准 base64（+/）去 padding，便于用户拿
    // ssh-keygen -lf 的输出核对。用 base64url 会把 +/ 换成 -_，核对时对不上，
    // 而这个字符串的全部意义就是能被人工核对。
    const QByteArray raw = QCryptographicHash::hash(keyBlob, QCryptographicHash::Sha256);
    return QStringLiteral("SHA256:")
        + QString::fromLatin1(raw.toBase64(QByteArray::OmitTrailingEquals));
}
