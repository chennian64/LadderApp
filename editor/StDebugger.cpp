// ST 调试会话实现。见 StDebugger.h。
#include "StDebugger.h"

#include <algorithm>
#include <memory>
#include <utility>

using ladderapp::IrOp;
using BpLoc = ladderapp::rt::IrInterpreter::BpLoc;

StDebugger::StDebugger(QObject* parent) : QObject(parent) {}

bool StDebugger::Build(std::vector<std::vector<IrOp>> segments,
                       std::vector<std::vector<int>> opDocLines,
                       std::vector<std::pair<std::string, std::string>> addrBindings,
                       const ladderapp::IoConfig& io,
                       QString* err)
{
    if (segments.empty()) {
        if (err) *err = tr("没有可调试的段（工程未编译？）");
        return false;
    }
    if (segments.size() != opDocLines.size()) {
        if (err) *err = tr("行号映射与段数不一致");
        return false;
    }
    interp_.SetSegments(std::move(segments));
    // 仿真也走过程映像：对面按工程 io 段构造，每个周期头灌 %I、周期尾推 %Q
    BindSimulationIo(io);
    // 定位变量登记：仿真/调试用的解释器实例每次建会话都要重绑
    for (const auto& [nm, addr] : addrBindings)
        interp_.BindDirectAddress(nm, addr);
    opDocLines_ = std::move(opDocLines);
    active_ = true;
    cycleFinished_ = false;
    interp_.ClearBreakpoints();
    // 重新应用文档行断点
    if (!bpDocLines_.isEmpty()) SetBreakpoints(bpDocLines_);
    return true;
}

// 仿真的 I/O 对面。与运行期的差别只有一处必须讲明：编辑器没有主站，
// io.mode=ethercat 在仿真里只能由虚拟通道顶替；照搬"接真板"会让仿真读到一个
// 全 0 的输入映像，看起来像程序错了而不是环境缺硬件。io.mode=off 则照实不接板。
void StDebugger::BindSimulationIo(const ladderapp::IoConfig& io)
{
    const size_t inB = static_cast<size_t>(io.inputBytes);
    const size_t outB = static_cast<size_t>(io.outputBytes);

    std::vector<int> slaves{0};
    for (const auto& e : io.map)
        if (std::find(slaves.begin(), slaves.end(), e.slave) == slaves.end())
            slaves.push_back(e.slave);

    virtCh_.clear();
    for (int s : slaves)
        virtCh_.emplace(s, ladderapp::VirtualChannels(inB * 8, outB * 8));
    ioPanelSlave_ = 0;
    for (const auto& e : io.map) {
        if (e.input) { ioPanelSlave_ = e.slave; break; }
    }

    ioNote_.clear();
    ioBoard_.reset();
    if (io.mode == "off" || (inB == 0 && outB == 0)) {
        ioNote_ = tr("io.mode=%1：仿真不接 I/O 板，%I/%Q 只在本周期内自洽")
                      .arg(QString::fromStdString(io.mode));
    } else {
        if (io.mode == "ethercat")
            ioNote_ = tr("io.mode=ethercat 在仿真里由虚拟通道顶替（编辑器无主站）；"
                         "现场行为请用 ladderRuntime 验");
        auto resolve = [this](int slave) -> ladderapp::IoChannelSource* {
            auto it = virtCh_.find(slave);
            return it == virtCh_.end() ? nullptr : &it->second;
        };
        ioBoard_ = std::make_unique<ladderapp::MappedIoBoard>(io.map, resolve, inB, outB);
    }
    interp_.BindIoBoard(ioBoard_.get());
}

void StDebugger::SetBreakpoints(const QSet<int>& docLines)
{
    bpDocLines_ = docLines;
    if (!active_) return;
    std::vector<BpLoc> bps;
    for (int line : docLines) {
        for (size_t seg = 0; seg < opDocLines_.size(); ++seg) {
            const auto& lines = opDocLines_[seg];
            for (int pc = 0; pc < static_cast<int>(lines.size()); ++pc)
                if (lines[pc] == line)
                    bps.push_back({static_cast<int>(seg), pc});
        }
    }
    interp_.SetBreakpoints(std::move(bps));
}

int StDebugger::PauseDocLine() const
{
    if (!interp_.Paused()) return -1;
    const int seg = interp_.CurrentSeg();
    const int pc = interp_.CurrentPc();
    if (seg < 0 || seg >= static_cast<int>(opDocLines_.size())) return -1;
    const auto& lines = opDocLines_[seg];
    if (pc < 0 || pc >= static_cast<int>(lines.size())) return -1;
    return lines[pc];
}

void StDebugger::CycleStart()
{
    if (!active_) return;
    cycleFinished_ = false;
    interp_.CycleStart();
}

bool StDebugger::Continue()
{
    if (!active_) return false;
    if (!interp_.Paused() && cycleFinished_) CycleStart();  // 新周期
    if (interp_.RunUntilPause()) {
        cycleFinished_ = false;
        emit paused(PauseDocLine());
        return true;
    }
    cycleFinished_ = true;
    emit cycleFinished();
    return false;
}

bool StDebugger::StepCycle()
{
    if (!active_) return false;
    CycleStart();
    return Continue();
}

bool StDebugger::StepLine()
{
    if (!active_) return false;
    // 临时断点：全部有源码映射的 Op 上，排除当前暂停行（同一条语句编译为
    // 多个 Op，行内步进应跨到下一条语句）。不经 SetBreakpoints（避免覆盖
    // bpDocLines_），步进结束即还原文档行断点。
    const bool wasPaused = interp_.Paused();
    const int curLine = wasPaused ? PauseDocLine() : -1;
    std::vector<BpLoc> tmp;
    for (size_t seg = 0; seg < opDocLines_.size(); ++seg) {
        const auto& lines = opDocLines_[seg];
        for (int pc = 0; pc < static_cast<int>(lines.size()); ++pc) {
            const int ln = lines[pc];
            if (ln < 0 || (wasPaused && ln == curLine)) continue;
            tmp.push_back({static_cast<int>(seg), pc});
        }
    }
    interp_.SetBreakpoints(std::move(tmp));

    if (!wasPaused && cycleFinished_) CycleStart();
    const bool hit = interp_.RunUntilPause();
    SetBreakpoints(bpDocLines_);  // 还原
    if (hit) {
        cycleFinished_ = false;
        emit paused(PauseDocLine());
        return true;
    }
    cycleFinished_ = true;
    emit cycleFinished();
    return false;
}

void StDebugger::ForceVar(const QString& name, long long value)
{
    interp_.SetVar(name.toStdString(), value);
}

void StDebugger::Reset()
{
    interp_.ClearBreakpoints();
    interp_.SetSegments({});
    opDocLines_.clear();
    bpDocLines_.clear();
    active_ = false;
    cycleFinished_ = false;
}
