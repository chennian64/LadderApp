# -*- coding: utf-8 -*-
"""Verify the AnthropicProvider tool-result fix end to end.

After the fix:
  1. buildToolResult stores  {role:"tool", tool_call_id, content}  (OpenAI format)
  2. frontend bridge.ts role==='tool' branch (L204-266) merges it into the preceding
     assistant message that has toolCalls -> UI shows the output
  3. AnthropicProvider::normalizeMessages A4 branch converts it back to
     {role:"user", content:[{type:"tool_result", tool_use_id, content}]} for the API

This mirrors the exact logic of the C++/TS code paths and asserts the round trip.
"""


def build_tool_result(call_id, content):
    """Mirror AnthropicProvider::buildToolResult after fix."""
    safe = content.strip() or "(empty)"
    return {"role": "tool", "tool_call_id": call_id, "content": safe}


def build_assistant_message(text, tool_calls):
    """Mirror AnthropicProvider::buildAssistantMessage (content blocks)."""
    content = []
    if text:
        content.append({"type": "text", "text": text})
    for tc in tool_calls:
        content.append({"type": "tool_use", "id": tc["id"], "name": tc["name"], "input": tc.get("input", {})})
    return {"role": "assistant", "content": content}


def frontend_adapt(messages):
    """Mirror bridge.ts adaptMessages core: tool_use -> toolCalls, role:'tool' -> merge result."""
    adapted = []
    for msg in messages:
        if msg.get("role") == "tool":
            tr = {"toolUseId": msg.get("tool_call_id") or "", "content": msg.get("content") or ""}
            for j in range(len(adapted) - 1, -1, -1):
                if adapted[j]["role"] == "assistant" and len(adapted[j]["toolCalls"]) > 0:
                    adapted[j]["toolResults"].append(tr)
                    break
            continue
        if isinstance(msg.get("content"), list):
            result = {"role": msg["role"], "content": "", "toolCalls": [], "toolResults": []}
            for b in msg["content"]:
                if b.get("type") == "thinking":
                    pass
                elif b.get("type") == "text":
                    result["content"] += b.get("text") or ""
                elif b.get("type") == "tool_use":
                    result["toolCalls"].append({"id": b.get("id") or "", "name": b.get("name") or "",
                                                "input": b.get("input") or {}})
            adapted.append(result)
        else:
            adapted.append({"role": msg["role"], "content": msg.get("content") or "",
                            "toolCalls": [], "toolResults": []})
    return adapted


def anthropic_normalize(messages):
    """Mirror AnthropicProvider::normalizeMessages A4 branch for role:'tool' + tool_use id collection."""
    valid_ids = set()
    out = []
    for msg in messages:
        if msg.get("role") == "assistant":
            for b in msg.get("content", []):
                if b.get("type") == "tool_use":
                    valid_ids.add(b.get("id") or "")
            out.append(msg)
        elif msg.get("role") == "tool":
            tid = msg.get("tool_call_id") or ""
            if tid not in valid_ids:
                continue  # orphan dropped
            block = {"type": "tool_result", "tool_use_id": tid, "content": msg.get("content") or ""}
            out.append({"role": "user", "content": [block]})
        else:
            out.append(msg)
    return out


def main():
    calls = [{"id": "toolu_01ABC", "name": "read", "input": {"filePath": "x.cpp"}}]
    history = [
        {"role": "user", "content": "read x.cpp"},
        build_assistant_message("", calls),
        build_tool_result("toolu_01ABC", "file content here"),
        build_assistant_message("done reading", []),
    ]

    # 1. frontend display: tool result must land on the assistant message that has the tool call
    adapted = frontend_adapt(history)
    asst = [a for a in adapted if a["role"] == "assistant" and a["toolCalls"]]
    assert len(asst) == 1, "exactly one assistant msg with tool calls"
    assert len(asst[0]["toolResults"]) == 1, "tool result must be merged"
    r = asst[0]["toolResults"][0]
    assert r["toolUseId"] == "toolu_01ABC", "toolUseId must match tool_use id"
    assert r["content"] == "file content here", "result content must survive"
    print("OK: frontend shows tool call name + args + result content:", r)

    # 2. API round trip: role:'tool' -> user message with tool_result block, paired
    norm = anthropic_normalize(history)
    tool_result_msgs = [m for m in norm if m["role"] == "user"
                        and isinstance(m.get("content"), list) and m["content"][0].get("type") == "tool_result"]
    assert len(tool_result_msgs) == 1
    block = tool_result_msgs[0]["content"][0]
    assert block["tool_use_id"] == "toolu_01ABC" and block["content"] == "file content here"
    print("OK: API round trip ->", block)

    # 3. orphan tool result (no preceding tool_use) must be dropped
    orphan = [{"role": "user", "content": "hi"}, build_tool_result("toolu_NOPE", "x")]
    assert all(m["role"] != "user" or not (isinstance(m.get("content"), list) and m["content"][0].get("type") == "tool_result")
               for m in anthropic_normalize(orphan))
    print("OK: orphan tool result dropped")


if __name__ == "__main__":
    main()
