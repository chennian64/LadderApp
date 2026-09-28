#pragma once
// IEC 61131-3 直接寻址（%I / %Q / %M + 宽度字母 X/B/W/D/L + 字节偏移 [+ .位号]）
// 的**解码**与**字节区间**判定。单一事实源：语法侧（stengine 的声明/表达式）、
// 链接侧重名检查、运行期 I/O 映像绑定、以及编辑器校验都必须用这里，否则会出现
// "声明认得 %MW8_000、表达式不认"或"%MW0 与 %MB0 各自建槽"的分歧。
//
// 文法（与 matiec iec_flex.ll:904-906 的 location_prefix/size_prefix 对齐）：
//   % [ I | Q | M ] [ X | B | W | D | L ] [ [数字] [ . 数字 ] ]
// 区前缀与宽度字母至少要有一个；字母**只认大写**（matiec 的字符类就是大写的）。
// 数字里允许 IEC 的下划线分隔符（%MW8_000 == %MW8000）。
//
// 位号语义：X 形态的 `.N` 是"从该宽度起始字节算起的第 N 位"（IEC 的定义，
// %MX5.9 是第 6 个字节的第 1 位，不是第 5 个字节的第 9 位）。
#include <cstdint>
#include <string>

namespace ladderapp {

enum class DirectArea : unsigned char { None = 0, Input = 'I', Output = 'Q', Mem = 'M' };

struct DirectAddr {
    bool ok = false;             // 整串是否是合法直接地址
    // 默认 None：ParseDirectAddr 靠"区与宽度字母至少写一个"来拒绝 %5 这类残缺串，
    // 默认给 Mem 会让这个判据永远不成立。解析成功（ok）时这里一定是 I/Q/M。
    DirectArea area = DirectArea::None;
    int bits = 0;                // 宽度：1/8/16/32/64；0 = 串里没写宽度字母
    long long byte = 0;          // 字节偏移（宽度字母决定的起始地址）
    int bit = -1;                // .N 位号；-1 = 没有位后缀
    bool hasBit = false;         // 显式写了 .N（与 bit==0 区分）
    std::string text;            // 规范原文：大写、去下划线（同一单元的另一个名字）

    // 该访问占用的字节区间 [first, last]（未写宽度字母时按 1 字节估，因为只可能
    // 是位或旧式 %Q0 形态）。位访问只碰一个字节。
    long long firstByte() const { return byte; }
    long long lastByte() const {
        const int w = bits > 0 ? bits : 1;
        const int nb = (w + 7) / 8;
        return byte + nb - 1;
    }
    bool isBit() const { return bits == 1; }
    // 位号落在哪个字节（%MX5.9 → 字节 6）
    long long bitByte() const { return byte + (bit < 0 ? 0 : bit / 8); }
};

// 解析（整串匹配；串里有尾随字符则 ok=false）
DirectAddr ParseDirectAddr(const std::string& text);

// 归一：统一大写 + 去 IEC 下划线分隔符。与 ParseDirectAddr 同一判据，供
// "同一个存储单元必须有同一个槽"的键名使用。
std::string NormalizeDirectAddrText(const std::string& text);

// 是否是直接地址形态（含 % 前缀的完整串）
bool IsDirectAddrText(const std::string& text);

} // namespace ladderapp
