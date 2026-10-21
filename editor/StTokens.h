#pragma once
// ST 词法表：关键字与数据类型词表，StEditor（补全）与 StHighlighter（高亮）
// 共用这一份。此前两处各存一份且不一致（高亮只认 3 个类型、补全缺
// TYPE/STRUCT/ARRAY 等结构关键字），这里取两份的并集：高亮/补全比解析
// 宽松无妨（多着色/多建议一个词不产生错误），反向缺词才是坑。
// 与 stengine StParser 的 kKeywords 大体对齐，但不必严格一致。
#include <QRegularExpression>
#include <QStringList>
#include <algorithm>
#include <ladderapp/st/StEngine.hpp>   // StTimeLiteralPrefixes()：时间族前缀表

// 函数内静态共享实例，避免全局初始化顺序问题
inline const QStringList& StKeywords()
{
    static const QStringList k = {
        "PROGRAM", "END_PROGRAM",
        "FUNCTION_BLOCK", "END_FUNCTION_BLOCK",
        "FUNCTION", "END_FUNCTION",
        "TYPE", "END_TYPE", "STRUCT", "END_STRUCT",
        "VAR", "VAR_INPUT", "VAR_OUTPUT", "VAR_IN_OUT",
        "VAR_GLOBAL", "VAR_TEMP", "VAR_EXTERNAL", "END_VAR",
        "AT", "RETAIN", "PERSISTENT",   // 定位/保持属性（全局变量 IO 定位、掉电保持）
        "IF", "THEN", "ELSIF", "ELSE", "END_IF",
        "CASE", "OF", "END_CASE",
        "FOR", "TO", "BY", "DO", "END_FOR",
        "WHILE", "END_WHILE",
        "REPEAT", "UNTIL", "END_REPEAT",
        "ARRAY", "AND", "OR", "XOR", "NOT", "MOD", "EXIT", "RETURN",
        "SHL", "SHR", "ROL", "ROR",   // IEC 61131-3 标准函数（移位/循环移位）
        // OOP（第 3 版）
        "METHOD", "END_METHOD", "PROPERTY", "EXTENDS", "ABSTRACT", "OVERRIDE", "FINAL",
        "THIS", "SUPER",
        // OOP M2：接口与实现声明（INTERFACE 只有方法签名、由 FB 用 IMPLEMENTS 兑现）
        "INTERFACE", "END_INTERFACE", "IMPLEMENTS",
        "TRUE", "FALSE",
    };
    return k;
}

inline const QStringList& StTypes()
{
    static const QStringList k = {
        "BOOL", "SINT", "INT", "DINT", "LINT",
        "USINT", "UINT", "UDINT", "ULINT",
        "BYTE", "WORD", "DWORD",
        "REAL", "TIME",
    };
    return k;
}

// ---- 字面量与直接地址的正则（ST/IL 高亮共用一份）----
//
// 口径跟着词法器走，不另立一套：基数族见 StLexer 的数字分支（2#/8#/10#/16#
// 加 _ 分隔符），时间族前缀取自 StTimeLiteralPrefixes（同一张表，改一处两边都
// 跟），直接变量见 StLexer 的 % 分支（%[IQM][XBWDL]?数字(.数字)* 与未完成定位
// %[IQM][XBWDL]?*）。高亮比解析宽松无妨，缺词才是坑。
inline QString StRadixLiteralPattern()
{
    // 选择支按长度降序排：16# 要排在 1 之前，否则 16#FF 会先试到 "1"
    return QStringLiteral(
        "\\b(?:16#[0-9A-Fa-f][0-9A-Fa-f_]*|10#[0-9][0-9_]*|"
        "8#[0-7][0-7_]*|2#[01][01_]*)");
}

inline QString StTimeLiteralPattern()
{
    QStringList prefs;
    for (const std::string& p : ladderapp::StTimeLiteralPrefixes())
        prefs << QString::fromStdString(p);
    // 长的排前面：TIME_OF_DAY 不能被 T / TOD 抢先（PCRE 先出现的先试）
    std::sort(prefs.begin(), prefs.end(), [](const QString& a, const QString& b) {
        return a.size() > b.size();
    });
    // 体首必须是数字（可带符号）：T#OFF 那种是枚举限定，不是时间字面量。
    // 体里 alnum 与 . : - _ 都算（D#2024-01-01、TOD#10:30:00、T#1.5s、LTIME#1ns）
    return QStringLiteral("\\b(?:%1)#[-+]?[0-9][0-9A-Za-z_.:-]*").arg(prefs.join('|'));
}

inline QString StDirectVariablePattern()
{
    return QStringLiteral(
        "%(?:[IQM][XBWDL]?\\*|[IQM]?[XBWDL]?[0-9][0-9_]*(?:\\.[0-9][0-9_]*)*)");
}

// 三类合一条（都上 Number 色；一条规则省掉三次全局扫描）
inline QRegularExpression StLiteralRegex()
{
    static const QRegularExpression re(
        QStringLiteral("(?:%1|%2|%3)")
            .arg(StTimeLiteralPattern())
            .arg(StRadixLiteralPattern())
            .arg(StDirectVariablePattern()),
        QRegularExpression::CaseInsensitiveOption);
    return re;
}

// 普通十进制（含 REAL 的小数与指数）。刻意不含 16# 之类：那归上面的规则。
inline QRegularExpression StNumberRegex()
{
    static const QRegularExpression re(QStringLiteral(
        "\\b[0-9][0-9_]*(?:\\.[0-9][0-9_]*)?(?:[eE][-+]?[0-9][0-9_]*)?\\b"));
    return re;
}
