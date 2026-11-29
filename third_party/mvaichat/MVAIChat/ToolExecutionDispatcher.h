#ifndef TOOL_EXECUTION_DISPATCHER_H
#define TOOL_EXECUTION_DISPATCHER_H

#include <QObject>
#include <QJsonArray>
#include <QAtomicInt>
#include <QFuture>
#include <QFutureWatcher>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QPair>
#include <QSharedPointer>
#include "ToolExecutionTypes.h"
#include "ExecutionStrategyRegistry.h"
#include "ToolResultCollector.h"
#include "InteractionWaitManager.h"
#include "ConcurrentSubagentGroup.h"
#include "PermissionEngine.h"
#include "BashPermissionEvaluator.h"
#include "IRemoteFileSystem.h"

class AIChatDialog;
class FileToolEngine;
class TodoListModel;
class INodeToolEngine;

class ToolExecutionDispatcher : public QObject
{
    Q_OBJECT
public:
    explicit ToolExecutionDispatcher(AIChatDialog* chatDialog, FileToolEngine* fileToolEngine,
                                     INodeToolEngine* nodeToolEngine, QObject* parent = nullptr);
    ~ToolExecutionDispatcher();

    void setFileToolEngine(FileToolEngine* engine) { _fileToolEngine = engine; }
    void setTodoModel(TodoListModel* model) { _todoModel = model; }
    void setProjectDir(const QString& dir, const QSharedPointer<IRemoteFileSystem>& remote = nullptr);
    QString projectDir() const { return _projectDir; }
    /// 沙箱判定的口径开关：远程工程的 '/' 开头路径在 Windows 上不是"绝对路径"。
    bool isRemoteProject() const { return !_remoteFs.isNull(); }
    QSharedPointer<IRemoteFileSystem> remoteFs() const { return _remoteFs; }
    void setWorktreeDir(const QString& dir) { _worktreeDir = dir; _bashPermEval.setWorktreeDir(dir); }
    void setSubagentLaunchContext(const SubagentLaunchContext& ctx) { _launchCtx = ctx; }
    /// 运行中调整子代理并发上限（配置项 maxConcurrentSubagents）：调高后排队任务立即补位，
    /// 调低不打断已在跑的会话，只影响后续补位。
    void setSubagentMaxConcurrent(int n);
    /// 该子代理（sessionKey = SubagentSession 指针）是否仍在跑：回合收尾时用它区分
    /// "同步子代理已收口" 与 "异步子代理还在后台跑"，后者不能把卡片标成完成。
    bool isSubagentRunning(quintptr sessionKey) const;
    void setNodeToolEngine(INodeToolEngine* engine) { _nodeToolEngine = engine; }
    void setMCPSource(QObject* manager) {
        _mcpManager = manager;
        // MCP 工具走异步派发（见 dispatchMCPAsync），结果由 MCPManager 用信号回传。
        // 沿用 setMCPSource 这种"只依赖 QObject、不引入 MCPManager 头"的解耦方式，
        // 故这里用 SIGNAL/SLOT 字符串签名连接；同一 dispatcher 会被重复 set，用
        // Qt::UniqueConnection 防止重复连接。
        if (manager) {
            connect(manager, SIGNAL(mcpToolCallFinished(QString,QJsonObject)),
                    this, SLOT(onMCPToolCallFinished(QString,QJsonObject)), Qt::UniqueConnection);
        }
    }

    void setSandboxConfig(const SandboxConfig& config) { _sandboxConfig = config; _bashPermEval.setSandboxConfig(config); }
    const SandboxConfig& sandboxConfig() const { return _sandboxConfig; }
    SandboxMode sandboxMode() const { return _sandboxConfig.m_fsMode; }
    ApprovalPolicy approvalPolicy() const { return _sandboxConfig.m_approval; }

    void syncOutsideDirPermission(const QString& permission);

    PermissionEngine* permissionEngine() { return &_permissionEngine; }
    const PermissionEngine* permissionEngine() const { return &_permissionEngine; }

    void setAutoAllowAll(bool enabled) { _autoAllowAll = enabled; _bashPermEval.setAutoAllowAll(enabled); }
    bool autoAllowAll() const { return _autoAllowAll; }
    bool hasPendingInteraction() const;
    /// SecretCard 展示态（Phase 3 §3）：前端卡片就是"本会话 dispatcher 正挂着一张
    /// SecretCard"。派生自 wait-manager（而不是再往 ChatSession 镜像一份字段），
    /// 这样"显示中"和"可回答"永远是同一个事实，不会因为漏清字段而残留幽灵卡片。
    bool hasPendingSecretCard() const;
    /// 当前挂起的交互上下文（无挂起时返回默认构造；hasPendingSecretCard 为真时有效）。
    PendingInteractionContext currentPendingContext() const;

    bool isPathDenied(const QString& filePath) const;

    void executeAll(const QList<ToolCallRequest>& requests, const QJsonArray& assistantToolCalls);
    void cancelAll();
    /// 切换会话专用取消：工具循环/交互/在途 MCP 照常收掉，但后台子代理
    /// （异步 task / send_message 可续聊会话）保留继续跑 —— 切换对话不影响它们。
    void cancelForSwitch();
    void onUserConfirm(const QString& interactionId, bool accepted);
    void onUserConfirmAlways(const QString& interactionId);
    void onUserAnswer(const QString& interactionId, const QString& answer);

Q_SIGNALS:
    void toolResultReady(int index, const ToolCallResult& result);
    void allToolCallsCompleted(const QJsonArray& assistantToolCalls, const QJsonArray& toolResults);
    void interactionRequired(const PendingInteractionContext& ctx);
    void toolStarted(const QString& toolName);
    void subagentHistoryUpdated(quintptr sessionKey, const QString& agentName, const QJsonArray& displayHistory, const QString& ownerKey, const QString& personaName, const QString& personaAvatar);
    /// 异步子代理真正跑完（转发自 ConcurrentSubagentGroup）：前端卡片据此标完成并落盘。
    void subagentDisplayFinished(quintptr sessionKey, const QString& result);
    // ── 子代理权限请求转发（来自 ConcurrentSubagentGroup） ──
    void subagentPermissionRequired(const QString& requestId, const QString& toolName,
                                    const QString& filePath, const QString& operation,
                                    quintptr sessionKey);
    // ── 子代理 question 请求转发（来自 ConcurrentSubagentGroup） ──
    void subagentQuestionRequired(const QString& requestId, const QString& questionText,
                                  const QJsonArray& choices, bool allowEmpty,
                                  const QString& description, quintptr sessionKey);
    // ── 子代理完成转发（供 AIChatDialog 清理权限队列） ──
    void subagentFinished(int originalIndex, const ToolCallResult& result);
    // ── 用户允许 doom_loop 弹窗：上层（流控制器 20 次窗口）需同步重置 ──
    void doomLoopExempted();

private Q_SLOTS:
    /// MCP 工具异步完成（来自 MCPManager::mcpToolCallFinished）：收口成工具结果。
    void onMCPToolCallFinished(const QString& requestId, const QJsonObject& result);

private:
    void cancelImpl(bool keepBackgroundSubagents);
    void dispatchOne(const ToolCallRequest& req);
    void dispatchSync(const ToolCallRequest& req);
    void dispatchAsync(const ToolCallRequest& req);
    void dispatchMCPAsync(const ToolCallRequest& req);
    void dispatchInteractive(const ToolCallRequest& req);
    void dispatchConcurrentSubagent(const QList<ToolCallRequest>& taskRequests);
    void attachPostActionState(const QString& toolName, ToolCallResult& result);
    void onAsyncToolFinished();
    void onInteractionResolved(const QString& interactionId, const QVariant& response);
    void onInteractionTimedOut(const QString& interactionId);
    void onSubagentFinished(int originalIndex, const ToolCallResult& result);
    void checkCompletion();
    bool executeNodeTool(const QString& toolName, const QJsonObject& args, QString& resultOut, QString& errorOut);
    bool executeMCPTool(const QString& toolName, const QJsonObject& args, QString& resultOut, QString& errorOut, QJsonArray* imagesOut = nullptr);
    /// 名字形如 "<server>_<tool>" 且该 server 在 MCPManager 里登记过 = MCP 工具。
    /// 注册表是按名字静态登记的，MCP 工具名由用户配置的服务器决定，查表必然 miss。
    bool isMCPToolName(const QString& toolName) const;
    /// 解析 callTool/callMCPTool(Async) 的返回（content 数组 → 文本 + 图片）。
    static void parseMCPResult(const QJsonObject& mcpResult, QString& resultOut, QString& errorOut, QJsonArray* imagesOut);
    /// MCP 工具的唯一收口：无论异步回调还是同步回退，结果都经这里进 collector。
    void finishMCPTool(const ToolCallRequest& req, const QString& resultOut, const QString& errorOut, const QJsonArray& images);
    bool executeTodowrite(const QJsonObject& args, QString& resultOut, QString& errorOut);
    /// Gen UI：把 visualize 的 HTML 片段落到 <userDataRoot>/gen-ui/<sessionId>/<callId>.html。
    /// 回执里带路径：卡片可以"在浏览器打开"，历史里也能拿到一份不依赖参数解析的副本
    /// （参数里那份 html 仍随消息保存，供前端直接渲染）。
    bool executeVisualize(const QString& pageId, const QJsonObject& args,
                          QString& resultOut, QString& errorOut);
    /// 引用会话上下文拉取（对齐 ZCode read_session_context）：只读本工程会话目录，
    /// 模型带 focused query 按需取段。静态读盘，无交互。
    bool executeReadSessionContext(const QJsonObject& args, QString& resultOut, QString& errorOut);
    /// 工具搜索（对齐 ZCode tool search）：在未下发的 MCP 工具里按关键词检索，
    /// 命中的工具在本会话后续轮次中激活。只读缓存 + 写会话激活表，主线程执行。
    bool executeToolSearch(const QJsonObject& args, QString& resultOut, QString& errorOut);
    /// Long-term memory tools (Personal Agent · Phase 1): recall / remember / forget.
    /// Memory paths are resolved from the **originating session**'s botId/projectDir
    /// (same convention as PromptComposer::loadMemory). The write-audit actor for the
    /// bot scope is injected here as args["_actor"] using the session's bot name.
    bool executeMemoryTool(const QString& toolName, const QJsonObject& args,
                           QString& resultOut, QString& errorOut);
    /// Bot-to-bot messaging (Personal Agent · Phase 2): message_bot / list_bots.
    /// message_bot resolves the target by exact bot name and hands the item to
    /// BotMessageRouter; the sender identity and the exchange it answers come from
    /// the originating session (falling back to the default bot for unbound chats).
    /// create_bot (Phase 4) also lands here: it writes through BotRegistry::createBot
    /// (the single writer, so validation and persona assignment stay in one place).
    bool executeBotTool(const QString& toolName, const QJsonObject& args,
                         QString& resultOut, QString& errorOut);
    /// 群聊工具（Personal Agent · Phase 2 §4）：list_groups（花名册）与 group_post
    /// （往房间里发一条，随后由 GroupChatController 起一整轮异步发言），以及群管理
    /// create_group / update_group / delete_group / read_group_chat（DS Bot 同语义：
    /// create/delete 仅主 bot，update 主 bot 或该群 admin，读房间限成员）。
    /// group_round_parallel：群主在发言中决定本轮开工方式（并行/串行），只覆盖当前轮。
    bool executeGroupTool(const QString& toolName, const QJsonObject& args,
                          QString& resultOut, QString& errorOut);
    /// ask_user（Personal Agent · Phase 2）：**非阻塞**提问卡——校验参数并把卡片文本渲染成
    /// 工具回执（用户在下一条消息里回答）。不悬挂交互，所以 bot 问用户不会卡住整轮执行。
    /// 与阻塞式 question（InteractiveBlocking）互补：后者等答案、前者即答即走。
    bool executeAskUserTool(const QJsonObject& args, QString& resultOut, QString& errorOut);
    /// 能力工具（Personal Agent）：list/save/delete/attach/detach_capability。把 DS Bot 的
    /// 共享 skill/MCP 库映射到本机的 SkillManager（技能）与 MCPManager（服务器），
    /// 每-bot 启用关系复用既有覆盖表（bots/<id>/skills.json、mcps.json）。
    bool executeCapabilityTool(const QString& toolName, const QJsonObject& args,
                               QString& resultOut, QString& errorOut);
    /// Secrets 掩码（Personal Agent · Phase 3）：工具结果里的 secret 值（可能被 bash
    /// echo 出来、或读取到 secrets.json）在进历史/回执/前端卡片之前统一擦成 [secret:NAME]。
    /// 主线程（要读 parent() 会话的 botId）。
    void redactResultSecrets(ToolCallResult& result) const;
    static bool isNodeToolName(const QString& name);
    static bool isFileWriteToolName(const QString& name);
    static bool isFileReadToolName(const QString& name);
    static bool isBashToolName(const QString& name);
    static bool isBgControlCommand(const QString& cmd);
    bool containsPath(const QString& filePath) const;
    bool isPathOutsideProject(const QString& filePath) const;
    QString extractFilePath(const QString& toolName, const QJsonObject& args) const;
    QString toolNameToPermission(const QString& toolName) const;
    static bool isDoomLoop(const QList<QPair<QString, QString>>& recentCalls,
                           const QString& toolName, const QString& toolArgs);

    QPointer<AIChatDialog> _chatDialog;
    FileToolEngine* _fileToolEngine{nullptr};
    bool _autoAllowAll{false};
    INodeToolEngine* _nodeToolEngine{nullptr};
    TodoListModel* _todoModel{nullptr};
    ExecutionStrategyRegistry* _registry{nullptr};
    ToolResultCollector _collector;
    InteractionWaitManager* _waitManager{nullptr};
    ConcurrentSubagentGroup* _subagentGroup{nullptr};
    QSharedPointer<QAtomicInt> _cancelFlag{new QAtomicInt(0)};
    QList<QFutureWatcher<ToolCallResult>*> _activeWatchers;
    QJsonArray _assistantToolCalls;
    QMap<QString, ToolCallRequest> _interactionIdToRequest;
    SubagentLaunchContext _launchCtx;
    QString _projectDir;
    // 与 _projectDir 成对设置（只经 setProjectDir 写）：分开读会拿到"A 工程的路径 +
    // B 工程的本地/远端口径"，沙箱判定就废了。
    QSharedPointer<IRemoteFileSystem> _remoteFs;
    QString _worktreeDir;
    QPointer<QObject> _mcpManager;
    // 在途的 MCP 工具调用：requestId -> 请求快照。取消/析构时清空，迟到的完成回调丢弃。
    QHash<QString, ToolCallRequest> _mcpPendingRequests;
    int _mcpSeq{0};
    SandboxConfig _sandboxConfig;
    PermissionEngine _permissionEngine;
    BashPermissionEvaluator _bashPermEval;
    QList<QPair<QString, QString>> _recentToolCalls;
};

#endif
