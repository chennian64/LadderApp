#include "StCodegen.hpp"

#include <cctype>
#include <cmath>
#include <utility>

#include "StParser.hpp"  // StIsOpFuncName（POU 名与标准运算符函数重名的检查）

#include "ladderapp/common/DirectAddr.hpp"  // 直接寻址解码（与运行期映像同一判据）
#include "ladderapp/common/StLink.hpp"      // StFormalAlias（标准引脚 IEC 2/3 版别名）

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
constexpr int kElemVBase = ir::OP_ELEM_VBASE;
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
// 扩展库（日期和时间/字符串）宿主 op
constexpr int kStrCase = ir::OP_STR_CASE, kStrTrim = ir::OP_STR_TRIM,
              kStrByteSum = ir::OP_STR_BYTE_SUM, kStrByteLen = ir::OP_STR_BYTE_LEN,
              kStrAddDelim = ir::OP_STR_ADD_DELIM, kStrSubDelim = ir::OP_STR_SUB_DELIM;
constexpr int kSysEpochMs = ir::OP_SYS_EPOCH_MS, kSysSetClock = ir::OP_SYS_SET_CLOCK;
// 扩展库文件操作族（句柄语义见 common/IrModel.hpp）
constexpr int kFileOpen = ir::OP_FILE_OPEN, kFileClose = ir::OP_FILE_CLOSE,
              kFileGets = ir::OP_FILE_GETS, kFileEof = ir::OP_FILE_EOF,
              kFilePuts = ir::OP_FILE_PUTS, kFileSeek = ir::OP_FILE_SEEK,
              kFileTell = ir::OP_FILE_TELL, kFileCopy = ir::OP_FILE_COPY,
              kFileRemove = ir::OP_FILE_REMOVE, kFileRename = ir::OP_FILE_RENAME,
              kDirCreate = ir::OP_DIR_CREATE, kDirRemove = ir::OP_DIR_REMOVE,
              kFileFind = ir::OP_FILE_FIND,
              kFileWriteVal = ir::OP_FILE_WRITE_VAL, kFileReadVal = ir::OP_FILE_READ_VAL;
constexpr int kIfStrEq = ir::OP_IF_STR_EQUALS, kIfStrLt = ir::OP_IF_STR_LESS;
// MC 运动族（契约见 common/IrModel.hpp 260-264 与 irvm McCmdKind）
constexpr int kMcStageI = ir::OP_MC_STAGE_I, kMcStageR = ir::OP_MC_STAGE_R,
              kMcCmd = ir::OP_MC_CMD, kMcGetI = ir::OP_MC_GET_I,
              kMcGetR = ir::OP_MC_GET_R;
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
// 数据处理指令族 + 数组批量运算族（信捷 XDPPro 对齐；Op 约定见 IrModel.hpp 191-220）
constexpr int kSext = ir::OP_SEXT, kZext = ir::OP_ZEXT,
              kBitsToReal = ir::OP_BITS_TO_REAL, kRealToBits = ir::OP_REAL_TO_BITS,
              kBitsToLreal = ir::OP_BITS_TO_LREAL, kLrealToBits = ir::OP_LREAL_TO_BITS,
              kSwapBytes = ir::OP_SWAP_BYTES, kPopcnt = ir::OP_POPCNT,
              kRand = ir::OP_RAND, kNumToHex = ir::OP_NUM_TO_HEX,
              kHexToNum = ir::OP_HEX_TO_NUM, kBitTest = ir::OP_BIT_TEST,
              kRealIsOk = ir::OP_REAL_IS_OK;
constexpr int kAryAdd = ir::OP_ARY_ADD, kArySub = ir::OP_ARY_SUB,
              kAryMul = ir::OP_ARY_MUL, kAryDiv = ir::OP_ARY_DIV,
              kAryMod = ir::OP_ARY_MOD, kAryAnd = ir::OP_ARY_AND,
              kAryOr = ir::OP_ARY_OR, kAryXor = ir::OP_ARY_XOR,
              kAryMax = ir::OP_ARY_MAX, kAryMin = ir::OP_ARY_MIN,
              kArySum = ir::OP_ARY_SUM, kAryAve = ir::OP_ARY_AVE,
              kArySort = ir::OP_ARY_SORT, kArySearch = ir::OP_ARY_SEARCH,
              kAryCopy = ir::OP_ARY_COPY, kAryFill = ir::OP_ARY_FILL,
              kXch = ir::OP_XCH, kWtoB = ir::OP_WTOB, kBtoW = ir::OP_BTOW;

// 基本类型 → 日期时间种类编码（0=TIME 1=DATE 2=TOD 3=DT）
// L* 族与短版同量纲，编码也相同（见 StBasicType 的注释）—— 编码描述的是"值怎么
// 与文本互换"，不是类型身份。
long long TimeKindAux(StBasicType b) {
    switch (b) {
        case StBasicType::Date:
        case StBasicType::Ldate: return 1;
        case StBasicType::Tod:
        case StBasicType::Ltod:  return 2;
        case StBasicType::Dt:
        case StBasicType::Ldt:   return 3;
        default: return 0;   // TIME/LTIME 与"未标注"都按 TIME
    }
}

// 信捷"数组批量运算"组的名判据（IsKnownCall/TypeOfExpr 共用）
static bool IsAryCall(const std::string& up) {
    return up.rfind("ARY_", 0) == 0;
}

// 变异型内建（可作为调用语句使用，实参被原地写）：数组批量族 + XCH。
// 这些名字在调用语句里先于 FB/POU 解析（EmitCallStmt），否则会撞上
// "未声明的 POU 或 FB 实例"。
static bool IsMutatorBuiltin(const std::string& callee) {
    std::string up;
    for (char c : callee)
        up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return IsAryCall(up) || up == "XCH" || up == "BMOV" || up == "FMOV" ||
           up == "WTOB" || up == "BTOW";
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

std::string ToUpperCopy(const std::string& s) {
    std::string r = s;
    for (char& c : r)
        c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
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
                     const StTypeTable* types, const StPouCatalog* catalog,
                     const std::vector<std::string>* tasks,
                     const std::vector<std::pair<std::string, std::string>>* externalDecls,
                     const OopContext& oop)
    : pou_(std::move(pouName)), kind_(kind), returnType_(std::move(returnType)),
      types_(types), catalog_(catalog), tasks_(tasks), oop_(oop),
      selfClass_(oop.selfClass), selfBase_(oop.selfBase),
      selfMembers_(oop.selfMembers), selfMethods_(oop.selfMethods) {
    // 外部名 -> 声明类型名（精确名匹配；宿主给的是规范声明名）
    std::map<std::string, std::string> typeOf;
    if (externalDecls != nullptr)
        for (const auto& d : *externalDecls) typeOf.emplace(d.first, d.second);
    for (const auto& v : externalVars) {  // 外部标量（重名取首个注册的大小写）
        canonNames_.emplace(ToLowerCopy(v), v);
        TypeInfo ti{};
        const auto tIt = typeOf.find(v);
        if (tIt != typeOf.end() && !tIt->second.empty()) {
            // 解析得出（基本/STRUCT/枚举/别名）就按真类型登记，外部结构体才能做
            // 成员访问（工程自动生成的 AX0:AXIS_REF）；解析不出退化为无类型标量，
            // 保持旧行为，不把宿主表不全当成用户程序的编译错误。
            try {
                ti = ResolveType(tIt->second, StPos{});
            } catch (const StDiag&) {
                ti = TypeInfo{};
            }
        }
        // 外部变量的类型名可能是一个 **FB**（SFC/IL/FBD POU 的变量表里写着
        // `Cnt1 : Cnt`）：FB 名不在类型表里，ResolveType 解析不出来就退化成无类型
        // 标量，于是调用点报"'Cnt1' 是变量（<空>），不是 FB 实例"——宿主明明给了
        // 类型，却因为"声明路径才有 FB 身份"而被丢掉。这里补一步：在签名表里找到
        // 同名 FUNCTION_BLOCK 就按 FB 实例登记，与源码里 `VAR Cnt1 : Cnt` 同口径。
        if (!ti.IsFbInstance() && catalog_ != nullptr &&
            tIt != typeOf.end() && !tIt->second.empty()) {
            for (const auto& s : *catalog_) {
                if (s.kind == StPouKind::FunctionBlock &&
                    IEquals(s.name, tIt->second.c_str())) {
                    ti.k = TypeInfo::K::FbInstance;
                    ti.name = s.name;
                    break;
                }
            }
        }
        varTypes_[v] = ti;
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
            if (r > 0) {
                if (l > kMax / r || l < kMin / r) return false;
            } else {
                // r < -1 时 kMax / r 为负、kMin / r 为正，不等号方向相反
                if (l < kMax / r || l > kMin / r) return false;
            }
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

// "标准里确实有这个类型名、但本实现没有"的清单：报错时点名。
//
// 为什么值得单独写一张表：这些名字**不是拼错**。用户照着 IEC 61131-3 第 3 版的
// 文档写 `x : ANY_NUM` 或 `t : LTIME`，得到一句"未知类型"只会让他怀疑是自己打错，
// 然后一遍遍试 —— 而真正的结论是"本版本不实现，原因如此"。整份语言文档里
// stengine/README.md 已经列过这些缺口，但那份文档在仓库里，不在报错现场。
//
// 表里每项都给原因，不给"暂不支持"这种没有信息量的话。
const char* StUnsupportedTypeNote(const std::string& name) {
    // 泛型层级（第 3 版第 3 章）：标准函数用它们表达"任意数值/位串/字符串"形参。
    // 本实现走的是"逐函数硬编码类型约束"，没有泛型形参机制，所以 ANY_* 不能作
    // 变量类型，也不能作形参类型。
    static const char* const kGeneric[] = {
        "ANY", "ANY_NUM", "ANY_INT", "ANY_REAL", "ANY_BIT", "ANY_STRING",
        "ANY_CHAR", "ANY_DATE", "ANY_DERIVED", "ANY_ELEMENTARY",
        "ANY_MAGNITUDE", "ANY_DURATION", "ANY_SAFEBIT",
    };
    for (const char* g : kGeneric)
        if (IEquals(g, name.c_str()))
            return "（这是 IEC 61131-3 的泛型类型层级，用作标准函数形参的类型约束；"
                   "它只能出现在形参位置，不能作为变量的声明类型。"
                   "具体类型请写 INT/REAL/DWORD 等）";
    if (IEquals("UNION", name.c_str()))
        return "（IEC 第 3 版的联合体。用 TYPE ... UNION ... END_UNION 声明，"
               "成员做成同一段存储的不同视图）";
    if (name.size() > 4 && name.compare(0, 4, "SAFE") == 0)
        return "（安全类型族。本项目没有安全运行时（无 F 运行时、无安全通信），"
               "收下语法而不实现语义比报错更危险，因此精确拒绝）";
    return nullptr;
}

StCodegen::TypeInfo StCodegen::ResolveType(const std::string& name,
                                           const StPos& pos, int depth) {
    // 泛型形参（ANY_*）：体内按**整数形态**生成 —— 泛型形参的宽度要等调用点才知道
    //（值由 StLink 整槽注入），而项目里并没有"宽度未知的整型"这一档，所以取一个
    // 具体宽度作为体内的**记法**。
    //
    // 为什么是 DINT 而不是更宽的 LINT：体内形态参与赋值/比较的宽度检查，取 LINT
    // 会让 `f : DINT; f := a + b;`（a、b 都是泛型形参）报"LINT 收窄赋给 DINT" ——
    // 那条报错是对的检查、错的场景，会把最常见的写法全挡掉。取 DINT 后 16/32 位
    // 实参完全正常；64 位实参（LINT/ULINT/LWORD）传入时**槽仍然是 64 位**
    //（StLink 整槽拷贝，OP_ADD 不做位宽掩码），所以加减乘仍是全宽计算，只有
    // 显式按位宽解释的操作（SHL/掩码/比较的宽度口径）会按 32 位走。
    // 声明位置的合法性（只许形参、只许整数族约束）由 Parser 守住，
    // 实参类型是否满足约束由 EmitPouCall 检查。
    if (StGenericOf(name) != StGenericClass::None) {
        TypeInfo t;
        t.k = TypeInfo::K::Scalar;
        t.name = "DINT";
        return t;
    }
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
    if (types_ == nullptr) {
        const char* note = StUnsupportedTypeNote(name);
        if (note != nullptr) Fail(pos, "类型 '" + name + "' 本版本未实现 " + note);
        FailUnresolved(pos, "未知类型 '" + name + "'（工程未声明 TYPE 数据类型？）", name);
    }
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
    auto uni = types_->unions.find(name);
    if (uni != types_->unions.end()) {
        TypeInfo t;
        t.k = TypeInfo::K::Union;
        t.name = name;
        t.members = &uni->second;
        // 基槽位宽 = 最宽成员的宽度，进位到 8/16/32/64（IR 槽的位宽档）。
        // 成员只允许基本标量（ParseTypeDecls 已守），所以这里的解析不会递归。
        long long bits = 0;
        for (const auto& m : uni->second) {
            const StBasicTypeInfo* bi = StFindBasic(StClassifyBasic(m.type));
            if (bi != nullptr && bi->bits > bits) bits = bi->bits;
        }
        if (bits <= 8) bits = 8;
        else if (bits <= 16) bits = 16;
        else if (bits <= 32) bits = 32;
        else bits = 64;
        t.unionBits = bits;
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
    {
        const char* note = StUnsupportedTypeNote(name);
        if (note != nullptr)
            Fail(pos, "类型 '" + name + "' 本版本未实现 " + note);
    }
    FailUnresolved(pos, "未知类型 '" + name + "'", name);
}

// 名字能不能解析成变量（本 POU 声明的 / 本类的成员）。见头文件里的说明。
bool StCodegen::IsKnownName(const std::string& name) const {
    const std::string low = ToLowerCopy(name);
    return canonNames_.count(low) > 0 || selfAlias_.count(low) > 0;
}

StCodegen::TypeInfo StCodegen::VarType(const std::string& name, const StPos& pos,
                                       std::string* canon) {
    auto it = canonNames_.find(ToLowerCopy(name));
    if (it == canonNames_.end()) {
        // OOP：FB 体/方法体里解析不到的裸名，若命中本类（含继承链）的成员，就按
        // "<自我前缀>_<成员>" 的扁平槽解析（装载期由 StLink 折回真正的实例前缀）。
        // 排在 canonNames_ **之后**：方法局部/形参必须能遮住同名成员。
        const auto sa = selfAlias_.find(ToLowerCopy(name));
        if (sa != selfAlias_.end()) {
            if (canon != nullptr) *canon = sa->second.flat;
            return sa->second.type;
        }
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
        // 带 symbol：名字可能是批内还没编进来的 POU（PROGRAM 接收者前向引用），
        // CompileInDependencyOrder 据此重试；最终仍不存在时照旧报错。
        FailUnresolved(pos, "未声明变量 '" + name + "'", name);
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
        return t == StBasicType::Date || t == StBasicType::Tod || t == StBasicType::Dt ||
               t == StBasicType::Ldate || t == StBasicType::Ltod || t == StBasicType::Ldt;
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
    // 方法调用：返回类型取自被调方法的签名（与 FUNCTION 调用同一条判据）。
    // 放在 switch 之前是因为它必须**先**做继承链解算（方法名不在函数表里）。
    if (e.kind == StExprKind::MethodCall) {
        const MethodTarget mt = ResolveMethodCall(*e.a, e.callee, e.pos);
        TypeInfo t;
        if (!mt.sig->retType.empty() && !IEquals(mt.sig->retType, "VOID"))
            if (const StBasicTypeInfo* b = StFindBasic(StClassifyBasic(mt.sig->retType)))
                t.name = b->name;   // 命名类型返回 → 未标注（同 FUNCTION 调用）
        return t;
    }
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
        if (!IsKnownName(e.name)) {
            // 裸直接变量（%MB0 这类没起过名字的地址写法）：matiec 的 direct_variable
            // 是合法变量引用，判据与自建槽都在 VarType 里，不能在这里抢先报"未声明"
            if (!e.name.empty() && e.name[0] == '%') return VarType(e.name, e.pos);
            // PROGRAM 接收者（Engine.X）不是变量声明、IsKnownName 当然不认识：
            // 先按 catalog 里的程序签名放行，后缀成员在下面的循环里解析。
            const StPouSignature* ps0 = FindCallee(e.name);
            if (ps0 != nullptr && ps0->kind == StPouKind::Program) {
                TypeInfo pt;
                pt.k = TypeInfo::K::FbInstance;
                pt.name = ps0->name;
                for (const StSuffix& sfx0 : e.suffix) {
                    if (sfx0.kind != StSuffix::Kind::Member || !pt.IsFbInstance())
                        Fail(sfx0.pos, "程序 '" + ps0->name +
                                           "' 的成员访问形式不合法");
                    const StPropertyInfo pi0 =
                        FindFbProperty(pt.name, sfx0.member);
                    if (!pi0.name.empty()) {
                        pt = ResolveType(pi0.type, sfx0.pos);
                        continue;
                    }
                    std::string canon0;
                    pt = FbMemberType(std::string(), pt, sfx0.member,
                                      sfx0.pos, &canon0);
                }
                return pt;
            }
            bool amb = false;
            const std::string owner = FindEnumValueOwner(e.name, &amb);
            if (amb)
                Fail(e.pos, "枚举值 '" + e.name +
                                "' 存在于多个枚举类型中，请使用 '类型#值' 限定");
            if (owner.empty())
                FailUnresolved(e.pos, "未声明变量 '" + e.name + "'", e.name);
            if (IsQualifiedOnlyEnum(owner))
                Fail(e.pos, "枚举 '" + owner + "' 标注了 {attribute 'qualified_only'}，请使用 '" +
                                owner + "#" + e.name + "' 限定访问");
            TypeInfo t;
            t.k = TypeInfo::K::Enum;
            t.name = owner;
            return t;
        }
        // 基名取**规范槽名**（方法体里的裸成员名会解析成 "<__self>_<成员>"）：
        // 下面折 FB 实例成员时要用它当宿主名，否则嵌套实例链会拿源码里的名字去
        // 查接口，而接口里的名字是**实例前缀**上的那一个。
        std::string baseCanon;
        TypeInfo t;
        if (IEquals(e.name, "THIS") && !selfClass_.empty()) {
            baseCanon = SelfPrefix();
            t.k = TypeInfo::K::FbInstance;
            t.name = selfClass_;
        } else if (const StPouSignature* ps = FindCallee(e.name);
                   ps != nullptr && ps->kind == StPouKind::Program) {
            // PROGRAM 接收者（同 ResolveAccess）：空实例前缀
            baseCanon.clear();
            t.k = TypeInfo::K::FbInstance;
            t.name = ps->name;
        } else {
            t = VarType(e.name, e.pos, &baseCanon);
        }
        for (const auto& sfx : e.suffix) {
            if (sfx.kind == StSuffix::Kind::Member) {
                // FB 实例的成员（inst.member）：类型取自接口签名，与 ResolveAccess
                // 同一套判据（那里负责名字，这里负责类型推断，两边必须一致）
                if (t.IsFbInstance()) {
                    // 属性：类型取属性类型（读/写合法性在 ResolveAccess 处判）
                    const StPropertyInfo pi = FindFbProperty(t.name, sfx.member);
                    if (!pi.name.empty()) {
                        t = ResolveType(pi.type, sfx.pos);
                        baseCanon.clear();
                        continue;
                    }
                    std::string canon;
                    t = FbMemberType(baseCanon, t, sfx.member, sfx.pos, &canon);
                    baseCanon += "_" + canon;   // 嵌套实例链：宿主名接着往后走
                    continue;
                }
                // UNION 成员也走这里取类型（成员只能是标量，所以下面 dims 分支
                // 对它是恒假的；真正"读出的值"由 ResolveAccess 的视图转换负责）。
                if (t.k != TypeInfo::K::Struct && t.k != TypeInfo::K::Union)
                    Fail(sfx.pos, "变量 '" + e.name + "' 的成员访问与类型不符");
                const StStructMember* m = nullptr;
                for (const auto& mm : *t.members)
                    if (IEquals(mm.name, sfx.member.c_str())) { m = &mm; break; }
                if (m == nullptr)
                    Fail(sfx.pos, "结构体/联合体 '" + t.name + "' 中没有成员 '" +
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
            // Deref：p^ 的类型就是被指向的类型；多级指针每 ^ 一层深度减 1，
            // 到数据层时按 name/dims 还原（指向数组的指针还原成 Array）
            if (sfx.kind == StSuffix::Kind::Deref) {
                // 两种情况都落在同一个判据上：非指针变量的首次 ^（t.k 不是
                // Pointer），与多级指针解过数据层后继续 ^（ptrDepth 已减到 0、
                // t 已还原成数据类型）。分开报"不是指针"会在 p^^^（声明 2 层）
                // 时撒谎 —— p 明明是指针，只是层级解完了。
                if (t.k != TypeInfo::K::Pointer || t.ptrDepth <= 0)
                    Fail(sfx.pos, "变量 '" + e.name +
                                    "' 不是指针或指针层级已解完，不能继续使用 ^ "
                                    "解引用（声明更多的 REF_TO 层级）");
                t.ptrDepth -= 1;
                if (t.ptrDepth == 0) {
                    const std::vector<StDim> dims = t.dims;
                    const long long cap = t.strCap;
                    t = ResolveType(t.name, sfx.pos);
                    if (!dims.empty()) {
                        t.k = TypeInfo::K::Array;
                        t.dims = dims;
                    }
                    t.strCap = cap;
                }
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
        // 移位：IEC 规定结果类型 = 左操作数类型（不提升），与加减乘除不同 ——
        // `w : WORD := w << 1` 必须在 16 位内回绕，所以身份只能取左操作数。
        case StBinaryOp::Shl: case StBinaryOp::Shr:
            return TypeOfExpr(*e.a);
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
            // DREF(p) 的结果类型 = 解一层后的类型（与 p^ 同一口径）：多级指针
            // 解一层仍是指针（ptrDepth 减 1），数据层才还原 name/dims。
            if (up == "DREF") {
                if (e.args.size() != 1) return TypeInfo{};
                const TypeInfo pt = TypeOfExpr(*e.args[0]);
                if (pt.IsPointer() && !pt.name.empty()) {
                    TypeInfo t = pt;
                    t.ptrDepth -= 1;
                    if (t.ptrDepth > 0) return t;   // 解出来仍是指针
                    const std::vector<StDim> dims = t.dims;
                    const long long cap = t.strCap;
                    t = ResolveType(t.name, e.pos);
                    if (!dims.empty()) {
                        t.k = TypeInfo::K::Array;
                        t.dims = dims;
                    }
                    t.strCap = cap;
                    return t;
                }
                return TypeInfo{};
            }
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
            // 数据处理族：结果类型定死，不走"实参含 REAL 即实型"的推断
            //（CHECK_REAL/REAL_AS_BITS/FROM_HEX 吃 REAL 或文本、返回整数；
            // BITS_AS_REAL/ARY_AVE 反之返回 REAL）
            if (up == "BITS_AS_REAL" || up == "ARY_AVE" || up == "RAD" ||
                up == "DEG") {
                TypeInfo t;
                t.name = "REAL";
                return t;
            }
            // 位模式复制：长字/长整型 ↔ LREAL（工具箱"数据处理/位模式复制"组的 LREAL 档）。
            // 结果类型同样定死 —— CopyLrealToLword 收 LREAL 出 LWORD，跟着实参推断
            // 会判成 LREAL，赋值给 LWORD 时被"REAL 不能赋给位串"误拒。
            if (up == "BITS_AS_LREAL" || up == "COPYLWORDTOLREAL" ||
                up == "COPYNUMTOLREAL") {
                TypeInfo t;
                t.name = "LREAL";
                return t;
            }
            if (up == "LREAL_AS_BITS" || up == "COPYLREALTONUM") {
                TypeInfo t;
                t.name = "LINT";
                return t;
            }
            if (up == "COPYLREALTOLWORD") {
                TypeInfo t;
                t.name = "LWORD";
                return t;
            }
            if (up == "CHECK_REAL" || up == "REAL_AS_BITS" || up == "FROM_HEX") {
                TypeInfo t;
                t.name = "DINT";
                return t;
            }
            // 扩展库：结果类型定死的一族（SUBDELIMITER 吃字符串返回实数，
            // 不能被"实参含 REAL 即实型"或字符串推断盖掉）
            if (up == "SUBDELIMITER" || up == "SUBDELIMITER_LR") {
                TypeInfo t;
                t.name = up == "SUBDELIMITER" ? "REAL" : "LREAL";
                return t;
            }
            if (up == "STRINGSUM" || up == "GETBYTELEN") {
                TypeInfo t;
                t.name = "DINT";
                return t;
            }
            if (up == "__SYS_EPOCH_MS") {
                TypeInfo t;
                t.name = "LINT";
                return t;
            }
            // MC 运动内建（FR-6）：命令/整型读取返回 DINT，LREAL 读取返回 LREAL。
            // 结果类型定死，不能被"实参含 REAL 即实型"推断盖掉。
            if (up == "__MC_POWER" || up == "__MC_MOVE" ||
                up == "__MC_PROBE" || up == "__MC_PROBE_ABORT" ||
                up == "__MC_SDO_R" || up == "__MC_SDO_W" ||
                up == "__MC_SDO_RB" || up == "__MC_SDO_WB" ||
                up == "__MC_GET_I") {
                TypeInfo t;
                t.name = "DINT";
                return t;
            }
            if (up == "__MC_GET_R") {
                TypeInfo t;
                t.name = "LREAL";
                return t;
            }
            // 文件操作族：结果类型定死的几个（句柄/位置/按类型读的变量值）
            if (up == "__FILE_TELL") {
                TypeInfo t;
                t.name = "DINT";
                return t;
            }
            if (up == "__FILE_READ_VAL_I") {
                TypeInfo t;
                t.name = "LINT";
                return t;
            }
            if (up == "__FILE_READ_VAL_R") {
                TypeInfo t;
                t.name = "LREAL";
                return t;
            }
            // 数组批量族（含 BMOV/FMOV/XCH/WTOB/BTOW）：实参是数组变量，
            // 结果是计数/极值/索引，不参与"任一实参 REAL → 结果 REAL"
            if (IsAryCall(up) || up == "BMOV" || up == "FMOV" || up == "XCH" ||
                up == "WTOB" || up == "BTOW")
                return TypeInfo{};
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
        up == "DREF" ||
        up == "BITADR" || up == "BYTEADR" || up == "WORDADR" ||
        up == "DWORDADR" || up == "LWORDADR" ||
        up == "__TIME_MS" ||
        up == "SEXT" || up == "ZEXT" || up == "SUM" || up == "BON" ||
        up == "SWAP" || up == "RAND" || up == "AS_HEX" || up == "FROM_HEX" ||
        up == "BITS_AS_REAL" || up == "REAL_AS_BITS" || up == "CHECK_REAL" ||
        up == "BITS_AS_LREAL" || up == "LREAL_AS_BITS" ||
        up == "COPYLWORDTOLREAL" || up == "COPYNUMTOLREAL" ||
        up == "COPYLREALTOLWORD" || up == "COPYLREALTONUM" ||
        up == "RAD" || up == "DEG" ||
        up == "XCH" || up == "BMOV" || up == "FMOV" || up == "WTOB" || up == "BTOW" ||
        IsAryCall(up) ||
        up == "LEN" || up == "FIND" || up == "STRINGSUM" || up == "GETBYTELEN" ||
        up == "SUBDELIMITER" || up == "SUBDELIMITER_LR" ||
        up == "__SYS_EPOCH_MS" || up == "__SYS_SET_CLOCK" ||
        up == "__FILE_OPEN" || up == "__FILE_CLOSE" || up == "__FILE_GETS" ||
        up == "__FILE_EOF" || up == "__FILE_PUTS" || up == "__FILE_SEEK" ||
        up == "__FILE_TELL" || up == "__FILE_COPY" || up == "__FILE_REMOVE" ||
        up == "__FILE_RENAME" || up == "__DIR_CREATE" || up == "__DIR_REMOVE" ||
        up == "__FILE_FIND" || up == "__FILE_WRITE_VAL" ||
        up == "__FILE_READ_VAL_I" || up == "__FILE_READ_VAL_R" ||
        up == "__FILE_READ_VAL_S" || IsStringCall(up) ||
        up == "__MC_POWER" || up == "__MC_MOVE" ||
        up == "__MC_PROBE" || up == "__MC_PROBE_ABORT" ||
        up == "__MC_SDO_R" || up == "__MC_SDO_W" ||
        up == "__MC_SDO_RB" || up == "__MC_SDO_WB" ||
        up == "__MC_GET_I" || up == "__MC_GET_R")
    // 名单里**没有** R_EDGE / F_EDGE：它们是 VAR_INPUT 的边沿**限定符**
    // （`clk : BOOL R_EDGE`，体首过滤见 EmitEdgeFilter），不是一个可调用的内建函数。
    // 挂在名单里的后果不是"少个函数"，而是假拒绝：用户写 `FUNCTION R_EDGE` 会撞上
    // "与内建函数同名，调用将按内建版本解析"，可按内建版本根本不存在 —— 照这条消息
    // 去改名字的用户只会白改一遍。名单的判据只有一条：**EmitCall/EmitStringCall 里
    // 真有产码分支**的名字才能进。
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
// AS_HEX（整数 → 十六进制文本）是本项目对信捷指令的文本化扩展，结果同是字符串。
bool StCodegen::IsStringCall(const std::string& callee) {
    std::string up;
    for (char c : callee)
        up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return up == "CONCAT" || up == "LEFT" || up == "RIGHT" || up == "MID" ||
           up == "INSERT" || up == "DELETE" || up == "REPLACE" || up == "AS_HEX" ||
           // 扩展库返回字符串的一族（大小写/裁剪/千分位文本）
           up == "TOUCASE" || up == "TOLCASE" || up == "TRIML" || up == "TRIMR" ||
           up == "ADDDELIMITER" || up == "ADDDELIMITER_LR" ||
           // 文件操作族返回字符串的三个
           up == "__FILE_GETS" || up == "__FILE_FIND" || up == "__FILE_READ_VAL_S";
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
    const StBasicTypeInfo* info = StFindBasic(b);
    if (info == nullptr) return;
    // BOOL 的 0/1、有/无符号的宽度上界都在共享单元的 ConstRangeText 那一份里 ——
    // 转换族的常量折叠侧用的是同一套判据，两处各写一遍就会出现"同一个越界常量在
    // 赋值里报、在转换里不报"。
    const std::string msg = ConstRangeText(*info, v, what, asBitPattern);
    if (!msg.empty()) Fail(pos, msg);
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

// 枚举聚合类型的叶子槽（与平面名 "a[i][j].f" 的书写同序）
void StCodegen::EnumerateAggSlots(const TypeInfo& ty,
                                  std::vector<StAggSlot>& slots,
                                  const std::string& pre) {
    if (ty.k == TypeInfo::K::Struct && ty.members != nullptr) {
        for (const auto& m : *ty.members) {
            if (!m.dims.empty()) {
                TypeInfo at;
                at.k = TypeInfo::K::Array;
                at.name = m.type;
                at.dims = m.dims;
                at.strCap = m.strLen;
                EnumerateAggSlots(at, slots, pre + "." + m.name);
            } else {
                TypeInfo mt = ResolveType(m.type, StPos{});
                mt.strCap = m.strLen;
                EnumerateAggSlots(mt, slots, pre + "." + m.name);
            }
        }
        return;
    }
    if (ty.k == TypeInfo::K::Array) {
        TypeInfo elem = ResolveType(ty.name, StPos{});
        elem.strCap = ty.strCap;
        std::vector<long long> idx(ty.dims.size());
        for (size_t i = 0; i < idx.size(); ++i) idx[i] = ty.dims[i].first;
        for (;;) {
            std::string sub;
            for (long long v : idx)
                sub += "[" + std::to_string(v) + "]";
            EnumerateAggSlots(elem, slots, pre + sub);
            long long carry = static_cast<long long>(ty.dims.size()) - 1;
            for (; carry >= 0; --carry) {
                if (++idx[carry] <= ty.dims[carry].second) break;
                idx[carry] = ty.dims[carry].first;
            }
            if (carry < 0) break;
        }
        return;
    }
    StAggSlot s;
    s.suffix = pre;
    if (ty.IsString()) {
        s.kind = 2;
        s.cap = ty.StrAux();
    } else if (ty.Basic() == StBasicType::Real ||
               ty.Basic() == StBasicType::Lreal) {
        s.kind = 1;
    }
    slots.push_back(std::move(s));
}

// 聚合实参对形参的同型校验（叶子布局/维界；strictCap 控 STRING 容量）
void StCodegen::CheckAggCompatible(const TypeInfo& act, const TypeInfo& form,
                                   const StPos& pos, const std::string& formalName,
                                   bool strictCap) {
    auto shapeErr = [&](const std::string& why) {
        Fail(pos, "聚合实参形参 '" + formalName + "' 类型不兼容：" + why);
    };
    auto memberTy = [&](const StStructMember& m) -> TypeInfo {
        if (!m.dims.empty()) {
            TypeInfo at;
            at.k = TypeInfo::K::Array;
            at.name = m.type;
            at.dims = m.dims;
            at.strCap = m.strLen;
            return at;
        }
        TypeInfo mt = ResolveType(m.type, pos);
        mt.strCap = m.strLen;
        return mt;
    };
    if (form.k == TypeInfo::K::Array) {
        if (act.k != TypeInfo::K::Array)
            shapeErr("形参是数组，实参 '" + act.name +
                         "' 不是数组（数组形参只能绑定数组变量/同维元素，"
                         "不能传字面量或标量）");
        if (act.dims.size() != form.dims.size())
            shapeErr("维度不符：形参是 " + std::to_string(form.dims.size()) +
                         " 维数组，实参是 " + std::to_string(act.dims.size()) + " 维");
        for (size_t i = 0; i < form.dims.size(); ++i) {
            if (act.dims[i] == form.dims[i]) continue;
            shapeErr("第 " + std::to_string(i + 1) + " 维边界不符：形参 [" +
                         std::to_string(form.dims[i].first) + ".." +
                         std::to_string(form.dims[i].second) + "]，实参 [" +
                         std::to_string(act.dims[i].first) + ".." +
                         std::to_string(act.dims[i].second) + "]");
        }
        TypeInfo fe = ResolveType(form.name, pos);
        fe.strCap = form.strCap;
        TypeInfo ae = ResolveType(act.name, pos);
        ae.strCap = act.strCap;
        CheckAggCompatible(ae, fe, pos, formalName, strictCap);
        return;
    }
    if (form.k == TypeInfo::K::Struct) {
        if (act.k != TypeInfo::K::Struct || act.members == nullptr)
            shapeErr("形参是结构体 '" + form.name + "'，实参 '" + act.name +
                         "' 不是结构体类型");
        if (form.members == nullptr)
            shapeErr("形参结构体 '" + form.name + "' 的成员表缺失（内部错误）");
        if (act.members->size() != form.members->size())
            shapeErr("结构体布局不同：'" + form.name + "' 有 " +
                         std::to_string(form.members->size()) + " 个成员，实参 '" +
                         act.name + "' 有 " + std::to_string(act.members->size()) +
                         " 个");
        for (size_t i = 0; i < form.members->size(); ++i) {
            const StStructMember& fm = (*form.members)[i];
            const StStructMember& am = (*act.members)[i];
            // 成员名必须逐字符一致（区分大小写）：聚合拷贝计划按形参的成员名拼
            // 实参槽名，而运行期槽名取声明处拼写（SlotOf 精确查找）——放行仅大小
            // 写不同的名字会让拷贝读写到不存在的槽，静默丢数据。
            if (fm.name != am.name)
                shapeErr("第 " + std::to_string(i + 1) + " 个成员不同：形参是 '" +
                             fm.name + "'，实参是 '" + am.name +
                             "'（聚合传递要求成员名逐字符一致）");
            CheckAggCompatible(memberTy(am), memberTy(fm), pos,
                               formalName + "." + fm.name, strictCap);
        }
        return;
    }
    // 叶子槽：字符串形态/实整形态必须一致（与 EmitStructCopy 的逐槽拷贝口径相同，
    // 不做隐式数值转换——聚合拷贝是整槽复制）
    if (form.IsString() || act.IsString()) {
        if (!form.IsString() || !act.IsString())
            shapeErr("字符串槽与非字符串槽不能整体对应");
        if (form.IsWide() != act.IsWide())
            shapeErr("STRING 与 WSTRING 形态不同（请显式转码后逐成员传递）");
        if (strictCap && form.StrCap() != act.StrCap())
            shapeErr("STRING 容量不同（形参 [" + std::to_string(form.StrCap()) +
                         "]，实参 [" + std::to_string(act.StrCap()) +
                         "]；VAR_IN_OUT 两侧是同一存储）");
        return;
    }
    const bool fr = form.Basic() == StBasicType::Real ||
                    form.Basic() == StBasicType::Lreal;
    const bool ar = act.Basic() == StBasicType::Real ||
                    act.Basic() == StBasicType::Lreal;
    if (fr != ar)
        shapeErr("实型（REAL/LREAL）槽与整型槽不能整体对应（需要显式转换）");
}

// 聚合实参 → dstBase 空间的逐槽拷贝（调用点为 VAR_INPUT 聚合形参求值）
void StCodegen::EmitAggCopy(const std::string& dstBase, const StExpr& e,
                            const TypeInfo& formalTy, const std::string& label) {
    if (e.kind != StExprKind::Var)
        Fail(e.pos, "形参 '" + label +
                        "' 是结构体/数组类型，实参必须是变量（不支持字面量或表达式）");
    // 全后缀解析：实参可以是结构体成员/FB 数出这类访问链（wab.BIT、st.fld），
    // 平面名与类型都落在具体的聚合槽上；suffixCount=0 会把它们退化成基名。
    const AccessPath ap = ResolveAccess(e);
    if (ap.hasBit)
        Fail(e.pos, "形参 '" + label + "' 的聚合实参不能是位访问");
    if (ap.hasVarIdx)
        Fail(e.pos, "形参 '" + label +
                        "' 的聚合实参暂不支持变量下标（请用裸变量或常量下标元素；"
                        "动态元素传递留待后续版本）");
    if (ap.type.k != TypeInfo::K::Struct && ap.type.k != TypeInfo::K::Array)
        Fail(e.pos, "形参 '" + label + "' 是结构体/数组，实参 '" + ap.flat +
                        "' 是标量类型 '" + ap.type.name + "'");
    CheckAggCompatible(ap.type, formalTy, e.pos, label, /*strictCap=*/false);
    std::vector<StAggSlot> slots;
    EnumerateAggSlots(formalTy, slots);
    for (const StAggSlot& s : slots) {
        const std::string src = ap.flat + s.suffix;
        const std::string dst = dstBase + s.suffix;
        if (s.kind == 1)
            Emit(kFVarToVar, dst, src);
        else if (s.kind == 2)
            Emit(kStrAssign, dst, src, "", IrValue(), s.cap);
        else
            Emit(kVarToVar, dst, src);
    }
}

StCodegen::AccessPath StCodegen::ResolveAccess(const StExpr& varExpr, size_t suffixCount) {
    if (varExpr.kind != StExprKind::Var)
        Fail(varExpr.pos, "内部错误：访问链基必须是变量");
    AccessPath ap;
    // THIS.P（含属性读）：THIS 是当前宿主实例的别名（__self）
    if (IEquals(varExpr.name, "THIS") && !selfClass_.empty()) {
        ap.base = SelfPrefix();
        ap.flat = ap.base;
        ap.type.k = TypeInfo::K::FbInstance;
        ap.type.name = selfClass_;
    } else if (const StPouSignature* ps = FindCallee(varExpr.name);
               ps != nullptr && ps->kind == StPouKind::Program) {
        // PROGRAM 接收者（Engine.RP）：程序没有实例（空前缀），复用 FB 成员折叠
        // 路径 —— 属性经 Get 调用、接口成员拼裸名（下面第一段后缀处特判）。
        ap.base.clear();
        ap.flat.clear();
        ap.type.k = TypeInfo::K::FbInstance;
        ap.type.name = ps->name;
    } else {
        ap.type = VarType(varExpr.name, varExpr.pos, &ap.base);
        ap.flat = ap.base;  // 规范名（声明处大小写）
    }

    const size_t n = varExpr.suffix.size() < suffixCount ? varExpr.suffix.size() : suffixCount;
    size_t si0 = 0;
    // FB 实例的成员访问 inst.member：先折掉第一段成员（实例状态槽 = 实例名_成员名），
    // 剩下的后缀按成员自己的类型接着解析（成员是数组/结构体/位串都成立）。
    // 没有成员后缀的整实例用法仍然拦在这里：实例不是值，读到的是不存在的槽。
    if (ap.type.IsFbInstance()) {
        if (n == 0 || varExpr.suffix[0].kind != StSuffix::Kind::Member)
            Fail(varExpr.pos, FbInstanceUseMsg(ap.base, ap.type.name));
        const StSuffix& sfx = varExpr.suffix[0];
        // 属性读优先（inst.P → Get 调用，flat 换返回临时槽）
        if (FoldPropertyRead(ap, ap.base, sfx)) {
            si0 = 1;
        } else {
            std::string memberCanon;
            ap.type = FbMemberType(ap.base, ap.type, sfx.member, sfx.pos, &memberCanon);
            // PROGRAM 接收者前缀为空：槽名直接是成员名（不是 "_成员"）
            ap.flat = ap.base.empty() ? memberCanon : ap.base + "_" + memberCanon;
            si0 = 1;
        }
    }
    for (size_t si = si0; si < n; ++si) {
        const StSuffix& sfx = varExpr.suffix[si];
        if (sfx.kind == StSuffix::Kind::Deref) {
            // ^ 解引用（可多级 pp^^，也可在链中间：p^[i] / p^.field）。链中间的
            // 解引用不占平面名：向 appends 塞一个 OP_ELEM_VBASE 段（运行时把缓冲
            // 里的指针槽名换成被指向变量的基名），后续成员/下标段照旧追加。
            // 尾部连续的 ^ 由调用方剥掉（PointerSlotOf），走"值语义"路径。
            if (ap.type.k != TypeInfo::K::Pointer)
                Fail(sfx.pos, "变量 '" + ap.flat + "' 不是指针类型，不能使用 ^ 解引用");
            if (ap.hasBit)
                Fail(sfx.pos, "位访问之后不能再解引用");
            if (ap.type.ptrDepth <= 0)
                Fail(sfx.pos, "指针层级不足，不能继续解引用（声明的 REF_TO 层数不够）");
            ap.type.ptrDepth -= 1;
            if (ap.type.ptrDepth == 0) {
                // 到达数据层：还原被指向类型（指向数组的指针还原成 Array，
                // 维度留在 TypeInfo::dims 里供后续下标段校验与边界检查）
                const std::vector<StDim> dims = ap.type.dims;
                const long long cap = ap.type.strCap;
                ap.type = ResolveType(ap.type.name, sfx.pos);
                if (!dims.empty()) {
                    ap.type.k = TypeInfo::K::Array;
                    ap.type.dims = dims;
                }
                ap.type.strCap = cap;
            }
            if (!ap.hasVarIdx) {
                // 解引用是运行期动作：名字不再纯静态，之后的段全部走 appends
                ap.hasVarIdx = true;
                ap.base = ap.flat;
            }
            ap.appends.push_back(ElemAppend{false, true, "", 0, 0});
            continue;
        }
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
            // ---- UNION 成员：共享存储的**视图**，不是子槽 ----
            // UNION 变量只占一个槽（宽度 = 最宽成员）。成员访问不改变存储位置，
            // 只改变"这段位模式按什么类型解释"。这里把读转换直接发射出来：
            //   tmp := View(基槽)   （REAL/LREAL 走 BITS_TO_*，窄整数走 SEXT/ZEXT）
            // 于是右值路径（赋值右端、比较、实参）拿到的就是成员值本身。
            // 左值路径由 EmitAssign 收尾：写完 tmp 再按同一形态反向转回基槽。
            // 这样"成员视图"对上层完全透明，不需要在每个使用点各改一遍。
            if (ap.type.k == TypeInfo::K::Union) {
                if (si + 1 != n)
                    Fail(sfx.pos, "UNION 成员必须是访问链的最后一段（成员只能是标量，"
                                  "没有子槽可供继续访问）");
                if (ap.hasVarIdx || ap.hasBit)
                    Fail(sfx.pos, "UNION 成员访问不支持变量下标/位访问的组合"
                                  "（请先用中间变量取出成员值）");
                const StStructMember* m = nullptr;
                for (const auto& mm : *ap.type.members)
                    if (IEquals(mm.name, sfx.member.c_str())) { m = &mm; break; }
                if (m == nullptr)
                    Fail(sfx.pos, "UNION '" + ap.type.name + "' 中没有成员 '" +
                                      sfx.member + "'");
                TypeInfo mt = ResolveType(m->type, sfx.pos);
                const StBasicTypeInfo* mi = StFindBasic(mt.Basic());
                if (mi == nullptr)
                    Fail(sfx.pos, "UNION 成员 '" + m->name + "' 的类型 '" + m->type +
                                      "' 无法用作视图（需要确定宽度的标量类型）");
                if (mi->bits > ap.type.unionBits)
                    Fail(sfx.pos, "内部错误：UNION 成员 '" + m->name + "' 的宽度超出基槽");
                const std::string base = ap.flat;   // 基槽（视图转换之后 flat 换成临时槽）
                const std::string view =
                    EmitUnionView(base, mt, ap.type.unionBits, /*toMember=*/true);
                ap.flat = view;
                ap.unionBase = base;
                ap.unionBits = ap.type.unionBits;   // 取旧的（ap.type 下面就被成员类型覆盖）
                ap.type = std::move(mt);
                continue;
            }
            // 嵌套实例链 outer.inner.Q：第一段成员在循环外折过，这里的 .成员 落在
            // "成员自己又是 FB 实例"的宿主上，按同一规则再折一层（槽名仍是
            // <实例>_<成员> 的拼法：inner_Q 在实例化时被前缀成 outer_inner_Q）。
            if (ap.type.IsFbInstance()) {
                if (ap.hasVarIdx || ap.hasBit)
                    Fail(sfx.pos, "FB 实例成员 '" + sfx.member +
                                      "' 不支持变量下标/位访问的组合（请先用中间变量）");
                // 属性读（inst.inner.P）：Get 的实例前缀即当前 flat
                if (FoldPropertyRead(ap, ap.flat, sfx)) continue;
                std::string innerCanon;
                ap.type = FbMemberType(ap.flat, ap.type, sfx.member, sfx.pos, &innerCanon);
                ap.flat += "_" + innerCanon;
                continue;
            }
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
            if (ap.hasVarIdx) ap.appends.push_back({false, false, frag, 0, 0});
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
            if (ap.hasVarIdx) ap.appends.push_back({false, false, frag, 0, 0});
            else ap.flat += frag;
        } else {
            if (!ap.hasVarIdx) {
                ap.hasVarIdx = true;
                ap.base = ap.flat;  // 首个变量下标前的常量链成为 BASE 段
            }
            const auto [lo, hi] = ap.type.dims.front();
            ap.appends.push_back({true, false, idxVar, lo, hi});
        }
        ap.type.dims.erase(ap.type.dims.begin());
        if (ap.type.dims.empty()) {
            ap.type = ResolveType(ap.type.name, sfx.pos);  // 降到元素类型
            ap.type.strCap = elemCap;
        }
    }
    // 下标个数必须吃满声明维度（matiec：Number of subscripts/indexes does not
    // match the number of dimensions——单下标访问多维数组在其类型检查期即拒绝）。
    // n==0 的整组访问（ADR、VAR_IN_OUT 绑定）与"成员链落在整组数组上"（wab.BIT、
    // st.arr 这类聚合拷贝/整组赋值的右值）不在此拦，避免误伤合法用途 —— 判据是
    // 最后一个后缀是不是下标：部分索引必须拒绝，整组引用必须放行。
    if (n > 0 && ap.type.k == TypeInfo::K::Array &&
        varExpr.suffix[n - 1].kind == StSuffix::Kind::Index)
        Fail(varExpr.suffix[n - 1].pos,
             "数组 '" + varExpr.name + "' 的下标个数少于声明维度（还剩 " +
                 std::to_string(ap.type.dims.size()) + " 维未索引）");
    // 链尾悬着解引用（ADR(p^) 之类）：值语法的调用方自己剥尾部 ^，走到这里说明
    // 形态用错了，给定向报错而不是让 appends 里多个无效的 VBASE 段。
    if (!ap.appends.empty() && ap.appends.back().isVBase)
        Fail(varExpr.suffix[n - 1].pos,
             "解引用链尾没有成员/下标（p^ 作值请直接用 p^ 或 DREF(p)；"
             "取元素写 pa^[i]）");
    return ap;
}

// 校验尾部连续 "^"（p^ / pp^^）并返回**最外层指针变量**的扁平槽名。
// derefCount 带回层数 k：pointee 是解满 k 层后的类型（仍是指针时保持
// K::Pointer 且 ptrDepth 已减好；中间层由调用方逐层 DEREF_LOAD 到临时槽再
// 对最内层发 DEREF_LOAD/STORE）。支持简单变量与常量下标/常量成员链前缀
// （fb.p^、arr[2]^）；前缀里含变量下标或中途解引用的组合精确拒绝。
std::string StCodegen::PointerSlotOf(const StExpr& varExpr, const StPos& pos,
                                     TypeInfo* pointee, int* derefCount) {
    if (varExpr.kind != StExprKind::Var || varExpr.suffix.empty() ||
        varExpr.suffix.back().kind != StSuffix::Kind::Deref)
        Fail(pos, "内部错误：解引用目标必须是带 ^ 后缀的变量");
    size_t k = 0;   // 尾部连续 ^ 的个数
    while (k < varExpr.suffix.size() &&
           varExpr.suffix[varExpr.suffix.size() - 1 - k].kind == StSuffix::Kind::Deref)
        ++k;
    AccessPath ap = ResolveAccess(varExpr, varExpr.suffix.size() - k);
    if (ap.hasVarIdx)
        Fail(pos, "被解引用的指针不能含变量下标或中途解引用（请用常量下标或简单变量）");
    if (!ap.type.IsPointer())
        Fail(pos, "'" + ap.flat + "' 不是指针类型，不能使用 ^ 解引用");
    if (ap.type.ptrDepth < static_cast<int>(k))
        Fail(varExpr.suffix.back().pos,
             "指针只有 " + std::to_string(ap.type.ptrDepth) + " 层，不能解引用 " +
                 std::to_string(k) + " 次（声明更多的 REF_TO 层级）");
    TypeInfo result = ap.type;
    result.ptrDepth -= static_cast<int>(k);
    if (result.ptrDepth == 0) {
        // 数据层：还原被指向类型（指向数组时还原成 Array）
        const std::vector<StDim> dims = result.dims;
        const long long cap = result.strCap;
        result = ResolveType(result.name, pos);
        if (!dims.empty()) {
            result.k = TypeInfo::K::Array;
            result.dims = dims;
        }
        result.strCap = cap;
    }
    if (pointee != nullptr) *pointee = result;
    if (derefCount != nullptr) *derefCount = static_cast<int>(k);
    return ap.flat;
}

void StCodegen::EmitElemSeq(const AccessPath& ap) {
    if (ap.appends.empty() || !ap.appends.front().isVBase)
        Emit(kElemBase, ap.base);
    else
        // 首段是解引用：BASE 省掉，VBASE 直接吃掉 base 槽名（指针值）
        Emit(kElemVBase, ap.base);
    for (size_t i = ap.appends.empty() || !ap.appends.front().isVBase ? 0 : 1;
         i < ap.appends.size(); ++i) {
        const ElemAppend& a = ap.appends[i];
        if (a.isVBase)
            Emit(kElemVBase);   // 多级解引用：缓冲里现名仍是指针槽，再换一层
        else if (a.isIdx)
            Emit(kElemAppendIdx, a.text, "", "", ir::PackElemBounds(a.lo, a.hi));
        else
            Emit(kElemAppendStr, a.text);
    }
}

// UNION 成员视图：把一段存储按成员类型重新解释。
// 全部复用既有的"位模式复制"与"扩展"算子（OP_BITS_TO_REAL/LREAL 及其反向、
// OP_SEXT/OP_ZEXT），因此**不需要新增运行期 Op**，也不需要改解释器。
std::string StCodegen::EmitUnionView(const std::string& src, const TypeInfo& viewTy,
                                     long long baseBits, bool toMember) {
    const StBasicType vt = viewTy.Basic();
    const StBasicTypeInfo* vi = StFindBasic(vt);
    if (vi == nullptr) return src;   // 调用方（ResolveAccess）已保证是标量
    const long long vBits = vi->bits;

    if (vi->isReal) {
        // 32 位 REAL 与 64 位 LREAL 各有一对专用 Op（位宽不同，Op 也不同；
        // 用 64 位那对处理 REAL 会把相邻 4 字节也卷进来）。
        const std::string t = NewTemp();
        const bool wide = vt == StBasicType::Lreal;
        if (toMember)
            Emit(wide ? ir::OP_BITS_TO_LREAL : ir::OP_BITS_TO_REAL, t, src);
        else
            Emit(wide ? ir::OP_LREAL_TO_BITS : ir::OP_REAL_TO_BITS, t, src);
        return t;
    }

    // 整数/位串/BOOL：等宽（基槽按最宽成员定宽时就是最宽那个成员）直接用，
    // 窄成员按**声明宽度**取位 —— 方向取错会让 `u.i : INT` 读出的负数变成大正数。
    if (vBits >= baseBits) return src;
    const std::string t = NewTemp();
    if (toMember) {
        const bool isBitStr = vt == StBasicType::Byte || vt == StBasicType::Word ||
                              vt == StBasicType::Dword || vt == StBasicType::Lword;
        const bool signedV = !vi->isUnsigned && !isBitStr && vt != StBasicType::Bool;
        Emit(signedV ? ir::OP_SEXT : ir::OP_ZEXT, t, src, "",
             IrValue(static_cast<long long>(vBits)));
    } else {
        // 写回：窄成员要把高位清零。UNION 不跟踪活跃成员，写一个成员后其余成员
        // 的值本就是未定义的位模式，所以**整段覆盖**比"读-改-写保高位"更贴近标准。
        Emit(ir::OP_ZEXT, t, src, "", IrValue(static_cast<long long>(vBits)));
    }
    return t;
}

// ---- 初始化（首次进入 POU 生效）----

// flatPrefix：扁平槽名前缀。方法里的**类状态**初始化要写成 "<__self>_<成员>"
//（展开期折回 <实例>_<成员>），普通声明段传空串。
// classState：true = 这批是类状态（实例成员）的初值，由 EmitClassInits 传入：
// 它绕过下面两条"让位给调用点注入 / FUNCTION 只重建局部量"的过滤 —— 方法调用不注入
// 类的输入形参，成员的声明初值必须补上。
void StCodegen::EmitInits(const std::vector<StVarDecl>& decls,
                          const std::string& flatPrefix, bool classState) {
    struct InitItem { std::string flat; IrValue value; long long cap = 0; };
    std::vector<InitItem> items;
    for (const auto& d : decls) {
        // 被调 POU 的初始化块必须让位给调用点的注入（StLink 的 pre 拷贝在体前
        // 执行，初始化块在体首执行，顺序上一定是"先注入、后被清掉"）：
        // - FB 的 VAR_INPUT：由调用点注入。REAL/STRING 形参一定有形状初始化算子，
        //   不跳过就会在首次调用把实参静默清成 0/空串。
        // - FUNCTION 没有实例存储，它的 VAR/VAR_INPUT/VAR_OUTPUT 是形参域，全部由
        //   调用方注入，初始化块整体跳过（FUNCTION 的裸 VAR 已在解析侧归入 Temp）。
        // 代价：未绑定的输入不再套用声明默认值，按 0/空串读（读路径按形态自动建槽，
        // 形状不会错）；声明默认值仍然生效于 PROGRAM 与 FB 的内部/输出变量。
        // FUNCTION 这里只跳过形参域；它的裸 VAR（解析侧已归入 Temp）是**调用期局部
        // 工作区**，不进形参表、没人注入，声明初始化必须在体首每次调用重建 —— 既不
        // 能跟整体跳过（跨调用串值：idx := -1 这类哨兵初值失效），也不能走 $st_init
        // 首周期段（那只执行一次，第二次调用起就读到上一轮的残留）。
        if (!classState) {
            if (kind_ == StPouKind::Function && d.dir != StVarDecl::Dir::Temp) continue;
            if (kind_ != StPouKind::Function && d.dir == StVarDecl::Dir::In) continue;
        }
        if (d.dims.empty()) {
            // 别名也要解析（TYPE R32 : REAL 声明的变量同样是浮点槽）
            const TypeInfo dt = VarType(d.name, d.pos);
            if (dt.IsFbInstance()) continue;   // 实例自己不占槽（状态槽带实例前缀）
            // 引用槽承载的是"槽编号+1"，形态恒为整数：REFERENCE TO REAL/STRING 也
            // 必须建整数 0 槽，0 即"未绑定"，否则解引用侧的空引用判定失效
            const StBasicType bb =
                dt.IsReference() ? StBasicType::Unknown : dt.Basic();
            const bool realDecl = bb == StBasicType::Real || bb == StBasicType::Lreal;
            // 走类型表的 isString：字符串族加成员（LSTRING）时这里不必再改一处
            const StBasicTypeInfo* bbi = StFindBasic(bb);
            const bool strDecl = bbi != nullptr && bbi->isString;
            // REAL/LREAL 标量即使没有初值也要显式建 0.0 槽：否则槽位是整数形态，
            // 监视/强制侧会把它当整数显示。字符串同理（建空串槽）。
            if (!d.hasInit) {
                if (realDecl)
                    items.push_back({flatPrefix + d.name, IrValue::FromReal(0.0), 0});
                else if (strDecl)
                    items.push_back({flatPrefix + d.name,
                                     IrValue::FromStr(std::string()), dt.StrAux()});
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
                items.push_back({flatPrefix + d.name, v, dt.StrAux()});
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
            items.push_back({flatPrefix + d.name, v, 0});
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
            std::string flat = flatPrefix + d.name;
            for (long long v : idx) flat += "[" + std::to_string(v) + "]";
            IrValue iv = d.arrayInit[k];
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
            // 枚举元素（原文在 arrayInitEnums，与 arrayInit 逐下标对齐）：限定
            // 前缀必须与元素枚举类型一致，裸值名全表查归属（二义即拒）——与标量
            // enumInit 同口径
            if (k < static_cast<long long>(d.arrayInitEnums.size()) &&
                !d.arrayInitEnums[static_cast<size_t>(k)].empty()) {
                const std::string& etxt = d.arrayInitEnums[static_cast<size_t>(k)];
                if (et.k != TypeInfo::K::Enum)
                    Fail(d.pos, who + " 的元素不是枚举类型，初值不能是枚举值 '" +
                                    etxt + "'");
                if (etxt.find('#') != std::string::npos) {
                    const std::string tn = etxt.substr(0, etxt.find('#'));
                    if (!IEquals(tn, et.name.c_str()))
                        Fail(d.pos, who + " 的枚举初值类型不匹配：'" + etxt +
                                        "' 与元素类型 '" + et.name + "' 不一致");
                    iv = IrValue(EnumValue(etxt, d.pos));
                } else {
                    bool amb = false;
                    const std::string owner = FindEnumValueOwner(etxt, &amb);
                    if (amb)
                        Fail(d.pos, who + " 的枚举初值 '" + etxt +
                                        "' 与多个枚举类型的值重名，请用 类型名#值 限定");
                    if (owner.empty())
                        Fail(d.pos, who + " 的初值 '" + etxt +
                                        "' 不是任何已声明枚举的值");
                    if (IsQualifiedOnlyEnum(owner))
                        Fail(d.pos, "枚举 '" + owner + "' 标注了 {attribute 'qualified_only'}，请使用 '" +
                                        owner + "#" + etxt + "' 限定访问");
                    iv = IrValue(EnumValue(owner + "#" + etxt, d.pos));
                }
            }
            if (iv.IsReal()) CheckRealInRange(et, iv.AsReal(), d.pos, who);
            else CheckConstInRange(et, iv.AsInt(), d.pos, who);
            items.push_back({flat, iv, 0});
        }
    }
    const StPouSignature* fbInitSig =
        (kind_ == StPouKind::FunctionBlock || classState) ? FindFbInitTarget() : nullptr;
    if (items.empty() && fbInitSig == nullptr) return;

    curLine_ = -1;
    if (kind_ == StPouKind::Function && !classState) {
        // Temp 初始化直线落在体首：每次调用重建（见上面注释）。
        for (const auto& it : items)
            Emit(it.value.IsStr() ? kStrLit
                                  : it.value.IsReal() ? kFVarToLit : kVarToLit,
                 it.flat, "", "", it.value, it.cap);
        return;
    }
    const std::string flag = InitFlagName();
    Emit(kIfBitClear, flag);  // 首周期标志自动创建为 0 → 进入初始化
    for (const auto& it : items)
        Emit(it.value.IsStr() ? kStrLit
                              : it.value.IsReal() ? kFVarToLit : kVarToLit,
             it.flat, "", "", it.value, it.cap);
    Emit(kSetBit, flag);
    if (fbInitSig != nullptr) {
        // CODESYS 构造钩子 FB_init：在字段初值与守卫置位之后自动调用一次，
        // 对标准输入 bInitRetains / bInCopyCode 传入 FALSE 临时槽。
        std::string bind;
        for (const StParamInfo& p : fbInitSig->inputs) {
            if (IEquals(p.name, "EN")) continue;
            if (IEquals(p.name, "bInitRetains") || IEquals(p.name, "bInCopyCode")) {
                const std::string t = NewTemp();
                Emit(kVarToLit, t, "", "", IrValue(0LL));
                if (!bind.empty()) bind += ",";
                bind += p.name + "=" + t;
            }
        }
        Emit(kStCall, fbInitSig->name, SelfPrefix(), bind);
    }
    Emit(kEndIf);
}

bool StCodegen::IsSelfOrDerivedFrom(const std::string& baseClass) const {
    if (selfClass_.empty() || baseClass.empty()) return false;
    if (IEquals(selfClass_, baseClass.c_str())) return true;
    ClassView cur;
    if (!ClassLookup(selfClass_, &cur)) return false;
    for (int depth = 0; depth <= 32; ++depth) {
        if (IEquals(cur.name, baseClass.c_str())) return true;
        if (cur.extendsName.empty()) break;
        ClassView up;
        if (!ClassLookup(cur.extendsName, &up)) break;
        cur = up;
    }
    return false;
}

bool StCodegen::IsStrictEnum(const std::string& enumName) const {
    if (types_ == nullptr || enumName.empty()) return false;
    for (const std::string& s : types_->strictEnums)
        if (IEquals(s, enumName.c_str())) return true;
    return false;
}

bool StCodegen::IsQualifiedOnlyEnum(const std::string& enumName) const {
    if (types_ == nullptr || enumName.empty()) return false;
    for (const std::string& s : types_->qualifiedEnums)
        if (IEquals(s, enumName.c_str())) return true;
    return false;
}

const StPouSignature* StCodegen::FindFbInitTarget() const {
    if (selfClass_.empty()) return nullptr;
    // 编译 FB_init 自身时不可再触发 FB_init，避免构造自递归。
    if (IEquals(pou_, MethodFlatName(selfClass_, "FB_init").c_str()) ||
        IEquals(pou_, "FB_init"))
        return nullptr;
    ClassView cur;
    if (!ClassLookup(selfClass_, &cur)) return nullptr;
    for (int depth = 0; depth <= 32; ++depth) {
        if (cur.methods != nullptr) {
            for (const StMethodInfo& m : *cur.methods) {
                if (!IEquals(m.name, "FB_init")) continue;
                if (m.isAbstract) return nullptr;
                if (IEquals(pou_, m.flatName.c_str())) return nullptr;
                return FindCallee(m.flatName);
            }
        }
        if (cur.extendsName.empty()) break;
        ClassView up;
        if (!ClassLookup(cur.extendsName, &up)) break;
        cur = up;
    }
    return nullptr;
}

// 首周期初始化标志的槽名。OOP 的 POU 用 **实例作用域**的名字（__self_st_init_<类>，
// 展开期折成 <实例>_st_init_<类>）：FB 自己的体与它的**所有方法**共用同一格，
// 于是"谁先跑到谁初始化一次"，后续调用（含从别的调用点进来的方法）不会重来一遍、
// 也不会把已经写过的成员值冲掉。非 OOP 的 POU 仍是老名字 $st_init_<pou>。
std::string StCodegen::InitFlagName() const {
    if (!selfClass_.empty()) return SelfPrefix() + "_st_init_" + selfClass_;
    return "$st_init_" + pou_;
}

// 类状态初始化（OOP）：在**方法体**首也补一遍实例成员的声明初值。
// 为什么不能只靠 FB 自己的体：实例状态是扁平槽，成员初值挂在声明段的守卫里，而那个
// 守卫要等 FB **被调用**才跑 —— 只调方法（`inst.M()`）而不调 `inst(...)` 的用户会
// 拿到一整套 0 值，`VAR cv : INT := 10;` 形同虚设。这里用同一个实例作用域的守卫补上，
// 成员的槽名写成 __self_<成员>（展开期折回 <实例>_<成员>）。
void StCodegen::EmitClassInits() {
    if (selfClass_.empty()) return;
    std::vector<StVarDecl> decls;
    if (selfMembers_ != nullptr) {
        decls.reserve(selfMembers_->size());
        for (const StFbMember& m : *selfMembers_) decls.push_back(FromFbMember(m));
    }
    EmitInits(decls, SelfPrefix() + "_", /*classState=*/true);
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
    case StExprKind::MethodCall: {
        // 方法调用表达式：静态解算（接收者类型 -> 最派生实现）+ 与 FUNCTION 调用
        // 完全同形的 ST_CALL（实参同样先进临时槽，满足 StLink 的"实参必须是变量名"）
        const MethodTarget mt = ResolveMethodCall(*e.a, e.callee, e.pos);
        return EmitCallExprCommon(e, *mt.sig, mt.prefix);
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
            // p^ / pp^^ 作右值：逐层 DEREF_LOAD（中间层取出的是下一级指针值，
            // 最内层取出数据值，kind 随被指向类型自然保持）。数组/结构体的
            // 整体解引用不是值（数组不是一等值），点名拒绝并指向可用写法。
            TypeInfo pointee;
            int k = 1;
            const std::string ptr = PointerSlotOf(e, e.pos, &pointee, &k);
            if (pointee.k == TypeInfo::K::Array)
                Fail(e.pos, "数组指针的整体解引用 pa^ 不是值（数组不是一等类型），"
                            "请按元素取：pa^[i]");
            if (pointee.k == TypeInfo::K::Struct)
                Fail(e.pos, "结构体不能整体参与表达式（请访问具体成员，如 ps^.field）");
            std::string cur = ptr;
            for (int i = 1; i < k; ++i) {
                const std::string t = NewTemp();
                Emit(kDerefLoad, t, cur);
                cur = t;
            }
            const std::string t = NewTemp();
            Emit(kDerefLoad, t, cur);
            return t;
        }
        if (e.suffix.empty()) {
            if (!IsKnownName(e.name) && !e.name.empty() && e.name[0] == '%') {
                // 裸直接变量：判据/自建槽在 VarType，走下面同一条读取路径
                std::string canon;
                VarType(e.name, e.pos, &canon);
                return canon;
            }
            if (!IsKnownName(e.name)) {
                // 未声明的裸名：可能是枚举值（IEC 允许无歧义时省略 '类型#'）
                bool amb = false;
                const std::string owner = FindEnumValueOwner(e.name, &amb);
                if (amb)
                    Fail(e.pos, "枚举值 '" + e.name +
                                    "' 存在于多个枚举类型中，请使用 '类型#值' 限定");
                if (owner.empty())
                    FailUnresolved(e.pos, "未声明变量 '" + e.name + "'", e.name);
                if (IsQualifiedOnlyEnum(owner))
                    Fail(e.pos, "枚举 '" + owner + "' 标注了 {attribute 'qualified_only'}，请使用 '" +
                                    owner + "#" + e.name + "' 限定访问");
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
        case StBinaryOp::Shl: case StBinaryOp::Shr:
            return EmitShiftOp(e);
        default: break;
        }
        // 字符串只对 '+'（连接）与比较运算有定义；其余双目运算（AND/OR/XOR/-/*//
        // MOD/**）混入字符串必须报错，否则整数槽会把字符串形态当 0 读。判据必须看
        // 操作数而不是整个表达式：AND 这些没有字符串重载，整型结果拿不到字符串身份。
        const TypeInfo taBin = TypeOfExpr(*e.a);
        const TypeInfo tbBin = TypeOfExpr(*e.b);
        if (taBin.IsString() || tbBin.IsString())
            Fail(e.pos, "字符串只能参与 '+'（连接）与比较运算，不能用于该运算符");
        if (taBin.k == TypeInfo::K::Enum && IsStrictEnum(taBin.name))
            Fail(e.pos, "严格枚举 '" + taBin.name + "'（{attribute 'strict'}）不允许参与算术或位运算");
        if (tbBin.k == TypeInfo::K::Enum && IsStrictEnum(tbBin.name))
            Fail(e.pos, "严格枚举 '" + tbBin.name + "'（{attribute 'strict'}）不允许参与算术或位运算");
        if (e.bop == StBinaryOp::Pow) return EmitPower(e.pos, *e.a, *e.b);
        // 移位由上面的 EmitShiftOp 分支处理（不进这里的加减/乘除分派）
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
        case StBinaryOp::Shl: case StBinaryOp::Shr: {
            // 移位：左操作数是位串/整型即可（右操作数是移位量，取整型族）。
            // 候选集仍按左操作数取 —— IEC 的结果类型就是左操作数类型。
            std::vector<std::string> la;
            std::string da;
            ComparisonCands(*e.a, &la, &da);
            for (std::string& x : la) {
                const StBasicType bt = StClassifyBasic(x);
                if (bt != StBasicType::Unknown && !StFindBasic(bt)->isReal &&
                    !StFindBasic(bt)->isString) {
                    out->push_back(x);
                    break;
                }
            }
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
    if (lt.k == TypeInfo::K::Enum && IsStrictEnum(lt.name) && rt.k != TypeInfo::K::Enum)
        Fail(e.pos, "严格枚举 '" + lt.name + "'（{attribute 'strict'}）不能与非枚举类型比较");
    if (rt.k == TypeInfo::K::Enum && IsStrictEnum(rt.name) && lt.k != TypeInfo::K::Enum)
        Fail(e.pos, "严格枚举 '" + rt.name + "'（{attribute 'strict'}）不能与非枚举类型比较");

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

// 字符串连接的一条 OP_STR_CAT。`+` 与 CONCAT 共用它（IEC 里 s1 + s2 就是 CONCAT）；
// 带宽标记的那批（LEFT/RIGHT/MID/…）在标准函数共享单元里，见 EmitSharedBuiltin。
std::string StCodegen::EmitStrCat(const std::string& a, const std::string& b) {
    const std::string t = NewTemp();
    Emit(kStrCat, t, a, b);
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
            int k = 1;
            const std::string ptr = PointerSlotOf(e, e.pos, &pointee, &k);
            if (pointee.k == TypeInfo::K::Array)
                Fail(e.pos, "'" + e.name + "^' 指向数组，不能按字符串使用"
                                         "（请按元素取：pa^[i]，再 TO_STRING）");
            if (pointee.k == TypeInfo::K::Pointer)
                Fail(e.pos, "'" + e.name + "^' 解引用后仍是指针，不是字符串"
                                         "（继续解引用到数据层再按字符串使用）");
            if (!ResolveType(pointee.name, e.pos).IsString())
                Fail(e.pos, "'" + e.name + "^' 不是字符串，不能按字符串使用");
            std::string cur = ptr;
            for (int i = 1; i < k; ++i) {
                const std::string t = NewTemp();
                Emit(kDerefLoad, t, cur);
                cur = t;
            }
            const std::string t = NewTemp();
            Emit(kDerefLoad, t, cur);   // 整槽拷贝，保持字符串形态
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
        if (IsStringCall(e.callee)) {
            // IEC 那一族（CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE）的序列已经进
            // 标准函数共享单元（与 IL 共用一份）；`AS_HEX` 这类非标准扩展仍然落在
            // EmitStringCall 里，由下面的兜底接住。
            StBuiltinOps ops = MakeBuiltinOps(e);
            ops.resultIsString = true;
            std::string shared;
            if (EmitSharedBuiltin(e.callee, e.args.size(), ops, shared)) return shared;
            return EmitStringCall(e);
        }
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
        // 返回字符串的**用户函数**：`s := Pad(V:=n)` 以前在这条判定里直接编不过
        // ——EmitCall 认得被调 POU（FindCallee→EmitPouCall），这个表达式位的判定
        // 却只看内建族；而语句位又不取返回值，于是 IEC 的 FUNCTION : STRING 在
        // ST 里整体不可用，同一段逻辑只有 IL 写得出来。按 EmitCall 的同一判据走
        // POU 互调，取回被调方的返回槽。
        if (const StPouSignature* sig = FindCallee(e.callee)) {
            const StBasicTypeInfo* di = StFindBasic(StClassifyBasic(sig->retType));
            if (di != nullptr && di->isString) return EmitPouCall(e, *sig);
        }
    }
    // 返回字符串的**方法**（OOP）：与返回字符串的 FUNCTION 同一条路 ——
    // 取回被调方前缀里的返回槽，形态是字符串（OP 层整槽拷贝保持 IrValue::Str）。
    if (e.kind == StExprKind::MethodCall) {
        const MethodTarget mt = ResolveMethodCall(*e.a, e.callee, e.pos);
        const StBasicTypeInfo* di = StFindBasic(StClassifyBasic(mt.sig->retType));
        if (di != nullptr && di->isString) return EmitCallExprCommon(e, *mt.sig, mt.prefix);
    }
    Fail(e.pos, "该表达式的结果不是字符串（需要 STRING/CHAR 变量、'字面量'，"
                "或用 TO_STRING 显式转换）");
}

// IEC 那一族返回字符串的函数（CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE）的产码
// 已经在标准函数共享单元里（`EmitSharedBuiltin`，与 IL 共用一份序列），这里只剩
// **非标准**的文本扩展：`AS_HEX`（位数随声明类型）。调用方是 EmitStringExpr，它先问
// 共享单元、没接住的名字才落到这里。
std::string StCodegen::EmitStringCall(const StExpr& e) {
    auto is = [&](const char* k) { return IEquals(e.callee, k); };

    if (is("AS_HEX")) {  // 十六进制文本（位数随声明类型：WORD→4，DWORD→8）
        if (e.args.size() != 1) Fail(e.pos, "AS_HEX 需要 1 个实参（IN）");
        const TypeInfo at = TypeOfExpr(*e.args[0]);
        const StBasicTypeInfo* bi = StFindBasic(StClassifyBasic(at.name));
        if (!bi || bi->bits < 4 || bi->bits % 4 != 0)
            Fail(e.pos, "AS_HEX 的实参必须是整型（当前 '" + at.name + "'）");
        const std::string t = NewTemp();
        Emit(kNumToHex, t, EmitExpr(*e.args[0]), "", IrValue(), bi->bits / 4);
        return t;
    }

    // ---- 扩展库返回字符串的一族（大小写 / 裁剪 / 千分位文本）----
    // 宽窄形态跟着实参走（与 LEFT 同一口径）；"U"/"L"/"R" 模式字经 name3 下传。
    if (is("TOUCASE") || is("TOLCASE") || is("TRIML") || is("TRIMR")) {
        if (e.args.size() != 1) Fail(e.pos, std::string(e.callee) + " 需要 1 个实参（IN）");
        if (!TypeOfExpr(*e.args[0]).IsString())
            Fail(e.pos, std::string(e.callee) + " 的实参必须是字符串");
        const long long aux = ir::PackStrAux(0, TypeOfExpr(*e.args[0]).IsWide());
        const std::string t = NewTemp();
        if (is("TOUCASE"))      Emit(kStrCase, t, EmitStringExpr(*e.args[0]), "U", IrValue(), aux);
        else if (is("TOLCASE")) Emit(kStrCase, t, EmitStringExpr(*e.args[0]), "L", IrValue(), aux);
        else if (is("TRIML"))   Emit(kStrTrim, t, EmitStringExpr(*e.args[0]), "L", IrValue(), aux);
        else                    Emit(kStrTrim, t, EmitStringExpr(*e.args[0]), "R", IrValue(), aux);
        return t;
    }
    if (is("ADDDELIMITER") || is("ADDDELIMITER_LR")) {
        if (e.args.size() != 1) Fail(e.pos, std::string(e.callee) + " 需要 1 个实参（IN : REAL）");
        const std::string t = NewTemp();
        // name3 = "L" 选 LREAL 精度（%.17g），REAL 用 %.9g
        Emit(kStrAddDelim, t, EmitRealOperand(*e.args[0]),
             is("ADDDELIMITER_LR") ? "L" : "", IrValue(), ir::PackStrAux(0, false));
        return t;
    }
    // 文件操作族返回字符串的三个（行读 / 目录列表 / 串值读）
    if (is("__FILE_GETS") || is("__FILE_FIND") || is("__FILE_READ_VAL_S")) {
        if (e.args.size() != 1) Fail(e.pos, std::string(e.callee) + " 需要 1 个实参");
        const long long kind = is("__FILE_READ_VAL_S") ? 2 : 0;
        const std::string t = NewTemp();
        // __FILE_FIND 的实参是路径模式（字符串），另两个是句柄（整数）
        const std::string a =
            is("__FILE_FIND") ? EmitStringExpr(*e.args[0]) : EmitExpr(*e.args[0]);
        Emit(kind == 2 ? kFileReadVal : is("__FILE_GETS") ? kFileGets : kFileFind,
             t, a, "", IrValue(),
             kind == 2 ? ladderapp::ir::PackFileValAux(2, 0)
                       : ir::PackStrAux(0, false));
        return t;
    }
    Fail(e.pos, "内部错误：未知的字符串函数 '" + e.callee + "'");
}

// ---- IEC 61131-3 类型转换函数族 ----

// 名字形如 <Src>_TO_<Dst> 或 ANY_TO_<Dst>。只认一处 "_TO_"，且两端都不能为空。
// 拼法解析在标准函数共享单元里（`st::ParseIecConvName`，ST 与 IL 共用一份），这里只是
// 保持成员函数的旧调用写法。
bool StCodegen::ParseConvName(const std::string& callee, ConvSpec* out) {
    return ParseIecConvName(callee, out);
}

// 该类型名是否"属于标准、但本版本语言范围还没纳入"——用于给出精确原因，
// 而不是笼统的"未知函数"（否则用户无法区分拼错名字与功能未实现）。
//
// 清单已经清空：WSTRING/WCHAR/LSTRING/LTIME/LDATE/LTOD/LDT 全部进了基本类型表，
// 转换族对它们的名字自动生效，所以"属于标准但没纳入"的字符串/时间类型已经没有了。
// 保留这个函数体（而不是删掉调用点）是为了让下一批未纳入的类型有地方挂。
static bool IsPendingType(const std::string& n) {
    (void)n;
    return false;
}

// 把 int64 值规范到目标类型的位表示：按位宽截断，有符号目标再把符号位搬上
// 去后算术右移回补。全部用既有 Op（AND/SHL/SHR）展开，因此不需要运行期宽度表。
std::string StCodegen::NormalizeToInt(const std::string& v,
                                      const StBasicTypeInfo& target) {
    // 序列本身在共享单元（转换族与这里共用一份，两份各写一遍迟早漂移）
    StBuiltinOps o;
    o.newTemp = [this] { return NewTemp(); };
    o.emit = [this](int op, const std::string& n1, const std::string& n2,
                    const std::string& n3, const IrValue& lit, long long aux) {
        return static_cast<long long>(Emit(op, n1, n2, n3, lit, aux));
    };
    return NormalizeIntTo(o, v, target);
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

// `**` 与 EXPT 是同一件事的两种写法，产码只有一份：整段交给标准函数共享单元
// （常量指数判据、逐次乘法的展开、三条错误文案都在 EmitSharedBuiltin 里）。
// 名字在名单上 ⇒ 要么给出结果槽、要么由宿主 fail，不会返回 false 带着空结果往下走。
std::string StCodegen::EmitPower(const StPos& pos, const StExpr& base,
                                 const StExpr& exp) {
    StBuiltinOps ops = MakeBuiltinOps(pos, {&base, &exp});
    std::string r;
    EmitSharedBuiltin("EXPT", 2, ops, r);
    return r;
}

// << >>（IEC 61131-3 第 3 版 §6.6.2）。与 SHL()/SHR() 是同一件事的两种写法，
// 所以这里不重写一遍语义：交给与函数写法同一条 lowering（EmitSharedBuiltin），
// 宽度、类型校验、错误文案全部共用一份。
std::string StCodegen::EmitShiftOp(const StExpr& e) {
    // 移位量为字面量负值：IEC 不允许（N 必须是自然数），在这里点名。
    // 解释器侧是 `& kShiftMask`，-1 会变成"移 63 位"这种看着能跑的结果 ——
    // 比报错糟得多。常量折叠的入口（ParseConstIntBound）不覆盖运算符这一支，
    // 所以判据放在这里。
    long long n = 0;
    if (TryConstInt(*e.b, &n) && n < 0) {
        Fail(e.pos, std::string("移位量不能为负（IEC 要求 N >= 0），收到 ") +
                    std::to_string(n));
    }
    StBuiltinOps ops = MakeBuiltinOps(e.pos, {e.a.get(), e.b.get()});
    std::string r;
    EmitSharedBuiltin(e.bop == StBinaryOp::Shl ? "SHL" : "SHR", 2, ops, r);
    return r;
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


// 转换族的产码只有一份，在标准函数共享单元里（EmitSharedConversion，见 StBuiltins.hpp）：
// 枚举那一支、BCD 的宽度归一化、字符串/日期时间侧、受检转换的常量折叠与运行期陷阱
// 都在那里，判据与文案逐字从本文件的旧实现搬过去。这层只剩两件事：把实参的
// "类型身份/常量/枚举表"答给共享单元（MakeBuiltinOps），以及把 Fail 的行列定位到调用点。
std::string StCodegen::EmitConversion(const StExpr& e, const ConvSpec& convIn) {
    StBuiltinOps ops = MakeBuiltinOps(e);
    std::string r;
    EmitSharedConversion(convIn, e.callee, e.args.size(), ops, r);
    return r;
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
    // 泛型约束随签名走：调用点拿它检查实参类型，StLink 拿它按整数形态注入
    p.generic = d.generic;
    p.strCap = t.IsString() ? t.StrCap() : 0;
    p.hasSub = t.hasSub;
    p.subLo = t.subLo;
    p.subHi = t.subHi;
    // 聚合类别随签名带走：调用点类型校验与 StLink 拷贝/重定址都要它
    if (t.k == TypeInfo::K::Struct)
        p.agg = 1;
    else if (t.k == TypeInfo::K::Array) {
        p.agg = 2;
        p.dims = t.dims;
    }
    return p;
}

// 签名项 -> 可用于赋值检查/存储的 TypeInfo（与 BasicTypeOnly 同一口径：
// 命名类型不带身份，只把声明约束补回去）
StCodegen::TypeInfo StCodegen::FormalType(const StParamInfo& p) {
    if (p.agg == 2) {
        // 定界数组：元素类型按本侧类型表解析（基本/结构体/枚举），维界用签名里的
        TypeInfo t;
        t.k = TypeInfo::K::Array;
        t.dims = p.dims;
        t.strCap = p.strCap;
        t.name = p.type;
        if (types_ != nullptr && types_->HasType(p.type)) {
            const TypeInfo e = ResolveType(p.type, StPos{});
            t.name = e.name;
        }
        return t;
    }
    if (p.agg == 1 && types_ != nullptr && types_->HasType(p.type)) {
        // 命名结构体：解析出成员表，调用点才能做同型校验与逐槽拷贝
        return ResolveType(p.type, StPos{});
    }
    TypeInfo t = BasicTypeOnly(p.type);
    if (p.agg == 1) t.k = TypeInfo::K::Struct;  // 本侧不认识：留名字、不带成员
    if (p.agg == 2) {   // 定界数组：type 是元素类型名，维界在 dims
        t.k = TypeInfo::K::Array;
        t.dims = p.dims;
    }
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
    // 自我访问（方法体/FB 体里的 THIS.x、__self.x、裸成员名）：成员可以是私有的，
    // 所以查的是随编译入口传进来的**完整成员表**，不是 catalog 的公开接口。
    if (!SelfPrefix().empty() && IEquals(instName, SelfPrefix().c_str()) &&
        selfMembers_ != nullptr) {
        for (const StFbMember& m : *selfMembers_)
            if (IEquals(m.name, member.c_str())) {
                *canon = m.name;
                return TypeOfFbMember(m, pos);
            }
        Fail(pos, "类 '" + selfClass_ + "' 没有成员 '." + member + "'");
    }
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
        if (p->agg == 2) {   // 数组成员：元素类型已解析，补回声明维界
            t.k = TypeInfo::K::Array;
            t.dims = p->dims;
        }
        return t;
    }
    return FormalType(*p);
}

// ============================================================================
//  OOP：METHOD / EXTENDS / THIS / SUPER（见 stengine/include/.../StEngine.hpp 的 OOP 段）
// ============================================================================

// StFbMember -> TypeInfo。与 Run 的声明段处理同一条判据（指针/数组/结构体/FB 实例/
// 基本类型/命名类型），只是数据来自公共头的 StFbMember。
StCodegen::TypeInfo StCodegen::TypeOfFbMember(const StFbMember& m, const StPos& pos) {
    const StPos p = pos.line != 0 ? pos : StPos{m.line, m.col};
    if (m.isPointer || m.isReference) {
        TypeInfo pt;
        pt.k = TypeInfo::K::Pointer;
        pt.isRef = m.isReference;
        const TypeInfo target = ResolveType(m.type, p);
        pt.name = target.name;
        pt.strCap = m.strLen;
        pt.ptrDepth = m.ptrDepth;
        pt.dims = m.dims;   // POINTER TO ARRAY[..] OF T：指向数组的维度
        return pt;
    }
    // 成员类型是一个 **FB**：实例状态槽是 <实例>_<成员>_<成员成员>，链上还能再折
    if (const StPouSignature* nested = FindCallee(m.type);
        nested != nullptr && nested->kind == StPouKind::FunctionBlock) {
        TypeInfo t;
        t.k = TypeInfo::K::FbInstance;
        t.name = nested->name;
        return t;
    }
    if (!m.dims.empty()) {
        TypeInfo t;
        t.k = TypeInfo::K::Array;
        t.dims = m.dims;
        t.strCap = m.strLen;
        // 元素类型：基本类型/本侧认识的命名类型按类型表解析出规范名；解析不出
        // （被调 FB 私有的 TYPE）退化成原文，与 FormalType 同口径
        if (StIsBasicType(m.type) || (types_ != nullptr && types_->HasType(m.type)))
            t.name = ResolveType(m.type, p).name;
        else
            t.name = m.type;
        return t;
    }
    if ((types_ != nullptr && types_->HasType(m.type)) || StIsBasicType(m.type)) {
        TypeInfo t = ResolveType(m.type, p);
        if (m.strLen != 0) t.strCap = m.strLen;
        if (m.hasSub) {
            t.hasSub = true;
            t.subLo = m.subLo;
            t.subHi = m.subHi;
        }
        return t;
    }
    TypeInfo t;   // 本侧不认识的命名类型：未标注（不猜、也不因此报错）
    t.name = m.type;
    return t;
}

// 正在编译的类（selfClass_）不一定会出现在 catalog 里（方法先于 FB 编译），
// 所以"类 -> 方法表 + 基类名"的映射必须两条路都走。
bool StCodegen::ClassLookup(const std::string& name, ClassView* out) const {
    if (!selfClass_.empty() && IEquals(name, selfClass_.c_str())) {
        out->name = selfClass_;
        out->methods = selfMethods_;
        out->extendsName = selfBase_;
        return true;
    }
    const StPouSignature* s = FindCallee(name);
    if (s == nullptr || s->kind != StPouKind::FunctionBlock) return false;
    out->name = s->name;
    out->methods = &s->methods;
    out->extendsName = s->extendsName;
    return true;
}

StCodegen::MethodTarget StCodegen::ResolveMethodCall(const StExpr& receiver,
                                                     const std::string& method,
                                                     const StPos& pos) {
    std::string recvType;   // 接收者的静态 FB 类型名（方法解析的起点）
    std::string prefix;     // StLink 的 name2（实例前缀）
    const bool isPseudo = receiver.kind == StExprKind::Var && receiver.suffix.empty() &&
                          (IEquals(receiver.name, "THIS") || IEquals(receiver.name, "SUPER"));
    if (isPseudo) {
        const bool isSuper = IEquals(receiver.name, "SUPER");
        if (selfClass_.empty())
            Fail(pos, std::string(isSuper ? "SUPER" : "THIS") +
                          " 只能用在 METHOD 体内或 FB 自己的体里"
                          "（本 POU 不属于任何 FUNCTION_BLOCK）");
        // __self 就是 StLink 的 name2：展开时折回真正的实例前缀（见 StLink 的 selfVar）
        prefix = SelfPrefix();
        if (isSuper) {
            if (selfBase_.empty())
                Fail(pos, "SUPER 只能用在 EXTENDS 了基类的 FB 里（'" + selfClass_ +
                              "' 没有基类）");
            recvType = selfBase_;
        } else {
            recvType = selfClass_;
        }
    } else if (receiver.kind == StExprKind::Var && receiver.suffix.empty()) {
        // 接收者是一个 PROGRAM（Main.Act()）：程序没有实例，方法/动作以空（自身
        // 成员体内则是 __self）前缀调 <程序>_<成员>（programScope 由链接条目携带）。
        const StPouSignature* psig = FindCallee(receiver.name);
        if (psig != nullptr && psig->kind == StPouKind::Program) {
            recvType = psig->name;
            prefix = (!selfClass_.empty() && IEquals(selfClass_, psig->name.c_str()))
                         ? SelfPrefix() : std::string();
            // 落到下方"成员 FUNCTION"回退解析
            const StPouSignature* memberSig = FindCallee(recvType + "_" + method);
            if (memberSig != nullptr && memberSig->kind == StPouKind::Function) {
                MethodTarget mt;
                mt.sig = memberSig;
                mt.prefix = prefix;
                return mt;
            }
            Fail(pos, "PROGRAM '" + recvType + "' 没有动作或方法 '" + method + "'");
        }
        // 接收者：裸实例（inst / THIS 之外的本类成员实例 __self_inner）或常量成员链。
        // **不能直接用 ResolveAccess** —— 它的"整实例不能当值读"守卫会把裸实例判成
        // 用法错误，而方法调用的接收者恰恰就是裸实例本身。
        std::string flat;
        TypeInfo rt = VarType(receiver.name, receiver.pos, &flat);
        if (!rt.IsFbInstance())
            Fail(pos, "'" + flat + "' 是 '" +
                          (rt.name.empty() ? std::string("未标注类型") : rt.name) +
                          "'，不是 FB 实例，不能调用方法");
        recvType = rt.name;
        prefix = flat;
    } else {
        // 接收者：裸实例（inst / THIS 之外的本类成员实例 __self_inner）或常量成员链。
        // **不能直接用 ResolveAccess** —— 它的"整实例不能当值读"守卫会把裸实例判成
        // 用法错误，而方法调用的接收者恰恰就是裸实例本身。
        if (receiver.kind != StExprKind::Var)
            Fail(pos, "方法调用的接收者必须是 FB 实例（裸实例 / 常量成员链 / THIS / SUPER）");
        std::string flat;
        TypeInfo rt = VarType(receiver.name, receiver.pos, &flat);
        for (const StSuffix& sfx : receiver.suffix) {
            if (sfx.kind != StSuffix::Kind::Member)
                Fail(pos, "方法调用的接收者必须是静态路径（不支持下标/位访问/解引用）；"
                          "需要先取到中间变量再调");
            if (!rt.IsFbInstance())
                Fail(pos, "'" + flat + "' 是 '" +
                              (rt.name.empty() ? std::string("未标注类型") : rt.name) +
                              "'，不是 FB 实例，不能调用方法");
            std::string canon;
            rt = FbMemberType(flat, rt, sfx.member, sfx.pos, &canon);
            flat += "_" + canon;
        }
        if (!rt.IsFbInstance())
            Fail(pos, "'" + flat + "' 是 '" +
                          (rt.name.empty() ? std::string("未标注类型") : rt.name) +
                          "'，不是 FB 实例，不能调用方法");
        recvType = rt.name;
        prefix = flat;
    }

    // 沿 EXTENDS 链从**最派生**往基类找：第一个声明了该方法名的类就是本次调用绑定
    // 的实现（OVERRIDE 的兑现点）。链断了（基类没编进来）在这里点名。
    ClassView cur;
    if (!ClassLookup(recvType, &cur))
        FailUnresolved(pos, "FB 类型 '" + recvType + "' 不在可调用 POU 表里"
                            "（被调 FB 必须先编译成功）", recvType);
    for (int depth = 0; depth <= 32; ++depth) {
        if (cur.methods != nullptr) {
            for (const StMethodInfo& m : *cur.methods) {
                if (!IEquals(m.name, method.c_str())) continue;
                if (m.access == StAccess::Private &&
                    (selfClass_.empty() || !IEquals(selfClass_, cur.name.c_str())))
                    Fail(pos, "方法 '" + cur.name + "." + m.name +
                                  "' 为 PRIVATE，只能在所属 FUNCTION_BLOCK 内部调用");
                if (m.access == StAccess::Protected && !IsSelfOrDerivedFrom(cur.name))
                    Fail(pos, "方法 '" + cur.name + "." + m.name +
                                  "' 为 PROTECTED，只能在所属 FUNCTION_BLOCK 或其派生类中调用");
                if (m.isAbstract)
                    Fail(pos, "方法 '" + cur.name + "." + m.name + "' 是 ABSTRACT 且没有具体"
                              "实现（本实现的 OOP 为**静态分派**：调用点按接收者的静态类型"
                              "沿 EXTENDS 链找实现，找不到就编译不过。请在派生类里 "
                              "OVERRIDE 出实现，或把接收者声明成实现了它的派生类）");
                const StPouSignature* impl = FindCallee(m.flatName);
                if (impl == nullptr)
                    FailUnresolved(pos, "方法 '" + m.flatName + "' 的编译产物不在可调用 POU "
                                        "表里（宿主必须把方法当普通 FUNCTION 登记）",
                                   m.flatName);
                MethodTarget mt;
                mt.sig = impl;
                mt.prefix = prefix;
                return mt;
            }
        }
        if (cur.extendsName.empty()) break;
        ClassView up;
        if (!ClassLookup(cur.extendsName, &up)) break;
        cur = up;
    }
    // 动作（以及未进 methods 表的模型方法）：成员 FUNCTION 展平名 <接收者类型>_<名>，
    // 与方法同构（StLink 按 name2 折实例槽）。
    if (const StPouSignature* memberSig = FindCallee(recvType + "_" + method);
        memberSig != nullptr && memberSig->kind == StPouKind::Function) {
        MethodTarget mt;
        mt.sig = memberSig;
        mt.prefix = prefix;
        return mt;
    }
    Fail(pos, "FB '" + recvType + "'（含继承链）没有方法或动作 '" + method + "'"
              "（本实现的 OOP 为静态分派，请检查接收者类型与名字）");
}

// POU 属性查找：沿宿主类型的 EXTENDS 链查 Get/Set 访问器（catalog 里的接口桩
// 或真实编译产物）。成员编译前桩就已登记，所以宿主 POU 自己的体也能解析属性。
StPropertyInfo StCodegen::FindFbProperty(const std::string& fbType,
                                         const std::string& member) const {
    StPropertyInfo result;
    std::string cur = fbType;
    for (int depth = 0; depth <= 32; ++depth) {
        const StPouSignature* owner = FindCallee(cur);
        if (owner == nullptr) break;
        const StPouSignature* g = FindCallee(cur + "_" + member + "_Get");
        const StPouSignature* s = FindCallee(cur + "_" + member + "_Set");
        if (g != nullptr || s != nullptr) {
            result.name = member;
            result.hasGet = g != nullptr;
            result.hasSet = s != nullptr;
            if (g != nullptr) {
                result.type = g->retType;
            } else if (s != nullptr) {
                for (const auto& p : s->varDecls)
                    if (IEquals(p.name, "Value")) { result.type = p.type; break; }
            }
            return result;
        }
        if (owner->extendsName.empty()) break;
        cur = owner->extendsName;
    }
    return result;
}

// 属性读：instFlat.P → 调 <类型>_P_Get（name2=instFlat），返回槽即读出的值。
bool StCodegen::FoldPropertyRead(AccessPath& ap, const std::string& instFlat,
                                 const StSuffix& sfx) {
    const StPropertyInfo pi = FindFbProperty(ap.type.name, sfx.member);
    if (pi.name.empty()) return false;
    if (!pi.hasGet)
        Fail(sfx.pos, "属性 '" + ap.type.name + "." + pi.name +
                          "' 是只写属性（没有 Get 访问器），不能读取");
    const StPouSignature* gs = FindCallee(ap.type.name + "_" + pi.name + "_Get");
    if (gs == nullptr)
        FailUnresolved(sfx.pos, "属性 '" + ap.type.name + "." + pi.name +
                                    "' 的 Get 访问器不在可调用 POU 表里",
                       ap.type.name + "_" + pi.name + "_Get");
    const std::string res = NewTemp();
    EmitStCallOp(sfx.pos, gs->name, instFlat, {{gs->retVar, res}});
    ap.flat = res;
    ap.type = ResolveType(pi.type, sfx.pos);
    return true;
}

// 属性写：inst.P := v → 调 <类型>_P_Set（Value=v 经临时槽，满足 IsIdent 契约）。
bool StCodegen::TryPropertyAssign(const StStmt& s) {
    const StExpr& t = *s.target;
    if (t.kind != StExprKind::Var || t.suffix.empty()) return false;
    if (t.suffix.back().kind != StSuffix::Kind::Member) return false;

    // 解析接收者前缀（最后一段后缀是属性名，不参与折叠）
    std::string flat;
    TypeInfo rt;
    if (IEquals(t.name, "THIS") && !selfClass_.empty()) {
        flat = SelfPrefix();
        rt.k = TypeInfo::K::FbInstance;
        rt.name = selfClass_;
    } else if (const StPouSignature* ps = FindCallee(t.name);
               ps != nullptr && ps->kind == StPouKind::Program) {
        // PROGRAM 接收者：空实例前缀（程序没有实例）
        flat.clear();
        rt.k = TypeInfo::K::FbInstance;
        rt.name = ps->name;
    } else {
        rt = VarType(t.name, t.pos, &flat);
    }
    for (size_t k = 0; k + 1 < t.suffix.size(); ++k) {
        const StSuffix& sfx = t.suffix[k];
        if (sfx.kind != StSuffix::Kind::Member || !rt.IsFbInstance())
            return false;   // 非常规"实例链.属性"形态，交常规路径报错
        std::string canon;
        rt = FbMemberType(flat, rt, sfx.member, sfx.pos, &canon);
        flat += "_" + canon;
    }
    if (!rt.IsFbInstance()) return false;
    const StSuffix& last = t.suffix.back();
    const StPropertyInfo pi = FindFbProperty(rt.name, last.member);
    if (pi.name.empty()) return false;   // 未定义成员：常规路径会点名
    if (!pi.hasSet)
        Fail(last.pos, "属性 '" + rt.name + "." + pi.name +
                           "' 是只读属性（没有 Set 访问器），不能赋值");
    const StPouSignature* ss = FindCallee(rt.name + "_" + pi.name + "_Set");
    if (ss == nullptr)
        FailUnresolved(last.pos, "属性 '" + rt.name + "." + pi.name +
                                     "' 的 Set 访问器不在可调用 POU 表里",
                       rt.name + "_" + pi.name + "_Set");
    const std::string val = NewTemp();
    EmitCopy(val, *s.value, ResolveType(pi.type, last.pos), "Value");
    EmitStCallOp(s.pos, ss->name, flat, {{"Value", val}});
    return true;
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
    // INTERFACE 只有方法签名、没有实现（不产码、无实例、无返回槽）：任何调用形态都
    // 必须点名拒绝。放任它落到下面"按 FUNCTION 调用"的分支上，装载期会在 linkedPous
    // 里查到一个空体条目，静默什么都不做 —— 那是"看着调了、其实没执行"最难查的一类。
    if (sig.kind == StPouKind::Interface)
        Fail(e.pos, "INTERFACE '" + sig.name + "' 只有方法签名、没有实现，不能被调用；"
                        "请声明一个实现了它的 FUNCTION_BLOCK 实例来调用");
    if (sig.kind != StPouKind::Function)
        Fail(e.pos, "FB 调用是语句，不能出现在表达式里：请写成单独一行 " + e.callee +
                        "(IN := …, Q => …); 输出用 '=>' 绑到变量");
    return EmitCallExprCommon(e, sig, std::string());
}

// FUNCTION 表达式调用的共用尾巴（方法调用走同一条，只差实例前缀：FUNCTION 留空
// 让 StLink 给自动序号，方法给接收者的实例名）。
std::string StCodegen::EmitCallExprCommon(const StExpr& e, const StPouSignature& sig,
                                          const std::string& instancePrefix) {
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
        if (sig.varDecls[i].agg != 0)
            // 聚合实参：逐槽拷进临时空间（语句位 EmitPouCall 同口径），StLink 按
            // 聚合计划把临时空间分发到 前缀_形参 的各元素槽
            EmitAggCopy(t, *ordered[i], FormalType(sig.varDecls[i]),
                        sig.varDecls[i].name);
        else
            EmitCopy(t, *ordered[i], FormalType(sig.varDecls[i]), sig.varDecls[i].name);
        pairs.push_back({sig.varDecls[i].name, t});
    }
    const std::string res = NewTemp();
    pairs.push_back({sig.retVar, res});   // 返回值经 post 拷贝落到 res，即表达式值

    EmitStCallOp(e.pos, sig.name, instancePrefix, pairs);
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

// ============================================================================
//                        标准函数 lowering 的唯一一份实现
// 接口与设计理由见公共头 StBuiltins.hpp。这一层**只是搬移**：下面每一段序列都是
// 原来写在 StCodegen::EmitCall 里的那些，判据、Op 选择、错误文案逐字保留，连
// NewTemp / Emit 的**先后顺序**都没动 —— 临时量的编号会进 Op 的名字，调顺序等于
// 改产物（ST 侧的用例是逐槽比对的）。
// 名单与分支必须一一对应：IsSharedBuiltinName 认了却没有分支，名字会一路掉到
// "不支持的函数"，表现是"清单里说支持、用起来说不支持"。
// ============================================================================

// 转换族的名字规格：ST 与 IL 共用这一份拼法解析（`StCodegen::ParseConvName` 就是它
// 的成员函数门面）。判据一条没有新增：与搬移前逐字同一套分支。
bool ParseIecConvName(const std::string& callee, StConvSpec* out) {
    std::string up;
    up.reserve(callee.size());
    for (char c : callee)
        up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    // "__" 前缀是内部辅助函数的命名空间（库内 helper 如 __DATE_TO_DAYS），
    // 不是转换拼法——否则 helper 会被转换族按名字形状劫持（ST/IL 两侧同排）。
    if (up.compare(0, 2, "__") == 0) return false;
    const size_t pos = up.find("_TO_");
    if (pos == std::string::npos) {
        // "TO_<目标>" 是 ANY_TO_<目标> 的通用简写（IEC 只有 <源>_TO_<目标> 与
        // ANY_TO_<目标> 两种拼法，但 TO_STRING/TO_REAL 是各家运行时的普遍写法）。
        // 这里按别名接受，目标类型是否受支持仍由产码侧给出精确报错。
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

bool IsSharedBuiltinName(const std::string& callee) {
    static const char* const kNames[] = {
        "ABS", "SQRT", "MIN", "MAX", "LIMIT", "SEL", "GATE", "MUX",
        "SHL", "SHR", "ROL", "ROR", "TRUNC", "ROUND", "CEIL", "FLOOR",
        "SIN", "COS", "TAN", "ASIN", "ACOS", "ATAN", "EXP", "LN", "LOG",
        "LEN", "FIND", "EXPT",
        // 返回字符串的一族：只在 StBuiltinOps::resultIsString 打开时被认下
        "CONCAT", "LEFT", "RIGHT", "MID", "INSERT", "DELETE", "REPLACE",
    };
    for (const char* nm : kNames)
        if (IEquals(callee, nm)) return true;
    return false;
}

bool EmitSharedBuiltin(const std::string& callee, std::size_t argc, StBuiltinOps& ops,
                       std::string& result) {
    if (!IsSharedBuiltinName(callee)) return false;
    const auto is = [&](const char* k) { return IEquals(callee, k); };
    const std::size_t n = argc;

    // 下面这些短名就是搬移前 EmitCall 里的同名成员调用，换到这一层后都只变成
    // "问宿主"：判据一条没改。
    const auto IsStr = [&](std::size_t i) { return ops.argForm(i) == StBuiltinOps::Str; };
    const auto IsReal = [&](std::size_t i) { return ops.argForm(i) == StBuiltinOps::Real; };
    const auto Slot = [&](std::size_t i, bool str, bool real) {
        return ops.argSlot(i, str ? StBuiltinOps::Str
                                  : real ? StBuiltinOps::Real : StBuiltinOps::Int);
    };
    const auto IntOp = [&](std::size_t i) { return ops.argSlot(i, StBuiltinOps::Int); };
    const auto RealOp = [&](std::size_t i) { return ops.argSlot(i, StBuiltinOps::Real); };
    const auto StrOp = [&](std::size_t i) { return ops.argSlot(i, StBuiltinOps::Str); };
    const auto NewTemp = [&]() { return ops.newTemp(); };
    // 形参默认值与 StCodegen::Emit 一致（`Emit(kEndIf)` 这种只有 Op 的写法要能用）
    const auto Emit = [&](int op, const std::string& a = std::string(),
                          const std::string& b = std::string(),
                          const std::string& c = std::string(),
                          const IrValue& lit = IrValue(),
                          long long aux = 0) -> long long {
        return ops.emit(op, a, b, c, lit, aux);
    };
    // fail 之后一律紧跟 return false：宿主实现按约定是自己抛、不返回；这里不把
    // 正确性压在"不返回"这个假设上（见 StBuiltins.hpp 头注释第 2 条）。
    const auto Bail = [&](const std::string& msg) { ops.fail(msg); return false; };

    // ---- TRUNC / ROUND / CEIL / FLOOR：实型 → 整型（IEC 标准函数）----
    if (is("TRUNC") || is("ROUND") || is("CEIL") || is("FLOOR")) {
        if (n != 1) Bail(callee + " 需要 1 个实参");
        if (!IsReal(0)) Bail(callee + " 的实参必须是 REAL/LREAL");
        const std::string v = RealOp(0);
        result = NewTemp();
        Emit(is("TRUNC") ? kRtoi : is("ROUND") ? kRoundF : is("CEIL") ? kCeil : kFloor,
             result, v);
        return true;
    }

    // ---- 字符串函数中返回整数的两个：LEN / FIND ----
    // （CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE 返回字符串，由
    //  EmitStringExpr 分流；出现在数值语境时 EmitExpr 的守卫先报出来）
    if (is("LEN") || is("FIND")) {
        // FIND 的形参名跟着参考走：matiec 的声明是 VAR_INPUT IN1, IN2
        // （lib/standard_functions.txt:1757），而词法侧登记给命名实参的形参表也是
        // IN1, IN2 —— 原来这条文案写的是"（IN, SUB）"，与它自己接受的形参名不一致。
        if (n != (is("LEN") ? 1u : 2u))
            Bail(is("LEN") ? "LEN 需要 1 个实参（IN）" : "FIND 需要 2 个实参（IN1, IN2）");
        // FIND 的两个实参形态必须一致（否则"位置"这个数没有单位可言）
        if (is("FIND") && IsStr(0) && IsStr(1) && ops.argWide(0) != ops.argWide(1))
            Bail("FIND 的 IN1 与 IN2 形态不符：一个是 STRING/CHAR、另一个是 "
                 "WSTRING/WCHAR（返回的位置没有单位）");
        // 宽串按码点数/定位，窄串按字节（IEC 的 WSTRING LEN 是字符数）
        // 宽串的 aux 只带"宽"这一个标记（容量 0 = 不截断），与 TypeInfo::StrAuxOf
        // 同一算法；这里不能去碰 StCodegen 的私有嵌套类型，所以直接调公共层的
        // ir::PackStrAux —— 打包格式本来就只有 IrModel.hpp 一处定义。
        const long long aux = ir::PackStrAux(0, ops.argWide(0));
        const std::string sv = StrOp(0);
        result = NewTemp();
        if (is("LEN")) {
            Emit(kStrLen, result, sv, "", IrValue(), aux);
            return true;
        }
        Emit(kStrFind, result, sv, StrOp(1), IrValue(), aux);
        return true;
    }

    // ---- 返回字符串的函数族：只在"宿主这一段要的是字符串槽"时才接 ----
    // 序列与文案逐字搬自 StCodegen::EmitStringCall，cat/head/tail 三个辅助就地重写成
    // lambda。**嵌套写法也照搬**（`Cat(Cat(Head(...), b), Tail(...))`）：C++ 不规定实参
    // 求值顺序，而 MSVC 从右往左 —— 把它拆成顺序语句会改变 NewTemp 的编号，等于改产物。
    // 接不住的一律留给调用方：数值上下文里出现 CONCAT 是**类型**错误，得让赋值侧那条
    // 判据说话，不能先给它一个字符串槽把真正的原因盖掉。
    if (ops.resultIsString &&
        (is("CONCAT") || is("LEFT") || is("RIGHT") || is("MID") || is("INSERT") ||
         is("DELETE") || is("REPLACE"))) {
        const auto Cat = [&](const std::string& a, const std::string& b) {
            const std::string t = NewTemp();
            Emit(kStrCat, t, a, b);
            return t;
        };
        const auto Head = [&](const std::string& src, const std::string& cnt,
                              long long aux) {
            const std::string t = NewTemp();
            Emit(kStrLeft, t, src, cnt, IrValue(), aux);
            return t;
        };
        // src 从 1 基位置 p 到末尾。用 RIGHT(src, LEN(src)-p+1) 表达：
        //   p > 长度 → n <= 0 → RIGHT 给空串（IEC 的位置越界语义）
        //   p < 1   → n > 长度 → RIGHT 给整串（位置非法时的宽容侧）
        const auto Tail = [&](const std::string& src, const std::string& pInt,
                              long long aux) {
            const std::string len = NewTemp();
            Emit(kStrLen, len, src, "", IrValue(), aux);
            const std::string m = NewTemp();
            Emit(kSub, m, len, pInt);
            const std::string one = NewTemp();
            Emit(kVarToLit, one, "", "", 1);
            const std::string n2 = NewTemp();
            Emit(kAdd, n2, m, one);
            const std::string t = NewTemp();
            Emit(kStrRight, t, src, n2, IrValue(), aux);
            return t;
        };
        // 字符串实参的宽窄必须一致：混用时"数什么"没有唯一答案（字节 vs 码点），且
        // CONCAT 的一窄一宽会产出半 UTF-8 半原始字节的值。要跨就用
        // STRING_TO_WSTRING / WSTRING_TO_STRING 显式转码。
        // 返回 subject（第一个字符串实参）的 aux：中间临时不截断，只带宽标记。
        const auto StrAux = [&](const char* what) -> long long {
            bool wide = false, narrow = false;
            for (std::size_t i = 0; i < n; ++i) {
                if (!IsStr(i)) continue;   // 长度/位置实参是整数
                if (ops.argWide(i)) wide = true; else narrow = true;
            }
            if (wide && narrow)
                Bail(std::string(what) +
                          " 的实参混用了 STRING/CHAR 与 WSTRING/WCHAR（两种形态"
                          "按字节/按码点不同）。请先用 STRING_TO_WSTRING / "
                          "WSTRING_TO_STRING 显式转码");
            return ir::PackStrAux(0, ops.argWide(0));
        };

        if (is("CONCAT")) {
            if (n == 0)   // matiec lib/standard_functions.txt: "IN 1 .."
                Bail("CONCAT 至少需要 1 个实参（IEC 的可扩展形式）");
            StrAux("CONCAT");
            result = StrOp(0);
            for (std::size_t i = 1; i < n; ++i) result = Cat(result, StrOp(i));
            return true;
        }
        if (is("LEFT") || is("RIGHT")) {
            if (n != 2) Bail(callee + " 需要 2 个实参");
            const long long aux = StrAux(callee.c_str());
            const std::string s = StrOp(0);
            const std::string cnt = IntOp(1);   // 长度：必须是整数表达式
            result = NewTemp();
            Emit(is("LEFT") ? kStrLeft : kStrRight, result, s, cnt, IrValue(), aux);
            return true;
        }
        if (is("MID")) {
            // MID(IN, L, P)：从 P 起取 L 个 = HEAD(TAIL(IN, P), L)
            if (n != 3) Bail(callee + " 需要 3 个实参");
            const long long aux = StrAux("MID");
            const std::string s = StrOp(0);
            const std::string l = IntOp(1);
            const std::string p = IntOp(2);
            result = Head(Tail(s, p, aux), l, aux);
            return true;
        }
        if (is("DELETE")) {
            // DELETE(IN, L, P)：删掉从 P 起的 L 个 = CAT(HEAD(IN, P-1), TAIL(IN, P+L))
            if (n != 3) Bail(callee + " 需要 3 个实参");
            const long long aux = StrAux("DELETE");
            const std::string s = StrOp(0);
            const std::string l = IntOp(1);
            const std::string p = IntOp(2);
            const std::string one = NewTemp();
            Emit(kVarToLit, one, "", "", 1);
            const std::string pm = NewTemp();
            Emit(kSub, pm, p, one);
            const std::string pl = NewTemp();
            Emit(kAdd, pl, p, l);
            result = Cat(Head(s, pm, aux), Tail(s, pl, aux));
            return true;
        }
        if (is("INSERT") || is("REPLACE")) {
            // INSERT(IN1, IN2, P)   ：IEC 61131-3 把 IN2 插到 IN1 第 P 个字符之后（P=0 插串首）
            // REPLACE(IN1, IN2, L, P)：把 IN1 从 P 起的 L 个字符换成 IN2
            if (is("INSERT")) {
                if (n != 3) Bail("INSERT 需要 3 个实参（IN1, IN2, P）");
                const long long aux = StrAux("INSERT");
                const std::string a = StrOp(0);
                const std::string b = StrOp(1);
                const std::string p = IntOp(2);
                const std::string one = NewTemp();
                Emit(kVarToLit, one, "", "", 1);
                const std::string p1 = NewTemp();
                Emit(kAdd, p1, p, one);
                result = Cat(Cat(Head(a, p, aux), b), Tail(a, p1, aux));
                return true;
            }
            if (n != 4) Bail("REPLACE 需要 4 个实参（IN1, IN2, L, P）");
            const long long aux = StrAux("REPLACE");
            const std::string a = StrOp(0);
            const std::string b = StrOp(1);
            const std::string l = IntOp(2);
            const std::string p = IntOp(3);
            const std::string one = NewTemp();
            Emit(kVarToLit, one, "", "", 1);
            const std::string pm = NewTemp();
            Emit(kSub, pm, p, one);
            const std::string pl = NewTemp();
            Emit(kAdd, pl, p, l);
            result = Cat(Cat(Head(a, pm, aux), b), Tail(a, pl, aux));
            return true;
        }
    }

    // ---- 位移函数：IR 早有 Op(20-23) ----
    // 四个函数的**声明位宽 = 第一实参的声明位宽**，经 literal 下传（解释器按 64 位
    // 存储槽算会把窄类型的高位丢掉/多留，宽度必须在 Op 里）。IEC 61131-3 规定这族
    // 函数作用在 ANY_BIT 上、结果类型 = 操作数类型，所以 SHL/SHR 与 ROL/ROR 同口径。
    // 此前只有 ROL/ROR 带了宽度，SHL/SHR 一直是 64 位槽语义：`w := SHL(w,1)` 在
    // WORD 上会一路涨到 2^16 以上而不是回绕。宽度判不出（0/非位串整型）按解释器
    // 缺省 64 位存储宽度，保持旧行为。
    if (is("SHL") || is("SHR") || is("ROL") || is("ROR")) {
        if (n != 2) Bail(callee + " 需要 2 个实参（IN, N）");
        if (IsReal(0) || IsReal(1)) Bail(callee + " 仅适用于位串/整型");
        // 移位量为字面量负值：与运算符形态（EmitShiftOp）同一条点名。解释器侧是
        // `& kShiftMask`，-1 会变成"移 63 位"这种看着能跑的结果 —— 比报错糟得多。
        long long sh = 0;
        if (ops.constInt && ops.constInt(1, &sh) && sh < 0)
            Bail(callee + " 的移位量不能为负（IEC 要求 N >= 0），收到 " +
                 std::to_string(sh));
        result = NewTemp();
        long long width = 0;
        if (ops.argType) {
            const StBasicTypeInfo* bi = StFindBasic(ops.argType(0).basic);
            if (bi != nullptr && !bi->isReal && !bi->isString && bi->bits > 1)
                width = bi->bits;
        }
        Emit(is("SHL") ? kShl : is("SHR") ? kShr : is("ROL") ? kRol : kRor,
             result, IntOp(0), IntOp(1), IrValue(width));
        return true;
    }

    // ---- 选择函数 SEL / GATE / MUX（IEC 61131-3 标准函数）----
    // 三者都是 generic 函数，ANY_STRING 同样在覆盖范围内（字符串槽必须走
    // OP_STR_ASSIGN，落到整数拷贝上会把槽写成 0）。
    if (is("SEL")) {
        if (n != 3) Bail("SEL 需要 3 个实参（G, IN0, IN1）");
        ops.requireBool(0, "SEL 的选择输入 G");
        const bool str = IsStr(1) || IsStr(2);
        if (str && !(IsStr(1) && IsStr(2)))
            Bail("SEL 的两个候选值必须同为字符串或同为数值");
        const bool real = !str && (IsReal(1) || IsReal(2));
        const std::string g = IntOp(0);
        const std::string i0 = Slot(1, str, real);
        const std::string i1 = Slot(2, str, real);
        result = NewTemp();
        Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, result, i0);
        Emit(kIfBitSet, g);                       // G 非零 → 取 IN1
        Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, result, i1);
        Emit(kEndIf);
        return true;
    }
    if (is("GATE")) {
        // GATE(G, IN) = G ? IN : 0。标准里 GATE 是带 ENO 的功能块，这里按
        // 纯函数实现（无状态可省略）；DEPTH 需要跨调用状态，未实现。
        if (n != 2) Bail("GATE 需要 2 个实参（G, IN）");
        ops.requireBool(0, "GATE 的选择输入 G");
        const bool str = IsStr(1);
        const bool real = !str && IsReal(1);
        const std::string g = IntOp(0);
        const std::string gateIn = Slot(1, str, real);
        result = NewTemp();
        if (str)       Emit(kStrLit, result, "", "", IrValue::FromStr(std::string()));
        else if (real) Emit(kFVarToLit, result, "", "", IrValue::FromReal(0.0));
        else           Emit(kVarToLit, result, "", "", 0);
        Emit(kIfBitSet, g);
        Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, result, gateIn);
        Emit(kEndIf);
        return true;
    }
    if (is("MUX")) {
        if (n < 2)   // matiec: "K : INT; IN 0 .." → K + 至少一个候选
            Bail("MUX 至少需要 2 个实参（K, IN0[, IN1, ...]）");
        bool str = false, real = false;
        for (std::size_t i = 1; i < n; ++i) {
            if (IsStr(i)) str = true;
            else if (IsReal(i)) real = true;
        }
        if (str && real) Bail("MUX 的候选值必须同为字符串或同为数值");
        const std::string k = IntOp(0);
        result = NewTemp();
        Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, result, Slot(1, str, real));
        for (std::size_t i = 2; i < n; ++i) {
            std::string lit = NewTemp();
            Emit(kVarToLit, lit, "", "", static_cast<long long>(i - 1));
            Emit(kIfEqVar, k, lit);               // K == i-1 → 取 INi
            Emit(str ? kStrAssign : real ? kFVarToVar : kVarToVar, result,
                 Slot(i, str, real));
            Emit(kEndIf);
        }
        return true;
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
            if (n != 1) Bail(callee + " 需要 1 个实参");
            result = NewTemp();
            Emit(fop, result, RealOp(0));         // 整型实参隐式加宽
            return true;
        }
    }

    if (is("ABS") || is("SQRT")) {
        if (n != 1) Bail(is("ABS") ? "ABS 需要 1 个实参" : "SQRT 需要 1 个实参");
        const bool real = IsReal(0);
        const std::string v = real ? RealOp(0) : IntOp(0);
        result = NewTemp();
        if (is("SQRT")) {
            Emit(real ? kFsqrt : kIsqrt, result, v);
            return true;
        }
        if (real) {
            Emit(kFabs, result, v);
            return true;
        }
        // ABS：t := 0; IF v < 0 THEN t := 0 - v ELSE t := v END_IF
        const std::string z = NewTemp();
        Emit(kVarToLit, result, "", "", 0);
        Emit(kIfLesLit, v, "", "", 0);
        Emit(kVarToLit, z, "", "", 0);
        Emit(kSub, result, z, v);
        Emit(kElse);
        Emit(kVarToVar, result, v);
        Emit(kEndIf);
        return true;
    }

    // ---- EXPT / `**`：整数幂展开成逐次乘法，浮点幂发一条 OP_FPOW ----
    // 参考的 `**` 只有实型版本（iec2c 实测 `2 ** 3` 报 "Data type mismatch for '**'
    // expression"，`2.0 ** k` 过），所以这里的整数幂是**有意超出参考**的扩展：只对
    // **编译期常量**指数放开 —— 产物是一段直线序列，非常量指数就得在 IR 里做变长循环。
    if (is("EXPT")) {
        if (n != 2) Bail("EXPT 需要 2 个实参（IN1, IN2）");
        if (IsReal(0) || IsReal(1)) {
            result = NewTemp();
            Emit(kFPow, result, RealOp(0), RealOp(1));
            return true;
        }
        long long k = 0;
        if (!ops.constInt(1, &k))
            Bail("整数幂目前只支持常量指数（非常量指数请把操作数写成 REAL）");
        if (k < 0)
            Bail("整数幂的指数不能为负（负指数属 REAL 域，请把操作数写成 REAL）");
        if (k > 64)
            Bail("整数幂的常量指数过大（展开为逐次乘法，上限 64；"
                 "大指数请把操作数写成 REAL 用浮点幂）");
        const std::string b = IntOp(0);
        result = NewTemp();
        Emit(kVarToLit, result, "", "", 1);          // k == 0 → 1
        for (long long i = 0; i < k; ++i) Emit(kMul, result, result, b);
        return true;
    }

    if (is("MIN") || is("MAX")) {
        if (n == 0)
            Bail(std::string(is("MIN") ? "MIN" : "MAX") +
                 " 至少需要 1 个实参（matiec 的 \"IN 1 ..\"）");
        // matiec 的库里 MIN/MAX 另有 STRING 重载（lib/standard_functions.txt），
        // 按字典序取最值；累加器同样是新建临时量（同下整数/实数路径）。
        if (IsStr(0)) {
            for (std::size_t i = 0; i < n; ++i)
                if (!IsStr(i))
                    { ops.failArg(i, std::string(is("MIN") ? "MIN" : "MAX") +
                                       " 的实参必须同为字符串或同为数值"); return false; }
            result = NewTemp();
            Emit(kStrAssign, result, StrOp(0));
            for (std::size_t i = 1; i < n; ++i) {
                const std::string r = StrOp(i);
                // 只有 IF_STR_LESS：MIN 判 r < t，MAX 判 t < r
                std::string bit = NewTemp();
                Emit(kClearBit, bit);
                if (is("MIN")) Emit(kIfStrLt, r, result);
                else           Emit(kIfStrLt, result, r);
                Emit(kSetBit, bit);
                Emit(kEndIf);
                const long long j = Emit(kJmpIfBitClear, bit);
                Emit(kStrAssign, result, r);
                ops.fixup(j, ops.here());
            }
            return true;
        }
        const bool real = [&] {
            for (std::size_t i = 0; i < n; ++i)
                if (IsReal(i)) return true;
            return false;
        }();
        // 累加器必须是新建临时量：IntOp(变量) 返回的是变量本身的槽名，
        // 直接拿它当结果写会把第一个实参改掉（MIN(a, b) 静默改写 a）。
        result = NewTemp();
        Emit(real ? kFVarToVar : kVarToVar, result, real ? RealOp(0) : IntOp(0));
        for (std::size_t i = 1; i < n; ++i) {
            const std::string r = real ? RealOp(i) : IntOp(i);
            // bit := (r < t)（MIN）或 (r > t)（MAX）——经 IF 组产生 0/1
            std::string bit = NewTemp();
            Emit(kClearBit, bit);
            const int cmp = real ? kFIfGrtVar : kIfGrtVar;
            if (is("MIN")) Emit(cmp, result, r);   // t > r ⇔ r < t
            else           Emit(cmp, r, result);
            Emit(kSetBit, bit);
            Emit(kEndIf);
            // bit 置位 = 需要替换 → 未置位时跳过拷贝（JMP_IF_BIT_CLEAR）
            const long long j = Emit(kJmpIfBitClear, bit);
            Emit(real ? kFVarToVar : kVarToVar, result, r);
            ops.fixup(j, ops.here());
        }
        return true;
    }
    if (is("LIMIT")) {
        if (n != 3) Bail("LIMIT 需要 3 个实参（MIN, IN, MAX）");
        const bool real = IsReal(0) || IsReal(1) || IsReal(2);
        const std::string mn = real ? RealOp(0) : IntOp(0);
        const std::string in = real ? RealOp(1) : IntOp(1);
        const std::string mx = real ? RealOp(2) : IntOp(2);
        result = NewTemp();
        Emit(real ? kFVarToVar : kVarToVar, result, in);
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
            const long long j = Emit(kJmpIfBitClear, bit);
            Emit(real ? kFVarToVar : kVarToVar, result, dir == 0 ? mn : mx);
            ops.fixup(j, ops.here());
        }
        return true;
    }

    // 名单里有、这里没有分支：宁可让调用方继续走它自己的路径去报"不支持的函数"，
    // 也不静默产一段空码（那才是最难查的）。
    return false;
}

// 把整数槽规范到目标类型的位表示（唯一一份序列）：按位宽截断，有符号目标再补
// 符号位。符号回补只用逻辑 Op 组合——运行期的 OP_SHR 是逻辑右移（IEC 的 SHR
// 本就定义在无符号域，见 irvm），旧的"左移再算术右移"写法在逻辑移位下失效
// （SINT_TO_INT(-56) 会得到 200）。序列：截断值 t → 取符号位并右移到位（0/1）
// → 0 - (0/1) 得 0/-1 全宽掩码 → 与高位掩码相与 → OR 回 t。全部用既有 Op 展开，
// 不需要运行期宽度表。
std::string NormalizeIntTo(StBuiltinOps& ops, const std::string& v,
                           const StBasicTypeInfo& target) {
    const int bits = target.bits;
    if (bits >= 64) return v;  // int64 已是完整宽度
    std::string m = ops.newTemp();
    ops.emit(kVarToLit, m, "", "", (1LL << bits) - 1, 0);
    std::string t = ops.newTemp();
    ops.emit(kAnd, t, v, m, IrValue(), 0);
    if (target.isUnsigned) return t;
    std::string sb = ops.newTemp();
    ops.emit(kVarToLit, sb, "", "", 1LL << (bits - 1), 0);
    std::string s = ops.newTemp();
    ops.emit(kAnd, s, t, sb, IrValue(), 0);
    std::string sh = ops.newTemp();
    ops.emit(kVarToLit, sh, "", "", bits - 1, 0);
    std::string bit = ops.newTemp();
    ops.emit(kShr, bit, s, sh, IrValue(), 0);   // 操作数只剩符号位，逻辑右移即 0/1
    std::string zero = ops.newTemp();
    ops.emit(kVarToLit, zero, "", "", 0, 0);
    std::string neg = ops.newTemp();
    ops.emit(kSub, neg, zero, bit, IrValue(), 0);   // 0 - (0/1) = 0 / -1
    std::string hi = ops.newTemp();
    ops.emit(kVarToLit, hi, "", "", ~((1LL << bits) - 1), 0);
    std::string ext = ops.newTemp();
    ops.emit(kAnd, ext, neg, hi, IrValue(), 0);
    std::string r = ops.newTemp();
    ops.emit(kOr, r, t, ext, IrValue(), 0);
    return r;
}

// 常量值对目标基本类型的越界判据（唯一一份文案）。子范围不在这里 —— 那是宿主声明上
// 更紧的约束，ST 侧先判完再调到这里。
std::string ConstRangeText(const StBasicTypeInfo& info, long long v,
                           const std::string& what, bool asBitPattern) {
    if (info.id == StBasicType::Bool) {
        if (v != 0 && v != 1)
            return what + " 是 BOOL，只能取 0/1（TRUE/FALSE），收到 " +
                   std::to_string(v);
        return std::string();
    }
    if (info.isReal || info.isString) return std::string();
    const std::string tv = info.name;
    const int bits = info.bits;
    // 位串字面量（16#…/2#…/8#…）按位模式赋给同宽类型，因此一律用无符号上界；
    // 否则 16#FFFFFFFF 赋给 DINT 会被"有符号范围"误拒
    const bool unsignedCheck = info.isUnsigned || asBitPattern;
    if (unsignedCheck) {
        if (!asBitPattern && v < 0)
            return what + " 是无符号类型 " + tv + "，不能赋负数 " + std::to_string(v);
        // 64 位无符号的上界超出 long long，只能靠字面量解析阶段拦
        if (bits < 64 && (v < 0 || v > (1LL << bits) - 1))
            return what + " 是 " + tv + "，常量 " + std::to_string(v) +
                   " 超出范围 0.." + std::to_string((1LL << bits) - 1);
        return std::string();
    }
    if (bits < 64) {
        const long long lo = -(1LL << (bits - 1)), hi = (1LL << (bits - 1)) - 1;
        if (v < lo || v > hi)
            return what + " 是 " + tv + "，常量 " + std::to_string(v) +
                   " 超出范围 " + std::to_string(lo) + ".." + std::to_string(hi);
    }
    return std::string();
}

// 转换族（`<Src>_TO_<Dst>` / `ANY_TO_<Dst>` / `TO_<Dst>`，含 BCD 那一组与枚举那一支）
// 的唯一一份产码。序列、判据、错误文案逐字搬自 StCodegen::EmitConversion 与
// StCodegen::EmitEnumConversion，`NewTemp`/`Emit` 的先后顺序没动（临时量编号会进 Op
// 的名字）。宿主只答四件事：实参的类型身份（argType）、是不是常量（constInt/
// constReal）、这个名字是不是枚举（enumShape）、把 Op 发进我自己的缓冲（emit）。
// 转换名的结果类型名。BCD 的**编码**形式（`<BIN>_TO_BCD` / `<BIN>_TO_BCD_<BITS>`）
// 结果是位串侧那个类型，不是名字里写的 BCD —— 这一条 ST 的表达式类型推断与 IL 的
// 累加器形态都要用，各算一遍就会出现"同一条转换在两种语言里结果类型不同"。
std::string IecConvTargetName(const StConvSpec& spec) {
    BcdForm bf;
    if (MatchBcdForm(spec.srcName, spec.dstName, &bf) && bf.encode) return bf.bitsName;
    return spec.dstName;
}

bool EmitSharedConversion(const StConvSpec& specIn, const std::string& fn,
                          std::size_t argc, StBuiltinOps& ops, std::string& result) {
    const auto Bail = [&](const std::string& msg) { ops.fail(msg); return false; };
    if (argc != 1) return Bail(fn + " 需要 1 个实参");
    const auto NewTemp = [&] { return ops.newTemp(); };
    const auto Emit = [&](int op, const std::string& a = std::string(),
                          const std::string& b = std::string(),
                          const std::string& c = std::string(),
                          const IrValue& lit = IrValue(),
                          long long aux = 0) -> long long {
        return ops.emit(op, a, b, c, lit, aux);
    };
    const auto IsStr = [&] { return ops.argForm(0) == StBuiltinOps::Str; };
    const auto IsReal = [&] { return ops.argForm(0) == StBuiltinOps::Real; };
    const auto IntOp = [&] { return ops.argSlot(0, StBuiltinOps::Int); };
    const auto RealOp = [&] { return ops.argSlot(0, StBuiltinOps::Real); };
    const auto StrOp = [&] { return ops.argSlot(0, StBuiltinOps::Str); };
    // 实参的类型身份（搬移前就是 TypeOfExpr(arg) 的那三个访问：.name / .Basic() /
    // .IsString() / .IsWide()，现在都只问宿主）
    const StArgType at = ops.argType(0);
    const auto EnumOf = [&](const std::string& n, StEnumShape* s) {
        return !n.empty() && ops.enumShape(n, s);
    };

    // ---- 枚举转换族（一侧是用户枚举类型名，不进基本类型表）----
    StEnumShape srcEn, dstEn;
    const bool srcEnum = StClassifyBasic(specIn.srcName) == StBasicType::Unknown &&
                         EnumOf(specIn.srcName, &srcEn);
    const bool dstEnum = StClassifyBasic(specIn.dstName) == StBasicType::Unknown &&
                         EnumOf(specIn.dstName, &dstEn);
    if (srcEnum || dstEnum) {
        const StEnumShape& en = srcEnum ? srcEn : dstEn;
        const std::string other = srcEnum ? specIn.dstName : specIn.srcName;
        // IEC 只定义"枚举 ↔ 整数/字符串"，枚举之间没有转换（参考也不生成这一组）
        if (srcEnum && dstEnum)
            return Bail(fn + "：枚举 '" + srcEn.canonName + "' 与 '" + dstEn.canonName +
                            "' 之间没有转换（请写 Mode_TO_INT 再 INT_TO_Color）");
        if (specIn.anySrc && dstEnum)
            return Bail(fn + "：转成枚举 '" + dstEn.canonName + "' 必须写明源类型（"
                            + "INT_TO_" + specIn.dstName + " / STRING_TO_" +
                            specIn.dstName + "）");
        const StBasicTypeInfo* oi = StFindBasic(StClassifyBasic(other));
        if (oi == nullptr)
            return Bail(fn + "：枚举 '" + en.canonName + "' 只能与整数或字符串互转（'" +
                            other + "' 不是 IEC 61131-3 基本类型）");
        const bool toStr = oi->isString;
        if (!toStr && (oi->isReal || oi->id == StBasicType::Bool ||
                       StIsTimeFamily(oi->id)))
            return Bail(fn + "：'" + other + "' 不是整数，枚举只能与整数或字符串互转");

        // 实参类型一致性：枚举侧要求"同一个枚举"（按声明处的规范名比，别名算同一个）；
        // 整数/字符串侧与普通转换同口径（未标注的字面量放行）
        if (srcEnum) {
            StEnumShape argEn;
            if (!EnumOf(at.name, &argEn) || !IEquals(argEn.canonName, en.canonName.c_str()))
                return Bail(fn + " 的实参类型应为枚举 '" + en.canonName + "'，实际为 '" +
                                (at.name.empty() ? std::string("未标注") : at.name) + "'");
        } else if (!specIn.anySrc && at.basic != StBasicType::Unknown &&
                   at.basic != StClassifyBasic(other)) {
            return Bail(fn + " 的实参类型应为 " + other + "，实际为 '" + at.name + "'");
        }

        std::string avail;
        for (const auto& [vn, v] : en.values)
            avail += (avail.empty() ? std::string() : ", ") + vn;
        // 命中位仍为 0 → 没有任何枚举值匹配上：告警一次并停止本段（参考在同处写
        // ENO := FALSE，运行期 ENO 通道见审计 §19.4）
        const auto emitMissTrap = [&](const std::string& hit) {
            const std::string zero = NewTemp();
            Emit(kVarToLit, zero, "", "", 0);
            Emit(kIfEqVar, hit, zero);
            Emit(kTrapEnum, fn + "：值不属于枚举 '" + en.canonName + "'（取值：" +
                                avail + "），停止执行本段");
            Emit(kEndIf);
        };

        // <E>_TO_<INT>：枚举的存储值就是它的整数取值，所以是恒等转换，只做目标宽度
        // 规范化。参考给的是"在列表中的位置"（同文件 printEnumToInteger），显式初值时
        // 两者不等 —— 我们按 IEC 的"枚举常量值"走，见审计 §19.6。
        if (srcEnum && !toStr) {
            result = NormalizeIntTo(ops, IntOp(), *oi);
            return true;
        }

        const long long aux = ir::PackStrAux(0, oi->isWide);
        if (srcEnum) {
            // <E>_TO_STRING：文本形态用 IEC 字面量的写法 'COLOR#RED'（与参考同）
            const std::string v = IntOp();
            const std::string t = NewTemp();
            Emit(kStrLit, t, "", "", IrValue::FromStr(""), aux);
            const std::string hit = NewTemp();
            Emit(kVarToLit, hit, "", "", 0);
            for (const auto& [vn, val] : en.values) {
                const std::string tv = NewTemp();
                Emit(kVarToLit, tv, "", "", val);
                Emit(kIfEqVar, v, tv);
                Emit(kStrLit, t, "", "", IrValue::FromStr(en.canonName + "#" + vn), aux);
                Emit(kVarToLit, hit, "", "", 1);
                Emit(kEndIf);
            }
            emitMissTrap(hit);
            result = t;
            return true;
        }

        if (toStr) {
            // STRING_TO_<E>：参考只认裸值名（'RED'），而它自己生成的 <E>_TO_STRING 给出
            // 的是限定名（'COLOR#RED'），两者不能往返。这里两种形态都认，把参考的这处
            // 不自洽补齐。
            const std::string s = StrOp();
            const std::string res = NewTemp();
            const std::string hit = NewTemp();
            Emit(kVarToLit, res, "", "", en.values.front().second);
            Emit(kVarToLit, hit, "", "", 0);
            for (const auto& [vn, val] : en.values) {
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
            result = res;
            return true;
        }

        // <INT>_TO_<E>：先判取值集合是否连续（无显式初值时就是 0..n-1）
        const std::string v = IntOp();
        long long lo = en.values.front().second, hi = lo;
        bool distinct = true;
        std::set<long long> seen;
        for (const auto& [vn, val] : en.values) {
            if (val < lo) lo = val;
            if (val > hi) hi = val;
            if (seen.insert(val).second == false) distinct = false;
        }
        const bool contiguous =
            distinct && hi - lo + 1 == static_cast<long long>(en.values.size());
        const bool checkedE = !specIn.anySrc;
        long long ci = 0;
        if (contiguous && checkedE && ops.constInt(0, &ci) && (ci < lo || ci > hi))
            return Bail(fn + "：常量 " + std::to_string(ci) + " 不属于枚举 '" +
                            en.canonName + "'（取值 " + std::to_string(lo) + ".." +
                            std::to_string(hi) + "）");
        if (contiguous) {
            // 连续集合：一条范围陷阱即可，与子界变量共用 OP_TRAP_RANGE 通道
            Emit(kTrapRange, v, en.canonName, "", IrValue(lo), hi);
            result = v;
            return true;
        }
        // 不连续（写了显式初值）：逐个比较，命中才收下
        const std::string res = NewTemp();
        const std::string hit = NewTemp();
        Emit(kVarToLit, res, "", "", en.values.front().second);
        Emit(kVarToLit, hit, "", "", 0);
        for (const auto& [vn, val] : en.values) {
            const std::string tv = NewTemp();
            Emit(kVarToLit, tv, "", "", val);
            Emit(kIfEqVar, v, tv);
            Emit(kVarToVar, res, v);
            Emit(kVarToLit, hit, "", "", 1);
            Emit(kEndIf);
        }
        emitMissTrap(hit);
        result = res;
        return true;
    }

    // ---- BCD 拼法先归一化：位串侧名字剥回 BYTE/WORD/DWORD/LWORD 才能进类型表 ----
    BcdForm bf;
    const bool bcd = MatchBcdForm(specIn.srcName, specIn.dstName, &bf);
    StConvSpec spec = specIn;
    if (bcd) {
        std::string bits = bf.bitsName;
        if (bits.empty() && !bf.encode) {
            // 解码简写 BCD_TO_<BIN>：位串宽度只能从实参看（参考靠重载定这一维）
            const StBasicTypeInfo* a = StFindBasic(at.basic);
            if (a != nullptr && IsBitStringId(a->id)) bits = a->name;
            long long ci = 0;
            if (bits.empty() && ops.constInt(0, &ci) && ci >= 0) {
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
            return Bail(fn + "：无法确定 BCD 侧的位串类型，请把两侧都写明"
                            "（编码如 USINT_TO_BCD_WORD，解码如 WORD_BCD_TO_USINT）");
        if (!IsBitStringId(StClassifyBasic(bits)))
            return Bail(fn + "：BCD 侧只能是位串类型（BYTE/WORD/DWORD/LWORD），'"
                            + bits + "' 不是");
        if (bf.encode) spec.dstName = bits; else spec.srcName = bits;
    }
    const StBasicType db = StClassifyBasic(spec.dstName);
    const StBasicType sb =
        spec.anySrc ? StBasicType::Unknown : StClassifyBasic(spec.srcName);
    const auto unknownSide = [&](const std::string& n, const char* role) -> std::string {
        return IsPendingType(n)
            ? fn + "：" + role + "类型 '" + n + "' 尚未纳入本版本语言范围（阶段 1 第 4/5 项）"
            : fn + "：" + role + "类型 '" + n + "' 不是 IEC 61131-3 基本类型";
    };
    if (db == StBasicType::Unknown) return Bail(unknownSide(spec.dstName, "目标"));
    if (!spec.anySrc && sb == StBasicType::Unknown)
        return Bail(unknownSide(spec.srcName, "源"));
    const StBasicTypeInfo* di = StFindBasic(db);

    // 具名形式（如 WORD_TO_BYTE）要求实参声明类型与名字一致；ANY_TO_ 接受任意。
    // 实参是字面量时无类型标注（at.basic==Unknown），按 ANY 处理放行。
    if (!spec.anySrc && at.basic != StBasicType::Unknown && at.basic != sb)
        return Bail(fn + " 的实参类型应为 " + spec.srcName + "，实际为 '" + at.name + "'");

    const bool checked = !spec.anySrc;  // 具名形式越界是错误；ANY_TO_ 的截断是合法语义
    const auto rangeMsg = [&](long long v) {
        return ConstRangeText(*di, v, fn + " 的实参", false);
    };

    // BCD 的另一侧必须是数字：日期时间虽然用 int64 存但是"时间"，实型/字符串/BOOL
    // 更没有十进制半字节的表示（ANY_TO_BCD_x 的 ANY 侧留给实参检查）
    if (bcd) {
        const StBasicTypeInfo* bin = StFindBasic(bf.encode ? sb : db);
        if (bin != nullptr && !IsBcdBinarySide(*bin))
            return Bail(fn + "：'" + (bf.encode ? spec.srcName : spec.dstName) +
                            "' 没有 BCD 表示（BCD 两侧都得是整数或位串类型）");
    }

    // ---- 字符串侧（必须在数值侧之前分派：字符串槽不能走整数/浮点 Op）----
    const bool srcStr = IsStr();
    if (di->isString) {
        if (srcStr) {  // 字符串族内部：同形态整槽拷贝，跨形态必须转码
            const std::string v = StrOp();
            const std::string t = NewTemp();
            const bool dstWide = di->isWide, srcWide = ops.argWide(0);
            if (dstWide == srcWide) {
                // CHAR→STRING、WCHAR→WSTRING 这类：值就是字符序列，长度由目标容量收
                Emit(kStrAssign, t, v, "", IrValue(), ir::PackStrAux(0, dstWide));
            } else if (dstWide) {
                Emit(kStrToWStr, t, v);      // STRING(Latin-1 字节) → WSTRING(UTF-8)
            } else {
                Emit(kWStrToStr, t, v);      // WSTRING(UTF-8) → STRING(Latin-1)
            }
            result = t;
            return true;
        }
        if (StIsTimeFamily(at.basic)) {
            // TIME/DATE/TOD/DT → 文本：文本形态就是 IEC 字面量的"体"，与词法层
            // 折叠字面量用的同一份换算（common/TimeText），所以往返自洽
            const std::string t = NewTemp();
            Emit(kTimeFormat, t, IntOp(), "", IrValue(), TimeKindAux(at.basic));
            result = t;
            return true;
        }
        const long long dstAux = ir::PackStrAux(0, di->isWide);
        if (at.basic == StBasicType::Bool) {
            // BOOL_TO_STRING 给 'TRUE'/'FALSE'（IEC 约定），而不是数值 1/0
            const std::string v = IntOp();
            const std::string t = NewTemp();
            Emit(kStrLit, t, "", "", IrValue::FromStr("FALSE"), dstAux);
            Emit(kIfBitSet, v);
            Emit(kStrLit, t, "", "", IrValue::FromStr("TRUE"), dstAux);
            Emit(kEndIf);
            result = t;
            return true;
        }
        const std::string t = NewTemp();
        if (IsReal()) {
            Emit(kStrFromReal, t, RealOp(), "", IrValue(), dstAux);
            result = t;
            return true;
        }
        Emit(kStrFromInt, t, IntOp(), "", IrValue(), dstAux);
        result = t;
        return true;
    }
    if (srcStr) {
        if (StIsTimeFamily(db)) {
            // 文本 → TIME/DATE/TOD/DT：可写 "T#1s" 也可写 "1s"（前缀与函数名不符时
            // 按文本里的前缀走，那更贴近用户意图）。文本非法按运行期故障报一次并取 0
            const std::string t = NewTemp();
            Emit(kStrToTime, t, StrOp(), "", IrValue(), TimeKindAux(db));
            result = t;
            return true;
        }
        if (di->isReal) {
            const std::string t = NewTemp();
            Emit(kStrToReal, t, StrOp());
            result = t;
            return true;
        }
        if (db == StBasicType::Bool)
            return Bail(fn + "：字符串没有约定的布尔文本形式（请用数值比较）");
        const std::string v = NewTemp();
        Emit(kStrToInt, v, StrOp());
        result = NormalizeIntTo(ops, v, *di);
        return true;
    }

    // ---- 目标为实型 ----
    if (di->isReal) {
        long long ci = 0;
        double cr = 0;
        std::string t = NewTemp();
        if (ops.constReal(0, &cr)) {
            Emit(kFVarToLit, t, "", "", IrValue::FromReal(cr));
            result = t;
            return true;
        }
        if (ops.constInt(0, &ci)) {
            Emit(kFVarToLit, t, "", "", IrValue::FromReal(static_cast<double>(ci)));
            result = t;
            return true;
        }
        // LREAL↔REAL 共用 double 存储：这里只做拷贝，不做 32 位舍入（已知偏差）
        Emit(kFVarToVar, t, RealOp());
        result = t;
        return true;
    }

    // ---- 目标为 BOOL：非零即真 ----
    if (db == StBasicType::Bool) {
        if (IsReal())
            return Bail(fn + "：实型不能直接转 BOOL（先用 TRUNC/ROUND 取整）");
        std::string v = IntOp();
        std::string n1 = NewTemp();
        Emit(kNot, n1, v);   // !x → 0/1
        std::string t = NewTemp();
        Emit(kNot, t, n1);   // !!x → 规范化为 0/1
        result = t;
        return true;
    }

    // ---- 目标为整型 / 位串 ----
    // BCD 族：到这里两侧都已是基本类型，把最后的窄化换成专用 Op（其余检查与普通
    // 转换同走一条通道，所以实参类型一致性、常量范围这些不会漏）
    if (bcd) {
        // ANY_TO_BCD_x 的实参类型不限，字符串/实型/日期时间在这里拦住：
        // 上面的通用分支会把它们按整数文本处理，得不到 BCD 位模式
        if (srcStr || IsReal() || StIsTimeFamily(at.basic))
            return Bail(fn + "：BCD 两侧都得是整数或位串类型");
        const StBasicTypeInfo& bs = *StFindBasic(bf.encode ? db : sb);
        long long ci = 0;
        if (ops.constInt(0, &ci)) {
            long long folded = 0;
            if (bf.encode) {
                if (ci < 0) return Bail(fn + "：负数没有 BCD 表示");
                long long lim = 1;
                for (int i = 0; i < bs.bits / 4; ++i) lim *= 10;
                --lim;                       // 10^位数 - 1
                if (checked && ci > lim)
                    return Bail(fn + "：常量 " + std::to_string(ci) + " 超出 " + bs.name +
                                    " 的 BCD 表示范围（最大 " + std::to_string(lim) + "）");
                folded = BcdEncode(ci);      // ANY 形式越界按参考丢弃高位数字
            } else {
                if (!BcdDecode(ci, bs.bits, &folded))
                    return Bail(fn + "：常量不是合法 BCD（存在大于 9 的半字节）");
                if (checked) {
                    const std::string msg = rangeMsg(folded);
                    if (!msg.empty()) return Bail(msg);
                }
            }
            const std::string t = NewTemp();
            Emit(kVarToLit, t, "", "", FoldToInt(folded, *di));
            result = t;
            return true;
        }
        const std::string v = IntOp();
        const std::string t = NewTemp();
        // aux = 位串侧位宽：运行期只在 bits/4 个半字节内编解码，越界告警一次
        Emit(bf.encode ? kBinToBcd : kBcdToBin, t, v, "", IrValue(), bs.bits);
        result = NormalizeIntTo(ops, t, *di);
        return true;
    }
    long long ci = 0;
    double cr = 0;
    if (ops.constInt(0, &ci)) {
        if (checked) {
            const std::string msg = rangeMsg(ci);
            if (!msg.empty()) return Bail(msg);
        }
        std::string t = NewTemp();
        Emit(kVarToLit, t, "", "", FoldToInt(ci, *di));
        result = t;
        return true;
    }
    if (ops.constReal(0, &cr)) {
        const long long trunc = static_cast<long long>(cr);  // 向零取整
        if (checked) {
            const std::string msg = rangeMsg(trunc);
            if (!msg.empty()) return Bail(msg);
        }
        std::string t = NewTemp();
        Emit(kVarToLit, t, "", "", FoldToInt(trunc, *di));
        result = t;
        return true;
    }
    std::string v;
    if (IsReal()) {
        std::string rv = RealOp();
        v = NewTemp();
        Emit(kRtoi, v, rv);   // 实→整：向零截断
    } else {
        v = IntOp();
    }
    // 具名形式是**受检转换**：常量侧上面已编译期判死，非常量实参的越界只能运行期
    // 判 —— 这里发一条 OP_TRAP_RANGE，取值与 ConstRangeText 同一套（按目标位宽与
    // 符号性）。口径与子界变量一致：越界告警一次并停止本段，坏值不落进结果，
    // 绝不在截断后继续算。ANY_TO_ 的截断是合法语义，不设陷阱。
    // 64 位目标（LINT/ULINT/LWORD）判不了：int64 本身就装得下全部合法值，
    // 按无符号上界会比会把 -1 这类合法位模式误判。
    // 只在源类型的取值范围真正超出目标时才发陷阱，三条限定：
    //  - 位串不参与：WORD_TO_BYTE(16#FF38) 得 16#38 是 IEC 定义的截断/扩展语义，不是错误；
    //  - 实→整不在此处：实型可表示范围远大于任何整型，判了只会把每个
    //    REAL_TO_INT 都变成运行期陷阱（它保持向零截断）；
    //  - 64 位目标判不了：int64 本身装得下全部合法值，按无符号上界比较会
    //    把 -1 这类合法位模式误判。
    if (checked && !IsReal() && !IsBitStringId(db) && !IsBitStringId(sb) &&
        di != nullptr && !di->isString && !di->isReal && !StIsTimeFamily(db) &&
        db != StBasicType::Bool && sb != StBasicType::Unknown) {
        const StBasicTypeInfo* si = StFindBasic(sb);
        long long dlo = 0, dhi = 0, slo = 0, shi = 0;
        auto range = [](const StBasicTypeInfo& t, long long* lo, long long* hi) {
            if (t.bits >= 64 || t.isReal || t.isString) return false;
            if (t.isUnsigned) { *lo = 0; *hi = (1LL << t.bits) - 1; }
            else { *lo = -(1LL << (t.bits - 1)); *hi = (1LL << (t.bits - 1)) - 1; }
            return true;
        };
        if (si != nullptr && range(*di, &dlo, &dhi) && range(*si, &slo, &shi) &&
            (slo < dlo || shi > dhi))
            Emit(kTrapRange, v, di->name, "", IrValue(dlo), dhi);
    }
    result = NormalizeIntTo(ops, v, *di);
    return true;
}

// 把"求值一个 ST 表达式实参"适配成共享 lowering 需要的查询与动作。这里没有新
// 判据：argForm 用的就是 TypeOfExpr/ExprIsReal，argSlot 用的就是
// EmitExpr/EmitRealOperand/EmitStringExpr（搬走的那些分支里的 Operand(e,i,str,real)
// 也只是这三个的分派），fail/failArg 的行列就是原来的 e.pos / e.args[i]->pos。
// 实参表按值收进各 lambda：`**` 的两个操作数不是某个调用的 e.args（它们是二元
// 表达式的 a/b），按引用捕获会把生命周期绑死在调用点上。
StBuiltinOps StCodegen::MakeBuiltinOps(const StPos& failPos,
                                       std::vector<const StExpr*> args) {
    StBuiltinOps o;
    o.argForm = [this, args](std::size_t i) -> StBuiltinOps::Form {
        const TypeInfo t = TypeOfExpr(*args[i]);
        if (t.IsString()) return StBuiltinOps::Str;
        if (ExprIsReal(*args[i])) return StBuiltinOps::Real;
        return StBuiltinOps::Int;
    };
    o.argWide = [this, args](std::size_t i) { return TypeOfExpr(*args[i]).IsWide(); };
    o.requireBool = [this, args](std::size_t i, const char* what) {
        CheckBoolCondition(*args[i], what);
    };
    o.constInt = [this, args](std::size_t i, long long* v) {
        return ConstLiteral(*args[i], v);
    };
    o.constReal = [this, args](std::size_t i, double* v) {
        return ConstRealLiteral(*args[i], v);
    };
    // 类型身份：name 就是 TypeOfExpr 给的那个名字，basic 就是 TypeInfo::Basic()。
    // 这里必须由 ST 自己算好交出去 —— 共享单元拿到的只是名字，自己 classify 会把
    // 指针/FB 实例那两类误判成"被指类型/实例类型"（Basic() 对它们是 Unknown）。
    o.argType = [this, args](std::size_t i) -> StArgType {
        const TypeInfo t = TypeOfExpr(*args[i]);
        StArgType a;
        a.name = t.name;
        a.basic = t.Basic();
        return a;
    };
    o.enumShape = [this](const std::string& n, StEnumShape* out) -> bool {
        const EnumInfo e = EnumLookup(n);
        if (e.values == nullptr) return false;
        out->values = *e.values;
        out->canonName = e.canonName;
        return true;
    };
    o.argSlot = [this, args](std::size_t i, StBuiltinOps::Form f) -> std::string {
        switch (f) {
        case StBuiltinOps::Str: return EmitStringExpr(*args[i]);
        case StBuiltinOps::Real: return EmitRealOperand(*args[i]);
        default: return EmitExpr(*args[i]);
        }
    };
    o.newTemp = [this] { return NewTemp(); };
    o.emit = [this](int op, const std::string& n1, const std::string& n2,
                    const std::string& n3, const IrValue& lit, long long aux) {
        return static_cast<long long>(Emit(op, n1, n2, n3, lit, aux));
    };
    o.here = [this] { return Here(); };
    o.fixup = [this](long long at, long long to) { Fixup(static_cast<size_t>(at), to); };
    o.fail = [this, failPos](const std::string& msg) { Fail(failPos, msg); };
    o.failArg = [this, args](std::size_t i, const std::string& msg) {
        Fail(args[i]->pos, msg);
    };
    return o;
}

StBuiltinOps StCodegen::MakeBuiltinOps(const StExpr& e) {
    std::vector<const StExpr*> a;
    a.reserve(e.args.size());
    for (const auto& p : e.args) a.push_back(p.get());
    return MakeBuiltinOps(e.pos, std::move(a));
}

// 剩下的内建分支（搬走的那批见上面的 EmitSharedBuiltin）：逻辑时钟 __TIME_MS、
// 类型转换族（<Src>_TO_<Dst> / ANY_TO_<Dst>，见 EmitConversion）、取地址与地址分量
// 族（ADR/REF/LOC/DREF、BITADR/BYTEADR/…，要的是变量的访问路径不是值），
// 以及返回字符串的函数族（在 EmitStringExpr 里分流）。
// 实参含 REAL 时算术内建走浮点变体；POU 调用不支持（经梯形图 ST_CALL）。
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

    // ---- 扩展库内建（库 FB 体的宿主能力；双下划线 = 非标准）----
    // __SYS_EPOCH_MS / __SYS_SET_CLOCK：墙上时钟（与 __TIME_MS 的逻辑时钟不同源），
    // GetSystemDate/SetSystemDate 一系经它们落地。STRINGSUM/GETBYTELEN/
    // SUBDELIMITER(_LR) 是字符串扩展的数值结果侧。
    if (is("__SYS_EPOCH_MS")) {
        if (!e.args.empty()) Fail(e.pos, "__SYS_EPOCH_MS 不接受实参");
        const std::string t = NewTemp();
        Emit(kSysEpochMs, t, "", "");
        return t;
    }
    if (is("__SYS_SET_CLOCK")) {
        if (e.args.size() != 1) Fail(e.pos, "__SYS_SET_CLOCK 需要 1 个实参（epoch 毫秒）");
        const std::string t = NewTemp();
        Emit(kSysSetClock, t, EmitExpr(*e.args[0]), "");
        return t;
    }
    if (is("STRINGSUM")) {
        if (e.args.size() != 1) Fail(e.pos, "StringSum 需要 1 个实参（IN : STRING）");
        const std::string t = NewTemp();
        Emit(kStrByteSum, t, EmitStringExpr(*e.args[0]), "");
        return t;
    }
    if (is("GETBYTELEN")) {
        if (e.args.size() != 1) Fail(e.pos, "GetByteLen 需要 1 个实参（IN : STRING）");
        const std::string t = NewTemp();
        Emit(kStrByteLen, t, EmitStringExpr(*e.args[0]), "");
        return t;
    }
    if (is("SUBDELIMITER") || is("SUBDELIMITER_LR")) {
        if (e.args.size() != 1) Fail(e.pos, std::string(e.callee) + " 需要 1 个实参（IN : STRING）");
        const std::string t = NewTemp();
        Emit(kStrSubDelim, t, EmitStringExpr(*e.args[0]), "");
        return t;
    }

    // ---- 扩展库文件操作族（库 FB 体的宿主能力；名字/句柄都是运行期槽值）----
    // 约定见 common/IrModel.hpp 的 OP_FILE_* 注释：name2/name3 装实参槽名，
    // __FILE_WRITE_VAL 的类型标签由实参形态定（整 0/实 1/串 2），读侧拆三个变体。
    auto strArg = [&](std::size_t i) { return EmitStringExpr(*e.args[i]); };
    if (is("__FILE_OPEN")) {
        if (e.args.size() != 2) Fail(e.pos, "__FILE_OPEN 需要 2 个实参（文件名, 模式）");
        const std::string t = NewTemp();
        Emit(kFileOpen, t, strArg(0), strArg(1));
        return t;
    }
    if (is("__FILE_CLOSE")) {
        if (e.args.size() != 1) Fail(e.pos, "__FILE_CLOSE 需要 1 个实参（句柄）");
        const std::string t = NewTemp();
        Emit(kFileClose, t, EmitExpr(*e.args[0]), "");
        return t;
    }
    if (is("__FILE_GETS")) {
        if (e.args.size() != 1) Fail(e.pos, "__FILE_GETS 需要 1 个实参（句柄）");
        const std::string t = NewTemp();
        Emit(kFileGets, t, EmitExpr(*e.args[0]), "", IrValue(), ir::PackStrAux(0, false));
        return t;
    }
    if (is("__FILE_EOF")) {
        if (e.args.size() != 1) Fail(e.pos, "__FILE_EOF 需要 1 个实参（句柄）");
        const std::string t = NewTemp();
        Emit(kFileEof, t, EmitExpr(*e.args[0]), "");
        return t;
    }
    if (is("__FILE_PUTS")) {
        if (e.args.size() != 2) Fail(e.pos, "__FILE_PUTS 需要 2 个实参（句柄, 字符串）");
        const std::string t = NewTemp();
        Emit(kFilePuts, t, EmitExpr(*e.args[0]), strArg(1));
        return t;
    }
    if (is("__FILE_SEEK")) {
        if (e.args.size() != 2) Fail(e.pos, "__FILE_SEEK 需要 2 个实参（句柄, 位置）");
        const std::string t = NewTemp();
        Emit(kFileSeek, t, EmitExpr(*e.args[0]), EmitExpr(*e.args[1]));
        return t;
    }
    if (is("__FILE_TELL")) {
        if (e.args.size() != 1) Fail(e.pos, "__FILE_TELL 需要 1 个实参（句柄）");
        const std::string t = NewTemp();
        Emit(kFileTell, t, EmitExpr(*e.args[0]), "");
        return t;
    }
    if (is("__FILE_COPY")) {
        if (e.args.size() != 2) Fail(e.pos, "__FILE_COPY 需要 2 个实参（源, 目标）");
        const std::string t = NewTemp();
        Emit(kFileCopy, t, strArg(0), strArg(1));
        return t;
    }
    if (is("__FILE_REMOVE")) {
        if (e.args.size() != 1) Fail(e.pos, "__FILE_REMOVE 需要 1 个实参（文件名）");
        const std::string t = NewTemp();
        Emit(kFileRemove, t, strArg(0), "");
        return t;
    }
    if (is("__FILE_RENAME")) {
        if (e.args.size() != 2) Fail(e.pos, "__FILE_RENAME 需要 2 个实参（旧名, 新名）");
        const std::string t = NewTemp();
        Emit(kFileRename, t, strArg(0), strArg(1));
        return t;
    }
    if (is("__DIR_CREATE")) {
        if (e.args.size() != 1) Fail(e.pos, "__DIR_CREATE 需要 1 个实参（目录名）");
        const std::string t = NewTemp();
        Emit(kDirCreate, t, strArg(0), "");
        return t;
    }
    if (is("__DIR_REMOVE")) {
        if (e.args.size() != 1) Fail(e.pos, "__DIR_REMOVE 需要 1 个实参（目录名）");
        const std::string t = NewTemp();
        Emit(kDirRemove, t, strArg(0), "");
        return t;
    }
    if (is("__FILE_FIND")) {
        if (e.args.size() != 1) Fail(e.pos, "__FILE_FIND 需要 1 个实参（模式）");
        const std::string t = NewTemp();
        Emit(kFileFind, t, strArg(0), "", IrValue(), ir::PackStrAux(0, false));
        return t;
    }
    if (is("__FILE_WRITE_VAL")) {
        if (e.args.size() != 2) Fail(e.pos, "__FILE_WRITE_VAL 需要 2 个实参（句柄, 值）");
        const TypeInfo vt = TypeOfExpr(*e.args[1]);
        const long long kind = vt.IsString() ? 2 : ExprIsReal(*e.args[1]) ? 1 : 0;
        const std::string t = NewTemp();
        Emit(kFileWriteVal, t, EmitExpr(*e.args[0]),
             kind == 2 ? strArg(1) : kind == 1 ? EmitRealOperand(*e.args[1])
                                              : EmitExpr(*e.args[1]),
             IrValue(), ladderapp::ir::PackFileValAux(kind, 0));
        return t;
    }
    if (is("__FILE_READ_VAL_I") || is("__FILE_READ_VAL_R") || is("__FILE_READ_VAL_S")) {
        if (e.args.size() != 1) Fail(e.pos, std::string(e.callee) + " 需要 1 个实参（句柄）");
        const long long kind =
            is("__FILE_READ_VAL_R") ? 1 : is("__FILE_READ_VAL_S") ? 2 : 0;
        const std::string t = NewTemp();
        Emit(kFileReadVal, t, EmitExpr(*e.args[0]), "", IrValue(),
             ladderapp::ir::PackFileValAux(kind, 0));
        return t;
    }

    // ---- MC 运动内建（FR-6；只供内置 MC_* FB 体调用，双下划线不进用户目录）----
    // 整型实参走整数槽、运动几何量走 EmitRealOperand（整型自动加宽，LREAL 不压整）。
    // axisId/selector 必须是整型（典型即 Axis.Id）；cmd 必须是编译期常量（子码进
    // OP_MC_CMD literal）。selector 允许运行期表达式（票据 selector 16384+ticket*8+
    // field），此时走 name3 变量槽。
    auto mcRequireInt = [&](std::size_t i, const char* label) {
        const StExpr& a = *e.args[i];
        const TypeInfo t = TypeOfExpr(a);
        if (t.k == TypeInfo::K::Struct || t.k == TypeInfo::K::Array ||
            t.k == TypeInfo::K::FbInstance || t.IsString() || ExprIsReal(a))
            Fail(a.pos, std::string("__MC_* 的") + label +
                            "必须是整型（DINT/INT/BOOL），当前为 '" + t.name + "'");
    };
    auto mcRequireReal = [&](std::size_t i, const char* label) {
        const StExpr& a = *e.args[i];
        const TypeInfo t = TypeOfExpr(a);
        if (t.k == TypeInfo::K::Struct || t.k == TypeInfo::K::Array ||
            t.k == TypeInfo::K::FbInstance || t.IsString())
            Fail(a.pos, std::string("__MC_* 的") + label +
                            "必须是 LREAL 数值，当前为 '" + t.name + "'");
    };
    if (is("__MC_POWER")) {
        if (e.args.size() != 4)
            Fail(e.pos, "__MC_POWER 需要 4 个实参（axisId, enable, enPos, enNeg）");
        mcRequireInt(0, "轴号 axisId ");
        mcRequireInt(1, "使能电平 enable ");
        mcRequireInt(2, "正向许可 enPos ");
        mcRequireInt(3, "反向许可 enNeg ");
        const std::string t = NewTemp();
        Emit(kMcStageI, EmitExpr(*e.args[0]), "", "", IrValue(ir::kMcArgAxis));
        Emit(kMcStageI, EmitExpr(*e.args[1]), "", "", IrValue(ir::kMcArgI1));
        Emit(kMcStageI, EmitExpr(*e.args[2]), "", "", IrValue(ir::kMcArgI2));
        Emit(kMcStageI, EmitExpr(*e.args[3]), "", "", IrValue(ir::kMcArgI3));
        Emit(kMcCmd, "", t, "", IrValue(static_cast<long long>(ir::McCmdKind::Power)));
        return t;
    }
    if (is("__MC_MOVE")) {
        if (e.args.size() != 9)
            Fail(e.pos, "__MC_MOVE 需要 9 个实参（axisId, cmd, pos, vel, acc, dec, "
                        "jerk, dir, bufMode）");
        mcRequireInt(0, "轴号 axisId ");
        long long cmd = 0;
        if (!TryConstInt(*e.args[1], &cmd))
            Fail(e.args[1]->pos,
                 "__MC_MOVE 的 cmd 必须是编译期整型常量（McCmdKind 子码，如 2=Abs）");
        if (cmd < 1 || cmd > static_cast<long long>(ir::McCmdKind::ReleaseStop))
            Fail(e.args[1]->pos, "__MC_MOVE 的 cmd 子码超出单轴命令范围（1..15）");
        for (std::size_t i = 2; i <= 6; ++i)
            mcRequireReal(i, "运动参数（pos/vel/acc/dec/jerk） ");
        mcRequireInt(7, "方向/掩码 dir ");
        mcRequireInt(8, "缓冲模式 bufMode ");
        const std::string t = NewTemp();
        Emit(kMcStageI, EmitExpr(*e.args[0]), "", "", IrValue(ir::kMcArgAxis));
        Emit(kMcStageR, EmitRealOperand(*e.args[2]), "", "", IrValue(ir::kMcRArgPos));
        Emit(kMcStageR, EmitRealOperand(*e.args[3]), "", "", IrValue(ir::kMcRArgVel));
        Emit(kMcStageR, EmitRealOperand(*e.args[4]), "", "", IrValue(ir::kMcRArgAcc));
        Emit(kMcStageR, EmitRealOperand(*e.args[5]), "", "", IrValue(ir::kMcRArgDec));
        Emit(kMcStageR, EmitRealOperand(*e.args[6]), "", "", IrValue(ir::kMcRArgJerk));
        Emit(kMcStageI, EmitExpr(*e.args[7]), "", "", IrValue(ir::kMcArgI1));
        Emit(kMcStageI, EmitExpr(*e.args[8]), "", "", IrValue(ir::kMcArgI2));
        Emit(kMcCmd, "", t, "", IrValue(cmd));
        return t;
    }
    if (is("__MC_PROBE")) {
        if (e.args.size() != 3)
            Fail(e.pos, "__MC_PROBE 需要 3 个实参（axisId, activeEdge, onlyMeasure）");
        mcRequireInt(0, "轴号 axisId ");
        mcRequireInt(1, "触发沿 activeEdge ");
        mcRequireInt(2, "仅测量 onlyMeasure ");
        const std::string t = NewTemp();
        Emit(kMcStageI, EmitExpr(*e.args[0]), "", "", IrValue(ir::kMcArgAxis));
        Emit(kMcStageI, EmitExpr(*e.args[1]), "", "", IrValue(ir::kMcArgI1));
        Emit(kMcStageI, EmitExpr(*e.args[2]), "", "", IrValue(ir::kMcArgI2));
        Emit(kMcCmd, "", t, "", IrValue(static_cast<long long>(ir::McCmdKind::ProbeArm)));
        return t;
    }
    if (is("__MC_PROBE_ABORT")) {
        if (e.args.size() != 1)
            Fail(e.pos, "__MC_PROBE_ABORT 需要 1 个实参（axisId）");
        mcRequireInt(0, "轴号 axisId ");
        const std::string t = NewTemp();
        Emit(kMcStageI, EmitExpr(*e.args[0]), "", "", IrValue(ir::kMcArgAxis));
        Emit(kMcCmd, "", t, "",
             IrValue(static_cast<long long>(ir::McCmdKind::ProbeAbort)));
        return t;
    }
    if (is("__MC_SDO_R")) {
        if (e.args.size() != 2)
            Fail(e.pos, "__MC_SDO_R 需要 2 个实参（axisId, parameterNumber）");
        mcRequireInt(0, "轴号 axisId ");
        mcRequireInt(1, "参数号 parameterNumber ");
        const std::string t = NewTemp();
        Emit(kMcStageI, EmitExpr(*e.args[0]), "", "", IrValue(ir::kMcArgAxis));
        Emit(kMcStageI, EmitExpr(*e.args[1]), "", "", IrValue(ir::kMcArgI1));
        Emit(kMcCmd, "", t, "", IrValue(static_cast<long long>(ir::McCmdKind::SdoRead)));
        return t;
    }
    if (is("__MC_SDO_W")) {
        if (e.args.size() != 3)
            Fail(e.pos, "__MC_SDO_W 需要 3 个实参（axisId, parameterNumber, value）");
        mcRequireInt(0, "轴号 axisId ");
        mcRequireInt(1, "参数号 parameterNumber ");
        mcRequireReal(2, "写入值 value ");
        const std::string t = NewTemp();
        Emit(kMcStageI, EmitExpr(*e.args[0]), "", "", IrValue(ir::kMcArgAxis));
        Emit(kMcStageI, EmitExpr(*e.args[1]), "", "", IrValue(ir::kMcArgI1));
        Emit(kMcStageR, EmitExpr(*e.args[2]), "", "", IrValue(ir::kMcRArgPos));
        Emit(kMcCmd, "", t, "", IrValue(static_cast<long long>(ir::McCmdKind::SdoWrite)));
        return t;
    }
    if (is("__MC_SDO_RB")) {
        if (e.args.size() != 2)
            Fail(e.pos, "__MC_SDO_RB 需要 2 个实参（axisId, parameterNumber）");
        mcRequireInt(0, "轴号 axisId ");
        mcRequireInt(1, "参数号 parameterNumber ");
        const std::string t = NewTemp();
        Emit(kMcStageI, EmitExpr(*e.args[0]), "", "", IrValue(ir::kMcArgAxis));
        Emit(kMcStageI, EmitExpr(*e.args[1]), "", "", IrValue(ir::kMcArgI1));
        Emit(kMcCmd, "", t, "",
             IrValue(static_cast<long long>(ir::McCmdKind::SdoReadBool)));
        return t;
    }
    if (is("__MC_SDO_WB")) {
        if (e.args.size() != 3)
            Fail(e.pos, "__MC_SDO_WB 需要 3 个实参（axisId, parameterNumber, value）");
        mcRequireInt(0, "轴号 axisId ");
        mcRequireInt(1, "参数号 parameterNumber ");
        mcRequireInt(2, "布尔写入值 value ");
        const std::string t = NewTemp();
        Emit(kMcStageI, EmitExpr(*e.args[0]), "", "", IrValue(ir::kMcArgAxis));
        Emit(kMcStageI, EmitExpr(*e.args[1]), "", "", IrValue(ir::kMcArgI1));
        Emit(kMcStageI, EmitExpr(*e.args[2]), "", "", IrValue(ir::kMcArgI2));
        Emit(kMcCmd, "", t, "",
             IrValue(static_cast<long long>(ir::McCmdKind::SdoWriteBool)));
        return t;
    }
    if (is("__MC_GET_I") || is("__MC_GET_R")) {
        if (e.args.size() != 2)
            Fail(e.pos, std::string(e.callee) + " 需要 2 个实参（axisId, selector）");
        mcRequireInt(0, "轴号 axisId ");
        mcRequireInt(1, "反馈选择子 selector ");
        const std::string t = NewTemp();
        long long sel = 0;
        if (TryConstInt(*e.args[1], &sel)) {
            Emit(is("__MC_GET_I") ? kMcGetI : kMcGetR, t,
                 EmitExpr(*e.args[0]), "", IrValue(sel));
        } else {
            // 运行期 selector（票据编码）：name3 携带变量槽，literal 置 0。
            Emit(is("__MC_GET_I") ? kMcGetI : kMcGetR, t,
                 EmitExpr(*e.args[0]), EmitExpr(*e.args[1]), IrValue(0));
        }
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

    // ---- 已声明 POU 优先（POU 互调，见 EmitPouCall）----
    // 必须先于转换族的名字形状判定：库里 GRAY_TO_BYTE / BYTE_TO_GRAY 这类 helper
    // 按 <源>_TO_<目标> 形状拼名，转换判定放在 POU 分派之前会把它们劫持成
    // "源类型 GRAY 不是基本类型"的非法转换。TypeOfExpr 的 Call 分支同序。
    if (const StPouSignature* sig = FindCallee(e.callee)) return EmitPouCall(e, *sig);

    // ---- 类型转换函数族 ----
    {
        ConvSpec conv;
        if (ParseConvName(e.callee, &conv)) return EmitConversion(e, conv);
    }

    // ---- 与 IL 共享的标准函数 lowering（名单见 StBuiltins.hpp）----
    // 放在转换族之后、地址族之前：共享名单与这两族的名字不重叠，插在这里不改变
    // 任何一条既有错误文案的优先级（错误消息也是语言面的一部分）。
    {
        StBuiltinOps ops = MakeBuiltinOps(e);
        std::string shared;
        if (EmitSharedBuiltin(e.callee, e.args.size(), ops, shared)) return shared;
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

    // ---- DREF(p)：matiec `-r` 的函数式解引用（iec_bison.yy:7526）＝ p^ ----
    // 与 ADR/REF 方向相反：实参必须是指针/引用变量，取它指向的整槽（kind 保持，
    // 所以 REAL/STRING 指向的槽不会被整数视图截断）。写侧仍用 p^：DREF 作赋值
    // 目标需要把 Call 当左值，语法层没有这个形态（参考也没有把 DREF 放上左值侧）。
    if (is("DREF")) {
        if (e.args.size() != 1)
            Fail(e.pos, "DREF 需要 1 个实参（指针/引用变量）");
        if (e.args[0]->kind != StExprKind::Var)
            Fail(e.pos, "DREF 的参数必须是指针或引用变量（写 p^ 也可以，两者同义）");
        const AccessPath ap = ResolveAccess(*e.args[0]);
        if (ap.hasVarIdx)
            Fail(e.pos, "DREF 不支持含变量下标的访问链");
        if (!ap.type.IsPointer())
            Fail(e.pos, "DREF 的参数 '" + e.args[0]->name + "' 不是指针/引用类型（'" +
                            ap.type.name + "'）—— 解引用需要 REF_TO / POINTER TO 变量");
        std::string t = NewTemp();
        Emit(kDerefLoad, t, ap.flat);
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

    // ---- 数据处理指令族（信捷 XDPPro 对齐；Op 见 IrModel.hpp 191-201）----
    // 常量/整型实参判据在 ConstIntArg / EmitIntArg（数组批量族共用，见下）。
    if (is("SEXT") || is("ZEXT")) {  // 低 N 位符号扩展 / 清零（N 为常量）
        if (e.args.size() != 2)
            Fail(e.pos, e.callee + " 需要 2 个实参（IN, N）");
        const long long bits =
            ConstIntArg(*e.args[1], e.callee + " 的位宽 N 必须是常量表达式");
        const std::string t = NewTemp();
        Emit(is("SEXT") ? kSext : kZext, t, EmitIntArg(*e.args[0], e.callee), "",
             IrValue(bits));
        return t;
    }
    if (is("SUM")) {  // 信捷 SUM：置 1 位计数
        if (e.args.size() != 1) Fail(e.pos, "SUM 需要 1 个实参（IN）");
        const std::string t = NewTemp();
        Emit(kPopcnt, t, EmitIntArg(*e.args[0], "SUM"));
        return t;
    }
    if (is("BON")) {  // 信捷 BON：第 N 位（可为变量）测试 → 0/1
        if (e.args.size() != 2) Fail(e.pos, "BON 需要 2 个实参（IN, N）");
        const std::string t = NewTemp();
        Emit(kBitTest, t, EmitIntArg(*e.args[0], "BON"), EmitIntArg(*e.args[1], "BON"));
        return t;
    }
    if (is("SWAP")) {  // 信捷 SWAP/DSWAP：字节序反转，宽度随声明类型（16/32 位）
        if (e.args.size() != 1) Fail(e.pos, "SWAP 需要 1 个实参（IN）");
        const TypeInfo at = TypeOfExpr(*e.args[0]);
        const StBasicTypeInfo* bi = StFindBasic(StClassifyBasic(at.name));
        const int width = bi && (bi->bits == 16 || bi->bits == 32) ? bi->bits / 8 : 0;
        if (width == 0)
            Fail(e.pos, "SWAP 的实参必须是 16/32 位整型（当前 '" + at.name + "'）");
        const std::string t = NewTemp();
        Emit(kSwapBytes, t, EmitExpr(*e.args[0]), "", IrValue(), width);
        return t;
    }
    if (is("RAND")) {  // 信捷 RAND：[0, N) 伪随机（解释器内确定性序列）
        if (e.args.size() != 1)
            Fail(e.pos, "RAND 需要 1 个实参（上限 N，结果 0..N-1）");
        const long long m = ConstIntArg(*e.args[0], "RAND 的上限必须是常量表达式");
        if (m <= 0)
            Fail(e.args[0]->pos,
                 "RAND 的上限必须 >= 1（收到 " + std::to_string(m) + "）");
        const std::string t = NewTemp();
        Emit(kRand, t, "", "", IrValue(m));
        return t;
    }
    if (is("FROM_HEX")) {  // 十六进制文本 → 数（0x/16# 前缀可选，非法告警取 0）
        if (e.args.size() != 1) Fail(e.pos, "FROM_HEX 需要 1 个实参（IN）");
        if (!TypeOfExpr(*e.args[0]).IsString())
            Fail(e.pos, "FROM_HEX 的实参必须是 STRING/WSTRING");
        const std::string t = NewTemp();
        Emit(kHexToNum, t, EmitStringExpr(*e.args[0]));
        return t;
    }
    if (is("BITS_AS_REAL")) {  // 位型重组为 REAL（IEEE754 单精度位型解释）
        if (e.args.size() != 1) Fail(e.pos, "BITS_AS_REAL 需要 1 个实参（IN）");
        const std::string t = NewTemp();
        Emit(kBitsToReal, t, EmitIntArg(*e.args[0], "BITS_AS_REAL"));
        return t;
    }
    if (is("REAL_AS_BITS")) {  // REAL 的 IEEE754 单精度位型（整数承载）
        if (e.args.size() != 1) Fail(e.pos, "REAL_AS_BITS 需要 1 个实参（IN）");
        const std::string t = NewTemp();
        Emit(kRealToBits, t, EmitRealOperand(*e.args[0]));
        return t;
    }
    // 位模式复制（64 位）：长字/长整型 ↔ LREAL。工具箱在 32 位那对
    //（CopyDwordToReal/CopyRealToDword，引擎里是 BITS_AS_REAL/REAL_AS_BITS）之外，
    // 给 64 位开了 4 个入口：长字↔长实数、长整型↔长实数。两边都是"原样搬 64 位"，
    // 所以 4 个名字只映射到 2 个 Op，差别只在结果类型（见 TypeOfExpr 的定死分支）。
    if (is("BITS_AS_LREAL") || is("CopyLwordToLreal") || is("CopyNumToLreal")) {
        if (e.args.size() != 1) Fail(e.pos, e.callee + " 需要 1 个实参（IN）");
        const std::string t = NewTemp();
        Emit(kBitsToLreal, t, EmitIntArg(*e.args[0], e.callee));
        return t;
    }
    if (is("LREAL_AS_BITS") || is("CopyLrealToLword") || is("CopyLrealToNum")) {
        if (e.args.size() != 1) Fail(e.pos, e.callee + " 需要 1 个实参（IN）");
        const std::string t = NewTemp();
        Emit(kLrealToBits, t, EmitRealOperand(*e.args[0]));
        return t;
    }
    if (is("CHECK_REAL")) {  // 信捷 FloatCheck：1 = 有限值，0 = NaN/±Inf
        if (e.args.size() != 1) Fail(e.pos, "CHECK_REAL 需要 1 个实参（IN）");
        const std::string t = NewTemp();
        Emit(kRealIsOk, t, EmitRealOperand(*e.args[0]));
        return t;
    }
    // 信捷 RAD/DEG：角度 ↔ 弧度（实型；结果恒为 REAL，见 TypeOfExpr 的定死分支）。
    // 常数乘法在调用点展开，不需要新 Op。
    if (is("RAD") || is("DEG")) {
        if (e.args.size() != 1) Fail(e.pos, e.callee + " 需要 1 个实参（IN）");
        const std::string v = EmitRealOperand(*e.args[0]);
        const std::string k = NewTemp();
        Emit(kFVarToLit, k, "", "",
             IrValue::FromReal(is("RAD") ? 0.017453292519943295
                                         : 57.29577951308232));
        const std::string t = NewTemp();
        Emit(kFMul, t, v, k);
        return t;
    }
    if (is("XCH")) {  // 信捷 XCH：交换两个变量（原地，整数视图）；结果 = 交换后的第一实参
        BuiltinCallView v;
        v.callee = e.callee;
        v.pos = e.pos;
        for (const auto& a : e.args) v.args.push_back(a.get());
        std::string r;
        if (!EmitArrayBuiltin(v, &r))
            Fail(e.pos, "内部错误：XCH 没有产码分支");
        return r;
    }

    // ---- 数组批量运算族（信捷"数组批量运算"组 + 传送族的块指令；Op 见 IrModel.hpp 202-220）----
    // 目标/源实参是**数组变量本身**：基名直进 Op，不落 $st 临时槽（整体拷贝临时槽
    // 只会拷到不存在的基名槽，运行期元素全部读 0 —— 数组实参经临时槽传参失效的
    // 教训）。个数 N 是常量表达式。产码在 EmitArrayBuiltin，与调用语句共用。
    {
        BuiltinCallView v;
        v.callee = e.callee;
        v.pos = e.pos;
        for (const auto& a : e.args) v.args.push_back(a.get());
        std::string r;
        if (EmitArrayBuiltin(v, &r)) return r;
    }

    // ---- 不是内建函数、也不在 POU 签名表里 ----
    if (catalog_ != nullptr && catalog_->empty())
        FailUnresolved(e.pos, "不支持的函数 '" + e.callee +
                                  "'（当前工程还没有其它已编译的 POU 可供调用）",
                       e.callee);
    FailUnresolved(e.pos,
                   "不支持的函数 '" + e.callee +
                       "'（内建：ABS/MIN/MAX/LIMIT/SQRT/SEL/MUX/GATE/SHL/SHR/ROL/ROR/"
                       "EXPT/TRUNC/ROUND/CEIL/FLOOR/SIN/COS/TAN/ASIN/ACOS/ATAN/EXP/LN/LOG"
                       "/LEN/FIND/CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE"
                       "、取地址 ADR/REF/LOC/DREF、地址分量 BITADR/BYTEADR/WORDADR/"
                       "DWORDADR/LWORDADR、逻辑时钟 __TIME_MS，与 <类型>_TO_<类型> 转换族；"
                       "边沿检测是 VAR_INPUT 上的限定符（`clk : BOOL R_EDGE`），不是函数调用；"
                       "被调 POU 须先编译成功且名字在工程内唯一）",
                   e.callee);
}

// 常量整型实参（数组批量族的个数 N、SEXT/ZEXT 的位宽）：非常量在实参处报错。
// 字面量只有 Literal 形态是常量（一元负号是 Unary 节点，N 也不该是负的）。
long long StCodegen::ConstIntArg(const StExpr& a, const std::string& what) {
    if (a.kind != StExprKind::Literal || a.literal.IsReal() || a.literal.IsStr())
        Fail(a.pos, what);
    return a.literal.AsInt();
}

// 整型表达式实参：REAL/字符串在实参处点名报错，其余求值成槽名。
std::string StCodegen::EmitIntArg(const StExpr& a, const std::string& fn) {
    if (ExprIsReal(a) || TypeOfExpr(a).IsString())
        Fail(a.pos, fn + " 的实参必须是整型");
    return EmitExpr(a);
}

// 数组批量族 / 变异型内建的共享产码（信捷"数组批量运算"组 + 传送族的块指令 +
// XCH；Op 见 IrModel.hpp 202-220，XCH 为 218）。表达式调用（EmitCall）与调用语句
//（EmitCallStmt）都走这里，保证两者产出的 IR 完全同形。名字不在名单里返回 false。
// 同时校验元素个数与元素形态：实型数组只允许 FMOV 实型填充 / BMOV 同形态整槽拷贝。
bool StCodegen::EmitArrayBuiltin(const BuiltinCallView& v, std::string* result) {
    std::string up;
    for (char c : v.callee)
        up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (!IsAryCall(up) && up != "BMOV" && up != "FMOV" && up != "WTOB" &&
        up != "BTOW" && up != "XCH")
        return false;
    const auto& e = v;   // 与历史段落的名字对齐：e.callee / e.pos / e.args[i]
    struct AryBase {
        std::string name;
        long long lo = 0, hi = 0;
        bool real = false;   // 元素是否 REAL/LREAL
    };
    auto aryArg = [&](const StExpr& a, const std::string& role) -> AryBase {
        if (a.kind != StExprKind::Var)
            Fail(a.pos, role + "必须是数组变量（不接受表达式）");
        const TypeInfo t = TypeOfExpr(a);
        if (t.k != TypeInfo::K::Array || t.dims.size() != 1)
            Fail(a.pos, role + "必须是一维数组变量（当前 '" + t.name + "'）");
        const AccessPath ap = ResolveAccess(a);
        if (ap.hasVarIdx)
            Fail(a.pos, role + "必须是整个数组变量（不带下标/成员访问）");
        AryBase r;
        r.name = ap.flat;
        r.lo = t.dims[0].first;
        r.hi = t.dims[0].second;
        if (const StBasicTypeInfo* bi = StFindBasic(StClassifyBasic(t.name)))
            r.real = bi->isReal;
        return r;
    };
    auto need = [&](long long n, long long lo, long long hi, const StPos& pos,
                    const std::string& what) {
        if (n < 1) Fail(pos, what + "的个数 N 必须 >= 1");
        if (n > hi - lo + 1)
            Fail(pos, what + "的个数 N 超出数组容量（要求 " + std::to_string(n) +
                          "，声明 [" + std::to_string(lo) + ".." +
                          std::to_string(hi) + "]）");
    };
    auto retCount = [&](long long n) {   // 变异族返回处理个数（可作语句调用）
        const std::string t = NewTemp();
        Emit(kVarToLit, t, "", "", IrValue(n));
        return t;
    };
    const int opn =
        up == "ARY_ADD" ? kAryAdd : up == "ARY_SUB" ? kArySub
        : up == "ARY_MUL" ? kAryMul : up == "ARY_DIV" ? kAryDiv
        : up == "ARY_MOD" ? kAryMod : up == "ARY_AND" ? kAryAnd
        : up == "ARY_OR" ? kAryOr : up == "ARY_XOR" ? kAryXor
        : up == "ARY_MAX" ? kAryMax : up == "ARY_MIN" ? kAryMin
        : up == "ARY_SUM" ? kArySum : up == "ARY_AVE" ? kAryAve
        : up == "ARY_SORT" ? kArySort : up == "ARY_SEARCH" ? kArySearch
        : up == "BMOV" ? kAryCopy : up == "FMOV" ? kAryFill
        : up == "WTOB" ? kWtoB : kBtoW;
    const size_t argc = e.args.size();
    if (up == "XCH") {  // 信捷 XCH：交换两个变量（原地，整数视图）；结果 = 交换后的第一实参
        if (argc != 2) Fail(e.pos, "XCH 需要 2 个实参（IN1, IN2）");
        for (int i = 0; i < 2; ++i) {
            if (e.args[i]->kind != StExprKind::Var)
                Fail(e.args[i]->pos, "XCH 的实参必须是变量（原地交换，不接受表达式）");
            const AccessPath ap = ResolveAccess(*e.args[i]);
            if (ap.hasVarIdx)
                Fail(e.args[i]->pos, "XCH 不支持含变量下标的访问链");
        }
        const std::string n1 = ResolveAccess(*e.args[0]).flat;
        const std::string n2 = ResolveAccess(*e.args[1]).flat;
        Emit(kXch, n1, n2);
        const std::string t = NewTemp();
        Emit(kVarToVar, t, n1);
        *result = t;
        return true;
    }
    // 逐元素二元：D[i] := S1[i] <op> S2[i]（两个源下界必须一致）
    if (opn == kAryAdd || opn == kArySub || opn == kAryMul || opn == kAryDiv ||
        opn == kAryMod || opn == kAryAnd || opn == kAryOr || opn == kAryXor) {
        if (argc != 4)
            Fail(e.pos, e.callee + " 需要 4 个实参（目标数组, 源数组1, 源数组2, 个数 N）");
        const AryBase d = aryArg(*e.args[0], "目标");
        const AryBase s1 = aryArg(*e.args[1], "源数组1");
        const AryBase s2 = aryArg(*e.args[2], "源数组2");
        const long long n =
            ConstIntArg(*e.args[3], e.callee + " 的个数 N 必须是常量表达式");
        need(n, d.lo, d.hi, e.args[3]->pos, "目标");
        need(n, s1.lo, s1.hi, e.args[3]->pos, "源数组1");
        need(n, s2.lo, s2.hi, e.args[3]->pos, "源数组2");
        if (d.real || s1.real || s2.real)
            Fail(e.pos, e.callee + " 只支持整型数组（实型请逐元素运算）");
        if (s1.lo != s2.lo)
            Fail(e.args[2]->pos, "两个源数组的下界必须一致（" +
                                     std::to_string(s1.lo) + " vs " +
                                     std::to_string(s2.lo) + "）");
        Emit(opn, d.name, s1.name, s2.name, IrValue(n),
             ir::PackElemBounds(d.lo, s1.lo));
        *result = retCount(n);
        return true;
    }
    // 归约：极值/求和/均值（结果落临时槽）
    if (opn == kAryMax || opn == kAryMin || opn == kArySum || opn == kAryAve) {
        if (argc != 2)
            Fail(e.pos, e.callee + " 需要 2 个实参（源数组, 个数 N）");
        const AryBase s = aryArg(*e.args[0], "源");
        const long long n =
            ConstIntArg(*e.args[1], e.callee + " 的个数 N 必须是常量表达式");
        need(n, s.lo, s.hi, e.args[1]->pos, "源");
        if (s.real)
            Fail(e.pos, e.callee + " 的源必须是整型数组（实型请逐元素运算）");
        const std::string t = NewTemp();
        Emit(opn, t, s.name, "", IrValue(n), ir::PackElemBounds(0, s.lo));
        *result = t;
        return true;
    }
    if (opn == kArySort) {  // 原地升序
        if (argc != 2)
            Fail(e.pos, "ARY_SORT 需要 2 个实参（目标数组, 个数 N）");
        const AryBase d = aryArg(*e.args[0], "目标");
        const long long n =
            ConstIntArg(*e.args[1], "ARY_SORT 的个数 N 必须是常量表达式");
        need(n, d.lo, d.hi, e.args[1]->pos, "目标");
        if (d.real)
            Fail(e.pos, "ARY_SORT 只支持整型数组");
        Emit(kArySort, d.name, "", "", IrValue(n), ir::PackElemBounds(d.lo, d.lo));
        *result = retCount(n);
        return true;
    }
    if (opn == kArySearch) {  // 首个等于查找值的声明下标，未命中 0
        if (argc != 3)
            Fail(e.pos, "ARY_SEARCH 需要 3 个实参（源数组, 查找值, 个数 N）");
        const AryBase s = aryArg(*e.args[0], "源");
        const StExpr& val = *e.args[1];
        if (ExprIsReal(val) || TypeOfExpr(val).IsString())
            Fail(val.pos, "ARY_SEARCH 的查找值必须是整型");
        const long long n =
            ConstIntArg(*e.args[2], "ARY_SEARCH 的个数 N 必须是常量表达式");
        need(n, s.lo, s.hi, e.args[2]->pos, "源");
        const std::string t = NewTemp();
        Emit(kArySearch, t, s.name, EmitExpr(val), IrValue(n),
             ir::PackElemBounds(0, s.lo));
        *result = t;
        return true;
    }
    if (opn == kAryFill) {  // FMOV：整槽填充，值形态与元素形态必须一致
        if (argc != 3)
            Fail(e.pos, "FMOV 需要 3 个实参（目标数组, 填充值, 个数 N）");
        const AryBase d = aryArg(*e.args[0], "目标");
        const StExpr& val = *e.args[1];
        if (TypeOfExpr(val).IsString())
            Fail(val.pos, "FMOV 的填充值不支持字符串");
        const long long n =
            ConstIntArg(*e.args[2], "FMOV 的个数 N 必须是常量表达式");
        need(n, d.lo, d.hi, e.args[2]->pos, "目标");
        if (ExprIsReal(val) != d.real)
            Fail(val.pos, d.real ? "FMOV 的目标数组是实型，填充值也必须是 REAL/LREAL"
                                 : "FMOV 的目标数组是整型，填充值不能是 REAL/LREAL");
        Emit(kAryFill, d.name, ExprIsReal(val) ? EmitRealOperand(val)
                                               : EmitExpr(val),
             "", IrValue(n), ir::PackElemBounds(d.lo, 0));
        *result = retCount(n);
        return true;
    }
    if (opn == kAryCopy) {  // BMOV：整槽块拷贝（源/目标元素形态必须一致）
        if (argc != 3)
            Fail(e.pos, "BMOV 需要 3 个实参（目标数组, 源数组, 个数 N）");
        const AryBase d = aryArg(*e.args[0], "目标");
        const AryBase s = aryArg(*e.args[1], "源");
        const long long n =
            ConstIntArg(*e.args[2], "BMOV 的个数 N 必须是常量表达式");
        need(n, d.lo, d.hi, e.args[2]->pos, "目标");
        need(n, s.lo, s.hi, e.args[2]->pos, "源");
        if (d.real != s.real)
            Fail(e.pos, "BMOV 的源与目标元素形态必须一致（同为整型或同为实型）");
        Emit(kAryCopy, d.name, s.name, "", IrValue(n),
             ir::PackElemBounds(d.lo, s.lo));
        *result = retCount(n);
        return true;
    }
    // WTOB / BTOW：字 ↔ 字节（2N 个元素一侧做容量核对）
    const char* sig = opn == kWtoB ? "WTOB 需要 3 个实参（目标字节数组, 源字数组, 字数 N）"
                                    : "BTOW 需要 3 个实参（目标字数组, 源字节数组, 字数 N）";
    if (argc != 3) Fail(e.pos, sig);
    const AryBase d = aryArg(*e.args[0], "目标");
    const AryBase s = aryArg(*e.args[1], "源");
    const long long n = ConstIntArg(*e.args[2], e.callee + " 的个数 N 必须是常量表达式");
    if (d.real || s.real)
        Fail(e.pos, std::string(opn == kWtoB ? "WTOB" : "BTOW") + " 只支持整型数组");
    if (opn == kWtoB) {
        need(n, s.lo, s.hi, e.args[2]->pos, "源");
        need(2 * n, d.lo, d.hi, e.args[2]->pos, "目标");
    } else {
        need(2 * n, s.lo, s.hi, e.args[2]->pos, "源");
        need(n, d.lo, d.hi, e.args[2]->pos, "目标");
    }
    Emit(opn, d.name, s.name, "", IrValue(n), ir::PackElemBounds(d.lo, s.lo));
    *result = retCount(n);
    return true;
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
        e.name.find('#') == std::string::npos && IsKnownName(e.name)) {
        std::string canon;
        const TypeInfo t = VarType(e.name, e.pos, &canon);
        if (t.k == TypeInfo::K::Struct)
            Fail(e.pos, "结构体 '" + e.name +
                            "' 不能整体参与表达式运算（请访问具体成员或整体赋值）");
        if (t.IsFbInstance()) Fail(e.pos, FbInstanceUseMsg(canon, t.name));
        // 引用不参与"整槽拷贝"：拷过去的是地址数字（未绑定就是 0），值是静默错的。
        // 交回 EmitExpr 的引用快路发 OP_DEREF_LOAD —— 未绑定时那是运行期故障并停段，
        // 而不是把一个 0 当成被指变量的值。
        if (!t.IsReference()) {
            EmitSubrangeTrap(dstType, canon, who);
            Emit(kVarToVar, dst, canon);
            return;
        }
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

// ---- OOP：声明/类校验 ----

// Dir 的显式映射：公共头（StEngine.hpp）不能包含 StAst.hpp，所以只能用 int 承载。
// 顺序与 st::StVarDecl::Dir 一一对应，改一处必须改两处 —— 这里放一个 static_assert
// 挡不住（枚举值不能直接断言两者同序），所以映射用 switch，编译器会在加值时报警告。
static int DirToInt(StVarDecl::Dir d) {
    switch (d) {
    case StVarDecl::Dir::Internal: return 0;
    case StVarDecl::Dir::In:       return 1;
    case StVarDecl::Dir::Out:      return 2;
    case StVarDecl::Dir::InOut:    return 3;
    case StVarDecl::Dir::Temp:     return 4;
    case StVarDecl::Dir::Global:   return 5;
    case StVarDecl::Dir::External: return 6;
    case StVarDecl::Dir::Stat:     return 7;
    }
    return 0;
}
static StVarDecl::Dir IntToDir(int v) {
    switch (v) {
    case 1:  return StVarDecl::Dir::In;
    case 2:  return StVarDecl::Dir::Out;
    case 3:  return StVarDecl::Dir::InOut;
    case 4:  return StVarDecl::Dir::Temp;
    case 5:  return StVarDecl::Dir::Global;
    case 6:  return StVarDecl::Dir::External;
    case 7:  return StVarDecl::Dir::Stat;
    default: return StVarDecl::Dir::Internal;
    }
}

StFbMember ToFbMember(const StVarDecl& d) {
    StFbMember m;
    m.name = d.name;
    m.type = d.type;
    m.dims = d.dims;
    m.strLen = d.strLen;
    m.isPointer = d.isPointer;
    m.isReference = d.isReference;
    m.ptrDepth = d.ptrDepth;
    m.dir = DirToInt(d.dir);
    m.hasSub = d.hasSub;
    m.subLo = d.subLo;
    m.subHi = d.subHi;
    m.addr = d.addr;
    m.incompleteAddr = d.incompleteAddr;
    m.retain = d.retain;
    m.persistent = d.persistent;
    m.constant = d.constant;
    m.edge = d.edge;
    m.hasInit = d.hasInit;
    m.init = d.init;
    m.initBitString = d.initBitString;
    m.enumInit = d.enumInit;
    m.arrayInit = d.arrayInit;
    m.arrayInitEnums = d.arrayInitEnums;
    m.line = d.pos.line;
    m.col = d.pos.col;
    return m;
}

StVarDecl FromFbMember(const StFbMember& m) {
    StVarDecl d;
    d.name = m.name;
    d.type = m.type;
    d.dims = m.dims;
    d.strLen = m.strLen;
    d.isPointer = m.isPointer;
    d.isReference = m.isReference;
    d.ptrDepth = m.ptrDepth;
    d.dir = IntToDir(m.dir);
    d.hasSub = m.hasSub;
    d.subLo = m.subLo;
    d.subHi = m.subHi;
    d.addr = m.addr;
    d.incompleteAddr = m.incompleteAddr;
    d.retain = m.retain;
    d.persistent = m.persistent;
    d.constant = m.constant;
    d.edge = m.edge;
    d.hasInit = m.hasInit;
    d.init = m.init;
    d.initBitString = m.initBitString;
    d.enumInit = m.enumInit;
    d.arrayInit = m.arrayInit;
    d.arrayInitEnums = m.arrayInitEnums;
    d.pos = StPos{m.line, m.col};
    return d;
}

std::vector<StFbMember> FbMembersOf(const std::vector<StVarDecl>& decls) {
    std::vector<StFbMember> out;
    for (const StVarDecl& d : decls) {
        if (d.dir == StVarDecl::Dir::Temp || d.dir == StVarDecl::Dir::Global ||
            d.dir == StVarDecl::Dir::External)
            continue;
        out.push_back(ToFbMember(d));
    }
    return out;
}

std::string MethodFlatName(const std::string& owner, const std::string& method) {
    return owner + "_" + method;
}

// 一条 VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT 声明 -> 签名用的 StParamInfo。与
// MethodStubSignature 的 push() 同口径，但不需要类型表（"逐项一致"的比对只看
// 名字/类型/维度/容量，结构体的 agg 标记不参与判定）。
static StParamInfo ParamInfoOfDecl(const StVarDecl& d) {
    StParamInfo p;
    p.name = d.name;
    p.type = d.type;
    p.generic = d.generic;
    p.hasSub = d.hasSub;
    p.subLo = d.subLo;
    p.subHi = d.subHi;
    if (!d.dims.empty()) { p.agg = 2; p.dims = d.dims; }
    p.strCap = d.strLen;
    return p;
}

std::vector<StMethodInfo> MethodInfosOf(const std::string& owner,
                                        const std::vector<StMethodDecl>& decls) {
    std::vector<StMethodInfo> out;
    for (const StMethodDecl& md : decls) {
        StMethodInfo mi;
        mi.name = md.name;
        mi.flatName = MethodFlatName(owner, md.name);
        // 无返回值统一记成空串（与 FUNCTION 的 retType 口径一致：VOID 不算类型名）
        mi.retType = IEquals(md.retType, "VOID") ? std::string() : md.retType;
        mi.retStrLen = md.retStrLen;
        // 形参表（只含三个接口方向；VAR/VAR_TEMP/... 是每次调用的局部量，不是签名）
        for (const StVarDecl& d : md.decls) {
            if (d.dir != StVarDecl::Dir::In && d.dir != StVarDecl::Dir::Out &&
                d.dir != StVarDecl::Dir::InOut)
                continue;
            mi.params.push_back(ParamInfoOfDecl(d));
        }
        mi.access = md.access;
        mi.isAbstract = md.isAbstract;
        mi.isOverride = md.isOverride;
        mi.isFinal = md.isFinal;
        out.push_back(std::move(mi));
    }
    return out;
}

// OVERRIDE 的签名兼容：返回类型 + 形参列表（名字与类型）必须逐项一致。
// 为什么必须查：调用点按**静态解算到的那份签名**对位实参、按形参类型注入临时槽，
// 而被调体是按它自己的声明生成的。签名不一致 = 实参按 A 的形参注入、体按 B 的
// 形参读，静默串位（这是"能跑但结果莫名其妙的错"那一类，必须在编译期拦住）。
void StCodegen::CheckOverrideSignature(const StMethodInfo& bm, const std::string& owner,
                                       const StMethodDecl& m) {
    const StPouSignature* bs = FindCallee(bm.flatName);
    if (bs == nullptr) return;   // 基类方法是 ABSTRACT（本来就没有实现可对）
    const std::string bret = bs->retType;
    const std::string dret = IEquals(m.retType, "VOID") ? std::string() : m.retType;
    if (!IEquals(bret, dret.c_str()))
        Fail(m.pos, "OVERRIDE '" + owner + "." + bm.name + "' 的返回类型必须与基类一致"
                    "（基类是 '" + (bret.empty() ? std::string("无返回值") : bret) +
                    "'，这里是 '" + (dret.empty() ? std::string("无返回值") : dret) + "'）");
    std::vector<std::string> bp, dp;
    for (const StParamInfo& p : bs->varDecls)
        if (!IsImplicitEnEno(p.name)) bp.push_back(p.name + " : " + p.type);
    for (const StVarDecl& d : m.decls) {
        if (d.dir != StVarDecl::Dir::In && d.dir != StVarDecl::Dir::Out &&
            d.dir != StVarDecl::Dir::InOut)
            continue;   // 方法局部量不是签名的一部分
        dp.push_back(d.name + " : " + d.type);
    }
    bool same = bp.size() == dp.size();
    if (same)
        for (size_t i = 0; i < bp.size(); ++i)
            if (!IEquals(bp[i], dp[i].c_str())) { same = false; break; }
    if (!same) {
        auto join = [](const std::vector<std::string>& v) {
            std::string s;
            for (const auto& x : v) s += (s.empty() ? "" : ", ") + x;
            return s.empty() ? std::string("无") : s;
        };
        Fail(m.pos, "OVERRIDE '" + owner + "." + bm.name + "' 的形参必须与基类一致"
                    "（基类：" + join(bp) + "；这里：" + join(dp) + "）");
    }
}

// 编译期的类级校验：EXTENDS 的合法性（基类存在/非 FINAL）、成员不重名、
// OVERRIDE 的配对与签名、以及"非抽象类必须把继承来的抽象方法都实现掉"。
// 全部在**编译期**兜住：本实现是静态分派，调用点必须能静态找到具体实现，
// 找不到就编译不过（不留到装载期 StLink 才报"未定义的 POU"）。
void StCodegen::ValidateClass(const StProgram& prog) {
    if (prog.kind != StPouKind::FunctionBlock) return;

    // 基类链（近 -> 远）。基类的存在性与 FINAL 已由 StEngine::Compile 校验（它必须
    // 先解析基类才能把基类成员拼进声明段），这里只按名字把链拉出来，拉不到就断链。
    std::vector<const StPouSignature*> chain;
    for (const StPouSignature* c = prog.extendsName.empty()
                                       ? nullptr
                                       : FindCallee(prog.extendsName);
         c != nullptr && c->kind == StPouKind::FunctionBlock && chain.size() < 32;) {
        chain.push_back(c);
        if (c->extendsName.empty()) break;
        c = FindCallee(c->extendsName);
    }

    // 1) 本类声明的成员不能与继承来的重名（IEC：派生类不得重声明继承的变量）。
    //    放行的话会出现两个写同一个槽、初值互相覆盖的同名变量。prog.decls 的前
    //    oop_.inheritedDecls 条正是**基类**拼进来的，跳过它们（基类成员当然"和自己同名"）。
    for (size_t i = oop_.inheritedDecls; i < prog.decls.size(); ++i) {
        const StVarDecl& d = prog.decls[i];
        for (const StPouSignature* c : chain) {
            for (const StFbMember& bm : c->members)
                if (IEquals(bm.name, d.name.c_str()))
                    Fail(d.pos, "变量 '" + d.name + "' 与基类 '" + c->name +
                                    "' 的成员同名（继承来的成员已经有槽，重声明会得到"
                                    "两个写同一个槽、初值互相覆盖的同名变量）");
            for (const auto& bm : c->methods)
                if (IEquals(bm.name, d.name.c_str()))
                    Fail(d.pos, "变量 '" + d.name + "' 与基类 '" + c->name +
                                    "' 的方法同名（方法名与成员名共用一层作用域）");
        }
    }

    // 2) 方法声明：重名、与成员重名、OVERRIDE 的配对与签名
    std::vector<std::string> seenMethods;
    for (const StMethodDecl& m : prog.methods) {
        for (const StVarDecl& d : prog.decls)
            if (IEquals(d.name, m.name.c_str()))
                Fail(m.pos, "方法 '" + m.name + "' 与本类的变量/成员同名"
                            "（方法名与成员名共用一层作用域）");
        for (const auto& s : seenMethods)
            if (IEquals(s, m.name.c_str()))
                Fail(m.pos, "方法 '" + m.name + "' 重复定义");
        seenMethods.push_back(m.name);

        const StMethodInfo* overridden = nullptr;
        std::string overriddenOwner;
        for (const StPouSignature* c : chain) {
            for (const auto& bm : c->methods)
                if (IEquals(bm.name, m.name.c_str())) {
                    overridden = &bm;
                    overriddenOwner = c->name;
                    break;
                }
            if (overridden != nullptr) break;
        }
        if (m.isOverride) {
            if (overridden == nullptr)
                Fail(m.pos, "方法 '" + m.name + "' 标了 OVERRIDE，但继承链上（'" +
                                prog.extendsName + "' 往上的基类）没有同名方法");
            if (overridden->isFinal)
                Fail(m.pos, "不能 OVERRIDE '" + overriddenOwner + "." + overridden->name +
                                "'：它是 FINAL");
            if (overridden->isAbstract && m.isAbstract)
                Fail(m.pos, "方法 '" + m.name + "' 在基类 '" + overriddenOwner +
                                "' 里已经是 ABSTRACT，重写必须给出实现（不能再次声明为 "
                                "ABSTRACT）");
            CheckOverrideSignature(*overridden, overriddenOwner, m);
        } else if (overridden != nullptr) {
            Fail(m.pos, "基类 '" + overriddenOwner + "' 已有同名方法 '" +
                            overridden->name + "'，重写必须显式写 OVERRIDE"
                            "（IEC 语义：不写 OVERRIDE 就是另一个新方法，会静默隐藏"
                            "基类实现）");
        }
    }

    // 3) 非抽象类必须把继承来的抽象方法全部实现：本实现是静态分派，调用点要在
    //    编译期找到具体实现，找不到就编译不过 —— 所以这里必须拦住，而不是留给
    //    调用点报"abstract 没有实现"（那样错误落在用户没写错的地方）。
    if (!prog.isAbstract) {
        std::vector<std::string> names = seenMethods;
        for (const StPouSignature* c : chain)
            for (const auto& bm : c->methods) {
                bool dup = false;
                for (const auto& n : names)
                    if (IEquals(n, bm.name.c_str())) { dup = true; break; }
                if (!dup) names.push_back(bm.name);
            }
        for (const std::string& nm : names) {
            bool found = false;
            bool abstractImpl = false;
            std::string where;
            for (const StMethodDecl& m : prog.methods)
                if (IEquals(m.name, nm.c_str())) {
                    found = true;
                    abstractImpl = m.isAbstract;
                    where = prog.name;
                    break;
                }
            if (!found)
                for (const StPouSignature* c : chain) {
                    for (const auto& bm : c->methods)
                        if (IEquals(bm.name, nm.c_str())) {
                            found = true;
                            abstractImpl = bm.isAbstract;
                            where = c->name;
                            break;
                        }
                    if (found) break;
                }
            if (found && abstractImpl)
                Fail(prog.namePos, "FB '" + prog.name + "' 没有实现抽象方法 '" + nm +
                                       "'（在 '" + where + "' 里声明为 ABSTRACT）。本实现的 "
                                       "OOP 是**静态分派**：调用点必须在编译期找到具体实现，"
                                       "请在本类里 OVERRIDE 一个具体方法，或把本类也声明为 "
                                       "ABSTRACT");
        }
    }

    // 4) OOP M2：IMPLEMENTS 契约（纯编译期）。契约**沿继承链累积**：基类声明过的
    //    IMPLEMENTS 对派生类同样有效（IEC 语义：实现了接口是一种类型属性，会被继承），
    //    所以抽象基类可以把契约留给派生类，而具体类必须把它兑现。一次核对三件事：
    //    接口存在且确为 INTERFACE、接口的每个方法沿继承链都有**具体实现**、
    //    实现与接口的签名逐项一致。
    std::vector<std::pair<std::string, std::string>> contracts;   // (接口名, 声明者)
    auto addContract = [&contracts](const std::string& n, const std::string& who) {
        for (const auto& c : contracts)
            if (IEquals(c.first, n.c_str())) return;
        contracts.emplace_back(n, who);
    };
    for (const std::string& n : prog.implementsNames) addContract(n, prog.name);
    for (const StPouSignature* c : chain)
        for (const std::string& n : c->implementsNames) addContract(n, c->name);

    for (const auto& [ifaceName, declarer] : contracts) {
        const StPos at = (declarer == prog.name && !prog.implementsNames.empty())
                             ? prog.implementsPos
                             : prog.namePos;
        const StPouSignature* iface = FindCallee(ifaceName);
        if (iface == nullptr || iface->kind != StPouKind::Interface)
            // 带 symbol：接口可能排在调用方之后编译，宿主按依赖序重试时会再来一轮。
            FailUnresolved(at, "IMPLEMENTS 的接口 '" + ifaceName +
                                   "' 不是已编译的 INTERFACE（接口必须先编译成功；"
                                   "宿主按依赖序重试时会自动排顺序）",
                           ifaceName);
        // 契约清单 = 接口自身 + 沿它的 EXTENDS 链继承来的全部方法（子接口重名覆盖父接口，
        // 与 FB 的方法解析链同一条"最派生者胜"口径）。
        std::vector<const StMethodInfo*> wants;
        std::vector<std::string> owners;
        for (const StPouSignature* c = iface;
             c != nullptr && c->kind == StPouKind::Interface && wants.size() < 512;) {
            for (const StMethodInfo& im : c->methods) {
                bool dup = false;
                for (const StMethodInfo* w : wants)
                    if (IEquals(w->name, im.name.c_str())) { dup = true; break; }
                if (dup) continue;
                wants.push_back(&im);
                owners.push_back(c->name);
            }
            if (c->extendsName.empty()) break;
            c = FindCallee(c->extendsName);
        }
        for (size_t wi = 0; wi < wants.size(); ++wi) {
            const StMethodInfo& im = *wants[wi];
            // 实现点：本类 -> 基类链，第一个同名方法（与 OOP 的方法解析链同一条）。
            const StMethodDecl* own = nullptr;
            for (const StMethodDecl& m : prog.methods)
                if (IEquals(m.name, im.name.c_str())) { own = &m; break; }
            const StMethodInfo* inh = nullptr;
            if (own == nullptr)
                for (const StPouSignature* c : chain) {
                    for (const auto& bm : c->methods)
                        if (IEquals(bm.name, im.name.c_str())) { inh = &bm; break; }
                    if (inh != nullptr) break;
                }
            const bool concrete = own != nullptr ? !own->isAbstract
                                                 : (inh != nullptr && !inh->isAbstract);
            if (!concrete) {
                if (prog.isAbstract) continue;   // 抽象类把契约留给派生类
                Fail(prog.namePos, "FB '" + prog.name + "' 声明了 IMPLEMENTS '" + ifaceName +
                                       "'（来自 '" + declarer + "'），但没有实现接口方法 '" +
                                       im.name + "'（契约来自接口 '" + owners[wi] + "'）。请在本"
                                       "类里写出该方法，或把本类也声明为 ABSTRACT");
            }
            // 签名逐项一致：返回类型 + 形参（名字与类型）。
            std::vector<std::string> wp, gp;
            for (const StParamInfo& p : im.params) wp.push_back(p.name + " : " + p.type);
            std::string wret = im.retType, gret;
            if (own != nullptr) {
                for (const StVarDecl& d : own->decls) {
                    if (d.dir != StVarDecl::Dir::In && d.dir != StVarDecl::Dir::Out &&
                        d.dir != StVarDecl::Dir::InOut)
                        continue;
                    gp.push_back(d.name + " : " + d.type);
                }
                gret = IEquals(own->retType, "VOID") ? std::string() : own->retType;
            } else {
                for (const StParamInfo& p : inh->params) gp.push_back(p.name + " : " + p.type);
                gret = inh->retType;
            }
            bool same = IEquals(wret, gret.c_str()) && wp.size() == gp.size();
            if (same)
                for (size_t k = 0; k < wp.size(); ++k)
                    if (!IEquals(wp[k], gp[k].c_str())) { same = false; break; }
            if (!same) {
                auto join = [](const std::vector<std::string>& v) {
                    std::string s;
                    for (const auto& x : v) s += (s.empty() ? "" : ", ") + x;
                    return s.empty() ? std::string("无") : s;
                };
                Fail(own != nullptr ? own->pos : prog.namePos,
                     "FB '" + prog.name + "' 的 '" + im.name + "' 与接口 '" + owners[wi] +
                         "' 的签名不一致（接口：" +
                         (wret.empty() ? std::string("无返回值") : wret) + " " + join(wp) +
                         "；这里：" + (gret.empty() ? std::string("无返回值") : gret) + " " +
                         join(gp) + "）");
            }
        }
    }
}

void StCodegen::Run(const StProgram& prog, std::vector<IrOp>& out, RunResult& result) {
    out_ = &out;
    curLine_ = -1;
    lines_.clear();
    returnFixups_.clear();
    continueFixups_.clear();
    labelPcs_.clear();
    jmpFixups_.clear();
    // OOP M2：INTERFACE 只有方法签名，**不产码**（运行期零表示）。这里只把方法表
    // 交回签名表供宿主登记；IMPLEMENTS 的契约核对在 ValidateClass 里做。
    if (prog.kind == StPouKind::Interface) {
        result.extendsName = prog.extendsName;
        result.methodDecls = MethodInfosOf(prog.name, prog.methods);
        return;
    }
    // 类级校验（EXTENDS/OVERRIDE/ABSTRACT/FINAL）——必须排在声明段处理之前：
    // 它决定"这个方法/成员是否合法"，也决定后面要不要报"抽象方法没实现"。
    ValidateClass(prog);
    // 与标准"运算符函数"同名的 POU 必须点名报错：调用点会把 ADD(x, y) 这类写法
    // 折成运算符，用户改自己那个同名 FUNCTION 的源码不会生效（matiec 里这些名字
    // 也是保留的标准函数名）
    if (StIsOpFuncName(prog.name))
        Fail(prog.namePos, "POU 名 '" + prog.name +
                               "' 与 IEC 标准运算符函数同名（ADD/SUB/…/MOVE），"
                               "调用会按运算符解析，请改名");

    // OOP：登记 __self 伪变量与成员别名（详见 stengine/include 的 OOP 段说明）。
    // FB 自己的体与它的 METHOD 用的是**同一套槽名**：FB 体里的裸成员名由 StLink
    // 前缀成 <实例>_<成员>，方法体里的 <__self>_<成员> 也折回同一个槽。
    if (!SelfPrefix().empty()) {
        TypeInfo selfTy;
        selfTy.k = TypeInfo::K::FbInstance;
        selfTy.name = selfClass_;
        varTypes_[SelfPrefix()] = selfTy;
        // THIS 与 __self 是同一个东西（THIS.x ≡ x ≡ __self.x）
        canonNames_.emplace("this", SelfPrefix());
        selfAlias_.clear();
        if (selfMembers_ != nullptr)
            for (const StFbMember& m : *selfMembers_)
                selfAlias_[ToLowerCopy(m.name)] =
                    SelfAlias{SelfPrefix() + "_" + m.name,
                              TypeOfFbMember(m, StPos{m.line, m.col})};
    }

    for (const auto& d : prog.decls) {
        auto dup = canonNames_.find(ToLowerCopy(d.name));
        if (dup != canonNames_.end())
            Fail(d.pos, "重复声明变量 '" + d.name + "'（与 '" + dup->second +
                            "' 冲突，标识符不区分大小写）");
        // 方法局部/形参遮住同名成员：合法（与 matiec 的作用域口径一致），但要
        // 说出来 —— 否则"我明明写的是成员 x，怎么读到的是形参"只能靠猜。
        // 只在**方法**里判：FB 自己的声明段就是成员表本身（每个成员当然"和自己同名"），
        // 在那里提醒一次等于把每个 FB 的每条输入都变成一条噪声。
        if (kind_ == StPouKind::Function && selfAlias_.count(ToLowerCopy(d.name)))
            result.warnings.push_back(
                {pou_, d.pos.line, d.pos.col,
                 "局部声明 '" + d.name + "' 遮住了本类的同名成员：本 POU 里这个名字"
                 "指的是局部量；要访问成员请写 THIS." + d.name, ""});
        TypeInfo t;
        const StPouSignature* fb = nullptr;
        if ((types_ != nullptr && types_->HasType(d.type)) || StIsBasicType(d.type)) {
            t = ResolveType(d.type, d.pos);
        } else if ((fb = FindCallee(d.type)) != nullptr &&
                   fb->kind == StPouKind::Interface) {
            // OOP M2：接口是**编译期契约**，没有实例也没有状态 —— 它不能被声明成变量
            // （IEC 第 3 版的接口引用变量本实现不做：FB 实例不是值，静态分派已完备）。
            Fail(d.pos, "INTERFACE '" + fb->name + "' 不能作为变量类型（接口是编译期契约，"
                            "没有实例也没有状态；请声明成实现了它的 FUNCTION_BLOCK 实例）");
        } else if ((fb = FindCallee(d.type)) != nullptr &&
                   fb->kind == StPouKind::FunctionBlock) {
            // FB 实例声明：类型名指向已编译的 FUNCTION_BLOCK，而不是 TYPE 声明的
            // 数据类型。实例状态由调用在装载期按 "<实例名>_<成员>" 前缀铺开，因此
            // 这里只登记类型身份（实例名既是调用语句的被调者，也是展开前缀）。
            if (d.isPointer || !d.dims.empty())
                Fail(d.pos, "FB 实例 '" + d.name + "' 不能声明为指针/数组");
            if (d.hasInit)
                Fail(d.pos, "FB 实例 '" + d.name + "' 不能有初值（状态由每次调用维护）");
            // ABSTRACT 类不能实例化（IEC 语义）：抽象类只是"接口 + 部分实现"，
            // 被调体可能有没实现的方法，调用点会静态解算失败。在这里拦下来，
            // 报错落在"声明实例"这一行而不是某个调用点上。
            if (fb->isAbstract)
                Fail(d.pos, "FB 实例 '" + d.name + "' 的类型 '" + fb->name +
                                "' 是 ABSTRACT（抽象功能块），不能实例化；请声明成实现了"
                                "它的派生类的实例");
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
        if (d.isPointer || d.isReference) {
            // POINTER TO T / REFERENCE TO T：T 必须是本版本可解析的类型；两者本身
            // 都按整数槽承载（值为"槽编号 + 1"，0 = NULL/未绑定）。区别在使用侧：
            // 引用隐式解引用（见 EmitExpr/EmitAssign 的 IsReference 分支）。
            // 指向数组的指针合法：dims 挂在指针类型上，解引用后还原成 K::Array
            // （元素访问 pa^[i] 走 OP_ELEM_VBASE）；多级 REF_TO 由 ptrDepth 承载。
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
            pt.ptrDepth = d.ptrDepth;
            pt.dims = d.dims;       // POINTER TO ARRAY[..] OF T：指向数组的维度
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
        } else if (t.k == TypeInfo::K::Struct) {
            // 结构体形参：VAR_INPUT 按值逐槽拷入（EmitAggCopy/聚合计划），
            // VAR_IN_OUT / VAR_OUTPUT 经 StLink 按聚合计划逐槽重定址/拷回
            // （IEC 61131-3 允许聚合输出）。
            varTypes_[d.name] = std::move(t);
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
        if (d.persistent) persistents_.insert(d.name);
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
        // 口径：FUNCTION 的形参只来自 VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT（标准
        // function_var_declarations 的裸 VAR 在解析侧已归入 Temp）；temp 归调用帧，
        // global/external 归资源作用域。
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
    // 聚合 VAR_INPUT（结构体/数组）的逐槽拷贝计划：StLink 不持类型表，叶子槽清单
    // 只能由编译器枚举。顺序/命名与 EmitStructCopy、数组平面名 "a[i][j].f" 完全一致，
    // StLink 只需按清单合成实参→形参的逐槽拷贝。
    for (const auto& p : result.inputDecls) {
        if (p.agg == 0) continue;
        StAggInputPlan plan;
        plan.formal = p.name;
        EnumerateAggSlots(FormalType(p), plan.leaves);
        result.inputAggPlans.push_back(std::move(plan));
    }
    // 聚合 VAR_OUTPUT 的逐槽拷回计划（IEC 61131-3 允许聚合输出）。聚合 VAR_IN_OUT
    // 走 StLink 的"铺体改址到实参"（inOutAgg 名单），不需要拷贝计划。
    for (const auto& p : result.outputDecls) {
        if (p.agg == 0) continue;
        StAggInputPlan plan;
        plan.formal = p.name;
        EnumerateAggSlots(FormalType(p), plan.leaves);
        result.outputAggPlans.push_back(std::move(plan));
    }
    for (const auto& n : retains_) result.retains.push_back(n);
    for (const auto& n : persistents_) result.persistents.push_back(n);
    for (const auto& n : constants_) result.constants.push_back(n);
    for (const auto& kv : addrOf_) result.addrOf.push_back(kv);
    result.incompleteLocs = incompleteLocs_;
    // OOP：把实例自我前缀、基类链、成员表与方法表交回签名表。派生 FB 编译时靠
    // fbMembers 重建基类的声明段（槽的创建与初值都挂在声明上），调用点靠
    // methodDecls 做继承链解算，装载期靠 selfVar 把 __self 折回实例前缀。
    result.selfVar = SelfPrefix();
    // 成员表对 PROGRAM 也导出：POU 子对象（动作/方法/属性）编译时要拿宿主的
    // 全部变量做 selfMembers（PROGRAM 宿主经 catalog 签名取，见 CompileMember）。
    result.fbMembers = FbMembersOf(prog.decls);
    if (kind_ == StPouKind::FunctionBlock) {
        result.extendsName = prog.extendsName;
        result.isAbstract = prog.isAbstract;
        result.isFinal = prog.isFinal;
        result.methodDecls = MethodInfosOf(prog.name, prog.methods);
    }
    if (kind_ == StPouKind::Function) {
        if (IEquals(returnType_, "VOID")) {
            // VOID 函数（matiec -b 扩展）：函数名不是返回值变量——不登记它，
            // 体内写 "f := x" 会按未声明变量报错；retVar 留空是"无返回值"标记，
            // 调用点（EmitPouCall/StLink）据此拒绝表达式位调用。retType 照记，
            // 宿主签名表里 "VOID" 不是基本类型，类型推断自然落回未标注。
            result.retType = returnType_;
        } else {
            // FUNCTION 语义：函数名即返回值变量（体内 `函数名 := 表达式` 赋返回值）
            if (canonNames_.count(ToLowerCopy(prog.name)))
                Fail(prog.namePos, "FUNCTION 返回值名 '" + prog.name +
                                       "' 与变量声明冲突");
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
    }
    // OOP：方法体首补一遍**类状态**（实例成员的声明初值）；FB 自己的体由下面的
    // EmitInits(prog.decls) 覆盖同样的槽（同一个实例作用域的守卫，只生效一次）。
    if (kind_ == StPouKind::Function) EmitClassInits();
    EmitInits(prog.decls);
    EmitEdgeFilter();
    for (const auto& s : prog.body) EmitStmt(*s);
    // RETURN 跳转目标：POU 体末尾（RETURN 语义 = 终止本 POU 本轮执行，
    // FUNCTION 返回值为最后一次赋值，符合 IEC）
    const long long bodyEnd = Here();
    for (size_t at : returnFixups_) Fixup(at, bodyEnd);
    // JMP 的目标是标签处的下标：标签可能出现在 JMP 之后（向后跳），所以同样
    // 要等整段发完再回填。找不到标签就点名 —— 悄悄编成"跳到 0"会让整段体重跑，
    // 那是最难查的一类错（与对侧把错误塞成 {error} pragma 的立场一致：宁可报错）
    for (const auto& j : jmpFixups_) {
        auto it = labelPcs_.find(j.key);
        if (it == labelPcs_.end()) Fail(j.pos, "JMP 的目标标签 \"" + j.label + "\" 不存在");
        Fixup(j.at, it->second);
    }
    result.opLines = std::move(lines_);
    out_ = nullptr;
}

void StCodegen::EmitStmt(const StStmt& s) {
    curLine_ = s.pos.line;  // 本语句产生的 Op 归属该语句源码行（断点定位）
    switch (s.kind) {
    case StStmt::Kind::Empty: break;
    case StStmt::Kind::Assign: EmitAssign(s); break;
    case StStmt::Kind::RefAssign: EmitRefAssign(s); break;
    case StStmt::Kind::Call:
    case StStmt::Kind::MethodCall: EmitCallStmt(s); break;
    case StStmt::Kind::TaskCtl: EmitTaskCtl(s); break;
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
    case StStmt::Kind::Label:
        EmitLabel(s);
        break;
    case StStmt::Kind::Jump:
        EmitJump(s);
        break;
    }
}

// 标签名按 IEC 标识符口径不区分大小写，所以比较前先就地折叠（只处理 ASCII，
// 与非 ASCII 标识符一律按原文互不混同 —— 与变量名的既有折叠规则同一取向）。
static std::string FoldLabelName(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (char c : s) r.push_back(c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c);
    return r;
}

void StCodegen::EmitLabel(const StStmt& s) {
    const std::string key = FoldLabelName(s.label);
    if (labelPcs_.count(key) != 0)
        Fail(s.pos, "标签 \"" + s.label + "\" 重复定义");
    // 标签自己不发 Op：Here() 就是"下一条语句的第一条 Op"，跳转literal 直接用它
    labelPcs_[key] = Here();
}

void StCodegen::EmitJump(const StStmt& s) {
    if (s.label.empty()) Fail(s.pos, "JMP 缺少标签名");
    const size_t at = static_cast<size_t>(Emit(kJmp));
    // label 存原文（诊断文案要按用户写的样子回显），key 存折叠后的比较键
    jmpFixups_.push_back(JmpFixup{s.label, FoldLabelName(s.label), at, s.pos});
}

// 调用语句（阶段 1 第 1 项的第二片）：FB 实例调用与 FUNCTION 语句调用。
// 被调者解析与 matiec 的 fb_invocation 同口径：先按名找 FB 实例变量，其实例声明
// 的类型名就是 FB 类型；找不到实例名再按 POU 名当 FUNCTION 调用。产出的 kStCall
// 与梯形图 ST_CALL 元件完全同形，交给同一个 StLink 展开器在装载期内联。
void StCodegen::EmitCallStmt(const StStmt& s) {
    // 方法调用语句（OOP）：接收者静态解算（与表达式位共用 ResolveMethodCall），
    // 之后的一切 —— 实参对位、临时槽注入、'=>' 输出、发射 ST_CALL —— 与 FUNCTION
    // 语句调用完全共用。必须排在**最前面**：变异型内建与 FB 实例解析都按名字抢，
    // 方法名恰好与某个内建/实例同名时会把调用解析错。
    if (s.kind == StStmt::Kind::MethodCall) {
        const MethodTarget mt = ResolveMethodCall(*s.target, s.callee, s.pos);
        EmitCallStmtResolved(s, *mt.sig, mt.prefix);
        return;
    }
    // 变异型内建的调用语句（ARY_ADD(...); BMOV(...); XCH(a, b); 一类）：先于
    // FB/POU 解析，求值结果（处理个数/交换值）直接丢弃，产码与表达式调用同形
    //（EmitArrayBuiltin）。形参名调用按 StBuiltinCallFormals 对位（与表达式
    // 调用同一张表）；不接受 '=>' 输出形参。
    if (FindCallee(s.callee) == nullptr && IsMutatorBuiltin(s.callee)) {
        size_t named = 0;
        for (const auto& ca : s.callArgs) {
            if (ca.isOutput)
                Fail(ca.pos, "内建函数 " + s.callee + " 不支持 '=>' 输出形参");
            if (!ca.formal.empty()) ++named;
        }
        if (named != 0 && named != s.callArgs.size())
            Fail(s.pos, s.callee + " 的形参名调用与位置调用不能混用");
        std::vector<const StCallArg*> ordered;
        if (named == 0) {
            for (const auto& ca : s.callArgs) ordered.push_back(&ca);
        } else {
            std::vector<std::string> formals;
            if (!StBuiltinCallFormals(s.callee, s.callArgs.size(), &formals))
                Fail(s.pos, "内部错误：内建函数 '" + s.callee +
                                "' 的形参名未登记（请补 StParser.cpp 的 "
                                "StBuiltinCallFormals）");
            if (formals.size() != s.callArgs.size())
                Fail(s.pos, s.callee + " 的实参个数不对：形参是 " +
                                std::to_string(formals.size()) + " 个，收到 " +
                                std::to_string(s.callArgs.size()) + " 个");
            std::vector<const StCallArg*> byFormal(formals.size(), nullptr);
            std::string avail;
            for (const std::string& f : formals) avail += (avail.empty() ? "" : ", ") + f;
            for (const auto& ca : s.callArgs) {
                size_t at = formals.size();
                for (size_t j = 0; j < formals.size(); ++j)
                    if (IEquals(ca.formal, formals[j].c_str())) { at = j; break; }
                if (at == formals.size())
                    Fail(ca.pos, s.callee + " 没有形参 '" + ca.formal + "'（可用：" +
                                     avail + "）");
                if (byFormal[at] != nullptr)
                    Fail(ca.pos, "形参 '" + formals[at] + "' 给了两次");
                byFormal[at] = &ca;
            }
            ordered = std::move(byFormal);
        }
        BuiltinCallView v;
        v.callee = s.callee;
        v.pos = s.pos;
        for (const auto* ca : ordered) v.args.push_back(ca->value.get());
        std::string discard;
        if (!EmitArrayBuiltin(v, &discard))
            Fail(s.pos, "内部错误：'" + s.callee + "' 在变异型内建名单里但没有产码分支");
        return;
    }
    const StPouSignature* sig = nullptr;
    std::string inst;   // FB 实例前缀（= 实例变量名）；FUNCTION 留空 → 链接器给序号
    // 被调者解析：先按名字找 FB 实例变量（含方法体里的成员实例 __self_<成员>），
    // 其实例声明的类型名就是 FB 类型；找不到实例名再按 POU 名当 FUNCTION 调用。
    {
        std::string instName;
        TypeInfo instType;
        auto vit = canonNames_.find(ToLowerCopy(s.callee));
        if (vit != canonNames_.end()) {
            instName = vit->second;
            const auto tv = varTypes_.find(instName);
            if (tv != varTypes_.end()) instType = tv->second;
        } else {
            const auto sa = selfAlias_.find(ToLowerCopy(s.callee));
            if (sa != selfAlias_.end()) {
                instName = sa->second.flat;   // "__self_<成员>"：展开期折回实例前缀
                instType = sa->second.type;
            }
        }
        if (!instName.empty()) {
            if (!instType.IsFbInstance())
                Fail(s.pos, "'" + instName + "' 是变量（" + instType.name +
                                "），不是 FB 实例，不能被调用");
            inst = instName;
            sig = FindCallee(instType.name);
            if (sig == nullptr)
                FailUnresolved(s.pos, "FB 实例 '" + inst + "' 的类型 '" + instType.name +
                                          "' 不在可调用 POU 表里（被调 FB 必须先编译成功）",
                               instType.name);
        } else {
            sig = FindCallee(s.callee);
            if (sig == nullptr) {
                // OOP：本类有同名方法时给一条点名的提示 —— 直接写 `M(...)` 是最容易踩的
                // 地方（FUNCTION 的"函数名即返回值变量"约定让方法名同时是一个变量名，
                // 所以这里不能按隐式 this 静默解析，否则 `M := M()` 的语义要重新定义）。
                if (!selfClass_.empty() && selfMethods_ != nullptr)
                    for (const StMethodInfo& mi : *selfMethods_)
                        if (IEquals(mi.name, s.callee.c_str()))
                            Fail(s.pos, "本类的方法请写成 THIS." + mi.name + "(...)（方法体里的 '" +
                                            mi.name + "' 是返回值变量，直接写 " + mi.name +
                                            "(...) 会与它冲突；静态分派下接收者必须显式给）");
                FailUnresolved(s.pos, "未声明的 POU 或 FB 实例 '" + s.callee +
                                          "'（FB 调用要先声明同名实例，如 " + s.callee +
                                          " : TON;）",
                               s.callee);
            }
        }
    }
    EmitCallStmtResolved(s, *sig, inst);
}

// 调用语句的共用尾巴：被调签名与实例前缀已经解析好（FB 实例 / FUNCTION / 方法
// 三条路都汇到这里），剩下的是实参对位、临时槽注入与 ST_CALL 发射 —— 只有一份，
// 三种被调者的实参语义必须完全一致。
void StCodegen::EmitCallStmtResolved(const StStmt& s, const StPouSignature& sigRef,
                                     const std::string& inst) {
    const StPouSignature* sig = &sigRef;
    // INTERFACE 是编译期契约，没有体也没有实例：语句位调用同样必须点名拒绝（与
    // EmitPouCall 的表达式位判定同一口径），否则会发出一条指向空体 POU 的 ST_CALL。
    if (sig->kind == StPouKind::Interface)
        Fail(s.pos, "INTERFACE '" + sig->name + "' 只有方法签名、没有实现，不能被调用；"
                        "请声明一个实现了它的 FUNCTION_BLOCK 实例来调用");
    const bool isFb = sig->kind == StPouKind::FunctionBlock;

    // 形参查找：先精确（不区分大小写）命中；再回退标准引脚别名（CTU 的 R→RESET
    // 等）。**必须走 StFindFormal**：common 的展开器认别名，codegen 这条独立的
    // 解析路径不认的话，ST 源码里的 `CTU1(CU := x, R := 1)` 会在编译阶段报
    // "没有形参 R"，走不到展开器那条兼容路径 —— 别名就等于没做。
    // canon 取回**声明处拼写**（别名映射后的新名），下面拼前缀槽名要用它。
    auto findParam = [](const std::vector<StParamInfo>& v,
                        const std::string& nm) -> const StParamInfo* {
        for (const auto& p : v)
            if (IEquals(p.name, nm.c_str())) return &p;
        // 别名回退：把 nm 当旧名，在表里找它对应的新名
        const char* alias = ladderapp::StFormalAlias(nm);
        if (alias != nullptr)
            for (const auto& p : v)
                if (IEquals(p.name, alias)) return &p;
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
        bool negated = false;   // NOT 取反输出绑定（fb(NOT ENO => err)）
    };
    std::vector<PendingOut> pending;
    size_t positional = 0;   // 位置实参游标（FB 按 inputs、FUNCTION 按 varDecls 顺序）

    for (const StCallArg& a : s.callArgs) {
        const std::vector<StParamInfo>& formals = isFb ? sig->inputs : sig->varDecls;
        const StParamInfo* param = nullptr;
        if (a.formal.empty()) {
            // 位置实参按声明顺序绑到**输入形参表**：FUNCTION 的形参域 = 全部 VAR
            // 声明；FB 的形参域 = VAR_INPUT（matiec 同口径：positional actuals 只
            // 绑 input_declarations，输出只能靠 => 或调用后读 inst.Q）。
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
        // 同一个形参不能绑两次。判重按**解析出来的形参**（param 指针）而不是
        // 调用方写的名字：`c(R := a, RESET := b)` 里两个名字经别名解析后指向
        // 同一个形参，只比字符串会放行，展开期才由 StLink 拦下（那已经晚了一步，
        // 而且报的是链接错误）。放在这里编译期就能点名。
        {
            bool already = false;
            for (const auto& pr : pairs)
                if (pr.first == formal) { already = true; break; }
            if (already)
                Fail(a.pos, "形参 '" + a.formal + "' 重复绑定（解析后是同一个形参 '" +
                                formal + "'，后一个会静默覆盖前一个）");
        }
        // 泛型形参：实参类型必须满足约束。这道检查是泛型机制**唯一**的落实点 ——
        // 泛型体按整数形态生成（见 ResolveType 的泛型分支），所以放进来一个浮点
        // 实参就等于让一段按整数算的代码去读浮点槽，静默给出错值。
        if (param->generic != StGenericClass::None) {
            const TypeInfo aty = TypeOfExpr(*a.value);
            const StBasicType ab = aty.Basic();
            const bool isLit = a.value->kind == StExprKind::Literal;
            const bool litReal = isLit && a.value->literal.IsReal();
            const bool litStr = isLit && a.value->literal.IsStr();
            bool ok = false;
            std::string got;
            if (ab != StBasicType::Unknown) {
                ok = StGenericAccepts(param->generic, ab);
                got = "'" + aty.name + "'";
            } else if (isLit && !litReal && !litStr) {
                // 无类型标注的字面量：整数值（含 2#/16# 位串写法）落在四个整数族
                // 约束里都成立。实数字面量与字符串字面量不成立 —— 它们的形态不是整数。
                ok = true;
                got = "整数字面量";
            } else if (litReal) {
                got = "实数字面量";
            } else if (litStr) {
                got = "字符串字面量";
            } else {
                got = "未标注类型的表达式";
            }
            if (!ok)
                Fail(a.pos, "泛型形参 '" + formal + "'（" +
                                StGenericName(param->generic) + "）不接受 " + got +
                                "：本实现的泛型形参在体内按整数形态生成，只接受"
                                "整型/位串实参；浮点/字符串请改用具体类型，或在调用点"
                                "显式转换后再传");
        }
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
            const TypeInfo ft = FormalType(*param);
            if (ft.k == TypeInfo::K::Array || ft.k == TypeInfo::K::Struct) {
                // 聚合输出：不经过调用点临时槽 —— 调用点未必拿得到被调方类型表的
                // 完整形状，逐槽拷回由展开器用被调方自己的聚合计划直接落到目标。
                if (a.negated)
                    Fail(a.pos, "'NOT 形参 => 变量' 只能用于 BOOL 输出（聚合输出"
                                "不支持取反）");
                if (a.value->kind != StExprKind::Var)
                    Fail(a.pos, "'=>' 的右侧必须是变量");
                const AccessPath ap =
                    ResolveAccess(*a.value, a.value->suffix.size());
                if (ap.hasVarIdx || ap.hasBit)
                    Fail(a.pos, "'=>' 的目标必须是简单变量/常量下标元素"
                                "（不支持变量下标与位访问）");
                CheckAggCompatible(ap.type, ft, a.pos, formal, /*strictCap=*/false);
                pairs.push_back({formal, ap.flat});
                continue;
            }
            const std::string tmp = NewTemp();
            pending.push_back({a.value.get(), tmp, ft, a.pos, a.negated});
            pairs.push_back({formal, tmp});
            continue;
        }
        if (isInOut) {
            // VAR_IN_OUT 双向：展开器按名拷入 + 拷回，实参必须是简单变量
            if (a.value->kind != StExprKind::Var || !a.value->suffix.empty())
                Fail(a.pos, "VAR_IN_OUT 形参 '" + formal + "' 的实参必须是变量");
            const AccessPath ap = ResolveAccess(*a.value, 0);
            const TypeInfo ft = FormalType(*param);
            if (param->agg != 0) {
                // 聚合按引用：实参须是静态路径（裸变量/常量成员/常量下标元素）。
                // 变量下标实参需要把调用方的 ELEM_* 序列搬进被调体基名，暂不支持。
                if (ap.hasBit)
                    Fail(a.pos, "VAR_IN_OUT 形参 '" + formal +
                                    "' 的聚合实参不能是位访问");
                if (ap.hasVarIdx)
                    Fail(a.pos, "VAR_IN_OUT 形参 '" + formal +
                                    "' 的聚合实参暂不支持变量下标（请用裸变量或"
                                    "常量下标元素；动态元素传递留待后续版本）");
                if ((param->agg == 1 && ap.type.k != TypeInfo::K::Struct) ||
                    (param->agg == 2 && ap.type.k != TypeInfo::K::Array))
                    Fail(a.pos, "VAR_IN_OUT 形参 '" + formal + "' 是 " +
                                    (param->agg == 1 ? "结构体" : "数组") +
                                    "类型，实参 '" + ap.flat + "' 是 '" + ap.type.name +
                                    "'（按引用传递要求两侧同型）");
                CheckAggCompatible(ap.type, ft, a.pos, formal, /*strictCap=*/true);
                pairs.push_back({formal, ap.flat});
                continue;
            }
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
        if (param->agg != 0)
            // 聚合 VAR_INPUT：逐槽拷到临时空间，StLink 再按形参拷贝计划搬进前缀槽
            EmitAggCopy(tmp, *a.value, FormalType(*param), formal);
        else
            EmitCopy(tmp, *a.value, FormalType(*param), formal);
        pairs.push_back({formal, tmp});
    }

    // FUNCTION 的**显式**形参必须全部绑定：IEC 无默认值，漏绑会读到上一次调用的
    // 残留值。EN/ENO 例外（隐式接口，缺省由装载期注入 EN := TRUE）——它们被显式
    // 绑定（EN := … / ENO => …）时同样进了 pairs，计数要把这两个名字剔除，否则
    // "绑全显式形参 + 显式给 EN" 反而被误报缺参。
    if (!isFb) {
        size_t bound = 0;
        for (const auto& p : pairs)
            if (!IsImplicitEnEno(p.first)) ++bound;
        if (bound != ExplicitFormalCount(sig->varDecls)) {
            std::string want;
            for (const auto& p : sig->varDecls)
                if (!IsImplicitEnEno(p.name)) want += (want.empty() ? "" : ", ") + p.name;
            Fail(s.pos, sig->name + " 需要绑定全部 " +
                            std::to_string(ExplicitFormalCount(sig->varDecls)) +
                            " 个形参（" + (want.empty() ? std::string("无参") : want) +
                            "），已绑定 " + std::to_string(bound) +
                            " 个（EN/ENO 不在此列）");
        }
    }

    EmitStCallOp(s.pos, sig->name, inst, pairs);

    for (const PendingOut& o : pending) {
        if (o.dst->kind != StExprKind::Var)
            Fail(o.pos, "'=>' 的右侧必须是变量");
        const AccessPath ap = ResolveAccess(*o.dst, o.dst->suffix.size());
        if (ap.hasVarIdx || ap.hasBit)
            Fail(o.pos, "'=>' 的目标必须是简单变量/常量下标元素"
                        "（不支持变量下标与位访问）");
        // NOT 取反输出（matiec 的 not_paramassign）：只对 BOOL 输出合法，
        // 拷贝前先取反（kNot：0/1 两态的逻辑非）。
        std::string srcSlot = o.tmp;
        if (o.negated) {
            if (o.ty.Basic() != StBasicType::Bool)
                Fail(o.pos, "'NOT 形参 => 变量' 只能用于 BOOL 输出（形参类型是 '" +
                                o.ty.name + "'）");
            const std::string n = NewTemp();
            Emit(kNot, n, o.tmp);
            srcSlot = n;
        }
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
            Emit(kDerefStore, ap.flat, srcSlot);
            continue;
        }
        const StBasicType b = tgt.Basic();
        const int copyOp = tgt.IsString()
                               ? kStrAssign
                               : (b == StBasicType::Real || b == StBasicType::Lreal)
                                     ? kFVarToVar
                                     : kVarToVar;
        Emit(copyOp, ap.flat, srcSlot, "", IrValue(),
             tgt.IsString() ? tgt.StrAux() : 0);
    }

    // ENO 沿调用链上溯：被调方的 ENO 为假 ⇒ 调用方的 ENO 跟着为假。缺这一步，
    // "这次调用失败了"在 POU 边界上就被丢掉，上层只能读到上一次调用的残留值。
    // 两条限定与 InjectEnEno 的判据一一对应：
    //   - 只对 FB 实例的**语句**调用做：FUNCTION 作表达式调用时没有语句位可插指令；
    //   - 只对调用方自己有 ENO 做：PROGRAM 由任务驱动，没有 EN/ENO 这一对。
    // 正常路径上被调 ENO 恒真（体首 ENO := EN，而 EN 缺省注入 TRUE），所以这一条
    // 不会改变既有程序的取值。
    if (isFb && !inst.empty() && kind_ != StPouKind::Program) {
        bool calleeHasEno = false;
        for (const auto& o : sig->outputs) {
            std::string up;
            for (char c : o.name)
                up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
            if (up == "ENO") { calleeHasEno = true; break; }
        }
        if (calleeHasEno) {
            const std::string calleeEno = inst + "_ENO";
            const std::string t = NewTemp();
            Emit(kAnd, t, "ENO", calleeEno);   // 0/1 两态，AND 即"两边都为真才真"
            Emit(kVarToVar, "ENO", t);
        }
    }
}

// 任务服务调用（IEC 61131-3 的 t.STOP()/t.START()/t.RESET()）。三个服务在协作式
// 单线程调度里都有明确定义；其余点名拒绝，不做"收下来什么都不干"：
//   KILL/ABORT —— 丢弃正在执行的激活要每条指令查检查点，本解释器没有；
//   WAIT/UWAIT —— 同一线程里等另一个任务 = 等自己这一拍跑完，纯自等。
// 复位只清任务的 ERROR/STOPPED 状态，**不动它的变量**：本项目一张平坦槽表按名字
// 共享，"复位一个任务的变量"会牵动别的 POU，做不得（IEC 的 RESET 语义要等每实例
// 作用域落地才谈得上）。
void StCodegen::EmitTaskCtl(const StStmt& s) {
    int which = -1;
    if (s.service == "STOP") which = 0;
    else if (s.service == "START") which = 1;
    else if (s.service == "RESET") which = 2;
    else if (s.service == "KILL" || s.service == "ABORT")
        Fail(s.pos, s.task + "." + s.service + "() 本版本不提供：调度是单线程协作式的，"
                    "正在执行的那次激活没法中途丢弃（要每条指令查检查点）。"
                    "停一个任务请用 " + s.task + ".STOP()");
    else
        Fail(s.pos, s.task + "." + s.service + "() 本版本不提供：单线程里等另一个任务"
                    "等于等自己这一拍跑完。可用的服务是 STOP()/START()/RESET()");
    if (tasks_ == nullptr)
        Fail(s.pos, "编译器没拿到工程任务表，无法校验任务名 '" + s.task +
                        "'（装载期与编辑器语法检查都要把任务清单传进来，"
                        "否则会编出一个只有运行期才炸的调用）");
    bool found = false;
    std::string want;
    for (unsigned char ch : s.task)
        want += static_cast<char>(std::toupper(ch));
    for (const auto& n : *tasks_) {
        std::string up;
        for (unsigned char ch : n)
            up += static_cast<char>(std::toupper(ch));
        if (up == want) { found = true; break; }
    }
    if (!found)
        Fail(s.pos, "工程里没有任务 '" + s.task + "'（任务名来自工程 tasks 段或 "
                        "CONFIGURATION 里的 TASK；名字不区分大小写）");
    Emit(ir::OP_TASK_CTL, s.task, "", "", IrValue(), which);
}

// 右值是不是指针值：指针变量（含"解引用后仍是指针"的 p^ / DREF(pp)）、
// 取地址（&x / ADR / REF / LOC）、DREF(p)、NULL 字面量。写穿到指针槽
// （pp^ := … / DREF(pp) := …）时用它把关，普通数据表达式会被拒。
bool StCodegen::IsPointerValueExpr(const StExpr& e) {
    if (e.kind == StExprKind::Unary && e.uop == StUnaryOp::AddrOf) return true;
    if (e.kind == StExprKind::Call) {
        const std::string up = ToUpperCopy(e.callee);
        return up == "ADR" || up == "REF" || up == "LOC" || up == "DREF";
    }
    if (e.kind == StExprKind::Literal)
        return !e.literal.IsReal() && !e.literal.IsStr() && e.literal.AsInt() == 0;
    if (e.kind == StExprKind::Var) return TypeOfExpr(e).IsPointer();
    return false;
}

// p^ := v / pp^^ := v / DREF(p) := v 的公共写侧。k 是解引用层数：先把前 k-1 层
// 的指针值逐层取到临时槽（DEREF_LOAD），右值按 pointee 检查/转换进临时槽
// （pointee 仍是指针时直接取右值的指针值槽），最后对最内层发 DEREF_STORE。
void StCodegen::EmitDerefStore(const StPos& pos, const std::string& ptrSlot, int k,
                               const TypeInfo& pointee, const StExpr& value) {
    std::string cur = ptrSlot;
    for (int i = 1; i < k; ++i) {
        const std::string t = NewTemp();
        Emit(kDerefLoad, t, cur);
        cur = t;
    }
    std::string v;
    if (pointee.k == TypeInfo::K::Pointer) {
        // 写穿到指针槽：右值必须是指针值（指针变量、ADR/&x/REF/LOC、DREF、NULL）。
        // 指针值就是整数槽内容，整槽拷贝即赋值，不走 EmitCopy 的类型检查
        // （CheckImplicitIntConversion 对两侧 Unknown 本来就不拦，但语义上
        // "指针 = 数据"是错写，在这里点名）。
        if (!IsPointerValueExpr(value))
            Fail(pos, "这里需要指针值（指针变量、ADR/REF/LOC(x)、DREF(p) 或 NULL），"
                      "不能是普通数据表达式");
        v = EmitExpr(value);
    } else {
        TypeInfo pt = pointee;   // POINTER TO STRING[n]：按声明容量截断
        if (pt.k == TypeInfo::K::Array)
            Fail(pos, "数组指针的整体赋值（pa^ := ...）不支持：数组不是一等值，"
                      "请逐元素写 pa^[i] := ...");
        if (pt.k == TypeInfo::K::Struct)
            Fail(pos, "结构体指针的整体赋值（p^ := st）尚未支持，请逐成员经临时变量");
        v = NewTemp();
        EmitCopy(v, value, pt);
    }
    Emit(kDerefStore, cur, v);
}

void StCodegen::EmitAssign(const StStmt& s) {
    if (s.target->kind == StExprKind::Call) {
        // DREF(p) := v —— 函数式解引用作赋值目标（语义与 p^ := v 完全一致，
        // matiec -R 用户程序的常见写法）。语法层已限定调用名是 DREF 且单实参。
        if (!IEquals(s.target->callee, "DREF") || s.target->args.size() != 1 ||
            s.target->args[0]->kind != StExprKind::Var)
            Fail(s.pos, "内部错误：只有 DREF(指针) 能作赋值目标");
        const AccessPath ap = ResolveAccess(*s.target->args[0]);
        if (ap.hasVarIdx)
            Fail(s.pos, "DREF 的参数不能含变量下标或中途解引用（请用简单指针变量）");
        if (!ap.type.IsPointer())
            Fail(s.pos, "DREF 的参数 '" + s.target->args[0]->name +
                            "' 不是指针/引用类型");
        TypeInfo pointee = ap.type;
        pointee.ptrDepth -= 1;
        if (pointee.ptrDepth == 0) {
            const std::vector<StDim> dims = pointee.dims;
            const long long cap = pointee.strCap;
            pointee = ResolveType(pointee.name, s.pos);
            if (!dims.empty()) {
                pointee.k = TypeInfo::K::Array;
                pointee.dims = dims;
            }
            pointee.strCap = cap;
        }
        EmitDerefStore(s.pos, ap.flat, 1, pointee, *s.value);
        return;
    }
    if (s.target->kind != StExprKind::Var)
        Fail(s.pos, "内部错误：赋值目标必须是变量");
    if (!s.target->suffix.empty() &&
        s.target->suffix.back().kind == StSuffix::Kind::Deref) {
        // p^ := v / pp^^ := v —— 先按被指向类型做检查/转换写入一个临时槽，
        // 再整槽写回（中间层逐层 DEREF_LOAD，见 EmitDerefStore）
        TypeInfo pointee;
        int k = 1;
        const std::string ptr = PointerSlotOf(*s.target, s.pos, &pointee, &k);
        EmitDerefStore(s.pos, ptr, k, pointee, *s.value);
        return;
    }
    // 属性写优先（inst.P := v → Set 调用；不产生可写平面槽）
    if (TryPropertyAssign(s)) return;
    // 目标访问链校验 + 下标求值（先于右值，保证间接序列紧邻存储 Op）
    AccessPath ap = ResolveAccess(*s.target);
    // UNION 成员作赋值目标：ResolveAccess 已经把"基槽 -> 成员视图"的读转换发射
    // 出来，ap.flat 是那个视图临时槽。这里把右值写进临时槽，再按同一形态反向转
    // 回基槽 —— UNION 写成员 = 整段覆盖（标准不跟踪活跃成员），所以不需要读-改-写，
    // 也不能"保其余成员的位"（那会把一个未定义的位模式当成有意义的旧值）。
    if (!ap.unionBase.empty()) {
        if (ap.hasVarIdx || ap.hasBit || !ap.appends.empty())
            Fail(s.pos, "UNION 成员赋值不支持变量下标/位访问的组合（请用中间变量）");
        const std::string v = NewTemp();
        EmitCopy(v, *s.value, ap.type);
        const std::string back =
            EmitUnionView(v, ap.type, ap.unionBits, /*toMember=*/false);
        Emit(kVarToVar, ap.unionBase, back);
        return;
    }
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
    else if (ap.type.k == TypeInfo::K::Scalar) {
        const TypeInfo rvt = TypeOfExpr(*s.value);
        if (rvt.k == TypeInfo::K::Enum && IsStrictEnum(rvt.name))
            Fail(s.pos, "严格枚举 '" + rvt.name +
                            "'（{attribute 'strict'}）不能隐式赋给非枚举变量，请使用显式转换（如 TO_INT）");
    }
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
    if (ap.type.k == TypeInfo::K::Array && !ap.hasVarIdx) {
        // 数组整体赋值（war := wab.BIT 这类 FB 数出整组拷回 / 同型数组互拷）：
        // 与聚合形参同口径逐槽拷贝。没有这条会掉进下面的标量整槽快路，把数组
        // 基名当普通变量拷一格幽灵槽，元素一个也不落。
        if (s.value == nullptr || s.value->kind != StExprKind::Var)
            Fail(s.pos, "数组整体赋值的右值必须是同类型数组变量");
        AccessPath src = ResolveAccess(*s.value);
        if (src.type.k != TypeInfo::K::Array)
            Fail(s.pos, "数组整体赋值类型不匹配：右值不是数组");
        EmitAggCopy(ap.flat, *s.value, ap.type, ap.flat);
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

// IF/ELSIF/ELSE：改用纯跳转（JMP_IF_BIT_CLEAR + JMP，与 WHILE/FOR/CASE 同口径），
// 避免 IF 体内执行 EXIT/CONTINUE/RETURN/JMP 跳过 END_IF 导致解释器 ifDepth_ 泄漏。
void StCodegen::EmitIfBranches(const std::vector<StIfBranch>& branches, size_t i,
                               const std::vector<StStmtPtr>& elseBody) {
    curLine_ = branches[i].cond->pos.line;  // ELSIF 条件 Op 归属各分支行
    CheckBoolCondition(*branches[i].cond, i == 0 ? "IF 的条件" : "ELSIF 的条件");
    std::string cond = EmitExpr(*branches[i].cond);
    const size_t jFalse = static_cast<size_t>(Emit(kJmpIfBitClear, cond));
    EmitBody(branches[i].body);
    if (i + 1 < branches.size() || !elseBody.empty()) {
        const size_t jEnd = static_cast<size_t>(Emit(kJmp));
        Fixup(jFalse, Here());
        if (i + 1 < branches.size())
            EmitIfBranches(branches, i + 1, elseBody);
        else
            EmitBody(elseBody);
        Fixup(jEnd, Here());
    } else {
        Fixup(jFalse, Here());
    }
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

    // 标签重叠/重复检测（matiec 的 case_elements_check）：跨分支也算——
    // 重复标签意味着后写分支永远到不了，先给编译期错误比静默死代码好。
    std::vector<std::pair<long long, long long>> covered;
    auto checkCov = [&](long long lo, long long hi, const StPos& pos) {
        auto fmt = [](long long a, long long b) {
            return std::to_string(a) +
                   (b != a ? ".." + std::to_string(b) : std::string());
        };
        for (const auto& [a, b] : covered)
            if (lo <= b && hi >= a)
                Fail(pos, "CASE 标签 " + fmt(lo, hi) + " 与已有的标签 " + fmt(a, b) +
                          " 重叠或重复（每个值只能落在一个分支里）");
        covered.push_back({lo, hi});
    };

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
                if (IsQualifiedOnlyEnum(selType.name))
                    Fail(cb.pos, "枚举 '" + selType.name + "' 标注了 {attribute 'qualified_only'}，CASE 标签须使用 '" +
                                     selType.name + "#" + lb.text + "'");
                v = EnumValue(selType.name + "#" + lb.text, cb.pos);
            }
            checkCov(v, v, cb.pos);
            std::string tv = NewTemp();
            Emit(kVarToLit, tv, "", "", v);          // tmp := v
            Emit(kClearBit, bit);
            Emit(kIfEqVar, sel, tv);                 // IF sel == tmp
            Emit(kSetBit, bit);
            Emit(kEndIf);
            branchJumps[i].push_back(static_cast<size_t>(Emit(kJmpIfBitSet, bit)));
        }
        for (const StCaseRange& r : cb.ranges) {
            checkCov(r.lo, r.hi, cb.pos);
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

    // 动态步长：先拦截运行期 stp == 0（避免进入死循环锁死 PLC 扫描线程）
    std::string zeroTmp = NewTemp();
    Emit(kVarToLit, zeroTmp, "", "", 0);
    std::string zbit = NewTemp();
    Emit(kSetBit, zbit);
    Emit(kIfEqVar, stp, zeroTmp);
    Emit(kClearBit, zbit);
    Emit(kEndIf);
    const size_t jEndZero = static_cast<size_t>(Emit(kJmpIfBitClear, zbit));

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
    Fixup(jEndZero, end);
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
