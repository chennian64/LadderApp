#include "ladderapp/motion/UnitScale.hpp"

#include <cmath>
#include <limits>

namespace ladderapp {
namespace motion {

std::int64_t RoundHalfAwayFromZero(double x) noexcept {
    // NaN 归 0；无穷/超量程夹到 int64 边界，避免 double->int64 的未定义行为。
    if (std::isnan(x)) return 0;
    const double maxI = static_cast<double>(std::numeric_limits<std::int64_t>::max());
    const double minI = static_cast<double>(std::numeric_limits<std::int64_t>::min());
    if (x >= maxI) return std::numeric_limits<std::int64_t>::max();
    if (x <= minI) return std::numeric_limits<std::int64_t>::min();
    return x >= 0.0 ? static_cast<std::int64_t>(std::floor(x + 0.5))
                    : static_cast<std::int64_t>(std::ceil(x - 0.5));
}

ConvResult UnitsToCountsChecked(double units, const AxisScale& scale) noexcept {
    ConvResult r;
    if (!scale.valid()) {
        r.error = ErrorId::ScaleInvalid;
        return r;
    }
    if (std::isnan(units) || std::isinf(units)) {
        r.error = ErrorId::InvalidParameter;
        return r;
    }
    const double countsD = units * static_cast<double>(scale.num) /
                           static_cast<double>(scale.den);
    if (std::isinf(countsD)) {
        r.error = ErrorId::Overflow;
        return r;
    }
    const double maxI = static_cast<double>(std::numeric_limits<std::int64_t>::max());
    const double minI = static_cast<double>(std::numeric_limits<std::int64_t>::min());
    if (countsD > maxI || countsD < minI) {
        r.error = ErrorId::Overflow;
        return r;
    }
    r.ok = true;
    r.value = RoundHalfAwayFromZero(countsD);
    return r;
}

double CountsToUnits(std::int64_t counts, const AxisScale& scale) noexcept {
    if (!scale.valid()) return 0.0;
    return static_cast<double>(counts) * static_cast<double>(scale.den) /
           static_cast<double>(scale.num);
}

}  // namespace motion
}  // namespace ladderapp
