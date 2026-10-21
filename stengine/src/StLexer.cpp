#include "StLexer.hpp"

#include <algorithm>
#include <cctype>

#include "ladderapp/common/TimeText.hpp"  // 日期时间文本↔值（与运行期共用一份）
#include "ladderapp/st/StEngine.hpp"  // StTimeLiteralType（日期时间前缀表，单一事实源）

namespace ladderapp::st {

namespace {

// 日期/时间字面量的类型前缀归类；非该族返回空串。前缀表在 StTimeLiteralType
// （StEngine.cpp）—— 词法、语法、代码生成共用一处，不会各自漂移。
std::string TypedLiteralIsTimeFamily(const std::string& text)
{
    // L* 族（第 3 版）与短版**同量纲**（见 StBasicType 的注释），所以这里返回短名，
    // 让 LTIME#1.5s 走与 TIME#1.5s 完全相同的换算；差别只在类型身份，由
    // StTimeLiteralType 在语法/代码生成侧给出（那边看的是类型 id，不是这个字符串）。
    switch (StTimeLiteralType(text)) {
        case StBasicType::Time:
        case StBasicType::Ltime: return "TIME";
        case StBasicType::Date:
        case StBasicType::Ldate: return "DATE";
        case StBasicType::Tod:
        case StBasicType::Ltod:  return "TOD";
        case StBasicType::Dt:
        case StBasicType::Ldt:   return "DT";
        default: return std::string();
    }
}

// 词法层的日期时间字面量折叠：真正的文本↔值换算在 common/TimeText，与运行期的
// TIME_TO_STRING / STRING_TO_TIME 共用同一份 —— 两处各写一个解析器，迟早一个认
// T#1.5s、另一个不认。
bool ParseTypedLiteral(const std::string& typeName, const std::string& body,
                       long long* val, std::string* err)
{
    const std::string kind = TypedLiteralIsTimeFamily(typeName);
    if (kind.empty()) return false;
    ladderapp::TimeKind tk = ladderapp::TimeKind::Time;
    if (kind == "DATE") tk = ladderapp::TimeKind::Date;
    else if (kind == "TOD") tk = ladderapp::TimeKind::Tod;
    else if (kind == "DT") tk = ladderapp::TimeKind::Dt;
    return ladderapp::ParseTimeBody(tk, body, val, err);
}

// 字符串字面量扫描结果（放在匿名 namespace 是因为只有词法器用）
struct StrLitScan {
    bool ok = false;
    std::string text;        // 解码后的字节序列（宽串解码成 UTF-8）
    std::string err;
    size_t consumed = 0;     // 含两侧引号的源码字符数
    int lineDelta = 0;       // 续行（$换行）跨过的行数
    int colDelta = 0;        // 最后一行内推进的列数
};

int HexVal(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// UTF-8 编码一个码点（宽字符字面量用；值模型见 IrModel.hpp 的字符串 Op 段）
void AppendUtf8(std::string& out, unsigned long cp)
{
    if (cp < 0x80) {
        out += static_cast<char>(cp);
    } else if (cp < 0x800) {
        out += static_cast<char>(0xC0 | (cp >> 6));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else if (cp < 0x10000) {
        out += static_cast<char>(0xE0 | (cp >> 12));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    } else {
        out += static_cast<char>(0xF0 | (cp >> 18));
        out += static_cast<char>(0x80 | ((cp >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((cp >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (cp & 0x3F));
    }
}

// 扫描字符串字面量：s[at] 必须是开引号（' 或 "）。
// 支持 IEC 61131-3 的 $ 转义族：$$ $' $L $N $R $T、$xx（两位十六进制）、
// $(十六进制…)、'' （单引号内翻倍表示引号），以及 "$换行" 续行。
// 双引号（wide=true，即 WSTRING/WCHAR 字面量）按 matiec 的
// double_byte_character_representation：$" 与 '' 表示引号、$XXXX 是 4 位十六进制的
// 码点、$(hex) 可到 U+10FFFF；解码成 UTF-8 存进 text。
StrLitScan ScanStringLiteral(const std::string& s, size_t at, bool wide = false)
{
    StrLitScan r;
    const size_t n = s.size();
    const char q = s[at];
    size_t i = at + 1;
    auto newline = [&]() { ++r.lineDelta; r.colDelta = 0; };
    auto bad = [&](const std::string& m) { r.err = m; return r; };

    for (;;) {
        if (i >= n) { r.err = "字符串字面量未闭合"; return r; }
        const char c = s[i];
        if (c == q) {
            // 引号内翻倍表示一个引号（'…''…' 与 "…""…" 同规则，$' / $" 等价）
            if (i + 1 < n && s[i + 1] == q) {
                r.text += q; i += 2; r.colDelta += 2; continue;
            }
            ++i; ++r.colDelta;
            r.ok = true;
            r.consumed = i - at;
            return r;
        }
        if (c == '\n' || c == '\r') {
            r.err = "字符串字面量不能直接跨行（换行请用 $L/$N，续行请用 $ 换行）";
            return r;
        }
        if (c != '$') { r.text += c; ++i; ++r.colDelta; continue; }

        // $ 转义
        if (i + 1 >= n) { r.err = "字符串字面量未闭合"; return r; }
        const char e = s[i + 1];
        if (e == '\n' || e == '\r') {
            // 续行：吃掉换行与其后的空白
            ++i; ++r.colDelta; newline();
            while (e == '\r' && i < n && s[i] == '\n') ++i;   // CRLF 只算一行
            while (i < n && (s[i] == ' ' || s[i] == '\t')) { ++i; ++r.colDelta; }
            continue;
        }
        switch (e) {
            case '$': r.text += '$';  i += 2; r.colDelta += 2; continue;
            case '\'': r.text += '\''; i += 2; r.colDelta += 2; continue;
            case '"':
                if (!wide) return bad("窄字符串（'…'）里表示引号请用 $' 或 ''，$\" 只用于 WSTRING/WCHAR 的 \"…\"");
                r.text += '"'; i += 2; r.colDelta += 2; continue;
            case 'L': case 'N': r.text += '\n'; i += 2; r.colDelta += 2; continue;
            case 'R': r.text += '\r'; i += 2; r.colDelta += 2; continue;
            case 'T': r.text += '\t'; i += 2; r.colDelta += 2; continue;
            default: break;
        }
        if (e == '(') {
            size_t p = i + 2;
            const size_t hs = p;
            unsigned long v = 0;
            while (p < n && p - hs < 8 && HexVal(s[p]) >= 0) {
                v = v * 16 + static_cast<unsigned long>(HexVal(s[p]));
                ++p;
            }
            const unsigned long cap = wide ? 0x10FFFFUL : 0xFFUL;
            if (p == hs || p >= n || s[p] != ')' || v > cap)
                return bad(wide
                    ? "$ 转义格式应为 $(1~6 位十六进制) 的 Unicode 码点（≤ 10FFFF），且不能是代理区 D800..DFFF"
                    : "$ 转义格式应为 $(1~8 位十六进制)，且码点不超过 FF");
            if (wide && v >= 0xD800 && v <= 0xDFFF)
                return bad("$(hex) 不能指向 UTF-16 代理区 D800..DFFF（那不是字符，"
                           "星平面字符请直接写它的码点，如 $(10000)）");
            if (wide) AppendUtf8(r.text, v);
            else r.text += static_cast<char>(v);
            r.colDelta += static_cast<int>(p + 1 - i);
            i = p + 1;
            continue;
        }
        // 十六进制码点：窄串 $xx（2 位，一个字节），宽串 $XXXX（4 位，一个码点）
        const int need = wide ? 4 : 2;
        if (i + static_cast<size_t>(need) < n) {
            bool allHex = true;
            unsigned long v = 0;
            for (int k = 0; k < need; ++k) {
                const int h = HexVal(s[i + 1 + k]);
                if (h < 0) { allHex = false; break; }
                v = v * 16 + static_cast<unsigned long>(h);
            }
            if (allHex) {
                // 定长消费：窄串 2 位、宽串 4 位（matiec 的 double_byte_char 正是
                // 4 位十六进制）。所以 "a$4E2Db" 里的 b 是普通字符，不是码点的一部分。
                if (wide && v >= 0xD800 && v <= 0xDFFF)
                    return bad("$XXXX 不能指向 UTF-16 代理区 D800..DFFF（星平面请用 $(码点) 写）");
                if (wide) AppendUtf8(r.text, v);
                else r.text += static_cast<char>(v);
                i += need + 1; r.colDelta += need + 1;
                continue;
            }
        }
        r.err = std::string("未知的 $ 转义：$") + e +
                (wide ? "（宽串可用 $$ $' $\" $L $N $R $T $XXXX $(hex)）"
                      : "（可用 $$ $' $L $N $R $T $xx $(hex)）");
        return r;
    }
}

}  // namespace

// 公开出口（声明在 ladderapp/st/StEngine.hpp）：IL 侧共用这一份 $ 转义解码。
bool ScanIecStringLiteral(const std::string& s, size_t at, bool wide,
                          std::string* out, std::string* err, size_t* consumed,
                          int* lineDelta, int* colDelta) {
    if (at >= s.size() || (s[at] != '\'' && s[at] != '"')) return false;
    const StrLitScan r = ScanStringLiteral(s, at, wide);
    if (!r.ok) {
        if (err != nullptr) *err = r.err;
        return false;
    }
    if (out != nullptr) *out = r.text;
    if (consumed != nullptr) *consumed = r.consumed;
    if (lineDelta != nullptr) *lineDelta = r.lineDelta;
    if (colDelta != nullptr) *colDelta = r.colDelta;
    return true;
}

void StLexer::Tokenize(std::vector<StToken>& out, std::vector<StDiag>& diags) {
    const size_t n = src_.size();
    size_t i = 0;
    int line = 1, col = 1;

    auto peek = [&](size_t off = 0) -> char {
        return i + off < n ? src_[i + off] : '\0';
    };
    auto isIdentStart = [](char c) {
        return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
    };
    auto isIdentChar = [](char c) {
        return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
    };
    auto isDigit = [](char c) { return c >= '0' && c <= '9'; };

    // 注释保留：解析器只在 STRUCT/UNION 成员声明处读它（成员说明要进 OPC UA
    // Description / 符号页 tooltip），其余位置照旧视作空白。
    //   lead  = 已扫到、还没挂到任何 token 上的独立注释；
    //   emit  = 统一出口：把 lead 挂到新 token 上再入队（所有 token 都从这里进）。
    std::string lead;
    auto appendPart = [](std::string& dst, const std::string& part) {
        if (part.empty()) return;
        if (!dst.empty()) dst += " ";
        dst += part;
    };
    // 注释正文规整：去掉首尾空白，内部连续空白/换行折成一个空格。
    auto normalizeComment = [](const std::string& body) {
        std::string s;
        bool pendingSpace = false;
        for (char ch : body) {
            if (std::isspace(static_cast<unsigned char>(ch)) != 0) {
                pendingSpace = true;
                continue;
            }
            if (pendingSpace && !s.empty()) s += ' ';
            pendingSpace = false;
            s += ch;
        }
        return s;
    };
    auto emit = [&out, &lead](StToken t) {
        t.leadComment = lead;
        lead.clear();
        out.push_back(std::move(t));
    };

    while (i < n) {
        char c = src_[i];

        // 空白
        if (c == ' ' || c == '\t' || c == '\r') { ++i; ++col; continue; }
        if (c == '\n') { ++i; ++line; col = 1; continue; }

        // 块注释 (* ... *)：IEC 61131-3 允许嵌套，用深度计数而非"找到第一个 *)"
        if (c == '(' && peek(1) == '*') {
            int sl = line, sc = col;
            i += 2; col += 2;
            int depth = 1;
            bool closed = false;
            std::string body;
            while (i < n) {
                if (src_[i] == '*' && peek(1) == ')') {
                    i += 2; col += 2;
                    if (--depth == 0) { closed = true; break; }
                    continue;
                }
                if (src_[i] == '(' && peek(1) == '*') {   // 内层 (*
                    i += 2; col += 2; ++depth;
                    continue;
                }
                if (src_[i] == '\n') { body += ' '; ++i; ++line; col = 1; }
                else { body += src_[i]; ++i; ++col; }
            }
            if (!closed)
                diags.push_back({sl, sc, "块注释未闭合（缺少 *)）"});
            // 与上一个 token 同行 = 那条声明的行尾注释；否则留给下一个 token。
            const std::string text = normalizeComment(body);
            if (!out.empty() && sl == out.back().line && lead.empty())
                appendPart(out.back().trailComment, text);
            else
                appendPart(lead, text);
            continue;
        }
        // 行注释 // ...
        if (c == '/' && peek(1) == '/') {
            const int sl = line;
            i += 2; col += 2;
            const size_t start = i;
            while (i < n && src_[i] != '\n') { ++i; ++col; }
            const std::string text = normalizeComment(src_.substr(start, i - start));
            if (!out.empty() && sl == out.back().line && lead.empty())
                appendPart(out.back().trailComment, text);
            else
                appendPart(lead, text);
            continue;
        }

        const int tl = line, tc = col;
        const size_t toff = i;

        // 标识符 / 关键字
        if (isIdentStart(c)) {
            std::string text;
            while (i < n && isIdentChar(src_[i])) {
                text += src_[i];
                ++i; ++col;
            }
            // IEC 日期/时间字面量：T# / TIME# / D# / DATE# / TOD# / DT# / DATE_AND_TIME#
            // 在词法层直接算成整数（TIME=ms、DATE=天、TOD=当日 ms、DT=epoch ms），
            // 语法层因此无需新增 token。
            if (peek() == '#' && !TypedLiteralIsTimeFamily(text).empty()) {
                const size_t hashAt = i;
                size_t p = i + 1;
                // 字面量体 = 连续的"体内合法字符"：字母数字（数值与单位 d/h/m/s…）、
                // '.'（小数）、':'（时刻）、'-'（日期分隔与负号）、'+'（仅体首，
                // T#+5s）。其余任何字符——含 + * / [ ] < > = 等运算符——都终止扫描，
                // 让 T#1s+T#2s、D#2024-01-01+1 这类无空格紧凑写法折成"字面量 + 运算
                // 符 + 字面量"，与 matiec 的 flex 最长匹配同效。（旧实现按"终止符
                // 集合"反向扫描，集合里漏了运算符，整个表达式被吞进 body 后解析
                // 失败退回，报出一个语焉不详的语法错误。）
                size_t q = p;
                while (q < n) {
                    const char bc = src_[q];
                    const bool bodyChar =
                        std::isalnum(static_cast<unsigned char>(bc)) != 0 ||
                        bc == '.' || bc == ':' || bc == '-' || (bc == '+' && q == p);
                    if (!bodyChar) break;
                    ++q;
                }
                const std::string body = src_.substr(p, q - p);
                long long val = 0;
                std::string err;
                if (ParseTypedLiteral(text, body, &val, &err)) {
                    const int usedCol = static_cast<int>(q - hashAt);
                    i += usedCol;                 // 消费 # 与整个字面量体
                    col += usedCol;
                    emit({StTokKind::IntLit,
                          text + "#" + body, val, tl, tc, toff});
                    continue;
                }
                // 不像合法字面量（例如枚举 T#OFF）：退回，把 T / # / 名字当普通 token，
                // 交给语法层按枚举限定去处理与报错
            }
            emit({StTokKind::Ident, text, 0, tl, tc, toff});
            continue;
        }

        // 数字字面量：[基数#]数字（可含 _ 分隔符）[.小数部分][e 指数]
        if (isDigit(c)) {
            const size_t numStart = i;
            // 基数前缀 2# / 8# / 10# / 16#（IEC 61131-3 的整数字面量写法）
            int radix = 10;
            {
                size_t k = i;
                while (k < n && isDigit(src_[k])) ++k;
                if (k < n && src_[k] == '#') {
                    const std::string rs = src_.substr(i, k - i);
                    const int r = (rs == "16") ? 16 : (rs == "8") ? 8
                              : (rs == "2") ? 2 : (rs == "10") ? 10 : 0;
                    if (r != 0) {           // 非法前缀（如 12#..）不吞掉，按十进制处理
                        radix = r;
                        col += static_cast<int>(k + 1 - i);
                        i = k + 1;
                    }
                }
            }
            auto digitOf = [](char d) -> int {
                if (d >= '0' && d <= '9') return d - '0';
                if (d >= 'a' && d <= 'f') return d - 'a' + 10;
                if (d >= 'A' && d <= 'F') return d - 'A' + 10;
                return 99;
            };
            unsigned long long uv = 0;
            bool overflow = false;
            size_t digits = 0;
            while (i < n) {
                if (src_[i] == '_') { ++i; ++col; continue; }   // 数字分隔符
                const int dv = digitOf(src_[i]);
                if (dv >= radix) break;
                // 十进制仍按 int64 上界收（负数靠一元负号表达）；
                // 2#/8#/16# 是位串字面量，允许占满无符号 64 位
                const unsigned long long cap =
                    (radix == 10) ? 9223372036854775807ULL : 0xFFFFFFFFFFFFFFFFULL;
                if (uv > (cap - static_cast<unsigned long long>(dv)) / radix) overflow = true;
                else uv = uv * radix + static_cast<unsigned long long>(dv);
                ++digits;
                ++i; ++col;
            }
            if (digits == 0) {
                diags.push_back({tl, tc, radix == 10 ? "数字字面量缺少数字"
                                                    : "基数前缀后缺少数字（2#/8#/10#/16#）"});
                continue;
            }
            if (overflow) {
                diags.push_back({tl, tc, "整数字面量超出可表示范围"});
                continue;
            }
            bool real = false;
            if (radix == 10) {
                if (i < n && src_[i] == '.' && peek(1) != '.') {
                    // "0..3" 是数组维度范围：'.' 与后续 '.' 交给单字符分支分别产出，
                    // 不能在这里当成 REAL 的小数点吞掉
                    real = true;
                    ++i; ++col;
                    while (i < n && (isDigit(src_[i]) || src_[i] == '_')) { ++i; ++col; }
                }
                if (i < n && (src_[i] == 'e' || src_[i] == 'E')) {
                    size_t k = i + 1;
                    if (k < n && (src_[k] == '+' || src_[k] == '-')) ++k;
                    if (k < n && isDigit(src_[k])) {  // 真指数；否则 "1e5" 的 e5 是标识符
                        real = true;
                        col += static_cast<int>(k - i);
                        for (i = k; i < n && isDigit(src_[i]); ++i) ++col;
                    }
                }
            }
            if (real) {
                std::string raw = src_.substr(numStart, i - numStart);
                raw.erase(std::remove(raw.begin(), raw.end(), '_'), raw.end());
                emit({StTokKind::RealLit, raw, 0, tl, tc, toff});
                continue;
            }
            emit({StTokKind::IntLit,
                  radix == 10 ? std::string()
                              : src_.substr(numStart, i - numStart),
                  static_cast<long long>(uv), tl, tc, toff});
            continue;
        }

        // 编译指示 {…} / {{…}}：词法原文见 matiec stage1_2/iec_flex.ll:629
        //   pragma ("{"[^}]*"}")|("{{"([^}]|"}"[^}])*"}}")
        // 注意 matiec 只在库层、IL 指令表与 ST 语句表里接受 pragma
        // （iec_bison.yy:1679 / 6724 / 7886），变量声明表里并不接受；我们额外
        // 允许出现在声明前后，因为本项目的"表格↔代码"声明文本（common/StDecl.cpp
        // 的 PragmaLine）就把 {attribute 'retain'} 打成这个形状贴进 VAR 块，
        // 不认就得让编辑器要么丢属性、要么让用户撞词法错。
        if (c == '{') {
            const bool dbl = (peek(1) == '{');
            const size_t open = dbl ? 2 : 1;
            size_t j = i + open;
            bool closed = false;
            // 消费一段文本并同步行列（pragma 允许跨行，见下面 matiec 的规则：
            // 花括号内是 [^}]*，换行照吃）
            auto advance = [&](size_t from, size_t to) {
                for (size_t k = from; k < to; ++k) {
                    if (src_[k] == '\n') { ++line; col = 1; }
                    else ++col;
                }
            };
            if (dbl) {
                // {{ … }}：内部允许单个 '}'，只有连续两个才收（matiec 的同一条规则）
                for (; j + 1 < n; ++j)
                    if (src_[j] == '}' && src_[j + 1] == '}') { closed = true; break; }
                if (closed) {
                    emit({StTokKind::Pragma, src_.substr(i + 2, j - (i + 2)),
                          0, tl, tc, toff});
                    advance(i + 2, j + 2);
                    i = j + 2;
                    continue;
                }
            } else {
                for (; j < n; ++j)
                    if (src_[j] == '}') { closed = true; break; }
                if (closed) {
                    emit({StTokKind::Pragma, src_.substr(i + 1, j - (i + 1)),
                          0, tl, tc, toff});
                    advance(i + 1, j + 1);
                    i = j + 1;
                    continue;
                }
            }
            diags.push_back({tl, tc, "编译指示未闭合（缺少 }）"});
            ++i; ++col;
            continue;
        }

        // 多字符运算符
        if (c == '*' && peek(1) == '*') {   // IEC 幂运算 **
            i += 2; col += 2;
            emit({StTokKind::Pow, "**", 0, tl, tc, toff});
            continue;
        }
        if (c == ':' && peek(1) == '=') {
            i += 2; col += 2;
            emit({StTokKind::Assign, ":=", 0, tl, tc, toff});
            continue;
        }
        if (c == '<' && peek(1) == '>') {
            i += 2; col += 2;
            emit({StTokKind::Ne, "<>", 0, tl, tc, toff});
            continue;
        }
        if (c == '<' && peek(1) == '=') {
            i += 2; col += 2;
            emit({StTokKind::Le, "<=", 0, tl, tc, toff});
            continue;
        }
        // << >> 必须排在 <= / >= 之后（两字符同前缀，先判长后缀）
        if (c == '<' && peek(1) == '<') {
            i += 2; col += 2;
            emit({StTokKind::Shl, "<<", 0, tl, tc, toff});
            continue;
        }
        if (c == '>' && peek(1) == '>') {
            i += 2; col += 2;
            emit({StTokKind::Shr, ">>", 0, tl, tc, toff});
            continue;
        }
        if (c == '>' && peek(1) == '=') {
            i += 2; col += 2;
            emit({StTokKind::Ge, ">=", 0, tl, tc, toff});
            continue;
        }
        // => 调用语句的输出绑定（matiec iec_flex.ll 的 SENDTO）
        if (c == '=' && peek(1) == '>') {
            i += 2; col += 2;
            emit({StTokKind::SendTo, "=>", 0, tl, tc, toff});
            continue;
        }

        // IEC 直接变量：%[IQM][XBWDL]?整数(.整数)*
        // 词法原文见 matiec stage1_2/iec_flex.ll:903-906
        //   location_prefix [IQM] / size_prefix [XBWDL]
        //   direct_variable_standard %{location_prefix}({size_prefix}?){integer}((.{integer})*)
        // 数字允许 IEC 的下划线分隔符（16#FF_00 那种），此处按整数位串收下。
        if (c == '%') {
            // 从 p 起吃一段 IEC 整数（允许下划线分隔，但不得以 _ 结尾）；
            // 成功返回 true 并把 p 推到数字串之后
            auto eatInt = [&](size_t& p) -> bool {
                size_t q = p, cnt = 0;
                while (q < n && (isDigit(src_[q]) ||
                                 (src_[q] == '_' && q + 1 < n && isDigit(src_[q + 1])))) {
                    if (src_[q] != '_') ++cnt;
                    ++q;
                }
                if (cnt == 0) return false;
                p = q;
                return true;
            };

            size_t j = i + 1;
            const bool area = j < n && (src_[j] == 'I' || src_[j] == 'Q' ||
                                        src_[j] == 'M');
            if (area) ++j;
            const bool size = j < n && (src_[j] == 'X' || src_[j] == 'B' ||
                                        src_[j] == 'W' || src_[j] == 'D' ||
                                        src_[j] == 'L');
            if (size) ++j;
            // 未完成定位（IEC 61131-3 的 incomplete_location）：区前缀 + 可选宽度
            // 字母 + '*'，偏移留给配置填。参考的词法是 %[IQM]\*
            // （iec_flex.ll:936），这里把宽度字母也放过（%IX*），因为它只是把
            // "完成后的地址宽度"提前声明下来，与类型表的宽度校验同源。
            if (area && j < n && src_[j] == '*') {
                ++j;
                emit({StTokKind::Direct, src_.substr(i, j - i), 0, tl, tc,
                      toff});
                col += static_cast<int>(j - i);
                i = j;
                continue;
            }
            // matiec 要求区前缀必写；这里额外放过 CODESYS 的省区简写（%X0.0 /
            // %W100），但两者都缺（如 %5）仍然非法
            bool ok = (area || size) && eatInt(j);
            while (ok && j + 1 < n && src_[j] == '.' && isDigit(src_[j + 1])) {
                ++j;
                ok = eatInt(j);
            }
            if (!ok) {
                diags.push_back({tl, tc,
                    "直接变量写法非法（应为 %I/%Q/%M + X/B/W/D/L + 数字"
                    "[.位号]，例如 %QX0.3、%MW8000）"});
                ++i; ++col;
                continue;
            }
            col += static_cast<int>(j - i);
            emit({StTokKind::Direct, src_.substr(i, j - i), 0, tl, tc, toff});
            i = j;
            continue;
        }

        // 单字符
        StTokKind k;
        switch (c) {
            case '+': k = StTokKind::Plus; break;
            case '-': k = StTokKind::Minus; break;
            case '*': k = StTokKind::Star; break;
            case '&': k = StTokKind::AddrOf; break;   // 取地址
            case '^': k = StTokKind::Deref; break;    // 指针解引用
            case '/': k = StTokKind::Slash; break;
            case '=': k = StTokKind::Eq; break;
            case '<': k = StTokKind::Lt; break;
            case '>': k = StTokKind::Gt; break;
            case '(': k = StTokKind::LParen; break;
            case ')': k = StTokKind::RParen; break;
            case ';': k = StTokKind::Semi; break;
            case ':': k = StTokKind::Colon; break;
            case ',': k = StTokKind::Comma; break;
            case '[': k = StTokKind::LBracket; break;
            case ']': k = StTokKind::RBracket; break;
            case '#': k = StTokKind::Hash; break;
            case '.':
                // 成员访问（结构体字段）；REAL 字面量的小数点已在数字分支拦截
                k = StTokKind::Dot;
                break;
            case '\'':
            case '"': {
                // 字符串字面量：'…' 是 STRING/CHAR（按字节），"…" 是 WSTRING/WCHAR
                //（IEC 的宽字符族，按码点计；matiec 的 double_byte_character_string
                // 就是裸双引号形态）。引号内翻倍与 $ 转义族见 ScanStringLiteral。
                StrLitScan sc = ScanStringLiteral(src_, i, c == '"');
                if (!sc.ok) {
                    diags.push_back({line, col, sc.err});
                    // 只跳开引号本身，让后续字符按普通 token 继续，避免整行丢失
                    ++i; ++col;
                    continue;
                }
                i += sc.consumed;
                if (sc.lineDelta) { line += sc.lineDelta; col = sc.colDelta; }
                else col += sc.colDelta;
                emit({c == '\'' ? StTokKind::StrLit : StTokKind::WStrLit,
                      std::move(sc.text), 0, tl, tc, toff});
                continue;
            }
            default:
                diags.push_back({tl, tc, std::string("非法字符 '") + c + "'"});
                ++i; ++col;
                continue;
        }
        ++i; ++col;
        emit({k, std::string(1, c), 0, tl, tc, toff});
    }

    emit({StTokKind::End, "", 0, line, col, n});
}

} // namespace ladderapp::st
