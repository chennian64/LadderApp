#pragma once
// =============================================================================
// IEC 61131-10 / PLCopen TC6 XML v2.01 —— LD（梯形图）体导入导出。
//
// 依据（**唯一基准**）：docs/refs/tc6_xml_v201.xsd 的 ldObjects / fbdObjects /
// commonObjects 定义。命名空间 http://www.plcopen.org/xml/tc6_0201。
//
// 模型：本项目的 LD 是**栅格树**（ElemSubcktSeries/ElemSubcktParallel/ElemLeaf，
// 序列化为 p.ladder 的 JSON：{Program:[rung...]}，rung = 带 Type 的树节点）；
// PLCopen 的 <LD> 是**扁平网表**（每个图元一个 localId + connectionPointIn/Out，
// 连接用 <connection refLocalId>）。本模块做两件事：
//   · 导出：树 -> 网表。给每个图元算一个确定性 (col,row) 布局（x=col, y=row），
//     串联按列推进、并联按行堆叠；连接按"串联成链、并联扇出扇入"落。
//   · 导入：网表 -> 树。**从连接拓扑重建 series/parallel 嵌套**（LD 电路是
//     串联-并联图，可判），再按位置排序。
//
// 图元映射（标准部分严格按 schema）：
//   contact -> <contact variable negated edge>（edge=rising/falling）
//   coil    -> <coil variable negated edge storage>（storage=set/reset）
//   JMP/LBL/RET -> <jump>/<label>/<return>
//   注释    -> <comment><content>（xhtml）
//   OPEN/SHORT -> 纯导线（不产生图元，直接连过去）
//   指令盒  -> <block typeName instanceName>：动力流走 IN 输入脚/OUT 输出脚，
//             操作数字段走 <connectionPointIn><expression>（schema 原生表达），
//             本项目专有开关（NoEN/ExtraIns/…）走 <addData> 厂商扩展保证往返无损。
// =============================================================================
#include <string>

#include <nlohmann/json.hpp>

#include "ladderapp/common/XmlLite.hpp"
#include "ladderapp/iec/PlcOpenXml.hpp"

namespace ladderapp {

// 写 <body> 里的 <LD>。ladder 为 p.ladder（{Program:[rung...]}）；空/非法时给警告并写空 <LD/>。
// 产出的 body 级 <addData> 紧跟 </LD> 之后 —— schema 的 <LD> 自身不允许 addData，
// 而 <body> 在 choice 之后允许，所以厂商扩展（梯级元数据 + 结构骨架）挂在那里。
void WriteLdBody(xml::Writer& w, const nlohmann::json& ladder, PlcOpenResult& res);

// 读 <body>（含其 <LD> 子元素与 body 级 <addData>）-> ladder（同 p.ladder 的 JSON 形态）。
// 返回 false 表示整体不可用（没有 <LD> 或里面没有图元）。
bool ReadLdBody(const xml::Node& body, nlohmann::json& ladder, PlcOpenResult& res);

}  // namespace ladderapp
