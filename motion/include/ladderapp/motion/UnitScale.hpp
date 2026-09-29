// 工程单位 ↔ counts 换算（FR-3）。
//   counts = units * Num / Den，round-half-away-from-zero（正负对称的四舍五入）；
//   速度 counts/s、加速度 counts/s^2 同为线性换算，公式相同，给语义化别名。
// 反馈反向：units = counts * Den / Num（double 除法，不做取整）。
// 防御：缩放非法（Num/Den 非正）、输入 NaN/无穷、结果超 int64 量程均返回错误，
// 不抛异常、不发生浮点转整数 UB。
#pragma once

#include <cstdint>

#include "ladderapp/motion/ErrorIds.hpp"
#include "ladderapp/motion/MotionTypes.hpp"

namespace ladderapp {
namespace motion {

struct ConvResult {
    bool ok = false;
    std::int64_t value = 0;
    ErrorId error = ErrorId::None;
};

// round-half-away-from-zero： 0.5 -> 1，-0.5 -> -1，2.5 -> 3，-2.5 -> -3。
// 输入超过 int64 量程时夹到边界（调用方一般应先用 UnitsToCountsChecked 拦错误，
// 这里只保证转换本身无 UB）。
std::int64_t RoundHalfAwayFromZero(double x) noexcept;

// 通用线性换算（位置/速度/加速度同式）。非法缩放 -> ScaleInvalid；
// NaN/无穷/超量程 -> InvalidParameter/Overflow。
ConvResult UnitsToCountsChecked(double units, const AxisScale& scale) noexcept;

// 反馈反向换算；非法缩放时返回 0（调用方应保证配置已通过装载期校验）。
double CountsToUnits(std::int64_t counts, const AxisScale& scale) noexcept;

// ---- 语义化别名（换算公式完全相同，区别只在量纲注释）----

// 位置：工程单位(mm/度/pulse) -> counts
inline ConvResult PositionToCounts(double units, const AxisScale& s) noexcept {
    return UnitsToCountsChecked(units, s);
}
// 速度：工程单位/s -> counts/s
inline ConvResult VelocityToCounts(double unitsPerSec, const AxisScale& s) noexcept {
    return UnitsToCountsChecked(unitsPerSec, s);
}
// 加速度：工程单位/s^2 -> counts/s^2
inline ConvResult AccelToCounts(double unitsPerSec2, const AxisScale& s) noexcept {
    return UnitsToCountsChecked(unitsPerSec2, s);
}

// counts -> 工程单位反馈
inline double CountsToPosition(std::int64_t counts, const AxisScale& s) noexcept {
    return CountsToUnits(counts, s);
}
inline double CountsToVelocity(std::int64_t countsPerSec, const AxisScale& s) noexcept {
    return CountsToUnits(countsPerSec, s);
}
inline double CountsToAccel(std::int64_t countsPerSec2, const AxisScale& s) noexcept {
    return CountsToUnits(countsPerSec2, s);
}

}  // namespace motion
}  // namespace ladderapp
