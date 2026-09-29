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
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "ladderapp/common/IoBoard.hpp"
#include "ladderapp/iec/IlEngine.hpp"  // IlContext（SFC 的 IL 动作体与 IL POU 共用声明表）
#include "ladderapp/common/ProjectDoc.hpp"

#include "EtherCatBridge.h"
#include "ladderapp/irvm/IrInterpreter.h"
#include "NetworkDriver.h"

namespace ladderapp {
namespace rt {

enum class RunState { Stopped, Running, Paused };
const char* StateName(RunState s);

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
    bool inError = false;       // 看门狗超时后不再被激活
    bool stopped = false;       // 操作员/程序 t.STOP() 过：跑完当前激活后不再激活
    bool single = false;        // SINGLE 任务（事件触发）：不按时间到期，只看 pending
    bool pending = false;       // START() 已请求、等待下一次激活（消费后清）
    // 看门狗线：显式配置优先，其次 2×自身周期；两者都没有（每拍都跑且没配
    // watchdogUs）由调用方拿基周期来兜。
    long long WatchdogLimit() const {
        if (watchdogUs > 0) return watchdogUs;
        return intervalUs > 0 ? 2 * intervalUs : 0;
    }
};

// 一次激活的记账：填 lastUs/maxUs，超过看门狗线就把任务转入 ERROR 并返回 true。
// 单线程协作式调度抢不下来，所以这是**事后判**：拦不住正在跑的这一拍，只保证
// 下一拍不再激活。独立成函数是为了让单测能确定性地喂耗时，不必靠真实计时器。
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
    int LoadAndCompile(const std::string& path);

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
    void SetFakeActionDelayUs(long long us) { bridge_.FakeSetActionDelayUs(us); }

    // ---- I/O 绑定：过程映像的"对面"由工程 io 段配置（见 ProjectDoc 的 IoConfig）----
    //   virtual  = 内存虚拟通道顶替现场总线：控制台/上位机/测试都能直接预置输入、
    //              回读输出，整条"程序 → 映像 → 板"通路无需硬件即可断言
    //   ethercat = 经 bridge 的 GetIO/SetIO 打到真实从站（idx = 字节*8 + 位，LSB 在前）
    //   off      = 不接板：%I 不从外灌、%Q 不外推，直接寻址只在解释器内部自洽
    // 面板（控制台 0-9）始终操作虚拟通道；mode 不是 virtual 时它已经不是映像的对面，
    // 按键不改变现场 —— 加载日志与 i 命令会写明，不假装顶替了硬件。
    // 编址约定：%I 的第 n 字节 ↔ 所路由从站通道的第 n 个输入字节（有映射表时按表）。
    ladderapp::VirtualChannels& Io();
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
    //   START = 撤销 STOP；对 SINGLE 任务（事件触发）= 触发一次，被调度选中即消费；
    //   RESET = 清掉看门狗/故障留下的 ERROR；对 SINGLE 任务连未消费的触发一起撤。
    // RESET 只复位任务状态，**不动它的变量**：本项目是一张按名字共享的平坦槽表，
    // "复位某任务的实例变量"会牵动别的 POU，要等每实例作用域落地才谈得上。
    bool StopTask(const std::string& name);
    bool StartTask(const std::string& name);
    bool ResetTask(const std::string& name);
    // 一行摘要（控制台 t 命令与状态栏共用同一口径）：名字/周期/优先级/段数/状态
    std::string TaskStatusText() const;
    // 工程只读访问（供控制台交互等获取 ioBits 配置）
    const ProjectDoc& Project() const { return project_; }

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
    bool Loaded() const { return loaded_; }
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
    // 运行日志环形缓冲（上位机 GetLog 服务用）：返回最新 maxN 条，旧的在前
    std::vector<std::string> RecentLog(std::size_t maxN);
    // 变量值快照（带值形态 Int/Real/Str）：与 VarsSnapshot 同锁同语义，只是
    // 不把浮点/字符串压成整数视图 —— Modbus 读寄存器、OPC UA 读节点需要真实形态
    std::map<std::string, IrValue> VarValues();
    // 变量 IEC 类型表（名 -> 规范大写类型名；未登记的名字不在表里）。加载期由
    // IO 位 / 轴状态变量 / 全局与 POU 声明表 / ST 声明表 / LD 符号汇总，
    // 供 Modbus 地址表与 OPC UA 节点判定 BOOL（进线圈区）与数据类型
    const std::map<std::string, std::string>& VarTypes() const { return varTypes_; }
    // 引擎运行时长（ms，构造起算）：Modbus 输入寄存器 / OPC UA 状态节点共用口径
    std::uint64_t UptimeMs() const;
    // 装载工程路径（LoadAndCompile 记录；未装载为空串）
    const std::string& ProjectPath() const { return projectPath_; }

    // ---- 网络组态驱动（Modbus RTU/TCP、Melsec、EtherNet/IP、自由协议）----
    // 装载期按工程 network 段起停；过程数据经 NetDevChannels 进 %I/%Q 映像。
    const NetworkManager& Net() const { return net_; }
    NetworkManager& Net() { return net_; }
    // 网卡枚举透传（bridge 未 Init 时也可用；缺 WinPcap 时转错误信息）
    bool ListAdapters(std::vector<std::string>& out, std::string& err) {
        return bridge_.ListAdapters(out, err);
    }
    // 写运行日志（同时打印 stderr 并进入环形缓冲，供 DeviceServer GetLog 读取）
    void Log(const std::string& msg);

private:
    // IL 声明表（"这个名字是什么类型"）：POU 自己的变量 + 工程可见变量 + 只有名字的
    // 补充项（实例状态名、IO 位等），按小写名去重、先到先得。
    // **IL POU 与 SFC 的 IL 动作体共用这一份**：两处各拼一次的话，同一个名字在两种
    // 宿主里可能拿到不同类型（本项目的历史账：编辑器与运行时各拼一份外部变量表，
    // 漂移过一次），表现就是"变量表里明明有的名字，IL 里说不认识"。
    IlContext BuildIlContext(const PouDoc* pou, const StTypeTable& types,
                             const std::vector<StPouSignature>& catalog,
                             const std::vector<std::string>& extraNames) const;

    void ScanLoop();
    // nowUs = 相对扫描起点的时刻（μs），任务到期判定用它
    void DoScanCycle(long long nowUs);
    void InjectFeedback();
    // 动作派发：在**变量锁之外**调用（DoScanCycle 锁内只取出队列）。
    // bridge 的 Move/JogS/Home 是同步往返、单次数十 ms 起，留在临界区里会把
    // UI 的 VarsSnapshot 与上位机读写一起冻住。
    void ExecuteActions(const std::vector<ServoAction>& actions);
    void WriteOutputs();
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
    void RunScheduledCycle(long long nowUs);

    ProjectDoc project_;
    IrInterpreter interp_;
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
    // 装载期建好，此后扫描线程只改 nextDueUs（线程内私有，无竞争）
    std::vector<ScheduledTask> schedTasks_;
    // 任务控制的请求位图与状态镜像：位 i = 任务下标 i（>64 个任务不支持，装载期已拒）
    std::atomic<uint64_t> reqStop_{0}, reqStart_{0}, reqReset_{0};
    std::atomic<uint64_t> errBits_{0}, stopBits_{0};
    std::atomic<bool> scanDone_{false};
    // 扫描线程每拍开头把请求落到 schedTasks_ 上，并重算两个显示镜像
    void ApplyTaskRequests();
    int TaskIndexByName(const std::string& name) const;
    bool taskScheduled_ = false;   // false = 无任务表，整段全跑（历史行为）
    bool fakeMode_ = false;
    bool loaded_ = false;                             // LoadAndCompile 成功后置位
    std::vector<std::vector<std::string>> axisVars_;  // 每轴 6 个状态变量名

    std::mutex varsMtx_;  // 在线监控快照 <-> 扫描线程整周期互斥

    // 变量 IEC 类型表（LoadAndCompile 构建，此后只读；Modbus/OPC UA 服务线程读）
    std::map<std::string, std::string> varTypes_;
    // 记忆区分配清单（装载期建好，此后只读；MemoryReport 读它）
    std::vector<MemAllocation> memAllocs_;
    // 装载期查出的越界条目（"POU: var @ %MW8000 超出 %M 区容量"）
    std::vector<std::string> memOverflows_;
    // 各区已用字节（装载期按声明实算，不靠运行期统计 —— 面板要看的是"占了多少"）
    long long memUsed_[MemoryConfig::kAreaCount] = {0, 0, 0, 0, 0, 0};
    // FB/FUNCTION POU 名 ->（声明基名 -> 类型名）：ST_CALL 展开时按实例前缀
    // 派生出 "实例_基名" 的类型（直接调用点才知道实例名，故在此单独登记）
    std::map<std::string, std::map<std::string, std::string>> fbVarTypes_;
    std::chrono::steady_clock::time_point born_{std::chrono::steady_clock::now()};

    std::atomic<RunState> state_{RunState::Stopped};
    std::atomic<bool> quit_{false};
    std::atomic<bool> stopAxesPending_{false};  // 进入 Stopped 后由扫描线程执行全轴停止
    std::thread scanThread_;
    bool scanStarted_ = false;

    int cycleUsOverride_ = -1;
    std::mutex logMtx_;
    std::vector<std::string> logRing_;     // 运行日志环形缓冲（logMtx_ 保护）
    static constexpr std::size_t kLogCapacity = 500;
    std::string projectPath_;              // LoadAndCompile 记录的工程路径
    std::chrono::steady_clock::time_point lastOverrunLog_{};
};

} // namespace rt
} // namespace ladderapp
