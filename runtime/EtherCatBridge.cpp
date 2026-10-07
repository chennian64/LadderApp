// EtherCatBridge 实现：薄封装 + 首轮 wpcap 延迟加载 SEH 保护。
// __try 函数内不得含需要展开的 C++ 对象（C2712），故 SEH 包装层只放 POD。
// fake 模式：不触碰真实硬件/DLL，用 FakeMotor 状态机模拟马达（按真实时间积分），
// 用 map 模拟 IO 位；仅 fake 路径加锁（fakeMtx_），真实路径与原实现一致。
#include "EtherCatBridge.h"

#include <windows.h>

#include <algorithm>
#include <cmath>
#include <thread>

namespace ladderapp {
namespace rt {

namespace {

// fake 回零固定速度（counts/s）：fake 只需验证回零流程，保证快速完成即可
constexpr int32_t kFakeHomeVel = 100000;
// fake 默认加减速（counts/s²）：动作未给 acc/dec 时兜底
constexpr unsigned kFakeAcc = 100000;

// SDO 读写宽度掩码（1/2/4 字节）
std::int32_t SdoSizeMask(int sizeBytes) {
    switch (sizeBytes) {
        case 1: return 0xFF;
        case 2: return 0xFFFF;
        default: return static_cast<std::int32_t>(0xFFFFFFFFu);
    }
}

// 触摸探针 CiA402 对象
constexpr unsigned kProbeControlObj = 0x60B9;  // 控制/状态字
constexpr unsigned kProbePositionObj = 0x60BA; // 锁存位置（int32 counts）

}  // namespace

namespace {

// ---- 首轮调用 SEH 包装：wpcap/Packet 缺失时延迟加载助手抛 SEH 异常 ----
int RawListAdapters() { return ListAllAdapters(); }
int GuardedListAdapters() {
    __try {
        return RawListAdapters();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;  // 延迟加载失败
    }
}
int RawInit(const char* adapter) { return Init(adapter); }
int GuardedInit(const char* adapter) {
    __try {
        return RawInit(adapter);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

const char* kDelayLoadErr =
    "wpcap/Packet 延迟加载失败：系统缺少 WinPcap/Npcap，无法访问 EtherCAT 网卡";

}  // namespace

EtherCatBridge::~EtherCatBridge() {
    if (up_) Exit();
}

// ---- fake 模拟模式 ----

void EtherCatBridge::SetFakeMode(bool enable, int slaveCount) {
    std::lock_guard<std::mutex> lk(fakeMtx_);
    fakeMode_ = enable;
    fakeSlaveCount_ = slaveCount;
    if (!enable) return;  // 保留状态便于关闭再打开；Init 会重新清空
}

// fake 总线往返：把"下发一条运动指令要占住调用线程多久"变成可控量。
// 放在各动作函数的最前面（取 fakeMtx_ 之前），所以这段等待不会把从站状态表也锁住。
void EtherCatBridge::FakeWaitBusRoundTrip() {
    if (fakeActionDelayUs_ <= 0) return;
    std::this_thread::sleep_for(std::chrono::microseconds(fakeActionDelayUs_));
}

void EtherCatBridge::FakeSetInput(int slave, int idx, bool value) {
    std::lock_guard<std::mutex> lk(fakeMtx_);
    if (fakeMode_) fakeIn_[IoKey(slave, idx)] = value;
}

bool EtherCatBridge::FakeGetInput(int slave, int idx) {
    std::lock_guard<std::mutex> lk(fakeMtx_);
    auto it = fakeIn_.find(IoKey(slave, idx));
    return it != fakeIn_.end() && it->second;
}

bool EtherCatBridge::FakeGetOutput(int slave, int idx) {
    std::lock_guard<std::mutex> lk(fakeMtx_);
    auto it = fakeOut_.find(IoKey(slave, idx));
    return it != fakeOut_.end() && it->second;
}

void EtherCatBridge::FakeRampLocked(FakeMotor& m, int32_t targetVel, unsigned acc, double dt) {
    if (acc == 0) { m.vel = targetVel; return; }
    int64_t dv = static_cast<int64_t>(targetVel) - m.vel;
    if (dv == 0) return;
    int64_t step = static_cast<int64_t>(std::llround(static_cast<double>(acc) * dt));
    if (step <= 0) step = 1;
    if (std::abs(dv) <= step) {
        m.vel = targetVel;
    } else {
        m.vel += (dv > 0 ? step : -step);
    }
}

void EtherCatBridge::FakeTickLocked(FakeMotor& m) {
    auto now = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - m.last).count();
    m.last = now;
    if (dt <= 0) return;
    if (dt > 0.1) dt = 0.1;  // 长时间无查询（暂停/挂起）截断，避免位置跳变

    if (m.moving) {
        int32_t remain = m.target - m.pos;
        if (remain == 0) {
            m.moving = false;
            m.vel = 0;
        } else {
            int32_t dir = remain > 0 ? 1 : -1;
            // 加速段：向 ±巡航速度逼近
            FakeRampLocked(m, dir * static_cast<int32_t>(m.cruise), m.acc, dt);
            // 减速点检测：剩余距离 <= 刹车距离（v²/2d）则按 dec 减速
            unsigned d = m.dec != 0 ? m.dec : (m.acc != 0 ? m.acc : kFakeAcc);
            double v = std::abs(static_cast<double>(m.vel));
            if (std::abs(static_cast<double>(remain)) <= v * v / (2.0 * d))
                FakeRampLocked(m, 0, d, dt);  // 保持方向减到 0
            double step = static_cast<double>(m.vel) * dt;
            if (std::abs(step) >= std::abs(static_cast<double>(remain)) || m.vel == 0) {
                m.pos = m.target;  // 到点即停
                m.vel = 0;
                m.moving = false;
            } else {
                m.pos += static_cast<int32_t>(std::llround(step));
            }
        }
    } else if (m.homing) {
        if (m.pos == 0) {
            m.homing = false;
            m.homed = true;
            m.vel = 0;
        } else {
            FakeRampLocked(m, m.pos > 0 ? -kFakeHomeVel : kFakeHomeVel, kFakeAcc, dt);
            int32_t before = m.pos;
            m.pos += static_cast<int32_t>(std::llround(static_cast<double>(m.vel) * dt));
            // 跨过 0 即完成回零
            if ((before > 0 && m.pos <= 0) || (before < 0 && m.pos >= 0)) {
                m.pos = 0;
                m.vel = 0;
                m.homing = false;
                m.homed = true;
            }
        }
    } else if (m.jogging) {
        FakeRampLocked(m, m.jogVel, m.acc != 0 ? m.acc : kFakeAcc, dt);
        m.pos += static_cast<int32_t>(std::llround(static_cast<double>(m.vel) * dt));
    } else {
        m.vel = 0;
    }
}

bool EtherCatBridge::ListAdapters(std::vector<std::string>& out, std::string& err) {
    out.clear();
    int n = GuardedListAdapters();
    if (n < 0) { err = kDelayLoadErr; return false; }
    for (int i = 0; i < n; ++i) {
        const char* a = GetAdapter(i);
        if (a == nullptr) break;  // 约定：越界/空终止
        out.push_back(a);
    }
    return true;
}

bool EtherCatBridge::Init(const std::string& adapter, int& slaveCount, std::string& err) {
    slaveCount = 0;
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        fakeMotors_.clear();
        fakeIn_.clear();
        fakeOut_.clear();
        fakeSdo_.clear();
        slaveCount = fakeSlaveCount_ > 0 ? fakeSlaveCount_ : 1;
        up_ = true;
        return true;
    }
    int r = GuardedInit(adapter.c_str());
    if (r < 0) { err = kDelayLoadErr; return false; }
    if (r <= 0) {
        // Manager::Init 内部已打印具体原因（网卡打不开 / 无从站）
        err = "EtherCAT Init 失败（返回 " + std::to_string(r) + "）: " + adapter;
        return false;
    }
    slaveCount = r;
    up_ = true;
    return true;
}

void EtherCatBridge::SetDCParam(int slave, unsigned cycleTime, int shiftTime) {
    if (up_ && !fakeMode_) ::SetDCParam(static_cast<uint16_t>(slave), cycleTime, shiftTime);
}

void EtherCatBridge::SetHomeParam(int slave, int method, unsigned speedSwitch,
                                  unsigned speedZero, unsigned acc) {
    if (up_ && !fakeMode_) ::SetHomeParam(static_cast<uint16_t>(slave), static_cast<int8_t>(method),
                                          speedSwitch, speedZero, acc);
}

void EtherCatBridge::SetMode(int slave, int mode) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        fakeMotors_[slave].mode = static_cast<std::uint8_t>(mode);
        return;
    }
    if (up_ && !fakeMode_) ::SetMode(static_cast<uint16_t>(slave), static_cast<uint8_t>(mode));
}

void EtherCatBridge::Config() { if (up_ && !fakeMode_) ::Config(); }

void EtherCatBridge::Loop() { if (up_ && !fakeMode_) ::Loop(); }

bool EtherCatBridge::WaitRunStateAll() {
    if (fakeMode_) return true;  // fake：立即全部 OPERATIONAL
    return up_ ? ::WaitRunStateAll() : false;
}

void EtherCatBridge::Exit() {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        fakeMotors_.clear();
        fakeIn_.clear();
        fakeOut_.clear();
        fakeSdo_.clear();
        up_ = false;
        return;
    }
    if (up_) {
        ::Exit();
        up_ = false;
    }
}

int32_t EtherCatBridge::ActPosition(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        FakeTickLocked(m);
        return m.pos;
    }
    return up_ ? ::ActPosition(static_cast<uint16_t>(slave)) : 0;
}
int32_t EtherCatBridge::ActSpeed(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        FakeTickLocked(m);
        return m.vel;
    }
    return up_ ? ::ActSpeed(static_cast<uint16_t>(slave)) : 0;
}
bool EtherCatBridge::IsBusy(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        FakeTickLocked(m);
        return m.moving || m.jogging || m.homing || m.vel != 0;
    }
    return up_ ? ::IsBusy(static_cast<uint16_t>(slave)) : false;
}
bool EtherCatBridge::IsDone(int slave) {
    return !IsBusy(slave);  // fake：空闲即定位完成（真实模式走状态字）
}
bool EtherCatBridge::IsError(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        return fakeMotors_[slave].fault;
    }
    return up_ ? ::IsError(static_cast<uint16_t>(slave)) : false;
}
bool EtherCatBridge::IsHome(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        return fakeMotors_[slave].homed;
    }
    return up_ ? ::IsHome(static_cast<uint16_t>(slave)) : false;
}
bool EtherCatBridge::IsEnable(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        return fakeMotors_[slave].enabled;
    }
    return up_ ? ::IsEnable(static_cast<uint16_t>(slave)) : false;
}
bool EtherCatBridge::IsReady(int slave) {
    if (fakeMode_) return true;  // fake：始终 OPERATIONAL
    return up_ ? ::IsReady(static_cast<uint16_t>(slave)) : false;
}

void EtherCatBridge::Move(int slave, int position, unsigned speed, unsigned acc,
                          unsigned dec, bool abs) {
    if (fakeMode_) {
        FakeWaitBusRoundTrip();
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        FakeTickLocked(m);
        m.moving = true;
        m.jogging = false;
        m.homing = false;
        m.target = abs ? position : m.pos + position;
        m.cruise = speed;
        m.acc = acc;
        m.dec = dec;
        return;
    }
    if (up_) ::Move(static_cast<uint16_t>(slave), position, speed, acc, dec, abs);
}
void EtherCatBridge::JogS(int slave, bool condition, unsigned speed, unsigned acc, unsigned dec) {
    if (fakeMode_) {
        FakeWaitBusRoundTrip();
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        FakeTickLocked(m);
        if (condition) {
            m.jogging = true;
            m.moving = false;
            m.homing = false;
            m.jogVel = static_cast<int32_t>(speed);  // 二补码位型：负速即反向
            m.acc = acc;
            m.dec = dec;
            m.enabled = true;  // 真实 JogS 内部 Enable(slave, condition)
        } else {
            m.jogging = false;
            m.jogVel = 0;
            m.vel = 0;
            m.enabled = false;
        }
        return;
    }
    if (up_) ::JogS(static_cast<uint16_t>(slave), condition, speed, acc, dec);
}
void EtherCatBridge::Home(int slave) {
    if (fakeMode_) {
        FakeWaitBusRoundTrip();
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        FakeTickLocked(m);
        m.homing = true;
        m.moving = false;
        m.jogging = false;
        m.homed = false;
        return;
    }
    if (up_) ::Home(static_cast<uint16_t>(slave));
}
void EtherCatBridge::Enable(int slave, bool enable) {
    if (fakeMode_) {
        FakeWaitBusRoundTrip();
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        FakeTickLocked(m);
        m.enabled = enable;
        if (!enable) {  // 失使能即停（与真实驱动一致）
            m.vel = 0;
            m.moving = false;
            m.jogging = false;
            m.homing = false;
        }
        return;
    }
    if (up_) ::Enable(static_cast<uint16_t>(slave), enable);
}
void EtherCatBridge::Stop(int slave) {
    if (fakeMode_) {
        FakeWaitBusRoundTrip();
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        m.vel = 0;
        m.moving = false;
        m.jogging = false;
        m.homing = false;
        return;
    }
    if (up_) ::Stop(static_cast<uint16_t>(slave));
}

// ---- 故障/诊断 ----

void EtherCatBridge::Reset(int slave) {
    if (fakeMode_) {
        FakeWaitBusRoundTrip();
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        m.fault = false;
        m.faultCode = 0;
        return;
    }
    if (up_) ::Reset(static_cast<uint16_t>(slave));
}
unsigned EtherCatBridge::GetErrorCode(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        return fakeMotors_[slave].faultCode;
    }
    return up_ ? ::GetErrorCode(static_cast<uint16_t>(slave)) : 0u;
}
unsigned EtherCatBridge::GetState(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        FakeTickLocked(m);
        // 拼装 CiA402 状态字（仅 motion 层会读的位）：
        //   bit0 ready / bit1 switched on / bit2 enabled（使能后有效）
        //   bit3 fault（FakeSetFault 注入）/ bit10 target reached（空闲）
        //   bit12.. setpoint 活动位（运动中给 operation-specific bit5/0x400）
        unsigned s = 0;
        if (m.fault) {
            s |= 0x8;  // fault
        } else if (m.enabled) {
            s |= 0x3F;  // ready..operation enabled（含电压/快速停等常通位）
            if (!(m.moving || m.jogging || m.homing || m.vel != 0)) s |= 0x400;
        }
        return s;
    }
    return up_ ? ::GetState(static_cast<uint16_t>(slave)) : 0u;
}
int EtherCatBridge::GetMode(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        return static_cast<int>(fakeMotors_[slave].mode);
    }
    return up_ ? static_cast<int>(::GetMode(static_cast<uint16_t>(slave))) : 0;
}

void EtherCatBridge::FakeSetFault(int slave, bool on, unsigned code) {
    std::lock_guard<std::mutex> lk(fakeMtx_);
    FakeMotor& m = fakeMotors_[slave];
    m.fault = on;
    m.faultCode = on ? code : 0u;
    if (on) {  // 故障即停运动（与真实驱动 fault reaction 一致）
        m.vel = 0;
        m.moving = false;
        m.jogging = false;
        m.homing = false;
        m.enabled = false;
    }
}

// ---- SDO ----

bool EtherCatBridge::SdoRead(int slave, unsigned index, int subindex,
                             int sizeBytes, std::int32_t& value) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        auto it = fakeSdo_.find(SdoKey(slave, index, subindex));
        value = (it != fakeSdo_.end() ? it->second : 0) & SdoSizeMask(sizeBytes);
        return true;  // fake 字典缺省对象按 0 读成功
    }
    if (!up_) return false;
    value = ::GetSDOData(static_cast<uint16_t>(slave), static_cast<uint16_t>(index),
                         static_cast<uint8_t>(subindex), sizeBytes);
    return true;
}
bool EtherCatBridge::SdoWrite(int slave, unsigned index, int subindex,
                              int sizeBytes, std::int32_t value) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        fakeSdo_[SdoKey(slave, index, subindex)] = value & SdoSizeMask(sizeBytes);
        return true;
    }
    if (!up_) return false;
    return ::SetSDOData(static_cast<uint16_t>(slave), static_cast<uint16_t>(index),
                        static_cast<uint8_t>(subindex), value, sizeBytes);
}

// ---- 触摸探针（0x60B9/0x60BA SDO 轮询；PDO 路径留待 Task 12）----

bool EtherCatBridge::ProbeArm(int slave, bool risingEdge, bool /*onlyMeasure*/) {
    if (fakeMode_) {
        FakeWaitBusRoundTrip();
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        FakeTickLocked(m);
        m.probeArmed = true;
        m.probeLatched = false;  // 首次 Poll 以当前位置锁存（见 ProbePoll）
        m.probeLatch = m.pos;
        return true;
    }
    if (!up_) return false;
    // 0x60B9 控制：bit0=探针1使能锁存，bit1=上升沿触发，bit2=下降沿触发
    const std::int32_t ctrl = 0x1 | (risingEdge ? 0x2 : 0x4);
    return ::SetSDOData(static_cast<uint16_t>(slave), kProbeControlObj, 0, ctrl, 2);
}
void EtherCatBridge::ProbeAbort(int slave) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        m.probeArmed = false;
        m.probeLatched = false;
        return;
    }
    if (up_) ::SetSDOData(static_cast<uint16_t>(slave), kProbeControlObj, 0, 0, 2);
}
bool EtherCatBridge::ProbePoll(int slave, bool& triggered, std::int32_t& latchCounts) {
    triggered = false;
    latchCounts = 0;
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        FakeMotor& m = fakeMotors_[slave];
        if (!m.probeArmed) return true;
        if (!m.probeLatched) {  // 布防后首次 Poll：以当前位置确定锁存
            FakeTickLocked(m);
            m.probeLatched = true;
            m.probeLatch = m.pos;
        }
        triggered = true;  // 硬件位保持到撤防/重布防；supervisor 只收口首次
        latchCounts = m.probeLatch;
        return true;
    }
    if (!up_) return false;
    const std::int32_t status =
        ::GetSDOData(static_cast<uint16_t>(slave), kProbeControlObj, 0, 2);
    // 0x60B9 状态：bit1=探针1正沿锁存有效，bit2=负沿锁存有效
    if ((status & 0x6) != 0) {
        triggered = true;
        latchCounts =
            ::GetSDOData(static_cast<uint16_t>(slave), kProbePositionObj, 0, 4);
    }
    return true;
}

bool EtherCatBridge::GetIO(int slave, int idx) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        auto it = fakeIn_.find(IoKey(slave, idx));
        return it != fakeIn_.end() && it->second;
    }
    return up_ ? ::GetIO(static_cast<uint16_t>(slave), static_cast<uint16_t>(idx)) : false;
}
void EtherCatBridge::SetIO(int slave, int idx, bool value) {
    if (fakeMode_) {
        std::lock_guard<std::mutex> lk(fakeMtx_);
        fakeOut_[IoKey(slave, idx)] = value;
        return;
    }
    if (up_) ::SetIO(static_cast<uint16_t>(slave), static_cast<uint16_t>(idx), value);
}

int EtherCatBridge::IoInputBits(int slave) {
    if (fakeMode_) return kFakeIoBits;
    if (!up_) return 0;
    const int32_t n = ::GetInputCount(static_cast<uint16_t>(slave));
    return n > 0 ? static_cast<int>(n) : 0;
}
int EtherCatBridge::IoOutputBits(int slave) {
    if (fakeMode_) return kFakeIoBits;
    if (!up_) return 0;
    const int32_t n = ::GetOutputCount(static_cast<uint16_t>(slave));
    return n > 0 ? static_cast<int>(n) : 0;
}

} // namespace rt
} // namespace ladderapp
