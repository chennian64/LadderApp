#ifndef COMPACTIONMANAGER_H
#define COMPACTIONMANAGER_H

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QVector>
#include <QPair>
#include <QDateTime>
#include <QDebug>
#include "MVAIChat_global.h"
#include "CompactionPoint.h"

class ChatHistory;

/// 管理压缩点、摘要标记、compactedHistory
/// 压缩/摘要相关状态集中在这里，避免分散在 AIChatDialog 中。
/// （曾经的「回退到某个压缩点」已按 ZCode 对齐移除：回退只发生在用户消息上。）
class MVAICHAT_EXPORT CompactionManager : public QObject
{
    Q_OBJECT
public:
    explicit CompactionManager(QObject *parent = nullptr) : QObject(parent) {}

    // ── 基本状态 ──
    bool hasCompaction() const { return _hasCompaction; }
    void setHasCompaction(bool v) { _hasCompaction = v; }
    const QList<CompactionPoint>& points() const { return _points; }
    QList<CompactionPoint>& points() { return _points; }
    const QJsonArray& compactedHistory() const { return _compactedHistory; }
    QJsonArray& compactedHistoryRef() { return _compactedHistory; }
    void setCompactedHistory(const QJsonArray& arr) { _compactedHistory = arr; Q_EMIT compactionChanged(); }
    void clearCompactedHistory() { _compactedHistory = QJsonArray(); }
    QString previousSummary() const { return _previousSummary; }
    void setPreviousSummary(const QString& s) { _previousSummary = s; }
    int chatTailIdx() const { return _chatTailIdx; }
    void setChatTailIdx(int idx) { _chatTailIdx = idx; }
    int summaryStartIdx() const { return _summaryStartIdx; }
    void setSummaryStartIdx(int idx) { _summaryStartIdx = idx; }

    // ── 压缩操作 ──

    /// 创建并追加新的压缩点（由 requestSummary 成功后调用）
    void appendPoint(const QString& summary,
                     const QJsonArray& compactedMsgs,
                     int historyEndIdx);

    /// 拼接对话文本（ZCode getRuntimeEntriesToSummarize 同义：除 system / system-reminder
    /// 前缀外全部原样进入摘要，**不做任何字符裁剪**）
    /// @param earlyStart 待摘要段左边界（超窗降级丢掉的整组由调用方记进 marker）
    /// @param outSkipped 输出被跳过的摘要消息数量
    QString buildConvText(const QJsonArray& effectiveHistory, int earlyStart, int earlyEnd,
                          int* outSkipped = nullptr) const;

    /// 按消息索引裁剪压缩点（用于历史手动裁剪）
    /// @param newHistorySize 裁剪后的 history 大小
    void cropToIndex(int newHistorySize);

    /// 完全清空
    void clearAll();

Q_SIGNALS:
    void compactionChanged();

private:
    QList<CompactionPoint> _points;
    QJsonArray _compactedHistory;
    bool _hasCompaction{false};
    QString _previousSummary;
    int _summaryStartIdx{-1};
    int _chatTailIdx{0};
};

// ── 压缩切分与微压缩（ZCode 对齐）────────────────────────────────────────────
// 两者都是**纯函数**：只读消息数组、返回新数组，不碰 _history / _compactedHistory。
// 因此可以安全地放在后台线程的请求构建路径上调用 —— UI 与落盘永远看不到中间结果。

namespace CompactSelection {

/// 按「以 assistant 起始的轮」分组，返回每组在数组里的 [begin, end) 区间。
/// 与 ZCode groupByAssistantStartedRounds 同义：只有 assistant 能开新组，它之后的
/// tool 结果与 user 输入都归入该组 —— 所以一组永远不会把 tool_calls 和它的
/// tool 结果劈开（劈开会被 provider 判成协议错误）。
QVector<QPair<int, int>> groups(const QJsonArray& messages);

/// ZCode hasEnoughMessagesToCompact 的等价判定，只统计 [0, endIdx) 这一段（待摘要段）：
/// 至少 2 轮且其中含 assistant。只剩一轮时摘要和原文一样长，压了纯亏一次模型调用。
/// 主代理与子代理共用（子代理没有 CompactionManager，但门槛必须一致）。
bool hasEnoughRounds(const QJsonArray& messages, int endIdx);

} // namespace CompactSelection

// ── 连压熔断（ZCode compact rapid-refill breaker）────────────────────────────
// 场景：压缩刚把上下文压到线以下，紧接着几个工具轮又把窗口填满 —— 再次压缩只会
// 产出"摘要 + 几乎没变短的历史"，白烧一次模型调用，而且每次都丢掉更早的记忆。
// ZCode 的做法不是禁用压缩，而是**计数**：压完之后的 tool 轮数少于阈值就算一次
// "快速回填"，连续 3 次就停手并把原因报给用户（"某个文件/工具输出可能太大"）。
// 状态只有两个整数，纯函数判定，主代理与子代理共用同一张表。
namespace CompactRapidRefill {

/// ZCode RAPID_REFILL_TOOL_TURN_THRESHOLD：压完之后跑了几个工具批次算"快速回填"
constexpr int kToolTurnThreshold = 3;
/// ZCode MAX_CONSECUTIVE_RAPID_REFILLS：连续几次快速回填后熔断
constexpr int kMaxConsecutive = 3;

struct Decision {
    int consecutiveRapidRefills{0};   ///< 含本次在内，连续快速回填的次数
    bool shouldBlock{false};          ///< 达到上限 ⇒ 本次不要压
    int toolTurnsSinceCompact{0};
    bool tracked{false};              ///< 是否已开始跟踪（首次压缩成功前不跟踪）
};

/// 等价 ZCode evaluateRapidRefill：只有**上一次压缩成功**之后才跟踪。
/// toolTurnsSinceCompact >= 阈值 ⇒ 回填不算快，计数归零（自然解封）。
/// @param rapidRefills 上次记录值，-1 表示尚未跟踪过
Decision evaluate(int rapidRefills, int toolTurnsSinceCompact);

} // namespace CompactRapidRefill

// ── 摘要输入拼接（纯函数）────────────────────────────────────────────────────
// CompactionManager::buildConvText 的实现主体。放在命名空间里是因为子代理会话没有
// CompactionManager，却必须用同一份拼接口径（哪些消息进摘要、工具结果怎么裁剪、
// 旧摘要怎么豁免裁剪）—— 两处各写一遍时，两条链的摘要输入结构会悄悄漂移。
namespace CompactConvText {

/// @param earlyStart  待摘要段左边界（[earlyStart, earlyEnd) 进摘要）。>0 表示超窗降级
///                    已经丢掉了更老的整组，调用方负责在拼接结果前补 retry marker。
/// @param earlyEnd    待摘要段右边界
/// @param outSkipped  输出被跳过的消息数（当前实现恒为 0，保留参数以便后续对齐）
MVAICHAT_EXPORT QString build(const QJsonArray& effectiveHistory, int earlyStart, int earlyEnd,
                              int* outSkipped = nullptr);

/// 收集 [start, end) 区间内**用户附件**的落盘路径（去重，按出现顺序）。
/// 只认 content 数组里带 {file} 引用的 image 块 —— 那是用户粘贴/拖入的附件；
/// 模型通过 read_media 读到的图只存在于 tool 结果里，天然不会被算进来。
/// 压缩把首条用户消息换成摘要后，这些路径是唯一还能把图找回来的线索。
MVAICHAT_EXPORT QStringList userAttachmentPaths(const QJsonArray& messages, int start, int end);

/// 把附件路径拼成摘要尾部的固定提示（供压缩落盘前兜底追加）。
/// 摘要模型可能漏写、改写路径，甚至把工具读图写成"用户附件"；这段由代码生成，
/// 不经过模型，保证压缩后模型仍拿到正确路径。
MVAICHAT_EXPORT QString attachmentNote(const QStringList& paths);

} // namespace CompactConvText

namespace Microcompact {

struct Result {
    QJsonArray messages;     ///< 投影结果；未触发时与入参同一份（QJsonArray 隐式共享）
    bool applied{false};
    int clearedCount{0};
    qint64 clearedChars{0};
};

/// ZCode compact/microcompact.ts 的纯投影实现：把最老的可清理工具结果替换成
/// "[Old tool result content cleared]"，最近几组不动。已清理的、错误的、带媒体的
/// （_mcp_images）结果一律跳过，所以对同一份输入反复调用是幂等的。
/// @param autoCompactThreshold 自动压缩触发线，据此派生 min(0.9×, −2000) 阈值
/// @param estimatedTokens      估算口径的 token 数，**必须**是
///                             AIStreamProcessor::estimateMessagesTokens(messages) 的输出。
///                             只用于判定净收益（before − after），不参与触发判断。
/// @param triggerTokens        触发判定用的 token 数，必须与自动压缩同源
///                             （detectOverflow 的 m_currentTokens：优先 API 实测
///                             prompt_tokens）。<=0 时退回 estimatedTokens。
///                             两个口径必须分开传，不能合成一个参数：估算按 JSON 字节数
///                             ÷4 计，转义会虚高（±20%）；压缩线用实测、微压缩用估算时，
///                             "压缩还没到"与"每轮都在清"会同时成立，微压缩长期空转。
/// @param nowMs                当前毫秒时间戳；<=0 表示不判空闲触发
Result project(const QJsonArray& messages, int autoCompactThreshold,
               int estimatedTokens, int triggerTokens, qint64 nowMs = 0);

} // namespace Microcompact

#endif // COMPACTIONMANAGER_H
