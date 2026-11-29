#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
Replay the PRE-FIX normalizeMessages() over the real session history, stage by
stage, to answer one question: did the earlier sub-requests also carry
`"type": null`?

If the replay of the final stage reproduces the dump byte-for-byte (item #20,
type=None), the replay is trustworthy and the earlier stages are meaningful.

Self-check: stage 5 output must match
  /normalize_output/20  type=null  role=user  (content = [input_image])
from ai_400_debug.json.

The key trick being modelled: in Qt, `QJsonObject::operator[]` on a non-const
object INSERTS a null for a missing key. The old merge loop did
    if (msg["type"].toString() == "function_call_output")
so any item created inside normalizeMessages() without a `type` key got
`"type": null` written into the outgoing request body.
"""
import json
import os

D = r'C:\Users\28371\AppData\Roaming\MVisionFlowSystem\chats\E__Work_20260912_创建Flow'
SESSION = os.path.join(D, 'chat_20260916_084527.json')
MSGS = json.load(open(SESSION, encoding='utf-8'))['messages']

KEEP_REASONING = True


def op_get(obj, key):
    """Model QJsonObject::operator[] (non-const): missing key -> null inserted."""
    if key not in obj:
        obj[key] = None
    return obj[key]


def collect_ids(calls, valid):
    for tc in calls or []:
        if not isinstance(tc, dict):
            continue
        cid = tc.get('call_id') or tc.get('id') or ''
        if cid:
            valid.add(cid)


def normalize_old(history):
    """Pre-fix OpenAIResponsesProvider::normalizeMessages(), faithfully."""
    result = []
    valid = set()

    for m in history:
        msg = dict(m)
        role = op_get(msg, 'role')

        # internal / display-only fields (no impact on type handling)
        for k in ('timing', 'timestamp', 'display_segments', 'suggestions',
                  'displaySummary', 'toolType', 'isError', 'suppressDisplay',
                  'injected', 'agent'):
            msg.pop(k, None)
        if msg.get('content') is None:
            msg['content'] = ''
        if not KEEP_REASONING:
            msg.pop('reasoning_content', None)

        if role == 'tool' or op_get(msg, 'type') == 'function_call_output':
            tc_id = op_get(msg, 'tool_call_id') or op_get(msg, 'call_id') or ''
            if tc_id not in valid:
                continue  # orphan tool result -> dropped
            fco = {
                'type': 'function_call_output',
                'call_id': tc_id,
                'output': msg.get('content') or msg.get('output') or '',
            }
            result.append(fco)

            imgs = msg.pop('_mcp_images', None)
            if imgs:
                # filterStateImagesForRequest(): this session has no post_action_state
                # images, so every image survives the filter.
                blocks = [{'type': 'input_image', 'image_url': 'data:<b64>'} for _ in imgs]
                if blocks:
                    # ★ PRE-FIX: appended immediately, and WITHOUT a `type` key
                    result.append({'role': 'user', 'content': blocks})

        elif role == 'assistant':
            if 'tool_calls' in msg:
                collect_ids(msg['tool_calls'], valid)
            if 'output' in msg:
                collect_ids(msg['output'], valid)

            fn_calls = []
            for item in msg.get('output') or []:
                if not isinstance(item, dict):
                    continue
                if item.get('type') != 'function_call':
                    continue
                cid = item.get('call_id') or item.get('id') or ''
                if not cid:
                    continue
                fn_calls.append({
                    'type': 'function_call',
                    'call_id': cid,
                    'name': item.get('name') or '',
                    'arguments': item.get('arguments') or '',
                })

            msg.pop('tool_calls', None)
            msg.pop('tool_call_id', None)
            msg.pop('output', None)
            msg['type'] = 'message'

            if KEEP_REASONING:
                thinking = msg.pop('reasoning_content', '') or ''
                if thinking:
                    result.append({'type': 'reasoning', 'content': [{'type': 'reasoning_text'}]})

            empty = isinstance(msg.get('content'), str) and msg['content'] == ''
            if not empty:
                result.append(msg)
            result.extend(fn_calls)

        elif role == 'user':
            msg.pop('tool_call_id', None)
            msg['type'] = 'message'
            result.append(msg)

        else:
            result.append(msg)

    # ---- merge loop (PRE-FIX: msg["type"] -> non-const operator[], inserts null) ----
    merged = []
    for item in result:
        msg = dict(item)
        if op_get(msg, 'type') == 'function_call_output':
            merged.append(msg)
            continue
        role = op_get(msg, 'role')
        if merged:
            last_obj = dict(merged[-1])
            last_role = op_get(last_obj, 'role')
            can_merge = (
                bool(last_role)
                and role == last_role
                and 'tool_calls' not in msg and 'tool_calls' not in last_obj
                and isinstance(op_get(msg, 'content'), str)
                and isinstance(op_get(last_obj, 'content'), str)
            )
            if can_merge:
                cur = msg.get('content') or ''
                if cur:
                    last_obj['content'] = (last_obj['content'] + '\n\n' + cur
                                           if last_obj['content'] else cur)
                    merged[-1] = last_obj
                continue
        merged.append(msg)

    return merged


def null_items(items):
    return [(i, it.get('role')) for i, it in enumerate(items)
            if isinstance(it, dict) and 'type' in it and it['type'] is None]


STAGES = [
    ('sub-request 1  (history = msg[0:1])', MSGS[0:1]),
    ('sub-request 2  (history = msg[0:4])', MSGS[0:4]),
    ('sub-request 3  (history = msg[0:7])', MSGS[0:7]),
    ('sub-request 4  (history = msg[0:10])', MSGS[0:10]),
    ('sub-request 5  (history = msg[0:13], includes the image)', MSGS[0:13]),
]

print('%-56s %6s %6s  %s' % ('stage', 'items', 'nulls', 'null positions'))
print('-' * 100)
for name, hist in STAGES:
    out = normalize_old(hist)
    nulls = null_items(out)
    print('%-56s %6d %6d  %s' % (name, len(out), len(nulls), nulls or '-'))

print()
print('=== stage 5 detail: every item type ===')
final = normalize_old(MSGS[0:13])
for i, it in enumerate(final):
    tv = it.get('type', '<MISSING>')
    mark = '   <<< NULL' if ('type' in it and it['type'] is None) else ''
    print('  %2d type=%-22r role=%-10r%s' % (i, tv, it.get('role'), mark))

print()
print('=== does any HISTORY message carry a _mcp_images field? ===')
hits = [i for i, m in enumerate(MSGS) if m.get('_mcp_images')]
print('  indices with _mcp_images:', hits, '(session has %d messages)' % len(MSGS))
