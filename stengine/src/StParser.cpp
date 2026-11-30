#include "StParser.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdlib>

namespace ladderapp::st {

namespace {
constexpr const char* kKeywords[] = {
    "PROGRAM", "END_PROGRAM",
    "FUNCTION_BLOCK", "END_FUNCTION_BLOCK",
    "FUNCTION", "END_FUNCTION",
    "TYPE", "END_TYPE", "STRUCT", "END_STRUCT", "ARRAY",
    "VAR", "VAR_INPUT", "VAR_OUTPUT", "VAR_IN_OUT", "END_VAR",
    "VAR_TEMP", "VAR_GLOBAL", "VAR_EXTERNAL", "VAR_STAT",
    "IF", "THEN", "ELSIF", "ELSE", "END_IF",
    "CASE", "OF", "END_CASE",
    "FOR", "TO", "BY", "DO", "END_FOR",
    "WHILE", "END_WHILE",
    "REPEAT", "UNTIL", "END_REPEAT",
    "EXIT", "CONTINUE", "RETURN",
    "MOD", "NOT", "AND", "OR", "XOR", "TRUE", "FALSE",
    "POINTER", "REFERENCE", "NULL",
    // OOP（IEC 61131-3 第 3 版 §6.6.2 的 OOP 关键字族）。METHOD 块写在 FB 体内，
    // 编译成独立的 FUNCTION POU（展平名 <类型>_<方法>，见 StEngine.hpp 的 OOP 段）。
    // INTERFACE … END_INTERFACE 是独立 POU（只有方法签名、没有体），FUNCTION_BLOCK
    // 用 IMPLEMENTS 声明契约清单；两者都是纯编译期约束（M2），运行期零表示。
    // PROPERTY 仍是 M2 未做项，**不进这张表**：它要按"合法标识符来报语法错"就能给出
    // 比"意外的符号"更清楚的文案（见 ParseProgram/ParseStatement）。
    "METHOD", "END_METHOD", "EXTENDS", "ABSTRACT", "OVERRIDE", "FINAL",
    "THIS", "SUPER", "INTERFACE", "END_INTERFACE", "IMPLEMENTS",
};

std::string ToUpperCopy(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return r;
}

std::string ToLowerCopy(const std::string& s) {
    std::string r = s;
    for (char& c : r) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return r;
}

bool IEquals(const std::string& a, const char* b) {
    size_t i = 0;
    for (; i < a.size() && b[i] != '\0'; ++i) {
        if (std::tolower(static_cast<unsigned char>(a[i])) !=
            std::tolower(static_cast<unsigned char>(b[i])))
            return false;
    }
    return a.size() == i && b[i] == '\0';
}

// IntLit 的 text 非空说明不是普通十进制字面量：以数字开头的是带基数前缀的
// 位串（2#/8#/16#…），以类型名开头的是日期时间字面量（T#/DATE#/TOD#/DT#）。
// 只有前者按"位模式"参与取值范围检查（16#FFFFFFFF 可赋给 DINT）。
bool IsBasedLitText(const std::string& t) {
    return !t.empty() && t[0] >= '0' && t[0] <= '9';
}

// 类型限定字面量（matiec 的 integer_literal / real_literal / bit_string_literal，
// iec_bison.yy:1979 / 2027 / 2060）：<基本类型名>#<字面量>。词法层只认日期时间族
// （T#/TIME#/D#/…，见 StLexer），其余类型名与 '#' 是普通 token，由这里合成。
enum class TypedLitKind { None, Int, BitStr, Real, Bool };
TypedLitKind TypedLitPrefix(const std::string& name) {
    switch (StClassifyBasic(name)) {
    case StBasicType::Bool:  return TypedLitKind::Bool;
    case StBasicType::Byte:  case StBasicType::Word:
    case StBasicType::Dword: case StBasicType::Lword:  return TypedLitKind::BitStr;
    case StBasicType::Sint:  case StBasicType::Usint:  case StBasicType::Int:
    case StBasicType::Uint:  case StBasicType::Dint:   case StBasicType::Udint:
    case StBasicType::Lint:  case StBasicType::Ulint:  return TypedLitKind::Int;
    case StBasicType::Real:  case StBasicType::Lreal:  return TypedLitKind::Real;
    default: return TypedLitKind::None;   // TIME 族已由词法器折叠；STRING/CHAR 无此写法
    }
}

// STRING 刻意**不**进 kKeywords：基本类型名（INT/REAL/…）本来就不在保留字表里，
// 单独把 STRING 提成关键字会让"STRING 能当变量名、INT 不能"这种不一致出现。
// 类型规格处按大小写不敏感比对识别 STRING[n] 的容量参数即可。
bool IEqualsS(const std::string& a, const std::string& b) {
    return IEquals(a, b.c_str());
}

// 定义在下方 CONFIGURATION 段的无名块里（同一个 TU 的无名命名空间就是同一个），
// 但结构体成员查重（AddStructMember 一侧）要先用它抛错，不前置声明就是 C3861。
[[noreturn]] void FailAt(int line, int col, const std::string& msg);

// IEC 61131-3 把 + - * / MOD AND OR XOR = <> < <= > >= 与时间算术同时定义成标准
// 函数（matiec 的 standard_function_names.c 里也有这些名字），语义与运算符完全
// 一致。nary = 可扩展（matiec lib/standard_functions.txt 里的 "IN 1 .."）：
// 至少 1 个实参，多个按左结合折叠（IEC 表 27 的可扩展函数）。
struct OpFuncEnt {
    const char* name;
    StBinaryOp op;
    bool nary;
};
const OpFuncEnt kOpFuncs[] = {
    // ADD/MUL/AND/OR/XOR 是 "IN 1 .."（可扩展）；SUB/DIV/MOD 的形参是 IN1/IN2，
    // 多给一个实参在 matiec 里报 "Invalid parameter"，这里同样按固定 2 目处理
    {"ADD", StBinaryOp::Add, true},  {"SUB", StBinaryOp::Sub, false},
    {"MUL", StBinaryOp::Mul, true},  {"DIV", StBinaryOp::Div, false},
    {"MOD", StBinaryOp::Mod, false}, {"AND", StBinaryOp::And, true},
    {"OR",  StBinaryOp::Or,  true},  {"XOR", StBinaryOp::Xor, true},
    {"EQ",  StBinaryOp::Eq,  false}, {"NE",  StBinaryOp::Ne,  false},
    {"LT",  StBinaryOp::Lt,  false}, {"LE",  StBinaryOp::Le,  false},
    {"GT",  StBinaryOp::Gt,  false}, {"GE",  StBinaryOp::Ge,  false},
    // 时间算术：量纲由 '+'/'-'/'*'/'/' 的既有规则照旧决定
    {"ADD_TIME", StBinaryOp::Add, false},     {"SUB_TIME", StBinaryOp::Sub, false},
    {"MULTIME", StBinaryOp::Mul, false},      {"DIVTIME", StBinaryOp::Div, false},
    {"ADD_DT_TIME", StBinaryOp::Add, false},  {"SUB_DT_TIME", StBinaryOp::Sub, false},
    {"ADD_TOD_TIME", StBinaryOp::Add, false}, {"SUB_TOD_TIME", StBinaryOp::Sub, false},
    {"SUB_TOD_TOD", StBinaryOp::Sub, false},  {"SUB_DATE_DATE", StBinaryOp::Sub, false},
};
} // namespace

// 标准函数的形参名（唯一事实源：matiec lib/standard_functions.txt 的 VAR_INPUT 段）。
// 用于命名实参 f(形参名 := 表达式) 的对位——matiec 只按形参名对位，允许乱序
// （iec2c 实测：SHL(N := 1, IN := w) 通过），但命名与位置混用、形参名写错、
// 同一形参给两次都报错（"Invalid parameter" / "Duplicate parameter"）。
// 返回 false = 这个名字不在表里（可能是用户 FUNCTION，交给 codegen 按其签名对位）。
// 定义在匿名 namespace 之外：调用语句（StCodegen::EmitCallStmt）的变异型内建
// 形参名对位与表达式调用共用这一张表（声明在 StParser.hpp）。
bool StBuiltinCallFormals(const std::string& callee, size_t argc,
                          std::vector<std::string>* out) {
    out->clear();
    auto fill = [&](std::initializer_list<const char*> names) {
        for (const char* n : names) out->push_back(n);
        return true;
    };
    // 单目 IN：类型转换族 + 单目数值/字符串函数
    static const char* kUnary[] = {
        "ABS",  "SQRT", "NOT",  "MOVE", "TRUNC", "ROUND", "CEIL", "FLOOR",
        "SIN",  "COS",  "TAN",  "ASIN", "ACOS",  "ATAN",  "EXP",  "LN",
        "LOG",  "LEN",  "ADR",  "REF",  "LOC",   "DREF",
        // 扩展库（字符串/日期时间）返回单值的一族
        "TOUCASE", "TOLCASE", "TRIML", "TRIMR", "STRINGSUM", "GETBYTELEN",
        "SUBDELIMITER", "SUBDELIMITER_LR", "ADDDELIMITER", "ADDDELIMITER_LR",
        "__SYS_EPOCH_MS", "__SYS_SET_CLOCK",
        // 扩展库文件操作族（单实参的一群）
        "__FILE_CLOSE", "__FILE_GETS", "__FILE_EOF", "__FILE_TELL", "__FILE_REMOVE",
        "__DIR_CREATE", "__DIR_REMOVE", "__FILE_FIND",
        "__FILE_READ_VAL_I", "__FILE_READ_VAL_R", "__FILE_READ_VAL_S",
    };
    for (const char* n : kUnary)
        if (IEquals(callee, n)) return fill({"IN"});
    // 二目固定形参：IN, N（移位/循环移位）
    static const char* kShift[] = {"SHL", "SHR", "ROL", "ROR"};
    for (const char* n : kShift)
        if (IEquals(callee, n)) return fill({"IN", "N"});
    // 二目固定形参：IN1, IN2
    static const char* kTwo[] = {
        "EXPT", "FIND", "CONCAT_DAT_TOD", "CONCAT_DATE_TOD", "SUB", "DIV", "MOD",
        "ADD_TIME", "SUB_TIME", "MULTIME", "DIVTIME", "ADD_DT_TIME", "SUB_DT_TIME",
        "ADD_TOD_TIME", "SUB_TOD_TIME", "SUB_TOD_TOD", "SUB_DATE_DATE",
        // 扩展库文件操作族（库 FB 包装内部用）
        "__FILE_OPEN", "__FILE_PUTS", "__FILE_SEEK", "__FILE_COPY", "__FILE_RENAME",
        "__FILE_WRITE_VAL",
    };
    for (const char* n : kTwo)
        if (IEquals(callee, n)) return fill({"IN1", "IN2"});
    // 字符串三/四目（IN, L[, P] / IN1, IN2, P / IN1, IN2, L, P）
    if (IEquals(callee, "LEFT") || IEquals(callee, "RIGHT")) return fill({"IN", "L"});
    if (IEquals(callee, "MID") || IEquals(callee, "DELETE"))
        return fill({"IN", "L", "P"});
    // INSERT 的形参是 (IN1, IN2, P)（matiec lib/standard_functions.txt:1733），
    // 不是二目：按 kTwo 的 IN1,IN2 收会让命名写法 INSERT(IN1:=,IN2:=,P:=) 报"形参是 2 个"。
    if (IEquals(callee, "INSERT")) return fill({"IN1", "IN2", "P"});
    if (IEquals(callee, "REPLACE")) return fill({"IN1", "IN2", "L", "P"});
    // 选择/限幅/多路
    if (IEquals(callee, "SEL")) return fill({"G", "IN0", "IN1"});
    if (IEquals(callee, "GATE")) return fill({"G", "IN"});
    if (IEquals(callee, "LIMIT")) return fill({"MN", "IN", "MX"});
    if (IEquals(callee, "CONCAT") || IEquals(callee, "MIN") || IEquals(callee, "MAX") ||
        IEquals(callee, "ADD") || IEquals(callee, "MUL") || IEquals(callee, "AND") ||
        IEquals(callee, "OR") || IEquals(callee, "XOR") || IEquals(callee, "EQ") ||
        IEquals(callee, "NE") || IEquals(callee, "LT") || IEquals(callee, "LE") ||
        IEquals(callee, "GT") || IEquals(callee, "GE")) {
        if (argc < 1) return fill({"IN1"});
        std::vector<std::string> names;
        for (size_t i = 0; i < argc; ++i) names.push_back("IN" + std::to_string(i + 1));
        *out = names;
        return true;
    }
    if (IEquals(callee, "MUX")) {
        std::vector<std::string> names{"K"};
        for (size_t i = 1; i < argc; ++i) names.push_back("IN" + std::to_string(i - 1));
        *out = names;
        return true;
    }
    // 数据处理指令族（信捷对齐）
    if (IEquals(callee, "SEXT") || IEquals(callee, "ZEXT") || IEquals(callee, "BON"))
        return fill({"IN", "N"});
    if (IEquals(callee, "SUM") || IEquals(callee, "SWAP") || IEquals(callee, "RAND") ||
        IEquals(callee, "AS_HEX") || IEquals(callee, "FROM_HEX") ||
        IEquals(callee, "BITS_AS_REAL") || IEquals(callee, "REAL_AS_BITS") ||
        IEquals(callee, "BITS_AS_LREAL") || IEquals(callee, "LREAL_AS_BITS") ||
        IEquals(callee, "CopyLwordToLreal") || IEquals(callee, "CopyNumToLreal") ||
        IEquals(callee, "CopyLrealToLword") || IEquals(callee, "CopyLrealToNum") ||
        IEquals(callee, "CHECK_REAL") || IEquals(callee, "RAD") ||
        IEquals(callee, "DEG"))
        return fill({"IN"});
    if (IEquals(callee, "XCH")) return fill({"IN1", "IN2"});
    // 数组批量运算族：目标 D / 源 S / 第二源 S2 / 查找或填充值 IN / 个数 N
    if (IEquals(callee, "BMOV") || IEquals(callee, "FMOV") || IEquals(callee, "WTOB") ||
        IEquals(callee, "BTOW"))
        return fill({"D", "S", "N"});
    if (IEquals(callee, "ARY_ADD") || IEquals(callee, "ARY_SUB") ||
        IEquals(callee, "ARY_MUL") || IEquals(callee, "ARY_DIV") ||
        IEquals(callee, "ARY_MOD") || IEquals(callee, "ARY_AND") ||
        IEquals(callee, "ARY_OR") || IEquals(callee, "ARY_XOR"))
        return fill({"D", "S1", "S2", "N"});
    if (IEquals(callee, "ARY_SORT")) return fill({"D", "N"});
    if (IEquals(callee, "ARY_SEARCH")) return fill({"S", "IN", "N"});
    if (IEquals(callee, "ARY_MAX") || IEquals(callee, "ARY_MIN") ||
        IEquals(callee, "ARY_SUM") || IEquals(callee, "ARY_AVE"))
        return fill({"S", "N"});
    // MC 运动内建（FR-6；仅供内置 MC_* FB 体调用；名字不进用户目录）
    if (IEquals(callee, "__MC_POWER"))
        return fill({"AXISID", "ENABLE", "ENPOS", "ENNEG"});
    if (IEquals(callee, "__MC_MOVE"))
        return fill({"AXISID", "CMD", "POS", "VEL", "ACC", "DEC",
                     "JERK", "DIR", "BUFMODE"});
    if (IEquals(callee, "__MC_GET_I") || IEquals(callee, "__MC_GET_R"))
        return fill({"AXISID", "SELECTOR"});
    if (IEquals(callee, "__MC_PROBE"))
        return fill({"AXISID", "ACTIVEEDGE", "ONLYMEASURE"});
    if (IEquals(callee, "__MC_PROBE_ABORT"))
        return fill({"AXISID"});
    if (IEquals(callee, "__MC_SDO_R") || IEquals(callee, "__MC_SDO_RB"))
        return fill({"AXISID", "PARAMETERNUMBER"});
    if (IEquals(callee, "__MC_SDO_W"))
        return fill({"AXISID", "PARAMETERNUMBER", "VALUE"});
    if (IEquals(callee, "__MC_SDO_WB"))
        return fill({"AXISID", "PARAMETERNUMBER", "VALUE"});
    // 类型转换：<A>_TO_<B> / ANY_TO_<B> / TO_<B>（形参统一是 IN）。这里只按名字形状判断
    // ——形参名对位不需要知道转换是否合法，合法性由 codegen 的 ParseConvName 判。
    // TO_<B> 是 ANY_TO_<B> 的通用简写（codegen 那侧同一份拼法解析认它），形参表要是
    // 漏了这一支，`TO_STRING(IN := 5)` 就会带 named=true 走到 codegen 报"形参名未登记"。
    // "__" 前缀是内部辅助函数的命名空间（__DATE_TO_DAYS 这类库内 helper），
    // 不算转换拼法，交给用户 POU 解析。
    const size_t p = ToUpperCopy(callee).find("_TO_");
    if (p != std::string::npos && p > 0 && p + 4 < callee.size() &&
        callee.compare(0, 2, "__") != 0)
        return fill({"IN"});
    // `TO_<B>` 是 ANY_TO_<B> 的通用简写，codegen 那侧按同一形状认（ParseIecConvName），
    // 形参表漏了这一支的话 `TO_STRING(IN := 5)` 会带着 named=true 掉进"形参名未登记"
    const std::string up = ToUpperCopy(callee);
    if (up.size() > 3 && up.compare(0, 3, "TO_") == 0) return fill({"IN"});
    return false;
}

bool StIsOpFuncName(const std::string& name) {
    for (const OpFuncEnt& e : kOpFuncs)
        if (IEquals(name, e.name)) return true;
    // 这两个是特例：MOVE 是恒等、CONCAT_DATE_TOD 要拼量纲，不在运算符表里。
    // CONCAT_DAT_TOD（少个 E）是早期拼写，保留为别名，标准名以 IEC 61131-3 为准。
    return IEquals(name, "MOVE") || IEquals(name, "CONCAT_DAT_TOD") ||
           IEquals(name, "CONCAT_DATE_TOD");
}

const StToken& StParser::Peek(size_t off) const {
    const size_t idx = std::min(pos_ + off, tk_.size() - 1);
    return tk_[idx];
}

const StToken& StParser::Next() {
    const StToken& t = tk_[pos_];
    if (pos_ + 1 < tk_.size()) ++pos_;
    return t;
}

bool StParser::IsKw(const char* kw, size_t off) const {
    const StToken& t = Peek(off);
    return t.kind == StTokKind::Ident && IEquals(t.text, kw);
}

void StParser::Fail(const StToken& t, const std::string& msg) const {
    throw StDiag{t.line, t.col, msg};
}

void StParser::ExpectKw(const char* kw, const std::string& blockName) {
    if (!IsKw(kw))
        Fail(Peek(), "期望 " + std::string(kw) + "（" + blockName + "）");
    Next();
}

StToken StParser::Expect(StTokKind kind, const std::string& what) {
    if (Peek().kind != kind)
        Fail(Peek(), "期望 " + what);
    return Next();
}

bool StParser::IsKeyword(const std::string& text) {
    for (const char* k : kKeywords)
        if (IEquals(text, k)) return true;
    return false;
}

bool StParser::IsElemType(const std::string& t) {
    return StIsBasicType(t);
}

bool StParser::TypeResolvable(const std::string& t, const StTypeTable& tab) {
    std::string cur = t;
    for (int depth = 0; depth < 64; ++depth) {  // 别名链；64 层视作循环引用
        if (IsElemType(cur)) return true;
        auto ai = tab.aliases.find(cur);
        if (ai == tab.aliases.end())
            return tab.structs.count(cur) > 0 || tab.unions.count(cur) > 0 ||
                   tab.enums.count(cur) > 0;
        cur = ai->second.type;
    }
    return false;
}

bool StParser::ExpandAlias(const std::string& name, const StTypeTable& tab,
                           std::string* type, std::vector<StDim>* dims,
                           long long* strLen) {
    auto it = tab.aliases.find(name);
    if (it == tab.aliases.end()) return false;
    // 从最外层别名开始沿链走：维度**沿链累积**（嵌套数组别名 B : ARRAY[0..1] OF A
    // 与 A : ARRAY[0..1] OF INT 接成 2×2），容量取链上第一个非空值。
    std::string cur = it->second.type;
    std::vector<StDim> found;
    long long cap = it->second.strLen;
    if (!it->second.dims.empty())
        for (const auto& d : it->second.dims) found.push_back({d.first, d.second});
    for (int depth = 0; depth < 64 && tab.aliases.count(cur); ++depth) {
        const StTypeAlias& d = tab.aliases.at(cur);
        for (const auto& dd : d.dims) found.push_back({dd.first, dd.second});
        if (cap == 0) cap = d.strLen;
        cur = d.type;
    }
    if (type != nullptr) *type = cur;
    if (dims != nullptr) *dims = std::move(found);
    if (strLen != nullptr) *strLen = cap;
    return true;
}

std::string StParser::ExpectIdent(const std::string& what) {
    const StToken& t = Peek();
    if (t.kind != StTokKind::Ident)
        Fail(t, "期望标识符（" + what + "）");
    if (IsKeyword(t.text))
        Fail(t, "关键字 '" + t.text + "' 不能用作名称");
    Next();
    return t.text;
}

// ---- 类型 ----

// 类型规格：基本类型 | 命名类型 Ident | STRING[n] |
// ARRAY [lo..hi{, lo..hi}] OF 元素类型。
// 注意 "1..3" 词法为 IntLit Dot Dot IntLit（'.' 为范围/成员共用 token）。
std::pair<std::string, std::vector<StDim>> StParser::ParseTypeSpec(bool* isPointer,
                                                                  long long* strLen,
                                                                  bool* isReference,
                                                                  int* ptrDepth) {
    const StToken& t0 = Peek();
    // POINTER TO T / REFERENCE TO T：返回最内层被指向的类型名。指针性由 isPointer 带回、
    // 引用性由 isReference 带回 —— 两者存储同为"槽编号+1"的整数，区别在使用侧：
    // 引用隐式解引用（访问不需要 ^），绑定走 REF= 而不是 :=。ptrDepth 带回层级。
    if (IsKw("POINTER") || IsKw("REFERENCE")) {
        const bool ref = IsKw("REFERENCE");
        Next();
        ExpectKw("TO", ref ? "REFERENCE" : "POINTER");
        int innerDepth = 0;
        auto inner = ParseTypeSpec(nullptr, strLen, nullptr, &innerDepth);
        if (innerDepth > 0)
            Fail(t0, ref ? "REFERENCE TO 的目标不能是指针/引用（引用只指向数据本身；"
                         "多级指针请写 REF_TO/POINTER TO）"
                         // POINTER TO REFERENCE TO T 由内层自己拒（引用只能作变量声明类型）
                     : "POINTER TO 的目标不能是引用（REFERENCE TO 只作变量声明类型）");
        if (ref && isReference == nullptr)
            Fail(t0, "REFERENCE TO 只能用于变量声明（需要变量名来承载绑定地址）");
        if (ref && isReference != nullptr) *isReference = true;
        if (!ref && isPointer != nullptr) *isPointer = true;
        if (ptrDepth != nullptr) *ptrDepth = 1;
        return inner;
    }
    // matiec `-r` 的拼法 `REF_TO T`（iec_bison.yy:3382）＝我们的 `POINTER TO T`：
    // 同一套"槽编号+1"存储、同一套 ^ / DREF() 解引用，只是不写 TO。
    // 不进保留字表（与 CONSTANT/RETAIN 同口径），按"类型名位置 + 后面还跟一个类型"
    // 的上下文识别。层级不限于一层：REF_TO REF_TO T 即二级指针（matiec -R），
    // 逐层 ^ 解引用由 codegen 按 ptrDepth 校验。
    if (t0.kind == StTokKind::Ident && IEquals(t0.text, "REF_TO")) {
        Next();   // 消费 REF_TO
        int innerDepth = 0;
        auto inner = ParseTypeSpec(nullptr, strLen, nullptr, &innerDepth);
        if (isPointer != nullptr) *isPointer = true;
        if (ptrDepth != nullptr) *ptrDepth = 1 + innerDepth;
        return inner;
    }
    if (IsKw("ARRAY")) {
        Next();
        Expect(StTokKind::LBracket, "'['（ARRAY 维度）");
        std::vector<StDim> dims;
        for (;;) {
            // 边界是常量表达式：整数字面量 + 本 POU 此前声明的整型 VAR CONSTANT
            // （matiec -a 的常量折叠口径；普通变量上界仍是变界数组，点名拒绝）
            const long long lo = ParseConstIntBound("数组维度下界");
            Expect(StTokKind::Dot, "'..'（数组维度上下界之间）");
            Expect(StTokKind::Dot, "'..'（数组维度上下界之间）");
            const long long hi = ParseConstIntBound("数组维度上界");
            if (hi < lo)
                Fail(t0, "数组维度上界小于下界（[" + std::to_string(lo) + ".." +
                             std::to_string(hi) + "]）");
            dims.push_back({lo, hi});
            if (Peek().kind == StTokKind::Comma) { Next(); continue; }
            break;
        }
        Expect(StTokKind::RBracket, "']'（ARRAY 维度）");
        ExpectKw("OF", "ARRAY");
        std::string elType;
        long long elCap = 0;
        const StToken& el = Peek();
        // 嵌套数组 ARRAY[..] OF ARRAY[..] OF T（IEC 61131-3 4.2.2.1）：把内层维度
        // 并到外层之后，行主序存储与既有的多维下标写法（a[1][2] / a[1,2]）自然成立。
        // 仍不支持的是"整行赋值"（a[1] := b）：那需要把一行当数组值看待。
        if (IsKw("ARRAY")) {
            auto inner = ParseTypeSpec(nullptr, &elCap);
            elType = inner.first;
            for (const StDim& d : inner.second) dims.push_back(d);
        } else {
            if (el.kind != StTokKind::Ident) Fail(el, "期望数组元素类型");
            if (IsKeyword(el.text) && !IsElemType(el.text))
                Fail(el, "非法的数组元素类型 '" + el.text + "'");
            Next();  // 基本类型或命名类型（命名类型编译期查 StTypeTable 校验）
            elType = el.text;
            // 元素类型的 STRING[n] 容量记在声明的 strLen 上（作用于每个元素）
            elCap = ParseStringCapacity(el.text);
        }
        if (types_ != nullptr) {
            std::vector<StDim> elDims;
            if (ExpandAlias(elType, *types_, &elType, &elDims, &elCap))
                for (const StDim& d : elDims) dims.push_back(d);
            // 数组别名作元素（TYPE ROW : ARRAY[..] OF INT 之后 a : ARRAY[..] OF ROW）
            // 与上面同一处理：展开成维度，不再是"IEC 不支持数组的数组"那句误判
        }
        if (strLen != nullptr) *strLen = elCap;
        return {elType, dims};
    }
    if (t0.kind != StTokKind::Ident)
        Fail(t0, "期望类型名");
    if (IsKeyword(t0.text)) {
        if (!IsElemType(t0.text))
            Fail(t0, "不支持的类型 '" + t0.text + "'（支持基本类型/ARRAY/TYPE 命名类型）");
        Next();
        return {t0.text, {}};
    }
    Next();
    // 命名类型（结构体/枚举/别名）在此直接返回；基本类型 STRING/WSTRING 可能带容量参数。
    // 别名若指向 ARRAY / STRING[n]，就在使用点展开成"声明自带 dims/strLen"的
    // 形态，下游因此不必再认识数组别名（TYPE 块内的成员声明由 ParseTypeDecls
    // 收尾时统一补一次：那时表才建全）。
    const long long cap = ParseStringCapacity(t0.text);
    std::string tname = t0.text;
    std::vector<StDim> adims;
    long long acap = 0;
    // 带子范围的标量别名（TYPE MyR : INT(0..100); v : MyR;）**不在此展开**：
    // 展开成 "INT" 就把范围信息丢了，而类型名到 codegen 的 ResolveType 那条路
    // 会把 hasSub 一并带过去（StCodegen::ResolveType 的别名分支）。
    // 数组别名仍需在使用点展平（dims 必须落到声明上），所以只放过标量的情况。
    if (types_ != nullptr) {
        auto self = types_->aliases.find(tname);
        if (self != types_->aliases.end() && self->second.hasSub &&
            self->second.dims.empty())
            return {tname, {}};
    }
    if (types_ != nullptr && ExpandAlias(tname, *types_, &tname, &adims, &acap)) {
        if (strLen != nullptr) *strLen = cap != 0 ? cap : acap;
        return {tname, adims};
    }
    if (strLen != nullptr) *strLen = cap;
    return {tname, {}};
}

// STRING[n] / WSTRING[n] / LSTRING[n] 的容量：非字符串类型返回 0（不消费 token）。
// 上限按 IEC 61131-3 各自的定义：STRING 是 254（1 字节长度域），LSTRING 是 65534
//（2 字节长度域）。WSTRING 的 n 数的是**码点**（字符）个数，不是字节 —— 单位差别
// 由 codegen 打进 Op 的 aux 宽标记。
long long StParser::ParseStringCapacity(const std::string& typeName) {
    const bool lstr = IEqualsS(typeName, "LSTRING");
    const bool narrow = IEqualsS(typeName, "STRING") || lstr;
    const bool wide = IEqualsS(typeName, "WSTRING");
    if (!narrow && !wide) {
        if (Peek().kind == StTokKind::LBracket)
            Fail(Peek(), "'" + typeName + "' 不是字符串类型，不能带 [n] 容量参数");
        return 0;
    }
    if (Peek().kind != StTokKind::LBracket) return 0;
    Next();  // '['
    const long long n = ParseSignedInt();
    Expect(StTokKind::RBracket, "']'（字符串容量）");
    // 上限随类型走：把 LSTRING 也卡在 254 就等于"标准名可用、标准语义不成立"，
    // 而放宽 STRING 到 65534 又会让 `STRING[1000]` 这种超出标准的声明被静默收下。
    const long long cap = lstr ? 65534 : 254;
    if (n < 1 || n > cap)
        Fail(Peek(), (wide ? std::string("WSTRING 容量（码点数）")
                           : (lstr ? std::string("LSTRING 容量")
                                   : std::string("STRING 容量"))) +
                     "必须在 1.." + std::to_string(cap) + " 之间（收到 " +
                     std::to_string(n) + "）");
    return n;
}

// ---- 程序结构 ----

StProgram StParser::ParseProgram() {
    StProgram prog;

    // POU 声明前后的编译指示：{disable code generation} / {enable code generation}
    // （matiec 的非标准扩展，iec_flex.ll:624-625；它的标准库文件整段包在开关里）。
    // 参考只在词法 INITIAL 状态认这两条，也就是"POU 之外"——我们同口径：只认
    // POU 声明前后，POU 体内出现既不是这两条也不是属性 pragma，报语法错。
    bool codeGenOn = true;
    auto consumeTopPragmas = [&]() {
        while (Peek().kind == StTokKind::Pragma) {
            const std::string& t = Peek().text;
            std::string low;
            for (unsigned char ch : t) low += static_cast<char>(std::tolower(ch));
            if (low.find("disable code generation") != std::string::npos)
                codeGenOn = false;
            else if (low.find("enable code generation") != std::string::npos)
                codeGenOn = true;
            Next();
        }
    };
    consumeTopPragmas();

    if (IsKw("PROGRAM")) {
        prog.kind = StPouKind::Program;
    } else if (IsKw("FUNCTION_BLOCK")) {
        prog.kind = StPouKind::FunctionBlock;
    } else if (IsKw("FUNCTION")) {
        prog.kind = StPouKind::Function;
    } else if (IsKw("INTERFACE")) {
        // OOP M2：接口 = 方法签名集合。它是一等 POU（自己的源文件 / 设备树条目），
        // 但**不产码、不能实例化、不能被调用** —— 编译期只拿它给 IMPLEMENTS 当契约。
        prog.kind = StPouKind::Interface;
    } else {
        // 同族的 M2 关键字点名拒绝：写成合法标识符时它会被当成 POU 名，报错落到
        // "期望 PROGRAM/FUNCTION_BLOCK/FUNCTION"上，看不出"这是标准里的东西、
        // 只是本版本还没做"。
        if (IsKw("PROPERTY"))
            Fail(Peek(), "PROPERTY … END_PROPERTY 本版本未实现（PROPERTY 是 Get/Set 两个"
                         "方法的语法糖，属 M2；当前请直接写 METHOD)");
        Fail(Peek(), "期望 PROGRAM / FUNCTION_BLOCK / FUNCTION / INTERFACE"
                     "（ST 源码必须以 POU 声明开始）");
    }
    const char* kindName = prog.kind == StPouKind::Program ? "PROGRAM"
                         : prog.kind == StPouKind::FunctionBlock ? "FUNCTION_BLOCK"
                         : prog.kind == StPouKind::Interface ? "INTERFACE"
                                                                 : "FUNCTION";
    const char* endKw = prog.kind == StPouKind::Program ? "END_PROGRAM"
                      : prog.kind == StPouKind::FunctionBlock ? "END_FUNCTION_BLOCK"
                      : prog.kind == StPouKind::Interface ? "END_INTERFACE"
                                                              : "END_FUNCTION";
    Next();

    // 类修饰符（IEC 61131-3 第 3 版）：FUNCTION_BLOCK ABSTRACT <名> / … FINAL <名>。
    // **类名前后两种位置都收**（`FUNCTION_BLOCK ABSTRACT FB_X` 与 `FUNCTION_BLOCK
    // FB_X ABSTRACT`）—— 位置不影响语义，强迫用户记顺序只会得到"标准写法编不过"。
    auto eatClassModifiers = [&]() {
        for (;;) {
            if (IsKw("ABSTRACT")) { prog.isAbstract = true; Next(); continue; }
            if (IsKw("FINAL")) { prog.isFinal = true; Next(); continue; }
            break;
        }
    };
    if (prog.kind == StPouKind::FunctionBlock) {
        eatClassModifiers();
    } else if (IsKw("ABSTRACT") || IsKw("FINAL")) {
        Fail(Peek(), std::string("ABSTRACT / FINAL 是 FUNCTION_BLOCK 的类修饰符，"
                                 "不能用于 ") + kindName);
    }

    prog.namePos = {Peek().line, Peek().col};
    prog.name = ExpectIdent(kindName);
    eatClassModifiers();   // 类名之后（FUNCTION_BLOCK FB_X FINAL）

    // EXTENDS <基类 / 父接口>：FB 声明"成员可见性 + 接口继承 + 方法解析链"，实例状态
    // 仍是扁平槽 "<实例>_<成员>"，所以派生 FB 编译时要把基类声明的成员（含初值）并进
    // 自己的声明段 —— 槽的创建与初始化由声明段产生，继承只能这么落地。
    // INTERFACE EXTENDS 父接口：本接口的方法清单 = 自己的 + 父接口链上的全部方法，
    // 这样 IMPLEMENTS 只需按一张扁平清单核对（与 CODESYS 的接口继承同口径）。
    const bool canExtends = prog.kind == StPouKind::FunctionBlock ||
                            prog.kind == StPouKind::Interface;
    if (canExtends && IsKw("EXTENDS")) {
        Next();
        prog.extendsPos = {Peek().line, Peek().col};
        prog.extendsName = ExpectIdent(prog.kind == StPouKind::Interface
                                           ? "父接口名（EXTENDS 之后的 INTERFACE 名）"
                                           : "基类名（EXTENDS 之后的 FUNCTION_BLOCK 名）");
        eatClassModifiers();   // 第三种位置：FUNCTION_BLOCK X EXTENDS Y ABSTRACT
    } else if (!canExtends && IsKw("EXTENDS")) {
        Fail(Peek(), std::string("EXTENDS 只能用于 FUNCTION_BLOCK 或 INTERFACE，"
                                 "不能用于 ") + kindName);
    }

    // IMPLEMENTS I1, I2（IEC 61131-3 第 3 版 §6.6.2.2）：只属于 FUNCTION_BLOCK。
    // 这里只把名字收下；"接口存在 / 方法是否实现齐全 / 签名是否一致"由 StCodegen 的
    // ValidateClass 在编译期核对（它能看到继承链与 catalog）。
    if (prog.kind == StPouKind::FunctionBlock && IsKw("IMPLEMENTS")) {
        prog.implementsPos = {Peek().line, Peek().col};
        Next();
        for (;;) {
            prog.implementsNames.push_back(ExpectIdent("接口名（IMPLEMENTS 之后的 INTERFACE 名）"));
            if (Peek().kind == StTokKind::Comma) { Next(); continue; }
            break;
        }
        eatClassModifiers();
    } else if (prog.kind != StPouKind::FunctionBlock && IsKw("IMPLEMENTS")) {
        Fail(Peek(), std::string("IMPLEMENTS 只能用于 FUNCTION_BLOCK，不能用于 ") + kindName);
    }

    if (prog.kind == StPouKind::Function) {
        // FUNCTION name : 返回类型（基本类型；整数走 int64、REAL 走浮点槽、
        // STRING 走字符串槽并可带 [n] 容量）。VOID 是 matiec -b 的非标准扩展：
        // 函数无返回值，只能作为语句调用（表达式位由 codegen 点名拒绝）。
        Expect(StTokKind::Colon, "':'（FUNCTION 名后，声明返回类型）");
        const StToken& rt = Peek();
        const bool isVoid = rt.kind == StTokKind::Ident && IEquals(rt.text, "VOID");
        if (rt.kind != StTokKind::Ident || (!IsElemType(rt.text) && !isVoid))
            Fail(rt, "不支持的返回类型 '" + rt.text + "'（须为基本类型或 VOID）");
        prog.returnType = isVoid ? "VOID" : rt.text;
        Next();
        prog.returnStrLen = ParseStringCapacity(rt.text);
    }

    while (true) {
        if (IsKw(endKw)) { Next(); break; }
        if (Peek().kind == StTokKind::End)
            Fail(Peek(), std::string(kindName) + " 缺少 " + endKw);
        // INTERFACE 体：只允许 METHOD 签名块（接口不声明状态、不写语句）。
        if (prog.kind == StPouKind::Interface) {
            if (IsKw("METHOD")) {
                prog.methods.push_back(ParseInterfaceMethod(prog.name));
                continue;
            }
            if (IsKw("VAR") || IsKw("VAR_INPUT") || IsKw("VAR_OUTPUT") ||
                IsKw("VAR_IN_OUT") || IsKw("VAR_TEMP") || IsKw("VAR_GLOBAL") ||
                IsKw("VAR_EXTERNAL") || IsKw("VAR_STAT"))
                Fail(Peek(), "INTERFACE 不能声明变量（接口 = 方法签名集合，没有实例状态；"
                             "变量请声明在实现它的 FUNCTION_BLOCK 里）");
            if (IsKw("PROPERTY"))
                Fail(Peek(), "PROPERTY 本版本未实现（属 M2 的语法糖）");
            Fail(Peek(), "INTERFACE 体内只允许 METHOD … END_METHOD（接口只有方法签名）");
        }
        // METHOD 块（FB 体内，可多个）：编译成独立的 FUNCTION POU，见 StMethodDecl
        if (IsKw("METHOD")) {
            if (prog.kind != StPouKind::FunctionBlock)
                Fail(Peek(), std::string("METHOD 只能写在 FUNCTION_BLOCK 体内（") +
                                 kindName + " 没有实例状态也没有继承链）");
            prog.methods.push_back(ParseMethodBlock(prog.name));
            continue;
        }
        if (IsKw("INTERFACE"))
            Fail(Peek(), "INTERFACE … END_INTERFACE 必须是独立的 POU（不能嵌套在别的 POU 体内）");
        if (IsKw("PROPERTY"))
            Fail(Peek(), "PROPERTY 本版本未实现（属 M2 的语法糖，当前请直接写 METHOD）");
        if (IsKw("VAR") || IsKw("VAR_INPUT") || IsKw("VAR_OUTPUT") ||
            IsKw("VAR_IN_OUT") || IsKw("VAR_TEMP") || IsKw("VAR_GLOBAL") ||
            IsKw("VAR_EXTERNAL") || IsKw("VAR_STAT")) {
            ParseVarBlock(prog);
            continue;
        }
        prog.body.push_back(ParseStatement());
    }

    if (Peek().kind == StTokKind::Semi) Next();  // 容忍结束关键字后分号
    consumeTopPragmas();                          // 尾部的 code generation 开关
    if (Peek().kind != StTokKind::End) {
        if (IsKw("PROGRAM") || IsKw("FUNCTION_BLOCK") || IsKw("FUNCTION") ||
            IsKw("INTERFACE"))
            Fail(Peek(), "一个源文件只允许包含一个 POU（由编辑器拆分为多个条目）");
        Fail(Peek(), std::string(endKw) + " 之后存在多余内容");
    }
    prog.codeGenDisabled = !codeGenOn;
    return prog;
}

// METHOD 声明块。产物是一份**独立的**声明段 + 语句表：代码生成把它编译成展平名
// "<所属类型>_<方法名>" 的 FUNCTION POU（方法体里的裸成员访问改写成 __self_<成员>）。
// 声明段语义按 FUNCTION 走（裸 VAR = 每次调用的局部量、VAR_STAT 不允许），所以这里
// 借一个 kind=Function 的临时 StProgram 复用 ParseVarBlock 的全部校验。
StMethodDecl StParser::ParseMethodBlock(const std::string& owner) {
    StMethodDecl m;
    m.pos = {Peek().line, Peek().col};
    Next();  // METHOD

    // 修饰符（顺序任意）。ABSTRACT/FINAL/OVERRIDE 都已是关键字，不能当方法名，
    // 所以这里没有"它到底是修饰符还是名字"的歧义（不必像 VAR 那样看下一个 token）。
    // 写法上两种位置都收：`METHOD ABSTRACT M : INT` 与 `METHOD M : INT ABSTRACT`
    // —— 位置不影响语义，而强迫用户记顺序只会得到"标准写法编不过"的抱怨。
    bool accessSeen = false;
    auto eatModifiers = [&]() {
        for (;;) {
            if (IsKw("ABSTRACT")) {
                if (m.isAbstract) Fail(Peek(), "METHOD 的 ABSTRACT 重复");
                m.isAbstract = true;
                Next();
                continue;
            }
            if (IsKw("FINAL")) {
                if (m.isFinal) Fail(Peek(), "METHOD 的 FINAL 重复");
                m.isFinal = true;
                Next();
                continue;
            }
            if (IsKw("OVERRIDE")) {
                if (m.isOverride) Fail(Peek(), "METHOD 的 OVERRIDE 重复");
                m.isOverride = true;
                Next();
                continue;
            }
            if (Peek().kind == StTokKind::Ident &&
                (IEqualsS(Peek().text, "PUBLIC") || IEqualsS(Peek().text, "PRIVATE") ||
                 IEqualsS(Peek().text, "PROTECTED") || IEqualsS(Peek().text, "INTERNAL"))) {
                // 上下文关键字：只有在后面还跟着标识符/修饰符时才视为访问修饰符，
                // 避免把名为 PUBLIC/INTERNAL 的旧方法名误吞。
                const std::string accTok = Peek().text;
                if (accessSeen) Fail(Peek(), "METHOD 的访问修饰符重复");
                if (IEqualsS(accTok, "PRIVATE")) m.access = StAccess::Private;
                else if (IEqualsS(accTok, "PROTECTED")) m.access = StAccess::Protected;
                else if (IEqualsS(accTok, "INTERNAL")) m.access = StAccess::Internal;
                else m.access = StAccess::Public;
                accessSeen = true;
                Next();
                continue;
            }
            break;
        }
    };
    eatModifiers();

    m.name = ExpectIdent("方法名");

    // 返回类型可省略（= 无返回值）。与 FUNCTION 同一口径：基本类型（含 VOID）；
    // 命名类型返回值在本实现里没有落点（跨 POU 调用只按基本类型身份校验）。
    m.retType = "VOID";
    if (Peek().kind == StTokKind::Colon) {
        Next();
        const StToken& rt = Peek();
        if (rt.kind != StTokKind::Ident || !IsElemType(rt.text))
            Fail(rt, "不支持的返回类型 '" + rt.text +
                         "'（须为基本类型或 VOID；方法无返回值时省略 ': 类型'）");
        m.retType = rt.text;
        Next();
        m.retStrLen = ParseStringCapacity(rt.text);
    }
    eatModifiers();

    StProgram scratch;
    scratch.kind = StPouKind::Function;
    scratch.name = owner + "_" + m.name;
    scratch.returnType = m.retType;
    while (true) {
        if (IsKw("END_METHOD")) { Next(); break; }
        if (Peek().kind == StTokKind::End) Fail(Peek(), "METHOD 块缺少 END_METHOD");
        if (IsKw("METHOD"))
            Fail(Peek(), "METHOD 不能嵌套（方法体内不能再声明方法）");
        if (IsKw("VAR") || IsKw("VAR_INPUT") || IsKw("VAR_OUTPUT") ||
            IsKw("VAR_IN_OUT") || IsKw("VAR_TEMP") || IsKw("VAR_GLOBAL") ||
            IsKw("VAR_EXTERNAL") || IsKw("VAR_STAT")) {
            ParseVarBlock(scratch);
            continue;
        }
        if (IsKw("PROGRAM") || IsKw("FUNCTION_BLOCK") || IsKw("FUNCTION"))
            Fail(Peek(), "METHOD '" + m.name + "' 缺少 END_METHOD");
        m.body.push_back(ParseStatement());
    }
    if (Peek().kind == StTokKind::Semi) Next();  // 容忍 END_METHOD 后分号

    if (m.isAbstract && !m.body.empty())
        Fail(m.pos, "ABSTRACT 方法 '" + m.name +
                        "' 不能有方法体（具体实现写在派生类的 OVERRIDE 方法里）");
    m.decls = std::move(scratch.decls);
    return m;
}

// 接口方法（INTERFACE 体内）：只有签名、没有体。与 ParseMethodBlock 的差别集中在两处：
//   · 不允许 ABSTRACT / OVERRIDE / FINAL（接口方法本就是"待实现"的契约，没有类层级可言）；
//   · 声明段只允许 VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT（接口没有实例状态，
//     VAR / VAR_TEMP / VAR_STAT / VAR_GLOBAL / VAR_EXTERNAL 在这里点名拒绝）。
// 体内出现任何语句都是错误 —— 接口不产码，IMPLEMENTS 的核对只按签名比对。
StMethodDecl StParser::ParseInterfaceMethod(const std::string& owner) {
    StMethodDecl m;
    m.pos = {Peek().line, Peek().col};
    Next();  // METHOD

    if (IsKw("ABSTRACT") || IsKw("OVERRIDE") || IsKw("FINAL"))
        Fail(Peek(), "接口方法只能声明签名，不能带 ABSTRACT / OVERRIDE / FINAL 修饰符"
                     "（接口方法本身就是待实现的契约）");
    m.name = ExpectIdent("接口方法名");

    m.retType = "VOID";
    if (Peek().kind == StTokKind::Colon) {
        Next();
        const StToken& rt = Peek();
        if (rt.kind != StTokKind::Ident || !IsElemType(rt.text))
            Fail(rt, "不支持的返回类型 '" + rt.text +
                         "'（须为基本类型或 VOID；方法无返回值时省略 ': 类型'）");
        m.retType = rt.text;
        Next();
        m.retStrLen = ParseStringCapacity(rt.text);
    }
    // 修饰符两种位置都查（`METHOD OVERRIDE Go` 与 `METHOD Go : INT OVERRIDE`）：
    // 位置不影响语义，漏查一处就会得到"标准写法编过了、换个位置编不过"的怪现象。
    if (IsKw("ABSTRACT") || IsKw("OVERRIDE") || IsKw("FINAL"))
        Fail(Peek(), "接口方法只能声明签名，不能带 ABSTRACT / OVERRIDE / FINAL 修饰符"
                     "（接口方法本身就是待实现的契约）");

    StProgram scratch;
    scratch.kind = StPouKind::Function;
    scratch.name = owner + "_" + m.name;
    scratch.returnType = m.retType;
    while (true) {
        if (IsKw("END_METHOD")) { Next(); break; }
        if (Peek().kind == StTokKind::End)
            Fail(Peek(), "接口方法 '" + m.name + "' 缺少 END_METHOD");
        if (IsKw("VAR_INPUT") || IsKw("VAR_OUTPUT") || IsKw("VAR_IN_OUT")) {
            ParseVarBlock(scratch);
            continue;
        }
        if (IsKw("VAR") || IsKw("VAR_TEMP") || IsKw("VAR_GLOBAL") ||
            IsKw("VAR_EXTERNAL") || IsKw("VAR_STAT"))
            Fail(Peek(), "接口方法 '" + m.name + "' 只允许 VAR_INPUT / VAR_OUTPUT / "
                         "VAR_IN_OUT（接口没有实例状态，也没有每次调用的工作区）");
        if (IsKw("METHOD"))
            Fail(Peek(), "METHOD 不能嵌套");
        if (IsKw("PROGRAM") || IsKw("FUNCTION_BLOCK") || IsKw("FUNCTION") ||
            IsKw("INTERFACE"))
            Fail(Peek(), "接口方法 '" + m.name + "' 缺少 END_METHOD");
        Fail(Peek(), "接口方法 '" + m.name + "' 只能有声明，不能有实现体"
                     "（实现写在 IMPLEMENTS 它的 FUNCTION_BLOCK 里）");
    }
    if (Peek().kind == StTokKind::Semi) Next();  // 容忍 END_METHOD 后分号

    m.decls = std::move(scratch.decls);
    return m;
}

// 标量声明初值：TRUE/FALSE | 类型名#枚举值 | 带符号字面量（整数/REAL/'字符串'）
void StParser::ParseScalarInit(StVarDecl& d) {
    const StToken& v = Peek();
    if (IsKw("TRUE") || IsKw("FALSE")) {
        Next();
        d.hasInit = true;
        d.init = IEquals(v.text, "TRUE") ? 1 : 0;
        return;
    }
    if (v.kind == StTokKind::Ident && Peek(1).kind == StTokKind::Hash &&
        TypedLitPrefix(v.text) != TypedLitKind::None) {
        d.hasInit = true;
        d.init = ParseTypedLitValue(v, &d.initBitString);
        return;
    }
    if (v.kind == StTokKind::Ident && Peek(1).kind == StTokKind::Hash) {
        const StToken& tn = Next();  // 枚举类型名
        Next();                      // '#'
        d.hasInit = true;
        d.enumInit = tn.text + "#" + ExpectIdent("枚举值名");
        return;
    }
    d.hasInit = true;
    d.initBitString = Peek().kind == StTokKind::IntLit && IsBasedLitText(Peek().text);
    d.init = ParseScalarLiteral();
}

// 消费当前位置的若干 {…} pragma，把已知的属性折叠进 constant/retain/persistent。
// retain 与 persistent 都是三态（-1 未提及 / 0 NON_x / 1 x），这样声明行的
// {attribute 'non_retain'} 能盖住块级 RETAIN（与块限定符 NON_RETAIN 同语义）。
// 非 attribute 形态（{define …}、{ilog …}）与无执行语义的属性（public/private/
// show_type/edge_detect…）一律略过：matiec 也只是把 pragma 文本抄给后端
// （iec_bison.yy:418-423 的注释），本项目同样不让它参与代码生成。
void StParser::ConsumePragmas(bool& constant, int& retain, int& persistent) {
    while (Peek().kind == StTokKind::Pragma) {
        const StToken& p = Next();
        std::string low;
        for (unsigned char ch : p.text) low += static_cast<char>(std::tolower(ch));
        if (low.find("attribute") == std::string::npos) continue;
        // 逐个取单引号里的属性名。注意只能在循环体内推进下标：把推进写进
        // for 的增量表达式里会让 find('\'') 反复回到第一个引号（死循环）。
        size_t i = low.find('\'');
        while (i != std::string::npos) {
            const size_t e = low.find('\'', i + 1);
            if (e == std::string::npos) break;
            const std::string a = low.substr(i + 1, e - i - 1);
            if (a == "retain") retain = 1;
            else if (a == "non_retain") retain = 0;
            else if (a == "persistent") persistent = 1;
            else if (a == "non_persistent") persistent = 0;
            else if (a == "constant") constant = true;
            i = low.find('\'', e + 1);
        }
    }
}

// 限定符只挂在块上……（见 ParseVarBlock 内的判定）
void StParser::ParseVarBlock(StProgram& prog) {
    // 块头：VAR / VAR_INPUT / VAR_OUTPUT / VAR_IN_OUT / VAR_TEMP /
    //       VAR_GLOBAL / VAR_EXTERNAL，后跟可选块限定符 CONSTANT / RETAIN /
    //       NON_RETAIN。限定符只挂在块上（matiec iec_bison.yy:4203-4252、
    //       :5348、:5383、:4330、:4443 全是 "VAR <qual> list END_VAR"），
    //       没有逐条声明级的写法；VAR_TEMP 与 VAR_IN_OUT 不带限定符。
    StVarDecl::Dir dir = StVarDecl::Dir::Internal;
    const char* dirKw = "VAR";
    if (IsKw("VAR_INPUT")) {
        dir = StVarDecl::Dir::In;
        dirKw = "VAR_INPUT";
    } else if (IsKw("VAR_OUTPUT")) {
        dir = StVarDecl::Dir::Out;
        dirKw = "VAR_OUTPUT";
    } else if (IsKw("VAR_IN_OUT")) {
        dir = StVarDecl::Dir::InOut;
        dirKw = "VAR_IN_OUT";
    } else if (IsKw("VAR_TEMP")) {
        dir = StVarDecl::Dir::Temp;
        dirKw = "VAR_TEMP";
    } else if (IsKw("VAR_GLOBAL")) {
        dir = StVarDecl::Dir::Global;
        dirKw = "VAR_GLOBAL";
    } else if (IsKw("VAR_EXTERNAL")) {
        dir = StVarDecl::Dir::External;
        dirKw = "VAR_EXTERNAL";
    } else if (IsKw("VAR_STAT")) {
        dir = StVarDecl::Dir::Stat;
        dirKw = "VAR_STAT";
    } else if (!IsKw("VAR")) {
        Fail(Peek(), "内部错误：期望 VAR 系关键字");
    }
    // IEC 61131-3 的 program_declaration 带 var1_declarations，即 PROGRAM 也有
    // VAR_INPUT / VAR_OUTPUT（配置就是用这两个段把实例接到过程映像/其它变量上）。
    // VAR_IN_OUT 不在 var1 里，PROGRAM 上仍然拒绝。FUNCTION 的形参同样写在
    // VAR_INPUT 里，所以方向段对三种 POU 都部分合法。
    if (dir == StVarDecl::Dir::InOut && prog.kind == StPouKind::Program)
        Fail(Peek(), "VAR_IN_OUT 不能用于 PROGRAM（标准的 program_declaration 只有 "
                     "var1_declarations：VAR_INPUT / VAR_OUTPUT）");
    // VAR_TEMP/VAR_GLOBAL/VAR_EXTERNAL 不是形参段，PROGRAM 里合法。
    // VAR_STAT 是 FB 的实例状态段（IEC 61131-3 表：stat_variable_declarations
    // 只出现在 function_block_declaration 里）。本项目的 FB VAR 本来就是
    // 实例前缀、跨扫描保持的槽，所以 STAT 与 VAR 同语义，单独立段的意义是
    // "这批变量不进接口、调用方不得映射"——因此也只允许在 FB 声明。
    if (dir == StVarDecl::Dir::Stat && prog.kind != StPouKind::FunctionBlock)
        Fail(Peek(), "VAR_STAT 只能用于 FUNCTION_BLOCK（PROGRAM 的保持量请用 "
                     "VAR RETAIN；FUNCTION 的局部状态本身就不存在）");
    // FUNCTION 的裸 VAR 段是局部变量（IEC 61131-3 function_var_declarations；
    // matiec 的 private_vt 在 FUNCTION 里同样是每次调用重建的局部量），不是形参。
    // 落成 Temp 走调用帧工作区：不进接口（调用方不必绑定）、跨调用不保持。
    if (dir == StVarDecl::Dir::Internal && prog.kind == StPouKind::Function)
        dir = StVarDecl::Dir::Temp;
    Next();

    // 块限定符：用"下一个 token 不是 ':'"来判定它是限定符而不是变量名，
    // 这样 AT/CONSTANT/RETAIN 不必进保留字表，老工程里同名变量不受影响
    // （声明一定是 name ':' ... 开头）。
    bool blkConstant = false;
    bool blkRetain = false;
    bool blkPersistent = false;
    {   // 块级 pragma：VAR {attribute 'retain'} ... END_VAR 也接受（表格生成的
        // 文本只在逐条声明前打 pragma，块级是给用户手写留的口子）
        int r = -1;
        int pe = -1;
        ConsumePragmas(blkConstant, r, pe);
        if (r >= 0) blkRetain = (r == 1);
        if (pe >= 0) blkPersistent = (pe == 1);
    }
    const bool qualsAllowed = dir != StVarDecl::Dir::Temp &&
                              dir != StVarDecl::Dir::InOut;
    for (;;) {
        bool eat = false;
        if (qualsAllowed && IsKw("CONSTANT") && Peek(1).kind != StTokKind::Colon) {
            blkConstant = true; eat = true;
        } else if (qualsAllowed && IsKw("NON_RETAIN") && Peek(1).kind != StTokKind::Colon) {
            blkRetain = false; eat = true;
        } else if (qualsAllowed && IsKw("RETAIN") && Peek(1).kind != StTokKind::Colon) {
            blkRetain = true; eat = true;
        } else if (qualsAllowed && IsKw("NON_PERSISTENT") &&
                   Peek(1).kind != StTokKind::Colon) {
            blkPersistent = false; eat = true;
        } else if (qualsAllowed && IsKw("PERSISTENT") &&
                   Peek(1).kind != StTokKind::Colon) {
            blkPersistent = true; eat = true;
        }
        if (!eat) break;
        Next();
    }
    if (!qualsAllowed) {
        for (const char* q : {"CONSTANT", "RETAIN", "NON_RETAIN", "PERSISTENT",
                              "NON_PERSISTENT"})
            if (IsKw(q) && Peek(1).kind != StTokKind::Colon)
                Fail(Peek(), std::string(q) + " 不能用于 " + dirKw);
    }

    while (!IsKw("END_VAR")) {
        if (Peek().kind == StTokKind::End)
            Fail(Peek(), "VAR 块缺少 END_VAR");

        // 声明前 pragma（common/StDecl.cpp 的 PragmaLine 生成的正是这一形状：
        //   VAR_INPUT
        //     {attribute 'retain'}
        //     push_b AT %MW100 : BOOL := FALSE;
        // 不认的话编辑器表格里的保持/常量标记贴回 ST 就丢，或让用户撞词法错）
        bool dConstant = false;
        int dRetain = -1;
        int dPersistent = -1;
        ConsumePragmas(dConstant, dRetain, dPersistent);

        std::vector<std::pair<std::string, StPos>> names;
        const StToken& t0 = Peek();
        names.push_back({ExpectIdent("变量名"), StPos{t0.line, t0.col}});
        while (Peek().kind == StTokKind::Comma) {
            Next();
            const StToken& ti = Peek();
            names.push_back({ExpectIdent("变量名"), StPos{ti.line, ti.col}});
        }

        // AT 直接变量（IEC located variable）：matiec 的产生式是
        //   located_var_decl : variable_name location ':' located_var_spec_init
        // 即"一个地址配一个名字"，逗号列表带地址在标准里不合法，这里照拒。
        std::string addr;
        bool addrIncomplete = false;
        if (IsKw("AT")) {
            Next();
            const StToken& dv = Peek();
            if (dv.kind != StTokKind::Direct)
                Fail(dv, "AT 之后需要直接变量（%I/%Q/%M 开头，如 %MW8000、%QX0.3）");
            addr = dv.text;
            // 未完成定位（%I* / %Q* / %M*，可带宽度字母）：区已定、偏移由配置补。
            // IEC 把它单列成 incomplete_located_var_decl，只允许出现在 POU 的变量
            // 段里；FUNCTION 没有实例状态、也没有可补它的那一层（matiec 在
            // iec_bison.yy:5157 同样拒），所以这里精确拒绝而不是静默接受。
            addrIncomplete = !addr.empty() && addr.back() == '*';
            if (addrIncomplete) {
                if (prog.kind == StPouKind::Function)
                    Fail(dv, "'" + names[0].first + "' 用了未完成定位 " + addr +
                                 "（FUNCTION 不能声明 incomplete located variable，"
                                 "要延迟补偏移请写进 PROGRAM/FB 的 VAR）");
                if (dir == StVarDecl::Dir::External)
                    Fail(dv, "VAR_EXTERNAL 不能带未完成定位 " + addr +
                                 "（它引用的全局变量自己已经有地址）");
            }
            Next();
            if (names.size() > 1)
                Fail(t0, "'" + names[0].first + ", …' 逗号列表不能带 AT 地址"
                         "（一个地址只能声明一个变量）");
            if (dir == StVarDecl::Dir::External && !addrIncomplete)
                Fail(t0, "VAR_EXTERNAL 变量不能带 AT 地址（它是全局变量的引用）");
        }
        if (dir == StVarDecl::Dir::External && names.size() > 1)
            Fail(t0, "VAR_EXTERNAL 不支持逗号列表（每条声明单独写）");

        Expect(StTokKind::Colon, "':'（变量名后）");

        bool isPtr = false;
        bool isRef = false;
        int ptrDepth = 1;
        long long sCap = 0;
        auto [type, dims] = ParseTypeSpec(&isPtr, &sCap, &isRef, &ptrDepth);
        // name : INT (0..100) —— 范围必须留住，否则"收下约束却无人校验"
        long long subLo = 0, subHi = 0;
        const bool hasSub = ParseSubrangeSuffix(type, isPtr, !dims.empty(),
                                                false, &subLo, &subHi);

        // 边沿声明 name : BOOL R_EDGE / F_EDGE（matiec iec_bison.yy:3773-3782：
        // edge_declaration 只出现在 input_declaration 里，即 VAR_INPUT 专用限定符）。
        // 语义不是"收下就好"：codegen 在体首把本次注入值与上次原始值比较，只保留跳变
        // 那一拍（见 StCodegen::EmitEdgeFilter）。
        int edgeKind = 0;
        if (IsKw("R_EDGE") || IsKw("F_EDGE")) {
            const StToken& ek = Next();
            if (!IEquals(type, "BOOL") || isPtr)
                Fail(ek, ek.text + " 只能用在与 BOOL 的组合上（name : BOOL " +
                              ek.text + "）");
            if (dir != StVarDecl::Dir::In)
                Fail(ek, std::string(ek.text) + " 是 VAR_INPUT 的限定符（IEC/matiec 的 "
                           "edge_declaration 只在 input_declaration 里出现）；'" +
                           names[0].first + "' 声明在别的段里没有输入注入可过滤");
            edgeKind = IEquals(ek.text, "R_EDGE") ? 1 : 2;
        }

        // ---- 泛型形参约束（ANY_*，第 3 版 §3.3.1）----
        // 泛型**不是集合里的一个类型**，是形参上的约束。所以两件事必须在这里守住：
        //   1. 只允许形参位置（VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT）。写进 VAR/VAR_TEMP/
        //      VAR_GLOBAL 要拒 —— 那问的是"给一个宽度未知的变量分配存储"，无解。
        //   2. 泛型不能带数组/指针/容量/子范围修饰：约束描述的是"收哪种标量"，
        //      再叠加形状修饰就没有对应的实参可匹配（也超出本实现的支持范围）。
        const StGenericClass generic = StGenericOf(type);
        if (generic != StGenericClass::None) {
            const bool formalPos = dir == StVarDecl::Dir::In ||
                                   dir == StVarDecl::Dir::Out ||
                                   dir == StVarDecl::Dir::InOut;
            if (!formalPos)
                Fail(t0, "泛型类型 '" + type + "' 只能声明在 VAR_INPUT / VAR_OUTPUT / "
                         "VAR_IN_OUT 上（它是形参的类型约束，不是一个可分配存储的类型；"
                         "普通变量请写具体类型）");
            if (isPtr || isRef)
                Fail(t0, "泛型类型 '" + type + "' 不能与 POINTER TO / REFERENCE TO 组合"
                         "（约束描述的是标量实参，指针另有自己的类型检查）");
            if (!dims.empty())
                Fail(t0, "泛型类型 '" + type + "' 不能作数组元素（请写具体元素类型）");
            if (sCap != 0)
                Fail(t0, "泛型类型 '" + type + "' 不能带 [n] 容量参数");
            if (hasSub)
                Fail(t0, "泛型类型 '" + type + "' 不能带子范围约束 (lo..hi)");
            // 只支持整数族约束。理由是实现在代码里的：泛型形参在体内按整数形态
            // 生成（IR 槽的默认形态），也没有"按实参类型实例化泛型体"这一步。
            // 收下 ANY_REAL 而按整数生成，会得到一段把浮点位模式当整数算的代码 ——
            // 那比报错糟得多。四个整数族约束覆盖了通用工具函数的主流用法。
            if (generic == StGenericClass::AnyReal ||
                generic == StGenericClass::AnyString ||
                generic == StGenericClass::AnyDate ||
                generic == StGenericClass::AnyDerived)
                Fail(t0, "泛型约束 '" + type + "' 本实现不支持（泛型形参在体内按整数形态"
                         "生成，只支持 ANY / ANY_NUM / ANY_INT / ANY_BIT 四个整数族"
                         "约束；浮点/字符串/时间/派生类型请写具体类型）");
        }

        StVarDecl proto;
        proto.type = std::move(type);
        proto.dims = std::move(dims);
        proto.isPointer = isPtr;
        proto.isReference = isRef;
        proto.ptrDepth = ptrDepth;
        proto.strLen = sCap;
        proto.generic = generic;
        proto.dir = dir;
        proto.addr = addr;
        proto.incompleteAddr = addrIncomplete;
        proto.constant = blkConstant || dConstant;
        proto.retain = dRetain >= 0 ? (dRetain == 1) : blkRetain;
        proto.persistent = dPersistent >= 0 ? (dPersistent == 1) : blkPersistent;
        proto.hasSub = hasSub;
        proto.subLo = subLo;
        proto.subHi = subHi;
        proto.edge = edgeKind;
        proto.pos = {t0.line, t0.col};

        if (Peek().kind == StTokKind::Assign) {
            Next();
            if (proto.dims.empty()) {
                ParseScalarInit(proto);
            } else {
                // 数组初始化列表 [v1, v2, ...]：标量/嵌套列表/重复形式，
                // 全部按书写序打平（ParseArrayInitElems，语义对齐 matiec）
                Expect(StTokKind::LBracket, "'['（数组初始化列表）");
                long long total = 1;
                for (const StDim& dim : proto.dims)
                    total *= dim.second - dim.first + 1;
                ParseArrayInitElems(&proto.arrayInit, &proto.arrayInitEnums, total);
                Expect(StTokKind::RBracket, "']'（数组初始化列表）");
            }
        }
        Expect(StTokKind::Semi, "';'（变量声明末尾）");

        for (const auto& n : names) {
            StVarDecl d = proto;
            d.name = n.first;
            d.pos = n.second;
            prog.decls.push_back(std::move(d));
        }
        // 整型 VAR CONSTANT 进常量表：后声明的数组/子范围边界可以引用它
        // （matiec -a 的常量折叠；只收整型标量，REAL/字符串/枚举常量不作边界用）。
        if (blkConstant || dConstant) {
            for (size_t i = prog.decls.size() - names.size(); i < prog.decls.size(); ++i) {
                const StVarDecl& d = prog.decls[i];
                if (!d.dims.empty() || !d.hasInit || !d.enumInit.empty() ||
                    d.init.IsReal() || d.init.IsStr())
                    continue;
                constInts_[ToLowerCopy(d.name)] = d.init.AsInt();
            }
        }
    }
    Next();  // END_VAR
    if (Peek().kind == StTokKind::Semi) Next();  // 容忍 END_VAR 后分号
}

// ---- TYPE...END_TYPE 数据类型块 ----

void StParser::ParseTypeDecls(StTypeTable& out) {
    // 类型名 -> 其类型名 token 位置（用于解析后的成员类型/别名链校验报错定位）
    std::vector<std::pair<std::string, StPos>> structPos, unionPos, aliasPos;
    // 成员声明前的 pragma：CODESYS 允许给 STRUCT/UNION 成员单独设
    // {attribute 'symbol'}。只收 symbol，其它 attribute 与成员符号无关。
    auto takeMemberAttrs = [this]() {
        std::string attrs;
        while (Peek().kind == StTokKind::Pragma) {
            const std::string& raw = Peek().text;
            if (ToLowerCopy(raw).find("symbol") != std::string::npos) {
                if (!attrs.empty()) attrs += ",";
                attrs += raw;
            }
            Next();
        }
        return attrs;
    };
    auto takeTypeAttrs = [this](bool& qualifiedOnly, bool& strictEnum) {
        while (Peek().kind == StTokKind::Pragma) {
            const std::string low = ToLowerCopy(Peek().text);
            if (low.find("attribute") != std::string::npos) {
                size_t i = low.find('\'');
                while (i != std::string::npos) {
                    const size_t e = low.find('\'', i + 1);
                    if (e == std::string::npos) break;
                    const std::string a = low.substr(i + 1, e - i - 1);
                    if (a == "qualified_only") qualifiedOnly = true;
                    else if (a == "strict") strictEnum = true;
                    i = low.find('\'', e + 1);
                }
            }
            Next();
        }
    };
    for (;;) {
        bool blockQualified = false, blockStrict = false;
        takeTypeAttrs(blockQualified, blockStrict);
        if (!IsKw("TYPE")) break;
        Next();
        while (!IsKw("END_TYPE")) {
            if (Peek().kind == StTokKind::End)
                Fail(Peek(), "TYPE 块缺少 END_TYPE");
            bool itemQualified = blockQualified, itemStrict = blockStrict;
            takeTypeAttrs(itemQualified, itemStrict);
            if (IsKw("END_TYPE")) break;
            const StToken& nameTok = Peek();
            const std::string name = ExpectIdent("类型名");
            Expect(StTokKind::Colon, "':'（类型名后）");

            if (IsKw("STRUCT")) {
                // 结构体：STRUCT 成员; ... END_STRUCT;
                Next();
                std::vector<StStructMember> members;
                while (!IsKw("END_STRUCT")) {
                    if (Peek().kind == StTokKind::End)
                        Fail(Peek(), "STRUCT 缺少 END_STRUCT");
                    const std::string memberLead0 = Peek().leadComment;
                    const std::string memberAttrs = takeMemberAttrs();
                    if (IsKw("END_STRUCT")) break;   // 悬空 pragma：没有成员可挂
                    const StToken& m0 = Peek();
                    // 注释取"离成员名最近"的一段：写在 pragma 前一行也仍属于该成员
                    //（`(* 说明 *)\n{attribute 'symbol' := 'read'}\na : INT;`）。
                    const std::string memberLead =
                        m0.leadComment.empty() ? memberLead0 : m0.leadComment;
                    std::vector<std::pair<std::string, StPos>> names;
                    names.push_back({ExpectIdent("成员名"), StPos{m0.line, m0.col}});
                    while (Peek().kind == StTokKind::Comma) {
                        Next();
                        const StToken& mi = Peek();
                        names.push_back({ExpectIdent("成员名"), StPos{mi.line, mi.col}});
                    }
                    Expect(StTokKind::Colon, "':'（成员名后）");
                    long long mcap = 0;
                    int mDepth = 0;
                    bool mRef = false;
                    auto [mtype, mdims] = ParseTypeSpec(nullptr, &mcap, &mRef, &mDepth);
                    if (mDepth > 0 || mRef)
                        Fail(m0, "结构体/数组成员暂不支持 POINTER TO / REFERENCE TO / "
                                 "REF_TO 类型（本实现的指针只在变量声明层落地）");
                    ParseSubrangeSuffix(mtype, false, !mdims.empty(), /*acceptOnly=*/true);
                    // 行尾注释归本成员：先取再消费，别让它挂到下一个成员头上。
                    const std::string semiTrail = Peek().trailComment;
                    Expect(StTokKind::Semi, "';'（成员声明末尾）");
                    const std::string memberComment =
                        semiTrail.empty() ? memberLead : semiTrail;
                    for (const auto& n : names) {
                        // 成员名在类型内唯一（标识符大小写不敏感；成员访问与整块
                        // 拷贝都按 IEquals 找成员，重名会"取第一个"与"拷贝后者
                        // 覆盖前者"并存，行为含糊——matiec 同样报错）
                        for (const auto& m : members)
                            if (IEqualsS(m.name, n.first))
                                FailAt(n.second.line, n.second.col,
                                       "结构体 '" + name + "' 的成员 '" + n.first +
                                           "' 重复定义（先见于 '" + m.name + "'）");
                        members.push_back(
                            {n.first, mtype, mdims, mcap, memberAttrs, memberComment});
                    }
                }
                Next();  // END_STRUCT
                if (out.structs.count(name) || out.unions.count(name) ||
                    out.enums.count(name) || out.aliases.count(name))
                    Fail(nameTok, "重复的类型定义 '" + name + "'");
                out.structs[name] = std::move(members);
                structPos.push_back({name, StPos{nameTok.line, nameTok.col}});
            } else if (IsKw("UNION")) {
                // 联合体（第 3 版 §6.4.3）：UNION 成员; ... END_UNION;
                // 与结构体的根本差别：成员**共享同一段存储**，所以 UNION 变量只占
                // 一个槽，成员访问是"按成员类型重解释这段位模式"（见 codegen 的
                // EmitUnionView，全部用既有的位模式复制/扩展算子实现）。
                // 由此产生的硬约束在解析期就守住，不留到运行期才发现：
                //   · 成员只能是标量 —— 数组/字符串需要自己的子槽，而 UNION 只有
                //     一段存储；
                //   · 成员不能是指针/引用 —— "槽编号"语义与"共享位模式"没有共同点。
                Next();
                std::vector<StStructMember> members;
                while (!IsKw("END_UNION")) {
                    if (Peek().kind == StTokKind::End)
                        Fail(Peek(), "UNION 缺少 END_UNION");
                    const std::string memberLead0 = Peek().leadComment;
                    const std::string memberAttrs = takeMemberAttrs();
                    if (IsKw("END_UNION")) break;
                    const StToken& m0 = Peek();
                    const std::string memberLead =
                        m0.leadComment.empty() ? memberLead0 : m0.leadComment;
                    std::vector<std::pair<std::string, StPos>> names;
                    names.push_back({ExpectIdent("成员名"), StPos{m0.line, m0.col}});
                    while (Peek().kind == StTokKind::Comma) {
                        Next();
                        const StToken& mi = Peek();
                        names.push_back({ExpectIdent("成员名"), StPos{mi.line, mi.col}});
                    }
                    Expect(StTokKind::Colon, "':'（成员名后）");
                    long long mcap = 0;
                    int mDepth = 0;
                    bool mRef = false;
                    auto [mtype, mdims] = ParseTypeSpec(nullptr, &mcap, &mRef, &mDepth);
                    if (mDepth > 0 || mRef)
                        Fail(m0, "UNION 成员不能是指针/引用（成员共享同一段存储，"
                                 "指针的'槽编号+1'语义在这里没有对应物）");
                    if (!mdims.empty())
                        Fail(m0, "UNION 成员不能是数组（数组需要自己的子槽，而 UNION "
                                 "只有一段存储）。需要数组视图请拆成多个标量成员，"
                                 "或用 STRUCT + 位模式复制函数");
                    if (mcap != 0)
                        Fail(m0, "UNION 成员不能是 STRING/WSTRING（字符串槽的形态与"
                                 "数值槽互斥，无法作为同一段数值存储的视图）");
                    const std::string semiTrail = Peek().trailComment;
                    Expect(StTokKind::Semi, "';'（成员声明末尾）");
                    const std::string memberComment =
                        semiTrail.empty() ? memberLead : semiTrail;
                    for (const auto& n : names) {
                        for (const auto& m : members)
                            if (IEqualsS(m.name, n.first))
                                FailAt(n.second.line, n.second.col,
                                       "UNION '" + name + "' 的成员 '" + n.first +
                                           "' 重复定义（先见于 '" + m.name + "'）");
                        members.push_back({n.first, mtype, {}, 0, memberAttrs,
                                           memberComment});
                    }
                }
                Next();  // END_UNION
                if (members.empty())
                    Fail(nameTok, "UNION '" + name + "' 至少要有一个成员（没有成员的"
                                  "联合体没有可访问的视图，八成是漏写）");
                if (out.structs.count(name) || out.unions.count(name) ||
                    out.enums.count(name) || out.aliases.count(name))
                    Fail(nameTok, "重复的类型定义 '" + name + "'");
                out.unions[name] = std::move(members);
                unionPos.push_back({name, StPos{nameTok.line, nameTok.col}});
            } else if (Peek().kind == StTokKind::LParen) {
                // 枚举：(V1, V2 := 5, V3)
                Next();
                std::vector<std::pair<std::string, long long>> values;
                long long next = 0;
                for (;;) {
                    const StToken vt = Peek();
                    const std::string vname = ExpectIdent("枚举值名");
                    // 枚举值在类型内唯一（标识符大小写不敏感；值名按 IEquals 查
                    // 表，重名时先见者赢，行为含糊——matiec 同样报错）
                    for (const auto& prev : values)
                        if (IEqualsS(prev.first, vname))
                            Fail(vt, "枚举 '" + name + "' 的值 '" + vname +
                                         "' 重复定义（先见于 '" + prev.first + "'）");
                    long long vval = next;
                    if (Peek().kind == StTokKind::Assign) {
                        Next();
                        vval = ParseSignedInt();
                    }
                    values.push_back({vname, vval});
                    next = vval + 1;
                    if (Peek().kind == StTokKind::Comma) { Next(); continue; }
                    break;
                }
                Expect(StTokKind::RParen, "')'（枚举值列表）");
                if (out.structs.count(name) || out.enums.count(name) ||
                    out.aliases.count(name))
                    Fail(nameTok, "重复的类型定义 '" + name + "'");
                out.enums[name] = std::move(values);
                if (itemQualified) out.qualifiedEnums.insert(name);
                if (itemStrict) out.strictEnums.insert(name);
            } else {
                // 别名：MyInt : INT; / MyArr : ARRAY[1..3] OF INT; /
                //       MyStr : STRING[10]; / MyRange : INT (0..100);
                long long acap = 0;
                auto [ttype, tdims] = ParseTypeSpec(nullptr, &acap);
                long long asLo = 0, asHi = 0;
                const bool asHas = ParseSubrangeSuffix(ttype, false, !tdims.empty(),
                                                       false, &asLo, &asHi);
                // 元素是数组别名（TYPE B : ARRAY[0..1] OF A，A 本身是数组别名）就是
                // IEC 的嵌套数组：这里**不展开也不拦**，别名沿链累积维度交给使用点
                // （ExpandAlias），与 ParseTypeSpec 里 ARRAY OF ARRAY 同一条路。
                if (out.structs.count(name) || out.enums.count(name) ||
                    out.aliases.count(name))
                    Fail(nameTok, "重复的类型定义 '" + name + "'");
                StTypeAlias def;
                def.type = std::move(ttype);
                def.strLen = acap;
                def.hasSub = asHas;
                def.subLo = asLo;
                def.subHi = asHi;
                for (const auto& d : tdims) def.dims.push_back({d.first, d.second});
                out.aliases[name] = std::move(def);
                aliasPos.push_back({name, StPos{nameTok.line, nameTok.col}});
            }
            Expect(StTokKind::Semi, "';'（类型定义末尾）");
        }
        Next();  // END_TYPE
        if (Peek().kind == StTokKind::Semi) Next();  // 容忍 END_TYPE 后分号
    }
    // 结构体成员里的别名在此补展开（成员声明解析时类型表还没建全，例如成员
    // 类型是本块后面才声明的数组别名）。成员自己是数组、别名也带维度 = IEC 的
    // 嵌套数组，两组维度按行主序接在一起，不再是"数组的数组"报错。
    for (const auto& [sname, spos] : structPos) {
        for (auto& m : out.structs[sname]) {
            std::string mt = m.type;
            std::vector<StDim> mdims;
            long long mcap = 0;
            if (!ExpandAlias(mt, out, &mt, &mdims, &mcap)) continue;
            m.type = std::move(mt);
            for (const auto& d : mdims) m.dims.push_back({d.first, d.second});
            if (m.strLen == 0) m.strLen = mcap;
        }
    }
    // 解析后校验：结构体成员类型必须可解析（基本类型/别名/结构体/枚举），
    // 别名链不得循环。允许引用后面声明的类型（前向引用）。
    for (const auto& [sname, spos] : structPos) {
        for (const auto& m : out.structs[sname]) {
            if (!TypeResolvable(m.type, out))
                Fail(StToken{StTokKind::End, "", 0, spos.line, spos.col, 0},
                     "结构体 '" + sname + "' 成员 '" + m.name + "' 的类型 '" +
                         m.type + "' 无法解析（未知类型或别名循环引用）");
        }
    }
    for (const auto& [uname, upos] : unionPos) {
        // UNION 成员必须是**基本标量类型**：成员共享一段存储、访问靠位模式重解释，
        // 所以成员类型必须有确定的宽度与形态。结构体/枚举/另一个 UNION 都没有
        // "一段位模式"的表示，收下它们只能靠把成员拆成一堆子槽 —— 那就不再是
        // 共享存储了。在这里一次点名，而不是留到 codegen 里报"未知类型"。
        for (const auto& m : out.unions[uname]) {
            if (!IsElemType(m.type))
                Fail(StToken{StTokKind::End, "", 0, upos.line, upos.col, 0},
                     "UNION '" + uname + "' 的成员 '" + m.name + "' 的类型 '" +
                         m.type + "' 不是基本类型（联合体成员只能是 BOOL/整型/位串/"
                         "REAL/LREAL/时间这类有确定宽度的标量）");
        }
    }
    for (const auto& [aname, apos] : aliasPos) {
        if (!TypeResolvable(aname, out))
            Fail(StToken{StTokKind::End, "", 0, apos.line, apos.col, 0},
                 "类型别名 '" + aname + "' 的目标类型无法解析（未知类型或循环引用）");
    }
    if (Peek().kind != StTokKind::End)
        Fail(Peek(), "TYPE 声明之外存在多余内容（类型源应只包含 TYPE...END_TYPE 块）");
}

// ---- 语句 ----

std::vector<StStmtPtr> StParser::ParseStmtsUntil(std::initializer_list<const char*> stopKws,
                                                 const std::string& blockName,
                                                 bool stopAtIntLit) {
    std::vector<StStmtPtr> out;
    while (true) {
        bool stop = false;
        for (const char* kw : stopKws)
            if (IsKw(kw)) { stop = true; break; }
        if (stop) return out;

        const StToken& t = Peek();
        if (t.kind == StTokKind::End)
            Fail(t, blockName + " 块缺少结束关键字");
        if (IsKw("END_PROGRAM"))
            Fail(t, blockName + " 块缺少结束关键字（提前遇到 END_PROGRAM）");
        if (stopAtIntLit && AtCaseLabelStart()) return out;  // CASE 下一分支标签
        if (IsKw("VAR"))
            Fail(t, "VAR 声明只能出现在 POU 的顶层");
        out.push_back(ParseStatement());
    }
}

// 调用实参表（位置/命名、'=>' 输出、NOT 取反输出）。光标停在 ')' 上，由调用方消费。
// FB 实例调用 / FUNCTION 调用 / 方法调用共用这一条：三者只差"被调者怎么解析"，
// 实参语法必须完全一样，否则"同一个写法换个被调者就不能写"。
void StParser::ParseCallArgs(std::vector<StCallArg>& out) {
    bool haveArg = false, allNamed = false;
    while (Peek().kind != StTokKind::RParen) {
        StCallArg a;
        a.pos = {Peek().line, Peek().col};
        // NOT <输出形参> => 变量：取反输出绑定（matiec iec_bison.yy 的
        // not_paramassign）。NOT 必须是实参开头且后随 形参名 '=>'，
        // 否则按普通表达式解析（NOT 是运算符）。
        const bool negatedNow = IsKw("NOT") &&
            Peek(1).kind == StTokKind::Ident &&
            Peek(2).kind == StTokKind::SendTo;
        const bool namedNow = negatedNow ||
            (Peek().kind == StTokKind::Ident &&
             (Peek(1).kind == StTokKind::Assign ||
              Peek(1).kind == StTokKind::SendTo));
        if (namedNow) {
            if (negatedNow) {
                Next();          // NOT
                a.negated = true;
            }
            a.formal = Next().text;
            a.isOutput = Peek().kind == StTokKind::SendTo;
            Next();         // ':=' 或 '=>'
        }
        // 第 1 个实参定下形态，后面必须一致：位置游标与形参名各算各的，
        // 混着写会让后给的实参静默改绑到别的形参（matiec 放过去）
        if (!haveArg) {
            allNamed = namedNow;
            haveArg = true;
        } else if (allNamed != namedNow) {
            Fail(Peek(), namedNow
                             ? "命名实参与位置实参不能混用（要么全部写形参名 := 值）"
                             : "位置实参与命名实参不能混用（要么全部省掉形参名）");
        }
        a.value = ParseExpr();
        out.push_back(std::move(a));
        if (Peek().kind != StTokKind::Comma) break;
        Next();
    }
}

// 表达式位的方法调用形状探测：<基名> ( '.成员' | '[下标]' | '^' | '.位号' )* '.' 方法名 '('
// 只看 token 形状、不建 AST（命中才真的解析；解析失败照常报精确的行列错）。这样
// "inst.member := v" / "inst(IN := x)" / "T1.STOP()" 都不会被抢走。
// 基名只允许标识符与 THIS/SUPER —— 其它关键字不是合法的接收者。
bool StParser::AtMethodCallShape() const {
    // 出界一律当文件结束：Peek 会把越界下标钳到最后一个 token 上，直接用它会让
    // 下面的循环在"最后一个是 '.'"这种残缺源码上原地打转。
    auto kindAt = [&](size_t off) -> StTokKind {
        if (pos_ + off >= tk_.size()) return StTokKind::End;
        return tk_[pos_ + off].kind;
    };
    if (kindAt(0) != StTokKind::Ident) return false;
    if (IsKeyword(Peek().text) && !IEquals(Peek().text, "THIS") &&
        !IEquals(Peek().text, "SUPER"))
        return false;
    size_t i = 1;
    for (;;) {
        if (kindAt(i) == StTokKind::LBracket) {
            int depth = 0;   // 下标里可以再嵌 [ ]（多维下标 a[i, j] 与嵌套表达式）
            for (;;) {
                const StTokKind k = kindAt(i);
                if (k == StTokKind::End) return false;
                if (k == StTokKind::LBracket) {
                    ++depth;
                } else if (k == StTokKind::RBracket) {
                    if (--depth == 0) { ++i; break; }
                }
                ++i;
            }
            continue;
        }
        if (kindAt(i) == StTokKind::Deref) { ++i; continue; }
        if (kindAt(i) != StTokKind::Dot) return false;
        const StTokKind after = kindAt(i + 1);
        if (after != StTokKind::Ident && after != StTokKind::IntLit) return false;
        // ". 标识符 (" = 方法名（位号是 IntLit，不参与）
        if (after == StTokKind::Ident && kindAt(i + 2) == StTokKind::LParen) return true;
        i += 2;
    }
}

// 方法调用的接收者：与 ParseVarWithSuffix 同一套后缀链，但在 ". 方法名 (" 之前停下
//（调用方随后消费 ". 方法名 ("）。支持 inst / inst.inner / arr[0] / p^ / THIS / SUPER。
StExprPtr StParser::ParseMethodReceiver() {
    const StToken& t = Peek();
    return ParseVarWithSuffix(t, /*stopAtCall=*/true);
}

StStmtPtr StParser::ParseStatement() {
    const StToken& t = Peek();
    auto stmt = std::make_unique<StStmt>();
    stmt->pos = {t.line, t.col};

    if (t.kind == StTokKind::Semi) {  // 空语句，容忍
        Next();
        stmt->kind = StStmt::Kind::Empty;
        return stmt;
    }
    // 语句位的编译指示：matiec 的 statement_list 允许 pragma（iec_bison.yy:7886）。
    // 只放行**不改变执行语义**的那一类（{attribute …}，判据与声明位 ConsumePragmas
    // 同一条）；条件编译与 {__SET_VAR} 会真改程序内容或依赖 C 后端，静默跳过等于
    // "语法收下、语义丢弃"，一律点名拒绝。
    if (t.kind == StTokKind::Pragma) {
        std::string low;
        for (unsigned char ch : t.text)
            low += static_cast<char>(std::tolower(ch));
        if (low.rfind("attribute", 0) == 0) {
            Next();
            stmt->kind = StStmt::Kind::Empty;
            return stmt;
        }
        if (low == "if" || low == "else" || low == "end_if" || low == "elsif" ||
            low.rfind("if ", 0) == 0 || low.rfind("elsif ", 0) == 0 ||
            low.rfind("define", 0) == 0)
            Fail(t, "语句内不支持条件编译 pragma '{if}/{else}/{end_if}/{define}'："
                    "跳过会静默改变程序内容，需要条件编译请在构建前预处理源文件");
        if (low.find("__set_var") != std::string::npos)
            Fail(t, "语句内不支持 '{__SET_VAR(...)}'：那是参考实现往 C 后端直接塞表达式的"
                    "写法，本项目的运行期是 IR 解释器，没有对应物");
        if (low.find("code generation") != std::string::npos)
            Fail(t, "{disable/enable code generation} 只在 POU 声明前后有效"
                    "（体内出现无法判断它管到哪一段）");
        if (low.find("include") != std::string::npos)
            Fail(t, "{#include} 在编译前由宿主展开，源码里不该还剩着它"
                    "（展开失败时宿主会直接报错，不会喂给编译器）");
        Fail(t, "语句内不支持 pragma '{" + t.text +
                    "'}'（这里只放行不改变执行语义的 {attribute …}）");
    }
    if (IsKw("IF")) return ParseIf();
    if (IsKw("CASE")) return ParseCase();
    if (IsKw("FOR")) return ParseFor();
    if (IsKw("WHILE")) return ParseWhile();
    if (IsKw("REPEAT")) return ParseRepeat();
    if (IsKw("EXIT")) {
        Next();
        stmt->kind = StStmt::Kind::Exit;
        if (Peek().kind == StTokKind::Semi) Next();
        return stmt;
    }
    // CONTINUE：结束本次迭代（IEC 61131-3 第 3 版；matiec iec_bison.yy:8455）
    if (IsKw("CONTINUE")) {
        Next();
        stmt->kind = StStmt::Kind::Continue;
        if (Peek().kind == StTokKind::Semi) Next();  // 容忍缺分号（与 EXIT 一致）
        return stmt;
    }
    if (IsKw("RETURN")) {
        Next();
        stmt->kind = StStmt::Kind::Return;
        if (Peek().kind == StTokKind::Semi) Next();  // 容忍缺分号（与 EXIT 一致）
        return stmt;
    }

    // JMP <标签> ; —— IEC 61131-3 的派生语言元素。故意**不**进上面的保留字表：
    // 现有工程里叫 jmp 的变量不该因为这次改动变非法，所以按"JMP 紧跟一个标识符"
    // 的形状判定（三个字母 + 后面是 Ident 才算）。CFC 的跳转元件发的就是这条。
    if (t.kind == StTokKind::Ident && t.text.size() == 3) {
        static const char kJmpWord[3] = {'j', 'm', 'p'};
        bool isJmp = true;
        for (int i = 0; i < 3; ++i) {
            const char c = static_cast<char>(
                std::tolower(static_cast<unsigned char>(t.text[static_cast<size_t>(i)])));
            if (c != kJmpWord[i]) { isJmp = false; break; }
        }
        if (isJmp) {
            if (Peek(1).kind != StTokKind::Ident) Fail(t, "JMP 后面要跟标签名");
            Next();                                   // 吃掉 JMP
            stmt->kind = StStmt::Kind::Jump;
            stmt->label = Next().text;                // 标签名原文
            if (Peek().kind == StTokKind::Semi) Next();
            return stmt;
        }
    }

    if (t.kind == StTokKind::Ident || t.kind == StTokKind::Direct) {
        // 标签语句 `lbl:`（[CO]CFCLabelElement.cs:60 发的就是 Text.Text + ":"）。
        // 必须抢在赋值/任务调用判定之前；`x := 1` 的冒号后面跟的是 := 而不是
        // 语句结束，所以"Ident 紧跟 Colon"这一条就足够区分。CASE 的分支标签由
        // ParseCase 自己收（stengine 里走 ParseCaseEntry），不会落到这条上。
        if (t.kind == StTokKind::Ident && Peek(1).kind == StTokKind::Colon) {
            stmt->kind = StStmt::Kind::Label;
            stmt->label = t.text;
            Next();   // 标签名
            Next();   // ':'
            if (Peek().kind == StTokKind::Semi) Next();   // 允许 `lbl: ;` 写法
            return stmt;
        }

        // 赋值：目标 = 标量 | 成员链 | 数组元素 | 解引用 | 直接变量
        // （pt.x := ... / arr[i] := ... / p^ := ... / %QX0.3 := ...）
        // 任务服务调用（IEC 61131-3 的 t.STOP()/t.START()/t.RESET()）：形状与"成员链
        // 赋值"的前缀一样（ident '.' ident），必须抢在赋值判定前分流，否则会被读成
        // "T1.STOP := ..." 报"期望 ':='"。这里只认形状+服务名，任务名对不对由代码
        // 生成对着工程任务表判 —— 语法层不拿变量表猜。
        if (Peek(1).kind == StTokKind::Dot && Peek(2).kind == StTokKind::Ident &&
            Peek(3).kind == StTokKind::LParen) {
            std::string svc;
            for (unsigned char ch : Peek(2).text)
                svc += static_cast<char>(std::toupper(ch));
            static const char* kTaskServices[] = {"STOP", "START", "RESET",
                                                 "KILL", "ABORT", "WAIT", "UWAIT"};
            bool isService = false;
            for (const char* sv : kTaskServices)
                if (svc == sv) { isService = true; break; }
            if (isService) {
                stmt->kind = StStmt::Kind::TaskCtl;
                stmt->task = Next().text;   // 任务名
                Next();                     // '.'
                Next();                     // 服务名
                Next();                     // '('
                if (Peek().kind != StTokKind::RParen)
                    Fail(Peek(), "任务服务不带实参（IEC 的 t.STOP()/START()/RESET() 无参）");
                Next();                     // ')'
                Expect(StTokKind::Semi, "';'（任务服务调用末尾）");
                stmt->service = svc;
                return stmt;
            }
        }
        // 方法调用语句（OOP）：inst.M(...); / THIS.M(); / SUPER.M();
        // 必须排在**赋值判定之前** —— "inst.M(" 的形状与成员链赋值的前缀一样。
        // 任务服务白名单已经在上面分走过（`T1.STOP()` 仍按任务服务解析，方法名
        // 恰好叫 STOP 的实例方法会被它遮住，这是有意保留的优先级）。
        if (t.kind == StTokKind::Ident && AtMethodCallShape()) {
            stmt->kind = StStmt::Kind::MethodCall;
            stmt->target = ParseMethodReceiver();
            Next();                                  // '.'
            stmt->callee = ExpectIdent("方法名");
            Next();                                  // '('
            ParseCallArgs(stmt->callArgs);
            Expect(StTokKind::RParen, "')'（方法实参列表末尾）");
            Expect(StTokKind::Semi, "';'（方法调用语句末尾）");
            return stmt;
        }
        if (Peek(1).kind == StTokKind::Assign || Peek(1).kind == StTokKind::Dot ||
            Peek(1).kind == StTokKind::LBracket || Peek(1).kind == StTokKind::Deref) {
            stmt->kind = StStmt::Kind::Assign;
            stmt->target = ParseVarWithSuffix(t);
            Expect(StTokKind::Assign, "':='（赋值）");
            stmt->value = ParseExpr();
            Expect(StTokKind::Semi, "';'（赋值语句末尾）");
            return stmt;
        }
        // 引用绑定：r REF= x;（IEC 61131-3 v3 的 REF= 运算符）
        // 只在语句起始位置识别，因此不会误伤 "IF ref = x THEN"（那里 ref 是普通
        // 变量名、= 是比较）：语句位上 "标识符 标识符 =" 的形态本来就无合法解释。
        if (t.kind == StTokKind::Ident && Peek(1).kind == StTokKind::Ident &&
            IEquals(Peek(1).text, "REF") && Peek(2).kind == StTokKind::Eq) {
            stmt->kind = StStmt::Kind::RefAssign;
            stmt->target = ParseVarWithSuffix(t);
            Next();   // REF
            Next();   // '='
            stmt->value = ParseExpr();
            Expect(StTokKind::Semi, "';'（REF= 绑定语句末尾）");
            return stmt;
        }
        // 任务服务调用：`T1.STOP();` / `T1.START();` / `T1.RESET();`
        // IEC 61131-3 把任务当可寻址对象，服务经点号调用。这里只认形状
        //（ident '.' ident '(' ')'），任务名/服务名对不对由代码生成对着工程任务表判
        // —— 语法层不拿名字猜，免得把一个普通结构体成员的无参调用误吞掉。
        // 调用语句：名 '(' … ')' ';'
        //   fbInst(IN := x, PT := t, Q => y);   FB 实例调用（输出经 "=>" 拷到变量）
        //   fbInst(NOT ENO => err);             取反输出绑定（matiec 扩展，仅 BOOL 输出）
        //   myFunc(1, 2);                       FUNCTION 语句调用（返回值丢弃）
        //   DREF(p) := v;                       函数式解引用作赋值目标（= p^ := v）
        // 与 matiec 一致：实参可命名（形参 := 表达式 / 形参 => 变量）也可位置。
        if (t.kind == StTokKind::Ident && Peek(1).kind == StTokKind::LParen) {
            stmt->kind = StStmt::Kind::Call;
            stmt->callee = t.text;
            Next();                 // 被调名
            Next();                 // '('
            ParseCallArgs(stmt->callArgs);
            Expect(StTokKind::RParen, "')'（调用实参列表末尾）");
            if (Peek().kind == StTokKind::Assign) {
                // DREF(p) := v —— 函数式解引用作赋值目标（语义 = p^ := v，
                // matiec -R 用户程序的常见写法）。其余调用名不允许：
                // "f(x) := v" 没有定义，收下就是猜。
                if (!IEquals(stmt->callee, "DREF") || stmt->callArgs.size() != 1 ||
                    !stmt->callArgs[0].formal.empty() || stmt->callArgs[0].isOutput)
                    Fail(Peek(), "只有 DREF(指针) 能作赋值目标（'" + stmt->callee +
                                 "(...) := ...' 不是合法语句；"
                                 "写 p^ := ... 也可以）");
                Next();   // ':='
                auto target = std::make_unique<StExpr>();
                target->kind = StExprKind::Call;
                target->pos = stmt->pos;
                target->callee = stmt->callee;
                target->args.push_back(std::move(stmt->callArgs[0].value));
                stmt->callArgs.clear();
                stmt->kind = StStmt::Kind::Assign;
                stmt->target = std::move(target);
                stmt->value = ParseExpr();
                Expect(StTokKind::Semi, "';'（赋值语句末尾）");
                return stmt;
            }
            Expect(StTokKind::Semi, "';'（调用语句末尾）");
            return stmt;
        }
    }

    Fail(t, t.kind == StTokKind::End ? "意外的文件结束（期望语句）"
                                     : "意外的符号 '" + t.text + "'（期望语句）");
}

StStmtPtr StParser::ParseIf() {
    auto stmt = std::make_unique<StStmt>();
    stmt->kind = StStmt::Kind::If;
    stmt->pos = {Peek().line, Peek().col};
    Next();  // IF

    StIfBranch br;
    br.cond = ParseExpr();
    ExpectKw("THEN", "IF");
    br.body = ParseStmtsUntil({"ELSIF", "ELSE", "END_IF"}, "IF");
    stmt->ifBranches.push_back(std::move(br));

    while (IsKw("ELSIF")) {
        Next();
        StIfBranch b;
        b.cond = ParseExpr();
        ExpectKw("THEN", "ELSIF");
        b.body = ParseStmtsUntil({"ELSIF", "ELSE", "END_IF"}, "IF");
        stmt->ifBranches.push_back(std::move(b));
    }
    if (IsKw("ELSE")) {
        Next();
        stmt->elseBody = ParseStmtsUntil({"END_IF"}, "IF");
    }
    ExpectKw("END_IF", "IF");
    if (Peek().kind == StTokKind::Semi) Next();  // 容忍 END_IF 后分号
    return stmt;
}

long long StParser::ParseSignedInt() {
    bool neg = false;
    if (Peek().kind == StTokKind::Minus) { Next(); neg = true; }
    else if (Peek().kind == StTokKind::Plus) { Next(); }
    const StToken& t = Peek();
    if (t.kind != StTokKind::IntLit)
        Fail(t, "期望整数字面量");
    Next();
    return neg ? -t.intVal : t.intVal;
}

// 数组/子范围边界的常量表达式求值：字面量、整型 VAR CONSTANT 引用、
// + - * / MOD 与一元负号。其余形态（变量、函数调用、位运算……）返回 false，
// 由调用方给出带"什么位置、允许什么"的完整报错。
bool StParser::EvalConstInt(const StExpr& e, long long* v) {
    switch (e.kind) {
    case StExprKind::Literal:
        if (e.literal.IsReal() || e.literal.IsStr()) return false;
        *v = e.literal.AsInt();
        return true;
    case StExprKind::Var:
        if (!e.suffix.empty() || e.name.find('#') != std::string::npos) return false;
        {   // 常量名不区分大小写（标识符全语言不区分大小写）
            const auto it = constInts_.find(ToLowerCopy(e.name));
            if (it == constInts_.end()) return false;
            *v = it->second;
            return true;
        }
    case StExprKind::Unary:
        if (e.uop != StUnaryOp::Neg) return false;   // NOT / & 不是常量算术
        { long long x = 0;
          if (!EvalConstInt(*e.a, &x)) return false;
          *v = -x;
          return true; }
    case StExprKind::Binary: {
        long long a = 0, b = 0;
        if (!EvalConstInt(*e.a, &a) || !EvalConstInt(*e.b, &b)) return false;
        switch (e.bop) {
        case StBinaryOp::Add: *v = a + b; return true;
        case StBinaryOp::Sub: *v = a - b; return true;
        case StBinaryOp::Mul: *v = a * b; return true;
        case StBinaryOp::Div:
            if (b == 0) Fail(e.pos, "常量表达式除数为 0");
            *v = a / b;
            return true;
        case StBinaryOp::Mod:
            if (b == 0) Fail(e.pos, "常量表达式 MOD 的除数为 0");
            *v = a % b;
            return true;
        // 移位参与常量折叠。移位量必须落在 0..63：负值没有 IEC 语义（SHL/SHR
        // 要求 N >= 0），≥64 超出任何位串类型的宽度——两者都报出来，而不是拿
        // 硬件掩码把 1 SHL 64 静默折成 1。
        case StBinaryOp::Shl:
            if (b < 0 || b > 63)
                Fail(e.pos, "常量表达式移位量必须在 0..63（收到 " +
                                std::to_string(b) + "）");
            *v = static_cast<long long>(
                static_cast<unsigned long long>(a) << b);
            return true;
        case StBinaryOp::Shr:
            if (b < 0 || b > 63)
                Fail(e.pos, "常量表达式移位量必须在 0..63（收到 " +
                                std::to_string(b) + "）");
            *v = static_cast<unsigned long long>(a) >> b;
            return true;
        default: return false;   // 比较/位运算/幂不是边界表达式
        }
    }
    default: return false;
    }
}

long long StParser::ParseConstIntBound(const char* what) {
    StExprPtr e = ParseExpr();
    long long v = 0;
    if (!EvalConstInt(*e, &v)) {
        std::string extra;
        if (e->kind == StExprKind::Var && e->suffix.empty() &&
            e->name.find('#') == std::string::npos &&
            constInts_.find(ToLowerCopy(e->name)) == constInts_.end())
            extra = "：'" + e->name + "' 不是本 POU 中此前声明的整型 VAR CONSTANT"
                      "（常量必须先声明后使用）";
        Fail(e->pos, std::string(what) + "必须是常量表达式（整数字面量，与此前声明的"
             "整型 VAR CONSTANT 经 + - * / MOD 组合）" + extra);
    }
    return v;
}

// 带符号标量字面量（整数/REAL/字符串）：声明初值与数组初始化列表用，保留 kind
// 以免 REAL 初值被截断、字符串初值被当成数值。
IrValue StParser::ParseScalarLiteral() {
    // TRUE/FALSE：标量声明初值（ParseScalarInit）已先行处理，这里补齐数组初始化
    // 元素与 VAR_CONFIG 初值两条路（matiec 的 boolean_literal 也算 constant）
    if (Peek().kind == StTokKind::Ident && (IsKw("TRUE") || IsKw("FALSE"))) {
        const StToken t = Next();
        return IrValue(IEquals(t.text, "TRUE") ? 1 : 0);
    }
    if (Peek().kind == StTokKind::StrLit || Peek().kind == StTokKind::WStrLit) {
        // 声明初值的字符串形态：窄/宽都由**声明的类型**判定，这里只取字符序列
        //（WSTRING 的码点语义在 codegen 侧按类型打 aux 宽标记）
        const StToken& t = Next();
        return IrValue::FromStr(t.text);
    }
    bool neg = false;
    if (Peek().kind == StTokKind::Minus) { Next(); neg = true; }
    else if (Peek().kind == StTokKind::Plus) { Next(); }
    const StToken& t = Peek();
    if (t.kind == StTokKind::RealLit) {
        Next();
        errno = 0;
        char* end = nullptr;
        const std::string txt = t.text;
        const double d = std::strtod(txt.c_str(), &end);
        if (end != txt.c_str() + txt.size() || errno == ERANGE) {
            Fail(t, "实数字面量无法表示（double 范围）：'" + txt + "'");
            return IrValue(0);
        }
        return IrValue::FromReal(neg ? -d : d);
    }
    if (t.kind != StTokKind::IntLit)
        Fail(t, "期望字面量（整数/实数/'字符串'）");
    Next();
    return IrValue(neg ? -t.intVal : t.intVal);
}

// 数组初始化列表的元素序列（[ 之后的正文）：标量字面量 | TRUE/FALSE | 类型限定
// 字面量 | 枚举值（限定/裸）| 嵌套列表 [ … ]（递归打平）| n(elem) 重复形式。
// 对齐 matiec 的接受面（array_initial_element 收 constant，含 boolean_literal 与
// enumerated_value）：平铺/嵌套/重复可混写，不做嵌套深度与维度的一致性校验
// （matiec 对 [[1,2]] 配一维数组同样放行），0 次重复合法（空贡献）。limit 用于在
// 展开重复形式前拦下超长初始化，防止巨额重复（如 2^40(0)）把内存打爆——matiec
// 在类型检查期也会拒绝超长初始化。enumTexts 与 out 逐下标对齐，重复形式两表同步
// 展开。
void StParser::ParseArrayInitElems(std::vector<IrValue>* out,
                                   std::vector<std::string>* enumTexts,
                                   long long limit) {
    if (Peek().kind == StTokKind::RBracket) return;   // 空列表
    for (;;) {
        ParseArrayInitElem(out, enumTexts, limit);
        if (static_cast<long long>(out->size()) > limit)
            Fail(Peek(), "数组初始化元素个数超过数组长度（声明维度共 " +
                             std::to_string(limit) + " 个元素）");
        if (Peek().kind == StTokKind::Comma) { Next(); continue; }
        break;
    }
}

void StParser::ParseArrayInitElem(std::vector<IrValue>* out,
                                  std::vector<std::string>* enumTexts,
                                  long long limit) {
    if (Peek().kind == StTokKind::LBracket) {         // 嵌套列表：按行主序打平
        Next();
        ParseArrayInitElems(out, enumTexts, limit);
        Expect(StTokKind::RBracket, "']'（嵌套初始化列表末尾）");
        return;
    }
    if (Peek().kind == StTokKind::Minus && Peek(1).kind == StTokKind::IntLit &&
        Peek(2).kind == StTokKind::LParen)
        Fail(Peek(), "数组重复初始化的次数必须是整数字面量（不能为负）");
    if (Peek().kind == StTokKind::IntLit && Peek(1).kind == StTokKind::LParen) {
        const StToken n = Peek();                     // n(elem)：重复展开
        Next();  // n
        Next();  // '('
        const size_t first = out->size();
        ParseArrayInitElem(out, enumTexts, limit);    // 括号内恰好一个元素（可为列表）
        Expect(StTokKind::RParen, "')'（重复形式末尾）");
        const size_t one = out->size() - first;
        if (n.intVal < 0)
            Fail(n, "数组初始化重复次数不能为负数");
        if (n.intVal == 0) {                          // 0 次：语法合法，空贡献
            out->resize(first);
            enumTexts->resize(first);
            return;
        }
        if (one == 0) return;                         // n(空列表)：无需展开
        // 除法判溢，避免 n.intVal * one 在 uint64_t 乘法回绕绕过 limit 导致 OOM
        if (first > limit ||
            static_cast<unsigned long long>(n.intVal) >
                static_cast<unsigned long long>(limit - first) /
                    static_cast<unsigned long long>(one))
            Fail(n, "数组初始化元素个数超过数组长度（重复 " + n.text + " 次超过声明维度）");
        out->reserve(first + static_cast<size_t>(n.intVal) * one);
        for (long long k = 1; k < n.intVal; ++k)
            for (size_t i = 0; i < one; ++i) {
                out->push_back((*out)[first + i]);
                enumTexts->push_back((*enumTexts)[first + i]);
            }
        return;
    }
    // 类型限定字面量（INT#16#FF / WORD#255 / REAL#1.5 / BOOL#TRUE）：matiec 的
    // array_initial_element 收 constant，类型限定形态也在其中
    if (Peek().kind == StTokKind::Ident && Peek(1).kind == StTokKind::Hash &&
        TypedLitPrefix(Peek().text) != TypedLitKind::None) {
        out->push_back(ParseTypedLitValue(Peek()));   // 内部自吞类型名与 '#'
        enumTexts->push_back(std::string());
        return;
    }
    // 枚举元素：限定（Color#RED）或裸值名（RED；跨枚举的二义性在代码生成期裁决）。
    // 解析期拿不到枚举表，先记原文、占位 0，代码生成期按元素类型解析折成整数。
    if (Peek().kind == StTokKind::Ident && Peek(1).kind == StTokKind::Hash) {
        const StToken tn = Next();
        Next();  // '#'
        out->push_back(IrValue(0));
        enumTexts->push_back(tn.text + "#" + ExpectIdent("枚举值名"));
        return;
    }
    if (Peek().kind == StTokKind::Ident && !IsKw("TRUE") && !IsKw("FALSE")) {
        const StToken t = Next();
        out->push_back(IrValue(0));
        enumTexts->push_back(t.text);
        return;
    }
    out->push_back(ParseScalarLiteral());
    enumTexts->push_back(std::string());
}

void StParser::ParseCaseEntry(StCaseBranch& cb) {
    const StToken& t = Peek();
    if (t.kind == StTokKind::Ident) {
        if (Peek(1).kind == StTokKind::Hash) {
            // 限定枚举标签 Type#Value
            const StToken tn = Next();
            Next();  // '#'
            const std::string val = ExpectIdent("枚举值名");
            StCaseLabel lb;
            lb.kind = StCaseLabel::Kind::EnumScoped;
            lb.text = tn.text + "#" + val;
            cb.labels.push_back(std::move(lb));
        } else {
            // 裸枚举值名（合法性在代码生成期按选择器类型裁决）
            Next();
            StCaseLabel lb;
            lb.kind = StCaseLabel::Kind::EnumBare;
            lb.text = t.text;
            cb.labels.push_back(std::move(lb));
        }
        return;
    }
    const long long lo = ParseSignedInt();
    if (Peek().kind == StTokKind::Dot && Peek(1).kind == StTokKind::Dot) {
        Next();
        Next();
        const long long hi = ParseSignedInt();
        if (hi < lo)
            Fail(t, "CASE 子范围上界小于下界（" + std::to_string(lo) + ".." +
                         std::to_string(hi) + "）");
        cb.ranges.push_back({lo, hi});
    } else {
        StCaseLabel lb;
        lb.kind = StCaseLabel::Kind::Int;
        lb.value = lo;
        cb.labels.push_back(std::move(lb));
    }
}

bool StParser::AtCaseLabelStart() const {
    // 语句起始位置：合法 ST 语句不可能以整数字面量或 "Type#..." 开头，
    // 本子集也无 goto 标签，故命中下列任一形态必为下一分支的标签。
    const StToken& t = Peek();
    if (t.kind == StTokKind::IntLit) return true;
    if (t.kind == StTokKind::Minus && Peek(1).kind == StTokKind::IntLit)
        return true;  // 负数标签
    if (t.kind == StTokKind::Ident) {
        const StTokKind k1 = Peek(1).kind;
        if (k1 == StTokKind::Colon) return true;  // 裸枚举值标签
        if (k1 == StTokKind::Hash) return true;   // 限定枚举标签
    }
    return false;
}

StStmtPtr StParser::ParseCase() {
    auto stmt = std::make_unique<StStmt>();
    stmt->kind = StStmt::Kind::Case;
    stmt->pos = {Peek().line, Peek().col};
    Next();  // CASE

    stmt->selector = ParseExpr();
    ExpectKw("OF", "CASE");

    while (!IsKw("END_CASE")) {
        if (Peek().kind == StTokKind::End)
            Fail(Peek(), "CASE 缺少 END_CASE");
        if (IsKw("ELSE")) {
            Next();
            stmt->elseBody = ParseStmtsUntil({"END_CASE"}, "CASE");
            break;
        }
        StCaseBranch cb;
        cb.pos = {Peek().line, Peek().col};
        ParseCaseEntry(cb);
        while (Peek().kind == StTokKind::Comma) {
            Next();
            ParseCaseEntry(cb);
        }
        Expect(StTokKind::Colon, "':'（CASE 分支标签后）");
        cb.body = ParseStmtsUntil({"END_CASE", "ELSE"}, "CASE", /*stopAtIntLit=*/true);
        stmt->caseBranches.push_back(std::move(cb));
    }
    ExpectKw("END_CASE", "CASE");
    if (Peek().kind == StTokKind::Semi) Next();  // 容忍 END_CASE 后分号
    return stmt;
}

StStmtPtr StParser::ParseFor() {
    auto stmt = std::make_unique<StStmt>();
    stmt->kind = StStmt::Kind::For;
    stmt->pos = {Peek().line, Peek().col};
    Next();  // FOR

    const StToken& v = Peek();
    stmt->loopVar = ExpectIdent("FOR 循环变量");
    stmt->loopVarPos = {v.line, v.col};
    Expect(StTokKind::Assign, "':='（FOR 循环变量初始化）");
    stmt->from = ParseExpr();
    ExpectKw("TO", "FOR");
    stmt->to = ParseExpr();
    if (IsKw("BY")) {
        Next();
        stmt->by = ParseExpr();
    }
    ExpectKw("DO", "FOR");
    stmt->body = ParseStmtsUntil({"END_FOR"}, "FOR");
    ExpectKw("END_FOR", "FOR");
    if (Peek().kind == StTokKind::Semi) Next();  // 容忍 END_FOR 后分号
    return stmt;
}

StStmtPtr StParser::ParseWhile() {
    auto stmt = std::make_unique<StStmt>();
    stmt->kind = StStmt::Kind::While;
    stmt->pos = {Peek().line, Peek().col};
    Next();  // WHILE

    stmt->cond = ParseExpr();
    ExpectKw("DO", "WHILE");
    stmt->body = ParseStmtsUntil({"END_WHILE"}, "WHILE");
    ExpectKw("END_WHILE", "WHILE");
    if (Peek().kind == StTokKind::Semi) Next();  // 容忍 END_WHILE 后分号
    return stmt;
}

StStmtPtr StParser::ParseRepeat() {
    auto stmt = std::make_unique<StStmt>();
    stmt->kind = StStmt::Kind::Repeat;
    stmt->pos = {Peek().line, Peek().col};
    Next();  // REPEAT

    stmt->body = ParseStmtsUntil({"UNTIL"}, "REPEAT");
    ExpectKw("UNTIL", "REPEAT");
    stmt->cond = ParseExpr();
    ExpectKw("END_REPEAT", "REPEAT");
    if (Peek().kind == StTokKind::Semi) Next();  // 容忍 END_REPEAT 后分号
    return stmt;
}

// ---- 表达式 ----

StExprPtr StParser::MakeBin(StBinaryOp op, StExprPtr l, StExprPtr r, const StToken& opTok) {
    auto e = std::make_unique<StExpr>();
    e->kind = StExprKind::Binary;
    e->pos = {opTok.line, opTok.col};
    e->bop = op;
    e->a = std::move(l);
    e->b = std::move(r);
    return e;
}

StExprPtr StParser::ParseExpr() { return ParseOr(); }

StExprPtr StParser::ParseOr() {
    auto lhs = ParseXor();
    while (IsKw("OR")) {
        const StToken opTok = Next();
        lhs = MakeBin(StBinaryOp::Or, std::move(lhs), ParseXor(), opTok);
    }
    return lhs;
}

StExprPtr StParser::ParseXor() {
    auto lhs = ParseAnd();
    while (IsKw("XOR")) {
        const StToken opTok = Next();
        lhs = MakeBin(StBinaryOp::Xor, std::move(lhs), ParseAnd(), opTok);
    }
    return lhs;
}

StExprPtr StParser::ParseAnd() {
    auto lhs = ParseEq();
    // '&' 是 IEC 61131-3 表 11 里 AND 的别名（matiec 词法直接给 AND2 token，
    // 见 iec_flex.ll:1785 与 iec_bison.yy 的 and_expression）。同一 token 出现在
    // 操作数之前才是取地址前缀（ParseUnary），靠位置区分。
    while (IsKw("AND") || Peek().kind == StTokKind::AddrOf) {
        const StToken opTok = Next();
        lhs = MakeBin(StBinaryOp::And, std::move(lhs), ParseEq(), opTok);
    }
    return lhs;
}

// 相等层（matiec 的 comparison，iec_bison.yy:7581）：= 与 <> 比关系运算**松**，
// 所以 a = b < c 是 a = (b < c)，不是 (a = b) < c
StExprPtr StParser::ParseEq() {
    auto lhs = ParseRel();
    while (true) {
        StBinaryOp op;
        switch (Peek().kind) {
            case StTokKind::Eq: op = StBinaryOp::Eq; break;
            case StTokKind::Ne: op = StBinaryOp::Ne; break;
            default: return lhs;
        }
        const StToken opTok = Next();
        lhs = MakeBin(op, std::move(lhs), ParseRel(), opTok);
    }
}

// 关系层（matiec 的 equ_expression，iec_bison.yy:7603）：< > <= >=
StExprPtr StParser::ParseRel() {
    auto lhs = ParseShift();
    while (true) {
        StBinaryOp op;
        switch (Peek().kind) {
            case StTokKind::Lt: op = StBinaryOp::Lt; break;
            case StTokKind::Gt: op = StBinaryOp::Gt; break;
            case StTokKind::Le: op = StBinaryOp::Le; break;
            case StTokKind::Ge: op = StBinaryOp::Ge; break;
            default: return lhs;
        }
        const StToken opTok = Next();
        lhs = MakeBin(op, std::move(lhs), ParseShift(), opTok);
    }
}

// 移位层（matiec 的 shift_expression，iec_bison.yy:7640）：<< >> 左结合，
// 绑定比加减紧、比关系松。IEC 61131-3 第 3 版把它作为 SHL()/SHR() 的运算符写法，
// 语义与那两个标准函数完全一致（故 codegen 走同一条 Op）。
StExprPtr StParser::ParseShift() {
    auto lhs = ParseAdd();
    while (true) {
        StBinaryOp op;
        switch (Peek().kind) {
            case StTokKind::Shl: op = StBinaryOp::Shl; break;
            case StTokKind::Shr: op = StBinaryOp::Shr; break;
            default: return lhs;
        }
        const StToken opTok = Next();
        lhs = MakeBin(op, std::move(lhs), ParseAdd(), opTok);
    }
}

StExprPtr StParser::ParseAdd() {
    auto lhs = ParseMul();
    while (true) {
        StBinaryOp op;
        switch (Peek().kind) {
            case StTokKind::Plus: op = StBinaryOp::Add; break;
            case StTokKind::Minus: op = StBinaryOp::Sub; break;
            default: return lhs;
        }
        const StToken opTok = Next();
        lhs = MakeBin(op, std::move(lhs), ParseMul(), opTok);
    }
}

StExprPtr StParser::ParseMul() {
    auto lhs = ParsePower();
    while (true) {
        StBinaryOp op;
        if (Peek().kind == StTokKind::Star) op = StBinaryOp::Mul;
        else if (Peek().kind == StTokKind::Slash) op = StBinaryOp::Div;
        else if (IsKw("MOD")) op = StBinaryOp::Mod;
        else return lhs;
        const StToken opTok = Next();
        lhs = MakeBin(op, std::move(lhs), ParsePower(), opTok);
    }
}

// 幂层（matiec 的 power_expression，iec_bison.yy:7705）：'**' 左结合
// （2 ** 3 ** 2 = (2**3)**2 = 64），两侧操作数都是一元表达式。
// 一元比 '**' 更紧：-x ** 2 = (-x)**2（matiec 里 -x 就是一个 unary_expression，
// 见 iec_bison.yy:7720）
StExprPtr StParser::ParsePower() {
    auto lhs = ParseUnary();
    while (Peek().kind == StTokKind::Pow) {
        const StToken opTok = Next();
        lhs = MakeBin(StBinaryOp::Pow, std::move(lhs), ParseUnary(), opTok);
    }
    return lhs;
}

StExprPtr StParser::ParseUnary() {
    const StToken& t = Peek();
    if (t.kind == StTokKind::Minus || t.kind == StTokKind::Plus) {
        const bool neg = t.kind == StTokKind::Minus;
        Next();
        auto operand = ParseUnary();
        if (!neg) return operand;  // 一元 +
        auto e = std::make_unique<StExpr>();
        e->kind = StExprKind::Unary;
        e->pos = {t.line, t.col};
        e->uop = StUnaryOp::Neg;
        e->a = std::move(operand);
        return e;
    }
    if (IsKw("NOT")) {
        Next();
        auto e = std::make_unique<StExpr>();
        e->kind = StExprKind::Unary;
        e->pos = {t.line, t.col};
        e->uop = StUnaryOp::Not;
        e->a = ParseUnary();
        return e;
    }
    if (Peek().kind == StTokKind::AddrOf) {   // &x → ADR(x)
        const StToken& t = Next();
        auto e = std::make_unique<StExpr>();
        e->kind = StExprKind::Unary;
        e->pos = {t.line, t.col};
        e->uop = StUnaryOp::AddrOf;
        e->a = ParseUnary();
        return e;
    }
    // 一元比 '**' 紧，'**' 链自身在 ParsePower 里（左结合）
    return ParseAtom();
}

// 标识符基名 + 后缀链（.成员 / [下标]）；同时处理：
//   - 内建函数调用 Name(args...)（ABS/MIN/MAX/LIMIT/SQRT，POU 调用不支持）
//   - 枚举值限定 类型名#值（词法：Ident Hash Ident）
StExprPtr StParser::ParseVarWithSuffix(const StToken& nameTok, bool stopAtCall) {
    auto e = std::make_unique<StExpr>();
    e->kind = StExprKind::Var;
    e->pos = {nameTok.line, nameTok.col};
    e->name = nameTok.text;
    Next();  // 消费基名（调用方只 Peek 不消费）
    for (;;) {
        if (Peek().kind == StTokKind::Dot) {
            // ". 方法名 (" 是方法调用的尾巴，不属于接收者路径（见 ParseMethodReceiver）
            if (stopAtCall && Peek(1).kind == StTokKind::Ident &&
                Peek(2).kind == StTokKind::LParen)
                break;
            Next();
            const StToken& m = Peek();
            StSuffix s;
            s.pos = {m.line, m.col};
            // 成员名必须是标识符；数字则按 IEC 位访问 w.3 处理
            if (m.kind == StTokKind::IntLit) {
                Next();
                s.kind = StSuffix::Kind::Bit;
                s.bit = m.intVal;
            } else {
                s.kind = StSuffix::Kind::Member;
                s.member = ExpectIdent("成员名");
            }
            e->suffix.push_back(std::move(s));
            continue;
        }
        if (Peek().kind == StTokKind::LBracket) {
            const StToken& b = Next();
            // 多维下标 a[i, j]：每维一个 Index 后缀（ResolveAccess 每段消费
            // 一维，与 EmitInits 的 a[1][2] 槽名一致），对齐 matiec 的下标列表
            for (;;) {
                StSuffix s;
                s.kind = StSuffix::Kind::Index;
                s.pos = {b.line, b.col};
                s.index = ParseExpr();
                e->suffix.push_back(std::move(s));
                if (Peek().kind == StTokKind::Comma) { Next(); continue; }
                break;
            }
            Expect(StTokKind::RBracket, "']'（数组下标）");
            continue;
        }
        if (Peek().kind == StTokKind::Deref) {
            const StToken& d = Peek();
            Next();
            StSuffix s;
            s.kind = StSuffix::Kind::Deref;
            s.pos = {d.line, d.col};
            e->suffix.push_back(std::move(s));
            continue;
        }
        break;
    }
    return e;
}

// 命名实参对位。标准函数/转换函数：按形参表把实参重排成声明顺序，然后丢掉
// 形参名（后面的 desugar/类型检查/codegen 全按位置处理，只有这一处认名字）。
// 用户 FUNCTION 不在表里：形参名留给 codegen 按被调签名对位。
void StParser::ResolveNamedBuiltinArgs(StExpr& call, const StToken& nameTok) {
    std::vector<std::string> formals;
    if (!StBuiltinCallFormals(call.callee, call.args.size(), &formals)) {
        // 运算符函数（ADD/SUB/MOD/AND…）会在这里被折成运算符，折叠是按**书写
        // 顺序**做的；形参表漏登记它们就等于按错位求值，宁可当场报出来。
        if (StIsOpFuncName(call.callee))
            Fail(nameTok, "内部错误：运算符函数 '" + call.callee +
                              "' 的形参名未登记（请补 StParser.cpp 的 "
                              "StBuiltinCallFormals）");
        return;
    }
    if (formals.size() != call.args.size())
        Fail(nameTok, call.callee + " 的实参个数不对：形参是 " +
                          std::to_string(formals.size()) + " 个，收到 " +
                          std::to_string(call.args.size()) + " 个");
    std::vector<StExprPtr> ordered(call.args.size());
    std::vector<bool> used(call.args.size(), false);
    std::string avail;
    for (const std::string& f : formals) avail += (avail.empty() ? "" : ", ") + f;
    for (size_t i = 0; i < call.args.size(); ++i) {
        size_t idx = formals.size();
        for (size_t j = 0; j < formals.size(); ++j)
            if (IEquals(call.argNames[i], formals[j].c_str())) { idx = j; break; }
        if (idx == formals.size())
            Fail(nameTok, call.callee + " 没有形参 '" + call.argNames[i] +
                              "'（可用：" + avail + "）");
        if (used[idx])
            Fail(nameTok, "形参 '" + call.argNames[i] + "' 给了不止一次");
        used[idx] = true;
        ordered[idx] = std::move(call.args[i]);
    }
    call.args = std::move(ordered);
    call.argNames.assign(call.args.size(), std::string());
    call.named = false;
}

StExprPtr StParser::DesugarOpFuncCall(StExpr& call, const StToken& nameTok) {
    // 这些名字的语义与对应运算符完全一致；折成运算符表达式后，类型规则、常量
    // 折叠与 IR 生成都直接复用现成的，不必再各写一份（表见文件头 kOpFuncs）。
    for (const OpFuncEnt& ent : kOpFuncs) {
        if (!IEquals(call.callee, ent.name)) continue;
        // 可扩展的那些（ADD/MUL/AND/…）是 "IN 1 .."，1 个实参起、多个按左结合
        // 折叠；SUB/DIV/MOD、比较与时间算术都是固定的 2 目（IN1/IN2）
        const bool bad = ent.nary ? call.args.empty() : call.args.size() != 2;
        if (bad)
            Fail(nameTok, std::string(ent.name) + (ent.nary ? " 至少需要 1 个实参"
                                                            : " 需要 2 个实参"));
        StExprPtr acc = std::move(call.args[0]);
        for (size_t i = 1; i < call.args.size(); ++i)   // 多实参按左结合折叠
            acc = MakeBin(ent.op, std::move(acc), std::move(call.args[i]), nameTok);
        return acc;
    }
    // MOVE(IN)：恒等（IEC 用它做显式拷贝）
    if (IEquals(call.callee, "MOVE")) {
        if (call.args.size() != 1)
            Fail(nameTok, "MOVE 需要 1 个实参");
        return std::move(call.args[0]);
    }
    // CONCAT_DATE_TOD(D, T)：DATE + TOD → DT（CONCAT_DAT_TOD 是同义别名）。本引擎的
    // 量纲是 DATE=天、TOD=当日毫秒、DT=epoch 毫秒，所以等价于 D * 86400000 + T
    if (IEquals(call.callee, "CONCAT_DATE_TOD") ||
        IEquals(call.callee, "CONCAT_DAT_TOD")) {
        if (call.args.size() != 2)
            Fail(nameTok, call.callee + " 需要 2 个实参（DATE, TOD）");
        auto msPerDay = std::make_unique<StExpr>();
        msPerDay->kind = StExprKind::Literal;
        msPerDay->pos = {nameTok.line, nameTok.col};
        msPerDay->literal = IrValue(86400000LL);
        StExprPtr days = MakeBin(StBinaryOp::Mul, std::move(call.args[0]),
                                 std::move(msPerDay), nameTok);
        return MakeBin(StBinaryOp::Add, std::move(days), std::move(call.args[1]),
                       nameTok);
    }
    return nullptr;
}

// 类型限定字面量：<基本类型名>#<字面量>。matiec 侧产生式见 iec_bison.yy:1979（整型）、
// :2027（实型）、:2060（位串）；BOOL#TRUE/FALSE/0/1 在该编译器里由词法器直接折叠成
// TRUE/FALSE（iec_flex.ll，注释见 iec_bison.yy:2132-2157）。这里只认类型名与 '#'，
// 字面量体复用现有 token：值域不变（整数占 int64 槽），只有 REAL#/LREAL# 决定浮点槽。
IrValue StParser::ParseTypedLitValue(const StToken& typeTok, bool* bitString) {
    const TypedLitKind kind = TypedLitPrefix(typeTok.text);
    Next();  // 类型名
    Next();  // '#'
    // 符号：整型/实型的限定字面量允许（matiec signed_integer / signed_real），
    // 位串限定只收无符号整数字面量（iec_bison.yy:2060-2066），BOOL 也不带符号
    bool neg = false;
    if (kind == TypedLitKind::Int || kind == TypedLitKind::Real) {
        if (Peek().kind == StTokKind::Minus) { neg = true; Next(); }
        else if (Peek().kind == StTokKind::Plus) Next();
    }
    const StToken v = Peek();
    if (kind == TypedLitKind::Real) {
        double d = 0.0;
        if (v.kind == StTokKind::RealLit) {
            Next();
            errno = 0;
            char* end = nullptr;
            d = std::strtod(v.text.c_str(), &end);
            if (end != v.text.c_str() + v.text.size() || errno == ERANGE)
                Fail(v, "实数字面量无法表示（double 范围）：'" + v.text + "'");
        } else if (v.kind == StTokKind::IntLit && !IsBasedLitText(v.text)) {
            Next();
            d = static_cast<double>(v.intVal);   // REAL#5：比 matiec 宽（它只收 REAL#5.0）
        } else {
            Fail(v, typeTok.text + "# 后面需要实数字面量（如 " + typeTok.text + "#1.5）");
        }
        return IrValue::FromReal(neg ? -d : d);
    }
    if (kind == TypedLitKind::Bool) {
        if (v.kind == StTokKind::Ident &&
            (IEquals(v.text, "TRUE") || IEquals(v.text, "FALSE"))) {
            Next();
            return IrValue(IEquals(v.text, "TRUE") ? 1 : 0);
        }
        if (v.kind == StTokKind::IntLit && !IsBasedLitText(v.text) &&
            (v.intVal == 0 || v.intVal == 1)) {
            Next();
            return IrValue(v.intVal);
        }
        Fail(v, "BOOL# 只接受 TRUE / FALSE / 0 / 1");
    }
    if (v.kind != StTokKind::IntLit)
        Fail(v, typeTok.text + "# 后面需要整数字面量（如 " + typeTok.text + "#16#FF）");
    Next();
    if (bitString) *bitString = kind == TypedLitKind::BitStr || IsBasedLitText(v.text);
    return IrValue(neg ? -v.intVal : v.intVal);
}

// 子范围类型 name : INT (0..100)。matiec 的 subrange_specification 只允许
// integer_type_name 与 enumerated_type_name（iec_bison.yy:2827-2836），落地到声明处
// 就是 subrange_spec_init（:4539）。与 TYPE 别名路径同一套规则：只接受语法、不做
// 范围检查（matiec 的 C 后端同样跳过：generate_c.cc:338）。
// 子范围约束 type(lo..hi)。bounds 非空时带回；结构体成员一侧传空并显式拒绝，
// 因为"收下范围却无人校验"等于给源码一个假的约束感（本项目的既定口径：
// 不做 [半成品]，未落实的语法要么生效、要么点名报错）。
bool StParser::ParseSubrangeSuffix(const std::string& type, bool isPtr, bool hasDims,
                                   bool acceptOnly, long long* lo, long long* hi) {
    if (Peek().kind != StTokKind::LParen) return false;
    const StBasicType sb = StClassifyBasic(type);
    if (isPtr || hasDims || (sb != StBasicType::Unknown && !StIsIntegerBasic(sb)))
        Fail(Peek(), "子范围只能约束整型或枚举/别名类型，'" + type +
                         "' 不行（matiec 的 subrange_specification 只认"
                         " integer_type_name 与 enumerated_type_name）");
    if (acceptOnly)
        Fail(Peek(), "结构体成员上的子范围约束尚未支持（范围只在变量声明处生效），"
                     "请把范围作为成员的独立类型声明，或去掉 (lo..hi)");
    const StToken& lbTok = Next();  // '('
    const long long a = ParseConstIntBound("子范围下界");
    Expect(StTokKind::Dot, "'..'（子范围上下界之间）");
    Expect(StTokKind::Dot, "'..'（子范围上下界之间）");
    const long long b = ParseConstIntBound("子范围上界");
    Expect(StTokKind::RParen, "')'（子范围）");
    if (b < a)
        Fail(lbTok, "子范围上界小于下界（" + std::to_string(a) + ".." +
                        std::to_string(b) + "）");
    if (sb != StBasicType::Unknown) {
        // 与 CheckConstInRange 同一判据：范围必须落在声明宽度内，否则
        // "x : SINT(200..300)" 这种永远赋不进值的类型也会被安静接受
        if (const StBasicTypeInfo* info = StFindBasic(sb)) {
            const long long wlo = info->isUnsigned ? 0 : -(1LL << (info->bits - 1));
            const long long whi = info->isUnsigned
                ? (info->bits >= 64 ? 0x7FFFFFFFFFFFFFFFLL : (1LL << info->bits) - 1)
                : (info->bits >= 64 ? 0x7FFFFFFFFFFFFFFFLL : (1LL << (info->bits - 1)) - 1);
            if (a < wlo || b > whi)
                Fail(lbTok, "子范围 " + std::to_string(a) + ".." + std::to_string(b) +
                                " 超出 " + info->name + " 可表示范围 " +
                                std::to_string(wlo) + ".." + std::to_string(whi));
        }
    }
    if (lo != nullptr) *lo = a;
    if (hi != nullptr) *hi = b;
    return true;
}

// 表达式位调用（FUNCTION / 内建 / 方法）的实参表：命名实参按形参名写在实参前面
//（"IN := x"），位置与命名不能混用。光标停在 ')' 上，由调用方消费。
void StParser::ParseExprArgs(StExpr& e) {
    if (Peek().kind == StTokKind::RParen) return;
    for (;;) {
        std::string formal;
        if (Peek().kind == StTokKind::Ident &&
            Peek(1).kind == StTokKind::Assign) {
            formal = Next().text;   // 形参名
            Next();                 // ':='
        }
        // 第 1 个实参先定下"命名还是位置"，后面的必须同一形态
        //（matiec：命名与位置混用报 ')' missing / Invalid parameter）
        if (e.args.empty()) {
            e.named = !formal.empty();
        } else if (e.named != !formal.empty()) {
            Fail(Peek(), e.named
                             ? "命名实参与位置实参不能混用（要么全部写形参名 := 值）"
                             : "位置实参与命名实参不能混用（要么全部省掉形参名）");
        }
        e.args.push_back(ParseExpr());
        e.argNames.push_back(formal);
        if (Peek().kind != StTokKind::Comma) break;
        Next();
    }
}

StExprPtr StParser::ParseAtom() {
    const StToken& t = Peek();

    if (t.kind == StTokKind::IntLit) {
        Next();
        auto e = std::make_unique<StExpr>();
        e->kind = StExprKind::Literal;
        e->pos = {t.line, t.col};
        e->literal = IrValue(t.intVal);
        e->bitString = IsBasedLitText(t.text);   // 带基数前缀的位串字面量
        e->litText = t.text;                     // 原文（区分日期时间字面量，见 ComparisonCands）
        return e;
    }

    if (t.kind == StTokKind::StrLit) {
        Next();
        auto e = std::make_unique<StExpr>();
        e->kind = StExprKind::Literal;
        e->pos = {t.line, t.col};
        e->literal = IrValue::FromStr(t.text);
        return e;
    }

    if (t.kind == StTokKind::WStrLit) {
        Next();
        auto e = std::make_unique<StExpr>();
        e->kind = StExprKind::Literal;
        e->pos = {t.line, t.col};
        e->literal = IrValue::FromStr(t.text);
        e->isWideLit = true;   // "…" 是 WSTRING/WCHAR：容量与 LEN 等按码点计
        return e;
    }

    if (t.kind == StTokKind::RealLit) {
        Next();
        auto e = std::make_unique<StExpr>();
        e->kind = StExprKind::Literal;
        e->pos = {t.line, t.col};
        errno = 0;
        char* end = nullptr;
        const std::string txt = t.text;
        const double d = std::strtod(txt.c_str(), &end);
        if (end != txt.c_str() + txt.size() || errno == ERANGE) {
            Fail(t, "实数字面量无法表示（double 范围）：'" + txt + "'");
            return e;
        }
        e->literal = IrValue::FromReal(d);
        return e;
    }

    if (t.kind == StTokKind::Direct) {
        // %I/%Q/%M 直接变量出现在表达式里：按变量引用处理。声明处写了
        // "a AT %MW8000" 时，codegen 把 %MW8000 归一到 a 的存储槽（matiec 的
        // 口径：地址只是同一单元的另一个句柄）。
        // 注意不能再 Next()：ParseVarWithSuffix 自己消费基名，多吞一个 token
        // 会把后面的 ';' 当成变量名吃掉（"x := %QX0.3;" 报"期望 ';'"）。
        return ParseVarWithSuffix(t);
    }

    if (t.kind == StTokKind::Ident) {
        if (IsKw("NULL")) {   // 空指针：约定为 0（见 IrInterpreter 的槽编号 + 1）
            Next();
            auto e = std::make_unique<StExpr>();
            e->kind = StExprKind::Literal;
            e->pos = {t.line, t.col};
            e->literal = IrValue(0);
            return e;
        }
        if (IsKw("TRUE") || IsKw("FALSE")) {
            Next();
            auto e = std::make_unique<StExpr>();
            e->kind = StExprKind::Literal;
            e->pos = {t.line, t.col};
            e->literal = IEquals(t.text, "TRUE") ? 1 : 0;
            e->isBoolLit = true;   // 留住 BOOL 身份（TO_STRING(TRUE) 必须是 'TRUE'）
            return e;
        }
        if (Peek(1).kind == StTokKind::LParen) {
            // 函数调用：内建（ABS/MIN/MAX/LIMIT/SQRT/SHL…）与 POU FUNCTION。
            // 实参可命名：f(IN := x, N := 1)，形参名与位置不能混用（matiec 同）。
            Next();
            Next();  // (
            auto e = std::make_unique<StExpr>();
            e->kind = StExprKind::Call;
            e->pos = {t.line, t.col};
            e->callee = t.text;
            ParseExprArgs(*e);
            Expect(StTokKind::RParen, "')'（函数实参列表）");
            if (e->named) ResolveNamedBuiltinArgs(*e, t);
            if (StExprPtr folded = DesugarOpFuncCall(*e, t)) return folded;
            return e;
        }
        // 方法调用表达式（OOP）：x := inst.M(a); / THIS.M(); / SUPER.M();
        // 排在裸函数调用之后、"裸标识符 + 赋值"报错之前 —— 形状是
        // "<接收者> . 方法名 ("，与"成员链变量"的区别只在末尾那个 '('。
        if (AtMethodCallShape()) {
            auto e = std::make_unique<StExpr>();
            e->kind = StExprKind::MethodCall;
            e->pos = {t.line, t.col};
            e->a = ParseMethodReceiver();
            Next();                                  // '.'
            e->callee = ExpectIdent("方法名");
            Next();                                  // '('
            ParseExprArgs(*e);
            Expect(StTokKind::RParen, "')'（方法实参列表）");
            return e;
        }
        if (Peek(1).kind == StTokKind::Hash) {
            if (TypedLitKind tk = TypedLitPrefix(t.text); tk != TypedLitKind::None) {
                bool bitStr = false;
                auto e = std::make_unique<StExpr>();
                e->kind = StExprKind::Literal;
                e->pos = {t.line, t.col};
                e->literal = ParseTypedLitValue(t, &bitStr);
                e->bitString = bitStr;
                e->isBoolLit = tk == TypedLitKind::Bool;   // TO_STRING(BOOL#1) 要给 'TRUE'
                return e;
            }
            // 枚举值限定：类型名#值 → Var，名字记为 "类型#值"，codegen 查表
            Next();  // 类型名
            Next();  // '#'
            const StToken& v = Peek();
            auto e = std::make_unique<StExpr>();
            e->kind = StExprKind::Var;
            e->pos = {t.line, t.col};
            e->name = t.text + "#" + ExpectIdent("枚举值名");
            return e;
        }
        if (Peek(1).kind == StTokKind::Assign) {
            // 裸标识符出现在表达式首且后随 ':='：形如 "x := y := z"，报错更友好
            Fail(t, "意外的 ':='（赋值只能作为语句）");
        }
        return ParseVarWithSuffix(t);
    }

    if (t.kind == StTokKind::LParen) {
        Next();
        auto e = ParseExpr();
        Expect(StTokKind::RParen, "')'");
        return e;
    }

    Fail(t, t.kind == StTokKind::End ? "意外的文件结束（期望表达式）"
                                     : "意外的符号 '" + t.text + "'（期望表达式）");
}

// ---- CONFIGURATION / RESOURCE ----
// 文法与顺序口径见 StParser.hpp 的 ParseConfiguration 注释；实例样例见 matiec 的
// webserver/st_files/blank_program.st。

namespace {

[[noreturn]] void FailAt(int line, int col, const std::string& msg) {
    throw StDiag{line, col, msg};
}

bool HasPrefixNoCase(const std::string& s, const char* pre) {
    size_t i = 0;
    for (; pre[i] != '\0'; ++i) {
        if (i >= s.size() ||
            std::tolower(static_cast<unsigned char>(s[i])) !=
                std::tolower(static_cast<unsigned char>(pre[i])))
            return false;
    }
    return true;
}

} // namespace

void StParser::ParseConfiguration(StConfiguration& out) {
    StConfiguration cfg;
    bool seen = false;
    for (;;) {
        if (Peek().kind == StTokKind::End) break;
        if (!IsKw("CONFIGURATION"))
            Fail(Peek(), std::string("配置源码只允许 CONFIGURATION 块，这里看到 '") +
                             Peek().text + "'");
        // 多个 CONFIGURATION 直接拒：matiec 的 C 后端同样只允许一个
        // （generate_c.cc:2713 "A previous CONFIGURATION has already been declared"），
        // 而多配置之间的调度与存储隔离本版本没有，收下就是假装支持。
        if (seen)
            Fail(Peek(), "只支持一个 CONFIGURATION（多配置的调度与存储隔离未实现）");
        Next();
        cfg.name = ExpectIdent("CONFIGURATION 名");
        seen = true;

        // 配置级与资源级共用这一条循环。每轮重新取引用：push_back 之后上一轮的
        // 引用可能已失效，拿着它继续写就是踩空。
        for (;;) {
            const StToken& t = Peek();
            if (t.kind == StTokKind::End)
                Fail(t, "CONFIGURATION 缺少 END_CONFIGURATION");
            if (IsKw("END_CONFIGURATION")) break;
            if (IsKw("RESOURCE")) {
                Next();
                StConfigResource r;
                r.line = t.line;
                r.col = t.col;
                r.name = ExpectIdent("资源名");
                if (!IsKw("ON")) Fail(Peek(), "RESOURCE 名后要有 ON <资源类型名>");
                Next();
                // 资源类型名按 matiec 口径接受任意标识符（iec_bison.yy:5958-5970：
                // "valid resource type names are implementation defined"）。本运行时
                // 只有一个执行体，所以类型名只作记录、不参与调度。
                r.type = ExpectIdent("资源类型名");
                cfg.resources.push_back(std::move(r));
                StConfigResource& cur = cfg.resources.back();
                ParseConfigScope("RESOURCE", "END_RESOURCE", cur.globals, cur.tasks,
                                 cur.instances, cur.accesses, cur.varConfigs);
                if (!IsKw("END_RESOURCE")) Fail(Peek(), "RESOURCE 缺少 END_RESOURCE");
                Next();
                continue;
            }
            ParseConfigScope("CONFIGURATION", "END_CONFIGURATION", cfg.globals, cfg.tasks,
                             cfg.instances, cfg.accesses, cfg.varConfigs);
            if (IsKw("RESOURCE")) continue;   // 作用域解析遇到 RESOURCE 就交回来，这里接住
            if (!IsKw("END_CONFIGURATION"))
                Fail(Peek(), std::string("CONFIGURATION 里不认识的声明 '") +
                                 Peek().text +
                                 "'（可用 VAR_GLOBAL / TASK / PROGRAM / RESOURCE）");
            break;
        }
        Next();   // END_CONFIGURATION
    }
    if (!seen) Fail(Peek(), "配置源码里没有 CONFIGURATION 块");

    // ---- 交叉校验（名字唯一性与 WITH 指向）----
    // 实例名在整个配置里唯一：变量住在一张平坦表里，两个资源里同名的实例会共用
    // 同一批槽 —— 正是"看起来隔离、其实串台"。
    std::vector<std::string> taskNames;
    std::vector<std::string> instNames;
    auto collectTasks = [&](const std::vector<StConfigTask>& ts) {
        for (const auto& tk : ts) {
            if (std::find(taskNames.begin(), taskNames.end(), tk.name) != taskNames.end())
                FailAt(tk.line, tk.col, "任务名 '" + tk.name + "' 重复");
            taskNames.push_back(tk.name);
        }
    };
    collectTasks(cfg.tasks);
    for (const auto& r : cfg.resources) collectTasks(r.tasks);
    auto collectInst = [&](const std::vector<StConfigInstance>& is) {
        for (const auto& in : is) {
            if (std::find(instNames.begin(), instNames.end(), in.name) != instNames.end())
                FailAt(in.line, in.col,
                       "实例名 '" + in.name + "' 重复（变量存储按实例名定名，重名即共用）");
            if (!in.task.empty() &&
                std::find(taskNames.begin(), taskNames.end(), in.task) == taskNames.end())
                FailAt(in.line, in.col, "实例 '" + in.name + "' WITH 的任务 '" + in.task +
                                            "' 没有 TASK 声明");
            instNames.push_back(in.name);
        }
    };
    collectInst(cfg.instances);
    for (const auto& r : cfg.resources) collectInst(r.instances);
    for (const auto& r : cfg.resources)
        for (const auto& w : r.globals)
            for (const auto& v : cfg.globals)
                if (IEqualsS(v.name, w.name))
                    FailAt(w.line, w.col,
                           "全局变量 '" + v.name + "' 在配置级与资源级重复声明");
    // 补查同作用域与资源间的重名：变量存储按名字摊平成一张表，重名即共用同一
    // 批槽。原先只查"配置级 vs 资源级"一层，同一 VAR_GLOBAL 块内重名、两个
    // RESOURCE 各自声明同名全局都会漏放。
    {
        std::vector<std::pair<std::string, std::string>> seen;   // 小写名 -> 首见原名
        auto collectGlobal = [&](const StConfigVar& v) {
            const std::string low = ToLowerCopy(v.name);
            for (const auto& s : seen)
                if (s.first == low)
                    FailAt(v.line, v.col,
                           "全局变量 '" + v.name + "' 重复声明（配置内全局名唯一，与 '" +
                               s.second + "' 重名）");
            seen.push_back({low, v.name});
        };
        for (const auto& v : cfg.globals) collectGlobal(v);
        for (const auto& r : cfg.resources)
            for (const auto& v : r.globals) collectGlobal(v);
    }

    out = std::move(cfg);
}

// 一个作用域（配置本身或某个资源）里的声明，直到结束关键字 / RESOURCE。
void StParser::ParseConfigScope(const char* scope, const char* endKw,
                                std::vector<StConfigVar>& globals,
                                std::vector<StConfigTask>& tasks,
                                std::vector<StConfigInstance>& instances,
                                std::vector<StAccessDecl>& accesses,
                                std::vector<StVarConfigDecl>& varConfigs) {
    for (;;) {
        const StToken& t = Peek();
        if (t.kind == StTokKind::End)
            Fail(t, std::string(scope) + " 缺少 " + endKw);
        if (IsKw("END_CONFIGURATION") || IsKw("END_RESOURCE")) return;
        if (IsKw("RESOURCE")) {
            if (std::string(scope) == "RESOURCE") Fail(t, "RESOURCE 不能嵌套");
            return;   // 配置级：交回调用侧处理
        }
        if (IsKw("VAR_GLOBAL")) { ParseConfigGlobals(globals); continue; }
        if (IsKw("TASK")) {
            // 顺序按 matiec 的产生式（task_configuration_list 在
            // program_configuration_list 之前）。写在后面不是"也能跑"，而是会让人
            // 以为程序挂上了那个任务 —— 当场拒比宽容更有用。
            if (!instances.empty())
                Fail(t, "TASK 必须写在 PROGRAM 实例之前");
            ParseConfigTask(tasks);
            continue;
        }
        if (IsKw("PROGRAM")) { ParseConfigProgram(instances); continue; }
        if (IsKw("VAR_ACCESS")) { ParseConfigAccess(accesses); continue; }
        if (IsKw("VAR_CONFIG")) { ParseConfigVarConfig(varConfigs); continue; }
        Fail(t, std::string(scope) + " 里不认识的声明 '" + t.text +
                    "'（可用 VAR_GLOBAL / VAR_ACCESS / VAR_CONFIG / TASK / PROGRAM）");
    }
}

// VAR_GLOBAL ... END_VAR：复用 POU 的声明段解析（RETAIN/NON_RETAIN/PERSISTENT
// 限定符、AT 直接地址、{attribute} pragma 都在同一条路上），再折算成配置级全局。
void StParser::ParseConfigGlobals(std::vector<StConfigVar>& out) {
    StProgram scratch;
    scratch.kind = StPouKind::Program;
    scratch.name = "__configuration_globals";
    ParseVarBlock(scratch);
    for (const auto& d : scratch.decls) out.push_back(MakeConfigVar(d));
}

StConfigVar StParser::MakeConfigVar(const StVarDecl& d) {
    StConfigVar v;
    v.name = d.name;
    v.type = d.type;
    v.addr = d.addr;
    v.retain = d.retain;
    v.persistent = d.persistent;
    v.constant = d.constant;
    v.hasInit = d.hasInit;
    v.init = d.init;
    v.line = d.pos.line;
    v.col = d.pos.col;
    if (!d.enumInit.empty()) v.initText = d.enumInit;
    else if (d.init.IsStr()) v.initText = d.init.AsStr();

    // 工程全局表（ProjectDoc::globals）只承载标量：数组/字符串/指针/结构体在这里
    // 收下就等于"语法过了、初值与存储都不生效"。点名拒绝，指向能用的写法。
    if (!d.dims.empty())
        FailAt(d.pos.line, d.pos.col, "配置级 VAR_GLOBAL 不支持 ARRAY（全局表只承载标量；"
                                      "数组请声明在使用它的 POU 里）");
    if (d.isPointer)
        FailAt(d.pos.line, d.pos.col, "配置级 VAR_GLOBAL 不支持 POINTER TO");
    if (d.isReference)
        FailAt(d.pos.line, d.pos.col, "配置级 VAR_GLOBAL 不支持 REFERENCE TO");
    const StBasicTypeInfo* btInfo = StFindBasic(StClassifyBasic(d.type));
    if (d.strLen > 0 || (btInfo != nullptr && btInfo->isString))
        FailAt(d.pos.line, d.pos.col,
               "配置级 VAR_GLOBAL 不支持 STRING/WSTRING/LSTRING/CHAR（全局表没有"
               "字符串槽的初值通道）");
    if (types_ != nullptr && types_->structs.count(d.type))
        FailAt(d.pos.line, d.pos.col,
               "配置级 VAR_GLOBAL 不支持结构体类型 '" + d.type + "'");
    if (!d.arrayInit.empty())
        FailAt(d.pos.line, d.pos.col, "配置级 VAR_GLOBAL 的初值不是标量");
    return v;
}

// TASK name ( [SINGLE := src ,] [INTERVAL := TIME ,] [PRIORITY := INT] ) ;
void StParser::ParseConfigTask(std::vector<StConfigTask>& out) {
    const StToken& t0 = Peek();
    Next();   // TASK
    StConfigTask tk;
    tk.name = ExpectIdent("任务名");
    tk.line = t0.line;
    tk.col = t0.col;
    Expect(StTokKind::LParen, "'('（TASK 初始化列表）");
    for (;;) {
        const StToken& k = Peek();
        if (HasPrefixNoCase(k.text, "SINGLE") && k.kind == StTokKind::Ident) {
            // SINGLE 任务 = 事件触发：matiec 收下 SINGLE := <源> 后也不做时间调度
            // （stage4 只把它登记为无周期任务），真正的触发通道是 IEC_TASK 服务集
            // —— 本项目是 T.START()/STOP()/RESET()（OP_TASK_CTL → 调度器）。
            // 事件源收下存原文（校验用标识符），不消费它：外部事件没有运行期对应物，
            // 收下来假装生效比拒绝更糟。装载后任务处于未触发状态，START() 触发一次。
            Next();
            Expect(StTokKind::Assign, "':='");
            const StToken& st = Peek();
            if (st.kind != StTokKind::Ident)
                Fail(st, "SINGLE := 后面必须是事件源标识符（收到 '" + st.text + "'）");
            tk.hasSingle = true;
            tk.singleSource = st.text;
            Next();
        } else if (HasPrefixNoCase(k.text, "INTERVAL") && k.kind == StTokKind::Ident) {
            Next();
            Expect(StTokKind::Assign, "':='");
            const StToken& vt = Peek();
            StExprPtr e = ParseExpr();
            // 时长前缀按类型表判定（StTimeLiteralType 是词法/语法/生成共用的
            // 单一事实源）：T#/TIME#/LTIME# 三种拼写都合法——词法层按原文保留
            // litText，拿 "T#" 做字符串前缀匹配会把全拼 TIME# 与 LTIME# 一并
            // 误拒。D/DATE/TOD/DT 这类非时长前缀仍然要拒。
            //
            // 时长类型是 TIME 与 LTIME **两个**：第 3 版把它们分成两个类型身份
            // （见 StBasicType 的注释），只认 Time 会把 LTIME#20ms 判成非法。
            const size_t hash = e->litText.find('#');
            const StBasicType tlit =
                (e->kind == StExprKind::Literal && hash != std::string::npos)
                    ? StTimeLiteralType(e->litText.substr(0, hash))
                    : StBasicType::Unknown;
            if (tlit != StBasicType::Time && tlit != StBasicType::Ltime)
                Fail(vt, "INTERVAL 必须是 TIME/LTIME 字面量（如 T#20ms / TIME#20ms / "
                         "LTIME#20ms）；写变量或表达式的动态周期需要运行期任务服务，"
                         "本版本不支持");
            const long long ms = e->literal.AsInt();
            if (ms <= 0) Fail(vt, "INTERVAL 必须大于 0");
            tk.hasInterval = true;
            tk.intervalUs = ms * 1000;   // 词法层已把 TIME 折成毫秒
        } else if (HasPrefixNoCase(k.text, "PRIORITY") && k.kind == StTokKind::Ident) {
            Next();
            Expect(StTokKind::Assign, "':='");
            const StToken& vt = Peek();
            if (vt.kind != StTokKind::IntLit)
                Fail(vt, "PRIORITY 必须是整数字面量（收到 '" + vt.text + "'）");
            tk.hasPriority = true;
            tk.priority = static_cast<int>(vt.intVal);
            Next();
        } else {
            Fail(k, std::string("TASK 初始化项只能是 SINGLE / INTERVAL / PRIORITY，收到 '") +
                        k.text + "'");
        }
        if (Peek().kind == StTokKind::Comma) { Next(); continue; }
        break;
    }
    Expect(StTokKind::RParen, "')'（TASK 初始化列表结束）");
    Expect(StTokKind::Semi, "';'（TASK 声明结束）");
    if (tk.hasSingle && tk.hasInterval)
        FailAt(t0.line, t0.col, "TASK 不能同时写 SINGLE 和 INTERVAL（事件触发与周期"
                                "调度互斥，matiec 同口径）");
    if (!tk.hasPriority)
        FailAt(t0.line, t0.col, "TASK 必须写 PRIORITY（matiec 的 task_initialization_priority "
                                "是必需项；缺了它，同拍多任务的先后就没有判据）");
    out.push_back(std::move(tk));
}

// PROGRAM [RETAIN|NON_RETAIN] 实例名 [WITH 任务] : PROGRAM 类型 [ (连接) ] ;
void StParser::ParseConfigProgram(std::vector<StConfigInstance>& out) {
    const StToken& t0 = Peek();
    Next();   // PROGRAM
    StConfigInstance in;
    in.line = t0.line;
    in.col = t0.col;
    if (IsKw("RETAIN")) { in.retain = true; Next(); }
    else if (IsKw("NON_RETAIN")) { Next(); }
    in.name = ExpectIdent("实例名");
    if (IsKw("WITH")) {
        Next();
        in.task = ExpectIdent("任务名");
    }
    Expect(StTokKind::Colon, "':'（实例名后，声明 PROGRAM 类型）");
    in.pou = ExpectIdent("PROGRAM 类型名");
    if (Peek().kind == StTokKind::LParen) {
        Next();
        for (;;) {
            if (Peek().kind == StTokKind::RParen) break;
            StConfigConn c;
            const StToken& vt = Peek();
            c.line = vt.line;
            c.col = vt.col;
            c.var = ExpectIdent("接口变量名");
            while (Peek().kind == StTokKind::Dot) {
                Next();
                c.var += "." + ExpectIdent("成员名");
            }
            if (Peek().kind == StTokKind::SendTo) {
                c.output = true;
                Next();
            } else {
                Expect(StTokKind::Assign, "':='（输入连接）或 '=>'（输出连接）");
            }
            c.other = ParseConfigOperand(c.output ? "输出目标" : "输入源");
            in.conns.push_back(std::move(c));
            if (Peek().kind == StTokKind::Comma) { Next(); continue; }
            break;
        }
        Expect(StTokKind::RParen, "')'（连接列表结束）");
    }
    Expect(StTokKind::Semi, "';'（PROGRAM 实例声明结束）");
    out.push_back(std::move(in));
}

// 点分路径：Ident ('.' Ident)*，允许结尾的 ^（指针解引用按 matiec 的
// deref_operator 写法收下，装载期再判目标是不是指针）。返回原文（大小写按声明处）。
std::string StParser::ParseConfigDottedPath(const char* what) {
    std::string s;
    for (;;) {
        const StToken& t = Peek();
        if (t.kind != StTokKind::Ident)
            Fail(t, std::string(what) + " 期望标识符，收到 '" + t.text + "'");
        s += t.text;
        Next();
        if (Peek().kind != StTokKind::Dot) break;
        Next();
        s += ".";
    }
    if (Peek().kind == StTokKind::Deref) {
        Next();
        s += "^";
    }
    return s;
}

// VAR_ACCESS 的一条：名字 : 路径 : 类型 [READ_ONLY | READ_WRITE] ';'
// 标准（Annex B 的 access_declaration）里类型必须与目标声明一致，装载期核对。
void StParser::ParseConfigAccess(std::vector<StAccessDecl>& out) {
    const StToken& t0 = Peek();
    Next();   // VAR_ACCESS
    while (!IsKw("END_VAR")) {
        if (Peek().kind == StTokKind::End) Fail(Peek(), "VAR_ACCESS 缺少 END_VAR");
        StAccessDecl a;
        a.line = t0.line;
        a.col = t0.col;
        const StToken& nt = Peek();
        a.line = nt.line;
        a.col = nt.col;
        a.name = ExpectIdent("访问名");
        Expect(StTokKind::Colon, "':'（访问名后，声明目标路径）");
        a.path = ParseConfigDottedPath("访问路径");
        Expect(StTokKind::Colon, "':'（路径后，声明类型）");
        a.type = ExpectIdent("访问类型");
        if (Peek().kind == StTokKind::LBracket) {
            // STRING[n] 之类的带容量类型：访问声明只核对类型名，容量按目标声明走，
            // 这里不收下再假装看过，直接指出本版本的支持范围。
            Fail(Peek(), "VAR_ACCESS 的类型暂不支持带容量/维度的写法");
        }
        if (IsKw("READ_ONLY")) { a.readOnly = true; Next(); }
        else if (IsKw("READ_WRITE")) { Next(); }
        Expect(StTokKind::Semi, "';'（访问声明结束）");
        out.push_back(std::move(a));
    }
    Next();   // END_VAR
}

// VAR_CONFIG 的一条：路径 [AT 直接变量] : 类型 [:= 初值] ';'
// matiec 的 instance_specific_init（iec_bison.yy:6683）左边是 res.prog.fb.var，
// 右边是 located_var_spec_init —— 也就是"把实例里的这个变量定位到某个直接变量"。
void StParser::ParseConfigVarConfig(std::vector<StVarConfigDecl>& out) {
    const StToken& t0 = Peek();
    Next();   // VAR_CONFIG
    while (!IsKw("END_VAR")) {
        if (Peek().kind == StTokKind::End) Fail(Peek(), "VAR_CONFIG 缺少 END_VAR");
        StVarConfigDecl v;
        const StToken& pt = Peek();
        v.line = pt.line;
        v.col = pt.col;
        v.path = ParseConfigDottedPath("被定位的变量路径");
        if (IsKw("AT")) {
            Next();
            const StToken& at = Peek();
            if (at.kind != StTokKind::Direct)
                Fail(at, "VAR_CONFIG 的 AT 后面必须是直接变量（%I/%Q/%M + X/B/W/D/L）");
            v.addr = at.text;
            Next();
        }
        Expect(StTokKind::Colon, "':'（路径/地址后，声明类型）");
        const StToken& ty = Peek();
        if (ty.kind == StTokKind::Ident && IsKeyword(ty.text) && !StIsBasicType(ty.text))
            Fail(ty, "VAR_CONFIG 只支持把变量定位到直接变量；FB/结构体实例的批量初始化"
                     "（路径 : 类型 := ( … )）本版本未实现");
        v.type = ExpectIdent("类型");
        if (Peek().kind == StTokKind::Assign) {
            Next();
            v.init = ParseScalarLiteral();
            v.hasInit = true;
        }
        Expect(StTokKind::Semi, "';'（VAR_CONFIG 条目结束）");
        (void)t0;
        out.push_back(std::move(v));
    }
    Next();   // END_VAR
}

// 连接的另一端按原文收下（%IX0.0 / 全局名 / 实例路径 / 常量）。语义在宿主侧判：
// 它才有变量表与 I/O 映像，词法层这里判不了"这个名字存不存在"。
std::string StParser::ParseConfigOperand(const char* what) {
    std::string s;
    int depth = 0;
    for (;;) {
        const StToken& t = Peek();
        if (t.kind == StTokKind::End)
            Fail(t, std::string(what) + " 不完整（连接列表提前结束）");
        if (depth == 0 && (t.kind == StTokKind::Comma || t.kind == StTokKind::RParen))
            break;
        if (t.kind == StTokKind::LParen) depth++;
        if (t.kind == StTokKind::RParen) depth--;
        s += t.kind == StTokKind::Dot ? "." : t.text;
        Next();
    }
    if (s.empty()) Fail(Peek(), std::string(what) + " 不能为空");
    return s;
}

// 形参名表的外壳：表定义在本文件的匿名 namespace 里（ST 内部用它给命名实参对位），
// IL 侧接内建函数时要按**同一张表**对位，所以在这里开一个导出出口，而不是让 IL
// 再抄一张 —— 抄一张的结局是同一个函数在两种语言里形参名不一样。
bool BuiltinCallFormals(const std::string& callee, std::size_t argc,
                        std::vector<std::string>* out) {
    return StBuiltinCallFormals(callee, argc, out);
}

} // namespace ladderapp::st
