// VarScope 实现：符号集合 + 源码扫描。见 VarScope.h 的设计说明。
#include "VarScope.h"

#include <QRegularExpression>
#include <cctype>

#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/st/StEngine.hpp"

namespace {

// ---- 关键字表 ----
// 与 stengine StParser 的 kKeywords 保持一致。刻意不导出 stengine 的那张表：
// 那是内部头，导出它等于把编译器的词法契约变成公共 API；而这里只需要"别把
// 关键字当变量"这一个用途，漏一个的后果仅仅是该词不显示下划线，不会误报。
const char* const kKeywords[] = {
    "PROGRAM", "END_PROGRAM",
    "FUNCTION_BLOCK", "END_FUNCTION_BLOCK",
    "FUNCTION", "END_FUNCTION",
    "TYPE", "END_TYPE", "STRUCT", "END_STRUCT", "ARRAY",
    "VAR", "VAR_INPUT", "VAR_OUTPUT", "VAR_IN_OUT", "END_VAR",
    "VAR_TEMP", "VAR_GLOBAL", "VAR_EXTERNAL", "VAR_STAT",
    "VAR_ACCESS", "VAR_CONFIG", "RETAIN", "NON_RETAIN", "CONSTANT",
    "AT", "PERSISTENT",
    "IF", "THEN", "ELSIF", "ELSE", "END_IF",
    "CASE", "OF", "END_CASE",
    "FOR", "TO", "BY", "DO", "END_FOR",
    "WHILE", "END_WHILE",
    "REPEAT", "UNTIL", "END_REPEAT",
    "EXIT", "CONTINUE", "RETURN",
    "MOD", "NOT", "AND", "OR", "XOR", "TRUE", "FALSE",
    "POINTER", "REFERENCE", "NULL",
    // OOP（第 3 版）：METHOD 块与类修饰符。漏一个的后果只是那个词会被当成疑似
    // 未声明变量（多一条下划线），但既然是同一份名单，就别让它漂。
    "METHOD", "END_METHOD", "PROPERTY", "EXTENDS", "ABSTRACT", "OVERRIDE", "FINAL",
    "THIS", "SUPER",
    // OOP M2：INTERFACE 及其方法签名、FB 的 IMPLEMENTS 声明
    "INTERFACE", "END_INTERFACE", "IMPLEMENTS",
};

// 时间字面量的类型前缀（T#100ms / TIME#5s / LTIME#…）刻意不进名单：只按名字
// 屏蔽会把叫 t / T / D 的正常变量一并放过（这类名字很常见），而漏报比误报更
// 隐蔽。真正的判据是形态——"标识符紧跟 #"（T#100ms 与 Mode#OFF 同形），
// 扫描时按位置判定，见 ScanSource。

// ST 声明段的关键字：进这些段之后的名字都是"声明"而不是"引用"，不判未声明。
const char* const kVarBlockKw[] = {
    "VAR", "VAR_INPUT", "VAR_OUTPUT", "VAR_IN_OUT", "VAR_TEMP",
    "VAR_GLOBAL", "VAR_EXTERNAL", "VAR_STAT", "VAR_ACCESS", "VAR_CONFIG",
};

// IL 指令助记符。与 ST 关键字**分开**存放：这些名字在 IL 里恒是助记符，但在
// ST 里可能是合法变量名（R/ST/ADD…），混进公共非变量集会让 ST 那边漏报。
// 口径与 IlHighlighter 的助记符表一致。
const char* const kIlMnemonics[] = {
    "LD", "LDN", "ST", "STN", "S", "R", "AND", "ANDN", "OR", "ORN",
    "XOR", "XORN", "NOT", "ADD", "SUB", "MUL", "DIV", "MOD", "GT", "LT",
    "GE", "LE", "EQ", "NE", "JMP", "JMPC", "JMPCN", "RET", "RETC", "RETCN",
    "TRUE", "FALSE",
};

QSet<QString> MakeLowerSet(const char* const* items, size_t n)
{
    QSet<QString> out;
    for (size_t i = 0; i < n; ++i)
        out.insert(QString::fromLatin1(items[i]).toLower());
    return out;
}

const QSet<QString>& Keywords()
{
    static const QSet<QString> s =
        MakeLowerSet(kKeywords, sizeof(kKeywords) / sizeof(kKeywords[0]));
    return s;
}

const QSet<QString>& VarBlockKeywords()
{
    static const QSet<QString> s = MakeLowerSet(
        kVarBlockKw, sizeof(kVarBlockKw) / sizeof(kVarBlockKw[0]));
    return s;
}

const QSet<QString>& IlMnemonics()
{
    static const QSet<QString> s = MakeLowerSet(
        kIlMnemonics, sizeof(kIlMnemonics) / sizeof(kIlMnemonics[0]));
    return s;
}

// 基本类型名（BOOL/INT/…）由 stengine 的单一事实源提供，不在这里抄一份
const QSet<QString>& BasicTypeNames()
{
    static const QSet<QString> s = [] {
        QSet<QString> out;
        for (const auto& t : ladderapp::StBasicTypes())
            out.insert(QString::fromLatin1(t.name).toLower());
        return out;
    }();
    return s;
}

bool IsIdentStart(QChar c)
{
    return c.isLetter() || c == '_';
}

bool IsIdentChar(QChar c)
{
    return c.isLetterOrNumber() || c == '_';
}

// 标识符的规范写法（与各编辑器既有的 kIdent 正则一致）
const QRegularExpression& IdentPattern()
{
    static const QRegularExpression re(
        QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));
    return re;
}

// 跳过一个 IEC 字符串字面量（s[at] 是开引号）。返回 true 且 end 指向闭引号之后。
// $ 转义与引号翻倍（'' / ""）都按 IEC 处理，跨行字符串（$ 换行续行）也一并吃掉。
bool SkipStringLiteral(const QString& s, int at, bool wide, int* end)
{
    const QChar q = wide ? QChar('"') : QChar('\'');
    int i = at + 1;
    while (i < s.size()) {
        const QChar c = s[i];
        if (c == QChar('$')) {
            // $ 转义族：$$ $' $" $L $N $R $T $xx $(hex) $XXXX $换行
            ++i;
            if (i >= s.size()) return false;
            if (s[i] == QChar('\n')) { ++i; continue; }
            if (s[i] == QChar('(')) {
                while (i < s.size() && s[i] != QChar(')')) ++i;
                if (i < s.size()) ++i;
                continue;
            }
            if (s[i].isDigit()) {
                if (wide) {
                    // $XXXX：宽转义固定 4 位十六进制
                    int n = 0;
                    while (i < s.size() && n < 4 &&
                           isxdigit(s[i].toLatin1())) { ++i; ++n; }
                } else {
                    // $xx：窄转义最多 2 位十六进制（$x 形式也接受）
                    if (s[i] == QChar('x') || s[i] == QChar('X')) ++i;
                    int n = 0;
                    while (i < s.size() && n < 2 &&
                           isxdigit(s[i].toLatin1())) { ++i; ++n; }
                }
                continue;
            }
            ++i;   // $$ $' $L $N $R $T 之类：吃掉这一个字符
            continue;
        }
        if (c == q) {
            if (i + 1 < s.size() && s[i + 1] == q) { i += 2; continue; }  // 引号翻倍
            *end = i + 1;
            return true;
        }
        ++i;
    }
    return false;   // 未闭合：按行尾处理，不吞掉整篇
}

}  // namespace

VarScope::VarScope()
{
    // 关键字/基本类型天然不是变量引用，构造时即入非变量集
    m_nonVar = Keywords();
    m_nonVar.unite(BasicTypeNames());
}

void VarScope::AddDeclared(const QStringList& names)
{
    for (const QString& n : names) {
        const QString t = n.trimmed();
        if (!t.isEmpty()) m_declared.insert(t.toLower());
    }
}

void VarScope::AddDeclaredTyped(const std::map<std::string, std::string>& decls)
{
    for (const auto& kv : decls) {
        const QString n = QString::fromStdString(kv.first).trimmed();
        if (n.isEmpty()) continue;
        const QString low = n.toLower();
        m_declared.insert(low);
        // 已有类型不覆盖：多次并表时"先到先得"，与 m_declared 的语义一致
        m_declTypes.emplace(low.toStdString(), kv.second);
    }
}

const std::map<std::string, std::string>& VarScope::Declared() const
{
    return m_declTypes;
}

void VarScope::AddNonVar(const QStringList& names)
{
    for (const QString& n : names) {
        const QString t = n.trimmed();
        if (!t.isEmpty()) m_nonVar.insert(t.toLower());
    }
}

void VarScope::Clear()
{
    m_declared.clear();
    m_declTypes.clear();
    m_nonVar = Keywords();
    m_nonVar.unite(BasicTypeNames());
}

bool VarScope::IsDeclared(const QString& name) const
{
    return m_declared.contains(name.toLower());
}

bool VarScope::IsNonVar(const QString& name) const
{
    return m_nonVar.contains(name.toLower());
}

bool VarScope::IsIdent(const QString& s)
{
    return IdentPattern().match(s).hasMatch();
}

bool VarScope::IsUndeclaredName(const QString& name) const
{
    const QString n = name.trimmed();
    if (n.isEmpty()) return false;
    if (IsDeclared(n) || IsNonVar(n)) return false;
    // 直接地址与特殊形态不是变量
    if (n.startsWith(QLatin1Char('%'))) return false;
    return true;
}

QStringList VarScope::UndeclaredAmong(const QStringList& names) const
{
    QStringList out;
    QSet<QString> seen;   // 按小写去重：IEC 标识符比较不区分大小写，
                          // "a" 与 "A" 在这里是同一个名字（同名重复声明本就不合法）
    for (const QString& n : names) {
        const QString t = n.trimmed();
        if (t.isEmpty()) continue;
        const QString key = t.toLower();
        if (seen.contains(key)) continue;
        seen.insert(key);
        if (IsUndeclaredName(t)) out << t;
    }
    return out;
}

QList<UndeclaredRef> VarScope::ScanSt(const QString& text) const
{
    return ScanSource(text, /*stopAtParenCall=*/true, /*labelIsIdent=*/false);
}

QList<UndeclaredRef> VarScope::ScanIl(const QString& text) const
{
    return ScanSource(text, /*stopAtParenCall=*/true, /*labelIsIdent=*/true);
}

QList<VarRef> VarScope::ScanStRefs(const QString& text) const
{
    return ScanSource(text, /*stopAtParenCall=*/true, /*labelIsIdent=*/false,
                      /*declaredOnly=*/true);
}

QList<VarRef> VarScope::ScanIlRefs(const QString& text) const
{
    return ScanSource(text, /*stopAtParenCall=*/true, /*labelIsIdent=*/true,
                      /*declaredOnly=*/true);
}

QList<UndeclaredRef> VarScope::ScanSource(const QString& text, bool stopAtParenCall,
                                          bool labelIsIdent, bool declaredOnly) const
{
    QList<UndeclaredRef> out;
    const QStringList lines = text.split(QLatin1Char('\n'));

    bool inBlockComment = false;   // (* ... *) 跨行延续
    bool inVarSection = false;     // VAR .. END_VAR 段内（声明，非引用）
    // 圆括号深度：命名参数调用 `fb(IN := x, PT := y)` 里，形参名（IN/PT/...）
    // 既不是变量也不是关键字，光看 `名字 :=` 会被误判成"未声明变量"而标红
    // （StSweep 那页 swFb1(IN := swP1, ...) 整片红就是这个误报）。进入括号
    // 后把"紧跟 := 的标识符"当形参名跳过 —— 这是 IEC 命名参数调用的固定形态。
    int parenDepth = 0;

    for (int lineNo = 0; lineNo < lines.size(); ++lineNo) {
        // 行尾 \r 保留在串里：这样列号与 QTextBlock 的字符下标严格同源
        // （波浪线与"跳到该处"都靠这个对齐）
        const QString s = lines[lineNo];
        int i = 0;
        const int n = s.size();

        // 行首是否只有空白（IL 标签判定用）
        int firstNonWs = 0;
        while (firstNonWs < n && (s[firstNonWs] == QChar(' ') ||
                                  s[firstNonWs] == QChar('\t')))
            ++firstNonWs;

        while (i < n) {
            // ---- 跨行块注释 ----
            if (inBlockComment) {
                const int e = s.indexOf(QLatin1String("*)"), i);
                if (e < 0) { i = n; break; }
                i = e + 2;
                inBlockComment = false;
                continue;
            }
            const QChar c = s[i];
            // ---- 行注释 ----
            if (c == QChar('/') && i + 1 < n && s[i + 1] == QChar('/')) break;
            // ---- 块注释 ----
            if (c == QChar('(') && i + 1 < n && s[i + 1] == QChar('*')) {
                const int e = s.indexOf(QLatin1String("*)"), i + 2);
                if (e < 0) { inBlockComment = true; i = n; break; }
                i = e + 2;
                continue;
            }
            // ---- 字符串字面量 ----
            if (c == QChar('\'') || c == QChar('"')) {
                int end = 0;
                if (SkipStringLiteral(s, i, c == QChar('"'), &end)) { i = end; continue; }
                ++i;
                continue;
            }
            // ---- 编译指示 {…} ----
            if (c == QChar('{')) {
                const int e = s.indexOf(QLatin1Char('}'), i + 1);
                if (e < 0) { i = n; break; }
                i = e + 1;
                continue;
            }
            // ---- 直接地址 %IX1.0 ----
            if (c == QChar('%')) {
                ++i;
                while (i < n && (IsIdentChar(s[i]) || s[i] == QChar('.')))
                    ++i;
                continue;
            }
            // ---- 数字（含 16#FF / 8#7 / 2#1010 / 1.5 / 1e3 / T#1s 的数字部分）----
            if (c.isDigit()) {
                while (i < n && (s[i].isLetterOrNumber() || s[i] == QChar('.') ||
                                  s[i] == QChar('#')))
                    ++i;
                continue;
            }
            // ---- 括号深度（命名参数调用的形参判定要用）----
            if (c == QChar('(')) { ++parenDepth; ++i; continue; }
            if (c == QChar(')')) { if (parenDepth > 0) --parenDepth; ++i; continue; }
            // ---- 标识符 ----
            if (IsIdentStart(c)) {
                const int start = i;
                while (i < n && IsIdentChar(s[i])) ++i;
                const QString word = s.mid(start, i - start);
                const QString low = word.toLower();

                // 声明段切换
                if (VarBlockKeywords().contains(low)) { inVarSection = true; continue; }
                if (low == QLatin1String("end_var")) { inVarSection = false; continue; }
                if (inVarSection) continue;               // 段内是声明，跳过
                if (m_nonVar.contains(low)) continue;     // 关键字/类型/POU/函数/成员
                if (labelIsIdent && IlMnemonics().contains(low)) continue;  // IL 助记符
                // 波浪线路径要"没声明的"，交叉引用路径要"声明过的"，其余跳过规则
                // 完全共用 —— 两份判据各写一遍迟早会漂。
                if (declaredOnly ? !m_declared.contains(low)
                                 : m_declared.contains(low)) continue;

                // 前一个非空白字符：`.` 后面是结构体/FB 实例成员，`#` 后面是枚举值
                int p = start - 1;
                while (p >= 0 && (s[p] == QChar(' ') || s[p] == QChar('\t'))) --p;
                if (p >= 0 && (s[p] == QChar('.') || s[p] == QChar('#'))) continue;

                // 后面紧跟 `(`：函数/FB 调用
                if (stopAtParenCall) {
                    int q = i;
                    while (q < n && (s[q] == QChar(' ') || s[q] == QChar('\t'))) ++q;
                    if (q < n && s[q] == QChar('(')) continue;
                }

                // 命名参数调用里的形参名：在括号内且紧跟 `:=`（输入/输出参数赋值）
                // 或 `=>`（输出绑定）。这些名字属于被调对象的接口，不是本 POU 的
                // 变量，按未声明标红是误报。
                //
                // `=>` 必须一起认：IEC 61131-3 里 `fb(Axis => AX0)` 是**输出参数
                // 绑定**，运动/轴类 FB（MC_SetAxisST 等）全靠它传轴实例。早期只认
                // `:=`，于是这类调用的形参名（Axis/Q/R…）满屏被当未声明变量标红，
                // 而实参 AX0 反倒没人管 —— 恰好把"该报的"和"不该报的"搞反了。
                //
                // `=` 仍不算：那是比较（`IF (a = b) THEN`），不是形参。
                if (parenDepth > 0) {
                    int q = i;
                    while (q < n && (s[q] == QChar(' ') || s[q] == QChar('\t'))) ++q;
                    if (q < n && s[q] == QChar(':') && q + 1 < n &&
                        s[q + 1] == QChar('='))
                        continue;
                    if (q + 1 < n && s[q] == QChar('=') &&
                        s[q + 1] == QChar('>'))
                        continue;
                }

                // 紧跟 `#`：时间字面量类型前缀（T#100ms / TIME#5s）或枚举限定名
                // （Mode#OFF）。按**形态**判定而不是按名字——把 T/D/TOD 这些名字
                // 拉黑会连叫 t、D 的正常变量一起放过，那是更隐蔽的漏报。
                if (i < n && s[i] == QChar('#')) continue;

                // IL 行首 `name:` 是标签
                if (labelIsIdent && start == firstNonWs) {
                    int q = i;
                    while (q < n && (s[q] == QChar(' ') || s[q] == QChar('\t'))) ++q;
                    if (q < n && s[q] == QChar(':')) continue;
                }

                out.append({lineNo, start, static_cast<int>(word.size()), word});
                continue;
            }
            ++i;
        }
    }
    return out;
}
