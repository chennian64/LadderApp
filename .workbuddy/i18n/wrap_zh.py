# -*- coding: utf-8 -*-
"""把 editor/ 与 third_party/ladder/ 里未包裹的中文字符串字面量包成 QObject::tr(...)。

规则（不包裹）：
- 注释 / 预处理行(#) / char 字面量 / raw string / 带前缀的字面量
- 已包裹：字面量是 tr(/translate( 的实参（含 QObject::tr / QCoreApplication::translate）
- 开发诊断通道：printf/fprintf/sprintf/snprintf/qDebug/qWarning/qCritical/qInfo/puts 等
- QT_TR_*_NOOP 家族实参
特殊：
- LdUtil::Fatal/Error 第 0 实参 → QObject::tr(...)（库侧 QString 重载待加）；
  其余实参跳过（数据位）
- 相邻字面量拼接链整体包裹：QObject::tr("a" "b")
用法：
    python wrap_zh.py --dry     # 只出清单到 wrapped.csv / skipped.csv，不改文件
    python wrap_zh.py           # 实际改写
    python wrap_zh.py --list <csv>   # 只处理 csv 里列出的文件
"""
import re
import os
import sys
import csv

ROOT = r"D:\Src\PLC\LadderApp"
CJK = re.compile(r'[\u4e00-\u9fff]')

TARGET_DIRS = [
    os.path.join(ROOT, 'editor'),
    os.path.join(ROOT, 'third_party', 'ladder'),
]
EXCLUDE_FILES = {'main.cpp', 'SelfTest.cpp'}   # --shot/--selftest 夹具与内置 demo（非界面）
EXCLUDE_DIR_PARTS = {'i18n', 'backup'}

SKIP_TAILS = {
    'printf', 'fprintf', 'sprintf', 'snprintf', 'vsnprintf', 'vprintf', 'vfprintf',
    'puts', 'fputs', 'putchar', 'fputc', 'perror',
    'qDebug', 'qWarning', 'qCritical', 'qInfo', 'qFatal',
    'qCDebug', 'qCWarning', 'qCCritical', 'qCInfo',
    'QT_TR_NOOP', 'QT_TRANSLATE_NOOP', 'QT_TRANSLATE_NOOP3', 'QT_TRID_NOOP',
    'NoI18n', 'noTranslate',
    'static_assert',
    # 字符串匹配/比较语境：字面量是数据（键/状态值），翻译任一侧都会拆逻辑
    'compare', 'startsWith', 'endsWith', 'contains', 'indexOf', 'lastIndexOf',
    'count', 'find', 'strcmp', 'strncmp', 'stricmp', 'strstr', 'strchr',
}
SKIP_SUFFIX = ('OutputDebugString',)
LDUTIL_DIAG = {'Fatal', 'Error'}
# 翻译函数尾巴：Lang::Tr 是库自己的翻译入口（运行期走 Qt translate），其内层字面量不再二次包
TR_TAILS = ('tr', 'translate', 'Tr')
# 整体替换家族：QStringLiteral("x") / QString::fromUtf8("x") → QObject::tr("x")
REPLACE_CALLS = {
    ('QStringLiteral', 'QStringLiteral'),
    ('QString::fromUtf8', 'fromUtf8'),
    ('QString::fromLatin1', 'fromLatin1'),
}
# 比较运算符尾：字面量紧跟在 == != <= >= < > 之后 → 数据位，跳过
CMP_TAIL = re.compile(r'(==|!=|<=|>=|<|>)\s*\Z')


def find_string_end(src, q):
    """q = 开引号位置；返回闭引号之后一位。"""
    n = len(src)
    j = q + 1
    while j < n:
        if src[j] == '\\':
            j += 2
            continue
        if src[j] == '"':
            return j + 1
        j += 1
    return n


def tokenize(src):
    """粗分词：返回 [(kind, start, end)]，kind ∈ {code, atom, comment, preproc}。
    atom = 字符串字面量（后续再合并相邻成链）。"""
    n = len(src)
    i = 0
    toks = []
    code_start = 0

    def flush_code(end):
        nonlocal code_start
        if end > code_start:
            toks.append(('code', code_start, end))

    while i < n:
        c = src[i]
        if c == '/' and i + 1 < n and src[i + 1] == '/':
            flush_code(i)
            j = src.find('\n', i)
            j = n if j < 0 else j
            toks.append(('comment', i, j))
            i = j
            code_start = i
            continue
        if c == '/' and i + 1 < n and src[i + 1] == '*':
            flush_code(i)
            j = src.find('*/', i + 2)
            j = n if j < 0 else j + 2
            toks.append(('comment', i, j))
            i = j
            code_start = i
            continue
        if c == '#' and (i == 0 or src[i - 1] == '\n'):
            flush_code(i)
            j = src.find('\n', i)
            j = n if j < 0 else j
            toks.append(('preproc', i, j))
            i = j
            code_start = i
            continue
        if c == "'":   # 字符字面量（不可改）
            flush_code(i)
            j = i + 1
            while j < n and src[j] != "'":
                if src[j] == '\\':
                    j += 1
                j += 1
            j = min(j + 1, n)
            toks.append(('comment', i, j))
            i = j
            code_start = i
            continue
        if c == 'R' and i + 1 < n and src[i + 1] == '"':   # raw string（整段不碰）
            flush_code(i)
            j = src.find(')"', i + 2)
            j = n if j < 0 else j + 2
            toks.append(('comment', i, j))
            i = j
            code_start = i
            continue
        pre = 0
        if src.startswith('u8"', i):
            pre = 2
        elif c in 'LuU' and i + 1 < n and src[i + 1] == '"':
            pre = 1
        if c == '"' or pre:
            q = i + pre
            if q >= n or src[q] != '"':
                i += 1
                continue
            flush_code(i)
            e = find_string_end(src, q)
            toks.append(('atom', i, e))
            i = e
            code_start = i
            continue
        i += 1
    flush_code(n)

    # 相邻字面量合并成链（间隔只有空白/注释）；纯空白 code token 先行剔除
    toks = [t for t in toks if not (t[0] == 'code' and src[t[1]:t[2]].strip() == '')]
    sep = re.compile(r'(?:\s|//[^\n]*|/\*.*?\*/)*\Z', re.S)
    merged = []
    for t in toks:
        if t[0] == 'atom' and merged and merged[-1][0] in ('atom', 'chain'):
            between = src[merged[-1][2]:t[1]]
            if sep.fullmatch(between):
                merged[-1] = ('chain', merged[-1][1], t[2])
                continue
        merged.append(t)
    return merged


IDENT_RE = re.compile(r'([A-Za-z_][\w]*(?:(?:::)|(?:->)|(?:\.))[A-Za-z_]\w*|[A-Za-z_]\w*)\s*\Z')


def call_name_before(src, pos):
    """pos 是 '(' 位置；回看取调用名（可能带限定）。返回 (full, tail, start) 或 (None,None,None)。"""
    k = pos - 1
    while k >= 0 and src[k] in ' \t\r\n':
        k -= 1
    base = max(0, k - 80)
    m = IDENT_RE.search(src[base:k + 1])
    if not m:
        return None, None, None
    full = m.group(1)
    tail = full
    for s in ('::', '->', '.'):
        if s in tail:
            tail = tail.split(s)[-1]
    return full, tail, base + m.start(1)


def token_has_cjk(src, t):
    return bool(CJK.search(src[t[1]:t[2]]))


def atom_content(src, t):
    """字面量内容（去掉引号与前缀）。"""
    seg = src[t[1]:t[2]]
    q = seg.find('"')
    if q < 0:
        return seg
    return seg[q + 1:-1] if seg.endswith('"') else seg[q + 1:]


CMP_VALUES = set()   # 出现在比较语境的字面量值：其定义位同样跳过（数据值，翻译必拆逻辑）


def already_wrapped(src, t):
    k = t[1] - 1
    while k >= 0 and src[k] in ' \t\r\n':
        k -= 1
    if k < 0 or src[k] != '(':
        return False
    _, tail, _ = call_name_before(src, k)
    return tail in TR_TAILS


def prev_sig(src, pos, span=6):
    """pos 之前（不含）最近的非空白原文片段（最多 span 个字符，可能含运算符）。"""
    k = pos - 1
    while k >= 0 and src[k] in ' \t\r\n':
        k -= 1
    return src[max(0, k - span + 1):k + 1]


def next_sig_char(src, pos):
    k = pos
    n = len(src)
    while k < n and src[k] in ' \t\r\n':
        k += 1
    return src[k] if k < n else ''


def process_file(path, dry, stats, skipped, wrapped_rows, collect_only=False):
    with open(path, encoding='utf-8', newline='') as f:
        src = f.read()
    toks = tokenize(src)
    atoms = [t for t in toks if t[0] in ('atom', 'chain') and token_has_cjk(src, t)]
    if not atoms:
        return

    stack = []
    edits = []
    n_wrap = n_skip = 0
    for t in toks:
        if t[0] == 'code':
            seg = src[t[1]:t[2]]
            for m in re.finditer(r'[(),]', seg):
                ch = m.group(0)
                if ch == '(':
                    full, tail, name_start = call_name_before(src, t[1] + m.start())
                    stack.append([full, tail, 0, t[1] + m.start(), name_start])
                elif ch == ')':
                    if stack:
                        stack.pop()
                else:
                    if stack:
                        stack[-1][2] += 1
            continue
        if t[0] not in ('atom', 'chain') or not token_has_cjk(src, t):
            continue
        line = src.count('\n', 0, t[1]) + 1
        text = src[t[1]:t[2]]
        if collect_only:
            top = stack[-1] if stack else None
            top_tail = top[1] if top else None
            if (not already_wrapped(src, t)
                    and top_tail not in TR_TAILS
                    and not (top_tail in SKIP_TAILS
                             or (top_tail and top_tail.startswith(SKIP_SUFFIX)))):
                prevc = prev_sig(src, t[1], 6)
                if CMP_TAIL.search(prevc):
                    CMP_VALUES.add(atom_content(src, t).strip())
            continue
        if already_wrapped(src, t):
            n_skip += 1
            skipped.append((os.path.relpath(path, ROOT), line, 'already-tr', text[:70]))
            continue
        top = stack[-1] if stack else None
        top_full = top[0] if top else None
        top_tail = top[1] if top else None
        # tr/translate/Lang::Tr 帧内、又非首参（首参已被 already-tr 认掉）：
        # 那是 disambiguation 注释 / translate 的源文位，原样保留（lupdate 认源文）
        if top_tail in TR_TAILS:
            n_skip += 1
            skipped.append((os.path.relpath(path, ROOT), line, 'tr-arg%d' % top[2], text[:70]))
            continue
        # 比较语境：== / != / <= / >= / < / > 之后的字面量是数据位
        if top_tail in SKIP_TAILS or (top_tail and top_tail.startswith(SKIP_SUFFIX)):
            n_skip += 1
            skipped.append((os.path.relpath(path, ROOT), line, 'dev:' + str(top_tail), text[:70]))
            continue
        prev = prev_sig(src, t[1], 6)
        if CMP_TAIL.search(prev):
            n_skip += 1
            skipped.append((os.path.relpath(path, ROOT), line, 'comparison', text[:70]))
            CMP_VALUES.add(atom_content(src, t).strip())
            continue
        if prev.endswith('+') or prev.endswith('+=') or next_sig_char(src, t[2]) == '+' or prev.endswith('['):
            n_skip += 1
            skipped.append((os.path.relpath(path, ROOT), line, 'concat-or-key', text[:70]))
            continue
        if '(*' in text and '*)' in text:
            n_skip += 1
            skipped.append((os.path.relpath(path, ROOT), line, 'st-codegen', text[:70]))
            continue
        if atom_content(src, t).strip() in CMP_VALUES:
            n_skip += 1
            skipped.append((os.path.relpath(path, ROOT), line, 'data-value', text[:70]))
            continue
        if top_tail in LDUTIL_DIAG:
            if top[2] == 0:
                edits.append((t[1], t[2], 'QObject::tr(' + text + ')'))
                wrapped_rows.append((os.path.relpath(path, ROOT), line, text[:70], 'ldutil-first'))
                n_wrap += 1
            else:
                n_skip += 1
                skipped.append((os.path.relpath(path, ROOT), line, 'ldutil-arg%d' % top[2], text[:70]))
            continue
        # 整体替换：QStringLiteral("x") / QString::fromUtf8("x") → QObject::tr("x")
        if top is not None and top[2] == 0 and (top_full, top_tail) in REPLACE_CALLS:
            k = t[2]
            n2 = len(src)
            while k < n2 and src[k] in ' \t\r\n':
                k += 1
            if k < n2 and src[k] == ')' and top[4] is not None:
                edits.append((top[4], k + 1, 'QObject::tr(' + text + ')'))
                wrapped_rows.append((os.path.relpath(path, ROOT), line, text[:70], 'replace:' + top_full))
                n_wrap += 1
            else:
                n_skip += 1
                skipped.append((os.path.relpath(path, ROOT), line, 'replace-complex:' + str(top_full), text[:70]))
            continue
        edits.append((t[1], t[2], 'QObject::tr(' + text + ')'))
        wrapped_rows.append((os.path.relpath(path, ROOT), line, text[:70], top_tail or '-'))
        n_wrap += 1

    if not edits:
        return
    if not dry:
        out = src
        for (s, e, new) in sorted(edits, reverse=True):
            out = out[:s] + new + out[e:]
        with open(path, 'w', encoding='utf-8', newline='') as f:
            f.write(out)
    stats.append((os.path.relpath(path, ROOT), n_wrap, n_skip))


def run_pass(dry, only, collect_only, stats, skipped, wrapped_rows):
    for base in TARGET_DIRS:
        for dirpath, dirs, names in os.walk(base):
            dirs[:] = [d for d in dirs if d not in EXCLUDE_DIR_PARTS]
            for nm in sorted(names):
                if not nm.endswith(('.cpp', '.h')) or nm in EXCLUDE_FILES:
                    continue
                path = os.path.join(dirpath, nm)
                if only is not None and os.path.relpath(path, ROOT) not in only:
                    continue
                process_file(path, dry, stats, skipped, wrapped_rows,
                             collect_only=collect_only)


def main():
    dry = '--dry' in sys.argv
    only = None
    if '--list' in sys.argv:
        only = set()
        with open(sys.argv[sys.argv.index('--list') + 1], encoding='utf-8-sig') as f:
            for row in csv.reader(f):
                only.add(row[0].replace('/', os.sep))

    # 两遍扫描：第一遍只收集"比较语境字面量值"（其定义位可能在比较位之前，
    # 比如 MemoryPanel 先赋值后比较，必须全局先收集完再做包裹判定）
    CMP_VALUES.clear()
    run_pass(dry, only, True, [], [], [])

    stats, skipped, wrapped_rows = [], [], []
    run_pass(dry, only, False, stats, skipped, wrapped_rows)

    tw = sum(w for _, w, _ in stats)
    ts_ = sum(s for _, _, s in stats)
    print('=== per-file ===')
    for p, w, s in stats:
        print(f'  {w:4d} wrap {s:4d} skip  {p}')
    print(f'total: {tw} wrapped, {ts_} skipped, {len(stats)} files')
    outdir = os.path.join(ROOT, '.workbuddy', 'i18n')
    os.makedirs(outdir, exist_ok=True)
    with open(os.path.join(outdir, 'wrapped.csv'), 'w', encoding='utf-8-sig', newline='') as f:
        wr = csv.writer(f)
        wr.writerow(['file', 'line', 'literal', 'call'])
        wr.writerows(wrapped_rows)
    with open(os.path.join(outdir, 'skipped.csv'), 'w', encoding='utf-8-sig', newline='') as f:
        wr = csv.writer(f)
        wr.writerow(['file', 'line', 'reason', 'literal'])
        wr.writerows(skipped)
    print('csv ->', outdir)


if __name__ == '__main__':
    main()
