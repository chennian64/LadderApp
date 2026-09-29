// 梯形速度曲线（jerk 保留不参与形状，FR-9）。
// 实现为"恒定加速度段"解析序列（匀加速/匀速/匀减速），按时间采样：
//   - 终点由解析式保证（无逐拍积分漂移，TR-6.2 到位误差 0）；
//   - 支持带初速度（含反方向初速先制动再起步）；
//   - 巡航段可为无限时长（MoveVelocity/Jog），Stop/Halt 时从中途状态重建制动曲线；
//   - SuperImposed 用世界坐标偏移 ShiftWorld 与中途重建 ReplanFromHere。
#pragma once

#include <cstdint>
#include <vector>

namespace ladderapp {
namespace motion {

class TrapezoidProfile {
public:
    // 有限距离定位：从 (x0,v0) 走到 x0+distance（distance 带符号决定方向）；
    // vMax/accel/decel 为正幅值；内部自动处理三角曲线（距离不够达到 vMax）。
    void Start(double x0, double v0, double distance,
               double vMax, double accel, double decel);

    // 无限巡航：加速到带符号 vCruise 后保持（vCruise 不可为 0）。
    void StartCruise(double x0, double v0, double vCruise, double accel);

    // 世界坐标整体平移（SetPosition 改坐标基准：当前位置/各段/终点一起加 delta，
    // 时间轴不变）。
    void ShiftWorld(double delta);

    // 中途改终点（SuperImposed/Additive）：在 tNow 采样当前 (x,v) 后重新规划到
    // newEnd，保留给定速度/加减参数。
    void ReplanFromHere(double tNow, double newEnd,
                        double vMax, double accel, double decel);

    double Pos(double t) const;
    double Vel(double t) const;

    bool Finite() const { return finite_; }
    bool Done(double t) const { return finite_ && t >= duration_; }
    double Duration() const { return duration_; }
    double StartPosition() const { return x0_; }
    double EndPosition() const { return end_; }
    // 当前是否处于加速/减速阶段（StatusWord 的 Accelerating/Decelerating 位）。
    bool IsAccelerating(double t) const;
    bool IsDecelerating(double t) const;
    double CruiseVelocity() const { return vCruise_; }

private:
    struct Seg {
        double t0 = 0;    // 段起始时间（相对本次 Start）
        double t1 = 0;    // 段结束时间（巡航段为无穷）
        double a = 0;     // 段恒定加速度
        double v0 = 0;    // 段起始速度
        double x0 = 0;    // 段起始位置
    };

    void Build(double x0, double v0, double distance,
               double vMax, double accel, double decel, bool finite);

    const Seg* SegAt(double t) const;

    std::vector<Seg> segs_;
    bool finite_ = true;
    double x0_ = 0;
    double end_ = 0;
    double duration_ = 0;
    double vCruise_ = 0;
};

}  // namespace motion
}  // namespace ladderapp
