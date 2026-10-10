#pragma once
// ieccore 模块：FBD（功能块图，Function Block Diagram）数据模型。
// 图 = 节点（功能块 / 变量 / 常量 / 输出）+ 有向连线（输出引脚 -> 输入引脚）。
// 模型同时被编译器（ieccore）与编辑器画布（Qt）使用 —— UI 与实现分离：
// 编辑器只编辑/序列化模型，编译在纯 C++ 侧完成。
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {

// 功能块元数据（画布与编译器共用）
struct FbdBlockInfo {
    const char* type;     // 块类型（FbdNode::blockType）
    const char* title;    // 画布显示标题
    int inputs;           // 输入引脚数
    int outputs;          // 输出引脚数
    bool boolOut;         // 主输出是否布尔（0/1）
};

// v1 支持的功能块库（与 IR 指令一一对应）
const std::vector<FbdBlockInfo>& FbdBlockLibrary();
const FbdBlockInfo* FbdFindBlock(const std::string& type);

// 块的引脚显示名（长度与 inputs/outputs 一致；未知类型返回空表）
std::vector<std::string> FbdInputPins(const std::string& type);
std::vector<std::string> FbdOutputPins(const std::string& type);

// ---- POU 块（blockType = 一个 POU 名，而不是 21 个内建块之一）----
//
// 引脚表规则只有一条，提到 FbdModel 是为了让**编译器与编辑器画布共用**：两边
// 各算一套就会出现"编译认这个块、画布按 2 进 1 出画"的错位 —— 工程文件里存
// 的是 POU 名（不是引脚数），所以画错了编译器也不会拦，只会觉得"多出来几个
// 引脚没连线"。
struct FbdPouPins {
    std::vector<std::string> in;   // 输入侧引脚名（自上而下）
    std::vector<std::string> out;  // 输出侧引脚名（自上而下）
    // VAR_IN_OUT 在 in/out 里的下标（FUNCTION 恒空）。同一个形参两侧各占一个
    // 引脚，所以"这个引脚是引用而不是拷贝"这件事**必须**能从引脚下标看出来 ——
    // 编译成 OP_ST_CALL 时 IN_OUT 只能映射一次（映射两次会被 StLink 判成
    // "形参重复映射"，见其 398-404 行），而且两侧要接到同一个实参上。
    std::vector<size_t> inOutIn;   // in 里的下标
    std::vector<size_t> inOutOut;  // out 里的下标
};
// isFunction = false（FUNCTION_BLOCK）：
//   输入侧 = inputs + inOuts，输出侧 = outputs + inOuts
//   （IN_OUT 两侧都出现，与 StLink 的 both 分类同义：体前拷入、体后拷回）
// isFunction = true（FUNCTION）：
//   inputs 传形参域（全部 VAR 声明，不含 TEMP/GLOBAL/EXTERNAL），outputs/inOuts 传空，
//   retVar 是返回值变量名（IEC 惯例 = 与 POU 同名的那个变量）。EN/ENO 是隐式接口，不占引脚。
FbdPouPins FbdPinsFromIface(const std::vector<std::string>& inputs,
                            const std::vector<std::string>& outputs,
                            const std::vector<std::string>& inOuts,
                            const std::string& retVar, bool isFunction);

struct FbdNode {
    std::string id;        // 唯一 id（编辑器生成，如 "n1"）
    std::string kind;      // "block" | "var" | "const" | "out"
    std::string blockType; // kind=block：块类型
    std::string label;     // var/out：变量名；block：实例名（TON/TOF/CTU/CTD/R_TRIG/F_TRIG 必填）
    // POU 块（kind=block 且 blockType 是 FB/FUNCTION 名）的显示开关：开时画布只
    // 画有连线（"已使用"）的引脚，留空走缺省的形参不占行 —— 多形参的 FB 调用
    // 不再被一排默认引脚撑高。纯显示属性，连线按引脚号存，编译不受影响。
    bool hideUnused = false;
    long long value = 0;   // const：整数字面量（isReal 为真时不用）
    // const：实型字面量（REAL/LREAL）。JSON 仍走 "value" 一个键 —— 带小数/指数的
    // 数值形态即实型（读侧按 JSON 数字的整数/浮点形态分流，见 FbdModel.cpp），
    // 老工程的整数字面量加载路径不受影响。
    double realValue = 0.0;
    bool isReal = false;
    // const：**时长字面量**原文（"T#2s" / "TIME#200ms"），空 = 普通数值常量。
    // TIME 引脚（内部 TON/TOF 的 PT、库里 FB 的 TIME 形参）要的就是它：时间一律写
    // 标准格式，画布上也按原文显示（与 CODESYS 同形），编译期换算成毫秒（本运行时的
    // TIME 口径就是毫秒，见 IecLib 的 TON 声明）。非空时 value 只是它的毫秒等值，
    // 编译以 litText 为准（见 FbdCompiler 的 ConstLitMs）。
    std::string litText;
    double x = 0, y = 0;   // 画布坐标（编辑器布局用，编译忽略）
};

struct FbdEdge {
    std::string from;      // 源节点 id
    int fromPin = 0;       // 源输出引脚
    std::string to;        // 目标节点 id
    int toPin = 0;         // 目标输入引脚
    // Pin modifier on the target input (N/! etc.); empty = none. Appended at
    // the end on purpose (positional aggregate init in tests/editor).
    std::string mod;
};

struct FbdGraph {
    std::vector<FbdNode> nodes;
    std::vector<FbdEdge> edges;
};

// JSON 互转（schema 版本 version:1）
nlohmann::json FbdToJson(const FbdGraph& g);
bool FbdFromJson(const nlohmann::json& j, FbdGraph& out, std::string& err);

} // namespace ladderapp
