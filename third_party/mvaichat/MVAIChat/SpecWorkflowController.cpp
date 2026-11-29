#include "SpecWorkflowController.h"
#include "AIChatManager.h"
#include "AgentRegistry.h"
#include <QJsonObject>
#include <QRegularExpression>

SpecWorkflowController::SpecWorkflowController(AIChatManager* mgr, AgentRegistry* registry,
                                                QObject* parent)
    : QObject(parent), _chatManager(mgr), _agentRegistry(registry)
{
}

void SpecWorkflowController::start(const QString& input, const QString& projectDir)
{
    _specInput = input;
    _projectDir = projectDir;
    _specDir.clear();
    _specStep = 1;
    _specStepApproved = false;

    QString prompt = buildStepPrompt(1, input);
    Q_EMIT stepStarted(1, prompt, input);
}

void SpecWorkflowController::handleSubagentResult(const QString& agentName, const QString& result,
                                                   const QString& errorStr, const QJsonArray& displayHistory)
{
    // 仅在 Step 1 且 spec-writer 成功时提取目录；Step 2~4 若 _specDir 仍为空也尝试回退提取
    if (!errorStr.isEmpty())
        return;
    if (_specStep != 1 && !_specDir.isEmpty())
        return;
    if (_specStep == 1 && agentName != QStringLiteral("spec-writer"))
        return;

    // Extract the created directory path from output
    // Supports Unix (/path/spec_xxx) and Windows (D:/path/spec_xxx or D:\path\spec_xxx) path formats
    // Also handles path followed by quotes, closing brackets, etc.
    static QRegularExpression re(QStringLiteral(
        R"(([A-Za-z]:)?[/\\][^\s"'`<>|)}\]]*[/\\]spec_[^/\s\\"'`<>|)}\]]*)"));
    auto match = re.match(result);
    if (!match.hasMatch()) {
        for (int hi = displayHistory.size() - 1; hi >= 0 && !match.hasMatch(); --hi) {
            auto hMsg = displayHistory[hi].toObject();
            if (hMsg[QStringLiteral("role")].toString() == QStringLiteral("tool")) {
                match = re.match(hMsg[QStringLiteral("content")].toString());
            }
        }
    }
    if (match.hasMatch()) {
        _specDir = match.captured(0);
    }
}

void SpecWorkflowController::handleApproval(const QString& answer)
{
    if (!isActive() || _specStepApproved)
        return;

    QString lower = answer.toLower().trimmed();
    if (lower.isEmpty()) {
        // 空回答不处理，等待用户明确指令
        return;
    } else if (lower.contains(QStringLiteral("满意")) ||
               lower.contains(QStringLiteral("satisfied")) ||
               lower.contains(QStringLiteral("ok")) ||
               lower == QStringLiteral("yes") ||
               lower.contains(QStringLiteral("进入下一")) ||
               lower.contains(QStringLiteral("next"))) {
        // 批准 → 进入下一步
        advanceStep();
    } else if (lower.contains(QStringLiteral("修改")) ||
               lower.contains(QStringLiteral("revise")) ||
               lower.contains(QStringLiteral("change")) ||
               lower == QStringLiteral("no")) {
        // Revision requested → re-execute current step
        reviseStep(answer);
    }
    // 其他回答不自动推进，等待用户给出明确指令
}

void SpecWorkflowController::reset()
{
    _specStep = 0;
    _specInput.clear();
    _projectDir.clear();
    _specDir.clear();
    _specStepApproved = false;
}

// ── private ──

void SpecWorkflowController::advanceStep()
{
    if (_specStep < 4) {
        _specStep++;
        _specStepApproved = false;

        QString prompt = buildStepPrompt(_specStep, _specInput);
        Q_EMIT stepStarted(_specStep, prompt, _specInput);
    } else {
        // Step 4 completed, workflow finished
        // Emit signal first so downstream can read _specDir etc., then clear state
        _specStep = 0;
        _specStepApproved = false;
        Q_EMIT workflowCompleted();
        _specInput.clear();
        _projectDir.clear();
        _specDir.clear();
    }
}

void SpecWorkflowController::reviseStep(const QString& revision)
{
    _specStepApproved = false;

    QString prompt = buildStepPrompt(_specStep, revision);
    Q_EMIT stepStarted(_specStep, prompt, revision);
}

QString SpecWorkflowController::buildStepPrompt(int step, const QString& input) const
{
    if (!_agentRegistry)
        return QString();

    QString specDirInfo = _specDir.isEmpty()
        ? tr("(Not yet determined, will be recorded after step 1)")
        : _specDir;

    QString prompt;
    if (step == 1) {
        prompt = _agentRegistry->systemSpecStep(1).arg(input, _projectDir);
    } else if (step == 2) {
        prompt = _agentRegistry->systemSpecStep(2).arg(specDirInfo,
                    specDirInfo + QStringLiteral("/design.md"));
    } else if (step == 3) {
        prompt = _agentRegistry->systemSpecStep(3).arg(specDirInfo,
                    specDirInfo + QStringLiteral("/tasks.md"));
    } else if (step == 4) {
        prompt = _agentRegistry->systemSpecStep(4).arg(specDirInfo);
    }

    if (!prompt.isEmpty()) {
        prompt += QStringLiteral("\nAll file operations must use absolute paths. Project directory: %1").arg(_projectDir);
    }
    return prompt;
}
