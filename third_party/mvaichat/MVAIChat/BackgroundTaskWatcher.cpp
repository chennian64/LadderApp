#include "BackgroundTaskWatcher.h"

#include "AIChatDialog.h"
#include "AIChatHelper.h"
#include "AIChatManager.h"
#include "BackgroundCommandManager.h"
#include "ChatSession.h"
#include "FileToolEngine.h"
#include "GroupChatController.h"
#include "NotificationHub.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QStringList>

namespace {

constexpr int kPollIntervalMs = 5000;
// 通知里带多少输出：够模型判断成败与下一步，又不至于把上下文灌满（完整输出还能用
// __bg_status 再取一次）。
constexpr int kNotifyTailChars = 1500;
constexpr int kNotifyCommandChars = 200;
constexpr int kGroupSummaryChars = 240;
// 通知行数上限：后台任务的输出可能是一整屏构建日志，只取尾部。
constexpr int kNotifyTailLines = 20;

QString tailOf(const QString& text)
{
    QStringList lines = text.split(QLatin1Char('\n'));
    while (!lines.isEmpty() && lines.last().trimmed().isEmpty()) lines.removeLast();
    if (lines.size() > kNotifyTailLines)
        lines = lines.mid(lines.size() - kNotifyTailLines);
    QString out = lines.join(QLatin1Char('\n'));
    if (out.size() > kNotifyTailChars) out = out.right(kNotifyTailChars);
    return out;
}

QString exitText(const QJsonObject& task)
{
    const QJsonValue v = task.value(QStringLiteral("exitCode"));
    if (v.isNull() || v.isUndefined()) return QStringLiteral("unknown");
    return QString::number(v.toInt());
}

/// 写进发起会话历史的那条完成回执。它是 user 角色（模型必须读的一轮输入），开头固定标记
/// 防止被当成用户的指令；末尾明确"继续工作"，避免模型只复述通知。
QString buildNotificationText(const QJsonObject& task)
{
    const QString id = task.value(QStringLiteral("id")).toString();
    const QString cmd = task.value(QStringLiteral("command")).toString().simplified()
                            .left(kNotifyCommandChars);
    QString text = QStringLiteral("[后台任务完成]\n");
    text += QStringLiteral("ID: %1\n").arg(id);
    text += QStringLiteral("命令: %1\n").arg(cmd);
    text += QStringLiteral("退出码: %1\n").arg(exitText(task));
    const QString tail = tailOf(task.value(QStringLiteral("tail")).toString());
    if (!tail.trimmed().isEmpty())
        text += QStringLiteral("输出（尾部）:\n%1\n").arg(tail);
    text += QStringLiteral("需要完整输出可执行 bash: {\"command\": \"__bg_status %1\"}"
                           "（任务已被清理时该命令会报 not found）。\n").arg(id);
    text += QStringLiteral("请根据结果继续未完成的工作，不要只复述这条通知。");
    return text;
}

QString buildGroupSummary(const QJsonObject& task)
{
    const QString id = task.value(QStringLiteral("id")).toString();
    QString tail = task.value(QStringLiteral("tail")).toString().simplified();
    if (tail.isEmpty()) return QStringLiteral("%1（退出码 %2）").arg(id, exitText(task));
    if (tail.size() > kGroupSummaryChars) tail = tail.left(kGroupSummaryChars) + QStringLiteral("…");
    return QStringLiteral("%1（退出码 %2）：%3").arg(id, exitText(task), tail);
}

} // namespace

BackgroundTaskWatcher* BackgroundTaskWatcher::self()
{
    static BackgroundTaskWatcher* inst = new BackgroundTaskWatcher;
    return inst;
}

BackgroundTaskWatcher::BackgroundTaskWatcher(QObject* parent) : QObject(parent)
{
    _watcherStartMs = QDateTime::currentMSecsSinceEpoch();
    _timer.setInterval(kPollIntervalMs);
    connect(&_timer, &QTimer::timeout, this, &BackgroundTaskWatcher::onTick);
    _timer.start();
}

void BackgroundTaskWatcher::setPollIntervalMs(int ms)
{
    _timer.setInterval(qMax(50, ms));
}

void BackgroundTaskWatcher::watch(ChatSession* session)
{
    if (!session || session->id().isEmpty()) return;
    // 同 id 已有另一个活会话 = 撞号。id 计数已全局化（ChatSessionRegistry::nextSessionSeq），
    // 正常不该发生；这条告警留着兜底诊断 —— 真发生时后注册者会覆盖前者，完成通知就可能投错。
    const auto existing = _sessions.value(session->id());
    if (!existing.isNull() && existing.data() != session)
        qWarning() << "[BackgroundTaskWatcher] session id collision on" << session->id()
                   << "- new session replaces the registered one";
    _sessions.insert(session->id(), QPointer<ChatSession>(session));
}

void BackgroundTaskWatcher::forget(const QString& sessionId)
{
    _sessions.remove(sessionId);
    _fenced.remove(sessionId);
    _pending.remove(sessionId);
}

int BackgroundTaskWatcher::watchedCount() const
{
    int n = 0;
    for (auto it = _sessions.constBegin(); it != _sessions.constEnd(); ++it)
        if (!it.value().isNull()) ++n;
    return n;
}

void BackgroundTaskWatcher::pollNow()
{
    onTick();
}

int BackgroundTaskWatcher::cancelBranchTasks(const QString& sessionId, qint64 cutMsec)
{
    if (sessionId.isEmpty() || cutMsec <= 0) return 0;
    ChatSession* sess = _sessions.value(sessionId).data();
    FileToolEngine* fte = sess ? sess->fileToolEngine() : nullptr;
    BackgroundCommandManager* mgr = fte ? fte->backgroundManager() : nullptr;
    if (!mgr) return 0;

    int killed = 0;
    const QJsonArray tasks = mgr->tasksJson(false);
    for (const QJsonValue& v : tasks) {
        const QJsonObject task = v.toObject();
        const QString id = task.value(QStringLiteral("id")).toString();
        if (id.isEmpty()) continue;
        // 归属同 onTick：日志父目录名 = 发起它的会话 id
        if (QFileInfo(task.value(QStringLiteral("logPath")).toString()).dir().dirName() != sessionId)
            continue;
        // 边界之前启动的任务属于保留下来的历史，照常等它跑完、照常通知
        if (static_cast<qint64>(task.value(QStringLiteral("startMsec")).toDouble()) < cutMsec)
            continue;

        // 围栏：这条任务判给了被摘掉的分支，完成回执永远不再投递 —— 包括 commitRevert
        // 之后（那时边界时间已经作废，只有任务身份还认得出它）。已完成的也围，否则
        // 它在下一拍才被看到时还会走一次通知。
        _fenced[sessionId].insert(id);
        if (!task.value(QStringLiteral("running")).toBool(true)) continue;

        mgr->kill(id);
        // 先记账成「已处理」：kill 会补写完成 sentinel，下一拍它就是"第一次看到已完成"，
        // 不这样的话会按快任务规则再走一次通知。
        TaskState& st = _tasks[sessionId + QLatin1Char('/') + id];
        st.seen = true;
        st.running = false;
        st.notified = true;
        ++killed;
    }
    if (killed > 0)
        qInfo() << "[BackgroundTaskWatcher] cancelled" << killed
                << "background task(s) of the reverted branch in session" << sessionId;
    return killed;
}

void BackgroundTaskWatcher::onTick()
{
    // 会话被销毁：QPointer 失效即摘掉（后台任务随之失去归属，不再通知）。
    for (auto it = _sessions.begin(); it != _sessions.end();) {
        if (it.value().isNull()) {
            _pending.remove(it.key());
            it = _sessions.erase(it);
        } else {
            ++it;
        }
    }
    if (_sessions.isEmpty()) return;
    ++_ticks;

    // FileToolEngine 按工程共享（ProjectContainer 一份），同一拍里只扫一次。
    QSet<const FileToolEngine*> scanned;
    for (auto it = _sessions.constBegin(); it != _sessions.constEnd(); ++it) {
        ChatSession* sess = it.value().data();
        if (!sess) continue;
        FileToolEngine* fte = sess->fileToolEngine();
        if (!fte || scanned.contains(fte)) continue;
        scanned.insert(fte);
        BackgroundCommandManager* mgr = fte->backgroundManager();
        if (!mgr) continue;

        const int count = mgr->count();
        if (count == 0) {
            _engineCache[fte] = qMakePair(0, false);
            continue;
        }
        auto cacheIt = _engineCache.find(fte);
        const bool hadRunning = cacheIt != _engineCache.end() && cacheIt.value().second;
        // 上一拍没有任何任务在跑、条数也没变：完成是终态 ⇒ 状态不可能变，跳过读日志。
        // 每 6 拍（默认 30s）仍强制全扫一次，兜住"清掉一条已完成 + 新起一条"这种
        // 条数不变但内容全变的情况（漏掉就是一次本该发生的续跑）。
        const bool maySkip = cacheIt != _engineCache.end() && !hadRunning
            && cacheIt.value().first == count && (_ticks % 6) != 0;
        if (maySkip) continue;

        const QJsonArray tasks = mgr->tasksJson();
        bool anyRunning = false;
        for (const QJsonValue& v : tasks) {
            const QJsonObject task = v.toObject();
            const QString id = task.value(QStringLiteral("id")).toString();
            if (id.isEmpty()) continue;
            // 归属：日志父目录名 = 发起它的会话 id（见 ToolExecutionDispatcher 的 _bgSessionDir）
            const QString ownerId = QFileInfo(task.value(QStringLiteral("logPath")).toString())
                                        .dir().dirName();
            ChatSession* owner = _sessions.value(ownerId).data();
            if (!owner) continue;   // 不是本进程注册过的会话（历史残留 / 别的实例）
            const bool running = task.value(QStringLiteral("running")).toBool(true);
            anyRunning = anyRunning || running;

            const QString key = ownerId + QLatin1Char('/') + id;
            TaskState& st = _tasks[key];
            if (!st.seen) {
                st.seen = true;
                st.running = running;
                if (running) continue;
                // 第一次看到就已经结束：在 watcher 开始观察**之后**启动的（两拍之间跑完的
                // 快任务）照常通知；更早的是上次运行留下的日志，不补发。
                const qint64 started = static_cast<qint64>(
                    task.value(QStringLiteral("startMsec")).toDouble());
                st.notified = true;
                if (started >= _watcherStartMs) notifyOwner(owner, task);
                continue;
            }
            if (st.running && !running) {
                st.running = false;
                if (!st.notified) {
                    st.notified = true;   // 无论是否真的唤醒，都只处理一次
                    notifyOwner(owner, task);
                }
            }
        }
        _engineCache[fte] = qMakePair(count, anyRunning);
    }

    // 空闲唤醒（ZCode idle wake）：回合在完成回执入队之后结束了，下一拍把积压的
    // 回执投出去，让代理接着干。运行中的会话留给工具边界 flushPending。
    for (auto it = _sessions.constBegin(); it != _sessions.constEnd(); ++it) {
        ChatSession* sess = it.value().data();
        if (sess && !sess->isRunning() && !_pending.value(it.key()).isEmpty())
            flushPending(sess, /*startTurn=*/true);
    }
}

bool BackgroundTaskWatcher::notifyOwner(ChatSession* owner, const QJsonObject& task)
{
    if (!owner) return false;
    // 分支围栏（ZCode background-notifications.ts:31-43 的 stale-branch 丢弃点）：回退时被判给
    // 被摘掉的分支的任务，回执永远不投递。按**任务 id** 记而不是按时间边界比 —— 边界在
    // commitRevert 之后就作废了，而任务身份一直认得出（ZCode 用 branchGeneration 戳同一个意思）。
    const QString taskId = task.value(QStringLiteral("id")).toString();
    if (auto it = _fenced.find(owner->id()); it != _fenced.end() && it->contains(taskId)) {
        it->remove(taskId);
        qInfo() << "[BackgroundTaskWatcher] drop notification of reverted-branch task" << taskId;
        return false;
    }

    const QString text = buildNotificationText(task);
    const QString command = task.value(QStringLiteral("command")).toString().simplified()
                                .left(kNotifyCommandChars);
    const QString exitCode = exitText(task);
    // 用户侧通知：任务完成即进通知中心（应用在前台时托盘不弹，回看入口是「通知」）。
    // 与模型侧投递解耦 —— 会话正忙时模型侧入队，但用户现在就该知道任务跑完了。
    NotificationHub::self()->deliver(taskId, tr("Background task finished"),
                                     tr("%1 (exit %2)").arg(command, exitCode),
                                     owner->chatFile());
    // ZCode 语义：回合进行中不打断、也不丢，入队等下一个合法模型请求边界合流
    // （AIChatDialog::onAllToolCallsCompleted → flushPending），空闲则直接唤醒。
    if (owner->isRunning()) {
        _pending[owner->id()].append(PendingNotice{taskId, text, buildGroupSummary(task)});
        return true;
    }
    return deliverNotice(owner, text, buildGroupSummary(task), /*startTurn=*/true);
}

bool BackgroundTaskWatcher::deliverNotice(ChatSession* owner, const QString& text,
                                          const QString& groupSummary, bool startTurn)
{
    if (!owner || text.trimmed().isEmpty()) return false;
    const QString groupId = owner->groupId();
    if (!groupId.isEmpty()) {
        // 群成员（子 Bot 也是代理）：先把完整回执写进它的隐藏会话，再让群给它一个回合。
        // 直接起流不行 —— 群里发言必须挂在本轮的槽位上，否则回复没有落点。
        auto* cm = owner->chatManager();
        auto* history = cm ? cm->history() : nullptr;
        if (!history) return false;
        QJsonObject msg;
        msg[QStringLiteral("role")] = QStringLiteral("user");
        msg[QStringLiteral("content")] = text;
        msg[QStringLiteral("timestamp")] = AIChatHelper::chatTimestamp();
        history->append(msg);
        // 回合内的边界：成员继续跑，不另排群回合（否则会和本轮发言抢槽位）。
        if (!startTurn) return true;
        if (owner->botId().isEmpty()) return false;
        return GroupChatController::self()->memberBackgroundDone(groupId, owner->botId(), groupSummary);
    }
    if (AIChatDialog* host = owner->host())
        return host->notifyBackgroundTaskFinished(owner, text, startTurn);
    return false;
}

void BackgroundTaskWatcher::enqueueNotice(ChatSession* session, const QString& text,
                                          const QString& groupSummary)
{
    if (!session || text.trimmed().isEmpty()) return;
    if (session->isRunning()) {
        // 与 bash 回执同一队列：工具边界 flushPending(startTurn=false) / 空闲唤醒。
        _pending[session->id()].append(PendingNotice{QString(), text, groupSummary});
        return;
    }
    deliverNotice(session, text, groupSummary, /*startTurn=*/true);
}

void BackgroundTaskWatcher::flushPending(ChatSession* session, bool startTurn)
{
    if (!session) return;
    auto it = _pending.find(session->id());
    if (it == _pending.end() || it->isEmpty()) return;
    // 空闲唤醒的边界不成立（回合又跑起来了）：留着下一拍再投，别丢。
    if (startTurn && session->isRunning()) return;

    const QVector<PendingNotice> batch = it.value();
    _pending.erase(it);

    QStringList texts;
    QStringList summaries;
    for (const PendingNotice& n : batch) {
        // 入队之后又被回退摘掉的分支：与 notifyOwner 同一丢弃点。
        if (auto fit = _fenced.find(session->id()); fit != _fenced.end() && fit->contains(n.taskId)) {
            fit->remove(n.taskId);
            qInfo() << "[BackgroundTaskWatcher] drop queued notification of reverted-branch task"
                    << n.taskId;
            continue;
        }
        texts << n.text;
        summaries << n.groupSummary;
    }
    if (texts.isEmpty()) return;

    // 合并成一条 user 消息：连续多条 user 过不了角色交替校验（ZCode 也把同一批
    // task-notification 合成一个命令批次）。用户侧通知已在完成时逐条投递。
    deliverNotice(session, texts.join(QStringLiteral("\n\n")),
                  summaries.join(QStringLiteral("; ")), startTurn);
}
