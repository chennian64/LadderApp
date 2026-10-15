#pragma once
// ST 词法表：关键字与数据类型词表，StEditor（补全）与 StHighlighter（高亮）
// 共用这一份。此前两处各存一份且不一致（高亮只认 3 个类型、补全缺
// TYPE/STRUCT/ARRAY 等结构关键字），这里取两份的并集：高亮/补全比解析
// 宽松无妨（多着色/多建议一个词不产生错误），反向缺词才是坑。
// 与 stengine StParser 的 kKeywords 大体对齐，但不必严格一致。
#include <QStringList>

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
