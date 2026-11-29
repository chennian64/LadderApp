# -*- coding: utf-8 -*-
"""用最新 chat 历史(16条, 去掉错误消息)精确模拟当前磁盘 normalizeMessages, 检查 role 键来源。"""
import json, io, sys

def normalize(messages, keep_reasoning=True):
    result = []
    valid = set()
    for m in messages:
        msg = dict(m)
        role = msg.get('role')
        for k in ('timing', 'timestamp', 'suppressDisplay', 'injected'):
            msg.pop(k, None)
        if msg.get('displayType') == 'subagent':
            continue
        if msg.get('displayType') == 'userEcho':
            continue
        for k in ('displayType', 'agent', 'displaySummary', 'toolType', 'isError',
                  'subagentHistory', 'display_segments'):
            msg.pop(k, None)
        if msg.get('content') is None:
            msg['content'] = ''
        if not keep_reasoning:
            msg.pop('reasoning_content', None)
        if role == 'tool' or msg.get('type') == 'function_call_output':
            tc = msg.get('tool_call_id') or msg.get('call_id')
            if tc not in valid:
                continue
            fco = {'type': 'function_call_output', 'call_id': tc}
            c = msg.get('content') or ''
            if not c:
                c = msg.get('output') or ''
            if len(c.encode('utf-8')) > 16000:
                c = c[:16000] + '...'
            fco['output'] = c
            result.append(fco)
        elif role == 'assistant':
            for key in ('tool_calls', 'output'):
                for tc in msg.get(key) or []:
                    cid = tc.get('call_id') or tc.get('id')
                    if cid:
                        valid.add(cid)
            fncalls = []
            for it in msg.get('output') or []:
                if it.get('type') != 'function_call':
                    continue
                call_id = it.get('call_id') or it.get('id')
                if not call_id:
                    continue
                fn = {'type': 'function_call', 'call_id': call_id}
                fn['name'] = it.get('name') or (it.get('function') or {}).get('name') or ''
                fn['arguments'] = it.get('arguments') or (it.get('function') or {}).get('arguments') or '{}'
                fncalls.append(fn)
            for k in ('tool_calls', 'tool_call_id', 'output'):
                msg.pop(k, None)
            msg['type'] = 'message'
            if keep_reasoning:
                th = msg.pop('reasoning_content', None)
                if th:
                    result.append({'type': 'reasoning',
                                   'content': [{'type': 'reasoning_text', 'text': th}]})
            result.append(msg)
            result.extend(fncalls)
        elif role == 'user':
            msg.pop('tool_call_id', None)
            msg['type'] = 'message'
            result.append(msg)
        else:
            result.append(msg)
    merged = []
    for i in range(len(result)):
        msg = dict(result[i])
        if msg.get('type') == 'function_call_output':
            merged.append(msg)
            continue
        role = msg.get('role')
        if merged:
            last = merged[-1]
            last_role = last.get('role')
            can_merge = (last_role not in (None, '')) and role == last_role \
                and 'tool_calls' not in msg and 'tool_calls' not in last \
                and isinstance(msg.get('content'), str) and isinstance(last.get('content'), str)
            if can_merge:
                lc, cc = last['content'], msg['content']
                if cc:
                    last['content'] = lc + '\n\n' + cc if lc else cc
                    merged[-1] = last
                continue
        merged.append(msg)
    return merged


with io.open(r'C:/Users/28371/AppData/Roaming/MVisionAIAgent/chats/D__Src_NewApp8/chat_20260804_204757.json',
             encoding='utf-8') as f:
    data = json.load(f)
msgs = data['messages']
print('chat msgs:', len(msgs))
# 去掉最后一条错误消息(400 后追加), 模拟发送时 16 条? dump chatHistory_size=16
send_msgs = msgs[:-1]
print('send msgs:', len(send_msgs))

out = normalize(send_msgs)
print('output items:', len(out))
has_role = [i for i, it in enumerate(out) if 'role' in it]
print('items with role key:', has_role)
for i, it in enumerate(out):
    if it.get('type') in ('reasoning', 'function_call'):
        print(i, it.get('type'), 'keys=', sorted(it.keys()))
