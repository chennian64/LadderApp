#pragma once
// ST 源码语法高亮：关键字（IEC 61131-3 子集，大小写不敏感）、数据类型、
// 数字与 IEC 字面量（16#FF00 / T#1.5s / D#2024-01-01 / %QX0.3）、
// 行/块注释、运算符。基于 QSyntaxHighlighter；跨行块注释 (* ... *) 用
// blockState 延续，存的是**嵌套深度**（0 = 不在注释里），与词法器的深度计数同口径。
//
// 叠加一层语义标注：SetUndeclared() 灌入"当前 POU 作用域内没有声明"的
// 变量名（VarScope 算出），这些名字在正文里画**红色波浪下划线**。扫描只认
// 标识符，跳过注释与字符串字面量，所以注释里提到某个未声明变量不会误标。
#include <QSyntaxHighlighter>
#include <QRegularExpression>
#include <QSet>
#include <QTextCharFormat>
#include <vector>
#include "StCommentScan.h"   // IecLineScan：与 IL 高亮共用同一份注释/字符串扫描

class StHighlighter : public QSyntaxHighlighter {
    Q_OBJECT
public:
    explicit StHighlighter(QTextDocument* doc);
    ~StHighlighter() override;
    // 主题切换（深/浅）后按当前调色板重建配色规则并重高亮全部实例
    static void RetuneAll();

    // 未声明变量名集合（**小写**；比较也不区分大小写，与 IEC 标识符口径一致）。
    // 每次灌入都会整篇重高亮。传空集合即取消全部波浪线。
    void SetUndeclared(const QSet<QString>& lowerNames);

protected:
    void highlightBlock(const QString& text) override;

private:
    void BuildRules();   // 构造与 RetuneAll 共用
    // 在本行的注释/字符串区间之外找未声明标识符并画波浪线
    void ApplyUndeclared(const QString& text, const IecLineScan& sc);
    struct Rule {
        QRegularExpression pattern;
        QTextCharFormat format;
    };
    std::vector<Rule> m_rules;
    QTextCharFormat m_commentFormat;   // 行注释与块注释同色
    QTextCharFormat m_stringFormat;
    QSet<QString> m_undeclared;
    QTextCharFormat m_undeclaredFormat;
};
