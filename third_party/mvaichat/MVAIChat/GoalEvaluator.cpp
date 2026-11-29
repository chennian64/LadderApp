#include "GoalEvaluator.h"
#include "SubagentSession.h"

#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QJsonParseError>
#include <QStringList>

GoalEvaluator::GoalEvaluator(QObject* parent)
    : QObject(parent)
{
}

GoalEvaluator::~GoalEvaluator()
{
    cancel();
}

void GoalEvaluator::setSessionFactory(SessionFactory factory)
{
    _sessionFactory = std::move(factory);
}

bool GoalEvaluator::isConfigured() const
{
    return static_cast<bool>(_sessionFactory);
}

bool GoalEvaluator::isBusy() const
{
    return _session != nullptr;
}

void GoalEvaluator::cancel()
{
    if (_session) {
        auto* s = _session;
        _session = nullptr;
        const QString id = _currentRequestId;
        _currentRequestId.clear();
        _currentGoal.clear();
        // 断开所有信号连接，避免回调在已清理的状态上误操作
        s->disconnect(this);
        s->abort(QStringLiteral("[Aborted by user]"));
        s->deleteLater();
        Q_EMIT failed(id, QStringLiteral("aborted"));
    }
}

QString GoalEvaluator::buildSystemPrompt()
{
    return QStringLiteral(
        "You are a Goal Completion Evaluator. A separate AI agent is autonomously "
        "working toward a user goal across multiple turns. After each turn, you judge "
        "whether the goal has been achieved.\n\n"
        "## Verification Strategy (follow this exactly)\n"
        "Step 1 — Analyze the transcript: Identify the 1-3 KEY claims the agent made "
        "this turn that matter for the goal (e.g., \"added function X\", \"fixed bug Y\", "
        "\"build passes\"). Ignore minor statements.\n"
        "Step 2 — Verify each key claim with ONE targeted tool call:\n"
        "  - If the agent claims to have modified a file: read that file's relevant "
        "section (use offset/limit to read only the changed region, not the whole file).\n"
        "  - If the agent claims to have added a function/symbol: grep for its name to "
        "confirm it exists.\n"
        "  - If the agent claims a build/test passes: check whether the output file or "
        "artifact exists.\n"
        "Step 3 — Output your verdict immediately. Do NOT re-verify something you "
        "already confirmed. Do NOT read the same file twice. Once all key claims are "
        "checked, stop calling tools and output the JSON verdict.\n\n"
        "## Efficiency Rules\n"
        "- Prefer grep/glob to locate, then read only the relevant lines with offset/limit.\n"
        "- Never read an entire large file — use grep first to find the relevant section.\n"
        "- If a claim cannot be verified (file not found, symbol missing), that counts "
        "as evidence against \"done\" — do not keep searching, just verdict \"continue\".\n"
        "- Aim for 5-15 tool calls total. If you have verified all key claims, stop "
        "calling tools immediately and output the JSON verdict. If you keep calling "
        "tools beyond the limit, you will be forced to conclude with no tools available.\n\n"
        "## Verdicts\n"
        "  - \"done\": the goal is verifiably achieved — you confirmed the key evidence.\n"
        "  - \"blocked\": the agent cannot proceed (missing dependency, denied permission, "
        "unrecoverable error) and further turns won't help.\n"
        "  - \"continue\": the goal is not yet achieved but progress is possible.\n"
        "Be strict but efficient: verify the KEY claim ONCE, then decide. Do not "
        "over-verify out of caution — one confirmed piece of evidence is enough.\n\n"
        "## Output Format\n"
        "Provide a brief analysis of progress made and what remains (2-4 sentences), "
        "then on the last line output ONLY a compact JSON object, no markdown, no "
        "extra text:\n"
        "  {\"verdict\":\"done|blocked|continue\",\"reason\":\"<one short sentence>\"}\n"
        "The reason must be concise (<= 30 words) and, when verdict is \"continue\", "
        "should hint what the agent should focus on next.");
}

QString GoalEvaluator::buildUserPrompt(const QString& goal, const QString& transcript) const
{
    return QStringLiteral(
        "## Goal\n%1\n\n"
        "## Conversation transcript (most recent turns)\n%2\n\n"
        "Analyze the progress and output your verdict in the required JSON format.")
        .arg(goal, transcript);
}

void GoalEvaluator::evaluate(const QString& requestId, const QString& goal, const QString& transcript)
{
    if (goal.trimmed().isEmpty()) {
        Q_EMIT failed(requestId, QStringLiteral("empty goal"));
        return;
    }
    if (!_sessionFactory) {
        Q_EMIT failed(requestId, QStringLiteral("evaluator session factory not configured"));
        return;
    }
    // 取消已有请求
    if (_session) {
        cancel();
    }

    _currentRequestId = requestId;
    _currentGoal = goal;

    startSession(requestId, goal, transcript);
}

void GoalEvaluator::startSession(const QString& requestId, const QString& goal, const QString& transcript)
{
    // 构建 prompt：system prompt 已由 AgentDef.extraPrompt 承载，
    // 这里只需要传 user 消息
    QString userMsg = buildUserPrompt(goal, transcript);

    _session = _sessionFactory(QStringLiteral("goal-evaluator"), userMsg);
    if (!_session) {
        _currentRequestId.clear();
        _currentGoal.clear();
        Q_EMIT failed(requestId, QStringLiteral("failed to create evaluator session"));
        return;
    }

    // 子代理自身的 display 由它的 historyUpdated 信号转发到前端
    // 这里只需监听 finished 信号提取裁决
    connect(_session, &SubagentSession::finished, this,
            [this](const QString& result, const QString& status) {
        onSessionFinished(result, status);
    });
    _session->start();
}

void GoalEvaluator::onSessionFinished(const QString& result, const QString& status)
{
    auto* session = qobject_cast<SubagentSession*>(sender());
    if (!session) {
        return;
    }

    // 非当前 session 则忽略（已被 cancel/新请求顶掉）
    if (session != _session) {
        return;
    }

    const QString reqId = _currentRequestId;
    const QString goal = _currentGoal;
    _currentRequestId.clear();
    _currentGoal.clear();
    _session = nullptr;

    if (status == QStringLiteral("timeout")) {
        Q_EMIT failed(reqId, QStringLiteral("evaluator timed out"));
        session->deleteLater();
        return;
    }

    // 注意：SubagentSession 成功结束时 emit 的状态是 "completed"（见
    // SubagentSession::finalize），不是 "success" —— 旧代码判 "success" 会让
    // 成功分支永远不可达，每轮都退化成「从 displayHistory 猜测裁决」。
    if (status != QStringLiteral("completed")) {
        // 工具调用上限等非正常结束：尝试从 session 已有内容中提取裁决，
        // 避免因局部失败导致主代理 goal 循环卡住。
        QString partialContent;
        const QJsonArray hist = session->fullHistory();
        for (int i = hist.size() - 1; i >= 0; --i) {
            const auto m = hist.at(i).toObject();
            if (m.value(QStringLiteral("role")).toString() == QStringLiteral("assistant")) {
                partialContent = m.value(QStringLiteral("content")).toString();
                if (!partialContent.isEmpty()) break;
            }
        }
        if (!partialContent.isEmpty()) {
            QString reason;
            const Verdict verdict = parseVerdict(partialContent, reason);
            if (verdict != Verdict::Continue || !reason.isEmpty()) {
                session->deleteLater();
                Q_EMIT finished(reqId, verdict, reason);
                return;
            }
        }
        // 实在无法提取裁决时，输出 Continue 防止卡住
        session->deleteLater();
        Q_EMIT finished(reqId, Verdict::Continue,
                        QStringLiteral("Evaluator did not complete (limit reached), assuming continue"));
        return;
    }

    // 解析裁决
    QString reason;
    const Verdict verdict = parseVerdict(result, reason);
    // 如果没有解析出 reason，用结论文本的前 120 字符兜底
    if (reason.isEmpty()) {
        reason = result.left(120).trimmed();
        // 去掉末尾可能的不完整 JSON
        int jsonStart = reason.indexOf(QLatin1Char('{'));
        if (jsonStart >= 0)
            reason = reason.left(jsonStart).trimmed();
    }

    session->deleteLater();
    Q_EMIT finished(reqId, verdict, reason);
}

GoalEvaluator::Verdict GoalEvaluator::parseVerdict(const QString& text, QString& outReason)
{
    outReason.clear();
    QString trimmed = text.trimmed();

    // 去掉可能残留的 markdown 代码围栏
    if (trimmed.startsWith(QStringLiteral("```"))) {
        int firstNl = trimmed.indexOf('\n');
        if (firstNl > 0) trimmed = trimmed.mid(firstNl + 1);
        if (trimmed.endsWith(QStringLiteral("```")))
            trimmed.chop(3);
        trimmed = trimmed.trimmed();
    }

    // 优先尝试解析最后一个 JSON 对象（截取最后一个 { 到最后一个 }）
    int braceStart = trimmed.lastIndexOf('{');
    int braceEnd = trimmed.lastIndexOf('}');
    QString verdictStr;
    bool jsonParsed = false;
    if (braceStart >= 0 && braceEnd > braceStart) {
        const QString jsonPart = trimmed.mid(braceStart, braceEnd - braceStart + 1);
        QJsonParseError pe{};
        const auto doc = QJsonDocument::fromJson(jsonPart.toUtf8(), &pe);
        if (pe.error == QJsonParseError::NoError && doc.isObject()) {
            jsonParsed = true;
            const auto obj = doc.object();
            verdictStr = obj.value(QStringLiteral("verdict")).toString().trimmed().toLower();
            outReason = obj.value(QStringLiteral("reason")).toString().trimmed();
        }
    }

    // JSON 解析成功：只认 verdict 字段。空 verdict（如 {"verdict":"","reason":"..."}）
    // 视为 Continue；无法识别的取值同样保守回 Continue，绝不降级去扫整段分析文本。
    if (jsonParsed) {
        if (verdictStr.contains(QStringLiteral("done")))
            return Verdict::Done;
        if (verdictStr.contains(QStringLiteral("blocked")))
            return Verdict::Blocked;
        return Verdict::Continue;
    }

    // JSON 解析失败（或未找到 JSON）时回退到关键词匹配（模型偶尔不按格式输出）。
    // 旧实现把整段分析 toLower() 后找 "done"/"blocked"：分析里出现 "not done yet"
    // 会被判成 Done，中文裁决（完成/受阻）则永远落 Continue。这里只看最后一行
    // 非空文本，并先做否定式过滤。
    QStringList lines = trimmed.split(QLatin1Char('\n'));
    QString lastLine;
    for (int i = lines.size() - 1; i >= 0; --i) {
        lastLine = lines.at(i).trimmed();
        if (!lastLine.isEmpty()) break;
    }
    const QString lower = lastLine.toLower();

    if (lower.contains(QStringLiteral("not done"))
        || lower.contains(QStringLiteral("incomplete"))
        || lower.contains(QStringLiteral("not complete"))
        || lower.contains(QStringLiteral("not yet"))
        || lower.contains(QStringLiteral("未完成"))
        || lower.contains(QStringLiteral("尚未"))
        || lower.contains(QStringLiteral("还没"))) {
        return Verdict::Continue;
    }
    if (lower.contains(QStringLiteral("blocked"))
        || lower.contains(QStringLiteral("受阻"))
        || lower.contains(QStringLiteral("阻塞")))
        return Verdict::Blocked;
    if (lower.contains(QStringLiteral("done"))
        || lower.contains(QStringLiteral("完成"))
        || lower.contains(QStringLiteral("达成"))
        || lower.contains(QStringLiteral("已实现")))
        return Verdict::Done;
    return Verdict::Continue;
}
