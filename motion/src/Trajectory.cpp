#include "ladderapp/motion/Trajectory.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace ladderapp {
namespace motion {

namespace {
constexpr double kEps = 1e-12;
}

void TrapezoidProfile::Build(double x0, double v0, double distance,
                             double vMax, double accel, double decel,
                             bool finite) {
    segs_.clear();
    x0_ = x0;
    end_ = x0;
    duration_ = 0.0;
    vCruise_ = 0.0;
    finite_ = finite;

    // 参数非法（含 NaN/Inf）：退化为零时长静止段（supervisor 层应已拦截，这里防除零与 NaN 污染）。
    if (!std::isfinite(x0) || !std::isfinite(v0) || !std::isfinite(distance) ||
        !std::isfinite(vMax) || !std::isfinite(accel) || !std::isfinite(decel) ||
        !(accel > 0.0) || !(decel > 0.0) || !(vMax > 0.0)) {
        end_ = std::isfinite(x0) ? x0 : 0.0;
        x0_ = end_;
        return;
    }

    const int dir = (distance >= 0.0) ? 1 : -1;

    // 无限巡航单独构造。
    if (!finite) {
        const double vc = distance;  // StartCruise 约定 vCruise 走 distance 槽
        const int cdir = (vc >= 0.0) ? 1 : -1;
        const double V = std::fabs(vc);
        double t = 0.0, x = x0, v = v0;
        if (v * cdir < -kEps) {  // 反方向初速：先制动到 0
            const double dur = std::fabs(v) / accel;
            segs_.push_back({t, t + dur, cdir * accel, v, x});
            x += v * dur + 0.5 * cdir * accel * dur * dur;
            v = 0.0;
            t += dur;
        }
        double u = std::max(v * cdir, 0.0);
        if (u < V - kEps) {      // 同向加速到巡航
            const double dur = (V - u) / accel;
            segs_.push_back({t, t + dur, cdir * accel, v, x});
            x += cdir * u * dur + 0.5 * cdir * accel * dur * dur;
            v = cdir * V;
            t += dur;
        } else if (u > V + kEps) {  // 同向高于目标巡航速：按 decel 减速到巡航
            const double dur = (u - V) / decel;
            segs_.push_back({t, t + dur, -cdir * decel, v, x});
            x += cdir * u * dur - 0.5 * cdir * decel * dur * dur;
            v = cdir * V;
            t += dur;
        }
        vCruise_ = vc;
        segs_.push_back({t, std::numeric_limits<double>::infinity(), 0.0, v, x});
        duration_ = std::numeric_limits<double>::infinity();
        end_ = std::numeric_limits<double>::infinity() * cdir;
        return;
    }

    // 零距离：立即到位（v0 应为 0；非 0 属非法调用，按静止处理）。
    if (std::fabs(distance) <= kEps) {
        end_ = x0;
        duration_ = 0.0;
        return;
    }

    double t = 0.0, x = x0, v = v0;

    // 1) 反方向初速：按 decel 先制动到 0（占用部分行程），剩余行程再从静止规划。
    if (v * dir < -kEps) {
        const double dur = std::fabs(v) / decel;
        segs_.push_back({t, t + dur, dir * decel, v, x});
        const double consumed = v * dur + 0.5 * dir * decel * dur * dur;  // 带符号
        x += consumed;
        v = 0.0;
        t += dur;
        const double remain = distance - consumed;  // 带符号剩余
        if (std::fabs(remain) <= kEps) {
            end_ = x;
            duration_ = t;
            return;
        }
        // 尾递归等价：从 (x,0) 对剩余位移重规划（v0=0，不会再进本分支）。
        TrapezoidProfile tail;
        tail.Build(x, 0.0, remain, vMax, accel, decel, true);
        for (Seg s : tail.segs_) {
            s.t0 += t;
            s.t1 += t;
            segs_.push_back(s);
        }
        end_ = x0 + distance;
        duration_ = t + tail.duration_;
        return;
    }

    // 2) 同向：u=当前沿方向速率。
    // 先校验最小制动距离 u^2/(2*decel)：若已大于总剩余距离 |distance|，
    // 物理上无法在目标点前刹停，必须先按 decel 完整刹停至 0（允许过冲），再从刹停点
    // 反向规划回程至 x0 + distance，避免速度跳变与位置瞬移。
    double u = std::max(v * dir, 0.0);
    const double dStop = (u * u) / (2.0 * decel);
    if (dStop > std::fabs(distance) + kEps) {
        const double dur = u / decel;
        segs_.push_back({t, t + dur, -dir * decel, v, x});
        const double consumed = v * dur - 0.5 * dir * decel * dur * dur;
        x += consumed;
        v = 0.0;
        t += dur;
        const double remain = (x0 + distance) - x;
        if (std::fabs(remain) <= kEps) {
            end_ = x0 + distance;
            duration_ = t;
            return;
        }
        TrapezoidProfile tail;
        tail.Build(x, 0.0, remain, vMax, accel, decel, true);
        for (Seg s : tail.segs_) {
            s.t0 += t;
            s.t1 += t;
            segs_.push_back(s);
        }
        end_ = x0 + distance;
        duration_ = t + tail.duration_;
        return;
    }

    if (u > vMax + kEps) {
        // 当前速度已高于命令巡航（且 dStop <= |distance|，故降到 vMax 后必有余量继续刹停）
        const double dur = (u - vMax) / decel;
        segs_.push_back({t, t + dur, -dir * decel, v, x});
        x += dir * u * dur - 0.5 * dir * decel * dur * dur;
        v = dir * vMax;
        t += dur;
        u = vMax;
    }

    const double R = std::fabs(distance)
                     - (x - x0) * dir;  // 去掉前段已消耗后的沿方向剩余
    if (R <= kEps) {
        end_ = x0 + distance;
        duration_ = t;
        return;
    }

    // 3) 判定梯形（有巡航）或三角形（峰值速度 Vp < vMax）。
    const double dAccToV = (vMax * vMax - u * u) / (2.0 * accel);
    const double dDecFromV = vMax * vMax / (2.0 * decel);
    double Vp = vMax;
    double cruise = 0.0;
    if (dAccToV + dDecFromV <= R) {
        cruise = R - dAccToV - dDecFromV;
    } else {
        // (Vp²-u²)/(2a) + Vp²/(2dec) = R
        double vp2 = (2.0 * R * accel * decel + u * u * decel) /
                     (accel + decel);
        vp2 = std::max(vp2, 0.0);
        Vp = std::sqrt(vp2);
        if (Vp > vMax) Vp = vMax;  // 浮点余量
    }

    if (Vp - u > kEps) {  // 加速段
        const double dur = (Vp - u) / accel;
        segs_.push_back({t, t + dur, dir * accel, v, x});
        x += dir * u * dur + 0.5 * dir * accel * dur * dur;
        v = dir * Vp;
        t += dur;
    }
    if (cruise > kEps) {  // 匀速段
        const double dur = cruise / Vp;
        segs_.push_back({t, t + dur, 0.0, v, x});
        x += v * dur;
        t += dur;
    }
    if (Vp > kEps) {      // 减速段
        const double dur = Vp / decel;
        segs_.push_back({t, t + dur, -dir * decel, v, x});
        x += v * dur - 0.5 * dir * decel * dur * dur;
        v = 0.0;
        t += dur;
    }

    end_ = x0 + distance;  // 解析终点（不以浮点累積的 x 为准，保证到位误差为 0）
    duration_ = t;
}

void TrapezoidProfile::Start(double x0, double v0, double distance,
                             double vMax, double accel, double decel) {
    Build(x0, v0, distance, vMax, accel, decel, /*finite=*/true);
}

void TrapezoidProfile::StartCruise(double x0, double v0, double vCruise,
                                   double accel) {
    Build(x0, v0, vCruise, std::fabs(vCruise), accel, accel, /*finite=*/false);
}

void TrapezoidProfile::ShiftWorld(double delta) {
    x0_ += delta;
    end_ += delta;
    for (Seg& s : segs_) s.x0 += delta;
}

void TrapezoidProfile::ReplanFromHere(double tNow, double newEnd,
                                      double vMax, double accel,
                                      double decel) {
    const double x = Pos(tNow);
    const double v = Vel(tNow);
    Start(x, v, newEnd - x, vMax, accel, decel);
}

const TrapezoidProfile::Seg* TrapezoidProfile::SegAt(double t) const {
    if (segs_.empty()) return nullptr;
    for (const Seg& s : segs_) {
        if (t <= s.t1 + kEps) return &s;
    }
    return &segs_.back();
}

double TrapezoidProfile::Pos(double t) const {
    if (t <= 0.0) return x0_;
    const Seg* s = SegAt(t);
    if (!s) return end_;
    const double dt = t - s->t0;
    if (t > s->t1 + kEps) {
        const double dt1 = s->t1 - s->t0;
        const double xEnd = s->x0 + s->v0 * dt1 + 0.5 * s->a * dt1 * dt1;
        if (finite_) return end_;
        // 无限巡航段：按巡航速度外推。
        return xEnd + s->v0 * (t - s->t1);
    }
    return s->x0 + s->v0 * dt + 0.5 * s->a * dt * dt;
}

double TrapezoidProfile::Vel(double t) const {
    if (t <= 0.0) return segs_.empty() ? 0.0 : segs_.front().v0;
    if (finite_ && t >= duration_) return 0.0;  // 到位后静止
    const Seg* s = SegAt(t);
    if (!s) return 0.0;
    const double dt = t - s->t0;
    if (t > s->t1 + kEps) return s->v0;  // 巡航段速度恒定
    return s->v0 + s->a * dt;
}

bool TrapezoidProfile::IsAccelerating(double t) const {
    const Seg* s = SegAt(t);
    if (!s || t < 0.0) return false;
    if (finite_ && t >= duration_) return false;
    if (std::fabs(s->a) <= kEps) return false;
    const double v = Vel(t);
    return s->a * v >= -kEps;  // 含从 0 起步
}

bool TrapezoidProfile::IsDecelerating(double t) const {
    const Seg* s = SegAt(t);
    if (!s || t < 0.0) return false;
    if (finite_ && t >= duration_) return false;
    if (std::fabs(s->a) <= kEps) return false;
    return s->a * Vel(t) < -kEps;
}

}  // namespace motion
}  // namespace ladderapp
