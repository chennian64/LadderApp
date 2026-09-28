#include "StCodegen.hpp"

#include <cctype>
#include <cmath>
#include <utility>

#include "StParser.hpp"  // StIsOpFuncName（POU 名与标准运算符函数重名的检查）

#include "ladderapp/common/DirectAddr.hpp"  // 直接寻址解码（与运行期映像同一判据）

namespace ladderapp::st {

namespace {
// IR Op 常量（与 third_party/ladder/intcode.h 及 common IrModel 一致）
constexpr int kSetBit = 1;         // INT_SET_BIT
constexpr int kClearBit = 2;       // INT_CLEAR_BIT
constexpr int kVarToLit = 4;       // INT_SET_VARIABLE_TO_LITERAL
constexpr int kVarToVar = 5;       // INT_SET_VARIABLE_TO_VARIABLE
constexpr int kAdd = 7;            // INT_SET_VARIABLE_ADD
constexpr int kSub = 8;            // INT_SET_VARIABLE_SUBTRACT
constexpr int kMul = 9;            // INT_SET_VARIABLE_MULTIPLY
constexpr int kDiv = 10;           // INT_SET_VARIABLE_DIVIDE（除零=0，由解释器保证）
constexpr int kAnd = 24;           // INT_SET_VARIABLE_AND
constexpr int kShl = 20;           // INT_SET_VARIABLE_SHL
constexpr int kShr = 21;           // INT_SET_VARIABLE_SHR
constexpr int kSetVarBit = 18;     // INT_SET_VARIABLE_BIT（var.bit := 1）
constexpr int kClrVarBit = 19;     // INT_CLEAR_VARIABLE_BIT（var.bit := 0）
constexpr int kIfBitSetInVar = 55;     // INT_IF_BIT_SET_IN_VAR
constexpr int kIfBitClearInVar = 56;   // INT_IF_BIT_CLEAR_IN_VAR
constexpr int kOr = 25;            // INT_SET_VARIABLE_OR
constexpr int kXor = 26;           // INT_SET_VARIABLE_XOR
constexpr int kNot = 27;           // INT_SET_VARIABLE_NOT（!v → 0/1）
constexpr int kMod = 28;           // INT_SET_VARIABLE_MOD
constexpr int kIfBitSet = 50;      // INT_IF_BIT_SET
constexpr int kIfBitClear = 51;    // INT_IF_BIT_CLEAR
constexpr int kIfLesLit = 52;      // INT_IF_VARIABLE_LES_LITERAL
constexpr int kIfEqVar = 53;       // INT_IF_VARIABLE_EQUALS_VARIABLE
constexpr int kIfGrtVar = 54;      // INT_IF_VARIABLE_GRT_VARIABLE
constexpr int kElse = 60;          // INT_ELSE
constexpr int kEndIf = 61;         // INT_END_IF
constexpr int kJmp = 111;          // INT_JMP（literal=目标 0 基下标）
constexpr int kJmpIfBitClear = 112; // INT_JMP_IF_BIT_CLEAR
constexpr int kJmpIfBitSet = 113;  // INT_JMP_IF_BIT_SET
constexpr int kElemBase = ir::OP_ELEM_BASE;
constexpr int kElemAppendStr = ir::OP_ELEM_APPEND_STR;
constexpr int kElemAppendIdx = ir::OP_ELEM_APPEND_IDX;
constexpr int kElemLoad = ir::OP_ELEM_LOAD;
constexpr int kElemStore = ir::OP_ELEM_STORE;
constexpr int kIsqrt = ir::OP_ISQRT;
// 浮点变体（编号集中在 IrModel.hpp，避免与 intcode.h 的 1-31/50-61 抢号）
constexpr int kFIfLesLit = ir::OP_IF_FVAR_LES_LITERAL;
constexpr int kFIfEqVar = ir::OP_IF_FVAR_EQUALS_VARIABLE;
constexpr int kFIfGrtVar = ir::OP_IF_FVAR_GRT_VARIABLE;
constexpr int kFVarToLit = ir::OP_SET_VAR_TO_REAL;
constexpr int kFAdd = ir::OP_FADD, kFSub = ir::OP_FSUB, kFMul = ir::OP_FMUL,
              kFDiv = ir::OP_FDIV, kFMod = ir::OP_FMOD, kFneg = ir::OP_FNEG,
              kFsqrt = ir::OP_FSQRT, kFabs = ir::OP_FABS;
constexpr int kFVarToVar = ir::OP_FVAR_TO_VAR;
constexpr int kITor = ir::OP_ITOR, kRtoi = ir::OP_RTOI, kRoundF = ir::OP_ROUNDF;
constexpr int kCeil = ir::OP_CEIL, kFloor = ir::OP_FLOOR;
constexpr int kPtrOf = ir::OP_PTR_OF, kDerefLoad = ir::OP_DEREF_LOAD,
              kDerefStore = ir::OP_DEREF_STORE;
constexpr int kRol = 22, kRor = 23;   // INT_SET_VARIABLE_ROL / ROR
constexpr int kFsIn = ir::OP_FSIN, kFsCos = ir::OP_FCOS, kFtAn = ir::OP_FTAN,
              kFaSin = ir::OP_FASIN, kFaCos = ir::OP_FACOS, kFaTan = ir::OP_FATAN,
              kFExp = ir::OP_FEXP, kFLn = ir::OP_FLN, kFLog = ir::OP_FLOG,
              kFPow = ir::OP_FPOW;
// 字符串 Op（值模型见 common/IrModel.hpp 的 OP_STR_* 段说明）
constexpr int kStrLit = ir::OP_SET_VAR_TO_STR;   // n1 := literal(Str)，aux = 容量
constexpr int kStrAssign = ir::OP_STR_ASSIGN;    // n1 := n2，aux = 容量
constexpr int kStrLen = ir::OP_STR_LEN, kStrCat = ir::OP_STR_CAT,
              kStrLeft = ir::OP_STR_LEFT, kStrRight = ir::OP_STR_RIGHT,
              kStrFind = ir::OP_STR_FIND;
constexpr int kIfStrEq = ir::OP_IF_STR_EQUALS, kIfStrLt = ir::OP_IF_STR_LESS;
constexpr int kTrapRange = ir::OP_TRAP_RANGE;
constexpr int kTrapEnum = ir::OP_TRAP_ENUM;   // 枚举转换无匹配 → 停段
constexpr int kStrToInt = ir::OP_STR_TO_INT, kStrToReal = ir::OP_STR_TO_REAL,
              kStrFromInt = ir::OP_STR_FROM_INT, kStrFromReal = ir::OP_STR_FROM_REAL;
// 窄串 ↔ 宽串转码（IEC 不规定编码，本项目约定 STRING 的字节按 Latin-1 码位解释）
constexpr int kStrToWStr = ir::OP_STR_TO_WSTR, kWStrToStr = ir::OP_WSTR_TO_STR;
// 日期时间族 ↔ 文本（aux 带种类，见 IrModel.hpp 的 OP_TIME_FORMAT 注释）
constexpr int kTimeFormat = ir::OP_TIME_FORMAT, kStrToTime = ir::OP_STR_TO_TIME,
            kTimeNow = ir::OP_TIME_NOW;
// BCD 互转（aux = 位串侧位宽，见 IrModel.hpp 的 OP_BCD_TO_BIN 注释）
constexpr int kBcdToBin = ir::OP_BCD_TO_BIN, kBinToBcd = ir::OP_BIN_TO_BCD;

// 基本类型 → 日期时间种类编码（0=TIME 1=DATE 2=TOD 3=DT）
long long TimeKindAux(StBasicType b) {
    switch (b) {
        case StBasicType::Date: return 1;
        case StBasicType::Tod:  return 2;
        case StBasicType::Dt:   return 3;
        default: return 0;   // TIME 与"未标注"都按 TIME
    }
}

// BCD 族的名字/值助手（下面 TypeOfExpr/IsKnownCall 就要用，所以定义在前）

// BCD（压缩十进制）族只是**函数名上的前后缀**，不是可声明类型：参考的
// 类型表（iec_bison.yy）里没有 _BCD，声明不出来，能写的只有库里列出的
// 转换函数（matiec lib/standard_functions.txt:467-530），拼法两种
//   编码  <BIN>_TO_BCD_<BITS>，以及同宽简写 <BIN>_TO_BCD
//   解码  <BITS>_BCD_TO_<BIN>，以及不限宽简写 BCD_TO_<BIN>
// 这里把位串侧的名字剥回 BYTE/WORD/DWORD/LWORD，之后所有检查（实参类型
// 一致性、常量范围、窄化）就与普通转换共用一条通道，只在数值段换成 BCD Op。
struct BcdForm {
    bool encode = false;     // true: 二进制 → BCD；false: BCD → 二进制
    std::string bitsName;    // 位串侧类型名；空 = 得由实参定宽度（解码简写）
};

static bool HasUpperSuffix(const std::string& s, const std::string& suf) {
    return s.size() > suf.size() &&
           s.compare(s.size() - suf.size(), suf.size(), suf) == 0;
}

// 位串型：BCD 的物理承载（每 4 位存一位十进制数字）
static bool IsBitStringId(StBasicType b) {
    return b == StBasicType::Byte || b == StBasicType::Word ||
           b == StBasicType::Dword || b == StBasicType::Lword;
}

// 与给定类型名同宽的位串型：这就是参考里 <BIN>_TO_BCD 简写的目标宽度
// （重载表按"同宽"给出 USINT→BYTE、UINT→WORD、UDINT→DWORD、ULINT→LWORD）。
static std::string BitStringOfSameWidth(const std::string& typeName) {
    const StBasicTypeInfo* s = StFindBasic(StClassifyBasic(typeName));
    if (s == nullptr) return std::string();
    for (const StBasicTypeInfo& t : StBasicTypes())
        if (t.bits == s->bits && IsBitStringId(t.id)) return t.name;
    return std::string();
}

// 名字形态判定（不查类型表，所以 TypeOfExpr 这类"不能报错"的场合也能用）。
// 两端都写 BCD（BCD_TO_BCD）不是参考里的拼法，返回 false 让它落回普通转换的
// "不是基本类型"报错。
static bool MatchBcdForm(const std::string& srcUpper, const std::string& dstUpper,
                         BcdForm* out) {
    static const std::string kBcd = "BCD", kSuf = "_BCD";
    if (srcUpper == kBcd && dstUpper == kBcd) return false;
    if (dstUpper == kBcd ||
        (dstUpper.size() > 4 && dstUpper.compare(0, 4, "BCD_") == 0)) {
        out->encode = true;
        out->bitsName = dstUpper == kBcd ? BitStringOfSameWidth(srcUpper)
                                         : dstUpper.substr(4);
        return true;
    }
    if (srcUpper == kBcd || HasUpperSuffix(srcUpper, kSuf)) {
        out->encode = false;
        out->bitsName = srcUpper == kBcd ? std::string()
                                         : srcUpper.substr(0, srcUpper.size() - 4);
        return true;
    }
    return false;
}

// BCD 侧只能是整数/位串：日期时间虽然用 int64 存，但它是"时间"而不是数字，
// 实型/字符串/BOOL 更没有十进制半字节的表示。
static bool IsBcdBinarySide(const StBasicTypeInfo& t) {
    return !t.isReal && !t.isString && t.id != StBasicType::Bool &&
           !StIsTimeFamily(t.id);
}

// 十进制 → BCD 位模式：逐位取模、每 4 位拼装（参考的 __uint_to_bcd 同法）。
// 放不下的最高位数字直接丢弃 —— 与参考一致，越界由调用方在更早处查住。
static long long BcdEncode(long long v) {
    long long res = v % 10, shift = 4;
    while ((v /= 10) != 0) {
        res |= (v % 10) << shift;
        shift += 4;
    }
    return res;
}

// BCD 位模式 → 十进制：只在位串宽度的半字节内解（参考的 __test_bcd 逐半字节判
// 大于 9 即非法）。返回 false 表示输入不是合法 BCD。
static bool BcdDecode(long long raw, int bits, long long* out) {
    long long res = 0, factor = 1;
    unsigned long long u = static_cast<unsigned long long>(raw);
    for (int i = 0; i < bits / 4; ++i) {
        const unsigned long long nib = u & 0xFull;
        if (nib > 9) return false;
        res += static_cast<long long>(nib * factor);
        factor *= 10;
        u >>= 4;
    }
    *out = res;
    return true;
}
// POU 互调：与梯形图 ELEM_ST_CALL 完全同形的调用 Op，装载期由 common/StLink 内联
constexpr int kStCall = ir::OP_ST_CALL;
// name3 分块上限（与 third_party/ladder/intcode.cpp 的 MAX_NAME_LEN-1 一致：
// 续行收集器按 ',' 原样拼回，所以只能在整对 "形参=实参" 之间断行）
constexpr size_t kStCallChunkMax = 127;

constexpr int kMaxAliasDepth = 32;

bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}

// EN/ENO 是隐式接口成员：IEC 61131-3 的 parameter 列表里没有它们，matiec 也把它们
// 单列成 en_param_declaration / eno_param_declaration（iec_bison.yy:3808/4093）。
// 所以位置实参跳过这两个名字，命名形式可以不给，缺省由 common/StLink 注入 EN := TRUE
// （"未连接即 TRUE"）。
bool IsImplicitEnEno(const std::string& name) {
    return IEquals(name, "EN") || IEquals(name, "ENO");
}

size_t ExplicitFormalCount(const std::vector<StParamInfo>& formals) {
    size_t n = 0;
    for (const StParamInfo& p : formals)
        if (!IsImplicitEnEno(p.name)) ++n;
    return n;
}

// UTF-8 码点计数（与解释器 IrInterpreter.cpp 的同名判据一致）：续字节 10xxxxxx
// 不计数，其余都算一个码点起点。编译期只用它判 WCHAR 初值"是不是单个字符"。
size_t Utf8Len(const std::string& s) {
    size_t n = 0;
    for (size_t i = 0; i < s.size(); ++i)
        if ((static_cast<unsigned char>(s[i]) & 0xC0) != 0x80) ++n;
    return n;
}

std::string ToLowerCopy(const std::string& s) {
    std::string r = s;
    for (char& c : r)
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

// FB 实例不是标量变量：实例状态是 "<实例名>_<形参/内部名>" 形式的槽，由 StLink
// 在装载期按实例前缀铺开。任何"当值读/当成员宿主"的用法都必须报错而不是读到
// 一个不存在的槽（那会静默给出 0）。输入/输出都经调用实参绑定。
std::string FbInstanceUseMsg(const std::string& name, const std::string& fbType) {
    return "FB 实例 '" + name + "'（" + fbType + "）不能这样使用：请写调用语句 " +
           name + "(IN := …, Q => …)，输出用 '=>' 绑到变量";
}

// ---- 比较运算的操作数候选类型（同型判据，见 StCodegen::ComparisonCands）----

// matiec 的整数字面量候选集（fill_candidate_datatypes.cc:773-790）再按数值范围过滤
// （remove_incompatible_datatypes:323-362）：BOOL 只留 0/1、USINT/BYTE 只留 0..255……
// 取负的字面量（neg_integer_c，:820-829）只登记整型，没有 BOOL/位串。
// 唯一有意放宽的一行是 REAL/LREAL：matiec 的候选集里没有实型，所以 `realTemp > 100`
// 在它那里是 "Data type mismatch"；字面量到 double 是精确转换，这里放行，免得实数
// 比较非要给每个整数字面量补 ".0"。
void PushIntLitCands(long long v, bool negated, std::vector<std::string>* out) {
    if (!negated) {
        if (v >= 0 && v <= 1) out->push_back("BOOL");
        if (v >= 0 && v <= 255) { out->push_back("USINT"); out->push_back("BYTE"); }
        if (v >= 0 && v <= 65535) { out->push_back("UINT"); out->push_back("WORD"); }
        if (v >= 0 && v <= 4294967295LL) {
            out->push_back("UDINT");
            out->push_back("DWORD");
        }
    }
    if (v >= -128 && v <= 127) out->push_back("SINT");
    if (v >= -32768 && v <= 32767) out->push_back("INT");
    if (v >= -2147483648LL && v <= 2147483647LL) out->push_back("DINT");
    out->push_back("LINT");
    if (!negated) out->push_back("LWORD");   // 64 位宽：整数字面量总放得进 LWORD
    // ULINT 与 LWORD 同理：非负字面量总放得进无符号 64 位。matiec 的 ANY_INT 候选集
    // 本来就有 ULINT（fill_candidate_datatypes.cc:55），漏掉它会让标准库计数器的
    // `Q := CV <= 0;`（CV : ULINT）被判成"两侧不同型"。
    if (!negated) out->push_back("ULINT");
    out->push_back("REAL");
    out->push_back("LREAL");
}

// 实数字面量的候选只有 REAL/LREAL（fill_candidate_datatypes.cc:794-800），
// 超出 float 范围时 REAL 被移出，只剩 LREAL
void PushRealLitCands(double v, std::vector<std::string>* out) {
    if (!std::isinf(v) && std::fabs(v) <= 3.402823466e+38) out->push_back("REAL");
    out->push_back("LREAL");
}

// 日期时间字面量的类型名（"T#1s" → TIME）；普通整数字面量与类型限定字面量返回 nullptr
const char* TimeLitTypeName(const std::string& litText) {
    const size_t hash = litText.find('#');
    if (hash == std::string::npos || hash == 0) return nullptr;
    if (!std::isalpha(static_cast<unsigned char>(litText[0]))) return nullptr;  // 16#FF 之类
    const StBasicTypeInfo* info = StFindBasic(StTimeLiteralType(litText.substr(0, hash)));
    return info != nullptr ? info->name : nullptr;
}

// 直接变量地址归一/宽度：判据在 common/DirectAddr.hpp（语法、链接、运行期映像、
// 编辑器校验共用同一份），这里只做"宽度字母 → 基本类型身份"的最后一公里。
// %MW8_000 与 %MW8000 是同一个存储单元，必须落进同一个键名——否则声明侧写一种
// 形式、表达式里写另一种形式，就会静默分裂成两个互不相干的变量。
std::string NormalizeDirectAddr(const std::string& a) {
    return NormalizeDirectAddrText(a);
}

// 地址的宽度字母 → 基本类型（IEC 61131-3：X=位、B=字节、W=字、D=双字、L=长字）。
// 没写宽度字母（%Q0 这类）时不猜宽度，返回 nullptr 走"未标注类型"的既有路径。
// 非法形态（%MW0.9 这类位号越界、%5 缺区前缀）也给 nullptr：由调用侧按"未标注"
// 处理，精确报错交给地址校验那一层，别在这里含糊掉。
const StBasicTypeInfo* DirectWidth(const std::string& addr) {
    const DirectAddr d = ParseDirectAddr(addr);
    if (!d.ok) return nullptr;
    switch (d.bits) {
        case 1:  return StFindBasic(StBasicType::Bool);
        case 8:  return StFindBasic(StBasicType::Byte);
        case 16: return StFindBasic(StBasicType::Word);
        case 32: return StFindBasic(StBasicType::Dword);
        case 64: return StFindBasic(StBasicType::Lword);
        default: return nullptr;   // 未写宽度字母
    }
}

// 未完成定位（AT %I* / %QW*）的宽度字母 → 类型信息。没写字母返回 nullptr
// （= 宽度也待配置定，此时连宽度一致性都无从判）。ParseDirectAddr 判不出这种
// 形态（它要求有偏移），所以这里只看字母，不复用 DirectWidth。
const StBasicTypeInfo* IncompleteWidth(const std::string& addr) {
    if (addr.size() < 3 || addr.back() != '*') return nullptr;
    switch (addr[addr.size() - 2]) {
        case 'X': return StFindBasic(StBasicType::Bool);
        case 'B': return StFindBasic(StBasicType::Byte);
        case 'W': return StFindBasic(StBasicType::Word);
        case 'D': return StFindBasic(StBasicType::Dword);
        case 'L': return StFindBasic(StBasicType::Lword);
        default: return nullptr;   // %I*：%I 之后直接是 *，没写宽度字母
    }
}
} // namespace

StCodegen::StCodegen(std::string pouName, StPouKind kind, std::string returnType,
                     const std::vector<std::string>& externalVars,
                     const StTypeTable* types, const StPouCatalog* catalog)
    : pou_(std::move(pouName)), kind_(kind), returnType_(std::move(returnType)),
      types_(types), catalog_(catalog) {
    for (const auto& v : externalVars) {  // 外部标量（重名取首个注册的大小写）
        canonNames_.emplace(ToLowerCopy(v), v);
        varTypes_[v] = TypeInfo{};
    }
}

long long StCodegen::Here() const { return static_cast<long long>(out_->size()); }

int StCodegen::Emit(int op, const std::string& n1, const std::string& n2,
                    const std::string& n3, IrValue lit, long long aux) {
    IrOp o;
    o.op = op;
    o.name1 = n1;
    o.name2 = n2;
    o.name3 = n3;
    o.literal = lit;
    o.aux = aux;
    out_->push_back(std::move(o));
    lines_.push_back(curLine_);
    return static_cast<int>(out_->size() - 1);
}

void StCodegen::Fixup(size_t at, long long target) {
    (*out_)[at].literal = target;
}

std::string StCodegen::NewTemp() {
    return "$st_" + pou_ + "_" + std::to_string(tempN_++);
}

void StCodegen::Fail(const StPos& pos, const std::string& msg) const {
    throw StDiag{pos.line, pos.col, msg};
}

void StCodegen::FailUnresolved(const StPos& pos, const std::string& msg,
                               const std::string& symbol) const {
    StDiag d{pos.line, pos.col, msg};
    d.symbol = symbol;
    throw d;
}

bool StCodegen::ConstLiteral(const StExpr& e, long long* v) {
    if (e.kind == StExprKind::Literal && !e.literal.IsReal()) {
        *v = e.literal.AsInt();
        return true;
    }
    if (e.kind == StExprKind::Unary && e.uop == StUnaryOp::Neg &&
        e.a->kind == StExprKind::Literal && !e.a->literal.IsReal()) {
        *v = -e.a->literal.AsInt();
        return true;
    }
    // 常量算术折叠（matiec 的 constant_propagation 阶段做的是同一件事）。
    // 不折就漏掉一整类检查：`x : INT; x := 40000 + 40000;` 与
    // `x : INT(0..10); x := 0 - 1;` 都会绕过"常量→类型"的范围校验，因为赋值侧
    // 看到的不是字面量而是二元表达式。只折 +,-,*（DIV/MOD 涉及除零语义、
    // ** 可能爆炸性增长，都不折；任一侧是实数字面量也不折，交给浮点路径）。
    if (e.kind == StExprKind::Binary &&
        (e.bop == StBinaryOp::Add || e.bop == StBinaryOp::Sub ||
         e.bop == StBinaryOp::Mul)) {
        long long l = 0, r = 0;
        if (!ConstLiteral(*e.a, &l) || !ConstLiteral(*e.b, &r)) return false;
        if (e.bop == StBinaryOp::Add) {
            if ((r > 0 && l > 0x7FFFFFFFFFFFFFFFLL - r) ||
                (r < 0 && l < (-9223372036854775807LL - 1) - r)) return false;
            *v = l + r;
        } else if (e.bop == StBinaryOp::Sub) {
            if ((r < 0 && l > 0x7FFFFFFFFFFFFFFFLL + r) ||
                (r > 0 && l < (-9223372036854775807LL - 1) + r)) return false;
            *v = l - r;
        } else {
            // 乘法判溢：先摘掉 0 与 -1 两个会让除法本身越界的因子
            //（LLONG_MIN / -1 在大多数平台上就是 UB）
            constexpr long long kMin = -9223372036854775807LL - 1;
            constexpr long long kMax = 0x7FFFFFFFFFFFFFFFLL;
            if (l == 0 || r == 0) { *v = 0; return true; }
            if (r == -1) { if (l == kMin) return false; *v = -l; return true; }
            if (l > kMax / r || l < kMin / r) return false;
            *v = l * r;
        }
        return true;
    }
    return false;
}

// 编译期整型常量折叠（只给"除数是常量 0"这类体检用）：字面量、取负，以及
// 两侧都能算出来的 + - * /。算不出来就返回 false（运行时才知道的走运行时）。
bool StCodegen::TryConstInt(const StExpr& e, long long* v) {
    if (ConstLiteral(e, v)) return true;
    if (e.kind != StExprKind::Binary) return false;
    long long a = 0, b = 0;
    if (!TryConstInt(*e.a, &a) || !TryConstInt(*e.b, &b)) return false;
    switch (e.bop) {
    case StBinaryOp::Add: *v = a + b; return true;
    case StBinaryOp::Sub: *v = a - b; return true;
    case StBinaryOp::Mul: *v = a * b; return true;
    case StBinaryOp::Div:
        if (b == 0) return false;   // 嵌套的除零由内层自己报
        if (a == (-9223372036854775807LL - 1) && b == -1)
            return false;   // 商溢出 int64：x86 上是硬件除法异常（编译进程终止），
                            // 交运行期按解释器的钳位口径处理
        *v = a / b;
        return true;
    default: return false;
    }
}

bool StCodegen::ConstRealLiteral(const StExpr& e, double* v) {
    if (e.kind == StExprKind::Literal && e.literal.IsReal()) {
        *v = e.literal.AsReal();
        return true;
    }
    if (e.kind == StExprKind::Unary && e.uop == StUnaryOp::Neg &&
        e.a->kind == StExprKind::Literal && e.a->literal.IsReal()) {
        *v = -e.a->literal.AsReal();
        return true;
    }
    return false;
}

// ---- 类型解析 ----

StCodegen::TypeInfo StCodegen::ResolveType(const std::string& name,
                                           const StPos& pos, int depth) {
    // 基本类型必须留住类型身份（规范大写名）：宽度/符号/浮点判据都从这里来。
    // 原来一律返回空 TypeInfo，导致 INT 与 BYTE、（将来的）REAL 在生成期无法区分。
    if (const StBasicTypeInfo* b = StFindBasic(StClassifyBasic(name))) {
        TypeInfo t;
        t.k = TypeInfo::K::Scalar;
        t.name = b->name;
        return t;
    }
    if (depth > kMaxAliasDepth)
        Fail(pos, "类型别名循环引用 '" + name + "'");
    if (types_ == nullptr)
        FailUnresolved(pos, "未知类型 '" + name + "'（工程未声明 TYPE 数据类型？）", name);
    auto ai = types_->aliases.find(name);
    if (ai != types_->aliases.end()) {
        TypeInfo t = ResolveType(ai->second.type, pos, depth + 1);
        // 别名带的子范围跟着走（TYPE MyR : INT(0..100); x : MyR;）
        if (ai->second.hasSub) {
            t.hasSub = true;
            t.subLo = ai->second.subLo;
            t.subHi = ai->second.subHi;
        }
        return t;
    }
    auto si = types_->structs.find(name);
    if (si != types_->structs.end()) {
        TypeInfo t;
        t.k = TypeInfo::K::Struct;
        t.name = name;
        t.members = &si->second;
        return t;
    }
    auto ei = types_->enums.find(name);
    if (ei != types_->enums.end()) {
        TypeInfo t;
        t.k = TypeInfo::K::Enum;
        t.name = name;
        return t;
    }
    // 也可能是"被调 FB 还没编进来"：名字填进 symbol，宿主据此做前向引用重试
    FailUnresolved(pos, "未知类型 '" + name + "'", name);
}

StCodegen::TypeInfo StCodegen::VarType(const std::string& name, const StPos& pos,
                                       std::string* canon) {
    auto it = canonNames_.find(ToLowerCopy(name));
    if (it == canonNames_.end()) {
        const std::string addr = NormalizeDirectAddr(name);
        // 地址的另一种写法（下划线/大小写）可能已随 AT 声明登记过
        const auto ait = canonNames_.find(ToLowerCopy(addr));
        if (ait != canonNames_.end()) {
            if (canon != nullptr) *canon = ait->second;
            return varTypes_[ait->second];
        }
        // 裸直接变量：matiec 的 direct_variable 是合法的变量引用，不要求先声明
        //（"x AT %MW8000" 只是给同一单元再起个名字）。这里按地址自建槽，宽度取自
        // 地址的 X/B/W/D/L 字母；运行期由 IrInterpreter 引到 I/O 映像上，于是
        // %MW0 与 %MB0/%MX0.3 是同一格内存的不同视图。
        if (!addr.empty() && addr[0] == '%') {
            // 形态必须解析得出来：%MX0.9（位号越出 X 的 0..7）、%5（缺区前缀）这类
            // 写错的地址如果放行，解释器不会把它当地址，于是静默退化成"名字恰好带
            // % 的普通槽"，与同一格的其它写法各写各的。
            const DirectAddr d = ParseDirectAddr(addr);
            if (!d.ok)
                Fail(pos, "直接地址形态非法 '" + name +
                              "'（写法：%[I|Q|M][X|B|W|D|L][偏移[.位号]]，"
                              "位号上界由宽度字母决定：X/B=0..7、W=0..15、D=0..31、L=0..63）");
            TypeInfo t;
            if (const StBasicTypeInfo* w = DirectWidth(addr)) t.name = w->name;
            canonNames_.emplace(ToLowerCopy(addr), addr);
            varTypes_[addr] = t;
            if (canon != nullptr) *canon = addr;
            return t;
        }
        Fail(pos, "未声明变量 '" + name + "'");
    }
    if (canon != nullptr) *canon = it->second;
    return varTypes_[it->second];
}

long long StCodegen::EnumValue(const std::string& scoped, const StPos& pos) {
    const size_t hash = scoped.find('#');
    if (hash == std::string::npos)
        Fail(pos, "内部错误：枚举引用缺少 '#'：" + scoped);
    const std::string tn = scoped.substr(0, hash);
    const std::string vn = scoped.substr(hash + 1);
    if (types_ != nullptr) {
        // 类型名可经别名链指向枚举（TYPE M2 : Mode; → M2#值）
        std::string cur = tn;
        for (int depth = 0; depth <= kMaxAliasDepth; ++depth) {
            auto it = types_->enums.find(cur);
            if (it != types_->enums.end()) {
                for (const auto& [n, v] : it->second)
                    if (IEquals(n, vn.c_str())) return v;
                Fail(pos, "枚举 '" + tn + "' 中没有值 '" + vn + "'");
            }
            auto ai = types_->aliases.find(cur);
            if (ai == types_->aliases.end()) break;
            cur = ai->second.type;
        }
    }
    Fail(pos, "未知枚举类型 '" + tn + "'");
}

std::string StCodegen::FindEnumValueOwner(const std::string& valueName,
                                          bool* ambiguous) const {
    if (ambiguous != nullptr) *ambiguous = false;
    if (types_ == nullptr) return "";
    std::string owner;
    for (const auto& [tn, vals] : types_->enums)
        for (const auto& [vn, v] : vals)
            if (IEquals(vn, valueName.c_str())) {
                if (!owner.empty()) {
                    if (ambiguous != nullptr) *ambiguous = true;
                    return "";
                }
                owner = tn;
            }
    return owner;
}

// 整数二元运算（算术与位运算）的结果类型：IEC 把操作数提升到较宽类型后运算、结果
// 同宽。这里把它算出来，`b : BYTE; b := w - 1;`（w 是 INT）这类收窄才有判据 ——
// 右值不带身份时隐式收窄检查等于空转。两侧都判不出来（外部变量、LD 位名、字面量）
// 时返回未标注，沿用"判不了就不拦"的既有口径。
StCodegen::TypeInfo StCodegen::ArithResultType(const StExpr& a, const StExpr& b,
                                               StBinaryOp op) {
    const TypeInfo ta = TypeOfExpr(a), tb = TypeOfExpr(b);
    if (ta.IsString() || tb.IsString()) return TypeInfo{};  // 字符串侧由形态守卫处理
    // 两个日期相减是"相差多少"（天数/毫秒数），结果不再是日期本身；TIME 相减仍按
    // 时长处理。不特殊处理这一条，`x : INT; x := d1 - d2;` 会被当成"DATE 赋给 INT"
    // 而误拒 —— 那正是我要拦的反面。
    auto dateish = [](StBasicType t) {
        return t == StBasicType::Date || t == StBasicType::Tod || t == StBasicType::Dt;
    };
    if (op == StBinaryOp::Sub && dateish(ta.Basic()) && dateish(tb.Basic()))
        return TypeInfo{};
    const StBasicTypeInfo* ia = StFindBasic(ta.Basic());
    const StBasicTypeInfo* ib = StFindBasic(tb.Basic());
    const StBasicTypeInfo* win = ia == nullptr ? ib
                               : (ib == nullptr ? ia
                               : (ia->bits >= ib->bits ? ia : ib));
    if (win == nullptr) return TypeInfo{};
    TypeInfo t;
    t.name = win->name;   // 计算结果不是子界变量：只带类型身份，不带边界/容量
    return t;
}

// 任一实参是宽串（WSTRING/WCHAR）：字符串函数/选择函数的结果形态跟着它走。
// 混用（一窄一宽）的报错在各自站点做，这里只负责"宽优先"的传播。
bool StCodegen::AnyArgWide(const std::vector<StExprPtr>& args) {
    // 不吞 TypeOfExpr 的诊断：它在这里要抛的错（未声明变量等）在随后的求值里
    // 同样会抛，拦在这里只会把精确报错点后移成"内部错误"
    for (const auto& a : args)
        if (a != nullptr && TypeOfExpr(*a).IsWide()) return true;
    return false;
}

// 表达式类型推断（不生成 Op）：只为枚举校验服务，能区分"枚举 T / 标量"即可。
// Literal→标量；"T#V"→枚举 T；变量→声明类型沿后缀链降维/取成员；
// 一元/二元运算与内建函数→标量。
StCodegen::TypeInfo StCodegen::TypeOfExpr(const StExpr& e) {
    switch (e.kind) {
    case StExprKind::Var: {
        if (e.name.find('#') != std::string::npos) {
            const TypeInfo rt = ResolveType(e.name.substr(0, e.name.find('#')),
                                            e.pos);
            if (rt.k != TypeInfo::K::Enum)
                Fail(e.pos, "类型 '" + e.name.substr(0, e.name.find('#')) +
                                "' 不是枚举，不能使用 '类型#值' 引用");
            return rt;  // ResolveType 已解析别名 → 规范枚举名
        }
        if (canonNames_.find(ToLowerCopy(e.name)) == canonNames_.end()) {
            // 裸直接变量（%MB0 这类没起过名字的地址写法）：matiec 的 direct_variable
            // 是合法变量引用，判据与自建槽都在 VarType 里，不能在这里抢先报"未声明"
            if (!e.name.empty() && e.name[0] == '%') return VarType(e.name, e.pos);
            bool amb = false;
            const std::string owner = FindEnumValueOwner(e.name, &amb);
            if (amb)
                Fail(e.pos, "枚举值 '" + e.name +
                                "' 存在于多个枚举类型中，请使用 '类型#值' 限定");
            if (owner.empty()) Fail(e.pos, "未声明变量 '" + e.name + "'");
            TypeInfo t;
            t.k = TypeInfo::K::Enum;
            t.name = owner;
            return t;
        }
        TypeInfo t = VarType(e.name, e.pos);
        for (const auto& sfx : e.suffix) {
            if (sfx.kind == StSuffix::Kind::Member) {
                // FB 实例的成员（inst.member）：类型取自接口签名，与 ResolveAccess
                // 同一套判据（那里负责名字，这里负责类型推断，两边必须一致）
                if (t.IsFbInstance()) {
                    std::string canon;
                    t = FbMemberType(e.name, t, sfx.member, sfx.pos, &canon);
                    continue;
                }
                if (t.k != TypeInfo::K::Struct)
                    Fail(sfx.pos, "变量 '" + e.name + "' 的成员访问与类型不符");
                const StStructMember* m = nullptr;
                for (const auto& mm : *t.members)
                    if (IEquals(mm.name, sfx.member.c_str())) { m = &mm; break; }
                if (m == nullptr)
                    Fail(sfx.pos, "结构体 '" + t.name + "' 中没有成员 '" +
                                      sfx.member + "'");
                if (!m->dims.empty()) {
                    TypeInfo a;
                    a.k = TypeInfo::K::Array;
                    a.name = m->type;
                    a.dims = m->dims;
                    a.strCap = m->strLen;   // 元素为 STRING[n] 时的容量
                    t = std::move(a);
                } else {
                    t = ResolveType(m->type, sfx.pos);
                    if (m->strLen != 0) t.strCap = m->strLen;
                }
                continue;
            }
            // Bit：w.3 的结果是 BOOL
            if (sfx.kind == StSuffix::Kind::Bit) {
                TypeInfo boolTy;
                boolTy.name = "BOOL";
                t = std::move(boolTy);
                continue;
            }
            // Deref：p^ 的类型就是被指向的类型
            if (sfx.kind == StSuffix::Kind::Deref) {
                if (t.k != TypeInfo::K::Pointer)
                    Fail(sfx.pos, "变量 '" + e.name + "' 不是指针，不能使用 ^ 解引用");
                t = ResolveType(t.name, sfx.pos);
                continue;
            }
            // Index
            if (t.k != TypeInfo::K::Array)
                Fail(sfx.pos, "变量 '" + e.name + "' 的下标访问与类型不符");
            const long long elemCap = t.strCap;   // 元素容量随降维一起带下去
            t.dims.erase(t.dims.begin());
            if (t.dims.empty()) {
                t = ResolveType(t.name, sfx.pos);
                t.strCap = elemCap;
            }
        }
        return t;
    }
    default:
        break;
    }
    // 字面量 / 一元 / 二元 / 内建函数：只为"是否实型"给出结论，其余标量类型
    // 不细分（整数运算沿用既有 int64 路径）。
    if (e.kind == StExprKind::Literal) {
        if (e.IsRealLit()) {
            TypeInfo t;
            t.name = "REAL";
            return t;
        }
        if (e.IsStrLit()) {
            // 字面量的容量由**目标变量**决定（这里给 0 = 默认），因此
            // 'abc' 既能赋给 CHAR 也能赋给 STRING[100]；"abc" 同理是宽串形态
            TypeInfo t;
            t.name = e.isWideLit ? "WSTRING" : "STRING";
            return t;
        }
        if (e.isBoolLit) {
            TypeInfo t;
            t.name = "BOOL";
            return t;
        }
        // 类型化的日期时间字面量（T#5s / D#2024-01-01 / TOD#... / DT#...）：词法层
        // 已经把它折成整数，但类型身份必须从原文的前缀恢复出来 —— 否则
        // TIME_TO_STRING(T#5s) 会按"整数转文本"给出 '5000'，`x : DINT; x := T#5s;`
        // 也逃过了跨族检查。
        if (!e.literal.IsReal() && !e.literal.IsStr() && !e.litText.empty()) {
            const size_t hash = e.litText.find('#');
            if (hash != std::string::npos && hash > 0) {
                const StBasicType tb = StTimeLiteralType(e.litText.substr(0, hash));
                if (tb != StBasicType::Unknown) {
                    if (const StBasicTypeInfo* bi = StFindBasic(tb)) {
                        TypeInfo t;
                        t.name = bi->name;
                        return t;
                    }
                }
            }
        }
        return TypeInfo{};
    }
    if (e.kind == StExprKind::Unary) {
        if (e.uop == StUnaryOp::AddrOf) return TypeInfo{};  // 结果是指针，非标量
        if (e.uop == StUnaryOp::Not) return TypeInfo{};  // 逻辑/位取反结果按整数
        return TypeOfExpr(*e.a);
    }
    if (e.kind == StExprKind::Binary) {
        switch (e.bop) {
        case StBinaryOp::Add: case StBinaryOp::Sub: case StBinaryOp::Mul:
        case StBinaryOp::Div: case StBinaryOp::Mod: case StBinaryOp::Pow: {
            TypeInfo t;
            if (e.bop == StBinaryOp::Add) {
                // IEC 里 + 用于字符串连接（两侧同型时，等价于 CONCAT）
                const TypeInfo ta = TypeOfExpr(*e.a), tb = TypeOfExpr(*e.b);
                if (ta.IsString() || tb.IsString()) {
                    TypeInfo t;
                    t.name = ta.IsWide() || tb.IsWide() ? "WSTRING" : "STRING";
                    return t;
                }
            }
            if (ExprIsReal(*e.a) || ExprIsReal(*e.b)) t.name = "REAL";
            else t = ArithResultType(*e.a, *e.b, e.bop);
            return t;
        }
        // 位与/或/异或：IEC 里同样是"操作数提升到较宽类型后运算、结果同宽"，
        // 因此一并给出身份（`b : BYTE; b := w AND 1;` 的收窄要能被查出）
        case StBinaryOp::And: case StBinaryOp::Or: case StBinaryOp::Xor:
            return ArithResultType(*e.a, *e.b, e.bop);
        default:
            return TypeInfo{};  // 比较结果按整数（0/1），条件侧另有 BOOL 把关
        }
    }
    if (e.kind == StExprKind::Call) {
        // POU 互调：返回类型取自被调签名，且必须抢在下面的内建推断之前。否则
        // 返回 REAL 的函数会被当成整数表达式，赋值时插入 OP_ITOR 把小数截掉。
        if (const StPouSignature* sig = FindCallee(e.callee)) {
            TypeInfo t;
            if (sig->kind == StPouKind::Function && !sig->retType.empty())
                if (const StBasicTypeInfo* b =
                        StFindBasic(StClassifyBasic(sig->retType)))
                    t.name = b->name;
            return t;   // 命名类型返回 → 未标注（同外部变量的处理），不误报
        }
        // 枚举转换族（<E>_TO_INT / INT_TO_E 等）：类型名是用户声明的，IsKnownCall
        // 只查基本类型表判不出来，所以必须抢在它之前给结果类型——否则
        // `c : COLOR; c := INT_TO_COLOR(1);` 会被看成"把整数赋给枚举"。
        {
            ConvSpec ec;
            TypeInfo et;
            if (ParseConvName(e.callee, &ec) && EnumConvType(ec, &et)) return et;
        }
        // 未实现的函数名不推断类型：让 EmitCall 报"不支持的函数"，
        // 而不是先被后续的赋值类型检查盖成"REAL 不能赋给整型"
        if (!IsKnownCall(e.callee)) return TypeInfo{};
        // 取地址类返回指针，不能按"实参含 REAL 即实型"推断（否则赋给指针变量
        // 会被当成 REAL→整型赋值而误报）
        {
            std::string up;
            for (char c : e.callee)
                up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (up == "ADR" || up == "REF" || up == "LOC")
                return TypeInfo{};
            // BITADR/BYTEADR/… 返回普通整数（地址分量），不在此列：它们按
            // "整数常量"走后续的类型检查才是对的
            if (up == "BITADR" || up == "BYTEADR" || up == "WORDADR" ||
                up == "DWORDADR" || up == "LWORDADR") {
                TypeInfo t;
                t.name = "DINT";
                return t;
            }
        }
        // 转换函数与 TRUNC/ROUND/CEIL/FLOOR 的结果类型由目标决定，不能用
        // "实参含 REAL 即实型" 的规则（REAL_TO_INT(2.7) 是整数）。
        ConvSpec conv;
        if (ParseConvName(e.callee, &conv)) {
            TypeInfo t;
            std::string dst = conv.dstName;
            // BCD 编码形式的结果类型在位串侧（<BIN>_TO_BCD[_<BITS>]）；解码形式的
            // 结果本来就是普通整数侧，不用改
            BcdForm bf;
            if (MatchBcdForm(conv.srcName, dst, &bf) && bf.encode) dst = bf.bitsName;
            const StBasicType db = StClassifyBasic(dst);
            if (const StBasicTypeInfo* di = StFindBasic(db)) t.name = di->name;
            return t;
        }
        {
            std::string up;
            for (char c : e.callee)
                up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (up == "TRUNC" || up == "ROUND" || up == "CEIL" || up == "FLOOR")
                return TypeInfo{};  // 实→整
            // 字符串函数的结果类型在此定死，LEN/FIND 则留在下面的整数分支。
            // 宽窄形态跟着实参走：LEFT(w, 2) 的结果仍是 WSTRING，否则
            // `w2 : WSTRING; w2 := LEFT(w, 2);` 会撞"不能把非字符串赋给字符串"。
            if (IsStringCall(up)) {
                TypeInfo t;
                t.name = AnyArgWide(e.args) ? "WSTRING" : "STRING";
                return t;
            }
            // 选择类函数的字符串重载（matiec lib/standard_functions.txt 里
            // MIN/MAX/SEL/MUX/GATE 都有 STRING 版本）：任一实参是字符串就按
            // STRING 传播，否则 `s := MUX(k, 'a', 'b')` 会先撞"不能把非字符串
            // 表达式赋给字符串"，把真正的结果类型判断盖掉
            if (up == "MIN" || up == "MAX" || up == "SEL" || up == "MUX" ||
                up == "GATE") {
                bool str = false;
                for (const auto& arg : e.args)
                    if (TypeOfExpr(*arg).IsString()) str = true;
                if (str) {
                    TypeInfo t;
                    t.name = AnyArgWide(e.args) ? "WSTRING" : "STRING";
                    return t;
                }
            }
        }
        TypeInfo t;
        for (const auto& arg : e.args)
            if (ExprIsReal(*arg)) { t.name = "REAL"; break; }
        return t;
    }
    return TypeInfo{};
}

// 被调名是否是已实现的内建函数/转换函数。TypeOfExpr 只给**已知**的调用推断
// 结果类型，否则 `y := SIN(r)`（y 为 INT）会先撞上"REAL 不能赋给整型"，
// 把真正的原因"不支持的函数 'SIN'"盖掉。
bool StCodegen::IsKnownCall(const std::string& callee) {
    std::string up;
    for (char c : callee)
        up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (up == "ABS" || up == "MIN" || up == "MAX" || up == "LIMIT" || up == "SQRT" ||
        up == "TRUNC" || up == "ROUND" || up == "CEIL" || up == "FLOOR" ||
        up == "SEL" || up == "MUX" || up == "GATE" || up == "SHL" || up == "SHR" ||
        up == "ROL" || up == "ROR" || up == "EXPT" || up == "LN" || up == "EXP" ||
        up == "LOG" || up == "SIN" || up == "COS" || up == "TAN" || up == "ASIN" ||
        up == "ACOS" || up == "ATAN" || up == "ADR" || up == "REF" || up == "LOC" ||
        up == "BITADR" || up == "BYTEADR" || up == "WORDADR" ||
        up == "DWORDADR" || up == "LWORDADR" ||
        up == "R_EDGE" || up == "F_EDGE" || up == "__TIME_MS" ||
        up == "LEN" || up == "FIND" || IsStringCall(up))
        return true;
    ConvSpec cs;
    if (!ParseConvName(up, &cs)) return false;
    // BCD 拼法把位串侧换成基本类型名再判（解码简写 BCD_TO_x 的宽度要看看实参，
    // 这里放行，能否成立由 EmitConversion 给精确结论）
    BcdForm bf;
    if (MatchBcdForm(cs.srcName, cs.dstName, &bf)) {
        if (bf.bitsName.empty()) return true;
        if (bf.encode) cs.dstName = bf.bitsName; else cs.srcName = bf.bitsName;
    }
    // 转换函数：两端都得是本版本已纳入的基本类型，否则交给 EmitCall 报精确原因
    if (StClassifyBasic(cs.dstName) == StBasicType::Unknown) return false;
    if (!cs.anySrc && StClassifyBasic(cs.srcName) == StBasicType::Unknown) return false;
    return true;
}

// IEC 61131-3 表：返回字符串的函数。LEN/FIND 返回整数，不在此列。
bool StCodegen::IsStringCall(const std::string& callee) {
    std::string up;
    for (char c : callee)
        up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return up == "CONCAT" || up == "LEFT" || up == "RIGHT" || up == "MID" ||
           up == "INSERT" || up == "DELETE" || up == "REPLACE";
}

bool StCodegen::ExprIsReal(const StExpr& e) {
    const StBasicType b = TypeOfExpr(e).Basic();
    return b == StBasicType::Real || b == StBasicType::Lreal;
}

std::string StCodegen::EmitRealOperand(const StExpr& e) {
    const std::string v = EmitExpr(e);
    if (ExprIsReal(e)) return v;
    // 整型操作数按 IEC 允许的方向隐式加宽为 REAL（反向必须显式 REAL_TO_x）
    const std::string t = NewTemp();
    Emit(kITor, t, v);
    return t;
}

void StCodegen::CheckEnumAssign(const TypeInfo& lhs, const StExpr& value,
                                const StPos& pos) {
    const TypeInfo vt = TypeOfExpr(value);
    if (vt.k == TypeInfo::K::Enum) {
        if (!IEquals(vt.name, lhs.name.c_str()))
            Fail(pos, "枚举类型不匹配：不能将 '" + vt.name + "' 的值赋给 '" +
                          lhs.name + "'");
        return;
    }
    if (value.kind == StExprKind::Literal ||
        (value.kind == StExprKind::Unary && value.uop == StUnaryOp::Neg))
        Fail(pos, "不能将整数字面量直接赋给枚举类型 '" + lhs.name +
                      "'（请使用 " + lhs.name + "#值）");
    Fail(pos, "类型不匹配：不能将非枚举值赋给枚举类型 '" + lhs.name + "'");
}

// 常量取值范围/符号校验。原来任何整型互赋都不检查：BYTE 存 300、INT 溢出、
// 负数入 UINT 全部静默通过（审计 §7-C1）。这里只判"常量→类型"这一侧，
// 因为变量→更窄变量的收窄需要 TO_ 转换函数才有合法写法（尚未实现）。
void StCodegen::CheckConstInRange(const TypeInfo& t, long long v, const StPos& pos,
                                  const std::string& what, bool asBitPattern) {
    const StBasicType b = t.Basic();
    if (b == StBasicType::Unknown) return;  // 未标注类型（外部变量/循环变量）不猜
    // 子范围先于宽度检查：它是用户自己写下的、比类型宽度更紧的约束，
    // 报"超出 0..100"比报"超出 INT 范围"更有用。（运行期变量→变量的越界仍
    // 无法拦：那是需要 ENO/诊断通道的阶段 4 项，此处只做到常量侧。）
    if (t.hasSub && (v < t.subLo || v > t.subHi))
        Fail(pos, what + " 的子范围是 " + std::to_string(t.subLo) + ".." +
                      std::to_string(t.subHi) + "，常量 " + std::to_string(v) +
                      " 越界");
    if (b == StBasicType::Bool) {
        if (v != 0 && v != 1)
            Fail(pos, what + " 是 BOOL，只能取 0/1（TRUE/FALSE），收到 " +
                          std::to_string(v));
        return;
    }
    const StBasicTypeInfo* info = StFindBasic(b);
    if (info == nullptr || info->isReal) return;
    // 字符串没有"数值范围"概念（bits 字段存的是默认容量），长度约束在
    // 赋值点由 Op 的 aux 表达，不参与这里的常量宽度检查
    if (info->isString) return;
    const std::string tv = info->name;
    const int bits = info->bits;
    // 位串字面量（16#…/2#…/8#…）按位模式赋给同宽类型，因此一律用无符号上界；
    // 否则 16#FFFFFFFF 赋给 DINT 会被"有符号范围"误拒
    const bool unsignedCheck = info->isUnsigned || asBitPattern;
    if (unsignedCheck) {
        if (!asBitPattern && v < 0)
            Fail(pos, what + " 是无符号类型 " + tv + "，不能赋负数 " +
                          std::to_string(v));
        // 64 位无符号的上界超出 long long，只能靠字面量解析阶段拦
        if (bits < 64 && (v < 0 || v > (1LL << bits) - 1))
            Fail(pos, what + " 是 " + tv + "，常量 " + std::to_string(v) +
                          " 超出范围 0.." + std::to_string((1LL << bits) - 1));
        return;
    }
    if (bits < 64) {
        const long long lo = -(1LL << (bits - 1)), hi = (1LL << (bits - 1)) - 1;
        if (v < lo || v > hi)
            Fail(pos, what + " 是 " + tv + "，常量 " + std::to_string(v) +
                          " 超出范围 " + std::to_string(lo) + ".." +
                          std::to_string(hi));
    }
}

// REAL（32 位）能表示的范围比 double 窄：字面量解析成 double 后仍需判断是否
// 溢出为 inf，否则赋值后运行期静默变成 inf。
void StCodegen::CheckRealInRange(const TypeInfo& t, double v, const StPos& pos,
                                 const std::string& what) {
    if (t.Basic() != StBasicType::Real) return;
    if (std::isinf(v) || (v != 0.0 && std::fabs(v) > 3.402823466e+38))
        Fail(pos, what + " 是 REAL（32 位），常量超出 float 可表示范围");
}

// 结构体整体赋值：成员递归展开（嵌套结构体继续递归；数组成员按行主序展开全部
// 元素）。仅支持两侧均为无变量下标的常量访问链（运行时平面名可直接寻址）。
void StCodegen::EmitStructCopy(const std::string& dst, const TypeInfo& ty,
                               const std::string& src, const StPos& pos) {
    if (ty.k != TypeInfo::K::Struct || ty.members == nullptr)
        Fail(pos, "内部错误：结构体拷贝目标不是结构体");
    for (const auto& m : *ty.members) {
        const std::string d = dst + "." + m.name;
        const std::string s = src + "." + m.name;
        // 成员拷贝必须按成员形态选 Op：整数版（kVarToVar）会把浮点/字符串槽
        // 写成整数 0（IrValue 的三种形态互斥，解释器不做跨形态读写）。
        TypeInfo mt = ResolveType(m.type, pos);
        mt.strCap = m.strLen;
        const bool mStr = mt.IsString();
        const bool mReal = mt.Basic() == StBasicType::Real ||
                           mt.Basic() == StBasicType::Lreal;
        const int copyOp = mStr ? kStrAssign : mReal ? kFVarToVar : kVarToVar;
        const long long cap = mStr ? mt.StrAux() : 0;
        if (!m.dims.empty()) {
            // 多维数组：行主序展开（与 EmitInits 的平铺顺序一致），下标从各维 lo 起
            std::vector<long long> idx(m.dims.size());
            for (size_t i = 0; i < m.dims.size(); ++i) idx[i] = m.dims[i].first;
            for (;;) {
                std::string sub;
                for (long long v : idx) sub += "[" + std::to_string(v) + "]";
                Emit(copyOp, d + sub, s + sub, "", IrValue(), cap);
                long long carry = static_cast<long long>(m.dims.size()) - 1;
                for (; carry >= 0; --carry) {
                    if (++idx[carry] <= m.dims[carry].second) break;
                    idx[carry] = m.dims[carry].first;
                }
                if (carry < 0) break;
            }
        } else if (mt.k == TypeInfo::K::Struct) {
            EmitStructCopy(d, mt, s, pos);
        } else {
            Emit(copyOp, d, s, "", IrValue(), cap);
        }
    }
}

StCodegen::AccessPath StCodegen::ResolveAccess(const StExpr& varExpr, size_t suffixCount) {
    if (varExpr.kind != StExprKind::Var)
        Fail(varExpr.pos, "内部错误：访问链基必须是变量");
    AccessPath ap;
    ap.type = VarType(varExpr.name, varExpr.pos, &ap.base);
    ap.flat = ap.base;  // 规范名（声明处大小写）

    const size_t n = varExpr.suffix.size() < suffixCount ? varExpr.suffix.size() : suffixCount;
    size_t si0 = 0;
    // FB 实例的成员访问 inst.member：先折掉第一段成员（实例状态槽 = 实例名_成员名），
    // 剩下的后缀按成员自己的类型接着解析（成员是数组/结构体/位串都成立）。
    // 没有成员后缀的整实例用法仍然拦在这里：实例不是值，读到的是不存在的槽。
    if (ap.type.IsFbInstance()) {
        if (n == 0 || varExpr.suffix[0].kind != StSuffix::Kind::Member)
            Fail(varExpr.pos, FbInstanceUseMsg(ap.base, ap.type.name));
        const StSuffix& sfx = varExpr.suffix[0];
        std::string memberCanon;
        ap.type = FbMemberType(ap.base, ap.type, sfx.member, sfx.pos, &memberCanon);
        ap.flat = ap.base + "_" + memberCanon;
        si0 = 1;
    }
    for (size_t si = si0; si < n; ++si) {
        const StSuffix& sfx = varExpr.suffix[si];
        if (sfx.kind == StSuffix::Kind::Deref)
            // ^ 由 PointerSlotOf 处理；走到这里说明是 p^.field / pp^^ 之类未支持形态
            Fail(sfx.pos, "解引用后不能再访问成员/下标，也不支持多级解引用（请用中间变量）");
        if (sfx.kind == StSuffix::Kind::Bit) {
            // 位访问必须是链尾：w.3 的宿主是位串/整型，位号受声明宽度约束
            if (si + 1 != n)
                Fail(sfx.pos, "位访问 .N 必须是访问链的最后一段");
            const StBasicType bt = ap.type.Basic();
            if (ap.type.IsReference())
                // 位访问要的是"被引用变量的那一位"，而 IR 的置位/清位 Op 只认变量名、
                // 没有间接寻址形态。放过去会改写引用槽自己（那个地址数字），
                // 属于"编译通过、把绑定悄悄写坏"，所以在声明宽度校验之前就拒。
                Fail(sfx.pos, "位访问 .N 不支持引用变量（请先用中间变量取出值："
                              "t := " + ap.flat + "; 再访问 t.N）");
            const StBasicTypeInfo* bi = StFindBasic(bt);
            if (bt == StBasicType::Unknown || bi == nullptr || bi->isReal ||
                bi->isString || StIsTimeFamily(bt))
                Fail(sfx.pos, "位访问 .N 仅适用于位串/整型变量（不支持 '" +
                                  ap.type.name + "'）");
            if (sfx.bit < 0 || sfx.bit >= bi->bits)
                Fail(sfx.pos, "位号 " + std::to_string(sfx.bit) + " 超出 " +
                                  bi->name + " 的范围 0.." +
                                  std::to_string(bi->bits - 1));
            ap.hasBit = true;
            ap.bit = sfx.bit;
            TypeInfo boolTy;
            boolTy.name = "BOOL";
            ap.type = std::move(boolTy);
            continue;
        }
        if (sfx.kind == StSuffix::Kind::Member) {
            if (ap.type.k != TypeInfo::K::Struct)
                Fail(sfx.pos, "变量 '" + ap.flat + "' 不是结构体，不能访问成员 '." +
                                  sfx.member + "'");
            const StStructMember* m = nullptr;
            for (const auto& mm : *ap.type.members)
                if (IEquals(mm.name, sfx.member.c_str())) { m = &mm; break; }
            if (m == nullptr)
                Fail(sfx.pos, "结构体 '" + ap.type.name + "' 中没有成员 '" +
                                  sfx.member + "'");
            const std::string frag = "." + m->name;
            if (ap.hasVarIdx) ap.appends.push_back({false, frag});
            else ap.flat += frag;
            if (!m->dims.empty()) {
                TypeInfo t;
                t.k = TypeInfo::K::Array;
                t.name = m->type;
                t.dims = m->dims;
                t.strCap = m->strLen;
                ap.type = std::move(t);
            } else {
                ap.type = ResolveType(m->type, sfx.pos);
                if (m->strLen != 0) ap.type.strCap = m->strLen;
            }
            continue;
        }
        // Index
        if (ap.type.k != TypeInfo::K::Array)
            Fail(sfx.pos, "变量 '" + ap.flat + "' 不是数组，不能使用下标访问");
        const std::string idxVar = EmitExpr(*sfx.index);  // 求值下标（可为任意表达式）
        const long long elemCap = ap.type.strCap;         // 元素容量随降维带走
        // 常量下标：折叠 + 编译期越界检查
        long long lit = 0;
        if (ConstLiteral(*sfx.index, &lit)) {
            const auto& [lo, hi] = ap.type.dims.front();
            if (lit < lo || lit > hi)
                Fail(sfx.pos, "数组下标越界：" + std::to_string(lit) + " 不在 [" +
                                  std::to_string(lo) + ".." + std::to_string(hi) +
                                  "] 内");
            const std::string frag = "[" + std::to_string(lit) + "]";
            if (ap.hasVarIdx) ap.appends.push_back({false, frag});
            else ap.flat += frag;
        } else {
            if (!ap.hasVarIdx) {
                ap.hasVarIdx = true;
                ap.base = ap.flat;  // 首个变量下标前的常量链成为 BASE 段
            }
            const auto [lo, hi] = ap.type.dims.front();
            ap.appends.push_back({true, idxVar, lo, hi});
        }
        ap.type.dims.erase(ap.type.dims.begin());
        if (ap.type.dims.empty()) {
            ap.type = ResolveType(ap.type.name, sfx.pos);  // 降到元素类型
            ap.type.strCap = elemCap;
        }
    }
    // 下标个数必须吃满声明维度（matiec：Number of subscripts/indexes does not
    // match the number of dimensions——单下标访问多维数组在其类型检查期即拒绝）。
    // n==0 的整组访问（ADR、VAR_IN_OUT 绑定）不在此拦，避免误伤合法用途。
    if (n > 0 && ap.type.k == TypeInfo::K::Array)
        Fail(varExpr.suffix[n - 1].pos,
             "数组 '" + varExpr.name + "' 的下标个数少于声明维度（还剩 " +
                 std::to_string(ap.type.dims.size()) + " 维未索引）");
    return ap;
}

// 校验 "p^" 形态并返回指针变量本身的扁平槽名。支持简单变量与常量下标/常量
// 成员链前缀（fb.p^、arr[2]^）；不支持多级解引用与 p^.field（需运行期名字
// 缓冲，明确报错而不是静默算错）。
std::string StCodegen::PointerSlotOf(const StExpr& varExpr, const StPos& pos,
                                     TypeInfo* pointee) {
    if (varExpr.kind != StExprKind::Var || varExpr.suffix.empty() ||
        varExpr.suffix.back().kind != StSuffix::Kind::Deref)
        Fail(pos, "内部错误：解引用目标必须是带 ^ 后缀的变量");
    if (varExpr.suffix.size() >= 2 &&
        varExpr.suffix[varExpr.suffix.size() - 2].kind == StSuffix::Kind::Deref)
        Fail(varExpr.suffix.back().pos, "不支持多级解引用（如 pp^^），请用中间变量");
    AccessPath ap = ResolveAccess(varExpr, varExpr.suffix.size() - 1);
    if (ap.hasVarIdx)
        Fail(pos, "被解引用的指针不能含变量下标（请用常量下标或简单变量）");
    if (!ap.type.IsPointer())
        Fail(pos, "'" + ap.flat + "' 不是指针类型，不能使用 ^ 解引用");
    if (pointee != nullptr) *pointee = ap.type;
    return ap.flat;
}

void StCodegen::EmitElemSeq(const AccessPath& ap) {    Emit(kElemBase, ap.base);
    for (const auto& a : ap.appends) {
        if (a.isIdx)
            Emit(kElemAppendIdx, a.text, "", "", ir::PackElemBounds(a.lo, a.hi));
        else
            Emit(kElemAppendStr, a.text);
    }
}

// ---- 初始化（首次进入 POU 生效）----

void StCodegen::EmitInits(const std::vector<StVarDecl>& decls) {
    struct InitItem { std::string flat; IrValue value; long long cap = 0; };
    std::vector<InitItem> items;
    for (const auto& d : decls) {
        // 被调 POU 的初始化块必须让位给调用点的注入（StLink 的 pre 拷贝在体前
        // 执行，初始化块在体首执行，顺序上一定是"先注入、后被清掉"）：
        // - FB 的 VAR_INPUT：由调用点注入。REAL/STRING 形参一定有形状初始化算子，
        //   不跳过就会在首次调用把实参静默清成 0/空串。
        // - FUNCTION 的 VAR 就是它的形参域，全部由调用方注入，整体跳过。
        // 代价：未绑定的输入不再套用声明默认值，按 0/空串读（读路径按形态自动建槽，
        // 形状不会错）；声明默认值仍然生效于 PROGRAM 与 FB 的内部/输出变量。
        if (kind_ == StPouKind::Function) continue;
        if (d.dir == StVarDecl::Dir::In) continue;
        if (d.dims.empty()) {
            // 别名也要解析（TYPE R32 : REAL 声明的变量同样是浮点槽）
            const TypeInfo dt = VarType(d.name, d.pos);
            if (dt.IsFbInstance()) continue;   // 实例自己不占槽（状态槽带实例前缀）
            // 引用槽承载的是"槽编号+1"，形态恒为整数：REFERENCE TO REAL/STRING 也
            // 必须建整数 0 槽，0 即"未绑定"，否则解引用侧的空引用判定失效
            const StBasicType bb =
                dt.IsReference() ? StBasicType::Unknown : dt.Basic();
            const bool realDecl = bb == StBasicType::Real || bb == StBasicType::Lreal;
            const bool strDecl = bb == StBasicType::String || bb == StBasicType::Char ||
                                 bb == StBasicType::Wstring || bb == StBasicType::Wchar;
            // REAL/LREAL 标量即使没有初值也要显式建 0.0 槽：否则槽位是整数形态，
            // 监视/强制侧会把它当整数显示。字符串同理（建空串槽）。
            if (!d.hasInit) {
                if (realDecl) items.push_back({d.name, IrValue::FromReal(0.0), 0});
                else if (strDecl)
                    items.push_back({d.name, IrValue::FromStr(std::string()), dt.StrAux()});
                continue;
            }
            IrValue v = d.init;
            if (!d.enumInit.empty()) {
                // 枚举初值必须与声明类型（别名解析后）一致
                const size_t hash = d.enumInit.find('#');
                const std::string tn = d.enumInit.substr(0, hash);
                if (dt.k != TypeInfo::K::Enum || !IEquals(tn, dt.name.c_str()))
                    Fail(d.pos, "枚举初值类型不匹配：'" + d.enumInit +
                                    "' 与声明类型 '" + d.type + "' 不一致");
                v = EnumValue(d.enumInit, d.pos);
            }
            const std::string who = "变量 '" + d.name + "'";
            if (strDecl) {
                if (!v.IsStr())
                    Fail(d.pos, who + " 是字符串，初值必须是字符序列字面量"
                                     "（'…' 为 STRING/CHAR，\"…\" 为 WSTRING/WCHAR）");
                if (bb == StBasicType::Char && v.AsStr().size() > 1)
                    Fail(d.pos, who + " 是 CHAR，初值只能是单个字符"
                                     "（多字符请声明 STRING[n]）");
                if (bb == StBasicType::Wchar && Utf8Len(v.AsStr()) > 1)
                    Fail(d.pos, who + " 是 WCHAR，初值只能是单个字符（码点），"
                                     "多字符请声明 WSTRING[n]");
                // 超出容量的部分由赋值 Op 的 aux 在运行期截断（IEC 允许且不报错）
                items.push_back({d.name, v, dt.StrAux()});
                continue;
            }
            if (v.IsStr())
                Fail(d.pos, who + " 不是字符串，初值不能用 '字符序列' 字面量");
            if (realDecl && !v.IsReal())
                Fail(d.pos, who + " 的初值必须是实数字面量");
            if (!realDecl && v.IsReal())
                Fail(d.pos, who + " 不是 REAL/LREAL，初值不能用实数字面量");
            if (v.IsReal()) CheckRealInRange(dt, v.AsReal(), d.pos, who);
            else CheckConstInRange(dt, v.AsInt(), d.pos, who,
                                   d.initBitString && d.enumInit.empty());
            items.push_back({d.name, v, 0});
            continue;
        }
        if (d.arrayInit.empty()) continue;
        // 数组声明的 d.type 即元素类型名：初值逐个按元素类型判范围
        TypeInfo et = ResolveType(d.type, d.pos);
        et.strCap = d.strLen;   // ARRAY[..] OF STRING[n] 的元素容量
        const bool elemStr = et.IsString();
        // 元素总数（按维度连乘）；初始化列表按行主序平铺
        long long total = 1;
        for (const auto& [lo, hi] : d.dims) total *= hi - lo + 1;
        if (static_cast<long long>(d.arrayInit.size()) > total)
            Fail(d.pos, "数组 '" + d.name + "' 初始化元素个数超过数组长度（" +
                            std::to_string(d.arrayInit.size()) + " > " +
                            std::to_string(total) + "）");
        // 线性下标 -> 各维下标（行主序）
        std::vector<long long> idx(d.dims.size());
        for (long long k = 0; k < static_cast<long long>(d.arrayInit.size()); ++k) {
            long long rem = k;
            for (int di = static_cast<int>(d.dims.size()) - 1; di >= 0; --di) {
                const long long len = d.dims[di].second - d.dims[di].first + 1;
                idx[di] = d.dims[di].first + rem % len;
                rem /= len;
            }
            std::string flat = d.name;
            for (long long v : idx) flat += "[" + std::to_string(v) + "]";
            const IrValue& iv = d.arrayInit[k];
            const std::string who = "数组 '" + flat + "'";
            if (elemStr) {
                if (!iv.IsStr())
                    Fail(d.pos, who + " 的元素是字符串，初值必须是字符序列字面量");
                if (et.Basic() == StBasicType::Char && iv.AsStr().size() > 1)
                    Fail(d.pos, who + " 的元素是 CHAR，初值只能是单个字符");
                if (et.Basic() == StBasicType::Wchar && Utf8Len(iv.AsStr()) > 1)
                    Fail(d.pos, who + " 的元素是 WCHAR，初值只能是单个字符（码点）");
                items.push_back({flat, iv, et.StrAux()});
                continue;
            }
            if (iv.IsStr())
                Fail(d.pos, who + " 的元素不是字符串，初值不能用 '字符序列' 字面量");
            if (iv.IsReal()) CheckRealInRange(et, iv.AsReal(), d.pos, who);
            else CheckConstInRange(et, iv.AsInt(), d.pos, who);
            items.push_back({flat, iv, 0});
        }
    }
    if (items.empty()) return;

    const std::string flag = "$st_init_" + pou_;
    curLine_ = -1;
    Emit(kIfBitClear, flag);  // 首周期标志自动创建为 0 → 进入初始化
    for (const auto& it : items)
        Emit(it.value.IsStr() ? kStrLit
                              : it.value.IsReal() ? kFVarToLit : kVarToLit,
             it.flat, "", "", it.value, it.cap);
    Emit(kSetBit, flag);
    Emit(kEndIf);
}

// ---- 表达式 ----

std::string StCodegen::EmitExpr(const StExpr& e) {
    // '+' 在任一侧为字符串时是连接运算（IEC 的字符串 ADD），必须先于"数值语境
    // 不收字符串"的统一守卫分流到字符串侧
    if (e.kind == StExprKind::Binary && e.bop == StBinaryOp::Add &&
        TypeOfExpr(e).IsString())
        return EmitStringExpr(e);
    // 数值侧统一守卫：字符串槽与整数槽是两种形态，混用会在运行期静默变 0
    // （解释器不对跨形态读写做隐式转换），所以在这里就报出来。
    if (TypeOfExpr(e).IsString())
        Fail(e.pos, "字符串不能参与该运算（取长度用 LEN、查找用 FIND、转数值用 "
                    "STRING_TO_x；与字符串比较请直接写在 IF/ELSIF 条件里）");
    switch (e.kind) {
    case StExprKind::Literal: {
        std::string t = NewTemp();
        Emit(e.IsRealLit() ? kFVarToLit : kVarToLit, t, "", "", e.literal);
        return t;
    }
    case StExprKind::Var: {
        // 枚举值限定 "类型#值" → 字面量
        if (e.name.find('#') != std::string::npos) {
            const long long v = EnumValue(e.name, e.pos);
            std::string t = NewTemp();
            Emit(kVarToLit, t, "", "", v);
            return t;
        }
        if (!e.suffix.empty() && e.suffix.back().kind == StSuffix::Kind::Deref) {
            // p^ 作右值：读指针指向的槽（kind 随被指向类型自然保持）
            const std::string ptr = PointerSlotOf(e, e.pos, nullptr);
            const std::string t = NewTemp();
            Emit(kDerefLoad, t, ptr);
            return t;
        }
        if (e.suffix.empty()) {
            if (canonNames_.find(ToLowerCopy(e.name)) == canonNames_.end() &&
                !e.name.empty() && e.name[0] == '%') {
                // 裸直接变量：判据/自建槽在 VarType，走下面同一条读取路径
                std::string canon;
                VarType(e.name, e.pos, &canon);
                return canon;
            }
            if (canonNames_.find(ToLowerCopy(e.name)) == canonNames_.end()) {
                // 未声明的裸名：可能是枚举值（IEC 允许无歧义时省略 '类型#'）
                bool amb = false;
                const std::string owner = FindEnumValueOwner(e.name, &amb);
                if (amb)
                    Fail(e.pos, "枚举值 '" + e.name +
                                    "' 存在于多个枚举类型中，请使用 '类型#值' 限定");
                if (owner.empty()) Fail(e.pos, "未声明变量 '" + e.name + "'");
                const long long v = EnumValue(owner + "#" + e.name, e.pos);
                std::string t = NewTemp();
                Emit(kVarToLit, t, "", "", v);
                return t;
            }
            std::string canon;
            const TypeInfo t = VarType(e.name, e.pos, &canon);
            if (t.k == TypeInfo::K::Struct)
                Fail(e.pos, "结构体 '" + e.name +
                                "' 不能整体参与表达式运算（请访问具体成员或整体赋值）");
            if (t.IsReference()) {
                // 裸引用作右值 = 隐式解引用（IEC v3 访问引用不需要 ^）。
                // 走 ResolveAccess 的那条分支只在带后缀时到达，这里是同名快路。
                const std::string d = NewTemp();
                Emit(kDerefLoad, d, canon);
                return d;
            }
            return canon;  // 只读使用，无需拷贝
        }
        AccessPath ap = ResolveAccess(e);  // 下标表达式在此求值
        if (ap.type.IsReference()) {
            // 引用被隐式解引用（CODESYS/IEC v3：访问引用不需要 ^）
            if (ap.hasVarIdx)
                Fail(e.pos, "引用的隐式解引用不支持含变量下标的宿主（请用常量下标）");
            const std::string t = NewTemp();
            Emit(kDerefLoad, t, ap.flat);
            return t;
        }
        if (ap.hasBit) {
            if (ap.hasVarIdx)
                Fail(e.pos, "位访问不支持含变量下标的宿主（请用常量下标）");
            // w.3 作右值：t := 0; IF w.3 置位 THEN t := 1
            const std::string t = NewTemp();
            Emit(kVarToLit, t, "", "", 0);
            Emit(kIfBitSetInVar, ap.flat, "", "", ap.bit);
            Emit(kSetBit, t);
            Emit(kEndIf);
            return t;
        }
        if (!ap.hasVarIdx) return ap.flat;
        EmitElemSeq(ap);
        std::string t = NewTemp();
        Emit(kElemLoad, t);
        return t;
    }
    case StExprKind::Call:
        return EmitCall(e);
    case StExprKind::Unary: {
        if (e.uop == StUnaryOp::AddrOf) {
            // &x / ADR(x) / REF(x)：结果是指针值（槽编号 + 1），可赋值与比较
            if (e.a->kind != StExprKind::Var)
                Fail(e.pos, "取地址运算的对象必须是变量");
            AccessPath ap = ResolveAccess(*e.a);
            if (ap.hasVarIdx)
                Fail(e.pos, "取地址不支持含变量下标的访问链");
            const std::string t = NewTemp();
            Emit(kPtrOf, t, ap.flat);
            return t;
        }
        // 负号作用于字面量 → 折叠为负字面量（保留整数/实数 kind）
        if (e.uop == StUnaryOp::Neg && e.a->kind == StExprKind::Literal) {
            std::string t = NewTemp();
            if (e.a->literal.IsReal())
                Emit(kFVarToLit, t, "", "",
                     IrValue::FromReal(-e.a->literal.AsReal()));
            else
                Emit(kVarToLit, t, "", "", IrValue(-e.a->literal.AsInt()));
            return t;
        }
        if (e.uop == StUnaryOp::Not) {
            // IEC 61131-3 的 NOT 定义在 BOOL 与 ANY_BIT 上：BOOL 取逻辑非、
            // BYTE/WORD/DWORD 取"限定宽度内"的按位取反（用 XOR 掩码，避免 ~x
            // 把高位变成 1 而超出该类型的无符号范围）。数值型/实型直接报错，
            // 不再像以前那样对 WORD 静默算成 0/1（审计 §7-C2）。
            const TypeInfo vt = TypeOfExpr(*e.a);
            const StBasicType b = vt.Basic();
            std::string v = EmitExpr(*e.a);
            std::string t = NewTemp();
            if (b == StBasicType::Bool || b == StBasicType::Unknown) {
                Emit(kNot, t, v);  // Unknown = 外部/未标注名（LD 位名），沿用逻辑非
                return t;
            }
            if (b != StBasicType::Byte && b != StBasicType::Word &&
                b != StBasicType::Dword && b != StBasicType::Lword) {
                Fail(e.pos, "NOT 仅适用于 BOOL 与位串类型（BYTE/WORD/DWORD/LWORD），收到 '" +
                                (vt.name.empty() ? std::string("表达式") : vt.name) + "'");
                return t;
            }
            const StBasicTypeInfo* info = StFindBasic(b);
            // LWORD 是 64 位：1LL<<64 是 UB，全宽掩码直接取 -1（各位全 1）
            const long long mask =
                info->bits >= 64 ? -1LL : (1LL << info->bits) - 1;
            Emit(kVarToLit, t, "", "", mask);
            Emit(kXor, t, t, v);
            return t;
        }
        if (e.uop == StUnaryOp::Plus) return EmitExpr(*e.a);
        // 一元负号（非常量）：实型走 FNEG，整型沿用 0 - v
        if (ExprIsReal(*e.a)) {
            std::string v = EmitRealOperand(*e.a);
            std::string t = NewTemp();
            Emit(kFneg, t, v);
            return t;
        }
        std::string v = EmitExpr(*e.a);
        std::string z = NewTemp();
        Emit(kVarToLit, z, "", "", 0);
        std::string t = NewTemp();
        Emit(kSub, t, z, v);
        return t;
    }
    case StExprKind::Binary: {
        switch (e.bop) {
        case StBinaryOp::Eq: case StBinaryOp::Ne:
        case StBinaryOp::Lt: case StBinaryOp::Gt:
        case StBinaryOp::Le: case StBinaryOp::Ge:
            return EmitComparison(e);
        default: break;
        }
        // 字符串只对 '+'（连接）与比较运算有定义；其余双目运算（AND/OR/XOR/-/*//
        // MOD/**）混入字符串必须报错，否则整数槽会把字符串形态当 0 读。判据必须看
        // 操作数而不是整个表达式：AND 这些没有字符串重载，整型结果拿不到字符串身份。
        if (TypeOfExpr(*e.a).IsString() || TypeOfExpr(*e.b).IsString())
            Fail(e.pos, "字符串只能参与 '+'（连接）与比较运算，不能用于该运算符");
        if (e.bop == StBinaryOp::Pow) return EmitPower(e.pos, *e.a, *e.b);
        // 算术运算按操作数类型在整数/浮点 Op 变体之间分派；位运算（AND/OR/XOR）
        // 只接受位串/整型，混入 REAL 直接报错而不是静默按整数算。
        const bool real = ExprIsReal(e);
        std::string l, r;
        int op = 0;
        if (real) {
            l = EmitRealOperand(*e.a);
            r = EmitRealOperand(*e.b);
            switch (e.bop) {
                case StBinaryOp::Add: op = kFAdd; break;
                case StBinaryOp::Sub: op = kFSub; break;
                case StBinaryOp::Mul: op = kFMul; break;
                case StBinaryOp::Div: op = kFDiv; break;
                case StBinaryOp::Mod: op = kFMod; break;
                default:
                    Fail(e.pos, "REAL 不支持该运算符（AND/OR/XOR 仅适用于位串/整型）");
                    return l;
            }
        } else {
            if (ExprIsReal(*e.a) || ExprIsReal(*e.b))
                Fail(e.pos, "REAL 不能参与该运算（AND/OR/XOR 仅适用于位串/整型）");
            // 整型除法的除数是常量 0：matiec 在编译期就报出来（iec2c 实测
            // `n / 0`、`n / (1-1)` 都报 "Data type mismatch for '/'"，而 `n / z`、
            // `r / 0.0` 放行）。这里同样拦下——运行期除零我们置 0，静默吞掉只会让
            // 故障点离现场更远。
            if (e.bop == StBinaryOp::Div) {
                long long cv = 0;
                if (TryConstInt(*e.b, &cv) && cv == 0)
                    Fail(e.pos, "整型除法的除数是常量 0（IEC 会在编译期报错，"
                                "运行期我们把它当 0 处理，请先判零）");
            }
            l = EmitExpr(*e.a);
            r = EmitExpr(*e.b);
            switch (e.bop) {
                case StBinaryOp::Add: op = kAdd; break;
                case StBinaryOp::Sub: op = kSub; break;
                case StBinaryOp::Mul: op = kMul; break;
                case StBinaryOp::Div: op = kDiv; break;
                case StBinaryOp::Mod: op = kMod; break;
                case StBinaryOp::And: op = kAnd; break;
                case StBinaryOp::Or:  op = kOr; break;
                case StBinaryOp::Xor: op = kXor; break;
                default: break;
            }
        }
        std::string t = NewTemp();
        Emit(op, t, l, r);
        return t;
    }
    }
    Fail(e.pos, "内部错误：未知表达式");
}

// 比较操作数可归一到的类型名集合（空集 = 判不了，调用方不拦）。判据对齐 matiec：
//   - widen_CMP_table 里每个初等类型只与**自己**成行（datatype_functions.cc:372-382），
//     narrow 阶段取两侧候选集的交集，为空即 "Data type mismatch"
//     （narrow_candidate_datatypes.cc:1575-1604）。比较不做隐式转换，因此链式比较
//     a < b < c 会被拦下：(a<b) 归一到 BOOL，而右侧是数值（matiec 同样报错）。
//   - 字面量按 matiec 的候选集参与：整数字面量见 PushIntLitCands，实数字面量只有
//     REAL/LREAL，日期时间字面量（T#/D#/TOD#/DT#）只归一到自己那一族。
// 判不出的操作数（外部变量、未标注名、指针）返回空集 —— 不因为猜不出而误拦。
void StCodegen::ComparisonCands(const StExpr& e, std::vector<std::string>* out,
                                std::string* desc) {
    switch (e.kind) {
    case StExprKind::Literal:
        if (e.IsStrLit()) {
            // 字符串在比较处的专用分支另有更精确的检查（两侧必须都是字符串）
            out->push_back("STRING");
            out->push_back("CHAR");
            *desc = "字符串字面量";
            return;
        }
        if (e.IsRealLit()) {
            PushRealLitCands(e.literal.AsReal(), out);
            *desc = "实数字面量";
            return;
        }
        if (e.isBoolLit) {   // TRUE/FALSE/BOOL#…
            out->push_back("BOOL");
            *desc = "BOOL";
            return;
        }
        if (const char* tn = TimeLitTypeName(e.litText)) {
            out->push_back(tn);
            *desc = tn;
            return;
        }
        PushIntLitCands(e.literal.AsInt(), /*negated=*/false, out);
        *desc = "整数字面量 " + std::to_string(e.literal.AsInt());
        return;
    case StExprKind::Unary:
        if (e.uop == StUnaryOp::AddrOf) return;   // 指针值不参与比较
        if (e.uop == StUnaryOp::Neg && e.a->kind == StExprKind::Literal) {
            if (e.a->IsRealLit()) {
                PushRealLitCands(-e.a->literal.AsReal(), out);
                *desc = "实数字面量";
                return;
            }
            if (const char* tn = TimeLitTypeName(e.a->litText)) {   // -T#5s
                out->push_back(tn);
                *desc = tn;
                return;
            }
            PushIntLitCands(-e.a->literal.AsInt(), /*negated=*/true, out);
            *desc = "整数字面量 " + std::to_string(-e.a->literal.AsInt());
            return;
        }
        ComparisonCands(*e.a, out, desc);   // +x / NOT x 的类型随操作数
        return;
    case StExprKind::Binary: {
        switch (e.bop) {
        case StBinaryOp::Eq: case StBinaryOp::Ne: case StBinaryOp::Lt:
        case StBinaryOp::Gt: case StBinaryOp::Le: case StBinaryOp::Ge:
            out->push_back("BOOL");   // 比较的结果是 BOOL
            *desc = "BOOL";
            return;
        case StBinaryOp::And: case StBinaryOp::Or: case StBinaryOp::Xor: {
            // 位运算同型（matiec 的 widen_AND/OR/XOR_table 只列 ANY_BIT 的同型行）
            std::vector<std::string> la, ra;
            std::string da, dra;
            ComparisonCands(*e.a, &la, &da);
            ComparisonCands(*e.b, &ra, &dra);
            for (const std::string& x : la)
                for (const std::string& y : ra)
                    if (IEquals(x, y.c_str())) { out->push_back(x); break; }
            if (!out->empty()) *desc = out->front();
            return;
        }
        default: break;
        }
        // 算术：有实型参与就是 REAL/LREAL，否则取两侧候选的公共项。交不出来
        // （例如 INT 与 DINT 相加 —— IEC 允许加宽）就返回空，不在这一层判。
        if (ExprIsReal(e)) {
            out->push_back("REAL");
            out->push_back("LREAL");
            *desc = "REAL";
            return;
        }
        std::vector<std::string> la, ra;
        std::string da, dra;
        ComparisonCands(*e.a, &la, &da);
        ComparisonCands(*e.b, &ra, &dra);
        for (const std::string& x : la)
            for (const std::string& y : ra)
                if (IEquals(x, y.c_str())) { out->push_back(x); break; }
        if (!out->empty()) *desc = out->front();
        return;
    }
    default:
        break;
    }
    // Var / Call：类型推断给的规范名。枚举一并带上枚举名，于是"枚举与整数比较"
    // 也会被拦下；指针/结构体/FB 实例/未标注名返回空集。
    const TypeInfo t = TypeOfExpr(e);
    if (t.k == TypeInfo::K::Enum) {
        out->push_back(t.name);
        *desc = t.name;
        return;
    }
    if (t.k != TypeInfo::K::Scalar || t.name.empty()) return;
    out->push_back(t.name);
    *desc = t.name;
}

// IF/ELSIF/WHILE/UNTIL 的条件（以及 SEL/GATE 的选择输入）必须是 BOOL：matiec 的
// IF/WHILE/REPEAT 条件只收 BOOL（对 INTEGER/REAL/STRING 报 "Invalid data type for
// 'IF' condition"），不像 C 那样做"非零即真"。我们原来一律按非零判定，于是
// `IF counter THEN` 这种在 matiec 编不过的写法会静默通过。类型判不出来的一侧
// （外部变量、LD 位名）照旧放行 —— 与 ComparisonCands 的"空集不拦"一致。
void StCodegen::CheckBoolCondition(const StExpr& cond, const char* what) {
    std::vector<std::string> cands;
    std::string desc;
    ComparisonCands(cond, &cands, &desc);
    if (cands.empty()) return;
    for (const std::string& t : cands)
        if (IEquals(t, "BOOL")) return;
    Fail(cond.pos, std::string(what) + " 必须是 BOOL，收到 '" + desc +
                       "'（IEC 不做真值转换，请写显式比较）");
}

// 比较运算：IR 中的比较是 IF 组 Op（52/53/54），用
//   CLEAR bit / IF <cmp> / SET bit / END_IF
// 产生 0/1 结果；反向形式（<>、<=、>=）再经 NOT 取反。
std::string StCodegen::EmitComparison(const StExpr& e) {
    // 枚举比较校验：两侧同为枚举须同类型；枚举与整数字面量比较直接拒绝
    const TypeInfo lt = TypeOfExpr(*e.a);
    const TypeInfo rt = TypeOfExpr(*e.b);
    if (lt.k == TypeInfo::K::Enum && rt.k == TypeInfo::K::Enum &&
        !IEquals(lt.name, rt.name.c_str()))
        Fail(e.pos, "枚举比较类型不匹配：'" + lt.name + "' 与 '" + rt.name + "'");
    if (lt.k == TypeInfo::K::Enum && rt.k == TypeInfo::K::Scalar &&
        e.b->kind == StExprKind::Literal)
        Fail(e.pos, "枚举不能与整数字面量比较（请使用 " + lt.name + "#值）");
    if (rt.k == TypeInfo::K::Enum && lt.k == TypeInfo::K::Scalar &&
        e.a->kind == StExprKind::Literal)
        Fail(e.pos, "枚举不能与整数字面量比较（请使用 " + rt.name + "#值）");

    // 字符串比较：按 IEC 的字符序列字典序。窄串按字节、宽串按 UTF-8 的码点序
    //（UTF-8 的字节序与码点序一致，所以逐字节无符号比较对两者都成立）；大小写敏感，
    // 与 "TRUE"≠"true" 的文本语义一致。
    const bool lStr = lt.IsString(), rStr = rt.IsString();
    if (lStr || rStr) {
        if (!lStr || !rStr)
            Fail(e.pos, std::string("字符串只能与字符串比较（") +
                            (lStr ? "右" : "左") + "侧不是字符串，请先用 TO_STRING 转换）");
        if (lt.IsWide() != rt.IsWide())
            Fail(e.pos, "STRING/CHAR 不能与 WSTRING/WCHAR 直接比较（两种形态分别按字节/"
                        "按码点，序不等价）。请先用 STRING_TO_WSTRING / "
                        "WSTRING_TO_STRING 转成同一形态");
        const std::string l = EmitStringExpr(*e.a);
        const std::string r = EmitStringExpr(*e.b);
        // 只有"相等"和"小于"两个条件 Op，其余用交换操作数 + 取反组合出来：
        //   a>b ≡ b<a；a<=b ≡ !(b<a)；a>=b ≡ !(a<b)
        bool eqForm = true;      // false → IF_STR_LESS
        bool swapOps = false;
        bool invert = false;
        switch (e.bop) {
            case StBinaryOp::Eq: break;
            case StBinaryOp::Ne: invert = true; break;
            case StBinaryOp::Lt: eqForm = false; break;
            case StBinaryOp::Gt: eqForm = false; swapOps = true; break;
            case StBinaryOp::Le: eqForm = false; swapOps = true; invert = true; break;
            case StBinaryOp::Ge: eqForm = false; invert = true; break;
            default:
                Fail(e.pos, "字符串只支持 = <> < > <= >= 比较");
                return l;
        }
        std::string n1 = l, n2 = r;
        if (swapOps) std::swap(n1, n2);
        const std::string bit = NewTemp();
        Emit(kClearBit, bit);
        Emit(eqForm ? kIfStrEq : kIfStrLt, n1, n2);
        Emit(kSetBit, bit);
        Emit(kEndIf);
        if (!invert) return bit;
        const std::string t = NewTemp();
        Emit(kNot, t, bit);
        return t;
    }

    // 两侧必须能归一到同一类型：IEC 的比较不做隐式转换（matiec 的 widen_CMP_table
    // 每个类型只与自己成行，两侧候选集的交集为空即 "Data type mismatch"）。这条同时
    // 拦下链式比较 a < b < c —— (a<b) 是 BOOL，与数值不同型，放过去会静默按 0/1 比。
    std::vector<std::string> candL, candR;
    std::string descL, descR;
    ComparisonCands(*e.a, &candL, &descL);
    ComparisonCands(*e.b, &candR, &descR);
    if (!candL.empty() && !candR.empty()) {
        bool same = false;
        for (const std::string& x : candL)
            for (const std::string& y : candR)
                if (IEquals(x, y.c_str())) same = true;
        if (!same)
            Fail(e.pos, "比较两侧类型不一致：'" + descL + "' 与 '" + descR +
                            "'（IEC 的比较两侧必须同型，"
                            "请用 <类型>_TO_<类型> 显式转换）");
    }

    // 实型比较走浮点 IF 变体（同属 IF 组，ELSE/END_IF 配对逻辑复用）；
    // 混合 REAL/整型时整型侧隐式加宽，避免按整数静默截断后比较。
    const bool real = ExprIsReal(*e.a) || ExprIsReal(*e.b);
    std::string l = real ? EmitRealOperand(*e.a) : EmitExpr(*e.a);
    std::string r = real ? EmitRealOperand(*e.b) : EmitExpr(*e.b);
    const bool rIsLit = e.b->kind == StExprKind::Literal;
    bool invert = false;
    int ifOp = 0;
    std::string n1, n2;
    IrValue lit;

    switch (e.bop) {
    case StBinaryOp::Eq:
        ifOp = real ? kFIfEqVar : kIfEqVar; n1 = l; n2 = r;
        break;
    case StBinaryOp::Ne:
        ifOp = real ? kFIfEqVar : kIfEqVar; n1 = l; n2 = r; invert = true;
        break;
    case StBinaryOp::Lt:  // l < r
        if (rIsLit) { ifOp = real ? kFIfLesLit : kIfLesLit; n1 = l; lit = e.b->literal; }
        else        { ifOp = real ? kFIfGrtVar : kIfGrtVar; n1 = r; n2 = l; }  // r > l
        break;
    case StBinaryOp::Gt:
        ifOp = real ? kFIfGrtVar : kIfGrtVar; n1 = l; n2 = r;
        break;
    case StBinaryOp::Le:  // !(l > r)
        ifOp = real ? kFIfGrtVar : kIfGrtVar; n1 = l; n2 = r; invert = true;
        break;
    case StBinaryOp::Ge:  // !(l < r)
        if (rIsLit) { ifOp = real ? kFIfLesLit : kIfLesLit; n1 = l; lit = e.b->literal; }
        else        { ifOp = real ? kFIfGrtVar : kIfGrtVar; n1 = r; n2 = l; }
        invert = true;
        break;
    default:
        Fail(e.pos, "内部错误：未知比较运算");
    }

    std::string bit = NewTemp();
    Emit(kClearBit, bit);                       // 默认假
    if (ifOp == kIfLesLit || ifOp == kFIfLesLit) Emit(ifOp, n1, "", "", lit);
    else Emit(ifOp, n1, n2);
    Emit(kSetBit, bit);                         // 条件真时置位
    Emit(kEndIf);
    if (!invert) return bit;
    std::string t = NewTemp();
    Emit(kNot, t, bit);                         // 0/1 取反
    return t;
}

// ---- 字符串表达式 ----
//
// 值模型：字符串槽是 IrValue::Kind::Str，与整数/浮点槽互斥（解释器不做跨形态
// 隐式转换），所以数值侧的统一守卫在 EmitExpr 开头，这里只负责产生字符串槽。
// 容量（STRING[n]）在**赋值点**通过 Op 的 aux 施加，中间临时一律不截断 ——
// 与 IEC 的"结果长度由目标变量决定、超长时静默截断"一致。

// aux 携带"按字节还是按码点"的宽标记（见 IrModel.hpp 的 PackStrAux）：中间临时
// 一律不截断（aux 容量给 0），但 LEFT/RIGHT/LEN/FIND 的**单位**必须跟着源串形态走，
// 所以每个站点都要把 wide 传下去。
std::string StCodegen::EmitStrCat(const std::string& a, const std::string& b) {
    const std::string t = NewTemp();
    Emit(kStrCat, t, a, b);
    return t;
}

std::string StCodegen::EmitStrHead(const std::string& src, const std::string& nInt,
                                   long long aux) {
    const std::string t = NewTemp();
    Emit(kStrLeft, t, src, nInt, IrValue(), aux);
    return t;
}

// src 从 1 基位置 p 到末尾。用 RIGHT(src, LEN(src)-p+1) 表达：
//   p > 长度 → n <= 0 → RIGHT 给空串（IEC 的位置越界语义）
//   p < 1   → n > 长度 → RIGHT 给整串（位置非法时的宽容侧）
std::string StCodegen::EmitStrTail(const std::string& src, const std::string& pInt,
                                   long long aux) {
    const std::string len = NewTemp();
    Emit(kStrLen, len, src, "", IrValue(), aux);
    const std::string m = NewTemp();
    Emit(kSub, m, len, pInt);
    const std::string one = NewTemp();
    Emit(kVarToLit, one, "", "", 1);
    const std::string n = NewTemp();
    Emit(kAdd, n, m, one);
    const std::string t = NewTemp();
    Emit(kStrRight, t, src, n, IrValue(), aux);
    return t;
}

std::string StCodegen::EmitStringExpr(const StExpr& e) {
    if (e.kind == StExprKind::Literal && e.IsStrLit()) {
        const std::string t = NewTemp();
        Emit(kStrLit, t, "", "", e.literal);
        return t;
    }
    if (e.kind == StExprKind::Var) {
        if (!e.suffix.empty() && e.suffix.back().kind == StSuffix::Kind::Deref) {
            TypeInfo pointee;
            const std::string ptr = PointerSlotOf(e, e.pos, &pointee);
            if (!ResolveType(pointee.name, e.pos).IsString())
                Fail(e.pos, "'" + e.name + "^' 不是字符串，不能按字符串使用");
            const std::string t = NewTemp();
            Emit(kDerefLoad, t, ptr);   // 整槽拷贝，保持字符串形态
            return t;
        }
        const AccessPath ap = ResolveAccess(e);
        if (ap.type.IsReference()) {
            // 字符串引用作右值：整槽解引用（kDerefLoad 保持字符串形态），
            // 不能直接返回 ap.flat —— 那是引用槽自己（一个整数）
            if (ap.hasVarIdx)
                Fail(e.pos, "引用的隐式解引用不支持含变量下标的宿主（请用常量下标）");
            if (!ResolveType(ap.type.name, e.pos).IsString())
                Fail(e.pos, "引用 '" + ap.flat + "' 指向 '" + ap.type.name +
                                "'，不是字符串，不能按字符串使用");
            const std::string t = NewTemp();
            Emit(kDerefLoad, t, ap.flat);
            return t;
        }
        if (!ap.type.IsString())
            Fail(e.pos, "变量 '" + ap.flat + "' 的类型 '" + ap.type.name +
                            "' 不是字符串（STRING/CHAR）");
        if (ap.hasVarIdx) {
            EmitElemSeq(ap);
            const std::string t = NewTemp();
            Emit(kElemLoad, t);
            return t;
        }
        return ap.flat;   // 只读使用，无需拷贝
    }
    if (e.kind == StExprKind::Binary && e.bop == StBinaryOp::Add) {
        const std::string a = EmitStringExpr(*e.a);
        const std::string b = EmitStringExpr(*e.b);
        return EmitStrCat(a, b);
    }
    if (e.kind == StExprKind::Call) {
        if (IsStringCall(e.callee)) return EmitStringCall(e);
        // 选择类内建（MIN/MAX/SEL/MUX/GATE）按实参形态自行分支，结果也是字符串槽；
        // 带类型守卫，免得把纯数值调用（如 MIN(1,2)）当字符串取出来
        {
            std::string up;
            for (char c : e.callee)
                up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if ((up == "MIN" || up == "MAX" || up == "SEL" || up == "MUX" ||
                 up == "GATE") &&
                TypeOfExpr(e).IsString())
                return EmitCall(e);
        }
        ConvSpec conv;
        if (ParseConvName(e.callee, &conv)) {
            // 目标是**任一种**字符串形态（STRING/CHAR/WSTRING/WCHAR）都走字符串侧；
            // 只认 STRING 的话 `t := STRING_TO_WSTRING('abc')` 会报"结果不是字符串"
            const StBasicTypeInfo* di = StFindBasic(StClassifyBasic(conv.dstName));
            if (di != nullptr && di->isString) return EmitConversion(e, conv);
        }
    }
    Fail(e.pos, "该表达式的结果不是字符串（需要 STRING/CHAR 变量、'字面量'，"
                "或用 TO_STRING 显式转换）");
}

std::string StCodegen::EmitStringCall(const StExpr& e) {
    auto is = [&](const char* k) { return IEquals(e.callee, k); };
    auto two = [&]() {
        if (e.args.size() != 2) Fail(e.pos, e.callee + " 需要 2 个实参");
    };
    auto three = [&]() {
        if (e.args.size() != 3) Fail(e.pos, e.callee + " 需要 3 个实参");
    };
    // 字符串实参的宽窄必须一致：混用时"数什么"没有唯一答案（字节 vs 码点），且
    // CONCAT 的一窄一宽会产出半 UTF-8 半原始字节的值。要跨就用
    // STRING_TO_WSTRING / WSTRING_TO_STRING 显式转码。
    // 返回 subject（第一个字符串实参）的 aux：中间临时不截断，只带宽标记。
    auto strAux = [&](const char* what) {
        bool wide = false, narrow = false;
        for (const auto& arg : e.args) {
            const TypeInfo t = TypeOfExpr(*arg);
            if (!t.IsString()) continue;   // 长度/位置实参是整数
            if (t.IsWide()) wide = true; else narrow = true;
        }
        if (wide && narrow)
            Fail(e.pos, std::string(what) +
                            " 的实参混用了 STRING/CHAR 与 WSTRING/WCHAR（两种形态"
                            "按字节/按码点不同）。请先用 STRING_TO_WSTRING / "
                            "WSTRING_TO_STRING 显式转码");
        const TypeInfo s = TypeOfExpr(*e.args[0]);
        return TypeInfo::StrAuxOf(s.IsWide());
    };

    if (is("CONCAT")) {
        if (e.args.empty())   // matiec lib/standard_functions.txt: "IN 1 .."
            Fail(e.pos, "CONCAT 至少需要 1 个实参（IEC 的可扩展形式）");
        strAux("CONCAT");
        std::string acc = EmitStringExpr(*e.args[0]);
        for (size_t i = 1; i < e.args.size(); ++i)
            acc = EmitStrCat(acc, EmitStringExpr(*e.args[i]));
        return acc;
    }
    if (is("LEFT") || is("RIGHT")) {
        two();
        const long long aux = strAux(e.callee.c_str());
        const std::string s = EmitStringExpr(*e.args[0]);
        const std::string n = EmitExpr(*e.args[1]);   // 长度：必须是整数表达式
        const std::string t = NewTemp();
        Emit(is("LEFT") ? kStrLeft : kStrRight, t, s, n, IrValue(), aux);
        return t;
    }
    if (is("MID")) {
        // MID(IN, L, P)：从 P 起取 L 个 = HEAD(TAIL(IN, P), L)
        three();
        const long long aux = strAux("MID");
        const std::string s = EmitStringExpr(*e.args[0]);
        const std::string l = EmitExpr(*e.args[1]);
        const std::string p = EmitExpr(*e.args[2]);
        return EmitStrHead(EmitStrTail(s, p, aux), l, aux);
    }
    if (is("DELETE")) {
        // DELETE(IN, L, P)：删掉从 P 起的 L 个 = CAT(HEAD(IN, P-1), TAIL(IN, P+L))
        three();
        const long long aux = strAux("DELETE");
        const std::string s = EmitStringExpr(*e.args[0]);
        const std::string l = EmitExpr(*e.args[1]);
        const std::string p = EmitExpr(*e.args[2]);
        const std::string one = NewTemp();
        Emit(kVarToLit, one, "", "", 1);
        const std::string pm = NewTemp();
        Emit(kSub, pm, p, one);
        const std::string pl = NewTemp();
        Emit(kAdd, pl, p, l);
        return EmitStrCat(EmitStrHead(s, pm, aux), EmitStrTail(s, pl, aux));
    }
    if (is("INSERT") || is("REPLACE")) {
        // INSERT(IN1, IN2, P)   ：把 IN2 插到 IN1 的第 P 个字符之前
        // REPLACE(IN1, IN2, L, P)：把 IN1 从 P 起的 L 个字符换成 IN2
        // L==0 时 REPLACE 退化为 INSERT，因此共用同一展开式；INSERT 补一个 0。
        if (is("INSERT")) {
            if (e.args.size() != 3) Fail(e.pos, "INSERT 需要 3 个实参（IN1, IN2, P）");
        } else if (e.args.size() != 4) {
            Fail(e.pos, "REPLACE 需要 4 个实参（IN1, IN2, L, P）");
        }
        const long long aux = strAux(is("INSERT") ? "INSERT" : "REPLACE");
        const std::string a = EmitStringExpr(*e.args[0]);
        const std::string b = EmitStringExpr(*e.args[1]);
        const std::string l = is("INSERT") ? [&] {
            const std::string z = NewTemp();
            Emit(kVarToLit, z, "", "", 0);
            return z;
        }() : EmitExpr(*e.args[2]);
        const std::string p = EmitExpr(*e.args[is("INSERT") ? 2 : 3]);
        const std::string one = NewTemp();
        Emit(kVarToLit, one, "", "", 1);
        const std::string pm = NewTemp();
        Emit(kSub, pm, p, one);
        const std::string pl = NewTemp();
        Emit(kAdd, pl, p, l);
        return EmitStrCat(EmitStrCat(EmitStrHead(a, pm, aux), b),
                          EmitStrTail(a, pl, aux));
    }
    Fail(e.pos, "内部错误：未知的字符串函数 '" + e.callee + "'");
}

// ---- IEC 61131-3 类型转换函数族 ----

// 名字形如 <Src>_TO_<Dst> 或 ANY_TO_<Dst>。只认一处 "_TO_"，且两端都不能为空。
bool StCodegen::ParseConvName(const std::string& callee, ConvSpec* out) {
    std::string up;
    up.reserve(callee.size());
    for (char c : callee)
        up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const size_t pos = up.find("_TO_");
    if (pos == std::string::npos) {
        // "TO_<目标>" 是 ANY_TO_<目标> 的通用简写（IEC 只有 <源>_TO_<目标> 与
        // ANY_TO_<目标> 两种拼法，但 TO_STRING/TO_REAL 是各家运行时的普遍写法）。
        // 这里按别名接受，目标类型是否受支持仍由 EmitConversion 给出精确报错。
        constexpr const char* kPre = "TO_";
        if (up.size() > 3 && up.compare(0, 3, kPre) == 0) {
            out->srcName = "ANY";
            out->dstName = up.substr(3);
            out->anySrc = true;
            return true;
        }
        return false;
    }
    if (pos == 0 || pos + 4 >= up.size()) return false;
    if (up.find("_TO_", pos + 4) != std::string::npos) return false;
    out->srcName = up.substr(0, pos);
    out->dstName = up.substr(pos + 4);
    out->anySrc = out->srcName == "ANY";
    return true;
}

// 该类型名是否"属于标准、但本版本语言范围还没纳入"——用于给出精确原因，
// 而不是笼统的"未知函数"（否则用户无法区分拼错名字与功能未实现）。
static bool IsPendingType(const std::string& n) {
    static const char* const kPending[] = {
        "WSTRING", "WCHAR", "LTIME",
    };
    for (const char* p : kPending)
        if (n == p) return true;
    return false;
}

// 把 int64 值规范到目标类型的位表示：按位宽截断，有符号目标再把符号位搬上
// 去后算术右移回补。全部用既有 Op（AND/SHL/SHR）展开，因此不需要运行期宽度表。
std::string StCodegen::NormalizeToInt(const std::string& v,
                                      const StBasicTypeInfo& target) {
    const int bits = target.bits;
    if (bits >= 64) return v;  // int64 已是完整宽度
    std::string m = NewTemp();
    Emit(kVarToLit, m, "", "", (1LL << bits) - 1);
    std::string t = NewTemp();
    Emit(kAnd, t, v, m);
    if (target.isUnsigned) return t;
    std::string sh = NewTemp();
    Emit(kVarToLit, sh, "", "", 64 - bits);
    std::string l = NewTemp();
    Emit(kShl, l, t, sh);
    std::string r = NewTemp();
    Emit(kShr, r, l, sh);
    return r;
}

// 常量折叠：把 raw 按目标类型的位表示回读（与 NormalizeToInt 同语义）。
static long long FoldToInt(long long raw, const StBasicTypeInfo& target) {
    const int bits = target.bits;
    if (bits >= 64) return raw;
    const unsigned long long m = (1ULL << bits) - 1;
    const unsigned long long u = static_cast<unsigned long long>(raw) & m;
    if (target.isUnsigned) return static_cast<long long>(u);
    const unsigned long long sign = 1ULL << (bits - 1);
    return (u & sign) != 0 ? static_cast<long long>(u) - (1LL << bits)
                           : static_cast<long long>(u);
}

std::string StCodegen::EmitPower(const StPos& pos, const StExpr& base,
                                 const StExpr& exp) {
    long long n = 0;
    if (!ExprIsReal(base) && !ExprIsReal(exp)) {
        if (!ConstLiteral(exp, &n))
            Fail(pos, "整数幂目前只支持常量指数（非常量指数请把操作数写成 REAL）");
        if (n < 0)
            Fail(pos, "整数幂的指数不能为负（负指数属 REAL 域，请把操作数写成 REAL）");
        if (n > 64)
            Fail(pos, "整数幂的常量指数过大（展开为逐次乘法，上限 64；"
                      "大指数请把操作数写成 REAL 用浮点幂）");
        const std::string b = EmitExpr(base);
        std::string acc = NewTemp();
        Emit(kVarToLit, acc, "", "", 1);          // n == 0 → 1
        for (long long i = 0; i < n; ++i) Emit(kMul, acc, acc, b);
        return acc;
    }
    std::string t = NewTemp();
    Emit(kFPow, t, EmitRealOperand(base), EmitRealOperand(exp));
    return t;
}

// ---- 枚举类型的转换族（<E>_TO_<INT|STRING> / <INT|STRING>_TO_<E>）----
// 参考的做法是给每个枚举声明现场生成一段 ST 函数体（同文件 141-297 行），
// 语义是"逐个比较枚举值，全部不中则 ENO := FALSE"。这里不生成 ST 文本，
// 直接在 IR 层展开同样的比较链，结果一致；ENO 用既有的故障通道（OP_TRAP_ENUM）。

StCodegen::EnumInfo StCodegen::EnumLookup(const std::string& name) const {
    EnumInfo none;
    if (types_ == nullptr || name.empty()) return none;
    std::string cur = name;
    for (int depth = 0; depth <= kMaxAliasDepth; ++depth) {
        for (const auto& [tn, vals] : types_->enums)
            if (IEquals(tn, cur.c_str())) return {&vals, tn};
        std::string next;
        for (const auto& [an, a] : types_->aliases)
            if (IEquals(an, cur.c_str())) { next = a.type; break; }
        if (next.empty()) return none;
        cur = next;
    }
    return none;
}

bool StCodegen::EnumConvType(const ConvSpec& conv, TypeInfo* out) const {
    const bool srcEnum = StClassifyBasic(conv.srcName) == StBasicType::Unknown &&
                         EnumLookup(conv.srcName).values != nullptr;
    const bool dstEnum = StClassifyBasic(conv.dstName) == StBasicType::Unknown &&
                         EnumLookup(conv.dstName).values != nullptr;
    if (!srcEnum && !dstEnum) return false;   // 一侧都不是枚举：普通转换通道
    if (out == nullptr) return true;
    if (dstEnum) {
        out->k = TypeInfo::K::Enum;
        out->name = EnumLookup(conv.dstName).canonName;
        return true;
    }
    if (const StBasicTypeInfo* oi = StFindBasic(StClassifyBasic(conv.dstName)))
        out->name = oi->name;   // 枚举→整数/字符串：结果类型在目标侧
    return true;
}

bool StCodegen::EmitEnumConversion(const StExpr& e, const ConvSpec& conv,
                                   std::string* out) {
    const std::string fn = e.callee;
    const bool srcEnum = StClassifyBasic(conv.srcName) == StBasicType::Unknown &&
                         EnumLookup(conv.srcName).values != nullptr;
    const bool dstEnum = StClassifyBasic(conv.dstName) == StBasicType::Unknown &&
                         EnumLookup(conv.dstName).values != nullptr;
    if (!srcEnum && !dstEnum) return false;
    if (e.args.size() != 1) Fail(e.pos, fn + " 需要 1 个实参");
    const StExpr& arg = *e.args[0];
    const EnumInfo en = EnumLookup(srcEnum ? conv.srcName : conv.dstName);
    const std::string other = srcEnum ? conv.dstName : conv.srcName;
    // IEC 只定义"枚举 ↔ 整数/字符串"，枚举之间没有转换（参考也不生成这一组）
    if (srcEnum && dstEnum)
        Fail(e.pos, fn + "：枚举 '" + en.canonName + "' 与 '" +
                        EnumLookup(conv.dstName).canonName +
                        "' 之间没有转换（请写 Mode_TO_INT 再 INT_TO_Color）");
    if (conv.anySrc && dstEnum)
        Fail(e.pos, fn + "：转成枚举 '" + en.canonName + "' 必须写明源类型（"
                        + "INT_TO_" + conv.dstName + " / STRING_TO_" + conv.dstName + "）");
    const StBasicTypeInfo* oi = StFindBasic(StClassifyBasic(other));
    if (oi == nullptr)
        Fail(e.pos, fn + "：枚举 '" + en.canonName + "' 只能与整数或字符串互转（'" +
                        other + "' 不是 IEC 61131-3 基本类型）");
    const bool toStr = oi->isString;
    if (!toStr && (oi->isReal || oi->id == StBasicType::Bool || StIsTimeFamily(oi->id)))
        Fail(e.pos, fn + "：'" + other + "' 不是整数，枚举只能与整数或字符串互转");

    // 实参类型一致性：枚举侧要求"同一个枚举"（按值表身份比，别名类型算同一个）；
    // 整数/字符串侧与普通转换同口径（未标注的字面量放行）
    const TypeInfo at = TypeOfExpr(arg);
    if (srcEnum) {
        if (at.k != TypeInfo::K::Enum || EnumLookup(at.name).values != en.values)
            Fail(e.pos, fn + " 的实参类型应为枚举 '" + en.canonName + "'，实际为 '" +
                            (at.name.empty() ? std::string("未标注") : at.name) + "'");
    } else if (!conv.anySrc && at.HasBasic() && at.Basic() != StClassifyBasic(other)) {
        Fail(e.pos, fn + " 的实参类型应为 " + other + "，实际为 '" + at.name + "'");
    }

    std::string avail;
    for (const auto& [vn, v] : *en.values) avail += (avail.empty() ? "" : ", ") + vn;
    // 命中位仍为 0 → 没有任何枚举值匹配上：告警一次并停止本段（参考在同处写
    // ENO := FALSE，运行期 ENO 通道见审计 §19.4）
    auto emitMissTrap = [&](const std::string& hit) {
        const std::string zero = NewTemp();
        Emit(kVarToLit, zero, "", "", 0);
        Emit(kIfEqVar, hit, zero);
        Emit(kTrapEnum, fn + "：值不属于枚举 '" + en.canonName + "'（取值：" + avail +
                            "），停止执行本段");
        Emit(kEndIf);
    };

    // <E>_TO_<INT>：枚举的存储值就是它的整数取值，所以是恒等转换，只做目标宽度
    // 规范化。参考给的是"在列表中的位置"（同文件 printEnumToInteger），显式初值时
    // 两者不等 —— 我们按 IEC 的"枚举常量值"走，见审计 §19.6。
    if (srcEnum && !toStr) {
        *out = NormalizeToInt(EmitExpr(arg), *oi);
        return true;
    }

    const long long aux = TypeInfo::StrAuxOf(oi->isWide);
    if (srcEnum) {
        // <E>_TO_STRING：文本形态用 IEC 字面量的写法 'COLOR#RED'（与参考同）
        const std::string v = EmitExpr(arg);
        const std::string t = NewTemp();
        Emit(kStrLit, t, "", "", IrValue::FromStr(""), aux);
        const std::string hit = NewTemp();
        Emit(kVarToLit, hit, "", "", 0);
        for (const auto& [vn, val] : *en.values) {
            const std::string tv = NewTemp();
            Emit(kVarToLit, tv, "", "", val);
            Emit(kIfEqVar, v, tv);
            Emit(kStrLit, t, "", "", IrValue::FromStr(en.canonName + "#" + vn), aux);
            Emit(kVarToLit, hit, "", "", 1);
            Emit(kEndIf);
        }
        emitMissTrap(hit);
        *out = t;
        return true;
    }

    if (toStr) {
        // STRING_TO_<E>：参考只认裸值名（'RED'），而它自己生成的 <E>_TO_STRING 给出
        // 的是限定名（'COLOR#RED'），两者不能往返。这里两种形态都认，把参考的这处
        // 不自洽补齐。
        const std::string s = EmitStringExpr(arg);
        const std::string res = NewTemp();
        const std::string hit = NewTemp();
        Emit(kVarToLit, res, "", "", en.values->front().second);
        Emit(kVarToLit, hit, "", "", 0);
        for (const auto& [vn, val] : *en.values) {
            const std::string forms[2] = {vn, en.canonName + "#" + vn};
            for (const std::string& f : forms) {
                const std::string lit = NewTemp();
                Emit(kStrLit, lit, "", "", IrValue::FromStr(f), aux);
                Emit(kIfStrEq, s, lit);
                Emit(kVarToLit, res, "", "", val);
                Emit(kVarToLit, hit, "", "", 1);
                Emit(kEndIf);
            }
        }
        emitMissTrap(hit);
        *out = res;
        return true;
    }

    // <INT>_TO_<E>：先判取值集合是否连续（无显式初值时就是 0..n-1）
    const std::string v = EmitExpr(arg);
    long long lo = en.values->front().second, hi = lo;
    bool distinct = true;
    std::set<long long> seen;
    for (const auto& [vn, val] : *en.values) {
        if (val < lo) lo = val;
        if (val > hi) hi = val;
        if (seen.insert(val).second == false) distinct = false;
    }
    const bool contiguous =
        distinct && hi - lo + 1 == static_cast<long long>(en.values->size());
    const bool checked = !conv.anySrc;
    long long ci = 0;
    if (contiguous && checked && ConstLiteral(arg, &ci) && (ci < lo || ci > hi))
        Fail(e.pos, fn + "：常量 " + std::to_string(ci) + " 不属于枚举 '" + en.canonName +
                        "'（取值 " + std::to_string(lo) + ".." + std::to_string(hi) + "）");
    if (contiguous) {
        // 连续集合：一条范围陷阱即可，与子界变量共用 OP_TRAP_RANGE 通道
        Emit(kTrapRange, v, en.canonName, "", IrValue(lo), hi);
        *out = v;
        return true;
    }
    // 不连续（写了显式初值）：逐个比较，命中才收下
    const std::string res = NewTemp();
    const std::string hit = NewTemp();
    Emit(kVarToLit, res, "", "", en.values->front().second);
    Emit(kVarToLit, hit, "", "", 0);
    for (const auto& [vn, val] : *en.values) {
        const std::string tv = NewTemp();
        Emit(kVarToLit, tv, "", "", val);
        Emit(kIfEqVar, v, tv);
        Emit(kVarToVar, res, v);
        Emit(kVarToLit, hit, "", "", 1);
        Emit(kEndIf);
    }
    emitMissTrap(hit);
    *out = res;
    return true;
}

std::string StCodegen::EmitConversion(const StExpr& e, const ConvSpec& convIn) {
    const std::string fn = e.callee;
    if (e.args.size() != 1)
        Fail(e.pos, fn + " 需要 1 个实参");
    const StExpr& arg = *e.args[0];

    // ---- 枚举转换族（一侧是用户枚举类型名，不进基本类型表）----
    {
        std::string r;
        if (EmitEnumConversion(e, convIn, &r)) return r;
    }

    // ---- BCD 拼法先归一化：位串侧名字剥回 BYTE/WORD/DWORD/LWORD 才能进类型表 ----
    BcdForm bf;
    const bool bcd = MatchBcdForm(convIn.srcName, convIn.dstName, &bf);
    ConvSpec conv = convIn;
    if (bcd) {
        std::string bits = bf.bitsName;
        if (bits.empty() && !bf.encode) {
            // 解码简写 BCD_TO_<BIN>：位串宽度只能从实参看（参考靠重载定这一维）
            const StBasicTypeInfo* a = StFindBasic(TypeOfExpr(arg).Basic());
            if (a != nullptr && IsBitStringId(a->id)) bits = a->name;
            long long ci = 0;
            if (bits.empty() && ConstLiteral(arg, &ci) && ci >= 0) {
                // 无标注的整数（如 16#1234）取能装下它的最窄位串
                for (const StBasicTypeInfo& t : StBasicTypes()) {
                    if (!IsBitStringId(t.id)) continue;
                    const unsigned long long cap =
                        t.bits >= 64 ? ~0ULL : (1ULL << t.bits) - 1;
                    if (static_cast<unsigned long long>(ci) <= cap) { bits = t.name; break; }
                }
            }
        }
        if (bits.empty())
            Fail(e.pos, fn + "：无法确定 BCD 侧的位串类型，请把两侧都写明"
                            "（编码如 USINT_TO_BCD_WORD，解码如 WORD_BCD_TO_USINT）");
        if (!IsBitStringId(StClassifyBasic(bits)))
            Fail(e.pos, fn + "：BCD 侧只能是位串类型（BYTE/WORD/DWORD/LWORD），'"
                            + bits + "' 不是");
        if (bf.encode) conv.dstName = bits; else conv.srcName = bits;
    }
    const StBasicType db = StClassifyBasic(conv.dstName);
    const StBasicType sb = conv.anySrc ? StBasicType::Unknown : StClassifyBasic(conv.srcName);
    auto unknownSide = [&](const std::string& n, const char* role) -> std::string {
        return IsPendingType(n)
            ? fn + "：" + role + "类型 '" + n + "' 尚未纳入本版本语言范围（阶段 1 第 4/5 项）"
            : fn + "：" + role + "类型 '" + n + "' 不是 IEC 61131-3 基本类型";
    };
    if (db == StBasicType::Unknown) Fail(e.pos, unknownSide(conv.dstName, "目标"));
    if (!conv.anySrc && sb == StBasicType::Unknown)
        Fail(e.pos, unknownSide(conv.srcName, "源"));
    const StBasicTypeInfo* di = StFindBasic(db);

    // 具名形式（如 WORD_TO_BYTE）要求实参声明类型与名字一致；ANY_TO_ 接受任意。
    // 实参是字面量时无类型标注（at.Basic()==Unknown），按 ANY 处理放行。
    const TypeInfo at = TypeOfExpr(arg);
    if (!conv.anySrc && at.Basic() != StBasicType::Unknown && at.Basic() != sb)
        Fail(e.pos, fn + " 的实参类型应为 " + conv.srcName + "，实际为 '" + at.name + "'");

    TypeInfo dt;
    dt.name = di->name;
    const bool checked = !conv.anySrc;  // 具名形式越界是错误；ANY_TO_ 的截断是合法语义

    // BCD 的另一侧必须是数字：日期时间虽然用 int64 存但是"时间"，实型/字符串/BOOL
    // 更没有十进制半字节的表示（ANY_TO_BCD_x 的 ANY 侧留给实参检查）
    if (bcd) {
        const StBasicTypeInfo* bin = StFindBasic(bf.encode ? sb : db);
        if (bin != nullptr && !IsBcdBinarySide(*bin))
            Fail(e.pos, fn + "：'" + (bf.encode ? conv.srcName : conv.dstName) +
                            "' 没有 BCD 表示（BCD 两侧都得是整数或位串类型）");
    }

    // ---- 字符串侧（必须在数值侧之前分派：字符串槽不能走整数/浮点 Op）----
    const bool srcStr = at.IsString();
    if (di->isString) {
        if (srcStr) {  // 字符串族内部：同形态整槽拷贝，跨形态必须转码
            const std::string v = EmitStringExpr(arg);
            const std::string t = NewTemp();
            const bool dstWide = di->isWide, srcWide = at.IsWide();
            if (dstWide == srcWide) {
                // CHAR→STRING、WCHAR→WSTRING 这类：值就是字符序列，长度由目标容量收
                Emit(kStrAssign, t, v, "", IrValue(), TypeInfo::StrAuxOf(dstWide));
            } else if (dstWide) {
                Emit(kStrToWStr, t, v);      // STRING(Latin-1 字节) → WSTRING(UTF-8)
            } else {
                Emit(kWStrToStr, t, v);      // WSTRING(UTF-8) → STRING(Latin-1)
            }
            return t;
        }
        if (StIsTimeFamily(at.Basic())) {
            // TIME/DATE/TOD/DT → 文本：文本形态就是 IEC 字面量的"体"，与词法层
            // 折叠字面量用的同一份换算（common/TimeText），所以往返自洽
            const std::string t = NewTemp();
            Emit(kTimeFormat, t, EmitExpr(arg), "", IrValue(), TimeKindAux(at.Basic()));
            return t;
        }
        const long long dstAux = TypeInfo::StrAuxOf(di->isWide);
        if (at.Basic() == StBasicType::Bool) {
            // BOOL_TO_STRING 给 'TRUE'/'FALSE'（IEC 约定），而不是数值 1/0
            const std::string v = EmitExpr(arg);
            const std::string t = NewTemp();
            Emit(kStrLit, t, "", "", IrValue::FromStr("FALSE"), dstAux);
            Emit(kIfBitSet, v);
            Emit(kStrLit, t, "", "", IrValue::FromStr("TRUE"), dstAux);
            Emit(kEndIf);
            return t;
        }
        const std::string t = NewTemp();
        if (ExprIsReal(arg)) {
            Emit(kStrFromReal, t, EmitRealOperand(arg), "", IrValue(), dstAux);
            return t;
        }
        Emit(kStrFromInt, t, EmitExpr(arg), "", IrValue(), dstAux);
        return t;
    }
    if (srcStr) {
        if (StIsTimeFamily(db)) {
            // 文本 → TIME/DATE/TOD/DT：可写 "T#1s" 也可写 "1s"（前缀与函数名不符时
            // 按文本里的前缀走，那更贴近用户意图）。文本非法按运行期故障报一次并取 0
            const std::string t = NewTemp();
            Emit(kStrToTime, t, EmitStringExpr(arg), "", IrValue(), TimeKindAux(db));
            return t;
        }
        if (di->isReal) {
            const std::string t = NewTemp();
            Emit(kStrToReal, t, EmitStringExpr(arg));
            return t;
        }
        if (db == StBasicType::Bool)
            Fail(e.pos, fn + "：字符串没有约定的布尔文本形式（请用数值比较）");
        const std::string v = NewTemp();
        Emit(kStrToInt, v, EmitStringExpr(arg));
        return NormalizeToInt(v, *di);   // 窄目标按位宽截断（STRING_TO_BYTE 等）
    }

    // ---- 目标为实型 ----
    if (di->isReal) {
        long long ci = 0;
        double cr = 0;
        std::string t = NewTemp();
        if (ConstRealLiteral(arg, &cr)) {
            Emit(kFVarToLit, t, "", "", IrValue::FromReal(cr));
            return t;
        }
        if (ConstLiteral(arg, &ci)) {
            Emit(kFVarToLit, t, "", "", IrValue::FromReal(static_cast<double>(ci)));
            return t;
        }
        // LREAL↔REAL 共用 double 存储：这里只做拷贝，不做 32 位舍入（已知偏差）
        Emit(kFVarToVar, t, EmitRealOperand(arg));
        return t;
    }

    // ---- 目标为 BOOL：非零即真 ----
    if (db == StBasicType::Bool) {
        if (ExprIsReal(arg))
            Fail(e.pos, fn + "：实型不能直接转 BOOL（先用 TRUNC/ROUND 取整）");
        std::string v = EmitExpr(arg);
        std::string n1 = NewTemp();
        Emit(kNot, n1, v);   // !x → 0/1
        std::string t = NewTemp();
        Emit(kNot, t, n1);   // !!x → 规范化为 0/1
        return t;
    }

    // ---- 目标为整型 / 位串 ----
    // BCD 族：到这里两侧都已是基本类型，把最后的窄化换成专用 Op（其余检查与普通
    // 转换同走一条通道，所以实参类型一致性、常量范围这些不会漏）
    if (bcd) {
        // ANY_TO_BCD_x 的实参类型不限，字符串/实型/日期时间在这里拦住：
        // 上面的通用分支会把它们按整数文本处理，得不到 BCD 位模式
        if (at.IsString() || ExprIsReal(arg) || StIsTimeFamily(at.Basic()))
            Fail(e.pos, fn + "：BCD 两侧都得是整数或位串类型");
        const StBasicTypeInfo& bs = *StFindBasic(bf.encode ? db : sb);
        long long ci = 0;
        if (ConstLiteral(arg, &ci)) {
            long long folded = 0;
            if (bf.encode) {
                if (ci < 0) Fail(e.pos, fn + "：负数没有 BCD 表示");
                long long lim = 1;
                for (int i = 0; i < bs.bits / 4; ++i) lim *= 10;
                --lim;                       // 10^位数 - 1
                if (checked && ci > lim)
                    Fail(e.pos, fn + "：常量 " + std::to_string(ci) + " 超出 " + bs.name +
                                    " 的 BCD 表示范围（最大 " + std::to_string(lim) + "）");
                folded = BcdEncode(ci);      // ANY 形式越界按参考丢弃高位数字
            } else {
                if (!BcdDecode(ci, bs.bits, &folded))
                    Fail(e.pos, fn + "：常量不是合法 BCD（存在大于 9 的半字节）");
                if (checked) CheckConstInRange(dt, folded, e.pos, fn + " 的实参");
            }
            const std::string t = NewTemp();
            Emit(kVarToLit, t, "", "", FoldToInt(folded, *di));
            return t;
        }
        const std::string v = EmitExpr(arg);
        const std::string t = NewTemp();
        // aux = 位串侧位宽：运行期只在 bits/4 个半字节内编解码，越界告警一次
        Emit(bf.encode ? kBinToBcd : kBcdToBin, t, v, "", IrValue(), bs.bits);
        return NormalizeToInt(t, *di);
    }
    long long ci = 0;
    double cr = 0;
    if (ConstLiteral(arg, &ci)) {
        if (checked) CheckConstInRange(dt, ci, e.pos, fn + " 的实参");
        std::string t = NewTemp();
        Emit(kVarToLit, t, "", "", FoldToInt(ci, *di));
        return t;
    }
    if (ConstRealLiteral(arg, &cr)) {
        const long long trunc = static_cast<long long>(cr);  // 向零取整
        if (checked) CheckConstInRange(dt, trunc, e.pos, fn + " 的实参");
        std::string t = NewTemp();
        Emit(kVarToLit, t, "", "", FoldToInt(trunc, *di));
        return t;
    }
    std::string v;
    if (ExprIsReal(arg)) {
        std::string rv = EmitRealOperand(arg);
        v = NewTemp();
        Emit(kRtoi, v, rv);   // 实→整：向零截断
    } else {
        v = EmitExpr(arg);
    }
    return NormalizeToInt(v, *di);
}

bool StCodegen::ArgIsString(const StExpr& e, size_t i) {
    return TypeOfExpr(*e.args[i]).IsString();
}

std::string StCodegen::Operand(const StExpr& e, size_t i, bool str, bool real) {
    if (str) return EmitStringExpr(*e.args[i]);
    if (real) return EmitRealOperand(*e.args[i]);
    return EmitExpr(*e.args[i]);
}

// ---- POU 互调（阶段 1 第 1 项）----

const StPouSignature* StCodegen::FindCallee(const std::string& name) const {
    if (catalog_ == nullptr) return nullptr;
    for (const auto& s : *catalog_)
        if (IEquals(s.name, name.c_str())) return &s;
    return nullptr;
}

// 跨 POU 的形参类型：只认基本类型身份。命名类型（结构体/枚举/别名）属于被调方
// 自己的类型表，调用方拿不到也不该猜 —— 退化成"只校验名字与元数"，绝不因此报错。
StCodegen::TypeInfo StCodegen::BasicTypeOnly(const std::string& tn) {
    TypeInfo t;
    if (const StBasicTypeInfo* b = StFindBasic(StClassifyBasic(tn)))
        t.name = b->name;
    return t;   // 未知类型名 → 空 name（未标注），与外部变量的处理一致
}

// 形参声明 -> 签名项：除名字/类型外，把容量与子界边界也带走。形参注入是 StLink 的
// 整槽拷贝（不经被调方语句序列），调用点若不知道这些边界，就越不发检查。
StParamInfo StCodegen::ParamInfoOf(const StVarDecl& d, const TypeInfo& t) {
    StParamInfo p;
    p.name = d.name;
    p.type = d.type;
    p.strCap = t.IsString() ? t.StrCap() : 0;
    p.hasSub = t.hasSub;
    p.subLo = t.subLo;
    p.subHi = t.subHi;
    return p;
}

// 签名项 -> 可用于赋值检查/存储的 TypeInfo（与 BasicTypeOnly 同一口径：
// 命名类型不带身份，只把声明约束补回去）
StCodegen::TypeInfo StCodegen::FormalType(const StParamInfo& p) {
    TypeInfo t = BasicTypeOnly(p.type);
    if (p.strCap != 0) t.strCap = p.strCap;
    t.hasSub = p.hasSub;
    t.subLo = p.subLo;
    t.subHi = p.subHi;
    return t;
}

// FB 实例的成员 inst.member：实例状态在运行期是 "<实例名>_<成员名>" 形式的扁平槽
// （调用点内联展开时按实例前缀铺开，见 common/StLink），所以成员访问在编译期就是
// 把两端拼成一个普通变量名 —— 与结构体成员（平坦名 "st.m"）同一套机制。
// 成员的**类型**没有本地类型表可查（它是被调 FB 自己的声明），只能从接口签名取：
// 实例的内部变量对外不可见（IEC 61131-3），所以只认 VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT。
StCodegen::TypeInfo StCodegen::FbMemberType(const std::string& instName,
                                            const TypeInfo& inst,
                                            const std::string& member,
                                            const StPos& pos, std::string* canon) {
    const StPouSignature* sig = FindCallee(inst.name);
    if (sig == nullptr)
        FailUnresolved(pos, "FB 实例 '" + instName + "' 的类型 '" + inst.name +
                                "' 不在可调用 POU 表里（被调 FB 必须先编译成功）",
                       inst.name);
    const StParamInfo* p = nullptr;
    for (const std::vector<StParamInfo>* list :
         {&sig->inputs, &sig->outputs, &sig->inOuts}) {
        for (const auto& q : *list)
            if (IEquals(q.name, member.c_str())) { p = &q; break; }
        if (p != nullptr) break;
    }
    if (p == nullptr)
        Fail(pos, "FB '" + sig->name + "' 的接口里没有成员 '." + member + "'（实例 '" +
                      instName + "'）。FB 的内部变量对外不可见，只有 VAR_INPUT / "
                      "VAR_OUTPUT / VAR_IN_OUT 能被这样访问");
    *canon = p->name;
    // 成员又是 FB 实例（inst.inner）：类型身份照旧记 FB 类型名，链上再折一层
    const StPouSignature* nested = FindCallee(p->type);
    if (nested != nullptr && nested->kind == StPouKind::FunctionBlock) {
        TypeInfo t;
        t.k = TypeInfo::K::FbInstance;
        t.name = nested->name;
        return t;
    }
    // 成员类型名本侧认识（同一工程的 TYPE 声明 / 基本类型）就按它解析，链条上的
    // .成员/下标/位访问才有类型可依；不认识（被调 FB 私有的命名类型）退化成
    // FormalType 的"只认基本类型身份"，不猜也不因此报错。
    if ((types_ != nullptr && types_->HasType(p->type)) || StIsBasicType(p->type)) {
        TypeInfo t = ResolveType(p->type, pos);
        if (p->strCap != 0) t.strCap = p->strCap;
        return t;
    }
    return FormalType(*p);
}

std::vector<const StExpr*> StCodegen::OrderCallArgs(
    const StExpr& e, const std::vector<StParamInfo>& formals) {
    if (!e.named) {
        // 位置实参只对应**显式**形参：EN/ENO 不在 IEC 的 parameter 列表里（表：
        // en/eno 是隐式接口成员），所以按位置对位时跳过它们。命名形式仍可用
        // EN := … 显式给；不给时由装载期注入 TRUE（"未连接即 TRUE"）。
        std::vector<const StExpr*> ordered(formals.size(), nullptr);
        size_t k = 0;
        for (const StExprPtr& a : e.args) {
            while (k < formals.size() && IsImplicitEnEno(formals[k].name)) ++k;
            if (k >= formals.size())
                Fail(e.pos, e.callee + " 只有 " + std::to_string(ExplicitFormalCount(formals)) +
                                " 个形参，位置实参给多了（EN/ENO 不占位置，需要请用 "
                                "EN := …）");
            ordered[k++] = a.get();
        }
        return ordered;
    }
    // 命名实参：按形参名对位（允许乱序，matiec 同）。缺哪些形参由调用方判——
    // 显式形参必须给全，EN/ENO 可以不给。
    std::string avail;
    for (const StParamInfo& p : formals) avail += (avail.empty() ? "" : ", ") + p.name;
    std::vector<const StExpr*> ordered(formals.size(), nullptr);
    for (size_t i = 0; i < e.args.size(); ++i) {
        const std::string& nm = i < e.argNames.size() ? e.argNames[i] : std::string();
        size_t idx = formals.size();
        for (size_t j = 0; j < formals.size(); ++j)
            if (IEquals(nm, formals[j].name.c_str())) { idx = j; break; }
        if (idx == formals.size())
            Fail(e.pos, e.callee + " 没有形参 '" + nm + "'（可用：" +
                            (avail.empty() ? std::string("无") : avail) + "）");
        if (ordered[idx] != nullptr)
            Fail(e.pos, "形参 '" + nm + "' 给了不止一次");
        ordered[idx] = e.args[i].get();
    }
    return ordered;
}

std::string StCodegen::EmitPouCall(const StExpr& e, const StPouSignature& sig) {
    if (sig.kind != StPouKind::Function)
        Fail(e.pos, "FB 调用是语句，不能出现在表达式里：请写成单独一行 " + e.callee +
                        "(IN := …, Q => …); 输出用 '=>' 绑到变量");
    if (sig.retVar.empty())
        Fail(e.pos, "被调 POU '" + sig.name + "' 没有返回值变量，不能作为表达式调用");
    // FUNCTION 的形参域 = 它自己的全部 VAR 声明（与 common/StLink 的 pre 分类一致）
    // 命名实参（f(a := 1, b := 2)）按形参名对位；内建的形参表在语法层已消化，
    // 走到这里的只剩用户 FUNCTION（见 StParser::ResolveNamedBuiltinArgs）。
    const std::vector<const StExpr*> ordered = OrderCallArgs(e, sig.varDecls);
    // 显式形参必须给全（IEC 无默认值，漏绑会读到上一次调用的残留值）；
    // EN/ENO 是隐式接口，不在此列
    std::string missing;
    for (size_t i = 0; i < sig.varDecls.size(); ++i) {
        if (IsImplicitEnEno(sig.varDecls[i].name) || ordered[i] != nullptr) continue;
        missing += (missing.empty() ? "" : ", ") + sig.varDecls[i].name;
    }
    if (!missing.empty())
        Fail(e.pos, sig.name + " 缺少实参 " + missing + "（EN/ENO 可以不给，缺省 EN 为 "
                        "TRUE；其余形参 IEC 没有默认值，必须逐个绑定）");

    // 实参必须是**变量名**（StLink 的 IsIdent 契约）：所以每个实参先求值进一个
    // 临时槽，再把临时槽名写进映射。按声明形参类型 EmitCopy，等于把本 POU 已有的
    // 全部赋值检查（范围/符号/REAL 加宽/字符串形态）原样套到跨 POU 的实参上。
    std::vector<std::pair<std::string, std::string>> pairs;
    for (size_t i = 0; i < ordered.size(); ++i) {
        if (ordered[i] == nullptr) continue;   // 未绑的 EN/ENO：装载期注入缺省值
        const std::string t = NewTemp();
        EmitCopy(t, *ordered[i], FormalType(sig.varDecls[i]), sig.varDecls[i].name);
        pairs.push_back({sig.varDecls[i].name, t});
    }
    const std::string res = NewTemp();
    pairs.push_back({sig.retVar, res});   // 返回值经 post 拷贝落到 res，即表达式值

    EmitStCallOp(e.pos, sig.name, std::string(), pairs);
    return res;
}

// kStCall 描述行 + 续行的发射：name3 分块只在整对之间断开，首块为描述行
// （literal=0），其余为续行（1）；name2 为 FB 实例前缀（FUNCTION 留空 → 由
// StLink 按 "POU_序号" 给自动前缀，避免同一 FUNCTION 的局部槽跨段别用）。
void StCodegen::EmitStCallOp(const StPos& pos, const std::string& pouName,
                             const std::string& instancePrefix,
                             const std::vector<std::pair<std::string, std::string>>& pairs) {
    std::vector<std::string> chunks;
    std::string cur;
    for (const auto& [formal, actual] : pairs) {
        const std::string pair = formal + "=" + actual;
        if (cur.empty()) cur = pair;
        else if (cur.size() + 1 + pair.size() <= kStCallChunkMax) cur += "," + pair;
        else { chunks.push_back(cur); cur = pair; }
        if (cur.size() > kStCallChunkMax)
            Fail(pos, "内部错误：单个参数映射对超过 " +
                          std::to_string(kStCallChunkMax) + " 字符（形参名过长）");
    }
    chunks.push_back(cur);
    for (size_t i = 0; i < chunks.size(); ++i)
        Emit(kStCall, i == 0 ? pouName : std::string(), instancePrefix, chunks[i],
             IrValue(static_cast<long long>(i == 0 ? 0 : 1)));
}

// 内建函数：ABS(x) / MIN(a,b,...) / MAX(a,b,...) / LIMIT(MN,IN,MX) / SQRT(x)
// 以及 IEC 61131-3 的类型转换函数族（<Src>_TO_<Dst> / ANY_TO_<Dst>，见
// EmitConversion）与 TRUNC/ROUND/CEIL/FLOOR。实参含 REAL 时算术内建走浮点变体；
// POU 调用不支持（经梯形图 ST_CALL）。
std::string StCodegen::EmitCall(const StExpr& e) {
    auto is = [&](const char* k) { return IEquals(e.callee, k); };

    // 逻辑时钟（毫秒）。双下划线前缀标明它是非标准扩展：IEC 61131-3 没有统一的
    // 取时函数，matiec 靠 {__SET_VAR(...,__CURRENT_TIME)} 内部 pragma 喂给定时器 FB。
    // 标准库的 TON/TOF/TP 用它，用户工程也可以（自己写周期性动作时比墙上时钟可测）。
    if (is("__TIME_MS")) {
        if (!e.args.empty()) Fail(e.pos, "__TIME_MS 不接受实参");
        const std::string t = NewTemp();
        Emit(kTimeNow, t, "", "");
        return t;
    }

    // 与内建函数同名的 POU 必须点名报错：调用会按内建解析，用户改了 POU 源码却
    // 静默跑内建版本，是典型的"看着没生效"陷阱。
    if (const StPouSignature* clash = FindCallee(e.callee);
        clash != nullptr && IsKnownCall(e.callee))
        Fail(e.pos, "POU '" + e.callee + "' 与内建函数同名，调用将按内建版本解析"
                    "（请重命名 POU，否则改它的源码不会生效）");

    // 命名实参在语法层就按标准函数形参表对好位了（StParser::ResolveNamedBuiltinArgs）。
    // 名字没登记进那张表的内建函数会带着 named=true 走到这里，与其按书写顺序错位
    // 求值，不如当场报出来（内部一致性问题，不是用户写的错）。
    if (e.named && FindCallee(e.callee) == nullptr)
        Fail(e.pos, "内部错误：内建函数 '" + e.callee +
                        "' 的形参名未登记（请补 StParser.cpp 的 StBuiltinCallFormals）");

    // ---- 类型转换函数族 ----
    {
        ConvSpec conv;
        if (ParseConvName(e.callee, &conv)) return EmitConversion(e, conv);
    }

    // ---- TRUNC / ROUND / CEIL / FLOOR：实型 → 整型（IEC 标准函数）----
    if (is("TRUNC") || is("ROUND") || is("CEIL") || is("FLOOR")) {
        if (e.args.size() != 1)
            Fail(e.pos, e.callee + " 需要 1 个实参");
        if (!ExprIsReal(*e.args[0]))
            Fail(e.pos, e.callee + " 的实参必须是 REAL/LREAL");
        std::string v = EmitRealOperand(*e.args[0]);
        std::string t = NewTemp();
        Emit(is("TRUNC") ? kRtoi : is("ROUND") ? kRoundF : is("CEIL") ? kCeil : kFloor,
             t, v);
        return t;
    }

    // ---- ADR / REF / LOC：取地址 ----
    // LOC(x) 在 IEC 61131-3 v3 里返回变量在实例内的地址；本项目的"地址"就是
    // 槽编号+1（见 IrInterpreter::SlotOf），与 ADR/REF 同一表示，因此三者同义。
    // 直接寻址单元（%MW0 一类）**不给槽地址**：它的"地址"就是字节映像里的那一格，
    // 拿槽号去解引用会读到无关的槽 —— 用 BYTEADR/BITADR 取真正的地址分量。
    if (is("ADR") || is("REF") || is("LOC")) {
        if (e.args.size() != 1)
            Fail(e.pos, e.callee + " 需要 1 个实参");
        if (e.args[0]->kind != StExprKind::Var)
            Fail(e.pos, e.callee + " 的参数必须是变量");
        const std::string an = NormalizeDirectAddr(e.args[0]->name);
        if (!an.empty() && an[0] == '%')
            Fail(e.pos, e.callee + " 不能作用于直接寻址单元 '" + an +
                            "'（它的地址就是字节映像里的格号，请用 "
                            "BYTEADR/WORDADR/DWORDADR/LWORDADR/BITADR）");
        AccessPath ap = ResolveAccess(*e.args[0]);
        if (ap.hasVarIdx)
            Fail(e.pos, e.callee + " 不支持含变量下标的访问链");
        std::string t = NewTemp();
        Emit(kPtrOf, t, ap.flat);
        return t;
    }

    // ---- 地址分量函数（IEC 61131-3 的 BITADR/BYTEADR/…，编译期即得常量）----
    // 直接地址在编译期就是完整的 (区, 字节, 位) 信息，因此这些函数不需要运行期
    // 支持：值直接折成字面量。区号不进地址值（三个区是彼此独立的地址空间，
    // 跨区比较地址没有意义 —— 与 IEC 的 direct variable 语义一致）。
    if (is("BITADR") || is("BYTEADR") || is("WORDADR") || is("DWORDADR") ||
        is("LWORDADR")) {
        const bool bitFn = is("BITADR");
        const int wantBytes = is("BYTEADR") ? 1 : is("WORDADR") ? 2
                          : is("DWORDADR") ? 4 : is("LWORDADR") ? 8 : 0;
        if (e.args.size() != 1) Fail(e.pos, e.callee + " 需要 1 个实参");
        if (e.args[0]->kind != StExprKind::Var)
            Fail(e.pos, e.callee + " 的参数必须是变量/直接寻址单元");
        const std::string an = NormalizeDirectAddr(e.args[0]->name);
        const DirectAddr d = an.empty() || an[0] != '%'
                                 ? DirectAddr{} : ParseDirectAddr(an);
        std::string t = NewTemp();
        if (d.ok) {
            if (bitFn) {
                // 位号只有"写了 .N"或宽度是 X 时才有；%MW0 的 BITADR 无定义
                if (!d.hasBit)
                    Fail(e.pos, "BITADR 需要位寻址对象（如 %MX5.3），'" + an +
                                    "' 没有位分量");
                Emit(kVarToLit, t, "", "", d.bit);
                return t;
            }
            if (wantBytes != 1 && !d.isBit())
                Fail(e.pos, std::string(e.callee) + " 的实参必须是位寻址对象（"
                            "%X 形态或带 .N 的直接地址），因为按" +
                            std::to_string(wantBytes) + " 字节为单位的地址只能对位说");
            if (wantBytes != 1) {
                // 对齐检查：位所在字节必须能被该宽度整除（%MX1.0 的 WORDADR 无定义）
                const long long bb = d.isBit() ? d.bitByte() : d.byte;
                if (bb % wantBytes != 0)
                    Fail(e.pos, std::string(e.callee) + " 要求 " +
                                    std::to_string(wantBytes) + " 字节对齐，而 '" + an +
                                    "' 落在字节 " + std::to_string(bb) + " 上");
                Emit(kVarToLit, t, "", "", bb / wantBytes);
            } else {
                Emit(kVarToLit, t, "", "", d.isBit() ? d.bitByte() : d.byte);
            }
            return t;
        }
        // 非直接地址：普通变量的位访问有"位号"，但它不在字节映像里，因此
        // BYTEADR 一类只能对直接寻址单元说。
        if (bitFn) {
            const AccessPath ap = ResolveAccess(*e.args[0]);
            if (!ap.hasBit)
                Fail(e.pos, "BITADR 的实参必须是位访问（x.N）或直接寻址位（%MX5.3）");
            Emit(kVarToLit, t, "", "", ap.bit);
            return t;
        }
        Fail(e.pos, std::string(e.callee) + " 只适用于直接寻址单元（%I*/%Q*/%M*），"
                    "本工程内的普通变量没有字节地址（ADR/LOC 给的是变量槽号）");
    }

    // ---- 字符串函数中返回整数的两个：LEN / FIND ----
    // （CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE 返回字符串，由
    //  EmitStringExpr 分流；出现在数值语境时 EmitExpr 的守卫先报出来）
    if (is("LEN") || is("FIND")) {
        const char* want = is("LEN") ? "LEN 需要 1 个实参（IN）"
                                     : "FIND 需要 2 个实参（IN, SUB）";
        if (e.args.size() != (is("LEN") ? 1u : 2u)) Fail(e.pos, want);
        // FIND 的两个实参形态必须一致（否则"位置"这个数没有单位可言）
        if (is("FIND") && TypeOfExpr(*e.args[0]).IsString() &&
            TypeOfExpr(*e.args[1]).IsString() &&
            TypeOfExpr(*e.args[0]).IsWide() != TypeOfExpr(*e.args[1]).IsWide())
            Fail(e.pos, "FIND 的 IN 与 SUB 形态不符：一个是 STRING/CHAR、另一个是 "
                        "WSTRING/WCHAR（返回的位置没有单位）");
        // 宽串按码点数/定位，窄串按字节（IEC 的 WSTRING LEN 是字符数）
        const long long aux = TypeInfo::StrAuxOf(TypeOfExpr(*e.args[0]).IsWide());
        const std::string s = EmitStringExpr(*e.args[0]);
        const std::string t = NewTemp();
        if (is("LEN")) {
            Emit(kStrLen, t, s, "", IrValue(), aux);
            return t;
        }
        Emit(kStrFind, t, s, EmitStringExpr(*e.args[1]), IrValue(), aux);
        return t;
    }

    // ---- 位移函数：IR 早有 Op(20-23)，此前只缺 ST 入口 ----
    if (is("SHL") || is("SHR") || is("ROL") || is("ROR")) {
        if (e.args.size() != 2)
            Fail(e.pos, e.callee + " 需要 2 个实参（IN, N）");
        if (ExprIsReal(*e.args[0]) || ExprIsReal(*e.args[1]))
            Fail(e.pos, e.callee + " 仅适用于位串/整型");
        std::string t = NewTemp();
        Emit(is("SHL") ? kShl : is("SHR") ? kShr : is("ROL") ? kRol : kRor,
             t, EmitExpr(*e.args[0]), EmitExpr(*e.args[1]));
        return t;
    }

    // ---- 选择函数 SEL / GATE / MUX（IEC 61131-3 标准函数）----
    // 三者都是 generic 函数，ANY_STRING 同样在覆盖范围内（字符串槽必须走
    // OP_STR_ASSIGN，落到整数拷贝上会把槽写成 0）。
    if (is("SEL")) {
        if (e.args.size() != 3)
            Fail(e.pos, "SEL 需要 3 个实参（G, IN0, IN1）");
        CheckBoolCondition(*e.args[0], "SEL 的选择输入 G");
        const bool str = ArgIsString(e, 1) || ArgIsString(e, 2);
        if (str && !(ArgIsString(e, 1) && ArgIsString(e, 2)))
            Fail(e.pos, "SEL 的两个候选值必须同为字符串或同为数值");
        const bool real = !str && (ExprIsReal(*e.args[1]) || ExprIsReal(*e.args[2]));
        std::string g = EmitExpr(*e.args[0]);
        std::string i0 = Operand(e, 1, str, real);
        std::string i1 = Operand(e, 2, str, real);
        std::string t = NewTemp();
        Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, t, i0);
        Emit(kIfBitSet, g);                       // G 非零 → 取 IN1
        Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, t, i1);
        Emit(kEndIf);
        return t;
    }
    if (is("GATE")) {
        // GATE(G, IN) = G ? IN : 0。标准里 GATE 是带 ENO 的功能块，这里按
        // 纯函数实现（无状态可省略）；DEPTH 需要跨调用状态，未实现。
        if (e.args.size() != 2)
            Fail(e.pos, "GATE 需要 2 个实参（G, IN）");
        CheckBoolCondition(*e.args[0], "GATE 的选择输入 G");
        const bool str = ArgIsString(e, 1);
        const bool real = !str && ExprIsReal(*e.args[1]);
        std::string g = EmitExpr(*e.args[0]);
        std::string in = Operand(e, 1, str, real);
        std::string t = NewTemp();
        if (str)      Emit(kStrLit, t, "", "", IrValue::FromStr(std::string()));
        else if (real) Emit(kFVarToLit, t, "", "", IrValue::FromReal(0.0));
        else           Emit(kVarToLit, t, "", "", 0);
        Emit(kIfBitSet, g);
        Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, t, in);
        Emit(kEndIf);
        return t;
    }
    if (is("MUX")) {
        if (e.args.size() < 2)   // matiec: "K : INT; IN 0 .." → K + 至少一个候选
            Fail(e.pos, "MUX 至少需要 2 个实参（K, IN0[, IN1, ...]）");
        bool str = false, real = false;
        for (size_t i = 1; i < e.args.size(); ++i) {
            if (ArgIsString(e, i)) str = true;
            else if (ExprIsReal(*e.args[i])) real = true;
        }
        if (str && real)
            Fail(e.pos, "MUX 的候选值必须同为字符串或同为数值");
        std::string k = EmitExpr(*e.args[0]);
        std::string t = NewTemp();
        Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, t, Operand(e, 1, str, real));
        for (size_t i = 2; i < e.args.size(); ++i) {
            std::string lit = NewTemp();
            Emit(kVarToLit, lit, "", "", static_cast<long long>(i - 1));
            Emit(kIfEqVar, k, lit);               // K == i-1 → 取 INi
            Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, t,
                 Operand(e, i, str, real));
            Emit(kEndIf);
        }
        return t;
    }

    // ---- 实型算术函数 ----
    {
        int fop = 0;
        if (is("SIN")) fop = kFsIn; else if (is("COS")) fop = kFsCos;
        else if (is("TAN")) fop = kFtAn; else if (is("ASIN")) fop = kFaSin;
        else if (is("ACOS")) fop = kFaCos; else if (is("ATAN")) fop = kFaTan;
        else if (is("EXP")) fop = kFExp; else if (is("LN")) fop = kFLn;
        else if (is("LOG")) fop = kFLog;
        if (fop != 0) {
            if (e.args.size() != 1)
                Fail(e.pos, e.callee + " 需要 1 个实参");
            std::string t = NewTemp();
            Emit(fop, t, EmitRealOperand(*e.args[0]));   // 整型实参隐式加宽
            return t;
        }
    }

    // ---- EXPT / ** ----
    if (is("EXPT")) {
        if (e.args.size() != 2)
            Fail(e.pos, "EXPT 需要 2 个实参（IN, EXP）");
        return EmitPower(e.pos, *e.args[0], *e.args[1]);
    }

    if (is("ABS") || is("SQRT")) {
        if (e.args.size() != 1)
            Fail(e.pos, is("ABS") ? "ABS 需要 1 个实参" : "SQRT 需要 1 个实参");
        const bool real = ExprIsReal(*e.args[0]);
        std::string v = real ? EmitRealOperand(*e.args[0]) : EmitExpr(*e.args[0]);
        std::string t = NewTemp();
        if (is("SQRT")) {
            Emit(real ? kFsqrt : kIsqrt, t, v);
            return t;
        }
        if (real) {
            Emit(kFabs, t, v);
            return t;
        }
        // ABS：t := 0; IF v < 0 THEN t := 0 - v ELSE t := v END_IF
        std::string z = NewTemp();
        Emit(kVarToLit, t, "", "", 0);
        Emit(kIfLesLit, v, "", "", 0);
        Emit(kVarToLit, z, "", "", 0);
        Emit(kSub, t, z, v);
        Emit(kElse);
        Emit(kVarToVar, t, v);
        Emit(kEndIf);
        return t;
    }
    if (is("MIN") || is("MAX")) {
        if (e.args.empty())
            Fail(e.pos, std::string(is("MIN") ? "MIN" : "MAX") +
                            " 至少需要 1 个实参（matiec 的 \"IN 1 ..\"）");
        // matiec 的库里 MIN/MAX 另有 STRING 重载（lib/standard_functions.txt），
        // 按字典序取最值；累加器同样是新建临时量（同下整数/实数路径）。
        if (ArgIsString(e, 0)) {
            for (const auto& a : e.args)
                if (!TypeOfExpr(*a).IsString())
                    Fail(a->pos, std::string(is("MIN") ? "MIN" : "MAX") +
                                     " 的实参必须同为字符串或同为数值");
            std::string t = NewTemp();
            Emit(kStrAssign, t, EmitStringExpr(*e.args[0]));
            for (size_t i = 1; i < e.args.size(); ++i) {
                const std::string r = EmitStringExpr(*e.args[i]);
                // 只有 IF_STR_LESS：MIN 判 r < t，MAX 判 t < r
                std::string bit = NewTemp();
                Emit(kClearBit, bit);
                if (is("MIN")) Emit(kIfStrLt, r, t);
                else           Emit(kIfStrLt, t, r);
                Emit(kSetBit, bit);
                Emit(kEndIf);
                const size_t j = static_cast<size_t>(Emit(kJmpIfBitClear, bit));
                Emit(kStrAssign, t, r);
                Fixup(j, Here());
            }
            return t;
        }
        const bool real = [&] {
            for (const auto& a : e.args)
                if (ExprIsReal(*a)) return true;
            return false;
        }();
        // 累加器必须是新建临时量：EmitExpr(Var) 返回的是变量本身的槽名，
        // 直接拿它当结果写会把第一个实参改掉（MIN(a, b) 静默改写 a）。
        std::string t = NewTemp();
        Emit(real ? kFVarToVar : kVarToVar, t,
             real ? EmitRealOperand(*e.args[0]) : EmitExpr(*e.args[0]));
        for (size_t i = 1; i < e.args.size(); ++i) {
            std::string r = real ? EmitRealOperand(*e.args[i]) : EmitExpr(*e.args[i]);
            // bit := (r < t)（MIN）或 (r > t)（MAX）——经 IF 组产生 0/1
            std::string bit = NewTemp();
            Emit(kClearBit, bit);
            const int cmp = real ? kFIfGrtVar : kIfGrtVar;
            if (is("MIN")) Emit(cmp, t, r);   // t > r ⇔ r < t
            else           Emit(cmp, r, t);
            Emit(kSetBit, bit);
            Emit(kEndIf);
            // bit 置位 = 需要替换 → 未置位时跳过拷贝（JMP_IF_BIT_CLEAR）
            const size_t j = static_cast<size_t>(Emit(kJmpIfBitClear, bit));
            Emit(real ? kFVarToVar : kVarToVar, t, r);
            Fixup(j, Here());
        }
        return t;
    }
    if (is("LIMIT")) {
        if (e.args.size() != 3)
            Fail(e.pos, "LIMIT 需要 3 个实参（MIN, IN, MAX）");
        const bool real = ExprIsReal(*e.args[0]) || ExprIsReal(*e.args[1]) ||
                          ExprIsReal(*e.args[2]);
        std::string mn = real ? EmitRealOperand(*e.args[0]) : EmitExpr(*e.args[0]);
        std::string in = real ? EmitRealOperand(*e.args[1]) : EmitExpr(*e.args[1]);
        std::string mx = real ? EmitRealOperand(*e.args[2]) : EmitExpr(*e.args[2]);
        std::string t = NewTemp();
        Emit(real ? kFVarToVar : kVarToVar, t, in);
        // IF in < mn THEN t := mn；IF in > mx THEN t := mx
        for (int dir = 0; dir < 2; ++dir) {
            // bit := (需替换)——未置位时跳过拷贝（JMP_IF_BIT_CLEAR）
            std::string bit = NewTemp();
            Emit(kClearBit, bit);
            const int cmp = real ? kFIfGrtVar : kIfGrtVar;
            if (dir == 0) Emit(cmp, mn, in);  // mn > in ⇔ in < mn
            else          Emit(cmp, in, mx);
            Emit(kSetBit, bit);
            Emit(kEndIf);
            const size_t j = static_cast<size_t>(Emit(kJmpIfBitClear, bit));
            Emit(real ? kFVarToVar : kVarToVar, t, dir == 0 ? mn : mx);
            Fixup(j, Here());
        }
        return t;
    }
    // ---- 不是内建函数：按 POU 签名表解析（POU 互调，见 EmitPouCall）----
    if (const StPouSignature* sig = FindCallee(e.callee)) return EmitPouCall(e, *sig);
    if (catalog_ != nullptr && catalog_->empty())
        FailUnresolved(e.pos, "不支持的函数 '" + e.callee +
                                  "'（当前工程还没有其它已编译的 POU 可供调用）",
                       e.callee);
    FailUnresolved(e.pos,
                   "不支持的函数 '" + e.callee +
                       "'（内建：ABS/MIN/MAX/LIMIT/SQRT/SEL/MUX/GATE/SHL/SHR/ROL/ROR/"
                       "EXPT/TRUNC/ROUND/CEIL/FLOOR/SIN/COS/TAN/ASIN/ACOS/ATAN/EXP/LN/LOG"
                       "/LEN/FIND/CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE"
                       " 与 <类型>_TO_<类型>；被调 POU 须先编译成功且名字在工程内唯一）",
                   e.callee);
}

// IEC 61131-3 的隐式转换只加宽、不收窄（表 22：小 ANY_INT 可以顶到大 ANY_INT，
// 反向必须写 <大>_TO_<小>；matiec 的 narrow_candidate_datatypes 同判据）。放行收窄
// 就是静默截断 —— DINT 的 100000 落进 INT 变量后运行期毫无痕迹。判据只在两侧类型
// 身份都明确时生效：字面量、VAR_EXTERNAL、LD 位名判不出来，按既有路径放行。
// 同宽 signed↔unsigned（INT↔WORD）放行：运行期用 int64 承载，同宽之间不丢位，
// 拒了只会逼出满屏无意义的显式转换。
void StCodegen::CheckImplicitIntConversion(const TypeInfo& dst, const TypeInfo& src,
                                           const StPos& pos,
                                           const std::string& dstName) {
    const StBasicTypeInfo* di = StFindBasic(dst.Basic());
    const StBasicTypeInfo* si = StFindBasic(src.Basic());
    if (di == nullptr || si == nullptr) return;
    if (di->isString || si->isString) return;   // 字符串侧另有形态守卫
    if (StIsTimeFamily(dst.Basic()) != StIsTimeFamily(src.Basic()))
        Fail(pos, "'" + dstName + "' 是 " + std::string(di->name) +
                      "，不能直接接受 " + si->name +
                      "（TIME/DATE 族与整型族之间需要显式 " + si->name + "_TO_" +
                      di->name + " 转换）");
    if (di->bits < si->bits)
        Fail(pos, std::string("把 ") + si->name + "（" + std::to_string(si->bits) +
                      " 位）赋给 " + di->name + "（" + std::to_string(di->bits) +
                      " 位）目标 '" + dstName +
                      "' 是收窄，IEC 不允许隐式进行（请写 " + si->name + "_TO_" +
                      di->name + "）");
}

void StCodegen::EmitCopy(const std::string& dst, const StExpr& e,
                         const TypeInfo& dstType, const std::string& dstLabel) {
    // 报错点名用调用方给的名字：跨 POU 注入时 dst 是内部临时量（"$t3"），
    // 对用户没有意义，该报的是形参名。
    const std::string who = dstLabel.empty() ? dst : dstLabel;
    const StBasicType db = dstType.Basic();
    // 字符串赋值：形态互斥，跨形态必须走 TO_STRING / STRING_TO_x；容量在赋值点
    // 由 Op 的 aux 施加（IEC 允许超长静默截断，因此不报错）
    const TypeInfo srcTy = TypeOfExpr(e);
    if (dstType.IsString() || srcTy.IsString()) {
        if (!dstType.IsString())
            Fail(e.pos, "字符串表达式不能赋给'" + who + "'（非字符串目标，"
                        "需要 STRING_TO_x 转换）");
        if (!srcTy.IsString())
            Fail(e.pos, "不能把非字符串表达式赋给字符串'" + who +
                            "'（需要 TO_STRING 转换）");
        // 宽窄形态互斥，字面量也一样（matiec 的 single_byte_string_spec 与
        // double_byte_string_spec 是两个产生式，CODESYS 同样拒绝混用）：隐式跨形态
        // 会让值悄悄变形（"中文" 的 6 个字节被当成 6 个字符放进 WSTRING[6]）。
        if (dstType.IsWide() != srcTy.IsWide())
            Fail(e.pos, "'" + who + "' 是 " + (dstType.IsWide() ? "WSTRING/WCHAR"
                                                                : "STRING/CHAR") +
                            "，不能直接接受 " +
                            (srcTy.IsWide() ? "WSTRING/WCHAR" : "STRING/CHAR") +
                            " 表达式（两种形态分别按码点/按字节计数，请用 " +
                            (srcTy.IsWide() ? "WSTRING_TO_STRING"
                                             : "STRING_TO_WSTRING") + " 显式转码）");
        const long long cap = dstType.StrAux();
        if (e.kind == StExprKind::Literal && e.IsStrLit()) {
            Emit(kStrLit, dst, "", "", e.literal, cap);
            return;
        }
        Emit(kStrAssign, dst, EmitStringExpr(e), "", IrValue(), cap);
        return;
    }
    const bool dstReal = db == StBasicType::Real || db == StBasicType::Lreal;
    if (dstReal) {
        double dl = 0;
        if (ConstRealLiteral(e, &dl)) {
            CheckRealInRange(dstType, dl, e.pos, "变量 '" + who + "'");
            Emit(kFVarToLit, dst, "", "", IrValue::FromReal(dl));
            return;
        }
        // 整型右值 → REAL 目标：IEC 允许隐式加宽
        Emit(kFVarToVar, dst, EmitRealOperand(e));
        return;
    }
    // 实型右值 → 非实型目标：必须显式转换，否则就是静默向零截断
    if (ExprIsReal(e))
        Fail(e.pos, "REAL 表达式不能直接赋给整型/位串目标（需要显式 REAL_TO_INT 一类转换）");
    CheckImplicitIntConversion(dstType, srcTy, e.pos, who);
    long long lit = 0;
    if (ConstLiteral(e, &lit)) {
        CheckConstInRange(dstType, lit, e.pos, "变量 '" + who + "'", e.bitString);
        Emit(kVarToLit, dst, "", "", lit);
        return;
    }
    if (e.kind == StExprKind::Var && e.suffix.empty() &&
        e.name.find('#') == std::string::npos &&
        canonNames_.count(ToLowerCopy(e.name)) > 0) {
        std::string canon;
        const TypeInfo t = VarType(e.name, e.pos, &canon);
        if (t.k == TypeInfo::K::Struct)
            Fail(e.pos, "结构体 '" + e.name +
                            "' 不能整体参与表达式运算（请访问具体成员或整体赋值）");
        if (t.IsFbInstance()) Fail(e.pos, FbInstanceUseMsg(canon, t.name));
        EmitSubrangeTrap(dstType, canon, who);
        Emit(kVarToVar, dst, canon);
        return;
    }
    // 其余（裸枚举值、含后缀链的元素访问等）交 EmitExpr
    std::string v = EmitExpr(e);
    EmitSubrangeTrap(dstType, v, who);
    Emit(kVarToVar, dst, v);
}

// 子界变量的运行期守卫：常量赋值在编译期就查住了（CheckConstInRange），变量/表达式
// 带来的值只有跑起来才知道。放在存储**之前**：越界时解释器告警并停止本段，坏值
// 不会落进变量，下一周期也就不会拿着被篡改的数继续算。
void StCodegen::EmitSubrangeTrap(const TypeInfo& dstType, const std::string& valueName,
                                 const std::string& dstName) {
    if (!dstType.hasSub) return;
    Emit(kTrapRange, valueName, dstName, "", IrValue(dstType.subLo), dstType.subHi);
}

// ---- 语句 ----

// VAR_INPUT 的边沿限定符（R_EDGE/F_EDGE）过滤：必须发生在**体首**，因为写入方是
// 调用期的实参注入（StLink 的 pre 拷贝），体内根本没有一条赋值语句可挂。
// 每个边沿形参配一个内部状态槽 "<名>$edge"，保存上一次的**原始**输入值：
//   R_EDGE: cur := clk; clk := clk AND NOT prev; prev := cur
//   F_EDGE: cur := clk; clk := NOT clk AND prev; prev := cur
// 首次执行时 prev 自动建 0（= 上次为低），所以"下载后输入已经是高电平"会被算作
// 一次上升沿 —— 与常见 PLC 行为一致（不清零就不可能检测到已经存在的电平跳变）。
void StCodegen::EmitEdgeFilter() {
    if (edgeVars_.empty()) return;
    curLine_ = -1;
    for (const auto& [nm, kind] : edgeVars_) {
        const std::string prev = nm + "$edge";
        const std::string cur = NewTemp();
        Emit(kVarToVar, cur, nm);            // 本次原始输入值先存一份
        const std::string inv = NewTemp();
        if (kind == 1) {
            Emit(kNot, inv, prev);           // 上次为低才可能上升
            Emit(kAnd, nm, nm, inv);
        } else {
            Emit(kNot, inv, nm);             // 本次为低才可能下降
            Emit(kAnd, nm, inv, prev);
        }
        Emit(kVarToVar, prev, cur);          // 状态推进到本次的原始值
    }
}

void StCodegen::Run(const StProgram& prog, std::vector<IrOp>& out, RunResult& result) {
    out_ = &out;
    curLine_ = -1;
    lines_.clear();
    returnFixups_.clear();
    continueFixups_.clear();
    // 与标准"运算符函数"同名的 POU 必须点名报错：调用点会把 ADD(x, y) 这类写法
    // 折成运算符，用户改自己那个同名 FUNCTION 的源码不会生效（matiec 里这些名字
    // 也是保留的标准函数名）
    if (StIsOpFuncName(prog.name))
        Fail(prog.namePos, "POU 名 '" + prog.name +
                               "' 与 IEC 标准运算符函数同名（ADD/SUB/…/MOVE），"
                               "调用会按运算符解析，请改名");
    for (const auto& d : prog.decls) {
        auto dup = canonNames_.find(ToLowerCopy(d.name));
        if (dup != canonNames_.end())
            Fail(d.pos, "重复声明变量 '" + d.name + "'（与 '" + dup->second +
                            "' 冲突，标识符不区分大小写）");
        TypeInfo t;
        const StPouSignature* fb = nullptr;
        if ((types_ != nullptr && types_->HasType(d.type)) || StIsBasicType(d.type)) {
            t = ResolveType(d.type, d.pos);
        } else if ((fb = FindCallee(d.type)) != nullptr &&
                   fb->kind == StPouKind::FunctionBlock) {
            // FB 实例声明：类型名指向已编译的 FUNCTION_BLOCK，而不是 TYPE 声明的
            // 数据类型。实例状态由调用在装载期按 "<实例名>_<成员>" 前缀铺开，因此
            // 这里只登记类型身份（实例名既是调用语句的被调者，也是展开前缀）。
            if (d.isPointer || !d.dims.empty())
                Fail(d.pos, "FB 实例 '" + d.name + "' 不能声明为指针/数组");
            if (d.hasInit)
                Fail(d.pos, "FB 实例 '" + d.name + "' 不能有初值（状态由每次调用维护）");
            t.k = TypeInfo::K::FbInstance;
            t.name = fb->name;
        } else {
            t = ResolveType(d.type, d.pos);   // 未知类型：在这里报精确原因
        }
        if (d.strLen != 0 && !t.IsString())
            // 声明处已保证 [n] 只写在 STRING 之后，别名指向 STRING[n] 时容量也会
            // 随 ExpandAlias 带过来（TYPE MyName : STRING[4] 是支持的写法），因此
            // 还能走到这里的基本只剩"指针目标带容量"这一类
            Fail(d.pos, "'" + d.type + "' 不是字符串类型，不能带 [n] 容量");
        if (d.strLen != 0 && t.IsString()) t.strCap = d.strLen;
        if (d.dir == StVarDecl::Dir::InOut && !d.dims.empty()) {
            // VAR_IN_OUT 目前仅支持标量（调用期整变量拷入/拷出）
            Fail(d.pos, "VAR_IN_OUT 仅支持标量类型（不支持数组）");
        }
        if (d.isPointer || d.isReference) {
            // POINTER TO T / REFERENCE TO T：T 必须是本版本可解析的类型；两者本身
            // 都按整数槽承载（值为"槽编号 + 1"，0 = NULL/未绑定）。区别在使用侧：
            // 引用隐式解引用（见 EmitExpr/EmitAssign 的 IsReference 分支）。
            if (!d.dims.empty())
                Fail(d.pos, "不支持指向数组的指针（POINTER TO ARRAY...）");
            if (d.isReference && (d.hasInit || !d.enumInit.empty()))
                // IEC 61131-3：引用变量不得在声明处初始化，绑定只能由 REF= 完成。
                // 若放行，:= 会把右值当"地址数字"写进引用槽，之后每次解引用都读错槽。
                Fail(d.pos, "REFERENCE TO 变量 '" + d.name +
                                "' 不能带初值（请用 'REF=' 绑定目标变量）");
            TypeInfo pt;
            pt.k = TypeInfo::K::Pointer;
            pt.isRef = d.isReference;
            pt.name = ResolveType(d.type, d.pos).name;
            pt.strCap = d.strLen;   // POINTER TO STRING[n]：解引用赋值按此容量截断
            if (pt.name.empty())
                Fail(d.pos, "POINTER TO 的目标类型未知 '" + d.type + "'");
            varTypes_[d.name] = std::move(pt);
        } else if (!d.dims.empty()) {
            TypeInfo arr;
            arr.k = TypeInfo::K::Array;
            arr.name = d.type;   // 元素类型名（ResolveType 降维时再解析）
            arr.dims = d.dims;
            arr.strCap = d.strLen;   // 元素为 STRING[n] 时的容量
            varTypes_[d.name] = std::move(arr);
        } else if (t.k == TypeInfo::K::Struct && d.dir != StVarDecl::Dir::Internal &&
                   d.dir != StVarDecl::Dir::Stat) {
            // 结构体不能作 FB 形参方向变量（接口为标量）；VAR_STAT 是实例内部状态，
            // 与 VAR 同性质，允许结构体
            Fail(d.pos, "VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT 不支持结构体类型 '" +
                            d.type + "'");
        } else {
            varTypes_[d.name] = std::move(t);
        }
        canonNames_.emplace(ToLowerCopy(d.name), d.name);
        if (d.hasSub) {   // 声明处的 INT(0..100)：赋到类型上供常量检查使用
            varTypes_[d.name].hasSub = true;
            varTypes_[d.name].subLo = d.subLo;
            varTypes_[d.name].subHi = d.subHi;
        }
        // AT 直接变量：把地址串也注册进 canonNames_，于是 %MW8000 与 push_b
        // 归一到同一个规范名/同一个存储槽——读写两侧无需任何特判。
        // 同一地址被第二个变量再次占用时报错（matiec 把重叠交给 target 判定，
        // 我们只有"同名同槽"这一种落地方式，静默指向先声明者会是更难查的 bug）。
        if (!d.addr.empty()) {
            if (d.incompleteAddr) {
                // 未完成定位（%I* / %QW*）：区已定、偏移留给配置补，所以这里没有
                // 具体格子可以别名过去 —— 变量就是它自己的普通槽。只登记，交给宿主
                // （编辑器的映像 I/O / 运行前的组态检查）决定补到哪一格。
                // 宽度字母写了就必须与声明同宽：%IX* 配 WORD 是"声明说 A、地址说 B"。
                if (const StBasicTypeInfo* w = IncompleteWidth(d.addr)) {
                    const StBasicTypeInfo* dt = StFindBasic(varTypes_[d.name].Basic());
                    if (dt != nullptr && !dt->isString && dt->bits != w->bits)
                        Fail(d.pos, "变量 '" + d.name + "' 声明为 " + dt->name + "（" +
                                        std::to_string(dt->bits) + " 位），未完成定位 " +
                                        d.addr + " 的宽度字母是 " +
                                        std::to_string(w->bits) + " 位");
                }
                incompleteLocs_.emplace_back(d.name, d.addr);
            } else {
                const std::string addr = NormalizeDirectAddr(d.addr);
                auto dupAddr = canonNames_.find(ToLowerCopy(addr));
                if (dupAddr != canonNames_.end() && dupAddr->second != d.name)
                    Fail(d.pos, "AT 地址 '" + addr + "' 已被变量 '" +
                                    dupAddr->second + "' 占用");
                // 地址的宽度字母与声明类型必须同宽（matiec 按 direct_variable 的
                // size_prefix 校验数据宽度）：INT 配 %MW 合法（同为 16 位），
                // BOOL 配 %MW、DINT 配 %MX 都是"声明说 A、地址说 B"的自相矛盾。
                if (const StBasicTypeInfo* w = DirectWidth(addr)) {
                    // 注意取 varTypes_[d.name]：上面的 t 已被 std::move 走，再读 t 是
                    // 空壳（Basic() 恒为 Unknown，校验会被静默跳过）
                    const StBasicTypeInfo* dt = StFindBasic(varTypes_[d.name].Basic());
                    if (dt != nullptr && !dt->isString && dt->bits != w->bits)
                        Fail(d.pos, "变量 '" + d.name + "' 声明为 " + dt->name + "（" +
                                        std::to_string(dt->bits) + " 位），地址 " + addr +
                                        " 的宽度是 " + std::to_string(w->bits) + " 位");
                }
                canonNames_.emplace(ToLowerCopy(addr), d.name);
                addrOf_.emplace(d.name, addr);
            }
        }
        if (d.constant) constants_.insert(d.name);
        if (d.retain) retains_.insert(d.name);
        if (d.edge != 0) edgeVars_.emplace_back(d.name, d.edge);
        // VAR_TEMP 是调用期的局部工作区，不进 POU 接口；VAR_EXTERNAL 是对同名
        // 全局变量的引用（解释器变量表跨段共享一张，因此引用天然成立）；
        // VAR_GLOBAL 只登记声明。三者都不算形参。
        if (d.dir == StVarDecl::Dir::Temp) result.temps.push_back(d.name);
        result.declaredVars.push_back(d.name);
        // VAR_GLOBAL / VAR_EXTERNAL 是**共享**作用域的名字：实例化（把局部变量换成
        // "实例名.变量" 的槽）时绝不能跟着改，否则两个实例各拿一份全局、全局就不再是全局。
        if (d.dir == StVarDecl::Dir::Global || d.dir == StVarDecl::Dir::External)
            result.sharedVars.push_back(d.name);
        // varDecls 是**形参域**（FUNCTION 调用必须逐个绑定、StLink 按它分类 pre/post），
        // 所以 VAR_TEMP/VAR_GLOBAL/VAR_EXTERNAL 必须排除在外，否则：
        //   · 带 VAR_TEMP 的 FUNCTION 会要求调用方绑定那个临时量（元数对不上直接不可调用）；
        //   · StLink 会把实参 pre-拷贝进本该每次调用重来的临时槽，跨调用串值。
        // matiec 同口径：FUNCTION 的形参来自 VAR_INPUT/VAR（fb 形参域），temp 归
        // 调用帧，global/external 归资源作用域。
        if (d.dir != StVarDecl::Dir::Temp && d.dir != StVarDecl::Dir::Global &&
            d.dir != StVarDecl::Dir::External && d.dir != StVarDecl::Dir::Stat)
            result.varDecls.push_back(ParamInfoOf(d, varTypes_[d.name]));
        switch (d.dir) {
        case StVarDecl::Dir::In:
            result.inputs.push_back(d.name);
            result.inputDecls.push_back(ParamInfoOf(d, varTypes_[d.name]));
            break;
        case StVarDecl::Dir::Out:
            result.outputs.push_back(d.name);
            result.outputDecls.push_back(ParamInfoOf(d, varTypes_[d.name]));
            break;
        case StVarDecl::Dir::InOut:
            result.inOuts.push_back(d.name);
            result.inOutDecls.push_back(ParamInfoOf(d, varTypes_[d.name]));
            break;
        case StVarDecl::Dir::Internal:
        case StVarDecl::Dir::Temp:
        case StVarDecl::Dir::Global:
        case StVarDecl::Dir::External:
        case StVarDecl::Dir::Stat:
            break;
        }
        if (d.dir == StVarDecl::Dir::InOut && d.hasInit)
            Fail(d.pos, "VAR_IN_OUT 形参 '" + d.name +
                            "' 不允许初值（由调用方绑定实际变量）");
    }
    for (const auto& n : retains_) result.retains.push_back(n);
    for (const auto& n : constants_) result.constants.push_back(n);
    for (const auto& kv : addrOf_) result.addrOf.push_back(kv);
    result.incompleteLocs = incompleteLocs_;
    if (kind_ == StPouKind::Function) {
        // FUNCTION 语义：函数名即返回值变量（体内 `函数名 := 表达式` 赋返回值）
        if (canonNames_.count(ToLowerCopy(prog.name)))
            Fail(prog.namePos, "FUNCTION 返回值名 '" + prog.name + "' 与变量声明冲突");
        canonNames_.emplace(ToLowerCopy(prog.name), prog.name);
        varTypes_[prog.name] = TypeInfo{};
        // 返回值的类型身份：基本类型全都给（不只是字符串）。否则函数体内
        // `F := A / 2.0` 会被当成"REAL 赋给整型"而拒绝 —— REAL 返回值的
        // FUNCTION 根本写不出来。命名类型返回值保持未标注（属于本 POU 的类型表）。
        if (StIsBasicType(returnType_)) {
            TypeInfo rt = ResolveType(returnType_, prog.namePos);
            rt.strCap = prog.returnStrLen;
            varTypes_[prog.name] = std::move(rt);
        }
        result.retVar = prog.name;
        result.retType = returnType_;
    }
    EmitInits(prog.decls);
    EmitEdgeFilter();
    for (const auto& s : prog.body) EmitStmt(*s);
    // RETURN 跳转目标：POU 体末尾（RETURN 语义 = 终止本 POU 本轮执行，
    // FUNCTION 返回值为最后一次赋值，符合 IEC）
    const long long bodyEnd = Here();
    for (size_t at : returnFixups_) Fixup(at, bodyEnd);
    result.opLines = std::move(lines_);
    out_ = nullptr;
}

void StCodegen::EmitStmt(const StStmt& s) {
    curLine_ = s.pos.line;  // 本语句产生的 Op 归属该语句源码行（断点定位）
    switch (s.kind) {
    case StStmt::Kind::Empty: break;
    case StStmt::Kind::Assign: EmitAssign(s); break;
    case StStmt::Kind::RefAssign: EmitRefAssign(s); break;
    case StStmt::Kind::Call: EmitCallStmt(s); break;
    case StStmt::Kind::If: EmitIfBranches(s.ifBranches, 0, s.elseBody); break;
    case StStmt::Kind::Case: EmitCase(s); break;
    case StStmt::Kind::For: EmitFor(s); break;
    case StStmt::Kind::While: EmitWhile(s); break;
    case StStmt::Kind::Repeat: EmitRepeat(s); break;
    case StStmt::Kind::Exit: {
        // 跳出最内层循环（出口位置在循环体发射完后回填）
        if (exitFixups_.empty())
            Fail(s.pos, "EXIT 只能在 FOR/WHILE/REPEAT 循环内使用");
        exitFixups_.back().push_back(static_cast<size_t>(Emit(kJmp)));
        break;
    }
    case StStmt::Kind::Continue: {
        // 结束本次迭代：跳到下一轮的起点（FOR = 步进，WHILE/REPEAT = 条件判断）。
        // 目标在循环体的后面，因此与 EXIT 一样先记下位置、循环发射完再回填。
        if (continueFixups_.empty())
            Fail(s.pos, "CONTINUE 只能在 FOR/WHILE/REPEAT 循环内使用");
        continueFixups_.back().push_back(static_cast<size_t>(Emit(kJmp)));
        break;
    }
    case StStmt::Kind::Return:
        // 跳到 POU 体末尾（目标在 Run 主体发射完后统一回填）；
        // StLink 展开时会随体内 JMP 一起平移（literal += bodyBase）
        returnFixups_.push_back(static_cast<size_t>(Emit(kJmp)));
        break;
    }
}

// 调用语句（阶段 1 第 1 项的第二片）：FB 实例调用与 FUNCTION 语句调用。
// 被调者解析与 matiec 的 fb_invocation 同口径：先按名找 FB 实例变量，其实例声明
// 的类型名就是 FB 类型；找不到实例名再按 POU 名当 FUNCTION 调用。产出的 kStCall
// 与梯形图 ST_CALL 元件完全同形，交给同一个 StLink 展开器在装载期内联。
void StCodegen::EmitCallStmt(const StStmt& s) {
    const StPouSignature* sig = nullptr;
    std::string inst;   // FB 实例前缀（= 实例变量名）；FUNCTION 留空 → 链接器给序号
    auto vit = canonNames_.find(ToLowerCopy(s.callee));
    if (vit != canonNames_.end()) {
        const TypeInfo& vt = varTypes_[vit->second];
        if (!vt.IsFbInstance())
            Fail(s.pos, "'" + vit->second + "' 是变量（" + vt.name +
                            "），不是 FB 实例，不能被调用");
        inst = vit->second;
        sig = FindCallee(vt.name);
        if (sig == nullptr)
            FailUnresolved(s.pos, "FB 实例 '" + inst + "' 的类型 '" + vt.name +
                                      "' 不在可调用 POU 表里（被调 FB 必须先编译成功）",
                           vt.name);
    } else {
        sig = FindCallee(s.callee);
        if (sig == nullptr)
            FailUnresolved(s.pos, "未声明的 POU 或 FB 实例 '" + s.callee +
                                      "'（FB 调用要先声明同名实例，如 " + s.callee +
                                      " : TON;）",
                           s.callee);
    }
    const bool isFb = sig->kind == StPouKind::FunctionBlock;

    auto findParam = [](const std::vector<StParamInfo>& v, const std::string& nm)
        -> const StParamInfo* {
        for (const auto& p : v)
            if (IEquals(p.name, nm.c_str())) return &p;
        return nullptr;
    };

    std::vector<std::pair<std::string, std::string>> pairs;   // 形参 -> 实参槽名
    // "=>" 的输出：展开器把输出形参拷进临时槽，调用结束后再搬回目标。走临时槽
    // 而不是把目标名直接交给展开器，一是让字符串槽也走 OP_STR_* 拷贝（展开器只
    // 合成整数拷贝），二是目标可以是成员/常量下标元素而不只是裸变量名。
    struct PendingOut {
        const StExpr* dst;
        std::string tmp;
        TypeInfo ty;
        StPos pos;
    };
    std::vector<PendingOut> pending;
    size_t positional = 0;   // 位置实参游标（FB 按 inputs、FUNCTION 按 varDecls 顺序）

    for (const StCallArg& a : s.callArgs) {
        const std::vector<StParamInfo>& formals = isFb ? sig->inputs : sig->varDecls;
        const StParamInfo* param = nullptr;
        if (a.formal.empty()) {
            // 位置实参只对 FUNCTION 有意义（形参域 = 全部 VAR 声明，顺序唯一）。
            // FB 的 VAR_INPUT/VAR_OUTPUT 是两个列表，位置实参指向哪个形参并不唯一，
            // CODESYS/matiec 的工程约定也是 FB 调用一律命名 —— 直接报出来，
            // 免得"看着像按顺序传进去了"却绑到了另一个形参。
            if (isFb)
                Fail(a.pos, "FB 调用的实参必须命名：输入用 IN := x，输出用 Q => y");
            // EN/ENO 是隐式接口成员，不占位置（与 OrderCallArgs 的位置分支同口径）
            while (positional < formals.size() && IsImplicitEnEno(formals[positional].name))
                ++positional;
            if (positional >= formals.size())
                Fail(a.pos, sig->name + " 只有 " +
                                std::to_string(ExplicitFormalCount(formals)) + " 个" +
                                (isFb ? std::string("输入形参") : std::string("形参")) +
                                "，位置实参给多了（EN/ENO 不占位置，需要请用 EN := …）");
            param = &formals[positional++];
        } else {
            param = findParam(formals, a.formal);
            if (param == nullptr) param = findParam(sig->outputs, a.formal);
            if (param == nullptr) param = findParam(sig->inOuts, a.formal);
            if (param == nullptr)
                Fail(a.pos, "被调 POU '" + sig->name + "' 没有形参 '" + a.formal +
                                "'（名字不区分大小写）");
        }
        const std::string formal = param->name;   // 规范化为声明处拼写
        const bool isOut = findParam(sig->outputs, formal) != nullptr;
        const bool isInOut = findParam(sig->inOuts, formal) != nullptr;
        if (a.isOutput && !isOut && !isInOut)
            Fail(a.pos, "形参 '" + formal + "' 不是输出形参，不能用 '=>' 绑定");
        if (!a.isOutput && isOut)
            Fail(a.pos, "形参 '" + formal + "' 是输出形参，只能用 '=>' 绑到变量读出");
        if (a.isOutput && isInOut)
            Fail(a.pos, "VAR_IN_OUT 形参 '" + formal +
                            "' 是双向引用，不能用 '=>' 绑定（输出方向会注入一个"
                            "没人写过的空临时量，输入方向读到 0）；请用 ':=' 绑定");

        if (a.isOutput) {
            const std::string tmp = NewTemp();
            pending.push_back({a.value.get(), tmp, FormalType(*param), a.pos});
            pairs.push_back({formal, tmp});
            continue;
        }
        if (isInOut) {
            // VAR_IN_OUT 双向：展开器按名拷入 + 拷回，实参必须是简单变量
            if (a.value->kind != StExprKind::Var || !a.value->suffix.empty())
                Fail(a.pos, "VAR_IN_OUT 形参 '" + formal + "' 的实参必须是变量");
            const AccessPath ap = ResolveAccess(*a.value, 0);
            const TypeInfo ft = FormalType(*param);
            // 按引用传递两侧是**同一个存储单元**，没有"转换"的余地：类型不一致就是
            // 两边按不同形态读写同一槽，静默互相写坏。IEC 要求 VAR_IN_OUT 两侧同型。
            // （两侧类型身份都明确才判，命名类型仍放行。）
            if (ft.HasBasic() && ap.type.HasBasic() && ft.Basic() != ap.type.Basic())
                Fail(a.pos, "VAR_IN_OUT 形参 '" + formal + "' 是 '" + ft.name +
                                "'，实参 '" + ap.flat + "' 是 '" + ap.type.name +
                                "'（按引用传递要求两侧同型）");
            if (ft.IsString() && ap.type.IsString() && ft.StrCap() != ap.type.StrCap())
                Fail(a.pos, "VAR_IN_OUT 形参 '" + formal + "' 是 STRING[" +
                                std::to_string(ft.StrCap()) + "]，实参 '" + ap.flat +
                                "' 是 STRING[" + std::to_string(ap.type.StrCap()) +
                                "]（容量不同，一侧会越过另一侧的声明容量写同一槽）");
            // 入口值必须落在形参子界内（体内侧的赋值由被调方自己的陷阱覆盖）
            if (ft.hasSub) EmitSubrangeTrap(ft, ap.flat, formal);
            pairs.push_back({formal, ap.flat});
            continue;
        }
        const std::string tmp = NewTemp();
        EmitCopy(tmp, *a.value, FormalType(*param), formal);
        pairs.push_back({formal, tmp});
    }

    // FUNCTION 的**显式**形参必须全部绑定：IEC 无默认值，漏绑会读到上一次调用的
    // 残留值。EN/ENO 例外（隐式接口，缺省由装载期注入 EN := TRUE）
    if (!isFb && pairs.size() != ExplicitFormalCount(sig->varDecls)) {
        std::string want;
        for (const auto& p : sig->varDecls)
            if (!IsImplicitEnEno(p.name)) want += (want.empty() ? "" : ", ") + p.name;
        Fail(s.pos, sig->name + " 需要绑定全部 " +
                        std::to_string(ExplicitFormalCount(sig->varDecls)) +
                        " 个形参（" + (want.empty() ? std::string("无参") : want) +
                        "），已绑定 " + std::to_string(pairs.size()) +
                        " 个（EN/ENO 不在此列）");
    }

    EmitStCallOp(s.pos, sig->name, inst, pairs);

    for (const PendingOut& o : pending) {
        if (o.dst->kind != StExprKind::Var)
            Fail(o.pos, "'=>' 的右侧必须是变量");
        const AccessPath ap = ResolveAccess(*o.dst, o.dst->suffix.size());
        if (ap.hasVarIdx || ap.hasBit)
            Fail(o.pos, "'=>' 的目标必须是简单变量/常量下标元素"
                        "（不支持变量下标与位访问）");
        // 目标类型 = 引用时换成被指类型（写穿由 OP_DEREF_STORE 整槽拷贝，kind 跟着
        // 被指变量走）；槽形态决定拷贝算子：字符串槽必须走 OP_STR_*，否则被当整数写
        TypeInfo tgt = ap.type;
        if (tgt.IsReference()) {
            tgt = ResolveType(tgt.name, o.pos);
            tgt.strCap = ap.type.strCap;   // 引用声明带 STRING[n] 时以其容量为准
        }
        // 形参与目标的类型守卫：IEC 的 '=' 语义在此，隐式加宽可以，跨形态不行。
        // 缺这一条时 "fb(Q => intVar)"（Q 是 STRING）会编过并写出静默 0。
        if (o.ty.HasBasic() && tgt.HasBasic()) {
            if (o.ty.IsString() != tgt.IsString())
                Fail(o.pos, "'=>' 目标类型不符：形参是 '" + o.ty.name + "'，目标 '" +
                                ap.flat + "' 是 '" + tgt.name +
                                "'（字符串槽与数值槽不能互拷，请显式转换）");
            const bool sR = o.ty.Basic() == StBasicType::Real ||
                            o.ty.Basic() == StBasicType::Lreal;
            const bool dR = tgt.Basic() == StBasicType::Real ||
                            tgt.Basic() == StBasicType::Lreal;
            if (sR != dR)
                Fail(o.pos, "'=>' 目标类型不符：形参是 '" + o.ty.name + "'，目标 '" +
                                ap.flat + "' 是 '" + tgt.name +
                                "'（需要显式 REAL_TO_INT / INT_TO_REAL 转换）");
        }
        if (ap.type.IsReference()) {
            Emit(kDerefStore, ap.flat, o.tmp);
            continue;
        }
        const StBasicType b = tgt.Basic();
        const int copyOp = tgt.IsString()
                               ? kStrAssign
                               : (b == StBasicType::Real || b == StBasicType::Lreal)
                                     ? kFVarToVar
                                     : kVarToVar;
        Emit(copyOp, ap.flat, o.tmp, "", IrValue(),
             tgt.IsString() ? tgt.StrAux() : 0);
    }
}

void StCodegen::EmitAssign(const StStmt& s) {
    if (s.target->kind != StExprKind::Var)
        Fail(s.pos, "内部错误：赋值目标必须是变量");
    if (!s.target->suffix.empty() &&
        s.target->suffix.back().kind == StSuffix::Kind::Deref) {
        // p^ := v —— 先按被指向类型做检查/转换写入一个临时槽，再整槽写回
        TypeInfo pointee;
        const std::string ptr = PointerSlotOf(*s.target, s.pos, &pointee);
        TypeInfo pt = ResolveType(pointee.name, s.pos);
        pt.strCap = pointee.strCap;   // POINTER TO STRING[n]：按声明容量截断
        if (pt.k == TypeInfo::K::Struct)
            Fail(s.pos, "结构体指针的整体赋值（p^ := st）尚未支持，请逐成员经临时变量");
        const std::string v = NewTemp();
        EmitCopy(v, *s.value, pt);
        Emit(kDerefStore, ptr, v);
        return;
    }
    // 目标访问链校验 + 下标求值（先于右值，保证间接序列紧邻存储 Op）
    AccessPath ap = ResolveAccess(*s.target);
    if (!ap.base.empty() && constants_.count(ap.base))
        Fail(s.pos, "不能对 CONSTANT 变量 '" + ap.base + "' 赋值");
    // 循环体内给 FOR 控制变量赋值会打乱步进/终止条件（matiec 直接报
    // "Assignment to FOR control variable is not allowed"），这里同样拦下。
    if (s.target->suffix.empty() && !ap.base.empty() &&
        std::find(forCtrlVars_.begin(), forCtrlVars_.end(), ToLowerCopy(ap.base)) !=
            forCtrlVars_.end())
        Fail(s.pos, "不能在 FOR 循环体内给控制变量 '" + ap.base +
                        "' 赋值（请改用局部变量做循环内的累计）");
    if (ap.hasBit) {
        if (ap.hasVarIdx)
            Fail(s.pos, "位写入不支持含变量下标的宿主（请用常量下标）");
        // w.3 := v —— v 非零置位、为零清位（IR 的 SET/CLEAR_VARIABLE_BIT 成对）
        const std::string v = EmitExpr(*s.value);
        Emit(kIfBitSet, v);
        Emit(kSetVarBit, ap.flat, "", "", ap.bit);
        Emit(kElse);
        Emit(kClrVarBit, ap.flat, "", "", ap.bit);
        Emit(kEndIf);
        return;
    }
    if (ap.type.IsReference()) {
        // r := v —— 写穿到被指变量（绑定是另一条语句：r REF= x）
        if (ap.hasVarIdx)
            Fail(s.pos, "引用的写穿不支持含变量下标的宿主（请用常量下标）");
        TypeInfo rt = ResolveType(ap.type.name, s.pos);
        rt.strCap = ap.type.strCap;
        if (rt.k == TypeInfo::K::Struct)
            Fail(s.pos, "结构体引用的整体赋值（r := st）尚未支持，请逐成员经临时变量");
        const std::string v = NewTemp();
        EmitCopy(v, *s.value, rt);
        Emit(kDerefStore, ap.flat, v);
        return;
    }
    if (ap.type.k == TypeInfo::K::Enum)
        CheckEnumAssign(ap.type, *s.value, s.pos);
    if (ap.type.k == TypeInfo::K::Struct) {
        // 结构体整体赋值：右值必须为同类型结构体的常量访问链
        if (s.value == nullptr || s.value->kind != StExprKind::Var)
            Fail(s.pos, "结构体整体赋值的右值必须是同类型结构体变量");
        AccessPath src = ResolveAccess(*s.value);
        if (src.hasVarIdx || ap.hasVarIdx)
            Fail(s.pos, "结构体整体赋值暂不支持含变量下标的访问链（请逐成员赋值）");
        if (src.type.k != TypeInfo::K::Struct)
            Fail(s.pos, "结构体整体赋值类型不匹配：右值不是结构体");
        if (!IEquals(src.type.name, ap.type.name.c_str()))
            Fail(s.pos, "结构体类型不匹配：'" + ap.type.name + "' 与 '" +
                            src.type.name + "' 不能相互赋值");
        EmitStructCopy(ap.flat, ap.type, src.flat, s.pos);
        return;
    }
    if (!ap.hasVarIdx) {
        EmitCopy(ap.flat, *s.value, ap.type);
        return;
    }
    // 间接存储：先求值右值到临时（右值可含其他元素访问），再拼名字存储
    const StBasicType eb = ap.type.Basic();
    const bool elemStr = ap.type.IsString();
    const bool elemReal = eb == StBasicType::Real || eb == StBasicType::Lreal;
    if (!elemReal && !elemStr && ExprIsReal(*s.value))
        Fail(s.pos, "REAL 表达式不能存入整型/位串数组元素（需要显式转换）");
    std::string v = elemStr ? EmitStringExpr(*s.value)
                            : elemReal ? EmitRealOperand(*s.value)
                                       : EmitExpr(*s.value);
    if (elemStr) {
        // OP_ELEM_STORE 只整槽拷贝、没有容量位，因此先在临时上按元素容量截断
        const std::string t = NewTemp();
        Emit(kStrAssign, t, v, "", IrValue(), ap.type.StrAux());
        v = t;
    }
    EmitElemSeq(ap);
    Emit(kElemStore, v);
}

// r REF= x —— 引用绑定。右值必须是一个可取地址的变量，且被指类型一致
//（两端都拿得到基本类型身份时才比，命名类型跨 POU 解析不了，不猜也不误报）。
void StCodegen::EmitRefAssign(const StStmt& s) {
    if (s.target->kind != StExprKind::Var)
        Fail(s.pos, "内部错误：REF= 的目标必须是变量");
    AccessPath ap = ResolveAccess(*s.target);
    if (ap.hasVarIdx)
        Fail(s.pos, "引用绑定的目标不能含变量下标（请用常量下标或简单变量）");
    if (!ap.type.IsReference())
        Fail(s.pos, "REF= 只能绑定 REFERENCE TO 变量，'" + ap.flat + "' 不是引用");
    if (s.value->kind != StExprKind::Var)
        Fail(s.pos, "REF= 的右侧必须是被绑定的变量（不是表达式）");
    AccessPath src = ResolveAccess(*s.value);
    if (src.hasVarIdx)
        Fail(s.pos, "被绑定的变量不能含变量下标（请先取常量下标元素再绑）");
    if (src.type.IsReference())
        Fail(s.pos, "不能把引用绑定到另一个引用（'" + src.flat + "' 本身就是引用，"
                    "隐式解引用后拿不到它的目标地址）");
    // 被绑定的必须是标量槽：数组整体/结构体/FB 实例在扁平 IR 里不是一个可解引用的
    // 单元（引用本身也只声明成标量目标），绑上去会得到"编译通过、运行读错槽"。
    if (src.type.k == TypeInfo::K::Array)
        Fail(s.pos, "不能把引用绑定到数组整体 '" + src.flat +
                        "'（请绑定常量下标元素，如 " + src.flat + "[1]）");
    if (src.type.k == TypeInfo::K::Struct)
        Fail(s.pos, "不能把引用绑定到结构体 '" + src.flat +
                        "'（本实现的引用只支持标量类型）");
    if (src.type.IsFbInstance())
        Fail(s.pos, "不能把引用绑定到 FB 实例 '" + src.flat + "'（其状态是带前缀的一组变量）");
    const StBasicType want = StClassifyBasic(ap.type.name);
    const StBasicType got = src.type.Basic();
    if (want != StBasicType::Unknown && got != StBasicType::Unknown && want != got)
        Fail(s.pos, "引用类型不符：'" + ap.flat + "' 指向 " + ap.type.name +
                        "，不能绑定 " + src.type.name + " 类型的 '" + src.flat + "'");
    // 容量：引用写穿的截断长度取自引用类型自己声明的 STRING[n]（写站点看不到被绑
    // 的是谁）。若被绑变量的容量更小，写穿就会越过它的声明容量 —— 那属于"看着
    // 能跑、把别的槽写坏"，所以绑定时就拒。要跨这类绑定，把容量写在引用上：
    // REFERENCE TO STRING[3] 绑 STRING[3]。
    if (ap.type.IsString() && src.type.IsString() &&
        src.type.StrCap() < ap.type.StrCap())
        Fail(s.pos, "引用 '" + ap.flat + "' 可写入 " +
                        std::to_string(ap.type.StrCap()) + " 个字符，而被绑定的 '" +
                        src.flat + "' 只有 " + std::to_string(src.type.StrCap()) +
                        " 的容量（写穿会越过目标容量）；请让引用声明同样的 "
                        "STRING[n]");
    Emit(kPtrOf, ap.flat, src.flat);   // 存"槽编号+1"，0 留给未绑定
}

void StCodegen::EmitBody(const std::vector<StStmtPtr>& body) {
    for (const auto& s : body) EmitStmt(*s);
}

// IF/ELSIF/ELSE：ELSIF 链展开为嵌套 IF 组（解释器按嵌套计数回扫）。
// 条件求值为临时（非零为真），用 INT_IF_BIT_SET 分派。
void StCodegen::EmitIfBranches(const std::vector<StIfBranch>& branches, size_t i,
                               const std::vector<StStmtPtr>& elseBody) {
    curLine_ = branches[i].cond->pos.line;  // ELSIF 条件 Op 归属各分支行
    CheckBoolCondition(*branches[i].cond, i == 0 ? "IF 的条件" : "ELSIF 的条件");
    std::string cond = EmitExpr(*branches[i].cond);
    Emit(kIfBitSet, cond);
    EmitBody(branches[i].body);
    if (i + 1 < branches.size()) {
        Emit(kElse);
        EmitIfBranches(branches, i + 1, elseBody);
    } else if (!elseBody.empty()) {
        Emit(kElse);
        EmitBody(elseBody);
    }
    Emit(kEndIf);
}

// CASE：每个分支值 v 用 “CLEAR bit / IF sel==v / SET bit / END_IF /
// JMP_IF_BIT_SET bit → 分支体” 测试；全部不匹配落入下一分支测试或 ELSE。
// 结构（B_i 为分支体，T_i 为分支 i 的测试序列起点）：
//   T_0: 测试 → JMP B_0 ; JMP T_1
//   B_0: 体 ; JMP END
//   T_1: ...
//   ELSE 体 / END:
void StCodegen::EmitCase(const StStmt& s) {
    // IEC: CASE 选择器必须为整数类或枚举类型
    const TypeInfo selType = TypeOfExpr(*s.selector);
    const StBasicType selBasic = selType.Basic();
    if (selBasic == StBasicType::Real || selBasic == StBasicType::Lreal)
        Fail(s.selector->pos, "CASE 选择器必须是整数或枚举类型（不能为 REAL/LREAL）");
    if (selType.IsString())
        Fail(s.selector->pos, "CASE 选择器必须是整数或枚举类型（不能为字符串）");
    const bool selIsEnum = selType.k == TypeInfo::K::Enum;

    std::string sel = EmitExpr(*s.selector);
    std::string bit = NewTemp();  // 整个 CASE 共用一个匹配位

    std::vector<size_t> nextJumps(s.caseBranches.size());
    std::vector<long long> nextTargets(s.caseBranches.size(), -1);
    std::vector<std::vector<size_t>> branchJumps(s.caseBranches.size());
    std::vector<size_t> bodyJumps(s.caseBranches.size());

    for (size_t i = 0; i < s.caseBranches.size(); ++i) {
        const StCaseBranch& cb = s.caseBranches[i];
        curLine_ = cb.pos.line;  // 分支测试序列归属 CASE 标签行

        if (selIsEnum && !cb.ranges.empty())
            Fail(cb.pos, "枚举选择器的 CASE 标签不能使用子范围（请逐个列出枚举值）");

        for (const StCaseLabel& lb : cb.labels) {
            long long v = 0;
            if (lb.kind == StCaseLabel::Kind::Int) {
                v = lb.value;
            } else if (lb.kind == StCaseLabel::Kind::EnumScoped) {
                const size_t h = lb.text.find('#');
                const std::string owner = lb.text.substr(0, h);
                if (selIsEnum && !IEquals(owner, selType.name.c_str()))
                    Fail(cb.pos, "枚举标签类型 '" + owner + "' 与选择器枚举 '" +
                                     selType.name + "' 不一致");
                v = EnumValue(lb.text, cb.pos);
            } else {  // EnumBare：仅枚举选择器合法，按选择器枚举类型解析
                if (!selIsEnum)
                    Fail(cb.pos, "整数选择器的 CASE 标签须为整数值或限定枚举名"
                                     "（类型#值）");
                v = EnumValue(selType.name + "#" + lb.text, cb.pos);
            }
            std::string tv = NewTemp();
            Emit(kVarToLit, tv, "", "", v);          // tmp := v
            Emit(kClearBit, bit);
            Emit(kIfEqVar, sel, tv);                 // IF sel == tmp
            Emit(kSetBit, bit);
            Emit(kEndIf);
            branchJumps[i].push_back(static_cast<size_t>(Emit(kJmpIfBitSet, bit)));
        }
        for (const StCaseRange& r : cb.ranges) {
            // bit := (lo <= sel AND sel <= hi)：两级嵌套 IF，空真体 + ELSE
            Emit(kClearBit, bit);
            Emit(kIfLesLit, sel, "", "", IrValue(r.lo));  // IF sel < lo（不匹配）
            Emit(kElse);
            std::string th = NewTemp();
            Emit(kVarToLit, th, "", "", r.hi);
            Emit(kIfGrtVar, sel, th);                     // IF sel > hi（不匹配）
            Emit(kElse);
            Emit(kSetBit, bit);
            Emit(kEndIf);
            Emit(kEndIf);
            branchJumps[i].push_back(
                static_cast<size_t>(Emit(kJmpIfBitSet, bit)));
        }

        nextJumps[i] = static_cast<size_t>(Emit(kJmp));  // 无匹配 → 下一分支/ELSE/END
        for (size_t j : branchJumps[i])                  // 命中 → 分支体
            Fixup(j, Here());
        EmitBody(cb.body);
        bodyJumps[i] = static_cast<size_t>(Emit(kJmp));  // 体结束 → END
        nextTargets[i] = Here();                         // T_{i+1}（若存在）
    }

    const long long elsePos = Here();
    if (!s.elseBody.empty()) EmitBody(s.elseBody);
    const long long endPos = Here();

    for (size_t i = 0; i < s.caseBranches.size(); ++i) {
        Fixup(nextJumps[i],
              i + 1 < s.caseBranches.size() ? nextTargets[i] : elsePos);
        Fixup(bodyJumps[i], endPos);
    }
}

void StCodegen::EmitWhile(const StStmt& s) {
    const long long top = Here();
    exitFixups_.push_back({});
    continueFixups_.push_back({});
    CheckBoolCondition(*s.cond, "WHILE 的条件");
    std::string c = EmitExpr(*s.cond);
    const size_t jEnd = static_cast<size_t>(Emit(kJmpIfBitClear, c));  // 假 → 出循环
    EmitBody(s.body);
    const size_t jTop = static_cast<size_t>(Emit(kJmp));
    const long long end = Here();
    Fixup(jEnd, end);
    Fixup(jTop, top);
    for (size_t j : continueFixups_.back()) Fixup(j, top);   // 下一轮 = 条件判断
    for (size_t j : exitFixups_.back()) Fixup(j, end);
    continueFixups_.pop_back();
    exitFixups_.pop_back();
}

void StCodegen::EmitRepeat(const StStmt& s) {
    const long long top = Here();
    exitFixups_.push_back({});
    continueFixups_.push_back({});
    EmitBody(s.body);
    const long long condAt = Here();                         // CONTINUE 的落点
    CheckBoolCondition(*s.cond, "UNTIL 的条件");
    std::string c = EmitExpr(*s.cond);  // UNTIL：真 → 退出
    const size_t jEnd = static_cast<size_t>(Emit(kJmpIfBitSet, c));
    const size_t jTop = static_cast<size_t>(Emit(kJmp));
    const long long end = Here();
    Fixup(jEnd, end);
    Fixup(jTop, top);
    for (size_t j : continueFixups_.back()) Fixup(j, condAt);
    for (size_t j : exitFixups_.back()) Fixup(j, end);
    continueFixups_.pop_back();
    exitFixups_.pop_back();
}

// FOR i := a TO b [BY c]：
//   i := a；lim := b；stp := c（仅求值一次，快照到临时）。
//   top: 条件位（步长>=0: i<=lim；步长<0: i>=lim）→ 假跳出；
//   体；i := i + stp；JMP top。
// 步长为编译期字面量时按符号选择比较方向；否则运行期判符号（sbit）。
// 循环变量必须是标量/枚举（不能是数组/结构体）。
void StCodegen::EmitFor(const StStmt& s) {
    std::string loopCanon;
    const TypeInfo vt = VarType(s.loopVar, s.loopVarPos, &loopCanon);
    if ((vt.k != TypeInfo::K::Scalar && vt.k != TypeInfo::K::Enum) || vt.IsString())
        Fail(s.loopVarPos, "FOR 循环变量 '" + s.loopVar + "' 必须是整数/实数标量类型");
    // IEC：控制变量是 ANY_INT（matiec narrow_candidate_datatypes.cc:1800-1830 要求
    // is_ANY_INT 且 beg/end/by 同型）。REAL/BOOL/位串/时间在这里必须拦下：下面的
    // 比较与步进都是整型 Op，放过去只会静默算出错误结果。
    if (vt.k == TypeInfo::K::Scalar && !StIsIntegerBasic(vt.Basic()))
        Fail(s.loopVarPos, "FOR 循环变量 '" + s.loopVar + "' 必须是整型（IEC 的 "
                           "ANY_INT，不含 REAL/BOOL/位串/时间）");
    EmitCopy(loopCanon, *s.from, vt, loopCanon);

    std::string lim = NewTemp();
    EmitCopy(lim, *s.to);
    if (vt.hasSub) {
        // 子界循环变量：循环条件是 i<=lim（递减步长时 i>=lim），所以**体内**能取到的
        // 峰值就是 lim（最后一次步进只会越界退出、不再执行体）。因此上限必须在界内，
        // 否则循环体会拿着越界计数器继续算。常量上限编译期判死；变量上限在求值后插陷阱。
        long long toLit = 0;
        if (ConstLiteral(*s.to, &toLit)) {
            if (toLit < vt.subLo || toLit > vt.subHi)
                Fail(s.to->pos, "FOR 的上限 " + std::to_string(toLit) + " 超出循环变量 '" +
                                    loopCanon + "' 的子界 " + std::to_string(vt.subLo) +
                                    ".." + std::to_string(vt.subHi));
        } else {
            EmitSubrangeTrap(vt, lim, loopCanon + " 的 FOR 上限");
        }
    }

    bool staticSign = false;
    bool positive = true;
    long long stepLit = 1;
    std::string stp;
    if (s.by) {
        if (ExprIsReal(*s.by))
            Fail(s.by->pos, "FOR 的 BY 步长必须是整型表达式（循环变量与步长同型："
                            "matiec narrow_candidate_datatypes.cc:1800-1830）");
        if (ConstLiteral(*s.by, &stepLit)) {
            if (stepLit == 0)
                Fail(s.pos, "FOR 步长不能为 0");
            staticSign = true;
            positive = stepLit > 0;
            stp = NewTemp();
            Emit(kVarToLit, stp, "", "", stepLit);
        } else {
            stp = NewTemp();
            std::string v = EmitExpr(*s.by);
            Emit(kVarToVar, stp, v);
        }
    } else {
        staticSign = true;
        stp = NewTemp();
        Emit(kVarToLit, stp, "", "", 1);
    }

    std::string tbit = NewTemp();
    const long long top = Here();

    exitFixups_.push_back({});
    continueFixups_.push_back({});
    forCtrlVars_.push_back(ToLowerCopy(loopCanon));   // 体内禁止再给控制变量赋值
    if (staticSign) {
        // tbit := (positive ? i<=lim : i>=lim) = !(i>lim / lim>i)
        Emit(kSetBit, tbit);
        if (positive) Emit(kIfGrtVar, loopCanon, lim);
        else          Emit(kIfGrtVar, lim, loopCanon);
        Emit(kClearBit, tbit);
        Emit(kEndIf);
        const size_t jEnd = static_cast<size_t>(Emit(kJmpIfBitClear, tbit));
        EmitBody(s.body);
        const long long incrAt = Here();        // CONTINUE 的落点：步进
        Emit(kAdd, loopCanon, loopCanon, stp);  // i := i + stp（含负步长）
        const size_t jTop = static_cast<size_t>(Emit(kJmp));
        const long long end = Here();
        Fixup(jEnd, end);
        Fixup(jTop, top);
        for (size_t j : continueFixups_.back()) Fixup(j, incrAt);
        for (size_t j : exitFixups_.back()) Fixup(j, end);
        continueFixups_.pop_back();
        exitFixups_.pop_back();
        forCtrlVars_.pop_back();
        return;
    }

    // 动态步长：sbit := (stp >= 0) = !(stp < 0)
    std::string sbit = NewTemp();
    Emit(kSetBit, sbit);
    Emit(kIfLesLit, stp, "", "", 0);
    Emit(kClearBit, sbit);
    Emit(kEndIf);
    const size_t jNeg = static_cast<size_t>(Emit(kJmpIfBitClear, sbit));
    // 正向：tbit := (i <= lim)
    Emit(kSetBit, tbit);
    Emit(kIfGrtVar, loopCanon, lim);
    Emit(kClearBit, tbit);
    Emit(kEndIf);
    const size_t jEndPos = static_cast<size_t>(Emit(kJmpIfBitClear, tbit));
    const size_t jBody = static_cast<size_t>(Emit(kJmp));
    // 负向：tbit := (lim <= i) 即 (i >= lim)
    Fixup(jNeg, Here());
    Emit(kSetBit, tbit);
    Emit(kIfGrtVar, lim, loopCanon);
    Emit(kClearBit, tbit);
    Emit(kEndIf);
    const size_t jEndNeg = static_cast<size_t>(Emit(kJmpIfBitClear, tbit));
    Fixup(jBody, Here());
    EmitBody(s.body);
    const long long incrAt = Here();        // CONTINUE 的落点：步进
    Emit(kAdd, loopCanon, loopCanon, stp);
    const size_t jTop = static_cast<size_t>(Emit(kJmp));
    const long long end = Here();
    Fixup(jEndPos, end);
    Fixup(jEndNeg, end);
    Fixup(jTop, top);
    for (size_t j : continueFixups_.back()) Fixup(j, incrAt);
    for (size_t j : exitFixups_.back()) Fixup(j, end);
    continueFixups_.pop_back();
    exitFixups_.pop_back();
    forCtrlVars_.pop_back();
}

} // namespace ladderapp::st
