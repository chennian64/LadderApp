#pragma once
// ST 源码语法高亮：关键字（IEC 61131-3 子集，大小写不敏感）、数据类型、
// 数字字面量、行/块注释、运算符。基于 QSyntaxHighlighter；跨行块注释
// (* ... *) 用 blockState 延续（1 = 注释内）。
#include <QSyntaxHighlighter>
#include <QRegularExpression>
#include <QTextCharFormat>
#include <vector>

class StHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit StHighlighter(QTextDocument* doc);
    ~StHighlighter() override;
    // 主题切换（深/浅）后按当前调色板重建配色规则并重高亮全部实例
    static void RetuneAll();

protected:
    void highlightBlock(const QString& text) override;

private:
    void BuildRules();   // 构造与 RetuneAll 共用
    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    std::vector<Rule> m_rules;
    QTextCharFormat m_blockCommentFormat;
    QRegularExpression m_commentStart;  // "(*"
    QRegularExpression m_commentEnd;    // "*)"
};
