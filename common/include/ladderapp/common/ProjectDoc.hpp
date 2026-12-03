#pragma once
// common 模块：IEC 61131-3 工程文件（.ldproj）读写、POU 对象模型。
// format 6：每台设备一套上下文 —— 未激活设备在文件里带自己的应用表（全部是程序快照）
// 与 I/O 组态（io/ethercat/network/memory/localHsio）；活动设备仍用根字段，任何时刻
// 只有一份可写的活文档。
// format 5：设备树对象化 —— 设备表可多台（一台活动设备 = 下载目标）、应用可多个
// （一台装载、其余存程序快照）；设备描述来自设备存储库（见 DeviceRepository.hpp）。
// format 4：ethercat 增轴缩放/轴组/凸轮表；format 3：POU 化多语言工程 —— POUs
// （PROGRAM/FUNCTION_BLOCK/FUNCTION × LD/ST/IL/FBD/SFC）+ 全局变量 + 任务配置 +
// EtherCAT 配置；LD 为正式 POU 语言（可建多个梯形图 PROGRAM）。
// format 2 兼容读取（顶层 ladder + st 文本数组）→ 顶层 ladder 迁移为首个
// "Main" LD POU + ST 文本映射为 ST POU。
// 纯 C++17，仅依赖 STL + nlohmann/json（无 Qt —— UI 与实现分离）。
#include <cstddef>   // std::size_t（报警存储容量换算）
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "ladderapp/common/DeviceRepository.hpp"  // DeviceTypeInfo / DeviceTypes()
#include "ladderapp/common/IoBoard.hpp"   // IoMapEntry：映射条目与运行期共用一份定义
#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/common/LibraryVersion.hpp"   // LibraryDep：库依赖（见其头注释）

namespace ladderapp {

// ---- IEC 61131-3 POU 类型与语言 ----
// Interface（OOP M2）：接口 = 方法签名集合。它是**一等工程对象**（设备树里有自己的
// 条目、能打开编辑），但语言固定为 ST（源文本 INTERFACE … END_INTERFACE），不产码、
// 不能被实例化也不能被调用 —— 只给 FUNCTION_BLOCK 的 IMPLEMENTS 当编译期契约。
enum class PouKind { Program, FunctionBlock, Function, Interface };
const char* PouKindName(PouKind k);                    // PROGRAM/FUNCTION_BLOCK/FUNCTION/INTERFACE
bool PouKindFromName(const std::string& s, PouKind& out);  // 大小写不敏感

// IEC 61131-3 五种编程语言（LD 为正式 POU 语言，可创建多个梯形图 PROGRAM）
// + Ir：IR 级库 POU（库管理器导出/导入的"不可调试"形态）。体是**保存期编译好的
// IR**（ir 字段），没有 text/fbd/sfc/ladder 任何源码形态；接口仍在 vars 声明表
// （cls 列），所以调用侧的签名/内联展开与普通 POU 完全同一套。PROGRAM 不进库，
// 该语言只应出现在 FUNCTION_BLOCK/FUNCTION 上。
enum class PouLanguage { Ld, St, Il, Fbd, Sfc, Ir, Cfc };
const char* PouLangName(PouLanguage l);                // "ld"/"st"/"il"/"fbd"/"sfc"
bool PouLangFromName(const std::string& s, PouLanguage& out);

// 变量声明。cls: VAR / INPUT / OUTPUT / IN_OUT / TEMP / EXTERNAL / GLOBAL
// （ST 声明表亦用 VAR_INPUT 等完整关键字）。数值统一以 int64 存储（与 IR
// 解释器一致），type 保留 IEC 声明类型名用于 UI/校验：
// BOOL BYTE WORD DWORD SINT USINT INT UINT DINT UDINT TIME
// initText：初值原文本（ST 声明表用，可表达 FALSE / 'abc' / Mode#OFF 等
// 非数值初值）；为空时以 init 数值为准。
//
// 下面六个字段对齐 CODESYS 声明表的列，全部有文本形态（见 StDecl.hpp 的
// 规范形式）：address 是 IEC 的 AT %MW100 直接地址；retain/constant 是段
// 限定符；access 是网络公开性（""/默认、"public"、"private"）；comment 是
// 行尾 (* *) 注释；attrs 是"特性"列（如 %I*.8 之类的地址特性串）。
struct VarDecl {
    std::string name;
    std::string type = "INT";
    std::string cls = "VAR";
    long long init = 0;
    std::string initText;
    std::string address;                 // "AT %MW8000" 里的 "%MW8000"
    bool        retain = false;
    bool        persistent = false;      // IEC 第 3 版：掉电保持 + 跨下载/冷复位保留
    bool        constant = false;
    std::string access;                  // ""=默认 / "public" / "private"
    std::string comment;
    std::string attrs;                   // 特性列，逗号分隔
};

// ---- POU 子对象（CODESYS"添加对象"：动作 / 方法 / 属性 / 转移）----
// 仅 PROGRAM / FUNCTION_BLOCK 可携带；FUNCTION 不可。子对象名宿主内唯一，
// 编译时展平为 "<宿主名>_<子对象名>" 的全局可调用名。
enum class PouMemberKind { Action, Method, Property, Transition };
const char* PouMemberKindName(PouMemberKind k);                 // action/method/property/transition
bool PouMemberKindFromName(const std::string& s, PouMemberKind& out);  // 大小写不敏感

// 属性访问器（Get / Set）：各自独立语言与实现体；Set 固定一个与属性同类型
// 的输入 Value。实现体按 language 存放，结构与 PouDoc 的语言分支一致。
struct PropertyAccessor {
    bool present = false;
    PouLanguage language = PouLanguage::St;
    std::string text;
    nlohmann::json fbd = nlohmann::json::object();
    nlohmann::json sfc = nlohmann::json::object();
    nlohmann::json ladder = nlohmann::json::object();
    IrProgram ir;
    // CFC 体（追加在最后，理由同 PouDoc::cfc）
    nlohmann::json cfc = nlohmann::json::object();
};

// 一个 POU 子对象：
//   动作（Action）：无形参，实现体共享宿主全部变量；
//   方法（Method）：形参 + 可选返回值 + ABSTRACT/FINAL/OVERRIDE；ST 方法的声明
//                   在实现源 text 内，非 ST 方法的形参放 vars；
//   属性（Property）：类型 propType + getter/setter 两个访问器（可只有 getter）；
//   转移（Transition）：BOOL 条件实现体，可被宿主 SFC 图按名引用。
struct PouMemberDoc {
    std::string name;
    PouMemberKind kind = PouMemberKind::Action;
    PouLanguage language = PouLanguage::St;
    std::vector<VarDecl> vars;      // 非 ST 方法的形参表
    // 实现体（按 language 存放，同 PouDoc）
    std::string text;               // ST/IL 源（只存体，头由模型生成）
    nlohmann::json fbd = nlohmann::json::object();
    nlohmann::json sfc = nlohmann::json::object();
    nlohmann::json ladder = nlohmann::json::object();
    IrProgram ir;
    // 方法专用
    std::string returnType;         // "" = 无返回值
    bool isAbstract = false;
    bool isFinal = false;
    bool isOverride = false;
    // 属性专用
    std::string propType = "INT";
    PropertyAccessor getter;
    PropertyAccessor setter;
    // CFC 体（追加在最后，理由同 PouDoc::cfc）
    nlohmann::json cfc = nlohmann::json::object();
};

// 一个 POU：kind × language 的组合；正文按语言存放：
//   ST/IL -> text；FBD -> fbd（ieccore::FbdModel 序列化）；SFC -> sfc（SfcModel）；
//   LD -> ladder（ladder 库 Circuit JSON）+ ir（CompileLadderToIR 编译产物，
//   保存期重编；运行时按 POU 取 ir.ops 组执行段）；
//   Ir -> ir（随库导入的编译产物，无源码；运行时与 LD 同样直接取 ir.ops）。
struct PouDoc {
    std::string name;
    PouKind kind = PouKind::Program;
    PouLanguage language = PouLanguage::St;
    std::vector<VarDecl> vars;   // IL/FBD/SFC POU 的声明表（ST 在源码内声明）
    std::string text;            // ST/IL 源码
    nlohmann::json fbd = nlohmann::json::object();
    nlohmann::json sfc = nlohmann::json::object();
    nlohmann::json ladder = nlohmann::json::object();  // LD POU：梯形图源 JSON
    IrProgram ir;                // LD POU：编译产物（保存期重编）
    // 分组（文件夹）路径："Motion/Drives"；"" = 根目录。**纯组织信息**：POU 名
    // 仍全局唯一，调用/引用都不带前缀（同 CODESYS 的 POU 文件夹）。
    std::string group;
    // POU 子对象（动作/方法/属性/转移；CODESYS"添加对象"）。放在最后保持
    // 既有位置初始化列表（name/kind/language/.../group）照旧可用。
    std::vector<PouMemberDoc> members;
    // CFC 体（ieccore::CfcGraph 的序列化）。**追加在最后**：上面的字段被位置式
    // 初始化列表用到，插在中间会让既有的 PouDoc{…} 全部错位而不报错。
    nlohmann::json cfc = nlohmann::json::object();
};

// 子对象展平名：<宿主名>_<子对象名>（编译/冲突判定共用同一规则）
std::string FlatMemberName(const std::string& owner, const std::string& member);
// 在宿主 POU 中按名查找子对象（不存在返回 nullptr）
const PouMemberDoc* FindMember(const PouDoc& pou, const std::string& name);
PouMemberDoc* FindMember(PouDoc& pou, const std::string& name);

// ---- POU 子对象合成（供编译收集；CODESYS"添加对象"的四类成员）----
// 成员在编译期变形成普通 FUNCTION POU：动作/属性 Get/Set/方法/转移 全部按
// "<宿主名>_<成员名>[_Get/_Set]" 展平，体内宿主变量经 selfVar/StLink 折回
// "<实例>_<成员>" 槽；PROGRAM 宿主没有实例（空前缀，折回裸名）。
struct SyntheticPou {
    std::string owner;                 // 宿主 POU 名
    std::string member;                // 成员名
    std::string accessor;              // 属性："Get"/"Set"；其余为 ""
    PouMemberKind memberKind = PouMemberKind::Action;
    bool programOwner = false;         // 宿主是 PROGRAM（空实例前缀）
    bool declarationOnly = false;      // 抽象方法：只有接口、没有体
    std::string returnType;            // FUNCTION 返回类型（""=无返回值）
    PouDoc pou;                        // 合成 FUNCTION POU（名=展平名）
};

struct MemberSynthesis {
    std::vector<SyntheticPou> items;
    std::vector<std::string> errors;   // 结构化错误（重名/展平冲突/非法组合）
};

// 属性访问器展平名："<宿主>_<属性>_Get/Set"
std::string AccessorFlatName(const std::string& owner, const std::string& prop,
                             const std::string& accessor);

struct ProjectDoc;   // 定义在本文件后段（529 行）：上面这条声明先用前向声明

// 把工程里全部 POU 子对象合成为可编译 FUNCTION 条目。纯模型推导（不编译、
// 不依赖 stengine），editor 与 runtime 共用同一入口。
MemberSynthesis SynthesizeMemberPous(const ProjectDoc& doc);

// 为非 ST（IL/FBD/LD）成员体首补"宿主类初值块"：等价 ST 路径 CompileMember
// 内 EmitClassInits 的产物（同一个 __self_st_init_<宿主> 守卫），否则只调图形
// 方法、从不调 FB 本体的用法拿不到宿主变量的声明初值。
void PrependOwnerInitBlock(std::vector<IrOp>& body, const std::string& owner,
                           const std::vector<VarDecl>& ownerVars);

// 任务类型（对齐 CODESYS 任务配置的五种）。**数值落盘**，一旦发布不得重排 ——
// 旧工程 JSON 存的就是这个数，重排会把"事件任务"静默读成"自由运行"。
enum class TaskType : int {
    Cyclic = 0,         // 按 intervalUs 周期到期（0 = 跟随 ethercat.cycleUs）
    Freewheeling = 1,   // 自由运行：每个基周期都跑一次，排在所有到期任务之后
    Event = 2,          // 事件：eventVar 的上升沿触发一次
    ExternalEvent = 3,  // 外部事件：由任务服务触发（ST 的 t.START()），即旧的 single
    Status = 4,         // 状态：应用状态切到 RUN 时触发一次（初始化用）
};
// 落盘名（小写）："cyclic" / "freewheeling" / "event" / "external" / "status"
const char* TaskTypeName(TaskType t);
// 解析落盘名（大小写不敏感）。未知名字返回 false —— 由调用方点名报错，不静默落默认。
bool TaskTypeFromName(const std::string& s, TaskType& out);

// 任务：按 type 决定何时激活，激活时依序执行 pous 中的 PROGRAM；
// priority 只决定同一拍内谁先跑（单线程协作式，没有真抢占）。
struct TaskConfig {
    std::string name = "MainTask";
    int intervalUs = 0;
    int priority = 0;
    std::vector<std::string> pous;
    // 看门狗：单次激活耗时超过它就转入 ERROR、不再被激活。0 = 取 2×intervalUs
    //（与本轮之前那条限频告警同一根线，区别是现在真的会停）。放在 pous 之后是
    // 为了让既有的 {"名字", 周期, 优先级, {"段"}} 位置初始化照旧可用。
    int watchdogUs = 0;
    // 任务类型。旧字段 single（bool）已并入本字段：读盘时 single=true 等价于
    // ExternalEvent。之所以不留一个并行的 bool，是因为"两个字段说同一件事"
    // 迟早会分叉（改了一个忘了另一个），这里只认 type 一个事实源。
    TaskType type = TaskType::Cyclic;
    // Event 类型的触发变量（BOOL，上升沿触发）。空 = 配置无效，装载期点名。
    std::string eventVar;
    // 看门狗使能。false = 只记耗时、不判超时（对侧 Task 配置的 Enable 勾选框）。
    bool watchdogEnable = true;
    // 看门狗灵敏度：连续超时多少次才真正转入 ERROR（1 = 第一次就转）。
    // 对侧的 Sensitivity 语义未反编译取证，这里取"连续超时次数"这个能说清的读法。
    int watchdogSensitivity = 1;
    // 启动时自动运行（默认 true；false = 冷启动/装载后处于停止态，需 t.START() 或操作员启动）。
    bool autoStart = true;

    bool IsExternalEvent() const { return type == TaskType::ExternalEvent; }
};

// 库参数（CODESYS Parameter List）：库声明的可由消费工程覆写的全局常量参数。
struct LibraryParam {
    std::string name;
    std::string type = "DINT";
    long long defaultValue = 0;
    long long value = 0;            // 工程侧生效值（缺省等于 defaultValue）
    std::string description;
};

// 工程引用的库（.ldlib，见 LibraryDoc.hpp）。导入采用 CODESYS 的"导入"语义：
// 库内容拷贝进工程（pous/stTypes），ref 只为库管理器展示与"删除库/更新库"提供
// 来源台账 —— 编译与运行期链路零改动。
struct LibraryRef {
    std::string name;                   // 库名（工程内唯一键）
    std::string version;
    std::string vendor;
    std::string file;                   // 来源 .ldlib 路径
    std::string constraint;             // 版本约束（"" = 任意；见 LibraryVersion.hpp）
    std::vector<LibraryDep> dependencies;  // 该库声明依赖的库（导入时校验、展示用）
    std::vector<std::string> pous;      // 从该库导入的 POU 名
    std::vector<std::string> types;     // 从该库导入的 TYPE 名
    std::vector<std::string> globals;   // 从该库导入的全局变量名
    std::vector<LibraryParam> params;   // 库参数及工程覆写值（CODESYS Parameter List）
};

struct AxisHomeParam { int method = 1; unsigned speedSwitch = 1000, speedZero = 100, acc = 1000; };
// 轴组态。countsPerUnitNum/Den = 工程单位 -> 脉冲计数的缩放：
//   counts = round(units * Num / Den)，速度 counts/s、加速度 counts/s² 同理；
//   反馈反向换算 units = counts * Den / Num。两者都必须为正（装载期校验）。
struct AxisConfig {
    std::string name = "AX0";
    int slave = 1;
    int mode = 1;
    AxisHomeParam home;
    long long countsPerUnitNum = 1;
    long long countsPerUnitDen = 1;
    std::string unit = "pulse";   // 工程单位名（mm/度…，展示用）
};
// 命名 IO 通道配置：idx 是**位偏移**（字节*8 + 位，LSB 在前），与桥的
// GetIO/SetIO 编号一致。bits 是这条通道占用的**位宽**（1..32）：
//   * bits == 1：位变量（BOOL），传统语义；老工程读回来就是 1。
//   * bits > 1：整型过程数据（BYTE/WORD/DWORD，如模拟量、编码器值），按
//     idx 起、bits 位宽作为一个整型槽绑定到过程映像 —— 此前不管 ESI 报多宽都
//     只当 1 位用，16/32 位通道的高位用户根本取不到。
struct IoBitConfig {
    std::string name;
    int slave = 0;
    int idx = 0;
    bool input = true;
    int bits = 1;   // 位宽；1 = BOOL 位通道（默认，老工程兼容）
};  // dir: in/out
// 轴组：成员为 0 基轴号（对应 ethercat.axes 下标），1..8 个且组内不重复。
struct AxisGroupConfig { std::string name = "G0"; std::vector<int> axes; };
// 凸轮表一个点对（主/从位置，工程单位 LREAL；主轴序列必须严格单调、至少 2 点）
struct CamPoint { double master = 0.0; double slave = 0.0; };
struct CamTableConfig {
    std::string name = "C0";
    bool periodic = false;
    std::vector<CamPoint> points;
};

// ---- 过程映像 ↔ I/O 板的可配置绑定 ----
// 一条映射 = "映像里连续的 count 个字节 ←→ 某从站 IO 流里从 slaveByte 起的同样长度"。
// 条目类型与运行期同一份（common/IoBoard.hpp），不在这里重复定义。
struct IoConfig {
    std::string mode = "virtual";
    int inputBytes = 16;
    int outputBytes = 16;
    std::vector<IoMapEntry> map;

    // 映像字节上限：0 表示"该方向不接板"，上限 4096 字节（32768 个数字量点，
    // 已远超本机 EtherCAT 组态的常见规模；再大就是分布式 IO 的寻址问题了）
    static constexpr int kBytesMax = 4096;

    // 三种模式的唯一口径：工程文件（LoadIo）、命令行 --io、运行时装载期都问这里，
    // 免得加一个模式要改三处、漏一处就出现"工程能存但运行时装不上"。
    static bool IsMode(const std::string& m) { return m == "virtual" || m == "ethercat" || m == "off"; }
    static const char* ModesText() { return "virtual / ethercat / off"; }

    bool Linear() const { return map.empty(); }
    // 查一个映像字节属于哪个从站的哪个字节；返回 false = 该字节未绑定。
    // 空表按直线 1:1；写了表就以表为准。
    bool Resolve(bool input, int imageByte, int* slave, int* slaveByte) const;
};

// ---- 记忆区划分（对齐 CODESYS 的"编译 → 记忆区"视图）----
// runtime 的存储按区切开，每区有**容量上限**（字节）与**已用字节**：程序块(代码)、
// 数据(非保持变量)、掉电保持(RETAIN)、%M(中间标记)、%I(输入映像)、%Q(输出映像)。
// 容量是"划给这一区多少"，已用是"程序实际占了多少"，剩下的即可用 —— 与图示里
// 每个区的「总容量 / 已用 / 可用 / 使用率」四个数一一对应。
//
// 为什么要有上限：原先 %I/%Q/%M 映像是 vector 按需增长的（越界自动扩容），
// 没有边界就没有"地址越界"这个错误，程序写 %MW999999 也只会静默吃到内存。
// 定容之后越界访问是可报告的装载期/运行期故障，而不是无声的资源黑洞。
// 每区容量 >= 声明实际用量才允许装载，否则 LoadAndCompile 报越界（错误码 6）。
struct MemoryConfig {
    long long programBytes = 262144;  // 程序块：编译产物（每段 IR 指令折算）
    long long dataBytes     = 65536;   // 数据：非 RETAIN 的普通变量槽
    long long retainBytes   = 8192;    // 掉电保持：VAR RETAIN 变量槽
    long long memBytes      = 4096;    // %M 区：直接寻址中间位/字
    long long inputBytes    = 1024;    // %I 区：输入过程映像
    long long outputBytes   = 1024;    // %Q 区：输出过程映像

    // 各区容量上限（防手滑把某区设成 GB 级，那是分布式寻址而非本机 PLC 的问题）
    static constexpr long long kBytesMax = 64LL * 1024 * 1024;

    // 区标识（与 CODESYS 页签一致：程序/数据/掉电保持/%M/%I/%Q）
    enum Area : int { Program = 0, Data = 1, Retain = 2, Mem = 3, Input = 4, Output = 5, kAreaCount = 6 };
    static const char* AreaName(Area a);
    static const char* AreaUnit() { return "B"; }

    long long Bytes(Area a) const;
    // 取某区容量（越界/非法 a 返回 0；调用方按 a<kAreaCount 自负）
    long long& Mutable(Area a);
};

// 一条"已分配"的记录，供图示右下的表逐行列出：
// 地址 | POU | 变量 | 类型 | 地址范围 | 状态
// 与 CODESYS 表同构，但**取自装载期实际登记的符号**，不是让用户手填的清单。
struct MemAllocation {
    std::string address;    // 规范地址原文（%MW0 / %MX1.3）
    std::string pou;        // 归属 POU 名（全局变量为空）
    std::string var;        // 变量名
    std::string type;       // IEC 类型名
    long long firstByte = 0;
    long long lastByte = 0;
    std::string status;     // 已用 / 空闲 / 越界
};

// 一个区的用量汇总（图示左侧每张卡片）
struct MemAreaUsage {
    int area = 0;                 // MemoryConfig::Area
    long long totalBytes = 0;     // 总容量
    long long usedBytes = 0;      // 已用
    long long freeBytes = 0;      // 可用
    int percent = 0;              // 使用率（0..100，整数；总量 0 时为 0）
};

// 记忆区总览：分区卡片 + 逐条分配清单（runtime 汇总，编辑器只读展示）
struct MemUsageReport {
    std::vector<MemAreaUsage> areas;          // 固定 6 项，顺序 = MemoryConfig::Area
    std::vector<MemAllocation> allocations;   // 全部分配记录（按区 + 地址排序）
    bool overflow = false;                    // 有越界项（装载期已拒绝，此处为运行期新增）
    nlohmann::json ToJson() const;
};

// ESI（EtherCAT Slave Information）一条记录 = 链路上一台从站（耦合器/IO 模块/伺服）。
// 运行时 v1 不消费（主站侧只按 (从站号, 位偏移) 取 IO），这里承载的是**网络组态的
// 可视化拓扑**：数组顺序 = 链路顺序，站号 = 链路位置（1 基，自动分配，与 CODESYS
// 的自动站号一致），轴 / IO 位通过 slave 号引用它。
struct EsiDeviceRef {
    int slave = 1;         // 站号 = 链路位置（1 基；插入/删除/上下移后由 Renumber 重编）
    std::string name;      // 设备名（如 "EL1008 8Ch. Dig. Input"）
    std::string type;      // 型号（如 "EL1008"）
    std::string vendor;    // 厂商（设备目录分组用；ESO 未声明时给 "其他"）
    std::string kind;      // 类别（coupler/di/do/io/ai/ao/drive/other，见 EcatKindOf）
    unsigned productCode = 0;   // ESI <ProductCode>（0 = 未声明/内置目录条目）
    std::string revisionNo;     // ESI <RevisionNo>
    std::string file;      // 来源 ESI 文件路径（内置设备目录条目为空）
};

// 从站类别：kind 为空时按型号推断（EK*/BK* 耦合器、EL1/2/3/4xxx 数字量/模拟量…）
const char* InferEcatKind(const std::string& type, const std::string& name);
const char* EcatKindOf(const EsiDeviceRef& s);
bool IsEcatKindName(const std::string& kind);
const char* EcatKindLabel(const std::string& kind);   // 中文短标签（树/画布徽标用）

struct EtherCatConfig {
    int cycleUs = 1000;
    std::vector<AxisConfig> axes;
    std::vector<IoBitConfig> ioBits;
    std::vector<EsiDeviceRef> esiDevices;
    std::vector<AxisGroupConfig> groups;       // MC_* 轴组
    std::vector<CamTableConfig> camTables;     // MC_CamTableSelect 凸轮表
};

// 站号重编：数组顺序 = 链路位置，站号按 1..N 重排。插入/删除/上下移之后必须调用，
// 否则轴/IO 位上的站号会指到别的设备（与 CODESYS 同一套自动站号语义）。
void RenumberEtherCatSlaves(EtherCatConfig& ec);

// EtherCatConfig 装载期校验：缩放为正、轴/组/表命名合法且互不冲突、组轴号在范围
// 内 1..8 不重复、凸轮表 >=2 点且主轴严格单调。合法返回 true。
bool ValidateEtherCatConfig(const EtherCatConfig& ec, std::string& err);

// ---- 网络组态（CODESYS  Device 下的"网络组态"）：把所有通信连接都摆到明面上 ----
// 一个端口可以同时开多种协议（CODESYS 就是端口下的复选框，例如网口同时跑
// Modbus TCP 主站与从站）。protocols 存协议名（名单见下面的 Is*Protocol）。
// 端口本身（几个串口/几个网口）随控制器型号固定：本工程固定 2 串口 + 2 网口。
// 默认端口矩阵：COM0(RS232) + COM1(RS485) + 网口A/网口B（控制器型号固定）
struct EthernetPortConfig;
inline std::vector<struct SerialPortConfig> DefaultSerialPorts();
inline std::vector<struct EthernetPortConfig> DefaultEthernetPorts();
struct SerialPortConfig {
    std::string id = "COM0";              // COM0 / COM1
    std::string type = "RS232";           // RS232 / RS485
    std::vector<std::string> protocols;   // modbus_master / modbus_slave / free
    int baud = 115200;
    int parity = 0;                       // 0=偶 1=奇 2=无（与 Modbus RTU 惯例一致）
    int dataBits = 8;
    int stopBits = 1;
    int unitId = 1;                       // Modbus RTU 从站地址 / 主站对端地址
    int responseTimeoutMs = 500;
    int interFrameDelayMs = 10;

    bool Has(const std::string& p) const;
};

inline std::vector<SerialPortConfig> DefaultSerialPorts()
{
    SerialPortConfig com0;                       // COM0 (RS232)
    SerialPortConfig com1;                       // COM1 (RS485)
    com1.id = "COM1";
    com1.type = "RS485";
    return {com0, com1};
}

struct EthernetPortConfig {
    std::string id = "ETH_A";             // ETH_A（网口A）/ ETH_B（网口B）
    bool dhcp = false;
    std::string ip = "192.168.1.100";
    std::string mask = "255.255.255.0";
    std::string gateway;
    std::vector<std::string> protocols;   // modbus_tcp_master / modbus_tcp_slave /
                                          // melsec_master / enip_scanner / enip_adapter
    std::string peerIp;                   // 主站对端 IP（从站监听则空）
    int tcpPort = 502;                    // 主站对端端口 / 从站监听端口
    int unitId = 1;                       // Modbus 单元号
    int timeoutMs = 4000;

    bool Has(const std::string& p) const;
};

inline std::vector<EthernetPortConfig> DefaultEthernetPorts()
{
    EthernetPortConfig a;                         // 网口 A
    EthernetPortConfig b;                         // 网口 B（另一网段，避免与 A 撞）
    b.id = "ETH_B";
    b.ip = "192.168.2.100";
    return {a, b};
}

// ---- 一条数据链接：某端口上的一个协议实例，以及它把过程数据落在映像的哪一段 ----
// 端口上的协议勾选与这里是两件事：勾选说"这条链路开着"（监听/服务/管理行为），
// 设备说"数据怎么走"（主站问谁、问多少、落进 %I/%Q 哪一段）。运行期口径是并集：
// 两边任一出现即视为激活，免得"勾了协议没设备"或"配了设备没勾协议"都变成
// 静默不干活。没写任何设备 = 不产生过程数据交换（老工程行为完全不变）。
struct NetworkDevice {
    std::string port = "ETH_A";      // 所属端口：COM0 / COM1 / ETH_A / ETH_B
    std::string protocol;            // 协议名（串口：modbus_master/modbus_slave/free；
                                     // 网口：modbus_tcp_master/modbus_tcp_slave/
                                     //      melsec_master/enip_scanner/enip_adapter）
    std::string name;                // 设备名（日志/诊断用），可空
    int unit = 0;                    // Modbus 单元号 / Melsec 站号 / CIP 连接号
                                     //（0 = 继承端口 unitId）
    std::string host;                // 主站对端地址；空 = 继承端口 peerIp（串口忽略）
    int tcpPort = 0;                 // 对端/监听端口；0 = 继承端口 tcpPort
    // 过程数据绑定：映像里的字节段。count=0 = 该方向不绑定（只做服务/诊断）
    int inByte = 0;                  // %I 起始字节
    int inCount = 0;                 // %I 字节数（0 = 不采集输入）
    int outByte = 0;                 // %Q 起始字节
    int outCount = 0;                // %Q 字节数（0 = 不驱动输出）
    int pollMs = 10;                 // 主站轮询周期（0 = 每次扫描都问）
    int addr = 0;                    // Modbus 寄存器起始地址 / Melsec D 区首地址
    int aux = 0;                     // 协议专属：Melsec 网络号 / CIP 汇编实例号 /
                                     //              串口 free 的帧间超时 ms
    bool enabled = true;             // 临时停用某条链路而不删除组态
};

// NetworkConfig::ResolveDevice 的产出：端口参数与设备参数合并后的最终口径
//（设备写了就用设备的，没写继承端口），驱动层只认这个形状，不再回头翻端口表。
struct ResolvedDevice {
    std::string portId;              // COM0 / COM1 / ETH_A / ETH_B
    std::string protocol;            // 协议名
    std::string name;                // 设备名（可空）
    bool serial = false;             // 介质：串口 / 网口
    std::string host;                // 对端 IP（串口为空串）
    int tcpPort = 0;                 // 对端/监听端口
    int unit = 1;                    // 单元号/站号/连接号
    int baud = 115200;               // 串口参数
    int parity = 0;                  // 0=偶 1=奇 2=无
    int dataBits = 8;
    int stopBits = 1;
    std::string type = "RS232";      // RS232 / RS485（影响半双工收发方向控制）
    int responseTimeoutMs = 500;     // 串口响应超时
    int interFrameDelayMs = 10;      // 串口帧间隔
    int timeoutMs = 4000;            // 网口主站对端超时（串口用 responseTimeoutMs）
    int inByte = 0, inCount = 0;     // 过程数据绑定（见 NetworkDevice）
    int outByte = 0, outCount = 0;
    int pollMs = 10;
    int addr = 0;                    // 协议专属语义见 NetworkDevice
    int aux = 0;
};

// 内置服务（不挂在端口上，但同属"通信连接"）：端口 0 = 关闭。
struct NetworkConfig {
    std::vector<SerialPortConfig> serial = DefaultSerialPorts();      // COM0(RS232) / COM1(RS485)
    std::vector<EthernetPortConfig> ethernet = DefaultEthernetPorts(); // ETH_A / ETH_B
    int modbusServerPort = 502;                   // Modbus TCP 从站（0=关）
    int opcUaServerPort = 4840;                   // OPC UA 服务器（0=关）
    int deviceServerPort = 12111;                 // LA1 设备服务（0=关）
    std::vector<NetworkDevice> devices;           // 数据链接（默认空）

    // 唯一名单（同 IoConfig::IsMode 的既有先例）：工程文件、命令行、装载期都问这里
    static bool IsSerialProtocol(const std::string& p);
    static bool IsEthernetProtocol(const std::string& p);
    static const char* SerialProtocolText();
    static const char* EthernetProtocolText();

    // 按端口 id 查端口配置（找不到返回 nullptr：设备写错了端口名）
    const SerialPortConfig* FindSerial(const std::string& portId) const;
    const EthernetPortConfig* FindEther(const std::string& portId) const;

    // 合并端口参数与设备参数（设备覆盖优先）。返回 false = 组态错：
    // 端口不存在 / 协议名不在名单 / 映像段非法（负值或超上限），err 指明哪一条。
    bool ResolveDevice(const NetworkDevice& dev, ResolvedDevice& out,
                       std::string* err = nullptr) const;
};

// 微分监视器（GX Works 的差分监视）登记行：监控期间按变量快照帧检测边沿计数。
// condition 存稳定小写记号（"rise"/"fall"），显示层翻译成 上升沿/下降沿；
// 计数是运行期状态，不进工程文件。
struct EdgeMonitorEntry {
    std::string name;
    std::string condition = "rise";
    std::string comment;
};

// 本地高速IO（GX Works 的 LocalHSIO 对应物）：CPU 本体的 X/Y 端子与高速通道
// 组态。通道与端子的占用关系是固定的（GX 同款）：高速计数器 i 占用输入端子
// X i，PWM 输出 j 占用 Y0 / Y2。运行期语义见 common/LocalHsioSim.hpp
//（调试会话把 X 拨钮/程序输出接到虚拟通道上，HSC 按采样到的 X 电平计沿、
// PWM 按 freq/duty 生成波形写进输出映像，停机按 holdOnStop/yPreset 决定 Y）。
struct LocalHsioConfig {
    static constexpr int kXCount = 8;    // X0..X7 输入端子
    static constexpr int kYCount = 4;    // Y0..Y3 输出端子
    static constexpr int kHscCount = 4;  // 高速计数器 0..3（占用 X0..X3）
    static constexpr int kPwmCount = 2;  // PWM 输出 0..1（占用 Y0 / Y2）
    static constexpr int kPwmOutput[kPwmCount] = {0, 2};
    // PWM 频率范围（Hz）与占空比范围（%）。上限取 GX 常见高速脉冲量级，
    // 仿真按周期步进生成波形，上限只约束组态合法性，不承诺仿真精度。
    static constexpr int kFreqMin = 1;
    static constexpr int kFreqMax = 100000;
    static constexpr int kDutyMin = 0;
    static constexpr int kDutyMax = 100;

    bool hsc[kHscCount] = {};       // 高速计数器通道使能
    bool pwm[kPwmCount] = {};       // PWM 输出通道使能
    int pwmFreq[kPwmCount] = {1000, 1000};   // PWM 频率（Hz）
    int pwmDuty[kPwmCount] = {50, 50};       // PWM 占空比（%）
    int generalFilterMs = 10;       // 一般输入滤波（ms，全 X 生效）
    int highSpeedFilterNs200 = 1;   // 高速输入滤波（200ns 档数，被占用端子生效）
    bool holdOnStop = true;         // PLC 停止后输出：true=输出保持 false=输出预设值
    bool yPreset[kYCount] = {};     // 输出预设值（holdOnStop=false 时生效，true=ON）

    // 全缺省 = 用户没碰过本地高速IO，工程文件不写这个段（老工程字节不变）
    bool IsDefault() const;
    // 输入端子 X i 是否被高速计数器占用（页签上标"高速输入"用）
    bool XClaimedByHsc(int i) const;
    // 输出端子 Y i 是否被 PWM 占用
    bool YClaimedByPwm(int i) const;
};

// 符号配置：对外导出符号的**选择性导出**（对齐 CODESYS 的 Symbol Configuration）。
//
// 立场没变，别在这里读成"第二份清单"：符号清单仍然是 VisibleVarDecls 按声明现算的
// 那一份，本结构只记"哪几个**不**导出"。三个后果都是刻意的：
//   · 段不存在（exclude 为空）= 全导出 —— 老工程与回归夹具的字节、行为都不变；
//   · 新加的声明默认仍然导出（"声明即事实源"这条不破）；
//   · 派生名（FB 实例前缀、FBD 定时器状态槽）不在 VisibleVarDecls 里，也就不会被
//     这份 exclude 误伤 —— 换成白名单的话，用户第一次勾选时它们会静默从 OPC UA 消失。
//
// 作用面**只有对外发布通道**：OPC UA 的 Vars 节点，以及 LA1 GetMap 的 opcua.nodes
//（那就是同一份节点表的镜像）。不作用面：
//   · 程序可见性 / 编译 / 监视表 —— 勾掉一个符号不能让它变得"没声明"；
//   · LA1 GetVars —— 那是监控通道，不是对外发布面；
//   · Modbus 地址表 —— 地址按声明序**连续编址**，勾掉一个会让后面全体前移，
//     等于让现场固化的地址失效（对侧符号配置也不管 Modbus 映射）。
//
// 读写权限（readOnly / readWrite）同属这一页，作用面同样只有 OPC UA 节点：
//   · 两个名单都不含 = **按类型**（字符串族只读，其余可读可写）—— 这是批 P 的行为，
//     不能因为加了这一列就悄悄变宽或变窄；
//   · 名单里点名 = 覆盖按类型的推断。想"只给看不给写"就把数值量列进 readOnly，
//     想"让上位机写字符串"就列进 readWrite（写回调支持字符串，按声明容量截断）；
//   · 同名同时出现在两个名单里是**文件坏了**（自相矛盾），装载期整份拒绝并点名。
// 子符号（结构体成员 / 数组元素）按完整路径点名（"G_S.A" / "G_ARR[3]"）；
// 只点名根（"G_S"）时对它的全部叶子生效 —— 见 SymbolAccessOf 的向上查找。
struct SymbolExportConfig {
    std::vector<std::string> exclude;    // 明确不导出的符号名（大小写不敏感比较）
    std::vector<std::string> readOnly;   // 强制只读（覆盖按类型的推断）
    std::vector<std::string> readWrite;  // 强制可写（含字符串族）
    // 强制只写（CODESYS 符号配置访问权的 "write-only" 一档）：节点能写不能读。
    std::vector<std::string> writeOnly;
    bool IsDefault() const {
        return exclude.empty() && readOnly.empty() && readWrite.empty() &&
               writeOnly.empty();
    }
};

// 一个符号在 OPC UA 侧的读写权限。
//   Auto      = 按声明的 IEC 类型推断（字符串族只读，其余可读可写），
//               或由声明上的 {attribute 'symbol' := ...}（CODESYS 的 Maximal）决定
//   ReadOnly  = 只读
//   ReadWrite = 可读可写
//   WriteOnly = 只写（能写不能读；访问权列表与属性都支持这一档）
//   None      = 无访问（{attribute 'symbol' := 'none'}；不建节点，与取消导出同效）
enum class SymbolAccess {
    Auto = 0,
    ReadOnly = 1,
    ReadWrite = 2,
    WriteOnly = 3,
    None = 4
};

// 声明级 {attribute 'symbol' := 'read'|'write'|'readwrite'|'none'}（CODESYS 的
// Maximal access rights）。没写属性返回 Auto。
// 属性对子符号生效：属性挂在根上时叶子跟随（与列表的根名继承同一规则）。
SymbolAccess SymbolAttributeAccessOf(const ProjectDoc& doc, const std::string& name);

// 属性文本 -> 访问权（供 STRUCT 成员级属性的叶子使用；空文本/Auto = 没写属性）。
// 同一文本里出现多次 symbol 时**取最后一次**：外->内拼接后内层覆盖外层，
// 也对应 CODESYS"变量行 pragma 覆盖声明编辑器首行的整段默认"。
SymbolAccess SymbolAccessFromAttrs(const std::string& attrs);

// 生效的读写位：属性是上限（Maximal），访问权名单只能在上限内收窄；两者都没说
// → 按类型（字符串族只读）。属性 none → 两位都为假，节点不发布。
struct SymbolRights {
    bool readable = true;
    bool writable = false;
};
// typeAttrs = 展开路径上 STRUCT 成员的属性文本（StTypeLeaf::attrs）：非空且含
// symbol 时，成员级属性**覆盖**根声明属性（更具体者赢）。
SymbolRights SymbolRightsOf(const ProjectDoc& doc, const std::string& name,
                            const std::string& type,
                            const std::string& typeAttrs = std::string());

// 声明注释（OPC UA 的 Description 属性；CODESYS 的扩展 OPC UA 信息包含注释）。
// typeComment = 展开路径上的**成员注释**（StTypeLeaf::comment，已按"最内层非空"
// 折好）：有就用它，没有才回退根符号的声明注释。都找不到返回空。
std::string SymbolCommentOf(const ProjectDoc& doc, const std::string& name,
                            const std::string& typeComment = std::string());

// 三个权限名单的自相矛盾校验：同一个名字（大小写不敏感）不能同时出现在两个
// 不同名单里。返回 false 并写 err。
bool ValidateSymbolConfig(const SymbolExportConfig& cfg, std::string* err);

// 名字是否属于字符串族（STRING/WSTRING/LSTRING/CHAR/WCHAR，大小写不敏感）。
// 这是"默认只读"的唯一判据：OPC UA 的形态映射与权限推断都从它走，别再各写一份
// 前缀比较（此前 ShapeOfType 漏了 LSTRING，正是两份清单漂移的后果）。
bool IsStringIecType(const std::string& type);

// 符号的权限来源：先按完整名精确查三个名单，再按**根名**（第一个 '.' 或 '[' 之前）
// 查 —— "G_S" 上的覆盖对 "G_S.A" 生效，否则用户给结构体设一次只读就还要逐个成员再设。
// 声明属性存在时按"属性上限 ∩ 名单"折算（见 SymbolRightsOf）；typeAttrs（成员级）
// 在根属性不是 none 时覆盖根属性（更具体者赢），根属性 none 仍然整变量不发布。
SymbolAccess SymbolAccessOf(const ProjectDoc& doc, const std::string& name,
                            const std::string& typeAttrs = std::string());

// 生效的写权限：Auto 时按类型推（字符串族只读），否则听名单/属性。
bool IsSymbolWritable(const ProjectDoc& doc, const std::string& name,
                      const std::string& type);

// 生效的读权限（只写/无访问为假）。读回调与 AccessLevel 都从这里走。
bool IsSymbolReadable(const ProjectDoc& doc, const std::string& name,
                      const std::string& type);

// ---- Devices and applications (the object tree) ----
//
// Tree: project -> device* -> application*. A device is a controller that can be
// downloaded to (identity + address + its own I/O configuration); an application is
// one program inside it (POUs, tasks, libraries, alarms, recipes, visualization).
//
// Each device owns a complete context: the I/O configuration (process image, EtherCAT
// topology, network nodes, memory areas, local HSIO) and its applications with their
// programs. A new device therefore starts **empty** -- copying the program of another
// controller would be a template feature, and a silent copy is exactly the kind of
// surprise that ends up downloaded to a machine.
//
// Boundaries of this version, stated here so they cannot turn into fake features:
//   * exactly one device is **active**: its context is the root fields of ProjectDoc
//     and it is the download target. The other devices keep their whole context as
//     JSON in the project file and are swapped in on activation (docs §17);
//   * exactly one application **per device** is loaded: its program is the root fields
//     of ProjectDoc; the others keep a program snapshot (see ApplicationInstance);
//   * the runtime is a single RuntimeEngine: download and run target the active
//     application of the active device. Several applications running **concurrently**
//     on one controller is a runtime feature and is not claimed here.
//
// Device descriptions are not hardcoded here: they come from the device repository
// (DeviceRepository.hpp), which is built-ins plus installed `.lddev` files.
struct ApplicationInstance {
    std::string name = "Application";
    nlohmann::json program;   // null = loaded (content is in ProjectDoc's root fields)
    bool IsLoaded() const { return program.is_null(); }
};

struct DeviceInstance {
    std::string name = "Device";           // tree label (unique in the project)
    std::string typeId = "ladderapp.plc";  // device description id (device repository)
    // Parameter values. `host` / `port` are the controller's address (the device
    // manager points at it when the device becomes active); every other key is
    // declared by the description's parameter table (see DeviceRepository.hpp) and is
    // checked against it.
    nlohmann::json params = nlohmann::json::object();
    // The device's own context while it is **not** active. The active device keeps the
    // same data in ProjectDoc's root fields (applications + io / ethercat / network /
    // memory / localHsio), so there is never a second writable copy. On an inactive
    // device every application carries a snapshot -- nothing of it is live.
    std::vector<ApplicationInstance> applications;
    std::string activeApplication;              // name inside `applications`
    nlohmann::json ioConfig;                    // null on the active device
};

// The project's device table: empty = an old project (or a brand-new one), which means
// one default LadderApp controller. Does **not** modify its argument.
std::vector<DeviceInstance> EffectiveDevices(const std::vector<DeviceInstance>& devices);

// Index of the active device into EffectiveDevices(devices); 0 when unset.
int EffectiveActiveDeviceIndex(const ProjectDoc& doc);

// Device table validation (before writing to the project): non-empty, names non-empty
// and unique (trimmed comparison), types installed in the repository, at least one PLC,
// parameter values matching the description, and the active device (empty = first)
// must exist and be a PLC.
// Only the active device may keep its context in the root fields: an inactive entry
// carrying a loaded application (or the active one carrying snapshots) is a
// contradiction (two writable copies), so it is rejected.
bool ValidateDevices(const std::vector<DeviceInstance>& devices,
                     const std::string& activeName, std::string& err);

// Device operations -- the single exits used by the tree and the property page. They
// materialize an empty table first (old projects), validate the whole result, and
// mutate `doc` **only on success**.
// A new device starts with an empty program (one default application) and a default
// I/O configuration; it does not copy the active device's context.
bool AddDevice(ProjectDoc& doc, const std::string& name, const std::string& typeId,
               std::string& err);
bool RemoveDevice(ProjectDoc& doc, size_t index, std::string& err);
// Renaming the active device also rewrites ProjectDoc::activeDevice.
bool RenameDevice(ProjectDoc& doc, size_t index, const std::string& name, std::string& err);
// Replacing a device (the tree's "replace device"): the name and the address stay,
// every parameter the new description still declares stays, the rest is dropped, and
// a value the new description no longer accepts is clamped to its default. `changes`
// (optional) reports both, one line each, so the dialog can list them instead of
// pretending nothing moved. Refused when the device's configured process image is
// larger than the new type declares (`io.inputBytes` / `io.outputBytes`; 0 = the
// description does not declare a limit, so nothing to check).
bool ReplaceDevice(ProjectDoc& doc, size_t index, const std::string& typeId,
                   std::vector<std::string>* changes, std::string& err);
// Kept for callers that only change the type: same as ReplaceDevice without the report.
bool SetDeviceType(ProjectDoc& doc, size_t index, const std::string& typeId,
                   std::string& err);

// Switching the active device swaps the whole device context: the current program is
// saved into its application, the current I/O configuration into the device entry,
// then the target device's context is parsed and applied. A broken context changes
// nothing (the caller shows `err`).
bool SetActiveDevice(ProjectDoc& doc, size_t index, std::string& err);

// Address stored in DeviceInstance::params (`host` string / `port` 1..65535).
// Empty host / 0 port = unset (the device manager keeps its own default).
std::string DeviceHost(const DeviceInstance& device);
int DevicePort(const DeviceInstance& device);
bool SetDeviceAddress(DeviceInstance& device, const std::string& host, int port,
                      std::string& err);

// ---- Applications ----
//
// Several applications = one device can hold several programs, and only one of them is
// **loaded** (compiled / downloaded / run). An application that is not loaded is a
// complete program snapshot in the project file (POUs / tasks / libraries / alarms /
// recipes / visualization); the loaded one is the root fields of ProjectDoc. That way
// the hundreds of `doc.pous` sites in the editor stay as they are, and there can never
// be two writable copies of the same program.
std::vector<ApplicationInstance> EffectiveApplications(
    const std::vector<ApplicationInstance>& apps);
int EffectiveActiveApplicationIndex(const ProjectDoc& doc);
int FindApplicationIndex(const std::vector<ApplicationInstance>& apps,
                         const std::string& name);   // -1 when absent

// Application operations. A new application starts empty (a default program snapshot).
// Removing the active one is refused: there must always be exactly one loaded
// application. Rename is allowed (the active name is rewritten).
bool AddApplication(ProjectDoc& doc, const std::string& name, std::string& err);
bool RemoveApplication(ProjectDoc& doc, size_t index, std::string& err);
bool RenameApplication(ProjectDoc& doc, size_t index, const std::string& name,
                       std::string& err);
// Saves the loaded program into the current application, then loads the target one.
// Parsing the target happens before anything is mutated; a broken snapshot changes
// nothing (the caller shows `err`).
bool SetActiveApplication(ProjectDoc& doc, size_t index, std::string& err);

// Program snapshot helpers (used by the switch above and by the judgments). A snapshot
// carries everything that belongs to an application and nothing that belongs to the
// device (I/O configuration, device table).
nlohmann::json CaptureProgram(const ProjectDoc& doc);
bool ApplyProgram(ProjectDoc& doc, const nlohmann::json& snapshot, std::string& err);

// Device-level configuration snapshot: process image, EtherCAT topology, network
// nodes, memory areas and local HSIO. Used when the active device changes; like the
// program snapshot, a broken snapshot must leave the document untouched.
nlohmann::json CaptureDeviceConfig(const ProjectDoc& doc);
bool ApplyDeviceConfig(ProjectDoc& doc, const nlohmann::json& config, std::string& err);

// ---- Alarm management (minimal form) ----
//
// Rule: **configuration in the project, state on the device**. The project file only
// stores "what to watch, what counts as an alarm"; active state / acknowledgement /
// history events are runtime state and never enter the project file (same rule as the
// Trace sample points - that is field data, not a document).
//
// Observation types (on-disk contract; never reorder):
//   digital     = the variable is TRUE (BOOL contact);
//   above       = value >= limit (analog high alarm, clears below limit - deadband);
//   below       = value <= limit (analog low alarm, clears above limit + deadband);
//   change      = value changed from previous scan's reading;
//   in_area     = limit <= value <= limitHigh (clears outside [limit-deadband, limitHigh+deadband]);
//   out_of_area = value < limit || value > limitHigh (clears inside [limit+deadband, limitHigh-deadband]);
//   event       = rising edge of variable (0 -> non-zero), auto-clears condition next scan.
enum class AlarmKind : int {
    Digital = 0,   // the numbers are the on-disk contract; never reorder
    Above = 1,
    Below = 2,
    Change = 3,
    InArea = 4,
    OutOfArea = 5,
    Event = 6,
};
const char* AlarmKindName(AlarmKind k);                    // "digital"/"above"/"below"/"change"/"in_area"/"out_of_area"/"event"
bool AlarmKindFromName(const std::string& s, AlarmKind& out);  // case-insensitive

// Alarm class: a **configurable object**, not a fixed severity label (CODESYS persists
// `Priority:0..255 / Archiving / AcknowledgeMethod` per class and generates
// SetArchiving/SetAcknowledgeMethod from it). Names are user-editable; the three classes
// below are what CODESYS creates when an alarm configuration is added
// (refs/codesys-alarm/alarm-object/.../EventListener.cs:471-477 - Error=10/REP_ACK,
// Warning=30/REP, Info=100/REP). There is no built-in class lock: they are ordinary
// classes and may be renamed or deleted. Our three ship with Archiving on (see
// DefaultAlarmClasses for why that one value deviates).
//
// AcknowledgeMethod values are the ones in the opposite enum (1/2/3/6/7). What each one
// means is documented in the AlarmManager library itself: the alarm only becomes inactive
// after this sequence of events - Rep=[cause gone], Ack=[acknowledged],
// RepAck=[cause gone, acknowledged], AckRep=[acknowledged, cause gone],
// AckRepAck=[acknowledged, cause gone, acknowledged].
enum class AlarmAckMethod : int {
    Ack = 1,
    Rep = 2,
    RepAck = 3,
    AckRep = 6,
    AckRepAck = 7,   // the numbers are the on-disk contract; never reorder
};
const char* AlarmAckMethodName(AlarmAckMethod m);                  // "ack"/"rep"/...
bool AlarmAckMethodFromName(const std::string& s, AlarmAckMethod& out);

// Per-state display styling on an alarm class (CODESYS DisplayOptions).
struct AlarmDisplayOption {
    std::string state;            // "normal" / "active" / "waiting" / "acknowledged"
    std::string fgColor;          // "#RRGGBB" or empty
    std::string bgColor;          // "#RRGGBB" or empty
    std::string fontName;         // optional font family
    int fontSize = 0;             // 0 = inherit
    bool bold = false;
    bool italic = false;
    std::string bitmap;           // optional icon / bitmap resource id or path
    bool transparent = false;     // enable bitmap transparency key
    std::string transparentColor; // "#RRGGBB" transparency key when transparent=true
};

// Class-level notification action triggered on selected state transitions (CODESYS NotificationActions).
struct AlarmNotificationAction {
    std::string type;                    // "variable" / "message" / "call"（"execute" 尚未实现，装载期拒绝）
    std::string target;                  // variable name / message text / FB instance or callback target
    std::string value;                   // RHS value / placeholder / IEC expression for "variable" action or optional args for "call"
    std::vector<std::string> transitions; // subset of {"raised", "cleared", "ack", "confirm", "autoack"}
    std::string deactivation;            // optional IEC boolean expression gating this action
};

struct AlarmClassDef {
    std::string name;                  // unique in the project (case-insensitive)
    int priority = 100;                // 0..255, smaller = more urgent
    bool archiving = false;            // does an event of this class go to the alarm history
    AlarmAckMethod ack = AlarmAckMethod::Ack;
    bool acknowledgeSeparately = false; // CODESYS AcknowledgeSeparately: skipped by "Ack All"
    std::string minAckGroup;           // optional minimum AccessControl group required to ack ("Guest".."Administrator")
    std::vector<AlarmDisplayOption> displayOptions;
    std::vector<AlarmNotificationAction> notificationActions;
};

// 报警存储的限制方式（对侧 FileLimit 枚举，0/1/2 是 on-disk 契约）。
enum class AlarmStorageLimit : int {
    None = 0,
    Count = 1,
    Size = 2,
};
// 运行期内存/文件的硬上限：对侧 NoLimit 是"真不限"，我方是嵌入式进程，必须有顶。
constexpr std::size_t kAlarmStorageHardCap = 10000;

struct AlarmDef {
    std::string name;                   // unique in the project (case-insensitive)
    std::string message;                // display text; empty = use name
    std::string var;                    // watched variable or IEC expression (empty allowed for Event RaiseEvent)
    AlarmKind kind = AlarmKind::Digital;
    std::string className = "Error";    // references AlarmConfig::classes (case-insensitive)
    double limit = 0.0;                 // threshold for above/below, or lower bound for in_area/out_of_area
    double limitHigh = 0.0;             // upper bound for in_area/out_of_area
    double deadband = 0.0;              // analog reset deadband (>= 0)
    int delayMs = 0;                    // how long the condition must hold (activation debounce)
    int minPendingTimeMs = 0;           // CODESYS MinPendingTime: minimum active hold duration (ms) before clearing
    bool enabled = true;
    // 归属由容器给出：报警行住在哪个 AlarmGroupDef 里就属于哪个组（未分组另列）。
    // 纹波抑制（对侧 Alarm.HigherPrioAlarm，[AO]Alarm.cs:61-64 + 生成码
    // SetHigherPrioAlarm）：指向另一条报警，"当那条更高优先级的报警活动时自动确认本报警"
    // —— 库里原话。注意它是**自动确认**，不是"让本报警不触发"。
    std::string higherPrioName;
    // 行级抑制表达式（对侧 Alarm.Deactivation，IEC 表达式）。求值为 TRUE 时这条报警
    // **不会被激活**；已经活动的报警仍按自己的原因/确认序列走完，抑制不会代替消因。
    // 依据是生成码只在 Activate 事件前查 IsDeactivated（[AO]DeactivatorGenerator.cs:42-47
    // + AlarmGroupSTCodeGenerator.cs:527），不是"把状态清成 Normal"。
    std::string deactivation;
    // Latch variables (CODESYS LatchVariable1/2 + AdditionalLatchVariables):
    // variable names sampled at alarm activation and stored on runtime state & events.
    std::vector<std::string> latchVars;
    // Optional comparison operators (">" / ">=" / "<" / "<=", empty = default >=/<=).
    // Placed at end of struct to preserve aggregate initialization compatibility.
    std::string limitOp;
    std::string limitHighOp;
};

// 报警文本列表（对侧 TextList 对象在报警组里的最小形态）：
//   · 组拥有一个文本列表，行按报警名索引（主消息 ID = 报警名；对侧另有"附加消息
//     ID"与独立 ID 字段，见 §40.4 的缺口）；
//   · 每行有一列**缺省文本** + 与 `languages` 一一对应的附加语言列；
//   · `defaultLanguage` 只描述缺省列是哪种语言（可为空 = 未标注）。
// 这里不建独立的 TextList 工程对象/树节点：对侧组会自动生成一个文本列表并可改选
// 已有对象；我方先把它嵌进组，选已有对象留作 §40.4。
struct AlarmTextListRow {
    std::string id;                    // 报警名（主消息 ID）
    std::string text;                  // 缺省语言文本
    std::vector<std::string> texts;    // 附加语言文本，与 languages 同序
};

struct AlarmTextList {
    std::string defaultLanguage;       // 缺省列的语言代码（空 = 未标注）
    std::vector<std::string> languages;  // 附加语言代码
    std::vector<AlarmTextListRow> rows;
    bool IsDefault() const {
        return defaultLanguage.empty() && languages.empty() && rows.empty();
    }
};

// 行按报警名查找（大小写不敏感；对侧 ID 也是大小写不敏感的服务键）。
const AlarmTextListRow* FindAlarmTextRow(const AlarmTextList& list, const std::string& id);
// 按语言取词：空 = 缺省列；匹配 defaultLanguage 走缺省列；其余按 languages 下标；
// 行不存在或该语言为空时回落到缺省文本，再回落到 fallback（报警名）。
std::string LocalizedAlarmText(const AlarmTextList& list, const std::string& id,
                               const std::string& fallback, const std::string& language);
// 校验：缺省语言非空（文本列表非空时）、语言码非空且不重复、行 ID 非空且不重复、
// 每行的 texts 与 languages 等长。行数可以与报警数不同（多出来的行暂不消费）。
bool ValidateAlarmTextList(const AlarmTextList& list, std::string& err);

// 项目级的具名文本列表对象（对侧 `ITextListObject`：组编辑器可新建一个，也可以改选
// 已有的对象 —— 多个组共享同一张表）。组要么内嵌一张表，要么用 `textListName` 引用
// 这里的对象，两者不能同时给（"哪张是真的"无法自证，与 trace/traces 同一条口径）。
struct AlarmTextListObject {
    std::string name;                  // unique in the project (case-insensitive)
    AlarmTextList list;
};

// 附加消息（对侧把一条报警的第 2..n 条消息也放进同一个文本列表，ID 是
// `##<报警ID>##_<n>`，n 从 1 开始）。主消息 ID 仍是报警名。
std::string AdditionalAlarmMessageId(const std::string& alarmName, int n);
// 列表里实际存在的附加消息 ID，按 n 升序；遇到第一个空档就停（少了 _2 时不能把 _3
// 当成第二条 —— 顺序是界面上"第几条消息"的唯一依据）。
std::vector<std::string> AdditionalAlarmMessageIds(const AlarmTextList& list,
                                                   const std::string& alarmName);
// 一条报警的全部消息文本（主消息在前，附加消息按 n 升序），按语言取词。
std::vector<std::string> LocalizedAlarmMessages(const AlarmTextList& list,
                                                const std::string& alarmName,
                                                const std::string& fallback,
                                                const std::string& language);

// 报警组：**容器**（对侧语义，[AO]AlarmGroupObject.cs —— 组拥有自己的报警行）。
// "这条报警属于哪个组"因此不再存在报警行上，而是看它在哪一列里；删掉一个组 =
// 连组里的报警行一起删。文本列表（消息按 ID 索引 + 多语言列）在本结构里；
// 组级存储与通知动作仍留后续批次（§38.4）。
// 寻址口径维持我方现状：报警名仍是**全工程唯一**（对侧是组内 ID 唯一），所以
// AckAlarms/GetAlarms 不因容器化改变 —— 有意分歧，理由见 §38.1。
struct AlarmGroupDef {
    std::string name;
    std::vector<AlarmDef> alarms;
    // 组级抑制表达式（对侧 AlarmGroupObject.Deactivation）。TRUE 时组内所有行的
    // **激活**都被门控；行自己的表达式与它是"任一为 TRUE 即抑制"（与对侧
    // 组 FB 的 IsDeactivated + 行 Deactivator 两层查询同形）。
    // 放在 alarms 之后：既有的 {"组名", {行...}} 聚合初始化不受影响。
    std::string deactivation;
    AlarmTextList textList;
    // 引用项目级的具名对象（对侧 `TextListReference` / `AlarmStorageReference`）。
    // 非空时 group.textList 必须为空、cfg.storages 里必须有这个存储；空 = 用内嵌表 /
    // 项目缺省存储。放在最后同样是为了不动既有聚合初始化。
    std::string textListName;
    std::string storageName;           // empty = AlarmConfig::storage
};

// 报警存储的容量口径。对侧是报警存储对象上的 `FileLimit` 三档
// （[AO]NoLimit.cs / CountRecordsLimit.cs / StorageSizeLimit.cs，Type 分别是 0/1/2，
// 数值是 on-disk 契约），生成码把它们**统一换算成条数**交给运行时：
// 按大小 = 每 32 KB 一块、一块 364 条、192 KB 固定开销，不足 224 KB 编译报错
// （[AO]CodeGeneration/DatabaseFileAlarmStorageSTCodeGenerator.cs:91-127）。
struct AlarmStorageConfig {
    AlarmStorageLimit limit = AlarmStorageLimit::Count;
    unsigned long long count = 500;     // limit = count：保留最近 N 条（>=1）
    unsigned long long sizeKb = 512;    // limit = size：文件预算（>=224 KB）
    std::string path;                   // 可选自定义存储目录（空 = 默认 boot 目录）
    std::string subdirectory;           // 可选子目录（对侧 DatabaseFileAlarmStorage.Subdirectory）
    bool stopWhenFull = false;          // 满容量时停止写入新历史记录（而非环形覆盖最旧记录）
    bool IsDefault() const { return limit == AlarmStorageLimit::Count && count == 500 &&
                                   sizeKb == 512 && path.empty() && subdirectory.empty() &&
                                   !stopWhenFull; }
};
const char* AlarmStorageLimitName(AlarmStorageLimit l);           // "none"/"count"/"size"
bool AlarmStorageLimitFromName(const std::string& s, AlarmStorageLimit& out);
// 条数上限（运行时的环形/文件保留目标）。0 = 按对侧换算/校验规则给出的无效值。
// 有意分歧：对侧 NoLimit 是"真不限"，我方运行期内存必须有顶，按 kAlarmStorageHardCap 收。
std::size_t AlarmStorageRecords(const AlarmStorageConfig& c, std::size_t hardCap);
// 对侧的大小→条数换算（块数 × 364；不足 192 KB 基础开销 = 0）
std::size_t AlarmRecordsFromKilobytes(unsigned long long sizeKb);
bool ValidateAlarmStorage(const AlarmStorageConfig& c, std::string& err);

// 项目级的具名报警存储对象（对侧在报警配置下预建一个名为 `AlarmStorage` 的
// DatabaseFileAlarmStorage，每个组用 `AlarmStorageReference` 选一个）。我方把它做成
// "容量档位的具名集合"：每个对象一个保留条数，组引用哪个对象就按哪个对象的档位留历史。
struct AlarmStorageObject {
    std::string name;                  // unique in the project (case-insensitive)
    AlarmStorageConfig config;
};

struct AlarmConfig {
    std::vector<AlarmClassDef> classes;  // empty = the three defaults below
    std::vector<AlarmGroupDef> groups;   // 组拥有自己的报警行
    std::vector<AlarmDef> ungrouped;     // 不属于任何组的行（对侧没有这一档）
    AlarmStorageConfig storage;          // 默认档不落盘（= 500 条）
    // 共享文本列表与具名存储对象（对侧 Application 下的对象；组按名字引用）。两者都
    // 非空才落盘 —— 老工程与回归夹具的字节因此不变。
    std::vector<AlarmTextListObject> textLists;
    std::vector<AlarmStorageObject> storages;
    bool IsDefault() const {
        return groups.empty() && ungrouped.empty() && classes.empty() &&
               storage.IsDefault() && textLists.empty() && storages.empty();
    }
    std::size_t AlarmCount() const {
        std::size_t n = ungrouped.size();
        for (const auto& g : groups) n += g.alarms.size();
        return n;
    }
    // 展平视图：未分组在前（老工程的行序因此不变），再按组顺序、组内顺序。
    // 引擎与协议只吃这一份 —— 容器化因此不动 LA1。
    std::vector<AlarmDef> FlatAlarms() const;
    std::vector<std::string> FlatGroups() const;   // 与上同序；未分组 = 空串
};
// The three classes CODESYS creates with a new alarm configuration.
std::vector<AlarmClassDef> DefaultAlarmClasses();
// Effective class table: the project's own if any, otherwise the defaults.
const std::vector<AlarmClassDef>& EffectiveAlarmClasses(const AlarmConfig& cfg);
// Case-insensitive class lookup (nullptr = no such class).
const AlarmClassDef* FindAlarmClass(const AlarmConfig& cfg, const std::string& name);
// Case-insensitive group lookup (nullptr = no such group; empty name never matches).
const AlarmGroupDef* FindAlarmGroup(const AlarmConfig& cfg, const std::string& name);
// Case-insensitive lookups for the shared objects (nullptr = absent; empty never matches).
const AlarmTextListObject* FindAlarmTextList(const AlarmConfig& cfg, const std::string& name);
const AlarmStorageObject* FindAlarmStorage(const AlarmConfig& cfg, const std::string& name);
// The list a group actually uses: its referenced object, else its embedded list. A
// reference that cannot be resolved returns nullptr (ValidateAlarms refuses that at load
// time, so this only guards callers against hand-built configs).
const AlarmTextList* EffectiveGroupTextList(const AlarmConfig& cfg, const AlarmGroupDef& g);
// Same for the storage: the referenced object's capacity, else the project default.
// objectName (optional) receives the object name (empty = the project default).
const AlarmStorageConfig& EffectiveGroupStorage(const AlarmConfig& cfg, const AlarmGroupDef& g,
                                                std::string* objectName = nullptr);
// Storage object names that the project actually uses, in first-use order (duplicates
// removed); the project default is not listed. Runtime history files are one per name.
std::vector<std::string> AlarmStorageNames(const AlarmConfig& cfg);
// Validation: name non-empty and unique **across the whole project** (the container does
// not relax it — that is our deliberate divergence, see §38.1), variable non-empty,
// limit/deadband finite and deadband >= 0, delay within 0..3600000. A bad entry is named
// by position (group + index in the project file); the caller decides whether to refuse
// the load or just warn. Classes: identifier-shaped, unique, priority within 0..255, and
// every alarm must reference an existing class (an alarm without a class cannot be judged
// for acknowledgement or archiving, so it is refused rather than silently defaulted).
// Groups likewise: identifier-shaped, unique, not the __All keyword. Since a group owns
// its rows, an alarm can no longer name a missing group — the structure says it.
bool ValidateAlarms(const AlarmConfig& cfg, std::string& err);

// ---- Recipes ----
//
// As in CODESYS' Recipe Manager, a **recipe group** is a recipe definition: one
// variable list (`params`) shared by several recipes (`values` are the value sets).
// A recipe may leave a parameter unset (no row for it); writing then skips it. Values
// are stored as **text**: unit/dimension agnostic, parsed on write with the same rules
// as SetVars (BOOL takes TRUE/FALSE/0/1, numbers take decimal/16#/2#), and stored back
// as text - the project file does not pretend to know the IEC type of a variable.
// A group can also be exchanged as a matrix CSV file (Excel opens it directly):
// header `Recipe,Comment,<parameter>...`, one row per recipe of that group, an empty
// cell means the recipe does not set that parameter. A device-side recipe library and
// automatic changeover remain out of scope (see the docs).
struct RecipeValue {
    std::string var;
    std::string value;
};
struct RecipeDef {
    std::string name;                   // unique inside its group (case-insensitive)
    std::string comment;
    std::vector<RecipeValue> values;
};
struct RecipeParam {
    std::string var;                    // variable path (unique in the group, case-insensitive)
    std::string comment;                // optional unit / description
    std::string min;                    // optional numeric lower bound (empty = none)
    std::string max;                    // optional numeric upper bound (empty = none)
    std::string type;                   // 可选 IEC 参数类型（如 INT/REAL/BOOL/STRING，空 = 自动）
};
// CODESYS Recipe Manager "Write recipe" options: neither selected = write as-is,
// "limit variable to min/max" = clamp, "do not write variables when out of range" =
// block the whole write (the controller keeps its current values).
enum class RecipeRangePolicy : int {
    WriteAsIs = 0,
    ClampToLimit = 1,
    BlockWrite = 2,
};
std::string RecipeRangePolicyName(RecipeRangePolicy policy);
bool RecipeRangePolicyFromName(const std::string& name, RecipeRangePolicy& out);
struct RecipeGroup {
    std::string name;                   // unique in the project (case-insensitive)
    std::vector<RecipeParam> params;    // shared variable list (the definition)
    std::vector<RecipeDef> recipes;     // value sets; recipe names unique inside the group
    // 组级 Recipe Manager 设置项（对齐 §2.4，缺省值不落盘以兼容既有工程）
    std::string storagePath;            // 配方文件存储目录（空 = 默认）
    std::string fileExtension = ".txtrecipe";  // 配方文件扩展名
    bool autoSave = true;               // 修改时自动保存配方文件
    bool overwriteExisting = true;      // 下载时覆盖已有配方文件
};
struct RecipeConfig {
    std::vector<RecipeGroup> groups;
    std::string activeGroup;            // selected group (display only; empty = none)
    std::string active;                 // selected recipe inside activeGroup (empty = none)
    RecipeRangePolicy rangePolicy = RecipeRangePolicy::WriteAsIs;
    // Write the active recipe once after a successful download. CODESYS has no such
    // option: its download pushes the recipe *files* to the controller ("Overwrite
    // existing recipes on download") and loading values into variables stays a runtime
    // action (RecipeManCommands / Write Recipe command). This project has no device-side
    // recipe library, so the meaningful equivalent of "the changeover recipe is in place
    // after a download" is to write the selected recipe once - an opt-in convenience,
    // off by default so old projects behave exactly as before. It is still a write, not
    // a force: the program may overwrite the values on the next scan.
    bool autoActivateOnDownload = false;
    bool IsDefault() const {
        return groups.empty() && activeGroup.empty() && active.empty() &&
               rangePolicy == RecipeRangePolicy::WriteAsIs && !autoActivateOnDownload;
    }
};
bool ValidateRecipes(const RecipeConfig& cfg, std::string& err);
bool ValidateRecipeGroup(const RecipeGroup& group, std::string& err);
// Find by name (case-insensitive); returns -1 when absent
int FindRecipeGroupIndex(const RecipeConfig& cfg, const std::string& name);
int FindRecipeIndex(const RecipeGroup& group, const std::string& name);
int FindRecipeParamIndex(const RecipeGroup& group, const std::string& var);
// Group-level parameter edits keep every recipe consistent: rename re-keys values in
// every recipe, remove prunes them, add appends an unset parameter.
bool AddRecipeParam(RecipeGroup& group, RecipeParam param, std::string& err);
bool RenameRecipeParam(RecipeGroup& group, const std::string& oldVar,
                       const std::string& newVar, std::string& err);
bool RemoveRecipeParam(RecipeGroup& group, const std::string& var);
// Apply the project's out-of-range policy to one recipe. The result always carries the
// values to send (clamped when the policy asks for it); `ok == false` means the whole
// write must be refused and `error` names the first offending parameter. Bounds are
// numeric (decimal/exponent text); a value that does not parse as a number (BOOL or a
// string) has no numeric range to check and is passed through.
struct RecipeRangeResult {
    bool ok = true;
    int clamped = 0;
    std::vector<RecipeValue> values;
    std::string error;
};
RecipeRangeResult ApplyRecipeRangePolicy(const RecipeGroup& group, const RecipeDef& recipe,
                                         RecipeRangePolicy policy);
// Keep only the values whose parameter is listed (an empty list keeps everything).
// Names match a variable path case-insensitively; names that the recipe does not set are
// ignored. This is the "which rows to write" filter: in CODESYS every entry that carries
// a value is written, and its help suggests deleting the other values when only a few
// should go to the controller - filtering gives the same effect without losing the
// recipe's values. The order of the recipe's values is preserved.
std::vector<RecipeValue> FilterRecipeValues(const std::vector<RecipeValue>& values,
                                            const std::vector<std::string>& only);
// Matrix CSV exchange for ONE group (a group owns the parameter list, so it is the
// natural exchange unit; the CSV carries no group name). Header:
// `Recipe,Comment,param...` (the Comment column is optional on import; columns are the
// group's parameter order on export). Fields are RFC 4180 quoted, rows end with CRLF
// (no BOM - the caller writes one when needed). Import requires at least one recipe
// row, rejects duplicate/empty parameter columns, then validates the group body;
// `out` is only written on success and its name is left empty (the caller merges it
// into the group it imported into).
std::string RecipesToCsv(const RecipeGroup& group);
bool RecipesFromCsv(const std::string& text, RecipeGroup& out, std::string& err);

// ---- Trace (sampling objects) ----
//
// The definition belongs to the **application** (as in CODESYS: Trace is an object under
// Application) and is saved with the project; sampled points, armed/triggered state and
// the live buffer stay on the device. An application may hold several named objects
// (CODESYS: several Trace nodes under Application), each with its own variables, rate and
// trigger; the runtime keeps one recorder per name.
//
// An empty list is not serialized, so old (single-object) projects keep working: the
// legacy top-level `trace` object is read as one object named "Trace" and is written back
// as `traces: [...]` on the next save.
//
// Sampling rate: `task` binds the object to a task (CODESYS: a Trace is attached to one
// task). Empty = every scan cycle. A bound object samples once per activation of that
// task and `decimation` then counts task activations, not base cycles - that is what makes
// "slow task traced at its own rate" possible in a multi-task project.
//
// Trigger: either a variable + edge/level (`triggerVar` / `triggerEdge`) or an ST boolean
// expression (`triggerExpr`). `triggerHysteresis` is the release margin that re-arms a
// latched trigger (0 = single shot, the pre-BJ behaviour).
struct TraceSettings {
    std::string name = "Trace";         // object name (unique, case-insensitive)
    std::string task;                   // bound task name; empty = every scan cycle
    std::vector<std::string> vars;      // sampled variables (column order)
    int decimation = 1;                 // every N base cycles / task activations
    int capacity = 1024;                // ring capacity in points
    std::string triggerVar;             // empty = record immediately
    std::string triggerEdge = "none";   // none/rising/falling/change/above/below/equal
    std::string triggerExpr;            // ST BOOL expression; when set, replaces var+edge
    double triggerLevel = 0.0;          // threshold for above/below/equal
    double triggerTolerance = 0.0;      // equality tolerance (>= 0)
    double triggerHysteresis = 0.0;     // release margin; 0 = trigger stays latched
    int preTrigger = 0;                 // pre-trigger samples kept before trigger (0 = up to capacity)
    int postTrigger = 0;                // stop after N more points (0 = keep recording)
    bool repeatTrigger = false;         // when postTrigger > 0, re-arm automatically after each capture
    bool IsDefault() const;
};
bool ValidateTraceSettings(const TraceSettings& t, std::string& err);
// Whole-list validation: per-object rules plus unique names and "bound task exists".
// Kept separate because the two cross-object rules need the task table.
bool ValidateTraces(const std::vector<TraceSettings>& traces,
                    const std::vector<TaskConfig>& tasks, std::string& err);
// Case-insensitive lookup; nullptr when absent.
const TraceSettings* FindTrace(const std::vector<TraceSettings>& traces,
                               const std::string& name);

// ---- Visualization (minimal form) ----
//
// This product does not follow WebVisu: visualization = **an editor-side page + online
// preview** (elements bind variables, the page repaints from polled values once a device
// is connected, a button click writes a value once). There is no runtime counterpart
// here, hence no "page service on the device" - that is another product face and is
// explicitly out of scope in the docs.
//
// Deliberately a small element set: label / lamp / button / numeric / bar / alarm table /
// alarm banner. Enough for a shop-floor monitor panel, without turning visualization into
// a small drawing app. The two alarm elements are fed by LA1 GetAlarms (the same live
// state the device-manager alarm page shows), not by variables.
enum class HmiElementType : int {
    Label = 0,
    Lamp = 1,
    Button = 2,
    Numeric = 3,
    Bar = 4,
    AlarmTable = 5,
    AlarmBanner = 6,
    Image = 7,
    Trend = 8,
    Input = 9,
    Slider = 10,
    Switch = 11,
    Combo = 12,
    GroupBox = 13,
    Gauge = 14,
    Rectangle = 15,
    Ellipse = 16,
    Line = 17,
};
const char* HmiElementTypeName(HmiElementType t);          // "label"/"lamp"/...
bool HmiElementTypeFromName(const std::string& s, HmiElementType& out);
inline bool IsAlarmHmiElement(HmiElementType t)
{
    return t == HmiElementType::AlarmTable || t == HmiElementType::AlarmBanner;
}
inline bool IsShapeHmiElement(HmiElementType t)
{
    return t == HmiElementType::Rectangle || t == HmiElementType::Ellipse ||
           t == HmiElementType::Line;
}

// 报警横幅取哪一条：对侧的 `VisuEnumAlarmBannerFilterCriterion` 只有两档
// （Newest / MostImportant），不是"按组过滤"那一串；组过滤仍然用 `alarmFilter`。
enum class HmiAlarmBannerCriterion : int {
    Newest = 0,
    MostImportant = 1,
};
const char* HmiAlarmBannerCriterionName(HmiAlarmBannerCriterion c);  // "newest"/"mostImportant"
bool HmiAlarmBannerCriterionFromName(const std::string& s, HmiAlarmBannerCriterion& out);

// 报警表列（对侧可视化元素 `VisuEnumAlarmDataType` 的可支持子集，官方帮助页取证）。
// 对侧枚举成员逐字：位图/时间戳/时间戳激活/时间戳无效/时间戳确认/价值/信息/优先事项/
// 班级/状态/远程设备/确认评论/确认用户ID/锁存器变量 <n>。我方行数据没有位图/远程设备/
// 确认评论/确认用户ID/锁存器，也没有"无效/确认"两个时刻，只登记能如实取数的成员；
// `name`/`group`/`event` 三项是对侧枚举没有、我方现有视图在用的扩展列（行名/所属组/
// 历史事件词），保留是为了默认视图不丢信息。
// **编号是我方登记表**：对侧枚举的数值编号没有取证，而"当前排序列"变量回的就是整数，
// 所以编号按这张表解释，一经发布即冻结（改表要迁移工程 + 现场变量值）。
// 报警改名或跨组移动时，同步迁移内嵌文本列表中的主消息行及附加消息行（##name##_N）。
bool SyncAlarmTextOnRenameOrMove(AlarmConfig& cfg,
                                 const std::string& oldName,
                                 const std::string& newName,
                                 const std::string& oldGroup,
                                 const std::string& newGroup);

enum class HmiAlarmColumnType : int {
    State = 0,        // 状态：活动行按状态词；历史行没有状态，留空
    Name = 1,         // 名称（扩展）
    Message = 2,      // 信息
    Priority = 3,     // 优先事项（我方"等级"列口径 = 类(优先级)，AU 批人工复核过）
    Class = 4,        // 班级
    Group = 5,        // 组（扩展）
    Value = 6,        // 价值：读不到时显示 —
    Timestamp = 7,    // 时间戳：活动行 = 激活时刻，历史行 = 事件时刻
    Event = 8,        // 事件（扩展）：历史行的事件词；活动行留空
    TimestampActive = 9,    // 激活时间戳（批DJ）
    TimestampInactive = 10, // 失效时间戳（批DJ）
    TimestampAck = 11,      // 确认时间戳（批DJ）
    AckComment = 12,        // 确认评论（批DJ）
    AckUser = 13,           // 确认用户 ID（批DJ）
    LatchVar1 = 14,         // 锁存器变量 1（批DJ）
    LatchVar2 = 15,         // 锁存器变量 2（批DJ）
    MessageN = 16,          // 第 n 条消息（1 基，默认 2；对应组文本列表附加消息 ##id##_<n-1>）
};
const char* HmiAlarmColumnTypeName(HmiAlarmColumnType t);  // "state"/"name"/...
bool HmiAlarmColumnTypeFromName(const std::string& s, HmiAlarmColumnType& out);
struct HmiAlarmColumn {
    HmiAlarmColumnType type = HmiAlarmColumnType::State;
    std::string header;   // empty = the type's built-in header
    int width = 0;        // 0 = auto (wider columns take more of the element width)
    // 每列的对齐与字色（对侧列属性里逐列可设）：align 0 左 / 1 中 / 2 右；
    // color -1 = 跟表格文字色（深色背景自动反白），0..3 = 元素"颜色"那四个调色板位。
    int align = 0;
    int color = -1;
    // 仅 type == MessageN 时生效：1 基消息序号（1=主消息，2=第 2 条附加消息，...，上限 32）。
    int messageIndex = 2;
};

// 报警类过滤（对侧"报警类"选择对话框）：空列表 = 全部类；否则大小写不敏感命中
// 任一列出的类名。校验：非空列表时每项非空、标识符形状（同组名规则）、不重复。
bool AlarmClassFilterMatches(const std::string& rowClass,
                             const std::vector<std::string>& classes);
bool ValidateAlarmClassFilter(const std::vector<std::string>& classes, std::string& err);

// ---- 工程内嵌图片资源（对侧"图片"元素与页面背景图）----
// 存储口径：**base64 内嵌进工程 JSON**，不放工程旁目录。`.ldproj` 是单文件工程，
// 另存为 / 邮件传递 / 下载到设备都要求自包含；旁目录一旦丢文件，工程里就只剩一个
// 指向空气的名字，打开时只能静默画空框 —— 这比体积更坏。代价用硬上限约束：
// 单张 base64 ≤ 1.4 MB（约 1 MB 原始字节）、整份 ≤ 8 MB、最多 64 张；越界在
// `ValidateVisualization` 里点名拒绝，不做"静默丢弃"。
struct HmiImage {
    std::string name;   // 工程内唯一（大小写不敏感），元素/页面按名字引用
    std::string data;   // 原始文件字节的 base64（PNG/JPEG/BMP/GIF，由 Qt 解码）
    // 装载时探测到的像素尺寸，只用于属性面板显示与"按原始尺寸"按钮；绘制永远用
    // 解码出来的实际尺寸，不信任这两个数（工程可能被手工改过）。
    int w = 0, h = 0;
};
constexpr std::size_t kMaxHmiImageData = 1400u * 1024u;   // 单张 base64 上限
constexpr std::size_t kMaxHmiImageTotal = 8u * 1024u * 1024u;  // 全工程合计
constexpr int kMaxHmiImages = 64;
// 图片名：非空、≤64 字符、只允许字母/数字/下划线/短横/点，且不能是 "." / ".."。
// 名字会进工程 JSON 与错误信息，所以不接受路径形状（不做"名字像路径就相对工程目录找"
// 这种隐式规则 —— 那会让工程能否打开取决于外部文件在不在）。
bool ValidateHmiImageName(const std::string& name, std::string& err);
// 按名字查图片（大小写不敏感）。找不到返回 nullptr。
const HmiImage* FindHmiImage(const std::vector<HmiImage>& images, const std::string& name);
// base64 形状校验：只认标准字母表、长度是 4 的倍数、补位只在末尾；空串合法
// （= 没有数据，绘制时画占位框）。不校验解码后的内容，那是 editor 拿 Qt 解码的事。
bool IsHmiImageBase64(const std::string& text);
// 图片显示方式（元素与页面背景共用四档）。
enum class HmiImageMode : int {
    Stretch = 0,   // 拉伸填满（会变形）
    Center = 1,    // 原尺寸居中（超出裁掉）
    Tile = 2,      // 平铺
    Fit = 3,       // 等比缩放到装得下（留边）
};
const char* HmiImageModeName(HmiImageMode m);              // "stretch"/"center"/"tile"/"fit"
bool HmiImageModeFromName(const std::string& s, HmiImageMode& out);
inline bool IsValidHmiImageMode(int m) { return m >= 0 && m <= 3; }

struct HmiElement {
    HmiElementType type = HmiElementType::Label;
    int x = 0, y = 0, w = 120, h = 40;  // canvas coords (page pixels, top-left origin)
    std::string text;                   // label/button text; extra unit for numeric; alarm title/prefix
    std::string var;                    // bound variable (may be empty for Label / alarm elements)
    double min = 0.0, max = 100.0;      // bar range
    int color = 0;                      // palette index (0 green / 1 red / 2 blue / 3 gray)
    // 报警表/横幅的组过滤串（对侧 AlarmManagerToolkit 的过滤值）：逗号分隔的组名，
    // `__All` = 所有组（含未分组），`__none` = 只显示未分组。**空串是错误**，
    // 对侧 toolkit 对空串报 NoAlarmGroupsSelected；默认给 `__All` 而不是空。
    std::string alarmFilter = "__All";
    // 对侧元素库区分 live 与 history 两种模式：false = 当前活动报警，true = 历史事件。
    bool alarmHistory = false;
    // 只有 alarmBanner 使用；alarmTable 忽略（但保留在结构里，切换类型不用搬家）。
    HmiAlarmBannerCriterion bannerCriterion = HmiAlarmBannerCriterion::Newest;
    // 只有 alarmTable 使用（横幅同样忽略但保留）：
    //   · 列配置：顺序 = 显示顺序；空 = 按模式的默认列（活动表 状态/名称/消息/
    //     等级/组，历史表 时间/事件/名称/消息 —— AU 批人工复核过）。对侧默认列是
    //     "时间戳 + 信息"两列；不改成对侧默认是有意差异，理由见盘点 §44。
    //   · 类过滤（空 = 全部类）；优先级窗口含两端（对侧"优先来自/优先于"，0..255）。
    //   · 排序：对侧"当前排序列"= 整数变量（值域 VisuEnumAlarmDataType，本工程按
    //     HmiAlarmColumnType 的编号解释）、"排序方向"= BOOL 变量（TRUE 升序 /
    //     FALSE 降序）—— 官方帮助页逐字。变量没配/读不到就不排序，保持 GetAlarms
    //     的优先级序；方向读不到按升序，不猜 FALSE。
    std::vector<HmiAlarmColumn> alarmColumns;
    std::vector<std::string> alarmClasses;
    int alarmPriorityFrom = 0;
    int alarmPriorityTo = 255;
    std::string alarmSortColumnVar;
    std::string alarmSortDirVar;
    // ---- 元素级显示属性（对侧 VisuFbElemAlarmTable 的"显示"面）----
    // 行表头 = 最左边那列行号；`rowHeaderWidth` 0 与 `showRowHeader` false 同义（都
    // 等于不要这一列，留两个字段是因为对侧也是"开关 + 宽度"两个属性）。
    bool showRowHeader = true;
    int rowHeaderWidth = 28;
    // 列标题 = 表头那一行。关掉后只留数据行，列宽/顺序照旧（列配置仍然有效）。
    bool showColumnHeader = true;
    int rowHeight = 20;       // 12..80（对侧"行高"）
    int scrollBarSize = 0;    // 0 = 不画滚动条；8..40（对侧"滚动条大小"）
    // 报警消息自动换行：文字在行内折行，行高不变、超出的部分裁掉（对侧的
    // "Automatically wrap alarm messages"）。行高由 `rowHeight` 显式给定，所以
    // 不按内容撑高 —— 撑高会让"行高"这个属性失去意义。
    bool wrapMessages = false;
    // 时间戳列的两段格式（QDateTime 语法）。默认 `MM-dd` + `HH:mm:ss`，正好是改造前
    // 写死的那一段，旧工程渲染不变；空串 = 这一段不显示（只写时间/只写日期）。
    std::string dateFormat = "MM-dd";
    std::string timeFormat = "HH:mm:ss";
    // ---- 元素级布局属性（对侧元素属性面）----
    // 层级：绘制序 = 按 z 升序、同值按声明序（`HmiDrawOrder`）；命中测试逆着来。
    // 0 是"没排过"的缺省，所以老工程一个字节不变、叠放次序与声明序一致。
    int z = 0;              // -1000..1000
    // 旋转：只支持 90° 的整数倍（0/90/180/270），文字竖排/倒排这类现场需求够用。
    // 元素矩形始终是**包围盒**（旋转不交换 w/h），所以边界校验、拖动、命中都不变；
    // 报警表/横幅是逐格排版的，旋转会被画布忽略（属性面板也不给改）。
    int rotation = 0;
    // 锁定：编辑态禁止画布拖拽、缩放、方向键微调、删除与对齐/分布/改尺寸；可在属性面板或工具条解锁。
    bool locked = false;
    // 分组标识：同页相同非空 groupId 的元素点击时联动全选，支持整体移动/复制/对齐。
    std::string groupId;
    // 动态状态变量（对侧 State variables / Color variables / Input deactivation）：
    //   · invisibleVar：BOOL 变量，在线预览时为 TRUE(>0.5) 则隐藏元素并跳过命中测试；
    //   · colorVar：BOOL/INT 变量，在线预览时非 0 动态切换元素调色板颜色；
    //   · disableVar：BOOL 变量，在线预览时为 TRUE(>0.5) 则禁用交互并半透明灰化显示；
    //   · xOffsetVar / yOffsetVar：数值变量，在线预览时按像素动态偏移元素位置（对侧 Absolute movement）。
    std::string invisibleVar;
    std::string colorVar;
    std::string disableVar;
    std::string xOffsetVar;
    std::string yOffsetVar;
    // 自定义字号（磅值）：0 = 默认主题字号，8..48 = 显式字号；fontBold 加粗；
    // textAlign 水平对齐（0 默认 / 1 左 / 2 中 / 3 右）；tooltip 悬停提示文本。
    int fontSize = 0;
    bool fontBold = false;
    int textAlign = 0;
    std::string tooltip;
    // 数值格式化串（如 %.2f / %04X / %03d；空 = 默认格式）与自定义前景色/背景色（#RRGGBB；空 = 默认主题色）。
    std::string format;
    std::string fgColor;
    std::string bgColor;
    // 几何图元边框/线条宽度（像素，0..12，默认 2）、线型（0 实线 / 1 虚线 / 2 点线）与矩形圆角半径（0..40 px）。
    int borderWidth = 2;
    int borderStyle = 0;
    int cornerRadius = 0;
    // ---- 图片元素（type = image；其他类型忽略但保留，切换类型不用搬家）----
    // `image` 是工程图片表里的名字；空 = 占位框（还没选图，属性面板允许先建后选）。
    std::string image;
    std::string imagePressed;  // 按钮按下/置位态图片（空 = 沿用常态图或纯色按钮）
    int imageMode = 0;   // HmiImageMode，0 拉伸 / 1 居中 / 2 平铺 / 3 等比适应
    // 闪烁变量：BOOL 为 TRUE 时在在线预览中按 500ms 周期闪烁。
    std::string blinkVar;
    // ---- 按钮动作（对侧"按钮"元素的 Toggle 属性）----
    // true  = 每次点击翻转（改造前唯一的语义，也是老工程与缺省值）；
    // false = 按下写 TRUE、释放写 FALSE（对侧不勾 Toggle 时的两段语义）。
    bool buttonToggle = true;
    // 按钮的跳转目标画面名（空 = 只写变量、不跳转；对侧"切换画面"动作）。只有
    // Button 使用，其他类型保留但不落盘。**纯导航按钮可以不绑变量** —— 现场大量
    // "返回 / 下一页"按钮本来就没有要写的变量，逼着绑一个假变量更糟。
    // 目标必须在画面表里（大小写不敏感匹配、不能指向自己），校验与画面重命名/删除
    // 一起维护，不留悬空目标（否则按钮点了没反应，只能靠翻工程猜）。
    std::string page;
    // ---- 趋势元素（type = trend；其他类型忽略）----
    // 时间窗口秒数（对侧趋势元素的"时间范围"）；Y 轴用 min/max。采样点是**看的状态**
    // （画布内存里的环形缓冲），不进工程、不跨会话保留 —— 这一点与对侧不同：对侧趋势
    // 由设备侧记录，我方没有记录服务，只能画"连上以后这一段"。
    int trendWindow = 60;   // 5..3600
    std::vector<std::string> trendVars;  // 多曲线附加变量（主曲线仍在 var）
};

// 绘制次序：按 z 升序，z 相同按声明序（stable_sort 保证）。返回的是元素下标序列，
// 画布与命中测试共用同一份，避免两处各排一遍导致"看到的和点到的不是同一个"。
std::vector<int> HmiDrawOrder(const std::vector<HmiElement>& elements);
// 层级操作：直接在元素表上改 z。为了"同 z 也能换位"，先按当前绘制序把 z 归一成
// 0..n-1（只改有重复的情况也照做——归一不影响显示次序），再交换目标位置。
void HmiRaiseElement(std::vector<HmiElement>& elements, int index);   // 上移一层
void HmiLowerElement(std::vector<HmiElement>& elements, int index);   // 下移一层
void HmiBringElementToFront(std::vector<HmiElement>& elements, int index);
void HmiSendElementToBack(std::vector<HmiElement>& elements, int index);

// 对齐到页面（对侧"对齐"里作用于单个元素时的那六种）：只改 x/y，尺寸不动，
// 结果会被夹在页面内（页面比元素还小时贴左上，不产生负坐标）。
enum class HmiPageAlign { Left, CenterH, Right, Top, CenterV, Bottom };
void HmiAlignElement(HmiElement& element, HmiPageAlign how, int pageW, int pageH);
// 组过滤串匹配（大小写不敏感）：rowGroup 为空 = 未分组；`__All` 匹配全部，
// `__none` 只匹配未分组，其余按逗号分隔的组名逐项比较。空串不匹配任何行
//（装载/写回时由 ValidateAlarmGroupFilter 拒绝，这里不把错误藏成"没有报警"）。
bool AlarmGroupFilterMatches(const std::string& rowGroup, const std::string& filter);
// 校验：非空；逗号之间不能有空项；每项是 `__All` / `__none` 或标识符形状的组名。
bool ValidateAlarmGroupFilter(const std::string& filter, std::string& err);
struct HmiPage {
    std::string name = "Main";
    int width = 800;
    int height = 480;
    // 页面背景色（"#RRGGBB"，空 = 用主题底色的默认背景）。对侧可视化编辑器是在
    // 空白处右键 → 背景改色；页面尺寸是本产品自己的页面模型
    //（对侧编辑器画布随元素自适应，官方帮助页没有数值尺寸可对，不冒充对齐）。
    std::string background;
    // 渐变：第二色 + 方向（0 无 / 1 水平 / 2 垂直 / 3 对角）。`background` 是第一色，
    // 为空时用主题底色当第一色。第二色为空 = 不做渐变（`gradient` 也就无意义，
    // 校验拒绝"方向非 0 但第二色为空"，不让它静默退化成单色）。
    std::string background2;
    int gradient = 0;
    // 网格：编辑期的参考线，不进渲染结果（对侧"显示网格 / 网格大小"）。20 是改造前
    // 写死的间距；`showGrid=false` 只是不画线，拖动吸附步长仍是 4 px（既有手感）。
    bool showGrid = true;
    int gridSize = 20;   // 2..100
    // 页面背景图（工程图片表 `VisualizationConfig::images` 里的名字；空 = 不画）。
    // 顺序是"底色/渐变 → 背景图 → 元素"：背景图盖住底色，元素再压在图上。
    // 模式四档同元素；缺省拉伸（铺满优先，允许变形），要不变形就选等比适应。
    std::string backgroundImage;
    int backgroundImageMode = 0;
    // 页面级语言代码（如 "en"/"zh-CN"，空 = 文本列表缺省列；对侧可视化页面语言属性）。
    std::string language;
    std::vector<HmiElement> elements;
};
// 背景色是否深色（深色背景要用浅色文字）。给了第二色（渐变）就按两色的平均亮度判，
// 免得"深→浅"的渐变上文字只在半边看得见。空串/非法格式 → false：走主题文字色，
// 非法背景由 ValidateVisualization 拒绝，这里只给画布一个防御性答案。
bool HmiBackgroundIsDark(const std::string& background,
                         const std::string& background2 = std::string());
struct VisualizationConfig {
    std::vector<HmiPage> pages;
    // 工程级图片表（跨页面共享）：元素用 `HmiElement::image`、页面用
    // `HmiPage::backgroundImage` 按名字引用。落盘在顶层 `visuImages` 键（与
    // `visualizations` 平级）—— 不把 `visualizations` 从数组改成对象，是为了让
    // 老工程的这一段字节保持不变。
    std::vector<HmiImage> images;
    bool IsDefault() const { return pages.empty() && images.empty(); }
};
// Validation: page name non-empty and unique, size 200..4000, every element rectangle
// fully inside the page and at least 8x8, bar range min < max, and every element except
// a label must bind a variable.
bool ValidateVisualization(const VisualizationConfig& cfg, std::string& err);

// 按名字找画面下标（大小写不敏感，与"画面名唯一"同一口径）；-1 = 没有这个画面。
// 按钮的跳转目标、对话框的跳转动作都走这一处，别各写一套比较。
int FindHmiPage(const std::vector<HmiPage>& pages, const std::string& name);
// 重命名第 index 个画面，**并同步改掉所有指向它的按钮跳转目标**。不同步的话一次
// 改名就把按钮变成悬空引用，下一次 commit 直接被校验拒绝（现场表现为"改个名就存
// 不进去了"）。
void RenameHmiPage(VisualizationConfig& cfg, int index, const std::string& newName);
// 有多少个按钮跳转到第 index 个画面。`where` 非空时收集「画面A」的按钮「B」这样的
// 定位串，直接拿来告诉用户该先改哪儿；删除画面前用它拦一下（不静默把按钮变成
// 点了没反应的死按钮）。
int HmiPageIncomingRefs(const VisualizationConfig& cfg, int index,
                        std::vector<std::string>* where = nullptr);

struct ProjectDoc {
    int format = 3;
    nlohmann::json ladder = nlohmann::json::object();  // 旧版顶层梯形图（读取迁移源；
                                      //   保存时镜像首个 LD POU 以兼容旧工具）
    IrProgram ir;                     // 旧版顶层 LD 编译产物（同上，兼容保留）
    std::vector<VarDecl> globals;     // 全局变量表（VAR_GLOBAL）
    std::vector<PouDoc> pous;         // 全部 POU（含任意多个 LD PROGRAM）
    // POU 分组（文件夹）台账：存"路径"而不是树 —— 一个 POU 的归属是单值
    // （PouDoc::group），这里只需要补上"空文件夹"和声明顺序这两件树上看不见的
    // 信息。装载期会把每个路径的各级前缀补进来，树渲染只需按前缀切分。
    std::vector<std::string> pouFolders;
    std::vector<TaskConfig> tasks;    // 任务配置（空 = 单任务按声明序执行全部 PROGRAM）
    std::string stTypes;              // 数据类型声明源（TYPE...END_TYPE 文本；
                                      //   经 StEngine::ParseTypes 解析为 StTypeTable）
    std::string configText;           // 配置源（CONFIGURATION...END_CONFIGURATION 文本；
                                      //   经 StEngine::ParseConfiguration 解析）。非空时
                                      //   它是任务与程序实例的唯一事实源，覆盖上面的
                                      //   tasks 段（装载期会点名这次覆盖，不静默改语义）
    EtherCatConfig ethercat;
    IoConfig io;                    // 过程映像 ↔ I/O 板的绑定
    NetworkConfig network;          // 网络组态：串口/网口协议与内置服务端口
    MemoryConfig memory;            // 记忆区划分：各区容量上限（装载期据此校验地址越界）
    std::vector<EdgeMonitorEntry> edgeMonitor;  // 微分监视器登记（可选；空 = 没用过）
    LocalHsioConfig localHsio;      // 本地高速IO 组态（全缺省不落盘，见结构体注释）
    SymbolExportConfig symbols;     // 符号配置：对外导出符号的选择性导出（同上，全缺省不落盘）
    std::vector<LibraryRef> libraries;  // 引用的库（库管理器台账；内容已拷入 pous/stTypes）
    // 设备表（设备树上的节点）。空 = 旧工程，按一台默认 LadderApp 控制器算
    // （见 EffectiveDevices）；保存时为空会显式写出一台，别让"没写过"和
    // "写过一台空的"在文件里长得一样。
    std::vector<DeviceInstance> devices;
    // Active device (download target) by name; empty = the first device. Written only
    // when it is not the first device, so a single-device project keeps its old shape.
    std::string activeDevice;
    // Applications of the project (see ApplicationInstance). Empty = one default
    // application whose content is the root fields below.
    std::vector<ApplicationInstance> applications;
    // Loaded application by name; empty = the first application.
    std::string activeApplication;
    // Alarms / recipes / visualization (the product-face trio; all-default is not
    // serialized, so old projects keep their exact bytes). Configuration goes into the
    // project, state goes to the device: only definitions live here, active state and
    // history are runtime data.
    AlarmConfig alarms;
    RecipeConfig recipes;
    VisualizationConfig visualizations;
    std::vector<TraceSettings> traces;   // named sampling objects (see TraceSettings)
    // 顶层未知键透传（selftest.inputs 等回归夹具段）：装载时原样收下、保存时
    // 原样写回。以前两侧都只认已知键，工程经编辑器存一轮这些段就静默蒸发。
    nlohmann::json extraKeys = nlohmann::json::object();
    // 装载期降级台账（**不**落盘）：可选字段里超出模型上限的那类，装载时按上限
    // 夹住并在这里点名，而不是让整份工程读不进来 —— 曾出现 ioBits.bits=64 存得进、
    // 读不回（ProjectDoc 只认 1..32），于是"存完打不开"。宿主装载成功后要把它
    // 打到消息面板；空 = 没有降级。
    std::vector<std::string> loadWarnings;

    // 序列化/反序列化（LoadFromString 接受 format 2..6；SaveToString 恒写 6）
    std::string SaveToString(std::string* err = nullptr) const;
    static bool LoadFromString(const std::string& text, ProjectDoc& out, std::string& err);
    static bool LoadFromFile(const std::string& path, ProjectDoc& out, std::string& err);
    bool SaveToFile(const std::string& path, std::string& err) const;

    // JSON 层（SaveToString/LoadFromString 的公共部分）。库管理器要复用同一套
    // POU/变量/TYPE 序列化写 .ldlib（见 LibraryDoc.hpp），不必复制一份。
    nlohmann::json ToJson() const;
    static bool FromJson(const nlohmann::json& j, ProjectDoc& out, std::string& err);

    // 任务展开后的 PROGRAM 执行顺序：tasks 按列表展开（缺失的 POU 跳过、
    // 未排入任何任务的 PROGRAM 追加在后）；无任务时=声明顺序。
    std::vector<std::string> ProgramOrder() const;

    // 查找 POU（不存在返回 nullptr）
    const PouDoc* FindPou(const std::string& name) const;
    PouDoc* FindPou(const std::string& name);
};

// ---- POU 分组（文件夹）路径工具（编辑器与装载期共用同一套规则）----
// 路径用 '/' 分隔（"Motion/Drives"），"" = 根目录。分组是纯组织信息：POU 名仍
// 全局唯一，调用/引用都不带前缀。
std::vector<std::string> SplitGroupPath(const std::string& path);   // 跳过空段
std::string JoinGroupPath(const std::vector<std::string>& parts);
// 合法：空（根），或以 '/' 分隔的非空段；段内不得有 '\'、控制字符、首尾空白
bool GroupPathValid(const std::string& path, std::string* why = nullptr);
// 把 path 的每一级前缀补进 folders（幂等；保持既有顺序，供树按序渲染）
void EnsureFolderPath(std::vector<std::string>& folders, const std::string& path);
// 工程里出现的全部文件夹路径：台账 + 各 POU 归属路径的前缀，父在前（深度优先序）
std::vector<std::string> AllFolderPaths(const ProjectDoc& doc);

// 轴状态变量名派生（编辑器登记/运行时注入共用）
// AX0 -> AX0_ACT_POS, AX0_ACT_SPD, AX0_BUSY, AX0_DONE, AX0_ERR, AX0_HOMED
std::vector<std::string> AxisStatusVars(const std::string& axisName);

// 全部"外部可见"变量的名字与声明类型：全局变量 + 各 POU 的声明表 + IO 位 + 轴状态
// + 各 LD POU 的符号表（顺序稳定、重名先到先得）。
// 编译 IL 时的外部变量表必须从这里取：编辑器（语法检查/启动调试）与运行时（装载）
// 各拼一份已经漂移过一次 —— 同一个名字在两边拿到不同类型，按位/逻辑分流与
// "未声明变量"结论就会不一致，表现是"编辑器说通过、装载期说编不过"。
std::vector<std::pair<std::string, std::string>> VisibleVarDecls(const ProjectDoc& doc);

// 对外导出集 = VisibleVarDecls 去掉 symbols.exclude（顺序与 VisibleVarDecls 逐条一致，
// 上位机/地址表按它对齐）。没有符号配置时与 VisibleVarDecls 完全相同。
std::vector<std::pair<std::string, std::string>> ExportedVarDecls(const ProjectDoc& doc);
// 单个名字是否对外导出。派生名（不在 VisibleVarDecls 里）一律算导出 ——
// exclude 只可能点名声明表里出现过的名字，派生名不该被这份选择连坐。
bool IsVarExported(const ProjectDoc& doc, const std::string& name);

} // namespace ladderapp
