#pragma once

#include <QJsonArray>
#include <QJsonObject>
#include <QString>

// ─────────────────────────────────────────────────────────────────────────────
// Provider-neutral ("canonical") message format
//
// Chat history is persisted in ONE canonical shape, independent of which
// provider (apiType) happens to be active. Every provider converts canonical
// history into its own wire format at request time, so switching models
// mid-conversation can no longer drop or corrupt the conversation.
//
// Canonical shape (mirrors OpenAI chat/completions, the common denominator):
//   user:      {"role":"user", "content": "<text>" | [{"type":"text",...},
//                                                     {"type":"image_url",...}]}
//   assistant: {"role":"assistant", "content":"<text>", "reasoning_content":"...",
//               "tool_calls":[{"id":"call_x","type":"function",
//                              "function":{"name":"...","arguments":"{...}"}}]}
//   tool:      {"role":"tool", "tool_call_id":"call_x", "content":"<text>"}
//
// Display-only fields (timestamp / timing / displayType / displaySummary /
// _mcp_images / ...) ride along untouched — they are stripped at request time
// by each provider's normalizeMessages.
//
// Representations understood on input (all normalized to the canonical form):
//   - nested tool_calls            {id, type:"function", function:{name, arguments}}
//   - flat tool_calls (Responses)  {id|call_id, type:"function_call", name, arguments}
//   - hybrid tool_calls            flat + a partial function:{arguments} object
//   - assistant "output" array     [{type:"function_call", call_id, name, arguments}]
//   - tool results                 {role:"tool", tool_call_id, content} or
//                                  {type:"function_call_output", call_id, output}
//
// NOT in scope (passed through byte-identical): Anthropic-native assistant
// messages (content arrays holding thinking/text/tool_use blocks). Converting
// those would drop Anthropic thinking-block signatures, so they stay in their
// own dialect — the same limitation that exists today.
//
// All functions are pure and idempotent:
// canonicalizeHistoryMessage(canonicalizeHistoryMessage(m)) == canonicalizeHistoryMessage(m)
// ─────────────────────────────────────────────────────────────────────────────
namespace MessageCanonical {

    /// Normalize one tool-call item into the canonical nested form.
    /// Returns a null object when the item carries neither an id nor a name
    /// (nothing left to pair or display).
    QJsonObject canonicalizeToolCall(const QJsonObject& tc);

    /// Normalize an array of tool-call items, dropping unusable entries and
    /// de-duplicating by call id (Responses history stores the same calls in
    /// both "output" and "tool_calls").
    QJsonArray canonicalizeToolCalls(const QJsonArray& calls);

    /// Normalize one history message. Non OpenAI-family messages (user /
    /// system / Anthropic content-block messages) are returned unchanged.
    QJsonObject canonicalizeHistoryMessage(const QJsonObject& msg);

    /// Normalize a whole history array (load-time migration / batch rewrite).
    QJsonArray canonicalizeHistory(const QJsonArray& messages);

    /// True when canonicalizeHistoryMessage(msg) would alter the message.
    /// Lets callers skip needless history rewrites (each setMessages() bumps the
    /// revision and forces a full frontend re-pull).
    bool needsCanonicalization(const QJsonObject& msg);

} // namespace MessageCanonical
