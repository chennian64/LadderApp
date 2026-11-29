#ifndef AUXCHATBRIDGE_H
#define AUXCHATBRIDGE_H

#include <QFuture>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QObject>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QVariantMap>

#include "MVAIChat_global.h"
// 完整类型而非前置声明：下面用 QPointer<ChatSession> 存会话，而 QPointer 在类实例化时
// 就要 std::is_base_of<QObject, T>（前置声明会让它直接编不过）。
#include "ChatSession.h"

class AIChatDialog;

// Data backend for the auxiliary conversation panel (the right-hand panel's addable tabs).
//
// Registered on the page's QWebChannel under "mvAuxChatBridge" (see
// AIChatDialog::initAuxChatBridge). One object serves *all* auxiliary conversations,
// addressed by convId, and that is a deliberate constraint rather than a simplification:
// QWebChannel object names have to be registered before the page finishes loading, while
// auxiliary conversations are created and destroyed at runtime -- a dynamically registered
// object never reaches the front end, because qwebchannel.js only handles signal/response/
// propertyUpdate messages and would log the late init as invalid.
//
// The conversations themselves are ordinary ChatSession objects with isEphemeral() set, so
// history, streaming, tool dispatch, compaction and rewind all reuse the existing
// per-session machinery. Only the *front end push* is new: a background session's live
// updates are currently dropped on purpose, so this bridge is the one that receives them
// instead (see AIChatDialog::routeStreamingUpdate / routeMessagesUpdated).
class MVAICHAT_EXPORT AuxChatBridge : public QObject
{
    Q_OBJECT
public:
    explicit AuxChatBridge(AIChatDialog* owner, QObject* parent = nullptr);

    /// True when the session belongs to this bridge (used by AIChatDialog's push routing).
    bool owns(const ChatSession* s) const;

    /// The conversation ids owned by the bridge, in creation order. Project-independent:
    /// the front end filters by the active project, so switching projects cannot strand
    /// conversations that are still alive in their own container.
    QStringList conversationIds() const;

    // ── Front-end calls (QWebChannel invokables) ────────────────────────────────

    /// Tab list payload: [{id, title, running, messageCount, pendingCount}]
    Q_INVOKABLE QJsonArray listConversations() const;
    /// Creates a conversation and returns its id (empty string on failure). Does not
    /// touch the active session -- the main chat keeps showing whatever it showed.
    /// inheritContext = true seeds it with the active session's live context (optional
    /// opening mode; see AIChatDialog::inheritAuxContext).
    Q_INVOKABLE QString createConversation(bool inheritContext);
    /// Stops the conversation's stream and destroys the session.
    Q_INVOKABLE void closeConversation(const QString& convId);

    /// Reports which tab is on screen: '' means none (another page selected, the panel
    /// collapsed or unmounted). The Qt side throttles *every* running conversation's stream
    /// straight onto the channel (20 Hz) and each running subagent's head (10 Hz), and the
    /// page drops the ones belonging to a tab it is not showing -- so without this a
    /// six-tab session paid for six streams nobody was rendering. Only those two per-frame
    /// paths are gated; status and data pushes stay unconditional so a background tab's
    /// spinner and caption keep working.
    Q_INVOKABLE void setVisibleConversation(const QString& convId);

    Q_INVOKABLE QJsonArray getMessages(const QString& convId) const;
    /// Same payload as getMessages, but qCompress(level 1) + base64 -- the same transport
    /// AIChatRender::getMessagesCompressed uses. Auxiliary histories inline their images as
    /// data URLs (an ephemeral session never spills to disk, see ChatSession::sendMessage),
    /// so a full pull of a screenshot-bearing conversation is megabytes.
    ///
    /// The whole encode (toJson -> qCompress -> base64 -> Latin-1) runs on auxPayloadPool.
    /// It used to run inside the invokable, i.e. on the GUI thread, for as long as a
    /// megabyte-level deflate plus a 2x-widening Latin-1 conversion take -- and this is the
    /// entry point a first hydrate, a rewind or an inherited context all fall back to.
    /// QWebChannel defers the response until the future finishes (Qt 6 documents this), so
    /// the page awaits the same promise as before and no protocol change is needed.
    Q_INVOKABLE QFuture<QString> getMessagesCompressed(const QString& convId) const;
    Q_INVOKABLE QJsonArray getMessagesFrom(const QString& convId, int fromIndex) const;
    Q_INVOKABLE int getMessageCount(const QString& convId) const;
    Q_INVOKABLE int getMessagesRevision(const QString& convId) const;
    /// {rev, count, tailOnly, from?, messages?} -- the same bundled snapshot
    /// AIChatRender::getSyncBundle returns, addressed by convId. One crossing instead of
    /// the four the store's pullMessages used to chain (isTailOnlyGrowth ->
    /// getMessageCount -> getMessagesFrom -> isTailOnlyGrowth), plus the separate
    /// getMessagesRevision read. `sinceCount` is the store's synced entry count; pass -1
    /// for the scalars only (no tail window).
    Q_INVOKABLE QJsonObject getSyncBundle(const QString& convId, int sinceCount) const;
    Q_INVOKABLE bool isTailOnlyGrowth(const QString& convId) const;
    Q_INVOKABLE void ackTailOnlyGrowth(const QString& convId);

    /// {content:{total,text}, thinking:{total,text}, toolInput:{total,text}} -- same tail shape
    /// as AIChatRender::getStreamingState, so the shared front-end incremental merge applies
    /// unchanged. `toolInput` is always empty: its accumulator lives on the main render and
    /// sharing one instance across conversations would cross-talk. `from` is an offset into
    /// the accumulated buffer; an out-of-range value means "send me everything".
    Q_INVOKABLE QJsonObject getStreamingState(const QString& convId, int contentFrom,
                                             int thinkingFrom, int toolInputFrom) const;
    Q_INVOKABLE QJsonArray getToolCallStatus(const QString& convId) const;
    Q_INVOKABLE bool isRunning(const QString& convId) const;
    Q_INVOKABLE int pendingPromptCount(const QString& convId) const;
    /// Pending queue rows of this conversation, in send order: [{text, imageCount}].
    /// Same thin payload as AIChatRender::pendingPrompts -- no image dataUrl, because a
    /// queued entry may carry megabytes and the list is re-read on every queue push.
    Q_INVOKABLE QJsonArray pendingPrompts(const QString& convId) const;
    /// Reorder / drop within this conversation's queue. Unlike the main chat's counterparts
    /// these resolve the session by convId, so acting on a background tab cannot disturb the
    /// active conversation. Each emits pendingPromptUpdated for the panel to re-read rows.
    Q_INVOKABLE void movePendingPrompt(const QString& convId, int from, int to);
    Q_INVOKABLE void removePendingPrompt(const QString& convId, int index);
    /// Flag row `index` for injection at the next model-call gap (`on`), or put it back on
    /// the default "wait for [Done]" schedule. Addressed by convId like the rest: the tab
    /// the button was clicked in is not necessarily the active session.
    Q_INVOKABLE void setPendingPromptGap(const QString& convId, int index, bool on);
    /// Pull row `index` out of this conversation's queue and return
    /// {text, displaySegments, images} for restoring into the panel's composer.
    Q_INVOKABLE QJsonObject takePendingPrompt(const QString& convId, int index);
    /// Slash command catalogue with availability evaluated against *this* conversation.
    Q_INVOKABLE QJsonArray getAvailableCommands(const QString& convId);
    /// {model, thinkingMode, chatMode, agent, projectDir, permission} -- the panel's chips
    /// and its bottom-row dropdowns.
    Q_INVOKABLE QJsonObject getSessionConfig(const QString& convId) const;

    // ── Per-conversation data: todos, token usage, file changes, subagents ────────
    //
    // All of it already lives on the ChatSession (TodoListModel / TokenUsageTracker /
    // FileChangeTracker) or on AIChatDialog keyed by owner session (the subagent displays).
    // The bridge is only the "addressable by convId" view of it: the main chat's own
    // AIChatRender counterparts all read the *active* session, which is exactly why a panel
    // that must not disturb the main chat cannot reuse them.

    /// Todo list of this conversation, in TodoListModel::toJsonArray shape.
    Q_INVOKABLE QJsonArray getTodos(const QString& convId) const;
    Q_INVOKABLE void addTodo(const QString& convId, const QString& title, const QString& priority);
    Q_INVOKABLE void removeTodo(const QString& convId, const QString& id);
    Q_INVOKABLE void cycleTodoStatus(const QString& convId, const QString& id);
    /// Drops every todo this conversation owns -- the panel's "clear all".
    Q_INVOKABLE void clearTodos(const QString& convId);

    /// Same payload shape as AIChatRender::getTokenUsage (AIChatHelper::buildTokenUsageJson),
    /// read from this conversation's own tracker, context limit and breakdown.
    Q_INVOKABLE QJsonObject getTokenUsage(const QString& convId) const;

    /// Files this conversation's tools changed, minus the already-accepted ones
    /// (toJsonArrayFiltered -- the same filter the main bar applies).
    Q_INVOKABLE QJsonArray getFileChanges(const QString& convId) const;
    Q_INVOKABLE void undoFileChange(const QString& convId, const QString& filePath);
    Q_INVOKABLE void acceptFileChange(const QString& convId, const QString& filePath);
    Q_INVOKABLE void acceptAllFileChanges(const QString& convId);

    /// Subagent cards owned by this conversation. Only the display heads are returned
    /// (agent / persona / live state / summary + a history version); each transcript is then
    /// pulled incrementally through getSubagentHistorySince, as in the main chat.
    Q_INVOKABLE QJsonArray getSubagentDisplays(const QString& convId) const;
    /// Monotonic per-conversation counter bumped on every push, so the panel can skip a
    /// refetch that would return what it already has.
    Q_INVOKABLE int getSubagentDisplaysRevision(const QString& convId) const;
    /// {items, version, from} for one subagent transcript -- the same protocol as
    /// AIChatRender::getSubagentHistorySince. `id` is the subagent session key.
    Q_INVOKABLE QVariantMap getSubagentHistorySince(const QString& convId, const QString& id,
                                                    int fromVersion) const;

    /// Queues images for this conversation's next send. jsonImages is the same
    /// [{filename, mime, dataUrl}] JSON string the main composer hands to
    /// AIChatRender::sendAttachedImages; it lands in the session's own
    /// pendingAttachedImages(), which ChatSession::sendMessage turns into content blocks
    /// (inlined for ephemeral sessions, spilled to a per-chat folder otherwise).
    Q_INVOKABLE void sendAttachedImages(const QString& convId, const QString& jsonImages);

    /// Model / directory permission of *this* conversation. Both are per-session fields on
    /// the Qt side; the auxiliary panel writes them here rather than through the main
    /// chat's setConfig path, which targets the active session and, for most keys, the
    /// global config mirror as well.
    /// cfgJson: {modelName, apiUrl, apiKey, apiType, model, thinkingMode} as a JSON string
    /// -- same shape of argument as sendMessage's displaySegments, and deliberately a
    /// string rather than a QJsonObject: every parameter of an invokable has to survive
    /// QWebChannel's metatype marshalling, and the JSON-string form is the one already
    /// proven end to end here.
    Q_INVOKABLE void setConversationModel(const QString& convId, const QString& cfgJson);
    /// '' = ask every time, otherwise one of the outsideDirPermission values.
    Q_INVOKABLE void setConversationPermission(const QString& convId, const QString& value);

    /// Prompt polish. requestId is opaque and echoed on the result signal: the panel
    /// prefixes it with its own conversation id (see kOptimizeRequestPrefix) so a reply
    /// lands in the panel that asked for it, instead of the main composer -- which is
    /// permanently subscribed to the render-level optimize signal that carries no id.
    Q_INVOKABLE void optimizePrompt(const QString& convId, const QString& requestId, const QString& input);
    Q_INVOKABLE void cancelPromptOptimize();
    /// Dictation. Same reasoning as optimizePrompt: the render-level transcription result
    /// has no conversation id, so a panel recording through it would paste into the main
    /// input box.
    Q_INVOKABLE void transcribeAudio(const QString& convId, const QString& audioBase64,
                                     const QString& mimeType);

    Q_INVOKABLE void sendMessage(const QString& convId, const QString& text,
                                const QString& displaySegmentsJson);
    Q_INVOKABLE void stopMessage(const QString& convId);
    Q_INVOKABLE void cancelCurrentPending(const QString& convId);
    Q_INVOKABLE void cancelAllPending(const QString& convId);
    Q_INVOKABLE void sendPendingNow(const QString& convId, int index);
    Q_INVOKABLE void executeCommand(const QString& convId, const QString& commandName);
    Q_INVOKABLE void copyToClipboard(const QString& text);

    // ── Back-end pushes (called by AIChatDialog while a conversation is in context) ──

    void notifyConversationsChanged();
    void notifyMessagesUpdated(const QString& convId);
    void notifyStreamingUpdate(const QString& convId);
    void notifyPendingPromptUpdated(const QString& convId);
    void notifyCompleted(const QString& convId, const QString& reason);
    void notifyStreamError(const QString& convId, const QString& message);
    void setRunning(const QString& convId, bool running);
    void setPendingPromptCount(const QString& convId, int count);
    void notifyTodosUpdated(const QString& convId);
    void notifyTokenUsageUpdated(const QString& convId);
    void notifyFileChangesUpdated(const QString& convId);
    /// Bumps this conversation's revision before emitting, so a listener can batch by
    /// revision instead of pulling on every single push.
    void notifySubagentDisplaysUpdated(const QString& convId);

    /// Request-id prefix the front end must use for optimizePrompt: "aux|<convId>|".
    /// AIChatDialog cannot remember which conversation a polish request came from (its
    /// layout is frozen -- no new data member), so the origin travels inside the id.
    static const char* kOptimizeRequestPrefix() { return "aux|"; }

Q_SIGNALS:
    void conversationsChanged();
    void messagesUpdated(const QString& convId);
    void streamingUpdate(const QString& convId);
    void pendingPromptUpdated(const QString& convId);
    void runningChanged(const QString& convId, bool running);
    void completedUpdated(const QString& convId, const QString& reason);
    void streamErrorOccurred(const QString& convId, const QString& message);
    /// Polish result, delivered only to the conversation the request id names.
    void promptOptimizeResult(const QString& convId, const QString& requestId, const QString& text);
    void promptOptimizeFailed(const QString& convId, const QString& requestId, const QString& error);
    /// Dictation result, likewise scoped to one conversation.
    void transcribeResult(const QString& convId, const QString& text);
    /// Per-conversation data changed; the panel refetches only the named slice. Unlike the
    /// main chat -- whose equivalents are global signals about the active session -- these
    /// carry the conversation id, because several tabs can be alive at once.
    void todosUpdated(const QString& convId);
    void tokenUsageUpdated(const QString& convId);
    void fileChangesUpdated(const QString& convId);
    void subagentDisplaysUpdated(const QString& convId);
    /// Model / thinking level / directory permission of one conversation changed; the panel
    /// answers by refetching getSessionConfig alone. setConversationModel and
    /// setConversationPermission emit this, and the former used to emit messagesUpdated --
    /// but messagesUpdated now only pulls the history, so the model and permission chips
    /// would keep showing their previous value after a change made in the panel.
    void sessionConfigUpdated(const QString& convId);

private:
    /// Resolved session for a conversation id; nullptr once the session is gone.
    ChatSession* session(const QString& convId) const;
    /// Attaches the conversation to the bridge's own bookkeeping and connects the
    /// per-session signals that keep the panel's running/pending state honest.
    void adopt(ChatSession* s);
    void forget(const QString& convId);
    /// True when the page is showing this conversation's tab -- or has not reported one yet,
    /// in which case everything is treated as front-most (see _visibleKnown). Gates the two
    /// per-frame pushes only: streamingUpdate and subagentDisplaysUpdated.
    bool isFrontMost(const QString& convId) const;

    AIChatDialog* _owner{nullptr};
    QHash<QString, QPointer<ChatSession>> _convs;
    QStringList _order;   // creation order, so tabs never reshuffle
    /// Per-conversation subagent push counter (see getSubagentDisplaysRevision).
    QHash<QString, int> _subagentRev;
    /// The tab the page reports as on screen ('' when it reports none). _visibleKnown
    /// distinguishes "the page has not told us yet" from "the page told us nothing is on
    /// screen", which keeps the per-frame gate fail-open: before the first notification
    /// everything is pushed exactly as it was, so a page that never reports cannot end up
    /// muting a live stream.
    QString _visibleConv;
    bool _visibleKnown{false};
    /// Conversations whose caption has already been announced. The caption is derived from
    /// the first user message, so it only appears once that has landed in the history; a
    /// one-shot announcement per conversation is what keeps this off the push rate.
    QSet<QString> _titleAnnounced;
};

#endif // AUXCHATBRIDGE_H
