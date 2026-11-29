// VirtualDrive 实现：CiA402 对象字典 + 状态机 + 运动积分。
#include "ladderapp/ethercatsim/VirtualDrive.hpp"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace ladderapp {
namespace ecsim {

namespace {

constexpr std::uint16_t kOdErrorCode = 0x603F;
constexpr std::uint16_t kOdControlWord = 0x6040;
constexpr std::uint16_t kOdStatusWord = 0x6041;
constexpr std::uint16_t kOdModesOp = 0x6060;
constexpr std::uint16_t kOdModesDisp = 0x6061;
constexpr std::uint16_t kOdPosActual = 0x6064;
constexpr std::uint16_t kOdVelActual = 0x606C;
constexpr std::uint16_t kOdTargetPos = 0x607A;
constexpr std::uint16_t kOdHomeOffset = 0x607C;
constexpr std::uint16_t kOdMaxProfile = 0x607F;
constexpr std::uint16_t kOdProfileVel = 0x6081;
constexpr std::uint16_t kOdProfileAcc = 0x6083;
constexpr std::uint16_t kOdProfileDec = 0x6084;
constexpr std::uint16_t kOdHomeMethod = 0x6098;
constexpr std::uint16_t kOdHomeSpeed = 0x6099;
constexpr std::uint16_t kOdHomeAcc = 0x609A;
constexpr std::uint16_t kOdTargetVel = 0x60FF;
constexpr std::uint16_t kOdProbe = 0x60B9;
constexpr std::uint16_t kOdProbePos = 0x60BA;

// 小端拆字节（对象字典里所有值都按小端存）
void PutLe(std::vector<std::uint8_t>& out, std::uint64_t v, std::size_t bytes) {
    for (std::size_t i = 0; i < bytes; ++i)
        out.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF));
}
std::uint32_t TakeLe(const std::vector<std::uint8_t>& in) {
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < in.size() && i < 4; ++i)
        v |= static_cast<std::uint32_t>(in[i]) << (8 * i);
    return v;
}
std::int32_t AsSigned32(std::uint32_t v) { return static_cast<std::int32_t>(v); }

}  // namespace

bool VirtualDrive::Init(const DriveConfig& c) {
    Config esc;
    esc.identity.vendorId = c.vendorId;
    esc.identity.productCode = c.productCode;
    esc.identity.revision = 0x00010000;
    esc.identity.serial = 1;
    esc.identity.name = c.name;
    esc.identity.hasMailbox = true;
    esc.identity.hasDc = c.hasDc;
    esc.fmmuCount = 4;
    esc.smCount = 4;
    esc.ramKb = 8;
    // SM0/SM1 邮箱；SM2 输出（主→从）、SM3 输入（从→主）
    SmSetting mbxOut{0x1000, 128, 0x26, 0x00, 0x01, 0x00};
    SmSetting mbxIn{0x1080, 128, 0x22, 0x00, 0x01, 0x00};
    SmSetting pdOut{0x1100, 128, 0x24, 0x00, 0x01, 0x00};
    SmSetting pdIn{0x1180, 128, 0x20, 0x00, 0x01, 0x00};
    esc.sms = {mbxOut, mbxIn, pdOut, pdIn};
    Load(esc);
    maxProfileSpeed_ = c.maxProfileSpeed;
    LoadDefaultMapping();
    return true;
}

void VirtualDrive::LoadDefaultMapping() {
    // 与主站 PO2SOConfig 逐字节一致（见文件头注释）
    const std::uint8_t one = 1, seven = 7, four = 4;
    const std::uint16_t rxPdo = 0x1600, txPdo = 0x1A00;
    std::vector<std::uint8_t> two;
    PutLe(two, rxPdo, 2);
    SdoWrite(0x1C12, 0, std::vector<std::uint8_t>{one});
    SdoWrite(0x1C12, 1, two);
    SdoWrite(rxPdo, 0, std::vector<std::uint8_t>{seven});
    const std::uint32_t rxEntries[7] = {0x60600008, 0x60400010, 0x607A0020, 0x60810020,
                                        0x60830020, 0x60840020, 0x60FF0020};
    for (std::uint8_t i = 0; i < 7; ++i) {
        std::vector<std::uint8_t> e;
        PutLe(e, rxEntries[i], 4);
        SdoWrite(rxPdo, static_cast<std::uint8_t>(i + 1), e);
    }
    two.clear();
    PutLe(two, txPdo, 2);
    SdoWrite(0x1C13, 0, std::vector<std::uint8_t>{one});
    SdoWrite(0x1C13, 1, two);
    SdoWrite(txPdo, 0, std::vector<std::uint8_t>{four});
    const std::uint32_t txEntries[4] = {0x603F0010, 0x60410010, 0x60640020, 0x606C0020};
    for (std::uint8_t i = 0; i < 4; ++i) {
        std::vector<std::uint8_t> e;
        PutLe(e, txEntries[i], 4);
        SdoWrite(txPdo, static_cast<std::uint8_t>(i + 1), e);
    }
}

bool VirtualDrive::DeviceOdRead(std::uint16_t idx, std::uint8_t sub,
                                std::vector<std::uint8_t>& out) const {
    if (sub != 0 && idx != kOdHomeSpeed) return false;
    switch (idx) {
        case kOdErrorCode: PutLe(out, errorCode_, 2); return true;
        case kOdControlWord: PutLe(out, controlWord_, 2); return true;
        case kOdStatusWord: PutLe(out, ComputeStatusWord(), 2); return true;
        case kOdModesOp: PutLe(out, mode_, 1); return true;
        case kOdModesDisp: PutLe(out, mode_, 1); return true;
        case kOdPosActual: PutLe(out, static_cast<std::uint32_t>(static_cast<std::int32_t>(pos_)), 4); return true;
        case kOdVelActual: PutLe(out, static_cast<std::uint32_t>(static_cast<std::int32_t>(vel_)), 4); return true;
        case kOdTargetPos: PutLe(out, static_cast<std::uint32_t>(targetPosition_), 4); return true;
        case kOdHomeOffset: PutLe(out, static_cast<std::uint32_t>(homeOffset_), 4); return true;
        case kOdMaxProfile: PutLe(out, maxProfileSpeed_, 4); return true;
        case kOdProfileVel: PutLe(out, profileVelocity_, 4); return true;
        case kOdProfileAcc: PutLe(out, profileAccel_, 4); return true;
        case kOdProfileDec: PutLe(out, profileDecel_, 4); return true;
        case kOdTargetVel: PutLe(out, static_cast<std::uint32_t>(targetVelocity_), 4); return true;
        case kOdHomeMethod: PutLe(out, static_cast<std::uint8_t>(homeMethod_), 1); return true;
        case kOdHomeSpeed:
            if (sub == 1) { PutLe(out, homeSpeedSwitch_, 4); return true; }
            if (sub == 2) { PutLe(out, homeSpeedZero_, 4); return true; }
            return false;
        case kOdHomeAcc: PutLe(out, homeAccel_, 4); return true;
        case kOdProbe: {
            // 状态字：bit0 已布防；已布防后首次读即锁存当前位置（无外部触发源，
            // 与 runtime 里 fake 的"确定即触发"一致）
            auto* self = const_cast<VirtualDrive*>(this);
            std::uint16_t v = probeArmed_ ? 0x0001 : 0x0000;
            if (probeArmed_ && !probeLatched_) {
                self->probeLatched_ = true;
                self->probeLatch_ = static_cast<std::int32_t>(pos_);
            }
            if (probeArmed_ && probeLatched_) v |= 0x0002;  // 正沿锁存有效
            PutLe(out, v, 2);
            return true;
        }
        case kOdProbePos: PutLe(out, static_cast<std::uint32_t>(probeLatch_), 4); return true;
        default:
            return false;
    }
}

bool VirtualDrive::DeviceOdWrite(std::uint16_t idx, std::uint8_t sub,
                                 const std::vector<std::uint8_t>& in) {
    if (in.empty()) return false;
    const std::uint32_t v = TakeLe(in);
    switch (idx) {
        case kOdControlWord: controlWord_ = static_cast<std::uint16_t>(v); return true;
        case kOdModesOp:
            mode_ = static_cast<std::uint8_t>(v);
            if (mode_ != 6) homing_ = false;
            return true;
        case kOdTargetPos: targetPosition_ = AsSigned32(v); return true;
        case kOdHomeOffset: homeOffset_ = AsSigned32(v); return true;
        case kOdMaxProfile: maxProfileSpeed_ = v; return true;
        case kOdProfileVel: profileVelocity_ = v; return true;
        case kOdProfileAcc: profileAccel_ = v; return true;
        case kOdProfileDec: profileDecel_ = v; return true;
        case kOdTargetVel: targetVelocity_ = AsSigned32(v); return true;
        case kOdHomeMethod: homeMethod_ = static_cast<std::int8_t>(v & 0xFF); return true;
        case kOdHomeSpeed:
            if (sub == 1) { homeSpeedSwitch_ = v; return true; }
            if (sub == 2) { homeSpeedZero_ = v; return true; }
            return false;
        case kOdHomeAcc: homeAccel_ = v; return true;
        case kOdProbe: {
            probeArmed_ = (v & 0x01) != 0;
            if (probeArmed_) probeLatched_ = false;
            return true;
        }
        default:
            return false;
    }
}

std::uint16_t VirtualDrive::ComputeStatusWord() const {
    if (fault_) return 0x0008;  // Fault
    std::uint16_t base = 0x0040;
    switch (run_) {
        case kOff: base = 0x0040; break;
        case kReady: base = 0x0031; break;
        case kSwitchedOn: base = 0x0033; break;
        case kEnabled: base = 0x0037; break;
        case kFault: base = 0x0008; break;
    }
    // 高字节的 operation-mode-specific 位（不干扰主站的 state&0x6F 判断）
    if (targetReached_) base |= 0x0400;   // target reached
    if (setpointAck_) base |= 0x1000;     // set-point acknowledge（握手用）
    if (homed_) base |= 0x8000;           // homing attained
    return base;
}

void VirtualDrive::InjectError(std::uint16_t code) {
    fault_ = true;
    errorCode_ = code == 0 ? 0x1000 : code;
    moving_ = false;
    homing_ = false;
    vel_ = 0.0;
    run_ = kFault;
}

void VirtualDrive::ClearError() {
    fault_ = false;
    errorCode_ = 0;
    if (run_ == kFault) run_ = kOff;
}

void VirtualDrive::UpdateStateMachine() {
    const bool resetBit = (controlWord_ & 0x0080) != 0;
    if (fault_) {
        if (resetBit && !prevFaultReset_) {  // bit7 上升沿清故障（真机同样要求边沿）
            ClearError();
        }
        prevFaultReset_ = resetBit;
        prevSetpointBit_ = (controlWord_ & 0x0010) != 0;
        return;
    }
    prevFaultReset_ = resetBit;
    // CiA402 控制字位：0x01 合闸、0x02 使能电压、0x04 快速停、0x08 使能运行
    if (!(controlWord_ & 0x02)) run_ = kOff;
    else if (!(controlWord_ & 0x01)) run_ = kReady;
    else if (!(controlWord_ & 0x04)) run_ = kReady;   // 快速停有效
    else if (!(controlWord_ & 0x08)) run_ = kSwitchedOn;
    else run_ = kEnabled;

    // 新设定值握手：bit4 上升沿锁存目标（相对/绝对由 bit6 决定）
    const bool setpoint = (controlWord_ & 0x0010) != 0;
    if (setpoint && !prevSetpointBit_ && run_ == kEnabled) {
        if (mode_ == 1) {
            target_ = (controlWord_ & 0x0040) ? pos_ + static_cast<double>(targetPosition_)
                                             : static_cast<double>(targetPosition_);
            moving_ = true;
            targetReached_ = false;
        } else if (mode_ == 6) {
            homing_ = true;
            homed_ = false;
            targetReached_ = false;
        }
    }
    setpointAck_ = setpoint;
    prevSetpointBit_ = setpoint;
}

void VirtualDrive::UpdateMotion(double dt) {
    const bool powered = run_ == kEnabled && !fault_ && (controlWord_ & 0x0100) == 0;
    if (!powered) {
        moving_ = false;
        homing_ = false;
    }
    double targetVel = 0.0;
    if (powered) {
        switch (mode_) {
            case 1: {  // 轮廓位置模式：先判断还要不要继续跑
                const double remain = target_ - pos_;
                if (moving_ && std::fabs(remain) > 0.5) {
                    const double cruise = std::min<double>(profileVelocity_, maxProfileSpeed_);
                    const double dir = remain > 0 ? 1.0 : -1.0;
                    const double brakeDist = vel_ * vel_ / (2.0 * std::max<double>(1.0, profileDecel_));
                    targetVel = std::fabs(remain) <= brakeDist ? 0.0 : dir * cruise;
                }
                break;
            }
            case 3:  // 轮廓速度模式
                targetVel = std::clamp(static_cast<double>(targetVelocity_),
                                       -static_cast<double>(maxProfileSpeed_),
                                       static_cast<double>(maxProfileSpeed_));
                break;
            case 6:  // 回零模式
                if (homing_) {
                    const double remain = homeOffset_ - pos_;
                    targetVel = std::fabs(remain) < 1.0
                                    ? 0.0
                                    : (remain > 0 ? 1.0 : -1.0) *
                                          static_cast<double>(homeSpeedSwitch_);
                }
                break;
            default:
                break;
        }
    }
    // 梯形加减速 + 位置积分
    const double acc = std::max<double>(1.0, targetVel > vel_ ? profileAccel_ : profileDecel_);
    const double step = acc * dt;
    const double dv = targetVel - vel_;
    if (std::fabs(dv) <= step || step <= 0.0) vel_ = targetVel;
    else vel_ += dv > 0 ? step : -step;
    const double prevRemain = target_ - pos_;
    pos_ += vel_ * dt;

    // 到点 / 回零到位收尾（检测接近或跨越目标点，避免起步 vel_==0 时误判瞬移）
    if (moving_) {
        const double remain = target_ - pos_;
        const bool crossed =
            (prevRemain > 0.0 && remain <= 0.0) || (prevRemain < 0.0 && remain >= 0.0);
        if (std::fabs(remain) < 0.5 || crossed) {
            pos_ = target_;
            vel_ = 0.0;
            moving_ = false;
        }
    }
    if (homing_ && std::fabs(pos_ - homeOffset_) < 1.0) {
        pos_ = homeOffset_;
        vel_ = 0.0;
        homing_ = false;
        homed_ = true;
    }
    if (mode_ == 1) targetReached_ = (!moving_ && std::fabs(vel_) < 1.0);
    else if (mode_ == 3) targetReached_ = true;
    else targetReached_ = !homing_;
}

void VirtualDrive::Step(double dt) {
    UpdateStateMachine();
    UpdateMotion(dt);
    status_ = ComputeStatusWord();
}

}  // namespace ecsim
}  // namespace ladderapp
