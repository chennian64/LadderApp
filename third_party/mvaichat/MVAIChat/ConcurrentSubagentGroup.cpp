#include "ConcurrentSubagentGroup.h"
#include "SubagentSession.h"
#include "AIChatDialog.h"
#include "ChatSession.h"
#include "AIConfigManager.h"
#include "AIChatHelper.h"
#include "AgentDef.h"
#include "AIProvider.h"
#include "BackgroundTaskWatcher.h"
#include "FileToolEngine.h"
#include "NotificationHub.h"
#include "TodoListModel.h"
#include <QDateTime>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSet>
#include <QTimer>

ConcurrentSubagentGroup::ConcurrentSubagentGroup(QObject* parent)
    : QObject(parent)
{
    _timeoutTimer = new QTimer(this);
    _timeoutTimer->setInterval(1000);
    connect(_timeoutTimer, &QTimer::timeout, this, &ConcurrentSubagentGroup::onSubagentTimeout);
}

ConcurrentSubagentGroup::~ConcurrentSubagentGroup()
{
    cancelAll();
}

void ConcurrentSubagentGroup::launchAll(const QList<ToolCallRequest>& taskRequests,
                                         const SubagentLaunchContext& launchCtx,
                                         QSharedPointer<QAtomicInt> cancelFlag)
{
    // BUG-A1 修复：旧批次子代理可能仍存活（重入场景），先 abort+清理再重置状态。
    // 必须先清空 maps：abort() 可能同步发射 finished -> onSubagentSessionFinished
    // 查 _sessionToOriginalIndex，若仍能找到 origIndex 会将旧结果加入新轮次 collector ->
    // 过早触发 allToolCallsCompleted。清空后 handler 找不到 origIndex 直接返回。
    const auto oldSessions = _sessions;
    _sessions.clear();
    _sessionToOriginalIndex.clear();
    _sessionToToolCallId.clear();
    _sessionKeyToAgentName.clear();
    _sessionKeyToDisplayHistory.clear();
    _sessionKeyToPersonas.clear();
    _context.pendingSubagentCount = 0;
    _context.launchTimestamps.clear();
    _queuedRequests.clear();
    for (auto& ptr : oldSessions) {
        if (ptr) {
            if (_launchCtx.todoModel)
                _launchCtx.todoModel->clearForOwner(ptr->ownerKey());
            ptr->abort();
            ptr->deleteLater();
        }
    }
    _cancelFlag = cancelFlag;
    _completedCount = 0;
    _context.maxConcurrentSubagents = qMax(1, launchCtx.maxConcurrentSubagents);
    _context.subagentTimeoutMs = 1800000;
    _launchCtx = launchCtx;
    _usedPersonaNames.clear();

    // 异步子代理（run_in_background / 全局 autoBackgroundEnabled）不占本批次的并发槽位：
    // 立刻启动并回 async_launched，完成时走通知 + 唤醒父代理（ZCode port.start 语义）。
    QList<ToolCallRequest> syncRequests;
    for (const ToolCallRequest& req : taskRequests) {
        if (launchCtx.autoBackgroundEnabled
            || req.args.value(QStringLiteral("run_in_background")).toBool())
            launchOne(req, launchCtx);
        else
            syncRequests.append(req);
    }
    _totalRequested = syncRequests.size();

    int launchCount = qMin(syncRequests.size(), _context.maxConcurrentSubagents);
    for (int i = 0; i < launchCount; ++i) {
        launchOne(syncRequests[i], launchCtx);
    }

    for (int i = launchCount; i < syncRequests.size(); ++i) {
        _queuedRequests.enqueue(syncRequests[i]);
    }

    if (_context.pendingSubagentCount > 0) {
        _timeoutTimer->start();
    } else if (_totalRequested == 0) {
        Q_EMIT allSubagentsCompleted();
    }
}

void ConcurrentSubagentGroup::setMaxConcurrent(int n)
{
    const int limit = qMax(1, n);
    if (limit == _context.maxConcurrentSubagents)
        return;
    _context.maxConcurrentSubagents = limit;

    // 调高：立刻补位排队任务；调低：不打断在跑的会话，只等它们自然完成后按新上限补队。
    while (_context.pendingSubagentCount < limit && !_queuedRequests.isEmpty())
        launchOne(_queuedRequests.dequeue(), _launchCtx);

    if (_context.pendingSubagentCount > 0 && !_timeoutTimer->isActive())
        _timeoutTimer->start();
}

void ConcurrentSubagentGroup::launchOne(const ToolCallRequest& req, const SubagentLaunchContext& launchCtx)
{
    if (_cancelFlag && _cancelFlag->loadRelaxed()) {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.error = QStringLiteral("CANCELLED");
        _completedCount++;
        Q_EMIT subagentFinished(req.originalIndex, result);
        return;
    }

    auto argsObj = req.args;
    QString subAgentName = argsObj[QStringLiteral("agent")].toString();
    QString subPrompt = argsObj[QStringLiteral("prompt")].toString();
    // 单个任务可指定模型（模型显示名），让同一批任务按任务分工选模型；空则用子代理定义。
    const QString taskModel = argsObj[QStringLiteral("model")].toString().trimmed();

    const AgentDef* subDef = nullptr;
    for (const auto& a : launchCtx.agents) {
        if (a.name == subAgentName && a.role == QStringLiteral("subagent")) {
            subDef = &a;
            break;
        }
    }

    if (!subDef) {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.error = QString(QStringLiteral("Unknown subagent: %1")).arg(subAgentName);
        _completedCount++;
        Q_EMIT subagentFinished(req.originalIndex, result);
        return;
    }

    if (!subDef->parentAgents.contains(launchCtx.currentAgent)) {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.error = QString(QStringLiteral("Agent %1 cannot call subagent %2"))
            .arg(launchCtx.currentAgent, subAgentName);
        _completedCount++;
        Q_EMIT subagentFinished(req.originalIndex, result);
        return;
    }

    // 工具过滤与模型解析都按"本任务实际使用的模型"来判定，
    // 否则 task 级模型覆盖后仍会沿用子代理定义里的多模态能力判断。
    AgentDef effectiveSub = *subDef;
    if (!taskModel.isEmpty())
        effectiveSub.modelName = taskModel;

    QJsonArray filteredTools;
    if (launchCtx.filterToolsFn) {
        const AgentDef* primaryDef = nullptr;
        for (const auto& a : launchCtx.agents) {
            if (a.name == launchCtx.currentAgent && a.role == QStringLiteral("primary")) {
                primaryDef = &a;
                break;
            }
        }
        filteredTools = launchCtx.filterToolsFn(effectiveSub, primaryDef ? *primaryDef : AgentDef());
    }

    QString agentModel = launchCtx.model, agentUrl = launchCtx.apiUrl, agentKey = launchCtx.apiKey;
    QString agentType; // model API type: "anthropic" or empty (=openai)
    // 初始窗口跟随主代理已解析值（launchCtx 随 buildSubagentLaunchContext 下发），
    // 与 @mention 直启路径 launchSubagentDirectly 同口径；条目解析失败时保持跟随，
    // 而不是落 128K 假窗。二级地板用 resolveModelLimits 同款默认（200k/32k），
    // launchCtx 未携带时也不会算出 99000 这类错误触发线。
    int agentCtxLimit = launchCtx.contextLimit > 0
                            ? launchCtx.contextLimit : AIConfigManager::kDefaultContextLimit;
    int agentOutLimit = launchCtx.outputLimit > 0
                            ? launchCtx.outputLimit : AIConfigManager::kDefaultOutputLimit;
    QJsonObject agentEntry;   // 子代理实际使用的模型条目（自定义请求头按它解析）
    if (!effectiveSub.modelName.isEmpty()) {
        const QJsonObject mo = AIConfigManager::findModelByName(launchCtx.models, effectiveSub.modelName);
        if (!mo.isEmpty()) {
            agentEntry = mo;
            agentModel = mo[QStringLiteral("model")].toString();
            agentUrl = mo[QStringLiteral("url")].toString();
            agentKey = mo[QStringLiteral("key")].toString();
            agentType = mo[QStringLiteral("type")].toString();
            AIChatDialog::resolveModelLimits(mo, launchCtx.catalogModels, agentCtxLimit, agentOutLimit);
        } else {
            // 不静默回退：条目被改名/删除时错误必须指向真正的模型，否则
            // 「配置里的模型不存在」会被误报成「模型不支持」(400 Unsupported model)
            qWarning().noquote() << QStringLiteral("[SubagentGroup] 子代理 %1 指定的模型条目「%2」不在模型列表中，已回退主模型「%3」")
                                        .arg(subAgentName, effectiveSub.modelName, agentModel);
        }
    } else {
        bool matched = false;
        for (const auto& mv : launchCtx.models) {
            auto mo = mv.toObject();
            if (mo[QStringLiteral("model")].toString() == agentModel) {
                agentEntry = mo;
                AIChatDialog::resolveModelLimits(mo, launchCtx.catalogModels, agentCtxLimit, agentOutLimit);
                matched = true;
                break;
            }
        }
        // 与上面按名称查找的分支同一口径：匹配不上必须留痕，否则「窗口兜底成
        // 主代理值」这件事无从排查（阈值日志只能看到结果看不到原因）
        if (!matched)
            qWarning().noquote() << QStringLiteral("[SubagentGroup] 子代理 %1 按模型 ID「%2」未在模型列表中找到条目，窗口沿用主代理解析值")
                                        .arg(subAgentName, agentModel);
    }

    // 模型条目自定义请求头（设置页「请求头」）：按子代理实际使用的条目取，
    // 与主代理同源；{session} 用发起会话的令牌——同一对话的父/子请求共用一个
    // 会话 ID，上游才会把这一批请求调度到同一块 GPU 复用 KV 缓存
    const QJsonObject customHeaders = agentEntry.isEmpty()
        ? AIChatHelper::modelCustomHeaders(launchCtx.models, agentModel, launchCtx.sessionToken)
        : AIChatHelper::substituteSessionToken(
              agentEntry.value(QStringLiteral("headers")).toObject(), launchCtx.sessionToken);

    // 「上下文 Max = 默认」档：覆盖上面按模型/目录解析出的限制
    AIChatDialog::applyContextMax(subDef->contextMax, agentCtxLimit, agentOutLimit);

    // Select the correct provider for the subagent based on its model type.
    // Subagents should use their own provider, independent of the main agent.
    AIProvider* agentProvider = launchCtx.provider;
    if (agentType == QStringLiteral("anthropic") && launchCtx.anthropicProvider) {
        agentProvider = launchCtx.anthropicProvider;
    } else if (agentType == QStringLiteral("openai-responses") && launchCtx.openaiResponsesProvider) {
        agentProvider = launchCtx.openaiResponsesProvider;
    } else if (agentType.isEmpty() || agentType == QStringLiteral("openai")) {
        if (launchCtx.openaiProvider)
            agentProvider = launchCtx.openaiProvider;
    }

    QString subThinkingMode = subDef->thinkingMode.isEmpty() ? launchCtx.thinkingMode : subDef->thinkingMode;

    // ── 拟人化：按身份过滤 persona 池（agents 为空 = 通用，任意身份可用），随机分配 ──
    // 同一批 launch 内尽量不重复
    QString personaName, personaAvatar;
    const QJsonArray personas = launchCtx.personas;
    if (!personas.isEmpty()) {
        QJsonArray candidates;
        for (const auto& pv : personas) {
            const QJsonObject p = pv.toObject();
            const QJsonArray boundList = p.value(QStringLiteral("agents")).toArray();
            bool match = boundList.isEmpty();   // 空/缺失 = 通用
            for (const auto& bv : boundList) {
                if (bv.toString() == subAgentName) { match = true; break; }
            }
            if (match)
                candidates.append(p);
        }
        // ponytail: 简单随机+去重；池子小于并发数时允许重复（没有更优解，去重是启发式）
        if (!candidates.isEmpty()) {
            for (int tries = 0; tries < candidates.size(); ++tries) {
                int idx = QRandomGenerator::global()->bounded(candidates.size());
                const QJsonObject p = candidates.at(idx).toObject();
                const QString candidate = p.value(QStringLiteral("name")).toString();
                if (candidate.isEmpty() || _usedPersonaNames.contains(candidate))
                    continue;
                personaName = candidate;
                personaAvatar = p.value(QStringLiteral("avatar")).toString();
                _usedPersonaNames.append(candidate);
                break;
            }
            // 全部候选已用过：退化为随机选一个（允许重复）
            if (personaName.isEmpty()) {
                int idx = QRandomGenerator::global()->bounded(candidates.size());
                const QJsonObject p = candidates.at(idx).toObject();
                personaName = p.value(QStringLiteral("name")).toString();
                personaAvatar = p.value(QStringLiteral("avatar")).toString();
            }
        }
    }

    auto* session = new SubagentSession(
        subAgentName, *subDef, subPrompt, filteredTools,
        agentProvider, launchCtx.anthropicProvider, launchCtx.fileToolEngine, launchCtx.todoModel,
        launchCtx.nodeToolEngine,
        agentModel, agentUrl, agentKey,
        subThinkingMode,
        agentCtxLimit, agentOutLimit,
        this,
        launchCtx.fileChangeTracker,
        launchCtx.fileSnapshots,
        launchCtx.historyIndex,
        // ── 沙盒权限配置 ──
        launchCtx.sandboxConfig,
        launchCtx.permissionEngine,
        launchCtx.autoAllowAll,
        launchCtx.projectDir,
        launchCtx.remoteFs,
        personaName, personaAvatar);
    // 后台任务归属：并发子代理跑 `bash background` 时日志挂到发起会话名下
    if (!launchCtx.sessionId.isEmpty())
        session->setHostSessionId(launchCtx.sessionId);
    // Per-agent runtime parameters (settings page → 子代理参数). 0 = no limit for both;
    // same policy as the single-subagent path in AIChatDialog::launchSubagentDirectly.
    session->setMaxToolCalls(AIChatHelper::subagentMaxToolCalls(subAgentName));
    session->setTimeoutMs(AIChatHelper::subagentTimeoutMinutes(subAgentName) * 60 * 1000);
    // 模型条目自定义请求头（网关要求的头缺失时子代理请求会被直接拒绝）
    session->setCustomHeaders(customHeaders);
    // 修复 BUG-19：透传主代理 autoAllowAll 动态查询（为空时 SubagentSession 回退静态拷贝）
    session->setAutoAllowAllQuery(_autoAllowAllQuery);
    session->setModelVisionQuery(_modelVisionQuery);
    // 首字等待看门狗：与主代理共用同一配置（超时未收到首个 token 时后台重发）
    session->setFirstTokenTimeoutMs(launchCtx.firstTokenTimeoutMs);
    // 上下文压缩策略：与主代理同一张预算表（ZCode 对齐：子代理是完整 AgentRuntime，
    // auto 压缩照跑，只有 manual /compact 没有入口）
    session->setCompactionPolicy(launchCtx.compactionAuto, launchCtx.compactionPercent,
                                 launchCtx.compactionReserved);
    session->setMicrocompactEnabled(launchCtx.microcompact);
    // 工具结果回显上限：与主代理同一配置项（默认 2000，对齐 ZCode 落盘预览）
    session->setToolResultMaxChars(launchCtx.toolResultMaxChars);

    // agentId：随 task 结果回给父代理，send_message 用它续聊（ZCode agentId 语义）。
    const QString agentId = makeAgentId();
    // 全局开关打开时所有 task 一律后台跑：父代理立刻拿到 agentId，结果等通知。
    const bool background = launchCtx.autoBackgroundEnabled
        || req.args.value(QStringLiteral("run_in_background")).toBool();
    _agents.insert(agentId, QPointer<SubagentSession>(session));
    _sessionToAgentId.insert(session, agentId);
    if (background)
        session->setProperty("mv_notifyOnFinish", true);
    // 异步/续聊完成 → 通知中心 + 隐藏回执；同步批次由 onSubagentSessionFinished 收口。
    connect(session, &SubagentSession::finished, this,
            [this, session](const QString& result, const QString& status) {
                if (!session->property("mv_notifyOnFinish").toBool()) return;
                deliverAgentCompletion(session, result, status);
            });

    if (!background) {
        _sessions.append(QPointer<SubagentSession>(session));
        _sessionToOriginalIndex[session] = req.originalIndex;
        _sessionToToolCallId[session] = req.toolCallId;
        _context.pendingSubagentCount++;
        _context.launchTimestamps[req.originalIndex] = QDateTime::currentMSecsSinceEpoch();

        connect(session, &SubagentSession::finished,
                this, &ConcurrentSubagentGroup::onSubagentSessionFinished);
    }

    quintptr sessionKey = reinterpret_cast<quintptr>(session);
    _sessionKeyToAgentName[sessionKey] = subAgentName;
    _sessionKeyToPersonas[sessionKey] = QJsonObject{{QStringLiteral("name"), personaName},
                                                    {QStringLiteral("avatar"), personaAvatar}};
    connect(session, &SubagentSession::historyUpdated,
            this, [this, session, sessionKey, subAgentName, personaName, personaAvatar](const QJsonArray& history){
                _sessionKeyToDisplayHistory[sessionKey] = history;
                // Reset timeout on activity so actively streaming subagents aren't killed
                int idx = _sessionToOriginalIndex.value(session, -1);
                if (idx >= 0)
                    _context.launchTimestamps[idx] = QDateTime::currentMSecsSinceEpoch();
                Q_EMIT subagentHistoryUpdated(sessionKey, subAgentName, history, session->ownerKey(), personaName, personaAvatar);
            });
    // ── 子代理权限请求转发 ──
    connect(session, &SubagentSession::permissionRequired,
            this, &ConcurrentSubagentGroup::permissionRequired);
    // ── 子代理 question 请求转发 ──
    connect(session, &SubagentSession::questionRequired,
            this, &ConcurrentSubagentGroup::questionRequired);

    session->setUsageTracker(_launchCtx.usageTracker);
    if (background) {
        // 先回 tool result 再起流：start() 若同步失败会立刻发 finished，
        // 通知必须排在 async_launched 之后，父回合才不会先看到回执。
        ToolCallResult launched;
        launched.toolCallId = req.toolCallId;
        launched.originalIndex = req.originalIndex;
        launched.subagentName = subAgentName;
        launched.result = QStringLiteral(
            "Async agent launched successfully.\nagentId: %1\nagent: %2\n"
            "The agent is working in the background. You will be notified when it completes. "
            "You know nothing about its results until that notification arrives — do not report, "
            "assume, or predict them; continue other work or respond to the user in the meantime.")
            .arg(agentId, subAgentName);
        Q_EMIT subagentFinished(req.originalIndex, launched);
    }
    session->start();
}

void ConcurrentSubagentGroup::onSubagentSessionFinished(const QString& result, const QString& status)
{
    auto* session = qobject_cast<SubagentSession*>(sender());
    if (!session) return;

    // 释放子代理的权限等待（如果正在弹窗等待中）
    session->answerPermission(QString(), false, false);

    int origIndex = _sessionToOriginalIndex.value(session, -1);
    if (origIndex < 0) return;

    // Extract all needed data into locals before any emit that could delete this
    quintptr sessionKey = reinterpret_cast<quintptr>(session);
    QString agentName = _sessionKeyToAgentName.take(sessionKey);
    QJsonArray displayHistory = _sessionKeyToDisplayHistory.take(sessionKey);
    QString origToolCallId = _sessionToToolCallId.take(session);

    // 子代理正常结束 → 留下它已完成的 todos（收尾清单，前端 SubagentBlock / 汇总面板里
    // 给用户回看），只丢弃它没做完的：那些不会再有人接着做，留着只会显示成"一直在进行"。
    if (_launchCtx.todoModel) {
        _launchCtx.todoModel->clearForOwner(session->ownerKey(), /*keepTerminal=*/true);
    }

    // Update state before any emit
    _context.pendingSubagentCount--;
    _completedCount++;
    _context.launchTimestamps.remove(origIndex);
    _sessionToOriginalIndex.remove(session);
    _sessions.removeIf([session](const QPointer<SubagentSession>& ptr) {
        return ptr.isNull() || ptr.data() == session;
    });

    // 保留会话供 send_message 按 agentId 续聊（ZCode 本地 agent 同样保留到会话结束），
    // 只淘汰最老的已完成会话，避免长对话里无限累积上下文。
    _agentOrder.append(_sessionToAgentId.value(session));
    pruneAgents();

    // Launch next queued request if capacity available (may emit subagentFinished synchronously)
    if (!_queuedRequests.isEmpty() && _context.pendingSubagentCount < _context.maxConcurrentSubagents) {
        ToolCallRequest next = _queuedRequests.dequeue();
        launchOne(next, _launchCtx);
    }

    // Build result struct
    ToolCallResult toolResult;
    toolResult.toolCallId = origToolCallId;
    toolResult.originalIndex = origIndex;
    if (status == QStringLiteral("completed")) {
        toolResult.result = result;
        // 父代理拿到 agentId 才能用 send_message 续聊（ZCode Agent 输出同款）。
        const QString agentId = _sessionToAgentId.value(session);
        if (!agentId.isEmpty()) {
            toolResult.result += QStringLiteral(
                "\n\nagentId: %1 (use send_message with to='%1' to continue this agent)")
                .arg(agentId);
        }
    } else {
        toolResult.error = result;
    }
    toolResult.subagentName = agentName;
    toolResult.subagentDisplayHistory = displayHistory;
    toolResult.subagentSessionKey = sessionKey;

    // Emit and guard against synchronous deletion (slot connected to subagentFinished)
    QPointer<ConcurrentSubagentGroup> guard(this);
    Q_EMIT subagentFinished(origIndex, toolResult);
    if (!guard) return;

    if (_context.pendingSubagentCount <= 0 && _queuedRequests.isEmpty()) {
        _timeoutTimer->stop();
        Q_EMIT allSubagentsCompleted();
    }
}

void ConcurrentSubagentGroup::deliverAgentCompletion(SubagentSession* session,
                                                     const QString& result, const QString& status)
{
    if (!session) return;
    const QString agentId = _sessionToAgentId.value(session);
    const QString agentName = session->agentName();
    const bool ok = status == QLatin1String("completed");
    const QString preview = result.simplified().left(300);

    // 用户侧：通知中心（应用在前台时托盘不弹，回看入口是「通知」）。
    QString body = ok ? tr("%1 finished.").arg(agentName)
                      : tr("%1 failed: %2").arg(agentName, preview);
    if (ok && !preview.isEmpty()) body += QStringLiteral("\n") + preview;
    const QString target = _launchCtx.hostSession ? _launchCtx.hostSession->chatFile() : QString();
    // 空 key = 不限流：同一 agentId 可以续聊多次，每次完成都是一条独立通知。
    NotificationHub::self()->deliver(
        QString(), ok ? tr("Subagent finished: %1").arg(agentName)
                      : tr("Subagent failed: %1").arg(agentName),
        body, target);

    // 模型侧：写隐藏回执，空闲时续跑（与 bash 后台任务同一条管线）。
    ChatSession* host = _launchCtx.hostSession.data();
    if (!host) return;
    QString report = result;
    if (report.size() > 8000)
        report = report.left(8000)
            + QStringLiteral("\n…（输出已截断，可用 send_message 让该子代理给出更详细的结果）");
    const QString text = QStringLiteral(
        "[后台子代理完成]\nagentId: %1\n子代理: %2\n状态: %3\n结果:\n%4\n"
        "需要继续这个子代理可调用 send_message（to=%1）；"
        "请根据结果继续未完成的工作，不要只复述这条通知。")
        .arg(agentId, agentName, status, report);
    // 与 bash 后台任务同一条投递管线：会话忙时入队，工具边界/空闲时补投。
    BackgroundTaskWatcher::self()->enqueueNotice(
        host, text, tr("%1 finished.").arg(agentName));

    // 前端卡片：父回合早在启动时就结束了，收尾时不能标完成（会停掉刷新），
    // 只有这里真正跑完才通知一次。
    Q_EMIT subagentDisplayFinished(reinterpret_cast<quintptr>(session), result);
}

bool ConcurrentSubagentGroup::sendMessage(const QString& agentId, const QString& message,
                                          QString* error, bool* queued)
{
    if (queued) *queued = false;
    auto it = _agents.find(agentId);
    if (it == _agents.end() || it->isNull()) {
        if (error) *error = tr("Unknown agentId: %1").arg(agentId);
        return false;
    }
    SubagentSession* session = it->data();
    if (message.trimmed().isEmpty()) {
        if (error) *error = tr("message is empty");
        return false;
    }
    if (session->status() == QLatin1String("running")) {
        // 运行中：排队。投递时机在 SubagentSession::finalizeAsyncToolExecution ——
        // 当前工具批收口后立刻注入，下一轮模型请求就能响应，不等整轮结束（steer 语义）。
        session->queuePrompt(message);
        if (queued) *queued = true;
        return true;
    }
    // 续聊同样在后台跑：完成时走通知 + 唤醒父代理。
    session->setProperty("mv_notifyOnFinish", true);
    session->resumeWithPrompt(message);
    return true;
}

bool ConcurrentSubagentGroup::isSubagentRunning(quintptr sessionKey) const
{
    if (sessionKey == 0) return false;
    for (auto it = _agents.constBegin(); it != _agents.constEnd(); ++it) {
        if (it.value().isNull()) continue;
        if (reinterpret_cast<quintptr>(it.value().data()) != sessionKey) continue;
        return it.value()->status() == QLatin1String("running");
    }
    return false;
}

QString ConcurrentSubagentGroup::makeAgentId()
{
    return QStringLiteral("agent_%1_%2")
        .arg(QDateTime::currentMSecsSinceEpoch())
        .arg(++_agentSeq);
}

void ConcurrentSubagentGroup::pruneAgents()
{
    constexpr int kMaxRetainedAgents = 24;
    while (_agentOrder.size() > kMaxRetainedAgents) {
        int victim = -1;
        for (int i = 0; i < _agentOrder.size(); ++i) {
            const auto it = _agents.constFind(_agentOrder.at(i));
            if (it == _agents.constEnd() || it->isNull()
                || it->data()->status() != QLatin1String("running")) {
                victim = i;
                break;
            }
        }
        if (victim < 0) return;   // 全在跑：保留，等下次完成再清
        const QString id = _agentOrder.takeAt(victim);
        auto it = _agents.find(id);
        if (it != _agents.end()) {
            if (!it->isNull()) {
                SubagentSession* session = it->data();
                _sessionToAgentId.remove(session);
                // 同步收口用 take() 清这几张表；异步子代理没有收口，在这里补。
                const quintptr key = reinterpret_cast<quintptr>(session);
                _sessionKeyToAgentName.remove(key);
                _sessionKeyToDisplayHistory.remove(key);
                _sessionKeyToPersonas.remove(key);
                session->deleteLater();
            }
            _agents.erase(it);
        }
    }
}

void ConcurrentSubagentGroup::onSubagentTimeout()
{
    qint64 now = QDateTime::currentMSecsSinceEpoch();
    QList<int> timedOutIndices;
    QList<SubagentSession*> timedOutSessions;

    // Phase 1: collect timed out indices (read-only state access)
    for (auto it = _context.launchTimestamps.constBegin(); it != _context.launchTimestamps.constEnd(); ++it) {
        // general 子代理不设组级超时(无限长),跳过
        bool isGeneral = false;
        for (auto sit = _sessionToOriginalIndex.constBegin(); sit != _sessionToOriginalIndex.constEnd(); ++sit) {
            if (sit.value() == it.key() && sit.key()) {
                isGeneral = (sit.key()->agentName() == QLatin1String("general"));
                break;
            }
        }
        if (isGeneral)
            continue;
        if (now - it.value() > _context.subagentTimeoutMs) {
            timedOutIndices.append(it.key());
        }
    }

    // Phase 2: update state, find associated sessions, and clean up before any emit
    for (int idx : timedOutIndices) {
        _context.pendingSubagentCount--;
        _completedCount++;
        _context.launchTimestamps.remove(idx);

        for (auto sit = _sessionToOriginalIndex.begin(); sit != _sessionToOriginalIndex.end(); ++sit) {
            if (sit.value() == idx) {
                timedOutSessions.append(sit.key());
                break;
            }
        }
    }

    for (auto* session : timedOutSessions) {
        _sessionToOriginalIndex.remove(session);
        quintptr timedOutKey = reinterpret_cast<quintptr>(session);
        _sessionKeyToAgentName.remove(timedOutKey);
        _sessionKeyToDisplayHistory.remove(timedOutKey);
        if (_launchCtx.todoModel) {
            _launchCtx.todoModel->clearForOwner(session->ownerKey());
        }
        for (auto& ptr : _sessions) {
            if (ptr.data() == session) {
                ptr->abort(QStringLiteral("Subagent timed out"));
                ptr->deleteLater();
                ptr = nullptr;
                break;
            }
        }
    }

    // Phase 3: emit error signals with guard against synchronous deletion
    for (int idx : timedOutIndices) {
        QString error = QStringLiteral("Subagent timed out after %1ms").arg(_context.subagentTimeoutMs);
        QPointer<ConcurrentSubagentGroup> guard(this);
        Q_EMIT subagentError(idx, error);
        if (!guard) return;
    }

    // Phase 4: check if all completed
    if (_context.pendingSubagentCount <= 0 && _queuedRequests.isEmpty()) {
        _timeoutTimer->stop();
        QPointer<ConcurrentSubagentGroup> guard(this);
        Q_EMIT allSubagentsCompleted();
        if (!guard) return;
    }
}

void ConcurrentSubagentGroup::cancelAll()
{
    _timeoutTimer->stop();
    // 收集两边的唯一会话（同步批次 + 保留的异步/可续聊会话）。
    QSet<SubagentSession*> all;
    for (const auto& ptr : _sessions)
        if (ptr) all.insert(ptr.data());
    for (const auto& ptr : _agents)
        if (!ptr.isNull()) all.insert(ptr.data());

    // 先摘账再 abort：abort() 会同步发 finished，此时不应再触发批次收口或完成通知。
    _sessionToOriginalIndex.clear();
    _sessionToToolCallId.clear();  // BUG-29 修复：遗漏清理导致旧 session 指针残留
    _agents.clear();
    _sessionToAgentId.clear();
    _agentOrder.clear();

    for (SubagentSession* session : all) {
        // 已终态的会话（_agents 保留供 send_message 续聊）只是"路过"这里：它早就收过尾了，
        // 不需要再中止，也不能重发卡片 —— 否则聊天末尾会多出第二张卡（内容是 abort 的
        // 中止原因），看起来像用户取消了这次子代理；同理跳过 clearForOwner，那会把子代理
        // 已完成的 todos 清单删掉（onSubagentSessionFinished 特意保留它们供回看）。
        if (session->status() == QStringLiteral("running")) {
            const quintptr key = reinterpret_cast<quintptr>(session);
            session->setProperty("mv_notifyOnFinish", false);
            if (_launchCtx.todoModel) {
                _launchCtx.todoModel->clearForOwner(session->ownerKey());
            }
            session->abort();
            // 卡片终态兜底：abort 同步发 finished，但账已摘（onSubagentSessionFinished
            // 早退、deliverAgentCompletion 被 notify=false 拦下），前端卡片收不到任何
            // finished 就会永远转圈（"切换/停止后子代理卡片卡死"的另一半）。
            Q_EMIT subagentDisplayFinished(key, session->result());
        }
        session->deleteLater();
    }
    _sessions.clear();
    _queuedRequests.clear();
    _context.pendingSubagentCount = 0;
    _sessionKeyToAgentName.clear();
    _sessionKeyToDisplayHistory.clear();
}

int ConcurrentSubagentGroup::cancelForSwitch()
{
    // 同步批次挂在父回合的工具循环上，父回合被切换打断 → 一并收掉。
    // 顺序同 cancelAll：先摘账再 abort，避免 finished 同步触发批次收口。
    QList<SubagentSession*> syncSessions;
    for (const auto& ptr : _sessions)
        if (ptr) syncSessions.append(ptr.data());
    _sessionToOriginalIndex.clear();
    _sessionToToolCallId.clear();  // BUG-29 修复：遗漏清理导致旧 session 指针残留
    _sessions.clear();
    _queuedRequests.clear();
    _context.pendingSubagentCount = 0;
    for (SubagentSession* session : syncSessions) {
        const quintptr key = reinterpret_cast<quintptr>(session);
        // 同步会话同样登记在 _agents/_sessionToAgentId（launchOne 对所有 task 统一
        // 登记）：这里被杀，条目必须摘掉，否则留下悬垂指针键
        const QString agentId = _sessionToAgentId.value(session);
        _sessionToAgentId.remove(session);
        if (!agentId.isEmpty())
            _agents.remove(agentId);
        session->setProperty("mv_notifyOnFinish", false);
        if (_launchCtx.todoModel) {
            _launchCtx.todoModel->clearForOwner(session->ownerKey());
        }
        session->abort();
        // 同 cancelAll：账已摘，卡片终态必须在这里补发，否则永远转圈
        Q_EMIT subagentDisplayFinished(key, session->result());
        session->deleteLater();
        // abort 的 emitDisplayUpdate 会把 [Aborted by user] 重新写进显示缓存，
        // 终态已随卡片送达前端，这里清掉残留键防泄漏
        _sessionKeyToAgentName.remove(key);
        _sessionKeyToPersonas.remove(key);
        _sessionKeyToDisplayHistory.remove(key);
    }
    // _agents / _sessionToAgentId / _agentOrder 及后台会话的显示缓存全保留：
    // 它们继续跑，historyUpdated 照常流入 AIChatDialog 缓存，切回该对话时
    // pushSubagentDisplaysToFrontend 能拿到完整实时状态。
    // _timeoutTimer 也不动：后台会话的活跃度看护照常生效。
    return _agents.size();
}


