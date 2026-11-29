#ifndef GROUPTOOLS_H
#define GROUPTOOLS_H

#include <QJsonArray>
#include <QJsonObject>
#include <QPair>
#include <QRegularExpression>
#include <QString>
#include <QStringList>
#include <QVector>

/// Pure helpers behind the group-chat tools (create_group / update_group / delete_group /
/// read_group_chat) and the group round state machine (GroupChatController::startRound) —
/// shared by the executors and their self-test.
/// Header-only, no QObject/moc/DLL (same shape as BotWorkDir.h / BotInbox.h / AskUserCard.h):
/// the executor keeps only the singleton/identity wiring, every rule a test can pin down
/// lives here.
namespace MVGroupTools {

/// Default group name when create_group is called without one (DS Bot "defaults to the
/// member names"). Deduped and joined with a CJK separator so it reads naturally in the UI.
inline QString defaultGroupName(const QStringList& labels)
{
    QStringList clean;
    for (const QString& l : labels) {
        const QString t = l.trimmed();
        if (!t.isEmpty() && !clean.contains(t)) clean << t;
    }
    return clean.join(QStringLiteral("、"));
}

/// update_group membership math: start from the current roster, append the arrivals, drop the
/// leavers (order preserved, no duplicates). Callers resolve names to bot ids first.
inline QStringList applyMemberChanges(const QStringList& current,
                                      const QStringList& add,
                                      const QStringList& remove)
{
    QStringList members = current;
    for (const QString& id : add)
        if (!id.isEmpty() && !members.contains(id)) members << id;
    for (const QString& id : remove)
        members.removeAll(id);
    return members;
}

/// "no bot named \"a\", \"b\"" — the shared tail of every name-resolution failure message.
inline QString unknownBotsMessage(const QStringList& unknown)
{
    QStringList quoted;
    for (const QString& u : unknown)
        quoted << QStringLiteral("\"") + u + QStringLiteral("\"");
    return quoted.join(QStringLiteral(", "));
}

/// True for the ways a model writes "no admin". DS Bot allows an admin-less room, but this
/// app's groups always have one (GroupChatController::validateGroup falls back to the first
/// member), so update_group rejects the attempt with a clear reason instead of silently
/// rewriting it to somebody else.
inline bool isNoAdminRef(const QString& raw)
{
    static const QRegularExpression re(QStringLiteral("^(none|nobody|null|无|没有)$"),
                                       QRegularExpression::CaseInsensitiveOption);
    return re.match(raw.trimmed()).hasMatch();
}

/// Permission pattern for create/update/delete_group: the target group's name when known,
/// else "*" (create_group without an explicit name has no room to key a rule on yet).
inline QString adminPermissionPattern(const QJsonObject& args)
{
    QString name = args.value(QStringLiteral("group")).toString().trimmed();
    if (name.isEmpty()) name = args.value(QStringLiteral("name")).toString().trimmed();
    if (name.isEmpty()) name = QStringLiteral("*");
    return name;
}

/// One room line for read_group_chat, keyed by the message's "kind" (see
/// GroupChatController::appendMessage: post / reply / note). Blank names degrade to a
/// readable label instead of an empty "  : text". The leading [#seq] matches the turn
/// prompt's line format, so a model that read the room can quote a line by its seq.
inline QString formatRoomLine(const QJsonObject& msg)
{
    const QString who = msg.value(QStringLiteral("name")).toString().trimmed();
    const QString kind = msg.value(QStringLiteral("kind")).toString();
    const QString body = msg.value(QStringLiteral("text")).toString().simplified();
    const qint64 seq = static_cast<qint64>(msg.value(QStringLiteral("seq")).toDouble());
    const QString tag = seq > 0 ? QStringLiteral("[#%1] ").arg(seq) : QString();
    if (kind == QLatin1String("note"))
        return QStringLiteral("· %1%2").arg(tag, body);
    const QString label = who.isEmpty() ? QStringLiteral("?") : who;
    QString line = QStringLiteral("%1%2: %3").arg(tag, label, body);
    const qint64 qs = static_cast<qint64>(msg.value(QStringLiteral("quoteSeq")).toDouble());
    if (qs > 0) {
        line += QStringLiteral(" ↳引用[#%1] %2: %3")
                    .arg(qs)
                    .arg(msg.value(QStringLiteral("quoteName")).toString(),
                         msg.value(QStringLiteral("quoteText")).toString().simplified());
    }
    return line;
}

/// 回合提示词里的一条房间行正文：simplified 后剪到上限并补 "…"。剪口可能落在反引号串
/// 中间（` 或 ``` 没闭合），原样投喂时这个未闭合串会在后面的行里找配对，把整段内容吞进
/// code span —— 成员工作台里"** 字面量、代码糊成一行"就是从这来的（模型侧也是噪声）。
/// 这里把每行补成自洽的：剪口切开的半截串清掉，再给数量不成对的串补上闭合串（空格分隔，
/// 避免与已有串连成新长度）。没剪到上限的行原样返回。
inline QString clipPromptText(QString text, int limit)
{
    if (limit <= 0 || text.size() <= limit) return text;
    text = text.left(limit);
    while (!text.isEmpty() && text.endsWith(QLatin1Char('`'))) text.chop(1);
    text += QStringLiteral("…");
    int singles = 0, triples = 0;
    for (int i = 0; i < text.size();) {
        if (text.at(i) != QLatin1Char('`')) { ++i; continue; }
        int j = i;
        while (j < text.size() && text.at(j) == QLatin1Char('`')) ++j;
        if (j - i >= 3) ++triples; else ++singles;
        i = j;
    }
    if (triples % 2 == 1) text += QStringLiteral(" ```");
    if (singles % 2 == 1) text += QStringLiteral(" `");
    return text;
}

/// 一次 @ 命中：候选串 + 它在原文里的位置（@ 的下标 at、候选串结束的下标 end）。
/// 位置是给 mentionIsHandoff 用的 —— "这个 @ 是不是一次交办"取决于它出现在什么语境里，
/// 光有名字裁不了。
struct MentionHit {
    QString name;
    int at{0};
    int end{0};
};

/// The raw @-candidates of a room message (first half of GroupChatController::mentionedMembers):
/// each "@" followed by 1..32 name characters. Whitespace and the common CJK/Latin punctuation
/// end a candidate, and "@" itself does too — so a packed run like "@a@b" splits into two
/// candidates instead of swallowing both. CJK text glues to the name ("@麦子你们继续") and is
/// resolved by mentionedIds' prefix rule, not here. Pure so the self-test pins the split.
inline QVector<MentionHit> mentionHits(const QString& text)
{
    QVector<MentionHit> out;
    if (!text.contains(QLatin1Char('@'))) return out;
    static const QRegularExpression re(QStringLiteral(
        "@([^@\\s,,.;:!?，。；：！？、()（）\\[\\]【】<>《》\"'’“”]{1,32})"));
    auto mt = re.globalMatch(text);
    while (mt.hasNext()) {
        const auto m = mt.next();
        MentionHit h;
        h.name = m.captured(1);
        h.at = m.capturedStart(0);
        h.end = m.capturedEnd(0);
        out << h;
    }
    return out;
}

/// 名字列表版（自检与不需要位置的调用点用）。
inline QStringList mentionCandidates(const QString& text)
{
    QStringList out;
    for (const MentionHit& h : mentionHits(text)) out << h.name;
    return out;
}

/// 分句边界：换行与中英文句末/分号标点。裁决 @ 语境时只看它所在的那一分句 —— 跨句的
/// "要不要"（"要不要我安排？@老周 你来看"）不该牵连到下一句里的 @。
/// 全角标点必须走 QChar(码点)：QLatin1Char 只存 char，QLatin1Char('？') 会把 U+FF1F
/// 截成 0x1F，边界判定整个失效（自检的"？@小柯"用例就是被这个坑挂掉的）。
inline bool mentionClauseBreak(QChar c)
{
    return c == QLatin1Char('\n') || c == QLatin1Char(';') || c == QLatin1Char('!')
        || c == QLatin1Char('?')
        || c == QChar(0x3002)   // 。
        || c == QChar(0xFF01)   // ！
        || c == QChar(0xFF1F)   // ？
        || c == QChar(0xFF1B);  // ；
}

/// atPos 处这个 @ 是不是一次**交办**（该唤醒被点名的成员）？不是 = 只是被"提及"。
///
/// 群里 @ 有两种语义，代码原先只认一种（凡是 @ 就唤醒），于是群主问用户
/// "要不要我安排 @老周 或 @阿澈 接这个活？" 时老周被直接唤醒开工 —— 用户没拍板，
/// 成员先动了。真实案例：房间 grp_0b2edd71 的 seq12/seq13 就是这么串起来的。
///
/// 判为"不是交办"的两支（都很窄，避免把真正的 @ 交接吃掉 —— 早先"@ 被吞导致一轮说完
/// 集体失声"的教训）：
///   ① 同一个分句里用"或"并列了**两位以上**成员 = 在给用户出选项（"@老周 或 @阿澈 谁来？"）；
///      单个 @ 紧跟在"或"后面也归这一支（"让他或 @阿澈 来做"）。
///      只认"或"（含"或者"）："还是"在中文里也当"仍然"讲（"还是不行"），当连接词用太危险。
///   ② @ 之前的分句里既有征询词（要不要 / 需不需要 / 要不 / 是否需要 / 有无必要 / 是否要）
///      又有"我"（我们/咱们）= 发言者在向用户征询**自己的安排**，被 @ 的人是安排对象
///      （"要不要我安排 @老周 接这个活？"）。
/// 其它一律照旧唤醒 —— "@老周 你先列个清单"、"@小柯 请汇总"、"@老周 你看是不是这个意思"、
/// 结尾的呼语（"…要不要我先列个清单拍板？@小柯"）都还是交办。纯函数，自检钉住。
inline bool mentionIsHandoff(const QString& text, int atPos)
{
    if (atPos < 0 || atPos >= text.size() || text.at(atPos) != QLatin1Char('@'))
        return true;   // 位置对不上（不该发生）：不拦，保持旧行为
    int from = atPos;
    while (from > 0 && !mentionClauseBreak(text.at(from - 1))) --from;
    int to = atPos;
    while (to < text.size() && !mentionClauseBreak(text.at(to))) ++to;
    const QString clause = text.mid(from, to - from);
    const QString lead = text.mid(from, atPos - from).trimmed();
    // ① "或"并列：在出选项，不是指派
    if (clause.contains(QStringLiteral("或"))) {
        if (mentionHits(clause).size() >= 2) return false;
        if (lead.endsWith(QStringLiteral("或")) || lead.endsWith(QStringLiteral("或者")))
            return false;
    }
    // ② "要不要我…" 这类向用户征询自己安排的句式
    static const QStringList kAsking{
        QStringLiteral("要不要"), QStringLiteral("需不需要"), QStringLiteral("要不"),
        QStringLiteral("是否需要"), QStringLiteral("有无必要"), QStringLiteral("是否要"),
    };
    bool asking = false;
    for (const QString& w : kAsking) {
        if (lead.contains(w)) { asking = true; break; }
    }
    if (!asking) return true;
    return !(lead.contains(QStringLiteral("我")) || lead.contains(QStringLiteral("咱们")));
}

/// Candidates -> member ids: an alias that equals the candidate, or is a PREFIX of it, names
/// that member. The prefix rule is what makes "@麦子你们继续" wake 麦子 — Chinese runs without
/// spaces between words, so "@name" followed directly by prose is the normal way to write it
/// (the frontend popup inserts a chip precisely to avoid ambiguity, but typed text stays text).
/// Longest alias wins ("老周" beats "老"), a candidate names at most one member, and a member
/// matched earlier in the text is not reported twice. roster = (id, aliases) in member order;
/// matching is case-insensitive.
inline QStringList mentionedIds(const QStringList& candidates,
                                const QVector<QPair<QString, QStringList>>& roster)
{
    QStringList found;
    for (const QString& cand : candidates) {
        if (cand.isEmpty()) continue;
        QString bestId;
        int bestLen = 0;
        for (const auto& entry : roster) {
            if (found.contains(entry.first)) continue;
            for (const QString& a : entry.second) {
                const int n = a.size();
                if (n == 0 || n > cand.size() || n <= bestLen) continue;
                if (cand.left(n).compare(a, Qt::CaseInsensitive) != 0) continue;
                bestLen = n;
                bestId = entry.first;
            }
        }
        if (!bestId.isEmpty()) found << bestId;
    }
    return found;
}

/// The round's speaking order (GroupChatController::startRound): mode "everyone" = every
/// member in roster order; mode "admin" (群主主导) = the admin only, plus whoever the text
/// @-mentions (mentionIds already resolved by the caller against name/displayName/personaName).
/// The sender is then dropped — the one who just spoke does not answer itself.
///
/// An empty result means nobody has to answer: the message just lands in the room and no
/// round starts. That is exactly what a group owner posting an un-@-ed task in an admin-led
/// group hits (the built-in order is [admin], and the admin is the sender) — see
/// ToolExecutionDispatcher::executeGroupTool, which reports it to the model instead of
/// claiming "members answer one at a time".
inline QStringList roundOrder(const QString& mode, const QString& adminBotId,
                              const QStringList& members, const QString& fromBotId,
                              const QStringList& mentionIds)
{
    QStringList order;
    if (mode == QLatin1String("everyone")) order = members;
    else if (members.contains(adminBotId)) order << adminBotId;
    for (const QString& id : mentionIds)
        if (!id.isEmpty() && !order.contains(id)) order << id;
    if (!fromBotId.isEmpty()) order.removeAll(fromBotId);
    return order;
}

/// Which slots start speaking the moment a round opens (GroupChatController::startRound):
/// a round in 群主指令模式 (mode "admin") is parallel — every scheduled member starts at once;
/// 全员轮流 ("everyone") is serial — only the first one wakes and advanceRound walks the rest
/// in turn order (the DS Bot room cadence — @ hand-offs and peer review depend on it).
/// Returns slot indexes; empty for an empty round. Pure so the self-test pins "parallel really
/// starts everybody".
inline QVector<int> wakePlan(int turnCount, bool parallel)
{
    QVector<int> out;
    if (turnCount <= 0) return out;
    if (parallel) {
        out.reserve(turnCount);
        for (int i = 0; i < turnCount; ++i) out << i;
        return out;
    }
    out << 0;
    return out;
}

/// The first slot still queued (advanceRound's "who speaks next"); -1 = nobody waiting.
inline int firstWaitingIndex(const QStringList& slotStatuses)
{
    for (int i = 0; i < slotStatuses.size(); ++i)
        if (slotStatuses.at(i) == QLatin1String("waiting")) return i;
    return -1;
}

/// True while any slot is still speaking. A parallel round finishes only when nobody is
/// waiting AND nobody is speaking — one member posting while the others are still at work
/// must not end the round (erasing it there would strand the remaining speakers).
inline bool anySpeaking(const QStringList& slotStatuses)
{
    for (const QString& s : slotStatuses)
        if (s == QLatin1String("speaking")) return true;
    return false;
}

/// 一次 @ 中继（advanceRound 里"被点名的成员插到本槽位之后"）要不要给这位成员新插一个
/// waiting 槽。入参 = 这位成员在本轮已有的**全部**槽位状态（见 slotsOfMember）。
///
/// 只要还有 waiting（已经排在队里）或 speaking（正在说，它的槽结算完就走）就**不插** ——
/// 它已经会被轮到，插了就是同一轮里重复排队。
///
/// 全是已结算的槽（posted / passed / failed）时返回 true —— 这是关键的一支："@ 一个本轮
/// 已经发过言的人"正是最自然的 @ 交接形态（群主开场把任务交代完，成员回一句"@群主 请汇总"；
/// 或最后一位交付完 @ 主管汇总）。把这种槽当成"重复"跳过的话，本轮就没有 waiting 槽了，
/// advanceRound 立刻判定"本轮结束"，被 @ 的人永远唤不醒 —— 群里表现为"一轮说完集体失声"，
/// 用户只能手动再 @ 一次。纯函数，自检钉住（含真实回归场景）。
inline bool needsMentionSlot(const QStringList& memberSlotStatuses)
{
    for (const QString& s : memberSlotStatuses) {
        if (s == QLatin1String("waiting") || s == QLatin1String("speaking"))
            return false;
    }
    return true;
}

/// 本轮的**开工方式**，由群的 mode 唯一决定（不再有独立开关、也没有"本轮覆盖"）：
/// admin（群主指令）= 并行 —— 被 @ 到的成员同时开工，群主轮内继续派活；
/// everyone（全员轮流）= 串行 —— 按名册顺序一次一位（@ 交接/互评靠它）。
/// 空/未知 mode 走 admin（validateGroup 同样把它纠正成 admin）。纯函数，自检钉住两个方向。
inline bool roundParallel(const QString& mode)
{
    return mode != QLatin1String("everyone");
}

/// admin（并行）群同时开工的 worker 上限：群主/Chief 的监督回合不占名额，0/非法回落默认值。
/// 与「设置 → Bot → 群聊」的范围共用同一份契约（写端原样落盘，读端一律经过 clamp）。
constexpr int kDefaultMaxParallelBots = 4;
constexpr int kMinParallelBots = 1;
constexpr int kMaxParallelBots = 16;

inline int clampMaxParallelBots(int value)
{
    // <= 0 = 没设/手改坏了（设置页不会写这种值）：用默认值，而不是把群变成"没有 worker 能开工"。
    if (value <= 0) return kDefaultMaxParallelBots;
    return qBound(kMinParallelBots, value, kMaxParallelBots);
}

/// 推进到下一个唤醒点（advanceRound 结算一位发言者之后）时叫醒谁：串行 = 队首一位；
/// 并行 = 排队中的成员一起开工，但最多补到 maxParallel 位在干（群主/监督槽不占名额，
/// 由调用方从 workerSpeaking 里先剔掉）。maxParallel <= 0 = 旧口径：并行全叫起来。
/// 返回槽位下标，空 = 没人排队或并发已满（等有人结算再说）。
/// 纯函数，自检钉住"并行受上限约束、串行永远只叫一位"。
inline QVector<int> wakeWaitingPlan(const QStringList& slotStatuses, bool parallel,
                                    int maxParallel = 0, int workerSpeaking = 0)
{
    QVector<int> out;
    int room = 1;
    if (parallel)
        room = maxParallel > 0 ? qMax(0, maxParallel - workerSpeaking) : slotStatuses.size();
    else if (workerSpeaking > 0)
        room = 0;   // 串行：还有人在说就不叫下一位
    for (int i = 0; i < slotStatuses.size() && out.size() < room; ++i) {
        if (slotStatuses.at(i) != QLatin1String("waiting")) continue;
        out << i;
    }
    return out;
}

/// 群聊进行中收到**用户**新消息时，谁可以现在就开工（GroupChatController::post 的
/// 即时唤醒分支）：按发言顺序过滤掉本轮已有 waiting（已排在队里 —— 轮到它时增量投喂
/// 自然带上这条消息）或 speaking（正在说，不打断）槽位的成员；其余成员本轮一个活动槽位
/// 都没有，可以立刻按 speaking 开工，消息不必压到本轮结束再开新一轮。
///
/// 要修的场景：一位成员正在发言（比如被 @ 接力），主 Bot 闲置着，用户发一句话 ——
/// 旧实现一律进 _pendingPosts 干等本轮结束，用户看到的是"消息被忽略"。空返回 = 没人能
/// 现在开工（回应者要么在说、要么已在队列里），调用方回退到排队。
///
/// order = MVGroupTools::roundOrder 的发言顺序；memberSlotStatuses = (成员 id, 该成员本轮
/// 全部槽位状态)。纯函数，自检钉住（含"被停的槽不算活动槽，可以重新唤醒"一支）。
inline QStringList respondersWakableNow(
    const QStringList& order,
    const QVector<QPair<QString, QStringList>>& memberSlotStatuses)
{
    QStringList out;
    for (const QString& id : order) {
        if (id.isEmpty() || out.contains(id)) continue;
        bool queuedOrSpeaking = false;
        for (const auto& entry : memberSlotStatuses) {
            if (entry.first != id) continue;
            // needsMentionSlot = 该成员还没有 waiting/speaking 槽；取反 = 已有活动槽
            if (!needsMentionSlot(entry.second)) { queuedOrSpeaking = true; break; }
        }
        if (!queuedOrSpeaking) out << id;
    }
    return out;
}

/// 槽位是否已结算（posted / passed / failed / stopped）。收尾判定只认已结算的槽。
inline bool isSettledSlotStatus(const QString& status)
{
    return status == QLatin1String("posted") || status == QLatin1String("passed")
        || status == QLatin1String("failed") || status == QLatin1String("stopped");
}

/// 群聊收尾回合（auto wrap-up）：本轮成员都说完之后，群主还应有一次"根据大家发言收尾"的
/// 机会 —— 否则子 Bot 说完却没 @ 群主时本轮就地结束，群主永远没机会汇总/安排下一步
/// （用户看到的"子 Bot 都做完了，群聊卡住不动"）。返回 true = 现在该给群主插一个收尾槽。
///
/// 六条边界（纯函数，自检钉住）：
///   ① 群主自己已经用 group_finish 标记完成 → 不插（这就是"不发言 + 标记完成"的停止口）；
///   ② 自动收尾次数已达上限 → 不插（群主收尾时 @ 成员接力可以再来一轮收尾，但不能无限循环）；
///   ③ 本轮还没有任何已结算的槽 → 不插；
///   ④ 最后一个结算的槽是群主、且它**说了内容** → 不插（群主已经拿到最后发言权，
///      再插就是同一个人连说两轮）；
///   ⑤ 本轮没有成员真正发过言（只有群主自己说 / 成员全部 [PASS]）→ 不插：没有可收尾的内容；
///   ⑥ 最后一个槽是群主的 [PASS]（不发言）却没标记完成 → 插：这是"还没结束"的信号，
///      再问一次"已完成就 group_finish，没完成就说下一步"，上限仍由 ② 兜底。
///
/// slotPairs = (botId, status)，按本轮 turns 的顺序（@ 中继插在发言者之后，所以下标顺序就是
/// 时间顺序）。status 里出现 waiting/speaking 的调用方不该进来（本轮还没到收尾点）。
/// 名字不能叫 slots —— 那是 Qt 的关键字宏（qobjectdefs.h 展开为空），同 GroupRound::turns。
inline bool needsWrapUpTurn(const QVector<QPair<QString, QString>>& slotPairs,
                            const QString& adminBotId, bool finished,
                            int wrapUps, int maxWrapUps)
{
    if (finished || adminBotId.isEmpty() || wrapUps >= maxWrapUps) return false;
    int lastSettled = -1;
    bool memberSpoke = false;
    for (int i = 0; i < slotPairs.size(); ++i) {
        const QString& id = slotPairs.at(i).first;
        const QString& st = slotPairs.at(i).second;
        if (!isSettledSlotStatus(st)) continue;
        lastSettled = i;
        // [PASS] 不算"发过言"：成员明确说没补充，群主再总结一遍只是噪声。
        if (id != adminBotId
            && (st == QLatin1String("posted") || st == QLatin1String("failed")
                || st == QLatin1String("stopped")))
            memberSpoke = true;
    }
    if (lastSettled < 0 || !memberSpoke) return false;
    if (slotPairs.at(lastSettled).first != adminBotId) return true;
    return slotPairs.at(lastSettled).second == QLatin1String("passed");   // ⑥
}

// ── Group-chat context limits (Settings → Bot → group context) ──────────────
// Four knobs the controller applies when feeding a round and when trimming the room. The
// defaults and ranges here are the shared contract:
//   * settings page  — SettingsNumberField min/max mirror the ranges below;
//   * write side     — AIChatDialog::onSetConfigRequested just persists the raw string;
//   * read side      — GroupChatController::limitFromConfig clamps through clampGroupLimit,
//                      so a hand-edited config file can never smuggle an out-of-range value
//                      into a prompt or shrink the room below what the UI allows.
enum class GroupLimit {
    FirstLook,   // history lines fed when a member first speaks in a room (was kPromptFirstLook)
    DeltaMax,    // most new lines fed per round (was kPromptDeltaMax)
    TextLimit,   // per-line truncation inside the turn prompt (was kPromptTextLimit)
    RoomMax,     // room message cap; oldest are dropped past it (was kMaxRoomMessages)
};

inline int defaultGroupLimit(GroupLimit kind)
{
    switch (kind) {
    case GroupLimit::FirstLook: return 12;
    case GroupLimit::DeltaMax:  return 24;
    case GroupLimit::TextLimit: return 240;
    case GroupLimit::RoomMax:   return 400;
    }
    return 0;
}

/// Clamp into the UI range; 0/negative (unset or garbage) falls back to the default — the
/// settings page never writes those, only a hand-edited config file can.
inline int clampGroupLimit(GroupLimit kind, int value)
{
    if (value <= 0) return defaultGroupLimit(kind);
    switch (kind) {
    case GroupLimit::FirstLook: return qMin(value, 50);
    case GroupLimit::DeltaMax:  return qMin(value, 96);
    case GroupLimit::TextLimit: return qBound(40, value, 2000);
    case GroupLimit::RoomMax:   return qBound(50, value, 2000);
    }
    return value;
}

} // namespace MVGroupTools

#endif // GROUPTOOLS_H
