# -*- coding: utf-8 -*-
"""TS 翻译批处理工具：导出待翻译条目为 TSV / 回填译文 / 统计完成度。

用法：
    python ts_tool.py stats  <ts>
    python ts_tool.py export <ts> <out.tsv> [--cjk|--ascii] [--context NAME] [--all]
    python ts_tool.py import <ts> <in.tsv>
    python ts_tool.py lift   <ts1> <ts2>   # ts1 的译文按 context+source 拷到 ts2

TSV 格式：context \t source \t translation（三列，UTF-8，含表头）
- export 默认只导 translation 为空、且 source 含 CJK 的条目；
  --all 导全部未翻译（含纯 ASCII）；--ascii 只导纯 ASCII。
- import 按 (context, source) 匹配回填，去掉 type="unfinished"。
"""
import sys
import csv
import re
import xml.etree.ElementTree as ET

CJK = re.compile(r'[\u4e00-\u9fff]')
WS = re.compile(r'\s')


def load(ts_path):
    tree = ET.parse(ts_path)
    return tree


def iter_messages(ts):
    for ctx in ts.findall('context'):
        name = ctx.find('name').text or ''
        for msg in ctx.findall('message'):
            src = msg.find('source')
            tr = msg.find('translation')
            yield name, msg, (src.text or ''), tr


def cmd_stats(ts_path):
    ts = load(ts_path)
    total = done = cjk = cjk_done = 0
    for name, msg, src, tr in iter_messages(ts):
        total += 1
        if tr is not None:
            ttxt = tr.text or ''
            complete = (ttxt.strip() != '' and
                        tr.get('type') not in ('unfinished', 'vanished'))
            if complete:
                done += 1
                if CJK.search(src):
                    cjk_done += 1
        if CJK.search(src):
            cjk += 1
    print(f'{ts_path}: total={total} cjk_src={cjk} translated={done} cjk_translated={cjk_done}')
    print(f'  -> 待翻(含中文)={cjk - cjk_done}  纯ASCII未翻={total - cjk - (done - cjk_done)}')


def cmd_export(ts_path, out_path, mode='cjk', context=None):
    ts = load(ts_path)
    rows = []
    num = 0
    for name, msg, src, tr in iter_messages(ts):
        num += 1
        ttxt = (tr.text or '') if tr is not None else ''
        if tr is not None and ttxt.strip() != '' and tr.get('type') not in ('unfinished', 'vanished'):
            continue    # 已翻
        has_cjk = bool(CJK.search(src))
        if mode == 'cjk' and not has_cjk:
            continue
        if mode == 'ascii' and has_cjk:
            continue
        if context is not None and name != context:
            continue
        rows.append((num, name, src, ''))
    with open(out_path, 'w', encoding='utf-8', newline='') as f:
        wr = csv.writer(f, delimiter='\t')
        wr.writerow(['num', 'context', 'source', 'translation'])
        wr.writerows(rows)
    print(f'exported {len(rows)} rows -> {out_path}')


def cmd_importnum(ts_path, map_path):
    """按序号回填：<ts> <map.tsv>，map.tsv 每行 "num<TAB>译文"（\\n 转义为换行）。"""
    data = {}
    with open(map_path, encoding='utf-8') as f:
        for line in f:
            line = line.rstrip('\n').rstrip('\r')
            if not line.strip() or '\t' not in line:
                continue
            k, _, v = line.partition('\t')
            k = k.strip()
            if k.isdigit() and v.strip():
                data[int(k)] = v.replace('\\n', '\n')
    ts = load(ts_path)
    n = miss = 0
    num = 0
    for name, msg, src, tr in iter_messages(ts):
        num += 1
        if num in data:
            if tr is None:
                tr = ET.SubElement(msg, 'translation')
            tr.text = data[num]
            if 'type' in tr.attrib:
                del tr.attrib['type']
            n += 1
    for k in data:
        if k < 1 or k > num:
            miss += 1
    ts.write(ts_path, encoding='utf-8', xml_declaration=True)
    print(f'importnum: applied {n}, out-of-range {miss}, map rows {len(data)}')


def cmd_import(ts_path, in_path):
    data = {}
    with open(in_path, encoding='utf-8', newline='') as f:
        rd = csv.reader(f, delimiter='\t')
        header = next(rd, None)
        for row in rd:
            if len(row) >= 3 and row[2].strip():
                data[(row[0], row[1])] = row[2]
    ts = load(ts_path)
    n = 0
    for name, msg, src, tr in iter_messages(ts):
        key = (name, src)
        if key in data:
            if tr is None:
                tr = ET.SubElement(msg, 'translation')
            tr.text = data[key]
            if 'type' in tr.attrib:
                del tr.attrib['type']
            n += 1
    ts.write(ts_path, encoding='utf-8', xml_declaration=True)
    print(f'imported {n} translations -> {ts_path}')


def cmd_lift(ts1_path, ts2_path):
    """把 ts1 已填译文按 (context, source) 拷到 ts2（如 en->zh 的复用）。"""
    ts1 = load(ts1_path)
    data = {}
    for name, msg, src, tr in iter_messages(ts1):
        ttxt = (tr.text or '') if tr is not None else ''
        if ttxt.strip():
            data[(name, src)] = ttxt
    ts2 = load(ts2_path)
    n = 0
    for name, msg, src, tr in iter_messages(ts2):
        key = (name, src)
        if key in data:
            if tr is None:
                tr = ET.SubElement(msg, 'translation')
            tr.text = data[key]
            if 'type' in tr.attrib:
                del tr.attrib['type']
            n += 1
    ts2.write(ts2_path, encoding='utf-8', xml_declaration=True)
    print(f'lifted {n} translations {ts1_path} -> {ts2_path}')


def main():
    cmd = sys.argv[1]
    if cmd == 'stats':
        cmd_stats(sys.argv[2])
    elif cmd == 'export':
        mode, context = 'cjk', None
        args = sys.argv[2:]
        if '--all' in args: mode = 'all'
        if '--ascii' in args: mode = 'ascii'
        if '--context' in args:
            context = args[args.index('--context') + 1]
        cmd_export(args[0], args[1], mode, context)
    elif cmd == 'import':
        cmd_import(sys.argv[2], sys.argv[3])
    elif cmd == 'importnum':
        cmd_importnum(sys.argv[2], sys.argv[3])
    elif cmd == 'lift':
        cmd_lift(sys.argv[2], sys.argv[3])
    else:
        print(__doc__)


if __name__ == '__main__':
    main()
