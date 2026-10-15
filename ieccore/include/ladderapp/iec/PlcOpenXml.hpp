#pragma once
// =============================================================================
// IEC 61131-10（PLCopen TC6）工程交换 —— 导入/导出
//
// 交换范围（本期）：
//   - ST / IL POU：interface（变量表）+ body（源码 CDATA）—— 标准主体，完整往返
//   - FBD POU：interface + body（block/inVariable/outVariable + connection 图元，
//     与 FbdGraph 同构，坐标随走）
//   - 全局变量（VAR_GLOBAL，含 retain/persistent/constant/address/初值/注释）
//   - 任务与任务内 POU 实例（interval/priority/pouInstance/single）
//   - stTypes（TYPE...END_TYPE 文本）：走 PLCopen 的 addData 厂商扩展点往返，
//     规范允许（handleUnknown="discard" 的读者会忽略它，不破坏互操作）
//   - LD / SFC POU：body 走标准图元（详见 PlcOpenLd.hpp / PlcOpenSfc.hpp 的头部
//     说明：唯一基准 docs/refs/tc6_xml_v201.xsd）；专有字段走 addData 扩展点。
//     外来文件无扩展时 LD 按连接拓扑重建（细节丢失有告警明示）
// 明确不交换（给 warning，不用假扩展装作支持）：
//   - Ir POU（IR，无源码的编译产物；自有图形模型与 PLCopen 图元差异大，
//     半吊子导出比不导出更危险 —— 现场拿到"看着成功但画布为空"的文件才是事故）
//   - CFC POU（IEC 61131-10 / PLCopen TC6 的 body 只收 ST/IL/FBD/LD/SFC，
//     没有 CFC 图元；对侧 CODESYS 亦无 CFC↔FBD 转换器，故无降级口径可循。
//     导成空 body 或硬塞 FBD 都会静默丢页/网标/反馈/选择器，故如实拒绝）
//   - EtherCAT / 网络 / 内存 / 库引用组态（PLCopen 无对应概念）
//   - ST POU 的源码内声明在导出侧不拆（ST 源码整体走 body，interface 留空；
//     别家的工具读源码就够了 —— 拆解是导入侧的事，见下）
// =============================================================================
#include <string>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {

struct PlcOpenResult {
    std::vector<std::string> warnings;   // 跳过/降级的项，逐条人话
};

// 导出：doc -> PLCopen XML 文本。projectName 进 contentHeader@name。
bool ExportPlcOpenXml(const ProjectDoc& doc, const std::string& projectName,
                      std::string& xmlOut, PlcOpenResult& result, std::string& err);
bool ExportPlcOpenXmlFile(const ProjectDoc& doc, const std::string& projectName,
                          const std::string& path, PlcOpenResult& result,
                          std::string& err);

// 导入：PLCopen XML -> doc。同名 POU/任务/全局变量已存在时跳过并给 warning
//（合并语义：调用方传空 ProjectDoc 即全新导入）。
bool ImportPlcOpenXml(const std::string& xmlText, ProjectDoc& doc,
                      PlcOpenResult& result, std::string& err);
bool ImportPlcOpenXmlFile(const std::string& path, ProjectDoc& doc,
                          PlcOpenResult& result, std::string& err);

}  // namespace ladderapp
