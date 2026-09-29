#pragma once
// IEC 61131-3 标准库（Part 3  Annex B 的功能块）：定时器 / 计数器 / 双稳态 / 边沿检测。
//
// 为什么放在 common 而不是编辑器资源里：matiec 也是把这些当"编译器自带的源"
// （lib/*.txt），装载期先编它们、再编用户 POU。宿主（runtime 与编辑器）都必须看
// 到同一份，否则会出现"运行时能调 TON、编辑器 F7 说未定义 POU"的分叉。
//
// 三条刻意的约定：
//  · 库不进 ProjectDoc::pous —— 它不是用户的工程内容，不该出现在设备树、Modbus
//    地址表或保存的文件里；只在装载期作为编译输入喂给 POU 表。
//  · 用户同名定义**覆盖**库（库先编、用户后编，后写进 catalog/linkedPous 的赢）；
//    覆盖这件事由宿主在日志里点名，不静默换实现。
//  · 时间源用 __TIME_MS()（解释器的逻辑时钟，按基周期推进），不是墙上时钟 ——
//    这样 selftest、调试器单步、无硬件仿真里定时器都能确定性复现。matiec 走的是
//    同一条路（{__SET_VAR(...,__CURRENT_TIME)} 把运行时时钟灌进 FB 变量）。
#include <string>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {

// 全部内置库 POU（FUNCTION_BLOCK，ST 源码）。返回的每个 PouDoc 的 name/kind/
// language/text 都已填好，宿主直接当 POU 编译即可。
const std::vector<PouDoc>& IecStandardLibrary();

// MC_* 运动控制内置库（点对点 13 个 FB 的 ST 源码；FR-8/F6）。与 IecStandardLibrary
// 同批在装载期编译，不进工程文件；探针/SDO/轴组/凸轮齿轮分册后续任务追加。
const std::vector<PouDoc>& McMotionLibrary();

// 按名字查库 POU（不存在返回 nullptr）。编辑器的语法检查与运行时装载共用。
const PouDoc* FindLibraryPou(const std::string& name);

// 该名字是否是库 POU（宿主据此把"用户定义了同名 POU"这件事报出来）
bool IsLibraryPou(const std::string& name);

// 内置运动控制数据类型源（TYPE...END_TYPE 文本）：AXIS_REF / AXIS_GROUP_REF。
// runtime 与编辑器在解析工程自带 TYPE 之前先解析它，于是任何 ST POU 里都可以直接
// 声明/形参使用这两个类型，用户无需在工程里手写 TYPE。用户重名定义会被
// ParseTypes 按"重复类型"拒绝。
const char* IecBuiltinTypeSource();

} // namespace ladderapp
