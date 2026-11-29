#include "MessageCanonical.h"

#include <QMap>

namespace MessageCanonical {

namespace {

const QLatin1String kRoleTool("tool");
const QLatin1String kRoleAssistant("assistant");
const QLatin1String kTypeFunctionCall("function_call");
const QLatin1String kTypeFunctionCallOutput("function_call_output");
const QLatin1String kKeyFunction("function");
const QLatin1String kKeyName("name");
const QLatin1String kKeyArguments("arguments");
const QLatin1String kKeyId("id");
const QLatin1String kKeyCallId("call_id");
const QLatin1String kKeyType("type");
const QLatin1String kKeyContent("content");
const QLatin1String kKeyOutput("output");
const QLatin1String kKeyToolCallId("tool_call_id");

} // namespace

QJsonObject canonicalizeToolCall(const QJsonObject& tc)
{
    // Accept nested ({function:{name, arguments}}), flat Responses
    // ({name, arguments} at top level) and the hybrid shape the tool-execution
    // loop produces (flat fields plus a partial function object carrying only
    // arguments). Preference order for each field: nested first, flat second —
    // the nested side is the authoritative OpenAI shape, the flat side is what
    // the Responses stream emits.
    const QJsonObject func = tc.value(kKeyFunction).toObject();
    QString name = func.value(kKeyName).toString();
    if (name.isEmpty())
        name = tc.value(kKeyName).toString();
    QString args = func.value(kKeyArguments).toString();
    if (args.isEmpty())
        args = tc.value(kKeyArguments).toString();
    QString id = tc.value(kKeyId).toString();
    if (id.isEmpty())
        id = tc.value(kKeyCallId).toString();
    if (id.isEmpty() && name.isEmpty())
        return QJsonObject();  // unusable: nothing to pair or display

    QJsonObject fn;
    fn[kKeyName] = name;
    fn[kKeyArguments] = args;
    QJsonObject out;
    out[kKeyId] = id;
    out[kKeyType] = QStringLiteral("function");
    out[kKeyFunction] = fn;
    return out;
}

QJsonArray canonicalizeToolCalls(const QJsonArray& calls)
{
    // De-duplicate by call id: the Responses provider persists the same calls
    // under both "output" and "tool_calls", and a call may legitimately appear
    // twice across those carriers. First occurrence wins; a later entry only
    // fills in fields the first one lacked.
    QJsonArray result;
    QMap<QString, int> indexById;
    for (const auto& v : calls) {
        const QJsonObject c = canonicalizeToolCall(v.toObject());
        if (c.isEmpty())
            continue;
        const QString id = c.value(kKeyId).toString();
        if (!id.isEmpty()) {
            const auto it = indexById.constFind(id);
            if (it != indexById.constEnd()) {
                QJsonObject prev = result.at(*it).toObject();
                const QJsonObject prevFn = prev.value(kKeyFunction).toObject();
                const QJsonObject newFn = c.value(kKeyFunction).toObject();
                if (prevFn.value(kKeyName).toString().isEmpty()
                    && !newFn.value(kKeyName).toString().isEmpty()) {
                    prev[kKeyFunction] = newFn;
                    result.replace(*it, prev);
                }
                continue;
            }
            indexById.insert(id, result.size());
        }
        result.append(c);
    }
    return result;
}

QJsonObject canonicalizeHistoryMessage(const QJsonObject& msg)
{
    const QString type = msg.value(kKeyType).toString();
    const QString role = msg.value("role").toString();

    // ── Tool results ────────────────────────────────────────────────────────
    // Canonical / OpenAI / Anthropic storage: {role:"tool", tool_call_id, content}
    // Responses native:  {type:"function_call_output", call_id, output}
    // Responses hybrid:  both carriers in one object (buildToolResult writes
    //                    type/call_id/output for the API and role/tool_call_id/
    //                    content for the frontend).
    if (role == kRoleTool || type == kTypeFunctionCallOutput) {
        QString id = msg.value(kKeyToolCallId).toString();
        if (id.isEmpty())
            id = msg.value(kKeyCallId).toString();
        QString content = msg.value(kKeyContent).toString();
        if (content.isEmpty())
            content = msg.value(kKeyOutput).toString();
        QJsonObject out = msg;  // keep every display field (timestamp, displaySummary, _mcp_images, ...)
        out.remove(kKeyType);
        out.remove(kKeyCallId);
        out.remove(kKeyOutput);
        out[QStringLiteral("role")] = QStringLiteral("tool");
        out[kKeyToolCallId] = id;
        out[kKeyContent] = content;
        return out;
    }

    // ── Only OpenAI-family assistant messages carry native tool shapes ──────
    // user / system / Anthropic content-block messages pass through untouched.
    if (role != kRoleAssistant)
        return msg;

    // Collect every native tool-call carrier into one array, then canonicalize.
    // NOTE: append items one by one — QJsonArray has no array+array operator
    // (Qt 6 only defines operator+(const QJsonValue&), which would append the
    // whole right-hand array as a single value).
    QJsonArray raw;
    if (msg.contains("tool_calls"))
        raw = msg.value("tool_calls").toArray();
    if (msg.contains(kKeyOutput)) {
        // Responses "output" array: function_call items only — reasoning /
        // message items are not tool calls and must not be folded in.
        for (const auto& v : msg.value(kKeyOutput).toArray()) {
            const QJsonObject it = v.toObject();
            const QString t = it.value(kKeyType).toString();
            if (!t.isEmpty() && t != kTypeFunctionCall)
                continue;
            raw.append(it);
        }
    }
    const QJsonArray calls = canonicalizeToolCalls(raw);
    if (calls.isEmpty() && !msg.contains(kKeyOutput))
        return msg;  // plain text assistant message: nothing to do

    QJsonObject out = msg;
    out.remove(kKeyOutput);
    out.remove(kKeyToolCallId);
    if (calls.isEmpty())
        out.remove("tool_calls");  // output existed but held no calls
    else
        out["tool_calls"] = calls;
    return out;
}

QJsonArray canonicalizeHistory(const QJsonArray& messages)
{
    QJsonArray result;
    for (const auto& v : messages)
        result.append(canonicalizeHistoryMessage(v.toObject()));
    return result;
}

bool needsCanonicalization(const QJsonObject& msg)
{
    return canonicalizeHistoryMessage(msg) != msg;
}

} // namespace MessageCanonical
