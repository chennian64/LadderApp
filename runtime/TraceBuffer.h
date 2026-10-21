#pragma once
// runtime 模块：Trace 采样记录器（纯 C++17、零 Qt、零 runtimecore 依赖）。
//
// 为什么单独成一个纯数据模块：采样这件事的判据是"第 N 拍的采样点必须等于第 N 拍的
// 变量真值"，它不该依赖扫描线程、EtherCAT 或工程装载。把环形缓冲、抽点、触发沿判定
// 全部收在这里之后，`trace_buffer_test` 可以直接喂点断言，不必起线程。
//
// 与 CODESYS Trace 对象的对应关系（最小形态，不做曲线编辑器）：
//   采样变量表   -> TraceConfig::vars
//   采样周期     -> TraceConfig::decimation（按**基周期**抽点：每 N 个基周期采一点）
//   触发条件     -> TraceConfig::triggerVar + triggerEdge（沿 / 电平）
//   触发位置     -> TraceConfig::postTrigger（触发后再采多少点自动停；0 = 一直记）
//   记录长度     -> TraceConfig::capacity（环形，超了丢最旧的）
//
// Trigger kinds come in two families:
//   edge  (rising / falling / change): fires on the sample where the level changes. The
//         first sample after arming has no previous level to compare, so it is only
//         recorded, never treated as an edge.
//   level (above / below / equal):     a condition, not an edge. It is judged on every
//         sample including the first one, so arming while the condition already holds
//         triggers immediately. "equal" compares with a tolerance (0 = exact) because
//         floating-point equality without one has no stable meaning.
//
// 刻意不做：多采样率（对侧 Trace 也只按一个任务/一个采样率记）、离线文件格式（先给 CSV）。
#include <cstddef>
#include <deque>
#include <string>
#include <vector>

namespace ladderapp {
namespace rt {

// 触发条件。数值是落盘/协议契约，**不得重排**（与 TaskType 同一条纪律）。
// 4..6 are level triggers; they use triggerLevel (and triggerTolerance for Equal).
enum class TraceEdge : int {
    None = 0,     // 无触发：一 arm 就开始记
    Rising = 1,   // 0 -> 非 0
    Falling = 2,  // 非 0 -> 0
    Change = 3,   // 任何变化（含非布尔量的数值变化）
    Above = 4,    // 数值 >= triggerLevel
    Below = 5,    // 数值 <= triggerLevel
    Equal = 6,    // |数值 - triggerLevel| <= triggerTolerance
};
const char* TraceEdgeName(TraceEdge e);
bool TraceEdgeFromName(const std::string& s, TraceEdge& out);

struct TraceConfig {
    std::vector<std::string> vars;   // 采样变量名（列序即这个序）
    int decimation = 1;              // 每 N 个基周期采一点（1 = 每拍都采）
    std::size_t capacity = 1024;     // 环形容量（采样点个数）
    std::string triggerVar;          // 空 = 无触发
    TraceEdge triggerEdge = TraceEdge::Rising;
    double triggerLevel = 0.0;       // threshold for Above/Below/Equal
    double triggerTolerance = 0.0;   // equality tolerance (>= 0); 0 = exact
    int postTrigger = 0;             // 触发后再采多少点停（0 = 不停，记到满/手动停）
};

struct TracePoint {
    long long cycle = 0;              // 采样时的基周期序号（0 基，单调）
    long long uptimeUs = 0;           // 采样时刻（相对启动，μs）
    std::vector<double> values;       // 与 TraceConfig::vars 同序
};

class TraceRecorder {
public:
    static constexpr std::size_t kMinCapacity = 2;
    static constexpr std::size_t kMaxCapacity = 100000;
    static constexpr std::size_t kMaxVars = 32;      // 上限：协议负载与表格列都吃这个数
    static constexpr int kMaxDecimation = 100000;

    // 配置（清空已采数据、保留 arm 状态）。越界的 decimation/capacity 会被夹住，
    // vars 去空名、去重、截到 kMaxVars —— 拒绝整份配置只会让上位机看不到任何反馈，
    // 夹住并让调用方回读 Config() 才是可解释的行为。
    void Configure(const TraceConfig& cfg);
    const TraceConfig& Config() const { return cfg_; }

    void Clear();                    // 只清数据，配置与 armed 不动
    void SetArmed(bool on);          // 开始/停止记录（停止不清数据）
    bool Armed() const { return armed_; }
    bool Triggered() const { return triggered_; }
    long long TriggerCycle() const { return triggerCycle_; }

    // 这一拍该不该采（抽点判据；唯一出处，引擎与测试同一份）
    bool ShouldSample(long long cycle) const;

    // 推一个采样点。values 不足时按 0 补齐、多余截断（不静默丢整点）。
    // triggerValue = 触发变量的当前值（无触发变量时忽略）。Pass NaN when the variable
    // could not be read: NaN is neither 0 nor an edge, and must never satisfy a level.
    // 返回 true = 这一点真的进了缓冲（未 arm / 已采满停 都返回 false）。
    bool Push(long long cycle, long long uptimeUs, std::vector<double> values,
              double triggerValue);

    std::size_t Size() const { return points_.size(); }
    const std::deque<TracePoint>& Points() const { return points_; }
    // 最近 n 点（旧 -> 新）。协议只回最近一批，避免一次把 10 万点推给上位机。
    std::vector<TracePoint> Tail(std::size_t n) const;
    // CSV：首行 cycle,uptimeUs,<变量名...>；数值按 %.17g（能原样读回）
    std::string ToCsv() const;

private:
    TraceConfig cfg_;
    std::deque<TracePoint> points_;
    bool armed_{false};
    bool triggered_{false};
    long long triggerCycle_{-1};
    bool havePrev_{false};     // 是否已有一拍触发变量的电平可比
    double prev_{0.0};
    int afterTrigger_{0};      // 触发之后已经又采了几个点（postTrigger 判据）
};

}  // namespace rt
}  // namespace ladderapp
