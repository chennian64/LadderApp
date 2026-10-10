# -*- coding: utf-8 -*-
# Replay the circuit.cpp mojibake repair pipeline (2026-10-09 incident).
# Base: damaged_before_my_restore/circuit.cpp (their-split state, moji + eaten bytes)
# Passes: strict gb18030 reverse -> cp5 1:1 alignment -> strict again ->
#         message-batch from cp5 originals -> ldmetrics include -> verify.
import re, difflib, sys

BASE = r'.workbuddy/recovery_20261009/damaged_before_my_restore/circuit.cpp'
CP5  = r'.workbuddy/recovery_20261009/cp5_1121/third_party/ladder/circuit.cpp'
DST  = r'third_party/ladder/circuit.cpp'

MOJI_MARKS = ['鍠','鎾','鎷','閫変','鏄剧','缂栬','鍒犻','鎻掑','鎸囦','瑙﹁','杈撳',
              '鍑芥暟','鍙橀','宸ュ叿','绐楀','鍔犺浇','淇濆瓨','鏌ユ','鏄犲','鍙傛']

def bad_char(l):
    if any('\ue000' <= ch <= '\uf8ff' for ch in l): return True
    return any(m in l for m in MOJI_MARKS)

def line_to_bytes(l):
    out = bytearray()
    for ch in l:
        o = ord(ch)
        if o < 0x80: out.append(o); continue
        try: out += ch.encode('gb18030')
        except Exception: out += ch.encode('gbk')
    return bytes(out)

def strict_reverse(lines):
    n = 0
    for i, l in enumerate(lines):
        if not bad_char(l): continue
        try:
            t = line_to_bytes(l).decode('utf-8')
            if not bad_char(t) and '\ufffd' not in t:
                lines[i] = t; n += 1
        except (UnicodeDecodeError, UnicodeEncodeError):
            pass
    return n

def cp5_align(lines, cp5_lines):
    n = 0
    sm = difflib.SequenceMatcher(None, lines, cp5_lines, autojunk=False)
    for tag, i1, i2, j1, j2 in sm.get_opcodes():
        if tag != 'replace' or (i2 - i1) != (j2 - j1): continue
        for k in range(i2 - i1):
            a, b = lines[i1 + k], cp5_lines[j1 + k]
            if bad_char(a) and not bad_char(b):
                lines[i1 + k] = b; n += 1
    return n

def code_bad_count(lines):
    n = 0
    for l in lines:
        if not bad_char(l): continue
        if bad_char(re.split(r'//', l)[0]): n += 1
    return n

lines = open(BASE, encoding='utf-8').read().split('\n')
cp5   = open(CP5,  encoding='utf-8').read().split('\n')

r1 = strict_reverse(lines)
r2 = cp5_align(lines, cp5)
r3 = strict_reverse(lines)
print(f"pass1 strict={r1}, pass2 cp5-align={r2}, pass3 strict={r3}")

# message batch: replace whole lines by unique key with cp5 clean text
MSG = [
    ('璇?ST_CALL 灏氭湭閰嶇疆 POU',
     '        LdUtil::Error(Lang::Tr("该 ST_CALL 尚未配置 POU，请先双击指令盒完成配置。"));'),
    ('璇ヨ緭鍏ュ凡缁忔槸杩炵嚎浜',
     '                "该输入已经是连线了：要在这条支路上再串元件，请点选支路上的"'),
    ('璇ユ寘浠ょ洅灏氭湭閰嶇疆 POU',
     '        LdUtil::Error(Lang::Tr("该指令盒尚未配置 POU，请先双击完成配置。"));'),
    ('ST_CALL 鏄犲皠鎬婚暱瓒呴檺',
     '        LdUtil::Error(Lang::Tr("ST_CALL 映射总长超限，更新未应用。"));'),
    ('杩欎釜璋冪敤鐩掕繕娌￠€夎',
     '        LdUtil::Error(Lang::Tr("这个调用盒还没选被调 POU，先在\\"参数映射…\\"里选一个。"));'),
    ('缃戠粶鏁板凡杈句笂闄',
     '        LdUtil::Error(Lang::Tr("网络数已达上限（当前 %d，上限 %d），无法再插入。"),'),
    # PUA-containing lines: anchor on stable ASCII prefix, indent preserved
    ('Tr("璇ュ紩鑴',
     'LdUtil::Error(Lang::Tr("该引脚不是可以变成连线的位输入。"));'),
    ('LdUtil::Fatal("宸ョ▼',
     'LdUtil::Fatal("工程文件字段过长（最多 %d 字节），已截断：\'%s\'",'),
    ('Tr("ST 鐩',
     'LdUtil::Error(Lang::Tr("ST 目录中找不到该 POU，无法更新形参。"));'),
]
r4 = 0
for i, l in enumerate(lines):
    for key, good in MSG:
        if key in l:
            indent = l[:len(l) - len(l.lstrip())]
            lines[i] = indent + good if not good.startswith(' ') or good.startswith('Ld') else good
            if good.lstrip().startswith('Ld') or good.lstrip().startswith('"'):
                lines[i] = (indent + good) if not good.startswith('        ') else good
            r4 += 1
            break
print(f"pass4 message-batch={r4}")

# cosmetic: lossy reverse of comment-only lines (eaten bytes -> '?')
r5 = 0
for i, l in enumerate(lines):
    s = l.strip()
    if not s.startswith('//') or not bad_char(l): continue
    try:
        t = line_to_bytes(l).decode('utf-8', 'replace').replace('\ufffd', '?')
        if not bad_char(t): lines[i] = t; r5 += 1
    except Exception: pass
print(f"pass5 comment-lossy={r5}")

# ldmetrics include (swallowed by corruption; cp5 has no trace)
if '#include "ldmetrics.h"' not in '\n'.join(lines):
    for i, l in enumerate(lines):
        if l.strip() == '#include "iolist.h"':
            lines.insert(i + 1, '#include "ldmetrics.h"   // Ldm* metrics family (posWidth/xPadding/fontWidth)')
            print("pass6: ldmetrics.h include inserted")
            break

# fix the QRegularExpression include comment (my line, English per convention)
for i, l in enumerate(lines):
    if '#include <QRegularExpression>' in l and bad_char(l):
        lines[i] = '#include <QRegularExpression>   // LD find: regex matching'
        print("pass6: QRegularExpression comment fixed")

out = '\n'.join(lines)
open(DST, 'w', encoding='utf-8', newline='').write(out)

# ---- verification ----
chk = open(DST, encoding='utf-8').read().split('\n')
cb = code_bad_count(chk)
odd = sum(1 for l in chk if '("' in l and l.count('"') % 2 == 1 and not l.strip().startswith('//'))
print(f"VERIFY: lines={len(chk)} code_position_bad={cb} odd_quote={odd}")
print(f"VERIFY markers: FindOperandFrom={out.count('FindOperandFrom')} "
      f"extraCount={out.count('extraCount')} RungBookmark={out.count('RungBookmark')} "
      f"ldmetrics_inc={'#include \"ldmetrics.h\"' in out} "
      f"ELEM_TON_fix={'case ELEM_TON:' in out}")
if cb or odd:
    print("!!! residual code-position damage:")
    for n, l in enumerate(chk):
        if bad_char(l) and bad_char(re.split(r'//', l)[0]):
            print(f"   L{n+1}: {l.strip()[:110]!r}")
    sys.exit(1)
print("circuit.cpp repair replay: OK")
