// ST 语法高亮实现。配色来自 EditorSettings（深/浅主题各一套，选项→编辑器
// 页可自定义；未自定义的角色回落内置默认，即此前的 Dark+/浅色惯例两套）。
// 关键字大小写不敏感（与 StParser 一致）。
#include "StHighlighter.h"

#include "EditorSettings.h"
#include "StCommentScan.h"
#include "StTokens.h"

#include <QSet>

using namespace ladderapp;   // TokenRole / EditorSettings 均为 ladderapp 直接成员

namespace {
// 活跃实例注册表：主题切换后统一重建配色（构造注册 / 析构注销）
QSet<StHighlighter*>& Registry()
{
    static QSet<StHighlighter*> s;
    return s;
}
} // namespace

StHighlighter::StHighlighter(QTextDocument* doc)
    : QSyntaxHighlighter(doc)
{
    Registry().insert(this);
    BuildRules();
}

StHighlighter::~StHighlighter()
{
    Registry().remove(this);
}

void StHighlighter::RetuneAll()
{
    for (StHighlighter* h : Registry()) {
        h->BuildRules();
        h->rehighlight();
    }
}

void StHighlighter::SetUndeclared(const QSet<QString>& lowerNames)
{
    if (m_undeclared == lowerNames) return;   // 词表没变就别整篇重画
    m_undeclared = lowerNames;
    rehighlight();
}

void StHighlighter::BuildRules()
{
    m_rules.clear();

    // 关键字（与 stengine StParser 的 kKeywords 大体一致；词表见 StTokens.h）
    QTextCharFormat kwFormat;
    kwFormat.setForeground(EditorSettings::TokenColor(TokenRole::Keyword));
    kwFormat.setFontWeight(QFont::Bold);
    QString kwAlt;
    for (const QString& k : StKeywords()) {
        if (!kwAlt.isEmpty())
            kwAlt += '|';
        kwAlt += k;
    }
    // 关键字可含下划线，边界用 \b 保证前缀匹配（END_IF 不误中 END_IFX 无所谓，
    // 后面还有 IdentChar）
    m_rules.push_back({QRegularExpression(
                           QString("\\b(?:%1)\\b").arg(kwAlt),
                           QRegularExpression::CaseInsensitiveOption),
                       kwFormat});

    // 数据类型（全量词表；此前只认 BOOL|INT|DINT，与补全词表脱节）
    QTextCharFormat typeFormat;
    typeFormat.setForeground(EditorSettings::TokenColor(TokenRole::Type));
    typeFormat.setFontWeight(QFont::Bold);
    QString typeAlt;
    for (const QString& t : StTypes()) {
        if (!typeAlt.isEmpty())
            typeAlt += '|';
        typeAlt += t;
    }
    m_rules.push_back({QRegularExpression(
                           QString("\\b(?:%1)\\b").arg(typeAlt),
                           QRegularExpression::CaseInsensitiveOption),
                       typeFormat});

    // 运算符 / 分隔符（排在数字/字面量之前：后写的 setFormat 覆盖先写，
    // D#2024-01-01 里那两根减号、TOD#10:30:00 里的冒号才不会露出运算符色）
    QTextCharFormat opFormat;
    opFormat.setForeground(EditorSettings::TokenColor(TokenRole::Operator));
    m_rules.push_back({QRegularExpression(":="
                                         "|<>|<=|>=|[-+*/=<>():;,]"),
                       opFormat});

    // 十进制整数/实数（含 1_000 分隔、1.5 小数、1e-3 指数）
    QTextCharFormat numFormat;
    numFormat.setForeground(EditorSettings::TokenColor(TokenRole::Number));
    m_rules.push_back({StNumberRegex(), numFormat});

    // IEC 字面量族与直接变量：16#FF00 / 2#1010_1010 / T#1.5s / D#2024-01-01 /
    // TOD#10:30:00 / %QX0.3 —— 词表见 StTokens.h（时间族前缀与词法共用一张表）。
    // 排在普通数字之后：整条覆盖 16#FF 里"16"那一小截，颜色才连得上
    m_rules.push_back({StLiteralRegex(), numFormat});

    // 注释与字符串不进 m_rules：起点要按"字符串外的 //"判（'http://' 不是注释）、
    // 块注释要按嵌套深度跨行延续，regex 判不了。改由 highlightBlock 用
    // ScanIecLine 扫出区间后整段刷色。
    m_commentFormat.setForeground(EditorSettings::TokenColor(TokenRole::Comment));
    m_stringFormat.setForeground(EditorSettings::TokenColor(TokenRole::String));

    // 未声明变量：红色波浪下划线 + 红字（红字是必要的——暗色主题下纯波浪线
    // 在深底上几乎看不见，亮色主题下则靠红字与普通变量名区分）
    m_undeclaredFormat.setForeground(
        EditorSettings::TokenColor(TokenRole::Error));
    m_undeclaredFormat.setFontUnderline(true);
    m_undeclaredFormat.setUnderlineStyle(QTextCharFormat::WaveUnderline);
}

void StHighlighter::highlightBlock(const QString& text)
{
    // 1) 行首状态：上一行留下的块注释嵌套深度（blockState；-1 = 没有）
    const int openDepth = previousBlockState() > 0 ? previousBlockState() : 0;
    const IecLineScan sc = ScanIecLine(text, openDepth);
    setCurrentBlockState(sc.depth);

    // 2) 词法着色只在代码区里做：起点落在注释里的匹配一概跳过
    for (const Rule& r : m_rules) {
        auto it = r.pattern.globalMatch(text);
        while (it.hasNext()) {
            const auto m = it.next();
            const int s = m.capturedStart();
            if (sc.InComment(s)) continue;
            setFormat(s, m.capturedLength(), r.format);
        }
    }

    // 3) 字符串、注释整段刷色（顺序在后，覆盖规则色）
    for (const IecSpan& s : sc.strings) setFormat(s.start, s.len, m_stringFormat);
    for (const IecSpan& c : sc.comments) setFormat(c.start, c.len, m_commentFormat);

    // 4) 语义标注放最后：setFormat 是"后写覆盖先写"，放在规则之后才能保证
    //    波浪线不会被前面的规则刷掉
    ApplyUndeclared(text, sc);
}

// 未声明变量的红色波浪线。独立于上面的规则循环再扫一遍，是为了让扫描逻辑
// 不与规则循环的区间切分纠缠；注释/字符串的判定共用 ScanIecLine，
// 两处对 'http://' 的说法必须一致。
void StHighlighter::ApplyUndeclared(const QString& text, const IecLineScan& sc)
{
    if (m_undeclared.isEmpty()) return;
    const int n = text.length();
    for (int i = 0; i < n; ) {
        const int cend = sc.SkipComment(i);
        if (cend >= 0) { i = cend; continue; }
        const QChar c = text[i];
        if (c == QChar('\'') || c == QChar('"')) { i = SkipIecString(text, i); continue; }
        if (c.isLetter() || c == QChar('_')) {
            const int start = i;
            while (i < n && (text[i].isLetterOrNumber() || text[i] == QChar('_')))
                ++i;
            if (m_undeclared.contains(text.mid(start, i - start).toLower()))
                setFormat(start, i - start, m_undeclaredFormat);
            continue;
        }
        ++i;
    }
}
