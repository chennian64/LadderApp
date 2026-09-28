#pragma once
// IL（指令表）语法高亮：指令助记符 / 标签 / 数字 / 注释 / 操作数前缀基数。
#include <QSyntaxHighlighter>
#include <QRegularExpression>

class IlHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit IlHighlighter(QTextDocument* doc);
    ~IlHighlighter() override;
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
    QVector<Rule> m_rules;
};
