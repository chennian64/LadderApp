#pragma once
// 本地高速IO 的运行期仿真（第二步）：高速计数器按 X 端子电平计沿、PWM 按
// freq/duty 生成波形写 Y 端子、PLC 停止时按组态把 Y 置成保持/预设值。
//
// 为什么是纯逻辑类：宿主（编辑器调试会话）只负责把"X 端子电平"喂进来、把
// "Y 端子电平"取出去 —— 电平的物理来源（调试面板的 X 拨钮 / 虚拟通道的输出
// 位）与仿真无关，单测也就不必拉起 Qt。时间同样从外面喂（Tick 的 dt 参数）：
// 仿真不读墙钟，周期步进的快慢由会话驱动方决定。
//
// 与 GX Works 的差异（刻意的）：仿真按调用方给的节拍推进，不是硬件级的高速
// 输入中断；X 滤波、200ns 档位这类硬件时序参数在这里只随组态保存，不参与
// 波形判定 —— 拿它当"已经验过硬件行为"是不对的，见 VirtualChannels 的注释。
#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {

class LocalHsioSim {
public:
    explicit LocalHsioSim(const LocalHsioConfig& cfg);

    void LoadConfig(const LocalHsioConfig& cfg);
    const LocalHsioConfig& Config() const { return cfg_; }

    // 仿真运行开关（对应状态页的 RUN/STOP；STOP 时 HSC 冻结、Y 走停机组态）
    void SetRunning(bool on);
    bool Running() const { return running_; }

    // X 端子电平（仿真输入，来自拨钮/虚拟通道输入位）。只存电平；沿的判定
    // 在 Tick 里做，FeedX 后不 Tick 就不推进，多次喂同一电平也无副作用。
    void FeedX(int x, bool on) { x_[x & 7] = on; }
    bool X(int i) const { return x_[i & 7]; }

    // 推进 dt 毫秒：HSC 对使能通道按电平沿计数（0/1 沿都计，读侧按需选），
    // PWM 对使能通道按相位推波（占空比 0/100 是恒低/恒高，不产生沿）。
    // 返回 Y 端子的当前电平（下标 = Y 号，恒 4 项）。
    const bool* Tick(double dtMs);

    // Y 端子当前电平（Tick 后有效；STOP 状态下即停机输出）
    bool Y(int i) const { return y_[i & 3]; }

    // 高速计数器当前值/沿（使能通道才有意义；非使能通道恒 0）
    long long Count(int ch) const { return count_[ch & 3]; }
    long long Rises(int ch) const { return rise_[ch & 3]; }
    long long Falls(int ch) const { return fall_[ch & 3]; }
    // 复位某个计数器（对应状态页"清零"动作；非使能通道无操作）
    void ResetCount(int ch) { count_[ch & 3] = rise_[ch & 3] = fall_[ch & 3] = 0; }

    // PWM 相位回读（调试/状态页展示用；单位 = ms，mod 周期）
    double Phase(int j) const { return phase_[j & 1]; }

    // 最近一次停机（SetRunning(false)）时各 Y 端子的电平，供状态页说明
    // "停机把 Y 摆到了什么"；运行中被覆盖。
    bool YAtStop(int i) const { return yAtStop_[i & 3]; }

private:
    LocalHsioConfig cfg_;
    bool running_ = false;
    bool x_[LocalHsioConfig::kXCount] = {};
    bool xPrev_[LocalHsioConfig::kHscCount] = {};   // 上一拍电平（判沿用）
    bool y_[LocalHsioConfig::kYCount] = {};
    bool yAtStop_[LocalHsioConfig::kYCount] = {};
    // HSC 计数（总值 + 升/降沿分解；状态页按需展示）
    long long count_[LocalHsioConfig::kHscCount] = {};
    long long rise_[LocalHsioConfig::kHscCount] = {};
    long long fall_[LocalHsioConfig::kHscCount] = {};
    // PWM 波形相位（ms）；停止期间相位冻结，恢复运行从原地继续（GX 同语义）
    double phase_[LocalHsioConfig::kPwmCount] = {};
};

} // namespace ladderapp
