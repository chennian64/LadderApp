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

const std::map<std::string, std::string>& RuntimeEngine::ExportVarTypes() const
{
    // 懒算：绝大多数工程没配符号表（exclude 为空），这里就是 varTypes_ 的一份拷贝，
    // 但调用点只有 OPC UA 建地址空间那一处（起服务时一次），代价可忽略。
    // 锁内算：OnlineChange 会在锁内换掉 project_ 与 varTypes_，两表要对齐取。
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
    const std::string includeDir = DirOf(projectPath_);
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
    const auto newCfg = ConfigSections(staging.Project());
    const auto curCfg = ConfigSections(Project());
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

    // 新变量按新工程的初值落地（同名变量保留现值：不进这个循环）。
    // RETAIN 只是在装载期"不覆盖已有值"，这里本来就是只在缺槽时才建，同一效果。
    struct NewVar {
        std::string name;
        IrValue value;
    };
    std::vector<NewVar> newVars;
    for (size_t i = 0; i < staging.interp_.VarSlotCount(); ++i) {
        const std::string& n = staging.interp_.VarSlotName(i);
        if (n.empty() || interp_.KnownVar(n)) continue;
        newVars.push_back({n, staging.interp_.VarSlotValue(i)});
    }

    std::vector<std::string> retains;
    for (size_t i = 0; i < staging.interp_.VarSlotCount(); ++i) {
        const std::string& n = staging.interp_.VarSlotName(i);
        if (!n.empty() && staging.interp_.IsRetain(n)) retains.push_back(n);
    }

    // 组态段按拒绝规则已判定一致，代码段（pous/全局/TYPE/库台账）随新工程换掉：
    // 扫描路径不读这些段（它只读 ethercat/io/memory/tasks），服务线程改走
    // ProjectSnapshot()/VarTypesSnapshot() 拿锁内拷贝，所以这里可以安全赋值。
    ProjectDoc newDoc = staging.Project();
    newDoc.ethercat = project_.ethercat;  // 组态段保留当前对象（读路径不换对象）
    newDoc.io = project_.io;
    newDoc.network = project_.network;
    newDoc.memory = project_.memory;
    newDoc.tasks = project_.tasks;
    newDoc.configText = project_.configText;

    {
        std::lock_guard<std::mutex> lk(varsMtx_);
        Log("在线修改: 换入 " + std::to_string(segments.size()) + " 个执行段、" +
            std::to_string(newVars.size()) + " 个新变量（同名变量保留现值，强制表保留）");
        interp_.SetSegments(std::move(segments));
        for (const auto& v : newVars) {
            if (v.value.IsStr()) interp_.SetStr(v.name, v.value.AsStr(), 0);
            else if (v.value.IsReal()) interp_.SetReal(v.name, v.value.AsReal());
            else interp_.SetVar(v.name, v.value.AsInt());
        }
        interp_.SetRetainVars(retains);
        // 调度表整表替换（BuildSchedule 的产物：同样的任务段分配）。运行期字段
        // （nextDueUs/lastWarnUs/inError/stopped）不该继承 —— 换入即按新程序重来，
        // watchdog/ERROR 判定从下一拍开始重新累计。
        const std::vector<ScheduledTask> staged = staging.Schedule();
        schedTasks_ = staged;
        taskScheduled_ = !staged.empty();
        for (auto& t : schedTasks_) {
            t.nextDueUs = 0;
            t.lastWarnUs = 0;
            t.inError = false;
            t.stopped = false;
        }
        // 任务下标可能变了（换序/增删）：Trace 的"名字 -> 下标"必须重算，否则绑定会
        // 悄悄指向别的任务，采出来的频率对不上还不报错。
        ResolveTraceTasks();
        varTypes_ = staging.VarTypes();
        project_ = std::move(newDoc);
        // Alarm definitions travel with the project: an online change may add,
        // rename or retune alarms. Reconfiguring resets their runtime state (the
        // old names no longer exist), which is the same contract as a full load.
        alarms_.Configure(project_.alarms);
        exportTypesDirty_ = true;  // 两表都换了，导出集跟着作废
        // 段集合换了，原生产物（IR -> C -> 机器码）作废：先退回解释器。
        // 原生默认关闭（LADDERAPP_IRNATIVE=1 才启用），这里不重新编译，避免把
        // C 编译器的秒级耗时带进临界区。
        nativeReady_ = false;
        native_.Unload();
        if (switchMs != nullptr)
            *switchMs = std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - tCompiled)
                            .count();
    }
    Log("在线修改: 换入完成（编译在锁外完成，程序未停机）");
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