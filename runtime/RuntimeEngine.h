#pragma once
// runtime 模块：运行时引擎（纯 C++17，无 Qt）。
// 组合 ProjectDoc（工程加载）+ StEngine（ST 编译）+ IrInterpreter（周期解释）
// + EtherCatBridge（EtherCAT 生命周期与 IO），并承载扫描线程与状态机。
// 下面两个宏必须先于任何平台头（EtherCatBridge.h -> ethercatlib -> windows.h，
// NetSock.h -> winsock2.h）：windows.h 的 min/max 宏会把本文件里大量
// std::min/std::max 变成 "std::((" 而编译失败；winsock.h v1 与 v2 混引会报
// struct 重定义。任何新平台头都加在本头之前，别绕过这里。
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "ladderapp/common/ExprEval.hpp"
#include "ladderapp/common/IoBoard.hpp"
#include "ladderapp/iec/IlEngine.hpp"  // IlContext（SFC 的 IL 动作体与 IL POU 共用声明表）
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/motion/AxisSupervisor.hpp"
#include "ladderapp/st/StEngine.hpp"   // StTypeTable（OPC UA 结构化符号展开用）

#include "EtherCatBridge.h"
#include "ladderapp/irnative/IrNativeRuntime.h"
#include "ladderapp/irvm/IrInterpreter.h"
#include "NetworkDriver.h"
#include "TraceBuffer.h"
#include "AlarmEngine.h"

namespace ladderapp {
namespace rt {

enum class RunState { Stopped, Running, Paused };
const char* StateName(RunState s);

// 在线调试状态（远程断点/单步）。断点位置口径见 DeviceProtocol.hpp 的
// SetBreakpoints： (seg,pc) 0 基，不传源码行号。
struct DebugStatus {
    bool     paused{false};    // 正停在断点/单步停点
    int      seg{-1};          // 暂停所在段（非调试态为 -1）
    int      pc{-1};           // 暂停所在段内 Op 下标
    int      breakCount{0};    // 当前断点数
    // 原生代码后端不经过解释器，断点无处可挂。上位机据此禁用调试 UI，而不是
    // 让用户设了断点却发现永远不停。
    bool     native{false};
    RunState state{RunState::Stopped};
};
// SetState 的文本口径（上位机 SetState 服务与控制台共用同一份）：
// 加进来的 "reset" / "single" 对应 IEC 61131-3 的复位与单周期，它们是**一次性动作**
// 而不是可停留的状态 —— 执行完仍回到原来的状态，所以不进 RunState 枚举。
bool ParseRunState(const std::string& text, RunState* out);
bool IsActionState(const std::string& text);  // "reset" / "single"

// ---- 诊断条目（IEC 61131-5 / CODESYS 口径的诊断缓冲区）----
// 以前只有 500 条纯文本环形日志，上位机拿到的是"一行人话"，没法按码分派、
// 没法按级别过滤、没法确认清除。结构化之后 GetDiag 服务才能把它当诊断缓冲区用。
struct DiagEntry {
    std::uint64_t seq = 0;       // 单调递增序号（确认/清空的定位键）
    long long uptimeMs = 0;      // 相对启动时刻
    std::string wallClock;       // 本地墙钟 "YYYY-MM-DD HH:MM:SS.mmm"
    int code = 0;                // 诊断码（同因同码，便于上位机分类）
    int severity = 0;            // DiagSeverity
    int category = 0;            // DiagCategory
    std::string text;
    std::string source;          // POU / 任务名 / 模块名（可空）
    int line = 0;                // 0 = 无定位
    int col = 0;
    int count = 1;               // 重复次数（同码同源合并，只推进 count 与 lastMs）
    bool acknowledged = false;
};

enum DiagSeverity { kDiagInfo = 0, kDiagWarning = 1, kDiagError = 2, kDiagFatal = 3 };
// 等级位掩码：bit i = 1 表示"这一档要"。用掩码而不是"≥ 某档"的阈值，是因为
// 上位机要能屏蔽单独一档而保留它上下两档（只看错误+信息、把警告关掉）——
// 阈值表达不了这种不连续的组合。日志通路（GetLog）与诊断缓冲区（GetDiag）共用。
inline constexpr unsigned kDiagAllLevels = (1u << 4) - 1u;
enum DiagCategory {
    kDiagSystem = 0,   // 装载/调度/内存/看门狗
    kDiagApp = 1,      // 应用运行期故障（除零、越界…）
    kDiagComm = 2,     // 现场总线/上位机/互操作服务
    kDiagMotion = 3,   // 轴与运动控制
};

// 本地墙钟 "YYYY-MM-DD HH:MM:SS.mmm"（诊断缓冲区与日志条目共用同一时间形态）
std::string WallClockText();

// ---- 运行日志等级（对侧"日志"通路口径，与诊断缓冲区不是同一套）----
// CODESYS 的「日志」选项卡上是五个严重性按钮：警告 / 错误 / 例外 / 信息 / 调试
//（官方帮助页「选项卡：日志」，见 docs/CODESYS日志系统对齐总计划 §4 E2）。
// 而消息/诊断那侧是另一套 flags 枚举（Error/CriticalError/Warning/Info，E8 底账）。
// 我方以前一个 DiagSeverity 三处共用，等于拿一套词表硬套两条对侧本来就分开的通路；
// 现在拆开：日志用下面这套 5 档，诊断缓冲区与消息面板继续用 DiagSeverity。
//
// 数值（位序）是**我方定的**：对侧只给了 `Filter=0xFFFFFFFF` 这样的位掩码，
// 没给每一位对应哪一档（E3 的 [CmpLog] 段）。所以这里只对齐"名字与档数"，
// 不声称数值对齐 —— 位序按严重度递增排，纯粹为了我方过滤好读。
enum LogLevel {
    kLogDebug = 0,      // 调试
    kLogInfo = 1,       // 信息
    kLogWarning = 2,    // 警告
    kLogError = 3,      // 错误
    kLogException = 4,  // 例外（对侧独立一档，不等于"致命"）
};
// 日志等级位掩码：bit i = 第 i 档要不要。与 kDiagAllLevels 同形，但位宽是 5。
inline constexpr unsigned kLogAllLevels = (1u << 5) - 1u;
// 日志环形缓冲的默认容量。对侧 `Logger.N.MaxEntries` 是**可配的**（E3），
// 所以这里给的是缺省值而不是编译期上限（见 SetLogCapacity / D5）。
inline constexpr std::size_t kDefaultLogCapacity = 500;

// ---- 运行日志条目 ----
// 文本通路以前存的是"一行人话"，上位机只能整段读，没法按等级或类别收口。
// 类别仍复用诊断那套词表（kDiagSystem…），等级是上面独立的 LogLevel。
// 文本渲染（stamp + " " + text）与结构化之前的行**逐字节相同** —— 有判据吃它。
struct LogEntry {
    std::uint64_t seq = 0;           // 单调递增序号
    long long uptimeMs = 0;          // 相对启动时刻
    std::string stamp;               // "[HH:MM:SS.mmm]"（老行格式的时间前缀）
    std::string wallClock;           // WallClockText()
    int level = kLogInfo;            // LogLevel
    int category = kDiagSystem;      // DiagCategory
    std::string source;              // 成分：模块名（空 = runtime）
    std::string text;                // 正文，不含时间戳
    std::string Render() const { return stamp + " " + text; }
};

// ---- 日志落盘配置 ----
// 命名与轮转口径是**中性方案**（<prefix>.log 写满换 <prefix>.log.1，最旧的丢掉），
// 不是照抄 CODESYS 的 %占位符文件名模式 —— 那套要等实机取证 E3，取证回来再对齐。
// enabled 默认关：落盘是"多留一份历史"，不该在没人要求的时候往磁盘上写东西。
struct LogFileConfig {
    bool enabled = false;
    std::string dir;                       // 空 = 引擎工作目录
    std::string prefix = "ladderapp";      // 文件名前缀
    unsigned maxSizeKb = 1024;             // 单文件上限；0 = 不按大小轮转
    unsigned maxFiles = 5;                 // 保留份数（含正在写的这一份）
};

class EtherCatMotionBackend;
class DeferredMotionBackend;
class FakeMotionBackend;

// 一次任务激活的描述：装载期由工程任务表（以后也由 CONFIGURATION 的 TASK 分配）
// 建好，此后只有 nextDueUs/lastWarnUs 由扫描线程自己改。放在公开位置是为了让
// "谁在这一拍跑、按什么顺序跑"能被单测直接断言，而不是只能靠掐着表起线程去猜。
struct ScheduledTask {
    std::string name;
    long long intervalUs = 0;   // 0 = 每个基周期都跑
    int priority = 0;           // 数值大 = 先跑
    std::vector<int> segIds;    // 该任务依序激活的执行段
    long long nextDueUs = 0;    // 相对扫描起点的下次到期时刻（μs）
    long long lastWarnUs = 0;   // 超时告警限频用
    long long watchdogUs = 0;   // 0 = 按 2×intervalUs 取（见 WatchdogLimit）
    long long lastUs = 0;       // 上一次激活耗时
    long long maxUs = 0;        // 历史最大激活耗时
    long long minUs = 0;        // 历史最小激活耗时（0 = 还没跑过）
    bool inError = false;       // 看门狗超时后不再被激活
    bool stopped = false;       // 操作员/程序 t.STOP() 过：跑完当前激活后不再激活
    // 任务类型（见 TaskConfig::type）。Cyclic 之外的四种都不按 intervalUs 到期：
    //   Freewheeling = 每基周期都跑（排在所有到期任务之后）
    //   Event        = eventVar 上升沿
    //   ExternalEvent= t.START() 触发（旧 single）
    //   Status       = 应用进入 RUN 时触发一次
    ladderapp::TaskType type = ladderapp::TaskType::Cyclic;
    std::string eventVar;       // Event 的触发变量（BOOL）
    bool eventArmed = false;    // 上一拍的触发变量电平（上升沿检测）
    bool eventWarned = false;   // "事件变量不存在"只告警一次（每拍都报会刷爆日志）
    bool pending = false;       // 触发已到、等待下一次激活（消费后清）
    // 看门狗两参数：使能 + 灵敏度（连续超时次数）。watchdogHits 是当前连续计数，
    // 一次"没超"就清零 —— 灵敏度说的是**连续**超时，偶发单拍尖峰不该停机。
    bool watchdogEnable = true;
    int watchdogSensitivity = 1;
    int watchdogHits = 0;
    // ---- 任务监视（对齐 CODESYS 在线任务视图的那几列）----
    std::uint64_t activations = 0;   // 激活次数
    // Trace 绑定本任务时的节拍：每激活一次 +1。抽点相位与"第几次激活"都看它；
    // 与 activations（展示用统计量）分开，采样相位不能被统计口径影响。
    long long taskCycle = 0;
    std::uint64_t overruns = 0;      // 超看门狗线的次数（累计，含未转 ERROR 的）
    long long lastIntervalUs = 0;    // 相邻两次激活的实际间隔（0 = 还没第二次）
    long long maxJitterUs = 0;       // |实际间隔 - 配置周期| 的历史最大
    long long sumIntervalUs = 0;     // 实际间隔累计（算平均周期用）
    long long sumIntervalCount = 0;  // 参与累计的间隔个数
    long long lastStartUs = 0;       // 上一次激活的起点（算实际间隔）
    // 看门狗线：显式配置优先，其次 2×自身周期；两者都没有（每拍都跑且没配
    // watchdogUs）由调用方拿基周期来兜。
    long long WatchdogLimit() const {
        if (watchdogUs > 0) return watchdogUs;
        return intervalUs > 0 ? 2 * intervalUs : 0;
    }
};

// 任务监视的一行（TaskStatsSnapshot 的产物）。纯数据、不带 Qt/JSON：
// 设备协议与 UI 各自按需要组装，运行期不依赖上层表现层。
struct TaskStats {
    std::string name;
    std::string type;      // TaskTypeName 的落盘名
    std::string state;     // RUNNING / STOPPED / ERROR / PENDING / IDLE
    long long intervalUs = 0;
    int priority = 0;
    long long watchdogUs = 0;
    bool watchdogEnable = true;
    int watchdogSensitivity = 1;
    long long lastUs = 0;
    long long minUs = 0;
    long long maxUs = 0;
    long long lastIntervalUs = 0;
    long long avgIntervalUs = 0;   // 0 = 还没有两次激活
    long long maxJitterUs = 0;
    std::uint64_t activations = 0;
    std::uint64_t overruns = 0;
    std::size_t segs = 0;
};

// 一次激活的记账：填 lastUs/maxUs/minUs，超过看门狗线就累计超时次数，连续
// 超时达到灵敏度才把任务转入 ERROR 并返回 true。单线程协作式调度抢不下来，
// 所以这是**事后判**：拦不住正在跑的这一拍，只保证下一拍不再激活。独立成函数
// 是为了让单测能确定性地喂耗时，不必靠真实计时器。
bool AccountActivation(ScheduledTask& t, long long usedUs, long long basePeriodUs);

class RuntimeEngine {
public:
    // 建 0 号虚拟通道：装载失败或还没装载时，面板/上位机也总有可 poke 的东西
    //（Io() 返回的引用必须始终有效，不能按"加载过没有"分支）
    RuntimeEngine();
    ~RuntimeEngine();

    // 加载工程并编译 ST：返回 0 成功；1 加载失败；2 ST 编译失败
    //（错误逐条以 "POU:行:列: 消息" 打印到 stderr）；3 ST_CALL 链接失败；
    // 4 跨 POU 变量重名（同名变量运行期共享同一存储，须重命名或改为全局变量）；
    // 5 CONFIGURATION 无效（语法错、实例引用不是 PROGRAM、没写 WITH 而任务多于一个、
    //   连接接到非接口变量上等，逐条带行列）。
    //
    // includeDir 非空 = 用它（而不是 path 所在目录）解析 {#include} —— 上行下载的
    // 工程文本没有真实落盘位置，按"当前装载工程所在目录"解析才能和保存时的口径一致。
    // skipNetwork=true = 不启动 network 段驱动：在线修改的预编译只借这段流程拿编译
    // 产物，现场的网络驱动归正在运行的那个引擎管，不能再起一套（端口/从站会撞）。
    int LoadAndCompile(const std::string& path,
                       const std::string& includeDir = std::string(),
                       bool skipNetwork = false);
    // 直接从工程文本（JSON/格式文本）装载编译，不保留临时文件；语义与 LoadAndCompile 一致
    int LoadAndCompileText(const std::string& projectText,
                           const std::string& includeDir = std::string(),
                           bool skipNetwork = false);
    // 可选覆写 irnative C 编译器的头文件搜索路径（用于 SDK 分发场景）
    void SetNativeIncludeDirs(std::vector<std::string> dirs);

    // ---- 启动工程与保持区（IEC 61131-3 的 RETAIN 掉电保持）----
    // 没有这一层时，运行时进程一退，程序与保持变量一起消失，PLC 断电重启后
    // 必须人工重新下载 —— 现场不接受。落盘介质见 BootProject.h。
    //
    // bootDir 为空 = 用默认目录 "boot"（相对运行时工作目录）。
    void SetBootDir(const std::string& dir);
    const std::string& BootDir() const { return bootDir_; }
    // 记住最近一次装载/下载的工程源码。装载期与下载路径都要喂，否则"用
    // --project 启动的工程"没有文本可持久化（磁盘上那份可能被用户改掉/删掉）。
    void SetBootProjectText(std::string text);
    const std::string& BootProjectText() const { return bootProjectText_; }
    bool BootProjectExists() const;
    // 工程 + RETAIN 一起落盘（下载成功/在线修改成功后调用）
    bool SaveBootProject(std::string* err = nullptr);
    // 只落 RETAIN（扫描线程按周期调用；掉电将至时这是唯一来得及写完的东西）
    bool SaveBootRetain(std::string* err = nullptr);
    // 只落 PERSISTENT（与 RETAIN 同一个周期落盘节拍，介质分开：boot_persistent.json）。
    // PERSISTENT 的生命周期比 RETAIN 长 —— 冷复位不清、跨下载保留 —— 所以单独一份。
    bool SaveBootPersistent(std::string* err = nullptr);
    // 显式删除 PERSISTENT 数据（IEC 的"删除保持数据"）：内存值归声明初值 +
    // 落盘文件删除。RETAIN 不受影响。返回清掉的内存槽个数。
    std::size_t ClearPersistent(std::string* err = nullptr);
    // 启动自动装载：读 boot 工程文本 -> 落临时文件 -> LoadAndCompile -> 恢复 RETAIN。
    // 任一步失败都给 err 并返回 false，**不静默回退到空跑**。
    bool LoadBootProject(std::string* err = nullptr);
    // 掉电保存开关（DeviceSettings::powerFailSave 的真行为）：false = RAM（不落盘）。
    // periodMs = RETAIN 的自动落盘周期（0 = 只在显式保存与退出时写）。
    void SetRetainPersist(bool enable, long long periodMs = 5000);
    bool RetainPersist() const { return retainPersist_.load(std::memory_order_acquire); }
    // RETAIN 现值快照（只含登记进 RETAIN 名单的变量）
    std::map<std::string, IrValue> RetainSnapshot() const;
    // 回写保持值；只写当前存在的槽，返回实际写入条数
    std::size_t RestoreRetainValues(const std::map<std::string, IrValue>& values,
                                    std::string* err = nullptr);

    // ---- 报警历史落盘（设备现场数据；不进工程文件）----
    // 文件是 boot 目录下的 alarm_history.jsonl，与启动工程同一介质。定义随工程、
    // 记录随设备：普通重启恢复历史，完整下载换工程时清空（旧报警名对新程序没有
    // 意义）。历史只回答"发生过什么"，不参与重启后的 active/unacked 判定。
    //
    // 调用时机：Restore 在工程装载完成后（main 启动路径）；Flush 在扫描周期尾与
    // 确认操作后（锁外）；Clear 在完整下载成功之后。
    void RestoreAlarmHistory();
    void FlushAlarmHistory();
    void ClearAlarmHistory();
    // 扫描周期尾专用：将待落盘报警事件拷贝投递至后台低优先级落盘线程，不阻塞扫描周期
    void EnqueueAlarmHistoryFlush();

    // ---- 在线修改（CODESYS Online Change；LA1 0x0017 mode=change）----
    // 整包工程文本 -> 编译（锁外用临时引擎跑完整装载流程拿产物）-> 在 varsMtx_
    // 内换段/换调度表/换类型表。扫描线程最多被冻结**一个基周期**：编译期程序照常
    // 运行，输入输出与轴状态不中断；换入本身只是几次赋值。
    // 保留与 CODESYS 对齐：同名变量保留现值（栈里的计数器/状态机接着算），强制表
    // 保留，新变量按新工程的初值落地，消失的变量静默丢弃（槽留着无害）。
    // 返回码：0 已换入；1 文本解析失败；2 编译失败；3 组态与当前装载不一致
    //（io/memory/network/ethercat/任务表/CONFIGURATION 改了，只能完整下载）；
    // 4 工程未装载。diags 逐条带回原因，**换入失败时正在运行的程序原样继续**。
    //
    // 码域警示：本函数与 LoadAndCompile 的返回码**不共用一套语义** —— 两边都有
    // 3，含义却不同（那边 = ST_CALL 链接失败，这边 = 组态不一致）。装载期预编译
    // 返回的 3/4/5 在这里统一折进 2（见 OnlineChange.cpp），原因由 diags 带回。
    // 调用方不要拿本函数的 rc 去套 LoadAndCompile 的注释，反之亦然。
    // compileMs/switchMs 非空时回填分段耗时：锁外编译 vs 锁内换入（上位机据此知道
    // 扫描到底被冻结了多久 —— 后者才影响实时性）。
    int OnlineChange(const std::string& projectText,
                     std::vector<std::string>* diags = nullptr,
                     double* compileMs = nullptr,
                     double* switchMs = nullptr);

    // ---- 可运行程序文件（LA1 0x0019 上载 / 0x0017 下载）----
    // 运行期只存编译产物：interp_ 的执行段 + 组态 + 变量表，源码在工程文本里。
    // 这里把三者合成一份**不带任何源码**的工程文本：每个执行段写成 LD PROGRAM，
    // 段内容放 ir.ops（装载期 LD 分支直接吃 ir.ops，一个编译器都不调，
    // 见 RuntimeEngine.cpp 的 `pou->language == PouLanguage::Ld` 分支）。
    // 设备侧因此拿到的是"解释文件/编译文件"：IR 段，原生开关打开时再由
    // TryBuildNative 直接编机器码，与源码工程装载的产物完全同一条执行路径。
    // 空串 + err 非空 = 拒绝导出（CONFIGURATION 实例化、段数与程序对不上等）。
    std::string DumpProgramFile(std::string& err);

    // EtherCAT 生命周期：Init -> 每轴 SetDCParam/SetHomeParam -> Config -> Loop
    //（内部起监控线程 + 8ms RT PDO 定时器）-> WaitRunStateAll（5s 超时打印状态继续）
    // -> 每轴 SetMode。失败返回 false（不崩溃）。
    bool StartEtherCat(const std::string& adapter, std::string& err);

    // 启动扫描线程（状态置 Running）
    void StartScanThread();

    // 停扫描线程 -> 全轴 Stop + Enable(false) -> EtherCAT Exit。幂等。
    void Quit();

    void SetState(RunState s);
    RunState State() const { return state_.load(std::memory_order_relaxed); }

    // ---- IEC 61131-3 的复位与单周期（CODESYS 的 Reset / Single Cycle）----
    // 它们是一次性动作，不是可停留的状态，所以不进 RunState：
    //   Reset(cold=false) 热复位 = 变量回到声明初值，但 RETAIN 变量保留现值；
    //   Reset(cold=true)  冷复位 = 全部变量（含 RETAIN）回到初值，等同首次下载；
    //   SingleCycle()     停止态下跑完整一个扫描周期（周期头采输入、周期尾推输出），
    //                     跑完仍停在 Stopped —— 现场点动/排故用。
    // 两处都在 varsMtx_ 内完成，与扫描线程互斥（运行中调用会等到本拍结束）。
    // 返回 false = 当前状态不允许（SingleCycle 要求 Stopped 或 Paused）。
    bool Reset(bool cold);
    // 出厂复位（CODESYS Reset Origin）：停机、清空全部变量（含 RETAIN 与 PERSISTENT）、
    // 撤除强制与断点、删除启动工程/保持区/报警历史文件。
    bool ResetOrigin(std::string* err = nullptr);
    bool SingleCycle();
    // 一个基周期：到期的任务按优先级依次激活。扫描线程与自检/判据共用这一条
    // 路径，nowUs = 相对扫描起点的时刻（μs）—— 时间轴由调用者给，所以"绑任务的
    // Trace 按各自节拍采"能用点数比来盯，而不是只断言"有点采到"。
    void RunScheduledCycle(long long nowUs);

    // ---- 在线调试：远程断点 / 单步（服务码 0x0090-0x0092，见 DeviceProtocol.hpp）----
    // 断点与单步都落在解释器自带的闸门上（RunActivation/RunUntilPause 命中即置
    // Paused 并停在断点 Op 前），所以**只在解释器后端可用**：原生后端直接跑机器
    // code不过解释器，这两个入口返回 false，服务端据此回 kUnsupported 而不是
    // 假装成功。
    // 全部在 varsMtx_ 内完成，与扫描线程互斥 —— SetBreakpoints 是裸 vector 赋值，
    // 跨线程调用是数据竞争（RuntimeEngine.h 里 varsMtx_ 的注释已写明它是唯一
    // 与扫描线程互斥的锁）。
    bool DebugSetBreakpoints(const std::vector<std::pair<int,int>>& bps);
    void DebugClearBreakpoints();
    bool DebugStep();       // 单步：再跑到下一个断点或本周期末
    bool DebugContinue();   // 继续：清调试暂停、恢复运行（断点保留）
    DebugStatus DebugQuery();
    void DebugDisable();    // 退出调试：清断点与调试暂停（换工程/下载时也该走）
    // 冷/热复位共用的初值基准：装载期拍下的"全部槽初值"快照
    const std::map<std::string, IrValue>& ColdStartValues() const { return coldValues_; }

    // 周期覆盖（--cycleUs）；<=0 表示用工程 ethercat.cycleUs
    void SetCycleUs(int us) { cycleUsOverride_ = us; }
    int EffectiveCycleUs() const {
        return cycleUsOverride_ > 0 ? cycleUsOverride_ : project_.ethercat.cycleUs;
    }

    // ---- fake 模拟模式（无 EtherCAT 硬件时用 fake 马达/fake IO 模拟）----
    // StartEtherCat 前设置：不触碰真实硬件，从站数 = 工程配置最大 slave + 1。
    void SetFakeMode(bool enable) { fakeMode_ = enable; }
    bool FakeMode() const { return fakeMode_; }
    // 强制 fake 输入位（模拟传感器信号，StartEtherCat 后生效；非 fake 模式为 no-op）
    void FakeSetInput(int slave, int idx, bool v) { bridge_.FakeSetInput(slave, idx, v); }
    // fake 总线往返耗时（只在动作下发上生效）：把扫描线程卡在"下发运动指令"里，
    // 用来验在线监控的变量快照不会被总线拖住。0 = 立即返回（默认）。
    // 同时作用于 bridge 旧通道与 FakeMotionBackend（StartEtherCat 时按此值挂旋钮）。
    void SetFakeActionDelayUs(long long us);

    // ---- I/O 绑定：过程映像的"对面"由工程 io 段配置（见 ProjectDoc 的 IoConfig）----
    //   virtual  = 内存虚拟通道顶替现场总线：控制台/上位机/测试都能直接预置输入、
    //              回读输出，整条"程序 → 映像 → 板"通路无需硬件即可断言
    //   ethercat = 经映射板（bridge 的 GetIO/SetIO 经通道表）打到真实从站
    //   off      = 不接板：%I 不从外灌、%Q 不外推，直接寻址只在解释器内部自洽
    //
    // **命名 ioBits 与 %I/%Q 是同一条通路**（2026-09 统一）：装载期给每个 ioBit 定一个
    // 映像字节/位并把变量名 BindDirectAddress 绑上去，读写都落在映像上，由周期头
    // RefreshInputs 与周期尾 FlushOutputs 统一搬运。以前 ioBits 是一条旁路（周期头
    // bridge_.GetIO 写变量、周期尾 bridge_.SetIO 读变量），"输出没出去"要分两处排查。
    // 编址约定：%I/%Q 的第 n 字节 ↔ 所路由从站通道的第 n 个字节（有映射表时按表，
    // idx = 字节*8 + 位，LSB 在前）。
    // 面板（控制台 0-9）始终操作虚拟通道；mode 不是 virtual 时它已经不是映像的对面，
    // 按键不改变现场 —— 加载日志与 i 命令会写明，不假装顶替了硬件。
    // 编址约定：%I 的第 n 字节 ↔ 所路由从站通道的第 n 个输入字节（有映射表时按表）。
    ladderapp::VirtualChannels& Io();
    bool SetVirtualInputBit(int slave, std::size_t idx, bool value);
    bool GetVirtualOutputBit(int slave, std::size_t idx, bool& value) const;
    bool WriteVirtualInputBytes(int slave, std::size_t startBit,
                                const unsigned char* data, std::size_t byteCount);
    bool ReadVirtualOutputBytes(int slave, std::size_t startBit,
                                unsigned char* outData, std::size_t byteCount) const;
    // 面板顶到哪个从站的虚拟通道（无映射表时 = 0；有表时 = 表里第一条输入条目的从站）
    int IoPanelSlave() const { return ioPanelSlave_; }
    // 生效的板：off 模式为 nullptr。装载期按工程 io 段（+ --io 覆盖）构造，此后只读。
    ladderapp::IoBoard* Board() const { return ioBoard_.get(); }
    const std::string& IoMode() const { return ioMode_; }
    // 命令行覆盖工程 io.mode（空串 = 跟随工程）；须在 LoadAndCompile 之前设置
    void SetIoMode(const std::string& mode) { ioModeOverride_ = mode; }
    // 当前 I/O 配置的一行摘要（加载日志与控制台 i 命令共用同一口径）
    std::string IoSummary() const;

    // ---- 任务调度（装载期建好，见 BuildSchedule）----
    // 无任务表时 Schedule() 为空、TaskScheduled() 为 false：每周期全段执行（历史行为）
    bool TaskScheduled() const { return taskScheduled_; }
    const std::vector<ScheduledTask>& Schedule() const { return schedTasks_; }
    // 基周期：有任务表时取"扫描周期与最快任务周期里更快的那个"，否则取扫描周期。
    // 扫描线程与 selftest 都按这个节拍走，所以它得是能被外部问到的量。
    long long BasePeriodUs() const;
    // 这一拍（nowUs）该跑哪些任务：返回 schedTasks_ 下标，按优先级降序、声明序升序
    // 排好，并把被选中任务的 nextDueUs 推进一格（落后就重置基准，不补跑）。
    // 单独开出来是为了让"谁在哪一拍跑"能被单测断言，不必起线程掐表。
    std::vector<std::size_t> TakeDueTasks(long long nowUs);
    // 有任务因看门狗超时转入 ERROR（状态栏/控制台问的是这个；也是单测确认
    // "拦下来了"的入口）。复位只能靠重新装载 —— IEC 的 t.RESET() 还没做。
    bool TaskFaulted() const;

    // ---- 任务控制服务（IEC 61131-3 的 t.STOP()/t.START()/t.RESET()）----
    // 调度表归扫描线程所有，所以这三个入口只往原子位图里记请求，由扫描线程在每拍
    // 开头落地并打日志。语义边界写在 .cpp 的 ApplyTaskRequests 上：
    //   STOP  = **当前这次激活跑完后**不再激活（不是丢弃正在跑的，那是 KILL）；
    //   START = 撤销 STOP；对触发型任务（ExternalEvent / Event）另含"触发一次"，
    //           被调度选中即消费；对 Status 任务无额外含义；
    //   RESET = 清掉看门狗/故障留下的 ERROR；对触发型任务连未消费的触发一起撤。
    // RESET 只复位任务状态，**不动它的变量**：本项目是一张按名字共享的平坦槽表，
    // "复位某任务的实例变量"会牵动别的 POU，要等每实例作用域落地才谈得上。
    bool StopTask(const std::string& name);
    bool StartTask(const std::string& name);
    bool ResetTask(const std::string& name);
    // 一行摘要（控制台 t 命令与状态栏共用同一口径）：名字/周期/优先级/段数/状态
    std::string TaskStatusText() const;
    // 任务监视快照（设备管理器"状态"页 / 上位机 GetTaskStats 用）：每任务一行，
    // 含激活次数、耗时上下界、实际周期与抖动、超时次数。锁内拷贝，与扫描线程互斥。
    std::vector<TaskStats> TaskStatsSnapshot() const;

    // ---- Trace 采样记录（对齐 CODESYS Trace 对象的最小形态，可多对象）----
    // 采样发生在**周期边界**（DoScanCycle 锁内、执行与推输出之后），所以每个采样点
    // 都是一致的整拍快照 —— 与 VarsSnapshot 同一口径，不会采到"算了半截"的值。
    // 单周期（SingleCycle）也算一拍：点动时同样要能看见时序，否则"停着调程序"这条
    // 最常用的路径上 Trace 恒空。
    //
    // 一个应用可以有多个**具名** Trace 对象，每个一份记录器（CODESYS 也是 Application
    // 下的多个 Trace 节点）。绑定了任务的记录器在**该任务激活完**时采，抽点按该任务
    // 的激活次数算 —— 这就是"多采样率"：慢任务不会被采成同一值的重复点。
    //
    // 变量名不在声明表里时不报错：采样点该列写 NaN（曲线断开、CSV 留空），
    // 配置时点名告警一次。这样"改程序时临时改个变量名"不会让整份配置被拒。
    void ConfigureTrace(const TraceConfig& cfg);   // 兼容入口：对象名 "Trace"
    void ConfigureTrace(const std::string& name, const TraceConfig& cfg);
    bool RemoveTrace(const std::string& name);
    std::vector<std::string> TraceNames();
    void SetTraceArmed(bool on);                   // 兼容入口：第一个对象
    void SetTraceArmed(const std::string& name, bool on);
    void ClearTrace();
    void ClearTrace(const std::string& name);
    // 一次锁内取齐的只读快照：配置 + 状态 + 数据点（分几次问会拿到互相矛盾的组合，
    // 比如 count 比 points 多一条）。
    struct TraceSnapshot {
        std::string name;
        bool exists = false;             // false = 设备上没有这个名字的对象
        TraceConfig config;
        bool armed = false;
        bool triggered = false;
        long long triggerCycle = -1;
        int triggerCount = 0;            // 累计触发次数（含重复触发）
        std::size_t total = 0;           // 缓冲里实际点数
        std::vector<TracePoint> points;  // 本次请求的那一批（旧 -> 新）
    };
    // maxN=0 = 全部点。返回的点不会超过 maxN。空名字 = 第一个对象。
    TraceSnapshot TraceState(std::size_t maxN);
    TraceSnapshot TraceState(const std::string& name, std::size_t maxN);
    std::size_t TraceSize();          // 缓冲里现有多少点（不想拷数据时用）
    std::size_t TraceSize(const std::string& name);
    std::string TraceCsv();
    std::string TraceCsv(const std::string& name);
    // ---- Alarms (AlarmEngine) ----
    // Definitions are swapped in with the project load; the state is evaluated by the scan
    // thread at the end of every cycle. AlarmEngine carries its own mutex, so the service
    // thread (GetAlarms/AckAlarms) and the scan thread may call it concurrently.
    AlarmEngine& Alarms() { return alarms_; }
    // Acknowledge alarms under varsMtx_ so class notification actions (ack / cleared)
    // and action-level deactivation expressions can safely access interpreter variables.
    int AcknowledgeAlarms(const std::vector<std::string>& names, bool all,
                          std::vector<std::string>* unknown,
                          const AlarmEngine::AckFilter& allowAck = AlarmEngine::AckFilter(),
                          std::vector<std::string>* denied = nullptr,
                          const std::string& ackUser = std::string(),
                          const std::string& ackComment = std::string());
    // Explicitly raise a configured Event-kind alarm by name (CODESYS RaiseEvent).
    bool RaiseAlarmEvent(const std::string& alarmName);
    // 工程只读访问（供控制台交互等获取 ioBits 配置）
    const ProjectDoc& Project() const { return project_; }
    // 工程与类型表的**锁内快照**（DeviceServer / ModbusServer 等服务线程用）：
    // 在线修改会在锁内换掉 project_ 的代码段与 varTypes_，引用式读取会撞上
    // "换到一半"的状态；拷贝一份给外部读，扫描路径不读代码段所以零影响。
    ProjectDoc ProjectSnapshot() const;
    std::map<std::string, std::string> VarTypesSnapshot() const;
    std::vector<ScheduledTask> ScheduleSnapshot() const;
    std::string ProjectPathSnapshot() const;
    static long long StrAuxForType(const std::string& typeName);

    // ---- 记忆区划分（对齐 CODESYS 的"编译 → 记忆区"）----
    // 装载期按 ProjectDoc::memory 给 %M/%I/%Q 定容，并扫描全部声明算出每区已用；
    // MemoryReport() 返回分区卡片 + 逐条分配清单（地址/POU/变量/类型/范围/状态），
    // 供上位机"记忆区"视图与 Modbus/OPC UA 的诊断展示。未装载时返回的是
    // 各区"总容量已定、已用 0"的空表（面板永远有东西可显示，不按加载与否分支）。
    MemUsageReport MemoryReport() const;
    // 装载期的地址越界清单（"POU: 变量 @ 地址 超出 %M 区容量"）。
    // 装载期已拒绝越界程序继续跑，所以这里恒为空 —— 保留它是为了让"为什么装载失败"
    // 有一句可程序化读取的话，而不是只有 stderr 上那几行文本。
    const std::vector<std::string>& MemoryOverflows() const { return memOverflows_; }

    // --selftest：不触碰 EtherCAT。加载 + ST 编译（失败 exit 2），
    // 直接跑解释器 N 个周期（默认 5；可被样例 selftest.inputs 的周期下标抬高），
    // 每周期前注入 selftest.inputs[cycle][变量]=值（cycle 为 0 基），
    // 每周期打印一行 JSON：{"cycle":c,"inputs":{...},"actions":[...],"vars":{...}}，
    // 末尾打印 "SELFTEST OK" 返回 0；任何异常打印错误返回 1。
    // （样例内 selftest.expectActions 若存在由 Task 8 调用脚本比对 stdout，不在此断言。）
    int SelfTest(const std::string& path);

    // ---- 在线监控（供编辑器等 UI 线程调用；与扫描线程互斥）----
    bool Loaded() const { return loaded_.load(std::memory_order_acquire); }
    // 变量快照（按名排序；扫描线程运行中调用安全——整周期持锁换取一致性）
    std::map<std::string, long long> VarsSnapshot();
    // 写变量（上位机 SetVars 服务用）：与扫描线程互斥；只写变量表中已存在的
    // 名字（不凭空创建槽位），返回实际写入条数，skipped 收集被跳过的未知名字。
    std::size_t SetVars(const std::map<std::string, long long>& values,
                        std::vector<std::string>* skipped = nullptr);
    // 写变量（带值形态）：REAL/LREAL 槽写浮点、整型槽写整数、字符串槽写字符串
    //（按声明容量截断）；与 SetVars 同样只写已存在槽位，形态不符（数值写字符串槽、
    // 字符串写数值槽）一律进 skipped。Modbus 保持寄存器写、OPC UA 节点写用 ——
    // 整数视图的 SetVars 表达不了浮点与文本。
    std::size_t SetValues(const std::map<std::string, IrValue>& values,
                          std::vector<std::string>* skipped = nullptr);
    // Write values as **text** (recipe download / a client that only has the value text,
    // as in CODESYS where every recipe value is a STRING interpreted on write). One entry
    // per name holds one text for a scalar and, for an aggregate (ARRAY/STRUCT), one text
    // per leaf in row-major order:
    //   - STRING/WSTRING/CHAR: the text verbatim, truncated to the declared capacity;
    //   - REAL/LREAL: decimal with '.'/'e', or a radix form (0x/16#/2#);
    //   - integer/BOOL: TRUE/FALSE (BOOL only), decimal, 0x/16#/2#; a fractional text is
    //     refused for an integer slot instead of being silently truncated;
    //   - aggregate: expanded with StExpandTypeLeaves; the count must equal the leaf
    //     count - a half-written array is worse than a refused one.
    // The aggregate path needs the declared type text to carry the dims. Project globals
    // do ("ARRAY[1..3] OF INT"); a POU-local inline array loses them in the compile
    // result, so such a name is treated as a scalar - write its elements by name
    // ("arr[1]") instead of silently writing only the first value.
    // Every refusal names the variable and the reason (unknown name / not a number /
    // wrong count / wrong shape). Only existing slots are written, as in SetVars.
    std::size_t SetTextValues(const std::map<std::string, std::vector<std::string>>& values,
                              std::vector<std::pair<std::string, std::string>>* rejected);

    // ---- 强制 / 撤强制（IEC 61131-5 的 force_variable / release_variable）----
    // 与"写值"是两件事：写值只改这一格一次，下一拍程序或输入注入就把它覆盖了；
    // 强制进 irvm 的强制表，**所有**落到那一格的写入都被吞掉（程序赋值、周期头的
    // 输入注入、上位机写值一律），所以强制值活到撤除为止。语义判定点与形态规则
    // 写在 IrInterpreter.h 的强制段注释上，这里只做宿主侧的三件事：按声明类型
    // 给出形态/容量、点名被拒的名字与原因、写运行日志。
    // 撤除后不主动恢复原值：下一拍的注入与程序执行自然带回（不留"影子值"）。
    // 装载新工程与 Quit() 都清空强制表（CODESYS 的口径：停止/下载不带走强制）。
    std::size_t ForceValues(const std::map<std::string, IrValue>& values,
                            std::vector<std::pair<std::string, std::string>>* rejected = nullptr);
    // 撤除一个/全部强制。返回撤掉的条数；名字不存在（或没被强制）返回 0。
    bool ReleaseForce(const std::string& name);
    std::size_t ReleaseAllForces();
    // 强制表回读（名字 -> 强制值），与 VarValues 同锁同口径：监视表/上位机据此
    // 把"这一格是被强制的"显示出来
    std::map<std::string, IrValue> ForceTable();
    // 运行日志环形缓冲的上位机视图（GetLog 服务用）：返回最新 maxN 条的**文本行**，
    // 旧的在前；行格式与结构化之前逐字节相同（"调试: 命中断点"那类判据吃它）。
    std::vector<std::string> RecentLog(std::size_t maxN) const;
    // 同一张环形缓冲的结构化视图：levelMask 按位选等级（kLogAllLevels = 全要），
    // category=-1 表示不限类别，source 空串表示不限成分，beforeSeq 非 0 表示
    // "只要 seq < beforeSeq"（上位机"较旧一页"的游标）。过滤都在取尾 maxN **之前**做，
    // 被筛掉的不占名额。环形本身不过滤 —— 屏蔽是显示侧的事，缓冲区不能因为没显示就丢条目。
    std::vector<LogEntry> RecentLogEntries(
        std::size_t maxN, unsigned levelMask = kLogAllLevels, int category = -1,
        const std::string& source = std::string(),
        std::uint64_t beforeSeq = 0) const;
    // 每档条数（下标 = LogLevel）。受 category/source 过滤，**不受 levelMask 影响** ——
    // 日志页按钮上要显示"这一档有多少条"，那本身就不能被这一档的开关影响。
    std::vector<std::size_t> LogLevelCounts(
        int category = -1, const std::string& source = std::string()) const;
    // 环形缓冲里出现过的成分名（去重、按首次出现排序），给"成分"下拉框用。
    std::vector<std::string> LogSources() const;
    // 环形容量（对侧 `Logger.N.MaxEntries` 可配，D5）。缩小时丢最旧的那批。
    // 默认 kDefaultLogCapacity；SetSettings 的 logMaxEntries 走这条。
    void SetLogCapacity(std::size_t n);
    std::size_t LogCapacity() const;
    // 环形缓冲当前最旧/最新序号（0 = 空）。上位机据此判"还有没有更旧的一页"。
    std::pair<std::uint64_t, std::uint64_t> LogSeqRange() const;
    // 变量值快照（带值形态 Int/Real/Str）：与 VarsSnapshot 同锁同语义，只是
    // 不把浮点/字符串压成整数视图 —— Modbus 读寄存器、OPC UA 读节点需要真实形态
    std::map<std::string, IrValue> VarValues();
    // 只取 names 里这些变量的值（同一次加锁、按名点查）。Modbus 一帧最多
    // 125 个寄存器/2000 个位，旧实现每帧复制整张变量表 —— 变量多时会把
    // 扫描线程卡在 varsMtx_ 上，抖动随变量数线性放大。
    std::map<std::string, IrValue> VarValues(const std::vector<std::string>& names);
    // 单变量只读查询（在 varsMtx_ 内按槽直取，免全表深拷贝；OPC UA / Modbus 热点读用）
    bool TryGetValue(const std::string& name, IrValue& out);
    // 线程安全的已装载 PROGRAM 数量查询（在 varsMtx_ 内读取 project_.ProgramOrder().size()）
    std::size_t ProgramCount() const;
    std::size_t PouCount() const;
    // 在 varsMtx_ 锁内原子读-改-写：先读取 names 当前值，调用 fn 变换出 updates 并一次性写回
    // （用于 Modbus 32 位寄存器半字写入等需要防撕裂的读-改-写场景）。
    bool AtomicUpdateValues(
        const std::vector<std::string>& names,
        const std::function<bool(const std::map<std::string, IrValue>& current,
                                 std::map<std::string, IrValue>& updates)>& fn);
    // 变量 IEC 类型表（名 -> 规范大写类型名；未登记的名字不在表里）。加载期由
    // IO 位 / 轴状态变量 / 全局与 POU 声明表 / ST 声明表 / LD 符号汇总，
    // 供 Modbus 地址表与 OPC UA 节点判定 BOOL（进线圈区）与数据类型
    const std::map<std::string, std::string>& VarTypes() const { return varTypes_; }
    // 工程 TYPE 表（含内置 AXIS_REF/AXIS_GROUP_REF；装载期解析，此后只读）。
    // OPC UA 建地址空间时用它把结构体/数组符号展开成子节点 —— 与符号配置页
    // 用的是同一条展开规则（stengine/StTypeLeaves），两边不许各写一份。
    const StTypeTable& Types() const { return types_; }
    // 对外导出集（符号配置勾选后）：VarTypes() 去掉 project_.symbols.exclude 的项。
    // **只给对外发布通道用**（OPC UA 的 Vars 节点、LA1 GetMap 的 opcua.nodes），
    // Modbus 地址表仍走 VarTypes() —— 地址按名排序连续编址，勾掉一个会让后面
    // 全体前移，现场固化的寄存器地址就全错了；程序可见性/编译/监视表也不受影响
    // （取消导出不等于删掉变量）。首次调用时算，配置变了由 ReloadSymbols 作废。
    std::map<std::string, std::string> ExportVarTypes() const;
    // 符号配置改动后作废导出集缓存（DeviceServer 收到 SetSymbols 时调）。
    void InvalidateExportTypes() const { exportTypesDirty_ = true; }
    // 引擎运行时长（ms，构造起算）：Modbus 输入寄存器 / OPC UA 状态节点共用口径
    std::uint64_t UptimeMs() const;
    // 装载工程路径（LoadAndCompile 记录；未装载为空串）
    const std::string& ProjectPath() const { return projectPath_; }
    // 工程装载代次（每次 LoadAndCompile 或 OnlineChange 成功后 +1）。协议层（Modbus/OPC UA）
    // 靠它判断映射表/地址空间是否需要自动刷新。
    std::uint64_t LoadGeneration() const { return loadGen_.load(std::memory_order_acquire); }

    // ---- 网络组态驱动（Modbus RTU/TCP、Melsec、EtherNet/IP、自由协议）----
    // 装载期按工程 network 段起停；过程数据经 NetDevChannels 进 %I/%Q 映像。
    const NetworkManager& Net() const { return net_; }
    NetworkManager& Net() { return net_; }
    // 网卡枚举透传（bridge 未 Init 时也可用；缺 WinPcap 时转错误信息）
    bool ListAdapters(std::vector<std::string>& out, std::string& err) {
        return bridge_.ListAdapters(out, err);
    }
    // 写运行日志（打印 stdout 并进入环形缓冲，供 DeviceServer GetLog 读取）。
    // 等级/类别都带默认值：既有 136 处调用一行不改就照旧通，模块只需在自己
    // 明确知道严重度的那几条上把它填实（"警告: "前缀那批已经填了）。
    // level 用 LogLevel（5 档，对侧日志口径），**不是** DiagSeverity —— 两条通路
    // 各一套词表，别把诊断的档位号喂进来。source 空 = 成分记作 "runtime"。
    void Log(const std::string& msg, int level = kLogInfo,
             int category = kDiagSystem, const std::string& source = std::string());
    // 开/关日志落盘（DeviceServer 装载设置或改设置时调）。目录建不出来只点名
    // 不抛错 —— 日志功能不该有能力把设备弄停。
    void SetLogFileConfig(const LogFileConfig& cfg);

    // ---- 诊断缓冲区（结构化；与纯文本 logRing_ 并存）----
    // 同码同源的条目合并（只推进 count），避免"每拍一条"把缓冲区冲掉 —— 但合并
    // 不是永久去重：确认（Ack）之后再发生的同码故障会重新开一条，长期运行的
    // 设备不会再出现"只报过一次、之后再也不报"的漏报。
    void PushDiag(int code, int severity, int category, const std::string& text,
                  const std::string& source = std::string(), int line = 0, int col = 0);
    // 过滤后**再**取最近 maxN 条（与 RecentLogEntries 同口径：被筛掉的不占名额）。
    // severityMask/category/unackedOnly 全默认 = 旧行为（最近 maxN 条，不筛）。
    std::vector<DiagEntry> Diagnostics(std::size_t maxN,
                                       unsigned severityMask = kDiagAllLevels,
                                       int category = -1, bool unackedOnly = false) const;
    // 确认全部（返回被确认条数）。确认只做标记，不删除 —— 历史要能追溯。
    std::size_t AckDiagnostics();
    std::size_t ClearDiagnostics();
    std::size_t UnackedErrorCount() const;
    // 清掉解释器侧的 WarnOnce 去重表（上位机"复位告警"入口）：
    // 那条表按 Op 号永久去重，跑几个月之后再发生同类故障就再也不报了。
    void ResetWarnHistory();
    // 系统错误是否触发停机（DeviceSettings::stopOnSystemError 的真行为）。
    // 只有把它接进 PushDiag，"出错停机"这个安全承诺才成立。
    void SetStopOnError(bool stopOnSystem, bool stopOnConfig = false);
    bool StopOnSystemError() const { return stopOnSystemError_.load(std::memory_order_acquire); }

    // ---- 运行期事件观察者（供 C SDK 异步回调订阅，在内部锁外触发）----
    using LogObserver = std::function<void(const LogEntry&)>;
    using DiagObserver = std::function<void(const DiagEntry&)>;
    using StateObserver = std::function<void(RunState oldState, RunState newState)>;
    void SetLogObserver(LogObserver cb);
    void SetDiagObserver(DiagObserver cb);
    void SetStateObserver(StateObserver cb);

private:
    // 调试暂停：扫描循环执行完一拍后若 interp_.Paused() 为真就置位，并让
    // RunState 落回 Paused（扫描循环下一轮不再执行）。与 RunState 分开记录，
    // 是因为"调试暂停"和用户按 Pause 语义不同：前者保留断点表与执行位置，
    // 后者两者都不留。
    std::atomic<bool> debugPaused_{false};
    // 与解释器保持一致的断点副本：解释器只提供"某点是否有断点"的单向查询，而
    // GetDebugStatus 要把断点数量回读给上位机（设了 3 个断点却答不上来数，
    // 上位机就没法显示"3 个断点"）。
    std::vector<std::pair<int,int>> debugBps_;

    // IL 声明表（"这个名字是什么类型"）：POU 自己的变量 + 工程可见变量 + 只有名字的
    // 补充项（实例状态名、IO 位等），按小写名去重、先到先得。
    // **IL POU 与 SFC 的 IL 动作体共用这一份**：两处各拼一次的话，同一个名字在两种
    // 宿主里可能拿到不同类型（本项目的历史账：编辑器与运行时各拼一份外部变量表，
    // 漂移过一次），表现就是"变量表里明明有的名字，IL 里说不认识"。
    IlContext BuildIlContext(const PouDoc* pou, const StTypeTable& types,
                             const std::vector<StPouSignature>& catalog,
                             const std::vector<std::string>& extraNames) const;

    // 需持有 varsMtx_ 的单变量读取与批量值写入（供 TryGetValue/SetValues/AtomicUpdateValues 共用）
    bool TryGetValueLocked(const std::string& name, IrValue& out);
    std::size_t SetValuesLocked(const std::map<std::string, IrValue>& values,
                                std::vector<std::string>* skipped);

    void ScanLoop();
    // nowUs = 相对扫描起点的时刻（μs），任务到期判定用它
    void DoScanCycle(long long nowUs);
    // RETAIN 的周期落盘（锁外调用；周期由 retainPersistPeriodMs_ 定）。
    // 只写保持区不写工程：工程只在下载/在线修改时变，每拍重写是白烧 Flash。
    void PersistRetainIfDue();
    // 装载期尾拍下"全部槽初值"作为冷/热复位基准（锁内调用）
    void CaptureColdValues();
    // 装载期尾尝试从 boot 保持区恢复（失败只记诊断，不阻断装载）
    void RestoreRetainFromBoot();
    void RestoreRetainFromBootLocked();
    // 同上，介质是 boot_persistent.json。与 RETAIN 分开恢复：两个文件的生命周期
    // 不同，读哪个恢复哪个，"删除 RETAIN 数据"才不会误伤 PERSISTENT。
    void RestorePersistentFromBoot();
    void RestorePersistentFromBootLocked();
    std::size_t RestoreRetainValuesLocked(const std::map<std::string, IrValue>& values);
    std::string BootDirCopy() const;
    void InjectFeedback();
    // 动作派发：在**变量锁之外**调用（DoScanCycle 锁内只取出队列）。
    // bridge 的 Move/JogS/Home 是同步往返、单次数十 ms 起，留在临界区里会把
    // UI 的 VarsSnapshot 与上位机读写一起冻住。
    void ExecuteActions(const std::vector<ServoAction>& actions);
    // motion 层周期泵送（在 varsMtx_ 外调用）：排空本拍延迟总线动作 → 注入驱动
    // 反馈/回零完成 → supervisor.Update(dt)。时序记录见 .cpp 函数头注释。
    void PumpMotion(double dt);
    // 装载期按工程轴表建 AxisSupervisor 并向 irvm 注册 MotionHost（锁内回调只动
    // supervisor 台账；总线阻塞动作经 DeferredMotionBackend 延迟到锁外）。
    void BuildMotionLayer();
    void StopAllAxes();
    void LogScanOverrun(long long elapsedUs, long long periodUs);
    // 按工程 io 段（+ --io 覆盖）构造映射板并绑给解释器；装载期调用一次
    void ApplyIoConfig();
    // 按工程 memory 段给 %M/%I/%Q 定容，并扫描全部 POU/全局声明算出各区已用与
    // 分配清单；装载期调用一次（在 ApplyIoConfig 之后 —— 定容要与映像同批落地）。
    // 返回 false = 有声明落在区外（越界），LoadAndCompile 据此返回 6 拒绝装载。
    bool ApplyMemoryConfig();
    // 把"某条声明落在哪个区、占哪几个字节"记成一条分配记录（建表用）
    void NoteMemoryAllocation(const std::string& pou, const std::string& var,
                              const std::string& type, const std::string& addrText);
    // selftest 把直接寻址的输入灌到虚拟通道上（周期头会用板覆盖 %I 映像，
    // 只写映像等于没写）；返回 false = 这一格灌不进去（板不是虚拟通道或未绑定）
    bool SeedInputChannel(const std::string& name, long long value);
    // ethercat 模式下检查通道表是否超出从站实际位数（主站运行后才可知，故
    // StartEtherCat 成功后再调一次；未运行时位数为 0 = 不知道，不报假越界）
    void CheckIoMapBounds();

    // ---- 任务调度（工程 tasks 段 / CONFIGURATION 里的 TASK 分配）----
    // 单线程协作式：基周期 = min(扫描周期, 最快任务周期)，同一拍里到期的任务按
    //（优先级降序、声明序升序）依次激活。这里没有真抢占也没有看门狗：优先级只
    // 决定"谁先算"，不保证高优先级能打断低优先级正在跑的那一段。
    void BuildSchedule(const std::vector<std::string>& segmentPous);

    // ---- IR 原生执行（IR -> C -> 本机机器码）----
    // 装载期尝试编译一次：成功就把执行入口切到机器码，失败（测试机上没有
    // C 编译器、或编译不过）就保持解释器 —— nativeReady_ 是那条分叉的唯一依据。
    // 两个执行入口都**不是**替换 interp_，而是"通过它执行"：原生产物与解释器
    // 共用同一个 IrInterpreter 实例（变量表/强制表/过程映像/IF 深度全在那边），
    // 所以"这一段原生、那一段解释"在同一次激活里也是自洽的。
    // 不接进调试路径（StDebugger 的断点/单步）是有意的：机器码里没有断点。
    bool TryBuildNative(const std::vector<std::vector<IrOp>>& segments);
    // 执行一次任务激活：原生可用走机器码，否则解释器（语义逐条一致）
    void ActivateTask(const std::vector<int>& segIds);
    // 执行一个完整扫描周期（无任务表时）：等价于 interp_.RunOneCycle()
    void RunFullCycle();

    ProjectDoc project_;
    IrInterpreter interp_;
    // ---- 执行耗时累计（两种执行形态共用同一口径）----
    // 都包住"整段执行"这一步（含周期头的映像刷新与周期尾的输出刷新），所以
    // 解释器与机器码的这两个数可以直接相减。
    // 为什么不能拿整进程耗时来比：那里面混着装载期编译、动态库装载/卸载，
    // 以及 selftest 自己每拍的全量变量快照与 JSON 输出 —— 那些跟"谁在驱动 Op"
    // 毫无关系，却比执行本身大一个量级。
    double execMs_ = 0.0;
    long long execRuns_ = 0;     // 周期/激活次数
    long long execSegRuns_ = 0;  // 段执行次数（与 irnative 的 [irnative 统计] 同义）
    // 原生后端。构造顺序在 interp_ 之后不影响使用（它不持有 interp_ 引用）。
    ladderapp::native::IrNativeRuntime native_;
    std::atomic<bool> nativeReady_{false};
    EtherCatBridge bridge_;
    NetworkManager net_{*this};   // 构造顺序：在 bridge_/interp_ 之后，先用引用
    // %I/%Q 过程映像的对面：装载期按工程 io 段构造，扫描线程只读。
    // ioSrc_ 是 ethercat 模式的从站通道（按从站号一路），virtCh_ 是虚拟通道
    //（面板/上位机/测试的出口，三种模式都建）。两者对映射板同形，所以同一张
    // 通道表在无硬件环境也能原样验证。
    std::unique_ptr<ladderapp::IoBoard> ioBoard_;
    std::map<int, std::unique_ptr<ladderapp::IoChannelSource>> ioSrc_;
    // 网络数据链接的通道源：键 = NetworkManager::kSlaveBase + 链路序号。
    // net_ 拥有通道，这里只存指针（装载期重建后重填）
    std::map<int, ladderapp::IoChannelSource*> netSrc_;
    std::map<int, ladderapp::VirtualChannels> virtCh_;
    std::string ioMode_ = "virtual";
    std::string ioModeOverride_;   // --io；空 = 跟随工程
    int ioPanelSlave_ = 0;
    // 一个 ioBit 在过程映像里的落点（装载期定址后只读）：ioBits 与 %I/%Q 统一成一条
    // 通路之后，"这个命名位到底在映像的哪一格"必须能被问出来（selftest 灌通道、
    // 上位机诊断、越界提示都用它），否则又是两处各算一遍的老毛病。
    struct IoBitSlot {
        int imageByte = -1;   // 映像起始字节（<0 = 没定到址）
        int bit = 0;          // 字节内位号 0..7（bits>1 时仅为起始位的位号）
        bool input = true;
        int slave = 0;        // 通道侧从站号
        int chanByte = 0;     // 该从站通道的字节号
        int bits = 1;         // 位宽：1 = BOOL 位通道；>1 = WORD/DWORD/REAL 等多字节字段
        // 实际占的映像字节数，按 IEC 的地址档位取整到 1/2/4。**占位与地址尺寸码必须
        // 同源**：24 位这类非标准宽度若按 (bits+7)/8 占 3 字节、却按 %I*W 取 2 字节读，
        // 就会漏读；若地址写成 %I*D 而只占 3 字节，就会读穿相邻通道。
        int bytes = 1;
    };
    std::map<std::string, IoBitSlot> ioBitSlots_;
    // ioBits 顶到映像之后的映像规模（可能大于工程 io.inputBytes/outputBytes 的配置值，
    // 多出来的字节是为"表路由不到的 ioBit"新开的）；ApplyMemoryConfig 据此定容，
    // 否则那些位会被判成越界而读 0 / 写丢弃。
    int ioImageInBytes_ = 0;
    int ioImageOutBytes_ = 0;
    int ioBitDerivedBytes_ = 0;   // ioBits 顶进映像而新开的字节数（catch-all 不计）
    // 装载期建好，此后扫描线程只改 nextDueUs（线程内私有，无竞争）
    std::vector<ScheduledTask> schedTasks_;
    // 上一次看到的运行状态：Status 任务靠"切到 RUN 的那个边沿"触发一次
    RunState lastSeenState_ = RunState::Stopped;
    // 任务控制的请求位图与状态镜像：位 i = 任务下标 i（>64 个任务不支持，装载期已拒）
    std::atomic<uint64_t> reqStop_{0}, reqStart_{0}, reqReset_{0};
    std::atomic<uint64_t> errBits_{0}, stopBits_{0};
    std::atomic<bool> scanDone_{false};
    // 扫描线程每拍开头把请求落到 schedTasks_ 上，并重算两个显示镜像
    void ApplyTaskRequests();
    // 事件任务的电平采样与上升沿判定（每个基周期一次，调用点唯一：TakeDueTasks）
    void PollEventTasks();
    int TaskIndexByName(const std::string& name) const;
    // Trace：基周期序号（每拍 +1，DoScanCycle 与 SingleCycle 共用）与锁内采样。
    // 采样必须与"这一拍已经算完"在同一个临界区里，否则会采到下一拍已经改了一半的槽。
    void SampleTraceLocked(long long nowUs);
    // 一个具名 Trace 对象的运行时状态。name 是**配置里的名字**（工程侧唯一），
    // taskIdx 是装载期解析出来的任务下标（-1 = 按基周期采）。
    struct TraceChannel {
        std::string name;
        int taskIdx = -1;        // schedTasks_ 下标；-1 = 未绑定/找不到（退回基周期）
        bool taskWarned = false; // "绑定的任务不存在"只报一次
        bool exprWarned = false; // "触发表达式求不出来"只报一次
        TraceRecorder rec;       // 配置（含绑定的任务名）以 rec.Config() 为准
    };
    TraceChannel* FindTraceChannel(const std::string& name);
    // 装载/在线修改换过任务表之后重新解析绑定（任务名 -> 下标）。找不到就退回基周期。
    void ResolveTraceTasks();
    // 绑定到某个任务的通道采样（tick = 该任务的激活次数）。
    void SampleTracesForTaskLocked(int taskIdx, long long tick, long long nowUs);
    // 单个通道：判抽点、读变量、求触发、推点。base tick 由调用方给。
    void SampleTraceChannelLocked(TraceChannel& ch, long long tick, long long nowUs);
    // 按声明类型取一个变量做曲线值：REAL/LREAL 走 GetReal（GetVar 是整数截断视图，
    // 拿它画浮点曲线会得到一条阶梯线）；读不到返回 false（调用方填 NaN）。
    bool ReadTraceVarLocked(const std::string& name, double* out);
    // BOOL 表达式求值（报警抑制与 Trace 触发共用同一套解释器与类型口径）。
    // 求不出来返回 false 并写 why；调用方决定记什么日志、按什么处理。
    bool EvalBoolExprLocked(const std::string& expr, bool& out, std::string& why);
    // 用户 FUNCTION POU 无副作用求值（在隔离 scratch 解释器上运行已展开的 IR，供 ExprEval 回调）。
    int EvalUserFunctionLocked(const std::string& name,
                               const std::vector<expreval::Value>& args,
                               expreval::Value& out, std::string& why);
    // 报警抑制表达式（Deactivation）求值：变量按 varTypes_ 的声明类型取（BOOL 不能
    // 走整数视图而丢了类型，否则 NOT 会被当成对数值取非），与监视表共用 common/ExprEval。
    // 求不出来返回 false 并只记一次诊断；调用方按"不抑制"处理。
    bool EvalAlarmSuppression(const std::string& expr, bool& suppressed);
    void DispatchAlarmNotificationLocked(const AlarmNotificationAction& na,
                                         const AlarmDef& def, const char* tr);
    std::set<std::string> deactWarned_;   // 已报过的坏抑制表达式（按原文去重）
    long long scanCycle_ = 0;
    std::vector<TraceChannel> traces_;   // 具名 Trace 对象（空 = 一个都没配）
    AlarmEngine alarms_;
    bool taskScheduled_ = false;   // false = 无任务表，整段全跑（历史行为）
    bool watchdogTrippedInCycle_ = false;  // 本拍看门狗触发 ERROR：阻止推输出与下发伺服动作
    bool fakeMode_ = false;
    bool ecatStarted_ = false;     // StartEtherCat 已运行：远程完整下载重建轴后自动重挂后端
    long long fakeActionDelayUs_ = 0;  // StartEtherCat 建后端时挂给 FakeMotionBackend
    void AttachMotionBackend();
    std::atomic<bool> loaded_{false};                 // LoadAndCompile 成功后置位
    std::vector<std::vector<std::string>> axisVars_;  // 每轴 6 个状态变量名
    std::vector<std::array<int, 6>> axisVarSlots_;    // 每轴 6 个状态变量的槽位缓存（-2=未解析）
    // MC motion 层（Task 10）：每轴一个 supervisor；后端在 StartEtherCat 后挂载
    // （selftest 不挂后端，supervisor 用内部理想剖面自行积分，位置同样推进）。
    std::vector<std::unique_ptr<motion::AxisSupervisor>> mcAxes_;
    std::unique_ptr<EtherCatMotionBackend> mcBackend_;
    std::unique_ptr<FakeMotionBackend> mcFake_;  // --fake：确定性 dt 积分后端
    std::unique_ptr<DeferredMotionBackend> mcDeferred_;

    // mutable：TaskStatusText()/ProjectSnapshot()/VarTypesSnapshot() 这些 const 只读
    // 入口也要与扫描线程互斥（在线修改在锁内换 schedTasks_/varTypes_）
    mutable std::mutex varsMtx_;  // 在线监控快照 <-> 扫描线程整周期互斥
    // 扫描外层串行锁：LoadAndCompile 与扫描线程 DoScanCycle/StopAllAxes 互斥，
    // 避免完整下载期间与正在收尾的扫描周期并发重建 project_/interp_/mcAxes_ 触发 UAF。
    mutable std::mutex scanExecMtx_;

    // 变量 IEC 类型表（LoadAndCompile 构建，此后只读；Modbus/OPC UA 服务线程读）
    std::map<std::string, std::string> varTypes_;
    // 工程 TYPE 表（与 varTypes_ 同一次装载构建；OPC UA 展开结构体符号用）
    StTypeTable types_;
    // 对外导出集（varTypes_ 按 symbols.exclude 过滤；懒算 + 脏标记）
    mutable std::map<std::string, std::string> exportTypes_;
    mutable bool exportTypesDirty_ = true;
    // 记忆区分配清单（装载期建好，此后只读；MemoryReport 读它）
    std::vector<MemAllocation> memAllocs_;
    // 装载期查出的越界条目（"POU: var @ %MW8000 超出 %M 区容量"）
    std::vector<std::string> memOverflows_;
    // 各区已用字节（装载期按声明实算，不靠运行期统计 —— 面板要看的是"占了多少"）
    long long memUsed_[MemoryConfig::kAreaCount] = {0, 0, 0, 0, 0, 0};
    // FB/FUNCTION POU 名 ->（声明基名 -> 类型名）：ST_CALL 展开时按实例前缀
    // 派生出 "实例_基名" 的类型（直接调用点才知道实例名，故在此单独登记）
    std::map<std::string, std::map<std::string, std::string>> fbVarTypes_;
    struct UserFuncEntry {
        std::string origName;
        std::vector<std::string> inputs;
        std::vector<std::string> sharedVars;
        std::string retVar;
        std::string retType;
        std::vector<IrOp> ops;
    };
    // 已展开的用户 FUNCTION 表（大写名 -> 入口），供 ExprEval 在隔离解释器上无副作用求值。
    std::map<std::string, UserFuncEntry> userFunctions_;
    std::chrono::steady_clock::time_point born_{std::chrono::steady_clock::now()};

    std::atomic<RunState> state_{RunState::Stopped};
    std::atomic<bool> quit_{false};
    std::atomic<bool> stopAxesPending_{false};  // 进入 Stopped 后由扫描线程执行全轴停止
    std::thread scanThread_;
    std::atomic<bool> scanStarted_{false};

    int cycleUsOverride_ = -1;
    mutable std::mutex logMtx_;
    // 环形缓冲用 deque：容量可配（D5，对侧 MaxEntries 可配），vector 在
    // "满了丢最旧"时是 erase(begin())，1 万条 × 4 个 string 的搬移每写一行都要付一次
    std::deque<LogEntry> logRing_;   // 运行日志环形缓冲（logMtx_ 保护）
    std::uint64_t logSeq_ = 0;       // 日志条目序号（logMtx_ 保护）
    std::size_t logCapacity_ = kDefaultLogCapacity;  // logMtx_ 保护
    // 落盘（同样只由 logMtx_ 保护）。轮转口径：<prefix>.log 写满 → 依次后移一号，
    // 超过 maxFiles 的最旧那份删掉。
    LogFileConfig logFileCfg_;
    std::ofstream logFile_;
    std::string logFilePath_;
    long long logFileBytes_ = 0;
    bool OpenLogFileLocked();                  // 调用方必须持 logMtx_
    void RotateLogFileLocked();                // 同上
    void WriteLogFileLineLocked(const std::string& line);  // 同上
    // 日志后台刷盘线程（避免扫描热路径同步 fflush / 磁盘 I/O）
    struct LogIoItem {
        std::string line;
        bool writeFile = false;
    };
    std::mutex logIoMtx_;
    std::condition_variable logIoCv_;
    std::deque<LogIoItem> logIoQueue_;
    std::thread logIoThread_;
    bool logIoStarted_ = false;
    bool logIoStop_ = false;
    void EnsureLogThreadLocked();
    void StopLogThread();
    void LogWorkerLoop();

    std::string projectPath_;              // LoadAndCompile 记录的工程路径
    std::atomic<std::uint64_t> loadGen_{0}; // 装载/在线修改代次（见 LoadGeneration）

    // ---- 启动工程与保持区 ----
    mutable std::mutex bootMtx_;           // 保护 bootDir_ 与 lastRetainSave_
    std::string bootDir_;                  // 空 = 用 BootProject::DefaultDir()
    std::string bootProjectText_;          // 最近一次装载/下载的工程源码
    // 报警历史落盘的串行化：扫描线程（周期尾）与设备服务线程（确认后）都会
    // Flush，不能各自同时截走 pending 再各开一次文件；也不参与 varsMtx_ 嵌套。
    std::mutex alarmHistMtx_;
    // 后台低优先级持久化线程（承载周期 RETAIN/PERSISTENT 落盘与扫描尾报警历史写盘）
    struct PersistJob {
        bool saveRetain = false;
        std::map<std::string, IrValue> retainSnap;
        bool savePersistent = false;
        std::map<std::string, IrValue> persistentSnap;
        std::vector<AlarmEvent> alarmEvents;
    };
    std::mutex persistMtx_;
    std::condition_variable persistCv_;
    std::deque<PersistJob> persistQueue_;
    std::thread persistThread_;
    bool persistStarted_ = false;
    bool persistStop_ = false;
    void EnsurePersistThreadLocked();
    void StopPersistThread();
    void PersistWorkerLoop();
    void FlushAlarmHistoryEvents(std::vector<AlarmEvent> pending);
    std::atomic<bool> retainPersist_{false};       // 掉电保存开关（powerFailSave != RAM）
    std::atomic<long long> retainPersistPeriodMs_{5000};
    std::chrono::steady_clock::time_point lastRetainSave_{};
    // 热启动基准：装载期（初值落地之后、扫描开始之前）拍下的全部槽值。
    // 热复位恢复其中的非 RETAIN 项（RETAIN 保留现值）。
    std::map<std::string, IrValue> coldValues_;
    // 冷启动基准：工程声明表里的**声明初值**（带值形态：INT/REAL/STRING）。
    // 为什么不能拿 coldValues_ 当冷启动基准：RETAIN 变量在装载期是"保留现值"
    // （InitVar 对已有槽直接跳过），于是那份快照里的 RETAIN 项是上一版的旧值。
    // 冷复位要的是"刚下载完"的状态，基准只能是声明初值本身。
    std::map<std::string, IrValue> declInit_;

    // ---- 诊断缓冲区 ----
    mutable std::mutex diagMtx_;
    std::vector<DiagEntry> diags_;         // 环形（kDiagCapacity），旧的在前
    std::uint64_t diagSeq_ = 0;
    static constexpr std::size_t kDiagCapacity = 500;
    std::atomic<bool> stopOnSystemError_{false};
    std::atomic<bool> stopOnConfigError_{false};
    std::chrono::steady_clock::time_point lastOverrunLog_{};

    mutable std::mutex observerMtx_;
    std::vector<std::string> nativeIncludeDirs_;
    LogObserver logObserver_;
    DiagObserver diagObserver_;
    StateObserver stateObserver_;
};

} // namespace rt
} // namespace ladderapp
