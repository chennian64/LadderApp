# -*- coding: utf-8 -*-
"""Verify OpenAIResponsesProvider::normalizeMessages conversion against DeepSeek /responses schema.
Feeds the real chat history (which previously triggered a 400) through a Python mirror of the
C++ normalize logic and asserts every output item matches the official input item schema:
  message          -> role in {user,assistant,system,developer}, content str/parts, no output/reasoning_content
  function_call    -> call_id/name/arguments only
  function_call_output -> call_id/output only
  reasoning        -> content:[{type:reasoning_text,text}]
"""
import json, sys, io

CHAT = r"C:\Users\28371\AppData\Roaming\MVisionAIAgent\chats\D__Src_NewApp8\chat_20260803_193702.json"

ALLOWED_KEYS = {
    "message":           {"role", "content", "type"},
    "function_call":     {"type", "call_id", "name", "arguments"},
    "function_call_output": {"type", "call_id", "output"},
    "reasoning":         {"type", "content"},
}
MESSAGE_ROLES = {"user", "assistant", "system", "developer"}


def normalize(messages, keep_reasoning=True):
    result = []
    valid_call_ids = set()

    for m in messages:
        msg = dict(m)
        role = msg.get("role")
        # strip internal fields (order mirrors C++: displayType check happens before removal)
        for k in ("timing", "timestamp", "suppressDisplay", "injected"):
            msg.pop(k, None)
        if msg.get("displayType") == "subagent":
            continue
        if msg.get("displayType") == "userEcho":
            continue
        for k in ("displayType", "agent", "displaySummary", "toolType", "isError",
                  "subagentHistory", "display_segments"):
            msg.pop(k, None)
        if msg.get("content") is None:
            msg["content"] = ""
        if not keep_reasoning:
            msg.pop("reasoning_content", None)

        if role == "tool" or msg.get("type") == "function_call_output":
            tc_id = msg.get("tool_call_id") or msg.get("call_id")
            if tc_id not in valid_call_ids:
                continue
            fco = {"type": "function_call_output", "call_id": tc_id}
            c = msg.get("content") or ""
            if not c:
                c = msg.get("output") or ""
            if len(c.encode("utf-8")) > 16000:
                c = c[:16000] + "\n\n... [content truncated]"
            fco["output"] = c
            result.append(fco)
        elif role == "assistant":
            for calls_key in ("tool_calls", "output"):
                for tc in msg.get(calls_key) or []:
                    cid = tc.get("call_id") or tc.get("id")
                    if cid:
                        valid_call_ids.add(cid)
            fn_calls = []
            for it in msg.get("output") or []:
                if it.get("type") != "function_call":
                    continue
                call_id = it.get("call_id") or it.get("id")
                if not call_id:
                    continue
                fn = {"type": "function_call", "call_id": call_id}
                name = it.get("name") or (it.get("function") or {}).get("name") or ""
                args = it.get("arguments") or (it.get("function") or {}).get("arguments") or "{}"
                fn["name"] = name
                fn["arguments"] = args
                fn_calls.append(fn)
            for k in ("tool_calls", "tool_call_id", "output"):
                msg.pop(k, None)
            msg["type"] = "message"
            if keep_reasoning:
                thinking = msg.pop("reasoning_content", None)
                if thinking:
                    result.append({"type": "reasoning",
                                   "content": [{"type": "reasoning_text", "text": thinking}]})
            result.append(msg)
            result.extend(fn_calls)
        elif role == "user":
            msg.pop("tool_call_id", None)
            if isinstance(msg.get("content"), list):
                converted = []
                for p in msg["content"]:
                    t = p.get("type")
                    if t == "image_url":
                        url = (p.get("image_url") or {}).get("url")
                        if url:
                            converted.append({"type": "input_image", "image_url": url})
                    elif t == "text":
                        converted.append({"type": "input_text", "text": p.get("text")})
                    else:
                        converted.append(p)
                msg["content"] = converted
            msg["type"] = "message"
            result.append(msg)
        else:
            result.append(msg)
    return result


def check(item, idx):
    t = item.get("type")
    assert t in ALLOWED_KEYS, f"[{idx}] unknown type {t!r}"
    assert set(item.keys()) <= ALLOWED_KEYS[t], \
        f"[{idx}] {t} has schema-outside keys: {set(item.keys()) - ALLOWED_KEYS[t]}"
    if t == "message":
        assert item["role"] in MESSAGE_ROLES, f"[{idx}] bad role {item.get('role')!r}"
        assert "reasoning_content" not in item and "output" not in item
    if t == "function_call":
        assert item.get("call_id"), f"[{idx}] function_call missing call_id"
        assert item.get("name"), f"[{idx}] function_call missing name"
    if t == "function_call_output":
        assert item.get("call_id") and isinstance(item.get("output"), str)
    if t == "reasoning":
        assert item["content"] and item["content"][0].get("type") == "reasoning_text"

    # call_id pairing: every function_call must have a matching function_call_output
    return t, item.get("call_id")


def main():
    with io.open(CHAT, encoding="utf-8") as f:
        data = json.load(f)
    msgs = data["messages"]
    print(f"input messages: {len(msgs)}")

    out = normalize(msgs, keep_reasoning=True)
    seen = []
    for i, item in enumerate(out):
        t, cid = check(item, i)
        seen.append((t, cid))
        print(f"  [{i}] {t} keys={sorted(item.keys())} call_id={cid!r}")

    calls = [cid for t, cid in seen if t == "function_call"]
    outputs = [cid for t, cid in seen if t == "function_call_output"]
    assert set(calls) == set(outputs), f"call_id mismatch: calls={calls} outputs={outputs}"
    print(f"OK: {len(out)} items, {len(calls)} paired tool calls")

    # also verify thinkingMode=off drops reasoning
    out_off = normalize(msgs, keep_reasoning=False)
    assert all(i.get("type") != "reasoning" for i in out_off)
    print("OK: thinkingMode=off drops reasoning items")


if __name__ == "__main__":
    main()
