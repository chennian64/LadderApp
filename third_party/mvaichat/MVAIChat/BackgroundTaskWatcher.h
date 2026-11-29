#ifndef BACKGROUNDTASKWATCHER_H
#define BACKGROUNDTASKWATCHER_H

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QTimer>
#include <QVector>
#include "MVAIChat_global.h"

class ChatSession;
class FileToolEngine;

/// 后台任务完成通知（用户口径："发出的后台任务的代理，如果后台完成后需要通知对应的代理
/// 继续（子Bot也是代理）"；"如果代理正在执行中就不需要通知了"）。
///
/// 背景：bash 工具的 background 模式把命令 startDetached 出去，日志里写完成标记；模型只能
/// 自己 `__bg_status` 轮询。于是"启动后台任务 → 干别的 → 忘了轮询"会让整条工作流停在半路。
/// 这里补上**完成即唤醒发起它的那个代理**：
///   · 普通会话（主对话 / Bot 单聊 / 辅助对话）：把一条完成回执写进该会话历史，空闲就续跑
///     一轮（AIChatDialog::notifyBackgroundTaskFinished）；
///   · 群成员隐藏会话（子 Bot 也是代理）：交给 GroupChatController::memberBackgroundDone ——
///     房间留一条提示，群空闲时给该成员安排一个回合让它接着干；
///   · 代理正在执行（session->isRunning()）→ 入队，不打断在途请求；下一次合法模型请求边界
///     （工具结果落盘后）或回合结束空闲时补投（ZCode background-notifications 同语义）。
///     只有 shutdown / 回退摘掉的分支（_fenced）才丢弃。
///
/// 归属判定：FileToolEngine 是**按工程共享**的，后台任务却按会话分目录
/// （ToolExecutionDispatcher 注入 `_bgSessionDir = <tmp>/mvaichat-bg/<sessionId>`），所以
/// 日志文件的父目录名就是发起它的会话 id —— 用它把任务认回会话。
///
/// 检测靠轮询（5s）：完成状态只存在于日志 sentinel 里，BackgroundCommandManager 没有信号，
/// 且它是跨 DLL 导出的既有类（加信号等于改 ABI）。轮询成本做了两级收敛：经理没有任务时
/// 只看 count()，上一拍没有任何任务在跑且条数没变时直接跳过整个扫描（完成是终态，
/// 条数不变 ⇒ 状态不会变）。
class MVAICHAT_EXPORT BackgroundTaskWatcher : public QObject
{
    Q_OBJECT
public:
    static BackgroundTaskWatcher* self();

    /// 注册一个会话（AIChatDialog::createSessionComponents 调；按 id 幂等）。
    void watch(ChatSession* session);
    /// 取消注册（会话销毁时由 QPointer 自动失效，这里只给显式清理用）。
    void forget(const QString& sessionId);

    /// 已注册且仍存活的会话数（自检/调试用）。
    int watchedCount() const;

    /// 轮询间隔（毫秒）。默认 5000；自检可调小。
    void setPollIntervalMs(int ms);

    /// 立即扫一拍（自检用；正常由内部定时器驱动）。
    void pollNow();

    /// 投递该会话积压的完成回执。只在合法边界调用：回合内的工具结果落盘后
    /// （startTurn=false，只写历史，本轮下一次请求就能看到）或回合结束空闲时
    /// （startTurn=true，另起一轮）。同一批合并成一条 user 消息。
    void flushPending(ChatSession* session, bool startTurn);

    /// 非 bash 来源的后台完成（异步子代理 / 续聊）：与 bash 回执走同一条投递管线。
    /// 会话空闲立即写回执并续跑；回合进行中入队，等下一个合法请求边界或空闲补投。
    void enqueueNotice(ChatSession* session, const QString& text, const QString& groupSummary);

    /// 把本会话「回退边界之后启动」的后台任务判给被摘掉的分支：能停的停掉，停不掉的回执
    /// 也永远不再投递（ZCode cancelRemovedBranchBackgroundTasks + stale-branch fencing）。
    /// @param cutMsec 回退边界时刻（目标消息的时间戳），<=0 表示不设防
    /// @return 已发出终止请求的任务数（围栏条数可能更多：已完成的只围不杀）
    int cancelBranchTasks(const QString& sessionId, qint64 cutMsec);

private:
    explicit BackgroundTaskWatcher(QObject* parent = nullptr);
    Q_DISABLE_COPY(BackgroundTaskWatcher)

    struct TaskState {
        bool seen{false};       // 第一次看到这条任务（启动前就完成的老任务不通知）
        bool running{true};     // 上一拍是否在跑（running -> finished 的那一拍才通知）
        bool notified{false};   // 已处理过（通知过或按规则跳过）
    };

    struct PendingNotice {
        QString taskId;
        QString text;
        QString groupSummary;
    };

    void onTick();
    /// 一条后台任务的完成通知：空闲即投递，运行中入队。返回是否已受理（投递或入队）。
    bool notifyOwner(ChatSession* owner, const QJsonObject& task);
    /// 把已经拼好的回执写进会话历史并（startTurn 时）唤醒代理。
    bool deliverNotice(ChatSession* owner, const QString& text, const QString& groupSummary,
                       bool startTurn);

    QHash<QString, QPointer<ChatSession>> _sessions;   // sessionId -> 会话
    /// sessionId -> 回合进行中收到的完成回执，等下一个合法请求边界补投。
    QHash<QString, QVector<PendingNotice>> _pending;
    QHash<QString, TaskState> _tasks;                  // "sessionId/bgId" -> 状态
    /// 分支围栏：sessionId -> 被回退摘掉的任务 id。命中即丢弃完成回执（只丢一次，
    /// 丢弃时把它摘掉）。ZCode 用任务上的 branchGeneration 戳表达同一件事。
    QHash<QString, QSet<QString>> _fenced;
    /// 每个引擎上一拍的 (任务条数, 是否有在跑的任务)：两级收敛，没任务/无变化就不读日志。
    QHash<const FileToolEngine*, QPair<int, bool>> _engineCache;
    int _ticks{0};                 // 拍数：每 6 拍强制全扫一次，兜住"清掉一条又新起一条"
    /// watcher 开始观察的时刻：比它还早启动的后台任务（上次运行留下的日志）不补通知；
    /// 在它之后启动的、第一次看到就已结束的（快任务，两拍之间跑完）照常通知。
    qint64 _watcherStartMs{0};
    QTimer _timer;
};

#endif // BACKGROUNDTASKWATCHER_H
