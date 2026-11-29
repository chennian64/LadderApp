#include "GoalModeController.h"
#include <QRegularExpression>
#include <QFile>
#include <QDateTime>

GoalModeController::GoalModeController(QObject *parent)
    : QObject(parent)
{
}

bool GoalModeController::start(const QString& goal)
{
    if (isActive())
        return false;
    _goal = goal.trimmed();
    _criteria.clear();
    _startedAtMs = QDateTime::currentMSecsSinceEpoch();
    _iteration = 0;
    _lastReason.clear();
    // 上一目标的评估反馈不能泄漏进新目标的首轮提示词（否则新目标一开始就被旧结论带偏）。
    _lastEvaluatorOutput.clear();
    // 先进入澄清轮：验收标准没谈清楚之前不开始推进（否则「完成」无从判定）。
    _state = State::Clarifying;
    Q_EMIT goalStarted(_goal);
    return true;
}

bool GoalModeController::pause()
{
    if (_state != State::Pursuing)
        return false;
    _state = State::Paused;
    Q_EMIT paused();
    return true;
}

bool GoalModeController::resume()
{
    if (_state != State::Paused)
        return false;
    _state = State::Pursuing;
    Q_EMIT resumed();
    return true;
}

void GoalModeController::clear()
{
    _state = State::Idle;
    _goal.clear();
    _criteria.clear();
    _startedAtMs = 0;
    _iteration = 0;
    _lastReason.clear();
    _lastEvaluatorOutput.clear();
    Q_EMIT cleared();
}

bool GoalModeController::extractCriteria(const QString& text, QString* criteriaOut)
{
    if (text.isEmpty())
        return false;
    static const QRegularExpression re(
        QStringLiteral(R"(<goal-criteria>([\s\S]*?)</goal-criteria>)"),
        QRegularExpression::CaseInsensitiveOption);
    const auto m = re.match(text);
    if (!m.hasMatch())
        return false;
    const QString body = m.captured(1).trimmed();
    if (body.isEmpty())
        return false;
    if (criteriaOut)
        *criteriaOut = body;
    return true;
}

bool GoalModeController::applyCriteria(const QString& criteria)
{
    if (_state != State::Clarifying)
        return false;
    const QString trimmed = criteria.trimmed();
    if (trimmed.isEmpty())
        return false;
    _criteria = trimmed;
    _state = State::Pursuing;
    Q_EMIT criteriaEstablished(_criteria);
    return true;
}

GoalModeController::TurnOutcome GoalModeController::evaluateTurn(const QString& lastAssistantContent)
{
    if (_state != State::Pursuing)
        return TurnOutcome::Idle;

    // 完成判定：完成与否完全由独立评估器裁决，主 AI 自报的 <goal-complete> 不再被信任。
    // 启用评估器时直接忽略该标记（无论 AI 怎么声称，证据不足就继续）；未启用评估器时
    // 回退到标记自报（无评估器可用的兜底路径，否则循环只能靠 maxIterations 终止）。
    if (!_useExternalEvaluator && lastAssistantContent.contains(QStringLiteral("<goal-complete>"))) {
        _state = State::Completed;
        Q_EMIT goalCompleted();
        return TurnOutcome::Completed;
    }
    // 阻塞标记：阻塞是主 AI「无法继续」的自陈（非成功声明），保留短路以提前止损，
    // 避免无谓的评估请求；评估器同样可判 Blocked，但主 AI 显式声明可优先短路。
    if (lastAssistantContent.contains(QStringLiteral("<goal-blocked>"))) {
        _state = State::Blocked;
        Q_EMIT goalBlocked();
        return TurnOutcome::Blocked;
    }

    // 迭代上限：推进前自增，超限停止（标记优先于上限，已在上方处理）
    if (_iteration + 1 >= _maxIterations) {
        // 保留 _goal 与 _iteration 供 UI 通知与用户回顾；状态切回 Idle 表示循环不再继续。
        // 下次 start() 会重置 _iteration=0；用户也可显式 clear() 立即清空。
        _state = State::Idle;
        Q_EMIT maxIterationsReached();
        return TurnOutcome::MaxIterationsReached;
    }

    // 启用独立评估器：本轮交由异步评估器裁决，不在此自增迭代（推进留到 applyExternalVerdict）。
    if (_useExternalEvaluator)
        return TurnOutcome::Pending;

    ++_iteration;
    return TurnOutcome::Continue;
}

GoalModeController::TurnOutcome GoalModeController::applyExternalVerdict(ExternalVerdict verdict, const QString& reason)
{
    // 异步回调期间状态可能已被 pause/clear 改变，需重新校验。
    if (_state != State::Pursuing) {
        return TurnOutcome::Idle;
    }

    _lastReason = reason.trimmed();

    if (verdict == ExternalVerdict::Done) {
        _state = State::Completed;
        Q_EMIT goalCompleted();
        return TurnOutcome::Completed;
    }
    if (verdict == ExternalVerdict::Blocked) {
        _state = State::Blocked;
        Q_EMIT goalBlocked();
        return TurnOutcome::Blocked;
    }

    // Continue：与 evaluateTurn 的同步路径对称，此处才真正消费一轮迭代。
    // 二次校验上限（evaluateTurn 已查过一次，但异步期间理论上不变；保留以防 setMaxIterations 改动）。
    if (_iteration + 1 >= _maxIterations) {
        _state = State::Idle;
        Q_EMIT maxIterationsReached();
        return TurnOutcome::MaxIterationsReached;
    }
    ++_iteration;
    return TurnOutcome::Continue;
}

QString GoalModeController::buildStartPrompt(const QString& goalTemplate, const QString& projectDir) const
{
    QString tmpl = goalTemplate;
    if (tmpl.isEmpty())
        tmpl = QStringLiteral("## Goal Mode - Autonomous Goal Pursuit\n\nObjective: %1\n\nProject Directory: %2");
    QString prompt = tmpl.arg(_goal, projectDir);
    // 未启用独立评估器时，模板里「完成只能由评估器判定、禁止输出 <goal-complete>」
    // 的约束没有执行主体，自报标记是唯一终止手段 —— 必须显式覆盖，否则循环只能
    // 靠 maxIterations 结束。
    if (!_useExternalEvaluator) {
        prompt += QStringLiteral(
            "\n\n## Self-Report Mode (overrides Stop Conditions above)\n"
            "No independent evaluator is configured for this session, so completion is judged "
            "by your own report. When (and only when) the objective is fully achieved and "
            "verified, output <goal-complete> in your final message so the loop can stop. "
            "Do not output it while meaningful work remains.\n"
            "If you hit an unrecoverable blocker, output <goal-blocked> and explain the reason.\n");
    }
    return prompt + criteriaSection();
}

QString GoalModeController::buildClarifyPrompt(const QString& clarifyTemplate, const QString& projectDir) const
{
    QString tmpl = clarifyTemplate;
    if (tmpl.isEmpty())
        tmpl = QStringLiteral(
            "## Goal Mode - Step 0: Establish Acceptance Criteria\n\n"
            "Objective: %1\n\n"
            "Ask the user (question tool) about anything reading the code cannot answer, then end "
            "this turn with the acceptance criteria wrapped in <goal-criteria>...</goal-criteria>.\n"
            "Each item must be verifiable by a command, a file, or an observable behaviour.\n\n"
            "Project directory: %2\n");
    return tmpl.arg(_goal, projectDir);
}

QString GoalModeController::criteriaSection() const
{
    if (_criteria.isEmpty())
        return QString();
    return QStringLiteral(
        "\n\n## Acceptance Criteria (agreed with the user)\n"
        "Every turn is judged against these. Do not declare the goal done until each item "
        "below is verified with concrete evidence.\n\n%1\n")
        .arg(_criteria);
}

QString GoalModeController::buildContinuePrompt() const
{
    // 评估器反馈段：注入完整评估器输出作为下一轮引导；否则为空。
    QString feedbackSection;
    if (!_lastEvaluatorOutput.isEmpty()) {
        feedbackSection = QStringLiteral(
            "\n\nThe evaluator's analysis of the current progress:\n\n%1\n\n")
            .arg(_lastEvaluatorOutput);
    }

    // 未启用独立评估器：用自报版模板（允许 <goal-complete>），与 buildStartPrompt 的
    // Self-Report Mode 口径一致。资源文件保持「评估器模式」文案，不影响外部评估路径。
    if (!_useExternalEvaluator) {
        static const QString kSelfReportTemplate = QStringLiteral(
            "Please continue pursuing the current goal.\n\n"
            "Goal: %1\n\n"
            "Current progress round: %2 (limit %3).\n"
            "%4"
            "Please focus on the next sub-step: implement -> verify -> fix, then end this turn.\n"
            "When ending this turn, briefly state what you accomplished and present verifiable "
            "evidence (test output / build result / file diff / runtime check).\n"
            "No independent evaluator is configured: when the objective is fully achieved and "
            "verified, output <goal-complete> in your final message so the loop can stop. "
            "Do not output it while meaningful work remains.\n"
            "Only if you hit an unrecoverable blocker (missing dependency / denied permission / "
            "unrecoverable error), output <goal-blocked> and explain the reason.\n");
        return kSelfReportTemplate.arg(_goal, QString::number(_iteration + 1),
                                       QString::number(_maxIterations), feedbackSection)
            + criteriaSection();
    }

    // 英文模板从 qrc 资源加载（prompts/system_goal_continue.txt），
    // 含占位符：%1=goal %2=current round %3=max rounds %4=evaluator feedback section。
    // 资源缺失时用内联兜底，保证功能可用。
    static const QString kTemplate = []() {
        QFile f(QStringLiteral(":/prompts/system_goal_continue.txt"));
        if (f.open(QIODevice::ReadOnly | QIODevice::Text))
            return QString::fromUtf8(f.readAll());
        return QStringLiteral(
            "Please continue pursuing the current goal. It has not been achieved yet, nor is it blocked.\n\n"
            "Goal: %1\n\n"
            "Current progress round: %2 (limit %3).\n"
            "%4"
            "Please focus on the next sub-step: implement -> verify -> fix, then end this turn.\n"
            "When ending this turn, briefly state what you accomplished and present verifiable "
            "evidence (test output / build result / file diff / runtime check).\n"
            "Note: whether the goal is complete is judged solely by an independent evaluator based "
            "on evidence. Do not self-declare completion, and never output <goal-complete>.\n"
            "Only if you hit an unrecoverable blocker (missing dependency / denied permission / "
            "unrecoverable error), output <goal-blocked> and explain the reason.\n");
    }();

    // 多参数 arg：一次性替换 %1..%4，避免链式 arg 重扫已插入文本（目标含 "%2" 时会被二次替换）。
    return kTemplate.arg(_goal, QString::number(_iteration + 1),
                         QString::number(_maxIterations), feedbackSection)
        + criteriaSection();
}

bool GoalModeController::stripGoalMarkers(QString& text)
{
    if (text.isEmpty())
        return false;

    // 匹配标记本身 + 紧邻的前导/尾随空白（含换行），避免遗留孤立空行。
    // 标记可能出现在末尾、行首、行中三种位置；用一个统一正则吃掉两侧空白。
    static const QRegularExpression re(
        QStringLiteral(R"((?:[ \t]*\r?\n)*[ \t]*<goal-(?:complete|blocked)>[ \t]*(?:\r?\n)?)"));
    // 验收标准整块：已由 applyCriteria 存进控制器并注入后续每轮，聊天流里留着只是噪音。
    static const QRegularExpression reCriteria(
        QStringLiteral(R"((?:[ \t]*\r?\n)*[ \t]*<goal-criteria>[\s\S]*?</goal-criteria>[ \t]*(?:\r?\n)?)"),
        QRegularExpression::CaseInsensitiveOption);

    if (!text.contains(QStringLiteral("<goal-complete>"))
        && !text.contains(QStringLiteral("<goal-blocked>"))
        && !text.contains(QStringLiteral("<goal-criteria>"), Qt::CaseInsensitive))
        return false;

    QString original = text;
    text.replace(re, QString());
    text.replace(reCriteria, QString());
    // 收尾：去掉末尾多余空白行
    while (text.endsWith(QLatin1Char('\n')) || text.endsWith(QLatin1Char(' '))
           || text.endsWith(QLatin1Char('\t')) || text.endsWith(QLatin1Char('\r'))) {
        text.chop(1);
    }
    return text != original;
}
