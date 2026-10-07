// VirtualIo：虚拟数字量 IO 端子（EK1100 风格 EtherCAT 端子排的模型）。
//
// 主站这边的约定全在 EtherCatManager 里，改这里等于改现场模块：
//   * 识别：**不是运动从站、且带输入/输出 PDO 位**即判为 IO（IsIO 按过程数据
//     拓扑判定，不再比 eep_man/eep_id；见 EtherCatManager::IsIO 的注释）。本模拟
//     从站同样满足这一条，故仍被识别。下面那两个 vendorId/productCode 只是它对外
//     宣称的身份，主站判定已不依赖它们。
//   * 组态：ConfigIO 读 0xF050:0 取槽位数、0xF050:i 取各槽模块代号，再把同样的值
//     写回 0xF030:0/i 表示"确认"。代号：0x620=16DI/16DO、0x626=32DI、0x622=32DO
//     （名字来自它们自己写的 1616A/3200A/0032A）。
//   * PDO：RxPDO 第一个是 0x16FF（映射 0xF200:0 控制字），TxPDO 第一个是 0x1AFF
//     （映射 0xF100:0 状态字）；每个 DI 槽再贡献一条 0x1Axx（映射 0x6000+n*16），
//     每个 DO 槽贡献一条 0x16xx（映射 0x7000+n*16），都是 subindex 0、16 位。
//   * 读写：GetIO/SetIO 都是 "%IX 位 **跨过前 2 字节**" —— 那 2 字节正是过程映像
//     里开头的 0xF100/0xF200 状态/控制字，所以数据流 hop: 每个 DI 字 = 16 个通道。
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "ladderapp/ethercatsim/VirtualSlave.hpp"

namespace ladderapp {
namespace ecsim {

class VirtualIo : public VirtualSlave {
public:
    // 槽位模块代号（EtherCatManager::ConfigIO 的 switch）
    enum SlotType : std::uint32_t {
        kSlot1616A = 0x620,  // 16 入 + 16 出
        kSlot3200A = 0x626,  // 32 入
        kSlot0032A = 0x622   // 32 出
    };

    struct IoConfig {
        std::uint32_t vendorId = 0x00884443;
        std::uint32_t productCode = 0x00000B6;
        std::string name = "LDSim IO";
        std::vector<std::uint32_t> slots = {kSlot1616A};
        bool hasDc = true;
    };

    bool Init(const IoConfig& c);

    // ---- 面板/测试侧：按"第 idx 个通道"操作（与 GetIO/SetIO 同一套编号）----
    void SetInputBit(std::size_t idx, bool on);
    bool InputBit(std::size_t idx) const;
    bool OutputBit(std::size_t idx) const;
    std::size_t InputCount() const { return inputWords_ * 16; }
    std::size_t OutputCount() const { return outputWords_ * 16; }
    const std::vector<std::uint16_t>& InputWords() const { return di_; }
    const std::vector<std::uint16_t>& OutputWords() const { return do_; }

protected:
    bool DeviceOdRead(std::uint16_t idx, std::uint8_t sub,
                      std::vector<std::uint8_t>& out) const override;
    bool DeviceOdWrite(std::uint16_t idx, std::uint8_t sub,
                       const std::vector<std::uint8_t>& in) override;
    void Step(double dt) override {}

private:
    void LoadDefaultMapping();
    std::vector<std::uint32_t> slots_;
    std::vector<std::uint16_t> di_;
    std::vector<std::uint16_t> do_;
    std::size_t inputWords_ = 0;
    std::size_t outputWords_ = 0;
    std::vector<std::uint32_t> slotConfig_;  // 0xF030 收到的组态回写
};

}  // namespace ecsim
}  // namespace ladderapp
