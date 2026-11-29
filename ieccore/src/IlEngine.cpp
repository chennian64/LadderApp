// ieccore：IL（指令表）编译器实现。语言范围与判据见 IlEngine.hpp 头注释。
//
// 每一处语义决定都对着 matiec 的实现（stage4/generate_c/generate_c_il.cc 的
// visit()；语法在 stage1_2/iec_bison.yy 的 il_* 规则）。与 matiec 的差异只有三类，
// 都在这里点名，没有静默降级：
//   1) 括号子表在 matiec 里是新作用域、子表累加器未初始化（读到的是 C 里的垃圾值）。
//      这里进块先清零 —— 同一份源每次扫描必须跑出同一个结果。
//   2) 标准函数的 lowering 与 ST 共用一份（stengine 的 EmitSharedBuiltin，见
//      StBuiltins.hpp），IL 在这里只当宿主：把实参变成槽位、说清形态、把 Op 发进
//      自己的缓冲，**不重写第二份序列**。已接的是数值/选择/位移/取整/三角/长度/幂、
//      返回字符串的 CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE，以及转换族
//      <A>_TO_<B> / ANY_TO_<B> / TO_<B>（含 BCD 那一组与枚举那一支，按名字形状认）
//      （名单的唯一出处是 IsSharedBuiltinName，转换名的拼法唯一出处是
//      ParseIecConvName）。
//      地址族（ADR/REF/LOC/DREF 与 BITADR/BYTEADR/WORDADR/DWORDADR/LWORDADR）
//      不共享 lowering 而在此**自己发射**：它们要的是变量的**访问路径**而不是
//      值，共享层只认"槽名 → 槽名"。判据与报错逐条对齐 ST 侧的 EmitCall
//      （见 EmitAddrFamily）。
//   3) LDN/STN/NOT 只接受 BOOL 与位串（与本项目 ST 的 NOT 同一口径）；matiec 对整型
//      生成 C 的 ~x（有符号宽度下结果与本模型不同），这里宁可报错也不发明取值。
#include "ladderapp/iec/IlEngine.hpp"

#include "ladderapp/common/DirectAddr.hpp"
#include "ladderapp/common/TimeText.hpp"
#include "ladderapp/st/StBuiltins.hpp"  // 标准函数 lowering 的共享单元
#include "ladderapp/st/StEngine.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace ladderapp {

namespace {

// ---------- Op 常量（与 irvm/IrInterpreter.cpp 编号一致）----------
constexpr int kSetBit = 1, kClearBit = 2;
constexpr int kSetVarToLit = ir::OP_SET_VAR_TO_LITERAL;
constexpr int kSetVarToVar = ir::OP_SET_VAR_TO_VARIABLE;
constexpr int kAdd = 7, kSub = 8, kMul = 9, kDiv = 10;
constexpr int kAnd = 24, kOr = 25, kXor = 26, kNot = 27, kMod = 28;
constexpr int kIfBitSet = 50, kIfBitClear = 51;
constexpr int kIfVarEqVar = 53, kIfVarGrtVar = 54;
constexpr int kIfFLesLit = ir::OP_IF_FVAR_LES_LITERAL;
constexpr int kIfFEqVar = ir::OP_IF_FVAR_EQUALS_VARIABLE;
constexpr int kIfFGrtVar = ir::OP_IF_FVAR_GRT_VARIABLE;
constexpr int kIfStrEq = ir::OP_IF_STR_EQUALS, kIfStrLess = ir::OP_IF_STR_LESS;
constexpr int kEndIf = 61;
// 地址族（ADR/REF/LOC/DREF）用的两个 Op：取地址与解引用。
// IL 里没有 `^` 后缀，指针的取地址与解引用都是函数形态（见 EmitAddrFamily）。
constexpr int kPtrOf = ir::OP_PTR_OF;
constexpr int kDerefLoad = ir::OP_DEREF_LOAD;
constexpr int kEndOfProgram = 255;
constexpr int kJmp = ir::OP_JMP, kJmpIfBitClear = ir::OP_JMP_IF_BIT_CLEAR,
              kJmpIfBitSet = ir::OP_JMP_IF_BIT_SET;
constexpr int kStCall = ir::OP_ST_CALL;
constexpr int kSetVarToReal = ir::OP_SET_VAR_TO_REAL;
constexpr int kFAdd = ir::OP_FADD, kFSub = ir::OP_FSUB, kFMul = ir::OP_FMUL,
              kFDiv = ir::OP_FDIV, kFMod = ir::OP_FMOD;
constexpr int kFVarToVar = ir::OP_FVAR_TO_VAR, kIToR = ir::OP_ITOR;
constexpr int kStrAssign = ir::OP_STR_ASSIGN, kStrCat = ir::OP_STR_CAT;
constexpr int kSetVarToStr = ir::OP_SET_VAR_TO_STR;
constexpr int kTrapRange = ir::OP_TRAP_RANGE;
constexpr int kElemBase = ir::OP_ELEM_BASE, kElemAppendStr = ir::OP_ELEM_APPEND_STR,
              kElemAppendIdx = ir::OP_ELEM_APPEND_IDX, kElemLoad = ir::OP_ELEM_LOAD,
              kElemStore = ir::OP_ELEM_STORE;
// name3（"形参=实参,…"）的单段上限：解释器/调试器按 MAX_NAME_LEN(128) 存名字
constexpr size_t kStCallChunkMax = 127;
// 括号子表嵌套上限（每层一个累加器槽；配 kMaxDepth 个内部变量）
constexpr int kMaxDepth = 16;

// 编译期诊断：语句级错误在 ParseBody 就地收下（可一次报多处），漏到没有恢复点的
// 阶段（声明表 / 跳转回填）的由 IlEngine::Compile 兜底转成同形的报错 —— 它不是
// std::exception 的子类，不接住就会 std::terminate。
struct IlDiag {
    int line, col;
    std::string msg;
};

// ---------- 小工具 ----------
bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}
bool SameName(const std::string& a, const std::string& b) {
    return IEquals(a, b.c_str());
}
bool IsIdentStart(char c) {
    return std::isalpha(static_cast<unsigned char>(c)) || c == '_';
}
bool IsIdentChar(char c) {
    return std::isalnum(static_cast<unsigned char>(c)) || c == '_';
}
std::string Lower(std::string s) {
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}
std::string Upper(std::string s) {
    for (char& c : s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return s;
}
std::string Trim(const std::string& s) {
    size_t b = 0, e = s.size();
    while (b < e && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}
bool StartsWithNoCase(const std::string& s, const char* p) {
    size_t i = 0;
    for (; p[i] != '\0'; ++i) {
        if (i >= s.size()) return false;
        if (std::tolower(static_cast<unsigned char>(s[i])) !=
            std::tolower(static_cast<unsigned char>(p[i])))
            return false;
    }
    return true;
}
// EN/ENO 是隐式接口成员（IEC 表 62/63），不占位置实参
bool IsEnEno(const std::string& n) { return IEquals(n, "EN") || IEquals(n, "ENO"); }
// 大小写不敏感的键查找（类型表/声明表都是"声明处拼写"为键）
template <typename M>
auto FindKeyCI(M& m, const std::string& k) -> decltype(m.begin()) {
    for (auto it = m.begin(); it != m.end(); ++it)
        if (SameName(it->first, k)) return it;
    return m.end();
}

// ---------- 词法 ----------
enum class TK { Word, Int, Real, Direct, Str, Punct, Sep, End };

struct Token {
    TK kind = TK::End;
    std::string text;   // Word 原文 / Punct 符号 / Direct 归一地址
    long long ival = 0; // Int
    double rval = 0;    // Real
    // 带类型身份的字面量：T#1s（时间族）、INT#5（类型化字面量）在词法阶段就定型；
    // 无前缀的整数字面量类型未知（poly，随上下文定型，见 IlType::poly）
    StBasicType litBase = StBasicType::Unknown;
    bool wide = false;    // Str：双引号形态（WSTRING/WCHAR 字面量）
    TimeKind litTime = TimeKind::Time;
    int line = 0, col = 0;
};

// ---------- 类型 ----------
// 编译期类型：只留 IL 分派真正要用的信息（基本类型身份、宽度、数组元素、字符串
// 容量/宽窄、子界、命名类型）。解析不出时 known=false —— 上游按"名字照写"走，
// 不因此报错（缺声明表的旧工程要能继续编）。
struct IlType {
    bool known = false;
    // 无类型前缀的整数字面量：IEC 的字面量是重载的，类型由它出现的位置决定
    //（matiec 靠 stage3 的类型推导；这里用 poly 标记 + 使用时定型）
    bool poly = false;
    StBasicType basic = StBasicType::Unknown;
    int bits = 0;
    bool isArray = false;
    int rank = 0;
    long long lo = 0, hi = 0;          // 数组首维边界（越界检查用）
    std::shared_ptr<IlType> elem;      // 数组元素类型
    long long strCap = 0;              // STRING[n]/WSTRING[n]（0=默认容量）
    bool wide = false;
    bool hasSub = false;               // 子界 INT(0..100)
    long long subLo = 0, subHi = 0;
    std::string named;                 // 结构体名 / 枚举名
    bool isEnum = false;
    std::string fb;                    // FUNCTION_BLOCK 类型名（实例变量）
    std::string text;                  // 声明原文（诊断用）
    // 指针/引用：层级 + 解一层后的类型。IL 里没有 `^` 后缀，取地址与解引用
    // 都走函数形态（ADR(x) / DREF(p)，见 EmitAddrFamily），所以这里只需要把
    // "参数到底是不是指针"与"解出来是什么"两件事说清楚 —— DREF 的实参检查
    // 与 ST 侧的 AccessPath::IsPointer 是同一口径。
    int ptrDepth = 0;
    std::shared_ptr<IlType> pointee;   // ptrDepth > 0 时有效

    bool IsReal() const {
        return known && !poly &&
               (basic == StBasicType::Real || basic == StBasicType::Lreal);
    }
    bool IsStr() const {
        return known && !poly &&
               (basic == StBasicType::String || basic == StBasicType::Char ||
                basic == StBasicType::Wstring || basic == StBasicType::Wchar);
    }
    bool IsBool() const { return known && !poly && basic == StBasicType::Bool; }
    bool IsBitStr() const {
        return known && !poly &&
               (basic == StBasicType::Byte || basic == StBasicType::Word ||
                basic == StBasicType::Dword || basic == StBasicType::Lword);
    }
    bool IsStruct() const { return known && !named.empty() && !isEnum && fb.empty(); }
    bool IsFb() const { return !fb.empty(); }
    bool IsPointer() const { return ptrDepth > 0; }
    // 解一层后的类型：层级归零时还原成被指向类型本身（与 ST 侧 ResolveAccess
    // 处理 `p^` 的口径一致 —— 数据层才把 name/dims 还原出来）。
    IlType DerefOnce() const {
        IlType t = pointee != nullptr ? *pointee : IlType();
        if (ptrDepth > 1) {
            t.ptrDepth = ptrDepth - 1;
            t.pointee = pointee;
        }
        return t;
    }
};

std::string TypeText(const IlType& t) {
    if (!t.text.empty()) return "'" + t.text + "'";
    if (t.IsFb()) return "FUNCTION_BLOCK '" + t.fb + "'";
    if (t.known && !t.named.empty()) return "'" + t.named + "'";
    return "未知类型";
}

IlType MakeBasic(StBasicType b, const std::string& text) {
    IlType t;
    t.known = true;
    t.basic = b;
    t.text = text;
    if (const StBasicTypeInfo* info = StFindBasic(b)) {
        t.bits = info->bits;
        t.wide = info->isWide;
    }
    return t;
}
IlType RealType() { return MakeBasic(StBasicType::Real, "REAL"); }
IlType BoolType() { return MakeBasic(StBasicType::Bool, "BOOL"); }
IlType PolyIntType() {
    IlType t;
    t.poly = true;
    return t;
}
IlType WrapArray(const IlType& elem, const std::vector<std::pair<long long, long long>>& dims) {
    IlType cur = elem;
    for (int i = static_cast<int>(dims.size()) - 1; i >= 0; --i) {
        IlType a;
        a.known = true;
        a.isArray = true;
        a.rank = cur.rank + 1;
        a.lo = dims[i].first;
        a.hi = dims[i].second;
        a.text = cur.text;
        a.elem = std::make_shared<IlType>(cur);
        cur = a;
    }
    return cur;
}

// ---------- 操作数 / 访问链 ----------
struct AccPiece {
    bool isIdx = false;   // 变量下标（运行期按值拼 "[N]"）；false 时 text 是常量片段
    std::string text;
    long long lo = 0, hi = 0;   // 变量下标的维度边界（越界检查；0/0=不查）
};
struct Access {
    std::string base;                 // 首段（变量名 / 归一 %地址）
    std::vector<AccPiece> pieces;     // 后续："…"/"[3]"/变量下标
    std::string flat;                 // 无变量下标时的平面名（arr[2].x 这种直接可用）
    bool hasVarIdx = false;           // 含变量下标 → 必须走 OP_ELEM_* 间接寻址
    IlType type;                      // 沿链解析出的结果类型
};

struct Operand {
    enum class K { Var, Int, Real, Str } k = K::Int;
    Access access;              // k == Var
    long long ival = 0;         // k == Int（含枚举值）
    double rval = 0;            // k == Real
    std::string sval;           // k == Str（已解码的字符序列）
    IlType type;
    int line = 0, col = 0;
};

// ---------- 编译器 ----------
class IlCompiler {
public:
    IlCompiler(const std::string& pouName, const IlContext& ctx, IlCompileResult& out)
        : pouName_(pouName), ctx_(ctx), out_(out) {}

    void Run(const std::string& source) {
        BuildDeclTables();
        Tokenize(source);
        ParseBody(false);
        ResolveJumps();
    }

private:
    [[noreturn]] void FailAt(int line, int col, const std::string& msg) {
        throw IlDiag{line, col, msg};
    }
    [[noreturn]] void FailHere(const std::string& msg) {
        FailAt(Cur().line, Cur().col, msg);
    }

    // ================= 词法 =================
    void Tokenize(const std::string& src) {
        const size_t n = src.size();
        size_t i = 0;
        int line = 1, col = 1;
        auto push = [&](Token t) { t.line = line; t.col = col; toks_.push_back(std::move(t)); };
        auto newline = [&]() { ++line; col = 1; };
        // 时间字面量体（T#…/D#…/TOD#…/DT#…）与进制字面量的终止符
        auto isBodyDelim = [](char c) {
            return c == '\0' || std::isspace(static_cast<unsigned char>(c)) ||
                   c == ';' || c == '(' || c == ')' || c == ',' || c == '*';
        };
        while (i < n) {
            const char c = src[i];
            if (c == '\n') {
                push(Token{TK::Sep});
                ++i;
                newline();
                continue;
            }
            if (std::isspace(static_cast<unsigned char>(c))) {
                ++i;
                ++col;
                continue;
            }
            // 注释 (* *)：不嵌套（matiec 的 flex 规则同样不嵌套）。块注释里的换行
            // 仍是一条语句分隔 —— 与逐行读源码的人一致，也让"注释掉半行"后剩下的
            // 两条指令不会悄悄粘成一条。
            if (c == '(' && i + 1 < n && src[i + 1] == '*') {
                i += 2;
                col += 2;
                for (;;) {
                    if (i >= n) FailAt(line, col, "块注释 (* 没有对应的 *)");
                    if (src[i] == '*' && i + 1 < n && src[i + 1] == ')') {
                        i += 2;
                        col += 2;
                        break;
                    }
                    if (src[i] == '\n') {
                        push(Token{TK::Sep});
                        ++i;
                        newline();
                        continue;
                    }
                    ++i;
                    ++col;
                }
                continue;
            }
            if (c == '/' && i + 1 < n && src[i + 1] == '/') {
                while (i < n && src[i] != '\n') {
                    ++i;
                    ++col;
                }
                continue;
            }
            if (c == ';') {   // 与换行同义（历史行为，也是很多 IL 写法的习惯）
                push(Token{TK::Sep});
                ++i;
                ++col;
                continue;
            }
            // 编译指示：matiec 在 IL 顶层接受 any_pragma，本项目没有 pragma 语义，
            // 静默忽略等于"看着生效其实没生效"，所以点名。
            if (c == '{') {
                FailAt(line, col,
                       "IL 不支持 {…} 编译指示（{#include} 由宿主在编译前展开）");
            }
            // 数字（含 +/- 号与进制/实型）
            if (std::isdigit(static_cast<unsigned char>(c)) ||
                ((c == '+' || c == '-') && i + 1 < n &&
                 std::isdigit(static_cast<unsigned char>(src[i + 1])))) {
                const int startCol = col;
                size_t j = i;
                bool neg = false;
                if (src[j] == '+' || src[j] == '-') {
                    neg = src[j] == '-';
                    ++j;
                }
                std::string digits;
                while (j < n && (std::isdigit(static_cast<unsigned char>(src[j])) ||
                                 src[j] == '_')) {
                    if (src[j] != '_') digits += src[j];
                    ++j;
                }
                // 进制字面量 2#/8#/16#（matiec 的 based_integer）
                if (j < n && src[j] == '#' &&
                    (digits == "2" || digits == "8" || digits == "16") &&
                    j + 1 < n &&
                    (std::isalnum(static_cast<unsigned char>(src[j + 1])) ||
                     src[j + 1] == '_')) {
                    const int base = std::atoi(digits.c_str());
                    ++j;
                    std::string body;
                    while (j < n && (std::isalnum(static_cast<unsigned char>(src[j])) ||
                                     src[j] == '_')) {
                        if (src[j] != '_') body += src[j];
                        ++j;
                    }
                    long long v = 0;
                    for (char bc : body) {
                        int d;
                        if (std::isdigit(static_cast<unsigned char>(bc))) d = bc - '0';
                        else if (std::isalpha(static_cast<unsigned char>(bc)))
                            d = std::toupper(static_cast<unsigned char>(bc)) - 'A' + 10;
                        else d = 99;
                        if (d >= base)
                            FailAt(line, startCol,
                                   "进制字面量 " + digits + "#" + body + " 里有非法数字");
                        v = v * base + d;
                    }
                    col += static_cast<int>(j - i);
                    i = j;
                    Token t;
                    t.kind = TK::Int;
                    t.ival = neg ? -v : v;
                    push(std::move(t));
                    continue;
                }
                // 实型：小数点后还有数字 / 指数（1.5、1E3、1.5E-3）
                size_t k = j;
                bool isReal = false;
                std::string num = digits;
                if (k < n && src[k] == '.' && k + 1 < n &&
                    std::isdigit(static_cast<unsigned char>(src[k + 1]))) {
                    isReal = true;
                    num += '.';
                    ++k;
                    while (k < n && std::isdigit(static_cast<unsigned char>(src[k]))) {
                        num += src[k];
                        ++k;
                    }
                }
                if (k < n && (src[k] == 'e' || src[k] == 'E')) {
                    size_t k2 = k + 1;
                    if (k2 < n && (src[k2] == '+' || src[k2] == '-')) ++k2;
                    if (k2 < n && std::isdigit(static_cast<unsigned char>(src[k2]))) {
                        isReal = true;
                        num += 'e';
                        ++k;
                        while (k < n && (std::isdigit(static_cast<unsigned char>(src[k])) ||
                                         src[k] == '+' || src[k] == '-')) {
                            num += src[k];
                            ++k;
                        }
                    }
                }
                Token t;
                if (isReal) {
                    t.kind = TK::Real;
                    t.rval = std::strtod(num.c_str(), nullptr);
                    if (neg) t.rval = -t.rval;
                } else {
                    t.kind = TK::Int;
                    t.ival = std::strtoll(num.c_str(), nullptr, 10);
                    if (neg) t.ival = -t.ival;
                }
                col += static_cast<int>(k - i);
                i = k;
                push(std::move(t));
                continue;
            }
            // 直接变量 %IX0.0 / %MW8000 / %I*（归一由 DirectAddr 负责）
            if (c == '%') {
                const int startCol = col;
                size_t j = i + 1;
                while (j < n && (std::isalnum(static_cast<unsigned char>(src[j])) ||
                                 src[j] == '.' || src[j] == '_' || src[j] == '*'))
                    ++j;
                const std::string raw = src.substr(i, j - i);
                const DirectAddr da = ParseDirectAddr(raw);
                if (!da.ok) {
                    FailAt(line, startCol,
                           "非法的直接地址 '" + raw +
                               "'（形态 %I/%Q/%M + 宽度 X/B/W/D/L + 偏移[.位号]；"
                               "未完成定位 %I* 只能出现在声明里）");
                }
                Token t;
                t.kind = TK::Direct;
                t.text = NormalizeDirectAddrText(raw);
                col += static_cast<int>(j - i);
                i = j;
                push(std::move(t));
                continue;
            }
            // 标识符 / 关键字 / 时间字面量 / & 与 &N
            if (IsIdentStart(c)) {
                const int startCol = col;
                size_t j = i;
                while (j < n && IsIdentChar(src[j])) ++j;
                const std::string w = src.substr(i, j - i);
                if (j < n && src[j] == '#') {
                    // 时间字面量：前缀按 StTimeLiteralType 归类（T/TIME/LT/TOD/D/DT…）
                    const StBasicType tb = StTimeLiteralType(w);
                    if (tb != StBasicType::Unknown) {
                        ++j;   // '#'
                        size_t b = j;
                        while (j < n && !isBodyDelim(src[j])) ++j;
                        const std::string body = src.substr(b, j - b);
                        // L* 族（第 3 版）与短版同量纲（见 StBasicType 的注释），
                        // 走同一套文本换算；类型身份由 litBase 带走。
                        const TimeKind kind =
                            (tb == StBasicType::Date || tb == StBasicType::Ldate)
                                ? TimeKind::Date
                            : (tb == StBasicType::Tod || tb == StBasicType::Ltod)
                                ? TimeKind::Tod
                            : (tb == StBasicType::Dt || tb == StBasicType::Ldt)
                                ? TimeKind::Dt
                                : TimeKind::Time;
                        long long v = 0;
                        std::string err;
                        if (!ParseTimeBody(kind, body, &v, &err))
                            FailAt(line, startCol,
                                   "时间字面量 '" + w + "#" + body + "' 无效：" + err);
                        Token t;
                        t.kind = TK::Int;
                        t.ival = v;
                        t.litBase = tb;
                        t.litTime = kind;
                        col += static_cast<int>(j - i);
                        i = j;
                        push(std::move(t));
                        continue;
                    }
                    // 其余 Type#… 交语法层（类型化字面量 INT#5 / 枚举 Color#Red）
                }
                Token t;
                t.kind = TK::Word;
                t.text = w;
                col += static_cast<int>(j - i);
                i = j;
                push(std::move(t));
                continue;
            }
            if (c == '&') {   // matiec 的 AND2_operator："&" / "&N"
                size_t j = i + 1;
                std::string w = "&";
                if (j < n && (src[j] == 'N' || src[j] == 'n')) {
                    w += 'N';
                    ++j;
                }
                Token t;
                t.kind = TK::Word;
                t.text = w;
                col += static_cast<int>(j - i);
                i = j;
                push(std::move(t));
                continue;
            }
            // 字符串字面量：'…' 窄串、"…" 宽串。解码交给 stengine 的词法（同一份
            // $ 转义实现），这里只负责把行列记到账上。
            if (c == '\'' || c == '"') {
                std::string text, err;
                size_t consumed = 0;
                int ld = 0, cd = 0;
                if (!st::ScanIecStringLiteral(src, i, c == '"', &text, &err,
                                              &consumed, &ld, &cd))
                    FailAt(line, col, err);
                Token t;
                t.kind = TK::Str;
                t.text = std::move(text);
                t.wide = (c == '"');
                i += consumed;
                col += cd;
                line += ld;
                push(std::move(t));
                continue;
            }
            // 标点（: 与 :=、=> 要分开扫）
            {
                std::string p;
                size_t len = 1;
                if (c == ':' && i + 1 < n && src[i + 1] == '=') { p = ":="; len = 2; }
                else if (c == '=' && i + 1 < n && src[i + 1] == '>') { p = "=>"; len = 2; }
                else if (c == '(' || c == ')' || c == '[' || c == ']' || c == '.' ||
                         c == ',' || c == ':' || c == '#') {
                    p = std::string(1, c);
                }
                if (!p.empty()) {
                    Token t;
                    t.kind = TK::Punct;
                    t.text = p;
                    col += static_cast<int>(len);
                    i += len;
                    push(std::move(t));
                    continue;
                }
            }
            FailAt(line, col, std::string("非法字符 '") + c + "'");
        }
        Token end;
        end.kind = TK::End;
        end.line = line;
        end.col = col;
        toks_.push_back(std::move(end));
    }

    // ================= 记号流接口 =================
    const Token& Cur() const { return toks_[p_]; }
    const Token& Peek(size_t k) const {
        const size_t j = p_ + k;
        return j < toks_.size() ? toks_[j] : toks_.back();
    }
    void Advance() {
        if (p_ + 1 < toks_.size()) ++p_;
    }
    bool At(TK k) const { return Cur().kind == k; }
    bool AtPunct(const char* s) const {
        return Cur().kind == TK::Punct && Cur().text == s;
    }
    bool PeekPunct(size_t k, const char* s) const {
        const Token& t = Peek(k);
        return t.kind == TK::Punct && t.text == s;
    }
    void ExpectPunct(const char* s, const char* what) {
        if (!AtPunct(s)) FailHere(std::string("需要 '") + s + "'（" + what + "）");
        Advance();
    }
    void SkipSeps() {
        while (Cur().kind == TK::Sep) Advance();
    }
    // 一条语句结束：分隔符 / 段尾 / 本层 ')'。matiec 靠 eol_list，这里把 ';' 等同看待。
    void RequireStatementEnd() {
        if (Cur().kind == TK::Sep) {
            Advance();
            return;
        }
        if (Cur().kind == TK::End || AtPunct(")")) return;
        FailHere("多余的记号 '" + Cur().text + "'（一条指令一行/一个分号）");
    }
    // 语句级错误恢复：跳到下一条语句的起点（同一括号层内），好一次报出多处错
    void RecoverStatement() {
        int d = 0;
        for (;;) {
            const Token& t = Cur();
            if (t.kind == TK::End) return;
            if (t.kind == TK::Sep) {
                if (d == 0) {
                    Advance();
                    return;
                }
                Advance();
                continue;
            }
            if (t.kind == TK::Punct && t.text == ")") {
                if (d == 0) return;
                --d;
                Advance();
                continue;
            }
            if (t.kind == TK::Punct && t.text == "(") ++d;
            Advance();
        }
    }

    // ================= 发射 =================
    int Emit(int op, const std::string& n1 = "", const std::string& n2 = "",
             const std::string& n3 = "", IrValue lit = IrValue(), long long aux = 0) {
        IrOp o;
        o.op = op;
        o.name1 = n1;
        o.name2 = n2;
        o.name3 = n3;
        o.literal = std::move(lit);
        o.aux = aux;
        out_.ops.push_back(std::move(o));
        out_.opLines.push_back(line_);
        return static_cast<int>(out_.ops.size()) - 1;
    }
    std::string NewTemp() {
        return "$" + pouName_ + "__t" + std::to_string(++tempN_);
    }
    std::string AccVar(int d) const {
        std::string n = "$" + pouName_ + "__acc";
        if (d > 0) n += std::to_string(d);
        return n;
    }
    std::string Acc() const { return AccVar(depth_); }

    // ================= 声明表 / 类型解析 =================
    void BuildDeclTables() {
        // 签名索引必须先建：声明解析（inst : FB类型名）要顺着它在目录里认出 FB 类型
        if (ctx_.catalog != nullptr) {
            for (const auto& s : *ctx_.catalog)
                sigByName_.emplace(Lower(s.name), &s);
        }
        for (const auto& d : ctx_.decls) {
            if (d.name.empty()) continue;
            localNames_.insert(Lower(d.name));
            varTypes_.emplace(Lower(d.name), ResolveTypeText(d.type));
        }
        for (const auto& d : ctx_.externals) {
            if (d.name.empty()) continue;
            localNames_.insert(Lower(d.name));
            varTypes_.emplace(Lower(d.name), ResolveTypeText(d.type));
        }
        // 宿主变量：类型照常登记（名字解析要用），另登 ownerNames_ 供操作数基名
        // 改写（→ selfPrefix_name）。本 POU 已有同名声明（局部/外部）时不登 —— 局部优先。
        for (const auto& d : ctx_.ownerDecls) {
            if (d.name.empty()) continue;
            const std::string key = Lower(d.name);
            varTypes_.emplace(key, ResolveTypeText(d.type));
            if (localNames_.find(key) == localNames_.end())
                ownerNames_.insert(key);
        }
        // 没有本 POU 声明表也没有外部表 = 旧调用方的退化路径：名字照写、类型未知
        strict_ = !ctx_.decls.empty() || !ctx_.externals.empty() ||
                  !ctx_.ownerDecls.empty();
    }
    const StPouSignature* FindSig(const std::string& name) const {
        if (ctx_.catalog == nullptr) return nullptr;
        const auto it = sigByName_.find(Lower(name));
        return it == sigByName_.end() ? nullptr : it->second;
    }
    const StPouSignature* FindSig(const std::string& name, StPouKind kind) const {
        const StPouSignature* s = FindSig(name);
        return s != nullptr && s->kind == kind ? s : nullptr;
    }

    // 声明类型文本 → IlType。认：ARRAY[lo..hi,…] OF T / STRING[n] / WSTRING[n] /
    // T(lo..hi) 子界 / 基本类型 / 别名链（StTypeTable::aliases）/ 结构体 / 枚举 /
    // 目录里的 FUNCTION_BLOCK 类型名。解析不出不报错（known=false）。
    IlType ResolveTypeText(const std::string& raw) {
        IlType t;
        const std::string s = Trim(raw);
        t.text = s;
        if (s.empty()) return t;
        // 指针/引用：POINTER TO T / REFERENCE TO T / REF_TO T，内层递归解析。
        // 有了它，DREF(p) 才能像 ST 侧的 p^ 那样检查"实参到底是不是指针"。
        // 三种拼法在 ST 侧是同一套存储（槽编号+1），这里也归成同一种类型。
        if (StartsWithNoCase(s, "POINTER TO") || StartsWithNoCase(s, "REFERENCE TO") ||
            StartsWithNoCase(s, "REF_TO")) {
            std::string rest;
            if (StartsWithNoCase(s, "POINTER TO")) rest = Trim(s.substr(10));
            else if (StartsWithNoCase(s, "REFERENCE TO")) rest = Trim(s.substr(12));
            else rest = Trim(s.substr(6));   // "REF_TO"
            if (rest.empty()) return t;      // 光写 POINTER TO 没有目标：known=false
            IlType inner = ResolveTypeText(rest);
            IlType p = inner;
            p.ptrDepth = inner.ptrDepth + 1;
            p.pointee = std::make_shared<IlType>(inner);
            p.text = s;
            return p;
        }
        if (StartsWithNoCase(s, "ARRAY")) {
            const size_t b = s.find('[');
            const size_t e = s.rfind(']');
            if (b == std::string::npos || e == std::string::npos || e < b) return t;
            const std::string dims = s.substr(b + 1, e - b - 1);
            const std::string rest = Trim(s.substr(e + 1));
            if (!StartsWithNoCase(rest, "OF")) return t;
            std::vector<std::pair<long long, long long>> ds;
            size_t i = 0;
            while (i <= dims.size()) {
                const size_t comma = dims.find(',', i);
                const std::string one = Trim(dims.substr(
                    i, comma == std::string::npos ? std::string::npos : comma - i));
                const size_t dd = one.find("..");
                if (dd == std::string::npos) return t;
                ds.emplace_back(std::strtoll(one.substr(0, dd).c_str(), nullptr, 10),
                                std::strtoll(one.substr(dd + 2).c_str(), nullptr, 10));
                if (comma == std::string::npos) break;
                i = comma + 1;
            }
            if (ds.empty()) return t;
            return WrapArray(ResolveTypeText(Trim(rest.substr(2))), ds);
        }
        if (StartsWithNoCase(s, "WSTRING") || StartsWithNoCase(s, "STRING")) {
            const bool wide = StartsWithNoCase(s, "WSTRING");
            IlType r = MakeBasic(wide ? StBasicType::Wstring : StBasicType::String, s);
            const size_t b = s.find('[');
            if (b != std::string::npos) r.strCap = std::strtoll(s.c_str() + b + 1, nullptr, 10);
            if (r.strCap <= 0 && StFindBasic(r.basic) != nullptr)
                r.strCap = StFindBasic(r.basic)->bits;   // 默认容量
            return r;
        }
        // 子界：T(lo..hi)
        {
            const size_t b = s.find('(');
            if (b != std::string::npos) {
                const size_t e = s.rfind(')');
                const size_t dd = s.find("..");
                if (e != std::string::npos && dd != std::string::npos && dd > b && dd < e) {
                    IlType base = ResolveTypeText(Trim(s.substr(0, b)));
                    base.hasSub = true;
                    base.subLo = std::strtoll(s.c_str() + b + 1, nullptr, 10);
                    base.subHi = std::strtoll(s.c_str() + dd + 2, nullptr, 10);
                    base.text = s;
                    return base;
                }
            }
        }
        if (StClassifyBasic(s) != StBasicType::Unknown)
            return MakeBasic(StClassifyBasic(s), s);
        if (ctx_.types != nullptr) {
            // 别名链（最多 8 跳；环由 stengine 侧拦截，这里只防御）
            std::string cur = s;
            std::string curText = s;
            for (int hop = 0; hop < 8; ++hop) {
                const auto ai = FindKeyCI(ctx_.types->aliases, cur);
                if (ai == ctx_.types->aliases.end()) break;
                const StTypeAlias& a = ai->second;
                if (!a.dims.empty()) {
                    IlType el = ResolveTypeText(a.type);
                    if (a.strLen > 0) el.strCap = a.strLen;
                    IlType arr = WrapArray(el, a.dims);
                    arr.text = curText;
                    return arr;
                }
                if (a.strLen > 0) {
                    IlType r = ResolveTypeText(a.type);
                    r.strCap = a.strLen;
                    r.text = curText;
                    return r;
                }
                cur = a.type;
                curText = s;
            }
            if (!SameName(cur, s) || FindKeyCI(ctx_.types->structs, cur) == ctx_.types->structs.end()) {
                if (FindKeyCI(ctx_.types->structs, cur) != ctx_.types->structs.end()) {
                    IlType r;
                    r.known = true;
                    r.named = cur;
                    r.text = curText;
                    return r;
                }
            }
            const auto si = FindKeyCI(ctx_.types->structs, cur);
            if (si != ctx_.types->structs.end()) {
                IlType r;
                r.known = true;
                r.named = si->first;
                r.text = curText;
                return r;
            }
            const auto ei = FindKeyCI(ctx_.types->enums, cur);
            if (ei != ctx_.types->enums.end()) {
                IlType r;
                r.known = true;
                r.isEnum = true;
                r.named = ei->first;
                r.text = curText;
                return r;
            }
        }
        if (const StPouSignature* fs = FindSig(s, StPouKind::FunctionBlock)) {
            IlType r;
            r.known = true;
            r.fb = fs->name;
            r.text = s;
            return r;
        }
        t.known = false;
        return t;
    }

    IlType ParamType(const StParamInfo& p) {
        IlType t = ResolveTypeText(p.type);
        if (p.strCap > 0) t.strCap = p.strCap;
        if (p.hasSub) {
            t.hasSub = true;
            t.subLo = p.subLo;
            t.subHi = p.subHi;
        }
        return t;
    }
    IlType FbMemberType(const std::string& fb, const std::string& m) {
        const StPouSignature* sig = FindSig(fb, StPouKind::FunctionBlock);
        if (sig != nullptr) {
            const std::vector<StParamInfo>* lists[] = {&sig->inputs, &sig->outputs,
                                                       &sig->inOuts, &sig->varDecls};
            for (const auto* l : lists)
                for (const auto& p : *l)
                    if (SameName(p.name, m)) return ParamType(p);
            if (IsEnEno(m)) return BoolType();
        }
        return IlType();   // 未知成员：名字照写（实例状态是扁平的 实例_成员）
    }
    // OOP：在 FB 类型（含 EXTENDS 链）里找方法名。命中最派生的那处声明，
    // 返回**实现签名**（catalog 里展平名 <类型>_<方法> 的 FUNCTION 签名）；
    // 抽象方法（没有实现）返回 nullptr 并把 abstract 置真（调用点据此点名）。
    // 判据与 ST 侧 ResolveMethodCall 同一套口径（近 -> 远，第一个声明者胜出）。
    const StPouSignature* FindMethodImpl(const std::string& fbType, const std::string& method,
                                         bool* abstract = nullptr) {
        if (abstract != nullptr) *abstract = false;
        const StPouSignature* cls = FindSig(fbType, StPouKind::FunctionBlock);
        for (int depth = 0; cls != nullptr && depth <= 32; ++depth) {
            for (const StMethodInfo& mi : cls->methods) {
                if (!SameName(mi.name, method)) continue;
                if (mi.isAbstract) {
                    if (abstract != nullptr) *abstract = true;
                    return nullptr;
                }
                return FindSig(mi.flatName, StPouKind::Function);
            }
            if (cls->extendsName.empty()) break;
            cls = FindSig(cls->extendsName, StPouKind::FunctionBlock);
        }
        return nullptr;
    }

    IlType StructMemberType(const std::string& sn, const std::string& m, int line, int col) {
        if (ctx_.types == nullptr) return IlType();
        const auto it = FindKeyCI(ctx_.types->structs, sn);
        if (it == ctx_.types->structs.end()) return IlType();
        for (const auto& mem : it->second) {
            if (!SameName(mem.name, m)) continue;
            IlType t = ResolveTypeText(mem.type);
            if (!mem.dims.empty()) t = WrapArray(t, mem.dims);
            if (mem.strLen > 0) t.strCap = mem.strLen;
            return t;
        }
        FailAt(line, col, "结构体 '" + sn + "' 没有成员 '" + m + "'");
    }

    IlType TypeOfName(const std::string& nm, int line, int col) {
        const auto it = varTypes_.find(Lower(nm));
        if (it != varTypes_.end()) return it->second;
        if (strict_)
            FailAt(line, col,
                   "未声明变量 '" + nm + "'（IL POU 的变量在变量表里声明：本 POU 的变量表"
                   " + 工程共享变量；名字不区分大小写）");
        return IlType();
    }

    // 裸枚举值（IEC 的 enumerated_value 可省类型前缀）
    bool LookupEnumValue(const std::string& nm, const IlType* wantEnum, long long* out,
                         std::string* enumName) {
        if (ctx_.types == nullptr) return false;
        for (const auto& [en, vals] : ctx_.types->enums) {
            if (wantEnum != nullptr && !SameName(en, wantEnum->named)) continue;
            for (const auto& [vn, vv] : vals) {
                if (!SameName(vn, nm)) continue;
                *out = vv;
                *enumName = en;
                return true;
            }
        }
        return false;
    }

    // ================= 操作数 =================
    // 变量访问链：name ('.' member | '[' 下标 ']')*。FB 实例成员在运行期是扁平的
    // "实例_成员"（StLink 的前缀命名同口径），结构体成员是点号平面名。
    void AppendMember(Access& a, const std::string& m, int line, int col) {
        const bool firstLevel = a.pieces.empty();
        std::string sep = ".";
        IlType mt;
        if (firstLevel && a.type.IsFb()) {
            sep = "_";
            mt = FbMemberType(a.type.fb, m);
        } else if (a.type.IsStruct()) {
            mt = StructMemberType(a.type.named, m, line, col);
        }
        a.flat += sep + m;
        a.pieces.push_back(AccPiece{false, sep + m, 0, 0});
        a.type = mt;
    }
    void AppendIndex(Access& a, const Operand& idx, int line, int col) {
        IlType et;
        long long lo = 0, hi = 0;
        if (a.type.known && !a.type.isArray) {
            // 已知类型却不是数组：数组下标在这里是笔误（STRING 也不是数组，
            // IEC 的串取子串走 LEFT/MID/RIGHT 函数）
            FailAt(line, col, "'" + a.flat + "' 是 " + TypeText(a.type) +
                                  "，不能下标（只有数组能写 [下标]）");
        }
        if (a.type.isArray && a.type.elem != nullptr) {
            et = *a.type.elem;
            lo = a.type.lo;
            hi = a.type.hi;
        }
        if (idx.type.known && !idx.type.poly && !idx.type.IsReal() && !idx.type.IsStr()) {
            // 整型下标（含位串：按整型用）
        }
        if (idx.k == Operand::K::Int) {
            if (a.type.isArray && (idx.ival < lo || idx.ival > hi))
                FailAt(line, col, "数组下标 " + std::to_string(idx.ival) +
                                      " 超出声明范围 [" + std::to_string(lo) + ".." +
                                      std::to_string(hi) + "]");
            const std::string txt = "[" + std::to_string(idx.ival) + "]";
            a.flat += txt;
            a.pieces.push_back(AccPiece{false, txt, 0, 0});
        } else {
            const std::string v = ValueName(idx);
            a.pieces.push_back(AccPiece{true, v, lo, hi});
            a.hasVarIdx = true;
        }
        a.type = et;
        (void)line;
        (void)col;
    }

    Operand ParseAccessFrom(const std::string& w, const IlType& ty, int line, int col,
                            bool allowFb) {
        Operand o;
        o.k = Operand::K::Var;
        o.line = line;
        o.col = col;
        o.access.base = w;
        o.access.flat = w;
        o.access.type = ty;
        for (;;) {
            if (AtPunct(".")) {
                // OOP：". 方法名" 是方法调用的尾巴（`CAL inst.M(...)`），不属于访问
                // 链 —— 只有当前是 FB 实例、且这个名字确实是它（含继承链）的方法时
                // 才在这里断开，交给 CAL 分支消费。普通成员照旧往下解析。
                if (o.access.type.IsFb() && Peek(1).kind == TK::Word &&
                    FindMethodImpl(o.access.type.fb, Peek(1).text) != nullptr)
                    break;
                Advance();
                if (Cur().kind != TK::Word)
                    FailHere("'.' 后需要成员名");
                const Token mt = Cur();
                Advance();
                AppendMember(o.access, mt.text, mt.line, mt.col);
            } else if (AtPunct("[")) {
                Advance();
                Operand idx = ParsePlainOperand();
                ExpectPunct("]", "数组下标");
                AppendIndex(o.access, idx, line, col);
            } else {
                break;
            }
        }
        // 整体是 FB 实例只有在"实例位置"才合法（S/R/隐式引脚/CAL 的调用方自己认）；
        // 其余取值场景（LD/AND/ADD/比较/实参…）在这里点名，不让它悄悄变成扁平名。
        if (o.access.type.IsFb() && !allowFb)
            FailAt(line, col,
                   "'" + o.access.flat +
                       "' 是 FUNCTION_BLOCK 实例，不能整体参与 IL 运算"
                       "（用 CAL/CALC 调用它，或访问它的成员：实例.成员）");
        if (o.access.type.IsStruct())
            FailAt(line, col, "'" + o.access.flat +
                                  "' 是结构体，不能整体参与 IL 运算（请访问具体成员）");
        if (o.access.type.isArray && o.access.pieces.empty())
            FailAt(line, col, "'" + o.access.flat + "' 是数组，请写下标（如 " +
                                  o.access.flat + "[1]）");
        o.type = o.access.type;
        return o;
    }

    // 一个操作数：变量/常量/枚举/直接地址/带前缀字面量。不含括号表达式。
    // allowFb：允许整体是 FB 实例（只给"实例位置"用：S/R、隐式引脚、CAL）。
    Operand ParsePlainOperand(bool allowFb = false) {
        const Token t = Cur();
        if (t.kind == TK::Str) {
            Advance();
            Operand o;
            o.k = Operand::K::Str;
            o.sval = t.text;
            // 容量 0 = 不截断：字符串字面量的长度由**赋值点**的目标容量收
            //（与 ST 侧同一条规则，见 StCodegen 的 EmitCopy）
            o.type = MakeBasic(t.wide ? StBasicType::Wstring : StBasicType::String,
                               t.wide ? "WSTRING" : "STRING");
            o.type.strCap = 0;
            o.line = t.line;
            o.col = t.col;
            return o;
        }
        if (t.kind == TK::Int) {
            Advance();
            Operand o;
            o.k = Operand::K::Int;
            o.ival = t.ival;
            o.line = t.line;
            o.col = t.col;
            if (t.litBase != StBasicType::Unknown) {
                o.type = MakeBasic(t.litBase, "");
                o.type.text = "";
                if (const StBasicTypeInfo* info = StFindBasic(t.litBase)) {
                    if (info->bits > 0 && info->bits < 64) {
                        const long long hiLim = (1LL << info->bits) - 1;
                        if (t.ival > hiLim || t.ival < -(1LL << (info->bits - 1)))
                            FailAt(t.line, t.col,
                                   "字面量 " + std::to_string(t.ival) + " 超出 " +
                                       info->name + " 的范围");
                    }
                }
            } else {
                o.type = PolyIntType();
            }
            return o;
        }
        if (t.kind == TK::Real) {
            Advance();
            Operand o;
            o.k = Operand::K::Real;
            o.rval = t.rval;
            o.type = RealType();
            o.line = t.line;
            o.col = t.col;
            return o;
        }
        if (t.kind == TK::Direct) {
            Advance();
            const DirectAddr da = ParseDirectAddr(t.text);
            IlType ty;
            ty.known = true;
            ty.text = t.text;
            switch (da.bits) {
            case 1: ty = MakeBasic(StBasicType::Bool, t.text); break;
            case 8: ty = MakeBasic(StBasicType::Byte, t.text); break;
            case 16: ty = MakeBasic(StBasicType::Word, t.text); break;
            case 32: ty = MakeBasic(StBasicType::Dword, t.text); break;
            case 64: ty = MakeBasic(StBasicType::Lword, t.text); break;
            default: ty.known = false; break;   // 没写宽度字母 → 宽度/类型未知
            }
            if (da.isBit()) ty = MakeBasic(StBasicType::Bool, t.text);
            Operand o;
            o.k = Operand::K::Var;
            o.access.base = t.text;
            o.access.flat = t.text;
            o.access.type = ty;
            o.type = ty;
            o.line = t.line;
            o.col = t.col;
            return o;
        }
        if (t.kind != TK::Word) FailHere("需要操作数（变量/常量/直接地址）");
        Advance();
        // 类型化字面量 INT#5 / 枚举值 Color#Red
        if (AtPunct("#")) {
            Advance();
            if (Cur().kind == TK::Int) {
                const IlType bt = ResolveTypeText(t.text);
                if (!bt.known || bt.isEnum || bt.isArray || !bt.named.empty())
                    FailAt(t.line, t.col, "未知的类型前缀 '" + t.text + "'");
                const long long v = Cur().ival;
                if (bt.bits > 0 && bt.bits < 64) {
                    // 无符号类型的下界是 0：UINT#-1 不能按"有符号下界"放行
                    const bool uns =
                        StFindBasic(bt.basic) != nullptr && StFindBasic(bt.basic)->isUnsigned;
                    const long long loLim = uns ? 0 : -(1LL << (bt.bits - 1));
                    const long long hiLim = (1LL << bt.bits) - 1;
                    if (v > hiLim || v < loLim)
                        FailAt(t.line, t.col, "字面量 " + std::to_string(v) + " 超出 " +
                                                  t.text + " 的范围");
                }
                Advance();
                Operand o;
                o.k = Operand::K::Int;
                o.ival = v;
                o.type = bt;
                o.line = t.line;
                o.col = t.col;
                return o;
            }
            if (Cur().kind == TK::Word) {
                const Token vt = Cur();
                Advance();
                const IlType et = ResolveTypeText(t.text);
                if (!et.isEnum)
                    FailAt(t.line, t.col, "'" + t.text + "' 不是枚举类型（也认不出是基本类型）");
                long long v = 0;
                std::string en;
                if (!LookupEnumValue(vt.text, &et, &v, &en))
                    FailAt(vt.line, vt.col,
                           "枚举 '" + et.named + "' 没有值 '" + vt.text + "'");
                Operand o;
                o.k = Operand::K::Int;
                o.ival = v;
                o.type = et;
                o.line = t.line;
                o.col = t.col;
                return o;
            }
            FailHere("'#' 后需要枚举值名或整数字面量");
        }
        if (IEquals(t.text, "TRUE") || IEquals(t.text, "FALSE")) {
            Operand o;
            o.k = Operand::K::Int;
            o.ival = IEquals(t.text, "TRUE") ? 1 : 0;
            o.type = BoolType();
            o.line = t.line;
            o.col = t.col;
            return o;
        }
        // 变量：先查声明表；名字没声明时再看是不是裸枚举值（IEC 允许省略类型前缀）
        const auto it = varTypes_.find(Lower(t.text));
        if (it == varTypes_.end()) {
            long long v = 0;
            std::string en;
            if (LookupEnumValue(t.text, nullptr, &v, &en)) {
                Operand o;
                o.k = Operand::K::Int;
                o.ival = v;
                IlType et;
                et.known = true;
                et.isEnum = true;
                et.named = en;
                et.text = en;
                o.type = et;
                o.line = t.line;
                o.col = t.col;
                return o;
            }
            if (strict_)
                FailAt(t.line, t.col,
                       "未声明变量 '" + t.text + "'（IL POU 的变量在变量表里声明：本 POU "
                       "的变量表 + 工程共享变量；名字不区分大小写）");
            Operand o;
            o.k = Operand::K::Var;
            o.access.base = t.text;
            o.access.flat = t.text;
            o.line = t.line;
            o.col = t.col;
            return o;
        }
        // 宿主变量：槽名改写为 selfPrefix_名字（StLink 调用点折回实例前缀）
        const bool isOwner = ownerNames_.find(Lower(t.text)) != ownerNames_.end();
        const std::string canon =
            isOwner ? ctx_.selfPrefix + "_" + t.text : t.text;
        return ParseAccessFrom(canon, it->second, t.line, t.col, allowFb);
    }

    // 表达式运算符的操作数：多一种"括号子表"
    Operand ParseExprOperand() {
        if (!AtPunct("(")) return ParsePlainOperand();
        const Token lp = Cur();
        Advance();
        if (depth_ + 1 >= kMaxDepth)
            FailAt(lp.line, lp.col,
                   "括号子表嵌套超过 " + std::to_string(kMaxDepth) + " 层");
        ++depth_;
        const std::string inner = AccVar(depth_);
        accType_[depth_] = IlType();
        // 子表累加器清零：matiec 里子表是新作用域（IL_DEFVAR 未初始化），
        // 这里显式清零，同一份源每次扫描的结果才确定。
        Emit(kSetVarToLit, inner, "", "", IrValue(0));
        if (Cur().kind == TK::Sep) {
            // '(' 后直接换行 = 子指令表（matiec 的 '(' eol_list … ')'）
            SkipSeps();
            if (AtPunct(")"))
                FailAt(lp.line, lp.col, "括号子表不能为空（空表在 matiec 里会编出空体）");
            if (At(TK::End)) FailAt(lp.line, lp.col, "括号没有闭合的 ')'");
            ParseBody(true);
        } else if (AtPunct(")")) {
            FailAt(lp.line, lp.col, "括号子表不能为空（空表在 matiec 里会编出空体）");
        } else {
            // '(' 后同一行有操作数 = 前导操作数：等价于子表第一条 LD <operand>
            Operand lead = ParsePlainOperand();
            LoadIntoAcc(lead, false, "括号子表前导操作数");
            if (Cur().kind == TK::Sep) SkipSeps();
            if (!AtPunct(")")) ParseBody(true);
        }
        if (!AtPunct(")")) FailAt(lp.line, lp.col, "括号没有闭合的 ')'");
        Advance();
        IlType res = accType_[depth_];
        --depth_;
        Operand o;
        o.k = Operand::K::Var;
        o.access.base = inner;
        o.access.flat = inner;
        o.access.type = res;
        o.type = res;
        o.line = lp.line;
        o.col = lp.col;
        return o;
    }

    // ================= 取值 / 存值 =================
    void EmitElemSeq(const Access& a) {
        Emit(kElemBase, a.base);
        for (const auto& pc : a.pieces) {
            if (pc.isIdx)
                Emit(kElemAppendIdx, pc.text, "", "",
                     IrValue(ir::PackElemBounds(pc.lo, pc.hi)));
            else
                Emit(kElemAppendStr, pc.text);
        }
    }

    // 操作数的"可直接当变量名用"的名字：字面量 → 临时槽；含变量下标的访问链 →
    // OP_ELEM_* 序列 + LOAD 到临时槽；其余 → 平面名（不额外拷）。
    std::string ValueName(const Operand& o) {
        switch (o.k) {
        case Operand::K::Int: {
            const std::string t = NewTemp();
            Emit(kSetVarToLit, t, "", "", IrValue(o.ival));
            return t;
        }
        case Operand::K::Real: {
            const std::string t = NewTemp();
            Emit(kSetVarToReal, t, "", "", IrValue::FromReal(o.rval));
            return t;
        }
        case Operand::K::Str: {
            const std::string t = NewTemp();
            Emit(kSetVarToStr, t, "", "", IrValue::FromStr(o.sval),
                 ir::PackStrAux(o.type.strCap, o.type.wide));
            return t;
        }
        case Operand::K::Var:
            break;
        }
        if (o.k == Operand::K::Str)
            FailHere("字符串操作数不能用在当前位置");
        if (!o.access.hasVarIdx) return o.access.flat;
        EmitElemSeq(o.access);
        const std::string t = NewTemp();
        Emit(kElemLoad, t);
        return t;
    }

    // 实型上下文里的操作数：整型（含整型字面量）→ ITOR 到临时槽
    std::string RealName(const Operand& o) {
        if (o.type.IsReal()) return ValueName(o);
        if (o.k == Operand::K::Real) {
            const std::string t = NewTemp();
            Emit(kSetVarToReal, t, "", "", IrValue::FromReal(o.rval));
            return t;
        }
        if (o.k == Operand::K::Int) {
            const std::string t = NewTemp();
            Emit(kSetVarToReal, t, "", "", IrValue::FromReal(static_cast<double>(o.ival)));
            return t;
        }
        if (o.type.IsStr()) FailHere("字符串不能参与实型运算");
        const std::string v = ValueName(o);
        const std::string t = NewTemp();
        Emit(kIToR, t, v);
        return t;
    }
    std::string RealizeAcc() {
        if (accType_[depth_].IsReal()) return Acc();
        const std::string t = NewTemp();
        Emit(kIToR, t, Acc());
        return t;
    }
    // 累加器的冻结副本：emit 的后续 Op 会就地改写累加器（比较的结果初值、
    // 比较的量），左侧操作数必须提前落到临时槽。
    std::string FrozenAcc(const IlType& l, bool real) {
        const std::string t = NewTemp();
        if (!real) {
            Emit(kSetVarToVar, t, Acc());
        } else if (l.IsReal()) {
            Emit(kFVarToVar, t, Acc());
        } else {
            Emit(kIToR, t, Acc());
        }
        return t;
    }

    // dst := src。dstType 决定 Op 形态（与 StCodegen 的赋值规则同一口径）：
    //   REAL 目标：实型直拷；整型隐式加宽（IEC 允许）走 ITOR
    //   字符串目标：只接受同宽窄的字符串（跨形态/数值都要显式转换函数）
    //   其余：实型/字符串右值都必须显式转换；子界目标加运行期越界守卫
    void EmitAssign(const std::string& dst, const IlType& dstType, const std::string& src,
                    const IlType& srcType, const char* what, int line, int col) {
        // 目标没有类型信息（累加器 / 退化模式的名字 / 未写宽度的 %M）：按值原样存，
        // 形态随源 —— 这正是"累加器装载"要走的路，REAL 值不能在这里被拦下。
        if (!dstType.known) {
            if (srcType.IsStr())
                Emit(kStrAssign, dst, src, "", IrValue(), ir::PackStrAux(0, srcType.wide));
            else if (srcType.IsReal())
                Emit(kFVarToVar, dst, src);
            else
                Emit(kSetVarToVar, dst, src);
            return;
        }
        if (dstType.IsStr()) {
            if (!srcType.IsStr())
                FailAt(line, col, std::string(what) + "：不能把非字符串值赋给 " +
                                     TypeText(dstType) + "（需要 TO_STRING 一类转换）");
            if (dstType.wide != srcType.wide)
                FailAt(line, col,
                       std::string(what) + "：STRING 与 WSTRING 不能直接互赋"
                       "（需要 STRING_TO_WSTRING / WSTRING_TO_STRING 显式转码）");
            Emit(kStrAssign, dst, src, "", IrValue(),
                 ir::PackStrAux(dstType.strCap, dstType.wide));
            return;
        }
        if (dstType.IsReal()) {
            if (srcType.IsStr())
                FailAt(line, col, std::string(what) + "：字符串不能赋给 " + TypeText(dstType));
            if (srcType.IsReal()) Emit(kFVarToVar, dst, src);
            else Emit(kIToR, dst, src);   // 整型 → REAL 隐式加宽
            return;
        }
        if (srcType.IsReal())
            FailAt(line, col, std::string(what) + "：REAL 值不能直接赋给 " +
                                 TypeText(dstType) + "（需要 REAL_TO_* 显式转换）");
        if (srcType.IsStr())
            FailAt(line, col, std::string(what) + "：字符串不能赋给 " + TypeText(dstType));
        if (dstType.hasSub) Emit(kTrapRange, src, dst, "", IrValue(dstType.subLo),
                                 dstType.subHi);
        Emit(kSetVarToVar, dst, src);
    }

    // acc := 操作数（LD 的公共路径）
    void LoadIntoAcc(const Operand& o, bool negate, const char* what) {
        std::string v = ValueName(o);
        if (negate) {
            EmitInvert(Acc(), o.type, v, what);
            accType_[depth_] = o.type;
            return;
        }
        EmitAssign(Acc(), IlType(), v, o.type, what, o.line, o.col);
        accType_[depth_] = o.type;
    }

    // 取反（LDN/STN/NOT 共用；matiec 用 is_BOOL_compatible ? '!' : '~' 分流）。
    // 位串按声明宽度掩码异或；整型/实型/字符串按本项目的 NOT 规则报错（见文件头）。
    void EmitInvert(const std::string& dst, const IlType& t, const std::string& src,
                    const char* what) {
        if (!t.known || t.poly || t.IsBool()) {
            Emit(kNot, dst, src);
            return;
        }
        if (t.IsBitStr()) {
            const int bits = t.bits > 0 ? t.bits : 64;
            const long long mask = bits >= 64 ? -1LL : (1LL << bits) - 1;
            const std::string m = NewTemp();
            Emit(kSetVarToLit, m, "", "", IrValue(mask));
            Emit(kXor, dst, src, m);
            return;
        }
        FailAt(line_, Cur().col,
               std::string(what) + " 只适用于 BOOL 与位串类型（当前是 " + TypeText(t) +
                   "，需要 *_TO_* 转换或按位掩码）");
    }

    // 存值到操作数（ST/STN/输出回写共用）：字面量不是目标；含变量下标的访问链
    // 走 OP_ELEM_* + STORE（元素是字符串时先按元素容量截断，再整槽存）。
    void EmitStoreTo(const Operand& dst, const std::string& src, const IlType& srcType,
                     const char* what) {
        if (dst.k != Operand::K::Var)
            FailAt(dst.line, dst.col, std::string(what) + " 的目标必须是变量");
        if (!dst.access.hasVarIdx) {
            EmitAssign(dst.access.flat, dst.type, src, srcType, what, dst.line, dst.col);
            return;
        }
        std::string v = src;
        if (dst.type.IsStr()) {
            const std::string t = NewTemp();
            Emit(kStrAssign, t, v, "", IrValue(),
                 ir::PackStrAux(dst.type.strCap, dst.type.wide));
            v = t;
        }
        EmitElemSeq(dst.access);
        Emit(kElemStore, v);
    }

    // 条件类指令的"当前结果"必须是 BOOL（matiec 的 C_modifier/CN_modifier）。
    // 整型字面量（poly）放宽：IL 里 LD 1 之后接 S/R/JMPC 是常见写法。
    void RequireBoolCurrent(const char* what) {
        const IlType& t = accType_[depth_];
        if (t.known && !t.poly && !t.IsBool())
            FailAt(line_, Cur().col,
                   std::string(what) + " 的当前结果必须是 BOOL（当前是 " + TypeText(t) +
                       "）；先 LD 一个 BOOL 变量或用比较指令得到 0/1");
    }

    // ================= 指令 =================
    void ParseBody(bool inParen) {
        for (;;) {
            SkipSeps();
            if (At(TK::End)) return;
            if (inParen && AtPunct(")")) return;
            if (AtPunct(")")) FailHere("多余的 ')'");
            try {
                ParseStatement(inParen);
            } catch (const IlDiag& d) {
                out_.errors.push_back(IlError{d.line, d.col, d.msg});
                if (At(TK::End)) return;
                RecoverStatement();
            }
        }
    }

    void ParseStatement(bool inParen) {
        // 标签：matiec 的 label ':' 可与指令同行，也可独占一行
        if (Cur().kind == TK::Word && PeekPunct(1, ":")) {
            const Token lt = Cur();
            Advance();
            Advance();
            if (inParen)
                FailAt(lt.line, lt.col, "括号子表里不能定义标签（标签是段级跳转目标）");
            if (!labels_.emplace(Lower(lt.text), static_cast<int>(out_.ops.size())).second)
                FailAt(lt.line, lt.col, "重复标签 '" + lt.text + "'");
            if (Cur().kind != TK::Word) {
                if (Cur().kind != TK::Sep && !AtPunct(")") && !At(TK::End))
                    FailHere("标签 '" + lt.text + "' 后需要换行或一条指令");
                return;   // 孤标签
            }
        }
        const Token m = Cur();
        line_ = m.line;
        if (m.kind != TK::Word)
            FailHere("需要指令（当前是 '" + (m.kind == TK::Sep ? std::string("行尾")
                                                            : m.text) +
                     "'）");
        Advance();
        const std::string mn = m.text;
        // 转换族按**名字形状**认（`<A>_TO_<B>` / `ANY_TO_<B>` / `TO_<B>`），不是固定名单，
        // 所以这里先解析一次；下面"调用"那一段按解析结果分派到 EmitConvCall。
        st::StConvSpec convSpec;

        // ---- 装载 / 存储 ----
        if (IEquals(mn, "LD")) {
            LoadIntoAcc(ParsePlainOperand(), false, "LD");
        } else if (IEquals(mn, "LDN")) {
            LoadIntoAcc(ParsePlainOperand(), true, "LDN");
        } else if (IEquals(mn, "ST") || IEquals(mn, "STN")) {
            const bool neg = IEquals(mn, "STN");
            const Operand dst = ParsePlainOperand();
            if (neg) {
                RequireBoolOrBitCurrent(mn.c_str());
                const std::string t = NewTemp();
                EmitInvert(t, accType_[depth_], Acc(), mn.c_str());
                EmitStoreTo(dst, t, accType_[depth_], mn.c_str());
            } else {
                EmitStoreTo(dst, Acc(), accType_[depth_], mn.c_str());
            }
        } else if (IEquals(mn, "S") || IEquals(mn, "R")) {
            // 目标整体是 FB 实例 → CAL 语义（matiec 的 called_fb_declaration 判据）
            SetReset(ParsePlainOperand(true), IEquals(mn, "S"));
        } else if (IEquals(mn, "NOT")) {
            if (!At(TK::Sep) && !At(TK::End) && !AtPunct(")"))
                FailHere("NOT 不带操作数（IEC 未定义带操作数的 NOT）");
            EmitInvert(Acc(), accType_[depth_], Acc(), "NOT");
        }
        // ---- 逻辑 / 算术 / 比较 ----
        else if (IEquals(mn, "AND") || IEquals(mn, "&")) {
            BinaryLogic(kAnd, "AND", ParseExprOperand(), false);
        } else if (IEquals(mn, "ANDN") || IEquals(mn, "&N")) {
            BinaryLogic(kAnd, "ANDN", ParseExprOperand(), true);
        } else if (IEquals(mn, "OR")) {
            BinaryLogic(kOr, "OR", ParseExprOperand(), false);
        } else if (IEquals(mn, "ORN")) {
            BinaryLogic(kOr, "ORN", ParseExprOperand(), true);
        } else if (IEquals(mn, "XOR")) {
            BinaryLogic(kXor, "XOR", ParseExprOperand(), false);
        } else if (IEquals(mn, "XORN")) {
            BinaryLogic(kXor, "XORN", ParseExprOperand(), true);
        } else if (IEquals(mn, "ADD")) {
            BinaryArith(kAdd, "ADD", ParseExprOperand());
        } else if (IEquals(mn, "SUB")) {
            BinaryArith(kSub, "SUB", ParseExprOperand());
        } else if (IEquals(mn, "MUL")) {
            BinaryArith(kMul, "MUL", ParseExprOperand());
        } else if (IEquals(mn, "DIV")) {
            BinaryArith(kDiv, "DIV", ParseExprOperand());
        } else if (IEquals(mn, "MOD")) {
            BinaryArith(kMod, "MOD", ParseExprOperand());
        } else if (IEquals(mn, "GT") || IEquals(mn, "GE") || IEquals(mn, "EQ") ||
                   IEquals(mn, "LT") || IEquals(mn, "LE") || IEquals(mn, "NE")) {
            Compare(mn, ParseExprOperand());
        }
        // ---- 控制 ----
        else if (IEquals(mn, "JMP") || IEquals(mn, "JMPC") || IEquals(mn, "JMPCN")) {
            if (inParen)
                FailAt(m.line, m.col, mn + " 不能出现在括号子表里（子表里只有简单指令）");
            const Token lt = Cur();
            if (lt.kind != TK::Word) FailHere(mn + " 的操作数必须是标签名");
            Advance();
            if (lt.text.size() > 0 && lt.text[0] == '%')
                FailHere(mn + " 的操作数必须是标签名");
            const int op = IEquals(mn, "JMP") ? kJmp
                         : IEquals(mn, "JMPC") ? kJmpIfBitSet
                                               : kJmpIfBitClear;
            if (op != kJmp) {
                RequireBoolCurrent(mn.c_str());
                fixups_.push_back({Emit(op, Acc(), "", "", IrValue(-1)), Lower(lt.text),
                                   lt.line, lt.col});
            } else {
                fixups_.push_back({Emit(kJmp, "", "", "", IrValue(-1)), Lower(lt.text),
                                   lt.line, lt.col});
            }
        } else if (IEquals(mn, "RET") || IEquals(mn, "RETC") || IEquals(mn, "RETCN")) {
            if (inParen)
                FailAt(m.line, m.col, mn + " 不能出现在括号子表里（子表里只有简单指令）");
            if (IEquals(mn, "RET")) {
                Emit(kEndOfProgram);
            } else {
                RequireBoolCurrent(mn.c_str());
                // 体内 RET 必须可内联：以前编成 IF..END_IF 包 255，装载期把体内
                // 255 改写成"跳体末"的 JMP 后会越过 END_IF，ifDepth_ 净残留。改
                // 用条件跳转越过这一条 255（无 IF 配对）：RETC=位清零跳过返回，
                // RETCN=位置位跳过返回。独立段里 255 仍是"结束本段"，语义不变。
                const int skip =
                    Emit(IEquals(mn, "RETC") ? kJmpIfBitClear : kJmpIfBitSet,
                         Acc(), "", "", IrValue(-1));
                Emit(kEndOfProgram);
                out_.ops[skip].literal = IrValue(static_cast<long long>(out_.ops.size()));
            }
        }
        // ---- 调用 ----
        else if (IEquals(mn, "CAL") || IEquals(mn, "CALC") || IEquals(mn, "CALCN")) {
            if (inParen)
                FailAt(m.line, m.col, mn + " 不能出现在括号子表里（子表里只有简单指令）");
            const int cond = IEquals(mn, "CAL") ? 0
                           : IEquals(mn, "CALC") ? kIfBitSet
                                                 : kIfBitClear;
            if (cond != 0) RequireBoolCurrent(mn.c_str());
            const Operand inst = ParsePlainOperand(true);
            CheckCallableInstance(inst, mn.c_str());
            // OOP：CAL inst.M(...) —— 接收者的**静态类型**沿 EXTENDS 链解算到最派生
            // 的实现，发射成与其它调用完全同形的 ST_CALL（name1 = <类型>_<方法>、
            // name2 = 实例前缀）。装载期 StLink 把方法体里的 __self_<成员> 折回
            // <实例>_<成员>，于是类的实例状态被同一个实例的所有方法共享。
            // 注意顺序：".方法名" 的消费必须在实参表**之前**（ParsePlainOperand 在
            // 方法名处就停下了，此时的当前记号还是 '.'）。
            if (AtPunct(".") && Peek(1).kind == TK::Word) {
                const Token mt = Peek(1);
                Advance();   // '.'
                Advance();   // 方法名
                bool isAbstract = false;
                const StPouSignature* msig =
                    FindMethodImpl(inst.type.fb, mt.text, &isAbstract);
                if (msig == nullptr) {
                    if (isAbstract)
                        FailAt(mt.line, mt.col,
                               "方法 '" + inst.type.fb + "." + mt.text +
                                   "' 是 ABSTRACT 且没有具体实现（本实现的 OOP 为静态分派："
                                   "调用点必须在编译期找到具体实现，请在派生类里 OVERRIDE）");
                    FailAt(mt.line, mt.col, "FB '" + inst.type.fb +
                                                "'（含继承链）没有方法 '" + mt.text + "'");
                }
                std::vector<CallArg> args;
                if (AtPunct("(")) args = ParseArgList();
                EmitCallWithSig(cond, inst.access.flat, *msig, args, m.line, m.col);
            } else {
                std::vector<CallArg> args;
                if (AtPunct("(")) args = ParseArgList();
                EmitFbCall(cond, inst.access.flat, inst.type, args, m.line, m.col);
            }
        } else if (IEquals(mn, "S1") || IEquals(mn, "R1") || IEquals(mn, "CLK") ||
                   IEquals(mn, "CU") || IEquals(mn, "CD") || IEquals(mn, "PV") ||
                   IEquals(mn, "IN") || IEquals(mn, "PT") ||
                   // IEC 61131-3 第 3 版的标准引脚名也算隐式引脚：库里的
                   // SR/RS/CTU/CTD/CTUD/RTC 已按新名声明，IL 侧不认新名就会出现
                   // "库里明明有这个引脚、IL 里却说不是引脚"（老名仍保留 —— 它们
                   // 经 StLink 的别名通道绑到同一个槽）。
                   IEquals(mn, "SET1") || IEquals(mn, "RESET") ||
                   IEquals(mn, "SET") || IEquals(mn, "RESET1") ||
                   IEquals(mn, "LOAD") || IEquals(mn, "EN")) {
            // 隐式 FB 引脚（matiec 的 XXX_CAL_operator）：CAL 实例(引脚 := 累加器)
            const Operand inst = ParsePlainOperand(true);
            CheckCallableInstance(inst, mn.c_str());
            std::vector<CallArg> args(1);
            args[0].formal = Upper(mn);
            args[0].isAcc = true;
            args[0].line = m.line;
            args[0].col = m.col;
            EmitFbCall(0, inst.access.flat, inst.type, args, m.line, m.col);
        } else if (IsAddrFamilyName(mn)) {
            // 地址族（ADR/REF/LOC/DREF、BITADR/BYTEADR/…）要的是操作数的
            // **访问路径**而不是值，所以必须在"内建函数按值求值"那条分支之前
            // 接走 —— 否则实参先被求值成槽位，拿到的就不是变量名了。
            // 实参表两种写法都收（与下面的内建分支同一套）：括号形式与
            // 无括号的位置参数表。
            std::vector<CallArg> args;
            if (AtPunct("(")) {
                args = ParseArgList();
            } else if (!At(TK::Sep) && !At(TK::End) && !AtPunct(")")) {
                for (;;) {
                    CallArg a;
                    a.line = Cur().line;
                    a.col = Cur().col;
                    a.value = ParsePlainOperand();
                    args.push_back(std::move(a));
                    if (!AtPunct(",")) break;
                    Advance();
                    SkipSeps();
                }
            }
            EmitAddrFamily(mn, args, m.line, m.col);
        } else if (st::IsSharedBuiltinName(mn) || st::ParseIecConvName(mn, &convSpec)) {
            // 内建函数与转换族当指令用（matiec 的 function_name il_operand_list 与
            // il_formal_funct_call 两种写法都收）。**排在用户 POU 之前**：与 ST
            // 同一优先级 —— 但 ST 那条"POU 与内建同名"的点名不能漏，否则会出现
            // "这个 POU 只被 IL 调用，于是谁都不报错、用户的源码静默不生效"。
            if (FindSig(mn, StPouKind::Function) != nullptr ||
                FindSig(mn, StPouKind::FunctionBlock) != nullptr)
                FailAt(m.line, m.col, "POU '" + mn +
                                          "' 与内建函数同名，调用将按内建版本解析"
                                          "（请重命名 POU，否则改它的源码不会生效）");
            std::vector<CallArg> args;
            if (AtPunct("(")) {
                args = ParseArgList();
            } else if (!At(TK::Sep) && !At(TK::End) && !AtPunct(")")) {
                for (;;) {
                    CallArg a;
                    a.line = Cur().line;
                    a.col = Cur().col;
                    a.value = ParsePlainOperand();
                    args.push_back(std::move(a));
                    if (!AtPunct(",")) break;
                    Advance();
                    SkipSeps();
                }
            }
            // 转换名按**名字形状**认（<A>_TO_<B> / ANY_TO_<B> / TO_<B>），产码在共享单元
            if (st::ParseIecConvName(mn, &convSpec))
                EmitConvCall(convSpec, mn, args, m.line, m.col);
            else
                EmitBuiltinCall(mn, args, m.line, m.col);
        } else if (const StPouSignature* fs = FindSig(mn, StPouKind::Function)) {
            // il_formal_funct_call / function_name_no_clashes：函数名即指令
            std::vector<CallArg> args;
            if (AtPunct("(")) {
                args = ParseArgList();
            } else if (!At(TK::Sep) && !At(TK::End) && !AtPunct(")")) {
                // 无括号的位置参数表：MIN a, b（matiec 的 function_name il_operand_list）
                for (;;) {
                    CallArg a;
                    a.line = Cur().line;
                    a.col = Cur().col;
                    a.value = ParsePlainOperand();
                    args.push_back(std::move(a));
                    if (!AtPunct(",")) break;
                    Advance();
                    SkipSeps();
                }
            }
            EmitFunctionCall(*fs, args, m.line, m.col);
        } else {
            FailAt(m.line, m.col,
                   "未知指令 '" + mn +
                       "'（IL 指令表见 IEC 61131-3 表 73/74。标准函数已接到 IL 侧的"
                       "有 ABS/SQRT/MIN/MAX/LIMIT/SEL/GATE/MUX/SHL/SHR/ROL/ROR/"
                       "TRUNC/ROUND/CEIL/FLOOR/SIN/COS/TAN/ASIN/ACOS/ATAN/EXP/LN/LOG/"
                       "LEN/FIND/EXPT，字符串侧的 CONCAT/LEFT/RIGHT/MID/INSERT/"
                       "DELETE/REPLACE 也算完放累加器，转换族 <A>_TO_<B> / ANY_TO_<B> / "
                       "TO_<B>（含 BCD 那一组与枚举那一支）同样可用，地址族 "
                       "ADR/REF/LOC/DREF 与 BITADR/BYTEADR/WORDADR/DWORDADR/LWORDADR "
                       "也已接通）");
        }
        RequireStatementEnd();
    }

    // STN 的当前结果：BOOL 或位串（matiec 用 is_BOOL_compatible 分流 ! / ~）
    void RequireBoolOrBitCurrent(const char* what) {
        const IlType& t = accType_[depth_];
        if (t.known && !t.poly && !t.IsBool() && !t.IsBitStr())
            FailAt(line_, Cur().col, std::string(what) + " 只适用于 BOOL 与位串类型（当前是 " +
                                         TypeText(t) + "）");
    }

    // S/R：目标是 FB 实例 → CAL 语义（matiec 的 called_fb_declaration 判据）；
    // 否则是置位/复位：IF 当前 THEN 目标 := 1/0（matiec 的 C_modifier + 常量赋值）。
    void SetReset(const Operand& o, bool set) {
        if (o.k == Operand::K::Var && !o.access.hasVarIdx && o.type.IsFb()) {
            RequireBoolCurrent(set ? "S" : "R");
            std::vector<CallArg> args(1);
            args[0].formal = set ? "S" : "R";
            args[0].isAcc = true;
            EmitFbCall(0, o.access.flat, o.type, args, o.line, o.col);
            return;
        }
        if (o.k != Operand::K::Var)
            FailAt(o.line, o.col, std::string(set ? "S" : "R") + " 的目标必须是变量");
        RequireBoolCurrent(set ? "S" : "R");
        Emit(set ? kIfBitSet : kIfBitClear, Acc());
        // 目标类型决定写的常量形态：BOOL → 0/1；位串/整型同样写 0/1（本模型整型
        // 就是 int64，matiec 的 <T>_LITERAL(1) 在 C 侧才需要按宽度区分）
        const std::string one = NewTemp();
        Emit(kSetVarToLit, one, "", "", IrValue(set ? 1 : 0));
        EmitStoreTo(o, one, o.type.known ? o.type : BoolType(), set ? "S" : "R");
        Emit(kEndIf);
    }

    void CheckCallableInstance(const Operand& inst, const char* what) {
        if (inst.k != Operand::K::Var || inst.access.hasVarIdx || !inst.access.pieces.empty())
            FailAt(inst.line, inst.col,
                   std::string(what) + " 的操作数必须是 FUNCTION_BLOCK 实例变量");
        if (inst.type.fb.empty())
            FailAt(inst.line, inst.col,
                   std::string(what) + " 的操作数 '" + inst.access.flat +
                       "' 不是 FUNCTION_BLOCK 实例（类型为 " + TypeText(inst.type) + "）");
    }

    // ---- 逻辑运算：AND/OR/XOR（N 变体先把右操作数取反）----
    void BinaryLogic(int op, const char* what, const Operand& o, bool negate) {
        const IlType l = accType_[depth_];
        const IlType r = o.type;
        auto anyBit = [](const IlType& t) {
            return !t.known || t.poly || t.IsBool() || t.IsBitStr();
        };
        if (!anyBit(l))
            FailAt(line_, o.col,
                   std::string(what) + " 只适用于 BOOL 与位串类型（当前结果是 " +
                       TypeText(l) + "；需要 *_TO_* 转换）");
        if (!anyBit(r))
            FailAt(o.line, o.col, std::string(what) + " 只适用于 BOOL 与位串类型（操作数是 " +
                                      TypeText(r) + "；需要 *_TO_* 转换）");
        std::string v = ValueName(o);
        if (negate) {
            const std::string t = NewTemp();
            EmitInvert(t, r, v, what);
            v = t;
        }
        Emit(op, Acc(), Acc(), v);
        accType_[depth_] = l.known && !l.poly ? l : r;
    }

    // ---- 算术：按"任一侧实型"分流到浮点 Op；字符串只有 + （连接）----
    void BinaryArith(int op, const char* what, const Operand& o) {
        const IlType l = accType_[depth_];
        const IlType r = o.type;
        if (l.IsStr() || r.IsStr()) {
            if (op != kAdd)
                FailAt(line_, o.col, std::string(what) + " 不支持字符串操作数");
            if (!l.IsStr() || !r.IsStr())
                FailAt(line_, o.col, "字符串与数值不能相加（需要 TO_STRING / STR_TO_* 转换）");
            if (l.wide != r.wide)
                FailAt(line_, o.col, "STRING 与 WSTRING 不能相加（形态不同，需要显式转码）");
            const std::string v = ValueName(o);
            Emit(kStrCat, Acc(), Acc(), v, IrValue(), ir::PackStrAux(l.strCap, l.wide));
            accType_[depth_] = l;
            return;
        }
        if (l.IsReal() || r.IsReal()) {
            if (op == kMod)
                FailAt(line_, o.col, "MOD 不支持实型（REAL/LREAL）操作数（IEC 61131-3 仅允许整数）");
            const std::string a = RealizeAcc();
            const std::string b = RealName(o);
            const int fop = op == kAdd ? kFAdd
                           : op == kSub ? kFSub
                           : op == kMul ? kFMul
                                        : kFDiv;
            Emit(fop, Acc(), a, b);
            accType_[depth_] = RealType();
            return;
        }
        const std::string v = ValueName(o);
        Emit(op, Acc(), Acc(), v);
        accType_[depth_] = l.known && !l.poly ? l : r;
    }

    // ---- 比较：结果 0/1 存回累加器（matiec 的 CMP_operator 写 BOOL 结果）----
    void Compare(const std::string& mn, const Operand& o) {
        const IlType l = accType_[depth_];
        const IlType r = o.type;
        const bool str = l.IsStr() || r.IsStr();
        const bool real = l.IsReal() || r.IsReal();
        if (str && (real || !l.IsStr() || !r.IsStr()))
            FailAt(line_, o.col, "字符串比较的两侧都必须是字符串（当前与 " + TypeText(r) +
                                     " 比较）");
        if (str && l.wide != r.wide)
            FailAt(line_, o.col, "STRING 与 WSTRING 不能直接比较（形态不同）");
        // 比较结果要写回累加器，而下面的写法会先往累加器里放结果初值（GT/LT 放 0、
        // GE/LE 放 1）—— 左侧比较量必须先冻结到临时槽，否则比的是刚写进去的初值。
        const std::string a = FrozenAcc(l, real);
        const std::string b = real ? RealName(o) : ValueName(o);
        const bool isEq = IEquals(mn, "EQ");
        const bool isNe = IEquals(mn, "NE");
        if (isEq || isNe) {
            const int cop = str ? kIfStrEq : (real ? kIfFEqVar : kIfVarEqVar);
            Emit(kSetVarToLit, Acc(), "", "", IrValue(0));
            Emit(cop, a, b);
            Emit(kSetVarToLit, Acc(), "", "", IrValue(1));
            Emit(kEndIf);
            if (isNe) Emit(kNot, Acc(), Acc());
        } else {
            // LT/LE/GT/GE 都归到"x > y"一条 IF（IR 只有 GT 形式的比较）：
            //   LT: b > a        GT: a > b        LE: !(a > b)     GE: !(b > a)
            const bool gtFirst = IEquals(mn, "GT") || IEquals(mn, "LE");
            const bool invert = IEquals(mn, "LE") || IEquals(mn, "GE");
            const std::string x = gtFirst ? a : b;
            const std::string y = gtFirst ? b : a;
            const int cop = str ? kIfStrLess : (real ? kIfFGrtVar : kIfVarGrtVar);
            if (str) {
                // 串只有 "<"：x > y 写成 y < x
                Emit(kSetVarToLit, Acc(), "", "", IrValue(invert ? 1 : 0));
                Emit(kIfStrLess, y, x);
                Emit(kSetVarToLit, Acc(), "", "", IrValue(invert ? 0 : 1));
                Emit(kEndIf);
            } else {
                Emit(kSetVarToLit, Acc(), "", "", IrValue(invert ? 1 : 0));
                Emit(cop, x, y);
                Emit(kSetVarToLit, Acc(), "", "", IrValue(invert ? 0 : 1));
                Emit(kEndIf);
            }
        }
        accType_[depth_] = BoolType();
    }

    // ================= 调用 =================
    struct CallArg {
        std::string formal;    // 空 = 位置实参
        bool isOutput = false; // '=>'
        bool negOut = false;   // NOT pin => var
        bool isAcc = false;    // 实参就是累加器（隐式引脚/S/R）
        Operand value;
        int line = 0, col = 0;
    };

    std::vector<CallArg> ParseArgList() {
        std::vector<CallArg> args;
        ExpectPunct("(", "实参表");
        SkipSeps();
        if (AtPunct(")")) {
            Advance();
            return args;
        }
        for (;;) {
            CallArg a;
            a.line = Cur().line;
            a.col = Cur().col;
            // NOT pin => var（matiec 的 il_assign_out_operator 带可选 NOT；
            // matiec 自己把 NOT 静默忽略，这里实现它）
            if (Cur().kind == TK::Word && IEquals(Cur().text, "NOT") &&
                Peek(1).kind == TK::Word && PeekPunct(2, "=>")) {
                a.negOut = true;
                Advance();
            }
            if (Cur().kind == TK::Word && PeekPunct(1, ":=")) {
                a.formal = Cur().text;
                Advance();
                Advance();
                a.value = ParsePlainOperand();
            } else if (Cur().kind == TK::Word && PeekPunct(1, "=>")) {
                a.formal = Cur().text;
                Advance();
                Advance();
                a.isOutput = true;
                a.value = ParsePlainOperand();
            } else {
                if (a.negOut) FailHere("NOT 只能用在 'pin => 变量' 的输出绑定上");
                a.value = ParsePlainOperand();
            }
            args.push_back(std::move(a));
            SkipSeps();
            if (AtPunct(",")) {
                Advance();
                SkipSeps();
                continue;
            }
            break;
        }
        ExpectPunct(")", "实参表");
        return args;
    }

    const StParamInfo* FindParam(const std::vector<StParamInfo>& l, const std::string& n) {
        for (const auto& p : l)
            if (SameName(p.name, n)) return &p;
        return nullptr;
    }
    // 实参绑定：形状与 StCodegen::EmitCallStmt 同口径（位置实参只对 FUNCTION 的
    // 形参域有意义；FB 位置实参按 matiec 的 inputs→outputs→inOuts 顺序，EN/ENO 不占位）
    void BindFbArg(const StPouSignature& sig, const StParamInfo& p, CallArg& a,
                   std::vector<std::pair<std::string, std::string>>& pairs,
                   std::vector<std::tuple<std::string, Operand, const StParamInfo*>>& posts,
                   const char* what) {
        const bool isOut = FindParam(sig.outputs, p.name) != nullptr;
        const bool isInOut = FindParam(sig.inOuts, p.name) != nullptr;
        if (a.isOutput) {
            if (!isOut)
                FailAt(a.line, a.col, std::string(what) + "：形参 '" + p.name +
                                        "' 不是 VAR_OUTPUT，不能用 '=>' 绑定");
            const std::string tmp = NewTemp();
            pairs.emplace_back(p.name, tmp);
            posts.emplace_back(tmp, a.value, &p);
            return;
        }
        if (isOut)
            FailAt(a.line, a.col, std::string(what) + "：形参 '" + p.name +
                                    "' 是 VAR_OUTPUT，只能用 '=>' 绑到变量读出");
        std::string v;
        if (a.isAcc) v = Acc();
        else v = ValueName(a.value);
        pairs.emplace_back(p.name, v);
        (void)isInOut;
    }

    void EmitFbCall(int condOp, const std::string& instName, const IlType& instType,
                    std::vector<CallArg>& args, int line, int col) {
        const StPouSignature* sig = FindSig(instType.fb, StPouKind::FunctionBlock);
        if (sig == nullptr)
            FailAt(line, col,
                   ctx_.catalog == nullptr
                       ? "缺少 POU 签名表，无法解析 CAL 的形参与被调 POU"
                       : ("FUNCTION_BLOCK '" + instType.fb +
                          "' 没有可调用的编译产物（未定义或只有声明）"));
        EmitCallWithSig(condOp, instName, *sig, args, line, col);
    }

    // 调用的一条共用尾巴：被调签名 + name2（实例前缀）已定，剩下的只有实参对位与
    // 发射。FB 实例调用与方法调用（OOP）走同一条 —— 两者的形参域都是
    // VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT，产出的 ST_CALL 也完全同形。
    void EmitCallWithSig(int condOp, const std::string& instName, const StPouSignature& sigRef,
                         std::vector<CallArg>& args, int line, int col) {
        const StPouSignature* sig = &sigRef;
        std::vector<std::pair<std::string, std::string>> pairs;
        std::vector<std::tuple<std::string, Operand, const StParamInfo*>> posts;
        if (!args.empty()) {
            if (args[0].formal.empty() && !args[0].isAcc) {
                std::vector<const StParamInfo*> order;
                for (const auto& p : sig->inputs)
                    if (!IsEnEno(p.name)) order.push_back(&p);
                for (const auto& p : sig->outputs) order.push_back(&p);
                for (const auto& p : sig->inOuts) order.push_back(&p);
                if (args.size() > order.size())
                    FailAt(line, col, "位置实参给多了：'" + sig->name + "' 只有 " +
                                          std::to_string(order.size()) +
                                          " 个形参（EN/ENO 不占位置）");
                for (size_t i = 0; i < args.size(); ++i) {
                    // 首个是位置实参，后面再写 '形参 := 实参' 就成了混用：不拦的话
                    // 命名会被无声丢掉，实参按顺序绑到另一个形参上
                    if (i > 0 && !args[i].formal.empty())
                        FailAt(args[i].line, args[i].col,
                               "位置实参与命名实参不能混用（FB 调用请全部写成 形参 := 实参）");
                    if (i > 0 && args[i].isAcc)
                        FailAt(args[i].line, args[i].col,
                               "隐式引脚不能与位置实参混用");
                    BindFbArg(*sig, *order[i], args[i], pairs, posts, "CAL");
                }
            } else {
                for (auto& a : args) {
                    if (a.isAcc) continue;   // 隐式引脚：形参名已在 formal 里
                    if (a.formal.empty())
                        FailAt(a.line, a.col,
                               "位置实参与命名实参不能混用（FB 调用请全部写成 形参 := 实参）");
                    const StParamInfo* p = FindParam(sig->inputs, a.formal);
                    if (p == nullptr) p = FindParam(sig->outputs, a.formal);
                    if (p == nullptr) p = FindParam(sig->inOuts, a.formal);
                    if (p == nullptr)
                        FailAt(a.line, a.col, "FUNCTION_BLOCK '" + sig->name + "' 没有形参 '" +
                                                  a.formal + "'（名字不区分大小写）");
                    BindFbArg(*sig, *p, a, pairs, posts, "CAL");
                }
                // 隐式引脚的实参就是累加器
                for (auto& a : args)
                    if (a.isAcc) pairs.emplace_back(a.formal, Acc());
            }
        }
        if (condOp != 0) Emit(condOp, Acc());
        EmitStCall(sig->name, instName, pairs);
        for (const auto& [tmp, dst, p] : posts) {
            const IlType pt = p != nullptr ? ParamType(*p) : IlType();
            std::string v = tmp;
            if (!dst.access.hasVarIdx && dst.type.IsFb())
                FailAt(dst.line, dst.col, "输出不能写回 FUNCTION_BLOCK 实例整体");
            EmitStoreTo(dst, v, pt, "输出回写");
        }
        if (condOp != 0) Emit(kEndIf);
    }

    // 内建函数调用。lowering 在 stengine 的共享单元里，这里只填宿主：
    // "第 i 个实参是什么形态 / 求值到指定形态落在哪个槽 / Op 发到哪 / 错误报在哪"。
    // 把一条"函数名当指令用"的实参按形参表对好位。内建函数与转换族**共用这一份**
    // 绑定：表只有 StParser 那一张（唯一事实源是 matiec 的 VAR_INPUT 声明），位置与
    // 命名混用、形参名写错、同一形参给两次、个数不符都要报错，与 ST 的
    // ResolveNamedBuiltinArgs 同口径。两条路各绑一遍，就会出现"同一个 `IN1 :=` 写法
    // 在两种指令里一个过一个不过"。
    std::vector<Operand> BindCallArgs(const std::string& mn, std::vector<CallArg>& raw,
                                      int line, int col) {
        bool anyNamed = false, anyPos = false;
        for (const auto& a : raw) {
            if (a.isOutput)
                FailAt(a.line, a.col, "内建函数 '" + mn + "' 没有输出形参，不能用 '=>' 绑定");
            if (!a.formal.empty()) anyNamed = true;
            else anyPos = true;
        }
        if (anyNamed && anyPos)
            FailAt(line, col, "内建函数 '" + mn +
                                  "' 的实参不能位置与命名混用（全部写成 形参名 := 实参）");
        std::vector<Operand> args(raw.size());
        if (anyNamed) {
            std::vector<std::string> formals;
            if (!st::BuiltinCallFormals(mn, raw.size(), &formals))
                FailAt(line, col, "内部错误：内建函数 '" + mn +
                                      "' 的形参名没登记（请补 StParser.cpp 的 "
                                      "StBuiltinCallFormals）");
            if (formals.size() != raw.size())
                FailAt(line, col, mn + " 的实参个数不对：形参是 " +
                                          std::to_string(formals.size()) + " 个，收到 " +
                                          std::to_string(raw.size()) + " 个");
            std::vector<bool> used(formals.size(), false);
            for (const auto& a : raw) {
                std::size_t idx = formals.size();
                for (std::size_t j = 0; j < formals.size(); ++j)
                    if (SameName(formals[j], a.formal)) { idx = j; break; }
                if (idx == formals.size()) {
                    std::string avail;
                    for (const std::string& f : formals)
                        avail += (avail.empty() ? std::string() : ", ") + f;
                    FailAt(a.line, a.col,
                           mn + " 没有形参 '" + a.formal + "'（可用：" + avail + "）");
                }
                if (used[idx])
                    FailAt(a.line, a.col, mn + " 的形参 '" + formals[idx] + "' 给了两次");
                used[idx] = true;
                args[idx] = a.value;
            }
        } else {
            for (std::size_t i = 0; i < raw.size(); ++i) args[i] = raw[i].value;
        }
        return args;
    }

    // 宿主适配器：把"这条指令的实参"翻译成共享 lowering 要的查询与动作。内建函数与
    // 转换族共用一份 —— 两张适配器迟早会在"同一个操作数是什么类型"上给出不同答案，
    // 那正是 §27.15 立这一层时要消灭的东西。
    // 实参下标守卫。做成成员而不是局部 lambda：宿主适配器要把这些查询
    // **返回**给调用方再用，捕获了本帧局部对象的闭包在返回后就是悬垂引用。
    const Operand& ArgAt(const std::vector<Operand>& args, std::size_t i) {
        if (i >= args.size()) FailHere("内部错误：内建函数实参下标越界");
        return args[i];
    }

    st::StBuiltinOps MakeBuiltinHostOps(const std::vector<Operand>& args, int line, int col) {
        st::StBuiltinOps ops;
        ops.argForm = [this, &args, line, col](std::size_t i) -> st::StBuiltinOps::Form {
            const Operand& o = ArgAt(args, i);
            if (o.k == Operand::K::Str || o.type.IsStr()) return st::StBuiltinOps::Str;
            if (o.k == Operand::K::Real || o.type.IsReal()) return st::StBuiltinOps::Real;
            return st::StBuiltinOps::Int;
        };
        ops.argWide = [this, &args, line, col](std::size_t i) { return ArgAt(args, i).type.wide; };
        // 编译期常量整数实参：IL 的整数文字量（K::Int，含枚举值）就是常量，变量不是。
        // EXPT 的整数幂路径按指数的**值**展开成逐次乘法，所以只有这条能过。
        ops.constInt = [this, &args, line, col](std::size_t i, long long* v) {
            const Operand& o = ArgAt(args, i);
            if (o.k != Operand::K::Int) return false;
            *v = o.ival;
            return true;
        };
        ops.constReal = [this, &args, line, col](std::size_t i, double* v) {
            const Operand& o = ArgAt(args, i);
            if (o.k != Operand::K::Real) return false;
            *v = o.rval;
            return true;
        };
        // 实参的类型身份。与 ST 的 TypeOfExpr 同口径是这里的重点：
        //  - 整数文字量（含 `WORD#16#1234` 这类带前缀的）算**未标注** —— ST 那边
        //    字面量也不带类型身份，具名转换的"实参声明必须是 WORD"这条检查对字面量
        //    一律放行；这边要是报成 WORD，同一条指令两种语言结论就不同了；
        //  - TRUE/FALSE 与日期时间字面量带身份（BOOL/TIME/…），ST 同理；
        //  - 裸枚举值带的是**那个枚举**的名字。
        ops.argType = [this, &args, line, col](std::size_t i) -> st::StArgType {
            const Operand& o = ArgAt(args, i);
            st::StArgType a;
            if (o.k == Operand::K::Real) {
                a.name = "REAL";
                a.basic = StBasicType::Real;
                return a;
            }
            if (o.k == Operand::K::Str) {
                const StBasicType b = o.type.wide ? StBasicType::Wstring
                                                  : StBasicType::String;
                if (const StBasicTypeInfo* bi = StFindBasic(b)) a.name = bi->name;
                a.basic = b;
                return a;
            }
            if (o.k == Operand::K::Int) {
                if (o.type.isEnum) { a.name = o.type.named; return a; }
                if (o.type.known && (o.type.IsBool() || StIsTimeFamily(o.type.basic))) {
                    a.basic = o.type.basic;
                    if (const StBasicTypeInfo* bi = StFindBasic(o.type.basic))
                        a.name = bi->name;
                    else
                        a.name = o.type.text;
                    return a;
                }
                return a;   // 其余整数字面量：未标注
            }
            if (!o.type.known || o.type.poly) return a;
            if (o.type.isEnum || !o.type.named.empty()) { a.name = o.type.named; return a; }
            a.basic = o.type.basic;
            if (const StBasicTypeInfo* bi = StFindBasic(o.type.basic)) a.name = bi->name;
            return a;
        };
        // 类型名 → 枚举表：转换族 `<E>_TO_INT` / `INT_TO_<E>` 那一支要的就是这张表。
        // 与 ST 侧的 EnumLookup 同一套走法（大小写不敏感、允许别名链指向枚举）。
        ops.enumShape = [this, &args, line, col](const std::string& tn, st::StEnumShape* out) -> bool {
            if (ctx_.types == nullptr || tn.empty()) return false;
            std::string cur = tn;
            for (int hop = 0; hop < 8; ++hop) {
                const auto ei = FindKeyCI(ctx_.types->enums, cur);
                if (ei != ctx_.types->enums.end()) {
                    out->values = ei->second;
                    out->canonName = ei->first;
                    return true;
                }
                const auto ai = FindKeyCI(ctx_.types->aliases, cur);
                if (ai == ctx_.types->aliases.end()) return false;
                cur = ai->second.type;
            }
            return false;
        };
        ops.argSlot = [this, &args, line, col](std::size_t i, st::StBuiltinOps::Form f) {
            const Operand& o = ArgAt(args, i);
            // 实型上下文里整型自动 ITOR 加宽（与 IL 自己的算术指令同一条路）
            return f == st::StBuiltinOps::Real ? RealName(o) : ValueName(o);
        };
        ops.requireBool = [this, &args, line, col](std::size_t i, const char* what) {
            const Operand& o = ArgAt(args, i);
            if (o.type.known && !o.type.poly && !o.type.IsBool())
                FailAt(o.line, o.col, std::string(what) + " 必须是 BOOL，收到 " +
                                          TypeText(o.type) + "（IEC 不做真值转换）");
        };
        ops.newTemp = [this, &args, line, col]() { return NewTemp(); };
        ops.emit = [this, &args, line, col](int op, const std::string& n1, const std::string& n2,
                       const std::string& n3, const IrValue& lit, long long aux) {
            return static_cast<long long>(Emit(op, n1, n2, n3, lit, aux));
        };
        ops.here = [this, &args, line, col]() { return static_cast<long long>(out_.ops.size()); };
        ops.fixup = [this, &args, line, col](long long atIdx, long long target) {
            if (atIdx < 0 || static_cast<std::size_t>(atIdx) >= out_.ops.size())
                FailHere("内部错误：内建函数的跳转回填下标越界");
            out_.ops[static_cast<std::size_t>(atIdx)].literal = IrValue(target);
        };
        ops.fail = [this, &args, line, col](const std::string& msg) { FailAt(line, col, msg); };
        ops.failArg = [this, &args, line, col](std::size_t i, const std::string& msg) {
            const Operand& o = ArgAt(args, i);
            FailAt(o.line ? o.line : line, o.col ? o.col : col, msg);
        };
        // IL 的累加器形态由结果类型跟着实参/目标定，所以这里"字符串槽的结果"是
        // 可以接受的：CONCAT/LEFT/… 算完就放在累加器里，`ST` 到 STRING 目标。
        ops.resultIsString = true;
        return ops;
    }

    void EmitBuiltinCall(const std::string& mn, std::vector<CallArg>& raw, int line,
                         int col) {
        std::vector<Operand> args = BindCallArgs(mn, raw, line, col);
        st::StBuiltinOps ops = MakeBuiltinHostOps(args, line, col);

        std::string res;
        if (!st::EmitSharedBuiltin(mn, args.size(), ops, res))
            FailAt(line, col, "内部错误：内建函数 '" + mn +
                                  "' 在名单里却没有产码分支（名单与分支必须成对）");
        // 结果落到累加器：IL 的指令语义就是"算完放在累加器里"。目标不带类型信息，
        // 走 EmitAssign 的"按源形态原样存"那条路径 —— 与 LD 装载累加器同一条，
        // REAL/字符串不会被整数视图截断。
        const IlType rt = BuiltinResultType(mn, args);
        EmitAssign(Acc(), IlType(), res, rt, mn.c_str(), line, col);
        accType_[depth_] = rt;
    }

    // ---- 地址族：ADR / REF / LOC / DREF / BITADR·BYTEADR·… ----
    // 与其它内建函数的根本差别：它们要的是操作数的**访问路径**而不是值。
    // 共享 lowering（EmitSharedBuiltin）只处理"值 → 值"的形态，所以这一族在
    // IL 侧自己发射。判据与报错**逐条对齐 ST 侧的 EmitCall** —— 同一段源码在
    // 两种语言里必须给出同样的结论，否则"ST 里编得过、IL 里报错"就又回来了。
    //
    // 为什么不并进共享层：ST 那边拿的是 AccessPath（带 hasBit/bit、结构体展开后
    // 的平面名），IL 这边拿的是 Access（带 pieces/hasVarIdx、FB 的扁平名），两套
    // 中间表示不同；硬并只会把两边的报错文案揉成一团，还会丢掉各自的定位信息。
    bool IsAddrFamilyName(const std::string& mn) const {
        const std::string up = Upper(mn);
        return up == "ADR" || up == "REF" || up == "LOC" || up == "DREF" ||
               up == "BITADR" || up == "BYTEADR" || up == "WORDADR" ||
               up == "DWORDADR" || up == "LWORDADR";
    }

    void EmitAddrFamily(const std::string& mn, const std::vector<CallArg>& raw, int line,
                        int col) {
        const std::string up = Upper(mn);
        const auto oneVarArg = [&]() -> const Operand& {
            if (raw.size() != 1) FailAt(line, col, up + " 需要 1 个实参");
            if (raw[0].isAcc)
                FailAt(line, col, up + " 的参数必须是变量（不能是累加器）");
            if (raw[0].value.k != Operand::K::Var)
                FailAt(line, col, up + " 的参数必须是变量或直接寻址单元");
            return raw[0].value;
        };

        // 取地址：ADR / REF / LOC 三者同义。IEC 说 LOC 取的是实例内地址，而本项目
        // 里"地址"就是槽编号+1（见 IrInterpreter::SlotOf），与 ADR/REF 同一表示。
        // 直接寻址单元不给槽地址 —— 它的地址是字节映像里的格号，拿槽号去解引用
        // 会读到无关的槽（与 ST 侧同一条判据）。
        if (up == "ADR" || up == "REF" || up == "LOC") {
            const Operand& o = oneVarArg();
            if (!o.access.base.empty() && o.access.base[0] == '%')
                FailAt(line, col, up + " 不能作用于直接寻址单元 '" + o.access.flat +
                                     "'（它的地址就是字节映像里的格号，请用 "
                                     "BYTEADR/WORDADR/DWORDADR/LWORDADR/BITADR）");
            if (o.access.hasVarIdx)
                FailAt(line, col, up + " 不支持含变量下标的访问链");
            const std::string tmp = NewTemp();
            Emit(kPtrOf, tmp, o.access.flat);
            // 结果是指针。累加器不标指针类型（IL 也没有指针运算），赋值给
            // REF_TO 变量时由声明侧收下 —— 与 ST 侧 TypeOfExpr 给 ADR 返回
            // 未标注类型是同一条口径。
            EmitAssign(Acc(), IlType(), tmp, IlType(), up.c_str(), line, col);
            accType_[depth_] = IlType();
            return;
        }

        // DREF(p)：函数式解引用，与 ST 的 p^ 同义（IL 里没有 ^ 后缀写法）。
        if (up == "DREF") {
            const Operand& o = oneVarArg();
            if (o.access.hasVarIdx)
                FailAt(line, col, "DREF 不支持含变量下标的访问链");
            if (!o.type.IsPointer())
                FailAt(line, col, "DREF 的参数 '" + o.access.flat +
                                      "' 不是指针/引用类型" +
                                      (o.type.known ? "（" + TypeText(o.type) + "）"
                                                    : std::string()) +
                                      " —— 解引用需要声明成 REF_TO / POINTER TO 的"
                                      "变量；IL 里没有 p^ 后缀，只能用 DREF");
            const std::string tmp = NewTemp();
            Emit(kDerefLoad, tmp, o.access.flat);
            const IlType rt = o.type.DerefOnce();
            EmitAssign(Acc(), IlType(), tmp, rt, up.c_str(), line, col);
            accType_[depth_] = rt;
            return;
        }

        // 地址分量（IEC 的 BITADR/BYTEADR/…）：直接地址在编译期就是完整的
        // (区, 字节, 位) 信息，所以值直接折成字面量，不需要运行期支持。
        // 区号不进地址值 —— 三个区是彼此独立的地址空间，跨区比较地址没有意义。
        const bool bitFn = (up == "BITADR");
        const int wantBytes = up == "BYTEADR" ? 1 : up == "WORDADR" ? 2
                            : up == "DWORDADR" ? 4 : up == "LWORDADR" ? 8 : 0;
        if (!bitFn && wantBytes == 0)
            FailAt(line, col, "内部错误：地址族 '" + mn + "' 没有产码分支");
        const Operand& o = oneVarArg();
        const std::string& an = o.access.flat;
        if (an.empty() || an[0] != '%')
            FailAt(line, col, up + " 只适用于直接寻址单元（%I*/%Q*/%M*）——"
                                  "工程内的普通变量没有字节地址（ADR/LOC 给的是变量"
                                  "槽号）；IL 里也没有变量上的位访问写法，位号请对 "
                                  "%MXm.n 取");
        const DirectAddr d = ParseDirectAddr(an);
        if (!d.ok)
            FailAt(line, col, up + " 的参数 '" + an + "' 不是合法的直接地址");
        long long value = 0;
        if (bitFn) {
            if (!d.hasBit)
                FailAt(line, col, "BITADR 需要位寻址对象（如 %MX5.3），'" + an +
                                      "' 没有位分量");
            value = d.bit;
        } else if (wantBytes != 1 && !d.isBit()) {
            FailAt(line, col, up + " 的实参必须是位寻址对象（%X 形态或带 .n 的直接"
                                   "地址），因为按 " + std::to_string(wantBytes) +
                                       " 字节为单位的地址只能对位说");
        } else if (wantBytes != 1) {
            const long long bb = d.bitByte();
            if (bb % wantBytes != 0)
                FailAt(line, col, up + " 要求 " + std::to_string(wantBytes) +
                                       " 字节对齐，而 '" + an + "' 落在字节 " +
                                       std::to_string(bb) + " 上");
            value = bb / wantBytes;
        } else {
            value = d.isBit() ? d.bitByte() : d.byte;
        }
        const std::string tmp = NewTemp();
        Emit(kSetVarToLit, tmp, "", "", IrValue(value));
        const IlType rt = MakeBasic(StBasicType::Dint, "DINT");
        EmitAssign(Acc(), IlType(), tmp, rt, up.c_str(), line, col);
        accType_[depth_] = rt;
    }

    // 转换族当指令用（`INT_TO_REAL(x)` / `TO_STRING(k)` / BCD 那一组 / 枚举那一支）。
    // 产码与判据全在共享单元（StCodegen.cpp 的 EmitSharedConversion）：具名形式的
    // 实参类型一致性、常量折叠与编译期越界、受检转换的运行期陷阱、BCD 的宽度归一化、
    // 字符串与日期时间的两侧、枚举的比较链与 ENO 故障 —— 一条都不在这里重写。
    void EmitConvCall(const st::StConvSpec& cs, const std::string& mn,
                      std::vector<CallArg>& raw, int line, int col) {
        std::vector<Operand> args = BindCallArgs(mn, raw, line, col);
        st::StBuiltinOps ops = MakeBuiltinHostOps(args, line, col);
        std::string res;
        if (!st::EmitSharedConversion(cs, mn, args.size(), ops, res))
            FailAt(line, col, "内部错误：转换名 '" + mn +
                                  "' 两侧都判过了却没有产码分支");
        const IlType rt = ResolveTypeText(st::IecConvTargetName(cs));
        EmitAssign(Acc(), IlType(), res, rt, mn.c_str(), line, col);
        accType_[depth_] = rt;

    }

    // 内建函数调用后的累加器形态。判据**抄 ST 侧的 TypeOfExpr**（同一批函数在两种
    // 语言里必须给同一个结果类型，否则"ST 里编得过、IL 里同一条赋值报错"）：
    //   实→整的（TRUNC 族）与返回整数的（LEN/FIND）定成 INT；字符串重载按实参宽窄
    //   定 STRING/WSTRING；任一实参是实型定成 REAL；其余跟着第一个带类型的实参
    //   （位串/整型的宽度要留住，SHL 的结果按它）。
    static IlType BuiltinResultType(const std::string& mn, const std::vector<Operand>& args) {
        std::string up;
        for (char c : mn) up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (up == "TRUNC" || up == "ROUND" || up == "CEIL" || up == "FLOOR" ||
            up == "LEN" || up == "FIND")
            return MakeBasic(StBasicType::Int, "INT");
        bool anyStr = false, anyWide = false, anyReal = false;
        IlType firstTyped;
        long long cap = 0;
        for (const auto& o : args) {
            const IlType& t = o.type;
            if ((o.k == Operand::K::Str || t.IsStr()) && !anyStr) {
                anyStr = true;
                anyWide = t.wide;
                cap = t.strCap;
            }
            if (o.k == Operand::K::Real || t.IsReal()) anyReal = true;
            if (!firstTyped.known && t.known && !t.poly) firstTyped = t;
        }
        if (anyStr) {
            IlType t = MakeBasic(anyWide ? StBasicType::Wstring : StBasicType::String,
                                 anyWide ? "WSTRING" : "STRING");
            t.strCap = cap;
            return t;
        }
        if (anyReal) return RealType();
        if (firstTyped.known) return firstTyped;
        return PolyIntType();
    }

    void EmitFunctionCall(const StPouSignature& sig, std::vector<CallArg>& args, int line,
                          int col) {
        std::vector<std::pair<std::string, std::string>> pairs;
        std::vector<CallArg*> positional;
        for (auto& a : args) {
            if (a.isOutput)
                FailAt(a.line, a.col, "FUNCTION 调用不能用 '=>' 绑定（返回值就是函数名）");
            if (a.formal.empty()) positional.push_back(&a);
            else {
                const StParamInfo* p = FindParam(sig.varDecls, a.formal);
                if (p == nullptr) p = FindParam(sig.inOuts, a.formal);
                if (p == nullptr)
                    FailAt(a.line, a.col, "FUNCTION '" + sig.name + "' 没有形参 '" +
                                              a.formal + "'（名字不区分大小写）");
                pairs.emplace_back(p->name, a.isAcc ? Acc() : ValueName(a.value));
            }
        }
        // 位置实参：形参域顺序（EN/ENO 不占位；matiec 的 next_nf 同口径）
        size_t k = 0;
        for (CallArg* a : positional) {
            while (k < sig.varDecls.size() && IsEnEno(sig.varDecls[k].name)) ++k;
            if (k >= sig.varDecls.size())
                FailAt(a->line, a->col, "位置实参给多了：FUNCTION '" + sig.name + "' 只有 " +
                                            std::to_string(sig.varDecls.size()) +
                                            " 个形参（EN/ENO 不占位）");
            pairs.emplace_back(sig.varDecls[k].name, a->isAcc ? Acc() : ValueName(a->value));
            ++k;
        }
        if (sig.retVar.empty())
            FailAt(line, col, "FUNCTION '" + sig.name + "' 没有返回值变量，不能作指令调用");
        // FUNCTION 的显式形参必须全部绑定，与 ST 调用点同一口径（StCodegen 的
        // "需要绑定全部 N 个形参"）：IEC 无默认值，漏绑的形参会读到上一次调用的
        // 残留值。EN/ENO 是隐式接口不计数（被显式绑定时同样进了 pairs，计数要
        // 把它们剔掉，否则"绑全形参 + 显式给 EN"反被误报）；返回值变量是函数名
        // 本身，也不是形参。
        size_t bound = 0;
        for (const auto& pr : pairs)
            if (!IsEnEno(pr.first) && !SameName(pr.first, sig.retVar)) ++bound;
        size_t want = 0;
        std::string wantNames;
        for (const auto& p : sig.varDecls)
            if (!IsEnEno(p.name)) {
                ++want;
                wantNames += (wantNames.empty() ? "" : ", ") + p.name;
            }
        for (const auto& p : sig.inOuts) {
            ++want;
            wantNames += (wantNames.empty() ? "" : ", ") + p.name;
        }
        if (bound != want)
            FailAt(line, col, "FUNCTION '" + sig.name + "' 需要绑定全部 " +
                                  std::to_string(want) + " 个形参（" +
                                  (wantNames.empty() ? std::string("无参") : wantNames) +
                                  "），已绑定 " + std::to_string(bound) +
                                  " 个（EN/ENO 不在此列）");
        pairs.emplace_back(sig.retVar, Acc());
        EmitStCall(sig.name, std::string(), pairs);
        accType_[depth_] = ResolveTypeText(sig.retType);
        (void)line;
        (void)col;
    }

    // OP_ST_CALL 描述行（literal=0）+ 续行（literal=1）；name3 只在整对之间分块
    void EmitStCall(const std::string& pou, const std::string& prefix,
                    const std::vector<std::pair<std::string, std::string>>& pairs) {
        if (pairs.empty()) {
            Emit(kStCall, pou, prefix, "", IrValue(0));
            return;
        }
        std::vector<std::string> chunks;
        std::string cur;
        for (const auto& [formal, actual] : pairs) {
            const std::string item = formal + "=" + actual;
            if (item.size() > kStCallChunkMax)
                FailAt(line_, Cur().col,
                       "实参名过长（>" + std::to_string(kStCallChunkMax) +
                           " 字符），无法放进 ST_CALL 映射：" + item);
            if (cur.empty()) cur = item;
            else if (cur.size() + 1 + item.size() <= kStCallChunkMax) cur += "," + item;
            else {
                chunks.push_back(cur);
                cur = item;
            }
        }
        chunks.push_back(cur);
        for (size_t i = 0; i < chunks.size(); ++i)
            Emit(kStCall, i == 0 ? pou : std::string(), prefix, chunks[i],
                 IrValue(static_cast<long long>(i == 0 ? 0 : 1)));
    }

    // ================= 跳转回填 =================
    void ResolveJumps() {
        for (const auto& f : fixups_) {
            const auto it = labels_.find(f.label);
            if (it == labels_.end()) {
                // 一次报全：跳转目标漏定义常常成片出现（标签改名漏改一处）
                out_.errors.push_back(
                    IlError{f.line, f.col, "未定义标签 '" + f.label + "'"});
                continue;
            }
            out_.ops[f.opIndex].literal = IrValue(static_cast<long long>(it->second));
        }
    }

    // ================= 状态 =================
    std::string pouName_;
    const IlContext& ctx_;
    IlCompileResult& out_;

    std::vector<Token> toks_;
    size_t p_ = 0;
    int line_ = 0;
    int tempN_ = 0;
    int depth_ = 0;
    IlType accType_[kMaxDepth + 1];
    bool strict_ = false;

    std::map<std::string, IlType> varTypes_;                     // 小写名 → 类型
    std::set<std::string> localNames_;                           // 本 POU 局部/外部名（小写）
    std::set<std::string> ownerNames_;                           // 宿主变量名（小写）
    std::map<std::string, const StPouSignature*> sigByName_;     // 小写名 → 签名
    std::map<std::string, int> labels_;                          // 小写标签 → op 下标
    struct Fixup {
        int opIndex;
        std::string label;
        int line, col;
    };
    std::vector<Fixup> fixups_;
};

} // namespace

IlCompileResult IlEngine::Compile(const std::string& pouName, const std::string& source,
                                  const IlContext& ctx) {
    IlCompileResult r;
    IlCompiler c(pouName, ctx, r);
    try {
        c.Run(source);
    } catch (const IlDiag& d) {
        // 没有语句级恢复点的阶段（声明表 / 跳转回填）抛出的诊断
        r.errors.push_back(IlError{d.line, d.col, d.msg});
    } catch (const std::exception& e) {
        r.errors.push_back(IlError{0, 0, std::string("内部错误：") + e.what()});
    }
    if (!r.errors.empty()) {
        r.ok = false;
        r.ops.clear();
        r.opLines.clear();
        return r;
    }
    r.ok = true;
    return r;
}

} // namespace ladderapp
