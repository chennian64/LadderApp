#pragma once
// ST 词法分析器（stengine 内部头）。
// 词法级非法的写法（未闭合字符串、未知 $ 转义）以诊断记录（含行列），不中断分词；
// 由上层决定是否继续。
#include <string>
#include <utility>
#include <vector>

namespace ladderapp::st {

// 诊断（行/列 1 基）。也用作解析/语义错误的异常载体。
struct StDiag {
    int line = 0, col = 0;
    std::string msg;
    // 未解析的名字（可空）：只有"这个名字还没编进来"类错误才填（未知被调 POU、
    // 未知类型名、未声明的 FB 实例）。宿主据此做前向引用重试，而不是去匹配
    // 错误文本——文案一改，匹配就静默失效。
    std::string symbol;
};

enum class StTokKind {
    Ident, IntLit, RealLit,
    Direct,     // %I*/%Q*/%M* 直接变量（IEC 61131-3 direct_variable）：
                //   %{location_prefix}{size_prefix}?{integer}(.{integer})*
                //   location_prefix=[IQM]，size_prefix=[XBWDL]；text 为原文（含 %）
    StrLit,       // '…'  CHAR/STRING 字面量（text 为解码后的内容）
    WStrLit,      // "…"  WSTRING 字面量（本版本未实现，仅用于给出精确报错）
    Plus, Minus, Star, Slash,
    Pow,        // **  幂运算
    Assign,   // :=
    SendTo,   // =>   调用语句的输出实参绑定（IEC SENDTO）
    Eq,       // =
    Ne,       // <>
    Lt, Gt, Le, Ge,
    Shl, Shr,   // << >>  移位运算符（IEC 61131-3 第 3 版 §6.6.2；SHL/SHR 是等价的函数写法）
    LParen, RParen, Semi, Colon, Comma,
    LBracket, RBracket,  // 数组下标
    Dot,                 // 成员访问（结构体 . 字段）
    Hash,                // 枚举值限定（类型名#值）
    AddrOf,              // &   取地址（ADR 的前缀写法）
    Deref,               // ^   指针解引用（后缀）
    Pragma,              // {…} / {{…}} 编译指示（text 为花括号内的原文）
    End,
};

struct StToken {
    StTokKind kind = StTokKind::End;
    std::string text;       // Ident：原文；RealLit：数字原文子串（由解析层 strtod，
                            //             避免为浮点再加一个值字段）
    long long intVal = 0;   // IntLit
    int line = 0, col = 0;
    size_t offset = 0;      // 源码字节偏移（token 首字符；End=src.size()）
    // 注释保留（只有 STRUCT/UNION 成员注释用得上，其它位置解析器不读）：
    //   leadComment  = 本 token 之前**单独成行**的注释（多段以空格拼接）；
    //   trailComment = 与**上一个** token 同行的注释（`a : INT; (* 说明 *)` 归
    //                  `;` 那条）。空白与换行折成单个空格 —— 注释要进 OPC UA 的
    //                  Description，多行原文在节点属性里读起来是断的。
    std::string leadComment;
    std::string trailComment;
};

class StLexer {
public:
    explicit StLexer(std::string src) : src_(std::move(src)) {}

    void Tokenize(std::vector<StToken>& out, std::vector<StDiag>& diags);

private:
    std::string src_;
};

} // namespace ladderapp::st
