# -*- coding: utf-8 -*-
"""Verify OpenAIResponsesProvider storage is visible in the frontend.

After the fix, buildToolResult stores {type, call_id, output, role:"tool", tool_call_id, content}
and buildAssistantMessage stores output + top-level tool_calls. This mirrors the frontend
bridge.ts adaptMessages branches that consume them:
  - L186-199: top-level msg.tool_calls -> AdaptedToolCall[]
  - L204-266: msg.role === 'tool' -> merge result into preceding assistant with toolCalls
  - MessageItem L625: result = toolResults.find(r => r.toolUseId === tc.id)
And checks normalizeMessages still emits a clean request body (no role/content/tool_calls leakage).
"""

import json


def build_assistant(text, tool_calls):
    """Mirror OpenAIResponsesProvider::buildAssistantMessage after fix."""
    msg = {"role": "assistant", "content": text}
    if tool_calls:
        msg["output"] = tool_calls
        msg["tool_calls"] = tool_calls
    return msg


def build_tool_result(call_id, content):
    """Mirror OpenAIResponsesProvider::buildToolResult after fix."""
    safe = content.strip() or "(empty)"
    return {"type": "function_call_output", "call_id": call_id, "output": safe,
            "role": "tool", "tool_call_id": call_id, "content": safe}


def frontend_adapt(messages):
    """Mirror bridge.ts adaptMessages: tool_calls -> toolCalls; role:'tool' -> merge result."""
    adapted = []
    for msg in messages:
        if msg.get("role") == "tool":
            tr = {"toolUseId": msg.get("tool_call_id") or "", "content": msg.get("content") or ""}
            for j in range(len(adapted) - 1, -1, -1):
                if adapted[j]["role"] == "assistant" and len(adapted[j]["toolCalls"]) > 0:
                    adapted[j]["toolResults"].append(tr)
                    break
            continue
        result = {"role": msg.get("role"), "content": msg.get("content") or "",
                  "toolCalls": [], "toolResults": []}
        for tc in msg.get("tool_calls") or []:
            try:
                input_obj = json.loads((tc.get("function") or {}).get("arguments") or "{}")
            except Exception:
                input_obj = {}
            result["toolCalls"].append({
                "id": tc.get("id") or "",
                "name": (tc.get("function") or {}).get("name") or tc.get("name") or "",
                "input": input_obj,
            })
        adapted.append(result)
    return adapted


def responses_normalize(messages):
    """Mirror OpenAIResponsesProvider::normalizeMessages after fix (only the touched branches)."""
    valid_ids = set()
    out = []
    for msg in messages:
        role = msg.get("role")
        if role == "tool" or msg.get("type") == "function_call_output":
            tid = msg.get("tool_call_id") or msg.get("call_id")
            if tid not in valid_ids:
                continue
            out.append({"type": "function_call_output", "call_id": tid,
                        "output": (msg.get("content") or "") or (msg.get("output") or "")})
        elif role == "assistant":
            for key in ("tool_calls", "output"):
                for tc in msg.get(key) or []:
                    cid = tc.get("call_id") or tc.get("id")
                    if cid:
                        valid_ids.add(cid)
            clean = {k: v for k, v in msg.items() if k not in ("tool_calls", "tool_call_id", "output",
                                                               "reasoning_content", "timestamp", "timing")}
            clean["type"] = "message"
            out.append(clean)
        else:
            out.append(msg)
    return out


def main():
    calls = [{"id": "call_00_abc", "type": "function_call", "name": "read",
              "arguments": '{"filePath": "a.cpp"}',
              "function": {"name": "read", "arguments": '{"filePath":"a.cpp"}'}}]
    history = [
        {"role": "user", "content": "read a.cpp"},
        build_assistant("", calls),
        build_tool_result("call_00_abc", "file content"),
        build_assistant("done", []),
    ]

    # 1. frontend visibility: tool call parsed from top-level tool_calls, result merged
    adapted = frontend_adapt(history)
    asst = [a for a in adapted if a["role"] == "assistant" and a["toolCalls"]]
    assert len(asst) == 1
    tc = asst[0]["toolCalls"][0]
    assert tc["id"] == "call_00_abc" and tc["name"] == "read" and tc["input"].get("filePath") == "a.cpp"
    assert len(asst[0]["toolResults"]) == 1
    tr = asst[0]["toolResults"][0]
    assert tr["toolUseId"] == tc["id"], "MessageItem L625 match: toolUseId === tc.id"
    assert tr["content"] == "file content"
    print("OK: frontend renders tool call + result:", tc["name"], "->", tr["content"])

    # 2. request body stays clean: no role/content/tool_calls leakage
    norm = responses_normalize(history)
    fc = [i for i in norm if i.get("type") == "function_call_output"]
    assert len(fc) == 1
    assert set(fc[0].keys()) == {"type", "call_id", "output"}, fc[0].keys()
    msgs = [i for i in norm if i.get("type") == "message"]
    assert all("tool_calls" not in i and "output" not in i and "reasoning_content" not in i for i in msgs)
    print("OK: request body clean ->", fc[0])


if __name__ == "__main__":
    main()
