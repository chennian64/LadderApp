#pragma once
// runtime 模块：Modbus TCP 数据模型 <-> runtime 变量的地址映射表。
// 纯 C++17（无 Qt），Modbus 服务端与 LA1 GetMap 服务共用同一张表 —— 上位机
// （设备管理器 Modbus 页）拿到的就是服务端实际使用的地址，不存在两边对不上。
//
// 映射规则（工程装载后构建；地址即 Modbus 协议的 0 基地址，只随工程变化、
// 不随运行值变化，方便上位机固化配置）：
//   线圈区（FC01/05/15，可写）  BOOL 变量，按变量名排序，每线圈 1 位。
//                              含输出位 Y（写入即改写输出映像）；输入位 X 不在此区。
//   离散输入区（FC02，只读）    输入位 X（工程 ioBits 配置序）
//                              + 轴状态位（忙/完成/报警/回零完成，每轴 4 个）。
//   保持寄存器区（FC03/06/16，可写） 数值变量，按变量名排序，每变量 2 个寄存器
//                              （低字在前）：整型按 32 位补码截断写入；
//                              REAL/LREAL 按 IEEE754 单精度位型。
//   输入寄存器区（FC04，只读）  固定状态块 0..7 + 每轴反馈（ActPos/ActSpeed
//                              各 2 个寄存器），从地址 8 起。
//   字符串变量不进 Modbus（无对应数据形态）；OPC UA 侧作为 String 节点暴露。
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {
namespace rt {

class RuntimeEngine;

// 输入寄存器区布局（固定）：
inline constexpr int kInputRegsStatusCount = 8;   // 状态块占 0..7
inline constexpr int kInputRegsPerAxis = 4;       // 每轴反馈：ActPos(2) + ActSpeed(2)
inline constexpr int kHoldingRegsPerVar = 2;      // 每个数值变量占 2 个保持寄存器

struct ModbusMapEntry {
    int addr = 0;        // 起始地址（0 基）
    int count = 1;       // 线圈/离散输入 = 位数；寄存器区 = 寄存器个数
    std::string name;    // 变量名；状态块为固定英文键（state/cycleUs/...）
    std::string type;    // IEC 类型名（BOOL/INT/REAL/...）或状态项说明
    bool readOnly = false;
};

struct ModbusMap {
    std::vector<ModbusMapEntry> coils;      // 线圈（可写位）
    std::vector<ModbusMapEntry> inputs;     // 离散输入（只读位）
    std::vector<ModbusMapEntry> holding;    // 保持寄存器（可写数值变量）
    std::vector<ModbusMapEntry> inputRegs;  // 输入寄存器（只读状态 + 轴反馈）

    // 名字 -> 起始地址（未命中返回 -1）
    int CoilOf(const std::string& name) const;
    int HoldingOf(const std::string& name) const;

    // 供 LA1 GetMap 下发给上位机（地址表展示/写入校验）
    nlohmann::json ToJson() const;
};

// 依据工程组态 + 变量类型表构建地址表（须在 LoadAndCompile 成功后调用；
// 工程未装载时返回空表）。四个区的地址互相独立，各自从 0 起编。
ModbusMap BuildModbusMap(RuntimeEngine& engine);

// 变量值 <-> 2 个保持寄存器（低字在前）。real=true 按 IEEE754 单精度位型，
// false 按 32 位补码截断。供 Modbus 服务端读写保持寄存器区使用。
void ValueToRegs(const IrValue& value, bool real, std::uint16_t out[2]);
IrValue RegsToValue(const std::uint16_t in[2], bool real);

}  // namespace rt
}  // namespace ladderapp
