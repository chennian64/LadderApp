#include "SessionContextReader.h"
#include "CompactionPoint.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QRegularExpression>
#include <QHash>
#include <QSet>
#include <algorithm>

// ZCode: DEFAULT_OUTPUT_CHAR_BUDGET / MAX_OUTPUT_CHAR_BUDGET
static constexpr int kDefaultOutputCharBudget = 24'000;
static constexpr int kMaxOutputCharBudget = 48'000;
static constexpr int kMinOutputCharBudget = 4'000;
// ZCode: MAX_CHUNK_CHARS（chunk 化阈值；本模块 chunk 级选段仅用于截断判断）
static constexpr int kMaxChunkChars = 28'000;
// ZCode: formatPartForContext 的单 part 截断（P0o=3000）
static constexpr int kMaxPartChars = 3'000;
// ZCode: MAX_LITE_CHUNKS
static constexpr int kMaxChunks = 5;
// ZCode: selectSnippets 无正分命中时的兜底条数
static constexpr int kFallbackRecentSnippets = 12;
// ZCode: scoreSearchText 的命中加分
static constexpr int kFullQueryHitScore = 20;
static constexpr int kTermHitBaseScore = 3;
static constexpr int kTermHitMaxBonus = 5;
/// 旧段（已被压缩出模型视野）的打分惩罚：视野内的内容优先，但旧段的强命中仍能压过
/// 视野内的弱命中被选回来 —— 这正是跨段检索的目的。取值 1.0 小于单次词命中加分，
/// 所以单命中旧段的分数仍 ≥ kTermHitBaseScore，不会因为惩罚而掉出 positives 集合。
static constexpr double kArchivedScorePenalty = 1.0;

namespace {

struct Snippet {
    int index = 0;
    QString role;
    QString content;
    QString searchText;
    double score = 0.0;
    /// true = 已被压缩出模型视野，只存在于 messages 原文（跨段检索的"旧段"）
    bool archived = false;
};

QString messageText(const QJsonValue& content)
{
    if (content.isString()) return content.toString();
    if (!content.isArray()) return QString();
    QStringList parts;
    const auto arr = content.toArray();
    for (const auto& v : arr) {
        const auto o = v.toObject();
        if (o.value(QStringLiteral("type")).toString() != QStringLiteral("text")) continue;
        const QString text = o.value(QStringLiteral("text")).toString();
        if (!text.trimmed().isEmpty() && !parts.contains(text)) parts.append(text);
    }
    return parts.join(QStringLiteral("\n\n"));
}

QString truncateText(const QString& text, int maxChars)
{
    if (text.size() <= maxChars) return text;
    return text.left(maxChars) + QStringLiteral("...[truncated]");
}

/// ZCode tokenizeQuery：ASCII 词 + 中文连续段；中文段长 >2 时补二元切分，
/// 让"压缩历史"这类查询能命中含"压缩"或"历史"的片段。
QStringList tokenizeQuery(const QString& query)
{
    const QString normalized = query.toLower();
    static const QRegularExpression re(QStringLiteral("[a-z0-9_./-]+|[\\p{Script=Han}]+"));
    QSet<QString> terms;
    for (auto it = re.globalMatch(normalized); it.hasNext(); ) {
        const QString match = it.next().captured(0);
        if (match.size() < 2) continue;
        terms.insert(match);
        static const QRegularExpression hanOnly(QStringLiteral("^\\p{Script=Han}+$"));
        if (match.size() > 2 && hanOnly.match(match).hasMatch()) {
            for (int i = 0; i + 1 < match.size(); ++i)
                terms.insert(match.mid(i, 2));
        }
    }
    return QStringList(terms.begin(), terms.end());
}

int countOccurrences(const QString& text, const QString& term)
{
    int count = 0;
    int offset = 0;
    while (true) {
        const int found = text.indexOf(term, offset);
        if (found < 0) return count;
        ++count;
        offset = found + term.size();
    }
}

/// 内容身份键：role + 时间戳 + 正文长度 + 正文 hash。compacted_history 里的条目是从
/// _history 直接拷贝的同一批 QJsonObject（见 AIChatManager::applySummaryResult），
/// 所以这套键能稳定配对压缩态与 messages 两侧的同一条消息。正文为空的（纯工具轮）
/// 返回空串 —— 它们本就进不了检索材料，两侧一起跳过即可。
QString messageKey(const QJsonObject& msg)
{
    const QString role = msg.value(QStringLiteral("role")).toString();
    if (role.isEmpty()) return QString();
    const QString text = messageText(msg.value(QStringLiteral("content")));
    if (text.isEmpty()) return QString();
    return role + QChar(0x1f) + msg.value(QStringLiteral("timestamp")).toString()
         + QChar(0x1f) + QString::number(text.size())
         + QChar(0x1f) + QString::number(qHash(text));
}

/// ZCode scoreSearchText：整串命中 +20，每个词命中 +3~+8（按出现次数），位置做
/// 轻微次序偏置（index/10000）——同分时靠后的片段优先，避免取到开场白。
double scoreSearchText(const QString& searchText, const QString& normalizedQuery,
                       const QStringList& terms, int index)
{
    double score = 0.0;
    if (!normalizedQuery.isEmpty() && searchText.contains(normalizedQuery)) score += kFullQueryHitScore;
    for (const QString& term : terms) {
        if (!searchText.contains(term)) continue;
        score += kTermHitBaseScore + qMin(countOccurrences(searchText, term), kTermHitMaxBonus);
    }
    return score + index / 10000.0;
}

Snippet buildSnippet(const QJsonObject& msg, int index, bool archived)
{
    // 后端注入的非对话消息不进检索材料：system-reminder（引用提醒本身）、retry/错误
    // 报告、以及压缩/模型切换分隔线注记。等价 ZCode 跳过 visibility=model-only。
    if (msg.value(QStringLiteral("injected")).toBool()
        || msg.value(QStringLiteral("suppressDisplay")).toBool()
        || DisplayOnlyMarker::is(msg))
        return Snippet{};

    const QString role = msg.value(QStringLiteral("role")).toString();
    if (role.isEmpty()) return Snippet{};
    const QString body = truncateText(messageText(msg.value(QStringLiteral("content"))).trimmed(),
                                      kMaxPartChars);
    if (body.isEmpty()) return Snippet{};

    Snippet s;
    s.index = index;
    s.role = role;
    s.archived = archived;
    // 旧段条目在正文里显式带标记：模型要能分辨"这段是当前上下文"还是"从原文里翻出来的"，
    // 否则会把已被摘要取代的旧结论当成现役事实。
    s.content = QStringLiteral("[%1] %2%3\ncreated: %4\n%5")
                    .arg(QString::number(index + 1))
                    .arg(role, archived ? QStringLiteral(" (archived)")
                                        : QString())
                    .arg(msg.value(QStringLiteral("timestamp")).toString())
                    .arg(body);
    s.searchText = (role + QStringLiteral("\n") + body).toLower();
    return s;
}

/// ZCode selectSnippets：handoff = 预算内取尾；relevance = 命中分 ≥3 的片段
/// （全不命中退最后 12 条）按分降序填预算，再按原序排回。
QList<Snippet> selectSnippets(const QList<Snippet>& snippets, SessionContextReader::Strategy strategy,
                              int budgetChars)
{
    if (snippets.isEmpty()) return QList<Snippet>();
    if (strategy == SessionContextReader::Strategy::Handoff) {
        QList<Snippet> selected;
        int usedChars = 0;
        for (int i = snippets.size() - 1; i >= 0; --i) {
            const Snippet& s = snippets.at(i);
            if (!selected.isEmpty() && usedChars + s.content.size() > budgetChars) break;
            selected.prepend(s);
            usedChars += s.content.size();
        }
        return selected;
    }

    QList<Snippet> positives;
    for (const Snippet& s : snippets) if (s.score >= kTermHitBaseScore) positives.append(s);
    const QList<Snippet>& ranked = positives.isEmpty() ? snippets.mid(qMax(0, snippets.size() - kFallbackRecentSnippets)) : positives;

    QList<Snippet> sorted = ranked;
    std::stable_sort(sorted.begin(), sorted.end(),
                     [](const Snippet& a, const Snippet& b) {
                         if (a.score != b.score) return a.score > b.score;
                         // 同分：模型视野内的内容先于压缩掉的旧段；再按时间轴靠后者优先
                         if (a.archived != b.archived) return !a.archived;
                         return a.index > b.index;
                     });
    QList<Snippet> selected;
    int usedChars = 0;
    for (const Snippet& s : sorted) {
        if (usedChars > budgetChars) break;
        selected.append(s);
        usedChars += s.content.size();
    }
    std::sort(selected.begin(), selected.end(),
              [](const Snippet& a, const Snippet& b) { return a.index < b.index; });
    return selected;
}

QString formatTranscript(const QString& sessionId, const QString& title,
                         SessionContextReader::Strategy strategy, const QString& query,
                         const QList<Snippet>& snippets, int budgetChars, int archivedCount)
{
    const QString heading = strategy == SessionContextReader::Strategy::Handoff
        ? QStringLiteral("Recent session handoff context") : QStringLiteral("Relevant session context");
    QStringList header{
        QStringLiteral("# %1").arg(heading),
        QStringLiteral("Session: %1 (%2)").arg(title.isEmpty() ? sessionId : title, sessionId),
        QStringLiteral("Strategy: %1").arg(strategy == SessionContextReader::Strategy::Handoff
                                               ? QStringLiteral("handoff") : QStringLiteral("relevance")),
        QStringLiteral("Query: %1").arg(query),
    };
    if (archivedCount > 0)
        header.append(QStringLiteral(
            "Archived: %1 snippet(s) below are marked (archived) — they were compacted out of "
            "the current context and come from the original transcript, not from what the model saw.")
            .arg(archivedCount));
    if (snippets.isEmpty())
        return header.join(QChar('\n')) + QChar('\n')
            + QStringLiteral("No readable transcript content was found in the target session.");
    header.append(QString());

    int remaining = qMax(0, budgetChars - header.join(QChar('\n')).size());
    QStringList body;
    for (const Snippet& s : snippets) {
        const QString next = (body.isEmpty() ? QString() : QStringLiteral("\n\n---\n\n")) + s.content;
        if (next.size() > remaining) {
            if (remaining > 200) body.append(truncateText(next, remaining));
            break;
        }
        body.append(next);
        remaining -= next.size();
    }
    return header.join(QChar('\n')) + body.join(QString());
}

} // namespace

namespace SessionContextReader {

int clampOutputCharBudget(int requested)
{
    if (requested <= 0) return kDefaultOutputCharBudget;
    return qBound(kMinOutputCharBudget, requested, kMaxOutputCharBudget);
}

int outputCharBudgetFromMaxTokens(int maxTokens)
{
    if (maxTokens <= 0) return kDefaultOutputCharBudget;
    return clampOutputCharBudget(maxTokens * 4);
}

QString sessionFileBaseName(const QString& sessionId)
{
    static const QString prefix = QStringLiteral("sess_");
    return sessionId.startsWith(prefix) ? sessionId.mid(prefix.size()) : sessionId;
}

Result build(const QJsonObject& chatObj, const Options& opt)
{
    Result r;
    r.sessionId = opt.sessionId;
    if (chatObj.isEmpty()) return r;
    r.found = true;
    r.title = chatObj.value(QStringLiteral("title")).toString();

    const QJsonArray compacted = chatObj.value(QStringLiteral("compacted_history")).toArray();
    const QJsonArray raw = chatObj.value(QStringLiteral("messages")).toArray();

    // 跨段检索（Phase 3 §1.4）：messages 是全量原文（_history 从不截断，压缩只换掉了
    // compacted_history 里的视图），所以拿它当唯一时间轴主轴 —— 序号、位置偏置、
    // 输出顺序全部落在同一个坐标里，不会有"两段各排各的"造成的乱序。
    // compacted_history 只用来回答"这条还在模型视野内吗"：不在的标记为 archived。
    const bool hasCompactedView = !compacted.isEmpty() && !raw.isEmpty();
    QHash<QString, int> viewKeys;   // 视野内消息的内容键 → 剩余可配对次数
    if (hasCompactedView) {
        for (const auto& v : compacted) {
            const QString key = messageKey(v.toObject());
            if (!key.isEmpty()) viewKeys[key] += 1;
        }
    }

    QJsonArray src = raw.isEmpty() ? compacted : raw;
    QList<Snippet> snippets;
    for (int i = 0; i < src.size(); ++i) {
        const QJsonObject msg = src.at(i).toObject();
        bool archived = false;
        if (hasCompactedView) {
            const QString key = messageKey(msg);
            if (!key.isEmpty()) {
                const int left = viewKeys.value(key, 0);
                if (left > 0) viewKeys[key] = left - 1;   // 按次消费：重复文本不会互相当成同一条
                else archived = true;
            }
        }
        const Snippet s = buildSnippet(msg, i, archived);
        if (s.role.isEmpty()) continue;
        snippets.append(s);
        if (archived) ++r.archivedMessageCount;
    }
    r.messageCount = src.size();

    // 保险：若 compacted_history 里存在 messages 中没有的消息（历史迁移/异常落盘的边角），
    // 补在时间轴末尾 —— 旧实现能返回的内容一条都不能因为换主轴而丢。
    if (hasCompactedView) {
        int extraIdx = src.size();
        for (const auto& v : compacted) {
            const QString key = messageKey(v.toObject());
            if (key.isEmpty() || viewKeys.value(key, 0) <= 0) continue;
            viewKeys[key] = viewKeys.value(key) - 1;
            const Snippet s = buildSnippet(v.toObject(), extraIdx++, false);
            if (s.role.isEmpty()) continue;
            snippets.append(s);
            ++r.messageCount;
        }
    }

    r.readableMessageCount = snippets.size();

    const QStringList terms = tokenizeQuery(opt.query);
    const QString normalizedQuery = opt.query.trimmed().toLower();
    for (int i = 0; i < snippets.size(); ++i) {
        double score = scoreSearchText(snippets[i].searchText, normalizedQuery, terms,
                                       snippets[i].index);
        if (snippets[i].archived) score -= kArchivedScorePenalty;
        snippets[i].score = score;
    }

    const int budget = clampOutputCharBudget(opt.outputCharBudget);
    const QList<Snippet> selected = selectSnippets(snippets, opt.strategy, budget);
    r.selectedMessageCount = selected.size();
    r.content = formatTranscript(opt.sessionId, r.title, opt.strategy, opt.query, selected,
                                 budget, r.archivedMessageCount);
    r.truncated = selected.size() < snippets.size();
    return r;
}

QString formatToolResult(const Result& r)
{
    if (!r.found) {
        return QStringLiteral("Session %1 was not found.").arg(r.sessionId);
    }
    QStringList lines{
        QStringLiteral("read_session_context returned local context for %1.").arg(r.sessionId)};
    if (!r.title.isEmpty()) lines.append(QStringLiteral("Title: %1").arg(r.title));
    // 跨段检索提示：命中里含"已压缩出视野"的原文，来源说明放在正文之外，让模型知道
    // 这段材料不是当前上下文的一部分（正文里逐条另有 (archived) 标记）。
    if (r.archivedMessageCount > 0)
        lines.append(QStringLiteral("Recovered across the compaction boundary: %1 archived "
                                    "snippet(s) taken from the original transcript.")
                         .arg(r.archivedMessageCount));
    if (r.truncated) lines.append(QStringLiteral("The returned context is truncated."));
    lines.append(QString());
    lines.append(r.content);
    return lines.join(QChar('\n'));
}

} // namespace SessionContextReader
