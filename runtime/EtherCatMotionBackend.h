// EtherCatMotionBackend：motion 层 IMotionBackend 的真机/fake 总线实现（Task 10）。
// 入参全部已是 counts（motion 层按 AxisScale 换算完毕），本类只做 counts 域的
// 量程夹取与 EtherCatBridge 转发：ProfileMove→Move、VelMove→JogS、
// Home/Enable/Reset/Stop→同名、SetPosOffset→SDO 0x607C、SDO/探针→Bridge SDO。
// 注意：本类方法可能经 DeferredMotionBackend 在 varsMtx_ 外被调用（动作动词入队、
// 锁外排空），不得在内部再取变量锁。
#pragma once

#include <cstdint>
#include <vector>

#include "ladderapp/motion/IMotionBackend.hpp"

namespace ladderapp {
namespace rt {

class EtherCatBridge;

using motion::BackendResult;
using motion::HomeReq;
using motion::McAxisId;
using motion::ProfileMoveReq;
using motion::VelocityMoveReq;

class EtherCatMotionBackend : public motion::IMotionBackend {
public:
    // slaveByAxis[axisId] = EtherCAT 从站号（工程 ethercat.axes[i].slave）。
    EtherCatMotionBackend(EtherCatBridge& bridge, std::vector<int> slaveByAxis);

    bool IsUp() const override;

    BackendResult Enable(McAxisId axis, bool enablePositive,
                         bool enableNegative) override;
    BackendResult Disable(McAxisId axis) override;
    BackendResult Reset(McAxisId axis) override;

    BackendResult Stop(McAxisId axis, std::int64_t decelCountsPerSec2) override;
    BackendResult HaltRaw(McAxisId axis) override;

    BackendResult Home(const HomeReq& req) override;
    BackendResult ProfileMove(const ProfileMoveReq& req) override;
    BackendResult VelMove(const VelocityMoveReq& req) override;
    BackendResult SetPosOffset(McAxisId axis, std::int64_t offsetCounts) override;

    BackendResult SdoRead(McAxisId axis, std::uint32_t parameterNumber,
                          int sizeBytes, std::int64_t& value) override;
    BackendResult SdoWrite(McAxisId axis, std::uint32_t parameterNumber,
                           int sizeBytes, std::int64_t value) override;

    BackendResult ProbeArm(McAxisId axis, bool risingEdge,
                           bool onlyMeasure) override;
    BackendResult ProbeAbort(McAxisId axis) override;
    BackendResult ProbePoll(McAxisId axis, bool& triggered,
                            std::int64_t& latchCounts) override;

    BackendResult CspEnable(McAxisId axis, bool enabled) override;
    BackendResult CspSetTarget(McAxisId axis, std::int32_t targetCounts) override;

private:
    // 轴号 -> 从站号；越界/未映射返回 false 并填 BackendUnavailable。
    bool ResolveSlave(McAxisId axis, int& slave) const;

    EtherCatBridge& bridge_;
    std::vector<int> slaveByAxis_;
};

}  // namespace rt
}  // namespace ladderapp
