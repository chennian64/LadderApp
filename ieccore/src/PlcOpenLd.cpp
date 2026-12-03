// IEC 61131-10 / PLCopen TC6 XML v2.01 —— LD 导入导出的实现。
// 结构/命名空间严格按 docs/refs/tc6_xml_v201.xsd（ldObjects/fbdObjects/commonObjects）。
#include "ladderapp/iec/PlcOpenLd.hpp"

#include <algorithm>
#include <cstdio>
#include <map>
#include <set>
#include <vector>

namespace ladderapp {
namespace {

using xml::Node;
using xml::Writer;
using nlohmann::json;

// ---- LD 元素类型码（镜像 third_party/ladder/ldmicro.h 的 ELEM_*；那些编号
// "留空不复用"，是稳定契约。ieccore 不依赖 Qt/第三方库，所以这里复刻一份常量，
// 只在 JSON 层面工作）----
enum {
    E_SERIES = 0x02, E_PARALLEL = 0x03, E_PADDING = 0x04, E_COMMENT = 0x05,
    E_CONTACTS = 0x10, E_COIL = 0x11, E_TON = 0x12, E_TOF = 0x13, E_RTO = 0x14,
    E_RES = 0x15, E_OSR = 0x16, E_OSF = 0x17, E_MOVE = 0x18,
    E_ADD = 0x19, E_SUB = 0x1a, E_MUL = 0x1b, E_DIV = 0x1c,
    E_EQU = 0x1d, E_NEQ = 0x1e, E_GRT = 0x1f, E_GEQ = 0x20, E_LES = 0x21, E_LEQ = 0x22,
    E_CTU = 0x23, E_CTD = 0x24, E_CTC = 0x25, E_SHORT = 0x26, E_OPEN = 0x27,
    E_SHIFT = 0x2d, E_LUT = 0x2e,
    E_SHL = 0x32, E_SHR = 0x33, E_ROL = 0x34, E_ROR = 0x35, E_AND = 0x36,
    E_OR = 0x37, E_XOR = 0x38, E_NOT = 0x39, E_NEG = 0x3a, E_MOD = 0x3b,
    E_RANGE = 0x3c, E_SERVO_MOVE = 0x3d, E_SERVO_HOME = 0x3e, E_SERVO_ENABLE = 0x3f,
    E_SERVO_JOG = 0x40, E_SERVO_STOP = 0x41, E_ST_CALL = 0x42, E_RS = 0x43,
    E_JMP = 0x44, E_LBL = 0x45, E_RET = 0x46,
    E_CONV = 0x47, E_EXEC = 0x48,
    E_PLACEHOLDER = 0x01,
};

std::string Num(double v) {
    char b[32];
    std::snprintf(b, sizeof b, "%.0f", v);
    return b;
}
// localId / refLocalId 属性值（xsd 里是 xsd:unsignedLong，必须纯十进制数字）
std::string LNum(long long v) { return std::to_string(v); }
std::string S(const json& j, const char* k) {
    const auto it = j.find(k);
    if (it == j.end() || it->is_null()) return {};
    if (it->is_string()) return it->get<std::string>();
    if (it->is_boolean()) return it->get<bool>() ? "1" : "0";
    if (it->is_number_integer()) return std::to_string(it->get<long long>());
    if (it->is_number()) return Num(it->get<double>());
    return {};
}
bool B(const json& j, const char* k) {
    const auto it = j.find(k);
    if (it == j.end()) return false;
    if (it->is_boolean()) return it->get<bool>();
    if (it->is_number()) return it->get<double>() != 0;
    return false;
}
int I(const json& j, const char* k, int d = 0) {
    const auto it = j.find(k);
    if (it == j.end() || !it->is_number()) return d;
    return it->get<int>();
}
const json& Obj(const json& j, const char* k) {
    static const json kNull = json::object();
    const auto it = j.find(k);
    return (it != j.end() && it->is_object()) ? *it : kNull;
}

// ---- 指令盒规格：严格镜像 third_party/ladder/draw.cpp 的 InsnBoxSpec ----
// （它是"画哪几个引脚/叫什么/实参取哪个字段"的唯一权威；ieccore 不链 Qt，
// 所以这里复刻一份。LD 侧一个快要改，两边都会错 —— 改引脚请同时改那边。）
// power 为真的引脚是**能量脚**：坐在梯级贯穿线上的那一行，输入侧第 0 个入脚、
// 输出侧第 0 个出脚。其余引脚是实参/数据脚，走 <expression>。
struct Pin {
    const char* name;   // PLCopen formalParameter
    bool out;           // false=输入侧（inputVariables），true=输出侧（outputVariables）
    bool power;         // 能量脚（行 0）
};
constexpr int MAX_BOX_EXTRA_INS = 4;   // 与 ldmicro.h 的同名常量一致（IN3..IN6）

const char* BoxKeyOf(int t) {
    switch (t) {
    case E_TON: case E_TOF: case E_RTO: return "Timer";
    case E_CTU: case E_CTD: case E_CTC: return "Counter";
    case E_RES: return "Reset";
    case E_RS: return "Rs";
    case E_OSR: case E_OSF: return "OneShot";
    case E_MOVE: return "Move";
    case E_CONV: return "Conv";
    case E_EXEC: return "Exec";
    case E_ADD: case E_SUB: case E_MUL: case E_DIV: case E_MOD:
    case E_SHL: case E_SHR: case E_ROL: case E_ROR:
    case E_AND: case E_OR: case E_XOR: case E_NOT: case E_NEG:
        return "Math";
    case E_EQU: case E_NEQ: case E_GRT: case E_GEQ: case E_LES: case E_LEQ: return "Cmp";
    case E_RANGE: return "Range";
    case E_SHIFT: return "ShiftRegister";
    case E_LUT: return "LookUpTable";
    case E_SERVO_MOVE: case E_SERVO_HOME: case E_SERVO_ENABLE: case E_SERVO_JOG:
    case E_SERVO_STOP: return "Servo";
    case E_ST_CALL: return "StCall";
    default: return "";
    }
}


std::vector<Pin> BoxPins(int t, const json& leaf) {
    const json& body = Obj(leaf, BoxKeyOf(t));
    const bool noEN = B(body, "NoEN");
    std::vector<Pin> ins, outs;
    switch (t) {
    case E_TON: case E_TOF: case E_RTO:
        ins = {{"IN", false, true}, {"PT", false, false}};
        outs = {{"Q", true, true}, {"ET", true, false}};
        break;
    case E_CTU: case E_CTD: case E_CTC:
        ins = {{(t == E_CTD) ? "CD" : "CU", false, true}, {"PV", false, false}};
        outs = {{"Q", true, true}, {"CV", true, false}};
        break;
    case E_EQU: case E_NEQ: case E_GRT: case E_GEQ: case E_LES: case E_LEQ:
        ins = {{noEN ? "EN" : "EN", false, true}, {"IN1", false, false}, {"IN2", false, false}};
        outs = {{"ENO", true, true}};
        break;
    case E_ADD: case E_SUB: case E_MUL: case E_DIV: case E_MOD:
    case E_SHL: case E_SHR: case E_ROL: case E_ROR:
    case E_AND: case E_OR: case E_XOR: case E_NOT: case E_NEG: {
        const bool extensible = (t == E_ADD || t == E_MUL || t == E_SHL ||
                                 t == E_SHR || t == E_AND || t == E_OR || t == E_XOR);
        int nEx = 0;
        if (extensible) {
            // body 是 const 引用：没有 ExtraIns 键时 operator[] 会直接断言
            // （nlohmann 的 const 版不看默认值），必须先查 contains
            if (body.contains("ExtraIns") && body["ExtraIns"].is_array())
                nEx = std::min<int>(static_cast<int>(body["ExtraIns"].size()),
                                    MAX_BOX_EXTRA_INS);
        }
        static const char* kExtra[] = {"IN3", "IN4", "IN5", "IN6"};
        ins = {{"EN", false, true}, {"IN1", false, false}, {"IN2", false, false}};
        for (int i = 0; i < nEx; ++i)
            ins.push_back({kExtra[i], false, false});
        outs = {{"ENO", true, true}, {"OUT", true, false}};
        break;
    }
    case E_RS:
        if (noEN) { ins = {{"SET", false, true}, {"RESET", false, false}}; }
        else      { ins = {{"EN", false, true}, {"SET", false, false}, {"RESET", false, false}}; }
        outs = noEN ? std::vector<Pin>{{"Q", true, true}}
                    : std::vector<Pin>{{"ENO", true, true}, {"Q", true, false}};
        break;
    case E_OSR: case E_OSF:
        ins = {{"CLK", false, true}};
        outs = {{"Q", true, true}};
        break;
    case E_MOVE:
        ins = {{"EN", false, true}, {"IN", false, false}};
        outs = {{"ENO", true, true}, {"OUT", true, false}};
        break;
    case E_CONV:
        ins = {{"EN", false, true}, {"IN", false, false}};
        outs = {{"ENO", true, true}, {"OUT", true, false}};
        break;
    case E_EXEC:
        ins = {{"EN", false, true}};
        outs = {{"ENO", true, true}};
        break;
    case E_RES:
        ins = {{"EN", false, true}, {"VAR", false, false}};
        outs = {{"ENO", true, true}};
        break;
    case E_SHIFT:
        ins = {{"EN", false, true}, {"REG", false, false}};
        outs = {{"ENO", true, true}};
        break;
    case E_LUT:
        ins = {{"EN", false, true}, {"IDX", false, false}};
        outs = {{"ENO", true, true}, {"OUT", true, false}};
        break;
    case E_RANGE:
        ins = {{"EN", false, true}, {"IN", false, false}, {"RNG", false, false}};
        outs = {{"ENO", true, true}};
        break;
    case E_SERVO_MOVE:
        ins = {{"EN", false, true}, {"AX", false, false}, {"P", false, false},
               {"V", false, false}, {"A", false, false}, {"D", false, false},
               {"ABS", false, false}};
        outs = {{"ENO", true, true}};
        break;
    case E_SERVO_JOG:
        ins = {{"EN", false, true}, {"AX", false, false}, {"V", false, false},
               {"A", false, false}, {"D", false, false}};
        outs = {{"ENO", true, true}};
        break;
    case E_SERVO_HOME: case E_SERVO_STOP:
        ins = {{"EN", false, true}, {"AX", false, false}};
        outs = {{"ENO", true, true}};
        break;
    case E_SERVO_ENABLE:
        ins = {{"EN", false, true}, {"AX", false, false}, {"STATE", false, false}};
        outs = {{"ENO", true, true}};
        break;
    case E_ST_CALL:
        // ST_CALL 的形参表住在被调 POU 的声明里（导出侧拿不到，也不该猜）：
        // 只标 EN/ENO 两个能量脚，实参映射整串走 addData（见 BoxExt）。
        ins = {{"EN", false, true}};
        outs = {{"ENO", true, true}};
        break;
    default:
        break;
    }
    (void)noEN;
    // 合并时保持"输入在前、输出在后"，并保证第 0 个入脚/第 0 个出脚就是能量脚
    std::vector<Pin> all = ins;
    all.insert(all.end(), outs.begin(), outs.end());
    return all;
}

// 读侧专用：盒的这个**输入**引脚是不是能量脚（行 0 那根功率入线）。
// 用在拓扑重建——block 的入线按 schema 藏在 inputVariables/variable 里，
// 只有功率入脚算能量边；数据入脚（喂操作数的并联支路）不算，否则并联喂
// 引脚会被误判成能量扇出、把盒在拓扑链里复制出多份。
// 注意与 BoxPins 的输入侧 power 标记保持一致；形状随 leaf 变的（E_RS 的
// noEN）按"有 EN"的默认形态判——读取发生在解析 addData 之前，且 noEN 只
// 影响 SET/RESET 谁是能量脚，两种形态下 EN 都是（或曾经是）能量入脚。
bool BlockPinIsPowerIn(int t, const std::string& name) {
    std::string n = name;
    for (char& ch : n)
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    switch (t) {
    case E_TON: case E_TOF: case E_RTO: return n == "IN";
    case E_CTU: case E_CTC: return n == "CU";
    case E_CTD: return n == "CD";
    case E_OSR: case E_OSF: return n == "CLK";
    case E_RS: return n == "EN" || n == "SET";
    default: return n == "EN";
    }
}

// 盒的 typeName（PLCopen <block typeName>）：标准内建块用 IEC/CODESYS 的名字，
// 本项目专有盒（SHIFT/LUT/RANGE/SERVO_*/CTC/RTO/RES/ST_CALL）沿用画布上的具名。
const char* BoxTypeName(int t) {
    switch (t) {
    case E_TON: return "TON";
    case E_TOF: return "TOF";
    case E_RTO: return "RTO";
    case E_RES: return "RES";
    case E_RS: return "RS";
    case E_OSR: return "R_TRIG";
    case E_OSF: return "F_TRIG";
    case E_MOVE: return "MOVE";
    case E_ADD: return "ADD";
    case E_SUB: return "SUB";
    case E_MUL: return "MUL";
    case E_DIV: return "DIV";
    case E_MOD: return "MOD";
    case E_SHL: return "SHL";
    case E_SHR: return "SHR";
    case E_ROL: return "ROL";
    case E_ROR: return "ROR";
    case E_AND: return "AND";
    case E_OR: return "OR";
    case E_XOR: return "XOR";
    case E_NOT: return "NOT";
    case E_NEG: return "NEG";
    case E_EQU: return "EQ";
    case E_NEQ: return "NE";
    case E_GRT: return "GT";
    case E_GEQ: return "GE";
    case E_LES: return "LT";
    case E_LEQ: return "LE";
    case E_CTU: return "CTU";
    case E_CTD: return "CTD";
    case E_CTC: return "CTUD";
    case E_SHIFT: return "SHIFT";
    case E_LUT: return "LUT";
    case E_RANGE: return "RANGE";
    case E_SERVO_MOVE: return "SERVO_MOVE";
    case E_SERVO_HOME: return "SERVO_HOME";
    case E_SERVO_ENABLE: return "SERVO_ENABLE";
    case E_SERVO_JOG: return "SERVO_JOG";
    case E_SERVO_STOP: return "SERVO_STOP";
    case E_EXEC: return "EXECUTE";
    default: return "";     // ST_CALL/CONV：typeName 由 EmitBlock 动态拼接
    }
}
int BoxTypeFromName(const std::string& n) {
    if (n == "TON") return E_TON;
    if (n == "TOF") return E_TOF;
    if (n == "RTO") return E_RTO;
    if (n == "RES") return E_RES;
    if (n == "RS") return E_RS;
    if (n == "R_TRIG" || n == "RTRIG" || n == "OSR") return E_OSR;
    if (n == "F_TRIG" || n == "FTRIG" || n == "OSF") return E_OSF;
    if (n == "MOVE") return E_MOVE;
    if (n == "ADD") return E_ADD;
    if (n == "SUB") return E_SUB;
    if (n == "MUL") return E_MUL;
    if (n == "DIV") return E_DIV;
    if (n == "MOD") return E_MOD;
    if (n == "SHL") return E_SHL;
    if (n == "SHR") return E_SHR;
    if (n == "ROL") return E_ROL;
    if (n == "ROR") return E_ROR;
    if (n == "AND") return E_AND;
    if (n == "OR") return E_OR;
    if (n == "XOR") return E_XOR;
    if (n == "NOT") return E_NOT;
    if (n == "NEG") return E_NEG;
    if (n == "EQ" || n == "EQU") return E_EQU;
    if (n == "NE" || n == "NEQ") return E_NEQ;
    if (n == "GT" || n == "GRT") return E_GRT;
    if (n == "GE" || n == "GEQ") return E_GEQ;
    if (n == "LT" || n == "LES") return E_LES;
    if (n == "LE" || n == "LEQ") return E_LEQ;
    if (n == "CTU") return E_CTU;
    if (n == "CTD") return E_CTD;
    if (n == "CTC" || n == "CTUD") return E_CTC;
    if (n == "SHIFT" || n == "SHIFT_REGISTER") return E_SHIFT;
    if (n == "LUT" || n == "LOOK_UP_TABLE") return E_LUT;
    if (n == "RANGE") return E_RANGE;
    if (n == "SERVO_MOVE") return E_SERVO_MOVE;
    if (n == "SERVO_HOME") return E_SERVO_HOME;
    if (n == "SERVO_ENABLE") return E_SERVO_ENABLE;
    if (n == "SERVO_JOG") return E_SERVO_JOG;
    if (n == "SERVO_STOP") return E_SERVO_STOP;
    if (n == "EXECUTE" || n == "EXEC") return E_EXEC;
    if (n == "CONV") return E_CONV;
    return -1;
}
bool IsBox(int t) {
    switch (t) {
    case E_CONTACTS: case E_COIL: case E_COMMENT: case E_JMP: case E_LBL:
    case E_RET: case E_OPEN: case E_SHORT: case E_PLACEHOLDER: case E_SERIES:
    case E_PARALLEL: case E_PADDING:
        return false;
    default:
        return true;
    }
}
// 能量终止元件：出线到此为止，下游没有 connectionPointOut 可接
bool IsSink(int t) { return t == E_JMP || t == E_RET; }

// 数据输出脚的**目标表达式**（Math/Move/LookUpTable 的 Dest —— intcode 拿它当
// 结果去向，是语义字段，必须往返）。能量输出脚（Q/ET/CV/ENO）的去向由连线表达，
// 叶片里没有对应字段，返回空串 = 这个脚只出线、不绑表达式。
// 空串还用于把这些脚与"有目标"的脚区分开：PLCopen 侧就用"有没有接
// <outVariable>"来表达同一个区别。
std::string OutPinText(int t, const json& leaf, const char* pin) {
    if (pin == nullptr) return {};
    const std::string p(pin);
    const json& body = Obj(leaf, BoxKeyOf(t));
    if (t == E_RS && p == "Q") return S(body, "Q");
    if (p != "OUT") return {};
    switch (t) {
    case E_MOVE: return S(body, "Dest");
    case E_CONV: return S(body, "Out");
    case E_ADD: case E_SUB: case E_MUL: case E_DIV: case E_MOD:
    case E_SHL: case E_SHR: case E_ROL: case E_ROR:
    case E_AND: case E_OR: case E_XOR: case E_NOT: case E_NEG:
        return S(body, "Dest");
    case E_LUT: return S(body, "Dest");
    default: return {};
    }
}
// 反过来：哪些盒的 OUT/Q 脚吃 <outVariable> 的表达式写回目标字段。
bool BoxTakesDest(int t) {
    switch (t) {
    case E_MOVE:
    case E_CONV:
    case E_RS:
    case E_ADD: case E_SUB: case E_MUL: case E_DIV: case E_MOD:
    case E_SHL: case E_SHR: case E_ROL: case E_ROR:
    case E_AND: case E_OR: case E_XOR: case E_NOT: case E_NEG:
    case E_LUT:
        return true;
    default: return false;
    }
}

std::string Str(const json& j) {
    if (j.is_string()) return j.get<std::string>();
    if (j.is_boolean()) return j.get<bool>() ? "1" : "0";
    if (j.is_number_integer()) return std::to_string(j.get<long long>());
    if (j.is_number()) return Num(j.get<double>());
    return {};
}
// 输入引脚 i（0 = 能量脚）的实参文本。i<=0 恒返回空（能量脚走 <connection>）。
std::string PinText(int t, const json& leaf, int i) {
    if (i <= 0) return {};
    const json& body = Obj(leaf, BoxKeyOf(t));
    switch (t) {
    case E_TON: case E_TOF: case E_RTO: return i == 1 ? S(body, "Delay") : std::string();
    case E_CTU: case E_CTD: case E_CTC: return i == 1 ? S(body, "Max") : std::string();
    case E_EQU: case E_NEQ: case E_GRT: case E_GEQ: case E_LES: case E_LEQ:
        return i == 1 ? S(body, "Op1") : (i == 2 ? S(body, "Op2") : std::string());
    case E_ADD: case E_SUB: case E_MUL: case E_DIV: case E_MOD:
    case E_SHL: case E_SHR: case E_ROL: case E_ROR:
    case E_AND: case E_OR: case E_XOR: case E_NOT: case E_NEG: {
        if (i == 1) return S(body, "Op1");
        if (i == 2) return S(body, "Op2");
        if (body.contains("ExtraIns") && body["ExtraIns"].is_array()) {
            const json& ex = body["ExtraIns"];
            if (i >= 3 && i - 3 < static_cast<int>(ex.size())) return Str(ex[i - 3]);
        }
        return {};
    }
    case E_RS: {
        const bool noEN = B(body, "NoEN");
        if (noEN) return (i == 1) ? S(body, "Reset") : std::string();
        if (i == 1) return S(body, "Set");
        if (i == 2) return S(body, "Reset");
        return {};
    }
    case E_MOVE: return i == 1 ? S(body, "Src") : std::string();
    case E_CONV: return i == 1 ? S(body, "In") : std::string();
    case E_RES:  return i == 1 ? S(body, "Name") : std::string();
    case E_SHIFT: {
        if (i != 1) return {};
        const std::string nm = S(body, "Name");
        if (nm.empty()) return {};
        const int st = I(body, "Stages", 0);
        return nm + "[0.." + std::to_string(st > 0 ? st - 1 : 0) + "]";
    }
    case E_LUT:  return i == 1 ? S(body, "Index") : std::string();
    case E_RANGE: {
        if (i == 1) {
            const std::string op = S(body, "Op"), base = S(body, "Base");
            return (base.empty() || base == "0") ? op : (op + " - " + base);
        }
        if (i == 2) return S(body, "Min") + "~" + S(body, "Max");
        return {};
    }
    case E_SERVO_MOVE:
        switch (i) {
        case 1: return S(body, "Axis");
        case 2: return S(body, "Position");
        case 3: return S(body, "Speed");
        case 4: return S(body, "Acc");
        case 5: return S(body, "Dec");
        case 6: return S(body, "Abs");
        default: return {};
        }
    case E_SERVO_JOG:
        switch (i) {
        case 1: return S(body, "Axis");
        case 2: return S(body, "Speed");
        case 3: return S(body, "Acc");
        case 4: return S(body, "Dec");
        default: return {};
        }
    case E_SERVO_HOME: case E_SERVO_STOP: return i == 1 ? S(body, "Axis") : std::string();
    case E_SERVO_ENABLE:
        switch (i) {
        case 1: return S(body, "Axis");
        case 2: return S(body, "Abs");
        default: return {};
        }
    default: return {};
    }
}

// 该盒的"本项目专有开关 / 无标准表示的实参"：整包 JSON 里除标准引脚外的字段，
// 走 <addData> 厂商扩展点（handleUnknown="discard"，别的工具整块忽略）。
json BoxExt(int t, const json& leaf, const std::vector<std::string>& fedPins) {
    json e = json::object();
    const json& body = Obj(leaf, BoxKeyOf(t));
    if (B(body, "NoEN")) e["NoEN"] = true;
    if (B(body, "FoldExtra")) e["FoldExtra"] = true;
    if (B(body, "EditAsString")) e["EditAsString"] = true;
    if (body.contains("ExtraIns") && body["ExtraIns"].is_array() && !body["ExtraIns"].empty())
        e["ExtraIns"] = body["ExtraIns"];
    if (body.contains("Vals") && body["Vals"].is_array() && !body["Vals"].empty())
        e["Vals"] = body["Vals"];
    if (body.contains("OutPin") && !S(body, "OutPin").empty())
        e["OutPin"] = S(body, "OutPin");
    if (body.contains("HideUnused") && B(body, "HideUnused")) e["HideUnused"] = true;
    if (t == E_ST_CALL) {
        if (body.contains("Mapping") && !S(body, "Mapping").empty())
            e["Mapping"] = S(body, "Mapping");
    } else if (t == E_SHIFT) {
        if (body.contains("Stages")) e["Stages"] = I(body, "Stages", 0);
    } else if (t == E_CONV) {
        if (!S(body, "Src").empty()) e["ConvSrc"] = S(body, "Src");
        if (!S(body, "Dst").empty()) e["ConvDst"] = S(body, "Dst");
    } else if (t == E_EXEC) {
        if (body.contains("Code")) e["Code"] = S(body, "Code");
    }
    // RS 无 EN 摆法：SET 既是能量脚又可能留有实参文本，实参没处放，记进扩展；
    // Q 在 noEN=1 时也是能量出脚（不发 outVariable），同时在扩展中保留以便无损往返。
    if (t == E_RS) {
        if (B(body, "NoEN") && !S(body, "Set").empty())
            e["SetText"] = S(body, "Set");
        if (!S(body, "Q").empty())
            e["Q"] = S(body, "Q");
    }
    // 被支路喂着的引脚：实参字段是空的，记下"这个引脚是连线喂的"
    if (!fedPins.empty()) e["FedPins"] = fedPins;
    (void)t;
    return e;
}

// 元素级 <addData>：本项目专有开关（标准读者整块忽略）
void WriteElemExt(Writer& w, const json& ext) {
    if (ext.empty()) return;
    w.Open("addData");
    w.Open("data", {{"name", "ladderapp-ld-elem"}, {"handleUnknown", "discard"}});
    w.Cdata(ext.dump());
    w.Close();
    w.Close();
}

const json& Arr(const json& j, const char* k) {
    static const json kNull = json::array();
    const auto it = j.find(k);
    return (it != j.end() && it->is_array()) ? *it : kNull;
}

constexpr int POS_WIDTH = 17;    // 栅格列宽（ldmicro.h 的 POS_WIDTH）
constexpr int POS_HEIGHT = 3;    // 栅格行高（ldmicro.h 的 POS_HEIGHT）
constexpr int FONT_WIDTH = 8;    // 字宽（ldmicro.h 的 FONT_WIDTH）

// 导出的"能量前沿"：可作电源的元素 localId；该元素是盒时再带出它哪个输出脚。
// pin 空 = 该元素的原生单输出（contact/coil/导轨），非空 = 盒的某个 VAR_OUTPUT。
struct Src {
    long long id = 0;
    std::string pin;
};

struct Ctx {
    Writer& w;
    PlcOpenResult& res;
    long long next = 1;
};

struct EmitOut {
    std::vector<Src> outs;   // 本子树的输出（可为空：断开/终止）
    int cols = 0;            // 占列数
    int rows = 0;            // 占行数
    json skel;               // 结构骨架（厂商扩展用，见 PlcOpenLd.hpp 口径）
};

void WritePos(Writer& w, int col, int row, const char* tag) {
    w.Leaf(tag, {{"x", Num(static_cast<double>(col) * POS_WIDTH)},
                 {"y", Num(static_cast<double>(row) * POS_HEIGHT)}});
}

// <connectionPointIn> 里的一到多个 <connection refLocalId>（多个 = 并联汇合）
void WriteIn(Writer& w, const std::vector<Src>& src) {
    if (src.empty()) return;
    w.Open("connectionPointIn");
    for (const Src& s : src) {
        std::vector<std::pair<std::string, std::string>> a{{"refLocalId", LNum(s.id)}};
        if (!s.pin.empty()) a.push_back({"formalParameter", s.pin});
        w.Leaf("connection", a);
    }
    w.Close();
}

constexpr const char* XHTML_NS = "http://www.w3.org/1999/xhtml";
// ppx:formattedText：恰一个 xhtml 命名空间的子元素，正文走 CDATA。
// 用 <xhtml:p>（真正落在 xhtml 命名空间）而不是裸 <xhtml> —— 后者落在
// <project> 的默认命名空间里，schema 的 formattedText 不收。
void WriteFormatted(Writer& w, const char* tag, const std::string& text) {
    w.Open(tag);
    w.Open("xhtml:p", {{"xmlns:xhtml", XHTML_NS}});
    w.Cdata(text);
    w.Close();
    w.Close();
}

// ---- 叶子元件 ----
EmitOut EmitLeaf(Ctx& c, const json& leaf, const std::vector<Src>& src, int col, int row) {
    EmitOut out;
    const int t = I(leaf, "Type", 0);
    const long long idBefore = c.next;
    json elemExt = json::object();
    if (B(leaf, "Breakpoint")) elemExt["Breakpoint"] = true;
    if (B(leaf, "BreakpointOff")) elemExt["BreakpointOff"] = true;

    switch (t) {
    case E_CONTACTS: {
        const json& ct = Obj(leaf, "Contacts");
        const long long id = c.next++;
        std::vector<std::pair<std::string, std::string>> attrs{{"localId", LNum(id)}};
        if (B(ct, "Negated")) attrs.push_back({"negated", "true"});
        if (B(ct, "Rising")) attrs.push_back({"edge", "rising"});
        else if (B(ct, "Falling")) attrs.push_back({"edge", "falling"});
        c.w.Open("contact", attrs);
        WritePos(c.w, col, row, "position");
        WriteIn(c.w, src);
        c.w.Leaf("connectionPointOut");
        c.w.Leaf("variable", S(ct, "Name"));
        WriteElemExt(c.w, elemExt);
        c.w.Close();
        out.outs = {{id, ""}};
        break;
    }
    case E_COIL: {
        const json& cl = Obj(leaf, "Coil");
        const long long id = c.next++;
        std::vector<std::pair<std::string, std::string>> attrs{{"localId", LNum(id)}};
        if (B(cl, "Negated")) attrs.push_back({"negated", "true"});
        if (B(cl, "Rising")) attrs.push_back({"edge", "rising"});
        else if (B(cl, "Falling")) attrs.push_back({"edge", "falling"});
        if (B(cl, "SetOnly")) attrs.push_back({"storage", "set"});
        else if (B(cl, "ResetOnly")) attrs.push_back({"storage", "reset"});
        c.w.Open("coil", attrs);
        WritePos(c.w, col, row, "position");
        WriteIn(c.w, src);
        // 本模型的梯级里线圈后面还可以接元件，所以恒给出线点
        c.w.Leaf("connectionPointOut");
        c.w.Leaf("variable", S(cl, "Name"));
        WriteElemExt(c.w, elemExt);
        c.w.Close();
        out.outs = {{id, ""}};
        break;
    }
    case E_JMP: {
        const json& jm = Obj(leaf, "Jmp");
        const long long id = c.next++;
        c.w.Open("jump", {{"localId", LNum(id)}, {"label", S(jm, "Name")}});
        WritePos(c.w, col, row, "position");
        WriteIn(c.w, src);
        WriteElemExt(c.w, elemExt);
        c.w.Close();
        break;   // jump 是能量终止：out.outs 保持空
    }
    case E_LBL: {
        const json& jm = Obj(leaf, "Jmp");
        const long long id = c.next++;
        c.w.Open("label", {{"localId", LNum(id)}, {"label", S(jm, "Name")}});
        WritePos(c.w, col, row, "position");
        WriteElemExt(c.w, elemExt);
        c.w.Close();
        out.outs = src;   // 标签不参与能量流：直通
        break;
    }
    case E_RET: {
        const long long id = c.next++;
        c.w.Open("return", {{"localId", LNum(id)}});
        WritePos(c.w, col, row, "position");
        WriteIn(c.w, src);
        WriteElemExt(c.w, elemExt);
        c.w.Close();
        break;   // 终止
    }
    case E_COMMENT: {
        // 注释：schema 的 comment 没有连接点，也不参与能量流（intcode 直接跳过）
        const json& cm = Obj(leaf, "Comment");
        const std::string txt = S(cm, "Str");
        const long long id = c.next++;
        std::size_t maxLine = 0, nl = 0;
        {
            std::size_t cur = 0;
            for (char ch : txt) {
                if (ch == '\n') { maxLine = std::max(maxLine, cur); cur = 0; ++nl; }
                else ++cur;
            }
            maxLine = std::max(maxLine, cur);
        }
        c.w.Open("comment", {{"localId", LNum(id)},
                             {"height", Num(static_cast<double>(1 + nl) * POS_HEIGHT)},
                             {"width", Num(static_cast<double>(maxLine) * FONT_WIDTH + 8)}});
        WritePos(c.w, col, row, "position");
        WriteFormatted(c.w, "content", txt);
        WriteElemExt(c.w, elemExt);
        c.w.Close();
        out.outs = src;
        break;
    }
    case E_OPEN:
        // 空位断开（intcode 发 INT_CLEAR_BIT）。PLCopen 没有"常断"图元，落成
        // commonObjects 的 <error>（规范给"导入方解释不了的图元"留的位置），
        // 读侧认得 content="OPEN" 就还原成 E_OPEN。断线靠"不往下传"表达。
        {
            const long long id = c.next++;
            c.w.Open("error", {{"localId", LNum(id)}, {"height", Num(POS_HEIGHT)},
                              {"width", Num(POS_WIDTH)}});
            WritePos(c.w, col, row, "position");
            WriteFormatted(c.w, "content", "OPEN");
            WriteElemExt(c.w, elemExt);
            c.w.Close();
        }
        break;   // out.outs 保持空 = 断开
    default:
        if (t == E_SHORT || t == E_PLACEHOLDER) {
            // 短接/占位：纯导线，不产生图元，能量直通
            out.outs = src;
            if (t == E_PLACEHOLDER)
                c.res.warnings.push_back("梯级里有空位（占位）元件：它编不出码，"
                                         "PLCopen 也无对应图元，已按直通导线导出");
            break;
        }
        if (t == E_PADDING) { out.outs = src; break; }
        c.res.warnings.push_back("LD 元件类型 " + std::to_string(t) +
                                 " 无法映射到 PLCopen 图元，该元件未导出");
        break;
    }
    out.cols = (t == E_SHORT || t == E_PLACEHOLDER || t == E_PADDING) ? 0 : 1;
    out.rows = out.cols;
    // 骨架：本趟分配过 localId 的元件记 [类型, localId]；导线类只记 [类型]
    out.skel = json::array({t});
    if (c.next > idBefore) out.skel.push_back(c.next - 1);
    return out;
}

// ---- 指令盒 ----
// feeds 非空 = 这是一个"喂养并联"：支路的输出要接到盒的操作数引脚上。
EmitOut EmitBlock(Ctx& c, const json& leaf, const std::vector<Src>& src, int col, int row,
                  const std::map<std::string, std::vector<Src>>* feeds) {
    EmitOut out;
    const int t = I(leaf, "Type", 0);
    const json& body = Obj(leaf, BoxKeyOf(t));
    const long long id = c.next++;
    const std::vector<Pin> pins = BoxPins(t, leaf);

    std::string typeName = BoxTypeName(t);
    std::string instName;
    if (t == E_ST_CALL) {
        typeName = S(body, "Pou");
        instName = S(body, "Instance");
        if (typeName.empty()) {
            c.res.warnings.push_back("ST 调用盒没有指定被调 POU（StCall.Pou），未导出");
            return out;
        }
    } else if (t == E_CONV) {
        const std::string cs = S(body, "Src"), cd = S(body, "Dst");
        typeName = (!cs.empty() && !cd.empty()) ? (cs + "_TO_" + cd) : "CONV";
    } else {
        instName = S(body, "Name");
    }
    if (typeName.empty()) {
        c.res.warnings.push_back("LD 指令盒类型 " + std::to_string(t) +
                                 " 没有标准名字，未导出");
        return out;
    }

    std::vector<std::pair<std::string, std::string>> attrs{{"localId", LNum(id)},
                                                           {"typeName", typeName}};
    if (!instName.empty()) attrs.push_back({"instanceName", instName});
    c.w.Open("block", attrs);
    WritePos(c.w, col, row, "position");

    std::vector<std::string> fedPins;
    // 有目标表达式的数据输出脚：块之后要另起一个 <outVariable>（见块尾）
    std::vector<std::pair<std::string, std::string>> dataOuts;
    auto emitCons = [&](const std::vector<Src>& list) {
        for (const Src& s : list) {
            std::vector<std::pair<std::string, std::string>> a{{"refLocalId", LNum(s.id)}};
            if (!s.pin.empty()) a.push_back({"formalParameter", s.pin});
            c.w.Leaf("connection", a);
        }
    };

    // ---- inputVariables（schema 里必填，即便一个引脚也没有也要空元素）----
    c.w.Open("inputVariables");
    int inIdx = 0;
    for (const Pin& p : pins) {
        if (p.out) continue;
        c.w.Open("variable", {{"formalParameter", p.name}});
        c.w.Open("connectionPointIn");
        if (p.power) {
            emitCons(src);
            if (feeds != nullptr) {
                const auto it = feeds->find(p.name);
                if (it != feeds->end() && !it->second.empty()) {
                    fedPins.push_back(p.name);
                    emitCons(it->second);
                }
            }
        } else {
            const std::string txt = PinText(t, leaf, inIdx);
            bool emittedFeed = false;
            if (feeds != nullptr) {
                const auto it = feeds->find(p.name);
                if (it != feeds->end()) {
                    fedPins.push_back(p.name);
                    if (!it->second.empty()) {
                        emitCons(it->second);
                        emittedFeed = true;
                    }
                }
            }
            if (!emittedFeed && !txt.empty()) c.w.Leaf("expression", txt);
        }
        c.w.Close();   // connectionPointIn
        c.w.Close();   // variable
        ++inIdx;
    }
    c.w.Close();   // inputVariables

    // ---- inOutVariables / outputVariables（两个都是 schema 必填）----
    c.w.Open("inOutVariables");
    c.w.Close();
    c.w.Open("outputVariables");
    std::string powerOutPin;
    int outIdx = 0;
    for (const Pin& p : pins) {
        if (!p.out) continue;
        c.w.Open("variable", {{"formalParameter", p.name}});
        if (p.power) {
            c.w.Leaf("connectionPointOut");
            powerOutPin = p.name;
        } else {
            // 数据输出脚（OUT）：如果叶片里记了目标表达式，schema 的规范写法是
            // "块的 OUT 脚连一个 <outVariable>，表达式写目标"（与 FBD 的 out 节点
            // 同一范式），在 block 之后另起一个图元。见块循环之后。
            const std::string dest = OutPinText(t, leaf, p.name);
            c.w.Leaf("connectionPointOut");   // OUT 脚只出线，目标靠接线指向它
            if (!dest.empty()) dataOuts.push_back({p.name, dest});
        }
        c.w.Close();
        ++outIdx;
    }
    c.w.Close();

    json ext = BoxExt(t, leaf, fedPins);
    json elemExt = json::object();
    if (B(leaf, "Breakpoint")) elemExt["Breakpoint"] = true;
    if (B(leaf, "BreakpointOff")) elemExt["BreakpointOff"] = true;
    for (auto it = elemExt.begin(); it != elemExt.end(); ++it) ext[it.key()] = it.value();
    WriteElemExt(c.w, ext);
    c.w.Close();   // block

    // ---- 数据输出脚的目标：<outVariable>（schema 的规范赋值写法）----
    // 顺序与 fbdObjects 的 outVariable 一致：position, connectionPointIn,
    // expression, addData。它是纯数据旁路（不占能量列），但还是要排一列位置，
    // 免得与相邻图元重叠。
    for (const auto& d : dataOuts) {
        const long long vid = c.next++;
        c.w.Open("outVariable", {{"localId", LNum(vid)}});
        WritePos(c.w, col + 1, row, "position");
        c.w.Open("connectionPointIn");
        c.w.Leaf("connection", {{"refLocalId", LNum(id)}, {"formalParameter", d.first}});
        c.w.Close();
        c.w.Leaf("expression", d.second);
        c.w.Close();   // outVariable
    }

    out.outs.push_back({id, powerOutPin});
    out.cols = dataOuts.empty() ? 2 : 3;
    out.rows = std::max(1, std::max(inIdx, outIdx));
    out.skel = json::array({t, id});
    return out;
}

// ---- 树 -> 网表 ----
EmitOut EmitNode(Ctx& c, const json& node, const std::vector<Src>& src, int col, int row) {
    EmitOut out;
    const int t = I(node, "Type", 0);
    // 容器走下面的递归；指令盒（TON/MOVE/ADD/...）有自己的引脚表与 <block> 落法；
    // 其余（触点/线圈/跳转/注释/导线）是叶子。
    if (t != E_SERIES && t != E_PARALLEL) {
        if (IsBox(t)) return EmitBlock(c, node, src, col, row, nullptr);
        return EmitLeaf(c, node, src, col, row);
    }

    const json& leafs = Arr(node, "Leafs");
    // 骨架的并联项恒为 [类型, Feed槽, 子骨架...]：Feed 槽对**每个**并联都写
    // （无喂养写空数组）。少了这条规则，无喂养并联的 skel[1] 就是第一个子骨架，
    // 读侧无法区分"这是 Feed"还是"这是子骨架"。
    json feedSlot = (node.contains("Feed") && node["Feed"].is_array()) ? node["Feed"]
                                                                      : json::array();
    json sk = json::array({t, feedSlot});
    std::vector<json> childSkels(leafs.size());

    if (t == E_SERIES) {
        std::vector<Src> cur = src;
        int ccol = col;
        int rows = 1;
        for (std::size_t k = 0; k < leafs.size(); ++k) {
            EmitOut cr = EmitNode(c, leafs[k], cur, ccol, row);
            cur = cr.outs;
            ccol += cr.cols;
            rows = std::max(rows, cr.rows);
            childSkels[k] = cr.skel;
        }
        out.outs = cur;
        out.cols = ccol - col;
        out.rows = rows;
    } else {
        // 并联：先找"被喂养的盒"（并联成员里最后一个盒）。并联带 Feed 记录时，
        // 各条支路的输出喂它的操作数引脚，而不是汇进并联功率输出。
        const json& feed = Arr(node, "Feed");
        int boxIdx = -1;
        for (int i = static_cast<int>(leafs.size()) - 1; i >= 0; --i)
            if (IsBox(I(leafs[i], "Type", 0))) { boxIdx = i; break; }
        const bool fed = (boxIdx >= 0 && !feed.empty());

        std::map<std::string, std::vector<Src>> feeds;
        std::vector<Src> power;
        int maxCols = 0;
        int rrow = row;
        for (std::size_t k = 0; k < leafs.size(); ++k) {
            if (fed && static_cast<int>(k) == boxIdx) { rrow += 1; continue; }
            EmitOut br = EmitNode(c, leafs[k], src, col, rrow);
            childSkels[k] = br.skel;
            maxCols = std::max(maxCols, br.cols);
            if (fed && k < feed.size() && !S(feed[k], "Pin").empty())
                feeds[S(feed[k], "Pin")].insert(feeds[S(feed[k], "Pin")].end(),
                                                br.outs.begin(), br.outs.end());
            else
                power.insert(power.end(), br.outs.begin(), br.outs.end());
            rrow += std::max(1, br.rows);
        }
        if (!fed) {
            // 非喂养并联（无盒或有盒但不喂养）：循环内已导出全部支路，合并输出给后继
            out.outs = power;
        } else {
            // 喂养并联：盒的功率入线取自并联入线（支路只喂引脚）
            EmitOut bo = EmitBlock(c, leafs[boxIdx], src, col + maxCols, row, &feeds);
            childSkels[boxIdx] = bo.skel;
            maxCols += bo.cols;
            out.outs = bo.outs;
            // 未登记的支路输出没人接：它们本应喂某个引脚，说明 Feed 记录不全
            for (std::size_t k = 0; k < leafs.size(); ++k) {
                if (static_cast<int>(k) == boxIdx) continue;
                if (k >= feed.size() || S(feed[k], "Pin").empty())
                    c.res.warnings.push_back(
                        "并联支路没有对应的引脚喂送记录（Feed 缺项），"
                        "该支路与下游的连接已丢失");
            }
        }
        out.cols = maxCols;
        out.rows = std::max(1, rrow - row);
    }
    for (const json& s : childSkels)
        if (!s.is_null()) sk.push_back(s);
    out.skel = sk;
    return out;
}

// 写 <LD>（及其后 body 级 <addData> 厂商扩展 —— schema 的 <LD> 自身不允许
// addData，而 <body> 在 choice 之后允许，所以扩展挂在 body 上）。

}  // namespace（导出侧 helper 到此为止；下面是公开入口）
void WriteLdBody(Writer& w, const json& ladder, PlcOpenResult& res) {
    w.Open("LD");
    Ctx c{w, res, 1};
    json meta = ladder.is_object() ? ladder : json::object();
    meta.erase("Program");
    json rungs = json::array();
    const json& prog = Arr(ladder, "Program");
    if (prog.empty())
        res.warnings.push_back("LD POU 的 ladder 数据里没有梯级（Program 为空），"
                               "已导出空的 <LD>");
    int row = 0;
    int rungNo = 0;
    for (const json& rung : prog) {
        const int rungIdx = rungNo++;
        json rext = json::object();
        if (rung.is_object()) {
            json rmeta = rung;
            rmeta.erase("Leafs");
            rmeta.erase("Type");
            if (!rmeta.empty()) rext["meta"] = rmeta;
        }
        const long long lid = c.next++;
        w.Open("leftPowerRail", {{"localId", LNum(lid)}});
        WritePos(w, 0, row, "position");
        w.Leaf("connectionPointOut", {{"formalParameter", "0"}});
        w.Close();
        int col = 1;
        const EmitOut r = EmitNode(c, rung, std::vector<Src>{{lid, ""}}, col, row);
        rext["tree"] = r.skel;
        const long long rid = c.next++;
        w.Open("rightPowerRail", {{"localId", LNum(rid)}});
        WritePos(w, col, row, "position");
        if (!r.outs.empty()) {
            w.Open("connectionPointIn");
            for (const Src& s : r.outs) {
                std::vector<std::pair<std::string, std::string>> a{{"refLocalId", LNum(s.id)}};
                if (!s.pin.empty()) a.push_back({"formalParameter", s.pin});
                w.Leaf("connection", a);
            }
            w.Close();
        } else {
            res.warnings.push_back("第 " + std::to_string(rungIdx + 1) +
                                   " 条梯级没有输出接到右电源轨（空梯级或中途断开），"
                                   "右导轨未接线");
        }
        w.Close();   // rightPowerRail
        rungs.push_back(rext);
        row += std::max(1, r.rows) + 1;
    }
    w.Close();   // LD

    json ext = json::object();
    if (!meta.empty()) ext["meta"] = meta;
    if (!rungs.empty()) ext["rungs"] = rungs;
    if (!ext.empty()) {
        w.Open("addData");
        w.Open("data", {{"name", "ladderapp-ld-ext"}, {"handleUnknown", "discard"}});
        w.Cdata(ext.dump());
        w.Close();
        w.Close();
    }
}



// ===========================================================================
// 导入
// ===========================================================================
// LD 图元收集结果。id 是 <connection refLocalId> 引用用的整型 localId。
struct El {
    std::string tag;
    long long id = 0;
    const Node* n = nullptr;
    std::vector<long long> inRefs;      // connectionPointIn 里的 refLocalId（按序）
    std::vector<std::string> inFormal;  // 同序的 formalParameter（源是盒时用来认输出脚）
    std::vector<std::pair<std::string, std::string>> pinConn;  // (引脚名, refLocalId)
};

bool ParseLL(const std::string& s, long long& out) {
    try {
        std::size_t p = 0;
        out = std::stoll(s, &p);
        return p == s.size();
    } catch (const std::exception&) {
        return false;
    }
}

std::string Lower(std::string s) {
    for (char& ch : s)
        if (ch >= 'A' && ch <= 'Z') ch = static_cast<char>(ch - 'A' + 'a');
    return s;
}

void CollectIn(const Node& el, El& e) {
    // 只收功率入线的 refLocalId。block 的入线按 schema 藏在
    // inputVariables/variable/connectionPointIn 里（block 没有顶层
    // connectionPointIn），且其中只有能量脚的连线是能量边——数据入脚
    // （并联支路喂操作数）必须排除，理由见 BlockPinIsPowerIn 的注释。
    auto scanConns = [&](const Node& cp) {
        for (const Node* c : cp.Children("connection")) {
            long long r = 0;
            const std::string ref = c->Attr("refLocalId");
            if (!ParseLL(ref, r)) continue;
            e.inRefs.push_back(r);
            e.inFormal.push_back(c->Attr("formalParameter"));
        }
    };
    for (const Node* cp : el.Children("connectionPointIn")) scanConns(*cp);
    if (el.name != "block") return;
    const Node* iv = el.Child("inputVariables");
    if (iv == nullptr) return;
    int t = BoxTypeFromName(el.Attr("typeName"));
    if (t < 0) t = E_ST_CALL;   // 第三方 POU 调用盒：只有 EN 是能量脚
    for (const Node* v : iv->Children("variable")) {
        const Node* cp = v->Child("connectionPointIn");
        if (cp == nullptr) continue;
        if (!BlockPinIsPowerIn(t, v->Attr("formalParameter"))) continue;
        scanConns(*cp);
    }
}

// 读 formattedText（<xhtml:p> 或老写法/第三方的裸 <xhtml>）
std::string ReadFmtText(const Node& parent) {
    const Node* x = parent.Child("xhtml:p");
    if (x == nullptr) x = parent.Child("xhtml");
    return x != nullptr ? x->text : parent.text;
}

bool ReadElemExt(const Node& el, json& out) {
    const Node* ad = el.Child("addData");
    if (ad == nullptr) return false;
    for (const Node* d : ad->Children("data"))
        if (d->Attr("name") == "ladderapp-ld-elem") {
            try {
                out = json::parse(d->text);
                return out.is_object();
            } catch (const json::exception&) { return false; }
        }
    return false;
}

// 引脚名 -> 操作数字段。返回 false = 这个引脚没有可存的实参（能量脚/数据输出）。
// 调用方给的 pin 可能已经 Lower() 过（导入侧读 formalParameter 时统一小写），
// 所以这里自己再归一成大写 —— 不然 "PT"/"IN1"/... 全都匹配不上，实参静默全丢。
bool SetBoxPin(int t, json& body, std::string pin, const std::string& text) {
    if (text.empty()) return false;
    for (char& ch : pin)
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
    switch (t) {
    case E_TON: case E_TOF: case E_RTO:
        if (pin == "PT") { body["Delay"] = text; return true; } return false;
    case E_CTU: case E_CTD: case E_CTC:
        if (pin == "PV") { body["Max"] = text; return true; } return false;
    case E_EQU: case E_NEQ: case E_GRT: case E_GEQ: case E_LES: case E_LEQ:
        if (pin == "IN1") { body["Op1"] = text; return true; }
        if (pin == "IN2") { body["Op2"] = text; return true; }
        return false;
    case E_ADD: case E_SUB: case E_MUL: case E_DIV: case E_MOD:
    case E_SHL: case E_SHR: case E_ROL: case E_ROR:
    case E_AND: case E_OR: case E_XOR: case E_NOT: case E_NEG:
        if (pin == "IN1") { body["Op1"] = text; return true; }
        if (pin == "IN2") { body["Op2"] = text; return true; }
        if (pin.size() == 3 && pin[0] == 'I' && pin[1] == 'N' &&
            pin[2] >= '3' && pin[2] <= '6') {
            // IN3..IN6 -> ExtraIns
            if (!body.contains("ExtraIns") || !body["ExtraIns"].is_array())
                body["ExtraIns"] = json::array();
            while (static_cast<int>(body["ExtraIns"].size()) < pin[2] - '2')
                body["ExtraIns"].push_back("");
            body["ExtraIns"][pin[2] - '3'] = text;
            return true;
        }
        return false;
    case E_RS:
        if (pin == "SET") { body["Set"] = text; return true; }
        if (pin == "RESET") { body["Reset"] = text; return true; }
        return false;
    case E_MOVE:
        if (pin == "IN") { body["Src"] = text; return true; }
        return false;
    case E_CONV:
        if (pin == "IN") { body["In"] = text; return true; }
        return false;
    case E_RES:
        if (pin == "VAR") { body["Name"] = text; return true; }
        return false;
    case E_SHIFT: {
        if (pin != "REG") return false;
        // "NAME[0..n]" -> Name + Stages（Stages 也走扩展，读侧优先扩展）
        const std::size_t br = text.find('[');
        if (br == std::string::npos || text.find(']') == std::string::npos) return false;
        body["Name"] = text.substr(0, br);
        const std::string rng = text.substr(br + 1, text.size() - br - 2);
        const std::size_t dd = rng.find("..");
        if (dd == std::string::npos) return false;
        try {
            const long long lo = std::stoll(rng.substr(0, dd));
            const long long hi = std::stoll(rng.substr(dd + 2));
            if (hi >= lo && lo == 0) body["Stages"] = static_cast<int>(hi + 1);
        } catch (const std::exception&) {}
        return true;
    }
    case E_LUT:
        if (pin == "IDX") { body["Index"] = text; return true; }
        return false;
    case E_RANGE:
        if (pin == "IN") {
            // "OP" 或 "OP - BASE"
            const std::size_t dash = text.find(" - ");
            if (dash == std::string::npos) { body["Op"] = text; }
            else { body["Op"] = text.substr(0, dash); body["Base"] = text.substr(dash + 3); }
            return true;
        }
        if (pin == "RNG") {
            const std::size_t tilde = text.find('~');
            if (tilde == std::string::npos) return false;
            body["Min"] = text.substr(0, tilde);
            body["Max"] = text.substr(tilde + 1);
            return true;
        }
        return false;
    case E_SERVO_MOVE:
        if (pin == "AX") { body["Axis"] = text; return true; }
        if (pin == "P") { body["Position"] = text; return true; }
        if (pin == "V") { body["Speed"] = text; return true; }
        if (pin == "A") { body["Acc"] = text; return true; }
        if (pin == "D") { body["Dec"] = text; return true; }
        if (pin == "ABS") { body["Abs"] = text; return true; }
        return false;
    case E_SERVO_JOG:
        if (pin == "AX") { body["Axis"] = text; return true; }
        if (pin == "V") { body["Speed"] = text; return true; }
        if (pin == "A") { body["Acc"] = text; return true; }
        if (pin == "D") { body["Dec"] = text; return true; }
        return false;
    case E_SERVO_HOME: case E_SERVO_STOP:
        if (pin == "AX") { body["Axis"] = text; return true; }
        return false;
    case E_SERVO_ENABLE:
        if (pin == "AX") { body["Axis"] = text; return true; }
        if (pin == "STATE") { body["Abs"] = text; return true; }
        return false;
    default:
        return false;
    }
}

// 把 <block> 还原成 {Type, <BodyKey>: {...}}。有 addData 时一并还原专有开关。
json BoxLeafFromBlock(const Node& b, PlcOpenResult& res) {
    const std::string typeName = b.Attr("typeName");
    if (typeName.empty()) {
        res.warnings.push_back("<block> 缺 typeName 属性，已跳过");
        return json();
    }
    json ext;
    const bool haveExt = ReadElemExt(b, ext);
    int t = BoxTypeFromName(typeName);
    if (t < 0 && haveExt && (ext.contains("ConvSrc") || ext.contains("ConvDst"))) {
        t = E_CONV;
    } else if (t < 0) {
        const std::size_t toPos = typeName.find("_TO_");
        if (toPos != std::string::npos && toPos > 0 && toPos + 4 < typeName.size()) {
            static const std::set<std::string> kIecTypes = {
                "BOOL", "BYTE", "WORD", "DWORD", "LWORD",
                "SINT", "USINT", "INT", "UINT", "DINT", "UDINT", "LINT", "ULINT",
                "REAL", "LREAL", "TIME", "STRING", "WSTRING"
            };
            const std::string s1 = typeName.substr(0, toPos);
            const std::string s2 = typeName.substr(toPos + 4);
            if (kIecTypes.count(s1) && kIecTypes.count(s2)) t = E_CONV;
        }
    }
    const bool stCall = (t < 0);
    if (stCall) t = E_ST_CALL;
    const char* key = BoxKeyOf(t);
    if (key == nullptr || *key == '\0') return json();
    json body = json::object();
    if (stCall) {
        body["Pou"] = typeName;
        const std::string inst = b.Attr("instanceName");
        if (!inst.empty()) body["Instance"] = inst;
    } else if (t == E_CONV) {
        const std::size_t toPos = typeName.find("_TO_");
        if (toPos != std::string::npos && toPos > 0 && toPos + 4 < typeName.size()) {
            body["Src"] = typeName.substr(0, toPos);
            body["Dst"] = typeName.substr(toPos + 4);
        }
    } else if (t != E_EXEC) {
        const std::string inst = b.Attr("instanceName");
        if (!inst.empty()) body["Name"] = inst;
    }
    std::vector<std::string> fedPins;
    const Node* iv = b.Child("inputVariables");
    if (iv != nullptr) {
        int order = 0;
        for (const Node* v : iv->Children("variable")) {
            const std::string nm = Lower(v->Attr("formalParameter"));
            const Node* cp = v->Child("connectionPointIn");
            if (cp == nullptr) { ++order; continue; }
            if (const Node* ex = cp->Child("expression")) {
                SetBoxPin(t, body, nm, ex->text);
            } else {
                // 这个引脚是连线喂的：PLCopen 的 <connection>；本模型用并联的
                // Feed 结构表达，读侧在拓扑重建时处理，这里只记下引脚名。
                if (!cp->Children("connection").empty()) fedPins.push_back(nm);
            }
            ++order;
        }
    }
    if (haveExt) {
        if (ext.contains("NoEN")) body["NoEN"] = 1;
        if (ext.contains("FoldExtra")) body["FoldExtra"] = 1;
        if (ext.contains("EditAsString")) body["EditAsString"] = true;
        if (ext.contains("HideUnused")) body["HideUnused"] = true;
        if (ext.contains("OutPin")) body["OutPin"] = ext["OutPin"].get<std::string>();
        if (ext.contains("ExtraIns") && ext["ExtraIns"].is_array())
            body["ExtraIns"] = ext["ExtraIns"];
        if (ext.contains("Vals") && ext["Vals"].is_array()) body["Vals"] = ext["Vals"];
        if (ext.contains("Mapping")) body["Mapping"] = ext["Mapping"].get<std::string>();
        if (ext.contains("Stages")) body["Stages"] = ext["Stages"].get<int>();
        if (ext.contains("SetText")) body["Set"] = ext["SetText"].get<std::string>();
        if (ext.contains("Q")) body["Q"] = ext["Q"].get<std::string>();
        if (ext.contains("ConvSrc")) body["Src"] = ext["ConvSrc"].get<std::string>();
        if (ext.contains("ConvDst")) body["Dst"] = ext["ConvDst"].get<std::string>();
        if (ext.contains("Code")) body["Code"] = ext["Code"].get<std::string>();
        if (ext.contains("FedPins") && ext["FedPins"].is_array())
            fedPins = ext["FedPins"].get<std::vector<std::string>>();
    }
    (void)fedPins;
    json leaf = json::object();
    leaf["Type"] = t;
    leaf[key] = body;
    if (haveExt) {
        if (ext.value("Breakpoint", false)) leaf["Breakpoint"] = 1;
        if (ext.value("BreakpointOff", false)) leaf["BreakpointOff"] = 1;
    }
    return leaf;
}

// ---- edge / storage 修饰属性的导入侧校验 ----
// schema 的 edgeModifierType 只认 none/falling/rising，storageModifierType 只认
// none/set/reset。外来文件给个不认识的值时，照单收下会让它静默变成"无修饰"——
// 图上看着正常，编译期也不报，用户根本不知道修饰丢了。所以这里点名 + 降级成
// 无修饰（空串），与 FBD 侧 connection@mod 非法值的处理同一口径。
std::string CheckEdge(const Node& n, PlcOpenResult& res) {
    const std::string v = n.Attr("edge");
    if (v.empty() || v == "none" || v == "rising" || v == "falling") return v;
    res.warnings.push_back("<" + n.name + "> 的 edge=\"" + v +
                           "\" 不是合法边沿修饰（none/rising/falling），已按无修饰导入");
    return {};
}
std::string CheckStorage(const Node& n, PlcOpenResult& res) {
    const std::string v = n.Attr("storage");
    if (v.empty() || v == "none" || v == "set" || v == "reset") return v;
    res.warnings.push_back("<" + n.name + "> 的 storage=\"" + v +
                           "\" 不是合法存储修饰（none/set/reset），已按无存储导入");
    return {};
}

// 非盒图元 -> 本项目 JSON
json LeafFromEl(const El& e, PlcOpenResult& res) {
    json leaf = json::object();
    const Node& n = *e.n;
    json ext;
    const bool haveExt = ReadElemExt(n, ext);
    auto putBp = [&](json& l) {
        if (haveExt) {
            if (ext.value("Breakpoint", false)) l["Breakpoint"] = 1;
            if (ext.value("BreakpointOff", false)) l["BreakpointOff"] = 1;
        }
    };
    if (e.tag == "contact") {
        leaf["Type"] = E_CONTACTS;
        json ct = json::object();
        ct["Name"] = n.Child("variable") != nullptr
                         ? n.Child("variable")->text : std::string();
        const bool neg = n.Attr("negated") == "true";
        const std::string edge = CheckEdge(n, res);
        ct["Negated"] = neg ? 1 : 0;
        ct["Rising"] = (edge == "rising") ? 1 : 0;
        ct["Falling"] = (edge == "falling") ? 1 : 0;
        leaf["Contacts"] = ct;
        putBp(leaf);
        return leaf;
    }
    if (e.tag == "coil") {
        leaf["Type"] = E_COIL;
        json cl = json::object();
        cl["Name"] = n.Child("variable") != nullptr
                         ? n.Child("variable")->text : std::string();
        const std::string edge = CheckEdge(n, res);
        const std::string storage = CheckStorage(n, res);
        const bool wantNeg = (n.Attr("negated") == "true");
        if (wantNeg && (!edge.empty() || !storage.empty())) {
            res.warnings.push_back(
                "线圈 '" + cl["Name"].get<std::string>() +
                "' 同时带有取反与边沿/置位复位修饰，当前梯形图模型不支持组合，已忽略取反");
        }
        cl["Negated"] = (wantNeg && edge.empty() && storage.empty()) ? 1 : 0;
        cl["Rising"] = (edge == "rising") ? 1 : 0;
        cl["Falling"] = (edge == "falling") ? 1 : 0;
        cl["SetOnly"] = 0;
        cl["ResetOnly"] = 0;
        if (edge.empty()) {   // 装载体同口径：边沿与取反互斥
            if (storage == "set") cl["SetOnly"] = 1;
            else if (storage == "reset") cl["ResetOnly"] = 1;
        }
        leaf["Coil"] = cl;
        putBp(leaf);
        return leaf;
    }
    if (e.tag == "jump" || e.tag == "label") {
        leaf["Type"] = (e.tag == "jump") ? E_JMP : E_LBL;
        json jm = json::object();
        jm["Name"] = n.Attr("label");
        leaf["Jmp"] = jm;
        putBp(leaf);
        return leaf;
    }
    if (e.tag == "return") {
        leaf["Type"] = E_RET;
        putBp(leaf);
        return leaf;
    }
    if (e.tag == "comment") {
        leaf["Type"] = E_COMMENT;
        json cm = json::object();
        const Node* ct = n.Child("content");
        cm["Str"] = ct != nullptr ? ReadFmtText(*ct) : std::string();
        leaf["Comment"] = cm;
        putBp(leaf);
        return leaf;
    }
    if (e.tag == "error") {
        const Node* ct = n.Child("content");
        if (ct != nullptr && ReadFmtText(*ct) == "OPEN") {
            leaf["Type"] = E_OPEN;
            putBp(leaf);
            return leaf;
        }
        res.warnings.push_back("<error> 图元（内容不是本工具写的 OPEN）无法解释，已跳过");
        return json();
    }
    if (e.tag == "block") return BoxLeafFromBlock(n, res);
    if (e.tag == "outVariable") {
        // 数据赋值旁路（"块的 OUT 脚 -> outVariable，表达式写目标"）。它本身不
        // 产出图元，目标由 ReadLdBody 的回填阶段写回源盒的 Dest。
        return json();
    }
    if (e.tag == "inVariable" || e.tag == "inOutVariable" ||
        e.tag == "connector" || e.tag == "continuation") {
        res.warnings.push_back("LD 体里出现 <" + e.tag +
                               ">：本项目 LD 树没有对应元件，已跳过");
        return json();
    }
    res.warnings.push_back("LD 体里出现不认识的图元 <" + e.tag + ">，已跳过");
    return json();
}


namespace {   // 导入侧 helper（同上，内部链接）
// ---- 拓扑重建（外来 PLCopen 文件：没有厂商骨架时可走这条路）----
struct Topo {
    std::map<long long, const El*> byId;
    std::map<long long, std::vector<long long>> cons;   // 生产者 -> 消费者（按序）
    std::map<long long, bool> hasOut;                   // 该图元有没有出线点
    std::map<long long, std::set<long long>> reach;      // 可达集（含自身）

    bool Reaches(long long from, long long target) const {
        auto it = reach.find(from);
        return it != reach.end() && it->second.count(target) != 0;
    }
    void BuildReach(const std::set<long long>& ids) {
        for (long long s : ids) reach[s] = {};
        for (long long s : ids) {
            std::vector<long long> stack{s};
            std::set<long long> seen{s};
            while (!stack.empty()) {
                const long long cur = stack.back();
                stack.pop_back();
                auto it = cons.find(cur);
                if (it == cons.end()) continue;
                for (long long nxt : it->second)
                    if (seen.insert(nxt).second) stack.push_back(nxt);
            }
            reach[s] = seen;
        }
    }
    // 多条支路的汇合点：离支路们最近、且每条支路都能到达的那个图元。
    // stop=-1 表示"本梯级的右电源轨"，它也是汇合点候选。
    // 只查首支路的直接后继不够——支路自己是链（a -> aa -> yOr）时，汇合点
    // yOr 不是 a 的直接后继。这里从首支路沿 cons 做 BFS，按层序找第一个
    // "其余支路全体可达"的候选；找不到才退回右电源轨。
    long long CommonMerge(const std::vector<long long>& cs, long long stop) const {
        std::set<long long> branch(cs.begin(), cs.end());
        std::set<long long> seen(cs.begin(), cs.end());
        std::vector<long long> frontier{cs.front()};
        long long best = -1;
        while (!frontier.empty() && best < 0) {
            std::vector<long long> nextFrontier;
            for (long long cur : frontier) {
                auto it = cons.find(cur);
                if (it == cons.end()) continue;
                for (long long cand : it->second) {
                    if (cand < 0 || !seen.insert(cand).second) continue;
                    nextFrontier.push_back(cand);
                    if (branch.count(cand)) continue;   // 汇合点不能是支路自己
                    bool ok = true;
                    for (long long c : cs)
                        if (c != cand && !Reaches(c, cand)) { ok = false; break; }
                    if (ok) { best = cand; break; }
                }
                if (best >= 0) break;
            }
            frontier.swap(nextFrontier);
        }
        if (best < 0 && stop >= 0) {
            // 全体可达右轨才认它当汇合点；否则返回 -1（支路没真正汇合）
            for (long long c : cs) if (!Reaches(c, stop)) return -1;
            best = stop;
        }
        return best;
    }
};

// 从 first 开始把串联接法连成一片，直到 stop（不含）。stop = -1 表示接到头。
json TopoChain(const Topo& tp, std::map<long long, json>& leaves, long long first,
               long long stop, int depth) {
    if (depth > 128) return json();   // 防环/防爆栈
    json members = json::array();
    long long cur = first;
    while (cur >= 0 && cur != stop) {
        const auto it = tp.byId.find(cur);
        if (it == tp.byId.end()) break;
        auto lit = leaves.find(cur);
        if (lit != leaves.end() && !lit->second.is_null()) members.push_back(lit->second);
        if (!tp.hasOut.count(cur) || !tp.hasOut.at(cur)) break;   // 终止元件
        auto ci = tp.cons.find(cur);
        if (ci == tp.cons.end() || ci->second.empty()) break;
        std::vector<long long> nxt;
        for (long long x : ci->second)
            if (stop < 0 || x == stop || tp.Reaches(x, stop)) nxt.push_back(x);
        if (nxt.empty()) break;
        if (nxt.size() == 1) { cur = nxt.front(); continue; }
        // 扇出 = 并联：各支路建到汇合点 M 为止，M 由本层继续往下带
        const long long M = tp.CommonMerge(nxt, stop);
        json par = json::object();
        par["Type"] = E_PARALLEL;
        par["Leafs"] = json::array();
        for (long long x : nxt) {
            json br = TopoChain(tp, leaves, x, M, depth + 1);
            par["Leafs"].push_back(br);
        }
        members.push_back(par);
        cur = M;
        if (cur < 0 || cur == stop) break;
    }
    json node = json::object();
    node["Type"] = E_SERIES;
    node["Leafs"] = members;
    return node;
}

// 按骨架还原（本项目自己的文件）：精确，含导线类元件与并联喂引脚结构。
bool BuildFromSkeleton(const json& skel, std::map<long long, json>& leaves, json& out) {
    if (!skel.is_array() || skel.empty()) return false;
    const int t = skel[0].get<int>();
    if (t == E_SERIES || t == E_PARALLEL) {
        json node = json::object();
        node["Type"] = t;
        std::size_t i = 1;
        // 并联骨架恒为 [类型, Feed槽, 子骨架...]（导出侧对每个并联都写槽，无喂养
        // 写空数组）。空数组表示"这个并联不喂引脚"——和"没有 Feed 键"语义一致。
        if (t == E_PARALLEL && skel.size() > i && skel[i].is_array()) {
            if (!skel[i].empty()) node["Feed"] = skel[i];
            ++i;
        }
        node["Leafs"] = json::array();
        for (; i < skel.size(); ++i) {
            json ch;
            if (!BuildFromSkeleton(skel[i], leaves, ch)) continue;
            node["Leafs"].push_back(ch);
        }
        out = node;
        return true;
    }
    // 导线类：无 localId
    if (skel.size() == 1) {
        if (t == E_SHORT || t == E_OPEN || t == E_PLACEHOLDER || t == E_PADDING) {
            out = json{{"Type", t}};
            return true;
        }
        return false;
    }
    const long long id = skel[1].get<long long>();
    auto it = leaves.find(id);
    if (it == leaves.end() || it->second.is_null()) return false;
    out = it->second;
    return true;
}

// body 级 addData：本项目 LD 的厂商扩展
bool ReadBodyExt(const Node& body, json& out) {
    const Node* ad = body.Child("addData");
    if (ad == nullptr) return false;
    for (const Node* d : ad->Children("data"))
        if (d->Attr("name") == "ladderapp-ld-ext") {
            try {
                out = json::parse(d->text);
                return out.is_object();
            } catch (const json::exception&) { return false; }
        }
    return false;
}


}  // namespace（此前的图元/拓扑/骨架 helper 都是内部实现）
bool ReadLdBody(const Node& body, nlohmann::json& ladder, PlcOpenResult& res) {
    const Node* ld = body.Child("LD");
    if (ld == nullptr) {
        res.warnings.push_back("body 里没有 <LD>，LD 体导入失败");
        return false;
    }

    // ---- 收集图元 ----
    std::vector<El> els;
    std::vector<long long> leftRails, rightRails;
    json dum("");
    for (const Node& ch : ld->children) {
        El e;
        e.tag = Lower(ch.name);
        e.n = &ch;
        long long id = 0;
        if (!ParseLL(ch.Attr("localId"), id)) {
            res.warnings.push_back("LD 图元 <" + ch.name + "> 缺合法 localId，已跳过");
            continue;
        }
        e.id = id;
        CollectIn(ch, e);
        if (e.tag == "leftpowerrail") { leftRails.push_back(id); }
        else if (e.tag == "rightpowerrail") { rightRails.push_back(id); }
        els.push_back(std::move(e));
    }
    if (els.empty()) {
        res.warnings.push_back("<LD> 里没有任何图元");
        ladder = nlohmann::json::object();
        return false;
    }

    // ---- 读 body 级扩展（元数据 + 每梯级的结构骨架）----
    json ext;
    const bool haveExt = ReadBodyExt(body, ext);
    if (!haveExt)
        res.warnings.push_back(
            "PLCopen 文件里没有本工具的结构扩展（addData），梯级按连接拓扑重建 —— "
            "梯级名/注释等非图形信息与空位、支路喂引脚等细节会丢");

    // ---- 每个图元还原成本项目 JSON ----
    // （骨架路径按 localId 取景；拓扑路径也复用它，跳过盒子里的"喂引脚"连线）
    std::map<long long, json> leaves;
    for (const El& e : els) {
        if (leftRails.end() != std::find(leftRails.begin(), leftRails.end(), e.id)) continue;
        if (rightRails.end() != std::find(rightRails.begin(), rightRails.end(), e.id)) continue;
        json l = LeafFromEl(e, res);
        if (!l.is_null()) leaves[e.id] = l;
    }

    // ---- <outVariable> 回填：数据输出脚的目标表达式（Math/Move/LUT 的 Dest）----
    // 导出的规范写法是"块的 OUT 脚 --connection--> outVariable，表达式写目标"。
    // outVariable 自己不产图元（LeafFromEl 直接放行），目标在这里写回源盒。
    for (const El& e : els) {
        if (e.tag != "outvariable") continue;
        const Node* ex = e.n != nullptr ? e.n->Child("expression") : nullptr;
        const std::string dest = ex != nullptr ? ex->text : std::string();
        if (e.inRefs.empty() || e.inFormal.empty()) {
            if (!dest.empty())
                res.warnings.push_back("<outVariable> 没有入线，无法判定它给哪个盒的"
                                       "输出脚赋值，目标表达式 \"" + dest + "\" 已丢失");
            continue;
        }
        if (e.inFormal.front() != "OUT" && e.inFormal.front() != "Q") {
            res.warnings.push_back("<outVariable> 接的不是盒的 OUT/Q 脚（formalParameter=\""
                                   + e.inFormal.front() +
                                   "\"），本 LD 模型不表达这种旁路，已跳过");
            continue;
        }
        auto it = leaves.find(e.inRefs.front());
        if (it == leaves.end()) {
            if (!dest.empty())
                res.warnings.push_back("<outVariable> 的源图元没能导入（或被跳过），"
                                       "目标表达式 \"" + dest + "\" 已丢失");
            continue;
        }
        const int t = I(it->second, "Type", 0);
        const char* key = BoxKeyOf(t);
        if (!BoxTakesDest(t) || key == nullptr || *key == '\0') {
            if (!dest.empty())
                res.warnings.push_back("<outVariable> 的源不是吃目标表达式的盒"
                                       "（Math/Move/Conv/RS/LookUpTable），表达式 \"" + dest +
                                       "\" 已丢失");
            continue;
        }
        if (t == E_CONV) it->second[key]["Out"] = dest;
        else if (t == E_RS) it->second[key]["Q"] = dest;
        else it->second[key]["Dest"] = dest;
    }

    // ---- 建 <梯级数组> ----
    json prog = json::array();

    if (haveExt && ext.contains("rungs") && ext["rungs"].is_array()) {
        const json& rungs = ext["rungs"];
        for (std::size_t i = 0; i < rungs.size(); ++i) {
            const json& rext = rungs[i];
            json rung = json::object();
            if (rext.contains("meta") && rext["meta"].is_object())
                rung = rext["meta"];
            json tree;
            const bool ok = rext.contains("tree") &&
                            BuildFromSkeleton(rext["tree"], leaves, tree);
            if (!ok) {
                res.warnings.push_back("第 " + std::to_string(i + 1) +
                                       " 条梯级的结构骨架读不出来（或扩展与图元不匹配），"
                                       "该梯级已跳过");
                continue;
            }
            json leafs = tree.value("Leafs", json::array());
            rung["Type"] = E_SERIES;
            rung["Leafs"] = leafs;
            prog.push_back(rung);
        }
        // 骨架没用到的图元：外来文件混进来或扩展过期，按拓扑兜底再挂一遍
    } else {
        // ---- 拓扑重建 ----
        Topo tp;
        for (const El& e : els) tp.byId[e.id] = &e;
        for (const El& e : els) {
            const std::string tag = e.tag;
            if (tag == "leftpowerrail" || tag == "rightpowerrail") {
                tp.hasOut[e.id] = (tag == "leftpowerrail");
                continue;
            }
            if (tag == "outvariable") {
                // 数据赋值旁路（块的 OUT 脚 -> outVariable）。它不占能量列，
                // 也不进串/并联链：否则"块有 OUT + ENO 两个消费者"会被误判成
                // 并联扇出。目标已由上面的回填阶段写回源盒，这里整块忽略。
                continue;
            }
            if (tag == "label") tp.hasOut[e.id] = true;    // 标签直通
            else if (tag == "jump" || tag == "return") tp.hasOut[e.id] = false;
            else if (tag == "comment") tp.hasOut[e.id] = true;
            else if (tag == "error") tp.hasOut[e.id] = false;
            else if (tag == "coil") tp.hasOut[e.id] = true;
            else tp.hasOut[e.id] = true;
            for (std::size_t k = 0; k < e.inRefs.size(); ++k)
                tp.cons[e.inRefs[k]].push_back(e.id);
        }
        // 左右轨：左轨供电，右轨收线
        for (long long r : rightRails) tp.cons[r];   // 只占位
        std::set<long long> ids;
        for (const El& e : els) ids.insert(e.id);
        tp.BuildReach(ids);

        if (leftRails.empty()) {
            res.warnings.push_back(
                "PLCopen LD 里没有左电源轨，无法判定梯级边界；"
                "已把能连上的图元按一条梯级导入");
        }
        for (long long rail : leftRails) {
            // 这条梯级的右导轨：从左轨可达的右电源轨（多个取第一个并告警）
            long long stop = -1;
            int seen = 0;
            for (long long r : rightRails)
                if (tp.Reaches(rail, r)) { if (seen++ == 0) stop = r; }
            if (seen > 1)
                res.warnings.push_back(
                    "一条左电源轨能连到多个右电源轨，梯级边界按第一个判定");
            auto ci = tp.cons.find(rail);
            std::vector<long long> firsts;
            if (ci != tp.cons.end())
                for (long long x : ci->second)
                    if (stop < 0 || x == stop || tp.Reaches(x, stop)) firsts.push_back(x);
            if (firsts.empty()) {
                json empty = json::object();
                empty["Type"] = E_SERIES;
                empty["Leafs"] = json::array();
                prog.push_back(empty);
                continue;
            }
            if (firsts.size() == 1) {
                prog.push_back(TopoChain(tp, leaves, firsts.front(), stop, 0));
            } else {
                // 左轨直接扇出 = 并联。汇合点可能在下游很远（支路自己是链），
                // 与 TopoChain 内部同一套 CommonMerge 接法：支路建到汇合点 M
                // 为止，M 及其后继摊平后接在并联后面——否则线圈会被每条支路
                // 各吞一份（扇出处直接跑到右轨）。
                const long long M = tp.CommonMerge(firsts, stop);
                json par = json::object();
                par["Type"] = E_PARALLEL;
                par["Leafs"] = json::array();
                for (long long f : firsts)
                    par["Leafs"].push_back(TopoChain(tp, leaves, f, M, 0));
                // M 为 -1（支路并没真正汇合）或 M==stop 时，尾部为空，
                // 梯级就是光秃秃一个并联——与旧行为一致。
                const json tail = TopoChain(tp, leaves, M, stop, 0);
                json members = json::array({par});
                for (const json& m : tail.value("Leafs", json::array()))
                    members.push_back(m);
                json rung = json::object();
                rung["Type"] = E_SERIES;
                rung["Leafs"] = members;
                prog.push_back(rung);
            }
        }
        if (leftRails.empty()) {
            // 没有左轨：把所有"没有入线的图元"当起点接成一条
            for (const El& e : els) {
                if (e.tag == "leftpowerrail" || e.tag == "rightpowerrail") continue;
                if (!e.inRefs.empty()) continue;
                json rung = TopoChain(tp, leaves, e.id, -1, 0);
                if (rung["Leafs"].empty()) continue;
                json node = json::object();
                node["Type"] = E_SERIES;
                node["Leafs"] = rung["Leafs"];
                prog.push_back(node);
            }
        }
    }

    // ---- 元数据 + Program ----
    json out = json::object();
    if (haveExt && ext.contains("meta") && ext["meta"].is_object())
        out = ext["meta"];
    out["Program"] = prog;
    ladder = out;
    return true;
}

}  // namespace ladderapp

