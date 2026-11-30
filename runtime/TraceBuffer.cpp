#include "TraceBuffer.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace ladderapp {
namespace rt {

const char* TraceEdgeName(TraceEdge e) {
    switch (e) {
        case TraceEdge::None: return "none";
        case TraceEdge::Rising: return "rising";
        case TraceEdge::Falling: return "falling";
        case TraceEdge::Change: return "change";
        case TraceEdge::Above: return "above";
        case TraceEdge::Below: return "below";
        case TraceEdge::Equal: return "equal";
    }
    return "rising";
}

bool TraceEdgeFromName(const std::string& s, TraceEdge& out) {
    // 大小写不敏感：协议文本由上位机给，别让 "Rising" 与 "rising" 判成两种东西。
    std::string up;
    up.reserve(s.size());
    for (char c : s)
        up.push_back(static_cast<char>(std::toupper(static_cast<unsigned char>(c))));
    if (up == "NONE" || up.empty()) { out = TraceEdge::None; return true; }
    if (up == "RISING") { out = TraceEdge::Rising; return true; }
    if (up == "FALLING") { out = TraceEdge::Falling; return true; }
    if (up == "CHANGE") { out = TraceEdge::Change; return true; }
    if (up == "ABOVE") { out = TraceEdge::Above; return true; }
    if (up == "BELOW") { out = TraceEdge::Below; return true; }
    if (up == "EQUAL") { out = TraceEdge::Equal; return true; }
    return false;
}

namespace {

// Level triggers are conditions; the other kinds are edges. Keeping the test in one place
// means the recorder and any future reader agree on which kinds need a threshold.
bool IsLevelTrigger(TraceEdge e) {
    return e == TraceEdge::Above || e == TraceEdge::Below || e == TraceEdge::Equal;
}

// NaN never satisfies a level: an unreadable variable must not fake a trigger (0 would
// make "below 80" fire on every missing name, and "equal 0" is even worse).
bool LevelHolds(const TraceConfig& c, double v) {
    if (std::isnan(v)) return false;
    switch (c.triggerEdge) {
        case TraceEdge::Above: return v >= c.triggerLevel;
        case TraceEdge::Below: return v <= c.triggerLevel;
        case TraceEdge::Equal: return std::fabs(v - c.triggerLevel) <= c.triggerTolerance;
        default: return false;
    }
}

// Release band for a latched trigger (only consulted when triggerHysteresis > 0).
// "Released" means the condition has left the band with a margin, so the next hold is a
// new event instead of noise around the threshold. NaN releases nothing: an unreadable
// sample cannot prove the value left the band either.
bool ReleaseHolds(const TraceConfig& c, double v) {
    if (std::isnan(v)) return false;
    if (!c.triggerExpr.empty()) return v == 0.0;
    switch (c.triggerEdge) {
        case TraceEdge::Above: return v <= c.triggerLevel - c.triggerHysteresis;
        case TraceEdge::Below: return v >= c.triggerLevel + c.triggerHysteresis;
        case TraceEdge::Equal:
            return std::fabs(v - c.triggerLevel) > c.triggerTolerance + c.triggerHysteresis;
        // Edge kinds have no threshold to put a margin next to; validation refuses a
        // non-zero hysteresis for them, so these are only reachable from direct C++ use.
        case TraceEdge::Rising: return v == 0.0;
        case TraceEdge::Falling: return v != 0.0;
        case TraceEdge::Change: return true;
        case TraceEdge::None: return false;   // nothing to release: stays latched
    }
    return false;
}

// An expression trigger is a BOOL level: 1 = holds, 0 = does not, NaN = could not be
// evaluated (neither).
bool ExprHolds(double v) { return v == 1.0; }

}  // namespace

void TraceRecorder::Configure(const TraceConfig& cfg) {
    cfg_ = cfg;

    // 变量表：去空名、去重（同名两列只会让人以为采样错了）、截上限。
    std::vector<std::string> vars;
    vars.reserve(cfg_.vars.size());
    for (const auto& n : cfg_.vars) {
        if (n.empty()) continue;
        if (std::find(vars.begin(), vars.end(), n) != vars.end()) continue;
        vars.push_back(n);
        if (vars.size() >= kMaxVars) break;
    }
    cfg_.vars.swap(vars);

    if (cfg_.decimation < 1) cfg_.decimation = 1;
    if (cfg_.decimation > kMaxDecimation) cfg_.decimation = kMaxDecimation;
    if (cfg_.capacity < kMinCapacity) cfg_.capacity = kMinCapacity;
    if (cfg_.capacity > kMaxCapacity) cfg_.capacity = kMaxCapacity;
    if (cfg_.preTrigger < 0) cfg_.preTrigger = 0;
    if (cfg_.postTrigger < 0) cfg_.postTrigger = 0;
    // Defense for direct C++ callers: the protocol layer already rejects non-finite
    // values, but a test or another embedder may not. A NaN threshold would silently
    // never trigger; 0 is the only value that behaves predictably.
    if (!std::isfinite(cfg_.triggerLevel)) cfg_.triggerLevel = 0.0;
    if (!std::isfinite(cfg_.triggerTolerance) || cfg_.triggerTolerance < 0.0)
        cfg_.triggerTolerance = 0.0;
    if (!std::isfinite(cfg_.triggerHysteresis) || cfg_.triggerHysteresis < 0.0)
        cfg_.triggerHysteresis = 0.0;
    if (cfg_.triggerVar.empty()) cfg_.triggerEdge = TraceEdge::None;

    points_.clear();
    triggered_ = false;
    triggerCycle_ = -1;
    triggerCount_ = 0;
    havePrev_ = false;
    prev_ = 0.0;
    afterTrigger_ = 0;
}

void TraceRecorder::Clear() {
    points_.clear();
    triggered_ = false;
    triggerCycle_ = -1;
    triggerCount_ = 0;
    havePrev_ = false;
    prev_ = 0.0;
    afterTrigger_ = 0;
}

void TraceRecorder::SetArmed(bool on) {
    if (armed_ == on) return;
    armed_ = on;
    // 重新 arm = 新一轮记录：触发状态与"上一拍电平"都要清。不清 prev_ 的话，
    // 停止期间变量已经从 0 跳到 1，再 arm 的第一拍会被当成上升沿（假触发）。
    triggered_ = false;
    triggerCycle_ = -1;
    triggerCount_ = 0;
    havePrev_ = false;
    prev_ = 0.0;
    afterTrigger_ = 0;
}

bool TraceRecorder::ShouldSample(long long cycle) const {
    if (cfg_.decimation <= 1) return true;
    if (cycle < 0) return false;
    return (cycle % static_cast<long long>(cfg_.decimation)) == 0;
}

bool TraceRecorder::Push(long long tick, long long uptimeUs, std::vector<double> values,
                         double triggerValue) {
    if (!armed_) return false;

    values.resize(cfg_.vars.size(), 0.0);

    const bool hasExpr = !cfg_.triggerExpr.empty();

    // Hysteresis = scope "Normal" mode: the latch is released when the condition leaves
    // the dead band, and the next hold re-triggers. The release sample itself never fires
    // (leaving the band proves the event is over, it is not the start of the next one).
    bool releasedNow = false;
    if (triggered_ && cfg_.triggerHysteresis > 0.0 &&
        ReleaseHolds(cfg_, triggerValue)) {
        triggered_ = false;
        triggerCycle_ = -1;
        afterTrigger_ = 0;
        havePrev_ = false;
        releasedNow = true;
    }

    // 触发判定：命中那一拍**本身也进缓冲**（它才是曲线上的起点）。
    // An unreadable trigger value (NaN) is neither 0 nor an edge: it leaves the previous
    // level untouched, so a gap in the data cannot fake a rising edge or satisfy a level.
    const bool wasTriggered = triggered_;
    if (!triggered_ && !releasedNow) {
        const bool unreadable = std::isnan(triggerValue);
        if (hasExpr) {
            // A BOOL expression is a level, not an edge: judging it on the first sample is
            // the same rule as above/below, and arming while it already holds must fire.
            if (ExprHolds(triggerValue)) {
                triggered_ = true;
                triggerCycle_ = tick;
            }
        } else if (cfg_.triggerVar.empty()) {
            triggered_ = true;
            triggerCycle_ = tick;
        } else if (IsLevelTrigger(cfg_.triggerEdge)) {
            // Level = condition, not edge: judged on every sampled cycle, including the
            // first one, so arming while it already holds triggers right away.
            if (LevelHolds(cfg_, triggerValue)) {
                triggered_ = true;
                triggerCycle_ = tick;
            }
        } else if (unreadable) {
            // No level to compare against; keep prev_ for the next readable sample.
        } else if (!havePrev_) {
            // 第一拍没有上一拍可比：只记电平，不判沿。否则"arm 时变量已经是 1"
            // 会被当成上升沿（记录一开就停，看着像触发条件写错了）。
            prev_ = triggerValue;
            havePrev_ = true;
        } else {
            bool hit = false;
            switch (cfg_.triggerEdge) {
                case TraceEdge::Rising: hit = (prev_ == 0.0) && (triggerValue != 0.0); break;
                case TraceEdge::Falling: hit = (prev_ != 0.0) && (triggerValue == 0.0); break;
                case TraceEdge::Change: hit = prev_ != triggerValue; break;
                case TraceEdge::None: hit = true; break;
                default: break;   // level kinds are handled above
            }
            prev_ = triggerValue;
            if (hit) {
                triggered_ = true;
                triggerCycle_ = tick;
            }
        }
    } else if (triggered_ && cfg_.postTrigger > 0) {
        // 只有"仍在触发态"的拍才计后触发点数：复位那一拍已经不在触发态，不能拿它
        // 抵掉一个后触发点（否则停得比配置早一拍）。
        ++afterTrigger_;
    }

    if (!wasTriggered && triggered_) {
        ++triggerCount_;
    }

    TracePoint p;
    p.cycle = tick;
    p.uptimeUs = uptimeUs;
    p.values = std::move(values);
    points_.push_back(std::move(p));
    // 预触发缓冲（preTrigger > 0）：未触发前只保留最近 preTrigger 个点，避免旧历史把预触发窗口冲乱
    const std::size_t maxKeep =
        (!triggered_ && cfg_.preTrigger > 0)
            ? std::min<std::size_t>(static_cast<std::size_t>(cfg_.preTrigger), cfg_.capacity)
            : cfg_.capacity;
    while (points_.size() > maxKeep) points_.pop_front();

    // 触发后采够 postTrigger 点：单次模式自动停；重复触发模式自动复位等待下一次触发。
    if (triggered_ && cfg_.postTrigger > 0 && afterTrigger_ >= cfg_.postTrigger) {
        if (cfg_.repeatTrigger) {
            triggered_ = false;
            afterTrigger_ = 0;
            havePrev_ = false;
        } else {
            armed_ = false;
        }
    }
    return true;
}

std::vector<TracePoint> TraceRecorder::Tail(std::size_t n) const {
    std::vector<TracePoint> out;
    if (n == 0 || points_.empty()) return out;
    const std::size_t start = points_.size() > n ? points_.size() - n : 0;
    out.reserve(points_.size() - start);
    for (std::size_t i = start; i < points_.size(); ++i) out.push_back(points_[i]);
    return out;
}

std::string TraceRecorder::ToCsv() const {
    std::string s;
    s.reserve(points_.size() * (cfg_.vars.size() * 12 + 24) + 64);
    s += "cycle,uptimeUs";
    for (const auto& n : cfg_.vars) {
        s += ',';
        s += n;
    }
    s += '\n';
    char buf[64];
    for (const auto& p : points_) {
        std::snprintf(buf, sizeof(buf), "%lld,%lld", p.cycle, p.uptimeUs);
        s += buf;
        for (std::size_t i = 0; i < cfg_.vars.size(); ++i) {
            const double v = i < p.values.size() ? p.values[i] : 0.0;
            // 非数值（变量不存在时引擎塞 NaN）写成空字段：CSV 里 "nan" 会被 Excel
            // 当文本，而空字段是"这一列这拍没值"，语义更准。
            if (std::isnan(v)) {
                s += ',';
                continue;
            }
            std::snprintf(buf, sizeof(buf), ",%.17g", v);
            s += buf;
        }
        s += '\n';
    }
    return s;
}

}  // namespace rt
}  // namespace ladderapp
