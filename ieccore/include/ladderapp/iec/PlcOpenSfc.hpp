#pragma once
// =============================================================================
// IEC 61131-10 / PLCopen TC6 XML v2.01 —— SFC（顺序功能图）体导入导出。
//
// 依据（**唯一基准**）：docs/refs/tc6_xml_v201.xsd 的 sfcObjects / actionBlock /
// transition / selectionDivergence / simultaneousDivergence 等定义。命名空间
// http://www.plcopen.org/xml/tc6_0201（与 PlcOpenXml.cpp 的根一致）。
//
// 拓扑口径（schema 给的四类分支元素**都显式落地**，理由：一个 step 只有一个
// connectionPointOut、一个 transition 只有一个 connectionPointIn/Out，显式元素是
// 无歧义且可精确往返的表示；schema 对 transition@priority 的注释也明说"仅当转换
// 接在 selectionDivergence 上时求值"，即显式元素是规范预期用法）：
//   · 一个 step 出多条转换            -> <selectionDivergence>
//   · 多条转换汇到一个 step           -> <selectionConvergence>
//   · 一条转换出多个目标步（并行分叉） -> <simultaneousDivergence>
//   · 多个源步汇到一条转换（并行汇合） -> <simultaneousConvergence>
// 导入侧**显式与隐式两种拓扑都收**（外来文件常把选择分支写成"一个 step 被多条
// 转换的 connection 引用"），因此对上游工具宽容。
//
// 标准字段走标准 XML；我们的扩展字段（终止步、步超时、MinTime、进入/离开动作、
// 元素注释、动作互锁/指示器、断点、宏步的 initial）走 schema 的厂商扩展点
// <addData>（handleUnknown="discard" 的读者会整块忽略，不破坏互操作），保证
// 本工具自身往返无损。
// =============================================================================
#include <string>

#include "ladderapp/common/XmlLite.hpp"
#include "ladderapp/iec/PlcOpenXml.hpp"
#include "ladderapp/iec/SfcModel.hpp"

namespace ladderapp {

// POU 级 <actions>：命名动作体（SfcChart.actions）。无命名动作时不写节点。
void WriteSfcActions(xml::Writer& w, const SfcChart& c, PlcOpenResult& res);
void ReadSfcActions(const xml::Node& actions, SfcChart& c, PlcOpenResult& res);

// <body> 里的 <SFC> 图元。
void WriteSfcBody(xml::Writer& w, const SfcChart& c, PlcOpenResult& res);
bool ReadSfcBody(const xml::Node& sfc, SfcChart& c, PlcOpenResult& res);

}  // namespace ladderapp
