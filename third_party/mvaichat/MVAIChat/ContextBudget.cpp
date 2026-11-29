#include "ContextBudget.h"

#include <QVariant>

#include "AIStreamProcessor.h"
#include "ChatSession.h"
#include "TokenOptConfig.h"
#include "TokenUsageTracker.h"

namespace {

// Anchor is kept in dynamic properties rather than members: ChatSession is exported and
// adding a member would drift sizeof for every consumer.
const char* const kPayloadCountProp = "mv_payloadMsgCount";
const char* const kAnchorCountProp = "mv_usageAnchorCount";

// 纯前端展示消息：三个 provider 建请求时都会跳过（OpenAIProvider.cpp:189 /
// AnthropicProvider.cpp:210 / OpenAIResponsesProvider.cpp:291），永远不会进 prompt。
// 其中子代理卡片（displayType=="subagent"）还带着整段 subagentHistory —— 现场一条
// 131 条子消息的卡片 JSON 就有 354KB（≈88k tokens）。若按原始历史估算，delta 会被
// 这类永不发送的字段抬高几十万 token，压缩线远早于真实占用触发。
bool isProviderSkippedDisplay(const QJsonObject& msg)
{
    const QString displayType = msg.value(QStringLiteral("displayType")).toString();
    return displayType == QLatin1String("subagent")
        || displayType == QLatin1String("userEcho");
}

// provider 实际会看到的片段。from 是原始历史的下标（锚点口径），只跳过展示消息，
// 不改变索引 —— 调用方仍用 raw index 切片。
QJsonArray providerVisible(const QJsonArray& messages, int from = 0)
{
    QJsonArray out;
    for (int i = qMax(0, from); i < messages.size(); ++i) {
        const QJsonObject msg = messages.at(i).toObject();
        if (!isProviderSkippedDisplay(msg))
            out.append(msg);
    }
    return out;
}

} // namespace

namespace ContextBudget {

QString Reading::logSuffix() const
{
    // Keep the breakdown machine-greppable: api / delta / estimate / images / system are
    // always printed with the same labels, so a field log answers "which half grew"
    // without a rerun.
    const QString basis = apiUsed
        ? QStringLiteral("api+delta")
        : (stale ? QStringLiteral("estimate(stale-reading)") : QStringLiteral("estimate"));
    // estimate/images are -1 when a fresh API reading made the whole-history estimate
    // unnecessary (see compute()); print "-" instead of a misleading 0.
    const QString estimateText = estimate >= 0 ? QString::number(estimate) : QStringLiteral("-");
    const QString imagesText = images >= 0 ? QString::number(images) : QStringLiteral("-");
    QString suffix = QStringLiteral("| api %1 + delta %2 | estimate %3 (images %4) | system %5 | %6")
                         .arg(apiUsed ? QString::number(api) : QStringLiteral("-"))
                         .arg(apiUsed ? QString::number(delta) : QStringLiteral("-"))
                         .arg(estimateText)
                         .arg(imagesText)
                         .arg(system)
                         .arg(basis);
    if (apiUsed) {
        suffix += anchorOutOfRange
            ? QStringLiteral(" | anchor out-of-range")
            : QStringLiteral(" | anchor %1").arg(anchor);
    }
    return suffix;
}

Snapshot snapshotFor(const ChatSession* session, const TokenUsageTracker* fallbackTracker)
{
    Snapshot snapshot;
    if (session) {
        // System prompt and tool definitions do not change between turns; the last
        // request's breakdown is the only place they are measured, and the fallback basis
        // must include them or it is systematically short.
        const QJsonObject breakdown = session->lastContextBreakdown();
        snapshot.systemTokens = breakdown.value(QStringLiteral("system")).toInt()
                              + breakdown.value(QStringLiteral("toolDefs")).toInt();
        snapshot.stale = session->usageReadingStale();
        if (snapshot.stale) return snapshot;
    }

    const TokenUsageTracker* tracker = session ? session->usageTracker() : nullptr;
    if (!tracker) tracker = fallbackTracker;
    if (!tracker) return snapshot;
    const TokenUsage last = tracker->lastUsage();
    if (last.m_promptTokens <= 0) return snapshot;

    snapshot.apiTokens = last.m_promptTokens;
    if (session) {
        const QVariant anchor = session->property(kAnchorCountProp);
        if (anchor.isValid()) snapshot.anchorCount = anchor.toInt();
    }
    return snapshot;
}

Reading compute(const QJsonArray& messages, const Snapshot& snapshot)
{
    Reading reading;
    reading.stale = snapshot.stale;
    reading.system = qMax(0, snapshot.systemTokens);

    const int api = qMax(0, snapshot.apiTokens);
    if (api <= 0) {
        // 没有新鲜实测时才退回整史估算：这时它就是判定依据，必须算。
        // 同样只算 provider 会收到的消息：否则一次子代理收尾就能凭展示历史把估算顶过线。
        const QJsonArray visible = providerVisible(messages);
        reading.estimate = AIStreamProcessor::estimateMessagesTokens(visible);
        reading.images = AIStreamProcessor::estimateImageTokens(visible);
        reading.current = reading.estimate + reading.system;
        return reading;
    }

    // 有实测读数时判定只用 api + delta；整史 estimate 只进日志。它要把每条消息
    // 序列化成 JSON 才数得出字节数（O(历史)），此前无条件在这里跑，长工具轮后
    // 在 GUI 线程固定吃掉 300~400ms（2026-11-05 [GUI-stall] maybeAutoCompact 栈）。
    // -1 = 本次刻意未算；需要它的调用方（如 Microcompact 真触发时）自行按需补算。
    reading.estimate = -1;
    reading.images = -1;
    reading.api = api;
    reading.apiUsed = true;
    reading.anchor = snapshot.anchorCount;
    if (reading.anchor >= 0 && reading.anchor <= messages.size()) {
        // 只估 provider 真会收到的增量。api 是在「已剥掉展示消息」的 payload 上量的，
        // 若 delta 再把子代理卡片的 subagentHistory 算进来，两半口径不一致 —— 现场
        // api 161k + delta 100k（其中 354KB 来自一条展示消息）= 261k，真实占用只有 162k。
        const QJsonArray grown = providerVisible(messages, reading.anchor);
        if (!grown.isEmpty())
            reading.delta = AIStreamProcessor::estimateMessagesTokens(grown);
    } else if (reading.anchor > messages.size()) {
        // History shrank under the reading (rewind / manual trim). The split is invalid,
        // so attribute nothing to the delta; the reading itself is still closer to the
        // truth than a whole-history estimate.
        reading.anchorOutOfRange = true;
    }
    reading.current = reading.api + reading.delta;
    return reading;
}

void notePayloadBuilt(ChatSession* session, int messageCount)
{
    if (!session) return;
    session->setProperty(kPayloadCountProp, messageCount);
}

void noteUsageReading(ChatSession* session)
{
    if (!session) return;
    const QVariant pending = session->property(kPayloadCountProp);
    if (pending.isValid()) session->setProperty(kAnchorCountProp, pending.toInt());
    session->noteUsageReading();
}

void noteSyntheticReading(ChatSession* session, int messageCount)
{
    if (!session) return;
    session->setProperty(kPayloadCountProp, messageCount);
    session->setProperty(kAnchorCountProp, messageCount);
}

} // namespace ContextBudget
