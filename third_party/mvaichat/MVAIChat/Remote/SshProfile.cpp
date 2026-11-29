#include "SshProfile.h"

#include <QUuid>
#include <QJsonDocument>
#include <QFile>
#include <QFileInfo>
#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>
#include <QDebug>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wincrypt.h>
#endif

QString SshProfile::displayName() const
{
    if (!name.trimmed().isEmpty())
        return name.trimmed();
    return endpointKey();
}

QString SshProfile::endpointKey() const
{
    const int p = (port > 0 && port != 22) ? port : 22;
    return QStringLiteral("%1@%2:%3").arg(user, host).arg(p);
}

namespace {
constexpr QLatin1String kSshUriPrefix("ssh://");
}

QString SshProfile::projectUri(const QString& endpointKeyPart, const QString& remotePath)
{
    // remotePath 一律以 '/' 开头的绝对路径存入；缺斜杠时补上，
    // 使 "ssh://u@h:22" + "src/x" 与 "/src/x" 得到同一个 URI（否则同一项目
    // 会在项目列表里出现两条，且各自的 chats/ 目录不同）。
    QString path = remotePath.trimmed();
    if (!path.startsWith(QLatin1Char('/')))
        path.prepend(QLatin1Char('/'));
    if (path.endsWith(QLatin1Char('/')) && path.size() > 1)
        path.chop(1);
    return QString(kSshUriPrefix) + endpointKeyPart + path;
}

bool SshProfile::isProjectUri(const QString& uri)
{
    // 区分大小写：URI 只由 projectUri() 生成，恒为小写。手写的 "SSH://" 不当远程工程，
    // 宁可当作一个不存在的本地目录（读不到就报错），也不要拿远程后端去写本机文件。
    return uri.startsWith(kSshUriPrefix);
}

bool SshProfile::parseProjectUri(const QString& uri,
                                 QString* endpointKeyPart, QString* remotePath)
{
    if (!isProjectUri(uri))
        return false;
    const QString rest = uri.mid(kSshUriPrefix.size());
    // 身份串结构固定是 "user@host:port/path"（由 projectUri()+endpointKey() 生成），
    // 所以这里按第一个 '/' 切路径、要求 endpoint 段必带 '@'，不做任何容错猜测：
    // 猜出来的身份会把会话/文件写到另一台主机的工程上。
    const int slash = rest.indexOf(QLatin1Char('/'));
    if (slash < 0 || slash == rest.size() - 1)
        return false;
    const QString endpoint = rest.left(slash);
    if (!endpoint.contains(QLatin1Char('@')))
        return false;
    *endpointKeyPart = endpoint;
    *remotePath = rest.mid(slash);
    return true;
}

QString SshProfile::authKindToString(SshAuthKind kind)
{
    return kind == SshAuthKind::PublicKey ? QStringLiteral("key") : QStringLiteral("password");
}

SshAuthKind SshProfile::authKindFromString(const QString& s)
{
    return s.compare(QStringLiteral("key"), Qt::CaseInsensitive) == 0
        ? SshAuthKind::PublicKey : SshAuthKind::Password;
}

QJsonObject SshProfile::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("id")] = id;
    o[QStringLiteral("name")] = name;
    o[QStringLiteral("host")] = host;
    o[QStringLiteral("port")] = port;
    o[QStringLiteral("user")] = user;
    o[QStringLiteral("auth")] = authKindToString(auth);
    o[QStringLiteral("privateKeyPath")] = privateKeyPath;
    // 口令/ passphrase 以 DPAPI 密文入库；blob 为空则视为"未保存凭据"，
    // 连接时由 UI 追问，绝不回退成明文 JSON。
    if (!secret.isEmpty())
        o[QStringLiteral("secretBlob")] = QString::fromLatin1(SshSecret::protect(secret).toBase64());
    else if (!secretBlob.isEmpty())
        o[QStringLiteral("secretBlob")] = QString::fromLatin1(secretBlob.toBase64());
    return o;
}

SshProfile SshProfile::fromJson(const QJsonObject& obj)
{
    SshProfile p;
    p.id = obj[QStringLiteral("id")].toString();
    p.name = obj[QStringLiteral("name")].toString();
    p.host = obj[QStringLiteral("host")].toString();
    p.port = obj[QStringLiteral("port")].toInt(22);
    p.user = obj[QStringLiteral("user")].toString();
    p.auth = authKindFromString(obj[QStringLiteral("auth")].toString());
    p.privateKeyPath = obj[QStringLiteral("privateKeyPath")].toString();
    const QString b64 = obj[QStringLiteral("secretBlob")].toString();
    if (!b64.isEmpty())
        p.secretBlob = QByteArray::fromBase64(b64.toLatin1());
    if (p.id.isEmpty())
        p.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    return p;
}

// ──────────────────────────────────────────────────────────────────────
//  凭据加解密（Windows DPAPI，CRYPTPROTECT_CURRENT_USER + 应用熵）
//
//  为什么不用 Qt 自带：Qt 无跨平台的对称加密设施，而 crypt32 已随 libssh2
//  的 WinCNG 后端链进来了，零新增依赖。DPAPI 密文只对"同一台机器 + 同一个
//  Windows 用户"可解，因此拷 ssh_profiles.json 到别的机器/账户就解不开——
//  这是特性不是缺陷（防止配置目录被当成可搬运的凭据库）。
//
//  应用熵的作用：同账户下的其他进程默认也能调 CryptUnprotectData，加上我们
//  自己的熵后，攻击者必须同时拿到这段常量才能解密，挡掉"随手解全部 DPAPI"。
//  它不是密钥（就编在二进制里），不要把它当成强隔离手段。
// ──────────────────────────────────────────────────────────────────────

static const char kSshEntropy[] = "MVisionAIAgent.ssh_profiles.v1";

QByteArray SshSecret::protect(const QString& plain)
{
#ifdef Q_OS_WIN
    if (plain.isEmpty())
        return {};
    QByteArray utf8 = plain.toUtf8();
    DATA_BLOB in{};
    in.cbData = static_cast<DWORD>(utf8.size());
    in.pbData = reinterpret_cast<BYTE*>(utf8.data());
    DATA_BLOB entropy{};
    entropy.cbData = static_cast<DWORD>(sizeof(kSshEntropy) - 1);
    entropy.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(kSshEntropy));

    DATA_BLOB out{};
    if (!CryptProtectData(&in, L"MVAIChat SSH", &entropy, nullptr, nullptr,
                          CRYPTPROTECT_UI_FORBIDDEN, &out)) {
        qWarning() << "SshSecret::protect failed, err=" << GetLastError();
        return {};
    }
    QByteArray result(reinterpret_cast<const char*>(out.pbData), static_cast<int>(out.cbData));
    SecureZeroMemory(out.pbData, out.cbData);
    CryptMemFree(out.pbData);
    return result;
#else
    Q_UNUSED(plain);
    qWarning() << "SshSecret::protect: no secure storage on this platform; credentials will not be saved.";
    return {};
#endif
}

QString SshSecret::unprotect(const QByteArray& blob)
{
#ifdef Q_OS_WIN
    if (blob.isEmpty())
        return {};
    DATA_BLOB in{};
    // CryptProtectData 会改写输入缓冲区（加/去 PKCS7 填充），必须给一份可写副本，
    // 直接传 QByteArray::data() 而用 const 版本会在只读页上崩。
    QByteArray writable = blob;
    in.cbData = static_cast<DWORD>(writable.size());
    in.pbData = reinterpret_cast<BYTE*>(writable.data());
    DATA_BLOB entropy{};
    entropy.cbData = static_cast<DWORD>(sizeof(kSshEntropy) - 1);
    entropy.pbData = reinterpret_cast<BYTE*>(const_cast<char*>(kSshEntropy));

    DATA_BLOB out{};
    if (!CryptUnprotectData(&in, nullptr, &entropy, nullptr, nullptr,
                            CRYPTPROTECT_UI_FORBIDDEN, &out)) {
        // 跨机器/跨用户拷贝配置目录后必然走到这里（DPAPI 绑账户），属预期失败。
        qWarning() << "SshSecret::unprotect failed, err=" << GetLastError();
        return {};
    }
    QString result = QString::fromUtf8(reinterpret_cast<const char*>(out.pbData),
                                       static_cast<int>(out.cbData));
    SecureZeroMemory(out.pbData, out.cbData);
    CryptMemFree(out.pbData);
    return result;
#else
    Q_UNUSED(blob);
    return {};
#endif
}

// ──────────────────────────────────────────────────────────────────────

SshProfileStore& SshProfileStore::instance()
{
    static SshProfileStore store;
    return store;
}

QString SshProfileStore::storePath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/ssh_profiles.json");
}

bool SshProfileStore::loadFromDisk()
{
    _profiles.clear();
    _loaded = true;
    QFile f(storePath());
    if (!f.exists())
        return true;
    if (!f.open(QIODevice::ReadOnly)) {
        qWarning() << "SshProfileStore: cannot open" << f.errorString();
        return false;
    }
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject())
        return true;   // 坏文件按"无配置"处理，保存时覆盖
    const QJsonArray arr = doc.object()[QStringLiteral("profiles")].toArray();
    for (const QJsonValue& v : arr)
        _profiles.append(SshProfile::fromJson(v.toObject()));
    return true;
}

bool SshProfileStore::saveToDisk()
{
    QJsonArray arr;
    for (const SshProfile& p : _profiles)
        arr.append(p.toJson());
    QJsonObject root;
    root[QStringLiteral("profiles")] = arr;

    const QString path = storePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        qWarning() << "SshProfileStore: cannot write" << file.errorString();
        return false;
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return file.commit();
}

const SshProfile* SshProfileStore::find(const QString& id) const
{
    for (const SshProfile& p : _profiles) {
        if (p.id == id)
            return &p;
    }
    return nullptr;
}

const SshProfile* SshProfileStore::findByEndpointKey(const QString& key) const
{
    for (const SshProfile& p : _profiles) {
        if (p.endpointKey() == key)
            return &p;
    }
    return nullptr;
}

void SshProfileStore::save(const SshProfile& profile)
{
    if (!_loaded)
        loadFromDisk();
    SshProfile copy = profile;
    if (copy.id.isEmpty())
        copy.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    for (SshProfile& p : _profiles) {
        if (p.id == copy.id) {
            p = copy;
            saveToDisk();
            return;
        }
    }
    _profiles.append(copy);
    saveToDisk();
}

void SshProfileStore::remove(const QString& id)
{
    if (!_loaded)
        loadFromDisk();
    for (int i = 0; i < _profiles.size(); ++i) {
        if (_profiles[i].id == id) {
            _profiles.removeAt(i);
            break;
        }
    }
    saveToDisk();
}
