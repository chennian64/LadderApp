#ifndef BOTMESSAGEROUTER_H
#define BOTMESSAGEROUTER_H

#include <QObject>
#include <QString>
#include <QStringList>
#include <QList>
#include <QHash>
#include <QJsonArray>
#include "MVAIChat_global.h"
#include "BotInbox.h"

/// Per-bot inbox + wake queue for bot-to-bot messaging (Personal Agent · Phase 2).
///
/// Pure queue with no ChatSession knowledge: AIChatDialog resolves sessions and drives
/// the streaming. This class only owns delivery validation (unknown bot / self-message /
/// hop and ping-pong guards), the pending queues, the audit trail of an exchange chain,
/// and the wake signal.
///
/// Storage is in-memory only: undelivered messages die with the process (accepted —
/// each bot's work also survives through its own chat files, and no persistence
/// requirement exists for a personal assistant's transient hand-offs).
class MVAICHAT_EXPORT BotMessageRouter : public QObject
{
    Q_OBJECT
public:
    static BotMessageRouter* self();

    /// message_bot delivery entry. Empty return = delivered (queued); non-empty =
    /// refusal reason (unknown target / self-message / loop / hop limit).
    /// item.groupId 非空 = 投给该群里的成员隐藏会话（group inbox），不是 1:1 信箱。
    QString deliver(const BotInboxItem& item);

    /// Take (and clear) every pending message for botId. Called by AIChatDialog right
    /// before it starts the bot's next stream, so the messages become the next user turn.
    /// steerOnly = true (mid-turn drain): only "now" messages are taken, "queue" ones stay
    /// for the bot's next idle turn (DS Bot `when: "now"` vs `"queue"`).
    QList<BotInboxItem> takePending(const QString& botId, bool steerOnly = false);

    /// 群隐藏会话的收件箱：key = (groupId, botId)。群任务/群内 @ 交接/回执都走这里。
    /// 空闲的隐藏会话由 GroupChatController 在收到 groupBotWakeRequested 后唤醒；
    /// 忙时消息留在队列，等该成员的回合结束/工具轮边界再取。
    QList<BotInboxItem> takeGroupPending(const QString& groupId, const QString& botId,
                                         bool steerOnly = false);
    /// 把已取走但不属于当前回合的消息放回该群队列（原顺序）。
    void requeueGroup(const QString& groupId, const QString& botId,
                      const QList<BotInboxItem>& items);
    bool hasGroupPending(const QString& groupId, const QString& botId) const;
    int groupPendingCount(const QString& groupId, const QString& botId) const;
    /// 丢弃某个 (群, 成员) 或整个群的全部待投递消息（成员/群删除时调用）。
    void dropGroupInbox(const QString& groupId, const QString& botId = QString());

    bool hasPending(const QString& botId) const;
    /// 丢弃某位 bot 的全部待投递消息（bot 被删除时调用）：收件箱里剩下的消息永远等不到
    /// 它的会话来取，留着只会在前端的"处理中"角标上挂一条查无此人的记录。
    void dropInbox(const QString& botId);
    /// 把刚 takePending 取走、但**不属于本会话**的消息放回队首（原顺序不变）。
    /// 一个 bot 同时开着好几个 1:1 会话时（它既是 A 的收件人，也在跟用户聊别的），
    /// 宿主按 originSessionId 分发：不属于本会话的原样退回，交给它自己的对话去接，
    /// 否则回信会被"谁先跑完工具轮谁拿走"给截胡，落到错的对话里。
    void requeue(const QString& botId, const QList<BotInboxItem>& items);
    /// 待投递消息里记录的"目标会话"（最近一条非空值）。宿主解析收件会话时优先用它：
    /// message_bot 自带发送方的会话 id，所以能回到发送地，而不是随便挑一个该 bot 的对话。
    QString pendingOriginSession(const QString& botId) const;
    /// Number of unread bot messages waiting for botId (DS Bot unread guard: refuse a new
    /// send once this reaches the user-configured cap "botInboxMaxUnread", default 10).
    int pendingCount(const QString& botId) const;
    QJsonArray pendingJson(const QString& botId) const;   // frontend "in progress" badge

    /// Recent bot activity (newest first, capped at kMaxActivity): the data source for the
    /// frontend "Bot activity" panel.
    ///
    /// Only **successfully delivered** messages are recorded (with a body preview): the
    /// panel answers "what did A hand to B, with what context". Read/reply events carry no
    /// information for the user and would push the actual hand-offs out of the list. Names
    /// are resolved against the current bots.json at read time (BotRegistry::load is
    /// idempotent), so a renamed bot does not leave a stale name in the log.
    /// Q_INVOKABLE because this class is registered as the QWebChannel object "botActivity"
    /// (see AIChatDialog::setupWebChannel): the frontend pulls this one list instead of
    /// growing AIChatRender with data members.
    Q_INVOKABLE QJsonArray recentActivity(int limit = 100) const;

    /// The exchange a bot is currently answering (set by takePending). A message_bot
    /// call from that bot continues this exchange instead of opening a new one.
    QString currentExchangeFor(const QString& botId) const;
    /// 该 bot 本回合结束后调用：下一次 message_bot 从**新 exchange** 开始。
    /// 不清会粘在上一轮的 exchangeId 上 —— loop guard 会把同一对 bot 的后续消息
    /// 永久拒掉（A→B→A 之后 A 再也不能主动找 B）。清掉本 bot 的 active 指针后，
    /// 连同表里"已经走完"的链一起回收；还有人要答复、或信箱里还有该链未读回信的
    /// trace 一律保留（否则 A→B→A 的回环会在 B 还没回信时被放行）。
    void endExchangeFor(const QString& botId);

Q_SIGNALS:
    void botWakeRequested(const QString& botId);   // a message arrived for this bot (1:1)
    /// 群作用域的消息到了：GroupChatController 据此决定是唤醒该成员的隐藏会话，
    /// 还是让它留在 group inbox 里等当前回合结束。
    void groupBotWakeRequested(const QString& groupId, const QString& botId);
    void botInboxChanged(const QString& botId);    // queue changed (frontend badge)
    /// 一条 bot→bot 消息投递成功（已入收件箱）。
    /// replyToSessionId = 收件方回信要寄回的会话（发送方当时的会话；群消息 / 无会话的
    /// 引擎调用为空）。宿主据此决定"要不要提醒用户"，因为只有这里能拿到"答复会落在
    /// 哪个对话"。audienceUser=true（reply_to "user"）表示答复是给用户看的 —— 纯 bot
    /// 之间的交接不值得打扰用户。
    void botMessaged(const QString& fromBotId, const QString& toBotId, bool audienceUser,
                     const QString& replyToSessionId);
    /// The activity log gained an entry: the frontend refetches recentActivity().
    /// A separate signal instead of reusing botInboxChanged: that one carries "unread
    /// badge" semantics, while the log is a history (inbox entries disappear when read,
    /// log entries stay).
    void botActivityChanged();

private:
    explicit BotMessageRouter(QObject* parent = nullptr);
    Q_DISABLE_COPY(BotMessageRouter)

    /// 这条 exchange 还有人要答复 / 还有未读回信吗（trace 能否回收的唯一判据）。
    bool exchangeIsLive(const QString& exchangeId) const;

    /// One activity log entry. The body is truncated on the way in (see recordActivity)
    /// so long messages never sit in memory for the lifetime of the process.
    struct ActivityItem {
        qint64 ts{0};
        QString exchangeId;
        QString fromBotId;
        QString fromBotName;   // name at delivery time, fallback when the bot was deleted
        QString toBotId;
        QString groupId;       // non-empty = in-group hand-off
        QString text;
        bool audienceUser{false};
        int hop{0};
    };
    void recordActivity(const BotInboxItem& item);

    /// Log capacity: enough to review "the chain of hand-offs that just happened" without
    /// growing forever.
    static constexpr int kMaxActivity = 200;

    QHash<QString, QList<BotInboxItem>> _inboxes;
    /// key = botId + '\n' + groupId；1:1 与群队列分开，互不串。
    QHash<QString, QList<BotInboxItem>> _groupInboxes;
    QHash<QString, QStringList> _exchangeTrace;   // exchangeId -> visited bot ids
    QHash<QString, QString> _activeExchange;      // botId -> exchange it is answering
    QList<ActivityItem> _activity;                // newest first
};

#endif // BOTMESSAGEROUTER_H
