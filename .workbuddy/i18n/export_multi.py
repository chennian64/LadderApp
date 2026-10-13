# -*- coding: utf-8 -*-
"""一次导出多个 context 的未翻中文条目到一个 TSV。

用法：python export_multi.py <ts> <out.tsv> ctx1 [ctx2 ...]
表头只有一行；num 为全 TS 遍历序号（与 ts_tool.py importnum 对齐）。
"""
import sys
import csv
import re
import xml.etree.ElementTree as ET

CJK = re.compile(r'[\u4e00-\u9fff]')


def main():
    ts_path, out_path = sys.argv[1], sys.argv[2]
    ctxs = set(sys.argv[3:])
    ts = ET.parse(ts_path)
    rows, num = [], 0
    for ctx in ts.findall('context'):
        name = ctx.find('name').text or ''
        for msg in ctx.findall('message'):
            num += 1
            src = msg.find('source').text or ''
            tr = msg.find('translation')
            ttxt = (tr.text or '') if tr is not None else ''
            if tr is not None and ttxt.strip() != '' and tr.get('type') not in ('unfinished', 'vanished'):
                continue
            if not CJK.search(src):
                continue
            if name not in ctxs:
                continue
            rows.append((num, name, src, ''))
    with open(out_path, 'w', encoding='utf-8', newline='') as f:
        wr = csv.writer(f, delimiter='\t')
        wr.writerow(['num', 'context', 'source', 'translation'])
        wr.writerows(rows)
    print(f'exported {len(rows)} rows -> {out_path}')


if __name__ == '__main__':
    main()
