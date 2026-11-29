#ifndef CONTEXTBUDGET_H
#define CONTEXTBUDGET_H
#include <QJsonArray>
#include <QString>
#include "MVAIChat_global.h"

class ChatSession;
class TokenUsageTracker;

/// Single source of truth for "how big is the next request".
///
/// ZCode has exactly one entry point for this (`estimateCurrentModelInputTokens`,
/// runtime/methods/compact.ts): the compaction decision, the preflight check and the UI
/// reading all call it, so the three consumers can never disagree. Here they used to be
/// three separate formulas - api+delta in maybeAutoCompact, a second hand-rolled copy of
/// the same idea in the payload-builder thread, and a pure estimate after compaction -
/// which is why the diagnostic log could print two numbers that contradict each other.
///
/// The rule every consumer shares:
///   current = provider prompt_tokens (measured) + estimate of the messages appended
///             since that reading was taken
/// and only when no fresh reading exists does it fall back to a whole-history estimate
/// plus system prompt / tool definitions.
///
/// The measured half is a snapshot of **the previous request**; the estimate half exists
/// because everything appended afterwards (a 480 KB screenshot is ~440K tokens on this
/// gateway) is invisible to it. ZCode draws the same line in the same place.
namespace ContextBudget {

/// GUI-thread snapshot of the per-session state. Plain ints on purpose: the payload is
/// built on a worker thread, which must not touch QObject.
struct Snapshot {
    int apiTokens{0};    ///< provider prompt_tokens; 0 = no usable reading
    int anchorCount{-1}; ///< message index the reading already covers; -1 = unknown
    int systemTokens{0}; ///< system prompt + tool definitions (fallback basis only)
    bool stale{false};   ///< reading exists but predates the current compaction point
};

struct Reading {
    int current{0};  ///< the number to compare against the compaction line
    int api{0};
    int delta{0};    ///< estimate of the messages appended after `api` was measured
    int estimate{-1}; ///< whole-history estimate; -1 = skipped (fresh API reading exists)
    int images{-1};   ///< image payload share of `estimate`; -1 = not computed
    int system{0};
    int anchor{-1};
    bool anchorOutOfRange{false};
    bool apiUsed{false};
    bool stale{false};

    /// One-line breakdown for logs: which half contributed what, and on which basis.
    QString logSuffix() const;
};

/// Snapshot the session's tracker + anchor. Must run on the GUI thread.
/// `fallbackTracker` is only used when the session owns no tracker yet (pre-showDialog);
/// in every normal path it is the same object, and the session's stale flag still wins.
Snapshot snapshotFor(const ChatSession* session,
                     const TokenUsageTracker* fallbackTracker = nullptr);

/// Pure and thread-safe: safe to call from the payload-builder thread.
Reading compute(const QJsonArray& messages, const Snapshot& snapshot);

/// Record the message count of the payload just built. The count is only a *candidate*;
/// it becomes the anchor once a reading actually arrives (see noteUsageReading) - a build
/// that is cancelled or times out never reaches the provider, and advancing the anchor on
/// it would silently under-count the next delta.
void notePayloadBuilt(ChatSession* session, int messageCount);

/// A real usage reading arrived: promote the last built payload's count to be the anchor.
/// Must be called next to ChatSession::noteUsageReading (same hook, same moment).
void noteUsageReading(ChatSession* session);

/// A reading was written by the app itself rather than measured (post-compaction refresh,
/// where lastUsage.promptTokens is replaced by an estimate of the compacted history).
/// The anchor must move with it: that number describes exactly `messageCount` messages, so
/// leaving the previous anchor in place would count the tail twice the moment the reading
/// stops being flagged stale.
void noteSyntheticReading(ChatSession* session, int messageCount);

} // namespace ContextBudget

#endif // CONTEXTBUDGET_H
