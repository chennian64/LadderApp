#include "OpenAIProvider.h"
#include "ToolStream.h"
#include "AIChatHelper.h"
#include "MessageCanonical.h"
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>

QJsonArray OpenAIProvider::formatTools(const QJsonArray& rawToolDefs) const
{
    QJsonArray result;
    for (const auto& item : rawToolDefs) {
        auto td = item.toObject();
        QJsonObject t;
        t["type"] = QStringLiteral("function");
        QJsonObject f;
        f["name"] = td["name"];
        f["description"] = td["description"];
        f["parameters"] = td["parameters"];
        t["function"] = f;
        result.append(t);
    }
    return result;
}

QJsonObject OpenAIProvider::formatToolChoice() const
{
    return QJsonObject{{"type", QStringLiteral("auto")}};
}

void OpenAIProvider::setAuthHeaders(QNetworkRequest& req, const QString& apiKey) const
{
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("MVAIChat/1.0"));
    if (!apiKey.isEmpty())
        req.setRawHeader("Authorization", ("Bearer " + apiKey).toUtf8());
}

ToolCallInfo OpenAIProvider::extractToolCall(const QJsonObject& obj) const
{
    ToolCallInfo info;
    auto func = obj["function"].toObject();
    info.name = func["name"].toString();
    info.id = obj["id"].toString();
    info.argsStr = func["arguments"].toString();
    info.originalObj = obj;
    return info;
}

QJsonObject OpenAIProvider::fixEmptyArgs(const QJsonObject& obj) const
{
    auto result = obj;
    auto func = result["function"].toObject();
    func["arguments"] = QStringLiteral("{}");
    result["function"] = func;
    return result;
}

ToolResultInfo OpenAIProvider::buildToolResult(const QString& id, const QString& content) const
{
    ToolResultInfo info;
    QString safeContent = content.trimmed().isEmpty()
        ? QStringLiteral("(empty)")
        : content;
    info.message = QJsonObject{
        {"role", QStringLiteral("tool")},
        {"tool_call_id", id},
        {"content", safeContent},
    };
    info.isUserWrapped = false;
    return info;
}

AssistantMessageInfo OpenAIProvider::buildAssistantMessage(
    const QString& content, const QString& thinking, const QJsonArray& toolCalls) const
{
    AssistantMessageInfo info;
    info.message = QJsonObject{
        {"role", QStringLiteral("assistant")},
        {"content", content},
    };
    if (!toolCalls.isEmpty())
        info.message["tool_calls"] = toolCalls;
    if (!thinking.isEmpty())
        info.message["reasoning_content"] = thinking;
    return info;
}

QJsonObject OpenAIProvider::buildRequestBody(
    const QString& model, const QJsonArray& messages, const QString& systemPrompt,
    const QJsonArray& tools, const QJsonObject& toolChoice,
    const QString& thinkingMode, int maxTokens,const QString& url) const
{
    Q_UNUSED(toolChoice)
    Q_UNUSED(url)
    QJsonObject body;
    body["model"] = model;
    body["stream"] = true;
    QString mid = model.toLower();
    // if (mid.contains("kimi"))
    //     body["temperature"] = 0.2;
    body["stream_options"] = QJsonObject{{"include_usage", true}};
    //{
        // static const QStringList noStreamOptions = {
        //     // 非 OpenAI 原生 API 通常不支持 stream_options
        //     "claude", "anthropic",    // Anthropic
        //     "gemini",                 // Google
        //     "deepseek",               // DeepSeek
        //     "kimi", "moonshot",       // Moonshot AI (Kimi)
        //     "qwen",                   // 通义千问 (阿里)
        //     "glm",                    // 智谱
        //     "minimax", "mimo",        // MiniMax
        //     "mistral",                // Mistral AI
        //     "grok",                   // xAI
        //     "llama", "meta",          // Meta Llama
        //     "hy3"                     // 海盐/Hy3
        // };
        // bool skip = false;
        // for (const auto& s : noStreamOptions) {
        //     if (mid.contains(s)) { skip = true; break; }
        // }
        // if (!skip)
    //}
    QJsonArray msgs;
    msgs.append(QJsonObject{{"role", "system"}, {"content", systemPrompt}});
    for (const auto& m : messages)
        msgs.append(m);
    body["messages"] = msgs;

    if (!tools.isEmpty()) {
        body["tools"] = tools;
        body["tool_choice"] = QStringLiteral("auto");
    }

    if (maxTokens > 0)
        body["max_tokens"] = maxTokens;

    {
        // 走 opencode Go/Zen 网关的非 OpenAI 原生模型，官方客户端均不传 thinking
        static const QStringList noThinking = {
            "kimi", "moonshot","glm", "qwen",
            "minimax", "mimo",
            "mistral", "grok", "llama", "meta", "hy3"
        };
        bool skipThinking = false;
        for (const auto& s : noThinking) {
            if (mid.contains(s)) { skipThinking = true; break; }
        }

        if (thinkingMode == QStringLiteral("off")) {
            body["thinking"] = QJsonObject{{"type", "disabled"}};
        } else if (thinkingMode == QStringLiteral("default") || thinkingMode == QStringLiteral("enabled")) {
            if (!skipThinking)
                body["thinking"] = QJsonObject{{"type", "enabled"}};
        } else {
            if (!skipThinking){
                body["thinking"] = QJsonObject{{"type", "enabled"}};
                body["reasoning_effort"] = thinkingMode;
            }
        }
    }
    return body;
}

QJsonArray OpenAIProvider::normalizeMessages(const QJsonArray& messages, const QString& model, const QString& thinkingMode) const
{
    Q_UNUSED(model);
    // thinking 启用时，assistant 消息中 tool_calls 必须附带 reasoning_content
    // （DeepSeek、Kimi K2.6 等模型有此要求），否则 API 返回 400。
    // thinking 关闭时则无需保留。
    bool keepReasoning = (thinkingMode != QStringLiteral("off"));
    QJsonArray result;
    QSet<QString> validToolCallIds;
    QJsonArray pendingImgUsers;  // tool 消息拆出的图片 user 消息，延迟到非 tool 消息前统一追加，
                                 // 避免插入 tool 响应序列中间导致 API 校验失败
    // 状态图裁剪：post_action_state 只保留最新一条工具消息的（token 治理，见 AIChatHelper）
    int stateMsgsRemaining = AIChatHelper::countStateImageMessages(messages);
    for (const auto& m : messages) {
        auto msg = m.toObject();
        msg.remove("timing");
        msg.remove("timestamp");
        // ChatHistory 给每条消息分配的稳定 id（前端回退/引用用），不是 API 字段。
        // 三个 provider 都必须剥掉，否则会作为未知字段进请求体（严格后端直接 400）。
        msg.remove("id");
        msg.remove("suppressDisplay");
        msg.remove("injected");
        // 过滤 displayOnly 消息（如子代理完整历史显示、/spec /goal 原始用户回显）
        if (msg["displayType"].toString() == "subagent") continue;
        if (msg["displayType"].toString() == "userEcho") continue;
        if (msg.value(QStringLiteral("displayOnly")).toBool()) continue;   // reply_to "user" 的展示气泡
        // Fold any provider-native history shape (Responses flat tool_calls /
        // function_call_output items, assistant "output" arrays) into the
        // canonical nested form before the cleaning logic below. Without this,
        // a mid-conversation switch from the Responses API silently drops every
        // tool call (flat items carry no function.name) and leaks the
        // Responses-only "output" field into the request body.
        msg = MessageCanonical::canonicalizeHistoryMessage(msg);
        msg.remove("displayType");
        msg.remove("agent");
        msg.remove("displaySummary");
        msg.remove("toolType");
        msg.remove("isError");
        // 移除 subagentHistory 字段（显示用，不发给 API）
        msg.remove("subagentHistory");
        // 移除前端展示字段 display_segments（prompt token 计数用，非 API 字段）
        msg.remove("display_segments");
        // 移除"下一步对话推荐"（仅前端展示，写在最后一条 assistant 消息上）
        msg.remove("suggestions");
        // Strip bot-to-bot relay metadata (_relay): the message body itself
        // ("[Message from X]" + text) IS the content the model must see; the
        // metadata only drives frontend rendering.
        msg.remove("_relay");
        // 移除顶层 type 字段（前端/内部可能注入 type:null，OpenAI messages 不使用顶层 type）
        msg.remove("type");
        // content: null → ""（避免API拒绝null值）
        if (msg["content"].isNull())
            msg["content"] = QString();
        if (!keepReasoning)
            msg.remove("reasoning_content");
        if (msg.contains("tool_calls")) {
            auto tcs = msg["tool_calls"].toArray();
            QJsonArray cleanTcs;
            for (const auto& tc : tcs) {
                auto tcObj = tc.toObject();
                tcObj.remove("index");
                auto func = tcObj["function"].toObject();
                if (!func["name"].toString().isEmpty()) {
                    cleanTcs.append(tcObj);
                    validToolCallIds.insert(tcObj["id"].toString());
                }
            }
            if (cleanTcs.isEmpty()) {
                if (msg["content"].toString().isEmpty()) continue;
                msg.remove("tool_calls");
            } else {
                msg["tool_calls"] = cleanTcs;
                // Moonshot API 拒绝 content="" 与 tool_calls 同时出现
                if (msg["content"].toString().isEmpty())
                    msg.remove("content");
            }
        }
        if (msg["role"].toString() == "tool") {
            auto tcId = msg["tool_call_id"].toString();
            if (!validToolCallIds.contains(tcId)) continue;
            auto c = msg["content"].toString();
            // 最后防线（见 AIChatHelper::kToolResultRequestGuardChars）。原来按 UTF-8
            // 字节数判断却按字符数切，中文内容会"判超但切不够"，两边口径改成字符。
            if (c.length() > AIChatHelper::kToolResultRequestGuardChars)
                msg["content"] = c.left(AIChatHelper::kToolResultRequestGuardChars)
                    + tr("\n\n... [content truncated]");
            // MCP image content: tool message 不能含图片，另起一条 user message 放 image_url
            QJsonArray imgs = msg.take("_mcp_images").toArray();
            imgs = AIChatHelper::filterStateImagesForRequest(imgs, stateMsgsRemaining);
            result.append(msg);
            if (!imgs.isEmpty()) {
                QJsonArray imgContent;
                for (const auto& im : imgs) {
                    const QJsonObject imObj = im.toObject();
                    // 内联 data(旧记录) 或落盘 file(新记录) 按需读回
                    const QByteArray raw = AIChatHelper::loadImageData(imObj);
                    if (raw.isEmpty()) continue;
                    imgContent.append(QJsonObject{
                        {"type", QStringLiteral("image_url")},
                        {"image_url", QJsonObject{
                            {"url", "data:" + imObj.value("mimeType").toString() + ";base64," + QString::fromLatin1(raw.toBase64())}
                        }}
                    });
                }
                pendingImgUsers.append(QJsonObject{{"role", QStringLiteral("user")}, {"content", imgContent}});
            }
            continue;
        }
        // user 消息 content 数组中的图片块：{file,mimeType}（落盘引用）按需读回为
        // dataUrl 再透传（API 只认 data/http url）；读不到的块直接丢弃，避免把
        // 空 url 块发给 API 被整条拒绝。存量内联 dataUrl 不受影响。
        if (msg["content"].isArray()) {
            QJsonArray cArr = msg["content"].toArray();
            bool changed = false;
            for (int ci = 0; ci < cArr.size(); ++ci) {
                auto part = cArr[ci].toObject();
                // 跳过空 text 块：OpenAI 系网关校验 text 非空（存量历史可能含空块）
                if (part.value("type").toString() == QLatin1String("text")
                    && part.value("text").toString().isEmpty()) {
                    cArr.removeAt(ci); --ci; changed = true; continue;
                }
                if (part.value("type").toString() != QLatin1String("image_url")) continue;
                auto iuObj = part.value("image_url").toObject();
                if (!iuObj.value("url").toString().isEmpty()) continue;  // 存量内联，无需转换
                const QJsonObject mu = AIChatHelper::materializeImageUrl(iuObj);
                if (mu.isEmpty()) { cArr.removeAt(ci); --ci; changed = true; continue; }
                part["image_url"] = mu;
                cArr[ci] = part;
                changed = true;
            }
            if (changed) msg["content"] = cArr;
        }
        for (const auto& iu : pendingImgUsers)
            result.append(iu);
        pendingImgUsers = QJsonArray();
        result.append(msg);
    }
    for (const auto& iu : pendingImgUsers)
        result.append(iu);
    // 合并连续的同角色消息（压缩后可能产生连续 user 消息）
    // 只合并没有 tool_calls 且 content 为纯文本的消息
    {
        QJsonArray merged;
        for (int i = 0; i < result.size(); i++) {
            auto msg = result[i].toObject();
            if (!merged.isEmpty() &&
                msg["role"].toString() == merged.last().toObject()["role"].toString() &&
                !msg.contains("tool_calls") && !merged.last().toObject().contains("tool_calls") &&
                msg["role"].toString() != QStringLiteral("tool") &&
                msg["content"].isString() && merged.last().toObject()["content"].isString()) {
                auto lastObj = merged.last().toObject();
                QString lastContent = lastObj["content"].toString();
                QString curContent = msg["content"].toString();
                if (!curContent.isEmpty()) {
                    lastObj["content"] = lastContent.isEmpty() ? curContent : (lastContent + "\n\n" + curContent);
                    merged.replace(merged.size() - 1, lastObj);
                }
                continue;
            }
            merged.append(msg);
        }
        result = merged;
    }
    return result;
}

bool OpenAIProvider::isStreamDone(const QString& line, const QJsonObject& parsedObj) const
{
    Q_UNUSED(parsedObj);
    return line == QStringLiteral("data: [DONE]");
}

StreamLineResult OpenAIProvider::parseStreamLine(
    const QByteArray& line,
    QJsonArray& pendingToolCalls, QMap<int, QJsonObject>& anthropicBlocks,
    ToolStream* toolStream) const
{
    Q_UNUSED(anthropicBlocks);
    StreamLineResult r;

    // SSE 协议中，不以 "data: " 开头的行可能是注释、事件类型或其他元数据行，
    // 这些行不属于消息载荷，应静默忽略——这是标准 SSE 行为的预期设计。
    // NOTE: the space after the colon is OPTIONAL per the SSE spec, and gateways
    // relay whatever upstream emits: some send "data:{...}", some "data: {...}".
    // Matching only "data: " dropped every chunk of such a stream (content,
    // reasoning, tool_calls, usage, [DONE]) leaving a blank reply.
    if (!line.startsWith("data:")) {

        return r;
    }
    auto data = QByteArray(line.mid(5)).trimmed();
    if (data == "[DONE]") {
        if (toolStream && toolStream->size() > 0) {
            pendingToolCalls = toolStream->finishAll();
        }
        r.eventType = QStringLiteral("request_finish");
        return r;
    }

    auto doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {

        return r;
    }
    auto obj = doc.object();

    // 先提取 usage（某些模型如 Kimi 在 choices 为空的最后 chunk 中返回 usage）
    if (obj.contains("usage") && obj["usage"].isObject()) {
        auto usageObj = obj["usage"].toObject();
        if (!usageObj.isEmpty())
            r.metadata[QStringLiteral("usage")] = usageObj;
    }

    auto choices = obj["choices"].toArray();
    if (choices.isEmpty()) {
        // HTTP 200 + 裸 error 对象（无 choices）：部分网关上游故障时这样收流。
        // 此前静默忽略 → 被当成"干净结束、零输出"，界面只显示"空响应"占位文案，
        // 真实原因被掩盖；转 provider_error 上抛。带 usage 的收尾 chunk（Kimi 等）
        // 无 error 字段，仍从上方提取 usage 后原样返回。
        auto errObj = obj.value(QStringLiteral("error")).toObject();
        if (!errObj.isEmpty()) {
            QString errMsg = errObj.value(QStringLiteral("message")).toString();
            const QString errCode = errObj.value(QStringLiteral("code")).toString();
            if (errMsg.isEmpty())
                errMsg = QString::fromUtf8(QJsonDocument(errObj)
                                               .toJson(QJsonDocument::Compact).left(500));
            r.metadata[QStringLiteral("finish_reason")] = QStringLiteral("failed");
            r.eventType = QStringLiteral("provider_error");
            r.finishReason = QStringLiteral("failed");
            r.message = errCode.isEmpty()
                ? QStringLiteral("Response error: %1").arg(errMsg)
                : QStringLiteral("Response error [%1]: %2").arg(errCode, errMsg);
        }
        return r;
    }

    auto choice = choices[0].toObject();
    auto fr = choice["finish_reason"].toString();
    if (!fr.isEmpty() && fr != "stop")
        r.finishReason = fr;
    // 始终记录 finishReason 供日志诊断，但 stop 不设置到 r.finishReason（保持原有语义）
    if (!fr.isEmpty())
        r.metadata[QStringLiteral("finish_reason")] = fr;

    auto delta = choice["delta"].toObject();
    if (delta.contains("reasoning_content"))
        r.thinkingDelta = delta["reasoning_content"].toString();

    if (delta.contains("tool_calls") && toolStream) {
        auto tcArray = delta["tool_calls"].toArray();
        for (const auto& tc : tcArray) {
            auto tcObj = tc.toObject();
            int idx = tcObj["index"].toInt();
            r.blockIndex = idx;
            auto deltaFunc = tcObj["function"].toObject();
            tcObj.remove("index");
            QString id = tcObj["id"].toString();
            QString name = deltaFunc["name"].toString();
            if (name.isEmpty()) name = tcObj["name"].toString();
            QString text = deltaFunc["arguments"].toString();
            if (toolStream->has(idx)) {
                toolStream->appendExisting(idx, text);
                r.eventType = QStringLiteral("tool_input_delta");
                r.toolCallId = id;
                r.toolName = name;
            } else {
                toolStream->appendOrStart(idx, id, name, text);
                r.eventType = QStringLiteral("tool_input_start");
                r.toolCallId = id;
                r.toolName = name;
            }
        }
    }

    r.textDelta = delta["content"].toString();
    if (!r.textDelta.isEmpty() && r.eventType.isEmpty())
        r.eventType = QStringLiteral("text_delta");
    if (!r.thinkingDelta.isEmpty() && r.eventType.isEmpty())
        r.eventType = QStringLiteral("thinking_delta");

    // Debug: log when both content and reasoning are empty and no tool_calls (potential empty chunk)


    return r;
}

TokenUsage OpenAIProvider::extractTokenUsage(const QJsonObject& usageObj) const
{
    TokenUsage tu;
    tu.m_providerType = QStringLiteral("openai");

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
// simpleComplete（非流式单次补全，Chat Completions 格式）
//
// 复用 buildRequestBody 的主聊天构造，覆写 stream=false 并移除仅流式需要的
// stream_options。解析 content，空时回退 reasoning_content（DeepSeek 等
// 思考型 Chat 模型把思考放该字段，与主聊天解析一致）。
// ---------------------------------------------------------------------------
void OpenAIProvider::simpleComplete(const SimpleCompleteRequest& req)
{
    QJsonArray msgs;
    QJsonObject userMsg;
    userMsg[QStringLiteral("role")] = QStringLiteral("user");
    if (!req.imageDataUrl.isEmpty()) {
        // Vision relay (Batch 9): send text + image as a content array so a vision model
        // can read the attachment. Text-only requests keep the plain string content.
        QJsonArray content;
        content.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("text")},
                                   {QStringLiteral("text"), req.userContent}});
        content.append(QJsonObject{{QStringLiteral("type"), QStringLiteral("image_url")},
                                   {QStringLiteral("image_url"),
                                    QJsonObject{{QStringLiteral("url"), req.imageDataUrl}}}});
        userMsg[QStringLiteral("content")] = content;
    } else {
        userMsg[QStringLiteral("content")] = req.userContent;
    }
    msgs.append(userMsg);
    QJsonObject body = buildRequestBody(req.model, msgs, req.systemPrompt,
                                        QJsonArray(), QJsonObject(),
                                        req.thinkingMode, req.maxTokens, req.url);
    body[QStringLiteral("stream")] = false;
    body.remove(QStringLiteral("stream_options"));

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
            // 网关错误响应（配额/限频/参数等）通常带 JSON error.message，
            // 拼进错误文本让用户看到真实原因（HTTP/2 下 errorString 的状态文本为空）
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
        const auto choices = root.value(QStringLiteral("choices")).toArray();
        if (!choices.isEmpty()) {
            const auto msg = choices.first().toObject().value(QStringLiteral("message")).toObject();
            text = msg.value(QStringLiteral("content")).toString();
            if (text.trimmed().isEmpty())
                text = msg.value(QStringLiteral("reasoning_content")).toString();
        }
        if (text.trimmed().isEmpty())
            Q_EMIT simpleCompleteFinished(false, QString(), QStringLiteral("empty result"));
        else
            Q_EMIT simpleCompleteFinished(true, text.trimmed(), QString());
    });
}
