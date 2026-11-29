#ifndef BOTINBOX_H
#define BOTINBOX_H

#include <QList>
#include <QMetaType>
#include <QString>
#include <QtGlobal>

/// One pending bot-to-bot message addressed to a specific bot (Personal Agent · Phase 2).
struct BotInboxItem
{
    QString exchangeId;      // "exc_<uuid8>"; a reply keeps the exchange it answers
    QString fromBotId;
    QString fromBotName;
    QString toBotId;
    /// 非空 = 这条消息属于某个群的**成员隐藏会话**，不是收件人的 1:1 信箱。
    /// 群任务/群内交接/完成回执都走这条腿：空闲唤醒隐藏会话，忙则在隐藏会话队列里等
    /// （见 BotMessageRouter 的 group inbox）。空 = 原来的 1:1 信箱语义。
    QString groupId;
    /// 收件方该在**哪个会话**里继续这条消息（空 = 不指定，由宿主按"当前活动/最近活跃"挑）。
    /// 由发送方填入 message_bot 时自己所在的 1:1 会话 —— 一个 bot 可以有很多 1:1 对话，
    /// 消息必须落到发送地（那里才有这条交办的上下文），不能飘到别的对话里。
    QString originSessionId;
    /// 收件方**回信**时该寄回哪个会话（= 发送方当时所在的那个会话，由发送方无条件填写）。
    /// 和 originSessionId 是两条腿，别混：
    ///   · originSessionId —— 收件方"在哪儿干活"。它多半落空：发送方的会话不是收件方的 1:1，
    ///     宿主会按 isOneToOne 把它判掉再回落"活动/最近活跃"。
    ///   · replyToSessionId —— 回信"寄回哪儿"。发送方一定知道自己的会话，所以它一定有效；
    ///     回信方把它原样填进自己消息的 originSessionId，回信就**必定**回到提问的那个对话，
    ///     而不是"碰运气落在最近活跃的那个"。空 = 老消息/系统回执，按老规则挑。
    QString replyToSessionId;
    QString text;
    bool audienceUser{false};  // reply_to "user": the target bot answers the user directly
    /// when "now" (default) = steer: if the target is mid-turn it reads the message at its
    /// next tool-round boundary and can change course; when "queue" = read only after its
    /// current work is done, as a separate turn. reply_to "user" always queues.
    bool steer{true};
    qint64 enqueuedAt{0};
    int hop{0};                // filled by deliver(); >= 3 is refused
};

Q_DECLARE_METATYPE(BotInboxItem)

/// Pure inbox policy shared by BotMessageRouter and its self-test (header-only, no
/// QObject/moc/global state — same shape as SecretRedact.h / AskUserCard.h).
namespace MVBotInbox {

/// DS Bot MAX_UNREAD_REQUESTS default: a bot that is not draining its inbox must not be
/// handed unbounded work. deliver() refuses a new send once the target is at the cap.
/// The cap is user-configurable (Settings → Bot → bot inbox / configuration key
/// "botInboxMaxUnread"); kMin/kMax below are the same range the settings page enforces,
/// and clampUnreadLimit() keeps a hand-edited config file inside it.
constexpr int kDefaultMaxUnreadRequests = 10;
constexpr int kMinUnreadRequests = 1;
constexpr int kMaxUnreadRequests = 1000;

inline int clampUnreadLimit(int value)
{
    // 0/negative = unset or garbage (only a hand-edited file can produce it): use the default.
    if (value <= 0) return kDefaultMaxUnreadRequests;
    return qBound(kMinUnreadRequests, value, kMaxUnreadRequests);
}

inline bool unreadLimitReached(int unread, int limit = kDefaultMaxUnreadRequests)
{
    return unread >= clampUnreadLimit(limit);
}

/// Split a bot's inbox for one drain.
///   steerOnly = false (idle wake): the bot starts a fresh turn — take everything, so any
///                                   "queue" message becomes part of that turn.
///   steerOnly = true  (mid-turn,    the "now" steer): take only "now" messages; "queue"
///                       tool boundary) ones stay behind for the bot's next idle turn.
/// taken gets the messages to deliver now; rest (nullable) gets what stays queued.
inline void splitForDrain(const QList<BotInboxItem>& inbox, bool steerOnly,
                          QList<BotInboxItem>* taken, QList<BotInboxItem>* rest)
{
    if (taken) taken->clear();
    if (rest) rest->clear();
    for (const BotInboxItem& m : inbox) {
        if (!steerOnly || m.steer) {
            if (taken) taken->append(m);
        } else if (rest) {
            rest->append(m);
        }
    }
}

} // namespace MVBotInbox

#endif // BOTINBOX_H
