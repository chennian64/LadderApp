// IL 语法高亮实现。配色与 StHighlighter 同源：EditorSettings（选项→编辑器
// 页可自定义，深/浅主题各一套；未自定义回落内置默认，即此前的 Dark+ 风格）。
#include "IlHighlighter.h"

#include "EditorSettings.h"

#include <QSet>

using namespace ladderapp;   // TokenRole / EditorSettings 均为 ladderapp 直接成员

namespace {
// 活跃实例注册表：主题切换后统一重建配色（构造注册 / 析构注销）
QSet<IlHighlighter*>& Registry()
{
    static QSet<IlHighlighter*> s;
    return s;
}
} // namespace

IlHighlighter::IlHighlighter(QTextDocument* doc) : QSyntaxHighlighter(doc)
{
    Registry().insert(this);
    BuildRules();
}

IlHighlighter::~IlHighlighter()
{
    Registry().remove(this);
}

void IlHighlighter::RetuneAll()
{
    for (IlHighlighter* h : Registry()) {
        h->BuildRules();
        h->rehighlight();
    }
}

void IlHighlighter::SetUndeclared(const QSet<QString>& lowerNames)
{
    if (m_undeclared == lowerNames) return;   // 词表没变就别整篇重画
    m_undeclared = lowerNames;
    rehighlight();
}

void IlHighlighter::BuildRules()
{
    m_rules.clear();
    const QColor keyword = EditorSettings::TokenColor(TokenRole::Keyword);
    const QColor number = EditorSettings::TokenColor(TokenRole::Number);
    const QColor comment = EditorSettings::TokenColor(TokenRole::Comment);
    const QColor label = EditorSettings::TokenColor(TokenRole::Label);

    // 指令助记符（行首）—— 与 IlEngine 的派发表保持一致
    QTextCharFormat kwFormat;
    kwFormat.setForeground(keyword);
    kwFormat.setFontWeight(QFont::Bold);
    m_rules.push_back({QRegularExpression(
                           QStringLiteral("\\b(?:LD|LDN|ST|STN|S|R|AND|ANDN|OR|ORN|"
                                          "XOR|XORN|NOT|ADD|SUB|MUL|DIV|MOD|GT|LT|GE|LE|"
                                          "EQ|NE|JMP|JMPC|JMPCN|RET|RETC|RETCN)\\b"),
                           QRegularExpression::CaseInsensitiveOption),
                       kwFormat});

    // 标签 "name:"
    QTextCharFormat labelFormat;
    labelFormat.setForeground(label);
    labelFormat.setFontWeight(QFont::Bold);
    m_rules.push_back({QRegularExpression(QStringLiteral("^\\s*[A-Za-z_][A-Za-z0-9_]*:")),
                       labelFormat});

    // 数字：十进制 / 16#hex / 8#oct / 2#bin
    QTextCharFormat numFormat;
    numFormat.setForeground(number);
    m_rules.push_back({QRegularExpression(QStringLiteral(
                           "\\b(?:16#[0-9A-Fa-f]+|8#[0-7]+|2#[01]+|\\d+)\\b")),
                       numFormat});

    // TRUE / FALSE
    m_rules.push_back({QRegularExpression(QStringLiteral("\\b(?:TRUE|FALSE)\\b"),
                                          QRegularExpression::CaseInsensitiveOption),
                       numFormat});

    // 行注释 //
    QTextCharFormat commentFormat;
    commentFormat.setForeground(comment);
    m_rules.push_back({QRegularExpression(QStringLiteral("//[^\n]*")), commentFormat});

    // 块注释 (* ... *)（单行内；跨行由 IL 编辑器不做延续高亮，可接受）
    m_rules.push_back({QRegularExpression(QStringLiteral(R"(\(\*.*?\*\))")), commentFormat});

    // 未声明变量：红色波浪下划线 + 红字（与 StHighlighter 同一套取值）
    m_undeclaredFormat.setForeground(EditorSettings::TokenColor(TokenRole::Error));
    m_undeclaredFormat.setFontUnderline(true);
    m_undeclaredFormat.setUnderlineStyle(QTextCharFormat::WaveUnderline);
}

void IlHighlighter::highlightBlock(const QString& text)
{
    for (const Rule& r : m_rules) {
        auto it = r.pattern.globalMatch(text);
        while (it.hasNext()) {
            const auto m = it.next();
            setFormat(m.capturedStart(), m.capturedLength(), r.format);
        }
    }
    // 语义标注放最后：setFormat 后写覆盖先写
    ApplyUndeclared(text);
}

// 未声明变量的红色波浪线。跳过注释、字符串，以及行首 `name:` 标签。
void IlHighlighter::ApplyUndeclared(const QString& text)
{
    if (m_undeclared.isEmpty()) return;
    const int n = text.length();
    int firstNonWs = 0;
    while (firstNonWs < n && (text[firstNonWs] == QChar(' ') ||
                              text[firstNonWs] == QChar('\t')))
        ++firstNonWs;
    int i = 0;
    while (i < n) {
        const QChar c = text[i];
        if (c == QChar('/') && i + 1 < n && text[i + 1] == QChar('/')) return;
        if (c == QChar('(') && i + 1 < n && text[i + 1] == QChar('*')) {
            const int e = text.indexOf(QLatin1String("*)"), i + 2);
            if (e < 0) return;
            i = e + 2;
            continue;
        }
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
        if (c.isLetter() || c == QChar('_')) {
            const int start = i;
            while (i < n && (text[i].isLetterOrNumber() || text[i] == QChar('_')))
                ++i;
            // 行首 `name:` 是标签，不是变量引用
            bool isLabel = false;
            if (start == firstNonWs) {
                int q = i;
                while (q < n && (text[q] == QChar(' ') || text[q] == QChar('\t'))) ++q;
                isLabel = q < n && text[q] == QChar(':');
            }
            if (!isLabel &&
                m_undeclared.contains(text.mid(start, i - start).toLower()))
                setFormat(start, i - start, m_undeclaredFormat);
            continue;
        }
        ++i;
    }
}
