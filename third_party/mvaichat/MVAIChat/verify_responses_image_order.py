"""Reproduce the /responses HTTP 400 (ai_400_debug.json) from the real chat history.

Replays OpenAIResponsesProvider::normalizeMessages twice against the stored session
that failed at 2026-09-16 08:45:

  * old logic -> the tool-image user message is appended right after its own
    function_call_output, so it lands BETWEEN the two function_call_output items of
    the same assistant turn, and it is built without "type". The merge pass then
    touches msg["type"] with the non-const operator[] (which inserts a null value for
    a missing key), so the item reaches the wire as "type": null -> ARK rejects it
    with 400 InvalidParameter.
  * new logic -> the image message carries type:"message" and is deferred until the
    whole function_call_output group has been emitted (same strategy as
    OpenAIProvider's pendingImgUsers).

Run:  python verify_responses_image_order.py [chat.json]
"""

import base64
import glob
import json
import os
import sys

CHAT_DIR = os.path.join(
    os.environ.get("APPDATA", ""), "MVisionFlowSystem", "chats", "E__Work_20260912_创建Flow")
DEBUG_DUMP = os.path.join(
    os.environ.get("APPDATA", ""), "MVisionFlowSystem", "chats", "ai_400_debug.json")

# History messages that were sent with the failed request (the 400 error message that
# was appended to the session afterwards is excluded).
SENT_MESSAGE_COUNT = 13


# ---------------------------------------------------------------------------
# Shared bits
# ---------------------------------------------------------------------------

def remove_internal_fields(msg):
    for k in ("timing", "timestamp", "suppressDisplay", "injected", "displayType",
              "agent", "displaySummary", "toolType", "isError", "subagentHistory",
              "display_segments", "suggestions"):
        msg.pop(k, None)
    return msg


def image_message(img_path, mime_type):
    """Requests-API user message holding an input_image block (src L313-329)."""
    with open(img_path, "rb") as fh:
        raw = fh.read()
    return [{"type": "input_image",
             "image_url": "data:%s;base64,%s" % (mime_type, base64.b64encode(raw).decode("ascii"))}]


def merge_pass(result):
    """Mirror of the tail merge loop (src L439-472), including the Qt pitfall:
    `msg["type"]` on a non-const QJsonObject inserts a null value when the key is
    missing, and that polluted copy is what gets appended to the output."""
    merged = []
    for item in result:
        msg = dict(item)
        if msg.setdefault("type", None) == "function_call_output":  # operator[] side effect
            merged.append(msg)
            continue
        role = msg.get("role", "")
        if merged:
            last = merged[-1]
            last_role = last.get("role", "")
            can_merge = (last_role != "" and role == last_role
                         and "tool_calls" not in msg and "tool_calls" not in last
                         and isinstance(msg.get("content"), str)
                         and isinstance(last.get("content"), str))
            if can_merge:
                cur = msg["content"]
                if cur:
                    last["content"] = cur if not last["content"] else last["content"] + "\n\n" + cur
                continue
        merged.append(msg)
    return merged


def normalize(messages, defer_images, with_type):
    result = []
    valid_tool_call_ids = set()
    pending = []
    for raw in messages:
        msg = remove_internal_fields(dict(raw))
        role = msg.get("role", "")

        def flush():
            result.extend(pending)
            pending.clear()

        if not defer_images:
            pass
        else:
            is_tool = role == "tool" or msg.get("type") == "function_call_output"
            if not is_tool:
                flush()

        if role == "tool" or msg.get("type") == "function_call_output":
            call_id = msg.get("tool_call_id") or msg.get("call_id")
            if call_id not in valid_tool_call_ids:
                continue
            result.append({"type": "function_call_output", "call_id": call_id,
                           "output": msg.get("content", "")})
            imgs = msg.pop("_mcp_images", None)
            if imgs:
                blocks = []
                for im in imgs:
                    blocks.extend(image_message(im["file"], im["mimeType"]))
                user = {"role": "user", "content": blocks}
                if with_type:
                    user["type"] = "message"
                (pending if defer_images else result).append(user)
        elif role == "assistant":
            msg["type"] = "message"
            for item in msg.pop("output", []) or []:
                if item.get("type") != "function_call":
                    continue
                cid = item.get("call_id") or item.get("id")
                if cid:
                    valid_tool_call_ids.add(cid)
            thinking = msg.pop("reasoning_content", None)
            if thinking:
                result.append({"type": "reasoning",
                               "content": [{"type": "reasoning_text", "text": thinking}]})
            if msg.get("content"):
                result.append(msg)
            for item in raw.get("output", []) or []:
                if item.get("type") != "function_call":
                    continue
                cid = item.get("call_id") or item.get("id")
                if cid:
                    result.append({"type": "function_call", "call_id": cid,
                                   "name": item.get("name", ""),
                                   "arguments": item.get("arguments", "{}")})
        elif role == "user":
            msg["type"] = "message"
            result.append(msg)
        else:
            result.append(msg)

    if defer_images:
        result.extend(pending)
    return merge_pass(result)


# ---------------------------------------------------------------------------
# Checks
# ---------------------------------------------------------------------------

def shape(items):
    return [("%s/%s" % (it.get("role", "-"), it.get("type", "MISSING")))
            for it in items]


def first_image_index(items):
    for i, it in enumerate(items):
        if isinstance(it.get("content"), list) and any(
                isinstance(b, dict) and b.get("type") == "input_image" for b in it["content"]):
            return i
    return -1


def main():
    chat_path = sys.argv[1] if len(sys.argv) > 1 else None
    if chat_path is None:
        cands = sorted(glob.glob(os.path.join(CHAT_DIR, "chat_*.json")))
        if not cands:
            print("chat history not found under %s" % CHAT_DIR)
            return 1
        chat_path = cands[-1]
    messages = json.load(open(chat_path, encoding="utf-8"))["messages"][:SENT_MESSAGE_COUNT]
    print("session : %s" % chat_path)
    print("messages: %d" % len(messages))

    old = normalize(messages, defer_images=False, with_type=False)
    new = normalize(messages, defer_images=True, with_type=True)

    print("\n[dump evidence]")
    if os.path.exists(DEBUG_DUMP):
        dump = json.load(open(DEBUG_DUMP, encoding="utf-8"))
        bad = ["#%d role=%r type=%r" % (i, it.get("role"), it.get("type"))
               for i, it in enumerate(dump["request_body"]["input"])
               if it.get("type") is None]
        print("  request_body items with null type: %d %s" % (len(bad), bad))
        print("  status=%s  %s" % (dump.get("status"), dump["response"].strip()[:120]))

    print("\n[old logic] order = %s" % " -> ".join(shape(old)))
    i_img = first_image_index(old)
    prev_type = old[i_img - 1].get("type")
    next_type = old[i_img + 1].get("type")
    print("  image item at #%d: type=%r, prev=%s, next=%s"
          % (i_img, old[i_img].get("type"), prev_type, next_type))
    assert old[i_img].get("type") is None, "expected the null type produced by operator[]"
    assert prev_type == "function_call_output" and next_type == "function_call_output", \
        "expected the image message to split a function_call_output pair"

    print("\n[new logic] order = %s" % " -> ".join(shape(new)))
    j_img = first_image_index(new)
    print("  image item at #%d: type=%r (last item: %s)"
          % (j_img, new[j_img].get("type"), j_img == len(new) - 1))
    assert all(it.get("type") is not None for it in new), "no null type may reach the wire"
    assert new[j_img].get("type") == "message", "the image message must be a message item"
    assert j_img == len(new) - 1, "the image message must follow the whole tool group"

    fcos = [i for i, it in enumerate(new) if it.get("type") == "function_call_output"]
    print("\nfunction_call_output indexes : %s" % fcos)
    print("function_call indexes        : %s"
          % [i for i, it in enumerate(new) if it.get("type") == "function_call"])
    print("\nOK: old body carries \"type\": null inside the tool group; "
          "new body carries type:\"message\" after it.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
