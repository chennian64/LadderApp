#ifndef CONCURRENT_SUBAGENT_GROUP_H
#define CONCURRENT_SUBAGENT_GROUP_H

#include <QObject>
#include <QTimer>
#include <QQueue>
#include <QPointer>
#include <QSharedPointer>
#include <QHash>
#include <QStringList>
#include <functional>
#include "ToolExecutionTypes.h"
#include "AgentDef.h"
#include "PermissionEngine.h"
#include "IRemoteFileSystem.h"

class SubagentSession;
class AIChatDialog;
class ChatSession;
class AIProvider;
class FileToolEngine;
class FileChangeTracker;
class FileSnapshotManager;
class TodoListModel;
class INodeToolEngine;
class TokenUsageTracker;

struct SubagentLaunchContext {
    QVector<AgentDef> agents;
    QString currentAgent;
    AIProvider* provider{nullptr};
    AIProvider* openaiProvider{nullptr};
    AIProvider* anthropicProvider{nullptr};
    AIProvider* openaiResponsesProvider{nullptr};
    FileToolEngine* fileToolEngine{nullptr};
    TodoListModel* todoModel{nullptr};
    QString model;
    QString apiUrl;
    QString apiKey;
    QString thinkingMode;
    QJsonArray models;
    QJsonArray catalogModels;
    // 发起会话的显示名与 {session} 令牌：子代理按自己的模型条目解析自定义请求头时，
    // 会话名用于定位条目（落空再按模型 ID），令牌用于替换头值里的 {session}
    QString modelName;
    QString sessionToken;
    /** 发起会话 id：子代理的 `bash background` 日志按它归档，完成通知靠目录名认回会话
     *  （见 AIChatHelper::bgSessionDir / BackgroundTaskWatcher）。空 = 无归属。 */
    QString sessionId;
    /** 发起会话本身（QPointer：异步子代理可能比会话活得久）。异步完成时用它写回执、
     *  投递通知中心的跳转落点；为空则只投递通知，不唤醒模型。 */
    QPointer<ChatSession> hostSession;
    INodeToolEngine* nodeToolEngine{nullptr};
    std::function<QJsonArray(const AgentDef&, const AgentDef&)> filterToolsFn;
    // ── 文件变更追踪（用于回滚支持） ──
    FileChangeTracker* fileChangeTracker{nullptr};
    FileSnapshotManager* fileSnapshots{nullptr};
    int historyIndex{-1};       // 主对话历史索引
    // ── 沙盒权限配置（子代理继承主代理的沙盒策略） ──
    SandboxConfig sandboxConfig;
    PermissionEngine permissionEngine;
    bool autoAllowAll{false};
    QString projectDir;
    // 远程工程的 '/' 路径要按 POSIX 口径判沙箱；与 projectDir 成对，null = 本地
    QSharedPointer<IRemoteFileSystem> remoteFs;
    TokenUsageTracker* usageTracker{nullptr};
    /** 首字等待看门狗毫秒（子代理流式超时无首字时后台重发；<=0 关闭） */
    int firstTokenTimeoutMs{300000};
    /** 同一批任务同时在跑的子代理上限（配置项 maxConcurrentSubagents，下限 1） */
    int maxConcurrentSubagents{10};
    /** 前台子代理直接改后台执行（配置项 autoBackgroundEnabled）：
     *  true = task 一律按 run_in_background 启动，父代理立刻拿到 agentId 等通知；
     *  false = 保持原逻辑，前台同步等结果（默认）。 */
    bool autoBackgroundEnabled{false};
    // ── 子代理上下文压缩策略 ──
    // 与主代理共用同一张预算表（TokenOptimizer::thresholdForWindow）：
    // 触发线 = min(window × compactionPercent%, window − min(maxOut,21K) − 13K)：
    // 用户百分比只能更早触发，ZCode 那条线是上限。
    bool compactionAuto{true};
    double compactionPercent{80.0};
    int compactionReserved{0};
    /** 主代理已解析的模型窗口（modelContextLimit/OutputLimit）。子代理自己的模型
     * 条目解析失败时以此为兜底 —— 硬编码 128K 会让大窗口模型的子代理按错误
     * 触发线提前压缩（实测 256422 的模型被按 128000 算成 99000 的线）。0 = 未知。 */
    int contextLimit{0};
    int outputLimit{0};
    /** 微压缩开关（默认关，与 ZCode 一致）：开启后清掉的老工具结果写回子代理历史 */
    bool microcompact{false};
    /** 单条工具结果回显上限（字符）：与主代理同一配置项 tokenOpt.toolResultMaxChars。
     *  子代理不持有 TokenOptConfig，由这里随启动上下文下发。 */
    int toolResultMaxChars{4000};
    // ── 子代理拟人化：persona 池（[{name, agent, avatar}]），launchOne 按 agent 身份随机分配 ──
    QJsonArray personas;
};

class ConcurrentSubagentGroup : public QObject
{
    Q_OBJECT
public:
    explicit ConcurrentSubagentGroup(QObject* parent = nullptr);
    ~ConcurrentSubagentGroup();

    void launchAll(const QList<ToolCallRequest>& taskRequests,
                   const SubagentLaunchContext& launchCtx,
                   QSharedPointer<QAtomicInt> cancelFlag);
    /// 父代理按 agentId 发消息：空闲会话立刻在后台续跑（queued=false）；仍在跑的会话
    /// 入队，等本轮收尾后自动开下一轮再投递（queued=true，ZCode 同语义）。
    /// @return true = 已受理；false = error 有值
    bool sendMessage(const QString& agentId, const QString& message, QString* error,
                     bool* queued = nullptr);
    /// 该显示会话（sessionKey = SubagentSession 指针）是否仍在跑：异步子代理的父回合
    /// 已经结束，回合收尾时不能把还在跑的卡片标成 completed。
    bool isSubagentRunning(quintptr sessionKey) const;
    void cancelAll();
    /// 切换会话专用取消：只收掉挂在父回合工具循环上的同步批次与排队请求；
    /// 后台/可续聊会话（_agents）原样保留继续跑 —— 切换对话不影响异步子代理，
    /// 完成通知与卡片实时流照常走。@return 保留的后台会话数。
    int cancelForSwitch();
    /// 运行中调整并发上限：调高后排队任务立即补位；调低不打断在跑的会话，
    /// 只影响后续补位（与 ZCode 工作流"运行中改并发"同语义）。
    void setMaxConcurrent(int n);
    // 修复 BUG-19：主代理 autoAllowAll 动态查询（由 ToolExecutionDispatcher 注入，
    // 子代理权限判断实时反映主代理状态，不再依赖 launch 时的静态拷贝）
    void setAutoAllowAllQuery(std::function<bool()> fn) { _autoAllowAllQuery = std::move(fn); }
    // 模型视觉能力查询透传（子代理据此决定是否注入计算机使用策略 / 附状态截图）
    void setModelVisionQuery(std::function<bool(const QString&)> fn) { _modelVisionQuery = std::move(fn); }

Q_SIGNALS:
    void subagentFinished(int originalIndex, const ToolCallResult& result);
    void allSubagentsCompleted();
    void subagentError(int originalIndex, const QString& error);
    void subagentHistoryUpdated(quintptr sessionKey, const QString& agentName, const QJsonArray& displayHistory, const QString& ownerKey, const QString& personaName, const QString& personaAvatar);
    /// 异步子代理真正跑完（deliverAgentCompletion 时发）：父回合早在启动时就结束了，
    /// 前端卡片不能跟着回合结束标完成，只能等这个信号。result 用于落盘卡片正文。
    void subagentDisplayFinished(quintptr sessionKey, const QString& result);
    // ── 子代理权限弹窗请求（转发到主代理） ──
    void permissionRequired(const QString& requestId, const QString& toolName,
                            const QString& filePath, const QString& operation,
                            quintptr sessionKey);
    // ── 子代理 question 工具请求(转发到主代理) ──
    void questionRequired(const QString& requestId, const QString& questionText,
                          const QJsonArray& choices, bool allowEmpty,
                          const QString& description, quintptr sessionKey);

private Q_SLOTS:
    void onSubagentSessionFinished(const QString& result, const QString& status);
    void onSubagentTimeout();

private:
    void launchOne(const ToolCallRequest& req, const SubagentLaunchContext& launchCtx);
    /// 异步子代理完成：投递通知中心 + 写隐藏回执唤醒父代理（与 bash 后台任务同管线）。
    void deliverAgentCompletion(SubagentSession* session, const QString& result,
                                const QString& status);
    QString makeAgentId();
    void pruneAgents();

    QList<QPointer<SubagentSession>> _sessions;
    /// agentId → 子代理会话（含已完成、可按 id 续聊的）。生命周期归本组，
    /// 只淘汰最老的已完成会话（kMaxRetainedAgents）。
    QHash<QString, QPointer<SubagentSession>> _agents;
    QHash<SubagentSession*, QString> _sessionToAgentId;
    QStringList _agentOrder;   // 完成顺序：续聊/淘汰都按它
    int _agentSeq{0};
    ConcurrentSubagentContext _context;
    QTimer* _timeoutTimer{nullptr};
    QSharedPointer<QAtomicInt> _cancelFlag;
    QQueue<ToolCallRequest> _queuedRequests;
    int _totalRequested{0};
    int _completedCount{0};
    QMap<SubagentSession*, int> _sessionToOriginalIndex;
    QMap<SubagentSession*, QString> _sessionToToolCallId;
    QMap<quintptr, QString> _sessionKeyToAgentName;
    QMap<quintptr, QJsonArray> _sessionKeyToDisplayHistory;
    // ── 拟人化：sessionKey → 分配的 persona（name/avatar key） ──
    QMap<quintptr, QJsonObject> _sessionKeyToPersonas;
    QStringList _usedPersonaNames;   // 同一批 launch 内已用名字（避免同批重复）
    SubagentLaunchContext _launchCtx;
    std::function<bool()> _autoAllowAllQuery;  // 修复 BUG-19：透传给每个 SubagentSession
    std::function<bool(const QString&)> _modelVisionQuery;  // 模型视觉能力查询透传
};

#endif
