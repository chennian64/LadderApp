// ST 语法高亮实现。配色按应用调色板亮度自动选择：亮色主题沿用浅色背景
// 惯例（关键字深蓝加粗、类型墨绿、数字暗紫、注释绿色、运算符暗橙）；
// 暗色主题用 Dark+ 风格浅色系（关键字亮蓝、类型青绿、数字浅绿、注释灰绿、
// 运算符橙）。关键字大小写不敏感（与 StParser 一致）。
#include "StHighlighter.h"

#include <QGuiApplication>
#include <QPalette>
#include <QSet>

namespace {

struct ThemeColors {
    QColor keyword;   // 关键字
    QColor type;      // 数据类型
    QColor number;    // 数字字面量
    QColor comment;   // 行/块注释
    QColor op;        // 运算符/分隔符
};

// 窗口背景亮度 < 128 视为暗色主题（ApplyDarkTheme 在窗口创建前设置调色板，
// 因此构造时判定即可）
bool IsDarkTheme()
{
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}

ThemeColors ColorsForCurrentTheme()
{
    if (IsDarkTheme())
        return {QColor(0x56, 0x9c, 0xd6), QColor(0x4e, 0xc9, 0xb0),
                QColor(0xb5, 0xce, 0xa8), QColor(0x6a, 0x99, 0x55),
                QColor(0xce, 0x91, 0x78)};
    return {QColor(0, 0, 139), QColor(0, 106, 78), QColor(128, 0, 128),
            QColor(0, 128, 0), QColor(176, 64, 0)};
}

} // namespace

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
    const ThemeColors c = ColorsForCurrentTheme();

    // 关键字（与 stengine StParser 的 kKeywords 一致）
    static const char* kKeywords[] = {
        "PROGRAM", "END_PROGRAM",
        "FUNCTION_BLOCK", "END_FUNCTION_BLOCK",
        "FUNCTION", "END_FUNCTION",
        "TYPE", "END_TYPE", "STRUCT", "END_STRUCT",
        "VAR", "VAR_INPUT", "VAR_OUTPUT", "END_VAR",
        "IF", "THEN", "ELSIF", "ELSE", "END_IF",
        "CASE", "OF", "END_CASE",
        "FOR", "TO", "BY", "DO", "END_FOR",
        "WHILE", "END_WHILE",
        "REPEAT", "UNTIL", "END_REPEAT",
        "ARRAY", "AND", "OR", "XOR", "NOT", "MOD", "EXIT",
    };

    QTextCharFormat kwFormat;
    kwFormat.setForeground(c.keyword);
    kwFormat.setFontWeight(QFont::Bold);
    QString kwAlt;
    for (const char* k : kKeywords) {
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

    // 数据类型
    QTextCharFormat typeFormat;
    typeFormat.setForeground(c.type);
    typeFormat.setFontWeight(QFont::Bold);
    m_rules.push_back({QRegularExpression(
                           "\\b(?:BOOL|INT|DINT)\\b",
                           QRegularExpression::CaseInsensitiveOption),
                       typeFormat});

    // 十进制整数字面量
    QTextCharFormat numFormat;
    numFormat.setForeground(c.number);
    m_rules.push_back({QRegularExpression("\\b\\d+\\b"), numFormat});

    // 行注释 //
    QTextCharFormat lineCommentFormat;
    lineCommentFormat.setForeground(c.comment);
    m_rules.push_back({QRegularExpression("//[^\n]*"), lineCommentFormat});

    // 运算符 / 分隔符
    QTextCharFormat opFormat;
    opFormat.setForeground(c.op);
    m_rules.push_back({QRegularExpression(":="
                                         "|<>|<=|>=|[-+*/=<>():;,]"),
                       opFormat});

    // 跨行块注释 (* ... *)
    m_blockCommentFormat.setForeground(c.comment);
    m_commentStart = QRegularExpression(R"(\(\*)");
    m_commentEnd = QRegularExpression(R"(\*\))");

    // 未声明变量：红色波浪下划线 + 红字（红字是必要的——暗色主题下纯波浪线
    // 在深底上几乎看不见，亮色主题下则靠红字与普通变量名区分）
    const QColor err = IsDarkTheme() ? QColor(0xff, 0x6b, 0x6b)
                                     : QColor(0xc0, 0x20, 0x20);
    m_undeclaredFormat.setForeground(err);
    m_undeclaredFormat.setFontUnderline(true);
    m_undeclaredFormat.setUnderlineStyle(QTextCharFormat::WaveUnderline);
}

void StHighlighter::highlightBlock(const QString& text)
{
    // 1) 继承上一块的块注释状态（previousBlockState：-1 无，1 = 注释中）
    int state = 0;
    setCurrentBlockState(0);
    int pos = 0;
    if (previousBlockState() == 1) {
        const auto end = m_commentEnd.match(text);
        if (!end.hasMatch()) {
            setFormat(0, text.length(), m_blockCommentFormat);
            setCurrentBlockState(1);
            return;   // 整行都在注释里，没有可标注的标识符
        }
        const int len = end.capturedEnd();
        setFormat(0, len, m_blockCommentFormat);
        pos = len;
        setCurrentBlockState(0);
    }
    state = currentBlockState();

    // 2) 其余部分按规则高亮，并处理本块内新开的块注释
    while (pos < text.length()) {
        // 先应用普通规则（只在非注释区间内）
        int commentStart = text.length();
        const auto cs = m_commentStart.match(text, pos);
        if (cs.hasMatch())
            commentStart = cs.capturedStart();

        for (const Rule& r : m_rules) {
            auto it = r.pattern.globalMatch(text, pos);
            while (it.hasNext()) {
                const auto m = it.next();
                const int s = m.capturedStart();
                if (s >= commentStart)
                    break;
                setFormat(s, m.capturedLength(), r.format);
            }
        }

        if (!cs.hasMatch())
            break;

        // 块注释：找闭合，找不到则标记块状态延续到下一行
        const auto ce = m_commentEnd.match(text, cs.capturedEnd());
        if (!ce.hasMatch()) {
            setFormat(cs.capturedStart(), text.length() - cs.capturedStart(),
                      m_blockCommentFormat);
            setCurrentBlockState(1);
            state = 1;
            break;
        }
        const int len = ce.capturedEnd() - cs.capturedStart();
        setFormat(cs.capturedStart(), len, m_blockCommentFormat);
        pos = ce.capturedEnd();
    }
    Q_UNUSED(state);

    // 3) 语义标注放最后：setFormat 是"后写覆盖先写"，放在规则之后才能保证
    //    波浪线不会被前面的规则刷掉
    ApplyUndeclared(text);
}

// 未声明变量的红色波浪线。独立于上面的规则循环再扫一遍，是为了让扫描逻辑
// 自成一体（自己判注释/字符串），不与规则循环的区间切分纠缠。
void StHighlighter::ApplyUndeclared(const QString& text)
{
    if (m_undeclared.isEmpty()) return;
    const int n = text.length();
    int i = 0;
    // 本行开头是否还困在上一行延续下来的块注释里
    if (previousBlockState() == 1) {
        const int e = text.indexOf(QLatin1String("*)"));
        if (e < 0) return;   // 整行都是注释
        i = e + 2;
    }
    while (i < n) {
        const QChar c = text[i];
        // 行注释：整行余下都是注释
        if (c == QChar('/') && i + 1 < n && text[i + 1] == QChar('/')) return;
        // 块注释
        if (c == QChar('(') && i + 1 < n && text[i + 1] == QChar('*')) {
            const int e = text.indexOf(QLatin1String("*)"), i + 2);
            if (e < 0) return;
            i = e + 2;
            continue;
        }
        // 字符串字面量：'...' 与 "..."（注释里提到变量名不算未声明引用）
        if (c == QChar('\'') || c == QChar('"')) {
            const QChar q = c;
            ++i;
            while (i < n) {
                if (text[i] == QChar('$') && i + 1 < n) { i += 2; continue; }
                if (text[i] == q) {
                    if (i + 1 < n && text[i + 1] == q) { i += 2; continue; }
                    ++i;
                    break;
                }
                ++i;
            }
            continue;
        }
        // 标识符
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
