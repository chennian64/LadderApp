#pragma once
// 声明类型 -> 叶子槽清单（结构体成员 / 数组元素的平面名与类型）。
//
// 运行期 OPC UA 地址空间与编辑器的符号配置页都要回答同一个问题："这个结构体
// 符号展开后到底有哪些子节点"。两处必须给出**同一份答案**，而且子节点名必须是
// 解释器里的真实槽名（"G_S.A" / "G_ARR[3].B"）—— 名字差一个字符，上位机按节点
// 名读回来的就不是那个变量，而且这种错在界面上完全看不出来。
//
// 展开顺序与 StCodegen::EnumerateAggSlots 一致：结构体按声明序、数组行主序
// （维度从左到右，最右维变化最快）。
//
// 刻意不做的事：
//   · 联合体（UNION）不展开 —— 成员共享同一段存储，没有独立的槽可指；
//   · 类型不在类型表里就失败并给原因，不猜、不按 Int32 兜底（调用方退回单节点）。
#include <cstddef>
#include <string>
#include <utility>
#include <vector>

#include "ladderapp/st/StEngine.hpp"

namespace ladderapp {

struct StTypeLeaf {
    std::string path;   // 完整平面名：根名 + ".成员" / "[下标]"
    std::string type;   // 叶子的 IEC 类型名（字符串带容量：STRING[10]）
    // 路径上成员声明的 symbol 属性（外->内拼接；空 = 没有成员级属性）。
    // 符号页与 OPC UA 按"最内层（最后出现）覆盖"折算，见 SymbolAccessFromAttrs。
    std::string attrs;
    // 路径上成员声明的注释（取**最内层非空**的一条；全都没有时为空，调用方回退
    // 根符号的注释）。CODESYS 的扩展 OPC UA 信息把成员注释带到节点 Description 上。
    std::string comment;
};

// 解析声明类型文本：允许带数组维界（"ARRAY[0..3, 1..2] OF INT"）或只是类型名。
// 数组的维界写进 dims（行主序），base 是元素类型名（可能是 "STRING[10]" 这种带
// 容量的形态）。文本为空或维界括号没闭合返回 false。
bool StParseDeclaredType(const std::string& text, std::string& base,
                         std::vector<std::pair<long long, long long>>& dims);

// 声明类型是不是**可展开的聚合**（结构体或数组；别名跟到底）。
// 联合体不算：成员共享存储，没有独立的槽（返回 false）。
bool StIsAggregateType(const StTypeTable& types, const std::string& declared);

// 展开成叶子槽。declared 可以是 "MYSTRUCT" / "ARRAY[0..3] OF MYSTRUCT" /
// 指向结构体的别名。以下情况返回 false 并写 why（调用方退回"单节点"并记一行
// 日志，**不静默少节点**）：
//   · 不是聚合类型（标量/枚举/联合体）；
//   · 类型不在表里（拼错、库没导入、{#include} 没展开）；
//   · 叶子数超过 maxLeaves（防止一个 64K 元素的数组把地址空间撑爆）。
bool StExpandTypeLeaves(const StTypeTable& types, const std::string& rootName,
                        const std::string& declared, std::vector<StTypeLeaf>& leaves,
                        std::string& why, std::size_t maxLeaves = 512);

}  // namespace ladderapp
