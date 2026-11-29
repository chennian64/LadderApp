#ifndef NOTIFICATIONHUB_H
#define NOTIFICATIONHUB_H

#include <QObject>
#include <QString>
#include <QHash>
#include <QJsonArray>
#include <QList>
#include <functional>
#include "MVAIChat_global.h"

/// 主动通知中枢（Personal Agent · Phase 2 · 最小版）。
///
/// 定时任务这类"无人值守"流程跑完后需要一个出口把结果告诉用户。本类只做两件事：
///   1. **限流**：同一 key 在一个窗口内（默认 1 小时）只投递一次——每分钟触发的
///      任务不该把用户刷屏；
///   2. **路由**：优先走"微信 sink"（用户此刻正在微信里跟助手对话 → 直接回微信），
///      返回 false 时再走"托盘 sink"（宿主提供；未提供则静默丢弃，不算失败）。
///
/// sink 由宿主（AIChatDialog）注入，本类不依赖 WechatController / QSystemTrayIcon。
/// 单例风格同 ScheduledTaskManager：静态局部 + new，永不析构。
/// 线程：只应在主线程调用（sink 会碰 QSystemTrayIcon 与 WechatController）。
class MVAICHAT_EXPORT NotificationHub : public QObject
{
    Q_OBJECT
public:
    static NotificationHub* self();

    /// 通知出口。返回 true = 已投递（不再尝试下一个 sink）。
    /// targetChatFile = the conversation this notification belongs to (chat file path).
    /// Empty means "no jump target". A file path is used instead of a session id because
    /// ChatSession::id() is a per-process counter (sess_N) that dies with the process and
    /// cannot be matched against the sidebar; the chat file path is stable on both sides
    /// and host loadChat() can route across projects.
    using Sink = std::function<bool(const QString& title, const QString& body,
                                    const QString& targetChatFile)>;

    void setWechatSink(Sink sink) { _wechatSink = std::move(sink); }
    void setTraySink(Sink sink) { _traySink = std::move(sink); }

    /// 投递一条通知（无跳转落点）。
    /// @param key   限流键（通常是任务 id）；空串表示不限流
    /// @param title 标题（微信侧会加 "[定时任务] " 前缀）
    /// @param body  正文
    /// @return 是否被任一 sink 接收（全丢弃 = false，调用方无需处理）
    bool deliver(const QString& key, const QString& title, const QString& body);

    /// Same as above but names the conversation a click should open.
    /// The 3-argument overload is equivalent to passing an empty targetChatFile.
    bool deliver(const QString& key, const QString& title, const QString& body,
                 const QString& targetChatFile);

    /// 限流窗口（秒），默认 3600。
    void setThrottleSeconds(int seconds);
    /// 清空限流记录（用户主动重开 / 测试）。
    void resetThrottle();

    /// 免打扰：时段内只记入最近列表、不发微信/托盘（结果仍落 chat 文件）。
    /// 默认开启 22:00–08:00；设置页可关。
    void setQuietHours(bool enabled, int fromHour, int toHour);
    bool quietHoursEnabled() const { return _quietEnabled; }
    int quietFromHour() const { return _quietFrom; }
    int quietToHour() const { return _quietTo; }

    /// 最近通知（新在前，最多 kMaxRecentNotifications 条）：前端通知中心拉取。
    Q_INVOKABLE QJsonArray recentNotifications() const;

    /// 删掉一条最近通知（前端通知中心的逐条删除）。
    /// 匹配键是 (ts, title, body) 而不是下标：前端列表可能比 _recent 少几条（免打扰时段
    /// 只入列不发推送、也不发信号），用下标会删错条目；同一秒多条的重复内容只删第一条。
    /// ts 声明成 double 是为了走 QWebChannel 最稳的 Number 通道（JS 侧没有 int64）。
    /// @return 是否真的删掉了一条（false = 列表里已经没有它，调用方无需处理）
    Q_INVOKABLE bool dismissNotification(double ts, const QString& title, const QString& body);

    /// 清空最近通知（前端「全部清除」）。只动回看列表，不动限流记录：
    /// 清屏是"我读完了"，不该顺手把 1 小时的限流也解掉。
    Q_INVOKABLE void clearRecentNotifications();

    /// 纯函数：hour 是否落在 [fromHour, toHour) 免打扰区间（支持跨零点），便于单测。
    static bool hourInQuietRange(int hour, int fromHour, int toHour);

    /// 纯函数：上次投递距今是否仍在限流窗口内。静态，便于单测。
    static bool isThrottled(qint64 lastDeliveredSecs, qint64 nowSecs, int windowSecs);

Q_SIGNALS:
    /// 一条通知被真正推送（未被限流、不在免打扰时段）时发出。
    /// targetChatFile mirrors deliver()'s argument: the frontend notification centre uses
    /// it to jump back to the conversation a clicked entry came from.
    void notificationRaised(const QString& title, const QString& body,
                            const QString& targetChatFile);

private:
    explicit NotificationHub(QObject* parent = nullptr);
    Q_DISABLE_COPY(NotificationHub)

    bool inQuietHours(qint64 nowSecs) const;
    void rememberRecent(qint64 nowSecs, const QString& title, const QString& body,
                        const QString& targetChatFile);

    /// 最近通知环形缓冲上限：够用户回看"刚才那条说了什么"，又不至于常驻膨胀。
    static constexpr int kMaxRecentNotifications = 50;

    struct RecentNotification {
        qint64 ts{0};
        QString title;
        QString body;
        QString targetChatFile;   // empty = nothing to jump to
    };

    Sink _wechatSink;
    Sink _traySink;
    QHash<QString, qint64> _lastDelivered;   // key → 上次投递的 epoch 秒
    QList<RecentNotification> _recent;       // 新在前
    int _throttleSecs{3600};
    bool _quietEnabled{true};
    int _quietFrom{22};
    int _quietTo{8};
};

#endif // NOTIFICATIONHUB_H
