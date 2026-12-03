#pragma once
// irvm 模块：IR 解释器（纯 C++17，无 Qt/EtherCAT）。
// 语义忠实移植 third_party/ladder/simulate.cpp 的 Simulate::SimulateIntCode。
// 从 runtime 抽出为独立静态库：runtime（EtherCAT 运行时进程）与 editor
//（内嵌仿真调试）共用；调试接口供编辑器 ST 调试器使用。
#include <cstdint>
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "ladderapp/common/DirectAddr.hpp"
#include "ladderapp/common/IoBoard.hpp"
#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {
namespace rt {

enum class ServoKind { Move = 105, Home = 106, Enable = 107, Jog = 108, Stop = 109 };

// 一次伺服动作（由 105-109 Op 产生，槽位值在同周期 SERVO_PARAM 暂存后读取）
struct ServoAction {
    ServoKind kind = ServoKind::Move;
    int axis = 0;                 // IR literal = 轴号（0 基，对应 ethercat.axes 下标）
    long long position = 0;       // SP_POS
    long long speed = 0;          // SP_SPEED
    long long acc = 0;            // SP_ACC
    long long dec = 0;            // SP_DEC
    bool absMove = false;         // SP_ABS（非零为真），缺省 false
    bool enable = false;          // SP_ENABLE（非零为真），缺省 false
};

// ---- MC 运动命令（FR-6/FR-7；OP_MC_STAGE_*/OP_MC_CMD 的运行期载荷）----
// 解释器不解释命令语义：按 stengine 产码约定把整型/浮点实参槽搬到 iargs/rargs
//（槽号锚点见 IrModel.hpp 的 kMcArg*/kMcRArg*），整包投给运动宿主；仲裁/状态机/
// 单位换算全在 motion 层。轴组位置向量由解释器从 LREAL 数组槽读出后随包携带，
// 宿主不需要回调解释器。
// 命令子码枚举的唯一事实源在 common/IrModel.hpp（stengine 产码也引用它）。
using McCmdKind = ladderapp::ir::McCmdKind;

struct McCommand {
    int kind = 0;                        // McCmdKind
    std::vector<long long> iargs;        // kMcArg* 锚点的整型参数（稀疏槽号→稠密向量）
    std::vector<double> rargs;           // kMcRArg* 锚点的浮点参数（工程单位）
    std::vector<double> vector;          // 轴组位置向量（解释器已从数组槽读出）
    std::string vectorBase;              // 向量源数组基名（诊断用，可为空）
    std::string resultI;                 // 立即整数结果槽（SDO_RB 等；空=无返回）
    std::string resultR;                 // 立即浮点结果槽（SDO_R 等；空=无返回）

    long long I(size_t slot, long long fallback = 0) const {
        return slot < iargs.size() ? iargs[slot] : fallback;
    }
    double R(size_t slot, double fallback = 0.0) const {
        return slot < rargs.size() ? rargs[slot] : fallback;
    }
};

// 宿主对命令的立即应答：errorCode 0=成功（码表在 motion 层 ErrorID 定义，Task 5）；
// iv/rv 在命令带立即结果槽（SDO 读/忙闲位）时写回。周期反馈不走这里，走 getI/getR。
struct McResult {
    unsigned int errorCode = 0;
    long long iv = 0;
    double rv = 0.0;
};

// 运动宿主（FR-7，仿 SetTaskControl 回调模式）：三个回调均可空。
// command —— 命令沉槽（runtime/编辑器把它接到 motion 管理层；未注册/为空时
//            命令安全丢弃、计数并告警一次，解释器不崩溃）；
// getI/getR —— 周期反馈（位置/速度/错误码/状态字/探针锁存/命令状态…），
//            selector 由 stengine 内建 __MC_GET_I/R 的第二个实参编译进 IR literal；
//            未注册时读取返回 0 并告警一次。
struct MotionHost {
    std::function<McResult(const McCommand&)> command;
    std::function<long long(int axis, int selector)> getI;
    std::function<double(int axis, int selector)> getR;
};

// IR 解释器。
// - 变量表为 std::unordered_map<std::string, IrValue>：整数槽承载位/整型/TIME
// （非零为真），浮点槽承载 REAL/LREAL；访问不存在的槽自动创建为 0（整数形态）。
// - 每段 op 数组独立解释（[0]=梯形图 IR，ST_CALL 已由 StLink::ExpandStCalls
//   在加载期按实例前缀内联展开；其后为各 ST PROGRAM 编译产物，
//   FUNCTION_BLOCK/FUNCTION 不作独立执行段）；
//   JMP(111-113) literal 为段内目标 Op 绝对下标（0 基）。
// - IF 组(50-59) 用显式扫描 + ifDepth_ 计数处理（原 IfConditionTrue/False 的
//   递归语义合并进主循环），使断点暂停不跨越递归帧、恢复可精确续跑。
// - 位名 "a.b"：simulate 的 Op 执行路径没有 GetNameAndBit 处理（仅 UI 显示用），
//   故位名整体作为位变量名使用，不拆分。
class IrInterpreter {
public:
    ~IrInterpreter();  // 回收扩展文件操作族未关闭的句柄
    using WarnSink = std::function<void(const std::string&)>;
    // 断点位置：段下标 + 段内 Op 下标（均 0 基）。源码行 -> Op 的映射由调用方
    // 完成（StLink::ExpandStCalls 的 outLines/outLinePous 提供 FB 体行号数据）。
    using BpLoc = std::pair<int, int>;

    void SetWarnSink(WarnSink sink);
    void SetSegments(std::vector<std::vector<IrOp>> segments);

    // ---- 原生代码执行支持（irnative 模块用；不影响既有解释执行路径）----
    // 执行本段 [from, to) 区间的 Op，返回停止位置的 pc：
    //   == to  —— 区间被完整执行
    //   其它   —— 本段提前终止（故障 / END_OF_PROGRAM / 裸 ELSE·END_IF / 断点），
    //             调用方应停止本段原生执行。
    // 区间内**不得含控制流 Op**（IF 组 / ELSE / END_IF / JMP / 段尾）—— 这一约束
    // 由 IrCWriter 在生成期保证，所以返回值不会表示"跳出区间"。
    // 实现与 RunSegmentFrom 共用同一循环体（只是多一个上界），不存在第二份语义。
    int RunOpRange(int segIdx, int from, int to);

    // IF 嵌套深度的读写。它是跨段、跨周期保持的成员状态，生成的机器码必须能
    // 拿到它，才能精确复刻 ELSE/END_IF 的"裸边界"判定（<= 0 即停段）。
    int IfDepth() const { return ifDepth_; }
    void SetIfDepth(int d) { ifDepth_ = d; }

    // 段数与段内原始 Op（irnative 的 eval_if 要按 (seg, pc) 取回 IrOp）
    std::size_t SegmentCount() const { return segments_.size(); }
    const std::vector<IrOp>& SegmentOps(int seg) const;
    // 条件 Op 求值：服务 OP_IF_STR_EQUALS(172) / OP_IF_STR_LESS(173)。
    // 这两个 Op 属于 IF 组（参与 ifDepth_ 计数与 ELSE/END_IF 配对），因此必须
    // 留在原生控制流里；但条件是字符串比较，没法用数值回调表达 —— 于是原生
    // 代码把"条件真假"回调到这里，同用 GetStr，与解释器一份实现。
    bool EvalIfCondition(int seg, int pc);

    // 一次激活的前置清理（与 RunActivation 开头逐条一致），供原生执行门面
    // 在同一次激活里混合"原生段"与"解释段"时复用。
    void BeginActivation();
    // 执行单个段（与 RunActivation 循环体逐条一致：局部 pc、不 FlushOutputs）。
    void RunSegmentOnce(int seg);
    // 运行期告警（供原生代码复刻 WarnOnce 的去重语义）：与解释器自身的告警
    // 共用同一张去重表 —— 同一处告警不会因为执行形态不同而重复或消失。
    void RaiseWarn(int opcode, const std::string& msg);
    // 运行期故障（供原生代码复刻 Fault 语义：告警并清空 enoStack_）。
    void RaiseFault(int opcode, const std::string& msg);
    // 完整下载新工程时清理旧工程残留：清直接地址别名/缓存、VAR_ACCESS 别名、强制表、
    // 打开文件、段控制态及非 PERSISTENT 旧槽位（保留 PERSISTENT 变量值）。
    void ResetForNewProject();
    // 原生代码已经吞掉了一次对被强制槽的写入，这里补上"按名字限频告警"。
    // 转调 ForcedBlocks —— 它对被强制的名字做的正是判定 + 限频告警，
    // 生成代码与解释器于是共享同一份告警去重表，不会各报一次或都不报。
    void NoteForcedWrite(const std::string& name);
    // 变量位读写。与解释器内部的 ReadVarBit/WriteVarBit 是同一个实现
    // （内联转调），公开出来只是给原生代码的回调用 —— 位操作在"直接寻址
    // 单元落在字节映像里、普通变量落在 int64 槽里"这两条路径上分叉，
    // 这个判断只有解释器知道，生成代码不该也无法自己复刻。
    bool GetVarBitValue(const std::string& name, long long bit) { return ReadVarBit(name, bit); }
    void SetVarBitValue(const std::string& name, long long bit, bool on) {
        WriteVarBit(name, bit, on);
    }

    // 执行一个完整扫描周期：从段 0 到段尾依序跑完，无暂停。
    // 仅扫描线程调用（selftest 为单线程直调）。
    void RunOneCycle();

    // 一次**任务激活**：按给定顺序跑完这些段（同一个段可以出现在多个任务里，按
    // 调用次数执行）。多任务调度器用它把"哪个程序在哪个周期里跑"交给任务表，
    // 而不是让解释器自己按段序全跑一遍。
    // 不动过程映像：输入在基周期头采一次、输出在基周期末推一次，所以同一基周期内
    // 多个任务读到的是同一份输入快照（否则两个任务的输出会互相看到对方没算完的值）。
    // 命中断点时返回 true 并停在断点前（运行期不设断点，这条只服务调试器复用同一段
    // 执行代码）。
    bool RunActivation(const std::vector<int>& segIds);

    // ---- 调试接口（单线程使用；暂停点 Vars() 即变量快照）----
    // 设置/清除断点（可随时调用，含暂停期间）。
    void SetBreakpoints(std::vector<BpLoc> bps);
    void ClearBreakpoints();
    // 撤掉"停在断点上"这个状态，但**不**动恢复豁免（resumeSkip_）与执行位置。
    // Continue 用它：继续之后状态查询不能回一个已经作废的暂停位置 —— state 已经是
    // run 却答 paused=true/seg/pc，上位机会把旧位置画成"当前暂停点"。
    // 继续之后的下一拍由扫描线程 CycleStart 开新周期：清了豁免，所以同一条断点
    // 还会再停（断点属于程序）；想越过它用单步 —— 单步不重开周期，豁免生效。
    void ClearPause() { paused_ = false; }

    // 开始新调试周期：清参数暂存、执行位置复位 (0,0)、清暂停态。
    void CycleStart();

    // 从当前执行位置继续：命中断点返回 true（停在断点 Op 执行前，
    // CurrentSeg/CurrentPc 给出位置）；本周期全部段执行完返回 false
    //（再跑下一周期需先 CycleStart）。
    bool RunUntilPause();

    bool Paused() const { return paused_; }
    int CurrentSeg() const { return curSeg_; }
    int CurrentPc() const { return curPc_; }

    // 变量表访问。整数视图 GetVar/SetVar 保持历史语义（自动创建为 0、位变量非零为真）；
    // 浮点槽只由 OP_F* 变体经 GetReal/SetReal 读写，两者不做隐式互转。
    // **例外**：名字是合法直接地址（%I*/%Q*/%M*）时，读写穿过下面的字节映像而不是
    // vars_ 里的一个 int64 槽 —— 于是 %MW0 与 %MB0/%MX0.3 是同一块内存的不同视图
    //（IEC 的本意；按名字建槽会分裂成三个互不相干的变量）。
    long long GetVar(const std::string& name);
    void SetVar(const std::string& name, long long v);
    void SetVarCached(int& cachedSlot, const std::string& name, long long v) {
        FastSetVar(cachedSlot, name, v);
    }
    double GetReal(const std::string& name);
    void SetReal(const std::string& name, double v);
    // 字符串槽：aux 为 IrModel.hpp 的 PackStrAux(容量, 宽标记)；超长按 IEC 语义截断
    // 且不报错。窄串（STRING/CHAR）按字节截，宽串（WSTRING/WCHAR）按码点截。
    std::string GetStr(const std::string& name);
    void SetStr(const std::string& name, const std::string& v, long long aux);
    // 槽表只读遍历。取代了旧的 `const unordered_map& Vars()`：存储层从 map
    // 换成"槽数组 + 名字索引"之后，那个引用没法再零成本给出。它的生产调用者
    // 是 0（只有测试用 `.count(name)` 探存在性），所以这里给三个更直白的接口。
    std::size_t VarSlotCount() const { return slotVals_.size(); }
    const std::string& VarSlotName(std::size_t slot) const {
        // 越界给空串而不是越界读：irnative 的回调按槽号取名字，槽号来自本对象
        // 的分配结果，正常不会越界；但这是公开接口，让它在错用时返回空串
        //（表现为查不到变量）比读越界内存可控。
        static const std::string kEmpty;
        return slot < slotNames_.size() ? slotNames_[slot] : kEmpty;
    }
    const IrValue& VarSlotValue(std::size_t slot) const { return slotVals_[slot]; }

    // ---- 原生代码的槽表访问（irnative 用）----
    // 生成的机器码按 `SlotData() + 槽号 × SlotStride()` 直接寻址数值区。
    // 用法约定（宿主侧 IrNativeRuntime 负责落实）：
    //   1. 装载期把编译期用到的变量名逐个交给 SlotIndexOf() 换出槽号，
    //      于是"机器码里的槽号"与"运行期存储的槽号"是同一套；
    //   2. 每次回调（含桥）返回前刷新 LadderHost::slotBase = SlotData()，
    //      因为槽表可能在回调里扩容、让旧基址失效。
    const IrValue* SlotData() const { return slotVals_.empty() ? nullptr : slotVals_.data(); }
    IrValue* SlotData() { return slotVals_.empty() ? nullptr : slotVals_.data(); }
    static constexpr std::size_t SlotStride() { return sizeof(IrValue); }
    // 按名字取槽号，不存在则建（与 GetVar 的"读即建 0"同口径）
    int SlotIndexOf(const std::string& name) { return SlotOf(name); }

    // 不能直连槽数组的变量名（irnative 装载期问它）：地址形态的名字（%MW0）、
    // 登记的 AT 定位名、以及 VAR_ACCESS 访问名。
    // 共同点是"同一个存储单元有多个句柄" —— %MW0 与 %MB0 是同一格、AT 名与它
    // 定位的目标是同一格、访问名与目标变量是同一槽。数组下标是一对一的，
    // 表达不了这种关系，所以这些名字的访问必须留在宿主回调上。
    // 非 const：DirectView 会顺带填地址解析缓存。
    std::vector<std::string> IndirectVarNames();
    // 变量是否存在（含 I/O 映像里的直接寻址单元）。监视表/上位机写入的门禁必须用
    // 它：只看 vars_ 会把 %MW0 这类当成"幽灵变量"跳过，读侧则整个从表里消失。
    bool KnownVar(const std::string& name);
    // ---- 强制（IEC 61131-5 资源管理服务的 force_variable / release_variable）----
    // 一张"目标槽名 -> 强制值"的表。判定点唯一：凡落到存储的写入（SetVar/SetReal/
    // SetStr，以及几条直写 vars_ 的整槽拷贝）都先问 ForcedBlocks(name)，命中就吞掉
    // 这次写并**按名字限频告警一次**。于是
    //   · 程序自己的赋值改不动它（每拍重算也一样）；
    //   · 周期头的输入注入改不动它 —— 这才是"强制一个输入点"能顶住现场信号的原因；
    //   · 上位机写值也改不动它：要改值得先撤强制（CODESYS 同口径）。
    // SetForce 先写穿一次再登记，所以当前拍就能看到值。撤除后**不主动恢复**：下一拍
    // 的输入注入/程序执行自然把值带回来，运行期不留"影子值"要维护。
    // 形态判据按槽位现状：直接寻址单元一律整数；REAL/LREAL 槽收整数（IEC 加宽）与
    // 浮点；整型/位串槽不收浮点（那是截断）；字符串槽只收字符串（容量由调用方截好）。
    // slotForm：宿主按**声明类型**给出的权威形态（'r'=REAL/LREAL、's'=STRING/WSTRING、
    // 0=按槽位现状判定）。为什么要外部给：一个还没被程序写过浮点的 REAL 变量，槽位
    // 形态仍是整数，只看形态会把 12.5 的强制值判成"形态不符"（与 SetValues 的
    // "分流按声明类型而不是槽位形态"是同一处修正）。
    // strAux：字符串槽的容量/宽窄（PackStrAux），0 = 不截断。
    bool SetForce(const std::string& name, const IrValue& v, std::string& why,
                  long long strAux = 0, char slotForm = 0);
    bool ReleaseForce(const std::string& name);
    std::size_t ReleaseAllForces();
    bool IsForced(const std::string& name);
    // 强制表回读（按名排序）：上位机/监视表用它把"这一格是被强制的"显示出来
    std::map<std::string, IrValue> Forces() const { return forced_; }

    // 整数视图快照（vars_ + 本项目触及过的直接寻址单元）
    std::map<std::string, long long> IntSnapshot();
    // 带值形态的快照（同上，直接寻址单元按整数形态给出）
    std::map<std::string, IrValue> ValueSnapshot();

    // ---- 直接寻址的 I/O 映像（%I 输入 / %Q 输出 / %M 内部存储，各区独立编址）----
    // 默认每区 kImageBytes 字节。**定容**（SetAreaLimit）之后，越界访问不再静默扩容，
    // 而是拒绝并计一次越界（OverflowCount/OverflowHits）—— 定容前"越界自动扩容"是
    // 为了让未定容的工程照跑，定容后要的是可报告的地址故障（CODESYS 划区的意义）。
    static constexpr size_t kImageBytes = 1024;
    void SetImageSize(DirectArea area, size_t bytes);
    // 各区容量上限（0 = 不限，保持旧的自动扩容语义；装载期按 MemoryConfig 设定）
    void SetAreaLimit(DirectArea area, size_t bytes);
    size_t AreaLimit(DirectArea area) const;
    // 定容后该访问是否越界（装载期预检用：让"装载失败"发生在装载期而非跑到才炸）
    bool WouldOverflow(DirectArea area, size_t firstByte, size_t count) const;
    size_t ImageSize(DirectArea area) const;
    const unsigned char* ImageData(DirectArea area) const;
    // 越界统计：计数 + 最近一次越界的地址原文（供装载日志/在线诊断指名道姓）
    size_t OverflowCount() const { return overflowCount_; }
    const std::string& LastOverflow() const { return lastOverflow_; }
    void ClearOverflow() { overflowCount_ = 0; lastOverflow_.clear(); }
    // 映像整体装载/取回（设备层批量绑定用；不改变地址语义）
    void LoadImage(DirectArea area, const unsigned char* data, size_t bytes);
    void StoreImage(DirectArea area, unsigned char* out, size_t bytes) const;

    // ---- I/O 板绑定（虚拟板先行，物理以后只换实现）----
    // 绑上以后每个扫描周期都是标准的"过程映像"节奏：周期头把板上输入灌进 %I 映像，
    // 周期尾把 %Q 映像推回板。这样 %I/%Q 才有"对面"，程序写的 %QX0.0 不再只是
    // 一个自说自话的格子。不绑（nullptr）时映像仍是纯语言层存储，行为与绑之前一致。
    void BindIoBoard(IoBoard* board);
    IoBoard* BoundIoBoard() const { return ioBoard_; }
    void RefreshInputs();   // 板 → %I（随后按强制表把被强制的输入格写回强制值）
    void FlushOutputs();    // %Q → 板
    // 名字是否是直接地址（解析结果有缓存，按名字判一次）
    bool IsDirectName(const std::string& name);
    // 装载期登记 `x AT %MW0` 这类定位变量：名字本身不是地址形态，但它必须与同一格
    // 的其它写法（裸 %MW0、别名 b AT %MB0）落在同一个存储单元上。不登记的话，AT 名
    // 走 vars_ 槽、裸地址走映像，一次写入两边看不见 —— 静默分裂成两个变量。
    void BindDirectAddress(const std::string& varName, const std::string& addrText);

    // ---- VAR_ACCESS 的访问名（配置层给变量起的另一个句柄）----
    // 与 BindDirectAddress 同一类机制：那边把 "x" 引到 %MW0 这一格，这边把 "MyBool"
    // 引到 "A.c1" 这一格。目标必须是**已解析好的槽名或直接地址文本**，且自身不是别名
    // （BindAlias 拒掉这种链式绑定，于是解析永远只需一跳，不会绕环）。
    // readOnly = 标准里的 READ_ONLY 方向：按访问名写要被告警并忽略，目标本身照常可写
    //（"只读"是这条访问的property，不是那个变量的property）。
    void BindAlias(const std::string& alias, const std::string& target, bool readOnly);
    // 访问名 -> 目标槽名；不是别名时返回空串
    std::string AliasTarget(const std::string& name) const;
    bool IsReadOnlyAlias(const std::string& name) const;
    // 全部访问名（监视表补行用）
    const std::vector<std::string>& AliasNames() const { return aliasOrder_; }

    // ---- VAR RETAIN 支持 ----
    // 装载期把 RETAIN 段里的变量名登记进来；随后的变量初始化对"已在表里"的
    // RETAIN 变量跳过，值就跨重载保留了（IEC 的 RETAIN 语义：断电/重启后保持）。
    // ---- 逻辑时钟（标准库定时器/计数器的时间源）----
    // 每个扫描周期头推进 cycleUs，所以它量的是"过了多少个周期"，不是墙上时间：
    // selftest、调试器单步、无硬件仿真里 TON 都能确定性复现。宿主在装载期把工程
    // 的周期（或基周期）告给它；不调用就是 1ms（与 ethercat.cycleUs 缺省一致）。
    void SetCycleTimeUs(long long us) { cycleUs_ = us > 0 ? us : 1000; }
    // 任务控制服务的宿主回调（OP_TASK_CTL）：name1 = 任务名，aux = 0 STOP /
    // 1 START / 2 RESET，返回是否成功。没装回调 = 这个执行环境不驱动调度器
    //（编辑器仿真是这种），那 t.STOP() 按**故障**处理，不静默当 no-op。
    void SetTaskControl(std::function<bool(const std::string&, int)> cb);
    long long TimeMs() const { return timeNs_ / 1000000; }

    // 清掉告警去重表（上位机"复位告警"入口）。
    // WarnOnce 按 Op 号**永久**去重：同一处故障在进程生命周期内只报一次。跑几个月的
    // 设备上，第一次除零报过之后再发生同类故障就再也不报了 —— 现场因此漏掉过故障。
    // 清除之后同码故障会重新告警（宿主侧的诊断缓冲区另行合并计数，不会刷屏）。
    void ClearWarnHistory();

    void SetRetainVars(std::vector<std::string> names);
    bool IsRetain(const std::string& name) const;
    // ---- VAR PERSISTENT（IEC 61131-3 第 3 版）----
    // 走的是与 RETAIN 同一条"已有值就跳过初始化"的机制，但**冷复位不清**：
    // RETAIN 在冷复位时归声明初值，PERSISTENT 要活到宿主显式删除保持数据为止。
    // 因此名单独立登记 —— 混进 RETAIN 名单会让冷复位把该留的量一起清掉。
    // 落盘由宿主负责（RuntimeEngine::SaveBootPersistent），解释器只认名单。
    void SetPersistentVars(std::vector<std::string> names);
    bool IsPersistent(const std::string& name) const;
    // 装载期初始化：RETAIN 变量已有值则跳过（运行期写入请用 SetVar）
    void InitVar(const std::string& name, long long v);
    // 扩展文件操作的安全根目录（空 = 允许当前进程工作目录及合法绝对/相对路径，但一律禁止 '..' 路径穿越；
    // 非空 = 所有 OP_FILE_* / OP_DIR_* 路径必须落在该根目录内）。
    void SetFileRoot(std::string rootDir) { fileRoot_ = std::move(rootDir); }
    const std::string& FileRoot() const { return fileRoot_; }

    // 变量是否已存在（RETAIN 判定用；不建槽）
    bool HasVar(const std::string& name) const { return slotIds_.count(name) > 0; }

    // 取走本周期累积的伺服动作队列
    std::vector<ServoAction> TakeActions();

    // ---- MC 运动宿主（FR-7）----
    // 注册/替换运动宿主（传默认构造的 MotionHost 即摘除）。runtime 与编辑器仿真
    // 各接各的 motion 管理层；不接时 MC 命令丢弃（计数 + 告警一次）、反馈读 0。
    void SetMotionHost(MotionHost host);
    // 取走本周期累积的 MC 命令（与 TakeActions 同生命周期：每周期取、取后清空）
    std::vector<McCommand> TakeMcActions();
    // 未注册命令宿主时被丢弃的命令累计数（诊断/测试用）
    std::size_t McCommandsDropped() const { return mcDropped_; }

private:
    // 执行段 segIdx 从 pc 起到断点/段尾/结构边界（裸 ELSE/END_IF/未知 Op）。
    // 命中断点时置 paused_ 并停在断点 Op 前（pc 即 curPc_ 引用）。
    // pcLimit：执行上界（不含）。解释执行传默认的 INT_MAX；原生代码的桥用它
    // 把"只跑这一段区间"表达出来，从而复用同一份循环体而不是另写一遍。
    void RunSegmentFrom(int segIdx, int& pc, int pcLimit = 0x7FFFFFFF);
    // IF 条件成立/不成立的分支处理（原 IfConditionTrue/False 非递归化）：
    // IfTrue 进真体（ifDepth_++，主循环 pc++ 越过 IF Op）；
    // IfFalse 前扫到同级 ELSE（进 else 体）或同级 END_IF（越过）。
    void IfTrue(int& pc);
    void IfFalse(const std::vector<IrOp>& ops, int& pc, int n);
    void IfFalseFast(const std::vector<IrOp>& ops, int& pc, int n, int jumpTarget);
    void DoServoAction(const IrOp& a);
    // MC 原语：STAGE 暂存（260/261）、命令打包投递（262）、反馈读取（263/264）
    void DoMcStage(const IrOp& a, bool realStage);
    void DoMcCommand(const IrOp& a);
    void DoMcGet(const IrOp& a, bool realGet);
    bool Bit(const std::string& name);
    void SetBit(const std::string& name, bool on);
    // "变量 name 的第 bit 位"读写。name 是直接寻址单元时，这一位在字节映像里，
    // 不是 int64 槽的第 bit 位：梯形图元件把 "%QX0.3" 拆成 (名字 "%QX0", 位号 3)
    // 交给 OP_*_VARIABLE_BIT 一族，而 ST 把 "%QX0.3" 当整体键名 —— 两边必须落到
    // 同一格，否则同一个物理点在两种语言下是两个互不相干的东西。
    bool ReadVarBit(const std::string& name, long long bit);
    void WriteVarBit(const std::string& name, long long bit, bool on);
    bool HasBreakpoint(int seg, int pc) const;
    // 指针槽编号：变量名 ↔ 整数编号（指针值 = 编号 + 1，0 = NULL）
    int SlotOf(const std::string& name);
    void WarnOnce(int op, const std::string& msg);
    // 强制表判定：命中返回 true，并（该名字第一次）告警一句"写入被强制表忽略"。
    // name 必须是**解析过别名之后**的槽名，所以每条写入路径都在自己 resolve 完
    // 别名、落到存储之前调它。
    bool ForcedBlocks(const std::string& name);
    // 周期头灌完 %I 之后按强制表回写：映像刷新是整体搬运，不走 SetVar 的闸门，
    // 而命名 ioBits 已并入映像 —— 不补这一步，强制就顶不住输入注入。
    void ReapplyForcedInputs();
    // 访问名 -> 目标槽名（非别名返回原名）；readOnly 通过出参带回
    std::string ForceSlot(const std::string& name, bool* readOnly) const;
    // 运行期故障的统一出口：告警一次 + 把调用链上的 ENO 全部置 0
    void Fault(int op, const std::string& msg);
    // 段边界复位：IF 嵌套深度与 ENO 栈都是**段内**状态。段以 LD 的 RET/段尾截断等
    // 形态提前结束时，ifDepth_ 会净残留，下一段的"裸 ELSE/END_IF 停段"判据就此偏移；
    // 残留在 ENO 栈上的名字会让下一次故障把别的调用链的 ENO 写 0。
    void ResetSegmentControlState();
    // 直接地址读写：命中映像返回 true（值经 v 进出），否则 false 走 vars_ 老路
    bool ReadDirect(const std::string& name, long long* v);
    bool WriteDirect(const std::string& name, long long v);
    // 名字的地址视图（地址形态或登记的 AT 别名），非地址返回 nullptr
    const DirectAddr* DirectView(const std::string& name);
    std::vector<unsigned char>& Image(DirectArea area);
    const std::vector<unsigned char>& Image(DirectArea area) const;

    std::vector<std::string> retains_;   // VAR RETAIN 名单（排序后二分查）
    std::vector<std::string> persistents_;   // VAR PERSISTENT 名单（同上，语义更"长寿"）
    long long cycleUs_ = 1000;           // 逻辑时钟的推进步长
    long long timeNs_ = 0;               // 累计逻辑时间（ns）
    // ---- 变量存储：槽数组 + 名字索引 ----
    // 值只存在 slotVals_ 一处；拿到一个变量的值，必须先经 slotIds_ 把名字换成
    // 槽号。为什么不直接用 unordered_map<string, IrValue>：irnative 生成的
    // 机器码要按**槽号**直接读写数值，槽号得在装载期就定死；而 map 的键没有
    // 稳定下标可以交给编译产物。两者共用同一套编号 —— 指针槽也用这一套
    //（指针值 = 槽号 + 1，0 留给 NULL），于是"取地址"与"编址"不再各算各的。
    // 槽号从 0 起、只增不减，与旧 vars_ 的"从不 erase/clear"一致。
    // 容器必须是**连续**的 vector 而不是 deque：生成代码按 `基址 + 槽号×步长`
    // 直接寻址，deque 的分块布局没有这个性质。代价是扩容会使旧基址失效 ——
    // 协议是"宿主在每次回调返回前把最新基址写回 LadderHost"，生成代码每次
    // 访问都重新读基址、从不缓存（见 irnative 的 SLOT 宏）。
    // 本函数（VarRef）返回的引用同样只在下次可能扩容的调用前有效。
    std::vector<IrValue> slotVals_;  // 槽号 -> 值
    // 直接寻址字节映像（下标：I=0、Q=1、M=2），以及名字 -> 解码结果的缓存
    //（缓存里同时存"不是直接地址"的否定结论，一个名字只解析一次）
    std::vector<unsigned char> image_[3];
    // 各区容量上限（下标同 image_：I=0、Q=1、M=2）。0 = 不限，按需扩容。
    // 装载期由 MemoryConfig 定容；定容后越界被拒绝并计数，不再无声吃掉内存。
    size_t areaLimit_[3] = {0, 0, 0};
    size_t overflowCount_ = 0;      // 越界访问累计次数（定容后才有意义）
    std::string lastOverflow_;      // 最近一次越界的地址原文，装载日志/在线诊断用
    std::unordered_map<std::string, DirectAddr> dirCache_;
    // 定位变量的"名字 → 地址"登记（装载期，来自 StCompileResult.addrOf）
    std::unordered_map<std::string, DirectAddr> dirAliases_;
    // VAR_ACCESS 的别名表：访问名 -> 目标槽名/直接地址；readOnly 集合单独记，
    // 因为"只读"是这条访问的属性（同一个变量可以有只读访问名也有可写原名）
    struct AliasInfo { std::string target; bool readOnly = false; };
    std::unordered_map<std::string, AliasInfo> aliases_;
    std::vector<std::string> aliasOrder_;   // 登记顺序（快照按它补行）
    // 强制表：键是**目标槽名**（别名已解析），所以同一个变量的不同访问名共享一行。
    std::map<std::string, IrValue> forced_;
    std::unordered_map<std::string, bool> forceWarned_;  // 吞写入的告警去重
    // I/O 板（不拥有生命周期；nullptr = 未绑定，映像只做语言层存储）
    IoBoard* ioBoard_ = nullptr;
    // 变量名 <-> 槽号的双向索引（所有变量都在这套编号里，不只是被取地址的）。
    // slotVals_ 的下标就是这里的槽号。
    std::unordered_map<std::string, int> slotIds_;   // 变量名 -> 槽编号
    std::vector<std::string> slotNames_;             // 槽编号 -> 变量名
    // 名字 -> 值（唯一入口）。所有访问器与"整槽拷贝"都必须走它，
    // 否则就会绕过 slotVals_ 变成一份谁也看不见的野值。
    // init 只在**首次建槽**时生效：读路径靠它把槽的初始形态定对（读 REAL
    // 建 Real 形态、读字符串建 Str 形态），否则一个还没被写过的 REAL 变量
    // 会以整型形态出生，监视表就会把它显示成整数 0。
    IrValue& VarRef(const std::string& name, const IrValue& init);
    // 槽上的"被强制"标志与强制表的同步。flags 是 forced_ 的缓存（唯一真相
    // 仍是那张表），漏同步就会出现"解释器吞写入、机器码不吞"这类两条执行
    // 路径给出不同结果的情形。直接地址不参与（它走 %I/%Q/%M 映像，不在槽
    // 数组里）。
    void SyncSlotForced(const std::string& slot, bool forced);
    std::unordered_map<long long, std::string> staging_;  // SERVO_PARAM 暂存: 槽位 -> 变量名
    std::vector<ServoAction> actions_;
    // MC 运动宿主与命令队列（与 actions_ 同生命周期；暂存在命令发出后清空）
    MotionHost motionHost_;
    std::vector<McCommand> mcActions_;
    std::map<long long, long long> mcStI_;  // 参数槽号 → 整型实参
    std::map<long long, double> mcStR_;     // 参数槽号 → 浮点实参
    std::size_t mcDropped_ = 0;             // 未注册命令宿主时丢弃计数
    std::vector<std::vector<IrOp>> segments_;
    WarnSink warn_;
    std::unordered_map<int, bool> warnedOps_;
    // 调用上下文栈（见 OP_ENO_PUSH）：StLink 在每段展开体两端 push/pop
    std::vector<std::string> enoStack_;
    // 任务控制服务的宿主回调（空 = 本执行环境不驱动调度器，OP_TASK_CTL 按故障处理）
    std::function<bool(const std::string&, int)> taskCtl_;
    std::string elemName_;  // OP_ELEM_* 名字缓冲（每次访问由 OP_ELEM_BASE 重置）
    // 扩展文件操作族的句柄表：FB 只是 ST 包装，真正的 FILE* 生命周期由解释器承载。
    // 句柄 1 基（0 = 打开失败），装载/复位时清空、未关闭的流随析构回收。
    std::map<long long, FILE*> fileTable_;
    long long fileNextHandle_ = 1;
    std::string fileRoot_;  // 可选文件操作工作根目录（空=仅禁 '..' 穿越）
    // 按句柄变量名取 FILE*（0/未知句柄给 nullptr）
    FILE* FileByHandle(const std::string& handleVar);
    void CloseAllFiles();
    bool ResolveSafeFilePath(const std::string& raw, std::string& outPath,
                             std::string& reason) const;

    // 指令级槽位与分支跳转预解析缓存（s1/s2/s3: -2 = 未解析，-1 = 间接/别名/直接地址，>= 0 = slotVals_ 直连下标；
    // jumpTarget: IF 条件为假时跳到的同级 ELSE/END_IF，或 ELSE 跳到的同级 END_IF，未闭合为段尾 n，非分支为 -1）
    struct OpSlotCache {
        int s1 = -2;
        int s2 = -2;
        int s3 = -2;
        int jumpTarget = -1;
        int ifDepth = 0;  // 进入该指令时词法上的 IF 嵌套深度（OP_JMP 跳转时还原 ifDepth_）
    };
    std::vector<std::vector<OpSlotCache>> opSlots_;
    bool opSlotsDirty_ = true;
    void ResetOpSlotCache();
    long long FastGetVar(int& cachedSlot, const std::string& name);
    void FastSetVar(int& cachedSlot, const std::string& name, long long v);
    double FastGetReal(int& cachedSlot, const std::string& name);
    void FastSetReal(int& cachedSlot, const std::string& name, double v);
    // RAND 的伪随机状态（xorshift64*，固定种子 → 确定性序列，自测/仿真可复现）
    unsigned long long rng_ = 0x243F6A8885A308D3ULL;

    // 调试状态
    std::vector<BpLoc> breakpoints_;
    bool paused_ = false;
    int curSeg_ = 0, curPc_ = 0;
    BpLoc resumeSkip_{-1, -1};  // 恢复豁免：跨过上次命中的断点 Op（仅一次）
    int ifDepth_ = 0;           // 正在执行的 IF 体嵌套深度（区分体边界与裸 ELSE/END_IF）
};

} // namespace rt
} // namespace ladderapp
