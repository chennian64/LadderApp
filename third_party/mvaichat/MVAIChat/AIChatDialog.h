#ifndef AICHATDIALOG_H
#define AICHATDIALOG_H
#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QFuture>
#include <QMap>
#include <QVariantMap>
#include <QQueue>
#include <QHash>
#include <QSet>
#include <QString>
#include <QElapsedTimer>
#include <QPointer>
#include <QSharedPointer>
#include <QTranslator>
#include <functional>
#include <atomic>
#include <thread>
#include "MVAIChat_global.h"
#include "IRemoteFileSystem.h"
#include "AgentDef.h"
#include "SkillDef.h"
#include "WechatController.h"
#include "CompactionPoint.h"
#include "CompactionTypes.h"
#include "SlashCommandHandler.h"
#include "GoalModeController.h"
#include "FileManagerPanel.h"
#include "PartialJsonParser.h"
#include "SSEStreamClient.h"
#include "ConcurrentSubagentGroup.h"
#include "MemoryMaintainer.h"
#include "MacroRecorder.h"
#include "HookManager.h"
#ifndef STANDALONE_AI
#include "FlowBuildPromptProvider.h"
#include "FlowContextProtector.h"
#include "FlowValidationLoop.h"
#endif
#include <QIcon>
class QTreeWidget;
class QTimer;
class QComboBox;
class QPushButton;
class QThreadPool;
class MDialog;
class QWidget;
class QSystemTrayIcon;
class QMenu;
class QAction;
class MarkdownView;
class QWebEngineView;
class AIChatLoadingOverlay;
class QDialog;
class QSplitter;
class QProcess;
class QNetworkAccessManager;
class FileToolEngine;
class AIProvider;
class OpenAIProvider;
class AnthropicProvider;
class TokenOptConfig;
class TokenOptimizer;
class TokenUsageTracker;
class PromptComposer;
class PromptOptimizer;
class AIChatTitleGenerator;
class AIChatSuggestionGenerator;
class MemoryMaintainer;
class SkillManager;
class MacroRecorder;
class SkillSummarizer;
class FileChangeTracker;
class ToolExecutionDispatcher;
class AIChatStreamController;
class AIChatManager;
class AIChatRender;
class GitManager;
class SshProjectManager;
class ChatSession;
class ChatSessionRegistry;
struct PendingPrompt;
class ProjectContainer;
class ProjectRegistry;
class SubagentSession;
class ConPtyProcess;
struct ToolCallRequest;
class SSEStreamClient;
class AIConfigManager;
class WorkspaceBridge;
class AuxChatBridge;
class IHostToolEngine;
#ifndef STANDALONE_AI
class INodeToolEngine;
#endif
class MVAICHAT_EXPORT AIChatDialog : public QObject
{
    Q_OBJECT
public:
    enum ShowMode {
        FromEditor      = 1,  // 编辑器模式（带 Insert 按钮）
        WithNodeEditor  = 2,  // AI助手带节点编辑（MainWindow弹窗）
        WithoutEditor   = 3   // AI助手不带节点编辑（独立程序）
    };
    Q_ENUM(ShowMode)
    explicit AIChatDialog(QObject *parent = nullptr);
    ~AIChatDialog();
    void showDialog(const QString& langContext, const QString& selectedCode = QString(), ShowMode mode = FromEditor,QIcon icon=QIcon());
    QWidget* createEmbeddedWidget(QWidget* parent, const QString& langContext = QString(), ShowMode mode = FromEditor);
    void setHostToolEngine(IHostToolEngine* engine);
    IHostToolEngine* hostToolEngine() const;
    void setEmbeddedProjectDir(const QString& dir);
    void applyEmbeddedTheme(bool dark);
    void shutdownEmbedded();
#ifndef STANDALONE_AI
    void setNodeToolEngine(INodeToolEngine* engine);
#endif
    // ChatSession 宿主转发接口（方法体迁入 ChatSession 后经 host 调用）
    void notifyCurrentChatFile();
    void refreshChatList();
    /// ChatSession 新建聊天文件（首次发消息）时调用：把该会话就地写进前端缓存的
    /// 历史列表并通知。列表是按磁盘 chat_*.json 扫出来的，而 saveChat 只把快照丢进
    /// 异步保存池 —— 扫描几乎总跑在写盘前面，新对话要等下一次不相干的列表刷新才出现。
    void notifyFreshChatInList(ChatSession* s);
    /// 整轮结束/AI 标题落地后刷新该会话在历史列表里的条目（title/updated/条数/转圈），
    /// 用内存数据替代一次全目录扫描。
    void refreshChatListEntryForSession(ChatSession* s);
    /// 磁盘上的历史真的变了（删除/改名/归档/导入/清空整个工程）：标记缓存过期并通知
    /// 前端，前端回拉时才发起一次后台重建。本进程活着的会话不走这里 —— 它们的条目由
    /// notifyFreshChatInList / refreshChatListEntryForSession 就地写进缓存，
    /// 重建结果里缺了也会由 onChatListRequested 的内存并回补回来。
    void invalidateChatListCache();
    /// 会话 → 历史列表条目（全部取自内存，不读盘）；工程分组身份经出参带回，
    /// 口径与 AIChatHelper::buildChatList 读会话库 project_* 列的一致。
    /// 返回空对象表示该会话不进列表（临时对话/文件已删/无工程归属）。
    QJsonObject chatListItemForSession(ChatSession* s, QString* projDir,
        QString* projUri, QString* projName) const;
    void syncGitWorkDir();
    // Git 工作目录的取值：活动工程容器优先，_configManager 兜底。
    // 不能直接读 _configManager->projectDir()：它会被 withSessionContext 的
    // push/pop（后台会话上下文）临时改写成旧工程目录，跟着它走会把本工程的
    // GitManager 指回上一个工程，Git 面板此后拉到的全是上一次的仓库。
    QString gitWorkDirForActiveProject() const;
    QString perChatSnapDir();
    QString perChatSnapDirForFile(const QString& filePath) const;
    AIChatRender* _chatRender() const;
    MarkdownView* mv() const { return _mv; }

    /// Coalesced emit of AIChatRender::chatListUpdated. That signal is a pull endpoint
    /// (the frontend answers it with getChatList, a full chat-directory scan) and is raised
    /// from ~14 call sites, several of which fire in the same turn (send / rename / archive
    /// / background-session save). Measured 2026-09-27: 613 getChatList calls in one
    /// session. 120ms merges a burst into a single scan without the user being able to tell
    /// the list appeared late.
    ///
    /// State lives in a dynamic property rather than a member: adding a data member to
    /// AIChatDialog changes sizeof and would force every consumer (MVisionFlow,
    /// MVToolBase/texteditordialog) to be rebuilt -- see the ABI notes in MODULE_NOTES.
    void scheduleChatListUpdated();
    /// Coalesced emit of AIChatRender::wechatStatusChanged. The controller pushes on every
    /// handshake step (432 status reads + 492 lastError reads measured for one session).
    /// Only the newest status survives, which is what the frontend renders anyway (it
    /// re-reads the current state rather than replaying transitions).
    void scheduleWechatStatusChanged(const QString& status);

    // ── 工作区面板（Web）桥 ──
    // Registers the WorkspaceBridge on the page's QWebChannel under the name "fileManager"
    // and pushes the current panel state into it. Safe to call repeatedly: the bridge
    // object is parented to the render (which survives a webview rebuild), only the
    // channel binding is redone -- that is why resetAIChatWebView calls it again.
    void initWorkspaceBridge();
    WorkspaceBridge* workspaceBridge() const;

    // ── 辅助对话（右侧面板可增删的标签）桥 ──
    // Registered on the same QWebChannel under "mvAuxChatBridge". A single object serves
    // every auxiliary conversation, addressed by id, because object names must be
    // registered before the page finishes loading while conversations come and go at
    // runtime (qwebchannel.js would drop a late-registered object's init as invalid).
    void initAuxChatBridge();
    AuxChatBridge* auxChatBridge() const;
    /// 新建一个辅助会话（只活在内存里，不落盘）并注入 per-session 组件。
    /// **不改变活动会话** —— 辅助对话在右侧面板独立渲染，主聊天区必须留在原会话。
    /// When inheritContext = true, copies the active session's live context into the new
    /// session (an optional opening mode; see inheritAuxContext). Defaults to an empty start.
    ChatSession* createAuxConversation(bool inheritContext = false);
    /// 停掉辅助会话的流并把它从注册表移除（会话对象 deleteLater）。
    void closeAuxConversation(ChatSession* s);
    /// 该辅助会话是否属于当前活动工程（右侧面板只展示本工程的那一组标签）。
    bool isAuxConversationInActiveProject(ChatSession* s) const;

    // ── 群成员工作台（Personal Agent · Phase 2）──────────────────────────────
    /// 群视图点头像打开的只读面板：返回该成员在这个群里的隐藏会话的活动快照
    /// { ok, running, rev, startIndex, total, messages:[裁剪过的历史]}。**只读**：没出过场就回
    /// ok=false（不建会话）；出过场但重启后还没被唤醒的成员，在这里被查看时按需读回落盘的
    /// 隐藏会话（见 ensureGroupMemberSession —— 空闲态建立/读回，同样不碰轮次状态机）。数据经
    /// AIChatRender::getGroupMemberActivity 暴露给前端，注入见 setGroupMemberActivityProvider。
    /// knownRev（前端手上那版的 rev）：一致时只回 { ok, unchanged:true, rev, running }，
    /// 不重建 messages —— 工作台 2s 轮询的空转不落到主线程（见实现处注释）。
    /// tailLimit：最多回多少条**最新**消息（从末尾往前数）；<= 0 表示不裁剪（回全量）。
    /// 抽屉默认只看最近 kActivityTailDefault 条（它是"看它在干什么"，不是历史浏览器），
    /// 但成员会话可以很长 —— 前端的「显示更早」按需放大这个窗口，所以窗口大小是入参而不是
    /// 常量。startIndex/total 让前端知道"上面还有没有"（startIndex>0 即有更早的消息）。
    QJsonObject groupMemberActivityJson(const QString& groupId, const QString& botId,
                                        const QString& knownRev, int tailLimit);

    // ── 群成员活动汇总（Personal Agent · Phase 2 §4）──────────────────────────
    /// 概览页「群成员」分组与群视图改动条共用的一份**轻量**数据：
    /// { ok, rev, members:[{botId, name, running, fileChanges:[…], todos:[…]}] }。
    /// 与工作台同源（各成员隐藏会话），但**不带历史消息** —— 这两处每 2s 轮询一次，
    /// 带上裁剪历史会让空转变成常态的几十 KB 传输。只读：没出过场的成员不建会话（出过场的
    /// 按需读回，见 ensureGroupMemberSession）、闲着且什么都没干的成员不列。knownRev 一致时
    /// 短路成 { ok, unchanged:true, rev }。
    /// 数据经 AIChatRender::getGroupActivity 暴露，注入见 setGroupActivityProvider。
    ///
    /// 返回 QFuture：本函数（GUI 线程）只把每个成员的文件改动 / 待办拷成值快照，序列化、
    /// 前端投影与 rev 的 MD5 全在 worker 上跑。这条链每 2s 走一次，那些 QJsonObject 构造
    /// 实测把 GUI 线程按到 500~2200ms（stall_stack.log 栈顶全是 FileChangeEntry::toJson /
    /// TodoItem::toJson / projectFileChanges），而它们不碰任何 GUI 状态，纯 CPU。
    QFuture<QJsonObject> groupActivityJson(const QString& groupId, const QString& knownRev);

    /// 群视图改动条上的三个动作：undo / accept / accept_all（accept_all 覆盖该群**所有**
    /// 成员 —— 改动条本来就是一条合并列表）。落到该成员隐藏会话自己的 FileChangeTracker 上；
    /// 找不到会话（没出过场 / 群已删）静默忽略。数据经 AIChatRender 的同名 invokable 暴露。
    void groupFileChangeOp(const QString& groupId, const QString& botId,
                           const QString& filePath, const QString& op);
    // 会话作用域的发送/停止/排队/命令入口：主聊天自己的入口保持原样
    //（AIChatDialog::sendMessage 刻意按 activeSession() 路由，见那里的注释），
    // 这一组把会话显式传进来，供辅助对话在 withSessionContext 里复用同一条管线。
    void submitAuxMessage(ChatSession* s, const QString& text, const QString& displaySegmentsJson);
    void submitAuxStop(ChatSession* s);
    /// all = true 清空全部排队消息，false 只撤最后一条。
    void submitAuxCancelPending(ChatSession* s, bool all);
    void submitAuxSendPendingNow(ChatSession* s, int index);
    /// 辅助对话可用的斜杠命令（在会话上下文里求可用性，并过滤掉只对主聊天成立的命令）。
    void submitAuxCommand(ChatSession* s, const QString& commandName);
    QJsonArray auxSlashCommands(ChatSession* s);
    /// 面板头部展示用：{model, chatMode, agent, projectDir, permission}。
    QJsonObject auxSessionConfig(ChatSession* s) const;
    /// Copies the source session's *active* context into the auxiliary session and appends
    /// one scratchFork marker at the end of the inherited block, which is what the front end
    /// draws the "context inherited above" divider from. Returns the number of messages
    /// carried over (0 = nothing to inherit).
    ///
    /// "Active context" means what a request would actually send: under compaction that is
    /// CompactionManager::compactedHistory(), not the full history. Index-anchored metadata
    /// (compaction points, FileChangeTracker historyIndex) is deliberately NOT carried
    /// over -- those indices point into the source session's numbering and would be wrong
    /// here. The inherited messages are not written to disk, because the target session is
    /// ephemeral (saveChat short-circuits), which matches the tab's "not saved" contract.
    int inheritAuxContext(ChatSession* dst, ChatSession* src);
    /// The subagent display array owned by one session. Same construction as
    /// pushSubagentDisplaysToFrontend -- which filters to the *active* session -- except
    /// that the owner is given explicitly, so the auxiliary bridge can render subagent
    /// cards for a conversation the main chat is not showing.
    QJsonArray subagentDisplaysFor(ChatSession* target) const;
    /// 子代理卡片进度字段（toolCallCount / startedAtMs / endedAtMs）：从展示历史推导后
    /// 写进 displayMsg。展示历史的 ts 由 SubagentSession::emitDisplayUpdate 统一打点；
    /// completed 时才带 endedAtMs（运行中的秒数由前端本地每秒自走）。实时卡片与
    /// 落盘卡片共用（落盘后重开会话仍能回看次数与总耗时）。
    static void appendSubagentProgressFields(QJsonObject& displayMsg, const QJsonArray& hist,
                                             bool completed);
    /// Incremental subagent history (id = subagent sessionKey, same protocol as
    /// AIChatRender::getSubagentHistorySince). The owner of _subagentDisplayHistories is
    /// this class, so the auxiliary bridge has to reach it through here.
    QVariantMap subagentHistorySince(quint64 id, int fromVersion) const;
    /// Context limit fallback for the token bar: the active model entry's limit when the
    /// session does not carry one, mirroring what the main chat's tokenUsageRequested does
    /// with m_tokenOptConfig.
    int tokenContextLimit() const;
    /// 辅助会话的模型切换：只写**该会话快照**（name/url/key/type/model id/limits/思考档位），
    /// 不碰 _configManager 全局镜像、更不碰活动会话。刻意不复用 onSetConfigRequested ——
    /// 那条路径以 activeSession() 为目标，且后半段 syncModelFromList 会把档位推给主聊天
    /// （它按 activeSession() 回写并 Q_EMIT configChanged），在辅助对话里就是污染。
    /// cfg 字段：modelName / apiUrl / apiKey / apiType / model(id) / thinkingMode。
    /// 合法档位由前端按模型条目的 thinkingModes 求好（与主输入框同一套回落规则）后传入。
    void applyAuxConversationModel(ChatSession* s, const QJsonObject& cfg);
    /// 辅助会话的目录外访问权限：会话级字段 + 该会话自己的 dispatcher。
    /// 空串 = 每次询问；见 AIChatDialog::setAutoAllowOutsideDir（那条只作用于活动会话）。
    void applyAuxConversationPermission(ChatSession* s, const QString& value);
    /// 提示词润色：端点取该会话快照（找不到会话时退回全局配置），
    /// 结果在 promptOptimizeForFinished 上回到发起方 —— 主聊天那一路 render 信号
    /// 不带会话标识，主输入框永久订阅着它，辅助面板用同一个入口会把结果显示错地方。
    void requestPromptOptimizeFor(ChatSession* s, const QString& requestId, const QString& input);
    void cancelPromptOptimize();
    /// 语音转写：与主输入共用 AIChatHelper::transcribeAudio，但结果只交给调用方
    /// （同上，音频转写结果信号 audioTranscribeResult 也不带会话标识）。
    void transcribeAudioFor(const QString& audioBase64, const QString& mimeType,
                            std::function<void(const QString&)> done);
    // Data sources handed to the bridge. Plain member functions on purpose: this class's
    // layout is frozen (MVisionAIAgent / MVisionFlow / MVToolBase / MVStandard all
    // construct it, so a new data member would be a heap corruption for旧 exe + 新 DLL).
    AIConfigManager* workspaceConfigManager() const { return _configManager; }
    // Re-applies the panel mode to the window: "web" gives the whole width back to the
    // page and hides the native host, "native" keeps today's splitter behaviour.
    void applyWorkspacePanelMode();
    void setProjectSwitching(bool v) { _projectSwitching = v; }
    /// 工程切换时同步工程级共享服务（config 目录 / 文件树 / dispatcher / git）。
    /// projectUri 非空 = 远程工程，remoteFs 必须是该 uri 对应的活后端（两者成对传入）。
    void applyProjectServices(const QString& projectDir, const QString& projectUri = QString(),
                              const QSharedPointer<IRemoteFileSystem>& remoteFs = nullptr);
    /// 按远程工程身份取已打开容器的后端；未打开该工程或后端已断开返回 null。
    /// null 的含义是"这台机器现在连不上"，调用方必须拒绝对其做工程切换 ——
    /// 把 '/home/dev/app' 当本地路径继续跑，工具就会在本机建出一棵同名目录树。
    QSharedPointer<IRemoteFileSystem> remoteFsForUri(const QString& projectUri) const;
    // ── 远程工程的路径判定（左侧远程文件树双击预览/编辑器保存都要用）──
    // 只按"活动工程是不是远程 + 路径是否落在工程根内"判断，**刻意不看连接是否活着**：
    // 暂时断线绝不能成为"可以把对端路径当本机路径写"的理由（那会把文件写到开发者本机，
    // 而且不报错）。需要读内容时再另用 activeRemoteFsFor() 拿后端。
    bool isActiveRemotePath(const QString& path) const;
    QSharedPointer<IRemoteFileSystem> activeRemoteFsFor(const QString& path) const;
    void openRemoteFileForPreview(const QString& filePath,
                                  const QSharedPointer<IRemoteFileSystem>& fs);
    void clearSubagentDisplayState();
    // aiStop 兜底：把归属该会话且未收尾的子代理显示标记为 completed 并推送，
    // 防止 subagentFinished 未到达时前端子代理块永远停在 live 态转圈
    void finalizeSubagentDisplaysForSession(ChatSession* session);
    // 异步子代理真正跑完：把它的显示历史落盘成一条 displayType=subagent 消息（重启后仍在），
    // 并从内存显示表里摘掉，避免同一张卡片既在历史里又在 live 列表里。
    void persistSubagentDisplayCard(quintptr sessionKey, const QString& result);
    // 多工程 × 多会话（plan.md Phase 2+；AIChatRender 信号转发处理）
    void bindActiveSessionToRender();
    void injectServices(ChatSession* s, ProjectContainer* project = nullptr);
    void applyWebSearchConfigToEngines();  // 下发 websearch 配置到所有工程 FileToolEngine
    void onSwitchProject(const QString& id);
    void onSwitchSession(const QString& id);
    void onOpenProjectByDir(const QString& dir);
    /// 工程切换/打开时决定要激活的会话。previous 为切换前的活动会话：
    /// 用户正处"新对话"（空历史且未运行）时，选工程只应更换工作目录，不能把目标
    /// 工程上一次的旧对话顶进这个新对话（目标工程活动会话有内容则另开一个空会话）。
    ChatSession* sessionForProjectActivation(ProjectContainer* p, ChatSession* previous);
    void onCreateNewSession();
    /// 新建并切换到绑定指定 bot 的会话（空 botId = 不绑定）。侧栏「Bot」按钮走它绑默认 bot。
    void createNewSessionWithBot(const QString& botId);
    /// 撤销会话的 bot 绑定（applyBotDefaultsToSession 的逆操作）：清 botId + 回滚会话级
    /// 配置快照 + 权限回滚（仅当该 bot 配过非空权限）+ 技能集运行态同步回全局。普通新建
    /// 复用空会话时调用——那个空会话可能是上一轮 Bot 入口建的，不撤销的话 bot 的模型/
    /// 技能集/权限会漏进普通任务。
    void clearSessionBotBinding(ChatSession* s);
    void onCreateNewBotSession();
    /// 把 bot 的 modelName / thinkingMode / agentName / workDir / 目录外权限落成
    /// 会话的默认值。
    ///
    /// **"跟随会话默认"在这一层解析**：bot 没配的项（空模型/空思考档/空技能集、权限
    /// `follow`）在落值瞬间取主 Chief 对话的当前值（见 chiefSessionForBotDefaults），
    /// 所以主对话换模型后，bot 的下一轮/下一个会话自动跟上，而不是创建时冻结。
    /// 调用点：新会话创建、空会话就地复用、bot 1:1 会话每次发送前、群成员每次被唤醒
    /// （读回后重刷）。bot 显式配置的项永远优先，进行中的会话不会被打断。
    /// 全部改动走 withSessionContext 在会话作用域内完成，退出时 _configManager 按会话
    /// 快照回滚，不会把 bot 的偏好写进全局默认模型。
    void applyBotDefaultsToSession(ChatSession* s, const struct BotDef& bot);
    /// bot 的目录外权限解析结果：`follow` → 主 Chief 对话的当前值（Chief 自己也是空则空 =
    /// 每次询问）。其余值原样返回。抽出来是因为 applyBotDefaultsToSession（空值不写）
    /// 和群成员读回后的"空 = 重置为每次询问"两条语义需要同一个解析结果。
    QString resolveBotPermission(const struct BotDef& bot) const;
    /// 主 Chief 对话（bot 的"跟随会话默认"参照系）：优先主 bot（isMain）的 1:1 会话，
    /// 其次当前活动会话（未绑 bot），再次任一未绑 bot 的可见会话。群成员隐藏会话、辅助
    /// 对话、草稿会话都不参与；nullptr = 没有可参照的主对话（bot 继续回落全局配置）。
    ChatSession* chiefSessionForBotDefaults(ChatSession* forBot = nullptr) const;
    /// Apply an outside-dir permission value to the given session (session snapshot + that
    /// session's OWN dispatcher). Empty value = reset to the app default ("ask every time")
    /// and drop any previously set auto-allow-all flag. Shared by three call sites: bot
    /// defaults, group-member re-apply after loadChat, and bot-unbind rollback. Never uses
    /// the persistent _dispatcher -- group members are background hidden sessions, so writing
    /// the shared pointer would change the ACTIVE session's permission instead (same
    /// constraint as applyAuxConversationPermission).
    void applySessionPermission(ChatSession* s, const QString& value);
    void stopAllSessions();  // plan.md 3.5：退出时遍历所有工程/会话先 aiStop
    /// stop_bot (Personal Agent)：停止绑定该 bot 的所有**正在运行**的会话。
    /// 非阻塞：逐个 ChatSession::aiStop() 只置取消标志，不等待收尾。返回被停止的会话数。
    int stopBotSessions(const QString& botId);
    bool anySessionSending() const;  // 是否存在 running 会话（退出确认用）
    void refreshProjectsToFrontend();
    void refreshSessionsToFrontend();
    // sendMessage 迁移辅助（ChatSession 经 host 调用）
    struct MentionResult {
        bool hasMention{false};
        QString agentName;
        QString prompt;
        bool isSkill{false};
    };
    MentionResult parseMention(const QString& message) const;
    void launchSubagentDirectly(const QString& agentName, const QString& prompt);
    bool modelIsMultimodal(const QString& modelName) const;
    bool currentModelIsMultimodal() const;  // 供 dispatcher 决定是否给工具结果附状态截图
    QString selectedCode() const { return _selectedCode; }
    // 附件图片 / skill 模式状态已迁移到 ChatSession（引用访问器）
    QJsonArray& pendingAttachedImages();
    const QString& activeSkillName() const;
    bool& mentionTargetIsSkill();
Q_SIGNALS:
    void insertCodeRequested(const QString& code);
    void getShowTips(const QString& word, QString& showWord);
    /// 提示词润色结束（ok=false 时 error 有效）。requestId 原样回传：辅助面板把归属
    /// 会话编码进它的前缀（"aux|<convId>|<nonce>"）再在这里认领，因为本类的布局是冻结的，
    /// 不能再加一个 pending 请求表成员（旧 exe + 新 DLL 会堆损坏）。
    void promptOptimizeForFinished(const QString& requestId, const QString& text,
                                   bool ok, const QString& error);
private Q_SLOTS:
    void onFileDropped(const QString& filePath);
    void onSetLanguage(const QString& lang);
private:
    void aiStop();
    void aiInsertCode();
    void syncRunningState();
    /// 活动会话是否还有“回合级”工作在跑：主代理流/工具轮之外，还包括会脱离主回合
    /// 继续运行的同步子代理、Goal 评估。AIChatRender 的运行态（前端发送按钮/列表转圈）
    /// 与会话列表的 running 必须用同一口径，否则会出现“主回合结束、按钮还是停止态”
    /// 或“列表不转、按钮还在跑”的分裂。调用方无需 withSessionContext。
    bool activeSessionBusy();
    /// 把「后端此刻到底在做什么」算成一个阶段对象推给前端（idle/building/connecting/
    /// streaming/retrying/tool/compacting）。前端提示文案只认这一个来源：此前前端靠
    /// 「本地 60 秒没新内容」自行判断「正在等待重试」，与后端是否真的在重试完全脱钩 ——
    /// 构建请求体、退避等待、工具执行这三种情况都会被误报成"等待重试"。
    void publishStreamPhase();
    /// 请求发出守卫：开流后到 startRequest() 之间有一段「前端已显示生成中、网络上却
    /// 没有任何请求」的空窗（构建请求体在线程池里排队 / 已丢失）。这段里所有自愈机制
    /// 都不布防（SSE 空闲看门狗要求 m_sending==true、首字看门狗还没起算、HTTP 重试要
    /// 先有失败），只剩 30s×4 的僵尸清扫，于是界面能白挂两分钟。
    /// 定时器挂成 this 的子对象（mvSendGuard，5s 一拍），不新增数据成员。
    void armSendGuard(ChatSession* s);
    void checkSendGuard();
    /// 切换路径显式 emit activeSessionChanged 之后调用：前端 handler 会 setRunning(false)
    /// 清掉主界面运行态，而 C++ _isRunning 缓存可能已是 true（setRunning 去重不发信号），
    /// 前端永远停在 false 而 C++ 实际在运行（发送消息被排队）。先强制置 false 再重推真实状态。
    void pushRunningStateAfterSwitch();
    void loadAiConfig();
    void saveAiConfig();
    void newChat();
    /// 新建对话：空且未运行的会话复用对象（旧行为）；有内容/运行中的会话
    /// 创建新会话对象并切换（旧会话后台继续运行，不 aiStop 打断流）。
    void requestNewConversation();
    void saveChat();
    /// 标记 chatFile 已不在磁盘的会话（删除对话/删除工程后）：运行完成后 saveChat 不复活文件
    void markChatFilesDeleted();
    /// 推送 pendingPrompt 计数到前端（后台会话的排队数不写前端）
    void syncPendingPromptCountToFrontend();
    /// 推送活动会话配置到前端（模型/agent/目录外权限等），切会话路径统一使用
    void emitSessionConfigToFrontend();
    /// 微信消息处理（外层包活动会话上下文，inner 为实际逻辑）
    void onWechatMessageReceivedInner(const QString& from, const QString& fromId,
                                      const QString& text, const QString& room, const QString& roomId,
                                      qint64 timestamp, const QString& contextToken);
    void loadChat(const QString& file);
    /// 会话路由主体（跨工程确认后由 confirmProjectSwitch 调 projectSwitched=true）
    void loadChatInternal(const QString& file, bool projectSwitched);
    /// 从会话库解析聊天文件所属工程（缺行时顺带导入旧 chat_*.json）。
    /// dir 是返回值，uri（远程工程身份，本地为空）经 uriOut 带出。
    /// 两者必须成对取——只有目录的话，两台主机上的 /home/dev/app 会被认成同一个工程。
    QString projectDirForChatFile(const QString& file, QString* uriOut = nullptr) const;
    void syncModelFromList();
    QString _lang;
    QString _selectedCode;
    QDialog* _dlg{nullptr};
    QTimer* _modelsCatalogRefreshTimer{nullptr};
    // [GUI-stall sampler] watchdog/sampler-thread members, compiled only with MV_PERF_PROBE
#ifdef MV_PERF_PROBE
    QTimer* _guiStallWatchdog{nullptr};
    std::atomic<qint64> _stallLastTickMs{0};
    std::atomic<bool> _stallSamplerStop{false};
    std::thread _stallSampler;
    void* _mainThreadHandle{nullptr};  // HANDLE，避免头文件引入 windows.h
#endif
    std::atomic<bool> _aiStopping{false};
    // _chatFile 已迁移到 ChatSession（经 chatFile()/setChatFile() 访问）
    // _chatHistory, _compactedHistory, _hasCompaction, _compactionPoints,
    // _compactionChatTailIdx, _compactionSummaryStartIdx, _previousSummary
    // 已迁移到 AIChatManager（通过 _chatManager 访问）
    // _chatLogSeq/_lastNormalizeInput/_lastNormalizeOutput/_consecutiveNoToolCallRounds/
    // _isFlowBuildingMode/_planApprovedForBuild/_wechatPendingFollowUp/_hasNonNodeToolCallInBatch/
    // _repairIteration 已迁移到 ChatSession per-session（经 sessionContext() 访问）
    MarkdownView* _mv{nullptr};
    ShowMode _showMode{FromEditor};
#ifndef STANDALONE_AI
    int _maxRepairIterations{3};
    FlowValidationLoop* _validationLoop{nullptr};
#endif
    class SpecWorkflowController* _specWorkflow{nullptr};
    GoalModeController* _goalController{nullptr};
    bool _projectSwitching = false;
    bool _projectSwitchPending = false;  // 工程切换进行中（防重复点击 + 前端进度条）
    int _chatListBuildSeq = 0;           // 后台构建聊天列表的序号，用于丢弃过期结果
    QTranslator* _cnTranslator{nullptr};
    QTranslator* _qtCnTranslator{nullptr};
    QString _uiLang{QStringLiteral("zh")};
    AIProvider* _provider{nullptr};
    OpenAIProvider* _openaiProvider{nullptr};
    AnthropicProvider* _anthropicProvider{nullptr};
    class OpenAIResponsesProvider* _openaiResponsesProvider{nullptr};

    // 以下 5 个成员是「当前会话视图」：随会话切换（syncSessionForSwitch/rebindSessionView）
    // 重定向到活动会话（或在后台回调期间重定向到上下文会话）的 per-session 组件。
    AIChatStreamController* _streamController{nullptr};
    class AIStreamProcessor* _streamProcessor{nullptr};
    AIChatManager* _chatManager{nullptr};
    class ToolExecutionDispatcher* _dispatcher{nullptr};
    class TodoListModel* _todoModel{nullptr};
    // 后台会话回调（handleStreamFinished/onAllToolCallsCompleted 等）执行期间的会话上下文：
    // 非空时 sessionContext() 优先返回它，使会话状态转发作用于发起回调的会话而非 UI 活动会话。
    ChatSession* _ctxSession{nullptr};
    // 进入临时对话前的会话 id。临时对话（/scratch 与侧栏开关）已移除，这个成员随之失去
    // 写入方，但**不能删**：MVisionFlow/MVToolBase 也 new AIChatDialog()，删成员会改变
    // sizeof(AIChatDialog)，旧 exe + 新 DLL 组合即堆越界写。留到那批模块一起重编时再回收。
    QString _scratchReturnSessionId;
    // withSessionContext 嵌套深度计数器：仅最外层（depth==0）执行 userChangedConfig
    // 检查，嵌套层无条件恢复 prev 值。修复嵌套 withSessionContext 期间活动会话快照
    // 与 prev（来自其他会话）不等导致 userChangedConfig 误判、配置恢复到错误会话的问题。
    int _sessionContextDepth{0};
    /// goal 自治循环所属会话（executeGoal 时记录，goal 信号/清空时用于恢复上下文）
    QPointer<ChatSession> _goalSession;
    // spec 工作流的归属会话（修复 BUG-6：切到空/新会话不得清掉其他会话的 goal/spec）
    QPointer<ChatSession> _specSession;
    ChatSession* sessionContext() const { return _ctxSession ? _ctxSession : activeSession(); }
    void withSessionContext(ChatSession* s, std::function<void()> fn);
    /// 修复 BUG G：判断当前是否应向前端推送流式/消息更新。
    /// withSessionContext 期间 _chatRender 的数据指针仍指向 UI 活动会话，
    /// 后台会话（sessionContext() != activeSession()）调用 notifyStreamingUpdate/notifyMessagesUpdated
    /// 会让前端用活动会话的空/旧数据重渲染，导致 UI 闪烁/串扰。
    /// 后台会话的完成状态通过 runningChanged + chatListUpdated 通知前端（ChatList 转圈停止）。
    /// 辅助对话（isEphemeral）例外：它有自己的前端载体（AuxChatBridge），由
    /// routeStreamingUpdate/routeMessagesUpdated 派发，不属于"后台会话"的丢弃范畴。
    /// 定义在 .cpp：ChatSession 在本头文件里只是前置声明，isEphemeral() 需要完整类型。
    bool shouldNotifyFrontendStreaming() const;
    /// 上下文是不是"主聊天"（活动会话）。主 render 上那批**没有 per-session 归属**的
    /// 状态（streamingAgent / 工具入参累积器 / 子代理面板）只能在这个前提下写，
    /// 否则辅助对话的流会把主聊天的这些显示清掉。
    bool isMainSessionContext() const;
    // ── 实时推送路由 ──
    // 一次"该推前端了"由谁接收，取决于 sessionContext() 是谁：
    //   活动会话 → 主聊天 render；辅助对话 → AuxChatBridge；其余 → 丢弃（旧行为）。
    // 返回是否真的推送了，调用方据此保持"没有载体就跳过"的旧语义。
    bool routeMessagesUpdated();
    bool routeStreamingUpdate();
    /// 排队消息计数推送（活动会话 → 主 render；辅助对话 → 它的桥；后台会话丢弃）
    void pushPendingPromptCount();
    /// 用户提交一条消息的共用实现（主聊天 sendMessageRequested 与辅助对话共用）。
    /// 前置条件：sessionContext() == s —— 内部读的 isSending/pendingToolCalls/
    /// _startStreaming/queue 全是会话上下文作用域里的状态。
    void submitUserMessageTo(ChatSession* s, const QString& text, const QString& displaySegmentsJson);
    /// 并发会话上限闸（从 sendMessage 抽出）：主聊天与辅助对话都必须过这一关，
    /// 否则右侧面板连开几个就能绕过 maxConcurrentSessions 把 API 打满。
    bool allowAnotherConcurrentSession(ChatSession* s);
    /// 延迟续流：捕获发起会话（QPointer 防悬垂），执行时重建会话上下文再启动流。
    /// 修复 deferred _startStreaming 逃逸出 withSessionContext 作用域后落到 UI 活动会话的串号问题。
    void scheduleStreamingFor(ChatSession* s, int delayMs = 0);
    void rebindSessionView(ChatSession* s);
    /// 激活目标会话的 UI 编排（注入服务 → 保存旧会话 → 重绑视图 → 推前端），
    /// 与 onCreateNewSession/loadChatInternal 同序。抽出来给 /scratch 与临时对话开关复用：
    /// 那两条路径要能在"普通会话 ↔ 临时会话"之间来回切，不便各写一份。
    void activateSessionUi(ChatSession* s);
    void createSessionComponents(ChatSession* s);
    void connectDispatcherSignals(ChatSession* s, class ToolExecutionDispatcher* disp);
    // 按 interactionId 定位归属会话（dispatcher 的 parent 即归属 ChatSession）；查不到时回退活动会话
    ChatSession* resolveInteractionOwner(const QString& id);
    // 按 questionId 定位"这条问题弹窗挂在哪个会话的字段上"：dispatcher 表优先，
    // 其次扫各会话 pendingQuestionId（plan→build / 子代理首个问题没有 dispatcher 登记）。
    // 找不到返回 nullptr —— 调用方不得退回活动会话，否则会误清别人的弹窗。
    ChatSession* sessionHoldingQuestion(const QString& id);
    class INodeToolEngine* nodeToolEngine() const {
#ifdef STANDALONE_AI
        return nullptr;
#else
        return _nodeToolEngine;
#endif
    }
    QMap<QString, QPointer<class ToolExecutionDispatcher>> _interactionDispatcher;  // interactionId → 归属 dispatcher（QPointer：会话关闭后自动置空，防悬空调用）；确认/回答成功路由后即 remove，防无限累积
    bool _useAssistantUI{true};
    // 启动时恢复过工程会话：其流组件要等 showDialog 里 provider 就绪后补建，
    // 活动会话同步（syncSessionForSwitch → newChat → clearAll）必须随之推迟，
    // 否则构造期会话的 _streamController 为空，clearAll 空指针崩溃
    bool _restoreNeedsSync{false};
    // 启动时无活跃用户（停在登录页）：工具定义预热/模型目录拉取/微信桥/定时任务/
    // 更新检查这些与登录态无关的重活全部跳过，登录完成由 requestUserSwitch →
    // finishDeferredStartup 补齐，避免登录页后面白跑一遍还拿的是空用户配置。
    bool _startupDeferred{false};
    // 压缩的"够不够压"判定已改为按轮（CompactSelection::groups，ZCode 口径），
    // 这个常量现在只剩一个职责：UI 侧（/compact 命令是否可用等）用"消息条数"
    // 做粗筛，避免打开一个只有两三句话的会话就允许压缩。真正的切分与门槛在
    // startCompaction 里按组算，不再读它。
    int _contextKeepRecent{10};
    // 工具轮进行中（AI 已要求工具、正在执行/等待结果/准备续流）。_isSending 在工具间隙会短暂
    // 置 false，running 状态需靠此标志保持 true，直到整轮真正结束（done/报错/停止）。
    std::function<void()> _startStreaming{[](){ qWarning() << "_startStreaming called before initialization"; }};
    void startStreaming();
    /// 按当前正在跑的会话数放宽请求体构建池（只扩不缩，上限默认 4，可被
    /// MV_STREAM_BUILD_THREADS 覆盖）。不改 AIChatDialog 布局：只调既有池的 maxThreadCount。
    void growStreamBuildPoolForConcurrency();
    void handleStreamFinished(const struct SSEStreamClient::ErrorInfo& error);
    SlashCommandHandler* _slashHandler{nullptr};
    bool _isWechatCommand{false};
    FileManagerPanel* _filePanel{nullptr};
    // 右侧 Qt 文件树展开态（同步给前端；前端已不再据它摆放待办面板，仅作状态上报）。
    // 真源仍是 splitter 分割槽宽度，这里只是最后同步出去的那一份快照。
    bool _filePanelOpen{false};
    // 文件树的 splitter 宿主（_filePanel 的父窗口）：reveal/折叠恢复按它定位，
    // 别用 indexOf(_filePanel)——它不是 splitter 的直接子节点，查出来永远是 -1
    QPointer<QWidget> _filePanelHost{nullptr};
    QNetworkAccessManager* _networkManager{nullptr};
    QPushButton* _insertBtn{nullptr};
    QPushButton* _fileTreeBtn{nullptr};    // 左侧"文件"标题按钮（语言切换时刷新文本）
    // 折叠入口上移到窗口标题栏后，这两个按钮不再实例化。声明必须留着：删成员等同改
    // sizeof，会连累已部署的消费者。折叠态改由 splitter 分割槽宽度表达（见 toggleFilePanel）。
    QPushButton* _collapseChatBtn{nullptr}; // 已废弃，恒 nullptr
    QPushButton* _showSideBtn{nullptr};     // 已废弃，恒 nullptr
    std::function<void(const QString& streaming, const QString& errorMsg)> _renderChatFn;
    std::function<void()> _renderNewMessagesFn;
    QPointer<MarkdownView> _mvGuard;
    int _readFileLimit{4};
    std::atomic<bool> _shuttingDown{false};
    TokenOptConfig* m_tokenOptConfig{nullptr};
    TokenOptimizer* m_tokenOptimizer{nullptr};
    TokenUsageTracker* m_usageTracker{nullptr};
    PromptComposer* m_promptComposer{nullptr};
    PromptOptimizer* _promptOptimizer{nullptr};
    AIChatTitleGenerator* _titleGenerator{nullptr};
    // 当前进行中的标题生成请求归属会话（QPointer 防会话销毁后悬空）
    QPointer<ChatSession> _titleRequestSession;
    // BUG-3 修复：标题生成器共享单例 busy 时，待命名的会话排队等待
    QQueue<QPointer<ChatSession>> _pendingTitleSessions;
    // 第一轮回答完成后用 AI 生成对话标题（触发条件见实现）
    void maybeAutoTitleCurrentSession();
    void drainPendingTitleQueue();
    void onTitleGenerated(ChatSession* s, const QString& chatFile, const QString& title);
    QString buildTitleDigest(ChatSession* s) const;
    // 每轮回答完成后生成"下一步对话推荐"（仅 UI 活动会话，goal 续跑/plan 询问时跳过；
    // 失败静默，结果写入最后一条 assistant 消息的 suggestions 字段随历史持久化）
    AIChatSuggestionGenerator* _suggestionGenerator{nullptr};
    // apiType → 推荐请求独占的 provider 实例：与标题生成共享实例时，同一
    // simpleCompleteFinished 信号在双方都在途时会互串结果（信号不带请求标识）
    QHash<QString, AIProvider*> _suggestionProviders;
    void maybeGenerateSuggestions();
    // 视觉转文本中继（Batch 9）：非多模态模型读图。附件到达时预热一张（warmImageOcr），
    // 请求构建期把历史里的图片块换成缓存文本（relayImagesToText）。
    void warmImageOcr(const QJsonArray& images);
    void pumpImageOcrQueue();
    AIProvider* ocrProviderFor(const QString& apiType);
    // 每轮对话结束后自动维护长期记忆（per-session 排队 + 游标增量总结，
    // 与开关无关，始终运行）
    MemoryMaintainer* _memoryMaintainer{nullptr};
    struct PendingMemoryRequest
    {
        QString sessionId;
        QString projectDir;
        QString botId;              // 会话绑定的 bot（写 per-bot 记忆用；空 = 不维护 bot 域）
        QStringList scopes;         // 本次维护的记忆域子集：global / project / bot
        QString apiUrl;
        QString apiKey;
        QString model;
        QString apiType;
        // 模型条目的自定义请求头（入队时按发起会话解析好；{session} 已替换）
        QJsonObject headers;
        QString digest;
    };
    QQueue<PendingMemoryRequest> _memoryQueue;
    QHash<QString, int> _memoryCursors;         // sessionId → 已总结到的消息数
    QHash<QString, int> _memoryPendingCursors;  // sessionId → 本次请求覆盖到的消息数（成功才提交）
    QString _memoryActiveProjectDir;            // 当前在途请求的工程目录
    // 当前在途请求的 bot id 存在 QObject 动态属性 "_memoryActiveBotId" 里，不设数据成员：
    // AIChatDialog 会被 MVisionFlow / MVToolBase 等模块 new（改 sizeof 即堆越界），
    // 而本值只在一次 maintain 往返内有效，动态属性足够。读者见 onMemoryMaintained()。
    bool _drainingMemoryQueue{false};
    void maybeAutoMaintainMemory();
    void drainMemoryQueue();
    void onMemoryMaintained(const QString& requestId, const QHash<QString, MemoryUpdate>& updates);
    QString buildMemoryDigest(ChatSession* s, int fromIndex) const;

    // ── Bot-to-bot messaging (Personal Agent · Phase 2) ──
    /// A bot received a message: pick (or create) the session that hosts that bot and
    /// drain its inbox into that session's history.
    void onBotWakeRequested(const QString& botId);
    /// Drain BotMessageRouter's inbox for the session's bot into its history as
    /// "[Message from X]" user turns (_relay shape). Returns true when anything was
    /// appended (the caller then starts the stream instead of other queued work).
    /// steerOnly=true (mid-turn boundary): only "now" messages are taken; "queue" ones stay
    /// for the bot's next idle turn (DS Bot `when: "now"` vs `"queue"`).
    bool deliverPendingBotMessages(class ChatSession* s, bool steerOnly = false);
    /// reply_to "user" 的答复出口：把目标 bot 本回合的最终答复作为一条 relay 展示消息
    /// 追加到提问会话（originSessionId）。用户在当初提问的那个对话里就能看到，而不是
    /// 只躺在目标 bot 自己的会话里。找不到原会话 = 跳过（答复仍留在目标 bot 的会话）。
    void deliverUserReplyToOrigin(const QString& botId, const QString& text,
                                  const QString& originSessionId);
    /// 结束该会话（1:1 信箱宿主）当前的 message_bot exchange，并丢弃尚未投递的
    /// reply_to "user" 答复。群隐藏会话 / 辅助对话 no-op（它们不占 exchange）。
    /// 每个真正的回合终点（正常完成 / 失败 / 用户停止 / 强制收尾）都要调一次，
    /// 否则该 bot 的下一条 message_bot 会粘在旧 exchange 上被 loop guard 拒绝。
    void endBotExchangeForSession(class ChatSession* s);
    /// Deferred inbox drain for a bot session whose turn just ended (normal completion or a
    /// terminal stream error). Skips a turn the user has just stopped, and skips if something
    /// else already restarted the session. Appends pending messages and starts a fresh turn.
    void scheduleBotInboxDrain(class ChatSession* s, int delayMs = 0);
    /// 群隐藏会话的**直达消息**（group_assign / 群内交接的群收件箱）在工具轮边界投喂：
    /// 追加成一条 "[直达消息 from X]" 的 user 回合，让正忙的成员在下一步就读到并改道。
    /// 只处理群会话；1:1 信箱仍由 deliverPendingBotMessages 负责。返回是否追加了内容。
    bool deliverGroupInboxMessages(class ChatSession* s, bool steerOnly = true);
    /// 按 id 找会话，先当前工程再跨工程（信箱的回信地址可能在别的工程里 —— 群聊可以在
    /// 项目 A 发起、而当前活动项目是 B）。找不到 = 那个对话已经没了。
    class ChatSession* findAnySession(const QString& sessionId) const;

    // ── Group chat (Personal Agent · Phase 2 §4) ──
    /// GroupChatController asked for one member's turn: host it with that member's hidden
    /// session (groupId-tagged, in-memory only), appending the round prompt and streaming.
    void onGroupBotTurnRequested(const QString& groupId, const QString& exchangeId,
                                 const QString& botId, const QString& prompt,
                                 const QJsonArray& images = QJsonArray());
    /// Find this window's hidden session for (group, member); create + restore it when needed.
    /// Shared by every wake (onGroupBotTurnRequested) and both read-only activity getters, so a
    /// member that spoke before a restart gets its persisted history back the moment it is
    /// looked at -- the file was always on disk, only the wake flow ever read it back.
    /// requirePersisted=true (view paths): a member with no session file on disk (never spoke
    /// in this group) is not materialized; "no file = nothing to show" stays honest.
    /// false (wake path): create even without a file -- a first turn needs a session to run in.
    /// nullptr on the guards the wake path always had: the editor popup never hosts group turns,
    /// and with several windows only the active one creates (single session ownership).
    ///
    /// refreshConfig=false (polling view paths): reuse the in-memory hit as-is. The three
    /// "re-apply bot defaults / permission / group work-dir" steps cost a model-catalog
    /// resolve each (syncModelFromList) and run per member per poll -- groupActivityJson is
    /// called every 2s, where no config can have changed in between that the wake path
    /// would not apply on its own. New sessions are always configured, whatever the flag.
    ChatSession* ensureGroupMemberSession(const QString& groupId, const QString& botId,
                                          bool requirePersisted, bool refreshConfig = true);
    /// 该群里所有成员的隐藏会话，**跨工程**找（botId 空 = 全群，非空 = 只这一位）。
    /// 成员会话建在**群工作目录**对应的工程容器里（见 ensureGroupMemberSession），用户随时会
    /// 切活动工程 —— 只看 activeProject() 会在"活动工程 ≠ 群工作目录"时整群扫空，表现就是
    /// 改动条点了没反应、按停止叫不停、轮末不汇报改动。凡按群 id 找会话都走这里。
    QList<ChatSession*> groupMemberSessions(const QString& groupId,
                                           const QString& botId = QString()) const;
    /// 找该成员在这个群里的隐藏会话，**跨工程**找（活动工程优先），正在跑的那份永远优先
    /// 于休眠副本。
    ///
    /// 为什么不能只看活动工程：成员会话是**唤醒当时**的活动工程里建的（ensureGroupMemberSession
    /// 用 activeProject），而用户随时会切工程。切走之后工作台 / 概览页 / group_read_member_output
    /// 都在新活动工程里查，查不到就去库里读回一份休眠副本 —— 于是轮次条说"正在说"、工作台说
    /// "已空闲"，成员其实还在旧工程里跑（稍后照常把发言交回房间）。同一个群里出现两份同成员
    /// 会话还会让唤醒路径在旧的那份忙时另起一份，同一成员并发两个回合。
    ChatSession* findGroupMemberSession(const QString& groupId, const QString& botId) const;
    /// A group member's whole turn ended (final text / tool round / error): hand the floor
    /// back to the state machine so the next member is woken. Idempotent on the controller
    /// side — stale or duplicate calls are ignored there.
    void maybeAdvanceGroupRound(class ChatSession* s, bool failed, const QString& replyText);
    /// 群成员回合心跳（看门狗按"最后一次进展"计时）：工具轮起止/结果回写时调用。
    /// addTools = 本次工具轮新发出的调用数（>0 时累计进轮次槽位，供群轮次条进度 chip）。
    /// 只有当前会话是某个群的成员隐藏会话时生效；其它会话静默忽略。
    void noteGroupTurnProgress(int addTools = 0);
    /// The group list changed: close hidden member sessions whose group is gone or whose bot
    /// is no longer a member.
    void onGroupListChanged();
    /// 某位 bot 被删除（BotRegistry::botRemoved）：连同它名下的聊天一起清除 —— 停掉仍在跑的
    /// 回合、关闭开到该 bot 的所有会话、按会话配置里的 botId 删掉会话库行与残留文件。
    /// 手动删除（设置页 removeBotJson）与群主的 delete_bot 工具走的是同一条信号，行为一致。
    void onBotRemoved(const QString& botId);
    /// 群轮次状态变化：非空对象 = 本轮开始（记下起始时刻，轮末按它筛文件改动）；
    /// 空对象 = 本轮结束 —— 把本轮各成员隐藏会话的文件改动汇总成一条房间提示。
    /// 为什么在宿主做：改动记在各成员会话自己的 FileChangeTracker 上，而
    /// GroupChatController 按设计不碰 ChatSession；主聊天的对应物是聊天区顶部的
    /// FileChangeBar，群视图没有那根栏，落在房间流里是最贴近"通知"的位置。
    void onGroupRoundStateChanged(const QString& groupId, const QJsonObject& round);
    /// 房间里的某条消息被**真删除**：把成员隐藏会话里已投喂的 `[#seq] ...` 行一并抹掉，
    /// 让删除真正影响上下文（否则它只从房间视图消失，模型记忆里还在）。运行中的会话跳过
    /// —— 流式过程中改写历史会打乱尾部追加。
    void onGroupMessageDeleted(const QString& groupId, qint64 seq);
    /// 房间被清空：reset 该群成员隐藏会话里的群上下文（清空历史，成员从零开始）。
    void onGroupMessagesCleared(const QString& groupId);
    /// 某位成员的群上下文被重置（群主的 group_reset_context）：只清这一位隐藏会话里的群历史，
    /// 房间消息与其余成员的上下文一概不动。正在说话的这位挂 _groupClearPending，停下后再清
    /// 并落库（与 onGroupMessagesCleared 同一条落地路径）。
    void onGroupMemberContextReset(const QString& groupId, const QString& botId);
    /// 用户中止本轮（GroupChatController::cancelRound）：abort 该群成员隐藏会话里还在跑的流
    /// —— 否则用户按了停止，成员还在后台把话说下去、轮末又自动开新一轮。
    void onGroupRoundCancelled(const QString& groupId);
    /// 单个成员的发言被停止（GroupChatController::stopMemberTurn：前端槽位停止按钮 /
    /// 群主的 group_stop_member 工具）：abort 该成员隐藏会话里还在跑的流。范围只有这一位
    /// —— 它不是"用户停止"的全体信号，其它成员照常推进。
    void onGroupMemberTurnStopped(const QString& groupId, const QString& botId);
    /// 状态机把某位成员的槽位**判为失败**（看门狗超时 / 成员被删）：真正结束它的隐藏会话
    /// 回合（forceEndSessionTurn），而不是只抬一下停止位。见 GroupChatController::
    /// memberTurnAbandoned 的注释：只记账不停会话 = 工作台永远"处理中" + 迟到回复串轮。
    void onGroupMemberTurnAbandoned(const QString& groupId, const QString& exchangeId,
                                    const QString& botId);
    /// **真正**结束一个会话的回合：abort 流/取消工具，并把 isSending / toolRoundActive /
    /// isToolFollowUp 等"仍在跑"的标志全部清掉，让 isRunning() 立刻回到 false。
    /// 与 aiStop() 的区别：aiStop 只抬停止位等回合自己收尾 —— 流已经没在跑（或工具被
    /// cancel 后不再回调）时，那个位永远等不到收尾，会话就"永远处理中"。
    void forceEndSessionTurn(class ChatSession* s, const QString& reason);
    /// 会话级"僵尸回合"看门狗（30s 一拍）：isRunning() 为真却没有任何真实活动（无活跃流、
    /// 无工具轮、无子代理、无压缩、无重试待发）连续若干拍 → forceEndSessionTurn 自愈。
    /// 这是"处理中但对话不再更新"最后的兜底 —— 具体哪条收尾路径漏了清标志，靠日志定位。
    void sweepStuckSessionTurns();
    class GoalEvaluator* _goalEvaluator{nullptr};
    /// 目标评估器在 _subagentDisplayHistories 中的固定 session key（ASCII "GOAL"）
    static constexpr quintptr kGoalEvalSessionKey = static_cast<quintptr>(0x474F414C);
    void executeToolCalls();
    void onAllToolCallsCompleted(const QJsonArray& assistantToolCalls, const QJsonArray& toolResults);
    void onInteractionRequired(const struct PendingInteractionContext& ctx);

    // onInteractionRequired 内部拆分（3 个 case）
    void handleBashConfirmInteraction(const struct PendingInteractionContext& ctx);
    void handleQuestionInteraction(const struct PendingInteractionContext& ctx);
    void handleOutsideDirConfirmInteraction(const struct PendingInteractionContext& ctx);
    void handleSecretInteraction(const struct PendingInteractionContext& ctx);
    void trimUnbalancedHistory();
    void flushPendingPrompt();
    void updateDispatcherLaunchContext();
    SubagentLaunchContext buildSubagentLaunchContext(class ToolExecutionDispatcher* disp);
    /// 模型条目的自定义请求头（设置页「请求头」，如 OpenCode Go 的 x-opencode-session）：
    /// key 取会话显示名，空则回退 fallbackModelId（按 API 模型 ID 匹配条目）；
    /// session 提供 {session} 令牌——同会话的主代理/压缩/标题/辅助请求共用一个
    /// 会话 ID，上游才能把它们调度到同一块 GPU 复用 KV 缓存
    QJsonObject customRequestHeaders(const QString& fallbackModelId, class ChatSession* session) const;
    // 交互确认按 interactionId 路由到归属会话的 dispatcher（per-session 化后异步确认不串会话）
    void confirmInteraction(const QString& interactionId, bool accepted);
    void confirmInteractionAlways(const QString& interactionId);
    void answerInteraction(const QString& interactionId, const QString& answer);
    /// 发起一次压缩（手动 /compact 或自动溢出）。返回 false 表示未真正发起
    /// （无摘要内容 / 已有压缩在途 / 无目标会话），调用方据此继续走原有失败路径。
    bool startCompaction(const CompactionRequest& req);
    /// 自动压缩判定：streaming 结束后调用，溢出时构造 Auto 请求转发到 startCompaction。
    void maybeAutoCompact();
    /// 压缩点落地后的读数收尾：断开本轮累计 + 刷新会话级上下文读数。
    /// 所有压缩路径都必须调用，否则"上下文已压缩"的提示出现后，
    /// 读数还要再等一轮才更新（原因见 .cpp 里同名函数的注释）。
    void syncContextReadingAfterCompaction(class ChatSession* sess);
    /// 自动压缩摘要完成后启动 follow-up 续跑（手动 /compact 直接结束，不调用）。
    void kickFollowUpAfterSummary();

    // startCompaction 内部拆分
    struct SummaryStreamCtx;  // 内部 forward
    void onSummaryStreamFinished(struct SummaryStreamCtx* ctx,
                                  const struct SSEStreamClient::ErrorInfo& streamError);
    void onSummaryStreamFinishedInner(struct SummaryStreamCtx* ctx,
                                      const struct SSEStreamClient::ErrorInfo& streamError);
    void doInit();

    // doInit 内部拆分
    QString buildClaudeProjectInfo(const QString& projectDir, const QString& existingContent);
    QString buildClaudeSystemPrompt(bool hasExisting);

    // clearStreamingState 内部拆分
    void sendWechatFollowUpReply(const QString& finalContent);
    void executeSpecWorkflow(const QString& input);

    /// 启动 Goal 自治循环（/goal <目标>）
    void executeGoal(const QString& goal);
    /// 处理 /goal pause|resume|clear|status 生命周期子命令
    void handleGoalLifecycle(const QString& sub);
    /// 流式结束后评估 Goal 循环：继续/完成/阻塞/上限
    /// @param rawContent 本轮 assistant 原始 content（未剥离 goal 标记）；用于判定循环走向
    void maybeContinueGoal(const QString& rawContent);
    /// 注入「继续」提示词并重新开流（同步 Continue / 外部评估 Continue / resume 共用）
    void continueGoalLoop();
    /// Goal 状态推给前端卡片（getGoalState 的数据源）
    QJsonObject buildGoalStateJson() const;
    void notifyGoalStateChanged();
    /// 桌面端瞬时提示（/goal 生命周期、/init 进度、/spec 用法、goal 收尾回显）：
    /// 走 toast，不进聊天流也不进红色错误条（对齐 ZCode 的命令回显 / 真错误 / toast 三分法）。
    /// 真错误仍走 notifyStreamError；微信分支各自发文案，不走这里。
    void showInfoNotice(const QString& msg);
    /// 从对话历史构造给评估器的纯文本摘要（最近若干轮 user/assistant）
    QString buildGoalTranscript() const;
    const QJsonArray& getToolDefs() const;
    void invalidateToolDefsCache() const;
    mutable QJsonArray _toolDefsCache;
    mutable std::atomic<int> _toolDefsCacheVersion{0};  // 失效计数：预热结果回填前失效则丢弃
    void warmToolDefsCache();   // 后台预热工具定义：启动后首条请求不再 GUI 线程卡 300-400ms
    QVector<AgentDef> _agents;
    const AgentDef* currentAgentDef() const;
    void initAgents();
    void assignMainAgentPersona();   // 主代理拟人化：按当前主代理身份随机选人设
    // per-session persona 访问（sessionContext() 优先；无会话上下文时回退对话框级兜底）
    QJsonObject mainAgentPersona() const;
    void setMainAgentPersona(const QJsonObject& p);
    void loadAgentPrompt(const QString& agentName, QString& outPrompt);
    QJsonArray getToolsForCurrentAgent() const;
    QJsonArray filterToolsForSubagent(const AgentDef& subDef, const AgentDef& primaryDef) const;
    /// Per-bot capability scope (Phase 3 §5): the bot the current turn belongs to.
    /// Empty = no per-bot override in effect (plain sessions / ephemeral aux chats).
    QString capabilityBotId() const;
    // ── Flow-build gate (single source of truth for both node tools and build discipline) ──
    /// True only when the host injected a node tool engine, the window was opened with the
    /// node editor (WithNodeEditor), and this session already entered flow-building mode.
    /// Always false for standalone builds (WithoutEditor) and editor popups (FromEditor),
    /// so node tools and the flow-build prompt always become available together.
    bool flowBuildModeActive() const;
    /// Node tool names read from the engine definitions, so this set cannot drift away from
    /// the list AgentRegistry filters on.
    QSet<QString> nodeToolNameSet() const;
    void appendTaskToolDef(QJsonArray& tools) const;
    void appendSendMessageToolDef(QJsonArray& tools) const;
    QStringList availableAgentNames() const;
    QJsonArray agentListJson() const;
    QTimer* _subagentDisplayThrottle{nullptr};
    QThreadPool* _streamBuildPool{nullptr};   // 请求体构建后台池：O(历史) 序列化挪出 GUI 线程
    struct SubagentPermRequest {
        QString requestId;
        SubagentSession* session{nullptr};
        QString toolName;
        QString filePath;
        QString operation;
        ChatSession* owner{nullptr};  // 发起子代理的会话（修复多对话串扰：权限弹窗按会话隔离）
    };
    QQueue<SubagentPermRequest> _subagentPermQueue; // 按先后顺序排队
    void showNextSubagentPermission(); // 处理队列中的下一个
    // ── 子代理 question 弹窗(排队处理,复用主代理 question UI) ──
    struct SubagentQuestionRequest {
        QString requestId;
        SubagentSession* session{nullptr};
        QString question;
        QJsonArray choices;
        bool allowEmpty{false};
        ChatSession* owner{nullptr};  // 发起子代理的会话（修复多对话串扰：问题弹窗按会话隔离）
    };
    QMap<QString, SubagentSession*> _subagentQuestionSessions; // requestId -> session(回传用)
    QQueue<SubagentQuestionRequest> _subagentQuestionQueue;
    void handleSubagentQuestion(const QString& requestId, SubagentSession* session,
                                const QString& question, const QJsonArray& choices, bool allowEmpty);
    // _compactionSummaryStartIdx 已迁移到 CompactionManager
    QString _initClaudePath;
    bool _initInProgress{false};
    QSplitter* _mainSplitter{nullptr};

    QMap<quintptr, QJsonArray> _subagentDisplayHistories;
    QMap<quintptr, QString> _subagentDisplayNames;
    // ── 子代理稳定 ownerKey（与 TodoListModel 的 ownerKey 一一对应），用于前端 todos 分流 ──
    QMap<quintptr, QString> _subagentDisplayOwnerKeys;
    // ── 拟人化：sessionKey → 随机分配的 persona（{name, agent, avatar}），随展示透传给前端 ──
    QMap<quintptr, QJsonObject> _subagentDisplayPersonas;
    // ── 并发子代理：记录已完成的 session key，push 时标记 status="completed" 让前端停止转圈 ──
    QSet<quintptr> _completedSubagentKeys;
    // ── 子代理归属会话（修复多对话串扰：子代理显示按 ChatSession 隔离） ──
    // key = SubagentSession 指针，value = 创建该子代理时的 ChatSession
    QMap<quintptr, QPointer<ChatSession>> _subagentDisplaySessionOwners;
    // 多弹窗统一管理：构建所有会话的待处理弹窗（question/权限）全量队列推给前端，
    // 前端不切换会话即可逐个回答（回答按 interactionId 路由回发起会话）
    void pushInteractionQueueToFrontend();
    // SecretCard（Phase 3 §3）与 question 共用一条待处理队列（前端按 kind 分派）。
    // 队列里的 secret 条目在这里现扫各会话 dispatcher 的 wait-manager 得到，不另存一份状态。
    QJsonArray collectPendingSecretCards() const;
    /// pushMainChat=false：只同步辅助对话（右侧标签）的子代理卡片，不动主聊天。
    /// 主聊天永远只画活动会话的卡片，后台会话的子代理流按 ~10Hz 更新，把它们的
    /// 更新也推给主聊天就是反复跨进程重推一份没变过的载荷。切换会话的路径会
    /// 无条件推一次，所以漏推不会造成状态不一致。
    /// 并发节流（方案 3）：节流 tick 只 notify 本周期真正有 live 更新的 aux owner，
    /// 由节流回调把 dirty owner id 列表传进来；空列表 = 全量广播（终态 subagentFinished/
    /// subagentDisplayFinished 等直推路径走默认参数，保证最后一次推送必达）。
    void pushSubagentDisplaysToFrontend(bool pushMainChat = true,
                                        const QStringList& dirtyOwners = QStringList());
    /// 子代理显示的一次「脏变更」登记：按 owner 判定是否需要推主聊天、登记需要
    /// notify 的 aux owner，然后（复用）启动 ~10Hz 合并节流器。
    /// 三处 historyUpdated 写入点（主代理 dispatcher、直连 SubagentSession、
    /// goal-evaluator）**必须**都走这里：_subagentDisplayThrottle 是单例，谁先
    /// 创建 timer 谁定义回调，原先各处自带 lambda 时后两处写的是无门控的
    /// pushMainChat=true，后台会话的子代理 live 更新就会 10Hz 推主聊天。
    void scheduleSubagentDisplayPush(ChatSession* owner);
    /// 该会话的子代理卡片是否有 UI 消费者：主聊天只画 activeSession，右侧面板各画
    /// 自己的会话（AuxChatBridge::owns）。
    bool subagentDisplayConsumed(ChatSession* owner) const;
    /// historyUpdated 写入点只登记「派生字段缓存脏了」（O(1)）；没有 UI 消费者时
    /// 直接让该 key 的缓存失效（切回该会话时由 subagentDisplaysFor 的 miss 分支现算）。
    void cacheSubagentDerived(quintptr key, ChatSession* owner, const QJsonArray& hist);
    /// 把本周期登记的脏 key 统一重算到按 key 的独立动态属性里（push 的 100ms tick 调用）。
    void refreshSubagentDerivedCache();
    // 修复多对话串扰：会话切换后把活动会话的弹窗状态（question/权限确认）同步给前端
    void syncInteractionStateToFrontend();
    // knownAdded/knownRemoved：工具结果头解析出的 +n/-m（-1 表示无统计），见
    // AIChatManager::trackFileWrite —— apply_patch 一次改多个文件时由实现端退回实算
    void trackFileChangeFromToolResult(const QString& toolName, const QJsonObject& args, const QString& resultStr,
                                       int knownAdded = -1, int knownRemoved = -1);
    // _originalFileContentsBeforeToolCall / _filesExistedBeforeToolCall 已迁移到 ChatSession per-session（修复 BUG A）
    // 交互状态（pendingQuestion/bashConfirm/outsideDirConfirm）已迁移到 ChatSession
    // _wechatPendingFollowUp 已迁移到 ChatSession per-session（经 sessionContext() 访问）
    SkillManager* _skillManager{nullptr};
    class MCPManager* _mcpManager{nullptr};
    // ── 宏录制（Record Macro）：录制 AI 操作生成技能 ──
    MacroRecorder _macroRecorder;
    SkillSummarizer* _skillSummarizer{nullptr};
    QJsonObject _pendingRecordedMeta;   // 停止录制时暂存（对话框确认后随技能落盘）
    QString _pendingRecordedDigest;     // takeRecording 前快照，AI 提炼用（录制器复位后 digest 不可读）
    // ── 本地 Hooks（Codex 风格）：事件触发本地命令 ──
    HookManager* _hookManager{nullptr};
    FileChangeTracker* _fileChangeTracker{nullptr};
    ProjectRegistry* _projects{nullptr};     // 工程注册表（plan.md 多工程改造）
    // 远程工程（SSH）连接池 + 打开流程编排。全局一份而不是每工程一份：一个 profile
    // 对应一对连接（SFTP+exec），同一台主机上的多个远程工程共享它。
    SshProjectManager* _sshManager{nullptr};
    // 已连接 memoryFileChanged 的 FileToolEngine（每工程一次），AI 写记忆文件后转发前端刷新面板
    QSet<FileToolEngine*> _connectedMemoryFte;
    class AIConfigManager* _configManager{nullptr}; // 集中管理 AI 配置的持久化与模型限制
    class AgentRegistry* _agentRegistry{nullptr};   // 集中管理 Agent 定义与 system prompt
    QJsonArray _agentPersonas;                      // 子代理拟人化 persona 池（[{name, agent, avatar}]）
    QJsonObject _mainAgentPersona;                  // 兜底：无会话上下文时的 persona（正常路径存 ChatSession per-session）
    // _mentionTargetIsSkill/_activeSkillName/_pendingAttachedImages 已迁移到 ChatSession
    void fetchModelsCatalog();
    void applyModelLimits(const QJsonObject& modelObj);
    void initSkillSystem();
    void initMCPSystem();
public:
    // ── 宏录制（Record Macro）：录制 AI 操作生成技能（前端 AIChatRender 转发）──
    bool startMacroRecording();          // 开始录制当前活动会话
    bool stopMacroRecording();           // 停止录制并推送技能草稿到前端弹窗（空录制直接取消）
    bool macroRecordingActive() const;
    void refineRecordedSkill();          // 前端弹窗"AI 提炼"：LLM 泛化录制步骤
    void createRecordedSkill(const QString& name, const QString& description,
                             const QString& prompt, const QString& toolsCsv);
    void cancelRecordedSkill();          // 前端弹窗取消：丢弃暂存录制
    MacroRecorder& macroRecorder() { return _macroRecorder; }  // ChatSession 记录用户消息用
    HookManager* hookManager() const { return _hookManager; }  // ChatSession 发 user_prompt.submit 事件用

    /// 后台任务完成通知（BackgroundTaskWatcher 调）：把完成回执写进该会话历史，startTurn
    /// 时续跑一轮让代理继续；回合进行中由 watcher 入队，在工具结果落盘后的合法边界以
    /// startTurn=false 投递（只进下一次请求，不另起一轮）。
    /// text 由调用方拼好（id / 命令 / 退出码 / 输出尾部 / 继续工作的要求），只进 API
    /// 请求、不在前端画成用户气泡。用户侧的通知由调用方投递到 NotificationHub。
    /// 群成员隐藏会话不走这里 —— 它们的回合由 GroupChatController 安排。
    bool notifyBackgroundTaskFinished(ChatSession* s, const QString& text, bool startTurn = true);
private:
    void requestRecordSkillDialog();
    QString installRecordedSkill(const QString& name, const QString& description,
                                 const QString& prompt, const QStringList& tools);
    void notifyRecordingChanged();
    /// SkillSummarizer 回调。同 onNotificationRaised：必须是真成员函数——refineRecordedSkill
    /// 每提炼一次就重连一对，lambda 版不去重会叠加连接，finished 时多个 lambda 全部通过
    /// id 守卫，前端收到重复推送。
    void onSkillRefineFinished(const QString& id, const QJsonObject& skill);
    void onSkillRefineFailed(const QString& id, const QString& error);
public: // needed for QMetaObject::invokeMethod from AIChatRender / ChatSession callbacks
    // 当前 goal 自治循环归属的会话（修复 BUG-17：aiStop 只允许归属会话取消宿主单例评估器）
    // 实现放 cpp：内联返回 _goalSession 会实例化 QPointer<ChatSession>::operator T*，
    // 但 ChatSession 在头文件仅前向声明，static_cast 需要完整类型
    ChatSession* goalSession() const;
    // 仅当 goal/spec 属于该会话时才清除（ChatSession::newChat/loadChat 调用，避免误杀其他会话的自治循环）
    void clearWorkflowIfOwnedBy(ChatSession* s);
    // 会话侧交互状态变化（如 aiStop 清空弹窗）后通知重推前端队列
    void notifyInteractionQueueChanged() { if (_mv) pushInteractionQueueToFrontend(); }
    // 停止/取消路径释放会话写锁（cancelAll 不会走 onAllToolCallsCompleted，锁会滞留）
    void releaseWriteLockForSession(ChatSession* s);
    Q_INVOKABLE void answerQuestion(const QString& id, const QString& answer);
    /// SecretCard 回答：payload 是 {"value":"...","allBots":bool} 的 JSON 信封
    /// （值直接进 SecretStore，工具回执只含名字；见 ToolExecutionDispatcher）。
    Q_INVOKABLE void answerSecret(const QString& id, const QString& payload);
    Q_INVOKABLE void answerOutsideDirConfirm(const QString& id, bool allow);
    Q_INVOKABLE void answerOutsideDirAlwaysAllow(const QString& id);
    Q_INVOKABLE void setAutoAllowOutsideDir(const QString& v);
    Q_INVOKABLE QString autoAllowOutsideDir() const;
    /// 子代理通过 parent() 动态查询主代理的自动允许状态，避免静态拷贝不更新
    bool isAutoAllowAll() const;
    /// 群成员实时输出快照（group_read_member_output 的宿主侧一半，执行器拼上控制器的
    /// 槽位快照后回给群管理）：在项目的会话表里找该成员的隐藏会话，取
    /// {running, currentTool, text, thinking}（正文/思考只带尾部，够判断"卡在哪"）。
    /// 找不到会话（还没开工过）时 running=false。控制器侧见
    /// GroupChatController::memberTurnSnapshot。
    QJsonObject groupMemberLiveJson(const QString& groupId, const QString& botId) const;
    void sendMessage(const QString& text, const QString& displaySegmentsJson = QString(), const QString& displayType = QString());
    void triggerAutoSend();
    /// 定时任务到点回调：在后台（不切换 UI 活动会话）创建会话并投递 prompt 执行。
    void onScheduledTrigger(const struct ScheduledTask& task);
    /// 把通知出口注入 NotificationHub（Personal Agent · Phase 2）：
    /// 微信 sink（用户正在微信里对话时直接回微信）→ 托盘 sink（宿主提供，无则忽略）。
    /// 幂等：重复调用只覆盖 sink。
    void installNotificationSinks();
private:
    /// notificationRaised → 前端通知中心的转发。必须是真成员函数：Qt::UniqueConnection
    /// 只对成员函数生效，配 lambda 会告警（qt.core.qobject.connect）且去重实际失效，
    /// installNotificationSinks 的幂等承诺随之落空。
    /// targetChatFile is forwarded verbatim: the frontend notification centre uses it to
    /// support "click an entry, jump back to its conversation".
    void onNotificationRaised(const QString& title, const QString& body,
                              const QString& targetChatFile);
public:
    /// 定时任务结果摘要：最后一条 assistant 文本（截断 500 字）+ 会话文件名。
    QString scheduledResultSummary(ChatSession* s, const QString& chatFile) const;
    static void resolveModelLimits(const QJsonObject& modelObj, const QJsonArray& catalogModels,
                                   int& outContextLimit, int& outOutputLimit);
    /// 「上下文 Max = 默认」档：把已解析的 limits 覆盖为固定 262144/48000。
    /// contextMax 非 "default" 时原样返回（按设置中配置的限制）。
    static void applyContextMax(const QString& contextMax, int& contextLimit, int& outputLimit);
Q_SIGNALS:
    void questionAnsweredSignal(const QString& id, const QString& answer);
    void outsideDirConfirmAnsweredSignal(const QString& id, bool allow);
private:
    bool isPathOutsideProject(const QString& filePath) const;
    // Outside dir confirm state（已迁移到 ChatSession）
    // Bash confirm state（已迁移到 ChatSession）
#ifndef STANDALONE_AI
    mutable INodeToolEngine* _nodeToolEngine{nullptr};
    // _hasNonNodeToolCallInBatch 已迁移到 ChatSession per-session（经 sessionContext() 访问）
#endif

    // WeChat bridge — 通过 WechatController 统一管理（控制器已迁移到 ProjectContainer）
public:
    Q_INVOKABLE void startWechatBridge();
    Q_INVOKABLE void stopWechatBridge();
    Q_INVOKABLE QString wechatStatus() const { return wechatController() ? wechatController()->status() : QStringLiteral("off"); }
    Q_INVOKABLE QString wechatLastError() const { return wechatController() ? wechatController()->lastError() : QString(); }
    Q_INVOKABLE QString wechatLoggedInUser() const { return wechatController() ? wechatController()->loggedInUser() : QString(); }
    Q_INVOKABLE QString wechatQRCodeData() const { return wechatController() ? wechatController()->qrcodeData() : QString(); }
    Q_INVOKABLE void sendWechatMessage(const QString& toId, const QString& text);
    Q_INVOKABLE void sendWechatFile(const QString& toId, const QString& filePath);
    Q_INVOKABLE void wechatLogout();
    Q_INVOKABLE void wechatLogin();
private:
    void onWechatMessageReceived(const QString& from, const QString& fromId,
                                 const QString& text, const QString& room, const QString& roomId,
                                 qint64 timestamp, const QString& contextToken = QString());

    // Terminal integration
    QMap<int, ConPtyProcess*> _terminalProcesses;
    int _nextTerminalId{1};
     bool _isDarkTheme{false};
    bool _restartRequested{false};
    QStringList _restartArgs;               // 重启进程附带的命令行（登录 token 流）
    QSystemTrayIcon* _trayIcon{nullptr};
    QMenu* _trayMenu{nullptr};             // 托盘右键菜单（语言切换时刷新文本）
    QAction* _trayShowAct{nullptr};        // 托盘"显示"项
    QAction* _trayResetEngineAct{nullptr}; // 托盘"重置 WebEngine"项（销毁/重建 AI 聊天后端）
    QAction* _trayQuitAct{nullptr};        // 托盘"退出"项
    // ponytail: 后台运行用的关闭拦截标志（true 时放行 Close、退出 md.exec()）
    bool _quitFromTray{false};
    bool _backgroundModeOn{false};         // 关闭→隐藏到托盘的总开关
    QPointer<QDialog> _standaloneShell;   // 持有当前 MDialog 用于事件过滤/恢复
    MDialog* _standaloneMd{nullptr};       // WithoutEditor 下的 MDialog（主题切换时刷窗口控制按钮图标）
    QPushButton* _helpBtn{nullptr};        // 标题栏帮助按钮（语言切换时刷新 tooltip）
    QEventLoop* _standaloneLoop{nullptr};  // WithoutEditor 模式自管事件循环
    bool _bgHintShown{false};              // 首次最小化到托盘的气泡提示只弹一次
    class UpdateChecker* _updateChecker{nullptr};
public:
    bool isRestartRequested() const { return _restartRequested; }
    /// 重启进程时附带的命令行参数（登录 token 流：{"--user", name, "--token", token}，注销为空）
    const QStringList& restartArgs() const { return _restartArgs; }
    /// 切换用户：进程内完成（停会话 → 重载配置/聊天目录/文件面板 → 重载网页），
    /// 不重启进程。token 参数保留仅为兼容前端桥接签名，实际不使用。
    /// 仅做校验并把 applyUserSwitch 排到事件循环下一轮：本函数由 QWebChannel
    /// 同步调用，而切换会重建 WebEngine 页面，不能在 IPC 调用栈内动页面。
    void requestUserSwitch(const QString& name, const QString& token);
    void requestLogout();
    // 当前激活会话（多会话改造期单会话兼容：始终返回 registry 的 active session）
    // public：ChatSession::loadChat 等需要判断自身是否为 UI 活动会话以决定是否通知前端
    ChatSession* activeSession() const;
    // 当前活动工程的 GitManager（可能为 nullptr：刚切到一个还没建过 GitManager 的工程，
    // syncGitWorkDir 会按需创建）。
    // public：工作区面板的仓库监视器看见 .git/HEAD|index 被外部进程改写后，要调用
    // refreshStatusAsync() 让「变更」视图立即刷新 —— 状态缓存的 2s TTL 会静默吞掉
    // 一次普通 status()。必须走这个访问器而不是 findChild：GitManager 是按工程挂载的，
    // 访问过的旧工程实例仍留在子对象列表里，findChild 会拿到过期的那一个。
    GitManager* gitManager() const;
    // Row/payload shaping for the pending queue, shared with AuxChatBridge so the panel's
    // rows and the main chat's cannot drift apart. Static and pure -- no session involved --
    // because the auxiliary bridge builds rows for *its* conversation, which is not the
    // active one and has no business going through activeSession().
    /// Row preview for one entry: {text, imageCount}. Deliberately without the image
    /// dataUrl -- see AIChatRender::pendingPrompts for why the list stays thin.
    static QJsonObject pendingPromptRow(const PendingPrompt& p);
    /// Full payload for one entry: {text, displaySegments, images}. Same shape as
    /// editLastPendingPrompt's result, so the composer restores both through one path.
    static QJsonObject pendingPromptPayload(const PendingPrompt& p);
protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
private:
    void setupTrayForBackground(class MDialog& md, QDialog* dlg);
    /// 图像插件预热（worker 上枚举/加载 imageformats，含 qico），实现见 AIChatDialogUiBinder.cpp。
    /// QIcon(":/res/mv.ico") 首次会同步加载图像插件，11:05 启动实测 3.7s。
    static void warmTrayIconAsync();
    /// 品牌图标（窗口 + 托盘）统一应用口：插件预热就绪即用，否则挂轮询稍后补。
    void applyAgentBrandIcon();
    /// 预热未完成时的补应用定时器（objectName 判重，不加成员以免改 sizeof）。
    void ensureBrandIconPoll();
    void showBackgroundHintIfFirstTime();
    // 关闭窗口统一入口：已记住选择则直接执行，否则弹前端选择框（桥未就绪时降级为最小化托盘）
    void handleCloseRequested();
    void hideToTray();
    void quitFromTray();
    void onCloseActionAnswered(const QString& action, bool remember);
    // 弹窗待决状态不落本地成员：真值存在 AIChatRender::_closePromptPending（MarkdownRender.dll）。
    // MVisionFlow 也 new AIChatDialog()，此处添成员会改变 sizeof(AIChatDialog)，
    // 旧 exe + 新 DLL 组合即堆越界写 → 保持布局不变，只加普通成员函数。
    void playSoundFile(const QString& filename);
    // 切换会话前同步共享历史容器：保存当前会话 + 载入目标会话内容（防止覆盖对话文件）
    void syncSessionForSwitch(ChatSession* target);
    // 同步 _configManager/_provider/_agentRegistry/m_usageTracker 到目标会话快照
    // （运行中的会话切换同样需要，否则 UI 发送会用错模型 → 空响应）
    void syncSessionConfig(ChatSession* target);
    // 后台会话完成提醒：跳转到指定会话（跨工程），供通知点击回调使用
    void focusSession(ChatSession* s);
    void notifySessionCompleted(ChatSession* s);
    ChatSession* _notifyPendingSession{nullptr};  // 最近一次"完成通知"对应的会话（点击通知时跳转）
    // 渲染水位线已迁移到 ChatSession，经 activeSession() 读写（null 安全）
    int renderedMsgCount() const;
    void setRenderedMsgCount(int v);
    // AI 输出文件追踪已迁移到 ChatSession
    QStringList recentAiOutputFiles() const;
    void appendRecentAiOutputFile(const QString& p);
    void clearRecentAiOutputFiles();
    // 排队消息队列已迁移到 ChatSession
    bool hasPendingPrompts() const;
    int pendingPromptCount() const;
    PendingPrompt dequeuePendingPrompt();
    /// 取出第一条被标记为"下一次模型调用间隙发送"的排队消息；没有标记条目时返回空条目
    /// （默认等本轮 [Done] 才发，只有显式标记的条目会在间隙插入）。
    PendingPrompt dequeueGapPendingPrompt();
    /// 标记/取消标记某条排队消息在下一次模型调用间隙发送（行内"发送"按钮）。
    void markPendingPromptGap(int index, bool on);
    void enqueuePendingPrompt(const PendingPrompt& p);
    void clearPendingPrompts();
    void removeLastPendingPrompt();
    /// 取出并移除最后一条排队消息（编辑排队消息：内容交还原地发送）
    PendingPrompt popLastPendingPrompt();

    // ── Pending queue rows (multi-item) ────────────────────────────────────────
    // The two static shapers live in the public block above (AuxChatBridge calls them).

    /// Rows of the active session, in send order.
    QJsonArray pendingQueueRows() const;
    /// Reorder, drop and pull-out, all on the active session; each syncs the front end.
    void movePendingPrompt(int from, int to);
    void removePendingPrompt(int index);
    QJsonObject takePendingPrompt(int index);
    /// Push count + list to the active session's front end. The count setter short-circuits
    /// on an unchanged value, so a reorder (or a take, where the count *does* change but the
    /// rows all shift) needs the explicit notify as well.
    void pushPendingQueueToFrontend();
    // 工具 follow-up 标志已迁移到 ChatSession
    bool isToolFollowUp() const;
    void setIsToolFollowUp(bool v);
    // 工具调用暂存容器已迁移到 ChatSession（AIStreamProcessor/AIChatRender 取址绑定）
    QJsonArray& pendingToolCalls();
    QMap<int,QJsonObject>& anthropicBlocks();
    void syncStreamBindings();
    // 工程级共享服务已迁移到 ProjectContainer
    // （gitManager() 的声明已移到 public 段：工作区面板桥需要它）
    void setGitManager(GitManager* g);
    FileChangeTracker* fileChangeTracker() const;
    // 会话所属工程的写锁 tracker（跨工程后台会话的锁要落在自己工程的 tracker 上）
    FileChangeTracker* fileChangeTrackerForSession(ChatSession* s) const;
    void setFileChangeTracker(FileChangeTracker* t);
    FileToolEngine* fileToolEngine() const;
    void setFileToolEngine(FileToolEngine* e);
    WechatController* wechatController() const;
    void setWechatController(WechatController* w);
    // 聊天历史根目录已迁移到 ProjectContainer（用户域派生，见 ProjectContainer::chatDir）
    QString chatDir() const;
    // 会话级杂项状态已迁移到 ChatSession
    QStringList& detectedPaths();
    QString lastSystemPrompt() const;
    void setLastSystemPrompt(const QString& p);
    QMap<QString,int>& readFileCounts();
    QString& toolDisplayBuffer();
    bool toolRoundActive() const;
    void setToolRoundActive(bool v);
    // 当前会话文件路径已迁移到 ChatSession
    QString chatFile() const;
    void setChatFile(const QString& f);
    // 发送中标志已迁移到 ChatSession
    bool isSending() const;
    void setIsSending(bool v);
    // 停止/子代理/Goal 状态已迁移到 ChatSession
    bool stopRequested() const;
    void setStopRequested(bool v);
    QList<SubagentSession*>& runningSubagents();
    SubagentSession* activeSubagent() const;
    void setActiveSubagent(SubagentSession* s);
    bool goalEvalInProgress() const;
    void setGoalEvalInProgress(bool v);
    // 交互状态已迁移到 ChatSession（引用访问器，读/写统一）
    QString& pendingQuestionId();
    QString& pendingQuestionText();
    QJsonArray& pendingQuestionChoices();
    bool& pendingQuestionAllowEmpty();
    bool& pendingQuestionAnswered();
    QString& pendingQuestionAnswer();
    QString& outsideDirConfirmId();
    QString& outsideDirConfirmTool();
    QString& outsideDirConfirmPath();
    QString& outsideDirConfirmOperation();
    bool& outsideDirConfirmResult();
    bool& outsideDirConfirmAnswered();
    QString& bashConfirmId();
    QString& bashConfirmCommand();
    bool& bashConfirmResult();
    bool& bashConfirmAnswered();

    // 从 showDialog / executeToolCalls 提取的方法
    void renderChatFallback(const QString& streaming, const QString& errorMsg, bool dark);
    // 前端首屏就绪(__assistantUIReady)后撤下加载遮罩、显示聊天视图；带 ~8s 兜底超时
    void revealChatViewWhenReady(QWebEngineView* webView, AIChatLoadingOverlay* overlay);
    // 右侧 Qt 文件树可见性真源：无活跃用户（停在登录页）或启动动画期间不显示，
    // 登录完成后按"用户是否折叠过"恢复。启动遮罩与登录完成两处都只调它
    void syncFilePanelVisible();
    // Workspace panel (Web) requests coming back from the page. The bridge only reports
    // intent -- the splitter, the persisted keys and the login gate all live here.
    void onWorkspacePanelOpenRequested(bool open);
    void onWorkspacePanelModeRequested(const QString& mode);
    void onWorkspacePanelWidthRequested(int width);
    void onWorkspacePanelTabRequested(const QString& tab);
    // Persisted state of the Web panel. New keys on purpose: the old
    // aiChatMainSplitterStateV2 keeps serving native mode and is never migrated or deleted.
    // 2026-09-28: 本地文件树下线后 native 模式不再可达（workspacePanelMode 恒返回 web），
    // 旧存档的读写点已收进 `if (_filePanelHost)` —— 等于只服务那条防御性回退分支。
    QString workspacePanelMode() const;
    void setWorkspacePanelMode(const QString& mode);
    QJsonObject workspacePanelState() const;
    void onOpenFileRequested(const QString& path);
    void onAudioTranscribeRequested(const QString& audioBase64, const QString& format);
    void onSetConfigRequested(const QString& key, const QString& value);
    QString readCompileEnvironments() const;
    void onChatListRequested();
    // projectUri 非空 = 删除的是远程工程分组，按 URI 认身份（见 AIChatHelper 同名说明）
    void onDeleteFolderChatsRequested(const QString& projectDir, const QString& projectUri);
    bool buildWritePreviewStream(const QList<ToolCallRequest>& requests);
    // syncGitWorkDir 已 public（ChatSession 经 host 调用）
    // showDialog extraction helpers
    void setupChatRenderConnections();
    void setupSlashCommands();

    // setupChatRenderConnections — 按职责分组的子绑定（每组对应若干 AIChatRender 信号）
    void bindHistoryNavigation();          // rewind(用户消息) / refresh / branch / dismissSubagent
    void bindAttachmentsAndMessageInput(); // attachedImages / send / stop / cancelPending
    void bindAgentsAndCommandsCatalog();   // agents / skills / commands / injectFileRef / executeCommand
    void bindConfigAndDirectoryTree();     // cachedConfig + configRequested / setConfig / dirTree / selectFile / tokenUsage
    void bindChatListAndProjectLifecycle();// chatList / newChat / openProject / loadChat / delete / rename / openDir / openUrl
    void bindMediaAndPromptOptimize();     // audioTranscribe / optimizePrompt / cancelOptimize / openFile / saveFile
    void bindTerminal();                   // create / write / close
    void bindGitAndSystem();               // Git init / focusWindow / showNotification / toggleDevTools
    void bindSshBridge();                  // SSH 连接池 + 远程工程注册钩子 + 前端桥接

    // setupSlashCommands — 按主题拆分
    void registerSlashCommandDescriptors();
    void initSpecAndGoalControllers();
    void initGoalEvaluator();
    void bindSpecWorkflowSignals();
    void bindSlashHandlerActions();

    // showDialog 内可剥离的纯 UI / 初始化段
    void applyInitialThemeAndLanguage(ShowMode mode);
    void applyThemeSheet();
    // 主题模式解析："system" 跟随系统深浅，否则 "true" = 深色
    static bool resolveThemeDark(const QString& mode);
    void applySplitterTheme();
    // 登录完成后补齐启动期跳过的非用户域资源装载（showDialog 的延后部分）
    void finishDeferredStartup();
    // 用户切换的实际执行体（必须跑在事件循环里，不能在 QWebChannel 调用栈内）
    void applyUserSwitch(const QString& name);
    void startModelsCatalogTimer();
    void buildStandaloneTitleBarButtons(class MDialog& md, QDialog* dlg);
    // Sidebar (chat-history column) collapse toggle, placed in the title bar right after the
    // window icon. The web sidebar no longer carries its own toggle button.
    void buildSidebarToggleTitleBarButton(class MDialog& md);
    // 侧边栏标题栏按钮的 tooltip：组合键跟随设置（快捷键分类）的 shortcutToggleSidebar，
    // 改绑 / 切语言后都要重算，避免 tooltip 与实际键位不符
    QString sidebarToggleTooltip() const;
    void updateSidebarToggleTooltip();
    // File panel (Qt file tree on the right) toggle, placed in the title bar next to the
    // window buttons. Neither the panel nor the web column keeps an in-place toggle any
    // more: the web column used to reserve a top row just to host the "show" button.
    void buildFilePanelToggleTitleBarButton(class MDialog& md);
    // Collapse/expand the Qt file panel. Single entry point for the title bar button;
    // the collapsed flag lives in the splitter archive, not on the page.
    void toggleFilePanel();
    // 重置 AI 聊天 WebEngine：销毁旧 view/page/off-the-record profile（连带其 renderer
    // 子进程与 Chromium 侧资源）后重建并重放绑定/重推前端状态。运行中会话禁止。
    // confirm=false = 进程内切换用户时静默调用（用户已明确表达切换意图，不再二次确认）。
    void resetWebEngineProfile(bool confirm = true);

    // onAllToolCallsCompleted 内部小段
    void clearRunningToolUi();
    /// 从 _streamController 收集本轮 timing 字段对象（空对象=无可附内容）。
    /// 由消息构造方在 append 前内联进消息——不可再用"append 后 replaceAt 补写"：
    /// replaceAt 会把 ChatHistory::tailOnlyGrowth 打成 false，前端每轮退回全量
    /// getMessages + 整体重渲染，是轮转内存突发的最大来源（2026-09 内存排查结论）。
    QJsonObject collectStreamTiming() const;
    void convertToolResults(const QJsonArray& toolResults,
                            QJsonArray& outFinalToolResults,
                            QList<QJsonObject>& outSubagentDisplayMsgs);

    // startStreaming 内部 — 系统提示词构建
    QString buildSystemPrompt(const QString& model);

    // handleStreamFinished decomposition
    /// 返回 true 表示 Flow 校验修复已调度续流（调用方应提前结束本轮处理），
    /// false 表示未接管（调用方可继续走占位文案/自动恢复逻辑）
    bool handleFlowRepair();
    void handlePlanToBuildTransition();
    void askSwitchToBuildMode();
    void handleStreamError(const struct SSEStreamClient::ErrorInfo& error);
    void handleHttp400DebugDump(int statusCode, const QByteArray& body);
    /// HTTP 400 自愈：请求体被服务端拒绝多为历史里残留了不规范消息（通常是上一个
    /// AI 回复 / 工具调用）。删除最后一个 AI 回复与最后一条发给 AI 的消息后重新发送。
    /// 返回 true 表示已接管（调用方直接返回，不再走失败收尾）。
    bool tryRecoverFromHttp400();
    /// Reactive compaction：provider 报上下文超限（HTTP 400 带 context_length_exceeded /
    /// prompt is too long 等签名）时当场压缩，摘要应用后重发被中断的原请求。
    /// 返回 true 表示已接管（调用方直接返回，不再走删尾自愈/失败收尾）。
    bool tryRecoverFromContextOverflow(const QString& errorMsg);
    void scheduleRetry(const QString& msg, int delayMs);
    void finalizeFailedResponse(const QString& msg);
    void handleEmptyToolCalls();
    bool detectDoomLoop();
    // ── 自动恢复（修改：无响应续流 / 输出循环打断） ──
    /// 模型无响应（空内容/纯思考/截断）时注入纠正性 user 消息并重新开流，
    /// 让长程任务接着执行而不是结束对话。返回是否已接管本轮。
    bool autoRecoverTurn(const QString& reasonMsg, const QString& correctiveText);
    /// 检测本轮 assistant 输出是否陷入循环：content 与 thinking 都纳入判定，
    /// 覆盖相邻重复 / 周期交替 / 近似退化 三类循环。
    bool contentIsRepeating(const QString& content, const QString& thinking = QString()) const;
    void logChatResponse();
    /// 失败/超时终局也落一份精简流日志（末 N 条 SSE + 距最后有效事件的空闲时长）。
    /// 正常落盘路径不会执行，断流/吊住这类问题否则无据可查。
    void logStreamFailure(const QString& stage, const SSEStreamClient::ErrorInfo& error);
    void clearStreamingState(const QString& finalContent, const QString& truncWarn);

};
#endif
