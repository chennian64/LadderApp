// 本地高速IO 运行期仿真。见 LocalHsioSim.hpp。
#include "ladderapp/common/LocalHsioSim.hpp"

#include <algorithm>
#include <cmath>

namespace ladderapp {

LocalHsioSim::LocalHsioSim(const LocalHsioConfig& cfg) { LoadConfig(cfg); }

void LocalHsioSim::LoadConfig(const LocalHsioConfig& cfg)
{
    cfg_ = cfg;
    // 组态热更新不回退已计的数（正在看计数的人不该因为改了占空比被清零），
    // 但相位归零：频率变了，旧相位对新周期没有意义
    std::fill(std::begin(phase_), std::end(phase_), 0.0);
}

void LocalHsioSim::SetRunning(bool on)
{
    if (running_ == on) return;
    running_ = on;
    if (on) return;
    // ---- 停机：把 Y 摆到组态要求的停机态，并留档给状态页 ----
    std::copy(std::begin(y_), std::end(y_), std::begin(yAtStop_));
    if (!cfg_.holdOnStop)
        for (int i = 0; i < LocalHsioConfig::kYCount; ++i)
            y_[i] = cfg_.yPreset[i];
    // 保持态不写 y_（保持就是停在当前电平），只留档
}

const bool* LocalHsioSim::Tick(double dtMs)
{
    if (running_) {
        // ---- 高速计数：沿判定只看使能通道对应的 X 端子（X i 占用固定）----
        // 用"上一拍电平"判沿再喂新电平：调用方一拍内多次 FeedX 也只算最后一拍
        for (int ch = 0; ch < LocalHsioConfig::kHscCount; ++ch) {
            if (!cfg_.hsc[ch]) continue;
            const bool now = x_[ch];
            const bool prev = xPrev_[ch];
            if (now && !prev) { ++count_[ch]; ++rise_[ch]; }
            if (!now && prev) { ++count_[ch]; ++fall_[ch]; }
            xPrev_[ch] = now;
        }
        // ---- PWM 波形：按相位推进，占空比给出高电平窗口 ----
        for (int j = 0; j < LocalHsioConfig::kPwmCount; ++j) {
            const int yIdx = LocalHsioConfig::kPwmOutput[j];
            if (!cfg_.pwm[j]) {
                y_[yIdx] = false;   // 通道没使能，端子回到一般输出（程序映像管它）
                continue;
            }
            const double periodMs = 1000.0 / std::max(cfg_.pwmFreq[j], LocalHsioConfig::kFreqMin);
            phase_[j] = std::fmod(phase_[j] + dtMs, periodMs);
            const double highMs = periodMs * cfg_.pwmDuty[j] / 100.0;
            y_[yIdx] = phase_[j] < highMs;   // duty=0 恒低、duty=100 恒高
        }
    }
    return y_;
}

} // namespace ladderapp
