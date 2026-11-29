#include "AnthropicProvider.h"
#include "ToolStream.h"
#include "AIChatHelper.h"
#include "MessageCanonical.h"
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QSet>

QJsonArray AnthropicProvider::formatTools(const QJsonArray& rawToolDefs) const
{
    QJsonArray result;
    for (const auto& item : rawToolDefs) {
        auto td = item.toObject();
        QJsonObject t;
        t["name"] = td["name"];
        t["description"] = td["description"];
        t["input_schema"] = td["parameters"];
        result.append(t);
    }
    return result;
}

QJsonObject AnthropicProvider::formatToolChoice() const
{
    return QJsonObject{{"type", QStringLiteral("auto")}};
}

void AnthropicProvider::setAuthHeaders(QNetworkRequest& req, const QString& apiKey) const
{
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("MVAIChat/1.0"));
    if (apiKey.isEmpty())
        return;
    req.setRawHeader("x-api-key", apiKey.toUtf8());
    req.setRawHeader("anthropic-version", "2023-06-01");
}

ToolCallInfo AnthropicProvider::extractToolCall(const QJsonObject& obj) const
{
    ToolCallInfo info;
    info.name = obj["name"].toString();
    info.id = obj["id"].toString();
    auto inputVal = obj["input"];
    if (inputVal.isObject())
        info.argsStr = QString::fromUtf8(QJsonDocument(inputVal.toObject()).toJson(QJsonDocument::Compact));
    else
        info.argsStr = inputVal.toString();
    if (info.name.isEmpty())
        info.name = obj["function"].toObject()["name"].toString();
    if (info.argsStr.isEmpty())
        info.argsStr = obj["function"].toObject()["arguments"].toString();
    info.originalObj = obj;
    return info;
}

QJsonObject AnthropicProvider::fixEmptyArgs(const QJsonObject& obj) const
{
    auto result = obj;
    if (!result["input"].isObject())
        result["input"] = QJsonObject{};
    return result;
}

ToolResultInfo AnthropicProvider::buildToolResult(const QString& id, const QString& content) const
{
    ToolResultInfo info;
    QString safeContent = content.trimmed().isEmpty()
        ? QStringLiteral("(empty)")
        : content;
    // 存储统一用 OpenAI 格式（role:"tool" + tool_call_id + content）：
    //   - 前端 bridge.ts 的 role==='tool' 分支（L204）会把结果合并到前一条带 tool_calls 的
    //     assistant 消息；而 Anthropic 原生格式（suppressDisplay user 消息 + tool_result 块）
    //     会因 tool_use 在可见消息里、pendingSuppressedToolCalls 为空而丢失输出
    //   - 发送 API 时由 normalizeMessages 的 A4 分支转回 Anthropic tool_result 块
    info.message = QJsonObject{
        {"role", QStringLiteral("tool")},
        {"tool_call_id", id},
        {"content", safeContent},
    };
    info.isUserWrapped = false;
    return info;
}

AssistantMessageInfo AnthropicProvider::buildAssistantMessage(
    const QString& content, const QString& thinking, const QJsonArray& toolCalls) const
{
    AssistantMessageInfo info;
    QJsonArray contentArr;
    if (!thinking.isEmpty()) {
        QJsonObject tb;
        tb["type"] = QStringLiteral("thinking");
        tb["thinking"] = thinking;
        contentArr.append(tb);
    }
    if (!content.isEmpty()) {
        QJsonObject tb;
        tb["type"] = QStringLiteral("text");
        tb["text"] = content;
        contentArr.append(tb);
    }
    for (const auto& tc : toolCalls) {
        auto obj2 = tc.toObject();
        QJsonObject block;
        block["type"] = QStringLiteral("tool_use");
        block["id"] = obj2["id"].toString();
        block["name"] = obj2["name"].toString();
        if (block["name"].toString().isEmpty())
            block["name"] = obj2["function"].toObject()["name"].toString();
        if (obj2.contains("input") && !obj2["input"].isUndefined() && !obj2["input"].isNull()) {
            auto inputVal = obj2["input"];
            if (inputVal.isString())
                block["input"] = QJsonDocument::fromJson(inputVal.toString().toUtf8()).object();
            else if (inputVal.isObject())
                block["input"] = inputVal.toObject();
            else
                block["input"] = QJsonObject();
        } else {
            auto argsStr = obj2["function"].toObject()["arguments"].toString();
            if (!argsStr.isEmpty()) {
                auto parsed = QJsonDocument::fromJson(argsStr.toUtf8());
                block["input"] = parsed.isObject() ? parsed.object() : QJsonObject();
            } else {
                block["input"] = QJsonObject();
            }
        }
        contentArr.append(block);
    }
    info.message = QJsonObject{
        {"role", QStringLiteral("assistant")},
        {"content", contentArr},
    };
    return info;
}

QJsonObject AnthropicProvider::buildRequestBody(
    const QString& model, const QJsonArray& messages, const QString& systemPrompt,
    const QJsonArray& tools, const QJsonObject& toolChoice,
    const QString& thinkingMode, int maxTokens,const QString& url) const
{
    Q_UNUSED(url)
    QJsonObject body;
    body["model"] = model;
    body["max_tokens"] = maxTokens;
    body["stream"] = true;
    if (!systemPrompt.isEmpty()) {
        // system 顶层字段支持数组形式，可带 cache_control 复用前缀缓存。
        // 仅当文本足够长才加缓存标签（Anthropic 要求超过模型最小缓存长度才真正缓存，
        // 短文本的 cache_control 会被自动忽略，加在超长文本上才有意义）。
        const int minCacheLen = 4096;
        if (systemPrompt.size() >= minCacheLen) {
            QJsonArray sysBlocks;
            QJsonObject block{{QStringLiteral("type"), QStringLiteral("text")},
                              {QStringLiteral("text"), systemPrompt},
                              {QStringLiteral("cache_control"), QJsonObject{{QStringLiteral("type"), QStringLiteral("ephemeral")}}}};
            sysBlocks.append(block);
            body["system"] = sysBlocks;
        } else {
            body["system"] = systemPrompt;
        }
    }
    body["messages"] = messages;
    if (!tools.isEmpty()) {
        body["tools"] = tools;
        body["tool_choice"] = toolChoice;
    }
    // thinkingMode = off 时不启用 thinking（不传 thinking 字段，Anthropic 默认禁用）
    // enabled/default 走 medium 档（与 OpenAIProvider 的 fallback 语义一致）
    if (thinkingMode == QStringLiteral("enabled") || thinkingMode == QStringLiteral("default")) {
        body["thinking"] = QJsonObject{{"type", "enabled"}, {"budget_tokens", 2048}};
        body["output_config"] = QJsonObject{{"effort", "medium"}};
    } else if (thinkingMode == QStringLiteral("low")) {
        body["thinking"] = QJsonObject{{"type", "enabled"}, {"budget_tokens", 1024}};
        body["output_config"] = QJsonObject{{"effort", "low"}};
    } else if (thinkingMode == QStringLiteral("medium")) {
        body["thinking"] = QJsonObject{{"type", "enabled"}, {"budget_tokens", 2048}};
        body["output_config"] = QJsonObject{{"effort", "medium"}};
    } else if (thinkingMode == QStringLiteral("high")) {
        body["thinking"] = QJsonObject{{"type", "enabled"}, {"budget_tokens", 4096}};
        body["output_config"] = QJsonObject{{"effort", "high"}};
    } else if (thinkingMode == QStringLiteral("xhigh")) {
        body["thinking"] = QJsonObject{{"type", "enabled"}, {"budget_tokens", 16384}};
        body["output_config"] = QJsonObject{{"effort", "high"}};
    } else if (thinkingMode == QStringLiteral("max")) {
        body["thinking"] = QJsonObject{{"type", "enabled"}, {"budget_tokens", 32768}};
        body["output_config"] = QJsonObject{{"effort", "max"}};
    }
    return body;
}

QJsonArray AnthropicProvider::normalizeMessages(const QJsonArray& messages, const QString& model, const QString& thinkingMode) const
{
    Q_UNUSED(model);
    // A1: thinkingMode=off 时过滤 content 数组中的 thinking block（与 OpenAI 移除 reasoning_content 对齐）
    bool keepThinking = (thinkingMode != QStringLiteral("off"));
    QJsonArray result;
    QSet<QString> validToolUseIds;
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
        // Fold provider-native history shapes into the canonical nested form so
        // a conversation started under the Responses API keeps its tool calls
        // when the model is switched to Anthropic (Anthropic normalize consumes
        // canonical tool_calls + role:"tool" results natively).
        msg = MessageCanonical::canonicalizeHistoryMessage(msg);
        msg.remove("displayType");
        msg.remove("agent");
        msg.remove("subagentHistory");
        // A3: 顶层移除内部字段（OpenAI 格式 tool 消息可能带这些字段，Anthropic API 不认）
        msg.remove("displaySummary");
        msg.remove("toolType");
        msg.remove("isError");
        // A5: 总是移除顶层 reasoning_content（OpenAI 字段，Anthropic 用 thinking content block）
        msg.remove("reasoning_content");
        // 移除前端展示字段 display_segments（prompt token 计数用，非 API 字段）
        msg.remove("display_segments");
        // 移除"下一步对话推荐"（仅前端展示，写在最后一条 assistant 消息上）
        msg.remove("suggestions");
        // Strip bot-to-bot relay metadata (_relay): the message body itself
        // ("[Message from X]" + text) IS the content the model must see; the
        // metadata only drives frontend rendering.
        msg.remove("_relay");
        // 移除顶层 type 字段（前端/内部可能注入 type:null；content block 内的 type 是嵌套字段，不受影响）
        msg.remove("type");
        if (msg["content"].isNull())
            msg["content"] = QString();
        // A4: role:tool 消息（OpenAI 格式）→ user 消息 + tool_result content block
        // Anthropic API 不接受 role:tool 独立消息，要求 tool result 作为 user 消息的 content block
        if (msg["role"].toString() == "tool") {
            auto tcId = msg["tool_call_id"].toString();
            if (!validToolUseIds.contains(tcId)) continue;  // 孤儿 tool 结果丢弃
            auto c = msg["content"].toString();
            // 最后防线：正常工具结果写入历史时已按设置裁到上限（默认 4000），
            // 这里只兜未走写入点的异常长内容，阈值必须远高于裁剪后的长度。
            if (c.length() > AIChatHelper::kToolResultRequestGuardChars)
                c = c.left(AIChatHelper::kToolResultRequestGuardChars) + tr("\n\n... [content truncated]");
            QJsonObject toolResultBlock;
            toolResultBlock["type"] = QStringLiteral("tool_result");
            toolResultBlock["tool_use_id"] = tcId;
            toolResultBlock["content"] = c;
            // MCP image content: 转 Anthropic image block，并入 content 数组
            QJsonArray imgs = msg.take("_mcp_images").toArray();
            imgs = AIChatHelper::filterStateImagesForRequest(imgs, stateMsgsRemaining);
            if (!imgs.isEmpty()) {
                QJsonArray contentArr;
                if (!c.isEmpty())
                    contentArr.append(QJsonObject{{"type", QStringLiteral("text")}, {"text", c}});
                static const QSet<QString> kAllowedMedia{
                    QStringLiteral("image/jpeg"), QStringLiteral("image/png"),
                    QStringLiteral("image/gif"), QStringLiteral("image/webp")};
                for (const auto& im : imgs) {
                    const QJsonObject imObj = im.toObject();
                    const QString mt = imObj.value("mimeType").toString();
                    if (!kAllowedMedia.contains(mt)) continue;
                    // 内联 data(旧记录) 或落盘 file(新记录) 按需读回
                    const QByteArray raw = AIChatHelper::loadImageData(imObj);
                    if (raw.isEmpty()) continue;
                    contentArr.append(QJsonObject{
                        {"type", QStringLiteral("image")},
                        {"source", QJsonObject{
                            {"type", QStringLiteral("base64")},
                            {"media_type", mt},
                            {"data", QString::fromLatin1(raw.toBase64())}
                        }}
                    });
                }
                if (!contentArr.isEmpty())
                    toolResultBlock["content"] = contentArr;
            }
            // 转为 user 消息（连续同角色合并由后续逻辑处理）
            QJsonObject userMsg;
            userMsg["role"] = QStringLiteral("user");
            userMsg["content"] = QJsonArray{toolResultBlock};
            msg = userMsg;
        }
        if (msg.contains("tool_calls")) {
            auto tcs = msg["tool_calls"].toArray();
            QJsonArray cleanTcs;
            for (const auto& tc : tcs) {
                auto tcObj = tc.toObject();
                tcObj.remove("index");
                auto func = tcObj["function"].toObject();
                if (func.contains("name") && !func["name"].toString().isEmpty()) {
                    cleanTcs.append(tcObj);
                    validToolUseIds.insert(tcObj["id"].toString());
                }
            }
            if (cleanTcs.isEmpty()) {
                if (msg.contains("content") && msg["content"].isArray()) {
                    auto contentArr = msg["content"].toArray();
                    QJsonArray filtered;
                    for (const auto& part : contentArr) {
                        auto p = part.toObject();
                        if (p["type"].toString() == "tool_use") {
                            validToolUseIds.insert(p["id"].toString());
                            filtered.append(p);
                        } else if (p["type"].toString() != "text" || !p["text"].toString().isEmpty()) {
                            filtered.append(p);
                        }
                    }
                    if (filtered.isEmpty()) continue;
                    msg["content"] = filtered;
                } else if (msg["content"].toString().isEmpty()) {
                    continue;
                }
            } else {
                QJsonArray contentArr = msg["content"].isArray() ? msg["content"].toArray() : QJsonArray();
                // Preserve original text content when converting from string to array format
                if (!msg["content"].isArray() && !msg["content"].toString().isEmpty()) {
                    QJsonObject textBlock;
                    textBlock["type"] = QStringLiteral("text");
                    textBlock["text"] = msg["content"].toString();
                    contentArr.append(textBlock);
                }
                for (const auto& tc : cleanTcs) {
                    auto tcObj = tc.toObject();
                    auto func = tcObj["function"].toObject();
                    QJsonObject toolUse;
                    toolUse["type"] = QStringLiteral("tool_use");
                    toolUse["id"] = tcObj["id"].toString();
                    toolUse["name"] = func["name"].toString();
                    auto argsStr = func["arguments"].toString();
                    if (!argsStr.isEmpty()) {
                        auto parsed = QJsonDocument::fromJson(argsStr.toUtf8());
                        toolUse["input"] = parsed.isObject() ? parsed.object() : QJsonObject();
                    } else {
                        toolUse["input"] = QJsonObject();
                    }
                    contentArr.append(toolUse);
                }
                msg["content"] = contentArr;
                msg.remove("tool_calls");
            }
        }
        if (msg["content"].isArray()) {
            auto arr = msg["content"].toArray();
            QJsonArray nonTool, toolUse, toolResult;
            for (const auto& part : arr) {
                auto p = part.toObject();
                auto ptype = p["type"].toString();
                if (ptype == "text" && p["text"].toString().isEmpty())
                    continue;
                // A1: thinkingMode=off 时过滤 thinking block（与 OpenAI 移除 reasoning_content 对齐）
                if (ptype == "thinking" && !keepThinking)
                    continue;
                if (ptype == "tool_use") {
                    validToolUseIds.insert(p["id"].toString());
                    toolUse.append(p);
                } else if (ptype == "tool_result") {
                    // 清理前端专用字段，避免 Anthropic API 因未知字段拒绝
                    p.remove("isError");
                    p.remove("displaySummary");
                    // MCP image content: _mcp_images 转 Anthropic image block，并入 content 数组
                    const QJsonArray imgs = p.take("_mcp_images").toArray();
                    if (!imgs.isEmpty()) {
                        QJsonArray contentArr;
                        const QString text = p.value("content").toString();
                        if (!text.isEmpty())
                            contentArr.append(QJsonObject{{"type", QStringLiteral("text")}, {"text", text}});
                        // ponytail: Anthropic 仅接受 jpeg/png/gif/webp；不在白名单的 image 丢弃
                        static const QSet<QString> kAllowedMedia{
                            QStringLiteral("image/jpeg"), QStringLiteral("image/png"),
                            QStringLiteral("image/gif"), QStringLiteral("image/webp")};
                        for (const auto& im : imgs) {
                            const QJsonObject imObj = im.toObject();
                            const QString mt = imObj.value("mimeType").toString();
                            if (!kAllowedMedia.contains(mt)) continue;
                            // 内联 data(旧记录) 或落盘 file(新记录) 按需读回
                            const QByteArray raw = AIChatHelper::loadImageData(imObj);
                            if (raw.isEmpty()) continue;
                            contentArr.append(QJsonObject{
                                {"type", QStringLiteral("image")},
                                {"source", QJsonObject{
                                    {"type", QStringLiteral("base64")},
                                    {"media_type", mt},
                                    {"data", QString::fromLatin1(raw.toBase64())}
                                }}
                            });
                        }
                        p["content"] = contentArr;
                    }
                    if (validToolUseIds.contains(p["tool_use_id"].toString()))
                        toolResult.append(p);
                } else if (ptype == "image_url") {
                    // OpenAI 格式 {type:image_url, image_url:{url}} → Anthropic 格式 {type:image, source:{...}}
                    // {file,mimeType}（落盘引用）先物化为 dataUrl；读不到时 url 为空，
                    // 下方 if(!url.isEmpty()) 自然跳过该块，不产生半成品
                    const QJsonObject mu = AIChatHelper::materializeImageUrl(p.value("image_url").toObject());
                    QString url = mu.value("url").toString();
                    if (!url.isEmpty()) {
                        QJsonObject imageBlock{{"type", QStringLiteral("image")}};
                        QJsonObject source;
                        const bool isDataUrl = url.startsWith(QStringLiteral("data:"));
                        if (isDataUrl) {
                            // 数据 URL: data:{mime};base64,{data} → 裸 base64 + media_type
                            int semi = url.indexOf(';');
                            int comma = url.indexOf(',');
                            if (semi > 5 && comma > semi) {
                                const QString mediaType = url.mid(5, semi - 5);
                                // ponytail: Anthropic 仅接受 jpeg/png/gif/webp 四种；不在白名单则丢弃该块。
                                // 升级路径：解码后重编码为 PNG 再以 image/png 发送（此处不做，避免引入图像依赖）。
                                static const QSet<QString> kAllowedMedia{
                                    QStringLiteral("image/jpeg"), QStringLiteral("image/png"),
                                    QStringLiteral("image/gif"), QStringLiteral("image/webp")};
                                if (kAllowedMedia.contains(mediaType)) {
                                    source["type"] = QStringLiteral("base64");
                                    source["media_type"] = mediaType;
                                    source["data"] = url.mid(comma + 1);
                                }
                            }
                        }
                        if (source.isEmpty() && !isDataUrl) {
                            // 非 data URL（HTTP/HTTPS）→ Anthropic URL 源
                            source["type"] = QStringLiteral("url");
                            source["url"] = url;
                        }
                        if (!source.isEmpty()) {
                            imageBlock["source"] = source;
                            nonTool.append(imageBlock);
                        }
                    }
                } else {
                    nonTool.append(p);
                }
            }
            QJsonArray filtered;
            if (msg["role"].toString() == "assistant") {
                for (const auto& nt : nonTool) filtered.append(nt);
                for (const auto& tu : toolUse) filtered.append(tu);
                for (const auto& tr : toolResult) filtered.append(tr);
            } else {
                for (const auto& tr : toolResult) filtered.append(tr);
                for (const auto& nt : nonTool) filtered.append(nt);
                for (const auto& tu : toolUse) filtered.append(tu);
            }
            // A6: filtered 为空时加 placeholder（assistant 和 user 都需要，避免空 content 被 API 拒绝）
            if (filtered.isEmpty()) {
                if (msg["role"].toString() == "assistant") {
                    if (toolUse.isEmpty()) continue;  // assistant 无内容无 tool_use，跳过
                    QJsonObject placeholder;
                    placeholder["type"] = QStringLiteral("text");
                    placeholder["text"] = QStringLiteral(" ");
                    filtered.append(placeholder);
                } else {
                    // user 消息无内容（如孤儿 tool_result 被丢弃后）加占位空格，避免 content:[] 被 API 拒绝
                    QJsonObject placeholder;
                    placeholder["type"] = QStringLiteral("text");
                    placeholder["text"] = QStringLiteral(" ");
                    filtered.append(placeholder);
                }
            }
            msg["content"] = filtered;
        }
        if (msg["content"].isArray()) {
            auto arr = msg["content"].toArray();
            QJsonArray cleaned;
            for (const auto& part : arr) {
                auto p = part.toObject();
                if (p["type"].toString() == "tool_use") {
                    auto id = p["id"].toString();
                    id.replace(QRegularExpression("[^a-zA-Z0-9_-]"), QStringLiteral("_"));
                    p["id"] = id;
                }
                cleaned.append(p);
            }
            msg["content"] = cleaned;
        }
        result.append(msg);
    }
    // 合并连续的同角色消息（压缩后可能产生连续 user 消息）
    // 只合并没有 tool_use/tool_result 的纯文本消息
    // A8: 清理冗余检查（tool_calls 已在上方移除、role:tool 已转换为 user，无需再查）
    {
        QJsonArray merged;
        for (int i = 0; i < result.size(); i++) {
            auto msg = result[i].toObject();
            auto role = msg["role"].toString();
            // 检查是否为纯文本消息（无 tool_use/tool_result）
            auto isPureTextMsg = [](const QJsonObject& o) -> bool {
                if (o["content"].isArray()) {
                    for (const auto& p : o["content"].toArray()) {
                        auto t = p.toObject()["type"].toString();
                        if (t == QStringLiteral("tool_use") || t == QStringLiteral("tool_result"))
                            return false;
                    }
                }
                return true;
            };
            bool isPureText = isPureTextMsg(msg);
            bool lastIsPureText = !merged.isEmpty() ? isPureTextMsg(merged.last().toObject()) : false;
            // A9: 并行工具结果必须并成一条 user 消息。同一 assistant 回合的多个 tool_use 在历史里
            // 存成多条连续 role:"tool" 消息，转 user 后是连续 tool_result user 消息；Anthropic 规范
            // 要求这些 tool_result 全在同一条 user 消息里，否则 API 400（api.deepseek.com/anthropic
            // 实测空 body 400，真实 Anthropic 端点同样拒绝）
            auto isToolResultOnlyMsg = [](const QJsonObject& o) -> bool {
                if (!o["content"].isArray()) return false;
                const auto arr = o["content"].toArray();
                if (arr.isEmpty()) return false;
                for (const auto& p : arr) {
                    if (p.toObject()["type"].toString() != QStringLiteral("tool_result"))
                        return false;
                }
                return true;
            };
            bool mergeable = false;
            if (!merged.isEmpty() && role == merged.last().toObject()["role"].toString()) {
                mergeable = (isPureText && lastIsPureText)
                    || (role == QStringLiteral("user") && isToolResultOnlyMsg(msg));
            }
            if (mergeable) {
                auto lastObj = merged.last().toObject();
                auto mergeContent = [](const QJsonValue& a, const QJsonValue& b) -> QJsonValue {
                    bool aIsArr = a.isArray(), bIsArr = b.isArray();
                    if (!aIsArr && !bIsArr) {
                        QString aStr = a.toString(), bStr = b.toString();
                        return bStr.isEmpty() ? aStr : (aStr.isEmpty() ? bStr : aStr + "\n\n" + bStr);
                    }
                    QJsonArray aArr = aIsArr ? a.toArray() : QJsonArray{QJsonObject{{"type","text"},{"text",a.toString()}}};
                    QJsonArray bArr = bIsArr ? b.toArray() : QJsonArray{QJsonObject{{"type","text"},{"text",b.toString()}}};
                    for (const auto& p : bArr) {
                        auto obj = p.toObject();
                        // 仅丢弃空 text 块；其余块（含 image 等）原样保留，避免合并丢失图片附件
                        if (obj["type"].toString() == "text" && obj["text"].toString().isEmpty())
                            continue;
                        aArr.append(obj);
                    }
                    return aArr;
                };
                lastObj["content"] = mergeContent(lastObj["content"], msg["content"]);
                merged.replace(merged.size() - 1, lastObj);
                continue;
            }
            merged.append(msg);
        }
        result = merged;
    }
    return result;
}

bool AnthropicProvider::isStreamDone(const QString& line, const QJsonObject& parsedObj) const
{
    Q_UNUSED(line);
    return parsedObj["type"].toString() == QStringLiteral("message_stop");
}

StreamLineResult AnthropicProvider::parseStreamLine(
    const QByteArray& line,
    QJsonArray& pendingToolCalls, QMap<int, QJsonObject>& anthropicBlocks,
    ToolStream* toolStream) const
{
    StreamLineResult r;

    if (!line.startsWith("data:")) return r;
    auto data = QByteArray(line.mid(5)).trimmed();
    auto doc = QJsonDocument::fromJson(data);
    if (!doc.isObject()) {

        return r;
    }
    auto obj = doc.object();
    auto type = obj["type"].toString();


    if (type == QStringLiteral("content_block_start")) {
        r.blockIndex = obj["index"].toInt();
        auto block = obj["content_block"].toObject();
        r.blockType = block["type"].toString();
        if (r.blockType == QStringLiteral("tool_use") && toolStream) {
            auto initIn = block["input"].toObject();
            QString initStr;
            if (!initIn.isEmpty())
                initStr = QString::fromUtf8(QJsonDocument(initIn).toJson(QJsonDocument::Compact));
            toolStream->start(r.blockIndex, block["id"].toString(), block["name"].toString(), initStr);
            r.eventType = QStringLiteral("tool_input_start");
            r.toolCallId = block["id"].toString();
            r.toolName = block["name"].toString();
        } else if (r.blockType == QStringLiteral("tool_use") && !toolStream) {
            // Fallback: old path via anthropicBlocks
            QJsonObject tb;
            tb["id"] = block["id"].toString();
            tb["name"] = block["name"].toString();
            tb["type"] = QStringLiteral("tool_use");
            auto initIn = block["input"].toObject();
            if (initIn.isEmpty())
                tb["input"] = QString();
            else
                tb["input"] = QString::fromUtf8(QJsonDocument(initIn).toJson(QJsonDocument::Compact));
            anthropicBlocks[r.blockIndex] = tb;
            r.eventType = QStringLiteral("tool_input_start");
            r.toolCallId = block["id"].toString();
            r.toolName = block["name"].toString();
        } else if (r.blockType == QStringLiteral("thinking")) {
            r.thinkingDelta = block["thinking"].toString();
            r.eventType = QStringLiteral("thinking_start");
        } else {
            r.textDelta = block["text"].toString();
            r.eventType = QStringLiteral("text_start");
        }
    } else if (type == QStringLiteral("content_block_delta")) {
        r.blockIndex = obj["index"].toInt();
        auto delta = obj["delta"].toObject();
        auto deltaType = delta["type"].toString();
        if (deltaType == QStringLiteral("input_json_delta") && toolStream) {
            toolStream->appendExisting(r.blockIndex, delta["partial_json"].toString());
            r.eventType = QStringLiteral("tool_input_delta");
        } else if (deltaType == QStringLiteral("input_json_delta") && !toolStream) {
            auto it = anthropicBlocks.find(r.blockIndex);
            if (it != anthropicBlocks.end()) {
                auto& block = it.value();
                block["input"] = block["input"].toString() + delta["partial_json"].toString();
                r.eventType = QStringLiteral("tool_input_delta");
                r.toolCallId = block["id"].toString();
                r.toolName = block["name"].toString();
            }
        } else if (deltaType == QStringLiteral("thinking_delta")) {
            r.thinkingDelta = delta["thinking"].toString();
            r.eventType = QStringLiteral("thinking_delta");
        } else if (deltaType == QStringLiteral("signature_delta")) {
            r.eventType = QStringLiteral("reasoning_end");
            r.metadata = QJsonObject{{"signature", delta["signature"].toString()}};
        } else {
            r.textDelta = delta["text"].toString();
            r.eventType = QStringLiteral("text_delta");
        }
    } else if (type == QStringLiteral("content_block_stop")) {
        r.blockIndex = obj["index"].toInt();
        if (toolStream && toolStream->has(r.blockIndex)) {
            auto tc = toolStream->finish(r.blockIndex);
            if (!tc.isEmpty()) pendingToolCalls.append(tc);
            r.eventType = QStringLiteral("tool_input_end");
            r.toolCallId = tc["id"].toString();
            r.toolName = tc["function"].toObject()["name"].toString();
        } else if (!toolStream) {
            auto it = anthropicBlocks.constFind(r.blockIndex);
            if (it != anthropicBlocks.constEnd() && it.value()["type"].toString() == "tool_use") {
                r.eventType = QStringLiteral("tool_input_end");
                r.toolCallId = it.value()["id"].toString();
                r.toolName = it.value()["name"].toString();
                pendingToolCalls.append(it.value());
                anthropicBlocks.remove(r.blockIndex);
            } else {
                r.eventType = QStringLiteral("block_stop");
            }
        } else {
            r.eventType = QStringLiteral("block_stop");
        }
    } else if (type == QStringLiteral("message_delta")) {
        r.eventType = QStringLiteral("step_finish");
        auto stopReason = obj["delta"].toObject()["stop_reason"].toString();
        if (stopReason == "end_turn" || stopReason == "stop_sequence" || stopReason == "pause_turn")
            r.finishReason = QStringLiteral("stop");
        else if (stopReason == "max_tokens") r.finishReason = QStringLiteral("length");
        else if (stopReason == "tool_use" || stopReason == "tool_calls")
            r.finishReason = QStringLiteral("tool_calls");
        else if (stopReason == "refusal") r.finishReason = QStringLiteral("content-filter");
        else if (!stopReason.isEmpty()) r.finishReason = QStringLiteral("unknown");
        if (obj.contains("usage")) r.metadata = QJsonObject{{"usage", obj["usage"].toObject()}};
    } else if (type == QStringLiteral("error")) {
        r.eventType = QStringLiteral("provider_error");
        auto errObj = obj["error"].toObject();
        r.message = errObj["message"].toString();
        r.metadata = QJsonObject{{"error_type", errObj["type"].toString()}};
    } else if (type == QStringLiteral("message_start")) {
        r.eventType = QStringLiteral("request_start");
        if (obj.contains("message") && obj["message"].toObject().contains("usage"))
            r.metadata = QJsonObject{{"usage", obj["message"].toObject()["usage"].toObject()}};
    } else if (type == QStringLiteral("message_stop")) {
        r.eventType = QStringLiteral("request_finish");
    }
    return r;
}

TokenUsage AnthropicProvider::extractTokenUsage(const QJsonObject& usageObj) const
{
    TokenUsage tu;
    tu.m_providerType = QStringLiteral("anthropic");

    tu.m_cacheHitTokens = usageObj["cache_read_input_tokens"].toInt(0);
    tu.m_cacheMissTokens = usageObj["input_tokens"].toInt(0);
    tu.m_cacheCreationTokens = usageObj["cache_creation_input_tokens"].toInt(0);
    tu.m_promptTokens = tu.m_cacheHitTokens + tu.m_cacheMissTokens + tu.m_cacheCreationTokens;
    tu.m_completionTokens = usageObj["output_tokens"].toInt(0);

    if (tu.m_promptTokens < 0) tu.m_promptTokens = 0;
    if (tu.m_completionTokens < 0) tu.m_completionTokens = 0;
    if (tu.m_cacheHitTokens < 0) tu.m_cacheHitTokens = 0;
    if (tu.m_cacheMissTokens < 0) tu.m_cacheMissTokens = 0;
    if (tu.m_cacheCreationTokens < 0) tu.m_cacheCreationTokens = 0;

    return tu;
}

// ---------------------------------------------------------------------------
// simpleComplete（非流式单次补全，Anthropic Messages 格式）
//
// 复用 buildRequestBody（system 顶层 / max_tokens / thinking 映射），覆写
// stream=false，解析顶层 content[].text（concatenated）——与标题生成原有
// buildAnthropicBody 的语义一致。
// ---------------------------------------------------------------------------
void AnthropicProvider::simpleComplete(const SimpleCompleteRequest& req)
{
    QJsonArray msgs;
    QJsonArray contentArr;
    contentArr.append(QJsonObject{
        {QStringLiteral("type"), QStringLiteral("text")},
        {QStringLiteral("text"), req.userContent}
    });
    if (!req.imageDataUrl.isEmpty()) {
        // Vision relay (Batch 9): Anthropic wants the base64 payload split out with a
        // media_type, not a data URL.
        const int comma = req.imageDataUrl.indexOf(QLatin1Char(','));
        const int semi = req.imageDataUrl.indexOf(QLatin1Char(';'));
        QString mediaType = QStringLiteral("image/png");
        if (req.imageDataUrl.startsWith(QStringLiteral("data:")) && semi > 5)
            mediaType = req.imageDataUrl.mid(5, semi - 5);
        const QString data = comma >= 0 ? req.imageDataUrl.mid(comma + 1) : QString();
        if (!data.isEmpty()) {
            contentArr.append(QJsonObject{
                {QStringLiteral("type"), QStringLiteral("image")},
                {QStringLiteral("source"),
                 QJsonObject{{QStringLiteral("type"), QStringLiteral("base64")},
                             {QStringLiteral("media_type"), mediaType},
                             {QStringLiteral("data"), data}}}});
        }
    }
    msgs.append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("user")},
        {QStringLiteral("content"), contentArr}
    });
    QJsonObject body = buildRequestBody(req.model, msgs, req.systemPrompt,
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
            // Anthropic 错误响应格式：{"type":"error","error":{"message":"..."}}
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
        const auto content = root.value(QStringLiteral("content")).toArray();
        for (const auto& v : content) {
            const auto blk = v.toObject();
            if (blk.value(QStringLiteral("type")).toString() == QStringLiteral("text"))
                text += blk.value(QStringLiteral("text")).toString();
        }
        if (text.trimmed().isEmpty())
            Q_EMIT simpleCompleteFinished(false, QString(), QStringLiteral("empty result"));
        else
            Q_EMIT simpleCompleteFinished(true, text.trimmed(), QString());
    });
}
