// ST 调试会话实现。见 StDebugger.h。
#include "StDebugger.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "ladderapp/st/StEngine.hpp"  // StAnnotateOpBits（位宽补注）

using ladderapp::IrOp;
using BpLoc = ladderapp::rt::IrInterpreter::BpLoc;

namespace {

// 把用户敲的文本按**槽的当前形态**折成一个 IrValue。形态判据与 ForceVar 原先
// 的那段完全一致（浮点槽吃双精度、字符串槽吃原文、其余吃整数，BOOL 槽接受
// TRUE/FALSE 字面量），失败时 why 给出可展示的原因。强制与写值共用这一份 ——
// 两者的差别只在"落库后是否登记进强制表"，输入解析没有第二套口径。
bool ParseSlotText(const ladderapp::IrValue& cur, const QString& text,
                   ladderapp::IrValue* v, std::string& why)
{
    if (cur.IsStr()) {
        *v = ladderapp::IrValue::FromStr(text.toStdString());
        return true;
    }
    if (cur.IsReal()) {
        bool ok = false;
        const double d = text.toDouble(&ok);
        if (!ok) {
            why = "该变量是 REAL/LREAL，需要浮点值";
            return false;
        }
        *v = ladderapp::IrValue::FromReal(d);
        return true;
    }
    // BOOL 槽在监视表里显示 TRUE/FALSE，用户多半照着敲回来
    QString t = text.trimmed();
    if (t.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0) t = QStringLiteral("1");
    if (t.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0) t = QStringLiteral("0");
    bool ok = false;
    const long long i = t.toLongLong(&ok);
    if (!ok) {
        why = "该变量是整型/位串，需要十进制整数";
        return false;
    }
    *v = ladderapp::IrValue(i);
    return true;
}

}   // namespace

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
    // 位宽补注（与 RuntimeEngine 同一口径）：ST 段编译期已带位宽；LD/FBD 段按
    // EditorWindow 传入的声明表补上，否则 `w : WORD` 的移位/旋转/按位取反会按
    // 64 位槽算 —— 编辑器里看到的和现场运行不一致。
    if (!typeBits_.empty()) {
        std::size_t n = 0;
        for (auto& seg : segments) n += ladderapp::StAnnotateOpBits(seg, typeBits_);
        if (n > 0)
            ioNote_ = tr("位宽补注：%1 处移位/旋转/按位取反按声明位宽计算").arg(n);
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

// 强制/写值共用的入口：按槽的当前形态折出 IrValue（ParseSlotText），名字不在
// 快照里一律拒绝（不创建槽位，与运行期 ForceValues 同一道门禁）。
static bool ResolveSlotValue(ladderapp::rt::IrInterpreter& interp, const QString& name,
                             const QString& text, std::string& why,
                             ladderapp::IrValue* out)
{
    // 强制不创建槽位：名字必须已经在快照里（直接寻址单元住在 I/O 映像里，
    // 也在快照里）。
    const auto snap = interp.ValueSnapshot();
    const auto it = snap.find(name.toStdString());
    if (it == snap.end()) {
        why = "变量不存在（强制/写值都不创建槽位）";
        return false;
    }
    return ParseSlotText(it->second, text, out, why);
}

bool StDebugger::ForceVar(const QString& name, const QString& text, std::string& why)
{
    why.clear();
    ladderapp::IrValue v;
    if (!ResolveSlotValue(interp_, name, text, why, &v)) return false;
    // 槽位形态交给 SetForce 自己判（slotForm=0），只读别名/形态不符由它拒绝并写 why
    return interp_.SetForce(name.toStdString(), v, why);
}

bool StDebugger::WriteVar(const QString& name, const QString& text, std::string& why)
{
    why.clear();
    ladderapp::IrValue v;
    if (!ResolveSlotValue(interp_, name, text, why, &v)) return false;
    // "写入值"（CODESYS 口径）与"强制值"是两件事：写值只改这一格一次，下一拍
    // 程序赋值/周期头输入注入就把它覆盖；强制带 F 标记、要撤除才消失。
    // 实现 = SetForce（复用全部形态/只读/别名校验，且先写穿一次）紧接 ReleaseForce
    //（撤掉强制登记）。净效果：值留在槽里、不进强制表、不产生 F 标记，正是"写一次"。
    if (!interp_.SetForce(name.toStdString(), v, why)) return false;
    interp_.ReleaseForce(name.toStdString());
    return true;
}

std::map<std::string, std::string> StDebugger::ForceTexts()
{
    std::map<std::string, std::string> out;
    for (const auto& kv : interp_.Forces()) {
        std::string t = kv.second.AsStr();
        if (kv.second.IsStr()) t = "'" + t + "'";
        else if (kv.second.IsReal()) t = ladderapp::ShortestRealText(kv.second.d);
        else t = std::to_string(kv.second.AsInt());
        out[kv.first] = t;
    }
    return out;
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
