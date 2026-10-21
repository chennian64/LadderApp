#pragma once
// ST/IL 源码里注释区间与字符串字面量的判定。两个编辑器的高亮着色、"未声明变量"
// 波浪线共用这一份扫描：正则规则表各写一套，迟早一个把 'http://' 当行注释起点、
// 另一个不当，用户在 ST 页和 IL 页看到两种颜色。
//
// 与词法器（stengine/src/StLexer.cpp）同口径的两条：
//   · 块注释 (* … *) 可嵌套，按深度计数而不是"找第一个 *)"；深度跨行延续，
//     正好落在 QSyntaxHighlighter 的 blockState（一个 int）上。
//   · 串里的 // 与 (* 是数据不是注释（'http://x'）。$ 转义与 ''/"" 翻倍引号
//     都不结束字符串。
#include <QChar>
#include <QString>
#include <vector>

// 一段整体着色的区间：[start, start+len)
struct IecSpan {
    int start = 0;
    int len = 0;
    int End() const { return start + len; }
};

// 一行的扫描结果。
struct IecLineScan {
    std::vector<IecSpan> comments;   // 行注释 // … 与块注释 (* … *)，含定界符
    std::vector<IecSpan> strings;    // '…' / "…"，含引号
    int depth = 0;                   // 行末仍未闭合的块注释深度（写进 blockState）

    // at 是否落在注释里（调用方据此跳过：注释里的词既不上关键字色，也不算引用）
    bool InComment(int at) const { return SkipComment(at) >= 0; }
    // 返回包含 at 的注释区间末尾；不在注释里返回 -1
    int SkipComment(int at) const {
        for (const IecSpan& s : comments)
            if (at >= s.start && at < s.End()) return s.End();
        return -1;
    }
};

// 扫描 text[at] 起的字符串字面量（'…' 或 "…"），返回闭引号之后的下标。
// 未闭合返回 text.length()：单行块里本行余下都算串内。
inline int SkipIecString(const QString& text, int at)
{
    const QChar quote = text[at];
    const int n = text.length();
    int i = at + 1;
    while (i < n) {
        const QChar c = text[i];
        if (c == QChar('$')) { i += 2; continue; }          // $ 转义
        if (c == quote) {
            if (i + 1 < n && text[i + 1] == quote) { i += 2; continue; }   // ''/""
            return i + 1;
        }
        ++i;
    }
    return n;
}

// 扫一行。openDepth：行首的块注释嵌套深度（上一行没闭合留下的），0 = 行首在代码里。
// 未闭合的块注释在行末记成一段区间，并把深度带回 depth 供下一行续扫。
inline IecLineScan ScanIecLine(const QString& text, int openDepth)
{
    IecLineScan r;
    const int n = text.length();
    int depth = openDepth;
    int openAt = depth > 0 ? 0 : -1;   // 当前块注释的起点（含 (*）
    int i = 0;
    while (i < n) {
        if (depth > 0) {
            // 块注释里：// 与引号都只是文字，只有 (* 与 *) 有意义
            if (text[i] == QChar('(') && i + 1 < n && text[i + 1] == QChar('*')) {
                ++depth; i += 2; continue;
            }
            if (text[i] == QChar('*') && i + 1 < n && text[i + 1] == QChar(')')) {
                i += 2;
                if (--depth == 0) {
                    r.comments.push_back({openAt, i - openAt});
                    openAt = -1;
                }
                continue;
            }
            ++i;
            continue;
        }
        const QChar c = text[i];
        if (c == QChar('\'') || c == QChar('"')) {
            const int end = SkipIecString(text, i);
            r.strings.push_back({i, end - i});
            i = end;
            continue;
        }
        if (c == QChar('/') && i + 1 < n && text[i + 1] == QChar('/')) {
            r.comments.push_back({i, n - i});
            return r;   // 到行尾，本行余下没有别的东西可判
        }
        if (c == QChar('(') && i + 1 < n && text[i + 1] == QChar('*')) {
            depth = 1;
            openAt = i;
            i += 2;
            continue;
        }
        ++i;
    }
    if (depth > 0) {
        r.comments.push_back({openAt, n - openAt});   // 未闭合：延续到下一行
        r.depth = depth;
    }
    return r;
}
