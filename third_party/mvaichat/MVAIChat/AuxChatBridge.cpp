#include "AuxChatBridge.h"

#include "AIChatDialog.h"
#include "AIChatHelper.h"
#include "AIChatManager.h"
#include "AIChatStreamController.h"
#include "ChatHistory.h"
#include "ChatSession.h"
#include "FileChangeTracker.h"
#include "TodoListModel.h"
#include "TokenUsageTracker.h"

#include <QClipboard>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QThreadPool>
#include <QtConcurrent>

namespace {

/// Pool for encoding a full-history payload. One thread: two overlapping encodes of the same
/// conversation would only duplicate work, and the page never asks for two at once. Kept
/// separate from the workspace pools on purpose -- a megabyte-level deflate must not delay a
/// directory listing, and vice versa.
QThreadPool* auxPayloadPool()
{
    static QThreadPool* pool = [] {
        auto* p = new QThreadPool;
        p->setMaxThreadCount(1);
        return p;
    }();
    return pool;   // process lifetime, never destroyed: static teardown after DLL unload is
                   // not safe, and the pool holds no state worth reclaiming.
}

/// Offset-based tail packing, identical to AIChatRender::packStreamingTail: `from` is an
/// offset into the accumulated buffer and an out-of-range value means "send everything"
/// (the front end then resets its own offset). Keeping the shape identical lets the panel
/// reuse the main chat's streaming adapter unchanged.
QJsonObject packTail(const QString& s, int from)
{
    const int total = s.size();
    if (from < 0 || from > total)
        return QJsonObject{{QStringLiteral("total"), total}, {QStringLiteral("text"), s}};
    return QJsonObject{{QStringLiteral("total"), total}, {QStringLiteral("text"), s.mid(from)}};
}

/// Tab caption: the first displayable user message, otherwise empty (the front end then
/// falls back to its own "Auxiliary conversation N" label).
QString conversationTitle(ChatSession* s)
{
    if (!s || !s->chatManager() || !s->chatManager()->history())
        return QString();
    const QJsonArray msgs = s->chatManager()->history()->messages();
    for (const auto& m : msgs) {
        const QJsonObject o = m.toObject();
        if (o.value(QStringLiteral("role")).toString() != QLatin1String("user"))
            continue;
        // Injected notes (compaction markers, fork dividers) are not the user's words.
        if (o.value(QStringLiteral("injected")).toBool()
            || o.value(QStringLiteral("suppressDisplay")).toBool())
            continue;
        QString text = o.value(QStringLiteral("content")).toString().trimmed();
        if (text.isEmpty())
            continue;
        text.replace(QLatin1Char('\n'), QLatin1Char(' '));
        if (text.size() > 24)
            text = text.left(24) + QStringLiteral("\u2026");
        return text;
    }
    return QString();
}

} // namespace

AuxChatBridge::AuxChatBridge(AIChatDialog* owner, QObject* parent)
    : QObject(parent)
    , _owner(owner)
{
    if (!_owner)
        return;
    // Polish results come back tagged with the request id only (AIChatDialog cannot keep a
    // pending-request table -- its layout is frozen). The panel encodes the conversation id
    // in that id's prefix, so "aux|<convId>|" is enough to route the reply back to the panel
    // that asked, and to drop the main composer's own requests.
    connect(_owner, &AIChatDialog::promptOptimizeForFinished, this,
            [this](const QString& requestId, const QString& text, bool ok, const QString& error) {
        const QLatin1String prefix(kOptimizeRequestPrefix());
        if (!requestId.startsWith(prefix))
            return;
        const int sep = requestId.indexOf(QLatin1Char('|'), prefix.size());
        const QString convId = sep < 0
            ? QString()
            : requestId.mid(prefix.size(), sep - prefix.size());
        if (convId.isEmpty() || !_convs.contains(convId))
            return;
        if (ok) Q_EMIT promptOptimizeResult(convId, requestId, text);
        else    Q_EMIT promptOptimizeFailed(convId, requestId, error);
    });
}

bool AuxChatBridge::owns(const ChatSession* s) const
{
    // isEphemeral() alone would also match the legacy /scratch conversation, and that one
    // is shown by the main chat view -- only sessions this bridge handed out belong here.
    return s && s->isEphemeral() && _convs.contains(s->id());
}

QStringList AuxChatBridge::conversationIds() const
{
    return _order;
}

ChatSession* AuxChatBridge::session(const QString& convId) const
{
    const auto it = _convs.constFind(convId);
    return it == _convs.constEnd() ? nullptr : it.value().data();
}

void AuxChatBridge::adopt(ChatSession* s)
{
    if (!s)
        return;
    const QString id = s->id();
    _convs.insert(id, QPointer<ChatSession>(s));
    if (!_order.contains(id))
        _order.append(id);

    // The session reports its own running flips (setIsSending / setToolRoundActive), which
    // is more reliable than re-deriving them from the pipeline: a turn can end without the
    // dialog's push helpers ever running for this conversation.
    connect(s, &ChatSession::runningChanged, this, [this, id](bool running) {
        Q_EMIT runningChanged(id, running);
        // Settling is also the moment the panel must re-pull: the last tool round appended
        // messages without a push of its own when the conversation is not the active one.
        // Routed through notifyMessagesUpdated so the caption check below runs here too.
        if (!running)
            notifyMessagesUpdated(id);
    });

    // Per-conversation data signals. createSessionComponents already wires the todo model to
    // the main view, but that connection is gated on `s == activeSession()` -- an auxiliary
    // conversation is never the active one, so it needs its own wiring here. The other two
    // are plain QObject signals on per-session objects and can be forwarded as they are.
    if (auto* tm = s->todoModel()) {
        connect(tm, &TodoListModel::itemAdded, this, [this, id] { Q_EMIT todosUpdated(id); });
        connect(tm, &TodoListModel::itemRemoved, this, [this, id] { Q_EMIT todosUpdated(id); });
        connect(tm, &TodoListModel::itemUpdated, this, [this, id] { Q_EMIT todosUpdated(id); });
        connect(tm, &TodoListModel::modelReset, this, [this, id] { Q_EMIT todosUpdated(id); });
    }
    if (auto* fc = s->fileChangeTracker())
        connect(fc, &FileChangeTracker::fileChangesUpdated, this,
                [this, id] { Q_EMIT fileChangesUpdated(id); });
    if (auto* tu = s->usageTracker())
        connect(tu, &TokenUsageTracker::usageUpdated, this,
                [this, id] { Q_EMIT tokenUsageUpdated(id); });
}

void AuxChatBridge::forget(const QString& convId)
{
    _convs.remove(convId);
    _order.removeAll(convId);
    _subagentRev.remove(convId);
    _titleAnnounced.remove(convId);
    // The page cannot be showing a tab that is gone; dropping the claim also lets the gate
    // fall back to fail-open until the panel reports its next visible conversation.
    if (_visibleConv == convId) {
        _visibleConv.clear();
        _visibleKnown = false;
    }
}

bool AuxChatBridge::isFrontMost(const QString& convId) const
{
    return !_visibleKnown || convId == _visibleConv;
}

// ── Front-end calls ────────────────────────────────────────────────────────────

QJsonArray AuxChatBridge::listConversations() const
{
    QJsonArray arr;
    for (const auto& id : _order) {
        auto* s = session(id);
        // 只回本工程的会话：切工程后，上一个工程的辅助对话还在它自己的容器里活着，
        // 但右侧面板该显示的是当前工程的那一组。
        if (!s || !_owner || !_owner->isAuxConversationInActiveProject(s))
            continue;
        QJsonObject o;
        o[QStringLiteral("id")] = id;
        o[QStringLiteral("title")] = conversationTitle(s);
        o[QStringLiteral("running")] = s->isRunning();
        o[QStringLiteral("messageCount")] =
            (s->chatManager() && s->chatManager()->history()) ? s->chatManager()->history()->size() : 0;
        o[QStringLiteral("pendingCount")] = s->pendingPromptCount();
        o[QStringLiteral("projectKey")] = s->projectKey();
        arr.append(o);
    }
    return arr;
}

QString AuxChatBridge::createConversation(bool inheritContext)
{
    auto* s = _owner ? _owner->createAuxConversation(inheritContext) : nullptr;
    if (!s)
        return QString();
    adopt(s);
    Q_EMIT conversationsChanged();
    return s->id();
}

void AuxChatBridge::closeConversation(const QString& convId)
{
    auto* s = session(convId);
    if (!s)
        return;
    if (_owner)
        _owner->closeAuxConversation(s);
    forget(convId);
    Q_EMIT conversationsChanged();
}

void AuxChatBridge::setVisibleConversation(const QString& convId)
{
    _visibleConv = convId;
    _visibleKnown = true;
}

QJsonArray AuxChatBridge::getMessages(const QString& convId) const
{
    auto* s = session(convId);
    if (!s || !s->chatManager() || !s->chatManager()->history())
        return QJsonArray();
    return s->chatManager()->history()->messages();
}

QJsonArray AuxChatBridge::getMessagesFrom(const QString& convId, int fromIndex) const
{
    QJsonArray out;
    auto* s = session(convId);
    if (!s || !s->chatManager() || !s->chatManager()->history())
        return out;
    auto* hist = s->chatManager()->history();
    for (int i = qMax(0, fromIndex); i < hist->size(); ++i)
        out.append(hist->at(i));
    return out;
}

QFuture<QString> AuxChatBridge::getMessagesCompressed(const QString& convId) const
{
    auto* s = session(convId);
    if (!s || !s->chatManager() || !s->chatManager()->history())
        return QtConcurrent::run(auxPayloadPool(), [] { return QString(); });
    // Snapshotted here, on the GUI thread: QJsonArray is copy-on-write and this copy only
    // bumps an atomic refcount (O(1)), so the worker gets a buffer that can no longer be
    // mutated in place -- the next append()/removeAt() on the history detaches into a new
    // buffer rather than writing into what the worker is reading. Nothing else is captured,
    // in particular not the session: it may be closed while the encode is running.
    const QJsonArray snapshot = s->chatManager()->history()->messages();
    return QtConcurrent::run(auxPayloadPool(), [snapshot]() -> QString {
        const QByteArray json = QJsonDocument(snapshot).toJson(QJsonDocument::Compact);
        // level 1: the payload is base64 image data, which deflate barely helps but costs a
        // lot of time at higher levels. Same trade-off AIChatRender::getMessagesCompressed
        // makes.
        return QString::fromLatin1(qCompress(json, 1).toBase64());
    });
}

int AuxChatBridge::getMessageCount(const QString& convId) const
{
    auto* s = session(convId);
    if (!s || !s->chatManager() || !s->chatManager()->history())
        return 0;
    return s->chatManager()->history()->size();
}

int AuxChatBridge::getMessagesRevision(const QString& convId) const
{
    auto* s = session(convId);
    if (!s || !s->chatManager() || !s->chatManager()->history())
        return -1;
    return s->chatManager()->history()->version();
}

QJsonObject AuxChatBridge::getSyncBundle(const QString& convId, int sinceCount) const
{
    QJsonObject bundle;
    auto* s = session(convId);
    if (!s || !s->chatManager() || !s->chatManager()->history()) {
        bundle[QStringLiteral("rev")] = -1;
        bundle[QStringLiteral("count")] = 0;
        bundle[QStringLiteral("tailOnly")] = false;
        return bundle;
    }
    auto* hist = s->chatManager()->history();
    const int count = hist->size();
    const bool tailOnly = hist->isTailOnlyGrowth();
    bundle[QStringLiteral("rev")] = hist->version();
    bundle[QStringLiteral("count")] = count;
    bundle[QStringLiteral("tailOnly")] = tailOnly;

    // Tail window (only meaningful while the history is still an unrewritten prefix): start
    // ONE entry back from the synced count so the window covers both a pure append and a
    // streaming rewrite of the last entry. Computing count/from/messages in one synchronous
    // pass removes the check-then-fetch race the store's second flag read used to close --
    // same contract as AIChatRender::getSyncBundle.
    if (tailOnly && sinceCount >= 0 && count >= sinceCount) {
        const int from = qMax(0, qMin(sinceCount, count) - 1);
        QJsonArray tail;
        for (int i = from; i < count; ++i)
            tail.append(hist->at(i));
        bundle[QStringLiteral("from")] = from;
        bundle[QStringLiteral("messages")] = tail;
    }
    return bundle;
}

bool AuxChatBridge::isTailOnlyGrowth(const QString& convId) const
{
    auto* s = session(convId);
    if (!s || !s->chatManager() || !s->chatManager()->history())
        return false;
    return s->chatManager()->history()->isTailOnlyGrowth();
}

void AuxChatBridge::ackTailOnlyGrowth(const QString& convId)
{
    auto* s = session(convId);
    if (s && s->chatManager() && s->chatManager()->history())
        s->chatManager()->history()->ackTailOnlyGrowth();
}

QJsonObject AuxChatBridge::getStreamingState(const QString& convId, int contentFrom,
                                             int thinkingFrom, int toolInputFrom) const
{
    auto* s = session(convId);
    auto* sc = s ? s->streamController() : nullptr;
    QJsonObject o;
    o[QStringLiteral("content")] = packTail(sc ? sc->accumulated() : QString(), contentFrom);
    o[QStringLiteral("thinking")] = packTail(sc ? sc->thinking() : QString(), thinkingFrom);
    o[QStringLiteral("agent")] = QString();
    // Live tool-argument streaming is deliberately not exported here: the accumulator lives
    // on the main render and sharing one instance across conversations would cross-talk.
    // The tool name still reaches the panel through getToolCallStatus()/tool status.
    o[QStringLiteral("toolInput")] = packTail(QString(), toolInputFrom);
    o[QStringLiteral("persona")] = QString();
    return o;
}

QJsonArray AuxChatBridge::getToolCallStatus(const QString& convId) const
{
    auto* s = session(convId);
    return s ? s->pendingToolCalls() : QJsonArray();
}

bool AuxChatBridge::isRunning(const QString& convId) const
{
    auto* s = session(convId);
    return s && s->isRunning();
}

int AuxChatBridge::pendingPromptCount(const QString& convId) const
{
    auto* s = session(convId);
    return s ? s->pendingPromptCount() : 0;
}

QJsonArray AuxChatBridge::pendingPrompts(const QString& convId) const
{
    auto* s = session(convId);
    if (!s) return QJsonArray();
    QJsonArray arr;
    const QQueue<PendingPrompt>& q = s->pendingPrompts();
    for (const PendingPrompt& p : q)
        arr.append(AIChatDialog::pendingPromptRow(p));
    return arr;
}

void AuxChatBridge::movePendingPrompt(const QString& convId, int from, int to)
{
    auto* s = session(convId);
    if (!s) return;
    s->movePendingPrompt(from, to);
    Q_EMIT pendingPromptUpdated(convId);
}

void AuxChatBridge::removePendingPrompt(const QString& convId, int index)
{
    auto* s = session(convId);
    if (!s) return;
    s->removePendingPromptAt(index);
    Q_EMIT pendingPromptUpdated(convId);
}

void AuxChatBridge::setPendingPromptGap(const QString& convId, int index, bool on)
{
    auto* s = session(convId);
    if (!s) return;
    s->setPendingPromptGapAt(index, on);
    // Count unchanged: emit explicitly or the panel keeps showing the row as unscheduled.
    Q_EMIT pendingPromptUpdated(convId);
}

QJsonObject AuxChatBridge::takePendingPrompt(const QString& convId, int index)
{
    auto* s = session(convId);
    if (!s) return QJsonObject();
    if (index < 0 || index >= s->pendingPromptCount()) return QJsonObject();
    PendingPrompt pp = s->takePendingPromptAt(index);
    Q_EMIT pendingPromptUpdated(convId);
    return AIChatDialog::pendingPromptPayload(pp);
}

QJsonArray AuxChatBridge::getAvailableCommands(const QString& convId)
{
    auto* s = session(convId);
    return _owner ? _owner->auxSlashCommands(s) : QJsonArray();
}

QJsonObject AuxChatBridge::getSessionConfig(const QString& convId) const
{
    auto* s = session(convId);
    return _owner ? _owner->auxSessionConfig(s) : QJsonObject();
}

// ── Per-conversation data ──────────────────────────────────────────────────────

QJsonArray AuxChatBridge::getTodos(const QString& convId) const
{
    auto* s = session(convId);
    return (s && s->todoModel()) ? s->todoModel()->toJsonArray() : QJsonArray();
}

void AuxChatBridge::addTodo(const QString& convId, const QString& title, const QString& priority)
{
    if (auto* s = session(convId); s && s->todoModel())
        s->todoModel()->addItem(title, priority);
}

void AuxChatBridge::removeTodo(const QString& convId, const QString& id)
{
    if (auto* s = session(convId); s && s->todoModel())
        s->todoModel()->removeItem(id);
}

void AuxChatBridge::cycleTodoStatus(const QString& convId, const QString& id)
{
    if (auto* s = session(convId); s && s->todoModel())
        s->todoModel()->cycleStatus(id);
}

void AuxChatBridge::clearTodos(const QString& convId)
{
    auto* s = session(convId);
    if (!s || !s->todoModel())
        return;
    // TodoListModel has no clearAll(), and the main chat's own "clear all" loops over
    // removeItem for the same reason: going through the model keeps itemRemoved firing,
    // which is what refreshes both this panel and the main view's copy.
    const QJsonArray todos = s->todoModel()->toJsonArray();
    for (const auto& v : todos) {
        const QString id = v.toObject().value(QStringLiteral("id")).toString();
        if (!id.isEmpty())
            s->todoModel()->removeItem(id);
    }
}

QJsonObject AuxChatBridge::getTokenUsage(const QString& convId) const
{
    auto* s = session(convId);
    if (!s || !s->usageTracker() || !_owner)
        return QJsonObject();
    auto* tracker = s->usageTracker();
    // Same fallback the main chat's tokenUsageRequested applies: the session's own model
    // limit wins, the global config's limit (m_tokenOptConfig) is the last resort.
    const int ctxLimit = s->modelContextLimit() > 0 ? s->modelContextLimit()
                                                    : _owner->tokenContextLimit();
    return AIChatHelper::buildTokenUsageJson(tracker->lastUsage(), tracker->cumulative(),
                                             ctxLimit, s->lastContextBreakdown());
}

QJsonArray AuxChatBridge::getFileChanges(const QString& convId) const
{
    auto* s = session(convId);
    return (s && s->fileChangeTracker()) ? s->fileChangeTracker()->toJsonArrayFiltered()
                                         : QJsonArray();
}

void AuxChatBridge::undoFileChange(const QString& convId, const QString& filePath)
{
    if (auto* s = session(convId); s && s->fileChangeTracker())
        // 一律走 Async 入口（与主桥一致）：远程工程时返回那一刻还没做完，
        // 成败只经 fileChangesUpdated / undoConflictDetected 两个信号回来。
        s->fileChangeTracker()->undoFileChangeAsync(filePath);
}

void AuxChatBridge::acceptFileChange(const QString& convId, const QString& filePath)
{
    if (auto* s = session(convId); s && s->fileChangeTracker())
        s->fileChangeTracker()->acceptFileChange(filePath);
}

void AuxChatBridge::acceptAllFileChanges(const QString& convId)
{
    if (auto* s = session(convId); s && s->fileChangeTracker())
        s->fileChangeTracker()->acceptAllFileChanges();
}

QJsonArray AuxChatBridge::getSubagentDisplays(const QString& convId) const
{
    if (!_owner)
        return QJsonArray();
    return _owner->subagentDisplaysFor(session(convId));
}

int AuxChatBridge::getSubagentDisplaysRevision(const QString& convId) const
{
    return _subagentRev.value(convId, 0);
}

QVariantMap AuxChatBridge::getSubagentHistorySince(const QString& convId, const QString& id,
                                                   int fromVersion) const
{
    QVariantMap out;
    out[QStringLiteral("items")] = QJsonArray();
    out[QStringLiteral("version")] = 0;
    out[QStringLiteral("from")] = 0;
    bool ok = false;
    const quint64 key = id.toULongLong(&ok);
    // The history owner is AIChatDialog and it is not keyed by conversation, so "does this
    // conversation exist" is the only check worth doing here.
    if (!_owner || !ok || !session(convId))
        return out;
    return _owner->subagentHistorySince(key, fromVersion);
}

void AuxChatBridge::sendAttachedImages(const QString& convId, const QString& jsonImages)
{
    if (auto* s = session(convId))
        s->pendingAttachedImages() = QJsonDocument::fromJson(jsonImages.toUtf8()).array();
}

void AuxChatBridge::setConversationModel(const QString& convId, const QString& cfgJson)
{
    auto* s = session(convId);
    if (!s || !_owner)
        return;
    const QJsonObject cfg = QJsonDocument::fromJson(cfgJson.toUtf8()).object();
    _owner->applyAuxConversationModel(s, cfg);
    // 会话头部 chip 显示的模型名随之变化，通知面板重取一次配置。
    Q_EMIT sessionConfigUpdated(convId);
}

void AuxChatBridge::setConversationPermission(const QString& convId, const QString& value)
{
    auto* s = session(convId);
    if (!s)
        return;
    _owner->applyAuxConversationPermission(s, value);
    // Same as setConversationModel: the bottom row's permission chip reads the session
    // snapshot, and nothing else would tell the panel it moved.
    Q_EMIT sessionConfigUpdated(convId);
}

void AuxChatBridge::optimizePrompt(const QString& convId, const QString& requestId,
                                   const QString& input)
{
    auto* s = session(convId);
    // 归属核对：请求必须既属于本桥名下的会话，又带着本桥的 reqId 前缀，
    // 主聊天那一路（前缀不是 "aux|"）不会被误当成本桥的请求。
    if (!s || !_owner || !requestId.startsWith(QLatin1String(kOptimizeRequestPrefix())))
        return;
    _owner->requestPromptOptimizeFor(s, requestId, input);
}

void AuxChatBridge::cancelPromptOptimize()
{
    if (_owner)
        _owner->cancelPromptOptimize();
}

void AuxChatBridge::transcribeAudio(const QString& convId, const QString& audioBase64,
                                    const QString& mimeType)
{
    if (!_owner || !session(convId))
        return;
    // 转写要走网络：期间标签可能已被关闭，前端对未知 convId 的 patch 是 no-op，
    // 所以这里只回传 id，不用再回头看 _convs。
    const QString id = convId;
    _owner->transcribeAudioFor(audioBase64, mimeType, [this, id](const QString& text) {
        Q_EMIT transcribeResult(id, text);
    });
}

void AuxChatBridge::sendMessage(const QString& convId, const QString& text,
                                const QString& displaySegmentsJson)
{
    if (auto* s = session(convId))
        _owner->submitAuxMessage(s, text, displaySegmentsJson);
}

void AuxChatBridge::stopMessage(const QString& convId)
{
    if (auto* s = session(convId))
        _owner->submitAuxStop(s);
}

void AuxChatBridge::cancelCurrentPending(const QString& convId)
{
    if (auto* s = session(convId))
        _owner->submitAuxCancelPending(s, false);
}

void AuxChatBridge::cancelAllPending(const QString& convId)
{
    if (auto* s = session(convId))
        _owner->submitAuxCancelPending(s, true);
}

void AuxChatBridge::sendPendingNow(const QString& convId, int index)
{
    if (auto* s = session(convId))
        _owner->submitAuxSendPendingNow(s, index);
}

void AuxChatBridge::executeCommand(const QString& convId, const QString& commandName)
{
    if (auto* s = session(convId))
        _owner->submitAuxCommand(s, commandName);
}

void AuxChatBridge::copyToClipboard(const QString& text)
{
    if (!text.isEmpty())
        QGuiApplication::clipboard()->setText(text);
}

// ── Back-end pushes ────────────────────────────────────────────────────────────

void AuxChatBridge::notifyConversationsChanged()
{
    Q_EMIT conversationsChanged();
}

void AuxChatBridge::notifyMessagesUpdated(const QString& convId)
{
    Q_EMIT messagesUpdated(convId);
    // The tab caption comes from the first user message (conversationTitle), so it is empty
    // at creation and only becomes available once that message has landed. Announcing it
    // here -- once per conversation -- is what turns "Auxiliary conversation 2" into the
    // user's own words without re-listing on every push (a list call per push would be a
    // round trip for all six tabs at the stream rate).
    if (!_titleAnnounced.contains(convId) && !conversationTitle(session(convId)).isEmpty()) {
        _titleAnnounced.insert(convId);
        notifyConversationsChanged();
    }
}

void AuxChatBridge::notifyStreamingUpdate(const QString& convId)
{
    // Per-frame: 20 Hz for every running conversation, dropped by the page the moment it is
    // not the visible tab. Skipped here instead, which is where the cost actually is.
    if (!isFrontMost(convId))
        return;
    Q_EMIT streamingUpdate(convId);
}

void AuxChatBridge::notifyPendingPromptUpdated(const QString& convId)
{
    Q_EMIT pendingPromptUpdated(convId);
}

void AuxChatBridge::notifyCompleted(const QString& convId, const QString& reason)
{
    Q_EMIT completedUpdated(convId, reason);
}

void AuxChatBridge::notifyStreamError(const QString& convId, const QString& message)
{
    Q_EMIT streamErrorOccurred(convId, message);
}

void AuxChatBridge::setRunning(const QString& convId, bool running)
{
    Q_EMIT runningChanged(convId, running);
}

void AuxChatBridge::setPendingPromptCount(const QString& convId, int count)
{
    Q_UNUSED(count);
    Q_EMIT pendingPromptUpdated(convId);
}

void AuxChatBridge::notifyTodosUpdated(const QString& convId)
{
    if (_convs.contains(convId))
        Q_EMIT todosUpdated(convId);
}

void AuxChatBridge::notifyTokenUsageUpdated(const QString& convId)
{
    if (_convs.contains(convId))
        Q_EMIT tokenUsageUpdated(convId);
}

void AuxChatBridge::notifyFileChangesUpdated(const QString& convId)
{
    if (_convs.contains(convId))
        Q_EMIT fileChangesUpdated(convId);
}

void AuxChatBridge::notifySubagentDisplaysUpdated(const QString& convId)
{
    if (!_convs.contains(convId))
        return;
    // Bump before emitting so the panel's revision guard sees a value that differs from the
    // one it read at fetch time even if two pushes land back to back. The bump happens even
    // when the push is skipped, so a tab that becomes visible afterwards still sees a
    // revision it has not fetched.
    ++_subagentRev[convId];
    // Second per-frame path (10 Hz per running subagent while one is live); the page drops
    // it for any tab it is not showing, and catching up on becoming visible is one pull.
    if (!isFrontMost(convId))
        return;
    Q_EMIT subagentDisplaysUpdated(convId);
}
