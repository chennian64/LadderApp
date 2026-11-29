#ifndef SESSIONCONTEXTREADER_H
#define SESSIONCONTEXTREADER_H

#include <QJsonObject>
#include <QString>
#include "MVAIChat_global.h"

/// 引用会话上下文检索：移植 ZCode apps/zcode-cli/packages/core/src/session-context/
/// read-session-context.ts 的选段算法 —— query 评分（含中文二元切分）、chunk 化、
/// handoff（取尾）/relevance（按分选）两种策略、字符预算钳制 [4000, 48000]。
///
/// 与 ZCode 的差异（有意保留）：
/// - 模型侧"抽取/综合"二次推理层未接入：ZCode 在材料超预算或跨 chunk 时会再发一次
///   模型调用提炼成 handoff capsule / query 相关答案；本代码库的工具执行是同步收口的
///   （dispatcher 同步/工作线程取字符串结果），要接异步 simpleComplete 需要另设管线，
///   当前直接返回有界材料（localContent 路径）。
/// - 只读本工程会话目录（ChatSession::projectChatDir 传入），不做跨工程检索。
namespace SessionContextReader {

enum class Strategy { Relevance, Handoff };

struct MVAICHAT_EXPORT Options {
    QString sessionId;   ///< 形如 sess_chat_20261007_103000 或 chat_20261007_103000
    QString query;       ///< 模型按当前用户请求提炼的 focused query
    Strategy strategy = Strategy::Relevance;
    int outputCharBudget = 0;  ///< 0 = 默认 24000
};

struct MVAICHAT_EXPORT Result {
    bool found = false;
    QString sessionId;
    QString title;
    bool truncated = false;
    int messageCount = 0;
    int readableMessageCount = 0;
    int selectedMessageCount = 0;
    /// 被选中/可读片段中"已被压缩出模型视野、只存在于 messages 原文"的条数（跨段检索）。
    /// > 0 说明返回的材料跨越了 checkpoint 压缩边界，正文里对应条目带 (archived) 标记。
    int archivedMessageCount = 0;
    QString content;     ///< 头部 + 选中片段（每条带 [序号] role / created 前缀）
};

/// 从会话 JSON 对象（chat_<id>.json 整份）构建有界上下文。
///
/// 跨段检索（Phase 3 §1.4）：压缩只把 `compacted_history` 换成模型视野里的新视图，
/// `_history` / `messages` 从不截断 —— 被 checkpoint 压缩掉的原文仍完整留在 messages
/// 里。所以以 messages 作为唯一时间轴主轴（序号与输出顺序都基于它），用
/// `compacted_history` 的内容做"是否仍在模型视野内"的成员判定：不在视野内的片段标记
/// 为 archived，仍参与打分与选取（这正是跨段检索的目的），只是同分时排在视野内之后。
/// `compacted_history` 为空（会话未曾压缩）时行为与旧实现逐字一致：全部来自 messages。
MVAICHAT_EXPORT Result build(const QJsonObject& chatObj, const Options& opt);

/// 输出字符预算钳制：默认 24000，范围 [4000, 48000]（对齐 ZCode clampOutputCharBudget）
MVAICHAT_EXPORT int clampOutputCharBudget(int requested);

/// maxTokens 形参换算（ZCode outputCharBudgetFromMaxTokens：clamp(maxTokens*4)）
MVAICHAT_EXPORT int outputCharBudgetFromMaxTokens(int maxTokens);

/// 工具结果包装（ZCode formatReadSessionContextModelContent）
MVAICHAT_EXPORT QString formatToolResult(const Result& r);

/// 会话 id → 文件名基名：去掉 sess_ 前缀（token 是 #sess_chat_xxx，文件叫 chat_xxx.json）
MVAICHAT_EXPORT QString sessionFileBaseName(const QString& sessionId);

} // namespace SessionContextReader

#endif // SESSIONCONTEXTREADER_H
