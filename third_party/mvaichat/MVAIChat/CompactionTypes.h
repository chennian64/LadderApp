#ifndef COMPACTIONTYPES_H
#define COMPACTIONTYPES_H

#include <QPointer>
#include "MVAIChat_global.h"

class ChatSession;

/// 压缩触发来源，用于统一手动 / 自动压缩数据流。
/// 手动 = 用户 /compact，自动 = streaming 完成后 token 溢出检测触发。
enum class CompactionTrigger {
    Manual,
    Auto
};

/// 统一的压缩请求，作为 startCompaction() 的输入参数。
/// 触发方式决定摘要完成后的收尾：Auto 注入 follow-up 续跑下一轮（模型被压缩打断），
/// Manual（用户 /compact）直接结束本轮、不续跑；摘要生成路径两者完全统一走 SSE + LLM。
/// silent 只影响 UI 呈现（不镜像摘要正文、失败走日志而非错误气泡）。
struct MVAICHAT_EXPORT CompactionRequest {
    CompactionTrigger trigger{CompactionTrigger::Manual};
    bool silent{false}; ///< 自动压缩为 true：摘要不镜像到 _streamController，失败只在日志里提示
    /// 压缩目标会话。自动路径必须由发起方显式指定（withSessionContext 绑定的会话）：
    /// 后台会话流结束触发压缩时若按"活动会话"解析，会把用户正在查看的会话压缩掉。
    /// 空则由 startCompaction 回退到当前会话上下文/活动会话（手动路径）。
    QPointer<ChatSession> targetSession;
    /// Reactive 压缩（provider 报上下文超限后中断的轮次）置位：摘要应用后不注入
    /// follow-up user 消息，直接按压缩后的历史重发原请求（被中断的轮次继续）。
    bool resendAfterCompact{false};
    /// Reactive 压缩专用：触发时的原始错误文案。摘要请求自身失败时按它走失败收尾，
    /// 否则用户那一轮会被静默吞掉（silent 只吞"摘要失败"，不吞原请求失败）。
    QString originalErrorMsg;
    /// 超窗降级重试次数（ZCode: MAX_COMPACT_PROMPT_TOO_LONG_RETRIES = 3）。
    /// 0 = 首次请求；>0 表示 provider 报过 prompt too long，本次要缩小摘要输入：
    /// 先把待摘要段最新的部分让出去改为原样保留，让无可让时才丢最老的内容。
    /// 只有 Manual 路径会递增（ZCode 的 truncation fallback 同样只对手动压缩开放）。
    int promptTooLongRetry{0};
    /// 触发本次重试的超窗原文（type + message）。降级时用它解析 token 缺口，
    /// 决定让出/丢弃几组（ZCode getPromptTooLongTokenGap）；解析不出则按比例兜底。
    QString promptTooLongProblem;
    /// 连压熔断判定出的"连续快速回填次数"（ZCode rapidRefill.consecutiveRapidRefills）。
    /// 只在 Auto 路径有意义：压缩成功后要把它写回会话，作为下一次判定的基数。
    int rapidRefills{0};
};

#endif // COMPACTIONTYPES_H
