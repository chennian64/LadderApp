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

struct FbdNode {
    std::string id;        // 唯一 id（编辑器生成，如 "n1"）
    std::string kind;      // "block" | "var" | "const" | "out"
    std::string blockType; // kind=block：块类型
    std::string label;     // var/out：变量名；block：实例名（TON/TOF/CTU/CTD/R_TRIG/F_TRIG 必填）
    long long value = 0;   // const：字面量
    double x = 0, y = 0;   // 画布坐标（编辑器布局用，编译忽略）
};

struct FbdEdge {
    std::string from;      // 源节点 id
    int fromPin = 0;       // 源输出引脚
    std::string to;        // 目标节点 id
    int toPin = 0;         // 目标输入引脚
};

struct FbdGraph {
    std::vector<FbdNode> nodes;
    std::vector<FbdEdge> edges;
};

// JSON 互转（schema 版本 version:1）
nlohmann::json FbdToJson(const FbdGraph& g);
bool FbdFromJson(const nlohmann::json& j, FbdGraph& out, std::string& err);

} // namespace ladderapp
