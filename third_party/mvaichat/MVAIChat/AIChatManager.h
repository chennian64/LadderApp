#ifndef AICHATMANAGER_H
#define AICHATMANAGER_H

#include <QObject>
#include <QJsonArray>
#include <QJsonObject>
#include <QVector>
#include <QStringList>
#include <QSet>
#include <QThreadPool>
#include <QFuture>
#include "MVAIChat_global.h"
#include "ChatHistory.h"
#include "CompactionManager.h"
#include "CompactionPoint.h"
#include "FileSnapshotManager.h"
#include "GitCheckpointService.h"

class TokenOptimizer;
class TokenOptConfig;
class TokenUsageTracker;
class AIProvider;
class FileChangeTracker;
class MarkdownView;

/// 管理对话历史、压缩、rewind 的统一入口
/// 将原来分散在 AIChatDialog 中的这些职责集中管理
class MVAICHAT_EXPORT AIChatManager : public QObject
{
    Q_OBJECT
public:
    explicit AIChatManager(QObject *parent = nullptr);

    // ── 子组件访问 ──
    ChatHistory* history() const { return _history; }
    CompactionManager* compaction() const { return _compaction; }
    FileSnapshotManager* fileSnapshots() const { return _fileSnapshots; }

    // ── 依赖注入 ──
    void setTokenOptimizer(TokenOptimizer* opt) { _tokenOptimizer = opt; }
    void setTokenOptConfig(TokenOptConfig* cfg) { _config = cfg; }
    void setUsageTracker(TokenUsageTracker* tracker) { _usageTracker = tracker; }
    void setAIProvider(AIProvider* provider) { _provider = provider; }
    void setFileChangeTracker(FileChangeTracker* tracker);
    void setMarkdownView(MarkdownView* mv) { _mv = mv; }

    TokenOptimizer* tokenOptimizer() const { return _tokenOptimizer; }
    TokenOptConfig* config() const { return _config; }
    TokenUsageTracker* usageTracker() const { return _usageTracker; }
    AIProvider* aiProvider() const { return _provider; }
    FileChangeTracker* fileChangeTracker() const { return _fileChangeTracker; }
    MarkdownView* markdownView() const { return _mv; }

    // ── 便捷属性 ──
    void setSnapDirBase(const QString& dir);

    // ── 高层操作 ──

    /// 发送用户消息，返回构建好的消息 JSON
    QJsonObject sendMessage(const QString& text);

    /// 追加简单的 user 消息（自动构建完整消息对象）
    /// @param injected true 表示后端注入的非用户真实输入（retry/错误报告等），
    ///                 前端据此不作为轮次折叠边界，使其作为中间消息被折叠
    /// @param suppressDisplay true 表示前端完全不渲染该消息（后台/API 请求仍保留），
    ///                 如空响应/循环检测的自动重试纠正消息
    /// @param extra 额外字段，原样并入消息对象（如 goalRound：前端据此画轮次分隔线）
    void appendUserMessage(const QString& content, bool injected = false,
                           bool suppressDisplay = false,
                           const QJsonObject& extra = QJsonObject());

    /// 追加简单的 assistant 内容消息（自动添加 timestamp）
    void appendAssistantContent(const QString& content);

    /// 获取供 AI 请求使用的有效消息历史（含压缩处理）
    QJsonArray getEffectiveHistory();

    /// 回退到某条用户消息（非破坏性，对齐 ZCode session.revert）
    ///
    /// 目标消息**及其之后**从活动历史里摘掉（前端把内容回填输入框，等价「编辑这条重发」），
    /// 但整段不会凭空消失：它被并进 _revertedTail（随会话落盘），直到下一条用户消息
    /// 真正发出才提交这条分支、丢弃旧尾巴。与 ZCode 一样按 messageID 寻址 ——
    /// 数组下标在压缩/删消息后会错位，id 不会。
    ///
    /// @param messageId     目标消息的稳定 id（ChatHistory 写入时分配）
    /// @param fallbackIndex 旧前端/无 id 消息的下标兜底，<0 表示不可用
    /// @return false 表示没找到目标消息（历史已被改动）
    bool rewindToMessage(const QString& messageId, int fallbackIndex = -1);

    /// 恢复上一次回退边界之后的文件改动（独立动作，可由用户跳过）
    /// @return 撤销的文件数（远端工程为 0，结果异步回信号）
    int applyRewindFiles();

    // ── per-turn git checkpoint（ZCode createGitCheckpointRepo 的等价物） ──

    /// 当前工程能否用 git checkpoint（git 可用 + 工程在仓库内）。结果按工程路径缓存。
    bool gitCheckpointAvailable() const;

    /// 本轮开始前打基线快照（每个会话只打一次）。非 git 工程静默跳过。
    /// @param firstUserMessageId 首条用户消息 id，用来生成稳定的 checkpointId
    void ensureBaselineCheckpoint(const QString& firstUserMessageId);

    /// 一轮（含全部工具续流）结束后打快照。
    /// @param userMessageId 本轮起始的用户消息 id；同一 id 重复调用只打一次
    void checkpointTurnEnd(const QString& userMessageId);

    /// 回退的文件预览，按 safe / unsafe / ignored 分组（ZCode applyFileRewind preview 同构）。
    /// 同步兜底入口：git 路径不再现场跑 diff（会卡 GUI），只报 pending；老路径纯内存照旧。
    Q_INVOKABLE QJsonObject rewindFilesPreview(const QString& messageId, int fallbackIndex) const;

    /// 执行文件回退。force=true 表示冲突文件也一并恢复（ZCode force）
    /// @return {ok, restored, total, conflicts:[{path,reason}], error}
    Q_INVOKABLE QJsonObject applyRewindFilesEx(bool force);

    // ── 异步入口（前端 QWebChannel 直通，QWebChannel 等 future 完成才应答）──
    // git 子进程（临时快照/diff/冲突探测/restore）全部在 _ckptPool 单线程池里跑，
    // GUI 线程只做纯内存的状态选择与结果落账 —— 大仓回退不再卡主线程。
    /// 预览「回退到该消息」会动哪些文件。需要临时快照时先在池里拍（结果由本调用
    /// 收账进 _revertFromCheckpoint），随后 applyRewindFilesFuture 复用同一个快照。
    /// @return {available, pending:false, safe:[], unsafe:[], ignored:[], error?}
    QFuture<QJsonObject> rewindPreviewFuture(const QString& messageId, int fallbackIndex);

    /// 执行文件回退（git checkpoint 路径）。老路径（非 git）仍走 applyRewindFiles 同步兜底。
    /// @return {ok, restored, conflicts:[...], error?}
    QFuture<QJsonObject> applyRewindFilesFuture(bool force);

    /// 丢弃保留的回退尾巴（新用户消息发出 / 其它破坏性裁剪时调用）
    void commitRevert();

    /// 索引查找
    int indexOfMessage(const QString& messageId) const;

    /// 该下标能否作为回退目标（ZCode isRewindableUserPrompt 的等价物）：role==user 且不是
    /// 注入消息/隐藏提示。回退到 assistant 消息会把一轮从中间劈开，末尾留下悬空的工具结果。
    bool isRewindableTarget(int idx) const;

    /// 裁剪历史到指定消息索引（用于前端手动裁剪消息）
    /// 会清理压缩点、恢复文件快照、撤销文件更改
    void cropHistory(int messageIndex);

    /// 修剪末尾未配对的 user 消息（防止 API 400 错误）
    /// @return 是否修剪了消息
    bool trimUnbalancedHistory();

    /// 400 自愈回退：删除最后一个 AI 回复（最后一条 assistant 消息）及其后的所有消息；
    /// 若被删段落的最后一条是 user 消息（即上次请求以用户消息结尾），把它原样重新追加到末尾
    /// —— 等价于「删除最后一个 AI 回复与最后一条发给 AI 的消息，然后重新发送」。
    /// 工具轮（段落末尾是 tool 结果）不重发：由模型接着剩下的工具结果重新生成工具调用。
    /// 不触碰文件快照 / 工具改动记录（400 表示本轮请求未被接受，没有任何产出）。
    /// @return false 表示历史中已无 AI 回复（如首轮请求），无法回退
    bool rollbackLastAiExchange();

    /// 保存/加载整个对话状态
    QJsonObject saveChat() const;
    /// alreadyPrepared=true 表示历史已由 prepareLoadedChat() 在 worker 里归一过，
    /// 跳过主线程上的全量 canonicalize/标记扫描（切换长对话时实测 400ms）。
    void loadChat(const QJsonObject& obj, bool alreadyPrepared = false);
    /// 纯 JSON 预处理（canonicalize + 旧档摘要标记），不碰 QObject，可在任意线程跑。
    static QJsonObject prepareLoadedChat(QJsonObject obj);

    /// 完全重置
    void reset();

    /// 应用 startCompaction() 生成的摘要结果到压缩状态。
    /// @param summary 摘要文本
    /// @param recentMsgs 尾部消息数组
    /// @param oldTailIdx 旧的 tail 索引
    /// @param earlyEnd 早期消息结束位置
    void applySummaryResult(const QString& summary, const QJsonArray& recentMsgs,
                            int oldTailIdx, int earlyEnd);

    /// Plan→Build 模式切换：将 plan.md 内容注入为压缩态上下文，
    /// 保留完整历史但活跃上下文只含计划文档，类似 compact 效果
    void transitionToPlanBuild(const QString& planContent);

    /// Token 用量序列化/反序列化（封装避免重复）
    QJsonObject tokenUsageToJson() const;
    /// @param fallbackModel 旧档案无 by_model 时的回填模型（通常为 chat config.modelName），
    /// 保证旧对话换模型续聊后旧用量仍归属原模型
    void tokenUsageFromJson(const QJsonObject& obj, const QString& fallbackModel = QString());

    /// 追踪文件写入操作（从 tool result 调用）
    /// @param resolvedPath 调用方已解析的绝对路径，若为空则从 args 中提取
    /// @param wasCreated 文件是否为新建（回滚时需要删除）
    /// @param knownAdded/knownRemoved 工具结果头解析出的 +n/-m（-1 表示无统计），与消息内
    ///        "已编辑"摘要同源。同批对同一文件多次编辑时基线原文已被首次 track 取走，实算
    ///        diff 会拿空基线把整文件记成新增，故已知统计优先；无统计时传 -1 走实算。
    void trackFileWrite(const QString& toolName, const QJsonObject& args,
                        const QByteArray& originalContent,
                        const QString& resolvedPath = QString(),
                        bool wasCreated = false,
                        int knownAdded = -1, int knownRemoved = -1);

    // ── 摘要状态（供 requestSummary 流式使用） ──
    bool summaryInProgress() const { return _summaryInProgress; }
    void setSummaryInProgress(bool v) { _summaryInProgress = v; }
    QString previousSummary() const { return _compaction->previousSummary(); }

Q_SIGNALS:
    void historyChanged();

private:
    ChatHistory* _history;
    CompactionManager* _compaction;
    FileSnapshotManager* _fileSnapshots;

    TokenOptimizer* _tokenOptimizer{nullptr};
    TokenOptConfig* _config{nullptr};
    TokenUsageTracker* _usageTracker{nullptr};
    AIProvider* _provider{nullptr};
    FileChangeTracker* _fileChangeTracker{nullptr};
    MarkdownView* _mv{nullptr};

    bool _summaryInProgress{false};

    /// 非破坏性回退的「已回退尾巴」（ZCode session.revert 的等价物）：
    /// 回退时被摘掉的消息原文，按时间顺序保留；下一条用户消息发出（commitRevert）才丢弃。
    QJsonArray _revertedTail;
    QString _revertTargetId;
    /// 本次回退的文件边界（= 回退后历史长度）。applyRewindFiles 用它撤销其后的文件改动，
    /// 回退后下标已不存在于历史里，所以必须在这里记住，不能再按 id 反查。
    int _revertFileBoundary{-1};

    // ── git checkpoint 状态 ──
    // 与 ZCode 同构：baseline = 本轮之前的状态，_turnCheckpoints[i] = 第 i+1 轮结束时的状态。
    // 回退到第 N 轮就是 restore(from=最新, to = N==1 ? baseline : _turnCheckpoints[N-2])。
    // 非 git 工程时全部为空，文件回退退回 FileChangeTracker 老路径。
    GitCheckpoint _baselineCheckpoint;
    QVector<GitCheckpoint> _turnCheckpoints;
    QStringList _turnCheckpointMessageIds;   // 与 _turnCheckpoints 平行：该轮起始用户消息 id

    /// 本次回退暂存的 from/to（rewindToMessage 里算好，applyRewindFiles 时用；
    /// 回退后目标消息已不在历史里，不能再按 id 反查 —— 与 _revertFileBoundary 同理）
    GitCheckpoint _revertFromCheckpoint;
    GitCheckpoint _revertToCheckpoint;
    bool _revertFromIsTemp{false};           // from 是回退时现拍的临时快照（恢复完删 ref）
    bool _revertUsedGitCheckpoint{false};
    QString _revertToken;                    // 本次回退的令牌：异步任务回来后校验，防止
                                             // 连续回退/提交分支后旧任务把新状态写花
    bool _revertNeedsTempSnapshot{false};    // from 需要现拍（rewind 时没拍，preview 任务里拍）
    /// 预览给出的「git 管不到的」文件（.gitignore 排除且未跟踪）：恢复不了也不该丢掉
    /// 它们的 undo 记录，apply 成功后按这个清单把它们留在 FileChangeTracker 里
    QStringList _revertIgnoredPaths;

    mutable bool _ckptProbed{false};
    mutable bool _ckptUsable{false};
    mutable QString _ckptProbeWorkspace;     // 探测时的工程路径（换工程要重探）

    /// 快照在后台单线程里拍：git add -A 在大仓要几百毫秒，压在轮次收尾/发送的
    /// GUI 线程上就是一次可见卡顿。单线程保序 —— 基线一定先于各轮完成。
    QThreadPool _ckptPool;
    bool _baselineRequested{false};
    QSet<QString> _ckptPendingTurns;         // 已提交、还没回填的轮次（防空重复排队）
    /// 会话内容代次：reset()（新建对话/换档案）自增。在途的快照任务回来时按它校验，
    /// 否则上一段对话的基线会落到新对话上 —— 回退首条消息会拿别人的状态当目标态。
    quint64 _ckptEpoch{0};

    /// 当前会话工程目录（git checkpoint 的作用域）
    QString checkpointWorkspace() const;
    /// 工程路径变化时失效探测缓存
    bool ensureCheckpointUsable() const;
    /// 取「idx 这条消息之前」最近的快照：按消息 id 反查各轮快照的位置，
    /// 不用轮次下标 —— 删消息/压缩重建后下标会错位（ZCode 也是 messageID 寻址）。
    GitCheckpoint checkpointBeforeMessageIndex(int idx) const;
    /// 把已经不在历史里的轮次快照删掉（回退提交 / 裁剪消息后调用）
    void pruneCheckpointsNotInHistory();
    /// FileChangeTracker 老路径的预览对象（非 git 工程，以及 git 路径失败时的降级）
    QJsonObject trackerRewindPreview(int boundary) const;
    /// 文件回退成功后给模型留一条 system-reminder（对齐 ZCode rewind_notice）：
    /// 工作区已不是模型写过的样子，避免它按旧内容继续改。restoredPaths 为空时只报数量。
    void injectRewindNotice(const QStringList& restoredPaths, int restoredCount = -1);

};

#endif // AICHATMANAGER_H
