// 在线修改（CODESYS Online Change）：整包工程文本下发后"编译在锁外、换入在锁内"。
//
// 为什么借用临时引擎：装载流程（LoadAndCompile）是一千多行的单向流程，中途会写
// project_/varTypes_/interp_/net_ —— 在**运行中**的引擎上重跑这些写入会与扫描线程
// 竞争（ExecuteActions/PumpMotion 在锁外读 project_.ethercat）。所以这里用一台临时
// 引擎（不接 IO/EtherCAT/网络驱动、不起扫描线程）把同一份装载流程完整跑一遍拿产物，
// 再把产物在 varsMtx_ 内换进运行中的引擎：扫描线程最多被冻结一个基周期，程序不重启。
//
// 与"完整下载"的分界（docs §7.6）：组态段（io/memory/network/ethercat/任务表/
// CONFIGURATION）必须与当前装载逐字节一致才允许在线换 —— 它们是装载期定容、起驱动、
// 绑通道的，运行中换只能走停机重装。不一致就整体拒绝，旧程序原样继续跑。
#include "RuntimeEngine.h"

#include <nlohmann/json.hpp>

#include <cstdio>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <set>
#include <string>
#include <vector>

#include "ladderapp/common/ProjectDoc.hpp"

namespace {

// 组态段的 JSON 键（ProjectDoc::ToJson 的字段名）。这些段不一致 => 只能完整下载。
const char* kConfigKeys[] = {"ethercat", "io", "network", "memory", "tasks", "config"};

// 从工程 JSON 里抽出组态段（缺键 = 空对象，两侧同口径）
nlohmann::json ConfigSections(const ladderapp::ProjectDoc& doc)
{
    nlohmann::json full = doc.ToJson();
    nlohmann::json cfg = nlohmann::json::object();
    for (const char* k : kConfigKeys)
        cfg[k] = full.contains(k) ? full.at(k) : nlohmann::json::object();
    return cfg;
}

std::string DirOf(const std::string& path)
{
    const size_t sep = path.find_last_of("/\\");
    return sep == std::string::npos ? std::string() : path.substr(0, sep);
}

}  // namespace

namespace ladderapp {
namespace rt {

ProjectDoc RuntimeEngine::ProjectSnapshot() const
{
    std::lock_guard<std::mutex> lk(varsMtx_);
    return project_;
}

std::map<std::string, std::string> RuntimeEngine::VarTypesSnapshot() const
{
    std::lock_guard<std::mutex> lk(varsMtx_);
    return varTypes_;
}

std::vector<ScheduledTask> RuntimeEngine::ScheduleSnapshot() const
{
    std::lock_guard<std::mutex> lk(varsMtx_);
    return schedTasks_;
}

std::string RuntimeEngine::ProjectPathSnapshot() const
{
    std::lock_guard<std::mutex> lk(varsMtx_);
    return projectPath_;
}

std::map<std::string, std::string> RuntimeEngine::ExportVarTypes() const
{
    // 懒算：绝大多数工程没配符号表（exclude 为空），这里就是 varTypes_ 的一份拷贝，
    // 但调用点只有 OPC UA 建地址空间那一处（起服务时一次），代价可忽略。
    // 锁内算并按值返回，消除释放 varsMtx_ 后悬垂引用与并发重建竞态。
    std::lock_guard<std::mutex> lk(varsMtx_);
    if (!exportTypesDirty_) return exportTypes_;
    exportTypes_.clear();
    for (const auto& [name, type] : varTypes_) {
        if (IsVarExported(project_, name)) exportTypes_.emplace(name, type);
    }
    exportTypesDirty_ = false;
    return exportTypes_;
}

int RuntimeEngine::OnlineChange(const std::string& projectText,
                                std::vector<std::string>* diags,
                                double* compileMs,
                                double* switchMs) {
    const auto t0 = std::chrono::steady_clock::now();
    auto fill = [&]() {
        if (compileMs != nullptr)
            *compileMs = std::chrono::duration<double, std::milli>(
                              std::chrono::steady_clock::now() - t0)
                              .count();
    };
    auto note = [&diags](std::string d) {
        if (diags != nullptr) diags->push_back(std::move(d));
    };
    if (!loaded_) {
        note("工程未装载，没有可换入的对象（先完整下载一次）");
        fill();
        return 4;
    }

    // ---- 阶段一：编译（锁外；程序照常运行）----
    // 文本先落一个临时文件：LoadAndCompile 走的是文件入口（含 {#include} 的解析
    // 基准）；includeDir 显式给成"当前装载工程所在目录"，上行文本没有真实落盘位置，
    // 按临时目录解析会让所有 include 找不到文件。
    static std::atomic<std::uint64_t> s_ocTmpSeq{0};
    const std::filesystem::path tmpDir = std::filesystem::temp_directory_path();
    const std::filesystem::path tmpPath =
        tmpDir / ("ladderapp_online_change_" + std::to_string(::GetCurrentProcessId()) + "_" +
                  std::to_string(++s_ocTmpSeq) + ".ldproj");
    {
        std::ofstream f(tmpPath, std::ios::binary | std::ios::trunc);
        if (!f) {
            note("无法写临时工程文件: " + tmpPath.string());
            fill();
            return 1;
        }
        f << projectText;
        if (!f) {
            note("写临时工程文件失败: " + tmpPath.string());
            std::error_code ec;
            std::filesystem::remove(tmpPath, ec);
            fill();
            return 1;
        }
    }

    RuntimeEngine staging;  // 只编译：不接 IO/EtherCAT/网络驱动，不起扫描线程
    const std::string includeDir = DirOf(ProjectPathSnapshot());
    const int rc = staging.LoadAndCompile(tmpPath.string(), includeDir, /*skipNetwork*/ true);
    std::error_code ec;
    std::filesystem::remove(tmpPath, ec);
    if (rc != 0) {
        // 码域警示：LoadAndCompile 的失败码是 1 解析 / 2 编译 / 3 ST_CALL 链接 /
        // 4 跨 POU 重名 / 5 CONFIGURATION 无效；本函数对外的码域只有 1 解析 /
        // 2 编译（见 RuntimeEngine.h 注释）。3/4/5 同属"编译期检查没过"家族，
        // 统一折进 2，具体原因靠 diags 逐条带回 —— 不能原样透出，否则会与本函数
        // 自己的 3（组态不一致）撞号，上位机按码分派处理就会走错分支。
        note(rc == 1 ? "工程文本解析失败（stderr 有逐条原因）"
             : rc == 2 ? "编译失败（stderr 有逐条 POU:行:列）"
                       : "装载期检查未通过（ST_CALL 链接/跨 POU 重名/"
                         "CONFIGURATION，stderr 有逐条原因）");
        note("在线修改未换入，正在运行的程序原样继续");
        fill();
        return rc == 1 ? 1 : 2;
    }
    fill();  // 阶段一结束 = 编译完成
    const auto tCompiled = std::chrono::steady_clock::now();

    // 组态一致性：逐段比较 JSON。不一致 => 只能完整下载（停机重装）。
    // 使用 ProjectSnapshot() 避免在锁外直接读运行中的 project_。
    const auto newCfg = ConfigSections(staging.Project());
    const auto curCfg = ConfigSections(ProjectSnapshot());
    if (newCfg != curCfg) {
        std::string changed;
        for (const char* k : kConfigKeys)
            if (newCfg.at(k) != curCfg.at(k)) {
                if (!changed.empty()) changed += ", ";
                changed += k;
            }
        note("组态段与当前装载不一致: " + changed +
             "（io/memory/network/ethercat/任务表/CONFIGURATION 只能停机重装，"
             "请用完整下载）");
        return 3;
    }
    // ---- 阶段二：换入（varsMtx_ 内；扫描线程最多冻结一个基周期）----
    std::vector<std::vector<IrOp>> segments;
    segments.reserve(staging.interp_.SegmentCount());
    for (int i = 0; i < static_cast<int>(staging.interp_.SegmentCount()); ++i)
        segments.push_back(staging.interp_.SegmentOps(i));

    // 先在锁外从临时 staging 引擎收集全部候选槽、RETAIN 名单与 PERSISTENT 名单，
    // 真正对比运行中 interp_.KnownVar(n) 必须移入 varsMtx_ 临界区内执行，避免数据竞争。
    struct StagedVar {
        std::string name;
        IrValue value;
    };
    std::vector<StagedVar> stagedVars;
    stagedVars.reserve(staging.interp_.VarSlotCount());
    std::vector<std::string> retains;
    std::vector<std::string> persistents;
    for (size_t i = 0; i < staging.interp_.VarSlotCount(); ++i) {
        const std::string& n = staging.interp_.VarSlotName(i);
        if (n.empty()) continue;
        stagedVars.push_back({n, staging.interp_.VarSlotValue(i)});
        if (staging.interp_.IsRetain(n)) retains.push_back(n);
        if (staging.interp_.IsPersistent(n)) persistents.push_back(n);
    }

    ProjectDoc newDoc = staging.Project();
    const std::vector<ScheduledTask> stagedSched = staging.Schedule();
    const auto stagedVarTypes = staging.VarTypes();
    const auto stagedTypes = staging.Types();
    const auto stagedColdValues = staging.ColdStartValues();

    const bool wasDebugPaused = debugPaused_.load(std::memory_order_relaxed);
    std::size_t addedVars = 0;
    {
        // 与扫描线程的整拍执行互斥：只拿 varsMtx_ 挡不住 DoScanCycle 在临界区外
        // 的那几段（ExecuteActions / PumpMotion / PersistRetainIfDue 直接读 project_），
        // 换入瞬间的 std::string/vector 重写就会与它们撞上。锁序与 LoadAndCompile /
        // ScanLoop 一致（先 scanExecMtx_ 再 varsMtx_），不会形成环。
        std::lock_guard<std::mutex> scanLk(scanExecMtx_);
        std::lock_guard<std::mutex> lk(varsMtx_);
        // 组态段在锁内保留当前运行对象，避免无锁读 project_
        newDoc.ethercat = project_.ethercat;
        newDoc.io = project_.io;
        newDoc.network = project_.network;
        newDoc.memory = project_.memory;
        newDoc.tasks = project_.tasks;
        newDoc.configText = project_.configText;

        interp_.SetSegments(std::move(segments));
        // 段集合换了：断点按 (段, pc) 下标存，段序或指令位置一变就落到别的指令上。
        // 与 DebugDisable 同口径整批清掉；暂停位置同样作废（否则 Continue 会从一段
        // 已经不存在的 pc 续跑）。
        interp_.ClearBreakpoints();
        debugBps_.clear();
        debugPaused_.store(false, std::memory_order_relaxed);
        for (const auto& v : stagedVars) {
            const auto newTypeIt = stagedVarTypes.find(v.name);
            const std::string newType =
                newTypeIt != stagedVarTypes.end() ? newTypeIt->second : std::string();
            const long long strAux = StrAuxForType(newType);
            if (!interp_.KnownVar(v.name)) {
                if (v.value.IsStr()) interp_.SetStr(v.name, v.value.AsStr(), strAux);
                else if (v.value.IsReal()) interp_.SetReal(v.name, v.value.AsReal());
                else interp_.SetVar(v.name, v.value.AsInt());
                ++addedVars;
            } else {
                const auto oldTypeIt = varTypes_.find(v.name);
                if (oldTypeIt != varTypes_.end() && newTypeIt != stagedVarTypes.end() &&
                    oldTypeIt->second != newTypeIt->second) {
                    interp_.ReleaseForce(v.name);
                    if (v.value.IsStr()) interp_.SetStr(v.name, v.value.AsStr(), strAux);
                    else if (v.value.IsReal()) interp_.SetReal(v.name, v.value.AsReal());
                    else interp_.SetVar(v.name, v.value.AsInt());
                    note("变量 '" + v.name + "' 类型由 " + oldTypeIt->second + " 变更为 " +
                         newTypeIt->second + "，已按新类型重置槽位并撤除旧强制");
                }
            }
        }
        // 清理已不存在于新 varTypes_ 的强制项（保留裸直接地址）
        for (const auto& fk : interp_.Forces()) {
            if (stagedVarTypes.find(fk.first) == stagedVarTypes.end() &&
                !interp_.IsDirectName(fk.first)) {
                interp_.ReleaseForce(fk.first);
            }
        }
        interp_.SetRetainVars(retains);
        interp_.SetPersistentVars(persistents);
        // 调度表整表替换（BuildSchedule 的产物：同样的任务段分配）。运行期字段
        // （nextDueUs/lastWarnUs/inError/stopped）不该继承 —— 换入即按新程序重来，
        // watchdog/ERROR 判定从下一拍开始重新累计。
        schedTasks_ = stagedSched;
        // 判据是"工程里有没有任务表"，不是"排出来几条"：任务表存在却一条都没排成
        // 时为空表示"什么都不执行"（与 BuildSchedule 同口径），而不是回退成整段全跑。
        taskScheduled_ = !newDoc.tasks.empty();
        for (auto& t : schedTasks_) {
            t.nextDueUs = 0;
            t.lastWarnUs = 0;
            t.inError = false;
            t.stopped = false;
        }
        errBits_.store(0, std::memory_order_relaxed);
        stopBits_.store(0, std::memory_order_relaxed);
        reqStop_.store(0, std::memory_order_relaxed);
        reqStart_.store(0, std::memory_order_relaxed);
        reqReset_.store(0, std::memory_order_relaxed);
        // 任务下标可能变了（换序/增删）：Trace 的"名字 -> 下标"必须重算，否则绑定会
        // 悄悄指向别的任务，采出来的频率对不上还不报错。
        ResolveTraceTasks();
        varTypes_ = stagedVarTypes;
        types_ = stagedTypes;
        project_ = std::move(newDoc);
        bootProjectText_ = projectText;
        coldValues_ = stagedColdValues;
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
        // Alarm definitions travel with the project: an online change may add,
        // rename or retune alarms. Reconfiguring resets their runtime state (the
        // old names no longer exist), which is the same contract as a full load.
        alarms_.Configure(project_.alarms);
        exportTypesDirty_ = true;  // 两表都换了，导出集跟着作废
        loadGen_.fetch_add(1, std::memory_order_release);  // 通知协议层（Modbus/OPC UA）刷新映射
        // 段集合换了，原生产物（IR -> C -> 机器码）作废：先退回解释器。
        // 原生默认关闭（LADDERAPP_IRNATIVE=1 才启用），这里不重新编译，避免把
        // C 编译器的秒级耗时带进临界区。
        nativeReady_.store(false, std::memory_order_release);
        native_.Unload();
        if (switchMs != nullptr)
            *switchMs = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - tCompiled)
                            .count();
    }
    Log("在线修改: 换入 " + std::to_string(interp_.SegmentCount()) + " 个执行段、" +
        std::to_string(addedVars) + " 个新变量（同名变量保留现值，强制表保留，程序未停机）");
    if (wasDebugPaused) {
        // 断点已经全清，再停在"调试暂停"里就没人来叫醒它了（扫描线程在 Paused 态
        // 根本不进周期）。继续跑，与本函数"停机重装才需要停机"的承诺一致。
        SetState(RunState::Running);
        Log("在线修改: 断点已清、调试暂停解除，程序继续运行");
    }
    return 0;
}

std::string RuntimeEngine::DumpProgramFile(std::string& err)
{
    std::lock_guard<std::mutex> lk(varsMtx_);
    if (!loaded_) {
        err = "工程未装载，没有可上载的程序";
        return {};
    }
    // CONFIGURATION 会把任务表改写成实例表，而 IR 文件复述不了实例（装载期
    // "实例化只支持 ST PROGRAM"）。这种工程只能按源代码整包取回。
    if (!project_.configText.empty()) {
        err = "本工程用了 CONFIGURATION 实例化，无法导出可运行程序文件（请导出源代码）";
        return {};
    }
    // 段与程序一一对应（每个来源一段，见 LoadAndCompile 的段构造环）。对不上就别猜：
    // 猜错一步就是把执行顺序悄悄换掉。
    const std::vector<std::string> order = project_.ProgramOrder();
    if (static_cast<int>(order.size()) != interp_.SegmentCount()) {
        err = "执行段数与程序顺序不一致（段 " + std::to_string(interp_.SegmentCount()) +
              " / 程序 " + std::to_string(order.size()) + "），拒绝上载";
        return {};
    }

    // 组态段原样带上：IO 映像 / EtherCAT / 网络 / 记忆区 / 任务表是装载期定容、
    // 起驱动、绑通道的依据，程序文件只少源码，不少组态。
    ProjectDoc app;
    app.format = 3;
    app.io = project_.io;
    app.memory = project_.memory;
    app.network = project_.network;
    app.ethercat = project_.ethercat;
    app.tasks = project_.tasks;
    app.configText.clear();

    // 变量表：类型 + RETAIN 从运行期表导出。IO 位 / 轴引用 / 轴状态 / 轴组的名字
    // **不能**写进全局表 —— 装载期的跨源重名检查会把"同一格两个声明者"判成加载
    // 失败（它们在组态段里，本来就会按配置重新建一遍）。
    std::set<std::string> fromConfig;
    for (const auto& b : project_.ethercat.ioBits) fromConfig.insert(b.name);
    for (const auto& a : project_.ethercat.axes) {
        fromConfig.insert(a.name);
        for (const auto& n : AxisStatusVars(a.name)) fromConfig.insert(n);
    }
    for (const auto& g : project_.ethercat.groups) fromConfig.insert(g.name);
    for (const auto& kv : varTypes_) {
        if (kv.first.empty() || fromConfig.count(kv.first) != 0) continue;
        VarDecl v;
        v.name = kv.first;
        v.type = kv.second;
        v.cls = "VAR";
        v.init = 0;                 // 程序文件的变量一律从零起步（RETAIN 见下）
        v.retain = interp_.IsRetain(kv.first);
        app.globals.push_back(std::move(v));
    }

    for (int i = 0; i < interp_.SegmentCount(); ++i) {
        PouDoc p;
        const std::string& n = order[static_cast<std::size_t>(i)];
        p.name = n.empty() ? "SEG" + std::to_string(i) : n;
        p.kind = PouKind::Program;
        p.language = PouLanguage::Ld;   // 装载期直接取 ir.ops，不碰编译器
        p.ir.version = 1;
        p.ir.cycleUs = EffectiveCycleUs();
        p.ir.ops = interp_.SegmentOps(i);
        app.pous.push_back(std::move(p));
    }

    std::string e;
    const std::string text = app.SaveToString(&e);
    if (!e.empty() && text.empty()) {
        err = "序列化可运行程序失败: " + e;
        return {};
    }
    err.clear();
    return text;
}

}  // namespace rt
}  // namespace ladderapp