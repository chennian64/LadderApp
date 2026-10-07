// FakeMotionBackend：runtime --fake / 无硬件仿真用的 IMotionBackend（Task 11）。
//
// 与 EtherCatMotionBackend（真机/bridge）并列：fake 模式下 MC FB 与旧梯形图
// ELEM_SERVO_* 元件经同一套 AxisSupervisor 仲裁后都落到本后端。轨迹积分代码
// 由 EtherCatBridge 的 FakeMotor（FakeTickLocked，墙钟驱动）重构而来——本类
// 改为显式 dt 确定性推进（Step(dt) 由 PumpMotion 在扫描拍锁外调用），不再
// 依赖墙上时间（NFR-2：仿真/单测不依赖墙上时间）。
//
// 单位：接口几何量一律 counts/counts-per-sec（IMotionBackend 契约）。
// 线程模型：仅扫描线程接触（动词经 DeferredMotionBackend 在锁外 Drain，
// Step/反馈查询与 InjectFeedback 也都在扫描线程），内部不加锁；
// UI/上位机线程不得直接接触本对象（fake IO 仍走 EtherCatBridge）。
#pragma once

#include <cstdint>
#include <map>
#include <vector>

#include "ladderapp/motion/IMotionBackend.hpp"

namespace ladderapp {
namespace rt {

using motion::BackendResult;
using motion::HomeReq;
using motion::McAxisId;
using motion::ProfileMoveReq;
using motion::VelocityMoveReq;

class FakeMotionBackend : public motion::IMotionBackend {
public:
    explicit FakeMotionBackend(std::size_t axisCount);

    bool IsUp() const override { return true; }  // fake 恒就绪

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

    // ---- fake 专用：每拍确定性积分 + 反馈查询（扫描线程 PumpMotion）----
    void Step(double dt);
    std::int64_t PositionCounts(McAxisId axis) const;
    std::int64_t VelocityCounts(McAxisId axis) const;
    bool IsBusyAxis(McAxisId axis) const;
    bool IsDoneAxis(McAxisId axis) const { return !IsBusyAxis(axis); }
    bool IsErrorAxis(McAxisId axis) const;
    bool IsHomeAxis(McAxisId axis) const;
    bool IsEnabledAxis(McAxisId axis) const;

    // fake 总线往返耗时旋钮（与 EtherCatBridge::FakeSetActionDelayUs 同用途）：
    // 动作动词（不含 SDO/Poll）下发前 sleep，用来复现"总线慢"并验证扫描线程
    // 没有因此占住 varsMtx_。0 = 立即（默认）。
    void SetActionDelayUs(long long us) { actionDelayUs_ = us; }

private:
    struct FakeAxis {
        std::int64_t pos = 0;
        std::int64_t vel = 0;        // 有符号 counts/s
        std::int64_t acc = 0, dec = 0;
        bool moving = false;         // 位置定位中
        std::int64_t target = 0;
        std::int64_t cruise = 0;     // 正巡航速率幅值（方向按剩余位移）
        bool jogging = false;        // 速度模式中
        std::int64_t jogVel = 0;     // 带符号目标速度
        bool homing = false;
        bool enabled = false;
        bool homed = false;
        bool fault = false;
        unsigned faultCode = 0;
        int mode = 0;
        bool probeArmed = false;
        bool probeLatched = false;
        std::int64_t probeLatch = 0;
        bool cspEnabled = false;
        std::int64_t cspTarget = 0;
    };

    struct SdoKey {
        McAxisId axis;
        std::uint32_t index;
        int subindex;
        bool operator<(const SdoKey& o) const {
            if (axis != o.axis) return axis < o.axis;
            if (index != o.index) return index < o.index;
            return subindex < o.subindex;
        }
    };

    FakeAxis* Ax(McAxisId axis);
    const FakeAxis* Ax(McAxisId axis) const;
    void WaitBusRoundTrip();
    void Ramp(FakeAxis& m, std::int64_t targetVel, std::int64_t acc, double dt);
    void StepAxis(FakeAxis& m, double dt);

    static std::int64_t SdoMask(int sizeBytes);

    std::vector<FakeAxis> axes_;
    std::map<SdoKey, std::int64_t> sdo_;
    long long actionDelayUs_ = 0;
};

}  // namespace rt
}  // namespace ladderapp
