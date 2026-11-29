#include "OpenAIResponsesProvider.h"
#include "ToolStream.h"
#include "AIChatHelper.h"
#include "MessageCanonical.h"
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>
#include <QtDebug>

// ---------------------------------------------------------------------------
// formatTools
//
// Responses API 工具 schema 格式：
//   { "type": "function", "name": "...", "description": "...", "parameters": {...} }
// 与 Chat Completions API 相同，复用同一转换逻辑。
// ---------------------------------------------------------------------------

namespace {

// 从字符串中提取第一个完整的 JSON 对象（跳过字符串字面量内的 '{'/'}'，
// 支持嵌套对象）。用于从被污染的 arguments 中抢救参数。
QString extractJsonObjectFragment(const QString& s)
{
    const int start = s.indexOf(QLatin1Char('{'));
    if (start < 0) return QString();
    int depth = 0;
    bool inString = false;
    bool escaped = false;
    for (int i = start; i < s.size(); ++i) {
        const QChar ch = s.at(i);
        if (inString) {
            if (escaped) escaped = false;
            else if (ch == QLatin1Char('\\')) escaped = true;
            else if (ch == QLatin1Char('"')) inString = false;
            continue;
        }
        if (ch == QLatin1Char('"')) { inString = true; continue; }
        if (ch == QLatin1Char('{')) ++depth;
        else if (ch == QLatin1Char('}')) {
            --depth;
            if (depth == 0) return s.mid(start, i - start + 1);
        }
    }
    return QString();
}

// 工具调用参数清洗：发送前校验 function_call.arguments 是否为合法 JSON。
// ark-code 等模型偶发在流式组装时把 XML 模板残留（"...}</parameter>\n<parameter ...>")
// 粘进 arguments，导致 /responses 返回 400 InvalidParameter: Invalid request body。
// 规则：
//   1) 整体是合法 JSON 对象 → 原样返回；
//   2) 否则用状态机提取第一个完整 JSON 对象（跳过字符串字面量），校验后返回；
//   3) 提取失败 → 返回 "{}" 兜底，保证请求体永不因 arguments 非法而 400。
QString sanitizeToolCallArguments(const QString& raw)
{
    if (raw.isEmpty()) return QStringLiteral("{}");
    QJsonParseError err;
    if (QJsonDocument::fromJson(raw.toUtf8(), &err).isObject())
        return raw;
    const QString frag = extractJsonObjectFragment(raw);
    if (!frag.isEmpty() && QJsonDocument::fromJson(frag.toUtf8(), &err).isObject())
        return frag;
    return QStringLiteral("{}");
}

} // namespace

QJsonArray OpenAIResponsesProvider::formatTools(const QJsonArray& rawToolDefs) const
{
    QJsonArray result;
    for (const auto& item : rawToolDefs) {
        auto td = item.toObject();
        QJsonObject t;
        t["type"] = QStringLiteral("function");
        t["name"] = td["name"];
        t["description"] = td["description"];
        t["parameters"] = td["parameters"];
        result.append(t);
    }
    return result;
}

QJsonObject OpenAIResponsesProvider::formatToolChoice() const
{
    return QJsonObject{{"type", QStringLiteral("auto")}};
}

void OpenAIResponsesProvider::setAuthHeaders(QNetworkRequest& req, const QString& apiKey) const
{
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("MVAIChat/1.0"));
    if (!apiKey.isEmpty())
        req.setRawHeader("Authorization", ("Bearer " + apiKey).toUtf8());
}

// ---------------------------------------------------------------------------
// extractToolCall
//
// Responses API 中 function_call item 的直接格式：
//   {
//     "type": "function_call",
//     "id": "fc_xxx",
//     "name": "get_weather",
//     "arguments": "{\"location\": \"NYC\"}",
//     "status": "completed",
//     "call_id": "fc_xxx"
//   }
// 顶层提取 name / id / arguments，不再嵌套 "function" 对象。
// ---------------------------------------------------------------------------
ToolCallInfo OpenAIResponsesProvider::extractToolCall(const QJsonObject& obj) const
{
    ToolCallInfo info;
    info.name = obj["name"].toString();
    // Responses API 的 function_call item 区分 id（item 标识）和 call_id（调用标识）。
    // function_call_output 用 call_id 配对，故优先取 call_id；缺失时回退到 id。
    info.id = obj.value("call_id").toString();
    if (info.id.isEmpty()) info.id = obj["id"].toString();
    info.argsStr = obj["arguments"].toString();
    info.originalObj = obj;
    return info;
}

QJsonObject OpenAIResponsesProvider::fixEmptyArgs(const QJsonObject& obj) const
{
    auto result = obj;
    result["arguments"] = QStringLiteral("{}");
    return result;
}

// ---------------------------------------------------------------------------
// buildToolResult
//
// Responses API 使用独立的 function_call_output item 提交工具结果：
//   { "type": "function_call_output", "call_id": id, "output": content }
// 不嵌套在 user 消息中（toolResultsInUserMessage() 返回 false）。
// ---------------------------------------------------------------------------
ToolResultInfo OpenAIResponsesProvider::buildToolResult(const QString& id, const QString& content) const
{
    ToolResultInfo info;
    QString safeContent = content.trimmed().isEmpty()
        ? QStringLiteral("(empty)")
        : content;
    // 存储格式：type/call_id/output 是 Responses API 必需字段；role/tool_call_id/content
    // 供前端 bridge.ts 的 role==='tool' 分支（L204）合并显示。
    // normalizeMessages 的 function_call_output 分支只取 type/call_id/output，其余字段不会泄漏到请求体。
    info.message = QJsonObject{
        {"type", QStringLiteral("function_call_output")},
        {"call_id", id},
        {"output", safeContent},
        {"role", QStringLiteral("tool")},
        {"tool_call_id", id},
        {"content", safeContent},
    };
    info.isUserWrapped = false;
    return info;
}

// ---------------------------------------------------------------------------
// buildAssistantMessage
//
// Responses API 中 assistant 消息的 input 格式：
//   { "role": "assistant", "content": "..." }
// 工具调用通过 output 数组（type:"function_call" items）表达。
// 注意：在 input 中回吐 assistant 消息时通常不需要 output 数组，
// 但保留以支持历史往返。
// ---------------------------------------------------------------------------
AssistantMessageInfo OpenAIResponsesProvider::buildAssistantMessage(
    const QString& content, const QString& thinking, const QJsonArray& toolCalls) const
{
    AssistantMessageInfo info;
    info.message = QJsonObject{
        {"role", QStringLiteral("assistant")},
        {"content", content},
    };
    if (!toolCalls.isEmpty()) {
        // output 是 Responses API 的 input 格式；tool_calls 是前端 bridge.ts（L186）可识别的
        // 顶层格式（元素含 id + function.name/arguments，前端按 Chat 格式解析）。
        // normalizeMessages 的 assistant 分支会移除 tool_calls，不影响请求体。
        info.message["output"] = toolCalls;
        info.message["tool_calls"] = toolCalls;
    }
    if (!thinking.isEmpty())
        info.message["reasoning_content"] = thinking;
    return info;
}

// ---------------------------------------------------------------------------
// buildRequestBody
//
// Responses API 请求体结构：
//   - model / stream / tools / tool_choice / max_tokens 保持相同语义
//   - system prompt → 顶层 instructions（而非放入 messages 数组）
//   - messages → input 数组（由调用方传入已 normalize 的数据）
//   - 推理 → reasoning:{effort:...}
//   - 不支持 stream_options.include_usage（usage 在 response.completed 中返回）
//   - 不支持 tool_stream（无 glm 等第三方兼容 hack）
// ---------------------------------------------------------------------------
QJsonObject OpenAIResponsesProvider::buildRequestBody(
    const QString& model, const QJsonArray& messages, const QString& systemPrompt,
    const QJsonArray& tools, const QJsonObject& toolChoice,
    const QString& thinkingMode, int maxTokens, const QString& url) const
{
    Q_UNUSED(toolChoice);
    Q_UNUSED(url);
    QJsonObject body;
    body["model"] = model;
    body["stream"] = true;

    if (!systemPrompt.isEmpty())
        body["instructions"] = systemPrompt;

    body["input"] = messages;

    if (!tools.isEmpty()) {
        body["tools"] = tools;
        body["tool_choice"] = QStringLiteral("auto");
    }

    if (maxTokens > 0)
        body["max_output_tokens"] = maxTokens;

    // --- 推理 / 思考配置 ---
    // Responses API 通过 reasoning.effort 控制。
    // DeepSeek 扩展了 low/high/xhigh/max 四档（无 medium），并按模型内部再映射：
    //   flash: low→low, high→high, xhigh→high, max→max
    //   pro:   low→high, high→high, xhigh→max, max→max
    // 故 low/medium/high/xhigh/max 原样传递，由服务端映射；enabled/default→medium。
    // "off" 语义通过不传 reasoning 实现。
    if (thinkingMode != QStringLiteral("off")) {
        QString effort;
        if (thinkingMode == QStringLiteral("enabled") ||
            thinkingMode == QStringLiteral("default")) {
            effort = QStringLiteral("medium");
        } else {
            // low/medium/high/xhigh/max 及自定义值原样传递
            effort = thinkingMode;
        }
        body["reasoning"] = QJsonObject{{"effort", effort}};
    }

    return body;
}

// ---------------------------------------------------------------------------
// normalizeMessages
//
// 将内部消息格式转换为 DeepSeek /responses 官方 input 格式（严格按官方 schema）：
//   - tool / function_call_output 消息 → 独立 function_call_output item
//     （仅 type/call_id/output 三字段，丢弃 role/content 等 schema 外字段）
//   - assistant 消息 → message item；output/tool_calls 中的工具调用拆为独立的
//     function_call item（call_id/name/arguments，call_id 必填），reasoning_content
//     转为独立 reasoning item（官方无 reasoning_content 字段）
//   - user 消息 → 保留 role/user
//   - 移除内部字段（timing / suppressDisplay / displayType / agent 等）
//   - 合并连续同角色纯文本消息（压缩态可能产生连续 user 消息，Responses API 同样拒绝）
// ---------------------------------------------------------------------------
QJsonArray OpenAIResponsesProvider::normalizeMessages(
    const QJsonArray& messages, const QString& model, const QString& thinkingMode) const
{
    Q_UNUSED(model);
    bool keepReasoning = (thinkingMode != QStringLiteral("off"));
    QJsonArray result;
    QSet<QString> validToolCallIds;  // 已见 assistant tool_calls 的 id，用于校验 tool 结果配对
    // tool 消息拆出的图片 user 消息，延迟到非 tool 消息前统一追加：直接插在工具响应之间会
    // 打断 function_call / function_call_output 配对序列，网关按序校验即 400（同 OpenAIProvider）
    QJsonArray pendingImgUsers;

    // 状态图裁剪：post_action_state 只保留最新一条工具消息的（token 治理，见 AIChatHelper）
    int stateMsgsRemaining = AIChatHelper::countStateImageMessages(messages);
    for (const auto& m : messages) {
        auto msg = m.toObject();
        auto role = msg["role"].toString();
        // Fold provider-native history shapes (OpenAI nested tool_calls written
        // by a previously active chat/completions model, Responses "output"
        // arrays, function_call_output items) into the canonical nested form.
        // Without this, switching TO the Responses API mid-conversation rebuilds
        // zero function_call items while still registering every call id, so all
        // tool results become orphans and the gateway rejects the input order.
        msg = MessageCanonical::canonicalizeHistoryMessage(msg);
        role = msg["role"].toString();

        // --- 移除内部字段 ---
        msg.remove("timing");
        msg.remove("timestamp");
        // ChatHistory 给每条消息分配的稳定 id（前端回退/引用用），不是 API 字段。
        // 三个 provider 都必须剥掉，否则会作为未知字段进请求体（严格后端直接 400）。
        msg.remove("id");
        msg.remove("suppressDisplay");
        msg.remove("injected");
        if (msg["displayType"].toString() == "subagent") continue;
        if (msg["displayType"].toString() == "userEcho") continue;
        if (msg.value(QStringLiteral("displayOnly")).toBool()) continue;   // reply_to "user" 的展示气泡
        msg.remove("displayType");
        msg.remove("agent");
        msg.remove("displaySummary");
        msg.remove("toolType");
        msg.remove("isError");
        msg.remove("subagentHistory");
        // 移除前端展示字段 display_segments（prompt token 计数用，非 API 字段）
        msg.remove("display_segments");
        // 移除"下一步对话推荐"（仅前端展示，写在最后一条 assistant 消息上）
        msg.remove("suggestions");
        // Strip bot-to-bot relay metadata (_relay): the message body itself
        // ("[Message from X]" + text) IS the content the model must see; the
        // metadata only drives frontend rendering.
        msg.remove("_relay");

        // content: null → ""（避免 API 拒绝 null 值）
        if (msg["content"].isNull())
            msg["content"] = QString();

        if (!keepReasoning)
            msg.remove("reasoning_content");

        // 非工具条目到达前，先把上一组工具响应拆出的图片 user 消息补上
        const bool isToolItem = role == QStringLiteral("tool")
            || msg.value("type").toString() == QStringLiteral("function_call_output");
        if (!isToolItem && !pendingImgUsers.isEmpty()) {
            for (const auto& iu : pendingImgUsers)
                result.append(iu);
            pendingImgUsers = QJsonArray();
        }

        if (role == QStringLiteral("tool") ||
            msg.value("type").toString() == QStringLiteral("function_call_output")) {
            // 工具消息 → function_call_output item
            // 历史消息可能无 role（Responses 格式）或 role:null，用 type 判定兜底
            // 校验是否配对到前序 assistant 的 tool_calls，孤儿 tool 结果直接丢弃
            auto tcId = msg["tool_call_id"].toString();
            if (tcId.isEmpty()) tcId = msg["call_id"].toString();
            if (!validToolCallIds.contains(tcId)) continue;
            QJsonObject fco;
            fco["type"] = QStringLiteral("function_call_output");
            fco["call_id"] = tcId;
            QString c = msg["content"].toString();
            if (c.isEmpty()) c = msg["output"].toString();  // Responses 格式历史：内容在 output 键
            // 最后防线（见 AIChatHelper::kToolResultRequestGuardChars）。原来按 UTF-8
            // 字节数判断却按字符数切，中文内容会"判超但切不够"，两边口径改成字符。
            if (c.length() > AIChatHelper::kToolResultRequestGuardChars)
                c = c.left(AIChatHelper::kToolResultRequestGuardChars)
                    + tr("\n\n... [content truncated]");
            fco["output"] = c;
            result.append(fco);
            // MCP image content: function_call_output 不支持图片，另起 user message 放 input_image
            // 必须带 type:"message"：responses 的 input 条目按 type 校验，缺失即 400
            // InvalidParameter；且合并阶段对缺失的 type 做非 const operator[] 取值会把
            // 该键写成 null，等于把非法值发到网关上。
            QJsonArray imgs = msg.take("_mcp_images").toArray();
            imgs = AIChatHelper::filterStateImagesForRequest(imgs, stateMsgsRemaining);
            if (!imgs.isEmpty()) {
                QJsonArray imgContent;
                for (const auto& im : imgs) {
                    const QJsonObject imObj = im.toObject();
                    // 内联 data(旧记录) 或落盘 file(新记录) 按需读回
                    const QByteArray raw = AIChatHelper::loadImageData(imObj);
                    if (raw.isEmpty()) continue;
                    imgContent.append(QJsonObject{
                        {"type", QStringLiteral("input_image")},
                        {"image_url", "data:" + imObj.value("mimeType").toString() + ";base64," + QString::fromLatin1(raw.toBase64())}
                    });
                }
                // 读图全部失败时不追加空消息（空 content 的 message item 同样被拒）
                if (!imgContent.isEmpty())
                    pendingImgUsers.append(QJsonObject{
                        {"type", QStringLiteral("message")},
                        {"role", QStringLiteral("user")},
                        {"content", imgContent}
                    });
            }
        } else if (role == QStringLiteral("assistant")) {
            // assistant 消息保留 role/content；工具调用拆为独立 function_call input item
            // （官方 message item 无 output 字段，function_call 必须独立且带 call_id）
            auto collectCallIds = [&validToolCallIds](const QJsonArray& calls) {
                for (const auto& tc : calls) {
                    auto tcObj = tc.toObject();
                    auto id = tcObj.value("call_id").toString();
                    if (id.isEmpty()) id = tcObj["id"].toString();
                    if (!id.isEmpty()) validToolCallIds.insert(id);
                }
            };
            if (msg.contains("tool_calls"))
                collectCallIds(msg["tool_calls"].toArray());

            // Build function_call items from the canonical nested tool_calls
            // (history is canonicalized at loop entry, so flat Responses items
            // and the "output" array have already been folded in). Flat fields
            // are still read as a defensive fallback.
            QJsonArray fnCalls;
            for (const auto& item : msg["tool_calls"].toArray()) {
                auto it = item.toObject();
                QString callId = it.value("id").toString();
                if (callId.isEmpty()) callId = it.value("call_id").toString();
                if (callId.isEmpty()) continue;  // 无 call_id 无法配对，丢弃该调用
                const QJsonObject func = it.value("function").toObject();
                QString name = func.value("name").toString();
                if (name.isEmpty()) name = it.value("name").toString();
                QString args = func.value("arguments").toString();
                if (args.isEmpty()) args = it.value("arguments").toString();
                // 修复 400：模型偶发把 XML 模板残留粘进 arguments，发送前清洗为合法 JSON
                args = sanitizeToolCallArguments(args);
                QJsonObject fc;
                fc["type"] = QStringLiteral("function_call");
                fc["call_id"] = callId;
                fc["name"] = name;
                fc["arguments"] = args;
                fnCalls.append(fc);
            }

            msg.remove("tool_calls");
            msg.remove("tool_call_id");
            msg.remove("output");
            // Responses API 的 input message item 需要 type:"message"
            msg["type"] = QStringLiteral("message");

            // reasoning_content 不是官方字段，转为独立 reasoning item（DeepSeek 支持，
            // 位于对应 assistant 消息之前，与服务端输出顺序一致）
            if (keepReasoning) {
                const QString thinking = msg.take("reasoning_content").toString();
                if (!thinking.isEmpty()) {
                    QJsonObject rItem;
                    rItem["type"] = QStringLiteral("reasoning");
                    QJsonArray rContent;
                    rContent.append(QJsonObject{
                        {"type", QStringLiteral("reasoning_text")},
                        {"text", thinking}
                    });
                    rItem["content"] = rContent;
                    result.append(rItem);
                }
            }

            // 跳过空内容 assistant 消息 — Responses API 拒绝 content:"" 的 message item，
            // 其 function_call / reasoning items 已独立存在，无需空 message 占位
            bool emptyContent = msg.value("content").isString()
                && msg.value("content").toString().isEmpty();
            if (!emptyContent)
                result.append(msg);
            for (const auto& fc : fnCalls)
                result.append(fc);
        } else if (role == QStringLiteral("user")) {
            msg.remove("tool_call_id");
            // Responses API 的图片内容块 type 为 input_image（image_url 直接为字符串），
            // 文本块为 input_text —— 与 Chat Completions 的 image_url/text 命名不同。
            if (msg["content"].isArray()) {
                QJsonArray converted;
                for (const auto& part : msg["content"].toArray()) {
                    auto p = part.toObject();
                    auto t = p.value("type").toString();
                    if (t == QStringLiteral("image_url")) {
                        // {file,mimeType}（落盘引用）先物化为 dataUrl；读不到时 url 为空
                        // 下方 if(!url.isEmpty()) 自然跳过该块
                        const QJsonObject mu = AIChatHelper::materializeImageUrl(p.value("image_url").toObject());
                        QString url = mu.value("url").toString();
                        if (!url.isEmpty())
                            converted.append(QJsonObject{
                                {"type", QStringLiteral("input_image")},
                                {"image_url", url}
                            });
                    } else if (t == QStringLiteral("text")) {
                        // 跳过空 text 块：ARK 等网关校验 input_text 非空，
                        // 空文本视为 MissingParameter（存量历史可能含空块）
                        if (p.value("text").toString().isEmpty()) continue;
                        converted.append(QJsonObject{
                            {"type", QStringLiteral("input_text")},
                            {"text", p.value("text").toString()}
                        });
                    } else {
                        converted.append(p);
                    }
                }
                msg["content"] = converted;
            }
            // Responses API 的 input message item 需要 type:"message"
            msg["type"] = QStringLiteral("message");
            result.append(msg);
        } else {
            result.append(msg);
        }
    }

    // 尾部残留的工具图片 user 消息（历史最后一条是工具结果时不会再进循环）
    for (const auto& iu : pendingImgUsers)
        result.append(iu);

    // 合并连续同角色纯文本消息（压缩态可能产生连续 user 消息）
    // 仅合并没有 tool_calls 且 content 为纯文本/纯数组的同角色相邻消息
    {
        QJsonArray merged;
        for (int i = 0; i < result.size(); i++) {
            auto msg = result[i].toObject();
            // function_call_output 是无 role 的独立 item，不参与合并。
            // 取值一律走 value()：非 const operator[] 会往缺失键里插 null，
            // 一旦写回 result 就会把 "type": null 送上网关（本轮 400 的成因之一）。
            if (msg.value("type").toString() == QStringLiteral("function_call_output")) {
                merged.append(msg);
                continue;
            }
            auto role = msg.value("role").toString();
            if (!merged.isEmpty()) {
                auto lastObj = merged.last().toObject();
                auto lastRole = lastObj.value("role").toString();
                // 上一条也必须有 role（非 function_call_output item）
                bool canMerge = !lastRole.isEmpty()
                    && role == lastRole
                    && !msg.contains("tool_calls") && !lastObj.contains("tool_calls")
                    && msg.value("content").isString() && lastObj.value("content").isString();
                if (canMerge) {
                    QString lastContent = lastObj.value("content").toString();
                    QString curContent = msg.value("content").toString();
                    if (!curContent.isEmpty()) {
                        lastObj["content"] = lastContent.isEmpty() ? curContent : (lastContent + "\n\n" + curContent);
                        merged.replace(merged.size() - 1, lastObj);
                    }
                    continue;
                }
            }
            merged.append(msg);
        }
        result = merged;
    }

    return result;
}

bool OpenAIResponsesProvider::isStreamDone(const QString& line, const QJsonObject& parsedObj) const
{
    Q_UNUSED(parsedObj);
    return line == QStringLiteral("data: [DONE]");
}

// ---------------------------------------------------------------------------
// parseStreamLine
//
// Responses API 的 SSE 流事件格式与 Chat Completions 完全不同：
// 每条 data: 行是一个 JSON 对象，通过 type 字段区分事件类型。
//
// 处理的事件类型：
//   response.output_text.delta           → text_delta
//   response.reasoning_summary_text.delta → thinking_delta
//   response.function_call_arguments.delta → tool_input_start / tool_input_delta
//   response.completed                   → 提取 usage 并触发 tool call 收集
//   [DONE]                               → request_finish
//
// 当 [DONE] 到达时，从 toolStream 中收集所有已完成（或未完成）的工具调用。
// ---------------------------------------------------------------------------
StreamLineResult OpenAIResponsesProvider::parseStreamLine(
    const QByteArray& line,
    QJsonArray& pendingToolCalls,
    QMap<int, QJsonObject>& anthropicBlocks,
    ToolStream* toolStream) const
{
    Q_UNUSED(anthropicBlocks);
    StreamLineResult r;

    // SSE 协议中非 "data: " 开头的行静默忽略（注释行、元数据行等）
    // NOTE: the space after the colon is optional per the SSE spec — accept both
    // "data:{...}" and "data: {...}" (see OpenAIProvider::parseStreamLine).
    if (!line.startsWith("data:"))
        return r;

    auto data = QByteArray(line.mid(5)).trimmed();
    if (data == "[DONE]") {
        // 流结束：将 toolStream 中累积的 unfinished 工具调用转为 pendingToolCalls
        if (toolStream && toolStream->size() > 0)
            pendingToolCalls = toolStream->finishAll();
        r.eventType = QStringLiteral("request_finish");
        return r;
    }

    auto doc = QJsonDocument::fromJson(data);
    if (!doc.isObject())
        return r;

    auto obj = doc.object();
    // DeepSeek 文档称事件类型在 event 字段；OpenAI 规范为 type 字段，两者都兼容。
    QString eventType = obj.contains(QStringLiteral("type"))
        ? obj[QStringLiteral("type")].toString()
        : obj[QStringLiteral("event")].toString();

    // ======== 文本增量 ========
    if (eventType == QStringLiteral("response.output_text.delta")) {
        r.textDelta = obj["delta"].toString();
        if (!r.textDelta.isEmpty())
            r.eventType = QStringLiteral("text_delta");
        return r;
    }

    // ======== 推理/思考增量 ========
    // OpenAI 输出 reasoning_summary_text；DeepSeek 输出 reasoning_text（思维链），
    // 且不支持 summary，两者都监听。
    if (eventType == QStringLiteral("response.reasoning_summary_text.delta") ||
        eventType == QStringLiteral("response.reasoning_text.delta")) {
        r.thinkingDelta = obj["delta"].toString();
        if (!r.thinkingDelta.isEmpty())
            r.eventType = QStringLiteral("thinking_delta");
        return r;
    }

    // ======== 工具调用增量（函数参数） ========
    // 每个 function_call 通过独立的 item_id 标识，
    // 第一个 delta 包含 name，后续 delta 只有 arguments 增量。
    // 使用 item_id 的哈希值作为 toolStream 的 int key。
    if (eventType == QStringLiteral("response.function_call_arguments.delta")) {
        if (!toolStream)
            return r;

        QString itemId = obj["item_id"].toString();
        int idx = qHash(itemId);
        QString name = obj["name"].toString();
        QString delta = obj["delta"].toString();

        if (toolStream->has(idx)) {
            toolStream->appendExisting(idx, delta);
            r.eventType = QStringLiteral("tool_input_delta");
        } else {
            // 首次出现：tool_call_id 使用 item_id（保证全局唯一）
            toolStream->appendOrStart(idx, itemId, name, delta);
            r.eventType = QStringLiteral("tool_input_start");
        }

        r.blockIndex = idx;
        r.toolCallId = itemId;
        r.toolName = name;
        return r;
    }

    // ======== 响应完成事件 ========
    // response.completed 携带完整的最终 response，其中 usage 为准确用量。
    // 同时从 output items 中提取最终的 function_call 信息，并提取 status 作为 finishReason。
    if (eventType == QStringLiteral("response.completed")) {
        auto resp = obj["response"].toObject();

        // 提取 token 用量并映射字段名以复用 TokenUsage 结构
        if (resp.contains("usage") && resp["usage"].isObject()) {
            auto usageObj = resp["usage"].toObject();
            QJsonObject mapped;
            mapped["prompt_tokens"] = usageObj["input_tokens"].toInt(0);
            mapped["completion_tokens"] = usageObj["output_tokens"].toInt(0);
            if (usageObj.contains("input_tokens_details")) {
                auto details = usageObj["input_tokens_details"].toObject();
                QJsonObject promptDetails;
                promptDetails["cached_tokens"] = details["cached_tokens"].toInt(0);
                mapped["prompt_tokens_details"] = promptDetails;
            }
            if (usageObj.contains("output_tokens_details")) {
                auto details = usageObj["output_tokens_details"].toObject();
                QJsonObject compDetails;
                compDetails["reasoning_tokens"] = details["reasoning_tokens"].toInt(0);
                mapped["completion_tokens_details"] = compDetails;
            }
            r.metadata[QStringLiteral("usage")] = mapped;
        }

        // 收集最终的工具调用（覆盖 toolStream 中的中间状态）
        auto output = resp["output"].toArray();
        QJsonArray finalToolCalls;
        for (const auto& item : output) {
            auto itemObj = item.toObject();
            if (itemObj["type"].toString() == QStringLiteral("function_call")) {
                QJsonObject fc;
                // 优先用 call_id（配对 function_call_output），回退到 id
                fc["id"] = itemObj.value("call_id").toString();
                if (fc["id"].toString().isEmpty()) fc["id"] = itemObj["id"].toString();
                fc["type"] = QStringLiteral("function_call");
                fc["name"] = itemObj["name"].toString();
                fc["arguments"] = itemObj["arguments"].toString();
                finalToolCalls.append(fc);
            }
        }

        if (!finalToolCalls.isEmpty()) {
            pendingToolCalls = finalToolCalls;
            // 清理 toolStream（已完成收集，不再需要流式中间状态）
            if (toolStream)
                toolStream->clear();
        }

        // 从 response.status 提取 finishReason，供 handleStreamFinished 判断错误/完成分支
        // status 取值：completed / incomplete / failed / cancelled 等
        QString status = resp["status"].toString();
        if (!status.isEmpty()) {
            r.metadata[QStringLiteral("finish_reason")] = status;
            if (status == QStringLiteral("completed")) {
                // 由 pendingToolCalls 是否为空决定后续 needsFollowUp；此处不预设 finishReason，
                // 由下方统一发出 request_finish 收尾（DeepSeek 流无 [DONE]）。
            } else if (status == QStringLiteral("incomplete")) {
                r.finishReason = QStringLiteral("length");
            } else if (status == QStringLiteral("failed") || status == QStringLiteral("cancelled")) {
                r.finishReason = status;
            } else {
                r.finishReason = status;
            }
        }

        // DeepSeek 流以 response.completed 结束，没有 data: [DONE]（官方文档明确），
        // 故在此发出 request_finish 收尾；OpenAI 若带 [DONE] 仍由上方分支处理。
        r.eventType = QStringLiteral("request_finish");
        return r;
    }

    // ======== 响应不完整 ========
    // 流的终止事件之一（无 [DONE]），转为 provider_error 展示截断原因。
    if (eventType == QStringLiteral("response.incomplete")) {
        r.metadata[QStringLiteral("finish_reason")] = QStringLiteral("incomplete");
        auto resp = obj["response"].toObject();
        if (resp.contains("usage") && resp["usage"].isObject()) {
            auto usageObj = resp["usage"].toObject();
            QJsonObject mapped;
            mapped["prompt_tokens"] = usageObj["input_tokens"].toInt(0);
            mapped["completion_tokens"] = usageObj["output_tokens"].toInt(0);
            r.metadata[QStringLiteral("usage")] = mapped;
        }
        // 提取不完整原因（incomplete_details.reason：max_output_tokens / content_filter / ...）
        QString reason = resp.value("incomplete_details").toObject().value("reason").toString();
        if (reason.isEmpty()) reason = QStringLiteral("unknown");
        r.eventType = QStringLiteral("provider_error");
        r.finishReason = QStringLiteral("incomplete");
        r.message = QStringLiteral("Response incomplete: %1").arg(reason);
        return r;
    }

    if (eventType == QStringLiteral("response.failed")) {
        r.metadata[QStringLiteral("finish_reason")] = QStringLiteral("failed");
        auto resp = obj["response"].toObject();
        auto err = resp["error"].toObject();
        if (!err.isEmpty())
            r.metadata[QStringLiteral("error")] = err;
        // 提取错误码与消息
        QString code = err.value("code").toString();
        QString errMsg = err.value("message").toString();
        if (errMsg.isEmpty()) {
            // 兜底：错误对象整体转字符串
            errMsg = QString::fromUtf8(QJsonDocument(err).toJson(QJsonDocument::Compact));
        }
        r.eventType = QStringLiteral("provider_error");
        r.finishReason = QStringLiteral("failed");
        r.message = code.isEmpty()
            ? QStringLiteral("Response failed: %1").arg(errMsg)
            : QStringLiteral("Response failed [%1]: %2").arg(code, errMsg);
        return r;
    }

    // ======== 错误事件兜底 ========
    // 网关上游故障可能以 HTTP 200 + 非标准错误事件收流：顶层 {"type":"error",...}
    // 或无 type 的裸 {"error":{...}}（不落入任何 response.* 分支）。此前静默忽略
    // 会被当成"干净结束、零输出"→ 界面只显示"空响应"占位文案，真实原因被掩盖。
    // 只认这两种形状，避免误伤恰好带 message/code 字段的普通 response.* 事件。
    const bool isTopLevelErrorEvent = eventType == QStringLiteral("error")
        || (eventType.isEmpty() && obj.contains(QStringLiteral("error")));
    if (isTopLevelErrorEvent) {
        auto errObj = obj.value(QStringLiteral("error")).toObject();
        QString errCode = obj.value(QStringLiteral("code")).toString();
        QString errMsg = obj.value(QStringLiteral("message")).toString();
        if (errCode.isEmpty())
            errCode = errObj.value(QStringLiteral("code")).toString();
        if (errMsg.isEmpty())
            errMsg = errObj.value(QStringLiteral("message")).toString();
        if (errMsg.isEmpty())
            errMsg = QString::fromUtf8(QJsonDocument(errObj.isEmpty() ? obj : errObj)
                                           .toJson(QJsonDocument::Compact).left(500));
        r.metadata[QStringLiteral("finish_reason")] = QStringLiteral("failed");
        r.eventType = QStringLiteral("provider_error");
        r.finishReason = QStringLiteral("failed");
        r.message = errCode.isEmpty()
            ? QStringLiteral("Response error: %1").arg(errMsg)
            : QStringLiteral("Response error [%1]: %2").arg(errCode, errMsg);
        return r;
    }

    // 其他事件类型（response.created / in_progress / output_text.done 等）静默忽略

    return r;
}

// ---------------------------------------------------------------------------
// extractTokenUsage
//
// 从 parseStreamLine 已映射到 Chat API 字段名的 usage 对象中提取用量。
// 注意：Responses API 的原始字段名为 input_tokens / output_tokens，
// 已在 parseStreamLine 中映射为 prompt_tokens / completion_tokens，以保证
// 复现 TokenUsage 结构的一致提取。
// ---------------------------------------------------------------------------
TokenUsage OpenAIResponsesProvider::extractTokenUsage(const QJsonObject& usageObj) const
{
    TokenUsage tu;
    tu.m_providerType = QStringLiteral("openai-responses");

    tu.m_promptTokens = usageObj["prompt_tokens"].toInt(0);
    tu.m_completionTokens = usageObj["completion_tokens"].toInt(0);

    auto compDetails = usageObj["completion_tokens_details"].toObject();
    if (compDetails.contains("reasoning_tokens"))
        tu.m_reasoningTokens = compDetails["reasoning_tokens"].toInt(0);

    auto details = usageObj["prompt_tokens_details"].toObject();
    if (details.contains("cached_tokens")) {
        tu.m_cacheHitTokens = details["cached_tokens"].toInt(0);
        tu.m_cacheMissTokens = qMax(0, tu.m_promptTokens - tu.m_cacheHitTokens);
    } else {
        tu.m_cacheHitTokens = 0;
        tu.m_cacheMissTokens = tu.m_promptTokens;
    }

    if (tu.m_promptTokens < 0) tu.m_promptTokens = 0;
    if (tu.m_completionTokens < 0) tu.m_completionTokens = 0;
    if (tu.m_cacheHitTokens < 0) tu.m_cacheHitTokens = 0;
    if (tu.m_cacheMissTokens < 0) tu.m_cacheMissTokens = 0;

    return tu;
}

// ---------------------------------------------------------------------------
// simpleComplete（非流式单次补全）
//
// 复用 buildRequestBody 的主聊天协议处理（instructions/input/reasoning 映射），
// 标题生成等轻量场景覆写 stream=false。解析兼容 output_text / text 两种块类型，
// 并从 reasoning item 兜底提取（部分服务端即使 reasoning 已关仍可能强制思考）。
// ---------------------------------------------------------------------------
void OpenAIResponsesProvider::simpleComplete(const SimpleCompleteRequest& req)
{
    QJsonArray input;
    QJsonObject userItem;
    userItem[QStringLiteral("role")] = QStringLiteral("user");
    userItem[QStringLiteral("type")] = QStringLiteral("message");
    if (!req.imageDataUrl.isEmpty()) {
        // Vision relay (Batch 9): the Responses API uses input_text / input_image items.
        QJsonArray content;
        content.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("input_text")},
                                   {QStringLiteral("text"), req.userContent}});
        content.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("input_image")},
                                   {QStringLiteral("image_url"), req.imageDataUrl}});
        userItem[QStringLiteral("content")] = content;
    } else {
        userItem[QStringLiteral("content")] = req.userContent;
    }
    input.append(userItem);
    QJsonObject body = buildRequestBody(req.model, input, req.systemPrompt,
                                        QJsonArray(), QJsonObject(),
                                        req.thinkingMode, req.maxTokens, req.url);
    body[QStringLiteral("stream")] = false;

    auto* mgr = new QNetworkAccessManager(this);
    QNetworkRequest networkReq((QUrl(req.url)));
    networkReq.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    networkReq.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("MVAIChat/1.0"));
    setAuthHeaders(networkReq, req.apiKey);
    // 模型条目自定义请求头（网关要求时缺失会直接 400，轻量请求表现为"静默无结果"）
    AIChatHelper::applyCustomHeaders(networkReq, req.headers);
    networkReq.setTransferTimeout(req.timeoutMs);

    QNetworkReply* reply = mgr->post(networkReq,
        QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, mgr, reply]() {
        const auto err = reply->error();
        const QByteArray data = reply->readAll();
        QString errText = reply->errorString();
        reply->deleteLater();
        mgr->deleteLater();
        if (err != QNetworkReply::NoError) {
            // 网关错误响应（配额/限频/参数等）通常带 JSON error.message
            QJsonParseError pe{};
            const auto doc = QJsonDocument::fromJson(data, &pe);
            if (pe.error == QJsonParseError::NoError && doc.isObject()) {
                const auto errObj = doc.object().value(QStringLiteral("error")).toObject();
                const QString msg = errObj.value(QStringLiteral("message")).toString();
                if (!msg.isEmpty())
                    errText = errText + QStringLiteral(" | ") + msg;
            }
            Q_EMIT simpleCompleteFinished(false, QString(), errText);
            return;
        }
        QJsonParseError pe{};
        const auto doc = QJsonDocument::fromJson(data, &pe);
        if (pe.error != QJsonParseError::NoError || !doc.isObject()) {
            Q_EMIT simpleCompleteFinished(false, QString(), QStringLiteral("invalid JSON response"));
            return;
        }
        const auto root = doc.object();
        QString text;
        const auto output = root.value(QStringLiteral("output")).toArray();
        for (const auto& v : output) {
            const auto item = v.toObject();
            if (item.value(QStringLiteral("type")).toString() != QStringLiteral("message")) continue;
            const auto content = item.value(QStringLiteral("content")).toArray();
            for (const auto& c : content) {
                const auto blk = c.toObject();
                const QString bt = blk.value(QStringLiteral("type")).toString();
                if (bt == QStringLiteral("output_text") || bt == QStringLiteral("text"))
                    text += blk.value(QStringLiteral("text")).toString();
            }
            if (!text.trimmed().isEmpty()) break;
        }
        if (text.trimmed().isEmpty()) {
            // 兜底：message 空时取 reasoning item 的思考文本（与 Chat 分支的
            // reasoning_content 兜底一致），保证思考型模型不返回空结果
            for (const auto& v : output) {
                const auto item = v.toObject();
                if (item.value(QStringLiteral("type")).toString() != QStringLiteral("reasoning")) continue;
                const auto content = item.value(QStringLiteral("content")).toArray();
                for (const auto& c : content) {
                    const auto blk = c.toObject();
                    if (blk.value(QStringLiteral("type")).toString() == QStringLiteral("reasoning_text"))
                        text += blk.value(QStringLiteral("text")).toString();
                }
                if (!text.trimmed().isEmpty()) break;
            }
        }
        if (text.trimmed().isEmpty())
            Q_EMIT simpleCompleteFinished(false, QString(), QStringLiteral("empty result"));
        else
            Q_EMIT simpleCompleteFinished(true, text.trimmed(), QString());
    });
}