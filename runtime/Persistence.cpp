// 启动工程/保持区持久化、诊断缓冲区、运行状态机的复位与单周期。
//
// 这三块是"能编能跑"与"能放在现场跑"之间的差距：
//   * 没有启动工程 —— 断电重启后 PLC 是空的，必须人工重新下载；
//   * 没有诊断缓冲区 —— 只有纯文本日志，上位机没法按码分派、没法确认清除，
//     而 WarnOnce 的永久去重还会让长期运行的设备漏报故障；
//   * 没有复位/单周期 —— IEC 61131-3 的运行模式只剩 run/pause/stop 三态。
//
// 放在独立文件里，避免再往已经三千行的 RuntimeEngine.cpp 里堆。
#include "RuntimeEngine.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <sstream>

#include "BootProject.h"
#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {
namespace rt {

// ===========================================================================
// 运行状态的文本口径
// ===========================================================================
bool ParseRunState(const std::string& text, RunState* out) {
    std::string t;
    t.reserve(text.size());
    for (char c : text) t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (t == "run" || t == "running") { if (out) *out = RunState::Running; return true; }
    if (t == "pause" || t == "paused") { if (out) *out = RunState::Paused; return true; }
    if (t == "stop" || t == "stopped") { if (out) *out = RunState::Stopped; return true; }
    return false;
}

bool IsActionState(const std::string& text) {
    std::string t;
    t.reserve(text.size());
    for (char c : text) t += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return t == "reset" || t == "warm" || t == "cold" || t == "single" || t == "cycle";
}

// ===========================================================================
// 启动工程与保持区
// ===========================================================================
void RuntimeEngine::SetBootDir(const std::string& dir) { bootDir_ = dir; }

void RuntimeEngine::SetBootProjectText(std::string text) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    bootProjectText_ = std::move(text);
}

bool RuntimeEngine::BootProjectExists() const {
    std::error_code ec;
    return std::filesystem::exists(BootProject::ProjectPath(bootDir_), ec);
}

void RuntimeEngine::SetRetainPersist(bool enable, long long periodMs) {
    retainPersist_ = enable;
    retainPersistPeriodMs_ = periodMs > 0 ? periodMs : 0;
}

std::map<std::string, IrValue> RuntimeEngine::RetainSnapshot() const {
    std::lock_guard<std::mutex> lk(varsMtx_);
    std::map<std::string, IrValue> out;
    for (std::size_t i = 0; i < interp_.VarSlotCount(); ++i) {
        const std::string n = interp_.VarSlotName(i);
        if (n.empty() || !interp_.IsRetain(n)) continue;
        out.emplace(n, interp_.VarSlotValue(i));
    }
    return out;
}

std::size_t RuntimeEngine::RestoreRetainValues(const std::map<std::string, IrValue>& values,
                                               std::string* err) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    std::size_t n = 0;
    for (const auto& kv : values) {
        // 只写已存在的槽：凭空建槽等于把"保持区里有、现在程序里没有"的旧变量
        // 复活成幽灵变量，监视表会多出一堆没人声明的名字。
        if (!interp_.KnownVar(kv.first)) continue;
        if (kv.second.IsStr()) interp_.SetStr(kv.first, kv.second.s, 0);
        else if (kv.second.IsReal()) interp_.SetReal(kv.first, kv.second.AsReal());
        else interp_.SetVar(kv.first, kv.second.AsInt());
        ++n;
    }
    if (err != nullptr) err->clear();
    return n;
}

bool RuntimeEngine::SaveBootProject(std::string* err) {
    if (!retainPersist_) {
        // RAM 档：明确告诉调用方"没写"，而不是假装成功 —— 现场以为有掉电保持
        // 才是最坏的结果。
        if (err != nullptr) *err = "掉电保存位置为 RAM，未落盘";
        return false;
    }
    std::string e;
    if (!BootProject::EnsureDir(bootDir_, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    std::string text;
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        text = bootProjectText_;
    }
    if (text.empty()) {
        if (err != nullptr) *err = "没有可保存的工程源码（装载期未记录工程文本）";
        return false;
    }
    if (!BootProject::SaveText(BootProject::ProjectPath(bootDir_), text, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    if (!SaveBootRetain(&e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    return true;
}

bool RuntimeEngine::SaveBootRetain(std::string* err) {
    if (!retainPersist_) return true;   // 未启用 = 无需写，不算错误
    std::string e;
    if (!BootProject::EnsureDir(bootDir_, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    const auto snap = RetainSnapshot();
    if (!BootProject::SaveRetain(BootProject::RetainPath(bootDir_), snap, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    lastRetainSave_ = std::chrono::steady_clock::now();
    return true;
}

void RuntimeEngine::PersistRetainIfDue() {
    if (!retainPersist_ || retainPersistPeriodMs_ <= 0) return;
    const auto now = std::chrono::steady_clock::now();
    if (lastRetainSave_.time_since_epoch().count() != 0 &&
        now - lastRetainSave_ < std::chrono::milliseconds(retainPersistPeriodMs_))
        return;
    std::string e;
    if (!SaveBootRetain(&e)) Log("警告: RETAIN 保持区落盘失败: " + e);
    // PERSISTENT 走同一个节拍（介质不同）。它比 RETAIN 更不能丢 —— 冷复位都
    // 不清的量，掉电丢了就是"承诺过的数据没了"。
    if (!SaveBootPersistent(&e)) Log("警告: PERSISTENT 保持区落盘失败: " + e);
}

void RuntimeEngine::CaptureColdValues() {
    // 装载期尾（初值已落地、扫描尚未开始）拍一张全槽快照：此后"回初值"有据可依，
    // 不必重新装载一遍工程（重新装载会连带重启 EtherCAT 与网络驱动）。
    coldValues_.clear();
    for (std::size_t i = 0; i < interp_.VarSlotCount(); ++i) {
        const std::string n = interp_.VarSlotName(i);
        if (n.empty()) continue;
        coldValues_.emplace(n, interp_.VarSlotValue(i));
    }
    // 声明初值表（冷启动基准）。来源是工程模型而不是槽：槽里的 RETAIN 项是
    // "装载期保留"的上一版现值，拿它当冷启动基准等于冷复位没复位。
    declInit_.clear();
    for (const auto& v : project_.globals) declInit_[v.name] = v.init;
    for (const auto& p : project_.pous)
        for (const auto& v : p.vars) declInit_[v.name] = v.init;
}

void RuntimeEngine::RestoreRetainFromBoot() {
    if (!retainPersist_) return;
    std::map<std::string, IrValue> saved;
    std::string e;
    if (!BootProject::LoadRetain(BootProject::RetainPath(bootDir_), saved, &e)) {
        // 保持区读不出来（首次启动 / 文件损坏）不是装载失败：程序照常从初值跑，
        // 但要留一条诊断，别让"RETAIN 没恢复"变成没人知道的静默行为。
        PushDiag(2101, kDiagWarning, kDiagSystem,
                 "保持区未恢复: " + e + "（程序从声明初值起步）", "boot");
        return;
    }
    const std::size_t n = RestoreRetainValues(saved, &e);
    if (n > 0) Log("保持区: 恢复 " + std::to_string(n) + " 个 RETAIN 变量现值");
}

void RuntimeEngine::RestorePersistentFromBoot() {
    if (!retainPersist_) return;
    std::map<std::string, IrValue> saved;
    std::string e;
    if (!BootProject::LoadRetain(BootProject::PersistentPath(bootDir_), saved, &e)) {
        // 与 RETAIN 同口径：读不出来不是装载失败，但必须留诊断 —— "PERSISTENT
        // 没恢复"比"RETAIN 没恢复"更隐蔽，因为用户对它的预期恰恰是"永远在"。
        PushDiag(2102, kDiagWarning, kDiagSystem,
                 "PERSISTENT 保持区未恢复: " + e + "（程序从声明初值起步）", "boot");
        return;
    }
    std::size_t n = 0;
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        for (const auto& kv : saved) {
            // 只写已存在的槽（与 RestoreRetainValues 同一条判据：不复活幽灵变量）
            if (!interp_.KnownVar(kv.first)) continue;
            if (kv.second.IsStr()) interp_.SetStr(kv.first, kv.second.s, 0);
            else if (kv.second.IsReal())
                interp_.SetReal(kv.first, kv.second.AsReal());
            else interp_.SetVar(kv.first, kv.second.AsInt());
            ++n;
        }
    }
    if (n > 0) Log("PERSISTENT 保持区: 恢复 " + std::to_string(n) + " 个变量现值");
}

bool RuntimeEngine::SaveBootPersistent(std::string* err) {
    if (!retainPersist_) return true;   // 未启用 = 无需写，不算错误（与 RETAIN 同口径）
    std::string e;
    if (!BootProject::EnsureDir(bootDir_, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    std::map<std::string, IrValue> snap;
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        for (std::size_t i = 0; i < interp_.VarSlotCount(); ++i) {
            const std::string n = interp_.VarSlotName(i);
            if (n.empty() || !interp_.IsPersistent(n)) continue;
            snap.emplace(n, interp_.VarSlotValue(i));
        }
    }
    if (!BootProject::SaveRetain(BootProject::PersistentPath(bootDir_), snap, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    return true;
}

std::size_t RuntimeEngine::ClearPersistent(std::string* err) {
    std::size_t n = 0;
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        // 归**声明初值**而不是 0：IEC 的"删除保持数据"之后变量应该回到与"刚下载"
        // 一致的状态。declInit_ 在装载期拍下（CaptureColdValues）。
        for (std::size_t i = 0; i < interp_.VarSlotCount(); ++i) {
            const std::string nm = interp_.VarSlotName(i);
            if (nm.empty() || !interp_.IsPersistent(nm)) continue;
            IrValue v;
            const auto it = declInit_.find(nm);
            if (it != declInit_.end()) v = IrValue(it->second);
            if (v.IsStr()) interp_.SetStr(nm, v.s, 0);
            else if (v.IsReal()) interp_.SetReal(nm, v.AsReal());
            else interp_.SetVar(nm, v.AsInt());
            ++n;
        }
    }
    // 落盘文件也要删：留着它，下次重启又会把旧值恢复回来，"删除"就白删了。
    std::error_code ec;
    std::filesystem::remove(BootProject::PersistentPath(bootDir_), ec);
    if (ec && err != nullptr) *err = ec.message();
    Log("PERSISTENT: 已删除保持数据（" + std::to_string(n) + " 个变量归声明初值）");
    PushDiag(2103, kDiagInfo, kDiagSystem,
             "PERSISTENT 保持数据已删除（" + std::to_string(n) + " 个变量）", "runtime");
    return n;
}

bool RuntimeEngine::LoadBootProject(std::string* err) {
    std::string text, e;
    if (!BootProject::LoadText(BootProject::ProjectPath(bootDir_), text, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    // 装载流程是文件入口（{#include} 按文件所在目录解析），boot 文本也得落一次盘。
    // 落盘位置就放在 boot 目录里：include 的相对路径与工程当初保存时一致。
    if (!BootProject::EnsureDir(bootDir_, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    const std::string staged = BootProject::ProjectPath(bootDir_) + ".staged";
    if (!BootProject::SaveText(staged, text, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    bootProjectText_ = text;
    const int rc = LoadAndCompile(staged, BootProject::DefaultDir().empty() ? "" : bootDir_);
    std::error_code ec;
    std::filesystem::remove(staged, ec);
    if (rc != 0) {
        if (err != nullptr)
            *err = "启动工程装载失败（rc=" + std::to_string(rc) + "），详见 stderr 诊断";
        return false;
    }
    return true;
}

// ===========================================================================
// 诊断缓冲区
// ===========================================================================
namespace {
std::string WallClockText() {
    const auto now = std::chrono::system_clock::now();
    const std::time_t t = std::chrono::system_clock::to_time_t(now);
    std::tm tmv{};
    localtime_s(&tmv, &t);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        now.time_since_epoch()).count() % 1000;
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d.%03d",
                  tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour,
                  tmv.tm_min, tmv.tm_sec, static_cast<int>(ms));
    return buf;
}
}  // namespace

void RuntimeEngine::PushDiag(int code, int severity, int category,
                             const std::string& text, const std::string& source,
                             int line, int col) {
    bool stop = false;
    {
        std::lock_guard<std::mutex> lk(diagMtx_);
        // 同码同源合并：只推进 count。合并的是"缓冲区里的同一条"，不是永久去重 ——
        // 确认之后再发生会重新开一条（见 AckDiagnostics 的 acknowledged 参与匹配）。
        for (auto it = diags_.rbegin(); it != diags_.rend(); ++it) {
            if (it->code == code && it->source == source && it->line == line &&
                it->col == col && !it->acknowledged) {
                ++it->count;
                it->uptimeMs = static_cast<long long>(UptimeMs());
                it->wallClock = WallClockText();
                return;
            }
        }
        DiagEntry d;
        d.seq = ++diagSeq_;
        d.uptimeMs = static_cast<long long>(UptimeMs());
        d.wallClock = WallClockText();
        d.code = code;
        d.severity = severity;
        d.category = category;
        d.text = text;
        d.source = source;
        d.line = line;
        d.col = col;
        d.count = 1;
        if (diags_.size() >= kDiagCapacity) diags_.erase(diags_.begin());
        diags_.push_back(std::move(d));
        // 上游（IrInterpreter 的 WarnOnce 出口）已经限过频，这里不再重复打印，
        // 只在首次入缓冲时进一次文本日志，保证 GetLog 那个老通道也看得见。
    }
    // 锁外判定停机：SetState 会打日志，日志锁与诊断锁不嵌套
    if (severity >= kDiagError) {
        if (category == kDiagSystem && stopOnConfigError_) stop = true;
        else if (stopOnSystemError_) stop = true;
    }
    if (stop && State() == RunState::Running) {
        Log("诊断: 触发停机（severity=" + std::to_string(severity) +
            " code=" + std::to_string(code) + "）");
        SetState(RunState::Stopped);
    }
}

std::vector<DiagEntry> RuntimeEngine::Diagnostics(std::size_t maxN) const {
    std::lock_guard<std::mutex> lk(diagMtx_);
    if (maxN == 0 || maxN >= diags_.size()) return diags_;
    return std::vector<DiagEntry>(diags_.end() - static_cast<long long>(maxN), diags_.end());
}

std::size_t RuntimeEngine::AckDiagnostics() {
    std::lock_guard<std::mutex> lk(diagMtx_);
    std::size_t n = 0;
    for (auto& d : diags_) {
        if (d.acknowledged) continue;
        d.acknowledged = true;
        ++n;
    }
    return n;
}

std::size_t RuntimeEngine::ClearDiagnostics() {
    std::lock_guard<std::mutex> lk(diagMtx_);
    const std::size_t n = diags_.size();
    diags_.clear();
    return n;
}

std::size_t RuntimeEngine::UnackedErrorCount() const {
    std::lock_guard<std::mutex> lk(diagMtx_);
    std::size_t n = 0;
    for (const auto& d : diags_)
        if (!d.acknowledged && d.severity >= kDiagError) ++n;
    return n;
}

void RuntimeEngine::ResetWarnHistory() {
    std::lock_guard<std::mutex> lk(varsMtx_);
    interp_.ClearWarnHistory();
}

void RuntimeEngine::SetStopOnError(bool stopOnSystem, bool stopOnConfig) {
    stopOnSystemError_ = stopOnSystem;
    stopOnConfigError_ = stopOnConfig;
}

// ===========================================================================
// 复位与单周期
// ===========================================================================
bool RuntimeEngine::Reset(bool cold) {
    if (!loaded_) {
        PushDiag(2201, kDiagWarning, kDiagSystem, "复位被忽略：尚未装载工程", "runtime");
        return false;
    }
    std::lock_guard<std::mutex> lk(varsMtx_);
    std::size_t n = 0;
    for (const auto& kv : coldValues_) {
        // PERSISTENT（IEC 61131-3 第 3 版）**连冷复位都不清**：它与 RETAIN 的全部
        // 差别就在清除时机 —— RETAIN 冷复位归初值，PERSISTENT 只认显式的
        // "删除保持数据"（ClearPersistent）。混进 RETAIN 判定会让冷复位把该留
        // 的量一起清掉。
        if (interp_.IsPersistent(kv.first)) continue;
        // 热复位保留 RETAIN 现值（IEC：RETAIN 是掉电保持量，热启动不该清掉它）；
        // 冷复位连它一起回**声明初值**，等同"刚下载完"的状态。
        //
        // 冷启动基准必须取声明初值而不是快照值：RETAIN 变量在装载期是"保留现值"
        // （InitVar 对已有槽跳过），快照里的那一项是上一版的旧值 —— 拿它当基准
        // 会得到"冷复位之后计数器从上次的数接着走"，比不复位更难查。
        if (!cold && interp_.IsRetain(kv.first)) continue;
        IrValue v = kv.second;
        if (cold) {
            // 只覆盖数值型：字符串/REAL 的声明初值不在 VarDecl.init 这一个字段里，
            // 用快照值（装载期落地的那份）反而是对的。
            const auto it = declInit_.find(kv.first);
            if (it != declInit_.end() && !kv.second.IsStr() && !kv.second.IsReal())
                v = IrValue(it->second);
        }
        if (v.IsStr()) interp_.SetStr(kv.first, v.s, 0);
        else if (v.IsReal()) interp_.SetReal(kv.first, v.AsReal());
        else interp_.SetVar(kv.first, v.AsInt());
        ++n;
    }
    if (cold) {
        // ST 的声明初值由 `$st_init_<POU>` 守卫在**首次执行**时写入。冷启动要让
        // 它们重新生效，否则 ST 里 `x : INT := 5;` 的 5 在冷复位后再也不会被写。
        std::size_t guards = 0;
        for (std::size_t i = 0; i < interp_.VarSlotCount(); ++i) {
            const std::string nm = interp_.VarSlotName(i);
            if (nm.rfind("$st_init_", 0) != 0) continue;
            interp_.SetVar(nm, 0);
            ++guards;
        }
        if (guards > 0) Log("冷复位: 清除 " + std::to_string(guards) +
                            " 个 ST 初值守卫（块内声明初值将重新生效）");
    }
    // 复位任务状态：看门狗 ERROR / 操作员 STOP 都撤掉，否则"复位了还是不跑"，
    // 而原因藏在任务表里没人看得到。
    for (auto& t : schedTasks_) {
        t.inError = false;
        t.stopped = false;
        t.pending = false;
        t.nextDueUs = 0;
        t.lastWarnUs = 0;
    }
    reqStop_.store(0);
    reqStart_.store(0);
    reqReset_.store(0);
    errBits_.store(0);
    stopBits_.store(0);
    interp_.ClearWarnHistory();
    // 复位本身就是"重新开始"，还没确认的诊断跟着清 —— 留着会让下一次故障
    // 被合并进旧条目里，看时间戳才发现是两条。
    for (auto& d : diags_) d.acknowledged = false;
    Log("复位: " + std::string(cold ? "冷复位" : "热复位") + " —— " +
        std::to_string(n) + " 个变量回到声明初值" +
        (cold ? "（含 RETAIN）" : "（RETAIN 保留现值）"));
    return true;
}

bool RuntimeEngine::SingleCycle() {
    if (!loaded_) {
        PushDiag(2202, kDiagWarning, kDiagSystem, "单周期被忽略：尚未装载工程", "runtime");
        return false;
    }
    const RunState s = State();
    if (s == RunState::Running) {
        // 运行中"再跑一拍"没有定义：扫描线程已经在跑了，第二次进入会与它抢锁。
        PushDiag(2203, kDiagWarning, kDiagSystem,
                 "单周期被忽略：当前是运行态（先停止或暂停）", "runtime");
        return false;
    }
    {
        // 一整个扫描周期：周期头采输入 -> 执行 -> 周期尾推输出。只跑半截（比如只
        // RunUntilPause 不 FlushOutputs）会得到"看着动了、输出没出去"的假象。
        // 锁范围只盖执行段：下面的 SaveBootRetain 内部会拿同一把 varsMtx_
        //（RetainSnapshot），锁内调它就是 std::mutex 重入 —— 未定义行为。
        std::lock_guard<std::mutex> lk(varsMtx_);
        InjectFeedback();
        interp_.CycleStart();
        if (taskScheduled_) {
            // 单周期按"全部任务都到期"跑一遍，而不是按调度相位挑几个 —— 点动的
            // 目的就是看程序在这一拍做什么，漏掉慢任务会让人以为它坏了。
            std::vector<int> all;
            for (const auto& t : schedTasks_)
                for (int id : t.segIds) all.push_back(id);
            interp_.RunActivation(all);
        } else {
            interp_.RunUntilPause();
        }
        interp_.FlushOutputs();
    }
    std::string e;
    (void)SaveBootRetain(&e);   // 锁外：单周期也算一次进度，保持区跟着走
    Log("单周期: 执行完毕（状态仍为 " + std::string(StateName(s)) + "）");
    return true;
}

//-----------------------------------------------------------------------------
// 在线调试：远程断点 / 单步（CODESYS 的 Debug 菜单；服务码 0x0090-0x0092）。
//
// 断点与单步都复用解释器自带的闸门 —— RunActivation / RunUntilPause 命中断点
// 即置 Paused 并停在断点 Op 前（irvm 的 resumeSkip 还保证 Continue 后不会原地
// 再停一次）。所以运行时这一层只做四件事：把 (seg,pc) 交给解释器、推进一拍、
// 读回暂停位置、把 RunState 摆到"暂停"。全部在 varsMtx_ 内完成，与扫描线程互斥。
//
// 原生代码后端直接跑机器码、不过解释器，断点无处可挂 —— 一律拒绝并记诊断，
// 而不是让用户设了断点却发现永远不停（那比不支持更难查）。
//-----------------------------------------------------------------------------
bool RuntimeEngine::DebugSetBreakpoints(const std::vector<std::pair<int,int>>& bps) {
    if (nativeReady_) {
        PushDiag(2210, kDiagWarning, kDiagSystem,
                 "断点被忽略：当前是原生代码后端（不经过解释器，无法挂断点）", "runtime");
        return false;
    }
    if (!loaded_) {
        PushDiag(2211, kDiagWarning, kDiagSystem, "断点被忽略：尚未装载工程", "runtime");
        return false;
    }
    std::lock_guard<std::mutex> lk(varsMtx_);
    interp_.SetBreakpoints(bps);   // BpLoc 就是 pair<int,int>，无需转换
    debugBps_ = bps;
    // 换了一批断点：之前的暂停位置不再有意义（可能落在新断点之前）
    debugPaused_.store(false, std::memory_order_relaxed);
    Log("调试: 断点已更新（" + std::to_string(bps.size()) + " 个）");
    return true;
}

void RuntimeEngine::DebugClearBreakpoints() {
    if (nativeReady_) return;
    std::lock_guard<std::mutex> lk(varsMtx_);
    interp_.ClearBreakpoints();
    debugBps_.clear();
}

void RuntimeEngine::DebugDisable() {
    // 不看 nativeReady_：换工程/下载时无论如何都要把调试痕迹清干净，否则旧断点
    // 会落在新程序的段号上（段号是下标，新工程段序一变就指错地方）。
    std::lock_guard<std::mutex> lk(varsMtx_);
    interp_.ClearBreakpoints();
    debugBps_.clear();
    debugPaused_.store(false, std::memory_order_relaxed);
}

DebugStatus RuntimeEngine::DebugQuery() {
    DebugStatus st;
    st.native = nativeReady_;
    st.state = State();
    std::lock_guard<std::mutex> lk(varsMtx_);
    st.breakCount = static_cast<int>(debugBps_.size());
    if (interp_.Paused()) {
        st.paused = true;
        st.seg = interp_.CurrentSeg();
        st.pc = interp_.CurrentPc();
    }
    return st;
}

bool RuntimeEngine::DebugStep() {
    if (nativeReady_) {
        PushDiag(2212, kDiagWarning, kDiagSystem,
                 "单步被忽略：当前是原生代码后端（不经过解释器）", "runtime");
        return false;
    }
    if (!loaded_) {
        PushDiag(2213, kDiagWarning, kDiagSystem, "单步被忽略：尚未装载工程", "runtime");
        return false;
    }
    int seg = -1;
    int pc = -1;
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        if (!interp_.Paused()) {
            // 还没停在任何位置（首次单步）：从新周期起点开始，而不是从上一轮
            // 遗留的残位置接着跑
            InjectFeedback();
            interp_.CycleStart();
        }
        if (taskScheduled_) {
            // 单步按"全部任务段"跑：点动的目的就是看程序这一刻做什么，漏掉慢任务
            // 会让人以为它坏了（与 SingleCycle 同口径）
            std::vector<int> all;
            for (const auto& t : schedTasks_)
                for (int id : t.segIds) all.push_back(id);
            interp_.RunActivation(all);
        } else {
            interp_.RunUntilPause();
        }
        // 跑完整个周期才推输出；命中断点则停在半截，不推（半截结果送出去就是
        // 现场误动作）
        if (!interp_.Paused()) interp_.FlushOutputs();
        (void)interp_.TakeMcActions();
        seg = interp_.CurrentSeg();
        pc = interp_.CurrentPc();
    }
    // 无论停在断点还是周期末，都算"调试暂停"：下一步由用户决定
    debugPaused_.store(true, std::memory_order_relaxed);
    SetState(RunState::Paused);
    Log("调试: 单步完成，停在段 " + std::to_string(seg) + " 的第 " +
        std::to_string(pc) + " 条指令");
    return true;
}

bool RuntimeEngine::DebugContinue() {
    if (nativeReady_) {
        PushDiag(2214, kDiagWarning, kDiagSystem,
                 "继续被忽略：当前是原生代码后端（不经过解释器）", "runtime");
        return false;
    }
    if (!loaded_) {
        // 与 DebugStep / DebugSetBreakpoints 同一口径：未装载时不能悄悄把状态摆成
        // 运行（那会让"没程序在跑"的设备对外宣称 Running，且没有任何东西会推进它）
        PushDiag(2215, kDiagWarning, kDiagSystem, "继续被忽略：尚未装载工程", "runtime");
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        // 断点**保留**（CODESYS 的 Continue 就是"跑到下一个断点"）。解释器的
        // resumeSkip 会豁免上次命中的那一条，不会原地立刻再停一次。
        debugPaused_.store(false, std::memory_order_relaxed);
        // 暂停标志也要一起清：继续之后 GetDebugStatus 不能再回那个已经作废的位置
        // （state 是 run、paused 却是 true 且带着旧 seg/pc，上位机会把它画成当前暂停点）
        interp_.ClearPause();
    }
    SetState(RunState::Running);
    Log("调试: 继续运行");
    return true;
}

}  // namespace rt
}  // namespace ladderapp
