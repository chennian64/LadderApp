#include "FakeMotionBackend.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <thread>

#include "ladderapp/motion/AxisSupervisor.hpp"  // DecodeSdoParameter

namespace ladderapp {
namespace rt {

namespace {
constexpr std::int64_t kFakeHomeVel = 100000;  // counts/s，回零固定速率
constexpr std::int64_t kFakeAcc = 100000;      // counts/s^2，缺省加减速度
}  // namespace

FakeMotionBackend::FakeMotionBackend(std::size_t axisCount)
    : axes_(axisCount) {}

FakeMotionBackend::FakeAxis* FakeMotionBackend::Ax(McAxisId axis) {
    if (axis < 0 || axis >= static_cast<McAxisId>(axes_.size())) return nullptr;
    return &axes_[static_cast<std::size_t>(axis)];
}
const FakeMotionBackend::FakeAxis* FakeMotionBackend::Ax(McAxisId axis) const {
    if (axis < 0 || axis >= static_cast<McAxisId>(axes_.size())) return nullptr;
    return &axes_[static_cast<std::size_t>(axis)];
}

void FakeMotionBackend::WaitBusRoundTrip() {
    if (actionDelayUs_ <= 0) return;
    std::this_thread::sleep_for(std::chrono::microseconds(actionDelayUs_));
}

std::int64_t FakeMotionBackend::SdoMask(int sizeBytes) {
    switch (sizeBytes) {
        case 1: return 0xFFLL;
        case 2: return 0xFFFFLL;
        case 4: return 0xFFFFFFFFLL;
        default: return -1;  // 全掩码（非法宽度在调用方已拒）
    }
}

// 速度斜坡：acc==0 瞬达；步长按显式 dt 取整，最小 1 count/s
void FakeMotionBackend::Ramp(FakeAxis& m, std::int64_t targetVel,
                             std::int64_t acc, double dt) {
    if (acc == 0) { m.vel = targetVel; return; }
    std::int64_t dv = targetVel - m.vel;
    if (dv == 0) return;
    std::int64_t step = static_cast<std::int64_t>(
        std::llround(static_cast<double>(acc) * dt));
    if (step <= 0) step = 1;
    if (std::abs(dv) <= step) {
        m.vel = targetVel;
    } else {
        m.vel += (dv > 0 ? step : -step);
    }
}

void FakeMotionBackend::StepAxis(FakeAxis& m, double dt) {
    if (dt <= 0) return;
    if (dt > 0.1) dt = 0.1;  // 暂停/挂起后首拍截断，避免位置跳变

    if (m.cspEnabled) {
        // CSP（mode 8）：每拍绝对目标流，fake 驱动器理想跟踪
        m.pos = m.cspTarget;
        m.vel = 0;
        m.moving = false;
        m.jogging = false;
        m.homing = false;
        return;
    }
    if (m.fault) { m.vel = 0; return; }

    if (m.moving) {
        std::int64_t remain = m.target - m.pos;
        if (remain == 0) {
            m.moving = false;
            m.vel = 0;
        } else {
            const std::int64_t dir = remain > 0 ? 1 : -1;
            Ramp(m, dir * m.cruise, m.acc != 0 ? m.acc : kFakeAcc, dt);
            // 减速点：剩余距离 <= v^2/(2d)
            const std::int64_t d = m.dec != 0 ? m.dec
                                              : (m.acc != 0 ? m.acc : kFakeAcc);
            const double v = static_cast<double>(std::abs(m.vel));
            if (std::abs(static_cast<double>(remain)) <= v * v / (2.0 * static_cast<double>(d)))
                Ramp(m, 0, d, dt);
            const double step = static_cast<double>(m.vel) * dt;
            if (std::abs(step) >= std::abs(static_cast<double>(remain)) || m.vel == 0) {
                m.pos = m.target;  // 到点即停
                m.vel = 0;
                m.moving = false;
            } else {
                m.pos += static_cast<std::int64_t>(std::llround(step));
            }
        }
    } else if (m.homing) {
        if (m.pos == 0) {
            m.homing = false;
            m.homed = true;
            m.vel = 0;
        } else {
            Ramp(m, m.pos > 0 ? -kFakeHomeVel : kFakeHomeVel, kFakeAcc, dt);
            const std::int64_t before = m.pos;
            m.pos += static_cast<std::int64_t>(
                std::llround(static_cast<double>(m.vel) * dt));
            if ((before > 0 && m.pos <= 0) || (before < 0 && m.pos >= 0)) {
                m.pos = 0;
                m.vel = 0;
                m.homing = false;
                m.homed = true;
            }
        }
    } else if (m.jogging) {
        Ramp(m, m.jogVel, m.acc != 0 ? m.acc : kFakeAcc, dt);
        m.pos += static_cast<std::int64_t>(
            std::llround(static_cast<double>(m.vel) * dt));
    } else {
        m.vel = 0;
    }
}

void FakeMotionBackend::Step(double dt) {
    for (FakeAxis& m : axes_) StepAxis(m, dt);
}

// ---- 反馈 ----

std::int64_t FakeMotionBackend::PositionCounts(McAxisId axis) const {
    const FakeAxis* m = Ax(axis);
    return m ? m->pos : 0;
}
std::int64_t FakeMotionBackend::VelocityCounts(McAxisId axis) const {
    const FakeAxis* m = Ax(axis);
    return m ? m->vel : 0;
}
bool FakeMotionBackend::IsBusyAxis(McAxisId axis) const {
    const FakeAxis* m = Ax(axis);
    return m && (m->moving || m->jogging || m->homing || m->vel != 0);
}
bool FakeMotionBackend::IsErrorAxis(McAxisId axis) const {
    const FakeAxis* m = Ax(axis);
    return m && m->fault;
}
bool FakeMotionBackend::IsHomeAxis(McAxisId axis) const {
    const FakeAxis* m = Ax(axis);
    return m && m->homed;
}
bool FakeMotionBackend::IsEnabledAxis(McAxisId axis) const {
    const FakeAxis* m = Ax(axis);
    return m && m->enabled;
}

// ---- CiA402 状态机/使能 ----

BackendResult FakeMotionBackend::Enable(McAxisId axis, bool, bool) {
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    WaitBusRoundTrip();
    m->enabled = true;
    return {};
}
BackendResult FakeMotionBackend::Disable(McAxisId axis) {
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    WaitBusRoundTrip();
    m->enabled = false;  // 失使能即停（与真实驱动/bridge fake 一致）
    m->vel = 0;
    m->moving = false;
    m->jogging = false;
    m->homing = false;
    m->cspEnabled = false;
    return {};
}
BackendResult FakeMotionBackend::Reset(McAxisId axis) {
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    WaitBusRoundTrip();
    m->fault = false;
    m->faultCode = 0;
    return {};
}

BackendResult FakeMotionBackend::Stop(McAxisId axis, std::int64_t) {
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    WaitBusRoundTrip();
    m->vel = 0;
    m->moving = false;
    m->jogging = false;
    m->homing = false;
    return {};
}
BackendResult FakeMotionBackend::HaltRaw(McAxisId axis) {
    // fake 不区分 Stop/Halt 驱动序列：立即停，"不锁定"由 supervisor 保证
    return Stop(axis, 0);
}

BackendResult FakeMotionBackend::Home(const HomeReq& req) {
    FakeAxis* m = Ax(req.axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    WaitBusRoundTrip();
    m->homing = true;
    m->moving = false;
    m->jogging = false;
    m->homed = false;
    return {};
}
BackendResult FakeMotionBackend::ProfileMove(const ProfileMoveReq& req) {
    FakeAxis* m = Ax(req.axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    WaitBusRoundTrip();
    m->moving = true;
    m->jogging = false;
    m->homing = false;
    m->target = req.relative ? m->pos + req.targetCounts : req.targetCounts;
    m->cruise = std::max<std::int64_t>(0, req.velocityCountsPerSec);
    m->acc = std::max<std::int64_t>(0, req.accelCountsPerSec2);
    m->dec = std::max<std::int64_t>(0, req.decelCountsPerSec2);
    return {};
}
BackendResult FakeMotionBackend::VelMove(const VelocityMoveReq& req) {
    FakeAxis* m = Ax(req.axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    WaitBusRoundTrip();
    if (req.velocityCountsPerSec == 0) {
        m->jogging = false;  // condition=FALSE：速度模式停车
        m->jogVel = 0;
        m->vel = 0;
    } else {
        m->jogging = true;
        m->moving = false;
        m->homing = false;
        m->jogVel = req.velocityCountsPerSec;
        m->acc = std::max<std::int64_t>(0, req.accelCountsPerSec2);
        m->dec = std::max<std::int64_t>(0, req.decelCountsPerSec2);
    }
    return {};
}
BackendResult FakeMotionBackend::SetPosOffset(McAxisId axis,
                                              std::int64_t offsetCounts) {
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    // 软件坐标基准平移：驱动侧无运动，fake 直接挪反馈位置
    m->pos += offsetCounts;
    return {};
}

// ---- SDO（内存字典 + 宽度掩码；缺省对象读 0 成功，语义同 bridge fake）----

BackendResult FakeMotionBackend::SdoRead(McAxisId axis,
                                         std::uint32_t parameterNumber,
                                         int sizeBytes, std::int64_t& value) {
    value = 0;
    if (!Ax(axis)) return {motion::ErrorId::BackendUnavailable, 0};
    motion::SdoPacking pk;
    if (!motion::DecodeSdoParameter(parameterNumber, pk))
        return {motion::ErrorId::InvalidParameter, 0};
    auto it = sdo_.find(SdoKey{axis, pk.index, pk.subindex});
    if (it != sdo_.end()) value = it->second & SdoMask(sizeBytes);
    return {};
}
BackendResult FakeMotionBackend::SdoWrite(McAxisId axis,
                                          std::uint32_t parameterNumber,
                                          int sizeBytes, std::int64_t value) {
    if (!Ax(axis)) return {motion::ErrorId::BackendUnavailable, 0};
    motion::SdoPacking pk;
    if (!motion::DecodeSdoParameter(parameterNumber, pk))
        return {motion::ErrorId::InvalidParameter, 0};
    sdo_[SdoKey{axis, pk.index, pk.subindex}] = value & SdoMask(sizeBytes);
    return {};
}

// ---- 触摸探针：布防后首次 Poll 以当前位置锁存（无外部触发源，确定即触发）----

BackendResult FakeMotionBackend::ProbeArm(McAxisId axis, bool, bool) {
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    WaitBusRoundTrip();
    m->probeArmed = true;
    m->probeLatched = false;
    m->probeLatch = m->pos;
    return {};
}
BackendResult FakeMotionBackend::ProbeAbort(McAxisId axis) {
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    m->probeArmed = false;
    m->probeLatched = false;
    return {};
}
BackendResult FakeMotionBackend::ProbePoll(McAxisId axis, bool& triggered,
                                           std::int64_t& latchCounts) {
    triggered = false;
    latchCounts = 0;
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    if (!m->probeArmed) return {};
    if (!m->probeLatched) {  // 布防后首次 Poll：以当前位置确定锁存
        m->probeLatched = true;
        m->probeLatch = m->pos;
    }
    triggered = true;  // 硬件位保持到撤防/重布防；supervisor 只收口首次
    latchCounts = m->probeLatch;
    return {};
}

// ---- CSP（mode 8）fake：使能后逐拍目标理想跟踪（正式序列 Task 12）----

BackendResult FakeMotionBackend::CspEnable(McAxisId axis, bool enabled) {
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    WaitBusRoundTrip();
    m->cspEnabled = enabled;
    m->enabled = enabled;
    if (enabled) {
        m->cspTarget = m->pos;  // 进入 CSP 先原地稳住
        m->moving = false;
        m->jogging = false;
        m->homing = false;
    }
    return {};
}
BackendResult FakeMotionBackend::CspSetTarget(McAxisId axis,
                                              std::int32_t targetCounts) {
    FakeAxis* m = Ax(axis);
    if (!m) return {motion::ErrorId::BackendUnavailable, 0};
    if (!m->cspEnabled) return {motion::ErrorId::CspModeFailed, 0};
    m->cspTarget = targetCounts;
    return {};
}

}  // namespace rt
}  // namespace ladderapp
