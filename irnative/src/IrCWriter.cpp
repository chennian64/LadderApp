// IR -> C 源码生成器的实现。
//
// 语义基准是 irvm/src/IrInterpreter.cpp 的 RunSegmentFrom 主循环。本文件里
// 每个"原生 Op"的发射分支，其 C 表达式都逐条对着主循环里对应 case 写 —— 包括
// 除零置 0、INT64_MIN/-1 溢出钳位、移位掩码 &63、按声明位宽取反这些边界口径。
// 任何一处对不上，都会在 test/irnative_test.cpp 的逐 Op 对照里被抓住。
#include "ladderapp/irnative/IrCWriter.h"
#include "ladderapp/common/DirectAddr.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <map>
#include <set>
#include <sstream>

namespace ladderapp {
namespace native {

namespace {

// ---- Op 常量（编号与 irvm/IrInterpreter.cpp、third_party/ladder/intcode.h 一致）----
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
constexpr int OP_SIMULATE_NODE_STATE = 80, OP_SIMULATE_LEAF_STATE = 90, OP_COMMENT = 100;
constexpr int OP_JMP = 111, OP_JMP_IF_BIT_CLEAR = 112, OP_JMP_IF_BIT_SET = 113;
constexpr int OP_SET_VAR_TO_REAL = 130;
constexpr int OP_FADD = 131, OP_FSUB = 132, OP_FMUL = 133, OP_FDIV = 134, OP_FMOD = 135,
              OP_FNEG = 136, OP_FSQRT = 137, OP_FVAR_TO_VAR = 138;
constexpr int OP_ITOR = 140, OP_RTOI = 141, OP_ROUNDF = 142, OP_FABS = 143, OP_CEIL = 144,
              OP_FLOOR = 145;
constexpr int OP_FSIN = 150, OP_FCOS = 151, OP_FTAN = 152, OP_FASIN = 153, OP_FACOS = 154,
              OP_FATAN = 155, OP_FEXP = 156, OP_FLN = 157, OP_FLOG = 158, OP_FPOW = 159;
constexpr int OP_IF_STR_EQUALS = 172, OP_IF_STR_LESS = 173;
constexpr int OP_BIT_NOT = 246;
constexpr int OP_END_OF_PROGRAM = 255;

// INT_IF_GROUP：与 intcode.h 宏、解释器 IsIfGroup 三处必须同区间
constexpr bool IsIfGroup(int op) {
    return (op >= 50 && op < 60) || (op >= 172 && op < 174);
}

// 声明位宽（literal 携带；非法值按 64 位存储宽度兜底）——与解释器同名函数一致
int DeclaredWidth(const IrOp& a) {
    const long long w = a.literal.AsInt();
    switch (w) {
    case 1: case 2: case 4: case 8: case 16: case 32: case 64: return static_cast<int>(w);
    default: return 64;
    }
}
unsigned long long WidthMask(int w) { return w >= 64 ? ~0ULL : ((1ULL << w) - 1ULL); }

// Sanitize arbitrary IR symbol text before embedding inside C /* ... */ comments
// so malicious names containing "*/" or newlines cannot break out and inject C code.
std::string SanitizeCComment(const std::string& s) {
    std::string out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c < 0x20u || c > 0x7Eu) {
            out.push_back(' ');
            continue;
        }
        if (c == '*' && i + 1 < s.size() && s[i + 1] == '/') {
            out += "* /";
            ++i;
            continue;
        }
        if (c == '/' && i + 1 < s.size() && s[i + 1] == '*') {
            out += "/ *";
            ++i;
            continue;
        }
        out.push_back(static_cast<char>(c));
    }
    return out;
}

// 该 Op 是否能直译成原生 C。不在此列的走桥区间（语义由解释器执行）。
bool IsNativeOp(int op) {
    switch (op) {
    case OP_SET_BIT: case OP_CLEAR_BIT: case OP_COPY_BIT_TO_BIT:
    case OP_SET_VAR_TO_LITERAL: case OP_INCREMENT:
    case OP_SET_VAR_TO_VARIABLE:
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
    case OP_EEPROM_BUSY_CHECK:
    case OP_SET_VARIABLE_BIT: case OP_CLEAR_VARIABLE_BIT:
    case OP_SHL: case OP_SHR: case OP_ROL: case OP_ROR:
    case OP_AND: case OP_OR: case OP_XOR: case OP_NOT: case OP_MOD: case OP_NEG:
    case OP_COPY_BIT_TO_VAR_BIT: case OP_COPY_VAR_BIT_TO_BIT:
    case OP_IF_BIT_SET: case OP_IF_BIT_CLEAR:
    case OP_IF_VAR_LES_LITERAL: case OP_IF_VAR_EQUALS_VARIABLE: case OP_IF_VAR_GRT_VARIABLE:
    case OP_IF_BIT_SET_IN_VAR: case OP_IF_BIT_CLEAR_IN_VAR:
    case OP_IF_FVAR_LES_LITERAL: case OP_IF_FVAR_EQUALS_VARIABLE: case OP_IF_FVAR_GRT_VARIABLE:
    case OP_IF_STR_EQUALS: case OP_IF_STR_LESS:
    case OP_ELSE: case OP_END_IF:
    case OP_SIMULATE_NODE_STATE: case OP_SIMULATE_LEAF_STATE: case OP_COMMENT:
    case OP_JMP: case OP_JMP_IF_BIT_CLEAR: case OP_JMP_IF_BIT_SET:
    case OP_SET_VAR_TO_REAL:
    case OP_FADD: case OP_FSUB: case OP_FMUL: case OP_FDIV: case OP_FMOD:
    case OP_FNEG: case OP_FSQRT: case OP_FVAR_TO_VAR:
    case OP_ITOR: case OP_RTOI: case OP_ROUNDF: case OP_FABS: case OP_CEIL: case OP_FLOOR:
    case OP_FSIN: case OP_FCOS: case OP_FTAN: case OP_FASIN: case OP_FACOS: case OP_FATAN:
    case OP_FEXP: case OP_FLN: case OP_FLOG: case OP_FPOW:
    case OP_BIT_NOT:
    case OP_END_OF_PROGRAM:
        return true;
    default:
        return false;
    }
}

// 该 Op 引用哪些 name 字段是"变量名"（决定槽表内容）。
// 只对原生 Op 调用 —— 桥 Op 的名字由解释器按原样解析，不进槽表。
void CollectNames(const IrOp& a, std::vector<std::string>& out) {
    auto add = [&out](const std::string& s) { if (!s.empty()) out.push_back(s); };
    switch (a.op) {
    case OP_SET_BIT: case OP_CLEAR_BIT: case OP_EEPROM_BUSY_CHECK:
    case OP_SET_VAR_TO_LITERAL: case OP_INCREMENT:
    case OP_SET_VARIABLE_BIT: case OP_CLEAR_VARIABLE_BIT:
    case OP_SET_VAR_TO_REAL:
    case OP_IF_BIT_SET_IN_VAR: case OP_IF_BIT_CLEAR_IN_VAR:
    case OP_IF_VAR_LES_LITERAL: case OP_IF_FVAR_LES_LITERAL:
    case OP_JMP_IF_BIT_CLEAR: case OP_JMP_IF_BIT_SET:
        add(a.name1);
        break;
    case OP_SET_VAR_TO_VARIABLE:
    case OP_COPY_BIT_TO_BIT: case OP_COPY_BIT_TO_VAR_BIT: case OP_COPY_VAR_BIT_TO_BIT:
    case OP_IF_BIT_SET: case OP_IF_BIT_CLEAR:
    case OP_IF_STR_EQUALS: case OP_IF_STR_LESS:
    case OP_NOT: case OP_NEG: case OP_BIT_NOT:
    case OP_FNEG: case OP_FSQRT: case OP_FVAR_TO_VAR: case OP_FABS:
    case OP_ITOR: case OP_RTOI: case OP_ROUNDF: case OP_CEIL: case OP_FLOOR:
    case OP_FSIN: case OP_FCOS: case OP_FTAN: case OP_FASIN: case OP_FACOS: case OP_FATAN:
    case OP_FEXP: case OP_FLN: case OP_FLOG:
        add(a.name1); add(a.name2);
        break;
    case OP_ADD: case OP_SUB: case OP_MUL: case OP_DIV:
    case OP_SHL: case OP_SHR: case OP_ROL: case OP_ROR:
    case OP_AND: case OP_OR: case OP_XOR: case OP_MOD:
    case OP_FADD: case OP_FSUB: case OP_FMUL: case OP_FDIV: case OP_FMOD: case OP_FPOW:
    case OP_IF_VAR_EQUALS_VARIABLE: case OP_IF_VAR_GRT_VARIABLE:
    case OP_IF_FVAR_EQUALS_VARIABLE: case OP_IF_FVAR_GRT_VARIABLE:
        add(a.name1); add(a.name2); add(a.name3);
        break;
    default:
        break;  // 无变量名（ELSE/END_IF/JMP/无操作/注释/段尾）
    }
}

// 该 Op 是否有"实质副作用"——决定一段是否值得生成原生函数。
// 注释/仿真节点/纯跳转/结构边界不算：只有它们的话，原生函数除了绕一圈
// 没有任何收益，反而多一次动态库调用。
bool IsSubstantive(int op) {
    return IsNativeOp(op) && op != OP_SIMULATE_NODE_STATE && op != OP_SIMULATE_LEAF_STATE &&
           op != OP_COMMENT && op != OP_JMP && op != OP_JMP_IF_BIT_CLEAR &&
           op != OP_JMP_IF_BIT_SET && op != OP_END_OF_PROGRAM && op != OP_END_IF &&
           op != OP_ELSE;
}

std::string OpShortName(int op) {
    switch (op) {
    case OP_SET_BIT: return "SET_BIT";
    case OP_CLEAR_BIT: return "CLEAR_BIT";
    case OP_COPY_BIT_TO_BIT: return "COPY_BIT_TO_BIT";
    case OP_SET_VAR_TO_LITERAL: return "SET_VAR_TO_LITERAL";
    case OP_SET_VAR_TO_VARIABLE: return "SET_VAR_TO_VARIABLE";
    case OP_INCREMENT: return "INCREMENT";
    case OP_ADD: return "ADD";
    case OP_SUB: return "SUB";
    case OP_MUL: return "MUL";
    case OP_DIV: return "DIV";
    case OP_EEPROM_BUSY_CHECK: return "EEPROM_BUSY_CHECK";
    case OP_SET_VARIABLE_BIT: return "SET_VARIABLE_BIT";
    case OP_CLEAR_VARIABLE_BIT: return "CLEAR_VARIABLE_BIT";
    case OP_SHL: return "SHL";
    case OP_SHR: return "SHR";
    case OP_ROL: return "ROL";
    case OP_ROR: return "ROR";
    case OP_AND: return "AND";
    case OP_OR: return "OR";
    case OP_XOR: return "XOR";
    case OP_NOT: return "NOT";
    case OP_MOD: return "MOD";
    case OP_NEG: return "NEG";
    case OP_COPY_BIT_TO_VAR_BIT: return "COPY_BIT_TO_VAR_BIT";
    case OP_COPY_VAR_BIT_TO_BIT: return "COPY_VAR_BIT_TO_BIT";
    case OP_IF_BIT_SET: return "IF_BIT_SET";
    case OP_IF_BIT_CLEAR: return "IF_BIT_CLEAR";
    case OP_IF_VAR_LES_LITERAL: return "IF_VAR_LES_LITERAL";
    case OP_IF_VAR_EQUALS_VARIABLE: return "IF_VAR_EQUALS_VARIABLE";
    case OP_IF_VAR_GRT_VARIABLE: return "IF_VAR_GRT_VARIABLE";
    case OP_IF_BIT_SET_IN_VAR: return "IF_BIT_SET_IN_VAR";
    case OP_IF_BIT_CLEAR_IN_VAR: return "IF_BIT_CLEAR_IN_VAR";
    case OP_IF_FVAR_LES_LITERAL: return "IF_FVAR_LES_LITERAL";
    case OP_IF_FVAR_EQUALS_VARIABLE: return "IF_FVAR_EQUALS_VARIABLE";
    case OP_IF_FVAR_GRT_VARIABLE: return "IF_FVAR_GRT_VARIABLE";
    case OP_IF_STR_EQUALS: return "IF_STR_EQUALS";
    case OP_IF_STR_LESS: return "IF_STR_LESS";
    case OP_ELSE: return "ELSE";
    case OP_END_IF: return "END_IF";
    case OP_SIMULATE_NODE_STATE: return "SIMULATE_NODE_STATE";
    case OP_SIMULATE_LEAF_STATE: return "SIMULATE_LEAF_STATE";
    case OP_COMMENT: return "COMMENT";
    case OP_JMP: return "JMP";
    case OP_JMP_IF_BIT_CLEAR: return "JMP_IF_BIT_CLEAR";
    case OP_JMP_IF_BIT_SET: return "JMP_IF_BIT_SET";
    case OP_SET_VAR_TO_REAL: return "SET_VAR_TO_REAL";
    case OP_FADD: return "FADD";
    case OP_FSUB: return "FSUB";
    case OP_FMUL: return "FMUL";
    case OP_FDIV: return "FDIV";
    case OP_FMOD: return "FMOD";
    case OP_FNEG: return "FNEG";
    case OP_FSQRT: return "FSQRT";
    case OP_FVAR_TO_VAR: return "FVAR_TO_VAR";
    case OP_ITOR: return "ITOR";
    case OP_RTOI: return "RTOI";
    case OP_ROUNDF: return "ROUNDF";
    case OP_FABS: return "FABS";
    case OP_CEIL: return "CEIL";
    case OP_FLOOR: return "FLOOR";
    case OP_FSIN: return "FSIN";
    case OP_FCOS: return "FCOS";
    case OP_FTAN: return "FTAN";
    case OP_FASIN: return "FASIN";
    case OP_FACOS: return "FACOS";
    case OP_FATAN: return "FATAN";
    case OP_FEXP: return "FEXP";
    case OP_FLN: return "FLN";
    case OP_FLOG: return "FLOG";
    case OP_FPOW: return "FPOW";
    case OP_BIT_NOT: return "BIT_NOT";
    case OP_END_OF_PROGRAM: return "END_OF_PROGRAM";
    default: return "OP" + std::to_string(op);
    }
}

// C 字符串字面量（含字节级转义）。
// 生成的源码刻意保持纯 ASCII：告警文本是中文，直接写进源码就把"源文件编码"
// 这个变量塞进了构建链（MSVC 默认按当前代码页读源文件，GCC 默认 UTF-8），
// 一旦不匹配就是乱码告警。转义成字节后，任何编译器读到的都是同一串字节。
std::string EscapeCString(const std::string& s) {
    std::string out = "\"";
    for (size_t i = 0; i < s.size(); ++i) {
        const unsigned char ch = static_cast<unsigned char>(s[i]);
        switch (ch) {
        case '"':  out += "\\\""; continue;
        case '\\': out += "\\\\"; continue;
        case '\n': out += "\\n"; continue;
        case '\r': out += "\\r"; continue;
        case '\t': out += "\\t"; continue;
        case '?':  out += "\\?"; continue;  // 避免三字符组（C99 已移除，仍保守）
        default: break;
        }
        if (ch >= 0x20 && ch < 0x7F) {
            out += static_cast<char>(ch);
        } else {
            char buf[8];
            std::snprintf(buf, sizeof(buf), "\\x%02X", ch);
            out += buf;
            // \x 转义会贪婪吸收后续的十六进制字符：若下一个字节也是十六进制
            // 数字（如 0xE5 后面跟 'a'），必须用 "" 断开字面量，否则两者被
            // 当成一个转义序列 —— 值是错的，而且编译器不会报错。
            if (i + 1 < s.size() && std::isxdigit(static_cast<unsigned char>(s[i + 1])))
                out += "\"\"";
        }
    }
    out += '"';
    return out;
}

std::string FormatInt(long long v) {
    if (v == INT64_MIN) return "(-9223372036854775807LL - 1)";
    return std::to_string(v) + "LL";
}
std::string FormatU64(unsigned long long v) { return std::to_string(v) + "ULL"; }

// 双精度字面量：%.17g 保证二进制精确往返（少一位就可能让常量与 IR 里的值不等）
std::string FormatDouble(double v) {
    char buf[64];
    if (v != v) return "(0.0 / 0.0)";  // NaN
    if (v > 1.7976931348623157e308) return "(1.0 / 0.0)";
    if (v < -1.7976931348623157e308) return "(-1.0 / 0.0)";
    std::snprintf(buf, sizeof(buf), "%.17g", v);
    std::string s = buf;
    if (s.find('.') == std::string::npos && s.find('e') == std::string::npos &&
        s.find('E') == std::string::npos)
        s += ".0";
    return s;
}

// IF 条件为假时的落点：对齐 IrInterpreter::IfFalse 的扫描。
// entersBody = true 表示停在同级 ELSE（进入 else 体，ifDepth_++）；
// false 表示停在同级 END_IF（越过，ifDepth_ 不变）。
// 返回 -1 表示扫描到段尾（本段结束）。
int SolveIfFalseTarget(const std::vector<IrOp>& ops, int k, bool* entersBody) {
    const int n = static_cast<int>(ops.size());
    int nesting = 0;
    for (int j = k;; ++j) {
        if (j >= n) {
            *entersBody = false;
            return -1;
        }
        const int op = ops[j].op;
        if (op == OP_END_IF) {
            --nesting;
        } else if (IsIfGroup(op)) {
            ++nesting;
        } else if (op == OP_ELSE && nesting == 1) {
            *entersBody = true;  // 停在 ELSE：进 else 体
            return j + 1;
        }
        if (nesting == 0) {
            *entersBody = false;  // 停在 END_IF：越过
            return j + 1;
        }
    }
}

// 真体执行完到达 ELSE 时的落点：对齐解释器 ELSE case（回扫配对的 END_IF）。
// 返回 -1 表示扫到段尾。
int SolveElseTarget(const std::vector<IrOp>& ops, int k) {
    const int n = static_cast<int>(ops.size());
    int nesting = 1;
    for (int j = k;; ++j) {
        if (j >= n) return -1;
        const int op = ops[j].op;
        if (op == OP_END_IF) --nesting;
        else if (IsIfGroup(op)) ++nesting;
        if (nesting == 0) return j + 1;  // END_IF 之后
    }
}

// 一段的静态分析结果
struct SegPlan {
    std::vector<char> isBridge;    // 该 Op 走桥
    std::vector<int> falseTarget;  // IF: 假分支落点（-1 = 段尾）
    std::vector<char> falseEnters; // IF: 假分支是否"进体"（ifDepth++）
    std::vector<int> elseTarget;   // ELSE: 真体结束落点（-1 = 段尾）
    std::vector<int> ifDepth;      // 每条指令进入时的词法 IF 嵌套深度（JMP 跳出 IF 体时向下夹紧）
    // 需要 C 标签的 pc：IF 假目标 / ELSE 落点 / JMP 目标。
    // 存在的理由是**桥区间会被合并**：合并后区间内部的 pc 不再单独发射
    // 标签，若某个跳转恰好指向区间内部，就会生成"goto 到未定义标签"的 C
    // （编译器报 label used but not defined）。桥区间发射时据此把区间在
    // 跳转目标处断开，让每个目标都有自己的标签。
    std::set<int> jumpTargets;
    int nativeOps = 0;
    int bridgeOps = 0;
    int bridgeRanges = 0;
    bool substantive = false;
};

SegPlan AnalyzeSegment(const std::vector<IrOp>& ops) {
    SegPlan p;
    const int n = static_cast<int>(ops.size());
    p.isBridge.assign(static_cast<size_t>(n), 0);
    p.falseTarget.assign(static_cast<size_t>(n), -1);
    p.falseEnters.assign(static_cast<size_t>(n), 0);
    p.elseTarget.assign(static_cast<size_t>(n), -1);
    p.ifDepth.assign(static_cast<size_t>(n), 0);
    {
        int depth = 0;
        for (int i = 0; i < n; ++i) {
            p.ifDepth[static_cast<size_t>(i)] = depth;
            const int op = ops[static_cast<size_t>(i)].op;
            if (IsIfGroup(op)) ++depth;
            else if (op == OP_END_IF && depth > 0) --depth;
        }
    }

    for (int i = 0; i < n; ++i) {
        const int op = ops[i].op;
        if (!IsNativeOp(op)) {
            p.isBridge[static_cast<size_t>(i)] = 1;
            ++p.bridgeOps;
            continue;
        }
        ++p.nativeOps;
        if (IsSubstantive(op)) p.substantive = true;

        if (IsIfGroup(op)) {
            bool enters = false;
            const int ft = SolveIfFalseTarget(ops, i, &enters);
            p.falseTarget[static_cast<size_t>(i)] = ft;
            p.falseEnters[static_cast<size_t>(i)] = enters ? 1 : 0;
            if (ft >= 0 && ft < n) p.jumpTargets.insert(ft);  // 假分支落点要有标签
        } else if (op == OP_ELSE) {
            const int et = SolveElseTarget(ops, i);
            p.elseTarget[static_cast<size_t>(i)] = et;
            if (et >= 0 && et < n) p.jumpTargets.insert(et);  // 真体结束的落点要有标签
        } else if (op == OP_JMP || op == OP_JMP_IF_BIT_CLEAR || op == OP_JMP_IF_BIT_SET) {
            const int tgt = static_cast<int>(ops[i].literal.AsInt());
            // 越界目标由发射侧翻译成"停止本段"，不需要标签
            if (tgt >= 0 && tgt < n) p.jumpTargets.insert(tgt);
        }
    }

    bool inRange = false;
    for (int i = 0; i < n; ++i) {
        if (p.isBridge[static_cast<size_t>(i)]) {
            if (!inRange) {
                ++p.bridgeRanges;
                inRange = true;
            }
        } else {
            inRange = false;
        }
    }
    return p;
}

// 段发射上下文
struct Emitter {
    const std::vector<IrOp>& ops;
    const SegPlan& plan;
    const std::map<std::string, int>& slotOf;
    // 编译期槽号 -> 生成代码里的槽号（宿主存储下标；间接变量取负作为标记）
    const std::vector<int>& slotIds;
    int segIdx = 0;
    std::ostringstream& out;
    std::string err;

    bool Slot(const std::string& name, int* id) {
        const auto it = slotOf.find(name);
        if (it == slotOf.end()) {
            // 走到这里说明 CollectNames 与发射逻辑对不上（漏收了一个名字）。
            // 不能静默取 0：槽 0 是另一个变量，会生成"看起来对但写错变量"的
            // 代码 —— 那是最难查的一类 bug。
            err = "内部错误：变量名未登记进槽表: '" + name + "'";
            return false;
        }
        *id = slotIds[static_cast<std::size_t>(it->second)];
        return true;
    }

    void Line(int pc, const std::string& code) { out << "L" << pc << ": " << code << "\n"; }
    void Label(int pc) { out << "L" << pc << ": ;\n"; }
    // ELSE / END_IF 共用的"裸边界"处理：ifDepth_ <= 0 即停段。
    // 这是解释器 case 里的原样复刻（裸 ELSE/END_IF 对齐 simulate 的顶层行为）。
    void EmitDepthGuard() {
        out << "  if (h->ifDepth <= 0) return LADDER_SEG_OK;\n"
            << "  h->ifDepth--;\n";
    }
};

bool EmitSegment(Emitter& e, std::string& err) {
    const int n = static_cast<int>(e.ops.size());
    int pc = 0;

    e.out << "  void* const c = h->ctx;\n"
          << "  uint64_t steps_ = 0;\n"
          << "  (void)c;\n"
          << "  (void)steps_;\n";

    while (pc < n) {
        const IrOp& a = e.ops[pc];
        const int op = a.op;

        if (e.plan.isBridge[static_cast<size_t>(pc)]) {
            // 连续桥 Op 合并成一次回调。桥的开销是"一次间接调用 + 一次
            // RunOpRange 循环"，逐 Op 调会把这份开销乘以 Op 数，合并才划算。
            int end = pc;
            while (end < n && e.plan.isBridge[static_cast<size_t>(end)]) ++end;
            // 区间内若有跳转目标，就在那里断开：目标 pc 必须自己发射标签，
            // 否则跳进区间内部的 goto 会指向未定义的标签（C 编译期报错）。
            // 断点处自然产生一个新的小区间，语义完全不变（RunOpRange 的执行
            // 结果只取决于首个 Op 的执行状态，切分点不影响任何变量）。
            for (int k = pc + 1; k < end; ++k) {
                if (e.plan.jumpTargets.count(k) != 0) {
                    end = k;
                    break;
                }
            }
            e.out << "L" << pc << ": { /* bridge [" << pc << ", " << end << ") */\n"
                  << "  int32_t npc_ = h->bridge(c, " << e.segIdx << ", " << pc << ", " << end
                  << ");\n"
                  // 区间内不含控制流 Op（IF/ELSE/END_IF/JMP/段尾都是原生），
                  // 所以返回非 end 只可能是"本段提前终止"（故障/陷阱 Op 停段），
                  // 不可能是跳转 —— 判据因此可以写死。
                  << "  if (npc_ != " << end << ") return LADDER_SEG_FAULT;\n"
                  << "}\n";
            pc = end;
            continue;
        }

        std::ostringstream code;
        // 直接把变量名写进注释：读生成的 C 时能立刻对上 IR 里的名字，
        // 不必回头查槽表。
        auto sl = [&](const std::string& nm) -> std::string {
            int id = -1;
            if (!e.Slot(nm, &id)) return std::string("/*ERR*/0");
            return std::to_string(id);
        };
        auto cm = [](const std::string& nm) -> std::string {
            return SanitizeCComment(nm);
        };


        switch (op) {
        // ---- 位与整数 ----
        case OP_SET_BIT:
            code << "WR_I(h, " << sl(a.name1) << ", 1); /* " << cm(a.name1) << " */";
            break;
        case OP_CLEAR_BIT:
            code << "WR_I(h, " << sl(a.name1) << ", 0); /* " << cm(a.name1) << " */";
            break;
        case OP_COPY_BIT_TO_BIT:
            code << "WR_I(h, " << sl(a.name1) << ", RD_I(h, " << sl(a.name2)
                 << ") != 0 ? 1 : 0); /* " << cm(a.name1) << " := " << cm(a.name2) << " */";
            break;
        case OP_SET_VAR_TO_LITERAL:
            code << "WR_I(h, " << sl(a.name1) << ", " << FormatInt(a.literal.AsInt())
                 << "); /* " << cm(a.name1) << " := " << a.literal.AsInt() << " */";
            break;
        case OP_EEPROM_BUSY_CHECK:
            code << "WR_I(h, " << sl(a.name1) << ", 1); /* EEPROM busy 恒真 */";
            break;
        case OP_SET_VAR_TO_VARIABLE:
            code << "LADDER_ASSIGN_VAR(h, " << e.segIdx << ", " << pc << "); /* " << cm(a.name1)
                 << " := " << cm(a.name2) << " */";
            break;
        case OP_INCREMENT:
            code << "WR_I(h, " << sl(a.name1) << ", (int64_t)((uint64_t)RD_I(h, "
                 << sl(a.name1) << ") + 1ULL)); /* " << cm(a.name1) << "++ */";
            break;
        case OP_ADD: case OP_SUB: case OP_MUL: {
            const char* sym = (op == OP_ADD) ? "+" : (op == OP_SUB ? "-" : "*");
            code << "WR_I(h, " << sl(a.name1) << ", (int64_t)((uint64_t)RD_I(h, "
                 << sl(a.name2) << ") " << sym << " (uint64_t)RD_I(h, " << sl(a.name3)
                 << "))); /* " << cm(a.name1) << " := " << cm(a.name2) << " " << sym << " "
                 << cm(a.name3) << " */";
            break;
        }
        case OP_DIV:
            code << "{ int64_t n_ = RD_I(h, " << sl(a.name2) << "), d_ = RD_I(h, "
                 << sl(a.name3)
                 << "), q_ = 0; if (d_ != 0) { if (n_ == (-9223372036854775807LL - 1) && d_ == -1) "
                    "q_ = (-9223372036854775807LL - 1); else q_ = n_ / d_; } WR_I(h, "
                 << sl(a.name1) << ", q_); } /* " << cm(a.name1) << " := " << cm(a.name2)
                 << " / " << cm(a.name3) << " */";
            break;
        case OP_MOD:
            code << "{ int64_t n_ = RD_I(h, " << sl(a.name2) << "), d_ = RD_I(h, "
                 << sl(a.name3)
                 << "), r_ = 0; if (d_ != 0 && !(n_ == (-9223372036854775807LL - 1) && d_ == -1)) "
                    "r_ = n_ % d_; WR_I(h, "
                 << sl(a.name1) << ", r_); } /* " << cm(a.name1) << " := " << cm(a.name2)
                 << " MOD " << cm(a.name3) << " */";
            break;
        case OP_NEG:
            code << "WR_I(h, " << sl(a.name1) << ", (int64_t)(0ULL - (uint64_t)RD_I(h, "
                 << sl(a.name2) << "))); /* " << cm(a.name1) << " := -" << cm(a.name2) << " */";
            break;
        case OP_AND: case OP_OR: case OP_XOR: {
            const char* sym = (op == OP_AND) ? "&" : (op == OP_OR ? "|" : "^");
            code << "WR_I(h, " << sl(a.name1) << ", RD_I(h, " << sl(a.name2) << ") "
                 << sym << " RD_I(h, " << sl(a.name3) << ")); /* " << cm(a.name1) << " := "
                 << cm(a.name2) << " " << sym << " " << cm(a.name3) << " */";
            break;
        }
        case OP_NOT:
            code << "WR_I(h, " << sl(a.name1) << ", RD_I(h, " << sl(a.name2)
                 << ") == 0 ? 1 : 0); /* " << cm(a.name1) << " := NOT " << cm(a.name2) << " */";
            break;
        case OP_SHL: case OP_SHR: {
            const int w = DeclaredWidth(a);
            const bool left = (op == OP_SHL);
            code << "{ uint64_t v_ = (uint64_t)RD_I(h, " << sl(a.name2) << ") & "
                 << FormatU64(WidthMask(w)) << "; int64_t n_ = RD_I(h, " << sl(a.name3)
                 << "); uint64_t r_ = 0; if (n_ <= 0) r_ = v_; else if (n_ < " << w
                 << ") r_ = (v_ " << (left ? "<<" : ">>") << " (unsigned)n_)";
            if (left && w < 64) code << " & " << FormatU64(WidthMask(w));
            code << "; WR_I(h, " << sl(a.name1) << ", (int64_t)r_); } /* " << cm(a.name1)
                 << " := " << cm(a.name2) << (left ? " SHL " : " SHR ") << cm(a.name3)
                 << " (w=" << w << ") */";
            break;
        }
        case OP_ROL: case OP_ROR: {
            const int w = DeclaredWidth(a);
            const bool left = (op == OP_ROL);
            if (w >= 64) {
                code << "{ uint64_t x_ = (uint64_t)RD_I(h, " << sl(a.name2)
                     << "); int64_t n_ = RD_I(h, " << sl(a.name3)
                     << ") & 63LL; WR_I(h, " << sl(a.name1) << ", (int64_t)((x_ "
                     << (left ? "<<" : ">>") << " n_) | (x_ " << (left ? ">>" : "<<")
                     << " ((64 - n_) & 63)))); } /* " << cm(a.name1) << " := " << cm(a.name2)
                     << (left ? " ROL " : " ROR ") << cm(a.name3) << " (w=64) */";
            } else {
                code << "{ uint64_t x_ = (uint64_t)RD_I(h, " << sl(a.name2) << ") & "
                     << FormatU64(WidthMask(w)) << "; uint64_t n_ = (uint64_t)RD_I(h, "
                     << sl(a.name3) << ") % " << FormatU64(static_cast<unsigned long long>(w))
                     << "; WR_I(h, " << sl(a.name1) << ", (int64_t)(((x_ "
                     << (left ? "<<" : ">>") << " n_) | (x_ " << (left ? ">>" : "<<") << " ("
                     << FormatU64(static_cast<unsigned long long>(w)) << " - n_))) & "
                     << FormatU64(WidthMask(w)) << ")); } /* " << cm(a.name1) << " := "
                     << cm(a.name2) << (left ? " ROL " : " ROR ") << cm(a.name3) << " (w=" << w
                     << ") */";
            }
            break;
        }
        case OP_BIT_NOT:
            code << "WR_I(h, " << sl(a.name1) << ", (int64_t)(~RD_I(h, " << sl(a.name2)
                 << ") & " << FormatInt(static_cast<long long>(WidthMask(DeclaredWidth(a))))
                 << ")); /* " << cm(a.name1) << " := NOT " << cm(a.name2) << " (bitnot) */";
            break;
        case OP_SET_VARIABLE_BIT:
            code << "WR_BIT(h, " << sl(a.name1) << ", " << FormatInt(a.literal.AsInt() & 63)
                 << ", 1); /* " << cm(a.name1) << "." << (a.literal.AsInt() & 63) << " := 1 */";
            break;
        case OP_CLEAR_VARIABLE_BIT:
            code << "WR_BIT(h, " << sl(a.name1) << ", " << FormatInt(a.literal.AsInt() & 63)
                 << ", 0); /* " << cm(a.name1) << "." << (a.literal.AsInt() & 63) << " := 0 */";
            break;
        case OP_COPY_BIT_TO_VAR_BIT:
            code << "WR_BIT(h, " << sl(a.name1) << ", " << FormatInt(a.literal.AsInt() & 63)
                 << ", RD_I(h, " << sl(a.name2) << ") != 0 ? 1 : 0); /* " << cm(a.name1) << "."
                 << (a.literal.AsInt() & 63) << " := " << cm(a.name2) << " */";
            break;
        case OP_COPY_VAR_BIT_TO_BIT:
            code << "WR_I(h, " << sl(a.name1) << ", RD_BIT(h, " << sl(a.name2) << ", "
                 << FormatInt(a.literal.AsInt() & 63) << ") != 0 ? 1 : 0); /* " << cm(a.name1)
                 << " := " << cm(a.name2) << "." << (a.literal.AsInt() & 63) << " */";
            break;

        // ---- 浮点 ----
        case OP_SET_VAR_TO_REAL:
            code << "WR_R(h, " << sl(a.name1) << ", " << FormatDouble(a.literal.AsReal())
                 << "); /* " << cm(a.name1) << " := " << a.literal.AsReal() << " */";
            break;
        case OP_FADD: case OP_FSUB: case OP_FMUL: {
            const char* sym = (op == OP_FADD) ? "+" : (op == OP_FSUB ? "-" : "*");
            code << "WR_R(h, " << sl(a.name1) << ", RD_R(h, " << sl(a.name2) << ") " << sym
                 << " RD_R(h, " << sl(a.name3) << ")); /* " << cm(a.name1) << " := "
                 << cm(a.name2) << " " << sym << " " << cm(a.name3) << " */";
            break;
        }
        case OP_FDIV:
            code << "{ double d_ = RD_R(h, " << sl(a.name3)
                 << "); if (d_ == 0.0) h->warn(c, " << OP_FDIV << ", "
                 << EscapeCString("REAL 除法除零，结果为 inf/NaN") << "); WR_R(h, "
                 << sl(a.name1) << ", RD_R(h, " << sl(a.name2) << ") / d_); }";
            break;
        case OP_FMOD:
            code << "{ double d_ = RD_R(h, " << sl(a.name3)
                 << "); if (d_ == 0.0) h->warn(c, " << OP_FMOD << ", "
                 << EscapeCString("REAL 取模除零，结果为 NaN") << "); WR_R(h, " << sl(a.name1)
                 << ", fmod(RD_R(h, " << sl(a.name2) << "), d_)); }";
            break;
        case OP_FNEG:
            code << "WR_R(h, " << sl(a.name1) << ", 0.0 - RD_R(h, " << sl(a.name2)
                 << ")); /* " << cm(a.name1) << " := -" << cm(a.name2) << " */";
            break;
        case OP_FVAR_TO_VAR:
            code << "WR_R(h, " << sl(a.name1) << ", RD_R(h, " << sl(a.name2)
                 << ")); /* " << cm(a.name1) << " := " << cm(a.name2) << " */";
            break;
        case OP_FABS:
            code << "WR_R(h, " << sl(a.name1) << ", fabs(RD_R(h, " << sl(a.name2)
                 << "))); /* " << cm(a.name1) << " := ABS(" << cm(a.name2) << ") */";
            break;
        case OP_FSQRT:
            code << "{ double v_ = RD_R(h, " << sl(a.name2) << "); if (v_ < 0.0) h->warn(c, "
                 << OP_FSQRT << ", " << EscapeCString("对负 REAL 开方，结果为 NaN")
                 << "); WR_R(h, " << sl(a.name1) << ", sqrt(v_)); }";
            break;
        case OP_ITOR:
            code << "WR_R(h, " << sl(a.name1) << ", (double)RD_I(h, " << sl(a.name2)
                 << ")); /* " << cm(a.name1) << " := REAL(" << cm(a.name2) << ") */";
            break;
        case OP_RTOI:
            code << "WR_I(h, " << sl(a.name1) << ", LADDER_SAFE_D2I64(trunc(RD_R(h, " << sl(a.name2)
                 << ")))); /* " << cm(a.name1) << " := TRUNC(" << cm(a.name2) << ") */";
            break;
        case OP_ROUNDF:
            code << "{ double v_ = RD_R(h, " << sl(a.name2) << "); WR_I(h, "
                 << sl(a.name1)
                 << ", LADDER_SAFE_D2I64(v_ >= 0.0 ? floor(v_ + 0.5) : ceil(v_ - 0.5))); } /* "
                 << cm(a.name1) << " := ROUND(" << cm(a.name2) << ") */";
            break;
        case OP_CEIL:
            code << "WR_I(h, " << sl(a.name1) << ", LADDER_SAFE_D2I64(ceil(RD_R(h, " << sl(a.name2)
                 << ")))); /* " << cm(a.name1) << " := CEIL(" << cm(a.name2) << ") */";
            break;
        case OP_FLOOR:
            code << "WR_I(h, " << sl(a.name1) << ", LADDER_SAFE_D2I64(floor(RD_R(h, " << sl(a.name2)
                 << ")))); /* " << cm(a.name1) << " := FLOOR(" << cm(a.name2) << ") */";
            break;
        case OP_FSIN: case OP_FCOS: case OP_FTAN:
        case OP_FASIN: case OP_FACOS: case OP_FATAN:
        case OP_FEXP: {
            const char* fn = (op == OP_FSIN) ? "sin" : (op == OP_FCOS) ? "cos"
                             : (op == OP_FTAN) ? "tan" : (op == OP_FASIN) ? "asin"
                             : (op == OP_FACOS) ? "acos" : (op == OP_FATAN) ? "atan" : "exp";
            code << "WR_R(h, " << sl(a.name1) << ", " << fn << "(RD_R(h, " << sl(a.name2)
                 << "))); /* " << cm(a.name1) << " := " << fn << "(" << cm(a.name2) << ") */";
            break;
        }
        case OP_FLN:
            code << "{ double v_ = RD_R(h, " << sl(a.name2) << "); if (v_ <= 0.0) h->warn(c, "
                 << OP_FLN << ", "
                 << EscapeCString("LN 的定义域为正值，收到非正数（结果为 NaN）")
                 << "); WR_R(h, " << sl(a.name1) << ", log(v_)); }";
            break;
        case OP_FLOG:
            code << "{ double v_ = RD_R(h, " << sl(a.name2) << "); if (v_ <= 0.0) h->warn(c, "
                 << OP_FLOG << ", "
                 << EscapeCString("LOG 的定义域为正值，收到非正数（结果为 NaN）")
                 << "); WR_R(h, " << sl(a.name1) << ", log10(v_)); }";
            break;
        case OP_FPOW:
            code << "{ double b_ = RD_R(h, " << sl(a.name2) << "), e_ = RD_R(h, "
                 << sl(a.name3) << "); if (b_ == 0.0 && e_ < 0.0) h->warn(c, " << OP_FPOW << ", "
                 << EscapeCString("0 的负指数幂（结果为 inf）") << "); WR_R(h, " << sl(a.name1)
                 << ", pow(b_, e_)); }";
            break;

        // ---- IF 组 ----
        case OP_IF_BIT_SET:
            code << "if (RD_I(h, " << sl(a.name1) << ") != 0) /* IF " << cm(a.name1) << " */";
            break;
        case OP_IF_BIT_CLEAR:
            code << "if (RD_I(h, " << sl(a.name1) << ") == 0) /* IF NOT " << cm(a.name1) << " */";
            break;
        case OP_IF_VAR_LES_LITERAL:
            code << "if (RD_I(h, " << sl(a.name1) << ") < " << FormatInt(a.literal.AsInt())
                 << ") /* IF " << cm(a.name1) << " < " << a.literal.AsInt() << " */";
            break;
        case OP_IF_VAR_EQUALS_VARIABLE:
            code << "if (RD_I(h, " << sl(a.name1) << ") == RD_I(h, " << sl(a.name2)
                 << ")) /* IF " << cm(a.name1) << " == " << cm(a.name2) << " */";
            break;
        case OP_IF_VAR_GRT_VARIABLE:
            code << "if (RD_I(h, " << sl(a.name1) << ") > RD_I(h, " << sl(a.name2)
                 << ")) /* IF " << cm(a.name1) << " > " << cm(a.name2) << " */";
            break;
        case OP_IF_BIT_SET_IN_VAR:
            code << "if (RD_BIT(h, " << sl(a.name1) << ", "
                 << FormatInt(a.literal.AsInt() & 63) << ") != 0) /* IF " << cm(a.name1) << "."
                 << (a.literal.AsInt() & 63) << " */";
            break;
        case OP_IF_BIT_CLEAR_IN_VAR:
            code << "if (RD_BIT(h, " << sl(a.name1) << ", "
                 << FormatInt(a.literal.AsInt() & 63) << ") == 0) /* IF NOT " << cm(a.name1)
                 << "." << (a.literal.AsInt() & 63) << " */";
            break;
        case OP_IF_FVAR_LES_LITERAL:
            code << "if (RD_R(h, " << sl(a.name1) << ") < " << FormatDouble(a.literal.AsReal())
                 << ") /* IF " << cm(a.name1) << " < " << a.literal.AsReal() << " */";
            break;
        case OP_IF_FVAR_EQUALS_VARIABLE:
            code << "if (RD_R(h, " << sl(a.name1) << ") == RD_R(h, " << sl(a.name2)
                 << ")) /* IF " << cm(a.name1) << " == " << cm(a.name2) << " */";
            break;
        case OP_IF_FVAR_GRT_VARIABLE:
            code << "if (RD_R(h, " << sl(a.name1) << ") > RD_R(h, " << sl(a.name2)
                 << ")) /* IF " << cm(a.name1) << " > " << cm(a.name2) << " */";
            break;
        case OP_IF_STR_EQUALS:
        case OP_IF_STR_LESS:
            code << "if (h->eval_if(c, " << e.segIdx << ", " << pc << ") != 0) /* "
                 << OpShortName(op) << " */";
            break;

        case OP_ELSE: {
            const int tgt = e.plan.elseTarget[static_cast<size_t>(pc)];
            e.Label(pc);
            e.EmitDepthGuard();
            if (tgt < 0 || tgt >= n) e.out << "  return LADDER_SEG_OK; /* ELSE 收尾到段尾 */\n";
            else e.out << "  goto L" << tgt << "; /* ELSE: 真体结束 -> END_IF 之后 */\n";
            ++pc;
            continue;
        }
        case OP_END_IF:
            e.Label(pc);
            e.EmitDepthGuard();
            ++pc;
            continue;

        case OP_SIMULATE_NODE_STATE:
        case OP_SIMULATE_LEAF_STATE:
        case OP_COMMENT:
            e.Label(pc);
            ++pc;
            continue;

        // ---- 跳转 ----
        case OP_JMP: {
            const int tgt = static_cast<int>(a.literal.AsInt());
            e.Label(pc);
            if (tgt < 0 || tgt >= n) {
                e.out << "  h->ifDepth = 0; return LADDER_SEG_OK; /* JMP 越界 -> 段结束 */\n";
            } else {
                const int tgtDepth = e.plan.ifDepth[static_cast<size_t>(tgt)];
                e.out << "  if (h->ifDepth > " << tgtDepth << ") h->ifDepth = " << tgtDepth << ";\n";
                if (tgt <= pc) {
                    const uint64_t iterSteps = static_cast<uint64_t>(pc - tgt + 1);
                    e.out << "  steps_ += " << iterSteps << "ULL;\n"
                          << "  if (steps_ > LADDER_MAX_STEPS) { h->fault(c, " << op << ", "
                          << EscapeCString("单周期指令执行步数超过上限（疑似死循环），本段停止执行")
                          << "); return LADDER_SEG_FAULT; }\n";
                }
                e.out << "  goto L" << tgt << "; /* JMP " << tgt << " */\n";
            }
            ++pc;
            continue;
        }
        case OP_JMP_IF_BIT_SET:
        case OP_JMP_IF_BIT_CLEAR: {
            const int tgt = static_cast<int>(a.literal.AsInt());
            const bool jumpOnSet = (op == OP_JMP_IF_BIT_SET);
            e.out << "L" << pc << ": if (RD_I(h, " << sl(a.name1) << ") "
                 << (jumpOnSet ? "!=" : "==") << " 0) { /* " << OpShortName(op) << " "
                 << cm(a.name1) << " -> " << tgt << " */\n";
            if (tgt < 0 || tgt >= n) {
                e.out << "  h->ifDepth = 0; return LADDER_SEG_OK;\n";
            } else {
                const int tgtDepth = e.plan.ifDepth[static_cast<size_t>(tgt)];
                e.out << "  if (h->ifDepth > " << tgtDepth << ") h->ifDepth = " << tgtDepth << ";\n";
                if (tgt <= pc) {
                    const uint64_t iterSteps = static_cast<uint64_t>(pc - tgt + 1);
                    e.out << "  steps_ += " << iterSteps << "ULL;\n"
                          << "  if (steps_ > LADDER_MAX_STEPS) { h->fault(c, " << op << ", "
                          << EscapeCString("单周期指令执行步数超过上限（疑似死循环），本段停止执行")
                          << "); return LADDER_SEG_FAULT; }\n";
                }
                e.out << "  goto L" << tgt << ";\n";
            }
            e.out << "}\n";
            ++pc;
            continue;
        }
        case OP_END_OF_PROGRAM:
            e.Label(pc);
            e.out << "  return LADDER_SEG_OK; /* END_OF_PROGRAM */\n";
            ++pc;
            continue;

        default:
            // 不可达：AnalyzeSegment 已把非原生 Op 标成桥。真到了这里，
            // 说明 IsNativeOp 与发射 switch 不同步 —— 直接失败，不静默
            // 生成"少一条语句"的函数（那是静默错值，比崩溃更难查）。
            err = "内部错误：Op " + std::to_string(op) + "（" + OpShortName(op) +
                  "）被判为原生但没有发射分支";
            return false;
        }

        if (e.err.find("未登记") != std::string::npos) {
            err = e.err;
            return false;
        }

        // ---- IF 组：条件已写入 code，这里补两路跳转 ----
        if (IsIfGroup(op)) {
            const int ft = e.plan.falseTarget[static_cast<size_t>(pc)];
            const bool enters = e.plan.falseEnters[static_cast<size_t>(pc)] != 0;
            e.out << "L" << pc << ": " << code.str() << " {\n"
                  << "  h->ifDepth++; /* 进真体 */\n"
                  << "} else {\n";
            if (enters) e.out << "  h->ifDepth++; /* 进 else 体 */\n";
            // 同 ELSE：ft >= n 表示扫描停在段尾（越过即结束），不能生成 goto
            if (ft < 0 || ft >= n) e.out << "  return LADDER_SEG_OK; /* 假分支落到段尾 */\n";
            else e.out << "  goto L" << ft << ";\n";
            e.out << "}\n";
            ++pc;
            continue;
        }

        e.Line(pc, code.str());
        ++pc;
    }

    (void)err;
    return true;
}

} // namespace

bool IrCWriter::Write(const std::vector<std::vector<IrOp>>& segments, const Options& opt,
                      NativePlan& plan, std::string& err) {
    plan = NativePlan();
    err.clear();

    const size_t segCount = segments.size();
    plan.segCompiled.assign(segCount, false);
    plan.segNativeOps.assign(segCount, 0);
    plan.segBridgeRanges.assign(segCount, 0);

    // ---- 第一遍：分析 + 收集槽表 ----
    // 只收集**原生 Op** 引用的名字。桥 Op 的名字不进槽表 —— 它们由解释器
    // 直接按 IrOp 里的原字符串解析；多收一份只会让"生成期槽表"与"运行期
    // 名字"两份数据多一个不同的机会。
    // 间接变量名单（直接地址 / AT 定位变量名 / VAR_ACCESS 访问名）：这类名字的
    // 存储不是槽数组里的一格（要么落在 %I/%Q/%M 字节映像上，要么本来就是另一个
    // 槽的别名），所以它们的访问必须留在宿主回调上。
    const std::set<std::string> indirectSet(opt.indirectVars.begin(), opt.indirectVars.end());

    std::map<std::string, int> slotOf;
    std::vector<std::string> slots;
    std::vector<SegPlan> plans(segCount);
    for (size_t s = 0; s < segCount; ++s) {
        plans[s] = AnalyzeSegment(segments[s]);
        plan.segNativeOps[s] = plans[s].nativeOps;
        plan.segBridgeRanges[s] = plans[s].bridgeRanges;
        plan.totalNativeOps += plans[s].nativeOps;
        plan.totalBridgeOps += plans[s].bridgeOps;
        for (size_t i = 0; i < segments[s].size(); ++i) {
            if (plans[s].isBridge[i]) continue;
            std::vector<std::string> names;
            CollectNames(segments[s][i], names);
            for (const std::string& nm : names) {
                if (slotOf.find(nm) == slotOf.end()) {
                    slotOf[nm] = static_cast<int>(slots.size());
                    slots.push_back(nm);
                }
            }
        }
    }
    plan.slotNames = slots;

    // 生成代码里实际使用的是**宿主存储的槽号**（宿主在编译前把每个名字换成
    // 它自己槽数组的下标），不是这里的顺序编号 —— 否则机器码寻址的数组与
    // 运行期真正持有的那块内存根本不是同一个。
    // 间接变量把槽号取负作为标记，于是生成代码的访问是统一形式 `RD_I(h, k)`：
    // "直连还是回调"由 k 的符号在编译期决定，不必为每个 Op 写两套发射。
    // 取 -(id+1) 而不是 -id：槽号 0 是合法下标，取负后仍是 0 就分不清了。
    plan.slotIds.resize(slots.size());
    plan.slotIndirect.resize(slots.size());
    for (size_t i = 0; i < slots.size(); ++i) {
        const bool ind = indirectSet.count(slots[i]) != 0 ||
                         ladderapp::IsDirectAddrText(slots[i]);
        int hostId = static_cast<int>(i);
        if (opt.slotId) hostId = opt.slotId(slots[i]);
        plan.slotIndirect[i] = ind;
        plan.slotIds[i] = ind ? -(hostId + 1) : hostId;
    }


    // ---- 第二遍：发射 ----
    std::ostringstream out;
    out << "/* 由 LadderApp irnative 生成：IR -> C99 -> 本机机器码。请勿手工修改。\n"
        << " * 本文件保持纯 ASCII：告警文本已按字节转义，编译器读取时不存在编码分歧。\n"
        << " */\n"
        << "#include \"ladderapp/irnative/LadderAbi.h\"\n"
        << "#include <math.h>\n"
        << "#include <stdint.h>\n\n"
        << "#if defined(_WIN32)\n"
        << "#define LADDER_EXPORT __declspec(dllexport)\n"
        << "#else\n"
        << "#define LADDER_EXPORT __attribute__((visibility(\"default\")))\n"
        << "#endif\n\n"
        // 变量访问的两个入口：k >= 0 直连槽数组（快路径），k < 0 表示间接变量、
        // 真槽号是 (-k-1)，走宿主回调（直接地址 / AT 名 / VAR_ACCESS 访问名）。
        // k 永远是编译期常量，所以这两个分支在编译后只剩一条。
        << "/* k >= 0: 直连槽数组；k < 0: 间接变量，槽号为 (-k-1)，走宿主回调。 */\n"
        // 保持 static inline、不强制展开：实测强制内联让编译涨 3~4 倍而执行
        // 毫无变化（这些函数自带 kind/强制位判定，展开等于把分支复制到每个
        // 调用点）。详见 LadderAbi.h 里那段结论。
        << "static inline int64_t RD_I(const LadderHost* h, int32_t k) {\n"
        << "  return k < 0 ? h->get_i(h->ctx, -k - 1) : LADDER_GET_I(h, k);\n"
        << "}\n"
        << "static inline double RD_R(const LadderHost* h, int32_t k) {\n"
        << "  return k < 0 ? h->get_r(h->ctx, -k - 1) : LADDER_GET_R(h, k);\n"
        << "}\n"
        << "static inline void WR_I(LadderHost* h, int32_t k, int64_t v) {\n"
        << "  if (k < 0) h->set_i(h->ctx, -k - 1, v); else LADDER_SET_I(h, k, v);\n"
        << "}\n"
        << "static inline void WR_R(LadderHost* h, int32_t k, double v) {\n"
        << "  if (k < 0) h->set_r(h->ctx, -k - 1, v); else LADDER_SET_R(h, k, v);\n"
        << "}\n"
        // 位访问一律走回调：某一位落在字节映像还是槽里只有宿主知道。
        // 但槽号同样要还原成宿主编号。
        << "static inline int32_t RD_BIT(const LadderHost* h, int32_t k, int64_t bit) {\n"
        << "  return h->get_bit(h->ctx, k < 0 ? -k - 1 : k, bit);\n"
        << "}\n"
        << "static inline void WR_BIT(LadderHost* h, int32_t k, int64_t bit, int32_t on) {\n"
        << "  h->set_bit(h->ctx, k < 0 ? -k - 1 : k, bit, on);\n"
        << "}\n\n"
        << "LADDER_EXPORT uint32_t ladder_abi_version(void) { return LADDER_ABI_VERSION; }\n"
        << "LADDER_EXPORT int32_t ladder_seg_count(void) { return " << segCount << "; }\n"
        << "LADDER_EXPORT int32_t ladder_slot_count(void) { return " << slots.size() << "; }\n\n";

    // 槽名表：宿主用它校验"生成期槽表 == 装载期槽表"（错配在装载期就报出来）
    out << "static const char* const kSlotNames[] = {\n";
    if (slots.empty()) {
        out << "  \"\"\n";
    } else {
        for (size_t i = 0; i < slots.size(); ++i) {
            out << "  " << EscapeCString(slots[i]) << (i + 1 == slots.size() ? "\n" : ",\n");
        }
    }
    out << "};\n"
        << "LADDER_EXPORT const char* ladder_slot_name(int32_t idx) {\n"
        << "  if (idx < 0 || idx >= " << slots.size() << ") return \"\";\n"
        << "  return kSlotNames[idx];\n"
        << "}\n\n";

    for (size_t s = 0; s < segCount; ++s) {
        const std::vector<IrOp>& ops = segments[s];
        out << "/* segment " << s << ": " << ops.size() << " ops, " << plans[s].nativeOps
            << " native, " << plans[s].bridgeOps << " bridged in " << plans[s].bridgeRanges
            << " range(s) */\n";

        if (!plans[s].substantive) {
            // 段内没有实质原生 Op（只有注释/跳转/结构边界）：生成的原生函数
            // 与解释器做的事完全一样却不省任何开销，反而多一次动态库调用。
            // 这种段不导出函数，宿主直接用解释器跑。
            plan.notes.push_back("段 " + std::to_string(s) + " 无实质原生 Op，回退解释器");
            continue;
        }

        out << "LADDER_EXPORT int32_t ladder_seg_" << s << "(LadderHost* h) {\n";
        Emitter e{ops, plans[s], slotOf, plan.slotIds, static_cast<int>(s), out};
        if (!EmitSegment(e, err)) return false;
        out << "  return LADDER_SEG_OK;\n"
            << "}\n\n";
        plan.segCompiled[s] = true;
    }

    plan.source = out.str();
    return true;
}

} // namespace native
} // namespace ladderapp
