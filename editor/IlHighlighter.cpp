// IL 语法高亮实现。配色与 StHighlighter 同一主题体系（暗色 Dark+ 风格）。
#include "IlHighlighter.h"

#include <QGuiApplication>
#include <QPalette>
#include <QSet>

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

void IlHighlighter::BuildRules()
{
    m_rules.clear();
    const QColor win = QGuiApplication::palette().color(QPalette::Window);
    const bool dark = win.lightness() < 128;
    const QColor keyword = dark ? QColor(0x56, 0x9c, 0xd6) : QColor(0, 0, 139);
    const QColor number = dark ? QColor(0xb5, 0xce, 0xa8) : QColor(128, 0, 128);
    const QColor comment = dark ? QColor(0x6a, 0x99, 0x55) : QColor(0, 128, 0);
    const QColor label = dark ? QColor(0xe8, 0x8b, 0x3a) : QColor(176, 64, 0);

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
}
