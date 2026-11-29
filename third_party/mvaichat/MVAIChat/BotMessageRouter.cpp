#include "BotMessageRouter.h"

#include "BotDef.h"
#include "BotRegistry.h"
#include "Config.hpp"

#include <QDateTime>
#include <QJsonObject>
#include <QUuid>

namespace {

// Hard stops against bot-to-bot chatter burning tokens (docs/personal-agent/03-Phase2 §7):
// - cycle guard: a bot that already received a message in this exchange cannot receive
//   another. This is what stops A->B->A->B — at the **third** send, not after 3 hops.
// - hop cap: at most 3 delivered messages in a chain of *distinct* recipients
//   (A->B->C->D is allowed; D->E is the refused 4th send). The exchange ends when the
//   answering turn ends (endExchangeFor), so a later fresh message starts a new chain.
constexpr int kMaxHop = 3;

// Activity log body preview: the panel shows "what was handed over", the full text stays
// in the recipient's chat. Truncating at record time bounds the ring buffer's memory.
constexpr int kMaxActivityText = 400;

// Unread cap: default and range live in BotInbox.h next to the policy helper (so the
// self-test exercises the same threshold the router enforces), but the value itself is a
// user setting (Settings → Bot / configuration key "botInboxMaxUnread"). Read + clamp on
// every deliver: the settings page writes raw strings, a hand-edited config file can hold
// anything, and the read is a cheap in-process config lookup.
int unreadLimitFromConfig()
{
    Configuration cfg(QStringLiteral("textEditor"), true);
    return MVBotInbox::clampUnreadLimit(cfg.getInt32(
        QStringLiteral("botInboxMaxUnread"), MVBotInbox::kDefaultMaxUnreadRequests));
}

QString groupKey(const QString& botId, const QString& groupId)
{
    return botId + QLatin1Char('\n') + groupId;
}

} // namespace

BotMessageRouter* BotMessageRouter::self()
{
    static BotMessageRouter* inst = new BotMessageRouter;
    return inst;
}

BotMessageRouter::BotMessageRouter(QObject* parent)
    : QObject(parent)
{
}

QString BotMessageRouter::deliver(const BotInboxItem& itemIn)
{
    BotInboxItem item = itemIn;

    if (item.text.trimmed().isEmpty())
        return QStringLiteral("message_bot: \"message\" is empty");
    if (item.toBotId.isEmpty())
        return QStringLiteral("message_bot: unknown target bot (use list_bots for exact names)");
    if (!BotRegistry::self()->find(item.toBotId))
        return QStringLiteral("message_bot: no bot with that id (it may have been removed)");
    if (!item.fromBotId.isEmpty() && item.fromBotId == item.toBotId)
        return QStringLiteral("message_bot refused: cannot message yourself");

    // Unread guard (DS Bot MAX_UNREAD_REQUESTS): a bot that is not reading its inbox must
    // not be handed unbounded work. Checked before the exchange trace is touched, so a
    // refused send does not consume hop quota. reply_to "user" still counts — the
    // target has genuinely not read it yet. The cap is the user-set "botInboxMaxUnread"
    // (clamped to 1..1000; default 10).
    const int unread = item.groupId.isEmpty()
        ? pendingCount(item.toBotId)
        : groupPendingCount(item.groupId, item.toBotId);
    const int unreadLimit = unreadLimitFromConfig();
    if (MVBotInbox::unreadLimitReached(unread, unreadLimit))
        return QStringLiteral(
            "message_bot refused: %1 already has %2 unread bot messages queued (limit %3); "
            "it has not worked through them yet. Consider stop_bot instead of piling on more "
            "work.")
            .arg(item.toBotId).arg(unread).arg(unreadLimit);

    // 群收件箱（group_assign/群内交接）是单向投递，不走 1:1 的 exchange 链：
    // 没有 _activeExchange 宿主，造了 trace 也没人清理。
    if (item.groupId.isEmpty()) {
        if (item.exchangeId.isEmpty()) {
            item.exchangeId = QStringLiteral("exc_")
                + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
        }

        QStringList& trace = _exchangeTrace[item.exchangeId];
        item.hop = trace.size();
        if (item.hop >= kMaxHop) {
            // 不在这里清 trace：本 exchange 的跳数上限就是硬上限。要重新开始一条链，
            // 结束当前回合后 endExchangeFor 会释放 exchange，下一条消息自然拿到新 id。
            return QStringLiteral(
                "message_bot refused: this exchange (id %1) already chained %2 hops — "
                "finish this turn; your next message starts a new exchange")
                .arg(item.exchangeId).arg(item.hop);
        }
        if (trace.contains(item.toBotId)) {
            return QStringLiteral(
                "message_bot refused: %1 already took part in exchange %2 (loop guard) — "
                "finish this turn; your next message starts a new exchange")
                .arg(item.toBotId, item.exchangeId);
        }
        trace << item.toBotId;
    }
    item.enqueuedAt = QDateTime::currentSecsSinceEpoch();

    if (item.groupId.isEmpty()) {
        _inboxes[item.toBotId].append(item);
        recordActivity(item);
        Q_EMIT botInboxChanged(item.toBotId);
        Q_EMIT botMessaged(item.fromBotId, item.toBotId, item.audienceUser,
                           item.replyToSessionId);
        Q_EMIT botWakeRequested(item.toBotId);
    } else {
        _groupInboxes[groupKey(item.toBotId, item.groupId)].append(item);
        recordActivity(item);
        Q_EMIT botInboxChanged(item.toBotId);
        // 群消息没有"寄回哪个对话"的概念（房间就是会场），回信地址一律给空。
        Q_EMIT botMessaged(item.fromBotId, item.toBotId, item.audienceUser, QString());
        Q_EMIT groupBotWakeRequested(item.groupId, item.toBotId);
    }
    return QString();
}

void BotMessageRouter::recordActivity(const BotInboxItem& item)
{
    ActivityItem a;
    a.ts = item.enqueuedAt;
    a.exchangeId = item.exchangeId;
    a.fromBotId = item.fromBotId;
    a.fromBotName = item.fromBotName;
    a.toBotId = item.toBotId;
    a.groupId = item.groupId;
    // Panel width is limited, so keep only the opening of the body: the user wants to see
    // what was handed over, not the whole text (the full message lives in the recipient's
    // conversation). Truncating here rather than at render time keeps the memory bound
    // deterministic.
    a.text = item.text.size() > kMaxActivityText
        ? item.text.left(kMaxActivityText) + QStringLiteral("…")
        : item.text;
    a.audienceUser = item.audienceUser;
    a.hop = item.hop;
    _activity.prepend(a);
    while (_activity.size() > kMaxActivity)
        _activity.removeLast();
    Q_EMIT botActivityChanged();
}

QJsonArray BotMessageRouter::recentActivity(int limit) const
{
    const int n = qBound(1, limit, kMaxActivity);
    QJsonArray arr;
    const int count = qMin(n, _activity.size());
    for (int i = 0; i < count; ++i) {
        const ActivityItem& a = _activity.at(i);
        // Resolve names against the **current** bots.json (load is idempotent, no disk IO):
        // renames show up in the log, and a deleted bot falls back to the name captured at
        // delivery time (then to its id).
        const auto nameOf = [](const QString& id, const QString& fallback) {
            const BotDef* b = BotRegistry::self()->find(id);
            if (!b) return fallback;
            return b->displayName.isEmpty() ? b->name : b->displayName;
        };
        QJsonObject o;
        o[QStringLiteral("ts")] = a.ts;
        o[QStringLiteral("exchangeId")] = a.exchangeId;
        o[QStringLiteral("fromBotId")] = a.fromBotId;
        o[QStringLiteral("fromBotName")] = nameOf(a.fromBotId, a.fromBotName);
        o[QStringLiteral("toBotId")] = a.toBotId;
        o[QStringLiteral("toBotName")] = nameOf(a.toBotId, a.toBotId);
        o[QStringLiteral("groupId")] = a.groupId;
        o[QStringLiteral("audience")] = a.audienceUser
            ? QStringLiteral("user") : QStringLiteral("bot");
        o[QStringLiteral("hop")] = a.hop;
        o[QStringLiteral("text")] = a.text;
        arr.append(o);
    }
    return arr;
}

QList<BotInboxItem> BotMessageRouter::takePending(const QString& botId, bool steerOnly)
{
    const auto it = _inboxes.find(botId);
    if (it == _inboxes.end() || it->isEmpty())
        return {};

    // The split rule lives in BotInbox.h (MVBotInbox::splitForDrain): idle drain takes
    // everything ("queue" included, because a fresh turn reads both), mid-turn drain takes
    // only "now" messages and leaves "queue" ones for the bot's next idle turn.
    QList<BotInboxItem> items;
    QList<BotInboxItem> rest;
    MVBotInbox::splitForDrain(*it, steerOnly, &items, &rest);
    if (items.isEmpty())
        return {};
    if (rest.isEmpty())
        _inboxes.erase(it);
    else
        *it = rest;

    _activeExchange[botId] = items.last().exchangeId;
    Q_EMIT botInboxChanged(botId);
    return items;
}

QList<BotInboxItem> BotMessageRouter::takeGroupPending(const QString& groupId,
                                                       const QString& botId, bool steerOnly)
{
    if (groupId.isEmpty() || botId.isEmpty()) return {};
    const QString key = groupKey(botId, groupId);
    const auto it = _groupInboxes.find(key);
    if (it == _groupInboxes.end() || it->isEmpty())
        return {};

    QList<BotInboxItem> items;
    QList<BotInboxItem> rest;
    MVBotInbox::splitForDrain(*it, steerOnly, &items, &rest);
    if (items.isEmpty())
        return {};
    if (rest.isEmpty())
        _groupInboxes.erase(it);
    else
        *it = rest;

    Q_EMIT botInboxChanged(botId);
    return items;
}

void BotMessageRouter::requeueGroup(const QString& groupId, const QString& botId,
                                    const QList<BotInboxItem>& items)
{
    if (groupId.isEmpty() || botId.isEmpty() || items.isEmpty())
        return;
    QList<BotInboxItem>& inbox = _groupInboxes[groupKey(botId, groupId)];
    for (int i = items.size() - 1; i >= 0; --i)
        inbox.prepend(items.at(i));
    Q_EMIT botInboxChanged(botId);
}

bool BotMessageRouter::hasGroupPending(const QString& groupId, const QString& botId) const
{
    if (groupId.isEmpty() || botId.isEmpty()) return false;
    return !_groupInboxes.value(groupKey(botId, groupId)).isEmpty();
}

int BotMessageRouter::groupPendingCount(const QString& groupId, const QString& botId) const
{
    if (groupId.isEmpty() || botId.isEmpty()) return 0;
    return _groupInboxes.value(groupKey(botId, groupId)).size();
}

void BotMessageRouter::dropGroupInbox(const QString& groupId, const QString& botId)
{
    if (groupId.isEmpty()) return;
    if (!botId.isEmpty()) {
        if (_groupInboxes.remove(groupKey(botId, groupId)) > 0)
            Q_EMIT botInboxChanged(botId);
        return;
    }
    const QString suffix = QLatin1Char('\n') + groupId;
    for (auto it = _groupInboxes.begin(); it != _groupInboxes.end();) {
        if (it.key().endsWith(suffix)) it = _groupInboxes.erase(it);
        else ++it;
    }
}

bool BotMessageRouter::hasPending(const QString& botId) const
{
    return !_inboxes.value(botId).isEmpty();
}

void BotMessageRouter::dropInbox(const QString& botId)
{
    if (botId.isEmpty())
        return;
    const bool had = _inboxes.remove(botId) > 0;
    endExchangeFor(botId);
    // 群隐藏会话的队列也属于这个 bot：身份没了，没人再来取。
    const QString prefix = botId + QLatin1Char('\n');
    for (auto it = _groupInboxes.begin(); it != _groupInboxes.end();) {
        if (it.key().startsWith(prefix)) it = _groupInboxes.erase(it);
        else ++it;
    }
    if (had)
        Q_EMIT botInboxChanged(botId);
}

void BotMessageRouter::requeue(const QString& botId, const QList<BotInboxItem>& items)
{
    if (botId.isEmpty() || items.isEmpty())
        return;
    QList<BotInboxItem>& inbox = _inboxes[botId];
    // 倒序 prepend 才保持原来的先后（同一批里早到的还在前面）
    for (int i = items.size() - 1; i >= 0; --i)
        inbox.prepend(items.at(i));
    Q_EMIT botInboxChanged(botId);
}

QString BotMessageRouter::pendingOriginSession(const QString& botId) const
{
    // 取最近一条带 origin 的：唤醒是"这一批里最新那条"驱动的，用最旧的会把收件人
    // 带回一个早就翻篇的对话。
    const QList<BotInboxItem> inbox = _inboxes.value(botId);
    for (int i = inbox.size() - 1; i >= 0; --i) {
        if (!inbox.at(i).originSessionId.isEmpty())
            return inbox.at(i).originSessionId;
    }
    return QString();
}

int BotMessageRouter::pendingCount(const QString& botId) const
{
    return _inboxes.value(botId).size();
}

QJsonArray BotMessageRouter::pendingJson(const QString& botId) const
{
    QJsonArray arr;
    const auto items = _inboxes.value(botId);
    for (const auto& item : items) {
        QJsonObject o;
        o[QStringLiteral("exchangeId")] = item.exchangeId;
        o[QStringLiteral("fromBotId")] = item.fromBotId;
        o[QStringLiteral("fromBotName")] = item.fromBotName;
        o[QStringLiteral("hop")] = item.hop;
        o[QStringLiteral("audience")] = item.audienceUser
            ? QStringLiteral("user") : QStringLiteral("bot");
        o[QStringLiteral("enqueuedAt")] = item.enqueuedAt;
        arr.append(o);
    }
    return arr;
}

QString BotMessageRouter::currentExchangeFor(const QString& botId) const
{
    return _activeExchange.value(botId);
}

void BotMessageRouter::endExchangeFor(const QString& botId)
{
    if (botId.isEmpty())
        return;
    // 1) 释放"当前正在答的 exchange"，让下一条消息开新链。trace **不能**无条件删：
    // 这条链的答复可能还躺在别人的 inbox 里，等它被读取并在下一回合回复时，
    // loop guard / hop cap 仍必须生效（A→B→A 之后 A 再发 B 要被拒）。
    _activeExchange.remove(botId);
    // 2) 顺带把整张表里已经走完的链回收掉。只按"自己的 active"回收会漏：一回合里
    // 同一个 bot 连发两条时，每条都新开了一条链，而 _activeExchange[botId] 只记得
    // 最后一跳 —— 前一条既没人答、也没有未读回信，却会永久留在表里（目标从未被唤醒
    // 时更明显）。判据与上面同一套：还有人要答复，或信箱里还有这条链的未读消息。
    for (auto it = _exchangeTrace.begin(); it != _exchangeTrace.end();) {
        if (exchangeIsLive(it.key()))
            ++it;
        else
            it = _exchangeTrace.erase(it);
    }
}

bool BotMessageRouter::exchangeIsLive(const QString& exchangeId) const
{
    if (exchangeId.isEmpty())
        return false;
    // 还有 bot 正在答这条链（读完消息还没收尾）
    for (auto it = _activeExchange.cbegin(); it != _activeExchange.cend(); ++it) {
        if (it.value() == exchangeId)
            return true;
    }
    // 还有回信没被读取（1:1 与群队列都算：群投递可能带着 1:1 的链 id 转述）
    for (auto it = _inboxes.cbegin(); it != _inboxes.cend(); ++it) {
        for (const BotInboxItem& msg : it.value()) {
            if (msg.exchangeId == exchangeId)
                return true;
        }
    }
    for (auto it = _groupInboxes.cbegin(); it != _groupInboxes.cend(); ++it) {
        for (const BotInboxItem& msg : it.value()) {
            if (msg.exchangeId == exchangeId)
                return true;
        }
    }
    return false;
}
