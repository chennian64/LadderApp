#include "GroupChatController.h"

#include "AIChatHelper.h"
#include "BotDef.h"
#include "BotMessageRouter.h"
#include "BotRegistry.h"
#include "ChatDb.h"
#include "Config.hpp"
#include "GroupTools.h"
#include "UserDataRoot.h"

#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QThreadPool>
#include <QUuid>

#include <atomic>
#include <memory>
#include <mutex>

namespace {

constexpr int kMaxGroups = 20;
// 群聊上下文的四个旋钮（房间条数上限 / 首见窗口 / 单轮增量 / 单条截断字数）已改为用户可配：
// 默认值与合法范围在 MVGroupTools（GroupTools.h，自测钉住），条目在「设置 → Bot → 群聊上下文」，
// 读端统一走 limitFromConfig —— 手改配置文件写进来的越界值也会被夹回范围内。
// 本轮之前的行只当背景且最多 8 条（DS 的 ROOM_EARLIER_MAX）：固定值，不进设置页。
constexpr int kPromptEarlierMax = 8;
// 引用快照在房间文件里的正文上限：引用要把被引正文带进上下文，但不必整段照搬。
constexpr int kQuoteSnapshotLimit = 300;
// 本轮里同一位成员被 @ 到的额外发言上限（DS 的 ROOM_TURNS_EACH / ROOM_ADMIN_TURNS_EACH）：
// 没有它，两个成员互相 @ 就能把一轮拉成无限长。
constexpr int kMentionSlotsEach = 2;
constexpr int kMentionSlotsAdmin = 4;
// 自动收尾的回合数上限（见 MVGroupTools::needsWrapUpTurn）：群主在成员说完后接话；收尾里
// @ 成员接力可以再来一次收尾，但不能无限循环（每次都烧一整轮模型调用）。
// 并行轮是"群主主持的工作台"：每派一次活、成员干完，群主都会再被叫醒收尾/继续派，
// 2 次太紧（派两轮活本轮就再也叫不醒群主，只能等下一轮），4 次覆盖正常的
// "派活 → 交付 → 追加 → 交付 → 汇总"节奏，同时仍是硬上限。
constexpr int kWrapUpMax = 4;
constexpr int kSlotTimeoutSecs = 10 * 60;  // 单成员发言看门狗：超时按失败推进，防止卡群
constexpr int kWatchdogTickMs = 60 * 1000;
// 一次唤醒最多喂几张图：图片是以 base64 进请求体的，群里一次唤醒 N 位成员 = N 份体积，
// 没有上限的话"用户一次贴十张图"会让整轮请求体爆掉。房间消息本身不裁剪（用户贴多少存多少）。
constexpr int kPromptImageMax = 6;

// 群聊上下文旋钮的读端：与设置页同一本账（Configuration "textEditor" 组，setConfig 写的就是它）。
// 每次用到时现读 —— 改设置立即生效，不需要重启或重建控制器。
int limitFromConfig(MVGroupTools::GroupLimit kind, const char* key)
{
    Configuration cfg(QStringLiteral("textEditor"), true);
    const int raw = cfg.getInt32(QString::fromLatin1(key), MVGroupTools::defaultGroupLimit(kind));
    return MVGroupTools::clampGroupLimit(kind, raw);
}

QString groupsStoragePath()
{
    // 与 bots.json 同根（UserDataRoot.h 的唯一口径），按活跃用户隔离
    return MVUserData::resolvedRoot() + QStringLiteral("/groups.json");
}

QString newGroupId()
{
    return QStringLiteral("grp_")
        + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
}

qint64 nowSecs()
{
    return QDateTime::currentSecsSinceEpoch();
}

QString memberLabel(const QString& botId)
{
    const BotDef* b = BotRegistry::self()->find(botId);
    if (!b) return botId;
    return b->personaName.isEmpty() ? b->name : b->personaName;
}

/// 删群前把房间历史搬到归档目录（<root>/archive/groups/<id>.json），而不是直接删——DS Bot
/// 删群的口径是 "its history is archived"。命名与 Batch 4 的 bot 记忆归档同款（archive/bots/）。
void archiveRoomMessages(const QString& srcPath, const QString& groupId)
{
    if (groupId.isEmpty() || !QFile::exists(srcPath)) return;
    const QString dir = MVUserData::resolvedRoot() + QStringLiteral("/archive/groups");
    if (!QDir().mkpath(dir)) return;
    const QString dst = dir + QLatin1Char('/') + groupId + QStringLiteral(".json");
    QFile::remove(dst);                 // 同 id 反复删群时以最后一次为准
    QFile::rename(srcPath, dst);
}

/// 成员隐藏会话的落盘文件与房间消息同生命周期：群删除/清空/成员被移出时一并删掉（连同
/// 该会话绑定的 todo 文件，见 ChatSession::saveChat）。
/// botId 为空 = 该群全部成员；非空 = 只删这一个成员的。
void removeMemberSessionFiles(const QString& groupId, const QString& botId = QString())
{
    if (groupId.isEmpty()) return;
    const QString dir = MVUserData::resolvedRoot() + QStringLiteral("/group_sessions");
    // A member session's todo file lives next to the main chats' ones
    // (<AppData>/<baseName>_todo.json, see ChatSession::saveChat); same lifecycle as the session
    // file itself -- a deleted member/group must not leave it behind.
    const auto removeTodo = [](const QString& sessionFile) {
        if (sessionFile.isEmpty()) return;
        QFile::remove(QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
                      + QLatin1Char('/') + QFileInfo(sessionFile).baseName()
                      + QStringLiteral("_todo.json"));
    };
    if (botId.isEmpty()) {
        const QFileInfoList files = QDir(dir).entryInfoList(
            {groupId + QStringLiteral("_*.json")}, QDir::Files);
        for (const QFileInfo& fi : files) {
            removeTodo(fi.absoluteFilePath());
            // 成员会话已改存会话库：旧 JSON 之外还要清掉对应 DB 行，只删文件会让
            // 清空/删群后的旧上下文在重启时复活。ChatDb::deleteSession 两样都清；
            // 库没就绪时它不清文件，这里补一刀保持旧的清文件语义。
            ChatDb::deleteSession(fi.absoluteFilePath());
            QFile::remove(fi.absoluteFilePath());
        }
    } else {
        const QString f = GroupChatController::memberSessionFile(groupId, botId);
        removeTodo(f);
        ChatDb::deleteSession(f);
        QFile::remove(f);
    }
}

/// 该群所有成员的隐藏会话（文件 + 会话库行）一起删。botIds 取自删改前的 GroupDef：
/// 迁移到会话库后 group_sessions/ 目录里可能一个文件都没有，光扫目录清不到 DB 行。
void removeAllMemberSessionFiles(const QString& groupId, const QStringList& botIds)
{
    for (const QString& botId : botIds)
        removeMemberSessionFiles(groupId, botId);
    removeMemberSessionFiles(groupId);   // 兜底：清掉无主/旧版本遗留的 .json
}

} // namespace

// ── 房间消息异步落盘 ──
// 每次追加都会整房重写；放在 GUI 线程上会随房间条数线性卡顿，并行群聊多个成员同时
// 交稿时尤其明显。这里 GUI 只做 O(1) 快照（QJsonArray 隐式共享），序列化 + 写盘在
// 专属单线程池里跑；同一个群未完成的写盘会被最新快照原位替换（合并写）。
namespace {

struct RoomSaveSlot {
    std::mutex mx;
    QJsonObject root;
    QString path;
    bool has = false;
    std::atomic_bool jobAlive{false};
};

std::mutex& roomSaveSlotsMutex()
{
    static std::mutex m;
    return m;
}

QHash<QString, std::shared_ptr<RoomSaveSlot>>& roomSaveSlots()
{
    static QHash<QString, std::shared_ptr<RoomSaveSlot>> table;
    return table;
}

QThreadPool* roomSavePool()
{
    // 进程生命周期池，不参与静态析构（同 ChatSession::saveThreadPool 的理由）。
    static QThreadPool* pool = [] {
        auto* p = new QThreadPool;
        p->setMaxThreadCount(1);
        return p;
    }();
    return pool;
}

void writeRoomSnapshot(const QJsonObject& root, const QString& path)
{
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    f.commit();
}

void enqueueRoomSave(const QString& groupId, const QJsonObject& root, const QString& path)
{
    std::shared_ptr<RoomSaveSlot> slot;
    {
        std::lock_guard<std::mutex> g(roomSaveSlotsMutex());
        auto& s = roomSaveSlots()[groupId];
        if (!s)
            s = std::make_shared<RoomSaveSlot>();
        slot = s;
    }
    {
        std::lock_guard<std::mutex> lk(slot->mx);
        slot->root = root;
        slot->path = path;
        slot->has = true;
    }
    if (slot->jobAlive.exchange(true))
        return;   // 已有活任务：收尾自检会接手刚存入的快照
    roomSavePool()->start([slot]() {
        for (;;) {
            for (;;) {
                QJsonObject root;
                QString path;
                {
                    std::lock_guard<std::mutex> lk(slot->mx);
                    if (!slot->has)
                        break;
                    root = std::move(slot->root);
                    path = std::move(slot->path);
                    slot->has = false;
                }
                writeRoomSnapshot(root, path);
            }
            slot->jobAlive = false;
            std::lock_guard<std::mutex> lk(slot->mx);
            if (!slot->has)
                return;
            if (slot->jobAlive.exchange(true))
                return;   // 收尾竞态：已有任务接手
        }
    });
}

void flushRoomSave(const QString& groupId, int timeoutMs)
{
    std::shared_ptr<RoomSaveSlot> slot;
    {
        std::lock_guard<std::mutex> g(roomSaveSlotsMutex());
        slot = roomSaveSlots().value(groupId);
    }
    if (!slot)
        return;
    QElapsedTimer timer;
    timer.start();
    for (;;) {
        {
            std::lock_guard<std::mutex> lk(slot->mx);
            if (!slot->has && !slot->jobAlive.load())
                return;
        }
        if (timer.elapsed() >= timeoutMs)
            return;
        roomSavePool()->waitForDone(20);
    }
}

} // namespace

// ────────────────────────────────────────────────────────────────
// GroupDef
// ────────────────────────────────────────────────────────────────

QJsonObject GroupDef::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("id")] = id;
    o[QStringLiteral("name")] = name;
    o[QStringLiteral("adminBotId")] = adminBotId;
    o[QStringLiteral("mode")] = mode;
    o[QStringLiteral("notice")] = notice;
    o[QStringLiteral("workDir")] = workDir;
    o[QStringLiteral("maxParallelBots")] = maxParallelBots;
    QJsonArray m;
    for (const QString& b : members) m.append(b);
    o[QStringLiteral("members")] = m;
    o[QStringLiteral("createdAt")] = createdAt;
    return o;
}

GroupDef GroupDef::fromJson(const QJsonObject& o)
{
    GroupDef g;
    g.id = o.value(QStringLiteral("id")).toString();
    g.name = o.value(QStringLiteral("name")).toString();
    g.adminBotId = o.value(QStringLiteral("adminBotId")).toString();
    g.mode = o.value(QStringLiteral("mode")).toString();
    g.notice = o.value(QStringLiteral("notice")).toString();
    g.workDir = o.value(QStringLiteral("workDir")).toString();
    g.maxParallelBots = o.value(QStringLiteral("maxParallelBots"))
                            .toInt(MVGroupTools::kDefaultMaxParallelBots);
    for (const auto& v : o.value(QStringLiteral("members")).toArray()) {
        const QString id = v.toString();
        if (!id.isEmpty()) g.members << id;
    }
    g.createdAt = static_cast<qint64>(o.value(QStringLiteral("createdAt")).toDouble());
    return g;
}

// ────────────────────────────────────────────────────────────────
// GroupChatController
// ────────────────────────────────────────────────────────────────

GroupChatController* GroupChatController::self()
{
    static GroupChatController* inst = new GroupChatController;
    return inst;
}

GroupChatController::GroupChatController(QObject* parent)
    : QObject(parent)
{
    _watchdog.setInterval(kWatchdogTickMs);
    connect(&_watchdog, &QTimer::timeout, this, &GroupChatController::onWatchdog);
    // bot 被删除后：从所有群里摘掉，并把正卡在它身上的轮次按失败推进
    connect(BotRegistry::self(), &BotRegistry::botListChanged,
            this, &GroupChatController::pruneMissingBots);
    // 群作用域的直达消息（group_assign / 群内交接）：收件人空闲就开一个直达回合，
    // 忙则留在队列里（它下一次工具轮边界先读，或本回合结束后由一个直达槽接上）。
    connect(BotMessageRouter::self(), &BotMessageRouter::groupBotWakeRequested,
            this, &GroupChatController::onMemberInboxWake);
}

// ── 存储 ──

void GroupChatController::load() const
{
    const QString path = groupsStoragePath();
    // 幂等：同一路径只读一次；路径变化（切换用户 → userDataRoot 变）时重新加载
    if (_loaded && _loadedPath == path) return;
    // 切用户前把上一份数据根的在途房间写盘落定（槽按 groupId 复用，不能跨用户覆盖）
    if (_loaded) flushPendingMessageSaves(3000);
    _loaded = true;
    _loadedPath = path;
    _groups.clear();
    _messages.clear();
    _messagesLoaded.clear();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return;
    const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
    for (const auto& v : root.value(QStringLiteral("groups")).toArray()) {
        GroupDef g = GroupDef::fromJson(v.toObject());
        if (!g.id.isEmpty()) _groups.append(g);
    }
}

bool GroupChatController::save() const
{
    QJsonArray arr;
    for (const GroupDef& g : _groups) arr.append(g.toJson());
    QJsonObject root;
    root[QStringLiteral("version")] = 1;
    root[QStringLiteral("groups")] = arr;
    const QString path = groupsStoragePath();
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile f(path);
    if (!f.open(QIODevice::WriteOnly)) return false;
    f.write(QJsonDocument(root).toJson(QJsonDocument::Compact));
    return f.commit();
}

QString GroupChatController::messagesPath(const QString& groupId) const
{
    // groupId 形如 "grp_<uuid8>"，直接做文件名（与 BotRegistry 的 bot 目录同款，不做净化）
    return MVUserData::resolvedRoot() + QStringLiteral("/groups/") + groupId + QStringLiteral(".json");
}

QString GroupChatController::memberSessionFile(const QString& groupId, const QString& botId)
{
    // 与房间消息同根不同层：group_sessions/ 独立子目录，文件名 <groupId>_<botId>.json
    // （两个 id 都是 "grp_/bot_<uuid8>" 形态，下划线连接无歧义，不做净化）
    if (groupId.isEmpty() || botId.isEmpty()) return QString();
    return MVUserData::resolvedRoot() + QStringLiteral("/group_sessions/")
        + groupId + QLatin1Char('_') + botId + QStringLiteral(".json");
}

void GroupChatController::loadMessages(const QString& groupId) const
{
    if (groupId.isEmpty() || _messagesLoaded.value(groupId, false)) return;
    _messagesLoaded[groupId] = true;
    QJsonArray arr;
    qint64 seq = 0;
    QHash<QString, qint64> seen;
    QFile f(messagesPath(groupId));
    if (f.open(QIODevice::ReadOnly)) {
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        arr = root.value(QStringLiteral("messages")).toArray();
        seq = static_cast<qint64>(root.value(QStringLiteral("seq")).toDouble());
        const QJsonObject seenObj = root.value(QStringLiteral("seen")).toObject();
        for (auto it = seenObj.constBegin(); it != seenObj.constEnd(); ++it)
            seen.insert(it.key(), static_cast<qint64>(it.value().toDouble()));
    }
    // 老文件（房间序号的版本之前写的）：按索引补号，尾部对齐 —— DS 的 ensureRoomLog 同款
    if (seq <= 0) {
        qint64 next = 0;
        for (int i = 0; i < arr.size(); ++i) {
            QJsonObject m = arr.at(i).toObject();
            const qint64 s = static_cast<qint64>(m.value(QStringLiteral("seq")).toDouble());
            if (s > 0) { next = qMax(next, s); continue; }
            m[QStringLiteral("seq")] = static_cast<double>(++next);
            arr.replace(i, m);
        }
        seq = next;
    }
    _messages[groupId] = arr;
    _seq[groupId] = seq;
    _seen[groupId] = seen;
}

QJsonObject GroupChatController::roomSnapshotJson(const QString& groupId) const
{
    QJsonObject root;
    root[QStringLiteral("version")] = 2;
    root[QStringLiteral("seq")] = static_cast<double>(_seq.value(groupId, 0));
    QJsonObject seenObj;
    const QHash<QString, qint64> seen = _seen.value(groupId);
    for (auto it = seen.constBegin(); it != seen.constEnd(); ++it)
        seenObj[it.key()] = static_cast<double>(it.value());
    root[QStringLiteral("seen")] = seenObj;
    // QJsonArray 隐式共享：这里只是引用计数 +1，不深拷贝整房消息
    root[QStringLiteral("messages")] = _messages.value(groupId);
    return root;
}

void GroupChatController::saveMessages(const QString& groupId) const
{
    writeRoomSnapshot(roomSnapshotJson(groupId), messagesPath(groupId));
}

void GroupChatController::scheduleMessagesSave(const QString& groupId) const
{
    enqueueRoomSave(groupId, roomSnapshotJson(groupId), messagesPath(groupId));
}

void GroupChatController::flushPendingMessageSaves(int timeoutMs)
{
    QElapsedTimer timer;
    timer.start();
    for (;;) {
        bool pending = false;
        QList<std::shared_ptr<RoomSaveSlot>> pendingSlots;
        {
            std::lock_guard<std::mutex> g(roomSaveSlotsMutex());
            pendingSlots.reserve(roomSaveSlots().size());
            for (const auto& slot : roomSaveSlots())
                pendingSlots.append(slot);
        }
        for (const auto& slot : pendingSlots) {
            std::lock_guard<std::mutex> lk(slot->mx);
            if (slot->has || slot->jobAlive.load()) {
                pending = true;
                break;
            }
        }
        if (!pending) return;
        if (timer.elapsed() >= timeoutMs) return;
        roomSavePool()->waitForDone(20);
    }
}

qint64 GroupChatController::latestSeq(const QString& groupId) const
{
    loadMessages(groupId);
    return _seq.value(groupId, 0);
}

int GroupChatController::indexOfSeq(const QString& groupId, qint64 seq) const
{
    const QJsonArray arr = _messages.value(groupId);
    for (int i = 0; i < arr.size(); ++i) {
        if (static_cast<qint64>(arr.at(i).toObject().value(QStringLiteral("seq")).toDouble()) == seq)
            return i;
    }
    return -1;
}

bool GroupChatController::removeMessage(const QString& groupId, qint64 seq)
{
    if (groupId.isEmpty() || seq <= 0) return false;
    load();
    if (!find(groupId)) return false;
    // 先等在途的房间写盘落定，再删图片/改写房间快照：避免旧快照在新文件之后落盘。
    flushRoomSave(groupId, 3000);
    loadMessages(groupId);
    const int idx = indexOfSeq(groupId, seq);
    if (idx < 0) return false;
    QJsonArray& arr = _messages[groupId];
    const QJsonObject removed = arr.at(idx).toObject();
    arr.removeAt(idx);
    // 真正删除：引用过它的消息，把引用快照一并抹掉 —— 否则被删正文会随引用继续进成员上下文。
    for (int i = 0; i < arr.size(); ++i) {
        QJsonObject m = arr.at(i).toObject();
        if (static_cast<qint64>(m.value(QStringLiteral("quoteSeq")).toDouble()) != seq) continue;
        m.remove(QStringLiteral("quoteSeq"));
        m.remove(QStringLiteral("quoteName"));
        m.remove(QStringLiteral("quoteText"));
        arr.replace(i, m);
    }
    scheduleMessagesSave(groupId);
    // 带图消息：落盘的图片文件一并删掉（房间文件里只有引用，不删就是永久垃圾；
    // spillImagesToDisk 每次落盘都是唯一文件名，不会与别的消息共用）
    for (const QJsonValue& iv : removed.value(QStringLiteral("images")).toArray()) {
        const QString file = iv.toObject().value(QStringLiteral("file")).toString();
        if (!file.isEmpty()) QFile::remove(file);
    }
    // 宿主收到后把成员隐藏会话里已投喂的 [#seq] 行也抹掉（删除影响上下文）
    Q_EMIT groupMessageDeleted(groupId, seq);
    return true;
}

bool GroupChatController::clearMessages(const QString& groupId)
{
    if (groupId.isEmpty()) return false;
    load();
    if (!find(groupId)) return false;
    // 清空会删图片目录：先等在途的旧房间快照落定，防止它在图片删除后落盘。
    flushRoomSave(groupId, 3000);
    loadMessages(groupId);
    _messages[groupId] = QJsonArray();
    // 老消息不再投喂：把每位成员的已读游标推到当前序号（seq 不回退，避免与旧消息撞号）
    const qint64 cur = _seq.value(groupId, 0);
    QStringList memberIds;
    if (const GroupDef* g = find(groupId)) {
        memberIds = g->members;
        for (const QString& botId : memberIds) _seen[groupId][botId] = cur;
    }
    saveMessages(groupId);
    // 房间清空：本群的图片目录整目录删掉（所有消息都没了，图片引用全部失效）
    QDir(AIChatHelper::chatImageDirForFile(messagesPath(groupId))).removeRecursively();
    // 成员隐藏会话的落盘（文件 + 会话库行）一并删掉：只清空房间而留着成员旧上下文，
    // 重启后会被 ensureGroupMemberSession 读回来，等于"清空无效"。宿主随后会 reset
    // 内存历史并把空历史落库（见 onGroupMessagesCleared）。
    removeAllMemberSessionFiles(groupId, memberIds);
    // 宿主收到后 reset 成员隐藏会话里的群上下文
    Q_EMIT groupMessagesCleared(groupId);
    return true;
}

bool GroupChatController::resetMemberContext(const QString& groupId, const QStringList& botIds,
                                             bool includeRoom, QString* err)
{
    if (err) err->clear();
    if (groupId.isEmpty()) {
        if (err) *err = QStringLiteral("no group given");
        return false;
    }
    load();
    const GroupDef* g = find(groupId);
    if (!g) {
        if (err) *err = QStringLiteral("that group no longer exists");
        return false;
    }

    // 目标成员：空 = 全员；给了名字就只认在册成员 —— 解析不出来时宁可整件事不做，
    // 也不能把"重置"落到一个不相干的会话上（调用方负责把名字解析成 id）。
    QStringList targets;
    for (const QString& id : botIds) {
        if (id.isEmpty() || targets.contains(id)) continue;
        if (g->members.contains(id)) targets.append(id);
    }
    if (targets.isEmpty()) {
        if (!botIds.isEmpty()) {
            if (err) *err = QStringLiteral("none of the given members is in this group");
            return false;
        }
        targets = g->members;
    }
    if (targets.isEmpty()) {
        if (err) *err = QStringLiteral("this group has no members");
        return false;
    }

    // 必须先 loadMessages：_seen 是懒加载的，直接改一份空 QHash 再 saveMessages 会把
    // **其他成员**的已读游标一起写没 —— 他们下次唤醒会被整段房间历史重新投喂。
    loadMessages(groupId);

    if (includeRoom) {
        // 房间清空这一支与 clearMessages 是**同一套顺序**（等在途快照落定 → 清消息 →
        // 推游标 → 保存 → 删图片目录），差别只在成员历史：这里不动成员会话的落盘，
        // 那是下面按 targets 逐位发信号让宿主做的 —— 否则"只重置一位 + 连房间一起清"
        // 会把别人的历史也抹掉。
        flushRoomSave(groupId, 3000);
        _messages[groupId] = QJsonArray();
    }

    // 已读游标推到当前序号：这是重置能不能真生效的关键。只清历史不推游标，成员下次被
    // 唤醒时增量投喂会把整段房间历史重新灌进刚清空的上下文，等于没清。房间一起清掉时
    // 全员都推（旧消息已经不存在了）；只重置成员时只推这几位，其余成员还有没读过的消息。
    const qint64 cur = _seq.value(groupId, 0);
    const QStringList cursorTargets = includeRoom ? g->members : targets;
    for (const QString& botId : cursorTargets)
        _seen[groupId][botId] = cur;
    saveMessages(groupId);
    if (includeRoom)
        QDir(AIChatHelper::chatImageDirForFile(messagesPath(groupId))).removeRecursively();

    // 房间留一条提示：用户看得见"谁的上下文被重置了"（否则群里毫无痕迹，只有那几位
    // 突然失忆）。includeRoom 时不写 —— 房间刚被清空，紧接着落一条 note 会让人以为
    // 没清干净（与 clearMessages 不写 note 同口径）。
    if (!includeRoom) {
        QStringList names;
        for (const QString& id : targets) {
            const BotDef* b = BotRegistry::self()->find(id);
            names << (b ? (b->personaName.isEmpty() ? b->name : b->personaName) : id);
        }
        appendRoomNote(groupId, tr("已重置 %1 对本群的上下文（房间消息保留）。")
                                   .arg(names.join(QStringLiteral("、"))));
    }

    // 真正清历史的是宿主：控制器按设计不碰 ChatSession。逐位发信号 —— 一位一位地清，
    // 宿主那边才能对"正在说话的成员"单独挂起（_groupClearPending）。
    for (const QString& botId : targets)
        Q_EMIT memberContextReset(groupId, botId);
    return true;
}

void GroupChatController::appendRoundChangeNote(const QString& groupId, const QString& text,
                                                const QJsonArray& changes)
{
    if (groupId.isEmpty()) return;
    if (text.trimmed().isEmpty() && changes.isEmpty()) return;   // 没改动就不发，别吵
    if (!find(groupId)) return;
    // 单独一个 kind（不走 appendRoomNote）：前端据此渲染成"本轮改动"卡片而不是一行灰字；
    // text 留作纯文本兜底（导出 Markdown、不支持结构化渲染的场景）。
    QJsonObject note;
    note[QStringLiteral("role")] = QStringLiteral("system");
    note[QStringLiteral("text")] = text.trimmed();
    note[QStringLiteral("kind")] = QStringLiteral("changes");
    note[QStringLiteral("changes")] = changes;
    note[QStringLiteral("ts")] = nowSecs();
    appendMessage(groupId, note, true);
}

bool GroupChatController::cancelRound(const QString& groupId, QString* err)
{
    if (groupId.isEmpty()) {
        if (err) *err = QStringLiteral("empty group id");
        return false;
    }
    load();
    if (!find(groupId)) {
        if (err) *err = QStringLiteral("no group with that id");
        return false;
    }
    const auto it = _rounds.find(groupId);
    if (it == _rounds.end()) {
        if (err) *err = QStringLiteral("no round is running in this group");
        return false;
    }
    // 本轮作废：槽位状态不再有意义，直接丢 —— 迟到的成员回调由 advanceRound 的幂等检查
    // 静默忽略（该群已无进行中的轮次）。
    _rounds.erase(it);
    // 排队中的消息一并丢弃：用户按的是"停止"，不是"排队等下一轮"。消息本身还在房间里，
    // 丢掉的只是"轮末自动开新一轮"的调度。后台任务续跑队列同样作废（回执仍在房间与
    // 成员隐藏会话里，用户随时可以手动 @）。
    const bool hadPending = _pendingPosts.contains(groupId) && !_pendingPosts.value(groupId).isEmpty();
    _pendingPosts.remove(groupId);
    _pendingBgWakes.remove(groupId);
    // 监督事件与群收件箱里的直达消息同样作废：用户按的是"这个群现在停下"，
    // 留着队列只会在下一拍把成员又自动叫起来，等于没停。
    _pendingSupervisorLines.remove(groupId);
    BotMessageRouter::self()->dropGroupInbox(groupId);
    appendRoomNote(groupId, hadPending ? tr("本轮已中止；排队中的消息不再自动开新一轮。")
                                       : tr("本轮已中止。"));
    Q_EMIT roundStateChanged(groupId, QJsonObject());   // 空 = 本轮结束（前端停转圈）
    Q_EMIT groupRoundCancelled(groupId);                // 宿主 abort 成员隐藏会话里还在跑的流
    return true;
}

bool GroupChatController::stopMemberTurn(const QString& groupId, const QString& botId, QString* err)
{
    if (err) err->clear();
    if (groupId.isEmpty() || botId.isEmpty()) {
        if (err) *err = QStringLiteral("stopMemberTurn: empty group or member id");
        return false;
    }
    load();
    if (!find(groupId)) {
        if (err) *err = QStringLiteral("no group with that id");
        return false;
    }
    auto it = _rounds.find(groupId);
    if (it == _rounds.end()) {
        if (err) *err = QStringLiteral("no round is running in this group");
        return false;
    }
    GroupRound& r = it.value();
    // 只停**活动**槽位：speaking（正在说）或 waiting（还排在队里没开工）。已结算的槽位
    // （posted/passed/failed/stopped）没有可停的东西 —— 用户看到停止按钮的槽位正是这两种。
    int slotIdx = -1;
    for (int i = 0; i < r.turns.size(); ++i) {
        const QString st = r.turns[i].status;
        if (r.turns[i].botId != botId) continue;
        if (st == QLatin1String("speaking") || st == QLatin1String("waiting")) {
            slotIdx = i;
            break;
        }
    }
    if (slotIdx < 0) {
        if (err) *err = QStringLiteral("that member has no live turn in this round");
        return false;
    }
    // 停的是"人"：它排队的直达消息一并作废，否则本轮一结束又会被自动叫起来接着干，
    // 用户看到的停止就没有发生。被停的是群主时，挂起的监督事件也一并丢掉（不要再唤醒它）。
    const bool wasSupervisor = r.turns[slotIdx].supervisor;
    r.turns[slotIdx].inboxItems.clear();
    r.turns[slotIdx].inboxLines.clear();
    r.turns[slotIdx].status = QStringLiteral("stopped");
    BotMessageRouter::self()->dropGroupInbox(groupId, botId);
    if (wasSupervisor)
        _pendingSupervisorLines.remove(groupId);
    // 房间留一条提示：用户按了停止，房间不该装作什么都没发生（与 cancelRound 同口径）。
    appendRoomNote(groupId, tr("「%1」的发言已被停止。").arg(memberLabel(botId)));
    // 宿主 abort 该成员隐藏会话里还在跑的流。waiting 槽没有在跑的会话，宿主会忽略。
    Q_EMIT groupMemberTurnStopped(groupId, botId);
    // 共用推进口：它是最后一位待办 → 本轮结束（排队消息照常开新一轮）；还有人在说/在排队
    // → 正常推进，停止一个人不牵连别人。
    advanceAfterSettlement(groupId);
    return true;
}

bool GroupChatController::stopAllMemberTurns(const QString& groupId, QString* err)
{
    if (err) err->clear();
    if (groupId.isEmpty()) {
        if (err) *err = QStringLiteral("empty group id");
        return false;
    }
    load();
    if (!find(groupId)) {
        if (err) *err = QStringLiteral("no group with that id");
        return false;
    }
    auto it = _rounds.find(groupId);
    if (it == _rounds.end()) {
        if (err) *err = QStringLiteral("no round is running in this group");
        return false;
    }
    GroupRound& r = it.value();
    QStringList stopped;
    for (GroupRoundSlot& s : r.turns) {
        if (s.status != QLatin1String("speaking") && s.status != QLatin1String("waiting"))
            continue;
        s.status = QStringLiteral("stopped");
        s.inboxItems.clear();   // 全员停：排队的直达消息一并作废（同 stopMemberTurn 口径）
        s.inboxLines.clear();
        BotMessageRouter::self()->dropGroupInbox(groupId, s.botId);
        if (!stopped.contains(s.botId)) stopped << s.botId;
    }
    if (stopped.isEmpty()) {
        // 没有任何活动槽（本轮可能只剩收尾）：这次调用不改任何状态 —— finished 标记必须
        // 留在成功路径上，否则一次失败的调用会顺手掐掉本轮的自动收尾。
        if (err) *err = QStringLiteral("no member is speaking or queued in this round");
        return false;
    }
    // 全员停：挂起的监督事件也不再唤醒群主（本轮已收口）。
    _pendingSupervisorLines.remove(groupId);
    // 本轮标成完成：全员停掉之后不该再给群主插一个自动收尾回合（那等于"换个人接着说"）。
    // finished 是 group_finish 的同一个停止口，needsWrapUpTurn 直接返回 false。
    r.finished = true;
    // 排队消息一并丢弃：停全员是"现在就停"，不是"排到下一轮再接着说"。后台任务的续跑
    // 队列同理（群都没人说了，别自己把一位成员叫起来）。
    const bool hadPending = _pendingPosts.contains(groupId)
        && !_pendingPosts.value(groupId).isEmpty();
    _pendingPosts.remove(groupId);
    _pendingBgWakes.remove(groupId);
    QStringList labels;
    for (const QString& botId : stopped) labels << memberLabel(botId);
    QString note = tr("已停止本轮全部成员的发言（%1）。").arg(labels.join(QStringLiteral("、")));
    if (hadPending) note += tr("排队中的消息不再自动开新一轮。");
    appendRoomNote(groupId, note);
    // 宿主 abort 还在跑的流（waiting 槽没有在跑，宿主会忽略）。用拷贝的 stopped 列表：
    // emit 是同步的，aiStop 可能立刻回到 settleSpeakerTurn/advanceAfterSettlement 把本轮
    // 结束掉，此时 r 已经失效。
    for (const QString& botId : stopped)
        Q_EMIT groupMemberTurnStopped(groupId, botId);
    // 所有活动槽都已结算 → 共用推进口让本轮结束（成员被停的事实已在房间里）。
    advanceAfterSettlement(groupId);
    return true;
}

QJsonObject GroupChatController::memberTurnSnapshot(const QString& groupId, const QString& botId) const
{
    QJsonObject o;
    o[QStringLiteral("member")] = botId;
    o[QStringLiteral("name")] = memberLabel(botId);
    o[QStringLiteral("inRound")] = false;
    if (groupId.isEmpty() || botId.isEmpty()) return o;
    load();
    const auto it = _rounds.constFind(groupId);
    if (it == _rounds.constEnd()) return o;
    // 取该成员本轮**最活跃**的槽位（speaking > waiting > stopped > 已结算）：@ 接力 / 用户
    // 中途唤醒可能让同一位成员在本轮先后拥有多个槽位，快照要报的是"现在这口钟"。
    const GroupRoundSlot* pick = nullptr;
    int pickRank = -1;
    for (const GroupRoundSlot& s : it.value().turns) {
        if (s.botId != botId) continue;
        int rank = 0;
        if (s.status == QLatin1String("speaking")) rank = 3;
        else if (s.status == QLatin1String("waiting")) rank = 2;
        else if (s.status == QLatin1String("stopped")) rank = 1;
        if (rank > pickRank) { pick = &s; pickRank = rank; }
    }
    if (!pick) return o;
    o[QStringLiteral("inRound")] = true;
    o[QStringLiteral("status")] = pick->status;
    o[QStringLiteral("toolCount")] = pick->toolCount;
    o[QStringLiteral("startedAtMs")] = pick->turnStartedAt > 0
        ? static_cast<double>(pick->turnStartedAt) * 1000.0 : 0.0;
    if (pick->turnStartedAt > 0)
        o[QStringLiteral("sinceSecs")] =
            static_cast<double>(qMax<qint64>(0, nowSecs() - pick->turnStartedAt));
    return o;
}

void GroupChatController::markSeen(const QString& groupId, const QString& botId)
{
    if (groupId.isEmpty() || botId.isEmpty()) return;
    loadMessages(groupId);
    _seen[groupId][botId] = _seq.value(groupId, 0);
}

QJsonArray GroupChatController::unseenLines(const QString& groupId, const QString& botId) const
{
    loadMessages(groupId);
    const QJsonArray arr = _messages.value(groupId);
    const QHash<QString, qint64>& seen = _seen[groupId];
    const auto it = seen.constFind(botId);
    QJsonArray out;
    if (it == seen.constEnd()) {
        // 首次在这个群发言：带最近「首见背景条数」条（DS 的 ROOM_FIRST_LOOK，设置可改）
        const int firstLook = limitFromConfig(MVGroupTools::GroupLimit::FirstLook,
                                              "groupPromptFirstLook");
        for (int i = qMax(0, arr.size() - firstLook); i < arr.size(); ++i)
            out.append(arr.at(i));
        return out;
    }
    const qint64 since = it.value();
    for (const QJsonValue& v : arr) {
        const QJsonObject m = v.toObject();
        if (static_cast<qint64>(m.value(QStringLiteral("seq")).toDouble()) <= since) continue;
        // 自己说过的话已经在隐藏会话自己的历史里，不必再喂一遍（DS 的 unseenLines 同款）
        if (m.value(QStringLiteral("botId")).toString() == botId) continue;
        out.append(m);
    }
    const int deltaMax = limitFromConfig(MVGroupTools::GroupLimit::DeltaMax,
                                         "groupPromptDeltaMax");
    while (out.size() > deltaMax) out.removeFirst();
    return out;
}

QJsonArray GroupChatController::unseenImages(const QString& groupId, const QString& botId) const
{
    // 与 unseenLines 共用同一扇窗口：喂给成员的正文和图片必然同源，不会出现"看到图却不知道
    // 谁发的/谁在说什么"的错位。窗口外的图（被 deltaMax 截掉的更早行）不带 —— 与正文一致。
    QJsonArray out;
    const QJsonArray lines = unseenLines(groupId, botId);
    for (const QJsonValue& v : lines) {
        const QJsonArray imgs = v.toObject().value(QStringLiteral("images")).toArray();
        for (const QJsonValue& iv : imgs) {
            if (out.size() >= kPromptImageMax) return out;
            out.append(iv);
        }
    }
    return out;
}

int GroupChatController::slotsOfMember(const GroupRound& r, const QString& botId) const
{
    int n = 0;
    for (const GroupRoundSlot& s : r.turns) {
        if (s.botId == botId) ++n;
    }
    return n;
}

// ── 查询 ──

QList<GroupDef> GroupChatController::groups() const
{
    load();
    return _groups;
}

const GroupDef* GroupChatController::find(const QString& id) const
{
    load();
    for (const GroupDef& g : _groups) {
        if (g.id == id) return &g;
    }
    return nullptr;
}

QJsonArray GroupChatController::messagesJson(const QString& groupId) const
{
    loadMessages(groupId);
    return _messages.value(groupId);
}

QJsonObject GroupChatController::roundJson(const GroupRound& r) const
{
    QJsonObject o;
    o[QStringLiteral("exchangeId")] = r.exchangeId;
    o[QStringLiteral("groupId")] = r.groupId;
    o[QStringLiteral("speaking")] = r.speaking;
    if (!r.speaking.isEmpty()) {
        o[QStringLiteral("speakingName")] = memberLabel(r.speaking);
        if (const BotDef* b = BotRegistry::self()->find(r.speaking))
            o[QStringLiteral("speakingColor")] = b->color;
    }
    o[QStringLiteral("openerBotId")] = r.openerBotId;
    o[QStringLiteral("text")] = r.text;
    // 本轮节奏由群的 mode 决定（admin = 并行 / everyone = 串行）。前端只拿来做提示，
    // 真正决定唤醒计划的是 startRound/advanceRound 里的 MVGroupTools::roundParallel。
    if (const GroupDef* g = find(r.groupId))
        o[QStringLiteral("parallel")] = MVGroupTools::roundParallel(g->mode);
    // 本轮的 worker 并发上限（群主/监督槽不占名额）：轮次条可以显示"x/上限 在干"。
    o[QStringLiteral("maxParallel")] = r.maxParallel;
    QJsonArray slotArr;
    QStringList speakingIds;
    for (const GroupRoundSlot& s : r.turns) {
        QJsonObject so;
        so[QStringLiteral("botId")] = s.botId;
        so[QStringLiteral("status")] = s.status;
        so[QStringLiteral("byBotId")] = s.byBotId;
        // 轮次条进度 chip（与主聊天子代理头部同款）：真开工时刻（ms，0 = 还没开工）+ 已发出工具数
        so[QStringLiteral("startedAtMs")] = s.turnStartedAt > 0
            ? static_cast<double>(s.turnStartedAt) * 1000.0 : 0.0;
        so[QStringLiteral("toolCount")] = s.toolCount;
        // 自动收尾槽（群主在成员说完后接话）与"本轮已被标记完成"：前端可据此标一下收尾，
        // 不标也不影响状态机。
        if (s.wrapUp) so[QStringLiteral("wrapUp")] = true;
        // 监督槽不占并发名额；直达槽不是名册排定的发言（轮次条可分开显示）。
        if (s.supervisor) so[QStringLiteral("supervisor")] = true;
        if (s.direct) so[QStringLiteral("direct")] = true;
        slotArr.append(so);
        if (s.status == QLatin1String("speaking")) speakingIds << s.botId;
    }
    // 并行发言时可能有多位同时在说：前端头部状态用这张名单（speaking/speakingName 仍是第一位）
    o[QStringLiteral("speakingIds")] = QJsonArray::fromStringList(speakingIds);
    o[QStringLiteral("slots")] = slotArr;
    // 排队等下一轮的消息数：本轮进行中收到的指令（群主/用户/成员 group_post）都进
    // _pendingPosts，本轮一结束自动开下一轮。前端据此显示"还有 N 条指令排队"，
    // 让"本轮未结束，指令只能排队"这件事**可见** —— 否则看起来像指令被吞了。
    o[QStringLiteral("pendingPosts")] = _pendingPosts.value(r.groupId).size();
    if (r.finished) o[QStringLiteral("finished")] = true;
    return o;
}

int GroupChatController::pendingPostCount(const QString& groupId) const
{
    if (groupId.isEmpty()) return 0;
    return _pendingPosts.value(groupId).size();
}

bool GroupChatController::groupBusy(const QString& groupId) const
{
    load();
    return _rounds.contains(groupId);
}

QJsonArray GroupChatController::groupsJson() const
{
    load();
    QJsonArray arr;
    for (const GroupDef& g : _groups) {
        loadMessages(g.id);
        QJsonObject o = g.toJson();
        const QJsonArray msgs = _messages.value(g.id);
        o[QStringLiteral("lastMessage")] = msgs.isEmpty() ? QJsonValue(QJsonValue::Null) : msgs.last();
        const auto it = _rounds.constFind(g.id);
        o[QStringLiteral("activeRound")] = it == _rounds.constEnd()
            ? QJsonValue(QJsonValue::Null) : roundJson(it.value());
        arr.append(o);
    }
    return arr;
}

// ── 群增删改 ──

bool GroupChatController::validateGroup(GroupDef& def, QString* err) const
{
    def.name = def.name.trimmed();
    if (def.name.isEmpty()) {
        if (err) *err = tr("群名不能为空");
        return false;
    }
    if (def.name.size() > 64) def.name = def.name.left(64);

    // 成员去重 + 过滤已删除的 bot（老 groups.json 里 bot 被删后，成员表要能自愈）
    QStringList clean;
    for (const QString& id : def.members) {
        if (id.isEmpty() || clean.contains(id)) continue;
        if (!BotRegistry::self()->find(id)) continue;
        clean << id;
    }
    if (clean.isEmpty()) {
        if (err) *err = tr("群至少需要一位成员");
        return false;
    }
    // admin 必须是成员；缺失/无效时取第一个成员。提到最前 = everyone 模式的既定顺序
    if (def.adminBotId.isEmpty() || !clean.contains(def.adminBotId))
        def.adminBotId = clean.first();
    clean.removeAll(def.adminBotId);
    clean.prepend(def.adminBotId);
    def.members = clean;
    if (def.mode != QLatin1String("everyone")) def.mode = QStringLiteral("admin");
    // 0/负数只可能来自手改的 groups.json（设置页有自己的范围）：夹回默认值，
    // 否则并行群会变成"没有 worker 能开工"。
    def.maxParallelBots = MVGroupTools::clampMaxParallelBots(def.maxParallelBots);
    return true;
}

QString GroupChatController::createGroup(const QString& name, const QStringList& members,
                                         const QString& adminBotId, const QString& mode,
                                         const QString& workDir, QString* err)
{
    load();
    if (err) err->clear();
    if (_groups.size() >= kMaxGroups) {
        if (err) *err = tr("群数量已达上限（%1）").arg(kMaxGroups);
        return QString();
    }
    // 工作目录在建群时定死（见头文件）：空值没有"跟随活动工程"这层兜底了，
    // 与其让会话归属取决于当时谁在前台，不如当场要求指定。
    const QString cleanWorkDir = QDir::cleanPath(workDir.trimmed());
    if (workDir.trimmed().isEmpty() || cleanWorkDir == QLatin1String(".")) {
        if (err) *err = tr("建群需要指定工作目录（所有成员都在这个目录里干活）");
        return QString();
    }
    GroupDef def;
    def.id = newGroupId();
    def.name = name;
    def.members = members;
    def.adminBotId = adminBotId;
    def.mode = mode;
    def.workDir = cleanWorkDir;
    def.createdAt = nowSecs();
    if (!validateGroup(def, err)) return QString();
    _groups.append(def);
    save();
    Q_EMIT groupListChanged();
    return def.id;
}

bool GroupChatController::updateGroup(const QString& id, const QJsonObject& patch, QString* err)
{
    load();
    if (err) err->clear();
    int idx = -1;
    for (int i = 0; i < _groups.size(); ++i) {
        if (_groups[i].id == id) { idx = i; break; }
    }
    if (idx < 0) {
        if (err) *err = tr("群不存在");
        return false;
    }
    GroupDef def = _groups[idx];   // 拷贝后改：validate 失败时原对象不动
    if (patch.contains(QStringLiteral("name")))
        def.name = patch.value(QStringLiteral("name")).toString();
    if (patch.contains(QStringLiteral("adminBotId")))
        def.adminBotId = patch.value(QStringLiteral("adminBotId")).toString();
    if (patch.contains(QStringLiteral("mode")))
        def.mode = patch.value(QStringLiteral("mode")).toString();
    if (patch.contains(QStringLiteral("notice")))
        def.notice = patch.value(QStringLiteral("notice")).toString();
    if (patch.contains(QStringLiteral("workDir"))) {
        // 与建群同口径：群的共同工作区必须存在一个具体目录。改目录只影响**之后**的回合
        // （会话的 dispatcher/fileTool 在每次唤醒时按群设置重刷），进行中的那轮不动。
        const QString raw = patch.value(QStringLiteral("workDir")).toString().trimmed();
        const QString clean = QDir::cleanPath(raw);
        if (raw.isEmpty() || clean == QLatin1String(".")) {
            if (err) *err = tr("群需要指定工作目录（所有成员都在这个目录里干活）");
            return false;
        }
        def.workDir = clean;
    }
    if (patch.contains(QStringLiteral("maxParallelBots")))
        def.maxParallelBots = patch.value(QStringLiteral("maxParallelBots")).toInt();
    if (patch.contains(QStringLiteral("members"))) {
        QStringList m;
        for (const auto& v : patch.value(QStringLiteral("members")).toArray()) {
            const QString mid = v.toString();
            if (!mid.isEmpty() && !m.contains(mid)) m << mid;
        }
        // 被移出的成员：隐藏会话落盘文件一并删掉（重组群后不带着旧上下文复话，
        // 与宿主 onGroupListChanged 关内存会话同口径）
        for (const QString& mid : def.members)
            if (!m.contains(mid)) removeMemberSessionFiles(id, mid);
        def.members = m;
    }
    if (!validateGroup(def, err)) return false;
    _groups[idx] = def;
    save();
    Q_EMIT groupListChanged();
    return true;
}

bool GroupChatController::removeGroup(const QString& id)
{
    load();
    int idx = -1;
    for (int i = 0; i < _groups.size(); ++i) {
        if (_groups[i].id == id) { idx = i; break; }
    }
    if (idx < 0) return false;
    const QString gid = _groups[idx].id;
    const QStringList memberIds = _groups[idx].members;   // 擦除后就取不到了
    // 房间文件随后要被归档移走：先等在途写盘落定，否则新快照会写到已移走的路径上。
    flushRoomSave(gid, 3000);
    _groups.removeAt(idx);
    _messages.remove(gid);
    _messagesLoaded.remove(gid);
    _seq.remove(gid);
    _seen.remove(gid);
    archiveRoomMessages(messagesPath(gid), gid);
    // 成员隐藏会话随群一起走（文件 + 会话库行）：群没了，(群, 成员) 上下文也不该复活
    removeAllMemberSessionFiles(gid, memberIds);
    _pendingPosts.remove(gid);
    _pendingBgWakes.remove(gid);
    _pendingSupervisorLines.remove(gid);
    // 群没了，收件箱里还没投出去的消息永远等不到收件人：一并丢掉（不会泄漏到别处）。
    BotMessageRouter::self()->dropGroupInbox(gid);
    if (_rounds.contains(gid)) {
        _rounds.remove(gid);
        Q_EMIT roundStateChanged(gid, QJsonObject());
    }
    save();
    Q_EMIT groupListChanged();
    Q_EMIT groupRemoved(gid);
    return true;
}

// ── 消息与轮次 ──

void GroupChatController::appendMessage(const QString& groupId, QJsonObject msg, bool persist)
{
    loadMessages(groupId);
    // 序号是增量投喂的锚点（DS 的 room.seq）：一句话一个号，只增不减
    const qint64 seq = _seq.value(groupId, 0) + 1;
    _seq[groupId] = seq;
    msg[QStringLiteral("seq")] = static_cast<double>(seq);
    QJsonArray& arr = _messages[groupId];
    arr.append(msg);
    const int cap = limitFromConfig(MVGroupTools::GroupLimit::RoomMax, "groupMaxRoomMessages");
    while (arr.size() > cap) arr.removeFirst();
    // 整房 JSON 不在 GUI 线程序列化：快照交给后台单线程池，未完成的旧快照被原位替换。
    if (persist) scheduleMessagesSave(groupId);
    Q_EMIT groupMessageAppended(groupId, msg);
    // 房间条数上限提示（边沿触发）：首次到达上限时留一条系统注，提醒别再继续追加 ——
    // 再追加就要从最旧的消息开始清理了。注本身也占一条，正是提示的语义；系统注不触发
    // 提示；低于上限即重新武装（清空/删除消息后再次到达上限会再提示一次）。
    const QString kind = msg.value(QStringLiteral("kind")).toString();
    if (arr.size() < cap) {
        _capWarned.remove(groupId);
    } else if (kind != QLatin1String("note") && kind != QLatin1String("changes")
               && !_capWarned.contains(groupId)) {
        _capWarned.insert(groupId, true);
        appendRoomNote(groupId,
                       tr("房间消息已达上限（%1 条）：更早的消息会被自动清理，建议不要再继续追加"
                          "（可在 设置 → Bot 调整上限）。").arg(cap));
    }
}

void GroupChatController::appendRoomNote(const QString& groupId, const QString& text)
{
    QJsonObject note;
    note[QStringLiteral("role")] = QStringLiteral("system");
    note[QStringLiteral("text")] = text;
    note[QStringLiteral("kind")] = QStringLiteral("note");
    note[QStringLiteral("ts")] = nowSecs();
    appendMessage(groupId, note, true);
}

QString GroupChatController::post(const QString& groupId, const QString& fromBotId,
                                  const QString& fromName, const QString& text,
                                  QStringList* wokeOut, qint64 quoteSeq,
                                  const QJsonArray& images,
                                  bool* injectedOut)
{
    if (wokeOut) wokeOut->clear();
    if (injectedOut) *injectedOut = false;
    load();
    const GroupDef* gp = find(groupId);
    if (!gp) return tr("group_post: no group with that id (call list_groups first)");
    const QString body = text.trimmed();
    // 纯图片消息（只发图不打字）是合法的：正文空但带图就放行，房间/prompt 里用 [图片] 占位，
    // 否则"用户发了张图但一个字没打"会被当成空消息拒掉 —— 正是这次要修的 BUG。
    if (body.isEmpty() && images.isEmpty()) return tr("group_post: \"message\" is empty");
    const QString bodyText = body.isEmpty() ? tr("[图片]") : body;
    // bot 发言者必须是群成员：别的房间的消息不能由外人投递
    if (!fromBotId.isEmpty() && !gp->members.contains(fromBotId))
        return tr("group_post: this bot is not a member of group \"%1\"").arg(gp->name);
    const GroupDef g = *gp;   // 拷贝：后面的 emit 期间外部可能改 _groups

    QString speakerName = fromName.trimmed();
    if (speakerName.isEmpty() && !fromBotId.isEmpty())
        speakerName = memberLabel(fromBotId);

    QJsonObject msg;
    msg[QStringLiteral("role")] = fromBotId.isEmpty() ? QStringLiteral("user") : QStringLiteral("bot");
    msg[QStringLiteral("botId")] = fromBotId;
    msg[QStringLiteral("name")] = speakerName;
    msg[QStringLiteral("text")] = bodyText;
    msg[QStringLiteral("kind")] = QStringLiteral("post");
    msg[QStringLiteral("ts")] = nowSecs();
    // 引用：把被引消息的**快照**一起落进本条（真正进上下文 —— 被引正文随后随本条投喂给成员，
    // 即使原消息早已滑出增量窗口；原消息被删时 removeMessage 会把这份快照一并抹掉，防泄漏）。
    if (quoteSeq > 0) {
        loadMessages(groupId);
        const int qi = indexOfSeq(groupId, quoteSeq);
        if (qi >= 0) {
            const QJsonObject q = _messages.value(groupId).at(qi).toObject();
            // 系统提示行不可被引用（没有正文语义）
            if (q.value(QStringLiteral("kind")).toString() != QLatin1String("note")) {
                QString qn = q.value(QStringLiteral("name")).toString();
                if (qn.isEmpty())
                    qn = q.value(QStringLiteral("role")).toString() == QLatin1String("user")
                             ? tr("用户") : tr("系统");
                QString qt = q.value(QStringLiteral("text")).toString().simplified();
                if (qt.size() > kQuoteSnapshotLimit)
                    qt = qt.left(kQuoteSnapshotLimit) + QStringLiteral("…");
                msg[QStringLiteral("quoteSeq")] = static_cast<double>(quoteSeq);
                msg[QStringLiteral("quoteName")] = qn;
                msg[QStringLiteral("quoteText")] = qt;
            }
        }
    }
    // 附件：前端附件格式 {filename,mime,dataUrl} → 落盘到本群图片目录，房间只存 {file,mimeType}
    // 引用（房间文件每次 loadMessages 全量读，塞 base64 会让它膨胀；请求期由 Provider 按需读回）。
    // 只对用户消息落盘：成员回复带图这期不做，images 非空即视为用户发的。
    if (!images.isEmpty()) {
        // 前端格式先转成 spillImagesToDisk 认的输入（与 ChatSession::sendMessage 的附件落盘同款：
        // dataUrl 去掉 `data:<mime>;base64,` 前缀只留 base64）。**不能直接透传** —— 落盘器读的是
        // `data`，前端给的是 `dataUrl`，透传会走到"原样保留"分支：文件没落盘、`file` 键也没有，
        // 图片就静默丢了。已经是 {data,mimeType} / {file,mimeType} 的原样交给落盘器（幂等）。
        QJsonArray inlineImages;
        for (const QJsonValue& v : images) {
            const QJsonObject src = v.toObject();
            const QString dataUrl = src.value(QStringLiteral("dataUrl")).toString();
            if (dataUrl.isEmpty()) {
                inlineImages.append(src);
                continue;
            }
            QJsonObject im;
            QString mime = src.value(QStringLiteral("mime")).toString();
            if (mime.isEmpty()) mime = QStringLiteral("image/png");
            im[QStringLiteral("mimeType")] = mime;
            const int comma = dataUrl.indexOf(QLatin1Char(','));
            im[QStringLiteral("data")] = comma >= 0 ? dataUrl.mid(comma + 1) : QString();
            inlineImages.append(im);
        }
        const QJsonArray spilled = AIChatHelper::spillImagesToDisk(inlineImages, messagesPath(groupId));
        QJsonArray refs;
        for (const QJsonValue& v : spilled) {
            const QJsonObject o = v.toObject();
            if (!o.value(QStringLiteral("file")).toString().isEmpty()) refs.append(o);
        }
        if (!refs.isEmpty()) msg[QStringLiteral("images")] = refs;
    }
    appendMessage(groupId, msg, true);

    // 本轮进行中：先看这条**用户**消息能不能现在就交出去 —— 排定的回应者里任何人只要本轮
    // 还没有活动槽位（waiting/speaking），就可以立即开工，不必等本轮结束。要修的正是
    // "一位成员在说、主 Bot 闲置着，用户发话却干等"：旧实现一律进 _pendingPosts。
    // 过滤规则见 MVGroupTools::respondersWakableNow（纯函数，自检钉住）。已有活动槽位的
    // 回应者不需要插入 —— 正在说的不打断；排队中的轮到它时增量投喂自然带上这条消息。
    if (_rounds.contains(groupId)) {
        if (fromBotId.isEmpty()) {
            const QStringList order = MVGroupTools::roundOrder(g.mode, g.adminBotId, g.members,
                                                               fromBotId, mentionedMembers(g, bodyText));
            QVector<QPair<QString, QStringList>> memberSlots;
            for (const GroupRoundSlot& s : _rounds.value(groupId).turns) {
                int at = -1;
                for (int i = 0; i < memberSlots.size(); ++i) {
                    if (memberSlots.at(i).first == s.botId) { at = i; break; }
                }
                if (at < 0) memberSlots.append(qMakePair(s.botId, QStringList{s.status}));
                else memberSlots[at].second << s.status;
            }
            const bool adminGroupRound = MVGroupTools::roundParallel(g.mode);
            const bool roundFinished = _rounds.value(groupId).finished;
            const bool supBusy = adminGroupRound && supervisorActive(_rounds.value(groupId));
            // 群主正在说它那一口时，用户的新消息先记成监督事件：它这口一结算就会再被
            // 叫醒，不必等整轮结束（这是"群主始终能及时响应"的关键一拍）。
            if (supBusy && !roundFinished) {
                enqueueSupervisorEvent(groupId,
                    tr("用户发来新消息（见房间增量）：%1").arg(bodyText.simplified().left(300)));
            }
            const QStringList wakable = MVGroupTools::respondersWakableNow(order, memberSlots);
            if (!wakable.isEmpty() && !roundFinished) {
                // 用户消息拍板要谁应，谁就应 —— 不适用"本轮同成员发言槽上限"（那是给成员
                // 互相 @ 设的防死循环）。节奏仍按群的方式走：群主指令（并行）= 监督槽
                // 立刻起来、worker 补到并发上限；全员轮流（串行）只让第一位现在说，
                // 其余开 waiting 槽排队 —— 轮到它时增量投喂自然带上这条消息。
                auto rit = _rounds.find(groupId);
                if (rit == _rounds.end()) return QString();
                const QStringList started = appendDirectSlots(g, rit.value(), wakable,
                                                              QString(), nowSecs());
                armWatchdog();
                emitRound(groupId);
                for (const QString& botId : started) {
                    auto r2 = _rounds.find(groupId);
                    if (r2 == _rounds.end()) break;   // 唤醒期间本轮被作废（防御）
                    wakeSpeaker(g, r2.value(), botId);
                }
                if (wokeOut) *wokeOut = wakable;
                return QString();
            }
            // admin（并行）群的用户消息由**群主监督回合**处理（群主已在忙时上面已经记了
            // 事件；这里兜底"群主没被排进可唤醒名单"的情形）。不压到整轮结束的排队队列。
            if (adminGroupRound && !roundFinished) {
                if (!supBusy) {
                    enqueueSupervisorEvent(groupId,
                        tr("用户发来新消息（见房间增量）：%1")
                            .arg(bodyText.simplified().left(300)));
                }
                emitRound(groupId);
                if (wokeOut) *wokeOut = QStringList{g.adminBotId};
                return QString();
            }
        }
        // 群主在**群主指令模式**（= 并行轮）里发的新指令：被 @ 到的成员只要本轮没有活动槽位
        // （waiting/speaking），就地开一个 speaking 槽、立刻唤醒 —— 不必等本轮结束再开下一轮。
        // 要修的正是"一个慢成员把整轮拖着，先干完的人闲着，群主的新任务只能排队"。
        // 全员轮流模式（串行）不做这件事：一次一位，插队会让正在说话的人同时对着"前半段发言"
        // 和"新指令"作答，@ 接力的因果全乱（真要打断有 group_stop_member / 轮次条上的中止本轮）。
        // 候选集只认**被 @ 的成员**，不是 roundOrder：everyone 模式里 roundOrder 是全员，
        // 群主随口一句总结就把所有人都叫起来开工，那才是灾难。
        else if (fromBotId == g.adminBotId && MVGroupTools::roundParallel(g.mode)
                 && !_rounds.value(groupId).finished) {
            QStringList wakable;
            for (const QString& id : mentionedMembers(g, bodyText)) {
                if (id == fromBotId || !g.members.contains(id)) continue;
                bool active = false;
                for (const GroupRoundSlot& s : _rounds.value(groupId).turns) {
                    if (s.botId != id) continue;
                    if (s.status == QLatin1String("waiting")
                        || s.status == QLatin1String("speaking")) { active = true; break; }
                }
                // 已排队/正在说：轮到它时增量投喂自然带上这条，不重复插槽
                if (!active) wakable << id;
            }
            // 群主的指派不受"本轮同成员槽位上限"约束：上限是防成员互相 @ 无限接龙的，
            // 而群主派活是显式决定，一轮派几次由它自己用 group_finish 收口。
            // 但 worker 并发上限照旧生效：满员的先排队，有人结算就补位。
            if (!wakable.isEmpty()) {
                auto rit = _rounds.find(groupId);
                if (rit == _rounds.end()) return QString();
                const QStringList started = appendDirectSlots(g, rit.value(), wakable,
                                                              fromBotId, nowSecs());
                armWatchdog();
                emitRound(groupId);
                for (const QString& botId : started) {
                    auto r2 = _rounds.find(groupId);
                    if (r2 == _rounds.end()) break;   // 唤醒期间本轮被作废（防御）
                    wakeSpeaker(g, r2.value(), botId);
                }
                if (wokeOut) *wokeOut = wakable;
                if (injectedOut) *injectedOut = !started.isEmpty();
                return QString();
            }
        }
        // 没人能现在开工（回应者要么在说、要么已在队列里）：消息落房间，等本轮结束自动开下一轮
        // （不打断正在发言的人）。排队消息的发言顺序此刻就能算出来（轮到它时用的是同一套规则），
        // 调用方拿到的"谁会接话"在排队情况下同样是实话。
        QJsonObject pending;
        pending[QStringLiteral("fromBotId")] = fromBotId;
        pending[QStringLiteral("fromName")] = speakerName;
        pending[QStringLiteral("text")] = bodyText;
        _pendingPosts[groupId].append(pending);
        // 排队条数进了 roundJson：推一拍让前端立刻显示「还有 N 条待开下一轮」——
        // 不推的话这条指令要等到别的成员交稿（下一次 emitRound）才在 UI 上露面。
        emitRound(groupId);
        if (wokeOut)
            *wokeOut = MVGroupTools::roundOrder(g.mode, g.adminBotId, g.members,
                                                fromBotId, mentionedMembers(g, bodyText));
        return QString();
    }

    if (wokeOut)
        *wokeOut = startRound(groupId, fromBotId, speakerName, bodyText, QStringList());
    return QString();
}

// ────────────────────────────────────────────────────────────────
// 双通道（P0）：群主的监督回合 / 成员的直达消息
// ────────────────────────────────────────────────────────────────
//
// 背景：并行群里"成员完成 → 1:1 回执 → 主 Bot 在另一个会话里响应"会把群任务带出房间，
// 还和主 Bot 跟用户的 1:1 对话抢上下文。现在的分工是：
//   · 群主（Chief）在本群的**隐藏会话**里做监督者：成员完成/失败/@ 群主/用户新指令
//     都被并成"下一口监督回合"的输入，由它继续派活或收口；
//   · 交给某位成员的活走**群隐藏会话的收件箱**：空闲就唤醒，忙就排队，
//     下个工具轮边界或本回合结束后由直达槽接上 —— 不进 1:1 对话。
// 1:1 与群隐藏因此可以并行跑：它们不是同一个会话，也不再用"回执"互相唤醒。

bool GroupChatController::supervisorActive(const GroupRound& r) const
{
    for (const GroupRoundSlot& s : r.turns) {
        if (s.supervisor
            && (s.status == QLatin1String("speaking") || s.status == QLatin1String("waiting")))
            return true;
    }
    return false;
}

bool GroupChatController::memberActive(const GroupRound& r, const QString& botId) const
{
    for (const GroupRoundSlot& s : r.turns) {
        if (s.botId != botId) continue;
        if (s.status == QLatin1String("speaking") || s.status == QLatin1String("waiting"))
            return true;
    }
    return false;
}

int GroupChatController::workerSpeakingCount(const GroupRound& r) const
{
    int n = 0;
    for (const GroupRoundSlot& s : r.turns) {
        if (!s.supervisor && s.status == QLatin1String("speaking")) ++n;
    }
    return n;
}

QStringList GroupChatController::appendDirectSlots(const GroupDef& g, GroupRound& r,
                                                   const QStringList& ids,
                                                   const QString& byBotId, qint64 now)
{
    // 群主已经 group_finish：这一轮不再开新槽，新的活属于下一轮（调用方回落到排队）。
    if (r.finished) return QStringList();
    const bool adminMode = MVGroupTools::roundParallel(g.mode);
    // worker 并发名额：群主/监督槽不占；串行群 r.maxParallel 恒为 1，一次只叫一位。
    int room = qMax(0, r.maxParallel - workerSpeakingCount(r));
    bool supBusy = supervisorActive(r);
    QStringList started;
    for (const QString& id : ids) {
        if (id.isEmpty() || !g.members.contains(id) || memberActive(r, id)) continue;
        const bool isSupervisor = adminMode && id == g.adminBotId;
        if (isSupervisor && supBusy) {
            // 群主正在处理另一口监督回合：消息并入下一口（房间增量里有正文），
            // 不并发开第二个监督回合 —— 一个群同一时刻只有一位监督者。
            enqueueSupervisorEvent(g.id, byBotId.isEmpty()
                ? tr("你发言期间用户又发来一条消息（见房间增量），先处理完眼前这口。")
                : tr("你发言期间「%1」又发来一条需要你处理的消息（见房间增量）。")
                      .arg(memberLabel(byBotId)));
            continue;
        }
        GroupRoundSlot ns;
        ns.botId = id;
        ns.byBotId = byBotId;   // 群主点的名（前端显示"由谁唤醒"）
        ns.direct = true;
        ns.supervisor = isSupervisor;
        const bool speaksNow = isSupervisor || room > 0;
        if (speaksNow && !isSupervisor) --room;
        ns.status = speaksNow ? QStringLiteral("speaking") : QStringLiteral("waiting");
        if (speaksNow) {
            ns.startedAt = now;
            started << id;
        }
        r.turns.append(ns);
        if (isSupervisor) supBusy = true;
    }
    if (started.isEmpty()) return started;
    // 头部状态可能指向已结算的人：新槽起来时顺手纠正，前端的"谁在说"不滞后。
    bool headSpeaking = false;
    for (const GroupRoundSlot& s : r.turns) {
        if (s.botId == r.speaking && s.status == QLatin1String("speaking")) {
            headSpeaking = true;
            break;
        }
    }
    if (!headSpeaking) r.speaking = started.first();
    return started;
}

bool GroupChatController::hasOrphanGroupInbox(const GroupDef& g, const GroupRound& r) const
{
    for (const QString& id : g.members) {
        if (!BotMessageRouter::self()->hasGroupPending(g.id, id)) continue;
        if (!memberActive(r, id)) return true;
    }
    return false;
}

void GroupChatController::requeueSlotInbox(const QString& groupId, GroupRoundSlot& s)
{
    if (!s.inboxItems.isEmpty()) {
        BotMessageRouter::self()->requeueGroup(groupId, s.botId, s.inboxItems);
        s.inboxItems.clear();
    }
    s.inboxLines.clear();
}

void GroupChatController::enqueueSupervisorEvent(const QString& groupId, const QString& line)
{
    const QString text = line.trimmed();
    if (groupId.isEmpty() || text.isEmpty()) return;
    // 只记账，不在这里起流：群主正说着就等它结算，由 advanceAfterSettlement 统一唤醒。
    // 一口气攒下的多条事件会作为同一口监督回合的输入，而不是一次次打断。
    _pendingSupervisorLines[groupId].append(text);
}

bool GroupChatController::wakeSupervisorSlot(const GroupDef& g, GroupRound& r, bool forInbox)
{
    if (!MVGroupTools::roundParallel(g.mode) || r.finished || g.adminBotId.isEmpty())
        return false;
    if (supervisorActive(r)) return false;
    QStringList lines = _pendingSupervisorLines.take(g.id);
    if (lines.isEmpty() && !forInbox) return false;
    GroupRoundSlot ns;
    ns.botId = g.adminBotId;
    ns.status = QStringLiteral("speaking");
    ns.supervisor = true;
    ns.direct = true;
    ns.startedAt = nowSecs();
    ns.inboxLines = lines;
    r.turns.append(ns);
    if (r.speaking.isEmpty()) r.speaking = ns.botId;
    armWatchdog();
    emitRound(g.id);
    // 唤醒用 _rounds 里那一份：emit 期间外部可能作废本轮（防御同 startRound）
    auto rit = _rounds.find(g.id);
    if (rit != _rounds.end())
        wakeSpeaker(g, rit.value(), ns.botId);
    return true;
}

QString GroupChatController::deliverMemberMessage(const QString& groupId, const QString& fromBotId,
                                                  const QString& fromName, const QString& toBotId,
                                                  const QString& text)
{
    load();
    const GroupDef* gp = find(groupId);
    if (!gp) return tr("group_assign: no group with that id (call list_groups first)");
    if (toBotId.isEmpty() || !gp->members.contains(toBotId))
        return tr("group_assign: that bot is not a member of group \"%1\"").arg(gp->name);
    if (!fromBotId.isEmpty() && fromBotId == toBotId)
        return tr("group_assign: cannot assign to yourself");
    const QString body = text.trimmed();
    if (body.isEmpty()) return tr("group_assign: \"message\" is empty");

    BotInboxItem item;
    item.fromBotId = fromBotId;
    item.fromBotName = fromName.trimmed();
    if (item.fromBotName.isEmpty())
        item.fromBotName = fromBotId.isEmpty() ? tr("用户") : memberLabel(fromBotId);
    item.toBotId = toBotId;
    item.groupId = groupId;
    item.text = body;
    item.steer = true;   // "now"：收件人忙时也会在下个工具轮边界读到，不必等整轮结束
    const QString err = BotMessageRouter::self()->deliver(item);
    if (!err.isEmpty()) return err;   // 未知收件人/未读上限/环路：原样交给模型纠错
    return QString();
}

void GroupChatController::onMemberInboxWake(const QString& groupId, const QString& botId)
{
    if (groupId.isEmpty() || botId.isEmpty()) return;
    scheduleMemberPump(groupId, botId);
}

void GroupChatController::scheduleMemberPump(const QString& groupId, const QString& botId)
{
    const QString key = groupId + QLatin1Char('\n') + botId;
    if (_memberPumps.contains(key)) return;
    _memberPumps.insert(key);
    // 延后一拍：deliver() 可能正从状态机结算/唤醒的栈里同步发出，直接在栈上插槽会
    // 让调用方手里的 GroupRound& 在 mutate 中途重入。
    QTimer::singleShot(0, this, [this, key, groupId, botId]() {
        _memberPumps.remove(key);
        if (find(groupId))   // 群可能在这一拍里被删了
            pumpMemberInbox(groupId, botId);
    });
}

void GroupChatController::pumpMemberInbox(const QString& groupId, const QString& botId)
{
    BotMessageRouter* router = BotMessageRouter::self();
    if (!router->hasGroupPending(groupId, botId)) return;
    const GroupDef* gp = find(groupId);
    if (!gp) {
        router->dropGroupInbox(groupId);
        return;
    }
    const GroupDef g = *gp;

    auto it = _rounds.find(groupId);
    if (it != _rounds.end()) {
        GroupRound& r = it.value();
        // 忙 = 消息留在队列里：本回合的工具轮边界（宿主 drain）或结算后的直达槽会取走。
        if (memberActive(r, botId)) return;
        if (MVGroupTools::roundParallel(g.mode) && botId == g.adminBotId) {
            // 直达群主：并入下一口监督回合（wakeSpeaker 会把收件箱一起取进 prompt）。
            if (supervisorActive(r)) return;
            wakeSupervisorSlot(g, r, /*forInbox=*/true);
            return;
        }
        const QStringList started = appendDirectSlots(g, r, QStringList{botId},
                                                      QString(), nowSecs());
        // 并发满员：已经排出一个 waiting 直达槽，本轮条要看得见它；有人结算就补位。
        armWatchdog();
        emitRound(groupId);
        if (started.isEmpty()) return;
        auto r2 = _rounds.find(groupId);
        if (r2 != _rounds.end())
            wakeSpeaker(g, r2.value(), botId);
        return;
    }

    // 群空闲：为这条直达消息开一轮（只叫这一位；群主 → 监督槽）。
    startRound(groupId, QString(), QString(), tr("群内直达消息"), QStringList{botId});
}

QStringList GroupChatController::startRound(const QString& groupId, const QString& fromBotId,
                                            const QString& fromName, const QString& text,
                                            const QStringList& forcedOrder)
{
    const GroupDef* gp = find(groupId);
    if (!gp) return QStringList();
    const GroupDef g = *gp;   // 拷贝：后续 emit 期间外部可能改 _groups

    GroupRound r;
    r.exchangeId = QStringLiteral("grp_")
        + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    r.groupId = groupId;
    r.openerBotId = fromBotId;
    r.openerName = fromName.isEmpty() ? tr("用户") : fromName;
    r.text = text;
    r.startedAt = nowSecs();

    // 本轮发言顺序：admin 模式 = [admin]；everyone 模式 = 全员（validateGroup 已把 admin 排最前）。
    // @mention 的成员追加在后面（本轮结束前没人接话再轮到他们）。规则在 MVGroupTools::roundOrder
    // （纯函数，自检钉住）—— 空顺序 = 没人需要应答，群主在群主主导模式下发不含 @ 的话就是这一支。
    const QStringList order = forcedOrder.isEmpty()
        ? MVGroupTools::roundOrder(g.mode, g.adminBotId, g.members, fromBotId,
                                   mentionedMembers(g, text))
        : [&]() {
              // 指定顺序（成员后台任务完成后的"接着说"回合）：只认本群成员，保序去重；
              // 不摘 fromBotId —— 这一轮就是叫醒它自己。
              QStringList out;
              for (const QString& id : forcedOrder) {
                  if (id.isEmpty() || out.contains(id) || !g.members.contains(id)) continue;
                  out << id;
              }
              return out;
          }();
    const bool parallelRound = MVGroupTools::roundParallel(g.mode);
    // 本轮 worker 并发上限（everyone = 串行，恒为 1）。群主的监督槽不占这个名额。
    r.maxParallel = parallelRound
        ? MVGroupTools::clampMaxParallelBots(g.maxParallelBots) : 1;
    for (const QString& id : order) {
        GroupRoundSlot slot;
        slot.botId = id;
        slot.status = QStringLiteral("waiting");
        // admin（并行）模式里群主不是 worker，而是本轮的监督者：它处理成员完成/失败/@ 群主，
        // 决定下一批活派给谁；它不占 worker 并发名额。
        if (parallelRound && id == g.adminBotId)
            slot.supervisor = true;
        r.turns.append(slot);
    }
    if (r.turns.isEmpty())
        return QStringList();   // 没人需要应答：消息只落房间，不起轮

    const qint64 now = nowSecs();
    r.slotStartedAt = now;
    // 开局唤醒计划：并行 = 群主监督槽 + 至多 maxParallel 位 worker 同时开工（多出来的排队，
    // 有人结算就补位）；串行 = 只唤醒第一位，其余依次推进。判定沿用纯函数的同一套口径。
    QVector<int> wake;
    if (parallelRound) {
        bool supervisorWoken = false;
        int workers = 0;
        for (int i = 0; i < r.turns.size(); ++i) {
            if (r.turns[i].supervisor) {
                if (!supervisorWoken) {
                    wake << i;
                    supervisorWoken = true;
                }
                continue;
            }
            if (workers >= r.maxParallel) continue;
            wake << i;
            ++workers;
        }
    } else {
        wake = MVGroupTools::wakePlan(r.turns.size(), false);
    }
    if (wake.isEmpty())
        return QStringList();   // 防御：排定顺序非空时至少能叫起一位
    for (int idx : wake) {
        r.turns[idx].status = QStringLiteral("speaking");
        r.turns[idx].startedAt = now;
    }
    r.speaking = r.turns[wake.first()].botId;   // 头部状态：仍在说话的第一位（名单见 speakingIds）
    _rounds.insert(groupId, r);
    armWatchdog();
    emitRound(groupId);
    // 唤醒用的是 _rounds 里那一份：本轮从此刻起以它为准
    for (int idx : wake)
        wakeSpeaker(g, _rounds[groupId], r.turns[idx].botId);
    return order;
}

void GroupChatController::emitRound(const QString& groupId)
{
    const auto it = _rounds.constFind(groupId);
    // 找不到 = 本轮刚在 advanceRound 里被 erase：发空对象，前端据此停转圈
    if (it == _rounds.constEnd())
        Q_EMIT roundStateChanged(groupId, QJsonObject());
    else
        Q_EMIT roundStateChanged(groupId, roundJson(it.value()));
}

void GroupChatController::advanceRound(const QString& groupId, const QString& speakerBotId,
                                       const QString& replyText, bool failed)
{
    settleSpeakerTurn(groupId, QString(), speakerBotId, replyText, failed);
}

void GroupChatController::advanceRoundForExchange(const QString& groupId, const QString& exchangeId,
                                                  const QString& speakerBotId,
                                                  const QString& replyText, bool failed)
{
    settleSpeakerTurn(groupId, exchangeId, speakerBotId, replyText, failed);
}

void GroupChatController::settleSpeakerTurn(const QString& groupId, const QString& exchangeId,
                                            const QString& speakerBotId, const QString& replyText,
                                            bool failed)
{
    load();
    auto it = _rounds.find(groupId);
    if (it == _rounds.end()) return;
    GroupRound& r = it.value();
    // 轮次身份校验（带身份调用时）：迟到的收尾属于**已经结束的那一轮**，不能结算到当前轮。
    // 典型场景：看门狗判失败并推进后，那个僵尸会话隔几分钟才把回复交回来 —— 没有这道校验，
    // 它会拿上一轮的文字把新轮次里同名的槽位标成 posted（发言内容串轮）。
    if (!exchangeId.isEmpty() && r.exchangeId != exchangeId)
        return;
    // 陈旧/重复回调静默忽略（幂等）：按**槽位状态**判断，而不是"必须是当前 speaking" ——
    // 并行模式下同一时刻多位成员在说话（speakingIds），逐一回调各自结算。判定细节见下面
    // 状态检查：重复回调时该槽已经结算过，交回的回复不会二次进房间。
    if (speakerBotId.isEmpty()) return;

    // 找该成员本轮可结算的槽位：优先命中**活动**槽（正在说的；或还在排队但仍是头部发言者，
    // 旧口径，保留给看门狗/删成员这类边界推进）。同一成员本轮可能已有已结算的槽（@ 接力 /
    // 用户中途唤醒都会给同一成员再开一槽），按"第一条同成员槽"匹配会把新回合的回复结算到
    // 旧槽上、静默丢弃 —— 新槽照常开工，回复却进不了房间。找不到活动槽就落到第一条同成员
    // 槽，让下面的状态检查按陈旧/重复回调静默忽略（串行下一轮里"上一轮迟到者"的 waiting 槽
    // 不能被它用旧回复结算掉）。
    int slotIdx = -1;
    int firstIdx = -1;
    for (int i = 0; i < r.turns.size(); ++i) {
        if (r.turns[i].botId != speakerBotId) continue;
        if (firstIdx < 0) firstIdx = i;
        const QString s = r.turns[i].status;
        if (s == QLatin1String("speaking")
            || (s == QLatin1String("waiting") && r.speaking == speakerBotId)) {
            slotIdx = i;
            break;
        }
    }
    if (slotIdx < 0) slotIdx = firstIdx;
    if (slotIdx < 0) return;
    const QString st = r.turns[slotIdx].status;
    // 可接受两种：① 该槽正在说 —— 并行模式下同一时刻可以多位在说，各自回调各自结算；
    // ② 该槽还在排队但仍是头部发言者（旧口径，保留给看门狗/删成员这类边界推进）。
    // 其余一律视为陈旧/重复回调静默忽略。
    if (st != QLatin1String("speaking")
        && !(st == QLatin1String("waiting") && r.speaking == speakerBotId))
        return;

    const QString name = memberLabel(speakerBotId);
    // Usage snapshot of this turn ("really started" -> settlement). The round bar's progress chip
    // only lives while the turn runs, so mirror it into the room message: afterwards the history
    // can still answer "how long did that sentence take, how many tools did it call".
    const qint64 slotStartSecs = r.turns[slotIdx].turnStartedAt;
    const int slotTools = r.turns[slotIdx].toolCount;
    const double slotElapsedMs = slotStartSecs > 0
        ? static_cast<double>(qMax<qint64>(0, nowSecs() - slotStartSecs) * 1000) : 0.0;
    const GroupDef* gp = find(groupId);
    if (!gp) {
        _rounds.erase(it);
        Q_EMIT roundStateChanged(groupId, QJsonObject());
        return;
    }
    const GroupDef g = *gp;
    // admin（并行）模式：群主的监督回合由群隐藏会话承担。两种模式都不把群内的完成/
    // 失败事件回投 1:1 —— 群任务只留在群里，1:1 只服务用户。
    const bool adminMode = MVGroupTools::roundParallel(g.mode);

    const QString trimmed = replyText.trimmed();
    if (failed) {
        r.turns[slotIdx].status = QStringLiteral("failed");
        QJsonObject note;
        note[QStringLiteral("role")] = QStringLiteral("system");
        note[QStringLiteral("botId")] = speakerBotId;
        note[QStringLiteral("name")] = name;
        note[QStringLiteral("text")] = tr("「%1」没能发言").arg(name);
        note[QStringLiteral("kind")] = QStringLiteral("note");
        note[QStringLiteral("ts")] = nowSecs();
        // How long it burned before being declared failed (watchdog = "10 min without progress"):
        // the number is the whole point of the note, keep it.
        if (slotElapsedMs > 0) note[QStringLiteral("elapsedMs")] = slotElapsedMs;
        appendMessage(groupId, note, true);
        // 状态机已经放弃这个成员，但它隐藏会话里的回合可能还在跑（看门狗只记账）——
        // 通知宿主真正结束它，否则工作台永远"处理中"，晚到的回复还会串进后面的轮次。
        // 延后一拍发：宿主收到后会 aiStop()，而 aiStop 会同步触发收尾回调 → 又回到
        // settleSpeakerTurn/advanceAfterSettlement，不能让它在本次结算中途重入状态机。
        const QString abandonedGroup = groupId;
        const QString abandonedExchange = r.exchangeId;
        QTimer::singleShot(0, this, [this, abandonedGroup, abandonedExchange, speakerBotId]() {
            Q_EMIT memberTurnAbandoned(abandonedGroup, abandonedExchange, speakerBotId);
        });
    } else if (trimmed.isEmpty()
               || trimmed.compare(QStringLiteral("[PASS]"), Qt::CaseInsensitive) == 0) {
        // [PASS] 不进房间消息流（同 DS Bot）：只在轮次进展里出现。
        // 空回复（工具轮收尾没有正文）同样按"没话说"处理，不落一条空气泡。
        r.turns[slotIdx].status = QStringLiteral("passed");
    } else {
        r.turns[slotIdx].status = QStringLiteral("posted");
        QJsonObject msg;
        msg[QStringLiteral("role")] = QStringLiteral("bot");
        msg[QStringLiteral("botId")] = speakerBotId;
        msg[QStringLiteral("name")] = name;
        msg[QStringLiteral("text")] = trimmed;
        msg[QStringLiteral("kind")] = QStringLiteral("reply");
        msg[QStringLiteral("ts")] = nowSecs();
        // Turn usage snapshot (see slotElapsedMs above): the room keeps what the live chip showed.
        if (slotElapsedMs > 0) msg[QStringLiteral("elapsedMs")] = slotElapsedMs;
        if (slotTools > 0) msg[QStringLiteral("toolCount")] = slotTools;
        appendMessage(groupId, msg, true);
        // @mention 中继：被点名的成员插到本槽位之后（本轮结束前接话，同 DS Bot leads 规则）
        int insertAt = slotIdx + 1;
        // 本轮已被 group_finish 标记完成：这是收尾那一句，里面的 @ 只是称呼，不再唤醒任何人
        // （"完成"之后再拉人开新活自相矛盾；也避免标记完成却还被 @ 中继拖出新槽）。
        const QStringList mentions = r.finished ? QStringList() : mentionedMembers(g, trimmed);
        for (const QString& id : mentions) {
            if (id == speakerBotId) continue;
            // admin 模式里 @ 群主 = 请监督者拍板：不给它插 worker 槽位（它是监督者，
            // 不占并发名额），而是并进它的下一口监督回合。
            if (adminMode && id == g.adminBotId) {
                enqueueSupervisorEvent(groupId,
                    tr("「%1」在发言里 @ 了你：%2").arg(name, trimmed.simplified().left(300)));
                continue;
            }
            // 一位成员在一轮里的发言槽有上限（DS 的 ROOM_TURNS_EACH / ROOM_ADMIN_TURNS_EACH）：
            // 没有它，两位成员互相 @ 就能把一轮拉成无限长。
            // **群主的 @ 不在此列**：那是派活，不是接龙 —— 一轮派几次由群主自己用 group_finish
            // 收口（并行轮里它随时能再指一位空闲成员开工）。上限只约束成员互相 @。
            const int cap = (id == g.adminBotId) ? kMentionSlotsAdmin : kMentionSlotsEach;
            if (speakerBotId != g.adminBotId && slotsOfMember(r, id) >= cap) continue;
            // 去重只认"还没落定"的槽（判定收在纯函数 MVGroupTools::needsMentionSlot，自检钉住）：
            // waiting = 已经排在队里（不再插第二个），speaking = 正在说（它自己的槽结算完就走，
            // 不能靠插槽再排一次）。**已结算的槽（posted/passed/failed）不算重复** —— 那正是
            // "@ 一个本轮已经发过言的人"的常见形态（群主开场把任务说完，成员回一句"@群主 请汇总"）。
            // 旧写法把任意同成员槽都当重复跳过，于是本轮再也没有 waiting 槽，advanceRound 直接
            // 判定"本轮结束"：被 @ 的人永远唤不醒，群里看起来就是"一轮说完集体失声"（真实案例：
            // 老周/麦子 连着 @小柯 请汇总，两条都被吞，用户只能手动再打一句"@小柯 ？"才把它叫起来）。
            QStringList mine;
            for (const GroupRoundSlot& s : r.turns) {
                if (s.botId == id) mine << s.status;
            }
            if (!MVGroupTools::needsMentionSlot(mine)) {
                // 已在排队/正在说：群里会轮到它，无需再插槽。
                continue;
            }
            GroupRoundSlot ns;
            ns.botId = id;
            ns.status = QStringLiteral("waiting");
            ns.byBotId = speakerBotId;
            r.turns.insert(insertAt++, ns);
        }
    }

    // 槽位已结算：还没投喂出去的输入先退回（延后唤醒/被停的回合不能把消息吞掉）。
    // 监督槽里挂起的事件退回挂起表，下一口监督回合重新带上。
    if (r.turns[slotIdx].supervisor && r.turns[slotIdx].turnStartedAt == 0
        && !r.turns[slotIdx].inboxLines.isEmpty())
        _pendingSupervisorLines[groupId] += r.turns[slotIdx].inboxLines;
    requeueSlotInbox(groupId, r.turns[slotIdx]);

    // 落定回执：posted/failed 只留在群内（passed=[PASS]/空回不打扰）。
    // admin 模式并进群主的下一口**监督回合**（群隐藏会话）；everyone 模式由房间本身和
    // 轮末收尾回合承载。两种模式都不再给任何人的 1:1 投完成回执 —— 那会把群任务带出房间、
    // 和用户对话抢上下文，还会把睡觉的 1:1 反复叫醒。
    const QString doneStatus = r.turns[slotIdx].status;
    if (adminMode && speakerBotId != g.adminBotId
        && (doneStatus == QLatin1String("posted") || doneStatus == QLatin1String("failed"))) {
        if (doneStatus == QLatin1String("failed")) {
            enqueueSupervisorEvent(groupId,
                tr("「%1」这一轮没能发言（failed）。需要的话派别人接手，"
                   "或先用 group_read_member_output 看它的实时输出再处置。").arg(name));
        } else if (!trimmed.isEmpty()) {
            enqueueSupervisorEvent(groupId,
                tr("「%1」完成：%2").arg(name, trimmed.simplified().left(400)));
        }
    }
    advanceAfterSettlement(groupId);
}

void GroupChatController::advanceAfterSettlement(const QString& groupId)
{
    auto it = _rounds.find(groupId);
    if (it == _rounds.end()) return;   // 陈旧回调 / 本轮已在别处结束（幂等）
    GroupRound& r = it.value();
    const GroupDef* gp = find(groupId);
    if (!gp) {
        // 群在轮次中途被删：本轮作废（与旧 advanceRound 的防御分支同款）
        _rounds.erase(it);
        Q_EMIT roundStateChanged(groupId, QJsonObject());
        return;
    }
    const GroupDef g = *gp;
    const bool adminMode = MVGroupTools::roundParallel(g.mode);

    // 群主的监督回合：成员一有进展就立刻给群主一口 —— 并行群的"完成即响应"靠这一拍，
    // 不再靠 1:1 回执。群主正说着时事件先攒着，等它结算后再唤醒（同一时刻只有一位监督者）。
    if (adminMode && !r.finished && wakeSupervisorSlot(g, r))
        return;

    // 推进判定走纯函数（自检钉住：并行时"还有人没说完"不能让本轮结束；stopped 槽既不算
    // 排队也不算在说 —— 停止一位卡住的成员不会让本轮悬着）
    QStringList statuses;
    statuses.reserve(r.turns.size());
    for (const GroupRoundSlot& s : r.turns) statuses << s.status;
    int nextIdx = MVGroupTools::firstWaitingIndex(statuses);
    const bool stillSpeaking = MVGroupTools::anySpeaking(statuses);
    if (nextIdx < 0 && !stillSpeaking) {
        if (adminMode) {
            // 收件箱里还有没人接的直达消息：本轮不能结束，否则队列里的活永远等不到开流。
            // 延后一拍开槽（本函数可能在结算栈里，直接 wakeSpeaker 会重入状态机）。
            // 群主已 group_finish（r.finished）= 本轮到此为止，剩下的是下一轮的活。
            if (!r.finished && hasOrphanGroupInbox(g, r)) {
                QStringList pendingMembers;
                for (const QString& id : g.members) {
                    if (!BotMessageRouter::self()->hasGroupPending(groupId, id)) continue;
                    if (!memberActive(r, id)) pendingMembers << id;
                }
                emitRound(groupId);
                for (const QString& id : pendingMembers)
                    scheduleMemberPump(groupId, id);
                armWatchdog();
                return;
            }
            // 防御：监督槽已经接过的挂起事件不会留到这里；本轮已收口时它们也不会再叫醒群主。
            _pendingSupervisorLines.remove(groupId);
        }
        // 群聊收尾（auto wrap-up）：成员都说完、却没人 @ 群主时，别让本轮就地结束 ——
        // 给群主插一个收尾槽，让它"根据大家的发言"汇总/安排下一步（规则收在纯函数
        // MVGroupTools::needsWrapUpTurn，自检钉住）。群主用 group_finish 标记完成、
        // 或已经说了最后一句、或本轮没有成员真正发言时，照旧结束。
        // admin（并行）模式不走这一支：群主是监督者，成员每完成一次就已经被叫醒过，
        // 再补一个"收尾槽"只会让它把同一批结论说两遍。
        QVector<QPair<QString, QString>> slotPairs;
        slotPairs.reserve(r.turns.size());
        for (const GroupRoundSlot& s : r.turns) slotPairs.append(qMakePair(s.botId, s.status));
        if (!adminMode
            && MVGroupTools::needsWrapUpTurn(slotPairs, g.adminBotId, r.finished, r.wrapUps,
                                             kWrapUpMax)) {
            GroupRoundSlot ns;
            ns.botId = g.adminBotId;
            ns.status = QStringLiteral("speaking");
            ns.wrapUp = true;
            ns.startedAt = nowSecs();
            r.turns.append(ns);
            r.wrapUps++;
            r.speaking = ns.botId;
            armWatchdog();
            emitRound(groupId);
            // 唤醒用的是 _rounds 里那一份：emitRound 期间外部可能作废本轮（防御同 startRound）
            auto rit = _rounds.find(groupId);
            if (rit != _rounds.end())
                wakeSpeaker(g, rit.value(), ns.botId);
            return;
        }
        const GroupRound finished = r;   // erase 前拷贝：结束提示要用
        _rounds.erase(it);
        Q_EMIT roundStateChanged(groupId, QJsonObject());   // 空 = 本轮结束（前端停转圈）
        // 用户发起的轮次全员 [PASS]/空回/被停而无一条发言：房间看起来像"没人理"。
        // 补一条系统提示（bot 发起的轮次由发起者自己看房间；有人失败/被停时对应提示已经落了）。
        if (finished.openerBotId.isEmpty()) {
            bool anyPosted = false, anySettledBad = false;
            for (const GroupRoundSlot& s : finished.turns) {
                if (s.status == QLatin1String("posted")) anyPosted = true;
                else if (s.status == QLatin1String("failed")
                         || s.status == QLatin1String("stopped"))
                    anySettledBad = true;
            }
            if (!anyPosted && !anySettledBad)
                appendRoomNote(groupId, tr("本轮结束：没有成员发言。"));
        }
        // 本轮挂起的监督事件随本轮一起作废（成员已被停/本轮已收口，再叫群主没有意义）。
        _pendingSupervisorLines.remove(groupId);
        // 群任务即使结束也只留在群视图里：任何模式都不再向发起者/群主的 1:1 投轮次纪要。
        // 发起者要看结果，用 read_group_chat 读房间；这是双通道"1:1 只服务用户"的收口。
        // 收件箱里还留着的直达消息不属于刚结束的这一轮：各自排在下一拍开新回合
        //（群主 group_finish 只收口本轮，不是让整个群停工）。
        if (adminMode) {
            for (const QString& id : g.members) {
                if (BotMessageRouter::self()->hasGroupPending(groupId, id))
                    scheduleMemberPump(groupId, id);
            }
        }
        // 排队消息：开下一轮
        auto pit = _pendingPosts.find(groupId);
        if (pit != _pendingPosts.end() && !pit.value().isEmpty()) {
            const QJsonObject nxt = pit.value().takeFirst();
            startRound(groupId, nxt.value(QStringLiteral("fromBotId")).toString(),
                       nxt.value(QStringLiteral("fromName")).toString(),
                       nxt.value(QStringLiteral("text")).toString(), QStringList());
        } else {
            // 后台任务续跑队列：群忙期间完成的后台任务在这里补上"接着干"的回合
            //（memberBackgroundDone 在群忙时只记账不插队）。opener 留空 = 用户视角轮；
            // 并行群排队成员同时开工，串行群从第一位依次来。
            auto wit = _pendingBgWakes.find(groupId);
            if (wit != _pendingBgWakes.end() && !wit.value().isEmpty()) {
                const QStringList members = wit.value();
                _pendingBgWakes.remove(groupId);
                startRound(groupId, QString(), QString(),
                           tr("后台任务已完成，请继续未完成的工作。"), members);
            }
        }
        return;
    }

    if (nextIdx < 0) {
        // 并行/停止后：还有成员在说 —— 本轮没结束，只把头部状态挪到还在说话的第一位
        // （被停的槽不再是 speaking，头部若指向它，这里顺势换人）
        for (const GroupRoundSlot& s : r.turns) {
            if (s.status == QLatin1String("speaking")) { r.speaking = s.botId; break; }
        }
        emitRound(groupId);
        return;
    }

    // 唤醒计划走纯函数（自检钉住）：串行只叫队首一位；并行在 maxParallel 以内补位。
    // 群主指令模式整轮都是并行，但 worker 并发是有上限的 —— 满员时排队者等有人结算再补，
    // 不会一次叫起十几位把模型/写锁全占满。群主/监督槽不计入这个名额。
    const int speakingWorkers = workerSpeakingCount(r);
    const QVector<int> wake = MVGroupTools::wakeWaitingPlan(statuses, adminMode,
                                                            r.maxParallel, speakingWorkers);
    if (wake.isEmpty()) {
        // 没人排队，或并发已满（等有人结算）：本轮继续，只刷头部状态。
        emitRound(groupId);
        return;
    }
    r.speaking = r.turns[wake.first()].botId;
    const qint64 now = nowSecs();
    for (int idx : wake) {
        r.turns[idx].status = QStringLiteral("speaking");
        r.turns[idx].startedAt = now;
    }
    emitRound(groupId);
    for (int idx : wake)
        wakeSpeaker(g, r, r.turns[idx].botId);
}

bool GroupChatController::finishRound(const QString& groupId, const QString& botId,
                                      const QString& note, QString* err)
{
    load();
    auto it = _rounds.find(groupId);
    if (it == _rounds.end()) {
        if (err) *err = QStringLiteral("no round is running in this group");
        return false;
    }
    GroupRound& r = it.value();
    // 调用者必须本轮正在发言：群外的会话、或已交稿的成员不该能给房间盖章。
    bool speaking = false;
    for (const GroupRoundSlot& s : r.turns) {
        if (s.botId == botId && s.status == QLatin1String("speaking")) { speaking = true; break; }
    }
    if (!speaking) {
        if (err) *err = QStringLiteral("only a member that is speaking in this round can mark it finished");
        return false;
    }
    // 还有别人在排队/发言：
    //   · 普通成员/主 Bot 盖章 → 拒绝（把别人的成果掐掉太粗暴，等它们说完它自己那一槽
    //     结束时还会有一次收尾机会）；
    //   · **群主** → 说了算。并行轮是群主主持的工作台，"结束就结束"是它的显式决定；
    //     有人卡住时永远不给结束，等于把一轮的收尾权交给最慢的那位。仍在等待/说话的槽位
    //     记 stopped，并让宿主 abort 它们的流（见下面的发送顺序说明）。
    const GroupDef* gp = find(groupId);
    const QString adminId = gp ? gp->adminBotId : QString();
    QStringList busy;
    for (const GroupRoundSlot& s : r.turns) {
        if (s.botId == botId) continue;
        if (s.status == QLatin1String("waiting") || s.status == QLatin1String("speaking"))
            busy << s.botId;
    }
    if (!busy.isEmpty()) {
        if (botId != adminId) {
            if (err) *err = QStringLiteral("other members are still working in this round (%1); "
                                           "let them finish first").arg(memberLabel(busy.first()));
            return false;
        }
        if (r.finished) {
            if (err) *err = QStringLiteral("this round is already marked finished");
            return false;
        }
        r.finished = true;
        for (GroupRoundSlot& s : r.turns) {
            if (s.botId == botId) continue;
            if (s.status == QLatin1String("waiting") || s.status == QLatin1String("speaking")) {
                s.status = QStringLiteral("stopped");
                // 群主显式收口 = 这一刀之后不再有"下一轮"：排队中的直达消息一并作废，
                // 否则轮末的孤儿收件箱检查会把刚停掉的成员又拉起来。
                s.inboxItems.clear();
                s.inboxLines.clear();
                BotMessageRouter::self()->dropGroupInbox(groupId, s.botId);
            }
        }
        // 本轮被群主收口：不再补监督回合，挂起事件作废。
        _pendingSupervisorLines.remove(groupId);
        QStringList labels;
        for (const QString& id : busy) labels << memberLabel(id);
        QString text = tr("「%1」标记本轮完成").arg(memberLabel(botId));
        text += tr("，中止了 %1 位仍在进行中的成员（%2）")
                    .arg(labels.size()).arg(labels.join(tr("、")));
        const QString tail = note.trimmed();
        if (!tail.isEmpty()) text += tr("：%1").arg(tail);
        appendRoomNote(groupId, text + tr("。"));
        emitRound(groupId);
        // 同步发（与 stopMemberTurn 同口径）：槽位已经是 stopped，宿主 abort 引发的收尾
        // 回调在 settleSpeakerTurn 会因"状态不是 speaking/waiting"早退，不会重入状态机；
        // 若延后一拍，下一轮可能已经唤醒同一位成员，这一刀就会砍在新回合上。
        for (const QString& id : busy)
            Q_EMIT groupMemberTurnStopped(groupId, id);
        // 全部槽位已落定 → 无人排队/在说：共用推进口会结束本轮（finished 已置位，不再补收尾）
        advanceAfterSettlement(groupId);
        return true;
    }
    if (r.finished) {
        if (err) *err = QStringLiteral("this round is already marked finished");
        return false;
    }
    r.finished = true;
    // 群主已经拍板收工：这口监督回合说话期间攒下的成员事件不再需要单独回一嘴。
    _pendingSupervisorLines.remove(groupId);
    const QString tail = note.trimmed();
    appendRoomNote(groupId, tail.isEmpty() ? tr("「%1」标记本轮完成。").arg(memberLabel(botId))
                                           : tr("「%1」标记本轮完成：%2").arg(memberLabel(botId), tail));
    emitRound(groupId);
    return true;
}

bool GroupChatController::memberBackgroundDone(const QString& groupId, const QString& botId,
                                               const QString& text)
{
    if (groupId.isEmpty() || botId.isEmpty()) return false;
    load();
    const GroupDef* gp = find(groupId);
    if (!gp) return false;
    const GroupDef g = *gp;
    if (!g.members.contains(botId)) return false;
    const QString label = memberLabel(botId);
    const QString body = text.simplified();
    // 房间留痕：即使群正忙、这一轮不插队，成员下一轮的增量里也会读到这条（它自己不会看到
    // 自己"没读过"的历史被跳过 —— 提示是 note，随 unseenLines 一起投喂）。
    appendRoomNote(groupId, tr("「%1」的后台任务已完成：%2")
                               .arg(label, body.left(400)));
    // 群忙：不插队打断当前轮次（完成回执已经进房间与该成员的隐藏会话），但**必须记账** ——
    // 把成员挂进 _pendingBgWakes，本轮一结束自动给它开一个"接着干"的回合。旧实现直接
    // return false，回执只是躺在房间和隐藏会话里：没有任何机制再开一轮的话，成员永远
    // 不会被唤醒接着干（实测：阿澈 19:40 后台完成，群里挂了轮次，用户 19:50 只能手动
    // @它才动）。
    if (_rounds.contains(groupId)) {
        QStringList& q = _pendingBgWakes[groupId];
        if (!q.contains(botId)) q.append(botId);
        return false;
    }
    // 群空闲：给该成员一个回合，让它接着干。结果只进房间 —— 任何模式都不向 1:1 回投。
    const QStringList woke = startRound(groupId, QString(), label, body.left(300),
                                        QStringList{botId});
    return !woke.isEmpty();
}

void GroupChatController::noteTurnStarted(const QString& groupId, const QString& exchangeId,
                                          const QString& botId)
{
    if (groupId.isEmpty() || botId.isEmpty()) return;
    auto it = _rounds.find(groupId);
    if (it == _rounds.end()) return;
    GroupRound& r = it.value();
    if (!exchangeId.isEmpty() && r.exchangeId != exchangeId) return;
    for (GroupRoundSlot& s : r.turns) {
        if (s.botId != botId) continue;
        // **不能见到第一条同成员槽就 return**：同一成员本轮可能已有已结算的旧槽
        //（@ 接力 / 用户中途唤醒 / 后台任务接着说都会给它再开一槽）。旧写法在这里
        // 直接返回，新槽的 startedAt 永远停在"排到它"的时刻，心跳也打不进去 ——
        // 于是明明一直在跑工具，看门狗照样按 10 分钟判失败（实测：石头被 @ 接力后在
        // 跑工具，16:25:49 却被记成「没能发言」，比它最后一条消息还早）。
        if (s.status != QLatin1String("speaking")) continue;
        const qint64 now = nowSecs();
        s.startedAt = now;      // 看门狗从"真开工"开始计时
        s.turnStartedAt = now;  // 进度 chip 的"已处理 xx"起算点（心跳只刷 startedAt，不动它）
        s.toolCount = 0;        // 新回合（含看门狗重试）工具计数清零
        // prompt 已经落进隐藏会话：直达消息/监督事件视为已投喂，别在延后时又被退回队列。
        s.inboxItems.clear();
        s.inboxLines.clear();
        emitRound(groupId);     // 推给前端：秒表立即起走
        return;
    }
}

void GroupChatController::noteTurnDeferred(const QString& groupId, const QString& exchangeId,
                                           const QString& botId)
{
    if (groupId.isEmpty() || botId.isEmpty()) return;
    auto it = _rounds.find(groupId);
    if (it == _rounds.end()) return;
    GroupRound& r = it.value();
    if (!exchangeId.isEmpty() && r.exchangeId != exchangeId) return;
    for (GroupRoundSlot& s : r.turns) {
        if (s.botId != botId) continue;
        // 同上：跳过已结算的旧槽，只处理这个成员当前**还在排/还在说**的槽
        if (s.status == QLatin1String("speaking") || s.status == QLatin1String("waiting")) {
            // 这次唤醒没开成工：把它取走的消息原样退回队列（下一拍重建 prompt 再取）。
            // 监督事件退回挂起表，监督槽下一拍会把它们重新带上。
            if (s.supervisor && !s.inboxLines.isEmpty())
                _pendingSupervisorLines[groupId] += s.inboxLines;
            requeueSlotInbox(groupId, s);
            s.startedAt = 0;   // 没真开工：交给看门狗下一拍补发（超时仍按 slotStartedAt 兜底）
            s.turnStartedAt = 0;   // 进度 chip 也不开工（重试成功时 noteTurnStarted 会再置上）
            armWatchdog();
            return;
        }
    }
}

void GroupChatController::noteTurnProgress(const QString& groupId, const QString& botId, int addTools)
{
    if (groupId.isEmpty() || botId.isEmpty()) return;
    auto it = _rounds.find(groupId);
    if (it == _rounds.end()) return;
    for (GroupRoundSlot& s : it.value().turns) {
        if (s.botId != botId) continue;
        // 跳过已结算的旧槽（同 noteTurnStarted）：心跳必须打到**当前**那一槽上，否则
        // 看门狗在这个成员真正干活的时候按旧槽的时钟判超时。
        if (s.status != QLatin1String("speaking")) continue;
        s.startedAt = nowSecs();   // 心跳：看门狗从"最后一次进展"起算
        if (addTools > 0) {
            s.toolCount += addTools;   // 轮次条进度 chip："已调用 N 次工具"实时跟进
            emitRound(groupId);
        }
        return;
    }
}

// ── prompt 拼装 ──

QStringList GroupChatController::mentionedMembers(const GroupDef& g, const QString& text) const
{
    // 候选串的提取与裁决收在纯函数里（自检钉住）：中文没有词间空格，"@麦子你们继续"
    // 这种名字后直接跟正文的写法必须唤醒麦子 —— 前缀匹配 + 最长别名优先。
    //
    // 先过一遍"这个 @ 是不是交办"（MVGroupTools::mentionIsHandoff，自检钉住）：群主问用户
    // "要不要我安排 @老周 或 @阿澈 接这个活？"里的 @ 只是**被提及**，不该把老周直接唤醒开工
    // —— 用户还没拍板，成员先动起来了。这一层同时管住 startRound 的排程与 advanceRound 的
    // @ 中继（两处都走这个函数）。
    QStringList candidates;
    for (const MVGroupTools::MentionHit& h : MVGroupTools::mentionHits(text)) {
        if (!MVGroupTools::mentionIsHandoff(text, h.at)) continue;
        candidates << h.name;
    }
    if (candidates.isEmpty()) return QStringList();
    QVector<QPair<QString, QStringList>> roster;
    roster.reserve(g.members.size());
    for (const QString& id : g.members) {
        const BotDef* b = BotRegistry::self()->find(id);
        if (!b) continue;
        roster.append({id, QStringList{b->name, b->displayName, b->personaName}});
    }
    return MVGroupTools::mentionedIds(candidates, roster);
}

void GroupChatController::wakeSpeaker(const GroupDef& g, GroupRound& r, const QString& botId)
{
    if (botId.isEmpty())
        return;
    // 找到本次唤醒的槽（同成员可能已有已结算的旧槽）：只认正在说的那一条。
    int slotIdx = -1;
    for (int i = r.turns.size() - 1; i >= 0; --i) {
        if (r.turns[i].botId == botId && r.turns[i].status == QLatin1String("speaking")) {
            slotIdx = i;
            break;
        }
    }
    // 群隐藏会话的**直达消息**随这一口投喂：先取进槽里（没真正投喂前不丢），
    // 看门狗补发时复用同一批（inboxItems 非空就不再取），延后/被停时 requeue 回去。
    if (slotIdx >= 0 && r.turns[slotIdx].inboxItems.isEmpty()) {
        const QList<BotInboxItem> items =
            BotMessageRouter::self()->takeGroupPending(g.id, botId, /*steerOnly=*/false);
        if (!items.isEmpty()) {
            GroupRoundSlot& slot = r.turns[slotIdx];
            slot.inboxItems = items;
            for (const BotInboxItem& it : items) {
                QString from = it.fromBotName.trimmed();
                if (from.isEmpty()) from = it.fromBotId.isEmpty() ? tr("用户") : memberLabel(it.fromBotId);
                slot.inboxLines << tr("[直达消息] %1：%2")
                                       .arg(from, it.text.simplified().left(600));
            }
        }
    }
    // 顺序与 DS Bot 一致（groups.js:339 拼 → :195 推）：先用当前游标拼增量，拼完再把游标推到最新。
    // 串行时唤醒到交稿之间不会有别的行进来，所以此刻推游标 == 它发言结束时推；并行时各成员
    // 几乎同时被唤醒，先拼的拿到的是"轮到它开工"的瞬间快照 —— 这正是并行要的语义（互不等候），
    // 谁后说完谁的通话记录就多带一点别人的结论，不多展开。
    const QString prompt = buildTurnPrompt(g, r, botId);
    // 图片必须在 markSeen **之前**取：markSeen 会把游标推到最新，之后 unseenImages 就什么都看不到了
    const QJsonArray imgs = unseenImages(g.id, botId);
    markSeen(g.id, botId);
    Q_EMIT botTurnRequested(g.id, r.exchangeId, botId, prompt, imgs);
}

QString GroupChatController::buildTurnPrompt(const GroupDef& g, const GroupRound& r,
                                             const QString& botId) const
{
    loadMessages(g.id);
    QStringList roster;
    for (const QString& id : g.members) {
        QString label = memberLabel(id);
        if (id == g.adminBotId) label += tr("（群管理）");
        if (id == botId) label += tr("（你）");
        roster << label;
    }

    const int textLimit = limitFromConfig(MVGroupTools::GroupLimit::TextLimit,
                                          "groupPromptTextLimit");
    auto formatLine = [this, textLimit](const QJsonObject& m) {
        QString who = m.value(QStringLiteral("name")).toString();
        if (who.isEmpty())
            who = m.value(QStringLiteral("role")).toString() == QLatin1String("user")
                ? tr("用户") : tr("系统");
        const QString t = MVGroupTools::clipPromptText(
            m.value(QStringLiteral("text")).toString().simplified(), textLimit);
        // 行首带 [#seq]：一是让模型能按序号引用（group_post 的 quote），二是给"删除影响上下文"
        // 提供锚点 —— 宿主按 [#seq] 把已投喂的该行从成员隐藏会话里抹掉（见 onGroupMessageDeleted）。
        QString line = QStringLiteral("[#%1] %2: %3")
                           .arg(static_cast<qint64>(m.value(QStringLiteral("seq")).toDouble()))
                           .arg(who, t);
        // 本条带图：正文行末尾标一下 —— 图片是以 image_url content block 随这条一起进的请求，
        // 没有这个标记，成员看到图却对不上是哪句话带的（尤其一轮里多条消息都带图时）。
        const int imgN = m.value(QStringLiteral("images")).toArray().size();
        if (imgN > 0) line += tr(" ［附 %1 张图片］").arg(imgN);
        // 引用内联：被引正文随本条一起进上下文（原消息滑出增量窗口、甚至已被删，也照常呈现）
        const qint64 qs = static_cast<qint64>(m.value(QStringLiteral("quoteSeq")).toDouble());
        if (qs > 0) {
            const QString qn = m.value(QStringLiteral("quoteName")).toString();
            const QString qt = MVGroupTools::clipPromptText(
                m.value(QStringLiteral("quoteText")).toString().simplified(), textLimit);
            line += QStringLiteral(" ↳引用[#%1] %2: %3").arg(qs).arg(qn, qt);
        }
        return line;
    };

    // 增量投喂（DS 的 unseenLines）：只喂这位成员还没读过的行 —— 首见/常规条数 = 设置 → Bot
    // → 群聊上下文（默认 12 / 24），它自己说过的话不重复喂（那些已在它的隐藏会话历史里）。
    const QJsonArray delta = unseenLines(g.id, botId);
    qint64 firstDelta = latestSeq(g.id) + 1;
    if (!delta.isEmpty())
        firstDelta = static_cast<qint64>(
            delta.first().toObject().value(QStringLiteral("seq")).toDouble());
    // 增量窗口之前的最近几行当背景（DS 的 ROOM_EARLIER_MAX=8）：增量被截断时对话也接得上
    QStringList earlier;
    const QJsonArray arr = _messages.value(g.id);
    for (const QJsonValue& v : arr) {
        const QJsonObject m = v.toObject();
        if (static_cast<qint64>(m.value(QStringLiteral("seq")).toDouble()) >= firstDelta) continue;
        earlier << formatLine(m);
    }
    while (earlier.size() > kPromptEarlierMax) earlier.removeFirst();
    QStringList fresh;
    for (const QJsonValue& v : delta) fresh << formatLine(v.toObject());

    QStringList progress;
    for (const GroupRoundSlot& s : r.turns) {
        if (s.status == QLatin1String("waiting")) continue;   // 排队中的不算"进展"
        QString n = memberLabel(s.botId);
        if (s.supervisor) n += tr("（监督）");
        QString st;
        if (s.status == QLatin1String("speaking")) {
            // 正在说的也报（并行时尤其重要：谁在说、说到哪了，后面被唤醒的人一眼看到）
            st = s.toolCount > 0 ? tr("正在发言（已调用 %1 次工具）").arg(s.toolCount)
                                 : tr("正在发言");
        } else if (s.status == QLatin1String("posted")) {
            st = tr("已发言");
        } else if (s.status == QLatin1String("passed")) {
            st = QStringLiteral("[PASS]");
        } else if (s.status == QLatin1String("stopped")) {
            st = tr("已被停止");
        } else {
            st = tr("发言失败");
        }
        progress << QStringLiteral("%1：%2").arg(n, st);
    }

    QString p = tr("[群聊 · %1] 你正在以「%2」的身份参加多人群聊。")
                    .arg(g.name, memberLabel(botId)) + QLatin1Char('\n');
    if (!g.notice.trimmed().isEmpty())
        p += tr("群规：%1").arg(g.notice.trimmed()) + QLatin1Char('\n');
    p += tr("成员：%1").arg(roster.join(QStringLiteral("、")) + QStringLiteral("\n\n"));
    if (!earlier.isEmpty())
        p += tr("—— 更早的群消息 ——") + QLatin1Char('\n')
             + earlier.join(QLatin1Char('\n')) + QStringLiteral("\n\n");
    if (!fresh.isEmpty())
        p += tr("—— 你不在场以来的新消息 ——") + QLatin1Char('\n')
             + fresh.join(QLatin1Char('\n')) + QStringLiteral("\n\n");
    if (!progress.isEmpty())
        p += tr("—— 本轮进展 ——") + QLatin1Char('\n') + progress.join(QStringLiteral("；"))
             + QStringLiteral("\n\n");
    // 本次唤醒对应的活动槽：监督回合 / 直达消息都挂在槽上（同一成员本轮可能有多个旧槽，
    // 只认正在说的那一条）。
    const GroupRoundSlot* mySlot = nullptr;
    for (const GroupRoundSlot& s : r.turns) {
        if (s.botId == botId && s.status == QLatin1String("speaking")) mySlot = &s;
    }
    if (mySlot && !mySlot->inboxLines.isEmpty()) {
        p += tr("—— 直达 / 监督消息 ——") + QLatin1Char('\n')
             + mySlot->inboxLines.join(QLatin1Char('\n')) + QStringLiteral("\n\n");
    }
    // 这一槽是不是自动收尾（advanceAfterSettlement 给群主插的那一槽）：要换一套说法 ——
    // 收尾不是"接着派活"，而是"根据大家刚说完的内容给结论/安排下一步"。
    bool wrapUpTurn = false;
    for (const GroupRoundSlot& s : r.turns) {
        if (s.botId == botId && s.wrapUp && s.status == QLatin1String("speaking")) {
            wrapUpTurn = true;
            break;
        }
    }
    // 群主的"本轮开工方式"决定权：比如把互不依赖的活同时派出去（更快），后面有人还没轮到
    // 就会一起开工；要接力/互评的活保持 false。只影响本轮，群设置不动。
    // 成员卡住时的处置口一并交代：先读实时输出（group_read_member_output），确认卡死再用
    // group_stop_member 停掉它 —— 停完房间会留提示，群主接着发一条消息说明情况/安排接手。
    const bool supervisorTurn = mySlot && mySlot->supervisor;
    if (botId == g.adminBotId && !MVGroupTools::roundParallel(g.mode)) {
        // 全员轮流（串行）群：群主只是名册里的第一位，没有监督回合，按收尾/普通发言走。
        p += tr("你是本群群管理：本群是全员轮流模式（串行），按名册顺序一次一位。"
                "成员疑似卡住时用 group_read_member_output 查看它的实时输出，确认卡死就用 "
                "group_stop_member 停掉它的发言，然后继续发言说明情况或安排别人接手。"
                "成员反复带着错误结论干活（停了又犯）：group_reset_context 重置它对本群的"
                "上下文让它从零再来（房间消息保留；重置后要在群里给它补一句要点）。"
                "整件事已经做完、或你要提前收工：调用 group_finish 标记本轮完成。")
             + QLatin1Char('\n');
    } else if (supervisorTurn) {
        // 并行群的群主 = 监督者：成员每有一次进展就被叫醒一次，由它决定"继续派 / 收口"。
        // 这是"每个并行 Bot 完成后及时得到响应、而不是死等"的落点。
        p += tr("你是本群群主 / 监督者：本群是群主指令模式（并行），你不占成员并发名额。"
                "每当有成员完成、失败，或在发言里 @ 你，你都会被叫醒——不必等这一轮结束。"
                "现在决定下一步：\n"
                "· 继续派活：直接说出任务，并用 @成员名 点名（被点的人立刻开工；同时最多 %1 位"
                "在干，多出来的自动排队，有人做完就补位）；\n"
                "· 只想把任务私下交给某位成员、不打扰房间：调用 group_assign（它忙就把消息排进"
                "它的队列，空闲就立刻开工，结果照常出现在群里）；\n"
                "· 全部完成：调用 group_finish 标记本轮完成，然后只回复 [PASS]；\n"
                "· 只是在等用户拍板：直接问用户，不要 @ 成员。\n"
                "成员疑似卡住：group_read_member_output 看实时输出，确认卡死再用 "
                "group_stop_member；成员反复跑偏可用 group_reset_context 重置它对本次任务的"
                "理解。")
             .arg(r.maxParallel) + QLatin1Char('\n');
    } else if (mySlot && mySlot->direct) {
        p += tr("—— 直达任务 ——\n"
                "这条任务是群主直接交给你的（没有在房间里公开）。做完把结果照常发到群里；"
                "需要谁接手就 @成员名。完成这一项后不用自己再找活，等群主或用户的下一条指令。")
             + QLatin1Char('\n');
    }
    if (wrapUpTurn) {
        p += tr("—— 收尾发言 ——\n成员本轮都已经说完（没人再 @ 你）。现在轮到你根据大家刚才的"
                "发言收尾：给出汇总结论、验收结果，或指出还差什么。\n"
                "· 已经全部完成、你也没有要补充的：调用 group_finish 标记完成，然后只回复 [PASS]；\n"
                "· 还有下一步：直接说，并用 @成员名 把活交给该做的人（会立刻唤醒 TA 开工）；\n"
                "· 只是要问用户：不要 @ 成员，直接问。")
             + QLatin1Char('\n');
        // 第二次收尾 = 上一次"没说话也没标记完成"，这一轮必须给个明确答复（stop 的显式口）。
        if (r.wrapUps >= 2)
            p += tr("注意：你上一轮既没有回复内容、也没有调用 group_finish 标记完成。本轮请给出"
                    "明确结论 —— 确实完成就调用 group_finish（可以只回复 [PASS]），没完成就说清"
                    "还差什么并 @ 对应成员。这是本轮最后一次收尾发言。")
                 + QLatin1Char('\n');
    }
    p += (supervisorTurn
              ? tr("现在轮到你发言（群主监督回合；本轮触发消息：%1）。")
              : tr("现在轮到你发言（本轮触发消息：%1）。"))
             .arg(r.text.simplified().left(300))
         + QLatin1Char('\n');
    p += tr("只输出你要发到群里的正文（不要加名字前缀）；没有要补充的就只回复 [PASS]；"
            "要把发言权交给某位成员就用 @成员名 提及 —— 这会**立刻**唤醒 TA 开工；"
            "只是在向用户征询或提议（例如「要不要让 @某人 做？」）时不要 @，直接问用户，"
            "否则被 @ 的人会在用户拍板之前就动起来。");
    return p;
}

// ── 维护 ──

void GroupChatController::pruneMissingBots()
{
    load();
    bool changed = false;
    for (GroupDef& g : _groups) {
        QStringList keep;
        QStringList removed;
        for (const QString& id : g.members) {
            if (BotRegistry::self()->find(id)) keep << id;
            else removed << id;
        }
        // bot 已被删除：成员会话（文件 + 会话库行）一并清掉，免得库里的旧上下文悬空
        for (const QString& id : removed)
            removeMemberSessionFiles(g.id, id);
        if (keep.size() != g.members.size()) {
            g.members = keep;
            changed = true;
            // 离开群的成员连游标一起丢（DS roster.js:343）：再进来是"第一次发言"的视角
            auto sit = _seen.find(g.id);
            if (sit != _seen.end()) {
                const QStringList stale = sit.value().keys();
                for (const QString& id : stale) {
                    if (!keep.contains(id)) sit.value().remove(id);
                }
            }
        }
        if (!keep.contains(g.adminBotId)) {
            g.adminBotId = keep.isEmpty() ? QString() : keep.first();
            changed = true;
        }
    }
    if (changed) {
        save();
        Q_EMIT groupListChanged();
    }
    // 正卡在已删 bot 身上的轮次：把它的**活动槽**（speaking / waiting）都判失败再推进一次，
    // 别让整个群等一个不存在的成员。waiting 槽以前漏在外：advanceRound 只接受"正在说"或
    // "仍是头部发言者"的槽，被删成员的 waiting 槽既结算不掉、wakeSpeaker 又叫不出任何会话，
    // 本轮会一直挂着直到看门狗超时（用户看到的是群聊停在那里不动）。
    const QStringList ids = _rounds.keys();
    for (const QString& gid : ids) {
        auto it = _rounds.find(gid);
        if (it == _rounds.end()) continue;
        GroupRound& r = it.value();
        QString exchangeId = r.exchangeId;
        QStringList speakingGone;   // 需要在宿主侧真正结束会话/流的（原来正在说）
        QStringList failedNames;
        for (GroupRoundSlot& s : r.turns) {
            if (s.status != QLatin1String("speaking") && s.status != QLatin1String("waiting"))
                continue;
            if (BotRegistry::self()->find(s.botId)) continue;
            if (s.status == QLatin1String("speaking")) speakingGone << s.botId;
            s.status = QStringLiteral("failed");
            failedNames << memberLabel(s.botId);
        }
        if (failedNames.isEmpty()) continue;
        for (const QString& name : failedNames)
            appendRoomNote(gid, tr("「%1」没能发言").arg(name));
        // 与 settleSpeakerTurn 的 failed 分支同口径：延后一拍通知宿主，别在结算中途重入状态机。
        for (const QString& botId : speakingGone) {
            QTimer::singleShot(0, this, [this, gid, exchangeId, botId]() {
                Q_EMIT memberTurnAbandoned(gid, exchangeId, botId);
            });
        }
        advanceAfterSettlement(gid);
    }
}

void GroupChatController::armWatchdog()
{
    if (!_watchdog.isActive()) _watchdog.start();
}

void GroupChatController::onWatchdog()
{
    const qint64 now = nowSecs();
    const QStringList ids = _rounds.keys();
    for (const QString& gid : ids) {
        auto it = _rounds.find(gid);
        if (it == _rounds.end()) continue;
        // 唤醒曾被"会话忙"挡下的槽（noteTurnDeferred 把 startedAt 清成 0 = 还没真开工）：
        // 补发一次唤醒。与看门狗同频（60 s 一拍），补发仍被挡就下一拍再来；已到最后超时的
        // 槽不补发，直接走下面的失败推进 —— 补发不能把卡群的无底等待拉长。
        QStringList deferred;
        for (const GroupRoundSlot& s : it.value().turns) {
            if (s.status != QLatin1String("speaking")) continue;
            if (s.startedAt != 0) continue;
            if (now - it.value().slotStartedAt >= kSlotTimeoutSecs) continue;
            deferred << s.botId;
        }
        for (const QString& botId : deferred) {
            const GroupDef* gp = find(gid);
            if (!gp) break;
            const GroupDef g = *gp;           // 拷贝：唤醒期间外部可能改 _groups
            auto rit = _rounds.find(gid);     // emit 可能重入，引用重新取
            if (rit == _rounds.end()) break;
            wakeSpeaker(g, rit.value(), botId);
        }
        it = _rounds.find(gid);               // 唤醒可能重入状态机：迭代器重新取
        if (it == _rounds.end()) continue;
        // 单个成员卡死（宿主没起流/流中断没回调）：按失败推进，群不能永久卡住。
        // 逐槽计时：并行发言时每位成员各有一口钟，不能拿本轮第一次唤醒的时刻判所有人。
        QStringList overdue;
        for (const GroupRoundSlot& s : it.value().turns) {
            if (s.status != QLatin1String("speaking")) continue;
            const qint64 since = s.startedAt > 0 ? s.startedAt : it.value().slotStartedAt;
            if (now - since >= kSlotTimeoutSecs) overdue << s.botId;
        }
        // 逐个推进：advanceRound 可能把本轮结算掉（引用失效），所以按 botId 重新查
        for (const QString& botId : overdue)
            advanceRound(gid, botId, QString(), true);
    }
    if (_rounds.isEmpty()) _watchdog.stop();
}

// ── QWebChannel 桥 ──

bool GroupChatController::addOrUpdateGroupJson(const QJsonObject& def)
{
    const QString id = def.value(QStringLiteral("id")).toString().trimmed();
    if (id.isEmpty()) {
        QStringList members;
        for (const auto& v : def.value(QStringLiteral("members")).toArray()) {
            const QString mid = v.toString();
            if (!mid.isEmpty()) members << mid;
        }
        QString err;
        const QString newId = createGroup(def.value(QStringLiteral("name")).toString(), members,
                                          def.value(QStringLiteral("adminBotId")).toString(),
                                          def.value(QStringLiteral("mode")).toString(),
                                          def.value(QStringLiteral("workDir")).toString(), &err);
        if (newId.isEmpty())
            return false;
        // 新建表单若带了群规/并发上限，一并写入（工作目录是建群入参，createGroup 已经落好）
        if (def.contains(QStringLiteral("notice"))
            || def.contains(QStringLiteral("maxParallelBots"))) {
            QJsonObject patch;
            patch[QStringLiteral("notice")] = def.value(QStringLiteral("notice"));
            patch[QStringLiteral("maxParallelBots")] =
                def.value(QStringLiteral("maxParallelBots"));
            QString err2;
            updateGroup(newId, patch, &err2);
        }
        return true;
    }
    QString err;
    return updateGroup(id, def, &err);
}

bool GroupChatController::postMessageJson(const QString& groupId, const QString& text,
                                          qint64 quoteSeq, const QString& imagesJson)
{
    QJsonArray images;
    if (!imagesJson.trimmed().isEmpty()) {
        const QJsonDocument doc = QJsonDocument::fromJson(imagesJson.toUtf8());
        if (doc.isArray()) images = doc.array();
    }
    QStringList woke;
    if (!post(groupId, QString(), QString(), text, &woke, quoteSeq, images).isEmpty())
        return false;
    // 没有任何成员需要接话（异常配置：群主已被移出成员等，admin 模式的顺序会是空的）：
    // 不给反馈的话用户看到的就是"发了消息没人理"。如实说明并给出自救办法。
    // 正常配置下用户发言至少唤醒群主，不会走到这里。
    if (woke.isEmpty())
        appendRoomNote(groupId, tr("没有成员需要接话 —— 试试 @某位成员点名，或在群设置里检查成员与群主。"));
    return true;
}
