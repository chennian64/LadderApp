#ifndef CHATSESSION_H
#define CHATSESSION_H
#include <QObject>
#include <QString>
#include <QByteArray>
#include <QJsonArray>
#include <QJsonObject>
#include <QMap>
#include <QQueue>
#include <QSet>
#include <QStringList>
#include <QUuid>
#include <atomic>
#include <memory>
#include "MVAIChat_global.h"

// 前向声明（共享服务与子组件均通过指针注入，避免头文件膨胀）
class AIChatManager;
class AIChatStreamController;
class AIStreamProcessor;
class TodoListModel;
class TokenUsageTracker;
class FileChangeTracker;
class AIProvider;
class FileToolEngine;
class SkillManager;
class MCPManager;
class GitManager;
class AgentRegistry;
class AIConfigManager;
class SubagentSession;
class QNetworkAccessManager;
class SSEStreamClient;
class AIChatDialog;
class ToolExecutionDispatcher;
class WechatController;
class GoalEvaluator;
class SpecWorkflowController;
class GoalModeController;
class FileManagerPanel;
class QThreadPool;
struct ChatSaveSlot;

/// 排队消息条目：文本 + 可选的 display_segments（prompt token 高亮显示，
/// 中途排队发送时保留，前端才能渲染 chip 高亮而不是原始文本）。
/// images：排队时随消息带走的图片附件（前端附件数组 {filename,mime,dataUrl}）——
/// enqueue 即从会话的 _pendingAttachedImages 取走，flush / 编辑取回时原样还原，
/// 否则图片会残留在会话里，被下一条不带图的直接发送消息捡走。
struct PendingPrompt
{
    QString text;
    QString displaySegmentsJson;
    QJsonArray images;
    /// Set from the front end (the row's "发送" button): this entry is injected at the next
    /// gap between two model calls instead of waiting for the turn to finish. Off by
    /// default -- a queued message holds until the reply reaches [Done].
    bool sendAtGap{false};
};

/// 单个对话会话（Phase 1 骨架）。
/// 规划（plan.md）：单对话状态（_chatFile/_chatManager/_streamController/_isSending/...）
/// 与单对话行为（sendMessage/startStreaming/handleStreamFinished/executeToolCalls/rewindToMessage/...）
/// 整体迁入本类；共享服务（Provider/FileToolEngine/Skill/MCP/Git/...）经 setXxx 注入。
/// 当前阶段仅建立类结构 + Registry 接入，方法与字段的迁移在后续迭代逐步进行。
class MVAICHAT_EXPORT ChatSession : public QObject
{
    Q_OBJECT
public:
    explicit ChatSession(const QString& id, QObject* parent = nullptr);

    QString id() const { return _id; }
    QString name() const { return _name; }
    void setName(const QString& n) { _name = n; }

    // ── 单会话接口（方法体待从 AIChatDialog 迁移） ──
    void sendMessage(const QString& text, const QString& displaySegmentsJson = QString(),
                     const QString& displayType = QString());
    /// 发送排队消息：条目里的图片附件先回填 _pendingAttachedImages 再发送
    /// （enqueue 时已取走，不能落到会话级残留状态上等别人捡）
    void sendQueuedPrompt(const PendingPrompt& pp);
    void newChat(bool persistEmpty = true);
    void loadChat(const QString& file);
    /// 与 loadChat 同语义，但**读会话库 + JSON 解析**挪到 worker 线程执行：
    /// 冷会话（本进程没加载过）首次打开时，历史消息要整批重建，曾整份 5MB JSON
    /// 实测 ~400ms 全钉在 GUI 线程上。
    ///
    /// 这里没有做成纯回调：冷加载之后紧跟一整套"激活 + 通知前端"的编排（loadChatInternal、
    /// syncSessionForSwitch 的调用方都在下一行继续往下走），改回调要动 5 个调用点的顺序；
    /// 而本函数只是把 CPU 挪走 —— 等待用局部事件循环，**画面/定时器/网络回调照常处理**，
    /// 只屏蔽用户输入（ExcludeUserInputEvents），避免在"半个切换"里重入第二次切换。
    /// 返回 false = 会话不存在（等价 loadChat 的早退，调用方照旧继续）。
    bool loadChatAsync(const QString& file);
    void saveChat();
    /// 本会话的历史是否已在本进程内加载/编辑过（内存里有内容）。
    ///
    /// 会话是 per-session 组件（各自持有 AIChatManager/ChatHistory，见
    /// AIChatDialog::bindActiveSessionToRender 的 setChatHistory(&s->...->history())），
    /// 切走时 syncSessionForSwitch 已 saveChat 把它交给异步保存池，所以内存里的那份
    /// 只会比磁盘新。切回已访问过的会话因此不必再读盘。
    bool hasResidentHistory() const;
    /// 切到「已在内存」的会话：只做 loadChat 里与读盘无关的状态清理。
    void prepareResidentSwitch();
    /// 「应用已解析好的会话对象」：原 loadChat 的后半段（从 _chatManager->loadChat(obj)
    /// 起）。同步 loadChat 与 loadChatAsync 共用，保证两条入口的应用语义完全一致。
    /// prefixVersion = 会话库里存的前缀修订号，加载后种回 ChatHistory（增量保存依据）。
    void applyLoadedChat(const QString& file, const QJsonObject& obj, qint64 prefixVersion,
                         bool alreadyPrepared = false);

    // ── 异步保存池（合并写） ──
    // saveChat 把最新快照放进会话槽即返回（O(1) COW）；序列化+写盘+用量统计
    // 在单线程 FIFO 池执行（长对话 toJson+写盘可达数百毫秒，曾在 GUI 线程冻住
    // 865ms、输入完全无响应 —— trace 实测）。同会话待写未完成时新快照原位
    // 替换（中间轮次的全量写盘本就会被下一轮覆盖，跳过无损）；单线程保证跨
    // 会话写序与 usage.json 串行。
    static QThreadPool* saveThreadPool();
    /// 阻塞冲刷：等所有会话槽空且池空闲（切换/重命名/删除/导出/退出前调用，
    /// 防读到旧快照）。超时兜底防磁盘卡死无限阻塞。
    static void flushPendingSaves(int timeoutMs = 5000);
    /// 标题生成完成（setChatTitle 落盘后）同步元缓存：后续 saveChat 的 config
    /// 合并能携带 aiTitled，避免旧元数据把标题/标记冲掉
    void setMetaTitle(const QString& title);
    /// aiTitled 检查：元缓存有效时内存直读（省去每轮全量解析聊天文件）
    bool chatAiTitledCached() const;
    void aiStop();
    /// 回退到某条用户消息（非破坏性，messageID 寻址；见 AIChatManager::rewindToMessage）
    /// @return false = 目标消息已不在当前历史里（什么都没做）
    bool rewindToMessage(const QString& messageId, int fallbackIndex = -1);

    /// 左侧会话列表 / Tab 使用的显示名（含缓存）。
    ///
    /// 调用方是 AIChatDialog::refreshSessionsToFrontend，它此前对**每个**会话整份
    /// `QJsonDocument::fromJson(f.readAll())` 只为取一个 title —— 单个 5MB 会话文件
    /// 实测 704ms，且每次切换/刷新会话列表都要重来一遍（[GUI-stall] 栈实锤：
    /// `AIChatDialog::refreshSessionsToFrontend (AIChatDialog.cpp:991) ← fromJson`，
    /// 紧接着的 636ms 停顿是这只大 JSON 的析构 `~QJsonObject/~QCborMap`）。
    ///
    /// 现在分两条路：
    /// - 已在本进程加载过（hasResidentHistory）：直接用内存（saveChat 维护的
    ///   _metaTitle，否则由首条用户消息派生），零 IO；
    /// - 冷会话（本进程没加载过）：读一次文件，按 size+mtime 缓存结果，
    ///   文件没变就不再读。
    QString listDisplayTitle();
    /// 元缓存失效（文件换了/内容变了）：下次 listDisplayTitle 重新读。
    void invalidateListTitle() { _listTitleValid = false; }
    /// saveChat 落盘时写进 JSON 的 updated（取最后一条消息的时间，不是保存时刻）。
    /// 空 = 本会话还没落过盘。聊天历史列表条目就地刷新要用它排序，不能用当前时间。
    QString metaUpdated() const { return _metaUpdated; }

    QString chatFile() const { return _chatFile; }
    void setChatFile(const QString& f);
    /// 本工程身份键算出的 chat 子目录（chatDir + projectFolderName）：写入新会话文件与
    /// read_session_context 工具定位被引会话共用。公开是因为工具执行器经 parent()
    /// 拿到会话后要按**本会话**的工程快照取目录，不能退回活动工程。
    QString projectChatDir() const;
    bool isRunning() const { return _isSending.load() || _toolRoundActive.load(); }
    // 聊天文件已被用户删除（删除对话/删除工程）：运行完成后 saveChat 不得复活文件。
    // newChat（清空会话）时自动清除，允许复用对象开新对话。
    void markChatFileDeleted() { _chatFileDeleted = true; if (_asyncSaveCancelled) _asyncSaveCancelled->store(true); }
    bool chatFileDeleted() const { return _chatFileDeleted; }
    void clearChatFileDeleted() { _chatFileDeleted = false; _asyncSaveCancelled = std::make_shared<std::atomic_bool>(false); }
    /// 保存池还欠这个会话一次写盘（槽里有待写快照，或作业正在序列化/写入）。
    /// 聊天历史列表靠磁盘扫描，而"文件还没落地"这段时间正是新会话看不见的原因 ——
    /// 宿主页用它在扫描结果里补回内存条目，写盘一完成该条件即消失，不必再补。
    bool hasPendingSave() const;

    // ── 临时对话（/scratch）：只活在内存里的辅助对话 ──
    // saveChat 一律短路，聊天文件 / todo / usage.json 都不落盘，也不入库，
    // 附件图片内联在历史里不 spill，rewind 快照落到系统临时目录 —— 关掉软件即消失。
    // chatFile 恒为空（"从未落盘"），这也是全工程判断"未保存会话"的既有口径。
    // loadChat（本对象被复用来承载真实对话）时自动解除。
    bool isEphemeral() const { return _ephemeral; }
    void setEphemeral(bool v) { _ephemeral = v; }

    // ── 子组件访问 / 注入 ──
    AIChatManager* chatManager() const { return _chatManager; }
    void setChatManager(AIChatManager* m);
    AIChatStreamController* streamController() const { return _streamController; }
    void setStreamController(AIChatStreamController* c);
    AIStreamProcessor* streamProcessor() const { return _streamProcessor; }
    void setStreamProcessor(AIStreamProcessor* p);
    TodoListModel* todoModel() const { return _todoModel; }
    void setTodoModel(TodoListModel* m);
    TokenUsageTracker* usageTracker() const { return _usageTracker; }
    void setUsageTracker(TokenUsageTracker* t);
    FileChangeTracker* fileChangeTracker() const { return _fileChangeTracker; }
    void setFileChangeTracker(FileChangeTracker* t);

    // ── 宿主与共享服务注入（由 AIChatDialog 在会话创建后注入；UI 层经 host 转发） ──
    void setHost(AIChatDialog* h) { _host = h; }
    AIChatDialog* host() const { return _host; }
    void setConfigManager(AIConfigManager* c) { _configManager = c; }
    AIConfigManager* configManager() const { return _configManager; }
    void setDispatcher(ToolExecutionDispatcher* d) { _dispatcher = d; }
    ToolExecutionDispatcher* dispatcher() const { return _dispatcher; }

    // ── 按需加载的 MCP 工具（tool_search 激活，per-session） ──
    // MCP 工具超过阈值时不再全量下发：模型用 tool_search 检索，命中的工具在本会话
    // 后续轮次里可见。内置工具不受影响；激活表不落盘（重启后重新检索即可）。
    QSet<QString> activatedToolNames() const { return _activatedToolNames; }
    void activateTool(const QString& name) { if (!name.isEmpty()) _activatedToolNames.insert(name); }
    void setWechatController(WechatController* w) { _wechatController = w; }
    WechatController* wechatController() const { return _wechatController; }
    void setFileToolEngine(FileToolEngine* e) { _fileToolEngine = e; }
    FileToolEngine* fileToolEngine() const { return _fileToolEngine; }
    void setGoalEvaluator(GoalEvaluator* g) { _goalEvaluator = g; }
    void setSpecWorkflow(SpecWorkflowController* w) { _specWorkflow = w; }
    void setGoalController(GoalModeController* g) { _goalController = g; }
    void setAgentRegistry(AgentRegistry* r) { _agentRegistry = r; }
    void setFilePanel(FileManagerPanel* p) { _filePanel = p; }
    void setChatDir(const QString& d) { _chatDir = d; }
    QString chatDir() const { return _chatDir; }
    void setSkillManager(SkillManager* s) { _skillManager = s; }
    SkillManager* skillManager() const { return _skillManager; }
    // 附件图片 / skill 模式状态（已从 AIChatDialog 迁移）
    QJsonArray& pendingAttachedImages() { return _pendingAttachedImages; }
    QString& activeSkillName() { return _activeSkillName; }
    bool& mentionTargetIsSkill() { return _mentionTargetIsSkill; }

    // ── 主代理拟人化 persona（per-session：修复多会话并发时全局 persona 相互覆盖/串用） ──
    // 原 AIChatDialog::_mainAgentPersona 是对话框级单例：会话 A 整轮结束清理时会把
    // 正在运行的会话 B 的人设一并清掉；B 开流又会沿用 A 残留的人设导致中途换人。
    // 迁移到 per-session 后各会话独立分配/落盘/清理，互不影响。
    QJsonObject mainAgentPersona() const { return _mainAgentPersona; }
    void setMainAgentPersona(const QJsonObject& p) { _mainAgentPersona = p; }

    // ── 当前执行中的工具名（per-session：会话切换回运行中的会话时补推给前端） ──
    // render 的 _runningTool 是全局 UI 状态，后台会话的工具启动不推前端；
    // 存一份 per-session 值供 pushRunningStateAfterSwitch 恢复显示，
    // 否则切回后台执行 bash 的会话时前端因无内容/无工具名/无 thinking 而
    // 落入"闲置"摸鱼状态。
    QString currentRunningTool() const { return _currentRunningTool; }
    void setCurrentRunningTool(const QString& t) { _currentRunningTool = t; }

    // 定时任务会话（autoConfirm 后台自动确认）
    bool isScheduledTask() const { return _scheduledTask; }
    void setScheduledTask(bool v) { _scheduledTask = v; }
    QString scheduledQuestionAnswer() const { return _scheduledQuestionAnswer; }
    void setScheduledQuestionAnswer(const QString& v) { _scheduledQuestionAnswer = v; }

    // ── 运行时状态（Atmoic 访问器） ──
    bool isSending() const { return _isSending.load(); }
    void setIsSending(bool v);
    /// 只改标志、不广播 runningChanged。给"内部守卫"临时降 _isSending 用
    /// （工具批次边界的压缩守卫要在 maybeAutoCompact 期间让 _isSending 为 false），
    /// 那一刻整轮并没有结束：广播出去会让前端转圈、托盘完成通知、群控制器心跳
    /// 都误判"本轮收尾"——工具轮之间 running 会瞬间 false 就是这么来的。
    void setIsSendingQuiet(bool v) { _isSending.store(v); }
    bool toolRoundActive() const { return _toolRoundActive.load(); }
    void setToolRoundActive(bool v);
    void setStopRequested(bool v) { _stopRequested.store(v); }
    bool stopRequested() const { return _stopRequested.load(); }

    // 渲染水位线（已从 AIChatDialog 迁移）
    int renderedMsgCount() const { return _renderedMsgCount; }
    void setRenderedMsgCount(int v) { _renderedMsgCount = v; }

    // AI 输出文件追踪（已从 AIChatDialog 迁移）
    QStringList recentAiOutputFiles() const { return _recentAiOutputFiles; }
    void appendRecentAiOutputFile(const QString& p) { _recentAiOutputFiles.append(p); }
    void clearRecentAiOutputFiles() { _recentAiOutputFiles.clear(); }
    /// 清空挂起的交互状态（newChat/loadChat 时调用：不得把过期弹窗带到新内容上，
    /// 否则 syncInteractionStateToFrontend 会把上一个会话的弹窗重新显示出来）
    void clearInteractionState()
    {
        pendingQuestionId().clear();
        pendingQuestionText().clear();
        pendingQuestionChoices() = QJsonArray();
        pendingQuestionAllowEmpty() = false;
        pendingQuestionAnswered() = false;
        pendingQuestionAnswer().clear();
        outsideDirConfirmId().clear();
        outsideDirConfirmTool().clear();
        outsideDirConfirmPath().clear();
        outsideDirConfirmOperation().clear();
        outsideDirConfirmResult() = false;
        outsideDirConfirmAnswered() = false;
        bashConfirmId().clear();
        bashConfirmCommand().clear();
        bashConfirmResult() = false;
        bashConfirmAnswered() = false;
    }

    // 排队消息队列（已从 AIChatDialog 迁移）
    bool hasPendingPrompts() const { return !_pendingPrompts.isEmpty(); }
    int pendingPromptCount() const { return _pendingPrompts.size(); }
    PendingPrompt dequeuePendingPrompt() { return _pendingPrompts.isEmpty() ? PendingPrompt() : _pendingPrompts.dequeue(); }
    void enqueuePendingPrompt(const PendingPrompt& p) { _pendingPrompts.enqueue(p); }
    void clearPendingPrompts() { _pendingPrompts.clear(); }
    void removeLastPendingPrompt() { if (!_pendingPrompts.isEmpty()) _pendingPrompts.removeLast(); }
    /// Gen UI 页面状态：key = tool_call_id（visualize 的 page id），value = 前端回报的
    /// modelContent 的 JSON 文本。只进下一轮上下文（<gen-ui-state>），不写历史消息。
    QMap<QString, QString> genUiStates() const { return _genUiStates; }
    void setGenUiState(const QString& pageId, const QString& modelContentJson);
    /// 取出最后一条排队消息并移除（"编辑排队消息"：内容交还原地发送）
    PendingPrompt popLastPendingPrompt()
    {
        if (_pendingPrompts.isEmpty()) return PendingPrompt();
        PendingPrompt p = _pendingPrompts.last();
        _pendingPrompts.removeLast();
        return p;
    }

    /// Read-only view of the queue. Index order *is* send order, and this queue is the
    /// only owner of it -- a front-end that reorders anything of its own is reordering a
    /// copy, so the queue list the UI shows has to be read from here.
    const QQueue<PendingPrompt>& pendingPrompts() const { return _pendingPrompts; }

    /// Take the entry at index and drop it from the queue (edit-in-place: the caller
    /// restores the text/segments/images into the composer). Out-of-range returns an
    /// empty entry, which the caller can detect by checking the queue size first.
    PendingPrompt takePendingPromptAt(int index)
    {
        if (index < 0 || index >= _pendingPrompts.size()) return PendingPrompt();
        return _pendingPrompts.takeAt(index);
    }

    /// Reorder: move the entry at `from` so that it lands at `to`. QList::move semantics,
    /// so `to` is the final index, not an insertion gap. Out-of-range is a no-op.
    void movePendingPrompt(int from, int to)
    {
        if (from < 0 || from >= _pendingPrompts.size()) return;
        if (to < 0 || to >= _pendingPrompts.size()) return;
        if (from != to) _pendingPrompts.move(from, to);
    }

    /// Drop the entry at index. Out-of-range is a no-op.
    void removePendingPromptAt(int index)
    {
        if (index < 0 || index >= _pendingPrompts.size()) return;
        _pendingPrompts.removeAt(index);
    }

    /// Flag (or unflag) the entry at `index` for injection at the next model-call gap.
    /// Out-of-range is a no-op.
    void setPendingPromptGapAt(int index, bool on)
    {
        if (index < 0 || index >= _pendingPrompts.size()) return;
        _pendingPrompts[index].sendAtGap = on;
    }

    /// Take the first entry flagged for the model-call gap, in queue order, and drop it
    /// from the queue. Nothing flagged yields an empty entry -- callers detect that by
    /// the empty text, the same way takePendingPromptAt signals out-of-range.
    PendingPrompt takeGapPendingPrompt()
    {
        for (qsizetype i = 0; i < _pendingPrompts.size(); ++i) {
            if (_pendingPrompts.at(i).sendAtGap) return _pendingPrompts.takeAt(i);
        }
        return PendingPrompt();
    }

    // 目录外访问权限模式（已从 AIChatDialog 迁移；_dispatcher 同步由 AIChatDialog 负责）
    QString autoAllowOutsideDir() const { return _autoAllowOutsideDir; }
    void setAutoAllowOutsideDir(const QString& v) { _autoAllowOutsideDir = v; }

    // ── 本会话绑定的 git 上下文（会话级，随会话文件持久化）──
    // 语义分工（三者都不为空时以 _worktreePath 为准）：
    //   _gitBranch    本会话声明的工作分支；空 = 跟随工程当前分支（不额外做任何切换）
    //   _worktreePath 非空 = 本会话跑在一个独立工作树里，且 projectDir 已指向该路径
    //                 （工作树自成一个 ProjectContainer，见 AIChatDialog 的新建会话编排）
    //   _isWorktree   勾选意图位。与 _worktreePath 非空**不互为充要**：目录被手工删掉后
    //                 路径会被清空，但"这个会话本来是工作树会话"这件事必须留下，
    //                 否则 UI 无法提示用户去清理。
    QString gitBranch() const { return _gitBranch; }
    void setGitBranch(const QString& b) { _gitBranch = b; }
    QString worktreePath() const { return _worktreePath; }
    void setWorktreePath(const QString& p) { _worktreePath = p; }
    bool isWorktree() const { return _isWorktree; }
    void setIsWorktree(bool v) { _isWorktree = v; }

    // ── per-session 配置快照（修复多对话串扰 BUG C） ──
    // 这些字段属于"会话级配置"，loadChat 时更新本会话快照（不再修改共享 _configManager，
    // 避免后台运行中的会话读取到错误的 projectDir/modelName/thinkingMode/currentAgent）。
    // withSessionContext 进入时把 _configManager 的对应字段临时切换到本会话快照，
    // 退出时恢复，使所有 _configManager->xxx() 调用都读到正确会话的值。
    // 快照字段空 = 未初始化，运行时回落 _configManager 全局值（同 currentAgent 约定）。
    // 模型限制的构造默认值：提成常量是为了 resetConfigSnapshot 能与初始态逐字段一致
    // （改默认值只需改这一处）。
    static constexpr int kDefaultContextLimit = 1000000;
    static constexpr int kDefaultOutputLimit  = 384000;
    QString projectDir() const { return _projectDir; }
    void setProjectDir(const QString& d) { _projectDir = d; }
    /// 远程工程身份（本地为空）。聊天目录名与会话行都按它取，
    /// 且 loadChat 靠它判断"这条会话属于哪台主机"，不能拿目录当身份。
    QString projectUri() const { return _projectUri; }
    void setProjectUri(const QString& u) { _projectUri = u; }
    /// 会话所属工程的身份键，与 ProjectContainer::key() 同式：拿它去注册表查容器，
    /// 用目录查会把两台主机上的同名路径认成同一个工程。
    QString projectKey() const { return _projectUri.isEmpty() ? _projectDir : _projectUri; }
    QString modelName() const { return _modelName; }
    void setModelName(const QString& n) { _modelName = n; }
    QString thinkingMode() const { return _thinkingMode; }
    void setThinkingMode(const QString& m) { _thinkingMode = m; }
    QString currentAgent() const { return _currentAgent; }
    void setCurrentAgent(const QString& a) { _currentAgent = a; }
    // 本会话绑定的 bot 身份（Personal Agent · Phase 0）。空串 = 未绑定（普通任务 /
    // 临时对话）—— 不回落默认 bot，普通新建与 Bot 入口严格隔离；快照随会话落盘，
    // 不读共享 _configManager（避免多会话串扰）。
    QString botId() const { return _botId; }
    void setBotId(const QString& id) { _botId = id; }
    // 群聊隐藏会话归属的群（Personal Agent · Phase 2 §4）。非空 = 本会话是
    // GroupChatController 驱动的成员隐藏会话：落盘到独立的 group_sessions/ 目录
    // （saveChat 里 chatFile 指向它），不进聊天列表扫描（群删除/清空时文件随群清理）。
    QString groupId() const { return _groupId; }
    void setGroupId(const QString& id) { _groupId = id; }
    /// 撤销 bot 默认值写入的会话级配置（applyBotDefaultsToSession 的逆操作）。
    /// 普通新建复用空会话时用它解除 bot 绑定：字段空 = 运行时回落全局配置，
    /// 与从未绑过 bot 的会话一致。只清 bot 会写的字段，工程/场景模式不动。
    void resetConfigSnapshot()
    {
        _modelName.clear();
        _thinkingMode.clear();
        _currentAgent.clear();
        _apiUrl.clear();
        _apiKey.clear();
        _model.clear();
        _apiType.clear();
        _modelContextLimit = kDefaultContextLimit;
        _modelOutputLimit = kDefaultOutputLimit;
    }
    // 场景模式快照（office/programming/design）：随会话持久化到聊天文件 config，
    // 空串 = 快照未初始化，运行时回退到 _configManager 的全局值（同 currentAgent 约定）
    QString chatMode() const { return _chatMode; }
    void setChatMode(const QString& m) { _chatMode = m; }
    // 扩展快照：API 端点/密钥/模型 ID/API 类型（startStreaming 构造请求用）
    QString apiUrl() const { return _apiUrl; }
    void setApiUrl(const QString& u) { _apiUrl = u; }
    QString apiKey() const { return _apiKey; }
    void setApiKey(const QString& k) { _apiKey = k; }
    QString model() const { return _model; }
    void setModel(const QString& m) { _model = m; }
    QString apiType() const { return _apiType; }
    void setApiType(const QString& t) { _apiType = t; }
    /// 会话级稳定标识（UUID v4，首次访问生成）：模型自定义请求头里的 {session}
    /// 占位符用它替换。OpenCode Go 这类网关要求每个对话带同一个稳定 id 做 KV
    /// 缓存路由（同一对话固定、不同对话不同），同会话的主代理/压缩/标题/子代理
    /// 全部共用这一个值。只活在内存里：重启后重新生成，仅影响上游缓存命中率。
    QString sessionToken() const
    {
        if (_sessionToken.isEmpty())
            _sessionToken = QUuid::createUuid().toString(QUuid::WithoutBraces);
        return _sessionToken;
    }
    // 扩展快照：模型限制（maybeAutoCompact 压缩阈值用，随 modelName 推导）
    int modelContextLimit() const { return _modelContextLimit; }
    void setModelContextLimit(int v) { _modelContextLimit = v; }
    int modelOutputLimit() const { return _modelOutputLimit; }
    void setModelOutputLimit(int v) { _modelOutputLimit = v; }
    // chatLogEnabled / ponytailEnabled 是全局偏好，不随会话变化，留在 _configManager

    // ── per-session 执行状态（修复多对话串扰：从 AIChatDialog 迁移） ──
    bool isFlowBuildingMode() const { return _isFlowBuildingMode; }
    void setIsFlowBuildingMode(bool v) { _isFlowBuildingMode = v; }
    bool planApprovedForBuild() const { return _planApprovedForBuild; }
    void setPlanApprovedForBuild(bool v) { _planApprovedForBuild = v; }
    int consecutiveNoToolCallRounds() const { return _consecutiveNoToolCallRounds; }
    void setConsecutiveNoToolCallRounds(int v) { _consecutiveNoToolCallRounds = v; }
    int chatLogSeq() const { return _chatLogSeq; }
    void setChatLogSeq(int v) { _chatLogSeq = v; }
    int chatLogSeqNext() { return _chatLogSeq++; }
    bool hasNonNodeToolCallInBatch() const { return _hasNonNodeToolCallInBatch; }
    void setHasNonNodeToolCallInBatch(bool v) { _hasNonNodeToolCallInBatch = v; }
    bool wechatPendingFollowUp() const { return _wechatPendingFollowUp; }
    void setWechatPendingFollowUp(bool v) { _wechatPendingFollowUp = v; }
    QJsonArray lastNormalizeInput() const { return _lastNormalizeInput; }
    void setLastNormalizeInput(const QJsonArray& a) { _lastNormalizeInput = a; }
    QJsonArray lastNormalizeOutput() const { return _lastNormalizeOutput; }
    void setLastNormalizeOutput(const QJsonArray& a) { _lastNormalizeOutput = a; }
    // flow repair 迭代计数（per-session：不同会话的 FlowBuild 修复进度互不干扰）
    int repairIteration() const { return _repairIteration; }
    void setRepairIteration(int v) { _repairIteration = v; }

    // ── 工具轮文件原内容快照（修复多对话串扰 BUG A） ──
    // 原 AIChatDialog 类成员，多会话并发 executeToolCalls 会互相 clear() 覆盖，
    // 迁移到 ChatSession per-session 后各会话的 undo/rewind 数据互不干扰。
    QMap<QString, QByteArray>& originalFileContentsBeforeToolCall() { return _originalFileContentsBeforeToolCall; }
    QSet<QString>& filesExistedBeforeToolCall() { return _filesExistedBeforeToolCall; }

    // 工具 follow-up 标志（已从 AIChatDialog 迁移）
    bool isToolFollowUp() const { return _isToolFollowUp.load(); }
    void setIsToolFollowUp(bool v) { _isToolFollowUp.store(v); }

    // 工具调用暂存容器（已从 AIChatDialog 迁移；AIStreamProcessor 取址绑定）
    QJsonArray& pendingToolCalls() { return _pendingToolCalls; }
    QMap<int,QJsonObject>& anthropicBlocks() { return _anthropicBlocks; }

    // 会话级杂项状态（已从 AIChatDialog 迁移）
    QStringList& detectedPaths() { return _detectedPaths; }
    QString lastSystemPrompt() const { return _lastSystemPrompt; }
    void setLastSystemPrompt(const QString& p) { _lastSystemPrompt = p; }
    // 最近一次请求发送内容的上下文分解估算（system/tools/messages，per-session，
    // 由 startStreaming 构建请求时写入，tokenUsage JSON 按真实 prompt_tokens 缩放）
    QJsonObject lastContextBreakdown() const { return _lastContextBreakdown; }
    void setLastContextBreakdown(const QJsonObject& b) { _lastContextBreakdown = b; }
    QMap<QString,int>& readFileCounts() { return _readFileCounts; }
    QString& toolDisplayBuffer() { return _toolDisplayBuffer; }

    // 第一轮回答后的 AI 自动命名：内存标记防重复发起（磁盘侧用文件 config.aiTitled 兜底）
    bool aiTitlePending() const { return _aiTitlePending; }
    void setAiTitlePending(bool v) { _aiTitlePending = v; }

    // ── 自动恢复计数（修改：无响应续流 / 输出循环打断共用） ──
    // 同一用户轮次内连续触发的自动恢复次数（空响应重试、循环检测后注入纠正消息）。
    // 达到上限后不再自动续流，改为正常结束本轮，防止对故障模型无限重试。
    int autoRecoveryCount() const { return _autoRecoveryCount; }
    void setAutoRecoveryCount(int v) { _autoRecoveryCount = v; }
    void resetAutoRecoveryCount() { _autoRecoveryCount = 0; }

    // ── 上一轮以错误结束（会话列表的红色未读点） ──
    // finalizeFailedResponse 置位并随 saveChat 落盘进聊天 JSON；用户发出下一轮消息时
    // 清除（新一轮尝试覆盖了上一次失败）。buildChatList 把它带给前端做红点。
    bool lastTurnError() const { return _lastTurnError; }
    void setLastTurnError(bool v) { _lastTurnError = v; }

    // ── HTTP 400 自愈计数（AIChatDialog::tryRecoverFromHttp400） ──
    // 400 多为历史里某条消息不规范（模型上一条回复 / 工具调用）导致请求体被服务端拒绝：
    // 删掉最后一个 AI 回复与最后一条发给 AI 的消息后重发。按用户轮次限额，防止对
    // 不可恢复的 400（上下文超长 / 网关拒绝）反复回退死循环。
    int http400RecoveryCount() const { return _http400RecoveryCount; }
    void setHttp400RecoveryCount(int v) { _http400RecoveryCount = v; }
    void resetHttp400RecoveryCount() { _http400RecoveryCount = 0; }

    // 自动压缩连续失败计数（按会话）：摘要请求连续失败达上限后 maybeAutoCompact
    // 暂停本会话自动压缩，避免端点级故障时每轮结束都白打一次摘要请求。
    // 只在摘要成功时复位——故意不随用户轮次重置，否则每发一条消息就把熔断清零。
    int autoCompactFailCount() const { return _autoCompactFailCount; }
    void setAutoCompactFailCount(int v) { _autoCompactFailCount = v; }
    void resetAutoCompactFailCount() { _autoCompactFailCount = 0; }

    // ── 连压熔断（ZCode compact rapid-refill breaker）─────────────────────────
    // 压完刚过线、几个工具轮又把窗口填满 ⇒ 再压一次只是白烧调用并再丢一段早期历史。
    // -1 = 尚未跟踪过（从没压成功过），一旦成功压缩就写入当时的连续回填计数并清零
    // "距上次压缩的工具批次数"，之后每个完成的工具批次 +1。
    int compactRapidRefills() const { return _compactRapidRefills; }
    int toolTurnsSinceCompact() const { return _toolTurnsSinceCompact; }
    /// 压缩成功：记录本次判定出的连续回填次数，并重新开始计工具批次。
    void noteCompactSuccess(int rapidRefills)
    {
        _compactRapidRefills = rapidRefills;
        _toolTurnsSinceCompact = 0;
        _compactRapidNoticeShown = false;   // 熔断解除后允许再提示一次
    }
    /// 一个工具批次执行完毕（ZCode recordCompletedToolBatch）。未开始跟踪时不计 ——
    /// 从没压成功过的会话不需要"距上次压缩几个工具轮"这个量。
    void noteToolBatchDone()
    {
        if (_compactRapidRefills >= 0) ++_toolTurnsSinceCompact;
    }
    bool compactRapidNoticeShown() const { return _compactRapidNoticeShown; }
    void setCompactRapidNoticeShown(bool v) { _compactRapidNoticeShown = v; }

    // ── 读数陈旧守卫（压缩判定用）────────────────────────────────────────────
    // 口径：眼下拿到的 lastUsage（API 回的 prompt_tokens）是不是"压缩前的历史"量出来的。
    // 分界不是**请求发出**的时刻，而是**请求体快照**的时刻：请求体在后台线程构建，
    // 压缩完全可能落在"快照已取、请求还没发出"的窗口里 —— 这时发出去的 payload 仍是
    // 压缩前的历史，它回来的 prompt_tokens 就是压缩前读数。原先按"发出"记账会把
    // 这笔读数误当成"压缩后的新读数"（压缩→发出→读数落地，序号已经前进，守卫失效），
    // 于是压缩刚落地就又判"还超线" → 成对打压缩点，界面上多出一条"上下文已压缩"。
    // 所以这里记的是**快照序号**：压缩时记下当时的快照计数；压缩后没再取过快照 ⇒
    // 最后完成的请求用的还是压缩前 payload ⇒ 读数陈旧 ⇒ 本轮跳过压缩判定，
    // 等按压缩后历史发出的新请求回来再判。
    //
    // The test is "which snapshot did **this reading** come from", not "did the snapshot
    // counter move": the counter bumps when the payload is built (before sending) while the
    // reading only arrives when the request returns. In that window the old predicate was
    // already false, so a pre-compaction reading could still pass (seen in the field:
    // Checkpoint 1 and Checkpoint 2 landed 29s apart, the second judged entirely by history
    // measured before the first). Record the snapshot id at compaction time and stamp each
    // real reading with the payload it belongs to; only a reading from a request sent
    // **after** the compaction counts as fresh.
    void bumpPayloadSnapshot()
    { ++_payloadSnapshotSeq; _pendingReadingSeq = _payloadSnapshotSeq; }
    void markCompactionApplied() { _compactionAppliedAtPayloadSeq = _payloadSnapshotSeq; }
    /// A real reading arrived (API returned usage): remember which payload produced it.
    void noteUsageReading() { _usageReadingPayloadSeq = _pendingReadingSeq; }
    bool usageReadingStale() const
    {
        return _compactionAppliedAtPayloadSeq >= 0
            && _usageReadingPayloadSeq <= _compactionAppliedAtPayloadSeq;
    }

    // Reactive compaction 次数（按用户轮次重置）：provider 报上下文超限后自动
    // 压缩并重发。压缩无法缩水的请求（如单条巨型消息）会压缩后仍超限，无上限会
    // 退化成"压缩→重发→再压缩"的死循环。
    int reactiveCompactCount() const { return _reactiveCompactCount; }
    void setReactiveCompactCount(int v) { _reactiveCompactCount = v; }
    void resetReactiveCompactCount() { _reactiveCompactCount = 0; }

    // 子代理运行状态（已从 AIChatDialog 迁移）
    QList<SubagentSession*>& runningSubagents() { return _runningSubagents; }
    SubagentSession* activeSubagent() const { return _activeSubagent; }
    void setActiveSubagent(SubagentSession* s) { _activeSubagent = s; }
    // Goal 评估标志（已从 AIChatDialog 迁移）
    bool goalEvalInProgress() const { return _goalEvalInProgress; }
    void setGoalEvalInProgress(bool v) { _goalEvalInProgress = v; }

    // 交互状态（pending question / bash confirm / outside dir confirm，已从 AIChatDialog 迁移；
    // 引用访问器同时支持读/写，null 会话由 AIChatDialog 辅助方法兜底）
    QString& pendingQuestionId() { return _pendingQuestionId; }
    QString& pendingQuestionText() { return _pendingQuestionText; }
    QJsonArray& pendingQuestionChoices() { return _pendingQuestionChoices; }
    bool& pendingQuestionAllowEmpty() { return _pendingQuestionAllowEmpty; }
    bool& pendingQuestionAnswered() { return _pendingQuestionAnswered; }
    QString& pendingQuestionAnswer() { return _pendingQuestionAnswer; }
    QString& outsideDirConfirmId() { return _outsideDirConfirmId; }
    QString& outsideDirConfirmTool() { return _outsideDirConfirmTool; }
    QString& outsideDirConfirmPath() { return _outsideDirConfirmPath; }
    QString& outsideDirConfirmOperation() { return _outsideDirConfirmOperation; }
    bool& outsideDirConfirmResult() { return _outsideDirConfirmResult; }
    bool& outsideDirConfirmAnswered() { return _outsideDirConfirmAnswered; }
    QString& bashConfirmId() { return _bashConfirmId; }
    QString& bashConfirmCommand() { return _bashConfirmCommand; }
    bool& bashConfirmResult() { return _bashConfirmResult; }
    bool& bashConfirmAnswered() { return _bashConfirmAnswered; }

Q_SIGNALS:
    void messagesUpdated();
    void streamingUpdate();
    void runningChanged(bool running);
    void currentChatChanged(const QString& file);
    void pendingPromptUpdated();
    void toolStatusUpdate(const QString& tool);
    void completed(const QString& reason);
    void subagentDisplaysUpdated();
    void todosUpdated();

private:
    // 生成唯一聊天文件路径：chat_时间戳.json，已存在时追加 _2/_3 序号
    // （修复：新建对话立即落盘后，同一秒内多次新建/首次发送不再互相覆盖）
    QString makeUniqueChatFile() const;

    /// Bind the todo file to the current chat file (idempotent).
    /// Every creation path (new session / reused empty session / group member) ends up in
    /// saveChat(), so binding there is the only place that cannot be bypassed. Binding
    /// earlier (newChat only) left sessions created via onCreateNewSession unbound forever:
    /// sendMessage() fills chatFile() before saveChat(), so the old isNewChat branch never
    /// ran and todowrite stayed in memory only.
    void bindTodoFileForChat();

    /// 引用会话提醒注入（加号菜单「引用历史会话」chip，actual = #sess_<chatId>）：
    /// 只注入 <system-reminder> 列出被引会话 id，**不展开内容**（对齐 ZCode
    /// references.ts）；模型按当前请求自行决定是否调用 read_session_context 拉取。
    void injectReferencedSessionContext(const QString& userText);

    QString _id;
    QString _name;
    QString _chatFile;
    bool _chatFileDeleted = false;
    bool _ephemeral = false;   // 临时对话：saveChat 短路，见 isEphemeral 注释
    // 异步保存取消令牌：markChatFileDeleted 时作废在途写任务（防"删除后文件复活"）。
    // 令牌随槽条目走（保存时捕获当时的令牌），newChat 复用刷新令牌不会误放行旧条目。
    std::shared_ptr<std::atomic_bool> _asyncSaveCancelled = std::make_shared<std::atomic_bool>(false);
    // 合并写槽：仅存最新待写快照（声明为 incomplete type，实现在 ChatSession.cpp）
    std::shared_ptr<ChatSaveSlot> _saveSlot;

    // 会话文件元缓存（title/updated/last_message_time/config extras）：
    // saveChat 首个回合读一次磁盘，之后内存直读，写盘后随快照刷新。
    // setChatFile（切换/重命名/新建）时失效。
    bool _metaValid = false;
    QString _metaTitle;
    QString _metaUpdated;
    QString _metaLastMsgTime;
    QJsonObject _metaConfig;

    // listDisplayTitle 的缓存（仅冷会话用；已加载的会话走内存）。
    // 标题直接来自会话库，一次索引查询即可，不再按文件 size+mtime 判断新鲜度。
    bool _listTitleValid = false;
    QString _listTitle;

    // 子组件（per-session 实例化：由 AIChatDialog::createSessionComponents 创建并注入）
    AIChatManager* _chatManager{nullptr};
    AIChatStreamController* _streamController{nullptr};
    AIStreamProcessor* _streamProcessor{nullptr};
    TodoListModel* _todoModel{nullptr};
    TokenUsageTracker* _usageTracker{nullptr};
    FileChangeTracker* _fileChangeTracker{nullptr};

    // 宿主与共享服务（方法体迁入后使用）
    AIChatDialog* _host{nullptr};
    AIConfigManager* _configManager{nullptr};
    ToolExecutionDispatcher* _dispatcher{nullptr};
    WechatController* _wechatController{nullptr};
    FileToolEngine* _fileToolEngine{nullptr};
    GoalEvaluator* _goalEvaluator{nullptr};
    SpecWorkflowController* _specWorkflow{nullptr};
    GoalModeController* _goalController{nullptr};
    AgentRegistry* _agentRegistry{nullptr};
    FileManagerPanel* _filePanel{nullptr};
    SkillManager* _skillManager{nullptr};
    QString _chatDir;
    QJsonArray _pendingAttachedImages;
    QString _activeSkillName;
    bool _mentionTargetIsSkill{false};
    QJsonObject _mainAgentPersona;   // 主代理拟人化人设（per-session，见上方访问器注释）
    QString _currentRunningTool;     // 当前执行中的工具名（per-session，切换补推用）

    // 定时任务会话标记：autoConfirm 时后台自动放行 bash/目录外/question。
    // 仅用于定时任务注入的会话，避免与用户手动"始终允许"混淆（安全边界）。
    bool _scheduledTask{false};
    QString _scheduledQuestionAnswer;

    // 运行时状态（数值从 AIChatDialog 迁移后接管）
    std::atomic<bool> _isSending{false};
    std::atomic<bool> _toolRoundActive{false};
    std::atomic<bool> _stopRequested{false};

    // 待迁移状态容器（预留，plan.md 3.1 清单）
    QJsonArray _pendingToolCalls;
    QMap<int,QJsonObject> _anthropicBlocks;
    QQueue<PendingPrompt> _pendingPrompts;
    QMap<QString, QString> _genUiStates;
    QStringList _recentAiOutputFiles;
    QString _autoAllowOutsideDir;
    // per-session 配置快照（修复 BUG C：loadChat 不再修改共享 _configManager）
    QString _projectDir;
    QString _projectUri;    // 远程工程身份（本地为空）
    // 本会话绑定的 git 上下文（见访问器处的语义说明）
    QString _gitBranch;
    QString _worktreePath;
    bool _isWorktree{false};
    QString _modelName;
    QString _thinkingMode;
    QString _currentAgent;
    QString _botId;          // 绑定的 bot 身份（空 = 未绑定，普通任务；不回落默认 bot）
    QString _groupId;        // 群聊隐藏会话归属的群（空 = 普通会话；非空 = 不落盘）
    QString _chatMode;
    // 扩展快照：API 端点/密钥/模型 ID/API 类型/模型限制（均随 modelName 推导）
    // chatLogEnabled/ponytailEnabled 是全局偏好，不在此快照中
    QString _apiUrl;
    QString _apiKey;
    QString _model;
    QString _apiType;
    // 会话级 {session} 令牌（懒生成，见 sessionToken()）
    mutable QString _sessionToken;
    int _modelContextLimit{kDefaultContextLimit};
    int _modelOutputLimit{kDefaultOutputLimit};
    // per-session 执行状态（从 AIChatDialog 迁移，修复多对话串扰）
    bool _isFlowBuildingMode{false};
    bool _planApprovedForBuild{false};
    int _consecutiveNoToolCallRounds{0};
    int _chatLogSeq{0};
    bool _hasNonNodeToolCallInBatch{false};
    bool _wechatPendingFollowUp{false};
    QJsonArray _lastNormalizeInput;
    QJsonArray _lastNormalizeOutput;
    int _repairIteration{0};
    // 工具轮文件原内容快照（修复 BUG A：从 AIChatDialog 迁移到 per-session）
    QMap<QString, QByteArray> _originalFileContentsBeforeToolCall;
    QSet<QString> _filesExistedBeforeToolCall;
    QSet<QString> _activatedToolNames;   // tool_search 激活的 MCP 工具（per-session）
    int _renderedMsgCount{0};
    std::atomic<bool> _isToolFollowUp{false};
    QStringList _detectedPaths;
    QString _lastSystemPrompt;
    QJsonObject _lastContextBreakdown;   // 最近请求内容分解估算（system/tools/messages）
    QMap<QString,int> _readFileCounts;
    QString _toolDisplayBuffer;
    bool _aiTitlePending{false};
    int _autoRecoveryCount{0};
    int _http400RecoveryCount{0};
    int _autoCompactFailCount{0};
    /// 连压熔断：-1 = 尚未跟踪（ZCode compactTracking undefined 的等价物）
    int _compactRapidRefills{-1};
    int _toolTurnsSinceCompact{0};
    /// 熔断原因只提示一次，避免每轮都往对话流里塞同一条告警
    bool _compactRapidNoticeShown{false};
    int _reactiveCompactCount{0};
    int _payloadSnapshotSeq{0};
    int _compactionAppliedAtPayloadSeq{-1};
    /// Snapshot id of the last real reading (-1 = none yet); see usageReadingStale()
    int _usageReadingPayloadSeq{-1};
    /// Snapshot id of the payload currently on the wire: stamps the next reading, so we can
    /// tell whether it was measured before or after the last compaction
    int _pendingReadingSeq{0};
    bool _lastTurnError{false};
    bool _goalEvalInProgress{false};
    QString _pendingQuestionId;
    QString _pendingQuestionText;
    QJsonArray _pendingQuestionChoices;
    bool _pendingQuestionAllowEmpty{false};
    bool _pendingQuestionAnswered{false};
    QString _pendingQuestionAnswer;
    QString _outsideDirConfirmId;
    QString _outsideDirConfirmTool;
    QString _outsideDirConfirmPath;
    QString _outsideDirConfirmOperation;
    bool _outsideDirConfirmResult{false};
    bool _outsideDirConfirmAnswered{false};
    QString _bashConfirmId;
    QString _bashConfirmCommand;
    bool _bashConfirmResult{false};
    bool _bashConfirmAnswered{false};
    QList<SubagentSession*> _runningSubagents;
    SubagentSession* _activeSubagent{nullptr};
};
#endif // CHATSESSION_H