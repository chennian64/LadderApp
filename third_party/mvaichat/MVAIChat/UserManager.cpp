#include "UserManager.h"
#include "ChatSession.h"
#include "ChatDb.h"
#include "Config.hpp"
#include <QSettings>
#include <QHash>
#include <QPair>
#include <QFile>
#include <QSaveFile>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QStandardPaths>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QJsonArray>
#include <QJsonObject>
#include <QDateTime>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QStringList>
#include <QSet>
#include <QMutex>
#include <QLoggingCategory>

namespace {

constexpr int kHashIterations = 60000;   // 迭代 SHA-256；本机离线、50ms 量级
constexpr int kSaltBytes      = 16;
const QRegularExpression kNameRe(QStringLiteral("^[A-Za-z0-9_-]{3,32}$"));

// ── 等级规则（等级 = 登录天数 + ⌊Token/1亿⌋ + 连续登录加成 + Token 里程碑加成）──
constexpr qint64 kTokenPerLevel   = 100000000LL;    // 每 1 亿 Token +1 级
constexpr qint64 kTokenMilestone  = 1000000000LL;   // 10 亿 Token：额外 +1 级
constexpr int    kStreakBonusDays = 7;              // 连续登录满 7 天：额外 +1 级

QByteArray toB64(const QByteArray& raw)  { return raw.toBase64(); }
QByteArray fromB64(const QString& s)     { return QByteArray::fromBase64(s.toUtf8()); }

// 登录台账与其余按用户配置同址（users/<name>/...）：注销、切用户、进程重启都要存活，
// 所以绝不能放在内存或会话级存储里。用户名校验过 [A-Za-z0-9_-]，拼组名无注入风险。
QString loginStatsGroup(const QString& name)
{
    return QStringLiteral("users/") + name + QStringLiteral("/loginStats");
}

/// 按用户数据根：%APPDATA%/<app>/users（UserManager::usersRootDir 的唯一实现处，
/// 其余路径都由它派生，避免 "/users" 字面量在多处漂移）
QString usersRootDirPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/users");
}

/// usage.json（users/<name>/usage.json）的一次性解析结果。
/// 它是"每个对话累计用量"的台账（删对话不删用量），因此：
///   totalTokens = Σ(prompt + completion)；dates = 逐次请求流水 + 每会话最后活跃日。
/// dates 只用于台账缺失时回填登录天数（详见 recordLogin）。
struct UsageSnapshot {
    qint64 totalTokens{0};
    QStringList dates;   // distinct yyyy-MM-dd，升序
};

QString userUsagePath(const QString& name)
{
    return usersRootDirPath() + QLatin1Char('/') + name + QStringLiteral("/usage.json");
}

// 该文件只在会话落盘时更新，按 mtime 缓存解析结果：否则每次拉等级都要重解析一份
// 随使用时间膨胀的 JSON（admin 账户已有 300+ 会话）。
UsageSnapshot usageSnapshot(const QString& path)
{
    static QHash<QString, QPair<qint64, UsageSnapshot>> s_cache;   // path -> (mtime, snapshot)
    const QFileInfo fi(path);
    const qint64 mtime = fi.exists() ? fi.lastModified().toMSecsSinceEpoch() : -1;
    const auto hit = s_cache.constFind(path);
    if (hit != s_cache.constEnd() && hit.value().first == mtime)
        return hit.value().second;

    UsageSnapshot snap;
    // 只有真正解析成功才允许进缓存。fromJson 失败返回空对象，而本函数只看
    // totalTokens 不看 error，半截/被截断的 JSON 会算出一个"看似合法的 0"。
    // 若把它按当前 mtime 存进缓存，这个 0 会被一直复用，直到下次落盘改变 mtime
    // 才纠正 —— 正是"Token 用量长期为 0"的观感。宁可每次重解析（admin 实测
    // 0.26MB / ~2ms），也不能把坏读固化。
    bool parsed = false;
    if (mtime >= 0) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) {
            QJsonParseError err{};
            const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &err);
            if (err.error == QJsonParseError::NoError && doc.isObject()) {
                parsed = true;
                const QJsonObject chats = doc.object()
                                              .value(QStringLiteral("chats")).toObject();
                QSet<QString> seen;
                for (auto it = chats.constBegin(); it != chats.constEnd(); ++it) {
                    const QJsonObject e = it.value().toObject();
                    snap.totalTokens += e.value(QStringLiteral("promptTokens")).toVariant().toLongLong()
                                      + e.value(QStringLiteral("completionTokens")).toVariant().toLongLong();
                    const QJsonArray history = e.value(QStringLiteral("history")).toArray();
                    for (const auto& hv : history) {
                        const QString d = hv.toObject().value(QStringLiteral("date")).toString().left(10);
                        if (d.size() == 10) seen.insert(d);
                    }
                    const QString up = e.value(QStringLiteral("updated")).toString().left(10);
                    if (up.size() == 10) seen.insert(up);
                }
                snap.dates = seen.values();
                snap.dates.sort();   // ISO 日期字典序 == 时间序
            }
        }
    }
    if (parsed) {
        s_cache.insert(path, qMakePair(mtime, snap));
        return snap;
    }
    // 解析失败（半截 JSON / 与写盘竞争）：宁可返回上一次的好数据，也不要把 0 透出去。
    // 等级一旦掉到 0，前端 `level > 0` 的渲染门槛会让 Lv 徽标整个消失，用户只看到
    // "等级没了"，比显示旧数字更难解释。下一次调用会重新解析并自愈。
    return hit != s_cache.constEnd() ? hit.value().second : snap;
}

/// 台账优先读 SQLite（chat_usage 表，一次落盘只写一行）。
/// 读不到（老用户还没迁移 / 该用户从未聊过）才回落到旧的 usage.json ——
/// 两级都空就返回空快照，等级自然是 0，与"新用户"的语义一致。
///
/// 结果缓存 10s：这条链路是**整张 chat_usage 表 + 每行 3 个 JSON 列解析**，
/// 2026-11-11 stall_stack.log 实测 395~555ms（栈顶 usageRowToEntry ← readUsageTable
/// ← ChatDb::allUsage），而它挂在 QWebChannel 的 getUserState 上，前端在 isRunning
/// 边沿连拉三拍（UserMenuButton.tsx：250ms / 1.2s / 2.6s，见 userStats 里的注释）
/// —— 三拍就是三次四五百毫秒的 GUI 冻结。等级数字晚几秒更新无感，因此宁可缓存。
UsageSnapshot usageSnapshotFromDb(const QString& name)
{
    static QMutex s_dbCacheMx;
    static QHash<QString, QPair<qint64, UsageSnapshot>> s_dbCache;   // name → (过期时刻ms, 快照)
    const qint64 nowMs = QDateTime::currentMSecsSinceEpoch();
    {
        QMutexLocker lk(&s_dbCacheMx);
        const auto it = s_dbCache.constFind(name);
        if (it != s_dbCache.constEnd() && it->first > nowMs)
            return it->second;
    }

    const QJsonObject root = ChatDb::allUsageForRoot(
        usersRootDirPath() + QLatin1Char('/') + name);
    const QJsonObject chats = root.value(QStringLiteral("chats")).toObject();
    if (chats.isEmpty())
        return usageSnapshot(userUsagePath(name));

    UsageSnapshot snap;
    QSet<QString> seen;
    for (auto it = chats.constBegin(); it != chats.constEnd(); ++it) {
        const QJsonObject e = it.value().toObject();
        snap.totalTokens += e.value(QStringLiteral("promptTokens")).toVariant().toLongLong()
                          + e.value(QStringLiteral("completionTokens")).toVariant().toLongLong();
        const QJsonArray history = e.value(QStringLiteral("history")).toArray();
        for (const auto& hv : history) {
            const QString d = hv.toObject().value(QStringLiteral("date")).toString().left(10);
            if (d.size() == 10)
                seen.insert(d);
        }
        const QString up = e.value(QStringLiteral("updated")).toString().left(10);
        if (up.size() == 10)
            seen.insert(up);
    }
    snap.dates = seen.values();
    snap.dates.sort();   // ISO 日期字典序 == 时间序

    {
        QMutexLocker lk(&s_dbCacheMx);
        // 顺手清掉过期项：用户数很少，这里不做淘汰策略也没有风险。
        for (auto it = s_dbCache.begin(); it != s_dbCache.end();) {
            if (it->first <= nowMs) it = s_dbCache.erase(it);
            else ++it;
        }
        s_dbCache.insert(name, qMakePair(nowMs + 10000, snap));
    }
    return snap;
}

/// dates 中从末尾往前连续的天数（ISO 升序输入）
int trailingStreak(const QStringList& dates)
{
    int streak = 0;
    for (int i = dates.size(); i-- > 0; ) {
        if (streak == 0) {
            streak = 1;
            continue;
        }
        if (QDate::fromString(dates.at(i + 1), Qt::ISODate).addDays(-1)
            != QDate::fromString(dates.at(i), Qt::ISODate))
            break;
        ++streak;
    }
    return streak;
}

// 长度相等时按字节异或累计，耗时与内容无关，防时序侧信道
bool constantTimeEqual(const QByteArray& a, const QByteArray& b)
{
    if (a.size() != b.size()) return false;
    int diff = 0;
    for (int i = 0; i < a.size(); ++i)
        diff |= a.at(i) ^ b.at(i);
    return diff == 0;
}

QByteArray randomBytes(int n)
{
    QByteArray out(n, Qt::Uninitialized);
    QRandomGenerator::securelySeeded().generate(out.begin(), out.end());
    return out;
}

} // namespace

UserManager* UserManager::instance()
{
    static UserManager* s_instance = new UserManager();
    return s_instance;
}

void UserManager::destroy()
{
    // 单例随进程退出，无需显式释放（static 局部变量析构在 main 返回后，
    // 用户库已落盘；这里只保留接口供将来显式清理）。
}

UserManager::UserManager(QObject* parent)
    : QObject(parent)
{
}

UserManager::~UserManager()
{
    if (_loaded)
        save();
}

QString UserManager::usersRootDir()
{
    return usersRootDirPath();
}

QString UserManager::registryPath() const
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/users.json");
}

void UserManager::load() const
{
    if (_loaded) return;
    _loaded = true;
    QFile f(registryPath());
    if (!f.open(QIODevice::ReadOnly)) return;
    const auto doc = QJsonDocument::fromJson(f.readAll());
    if (!doc.isObject()) {
        qWarning() << "UserManager: users.json 解析失败，按无用户处理";
        return;
    }
    const auto arr = doc.object().value(QStringLiteral("users")).toArray();
    for (const auto& v : arr) {
        const auto o = v.toObject();
        UserRecord r;
        r.name          = o.value(QStringLiteral("name")).toString();
        r.displayName   = o.value(QStringLiteral("displayName")).toString();
        r.salt          = fromB64(o.value(QStringLiteral("salt")).toString());
        r.hash          = fromB64(o.value(QStringLiteral("hash")).toString());
        r.passwordEmpty = o.value(QStringLiteral("passwordEmpty")).toBool();
        r.admin         = o.value(QStringLiteral("admin")).toBool();
        r.createdAt     = o.value(QStringLiteral("createdAt")).toVariant().toLongLong();
        if (!r.name.isEmpty())
            _users.append(r);
    }
}

bool UserManager::save() const
{
    QJsonArray arr;
    for (const auto& r : _users) {
        QJsonObject o;
        o[QStringLiteral("name")]          = r.name;
        o[QStringLiteral("displayName")]   = r.displayName;
        o[QStringLiteral("salt")]          = QString::fromUtf8(toB64(r.salt));
        o[QStringLiteral("hash")]          = QString::fromUtf8(toB64(r.hash));
        o[QStringLiteral("passwordEmpty")] = r.passwordEmpty;
        o[QStringLiteral("admin")]         = r.admin;
        o[QStringLiteral("createdAt")]     = r.createdAt;
        arr.append(o);
    }
    QJsonObject root;
    root[QStringLiteral("users")] = arr;
    QDir().mkpath(QFileInfo(registryPath()).absolutePath());
    QSaveFile f(registryPath());   // 临时文件 + rename，防半截文件
    if (!f.open(QIODevice::WriteOnly)) {
        qWarning() << "UserManager: 无法写入 users.json:" << f.errorString();
        return false;
    }
    f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    return f.commit();
}

int UserManager::indexOf(const QString& name) const
{
    load();
    for (int i = 0; i < _users.size(); ++i)
        if (_users.at(i).name == name) return i;
    return -1;
}

bool UserManager::hasUsers() const
{
    load();
    return !_users.isEmpty();
}

QJsonArray UserManager::userList() const
{
    load();
    QJsonArray arr;
    for (const auto& r : _users) {
        QJsonObject o;
        o[QStringLiteral("name")]          = r.name;
        o[QStringLiteral("displayName")]   = r.displayName.isEmpty() ? r.name : r.displayName;
        o[QStringLiteral("admin")]         = r.admin;
        o[QStringLiteral("passwordEmpty")] = r.passwordEmpty;
        arr.append(o);
    }
    return arr;
}

bool UserManager::userExists(const QString& name) const
{
    return indexOf(name) >= 0;
}

QString UserManager::lastUser() const
{
    QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
    s.beginGroup(QStringLiteral("userLogin"));
    const QString name = s.value(QStringLiteral("lastUser")).toString();
    s.endGroup();
    return userExists(name) ? name : QString();
}

void UserManager::recordLogin(const QString& name)
{
    if (name.isEmpty() || !userExists(name))
        return;
    {
        QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
        // 顶层组，与按用户的 "users/<name>/..." 前缀无关：这条记录要跨用户、跨注销存活
        s.beginGroup(QStringLiteral("userLogin"));
        bool dirty = false;
        if (s.value(QStringLiteral("lastUser")).toString() != name) {
            s.setValue(QStringLiteral("lastUser"), name);
            dirty = true;
        }
        // 登录的账户 != 已武装的自动登录账户 ⇒ 用户换了人，解除武装：下次必须手动登录。
        // 登录页勾选框会先经 setAutoLogin 落档，所以"勾选后登录同一账户"不会被误解除。
        const QString armed = s.value(QStringLiteral("autoUser")).toString();
        if (!armed.isEmpty() && armed != name) {
            s.remove(QStringLiteral("autoUser"));
            dirty = true;
        }
        if (dirty)
            s.sync();
        s.endGroup();
    }

    // ── 登录台账（等级用）：同一自然日只算一次；与昨日相连则连续 +1，否则重新起算。
    // 每次登录都要过一遍日期判断，不能沿用上面的 dirty 短路。
    QSettings st(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
    st.beginGroup(loginStatsGroup(name));
    const QString todayStr = QDate::currentDate().toString(Qt::ISODate);
    // 台账缺失（= 本功能上线前的老用户）时一次性回填：历史请求日期是"用过应用的日子"
    // 最可靠的代理。不回填的话老用户登录第一天就是 Lv.1，与已积累的 Token 等级严重不符。
    // 只认最后一个请求日之前的日期，今天交给下面的正常记账。
    if (st.value(QStringLiteral("lastDate")).toString().isEmpty()
        && st.value(QStringLiteral("loginDays")).toInt() == 0) {
        QStringList dates = usageSnapshotFromDb(name).dates;
        while (!dates.isEmpty() && dates.last() >= todayStr)
            dates.removeLast();
        if (!dates.isEmpty()) {
            st.setValue(QStringLiteral("loginDays"), dates.size());
            st.setValue(QStringLiteral("streak"), trailingStreak(dates));
            st.setValue(QStringLiteral("lastDate"), dates.last());
        }
    }
    if (st.value(QStringLiteral("lastDate")).toString() != todayStr) {
        const int loginDays = st.value(QStringLiteral("loginDays")).toInt() + 1;
        const bool chained = st.value(QStringLiteral("lastDate")).toString()
                             == QDate::currentDate().addDays(-1).toString(Qt::ISODate);
        const int streak = chained ? st.value(QStringLiteral("streak")).toInt() + 1 : 1;
        st.setValue(QStringLiteral("loginDays"), loginDays);
        st.setValue(QStringLiteral("streak"), streak);
        st.setValue(QStringLiteral("lastDate"), todayStr);
        st.sync();
    }
    st.endGroup();
}

QJsonObject UserManager::userStats(const QString& name) const
{
    QJsonObject out;
    if (name.isEmpty() || !userExists(name))
        return out;

    // usage.json 由异步保存池（ChatSession::saveThreadPool）在本轮对话落盘时写入，
    // 写序在 chat 文件之后 —— 本函数在前端 isRunning 边沿被调用时，作业可能还在池里排队。
    // **这里绝不等待落盘**：saveThreadPool 是单线程 FIFO，一个几 MB 的 chat 保存排在
    // 前面时，flushPendingSaves 就把 GUI 线程按在 waitForDone 上。2026-10-30 实测一次
    // 卡 1318ms，其中 CPU 只占 203ms，其余全在等池子排到 usage.json。
    // 时序改由前端多拍拉取覆盖（UserMenuButton.tsx：250ms / 1.2s / 2.6s 三拍）：
    // 每拍只是一次小 JSON 往返，读到的就是本轮的量。代价是最差 2.6s 才显示新等级，
    // 远好过按住整个界面。需要同步语义的其它入口（切换/重命名/导出）继续自己冲刷。

    int loginDays = 0;
    int streak = 0;
    QString lastDate;
    {
        QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
        s.beginGroup(loginStatsGroup(name));
        loginDays = s.value(QStringLiteral("loginDays")).toInt();
        streak    = s.value(QStringLiteral("streak")).toInt();
        lastDate  = s.value(QStringLiteral("lastDate")).toString();
    }

    const qint64 totalTokens  = usageSnapshotFromDb(name).totalTokens;
    const qint64 tokenLevels  = totalTokens / kTokenPerLevel;
    const int    streakBonus  = streak >= kStreakBonusDays ? 1 : 0;
    const int    tokenBonus   = totalTokens >= kTokenMilestone ? 1 : 0;

    out[QStringLiteral("loginDays")]        = loginDays;
    out[QStringLiteral("streak")]           = streak;
    out[QStringLiteral("lastLoginDate")]    = lastDate;
    out[QStringLiteral("totalTokens")]      = totalTokens;
    // 分项一并下发：前端 tooltip 可直接展示等级构成，无需重复实现规则
    out[QStringLiteral("levelLogin")]       = loginDays;
    out[QStringLiteral("levelToken")]       = tokenLevels;
    out[QStringLiteral("levelStreakBonus")] = streakBonus;
    out[QStringLiteral("levelTokenBonus")]  = tokenBonus;
    out[QStringLiteral("level")]            = loginDays + tokenLevels + streakBonus + tokenBonus;
    return out;
}

QString UserManager::autoLoginUser() const
{
    QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
    s.beginGroup(QStringLiteral("userLogin"));
    const QString name = s.value(QStringLiteral("autoUser")).toString();
    s.endGroup();
    // 账户被删就当作没武装：否则启动会拿一个不存在的用户去登录
    return userExists(name) ? name : QString();
}

void UserManager::setAutoLogin(const QString& name, bool enabled)
{
    QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
    s.beginGroup(QStringLiteral("userLogin"));
    if (!enabled || name.isEmpty() || !userExists(name))
        s.remove(QStringLiteral("autoUser"));
    else
        s.setValue(QStringLiteral("autoUser"), name);
    s.endGroup();
    s.sync();
}

void UserManager::suppressNextAutoLogin() const
{
    QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
    s.beginGroup(QStringLiteral("userLogin"));
    s.setValue(QStringLiteral("skipAutoOnce"), true);
    s.endGroup();
    s.sync();
}

bool UserManager::takeAutoLoginSuppressed() const
{
    QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
    s.beginGroup(QStringLiteral("userLogin"));
    const bool skip = s.value(QStringLiteral("skipAutoOnce")).toBool();
    if (skip) {
        s.remove(QStringLiteral("skipAutoOnce"));
        s.sync();
    }
    s.endGroup();
    return skip;
}

QByteArray UserManager::generateSalt()
{
    return randomBytes(kSaltBytes);
}

QByteArray UserManager::hashPassword(const QString& password, const QByteArray& salt)
{
    QByteArray data = salt;
    data.append(password.toUtf8());
    for (int i = 0; i < kHashIterations; ++i)
        data = QCryptographicHash::hash(data, QCryptographicHash::Sha256);
    return data;
}

bool UserManager::verifyPassword(const QString& name, const QString& password) const
{
    const int idx = indexOf(name);
    if (idx < 0) return false;
    const auto& r = _users.at(idx);
    if (r.passwordEmpty)
        return password.isEmpty();
    if (r.salt.isEmpty() || r.hash.isEmpty())
        return false;
    return constantTimeEqual(hashPassword(password, r.salt), r.hash);
}

bool UserManager::createUser(const QString& name, const QString& password,
                             const QString& displayName, bool admin)
{
    load();
    if (!kNameRe.match(name).hasMatch()) return false;
    if (indexOf(name) >= 0) return false;
    if (password.size() < 4) return false;
    UserRecord r;
    r.name        = name;
    r.displayName = displayName.isEmpty() ? name : displayName;
    r.salt        = generateSalt();
    r.hash        = hashPassword(password, r.salt);
    r.passwordEmpty = false;
    r.admin       = _users.isEmpty() ? true : admin;   // 首个用户必然是管理员
    r.createdAt   = QDateTime::currentSecsSinceEpoch();
    _users.append(r);
    if (!save()) {
        _users.removeLast();
        return false;
    }
    return true;
}

bool UserManager::changePassword(const QString& name, const QString& oldPwd, const QString& newPwd)
{
    const int idx = indexOf(name);
    if (idx < 0) return false;
    if (newPwd.size() < 4) return false;
    const auto snapshot = _users;   // save() 失败时整体回滚
    auto r = _users.at(idx);
    const bool oldOk = r.passwordEmpty ? oldPwd.isEmpty()
                                       : constantTimeEqual(hashPassword(oldPwd, r.salt), r.hash);
    if (!oldOk) return false;
    r.salt = generateSalt();
    r.hash = hashPassword(newPwd, r.salt);
    r.passwordEmpty = false;
    _users[idx] = r;
    if (!save()) {
        _users = snapshot;
        return false;
    }
    return true;
}

bool UserManager::deleteUser(const QString& name)
{
    const int idx = indexOf(name);
    if (idx < 0) return false;
    if (_users.size() <= 1) return false;                    // 最后一个用户不删
    if (Configuration::activeUser() == name) return false;   // 删自己先注销
    const auto snapshot = _users;
    _users.remove(idx);
    if (!save()) {
        _users = snapshot;
        return false;
    }
    return true;
}

QString UserManager::issueAutoLoginToken(const QString& name) const
{
    if (indexOf(name) < 0) return QString();
    const QByteArray token = randomBytes(32).toHex();
    const QString path = usersRootDir() + QStringLiteral("/") + name + QStringLiteral("/.session");
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return QString();
    f.write(token);
    f.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
    if (!f.commit()) return QString();
    return QString::fromUtf8(token);
}

QString UserManager::consumeAutoLoginToken(const QString& tokenHex) const
{
    if (tokenHex.isEmpty()) return QString();
    QDirIterator it(usersRootDir(), QStringList() << QStringLiteral(".session"),
                    QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        QFile f(it.filePath());
        if (!f.open(QIODevice::ReadOnly)) continue;
        const QByteArray stored = f.readAll().trimmed();
        f.close();
        if (constantTimeEqual(stored, tokenHex.toUtf8())) {
            f.remove();   // 一次性消费
            // 用户名 = .session 所在目录名。注意：QDirIterator::path() 返回的是迭代
            // 根目录（users/），不是文件所在目录——用它推导会得到 "users" 导致用户
            // 永远查不到、登录必然失败。必须从 filePath() 反推父目录。
            const QString name = QDir(QFileInfo(it.filePath()).absolutePath()).dirName();
            return userExists(name) ? name : QString();
        }
    }
    return QString();
}

QString UserManager::migrateIfNeeded()
{
    load();
    if (!_users.isEmpty()) return QString();   // 已初始化过

    // 旧版配置在注册表 textEditor 组（无 users/<name>/ 前缀）。有键才认为需要迁移。
    QStringList legacyKeys;
    {
        QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
        s.beginGroup(QStringLiteral("textEditor"));
        legacyKeys = s.childKeys();
        s.endGroup();
    }
    if (legacyKeys.isEmpty()) return QString();

    // 建 admin（空密码，首次登录一键进入，随后在用户菜单里设密码）
    UserRecord r;
    r.name = QStringLiteral("admin");
    r.displayName = QStringLiteral("Admin");
    r.passwordEmpty = true;
    r.admin = true;
    r.createdAt = QDateTime::currentSecsSinceEpoch();
    _users.append(r);
    if (!save())
        return QString();

    // 旧 textEditor 键 → users/admin/textEditor（不删旧键：留回退余地）
    {
        // 读写分开两个 QSettings 实例、各只开一次组。绝不能在已 beginGroup
        // ("users/admin/textEditor") 的实例上再 beginGroup("textEditor")——那会
        // 拼成 users/admin/textEditor/textEditor，value() 从不存在的前缀读到
        // 无效对象并 setValue 写回目标组，等于给新账户灌一整套垃圾值
        // （本机 admin 64 个键曾被写成字面量 "@Invalid()"，靠手工清注册表才恢复）。
        QHash<QString, QVariant> legacy;
        {
            QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
            s.beginGroup(QStringLiteral("textEditor"));
            const auto keys = s.childKeys();
            for (const QString& k : keys)
                legacy.insert(k, s.value(k));
        }
        QSettings s(QStringLiteral("MVision Software Inc."), QStringLiteral("MVision Inspector"));
        s.beginGroup(QStringLiteral("users/admin/textEditor"));
        for (auto it = legacy.cbegin(); it != legacy.cend(); ++it)
            s.setValue(it.key(), it.value());
        s.sync();
    }

    // 数据目录搬迁：chats / usage.json / memory.md → users/admin/
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString dst = usersRootDir() + QStringLiteral("/admin");
    QDir().mkpath(dst);
    auto moveIfExists = [&appData, &dst](const QString& rel) {
        const QString from = appData + QStringLiteral("/") + rel;
        const QString to = dst + QStringLiteral("/") + rel;
        if (QFileInfo::exists(from) && !QFileInfo::exists(to))
            QDir().rename(from, to);
    };
    moveIfExists(QStringLiteral("chats"));
    moveIfExists(QStringLiteral("usage.json"));
    moveIfExists(QStringLiteral("memory.md"));
    qInfo() << "UserManager: 已把旧配置和数据迁移到 admin 账户";
    return r.name;
}
