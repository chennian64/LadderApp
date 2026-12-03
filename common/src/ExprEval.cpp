#include "ladderapp/common/ExprEval.hpp"

#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <vector>

namespace ladderapp {
namespace expreval {

Value Value::Int(long long v) { Value x; x.kind = Kind::Int; x.i = v; return x; }
Value Value::Real(double v) { Value x; x.kind = Kind::Real; x.d = v; return x; }
Value Value::Bool(bool v) { Value x; x.kind = Kind::Bool; x.i = v ? 1 : 0; return x; }
Value Value::Str(std::string v) { Value x; x.kind = Kind::Str; x.s = std::move(v); return x; }

namespace {

// ---- 词法 ----
enum class Tok { End, Number, String, Ident, Op };

struct Token {
    Tok kind = Tok::End;
    std::string text;     // Ident/Op 原文；Number 的原文也留着（报错用）
    Value value;          // Number/String 的已解析值
    std::size_t col = 1;  // 1 基列号
};

bool IsIdentStart(unsigned char c) { return std::isalpha(c) || c == '_'; }
bool IsIdentChar(unsigned char c) { return std::isalnum(c) || c == '_'; }

std::string Upper(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (unsigned char c : s) out += static_cast<char>(std::toupper(c));
    return out;
}

class Lexer {
public:
    explicit Lexer(const std::string& src) : src_(src) {}

    bool Next(Token& t, std::string& why) {
        while (pos_ < src_.size() && std::isspace(static_cast<unsigned char>(src_[pos_])))
            ++pos_;
        t = Token{};
        t.col = pos_ + 1;
        if (pos_ >= src_.size()) { t.kind = Tok::End; return true; }
        const unsigned char c = static_cast<unsigned char>(src_[pos_]);

        // 字符串：'abc'，内部 '' 转义成一个单引号（IEC 61131-3）
        if (c == '\'') {
            ++pos_;
            std::string out;
            for (;;) {
                if (pos_ >= src_.size()) {
                    why = "第 " + std::to_string(t.col) + " 列：字符串没有结束的单引号";
                    return false;
                }
                if (src_[pos_] == '\'') {
                    if (pos_ + 1 < src_.size() && src_[pos_ + 1] == '\'') {
                        out += '\'';
                        pos_ += 2;
                        continue;
                    }
                    ++pos_;
                    break;
                }
                out += src_[pos_++];
            }
            t.kind = Tok::String;
            t.value = Value::Str(out);
            return true;
        }

        // 数字：10 / 16#FF / 2#1010 / 8#77 / 1.5 / 1.5E3
        if (std::isdigit(c)) {
            const std::size_t start = pos_;
            while (pos_ < src_.size() &&
                   std::isdigit(static_cast<unsigned char>(src_[pos_])))
                ++pos_;
            if (pos_ < src_.size() && src_[pos_] == '#') {
                const int base = std::atoi(src_.substr(start, pos_ - start).c_str());
                ++pos_;
                const std::size_t dstart = pos_;
                while (pos_ < src_.size() &&
                       (std::isalnum(static_cast<unsigned char>(src_[pos_]))))
                    ++pos_;
                const std::string digits = src_.substr(dstart, pos_ - dstart);
                if (digits.empty() || (base != 2 && base != 8 && base != 10 && base != 16)) {
                    why = "第 " + std::to_string(t.col) + " 列：进制字面量 '" +
                          src_.substr(start, pos_ - start) + "' 无效";
                    return false;
                }
                char* end = nullptr;
                const long long v = std::strtoll(digits.c_str(), &end, base);
                if (end == nullptr || *end != '\0') {
                    why = "第 " + std::to_string(t.col) + " 列：进制字面量 '" +
                          src_.substr(start, pos_ - start) + "' 里有不属于该进制的数字";
                    return false;
                }
                t.kind = Tok::Number;
                t.text = src_.substr(start, pos_ - start);
                t.value = Value::Int(v);
                return true;
            }
            bool real = false;
            if (pos_ < src_.size() && src_[pos_] == '.') {
                real = true;
                ++pos_;
                while (pos_ < src_.size() &&
                       std::isdigit(static_cast<unsigned char>(src_[pos_])))
                    ++pos_;
            }
            if (pos_ < src_.size() && (src_[pos_] == 'e' || src_[pos_] == 'E')) {
                real = true;
                ++pos_;
                if (pos_ < src_.size() && (src_[pos_] == '+' || src_[pos_] == '-')) ++pos_;
                while (pos_ < src_.size() &&
                       std::isdigit(static_cast<unsigned char>(src_[pos_])))
                    ++pos_;
            }
            const std::string text = src_.substr(start, pos_ - start);
            t.kind = Tok::Number;
            t.text = text;
            if (real) t.value = Value::Real(std::strtod(text.c_str(), nullptr));
            else t.value = Value::Int(std::strtoll(text.c_str(), nullptr, 10));
            return true;
        }

        // 直接地址：%MW0 / %IX0.1 / %QB3
        if (c == '%') {
            const std::size_t start = pos_;
            ++pos_;
            while (pos_ < src_.size() &&
                   (std::isalnum(static_cast<unsigned char>(src_[pos_])) ||
                    src_[pos_] == '_' || src_[pos_] == '.'))
                ++pos_;
            if (pos_ == start + 1) {
                why = "第 " + std::to_string(t.col) + " 列：'%' 后面没有地址";
                return false;
            }
            t.kind = Tok::Ident;
            t.text = src_.substr(start, pos_ - start);
            return true;
        }

        // 标识符 / 关键字 / 成员访问（a.b.c）/ 数组下标（arr[3].b、m[1][0]）。
        // 下标**原样收进名字**，不在这里做语义：解释器的变量槽就是扁平名，
        // 数组元素叫 `G_ARR[3]`（stengine/StTypeLeaves 铺叶子名的同一口径，
        // OPC UA 节点与符号页都按它查槽）。于是"支持下标"= 让这个名字过到查找，
        // 越界/不存在由查找点名报错，不静默当 0。
        if (IsIdentStart(c)) {
            const std::size_t start = pos_;
            for (;;) {
                while (pos_ < src_.size() &&
                       IsIdentChar(static_cast<unsigned char>(src_[pos_])))
                    ++pos_;
                if (pos_ + 1 < src_.size() && src_[pos_] == '.' &&
                    IsIdentStart(static_cast<unsigned char>(src_[pos_ + 1]))) {
                    ++pos_;
                    continue;
                }
                if (pos_ < src_.size() && src_[pos_] == '[') {
                    const std::size_t bracket = pos_;
                    ++pos_;
                    if (pos_ < src_.size() && src_[pos_] == '-') ++pos_;
                    const std::size_t dstart = pos_;
                    while (pos_ < src_.size() &&
                           std::isdigit(static_cast<unsigned char>(src_[pos_])))
                        ++pos_;
                    if (pos_ == dstart || pos_ >= src_.size() || src_[pos_] != ']') {
                        why = "第 " + std::to_string(bracket + 1) +
                              " 列：数组下标只接受十进制整数（如 arr[3] 或 arr[-1]）";
                        return false;
                    }
                    ++pos_;   // ']'
                    continue;
                }
                break;
            }
            t.kind = Tok::Ident;
            t.text = src_.substr(start, pos_ - start);
            return true;
        }

        // 运算符（长的先认：<> <= >= **）+ 实参分隔的逗号
        static const char* kOps[] = {"**", "<>", "<=", ">=", "=", "<", ">", "+",
                                     "-",  "*",  "/",  "&",  "(", ")", ","};
        for (const char* op : kOps) {
            const std::string s(op);
            if (src_.compare(pos_, s.size(), s) == 0) {
                pos_ += s.size();
                t.kind = Tok::Op;
                t.text = s;
                return true;
            }
        }
        why = "第 " + std::to_string(t.col) + " 列：不认识的字符 '" +
              std::string(1, static_cast<char>(c)) + "'";
        return false;
    }

private:
    const std::string& src_;
    std::size_t pos_ = 0;
};

// ---- IEC 基本类型表（位宽 + 符号性 + 形态）----
// 为什么要在这里再列一遍：ExprEval 在 common，stengine 的 StBasicTypeInfo 在它上层
// （依赖方向是 stengine → common），拿不到。但这张表是 IEC 61131-3 **固定**的那几个
// 宽度，不是可配置的类型系统，抄一遍不会漂；真正会漂的是"哪些名字算类型"，那由
// 名字解析（下面 FindIecType）唯一决定。
struct IecType {
    const char* name;
    int bits;         // 位串/整型的声明位宽；1 = BOOL
    bool isSigned;
    bool isReal;
    bool isString;
};

const IecType kIecTypes[] = {
    {"BOOL", 1, false, false, false},
    {"SINT", 8, true, false, false},
    {"USINT", 8, false, false, false},
    {"BYTE", 8, false, false, false},
    {"INT", 16, true, false, false},
    {"UINT", 16, false, false, false},
    {"WORD", 16, false, false, false},
    {"DINT", 32, true, false, false},
    {"UDINT", 32, false, false, false},
    {"DWORD", 32, false, false, false},
    {"LINT", 64, true, false, false},
    {"ULINT", 64, false, false, false},
    {"LWORD", 64, false, false, false},
    {"REAL", 32, true, true, false},
    {"LREAL", 64, true, true, false},
    {"CHAR", 8, false, false, false},
    {"WCHAR", 16, false, false, false},
    {"DATE", 32, false, false, false},
    {"TOD", 32, false, false, false},
    {"DT", 32, false, false, false},
    {"TIME", 64, true, false, false},
    {"LTIME", 64, true, false, false},
    {"STRING", 0, false, false, true},
    {"WSTRING", 0, false, false, true},
};

const IecType* FindIecType(const std::string& name) {
    for (const auto& t : kIecTypes)
        if (name == t.name) return &t;
    return nullptr;
}

// 声明类型原文 → 基本类型名：只取开头的标识符部分并折成大写。
// "word" → WORD；"INT[0..9]" → INT；"ARRAY[0..3] OF INT" → ARRAY（→ 查不到，按未知）。
std::string TypeHead(const std::string& decl) {
    std::string head;
    for (char c : decl) {
        const unsigned char u = static_cast<unsigned char>(c);
        if (!(std::isalnum(u) || c == '_')) break;
        head += static_cast<char>(std::toupper(u));
    }
    return head;
}

// 位宽提示：从"实参是裸变量时的声明类型"取。0 = 未知（调用方按 64 位）。
int BitWidthOfDecl(const std::string& decl) {
    if (decl.empty()) return 0;
    const IecType* t = FindIecType(TypeHead(decl));
    if (t == nullptr || t->isReal || t->isString) return 0;
    return t->bits;
}

// 按目标位宽/符号性收尾（与 stengine 的 NormalizeIntTo 同一条：截断 + 符号扩展）。
long long WrapToWidth(long long v, int bits, bool isSigned) {
    if (bits <= 0 || bits >= 64) return v;
    const unsigned long long m = (1ULL << bits) - 1;
    unsigned long long t = static_cast<unsigned long long>(v) & m;
    if (isSigned && (t & (1ULL << (bits - 1)))) t |= ~m;
    return static_cast<long long>(t);
}

// ---- 调用约定 ----
struct Arg {
    Value v;
    // 实参是**裸变量名**时它的声明类型（原文），否则空。只服务两件事：位移/旋转的
    // 位宽、转换族的具名源类型校验。表达式（G_W + 1）没有声明，给空。
    std::string type;
    std::size_t col = 1;   // 1 基列号：实参首字符（报错点名用）
};

struct FnSig {
    const char* name;
    int minArgs;
    int maxArgs;   // -1 = 不限（IEC 的可扩展形式：MIN/CONCAT…）
};

// 名单的取法：stengine 的 IsSharedBuiltinName（ST/IL 共用 lowering 认的那批）
// + 值的读法能对上的那几个。名单之外的**同名不同义**一律不认，免得给个看着对、
// 算出来不一样的数。
const FnSig kFnSigs[] = {
    {"ABS", 1, 1},     {"SQRT", 1, 1},    {"TRUNC", 1, 1},   {"ROUND", 1, 1},
    {"CEIL", 1, 1},    {"FLOOR", 1, 1},   {"SIN", 1, 1},     {"COS", 1, 1},
    {"TAN", 1, 1},     {"ASIN", 1, 1},    {"ACOS", 1, 1},    {"ATAN", 1, 1},
    {"EXP", 1, 1},     {"LN", 1, 1},      {"LOG", 1, 1},     {"EXPT", 2, 2},
    {"MIN", 1, -1},    {"MAX", 1, -1},    {"LIMIT", 3, 3},   {"SEL", 3, 3},
    {"GATE", 2, 2},    {"MUX", 2, -1},    {"SHL", 2, 2},     {"SHR", 2, 2},
    {"ROL", 2, 2},     {"ROR", 2, 2},     {"LEN", 1, 1},     {"FIND", 2, 2},
    {"CONCAT", 1, -1}, {"LEFT", 2, 2},    {"RIGHT", 2, 2},   {"MID", 3, 3},
    {"INSERT", 3, 3},  {"DELETE", 3, 3},  {"REPLACE", 4, 4},
    {"WLEN", 1, 1},    {"WFIND", 2, 2},   {"WCONCAT", 1, -1},{"WLEFT", 2, 2},
    {"WRIGHT", 2, 2},  {"WMID", 3, 3},    {"WINSERT", 3, 3}, {"WDELETE", 3, 3},
    {"WREPLACE", 4, 4},
    {"BCD_TO_BYTE", 1, 1},  {"BCD_TO_WORD", 1, 1},  {"BCD_TO_DWORD", 1, 1},
    {"BCD_TO_INT", 1, 1},   {"BCD_TO_DINT", 1, 1},  {"BCD_TO_UINT", 1, 1},
    {"BYTE_TO_BCD", 1, 1},  {"WORD_TO_BCD", 1, 1},  {"DWORD_TO_BCD", 1, 1},
    {"INT_TO_BCD", 1, 1},   {"DINT_TO_BCD", 1, 1},  {"UINT_TO_BCD", 1, 1},
    {"TO_BCD", 1, 1},
};

std::string At(std::size_t col, const std::string& msg) {
    return "第 " + std::to_string(col) + " 列：" + msg;
}

// 转换族的名字规格：`<源>_TO_<目标>` / `ANY_TO_<目标>` / `TO_<目标>`。
// 与 stengine 的 ParseIecConvName 同一套拼法（那处是 ST/IL 的唯一出处）。差一处、
// 且是**刻意**的：`TO_<目标>` 在这里对所有目标都认，而语言侧的拼法解析会先撞上
// 名字里自带的 `_TO_`（`TO_STRING` 被切成源 "TO"）—— 那是语言侧既有的形状，
// 监视窗没理由跟着拒绝一个意思明确的写法，差异记在盘点 §52.6。
bool ParseConvName(const std::string& up, std::string* src, std::string* dst) {
    if (up.compare(0, 2, "__") == 0) return false;   // 内部 helper 命名空间
    const std::size_t pos = up.find("_TO_");
    if (pos == std::string::npos) {
        if (up.size() > 3 && up.compare(0, 3, "TO_") == 0) {
            *src = "ANY";
            *dst = up.substr(3);
            return true;
        }
        return false;
    }
    if (pos == 0 || pos + 4 >= up.size()) return false;
    if (up.find("_TO_", pos + 4) != std::string::npos) return false;
    *src = up.substr(0, pos);
    *dst = up.substr(pos + 4);
    return true;
}

// 文本转数：整串都得是数字（尾随空白不算错，别的都算）。不吃 "1abc"。
bool ParseRealText(const std::string& s, double* out) {
    if (s.empty()) return false;
    char* end = nullptr;
    const double d = std::strtod(s.c_str(), &end);
    if (end == nullptr) return false;
    while (*end == ' ' || *end == '\t') ++end;
    if (*end != '\0') return false;
    *out = d;
    return true;
}

bool ParseIntText(const std::string& s, long long* out) {
    if (s.empty()) return false;
    char* end = nullptr;
    const long long v = std::strtoll(s.c_str(), &end, 10);
    if (end == nullptr) return false;
    while (*end == ' ' || *end == '\t') ++end;
    if (*end != '\0') return false;
    *out = v;
    return true;
}

// 候选值的公共形态：全字符串 → STRING；有实型 → REAL；全 BOOL → BOOL；其余 INT。
// 字符串与数值混用没有定义（引擎同一条判据），由调用方给出点名文案。
bool CommonKind(const std::vector<Arg>& args, std::size_t from, Kind& k, bool& mixed) {
    bool anyStr = false, anyNum = false, anyReal = false, allBool = true;
    mixed = false;
    for (std::size_t i = from; i < args.size(); ++i) {
        const Kind vk = args[i].v.kind;
        if (vk == Kind::Str) anyStr = true;
        else anyNum = true;
        if (vk == Kind::Real) anyReal = true;
        if (vk != Kind::Bool) allBool = false;
    }
    if (anyStr && anyNum) { mixed = true; return false; }
    if (anyStr) { k = Kind::Str; return true; }
    if (anyReal) { k = Kind::Real; return true; }
    k = allBool ? Kind::Bool : Kind::Int;
    return true;
}

// 浮点转整型：先判有限性并对 int64 范围钳位，避免超界转换触发 UB。
long long SafeRealToInt(double d) {
    if (!std::isfinite(d)) {
        if (std::isnan(d)) return 0;
        return d > 0.0 ? std::numeric_limits<long long>::max()
                       : std::numeric_limits<long long>::min();
    }
    constexpr double kMax = 9223372036854775808.0;   // 2^63
    constexpr double kMin = -9223372036854775808.0;  // -2^63
    if (d >= kMax) return std::numeric_limits<long long>::max();
    if (d <= kMin) return std::numeric_limits<long long>::min();
    return static_cast<long long>(d);
}

// 把值搬到公共形态（INT→REAL、BOOL→REAL、BOOL→INT、REAL→INT）。
Value Coerce(const Value& v, Kind k) {
    if (k == Kind::Real) {
        if (v.kind == Kind::Int) return Value::Real(static_cast<double>(v.i));
        if (v.kind == Kind::Bool) return Value::Real(v.i != 0 ? 1.0 : 0.0);
    }
    if (k == Kind::Int) {
        if (v.kind == Kind::Bool) return Value::Int(v.i != 0 ? 1 : 0);
        if (v.kind == Kind::Real) return Value::Int(SafeRealToInt(std::trunc(v.d)));
    }
    return v;
}

// 类型转换族（`<源>_TO_<目标>` 等）。目标侧的收尾与 stengine 的转换产码逐条对齐：
// 实→整向零截断（OP_RTOI）、整→整按位宽截断并符号扩展（NormalizeIntTo）、
// 实→BOOL 拒绝（"先用 TRUNC/ROUND 取整"）、字符串没有布尔文本形式。
bool ConvertValue(const std::string& fn, const IecType* src, const IecType* dst,
                  const Arg& a, Value& out, std::string& why) {
    const Value& v = a.v;
    // 具名源类型只校验**字符串/非字符串**这一条轴：字面量没有声明类型，引擎侧
    //（`at.basic == Unknown` 放行）与这里同口径；再往细里判就会把 REAL_TO_INT(3)
    // 这种明显合法的写法误拒。
    if (src != nullptr) {
        if (src->isString && v.kind != Kind::Str) {
            why = At(a.col, fn + " 的实参应该是字符串，这里是" +
                                 (v.kind == Kind::Bool ? "BOOLEAN"
                                                       : v.kind == Kind::Real ? "实型" : "整数"));
            return false;
        }
        if (!src->isString && v.kind == Kind::Str) {
            why = At(a.col, fn + " 的实参不能是字符串");
            return false;
        }
    }

    if (dst->isString) {   // STRING 与 WSTRING 在本层同一种值（字节串）
        switch (v.kind) {
            case Kind::Str:  out = v; break;
            case Kind::Bool: out = Value::Str(v.i != 0 ? "TRUE" : "FALSE"); break;
            case Kind::Int:  out = Value::Str(std::to_string(v.i)); break;
            case Kind::Real: out = Value::Str(Format(Value::Real(v.d))); break;
        }
        return true;
    }
    if (dst->isReal) {
        if (v.kind == Kind::Real) { out = v; return true; }
        if (v.kind == Kind::Int) { out = Value::Real(static_cast<double>(v.i)); return true; }
        if (v.kind == Kind::Bool) { out = Value::Real(v.i != 0 ? 1.0 : 0.0); return true; }
        double d = 0.0;
        if (!ParseRealText(v.s, &d)) {
            why = At(a.col, fn + "：'" + v.s + "' 不是数值文本");
            return false;
        }
        out = Value::Real(d);
        return true;
    }
    if (std::string(dst->name) == "BOOL") {
        if (v.kind == Kind::Real) {
            why = At(a.col, fn + "：实型不能直接转 BOOL（先用 TRUNC/ROUND 取整）");
            return false;
        }
        if (v.kind == Kind::Str) {
            why = At(a.col, fn + "：字符串没有约定的布尔文本形式（请用数值比较）");
            return false;
        }
        out = Value::Bool(v.i != 0);
        return true;
    }
    // 目标为整型 / 位串
    long long iv = 0;
    if (v.kind == Kind::Real) iv = SafeRealToInt(std::trunc(v.d));
    else if (v.kind == Kind::Int || v.kind == Kind::Bool) iv = v.i;
    else if (!ParseIntText(v.s, &iv)) {
        why = At(a.col, fn + "：'" + v.s + "' 不是整数文本");
        return false;
    }
    out = Value::Int(WrapToWidth(iv, dst->bits, dst->isSigned));
    return true;
}

// 函数调用（语义见文件头）。syntaxOnly = 只查名字与实参个数：函数名是闭合集合，
// 拼错与元数不符在装载期就能定死，不必等第一拍求值。
bool CallFunction(const std::string& rawName, std::size_t col, const std::vector<Arg>& args,
                  bool syntaxOnly, const UserCall& userCall, const AllowUserFunc& allowUserFunc,
                  Value& out, std::string& why) {
    const std::string up = Upper(rawName);
    const std::size_t n = args.size();

    std::string convSrc, convDst;
    const bool conv = ParseConvName(up, &convSrc, &convDst);
    const FnSig* sig = nullptr;
    for (const auto& s : kFnSigs)
        if (up == s.name) { sig = &s; break; }

    const IecType* srcType = nullptr;
    const IecType* dstType = nullptr;
    if (conv) {
        dstType = FindIecType(convDst);
        srcType = convSrc == "ANY" ? nullptr : FindIecType(convSrc);
    }
    if (conv ? (dstType == nullptr || (convSrc != "ANY" && srcType == nullptr))
             : (sig == nullptr)) {
        if (syntaxOnly) {
            if (allowUserFunc && allowUserFunc(rawName, n)) {
                out = Value::Int(0);
                return true;
            }
        } else if (userCall) {
            std::vector<Value> vals;
            vals.reserve(n);
            for (const auto& a : args) vals.push_back(a.v);
            std::string callWhy;
            const int rc = userCall(rawName, vals, out, callWhy);
            if (rc > 0) return true;
            if (rc < 0) {
                why = At(col, callWhy.empty()
                                  ? ("调用用户函数 '" + rawName + "' 失败")
                                  : callWhy);
                return false;
            }
        }
        why = At(col, "未知函数 '" + rawName +
                          "'（只认 IEC 61131-3 标准函数、类型转换名或已定义的用户 FUNCTION）");
        return false;
    }
    if (conv) {
        if (n != 1) {
            why = At(col, rawName + " 需要 1 个实参，收到 " + std::to_string(n) + " 个");
            return false;
        }
    } else if (sig->maxArgs < 0 ? static_cast<int>(n) < sig->minArgs
                                : (static_cast<int>(n) < sig->minArgs ||
                                   static_cast<int>(n) > sig->maxArgs)) {
        std::string want;
        if (sig->maxArgs < 0)
            want = "至少 " + std::to_string(sig->minArgs) + " 个";
        else if (sig->minArgs == sig->maxArgs)
            want = std::to_string(sig->minArgs) + " 个";
        else
            want = std::to_string(sig->minArgs) + "~" + std::to_string(sig->maxArgs) + " 个";
        why = At(col, std::string(sig->name) + " 需要 " + want + "实参，收到 " +
                          std::to_string(n) + " 个");
        return false;
    }
    if (syntaxOnly) {
        out = Value::Bool(false);
        return true;
    }

    const auto fail = [&](const std::string& m) { why = At(col, m); return false; };
    const auto failArg = [&](std::size_t i, const std::string& m) {
        why = At(args[i].col, m);
        return false;
    };
    const auto isNum = [](const Value& v) {
        return v.kind == Kind::Int || v.kind == Kind::Real;
    };
    const auto num = [](const Value& v) {
        return v.kind == Kind::Real ? v.d : static_cast<double>(v.i);
    };
    const auto needNum = [&](std::size_t i, const char* fn) {
        if (!isNum(args[i].v)) return failArg(i, std::string(fn) + " 的实参必须是数值");
        return true;
    };
    const auto needInt = [&](std::size_t i, const char* what) {
        if (args[i].v.kind != Kind::Int) return failArg(i, std::string(what) + " 必须是整数");
        return true;
    };
    const auto needStr = [&](std::size_t i, const char* what) {
        if (args[i].v.kind != Kind::Str) return failArg(i, std::string(what) + " 必须是字符串");
        return true;
    };

    if (conv) return ConvertValue(up, srcType, dstType, args[0], out, why);

    // ---- BCD 转换族（packed BCD <-> 二进制整数）----
    auto bcdMaxNibbles = [](const std::string& typeName) -> int {
        if (typeName == "BYTE" || typeName == "SINT" || typeName == "USINT") return 2;
        if (typeName == "WORD" || typeName == "INT" || typeName == "UINT") return 4;
        if (typeName == "DWORD" || typeName == "DINT" || typeName == "UDINT") return 8;
        return 16;
    };
    if (up.rfind("BCD_TO_", 0) == 0) {
        if (!needInt(0, up.c_str())) return false;
        const int maxNib = bcdMaxNibbles(up.substr(7));
        unsigned long long bcd = static_cast<unsigned long long>(args[0].v.i);
        long long res = 0;
        long long mult = 1;
        for (int nib = 0; nib < 16 && bcd != 0; ++nib) {
            if (nib >= maxNib)
                return failArg(0, up + " 实参超出目标类型 BCD 位宽");
            const unsigned d = static_cast<unsigned>(bcd & 0xFu);
            if (d > 9u) return failArg(0, up + " 含非法 BCD 半字节 (>9)");
            res += static_cast<long long>(d) * mult;
            mult *= 10;
            bcd >>= 4;
        }
        out = Value::Int(res);
        return true;
    }
    if (up == "TO_BCD" || (up.size() > 7 && up.substr(up.size() - 7) == "_TO_BCD")) {
        if (!needInt(0, up.c_str())) return false;
        long long v = args[0].v.i;
        if (v < 0) return failArg(0, up + " 的实参不能为负数");
        const int maxNib = (up == "TO_BCD") ? 16 : bcdMaxNibbles(up.substr(0, up.size() - 7));
        unsigned long long bcd = 0;
        int shift = 0;
        while (v > 0) {
            if (shift >= maxNib * 4)
                return failArg(0, up + " 实参超出目标类型 BCD 表示范围");
            bcd |= static_cast<unsigned long long>(v % 10) << shift;
            v /= 10;
            shift += 4;
        }
        out = Value::Int(static_cast<long long>(bcd));
        return true;
    }

    // ---- ABS / SQRT：结果类型跟实参（引擎同一条：整型实参不升级成实型）----
    if (up == "ABS" || up == "SQRT") {
        if (!needNum(0, up.c_str())) return false;
        const bool real = args[0].v.kind == Kind::Real;
        if (up == "ABS") {
            if (real) out = Value::Real(std::fabs(args[0].v.d));
            else {
                const uint64_t u = static_cast<uint64_t>(args[0].v.i);
                out = Value::Int(args[0].v.i < 0 ? static_cast<long long>(0ULL - u) : args[0].v.i);
            }
            return true;
        }
        if (num(args[0].v) < 0.0)
            return fail("SQRT 的实参不能为负数（解释器此时给 NaN，监视窗不给一个看着像数的结果）");
        if (real) {
            out = Value::Real(std::sqrt(args[0].v.d));
            return true;
        }
        // 整型开方与 OP_ISQRT 同口径：向下取整的整数平方根
        const long long v = args[0].v.i;
        long long r = static_cast<long long>(std::floor(std::sqrt(static_cast<double>(v))));
        while (r + 1 <= v / (r + 1)) ++r;
        while (r > 0 && r > v / r) --r;
        out = Value::Int(r);
        return true;
    }

    // ---- TRUNC / ROUND / CEIL / FLOOR：实型 → 整型（实参必须是实型，引擎同一条）----
    if (up == "TRUNC" || up == "ROUND" || up == "CEIL" || up == "FLOOR") {
        if (args[0].v.kind != Kind::Real)
            return failArg(0, up + " 的实参必须是 REAL/LREAL（工程侧同一条）");
        const double d = args[0].v.d;
        long long r = 0;
        if (up == "TRUNC") r = SafeRealToInt(std::trunc(d));
        else if (up == "CEIL") r = SafeRealToInt(std::ceil(d));
        else if (up == "FLOOR") r = SafeRealToInt(std::floor(d));
        else  // ROUND：.5 远离零（银行家舍入不是 IEC 的 ROUND）
            r = SafeRealToInt(d >= 0.0 ? std::floor(d + 0.5) : std::ceil(d - 0.5));
        out = Value::Int(r);
        return true;
    }

    // ---- 实型算术函数：整型实参隐式加宽（引擎用 RealOp 同一条）----
    if (up == "SIN" || up == "COS" || up == "TAN" || up == "ASIN" || up == "ACOS" ||
        up == "ATAN" || up == "EXP" || up == "LN" || up == "LOG") {
        if (!needNum(0, up.c_str())) return false;
        const double x = num(args[0].v);
        double r = 0.0;
        if (up == "SIN") r = std::sin(x);
        else if (up == "COS") r = std::cos(x);
        else if (up == "TAN") r = std::tan(x);
        else if (up == "ASIN") r = std::asin(x);
        else if (up == "ACOS") r = std::acos(x);
        else if (up == "ATAN") r = std::atan(x);
        else if (up == "EXP") r = std::exp(x);
        else if (up == "LN") r = std::log(x);
        else r = std::log10(x);
        out = Value::Real(r);   // 定义域外（NaN/∞）由 Eval 末尾统一挡下
        return true;
    }

    // ---- EXPT：与运算符 `**` 同一份算法（结果按实型给，同 IEC 的 **）----
    if (up == "EXPT") {
        if (!needNum(0, "EXPT") || !needNum(1, "EXPT")) return false;
        out = Value::Real(std::pow(num(args[0].v), num(args[1].v)));
        return true;
    }

    // ---- MIN / MAX：数值或字符串（字符串按字典序，matiec 有这一档重载）----
    if (up == "MIN" || up == "MAX") {
        Kind k = Kind::Int;
        bool mixed = false;
        if (!CommonKind(args, 0, k, mixed))
            return fail(up + " 的实参必须同为字符串或同为数值");
        if (k == Kind::Str) {
            std::string best = args[0].v.s;
            for (std::size_t i = 1; i < n; ++i) {
                const std::string& s = args[i].v.s;
                if (up == "MIN" ? s < best : best < s) best = s;
            }
            out = Value::Str(best);
            return true;
        }
        for (std::size_t i = 0; i < n; ++i)
            if (!needNum(i, up.c_str())) return false;
        const bool real = k == Kind::Real;
        double bestD = num(args[0].v);
        long long bestI = args[0].v.i;
        for (std::size_t i = 1; i < n; ++i) {
            if (real) {
                const double d = num(args[i].v);
                if (up == "MIN" ? d < bestD : d > bestD) bestD = d;
            } else {
                const long long v = args[i].v.i;
                if (up == "MIN" ? v < bestI : v > bestI) bestI = v;
            }
        }
        out = real ? Value::Real(bestD) : Value::Int(bestI);
        return true;
    }

    // ---- LIMIT(MN, IN, MX) ----
    if (up == "LIMIT") {
        for (std::size_t i = 0; i < 3; ++i)
            if (!needNum(i, "LIMIT")) return false;
        const bool real = args[0].v.kind == Kind::Real || args[1].v.kind == Kind::Real ||
                          args[2].v.kind == Kind::Real;
        if (real) {
            const double mn = num(args[0].v), mx = num(args[2].v);
            double v = num(args[1].v);
            if (v < mn) v = mn;
            if (v > mx) v = mx;
            out = Value::Real(v);
        } else {
            const long long mn = args[0].v.i, mx = args[2].v.i;
            long long v = args[1].v.i;
            if (v < mn) v = mn;
            if (v > mx) v = mx;
            out = Value::Int(v);
        }
        return true;
    }

    // ---- SEL(G, IN0, IN1) / GATE(G, IN) / MUX(K, IN0…) ----
    // G/K 的类型要求与引擎一致：选择输入必须 BOOL（IEC 不做真值转换）。
    if (up == "SEL") {
        if (args[0].v.kind != Kind::Bool)
            return failArg(0, "SEL 的选择输入 G 必须是 BOOL");
        Kind k = Kind::Int;
        bool mixed = false;
        if (!CommonKind(args, 1, k, mixed))
            return fail("SEL 的两个候选值必须同为字符串或同为数值");
        out = Coerce(args[args[0].v.i != 0 ? 2 : 1].v, k);
        return true;
    }
    if (up == "GATE") {
        if (args[0].v.kind != Kind::Bool)
            return failArg(0, "GATE 的选择输入 G 必须是 BOOL");
        if (args[0].v.i == 0) {
            switch (args[1].v.kind) {
                case Kind::Str:  out = Value::Str(std::string()); break;
                case Kind::Real: out = Value::Real(0.0); break;
                case Kind::Bool: out = Value::Bool(false); break;
                default:         out = Value::Int(0); break;
            }
        } else {
            out = args[1].v;
        }
        return true;
    }
    if (up == "MUX") {
        if (args[0].v.kind != Kind::Int) return failArg(0, "MUX 的 K 必须是整数");
        Kind k = Kind::Int;
        bool mixed = false;
        if (!CommonKind(args, 1, k, mixed))
            return fail("MUX 的候选值必须同为字符串或同为数值");
        // K 越界：IEC 说"未定义"，工程侧的 lowering 落在 IN0 上。监视窗必须给同一个
        // 数（否则"程序算出来是 3、监视窗显示 —"），所以照 IN0 取，不报错。
        long long pick = args[0].v.i;
        if (pick < 0 || pick >= static_cast<long long>(n - 1)) pick = 0;
        out = Coerce(args[static_cast<std::size_t>(pick) + 1].v, k);
        return true;
    }

    // ---- 位移 / 旋转：位宽取第一实参的声明位宽（查不到按 64 位，同解释器）----
    if (up == "SHL" || up == "SHR" || up == "ROL" || up == "ROR") {
        if (args[0].v.kind != Kind::Int || args[1].v.kind != Kind::Int)
            return fail(up + " 仅适用于位串/整型");
        const long long shift = args[1].v.i;
        if (shift < 0) return failArg(1, up + " 的移位量不能为负（IEC 要求 N >= 0）");
        const int declBits = BitWidthOfDecl(args[0].type);
        const int width = declBits > 0 ? declBits : 64;
        const unsigned long long mask = width >= 64 ? ~0ULL : ((1ULL << width) - 1ULL);
        const unsigned long long x = static_cast<unsigned long long>(args[0].v.i) & mask;
        const unsigned long long s = static_cast<unsigned long long>(shift);
        unsigned long long r = 0;
        if (up == "SHL") r = s >= 64 ? 0ULL : (x << s) & mask;
        else if (up == "SHR") r = s >= 64 ? 0ULL : x >> s;
        else {
            const unsigned long long k = s % static_cast<unsigned long long>(width);
            if (k == 0) r = x;
            else if (up == "ROL") r = ((x << k) | (x >> (width - k))) & mask;
            else r = ((x >> k) | (x << (width - k))) & mask;
        }
        out = Value::Int(static_cast<long long>(r));
        return true;
    }

    // ---- 字符串族：1 基位置，越界按 IEC 的"截到可用长度"收（与 irvm 的 STR_LEFT/
    //      STR_RIGHT 同一条；MID/DELETE/INSERT/REPLACE 在工程侧就是 Head/Tail 的组合，
    //      这里按同一组合算，边界自然一致）。单位是**字节**：窄串口径，见 §52.6。----
    const auto head = [](const std::string& s, long long cnt) {
        if (cnt <= 0) return std::string();
        const std::size_t take = static_cast<std::size_t>(cnt) > s.size()
                                     ? s.size()
                                     : static_cast<std::size_t>(cnt);
        return s.substr(0, take);
    };
    const auto tail = [](const std::string& s, long long p) {
        // 等价于工程侧的 RIGHT(s, LEN(s) - p + 1)：p > 长度 → 空，p < 1 → 整串
        const long long len = static_cast<long long>(s.size());
        const long long cnt = len - p + 1;
        if (cnt <= 0) return std::string();
        const std::size_t take = static_cast<std::size_t>(cnt) > s.size()
                                     ? s.size()
                                     : static_cast<std::size_t>(cnt);
        return s.substr(s.size() - take);
    };

    // UTF-8 码点工具（供 WSTRING 声明变量与 W* 宽字符串函数按码点索引）
    auto utf8Offsets = [](const std::string& s) {
        std::vector<std::size_t> off;
        for (std::size_t i = 0; i < s.size();) {
            off.push_back(i);
            const unsigned char c = static_cast<unsigned char>(s[i]);
            if ((c & 0x80u) == 0) i += 1;
            else if ((c & 0xE0u) == 0xC0u) i += 2;
            else if ((c & 0xF0u) == 0xE0u) i += 3;
            else if ((c & 0xF8u) == 0xF0u) i += 4;
            else i += 1;
        }
        off.push_back(s.size());
        return off;
    };
    const bool isWideStr =
        (!up.empty() && up[0] == 'W') ||
        (!args.empty() && TypeHead(args[0].type) == "WSTRING");
    const std::string strFn = (up == "WLEN" || up == "WFIND" || up == "WCONCAT" ||
                               up == "WLEFT" || up == "WRIGHT" || up == "WMID" ||
                               up == "WINSERT" || up == "WDELETE" || up == "WREPLACE")
                                  ? up.substr(1)
                                  : up;
    auto headW = [&](const std::string& s, long long cnt) -> std::string {
        if (!isWideStr) return head(s, cnt);
        if (cnt <= 0) return {};
        const auto off = utf8Offsets(s);
        const std::size_t cps = off.size() - 1;
        const std::size_t take = static_cast<std::size_t>(cnt) > cps ? cps : static_cast<std::size_t>(cnt);
        return s.substr(0, off[take]);
    };
    auto tailW = [&](const std::string& s, long long pos) -> std::string {
        if (!isWideStr) return tail(s, pos);
        const auto off = utf8Offsets(s);
        const std::size_t cps = off.size() - 1;
        if (pos <= 1) return s;
        if (static_cast<std::size_t>(pos - 1) >= cps) return {};
        return s.substr(off[static_cast<std::size_t>(pos - 1)]);
    };

    if (strFn == "LEN") {
        if (!needStr(0, "LEN 的 IN")) return false;
        const std::size_t nChars = isWideStr ? (utf8Offsets(args[0].v.s).size() - 1) : args[0].v.s.size();
        out = Value::Int(static_cast<long long>(nChars));
        return true;
    }
    if (strFn == "FIND") {
        if (!needStr(0, "FIND 的 IN1") || !needStr(1, "FIND 的 IN2")) return false;
        const std::string& hay = args[0].v.s;
        const std::string& needle = args[1].v.s;
        const std::size_t at = needle.empty() ? std::string::npos : hay.find(needle);
        if (at == std::string::npos) {
            out = Value::Int(0);
        } else if (isWideStr) {
            const auto off = utf8Offsets(hay);
            long long cpIdx = 0;
            for (std::size_t k = 0; k + 1 < off.size(); ++k) {
                if (off[k] == at) { cpIdx = static_cast<long long>(k) + 1; break; }
            }
            out = Value::Int(cpIdx);
        } else {
            out = Value::Int(static_cast<long long>(at) + 1);
        }
        return true;
    }
    if (strFn == "CONCAT") {
        std::string s;
        for (std::size_t i = 0; i < n; ++i) {
            if (!needStr(i, "CONCAT 的实参")) return false;
            s += args[i].v.s;
        }
        out = Value::Str(s);
        return true;
    }
    if (strFn == "LEFT" || strFn == "RIGHT") {
        if (!needStr(0, strFn == "LEFT" ? "LEFT 的 IN" : "RIGHT 的 IN")) return false;
        if (!needInt(1, strFn == "LEFT" ? "LEFT 的 L" : "RIGHT 的 L")) return false;
        const std::string& s = args[0].v.s;
        const long long cnt = args[1].v.i;
        if (strFn == "LEFT") {
            out = Value::Str(headW(s, cnt));
        } else if (isWideStr) {
            const auto off = utf8Offsets(s);
            const std::size_t cps = off.size() - 1;
            const std::size_t take = cnt <= 0 ? 0 : (static_cast<std::size_t>(cnt) > cps ? cps : static_cast<std::size_t>(cnt));
            out = Value::Str(take == 0 ? std::string() : s.substr(off[cps - take]));
        } else {
            const std::size_t take = cnt <= 0
                                         ? 0
                                         : (static_cast<std::size_t>(cnt) > s.size()
                                                ? s.size()
                                                : static_cast<std::size_t>(cnt));
            out = Value::Str(take == 0 ? std::string() : s.substr(s.size() - take));
        }
        return true;
    }
    if (strFn == "MID" || strFn == "DELETE") {
        if (!needStr(0, strFn == "MID" ? "MID 的 IN" : "DELETE 的 IN")) return false;
        if (!needInt(1, strFn == "MID" ? "MID 的 L" : "DELETE 的 L")) return false;
        if (!needInt(2, strFn == "MID" ? "MID 的 P" : "DELETE 的 P")) return false;
        const std::string& s = args[0].v.s;
        const long long len = args[1].v.i;
        const long long pos = args[2].v.i;
        if (strFn == "MID") {
            out = Value::Str(pos < 1 || len <= 0 ? std::string() : headW(tailW(s, pos), len));
        } else {
            if (len <= 0 || pos < 1) {
                out = Value::Str(s);
            } else {
                out = Value::Str(headW(s, pos - 1) + tailW(s, pos + len));
            }
        }
        return true;
    }
    if (strFn == "INSERT") {
        if (!needStr(0, "INSERT 的 IN1")) return false;
        if (!needStr(1, "INSERT 的 IN2")) return false;
        if (!needInt(2, "INSERT 的 P")) return false;
        const std::string& a = args[0].v.s;
        const std::string& b = args[1].v.s;
        const long long pos = args[2].v.i;
        const long long p = pos < 0 ? 0 : pos;
        out = Value::Str(headW(a, p) + b + tailW(a, p + 1));
        return true;
    }
    if (strFn == "REPLACE") {
        if (!needStr(0, "REPLACE 的 IN1")) return false;
        if (!needStr(1, "REPLACE 的 IN2")) return false;
        if (!needInt(2, "REPLACE 的 L")) return false;
        if (!needInt(3, "REPLACE 的 P")) return false;
        const std::string& a = args[0].v.s;
        const std::string& b = args[1].v.s;
        const long long len = args[2].v.i;
        const long long pos = args[3].v.i;
        if (pos < 1) {
            out = Value::Str(b + a);
        } else {
            const long long delLen = len < 0 ? 0 : len;
            out = Value::Str(headW(a, pos - 1) + b + tailW(a, pos + delLen));
        }
        return true;
    }

    return fail("内部错误：'" + rawName + "' 认了名字却没有求值分支");
}

// ---- 语法 + 求值（递归下降，边解析边算）----
class Parser {
public:
    Parser(const std::string& src, const Lookup& lookup, const TypeOf& typeOf,
           const UserCall& userCall, const AllowUserFunc& allowUserFunc,
           bool syntaxOnly = false)
        : lex_(src), lookup_(lookup), typeOf_(typeOf), userCall_(userCall),
          allowUserFunc_(allowUserFunc), syntaxOnly_(syntaxOnly) {}

    bool Run(Value& out, std::string& why) {
        if (!Advance(why)) return false;
        if (cur_.kind == Tok::End) {
            why = "表达式为空";
            return false;
        }
        if (!ParseOr(out, why)) return false;
        if (cur_.kind != Tok::End) {
            why = "第 " + std::to_string(cur_.col) + " 列：多出来的 '" + TextOf(cur_) + "'";
            return false;
        }
        // 非有限数一律当求值失败：监视窗里 "nan"/"inf" 会被读成一个值，而且后续
        // 比较（nan <> nan）会给出反直觉的 TRUE。定义域外的 SIN/LN/SQRT/EXPT 都走这里。
        if (!syntaxOnly_ && out.kind == Kind::Real && !std::isfinite(out.d)) {
            why = "结果不是有限数（NaN 或无穷大）：检查函数定义域与是否溢出";
            return false;
        }
        return true;
    }

private:
    static std::string TextOf(const Token& t) {
        if (t.kind == Tok::Ident || t.kind == Tok::Op) return t.text;
        if (t.kind == Tok::Number) return t.text;
        if (t.kind == Tok::String) return "'" + t.value.s + "'";
        return "<末尾>";
    }

    bool Advance(std::string& why) {
        if (!lex_.Next(cur_, why)) return false;
        ++tokCount_;
        return true;
    }

    bool IsKw(const char* kw) const {
        return cur_.kind == Tok::Ident && Upper(cur_.text) == kw;
    }
    bool IsOp(const char* op) const {
        return cur_.kind == Tok::Op && cur_.text == op;
    }
    bool Fail(std::string& why, const std::string& msg) const {
        why = "第 " + std::to_string(cur_.col) + " 列：" + msg;
        return false;
    }

    static constexpr int kMaxDepth = 64;
    struct DepthGuard {
        int& d;
        explicit DepthGuard(int& depth) : d(depth) { ++d; }
        ~DepthGuard() { --d; }
    };

    // OR
    bool ParseOr(Value& out, std::string& why) {
        DepthGuard dg(depth_);
        if (depth_ > kMaxDepth) return Fail(why, "表达式嵌套深度超过上限（64 层）");
        if (!ParseXor(out, why)) return false;
        while (IsKw("OR")) {
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseXor(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (out.kind != Kind::Bool || rhs.kind != Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：OR 两侧必须是 BOOL";
                return false;
            }
            out = Value::Bool(out.i != 0 || rhs.i != 0);
        }
        return true;
    }

    bool ParseXor(Value& out, std::string& why) {
        if (!ParseAnd(out, why)) return false;
        while (IsKw("XOR")) {
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseAnd(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (out.kind != Kind::Bool || rhs.kind != Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：XOR 两侧必须是 BOOL";
                return false;
            }
            out = Value::Bool((out.i != 0) != (rhs.i != 0));
        }
        return true;
    }

    bool ParseAnd(Value& out, std::string& why) {
        if (!ParseCmp(out, why)) return false;
        // '&' 在 ST 里既是 AND 又是字符串连接；这里按操作数形态分流，
        // 与 IEC 的语义一致（BOOL 位与 / STRING 连接），不猜。
        while (IsKw("AND") || IsOp("&")) {
            const bool isAnd = IsKw("AND");
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseCmp(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (isAnd) {
                if (out.kind != Kind::Bool || rhs.kind != Kind::Bool) {
                    why = "第 " + std::to_string(col) + " 列：AND 两侧必须是 BOOL";
                    return false;
                }
                out = Value::Bool(out.i != 0 && rhs.i != 0);
            } else {
                if (out.kind == Kind::Str && rhs.kind == Kind::Str) {
                    out = Value::Str(out.s + rhs.s);
                } else if (out.kind == Kind::Bool && rhs.kind == Kind::Bool) {
                    out = Value::Bool(out.i != 0 && rhs.i != 0);
                } else {
                    why = "第 " + std::to_string(col) + " 列：'&' 只能连两个 STRING 或两个 BOOL";
                    return false;
                }
            }
        }
        return true;
    }

    bool ParseCmp(Value& out, std::string& why) {
        if (!ParseAdd(out, why)) return false;
        const char* op = nullptr;
        if (cur_.kind == Tok::Op) {
            if (cur_.text == "=") op = "=";
            else if (cur_.text == "<>") op = "<>";
            else if (cur_.text == "<") op = "<";
            else if (cur_.text == ">") op = ">";
            else if (cur_.text == "<=") op = "<=";
            else if (cur_.text == ">=") op = ">=";
        }
        if (op == nullptr) return true;   // 比较是**非结合**的：a = b = c 报错
        const std::string opText = op;
        const std::size_t col = cur_.col;
        if (!Advance(why)) return false;
        Value rhs;
        if (!ParseAdd(rhs, why)) return false;
        if (syntaxOnly_) { out = Value::Bool(false); return true; }
        bool res = false;
        if (out.kind == Kind::Str || rhs.kind == Kind::Str) {
            if (out.kind != Kind::Str || rhs.kind != Kind::Str) {
                why = "第 " + std::to_string(col) + " 列：字符串只能和字符串比较";
                return false;
            }
            if (opText == "=") res = out.s == rhs.s;
            else if (opText == "<>") res = out.s != rhs.s;
            else if (opText == "<") res = out.s < rhs.s;
            else if (opText == ">") res = out.s > rhs.s;
            else if (opText == "<=") res = out.s <= rhs.s;
            else res = out.s >= rhs.s;
        } else {
            if (out.kind == Kind::Bool || rhs.kind == Kind::Bool) {
                // BOOL 只允许 = / <>（大小比较没有意义，报错而不是给个次序）
                if (out.kind != rhs.kind) {
                    why = "第 " + std::to_string(col) + " 列：BOOL 不能和数值比较";
                    return false;
                }
                if (opText == "=") res = (out.i != 0) == (rhs.i != 0);
                else if (opText == "<>") res = (out.i != 0) != (rhs.i != 0);
                else {
                    why = "第 " + std::to_string(col) + " 列：BOOL 只能比较 = 或 <>";
                    return false;
                }
            } else {
                const bool real = out.kind == Kind::Real || rhs.kind == Kind::Real;
                const double a = real ? (out.kind == Kind::Real ? out.d : double(out.i)) : 0;
                const double b = real ? (rhs.kind == Kind::Real ? rhs.d : double(rhs.i)) : 0;
                const long long ai = out.i, bi = rhs.i;
                if (opText == "=") res = real ? a == b : ai == bi;
                else if (opText == "<>") res = real ? a != b : ai != bi;
                else if (opText == "<") res = real ? a < b : ai < bi;
                else if (opText == ">") res = real ? a > b : ai > bi;
                else if (opText == "<=") res = real ? a <= b : ai <= bi;
                else res = real ? a >= b : ai >= bi;
            }
        }
        out = Value::Bool(res);
        return true;
    }

    bool ParseAdd(Value& out, std::string& why) {
        if (!ParseMul(out, why)) return false;
        while (IsOp("+") || IsOp("-")) {
            const bool plus = IsOp("+");
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseMul(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (out.kind == Kind::Str || rhs.kind == Kind::Str) {
                why = "第 " + std::to_string(col) + " 列：字符串不支持 +/-（连接用 '&'）";
                return false;
            }
            if (out.kind == Kind::Bool || rhs.kind == Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：BOOL 不支持算术运算";
                return false;
            }
            const bool real = out.kind == Kind::Real || rhs.kind == Kind::Real;
            if (real) {
                const double a = out.kind == Kind::Real ? out.d : double(out.i);
                const double b = rhs.kind == Kind::Real ? rhs.d : double(rhs.i);
                out = Value::Real(plus ? a + b : a - b);
            } else {
                const uint64_t ua = static_cast<uint64_t>(out.i);
                const uint64_t ub = static_cast<uint64_t>(rhs.i);
                out = Value::Int(static_cast<long long>(plus ? ua + ub : ua - ub));
            }
        }
        return true;
    }

    bool ParseMul(Value& out, std::string& why) {
        if (!ParsePow(out, why)) return false;
        for (;;) {
            const bool mul = IsOp("*");
            const bool div = IsOp("/");
            const bool mod = IsKw("MOD");
            if (!mul && !div && !mod) break;
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParsePow(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (out.kind == Kind::Str || rhs.kind == Kind::Str) {
                why = "第 " + std::to_string(col) + " 列：字符串不支持算术运算";
                return false;
            }
            if (out.kind == Kind::Bool || rhs.kind == Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：BOOL 不支持算术运算";
                return false;
            }
            if (mod) {
                if (out.kind == Kind::Real || rhs.kind == Kind::Real) {
                    why = "第 " + std::to_string(col) + " 列：MOD 只支持整数";
                    return false;
                }
                if (rhs.i == 0) return Fail(why, "MOD 的除数为 0");
                if (out.i == std::numeric_limits<long long>::min() && rhs.i == -1) {
                    out = Value::Int(0);
                } else {
                    out = Value::Int(out.i % rhs.i);
                }
                continue;
            }
            const bool real = out.kind == Kind::Real || rhs.kind == Kind::Real;
            const double a = out.kind == Kind::Real ? out.d : double(out.i);
            const double b = rhs.kind == Kind::Real ? rhs.d : double(rhs.i);
            if (mul) {
                out = real ? Value::Real(a * b)
                           : Value::Int(static_cast<long long>(
                                 static_cast<uint64_t>(out.i) * static_cast<uint64_t>(rhs.i)));
                continue;
            }
            // 除法：两边都是整数时按 IEC 的整数除法（向零截断），不偷偷升级成浮点
            if (!real) {
                if (rhs.i == 0) return Fail(why, "除数为 0");
                if (out.i == std::numeric_limits<long long>::min() && rhs.i == -1) {
                    out = Value::Int(out.i);
                } else {
                    out = Value::Int(out.i / rhs.i);
                }
            } else {
                if (b == 0.0) return Fail(why, "除数为 0");
                out = Value::Real(a / b);
            }
        }
        return true;
    }

    // 幂运算优先级高于乘除（IEC 61131-3：2 * 3 ** 2 = 18）
    bool ParsePow(Value& out, std::string& why) {
        if (!ParseUnary(out, why)) return false;
        while (IsOp("**")) {
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            Value rhs;
            if (!ParseUnary(rhs, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); continue; }
            if (out.kind == Kind::Str || rhs.kind == Kind::Str) {
                why = "第 " + std::to_string(col) + " 列：字符串不支持算术运算";
                return false;
            }
            if (out.kind == Kind::Bool || rhs.kind == Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：BOOL 不支持算术运算";
                return false;
            }
            const double a = out.kind == Kind::Real ? out.d : double(out.i);
            const double b = rhs.kind == Kind::Real ? rhs.d : double(rhs.i);
            out = Value::Real(std::pow(a, b));
        }
        return true;
    }

    bool ParseUnary(Value& out, std::string& why) {
        DepthGuard dg(depth_);
        if (depth_ > kMaxDepth) return Fail(why, "表达式嵌套深度超过上限（64 层）");
        if (IsOp("-") || IsOp("+")) {
            const bool neg = IsOp("-");
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            if (!ParseUnary(out, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); return true; }
            if (out.kind == Kind::Int) {
                if (neg) out = Value::Int(static_cast<long long>(0ULL - static_cast<uint64_t>(out.i)));
                return true;
            }
            if (out.kind == Kind::Real) {
                if (neg) out = Value::Real(-out.d);
                return true;
            }
            why = "第 " + std::to_string(col) +
                  (neg ? " 列：只能对数值取负" : " 列：一元 '+' 只支持数值");
            return false;
        }
        if (IsKw("NOT")) {
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            if (!ParseUnary(out, why)) return false;
            if (syntaxOnly_) { out = Value::Bool(false); return true; }
            if (out.kind != Kind::Bool) {
                why = "第 " + std::to_string(col) + " 列：NOT 的操作数必须是 BOOL";
                return false;
            }
            out = Value::Bool(out.i == 0);
            return true;
        }
        return ParsePrimary(out, why);
    }

    bool ParsePrimary(Value& out, std::string& why) {
        if (IsOp("(")) {
            if (!Advance(why)) return false;
            if (!ParseOr(out, why)) return false;
            if (!IsOp(")")) return Fail(why, "缺少右括号");
            return Advance(why);
        }
        if (cur_.kind == Tok::Number || cur_.kind == Tok::String) {
            out = cur_.value;
            return Advance(why);
        }
        if (cur_.kind == Tok::Ident) {
            if (IsKw("TRUE") || IsKw("FALSE")) {
                out = Value::Bool(IsKw("TRUE"));
                return Advance(why);
            }
            const std::string name = cur_.text;
            const std::size_t col = cur_.col;
            if (!Advance(why)) return false;
            // 名字后面紧跟 '(' = 函数调用（文法里变量名后面不可能有 '('）
            if (IsOp("(")) return ParseCall(name, col, out, why);
            if (syntaxOnly_) {
                out = Value::Bool(false);
                return true;
            }
            if (!lookup_) {
                why = "第 " + std::to_string(col) + " 列：没有变量表，'" + name + "' 无法求值";
                return false;
            }
            if (!lookup_(name, out)) {
                why = "第 " + std::to_string(col) + " 列：没有变量 '" + name + "'";
                return false;
            }
            return true;
        }
        if (cur_.kind == Tok::End) return Fail(why, "表达式不完整");
        return Fail(why, "这里不该出现 '" + TextOf(cur_) + "'");
    }

    // 实参表：cur_ == '('。每个实参记下"它是不是一个裸变量名"（位宽与转换要用）。
    bool ParseCall(const std::string& name, std::size_t col, Value& out, std::string& why) {
        if (!Advance(why)) return false;
        std::vector<Arg> args;
        if (!IsOp(")")) {
            for (;;) {
                Arg a;
                a.col = cur_.col;
                // 裸变量名 = 实参恰好消耗那**一个** token（不受尾随空格影响）。
                const bool bare = cur_.kind == Tok::Ident && !IsKw("TRUE") && !IsKw("FALSE");
                const std::string bareName = bare ? cur_.text : std::string();
                const std::size_t startTok = tokCount_;
                if (!ParseOr(a.v, why)) return false;
                if (bare && typeOf_ && tokCount_ == startTok + 1)
                    a.type = typeOf_(bareName);
                args.push_back(std::move(a));
                if (!IsOp(",")) break;
                if (!Advance(why)) return false;
            }
        }
        if (!IsOp(")")) return Fail(why, "函数调用的实参表缺少右括号");
        if (!Advance(why)) return false;
        return CallFunction(name, col, args, syntaxOnly_, userCall_, allowUserFunc_, out, why);
    }

    Lexer lex_;
    const Lookup& lookup_;
    const TypeOf& typeOf_;
    const UserCall& userCall_;
    const AllowUserFunc& allowUserFunc_;
    Token cur_;
    std::size_t tokCount_ = 0;
    int depth_ = 0;
    bool syntaxOnly_ = false;
};

} // namespace

bool Eval(const std::string& text, const Lookup& lookup, Value& out, std::string& why) {
    static const TypeOf kNoTypes;
    static const UserCall kNoUserCall;
    return Eval(text, lookup, kNoTypes, kNoUserCall, out, why);
}

bool Eval(const std::string& text, const Lookup& lookup, const TypeOf& typeOf, Value& out,
          std::string& why) {
    static const UserCall kNoUserCall;
    return Eval(text, lookup, typeOf, kNoUserCall, out, why);
}

bool Eval(const std::string& text, const Lookup& lookup, const TypeOf& typeOf,
          const UserCall& userCall, Value& out, std::string& why) {
    why.clear();
    static const AllowUserFunc kNoAllow;
    Parser p(text, lookup, typeOf, userCall, kNoAllow, /*syntaxOnly=*/false);
    return p.Run(out, why);
}

bool Validate(const std::string& text, std::string& why) {
    static const AllowUserFunc kNoAllow;
    return Validate(text, kNoAllow, why);
}

bool Validate(const std::string& text, const AllowUserFunc& allowUserFunc, std::string& why) {
    why.clear();
    Value ignored;
    static const Lookup kNoVariables;
    static const TypeOf kNoTypes;
    static const UserCall kNoUserCall;
    Parser p(text, kNoVariables, kNoTypes, kNoUserCall, allowUserFunc, /*syntaxOnly=*/true);
    return p.Run(ignored, why);
}

std::string Format(const Value& v) {
    char buf[64];
    switch (v.kind) {
        case Kind::Int:
            std::snprintf(buf, sizeof(buf), "%lld", v.i);
            return buf;
        case Kind::Bool:
            return v.i != 0 ? "TRUE" : "FALSE";
        case Kind::Real: {
            // 非有限数给 IEC 的写法，不是 printf 的 "nan"/"inf"：前者一眼能看出
            // 是个"算坏了"的特值。Eval 正常路径已经把这类结果当失败了，这里兜底
            // 是为了别让别处直接构造的值打出小写字母混进数字列。
            if (std::isnan(v.d)) return "NaN";
            if (std::isinf(v.d)) return v.d > 0 ? "Inf" : "-Inf";
            // 大实数或极小非零实数改用科学计数法，避免 %.6f 在 64 字节缓冲中截断
            if (std::fabs(v.d) >= 1e15 || (v.d != 0.0 && std::fabs(v.d) < 1e-6)) {
                std::snprintf(buf, sizeof(buf), "%.12g", v.d);
                return buf;
            }
            // 去掉多余的尾零：12.500000 打 12.5，12.000000 打 12
            std::snprintf(buf, sizeof(buf), "%.6f", v.d);
            std::string s(buf);
            const std::size_t dot = s.find('.');
            if (dot != std::string::npos) {
                std::size_t end = s.find_last_not_of('0');
                if (end == dot) --end;   // 全零：连小数点一起去掉
                s = s.substr(0, end + 1);
            }
            return s;
        }
        case Kind::Str:
            return "'" + v.s + "'";
    }
    return std::string();
}

} // namespace expreval
} // namespace ladderapp
