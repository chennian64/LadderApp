// IEC 61131-3 直接寻址的解码与重叠判定，见 DirectAddr.hpp 头注释。
#include "ladderapp/common/DirectAddr.hpp"

#include <cctype>

namespace ladderapp {
namespace {

constexpr long long kMaxDirectByte = 0x7FFFFFFFLL;   // 偏移上限（防止乘加溢出）

int SizeBits(char c) {
    switch (c) {
        case 'X': return 1;
        case 'B': return 8;
        case 'W': return 16;
        case 'D': return 32;
        case 'L': return 64;
        default:  return 0;
    }
}

// IEC 整数：至少一位数字，下划线只能夹在数字之间（%MW8_000 合法，%MW_1 / %MW1_ 不合法）
bool EatInt(const std::string& s, size_t& p, long long* out) {
    long long v = 0;
    size_t digits = 0;
    while (p < s.size()) {
        const char c = s[p];
        if (c >= '0' && c <= '9') {
            if (v > (kMaxDirectByte - (c - '0')) / 10) return false;   // 溢出即拒绝
            v = v * 10 + (c - '0');
            ++digits;
            ++p;
            continue;
        }
        if (c == '_' && p + 1 < s.size() && s[p + 1] >= '0' && s[p + 1] <= '9' &&
            digits > 0) {
            ++p;
            continue;
        }
        break;
    }
    if (digits == 0) return false;
    *out = v;
    return true;
}

} // namespace

DirectAddr ParseDirectAddr(const std::string& text) {
    DirectAddr d;
    if (text.size() < 2 || text[0] != '%') return d;
    size_t p = 1;
    // 区前缀（大写，matiec 的 location_prefix 就是 [IQM]）
    if (text[p] == 'I' || text[p] == 'Q' || text[p] == 'M') {
        d.area = text[p] == 'I' ? DirectArea::Input
                 : text[p] == 'Q' ? DirectArea::Output : DirectArea::Mem;
        ++p;
    }
    // 宽度字母
    if (p < text.size() && SizeBits(text[p]) != 0) {
        d.bits = SizeBits(text[p]);
        ++p;
    }
    // 区与宽度至少要写一个（%5 不是直接地址）
    if (d.area == DirectArea::None && d.bits == 0) return d;
    if (d.area == DirectArea::None) d.area = DirectArea::Mem;   // %X0 这类按内部存储区
    if (!EatInt(text, p, &d.byte)) return d;
    if (p < text.size() && text[p] == '.') {
        ++p;
        long long bit = 0;
        if (!EatInt(text, p, &bit)) return d;
        // 位号上界：
        // - X 形态（bits==1）或未写宽度字母（bits==0，如 %I5.9）：按 IEC/CODESYS 习惯支持
        //   跨字节连续位号（DirectAddr::bitByte() = byte + bit/8，下游按 bit%8 取位），
        //   仅设防溢出上界；
        // - B/W/D/L 形态：限定在该宽度内（B=0..7、W=0..15、D=0..31、L=0..63）。
        constexpr int kMaxXBitNumber = 8192;
        const int limit = (d.bits > 1) ? d.bits : kMaxXBitNumber;
        if (bit < 0 || bit >= limit) return d;
        d.bit = static_cast<int>(bit);
        d.hasBit = true;
        // 写了 .N 就是位访问（IEC 里 %MW0.3 与 %MX0.3 同义，宽度收成 1 位）
        d.bits = 1;
    }
    if (p != text.size()) return d;   // 尾随字符：不是完整地址
    d.text = NormalizeDirectAddrText(text);
    d.ok = true;
    return d;
}

std::string NormalizeDirectAddrText(const std::string& text) {
    std::string r;
    r.reserve(text.size());
    for (unsigned char c : text) {
        if (c == '_') continue;
        r += static_cast<char>(std::toupper(c));
    }
    return r;
}

bool IsDirectAddrText(const std::string& text) {
    return ParseDirectAddr(text).ok;
}

} // namespace ladderapp
