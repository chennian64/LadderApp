#include "AIChatManager.h"
#include "CompactionPoint.h"
#include "FileChangeTracker.h"
#include "FileChangeEntry.h"
#include "MarkdownView.h"
#include "AIChatRender.h"
#include "TokenOptimizer.h"
#include "TokenOptConfig.h"
#include "TokenUsageTracker.h"
#include "AIProvider.h"
#include "MessageCanonical.h"
// diffLineCounts：变更记录与工具结果必须共用同一套增删行统计（见 FileToolEngine.h）
#include "FileToolEngine.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QCryptographicHash>
#include <QSet>
#include <QDateTime>
#include <QPromise>
#include <QtConcurrent/QtConcurrentRun>
#include <QSharedPointer>
#include <atomic>

AIChatManager::AIChatManager(QObject *parent)
    : QObject(parent)
    , _history(new ChatHistory(this))
    , _compaction(new CompactionManager(this))
    , _fileSnapshots(new FileSnapshotManager(this))
{
    // 单线程池：所有 git 子进程操作（快照/diff/restore/ref 删除）串行化 ——
    // 保序（基线先于轮次、preview 先于 apply）+ 大仓时 git add -A 不叠加 IO 风暴。
    _ckptPool.setMaxThreadCount(1);
    connect(_history, &ChatHistory::historyChanged,
            this, &AIChatManager::historyChanged);
    connect(_compaction, &CompactionManager::compactionChanged,
            this, [this]() { Q_EMIT historyChanged(); });
}

void AIChatManager::setFileChangeTracker(FileChangeTracker* tracker)
{
    _fileChangeTracker = tracker;
    if (tracker)
        tracker->setSnapshotManager(_fileSnapshots);
}

void AIChatManager::setSnapDirBase(const QString& dir)
{
    _fileSnapshots->setSnapDir(dir);
}

QJsonObject AIChatManager::sendMessage(const QString& text)
{
    // 新用户消息 = 提交上一条回退出来的分支：旧尾巴到此作废（ZCode 在追加消息时清 revert）。
    commitRevert();
    auto msg = ChatHistory::makeUserMsg(text);
    _history->append(msg);
    return msg;
}

void AIChatManager::appendUserMessage(const QString& content, bool injected, bool suppressDisplay,
                                      const QJsonObject& extra)
{
    commitRevert();
    auto msg = ChatHistory::makeUserMsg(content);
    if (injected)
        msg[QStringLiteral("injected")] = true;
    if (suppressDisplay)
        msg[QStringLiteral("suppressDisplay")] = true;
    for (auto it = extra.constBegin(); it != extra.constEnd(); ++it)
        msg[it.key()] = it.value();
    _history->append(msg);
}

void AIChatManager::appendAssistantContent(const QString& content)
{
    QJsonObject msg;
    msg[QStringLiteral("role")] = QStringLiteral("assistant");
    msg[QStringLiteral("content")] = content;
    msg[QStringLiteral("timestamp")] = QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    _history->append(msg);
}

QJsonArray AIChatManager::getEffectiveHistory()
{
    // _compactedHistory 格式：
    //   新格式（手动/自动压缩）= [summaryUser, tail...]
    //   旧格式（已移除的 /rewind 命令留下的档案）= [summaryUser, summaryAsst, tail...]
    // tail 在 compact() 时已从原 _history 中提取并保存，直接复用
    const QJsonArray& src = _compaction->compactedHistory().isEmpty()
        ? _history->messages()
        : _compaction->compactedHistory();
    // 模型切换/分叉注记（前端分隔线标记）：非对话内容，排除在有效消息之外
    QJsonArray out;
    for (const auto& m : src) {
        if (DisplayOnlyMarker::is(m.toObject()))
            continue;
        out.append(m);
    }
    return out;
}

int AIChatManager::indexOfMessage(const QString& messageId) const
{
    if (messageId.isEmpty()) return -1;
    const auto& msgs = _history->messages();
    for (int i = 0; i < msgs.size(); ++i) {
        if (msgs.at(i).toObject().value(QStringLiteral("id")).toString() == messageId)
            return i;
    }
    return -1;
}

bool AIChatManager::isRewindableTarget(int idx) const
{
    if (idx < 0 || idx >= _history->size()) return false;
    const QJsonObject m = _history->at(idx);
    return m.value(QStringLiteral("role")).toString() == QLatin1String("user")
        && !m.value(QStringLiteral("injected")).toBool()
        && !m.value(QStringLiteral("suppressDisplay")).toBool();
}

bool AIChatManager::rewindToMessage(const QString& messageId, int fallbackIndex)
{
    int idx = indexOfMessage(messageId);
    if (idx < 0) idx = fallbackIndex;          // 旧记录/没有 id 的消息：退回下标
    if (!isRewindableTarget(idx)) return false;

    // 非破坏性（ZCode session.revert）：先把要摘掉的这一段收进 _revertedTail。
    // 连续回退时后一次的回退点更早，新尾巴要接在旧尾巴**前面**，拼起来仍是原顺序。
    QJsonArray cut;
    for (int i = idx; i < _history->size(); ++i)
        cut.append(_history->messages().at(i));
    for (const auto& m : _revertedTail)
        cut.append(m);
    _revertedTail = cut;
    const QString targetId = _history->at(idx).value(QStringLiteral("id")).toString();
    _revertTargetId = targetId.isEmpty() ? messageId : targetId;
    _revertFileBoundary = idx;

    // ── git checkpoint 方案：回退 = 把工作区从「最新快照」恢复成「这条消息之前」──
    // 与 ZCode restoreBetweenCheckpoints({from, to}) 同一语义：先 diff 出这一段的文件清单，
    // 再整份恢复，所以同一文件跨多轮、删除、重命名都能回到确定状态。
    // 这里只做纯内存的 from/to 选择；临时快照/diff/restore 全部延后到
    // rewindPreviewFuture / applyRewindFilesFuture 的池任务里（GUI 线程零 git 子进程）。
    _revertUsedGitCheckpoint = false;
    // 上一次回退拍下的临时快照（用户没选「恢复文件」就又回退）：ref 保着整棵树，
    // 这里就地回收，否则每回退一次就往仓库里漏一份。
    if (_revertFromIsTemp && _revertFromCheckpoint.isValid()) {
        const GitCheckpoint stale = _revertFromCheckpoint;
        _ckptPool.start([stale]() { GitCheckpointService::removeRef(stale, nullptr); });
    }
    _revertFromCheckpoint = GitCheckpoint();
    _revertToCheckpoint = GitCheckpoint();
    _revertFromIsTemp = false;
    _revertNeedsTempSnapshot = false;
    _revertIgnoredPaths.clear();
    _revertToken = QString::number(QDateTime::currentMSecsSinceEpoch());
    if (ensureCheckpointUsable()) {
        const GitCheckpoint to = checkpointBeforeMessageIndex(idx);
        GitCheckpoint from = _turnCheckpoints.isEmpty() ? GitCheckpoint()
                                                        : _turnCheckpoints.last();
        // from 必须是「此刻工作区」的快照，否则这一段的改动既进不了 diff、也不会被
        // 算成冲突（probeConflicts 只查 diff 里的路径），恢复完就悄悄残留在工作区：
        //   · 最后一轮的快照还在池里排队 / 拍失败 → 最新一轮根本没有快照；
        //   · 上一次回退把那轮消息摘掉了 → last() 指向已不在历史里的轮次。
        // 这两种情况都现拍一个临时快照当 from（池任务里做，前端回退后马上来取预览）。
        int lastUserIdx = -1;
        for (int i = _history->size() - 1; i >= 0; --i) {
            const QJsonObject m = _history->at(i);
            if (m.value(QStringLiteral("role")).toString() != QLatin1String("user")) continue;
            if (m.value(QStringLiteral("injected")).toBool()) continue;
            if (m.value(QStringLiteral("suppressDisplay")).toBool()) continue;
            lastUserIdx = i;
            break;
        }
        const bool fromCoversNow = from.isValid()
            && !_turnCheckpointMessageIds.isEmpty()
            && lastUserIdx >= 0
            && indexOfMessage(_turnCheckpointMessageIds.last()) == lastUserIdx;
        // 回退的正是「还没收尾的最后一轮」时 from 与 to 相同，同样要现拍：
        // 否则 diff 为空，这一轮改过的文件不在清单里。
        if (to.isValid() && (!fromCoversNow || from.commitOid == to.commitOid)) {
            _revertNeedsTempSnapshot = true;
            from = GitCheckpoint();
        }
        if (to.isValid()) {
            _revertToCheckpoint = to;
            if (from.isValid()) _revertFromCheckpoint = from;
            _revertUsedGitCheckpoint = true;
        }
    }

    _history->truncateTo(idx);
    _compaction->cropToIndex(idx);

    Q_EMIT historyChanged();
    return true;
}

int AIChatManager::applyRewindFiles()
{
    if (!_fileChangeTracker || _revertFileBoundary < 0) return 0;
    const int n = _fileChangeTracker->undoAllAfterIndex(_revertFileBoundary);
    _revertFileBoundary = -1;                  // 一次回退只允许恢复一次
    return n;
}

// ────────────────────── per-turn git checkpoint ──────────────────────

QString AIChatManager::checkpointWorkspace() const
{
    if (!_fileChangeTracker) return QString();
    const QString dir = _fileChangeTracker->projectDir();
    return dir.isEmpty() ? QString() : QDir::cleanPath(dir);
}

bool AIChatManager::ensureCheckpointUsable() const
{
    const QString ws = checkpointWorkspace();
    // 远端工程（SFTP 的 /home/... 之类）在本机不是目录，git 方案不适用。
    if (ws.isEmpty() || !QFileInfo(ws).isDir()) {
        _ckptProbed = true;
        _ckptUsable = false;
        _ckptProbeWorkspace = ws;
        return false;
    }
    if (_ckptProbed && _ckptProbeWorkspace == ws) return _ckptUsable;

    _ckptProbeWorkspace = ws;
    _ckptProbed = true;
    QString err;
    _ckptUsable = GitCheckpointService::resolveWorkspace(ws, nullptr, &err);
    if (!_ckptUsable)
        qInfo() << "[GitCheckpoint] 不可用（回退走 FileChangeTracker 老路径）:" << ws << err;
    return _ckptUsable;
}

bool AIChatManager::gitCheckpointAvailable() const
{
    return ensureCheckpointUsable();
}

void AIChatManager::ensureBaselineCheckpoint(const QString& firstUserMessageId)
{
    if (_baselineCheckpoint.isValid() || _baselineRequested) return;
    // 已有轮次快照说明基线本该存在（只是旧档案没带上/被清过）：此时再建会把
    // 「第 1 轮之前」错记成「此刻」，轮次序号与快照就对不上了。
    if (!_turnCheckpoints.isEmpty()) return;
    if (!ensureCheckpointUsable()) return;
    _baselineRequested = true;

    const QString ws = checkpointWorkspace();
    const QString id = QStringLiteral("base_%1")
                           .arg(firstUserMessageId.isEmpty()
                                    ? QString::number(QDateTime::currentMSecsSinceEpoch())
                                    : firstUserMessageId);
    const quint64 epoch = _ckptEpoch;
    QPointer<AIChatManager> self(this);
    _ckptPool.start([self, ws, id, epoch]() {
        GitCheckpoint ck;
        QString err;
        const bool ok = GitCheckpointService::create(ws, id, &ck, &err);
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, ok, ck, err, epoch]() {
            if (!self) return;
            // 期间已新建对话/换档案：这份基线属于上一段内容，挂上去会让新对话的
            // 「回退到第一条消息」恢复成别人的状态。ref 也就没人接手了，就地回收。
            if (self->_ckptEpoch != epoch) {
                if (ok)
                    self->_ckptPool.start([ck]() { GitCheckpointService::removeRef(ck, nullptr); });
                return;
            }
            if (!ok) {
                qWarning() << "[GitCheckpoint] 基线快照失败:" << err;
                return;
            }
            self->_baselineCheckpoint = ck;
        }, Qt::QueuedConnection);
    });
}

void AIChatManager::checkpointTurnEnd(const QString& userMessageId)
{
    if (!ensureCheckpointUsable()) return;

    // 调用点（整轮收尾）手上没有消息 id，从历史里反查最后一条真实用户输入。
    QString mid = userMessageId;
    if (mid.isEmpty()) {
        for (int i = _history->size() - 1; i >= 0; --i) {
            const QJsonObject m = _history->at(i);
            if (m.value(QStringLiteral("role")).toString() != QLatin1String("user")) continue;
            if (m.value(QStringLiteral("injected")).toBool()) continue;
            if (m.value(QStringLiteral("suppressDisplay")).toBool()) continue;
            mid = m.value(QStringLiteral("id")).toString();
            break;
        }
    }
    if (mid.isEmpty()) return;

    if (!_baselineCheckpoint.isValid() && !_baselineRequested) ensureBaselineCheckpoint(mid);
    if (_turnCheckpointMessageIds.contains(mid) || _ckptPendingTurns.contains(mid)) return;
    _ckptPendingTurns.insert(mid);

    const QString ws = checkpointWorkspace();
    const QString id = QStringLiteral("turn_%1").arg(mid);
    const quint64 epoch = _ckptEpoch;
    QPointer<AIChatManager> self(this);
    _ckptPool.start([self, ws, id, mid, epoch]() {
        GitCheckpoint ck;
        QString err;
        const bool ok = GitCheckpointService::create(ws, id, &ck, &err);
        if (!self) return;
        QMetaObject::invokeMethod(self, [self, ok, ck, err, mid, epoch]() {
            if (!self) return;
            self->_ckptPendingTurns.remove(mid);
            if (self->_ckptEpoch != epoch) {
                if (ok)
                    self->_ckptPool.start([ck]() { GitCheckpointService::removeRef(ck, nullptr); });
                return;
            }
            if (!ok) {
                qWarning() << "[GitCheckpoint] 轮次快照失败:" << mid << err;
                return;
            }
            self->_turnCheckpoints.append(ck);
            self->_turnCheckpointMessageIds.append(mid);
        }, Qt::QueuedConnection);
    });
}

GitCheckpoint AIChatManager::checkpointBeforeMessageIndex(int idx) const
{
    // 按消息 id 反查每个轮末快照的位置：最后一个位置 < idx 的就是目标态。
    // 不用轮次序号 —— 删消息/压缩重建后序号与快照的对应关系会错位。
    int best = -1;
    int bestPos = -1;
    for (int i = 0; i < _turnCheckpointMessageIds.size() && i < _turnCheckpoints.size(); ++i) {
        const int pos = indexOfMessage(_turnCheckpointMessageIds.at(i));
        if (pos < 0 || pos >= idx) continue;      // 该轮已被删掉 / 就在待回退段内
        if (pos > bestPos) { bestPos = pos; best = i; }
    }
    if (best >= 0) return _turnCheckpoints.at(best);
    return _baselineCheckpoint;
}

void AIChatManager::pruneCheckpointsNotInHistory()
{
    QVector<GitCheckpoint> dead;
    for (int i = _turnCheckpoints.size() - 1; i >= 0; --i) {
        if (i < _turnCheckpointMessageIds.size()
            && indexOfMessage(_turnCheckpointMessageIds.at(i)) >= 0) {
            continue;                              // 这一轮还在历史里，快照继续有效
        }
        const GitCheckpoint c = _turnCheckpoints.takeAt(i);
        if (i < _turnCheckpointMessageIds.size()) _turnCheckpointMessageIds.removeAt(i);
        dead.append(c);
    }

    // git update-ref -d 是子进程调用，且本函数在发消息/裁剪等主流程上 —— 批量丢进
    // 单线程池，主线程零等待（ref 删除无 UI 反馈，无需回执）。
    if (dead.isEmpty()) return;
    _ckptPool.start([dead]() {
        for (const auto& c : dead) {
            QString err;
            if (!GitCheckpointService::removeRef(c, &err))
                qWarning() << "[GitCheckpoint] 删除 ref 失败:" << c.refName << err;
        }
    });
}

QJsonObject AIChatManager::rewindFilesPreview(const QString& messageId, int fallbackIndex) const
{
    // 同步兜底入口（AIChatRender::listFileChangesForRewind 的老协议）。前端主流程
    // 已走 rewindPreviewFuture（异步），这里 git 路径不再现场跑 diff —— 那要拉起
    // 多个 git 子进程，压在 GUI 线程上就是一次可见卡顿；只报 pending 让调用方等待。
    QJsonObject out;
    out[QStringLiteral("available")] = false;
    out[QStringLiteral("safe")] = QJsonArray();
    out[QStringLiteral("unsafe")] = QJsonArray();
    out[QStringLiteral("ignored")] = QJsonArray();

    // 历史已截断（前端先 rewind 再取预览），不能按下标反查；边界由 rewindToMessage 存好。
    Q_UNUSED(fallbackIndex);
    if (_revertFileBoundary < 0) return out;
    if (!messageId.isEmpty() && !_revertTargetId.isEmpty() && messageId != _revertTargetId)
        return out;
    const int idx = _revertFileBoundary;

    QJsonArray safe, unsafe, ignored;
    if (_revertUsedGitCheckpoint) {
        out[QStringLiteral("available")] = true;
        out[QStringLiteral("pending")] = true;   // 真正的分组由 rewindPreviewFuture 交付
        out[QStringLiteral("safe")] = safe;
        out[QStringLiteral("unsafe")] = unsafe;
        out[QStringLiteral("ignored")] = ignored;
        return out;
    }

    // 非 git 工程 / 快照缺失：退回改动记录（老行为），全部当 safe —— 纯内存，直接算
    QSet<QString> changed;
    auto norm = [](const QString& p) {
        const QString c = QDir::cleanPath(p);
#ifdef Q_OS_WIN
        return c.toLower();
#else
        return c;
#endif
    };
    if (_fileChangeTracker) {
        const QJsonArray list = _fileChangeTracker->listFilesForRewind(idx);
        for (const auto& v : list) {
            QJsonObject f;
            f[QStringLiteral("path")] = v.toString();
            f[QStringLiteral("kind")] = QStringLiteral("modified");
            safe.append(f);
            changed.insert(norm(v.toString()));
        }
    }

    out[QStringLiteral("safe")] = safe;
    out[QStringLiteral("unsafe")] = unsafe;
    out[QStringLiteral("ignored")] = ignored;
    return out;
}

QFuture<QJsonObject> AIChatManager::rewindPreviewFuture(const QString& messageId, int fallbackIndex)
{
    QJsonObject empty;
    empty[QStringLiteral("available")] = false;
    empty[QStringLiteral("safe")] = QJsonArray();
    empty[QStringLiteral("unsafe")] = QJsonArray();
    empty[QStringLiteral("ignored")] = QJsonArray();

    // 回退状态（from/to/边界）由 rewindToMessage 存好 —— 那时目标消息还在历史里。
    // 这里**不能**再用下标反查：前端先 rewind 再取预览，历史已截断，原下标语义已变；
    // messageId 只用来校验「预览的正是刚回退的那条」。
    Q_UNUSED(fallbackIndex);
    if (_revertFileBoundary < 0)
        return QtFuture::makeReadyValueFuture(empty);
    if (!messageId.isEmpty() && !_revertTargetId.isEmpty() && messageId != _revertTargetId)
        return QtFuture::makeReadyValueFuture(empty);
    const int idx = _revertFileBoundary;

    // 非 git 路径：纯内存组装（GUI 线程微秒级，无需进池）
    if (!_revertUsedGitCheckpoint)
        return QtFuture::makeReadyValueFuture(trackerRewindPreview(idx));

    // git 路径：值拷贝进池任务（不引用任何成员），需要时先拍临时快照，再 diff + 冲突探测
    const GitCheckpoint to = _revertToCheckpoint;
    const GitCheckpoint from = _revertFromCheckpoint;
    const bool needTemp = _revertNeedsTempSnapshot;
    const QString token = _revertToken;
    const QString ws = checkpointWorkspace();
    // 工具写过的文件（纯内存读，在 GUI 侧取好带进池）：git diff 看不到被 .gitignore
    // 排除的那些 —— 它们不在任何快照里，回退既恢复不了也删不掉，界面单独列一组；
    // 且 apply 成功后要保住它们的 undo 记录，否则「没恢复它」与「它不可再撤销」
    // 会同时发生。
    QStringList touched;
    if (_fileChangeTracker) {
        const QJsonArray list = _fileChangeTracker->listFilesForRewind(idx);
        for (const auto& v : list) touched.append(v.toString());
    }

    const auto promise = QSharedPointer<QPromise<QJsonObject>>::create();
    auto future = promise->future();
    promise->start();
    _ckptPool.start([promise, to, from, needTemp, token, ws, touched]() {
        GitCheckpoint f = from;
        QString err;
        QJsonObject out;
        out[QStringLiteral("available")] = false;
        out[QStringLiteral("safe")] = QJsonArray();
        out[QStringLiteral("unsafe")] = QJsonArray();
        out[QStringLiteral("ignored")] = QJsonArray();

        if (needTemp) {
            const QString id = QStringLiteral("rewind_%1")
                                   .arg(QDateTime::currentMSecsSinceEpoch());
            if (!GitCheckpointService::create(ws, id, &f, &err)) {
                qWarning() << "[GitCheckpoint] 临时快照失败:" << err;
                out[QStringLiteral("error")] = err;
                promise->addResult(out);
                promise->finish();
                return;
            }
            out[QStringLiteral("tempFrom")] = f.toJson();   // GUI 侧收账进 _revertFromCheckpoint
        }

        QVector<GitCheckpointFile> files;
        if (!GitCheckpointService::diff(f, to, &files, &err)) {
            out[QStringLiteral("error")] = err;
            promise->addResult(out);
            promise->finish();
            return;
        }

        QVector<GitCheckpointConflict> conflicts;
        if (!GitCheckpointService::probeConflicts(f, files, &conflicts, &err))
            qWarning() << "[GitCheckpoint] 冲突探测失败:" << err;

        QJsonArray safe, unsafe, ignored;
        QSet<QString> changed, unsafeKeys;
        auto norm = [](const QString& p) {
            const QString c = QDir::cleanPath(p);
#ifdef Q_OS_WIN
            return c.toLower();
#else
            return c;
#endif
        };
        for (const auto& c : conflicts) {
            unsafeKeys.insert(norm(c.path));
            unsafe.append(c.toJson());
        }
        for (const auto& fl : files) {
            changed.insert(norm(fl.path));
            if (unsafeKeys.contains(norm(fl.path))) continue;
            safe.append(fl.toJson());
        }
        // 版本控制管不到的那批（.gitignore 排除、未被跟踪）：git 路径永远恢复不到
        QStringList untracked;
        for (const QString& p : touched)
            if (!changed.contains(norm(p))) untracked.append(p);
        if (!untracked.isEmpty()) {
            QString ignoreErr;
            const QStringList ignoredAbs =
                GitCheckpointService::ignoredPaths(to, untracked, &ignoreErr);
            for (const QString& p : ignoredAbs) ignored.append(p);
            if (!ignoreErr.isEmpty())
                qWarning() << "[GitCheckpoint] check-ignore 失败:" << ignoreErr;
        }

        out[QStringLiteral("available")] = true;
        out[QStringLiteral("safe")] = safe;
        out[QStringLiteral("unsafe")] = unsafe;
        out[QStringLiteral("ignored")] = ignored;
        promise->addResult(out);
        promise->finish();
    });

    // GUI 侧收账：临时快照写回成员（apply 复用），token 校验防过期任务写花状态。
    // 前端等的是 then 链的 future —— 应答到达时收账已完成，apply 的 from 必然就绪。
    return future.then(this, [this, token](const QJsonObject& res) {
        const GitCheckpoint tempFrom = GitCheckpoint::fromJson(
            res.value(QStringLiteral("tempFrom")).toObject());
        // 没人接手这份临时快照（期间又回退/已提交分支，或预览本身失败）：就地回收 ——
        // 池任务里 ref 已经建好，不删就一直保着整棵树。
        const bool adopt = _revertToken == token
            && res.value(QStringLiteral("available")).toBool()
            && tempFrom.isValid();
        if (adopt) {
            _revertFromCheckpoint = tempFrom;
            _revertFromIsTemp = true;
        } else if (tempFrom.isValid()) {
            _ckptPool.start([tempFrom]() { GitCheckpointService::removeRef(tempFrom, nullptr); });
        }
        _revertNeedsTempSnapshot = false;
        // git 路径跑不动（临时快照/diff 失败）：降级到改动记录，否则前端拿到的是空
        // 列表 —— 连「恢复文件」弹窗都不会出现，而 FileChangeTracker 明明还能撤。
        if (!adopt && _revertToken == token && _revertFileBoundary >= 0
            && !res.value(QStringLiteral("available")).toBool()) {
            _revertUsedGitCheckpoint = false;
            _revertIgnoredPaths.clear();
            return trackerRewindPreview(_revertFileBoundary);
        }
        _revertIgnoredPaths.clear();
        for (const auto& v : res.value(QStringLiteral("ignored")).toArray())
            _revertIgnoredPaths.append(v.toString());
        return res;
    });
}

QJsonObject AIChatManager::trackerRewindPreview(int boundary) const
{
    QJsonObject out;
    out[QStringLiteral("available")] = false;
    out[QStringLiteral("safe")] = QJsonArray();
    out[QStringLiteral("unsafe")] = QJsonArray();
    out[QStringLiteral("ignored")] = QJsonArray();
    if (!_fileChangeTracker || boundary < 0) return out;

    QJsonArray safe;
    const QJsonArray list = _fileChangeTracker->listFilesForRewind(boundary);
    for (const auto& v : list) {
        QJsonObject f;
        f[QStringLiteral("path")] = v.toString();
        f[QStringLiteral("kind")] = QStringLiteral("modified");
        safe.append(f);
    }
    out[QStringLiteral("available")] = !safe.isEmpty();
    out[QStringLiteral("safe")] = safe;
    return out;
}

QFuture<QJsonObject> AIChatManager::applyRewindFilesFuture(bool force)
{
    // 非 git 路径：FileChangeTracker 只能在 GUI 线程碰（它是本线程对象），同步兜底 ——
    // 这是既有行为，且非 git 工程本来就是降级场景。
    if (!_revertUsedGitCheckpoint)
        return QtFuture::makeReadyValueFuture(applyRewindFilesEx(force));

    // from 未就绪（临时快照还没拍完/失败）：不能 restore，如实报错
    if (!_revertFromCheckpoint.isValid()) {
        QJsonObject out;
        out[QStringLiteral("ok")] = false;
        out[QStringLiteral("restored")] = 0;
        out[QStringLiteral("conflicts")] = QJsonArray();
        out[QStringLiteral("error")] = QStringLiteral("rewind snapshot is not ready");
        return QtFuture::makeReadyValueFuture(out);
    }

    const GitCheckpoint from = _revertFromCheckpoint;
    const GitCheckpoint to = _revertToCheckpoint;
    const bool fromIsTemp = _revertFromIsTemp;
    const int boundary = _revertFileBoundary;

    const auto promise = QSharedPointer<QPromise<QJsonObject>>::create();
    auto future = promise->future();
    promise->start();
    _ckptPool.start([promise, from, to, force]() {
        QStringList restored;
        QVector<GitCheckpointConflict> conflicts;
        QString err;
        const bool ok = GitCheckpointService::restore(from, to, force,
                                                      &restored, &conflicts, &err);
        QJsonObject out;
        out[QStringLiteral("ok")] = ok;
        out[QStringLiteral("restored")] = restored.size();
        QJsonArray pa;
        for (const QString& p : restored) pa.append(p);
        out[QStringLiteral("paths")] = pa;
        QJsonArray ca;
        for (const auto& c : conflicts) ca.append(c.toJson());
        out[QStringLiteral("conflicts")] = ca;
        if (!ok) out[QStringLiteral("error")] = err;
        promise->addResult(out);
        promise->finish();
    });

    // GUI 侧收账（前端应答在收账完成后才送达）：
    //  · 成功 → 摘掉改动记录里同一段的条目（不能走 undoAllAfterIndex —— 那会按
    //    per-file 快照把盘再写一遍，restore 已经整体对齐过树了）；
    //  · from 是临时快照 → ref 用完即弃（失败也删：restore 失败通常是 repo 级问题，
    //    留着只会让下一次 apply 撞同一个坑；前端可重新回退再试）；
    //  · 复位本次回退的 git 状态。
    // 失败**不**复位：用户可能紧接着点「连冲突一起恢复」，必须复用同一份 from/to，
    // 否则会退化成 FileChangeTracker 的空操作（ok=true, restored=0）—— 看着弹窗关闭、
    // 文件其实一个没动。restore 内部已按 journal 把已写路径补偿回操作前，不留半回退。
    return future.then(this, [this, fromIsTemp, boundary](const QJsonObject& res) {
        if (!res.value(QStringLiteral("ok")).toBool())
            return res;
        QStringList restoredPaths;
        for (const auto& v : res.value(QStringLiteral("paths")).toArray())
            restoredPaths.append(v.toString());
        injectRewindNotice(restoredPaths, res.value(QStringLiteral("restored")).toInt());
        if (_fileChangeTracker && boundary >= 0) {
            // 没恢复到的文件要留住 undo 记录：被 .gitignore 排除的（ignored）与本次
            // 因冲突跳过的（conflicts）。否则「文件没回去」和「它不可再撤销」同时发生。
            QStringList keep = _revertIgnoredPaths;
            for (const auto& v : res.value(QStringLiteral("conflicts")).toArray())
                keep.append(v.toObject().value(QStringLiteral("path")).toString());
            _fileChangeTracker->dropEntriesAfterIndex(boundary, keep);
        }
        if (fromIsTemp) {
            const GitCheckpoint tmp = _revertFromCheckpoint;
            if (tmp.isValid())
                _ckptPool.start([tmp]() { GitCheckpointService::removeRef(tmp, nullptr); });
        }
        _revertUsedGitCheckpoint = false;
        _revertFromCheckpoint = GitCheckpoint();
        _revertToCheckpoint = GitCheckpoint();
        _revertFromIsTemp = false;
        _revertNeedsTempSnapshot = false;
        _revertFileBoundary = -1;
        _revertIgnoredPaths.clear();
        return res;
    });
}

QJsonObject AIChatManager::applyRewindFilesEx(bool force)
{
    QJsonObject out;
    out[QStringLiteral("ok")] = false;
    out[QStringLiteral("restored")] = 0;
    out[QStringLiteral("conflicts")] = QJsonArray();

    if (_revertUsedGitCheckpoint) {
        QStringList restored;
        QVector<GitCheckpointConflict> conflicts;
        QString err;
        const bool ok = GitCheckpointService::restore(_revertFromCheckpoint, _revertToCheckpoint,
                                                      force, &restored, &conflicts, &err);
        QJsonArray ca;
        for (const auto& c : conflicts) ca.append(c.toJson());
        out[QStringLiteral("conflicts")] = ca;
        if (!ok) {
            out[QStringLiteral("error")] = err;
            // from 是临时快照时，失败也留着 —— 用户可能再点一次「一并恢复」
            return out;
        }
        out[QStringLiteral("ok")] = true;
        out[QStringLiteral("restored")] = restored.size();
        injectRewindNotice(restored);

        // 文件已经整体回到边界状态：改动记录里同一段的条目直接摘掉。
        // 不能再走 undoAllAfterIndex —— 那会按 per-file 快照再写一遍盘。
        if (_fileChangeTracker && _revertFileBoundary >= 0)
            _fileChangeTracker->dropEntriesAfterIndex(_revertFileBoundary);

        if (_revertFromIsTemp) {
            GitCheckpointService::removeRef(_revertFromCheckpoint, nullptr);
            _revertFromIsTemp = false;
        }
        _revertUsedGitCheckpoint = false;
        _revertFromCheckpoint = GitCheckpoint();
        _revertToCheckpoint = GitCheckpoint();
        _revertFileBoundary = -1;
        return out;
    }

    const int n = applyRewindFiles();
    out[QStringLiteral("ok")] = true;
    out[QStringLiteral("restored")] = n;
    injectRewindNotice({}, n);
    return out;
}

void AIChatManager::injectRewindNotice(const QStringList& restoredPaths, int restoredCount)
{
    const int count = restoredCount >= 0 ? restoredCount : restoredPaths.size();
    if (count <= 0) return;

    // 对齐 ZCode `formatWorkspaceRewindNoticeBody`：告诉模型工作区已经变了。缺了这条，
    // 模型上下文里仍是它写过的内容，下一轮会按旧前提继续改（甚至「修」一个已回退的 bug）。
    QStringList lines;
    lines << QStringLiteral("Workspace rewind applied: %1 file(s) were restored to their state "
                            "before the rewound turn.").arg(count);
    for (const QString& p : restoredPaths) lines << QStringLiteral("- %1").arg(p);
    lines << QStringLiteral("Conversation history was not rewritten by this file restore. Earlier "
                            "messages may describe contents that no longer exist — re-read a file "
                            "before relying on what you previously wrote to it.");

    QJsonObject msg;
    msg[QStringLiteral("role")] = QStringLiteral("user");
    msg[QStringLiteral("content")] =
        QStringLiteral("<system-reminder>%1</system-reminder>").arg(lines.join(QLatin1Char('\n')));
    msg[QStringLiteral("timestamp")] =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    // injected：不是用户真实输入（前端不当轮次边界）；suppressDisplay：不渲染气泡，
    // 但仍进 API 请求 —— 正是「告诉模型」的语义（同 ChatSession 的引用会话提醒）。
    msg[QStringLiteral("injected")] = true;
    msg[QStringLiteral("suppressDisplay")] = true;
    _history->append(msg);
}

void AIChatManager::commitRevert()
{
    // 新消息发出 = 提交这条分支：回退点之后的历史不会再回来，对应的轮末快照也失效
    // （按消息 id 是否还在历史里判断，删消息/压缩重建都能覆盖）。
    if (!_turnCheckpoints.isEmpty())
        pruneCheckpointsNotInHistory();
    if (_revertFromIsTemp && _revertFromCheckpoint.isValid()) {
        const GitCheckpoint tmp = _revertFromCheckpoint;
        _ckptPool.start([tmp]() { GitCheckpointService::removeRef(tmp, nullptr); });
    }

    _revertedTail = QJsonArray();
    _revertTargetId.clear();
    _revertFileBoundary = -1;
    _revertFromIsTemp = false;
    _revertNeedsTempSnapshot = false;
    _revertUsedGitCheckpoint = false;
    _revertFromCheckpoint = GitCheckpoint();
    _revertToCheckpoint = GitCheckpoint();
    _revertIgnoredPaths.clear();
}

void AIChatManager::cropHistory(int messageIndex)
{
    if (messageIndex < 0 || messageIndex >= _history->size()) return;

    // 删除/刷新消息是破坏性动作（没有「编辑重发」语义）：保留的回退尾巴一并作废
    commitRevert();

    // 裁剪消息历史（一次操作，只发一次信号）
    _history->truncateTo(messageIndex);

    // 清理过期的压缩点
    _compaction->cropToIndex(messageIndex);

    // 撤销文件更改（通过 FileChangeTracker 的增量快照）：undoAllAfterIndex 只撤销边界
    // 之后的修改。不能用「整份快照覆盖」——那样会把边界之前用户自己的改动一起回滚掉。
    if (_fileChangeTracker)
        _fileChangeTracker->undoAllAfterIndex(messageIndex);

    // 被裁掉的轮次不再可达：清掉它们的 git 快照（commitRevert 在上面、裁剪前调用，
    // 那时旧消息还在历史里，剪不掉）。
    if (!_turnCheckpoints.isEmpty())
        pruneCheckpointsNotInHistory();

    Q_EMIT historyChanged();
}

bool AIChatManager::trimUnbalancedHistory()
{
    if (_history->isEmpty()) return false;
    auto last = _history->last();
    // displayOnly（reply_to "user" 的展示气泡）不是一条待回答的用户输入，别把它当
    // 失衡的末尾 user 消息删掉 —— 那会把用户刚看到的答复从界面上抹掉。
    if (last["role"].toString() == QStringLiteral("user") &&
        !DisplayOnlyMarker::is(last) &&
        (!last.contains("suppressDisplay") || !last["suppressDisplay"].toBool())) {
        _history->removeLast();
        return true;
    }
    return false;
}

bool AIChatManager::rollbackLastAiExchange()
{
    const auto& msgs = _history->messages();
    int lastAsst = -1;
    for (int i = msgs.size() - 1; i >= 0; --i) {
        if (msgs.at(i).toObject()["role"].toString() == QStringLiteral("assistant")) {
            lastAsst = i;
            break;
        }
    }
    if (lastAsst < 0) return false;  // 还没有 AI 回复（首轮请求）：无从回退
    // 回退点落在压缩摘要区间内时不回退：会把摘要消息一并删掉，cropToIndex 又会清空
    // 整个压缩状态（上下文反而变长），这类 400 交还给失败提示处理
    if (_compaction->hasCompaction() && lastAsst < _compaction->chatTailIdx())
        return false;

    // 被删段落的最后一条若是真实 user 消息，说明上次请求以用户消息结尾 —— 回退后原样重新
    // 追加（= 重新发送该消息，保持原 timestamp，前端按同一条消息重渲染）；末尾的 tool 结果
    // 属于工具轮，不重发，由模型接着前面剩余的工具结果重新生成调用。
    // 摘要消息/仅展示注记不是用户输入，丢弃即可（摘要仍由 compaction 的 compactedHistory 承载）。
    QJsonObject resend;
    const QJsonObject tail = _history->last();
    if (tail["role"].toString() == QStringLiteral("user")
        && !DisplayOnlyMarker::is(tail)
        && !CompactionMarker::contains(tail["content"].toString()))
        resend = tail;

    _history->truncateTo(lastAsst);
    if (!resend.isEmpty())
        _history->append(resend);
    // 压缩状态随历史收缩：回退点之后的压缩点/索引不能指向已删消息
    _compaction->cropToIndex(_history->size());
    Q_EMIT historyChanged();
    return true;
}

void AIChatManager::applySummaryResult(const QString& summary, const QJsonArray& recentMsgs,
                                        int oldTailIdx, int earlyEnd)
{
    QString ts = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    // ZCode 的 PRESERVED_MESSAGES_NOTE：摘要之后还挂着原文时**必须**明说，否则模型会以为
    // 摘要里"还没发生"的事真的没发生（摘要是在看不到这些消息的情况下写的）。
    // 我们的 compactedHistory 结构与 ZCode 一致（[summary, tail...]），所以原样照搬。
    QString summaryContent = tr("[Context Summary] The following is a summary of previous conversations:\n\n") + summary;
    if (!recentMsgs.isEmpty()) {
        summaryContent += QStringLiteral(
            "\n\nThe messages after this summary are the most recent messages from before compaction, "
            "kept verbatim. The summary was written without seeing them, so something it says has not "
            "happened yet may already have happened in them.");
    }
    // suppressDisplay：前端不渲染巨型摘要气泡；compacted：前端据此在压缩点画分隔线
    _history->append(QJsonObject{
        {QStringLiteral("role"), QStringLiteral("user")},
        {QStringLiteral("content"), summaryContent},
        {QStringLiteral("timestamp"), ts},
        {QStringLiteral("injected"), true},
        {QStringLiteral("suppressDisplay"), true},
        {QStringLiteral("compacted"), true}
    });

    int summaryIdx = _history->size() - 1;
    _compaction->setSummaryStartIdx(summaryIdx);
    _compaction->clearCompactedHistory();
    _compaction->compactedHistoryRef().append(_history->messages()[summaryIdx]);

    // 不添加合成 assistant 消息，由 AI 根据摘要自然响应
    for (const auto& m : recentMsgs)
        _compaction->compactedHistoryRef().append(m);

    _compaction->setChatTailIdx(oldTailIdx + earlyEnd);
    _compaction->setHasCompaction(true);
    _compaction->setPreviousSummary(summary);

    QString fullSummary = _history->messages()[summaryIdx].toObject()["content"].toString();
    _compaction->appendPoint(
        fullSummary,
        _compaction->compactedHistoryRef(),
        _compaction->chatTailIdx());
}

void AIChatManager::transitionToPlanBuild(const QString& planContent)
{
    // 1. Append a transition marker message to _history (visible on scrollback)
    QString ts = QDateTime::currentDateTime().toString("yyyy-MM-dd HH:mm:ss");
    QString content = tr("[Plan Switch] The following is the content of the plan document plan.md:\n\n")
                      + planContent
                      + tr("\n\nPlease start execution based on the above plan.");

    QJsonObject transitionMsg{
        {QStringLiteral("role"), QStringLiteral("user")},
        {QStringLiteral("content"), content},
        {QStringLiteral("timestamp"), ts},
        {QStringLiteral("injected"), true}
    };
    _history->append(transitionMsg);

    int transitionIdx = _history->size() - 1;

    // 2. Set up compaction-style state so getEffectiveHistory() returns only [transitionMsg]
    //    and startStreaming() rebuilds as [transitionMsg, ...newBuildMsgs]
    _compaction->clearCompactedHistory();
    _compaction->compactedHistoryRef().append(_history->messages()[transitionIdx]);
    _compaction->setChatTailIdx(transitionIdx + 1);
    _compaction->setHasCompaction(true);
    _compaction->setPreviousSummary(planContent);
    _compaction->setSummaryStartIdx(transitionIdx);
}

QJsonObject AIChatManager::saveChat() const
{
    QJsonObject obj;
    obj["messages"] = _history->messages();
    obj["version"] = _history->version();

    // 使用旧格式字段名，保持向后兼容
    if (_compaction->hasCompaction())
        obj["has_compaction"] = true;
    obj["compacted_tail_idx"] = _compaction->chatTailIdx();

    if (!_compaction->points().isEmpty()) {
        QJsonArray cpArr;
        for (const auto& cp : _compaction->points())
            cpArr.append(cp.toJson());
        obj["compaction_points"] = cpArr;
    }

    // 持久化 compactedHistory 和 summaryStartIdx，确保 save/load 往返后状态一致
    if (!_compaction->compactedHistory().isEmpty())
        obj["compacted_history"] = _compaction->compactedHistory();
    if (_compaction->summaryStartIdx() >= 0)
        obj["compaction_summary_start_idx"] = _compaction->summaryStartIdx();

    // 持久化文件变更记录
    if (_fileChangeTracker && !_fileChangeTracker->isEmpty()) {
        obj["file_changes"] = _fileChangeTracker->toJsonArray();
    }

    // 已回退但尚未提交的尾巴（非破坏性回退的落盘部分）。只在存在时写，
    // 正常会话的 JSON 大小不变；用户发出下一条消息后 commitRevert 会清掉它。
    if (!_revertedTail.isEmpty()) {
        obj[QStringLiteral("reverted_tail")] = _revertedTail;
        if (!_revertTargetId.isEmpty())
            obj[QStringLiteral("revert_target_id")] = _revertTargetId;
    }

    // per-turn git 快照（ZCode checkpoint）。只存元数据，快照本体在 .git/objects 里，
    // 由 refs/mvision/checkpoints/* 保活；换工程后 commitOid 仍然能解析（同一仓库）。
    if (_baselineCheckpoint.isValid() || !_turnCheckpoints.isEmpty()) {
        QJsonObject ck;
        if (_baselineCheckpoint.isValid())
            ck[QStringLiteral("baseline")] = _baselineCheckpoint.toJson();
        if (!_turnCheckpoints.isEmpty()) {
            QJsonArray turns;
            for (int i = 0; i < _turnCheckpoints.size(); ++i) {
                QJsonObject t = _turnCheckpoints.at(i).toJson();
                if (i < _turnCheckpointMessageIds.size())
                    t[QStringLiteral("messageId")] = _turnCheckpointMessageIds.at(i);
                turns.append(t);
            }
            ck[QStringLiteral("turns")] = turns;
        }
        obj[QStringLiteral("git_checkpoints")] = ck;
    }

    return obj;
}

namespace {
/// 纯 JSON 预加工：旧档 tool_calls/function_call_output 归一 + 旧档摘要消息补标记。
/// 不碰 QObject，可放到加载 worker 里跑（切换长对话的 canonicalize 曾在主线程
/// 实测 400ms —— [GUI-stall] 栈落在 MessageCanonical::canonicalizeToolCall）。
QJsonArray normalizedHistory(const QJsonArray& historyArr)
{
    const QJsonArray canonical = MessageCanonical::canonicalizeHistory(historyArr);
    QJsonArray msgs = (canonical != historyArr) ? canonical : historyArr;
    for (int i = 0; i < msgs.size(); ++i) {
        QJsonObject m = msgs[i].toObject();
        if (m.value(QStringLiteral("role")).toString() == QStringLiteral("user")
            && !m.value(QStringLiteral("compacted")).toBool()
            && CompactionMarker::contains(m.value(QStringLiteral("content")).toString())) {
            m[QStringLiteral("injected")] = true;
            m[QStringLiteral("suppressDisplay")] = true;
            m[QStringLiteral("compacted")] = true;
            msgs[i] = m;
        }
    }
    return msgs;
}
} // namespace

QJsonObject AIChatManager::prepareLoadedChat(QJsonObject obj)
{
    obj["messages"] = normalizedHistory(obj["messages"].toArray());
    return obj;
}

void AIChatManager::loadChat(const QJsonObject& obj, bool alreadyPrepared)
{
    reset();

    // 旧档迁移：历史曾按当时 provider 的原生格式落盘（Responses 的扁平 tool_calls /
    // function_call_output），切过模型的会话里两种格式混合。这里在内存里统一成
    // canonical 嵌套形态，磁盘文件不动，下次 saveChat 自然落成新格式。
    // 旧档兼容：历史摘要消息补打 compacted/suppressDisplay 标记
    // （新档由 applySummaryResult 直接写入；旧档靠内容前缀识别，下次 saveChat 落盘归一化）
    const QJsonArray historyArr = alreadyPrepared
        ? obj["messages"].toArray()
        : normalizedHistory(obj["messages"].toArray());
    _history->setMessages(historyArr);

    // 反序列化 compaction 数据（旧格式字段名）
    auto cpArr = obj["compaction_points"].toArray();
    for (const auto& v : cpArr) {
        if (v.isObject())
            _compaction->points().append(CompactionPoint::fromJson(v.toObject()));
    }

    if (!_compaction->points().isEmpty()) {
        _compaction->setHasCompaction(true);
        _compaction->setPreviousSummary(_compaction->points().last().summary);
    }
    bool jsonHasCompaction = obj["has_compaction"].toBool();
    if (jsonHasCompaction && _compaction->points().isEmpty())
        _compaction->setHasCompaction(true);

    _compaction->setChatTailIdx(obj["compacted_tail_idx"].toInt(0));

    // 恢复 compactedHistory 和 summaryStartIdx（save/load 往返一致性）
    auto chArr = obj["compacted_history"].toArray();
    if (!chArr.isEmpty()) _compaction->setCompactedHistory(chArr);
    _compaction->setSummaryStartIdx(obj["compaction_summary_start_idx"].toInt(-1));

    // 旧格式兼容：如果 compactedHistory 为空但有压缩状态，从 history 中重建
    if (chArr.isEmpty()) {
        bool shouldReconstruct = _compaction->hasCompaction() || _compaction->chatTailIdx() > 0;
        if (shouldReconstruct) {
            _compaction->clearCompactedHistory();
            int sumIdx = -1;
            // 尝试旧格式：摘要对在 compacted_tail_idx - 2（insert 在中间）
            if (_compaction->chatTailIdx() >= 2 && _compaction->chatTailIdx() <= _history->size()) {
                int idx = _compaction->chatTailIdx() - 2;
                auto u = _history->messages()[idx].toObject();
                auto a = _history->messages()[idx + 1].toObject();
                if (u["role"].toString() == "user" && a["role"].toString() == "assistant")
                    sumIdx = idx;
            }
            // 尝试新格式 A：摘要对在 _history 末尾（旧 rewind 档案：tail 在前、摘要对在后）
            if (sumIdx < 0 && _history->size() >= 2) {
                int idx = _history->size() - 2;
                auto u = _history->messages()[idx].toObject();
                auto a = _history->messages()[idx + 1].toObject();
                if (u["role"].toString() == "user" && a["role"].toString() == "assistant" &&
                    CompactionMarker::contains(u["content"].toString()))
                    sumIdx = idx;
            }
            // 尝试新格式 B：单条摘要 user 在 _history 末尾（applySummaryResult 追加，
            // 无合成 assistant 消息）。旧代码只查"末尾两条摘要对"，此格式必然检测失败
            // → compactedHistory 保持为空 → 切换会话后发送退化为全量提交。
            if (sumIdx < 0 && !_history->messages().isEmpty()) {
                int idx = _history->size() - 1;
                auto u = _history->messages()[idx].toObject();
                if (u["role"].toString() == "user" && CompactionMarker::contains(u["content"].toString()))
                    sumIdx = idx;
            }
            if (sumIdx >= 0) {
                bool pairAtEnd = (sumIdx + 2 == _history->size());  // 末尾摘要对；单条格式为 false
                _compaction->compactedHistoryRef().append(_history->messages()[sumIdx]);
                if (pairAtEnd)
                    _compaction->compactedHistoryRef().append(_history->messages()[sumIdx + 1]);
                for (int i = _compaction->chatTailIdx(); i < _history->size(); i++) {
                    if (i == sumIdx) continue;
                    if (pairAtEnd && i == sumIdx + 1) continue;
                    _compaction->compactedHistoryRef().append(_history->messages()[i]);
                }
                _compaction->setHasCompaction(true);
                _compaction->setSummaryStartIdx(sumIdx);
                // 从 reconstructed 数据补一条 CompactionPoint（供压缩簿记/epoch 判定）
                if (_compaction->points().isEmpty()) {
                    CompactionPoint cp;
                    cp.summary = _history->messages()[sumIdx].toObject()["content"].toString();
                    cp.historyStartIdx = 0;
                    cp.historyEndIdx = (sumIdx + 2 == _history->size()) ? sumIdx : _compaction->chatTailIdx();
                    cp.timestamp = QDateTime::currentMSecsSinceEpoch();
                    _compaction->points().append(cp);
                }
            }
        }
    }

    // 恢复文件变更记录
    if (_fileChangeTracker) {
        _fileChangeTracker->clearEntries();
        auto fcArr = obj["file_changes"].toArray();
        for (int i = 0; i < fcArr.size(); i++) {
            QJsonObject fcObj = fcArr[i].toObject();
            auto entry = FileChangeEntry::fromJson(fcObj);
            if (!entry.filePath.isEmpty()) {
                QByteArray oldOrig = QByteArray::fromBase64(
                    fcObj.value(QStringLiteral("originalContent")).toString().toLatin1());
                QString snapId = entry.snapshotId;
                if (!oldOrig.isEmpty() && snapId.isEmpty() && _fileSnapshots
                    && !_fileSnapshots->snapDir().isEmpty()) {
                    static std::atomic<int64_t> s_migrateCounter{0};
                    snapId = QStringLiteral("fs_migrate_%1_%2")
                        .arg(QDateTime::currentMSecsSinceEpoch())
                        .arg(s_migrateCounter.fetch_add(1) + 1);
                    _fileSnapshots->saveIncrementalSnapshot(snapId, entry.filePath, oldOrig);
                    entry.hasOriginalSnapshot = true;
                }
                _fileChangeTracker->trackFileChange(entry.filePath, oldOrig,
                    entry.addedLines, entry.deletedLines, entry.modifiedContentHash,
                    entry.historyIndex, snapId, entry.wasCreated, entry.accepted,
                    entry.hasOriginalSnapshot);
            }
        }
    }

    // 恢复"已回退但未提交"的尾巴（见 saveChat 的 reverted_tail）。
    // 只恢复数据，不再提供 UI 入口 —— 作用是「回退过的东西没被销毁」，
    // 和 ZCode 把消息留在库里、只做读时投影是同一个取向。
    _revertedTail = obj[QStringLiteral("reverted_tail")].toArray();
    _revertTargetId = obj[QStringLiteral("revert_target_id")].toString();
    _revertFileBoundary = -1;

    // 恢复 per-turn git 快照元数据（reset() 已清空 _baseline/_turnCheckpoints）
    _baselineCheckpoint = GitCheckpoint();
    _turnCheckpoints.clear();
    _turnCheckpointMessageIds.clear();
    {
        const QJsonObject ck = obj.value(QStringLiteral("git_checkpoints")).toObject();
        if (!ck.isEmpty()) {
            const GitCheckpoint base = GitCheckpoint::fromJson(
                ck.value(QStringLiteral("baseline")).toObject());
            if (base.isValid()) _baselineCheckpoint = base;
            const QJsonArray turns = ck.value(QStringLiteral("turns")).toArray();
            for (const auto& v : turns) {
                const QJsonObject t = v.toObject();
                const GitCheckpoint c = GitCheckpoint::fromJson(t);
                if (!c.isValid()) continue;
                _turnCheckpoints.append(c);
                _turnCheckpointMessageIds.append(t.value(QStringLiteral("messageId")).toString());
            }
        }
    }

    Q_EMIT historyChanged();
}

void AIChatManager::reset()
{
    // 先按**当前**历史收尾：commitRevert 里的 pruneCheckpointsNotInHistory 是按
    // 「消息还在不在历史里」判断死档的 —— history 先清空的话，所有轮末 ref 都会被
    // 当成死档删掉，而下面正是不删 ref 的思路（该对话的 JSON 还引用着它们）。
    commitRevert();
    _history->clear();
    _compaction->clearAll();
    _summaryInProgress = false;

    // 换会话/新对话：只清内存里的快照元数据（loadChat 会再填回来）。
    // 不删 git ref —— 该对话的 JSON 里还引用着它们，重开对话还要能回退。
    _baselineCheckpoint = GitCheckpoint();
    _turnCheckpoints.clear();
    _turnCheckpointMessageIds.clear();
    // 新的一段内容要重新打基线：_baselineRequested 不复位的话，同一个 ChatSession
    // 复用（newChat）之后的新对话永远拿不到 baseline —— 回退首条消息只能降级到
    // FileChangeTracker 老路径。代次自增让在途的旧快照回调失效（见 _ckptEpoch）。
    ++_ckptEpoch;
    _baselineRequested = false;
    _ckptPendingTurns.clear();
    _ckptProbed = false;
    _ckptUsable = false;
    _ckptProbeWorkspace.clear();

    // 只清内存列表，不删除磁盘快照、不恢复文件（跨工程切换时保留 undo 历史）
    if (_fileChangeTracker)
        _fileChangeTracker->clearEntries();
}

QJsonObject AIChatManager::tokenUsageToJson() const
{
    if (!_usageTracker) return {};
    auto last = _usageTracker->lastUsage();
    auto cum = _usageTracker->cumulative();
    QJsonObject obj;
    obj["prompt_tokens"] = last.m_promptTokens;
    obj["completion_tokens"] = last.m_completionTokens;
    obj["cache_hit_tokens"] = last.m_cacheHitTokens;
    obj["cache_miss_tokens"] = last.m_cacheMissTokens;
    obj["provider"] = last.m_providerType;
    QJsonObject cumObj;
    cumObj["prompt_tokens"] = cum.m_totalPromptTokens;
    cumObj["completion_tokens"] = cum.m_totalCompletionTokens;
    cumObj["cache_hit_tokens"] = cum.m_totalCacheHitTokens;
    cumObj["cache_miss_tokens"] = cum.m_totalCacheMissTokens;
    cumObj["request_count"] = cum.m_requestCount;
    obj["cumulative"] = cumObj;
    // 按模型累计：统计页按各模型真实用量聚合，而非把总量记到最后一个模型名下
    QJsonObject byModelObj;
    for (auto it = _usageTracker->byModel().constBegin(); it != _usageTracker->byModel().constEnd(); ++it) {
        QJsonObject m;
        m["prompt_tokens"] = it.value().m_totalPromptTokens;
        m["completion_tokens"] = it.value().m_totalCompletionTokens;
        m["cache_hit_tokens"] = it.value().m_totalCacheHitTokens;
        m["cache_miss_tokens"] = it.value().m_totalCacheMissTokens;
        m["request_count"] = it.value().m_requestCount;
        byModelObj[it.key()] = m;
    }
    if (!byModelObj.isEmpty())
        obj["by_model"] = byModelObj;
    // 按天 × 模型流水：统计页据此把用量归到请求真实发生的那一天。
    // cum/by_model 只给总量，缺了它跨零点的会话整份会被算到最后一条消息那天。
    const auto ledger = _usageTracker->usageLedger();
    if (!ledger.isEmpty()) {
        QJsonArray history;
        for (const auto& e : ledger) {
            QJsonObject row;
            row["date"] = e.date;
            row["model"] = e.model;
            row["prompt_tokens"] = e.promptTokens;
            row["completion_tokens"] = e.completionTokens;
            row["cache_hit_tokens"] = e.cacheHitTokens;
            row["cache_miss_tokens"] = e.cacheMissTokens;
            row["request_count"] = e.requestCount;
            history.append(row);
        }
        obj["history"] = history;
    }
    // Model-name table captured at request time. Persisted next to the usage so the
    // statistics side can still fold retired models back onto their display name
    // after the entry is gone from the config (config-only resolution splits one
    // model into two rows the moment somebody deletes it).
    const auto names = _usageTracker->modelNames();
    if (!names.isEmpty()) {
        QJsonObject namesObj;
        for (auto it = names.constBegin(); it != names.constEnd(); ++it)
            namesObj[it.key()] = it.value().toString();
        obj["model_names"] = namesObj;
    }
    return obj;
}

void AIChatManager::tokenUsageFromJson(const QJsonObject& obj, const QString& fallbackModel)
{
    if (!_usageTracker) return;
    TokenUsage u;
    u.m_promptTokens = obj["prompt_tokens"].toInt();
    u.m_completionTokens = obj["completion_tokens"].toInt();
    u.m_cacheHitTokens = obj["cache_hit_tokens"].toInt();
    u.m_cacheMissTokens = obj["cache_miss_tokens"].toInt();
    u.m_providerType = obj["provider"].toString();
    CumulativeTokenUsage cum;
    auto cumObj = obj["cumulative"].toObject();
    if (!cumObj.isEmpty()) {
        cum.m_totalPromptTokens = cumObj["prompt_tokens"].toInt();
        cum.m_totalCompletionTokens = cumObj["completion_tokens"].toInt();
        cum.m_totalCacheHitTokens = cumObj["cache_hit_tokens"].toInt();
        cum.m_totalCacheMissTokens = cumObj["cache_miss_tokens"].toInt();
        cum.m_requestCount = cumObj["request_count"].toInt();
    }
    QMap<QString, CumulativeTokenUsage> byModel;
    auto byModelObj = obj["by_model"].toObject();
    for (auto it = byModelObj.constBegin(); it != byModelObj.constEnd(); ++it) {
        auto m = it.value().toObject();
        CumulativeTokenUsage c;
        c.m_totalPromptTokens = m["prompt_tokens"].toInt();
        c.m_totalCompletionTokens = m["completion_tokens"].toInt();
        c.m_totalCacheHitTokens = m["cache_hit_tokens"].toInt();
        c.m_totalCacheMissTokens = m["cache_miss_tokens"].toInt();
        c.m_requestCount = m["request_count"].toInt();
        byModel[it.key()] = c;
    }
    // 旧档案无 by_model：把已有累计回填到档案记录的模型名下，
    // 之后换模型续聊时旧用量不再被记到新模型
    if (byModel.isEmpty() && !cum.isEmpty() && !fallbackModel.trimmed().isEmpty())
        byModel[fallbackModel] = cum;
    _usageTracker->setState(u, cum);
    _usageTracker->setByModel(byModel);
    // Restore the per-day ledger. Old archives have no such array: their usage then
    // cannot be attributed day by day and is booked on the last-active date instead
    // (statistics side flags those amounts instead of spreading them evenly).
    QVector<UsageLedgerEntry> ledger;
    const auto history = obj["history"].toArray();
    for (const auto& hv : history) {
        const auto row = hv.toObject();
        UsageLedgerEntry e;
        e.date = row["date"].toString();
        e.model = row["model"].toString();
        e.promptTokens = row["prompt_tokens"].toVariant().toLongLong();
        e.completionTokens = row["completion_tokens"].toVariant().toLongLong();
        e.cacheHitTokens = row["cache_hit_tokens"].toVariant().toLongLong();
        e.cacheMissTokens = row["cache_miss_tokens"].toVariant().toLongLong();
        e.requestCount = row["request_count"].toVariant().toLongLong();
        if (e.date.isEmpty()) continue;
        ledger.append(e);
    }
    const auto namesObj = obj["model_names"].toObject();
    QVariantMap names;
    for (auto it = namesObj.constBegin(); it != namesObj.constEnd(); ++it)
        names.insert(it.key(), it.value().toString());
    _usageTracker->setModelNames(names);
    _usageTracker->setUsageLedger(ledger);
}

void AIChatManager::trackFileWrite(const QString& toolName, const QJsonObject& args,
                                    const QByteArray& originalContent,
                                    const QString& resolvedPath,
                                    bool wasCreated,
                                    int knownAdded, int knownRemoved)
{
    if (!_fileChangeTracker) return;

    static const QSet<QString> fileWriteTools = {
        QStringLiteral("write_file"), QStringLiteral("write"),
        QStringLiteral("edit_file"), QStringLiteral("edit"),
        QStringLiteral("edit_lines"), QStringLiteral("apply_patch")
    };
    if (!fileWriteTools.contains(toolName)) return;

    // 使用调用方已解析的绝对路径，而非从 args 中重新提取
    QString filePath = resolvedPath.isEmpty()
        ? QDir::cleanPath(args.value(QStringLiteral("filePath")).toString())
        : resolvedPath;
    if (filePath.isEmpty()) filePath = QDir::cleanPath(args.value(QStringLiteral("path")).toString());
    if (filePath.isEmpty()) return;
    filePath = QDir::cleanPath(filePath);

    QFile f(filePath);
    if (!f.exists() || !f.open(QIODevice::ReadOnly)) return;
    QByteArray modifiedContent = f.readAll();
    f.close();

    QByteArray modifiedHash = QCryptographicHash::hash(modifiedContent, QCryptographicHash::Md5);

    // 增删行取数优先级：
    // 1) knownAdded/knownRemoved —— 调用方从工具结果头解析出的 +n/-m（FileToolEngine 编辑
    //    时对真实前后内容整文件 diff 算出），与消息内"已编辑"摘要同源。同批工具调用对同一
    //    文件编辑多次时，session 基线容器(originalFileContentsBeforeToolCall)的原文在首次
    //    track 被 take() 走，后续 originalContent 为空，实算 diff 会拿空基线把整文件记成
    //    新增，所以已知统计优先。
    // 2) 结果头没有统计（写入失败、老格式）才回退 diffLineCounts：new 侧是上面刚读到的落盘
    //    内容，old 侧是调用方给的编辑前内容。这里原先按工具参数数行数，同一张编辑卡片会
    //    并排出现两个数字，现已废弃。
    int addedLines = 0, deletedLines = 0;
    if (knownAdded >= 0 && knownRemoved >= 0) {
        addedLines = knownAdded;
        deletedLines = knownRemoved;
    } else {
        FileToolEngine::diffLineCounts(QString::fromUtf8(originalContent),
                                       QString::fromUtf8(modifiedContent),
                                       QFileInfo(filePath).fileName(),
                                       &addedLines, &deletedLines);
    }

    // 增量快照：立即保存原始内容到 rewind_snapshots 目录，确保 rewind 可用
    QString snapId;
    if (!originalContent.isEmpty() && !_fileSnapshots->snapDir().isEmpty()) {
        static std::atomic<int64_t> s_snapCounter{0};
        snapId = QStringLiteral("fs_%1_%2")
            .arg(QDateTime::currentMSecsSinceEpoch())
            .arg(s_snapCounter.fetch_add(1) + 1);
        if (_fileSnapshots->saveIncrementalSnapshot(snapId, filePath, originalContent)) {
            // snapshot saved successfully
        } else {
            // 落盘失败必须回收 ID：entry/前端/accept 释放逻辑都以"snapshotId 非空 ⇔
            // 磁盘快照存在"为不变式，幽灵 ID 会让 undo 兜底回读失败、静默丢回滚
            snapId.clear();
        }
    }

    _fileChangeTracker->trackFileChange(filePath, originalContent, addedLines, deletedLines,
                                         modifiedHash, _history->size(), snapId, wasCreated);
}
