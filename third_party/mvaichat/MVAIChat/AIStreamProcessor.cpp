#include "AIStreamProcessor.h"
#include "AIProvider.h"
#include "ToolStream.h"

#include <QFileInfo>
#include <QJsonValue>
#include <QChar>
#include <cmath>

AIStreamProcessor::AIStreamProcessor(AIProvider* provider,
                                       QJsonArray* pendingToolCalls,
                                       QMap<int,QJsonObject>* anthropicBlocks,
                                       QObject *parent)
    : QObject(parent), m_provider(provider),
      m_pendingToolCalls(pendingToolCalls), m_anthropicBlocks(anthropicBlocks) {
    m_toolStream = new ToolStream();
}

AIStreamProcessor::~AIStreamProcessor() {
    delete m_toolStream;
}

void AIStreamProcessor::setProvider(AIProvider* provider) {
    m_provider = provider;
}

void AIStreamProcessor::setAnthropicProvider(AIProvider* anthropicProvider) {
    m_anthropicProvider = anthropicProvider;
}

void AIStreamProcessor::setPendingToolCalls(QJsonArray* pendingToolCalls, QMap<int,QJsonObject>* anthropicBlocks) {
    m_pendingToolCalls = pendingToolCalls;
    m_anthropicBlocks = anthropicBlocks;
}

void AIStreamProcessor::setThinkingEnabled(bool enabled) {
    m_thinkingEnabled = enabled;
}

void AIStreamProcessor::reset() {
    m_finishEmitted = false;
    m_lastFinishReason.clear();
    m_lastUsage = QJsonObject();
    m_toolStream->clear();
    m_detectedFormat = SSEFormat::Unknown;
    m_streamLog.clear();
    m_logTimer.restart();
}

StreamEvent AIStreamProcessor::processLine(const QByteArray& line) {
    if(!m_provider){
        StreamEvent ev;
        ev.type = StreamEventType::None;
        return ev;
    }

    // Auto-detect SSE format: if current provider is not Anthropic but data looks like Anthropic,
    // delegate to Anthropic provider for parsing.
    if (m_detectedFormat == SSEFormat::Unknown && line.startsWith("data:")) {
        auto data = QByteArray(line.mid(5)).trimmed();
        if (data != "[DONE]" && !data.isEmpty()) {
            auto doc = QJsonDocument::fromJson(data);
            if (doc.isObject()) {
                auto obj = doc.object();
                auto type = obj["type"].toString();
                if (type == QStringLiteral("message_start") ||
                    type == QStringLiteral("content_block_start") ||
                    type == QStringLiteral("content_block_delta") ||
                    type == QStringLiteral("message_delta") ||
                    type == QStringLiteral("message_stop")) {
                    m_detectedFormat = SSEFormat::Anthropic;
                } else if (obj.contains("choices")) {
                    m_detectedFormat = SSEFormat::OpenAI;
                } else {
                    // Has "type" field but not a known Anthropic type - try Anthropic anyway
                    // if the current provider wouldn't parse it.
                    // ponytail: openai-responses 自带 type 字段事件（response.*），
                    // 不属于 Anthropic 也不含 choices，不能劫持给 Anthropic 解析器，
                    // 否则全部事件被静默丢弃 → 界面无响应。
                    if (!type.isEmpty() && m_provider->id() != QStringLiteral("anthropic")
                        && m_provider->id() != QStringLiteral("openai-responses")) {
                        m_detectedFormat = SSEFormat::Anthropic;
                    }
                }
            }
        }
    }

    // Use Anthropic parser if format was detected as Anthropic AND current provider is not Anthropic
    AIProvider* effectiveProvider = m_provider;
    if (m_detectedFormat == SSEFormat::Anthropic && m_provider->id() != QStringLiteral("anthropic") && m_anthropicProvider) {
        effectiveProvider = m_anthropicProvider;
    }

    auto result = effectiveProvider->parseStreamLine(line, m_pendingToolCalls ? *m_pendingToolCalls : m_emptyToolCalls, m_anthropicBlocks ? *m_anthropicBlocks : m_emptyAnthropicBlocks, m_toolStream);

    if (m_streamLogEnabled) {
        QJsonObject entry;
        entry[QStringLiteral("t")] = m_logTimer.isValid() ? qint64(m_logTimer.elapsed()) : qint64(0);
        entry[QStringLiteral("ev")] = result.eventType.isEmpty() ? QStringLiteral("none") : result.eventType;
        QString raw = QString::fromUtf8(line);
        if (raw.size() > 2000) raw = raw.left(2000) + QStringLiteral("…");
        entry[QStringLiteral("line")] = raw;
        // 尾部才是诊断要点（空流/断流/错误事件都在收尾处）；超限丢最旧的
        if (m_streamLog.size() >= 500) m_streamLog.removeFirst();
        m_streamLog.append(entry);
    }

    StreamEvent ev;
    QString evType = result.eventType;
    ev.finishReason = result.finishReason;

    if (!result.finishReason.isEmpty())
        m_lastFinishReason = result.finishReason;
    else if (!result.metadata["finish_reason"].toString().isEmpty())
        m_lastFinishReason = result.metadata["finish_reason"].toString();

    // usage 常与内容/工具增量挤在同一个 chunk 里：网关（含 opencode-zen 代理）把
    // prompt/completion 计数挂在带 finish_reason 的那一块上，而那一块往往同时带
    // reasoning_content 或工具参数增量。此前只在 evType 为空时合并 → 这类块的
    // usage 被整块丢掉，[DONE] 时 m_lastUsage 仍为空 → 上下文统计/请求数恒为 0。
    // 合并本身按非零值覆盖、可重复调用，所以提到分支之前统一做一次。
    if (result.metadata.contains(QStringLiteral("usage"))) {
        const auto usageObj = result.metadata.value(QStringLiteral("usage")).toObject();
        if (!usageObj.isEmpty())
            mergeUsage(usageObj);
    }

    if (evType.isEmpty()) {
        ev.type = StreamEventType::None;
        return ev;
    }

    auto makeToolCallEv = [&](const QString& id, const QString& name, const QJsonObject& rawTc) -> StreamEvent {
        StreamEvent e;
        e.type = StreamEventType::ToolCall;
        e.id = id;
        e.name = name;
        auto func = rawTc["function"].toObject();
        if (func.isEmpty()) {
            auto inputStr = rawTc["input"].toString();
            if (!inputStr.isEmpty()) {
                auto parsed = QJsonDocument::fromJson(inputStr.toUtf8());
                if (parsed.isObject()) e.input = parsed.object();
            }
        } else {
            auto argsStr = func["arguments"].toString();
            if (!argsStr.isEmpty()) {
                auto parsed = QJsonDocument::fromJson(argsStr.toUtf8());
                if (parsed.isObject()) e.input = parsed.object();
            }
        }
        return e;
    };

    // --- text-delta (Anthropic: content_block_start/block_delta with text type) ---
    if (evType == QStringLiteral("text_delta") || evType == QStringLiteral("text_start")) {
        ev.type = StreamEventType::TextDelta;
        ev.id = QStringLiteral("text-%1").arg(result.blockIndex >= 0 ? result.blockIndex : 0);
        ev.text = result.textDelta;
        ev.thinking = result.thinkingDelta;
        return ev;
    }

    // --- reasoning-delta (Anthropic: content_block_start/delta with thinking type) ---
    if (evType == QStringLiteral("thinking_start") || evType == QStringLiteral("thinking_delta")) {
        if (!m_thinkingEnabled) {
            ev.type = StreamEventType::None;
            return ev;
        }
        ev.type = StreamEventType::ReasoningDelta;
        ev.id = QStringLiteral("reasoning-%1").arg(result.blockIndex >= 0 ? result.blockIndex : 0);
        ev.text = result.thinkingDelta;
        return ev;
    }

    // --- reasoning-end (Anthropic: signature_delta) ---
    if (evType == QStringLiteral("reasoning_end")) {
        ev.type = StreamEventType::ReasoningEnd;
        ev.id = QStringLiteral("reasoning-%1").arg(result.blockIndex >= 0 ? result.blockIndex : 0);
        ev.providerMetadata = result.metadata;
        return ev;
    }

    // --- tool-input-delta (OpenAI & Anthropic streaming tool arguments) ---
    if (evType == QStringLiteral("tool_input_delta") || evType == QStringLiteral("tool_input_start")) {
        ev.type = StreamEventType::ToolInputDelta;
        ev.id = result.toolCallId;
        ev.name = result.toolName;
        ev.text = m_toolStream->accumulatedInput(result.blockIndex);
        ev.thinking = result.thinkingDelta;
        return ev;
    }

    // --- tool-call (Anthropic: content_block_stop for tool_use; OpenAI: finish_reason=tool_calls) ---
    if (evType == QStringLiteral("tool_input_end")) {
        QJsonObject finalTc;
        for (int i = 0; i < m_pendingToolCalls->size(); i++) {
            auto tc = (*m_pendingToolCalls)[i].toObject();
            QString tcId = tc["id"].toString();
            if (!tcId.isEmpty() && tcId == result.toolCallId) {
                finalTc = tc;
                break;
            }
        }
        if (finalTc.isEmpty()) {
            for (int i = 0; i < m_pendingToolCalls->size(); i++) {
                auto tc = (*m_pendingToolCalls)[i].toObject();
                if (tc["name"].toString() == result.toolName) {
                    finalTc = tc;
                    break;
                }
            }
        }
        if (!finalTc.isEmpty()) {
            ev = makeToolCallEv(result.toolCallId, result.toolName, finalTc);
            return ev;
        }
        ev.type = StreamEventType::None;
        return ev;
    }

    // --- step-finish (Anthropic: message_delta with usage; usage 已在上面合并) ---
    if (evType == QStringLiteral("step_finish")) {
        ev.type = StreamEventType::StepFinish;
        ev.finishReason = result.finishReason.isEmpty() ? m_lastFinishReason : result.finishReason;
        return ev;
    }

    // --- request-finish (OpenAI: [DONE]; Anthropic: message_stop) ---
    if (evType == QStringLiteral("request_finish")) {
        if (m_finishEmitted) {
            ev.type = StreamEventType::None;
            return ev;
        }
        m_finishEmitted = true;
        ev.type = StreamEventType::RequestFinish;
        ev.finishReason = result.finishReason.isEmpty() ? m_lastFinishReason : result.finishReason;
        ev.usage = result.metadata["usage"].toObject();
        if (ev.usage.isEmpty() && !m_lastUsage.isEmpty())
            ev.usage = m_lastUsage;
        if (!ev.usage.isEmpty())
            m_lastUsage = ev.usage;
        return ev;
    }

    // --- request-start (Anthropic: message_start - captured but not emitted by current impl) ---
    if (evType == QStringLiteral("request_start")) {
        ev.type = StreamEventType::RequestStart;
        ev.usage = result.metadata["usage"].toObject();
        return ev;
    }

    // --- provider-error (Anthropic: error event) ---
    if (evType == QStringLiteral("provider_error")) {
        ev.type = StreamEventType::ProviderError;
        ev.message = result.message;
        ev.finishReason = result.finishReason;
        ev.metadata = result.metadata;
        return ev;
    }

    // --- block-stop (Anthropic: content_block_stop for non-tool blocks - no event needed) ---
    if (evType == QStringLiteral("block_stop")) {
        ev.type = StreamEventType::None;
        return ev;
    }

    ev.type = StreamEventType::None;
    return ev;
}

QJsonArray AIStreamProcessor::takeStreamLog()
{
    QJsonArray arr;
    for (const auto& e : m_streamLog) arr.append(e);
    m_streamLog.clear();
    return arr;
}

int AIStreamProcessor::estimateTokens(const QJsonValue& val) {
    QString text;
    if (val.isString()) {
        text = val.toString();
    } else if (val.isArray()) {
        for (const auto& b : val.toArray()) {
            auto obj = b.toObject();
            if (obj.contains("text")) text += obj["text"].toString();
            if (obj.contains("thinking")) text += obj["thinking"].toString();
            if (obj.contains("content")) text += obj["content"].toString();
        }
    }
    return text.size() / 4;
}

void AIStreamProcessor::mergeUsage(const QJsonObject& newUsage) {
    if (newUsage.isEmpty()) return;
    if (m_lastUsage.isEmpty()) {
        m_lastUsage = newUsage;
        return;
    }
    // Merge: non-zero / non-empty values from newUsage overwrite existing.
    // This handles Anthropic's split usage: message_start has input_tokens +
    // cache fields, message_delta has output_tokens only.
    for (auto it = newUsage.begin(); it != newUsage.end(); ++it) {
        if (it.value().isDouble()) {
            int v = it.value().toInt();
            if (v != 0)
                m_lastUsage[it.key()] = v;
        } else if (!it.value().isNull() && !it.value().isUndefined()) {
            m_lastUsage[it.key()] = it.value();
        }
    }
}

namespace {

// Image payloads are billed as plain text on the current gateway: `usage.prompt_tokens`
// grows by ~0.69 token per base64 character (measured on two field samples: 643K chars
// -> ~442K tokens, 811K chars -> ~560K tokens). Round up to 0.7 so the overflow check
// fires slightly early: overestimating costs one early compaction, underestimating lets
// a 500K-token request through and burns two summaries.
constexpr double kImageTokensPerBase64Char = 0.7;
// Ceiling so a corrupt record cannot overflow the accumulator (64 MB of base64 is far
// beyond any real screenshot; it still leaves plenty of int headroom).
constexpr qint64 kMaxImageBase64Chars = 64LL * 1024 * 1024;

int base64CharsForBytes(qint64 bytes)
{
    if (bytes <= 0) return 0;
    return int((bytes + 2) / 3 * 4);
}

// `data:image/png;base64,...` or a bare base64 blob -> payload character count.
int base64CharsForInline(const QString& s)
{
    if (s.isEmpty()) return 0;
    int start = 0;
    if (s.startsWith(QLatin1String("data:"), Qt::CaseInsensitive)) {
        const int comma = s.indexOf(QLatin1Char(','));
        start = (comma >= 0) ? comma + 1 : s.size();
    }
    return s.size() - start;
}

void imageEntryChars(const QJsonValue& value, qint64* fileChars, qint64* inlineChars)
{
    if (value.isString()) { *inlineChars += base64CharsForInline(value.toString()); return; }
    if (!value.isObject()) return;
    const QJsonObject entry = value.toObject();

    // New records keep only a path (`file`); the provider reads it back at request time,
    // which is exactly why the JSON projection alone cannot see the payload.
    const QString file = entry.value(QStringLiteral("file")).toString();
    if (!file.isEmpty()) {
        const QFileInfo fi(file);
        if (fi.exists()) *fileChars += base64CharsForBytes(fi.size());
        return;
    }
    const QString data = entry.value(QStringLiteral("data")).toString();
    if (!data.isEmpty()) { *inlineChars += base64CharsForInline(data); return; }
    const QString url = entry.value(QStringLiteral("url")).toString();
    if (!url.isEmpty()) { *inlineChars += base64CharsForInline(url); return; }
    // Anthropic-style block: {type:image, source:{type:base64, data:"..."}}
    const QJsonObject source = entry.value(QStringLiteral("source")).toObject();
    const QString srcData = source.value(QStringLiteral("data")).toString();
    if (!srcData.isEmpty()) *inlineChars += base64CharsForInline(srcData);
}

// Split every image payload the provider will put on the wire into two buckets:
//   fileChars   — referenced by path, invisible to the JSON projection (0 tokens so far)
//   inlineChars — embedded base64, already counted once by the projection at 1 token / 4 chars
void collectImageChars(const QJsonArray& messages, qint64* fileChars, qint64* inlineChars)
{
    *fileChars = 0;
    *inlineChars = 0;
    for (const auto& mv : messages) {
        if (!mv.isObject()) continue;
        const QJsonObject msg = mv.toObject();

        for (const auto& iv : msg.value(QStringLiteral("_mcp_images")).toArray())
            imageEntryChars(iv, fileChars, inlineChars);

        const QJsonValue content = msg.value(QStringLiteral("content"));
        if (!content.isArray()) continue;
        for (const auto& bv : content.toArray()) {
            if (!bv.isObject()) continue;
            const QJsonObject block = bv.toObject();
            const QString type = block.value(QStringLiteral("type")).toString();
            if (type == QLatin1String("image_url") || type == QLatin1String("input_image"))
                imageEntryChars(block.value(QStringLiteral("image_url")), fileChars, inlineChars);
            else if (type == QLatin1String("image"))
                imageEntryChars(block, fileChars, inlineChars);
        }
    }
    *fileChars = qMin(*fileChars, kMaxImageBase64Chars);
    *inlineChars = qMin(*inlineChars, kMaxImageBase64Chars);
}

// Compact-JSON 字节数的无分配估算：逐个 code unit 数 UTF-8 长度，避免为了
// estimateMessagesTokens 把整段历史 toJson() 一遍（那是 GUI 线程上 O(历史) 的
// 分配 + 拷贝）。只用于压缩阈值判断，口径与 toJson(Compact).size() 足够接近。
qint64 approxJsonStringBytes(const QString& s)
{
    qint64 n = 2;   // 引号
    for (int i = 0; i < s.size(); ++i) {
        const ushort u = s.at(i).unicode();
        if (u == '"' || u == '\\') n += 2;
        else if (u < 0x20) n += 6;              // \u00XX
        else if (u < 0x80) n += 1;
        else if (u < 0x800) n += 2;
        else if (QChar::isHighSurrogate(u) && i + 1 < s.size()
                 && QChar::isLowSurrogate(s.at(i + 1).unicode())) {
            n += 4;
            ++i;
        } else n += 3;
    }
    return n;
}

qint64 approxJsonValueBytes(const QJsonValue& v)
{
    switch (v.type()) {
    case QJsonValue::Null: return 4;
    case QJsonValue::Bool: return v.toBool() ? 4 : 5;
    case QJsonValue::Double: {
        const double d = v.toDouble();
        if (std::isfinite(d) && d == std::floor(d) && std::fabs(d) < 1e15) {
            qint64 iv = static_cast<qint64>(d);
            if (iv == 0) return 1;
            qint64 n = iv < 0 ? 1 : 0;
            if (iv < 0) iv = -iv;
            while (iv) { ++n; iv /= 10; }
            return n;
        }
        return 24;   // 小数/指数形式的最短表示通常远小于 24，按上界算
    }
    case QJsonValue::String:
        return approxJsonStringBytes(v.toString());
    case QJsonValue::Array: {
        const QJsonArray a = v.toArray();
        qint64 n = 2;   // []
        for (const auto& e : a)
            n += approxJsonValueBytes(e) + 1;   // 逗号
        return n;
    }
    case QJsonValue::Object: {
        const QJsonObject o = v.toObject();
        qint64 n = 2;   // {}
        for (auto it = o.constBegin(); it != o.constEnd(); ++it)
            n += approxJsonStringBytes(it.key()) + 1 + approxJsonValueBytes(it.value()) + 1;
        return n;
    }
    default:
        return 0;
    }
}

} // namespace

int AIStreamProcessor::estimateMessagesTokens(const QJsonArray& messages) {
    auto jsonStr = QJsonDocument(messages).toJson(QJsonDocument::Compact);
    // Images are referenced by path in `_mcp_images`, so the JSON projection above sees
    // none of their payload. Add them back explicitly — otherwise a history holding one
    // 480 KB screenshot estimates as ~10K tokens while the provider bills ~440K.
    // Inline base64 (legacy records, data URLs) is already inside `jsonStr`, and the
    // projection counted it at 1 token / 4 chars, so only the difference is added.
    qint64 fileChars = 0;
    qint64 inlineChars = 0;
    collectImageChars(messages, &fileChars, &inlineChars);
    constexpr double kJsonCharsPerToken = 0.25;
    const double extra = fileChars * kImageTokensPerBase64Char
                       + inlineChars * (kImageTokensPerBase64Char - kJsonCharsPerToken);
    return jsonStr.size() / 4 + int(extra);
}

int AIStreamProcessor::estimateMessagesTokensFast(const QJsonArray& messages) {
    // 与 estimateMessagesTokens 同口径（compact JSON 字节数 / 4 + 图片补偿），
    // 但不真的构造 JSON 字符串，避免 GUI 线程上的一次整段序列化。
    qint64 fileChars = 0;
    qint64 inlineChars = 0;
    collectImageChars(messages, &fileChars, &inlineChars);
    constexpr double kJsonCharsPerToken = 0.25;
    const double extra = fileChars * kImageTokensPerBase64Char
                       + inlineChars * (kImageTokensPerBase64Char - kJsonCharsPerToken);
    return int(approxJsonValueBytes(QJsonValue(messages)) / 4 + extra);
}

int AIStreamProcessor::estimateImageTokens(const QJsonArray& messages) {
    qint64 fileChars = 0;
    qint64 inlineChars = 0;
    collectImageChars(messages, &fileChars, &inlineChars);
    return int((fileChars + inlineChars) * kImageTokensPerBase64Char);
}
