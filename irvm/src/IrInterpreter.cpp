// IR 解释器实现：逐 Op 语义移植 third_party/ladder/simulate.cpp 的
// Simulate::SimulateIntCode（L466 起）与 IfConditionTrue/IfConditionFalse。
// 与仿真器的差异（均为防崩溃/去 UI 化，注释注明）：
//   - simulate 的 _needRedraw/叶子状态等 UI 副作用全部省略；
//   - simulate DIV 除零报错停机 -> 这里按规格仅置 0（MOD 除零两侧均已置 0）；
//   - 移位/轮转两侧都显式 &63，且 NEG/SHL/SHR/ROL/ROR 语义已对齐；
//   - 位宽语义统一走 Op 的 literal（DeclaredWidth/WidthMask 两个助手，SHL/SHR/ROL/
//     ROR/OP_BIT_NOT 共用）。ST 侧由 StCodegen 按声明类型下传；梯形图/FBD 的元件与
//     图元只存变量名、编译期拿不到类型，改由宿主装载期按声明表补注（stengine 的
//     StAnnotateOpBits）。解析不到时按 64 位存储宽度兜底。
//   - NOT 拆成两个 Op：OP_NOT(27) 是**逻辑非**（!x → 0/1），ST 里 !、边沿检测、
//     布尔归一化都靠它；OP_BIT_NOT(246) 是**按位取反**（IEC 61131-3 对 ANY_BIT 的
//     NOT 要求按位）。ST 的 NOT 生成期已按声明类型分流（BOOL 走 27，位串展开成
//     "XOR 宽度掩码"），梯形图的字逻辑 NOT 现在走 246 + 装载期补注的位宽。
//     FBD 的 NOT 是 BOOL 函数（块库标 boolOut），按逻辑非是对的，不动。
// IF 组(50-59) 原为递归（IfConditionTrue/False），此处改为非递归显式扫描 +
// ifDepth_ 计数：语义逐分支对齐原实现（见各分支注释），断点暂停/恢复可精确续跑。
#include "ladderapp/irvm/IrInterpreter.h"
#include <algorithm>

#include "ladderapp/common/TimeText.hpp"  // 日期时间族文本↔值（与词法层同一份）

#include <bitset>
#include <cerrno>
#include <chrono>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <limits>
#include <regex>
#include <set>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX  // 否则 windows.h 的 min/max 宏会炸掉 numeric_limits<>::min()
#endif
#include <windows.h>
#undef LoadImage  // windows.h 的 LoadImage 宏会把成员函数定义改名成 LoadImageA
#endif

namespace ladderapp {
namespace rt {

namespace {
// 与 third_party/ladder/intcode.h 一致的 Op 常量
constexpr int OP_SET_BIT = 1;
constexpr int OP_CLEAR_BIT = 2;
constexpr int OP_COPY_BIT_TO_BIT = 3;
constexpr int OP_SET_VAR_TO_LITERAL = 4;
constexpr int OP_SET_VAR_TO_VARIABLE = 5;
constexpr int OP_INCREMENT = 6;
constexpr int OP_ADD = 7, OP_SUB = 8, OP_MUL = 9, OP_DIV = 10;
constexpr int OP_EEPROM_BUSY_CHECK = 15;
constexpr int OP_SET_VARIABLE_BIT = 18, OP_CLEAR_VARIABLE_BIT = 19;
constexpr int OP_SHL = 20, OP_SHR = 21, OP_ROL = 22, OP_ROR = 23;
constexpr int OP_AND = 24, OP_OR = 25, OP_XOR = 26, OP_NOT = 27, OP_MOD = 28, OP_NEG = 29;
constexpr int OP_COPY_BIT_TO_VAR_BIT = 30, OP_COPY_VAR_BIT_TO_BIT = 31;
constexpr int OP_IF_BIT_SET = 50, OP_IF_BIT_CLEAR = 51;
constexpr int OP_IF_VAR_LES_LITERAL = 52, OP_IF_VAR_EQUALS_VARIABLE = 53,
              OP_IF_VAR_GRT_VARIABLE = 54;
constexpr int OP_IF_BIT_SET_IN_VAR = 55, OP_IF_BIT_CLEAR_IN_VAR = 56;
constexpr int OP_IF_FVAR_LES_LITERAL = 57, OP_IF_FVAR_EQUALS_VARIABLE = 58,
              OP_IF_FVAR_GRT_VARIABLE = 59;
constexpr int OP_ELSE = 60, OP_END_IF = 61;
// 浮点变体（编号与 common/IrModel.hpp 一致）
constexpr int OP_SET_VAR_TO_REAL = 130;
constexpr int OP_FADD = 131, OP_FSUB = 132, OP_FMUL = 133, OP_FDIV = 134,
              OP_FMOD = 135, OP_FNEG = 136, OP_FSQRT = 137, OP_FVAR_TO_VAR = 138;
constexpr int OP_ITOR = 140, OP_RTOI = 141, OP_ROUNDF = 142, OP_FABS = 143,
              OP_CEIL = 144, OP_FLOOR = 145;
constexpr int OP_FSIN = 150, OP_FCOS = 151, OP_FTAN = 152, OP_FASIN = 153,
              OP_FACOS = 154, OP_FATAN = 155, OP_FEXP = 156, OP_FLN = 157,
              OP_FLOG = 158, OP_FPOW = 159;
constexpr int OP_PTR_OF = 160, OP_DEREF_LOAD = 161, OP_DEREF_STORE = 162;
constexpr int OP_SET_VAR_TO_STR = 165, OP_STR_ASSIGN = 166, OP_STR_LEN = 167,
              OP_STR_CAT = 168, OP_STR_LEFT = 169, OP_STR_RIGHT = 170,
              OP_STR_FIND = 171, OP_IF_STR_EQUALS = 172, OP_IF_STR_LESS = 173;
constexpr int OP_STR_TO_INT = 175, OP_STR_TO_REAL = 176, OP_STR_FROM_INT = 177,
              OP_STR_FROM_REAL = 178;
constexpr int OP_TRAP_RANGE = 179, OP_STR_TO_WSTR = 180, OP_WSTR_TO_STR = 181;
constexpr int OP_TIME_FORMAT = 182, OP_STR_TO_TIME = 183;
constexpr int OP_SIMULATE_NODE_STATE = 80, OP_SIMULATE_LEAF_STATE = 90;
constexpr int OP_COMMENT = 100;
constexpr int OP_END_OF_PROGRAM = 255;

// INT_IF_GROUP(x): (50-59) 或字符串条件 (172-173)；JMP(111-113) 不在其中
constexpr bool IsIfGroup(int op) {
    return (op >= 50 && op < 60) || (op >= 172 && op < 174);
}

constexpr long long kShiftMask = 63;  // x86 64 位移位计数硬件掩码

// 移位/旋转/按位取反的**声明位宽**：由 Op 的 literal 携带（codegen 按声明类型下传，
// LD/FBD 由宿主装载期按声明表补注）。缺省或非法定宽度一律按 64 位存储宽度处理 ——
// 这条缺省与"梯形图产物不带宽度"和"名字在声明表里查不到"两种情况都兜得住。
// 只认 1/2/4/8/16/32/64（IEC 全部位串/整型宽度 + BOOL 1 位）。
int DeclaredWidth(const IrOp& a) {
    long long w = a.literal.AsInt();
    switch (w) {
    case 1: case 2: case 4: case 8: case 16: case 32: case 64: return static_cast<int>(w);
    default: return 64;
    }
}

// 宽度掩码：w>=64 时是全 1（不截断）
unsigned long long WidthMask(int w) {
    return w >= 64 ? ~0ULL : ((1ULL << w) - 1ULL);
}

// 整数平方根（向下取整）：浮点估算 + 校正，保证精确且确定性。
long long ISqrt(long long v) {
    if (v <= 0) return 0;
    long long r = static_cast<long long>(std::sqrt(static_cast<double>(v)));
    while (r > 0 && r > v / r) --r;
    while (r + 1 <= v / (r + 1)) ++r;
    return r;
}

// 数组批量运算族的元素键：基名 + 声明下标（序号 k 从 0 起，按声明下界 lo 偏移）。
// 与 OP_ELEM_APPEND_IDX 的运行期元素命名（"arr[2]"）和数组初始化写下的 "arr[1]"
// 槽键同构 —— 同一文本键就是同一槽。
std::string AryKey(const std::string& base, long long lo, long long k) {
    return base + "[" + std::to_string(lo + k) + "]";
}

bool IsSpaceCh(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// STRING_TO_x 的文本解析：允许前后空白、符号、IEC 的 _ 数字分隔符与基数前缀
// （2#/8#/10#/16#，仅整数）；allowReal 时再接受小数点与 e 指数。
// 先按 ASCII 文法自行校验、再交给 strtoll/strtod —— 这样十进制分隔符只可能是
// '.'，不受运行期 C locale 被改成逗号的影响。
bool ParseIecNum(const std::string& s, bool allowReal, IrValue* out) {
    size_t b = 0, e = s.size();
    while (b < e && IsSpaceCh(s[b])) ++b;
    while (e > b && IsSpaceCh(s[e - 1])) --e;
    std::string t;
    for (size_t k = b; k < e; ++k)
        if (s[k] != '_') t += s[k];
    if (t.empty()) return false;

    size_t p = 0;
    bool neg = false;
    if (t[p] == '+' || t[p] == '-') { neg = t[p] == '-'; ++p; }
    int radix = 10;
    if (p < t.size() && t.find('#') != std::string::npos) {
        const size_t h = t.find('#');
        const std::string rs = t.substr(p, h - p);
        if (rs == "2") radix = 2;
        else if (rs == "8") radix = 8;
        else if (rs == "10") radix = 10;
        else if (rs == "16") radix = 16;
        else return false;
        p = h + 1;
    }
    auto digitVal = [](char c) -> int {
        if (c >= '0' && c <= '9') return c - '0';
        if (c >= 'a' && c <= 'f') return c - 'a' + 10;
        if (c >= 'A' && c <= 'F') return c - 'A' + 10;
        return 99;
    };
    if (p >= t.size()) return false;
    const std::string body = t.substr(p);
    size_t ndot = 0, nexp = 0;
    for (size_t k = 0; k < body.size(); ++k) {
        const char c = body[k];
        if (digitVal(c) < radix) continue;
        if (radix == 10 && allowReal && c == '.' && nexp == 0) { ++ndot; continue; }
        if (radix == 10 && allowReal && ndot <= 1 && nexp == 0 &&
            (c == 'e' || c == 'E')) {
            size_t q = k + 1;
            if (q < body.size() && (body[q] == '+' || body[q] == '-')) ++q;
            if (q >= body.size() || digitVal(body[q]) > 9) return false;
            ++nexp;
            k = q - 1;   // 指数符号与首位已确认，跳过
            continue;
        }
        return false;
    }
    if (ndot + nexp == 0 || !allowReal) {
        errno = 0;
        char* end = nullptr;
        const unsigned long long uv = std::strtoull(body.c_str(), &end, radix);
        if (end != body.c_str() + body.size()) return false;
        if (errno == ERANGE) return false;
        const unsigned long long maxPos =
            static_cast<unsigned long long>(std::numeric_limits<long long>::max());
        if (neg) {
            if (uv > maxPos + 1ULL) return false;
            if (uv == maxPos + 1ULL) *out = IrValue(std::numeric_limits<long long>::min());
            else *out = IrValue(-static_cast<long long>(uv));
        } else {
            if (uv > maxPos) return false;
            *out = IrValue(static_cast<long long>(uv));
        }
        return true;
    }
    errno = 0;
    char* end = nullptr;
    const std::string signedBody = neg ? "-" + body : body;
    const double d = std::strtod(signedBody.c_str(), &end);
    if (end != signedBody.c_str() + signedBody.size()) return false;
    if (errno == ERANGE && d != 0.0) return false;   // 真正的上溢；下溢到 0 可接受
    *out = IrValue::FromReal(d);
    return true;
}

// 最短可往返的十进制表示：实现收在 common/IrModel（显示侧要用同一份，见
// FormatIecValueText），这里只留别名以免两条格式化路径各说各话。
std::string ShortestReal(double v) { return ladderapp::ShortestRealText(v); }

// aux 里的日期时间种类编码（0=TIME 1=DATE 2=TOD 3=DT，见 IrModel.hpp）
ladderapp::TimeKind KindOfAux(long long aux) {
    switch (aux) {
        case 1: return ladderapp::TimeKind::Date;
        case 2: return ladderapp::TimeKind::Tod;
        case 3: return ladderapp::TimeKind::Dt;
        default: return ladderapp::TimeKind::Time;
    }
}

// ---- UTF-8 码点工具（WSTRING/WCHAR 的"按字符计数"就靠这几条）----
// 续字节是 10xxxxxx；其余字节都算一个码点的起点。遇到非法字节（如孤立的续字节）
// 按单字符处理 —— 宁可多数一个，也不要让截断切进序列中间或整个函数无法收敛。
bool IsUtf8Start(unsigned char b) { return (b & 0xC0) != 0x80; }

size_t Utf8Len(const std::string& s) {
    size_t n = 0;
    for (size_t i = 0; i < s.size(); ++i)
        if (IsUtf8Start(static_cast<unsigned char>(s[i]))) ++n;
    return n;
}

// 第 cpIdx 个码点（0 基）的字节下标；cpIdx 超界返回 s.size()
size_t Utf8ByteAt(const std::string& s, size_t cpIdx) {
    size_t seen = 0;
    for (size_t i = 0; i < s.size(); ++i) {
        if (!IsUtf8Start(static_cast<unsigned char>(s[i]))) continue;
        if (seen == cpIdx) return i;
        ++seen;
    }
    return s.size();
}

// 取前 cap 个码点（cap 不超界时原样返回）
std::string Utf8TakeFirst(const std::string& s, size_t cap) {
    if (cap >= Utf8Len(s)) return s;
    return s.substr(0, Utf8ByteAt(s, cap));
}

// ---- 扩展库宿主能力辅助（OP_SYS_* / OP_STR_CASE|TRIM|ADD_DELIM / OP_FILE_*）----

// 本时区相对 UTC 的偏移（毫秒）：把 UTC 分解字段当本地 Civil 交给 mktime，
// 差值即偏移（东八区为 -8h）。解释器单线程运行，localtime/gmtime 可用。
long long UtcOffsetMs() {
    const std::time_t t0 = std::time(nullptr);
    std::tm g{};
#if defined(_WIN32)
    gmtime_s(&g, &t0);
#else
    g = *std::gmtime(&t0);
#endif
    g.tm_isdst = -1;
    return static_cast<long long>(std::difftime(std::mktime(&g), t0)) * 1000;
}

// 本地墙上时钟的 epoch 毫秒（GetSystemDate 一系用；与 OP_TIME_NOW 的逻辑时钟
// 不同源 —— 那里为了可复现性走累计周期，这里要的是真实日期）。
long long EpochMsLocal() {
    const long long utc = std::chrono::duration_cast<std::chrono::milliseconds>(
                              std::chrono::system_clock::now().time_since_epoch())
                              .count();
    return utc - UtcOffsetMs();
}

// 按本地 epoch 毫秒设置系统时钟（SetSystemDate 一系）。Windows 走 SetSystemTime
// （吃 UTC，要把本地 epoch 加回偏移）；POSIX 走 clock_settime(CLOCK_REALTIME)。
bool SetClockLocal(long long epochMsLocal) {
    const long long utcMs = epochMsLocal + UtcOffsetMs();
#if defined(_WIN32)
    const std::time_t t = static_cast<std::time_t>(utcMs / 1000);
    std::tm u{};
    gmtime_s(&u, &t);
    const SYSTEMTIME st{static_cast<WORD>(u.tm_year + 1900), static_cast<WORD>(u.tm_mon + 1),
                        0, static_cast<WORD>(u.tm_mday), static_cast<WORD>(u.tm_hour),
                        static_cast<WORD>(u.tm_min),  static_cast<WORD>(u.tm_sec),
                        static_cast<WORD>(utcMs % 1000)};
    return SetSystemTime(&st) != 0;
#else
    const timespec ts{static_cast<time_t>(utcMs / 1000), static_cast<long>(utcMs % 1000) * 1000000L};
    return clock_settime(CLOCK_REALTIME, &ts) == 0;
#endif
}

// 实数的千分位文本（AddDelimiter）：整数部分每 3 位插 ','；lr 选 LREAL 精度
//（%.17g 保证 double 往返，REAL 用 %.9g 对应 float32 往返）。指数形态不处理。
std::string FormatDelims(double v, bool lr) {
    char buf[64];
    std::snprintf(buf, sizeof buf, lr ? "%.17g" : "%.9g", v);
    const std::string s(buf);
    const size_t epos = s.find_first_of("eE");
    size_t intEnd = s.find('.');
    if (intEnd == std::string::npos)
        intEnd = epos != std::string::npos ? epos : s.size();
    const size_t intBeg = (!s.empty() && s[0] == '-') ? 1 : 0;
    const std::string intPart = s.substr(intBeg, intEnd - intBeg);
    std::string grouped;
    int cnt = 0;
    for (auto it = intPart.rbegin(); it != intPart.rend(); ++it) {
        if (cnt && cnt % 3 == 0) grouped += ',';
        grouped += *it;
        ++cnt;
    }
    std::reverse(grouped.begin(), grouped.end());
    return s.substr(0, intBeg) + grouped + s.substr(intEnd);
}

// 大小写折叠：窄串按 Latin-1 字节（含 À-Þ/à-þ 区间，排除 × ÷）；宽串是 UTF-8，
// 只映射 ASCII 字节 —— 多字节序列的续字节不含 ASCII 字母值，逐字节改是安全的。
std::string StrCaseFold(const std::string& s, bool wide, bool upper) {
    std::string r = s;
    for (char& ch : r) {
        unsigned char c = static_cast<unsigned char>(ch);
        if (upper) {
            if (c >= 'a' && c <= 'z') c -= 32;
            else if (!wide && c >= 0xE0 && c <= 0xFE && c != 0xF7) c -= 0x20;
        } else {
            if (c >= 'A' && c <= 'Z') c += 32;
            else if (!wide && c >= 0xC0 && c <= 0xDE && c != 0xD7) c += 0x20;
        }
        ch = static_cast<char>(c);
    }
    return r;
}

// 去空白（TrimL/TrimR）：ASCII 空白逐字节处理，UTF-8 续字节安全。
std::string StrTrimSide(const std::string& s, bool left) {
    size_t b = 0, e = s.size();
    if (left) while (b < e && IsSpaceCh(s[b])) ++b;
    else while (e > b && IsSpaceCh(s[e - 1])) --e;
    return s.substr(b, e - b);
}

// 读一行（去 \r\n）。返回 false = EOF 且无任何数据；最后一行无换行也交付。
bool ReadFileLine(FILE* f, std::string* out) {
    out->clear();
    char buf[4096];
    while (std::fgets(buf, sizeof buf, f)) {
        *out += buf;
        if (!out->empty() && out->back() == '\n') {
            out->pop_back();
            if (!out->empty() && out->back() == '\r') out->pop_back();
            return true;
        }
    }
    if (!out->empty()) {
        if (out->back() == '\r') out->pop_back();
        return true;
    }
    return false;
}

std::string Utf8TakeLast(const std::string& s, size_t take) {
    const size_t total = Utf8Len(s);
    if (take >= total) return s;
    return s.substr(Utf8ByteAt(s, total - take));
}

// 字节下标 -> 该处的码点序号（0 基）
size_t Utf8CpIndex(const std::string& s, size_t byteIdx) {
    size_t n = 0;
    for (size_t i = 0; i < byteIdx && i < s.size(); ++i)
        if (IsUtf8Start(static_cast<unsigned char>(s[i]))) ++n;
    return n;
}

// 单个 UTF-8 码点的字节数（首字节的长度前导；非法形态按 1 处理）
size_t Utf8SeqLen(unsigned char b) {
    if ((b & 0x80) == 0) return 1;
    if ((b & 0xE0) == 0xC0) return 2;
    if ((b & 0xF0) == 0xE0) return 3;
    if ((b & 0xF8) == 0xF0) return 4;
    return 1;
}

unsigned long Utf8Decode(const std::string& s, size_t i, size_t len) {
    // 首字节里"有效位"的掩码：1 字节 0x7F、2 字节 0x1F、3 字节 0x0F、4 字节 0x07。
    // 写成位移公式很容易把 1 字节情形算成 0x3F（那样 ASCII 'a' 会变成 0x21）。
    static const unsigned char kLeadMask[5] = {0x00, 0x7F, 0x1F, 0x0F, 0x07};
    const size_t l = len < 1 ? 1 : (len > 4 ? 4 : len);
    unsigned long cp = static_cast<unsigned char>(s[i]) & kLeadMask[l];
    for (size_t k = 1; k < l && i + k < s.size(); ++k)
        cp = (cp << 6) | (static_cast<unsigned char>(s[i + k]) & 0x3Fu);
    return cp;
}

std::string Utf8Encode(unsigned long cp) {
    std::string out;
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
    return out;
}

// STRING -> WSTRING：STRING 的每个字节就是一个 Latin-1 码位，展开成 UTF-8。
// 已是 ASCII 的字节序列（数值文本、`'abc'`）转出来与原字节相同。
std::string Latin1ToUtf8(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char b : s) out += Utf8Encode(b);
    return out;
}

// WSTRING -> STRING：码点 > 0xFF 无法用单字节表示，取 '?' 并回报（调用方告警一次）。
std::string Utf8ToLatin1(const std::string& s, bool* lossy) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size();) {
        const size_t len = Utf8SeqLen(static_cast<unsigned char>(s[i]));
        const unsigned long cp = Utf8Decode(s, i, len);
        if (cp > 0xFF) {
            out += '?';
            if (lossy) *lossy = true;
        } else {
            out += static_cast<char>(cp);
        }
        i += len == 0 ? 1 : len;
    }
    return out;
}
// 安全的 double -> int64 转换（与 Native 侧 LADDER_SAFE_D2I64 语义一致）：
// NaN 归 0，Inf 或超 int64 范围钳位，消除未定义行为。
long long SafeDoubleToI64(double v) {
    if (std::isnan(v)) return 0;
    if (v >= 9223372036854775808.0) return std::numeric_limits<long long>::max();
    if (v <= -9223372036854775808.0) return std::numeric_limits<long long>::min();
    return static_cast<long long>(v);
}

}  // namespace

void IrInterpreter::SetWarnSink(WarnSink sink) { warn_ = std::move(sink); }

void IrInterpreter::CloseAllFiles() {
    for (const auto& [h, f] : fileTable_) {
        (void)h;
        if (f != nullptr) std::fclose(f);
    }
    fileTable_.clear();
    fileNextHandle_ = 1;
}

bool IrInterpreter::ResolveSafeFilePath(const std::string& raw, std::string& outPath,
                                        std::string& reason) const {
    if (raw.empty() || raw.find('\0') != std::string::npos) {
        reason = "文件路径为空或含非法 NUL 字符";
        return false;
    }
    namespace fs = std::filesystem;
    const fs::path p(raw);
    for (const auto& part : p) {
        if (part == "..") {
            reason = "文件路径禁止包含 '..' 路径穿越";
            return false;
        }
    }
    if (!fileRoot_.empty()) {
        const fs::path root = fs::path(fileRoot_).lexically_normal();
        const fs::path resolved =
            (p.is_absolute() ? p : (root / p)).lexically_normal();
        const fs::path rel = resolved.lexically_relative(root);
        if (rel.empty() || *rel.begin() == ".." || rel.is_absolute()) {
            reason = "文件路径超出允许的工作根目录";
            return false;
        }
        outPath = resolved.string();
        return true;
    }
    outPath = raw;
    return true;
}

void IrInterpreter::ResetOpSlotCache() {
    opSlots_.clear();
    opSlots_.resize(segments_.size());
    for (size_t s = 0; s < segments_.size(); ++s) {
        const auto& ops = segments_[s];
        const int n = static_cast<int>(ops.size());
        auto& cache = opSlots_[s];
        cache.assign(ops.size(), OpSlotCache{});
        // 预计算 IF/ELSE 跳转目标（O(N) 一次构建，执行期 O(1) 跳转）：
        // 语义严格对齐 IfFalse（IF 条件假跳到首个同级 ELSE 或同级 END_IF）与
        // OP_ELSE（真分支结束跳到同级 END_IF），未闭合统一落段尾 n。
        struct IfFrame {
            int ifPc = -1;
            std::vector<int> elsePcs;
        };
        std::vector<IfFrame> stack;
        stack.reserve(16);
        for (int i = 0; i < n; ++i) {
            cache[static_cast<size_t>(i)].ifDepth = static_cast<int>(stack.size());
            const int op = ops[static_cast<size_t>(i)].op;
            if (IsIfGroup(op)) {
                stack.push_back(IfFrame{i, {}});
            } else if (op == OP_ELSE) {
                if (!stack.empty()) {
                    IfFrame& top = stack.back();
                    if (top.elsePcs.empty())
                        cache[static_cast<size_t>(top.ifPc)].jumpTarget = i;
                    top.elsePcs.push_back(i);
                }
            } else if (op == OP_END_IF) {
                if (!stack.empty()) {
                    const IfFrame top = std::move(stack.back());
                    stack.pop_back();
                    if (top.elsePcs.empty())
                        cache[static_cast<size_t>(top.ifPc)].jumpTarget = i;
                    for (int ep : top.elsePcs)
                        cache[static_cast<size_t>(ep)].jumpTarget = i;
                }
            }
        }
        // 未闭合的 IF / ELSE 落到段尾 n（与原版 oops() 停段尾语义一致）
        for (const auto& f : stack) {
            if (f.elsePcs.empty())
                cache[static_cast<size_t>(f.ifPc)].jumpTarget = n;
            for (int ep : f.elsePcs)
                cache[static_cast<size_t>(ep)].jumpTarget = n;
        }
    }
    opSlotsDirty_ = false;
}

void IrInterpreter::SetSegments(std::vector<std::vector<IrOp>> segments) {
    CloseAllFiles();
    segments_ = std::move(segments);
    ResetOpSlotCache();
    // 段集合换了：(段, pc) 这套位置全失效 —— 暂停位置与恢复豁免都作废，
    // 断点由调用侧（下载/在线修改）按同一口径清掉。
    paused_ = false;
    resumeSkip_ = {-1, -1};
}

void IrInterpreter::SetBreakpoints(std::vector<BpLoc> bps) {
    breakpoints_ = std::move(bps);
}

void IrInterpreter::ClearBreakpoints() { breakpoints_.clear(); }

IrInterpreter::~IrInterpreter() { CloseAllFiles(); }

void IrInterpreter::SetRetainVars(std::vector<std::string> names) {
    retains_.assign(std::make_move_iterator(names.begin()),
                    std::make_move_iterator(names.end()));
    std::sort(retains_.begin(), retains_.end());
    retains_.shrink_to_fit();
}

bool IrInterpreter::IsRetain(const std::string& name) const {
    return std::binary_search(retains_.begin(), retains_.end(), name);
}

void IrInterpreter::SetPersistentVars(std::vector<std::string> names) {
    persistents_.assign(std::make_move_iterator(names.begin()),
                        std::make_move_iterator(names.end()));
    std::sort(persistents_.begin(), persistents_.end());
    persistents_.shrink_to_fit();
}

bool IrInterpreter::IsPersistent(const std::string& name) const {
    return std::binary_search(persistents_.begin(), persistents_.end(), name);
}

std::vector<unsigned char>& IrInterpreter::Image(DirectArea area) {
    return image_[area == DirectArea::Input ? 0
                  : area == DirectArea::Output ? 1 : 2];
}
const std::vector<unsigned char>& IrInterpreter::Image(DirectArea area) const {
    return image_[area == DirectArea::Input ? 0
                  : area == DirectArea::Output ? 1 : 2];
}

void IrInterpreter::SetImageSize(DirectArea area, size_t bytes) {
    Image(area).assign(bytes, 0);
}

// 区下标：I=0、Q=1、M=2（与 image_ 一致）
static int AreaIndex(DirectArea area) {
    return area == DirectArea::Input ? 0 : area == DirectArea::Output ? 1 : 2;
}

void IrInterpreter::SetAreaLimit(DirectArea area, size_t bytes) {
    areaLimit_[AreaIndex(area)] = bytes;
    // 已有的映像不比上限短：定容变小不该让历史内容悬在界外（重新装载会重置）
    std::vector<unsigned char>& img = Image(area);
    if (bytes > 0 && img.size() > bytes) img.resize(bytes);
}

size_t IrInterpreter::AreaLimit(DirectArea area) const {
    return areaLimit_[AreaIndex(area)];
}

bool IrInterpreter::WouldOverflow(DirectArea area, size_t firstByte, size_t count) const {
    const size_t cap = areaLimit_[AreaIndex(area)];
    if (cap == 0) return false;          // 未定容 = 不限，沿用旧的自动扩容语义
    if (firstByte > cap) return true;    // firstByte==cap 且 count>0 也越界
    return count > cap - firstByte;
}

size_t IrInterpreter::ImageSize(DirectArea area) const { return Image(area).size(); }
const unsigned char* IrInterpreter::ImageData(DirectArea area) const {
    if (Image(area).empty()) return nullptr;
    return Image(area).data();
}
void IrInterpreter::LoadImage(DirectArea area, const unsigned char* data, size_t bytes) {
    if (data == nullptr) return;
    Image(area).assign(data, data + bytes);
}
void IrInterpreter::StoreImage(DirectArea area, unsigned char* out, size_t bytes) const {
    if (out == nullptr) return;
    const std::vector<unsigned char>& img = Image(area);
    for (size_t i = 0; i < bytes; ++i) out[i] = i < img.size() ? img[i] : 0;
}

// 名字 -> 解码结果，只解析一次（直接地址会在每个扫描周期的每次读写都被判一遍）。
// 两条来源：名字本身就是地址形态（裸 %MW0），或装载期登记的定位变量（x AT %MW0）。
const DirectAddr* IrInterpreter::DirectView(const std::string& name) {
    auto hit = dirCache_.find(name);
    if (hit != dirCache_.end()) return hit->second.ok ? &hit->second : nullptr;
    if (!name.empty() && name[0] == '%') {
        DirectAddr d = ParseDirectAddr(name);
        // 梯形图/FBD 的元件地址是用户手填的，没有经过 ST 那一层的归一化：
        // %mw0、%MW8_000 这些写法在元件里合法，但 matiec 的字符类只认大写。
        // 这里再归一一次试解析，同一个物理点就不会因为大小写/下划线而分裂成
        // "映像里的一格" + "vars_ 里的一个整数槽"两份存储。
        if (!d.ok) d = ParseDirectAddr(NormalizeDirectAddrText(name));
        dirCache_.emplace(name, d);
        return d.ok ? &dirCache_[name] : nullptr;
    }
    auto al = dirAliases_.find(name);
    if (al != dirAliases_.end()) {
        dirCache_.emplace(name, al->second);
        return &dirCache_[name];
    }
    dirCache_.emplace(name, DirectAddr{});   // 缓存"不是地址"这个否定结论
    return nullptr;
}

bool IrInterpreter::IsDirectName(const std::string& name) {
    return DirectView(name) != nullptr;
}

// 装载期登记定位变量：不登记的话 AT 名字走 vars_ 槽、裸地址写法走映像，一次写入
// 两边看不见，等于把同一个存储单元静默分裂成两个变量。
void IrInterpreter::BindDirectAddress(const std::string& varName,
                                      const std::string& addrText) {
    const DirectAddr d = ParseDirectAddr(addrText);
    if (!d.ok) return;
    dirAliases_[varName] = d;
    dirCache_.erase(varName);   // 名字的意义变了，作废上一次的判定
    opSlotsDirty_ = true;
}

// VAR_ACCESS 的访问名：与目标同一存储单元的另一个句柄。
// 拒绝两类绑定，因为它们都会让"一跳解析"变成不成立：目标是另一个别名（链式/成环，
// 解析就得带迭代与访问标记），以及别名把自己的目标当成新名字（自引用）。
void IrInterpreter::BindAlias(const std::string& alias, const std::string& target,
                              bool readOnly) {
    if (alias.empty() || target.empty() || alias == target) return;
    if (aliases_.count(target)) {
        if (warn_) warn_("VAR_ACCESS 别名 '" + target + "' 又被用作另一个访问的目标，忽略");
        return;
    }
    if (!aliases_.count(alias)) aliasOrder_.push_back(alias);
    aliases_[alias] = AliasInfo{target, readOnly};
    opSlotsDirty_ = true;
}

std::string IrInterpreter::AliasTarget(const std::string& name) const {
    auto it = aliases_.find(name);
    return it == aliases_.end() ? std::string() : it->second.target;
}

bool IrInterpreter::IsReadOnlyAlias(const std::string& name) const {
    auto it = aliases_.find(name);
    return it != aliases_.end() && it->second.readOnly;
}

void IrInterpreter::BindIoBoard(IoBoard* board) { ioBoard_ = board; }

// 周期头：板上输入 → %I 映像。交换长度取"映像当前大小"与"板容量"的较大者，
// 于是程序没碰过的通道也读得到低电平，而不是留着上一轮的脏值。
// 注意用 resize 而不是 assign：assign 会先把已有内容清零。
// 定容生效时交换长度截到区上限：板的字节数是现场组态决定的，不能让它把
// %I 区撑破（否则"划区"只在程序读写时有效、却被 IO 搬运悄悄绕过）。
void IrInterpreter::RefreshInputs() {
    if (ioBoard_ == nullptr) return;
    std::vector<unsigned char>& img = Image(DirectArea::Input);
    const size_t cap = AreaLimit(DirectArea::Input);
    size_t n = img.size() > ioBoard_->InputBytes() ? img.size() : ioBoard_->InputBytes();
    if (cap > 0 && n > cap) {
        ++overflowCount_;
        lastOverflow_ = "%I 区容量 " + std::to_string(cap) + " 字节 < 板输入 " +
                        std::to_string(ioBoard_->InputBytes()) + " 字节";
        n = cap;
    }
    img.resize(n, 0);
    if (n == 0) return;
    ioBoard_->ReadInputs(img.data(), n);
    ReapplyForcedInputs();
}

// 强制表也要压住"输入注入"。映像刷新是一次整体搬运（ReadInputs 直接写 image_），
// 不走 SetVar 那条带 ForcedBlocks 闸门的路径 —— 而命名 ioBits 现在就住在映像里
// （与 %I/%Q 同一条通路），不补这一步的话：强制 IN0 := 0，下一拍周期头又把现场值
// 1 灌回来，强制形同虚设。强制的语义就是"比程序与输入都优先"，所以这里按强制表
// 把被强制的那些输入格写回强制值。
void IrInterpreter::ReapplyForcedInputs() {
    if (forced_.empty()) return;
    std::vector<unsigned char>& img = Image(DirectArea::Input);
    for (const auto& kv : forced_) {
        const DirectAddr* pd = DirectView(kv.first);
        if (pd == nullptr || pd->area != DirectArea::Input) continue;
        const DirectAddr& d = *pd;
        if (d.isBit()) {
            const int bit = d.bit < 0 ? 0 : (d.bit % 8);
            const long long by = d.bitByte();
            if (by < 0 || static_cast<size_t>(by) >= img.size()) continue;
            const unsigned char mask = static_cast<unsigned char>(1u << bit);
            if (kv.second.AsInt() != 0) img[static_cast<size_t>(by)] |= mask;
            else                        img[static_cast<size_t>(by)] =
                                            static_cast<unsigned char>(img[static_cast<size_t>(by)] & ~mask);
        } else {
            const int nb = (d.bits > 0 ? d.bits : 8) / 8;
            if (d.byte < 0 || nb <= 0) continue;
            if (static_cast<size_t>(d.byte + nb) > img.size()) continue;
            const unsigned long long u = static_cast<unsigned long long>(kv.second.AsInt());
            for (int i = 0; i < nb; ++i)
                img[static_cast<size_t>(d.byte) + static_cast<size_t>(i)] =
                    static_cast<unsigned char>((u >> (8 * i)) & 0xFFu);
        }
    }
}

// 周期尾：%Q 映像 → 板上输出。映像比板短时按 0 补齐再推（程序这轮没写的输出点
// 必须断开，不能沿用上周期的值）；长于板的部分由板侧丢弃。定容同 RefreshInputs。
void IrInterpreter::FlushOutputs() {
    if (ioBoard_ == nullptr) return;
    std::vector<unsigned char>& img = Image(DirectArea::Output);
    const size_t cap = AreaLimit(DirectArea::Output);
    size_t n = img.size() > ioBoard_->OutputBytes() ? img.size() : ioBoard_->OutputBytes();
    if (cap > 0 && n > cap) {
        ++overflowCount_;
        lastOverflow_ = "%Q 区容量 " + std::to_string(cap) + " 字节 < 板输出 " +
                        std::to_string(ioBoard_->OutputBytes()) + " 字节";
        n = cap;
    }
    img.resize(n, 0);
    if (n == 0) return;
    ioBoard_->WriteOutputs(img.data(), n);
}

// 名字 -> 值的唯一入口。存储层是"槽数组（slotVals_）+ 名字索引（slotIds_）"，
// 所以任何"给我那个变量的 IrValue"都必须从这里走 —— 旧代码里那些直接摸
// vars_ 的地方（整槽拷贝、快照、SetForce 探形态）现在都改成本函数。
IrValue& IrInterpreter::VarRef(const std::string& name, const IrValue& init) {
    const auto it = slotIds_.find(name);
    if (it != slotIds_.end()) return slotVals_[static_cast<std::size_t>(it->second)];
    // 首次访问：分配槽号并把三个容器同步长大（slotIds_/slotNames_/slotVals_
    // 的下标必须始终一一对应，长度也必须相等）。
    const int id = static_cast<int>(slotNames_.size());
    slotIds_.emplace(name, id);
    slotNames_.push_back(name);
    slotVals_.emplace_back(init);
    return slotVals_.back();
}

bool IrInterpreter::KnownVar(const std::string& name) {
    if (auto a = aliases_.find(name); a != aliases_.end()) return KnownVar(a->second.target);
    if (slotIds_.count(name) > 0) return true;
    return DirectView(name) != nullptr;
}

// ---- 强制表（见头文件注释：判定点唯一，撤除后不主动恢复）----

// 访问名 -> 目标槽名。别名表里 readOnly 是**这条访问**的属性，同一个变量可以同时
// 有只读访问名与可写原名，所以只读只挡住"通过这个名字强制"，不挡住目标本身。
std::string IrInterpreter::ForceSlot(const std::string& name, bool* readOnly) const {
    const auto a = aliases_.find(name);
    if (a == aliases_.end()) {
        if (readOnly != nullptr) *readOnly = false;
        return name;
    }
    if (readOnly != nullptr) *readOnly = a->second.readOnly;
    return a->second.target;
}

bool IrInterpreter::ForcedBlocks(const std::string& name) {
    const auto it = forced_.find(name);
    if (it == forced_.end()) return false;
    // 告警按名字去重：程序每拍都写同一个强制点，不去重就是把日志刷满，
    // 真信息反而看不见。撤除后再强制（SetForce）会清掉标记，重新提醒一次。
    if (warn_ && !forceWarned_[name]) {
        forceWarned_[name] = true;
        // 排版走 common 的唯一口径（FormatIecValueText）：布尔给 TRUE/FALSE、字符串给
        // 引号形态，与监视表/上位机看到的同一份文本，免得同一个值两处写法不同
        warn_("写入被强制表忽略: '" + name + "' 保持强制值 " +
              FormatIecValueText(it->second, std::string()));
    }
    return true;
}

bool IrInterpreter::SetForce(const std::string& name, const IrValue& v, std::string& why,
                             long long strAux, char slotForm) {
    bool readOnly = false;
    const std::string slot = ForceSlot(name, &readOnly);
    if (readOnly) {
        why = "'" + name + "' 是 READ_ONLY 的 VAR_ACCESS，不能从这里强制（请对目标变量下强制）";
        return false;
    }
    // 与上位机写值同一门禁：只强制已存在的槽/已登记的直接寻址单元，
    // 不凭空造变量（否则强制表会把幽灵名字带进快照）
    if (!KnownVar(slot)) {
        why = "变量 '" + slot + "' 不存在（强制不创建槽位）";
        return false;
    }
    const bool direct = IsDirectName(slot);
    // 形态判定要看**已存在的那个槽**是什么形态。槽数组下这一步是"名字换槽号
    // 再取值"，与旧版按名字查 map 得到的是同一份结论。
    const auto cur = slotIds_.find(slot);
    const auto curVal = [&]() -> const IrValue* {
        return cur != slotIds_.end() ? &slotVals_[static_cast<std::size_t>(cur->second)] : nullptr;
    };
    const IrValue* curPtr = curVal();
    const bool slotStr = slotForm == 's' || (!direct && curPtr != nullptr && curPtr->IsStr());
    const bool slotReal =
        slotForm == 'r' || (!direct && !slotStr && curPtr != nullptr && curPtr->IsReal());
    if (v.IsStr() != slotStr) {
        why = slotStr ? ("'" + slot + "' 是字符串槽，强制值必须是字符串（收到数值）")
                      : ("'" + slot + "' 不是字符串槽，不能用字符串强制");
        return false;
    }
    if (slotStr && direct) {
        why = "'" + slot + "' 是直接寻址单元（位/字节/字/双字/长字），没有字符串形态";
        return false;
    }
    // 只有 REAL/LREAL 槽收浮点：直接寻址单元与整型/位串槽收到浮点一律拒绝，
    // 免得"强制 %MW0 = 2.5"被静默写成 2（表里记 2.5、槽里是 2，两份真相）
    if (v.IsReal() && !slotReal) {
        why = "'" + slot + "' 不是 REAL/LREAL 槽，不接受浮点强制值（那是截断）";
        return false;
    }
    // 改判/重下强制时先撤旧条目：否则这次"写穿"会被自己的守卫吞掉，表现是
    // "在监视表里把强制值从 42 改成 100，程序却一动不动"——那正是这道守卫存在的
    // 理由，所以要绕开它。登记放在写穿之后，按槽里**实际存下的值**记，于是字符串
    // 的截断、整数加宽成 REAL 都反映进表里，而不是表与槽各一份真相。
    forced_.erase(slot);
    forceWarned_.erase(slot);
    if (v.IsStr()) SetStr(slot, v.AsStr(), strAux);
    else if (slotReal) SetReal(slot, v.AsReal());   // 整数强制值在这里按 IEC 加宽
    else SetVar(slot, v.AsInt());
    IrValue stored;
    if (v.IsStr()) stored = IrValue::FromStr(GetStr(slot));
    else if (slotReal) stored = IrValue::FromReal(GetReal(slot));
    else stored = IrValue(GetVar(slot));
    forced_[slot] = stored;
    SyncSlotForced(slot, true);
    return true;
}

bool IrInterpreter::ReleaseForce(const std::string& name) {
    bool readOnly = false;
    const std::string slot = ForceSlot(name, &readOnly);
    const auto it = forced_.find(slot);
    if (it == forced_.end()) return false;
    forced_.erase(it);
    forceWarned_.erase(slot);   // 再强制时该重新告警一次
    SyncSlotForced(slot, false);
    return true;
}

std::size_t IrInterpreter::ReleaseAllForces() {
    const std::size_t n = forced_.size();
    forced_.clear();
    forceWarned_.clear();
    // 槽标志是 forced_ 的缓存，必须一起清 —— 漏了会让"已经撤除的强制点"
    // 在机器码路径上继续吞写入，而解释器路径已经不吞了。
    // 这条是全表扫描，但撤除全部强制只在装载/停机时发生，不在热路径上。
    for (IrValue& v : slotVals_) v.SetForced(false);
    return n;
}

std::vector<std::string> IrInterpreter::IndirectVarNames() {
    std::vector<std::string> out;
    std::set<std::string> seen;
    // 地址形态的名字与登记的 AT 定位名：DirectView 一次性覆盖这两类
    //（它先查地址语法、再查 dirAliases_ 登记表）。
    for (const auto& kv : slotIds_) {
        if (DirectView(kv.first) != nullptr && seen.insert(kv.first).second)
            out.push_back(kv.first);
    }
    // AT 定位名与 ioBits 绑定名不会进入 slotIds_，必须显式从 dirAliases_ 导出，
    // 否则 irnative 会误把它们编成直连幽灵槽而与过程映像断链。
    for (const auto& kv : dirAliases_) {
        if (seen.insert(kv.first).second) out.push_back(kv.first);
    }
    // VAR_ACCESS 访问名：它们是别名，值落在目标槽上，自己不占存储
    for (const std::string& a : aliasOrder_)
        if (seen.insert(a).second) out.push_back(a);
    return out;
}

void IrInterpreter::SyncSlotForced(const std::string& slot, bool forced) {
    if (IsDirectName(slot)) return;  // 直接地址走映像，不在槽数组里
    const auto it = slotIds_.find(slot);
    if (it == slotIds_.end()) return;
    slotVals_[static_cast<std::size_t>(it->second)].SetForced(forced);
}

bool IrInterpreter::IsForced(const std::string& name) {
    bool readOnly = false;
    return forced_.count(ForceSlot(name, &readOnly)) > 0;
}

std::map<std::string, long long> IrInterpreter::IntSnapshot() {
    std::map<std::string, long long> out;
    // 槽数组是唯一存储：槽号即下标，名字按同序存在 slotNames_ 里
    for (std::size_t i = 0; i < slotVals_.size(); ++i)
        out.emplace(slotNames_[i], slotVals_[i].AsInt());
    // 已被本项目触及的直接寻址单元（名字或裸地址形态）也出行，否则 % 侧的变量
    // 在监视表里整个看不见。这里必须**覆盖** vars_ 那一行：装载期先 SetVar 建过槽
    // 的名字后来被定位到映像时，vars_ 里那份是死值，权威值在映像里。
    for (const auto& kv : dirCache_)
        if (kv.second.ok) out[kv.first] = GetVar(kv.first);
    for (const auto& kv : dirAliases_) out[kv.first] = GetVar(kv.first);
    // VAR_ACCESS 的访问名也出行：它是同一个存储单元的另一个句柄，监视表与上位机
    // 按哪个名字看到它都该看得到（值取自目标，不另存一份）
    for (const auto& alias : aliasOrder_) out[alias] = GetVar(alias);
    return out;
}

std::map<std::string, IrValue> IrInterpreter::ValueSnapshot() {
    std::map<std::string, IrValue> out;
    for (std::size_t i = 0; i < slotVals_.size(); ++i)
        out.emplace(slotNames_[i], slotVals_[i]);
    for (const auto& kv : dirCache_)
        if (kv.second.ok) out[kv.first] = IrValue(GetVar(kv.first));
    for (const auto& kv : dirAliases_) out[kv.first] = IrValue(GetVar(kv.first));
    // VAR_ACCESS 的访问名也出行：值取自目标槽（REAL/STRING 要保住值形态），
    // 但目标已定位到映像时按整数形态给 —— 映像格本来就是整数视图
    for (const auto& alias : aliasOrder_) {
        auto a = aliases_.find(alias);
        if (a == aliases_.end()) continue;
        auto t = slotIds_.find(a->second.target);
        out[alias] = (t != slotIds_.end() && !IsDirectName(a->second.target))
                         ? slotVals_[static_cast<std::size_t>(t->second)]
                         : IrValue(GetVar(alias));
    }
    return out;
}

// 映像访问：**未定容**（areaLimit_==0）时按需扩容，越界不当成运行期故障，
// 与"未声明变量自动建 0 槽"同一口径（老工程照跑）。
// **已定容**时（装载期按 MemoryConfig 划区）越界被拒绝：读回 0、写忽略、记一次
// 越界并留地址原文 —— 划区的意义就是让"写出界"变成看得见的故障而不是静默扩容。
bool IrInterpreter::ReadDirect(const std::string& name, long long* v) {
    const DirectAddr* pd = DirectView(name);
    if (pd == nullptr) return false;
    const DirectAddr& d = *pd;
    std::vector<unsigned char>& img = Image(d.area);
    if (d.isBit()) {
        // 裸 X 形态（%QX0，无 .N 后缀）bit = -1：按该字节的位 0 整格读写
        // （BOOL 定位变量的语义）。高位访问（%MW0.8..15/%MD0.8..31/%ML0.8..63）
        // 字节已由 d.bitByte() 前移，字节内位号必须取模 8，否则读恒 0/写无效/UB。
        const int bit = d.bit < 0 ? 0 : (d.bit % 8);
        const long long by = d.bitByte();
        if (by < 0) { *v = 0; return true; }
        if (WouldOverflow(d.area, static_cast<size_t>(by), 1)) {
            ++overflowCount_;
            lastOverflow_ = name;
            *v = 0;
            return true;
        }
        if (static_cast<size_t>(by) >= img.size()) img.resize(static_cast<size_t>(by) + 1, 0);
        *v = (img[static_cast<size_t>(by)] >> bit) & 1u;
        return true;
    }
    const int width = d.bits > 0 ? d.bits : 8;
    const int nb = width / 8;
    if (d.byte < 0 || nb <= 0) { *v = 0; return true; }
    const size_t first = static_cast<size_t>(d.byte);
    if (WouldOverflow(d.area, first, static_cast<size_t>(nb))) {
        ++overflowCount_;
        lastOverflow_ = name;
        *v = 0;
        return true;
    }
    if (first + static_cast<size_t>(nb) > img.size()) img.resize(first + nb, 0);
    // 小端拼字节：与 IEC 位串的常规内存布局一致（%MB0 是 %MW0 的低字节）
    unsigned long long acc = 0;
    for (int i = 0; i < nb; ++i)
        acc |= static_cast<unsigned long long>(img[first + i]) << (8 * i);
    *v = static_cast<long long>(acc);
    return true;
}

bool IrInterpreter::WriteDirect(const std::string& name, long long v) {
    const DirectAddr* pd = DirectView(name);
    if (pd == nullptr) return false;
    const DirectAddr& d = *pd;
    std::vector<unsigned char>& img = Image(d.area);
    if (d.isBit()) {
        // 与 ReadDirect 同口径：裸 X 形态（bit = -1）按位 0 写入，高位访问取模 8
        const int bit = d.bit < 0 ? 0 : (d.bit % 8);
        const long long by = d.bitByte();
        if (by < 0) return true;
        const size_t first = static_cast<size_t>(by);
        if (WouldOverflow(d.area, first, 1)) { ++overflowCount_; lastOverflow_ = name; return true; }
        if (first >= img.size()) img.resize(first + 1, 0);
        const unsigned char mask = static_cast<unsigned char>(1u << bit);
        if (v != 0) img[first] |= mask;
        else                 img[first] = static_cast<unsigned char>(img[first] & ~mask);
        return true;
    }
    const int width = d.bits > 0 ? d.bits : 8;
    const int nb = width / 8;
    if (d.byte < 0 || nb <= 0) return true;
    const size_t first = static_cast<size_t>(d.byte);
    if (WouldOverflow(d.area, first, static_cast<size_t>(nb))) {
        ++overflowCount_;
        lastOverflow_ = name;
        return true;
    }
    if (first + static_cast<size_t>(nb) > img.size()) img.resize(first + nb, 0);
    unsigned long long u = static_cast<unsigned long long>(v);
    for (int i = 0; i < nb; ++i)
        img[first + i] = static_cast<unsigned char>((u >> (8 * i)) & 0xFFu);
    return true;
}

long long IrInterpreter::FastGetVar(int& cachedSlot, const std::string& name) {
    if (cachedSlot >= 0 && static_cast<size_t>(cachedSlot) < slotVals_.size()) {
        const IrValue& v = slotVals_[static_cast<size_t>(cachedSlot)];
        return v.IsReal() ? SafeDoubleToI64(v.AsReal()) : v.AsInt();
    }
    if (cachedSlot == -2) {
        if (aliases_.find(name) == aliases_.end() && DirectView(name) == nullptr) {
            cachedSlot = SlotOf(name);
            const IrValue& v = slotVals_[static_cast<size_t>(cachedSlot)];
            return v.IsReal() ? SafeDoubleToI64(v.AsReal()) : v.AsInt();
        }
        cachedSlot = -1;
    }
    return GetVar(name);
}

void IrInterpreter::FastSetVar(int& cachedSlot, const std::string& name, long long v) {
    if (cachedSlot >= 0 && static_cast<size_t>(cachedSlot) < slotVals_.size()) {
        IrValue& slot = slotVals_[static_cast<size_t>(cachedSlot)];
        if (slot.Forced()) {
            (void)ForcedBlocks(name);
            return;
        }
        slot = IrValue(v);
        return;
    }
    if (cachedSlot == -2) {
        if (aliases_.find(name) == aliases_.end() && DirectView(name) == nullptr) {
            cachedSlot = SlotOf(name);
            IrValue& slot = slotVals_[static_cast<size_t>(cachedSlot)];
            if (slot.Forced()) {
                (void)ForcedBlocks(name);
                return;
            }
            slot = IrValue(v);
            return;
        }
        cachedSlot = -1;
    }
    SetVar(name, v);
}

double IrInterpreter::FastGetReal(int& cachedSlot, const std::string& name) {
    if (cachedSlot >= 0 && static_cast<size_t>(cachedSlot) < slotVals_.size()) {
        return slotVals_[static_cast<size_t>(cachedSlot)].AsReal();
    }
    if (cachedSlot == -2) {
        if (aliases_.find(name) == aliases_.end() && DirectView(name) == nullptr) {
            VarRef(name, IrValue::FromReal(0.0));
            cachedSlot = slotIds_.find(name)->second;
            return slotVals_[static_cast<size_t>(cachedSlot)].AsReal();
        }
        cachedSlot = -1;
    }
    return GetReal(name);
}

void IrInterpreter::FastSetReal(int& cachedSlot, const std::string& name, double v) {
    if (cachedSlot >= 0 && static_cast<size_t>(cachedSlot) < slotVals_.size()) {
        IrValue& slot = slotVals_[static_cast<size_t>(cachedSlot)];
        if (slot.Forced()) {
            (void)ForcedBlocks(name);
            return;
        }
        slot = IrValue::FromReal(v);
        return;
    }
    if (cachedSlot == -2) {
        if (aliases_.find(name) == aliases_.end() && DirectView(name) == nullptr) {
            cachedSlot = SlotOf(name);
            IrValue& slot = slotVals_[static_cast<size_t>(cachedSlot)];
            if (slot.Forced()) {
                (void)ForcedBlocks(name);
                return;
            }
            slot = IrValue::FromReal(v);
            return;
        }
        cachedSlot = -1;
    }
    SetReal(name, v);
}

long long IrInterpreter::GetVar(const std::string& name) {
    // 访问名先跳到目标槽：别名不另存一份值，否则两边会各自漂移
    if (auto a = aliases_.find(name); a != aliases_.end()) return GetVar(a->second.target);
    long long v = 0;
    if (ReadDirect(name, &v)) return v;
    // 读即建 0：保持历史行为（监视表按快照出行）
    const IrValue& slot = VarRef(name, IrValue(0));
    return slot.IsReal() ? SafeDoubleToI64(slot.AsReal()) : slot.AsInt();
}

void IrInterpreter::SetVar(const std::string& name, long long v) {
    if (auto a = aliases_.find(name); a != aliases_.end()) {
        // READ_ONLY 是这条访问的属性：按访问名写要被告警并忽略，目标本身照常可写
        if (a->second.readOnly) {
            if (warn_) warn_("VAR_ACCESS '" + name + "' 声明为 READ_ONLY，写入被忽略");
            return;
        }
        SetVar(a->second.target, v);
        return;
    }
    if (ForcedBlocks(name)) return;
    if (WriteDirect(name, v)) return;
    VarRef(name, IrValue(0)) = IrValue(v);
}

void IrInterpreter::InitVar(const std::string& name, long long v) {
    // 装载期的初始化：RETAIN / PERSISTENT 变量若已有值则跳过，值就跨工程重载
    // 保留（IEC 语义）。运行期写入仍走 SetVar，不受此限制。
    // 注意这里对两者是**同一条**判定 —— 它们的差别不在"装载时保不保"，
    // 而在宿主什么时候清除（冷复位清 RETAIN 不清 PERSISTENT，见 RuntimeEngine::Reset）。
    if (IsDirectName(name)) { WriteDirect(name, v); return; }
    if ((IsRetain(name) || IsPersistent(name)) && slotIds_.count(name)) return;
    VarRef(name, IrValue(0)) = IrValue(v);
}

double IrInterpreter::GetReal(const std::string& name) {
    if (auto a = aliases_.find(name); a != aliases_.end())
        return GetReal(a->second.target);
    // 首次读到就建**浮点形态**的 0 槽（不是整数形态）：形态是槽的固有属性，
    // 建错了监视表会把这个 REAL 变量显示成整型。
    return VarRef(name, IrValue::FromReal(0.0)).AsReal();
}

void IrInterpreter::SetReal(const std::string& name, double v) {
    if (auto a = aliases_.find(name); a != aliases_.end()) {
        if (a->second.readOnly) {
            if (warn_) warn_("VAR_ACCESS '" + name + "' 声明为 READ_ONLY，写入被忽略");
            return;
        }
        SetReal(a->second.target, v);
        return;
    }
    if (ForcedBlocks(name)) return;
    VarRef(name, IrValue(0)) = IrValue::FromReal(v);
}

std::string IrInterpreter::GetStr(const std::string& name) {
    if (auto a = aliases_.find(name); a != aliases_.end())
        return GetStr(a->second.target);
    // 同 GetReal：首次读到就建**字符串形态**的空串槽
    return VarRef(name, IrValue::FromStr(std::string())).AsStr();
}

void IrInterpreter::SetStr(const std::string& name, const std::string& v, long long aux) {
    if (auto a = aliases_.find(name); a != aliases_.end()) {
        if (a->second.readOnly) {
            if (warn_) warn_("VAR_ACCESS '" + name + "' 声明为 READ_ONLY，写入被忽略");
            return;
        }
        SetStr(a->second.target, v, aux);
        return;
    }
    if (ForcedBlocks(name)) return;
    // aux = 容量 | 宽标记（见 IrModel.hpp 的 PackStrAux）：窄串按字节截，宽串按码点截。
    // 按码点截时不会切进多字节序列中间 —— 这正是"用 UTF-8 承载 WSTRING"必须保证的。
    std::string s = v;
    const long long cap = ladderapp::ir::StrAuxCap(aux);
    if (cap > 0) {
        if (ladderapp::ir::StrAuxWide(aux)) s = Utf8TakeFirst(s, static_cast<size_t>(cap));
        else if (static_cast<long long>(s.size()) > cap) s.resize(static_cast<size_t>(cap));
    }
    VarRef(name, IrValue(0)) = IrValue::FromStr(std::move(s));
}

// fscanf 读到值后若停在值间空白，feof 指示器不置位（只有越过流尾才置）；
// xEOF 语义是"后面还有没有值"——跳过值间空白再探一下，撞到流尾 feof 才置 1。
static void ProbeFileEof(FILE* f) {
    int c;
    while ((c = std::fgetc(f)) != EOF && std::isspace(static_cast<unsigned char>(c))) {
    }
    if (c != EOF) std::ungetc(c, f);
}

FILE* IrInterpreter::FileByHandle(const std::string& handleVar) {
    const long long h = GetVar(handleVar);
    if (h <= 0) return nullptr;
    const auto it = fileTable_.find(h);
    return it == fileTable_.end() ? nullptr : it->second;
}

bool IrInterpreter::Bit(const std::string& name) { return GetVar(name) != 0; }

// 走 SetVar 而不是直写 vars_：名字是直接地址时，位必须落在 I/O 映像的那一格上
void IrInterpreter::SetBit(const std::string& name, bool on) { SetVar(name, on ? 1 : 0); }

bool IrInterpreter::ReadVarBit(const std::string& name, long long bit) {
    if (auto a = aliases_.find(name); a != aliases_.end()) return ReadVarBit(a->second.target, bit);
    const DirectAddr* d = DirectView(name);
    if (d != nullptr) {
        // 映像内的绝对位号 = 字节*8 + 位号（与 ST 侧 %MW0.9 → 字节 1 位 1 同一算法）
        const long long absByte = d->byte + bit / 8;
        const int absBit = static_cast<int>(bit % 8);
        if (absByte < 0) return false;
        if (WouldOverflow(d->area, static_cast<size_t>(absByte), 1)) {
            ++overflowCount_;
            lastOverflow_ = name;
            return false;
        }
        std::vector<unsigned char>& img = Image(d->area);
        if (static_cast<size_t>(absByte) >= img.size()) return false;
        return (img[static_cast<size_t>(absByte)] & (1u << absBit)) != 0;
    }
    return (GetVar(name) & (1LL << (bit & kShiftMask))) != 0;
}

void IrInterpreter::WriteVarBit(const std::string& name, long long bit, bool on) {
    if (auto a = aliases_.find(name); a != aliases_.end()) {
        if (a->second.readOnly) {
            if (warn_) warn_("VAR_ACCESS '" + name + "' 声明为 READ_ONLY，写入被忽略");
            return;
        }
        WriteVarBit(a->second.target, bit, on);
        return;
    }
    if (ForcedBlocks(name)) return;
    const DirectAddr* dPtr = DirectView(name);
    if (dPtr != nullptr) {
        // 与 WriteDirect 同一口径：按位写一格，不动兄弟位；定容后越界拒绝并计数
        const DirectAddr& d = *dPtr;
        const long long absByte = d.byte + bit / 8;
        const int absBit = static_cast<int>(bit % 8);
        if (absByte < 0) return;
        if (WouldOverflow(d.area, static_cast<size_t>(absByte), 1)) {
            ++overflowCount_;
            lastOverflow_ = name;
            return;
        }
        std::vector<unsigned char>& img = Image(d.area);
        if (static_cast<size_t>(absByte) >= img.size()) img.resize(absByte + 1, 0);
        const unsigned char mask = static_cast<unsigned char>(1u << absBit);
        if (on) img[static_cast<size_t>(absByte)] |= mask;
        else    img[static_cast<size_t>(absByte)] = static_cast<unsigned char>(
                    img[static_cast<size_t>(absByte)] & ~mask);
        return;
    }
    const long long v = GetVar(name);
    const long long m = 1LL << (bit & kShiftMask);
    SetVar(name, on ? (v | m) : (v & ~m));
}

// 变量名 → 槽编号（首次见到即分配）。指针值 = 编号 + 1，因此 0 可以留作 NULL。
int IrInterpreter::SlotOf(const std::string& name) {
    auto it = slotIds_.find(name);
    if (it != slotIds_.end()) return it->second;
    // 分配一律走 VarRef：槽号索引、名字表、值数组三者必须同步长大。
    // 这里曾经自己推进 slotNames_/slotIds_ 再调 GetVar，那套写法在旧存储
    //（vars_ 是独立一张 map）下没问题，但换成"值按槽号存数组"之后，
    // slotVals_ 会比 slotNames_ 短一格，紧接着按同一个编号取值就越界。
    VarRef(name, IrValue(0));   // 顺带建槽，保证解引用写入时槽存在
    return slotIds_.find(name)->second;
}

bool IrInterpreter::HasBreakpoint(int seg, int pc) const {
    for (const auto& b : breakpoints_)
        if (b.first == seg && b.second == pc) return true;
    return false;
}

std::vector<ServoAction> IrInterpreter::TakeActions() {
    std::vector<ServoAction> out = std::move(actions_);
    actions_.clear();
    return out;
}

void IrInterpreter::CycleStart() {
    timeNs_ += cycleUs_ * 1000;   // 逻辑时钟按基周期推进（标准库定时器读它）
    staging_.clear();  // 参数暂存只在同周期内累积有效
    mcStI_.clear();    // MC 命令暂存同生命周期（上周期残留不能拼进下一条命令）
    mcStR_.clear();
    elemName_.clear();
    curSeg_ = 0;
    curPc_ = 0;
    paused_ = false;
    // 恢复豁免在这里清：Continue 之后扫描线程开新拍走的就是本函数，断点属于
    // **程序**而不是"上一次停下的位置" —— 新一拍从段头重跑，同一条断点还会再停
    // （CODESYS 也是这个手感；想越过它用单步，那条路不重开周期）。清在这里而
    // 不是 DebugContinue 里，是因为开新拍的入口只有这一处。
    resumeSkip_ = {-1, -1};
    // 新周期不带上一段的控制流残值：IF 体内故障（子界陷阱/越界下标/空指针）每拍
    // 进 +1 而 END_IF 走不到，ifDepth_ 就会无界增长（终至有符号溢出 UB），并永久
    // 废掉"裸 ELSE/END_IF 停段"这道保护。
    ResetSegmentControlState();
    // 过程映像的采样点：周期头一次性把板上输入灌进 %I 映像。整个周期里程序读到的
    // 都是这一份快照 —— 这正是过程映像存在的理由（否则同一周期内两次读同一个输入
    // 可能得到不同的值，程序行为就取决于指令排的先后）。
    RefreshInputs();
}

bool IrInterpreter::RunUntilPause() {
    // 恢复豁免已经由命中点自己记下（见 RunSegmentFrom），这里只负责往下跑
    paused_ = false;
    while (curSeg_ < static_cast<int>(segments_.size())) {
        RunSegmentFrom(curSeg_, curPc_);
        if (paused_) return true;  // 命中断点：停在断点 Op 前
        ++curSeg_;                 // 本段执行完（结构边界/段尾/未知 Op）
        curPc_ = 0;
    }
    // 周期跑完才推输出：断点暂停在周期中间时不往外推，避免把"半截计算"送到现场
    FlushOutputs();
    return false;  // 周期完成
}

void IrInterpreter::RunOneCycle() {
    CycleStart();
    RunUntilPause();
}

bool IrInterpreter::RunActivation(const std::vector<int>& segIds) {
    // 参数暂存/元素名缓冲只在一次激活内累积（与 CycleStart 的口径一致）
    staging_.clear();
    mcStI_.clear();
    mcStR_.clear();
    elemName_.clear();
    paused_ = false;
    // 这里**不能**清 resumeSkip_：单步（DebugStep）不重开周期，靠的就是这份
    // "从暂停的那条续跑、豁免一次"的豁免；Continue 开新拍时由 CycleStart 清掉。
    ResetSegmentControlState();
    for (int seg : segIds) {
        if (seg < 0 || seg >= static_cast<int>(segments_.size())) continue;
        curSeg_ = seg;
        // 上次暂停就停在这个段：从暂停的那一条续跑，而不是把段头重放一遍
        // （重放会把断点前的计数器/边沿再算一次）。curPc_ 直接交给 RunSegmentFrom，
        // 暂停位置才会被调用侧读回正确值（以前传的是局部 pc，CurrentPc() 恒为 0）。
        curPc_ = (seg == resumeSkip_.first) ? resumeSkip_.second : 0;
        RunSegmentFrom(seg, curPc_);
        if (paused_) return true;   // 停在断点前，位置留给调用侧读
    }
    return false;
}

// ---- 原生代码（irnative）用的窄接口 ----
// 三个方法都只是给已有实现开一扇门，不引入第二份语义：RunOpRange 复用
// RunSegmentFrom 的同一个循环体，EvalIfCondition 复用 GetStr。

int IrInterpreter::RunOpRange(int segIdx, int from, int to) {
    if (segIdx < 0 || segIdx >= static_cast<int>(segments_.size())) return -1;
    if (to < from) to = from;
    int pc = from;
    RunSegmentFrom(segIdx, pc, to);
    return pc;
}

const std::vector<IrOp>& IrInterpreter::SegmentOps(int seg) const {
    static const std::vector<IrOp> kEmpty;
    if (seg < 0 || seg >= static_cast<int>(segments_.size())) return kEmpty;
    return segments_[static_cast<size_t>(seg)];
}

// 字符串条件求值。只有 OP_IF_STR_EQUALS(172) / OP_IF_STR_LESS(173) 会走到这里
// —— 它们是 IF 组（必须留在原生控制流里），但条件比较的是字符串。生成器保证
// 只在这两个 Op 的位置回调本函数，default 分支纯属防御。
void IrInterpreter::BeginActivation() {
    // 与 RunActivation 开头逐条一致：参数暂存/元素名缓冲只在一次激活内累积
    staging_.clear();
    mcStI_.clear();
    mcStR_.clear();
    elemName_.clear();
    paused_ = false;
    resumeSkip_ = {-1, -1};
    ResetSegmentControlState();
}

void IrInterpreter::RunSegmentOnce(int seg) {
    if (seg < 0 || seg >= static_cast<int>(segments_.size())) return;
    int pc = 0;
    curSeg_ = seg;
    curPc_ = 0;
    RunSegmentFrom(seg, pc);
}

void IrInterpreter::RaiseWarn(int opcode, const std::string& msg) { WarnOnce(opcode, msg); }

void IrInterpreter::NoteForcedWrite(const std::string& name) {
    // 只借它的"判定 + 限频告警"：写入动作已由生成代码在测到标志位时跳过。
    (void)ForcedBlocks(name);
}

bool IrInterpreter::EvalIfCondition(int seg, int pc) {
    if (seg < 0 || seg >= static_cast<int>(segments_.size())) return false;
    const std::vector<IrOp>& ops = segments_[static_cast<size_t>(seg)];
    if (pc < 0 || pc >= static_cast<int>(ops.size())) return false;
    const IrOp& a = ops[static_cast<size_t>(pc)];
    switch (a.op) {
    case OP_IF_STR_EQUALS:
        return GetStr(a.name1) == GetStr(a.name2);
    case OP_IF_STR_LESS:
        return GetStr(a.name1) < GetStr(a.name2);
    default:
        // 不可达：按"故障 + 条件不成立"处理，不静默当作成立 ——
        // 条件被误判为真会把真体当成该走的路，错得很隐蔽。
        Fault(a.op, "原生代码请求求值的条件 Op 未知，本段停止执行");
        return false;
    }
}

// 契约与 Simulate::SimulateIntCode 相同：从 pc 开始执行；
// 返回时停在 ELSE/END_IF（供 IF 嵌套扫描；非递归后仅裸 ELSE/END_IF/未知 Op
// 提前返回）或段尾/END_OF_PROGRAM/断点。
// pcLimit 是 irnative 的桥加进来的执行上界：区间 [start, pcLimit) 跑完即返回，
// 循环体本身一字未动 —— 所以"桥内执行的那几个 Op"与"解释执行的那几个 Op"
// 走的是同一段代码，语义不可能漂移。
void IrInterpreter::RunSegmentFrom(int segIdx, int& pc, int pcLimit) {
    const std::vector<IrOp>& ops = segments_[segIdx];
    const int n = static_cast<int>(ops.size());
    if (opSlotsDirty_ || opSlots_.size() != segments_.size() ||
        opSlots_[static_cast<size_t>(segIdx)].size() != ops.size()) {
        ResetOpSlotCache();
    }
    std::vector<OpSlotCache>& segCache = opSlots_[static_cast<size_t>(segIdx)];
    constexpr std::uint64_t kMaxSegmentSteps = 5000000ULL;
    std::uint64_t steps = 0;
    for (; pc >= 0 && pc < n && pc < pcLimit; pc++) {
        const IrOp& a = ops[pc];
        OpSlotCache& oc = segCache[static_cast<size_t>(pc)];
        if (++steps > kMaxSegmentSteps) {
            Fault(a.op, "单周期指令执行步数超过上限（疑似死循环），本段停止执行");
            pc = n;
            return;
        }

        // 断点检查：命中 = 停在该 Op 执行前；恢复豁免 = 跨过上次暂停的 Op
        if (segIdx == resumeSkip_.first && pc == resumeSkip_.second) {
            resumeSkip_ = {-1, -1};
        } else if (!breakpoints_.empty() && HasBreakpoint(segIdx, pc)) {
            paused_ = true;
            // 记下"从哪里续跑"：Continue/单步之后由下一拍消费掉，豁免这一条 Op 一次。
            // 记在命中点而不是各条入口路径上，是因为任务调度（RunActivation）与
            // 整段（RunUntilPause）两条入口都会经过这里，位置只有一处是真的。
            resumeSkip_ = {segIdx, pc};
            return;  // pc 停在断点 Op 上（curPc_ 为引用）
        }

        switch (a.op) {
        case OP_SET_BIT:      FastSetVar(oc.s1, a.name1, 1); break;              // INT_SET_BIT
        case OP_CLEAR_BIT:    FastSetVar(oc.s1, a.name1, 0); break;              // INT_CLEAR_BIT
        case OP_COPY_BIT_TO_BIT:
            FastSetVar(oc.s1, a.name1, FastGetVar(oc.s2, a.name2) != 0 ? 1 : 0);
            break;  // INT_COPY_BIT_TO_BIT
        case OP_SET_VAR_TO_LITERAL:    FastSetVar(oc.s1, a.name1, a.literal.AsInt()); break;
        case OP_SET_VAR_TO_VARIABLE: {
            // 整槽拷贝（R1 零分配热路径）：优先复用 oc.s2 / oc.s1 槽缓存，仅在存在别名或
            // 直接地址时回退 ForceSlot + 哈希查找，消除每次执行的 std::string 堆分配。
            if (oc.s2 == -2) {
                if (aliases_.find(a.name2) == aliases_.end() && DirectView(a.name2) == nullptr) {
                    const auto srcIt = slotIds_.find(a.name2);
                    if (srcIt != slotIds_.end()) oc.s2 = srcIt->second;
                } else {
                    oc.s2 = -1;
                }
            }
            const IrValue* srcVal = nullptr;
            if (oc.s2 >= 0 && static_cast<std::size_t>(oc.s2) < slotVals_.size()) {
                srcVal = &slotVals_[static_cast<std::size_t>(oc.s2)];
            } else if (oc.s2 == -1) {
                const std::string srcName = ForceSlot(a.name2, nullptr);
                const auto src = slotIds_.find(srcName);
                if (src != slotIds_.end())
                    srcVal = &slotVals_[static_cast<std::size_t>(src->second)];
            }
            if (srcVal != nullptr && srcVal->IsStr()) {
                SetStr(a.name1, srcVal->AsStr(), a.aux);
            } else if (srcVal != nullptr && srcVal->IsReal()) {
                // 必须先把源值**拷贝出来**再写目标：SlotOf/VarRef 首次见到 dstName 会扩容 slotVals_。
                const IrValue v = *srcVal;
                if (oc.s1 == -2) {
                    if (aliases_.find(a.name1) == aliases_.end() && DirectView(a.name1) == nullptr)
                        oc.s1 = SlotOf(a.name1);
                    else
                        oc.s1 = -1;
                }
                if (oc.s1 >= 0 && static_cast<std::size_t>(oc.s1) < slotVals_.size()) {
                    IrValue& slot = slotVals_[static_cast<std::size_t>(oc.s1)];
                    if (slot.Forced()) {
                        (void)ForcedBlocks(a.name1);
                        break;
                    }
                    slot = v;
                } else {
                    bool ro = false;
                    const std::string dstName = ForceSlot(a.name1, &ro);
                    if (ro) {
                        if (warn_) warn_("VAR_ACCESS '" + a.name1 + "' 声明为 READ_ONLY，写入被忽略");
                        break;
                    }
                    if (ForcedBlocks(dstName)) break;
                    VarRef(dstName, IrValue(0)) = v;
                }
            } else {
                FastSetVar(oc.s1, a.name1, FastGetVar(oc.s2, a.name2));
            }
        } break;
        // INT_INCREMENT / ADD / SUB / MUL: 统一经 uint64_t 无符号二补码回绕，消除有符号溢出 UB 并对齐 Native
        case OP_INCREMENT:
            FastSetVar(oc.s1, a.name1,
                       static_cast<long long>(
                           static_cast<std::uint64_t>(FastGetVar(oc.s1, a.name1)) + 1ULL));
            break;
        case OP_ADD:
            FastSetVar(oc.s1, a.name1,
                       static_cast<long long>(
                           static_cast<std::uint64_t>(FastGetVar(oc.s2, a.name2)) +
                           static_cast<std::uint64_t>(FastGetVar(oc.s3, a.name3))));
            break;
        case OP_SUB:
            FastSetVar(oc.s1, a.name1,
                       static_cast<long long>(
                           static_cast<std::uint64_t>(FastGetVar(oc.s2, a.name2)) -
                           static_cast<std::uint64_t>(FastGetVar(oc.s3, a.name3))));
            break;
        case OP_MUL:
            FastSetVar(oc.s1, a.name1,
                       static_cast<long long>(
                           static_cast<std::uint64_t>(FastGetVar(oc.s2, a.name2)) *
                           static_cast<std::uint64_t>(FastGetVar(oc.s3, a.name3))));
            break;
        case OP_DIV: {  // IEC DIV/MOD 与 C 一致：商向零截断、MOD 余数符号跟随被除数
                        // （matiec generate_c_st.cc:699 直接生成 C 的 '/' 与 '%'）。
                        // 讲清缘故：这是「基准」语义，换实现前先看 test/irvm_test.cpp
                        // 的 TestDivModSemantics。除零置 0。
            long long n = FastGetVar(oc.s2, a.name2);
            long long d = FastGetVar(oc.s3, a.name3);
            long long q = 0;
            if (d != 0) {
                if (n == std::numeric_limits<long long>::min() && d == -1)
                    q = std::numeric_limits<long long>::min();  // 真实商溢出，钳到最小值
                else
                    q = n / d;  // C++ 向零截断，与 matiec/C 生成结果一致
            }
            FastSetVar(oc.s1, a.name1, q);
        } break;

        case OP_EEPROM_BUSY_CHECK:  // simulate: 恒置真，防止程序使用 EEPROM
            SetBit(a.name1, true);
            break;

        case OP_SET_VARIABLE_BIT:    // get |= 1<<bit
            WriteVarBit(a.name1, a.literal.AsInt() & kShiftMask, true);
            break;
        case OP_CLEAR_VARIABLE_BIT:  // get &= ~(1<<bit)
            WriteVarBit(a.name1, a.literal.AsInt() & kShiftMask, false);
            break;

        case OP_SHL: {  // 负数左移在 C++ 里是 UB，统一走无符号域再回补
            const int w = DeclaredWidth(a);
            const unsigned long long mask = WidthMask(w);
            // 移**前**按声明位宽收一次（否则上一次留下的高位会一起被带走），
            // 移**后**再收一次 —— 高位溢出必须在这一位宽内丢掉，这就是 IEC
            // "结果类型 = 操作数类型"的回绕点。缺省 w=64 时两次掩码都是恒等。
            const unsigned long long v = static_cast<unsigned long long>(FastGetVar(oc.s2, a.name2)) & mask;
            const long long n = FastGetVar(oc.s3, a.name3);
            unsigned long long r = 0;
            if (n <= 0) r = v;
            else if (n < w) r = (v << static_cast<unsigned int>(n)) & mask;
            FastSetVar(oc.s1, a.name1, static_cast<long long>(r));
        } break;
        case OP_SHR: {  // 逻辑右移（无符号域）；同 SHL 按声明位宽
            const int w = DeclaredWidth(a);
            const unsigned long long v = static_cast<unsigned long long>(FastGetVar(oc.s2, a.name2))
                                         & WidthMask(w);
            const long long n = FastGetVar(oc.s3, a.name3);
            unsigned long long r = 0;
            if (n <= 0) r = v;
            else if (n < w) r = v >> static_cast<unsigned int>(n);
            FastSetVar(oc.s1, a.name1, static_cast<long long>(r));
        } break;
        case OP_ROL: {  // 真旋转（原版为退化的 SHL）。旋转宽度取 literal：StCodegen
                        // 按第一实参的声明位宽下传（8/16/32/64），IEC 语义是在
                        // 操作数类型宽度内回绕；literal 缺省/非法（梯形图产物，或
                        // 宿主装载期没能从声明表解析出宽度）回到 64 位存储宽度。
            unsigned long long x = static_cast<unsigned long long>(FastGetVar(oc.s2, a.name2));
            const int w = DeclaredWidth(a);
            if (w >= 64) {
                const long long n = FastGetVar(oc.s3, a.name3) & kShiftMask;
                FastSetVar(oc.s1, a.name1, static_cast<long long>((x << n) | (x >> ((64 - n) & 63))));
            } else {
                const unsigned long long mask = WidthMask(w);
                const unsigned long long n =
                    static_cast<unsigned long long>(FastGetVar(oc.s3, a.name3)) % static_cast<unsigned long long>(w);
                x &= mask;
                FastSetVar(oc.s1, a.name1, static_cast<long long>(((x << n) | (x >> (w - n))) & mask));
            }
        } break;
        case OP_ROR: {  // 真旋转（原版右移后丢低位）。宽度口径同 OP_ROL。
            unsigned long long x = static_cast<unsigned long long>(FastGetVar(oc.s2, a.name2));
            const int w = DeclaredWidth(a);
            if (w >= 64) {
                const long long n = FastGetVar(oc.s3, a.name3) & kShiftMask;
                FastSetVar(oc.s1, a.name1, static_cast<long long>((x >> n) | (x << ((64 - n) & 63))));
            } else {
                const unsigned long long mask = WidthMask(w);
                const unsigned long long n =
                    static_cast<unsigned long long>(FastGetVar(oc.s3, a.name3)) % static_cast<unsigned long long>(w);
                x &= mask;
                FastSetVar(oc.s1, a.name1, static_cast<long long>(((x >> n) | (x << (w - n))) & mask));
            }
        } break;

        case OP_AND: FastSetVar(oc.s1, a.name1, FastGetVar(oc.s2, a.name2) & FastGetVar(oc.s3, a.name3)); break;
        case OP_OR:  FastSetVar(oc.s1, a.name1, FastGetVar(oc.s2, a.name2) | FastGetVar(oc.s3, a.name3)); break;
        case OP_XOR: FastSetVar(oc.s1, a.name1, FastGetVar(oc.s2, a.name2) ^ FastGetVar(oc.s3, a.name3)); break;
        case OP_NOT: FastSetVar(oc.s1, a.name1, FastGetVar(oc.s2, a.name2) == 0 ? 1 : 0); break;  // 逻辑非 !x（0/1）
        case ladderapp::ir::OP_BIT_NOT: {  // 按位取反（位串语义），在声明位宽内
            const int w = DeclaredWidth(a);
            const unsigned long long m = WidthMask(w);
            FastSetVar(oc.s1, a.name1, static_cast<long long>(~FastGetVar(oc.s2, a.name2) & m));
        } break;
        case OP_MOD: {  // IEC MOD：余数符号跟随被除数，等价 n - (n/d)*d（d 向零截断）；
                        // 除零置 0 防崩溃。
            long long n = FastGetVar(oc.s2, a.name2);
            long long d = FastGetVar(oc.s3, a.name3);
            long long r = 0;
            if (d != 0 && !(n == std::numeric_limits<long long>::min() && d == -1))
                r = n % d;
            FastSetVar(oc.s1, a.name1, r);
        } break;
        case OP_NEG:
            FastSetVar(oc.s1, a.name1,
                       static_cast<long long>(
                           0ULL - static_cast<std::uint64_t>(FastGetVar(oc.s2, a.name2))));
            break;  // IEC NEG：算术取负（无符号二补码回绕对齐 Native）

        // ---- 浮点变体：只读写浮点槽；类型分派在 codegen 期按声明类型完成 ----
        case OP_SET_VAR_TO_REAL: FastSetReal(oc.s1, a.name1, a.literal.AsReal()); break;
        case OP_FADD:
            FastSetReal(oc.s1, a.name1,
                        FastGetReal(oc.s2, a.name2) + FastGetReal(oc.s3, a.name3));
            break;
        case OP_FSUB:
            FastSetReal(oc.s1, a.name1,
                        FastGetReal(oc.s2, a.name2) - FastGetReal(oc.s3, a.name3));
            break;
        case OP_FMUL:
            FastSetReal(oc.s1, a.name1,
                        FastGetReal(oc.s2, a.name2) * FastGetReal(oc.s3, a.name3));
            break;
        case OP_FDIV: {  // 除零按 IEEE 得 inf/NaN（整数版是置 0 的既定规格），但必须报出来
            double d = FastGetReal(oc.s3, a.name3);
            if (d == 0.0) WarnOnce(a.op, "REAL 除法除零，结果为 inf/NaN");
            FastSetReal(oc.s1, a.name1, FastGetReal(oc.s2, a.name2) / d);
        } break;
        case OP_FMOD: {
            double d = FastGetReal(oc.s3, a.name3);
            if (d == 0.0) WarnOnce(a.op, "REAL 取模除零，结果为 NaN");
            // std::fmod 商向零截断、余数符号跟随被除数 —— 与整数 OP_MOD 同规格
            FastSetReal(oc.s1, a.name1, std::fmod(FastGetReal(oc.s2, a.name2), d));
        } break;
        case OP_FNEG: FastSetReal(oc.s1, a.name1, 0.0 - FastGetReal(oc.s2, a.name2)); break;
        case OP_FVAR_TO_VAR: FastSetReal(oc.s1, a.name1, FastGetReal(oc.s2, a.name2)); break;
        case OP_FABS: FastSetReal(oc.s1, a.name1, std::fabs(FastGetReal(oc.s2, a.name2))); break;
        case OP_FSQRT: {
            double v = FastGetReal(oc.s2, a.name2);
            if (v < 0.0) WarnOnce(a.op, "对负 REAL 开方，结果为 NaN");
            FastSetReal(oc.s1, a.name1, std::sqrt(v));
        } break;
        case OP_ITOR: FastSetReal(oc.s1, a.name1, static_cast<double>(FastGetVar(oc.s2, a.name2))); break;
        case OP_RTOI:
            FastSetVar(oc.s1, a.name1, SafeDoubleToI64(std::trunc(FastGetReal(oc.s2, a.name2))));
            break;
        case OP_ROUNDF: {  // IEC ROUND：.5 远离零（std::nearbyint 是银行家舍入，不能用）
            double v = FastGetReal(oc.s2, a.name2);
            FastSetVar(oc.s1, a.name1,
                       SafeDoubleToI64(v >= 0 ? std::floor(v + 0.5) : std::ceil(v - 0.5)));
        } break;
        case OP_CEIL:
            FastSetVar(oc.s1, a.name1, SafeDoubleToI64(std::ceil(FastGetReal(oc.s2, a.name2))));
            break;
        case OP_FLOOR:
            FastSetVar(oc.s1, a.name1, SafeDoubleToI64(std::floor(FastGetReal(oc.s2, a.name2))));
            break;
        // IEC 算术函数（实型）。定义域外（LN 负数、ASIN/ACOS 越界等）按 IEEE
        // 得 NaN 并各报一次，不静默给个像样但错的数。
        case OP_FSIN:  SetReal(a.name1, std::sin(GetReal(a.name2))); break;
        case OP_FCOS:  SetReal(a.name1, std::cos(GetReal(a.name2))); break;
        case OP_FTAN:  SetReal(a.name1, std::tan(GetReal(a.name2))); break;
        case OP_FASIN: SetReal(a.name1, std::asin(GetReal(a.name2))); break;
        case OP_FACOS: SetReal(a.name1, std::acos(GetReal(a.name2))); break;
        case OP_FATAN: SetReal(a.name1, std::atan(GetReal(a.name2))); break;
        case OP_FEXP:  SetReal(a.name1, std::exp(GetReal(a.name2))); break;
        case OP_FLN:
            if (GetReal(a.name2) <= 0.0) WarnOnce(a.op, "LN 的定义域为正值，收到非正数（结果为 NaN）");
            SetReal(a.name1, std::log(GetReal(a.name2)));
            break;
        case OP_FLOG:
            if (GetReal(a.name2) <= 0.0) WarnOnce(a.op, "LOG 的定义域为正值，收到非正数（结果为 NaN）");
            SetReal(a.name1, std::log10(GetReal(a.name2)));
            break;
        case OP_FPOW: {
            double base = GetReal(a.name2), ex = GetReal(a.name3);
            if (base == 0.0 && ex < 0.0) WarnOnce(a.op, "0 的负指数幂（结果为 inf）");
            SetReal(a.name1, std::pow(base, ex));
        } break;

        case OP_COPY_BIT_TO_VAR_BIT: {  // 位(name2) -> var(name1).bit(literal)
            const long long bit = a.literal.AsInt() & kShiftMask;
            WriteVarBit(a.name1, bit, Bit(a.name2));
        } break;
        case OP_COPY_VAR_BIT_TO_BIT: {  // var(name2).bit(literal) -> 位(name1)
            const long long bit = a.literal.AsInt() & kShiftMask;
            SetBit(a.name1, ReadVarBit(a.name2, bit));
        } break;

        // ---- IF 组（非递归显式扫描，语义对齐 IfConditionTrue/False）----
        case OP_PTR_OF: {  // &x / ADR(x) / REF(x)：指针值 = 槽编号 + 1（0 留给 NULL）
            // ADR 必须指向别名解析后的**最终存储**：过去对别名名直接建新槽，p^ 的
            // 读写落在无人引用的幽灵槽上，与按别名直接读写（GetVar/SetVar 会跳到
            // 目标）成了两个世界。别名链与 ForceSlot 同口径逐跳解析。
            std::string target = a.name2;
            for (int hop = 0; hop < 8; ++hop) {
                const std::string nxt = ForceSlot(target, nullptr);
                if (nxt == target) break;
                target = nxt;
            }
            if (DirectView(target) != nullptr) {
                // 直接寻址/AT 定位名没有槽（值住在 I/O 镜像里），槽号指针模型
                // 指不到它——点名停止，而不是交出一个读写全落空的指针。
                Fault(a.op, "ADR/REF 不支持直接寻址或 AT 定位的变量 '" + a.name2 +
                                "'（其值在 I/O 镜像中，指针无法引用）");
                return;
            }
            SetVar(a.name1, SlotOf(target) + 1);
        } break;
        case OP_DEREF_LOAD: {  // y := p^
            const long long slot = GetVar(a.name2) - 1;
            if (slot < 0 || static_cast<size_t>(slot) >= slotNames_.size()) {
                Fault(a.op, "解引用空指针或悬垂指针（值为 0/越界），本段停止执行");
                return;
            }
            bool ro = false;
            const std::string dstName = ForceSlot(a.name1, &ro);
            if (ro) {
                if (warn_) warn_("VAR_ACCESS '" + a.name1 + "' 声明为 READ_ONLY，写入被忽略");
                break;
            }
            if (ForcedBlocks(dstName)) break;
            {
                // 先取值再写目标：两侧都可能首次建槽，分两步求值避免依赖
                // 赋值运算符的操作数求值顺序。
                const IrValue v = VarRef(slotNames_[static_cast<size_t>(slot)], IrValue(0));
                VarRef(dstName, IrValue(0)) = v;
            }
        } break;
        case OP_DEREF_STORE: {  // p^ := v（整槽拷贝，保持 kind）
            const long long slot = GetVar(a.name1) - 1;
            if (slot < 0 || static_cast<size_t>(slot) >= slotNames_.size()) {
                Fault(a.op, "写入空指针或悬垂指针（值为 0/越界），本段停止执行");
                return;
            }
            // p^ := v 写穿到被指变量：那边若被强制，这次写同样要吞掉
            if (ForcedBlocks(slotNames_[static_cast<size_t>(slot)])) break;
            {
                const std::string srcName = ForceSlot(a.name2, nullptr);
                const IrValue v = VarRef(srcName, IrValue(0));
                VarRef(slotNames_[static_cast<size_t>(slot)], IrValue(0)) = v;
            }
        } break;
        case ladderapp::ir::OP_TRAP_RANGE: {  // 子界变量的运行期越界陷阱
            const long long v = GetVar(a.name1);
            const long long lo = a.literal.AsInt(), hi = a.aux;
            if (v < lo || v > hi) {
                Fault(a.op, "子界变量 '" + a.name2 + "' 只允许 " + std::to_string(lo) +
                                   ".." + std::to_string(hi) + "，收到 " +
                                   std::to_string(v) + "，停止执行本段");
                return;
            }
        } break;
        case ladderapp::ir::OP_TRAP_ENUM:
            // 枚举转换展开式的"全部不命中"分支：消息文本由 stengine 写进 name1
            // （见 IrModel.hpp 的 OP_TRAP_ENUM 注释），这里只负责停段——与子界越界
            // 同口径，坏值不落进变量
            Fault(a.op, a.name1);
            return;

        // ---- 字符串 Op ----
        // 单位由 aux 的宽标记决定：窄串（STRING/CHAR）按字节，宽串（WSTRING/WCHAR）
        // 按码点。截断/切片按码点时永远不切进多字节序列中间。
        case OP_SET_VAR_TO_STR:  // 字面量赋值：按声明容量截断（IEC 允许且不报错）
            SetStr(a.name1, a.literal.AsStr(), a.aux);
            break;
        case OP_STR_ASSIGN:
            SetStr(a.name1, GetStr(a.name2), a.aux);
            break;
        case OP_STR_LEN:
            SetVar(a.name1, ladderapp::ir::StrAuxWide(a.aux)
                                ? static_cast<long long>(Utf8Len(GetStr(a.name2)))
                                : static_cast<long long>(GetStr(a.name2).size()));
            break;
        case OP_STR_CAT:
            SetStr(a.name1, GetStr(a.name2) + GetStr(a.name3), a.aux);
            break;
        case OP_STR_LEFT: {  // 取前 n 个字符；n 越界按可用长度收
            const std::string s = GetStr(a.name2);
            const long long n = GetVar(a.name3);
            const bool wide = ladderapp::ir::StrAuxWide(a.aux);
            const size_t total = wide ? Utf8Len(s) : s.size();
            if (n <= 0) SetStr(a.name1, std::string(), a.aux);
            else if (wide)
                SetStr(a.name1, Utf8TakeFirst(s, static_cast<size_t>(
                          n > static_cast<long long>(total) ? total : n)), a.aux);
            else
                SetStr(a.name1, s.substr(0, static_cast<size_t>(
                          n > static_cast<long long>(total) ? total : n)), a.aux);
        } break;
        case OP_STR_RIGHT: {  // 取后 n 个字符
            const std::string s = GetStr(a.name2);
            const long long n = GetVar(a.name3);
            const bool wide = ladderapp::ir::StrAuxWide(a.aux);
            const size_t total = wide ? Utf8Len(s) : s.size();
            if (n <= 0) SetStr(a.name1, std::string(), a.aux);
            else if (wide)
                SetStr(a.name1, Utf8TakeLast(s, static_cast<size_t>(
                          n > static_cast<long long>(total) ? total : n)), a.aux);
            else {
                const size_t take = static_cast<size_t>(
                    n > static_cast<long long>(total) ? total : n);
                SetStr(a.name1, s.substr(s.size() - take), a.aux);
            }
        } break;
        case OP_STR_FIND: {  // 1 基位置；未找到为 0（IEC 约定）
            const std::string hay = GetStr(a.name2), needle = GetStr(a.name3);
            const size_t at = needle.empty() ? std::string::npos : hay.find(needle);
            const long long pos =
                at == std::string::npos
                    ? 0
                    : (ladderapp::ir::StrAuxWide(a.aux)
                           ? static_cast<long long>(Utf8CpIndex(hay, at)) + 1
                           : static_cast<long long>(at) + 1);
            SetVar(a.name1, pos);
        } break;
        case OP_STR_TO_WSTR:  // STRING(Latin-1 字节) -> WSTRING(UTF-8)
            SetStr(a.name1, Latin1ToUtf8(GetStr(a.name2)), a.aux);
            break;
        case OP_TIME_FORMAT: {  // TIME_TO_STRING / DATE_TO_STRING / TOD_TO_STRING / DT_TO_STRING
            // aux 带的是种类（0..3），容量留给最终赋值点 —— 与其它字符串算子同口径
            const std::string txt =
                ladderapp::FormatTimeBody(KindOfAux(a.aux), GetVar(a.name2));
            SetStr(a.name1, txt, 0);
        } break;
        case OP_STR_TO_TIME: {  // STRING_TO_TIME / _DATE / _TOD / _DT
            long long v = 0;
            std::string perr;
            if (!ladderapp::ParseTimeText(KindOfAux(a.aux), GetStr(a.name2), &v, &perr)) {
                WarnOnce(a.op, "STRING_TO_日期时间：'" + GetStr(a.name2) +
                                   "' 不是合法的日期时间文本（" + perr + "），结果取 0");
                SetVar(a.name1, 0);
            } else {
                SetVar(a.name1, v);
            }
        } break;
        case OP_WSTR_TO_STR: {  // WSTRING(UTF-8) -> STRING(Latin-1)，超 0xFF 的码点无法表示
            bool lossy = false;
            const std::string out = Utf8ToLatin1(GetStr(a.name2), &lossy);
            if (lossy)
                WarnOnce(a.op, "WSTRING_TO_STRING：含有 >U+00FF 的码点，单字节字符串"
                               "无法表示，已用 '?' 代替");
            SetStr(a.name1, out, a.aux);
        } break;
        case OP_STR_TO_INT: {  // STRING_TO_<整数/位串>：非整数文本按运行期故障报一次并取 0
            const std::string src = GetStr(a.name2);
            IrValue v;
            if (!ParseIecNum(src, false, &v)) {
                WarnOnce(a.op, "STRING_TO_整数：'" + src + "' 不是合法整数字面量，结果取 0");
                SetVar(a.name1, 0);
            } else {
                SetVar(a.name1, v.AsInt());
            }
        } break;
        case OP_STR_TO_REAL: {
            const std::string src = GetStr(a.name2);
            IrValue v;
            if (!ParseIecNum(src, true, &v)) {
                WarnOnce(a.op, "STRING_TO_REAL：'" + src + "' 不是合法数值文本，结果取 0");
                SetReal(a.name1, 0.0);
            } else {
                SetReal(a.name1, v.AsReal());
            }
        } break;
        case OP_STR_FROM_INT:
            SetStr(a.name1, std::to_string(GetVar(a.name2)), a.aux);
            break;
        case OP_STR_FROM_REAL:
            SetStr(a.name1, ShortestReal(GetReal(a.name2)), a.aux);
            break;
        case OP_IF_STR_EQUALS:
            if (GetStr(a.name1) == GetStr(a.name2)) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        case OP_IF_STR_LESS:
            if (GetStr(a.name1) < GetStr(a.name2)) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;

        case OP_IF_BIT_SET:
            if (FastGetVar(oc.s1, a.name1) != 0) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        case OP_IF_BIT_CLEAR:
            if (FastGetVar(oc.s1, a.name1) == 0) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        case OP_IF_VAR_LES_LITERAL:
            if (FastGetVar(oc.s1, a.name1) < a.literal.AsInt()) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        case OP_IF_VAR_EQUALS_VARIABLE:
            if (FastGetVar(oc.s1, a.name1) == FastGetVar(oc.s2, a.name2)) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        case OP_IF_VAR_GRT_VARIABLE:
            if (FastGetVar(oc.s1, a.name1) > FastGetVar(oc.s2, a.name2)) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        // 浮点比较（与整数版同属 IF 组，ELSE/END_IF 配对逻辑复用）；相等按 IEEE
        // 精确比较，不引入 epsilon —— 那是调用方选容差的责任。
        case OP_IF_FVAR_LES_LITERAL:
            if (FastGetReal(oc.s1, a.name1) < a.literal.AsReal()) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        case OP_IF_FVAR_EQUALS_VARIABLE:
            if (FastGetReal(oc.s1, a.name1) == FastGetReal(oc.s2, a.name2)) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        case OP_IF_FVAR_GRT_VARIABLE:
            if (FastGetReal(oc.s1, a.name1) > FastGetReal(oc.s2, a.name2)) IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        case OP_IF_BIT_SET_IN_VAR:
            if (ReadVarBit(a.name1, a.literal.AsInt() & kShiftMask))
                IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;
        case OP_IF_BIT_CLEAR_IN_VAR:
            if (!ReadVarBit(a.name1, a.literal.AsInt() & kShiftMask))
                IfTrue(pc); else IfFalseFast(ops, pc, n, oc.jumpTarget);
            break;

        case OP_ELSE:
            // 到达 ELSE = 真分支执行完（IF 真进体时 ifDepth_++）。
            // 裸 ELSE（无对应 IF 体）对齐原版顶层行为：结束本段。
            if (ifDepth_ <= 0) return;
            if (oc.jumpTarget >= 0) {
                if (oc.jumpTarget >= n) { pc = n; return; }
                pc = oc.jumpTarget;
                ifDepth_--;
            } else {
                // 兜底：若跳转表未覆盖则回退线性扫描
                int nesting = 1;
                int j = pc;
                for (;; j++) {
                    if (j >= n) { pc = n; return; }  // simulate: oops() -> 停段尾
                    int op = ops[j].op;
                    if (op == OP_END_IF) nesting--;
                    else if (IsIfGroup(op)) nesting++;
                    if (nesting == 0) break;
                }
                pc = j;
                ifDepth_--;  // 真体结束
            }
            break;

        case OP_END_IF:
            // 到达 END_IF = 真体或 else 体执行完（进入体时 ifDepth_++）。
            // 裸 END_IF 对齐原版顶层行为：结束本段。
            // （假分支扫描直接停在 END_IF 越过，不经本 case，无配对 --。）
            if (ifDepth_ <= 0) return;
            ifDepth_--;
            break;

        case OP_SIMULATE_NODE_STATE:
        case OP_SIMULATE_LEAF_STATE:
        case OP_COMMENT:
            break;  // 仿真节点/叶状态/注释：跳过

        // ---- 伺服：参数暂存（110）+ 动作（105-109）----
        case ladderapp::ir::OP_SERVO_PARAM:
            if (!a.name1.empty()) staging_[a.literal.AsInt()] = a.name1;
            break;
        case ladderapp::ir::OP_SERVO_MOVE:
        case ladderapp::ir::OP_SERVO_HOME:
        case ladderapp::ir::OP_SERVO_ENABLE:
        case ladderapp::ir::OP_SERVO_JOG:
        case ladderapp::ir::OP_SERVO_STOP:
            DoServoAction(a);
            break;

        // ---- MC 运动原语（260-264；FR-6/FR-7，只搬运不解释语义）----
        case ladderapp::ir::OP_MC_STAGE_I:
            DoMcStage(a, /*realStage=*/false);
            break;
        case ladderapp::ir::OP_MC_STAGE_R:
            DoMcStage(a, /*realStage=*/true);
            break;
        case ladderapp::ir::OP_MC_CMD:
            DoMcCommand(a);
            break;
        case ladderapp::ir::OP_MC_GET_I:
            DoMcGet(a, /*realGet=*/false);
            break;
        case ladderapp::ir::OP_MC_GET_R:
            DoMcGet(a, /*realGet=*/true);
            break;

        // ---- 跳转（literal=段内目标 0 基下标；不参与 IF 嵌套计数；
        //      for 循环的 pc++ 使 literal-1 落在目标 Op，与 simulate 一致）----
        case ladderapp::ir::OP_BCD_TO_BIN: {
            // 解码：低到高的半字节依次是十进制的个、十、百…；任何一个半字节 >9
            // 就不是合法 BCD —— 告警一次并给 0，不把脏位模式当数字继续算。
            // 只看 aux（位串侧位宽）给出的那几个半字节：WORD 变量存在 int64 槽里，
            // 高位的半字节不是这个 BCD 值的组成部分
            const long long v = GetVar(a.name2);
            const int digits = a.aux > 0 ? static_cast<int>(a.aux) / 4 : 16;
            bool bad = false;
            long long res = 0, factor = 1;
            unsigned long long u = static_cast<unsigned long long>(v);
            for (int i = 0; i < digits; ++i) {
                const unsigned long long nib = u & 0xFull;
                if (nib > 9) { bad = true; break; }
                res += static_cast<long long>(nib * factor);
                factor *= 10;
                u >>= 4;
            }
            if (bad) {
                WarnOnce(a.op, "BCD_TO_BIN: 值不是合法 BCD（存在大于 9 的半字节），按 0 处理");
                res = 0;
            }
            SetVar(a.name1, res);
            break;
        }
        case ladderapp::ir::OP_BIN_TO_BCD: {
            const long long v = GetVar(a.name2);
            if (v < 0) {
                WarnOnce(a.op, "BIN_TO_BCD: 负数没有 BCD 表示，按 0 处理");
                SetVar(a.name1, 0);
                break;
            }
            // 逐位取模、每 4 位拼装（参考的 __uint_to_bcd 同法）。放不下的最高位数字
            // 丢弃并告警一次 —— 静默回绕会让下一周期拿着被篡改的值继续算
            const int digits = a.aux > 0 ? static_cast<int>(a.aux) / 4 : 16;
            unsigned long long x = static_cast<unsigned long long>(v), res = 0;
            for (int i = 0; i < digits; ++i) {
                res |= (x % 10ULL) << (4 * i);
                x /= 10ULL;
            }
            if (x != 0)
                WarnOnce(a.op, "BIN_TO_BCD: 值的十进制位数超过该位宽的 BCD 容量，高位数字已丢弃");
            SetVar(a.name1, static_cast<long long>(res));
            break;
        }
        case ladderapp::ir::OP_TIME_NOW:
            SetVar(a.name1, TimeMs());
            break;

        // ---- 扩展库宿主能力：日期和时间 / 字符串 / 文件操作 ----
        case ladderapp::ir::OP_SYS_EPOCH_MS:
            SetVar(a.name1, EpochMsLocal());
            break;
        case ladderapp::ir::OP_SYS_SET_CLOCK:
            SetVar(a.name1, SetClockLocal(GetVar(a.name2)) ? 1 : 0);
            break;
        case ladderapp::ir::OP_STR_CASE:
            SetStr(a.name1,
                   StrCaseFold(GetStr(a.name2), ladderapp::ir::StrAuxWide(a.aux),
                               a.name3 != "L"),
                   a.aux);
            break;
        case ladderapp::ir::OP_STR_TRIM:
            SetStr(a.name1,
                   StrTrimSide(GetStr(a.name2), a.name3 == "L"), a.aux);
            break;
        case ladderapp::ir::OP_STR_BYTE_SUM: {
            const std::string s = GetStr(a.name2);
            long long sum = 0;
            for (const unsigned char c : s) sum += c;
            SetVar(a.name1, sum);
            break;
        }
        case ladderapp::ir::OP_STR_BYTE_LEN:
            SetVar(a.name1, static_cast<long long>(GetStr(a.name2).size()));
            break;
        case ladderapp::ir::OP_STR_ADD_DELIM:
            SetStr(a.name1, FormatDelims(GetReal(a.name2), a.name3 == "L"), a.aux);
            break;
        case ladderapp::ir::OP_STR_SUB_DELIM: {
            std::string s = GetStr(a.name2);
            s.erase(std::remove_if(s.begin(), s.end(),
                                   [](char c) { return c == ',' || c == ' ' || c == '_'; }),
                    s.end());
            IrValue v;
            if (ParseIecNum(s, true, &v)) SetReal(a.name1, v.AsReal());
            else {
                WarnOnce(a.op, "SubDelimiter: 无法解析的数字文本，按 0 处理");
                SetReal(a.name1, 0.0);
            }
            break;
        }
        case ladderapp::ir::OP_FILE_OPEN: {
            constexpr std::size_t kMaxOpenFiles = 64;
            if (fileTable_.size() >= kMaxOpenFiles) {
                WarnOnce(a.op, "FILE_OPEN: 已达最大并发打开句柄数上限（64）");
                SetVar(a.name1, 0);
                break;
            }
            const std::string mode = GetStr(a.name3);
            if (mode != "r" && mode != "w" && mode != "a") {
                WarnOnce(a.op, "FILE_OPEN: 模式必须是 'r'/'w'/'a'");
                SetVar(a.name1, 0);
                break;
            }
            std::string safePath, reason;
            if (!ResolveSafeFilePath(GetStr(a.name2), safePath, reason)) {
                WarnOnce(a.op, "FILE_OPEN: 路径被安全策略拒绝（" + reason + "）：" + GetStr(a.name2));
                SetVar(a.name1, 0);
                break;
            }
            bool dstReadOnly = false;
            const std::string dstSlot = ForceSlot(a.name1, &dstReadOnly);
            if (dstReadOnly) {
                WarnOnce(a.op, "FILE_OPEN: 目标句柄变量 '" + a.name1 + "' 为只读，拒绝打开文件");
                break;
            }
            if (ForcedBlocks(dstSlot)) {
                break;
            }
            FILE* f = std::fopen(safePath.c_str(),
                                 mode == "r" ? "rb" : (mode == "w" ? "wb" : "ab"));
            if (f == nullptr) {
                WarnOnce(a.op, "FILE_OPEN: 打开失败：" + safePath);
                SetVar(a.name1, 0);
                break;
            }
            SetVar(a.name1, fileNextHandle_);
            fileTable_[fileNextHandle_++] = f;
            break;
        }
        case ladderapp::ir::OP_FILE_CLOSE: {
            FILE* f = FileByHandle(a.name2);
            long long ok = 0;
            if (f != nullptr) {
                ok = std::fclose(f) == 0 ? 1 : 0;
                fileTable_.erase(GetVar(a.name2));
            } else {
                WarnOnce(a.op, "FILE_CLOSE: 无效句柄");
            }
            SetVar(a.name1, ok);
            break;
        }
        case ladderapp::ir::OP_FILE_GETS: {
            FILE* f = FileByHandle(a.name2);
            std::string line;
            if (f != nullptr) ReadFileLine(f, &line);
            else WarnOnce(a.op, "FILE_GETS: 无效句柄");
            SetStr(a.name1, line, a.aux);
            break;
        }
        case ladderapp::ir::OP_FILE_EOF: {
            FILE* f = FileByHandle(a.name2);
            SetVar(a.name1, (f != nullptr && std::feof(f) != 0) ? 1 : 0);
            break;
        }
        case ladderapp::ir::OP_FILE_PUTS: {
            FILE* f = FileByHandle(a.name2);
            long long ok = 0;
            if (f != nullptr) {
                const std::string s = GetStr(a.name3);
                ok = std::fwrite(s.data(), 1, s.size(), f) == s.size() &&
                             std::fputc('\n', f) != EOF
                         ? 1
                         : 0;
            } else {
                WarnOnce(a.op, "FILE_PUTS: 无效句柄");
            }
            SetVar(a.name1, ok);
            break;
        }
        case ladderapp::ir::OP_FILE_SEEK: {
            FILE* f = FileByHandle(a.name2);
            SetVar(a.name1,
                   f != nullptr &&
                           std::fseek(f, static_cast<long>(GetVar(a.name3)), SEEK_SET) == 0
                       ? 1
                       : 0);
            break;
        }
        case ladderapp::ir::OP_FILE_TELL: {
            FILE* f = FileByHandle(a.name2);
            long long pos = -1;
            if (f != nullptr) {
                const long p = std::ftell(f);
                if (p >= 0) pos = p;
            }
            SetVar(a.name1, pos);
            break;
        }
        case ladderapp::ir::OP_FILE_COPY: {
            std::string srcPath, dstPath, reason;
            if (!ResolveSafeFilePath(GetStr(a.name2), srcPath, reason) ||
                !ResolveSafeFilePath(GetStr(a.name3), dstPath, reason)) {
                WarnOnce(a.op, "FILE_COPY: 路径被安全策略拒绝（" + reason + "）");
                SetVar(a.name1, 0);
                break;
            }
            std::error_code ec;
            const bool ok = std::filesystem::copy_file(
                srcPath, dstPath,
                std::filesystem::copy_options::overwrite_existing, ec);
            if (!ok) WarnOnce(a.op, "FILE_COPY: 复制失败：" + srcPath);
            SetVar(a.name1, ok ? 1 : 0);
            break;
        }
        case ladderapp::ir::OP_FILE_REMOVE: {
            std::string targetPath, reason;
            if (!ResolveSafeFilePath(GetStr(a.name2), targetPath, reason)) {
                WarnOnce(a.op, "FILE_REMOVE: 路径被安全策略拒绝（" + reason + "）");
                SetVar(a.name1, 0);
                break;
            }
            std::error_code ec;
            const bool ok = std::filesystem::remove(targetPath, ec);
            if (!ok) WarnOnce(a.op, "FILE_REMOVE: 删除失败：" + targetPath);
            SetVar(a.name1, ok ? 1 : 0);
            break;
        }
        case ladderapp::ir::OP_FILE_RENAME: {
            std::string srcPath, dstPath, reason;
            if (!ResolveSafeFilePath(GetStr(a.name2), srcPath, reason) ||
                !ResolveSafeFilePath(GetStr(a.name3), dstPath, reason)) {
                WarnOnce(a.op, "FILE_RENAME: 路径被安全策略拒绝（" + reason + "）");
                SetVar(a.name1, 0);
                break;
            }
            std::error_code ec;
            std::filesystem::rename(srcPath, dstPath, ec);
            if (ec) WarnOnce(a.op, "FILE_RENAME: 改名失败：" + srcPath);
            SetVar(a.name1, ec ? 0 : 1);
            break;
        }
        case ladderapp::ir::OP_DIR_CREATE: {
            std::string dirPath, reason;
            if (!ResolveSafeFilePath(GetStr(a.name2), dirPath, reason)) {
                WarnOnce(a.op, "DIR_CREATE: 路径被安全策略拒绝（" + reason + "）");
                SetVar(a.name1, 0);
                break;
            }
            std::error_code ec;
            const bool ok = std::filesystem::create_directory(dirPath, ec);
            if (!ok) WarnOnce(a.op, "DIR_CREATE: 创建失败：" + dirPath);
            SetVar(a.name1, ok ? 1 : 0);
            break;
        }
        case ladderapp::ir::OP_DIR_REMOVE: {
            std::string dirPath, reason;
            if (!ResolveSafeFilePath(GetStr(a.name2), dirPath, reason)) {
                WarnOnce(a.op, "DIR_REMOVE: 路径被安全策略拒绝（" + reason + "）");
                SetVar(a.name1, 0);
                break;
            }
            std::error_code ec;
            const bool ok = std::filesystem::remove(dirPath, ec);
            if (!ok) WarnOnce(a.op, "DIR_REMOVE: 删除失败（非空目录不会被删除）：" + dirPath);
            SetVar(a.name1, ok ? 1 : 0);
            break;
        }
        case ladderapp::ir::OP_FILE_FIND: {
            // 模式 = 目录 + 通配文件名（如 "C:/data/*.txt"）；匹配项换行连接，非递归。
            // Use linear-time wildcard matching instead of std::regex to avoid ReDoS and regex exceptions.
            namespace fs = std::filesystem;
            const std::string pat = GetStr(a.name2);
            std::string safePat, reason;
            if (!ResolveSafeFilePath(pat, safePat, reason)) {
                WarnOnce(a.op, "FILE_FIND: 路径被安全策略拒绝（" + reason + "）");
                SetStr(a.name1, std::string(), a.aux);
                break;
            }
            const fs::path p(safePat);
            const fs::path dir = p.has_parent_path() ? p.parent_path() : fs::path(".");
            const std::string mask = p.filename().string();
            auto wildcardMatch = [](const std::string& m, const std::string& s) -> bool {
                size_t mi = 0, si = 0, star = std::string::npos, match = 0;
                while (si < s.size()) {
                    if (mi < m.size() && (m[mi] == '?' || m[mi] == s[si])) {
                        ++mi; ++si;
                    } else if (mi < m.size() && m[mi] == '*') {
                        star = mi++;
                        match = si;
                    } else if (star != std::string::npos) {
                        mi = star + 1;
                        si = ++match;
                    } else {
                        return false;
                    }
                }
                while (mi < m.size() && m[mi] == '*') ++mi;
                return mi == m.size();
            };
            std::string list;
            std::error_code ec;
            if (fs::exists(dir, ec)) {
                for (const auto& ent : fs::directory_iterator(dir, ec)) {
                    const std::string fn = ent.path().filename().string();
                    if (wildcardMatch(mask, fn)) {
                        if (!list.empty()) list += '\n';
                        list += fn;
                    }
                }
            } else {
                WarnOnce(a.op, "FILE_FIND: 目录不存在：" + dir.string());
            }
            SetStr(a.name1, list, a.aux);
            break;
        }
        case ladderapp::ir::OP_FILE_WRITE_VAL: {
            FILE* f = FileByHandle(a.name2);
            long long ok = 0;
            const long long kind = ladderapp::ir::FileValKind(a.aux);
            if (f != nullptr) {
                if (kind == 0) ok = std::fprintf(f, "%lld ", GetVar(a.name3)) >= 0 ? 1 : 0;
                else if (kind == 1) ok = std::fprintf(f, "%.17g ", GetReal(a.name3)) >= 0 ? 1 : 0;
                else {
                    const std::string s = GetStr(a.name3);
                    ok = std::fwrite(s.data(), 1, s.size(), f) == s.size() ? 1 : 0;
                }
            } else {
                WarnOnce(a.op, "FILE_WRITE_VAL: 无效句柄");
            }
            SetVar(a.name1, ok);
            break;
        }
        case ladderapp::ir::OP_FILE_READ_VAL: {
            FILE* f = FileByHandle(a.name2);
            const long long kind = ladderapp::ir::FileValKind(a.aux);
            if (f == nullptr) {
                WarnOnce(a.op, "FILE_READ_VAL: 无效句柄");
                if (kind == 1) SetReal(a.name1, 0.0);
                else if (kind == 2) SetStr(a.name1, "", a.aux);
                else SetVar(a.name1, 0);
                break;
            }
            if (kind == 0) {
                long long v = 0;
                if (std::fscanf(f, "%lld", &v) != 1) v = 0;
                ProbeFileEof(f);
                SetVar(a.name1, v);
            } else if (kind == 1) {
                double d = 0.0;
                if (std::fscanf(f, "%lf", &d) != 1) d = 0.0;
                ProbeFileEof(f);
                SetReal(a.name1, d);
            } else {
                std::string line;
                ReadFileLine(f, &line);
                SetStr(a.name1, line, a.aux);
            }
            break;
        }

        case ladderapp::ir::OP_JMP: {
            const int tgt = static_cast<int>(a.literal.AsInt());
            if (tgt < 0 || tgt >= n) { ifDepth_ = 0; pc = n; return; }
            const int tgtDepth = segCache[static_cast<size_t>(tgt)].ifDepth;
            if (tgtDepth < ifDepth_) ifDepth_ = tgtDepth;
            pc = tgt - 1;
            break;
        }
        case ladderapp::ir::OP_JMP_IF_BIT_CLEAR:
            if (!Bit(a.name1)) {
                const int tgt = static_cast<int>(a.literal.AsInt());
                if (tgt < 0 || tgt >= n) { ifDepth_ = 0; pc = n; return; }
                const int tgtDepth = segCache[static_cast<size_t>(tgt)].ifDepth;
                if (tgtDepth < ifDepth_) ifDepth_ = tgtDepth;
                pc = tgt - 1;
            }
            break;
        case ladderapp::ir::OP_JMP_IF_BIT_SET:
            if (Bit(a.name1)) {
                const int tgt = static_cast<int>(a.literal.AsInt());
                if (tgt < 0 || tgt >= n) { ifDepth_ = 0; pc = n; return; }
                const int tgtDepth = segCache[static_cast<size_t>(tgt)].ifDepth;
                if (tgtDepth < ifDepth_) ifDepth_ = tgtDepth;
                pc = tgt - 1;
            }
            break;

        // ---- ST 结构体/数组元素访问（名字缓冲拼接，见 IrModel.hpp 注释）----
        case ladderapp::ir::OP_ELEM_BASE:
            elemName_ = a.name1;
            break;
        case ladderapp::ir::OP_ELEM_APPEND_STR:
            elemName_ += a.name1;
            break;
        case ladderapp::ir::OP_ELEM_APPEND_IDX: {
            // 维度边界检查：literal 打包 [lo,hi]（PackElemBounds）；越界视为
            // 运行期故障——告警并停止本段（对齐未知 Op 的容错路径，防止
            // GetVar 自动创建 "arr[7]" 这类游离槽位掩盖错误）。
            long long lo = 0, hi = 0;
            const long long idx = GetVar(a.name1);
            if (ladderapp::ir::UnpackElemBounds(a.literal.AsInt(), &lo, &hi) &&
                (idx < lo || idx > hi)) {
                Fault(a.op, "数组下标越界：" + a.name1 + "=" +
                                   std::to_string(idx) + " 不在 [" +
                                   std::to_string(lo) + ".." + std::to_string(hi) +
                                   "] 内（元素名 " + elemName_ + "[...]），停止执行本段");
                return;
            }
            elemName_ += "[" + std::to_string(idx) + "]";
            break;
        }
        case ladderapp::ir::OP_ELEM_VBASE: {
            // 指针基址：把缓冲里的指针槽名换成被指向变量的基名（stengine 的
            // p^[i] / p^.field / pp^^[i]）。首段 VBASE 带 name1（指针槽名，省掉
            // 前置 ELEM_BASE）；链式多级解引用的后续 VBASE 不带 name1，读当前缓冲
            // —— 那时的缓冲是上一层解析出的中间指针槽名。
            const std::string ptrSlot = a.name1.empty() ? elemName_ : a.name1;
            const long long slot = GetVar(ptrSlot) - 1;
            if (slot < 0 || static_cast<size_t>(slot) >= slotNames_.size()) {
                Fault(a.op, "解引用空指针或悬垂指针（" + ptrSlot +
                                " 的值为 0/越界），本段停止执行");
                return;
            }
            elemName_ = slotNames_[static_cast<size_t>(slot)];
            break;
        }
        case ladderapp::ir::OP_ELEM_LOAD: {
            // 元素访问 = 按名解析出的整槽拷贝：必须保持 kind，并解析别名与只读/强制检查
            bool ro = false;
            const std::string dstName = ForceSlot(a.name1, &ro);
            if (ro) {
                if (warn_) warn_("VAR_ACCESS '" + a.name1 + "' 声明为 READ_ONLY，写入被忽略");
                break;
            }
            if (ForcedBlocks(dstName)) break;
            const std::string srcName = ForceSlot(elemName_, nullptr);
            const IrValue v = VarRef(srcName, IrValue(0));
            VarRef(dstName, IrValue(0)) = v;
            break;
        }
        case ladderapp::ir::OP_ELEM_STORE: {
            // 目标元素名是 arr[i] 一类的展开名，解析别名与只读/强制检查
            bool ro = false;
            const std::string dstName = ForceSlot(elemName_, &ro);
            if (ro) {
                if (warn_) warn_("VAR_ACCESS '" + elemName_ + "' 声明为 READ_ONLY，写入被忽略");
                break;
            }
            if (ForcedBlocks(dstName)) break;
            const std::string srcName = ForceSlot(a.name1, nullptr);
            const IrValue v = VarRef(srcName, IrValue(0));
            VarRef(dstName, IrValue(0)) = v;
            break;
        }

        case ladderapp::ir::OP_ISQRT:
            SetVar(a.name1, ISqrt(GetVar(a.name2)));
            break;

        case ladderapp::ir::OP_ENO_PUSH:
            enoStack_.push_back(a.name1);
            break;
        case ladderapp::ir::OP_TASK_CTL: {
            // 任务服务：宿主没装回调就说明这个执行环境不驱动调度器（编辑器仿真是
            // 这种）—— 按故障处理并停段，不能静默当 no-op：那样"我停了慢任务"在
            // 仿真里看着生效，下载到现场才不生效，是最难查的一类不一致。
            const char* svc = a.aux == 0 ? "STOP" : a.aux == 1 ? "START" : "RESET";
            if (!taskCtl_) {
                Fault(a.op, "任务服务 " + a.name1 + "." + svc +
                                "() 没有可用的任务控制通道（当前执行环境不驱动调度器）");
                return;
            }
            if (!taskCtl_(a.name1, static_cast<int>(a.aux))) {
                Fault(a.op, "任务服务 " + a.name1 + "." + svc +
                                "() 失败：工程里没有这个名字的任务");
                return;
            }
            break;
        }
        case ladderapp::ir::OP_ENO_POP:
            // 判空是为了不让展开顺序把栈弹成负的（故障时整栈已清，见 Fault）
            if (!enoStack_.empty()) enoStack_.pop_back();
            break;

        // ---- 数据处理指令族（信捷指令对齐，Op 约定见 IrModel.hpp）----
        case ladderapp::ir::OP_SEXT: {  // 低 literal 位符号扩展
            const long long v = GetVar(a.name2), bits = a.literal.AsInt();
            if (bits <= 0) SetVar(a.name1, 0);
            else if (bits >= 64) SetVar(a.name1, v);
            else {
                const uint64_t mask = (1ULL << bits) - 1ULL;
                uint64_t u = static_cast<uint64_t>(v) & mask;
                if (u & (1ULL << (bits - 1))) u |= ~mask;
                SetVar(a.name1, static_cast<long long>(u));
            }
        } break;
        case ladderapp::ir::OP_ZEXT: {  // 低 literal 位之外的高位清零
            const long long v = GetVar(a.name2), bits = a.literal.AsInt();
            if (bits <= 0) SetVar(a.name1, 0);
            else if (bits >= 64) SetVar(a.name1, v);
            else SetVar(a.name1, v & ((1LL << bits) - 1));
        } break;
        case ladderapp::ir::OP_BITS_TO_REAL: {  // IEEE754 单精度位型 → REAL
            const unsigned int bits = static_cast<unsigned int>(GetVar(a.name2) & 0xFFFFFFFFLL);
            float f = 0;
            std::memcpy(&f, &bits, sizeof(f));
            SetReal(a.name1, f);
        } break;
        case ladderapp::ir::OP_REAL_TO_BITS: {  // REAL → IEEE754 单精度位型（整数承载）
            const float f = static_cast<float>(GetReal(a.name2));
            unsigned int bits = 0;
            std::memcpy(&bits, &f, sizeof(bits));
            SetVar(a.name1, static_cast<long long>(bits));
        } break;
        case ladderapp::ir::OP_BITS_TO_LREAL: {  // IEEE754 双精度位型 → LREAL
            const unsigned long long bits =
                static_cast<unsigned long long>(GetVar(a.name2));
            double d = 0;
            std::memcpy(&d, &bits, sizeof(d));
            SetReal(a.name1, d);
        } break;
        case ladderapp::ir::OP_LREAL_TO_BITS: {  // LREAL → IEEE754 双精度位型（整数承载）
            const double d = GetReal(a.name2);
            unsigned long long bits = 0;
            std::memcpy(&bits, &d, sizeof(bits));
            SetVar(a.name1, static_cast<long long>(bits));
        } break;
        case ladderapp::ir::OP_SWAP_BYTES: {  // 低 aux(2/4) 字节序反转：字 SWAP / 双字 DSWAP
            const unsigned long long v = static_cast<unsigned long long>(GetVar(a.name2));
            const int w = a.aux == 4 ? 4 : 2;
            unsigned long long r = 0;
            for (int b = 0; b < w; ++b)
                r |= ((v >> (8 * b)) & 0xFFULL) << (8 * (w - 1 - b));
            const unsigned long long mask = (1ULL << (8 * w)) - 1;
            SetVar(a.name1, static_cast<long long>((v & ~mask) | r));
        } break;
        case ladderapp::ir::OP_POPCNT:  // 置 1 位计数（信捷 SUM）
            SetVar(a.name1, static_cast<long long>(std::bitset<64>(
                                static_cast<unsigned long long>(GetVar(a.name2))).count()));
            break;
        case ladderapp::ir::OP_RAND: {
            // xorshift64* 单序列、固定种子：自测/仿真可确定性复现
            unsigned long long x = rng_;
            x ^= x >> 12;
            x ^= x << 25;
            x ^= x >> 27;
            rng_ = x;
            const long long m = a.literal.AsInt();
            SetVar(a.name1, m > 0 ? static_cast<long long>(
                                       (x * 0x2545F4914F6CDD1DULL) %
                                       static_cast<unsigned long long>(m))
                                  : 0);
        } break;
        case ladderapp::ir::OP_NUM_TO_HEX: {
            static const char* kHex = "0123456789ABCDEF";
            unsigned long long v = static_cast<unsigned long long>(GetVar(a.name2));
            char buf[16];
            int len = 0;
            do {
                buf[len++] = kHex[v & 0xF];
                v >>= 4;
            } while (v && len < 16);
            const long long digits = a.aux;  // 0 = 最短表示
            while (len < digits && len < 16) buf[len++] = '0';
            std::string s;
            while (len > 0) s += buf[--len];
            SetStr(a.name1, s, 0);
        } break;
        case ladderapp::ir::OP_HEX_TO_NUM: {
            std::string s = GetStr(a.name2);
            if (s.size() > 2 && s[0] == '0' && (s[1] == 'x' || s[1] == 'X'))
                s = s.substr(2);
            // 复用 IEC 文本解析（16# 前缀、_ 分隔符同口径）：无前缀时补上
            IrValue v;
            const bool ok = ParseIecNum(s.find('#') == std::string::npos ? "16#" + s : s,
                                        false, &v);
            if (!ok)
                WarnOnce(a.op, "非法十六进制文本 '" + GetStr(a.name2) + "'，结果取 0");
            SetVar(a.name1, ok ? v.AsInt() : 0);
        } break;
        case ladderapp::ir::OP_BIT_TEST:  // 信捷 BON：第 N 位测试 → 0/1
            SetVar(a.name1, (GetVar(a.name2) >> (GetVar(a.name3) & kShiftMask)) & 1);
            break;
        case ladderapp::ir::OP_REAL_IS_OK:  // 信捷 FloatCheck：1 = 有限值，0 = NaN/±Inf
            SetVar(a.name1, std::isfinite(GetReal(a.name2)) ? 1 : 0);
            break;

        // ---- 数组批量运算族（信捷"数组批量运算"组 + 传送族的块指令）----
        // 元素槽按 "基名[声明下标]" 文本键寻址；aux 打包 (目标下界, 源下界)，
        // literal = 元素个数。源槽不存在按 0 读（与普通变量读取同口径）。
        case ladderapp::ir::OP_ARY_ADD:
        case ladderapp::ir::OP_ARY_SUB:
        case ladderapp::ir::OP_ARY_MUL:
        case ladderapp::ir::OP_ARY_DIV:
        case ladderapp::ir::OP_ARY_MOD:
        case ladderapp::ir::OP_ARY_AND:
        case ladderapp::ir::OP_ARY_OR:
        case ladderapp::ir::OP_ARY_XOR: {
            long long dLo = 0, sLo = 0;
            ladderapp::ir::UnpackElemBounds(a.aux, &dLo, &sLo);
            const long long n = a.literal.AsInt();
            for (long long k = 0; k < n; ++k) {
                const std::string d = AryKey(a.name1, dLo, k);
                if (ForcedBlocks(d)) continue;
                const long long x = GetVar(AryKey(a.name2, sLo, k));
                const long long y = GetVar(AryKey(a.name3, sLo, k));
                long long r = 0;
                switch (a.op) {  // 除 0/模 0 与单值运算同口径：结果 0，不停段
                case ladderapp::ir::OP_ARY_ADD:
                    r = static_cast<long long>(static_cast<uint64_t>(x) + static_cast<uint64_t>(y));
                    break;
                case ladderapp::ir::OP_ARY_SUB:
                    r = static_cast<long long>(static_cast<uint64_t>(x) - static_cast<uint64_t>(y));
                    break;
                case ladderapp::ir::OP_ARY_MUL:
                    r = static_cast<long long>(static_cast<uint64_t>(x) * static_cast<uint64_t>(y));
                    break;
                case ladderapp::ir::OP_ARY_DIV:
                    if (y == 0) r = 0;
                    else if (x == std::numeric_limits<long long>::min() && y == -1) r = x;
                    else r = x / y;
                    break;
                case ladderapp::ir::OP_ARY_MOD:
                    if (y == 0 || (x == std::numeric_limits<long long>::min() && y == -1)) r = 0;
                    else r = x % y;
                    break;
                case ladderapp::ir::OP_ARY_AND: r = x & y; break;
                case ladderapp::ir::OP_ARY_OR: r = x | y; break;
                default: r = x ^ y; break;
                }
                SetVar(d, r);
            }
        } break;
        case ladderapp::ir::OP_ARY_MAX:
        case ladderapp::ir::OP_ARY_MIN:
        case ladderapp::ir::OP_ARY_SUM: {
            long long dLo = 0, sLo = 0;
            ladderapp::ir::UnpackElemBounds(a.aux, &dLo, &sLo);
            const long long n = a.literal.AsInt();
            long long acc = a.op == ladderapp::ir::OP_ARY_MAX
                                ? std::numeric_limits<long long>::min()
                            : a.op == ladderapp::ir::OP_ARY_MIN
                                ? std::numeric_limits<long long>::max()
                                : 0;
            for (long long k = 0; k < n; ++k) {
                const long long v = GetVar(AryKey(a.name2, sLo, k));
                if (a.op == ladderapp::ir::OP_ARY_MAX) acc = v > acc ? v : acc;
                else if (a.op == ladderapp::ir::OP_ARY_MIN) acc = v < acc ? v : acc;
                else acc = static_cast<long long>(static_cast<uint64_t>(acc) + static_cast<uint64_t>(v));
            }
            SetVar(a.name1, acc);
        } break;
        case ladderapp::ir::OP_ARY_AVE: {  // 实型均值
            long long dLo = 0, sLo = 0;
            ladderapp::ir::UnpackElemBounds(a.aux, &dLo, &sLo);
            const long long n = a.literal.AsInt();
            double sum = 0;
            for (long long k = 0; k < n; ++k)
                sum += static_cast<double>(GetVar(AryKey(a.name2, sLo, k)));
            SetReal(a.name1, n > 0 ? sum / static_cast<double>(n) : 0.0);
        } break;
        case ladderapp::ir::OP_ARY_SORT: {  // 原地升序（name1 既是源也是目标）
            long long dLo = 0, sLo = 0;
            ladderapp::ir::UnpackElemBounds(a.aux, &dLo, &sLo);
            const long long n = a.literal.AsInt();
            std::vector<long long> v;
            v.reserve(static_cast<size_t>(n > 0 ? n : 0));
            for (long long k = 0; k < n; ++k)
                v.push_back(GetVar(AryKey(a.name1, dLo, k)));
            std::sort(v.begin(), v.end());
            for (long long k = 0; k < n; ++k) {
                const std::string key = AryKey(a.name1, dLo, k);
                if (!ForcedBlocks(key)) SetVar(key, v[static_cast<size_t>(k)]);
            }
        } break;
        case ladderapp::ir::OP_ARY_SEARCH: {  // 返回声明下标（1 基数组即序号），未命中 0
            long long dLo = 0, sLo = 0;
            ladderapp::ir::UnpackElemBounds(a.aux, &dLo, &sLo);
            const long long n = a.literal.AsInt();
            const long long want = GetVar(a.name3);
            bool found = false;
            long long at = 0;
            for (long long k = 0; k < n && !found; ++k) {
                if (GetVar(AryKey(a.name2, sLo, k)) == want) {
                    at = sLo + k;
                    found = true;
                }
            }
            SetVar(a.name1, at);
        } break;
        case ladderapp::ir::OP_ARY_COPY: {  // 信捷 BMOV：整槽拷贝保持形态（REAL 数组不失真）
            long long dLo = 0, sLo = 0;
            ladderapp::ir::UnpackElemBounds(a.aux, &dLo, &sLo);
            const long long n = a.literal.AsInt();
            for (long long k = 0; k < n; ++k) {
                const std::string d = AryKey(a.name1, dLo, k);
                if (ForcedBlocks(d)) continue;
                const IrValue v = VarRef(AryKey(a.name2, sLo, k), IrValue(0));
                VarRef(d, IrValue(0)) = v;
            }
        } break;
        case ladderapp::ir::OP_ARY_FILL: {  // 信捷 FMOV：填充值形态随源槽（REAL 源填 REAL 数组）
            long long dLo = 0, sLo = 0;
            ladderapp::ir::UnpackElemBounds(a.aux, &dLo, &sLo);
            const long long n = a.literal.AsInt();
            const IrValue val = VarRef(a.name2, IrValue(0));
            for (long long k = 0; k < n; ++k) {
                const std::string d = AryKey(a.name1, dLo, k);
                if (ForcedBlocks(d)) continue;
                VarRef(d, IrValue(0)) = val;
            }
        } break;
        case ladderapp::ir::OP_XCH:  // 信捷 XCH：字交换（整数视图，直接寻址单元同口径）
            if (!ForcedBlocks(a.name1) && !ForcedBlocks(a.name2)) {
                const long long t = GetVar(a.name1);
                SetVar(a.name1, GetVar(a.name2));
                SetVar(a.name2, t);
            }
            break;
        case ladderapp::ir::OP_WTOB: {  // 第 k 个字拆两字节：D[2k] 低 / D[2k+1] 高（声明下标）
            long long dLo = 0, sLo = 0;
            ladderapp::ir::UnpackElemBounds(a.aux, &dLo, &sLo);
            const long long n = a.literal.AsInt();
            for (long long k = 0; k < n; ++k) {
                const long long w = GetVar(AryKey(a.name2, sLo, k));
                const std::string dl = AryKey(a.name1, dLo, 2 * k);
                const std::string dh = AryKey(a.name1, dLo, 2 * k + 1);
                if (!ForcedBlocks(dl)) SetVar(dl, w & 0xFF);
                if (!ForcedBlocks(dh)) SetVar(dh, (w >> 8) & 0xFF);
            }
        } break;
        case ladderapp::ir::OP_BTOW: {  // 两字节拼一个字：D[k] := S[2k] | S[2k+1]<<8
            long long dLo = 0, sLo = 0;
            ladderapp::ir::UnpackElemBounds(a.aux, &dLo, &sLo);
            const long long n = a.literal.AsInt();
            for (long long k = 0; k < n; ++k) {
                const std::string d = AryKey(a.name1, dLo, k);
                if (ForcedBlocks(d)) continue;
                SetVar(d, (GetVar(AryKey(a.name2, sLo, 2 * k)) & 0xFF) |
                              ((GetVar(AryKey(a.name2, sLo, 2 * k + 1)) & 0xFF) << 8));
            }
        } break;

        case OP_END_OF_PROGRAM:
            pc = n;
            return;

        case ladderapp::ir::OP_EXEC_ST:
            // 执行块（LD 的 EXEC）的描述 Op：只该活在上位机，宿主在**写入 pou.ir 之前**
            // 就得把它铺平（EditorWindow 的 ExpandLdExecSnippets，BuildPou 与
            // recompileLdIr 两条路共用）。走到这里说明那条展开没落到位 —— 必须单独点名，
            // 不能落进下面那句"未知 Op"：那样用户看到的是一条与真实原因无关的通用错，
            // 排查方向会被带到"元件没实现"上，而实际是"存盘 IR 里没铺平"。
            Fault(a.op, "执行块（EXEC）的描述 Op 没有展开就进了运行期：宿主存盘前的"
                        "展开没落到位，本段停止执行");
            return;

        default:  // simulate: oops()；运行时告警并停止本段（不崩溃）
            Fault(a.op, "未知 Op，停止执行本段");
            return;
        }
    }
}

// IF 条件成立：进入真体（对齐原 IfConditionTrue 的 pc++ 进体 + 递归执行——
// 非递归后由主循环 pc++ 直接进体，体结束的 ELSE/END_IF 边界由 ifDepth_ 判定）。
void IrInterpreter::IfTrue(int& pc) {
    (void)pc;  // 主循环 pc++ 自然越过 IF Op 进入真体
    ifDepth_++;
}

// IF 条件不成立：对齐原 IfConditionFalse——从 IF 自身开始前扫
//（IF 计入嵌套），停在同级 ELSE（进 else 体）或同级 END_IF（越过）。
// 差异保真：扫描停在裸 ELSE（nesting==0）时原版仍按 ops[pc]==ELSE 进体。
void IrInterpreter::IfFalseFast(const std::vector<IrOp>& ops, int& pc, int n, int jumpTarget) {
    if (jumpTarget >= 0) {
        pc = jumpTarget;
        if (jumpTarget < n && ops[static_cast<size_t>(jumpTarget)].op == OP_ELSE) ifDepth_++;
        return;
    }
    IfFalse(ops, pc, n);
}

void IrInterpreter::IfFalse(const std::vector<IrOp>& ops, int& pc, int n) {
    int nesting = 0;
    int j = pc;
    for (;; j++) {
        if (j >= n) { pc = n; return; }  // simulate: oops() -> 停段尾
        int op = ops[j].op;
        if (op == OP_END_IF) nesting--;
        else if (IsIfGroup(op)) nesting++;
        else if (op == OP_ELSE && nesting == 1) break;
        if (nesting == 0) break;
    }
    pc = j;  // 停在 ELSE（循环 pc++ 进 else 体）或 END_IF（循环 pc++ 越过）
    if (j < n && ops[j].op == OP_ELSE) ifDepth_++;  // 进 else 体（含裸 ELSE，对齐原版）
}

// 伺服动作：读取暂存槽位变量的当前值（缺省 0/abs=false），入队并清空暂存。
// 槽位语义见 intcode.cpp ELEM_SERVO_* 编译：
//   MOVE: 0=pos 1=speed 2=acc 3=dec 4=abs；JOG: 1=speed 2=acc 3=dec；
//   ENABLE: 5=enable；HOME/STOP: 无参数。literal=轴号。
void IrInterpreter::DoServoAction(const IrOp& a) {
    auto staged = [&](int slot) -> long long {
        auto it = staging_.find(slot);
        return it == staging_.end() ? 0 : GetVar(it->second);
    };
    ServoAction act;
    act.axis = static_cast<int>(a.literal.AsInt());
    switch (a.op) {
    case ladderapp::ir::OP_SERVO_MOVE:
        act.kind = ServoKind::Move;
        act.position = staged(ladderapp::ir::SP_POS);
        act.speed = staged(ladderapp::ir::SP_SPEED);
        act.acc = staged(ladderapp::ir::SP_ACC);
        act.dec = staged(ladderapp::ir::SP_DEC);
        act.absMove = staged(ladderapp::ir::SP_ABS) != 0;
        break;
    case ladderapp::ir::OP_SERVO_JOG:
        act.kind = ServoKind::Jog;
        act.speed = staged(ladderapp::ir::SP_SPEED);
        act.acc = staged(ladderapp::ir::SP_ACC);
        act.dec = staged(ladderapp::ir::SP_DEC);
        break;
    case ladderapp::ir::OP_SERVO_ENABLE:
        act.kind = ServoKind::Enable;
        act.enable = staged(ladderapp::ir::SP_ENABLE) != 0;
        break;
    case ladderapp::ir::OP_SERVO_HOME: act.kind = ServoKind::Home; break;
    case ladderapp::ir::OP_SERVO_STOP: act.kind = ServoKind::Stop; break;
    default: return;
    }
    actions_.push_back(act);
    staging_.clear();  // 动作产生后清空暂存
}

// ---- MC 运动原语 ----
void IrInterpreter::DoMcStage(const IrOp& a, bool realStage) {
    const long long slot = a.literal.AsInt();
    if (slot < 0) {
        WarnOnce(a.op, "MC 参数槽号为负（产码错误），忽略该暂存");
        return;
    }
    if (realStage)
        mcStR_[slot] = GetReal(a.name1);
    else
        mcStI_[slot] = GetVar(a.name1);
}

void IrInterpreter::DoMcCommand(const IrOp& a) {
    McCommand cmd;
    cmd.kind = static_cast<int>(a.literal.AsInt());
    // 稀疏槽号 → 稠密向量（越槽位补 0；codegen 契约下槽号是 kMcArg* 小整数）
    auto densify = [](const std::map<long long, long long>& m) {
        std::vector<long long> v;
        if (!m.empty()) v.assign(static_cast<size_t>(m.rbegin()->first) + 1, 0);
        for (const auto& kv : m)
            if (kv.first >= 0) v[static_cast<size_t>(kv.first)] = kv.second;
        return v;
    };
    auto densifyR = [](const std::map<long long, double>& m) {
        std::vector<double> v;
        if (!m.empty()) v.assign(static_cast<size_t>(m.rbegin()->first) + 1, 0.0);
        for (const auto& kv : m)
            if (kv.first >= 0) v[static_cast<size_t>(kv.first)] = kv.second;
        return v;
    };
    cmd.iargs = densify(mcStI_);
    cmd.rargs = densifyR(mcStR_);
    mcStI_.clear();
    mcStR_.clear();
    // 轴组位置向量：从 LREAL 数组槽整包读出，宿主不必回调解释器
    const long long vecN = a.aux;
    if (!a.name1.empty() && vecN > 0) {
        cmd.vectorBase = a.name1;
        cmd.vector.reserve(static_cast<size_t>(vecN));
        for (long long i = 0; i < vecN; ++i)
            cmd.vector.push_back(GetReal(a.name1 + "[" + std::to_string(i) + "]"));
    }
    cmd.resultI = a.name2;
    cmd.resultR = a.name3;

    if (!motionHost_.command) {
        ++mcDropped_;
        WarnOnce(ladderapp::ir::OP_MC_CMD,
                 "运动宿主未注册：MC 命令被丢弃（runtime/编辑器未接 motion 层时的安全降级）");
        return;
    }
    const McResult res = motionHost_.command(cmd);
    // 立即结果槽（SDO 读/票据/忙闲位）。约定：宿主接受边沿命令时 iv=票据(>0)；
    // 拒绝时 iv 填 0 且 errorCode 非 0，解释器把结果槽写成 -errorCode，
    // 于是 FB 体仅凭一个 DINT 返回值即可区分"票据/被拒及错误码"（FR-18 当周期
    // Error/ErrorID 且不下发）。错误码本身不另路解释——轴级错误码消费者是 GET_I。
    if (!cmd.resultI.empty()) {
        long long iv = res.iv;
        if (iv <= 0 && res.errorCode != 0)
            iv = -static_cast<long long>(res.errorCode);
        SetVar(cmd.resultI, iv);
    }
    if (!cmd.resultR.empty()) SetReal(cmd.resultR, res.rv);
    mcActions_.push_back(std::move(cmd));
}

void IrInterpreter::DoMcGet(const IrOp& a, bool realGet) {
    const int axis = static_cast<int>(GetVar(a.name2));
    // selector 两种来源：编译期常量编在 literal（ReadStatus 固定 selector）；
    // 运行期表达式（FB 的票据 selector 16384+ticket*8+field）经 name3 变量槽传入。
    const int selector = a.name3.empty() ? static_cast<int>(a.literal.AsInt())
                                         : static_cast<int>(GetVar(a.name3));
    if (realGet) {
        if (!motionHost_.getR) {
            WarnOnce(ladderapp::ir::OP_MC_GET_R,
                     "运动宿主未注册：__MC_GET_R 反馈按 0 返回");
            SetReal(a.name1, 0.0);
            return;
        }
        SetReal(a.name1, motionHost_.getR(axis, selector));
    } else {
        if (!motionHost_.getI) {
            WarnOnce(ladderapp::ir::OP_MC_GET_I,
                     "运动宿主未注册：__MC_GET_I 反馈按 0 返回");
            SetVar(a.name1, 0);
            return;
        }
        SetVar(a.name1, motionHost_.getI(axis, selector));
    }
}

std::vector<McCommand> IrInterpreter::TakeMcActions() {
    std::vector<McCommand> out = std::move(mcActions_);
    mcActions_.clear();
    return out;
}

void IrInterpreter::SetMotionHost(MotionHost host) {
    motionHost_ = std::move(host);
    mcStI_.clear();
    mcStR_.clear();
    mcActions_.clear();
}

void IrInterpreter::SetTaskControl(
    std::function<bool(const std::string&, int)> cb) {
    taskCtl_ = std::move(cb);
}

void IrInterpreter::Fault(int op, const std::string& msg) {
    WarnOnce(op, msg);
    // 故障要把"当次调用"沿栈整条标成失败：栈里是从最外层调用到当前被调体的
    // ENO 槽名（StLink 在每次展开的两端发 OP_ENO_PUSH/POP）。IEC 的 ENO 语义在
    // 这里就是"一处失败，整条链都失败"，所以整栈一起置 0，而不是只置最里层。
    // 调用点在 Fault 之后仍然 return 停止本段，与改动前一致。
    for (const auto& slot : enoStack_) SetVar(slot, 0);
    // 本段停了，push 过的条目不会再有对应的 pop：不清就会把脏上下文留给
    // 下一段/下一拍，那时某个正常跑完的调用会被上一次遗留的故障写坏。
    enoStack_.clear();
}

void IrInterpreter::RaiseFault(int opcode, const std::string& msg) {
    Fault(opcode, msg);
}

void IrInterpreter::ResetForNewProject() {
    CloseAllFiles();
    dirAliases_.clear();
    dirCache_.clear();
    aliases_.clear();
    aliasOrder_.clear();
    forced_.clear();
    forceWarned_.clear();
    staging_.clear();
    actions_.clear();
    mcActions_.clear();
    mcStI_.clear();
    mcStR_.clear();
    ResetSegmentControlState();

    // 仅保留 PERSISTENT 变量值，其余旧工程槽位一律清理，避免残留污染新工程。
    std::vector<std::pair<std::string, IrValue>> kept;
    for (std::size_t i = 0; i < slotNames_.size() && i < slotVals_.size(); ++i) {
        if (IsPersistent(slotNames_[i])) {
            IrValue v = slotVals_[i];
            v.flags = 0;
            kept.emplace_back(slotNames_[i], std::move(v));
        }
    }
    slotVals_.clear();
    slotNames_.clear();
    slotIds_.clear();
    for (auto& kv : kept) {
        const int idx = static_cast<int>(slotVals_.size());
        slotIds_[kv.first] = idx;
        slotNames_.push_back(kv.first);
        slotVals_.push_back(std::move(kv.second));
    }
    opSlotsDirty_ = true;
}

void IrInterpreter::ResetSegmentControlState() {
    // 只在"一次激活/一个周期开始"时复位：ifDepth_ 与 enoStack_ 的跨段保持是
    // 解释器和 irnative 共用同一份状态的既有约定（见 IrNativeRuntime.cpp 的
    // CbBridge 双向同步），段间复位要两侧一起改才不发散。这里先把**跨周期**
    // 那一路无界增长堵住：段被故障/LD 的 RET 提前截断时 ifDepth_ 每拍净残留，
    // 一不会回落、二迟早有符号溢出。
    ifDepth_ = 0;
    enoStack_.clear();
}

void IrInterpreter::WarnOnce(int op, const std::string& msg) {
    if (warnedOps_.count(op)) return;
    warnedOps_[op] = true;
    if (warn_) warn_("op=" + std::to_string(op) + ": " + msg);
}

void IrInterpreter::ClearWarnHistory() { warnedOps_.clear(); }

} // namespace rt
} // namespace ladderapp
