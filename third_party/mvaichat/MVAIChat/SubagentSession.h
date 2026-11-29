#ifndef SUBAGENTSESSION_H
#define SUBAGENTSESSION_H
#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QList>
#include <QString>
#include <QAtomicInt>
#include <QElapsedTimer>
#include <functional>
#include "MVAIChat_global.h"
#include "AgentDef.h"
#include "ToolExecutionTypes.h"
#include "PermissionEngine.h"
#include "BashPermissionEvaluator.h"
#include "SSEStreamClient.h"
class AIProvider;
class FileToolEngine;
class FileChangeTracker;
class FileSnapshotManager;
class QTimer;
class AIStreamProcessor;
class TodoListModel;
class ExecutionStrategyRegistry;
class INodeToolEngine;
class TokenUsageTracker;
class MVAICHAT_EXPORT SubagentSession : public QObject
{
    Q_OBJECT
public:
    explicit SubagentSession(const QString& agentName,
                             const AgentDef& agentDef,
                             const QString& prompt,
                             const QJsonArray& filteredTools,
                             AIProvider* provider,
                             AIProvider* anthropicProvider,  // for SSE format auto-detection
                             FileToolEngine* fileToolEngine,
                             TodoListModel* todoModel,
                             INodeToolEngine* nodeToolEngine,
                             const QString& model,
                             const QString& apiUrl,
                             const QString& apiKey,
                             const QString& thinkingMode,
                             int contextLimit,
                             int outputLimit,
                             QObject* parent = nullptr,
                             FileChangeTracker* fileChangeTracker = nullptr,
                             FileSnapshotManager* fileSnapshots = nullptr,
                             int historyIndex = -1,
                             // ── 沙盒权限继承自主代理 ──
                              const SandboxConfig& sandboxConfig = SandboxConfig(),
                              const PermissionEngine& permissionEngine = PermissionEngine(),
                              bool autoAllowAll = false,
                              const QString& projectDir = QString(),
                              // 远程工程的 '/' 路径必须按 POSIX 口径判沙箱，与 projectDir 成对传入
                              const QSharedPointer<IRemoteFileSystem>& remoteFs = nullptr,
                              // ── 拟人化：随机分配的 persona（名字+头像 key） ──
                              const QString& personaName = QString(),
                              const QString& personaAvatar = QString());
    ~SubagentSession();
    void start();
    /// 按 agentId 续聊（ZCode SendMessage → resumeFromStore）：保留上一轮完整历史，
    /// 追加一条 user 消息后重新开流。只在非 running 状态调用（调用方负责判定）。
    void resumeWithPrompt(const QString& prompt);
    /// 运行中收到的父代理消息：排队，等本轮自然收尾后接着开下一轮再投递
    /// （ZCode deliverMessageToRunningAgent → registry.queueMessage 语义）。
    void queuePrompt(const QString& prompt);
    void abort(const QString& reason = QStringLiteral("[Aborted by user]"));
    QString agentName() const;
    QString personaName() const { return m_personaName; }
    QString personaAvatar() const { return m_personaAvatar; }
    QString status() const;
    QString result() const;
    // 修复 BUG-19：注入动态 autoAllowAll 查询（由 ConcurrentSubagentGroup 从主代理链路传入）
    void setAutoAllowAllQuery(std::function<bool()> fn) { m_autoAllowAllQuery = std::move(fn); }
    // ── 宿主会话 id（发起这个子代理的 ChatSession） ──
    // 子代理自己不是 ChatSession，但它跑 `bash background` 时产生的任务必须能认回宿主：
    // 日志落在 <tmp>/mvaichat-bg/<宿主 id>/，BackgroundTaskWatcher 用目录名反查归属，
    // 宿主空闲时才会把"后台任务完成，请继续"的通知送回去（见 AIChatHelper::bgSessionDir）。
    // 用 QObject 动态属性承载而不加数据成员：SubagentSession 的 sizeof 是跨 DLL 的 ABI 约定
    // （见 MEMORY 的 ABI 雷区清单），加成员等于改布局。
    void setHostSessionId(const QString& id) { setProperty("mv_hostSessionId", id); }
    QString hostSessionId() const { return property("mv_hostSessionId").toString(); }
    // 注入"该模型是否能接收图片"的查询（按模型名）。影响两处：① 系统提示是否附带
    // 计算机使用策略；② 输入类工具执行后是否附状态截图。未注入时按"能看图"处理。
    void setModelVisionQuery(std::function<bool(const QString&)> fn) { m_modelVisionQuery = std::move(fn); }
    bool modelCanReceiveImages() const;
Q_SIGNALS:
    void textDelta(const QString& delta);
    void thinkingDelta(const QString& delta);
    void finished(const QString& result, const QString& status);
    void toolRunning(const QString& toolName);
    void toolCallStarted(const QString& toolName, const QString& toolArgs);
    void toolCallFinished(const QString& toolName, const QString& result);
    void assistantMessage(const QString& content, const QString& thinking, const QJsonArray& toolCalls);
    void historyUpdated(const QJsonArray& displayHistory);
    // ── 子代理交互式权限请求（由 checkToolPermission 触发） ──
    void permissionRequired(const QString& requestId, const QString& toolName,
                            const QString& filePath, const QString& operation,
                            quintptr sessionKey);
    // ── 批量权限全部回复后通知外部（供 AIChatDialog 刷新 UI） ──
    void batchPermissionsCompleted(quintptr sessionKey);
    // ── 子代理 question 工具请求(转发给主代理显示弹窗) ──
    void questionRequired(const QString& requestId, const QString& questionText,
                          const QJsonArray& choices, bool allowEmpty,
                          const QString& description, quintptr sessionKey);
public:
    QJsonArray fullHistory() const;
    /// 上下文占用（估算，子代理卡片环形进度用）：下一次请求会带上的消息历史 token
    /// 估算 / 该子代理模型的上下文窗口。口径与自动压缩一致 —— 只算消息历史，不含
    /// system prompt 与工具定义；used = 0 表示还没发过请求。值走动态属性、不加数据
    /// 成员（sizeof(SubagentSession) 是跨 DLL 的 ABI 约定）。
    int contextUsedTokens() const { return property("mv_ctxUsedTokens").toInt(); }
    int contextLimitTokens() const { return m_contextLimit; }
    // ── 全局唯一 ownerKey（用于 TodoListModel 隔离，避免子代理指针复用风险） ──
    QString ownerKey() const { return m_ownerKey; }
    // ── 权限引擎访问（供 AIChatDialog 检查 AlwaysAllow 用） ──
    PermissionEngine* permissionEngine() { return &m_permissionEngine; }
    const PermissionEngine* permissionEngine() const { return &m_permissionEngine; }
    // ── 交互式权限回复 ──
    void answerPermission(const QString& requestId, bool allow, bool alwaysAllow);
    // ── 主代理回复子代理的 question 请求 ──
    void answerSubagentQuestion(const QString& requestId, const QString& answer);
    // ── 续行执行（批量权限回复后调用） ──
    void continueExecuteSubagentTools();
    void setMaxToolCalls(int max) { m_maxToolCalls = max; }
    // Whole-session timeout. 0 (or less) disables the watchdog entirely — used for
    // `general`, whose multi-step jobs legitimately run past the 30-minute default.
    // Non-inline: it also re-arms the watchdog interval (defined in the .cpp).
    void setTimeoutMs(int ms);
    /** 首字等待看门狗（毫秒，默认 5 分钟）：流式超时未收到首个内容 token 时
     *  静默重发同一请求（最多 kMaxFirstTokenRetries 次）；<=0 关闭 */
    void setFirstTokenTimeoutMs(int ms) { m_firstTokenTimeoutMs = ms; }
    /** 上下文压缩策略（与主代理共用同一张预算表）。
     *  ZCode 对齐：子代理就是一个完整 AgentRuntime，压缩走同一套 auto/reactive 逻辑，
     *  只有 manual（/compact）没有入口。因此这里只接"开关 + 触发百分比 + 额外预留"，
     *  阈值本身由 TokenOptimizer::thresholdForWindow 按 ZCode 预算表收紧。
     *  注：状态走 QObject 动态属性而不是数据成员 —— SubagentSession 的 sizeof 是跨 DLL
     *  的 ABI 约定（见 MEMORY 的 ABI 雷区清单）。 */
    void setCompactionPolicy(bool autoEnabled, double percent, int reserved)
    {
        setProperty("mv_compactionOff", !autoEnabled);
        setProperty("mv_compactionPercent", percent);
        setProperty("mv_compactionReserved", reserved);
    }
    /** 微压缩开关（默认关，与 ZCode 一致）：开启后清掉的老工具结果**写回 m_chatHistory**，
     *  下一轮只追加新消息，不再从原始历史重算（ZCode messageHistory.replaceMessages）。 */
    void setMicrocompactEnabled(bool v) { setProperty("mv_microcompact", v); }
    /** 单条工具结果进入历史时保留的字符数（与主代理同一配置项 tokenOpt.toolResultMaxChars）。
     *  子代理不持有 TokenOptConfig，故由启动方（ConcurrentSubagentGroup / 主代理）下发；
     *  同样走动态属性，不加数据成员（sizeof 是跨 DLL 的 ABI 约定）。
     *  非 inline：取值兜底用 AIChatHelper 的常量，避免在头文件里 include 整包 helper。 */
    void setToolResultMaxChars(int v);
    /** 模型条目的自定义请求头（设置页「请求头」，{session} 已由调用方替换）：
     *  网关要求的头缺失时子代理流式请求会被直接拒绝，而错误只显示在子代理卡片上 */
    void setCustomHeaders(const QJsonObject& h) { m_customHeaders = h; }
    // 到限收尾（工具次数上限 / 整体时限 / 死循环）：剥离工具做最后一次请求，
    // 让子代理基于已有证据输出结论，而不是直接 fail 退出只剩一句错误文案。
    // 该开关只决定收尾轮要求的输出格式：评估器要 JSON 裁决，其余要自然语言总结。
    void setForceFinalWithoutTools(bool v) { m_forceFinalWithoutTools = v; }
    // ── 流程验证修复循环（防止跑飞） ──
    void setFlowBuildingMode(bool v) { _isFlowBuildingMode = v; }
    void setUsageTracker(TokenUsageTracker* t) { m_usageTracker = t; }
private:
    void sendRequest();
    void onStreamFinished();
    /// 一轮开始的公共重置（工具累积器 / 重试计数 / 压缩跟踪 / 看门狗）。
    /// start() 与 resumeWithPrompt() 共用；不碰历史（续聊要保留）。
    void resetTurnState();
    /// 追加一条 user 消息并开流（不做 running 守卫：排队消息在收尾点直接接着跑）。
    void beginTurnWithPrompt(const QString& prompt);
    /// 取队首排队消息（队列存动态属性 mv_pendingMessages，不进 sizeof）。
    QString takePendingPrompt();
    void onFirstTokenTimeout();
    void armFirstTokenWatchdog();
    /// 到限收尾：剥离工具 → 注入"只输出结论"的用户消息 → 重发一轮（无工具）。
    /// 收尾轮自带看门狗（kFinalRoundTimeoutMs），超时则用已累积内容兜底收口。
    void requestFinalConclusion(const QString& limitReason);
    /// 收尾轮超时兜底：用已累积/最后一段正文收口，别让子代理卡片空白退出。
    void onFinalRoundTimeout();
    /// 收尾轮注入的用户提示：评估器要 JSON 裁决，其余要自然语言总结。
    QString buildFinalConclusionPrompt() const;
    void executeSubagentTools();
    void finalizeAsyncToolExecution();
    // ── 上下文压缩（ZCode 对齐：auto 摘要 + 按轮保留 + 纯投影 microcompact）──
    /// 自动压缩触发线：与主代理同表（compactionPercent + ZCode 预算上限）
    int compactionAutoLine() const;
    /// 压缩提示词：与主代理同一个源（prompts/system_compaction_prompt.txt）
    QString compactionSystemPrompt() const;
    /// 超线时发起摘要请求（异步）。返回 true 表示已发起，调用方必须立即 return，
    /// 等摘要回来由 applyHistoryCompaction 重建历史后再重发；false = 条件不足/未超线。
    bool startHistoryCompaction(const QJsonArray& projected, int autoLine);
    /// 摘要落地：m_chatHistory 重建为 [摘要 user 消息] + 保留的最近 1 组原文
    /// （ZCode selectCompactEntries：auto/reactive 保留 1 组，绝不劈开 tool_calls 与结果）
    void applyHistoryCompaction(const QString& summary, const QJsonArray& recentMsgs);
    /// 连续失败熔断（ZCode MAX_CONSECUTIVE_AUTOCOMPACT_FAILURES = 3）
    static constexpr int kMaxAutoCompactFailures{3};
    /// 摘要请求超窗降级上限（ZCode MAX_COMPACT_PROMPT_TOO_LONG_RETRIES = 3）：
    /// 每次从最老的组整组丢弃后重试，丢到顶就判压缩失败。
    static constexpr int kMaxPromptTooLongRetries{3};
    /// 主请求超窗 → reactive compact 的次数上限（与摘要降级是两件事，别共用常量）
    static constexpr int kMaxReactiveCompactRetries{2};
    void beginPhase1PreCheck();
    void runPhase3MainLoop(int startResultIndex, const QJsonArray& startSavedCalls);
    // ── 子代理拟人化：把"已提交历史 + 实时进行中消息"合并后推送，供前端展示四态 ──
    void emitLiveHistory();
    /// 提交一条展示历史并给新到的末条打上到达时间戳（ts，epoch ms）：前端子代理
    /// 卡片按首末时间戳显示「已用 N 次工具 / 已处理时长」进度（前后端同机同时钟，
    /// 运行中的秒数由前端本地每秒自走，不依赖推送节奏）
    void emitDisplayUpdate();
    /// 把上下文占用（估算）盖在展示历史的一条消息上（ctxUsed / ctxLimit）：前端从
    /// 末条读取，画卡片上那颗「上下文已用 x%」的环形进度。与 ts 同一条路 —— 只带
    /// 当前这一拍的值，完成后冻结在最后一次请求的估算上。
    void stampContextUsage(QJsonObject& msg) const;
    /// 单步流式计时（与主代理 AIChatDialog::collectStreamTiming 同口径）：totalMs 自
    /// 发出请求起算、含本步工具执行；写进展示历史 assistant 消息的 timing 字段，供
    /// 前端思考行/工具摘要行显示「⏱ x.xs」。计时器无效（尚未发过请求）时返回空对象
    QJsonObject collectStepTiming() const;
    /// 内容 delta 高频路径的节流版：combined 数组的 append 触发 detach = 全量
    /// displayHistory 深拷贝，每 delta 一次是流式期间最大 GUI 热点（O(N²) 增长）。
    /// 按 ~100ms 合并推送（与显示推送节流同级）；阶段切换处仍直接 emitLiveHistory
    void scheduleLiveHistory();
    QString buildSystemPrompt() const;
    // 追加共享上下文（环境 / 日期 / git / 项目记忆），与主代理保持一致
    QString buildSharedContextPrompt() const;
    QJsonObject buildToolResultMessage(const QString& toolName, const QString& toolCallId,
                                         const QString& result, const QString& error,
                                         const QJsonObject& args,
                                         const QJsonArray& images = QJsonArray()) const;
    // ── 子代理沙盒权限检查 ──
    bool checkToolPermission(const QString& toolName, const QJsonObject& args,
                             QString& errorOut);
    // ── 非阻塞权限检查（批量模式用）：返回 Allow/Deny/Ask，但不等待用户回复 ──
    enum class PermCheck { Allow, Deny, Ask };
    struct PermCheckResult {
        PermCheck result = PermCheck::Allow;
        QString error;
        QString permissionKey;   // for alwaysAllow rule
        QString displayPath;     // what to show in UI
        QString alwaysPattern;   // what to persist for alwaysAllow
    };
    PermCheckResult checkToolPermissionNoBlock(const QString& toolName, const QJsonObject& args);
    bool isPathOutsideProject(const QString& filePath) const;
    // ── 流程验证修复循环 ──
    bool handleFlowRepair();
    // ── 交互式权限等待（PermissionEngine 返回 Ask 时调用，旧模式保留兼容） ──
    bool requestInteractivePermission(const QString& permKey,
                                      const QString& toolName,
                                      const QString& filePath);
    // ── 交互式 question 等待(question 工具,转发给主代理弹窗,阻塞等用户回答) ──
    QString requestInteractiveQuestion(const QString& toolCallId, const QJsonObject& args);
    QJsonArray m_chatHistory;
    QJsonArray m_pendingToolCalls;
    QMap<int,QJsonObject> m_anthropicBlocks;
    QJsonArray m_originalHistory;
    QJsonArray m_displayHistory;
    // ── 子代理拟人化：实时流式状态（合并到 displayHistory 推送，供前端四态） ──
    bool m_liveActive{false};
    QString m_liveToolName;   // 当前正在执行的工具名（执行阶段）
    int m_contextLimit;
    int m_outputLimit;
    QString m_agentName;
    AgentDef m_agentDef;
    QString m_prompt;
    // ── 拟人化：随机分配的 persona（名字+头像 key） ──
    QString m_personaName;
    QString m_personaAvatar;
    QJsonArray m_filteredTools;
    AIProvider* m_provider{nullptr};
    AIProvider* m_anthropicProvider{nullptr};
    FileToolEngine* m_fileToolEngine{nullptr};
    INodeToolEngine* m_nodeToolEngine{nullptr};
    // ── 流程验证修复循环状态 ──
    bool _isFlowBuildingMode{false};
    int _repairIteration{0};
    int _consecutiveNoToolCallRounds{0};
    static constexpr int _maxRepairIterations{3};
    TodoListModel* m_todoModel{nullptr};
    QString m_model;
    QString m_apiUrl;
    QString m_apiKey;
    QString m_thinkingMode;
    QString m_status{"running"};
    QString m_result;
    QString m_accumulatedContent;
    QString m_accumulatedThinking;
    SSEStreamClient* m_streamClient{nullptr};
    SSEStreamClient::ErrorInfo m_lastStreamError;
    QTimer* m_timeoutTimer{nullptr};
    QTimer* m_liveHistoryThrottle{nullptr};  // emitLiveHistory 的 ~100ms 合并节流
    AIStreamProcessor* m_streamProcessor{nullptr};
    TokenUsageTracker* m_usageTracker{nullptr};
    int m_toolCallCount{0};
    // Fallback cap for a launch site that forgets to inject the per-agent value
    // (AIChatHelper::subagentMaxToolCalls). 0 = unlimited: the counter never fails the
    // session — only doom-loop detection / the timeout watchdog can stop it, and both
    // now end with a conclusion round instead of an empty bail-out.
    int m_maxToolCalls{500};
    bool m_forceFinalWithoutTools{false};
    // ── 到限收尾：工具次数上限 / 整体时限 / 死循环触发时，让子代理输出结论而非空退出 ──
    bool m_finalRoundActive{false};      // 正在走收尾轮（期间不再受整体时限约束）
    QString m_finalRoundReason;          // 收尾原因（写进结果前缀，告诉调用方被截断）
    QString m_lastPartialContent;        // 最近一次有实质内容的正文（跨轮保留，收尾轮空回时兜底）
    QTimer* m_finalRoundTimer{nullptr};  // 收尾轮看门狗（收尾轮自己也不能无限等）
    bool m_finalRoundAborting{false};    // 收尾轮打断在途流时吞掉 streamFinished
    static constexpr int kFinalRoundTimeoutMs{120000};  // 收尾轮上限 2 分钟
    // ── Doom loop 检测：连续相同签名（工具名+参数）的工具调用 ──
    struct ToolCallSig { QString name; QString args; };
    QList<ToolCallSig> m_recentToolCallSigs;
    static constexpr int kDoomLoopThreshold{10};
    bool isDoomLoopDetected() const;
    int m_timeoutMs{1800000};
    int m_sseTransferTimeoutMs{300000};   // SSE 传输超时(5分钟,与整体执行超时解耦)
    // ── 首字等待看门狗（长程任务防挂断：超时静默重发同一请求） ──
    QTimer* m_firstTokenTimer{nullptr};
    int m_firstTokenTimeoutMs{300000};
    int m_firstTokenRetryCount{0};
    bool m_firstTokenResending{false};    // 静默中止期间吞掉 streamFinished
    static constexpr int kMaxFirstTokenRetries{5};
    // 模型条目自定义请求头（见 setCustomHeaders）
    QJsonObject m_customHeaders;
    // ── 模型无响应自动恢复（与主代理 autoRecoverTurn 同策略：空响应/纯思考时注入纠正消息重发） ──
    int m_autoRecoveryCount{0};
    static constexpr int kMaxAutoRecovery{2};
    ExecutionStrategyRegistry* m_strategyReg{nullptr};
    QMap<int, ToolCallResult> m_asyncResults;
    QMap<int, QJsonObject> m_asyncResultArgs;
    int m_asyncPendingCount{0};
    QJsonArray m_asyncSavedAssistantToolCalls;
    QSharedPointer<QAtomicInt> m_asyncCancelFlag{new QAtomicInt(0)};
    QNetworkAccessManager* m_nam{nullptr};
    // ── 文件变更追踪（用于回滚支持） ──
    FileChangeTracker* m_fileChangeTracker{nullptr};
    FileSnapshotManager* m_fileSnapshots{nullptr};
    int m_historyIndex{-1};     // 主对话历史索引，用于 rewind 定位
    // ── 沙盒权限配置（继承自主代理） ──
    SandboxConfig m_sandboxConfig;
    PermissionEngine m_permissionEngine;
    BashPermissionEvaluator m_bashPermEval;
    bool m_autoAllowAll{false};
    QString m_projectDir;
    QSharedPointer<IRemoteFileSystem> m_remoteFs;   // null = 本地工程，与 m_projectDir 成对
    // 修复 BUG-19：动态查询主代理 autoAllowAll 的注入函数（qobject_cast<AIChatDialog*>(parent())
    // 恒 nullptr——本对象 parent 是 ConcurrentSubagentGroup；为空时回退静态拷贝 m_autoAllowAll）
    std::function<bool()> m_autoAllowAllQuery;
    // 模型视觉能力查询（按模型名）；未注入时视为可看图（与 modelIsMultimodal 缺省一致）
    std::function<bool(const QString&)> m_modelVisionQuery;
    // ── 全局唯一 ownerKey（避免 quintptr 指针被复用导致 todos 串到错误的子代理） ──
    QString m_ownerKey;
    // ── 异步权限等待状态（完全事件驱动，无 QEventLoop） ──
    bool m_asyncPermPending{false};
    int m_asyncPermTotal{0};          // 批量权限总数
    QStringList m_asyncPermRequestIds; // 所有 Ask 的 requestId
    QMap<QString, bool> m_asyncPermResults; // requestId → granted (true/false)
    QList<int> m_asyncPermAskIndices;  // 需要 Ask 的 resultIndex 列表
    QMap<int, QString> m_asyncPermErrorMap; // resultIndex → Deny 错误信息
    QMap<QString, QString> m_asyncPermKeyMap;   // requestId → permKey（用于 alwaysAllow）
    QMap<QString, QString> m_asyncPermPathMap;  // requestId → filePath（用于 alwaysAllow）
    QMap<QString, QString> m_asyncPermAlwaysMap;// requestId → alwaysPattern（用于 alwaysAllow）
    // ── 旧单次权限等待状态（保留兼容） ──
    class QEventLoop* m_permissionLoop{nullptr};
    QString m_permissionRequestId;
    bool m_permissionResult{false};
    bool m_permissionAlwaysAllow{false};
    // ── 交互式 question 等待状态(QEventLoop 模式) ──
    class QEventLoop* m_questionLoop{nullptr};
    QString m_questionRequestId;
    QString m_questionAnswer;
    // ── 单步流式计时（同主代理 AIChatStreamController 口径；见 collectStepTiming） ──
    QElapsedTimer m_streamTimer;   // 起点＝发出请求（sendRequest 内 start）
    qint64 m_firstTokenMs{-1};     // 首个内容事件相对起点的 TTFT；<0 = 没等到内容 token
    qint64 m_lastContentMs{-1};    // 末个带增量内容事件时刻（逐 token 窗口右端）
    int m_contentReadBursts{0};    // 带内容的网络读次数；<2 = 整包缓冲，速度不可测
    bool m_readHasContent{false};  // 本次读是否带过内容（streamReadyRead 时结算）
    int m_lastRequestCompletionTokens{0};  // 本轮 API 回传的输出 token 数（speed 精度用）
};
#endif


