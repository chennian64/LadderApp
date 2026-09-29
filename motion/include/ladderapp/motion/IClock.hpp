// 运动层时钟抽象：规划器/状态机只认 IClock，测试与 fake 用 VirtualClock 做
// 确定性推进，真机用 SteadyClock（std::chrono::steady_clock 单调时钟）。
// 严禁在规划确定性里使用墙上时间。
#pragma once

#include <cstdint>

namespace ladderapp {
namespace motion {

class IClock {
public:
    virtual ~IClock() = default;

    // 单调时间戳（纳秒）。起点由实现决定，只供差值/节拍判定使用。
    virtual std::uint64_t NowNs() const = 0;

    double NowSec() const noexcept { return static_cast<double>(NowNs()) / 1.0e9; }
};

// 虚拟步进时钟：时间只随 Advance* 调用前进，规划黄金表测试用。
class VirtualClock final : public IClock {
public:
    std::uint64_t NowNs() const noexcept override { return nowNs_; }

    void AdvanceNs(std::uint64_t ns) noexcept { nowNs_ += ns; }
    void AdvanceUs(std::uint64_t us) noexcept { nowNs_ += us * 1000ULL; }
    void AdvanceMs(std::uint64_t ms) noexcept { nowNs_ += ms * 1000000ULL; }
    // 秒可为小数（如 1ms 基周期传 0.001）；半纳秒以下丢弃。
    void AdvanceSec(double sec) noexcept;

    void Reset() noexcept { nowNs_ = 0; }

private:
    std::uint64_t nowNs_ = 0;
};

// 真实单调时钟（steady_clock：不受系统时间回拨/校时影响）。
class SteadyClock final : public IClock {
public:
    SteadyClock() noexcept;
    std::uint64_t NowNs() const noexcept override;

private:
    // 构造时刻作为零点（实现藏在 .cpp，头里不引 <chrono> 保持包含面最小）。
    std::uint64_t epochNs_ = 0;
};

}  // namespace motion
}  // namespace ladderapp
