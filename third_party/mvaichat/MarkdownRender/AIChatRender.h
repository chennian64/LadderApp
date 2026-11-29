#ifndef AICHATRENDER_H
#define AICHATRENDER_H
#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QString>
#include <QVariantList>
#include <QElapsedTimer>
#include <QFuture>
#include <QPointer>
#include <functional>
#include <QAbstractNativeEventFilter>
#include "mddefines.h"
#include "BackgroundCommandManager.h"

class QTimer;

class MDLIB_EXPORT AIChatRender : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    explicit AIChatRender(QObject *parent = nullptr);
    ~AIChatRender() override;
    bool nativeEventFilter(const QByteArray& eventType, void* message, qintptr* result) override;

    Q_INVOKABLE QJsonArray getMessages() const;
    // 全量消息压缩通道：qCompress+base64 字符串返回。WebChannel 原生 QJsonArray
    // 返回会触发主线程 toJson+递归 wrap+toVariant 三重转换（5MB 历史实测 3.9s 停顿），
    // 字符串返回把主线程成本压到 ~200ms；前端剥 qCompress 4 字节长度头后用
    // 浏览器原生 DecompressionStream('deflate') 解压。
    /// Returns QFuture: the whole encode (toJson -> qCompress -> base64 -> Latin-1) runs on
    /// a worker pool instead of the GUI thread -- the same arrangement
    /// AuxChatBridge::getMessagesCompressed has always used. QWebChannel defers the
    /// response until the future finishes (documented for Qt 6), so the page awaits the
    /// same promise and the protocol is unchanged. A megabyte-level deflate running on the
    /// GUI thread stalls QtWebEngine's frame scheduling (frameGap 1.5~2s, 0.4~0.7s input
    /// lag measured 2026-09-27).
    Q_INVOKABLE QFuture<QString> getMessagesCompressed() const;
    Q_INVOKABLE QJsonArray getMessagesFrom(int fromIndex) const;
    Q_INVOKABLE int getMessageCount() const;
    /// 历史修订号（由 ChatHistory 每次修改递增）。前端先取修订号、与上次一致
    /// 则跳过 getMessages 全量拉取 —— 消除后台会话信号与重复信号造成的
    /// 全量历史（含 base64 图片）跨进程传输。未接线时返回 -1（前端退回全量拉取）。
    Q_INVOKABLE int getMessagesRevision() const { return _messagesRevision ? *_messagesRevision : -1; }
    Q_INVOKABLE int getSubagentDisplaysRevision() const { return _subagentDisplaysRevision; }
    /// 消息历史是否「自上次 ack 以来只发生过尾部追加」。true 时前端可用
    /// getMessagesFrom(lastCount) 增量拉取新增尾部（跳过 [0,lastCount) 的重传）；
    /// false（发生过改写型修改）时退回全量。未接线时返回 false（前端始终全量，等价旧行为）。
    Q_INVOKABLE bool isTailOnlyGrowth() const { return _tailOnlyGrowth ? *_tailOnlyGrowth : false; }
    /// 前端全量拉取完成后调用，把「尾部只增」标志复位为 true，后续追加重新允许增量。
    Q_INVOKABLE void ackTailOnlyGrowth();
    /// 单次往返的同步包：把 messagesUpdated 每轮需要的元数据（修订号 / 子代理修订号 /
    /// 是否运行中 / 是否有待确认）+ 尾部增量窗口合并成一次 QWebChannel 调用。
    ///
    /// 动机：QWebChannel 每次往返本身就要几十 ms（GUI 线程 + runJavaScript 注入），
    /// 而一轮同步原先要串 getMessagesRevision / getSubagentDisplaysRevision / isRunning /
    /// hasPendingInteractionConfirm / isTailOnlyGrowth / getMessageCount / getMessagesFrom /
    /// isTailOnlyGrowth 共 8 次。实测（2026-09-27 perf_probe.log）每轮 232~644ms 全花在
    /// 这些往返上——同轮的 adapt 只有 0~2ms。合并后每轮只走 1 次（增量命中时）。
    ///
    /// sinceCount = 前端已同步的 raw 条数（未同步过传 -1）。尾部窗口起点回退一条
    /// （max(0, min(sinceCount, count) - 1)），同时覆盖「纯追加」与「流式改写最后一条」。
    /// messages/count/tailOnly 是同一个同步快照里取的，故前端无需再补一次
    /// 「拉完复查标志」——包内自洽。
    ///
    /// 返回：{rev, displaysRev, running, pendingConfirm, count, tailOnly, from?, messages?}
    /// （仅 tailOnly 为 true 且窗口有效时才有 from/messages）。旧后端无此方法，前端回落旧路径。
    Q_INVOKABLE QJsonObject getSyncBundle(int sinceCount) const;
    /// 会话切换的元数据快照：把 activeSessionChanged 之后原先需要 13 次 QWebChannel
    /// 往返的 per-session 状态（子代理显示 / 工程与会话 id / 待办 / token / 文件改动 /
    /// 排队数 / 待确认队列 / autoAllow / 消息修订号）合并成一次调用。
    ///
    /// 动机与会 getSyncBundle 相同：QWebChannel 的每次往返都在 GUI 线程排队，会话切换
    /// 时 12 个独立 getter 虽然由前端 Promise.all 发起，C++ 侧仍然逐个派发、逐个序列化
    /// 返回值。合并后切换只多一次短往返；历史仍走 getMessagesCompressed（大 payload 的
    /// 编码在 worker，回包大小不变），所以首屏内容不会被延后。
    ///
    /// 返回：{displays, projId, sessions, sessId, todos, tokenUsage, fileChanges,
    ///        pendingPromptCount, pendingQuestions, outsideDirConfirms,
    ///        autoAllowOutsideDir, messagesRev}
    /// 旧后端没有此方法，前端回落原来的逐项拉取路径。
    Q_INVOKABLE QJsonObject getSwitchSnapshot() const;
    /// 流式状态合并拉取：单次 IPC 返回 内容/思考/工具输入 的增量尾部（分别自
    /// contentFrom / thinkingFrom / toolInputFrom 起）以及 agent/persona，替代原先
    /// 每次 5 次跨进程调用 + 全量字符串重传。
    /// 尾部格式 {total, text}；from 越界（<0 或 >total，如后端已清空重开、工具已切换）
    /// 时返回全量文本，前端据此自愈重建本地缓冲。
    ///
    /// toolInput 同样必须走增量：它是「自本工具开始累积至今的完整 JSON」（setToolInputDelta
    /// 覆盖式保存累积值），write_file 写入 200KB 文件时单串可达 250KB+，若每 50ms 全量
    /// 回传，单次工具调用的重传量就达数百 MB。工具切换时 _deltaInput 被清空重开，
    /// total 回落到 0 < from，前端会自动整段替换，无需额外信号。
    ///
    /// 签名变更（2 参 → 3 参）：QWebChannel 按方法名索引、不支持同名重载，故不保留旧
    /// 签名。前端在 3 参调用返回空时自动降级为 2 参调用（见 bridge.ts pullStreamingState），
    /// 旧版后端的 toolInput 仍为 {id,name,input} 全量格式，前端两种格式都能处理。
    Q_INVOKABLE QJsonObject getStreamingState(int contentFrom, int thinkingFrom, int toolInputFrom) const;
    /// 后端权威「当前在做什么」（见 setStreamPhase）。字段：
    ///   phase  : idle | building | connecting | streaming | retrying | tool | compacting
    ///   sec    : 当前阶段已持续秒数（building/connecting/streaming 有效）
    ///   idleSec: 距最后一个 SSE 事件的秒数（<>0 时有效，-1 = 无在途请求）
    ///   retryIn: 距离后端自动重发还有几秒（>=0 时有效；-1 = 不会重发）
    ///   retryNo: 第几次自动重发（0 = 不是重试）
    ///   tool   : 正在执行的工具名（tool 阶段有效）
    /// 前端只用它决定提示文案 —— 不再用「本地计时超过 N 秒」猜后端状态。
    /// 页面重载（运行态信号已发过）后靠这个接口补一次，否则只能等下一拍心跳。
    Q_INVOKABLE QJsonObject getStreamPhase() const;
    Q_INVOKABLE QString getStreamingContent() const;
    Q_INVOKABLE QString getStreamingThinking() const;
    Q_INVOKABLE QJsonArray getToolCallStatus() const;
    Q_INVOKABLE QString getTheme() const;
    /// 右侧 Qt 文件树面板是否展开（含宽度 > 0）。未接线 / 登录页（文件树隐藏）返回 false。
    /// 注意：网页层不再据此摆放待办面板 —— 待办固定浮在聊天区右上角，只有用户点「折叠」
    /// 才回聊天流；该属性保留为原生文件树展开态的一般性上报。
    Q_INVOKABLE bool isFilePanelOpen() const { return _filePanelOpen; }
    void setFilePanelOpen(bool open) { _filePanelOpen = open; }
    void notifyFilePanelOpenChanged();
    Q_INVOKABLE QJsonObject getConfig() const;
    Q_INVOKABLE QString getLanguage() const;
    Q_INVOKABLE QString getRunningTool() const;
    Q_INVOKABLE QString getStreamingAgent() const;
    Q_INVOKABLE QJsonObject getStreamingPersona() const;
    Q_INVOKABLE bool isRunning() const;
    /// 上下文压缩进行中（前端据此显示"上下文正在压缩中"状态而非流式内容）
    Q_INVOKABLE bool isCompacting() const { return _compacting; }
    void setCompacting(bool active);
    Q_INVOKABLE int pendingPromptCount() const;

    /// 回退到某条用户消息（ZCode 对齐）：按 messageID 定位，fallbackIndex 只给“没有 id
    /// 的旧记录”兜底。只回退消息，不动文件 —— 文件恢复是独立动作（见 applyRewindFiles）。
    Q_INVOKABLE void rewind(const QString& messageId, int fallbackIndex);
    /// 恢复上一次回退边界之后的文件改动（用户在独立提示里选择“恢复文件”时才调用）
    Q_INVOKABLE void applyRewindFiles();
    /// 同上，但可指定是否连冲突文件一起恢复（ZCode applyFileRewind 的 force）
    Q_INVOKABLE void applyRewindFilesWithForce(bool force);
    /// 最近一次文件回退的结果 {ok, restored, conflicts, error}（会话层在信号回调里写入）
    Q_INVOKABLE QJsonObject lastRewindResult() const;

    // ── 回退文件预览/恢复的异步入口（git 子进程全在会话层线程池里跑）──
    // QWebChannel 对 QFuture 延迟应答：前端 await 同一个 Promise，期间 GUI 线程零阻塞。
    // provider 由 AIChatDialog 注入（同 setGroupActivityProvider 模式），未接线时回
    // {available:false} / {ok:false}，前端据此不弹窗。
    void setRewindPreviewProvider(
        std::function<QFuture<QJsonObject>(const QString&, int)> fn)
    { _rewindPreviewProvider = std::move(fn); }
    void setRewindApplyProvider(
        std::function<QFuture<QJsonObject>(bool)> fn)
    { _rewindApplyProvider = std::move(fn); }
    /// @return {available, safe:[], unsafe:[], ignored:[], error?, tempFrom?}
    Q_INVOKABLE QFuture<QJsonObject> rewindPreviewAsync(const QString& messageId, int fallbackIndex) const;
    /// @return {ok, restored, conflicts:[], error?}
    Q_INVOKABLE QFuture<QJsonObject> applyRewindFilesAsync(bool force);
    Q_INVOKABLE void insertCode();
    Q_INVOKABLE void exportMarkdown(int messageIndex);
    Q_INVOKABLE void deleteMessage(int messageIndex);
    Q_INVOKABLE void refreshMessage(int messageIndex);
    Q_INVOKABLE void branchFromMessage(int messageIndex);
    Q_INVOKABLE void copyToClipboard(const QString& text);
    Q_INVOKABLE void copyImageToClipboard(const QString& dataUrl);
    Q_INVOKABLE void exportCodeToFile(const QString& code, const QString& ext);

    void setChatHistory(const QJsonArray* history);
    /// 接线 ChatHistory::versionPtr()，供 getMessagesRevision 读取（与会话切换同步更新）
    void setMessagesRevision(const int* revision) { _messagesRevision = revision; }
    /// 接线 ChatHistory::isTailOnlyGrowth() 的标志指针（与会话切换同步更新）
    void setTailOnlyGrowthSource(const bool* flag) { _tailOnlyGrowth = flag; }
    /// 接线 ack 回调（转发 ChatHistory::ackTailOnlyGrowth）。MarkdownRender 库不反向
    /// 依赖 MVAIChat，故经 std::function 由宿主注入。
    void setTailOnlyGrowthAck(std::function<void()> fn) { _tailOnlyGrowthAck = std::move(fn); }
    /// 聊天记录全文检索（会话库）由宿主注入：返回 chats 数组，元素形如
    /// {chatFilePath,title,fileName,projectDirName,matches:[{messageIndex,line,text,
    /// column,role,preview}]}。未接线时退回扫磁盘上的旧 chat_*.json。
    void setChatSearchProvider(std::function<QJsonArray(const QString&, int)> fn)
    { _chatSearchProvider = std::move(fn); }
    void setStreamingData(const QString* accumulated, const QString* thinking);
    void setPendingToolCalls(const QJsonArray* pending);
    void setTheme(const QString& theme);
    void setLanguage(const QString& language);
    void setConfig(const QJsonObject& config);
    void setRunningTool(const QString& toolName);
    void clearRunningTool();
    void setStreamingAgent(const QString& agent);
    void setStreamingPersona(const QString& name, const QString& avatar);
    void setToolInputDelta(const QString& id, const QString& name, const QString& input);
    void clearToolInputDelta();
    void notifyToolInputDelta();
    Q_INVOKABLE QJsonObject getToolInputDelta() const;
    void setRunning(bool running);
    /// 写入后端权威阶段并广播变更（payload 未变则静默，streaming 期间因此零开销）。
    /// 状态存动态属性，不加数据成员 —— MVAIChat / MVisionAIChat 两个宿主都自己 new
    /// 这个类，改 sizeof 就得连带重编全部消费者。
    void setStreamPhase(const QJsonObject& phase);
    // 即时更新缓存聊天列表中的 running 字段（转圈时机：发出即转、结束即停，
    // 不等待全量列表重建——重建在后台线程扫描磁盘，延迟大）
    void updateCachedChatRunning(const QString& filePath, bool running);
    /// 就地写入/合并缓存聊天列表里的一条会话。列表按磁盘 chat_*.json 扫描，而
    /// saveChat 是异步的（单线程保存池），新会话的文件往往比扫描晚落地 —— 于是
    /// "新对话过了好久才出现在聊天历史里"。这里让内存直接把条目补进缓存，
    /// 磁盘扫描只负责兜住内存看不见的变化（导入/外部改动/删除/改名）。
    /// chatItem 需含 filePath，其余字段（title/updated/messageCount/running）缺省不覆盖。
    /// 分组按工程身份（projectUri 优先，为空退回 projectDir），与 buildChatList 同一口径。
    void upsertCachedChat(const QJsonObject& chatItem, const QString& projectDir,
                          const QString& projectUri, const QString& projectName);
    /// 从缓存列表里就地剔除一条会话（按 filePath 精确匹配）。删除对话后必须调用：
    /// 列表刷新不能只等"invalidate → 信号 → 回拉 → 后台全量扫盘 → 结果落地 → 再补发
    /// 信号 → 再回拉"这条异步链——任何一环掉链子（旧扫描结果被更新的请求作废、扫描
    /// 在途、页面可见性暂停回拉），列表就停在旧快照上，表现为"删掉的对话还在列表里"
    /// （磁盘文件其实已删）。全量重建仍照发，兜住其余磁盘变化。
    void removeCachedChat(const QString& filePath);
    /// 会话列表缓存版本号：只在 _cachedChatList 真的被改动时自增。
    /// 两个用途：① getChatListJson 的预序列化缓存键 —— 这份列表 1500+ 节点 / 59KB，
    /// toJson 实测 18~77ms，而前端一分钟要拉七八次，内容没变时不该重复付这笔钱；
    /// ② 宿主判断"要不要通知前端刷新" —— 替代对整份列表做 QJsonArray 深比较
    /// （那也是逐节点走树，比它要避免的那次刷新还贵）。
    /// 改 _cachedChatList 的代码必须自己 bumpChatListRevision()，否则会读到过期缓存。
    int chatListRevision() const;
    /// why 只用于 MV_PERF_PROBE 下的归因日志（"谁在不停让列表缓存失效"）。
    void bumpChatListRevision(const char* why = nullptr);
    /// 缓存过期：下一次 getChatList 才真正发起后台重建（见 getChatList 的门控）。
    void invalidateChatListCache();
    /// 列表缓存的重建门控，getChatList 与 getChatListJson 共用（两条通道必须踢同一份扫描，
    /// 否则前端切到 JSON 通道后，"删除/改名后列表不刷新"会静默回来）。
    void requestChatListRebuildIfNeeded() const;
    /// 后台重建已启动，清位：扫描在途时不再重复排队。
    void markChatListCacheFresh();
    void setPendingPromptCount(int count);
    /// 返回是否真的发生了变化；未变化时不递增修订号，调用方据此跳过 notify。
    bool setSubagentDisplays(const QJsonArray& displays);
    Q_INVOKABLE QJsonArray getSubagentDisplays() const;
    /// 子代理历史增量拉取：返回 {version, from, items}，items 为 [fromVersion..) 的条目。
    /// 推送载荷只带 historyVersion（不再嵌全量 subagentHistory），前端按版本差拉 tail，
    /// 消掉子代理流式期间每 100ms 的全历史跨进程序列化
    Q_INVOKABLE QVariantMap getSubagentHistorySince(const QString& id, int fromVersion);
    /// 历史数据 owner（AIChatDialog）注入：id → {version, from, items}
    void setSubagentHistoryProvider(std::function<QVariantMap(quint64 id, int fromVersion)> f) { _subagentHistoryProvider = std::move(f); }
    Q_INVOKABLE void dismissSubagentDisplay(const QString& id);
    void setTodoSource(QObject* source);

    // ── Goal 卡片 ──
    // 状态 owner 是 AIChatDialog 的 GoalModeController（全局单例、按会话归属），
    // 这里只注入取值函数，不持有指针：MarkdownRender 不反向依赖 MVAIChat。
    void setGoalStateProvider(std::function<QJsonObject()> f) { _goalStateProvider = std::move(f); }
    /// {active, state: clarifying|pursuing|paused, goal, criteria, iteration,
    ///  maxIterations, startedAt, useExternalEvaluator, chatFile}
    Q_INVOKABLE QJsonObject getGoalState() const;

    void setFileChangeSource(QObject* tracker);
    void setSkillSource(QObject* manager);

    // ── 后台命令任务面板 ──
    // 取数与工具执行同源：任务登记在**执行工具那台 FileToolEngine** 的 _bgManager 上
    // （engine 按工程归宿、会话经 injectServices 一次性绑定），所以这里不缓存指针，
    // 而是注入 provider、每次调用现解析 —— 缓存指针只在对话绑定时刷新，与执行侧的
    // engine 不一致时面板会一直空到下一次切换对话（绑定时序/工程切换均受影响）。
    void setBackgroundManagerProvider(std::function<BackgroundCommandManager*()> provider);
    Q_INVOKABLE QJsonArray getBackgroundTasks(bool includeTail = true) const;
    Q_INVOKABLE void killBackgroundTask(const QString& id);
    // 清除所有已完成的后台任务（并删除其日志文件）
    Q_INVOKABLE int clearFinishedBackgroundTasks() const;

    Q_INVOKABLE QJsonArray getFileChanges() const;
    Q_INVOKABLE QJsonObject listFileChangesForRewind(const QString& messageId, int fallbackIndex) const;
    /// 撤销一个文件的改动。返回 void：远程工程的撤销在 tracker 的工作线程上做，
    /// 调用返回时还没做完，结果一律走 fileChangesUpdated / undoConflictWarning 信号。
    Q_INVOKABLE void undoFileChange(const QString& filePath);
    Q_INVOKABLE void acceptFileChange(const QString& filePath);
    Q_INVOKABLE void acceptAllFileChanges();
    Q_INVOKABLE QString getOriginalFileContent(const QString& filePath) const;

    Q_INVOKABLE QJsonArray getInstalledSkills() const;
    Q_INVOKABLE QString browseForDirectory(const QString& title = QString()) const;
    Q_INVOKABLE QString browseForFile(const QString& title = QString(), const QString& filter = QString()) const;
    Q_INVOKABLE bool installSkillFromLocal(const QString& dirPath);
    Q_INVOKABLE bool installSkillFromRemote(const QString& gitUrl);
    Q_INVOKABLE bool installSkillFromRemoteSubpath(const QString& gitUrl, const QString& subpath);
    Q_INVOKABLE bool uninstallSkill(const QString& name);
    Q_INVOKABLE bool setSkillEnabled(const QString& name, bool enabled);

    // ==== 宏录制（Record Macro：录制 AI 操作生成技能） ====
    // 前端按钮调用 start/stop（经信号转发给 AIChatDialog），状态经 recordingChanged 回推。
    // 录制停止后 AIChatDialog 组装草稿经 recordDialogRequested 推给前端弹窗（无原生对话框）。
    Q_INVOKABLE void startRecording();
    Q_INVOKABLE void stopRecording();
    Q_INVOKABLE bool isRecordingActive() const;
    void notifyRecordingChanged(bool active);
    Q_INVOKABLE void refineRecordedSkill();
    Q_INVOKABLE void createRecordedSkill(const QString& name, const QString& description,
                                         const QString& prompt, const QString& toolsCsv);
    Q_INVOKABLE void cancelRecordedSkill();
    void notifyRecordDialogRequested(const QJsonObject& draft);
    void notifyRecordSkillRefined(const QJsonObject& refined);
    void notifyRecordSkillRefineFailed(const QString& error);
    void notifyRecordSkillCreated(bool ok, const QString& error);

    // ==== 主动通知（NotificationHub 产出：定时任务 / Goal 完成等） ====
    // NotificationHub 住在 MVAIChat，AIChatDialog 把它的 notificationRaised 转到这里。
    // 只用信号/方法转发，不给本类加数据成员（ABI 敏感）。
    // targetChatFile = the conversation a click should open (empty = just raise the window);
    // forwarded verbatim to the frontend notification centre.
    void notifyNotificationRaised(const QString& title, const QString& body,
                                  const QString& targetChatFile = QString());

    // ==== 本地 Hooks（Codex 风格：事件触发本地命令） ====
    void setHookSource(QObject* manager);
    Q_INVOKABLE QJsonArray getHooks() const;
    Q_INVOKABLE bool addOrUpdateHook(const QJsonObject& def);
    Q_INVOKABLE bool removeHook(const QString& id);
    Q_INVOKABLE bool setHookEnabled(const QString& id, bool enabled);
    Q_INVOKABLE bool testHook(const QString& id);
    void notifyHookListUpdated() { Q_EMIT hookListUpdated(); }

    // ==== MCP（Model Context Protocol）管理 ====
    // 与 SkillManager 同样模式：通过 setMCPSource() 持有 MCPManager 指针，
    // Q_INVOKABLE 方法通过 QMetaObject::invokeMethod 转发，避免 MarkdownRender 直接依赖 MVAIChat 头文件。
    void setMCPSource(QObject* manager);
    Q_INVOKABLE QJsonArray getInstalledMCPs() const;
    Q_INVOKABLE bool addOrUpdateMCP(const QJsonObject& def);
    Q_INVOKABLE bool removeMCP(const QString& name);
    Q_INVOKABLE bool setMCPEnabled(const QString& name, bool enabled);
    Q_INVOKABLE QJsonObject getMCPServerStatus(const QString& name) const;
    Q_INVOKABLE void startMCPOAuth(const QString& name);
    Q_INVOKABLE void finishMCPOAuth(const QString& name, const QString& code, const QString& state);
    Q_INVOKABLE void removeMCPOAuth(const QString& name);

    // ==== 定时任务管理 ====
    // 与 MCP 同样模式：通过 setTaskSource() 持有 ScheduledTaskManager 指针，
    // Q_INVOKABLE 方法通过 QMetaObject::invokeMethod 转发，避免 MarkdownRender 依赖 MVAIChat 头文件。
    void setTaskSource(QObject* manager);
    Q_INVOKABLE QJsonArray getScheduledTasks() const;
    Q_INVOKABLE bool addOrUpdateTask(const QJsonObject& def);
    Q_INVOKABLE bool removeScheduledTask(const QString& id);
    Q_INVOKABLE bool setTaskEnabled(const QString& id, bool enabled);
    void notifyTaskListUpdated() { Q_EMIT taskListUpdated(); }

    // ==== Bot 身份（Personal Agent · Phase 0） ====
    // 与 MCP/定时任务同样模式：通过 setBotSource() 持有 BotRegistry 指针，
    // Q_INVOKABLE 通过 QMetaObject::invokeMethod 转发，避免 MarkdownRender 依赖 MVAIChat 头文件。
    void setBotSource(QObject* manager);
    Q_INVOKABLE QJsonArray getBots() const;
    Q_INVOKABLE bool addOrUpdateBot(const QJsonObject& def);
    Q_INVOKABLE bool removeBot(const QString& id);
    Q_INVOKABLE bool setBotMain(const QString& id, bool main);
    void notifyBotListChanged() { Q_EMIT botListChanged(); }

    // ==== Per-bot capabilities（Personal Agent · Phase 3 §5） ====
    // 每个 bot 可以有自己的技能/MCP 子集（<userDataRoot>/bots/<id>/{skills,mcps}.json）。
    // 转发到 SkillManager / MCPManager 上同名的 *Json 方法（Q_INVOKABLE，按名调用），
    // 与上面三个桥接段同一套模式，不给本类加数据成员。
    Q_INVOKABLE QJsonObject getBotCapabilities(const QString& botId) const;
    /// kind = "skills" | "mcps"。enabled 为空 = 显式全关；随后可用 clearBotCapability 复位。
    /// 第三个形参故意收 QVariantList 而不是 QStringList：从 WebChannel 传过来的 JS 数组
    /// 原生类型就是 QVariantList（JSON array → QVariantList 是登记在案的映射），QVariantList →
    /// QStringList 则要靠转换器，参数类型不匹配时 QWebChannel 只会打一条警告、然后拿一个
    /// 空表去调用（表现为"点了全关"）。这里自己 toStringList()，不赌那层转换。
    Q_INVOKABLE bool setBotCapability(const QString& botId, const QString& kind, const QVariantList& enabled);
    /// 删除该 bot 的覆盖表 → 回到跟随全局。
    Q_INVOKABLE bool clearBotCapability(const QString& botId, const QString& kind);

    // Question tool bridge
    void setPendingQuestion(const QString& id, const QString& text, const QJsonArray& choices, bool allowEmpty);
    void clearPendingQuestion();
    Q_INVOKABLE QString getPendingQuestionId() const;
    // 多弹窗统一管理：全量待处理队列（所有会话的 question/权限弹窗），
    // 由 AIChatDialog 构建推送，前端一次拉取全部，不切换会话即可逐个回答
    void setPendingQuestionQueue(const QJsonArray& queue);
    void setPendingOutsideDirQueue(const QJsonArray& queue);
    Q_INVOKABLE QJsonArray getPendingQuestions() const;
    Q_INVOKABLE QJsonArray getPendingOutsideDirConfirms() const;
    Q_INVOKABLE QString getPendingQuestionText() const;
    Q_INVOKABLE QJsonArray getPendingQuestionChoices() const;
    Q_INVOKABLE bool getPendingQuestionAllowEmpty() const;
    Q_INVOKABLE bool hasPendingQuestion() const;
    Q_INVOKABLE void answerQuestion(const QString& id, const QString& answer);
    /// SecretCard 回答：payload 是 {"value":"...","allBots":bool} 的 JSON 信封。
    /// 与 answerQuestion 走同一条 _questionSource 转发路径 —— 前端 bridge.ts 直接
    /// 调 window.__aiChatObj.answerSecret，渲染层少了这个入口，点击就静默丢失，
    /// 会话永远等不到 resume。
    Q_INVOKABLE void answerSecret(const QString& id, const QString& payload);
    void setQuestionSource(QObject* source);

    // Outside directory confirm bridge
    void setOutsideDirConfirm(const QString& id, const QString& toolName, const QString& filePath, const QString& operation);
    void clearOutsideDirConfirm();
    Q_INVOKABLE QString getOutsideDirConfirmId() const;
    Q_INVOKABLE QString getOutsideDirConfirmTool() const;
    Q_INVOKABLE QString getOutsideDirConfirmPath() const;
    Q_INVOKABLE QString getOutsideDirConfirmOperation() const;
    Q_INVOKABLE bool hasPendingInteractionConfirm() const;
    Q_INVOKABLE void answerOutsideDirConfirm(const QString& id, bool allow);
    Q_INVOKABLE void answerOutsideDirAlwaysAllow(const QString& id);
    Q_INVOKABLE void setAutoAllowOutsideDir(const QString& v);
    Q_INVOKABLE bool autoAllowOutsideDir() const;
    void setOutsideDirSource(QObject* source);

    // Close-action prompt bridge（关闭窗口时询问"退出程序 / 最小化到托盘"）
    // AIChatDialog 在收到 Close 事件且用户尚未记住选择时置 pending → 前端弹窗；
    // 前端回答经 closeActionAnswered 回传。前端桥未就绪时由 AIChatDialog 自行降级，
    // 故此处只做状态缓存与信号转发，不含决策逻辑。
    void setClosePrompt(bool pending, int runningCount = 0);
    Q_INVOKABLE QJsonObject getClosePrompt() const;
    Q_INVOKABLE void answerCloseAction(const QString& action, bool remember);

    // WeChat bridge
    void setWechatSource(QObject* source);
    Q_INVOKABLE void wechatStart();
    Q_INVOKABLE void wechatStop();
    Q_INVOKABLE QString wechatStatus() const;
    Q_INVOKABLE QString wechatLastError() const;
    Q_INVOKABLE QString wechatLoggedInUser() const;
    Q_INVOKABLE QString wechatQRCodeData() const;
    Q_INVOKABLE void wechatSendMessage(const QString& toId, const QString& text);
    Q_INVOKABLE void wechatLogout();

    Q_INVOKABLE void sendMessage(const QString& text, const QString& displaySegmentsJson = QString());
    /// Gen UI：visualize 页面里 window.zcode.setWidgetState 的回传（pageId = tool_call_id，
    /// json = modelContent 的 JSON 文本，空串表示清空）。
    Q_INVOKABLE void setGenUiState(const QString& pageId, const QString& json);
    Q_INVOKABLE void stopMessage();
    Q_INVOKABLE QJsonArray getAgents() const;
    Q_INVOKABLE QJsonArray getSkills() const;
    Q_INVOKABLE QJsonArray getAvailableCommands() const;
    Q_INVOKABLE void injectFileReference(const QString& filePath);
    Q_INVOKABLE void executeCommand(const QString& commandName);

    // 搜索功能：搜索聊天历史和项目文件内容（异步：后台线程执行，结果经 searchResultsReady 返回，
    // 避免阻塞 GUI 线程导致输入卡死）
    Q_INVOKABLE void search(const QString& query, int maxResults = 50);
private:
    static QJsonObject searchSync(const QString& query, int maxResults,
                                  const QString& projectDir, const QString& chatDir,
                                  const std::function<QJsonArray(const QString&, int)>& chatSearch);
public:
    Q_INVOKABLE void sendAudioData(const QString& base64Data, const QString& mimeType);
    Q_INVOKABLE void sendAttachedImages(const QString& jsonImages);

    // 单次 prompt 优化（不写入聊天历史）
    // requestId: 前端生成的请求 ID，会原样回传到 promptOptimizeResult/Failed 信号
    // input: 用户原始输入
    Q_INVOKABLE void optimizePrompt(const QString& requestId, const QString& input);
    Q_INVOKABLE void cancelPromptOptimize();

    // 窗口激活（通知点击后切回前台）
    Q_INVOKABLE void focusWindow();
    // 在外部浏览器打开 URL
    Q_INVOKABLE void openUrl(const QString& url);
    // 显示系统通知（右下角弹窗提醒）
    Q_INVOKABLE void showNotification(const QString& title, const QString& body);
    /// Notification with a jump target: clicking the bubble switches the host to the
    /// conversation at targetChatFile (empty = just bring the window forward).
    /// Not Q_INVOKABLE on purpose — only the C++ side knows the chat file of a session;
    /// the frontend keeps using the two-argument overload above.
    void showNotificationAt(const QString& title, const QString& body,
                            const QString& targetChatFile);
    // 打开开发者工具（弹窗，同 F12）
    Q_INVOKABLE void toggleDevTools();
    Q_INVOKABLE QJsonObject getConfig(const QString& key) const;
    Q_INVOKABLE void setConfig(const QString& key, const QString& value);
    /// 系统字体枚举：{families: [全部], mono: [等宽子集]}，供前端字体下拉框动态
    /// 填充（替代写死列表）。mono 用 QFontDatabase::isFixedPitch 判定。
    /// 枚举是重活（几百个 family 逐个 isFixedPitch，冷缓存时主线程实测可卡数百 ms），
    /// 所以拆成"只读缓存 + 后台请求"：getSystemFonts 只回缓存、立刻返回；缓存为空时
    /// 前端调 requestSystemFonts 触发一次线程池枚举，完成后 emit systemFontsUpdated。
    Q_INVOKABLE QJsonObject getSystemFonts() const;
    Q_INVOKABLE void requestSystemFonts();
    /// 枚举本体（纯计算、无 GUI 状态），供线程池调用
    static QJsonObject buildSystemFonts();
    Q_INVOKABLE void runCompileCommand(const QString& command);
    Q_INVOKABLE void detectCompileEnvironments();
    Q_INVOKABLE QJsonObject getTokenUsage() const;
    Q_INVOKABLE QJsonObject getUsageStatistics() const;
    /// 联通测试：只发信号，异步结果经 testConnectionFinished 回来。
    /// 之所以不直接返回结果：网络请求不能阻塞 WebChannel 调用（会卡住整个页面）。
    Q_INVOKABLE void testModelConnection(const QString& requestId,
                                         const QString& url,
                                         const QString& apiKey,
                                         const QString& model,
                                         const QString& apiType);
    /// DeepSeek Harness（~/.dsh）里「自定义模型载入」的原始素材：settings.yaml 全局层、
    /// profiles/<p>/cordis.patch.yml 覆盖层（用户在 harness 界面里加的模型就落在后者），
    /// 以及这些文件里 apiKeyEnv 引用到的密钥（进程环境变量 → ~/.dsh/.env →
    /// ~/.dsh/.credentials.yaml 的 refs 段）。
    ///
    /// 只做「定位文件 + 解引用密钥」，YAML 解析与模型归一留在前端
    /// （utils/dshImport.ts，纯函数可单测）：Qt 没有 YAML 解析器，为一个窄子集在 C++
    /// 里手写一份既难测又难改；而这里的返回值本身也只有几 KB 文本。
    /// 非虚成员 + 无新增数据成员 ⇒ 不改 sizeof / vtable，只要重编 MarkdownRender。
    Q_INVOKABLE QJsonObject readDeepSeekHarnessConfig() const;
    Q_INVOKABLE QJsonArray getDirectoryTree() const;
    /// 请求重建目录树（遍历在线程池执行，完成后 emit directoryUpdated）
    Q_INVOKABLE void refreshDirectoryTree();
    Q_INVOKABLE void expandDirectory(const QString& path);
    Q_INVOKABLE void selectFile(const QString& path);

    Q_INVOKABLE QJsonArray getChatList() const;
    /// 同一份会话列表，但**预序列化**成一个 JSON 字符串再交给 QWebChannel。
    ///
    /// 为什么需要这条通道：QWebChannel 的 `QMetaObjectPublisher::wrapResult` 会为返回值里的
    /// **每一个节点**建 QVariant（QJsonObject/QJsonArray 还要走 `toVariant` 深拷贝），全程在
    /// GUI 线程。实测列表只有 1542 节点 / 36KB，`reply getChatList post=` 却是 **127ms（均）/ 173ms（峰）**，
    /// 一分钟拉二十来次就是 2.5s 的 GUI 时间，栈顶全是 `free_base ← wrapMap ← wrapList`。
    /// 同一个 36KB 走 1542 次节点转换 ⇒ 百毫秒；当成**一个字符串**送过去 ⇒ toJson 只需转义一次。
    /// 解析成本整体搬到渲染进程的 JS 线程（`JSON.parse`），C++ 侧零责任。
    ///
    /// 前端按 `typeof obj.getChatListJson === 'function'` 探测，旧 DLL 自动回落 getChatList，
    /// 所以这条通道与 getChatList 长期并存，不会出现"新前端配旧后端"的错配。
    Q_INVOKABLE QString getChatListJson() const;
    Q_INVOKABLE void requestNewChat();
    /// 新建一个绑定默认 bot 的会话并切过去（侧栏「Bot」按钮：直接与默认 Bot 对话）。
    Q_INVOKABLE void requestNewBotChat();
    /// New session bound to a caller-chosen bot (the sidebar bot picker).  An empty
    /// botId means "no explicit binding" and falls back to the default bot, i.e. the
    /// same path requestNewChat() takes.
    Q_INVOKABLE void requestNewChatWithBot(const QString& botId);
    Q_INVOKABLE void requestOpenProject(const QString& projectDir);
    Q_INVOKABLE void requestLoadChat(const QString& filePath);
    Q_INVOKABLE void requestDeleteChat(const QString& filePath);
    Q_INVOKABLE void requestRenameChat(const QString& filePath, const QString& newName);
    // Archive = a pure list-filter flag (chatDir/archived.json) that never touches the
    // chat file, so a running session may be archived too -- unlike rename/delete, which
    // would shift its write path. Consumed by the front-end "hide archived" filter.
    Q_INVOKABLE void requestArchiveChat(const QString& filePath, bool archived);
    // projectUri 非空 = 该分组是远程工程（ssh://…），后端只按 URI 认身份。
    // 两台主机上的 /home/dev/app 是同一段目录文本，少了这个参数就等于把另一台
    // 主机的会话/改名连带处理了。本地分组传空串。
    Q_INVOKABLE void requestDeleteFolderChats(const QString& projectDir,
                                              const QString& projectUri);
    Q_INVOKABLE void requestRenameFolder(const QString& projectDir, const QString& newName,
                                         const QString& projectUri);
    Q_INVOKABLE void requestExportChats();
    Q_INVOKABLE void requestImportChats();
    Q_INVOKABLE void requestClearAllChats();
    Q_INVOKABLE void openDirectory(const QString& dirPath);
    Q_INVOKABLE QString getChatDirectory() const;
    Q_INVOKABLE QString getCurrentProjectDir() const;
    // 当前对话文件绝对路径（与 getChatList() 返回的 filePath 一致）。
    // 前端据 currentChatChanged + runningChanged 在历史列表当前对话前显示转圈。
    Q_INVOKABLE void cancelCurrentPending();
    Q_INVOKABLE void cancelAllPending();
    /// 立刻发送第 index 条排队消息（打断当前回合）；其余条目保持排队。
    Q_INVOKABLE void sendPendingNow(int index);
    /// 编辑排队消息：取出最后一条排队消息（文本 + display_segments + 图片附件）并返回，
    /// 由前端还原到输入框（等同回退；队列为空时返回空对象）
    Q_INVOKABLE QJsonObject editLastPendingPrompt() const;
    /// 数据 owner（AIChatDialog）注入：弹出最后一条排队消息并组装成 {text,displaySegments,images}
    void setPendingPromptEditProvider(std::function<QJsonObject()> fn) { _pendingPromptEditProvider = std::move(fn); }

    // ── 群成员工作台（Personal Agent · Phase 2 §4）───────────────────────────────
    /// 群视图里点头像要看的"这位成员在群里干什么"：数据在 AIChatDialog 手里的隐藏会话上
    /// （历史消息 + running），照 subagentHistory/pendingPromptEdit 的先例注入 provider。
    /// 只读：没有该 (群,成员) 会话时回 {ok:false}，绝不创建会话或触碰轮次状态机 ——
    /// 成员会话是群状态机的执行上下文，面板只是observer。
    void setGroupMemberActivityProvider(
        std::function<QJsonObject(const QString&, const QString&, const QString&, int)> fn)
    { _groupMemberActivityProvider = std::move(fn); }
    /// { ok, running, rev, startIndex, total, messages:[{role,content,tool_calls,...}] }；
    /// rev 变了才需要重画。
    /// knownRev = 前端手上那版的 rev：一致时只回 { ok, unchanged:true, rev, running } 小回执
    ///（工作台 2s 轮询的空转在 C++ 就地短路，不重建整份裁剪历史、不过 channel 传全量）。
    /// tailLimit = 最多回多少条最新消息（<0 全部，0 服务端默认 40，>0 指定）：成员会话可能
    /// 很长，工作台默认只看尾巴，前端「显示更早」按需放大。startIndex>0 表示还有更早的。
    Q_INVOKABLE QJsonObject getGroupMemberActivity(const QString& groupId, const QString& botId,
                                                   const QString& knownRev, int tailLimit) const;

    // ── 群成员活动汇总（概览页「群成员」分组 + 群视图改动条，Phase 2 §4）──────────
    /// 与工作台同一个数据 owner（AIChatDialog 手上的隐藏会话），但**不带历史消息** ——
    /// 概览页与改动条每 2s 轮询一次，带上那份裁剪历史会让空转变成常态的几十 KB 传输。
    void setGroupActivityProvider(
        std::function<QFuture<QJsonObject>(const QString&, const QString&)> fn)
    { _groupActivityProvider = std::move(fn); }
    /// { ok, rev, members:[{botId,name,running,fileChanges:[…],todos:[…]}] }；
    /// knownRev（前端手上那版的 rev）一致时短路成 { ok, unchanged:true, rev } 小回执。
    ///
    /// Returns QFuture: the provider snapshots its inputs on the GUI thread and serialises
    /// them on a worker (see AIChatDialog::groupActivityJson). Every poll used to build one
    /// QJsonObject per file-change entry and per todo item for every member right here on
    /// the GUI thread -- 500~2200ms stalls measured in stall_stack.log, every 2s. QWebChannel
    /// defers the response until the future finishes, so the page awaits the same promise and
    /// the protocol is unchanged (same arrangement as getMessagesCompressed).
    Q_INVOKABLE QFuture<QJsonObject> getGroupActivity(const QString& groupId,
                                                      const QString& knownRev) const;

    /// 群视图改动条上的三个动作：op = "undo" | "accept" | "accept_all"
    ///（accept_all 覆盖该群所有成员，忽略 botId/filePath）。落到该成员隐藏会话自己的
    /// FileChangeTracker 上 —— 主聊天那套只认当前会话的 tracker，够不着成员。
    void setGroupFileChangeOpProvider(
        std::function<void(const QString&, const QString&, const QString&, const QString&)> fn)
    { _groupFileChangeOpProvider = std::move(fn); }
    Q_INVOKABLE void undoGroupFileChange(const QString& groupId, const QString& botId,
                                         const QString& filePath);
    Q_INVOKABLE void acceptGroupFileChange(const QString& groupId, const QString& botId,
                                           const QString& filePath);
    Q_INVOKABLE void acceptAllGroupFileChanges(const QString& groupId);

    // ── Pending queue, addressed by index ───────────────────────────────────────
    //
    // The queue itself lives on ChatSession (see its _pendingPrompts note): it decides
    // the send order, so reordering has to land there to mean anything. This class only
    // forwards by index; the owner injects the ops (see setPendingPromptOps).
    //
    // The list payload is deliberately thin -- no image dataUrl. A queued entry can carry
    // megabytes of attachments, and one such entry per row per refresh would turn every
    // keystroke-adjacent queue push into a full attachment transfer. Images ride along
    // only in takePendingPrompt, i.e. when the row is actually pulled back for editing.

    /// Rows in send order: [{text, imageCount}]
    Q_INVOKABLE QJsonArray pendingPrompts() const;
    /// Move row `from` to `to` in send order
    Q_INVOKABLE void movePendingPrompt(int from, int to);
    /// Drop row `index`
    Q_INVOKABLE void removePendingPrompt(int index);
    /// Pull row `index` out of the queue and return its full payload
    /// {text, displaySegments, images} for restoring into the composer.
    Q_INVOKABLE QJsonObject takePendingPrompt(int index);
    /// Flag row `index` for injection at the next gap between two model calls (`on`), or
    /// put it back on the default "wait for [Done]" schedule. Toggling is deliberate: the
    /// row's 发送 button has to be undoable without a second command.
    Q_INVOKABLE void setPendingPromptGap(int index, bool on);

    struct PendingPromptOps
    {
        std::function<QJsonArray()> list;
        std::function<void(int, int)> move;
        std::function<void(int)> remove;
        std::function<QJsonObject(int)> take;
        std::function<void(int, bool)> setGap;
    };
    void setPendingPromptOps(PendingPromptOps ops) { _pendingPromptOps = std::move(ops); }
    Q_INVOKABLE QString getCurrentChatFile() const;
    void setCurrentChatFile(const QString& filePath);
    Q_INVOKABLE QString resolveFileDisplayPath(const QString& filePath) const;

    // ── 多工程 × 多会话（plan.md Phase 2+；经信号转发给 AIChatDialog，库保持解耦） ──
    Q_INVOKABLE void switchProject(const QString& id);      // 切换 active 工程
    Q_INVOKABLE void switchSession(const QString& id);      // 切换 active 会话
    Q_INVOKABLE void openProjectByDir(const QString& dir);  // 打开/创建工程
    Q_INVOKABLE void createNewSession();                    // 当前工程下新建会话
    Q_INVOKABLE void closeSession(const QString& id);       // 关闭会话（Tab 关闭，不删文件）
    Q_INVOKABLE QJsonArray getProjects() const;             // 工程列表概要
    Q_INVOKABLE QJsonArray getSessions() const;             // 当前工程下会话列表
    void setProjects(const QJsonArray& projects);
    void setSessions(const QJsonArray& sessions);
    Q_INVOKABLE QString getActiveProjectId() const;
    Q_INVOKABLE QString getActiveSessionId() const;
    void setActiveProjectId(const QString& id);
    void setActiveSessionId(const QString& id);

    // File editor bridge
    Q_INVOKABLE void openFile(const QString& filePath);
    Q_INVOKABLE void saveFile(const QString& filePath, const QString& content, const QString& encoding = QString());

    // Long-term memory files (TRAE-style). scope: "global" (<AppData>/memory.md),
    // "project" (<projectDir>/.memory.md) or "bot" (<AppData>/bots/<botId>/MEMORY.md).
    // getMemoryFile returns {path, content, exists}; saveMemoryFile returns success.
    // botId 仅 "bot" 域使用（其余域传空串）。
    Q_INVOKABLE QJsonObject getMemoryFile(const QString& scope, const QString& botId = QString()) const;
    Q_INVOKABLE bool saveMemoryFile(const QString& scope, const QString& content, const QString& botId = QString()) const;
    QString memoryFilePath(const QString& scope, const QString& botId = QString()) const;
    Q_INVOKABLE void revealInExplorer(const QString& filePath);
    Q_INVOKABLE QString showSaveFileDialog(const QString& defaultPath, const QString& defaultName);
    Q_INVOKABLE QString readClipboard() const;
    Q_INVOKABLE QString readClipboardImage() const;
    Q_INVOKABLE QString captureScreen() const;
    /// 全局热键表：配置键名 -> 组合键（"Ctrl+Alt+S" 形式；空串 = 禁用该动作）。
    /// 目前支持 "hotkeyScreenshot"（截屏）与 "hotkeyToggleWindow"（显示/隐藏窗口）。
    /// 组合键由 MVAIChat 侧按 Configuration("textEditor") 推入（本库不链接 MVUtil）。
    /// 注册是进程级资源，多实例共用一份注册表；被占用/非法组合会 emit hotkeyRegistrationFailed。
    void applyHotkeys(const QJsonObject& hotkeys);
    Q_INVOKABLE QString readLocalFileBase64(const QString& filePath) const;
    void notifyFileContentReady(const QString& filePath, const QString& content, const QString& language = QString(), const QString& encoding = QString());
    void notifyFileSaved(const QString& filePath);
    void notifyFileError(const QString& filePath, const QString& error);

    // Terminal bridge
    Q_INVOKABLE void createTerminal(const QString& shell);
    Q_INVOKABLE void writeTerminal(int terminalId, const QString& data);
    Q_INVOKABLE void resizeTerminal(int terminalId, int cols, int rows);
    Q_INVOKABLE void closeTerminal(int terminalId);
    void notifyTerminalCreated(int terminalId, const QString& shell);
    void notifyTerminalOutput(int terminalId, const QString& data);
    // 新建一个终端实时跟随后台任务日志文件（title 作为终端标签名）
    Q_INVOKABLE void tailBackgroundLog(const QString& logPath, const QString& title);

    Q_INVOKABLE QJsonArray getTodos() const;
    // ownerKey 透传给 TodoListModel::addItem：主代理 ""，子代理面板新增时带归属。
    // QWebChannel 按形参数量派发，与前端 bridge.ts addTodo 的 3 参调用成对修改。
    Q_INVOKABLE void addTodo(const QString& title, const QString& priority, const QString& ownerKey = QString());
    Q_INVOKABLE void removeTodo(const QString& id);
    Q_INVOKABLE void cycleTodoStatus(const QString& id);

    // Git bridge — 转发到 GitManager（QObject*，通过 invokeMethod 调用，
    // 避免 MarkdownRender 直接依赖 MVAIChat 头文件）。
    // status() 聚合了 currentBranch / files / branches / commits，前端单次拉取。
    // 写操作与慢查询返回 QFuture：GitManager 在工作线程跑 git 子进程，
    // QWebChannel 对 QFuture 返回值自动「延迟响应」——前端回调在操作真正结束时
    // 才触发，期间 GUI 线程零阻塞（修复 push/pull 等导致的界面卡死）。
    Q_INVOKABLE QJsonObject getGitStatus() const;
    // 提交历史的深窗口查询（GitView「加载更多」）。QFuture 异步：git log 子进程
    // 跑在 GitManager 的后台线程池，QWebChannel 延迟响应，回调在真正取回时触发。
    // 只在用户点按钮时调一次，别把它接到自动刷新路径上。limit 由 GitManager::log 夹到 [1, 5000]。
    Q_INVOKABLE QFuture<QJsonArray> getGitLog(int limit) const;
    Q_INVOKABLE QFuture<bool> gitStage(const QString& file);
    Q_INVOKABLE QFuture<bool> gitUnstage(const QString& file);
    Q_INVOKABLE QFuture<bool> gitStageAll();
    // 所有暂存文件移出暂存区
    Q_INVOKABLE QFuture<bool> gitUnstageAll();
    // 放弃单个文件的工作区更改（不可恢复）
    Q_INVOKABLE QFuture<bool> gitDiscardFile(const QString& file);
    Q_INVOKABLE QFuture<bool> gitCommit(const QString& message);
    Q_INVOKABLE QFuture<bool> gitPush();
    Q_INVOKABLE QFuture<bool> gitPull();
    Q_INVOKABLE QFuture<bool> gitFetch();
    // ── 会话上下文栏（新建对话底部行）：分支菜单 / 安全切分支 / 拉取 ──
    // 分支菜单数据：一次 for-each-ref + 一次 worktree list，刻意不复用 status()
    // （后者要跑 4~5 个子进程）。返回
    // {isRepo, current, detached, worktreePath, branches:[{name,isCurrent,isRemote,
    //  upstream,worktreePath,inUse,inUseBySelf}], worktrees:[...]}。
    // inUse：该本地分支已被某个工作树 checkout（同一分支不能同时被两个工作树占用）。
    Q_INVOKABLE QFuture<QJsonObject> gitBranchesForUi() const;
    // 安全切分支。工作区有已跟踪文件改动且 stashFirst=false → {ok:false,reason:"dirty"}；
    // 目标分支被别的工作树占用 → {ok:false,reason:"branch_in_use"}。绝不 force。
    Q_INVOKABLE QFuture<QJsonObject> gitSwitchBranch(const QString& name, bool stashFirst);
    // fetch --all --prune：只更新 remote-tracking refs，工作区零改动
    Q_INVOKABLE QFuture<QJsonObject> gitFetchAll();
    // pull --ff-only：分叉时返回失败原因，绝不生成 merge commit / 进入冲突态
    Q_INVOKABLE QFuture<QJsonObject> gitPullCurrent();
    // 列工作树：{ok, worktrees:[{path,head,branch,detached,isCurrent,isMain}]}。
    // isMain = 登记表第一行（仓库根），前端据此算"合并回哪里"。
    Q_INVOKABLE QFuture<QJsonObject> gitListWorktrees() const;
    // 建工作树。baseRef/newBranch 留空 = 当前 HEAD / 后端生成 mvai/wt-<时间戳>。
    // 返回 {ok,path,branch,baseRef}；失败 {ok:false,reason,message}。绝不 force。
    Q_INVOKABLE QFuture<QJsonObject> gitCreateWorktree(const QString& baseRef, const QString& newBranch);
    // 移除工作树（从主工作树执行；不删分支）。force=false 时 git 自己拦未提交改动。
    Q_INVOKABLE QFuture<QJsonObject> gitRemoveWorktree(const QString& path, bool force);
    // 储藏当前更改 / 恢复最近一次储藏
    Q_INVOKABLE QFuture<bool> gitStashPush();
    Q_INVOKABLE QFuture<bool> gitStashPop();
    // 拣选指定提交到当前分支
    Q_INVOKABLE QFuture<bool> gitCherryPick(const QString& hash);
    // 把当前分支变基到指定分支
    Q_INVOKABLE QFuture<bool> gitRebase(const QString& branch);
    Q_INVOKABLE QFuture<bool> gitCheckout(const QString& branch);
    Q_INVOKABLE QFuture<bool> gitCreateBranch(const QString& name, bool checkout);
    // 删除本地分支（force=true 强制删除未合并分支）
    Q_INVOKABLE QFuture<bool> gitDeleteBranch(const QString& name, bool force);
    // 删除远程分支，name 形如 "origin/xxx"
    Q_INVOKABLE QFuture<bool> gitDeleteRemoteBranch(const QString& name);
    // 发布分支：git push --set-upstream origin <name>
    Q_INVOKABLE QFuture<bool> gitPublishBranch(const QString& name);
    // 在远端创建仓库（GitHub / Gitee / GitLab）。provider ∈ {"github","gitee","gitlab"}，
    // token 为该平台 PAT。返回 {ok:true, provider, fullName, webUrl, cloneUrl}
    // 或 {ok:false, reason, status, message}（reason 语义见 GitManager::createRemoteRepo）。
    // 走 QFuture 延迟应答：建库是一次网络往返，同步返回会把界面钉住。
    Q_INVOKABLE QFuture<QJsonObject> gitCreateRemoteRepo(const QString& provider, const QString& name,
                                                         bool isPrivate, const QString& token);
    // 初始化 git 仓库：git init + 默认 .gitignore + 初始 commit
    // name/email 用于设置仓库级别的 user config
    Q_INVOKABLE QFuture<bool> gitInit(const QString& name, const QString& email);
    // Clone a remote repository into a local directory — the third way of opening a
    // project (besides picking a folder and connecting to a remote host). targetDir is
    // the **full target path**: the caller derives it as <chosen parent>/<repo name>,
    // its parent must already exist and targetDir itself must not exist.
    // The future completes when the clone is really over (a large repo takes minutes;
    // QWebChannel's deferred response is exactly the progress wait we need). Read the
    // failure reason via gitLastError() and poll gitCloneProgress() while pending.
    Q_INVOKABLE QFuture<bool> gitClone(const QString& gitUrl, const QString& targetDir);
    // Last progress line of the running clone, e.g. "Receiving objects:  45% (1/3)".
    Q_INVOKABLE QString gitCloneProgress() const;
    // 读取仓库级 user.name / user.email
    Q_INVOKABLE QFuture<QJsonObject> gitGetConfig() const;
    // 设置仓库级 user.name / user.email
    Q_INVOKABLE QFuture<bool> gitSetConfig(const QString& name, const QString& email);
    // 读取 remote origin URL
    Q_INVOKABLE QFuture<QString> gitGetRemote() const;
    // 设置 remote origin URL（添加或更新）
    Q_INVOKABLE QFuture<bool> gitSetRemote(const QString& url);
    // 单文件 diff 信息：{original, modified, added, removed, staged, fileName, language}
    // 供前端在编辑器中展示变更视图
    Q_INVOKABLE QFuture<QJsonObject> getGitFileDiff(const QString& file) const;
    Q_INVOKABLE QString gitLastError() const;
    void setGitSource(QObject* source);

    // ── SSH 远程工程 bridge ──
    // 转发到 SshProjectManager（QObject*，同样走 invokeMethod，MarkdownRender 不
    // 静态依赖 MVAIChat）。配置的增删改查是本地小 JSON 读写，同步返回即可；连接、
    // 浏览目录、打开工程一律返回 QFuture —— 一次跨机房握手/认证要好几秒，同步版本
    // 会把整个界面钉住。QWebChannel 对 QFuture 是「延迟响应」：前端的 Promise 在
    // 工作线程真正做完后才 resolve，期间 GUI 线程只做派发。_sshSource 缺失时返回
    // 已完成的 future（未完成的 QFuture 会让前端 await 永远悬挂）。
    Q_INVOKABLE QJsonArray sshListProfiles() const;
    // 参数用 JSON 字符串而不是 QJsonObject：本文件里没有任何 invokable 以
    // QJsonObject 形参收过前端的对象，Qt6 移除了 QVariant 对 QJsonValue 的直接
    // 支撑，QWebChannel 到 QJsonObject 参数的转换路径在此未被验证过。传文本、在这
    // 里 parse 是零风险的等价做法（凭据也顺带不会进 C++ 侧之外的日志）。
    Q_INVOKABLE QJsonObject sshSaveProfile(const QString& profileJson);
    Q_INVOKABLE QJsonObject sshRemoveProfile(const QString& profileId);
    // 当前在线端点：{ "<profileId>": { connected, fsConnected, cmdConnected, ... } }
    Q_INVOKABLE QJsonObject sshConnections() const;
    // 连接一台主机（建 SFTP + exec 两条连接）。首次见到该主机、或主机密钥与已记录
    // 的不一致时，**在发出任何认证请求之前**失败并返回
    // { ok:false, kind:"hostKeyUnknown"|"hostKeyMismatch", needTrust:true,
    //   fingerprint, keyType }；前端弹框确认后调 sshTrustHostKey，再重试本方法。
    Q_INVOKABLE QFuture<QJsonObject> sshConnectHost(const QString& profileId);
    // 把用户刚核对过的指纹写进 known_hosts。只认"上一次握手实际收到的那把"，
    // 指纹对不上就失败 —— 不给"顺手信任任意主机密钥"留口子。
    Q_INVOKABLE QFuture<QJsonObject> sshTrustHostKey(const QString& profileId,
                                                     const QString& fingerprint);
    // 浏览远端目录（path 为空 = 服务器上的家目录）。{ ok, path, entries:[...] }
    Q_INVOKABLE QFuture<QJsonObject> sshListDir(const QString& profileId, const QString& path);
    // 打开远程工程：两条角色连接就绪 + 确认那是个目录 + 注册进工程表。
    // 成功返回 { ok, uri, projectDir, endpointKey }，前端随后刷新工程列表即可。
    Q_INVOKABLE QFuture<QJsonObject> sshOpenProject(const QString& profileId,
                                                    const QString& remotePath);
    // 按工程身份 URI（ssh://user@host:port/path）重开远程工程：会话列表里点一个
    // 远程分组走这条。URI 里没有 profileId，所以后端要先反查连接配置；配置已删除
    // 时明确报错，不会退化成"打开同名本地目录"。
    Q_INVOKABLE QFuture<QJsonObject> sshOpenProjectUri(const QString& uri);
    Q_INVOKABLE QFuture<QJsonObject> sshDisconnectHost(const QString& profileId);
    void setSshSource(QObject* source);
    void notifySshConnectionsUpdated();

    void notifyMessagesUpdated();
    void notifySubagentDisplaysUpdated();
    void notifyStreamingUpdate();
    /// 节流版流式通知：50ms 合并窗口内多次调用只发一次 streamingUpdate。
    /// 供 write 预览等高频路径使用，避免前端每次都做 5 项跨进程拉取。
    /// 窗口到期时若三段长度与上次已通知的完全一致（只有 keepalive / 重复的
    /// write 预览信号到达），这一次信号直接不发 —— 前端也就不必为一次没有
    /// 变化的拉取付跨进程往返。
    void notifyStreamingUpdateThrottled();
    void notifyPendingPromptUpdated();
    void notifyToolStatusUpdate();
    void notifyCompletion(const QString& reason = QStringLiteral("normal"));
    void notifyStreamError(const QString& message);
    /// 轻量提示（命令回显/后台事件）：前端弹 toast，不进聊天流、不进错误条、不落历史。
    /// 对齐 ZCode 的做法 —— 只有真正的流式错误才走 notifyStreamError。
    void notifyInfoNotice(const QString& message);
    void notifyQuestionsUpdated();
    void notifyOutsideDirConfirmUpdated();
    void notifyFileChangesUpdated();
    void notifyMemoryFileChanged(const QString& scope);
    void notifySkillListUpdated();
    void notifyMCPListUpdated();

    // ==== 多用户（UserManager 经 invokeMethod 转发，本库不依赖 MVAIChat 头文件）====
    void setUserSource(QObject* source);
    Q_INVOKABLE QJsonObject getUserState() const;   // {activeUser, users:[...], hasUsers, lastUser, autoUser}
    Q_INVOKABLE bool userVerify(const QString& name, const QString& password) const;
    Q_INVOKABLE void userSetAutoLogin(const QString& name, bool enabled);
    Q_INVOKABLE bool userCreate(const QString& name, const QString& password,
                                const QString& displayName) const;
    Q_INVOKABLE bool userChangePassword(const QString& name, const QString& oldPwd,
                                        const QString& newPwd) const;
    Q_INVOKABLE bool userDelete(const QString& name) const;
    Q_INVOKABLE QString userIssueAutoLoginToken(const QString& name) const;
    /// AIChatDialog 启动时设置：全局记忆等按用户数据根要读它
    void setActiveDataUser(const QString& user);
    /// 活跃用户的数据根（含未登录回落 AppDataLocation 后的**完整**路径）。
    ///
    /// 为什么不让本类自己推导：本类在 MarkdownRender.dll 里，既不链接 MVUtil（Configuration
    /// 所在）也不该复制一份解析规则 —— 一旦解析口径变更，本类的记忆编辑器会与 system prompt
    /// 注入落到不同文件，表现为"前端改了记忆但模型读不到"，且完全静默。
    /// 由 AIChatDialog 用 MVUserData::resolvedRoot() 推**已解析**的根，本类只存不算。
    void setMemoryDataRoot(const QString& root);
    /// 切换用户时调用：render 对象跨 webview 重建存活，用户域缓存不清会让
    /// 新用户的页面首帧拉到上一个用户的聊天列表/会话/配置/用量（点了列表才纠偏）。
    /// 调用时机须在旧会话全部 closeAll 之后、新会话创建之前。
    void clearUserScopedCaches();
    /// 前端登录/切换用户：issueAutoLoginToken 拿到 token 后调用，进程带参重启
    Q_INVOKABLE void requestSwitchUser(const QString& name, const QString& token);
    Q_INVOKABLE void requestLogout();

    // ==== 更新检查（UpdateChecker 经 invokeMethod 转发）====
    void setUpdateSource(QObject* source);
    Q_INVOKABLE void checkForUpdate();
    /// 下载并安装上一次检查到的更新（校验 sha256 → 静默跑安装器 → 重启）
    Q_INVOKABLE void downloadUpdate();
    void notifyUpdateCheckResult(const QJsonObject& result);
    void notifyUpdateDownloadProgress(qint64 received, qint64 total);
    void notifyUpdateDownloadFinished(bool ok, const QString& error);

private Q_SLOTS:
    void onFileChangesUpdated() { Q_EMIT fileChangesUpdated(); }
    // 撤销改成异步后，成败不在返回值里，只从信号回来。用 slot 转发（而不是
    // 信号直连信号）是必须的 —— 远程撤销在 worker 线程 emit，AutoConnection 会把
    // 这一跳排队回 GUI 线程，QWebChannel 才不会被别的线程碰到。
    void onUndoConflictDetected(const QString& filePath) { Q_EMIT undoConflictWarning(filePath); }
    void onSkillListUpdated() { Q_EMIT skillListUpdated(); }
    void onHookListUpdated() { Q_EMIT hookListUpdated(); }
    void onMCPListUpdated() { Q_EMIT mcpListUpdated(); }
    void onMCPServerStatusChanged(const QString& name, const QJsonObject& status) { Q_EMIT mcpServerStatusChanged(name, status); }
    void onMCPAuthUrlReceived(const QString& name, const QString& url, const QString& state) { Q_EMIT mcpAuthUrlReceived(name, url, state); }
    void onTaskListUpdated() { Q_EMIT taskListUpdated(); }
    void onBotListChanged() { Q_EMIT botListChanged(); }

Q_SIGNALS:
    void messagesUpdated();
    void subagentDisplaysUpdated();
    void dismissSubagentDisplayRequested(const QString& id);
    /// Streaming progress notification carrying the three accumulated lengths
    /// (content / thinking / toolInput), in UTF-16 code units -- the same unit as
    /// JS `string.length`, so the frontend can compare them against what it has
    /// already rendered and skip the reverse pull when nothing changed.
    /// `full` = the state was reset or rebound (session switch, stop, clear): the
    /// frontend must re-pull unconditionally and ignore the length comparison.
    void streamingUpdate(int contentLength, int thinkingLength, int toolInputLength, bool full);
    void pendingPromptUpdated();
    void toolInputDeltaUpdated();
    void toolStatusUpdate(const QString& runningTool);
    void runningChanged(bool running);
    /// 后端实时阶段变更（见 setStreamPhase 的字段说明）。前端据此逐句对应后端动作，
    /// 不再用本地「超过 N 秒没新内容」猜「正在等待重试」—— 那两件事此前是脱钩的。
    void streamPhaseChanged(const QJsonObject& phase);
    void compactionStateChanged(bool active);
    void screenCaptured(const QString& dataUrl);
    /// 热键注册失败（被其他程序占用 / 组合非法）：设置页据此提示，而不是静默失效
    void hotkeyRegistrationFailed(const QString& action, const QString& sequence);
    void themeChanged(const QString& theme);
    void completedUpdated(const QString& reason);
    void streamErrorOccurred(const QString& message);
    /// 轻量提示（对齐 ZCode 的 toast）：前端自动消失，不写入会话历史。
    void infoNoticeOccurred(const QString& message);
    void todosUpdated();
    void questionsUpdated();
    void outsideDirConfirmUpdated();
    // 关闭行为选择弹窗出现/消失（前端据此拉 getClosePrompt 显示或收起）
    void closePromptUpdated();
    // 前端对关闭行为弹窗的回答："exit" | "tray" | "cancel"（取消=不关闭、不记住）
    void closeActionAnswered(const QString& action, bool remember);
    void fileChangesUpdated();
    void memoryFileChanged(const QString& scope);
    void skillListUpdated();
    void skillInstallFailed(const QString& error);
    void startRecordingRequested();
    void stopRecordingRequested();
    void recordingChanged(bool active);
    void refineRecordedSkillRequested();
    void createRecordedSkillRequested(const QString& name, const QString& description,
                                      const QString& prompt, const QString& toolsCsv);
    void cancelRecordedSkillRequested();
    void recordDialogRequested(const QJsonObject& draft);
    void recordSkillRefined(const QJsonObject& refined);
    void recordSkillRefineFailed(const QString& error);
    void recordSkillCreated(bool ok, const QString& error);
    void hookListUpdated();
    void mcpListUpdated();
    void mcpOperationFailed(const QString& error);
    void mcpServerStatusChanged(const QString& name, const QJsonObject& status);
    void mcpAuthUrlReceived(const QString& name, const QString& url, const QString& state);
    void taskListUpdated();
    /// Bot 列表增删改（前端刷新 Bots 页/侧边栏徽标）
    void botListChanged();
    void undoConflictWarning(const QString& filePath);
    void insertCodeRequested(const QString& code);
    void rewindRequested(const QString& messageId, int fallbackIndex);
    void applyRewindFilesRequested();
    void applyRewindFilesWithForceRequested(bool force);
    void exportMarkdownRequested(int messageIndex);
    void exportCodeRequested(const QString& code, const QString& ext);
    void deleteMessageRequested(int messageIndex);
    void refreshMessageRequested(int messageIndex);
    void branchFromMessageRequested(int messageIndex);
    void sendMessageRequested(const QString& text, const QString& displaySegmentsJson);
    void genUiStateRequested(const QString& pageId, const QString& json);
    void stopMessageRequested();
    void cancelCurrentPendingRequested();
    void cancelAllPendingRequested();
    void sendPendingNowRequested(int index);
    void agentsRequested();
    void skillsRequested();
    void commandsRequested();
    void injectFileReferenceRequested(const QString& filePath);
    void executeCommandRequested(const QString& commandName);
    void configRequested(const QString& key);
    void setConfigRequested(const QString& key, const QString& value);
    void runCompileCommandRequested(const QString& command);
    void detectCompileEnvironmentsRequested();
    void compileEnvironmentsDetected(const QJsonArray& detected);
    void audioTranscribeRequested(const QString& base64Data, const QString& mimeType);
    void audioTranscribeResult(const QString& text);
    // Prompt optimize bridge
    void optimizePromptRequested(const QString& requestId, const QString& input);
    void cancelPromptOptimizeRequested();
    void promptOptimizeResult(const QString& requestId, const QString& optimizedPrompt);
    void promptOptimizeFailed(const QString& requestId, const QString& errorMessage);
    void attachedImagesReceived(const QString& jsonImages);
    void configChanged(const QString& key, const QString& value);
    // 异步搜索完成：query 用于前端丢弃过期结果（输入已变化时忽略）
    void searchResultsReady(const QString& query, const QString& resultJson);
    void directoryTreeRequested();
    void expandDirectoryRequested(const QString& path);
    void selectFileRequested(const QString& path);
    void directoryUpdated();
    void systemFontsRequested();
    void systemFontsUpdated();
    void tokenUsageUpdated();
    /// Goal 卡片状态变了（开始/澄清完成/轮次推进/暂停/完成/清除）
    void goalStateUpdated();
    void filePanelOpenChanged(bool open);
    void tokenUsageRequested();
    void usageStatisticsRequested();
    /// 前端点了某个模型的「联通测试」：requestId 与前端本次点击一一对应，
    /// 回调 testConnectionFinished(requestId, ok, errorText) 时原样带回，
    /// 否则连点两次时前端分不清哪条结果属于哪次点击。
    void testModelConnectionRequested(const QString& requestId,
                                      const QString& url,
                                      const QString& apiKey,
                                      const QString& model,
                                      const QString& apiType);
    /// Usage statistics recompute finished on the worker pool: the fresh snapshot has been
    /// written into _cachedUsageStatistics and the frontend should re-pull getUsageStatistics().
    void usageStatisticsUpdated();
    /// 联通测试完成：ok=false 时 errorText 带上原因（HTTP 状态码 / 网络错误 / 报文摘要），
    /// 前端直接显示在模型行上。
    void testConnectionFinished(const QString& requestId, bool ok, const QString& errorText);
    void currentProjectDirChanged(const QString& projectDir);
    // 当前对话文件切换（新建/加载/重命名后）→ 前端更新 runtimeStore.currentChatFilePath
    void currentChatChanged(const QString& filePath);

    // 多用户/更新检查桥接的用户可见信号（数据面见 public Q_SLOTS 的 Q_INVOKABLE 段）
    void switchUserRequested(const QString& name, const QString& token);
    void logoutRequested();
    void updateCheckResult(const QJsonObject& result);
    void updateDownloadProgress(qint64 received, qint64 total);
    void updateDownloadFinished(bool ok, const QString& error);

    // WeChat bridge signals
    void wechatStatusChanged(const QString& status);
    void wechatQRCode(const QString& dataUrl);
    void wechatLoginSucceeded(const QString& user);

    void chatListRequested();
    void newChatRequested();
    void newBotChatRequested();
    /// Carries the chosen bot id (empty = default bot) for the sidebar bot picker.
    void newBotChatWithIdRequested(const QString& botId);
    void openProjectRequested(const QString& projectDir);
    void loadChatRequested(const QString& filePath);
    void deleteChatRequested(const QString& filePath);
    void renameChatRequested(const QString& filePath, const QString& newName);
    void archiveChatRequested(const QString& filePath, bool archived);
    void deleteFolderChatsRequested(const QString& projectDir, const QString& projectUri);
    void renameFolderRequested(const QString& projectDir, const QString& newName,
                               const QString& projectUri);
    void exportChatsRequested();
    void importChatsRequested();
    void clearAllChatsRequested();
    void openDirectoryRequested(const QString& dirPath);
    void chatListUpdated();

    // File editor signals
    void openFileRequested(const QString& filePath);
    void saveFileRequested(const QString& filePath, const QString& content, const QString& encoding);
    void revealInExplorerRequested(const QString& filePath);
    void fileContentReady(const QString& filePath, const QString& content, const QString& language, const QString& encoding);
    void fileSaved(const QString& filePath);
    void fileError(const QString& filePath, const QString& error);

    // Terminal signals
    void terminalCreated(int terminalId, const QString& shell);
    void terminalOutput(int terminalId, const QString& data);
    void createTerminalRequested(const QString& shell);
    void writeTerminalRequested(int terminalId, const QString& data);
    void resizeTerminalRequested(int terminalId, int cols, int rows);
    void closeTerminalRequested(int terminalId);
    void tailBackgroundLogRequested(const QString& logPath, const QString& title);

    // Git signal — 写操作完成后推前端刷新
    void gitUpdated();

    // SSH signals — 端点连接状态变化（SshProjectManager::endpointLost 转发）。
    // 远程工程不会因为掉线而被摘掉：后端会在自己的工作线程上重连一次，前端只需要
    // 把该主机的工程标记成"待重连"，不要弹一个"项目已关闭"的假象。
    void sshConnectionsChanged();
    void sshEndpointLost(const QString& endpointKey);

    // 窗口激活请求（通知点击后切回前台）
    void focusWindowRequested();
    // 显示/隐藏窗口（全局热键触发：在前台则收起到托盘，否则唤起到前台）
    void toggleWindowRequested();
    // 外部浏览器打开 URL 请求
    void openUrlRequested(const QString& url);
    // Notification bubble request (empty targetChatFile = click only raises the window)
    void showNotificationRequested(const QString& title, const QString& body,
                                   const QString& targetChatFile);
    // 开发者工具请求
    void toggleDevToolsRequested();

    // 多工程 × 多会话转发信号（AIChatDialog 连接处理）
    void switchProjectRequested(const QString& id);
    void switchSessionRequested(const QString& id);
    void openProjectByDirRequested(const QString& dir);
    void createNewSessionRequested();
    void closeSessionRequested(const QString& id);
    void projectsChanged();
    void sessionsChanged();
    void activeProjectChanged(const QString& id);
    void activeSessionChanged(const QString& id);
    // 工程切换进度提示（前端据此显示进度条并禁用交互，避免切换期间误操作/界面卡死感）。
    void projectSwitchingStarted(const QString& projectId);
    void projectSwitchingFinished();

    /// 主动通知（定时任务完成 / Goal 完成 / bot reply_to=user）：前端通知中心累积展示。
    /// A non-empty targetChatFile means clicking this entry should open that conversation.
    void notificationRaised(const QString& title, const QString& body,
                            const QString& targetChatFile);

private:
    /// messageID → 当前历史下标；id 为空或找不到时退回 fallbackIndex（可能为 -1）
    int resolveMessageIndex(const QString& messageId, int fallbackIndex) const;

    /// The three streaming lengths {content, thinking, toolInput} that
    /// getStreamingState() slices from -- kept in one place so the notification
    /// path and the pull path can never disagree about what "already sent" means.
    QVariantList streamingLengths() const;

    const QJsonArray* _chatHistory{nullptr};
    const int* _messagesRevision{nullptr};   // ChatHistory::versionPtr()，未接线时 getMessagesRevision 返回 -1
    const bool* _tailOnlyGrowth{nullptr};    // ChatHistory::isTailOnlyGrowth()，未接线时前端始终全量拉取
    std::function<void()> _tailOnlyGrowthAck; // ChatHistory::ackTailOnlyGrowth 的转发回调
    std::function<QJsonArray(const QString&, int)> _chatSearchProvider; // 会话库全文检索（宿主注入）
    std::function<QVariantMap(quint64 id, int fromVersion)> _subagentHistoryProvider; // 子代理历史增量拉取
    std::function<QJsonObject()> _goalStateProvider;  // Goal 卡片状态（AIChatDialog 注入）
    int _subagentDisplaysRevision{0};        // setSubagentDisplays 每次更新递增，前端据此跳过未变化的全量拉取
    const QString* _aiAccumulated{nullptr};
    const QString* _aiThinking{nullptr};
    const QJsonArray* _pendingToolCalls{nullptr};
    QString _theme{QStringLiteral("dark")};
    QString _language{QStringLiteral("zh")};
    QJsonObject _config;
    QString _runningTool;
    QString _streamingAgent;
    QJsonObject _streamingPersona;   // 主代理拟人化：流式期间随机分配的人设 {name, avatar}
    QString _deltaCallId;
    QString _deltaToolName;
    QString _deltaInput;
    bool _isRunning{false};
    bool _compacting{false};
    // 右侧 Qt 文件树面板展开态（AIChatDialog 推入）。前端不再据它摆放待办面板，
    // 保留为原生文件树展开态的一般性上报（见 isFilePanelOpen 注释）
    bool _filePanelOpen{false};
    int _pendingPromptCount{0};
    // 排队消息编辑的数据 owner（AIChatDialog 注入，见 setPendingPromptEditProvider）
    std::function<QJsonObject()> _pendingPromptEditProvider;
    // 群成员工作台的数据 owner（AIChatDialog 注入，见 setGroupMemberActivityProvider）
    std::function<QJsonObject(const QString&, const QString&, const QString&, int)> _groupMemberActivityProvider;
    // 群成员活动汇总（概览页 + 群视图改动条）与改动条动作的转发目标（见上面两个 setter）
    std::function<QFuture<QJsonObject>(const QString&, const QString&)> _groupActivityProvider;
    std::function<void(const QString&, const QString&, const QString&, const QString&)> _groupFileChangeOpProvider;
    // 回退文件预览/恢复的异步转发目标（AIChatDialog 注入，见 setRewindPreviewProvider /
    // setRewindApplyProvider）。git 子进程全在会话层线程池里跑，QWebChannel 等 future 完成才应答。
    std::function<QFuture<QJsonObject>(const QString&, int)> _rewindPreviewProvider;
    std::function<QFuture<QJsonObject>(bool)> _rewindApplyProvider;
    // 队列列表/排序/删除/取出编辑的转发目标（见 setPendingPromptOps，未接线时各自空转）
    PendingPromptOps _pendingPromptOps;
    QJsonArray _subagentDisplays;
    // per-session 源：会话 closeAll/切换时对象即销毁。裸指针会在旧网页在途调用
    // （getTodos/getFileChanges）上变成悬空指针——invokeMethod 踩到被复用的内存，
    // 表现为 "No such method QObject::toJsonArray()" 一类的运行时警告。QPointer
    // 在对象析构时自动置空，这些 guard 随之短路，调用安全跳过。
    QPointer<QObject> _todoSource;
    // Question state
    QString _pendingQId;
    QString _pendingQText;
    QJsonArray _pendingQChoices;
    bool _pendingQAllowEmpty{false};
    QObject* _questionSource{nullptr};
    // 多弹窗统一管理的全量队列缓存（AIChatDialog 构建，前端 getPendingQuestions 拉取）
    QJsonArray _cachedPendingQuestions;
    QJsonArray _cachedPendingOutsideDirConfirms;

    // Outside dir confirm state
    QString _outsideDirConfirmId;
    QString _outsideDirConfirmTool;
    QString _outsideDirConfirmPath;
    QString _outsideDirConfirmOperation;
    bool _hasPendingOutsideDirConfirm{false};
    bool _autoAllowOutsideDir{false};
    QObject* _outsideDirSource{nullptr};
    // Close-action prompt state
    bool _closePromptPending{false};
    int _closePromptRunningCount{0};
    QPointer<QObject> _fileChangeTracker;
    QObject* _skillManager{nullptr};
    bool _macroRecording{false};   // 宏录制状态缓存（isRecordingActive 查询 + 变更信号源）
    QObject* _hookManager{nullptr};
    QObject* _mcpManager{nullptr};
    QObject* _taskManager{nullptr};
    QObject* _botManager{nullptr};
    QObject* _wechatSource{nullptr};
    QObject* _gitSource{nullptr};
    QObject* _sshSource{nullptr};
    QObject* _userSource{nullptr};
    QObject* _updateSource{nullptr};
    QString _activeDataUser;
    QString _memoryDataRoot;   // 由 setMemoryDataRoot 推入的活跃用户数据根（空 = 未推，回退自推导）
    std::function<BackgroundCommandManager*()> _bgManagerProvider;
public:
    QJsonArray _cachedAgents;
    QJsonArray _cachedSkills;
    QJsonArray _cachedCommands;
    QJsonObject _cachedConfig;
    QJsonArray _cachedDirectoryTree;
    QJsonObject _cachedSystemFonts;
    QJsonArray _cachedChatList;
    /// _cachedChatList 是否需要重新扫盘才可信（初值为真：启动后第一拉必须建缓存）
    bool _chatListStale{true};
    /// 启动后的首次后台重建是否已完成。chatListUpdated 只在快照变化时补发，空库首扫
    /// （空==空）不变化，前端在冷缓存窗口里等的通知永远不会来 —— 首扫完成后无条件
    /// 补发一次（含空结果，由宿主在重建收尾处判断），此后仍只按变化补发。
    bool _chatListInitialScanDone{false};
    /// 上一次发起后台重建的时刻，用于分钟级心跳兜底：宿主只在"它知道的"磁盘变化上
    /// 置脏位，还有别的写入方（导入、其它模块直接落盘、外部改动）万一漏了通知，
    /// 靠心跳自愈，而不是让历史列表永远停在旧数据上。
    QElapsedTimer _chatListScanClock;
    QString _chatDirectory;
    QString _currentChatFile;
    QJsonObject _cachedTokenUsage;
    QJsonObject _cachedUsageStatistics;
    QJsonArray _cachedProjects;
    QJsonArray _cachedSessions;
    QString _activeProjectId;
    QString _activeSessionId;
    QTimer* _streamNotifyTimer{nullptr};     // notifyStreamingUpdateThrottled 的 50ms 合并窗口
public:
    /// GUI-thread cost sampler for the Q_INVOKABLE endpoints (driven by MV_PROBE_INVOKE).
    /// `guiStall drift≈cpu` can only say the GUI thread was busy; this names the call that
    /// was burning it. Buffered, never flushed inline -- a file write here would extend the
    /// very stall being measured.
    void recordInvokeCost(const char* name, qint64 ms) const;
    /// 回复侧代价探针：`recordInvokeCost` 只量到 invokable 的函数体，而 QWebChannel
    /// 把返回值包成 JSON + 投给 WebEngine 的发送是在它**返回之后**、同一个 handleMessage
    /// 里做的。于是"函数 15ms、之后又卡 220ms"这种账从日志上根本对不上。
    /// 这里在函数体结束时排一个队列调用，等 handleMessage 整条返回后再记账 ——
    /// post 就是这个"返回后代价"。只在超过阈值时记录，避免热接口刷爆缓冲。
    void recordReplyCost(const char* name, qint64 ms) const;
    /// 前端性能探针落盘（输入卡顿诊断）：把探针行追加到 AppLocalData/perf_probe.log。
    /// 诊断专用，行内容全部由前端组装，C++ 只加时间戳；>2MB 自动截断。
    ///
    /// **必须是 public**：QWebChannel 的 QMetaObjectPublisher 只枚举 public 的
    /// slot/invokable，private 的直接跳过。放到 private 里 JS 侧就看不到这个方法，
    /// 表现为前端探针静默失效（模块装载成功、flush() 永远 early-return 而不报错）——
    /// 2026-09-28 全天日志只有 C++ 半边数据就是它造成的（探针现在会在 15s 探测不到
    /// perfLog 时往 JS 控制台写一行，Qt 侧转成 [JSEngine Error] 才把它抓出来）。
    Q_INVOKABLE void perfLog(const QString& line);
    /// 大 JSON 回复的体积探针（诊断用）：QWebChannel 把 invokable 的返回值序列化成 JSON
    /// 是在 GUI 线程做的（[GUI-stall] 栈：`QJsonDocument::toJson ← QJsonArray::insert ←
    /// QMetaObjectPublisher::handleMessage`，一次 449ms），树/列表这类深嵌套结构越深越大
    /// 越贵。这里只数节点数与最大深度、不真的序列化（那正是要测的成本），超过阈值且与
    /// 上次不同才落一行 perfLog。
    void logBigJsonReply(const QString& invokeName, const QJsonValue& value) const;
private:
    /// 真正落盘：缓冲满/30s 定时触发，把 GUI 线程上的文件 IO 降到最低
    void flushPerfLog();
    mutable QStringList _perfBuffer;         // perfLog 内存缓冲，30s/满 500 行才落盘
    QTimer* _perfFlushTimer{nullptr};
    QTimer* _guiHeartbeatTimer{nullptr};     // GUI 线程心跳：实际间隔漂移 = 主线程被占时长
    qint64 _lastHeartbeatMs{0};
    qint64 _lastHeartbeatBusyMs{-1};         // GetThreadTimes 累计值，用于计算 CPU 增量
private:
};
#endif
