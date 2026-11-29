#include "SecretStore.h"
#include "SecretRedact.h"
#include "UserDataRoot.h"

#include <QByteArray>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutexLocker>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>

#include <algorithm>

namespace {

constexpr int kSecretVersion = 1;
const QString kScopeAllBots = QStringLiteral("all_bots");
const QString kScopeBot = QStringLiteral("bot");

QString normalizedName(const QString& name)
{
    return name.trimmed().toUpper();
}

} // namespace

SecretStore* SecretStore::self()
{
    static SecretStore* inst = new SecretStore;
    return inst;
}

SecretStore::SecretStore(QObject* parent) : QObject(parent)
{
}

QString SecretStore::storePath()
{
    // 与 bots.json / memory 同根（按活跃用户隔离）；未登录回落 AppDataLocation，
    // 唯一口径见 UserDataRoot.h
    const QString root = MVUserData::resolvedRoot();
    return root + QStringLiteral("/secrets.json");
}

bool SecretStore::isValidName(const QString& name)
{
    const QString n = name.trimmed();
    if (n.isEmpty() || n.size() > 64) return false;
    for (const QChar ch : n) {
        if (ch.isLetterOrNumber() || ch == QLatin1Char('_') || ch == QLatin1Char('-'))
            continue;
        return false;
    }
    return true;
}

QString SecretStore::envNameFor(const QString& name)
{
    QString out = QStringLiteral("SECRET_");
    const QString n = name.trimmed().toUpper();
    out.reserve(out.size() + n.size());
    for (const QChar ch : n) {
        if (ch.isLetterOrNumber())
            out.append(ch);
        else
            out.append(QLatin1Char('_'));   // '-' 等折成 '_'，保证是合法 shell 变量名
    }
    return out;
}

QJsonArray SecretStore::loadLocked() const
{
    const QString path = storePath();
    QFile f(path);
    if (!f.exists() || !f.open(QIODevice::ReadOnly))
        return QJsonArray();
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject())
        return QJsonArray();
    const QJsonArray arr = doc.object().value(QStringLiteral("secrets")).toArray();
    QJsonArray out;
    for (const auto& v : arr) {
        const QJsonObject o = v.toObject();
        if (!o.value(QStringLiteral("name")).toString().isEmpty())
            out.append(o);
    }
    return out;
}

bool SecretStore::writeLocked(const QJsonArray& entries) const
{
    const QString path = storePath();
    const QString dir = QFileInfo(path).absolutePath();
    if (!QDir().mkpath(dir)) return false;
    QJsonObject root;
    root[QStringLiteral("version")] = kSecretVersion;
    root[QStringLiteral("secrets")] = entries;
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    return f.commit();
}

bool SecretStore::save(const QString& name, const QString& value, const QString& botId,
                       const QString& scope, QString* errorOut)
{
    if (!isValidName(name)) {
        if (errorOut) *errorOut = QStringLiteral("Invalid secret name (use letters, digits, '_' or '-', max 64 chars).");
        return false;
    }
    if (value.isEmpty()) {
        if (errorOut) *errorOut = QStringLiteral("Empty secret value.");
        return false;
    }
    const QString normalized = normalizedName(name);
    const QString effScope = (scope == kScopeAllBots) ? kScopeAllBots : kScopeBot;
    if (effScope == kScopeBot && botId.isEmpty()) {
        // bot scope without a bot: 落成 all_bots 比丢进一个没有归属的行更安全
        if (errorOut) *errorOut = QStringLiteral("No bot in scope for a bot-scoped secret.");
        return false;
    }

    QMutexLocker lock(&_mutex);
    QJsonArray entries = loadLocked();
    QJsonArray kept;
    for (const auto& v : entries) {
        const QJsonObject o = v.toObject();
        const bool sameName = o.value(QStringLiteral("name")).toString() == normalized;
        const bool sameScope = o.value(QStringLiteral("scope")).toString() == effScope;
        const bool sameBot = o.value(QStringLiteral("botId")).toString()
            == (effScope == kScopeBot ? botId : QString());
        if (sameName && sameScope && sameBot) continue;   // 覆盖
        kept.append(o);
    }
    QJsonObject entry;
    entry[QStringLiteral("name")] = normalized;
    entry[QStringLiteral("value")] = QString::fromLatin1(value.toUtf8().toBase64());
    entry[QStringLiteral("scope")] = effScope;
    entry[QStringLiteral("botId")] = (effScope == kScopeBot) ? botId : QString();
    entry[QStringLiteral("createdAt")] = QDateTime::currentSecsSinceEpoch();
    kept.append(entry);
    if (!writeLocked(kept)) {
        if (errorOut) *errorOut = QStringLiteral("Failed to write secrets.json.");
        return false;
    }
    Q_EMIT secretSaved(normalized);
    return true;
}

bool SecretStore::forget(const QString& name, const QString& botId)
{
    const QString normalized = normalizedName(name);
    QMutexLocker lock(&_mutex);
    const QJsonArray entries = loadLocked();
    QJsonArray kept;
    bool removed = false;
    for (const auto& v : entries) {
        const QJsonObject o = v.toObject();
        if (o.value(QStringLiteral("name")).toString() != normalized) {
            kept.append(o);
            continue;
        }
        const QString scope = o.value(QStringLiteral("scope")).toString();
        const QString owner = o.value(QStringLiteral("botId")).toString();
        if (scope == kScopeBot && owner != botId) {
            kept.append(o);   // 别的 bot 的，不动
            continue;
        }
        removed = true;
    }
    if (!removed) return false;
    if (!writeLocked(kept)) return false;
    Q_EMIT secretRemoved(normalized);
    return true;
}

QStringList SecretStore::namesForBot(const QString& botId) const
{
    QMutexLocker lock(&_mutex);
    const QJsonArray entries = loadLocked();
    QStringList names;
    for (const auto& v : entries) {
        const QJsonObject o = v.toObject();
        const QString scope = o.value(QStringLiteral("scope")).toString();
        if (scope == kScopeBot && o.value(QStringLiteral("botId")).toString() != botId)
            continue;
        const QString name = o.value(QStringLiteral("name")).toString();
        if (!name.isEmpty() && !names.contains(name))
            names.append(name);
    }
    names.sort();
    return names;
}

QString SecretStore::valueForName(const QString& name) const
{
    const QString key = normalizedName(name);
    if (key.isEmpty()) return QString();
    QMutexLocker lock(&_mutex);
    const QJsonArray entries = loadLocked();
    QString botScoped;
    QString allBots;
    for (const auto& v : entries) {
        const QJsonObject o = v.toObject();
        if (o.value(QStringLiteral("name")).toString() != key)
            continue;
        const QByteArray raw = QByteArray::fromBase64(
            o.value(QStringLiteral("value")).toString().toLatin1());
        const QString decoded = QString::fromUtf8(raw);
        if (o.value(QStringLiteral("scope")).toString() == kScopeBot)
            botScoped = decoded;
        else
            allBots = decoded;
    }
    return botScoped.isEmpty() ? allBots : botScoped;
}

QMap<QString, QString> SecretStore::envForBot(const QString& botId) const
{
    QMutexLocker lock(&_mutex);
    const QJsonArray entries = loadLocked();
    QMap<QString, QString> env;
    for (const auto& v : entries) {
        const QJsonObject o = v.toObject();
        const QString scope = o.value(QStringLiteral("scope")).toString();
        if (scope == kScopeBot && o.value(QStringLiteral("botId")).toString() != botId)
            continue;
        const QString name = o.value(QStringLiteral("name")).toString();
        if (name.isEmpty()) continue;
        const QByteArray raw = QByteArray::fromBase64(
            o.value(QStringLiteral("value")).toString().toLatin1());
        env.insert(envNameFor(name), QString::fromUtf8(raw));
    }
    return env;
}

QJsonObject SecretStore::envJsonForBot(const QString& botId) const
{
    QJsonObject out;
    const QMap<QString, QString> env = envForBot(botId);
    for (auto it = env.constBegin(); it != env.constEnd(); ++it)
        out.insert(it.key(), it.value());
    return out;
}

QString SecretStore::redactForBot(const QString& botId, const QString& text) const
{
    if (text.isEmpty()) return text;

    QList<MVSecret::Redaction> pairs;
    {
        QMutexLocker lock(&_mutex);
        const QJsonArray entries = loadLocked();
        for (const auto& v : entries) {
            const QJsonObject o = v.toObject();
            const QString scope = o.value(QStringLiteral("scope")).toString();
            if (scope == kScopeBot && o.value(QStringLiteral("botId")).toString() != botId)
                continue;
            const QString name = o.value(QStringLiteral("name")).toString();
            if (name.isEmpty()) continue;
            const QString value = QString::fromUtf8(QByteArray::fromBase64(
                o.value(QStringLiteral("value")).toString().toLatin1()));
            if (value.size() < 4) continue;   // 太短：替换会误伤普通词
            const bool whole = value.size() < 8;
            const QString label = QStringLiteral("[secret:%1]").arg(name);
            pairs.append({value, label, whole});
            // JSON 转义形态（值里带引号/反斜杠时，历史里的形态与原始值不同）
            QString escaped = value;
            escaped.replace(QLatin1Char('\\'), QStringLiteral("\\\\"));
            escaped.replace(QLatin1Char('"'), QStringLiteral("\\\""));
            if (escaped != value)
                pairs.append({escaped, label, whole});
        }
    }
    // 替换算法本身在纯函数核心里（可单文件自检）：见 SecretRedact.h。
    return MVSecret::redactText(pairs, text);
}

QJsonArray SecretStore::listJson() const
{
    QMutexLocker lock(&_mutex);
    const QJsonArray entries = loadLocked();
    QJsonArray out;
    for (const auto& v : entries) {
        const QJsonObject o = v.toObject();
        QJsonObject item;
        item[QStringLiteral("name")] = o.value(QStringLiteral("name")).toString();
        item[QStringLiteral("scope")] = o.value(QStringLiteral("scope")).toString();
        item[QStringLiteral("botId")] = o.value(QStringLiteral("botId")).toString();
        item[QStringLiteral("createdAt")] = o.value(QStringLiteral("createdAt")).toVariant().toLongLong();
        // Intentionally NO value field: the list endpoint must never hand the secret back
        // out to the web layer.
        out.append(item);
    }
    return out;
}
