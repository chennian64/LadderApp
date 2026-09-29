#pragma once
// IL（指令表）语法高亮：指令助记符 / 标签 / 数字 / 注释 / 操作数前缀基数。
//
// 叠加一层语义标注：SetUndeclared() 灌入未声明的变量名（VarScope 算出），
// 这些名字画**红色波浪下划线**。注释与字符串里的同名文字不算引用。
#include <QSyntaxHighlighter>
#include <QRegularExpression>
#include <QSet>
#include <QTextCharFormat>

class IlHighlighter : public QSyntaxHighlighter
{
    Q_OBJECT
public:
    explicit IlHighlighter(QTextDocument* doc);
    ~IlHighlighter() override;
    // 主题切换（深/浅）后按当前调色板重建配色规则并重高亮全部实例
    static void RetuneAll();

    // 未声明变量名集合（**小写**）。传空集合即取消全部波浪线。
    void SetUndeclared(const QSet<QString>& lowerNames);

protected:
    void highlightBlock(const QString& text) override;

private:
    void BuildRules();   // 构造与 RetuneAll 共用
    void ApplyUndeclared(const QString& text);
    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    QVector<Rule> m_rules;
    QSet<QString> m_undeclared;
    QTextCharFormat m_undeclaredFormat;
};
