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
#include "AlarmHistoryStore.h"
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
    return t == "reset" || t == "warm" || t == "cold" || t == "origin" ||
           t == "resetorigin" || t == "single" || t == "cycle";
}

// ===========================================================================
// 启动工程与保持区
// ===========================================================================
void RuntimeEngine::SetBootDir(const std::string& dir) {
    std::lock_guard<std::mutex> lk(bootMtx_);
    bootDir_ = dir;
}

std::string RuntimeEngine::BootDirCopy() const {
    std::lock_guard<std::mutex> lk(bootMtx_);
    return bootDir_;
}

void RuntimeEngine::SetBootProjectText(std::string text) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    bootProjectText_ = std::move(text);
}

bool RuntimeEngine::BootProjectExists() const {
    std::error_code ec;
    return std::filesystem::exists(BootProject::ProjectPath(BootDirCopy()), ec);
}

void RuntimeEngine::SetRetainPersist(bool enable, long long periodMs) {
    retainPersist_.store(enable, std::memory_order_release);
    retainPersistPeriodMs_.store(periodMs > 0 ? periodMs : 0, std::memory_order_release);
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

std::size_t RuntimeEngine::RestoreRetainValuesLocked(
    const std::map<std::string, IrValue>& values) {
    std::size_t n = 0;
    for (const auto& kv : values) {
        // 只写已存在且确实属于 RETAIN 名单的槽：既不复活幽灵变量，也不覆盖非 RETAIN 变量。
        if (!interp_.IsRetain(kv.first) || !interp_.KnownVar(kv.first)) continue;
        const auto vt = varTypes_.find(kv.first);
        const std::string t = vt != varTypes_.end() ? vt->second : std::string();
        if (kv.second.IsStr()) interp_.SetStr(kv.first, kv.second.s, StrAuxForType(t));
        else if (kv.second.IsReal()) interp_.SetReal(kv.first, kv.second.AsReal());
        else interp_.SetVar(kv.first, kv.second.AsInt());
        ++n;
    }
    return n;
}

std::size_t RuntimeEngine::RestoreRetainValues(const std::map<std::string, IrValue>& values,
                                               std::string* err) {
    std::lock_guard<std::mutex> lk(varsMtx_);
    const std::size_t n = RestoreRetainValuesLocked(values);
    if (err != nullptr) err->clear();
    return n;
}

bool RuntimeEngine::SaveBootProject(std::string* err) {
    if (!retainPersist_.load(std::memory_order_acquire)) {
        // RAM 档：明确告诉调用方"没写"，而不是假装成功 —— 现场以为有掉电保持
        // 才是最坏的结果。
        if (err != nullptr) *err = "掉电保存位置为 RAM，未落盘";
        return false;
    }
    const std::string dir = BootDirCopy();
    std::string e;
    if (!BootProject::EnsureDir(dir, &e)) {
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
    if (!BootProject::SaveText(BootProject::ProjectPath(dir), text, &e)) {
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
    if (!retainPersist_.load(std::memory_order_acquire)) return true;   // 未启用 = 无需写，不算错误
    const std::string dir = BootDirCopy();
    std::string e;
    if (!BootProject::EnsureDir(dir, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    const auto snap = RetainSnapshot();
    if (!BootProject::SaveRetain(BootProject::RetainPath(dir), snap, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    {
        std::lock_guard<std::mutex> blk(bootMtx_);
        lastRetainSave_ = std::chrono::steady_clock::now();
    }
    return true;
}

void RuntimeEngine::EnsurePersistThreadLocked() {
    if (persistStarted_) return;
    persistStarted_ = true;
    persistStop_ = false;
    persistThread_ = std::thread(&RuntimeEngine::PersistWorkerLoop, this);
}

void RuntimeEngine::StopPersistThread() {
    {
        std::lock_guard<std::mutex> lk(persistMtx_);
        persistStop_ = true;
        if (!persistStarted_) return;
    }
    persistCv_.notify_all();
    if (persistThread_.joinable()) persistThread_.join();
    {
        std::lock_guard<std::mutex> lk(persistMtx_);
        persistStarted_ = false;
    }
}

void RuntimeEngine::PersistWorkerLoop() {
#ifdef _WIN32
    ::SetThreadPriority(::GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
#endif
    for (;;) {
        PersistJob job;
        {
            std::unique_lock<std::mutex> lk(persistMtx_);
            persistCv_.wait(lk, [this] { return persistStop_ || !persistQueue_.empty(); });
            if (persistStop_ && persistQueue_.empty()) return;
            job = std::move(persistQueue_.front());
            persistQueue_.pop_front();
        }
        const std::string dir = BootDirCopy();
        if (job.saveRetain) {
            std::string e;
            if (!BootProject::EnsureDir(dir, &e) ||
                !BootProject::SaveRetain(BootProject::RetainPath(dir), job.retainSnap, &e)) {
                Log("警告: RETAIN 保持区落盘失败: " + e, kLogWarning, kDiagSystem);
            }
        }
        if (job.savePersistent) {
            std::string e;
            if (!BootProject::EnsureDir(dir, &e) ||
                !BootProject::SaveRetain(BootProject::PersistentPath(dir), job.persistentSnap, &e)) {
                Log("警告: PERSISTENT 保持区落盘失败: " + e, kLogWarning, kDiagSystem);
            }
        }
        if (!job.alarmEvents.empty()) {
            FlushAlarmHistoryEvents(std::move(job.alarmEvents));
        }
    }
}

void RuntimeEngine::PersistRetainIfDue() {
    const long long periodMs = retainPersistPeriodMs_.load(std::memory_order_acquire);
    if (!retainPersist_.load(std::memory_order_acquire) || periodMs <= 0) return;
    const auto now = std::chrono::steady_clock::now();
    {
        std::lock_guard<std::mutex> blk(bootMtx_);
        if (lastRetainSave_.time_since_epoch().count() != 0 &&
            now - lastRetainSave_ < std::chrono::milliseconds(periodMs))
            return;
        lastRetainSave_ = now;
    }
    // 扫描线程内仅拷贝 RETAIN/PERSISTENT 快照，JSON 序列化与磁盘刷盘全部移交后台低优先级线程
    std::map<std::string, IrValue> retainSnap;
    std::map<std::string, IrValue> persistentSnap;
    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        for (std::size_t i = 0; i < interp_.VarSlotCount(); ++i) {
            const std::string& n = interp_.VarSlotName(i);
            if (n.empty()) continue;
            if (interp_.IsRetain(n)) retainSnap.emplace(n, interp_.VarSlotValue(i));
            if (interp_.IsPersistent(n)) persistentSnap.emplace(n, interp_.VarSlotValue(i));
        }
    }
    {
        std::lock_guard<std::mutex> lk(persistMtx_);
        if (persistStop_) return;
        // 若队列尾部已有一个未消费的快照任务，直接覆盖为最新快照防止积压
        if (!persistQueue_.empty() &&
            (persistQueue_.back().saveRetain || persistQueue_.back().savePersistent)) {
            persistQueue_.back().saveRetain = true;
            persistQueue_.back().retainSnap = std::move(retainSnap);
            persistQueue_.back().savePersistent = true;
            persistQueue_.back().persistentSnap = std::move(persistentSnap);
        } else {
            PersistJob job;
            job.saveRetain = true;
            job.retainSnap = std::move(retainSnap);
            job.savePersistent = true;
            job.persistentSnap = std::move(persistentSnap);
            persistQueue_.push_back(std::move(job));
        }
        EnsurePersistThreadLocked();
    }
    persistCv_.notify_one();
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
    // 声明初值表（冷启动基准，带值形态）。来源是工程模型而不是槽：槽里的 RETAIN 项是
    // "装载期保留"的上一版现值，拿它当冷启动基准等于冷复位没复位。
    auto makeDeclInit = [](const VarDecl& v) -> IrValue {
        std::string up;
        for (char c : v.type)
            up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (up == "REAL" || up == "LREAL")
            return IrValue::FromReal(static_cast<double>(v.init));
        if (up.rfind("STRING", 0) == 0 || up.rfind("WSTRING", 0) == 0 ||
            up.rfind("CHAR", 0) == 0 || up.rfind("WCHAR", 0) == 0)
            return IrValue::FromStr(std::string());
        return IrValue(v.init);
    };
    declInit_.clear();
    for (const auto& v : project_.globals) declInit_[v.name] = makeDeclInit(v);
    for (const auto& p : project_.pous) {
        for (const auto& v : p.vars) {
            const IrValue iv = makeDeclInit(v);
            declInit_.emplace(v.name, iv);
            if (!p.name.empty()) declInit_[p.name + "." + v.name] = iv;
        }
    }
}

void RuntimeEngine::RestoreRetainFromBootLocked() {
    if (!retainPersist_.load(std::memory_order_acquire)) return;
    std::map<std::string, IrValue> saved;
    std::string e;
    if (!BootProject::LoadRetain(BootProject::RetainPath(BootDirCopy()), saved, &e)) {
        PushDiag(2101, kDiagWarning, kDiagSystem,
                 "保持区未恢复: " + e + "（程序从声明初值起步）", "boot");
        return;
    }
    const std::size_t n = RestoreRetainValuesLocked(saved);
    if (n > 0) Log("保持区: 恢复 " + std::to_string(n) + " 个 RETAIN 变量现值");
}

void RuntimeEngine::RestoreRetainFromBoot() {
    std::lock_guard<std::mutex> lk(varsMtx_);
    RestoreRetainFromBootLocked();
}

void RuntimeEngine::RestorePersistentFromBootLocked() {
    if (!retainPersist_.load(std::memory_order_acquire)) return;
    std::map<std::string, IrValue> saved;
    std::string e;
    if (!BootProject::LoadRetain(BootProject::PersistentPath(BootDirCopy()), saved, &e)) {
        PushDiag(2102, kDiagWarning, kDiagSystem,
                 "PERSISTENT 保持区未恢复: " + e + "（程序从声明初值起步）", "boot");
        return;
    }
    std::size_t n = 0;
    for (const auto& kv : saved) {
        if (!interp_.IsPersistent(kv.first) || !interp_.KnownVar(kv.first)) continue;
        const auto vt = varTypes_.find(kv.first);
        const std::string t = vt != varTypes_.end() ? vt->second : std::string();
        if (kv.second.IsStr()) interp_.SetStr(kv.first, kv.second.s, StrAuxForType(t));
        else if (kv.second.IsReal()) interp_.SetReal(kv.first, kv.second.AsReal());
        else interp_.SetVar(kv.first, kv.second.AsInt());
        ++n;
    }
    if (n > 0) Log("PERSISTENT 保持区: 恢复 " + std::to_string(n) + " 个变量现值");
}

void RuntimeEngine::RestorePersistentFromBoot() {
    std::lock_guard<std::mutex> lk(varsMtx_);
    RestorePersistentFromBootLocked();
}

bool RuntimeEngine::SaveBootPersistent(std::string* err) {
    if (!retainPersist_.load(std::memory_order_acquire)) return true;   // 未启用 = 无需写，不算错误（与 RETAIN 同口径）
    const std::string dir = BootDirCopy();
    std::string e;
    if (!BootProject::EnsureDir(dir, &e)) {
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
    if (!BootProject::SaveRetain(BootProject::PersistentPath(dir), snap, &e)) {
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
        // 一致的状态。declInit_ 在装载期拍下（CaptureColdValues），未登记时按 varTypes_ 归类型零值。
        for (std::size_t i = 0; i < interp_.VarSlotCount(); ++i) {
            const std::string nm = interp_.VarSlotName(i);
            if (nm.empty() || !interp_.IsPersistent(nm)) continue;
            const auto vt = varTypes_.find(nm);
            const std::string t = vt != varTypes_.end() ? vt->second : std::string();
            const auto itCold = coldValues_.find(nm);
            const auto it = declInit_.find(nm);
            if (itCold != coldValues_.end() &&
                (itCold->second.IsStr() || itCold->second.IsReal())) {
                // 字符串/REAL 的声明初值不在 VarDecl.init 整数字段里，沿用装载期快照（与 Reset(cold) 同口径）
                const IrValue& v = itCold->second;
                if (v.IsStr()) interp_.SetStr(nm, v.s, StrAuxForType(t));
                else interp_.SetReal(nm, v.AsReal());
            } else if (it != declInit_.end()) {
                const IrValue& v = it->second;
                if (v.IsStr()) interp_.SetStr(nm, v.s, StrAuxForType(t));
                else if (v.IsReal()) interp_.SetReal(nm, v.AsReal());
                else interp_.SetVar(nm, v.AsInt());
            } else {
                std::string up;
                for (char c : t)
                    up += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
                if (up == "REAL" || up == "LREAL")
                    interp_.SetReal(nm, 0.0);
                else if (up.rfind("STRING", 0) == 0 || up.rfind("WSTRING", 0) == 0 ||
                         up.rfind("CHAR", 0) == 0 || up.rfind("WCHAR", 0) == 0)
                    interp_.SetStr(nm, std::string(), StrAuxForType(t));
                else
                    interp_.SetVar(nm, 0);
            }
            ++n;
        }
    }
    // 落盘文件也要删：留着它，下次重启又会把旧值恢复回来，"删除"就白删了。
    std::error_code ec;
    std::filesystem::remove(BootProject::PersistentPath(BootDirCopy()), ec);
    if (ec && err != nullptr) *err = ec.message();
    Log("PERSISTENT: 已删除保持数据（" + std::to_string(n) + " 个变量归声明初值）");
    PushDiag(2103, kDiagInfo, kDiagSystem,
             "PERSISTENT 保持数据已删除（" + std::to_string(n) + " 个变量）", "runtime");
    return n;
}

bool RuntimeEngine::LoadBootProject(std::string* err) {
    const std::string dir = BootDirCopy();
    std::string text, e;
    if (!BootProject::LoadText(BootProject::ProjectPath(dir), text, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    // 装载流程是文件入口（{#include} 按文件所在目录解析），boot 文本也得落一次盘。
    // 落盘位置就放在 boot 目录里：include 的相对路径与工程当初保存时一致。
    if (!BootProject::EnsureDir(dir, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    const std::string staged = BootProject::ProjectPath(dir) + ".staged";
    if (!BootProject::SaveText(staged, text, &e)) {
        if (err != nullptr) *err = e;
        return false;
    }
    SetBootProjectText(text);
    const int rc = LoadAndCompile(staged, BootProject::DefaultDir().empty() ? "" : dir);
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
// 报警历史落盘
// ===========================================================================
namespace {
// 压缩触发预算：按大小限制时就用那个字节数；否则用"保留条数 × 512B"与 512 KB 里
// 较大的一个（512B 是单行 JSONL 的宽估算 —— 宁可让文件比预算大些，也不要每几行就
// 整写一次，Flash 是有写寿命的）。
std::uintmax_t AlarmHistoryBudgetBytes(const ladderapp::AlarmStorageConfig& s,
                                       std::size_t records)
{
    constexpr std::uintmax_t kFloor = 512u * 1024u;
    if (s.limit == ladderapp::AlarmStorageLimit::Size && s.sizeKb > 0)
        return static_cast<std::uintmax_t>(s.sizeKb) * 1024ull;
    const std::uintmax_t byRecords = static_cast<std::uintmax_t>(records) * 512ull;
    return byRecords > kFloor ? byRecords : kFloor;
}
}

void RuntimeEngine::RestoreAlarmHistory()
{
    std::lock_guard<std::mutex> lk(alarmHistMtx_);
    // 每个存储对象一个文件（对侧 DatabaseFileAlarmStorage 同形）。缺省档沿用老文件名，
    // 所以老历史不用迁移；某个文件坏了只影响它自己那一档，别的档照常恢复。
    std::vector<AlarmEvent> all;
    std::size_t badLines = 0;
    std::size_t totalLines = 0;
    bool anyBadFile = false;
    const std::string dir = BootDirCopy();
    for (const std::string& name : alarms_.StorageNames()) {
        AlarmHistoryLoad load;
        std::string e;
        const auto sc = alarms_.StorageConfigOf(name);
        const std::string path = AlarmHistoryPathFor(dir, name, sc.path, sc.subdirectory);
        if (!LoadAlarmHistoryFile(path, load, &e, alarms_.StorageCapacity(name))) {
            // 历史读不出来不是装载失败（与保持区同口径）：程序照常跑，但必须留诊断，
            // 否则"重启后报警历史没了"会变成没人知道的静默行为。
            anyBadFile = true;
            PushDiag(2104, kDiagWarning, kDiagSystem,
                     "报警历史未恢复" +
                         (name.empty() ? std::string() : "（存储「" + name + "」）") +
                         ": " + e,
                     "alarm");
            continue;
        }
        // 文件的归属由文件名给出：记录本身不存 storage（老记录也没有这个字段）。
        for (auto& ev : load.events) ev.storage = name;
        all.insert(all.end(), std::make_move_iterator(load.events.begin()),
                   std::make_move_iterator(load.events.end()));
        badLines += load.badLines;
        totalLines += load.totalLines;
    }
    if (!all.empty()) alarms_.RestoreHistory(std::move(all));
    if (badLines > 0) {
        // 掉电写坏最后一行是预期内的（JSONL 的意义就在这），跳过即可；但要让人
        // 知道少了几条，而不是把"历史缺一段"当成从未发生。
        PushDiag(2105, kDiagWarning, kDiagSystem,
                 "报警历史有 " + std::to_string(badLines) + " 行损坏，已跳过（共 " +
                     std::to_string(totalLines) + " 行）",
                 "alarm");
    }
    if (!anyBadFile && !all.empty()) {
        Log("报警历史: 恢复 " + std::to_string(all.size()) + " 条记录" +
            (badLines > 0 ? "（跳过 " + std::to_string(badLines) + " 行损坏）"
                          : std::string()));
    }
}

void RuntimeEngine::EnqueueAlarmHistoryFlush()
{
    auto pending = alarms_.TakePendingEvents();
    if (pending.empty()) return;
    {
        std::lock_guard<std::mutex> lk(persistMtx_);
        if (persistStop_) {
            // 已进入停机收尾阶段，直接同步写盘避免丢失
        } else {
            PersistJob job;
            job.alarmEvents = std::move(pending);
            persistQueue_.push_back(std::move(job));
            EnsurePersistThreadLocked();
            persistCv_.notify_one();
            return;
        }
    }
    FlushAlarmHistoryEvents(std::move(pending));
}

void RuntimeEngine::FlushAlarmHistory()
{
    FlushAlarmHistoryEvents(alarms_.TakePendingEvents());
}

void RuntimeEngine::FlushAlarmHistoryEvents(std::vector<AlarmEvent> pending)
{
    if (pending.empty()) return;
    std::lock_guard<std::mutex> lk(alarmHistMtx_);
    // 按存储对象分组：一条记录只进它那一档的文件，容量与预算也各算各的。
    std::map<std::string, std::vector<AlarmEvent>> byStorage;
    for (auto& e : pending) {
        const std::string storage = e.storage;
        byStorage[storage].push_back(std::move(e));
    }
    const std::string dir = BootDirCopy();
    for (auto& kv : byStorage) {
        const std::string& storage = kv.first;
        const auto sc = alarms_.StorageConfigOf(storage);
        const std::string path = AlarmHistoryPathFor(dir, storage, sc.path, sc.subdirectory);
        std::string e;
        if (!AppendAlarmHistoryFile(path, kv.second, &e)) {
            // 落盘失败不阻断扫描：报警本身仍然有效、仍能在界面上看到。这里每批只记
            // 一条警告，避免磁盘写保护时每拍刷屏。
            Log("警告: 报警历史落盘失败" +
                    (storage.empty() ? std::string() : "（存储「" + storage + "」）") +
                    ": " + e,
                kLogWarning, kDiagSystem);
            continue;
        }
        std::error_code ec;
        const auto bytes = std::filesystem::file_size(path, ec);
        if (ec) continue;
        const std::size_t cap = alarms_.StorageCapacity(storage);
        if (bytes <= AlarmHistoryBudgetBytes(alarms_.StorageConfigOf(storage), cap)) continue;
        // 压缩保留内存里现有的最近 cap 条（也是查询接口能看到的范围），
        // 不能让"文件里有、查询里没有"变成两份不同的历史。只重写本档。
        const auto snap = alarms_.Snapshot(0);
        std::vector<AlarmEvent> mine;
        mine.reserve(snap.events.size());
        for (const auto& ev : snap.events)
            if (ev.storage == storage) mine.push_back(ev);
        if (!RewriteAlarmHistoryFile(path, mine, &e))
            Log("警告: 报警历史压缩失败: " + e, kLogWarning, kDiagSystem);
    }
}

void RuntimeEngine::ClearAlarmHistory()
{
    std::lock_guard<std::mutex> lk(alarmHistMtx_);
    alarms_.ClearHistory();
    bool failed = false;
    std::string firstError;
    const std::string dir = BootDirCopy();
    for (const std::string& name : alarms_.StorageNames()) {
        std::string e;
        const auto sc = alarms_.StorageConfigOf(name);
        if (!ClearAlarmHistoryFile(AlarmHistoryPathFor(dir, name, sc.path, sc.subdirectory), &e)) {
            if (!failed) {
                failed = true;
                firstError = e;
            }
        }
    }
    if (failed) {
        Log("警告: 清除报警历史失败: " + firstError, kLogWarning, kDiagSystem);
        return;
    }
    Log("报警历史: 已清除");
}

// ===========================================================================
// 诊断缓冲区
// ===========================================================================
// 时间形态取自 RuntimeEngine.cpp 的 WallClockText()（日志条目与诊断条目同一个口径）。

void RuntimeEngine::PushDiag(int code, int severity, int category,
                             const std::string& text, const std::string& source,
                             int line, int col) {
    bool stop = false;
    DiagEntry diagCopy;
    DiagObserver diagObs;
    {
        std::lock_guard<std::mutex> lk(observerMtx_);
        diagObs = diagObserver_;
    }
    bool merged = false;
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
                if (diagObs) diagCopy = *it;
                merged = true;
                break;
            }
        }
        if (!merged) {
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
            if (diagObs) diagCopy = d;
            diags_.push_back(std::move(d));
        }
        // 这里**不**往文本通路镜像（旧注释写的"首次入缓冲时进一次文本日志"没有对应
        // 代码，是背离）：对侧诊断缓冲区与日志是不是同一个视图，要等实机取证 E1 与
        // 决策 D1。在此之前只有各自 Log() 的调用点进 GetLog —— 解释器那条就是靠
        // WarnSink 自己先 Log 再 PushDiag 才两边都看得见。
    }
    if (diagObs) diagObs(diagCopy);
    if (merged) return;
    // 锁外判定停机：SetState 会打日志，日志锁与诊断锁不嵌套
    if (severity >= kDiagError) {
        if (category == kDiagSystem && stopOnConfigError_.load(std::memory_order_acquire)) stop = true;
        else if (stopOnSystemError_.load(std::memory_order_acquire)) stop = true;
    }
    if (stop && State() == RunState::Running) {
        Log("诊断: 触发停机（severity=" + std::to_string(severity) +
                " code=" + std::to_string(code) + "）",
            kLogError, category, "runtime");
        SetState(RunState::Stopped);
    }
}

std::vector<DiagEntry> RuntimeEngine::Diagnostics(std::size_t maxN, unsigned severityMask,
                                                  int category, bool unackedOnly) const {
    std::lock_guard<std::mutex> lk(diagMtx_);
    // maxN==0 沿用本服务既有约定："不限"（GetLog 那边的 0 是"就要 0 条"，
    // 两个服务各自的历史不同，这里不顺手统一，免得改到没人要求的语义）
    if (maxN == 0) maxN = diags_.size();
    std::vector<DiagEntry> pass;
    pass.reserve(diags_.size());
    for (const auto& d : diags_) {
        if (d.severity < 0 || d.severity >= 32 ||
            (severityMask & (1u << d.severity)) == 0u)
            continue;
        if (category >= 0 && d.category != category) continue;
        if (unackedOnly && d.acknowledged) continue;
        pass.push_back(d);
    }
    if (maxN >= pass.size()) return pass;
    return std::vector<DiagEntry>(pass.end() - static_cast<std::ptrdiff_t>(maxN),
                                  pass.end());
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
    stopOnSystemError_.store(stopOnSystem, std::memory_order_release);
    stopOnConfigError_.store(stopOnConfig, std::memory_order_release);
}

// ===========================================================================
// 复位与单周期
// ===========================================================================
bool RuntimeEngine::Reset(bool cold) {
    std::lock_guard<std::mutex> scanLk(scanExecMtx_);
    std::lock_guard<std::mutex> lk(varsMtx_);
    if (!loaded_.load(std::memory_order_acquire)) {
        PushDiag(2201, kDiagWarning, kDiagSystem, "复位被忽略：尚未装载工程", "runtime");
        return false;
    }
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
                v = it->second;
        }
        const auto vt = varTypes_.find(kv.first);
        const std::string t = vt != varTypes_.end() ? vt->second : std::string();
        if (v.IsStr()) interp_.SetStr(kv.first, v.s, StrAuxForType(t));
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
    {
        std::lock_guard<std::mutex> dlk(diagMtx_);
        for (auto& d : diags_) d.acknowledged = false;
    }
    Log("复位: " + std::string(cold ? "冷复位" : "热复位") + " —— " +
        std::to_string(n) + " 个变量回到声明初值" +
        (cold ? "（含 RETAIN）" : "（RETAIN 保留现值）"));
    return true;
}

bool RuntimeEngine::ResetOrigin(std::string* err) {
    // 1. 先停机，确保扫描循环不再推进
    SetState(RunState::Stopped);
    std::size_t varResetCount = 0;
    {
        std::lock_guard<std::mutex> scanLk(scanExecMtx_);
        std::lock_guard<std::mutex> lk(varsMtx_);
        // 撤除全部强制与断点
        const auto forces = interp_.Forces();
        for (const auto& fk : forces) interp_.ReleaseForce(fk.first);
        interp_.ClearBreakpoints();
        debugBps_.clear();
        debugPaused_.store(false, std::memory_order_relaxed);
        // 全部变量（含 RETAIN 与 PERSISTENT）回到声明初值
        for (const auto& kv : coldValues_) {
            IrValue v = kv.second;
            const auto it = declInit_.find(kv.first);
            if (it != declInit_.end() && !kv.second.IsStr() && !kv.second.IsReal())
                v = it->second;
            const auto vt = varTypes_.find(kv.first);
            const std::string t = vt != varTypes_.end() ? vt->second : std::string();
            if (v.IsStr()) interp_.SetStr(kv.first, v.s, StrAuxForType(t));
            else if (v.IsReal()) interp_.SetReal(kv.first, v.AsReal());
            else interp_.SetVar(kv.first, v.AsInt());
            ++varResetCount;
        }
        // 清除 ST 初值守卫，确保下次运行时块内初值重新生效
        for (std::size_t i = 0; i < interp_.VarSlotCount(); ++i) {
            const std::string nm = interp_.VarSlotName(i);
            if (nm.rfind("$st_init_", 0) == 0) interp_.SetVar(nm, 0);
        }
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
        alarms_.ClearStates();
        alarms_.ClearHistory();
        bootProjectText_.clear();
    }
    // 2. 删除磁盘上的启动工程、RETAIN/PERSISTENT 保持文件与报警历史文件
    const std::string dir = BootDirCopy();
    std::vector<std::string> removeErrs;
    auto tryRemove = [&removeErrs](const std::string& path) {
        if (path.empty()) return;
        std::error_code ec;
        if (std::filesystem::exists(path, ec)) {
            std::filesystem::remove(path, ec);
            if (ec) removeErrs.push_back(path + ": " + ec.message());
        }
    };
    if (!dir.empty()) {
        tryRemove(BootProject::ProjectPath(dir));
        tryRemove(BootProject::RetainPath(dir));
        tryRemove(BootProject::PersistentPath(dir));
        std::error_code ec;
        if (std::filesystem::exists(dir, ec)) {
            for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
                if (!entry.is_regular_file()) continue;
                const std::string fname = entry.path().filename().string();
                if (fname.rfind("alarm_history", 0) == 0 &&
                    fname.size() >= 6 && fname.substr(fname.size() - 6) == ".jsonl") {
                    tryRemove(entry.path().string());
                }
            }
        }
    }
    {
        std::lock_guard<std::mutex> dlk(diagMtx_);
        diags_.clear();
    }
    if (!removeErrs.empty()) {
        std::string joined;
        for (const auto& s : removeErrs) {
            if (!joined.empty()) joined += "; ";
            joined += s;
        }
        if (err != nullptr) *err = joined;
        Log("出厂复位 (Reset Origin) 部分文件删除失败: " + joined, kLogWarning, kDiagSystem);
        return false;
    }
    if (err != nullptr) err->clear();
    Log("出厂复位 (Reset Origin): 已停机、清空启动工程/RETAIN/PERSISTENT/报警历史并复位 " +
        std::to_string(varResetCount) + " 个变量");
    return true;
}

bool RuntimeEngine::SingleCycle() {
    RunState s = RunState::Stopped;
    {
        // 一整个扫描周期：周期头采输入 -> 执行 -> 周期尾推输出。只跑半截（比如只
        // RunUntilPause 不 FlushOutputs）会得到"看着动了、输出没出去"的假象。
        // 按固定锁序 scanExecMtx_ -> varsMtx_ 加锁并在锁内校验非运行态；锁外再写盘。
        std::lock_guard<std::mutex> scanLk(scanExecMtx_);
        std::lock_guard<std::mutex> lk(varsMtx_);
        if (!loaded_.load(std::memory_order_acquire)) {
            PushDiag(2202, kDiagWarning, kDiagSystem, "单周期被忽略：尚未装载工程", "runtime");
            return false;
        }
        s = State();
        if (s == RunState::Running) {
            // 运行中"再跑一拍"没有定义：扫描线程已经在跑了，第二次进入会与它抢锁。
            PushDiag(2203, kDiagWarning, kDiagSystem,
                     "单周期被忽略：当前是运行态（先停止或暂停）", "runtime");
            return false;
        }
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
        if (interp_.Paused()) {
            // 命中断点：这一拍只算到一半。半截计算的输出推到现场就是误动作，Trace /
            // 报警按半截变量采样也没有意义 —— 与 DoScanCycle 的闸门同一条口径。
            Log("单周期: 命中断点，停在段 " + std::to_string(interp_.CurrentSeg()) +
                " 的第 " + std::to_string(interp_.CurrentPc()) + " 条指令（本拍未推输出）");
        } else {
            interp_.FlushOutputs();
            const long long traceNowUs =
                static_cast<long long>(std::chrono::duration_cast<std::chrono::microseconds>(
                                           std::chrono::steady_clock::now() - born_)
                                           .count());
            // 单周期也算一个基周期：点动时同样要能看见时序。放在这里（锁内、执行完）
            // 与 DoScanCycle 同一口径 —— 否则"停着调程序"这条最常用的路径上 Trace 恒空。
            SampleTraceLocked(traceNowUs);
            // 绑定任务的通道同样要能点动时看见：一次单周期跑完了全部任务段，所以每个
            // 任务都算激活了一次（与上面"全部任务都到期"的跑法同一条口径）。
            if (!traces_.empty()) {
                for (std::size_t i = 0; i < schedTasks_.size(); ++i) {
                    ++schedTasks_[i].taskCycle;
                    SampleTracesForTaskLocked(static_cast<int>(i), schedTasks_[i].taskCycle,
                                              traceNowUs);
                }
            }
            // Alarms share the same position: a single-cycle jog is one complete scan,
            // so alarm conditions must be evaluated for it too. Skipping it would make
            // "stop and jog" show stale alarms while the program actually moved.
            alarms_.Evaluate(
                static_cast<long long>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - born_)
                        .count()),
                [this](const std::string& n, double* out) {
                    return ReadTraceVarLocked(n, out);
                },
                [] { return WallClockText(); },
                [this](const std::string& expr, bool& suppressed) {
                    return EvalAlarmSuppression(expr, suppressed);
                });
        }
    }
    std::string e;
    (void)SaveBootRetain(&e);   // 锁外：单周期也算一次进度，保持区跟着走
    // 点动同样可能触发/清除报警：与扫描周期尾同一口径，事件要落盘（锁外）。
    FlushAlarmHistory();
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
    if (nativeReady_.load(std::memory_order_acquire)) {
        PushDiag(2212, kDiagWarning, kDiagSystem,
                 "单步被忽略：当前是原生代码后端（不经过解释器）", "runtime");
        return false;
    }
    int seg = -1;
    int pc = -1;
    {
        std::lock_guard<std::mutex> scanLk(scanExecMtx_);
        std::lock_guard<std::mutex> lk(varsMtx_);
        if (!loaded_.load(std::memory_order_acquire)) {
            PushDiag(2213, kDiagWarning, kDiagSystem, "单步被忽略：尚未装载工程", "runtime");
            return false;
        }
        if (State() == RunState::Running) {
            PushDiag(2216, kDiagWarning, kDiagSystem,
                     "单步被忽略：当前是运行态（先停止或暂停）", "runtime");
            return false;
        }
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
        (void)interp_.TakeActions();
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
        // 断点**保留**（CODESYS 的 Continue 就是"跑到下一个断点"）。下一拍由
        // 扫描线程 CycleStart 开新周期 —— 断点属于程序，新一拍从段头重跑，同一条
        // 断点还会再停；要越过它用单步（DebugStep 不重开周期，豁免生效）。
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
