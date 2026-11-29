#include "NotificationHub.h"

#include <QDateTime>
#include <QJsonObject>

NotificationHub* NotificationHub::self()
{
    static NotificationHub* inst = new NotificationHub;
    return inst;
}

NotificationHub::NotificationHub(QObject* parent) : QObject(parent)
{
}

bool NotificationHub::isThrottled(qint64 lastDeliveredSecs, qint64 nowSecs, int windowSecs)
{
    if (lastDeliveredSecs <= 0) return false;      // 从未投递过
    if (windowSecs <= 0) return false;             // 窗口关闭
    return (nowSecs - lastDeliveredSecs) < windowSecs;
}

bool NotificationHub::hourInQuietRange(int hour, int fromHour, int toHour)
{
    if (hour < 0 || hour > 23) return false;
    if (fromHour == toHour) return false;          // 零长区间 = 未启用
    if (fromHour < toHour) return hour >= fromHour && hour < toHour;
    return hour >= fromHour || hour < toHour;      // 跨零点（默认 22 -> 8）
}

void NotificationHub::setThrottleSeconds(int seconds)
{
    _throttleSecs = seconds;
}

void NotificationHub::resetThrottle()
{
    _lastDelivered.clear();
}

void NotificationHub::setQuietHours(bool enabled, int fromHour, int toHour)
{
    _quietEnabled = enabled;
    _quietFrom = qBound(0, fromHour, 23);
    _quietTo = qBound(0, toHour, 23);
}

bool NotificationHub::inQuietHours(qint64 nowSecs) const
{
    if (!_quietEnabled) return false;
    const QDateTime dt = QDateTime::fromSecsSinceEpoch(nowSecs);
    return hourInQuietRange(dt.time().hour(), _quietFrom, _quietTo);
}

void NotificationHub::rememberRecent(qint64 nowSecs, const QString& title, const QString& body,
                                     const QString& targetChatFile)
{
    RecentNotification item;
    item.ts = nowSecs;
    item.title = title;
    item.body = body;
    item.targetChatFile = targetChatFile;
    _recent.prepend(item);
    while (_recent.size() > kMaxRecentNotifications)
        _recent.removeLast();
}

QJsonArray NotificationHub::recentNotifications() const
{
    QJsonArray arr;
    for (const RecentNotification& n : _recent) {
        QJsonObject o;
        o.insert(QStringLiteral("ts"), n.ts);
        o.insert(QStringLiteral("title"), n.title);
        o.insert(QStringLiteral("body"), n.body);
        // Jump target for the notification centre: the frontend passes it to requestLoadChat().
        // An empty string means this entry has nowhere to go.
        o.insert(QStringLiteral("target"), n.targetChatFile);
        arr.append(o);
    }
    return arr;
}

bool NotificationHub::dismissNotification(double ts, const QString& title, const QString& body)
{
    const qint64 secs = static_cast<qint64>(ts);
    for (int i = 0; i < _recent.size(); ++i) {
        const RecentNotification& n = _recent.at(i);
        if (n.ts == secs && n.title == title && n.body == body) {
            _recent.removeAt(i);
            return true;
        }
    }
    return false;
}

void NotificationHub::clearRecentNotifications()
{
    _recent.clear();
}

bool NotificationHub::deliver(const QString& key, const QString& title, const QString& body)
{
    return deliver(key, title, body, QString());
}

bool NotificationHub::deliver(const QString& key, const QString& title, const QString& body,
                              const QString& targetChatFile)
{
    const qint64 now = QDateTime::currentSecsSinceEpoch();

    if (!key.isEmpty()) {
        const qint64 last = _lastDelivered.value(key, 0);
        if (isThrottled(last, now, _throttleSecs)) {
            // 静默丢弃：连跑两次只收 1 条（验收要求），不是错误
            return false;
        }
    }

    // 记录投递时刻：即便两个 sink 都拒绝，也照样记 —— 否则"无 sink 时每秒重试"
    // 会让限流形同虚设（每次都会重新尝试投递）。
    if (!key.isEmpty())
        _lastDelivered.insert(key, now);

    // 免打扰只掐外发通道（微信/托盘），最近列表照记：用户回到电脑仍能在通知中心看到
    // 夜里跑完的结果，chat 文件里也一直都在。
    rememberRecent(now, title, body, targetChatFile);
    if (inQuietHours(now))
        return false;

    // 前端通知中心只跟"真推出去的"对齐，避免免打扰时段攒出一屏提示。
    Q_EMIT notificationRaised(title, body, targetChatFile);

    if (_wechatSink && _wechatSink(title, body, targetChatFile))
        return true;
    if (_traySink && _traySink(title, body, targetChatFile))
        return true;
    return false;
}
