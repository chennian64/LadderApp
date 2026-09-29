#include "ladderapp/motion/IClock.hpp"

#include <chrono>

namespace ladderapp {
namespace motion {

void VirtualClock::AdvanceSec(double sec) noexcept {
    if (sec <= 0.0) return;
    nowNs_ += static_cast<std::uint64_t>(sec * 1.0e9 + 0.5);
}

SteadyClock::SteadyClock() noexcept {
    epochNs_ = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch() /
        std::chrono::nanoseconds(1));
}

std::uint64_t SteadyClock::NowNs() const noexcept {
    const std::uint64_t now = static_cast<std::uint64_t>(
        std::chrono::steady_clock::now().time_since_epoch() /
        std::chrono::nanoseconds(1));
    return now - epochNs_;
}

}  // namespace motion
}  // namespace ladderapp
