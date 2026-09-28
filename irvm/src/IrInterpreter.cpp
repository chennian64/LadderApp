// IR 解释器实现：逐 Op 语义移植 third_party/ladder/simulate.cpp 的
// Simulate::SimulateIntCode（L466 起）与 IfConditionTrue/IfConditionFalse。
// 与仿真器的差异（均为防崩溃/去 UI 化，注释注明）：
//   - simulate 的 _needRedraw/叶子状态等 UI 副作用全部省略；
//   - simulate DIV 除零报错停机 -> 这里按规格仅置 0（MOD 除零两侧均已置 0）；
//   - 移位/轮转两侧都显式 &63，且 NEG/SHL/SHR/ROL/ROR 语义已对齐；
//   - 已知残留差异：Op 27 (NOT) 两侧都是逻辑非（!x）。ST 已按声明类型分流——BOOL
//     走 27、BYTE/WORD/DWORD 由生成期展开为"XOR 宽度掩码"（StCodegen 的 Not 分支），
//     所以浮点/位串在 ST 侧不再有静默错；梯形图与 FBD 的操作数没有类型标注，
//     仍只能按逻辑非处理（工具箱文案已相应改为"逻辑取反（0/1）"）。
// IF 组(50-59) 原为递归（IfConditionTrue/False），此处改为非递归显式扫描 +
// ifDepth_ 计数：语义逐分支对齐原实现（见各分支注释），断点暂停/恢复可精确续跑。
#include "ladderapp/irvm/IrInterpreter.h"
#include <algorithm>

#include "ladderapp/common/TimeText.hpp"  // 日期时间族文本↔值（与词法层同一份）

#include <cerrno>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>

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

// 整数平方根（向下取整）：浮点估算 + 校正，保证精确且确定性。
long long ISqrt(long long v) {
    if (v <= 0) return 0;
    long long r = static_cast<long long>(std::sqrt(static_cast<double>(v)));
    while (r > 0 && r * r > v) --r;
    while ((r + 1) * (r + 1) <= v) ++r;
    return r;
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
        const long long v = std::strtoll(body.c_str(), &end, radix);
        if (end != body.c_str() + body.size()) return false;
        if (errno == ERANGE) return false;
        *out = IrValue(neg ? -v : v);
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
}  // namespace

void IrInterpreter::SetWarnSink(WarnSink sink) { warn_ = std::move(sink); }

void IrInterpreter::SetSegments(std::vector<std::vector<IrOp>> segments) {
    segments_ = std::move(segments);
}

void IrInterpreter::SetBreakpoints(std::vector<BpLoc> bps) {
    breakpoints_ = std::move(bps);
}

void IrInterpreter::ClearBreakpoints() { breakpoints_.clear(); }

void IrInterpreter::SetRetainVars(std::vector<std::string> names) {
    retains_.assign(std::make_move_iterator(names.begin()),
                    std::make_move_iterator(names.end()));
    std::sort(retains_.begin(), retains_.end());
    retains_.shrink_to_fit();
}

bool IrInterpreter::IsRetain(const std::string& name) const {
    return std::binary_search(retains_.begin(), retains_.end(), name);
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

bool IrInterpreter::KnownVar(const std::string& name) {
    if (auto a = aliases_.find(name); a != aliases_.end()) return KnownVar(a->second.target);
    if (vars_.count(name) > 0) return true;
    return DirectView(name) != nullptr;
}

std::map<std::string, long long> IrInterpreter::IntSnapshot() {
    std::map<std::string, long long> out;
    for (const auto& kv : vars_) out.emplace(kv.first, kv.second.AsInt());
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
    for (const auto& kv : vars_) out.emplace(kv.first, kv.second);
    for (const auto& kv : dirCache_)
        if (kv.second.ok) out[kv.first] = IrValue(GetVar(kv.first));
    for (const auto& kv : dirAliases_) out[kv.first] = IrValue(GetVar(kv.first));
    // VAR_ACCESS 的访问名也出行：值取自目标槽（REAL/STRING 要保住值形态），
    // 但目标已定位到映像时按整数形态给 —— 映像格本来就是整数视图
    for (const auto& alias : aliasOrder_) {
        auto a = aliases_.find(alias);
        if (a == aliases_.end()) continue;
        auto t = vars_.find(a->second.target);
        out[alias] = (t != vars_.end() && !IsDirectName(a->second.target))
                         ? t->second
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
        // （BOOL 定位变量的语义）。不能把负位号直接喂给移位——那是 UB，
        // x86 上读恒 0、写恒空操作。
        const int bit = d.bit < 0 ? 0 : d.bit;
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
        // 与 ReadDirect 同口径：裸 X 形态（bit = -1）按位 0 写入
        const int bit = d.bit < 0 ? 0 : d.bit;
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

long long IrInterpreter::GetVar(const std::string& name) {
    // 访问名先跳到目标槽：别名不另存一份值，否则两边会各自漂移
    if (auto a = aliases_.find(name); a != aliases_.end()) return GetVar(a->second.target);
    long long v = 0;
    if (ReadDirect(name, &v)) return v;
    auto it = vars_.find(name);
    if (it != vars_.end()) return it->second.AsInt();
    vars_.emplace(name, IrValue(0));  // 读即建 0：保持历史行为（监视表按快照出行）
    return 0;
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
    if (WriteDirect(name, v)) return;
    vars_[name] = IrValue(v);
}

void IrInterpreter::InitVar(const std::string& name, long long v) {
    // 装载期的初始化：RETAIN 变量若已有值则跳过，值就跨工程重载保留
    // （IEC RETAIN 语义）。运行期写入仍走 SetVar，不受此限制。
    if (IsDirectName(name)) { WriteDirect(name, v); return; }
    if (IsRetain(name) && vars_.count(name)) return;
    vars_[name] = IrValue(v);
}

double IrInterpreter::GetReal(const std::string& name) {
    if (auto a = aliases_.find(name); a != aliases_.end())
        return GetReal(a->second.target);
    auto it = vars_.find(name);
    if (it != vars_.end()) return it->second.AsReal();
    vars_.emplace(name, IrValue::FromReal(0.0));
    return 0.0;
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
    vars_[name] = IrValue::FromReal(v);
}

std::string IrInterpreter::GetStr(const std::string& name) {
    if (auto a = aliases_.find(name); a != aliases_.end())
        return GetStr(a->second.target);
    auto it = vars_.find(name);
    if (it == vars_.end()) {
        vars_.emplace(name, IrValue::FromStr(std::string()));
        return std::string();
    }
    return it->second.AsStr();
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
    // aux = 容量 | 宽标记（见 IrModel.hpp 的 PackStrAux）：窄串按字节截，宽串按码点截。
    // 按码点截时不会切进多字节序列中间 —— 这正是"用 UTF-8 承载 WSTRING"必须保证的。
    std::string s = v;
    const long long cap = ladderapp::ir::StrAuxCap(aux);
    if (cap > 0) {
        if (ladderapp::ir::StrAuxWide(aux)) s = Utf8TakeFirst(s, static_cast<size_t>(cap));
        else if (static_cast<long long>(s.size()) > cap) s.resize(static_cast<size_t>(cap));
    }
    vars_[name] = IrValue::FromStr(std::move(s));
}

bool IrInterpreter::Bit(const std::string& name) { return GetVar(name) != 0; }

// 走 SetVar 而不是直写 vars_：名字是直接地址时，位必须落在 I/O 映像的那一格上
void IrInterpreter::SetBit(const std::string& name, bool on) { SetVar(name, on ? 1 : 0); }

bool IrInterpreter::ReadVarBit(const std::string& name, long long bit) {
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
    if (DirectView(name) != nullptr) {
        // 与 WriteDirect 同一口径：按位写一格，不动兄弟位；定容后越界拒绝并计数
        const DirectAddr& d = *DirectView(name);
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
    const int id = static_cast<int>(slotNames_.size());
    slotNames_.push_back(name);
    slotIds_.emplace(name, id);
    GetVar(name);   // 顺带建槽，保证解引用写入时槽存在
    return id;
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
    elemName_.clear();
    curSeg_ = 0;
    curPc_ = 0;
    paused_ = false;
    resumeSkip_ = {-1, -1};
    // 过程映像的采样点：周期头一次性把板上输入灌进 %I 映像。整个周期里程序读到的
    // 都是这一份快照 —— 这正是过程映像存在的理由（否则同一周期内两次读同一个输入
    // 可能得到不同的值，程序行为就取决于指令排的先后）。
    RefreshInputs();
}

bool IrInterpreter::RunUntilPause() {
    if (paused_) resumeSkip_ = {curSeg_, curPc_};  // 跨过上次命中的断点 Op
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
    elemName_.clear();
    paused_ = false;
    resumeSkip_ = {-1, -1};
    for (int seg : segIds) {
        if (seg < 0 || seg >= static_cast<int>(segments_.size())) continue;
        int pc = 0;
        curSeg_ = seg;
        curPc_ = 0;
        RunSegmentFrom(seg, pc);
        if (paused_) return true;   // 停在断点前，位置留给调用侧读
    }
    return false;
}

// 契约与 Simulate::SimulateIntCode 相同：从 pc 开始执行；
// 返回时停在 ELSE/END_IF（供 IF 嵌套扫描；非递归后仅裸 ELSE/END_IF/未知 Op
// 提前返回）或段尾/END_OF_PROGRAM/断点。
void IrInterpreter::RunSegmentFrom(int segIdx, int& pc) {
    const std::vector<IrOp>& ops = segments_[segIdx];
    const int n = static_cast<int>(ops.size());
    for (; pc < n; pc++) {
        const IrOp& a = ops[pc];

        // 断点检查：命中 = 停在该 Op 执行前；恢复豁免 = 跨过上次暂停的 Op
        if (segIdx == resumeSkip_.first && pc == resumeSkip_.second) {
            resumeSkip_ = {-1, -1};
        } else if (!breakpoints_.empty() && HasBreakpoint(segIdx, pc)) {
            paused_ = true;
            return;  // pc 停在断点 Op 上（curPc_ 为引用）
        }

        switch (a.op) {
        case OP_SET_BIT:      SetBit(a.name1, true); break;              // INT_SET_BIT
        case OP_CLEAR_BIT:    SetBit(a.name1, false); break;             // INT_CLEAR_BIT
        case OP_COPY_BIT_TO_BIT: SetBit(a.name1, Bit(a.name2)); break;   // INT_COPY_BIT_TO_BIT
        case OP_SET_VAR_TO_LITERAL:    SetVar(a.name1, a.literal.AsInt()); break;
        case OP_SET_VAR_TO_VARIABLE: {
            // 整槽拷贝。生成期按声明类型选 Op（字符串走 OP_STR_*、浮点走浮点变体），
            // 但 StLink 的形参注入/拷出、实例成员搬运只有这一条 Op 且拿不到类型 ——
            // 若一律 AsInt() 写回，字符串/浮点槽会被静默改成整数形态（形态互斥，
            // 见 IrValue 说明）。因此这里按**源槽形态**拷贝：字符串整串拷、浮点
            // 按浮点拷，其余保持历史上的整数拷贝（含"读即建 0"行为）。
            const auto src = vars_.find(a.name2);
            if (src != vars_.end() && src->second.IsStr()) {
                SetStr(a.name1, src->second.AsStr(), a.aux);
            } else if (src != vars_.end() && src->second.IsReal()) {
                vars_[a.name1] = src->second;
            } else {
                SetVar(a.name1, GetVar(a.name2));
            }
        } break;
        // INT_INCREMENT: simulate 要求变量已存在（否则 oops），这里自动创建 0 后 +1
        case OP_INCREMENT: SetVar(a.name1, GetVar(a.name1) + 1); break;
        case OP_ADD: SetVar(a.name1, GetVar(a.name2) + GetVar(a.name3)); break;
        case OP_SUB: SetVar(a.name1, GetVar(a.name2) - GetVar(a.name3)); break;
        case OP_MUL: SetVar(a.name1, GetVar(a.name2) * GetVar(a.name3)); break;
        case OP_DIV: {  // IEC DIV/MOD 与 C 一致：商向零截断、MOD 余数符号跟随被除数
                        // （matiec generate_c_st.cc:699 直接生成 C 的 '/' 与 '%'）。
                        // 讲清缘故：这是「基准」语义，换实现前先看 test/irvm_test.cpp
                        // 的 TestDivModSemantics。除零置 0。
            long long n = GetVar(a.name2);
            long long d = GetVar(a.name3);
            long long q = 0;
            if (d != 0) {
                if (n == std::numeric_limits<long long>::min() && d == -1)
                    q = std::numeric_limits<long long>::min();  // 真实商溢出，钳到最小值
                else
                    q = n / d;  // C++ 向零截断，与 matiec/C 生成结果一致
            }
            SetVar(a.name1, q);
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

        case OP_SHL:  // 负数左移在 C++ 里是 UB，统一走无符号域再回补
            SetVar(a.name1, static_cast<long long>(
                static_cast<unsigned long long>(GetVar(a.name2))
                << (GetVar(a.name3) & kShiftMask)));
            break;
        case OP_SHR: SetVar(a.name1, GetVar(a.name2) >> (GetVar(a.name3) & kShiftMask)); break;
        case OP_ROL: {  // 真旋转（原版为退化的 SHL）；宽度取存储宽度 int64，
                        // 与 simulate.cpp 的 INT_SET_VARIABLE_ROL 保持一致，
                        // 类型模型落地后应改取操作数声明宽度
            unsigned long long x = static_cast<unsigned long long>(GetVar(a.name2));
            long long n = GetVar(a.name3) & kShiftMask;
            SetVar(a.name1, static_cast<long long>((x << n) | (x >> ((64 - n) & 63))));
        } break;
        case OP_ROR: {  // 真旋转（原版右移后丢低位）；同上
            unsigned long long x = static_cast<unsigned long long>(GetVar(a.name2));
            long long n = GetVar(a.name3) & kShiftMask;
            SetVar(a.name1, static_cast<long long>((x >> n) | (x << ((64 - n) & 63))));
        } break;

        case OP_AND: SetVar(a.name1, GetVar(a.name2) & GetVar(a.name3)); break;
        case OP_OR:  SetVar(a.name1, GetVar(a.name2) | GetVar(a.name3)); break;
        case OP_XOR: SetVar(a.name1, GetVar(a.name2) ^ GetVar(a.name3)); break;
        case OP_NOT: SetVar(a.name1, GetVar(a.name2) == 0 ? 1 : 0); break;  // simulate: 逻辑非 !x
        case OP_MOD: {  // IEC MOD：余数符号跟随被除数，等价 n - (n/d)*d（d 向零截断）；
                        // 除零置 0 防崩溃。
            long long n = GetVar(a.name2);
            long long d = GetVar(a.name3);
            long long r = 0;
            if (d != 0 && !(n == std::numeric_limits<long long>::min() && d == -1))
                r = n % d;
            SetVar(a.name1, r);
        } break;
        case OP_NEG: SetVar(a.name1, 0 - GetVar(a.name2)); break;  // IEC NEG：算术取负
                                                                   //（原 simulate 为 ~x & 0xffff
                                                                   // 的 16 位按位取反，与
                                                                   // IEC NEG 语义不符，已改）

        // ---- 浮点变体：只读写浮点槽；类型分派在 codegen 期按声明类型完成 ----
        case OP_SET_VAR_TO_REAL: SetReal(a.name1, a.literal.AsReal()); break;
        case OP_FADD: SetReal(a.name1, GetReal(a.name2) + GetReal(a.name3)); break;
        case OP_FSUB: SetReal(a.name1, GetReal(a.name2) - GetReal(a.name3)); break;
        case OP_FMUL: SetReal(a.name1, GetReal(a.name2) * GetReal(a.name3)); break;
        case OP_FDIV: {  // 除零按 IEEE 得 inf/NaN（整数版是置 0 的既定规格），但必须报出来
            double d = GetReal(a.name3);
            if (d == 0.0) WarnOnce(a.op, "REAL 除法除零，结果为 inf/NaN");
            SetReal(a.name1, GetReal(a.name2) / d);
        } break;
        case OP_FMOD: {
            double d = GetReal(a.name3);
            if (d == 0.0) WarnOnce(a.op, "REAL 取模除零，结果为 NaN");
            // std::fmod 商向零截断、余数符号跟随被除数 —— 与整数 OP_MOD 同规格
            SetReal(a.name1, std::fmod(GetReal(a.name2), d));
        } break;
        case OP_FNEG: SetReal(a.name1, 0.0 - GetReal(a.name2)); break;
        case OP_FVAR_TO_VAR: SetReal(a.name1, GetReal(a.name2)); break;
        case OP_FABS: SetReal(a.name1, std::fabs(GetReal(a.name2))); break;
        case OP_FSQRT: {
            double v = GetReal(a.name2);
            if (v < 0.0) WarnOnce(a.op, "对负 REAL 开方，结果为 NaN");
            SetReal(a.name1, std::sqrt(v));
        } break;
        case OP_ITOR: SetReal(a.name1, static_cast<double>(GetVar(a.name2))); break;
        case OP_RTOI: SetVar(a.name1, static_cast<long long>(std::trunc(GetReal(a.name2)))); break;
        case OP_ROUNDF: {  // IEC ROUND：.5 远离零（std::nearbyint 是银行家舍入，不能用）
            double v = GetReal(a.name2);
            SetVar(a.name1, static_cast<long long>(
                v >= 0 ? std::floor(v + 0.5) : std::ceil(v - 0.5)));
        } break;
        case OP_CEIL:
            SetVar(a.name1, static_cast<long long>(std::ceil(GetReal(a.name2))));
            break;
        case OP_FLOOR:
            SetVar(a.name1, static_cast<long long>(std::floor(GetReal(a.name2))));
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
        case OP_PTR_OF:  // &x / ADR(x) / REF(x)：指针值 = 槽编号 + 1（0 留给 NULL）
            SetVar(a.name1, SlotOf(a.name2) + 1);
            break;
        case OP_DEREF_LOAD: {  // y := p^
            const long long slot = GetVar(a.name2) - 1;
            if (slot < 0 || static_cast<size_t>(slot) >= slotNames_.size()) {
                WarnOnce(a.op, "解引用空指针或悬垂指针（值为 0/越界），本段停止执行");
                return;
            }
            vars_[a.name1] = vars_[slotNames_[static_cast<size_t>(slot)]];
        } break;
        case OP_DEREF_STORE: {  // p^ := v（整槽拷贝，保持 kind）
            const long long slot = GetVar(a.name1) - 1;
            if (slot < 0 || static_cast<size_t>(slot) >= slotNames_.size()) {
                WarnOnce(a.op, "写入空指针或悬垂指针（值为 0/越界），本段停止执行");
                return;
            }
            vars_[slotNames_[static_cast<size_t>(slot)]] = vars_[a.name2];
        } break;
        case ladderapp::ir::OP_TRAP_RANGE: {  // 子界变量的运行期越界陷阱
            const long long v = GetVar(a.name1);
            const long long lo = a.literal.AsInt(), hi = a.aux;
            if (v < lo || v > hi) {
                WarnOnce(a.op, "子界变量 '" + a.name2 + "' 只允许 " + std::to_string(lo) +
                                   ".." + std::to_string(hi) + "，收到 " +
                                   std::to_string(v) + "，停止执行本段");
                return;
            }
        } break;
        case ladderapp::ir::OP_TRAP_ENUM:
            // 枚举转换展开式的"全部不命中"分支：消息文本由 stengine 写进 name1
            // （见 IrModel.hpp 的 OP_TRAP_ENUM 注释），这里只负责停段——与子界越界
            // 同口径，坏值不落进变量
            WarnOnce(a.op, a.name1);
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
            if (GetStr(a.name1) == GetStr(a.name2)) IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        case OP_IF_STR_LESS:
            if (GetStr(a.name1) < GetStr(a.name2)) IfTrue(pc); else IfFalse(ops, pc, n);
            break;

        case OP_IF_BIT_SET:
            if (Bit(a.name1)) IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        case OP_IF_BIT_CLEAR:
            if (!Bit(a.name1)) IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        case OP_IF_VAR_LES_LITERAL:
            if (GetVar(a.name1) < a.literal.AsInt()) IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        case OP_IF_VAR_EQUALS_VARIABLE:
            if (GetVar(a.name1) == GetVar(a.name2)) IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        case OP_IF_VAR_GRT_VARIABLE:
            if (GetVar(a.name1) > GetVar(a.name2)) IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        // 浮点比较（与整数版同属 IF 组，ELSE/END_IF 配对逻辑复用）；相等按 IEEE
        // 精确比较，不引入 epsilon —— 那是调用方选容差的责任。
        case OP_IF_FVAR_LES_LITERAL:
            if (GetReal(a.name1) < a.literal.AsReal()) IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        case OP_IF_FVAR_EQUALS_VARIABLE:
            if (GetReal(a.name1) == GetReal(a.name2)) IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        case OP_IF_FVAR_GRT_VARIABLE:
            if (GetReal(a.name1) > GetReal(a.name2)) IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        case OP_IF_BIT_SET_IN_VAR:
            if (ReadVarBit(a.name1, a.literal.AsInt() & kShiftMask))
                IfTrue(pc); else IfFalse(ops, pc, n);
            break;
        case OP_IF_BIT_CLEAR_IN_VAR:
            if (!ReadVarBit(a.name1, a.literal.AsInt() & kShiftMask))
                IfTrue(pc); else IfFalse(ops, pc, n);
            break;

        case OP_ELSE:
            // 到达 ELSE = 真分支执行完（IF 真进体时 ifDepth_++）。
            // 裸 ELSE（无对应 IF 体）对齐原版顶层行为：结束本段。
            if (ifDepth_ <= 0) return;
            {
                // 原版 IfConditionTrue 收尾：从 ELSE 起回扫匹配 END_IF
                //（nesting=1 起步，END_IF-- / IF 组++），停在 END_IF 由循环 pc++ 越过。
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

        case ladderapp::ir::OP_JMP:
            pc = static_cast<int>(a.literal.AsInt()) - 1;
            break;
        case ladderapp::ir::OP_JMP_IF_BIT_CLEAR:
            if (!Bit(a.name1)) pc = static_cast<int>(a.literal.AsInt()) - 1;
            break;
        case ladderapp::ir::OP_JMP_IF_BIT_SET:
            if (Bit(a.name1)) pc = static_cast<int>(a.literal.AsInt()) - 1;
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
                WarnOnce(a.op, "数组下标越界：" + a.name1 + "=" +
                                   std::to_string(idx) + " 不在 [" +
                                   std::to_string(lo) + ".." + std::to_string(hi) +
                                   "] 内（元素名 " + elemName_ + "[...]），停止执行本段");
                return;
            }
            elemName_ += "[" + std::to_string(idx) + "]";
            break;
        }
        case ladderapp::ir::OP_ELEM_LOAD:
            // 元素访问 = 按名解析出的整槽拷贝：必须保持 kind，否则 REAL 数组
            // 元素会被整数视图截断（类型匹配由生成期保证）
            vars_[a.name1] = vars_[elemName_];
            break;
        case ladderapp::ir::OP_ELEM_STORE:
            vars_[elemName_] = vars_[a.name1];
            break;

        case ladderapp::ir::OP_ISQRT:
            SetVar(a.name1, ISqrt(GetVar(a.name2)));
            break;

        case OP_END_OF_PROGRAM:
            pc = n;
            return;

        default:  // simulate: oops()；运行时告警并停止本段（不崩溃）
            WarnOnce(a.op, "未知 Op，停止执行本段");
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

void IrInterpreter::WarnOnce(int op, const std::string& msg) {
    if (warnedOps_.count(op)) return;
    warnedOps_[op] = true;
    if (warn_) warn_("op=" + std::to_string(op) + ": " + msg);
}

} // namespace rt
} // namespace ladderapp
