#pragma once
// runtime 模块：Trace 采样记录器（纯 C++17、零 Qt、零 runtimecore 依赖）。
//
// 为什么单独成一个纯数据模块：采样这件事的判据是"第 N 拍的采样点必须等于第 N 拍的
// 变量真值"，它不该依赖扫描线程、EtherCAT 或工程装载。把环形缓冲、抽点、触发沿判定
// 全部收在这里之后，`trace_buffer_test` 可以直接喂点断言，不必起线程。
//
// 与 CODESYS Trace 对象的对应关系（最小形态，不做曲线编辑器）：
//   采样变量表   -> TraceConfig::vars
//   采样周期     -> TraceConfig::decimation（按**本 Trace 的节拍**抽点：未绑任务时是基周期，
//                   绑了任务时是该任务的激活次数 —— 节拍由引擎给，见 RuntimeEngine）
//   触发条件     -> TraceConfig::triggerVar + triggerEdge（沿 / 电平），或 triggerExpr（BOOL 表达式）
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
//   expression (triggerExpr):          a BOOL expression. Same rule as a level: the first
//         sample where it is true fires. The caller evaluates it (this module stays free of
//         the expression engine) and passes 1/0/NaN.
//
// Hysteresis (triggerHysteresis) turns the single-shot latch into a scope "Normal" mode:
// once triggered, the condition must first leave the release band (above: v <= level - h,
// below: v >= level + h, equal: |v-level| > tol + h, expression: false) before the next
// hold re-triggers and moves triggerCycle. 0 keeps the pre-BJ behaviour (latched once per
// arm), which also means old projects behave exactly as before.
//
// 刻意不做：离线采样文件格式（先给 CSV）、把采样点写进工程。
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
    std::string task;                // 绑定的任务名（空 = 每个扫描周期采样）
    std::vector<std::string> vars;   // 采样变量名（列序即这个序）
    int decimation = 1;              // 每 N 个节拍采一点（1 = 每拍都采）
    std::size_t capacity = 1024;     // 环形容量（采样点个数）
    std::string triggerVar;          // 空 = 无触发
    TraceEdge triggerEdge = TraceEdge::Rising;
    std::string triggerExpr;         // 非空 = 表达式触发（调用方求值后传 1/0/NaN）
    double triggerLevel = 0.0;       // threshold for Above/Below/Equal
    double triggerTolerance = 0.0;   // equality tolerance (>= 0); 0 = exact
    double triggerHysteresis = 0.0;  // release margin; 0 = one shot per arm
    int preTrigger = 0;              // 触发前最多保留多少点（0 = 按 capacity 环形保留）
    int postTrigger = 0;             // 触发后再采多少点停（0 = 不停，记到满/手动停）
    bool repeatTrigger = false;      // 重复触发模式：postTrigger 采满后自动复位等待下一次触发
};

struct TracePoint {
    // Sampling tick: the base-cycle number when the trace is not bound to a task, or the
    // activation count of its task when it is. Points from two traces are only comparable
    // through uptimeUs, not through this field.
    long long cycle = 0;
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
    int TriggerCount() const { return triggerCount_; }

    // 这一拍该不该采（抽点判据；唯一出处，引擎与测试同一份）。
    // tick = 本 Trace 自己的节拍序号：未绑任务是基周期号，绑了任务是该任务的激活次数。
    bool ShouldSample(long long tick) const;

    // 推一个采样点。values 不足时按 0 补齐、多余截断（不静默丢整点）。
    // triggerValue = 触发条件的当前值：变量触发时是变量值；表达式触发时调用方传
    // 1（真）/ 0（假）。Pass NaN when the variable could not be read (or the expression
    // could not be evaluated): NaN is neither 0 nor an edge, and must never satisfy a level.
    // 返回 true = 这一点真的进了缓冲（未 arm / 已采满停 都返回 false）。
    bool Push(long long tick, long long uptimeUs, std::vector<double> values,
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
    int triggerCount_{0};      // 累计触发次数（含重复触发）
    bool havePrev_{false};     // 是否已有一拍触发变量的电平可比
    double prev_{0.0};
    int afterTrigger_{0};      // 触发之后已经又采了几个点（postTrigger 判据）
};

}  // namespace rt
}  // namespace ladderapp
