#ifndef COMPACTIONPOINT_H
#define COMPACTIONPOINT_H

#include <QString>
#include <QJsonObject>
#include <QDateTime>
#include "MVAIChat_global.h"

/// 压缩点只保留「簿记」字段：摘要正文、区间、时间戳。
/// 曾经的 compactedMessages / tailMessages / fileSnapshotId 是给已移除的
/// `/rewind` 命令（按压缩点回滚文件）用的，三个字段只写不读，还会让每个
/// 压缩点把整段历史再存一遍（会话 JSON 里翻倍），已随命令一并删除。
struct MVAICHAT_EXPORT CompactionPoint {
    QString summary;
    int historyStartIdx{0};
    int historyEndIdx{0};
    qint64 timestamp{0};

    QJsonObject toJson() const {
        return QJsonObject{
            {"summary", summary},
            {"historyStartIdx", historyStartIdx},
            {"historyEndIdx", historyEndIdx},
            {"timestamp", timestamp}
        };
    }

    static CompactionPoint fromJson(const QJsonObject& obj) {
        CompactionPoint cp;
        cp.summary = obj["summary"].toString();
        cp.historyStartIdx = obj["historyStartIdx"].toInt(0);
        cp.historyEndIdx = obj["historyEndIdx"].toInt(0);
        cp.timestamp = obj["timestamp"].toInteger(0);
        return cp;
    }
};

// 摘要标记常量，统一所有检测点
// 新代码统一使用 Manual（上下文摘要），Auto（上下文压缩）仅旧数据向后兼容用
namespace CompactionMarker {
    inline constexpr auto Auto   = "[上下文压缩]";
    inline constexpr auto Manual = "[上下文摘要]";
    inline constexpr auto AutoEn   = "[context compressed]";
    inline constexpr auto ManualEn = "[context summary]";

    inline bool contains(const QString& content) {
        const auto lower = content.toLower();
        return content.contains(QString::fromUtf8(Auto)) || content.contains(QString::fromUtf8(Manual))
            || lower.contains(QString::fromUtf8(AutoEn)) || lower.contains(QString::fromUtf8(ManualEn));
    }
}

// 仅前端展示的注记消息（模型切换 "modelSwitch"、历史遗留的分叉线 "scratchFork"）：
// 它们进历史只为让前端画一条分隔线，属于非对话内容，绝不能发给 API。
// 统一判定放这里，免得每个过滤点各写一份条件、漏改一处就把注记当成对话发出去。
// scratchFork 的生产者（/scratch）已移除，但旧版本写下的会话文件里仍可能带着它，
// 所以这一条**不能删** —— 删了就会把注记当用户消息发出去。
namespace DisplayOnlyMarker {
    inline bool is(const QJsonObject& msg) {
        return msg.contains(QStringLiteral("modelSwitch"))
            || msg.contains(QStringLiteral("scratchFork"))
            // reply_to "user" 的 bot 答复：只给用户看的 relay 气泡，不是提问 bot 的对话内容，
            // 绝不能发给 API（否则会在提问会话里留下一条悬空 user 消息）。
            || msg.value(QStringLiteral("displayOnly")).toBool();
    }
}

#endif // COMPACTIONPOINT_H
