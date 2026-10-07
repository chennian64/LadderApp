#include "EtherCatMotionBackend.h"

#include <algorithm>
#include <cstdint>

#include "EtherCatBridge.h"
#include "ladderapp/motion/AxisSupervisor.hpp"  // DecodeSdoParameter / SdoPacking

namespace ladderapp {
namespace rt {

namespace {

constexpr std::int64_t kInt32Min = -2147483648LL;
constexpr std::int64_t kInt32Max = 2147483647LL;
constexpr std::uint64_t kUint32Max = 0xFFFFFFFFu;

// counts 域动作参数夹取（motion 层已做量程校验，这里是总线 API 前最后一道防御）
bool InInt32(std::int64_t v) { return v >= kInt32Min && v <= kInt32Max; }
unsigned ClampU32(std::int64_t v) {
    if (v < 0) return 0;
    return static_cast<unsigned>(std::min<std::uint64_t>(static_cast<std::uint64_t>(v),
                                                         kUint32Max));
}

}  // namespace

EtherCatMotionBackend::EtherCatMotionBackend(EtherCatBridge& bridge,
                                             std::vector<int> slaveByAxis)
    : bridge_(bridge), slaveByAxis_(std::move(slaveByAxis)) {}

bool EtherCatMotionBackend::ResolveSlave(McAxisId axis, int& slave) const {
    if (axis < 0 || axis >= static_cast<McAxisId>(slaveByAxis_.size()))
        return false;
    slave = slaveByAxis_[static_cast<std::size_t>(axis)];
    return slave >= 0;
}

bool EtherCatMotionBackend::IsUp() const {
    return bridge_.Up();
}

BackendResult EtherCatMotionBackend::Enable(McAxisId axis, bool, bool) {
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    bridge_.Enable(slave, true);
    return {};
}
BackendResult EtherCatMotionBackend::Disable(McAxisId axis) {
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    bridge_.Enable(slave, false);
    return {};
}
BackendResult EtherCatMotionBackend::Reset(McAxisId axis) {
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    bridge_.Reset(slave);
    return {};
}

BackendResult EtherCatMotionBackend::Stop(McAxisId axis, std::int64_t) {
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    // DLL Stop 只打 halt/stop controlword，减速度剖面沿用最近一次 Move 的 dec；
    // motion 层自身状态机已按 decel 规划并在反馈上判定到位。
    bridge_.Stop(slave);
    return {};
}
BackendResult EtherCatMotionBackend::HaltRaw(McAxisId axis) {
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    // DLL 无独立 Halt 通道：减速到停一致，"不锁定"由 motion 层状态机保证。
    bridge_.Stop(slave);
    return {};
}

BackendResult EtherCatMotionBackend::Home(const HomeReq& req) {
    int slave = -1;
    if (!ResolveSlave(req.axis, slave))
        return {motion::ErrorId::BackendUnavailable, 0};
    bridge_.Home(slave);
    return {};
}
BackendResult EtherCatMotionBackend::ProfileMove(const ProfileMoveReq& req) {
    int slave = -1;
    if (!ResolveSlave(req.axis, slave))
        return {motion::ErrorId::BackendUnavailable, 0};
    if (!InInt32(req.targetCounts)) return {motion::ErrorId::Overflow, 0};
    bridge_.Move(slave, static_cast<int32_t>(req.targetCounts),
                 ClampU32(req.velocityCountsPerSec),
                 ClampU32(req.accelCountsPerSec2),
                 ClampU32(req.decelCountsPerSec2), !req.relative);
    return {};
}
BackendResult EtherCatMotionBackend::VelMove(const VelocityMoveReq& req) {
    int slave = -1;
    if (!ResolveSlave(req.axis, slave))
        return {motion::ErrorId::BackendUnavailable, 0};
    if (!InInt32(req.velocityCountsPerSec))
        return {motion::ErrorId::Overflow, 0};
    // JogS 速度按二补码位型传 uint32：负速即反向；0 速 = condition FALSE 停车。
    const std::int64_t v = req.velocityCountsPerSec;
    bridge_.JogS(slave, v != 0, static_cast<unsigned>(static_cast<int32_t>(v)),
                 ClampU32(req.accelCountsPerSec2),
                 ClampU32(req.decelCountsPerSec2));
    return {};
}
BackendResult EtherCatMotionBackend::SetPosOffset(McAxisId axis,
                                                  std::int64_t offsetCounts) {
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    // 尽力写 0x607C（homing method 35 风格的软件偏移）；失败不阻断，坐标基准
    // 在 motion 层已生效。
    if (!InInt32(offsetCounts)) return {motion::ErrorId::Overflow, 0};
    const bool ok = bridge_.SdoWrite(slave, 0x607C, 0, 4,
                                     static_cast<std::int32_t>(offsetCounts));
    return {ok ? motion::ErrorId::None : motion::ErrorId::SdoFailed, 0};
}

BackendResult EtherCatMotionBackend::SdoRead(McAxisId axis,
                                             std::uint32_t parameterNumber,
                                             int sizeBytes,
                                             std::int64_t& value) {
    value = 0;
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    motion::SdoPacking pk;
    if (!motion::DecodeSdoParameter(parameterNumber, pk))
        return {motion::ErrorId::InvalidParameter, 0};
    std::int32_t v = 0;
    if (!bridge_.SdoRead(slave, pk.index, pk.subindex, sizeBytes, v))
        return {motion::ErrorId::SdoFailed, 0};
    value = v;
    return {};
}
BackendResult EtherCatMotionBackend::SdoWrite(McAxisId axis,
                                              std::uint32_t parameterNumber,
                                              int sizeBytes,
                                              std::int64_t value) {
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    motion::SdoPacking pk;
    if (!motion::DecodeSdoParameter(parameterNumber, pk) || !InInt32(value))
        return {motion::ErrorId::InvalidParameter, 0};
    if (!bridge_.SdoWrite(slave, pk.index, pk.subindex, sizeBytes,
                          static_cast<std::int32_t>(value)))
        return {motion::ErrorId::SdoFailed, 0};
    return {};
}

BackendResult EtherCatMotionBackend::ProbeArm(McAxisId axis, bool risingEdge,
                                              bool onlyMeasure) {
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    if (!bridge_.ProbeArm(slave, risingEdge, onlyMeasure))
        return {motion::ErrorId::ProbeUnsupported, 0};
    return {};
}
BackendResult EtherCatMotionBackend::ProbeAbort(McAxisId axis) {
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    bridge_.ProbeAbort(slave);
    return {};
}
BackendResult EtherCatMotionBackend::ProbePoll(McAxisId axis, bool& triggered,
                                               std::int64_t& latchCounts) {
    triggered = false;
    latchCounts = 0;
    int slave = -1;
    if (!ResolveSlave(axis, slave)) return {motion::ErrorId::BackendUnavailable, 0};
    std::int32_t latch = 0;
    if (!bridge_.ProbePoll(slave, triggered, latch))
        return {motion::ErrorId::ProbeUnsupported, 0};
    latchCounts = latch;
    return {};
}

BackendResult EtherCatMotionBackend::CspEnable(McAxisId, bool) {
    // CSP(mode 8) 序列在 Task 12 接入（DLL 导出 + RT 线程握手）。
    return {motion::ErrorId::CspModeFailed, 0};
}
BackendResult EtherCatMotionBackend::CspSetTarget(McAxisId, std::int32_t) {
    return {motion::ErrorId::CspModeFailed, 0};
}

}  // namespace rt
}  // namespace ladderapp
