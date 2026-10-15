#pragma once
// common 模块：IEC 61131-3 工程文件（.ldproj）读写、POU 对象模型。
// format 3：POU 化多语言工程 —— POUs（PROGRAM/FUNCTION_BLOCK/FUNCTION ×
// LD/ST/IL/FBD/SFC）+ 全局变量 + 任务配置 + EtherCAT 配置；LD 为正式 POU
// 语言（可建多个梯形图 PROGRAM），每个 LD POU 自带 ladder 源与 ir 编译产物。
// format 2 兼容读取（顶层 ladder + st 文本数组）→ 顶层 ladder 迁移为首个
// "Main" LD POU + ST 文本映射为 ST POU。
// 纯 C++17，仅依赖 STL + nlohmann/json（无 Qt —— UI 与实现分离）。
#include <string>
#include <vector>
#include <nlohmann/json.hpp>
#include "ladderapp/common/IoBoard.hpp"   // IoMapEntry：映射条目与运行期共用一份定义
#include "ladderapp/common/IrModel.hpp"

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

// 循环任务：按 intervalUs 周期（0=跟随 ethercat.cycleUs）依序执行 pous 中的
// PROGRAM；priority 仅用于排序展示，v1 执行顺序 = 任务列表顺序 + 任务内声明顺序。
struct TaskConfig {
    std::string name = "MainTask";
    int intervalUs = 0;
    int priority = 0;
    std::vector<std::string> pous;
    // 看门狗：单次激活耗时超过它就转入 ERROR、不再被激活。0 = 取 2×intervalUs
    //（与本轮之前那条限频告警同一根线，区别是现在真的会停）。放在 pous 之后是
    // 为了让既有的 {"名字", 周期, 优先级, {"段"}} 位置初始化照旧可用。
    int watchdogUs = 0;
    // SINGLE 任务（IEC 61131-3 的事件触发任务）：不按周期到期，由 ST 里的
    // T.START() 触发一次。事件源原文只在 CONFIGURATION 文本里存台账（TaskConfig
    // 这一层不需要：触发通道是任务服务，不是事件名）。放在最后是同样的位置初始化
    // 兼容考虑。
    bool single = false;
};

// 工程引用的库（.ldlib，见 LibraryDoc.hpp）。导入采用 CODESYS 的"导入"语义：
// 库内容拷贝进工程（pous/stTypes），ref 只为库管理器展示与"删除库/更新库"提供
// 来源台账 —— 编译与运行期链路零改动。
struct LibraryRef {
    std::string name;                   // 库名（工程内唯一键）
    std::string version;
    std::string vendor;
    std::string file;                   // 来源 .ldlib 路径
    std::vector<std::string> pous;      // 从该库导入的 POU 名
    std::vector<std::string> types;     // 从该库导入的 TYPE 名
    std::vector<std::string> globals;   // 从该库导入的全局变量名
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
    std::vector<LibraryRef> libraries;  // 引用的库（库管理器台账；内容已拷入 pous/stTypes）
    // 顶层未知键透传（selftest.inputs 等回归夹具段）：装载时原样收下、保存时
    // 原样写回。以前两侧都只认已知键，工程经编辑器存一轮这些段就静默蒸发。
    nlohmann::json extraKeys = nlohmann::json::object();
    // 装载期降级台账（**不**落盘）：可选字段里超出模型上限的那类，装载时按上限
    // 夹住并在这里点名，而不是让整份工程读不进来 —— 曾出现 ioBits.bits=64 存得进、
    // 读不回（ProjectDoc 只认 1..32），于是"存完打不开"。宿主装载成功后要把它
    // 打到消息面板；空 = 没有降级。
    std::vector<std::string> loadWarnings;

    // 序列化/反序列化（LoadFromString 接受 format 2/3；SaveToString 恒写 3）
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

} // namespace ladderapp
