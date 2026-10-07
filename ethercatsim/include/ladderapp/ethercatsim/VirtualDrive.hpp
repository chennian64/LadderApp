// VirtualDrive：虚拟伺服驱动器（符合 CiA402 的对象字典 + 状态机）。
//
// 与主站的契约（EtherCatManager 那边写死的，改这里等于改现场设备）：
//   * 识别靠 SII：IsMotorHC 认 vendorId=0x00100000，productCode 取
//     0x000C010D/0E/12/1E/16/0x000000E2 这几个白名单值之一。
//   * PDO 映射在 EtherCatManager::PO2SOConfig 里运行时用 SDO 写进来：
//       RxPDO 0x1600 = 6060/6040/607A/6081/6083/6084/60FF（23 字节）
//       TxPDO 0x1A00 = 603F/6041/6064/606C（12 字节）
//     正好等于 EtherCatManager.h 里 packed 的 EtherCatOutput / EtherCatInput，
//     所以 field 顺序一个字节都不能挪。
//   * 状态字必须是标准 CiA402 值：0x40（未使能）/0x31（就绪）/0x33（已上电）/
//     0x37（使能）——主站 ScanOp 按 state&0x6F 判断该发什么控制字，非标准值会
//     让它不停地把总线重启一遍。
#pragma once

#include <cstdint>
#include <string>

#include "ladderapp/ethercatsim/VirtualSlave.hpp"

namespace ladderapp {
namespace ecsim {

class VirtualDrive : public VirtualSlave {
public:
    struct DriveConfig {
        std::uint32_t vendorId = 0x00100000;    // EtherCatManager::IsMotorHC 认它
        std::uint32_t productCode = 0x000C0112; // 白名单里的产品码
        std::string name = "LDSim Servo";
        std::uint16_t station = 0;              // 仅面板显示用
        bool hasDc = true;
        std::uint32_t maxProfileSpeed = 1000000;
    };

    bool Init(const DriveConfig& c);

    // ---- 观察 / 注入（面板、单测用；不经过总线）----
    std::int32_t Position() const { return static_cast<std::int32_t>(pos_); }
    std::int32_t Velocity() const { return static_cast<std::int32_t>(vel_); }
    std::uint16_t StatusWord() const { return status_; }
    std::uint16_t ControlWord() const { return controlWord_; }
    std::uint8_t Mode() const { return mode_; }
    std::uint16_t ErrorCode() const { return errorCode_; }
    void InjectError(std::uint16_t code);   // 像真机那样报故障（运动立即停）
    void ClearError();

protected:
    bool DeviceOdRead(std::uint16_t idx, std::uint8_t sub,
                      std::vector<std::uint8_t>& out) const override;
    bool DeviceOdWrite(std::uint16_t idx, std::uint8_t sub,
                       const std::vector<std::uint8_t>& in) override;
    void Step(double dt) override;

private:
    enum RunState { kOff, kReady, kSwitchedOn, kEnabled, kFault };

    void UpdateStateMachine();
    void UpdateMotion(double dt);
    void LoadDefaultMapping();
    std::uint16_t ComputeStatusWord() const;

    // 对象字典的实时对象
    std::uint16_t controlWord_ = 0x0000;
    std::uint16_t errorCode_ = 0x0000;
    std::uint8_t mode_ = 1;                 // 0x6060
    std::int32_t targetPosition_ = 0;       // 0x607A
    std::int32_t homeOffset_ = 0;           // 0x607C
    std::uint32_t profileVelocity_ = 100000;  // 0x6081
    std::uint32_t profileAccel_ = 1000000;    // 0x6083
    std::uint32_t profileDecel_ = 1000000;    // 0x6084
    std::uint32_t maxProfileSpeed_ = 1000000; // 0x607F
    std::int32_t targetVelocity_ = 0;       // 0x60FF
    std::int8_t homeMethod_ = 0;            // 0x6098
    std::uint32_t homeSpeedSwitch_ = 10000; // 0x6099:1
    std::uint32_t homeSpeedZero_ = 1000;    // 0x6099:2
    std::uint32_t homeAccel_ = 100000;      // 0x609A
    // 触摸探针 0x60B9/0x60BA
    bool probeArmed_ = false;
    bool probeLatched_ = false;
    std::int32_t probeLatch_ = 0;

    // 运行状态
    RunState run_ = kOff;
    bool fault_ = false;
    bool prevFaultReset_ = false;
    bool prevSetpointBit_ = false;
    bool moving_ = false;
    bool homing_ = false;
    bool homed_ = false;
    bool targetReached_ = true;
    bool setpointAck_ = false;
    std::uint16_t status_ = 0x0040;
    double pos_ = 0.0;
    double vel_ = 0.0;
    double target_ = 0.0;   // 当前正在追的绝对目标（已处理相对/绝对）
};

}  // namespace ecsim
}  // namespace ladderapp
