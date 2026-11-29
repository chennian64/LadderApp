#include "ToolExecutionDispatcher.h"
#include "AIChatDialog.h"
#include "ChatSession.h"
#include "AIChatManager.h"
#include "ChatHistory.h"
#include "ChatDb.h"
#include "AIChatHelper.h"
#include "AsyncToolWorker.h"
#include "FileToolEngine.h"
#include "ProjectPathMath.h"
#include "BashArity.h"
#include "ComputerUseIndicator.h"
#ifndef STANDALONE_AI
#include "INodeToolEngine.h"
#endif
// 独立助手也要用 4 个纯文件级 IR 工具
#include "FlowSourceTools.h"
#include "IHostToolEngine.h"
#include <QMetaObject>
#include <QThread>
#include <QRegularExpression>
#include "TodoListModel.h"
#include <QtConcurrent>
#include <QThread>
#include <QJsonDocument>
#include <QUuid>
#include <QSet>
#include <QDateTime>
#include <QDir>
#include <QSaveFile>
#include <QStandardPaths>
#include <QFile>
#include <QFileInfo>
#include <QDirIterator>
#include <algorithm>
#include "SessionContextReader.h"
#include "MemoryToolEngine.h"
#include "MemoryMaintainer.h"
#include "SecretStore.h"
#include "AskUserCard.h"
#include "BotRegistry.h"
#include "BotMessageRouter.h"
#include "GroupChatController.h"
#include "SkillManager.h"
#include "MCPManager.h"
#include "BotWorkDir.h"
#include "GroupTools.h"
#include "AIConfigManager.h"
#include "Config.hpp"

namespace {

// BotDef.workDir 清洗（Batch 8）的实现搬进了头文件 BotWorkDir.h（MVBotWorkDir::clean），
// 与自检共用同一份校验；create_bot/update_bot 都调它。

// read_session_context 的执行主体：只依赖调用方在**主线程**快照好的工程会话目录，
// 不接触任何 QObject/共享配置 —— 可安全跑在工作线程。大会话的整份读回与析构都
// 不能压在 GUI 线程上（buildChatList 为此挪过线程，同一个理由）。
QString readSessionContextInDir(const QString& projectChatDir, const QJsonObject& args,
                                QString& errorOut)
{
    const QString sessionId = args.value(QStringLiteral("session_id")).toString().trimmed();
    const QString query = args.value(QStringLiteral("query")).toString();
    if (sessionId.isEmpty() || query.trimmed().isEmpty()) {
        errorOut = QStringLiteral("session_id and query are required");
        return QString();
    }

    // 目标会话可能正在本进程运行：读库前先冲刷异步保存，否则拿到上一版旧历史
    ChatSession::flushPendingSaves();

    // 会话已改存 SQLite 库（ChatDb 一行一个会话，落盘不再重写 chat_*.json）：
    // 只有迁移前的老会话还留着一份 JSON，按目录扫 *.json 找迁移后的会话永远落空。
    // 这里按会话库的 path 列定位（listSessions 内部会先把尚未入库的老 JSON 导入）。
    const QString baseName = SessionContextReader::sessionFileBaseName(sessionId);
    QString filePath;
    for (const auto& rowValue : ChatDb::listSessions(projectChatDir)) {
        const QJsonObject row = rowValue.toObject();
        if (row.value(QStringLiteral("id")).toString() == baseName) {
            filePath = row.value(QStringLiteral("path")).toString();
            break;
        }
    }
    QJsonObject sessionObj;
    if (filePath.isEmpty() || !ChatDb::loadSession(filePath, &sessionObj)) {
        // 与 ZCode formatLocalSessionNotFound 同义：找不到也返回可读结果（不当 tool 错误）
        SessionContextReader::Result missing;
        missing.sessionId = sessionId;
        return SessionContextReader::formatToolResult(missing);
    }

    SessionContextReader::Options opt;
    opt.sessionId = sessionId;
    opt.query = query;
    opt.strategy = args.value(QStringLiteral("strategy")).toString() == QStringLiteral("handoff")
        ? SessionContextReader::Strategy::Handoff : SessionContextReader::Strategy::Relevance;
    opt.outputCharBudget = SessionContextReader::outputCharBudgetFromMaxTokens(
        args.value(QStringLiteral("max_tokens")).toInt(0));

    return SessionContextReader::formatToolResult(SessionContextReader::build(sessionObj, opt));
}

// read_own_chat 的执行主体：只在本工程会话目录里找**调用 bot 自己**的会话
// （config.botId 相等），再复用 read_session_context 的同一套有界选段（query 评分 /
// handoff）。与 DS Bot 的差异（有意）：没有 FTS 索引，跨会话"搜索"用便宜的词命中计数
// 挑一个会话，段内选段仍交给 SessionContextReader —— 不做二次模型提炼。
QString readOwnChatInDir(const QString& projectChatDir, const QString& botId,
                         const QJsonObject& args, QString& errorOut)
{
    if (botId.isEmpty()) {
        errorOut = QStringLiteral("read_own_chat: this chat has no bot identity");
        return QString();
    }

    const QString wantSession = args.value(QStringLiteral("session_id")).toString().trimmed();
    const QString query = args.value(QStringLiteral("query")).toString();
    const QString baseWant = SessionContextReader::sessionFileBaseName(wantSession);

    // 目标会话可能正在本进程运行：读库前先冲刷异步保存，否则拿到上一版旧历史
    ChatSession::flushPendingSaves();

    struct Entry {
        QString path;
        QString sessionId;
        QString updated;   // "yyyy-MM-dd HH:mm:ss"，字典序即时间序
        int hits{0};
    };
    QList<Entry> mine;
    const QStringList terms = query.trimmed().isEmpty()
        ? QStringList()
        : query.split(QRegularExpression(QStringLiteral("\\s+")), Qt::SkipEmptyParts);
    // 清单取会话库（落盘不再写 chat_*.json），先按 bot 身份筛路径；只有命中计数
    // 需要整份读回 —— 旧实现为了读 config.botId 就把目录里每个 JSON 全解析一遍。
    for (const auto& rowValue : ChatDb::listSessions(projectChatDir)) {
        const QJsonObject row = rowValue.toObject();
        const QString id = row.value(QStringLiteral("id")).toString();
        // 指定了会话就只留那一个，省去后面的词命中排序
        if (!wantSession.isEmpty() && id != baseWant) continue;
        const QJsonObject cfg = row.value(QStringLiteral("config")).toObject();
        if (cfg.value(QStringLiteral("botId")).toString() != botId) continue;
        Entry e;
        e.path = row.value(QStringLiteral("path")).toString();
        e.sessionId = QStringLiteral("sess_") + id;  // chat_x -> sess_chat_x
        e.updated = row.value(QStringLiteral("updated")).toString();
        if (!terms.isEmpty()) {
            QJsonObject obj;
            if (ChatDb::loadSession(e.path, &obj)) {
                const QString text = QString::fromUtf8(
                    QJsonDocument(obj.value(QStringLiteral("messages")).toArray())
                        .toJson(QJsonDocument::Compact));
                for (const QString& t : terms)
                    if (text.contains(t, Qt::CaseInsensitive)) ++e.hits;
            }
        }
        mine.append(e);
    }

    if (mine.isEmpty()) {
        if (!wantSession.isEmpty()) {
            errorOut = QStringLiteral(
                "read_own_chat: \"%1\" is not one of your own conversations").arg(wantSession);
            return QString();
        }
        return QStringLiteral(
            "You have no saved conversations of your own in this project yet.");
    }

    // 选一个：指定会话已过滤成唯一；否则词命中优先、其次最近更新。
    std::sort(mine.begin(), mine.end(), [](const Entry& a, const Entry& b) {
        if (a.hits != b.hits) return a.hits > b.hits;
        return a.updated > b.updated;
    });
    const Entry chosen = mine.first();

    QJsonObject chosenObj;
    if (!ChatDb::loadSession(chosen.path, &chosenObj)) {
        errorOut = QStringLiteral("Cannot read session: %1").arg(chosen.sessionId);
        return QString();
    }

    SessionContextReader::Options opt;
    opt.sessionId = chosen.sessionId;
    opt.query = query.trimmed().isEmpty() ? QStringLiteral("recent messages") : query;
    opt.strategy = args.value(QStringLiteral("strategy")).toString() == QStringLiteral("handoff")
        || query.trimmed().isEmpty()
        ? SessionContextReader::Strategy::Handoff
        : SessionContextReader::Strategy::Relevance;
    opt.outputCharBudget = SessionContextReader::outputCharBudgetFromMaxTokens(
        args.value(QStringLiteral("max_tokens")).toInt(0));

    QString head = QStringLiteral("Your own conversation (%1)%2:\n\n")
        .arg(chosen.sessionId,
             mine.size() > 1 ? QStringLiteral(" — you have %1 in this project").arg(mine.size())
                             : QString());
    return head + SessionContextReader::formatToolResult(
                      SessionContextReader::build(chosenObj, opt));
}
/// 这个会话里**最后一条**来自 fromBotId 的中继消息带回来的"回信地址"。
///
/// message_bot 靠它把回复送回提问的那个对话：A 在会话 S_A 里问 B，消息随带
/// replyToSessionId=S_A；B 在自己的会话 S_B 里回信时，这里读出 S_A 填进 originSessionId，
/// 宿主于是把 B 的回复精确投回 S_A（而不是"当前活动会话 → 最近活跃"撞运气）。
/// 中继消息随历史一起落盘，所以重启后这条链路依然成立；压缩只维护 compactedHistory，
/// 不裁剪 ChatHistory::messages()，因此压缩不影响这里。翻全量历史而不是只看末尾 500 条：
/// 500 条的窗口会在长会话里把回信地址扫丢，而 message_bot 不是热路径，全扫代价可接受。
/// 跳过 audience="user" 的中继：那是"目标 bot 直接答复用户"的展示消息，不是提问链，
/// 不能拿它当回信地址。
QString replySessionFor(ChatSession* sess, const QString& fromBotId)
{
    if (!sess || fromBotId.isEmpty())
        return QString();
    AIChatManager* mgr = sess->chatManager();
    ChatHistory* hist = mgr ? mgr->history() : nullptr;
    if (!hist)
        return QString();
    const QJsonArray& arr = hist->messages();
    for (int i = arr.size() - 1; i >= 0; --i) {
        const QJsonObject relay = arr.at(i).toObject()
            .value(QStringLiteral("_relay")).toObject();
        if (relay.value(QStringLiteral("kind")).toString() != QLatin1String("bot_message"))
            continue;
        if (relay.value(QStringLiteral("audience")).toString() == QLatin1String("user"))
            continue;
        if (relay.value(QStringLiteral("fromBotId")).toString() != fromBotId)
            continue;
        // 命中最后一条来自它的中继就停：更早的那些属于已经翻篇的对话。它若没有回信
        // 地址（发送方不是 1:1 信箱宿主），按"没有指定"处理，不拿更早的旧地址顶替。
        return relay.value(QStringLiteral("replyToSessionId")).toString();
    }
    return QString();
}
} // namespace

// ── Constructor / Destructor ────────────────────────────────────────

ToolExecutionDispatcher::ToolExecutionDispatcher(AIChatDialog* chatDialog,
                                                   FileToolEngine* fileToolEngine,
                                                   INodeToolEngine* nodeToolEngine,
                                                   QObject* parent)
    : QObject(parent)
    , _chatDialog(chatDialog)
    , _fileToolEngine(fileToolEngine)
    , _nodeToolEngine(nodeToolEngine)
    , _registry(ExecutionStrategyRegistry::createDefault())
    , _waitManager(new InteractionWaitManager(this))
    , _subagentGroup(new ConcurrentSubagentGroup(this))
    , _bashPermEval(_projectDir, _worktreeDir, _permissionEngine, _sandboxConfig, _autoAllowAll)
{
    // 修复 BUG-19：子代理权限实时查询主代理 autoAllowAll（dispatcher 的 _autoAllowAll 由 AIChatDialog 同步）
    _subagentGroup->setAutoAllowAllQuery([this]{ return _autoAllowAll; });
    // 子代理的模型视觉能力：决定其系统提示是否注入计算机使用策略、输入工具结果是否
    // 附状态截图（子代理可配独立模型，故按模型名查询而不是用主模型的结论）
    _subagentGroup->setModelVisionQuery([this](const QString& m){
        return !_chatDialog || _chatDialog->modelIsMultimodal(m);
    });
    connect(_waitManager, &InteractionWaitManager::interactionResolved,
            this, &ToolExecutionDispatcher::onInteractionResolved);
    connect(_waitManager, &InteractionWaitManager::interactionTimedOut,
            this, &ToolExecutionDispatcher::onInteractionTimedOut);
    connect(_waitManager, &InteractionWaitManager::interactionQueued,
            this, &ToolExecutionDispatcher::interactionRequired);
    connect(_subagentGroup, &ConcurrentSubagentGroup::subagentFinished,
            this, &ToolExecutionDispatcher::onSubagentFinished);
    connect(_subagentGroup, &ConcurrentSubagentGroup::allSubagentsCompleted,
            this, &ToolExecutionDispatcher::checkCompletion);
    connect(_subagentGroup, &ConcurrentSubagentGroup::subagentHistoryUpdated,
            this, &ToolExecutionDispatcher::subagentHistoryUpdated);
    connect(_subagentGroup, &ConcurrentSubagentGroup::subagentDisplayFinished,
            this, &ToolExecutionDispatcher::subagentDisplayFinished);
    connect(_subagentGroup, &ConcurrentSubagentGroup::permissionRequired,
            this, &ToolExecutionDispatcher::subagentPermissionRequired);
    connect(_subagentGroup, &ConcurrentSubagentGroup::questionRequired,
            this, &ToolExecutionDispatcher::subagentQuestionRequired);
    connect(_subagentGroup, &ConcurrentSubagentGroup::subagentError,
            this, [this](int originalIndex, const QString& error){
                ToolCallResult result;
                result.toolCallId = QStringLiteral("call_%1").arg(originalIndex);
                result.originalIndex = originalIndex;
                result.error = error;
                _collector.addResult(originalIndex, result);
                Q_EMIT toolResultReady(originalIndex, result);
                checkCompletion();
            });
}

ToolExecutionDispatcher::~ToolExecutionDispatcher()
{
    cancelAll();
    delete _registry;
    for (auto* w : _activeWatchers) {
        if (w && !w->isFinished())
            w->cancel();
    }
    qDeleteAll(_activeWatchers);
    _activeWatchers.clear();
}

void ToolExecutionDispatcher::setProjectDir(const QString& dir,
                                            const QSharedPointer<IRemoteFileSystem>& remote)
{
    _projectDir = dir;
    _remoteFs = remote;
    _bashPermEval.setProjectDir(dir, remote);
}

// ── Core execution pipeline ────────────────────────────────────────

void ToolExecutionDispatcher::executeAll(const QList<ToolCallRequest>& requests,
                                          const QJsonArray& assistantToolCalls)
{
    _cancelFlag = QSharedPointer<QAtomicInt>::create(0);  // BUG-28 修复：每轮新 flag，旧线程持有旧 flag 引用保持 cancelled 状态
    _assistantToolCalls = assistantToolCalls;
    _interactionIdToRequest.clear();
    _collector.setExpectedCount(requests.size());

    if (requests.isEmpty()) {
        Q_EMIT allToolCallsCompleted(_assistantToolCalls, QJsonArray());
        return;
    }

    // 会话级后台临时目录：bash background 模式的结果日志绑定到当前对话
    // （拼装规则与子代理共用 AIChatHelper::bgSessionDir —— 见 BackgroundTaskWatcher 的归属判定）
    const auto* sess = qobject_cast<ChatSession*>(parent());
    const QString bgSessionDir = AIChatHelper::bgSessionDir(sess ? sess->id() : QString());

    QList<ToolCallRequest> mutableRequests = requests;
    QList<ToolCallRequest> taskRequests;
    for (auto& req : mutableRequests) {
        req.strategy = _registry->lookup(req.toolName);

        // ═══════════════════════════════════════════════════════════
        // 1. Hard override: ReadOnly mode
        // ═══════════════════════════════════════════════════════════
        if (_sandboxConfig.m_fsMode == SandboxMode::ReadOnly
            && (isFileWriteToolName(req.toolName) || isBashToolName(req.toolName))) {
            req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                "Filesystem is read-only. Write operations are not permitted.");
        }

        // ═══════════════════════════════════════════════════════════
        // 2. Hard override: explicit path blacklist
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && (isFileWriteToolName(req.toolName) || isFileReadToolName(req.toolName))) {
            QString fp = extractFilePath(req.toolName, req.args);
            if (!fp.isEmpty() && isPathDenied(fp)) {
                req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                    "Access denied: reading or writing \"%1\" is restricted.").arg(fp);
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 3. Bash command: AST parsing + permission evaluation
        //    Delegated to BashPermissionEvaluator (shared with SubagentSession)
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError")) && isBashToolName(req.toolName)) {
            QString cmd = req.args.value(QStringLiteral("command")).toString();
            if (!cmd.isEmpty()) {
                // 注入会话级后台临时目录，供 executeShell 的 background 模式绑定日志
                if (!req.args.contains(QStringLiteral("_bgSessionDir")))
                    req.args[QStringLiteral("_bgSessionDir")] = bgSessionDir;

                // Secret 环境变量（Phase 3 §3）：按**发起会话**的 bot 现解析，逐次下发。
                // 注入点在这里安全的原因是可验证的：req.args 是 ToolCallRequest 的本地
                // 副本（AIChatDialog 先复制 jsonDoc 再建 req），而助手消息里那份 arguments、
                // hooks(tool_use.post)、以及工具回执都取自 / 只回填 error|result ——
                // 所以值只可能出现在子进程环境里，不会进历史、请求体或前端。
                if (_fileToolEngine) {
                    QString secretBotId;
                    if (auto* sess = qobject_cast<ChatSession*>(parent()))
                        secretBotId = sess->botId();
                    const QJsonObject secretEnv = SecretStore::self()->envJsonForBot(secretBotId);
                    if (!secretEnv.isEmpty())
                        req.args[QStringLiteral("_secretEnv")] = secretEnv;
                }

                // 后台控制命令（__bg_status/__bg_kill）是对已授权后台任务的轮询，跳过权限评估
                if (isBgControlCommand(cmd)) {
                    // fall through to dispatch, no permission / external-dir check
                } else {
                    QString cwd = req.args.value(QStringLiteral("workdir")).toString();
                    BashPermissionEvalResult perm = _bashPermEval.evaluate(cmd, cwd);

                    if (perm.denied) {
                        req.args[QStringLiteral("_earlyError")] = perm.error;
                    } else if (perm.needAsk) {
                        req.strategy = ExecutionStrategy::InteractiveBlocking;
                        req.args[QStringLiteral("_permissionRequest")] = true;
                        req.args[QStringLiteral("_permissionName")] = perm.permissionName;
                        req.args[QStringLiteral("_permissionPattern")] = perm.displayPattern;
                        if (!perm.alwaysPattern.isEmpty())
                            req.args[QStringLiteral("_alwaysPattern")] = perm.alwaysPattern;
                    }
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 4. File tool permission + external directory
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            && (isFileWriteToolName(req.toolName) || isFileReadToolName(req.toolName))) {
            QString fp = extractFilePath(req.toolName, req.args);
            if (!fp.isEmpty()) {
                QString permName = toolNameToPermission(req.toolName);
                PermissionAction toolAction = _permissionEngine.evaluate(permName, fp);
                if (toolAction == PermissionAction::Deny) {
                    req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                        "Access denied: \"%1\" is not permitted on \"%2\".").arg(permName, fp);
                } else if (toolAction == PermissionAction::Ask) {
                    bool autoOk = _autoAllowAll
                        || _sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess;
                    if (!autoOk) {
                        req.strategy = ExecutionStrategy::InteractiveBlocking;
                        req.args[QStringLiteral("_permissionRequest")] = true;
                        req.args[QStringLiteral("_permissionName")] = permName;
                        req.args[QStringLiteral("_permissionPattern")] = fp;
                        req.args[QStringLiteral("_alwaysPattern")] = fp;
                    }
                }

                if (!containsPath(fp)) {
                    PermissionAction extAction = _permissionEngine.evaluate(
                        QStringLiteral("external_directory"), fp);
                    if (extAction == PermissionAction::Deny) {
                        req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                            "Access denied: path \"%1\" is outside the project directory.").arg(fp);
                    } else if (extAction == PermissionAction::Ask
                               && !req.args.contains(QStringLiteral("_earlyError"))) {
                        bool autoOk = _autoAllowAll
                            || _sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess
                            // 程序数据目录/临时目录（全局记忆/待办等程序自身数据）视为可信，免外部目录确认
                            || AIChatHelper::isInAppDataOrTempDir(fp, !_remoteFs.isNull())
                            || (_sandboxConfig.m_autoAllowNonSystemPaths
                                && !AIChatHelper::isSystemDirectory(fp, !_remoteFs.isNull()));
                        if (!autoOk) {
                            req.strategy = ExecutionStrategy::InteractiveBlocking;
                            req.args[QStringLiteral("_permissionRequest")] = true;
                            req.args[QStringLiteral("_permissionName")] = QStringLiteral("external_directory");
                            req.args[QStringLiteral("_permissionPattern")] = fp;
                            req.args[QStringLiteral("_alwaysPattern")] = fp + QStringLiteral("\n") + fp + QStringLiteral("/*");
                        }
                    }
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 4.4 操作电脑总开关（computerUseEnabled）
        //     关闭时整组桌面控制工具（截屏/鼠标/键盘/窗口/UIA/剪贴板）连工具定义都
        //     不下发给模型（见 AIChatDialog::applyComputerUseSwitch）。这里再兜一层：
        //     历史消息里的旧调用、模型幻觉出的工具名直接拒绝执行，开关是最终裁决 ——
        //     否则用户在设置页关掉后，旧对话仍可能真的动鼠标。
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            // 先判工具名再读配置：非桌面工具不必为每次调用付一次 QSettings 读
            && AIChatHelper::ToolCategory::ComputerUse.contains(req.toolName)
            && !AIChatHelper::computerUseEnabled()) {
            req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                "Access denied: computer control is disabled in settings, so \"%1\" cannot run. "
                "Tell the user to turn on \"Control This Computer\" in the settings page if this "
                "action is really needed.").arg(req.toolName);
        }

        // ═══════════════════════════════════════════════════════════
        // 4.5 计算机使用（鼠标/键盘/窗口激活）权限评估
        //     无文件路径 → 权限名 computer_use，pattern = 工具名。
        //     "始终允许"落成 computer_use/*：一次确认覆盖整组工具（见 isComputerUseInputTool），
        //     不再要求用户为 mouse_click/keyboard_type/... 各点一次。
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            && isComputerUseInputTool(req.toolName)) {
            const QString permName = QStringLiteral("computer_use");
            PermissionAction toolAction = _permissionEngine.evaluate(permName, req.toolName);
            if (toolAction == PermissionAction::Deny) {
                req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                    "Access denied: \"%1\" is not permitted.").arg(req.toolName);
            } else if (toolAction == PermissionAction::Ask) {
                bool autoOk = _autoAllowAll
                    || _sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess;
                if (!autoOk) {
                    req.strategy = ExecutionStrategy::InteractiveBlocking;
                    req.args[QStringLiteral("_permissionRequest")] = true;
                    req.args[QStringLiteral("_permissionName")] = permName;
                    req.args[QStringLiteral("_permissionPattern")] = req.toolName;
                    req.args[QStringLiteral("_alwaysPattern")] = QStringLiteral("*");
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 4.5 Bot messaging permission (Personal Agent · Phase 2)
        //      message_bot defaults to Ask (PermissionEngine "bot_message" group,
        //      pattern = target bot name) so the model cannot cold-call other bots
        //      behind the user's back; one "always allow" then covers that bot.
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            && req.toolName == QStringLiteral("message_bot")) {
            const QString toName = req.args.value(QStringLiteral("to")).toString().trimmed();
            const PermissionAction act = _permissionEngine.evaluate(
                QStringLiteral("bot_message"), toName);
            if (act == PermissionAction::Deny) {
                req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                    "Access denied: sending messages to bot \"%1\" is not permitted.").arg(toName);
            } else if (act == PermissionAction::Ask) {
                const bool autoOk = _autoAllowAll
                    || _sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess;
                if (!autoOk) {
                    req.strategy = ExecutionStrategy::InteractiveBlocking;
                    req.args[QStringLiteral("_permissionRequest")] = true;
                    req.args[QStringLiteral("_permissionName")] = QStringLiteral("bot_message");
                    req.args[QStringLiteral("_permissionPattern")] = toName;
                    req.args[QStringLiteral("_alwaysPattern")] = toName;
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 4.6 Bot creation permission (Personal Agent · Phase 4)
        //      create_bot defaults to Ask (PermissionEngine "bot_create" group,
        //      pattern = the new bot's name): a new long-term identity is a
        //      user-visible change to the machine, so the model asks first and one
        //      "always allow" covers only the name the user actually approved.
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            && req.toolName == QStringLiteral("create_bot")) {
            const QString newName = req.args.value(QStringLiteral("name")).toString().trimmed();
            const PermissionAction act = _permissionEngine.evaluate(
                QStringLiteral("bot_create"), newName);
            if (act == PermissionAction::Deny) {
                req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                    "Access denied: creating bot \"%1\" is not permitted.").arg(newName);
            } else if (act == PermissionAction::Ask) {
                const bool autoOk = _autoAllowAll
                    || _sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess;
                if (!autoOk) {
                    req.strategy = ExecutionStrategy::InteractiveBlocking;
                    req.args[QStringLiteral("_permissionRequest")] = true;
                    req.args[QStringLiteral("_permissionName")] = QStringLiteral("bot_create");
                    req.args[QStringLiteral("_permissionPattern")] = newName;
                    req.args[QStringLiteral("_alwaysPattern")] = newName;
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 4.7 Bot management permission (Personal Agent)
        //     update_bot / stop_bot / delete_bot default to Ask (PermissionEngine "bot_update" /
        //     "bot_stop" / "bot_delete" groups, pattern = the target bot's name). The identity
        //     rule (a bot may edit itself, only the Main Bot may touch another bot) is enforced
        //     in executeBotTool; this layer is only the user-confirmation gate, so one
        //     "always allow" covers exactly the target bot the user approved.
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            && (req.toolName == QStringLiteral("update_bot")
                || req.toolName == QStringLiteral("stop_bot")
                || req.toolName == QStringLiteral("delete_bot"))) {
            const QString rawName = req.args.value(QStringLiteral("name")).toString().trimmed();
            // Resolve "me" (or an unbound chat's default bot) to a real bot name so the
            // permission pattern is stable and per-target.
            QString targetName = rawName;
            if (rawName.isEmpty()
                || rawName.compare(QStringLiteral("me"), Qt::CaseInsensitive) == 0) {
                const BotDef* caller = nullptr;
                if (auto* sess = qobject_cast<ChatSession*>(parent())) {
                    if (!sess->botId().isEmpty())
                        caller = BotRegistry::self()->find(sess->botId());
                }
                if (!caller) caller = BotRegistry::self()->defaultBot();
                if (caller) targetName = caller->name;
            }
            const QString permName = req.toolName == QStringLiteral("update_bot")
                ? QStringLiteral("bot_update")
                : (req.toolName == QStringLiteral("delete_bot") ? QStringLiteral("bot_delete")
                                                                : QStringLiteral("bot_stop"));
            const PermissionAction act = _permissionEngine.evaluate(permName, targetName);
            if (act == PermissionAction::Deny) {
                req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                    "Access denied: %1 on bot \"%2\" is not permitted.").arg(req.toolName, targetName);
            } else if (act == PermissionAction::Ask) {
                const bool autoOk = _autoAllowAll
                    || _sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess;
                if (!autoOk) {
                    req.strategy = ExecutionStrategy::InteractiveBlocking;
                    req.args[QStringLiteral("_permissionRequest")] = true;
                    req.args[QStringLiteral("_permissionName")] = permName;
                    req.args[QStringLiteral("_permissionPattern")] = targetName;
                    req.args[QStringLiteral("_alwaysPattern")] = targetName;
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 4.8 Group posting permission (Personal Agent · Phase 2 §4)
        //     group_post defaults to Ask (PermissionEngine "bot_group" group, pattern =
        //     group name): one post opens a whole speaking round (several LLM turns in
        //     other sessions), so one "always allow" covers exactly that room.
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            && (req.toolName == QStringLiteral("group_post")
                || req.toolName == QStringLiteral("group_assign"))) {
            // group_assign 的参数名是 "group"；group_post 是 "to"。
            const QString groupName = req.toolName == QStringLiteral("group_assign")
                ? req.args.value(QStringLiteral("group")).toString().trimmed()
                : req.args.value(QStringLiteral("to")).toString().trimmed();
            const PermissionAction act = _permissionEngine.evaluate(
                QStringLiteral("bot_group"), groupName);
            if (act == PermissionAction::Deny) {
                req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                    "Access denied: posting to group \"%1\" is not permitted.").arg(groupName);
            } else if (act == PermissionAction::Ask) {
                const bool autoOk = _autoAllowAll
                    || _sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess;
                if (!autoOk) {
                    req.strategy = ExecutionStrategy::InteractiveBlocking;
                    req.args[QStringLiteral("_permissionRequest")] = true;
                    req.args[QStringLiteral("_permissionName")] = QStringLiteral("bot_group");
                    req.args[QStringLiteral("_permissionPattern")] = groupName;
                    req.args[QStringLiteral("_alwaysPattern")] = groupName;
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 4.9 Group administration permission (Personal Agent · Phase 2 §4)
        //     create/update/delete_group default to Ask (PermissionEngine
        //     "bot_group_admin" group, pattern = group name): these change a persistent,
        //     user-visible room (and, via work_dir, where its members' tools run), so one
        //     "always allow" covers exactly that room.
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            && (req.toolName == QStringLiteral("create_group")
                || req.toolName == QStringLiteral("update_group")
                || req.toolName == QStringLiteral("delete_group"))) {
            const QString groupName = MVGroupTools::adminPermissionPattern(req.args);
            const PermissionAction act = _permissionEngine.evaluate(
                QStringLiteral("bot_group_admin"), groupName);
            if (act == PermissionAction::Deny) {
                req.args[QStringLiteral("_earlyError")] = QStringLiteral(
                    "Access denied: changing group \"%1\" is not permitted.").arg(groupName);
            } else if (act == PermissionAction::Ask) {
                const bool autoOk = _autoAllowAll
                    || _sandboxConfig.m_fsMode == SandboxMode::DangerFullAccess;
                if (!autoOk) {
                    req.strategy = ExecutionStrategy::InteractiveBlocking;
                    req.args[QStringLiteral("_permissionRequest")] = true;
                    req.args[QStringLiteral("_permissionName")] = QStringLiteral("bot_group_admin");
                    req.args[QStringLiteral("_permissionPattern")] = groupName;
                    req.args[QStringLiteral("_alwaysPattern")] = groupName;
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 5. Doom loop detection
        // ═══════════════════════════════════════════════════════════
        // question 排除：交互式工具每次调用都要用户确认，不存在无确认消耗 token 的循环；
        // 同一问题在多轮重复调用是正常现象，doom loop Ask 弹权限 → 确认后重执行 →
        // 相同参数再次触发 → 权限弹窗死循环（"点击后又弹起来"）
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            && req.toolName != QStringLiteral("question")
            // wait 豁免：等页面加载/文件保存时连续调用相同参数是正常节奏，
            // 触发 doom-loop Ask 会打断计算机使用流程
            && req.toolName != QStringLiteral("wait")
            // 后台任务轮询（__bg_status/__bg_kill）故意用相同参数反复调用，须豁免 doom-loop
            && !isBgControlCommand(req.args.value(QStringLiteral("command")).toString())) {
            QString argsHash = QString::fromUtf8(
                QJsonDocument(req.args).toJson(QJsonDocument::Compact));
            _recentToolCalls.append({req.toolName, argsHash});
            if (_recentToolCalls.size() > 3)
                _recentToolCalls.removeFirst();

            if (isDoomLoop(_recentToolCalls, req.toolName, argsHash)) {
                PermissionAction loopAction = _permissionEngine.evaluate(
                    QStringLiteral("doom_loop"), req.toolName);
                if (loopAction == PermissionAction::Deny) {
                    req.args[QStringLiteral("_earlyError")] = tr(
                        "Doom loop detected: tool \"%1\" has been called with identical input 3 times in a row.").arg(req.toolName);
                } else if (loopAction == PermissionAction::Ask) {
                    req.strategy = ExecutionStrategy::InteractiveBlocking;
                    req.args[QStringLiteral("_permissionRequest")] = true;
                    req.args[QStringLiteral("_permissionName")] = QStringLiteral("doom_loop");
                    req.args[QStringLiteral("_permissionPattern")] = req.toolName;
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 5.5 MCP local stdio 首次调用审批（Personal Agent · Phase 3 §5）
        //     local/stdio 的 server 会在本机拉起子进程（等价于执行本地代码）：
        //     "装了 MCP" 不等于 "授权它在本机随时跑代码"，第一次真被调用时先过一次
        //     确认。组 mcp_local_exec、pattern = server 名 ⇒ "始终允许"只覆盖用户
        //     真批准的那一个 server；remote(http/sse) 只发包，不在本组。
        //     批准走既有 Ask 通道：onInteractionResolved 会剥掉 _permission* 再按注册表
        //     重新派发，所以这一段对每次工具调用只跑一次，不会"批准完又弹起来"。
        //     **有意不读 _autoAllowAll / m_fsMode == DangerFullAccess**：那两个标志等价于
        //     会话的"始终允许外部目录"档位，语义是文件系统越界授权；用它去放行"在本机
        //     拉起进程"等于把文件授权升格成代码执行授权，与 handleOutsideDirConfirmInteraction
        //     里 computer_use 必须单独确认是同一条原则。"始终允许"只落在
        //     PermissionEngine 的 {mcp_local_exec, <server>} Allow 规则上（onInteractionResolved
        //     + _alwaysPattern），作用域恰好 = 用户真批准的那一个 server。
        // ═══════════════════════════════════════════════════════════
        if (!req.args.contains(QStringLiteral("_earlyError"))
            && !req.args.contains(QStringLiteral("_permissionRequest"))
            && isMCPToolName(req.toolName)) {
            const int underscoreIdx = req.toolName.indexOf('_');
            const QString client = underscoreIdx > 0 ? req.toolName.left(underscoreIdx) : QString();
            if (!client.isEmpty()) {
                bool isLocal = false;
                const bool answered = QMetaObject::invokeMethod(_mcpManager, "isLocalStdioServer",
                    Qt::DirectConnection, Q_RETURN_ARG(bool, isLocal), Q_ARG(QString, client));
                if (answered && isLocal
                    && _permissionEngine.evaluate(QStringLiteral("mcp_local_exec"), client)
                           == PermissionAction::Ask) {
                    req.strategy = ExecutionStrategy::InteractiveBlocking;
                    req.args[QStringLiteral("_permissionRequest")] = true;
                    req.args[QStringLiteral("_permissionName")] = QStringLiteral("mcp_local_exec");
                    req.args[QStringLiteral("_permissionPattern")] = client;
                    // "始终允许"落库用的模式（onInteractionResolved 只认 _alwaysPattern）：
                    // 不给它，"始终允许"点完下次还会问，验收 #7 的最后半句就不成立。
                    req.args[QStringLiteral("_alwaysPattern")] = client;
                }
            }
        }

        // ═══════════════════════════════════════════════════════════
        // 6. Early error → collect result, skip dispatch
        // ═══════════════════════════════════════════════════════════
        if (req.args.contains(QStringLiteral("_earlyError"))) {
            ToolCallResult result;
            result.toolCallId = req.toolCallId;
            result.originalIndex = req.originalIndex;
            result.error = req.args[QStringLiteral("_earlyError")].toString();
            _collector.addResult(req.originalIndex, result);
            Q_EMIT toolResultReady(req.originalIndex, result);
            continue;
        }

        // ═══════════════════════════════════════════════════════════
        // 7. Dispatch
        // ═══════════════════════════════════════════════════════════
        if (req.strategy == ExecutionStrategy::ConcurrentSubagent) {
            taskRequests.append(req);
        } else {
            dispatchOne(req);
        }
    }

    if (!taskRequests.isEmpty())
        dispatchConcurrentSubagent(taskRequests);

    checkCompletion();
}

// ── Cancel ──────────────────────────────────────────────────────────

void ToolExecutionDispatcher::cancelAll()
{
    cancelImpl(/*keepBackgroundSubagents=*/false);
}

void ToolExecutionDispatcher::cancelForSwitch()
{
    cancelImpl(/*keepBackgroundSubagents=*/true);
}

void ToolExecutionDispatcher::cancelImpl(bool keepBackgroundSubagents)
{
    _cancelFlag->storeRelaxed(1);
    _waitManager->cancelPending();
    if (_subagentGroup) {
        if (keepBackgroundSubagents)
            _subagentGroup->cancelForSwitch();
        else
            _subagentGroup->cancelAll();
    }
    // 在途的 MCP 调用无法真正撤回（请求已发给侧车）：清空待收口表，迟到的
    // mcpToolCallFinished 会因查不到 requestId 被丢弃，避免污染新一轮会话。
    _mcpPendingRequests.clear();
    // QtConcurrent::run 的 future 无法真正取消—cancel() 是空操作，后台线程
    // 会跑到自然结束。改为断开 finished 信号 + deleteLater，让结果被丢弃，
    // 消除"旧工具延迟完成触发 allToolCallsCompleted 污染新流"的竞态，也避免
    // isCanceled 分支 originalIndex=-1 在多工具同时取消时 receivedCount 永不
    // 达标（addResult 对重复 index 直接 return）导致的卡死。
    // 后台线程对支持轮询的工具（bash/shell）会在 100ms 内因 _cancelFlag 提前
    // 退出；只读文件工具不检查标志但通常毫秒级完成。
    const auto watchers = _activeWatchers;
    _activeWatchers.clear();
    for (auto* watcher : watchers) {
        if (!watcher) continue;
        disconnect(watcher, &QFutureWatcher<ToolCallResult>::finished,
                   this, &ToolExecutionDispatcher::onAsyncToolFinished);
        watcher->deleteLater();
    }
    if (!_collector.wasEmitted())
        _collector.markEmitted();
}

void ToolExecutionDispatcher::onUserConfirm(const QString& interactionId, bool accepted)
{
    _waitManager->resume(interactionId, QVariant(accepted));
}

void ToolExecutionDispatcher::onUserConfirmAlways(const QString& interactionId)
{
    auto it = _interactionIdToRequest.find(interactionId);
    if (it != _interactionIdToRequest.end())
        it.value().args[QStringLiteral("_alwaysAllow")] = true;
    _autoAllowAll = true;
    _waitManager->resume(interactionId, QVariant(true));
}

void ToolExecutionDispatcher::onUserAnswer(const QString& interactionId, const QString& answer)
{
    _waitManager->resume(interactionId, QVariant(answer));
}

// ── Dispatch ────────────────────────────────────────────────────────

// 会真实移动光标/模拟输入/改变前台窗口的计算机使用工具判定（isComputerUseInputTool）
// 已上移到 PermissionEngine.h：主代理与子代理共用一份清单，避免两处漏改。

// 动作完成后附加最新全屏状态截图（对齐 OpenAI CUA 宿主循环：宿主截屏回传，
// 模型不用再调一次 screenshot）。settle → 隐藏提示条 → 截屏 → 恢复提示条，
// 截图说明对象并入工具结果 JSON。须在主线程调用。
// 结果 JSON 带 screen 字段的工具（mouse_*/window_activate）据此抓对应显示器。
void ToolExecutionDispatcher::attachPostActionState(const QString& toolName, ToolCallResult& result)
{
    if (!result.error.isEmpty()) return;
    if (!_fileToolEngine) return;
    // 实现下沉到 ComputerUseIndicator，与子代理共用一份（此前子代理没实现这一步，
    // 而 system_computer_use.txt 却同样要求它"在工具结果附带的截图上验证"）
    result.result = ComputerUseIndicator::captureAndMergePostActionState(
        _fileToolEngine, toolName, result.result, -1, &result.images);
}

void ToolExecutionDispatcher::dispatchOne(const ToolCallRequest& req)
{
    switch (req.strategy) {
    case ExecutionStrategy::SyncMainThread:
        dispatchSync(req); break;
    case ExecutionStrategy::AsyncWorkerThread:
        dispatchAsync(req); break;
    case ExecutionStrategy::InteractiveBlocking:
        dispatchInteractive(req); break;
    case ExecutionStrategy::ConcurrentSubagent:
        break;
    }
}

void ToolExecutionDispatcher::dispatchSync(const ToolCallRequest& req)
{
    // MCP 工具即使落到 SyncMainThread 也不能在这里同步执行：它的执行实现
    // （MCPManager::callMCPTool → MCPNodeBridge::callToolSync）会在调用线程上开嵌套
    // 事件循环等侧车，在 GUI 线程上就是"侧车跑多久，界面就多久收不到输入"。带
    // ExcludeUserInputEvents 的自旋只是让它不炸，不是不卡。改走异步派发。
    if (isMCPToolName(req.toolName)) {
        dispatchMCPAsync(req);
        return;
    }

    if (_cancelFlag->loadRelaxed()) {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.error = QStringLiteral("CANCELLED");
        _collector.addResult(req.originalIndex, result);
        return;
    }

    Q_EMIT toolStarted(req.toolName);

    // 计算机使用类工具（截图/鼠标/键盘）执行期间，屏幕最前方置顶显示"正在操作"提示条。
    // 提示条渲染在独立线程，dispatchSync 阻塞主线程（SendInput 的 msleep/grabWindow）
    // 时仍能绘制。push 与 pop 之间无提前 return（cancel 早退在此之前），必成对执行。
    const bool isCaptureTool = req.toolName == QLatin1String("screenshot");
    const bool isInputTool = isComputerUseInputTool(req.toolName);
    const bool isWaitTool = req.toolName == QLatin1String("wait");
    if (isCaptureTool)
        ComputerUseIndicator::pushCaptureNotice(req.toolName);
    else if (isInputTool)
        ComputerUseIndicator::pushActivity(req.toolName);

    ToolCallResult result;
    result.toolCallId = req.toolCallId;
    result.toolName = req.toolName;
    result.originalIndex = req.originalIndex;

    try {
        QString errorOut;
        QString resultOut;

        if (req.toolName == QStringLiteral("tool_search")) {
            if (!executeToolSearch(req.args, resultOut, errorOut)) {
                if (errorOut.isEmpty()) errorOut = QStringLiteral("tool_search execution failed");
            }
            result.result = resultOut;
            result.error = errorOut;
        } else if (req.toolName == QStringLiteral("send_message")) {
            // 按 agentId 发消息（ZCode SendMessage）：空闲 → 后台续跑；运行中 → 排队。
            QString sendError;
            bool queued = false;
            const bool ok = _subagentGroup
                && _subagentGroup->sendMessage(req.args.value(QStringLiteral("to")).toString(),
                                               req.args.value(QStringLiteral("message")).toString(),
                                               &sendError, &queued);
            if (ok) {
                result.result = queued
                    ? QStringLiteral(
                          "Message queued. The subagent is still running; it reads the message "
                          "at its next tool-round boundary (right after the current tool batch "
                          "completes) and responds to it in the very next round, without waiting "
                          "for the whole task to finish. You will be notified when it finishes.")
                    : QStringLiteral(
                          "Message sent. The subagent resumed in the background with its previous "
                          "context; you will be notified when it finishes.");
            } else {
                result.error = sendError.isEmpty() ? QStringLiteral("send_message failed")
                                                   : sendError;
            }
        } else if (req.toolName == QStringLiteral("todowrite")) {
            if (!executeTodowrite(req.args, resultOut, errorOut)) {
                if (errorOut.isEmpty()) errorOut = QStringLiteral("todowrite execution failed");
            }
            result.result = resultOut;
            result.error = errorOut;
        } else if (req.toolName == QStringLiteral("visualize")) {
            if (!executeVisualize(req.toolCallId, req.args, resultOut, errorOut)) {
                if (errorOut.isEmpty()) errorOut = QStringLiteral("visualize execution failed");
            }
            result.result = resultOut;
            result.error = errorOut;
        } else if (req.toolName == QStringLiteral("read_session_context")) {
            if (!executeReadSessionContext(req.args, resultOut, errorOut)) {
                if (errorOut.isEmpty()) errorOut = QStringLiteral("read_session_context execution failed");
            }
            result.result = resultOut;
            result.error = errorOut;
        } else if (req.toolName == QStringLiteral("recall")
                   || req.toolName == QStringLiteral("remember")
                   || req.toolName == QStringLiteral("forget")) {
            if (!executeMemoryTool(req.toolName, req.args, resultOut, errorOut)) {
                if (errorOut.isEmpty())
                    errorOut = req.toolName + QStringLiteral(" execution failed");
            }
            result.result = resultOut;
            result.error = errorOut;
        } else if (req.toolName == QStringLiteral("ask_user")) {
            // 非阻塞提问卡（Personal Agent · Phase 2）：渲染卡片即返回，不挂起等待。
            if (!executeAskUserTool(req.args, resultOut, errorOut)) {
                if (errorOut.isEmpty()) errorOut = QStringLiteral("ask_user execution failed");
            }
            result.result = resultOut;
            result.error = errorOut;
        } else if (req.toolName == QStringLiteral("list_capabilities")
                   || req.toolName == QStringLiteral("save_capability")
                   || req.toolName == QStringLiteral("delete_capability")
                   || req.toolName == QStringLiteral("attach_capability")
                   || req.toolName == QStringLiteral("detach_capability")) {
            // 能力工具（Personal Agent）：技能/MCP 的列举与增删挂载，均为 O(1) 配置操作。
            if (!executeCapabilityTool(req.toolName, req.args, resultOut, errorOut)) {
                if (errorOut.isEmpty())
                    errorOut = QStringLiteral("%1 execution failed").arg(req.toolName);
            }
            result.result = resultOut;
            result.error = errorOut;
        } else if (req.toolName == QStringLiteral("message_bot")
                   || req.toolName == QStringLiteral("list_bots")
                   || req.toolName == QStringLiteral("create_bot")
                   || req.toolName == QStringLiteral("update_bot")
                   || req.toolName == QStringLiteral("delete_bot")
                   || req.toolName == QStringLiteral("stop_bot")
                   || req.toolName == QStringLiteral("list_groups")
                   || req.toolName == QStringLiteral("group_post")
                   || req.toolName == QStringLiteral("group_assign")
                   || req.toolName == QStringLiteral("group_finish")
                   || req.toolName == QStringLiteral("group_read_member_output")
                   || req.toolName == QStringLiteral("group_stop_member")
                   || req.toolName == QStringLiteral("group_stop_all")
                   || req.toolName == QStringLiteral("group_reset_context")
                   || req.toolName == QStringLiteral("create_group")
                   || req.toolName == QStringLiteral("update_group")
                   || req.toolName == QStringLiteral("delete_group")
                   || req.toolName == QStringLiteral("read_group_chat")
                   || req.toolName == QStringLiteral("list_ai_models")
                   || req.toolName == QStringLiteral("list_secrets")) {
            const bool isGroupTool = req.toolName == QStringLiteral("list_groups")
                || req.toolName == QStringLiteral("group_post")
                || req.toolName == QStringLiteral("group_assign")
                || req.toolName == QStringLiteral("group_finish")
                || req.toolName == QStringLiteral("group_read_member_output")
                || req.toolName == QStringLiteral("group_stop_member")
                || req.toolName == QStringLiteral("group_stop_all")
                || req.toolName == QStringLiteral("group_reset_context")
                || req.toolName == QStringLiteral("create_group")
                || req.toolName == QStringLiteral("update_group")
                || req.toolName == QStringLiteral("delete_group")
                || req.toolName == QStringLiteral("read_group_chat");
            const bool ok = isGroupTool
                ? executeGroupTool(req.toolName, req.args, resultOut, errorOut)
                : executeBotTool(req.toolName, req.args, resultOut, errorOut);
            if (!ok) {
                if (errorOut.isEmpty())
                    errorOut = req.toolName + QStringLiteral(" execution failed");
            }
            result.result = resultOut;
            result.error = errorOut;
        } else if (_chatDialog && _chatDialog->hostToolEngine() &&
                   _chatDialog->hostToolEngine()->handlesHostTool(req.toolName)) {
            QJsonObject out;
            auto* host = _chatDialog->hostToolEngine();
            if (QThread::currentThread() == _chatDialog->thread()) {
                out = host->executeHostTool(req.toolName, req.args);
            } else {
                QMetaObject::invokeMethod(_chatDialog, [&]() {
                    out = host->executeHostTool(req.toolName, req.args);
                }, Qt::BlockingQueuedConnection);
            }
            result.result = QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
            if (!out.value(QStringLiteral("ok")).toBool(true)) {
                result.error = out.value(QStringLiteral("error")).toString();
            }
        } else if (isNodeToolName(req.toolName)) {
            if (!executeNodeTool(req.toolName, req.args, resultOut, errorOut)) {
                if (errorOut.isEmpty()) errorOut = QStringLiteral("Node tool execution failed");
            }
            result.result = resultOut;
            result.error = errorOut;
        } else if (executeMCPTool(req.toolName, req.args, resultOut, errorOut, &result.images)) {
            result.result = resultOut;
            result.error = errorOut;
        } else {
            result.result = _fileToolEngine->execute(req.toolName, req.args, errorOut, _cancelFlag.data(), &result.images);
            result.error = errorOut;
        }
    } catch (...) {
        result.error = QStringLiteral("TOOL CALL FAILED: Internal error");
    }

    if (_cancelFlag->loadRelaxed()) {
        result.error = QStringLiteral("CANCELLED");
        result.result.clear();
    }

    // 动作后自动附最新状态截图（对齐 CUA 宿主循环）：输入工具同步执行，在此处
    // 补截；文本模型跳过（看不到图，白耗 token）。wait 在工作线程执行，由
    // onAsyncToolFinished 在主线程补截。
    if ((isInputTool || isWaitTool)
        && (!_chatDialog || _chatDialog->currentModelIsMultimodal()))
        attachPostActionState(req.toolName, result);

    if (isCaptureTool || isInputTool)
        ComputerUseIndicator::popActivity();

    redactResultSecrets(result);
    _collector.addResult(req.originalIndex, result);
    Q_EMIT toolResultReady(req.originalIndex, result);
    checkCompletion();
}

void ToolExecutionDispatcher::dispatchAsync(const ToolCallRequest& req)
{
    if (_cancelFlag->loadRelaxed()) {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.error = QStringLiteral("CANCELLED");
        _collector.addResult(req.originalIndex, result);
        checkCompletion();
        return;
    }

    Q_EMIT toolStarted(req.toolName);

    // 异步路径的计算机使用工具（uia_action）：同样置顶显示"正在操作"提示条，
    // pop 在 onAsyncToolFinished（取消分支也要 pop，故把工具名挂在 watcher 上）
    const bool asyncInputTool = isComputerUseInputTool(req.toolName);
    if (asyncInputTool)
        ComputerUseIndicator::pushActivity(req.toolName);

    // read_session_context：非 FileToolEngine 工具走自定义执行器。工程会话目录在
    // **主线程**快照成字符串（worker 线程不碰 QObject/共享配置，防多会话串扰），
    // 大会话 JSON 的读取+解析+析构全部落在工作线程，不卡 UI。
    AsyncToolWorker::ToolExecutor executor = nullptr;
    if (req.toolName == QStringLiteral("read_session_context")) {
        auto* sess = qobject_cast<ChatSession*>(parent());
        const QString projectChatDir = sess ? sess->projectChatDir() : QString();
        if (projectChatDir.isEmpty()) {
            ToolCallResult failed;
            failed.toolCallId = req.toolCallId;
            failed.originalIndex = req.originalIndex;
            failed.toolName = req.toolName;
            failed.error = QStringLiteral("Session context unavailable");
            _collector.addResult(req.originalIndex, failed);
            checkCompletion();
            return;
        }
        executor = [projectChatDir](const ToolCallRequest& r, QString& errOut) -> QString {
            return readSessionContextInDir(projectChatDir, r.args, errOut);
        };
    }

    // read_own_chat (Personal Agent): the calling bot reads its **own** saved
    // conversations in this project. Same main-thread snapshot rule as
    // read_session_context — capture the project chat dir and the caller's botId,
    // then scan/parse on the worker so a big project never stalls the UI.
    if (req.toolName == QStringLiteral("read_own_chat")) {
        auto* sess = qobject_cast<ChatSession*>(parent());
        const QString projectChatDir = sess ? sess->projectChatDir() : QString();
        const QString botId = sess ? sess->botId() : QString();
        if (projectChatDir.isEmpty()) {
            ToolCallResult failed;
            failed.toolCallId = req.toolCallId;
            failed.originalIndex = req.originalIndex;
            failed.toolName = req.toolName;
            failed.error = QStringLiteral("Own chat unavailable: not inside a project");
            _collector.addResult(req.originalIndex, failed);
            checkCompletion();
            return;
        }
        executor = [projectChatDir, botId](const ToolCallRequest& r, QString& errOut) -> QString {
            return readOwnChatInDir(projectChatDir, botId, r.args, errOut);
        };
    }

    auto* watcher = new QFutureWatcher<ToolCallResult>(this);
    watcher->setProperty("toolName", req.toolName);
    _activeWatchers.append(watcher);

    // 先连接信号再 setFuture，防止异步任务立即完成导致信号丢失
    // (QFutureWatcher 在 setFuture 时会同步发射 finished 若 future 已完成)
    connect(watcher, &QFutureWatcher<ToolCallResult>::finished,
            this, &ToolExecutionDispatcher::onAsyncToolFinished);

    QFuture<ToolCallResult> future = QtConcurrent::run(
        &AsyncToolWorker::executeInThreadWithExecutor,
        req,
        _fileToolEngine,
        _cancelFlag,
        AsyncToolWorker::kInfiniteWatchdogMs,   // 主代理: 工具看门狗不限制(编译等长任务)
        executor
    );
    watcher->setFuture(future);
}

// MCP 工具的异步派发：请求交给 MCPManager（它在自己的线程里与侧车 IPC），本对象只
// 等一个完成信号。此前这条路是 executeMCPTool → callMCPTool → callToolSync 的同步
// 调用：在 GUI 线程上开嵌套事件循环（QEventLoop::ExcludeUserInputEvents），工具执行
// 期间点击/键盘全部被丢弃 —— 即用户看到的"对话卡住"。
void ToolExecutionDispatcher::dispatchMCPAsync(const ToolCallRequest& req)
{
    // 直接调用（未经过 tool_search）也记入激活表：下一轮它继续出现在工具列表里，
    // 不会因为"本轮是模型凭记忆叫出来的"而在下一轮又消失。
    if (auto* sess = qobject_cast<ChatSession*>(parent()))
        sess->activateTool(req.toolName);
    if (_cancelFlag->loadRelaxed()) {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.error = QStringLiteral("CANCELLED");
        _collector.addResult(req.originalIndex, result);
        checkCompletion();
        return;
    }

    const int underscoreIdx = req.toolName.indexOf('_');
    const QString clientName = req.toolName.left(underscoreIdx);
    const QString bareToolName = req.toolName.mid(underscoreIdx + 1);

    Q_EMIT toolStarted(req.toolName);

    // 服务器已连接才发请求：与 executeMCPTool 的守卫一致，未连接直接给可读错误
    QJsonObject mcpStatus;
    QMetaObject::invokeMethod(_mcpManager, "getMCPServerStatus",
        Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, mcpStatus),
        Q_ARG(QString, clientName));
    if (mcpStatus.value("status").toString() != "connected") {
        finishMCPTool(req, QString(),
            QStringLiteral("MCP server '%1' is not connected (status: %2)")
                .arg(clientName, mcpStatus.value("status").toString()),
            QJsonArray());
        return;
    }

    const QString requestId = QStringLiteral("mcp_%1").arg(++_mcpSeq);
    _mcpPendingRequests.insert(requestId, req);

    const bool dispatched = QMetaObject::invokeMethod(_mcpManager, "callMCPToolAsync",
        Qt::QueuedConnection,
        Q_ARG(QString, requestId), Q_ARG(QString, clientName),
        Q_ARG(QString, bareToolName), Q_ARG(QJsonObject, req.args));
    if (dispatched)
        return;

    // 没有这个 invokable（旧版 MCPManager）：退回同步实现，行为与改动前一致
    _mcpPendingRequests.remove(requestId);
    QString resultOut;
    QString errorOut;
    QJsonArray images;
    executeMCPTool(req.toolName, req.args, resultOut, errorOut, &images);
    finishMCPTool(req, resultOut, errorOut, images);
}

// MCP 工具唯一收口：异步回调与同步回退共用，保证进 collector 的路径只有一条。
void ToolExecutionDispatcher::finishMCPTool(const ToolCallRequest& req, const QString& resultOut,
                                            const QString& errorOut, const QJsonArray& images)
{
    ToolCallResult result;
    result.toolCallId = req.toolCallId;
    result.toolName = req.toolName;
    result.originalIndex = req.originalIndex;
    result.result = resultOut;
    result.error = errorOut;
    result.images = images;
    // 与 dispatchSync/dispatchAsync 一致：取消后回传的结果不再进入会话历史
    if (_cancelFlag->loadRelaxed()) {
        result.error = QStringLiteral("CANCELLED");
        result.result.clear();
    }
    redactResultSecrets(result);
    _collector.addResult(req.originalIndex, result);
    Q_EMIT toolResultReady(req.originalIndex, result);
    checkCompletion();
}

void ToolExecutionDispatcher::onMCPToolCallFinished(const QString& requestId, const QJsonObject& result)
{
    auto it = _mcpPendingRequests.find(requestId);
    if (it == _mcpPendingRequests.end()) return;  // 本轮已取消/已清空：丢弃迟到结果
    const ToolCallRequest req = it.value();
    _mcpPendingRequests.erase(it);

    QString resultOut;
    QString errorOut;
    QJsonArray images;
    parseMCPResult(result, resultOut, errorOut, &images);
    finishMCPTool(req, resultOut, errorOut, images);
}

bool ToolExecutionDispatcher::isMCPToolName(const QString& toolName) const
{
    if (!_mcpManager) return false;
    const int underscoreIdx = toolName.indexOf('_');
    if (underscoreIdx <= 0 || underscoreIdx >= toolName.length() - 1) return false;
    QJsonObject status;
    if (!QMetaObject::invokeMethod(_mcpManager, "getMCPServerStatus",
            Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, status),
            Q_ARG(QString, toolName.left(underscoreIdx)))) {
        return false;
    }
    return !status.isEmpty();
}

void ToolExecutionDispatcher::parseMCPResult(const QJsonObject& mcpResult, QString& resultOut,
                                             QString& errorOut, QJsonArray* imagesOut)
{
    // 空结果保护
    if (mcpResult.isEmpty()) {
        errorOut = QStringLiteral("MCP tool returned empty result");
        return;
    }

    if (mcpResult.value("success").toBool()) {
        const QJsonValue res = mcpResult.value("result");
        const QJsonObject callResult = res.isObject() ? res.toObject() : QJsonObject();
        const QJsonArray contents = callResult.value("content").toArray();
        if (!contents.isEmpty()) {
            // MCP CallToolResult: 解析 content 数组，文本拼入 resultOut，image 收集到 imagesOut
            QString textParts;
            QJsonArray imgs;
            for (const auto& c : contents) {
                const QJsonObject item = c.toObject();
                const QString t = item.value("type").toString();
                if (t == "text")
                    textParts += item.value("text").toString();
                else if (t == "image") {
                    QJsonObject img;
                    img["data"] = item.value("data").toString();
                    img["mimeType"] = item.value("mimeType").toString();
                    if (!img.value("data").toString().isEmpty())
                        imgs.append(img);
                }
            }
            resultOut = textParts;
            if (resultOut.isEmpty() && !imgs.isEmpty())
                resultOut = QStringLiteral("(image content)");
            if (imagesOut) *imagesOut = imgs;
        } else if (res.isObject()) {
            resultOut = QString::fromUtf8(QJsonDocument(res.toObject()).toJson(QJsonDocument::Compact));
        } else if (res.isArray()) {
            resultOut = QString::fromUtf8(QJsonDocument(QJsonArray(res.toArray())).toJson(QJsonDocument::Compact));
        } else {
            resultOut = res.toString();
        }
    } else {
        errorOut = mcpResult.value("error").toString();
        if (errorOut.isEmpty())
            errorOut = QStringLiteral("MCP tool call failed");
    }
}

void ToolExecutionDispatcher::dispatchInteractive(const ToolCallRequest& req)
{
    if (_cancelFlag->loadRelaxed()) {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.error = QStringLiteral("CANCELLED");
        _collector.addResult(req.originalIndex, result);
        checkCompletion();
        return;
    }

    // 群成员隐藏会话（Personal Agent · Phase 2 §4）：群里没有"提问卡"这个落点 ——
    // DS Bot 同口径，成员有问题就写在正文里问。getToolsForCurrentAgent 已经把
    // ask_user / question 摘掉了，这里兜住旧会话残留的工具表和硬调：回一条工具错误让它改口。
    //
    // 权限确认类（bash / external_directory / request_secret / mcp_local_exec / doom_loop）
    // **照常挂起**：那些是需要用户拍板的操作，不能替用户答应。确认卡是 App 级浮层
    //（OutsideDirConfirmDialog），群视图下同样可见；提问/密钥卡由 GroupChatView 复用
    // 主聊天那条全量队列渲染。所以人在群里当场就能答，不再有"看不见的弹窗卡住轮次"。
    if (req.toolName == QStringLiteral("question")) {
        const auto* groupSess = qobject_cast<ChatSession*>(parent());
        if (groupSess && !groupSess->groupId().isEmpty()) {
            ToolCallResult result;
            result.toolCallId = req.toolCallId;
            result.originalIndex = req.originalIndex;
            result.error = QStringLiteral(
                "question is unavailable while speaking in a group round: a group round has no "
                "prompt card to ask the user (the user is looking at the room, not at this "
                "session). Put the question in your reply instead — the user answers in the room.");
            _collector.addResult(req.originalIndex, result);
            Q_EMIT toolResultReady(req.originalIndex, result);
            checkCompletion();
            return;
        }
    }

    PendingInteractionContext ctx;
    // 修复 BUG-20：interactionId 加会话前缀——宿主 _interactionDispatcher 按 id 路由，
    // 两会话生成相同 toolCallId 时会互相覆盖导致弹窗确认错会话
    const auto* sess = qobject_cast<ChatSession*>(parent());
    ctx.interactionId = (sess ? sess->id() + QStringLiteral(":") : QString()) + req.toolCallId;
    ctx.suspendedToolCall = req;
    ctx.timeoutTimestamp = QDateTime::currentMSecsSinceEpoch() + 600000;

    if (req.toolName == QStringLiteral("question")) {
        ctx.interactionType = InteractionType::Question;
        ctx.questionId = req.toolCallId;
        {
            const QJsonValue qv = req.args.value(QStringLiteral("question"));
            if (qv.isString())
                ctx.questionText = qv.toString();
            else if (qv.isObject())
                ctx.questionText = qv.toObject().value(QStringLiteral("question")).toString(QStringLiteral("(invalid question payload)"));
            else
                ctx.questionText.clear();
        }
        {
            const QJsonValue qv = req.args.value(QStringLiteral("choices"));
            QJsonArray arr = qv.isArray() ? qv.toArray() : QJsonArray();
            QJsonArray normalized;
            for (const QJsonValue& v : arr) {
                if (v.isString())
                    normalized.append(v.toString());
                else if (v.isObject()) {
                    const QJsonObject o = v.toObject();
                    QString s = o.value(QStringLiteral("label")).toString();
                    if (s.isEmpty()) s = o.value(QStringLiteral("description")).toString();
                    if (s.isEmpty()) s = o.value(QStringLiteral("value")).toString();
                    if (s.isEmpty()) s = v.toString();
                    if (!s.isEmpty()) normalized.append(s);
                }
            }
            ctx.questionChoices = normalized;
        }
        ctx.questionAllowEmpty = req.args[QStringLiteral("allow_empty")].toBool(false);
    } else if (req.toolName == QStringLiteral("request_secret")) {
        // Phase 3 §3: the model asked for a credential. The card collects the value on
        // the frontend; it never travels back through the tool result (see
        // onInteractionResolved) and never enters history / memory / provider requests.
        ctx.interactionType = InteractionType::SecretCard;
        ctx.secretName = req.args.value(QStringLiteral("name")).toString().trimmed().toUpper();
        ctx.secretReason = req.args.value(QStringLiteral("reason")).toString();
    } else if (req.args.contains(QStringLiteral("_permissionRequest"))) {
        QString permName = req.args[QStringLiteral("_permissionName")].toString();

        if (permName == QStringLiteral("external_directory")) {
            // OpenCode-compatible external_directory permission
            ctx.interactionType = InteractionType::OutsideDirConfirm;
            ctx.outsideDirPath = req.args[QStringLiteral("_permissionPattern")].toString();
            ctx.outsideDirOperation = QStringLiteral("external_directory");
        } else if (permName == QStringLiteral("bash")) {
            // OpenCode-compatible bash permission
            ctx.interactionType = InteractionType::BashConfirm;
            ctx.bashCommand = req.args[QStringLiteral("_permissionPattern")].toString();
        } else {
            // Generic permission (doom_loop, or file tool permission, etc.)
            ctx.interactionType = InteractionType::OutsideDirConfirm;
            ctx.outsideDirPath = req.args[QStringLiteral("_permissionPattern")].toString();
            ctx.outsideDirOperation = permName;
        }

        // Copy always pattern for approval persistence
        if (req.args.contains(QStringLiteral("_alwaysPattern")))
            ctx.suspendedToolCall.args[QStringLiteral("_alwaysPattern")] = req.args[QStringLiteral("_alwaysPattern")];
    } else {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.error = QStringLiteral("INTERNAL ERROR: Tool \"%1\" was dispatched as InteractiveBlocking without a valid interaction reason.").arg(req.toolName);
        _collector.addResult(req.originalIndex, result);
        Q_EMIT toolResultReady(req.originalIndex, result);
        checkCompletion();
        return;
    }

    // 修复 BUG-23：key 必须与 interactionId 一致（带会话前缀）——onInteractionResolved/
    // onInteractionTimedOut/onUserConfirmAlways 均按 interactionId 查找，无前缀写入必然 miss
    // → 确认后工具结果永不入 collector → 会话永久卡死
    _interactionIdToRequest[ctx.interactionId] = req;
    _waitManager->suspend(ctx);
}

void ToolExecutionDispatcher::dispatchConcurrentSubagent(const QList<ToolCallRequest>& taskRequests)
{
    Q_EMIT toolStarted(QStringLiteral("task"));
    _subagentGroup->launchAll(taskRequests, _launchCtx, _cancelFlag);
}

void ToolExecutionDispatcher::setSubagentMaxConcurrent(int n)
{
    if (_subagentGroup)
        _subagentGroup->setMaxConcurrent(n);
}

bool ToolExecutionDispatcher::isSubagentRunning(quintptr sessionKey) const
{
    return _subagentGroup && _subagentGroup->isSubagentRunning(sessionKey);
}

// ── Async / Interaction handlers ────────────────────────────────────

void ToolExecutionDispatcher::onAsyncToolFinished()
{
    auto* watcher = static_cast<QFutureWatcher<ToolCallResult>*>(sender());
    if (!watcher) return;

    const bool asyncInputTool =
        isComputerUseInputTool(watcher->property("toolName").toString());

    if (watcher->isCanceled()) {
        ToolCallResult result;
        result.toolCallId = QStringLiteral("call_cancelled");
        result.originalIndex = -1;
        result.error = QStringLiteral("CANCELLED");
        _collector.addResult(result.originalIndex, result);
        Q_EMIT toolResultReady(result.originalIndex, result);
    } else {
        ToolCallResult result = watcher->result();
        // wait 结束后补截状态截图（wait 在工作线程睡眠，截屏须回主线程做；
        // 模型等待后立即拿到最新画面，无需再调 screenshot 轮询"加载完没有"）；
        // uia_action 等异步输入工具同理：动作已改变目标应用状态，回传最新画面供验证。
        if ((result.toolName == QLatin1String("wait") || asyncInputTool)
            && (!_chatDialog || _chatDialog->currentModelIsMultimodal()))
            attachPostActionState(result.toolName, result);
        redactResultSecrets(result);
        _collector.addResult(result.originalIndex, result);
        Q_EMIT toolResultReady(result.originalIndex, result);
    }

    // 与 dispatchAsync 的 pushActivity 成对（取消分支也要 pop，否则提示条常驻）
    if (asyncInputTool)
        ComputerUseIndicator::popActivity();

    _activeWatchers.removeOne(watcher);
    watcher->deleteLater();
    checkCompletion();
}

void ToolExecutionDispatcher::onInteractionResolved(const QString& interactionId,
                                                      const QVariant& response)
{
    auto it = _interactionIdToRequest.find(interactionId);
    if (it == _interactionIdToRequest.end())
        return;

    ToolCallRequest req = it.value();
    _interactionIdToRequest.erase(it);

    if (req.toolName == QStringLiteral("question")) {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.result = response.toString();
        _collector.addResult(req.originalIndex, result);
        Q_EMIT toolResultReady(req.originalIndex, result);
        checkCompletion();
        return;
    }

    if (req.toolName == QStringLiteral("request_secret")) {
        // The card's answer is the secret itself. Store it and hand the model a receipt
        // that names the secret and its env var — the VALUE must never reach the tool
        // result, because results are persisted to history and replayed to the provider
        // on every later request.
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;

        const QString name = req.args.value(QStringLiteral("name")).toString().trimmed();
        // Envelope: {"value":"...","allBots":bool}. A bare string is accepted as the value
        // with the default (bot-only) scope, so older/other senders keep working.
        QString value = response.toString();
        bool allBots = false;
        {
            const QJsonDocument doc = QJsonDocument::fromJson(value.toUtf8());
            if (doc.isObject()) {
                const QJsonObject o = doc.object();
                allBots = o.value(QStringLiteral("allBots")).toBool(false);
                value = o.value(QStringLiteral("value")).toString();
            }
        }

        auto* sess = qobject_cast<ChatSession*>(parent());
        const QString botId = sess ? sess->botId() : QString();
        if (value.isEmpty()) {
            result.error = QStringLiteral("User did not provide the secret \"%1\". Ask them for a different way to proceed, or continue without it.").arg(name);
        } else {
            QString err;
            if (!SecretStore::self()->save(name, value, botId,
                                           allBots ? QStringLiteral("all_bots") : QString(),
                                           &err)) {
                result.error = err.isEmpty() ? QStringLiteral("Failed to store the secret.") : err;
            } else {
                result.result = QStringLiteral(
                    "Secret \"%1\" is now stored and available to your bash calls as $%2. "
                    "The value itself is never shown to you or written into this conversation.")
                    .arg(name, SecretStore::envNameFor(name));
            }
        }
        value.fill(QLatin1Char('\0'));   // best-effort scrub of the local copy
        _collector.addResult(req.originalIndex, result);
        Q_EMIT toolResultReady(req.originalIndex, result);
        checkCompletion();
        return;
    }

    bool accepted = response.toBool();
    if (!accepted) {
        ToolCallResult result;
        result.toolCallId = req.toolCallId;
        result.originalIndex = req.originalIndex;
        result.error = QStringLiteral("User rejected the operation");
        _collector.addResult(req.originalIndex, result);
        Q_EMIT toolResultReady(req.originalIndex, result);
        checkCompletion();
        return;
    }

    // User accepted - handle approval persistence
    if (req.args.contains(QStringLiteral("_permissionRequest"))) {
        // 用户允许 doom_loop：允许 = 本轮循环豁免。清空调度器 3 次窗口避免下一轮
        // 同参数调用立刻再弹窗；发信号让上层（流控制器 20 次窗口）同步重置，
        // 否则用户每轮都点允许仍会在 20 次后被 detectDoomLoop 硬杀。
        if (req.args.value(QStringLiteral("_permissionName")).toString()
            == QStringLiteral("doom_loop")) {
            _recentToolCalls.clear();
            Q_EMIT doomLoopExempted();
        }
        if (req.args.contains(QStringLiteral("_alwaysAllow"))) {
            QString permName = req.args[QStringLiteral("_permissionName")].toString();
            QString patternData = req.args[QStringLiteral("_alwaysPattern")].toString();
            if (!patternData.isEmpty()) {
                // 支持多行格式：每行一个模式，分别添加为独立规则
                const auto lines = patternData.split(QLatin1Char('\n'));
                for (const auto& p : lines) {
                    QString trimmed = p.trimmed();
                    if (!trimmed.isEmpty())
                        _permissionEngine.addApprovedRule({permName, trimmed, PermissionAction::Allow});
                }
            }
        }

        req.args.remove(QStringLiteral("_permissionRequest"));
        req.args.remove(QStringLiteral("_permissionName"));
        req.args.remove(QStringLiteral("_permissionPattern"));
        req.args.remove(QStringLiteral("_alwaysPattern"));
        req.args.remove(QStringLiteral("_alwaysAllow"));
        req.strategy = _registry->lookup(req.toolName);
        switch (req.strategy) {
        case ExecutionStrategy::AsyncWorkerThread:
            dispatchAsync(req); break;
        case ExecutionStrategy::ConcurrentSubagent:
            dispatchConcurrentSubagent({req}); break;
        default:
            dispatchSync(req); break;
        }
        return;
    }

    req.strategy = ExecutionStrategy::AsyncWorkerThread;
    dispatchAsync(req);
}

void ToolExecutionDispatcher::onInteractionTimedOut(const QString& interactionId)
{
    auto it = _interactionIdToRequest.find(interactionId);
    if (it == _interactionIdToRequest.end())
        return;

    ToolCallRequest req = it.value();
    _interactionIdToRequest.erase(it);

    ToolCallResult result;
    result.toolCallId = req.toolCallId;
    result.originalIndex = req.originalIndex;
    result.error = QStringLiteral("User did not respond within timeout");
    _collector.addResult(req.originalIndex, result);
    Q_EMIT toolResultReady(req.originalIndex, result);
    checkCompletion();
}

void ToolExecutionDispatcher::onSubagentFinished(int originalIndex, const ToolCallResult& result)
{
    _collector.addResult(originalIndex, result);
    Q_EMIT toolResultReady(originalIndex, result);
    Q_EMIT subagentFinished(originalIndex, result);
    checkCompletion();
}

void ToolExecutionDispatcher::checkCompletion()
{
    if (_collector.isComplete() && !_collector.wasEmitted()) {
        _collector.markEmitted();
        QJsonArray toolResults = _collector.collectOrderedResults();
        Q_EMIT allToolCallsCompleted(_assistantToolCalls, toolResults);
    }
}

// ─── Tool classification ───────────────────────────────────────────

bool ToolExecutionDispatcher::isNodeToolName(const QString& name)
{
    static const QSet<QString> nodeTools = {
        QStringLiteral("list_models"), QStringLiteral("get_model_params"),
        QStringLiteral("get_node_params"), QStringLiteral("get_viewport"),
        QStringLiteral("list_nodes"), QStringLiteral("create_node"),
        QStringLiteral("connect_nodes"), QStringLiteral("set_node_param"),
        QStringLiteral("move_node"), QStringLiteral("search_models"),
        QStringLiteral("validate_flow"), QStringLiteral("get_flow_template"),
        QStringLiteral("auto_layout"), QStringLiteral("get_connection_rules"),
        QStringLiteral("list_nodes_with_routes"), QStringLiteral("get_node_doc"),
        QStringLiteral("delete_node"), QStringLiteral("get_flow_schema"),
        QStringLiteral("save_flow"), QStringLiteral("new_flow"),
        QStringLiteral("list_scripts"), QStringLiteral("get_script_detail"),
        QStringLiteral("create_function"), QStringLiteral("create_function_block"),
        QStringLiteral("load_image"), QStringLiteral("test_flow"),
        QStringLiteral("flow_catalog"), QStringLiteral("flow_read"),
        QStringLiteral("flow_check"), QStringLiteral("flow_build"),
        QStringLiteral("flow_run")
    };
    return nodeTools.contains(name);
}

#ifndef STANDALONE_AI
bool ToolExecutionDispatcher::executeNodeTool(const QString& toolName,
                                                const QJsonObject& args,
                                                QString& resultOut,
                                                QString& errorOut)
{
    if (!_nodeToolEngine) {
        errorOut = QStringLiteral("NodeToolEngine not available");
        return false;
    }
    if (toolName == QStringLiteral("list_models"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->getAvailableModels()).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("get_model_params"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->getModelParams(
            args.value(QStringLiteral("model_name")).toString())).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("get_node_params"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->getNodeParams(
            args.value(QStringLiteral("node_id")).toString())).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("get_viewport"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->getViewport()).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("list_nodes"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->listNodes()).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("create_node"))
        resultOut = _nodeToolEngine->executeCreateNode(args, errorOut);
    else if (toolName == QStringLiteral("connect_nodes"))
        resultOut = _nodeToolEngine->executeConnectNodes(args, errorOut);
    else if (toolName == QStringLiteral("set_node_param"))
        resultOut = _nodeToolEngine->executeSetNodeParam(args, errorOut);
    else if (toolName == QStringLiteral("move_node"))
        resultOut = _nodeToolEngine->executeMoveNode(args, errorOut);
    else if (toolName == QStringLiteral("delete_node"))
        resultOut = _nodeToolEngine->executeDeleteNode(args, errorOut);
    else if (toolName == QStringLiteral("search_models"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->searchModels(
            args.value(QStringLiteral("keyword")).toString())).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("validate_flow"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->validateFlow()).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("get_flow_template"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->getFlowTemplate(
            args.value(QStringLiteral("template_name")).toString())).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("auto_layout"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->autoLayout()).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("get_connection_rules"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->getConnectionRules(
            args.value(QStringLiteral("port_type")).toString())).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("list_nodes_with_routes"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->listNodesWithRoutes()).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("get_node_doc"))
        resultOut = _nodeToolEngine->getNodeDoc(args.value(QStringLiteral("save_name")).toString());
    else if (toolName == QStringLiteral("get_flow_schema"))
        resultOut = QString::fromUtf8(QJsonDocument(_nodeToolEngine->getFlowSchema(
            args.value(QStringLiteral("flow_file_path")).toString())).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("save_flow"))
        resultOut = _nodeToolEngine->executeSaveFlow(args, errorOut);
    else if (toolName == QStringLiteral("new_flow"))
        resultOut = _nodeToolEngine->executeNewFlow(args, errorOut);
    else if (toolName == QStringLiteral("list_scripts"))
        resultOut = _nodeToolEngine->executeListScripts(args, errorOut);
    else if (toolName == QStringLiteral("get_script_detail"))
        resultOut = _nodeToolEngine->executeGetScriptDetail(args, errorOut);
    else if (toolName == QStringLiteral("create_function"))
        resultOut = _nodeToolEngine->executeCreateFunction(args, errorOut);
    else if (toolName == QStringLiteral("create_function_block"))
        resultOut = _nodeToolEngine->executeCreateFunctionBlock(args, errorOut);
    else if (toolName == QStringLiteral("load_image"))
        resultOut = _nodeToolEngine->executeLoadImage(args, errorOut);
    else if (toolName == QStringLiteral("test_flow"))
        resultOut = _nodeToolEngine->executeTestFlow(args, errorOut);
    // 流程源码(IR)工具: 纯文件级编译, 与场景无关, 走同一份 FlowCompiler
    else if (toolName == QStringLiteral("flow_catalog"))
        resultOut = QString::fromUtf8(QJsonDocument(FlowSourceTools::catalog(args)).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("flow_read"))
        resultOut = QString::fromUtf8(QJsonDocument(FlowSourceTools::read(args)).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("flow_check"))
        resultOut = QString::fromUtf8(QJsonDocument(FlowSourceTools::check(args)).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("flow_build"))
        resultOut = QString::fromUtf8(QJsonDocument(FlowSourceTools::build(args)).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("flow_run"))
        resultOut = _nodeToolEngine->executeFlowRun(args, errorOut);
    else
        resultOut = QStringLiteral("{}");
    return errorOut.isEmpty();
}
#else
bool ToolExecutionDispatcher::executeNodeTool(const QString& toolName,
                                                const QJsonObject& args,
                                                QString& resultOut,
                                                QString& errorOut)
{
    // 独立助手没有节点引擎，但 4 个 IR 工具只碰文件：走同一份 FlowSourceTools/编译器
    if (toolName == QStringLiteral("flow_catalog"))
        resultOut = QString::fromUtf8(QJsonDocument(FlowSourceTools::catalog(args)).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("flow_read"))
        resultOut = QString::fromUtf8(QJsonDocument(FlowSourceTools::read(args)).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("flow_check"))
        resultOut = QString::fromUtf8(QJsonDocument(FlowSourceTools::check(args)).toJson(QJsonDocument::Compact));
    else if (toolName == QStringLiteral("flow_build"))
        resultOut = QString::fromUtf8(QJsonDocument(FlowSourceTools::build(args)).toJson(QJsonDocument::Compact));
    else {
        errorOut = QStringLiteral("NodeToolEngine not available (STANDALONE_AI)");
        return false;
    }
    return errorOut.isEmpty();
}
#endif

bool ToolExecutionDispatcher::executeMCPTool(const QString& toolName,
                                              const QJsonObject& args,
                                              QString& resultOut,
                                              QString& errorOut,
                                              QJsonArray* imagesOut)
{
    if (!_mcpManager) return false;

    // MCP tools are named as "clientName_toolName" — check format
    const int underscoreIdx = toolName.indexOf('_');
    if (underscoreIdx <= 0 || underscoreIdx >= toolName.length() - 1) return false;

    const QString clientName = toolName.left(underscoreIdx);

    // Check if server is connected
    QJsonObject mcpStatus;
    if (!QMetaObject::invokeMethod(_mcpManager, "getMCPServerStatus",
            Qt::DirectConnection, Q_RETURN_ARG(QJsonObject, mcpStatus),
            Q_ARG(QString, clientName)) || mcpStatus.isEmpty()) {
        return false; // Not an MCP tool
    }
    if (mcpStatus.value("status").toString() != "connected") {
        errorOut = QStringLiteral("MCP server '%1' is not connected (status: %2)")
            .arg(clientName, mcpStatus.value("status").toString());
        return true;
    }

    // Synchronously call the MCP tool via the bridge
    QJsonObject mcpResult;
    try {
        if (!QMetaObject::invokeMethod(_mcpManager, "callMCPTool",
                Qt::DirectConnection,
                Q_RETURN_ARG(QJsonObject, mcpResult),
                Q_ARG(QString, clientName),
                Q_ARG(QString, toolName.mid(underscoreIdx + 1)),
                Q_ARG(QJsonObject, args))) {
            errorOut = QStringLiteral("Failed to invoke MCP tool method");
            return true;
        }
    } catch (const std::exception& e) {
        errorOut = QStringLiteral("MCP tool exception: ") + QString::fromLatin1(e.what());
        qWarning("MCP tool exception: %s", e.what());
        return true;
    } catch (...) {
        errorOut = QStringLiteral("MCP tool unknown exception");
        qWarning("MCP tool unknown exception");
        return true;
    }

    // 结果解析与异步路径共用同一份实现（parseMCPResult），避免两处解析漂移
    parseMCPResult(mcpResult, resultOut, errorOut, imagesOut);
    return true;
}


bool ToolExecutionDispatcher::executeToolSearch(const QJsonObject& args,
                                                QString& resultOut, QString& errorOut)
{
    auto* mcps = qobject_cast<MCPManager*>(_mcpManager);
    if (!mcps) {
        errorOut = QStringLiteral("tool_search: MCP tools are not available");
        return false;
    }

    const QString query = args.value(QStringLiteral("query")).toString().trimmed();
    int limit = args.value(QStringLiteral("limit")).toInt();
    if (limit <= 0) limit = 8;
    limit = qBound(1, limit, 20);

    auto* sess = qobject_cast<ChatSession*>(parent());
    // 与工具表组装时一致：辅助对话不套 per-bot 覆盖表（capabilityBotId() 同语义）
    const QString botId = (sess && !sess->isEphemeral()) ? sess->botId() : QString();
    const QJsonArray all = mcps->getToolList(botId);

    QJsonArray matched;
    QJsonArray activated;
    for (const auto& tv : all) {
        const QJsonObject tool = tv.toObject();
        const QString name = tool.value(QStringLiteral("name")).toString();
        const QString desc = tool.value(QStringLiteral("description")).toString();
        if (!query.isEmpty()
            && !name.contains(query, Qt::CaseInsensitive)
            && !desc.contains(query, Qt::CaseInsensitive))
            continue;
        matched.append(QJsonObject{{QStringLiteral("name"), name},
                                   {QStringLiteral("description"), desc}});
        activated.append(name);
        if (sess) sess->activateTool(name);
        if (matched.size() >= limit) break;
    }

    QJsonObject out;
    out[QStringLiteral("total_mcp_tools")] = all.size();
    out[QStringLiteral("activated")] = activated;
    out[QStringLiteral("tools")] = matched;
    out[QStringLiteral("hint")] = matched.isEmpty()
        ? QStringLiteral("No MCP tool matched. Try a broader keyword, or call tool_search "
                         "with an empty query to list the available tools.")
        : QStringLiteral("These tools are now available from the next turn. Call them by "
                         "the exact name shown above.");
    resultOut = QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
    return true;
}

bool ToolExecutionDispatcher::executeReadSessionContext(const QJsonObject& args,
                                                        QString& resultOut, QString& errorOut)
{
    // 同步兜底路径（策略改异步后正常不会走到）：dispatcher 的 parent() 就是发起会话
    // （与 buildSubagentLaunchContext 同一取法），按**本会话**的工程快照取目录
    auto* sess = qobject_cast<ChatSession*>(parent());
    if (!sess) {
        errorOut = QStringLiteral("Session context unavailable");
        return false;
    }
    resultOut = readSessionContextInDir(sess->projectChatDir(), args, errorOut);
    return errorOut.isEmpty();
}

bool ToolExecutionDispatcher::executeMemoryTool(const QString& toolName, const QJsonObject& args,
                                                QString& resultOut, QString& errorOut)
{
    // 记忆路径按**发起会话**解析（与 buildSystemPrompt / maybeAutoMaintainMemory 同源）：
    // dispatcher 的 parent() 就是 ChatSession；取不到时回落到派发时快照的 _projectDir，
    // 此时 bot 域不可用（跳过），global/project 仍可检索/写入。
    QString projectDir = _projectDir;
    QString botId;
    if (auto* sess = qobject_cast<ChatSession*>(parent())) {
        if (!sess->projectDir().isEmpty()) projectDir = sess->projectDir();
        botId = sess->botId();
    }

    MemoryScopePaths paths;
    paths.global  = MemoryMaintainer::memoryPathForScope(QStringLiteral("global"),  QString(), projectDir);
    paths.project = MemoryMaintainer::memoryPathForScope(QStringLiteral("project"), QString(), projectDir);
    paths.bot     = MemoryMaintainer::memoryPathForScope(QStringLiteral("bot"),     botId,     projectDir);
    // team 域（Personal Agent · Phase 2）：<userDataRoot>/team/MEMORY.md，全员共享，始终可用
    paths.team    = MemoryMaintainer::memoryPathForScope(QStringLiteral("team"),    QString(), projectDir);

    // team 写权限：只有主 bot 能改全员共享记忆（recall 读不受限）。DS Bot 同口径；
    // 非主 bot / 未绑定 bot 的会话被告知用 message_bot 转达给主 bot。
    const QString reqScope = args.value(QStringLiteral("scope")).toString().trimmed().toLower();
    if ((toolName == QStringLiteral("remember") || toolName == QStringLiteral("forget"))
        && reqScope == QStringLiteral("team")) {
        const BotDef* caller = nullptr;
        if (!botId.isEmpty())
            caller = BotRegistry::self()->find(botId);
        if (!caller || !caller->isMain) {
            errorOut = QStringLiteral(
                "The team memory is shared by every bot; only the Main Bot may change it. "
                "Tell a Main Bot with message_bot what the whole team should know.");
            return false;
        }
    }

    // Audit actor for journal.jsonl: "bot:<name>" when the session is bound to a
    // persona, else "tool" (MemoryToolEngine's fallback).
    QJsonObject argsWithActor = args;
    if (!botId.isEmpty()) {
        if (const BotDef* bot = BotRegistry::self()->find(botId)) {
            if (!bot->name.isEmpty())
                argsWithActor[QStringLiteral("_actor")] = QStringLiteral("bot:") + bot->name;
        }
    }

    return MemoryToolEngine::execute(toolName, argsWithActor, paths, resultOut, errorOut);
}

bool ToolExecutionDispatcher::executeBotTool(const QString& toolName, const QJsonObject& args,
                                             QString& resultOut, QString& errorOut)
{
    if (toolName == QStringLiteral("list_bots")) {
        const QList<BotDef> bots = BotRegistry::self()->bots();
        if (bots.isEmpty()) {
            resultOut = QStringLiteral("No bots are configured on this machine yet.");
            return true;
        }
        QStringList lines;
        lines << QStringLiteral("Bots on the team (%1):").arg(bots.size());
        for (const BotDef& b : bots) {
            QString line = QStringLiteral("- %1").arg(b.name);
            if (!b.displayName.isEmpty() && b.displayName != b.name)
                line += QStringLiteral(" (%1)").arg(b.displayName);
            if (!b.role.isEmpty())
                line += QStringLiteral(" - ") + b.role;
            if (b.isMain)
                line += QStringLiteral(" [main]");
            if (!b.modelName.isEmpty())
                line += QStringLiteral(" [model: %1]").arg(b.modelName);
            lines << line;
        }
        lines << QStringLiteral("Call message_bot with the exact name shown above.");
        resultOut = lines.join(QLatin1Char('\n'));
        return true;
    }

    if (toolName == QStringLiteral("create_bot")) {
        // create_bot (Personal Agent · Phase 4): grow the team from the conversation.
        // Only "name" is required; BotRegistry::createBot fills the rest (id, displayName
        // fallback, auto persona name/avatar, agentName default, createdAt) and is the
        // single writer, so validation/ uniqueness live in exactly one place.
        const QString name = args.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) {
            errorOut = QStringLiteral("create_bot requires \"name\" (3-32 letters, digits, '_' or '-')");
            return false;
        }

        BotDef def;
        def.name = name;
        def.role = args.value(QStringLiteral("role")).toString().trimmed();
        def.instructions = args.value(QStringLiteral("instructions")).toString().trimmed();
        def.displayName = args.value(QStringLiteral("display_name")).toString().trimmed();
        // 拟人化名称：模型给了就用，留空由 createBot 自动分配（与设置页表单同口径）
        def.personaName = args.value(QStringLiteral("persona_name")).toString().trimmed();
        // 技能集固定为通用助手：create_bot 不再接受 agent 参数，BotRegistry::createBot
        // 会统一落 "general"。
        def.modelName = args.value(QStringLiteral("model_name")).toString().trimmed();
        // 新 bot 的默认值 = "跟随会话默认"，不冻结：模型/思考档/技能集留空、外部目录权限
        // 落 'follow'，运行时由 AIChatDialog::applyBotDefaultsToSession 取主 Chief 对话的
        // **当前**值。好处是主对话以后换模型/改权限，这些 bot 自动跟上（旧实现是把创建
        // 瞬间的值快照进 BotDef，之后再也不动，等于悄悄脱离 Chief）。
        // 用户在设置页给某个 bot 显式指定模型/权限后，该 bot 才脱离跟随（显式值永远优先）。
        def.autoAllowOutsideDir = QStringLiteral("follow");
        // work_dir（Batch 8）：bot 的默认工作目录。空 = 跟随工程；非空必须是存在的绝对目录。
        if (args.contains(QStringLiteral("work_dir"))) {
            bool ok = false;
            QString werr;
            const QString cleaned = MVBotWorkDir::clean(
                args.value(QStringLiteral("work_dir")).toString(), ok, werr);
            if (!ok) {
                errorOut = QStringLiteral("create_bot: %1").arg(werr);
                return false;
            }
            def.workDir = cleaned;
        }
        // 新 bot 永不当主 bot：createBot 里 isMain=true 会把其他 bot 的主标记清掉，
        // 模型的创建请求不该有能力把 Chief 拉下主位（设主 bot 是设置页的决定）。
        def.isMain = false;

        const QString err = BotRegistry::self()->createBot(def);
        if (!err.isEmpty()) {
            errorOut = QStringLiteral("create_bot: %1").arg(err);
            return false;
        }

        // createBot 已发 botListChanged → 前端（设置页/侧栏团队面板/选择器）自动刷新，
        // 不需要在这里再推一次。
        const BotDef* created = BotRegistry::self()->findByName(name);
        // 回执明确"跟随"而不是"继承快照"：模型/思考档/技能集/文件权限都留空（= 跟随），
        // 只有权限落了 'follow' 哨兵值，所以这里直接按语义描述，不去回读 BotDef。
        QString inherited;
        if (created) {
            QStringList bits;
            if (created->modelName.isEmpty()) bits << QStringLiteral("model");
            if (created->agentName.isEmpty()) bits << QStringLiteral("skill set");
            bits << QStringLiteral("file permission");
            inherited = QStringLiteral(
                " It follows this conversation's current %1; change them here and the bot "
                "picks the new values up on its next turn until the user pins them in the "
                "settings page.").arg(bits.join(QStringLiteral(", ")));
        }
        resultOut = QStringLiteral(
            "Bot \"%1\" created%2.%3 It now appears in the sidebar team panel; you can "
            "message_bot it by name. Refinements (model, avatar, color, main flag) are "
            "available to the user in the settings page.")
            .arg(name,
                 created && !created->personaName.isEmpty()
                     ? QStringLiteral(" (persona name: %1)").arg(created->personaName)
                     : QString(),
                 inherited);
        return true;
    }

    // Caller identity for the bot-management tools: the originating session's bot,
    // falling back to the default bot for unbound chats (same rule as message_bot).
    auto resolveCaller = [this]() -> const BotDef* {
        if (auto* sess = qobject_cast<ChatSession*>(parent())) {
            if (!sess->botId().isEmpty())
                if (const BotDef* b = BotRegistry::self()->find(sess->botId()))
                    return b;
        }
        return BotRegistry::self()->defaultBot();
    };

    if (toolName == QStringLiteral("update_bot")) {
        // update_bot (Personal Agent): a bot may edit itself; only the Main Bot may edit
        // another bot. The write goes through BotRegistry::updateBot (single writer).
        const BotDef* caller = resolveCaller();
        if (!caller) {
            errorOut = QStringLiteral("update_bot: this chat has no bot identity to edit from");
            return false;
        }
        const QString rawName = args.value(QStringLiteral("name")).toString().trimmed();
        const bool isSelf = rawName.isEmpty()
            || rawName.compare(QStringLiteral("me"), Qt::CaseInsensitive) == 0
            || rawName == caller->name;
        const BotDef* target = isSelf ? caller : BotRegistry::self()->findByName(rawName);
        if (!target) {
            QStringList names;
            const QList<BotDef> bots = BotRegistry::self()->bots();
            for (const BotDef& b : bots) names << b.name;
            errorOut = QStringLiteral("update_bot: no bot named \"%1\". Available: %2")
                .arg(rawName, names.isEmpty() ? QStringLiteral("(none)") : names.join(QStringLiteral(", ")));
            return false;
        }
        if (!isSelf && !caller->isMain) {
            errorOut = QStringLiteral(
                "update_bot: only the Main Bot may change another bot (\"%1\" is not the main bot).")
                .arg(caller->name);
            return false;
        }

        BotDef updated = *target;
        QStringList changed;
        auto applyField = [&](const QString& key, QString& field, const QString& label) {
            if (!args.contains(key)) return;
            const QString v = args.value(key).toString().trimmed();
            if (v == field) return;
            field = v;
            changed << label;
        };
        applyField(QStringLiteral("role"), updated.role, QStringLiteral("role"));
        applyField(QStringLiteral("instructions"), updated.instructions, QStringLiteral("instructions"));
        applyField(QStringLiteral("display_name"), updated.displayName, QStringLiteral("display_name"));
        // 技能集固定为通用助手：update_bot 不再接受 agent_name，保持 BotDef 原值。
        applyField(QStringLiteral("model_name"), updated.modelName, QStringLiteral("model_name"));
        // work_dir（Batch 8）：需要专门校验（存在性/绝对路径），不走 applyField。
        if (args.contains(QStringLiteral("work_dir"))) {
            bool ok = false;
            QString werr;
            const QString cleaned = MVBotWorkDir::clean(
                args.value(QStringLiteral("work_dir")).toString(), ok, werr);
            if (!ok) {
                errorOut = QStringLiteral("update_bot: %1").arg(werr);
                return false;
            }
            if (cleaned != updated.workDir) {
                updated.workDir = cleaned;
                changed << QStringLiteral("work_dir");
            }
        }

        if (changed.isEmpty()) {
            resultOut = QStringLiteral("update_bot: nothing to do — pass at least one of role, "
                                       "instructions, display_name, model_name, work_dir.");
            return true;
        }

        const QString err = BotRegistry::self()->updateBot(updated);
        if (!err.isEmpty()) {
            errorOut = QStringLiteral("update_bot: %1").arg(err);
            return false;
        }
        resultOut = QStringLiteral("Bot \"%1\" updated (%2). Existing chats pick this up on their "
                                   "next turn; new chats apply the model / skill set from the start.")
            .arg(target->name, changed.join(QStringLiteral(", ")));
        return true;
    }

    if (toolName == QStringLiteral("stop_bot")) {
        // stop_bot (Personal Agent): Main Bot only. Stopping is non-blocking — it only
        // raises each running target session's cancel flag.
        const BotDef* caller = resolveCaller();
        if (!caller || !caller->isMain) {
            errorOut = QStringLiteral("stop_bot: only the Main Bot may stop a bot");
            return false;
        }
        const QString targetName = args.value(QStringLiteral("name")).toString().trimmed();
        const BotDef* target = BotRegistry::self()->findByName(targetName);
        if (!target) {
            QStringList names;
            const QList<BotDef> bots = BotRegistry::self()->bots();
            for (const BotDef& b : bots) names << b.name;
            errorOut = QStringLiteral("stop_bot: no bot named \"%1\". Available: %2")
                .arg(targetName, names.isEmpty() ? QStringLiteral("(none)") : names.join(QStringLiteral(", ")));
            return false;
        }
        if (target->id == caller->id) {
            errorOut = QStringLiteral("stop_bot: refusing to stop yourself; use the stop button in the UI.");
            return false;
        }
        // 群里的活动回合必须先走状态机，不能只 abort 会话：成员的回合被 abort 后会以**失败**
        // 收尾（maybeAdvanceGroupRound(failed=true)），状态机随即给群主记一条「没能发言」并把它
        // 叫醒 —— 群主按失败处理，往往把它重新派一遍，用户看到的就是"按了停止，它又开工了"。
        // stopMemberTurn 把槽位记成 stopped（不是 failed）、清掉它排队的直达消息、并且不产生
        // 失败事件，宿主那一侧再经 groupMemberTurnStopped 强制收尾会话（同 delete_bot 口径）。
        QStringList rooms;
        for (const GroupDef& g : GroupChatController::self()->groups()) {
            if (!g.members.contains(target->id)) continue;
            // 同一成员本轮可能因 @ 接力占多个槽；有上限地逐个停，避免状态机反复给出
            // "还有活动槽"时死循环。
            for (int guard = 0; guard < 8; ++guard) {
                if (!GroupChatController::self()->stopMemberTurn(g.id, target->id, nullptr)) break;
                if (!rooms.contains(g.name)) rooms << g.name;
            }
        }
        // 群外的回合（1:1、子代理等）照旧只抬停止位：非阻塞，回合自己收尾。
        const int stopped = _chatDialog ? _chatDialog->stopBotSessions(target->id) : 0;
        if (rooms.isEmpty() && stopped == 0) {
            resultOut = QStringLiteral("Bot \"%1\" has no running turn right now.").arg(target->name);
            return true;
        }
        QStringList parts;
        if (!rooms.isEmpty())
            parts << QStringLiteral("group turn stopped in %1 room(s): %2")
                         .arg(rooms.size()).arg(rooms.join(QStringLiteral(", ")));
        if (stopped > 0)
            parts << QStringLiteral("%1 other running turn(s) stopped").arg(stopped);
        resultOut = QStringLiteral("Stopped bot \"%1\" — %2.")
            .arg(target->name, parts.join(QStringLiteral("; ")));
        return true;
    }

    if (toolName == QStringLiteral("delete_bot")) {
        // delete_bot (Personal Agent): Chief only. Irreversible, and it reaches well past
        // bots.json — group membership, the bot's hidden group sessions, every chat bound to
        // it and its pending inbox queue all go with it (BotRegistry::removeBot emits
        // botRemoved / botListChanged; GroupChatController prunes the rooms, AIChatDialog
        // deletes the chats).
        const BotDef* caller = resolveCaller();
        if (!caller || !caller->isMain) {
            errorOut = QStringLiteral(
                "delete_bot: only the Main Bot (Chief) may delete a bot (\"%1\" is not the main bot).")
                .arg(caller ? caller->name : QStringLiteral("unknown"));
            return false;
        }
        const QString targetName = args.value(QStringLiteral("name")).toString().trimmed();
        if (targetName.isEmpty()) {
            errorOut = QStringLiteral("delete_bot requires \"name\" (call list_bots first)");
            return false;
        }
        const BotDef* target = BotRegistry::self()->findByName(targetName);
        if (!target && targetName.startsWith(QStringLiteral("bot_")))
            target = BotRegistry::self()->find(targetName);
        if (!target) {
            QStringList names;
            for (const BotDef& b : BotRegistry::self()->bots()) names << b.name;
            errorOut = QStringLiteral("delete_bot: no bot named \"%1\". Available: %2")
                .arg(targetName, names.isEmpty() ? QStringLiteral("(none)")
                                                 : names.join(QStringLiteral(", ")));
            return false;
        }
        if (target->id == caller->id || target->isMain) {
            errorOut = QStringLiteral(
                "delete_bot: refusing to delete the Main Bot — set another bot as main first.");
            return false;
        }
        const QString targetId = target->id;
        const QString targetLabel = target->personaName.isEmpty() ? target->name : target->personaName;
        // 1) 先把它在群里的活动回合停掉（此刻它还认得名字，房间提示可读；反复调用直到没有
        //    活动槽 —— 同一成员本轮可能因 @ 接力占多个槽）。
        QStringList rooms;
        for (const GroupDef& g : GroupChatController::self()->groups()) {
            if (!g.members.contains(targetId)) continue;
            rooms << g.name;
            // 同一成员本轮可能因 @ 接力占多个槽；有上限地逐个停，避免任何意外让其
            // 状态机反复给出"还有活动槽"时死循环。
            for (int guard = 0; guard < 8; ++guard) {
                if (!GroupChatController::self()->stopMemberTurn(g.id, targetId, nullptr))
                    break;
            }
        }
        // 2) 它自己的会话里还在跑的回合抬停止位（removeBot 之后就没有会话归属了）。
        const int stopped = _chatDialog ? _chatDialog->stopBotSessions(targetId) : 0;
        // 3) 收件箱里等它来取的消息永远等不到了。
        BotMessageRouter::self()->dropInbox(targetId);
        // 4) 删身份（记忆归档 + botRemoved/botListChanged → 群成员摘除 + 聊天清理）。
        const QString err = BotRegistry::self()->removeBot(targetId);
        if (!err.isEmpty()) {
            errorOut = QStringLiteral("delete_bot: %1").arg(err);
            return false;
        }
        QStringList extras;
        if (!rooms.isEmpty())
            extras << QStringLiteral("removed from %1 group(s): %2")
                          .arg(rooms.size()).arg(rooms.join(QStringLiteral(", ")));
        if (stopped > 0)
            extras << QStringLiteral("%1 running turn(s) stopped").arg(stopped);
        resultOut = QStringLiteral(
            "Deleted bot \"%1\". Its chats were deleted with it and its memory was archived%2.")
            .arg(targetLabel,
                 extras.isEmpty() ? QString()
                                  : QStringLiteral("; ") + extras.join(QStringLiteral("; ")));
        return true;
    }

    if (toolName == QStringLiteral("list_ai_models")) {
        QJsonArray models;
        if (_chatDialog) {
            if (auto* cfg = _chatDialog->workspaceConfigManager())
                models = cfg->models();
        }
        if (models.isEmpty()) {
            resultOut = QStringLiteral("No AI models are configured yet. Add one in the settings page first.");
            return true;
        }
        QStringList lines;
        lines << QStringLiteral("AI models available (%1):").arg(models.size());
        for (const QJsonValue& v : models) {
            const QJsonObject m = v.toObject();
            const QString disp = m.value(QStringLiteral("name")).toString();
            const QString mid = m.value(QStringLiteral("model")).toString();
            const QString prov = m.value(QStringLiteral("provider")).toString();
            QString line = QStringLiteral("- %1").arg(disp.isEmpty() ? mid : disp);
            if (!prov.isEmpty()) line += QStringLiteral(" [%1]").arg(prov);
            if (!mid.isEmpty() && mid != disp) line += QStringLiteral(" (id: %1)").arg(mid);
            lines << line;
        }
        lines << QStringLiteral("Use the display name (the part before \" [provider]\") with "
                                "update_bot model_name or the settings page.");
        resultOut = lines.join(QLatin1Char('\n'));
        return true;
    }

    if (toolName == QStringLiteral("list_secrets")) {
        const BotDef* caller = resolveCaller();
        const QString botId = caller ? caller->id : QString();
        const QStringList names = SecretStore::self()->namesForBot(botId);
        if (names.isEmpty()) {
            resultOut = QStringLiteral("You have no secrets stored. Use request_secret to ask the "
                                       "user for one; it then appears here and as $SECRET_<NAME> in bash.");
            return true;
        }
        QStringList lines;
        lines << QStringLiteral("Secrets available to you (%1; values are never shown):").arg(names.size());
        for (const QString& n : names)
            lines << QStringLiteral("- %1  →  $%2").arg(n, SecretStore::envNameFor(n));
        lines << QStringLiteral("Reference them as the $SECRET_... variable in bash calls.");
        resultOut = lines.join(QLatin1Char('\n'));
        return true;
    }

    // message_bot
    const QString toName = args.value(QStringLiteral("to")).toString().trimmed();
    const QString text = args.value(QStringLiteral("message")).toString().trimmed();
    if (toName.isEmpty()) {
        errorOut = QStringLiteral("message_bot requires \"to\" (a bot name; call list_bots first)");
        return false;
    }
    if (text.isEmpty()) {
        errorOut = QStringLiteral("message_bot requires a non-empty \"message\"");
        return false;
    }

    const BotDef* target = BotRegistry::self()->findByName(toName);
    if (!target) {
        QStringList names;
        const QList<BotDef> bots = BotRegistry::self()->bots();
        for (const BotDef& b : bots)
            names << b.name;
        errorOut = QStringLiteral("message_bot: no bot named \"%1\". Available: %2")
            .arg(toName, names.isEmpty() ? QStringLiteral("(none)") : names.join(QStringLiteral(", ")));
        return false;
    }

    // Sender identity = the originating session's bot. 未绑定的普通任务回落默认 bot：
    // message_bot 是用户在会话里**显式发起**的跨 bot 通信，不是两种入口模式的隐含
    // 泄漏；没有发送者身份的话对方的回复无处可投递。若要求普通任务完全不能触达
    // bot 收件箱，删掉这个回落即可（发送方改为报 "no assistant persona to send from"）。
    QString fromBotId;
    ChatSession* callerSess = qobject_cast<ChatSession*>(parent());
    if (callerSess)
        fromBotId = callerSess->botId();
    if (fromBotId.isEmpty()) {
        if (const BotDef* d = BotRegistry::self()->defaultBot())
            fromBotId = d->id;
    }

    const BotDef* fromBot = fromBotId.isEmpty() ? nullptr : BotRegistry::self()->find(fromBotId);
    if (!fromBot) {
        errorOut = QStringLiteral("message_bot: this chat has no assistant persona to send from");
        return false;
    }

    BotInboxItem item;
    item.fromBotId = fromBot->id;
    item.fromBotName = fromBot->name;
    item.toBotId = target->id;
    item.text = text;
    // ── 回信路由（两条腿，都在这里填）────────────────────────────────────
    // ① replyToSessionId：对方的回信该寄回哪儿 —— 就是我此刻所在的会话。发送方永远
    //    知道自己的会话，所以这一条一定有效；不填的话收件方的回复只能"活动会话 →
    //    最近活跃"撞运气，十有八九落进另一个对话。
    // ② originSessionId：如果**这一条是在回信**（历史里最近一条来自目标 bot 的中继
    //    带了回信地址），就把它原样带回去 —— 收件方于是在当初提问的那个对话里醒来，
    //    而不是在它最近随手打开的那个对话里。
    // 群成员隐藏会话 / 辅助对话不是信箱宿主（宿主侧 isOneToOne 也会把它们判掉），
    // 从那里发出去的消息不带路由提示，回落到老规则。
    // 例外：辅助对话（ephemeral）仍算回信宿主 —— 用户就在那个面板里看着，reply_to
    // "user" 的答复必须能回到它的历史（宿主 deliverUserReplyToOrigin 会推 AuxChatBridge）。
    const bool mailBoxSession = callerSess && callerSess->groupId().isEmpty();
    if (mailBoxSession) {
        item.replyToSessionId = callerSess->id();
        item.originSessionId = replySessionFor(callerSess, target->id);
    }
    const QString replyTo = args.value(QStringLiteral("reply_to")).toString().trimmed().toLower();
    item.audienceUser = (replyTo == QStringLiteral("user"));
    // when "now" (default) steers a working target between its actions; "queue" waits for
    // its current work to finish. reply_to "user" always queues (the answer is the user's,
    // not a mid-task steer), matching DS Bot.
    const QString when = args.value(QStringLiteral("when")).toString().trimmed().toLower();
    if (!when.isEmpty() && when != QStringLiteral("now") && when != QStringLiteral("queue")) {
        errorOut = QStringLiteral("message_bot: \"when\" must be \"now\" or \"queue\"");
        return false;
    }
    item.steer = (when != QStringLiteral("queue")) && !item.audienceUser;
    // A reply continues the exchange this bot is currently answering (set when its
    // inbox was drained); a fresh message opens a new exchange inside deliver().
    item.exchangeId = BotMessageRouter::self()->currentExchangeFor(fromBot->id);

    const int unreadBefore = BotMessageRouter::self()->pendingCount(target->id);

    const QString err = BotMessageRouter::self()->deliver(item);
    if (!err.isEmpty()) {
        errorOut = err;
        return false;
    }

    const QString unreadNote = (unreadBefore > 0)
        ? QStringLiteral(" (%1 earlier unread message(s) still queued)").arg(unreadBefore)
        : QString();
    if (item.audienceUser) {
        // 回执必须诚实：没有回信地址（群成员隐藏会话 / 没有会话的引擎调用）时，答复
        // 只会留在目标 bot 自己的对话里，不会出现在发送方这里 — 不能承诺"直接回答用户"。
        resultOut = item.replyToSessionId.isEmpty()
            ? QStringLiteral("Message delivered to %1; it will answer in its own conversation "
                             "once its current work is done (this chat cannot receive the "
                             "reply).%2").arg(target->name, unreadNote)
            : QStringLiteral("Message delivered to %1; it will answer the user directly "
                             "once its current work is done.%2").arg(target->name, unreadNote);
    }
    else if (item.steer)
        resultOut = QStringLiteral("Message delivered to %1. If it is working, it reads your "
                                   "message at its next step and can change course, then replies "
                                   "to you later as a new message.%2").arg(target->name, unreadNote);
    else
        resultOut = QStringLiteral("Message queued for %1. It reads queued messages only after "
                                   "its current work is done, as a separate task, then replies "
                                   "to you later as a new message.%2").arg(target->name, unreadNote);
    return true;
}

bool ToolExecutionDispatcher::executeGroupTool(const QString& toolName, const QJsonObject& args,
                                               QString& resultOut, QString& errorOut)
{
    if (toolName == QStringLiteral("list_groups")) {
        // list_groups (Personal Agent · Phase 2 §4): the roster group_post addresses by name.
        const QList<GroupDef> groups = GroupChatController::self()->groups();
        if (groups.isEmpty()) {
            resultOut = QStringLiteral("No group chats exist yet. The user can create them in the "
                                       "Group view, or the Main Bot can create one with "
                                       "create_group; afterwards post with group_post.");
            return true;
        }
        QStringList lines;
        lines << QStringLiteral("Group chats (%1):").arg(groups.size());
        for (const GroupDef& g : groups) {
            QStringList names;
            for (const QString& id : g.members) {
                const BotDef* b = BotRegistry::self()->find(id);
                if (b) names << b->name;
            }
            QString line = QStringLiteral("- %1 [%2]").arg(g.name,
                g.mode == QLatin1String("everyone") ? QStringLiteral("everyone speaks")
                                                    : QStringLiteral("admin-led"));
            if (!g.notice.trimmed().isEmpty())
                line += QStringLiteral(" notice: \"%1\"").arg(g.notice.trimmed().left(80));
            line += QStringLiteral(" members: %1").arg(names.join(QStringLiteral(", ")));
            lines << line;
        }
        lines << QStringLiteral("Call group_post with the exact group name to start a round.");
        resultOut = lines.join(QLatin1Char('\n'));
        return true;
    }

    // 群管理工具（Personal Agent · Phase 2 §4）：create / update / delete / read_group_chat。
    // 调用者身份与会话绑定同规则（group_post / message_bot）：会话 bot，未绑定会话落默认 bot。
    const BotDef* caller = nullptr;
    if (auto* sess = qobject_cast<ChatSession*>(parent())) {
        if (!sess->botId().isEmpty())
            caller = BotRegistry::self()->find(sess->botId());
    }
    if (!caller) caller = BotRegistry::self()->defaultBot();

    // 按 name（不区分大小写）或 id 找群；找不到时把现有群名拼进错误里，方便模型纠错。
    auto resolveGroup = [](const QList<GroupDef>& gs, const QString& ref,
                           QString* err) -> const GroupDef* {
        for (const GroupDef& g : gs)
            if (g.id == ref || g.name.compare(ref, Qt::CaseInsensitive) == 0)
                return &g;
        if (err) {
            QStringList names;
            for (const GroupDef& g : gs) names << g.name;
            *err = names.isEmpty()
                ? QStringLiteral("no group chats exist yet")
                : QStringLiteral("no group named \"%1\". Available: %2")
                      .arg(ref, names.join(QStringLiteral(", ")));
        }
        return nullptr;
    };

    if (toolName == QStringLiteral("create_group")) {
        // DS Bot: "Only a Main Bot can create group chats." 成员按 bot 名精确解析；
        // 发起者自动入群并默认当 admin。群名缺省时用成员名拼（DS Bot "defaults to the
        // member names"）。
        if (!caller) {
            errorOut = QStringLiteral("create_group: this chat has no bot identity to create from");
            return false;
        }
        if (!caller->isMain) {
            errorOut = QStringLiteral(
                "create_group: only the Main Bot may create group chats (\"%1\" is not the main bot).")
                .arg(caller->name);
            return false;
        }
        const QJsonArray memberNames = args.value(QStringLiteral("members")).toArray();
        if (memberNames.isEmpty()) {
            errorOut = QStringLiteral(
                "create_group requires \"members\" (exact bot names; call list_bots first)");
            return false;
        }
        QStringList memberIds;
        QStringList unknown;
        for (const auto& v : memberNames) {
            const QString nm = v.toString().trimmed();
            if (nm.isEmpty()) continue;
            const BotDef* b = BotRegistry::self()->findByName(nm);
            if (!b) { unknown << nm; continue; }
            if (!memberIds.contains(b->id)) memberIds << b->id;
        }
        if (!unknown.isEmpty()) {
            errorOut = QStringLiteral("create_group: no bot named %1. Call list_bots for exact names.")
                .arg(MVGroupTools::unknownBotsMessage(unknown));
            return false;
        }
        if (!memberIds.contains(caller->id)) memberIds.prepend(caller->id);

        QString adminId = caller->id;
        const QString adminRef = args.value(QStringLiteral("admin")).toString().trimmed();
        if (!adminRef.isEmpty()) {
            const BotDef* ab = BotRegistry::self()->findByName(adminRef);
            if (!ab) {
                errorOut = QStringLiteral("create_group: no bot named \"%1\"").arg(adminRef);
                return false;
            }
            adminId = ab->id;
            if (!memberIds.contains(adminId)) memberIds << adminId;
        }

        auto labelOf = [](const QString& id) {
            const BotDef* b = BotRegistry::self()->find(id);
            if (!b) return id;
            return b->personaName.isEmpty() ? b->name : b->personaName;
        };
        QString name = args.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) {
            QStringList labels;
            for (const QString& id : memberIds) labels << labelOf(id);
            name = MVGroupTools::defaultGroupName(labels);
        }
        const QString notice = args.value(QStringLiteral("notice")).toString().trimmed();
        const QString mode = args.value(QStringLiteral("mode")).toString().trimmed();
        // 群的工作目录在建群时定死（用户建群表单给，或者这里给）。没给就取主 Bot 自己的
        // 会话目录 —— 那是用户已经给它指定的工作区，而不是"当时谁在前台"。
        QString workDir = args.value(QStringLiteral("workDir")).toString().trimmed();
        if (workDir.isEmpty()) {
            if (auto* sess = qobject_cast<ChatSession*>(parent()))
                workDir = sess->projectDir();
        }
        if (workDir.trimmed().isEmpty()) {
            errorOut = QStringLiteral(
                "create_group requires \"workDir\" (full path of the folder every member works in)");
            return false;
        }

        QString err;
        const QString gid = GroupChatController::self()->createGroup(name, memberIds, adminId,
                                                                     mode, workDir, &err);
        if (gid.isEmpty()) {
            errorOut = QStringLiteral("create_group: %1").arg(err);
            return false;
        }
        // 节奏（并行/串行）由 mode 决定，没有单独的 parallel 参数。
        const GroupDef* g = GroupChatController::self()->find(gid);
        QStringList labels;
        if (g) {
            for (const QString& id : g->members) labels << labelOf(id);
        }
        resultOut = QStringLiteral("Created group \"%1\" with %2; %3 leads it. "
                                   "Every member works in %4. "
                                   "Use group_post to start a discussion there.")
            .arg(g ? g->name : name, labels.join(QStringLiteral(", ")), labelOf(adminId),
                 g ? g->workDir : workDir);
        return true;
    }

    if (toolName == QStringLiteral("update_group")) {
        // DS Bot: the Main Bot may change anything; the group's own admin may edit the rest
        // (work_dir and admin are Main-Bot-only). MVAIChat 的群一定有一位 admin（validateGroup
        // 会取首个成员兜底），所以 "admin: none" 明确拒绝而不是静默改写。
        if (!caller) {
            errorOut = QStringLiteral("update_group: this chat has no bot identity to edit from");
            return false;
        }
        const QString ref = args.value(QStringLiteral("group")).toString().trimmed();
        if (ref.isEmpty()) {
            errorOut = QStringLiteral("update_group requires \"group\" (call list_groups first)");
            return false;
        }
        const QList<GroupDef> groups = GroupChatController::self()->groups();
        QString findErr;
        const GroupDef* g = resolveGroup(groups, ref, &findErr);
        if (!g) {
            errorOut = QStringLiteral("update_group: %1").arg(findErr);
            return false;
        }
        const bool isMain = caller->isMain;
        if (!isMain && caller->id != g->adminBotId) {
            errorOut = QStringLiteral(
                "update_group: only the Main Bot or \"%1\"'s admin may change it.").arg(g->name);
            return false;
        }

        QJsonObject patch;
        QStringList changes;
        if (args.contains(QStringLiteral("name"))) {
            patch[QStringLiteral("name")] = args.value(QStringLiteral("name")).toString().trimmed();
            changes << QStringLiteral("name");
        }
        if (args.contains(QStringLiteral("notice"))) {
            patch[QStringLiteral("notice")] = args.value(QStringLiteral("notice")).toString();
            changes << QStringLiteral("notice");
        }
        if (args.contains(QStringLiteral("mode"))) {
            patch[QStringLiteral("mode")] = args.value(QStringLiteral("mode")).toString().trimmed();
            changes << QStringLiteral("mode");
        }

        // 成员增删：把最终成员表整体交给 updateGroup（它是唯一的成员校验口径）。
        if (args.contains(QStringLiteral("add_members"))
            || args.contains(QStringLiteral("remove_members"))) {
            QStringList members = g->members;
            QStringList unknown;
            auto resolveInto = [&unknown](const QJsonArray& arr, QStringList& out) {
                for (const auto& v : arr) {
                    const QString nm = v.toString().trimmed();
                    if (nm.isEmpty()) continue;
                    const BotDef* b = BotRegistry::self()->findByName(nm);
                    if (!b) { unknown << nm; continue; }
                    out << b->id;
                }
            };
            QStringList addIds, removeIds;
            resolveInto(args.value(QStringLiteral("add_members")).toArray(), addIds);
            resolveInto(args.value(QStringLiteral("remove_members")).toArray(), removeIds);
            if (!unknown.isEmpty()) {
                errorOut = QStringLiteral("update_group: no bot named %1. Call list_bots for names.")
                    .arg(MVGroupTools::unknownBotsMessage(unknown));
                return false;
            }
            members = MVGroupTools::applyMemberChanges(members, addIds, removeIds);
            patch[QStringLiteral("members")] = QJsonArray::fromStringList(members);
            changes << QStringLiteral("members");
        }

        if (args.contains(QStringLiteral("admin"))) {
            if (!isMain) {
                errorOut = QStringLiteral(
                    "update_group: only the Main Bot may change a group's admin.");
                return false;
            }
            const QString ar = args.value(QStringLiteral("admin")).toString().trimmed();
            if (ar.isEmpty() || MVGroupTools::isNoAdminRef(ar)) {
                errorOut = QStringLiteral(
                    "update_group: groups in this app always have an admin; name a member instead.");
                return false;
            }
            const BotDef* ab = BotRegistry::self()->findByName(ar);
            if (!ab) {
                errorOut = QStringLiteral("update_group: no bot named \"%1\"").arg(ar);
                return false;
            }
            patch[QStringLiteral("adminBotId")] = ab->id;
            // admin 必须是成员：不在成员表里就一并加进去（validateGroup 也会兜底）。
            QStringList members;
            for (const auto& v : patch.value(QStringLiteral("members")).toArray())
                members << v.toString();
            if (members.isEmpty()) members = g->members;
            if (!members.contains(ab->id)) {
                members << ab->id;
                patch[QStringLiteral("members")] = QJsonArray::fromStringList(members);
                if (!changes.contains(QStringLiteral("members"))) changes << QStringLiteral("members");
            }
            changes << QStringLiteral("admin");
        }

        if (args.contains(QStringLiteral("max_parallel"))) {
            // 并行 worker 上限（群主监督回合不占名额）：写进 patch，由 validateGroup 统一夹取。
            patch[QStringLiteral("maxParallelBots")] =
                MVGroupTools::clampMaxParallelBots(args.value(QStringLiteral("max_parallel")).toInt());
            changes << QStringLiteral("max_parallel");
        }

        if (args.contains(QStringLiteral("work_dir"))) {
            if (!isMain) {
                errorOut = QStringLiteral(
                    "update_group: only the Main Bot may set a group's shared working folder.");
                return false;
            }
            bool ok = false;
            QString wdErr;
            const QString wd = MVBotWorkDir::clean(
                args.value(QStringLiteral("work_dir")).toString(), ok, wdErr);
            if (!ok) {
                errorOut = QStringLiteral("update_group: ") + wdErr;
                return false;
            }
            patch[QStringLiteral("workDir")] = wd;
            changes << QStringLiteral("work_dir");
        }

        if (changes.isEmpty()) {
            resultOut = QStringLiteral(
                "update_group: nothing to change — pass at least one of name, notice, mode, "
                "add_members, remove_members, admin, work_dir.");
            return true;
        }
        QString err;
        if (!GroupChatController::self()->updateGroup(g->id, patch, &err)) {
            errorOut = QStringLiteral("update_group: %1").arg(err);
            return false;
        }
        const QString finalName = patch.value(QStringLiteral("name")).toString().trimmed().isEmpty()
            ? g->name : patch.value(QStringLiteral("name")).toString().trimmed();
        resultOut = QStringLiteral("Updated group \"%1\" (%2).")
            .arg(finalName, changes.join(QStringLiteral(", ")));
        return true;
    }

    if (toolName == QStringLiteral("delete_group")) {
        // DS Bot: Main Bot only, and "in the middle of a round. Delete it after the round
        // ends." 房间历史归档后删除（见 GroupChatController::removeGroup）。
        if (!caller) {
            errorOut = QStringLiteral("delete_group: this chat has no bot identity to delete from");
            return false;
        }
        if (!caller->isMain) {
            errorOut = QStringLiteral(
                "delete_group: only the Main Bot may delete group chats (\"%1\" is not the main bot).")
                .arg(caller->name);
            return false;
        }
        const QString ref = args.value(QStringLiteral("group")).toString().trimmed();
        if (ref.isEmpty()) {
            errorOut = QStringLiteral("delete_group requires \"group\" (call list_groups first)");
            return false;
        }
        const QList<GroupDef> groups = GroupChatController::self()->groups();
        QString findErr;
        const GroupDef* g = resolveGroup(groups, ref, &findErr);
        if (!g) {
            errorOut = QStringLiteral("delete_group: %1").arg(findErr);
            return false;
        }
        const QString gid = g->id;
        const QString gname = g->name;
        if (GroupChatController::self()->groupBusy(gid)) {
            // 群主/Chief 的"停全员并删群"：force=true 才允许，否则照旧让模型等本轮结束。
            // 先停全员（abort 成员隐藏会话里的流），再删 —— 否则删群后那些会话还在往已归档
            // 的房间里写，成员工作台也会一直显示"处理中"。
            const bool force = args.value(QStringLiteral("force")).toBool(false);
            if (!force) {
                errorOut = QStringLiteral(
                    "delete_group: \"%1\" is in the middle of a round. Pass force=true to stop "
                    "every member's turn and delete it anyway, or delete it after the round ends.")
                    .arg(gname);
                return false;
            }
            // 没有活动槽位（本轮只剩收尾）时 stopAll 会返回 false —— 不是错误，照样删群。
            GroupChatController::self()->stopAllMemberTurns(gid, nullptr);
        }
        if (!GroupChatController::self()->removeGroup(gid)) {
            errorOut = QStringLiteral("delete_group: could not delete \"%1\"").arg(gname);
            return false;
        }
        resultOut = QStringLiteral(
            "Deleted group \"%1\". Its history was archived in the app's data folder.").arg(gname);
        return true;
    }

    if (toolName == QStringLiteral("read_group_chat")) {
        // 房间消息只回给成员与 Main Bot（外人不能偷看别的房间）。返回尾部若干条，时间正序。
        if (!caller) {
            errorOut = QStringLiteral("read_group_chat: this chat has no bot identity to read from");
            return false;
        }
        const QString ref = args.value(QStringLiteral("group")).toString().trimmed();
        if (ref.isEmpty()) {
            errorOut = QStringLiteral("read_group_chat requires \"group\" (call list_groups first)");
            return false;
        }
        const QList<GroupDef> groups = GroupChatController::self()->groups();
        QString findErr;
        const GroupDef* g = resolveGroup(groups, ref, &findErr);
        if (!g) {
            errorOut = QStringLiteral("read_group_chat: %1").arg(findErr);
            return false;
        }
        if (!caller->isMain && !g->members.contains(caller->id)) {
            errorOut = QStringLiteral("read_group_chat: you are not a member of \"%1\".").arg(g->name);
            return false;
        }
        const QJsonArray msgs = GroupChatController::self()->messagesJson(g->id);
        if (msgs.isEmpty()) {
            resultOut = QStringLiteral("Group \"%1\" has no messages yet.").arg(g->name);
            return true;
        }
        constexpr int kMaxLines = 30;
        const int start = qMax(0, msgs.size() - kMaxLines);
        QStringList lines;
        for (int i = start; i < msgs.size(); ++i)
            lines << MVGroupTools::formatRoomLine(msgs.at(i).toObject());
        QString head = QStringLiteral("Latest in \"%1\" (oldest first)").arg(g->name);
        if (start > 0) head += QStringLiteral(" — last %1 of %2").arg(msgs.size() - start).arg(msgs.size());
        resultOut = head + QLatin1Char('\n') + lines.join(QLatin1Char('\n'));
        return true;
    }

    if (toolName == QStringLiteral("group_finish")) {
        // group_finish (Personal Agent · Phase 2 §4): the admin's explicit "done" stamp for the
        // current round. Without it the auto wrap-up turn (GroupChatController::
        // advanceAfterSettlement) gives the admin one closing turn, and then the round just
        // ends; with it the room records the completion and no further wrap-up is scheduled.
        // Group identity comes from the session (same as group_post); availability
        // is filtered in AIChatDialog::getToolsForCurrentAgent and re-checked here.
        auto* sess = qobject_cast<ChatSession*>(parent());
        const QString gid = sess ? sess->groupId() : QString();
        if (gid.isEmpty()) {
            errorOut = QStringLiteral("group_finish: only valid while speaking in a group round");
            return false;
        }
        const GroupDef* g = GroupChatController::self()->find(gid);
        if (!g) {
            errorOut = QStringLiteral("group_finish: that group no longer exists");
            return false;
        }
        if (!caller || (!caller->isMain && caller->id != g->adminBotId)) {
            const BotDef* ad = BotRegistry::self()->find(g->adminBotId);
            errorOut = QStringLiteral("group_finish: only the group's admin (%1) or the Main Bot "
                                      "may mark a round finished.")
                .arg(ad ? ad->name : g->adminBotId);
            return false;
        }
        QString err;
        const QString note = args.value(QStringLiteral("note")).toString().trimmed();
        if (!GroupChatController::self()->finishRound(gid, caller->id, note, &err)) {
            errorOut = QStringLiteral("group_finish: %1").arg(err);
            return false;
        }
        resultOut = QStringLiteral(
            "Round marked finished in group \"%1\". No further wrap-up turn will be scheduled; "
            "the room shows a completion note. If you have nothing else to add, reply [PASS].")
            .arg(g->name);
        return true;
    }

    if (toolName == QStringLiteral("group_read_member_output")
        || toolName == QStringLiteral("group_stop_member")
        || toolName == QStringLiteral("group_stop_all")
        || toolName == QStringLiteral("group_reset_context")) {
        // 读/停一位成员的当前回合、重置成员的群上下文（Personal Agent · Phase 2 §4）：群主
        //（或 Main Bot）在发言中处置个别成员的三个口子。群身份从会话取（群成员隐藏会话带
        // groupId）；可用性过滤在 AIChatDialog::getToolsForCurrentAgent（群管理会话才下发），
        // 这里再做身份硬校验。
        auto* sess = qobject_cast<ChatSession*>(parent());
        // 群身份：group_reset_context 支持用 "group" 参数指定（主 Bot 在**群外**的主对话里
        // 也能重置某个群的成员上下文 —— 同 group_post 的 to 参数口径）；没给参数才回落
        // 会话自己的 groupId（群主在群里发言的情形）。read/stop 没有这个参数，永远走会话。
        QString gid;
        if (toolName == QStringLiteral("group_reset_context")
            || toolName == QStringLiteral("group_stop_all")) {
            const QString ref = args.value(QStringLiteral("group")).toString().trimmed();
            if (!ref.isEmpty()) {
                for (const GroupDef& gg : GroupChatController::self()->groups()) {
                    if (gg.id == ref || gg.name.compare(ref, Qt::CaseInsensitive) == 0) {
                        gid = gg.id;
                        break;
                    }
                }
                if (gid.isEmpty()) {
                    errorOut = QStringLiteral("%1: no group named \"%2\" (call list_groups first)")
                        .arg(toolName, ref);
                    return false;
                }
            }
        }
        if (gid.isEmpty())
            gid = sess ? sess->groupId() : QString();
        if (gid.isEmpty()) {
            if (toolName == QStringLiteral("group_reset_context"))
                errorOut = QStringLiteral("group_reset_context: pass \"group\" (a group's name), or "
                                          "call it while speaking in the group");
            else if (toolName == QStringLiteral("group_stop_all"))
                errorOut = QStringLiteral("group_stop_all: pass \"group\" (a group's name), or "
                                          "call it while speaking in the group");
            else
                errorOut = QStringLiteral("%1: only valid while speaking in a group round").arg(toolName);
            return false;
        }
        const GroupDef* g = GroupChatController::self()->find(gid);
        if (!g) {
            errorOut = QStringLiteral("%1: that group no longer exists").arg(toolName);
            return false;
        }
        if (!caller || (!caller->isMain && caller->id != g->adminBotId)) {
            const BotDef* ad = BotRegistry::self()->find(g->adminBotId);
            errorOut = QStringLiteral("%1: only the group's admin (%2) or the Main Bot may do this.")
                .arg(toolName, ad ? ad->name : g->adminBotId);
            return false;
        }
        // group_stop_all：停掉本轮所有活动槽位（speaking + waiting），本轮随之结束。
        // 不在这里做"停自己"的判断 —— 群主自己也在本轮发言时，它自己的槽会一起被记成
        // stopped，收尾回调照样会被状态机幂等忽略；若要单独收口用 group_finish。
        if (toolName == QStringLiteral("group_stop_all")) {
            QString sErr;
            if (!GroupChatController::self()->stopAllMemberTurns(gid, &sErr)) {
                errorOut = QStringLiteral("group_stop_all: ") + sErr;
                return false;
            }
            resultOut = QStringLiteral(
                "Stopped every member's turn in group \"%1\". The round is finished (no wrap-up "
                "turn), messages queued for the next round were dropped, and the room shows a "
                "note. Post a fresh instruction with group_post if work should continue.")
                .arg(g->name);
            return true;
        }
        // group_reset_context：member 可选（空 = 全员），include_room 默认 false（房间消息
        // 保留）。放在 read/stop 的 memberRef 必填校验之前 —— 它的语义就是"不给名字=全员"。
        if (toolName == QStringLiteral("group_reset_context")) {
            const QString memberRef = args.value(QStringLiteral("member")).toString().trimmed();
            QStringList resetIds;
            QString resetName;
            if (!memberRef.isEmpty()) {
                const BotDef* target = nullptr;
                for (const QString& mid : g->members) {
                    const BotDef* b = BotRegistry::self()->find(mid);
                    if (!b) continue;
                    if (b->name.compare(memberRef, Qt::CaseInsensitive) == 0
                        || b->personaName.compare(memberRef, Qt::CaseInsensitive) == 0
                        || b->displayName.compare(memberRef, Qt::CaseInsensitive) == 0) {
                        target = b;
                        break;
                    }
                }
                if (!target) {
                    errorOut = QStringLiteral(
                        "group_reset_context: no member named \"%1\" in group \"%2\"")
                        .arg(memberRef, g->name);
                    return false;
                }
                resetIds << target->id;
                resetName = target->personaName.isEmpty() ? target->name : target->personaName;
            }
            const bool includeRoom = args.value(QStringLiteral("include_room")).toBool(false);
            QString rErr;
            if (!GroupChatController::self()->resetMemberContext(gid, resetIds, includeRoom,
                                                                 &rErr)) {
                errorOut = QStringLiteral("group_reset_context: ") + rErr;
                return false;
            }
            const QString who = resetName.isEmpty()
                ? QStringLiteral("every member")
                : QStringLiteral("%1").arg(resetName);
            resultOut = includeRoom
                ? QStringLiteral(
                    "Reset %1's group context in \"%2\" and deleted the room's messages. "
                    "They start fresh on the next wake-up and no longer remember what they "
                    "already delivered — post a short recap of what to keep in mind.")
                    .arg(who, g->name)
                : QStringLiteral(
                    "Reset %1's group context in \"%2\". Room messages are kept (they just "
                    "stop reading the old ones). %3 starts fresh on the next wake-up and no "
                    "longer remembers what it already delivered — post a short recap of what "
                    "to keep in mind.")
                    .arg(who, g->name, resetName.isEmpty()
                         ? QStringLiteral("The team") : resetName);
            return true;
        }

        // 成员名解析：name / personaName / displayName 都认（群里显示的标签 = personaName 或
        // name，工具描述里让模型照房间里的写法传，这里把几种写法都收下）。
        const QString memberRef = args.value(QStringLiteral("member")).toString().trimmed();
        if (memberRef.isEmpty()) {
            errorOut = QStringLiteral("%1 requires \"member\" (the member's name)").arg(toolName);
            return false;
        }
        const BotDef* target = nullptr;
        for (const QString& mid : g->members) {
            const BotDef* b = BotRegistry::self()->find(mid);
            if (!b) continue;
            if (b->name.compare(memberRef, Qt::CaseInsensitive) == 0
                || b->personaName.compare(memberRef, Qt::CaseInsensitive) == 0
                || b->displayName.compare(memberRef, Qt::CaseInsensitive) == 0) {
                target = b;
                break;
            }
        }
        if (!target) {
            errorOut = QStringLiteral("%1: no member named \"%2\" in group \"%3\"")
                .arg(toolName, memberRef, g->name);
            return false;
        }
        const QString targetName = target->personaName.isEmpty() ? target->name : target->personaName;

        if (toolName == QStringLiteral("group_read_member_output")) {
            const QJsonObject snap =
                GroupChatController::self()->memberTurnSnapshot(gid, target->id);
            QJsonObject live;
            if (AIChatDialog* host = sess->host())
                live = host->groupMemberLiveJson(gid, target->id);
            QStringList lines;
            lines << QStringLiteral("Member \"%1\" in group \"%2\":").arg(targetName, g->name);
            if (snap.value(QStringLiteral("inRound")).toBool()) {
                const QString st = snap.value(QStringLiteral("status")).toString();
                QString stText = st == QLatin1String("speaking")
                        ? QStringLiteral("speaking now")
                        : st == QLatin1String("waiting") ? QStringLiteral("queued for its turn")
                        : st == QLatin1String("stopped") ? QStringLiteral("stopped")
                        : st == QLatin1String("posted") ? QStringLiteral("posted its reply")
                        : st == QLatin1String("passed") ? QStringLiteral("passed (nothing to add)")
                        : st == QLatin1String("failed") ? QStringLiteral("failed")
                        : st;
                QString stLine = QStringLiteral("- current round: ") + stText;
                const int tools = snap.value(QStringLiteral("toolCount")).toInt();
                if (tools > 0)
                    stLine += QStringLiteral("; %1 tool call(s) so far").arg(tools);
                const double since = snap.value(QStringLiteral("sinceSecs")).toDouble();
                if (snap.value(QStringLiteral("startedAtMs")).toDouble() > 0)
                    stLine += QStringLiteral("; running for %1s").arg(static_cast<qint64>(since));
                lines << stLine;
            } else {
                lines << QStringLiteral("- current round: no turn for this member "
                                        "(the group may be idle, or it is not scheduled this round)");
            }
            const bool running = live.value(QStringLiteral("running")).toBool();
            lines << QStringLiteral("- live session: %1")
                         .arg(running ? QStringLiteral("streaming now") : QStringLiteral("idle"));
            const QString curTool = live.value(QStringLiteral("currentTool")).toString();
            if (!curTool.isEmpty())
                lines << QStringLiteral("- current tool: %1").arg(curTool);
            const QString text = live.value(QStringLiteral("text")).toString();
            if (!text.isEmpty())
                lines << QStringLiteral("- latest output (tail):") << text;
            const QString thinking = live.value(QStringLiteral("thinking")).toString();
            if (!thinking.isEmpty())
                lines << QStringLiteral("- latest thinking (tail):") << thinking;
            if (!snap.value(QStringLiteral("inRound")).toBool() && !running)
                lines << QStringLiteral("Nothing of this member is running right now — there is "
                                        "nothing to stop.");
            resultOut = lines.join(QLatin1Char('\n'));
            return true;
        }

        // group_stop_member：停自己的回合没有意义（直接收尾就行），明确拒绝而不是默默无事。
        if (target->id == caller->id) {
            errorOut = QStringLiteral(
                "group_stop_member: cannot stop your own turn — just end your reply instead.");
            return false;
        }
        QString stopErr;
        if (!GroupChatController::self()->stopMemberTurn(gid, target->id, &stopErr)) {
            errorOut = QStringLiteral("group_stop_member: ") + stopErr;
            return false;
        }
        resultOut = QStringLiteral(
            "Stopped %1's turn in group \"%2\". The rest of the round continues; the room "
            "now shows a note that %1 was stopped. Post a follow-up in the room to say what "
            "happened or who takes over.").arg(targetName, g->name);
        return true;
    }

    if (toolName == QStringLiteral("group_assign")) {
        // group_assign (Personal Agent · 双通道 P0): 把任务**私下**交给某位成员的群隐藏会话，
        // 不进 1:1 信箱、也不在房间里公开发言。成员空闲就开直达回合；忙则排进它的群队列，
        // 下个工具轮边界读到（宿主 deliverGroupInboxMessages），或本回合结束后由直达槽接上。
        // 权限：群主（本群的隐藏会话）或 Main Bot（1:1 里由用户明确要求派活时）—— 执行口
        // 硬校验，工具可见性过滤在 AIChatDialog::getToolsForCurrentAgent。
        const QString groupRef = args.value(QStringLiteral("group")).toString().trimmed();
        const QString memberRef = args.value(QStringLiteral("member")).toString().trimmed();
        const QString message = args.value(QStringLiteral("message")).toString().trimmed();
        if (groupRef.isEmpty()) {
            errorOut = QStringLiteral(
                "group_assign requires \"group\" (a group name; call list_groups first)");
            return false;
        }
        if (memberRef.isEmpty()) {
            errorOut = QStringLiteral("group_assign requires \"member\" (a bot in that group)");
            return false;
        }
        if (message.isEmpty()) {
            errorOut = QStringLiteral("group_assign requires a non-empty \"message\"");
            return false;
        }
        QString gErr;
        const GroupDef* g = resolveGroup(GroupChatController::self()->groups(), groupRef, &gErr);
        if (!g) {
            errorOut = QStringLiteral("group_assign: ") + gErr;
            return false;
        }
        if (!caller) {
            errorOut = QStringLiteral(
                "group_assign: this chat has no bot identity to assign from");
            return false;
        }
        if (!caller->isMain && caller->id != g->adminBotId) {
            const BotDef* ad = BotRegistry::self()->find(g->adminBotId);
            errorOut = QStringLiteral(
                "group_assign: only the group's admin (%1) or the Main Bot may assign work.")
                .arg(ad ? ad->name : g->adminBotId);
            return false;
        }
        const BotDef* target = nullptr;
        for (const QString& mid : g->members) {
            const BotDef* b = BotRegistry::self()->find(mid);
            if (!b) continue;
            if (b->name.compare(memberRef, Qt::CaseInsensitive) == 0
                || b->personaName.compare(memberRef, Qt::CaseInsensitive) == 0
                || b->displayName.compare(memberRef, Qt::CaseInsensitive) == 0) {
                target = b;
                break;
            }
        }
        if (!target) {
            errorOut = QStringLiteral(
                "group_assign: no member named \"%1\" in group \"%2\" (call list_groups)")
                .arg(memberRef, g->name);
            return false;
        }
        if (target->id == caller->id) {
            errorOut = QStringLiteral("group_assign: cannot assign to yourself");
            return false;
        }
        const QString fromLabel = caller->personaName.isEmpty() ? caller->name
                                                                : caller->personaName;
        const QString err = GroupChatController::self()->deliverMemberMessage(
            g->id, caller->id, fromLabel, target->id, message);
        if (!err.isEmpty()) {
            errorOut = err;
            return false;
        }
        const QString targetLabel = target->personaName.isEmpty() ? target->name
                                                                  : target->personaName;
        resultOut = QStringLiteral(
            "Assigned to %1 in group \"%2\" (delivered to its group workspace, not posted to the "
            "room). If it is idle it starts right away; if it is working, it reads the task at "
            "its next step or as soon as its current turn ends. Its result will appear in the "
            "room as usual.")
            .arg(targetLabel, g->name);
        return true;
    }

    if (toolName != QStringLiteral("group_post")) {
        errorOut = QStringLiteral("%1: unknown group tool").arg(toolName);
        return false;
    }

    // group_post
    const QString groupRef = args.value(QStringLiteral("to")).toString().trimmed();
    const QString text = args.value(QStringLiteral("message")).toString().trimmed();
    if (groupRef.isEmpty()) {
        errorOut = QStringLiteral("group_post requires \"to\" (a group name; call list_groups first)");
        return false;
    }
    if (text.isEmpty()) {
        errorOut = QStringLiteral("group_post requires a non-empty \"message\"");
        return false;
    }
    QString groupId;
    const QList<GroupDef> groups = GroupChatController::self()->groups();
    for (const GroupDef& g : groups) {
        if (g.id == groupRef || g.name.compare(groupRef, Qt::CaseInsensitive) == 0) {
            groupId = g.id;
            break;
        }
    }
    if (groupId.isEmpty()) {
        QStringList names;
        for (const GroupDef& g : groups) names << g.name;
        errorOut = QStringLiteral("group_post: no group named \"%1\". Available: %2")
            .arg(groupRef, names.isEmpty() ? QStringLiteral("(none)")
                                           : names.join(QStringLiteral(", ")));
        return false;
    }

    // Sender identity: the session's bot, falling back to the default bot for unbound
    // chats (same rule as message_bot — the user is explicitly driving this post).
    ChatSession* postSess = qobject_cast<ChatSession*>(parent());
    QString fromBotId;
    if (postSess)
        fromBotId = postSess->botId();
    if (fromBotId.isEmpty()) {
        if (const BotDef* d = BotRegistry::self()->defaultBot())
            fromBotId = d->id;
    }
    const BotDef* fromBot = fromBotId.isEmpty() ? nullptr : BotRegistry::self()->find(fromBotId);
    if (!fromBot) {
        errorOut = QStringLiteral("group_post: this chat has no assistant persona to post from");
        return false;
    }

    const QString speaker = fromBot->personaName.isEmpty() ? fromBot->name : fromBot->personaName;
    // 可选引用：args.quote = 房间消息的 seq（prompt 与 read_group_chat 的行首 [#seq]）。
    // 非数字/0 = 不引用。被引正文以快照随本条进上下文。
    const qint64 quoteSeq = static_cast<qint64>(args.value(QStringLiteral("quote")).toDouble());
    QStringList woke;
    bool injected = false;   // 群主在并行轮（群主指令模式）里就地派活、不等本轮结束
    // 群任务只留在群里：post 不再记录"发起会话"，轮末也不会回投 1:1 纪要。
    const QString err = GroupChatController::self()->post(groupId, fromBot->id, speaker, text, &woke,
                                                          quoteSeq > 0 ? quoteSeq : 0,
                                                          QJsonArray(), &injected);
    if (!err.isEmpty()) {
        errorOut = err;
        return false;
    }
    // Asynchronous by design: the round runs in the members' hidden sessions and its
    // results stay in the room — no summary is sent back to this bot's 1:1 inbox.
    //
    // The receipt must tell the truth: it used to promise "members answer one at a time" even
    // when the round order came out empty (an admin-led group owner posting without any
    // @mention) — the poster believed it had delegated while the room stayed silent. A caller
    // that wakes nobody now gets the reason plus how to fix it, so it can re-post with @names.
    if (woke.isEmpty()) {
        QString example;
        if (const GroupDef* g = GroupChatController::self()->find(groupId)) {
            if (!g->members.isEmpty()) {
                if (const BotDef* m = BotRegistry::self()->find(g->members.first()))
                    example = m->personaName.isEmpty() ? m->name : m->personaName;
            }
        }
        resultOut = QStringLiteral(
            "Posted to group \"%1\" as %2, but nobody was woken: a round only includes the "
            "admin and the members you @mention, and the sender itself takes no turn. Assign "
            "work with @mentions (%3) — post them as a follow-up message and those members "
            "take their turn in the room.")
            .arg(groupRef, fromBot->name,
                 example.isEmpty() ? QStringLiteral("e.g. \"@name ...\"")
                                   : QStringLiteral("e.g. \"@%1 ...\"").arg(example));
        return true;
    }
    QStringList names;
    for (const QString& id : woke) {
        const BotDef* b = BotRegistry::self()->find(id);
        names << (b ? (b->personaName.isEmpty() ? b->name : b->personaName) : id);
    }
    // 本轮之内就派下去了（群主 + 群主指令模式 + 对方本轮空闲）：这是最理想的一支 —— 成员
    // 已经开工了，既没排队也没等本轮结束。回执必须先判它，否则会被下面的"排队"文案带偏。
    if (injected) {
        resultOut = QStringLiteral(
            "Posted to group \"%1\" as %2 — this group is admin-led (parallel), so %3 started "
            "right away inside the current round (no need to wait for it to end). The group's "
            "admin supervises the round and closes it with group_finish; this chat does not "
            "receive a round summary.")
            .arg(groupRef, fromBot->name, names.join(QStringLiteral(", ")));
        return true;
    }
    // 排队回执要说真话：轮次进行中发来的指令不会立刻开工，它落房间、等本轮结束后
    // 自动开下一轮。旧文案一律说"will take turns in the room; the round summary arrives…"，
    // 模型会以为成员马上开工 —— 用户看到的却是群里半天没动静（"Chief 发不出命令"的观感）。
    const int queuedAhead = GroupChatController::self()->pendingPostCount(groupId);
    if (queuedAhead > 0) {
        resultOut = QStringLiteral(
            "Queued for group \"%1\" as %2: a round is still running there, so your message is "
            "in the room and a NEW round opens automatically as soon as the current one ends "
            "(%3 message(s) waiting, this one included). %4 Do not post it again — follow the "
            "room to see the outcome.")
            .arg(groupRef, fromBot->name).arg(queuedAhead)
            .arg(woke.isEmpty()
                     ? QStringLiteral("Nothing was woken by it: @mention the members you want "
                                      "to answer, or the next round will be silent.")
                     : QStringLiteral("Its responders: %1.").arg(names.join(QStringLiteral(", "))));
        return true;
    }
    resultOut = QStringLiteral(
        "Posted to group \"%1\" as %2. %3 will take turns in the room. Group rounds stay in "
        "the room — no summary is sent back to this chat; follow the room to see the outcome.")
        .arg(groupRef, fromBot->name, names.join(QStringLiteral(", ")));
    return true;
}

bool ToolExecutionDispatcher::executeAskUserTool(const QJsonObject& args,
                                                 QString& resultOut, QString& errorOut)
{
    // ask_user（Personal Agent · Phase 2）：非阻塞提问卡。与阻塞式 question 的区别正是
    // 这里**不**走 InteractiveBlocking / suspend：只把卡片渲染成工具回执（用户看得到），
    // 立即返回，用户的回答在下一条消息里自然产生。DS Bot 同口径（"Calling it ends your
    // turn; the chosen answer arrives later as the user's next message."）。
    // 渲染是纯函数（AskUserCard.h），与自检共用同一实现。
    //
    // Bot 专用收口：工具表已在 getToolsForCurrentAgent（非 bot 会话）/ 群成员隐藏会话 /
    // filterToolsForSubagent 三处摘掉，这里兜住旧会话残留的工具表和硬调 —— ask_user 是
    // 同步执行路径（不走 dispatchInteractive），群成员分支在那里兜不到它。
    //   · 群轮次没有提问卡落点：问题写进正文（与 question 的群分支同口径）；
    //   · 无 bot 身份的会话用阻塞式 question（有 QuestionPanel 弹卡）。
    auto* asker = qobject_cast<ChatSession*>(parent());
    if (asker && !asker->groupId().isEmpty()) {
        errorOut = QStringLiteral(
            "ask_user is unavailable while speaking in a group round: a group round has no "
            "prompt card to ask the user. Put the question in your reply instead — the user "
            "answers in the room.");
        return false;
    }
    if (!asker || asker->botId().isEmpty()) {
        errorOut = QStringLiteral(
            "ask_user is a Bot tool: only sessions bound to a bot identity can call it. "
            "Use question instead — it waits for the user's answer and returns it as the "
            "tool result.");
        return false;
    }
    const QList<MVAskUser::Option> options =
        MVAskUser::parseOptions(args.value(QStringLiteral("options")).toArray());
    resultOut = MVAskUser::renderCard(
        args.value(QStringLiteral("question")).toString(),
        options,
        args.value(QStringLiteral("detail")).toString(),
        args.value(QStringLiteral("multiSelect")).toBool(false),
        args.value(QStringLiteral("allowCustom")).toBool(false),
        &errorOut);
    return !resultOut.isEmpty();
}

bool ToolExecutionDispatcher::executeCapabilityTool(const QString& toolName, const QJsonObject& args,
                                                    QString& resultOut, QString& errorOut)
{
    // 能力工具（Personal Agent · capability 家族）：DS Bot 把"共享 skill/MCP 库 + 每-bot
    // 挂载"做成一等公民；MVAIChat 的两份真值已经是 SkillManager（技能）与 MCPManager
    // （服务器），每-bot 启用关系复用既有覆盖表（bots/<id>/skills.json、mcps.json）。
    // 这里只做映射，不新建第二套库；DS Bot 的 "pack"（能力分组）在本工程没有对应物，明确拒绝。
    auto* sess = qobject_cast<ChatSession*>(parent());
    const QString callerBotId = sess ? sess->botId() : QString();
    if (callerBotId.isEmpty()) {
        errorOut = QStringLiteral("%1: only Bots on the team can manage capabilities").arg(toolName);
        return false;
    }
    SkillManager* skills = sess->skillManager();
    auto* mcps = qobject_cast<MCPManager*>(_mcpManager);
    const BotDef* caller = BotRegistry::self()->find(callerBotId);

    // A non-main bot may not rewrite what another bot runs (DS Bot editCheck). "Used by
    // another bot" is decided by that bot's explicit override table naming the capability.
    auto usedByOtherBot = [skills, mcps](const QString& name, const QString& botId) {
        for (const BotDef& b : BotRegistry::self()->bots()) {
            if (b.id == botId) continue;
            bool cfg = false;
            const QStringList over = skills ? skills->botSkillOverride(b.id, &cfg) : QStringList();
            if (cfg && over.contains(name)) return true;
            cfg = false;
            const QStringList mover = mcps ? mcps->botMCPOverride(b.id, &cfg) : QStringList();
            if (cfg && mover.contains(name)) return true;
        }
        return false;
    };

    // ── list_capabilities ────────────────────────────────────────────────
    if (toolName == QStringLiteral("list_capabilities")) {
        bool skillCfg = false, mcpCfg = false;
        const QStringList onSkills = skills ? skills->enabledSkillNames(callerBotId) : QStringList();
        if (skills) skills->botSkillOverride(callerBotId, &skillCfg);
        const QStringList onMcps = mcps ? mcps->botMCPOverride(callerBotId, &mcpCfg) : QStringList();

        QStringList lines;
        lines << QStringLiteral("Skills:");
        if (!skills || skills->installedSkills().isEmpty()) {
            lines << QStringLiteral("- (none installed)");
        } else {
            for (const SkillDef& s : skills->installedSkills()) {
                QString line = QStringLiteral("- ") + s.name + QStringLiteral(" (skill)");
                if (!s.description.isEmpty()) line += QStringLiteral(" — ") + s.description;
                if (onSkills.contains(s.name))
                    line += skillCfg ? QStringLiteral("; enabled for you")
                                     : QStringLiteral("; enabled for you (global default)");
                lines << line;
            }
        }
        lines << QStringLiteral("MCP servers:");
        if (!mcps || mcps->installedMCPs().isEmpty()) {
            lines << QStringLiteral("- (none configured)");
        } else {
            for (const MCPDef& m : mcps->installedMCPs()) {
                QString line = QStringLiteral("- ") + m.name + QStringLiteral(" (mcp, ")
                    + m.type + QLatin1Char(')');
                if (!m.description.isEmpty()) line += QStringLiteral(" — ") + m.description;
                if (onMcps.contains(m.name))
                    line += mcpCfg ? QStringLiteral("; enabled for you")
                                   : QStringLiteral("; enabled for you (global default)");
                lines << line;
            }
        }
        lines << QStringLiteral("Use attach_capability/detach_capability with these names.");
        resultOut = lines.join(QLatin1Char('\n'));
        return true;
    }

    // ── attach_capability / detach_capability ────────────────────────────
    if (toolName == QStringLiteral("attach_capability")
        || toolName == QStringLiteral("detach_capability")) {
        const bool attach = (toolName == QStringLiteral("attach_capability"));
        const QString name = args.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) {
            errorOut = QStringLiteral("%1 requires \"name\" (from list_capabilities)").arg(toolName);
            return false;
        }
        QString targetId = callerBotId;
        const QString targetName = args.value(QStringLiteral("bot")).toString().trimmed();
        if (!targetName.isEmpty()) {
            const BotDef* target = BotRegistry::self()->findByName(targetName);
            if (!target) {
                errorOut = QStringLiteral("%1: no bot named \"%2\"").arg(toolName, targetName);
                return false;
            }
            targetId = target->id;
        }
        if (targetId != callerBotId && (!caller || !caller->isMain)) {
            errorOut = QStringLiteral("only the Main Bot can change another bot's capabilities");
            return false;
        }

        const bool isSkill = skills && skills->findSkill(name).name == name;
        const bool isMcp = mcps && mcps->findMCP(name).name == name;
        if (!isSkill && !isMcp) {
            errorOut = QStringLiteral("%1: no capability named \"%2\" (see list_capabilities)")
                .arg(toolName, name);
            return false;
        }
        if (isSkill) {
            bool cfg = false;
            QStringList cur = skills->botSkillOverride(targetId, &cfg);
            if (!cfg) cur = skills->enabledSkillNames();   // start from the global set
            cur.removeAll(name);
            if (attach) cur.append(name);
            if (!skills->setBotSkillOverride(targetId, cur)) {
                errorOut = QStringLiteral("%1: could not update the skill override").arg(toolName);
                return false;
            }
        } else {
            bool cfg = false;
            QStringList cur = mcps->botMCPOverride(targetId, &cfg);
            if (!cfg) cur = mcps->enabledMCPNames();
            cur.removeAll(name);
            if (attach) cur.append(name);
            if (!mcps->setBotMCPOverride(targetId, cur)) {
                errorOut = QStringLiteral("%1: could not update the MCP override").arg(toolName);
                return false;
            }
        }
        const BotDef* target = BotRegistry::self()->find(targetId);
        const QString who = (target && target->id != callerBotId) ? target->name
                                                                 : QStringLiteral("you");
        resultOut = QStringLiteral("%1 \"%2\" for %3. It takes effect from the next message.")
            .arg(attach ? QStringLiteral("Enabled") : QStringLiteral("Disabled"), name, who);
        return true;
    }

    // ── save_capability ──────────────────────────────────────────────────
    if (toolName == QStringLiteral("save_capability")) {
        const QString name = args.value(QStringLiteral("name")).toString().trimmed();
        const QString kind = args.value(QStringLiteral("kind")).toString().trimmed().toLower();
        const QString description = args.value(QStringLiteral("description")).toString().trimmed();
        if (name.isEmpty()) {
            errorOut = QStringLiteral("save_capability requires \"name\"");
            return false;
        }
        if (!caller || !caller->isMain) {
            if (usedByOtherBot(name, callerBotId)) {
                errorOut = QStringLiteral("another bot uses \"%1\", so only the Main Bot can change it")
                    .arg(name);
                return false;
            }
        }
        if (kind == QStringLiteral("skill")) {
            if (!skills) {
                errorOut = QStringLiteral("save_capability: skills are unavailable in this session");
                return false;
            }
            const QString content = args.value(QStringLiteral("content")).toString().trimmed();
            if (content.isEmpty()) {
                errorOut = QStringLiteral("save_capability(kind=skill) requires \"content\"");
                return false;
            }
            QString err;
            if (!skills->saveSkillFromContent(name, description, content, err)) {
                errorOut = QStringLiteral("save_capability: %1").arg(err);
                return false;
            }
            resultOut = QStringLiteral("Saved skill \"%1\". Bots with it attached use it from their "
                                       "next message.").arg(name);
            return true;
        }
        if (kind == QStringLiteral("mcp")) {
            if (!mcps) {
                errorOut = QStringLiteral("save_capability: MCP servers are unavailable in this session");
                return false;
            }
            MCPDef def;
            def.name = name;
            def.description = description;
            const QString transport = args.value(QStringLiteral("transport")).toString().trimmed().toLower();
            const bool http = (transport == QStringLiteral("http")
                               || transport == QStringLiteral("remote")
                               || transport == QStringLiteral("streamable-http"));
            if (http) {
                def.type = QStringLiteral("remote");
                def.transport = QStringLiteral("http");
                def.url = args.value(QStringLiteral("url")).toString().trimmed();
                def.headers = args.value(QStringLiteral("headers")).toObject();
            } else {
                def.type = QStringLiteral("local");
                def.transport = QStringLiteral("stdio");
                def.command = args.value(QStringLiteral("command")).toString().trimmed();
            }
            const QJsonArray a = args.value(QStringLiteral("args")).toArray();
            def.args.clear();
            for (const QJsonValue& v : a) def.args.append(v.toString());
            def.env = args.value(QStringLiteral("env")).toObject();
            def.enabled = true;
            QString err;
            if (!mcps->addOrUpdate(def, err)) {
                errorOut = QStringLiteral("save_capability: %1").arg(err);
                return false;
            }
            const QString approval = http ? QString()
                : QStringLiteral(" The user must allow this local MCP server before it can run.");
            resultOut = QStringLiteral("Saved MCP server \"%1\". Bots with it attached use it from "
                                       "their next message.%2").arg(name, approval);
            return true;
        }
        errorOut = QStringLiteral("save_capability: \"kind\" must be \"skill\" or \"mcp\" "
                                  "(DS Bot packs have no equivalent here — attach items individually)");
        return false;
    }

    // ── delete_capability ────────────────────────────────────────────────
    if (toolName == QStringLiteral("delete_capability")) {
        const QString name = args.value(QStringLiteral("name")).toString().trimmed();
        if (name.isEmpty()) {
            errorOut = QStringLiteral("delete_capability requires \"name\"");
            return false;
        }
        const bool isSkill = skills && skills->findSkill(name).name == name;
        const bool isMcp = mcps && mcps->findMCP(name).name == name;
        if (!isSkill && !isMcp) {
            errorOut = QStringLiteral("delete_capability: no capability named \"%1\"").arg(name);
            return false;
        }
        if (!caller || !caller->isMain) {
            if (usedByOtherBot(name, callerBotId)) {
                errorOut = QStringLiteral("another bot uses \"%1\", so only the Main Bot can delete it")
                    .arg(name);
                return false;
            }
        }
        const bool ok = isSkill ? skills->uninstall(name) : mcps->remove(name);
        if (!ok) {
            errorOut = QStringLiteral("delete_capability: could not remove \"%1\"").arg(name);
            return false;
        }
        resultOut = QStringLiteral("Deleted \"%1\" and detached it from every bot.").arg(name);
        return true;
    }

    errorOut = QStringLiteral("unknown capability tool: %1").arg(toolName);
    return false;
}

void ToolExecutionDispatcher::redactResultSecrets(ToolCallResult& result) const
{
    if (result.result.isEmpty() && result.error.isEmpty()) return;
    // 与 bash 注入同口径：按**发起会话**的 botId 取可见 secret（未绑定 = 只认 all_bots）。
    // 不回落默认 bot —— envJsonForBot 也不回落，两边必须一致，否则会漏擦或多擦。
    QString botId;
    if (auto* sess = qobject_cast<ChatSession*>(parent()))
        botId = sess->botId();
    SecretStore* store = SecretStore::self();
    if (!result.result.isEmpty())
        result.result = store->redactForBot(botId, result.result);
    if (!result.error.isEmpty())
        result.error = store->redactForBot(botId, result.error);
}

bool ToolExecutionDispatcher::executeVisualize(const QString& pageId,
                                               const QJsonObject& args,
                                               QString& resultOut,
                                               QString& errorOut)
{
    const QString html = args.value(QStringLiteral("html")).toString();
    if (html.trimmed().isEmpty()) {
        errorOut = QStringLiteral("visualize: \"html\" is empty");
        return false;
    }
    const QByteArray utf8 = html.toUtf8();
    static constexpr int kMaxBytes = 1024 * 1024;
    if (utf8.size() > kMaxBytes) {
        errorOut = QStringLiteral("visualize: html is %1 bytes, over the 1 MB limit — inline less data")
                       .arg(utf8.size());
        return false;
    }

    const auto* sess = qobject_cast<ChatSession*>(parent());
    const QString sessionId = sess ? sess->id() : QStringLiteral("_default");

    // pageId 来自模型返回的 tool_call_id：只留文件名安全字符
    QString safeId = pageId;
    for (QChar& ch : safeId) {
        if (!ch.isLetterOrNumber() && ch != QLatin1Char('-') && ch != QLatin1Char('_'))
            ch = QLatin1Char('_');
    }
    if (safeId.isEmpty())
        safeId = QUuid::createUuid().toString(QUuid::WithoutBraces);

    QString root = Configuration::userDataRoot();
    if (root.isEmpty())
        root = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    const QString dir = root + QStringLiteral("/gen-ui/") + sessionId;
    if (!QDir().mkpath(dir)) {
        errorOut = QStringLiteral("visualize: cannot create %1").arg(dir);
        return false;
    }
    const QString path = dir + QLatin1Char('/') + safeId + QStringLiteral(".html");

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        errorOut = QStringLiteral("visualize: cannot write %1").arg(path);
        return false;
    }
    if (file.write(utf8) != utf8.size() || !file.commit()) {
        errorOut = QStringLiteral("visualize: write failed for %1").arg(path);
        return false;
    }

    QJsonObject out;
    out[QStringLiteral("path")] = path;
    out[QStringLiteral("title")] = args.value(QStringLiteral("title")).toString();
    out[QStringLiteral("bytes")] = utf8.size();
    resultOut = QString::fromUtf8(QJsonDocument(out).toJson(QJsonDocument::Compact));
    return true;
}

bool ToolExecutionDispatcher::executeTodowrite(const QJsonObject& args,
                                                QString& resultOut,
                                                QString& errorOut)
{
    if (!_todoModel) {
        errorOut = QStringLiteral("Todo list model is not available");
        return false;
    }

    auto todosArr = args.value(QStringLiteral("todos")).isArray() ? args.value(QStringLiteral("todos")).toArray() : QJsonArray();
    QList<TodoItem> items;
    static const QStringList validStatus = {
        QStringLiteral("pending"), QStringLiteral("in_progress"),
        QStringLiteral("completed"), QStringLiteral("cancelled")
    };
    static const QStringList validPrio = {
        QStringLiteral("high"), QStringLiteral("medium"), QStringLiteral("low")
    };

    // Preserve status of existing items by title, so completed items don't
    // revert to pending when the AI rebuilds the list without explicit statuses.
    // Also prevent the AI from downgrading a completed/cancelled item to pending.
    // 仅检查"主代理"自己（ownerKey 为空）的旧 todos，避免误用子代理同名 todo 的状态。
    static const QString kMainOwnerKey;  // empty string = main agent
    QHash<QString, QString> oldStatusByTitle;
    if (_todoModel) {
        const auto oldItems = _todoModel->items();
        for (const auto& old : oldItems) {
            if (old.ownerKey != kMainOwnerKey) continue;
            if (!old.title.isEmpty() && validStatus.contains(old.status))
                oldStatusByTitle[old.title] = old.status;
        }
    }

    for (const auto& t : todosArr) {
        if (!t.isObject()) continue;
        auto obj = t.toObject();
        TodoItem item;
        item.title = obj[QStringLiteral("content")].toString();
        item.status = obj[QStringLiteral("status")].toString();
        item.priority = obj[QStringLiteral("priority")].toString();
        item.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        if (item.title.isEmpty()) continue;
        // If the AI provides an invalid/empty status, try to preserve the old status
        if (!validStatus.contains(item.status)) {
            if (oldStatusByTitle.contains(item.title))
                item.status = oldStatusByTitle[item.title];
            else
                item.status = QStringLiteral("pending");
        }
        // Prevent the AI from downgrading completed/cancelled back to pending.
        // If old status was terminal (completed/cancelled) and new status is pending,
        // keep the old terminal status unless AI explicitly provides a different valid status.
        if (item.status == QStringLiteral("pending") && oldStatusByTitle.contains(item.title)) {
            const QString oldStatus = oldStatusByTitle[item.title];
            if (oldStatus == QStringLiteral("completed") || oldStatus == QStringLiteral("cancelled")) {
                // Only preserve if the AI didn't explicitly send a non-pending valid status
                QString aiStatus = obj[QStringLiteral("status")].toString();
                if (!validStatus.contains(aiStatus) || aiStatus == QStringLiteral("pending"))
                    item.status = oldStatus;
            }
        }
        if (!validPrio.contains(item.priority)) item.priority = QStringLiteral("medium");
        item.position = items.size();
        item.createdAt = QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);
        item.updatedAt = item.createdAt;
        items.append(item);
    }

    _todoModel->replaceForOwner(kMainOwnerKey, items);
    resultOut = AIChatHelper::buildTodoWriteResultText(items);
    return true;
}

bool ToolExecutionDispatcher::isFileWriteToolName(const QString& name)
{
    static const QSet<QString> fileWriteTools = {
        QStringLiteral("write_file"), QStringLiteral("write"),
        QStringLiteral("edit_file"), QStringLiteral("edit"),
        QStringLiteral("edit_lines"), QStringLiteral("apply_patch")
    };
    return fileWriteTools.contains(name);
}

bool ToolExecutionDispatcher::isFileReadToolName(const QString& name)
{
    static const QSet<QString> fileReadTools = {
        QStringLiteral("read_file"), QStringLiteral("read"),
        QStringLiteral("grep"), QStringLiteral("list_files"),
        QStringLiteral("glob_search"), QStringLiteral("file_tree"),
        // read_media 读的是任意路径的图片文件，与 read 同属文件读取：纳入本清单才能
        // 走路径黑名单 + external_directory 两道校验；此前漏了它 ⇒ 可无确认读取
        // 项目外/被拉黑的任意图片（子代理路径因通用 filePath 检查不受影响）。
        QStringLiteral("read_media")
    };
    return fileReadTools.contains(name);
}

bool ToolExecutionDispatcher::isBashToolName(const QString& name)
{
    static const QSet<QString> bashTools = {
        QStringLiteral("bash"), QStringLiteral("shell"),
        QStringLiteral("execute_command")
    };
    return bashTools.contains(name);
}

bool ToolExecutionDispatcher::isBgControlCommand(const QString& cmd)
{
    return cmd.startsWith(QStringLiteral("__bg_status "))
        || cmd.startsWith(QStringLiteral("__bg_kill "))
        || cmd.startsWith(QStringLiteral("__bg_wait "));
}

// ─── Path boundary checks ──────────────────────────────────────────

bool ToolExecutionDispatcher::containsPath(const QString& filePath) const
{
    if (filePath.isEmpty())
        return false;

    // 远程口径交给 ProjectPath：Windows 的 QFileInfo 会把 /home/dev/app 判成相对路径，
    // 再给它拼上本地盘符，于是每条远程路径都"在工程之外"。
    const bool remote = !_remoteFs.isNull();
    const QString absPath = ProjectPath::absolute(_projectDir, filePath, remote);
    if (!ProjectPath::isAbsolute(absPath, remote))
        return false;

    QStringList roots;
    roots << _projectDir;
    // Worktree check (mirrors OpenCode's containsPath checking ctx.worktree)
    if (!_worktreeDir.isEmpty() && _worktreeDir != QStringLiteral("/"))
        roots << _worktreeDir;
    return ProjectPath::containsAny(roots, absPath, remote);
}

bool ToolExecutionDispatcher::isPathOutsideProject(const QString& filePath) const
{
    return !containsPath(filePath);
}

bool ToolExecutionDispatcher::hasPendingInteraction() const
{
    return _waitManager && _waitManager->hasPendingInteraction();
}

bool ToolExecutionDispatcher::hasPendingSecretCard() const
{
    if (!_waitManager || !_waitManager->hasPendingInteraction())
        return false;
    return _waitManager->currentContext().interactionType == InteractionType::SecretCard;
}

PendingInteractionContext ToolExecutionDispatcher::currentPendingContext() const
{
    if (!_waitManager)
        return PendingInteractionContext{};
    return _waitManager->currentContext();
}

bool ToolExecutionDispatcher::isPathDenied(const QString& filePath) const
{
    if (_sandboxConfig.m_denyReadPaths.isEmpty()) return false;
    const bool remote = !_remoteFs.isNull();
    const QString absPath = QDir::cleanPath(ProjectPath::absolute(_projectDir, filePath, remote));
    for (const auto& denied : _sandboxConfig.m_denyReadPaths) {
        QString normalizedDenied = QDir::cleanPath(denied);
        if (!remote) {
            // '~' 只有本地才有确定含义。远端的家目录在**对端**，本机无从展开，
            // 于是保留 "~/..." 原样（它匹配不上任何远端绝对路径），让远程工程的
            // 屏蔽规则回退到"必须写绝对路径"，而不是拿本地 C:\Users\x 去撞。
            if (normalizedDenied.startsWith(QStringLiteral("~/")))
                normalizedDenied = QDir::homePath() + normalizedDenied.mid(1);
        }
        if (ProjectPath::startsWithDir(normalizedDenied, absPath, remote))
            return true;
    }
    return false;
}

// ─── Permission mapping ────────────────────────────────────────────

QString ToolExecutionDispatcher::toolNameToPermission(const QString& toolName) const
{
    if (isFileWriteToolName(toolName))
        return QStringLiteral("edit");
    if (isFileReadToolName(toolName))
        return QStringLiteral("read");
    if (isBashToolName(toolName))
        return QStringLiteral("bash");
    if (toolName == QStringLiteral("webfetch"))
        return QStringLiteral("webfetch");
    if (toolName == QStringLiteral("websearch"))
        return QStringLiteral("websearch");
    if (toolName == QStringLiteral("todowrite"))
        return QStringLiteral("todowrite");
    // visualize（Gen UI）：只写自己的 <userDataRoot>/gen-ui 缓存，与 todowrite 同级。
    if (toolName == QStringLiteral("visualize"))
        return QStringLiteral("todowrite");
    // 引用会话上下文拉取：本工程只读，与 read 同级（默认 Allow，不弹确认）
    if (toolName == QStringLiteral("read_session_context"))
        return QStringLiteral("read");
    // read_own_chat (Personal Agent): same tier — reads the bot's own saved chat files
    // in this project, just like read_session_context reads a referenced one.
    if (toolName == QStringLiteral("read_own_chat"))
        return QStringLiteral("read");
    // recall（Personal Agent · Phase 1）：只读本机记忆文件，与 read 同级。
    // 不映射的话会落到"未列出的权限默认 Ask"，每次检索都弹确认框。
    if (toolName == QStringLiteral("recall"))
        return QStringLiteral("read");
    // remember / forget (Personal Agent · Phase 1): write only the assistant's own
    // memory files (app data dir / project .memory.md), never user project files —
    // same tier as todowrite (Allow by default in PermissionEngine::loadDefaults).
    if (toolName == QStringLiteral("remember") || toolName == QStringLiteral("forget"))
        return QStringLiteral("todowrite");
    // message_bot: its own group (default Ask, see PermissionEngine::loadDefaults and
    // the 4.5 pre-check above); list_bots is a read-only roster.
    if (toolName == QStringLiteral("message_bot"))
        return QStringLiteral("bot_message");
    // create_bot: own group too (default Ask, 4.6 pre-check above) — approving a bot
    // name for messaging must not silently approve creating new identities.
    if (toolName == QStringLiteral("create_bot"))
        return QStringLiteral("bot_create");
    // update_bot / stop_bot (Personal Agent): own groups (default Ask; see the 4.7
    // pre-check above), pattern = the target bot's name.
    if (toolName == QStringLiteral("update_bot"))
        return QStringLiteral("bot_update");
    // delete_bot: own group (default Ask, 4.7 pre-check above) — deleting an identity is
    // strictly stronger than editing or stopping one, so it must not inherit their approvals.
    if (toolName == QStringLiteral("delete_bot"))
        return QStringLiteral("bot_delete");
    if (toolName == QStringLiteral("stop_bot"))
        return QStringLiteral("bot_stop");
    if (toolName == QStringLiteral("list_bots"))
        return QStringLiteral("read");
    // group_post / group_assign: own group (default Ask, 4.8 pre-check above); list_groups is
    // a roster. A direct assignment wakes/queues another bot's turn, same tier as a post.
    if (toolName == QStringLiteral("group_post") || toolName == QStringLiteral("group_assign"))
        return QStringLiteral("bot_group");
    if (toolName == QStringLiteral("list_groups"))
        return QStringLiteral("read");
    // create/update/delete_group: a persistent, user-visible change to a room (4.9 pre-check
    // above, default Ask, pattern = group name). read_group_chat is a read.
    if (toolName == QStringLiteral("create_group")
        || toolName == QStringLiteral("update_group")
        || toolName == QStringLiteral("delete_group"))
        return QStringLiteral("bot_group_admin");
    if (toolName == QStringLiteral("read_group_chat"))
        return QStringLiteral("read");
    // group_round_parallel: adjusts only the CURRENT round's wake cadence (no persistent
    // change, no side effect outside the room) — same tier as read_group_chat.
    if (toolName == QStringLiteral("group_round_parallel"))
        return QStringLiteral("read");
    // group_finish (Phase 2 §4): stamps the CURRENT round as finished (room note only, nothing
    // persisted, no files touched). The executor hard-gates it to the group admin / Main Bot,
    // and the round state machine refuses it while other members are still working — same
    // tier as group_round_parallel.
    if (toolName == QStringLiteral("group_finish"))
        return QStringLiteral("read");
    // group_read_member_output / group_stop_member / group_reset_context (Phase 2 §4): inspect
    // a member's live turn, abort a stuck one, or wipe a member's group context. None of them
    // touch the user's working directory — the reset only rewrites the MEMBER's own hidden
    // session (bot-owned data), the room note is the only user-visible trace — and the executor
    // hard-gates all three to the group admin / Main Bot. Same tier as read_group_chat.
    if (toolName == QStringLiteral("group_read_member_output")
        || toolName == QStringLiteral("group_stop_member")
        || toolName == QStringLiteral("group_stop_all")
        || toolName == QStringLiteral("group_reset_context"))
        return QStringLiteral("read");
    // list_ai_models / list_secrets: read-only enumeration (no value ever leaves the
    // store) — same tier as read/list_bots.
    if (toolName == QStringLiteral("list_ai_models"))
        return QStringLiteral("read");
    if (toolName == QStringLiteral("list_secrets"))
        return QStringLiteral("read");
    if (toolName == QStringLiteral("question"))
        return QStringLiteral("question");
    // ask_user shares the question tier: it is a UI question, not a machine action.
    if (toolName == QStringLiteral("ask_user"))
        return QStringLiteral("question");
    // Capability tools (Personal Agent): listing is a read; the rest are bot-config changes
    // with their own authority rules inside executeCapabilityTool (MCP execution keeps its
    // own mcp_local_exec gate). They share one "capability" tier for any policy override.
    if (toolName == QStringLiteral("list_capabilities"))
        return QStringLiteral("read");
    if (toolName == QStringLiteral("save_capability")
        || toolName == QStringLiteral("delete_capability")
        || toolName == QStringLiteral("attach_capability")
        || toolName == QStringLiteral("detach_capability"))
        return QStringLiteral("capability");
    if (toolName == QStringLiteral("task"))
        return QStringLiteral("task");
    return toolName;
}

// ─── Doom loop detection ───────────────────────────────────────────

bool ToolExecutionDispatcher::isDoomLoop(const QList<QPair<QString, QString>>& recentCalls,
                                          const QString& toolName, const QString& toolArgs)
{
    if (recentCalls.size() < 3)
        return false;

    for (int i = recentCalls.size() - 3; i < recentCalls.size(); ++i) {
        if (recentCalls[i].first != toolName || recentCalls[i].second != toolArgs)
            return false;
    }
    return true;
}

// ─── Sandbox config ────────────────────────────────────────────────

void ToolExecutionDispatcher::syncOutsideDirPermission(const QString& permission)
{
    if (permission == QStringLiteral("allow_all") || permission == QStringLiteral("always_allow_session")) {
        _sandboxConfig.m_fsMode = SandboxMode::DangerFullAccess;
        _sandboxConfig.m_approval = ApprovalPolicy::Never;
        _sandboxConfig.m_autoAllowNonSystemPaths = false;
    } else if (permission == QStringLiteral("allow_non_system")) {
        _sandboxConfig.m_fsMode = SandboxMode::WorkspaceWrite;
        _sandboxConfig.m_approval = ApprovalPolicy::OnRequest;
        _sandboxConfig.m_autoAllowNonSystemPaths = true;
    } else if (permission == QStringLiteral("read_only")) {
        _sandboxConfig.m_fsMode = SandboxMode::ReadOnly;
        _sandboxConfig.m_approval = ApprovalPolicy::Never;
        _sandboxConfig.m_autoAllowNonSystemPaths = false;
    } else {
        _sandboxConfig.m_fsMode = SandboxMode::WorkspaceWrite;
        _sandboxConfig.m_approval = ApprovalPolicy::OnRequest;
        _sandboxConfig.m_autoAllowNonSystemPaths = false;
    }
}

// ─── Path extraction ───────────────────────────────────────────────

QString ToolExecutionDispatcher::extractFilePath(const QString& toolName, const QJsonObject& args) const
{
    Q_UNUSED(toolName)
    QString fp = args.value(QStringLiteral("filePath")).toString();
    if (fp.isEmpty()) fp = args.value(QStringLiteral("path")).toString();
    return fp;
}
