# -*- coding: utf-8 -*-
"""把"静态表驱动 + 运行时查表"场景里的 QObject::tr(...) 改写为 QT_TRANSLATE_NOOP。

背景：静态表（命名空间级 const 数组）里的 tr() 有两个问题：
1. char* 字段类型不容纳 QString（编译错）；
2. 静态初始化早于翻译器安装，tr 求值永远得到源文。
正确形态：表内 QT_TRANSLATE_NOOP("QObject", "源文")（编译期无操作 + lupdate 提取），
显示点 QObject::tr(变量)（运行时按 "QObject" context 查表）——context 两边对齐。

用法：
    python noopize.py --dry     # 打印将改动的行
    python noopize.py           # 实际改写
"""
import re
import sys

ROOT = r"D:\Src\PLC\LadderApp"

# (文件, 起始行, 结束行) —— 1 基，闭区间；该范围内所有 QObject::tr( 改 NOOP
NOOP_RANGES = [
    ('editor/ToolboxWidget.cpp', 60, 143),
    ('editor/ToolboxWidget.cpp', 151, 167),
    ('editor/ToolboxWidget.cpp', 184, 184),      # kStSnippets 的 name "注释"（code 列另撤包）
    ('editor/ToolboxWidget.cpp', 197, 451),      # kExtGroups + kBasicPouGroups + kBfnSnippets
    ('editor/EditorSettings.cpp', 47, 112),      # kLdRoles/kFbdRoles/kSfcRoles/kSidebarRoles
    ('editor/DeviceCatalog.cpp', 21, 25),        # kVendor* 常量
    ('editor/DeviceCatalog.cpp', 38, 76),        # kBuiltin 表
    ('editor/StandardLibrary.cpp', 196, 248),    # FnRow + PidRow 局部表
    ('editor/DeviceManager.cpp', 1629, 1636),    # kZones 局部表
    ('editor/DeviceManager.cpp', 2347, 2347),    # labels[4] 局部数组
]

# 逐行撤包：QObject::tr("...") → "..."（ST 代码模板：生成进用户代码的文本不翻）
UNWRAP_LINES = [
    ('editor/ToolboxWidget.cpp', 173),
    ('editor/ToolboxWidget.cpp', 175),
    ('editor/ToolboxWidget.cpp', 177),
    ('editor/ToolboxWidget.cpp', 181),
    ('editor/ToolboxWidget.cpp', 183),
]

# 变量实参的 tr → QObject::tr（context 对齐 "QObject"）
PREFIX_LINES = [
    ('editor/ToolboxWidget.cpp', 586),   # tr(title)
    ('editor/ToolboxWidget.cpp', 632),   # tr(f.name), tr(f.desc)
    ('editor/ToolboxWidget.cpp', 637),   # tr(f.desc)
    ('editor/ToolboxWidget.cpp', 734),   # tr(r.title)
]

UNWRAP_RE = re.compile(r'QObject::tr\(("(?:[^"\\]|\\.)*")\)')
BARE_TR_RE = re.compile(r'(?<![:\w])tr\(')


def load(path):
    with open(ROOT + '/' + path, encoding='utf-8', newline='') as f:
        return f.read().split('\n')


def do_noop(lines, path, lo, hi, dry, n):
    cnt = 0
    for i in range(lo - 1, min(hi, len(lines))):
        if 'QObject::tr(' in lines[i]:
            lines[i] = lines[i].replace('QObject::tr(', 'QT_TRANSLATE_NOOP("QObject", ')
            cnt += 1
            if dry:
                print(f'NOOP   {path}:{i+1}  {lines[i].strip()[:110]}')
    n[0] += cnt


def do_unwrap(lines, path, ln, dry, n):
    i = ln - 1
    new, k = UNWRAP_RE.subn(r'\1', lines[i])
    if k == 0:
        print(f'!! UNWRAP miss {path}:{ln}  {lines[i].strip()[:110]}')
        return
    lines[i] = new
    n[0] += k
    if dry:
        print(f'UNWRAP {path}:{ln}  {new.strip()[:110]}')


def do_prefix(lines, path, ln, dry, n):
    i = ln - 1
    new, k = BARE_TR_RE.subn('QObject::tr(', lines[i])
    if k == 0:
        print(f'!! PREFIX miss {path}:{ln}  {lines[i].strip()[:110]}')
        return
    lines[i] = new
    n[0] += k
    if dry:
        print(f'PREFIX {path}:{ln}  {new.strip()[:110]}')


def main():
    dry = '--dry' in sys.argv
    n = [0]

    files = {}
    for path, lo, hi in NOOP_RANGES:
        lines = files.setdefault(path, load(path))
        do_noop(lines, path, lo, hi, dry, n)
    for path, ln in UNWRAP_LINES:
        lines = files.setdefault(path, load(path))
        do_unwrap(lines, path, ln, dry, n)
    for path, ln in PREFIX_LINES:
        lines = files.setdefault(path, load(path))
        do_prefix(lines, path, ln, dry, n)

    if not dry:
        for path, lines in files.items():
            with open(ROOT + '/' + path, 'w', encoding='utf-8', newline='') as f:
                f.write('\n'.join(lines))
    print(f'total {n[0]} edits' + (' (dry)' if dry else ''))


if __name__ == '__main__':
    main()
