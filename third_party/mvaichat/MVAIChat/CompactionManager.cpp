#include "CompactionManager.h"
#include "AIStreamProcessor.h"
#include <QHash>
#include <QRegularExpression>
#include <QSet>

void CompactionManager::appendPoint(const QString& summary,
                                    const QJsonArray& compactedMsgs,
                                    int historyEndIdx)
{
    _compactedHistory = compactedMsgs;

    CompactionPoint cp;
    cp.summary = summary;
    cp.historyStartIdx = _points.isEmpty() ? 0 : _points.last().historyEndIdx;
    cp.historyEndIdx = historyEndIdx;
    // 防护：历史裁剪后坐标系可能不一致
    if (cp.historyStartIdx > cp.historyEndIdx)
        cp.historyStartIdx = 0;
    cp.timestamp = QDateTime::currentMSecsSinceEpoch();
    _points.append(cp);

    Q_EMIT compactionChanged();
}

QString CompactionManager::buildConvText(
    const QJsonArray& effectiveHistory, int earlyStart, int earlyEnd, int* outSkipped) const
{
    // 实现主体在 CompactConvText::build（纯函数），这里只做转发：
    // 子代理会话没有 CompactionManager，但必须与主代理用同一份拼接口径。
    return CompactConvText::build(effectiveHistory, earlyStart, earlyEnd, outSkipped);
}

namespace CompactConvText {

QString build(const QJsonArray& effectiveHistory, int earlyStart, int earlyEnd,
              int* outSkipped)
{
    // ── 与 ZCode getRuntimeEntriesToSummarize 完全同义 ─────────────────────────
    // ZCode 的摘要请求不发拼接文本，而是把 [待摘要段] 的原始 messages 直接交给摘要
    // 模型；它只排除 system 与 <system-reminder> 前缀，**其余内容一律原样**，没有
    // "每条 tool 结果裁 N 字符"这一步。这里照此实现：除了空内容与结构性的跳过，
    // 不截断任何消息的正文 —— 工具输出、子代理结论、长代码块全部全量进入摘要，
    // 摘要输入过大只由超窗降级（丢最老的整组）处理，不靠削字数。
    if (earlyStart < 0) earlyStart = 0;
    if (earlyEnd > effectiveHistory.size()) earlyEnd = effectiveHistory.size();
    if (earlyStart > earlyEnd) earlyStart = earlyEnd;

    QString convText;
    int skipped = 0;
    for (int i = earlyStart; i < earlyEnd; i++) {
        auto obj = effectiveHistory[i].toObject();
        auto role = obj["role"].toString();

        QString content;
        auto c = obj["content"];
        if (c.isArray()) {
            for (const auto& b : c.toArray()) {
                auto bo = b.toObject();
                const QString bt = bo["type"].toString();
                if (bt == "text") {
                    content += bo["text"].toString();
                    continue;
                }
                if (bt != "image_url" && bt != "image" && bt != "input_image") continue;
                // Image blocks carry no text, so a text-only projection leaves the
                // summarizer blind to the attachment. It then scavenges a path from
                // somewhere else in the log -- in the field case it picked up a tool
                // result from another session, and after compaction the model kept
                // re-reading that stale picture while insisting the user's screenshot
                // belonged to a different product. Keep the path here so the attachment
                // survives compaction and can be re-read with read_media.
                const QJsonValue iuv = bo["image_url"];
                const QString f = iuv.isObject()
                    ? iuv.toObject().value(QStringLiteral("file")).toString()
                    : QString();
                if (!f.isEmpty())
                    content += QStringLiteral("\n[User attached image: %1]\n").arg(f);
                else
                    content += QStringLiteral(
                        "\n[User attached image: inline data, no file path]\n");
            }
        } else {
            content = c.toString();
        }

        // Tool-side image placeholders are indistinguishable from attachments to a
        // summarizer, and they may point at anything the agent happened to read --
        // including files from an older conversation. Label them explicitly so they
        // cannot be recorded as "the user's screenshots".
        if (content.contains(QLatin1String("<image"))) {
            static const QRegularExpression kToolImageRe(QStringLiteral(
                "<image\\s+path=\"([^\"]+)\"[^>]*>\\[image content omitted\\]</image>"));
            content.replace(kToolImageRe,
                QStringLiteral("[image read by tool, not a user attachment: \\1]"));
        }

        if (content.isEmpty()) continue;
        // 上一份压缩态（applySummaryResult 写入、带 CompactionMarker 的 summary user 消息）
        // 在 ZCode 里就是普通历史：getMessagesToSummarize() 只排除 system 与 <system-reminder>
        // 前缀，旧摘要照样进入待摘要段，下一轮自然做增量，没有单独的"更新提示词"。
        // 这里同样保留它（且随着上面的裁剪移除，它也不再需要特殊豁免）。
        // 翻译上下文沿用 CompactionManager（QObject::tr 静态调用），
        // 否则 namespace 里没有 tr()，且已有 .ts 条目会全部失配。
        QString label = role == QLatin1String("user") ? CompactionManager::tr("User")
                      : role == QLatin1String("tool") ? CompactionManager::tr("Tool result")
                      : CompactionManager::tr("Assistant");
        convText += QStringLiteral("[%1]: %2\n\n").arg(label, content);
    }
    if (outSkipped) *outSkipped = skipped;
    qDebug() << "[CompactConvText::build] effective.size=" << effectiveHistory.size()
             << "range=[" << earlyStart << "," << earlyEnd << ") skipped=" << skipped
             << "chars=" << convText.size();
    return convText;
}

QStringList userAttachmentPaths(const QJsonArray& messages, int start, int end)
{
    if (start < 0) start = 0;
    if (end > messages.size()) end = messages.size();
    if (start > end) start = end;

    // Only persisted user attachments carry a {file} reference; images the agent read
    // through read_media live in tool results and never appear as history image blocks.
    // That difference is what keeps this list free of the agent's own reads.
    QStringList paths;
    for (int i = start; i < end; ++i) {
        const QJsonObject obj = messages.at(i).toObject();
        if (obj.value(QStringLiteral("role")).toString() != QLatin1String("user")) continue;
        const QJsonValue c = obj.value(QStringLiteral("content"));
        if (!c.isArray()) continue;
        for (const auto& b : c.toArray()) {
            const QJsonObject bo = b.toObject();
            const QString t = bo.value(QStringLiteral("type")).toString();
            if (t != QLatin1String("image_url") && t != QLatin1String("image")
                && t != QLatin1String("input_image"))
                continue;
            const QJsonValue iuv = bo.value(QStringLiteral("image_url"));
            if (!iuv.isObject()) continue;
            const QString f = iuv.toObject().value(QStringLiteral("file")).toString();
            if (!f.isEmpty() && !paths.contains(f)) paths << f;
        }
    }
    return paths;
}

QString attachmentNote(const QStringList& paths)
{
    if (paths.isEmpty()) return QString();
    QString note = QStringLiteral(
        "\n\n[User attached images in this conversation (authoritative paths -- "
        "re-read with read_media when the picture matters):");
    for (const QString& p : paths)
        note += QStringLiteral("\n- ") + p;
    note += QLatin1Char(']');
    return note;
}

} // namespace CompactConvText

bool CompactSelection::hasEnoughRounds(const QJsonArray& messages, int endIdx)
{
    if (endIdx <= 0 || messages.isEmpty()) return false;
    if (endIdx > messages.size()) endIdx = messages.size();

    QJsonArray head;
    bool hasAssistant = false;
    for (int i = 0; i < endIdx; ++i) {
        const auto obj = messages.at(i).toObject();
        head.append(obj);
        if (obj.value(QStringLiteral("role")).toString() == QLatin1String("assistant"))
            hasAssistant = true;
    }
    // ZCode：messagesToSummarize 至少 2 轮，且必须含 assistant
    return hasAssistant && CompactSelection::groups(head).size() >= 2;
}

CompactRapidRefill::Decision CompactRapidRefill::evaluate(int rapidRefills,
                                                          int toolTurnsSinceCompact)
{
    // ZCode evaluateRapidRefill：跟踪未开始（rapidRefills < 0）时一律不计数、不阻断 ——
    // 从没压缩过的会话不存在"回填"，也就无所谓熔断。
    const bool tracked = rapidRefills >= 0;
    if (!tracked) {
        return Decision{};
    }

    const int turns = qMax(0, toolTurnsSinceCompact);
    Decision d;
    d.toolTurnsSinceCompact = turns;
    d.tracked = true;
    // 压完之后跑够 kToolTurnThreshold 个工具批次，说明这次回填是正常工作量，计数归零。
    d.consecutiveRapidRefills = (turns < kToolTurnThreshold) ? rapidRefills + 1 : 0;
    d.shouldBlock = d.consecutiveRapidRefills >= kMaxConsecutive;
    return d;
}

void CompactionManager::cropToIndex(int newHistorySize)
{
    if (_chatTailIdx >= newHistorySize) {
        // 所有压缩点都已过期
        _chatTailIdx = 0;
        _hasCompaction = false;
        _compactedHistory = QJsonArray();
        _points.clear();
        _previousSummary.clear();
        _summaryStartIdx = -1;
    } else {
        // 保留 historyEndIdx <= newHistorySize 的压缩点
        int validCount = 0;
        for (int i = 0; i < _points.size(); i++) {
            if (_points[i].historyEndIdx <= newHistorySize)
                validCount = i + 1;
        }
        if (validCount < _points.size()) {
            _points = _points.mid(0, validCount);
            if (_points.isEmpty()) {
                _previousSummary.clear();
                _hasCompaction = false;
                _compactedHistory = QJsonArray();
                _chatTailIdx = 0;
            } else {
                _previousSummary = _points.last().summary;
                _hasCompaction = true;
                _chatTailIdx = _points.last().historyEndIdx;
            }
        }
    }
    _summaryStartIdx = -1;
    Q_EMIT compactionChanged();
}

void CompactionManager::clearAll()
{
    _points.clear();
    _compactedHistory = QJsonArray();
    _hasCompaction = false;
    _previousSummary.clear();
    _summaryStartIdx = -1;
    _chatTailIdx = 0;
    Q_EMIT compactionChanged();
}

// ── 压缩切分与微压缩（ZCode 对齐）────────────────────────────────────────────

namespace {

// microcompact 常量：与 ZCode compact/microcompact.ts 同名同值。
// keep 5 组的含义是"最近 5 次工具调用及其结果原样保留" —— 再新的结果模型还用得上，
// 清掉反而逼它重跑一遍。
constexpr int kKeepRecentToolGroups = 5;
constexpr int kIdleThresholdMinutes = 60;
constexpr int kMinTokenSavings = 256;
constexpr int kThresholdBufferTokens = 2000;
constexpr int kThresholdRatioNumerator = 9;
constexpr int kThresholdRatioDenominator = 10;

/// 占位符与 ZCode 逐字一致：模型在历史里见过这个串，就知道输出被清过、需要时重跑。
QString clearedToolResultText()
{
    return QStringLiteral("[Old tool result content cleared]");
}

/// 取消息 content 的纯文本形态（兼容字符串与 Anthropic 式 content 数组）。
QString contentAsText(const QJsonValue& content)
{
    if (content.isString())
        return content.toString();
    if (!content.isArray())
        return QString();
    QString out;
    const QJsonArray blocks = content.toArray();
    for (int i = 0; i < blocks.size(); ++i) {
        const QJsonObject b = blocks.at(i).toObject();
        if (b.value(QStringLiteral("type")).toString() == QLatin1String("text"))
            out += b.value(QStringLiteral("text")).toString();
    }
    return out;
}

/// content 里是否含非文本块（图片 / 文件 / 音视频）。这类结果不可重建 ——
/// provider 会把它们展开成真正的媒体块，清掉等于直接丢图，所以整条跳过。
bool hasNonTextContent(const QJsonValue& content)
{
    if (!content.isArray())
        return false;
    const QJsonArray blocks = content.toArray();
    for (int i = 0; i < blocks.size(); ++i) {
        if (blocks.at(i).toObject().value(QStringLiteral("type")).toString()
            != QLatin1String("text"))
            return true;
    }
    return false;
}

/// 结果不能清的工具（按名字子串匹配，大小写不敏感）。
/// ZCode 用的是可清理白名单（Read/Bash/Grep/…），但我们的工具表是动态的（内置 + MCP），
/// 白名单必然漏掉大部分 MCP 工具、导致 microcompact 形同虚设；改成"保护语义型结果"的
/// 黑名单：待办/目标/提问/子代理/记忆这些结果承载的是**状态**，清掉等于让模型忘记进度。
bool isProtectedToolName(const QString& name)
{
    if (name.isEmpty())
        return false;
    static const QStringList sProtected{
        QStringLiteral("todo"),    QStringLiteral("task"),
        QStringLiteral("goal"),    QStringLiteral("ask"),
        QStringLiteral("question"), QStringLiteral("subagent"),
        QStringLiteral("agent"),   QStringLiteral("memory")};
    const QString lower = name.toLower();
    for (const QString& key : sProtected) {
        if (lower.contains(key))
            return true;
    }
    return false;
}

} // namespace

QVector<QPair<int, int>> CompactSelection::groups(const QJsonArray& messages)
{
    QVector<QPair<int, int>> out;
    int begin = 0;
    for (int i = 0; i < messages.size(); ++i) {
        const QString role = messages.at(i).toObject()
                                 .value(QStringLiteral("role")).toString();
        if (role != QLatin1String("assistant"))
            continue;
        // 组首就是 assistant 时不切（对应 ZCode 的 current.length > 0 判断）：
        // 否则每条消息都会自成一组，分组就失去"轮"的意义了。
        // ZCode 还会用 compactGroupKey 把"服务端内置工具拆出的多条 runtime assistant"
        // 并成一组；我们的 canonical 格式里 assistant 是整条存的（content + tool_calls），
        // 不存在这种拆分，等价于它 assistantId === undefined 的分支 —— 每条 assistant 开新组。
        if (i > begin) {
            out.append(qMakePair(begin, i));
            begin = i;
        }
    }
    if (begin < messages.size())
        out.append(qMakePair(begin, messages.size()));
    return out;
}

Microcompact::Result Microcompact::project(const QJsonArray& messages, int autoCompactThreshold,
                                           int estimatedTokens, int triggerTokens, qint64 nowMs)
{
    Result untouched;
    untouched.messages = messages;   // QJsonArray 隐式共享：未触发时零拷贝
    if (messages.isEmpty())
        return untouched;

    // 阈值 = min(0.9 × 自动压缩线, 自动压缩线 − 2000)：比自动压缩略早触发，
    // 用最便宜的手段先把体积压回去，省掉一次要花模型调用的摘要。
    const int ratioLine = autoCompactThreshold * kThresholdRatioNumerator / kThresholdRatioDenominator;
    const int bufferLine = autoCompactThreshold - kThresholdBufferTokens;
    const int threshold = qMax(0, qMin(ratioLine, bufferLine));

    // 触发用 triggerTokens（与压缩线同源），不是 estimatedTokens：后者是 messages 的
    // JSON 字节估算，与实测 prompt_tokens 差 ±20%，而两条线只差 10%（0.9×）——
    // 用估算值判触发，就会在实测远未到压缩线时每轮都清一遍。
    const int judgeTokens = triggerTokens > 0 ? triggerTokens : estimatedTokens;
    bool triggered = threshold > 0 && judgeTokens >= threshold;

    // 空闲触发（ZCode TimeBased）：离开一小时后回来，先把陈旧输出清掉再开口，
    // 免得第一轮就为上次那些早已过时的工具结果付 token。
    if (!triggered && nowMs > 0) {
        for (int i = messages.size() - 1; i >= 0; --i) {
            const QJsonObject o = messages.at(i).toObject();
            if (o.value(QStringLiteral("role")).toString() != QLatin1String("assistant"))
                continue;
            const QDateTime ts = QDateTime::fromString(
                o.value(QStringLiteral("timestamp")).toString(),
                QStringLiteral("yyyy-MM-dd HH:mm:ss"));
            if (ts.isValid()) {
                const qint64 idleMs = nowMs - ts.toMSecsSinceEpoch();
                triggered = idleMs > qint64(kIdleThresholdMinutes) * 60 * 1000;
            }
            break;
        }
    }
    if (!triggered)
        return untouched;

    // tool_call_id → 工具名：tool 消息本身不带名字，只能从 assistant 的 tool_calls 建表。
    QHash<QString, QString> nameById;
    for (int i = 0; i < messages.size(); ++i) {
        const QJsonObject o = messages.at(i).toObject();
        if (o.value(QStringLiteral("role")).toString() != QLatin1String("assistant"))
            continue;
        const QJsonArray calls = o.value(QStringLiteral("tool_calls")).toArray();
        for (int c = 0; c < calls.size(); ++c) {
            const QJsonObject tc = calls.at(c).toObject();
            const QString id = tc.value(QStringLiteral("id")).toString();
            QString name = tc.value(QStringLiteral("name")).toString();
            if (name.isEmpty()) {
                name = tc.value(QStringLiteral("function")).toObject()
                           .value(QStringLiteral("name")).toString();
            }
            if (!id.isEmpty() && !name.isEmpty())
                nameById.insert(id, name);
        }
    }

    // 按"一次 assistant 的所有工具结果"分组，只有整组可清时才清 —— 与压缩的
    // 分组口径一致：绝不在 tool_calls 与它的结果之间下刀。
    QVector<QVector<int>> toolGroups;
    QVector<int> current;
    bool haveCurrent = false;
    for (int i = 0; i < messages.size(); ++i) {
        const QJsonObject o = messages.at(i).toObject();
        const QString role = o.value(QStringLiteral("role")).toString();

        if (role == QLatin1String("assistant")
            && !o.value(QStringLiteral("tool_calls")).toArray().isEmpty()) {
            if (haveCurrent && !current.isEmpty())
                toolGroups.append(current);
            current.clear();
            haveCurrent = true;
            continue;
        }
        if (role != QLatin1String("tool"))
            continue;

        const QString id = o.value(QStringLiteral("tool_call_id")).toString();
        if (id.isEmpty())
            continue;
        const QString text = contentAsText(o.value(QStringLiteral("content")));
        if (text.isEmpty() || text == clearedToolResultText())
            continue;                                   // 已清过：幂等的关键
        if (!o.value(QStringLiteral("_mcp_images")).toArray().isEmpty())
            continue;                                   // 媒体结果不可重建（provider 会展开成图片块）
        if (hasNonTextContent(o.value(QStringLiteral("content"))))
            continue;                                   // Anthropic 式 content 数组里的图片/文件块
        if (o.value(QStringLiteral("isError")).toBool()
            || o.value(QStringLiteral("is_error")).toBool())
            continue;                                   // 错误串是排障线索，ZCode 默认也不清
        if (isProtectedToolName(nameById.value(id)))
            continue;

        if (!haveCurrent) {
            // 前面没有 assistant（历史开机点被截断）：单独成一组，不并入别组
            toolGroups.append(QVector<int>{i});
            continue;
        }
        current.append(i);
    }
    if (haveCurrent && !current.isEmpty())
        toolGroups.append(current);

    const int keep = qMax(1, kKeepRecentToolGroups);
    const int clearGroupCount = toolGroups.size() - keep;
    if (clearGroupCount <= 0)
        return untouched;    // 工具组还不够多，没有"老结果"可清

    QJsonArray projected = messages;
    int cleared = 0;
    qint64 clearedChars = 0;
    for (int g = 0; g < clearGroupCount; ++g) {
        const QVector<int>& group = toolGroups.at(g);
        for (int idx : group) {
            QJsonObject o = projected.at(idx).toObject();
            const QString before = contentAsText(o.value(QStringLiteral("content")));
            clearedChars += before.size();
            o[QStringLiteral("content")] = clearedToolResultText();
            projected.replace(idx, o);
            ++cleared;
        }
    }

    // 净收益不足就整体回滚（ZCode 同样是 256 token 门槛）：清一堆短结果既省不下
    // 多少、又白丢信息，不划算。
    // before 直接复用调用方传进来的估算值 —— 契约上它必须是
    // AIStreamProcessor::estimateMessagesTokens(messages) 的输出，否则差值不可比。
    const int beforeTokens = estimatedTokens > 0
        ? estimatedTokens : AIStreamProcessor::estimateMessagesTokens(messages);
    const int afterTokens = AIStreamProcessor::estimateMessagesTokens(projected);
    if (beforeTokens - afterTokens < kMinTokenSavings)
        return untouched;

    Result result;
    result.messages = projected;
    result.applied = true;
    result.clearedCount = cleared;
    result.clearedChars = clearedChars;
    return result;
}
