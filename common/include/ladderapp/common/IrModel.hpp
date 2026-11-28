#pragma once
// common 模块：与编辑器 CompileLadderToIR 输出约定一致的 IR 数据模型。
// 纯 C++17，仅依赖 STL + nlohmann/json。
#include <cstdint>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

namespace ladderapp {

// IR 值：Op 字面量与运行期变量槽的载体。
// - Int 为默认形态（历史行为：全部整型/位/时间统一 int64 承载）；
// - Real 承载 REAL/LREAL，只由浮点 Op 变体读写（见 OP_F* 段）；
// - Str 承载 STRING/CHAR 的字符序列，只由字符串 Op 读写（见 OP_STR_* 段）。
// 跨形态读写一律走 AsInt()/AsReal()/AsStr() 显式转换 —— 不做隐式转换，避免
// "浮点/字符串槽被当整数读"这类静默截断（审计 §7-C1 的根因之一）。
struct IrValue {
    enum class Kind : unsigned char { Int = 0, Real = 1, Str = 2 };

    // **字段顺序是 ABI**：irnative 生成的机器码按固定偏移直接读写槽的数值区
    //（i 在 0、d 在 8、kind 在 16、flags 在 17），因此这四个成员必须保持在
    // std::string 之前、且顺序不变。把 s 放最后是有意的：它是唯一一个大小
    // 与平台相关的成员（MSVC/GCC 都是 32 字节，但那是实现细节），排在末尾
    // 可以让前面这段"数值前缀"的偏移与它无关。
    // 改动顺序或插入成员会让生成代码静默读错值 —— irnative 在装载期会用
    // 真实对象地址核对一次偏移，对不上就拒绝启用原生执行。
    long long i = 0;
    double d = 0;
    Kind kind = Kind::Int;
    // 槽标志（见 SlotFlags）。目前只有"被强制"一位：强制表本身仍是
    // IrInterpreter::forced_ 里的"名字 -> 强制值"，这里只是把"是否被强制"
    // 复制成每个槽一个字节，好让生成的代码用一条位测试替代一次哈希查找。
    // 两者由 SetForce/ReleaseForce 成对维护，必须同步。
    unsigned char flags = 0;
    std::string s;

    IrValue() = default;
    IrValue(long long v) : i(v), d(static_cast<double>(v)), kind(Kind::Int) {}
    static IrValue FromReal(double v) {
        IrValue r;
        r.d = v;
        r.i = 0;
        r.kind = Kind::Real;
        return r;
    }
    static IrValue FromStr(std::string v) {
        IrValue r;
        r.s = std::move(v);
        r.kind = Kind::Str;
        return r;
    }

    bool IsReal() const { return kind == Kind::Real; }
    bool IsStr() const { return kind == Kind::Str; }

    // 槽标志位（与 irnative 的 LadderSlotFlags 是同一组常量，必须保持一致）
    enum SlotFlags : unsigned char {
        kFlagForced = 0x01,  // 该槽被强制：程序写入必须被吞掉（并告警一次）
    };
    bool Forced() const { return (flags & kFlagForced) != 0; }
    void SetForced(bool on) { flags = on ? (flags | kFlagForced) : (flags & ~kFlagForced); }
    // 显式视图：Int 形态取原值；Real 形态向零取整；Str 形态无数值语义返回 0
    long long AsInt() const {
        return kind == Kind::Int ? i : (kind == Kind::Real ? static_cast<long long>(d) : 0);
    }
    double AsReal() const { return kind == Kind::Real ? d : static_cast<double>(i); }
    const std::string& AsStr() const { return s; }   // 非 Str 形态为空串

    // 相等比较对 kind 敏感：Int(4) != Real(4.0)。让 "literal == 0" 这类断言
    // 保持可读，同时不会把浮点/字符串槽误当整数比成相等。
    friend bool operator==(const IrValue& a, const IrValue& b) {
        if (a.kind != b.kind) return false;
        switch (a.kind) {
        case Kind::Int:  return a.i == b.i;
        case Kind::Real: return a.d == b.d;
        case Kind::Str:  return a.s == b.s;
        }
        return false;
    }
    friend bool operator!=(const IrValue& a, const IrValue& b) { return !(a == b); }
};

// 进程级"当前进制"设置（10/16/2）。监控表、调试监视表、LD/ST 芯片、设备管理器
// 共用它显示同一口径的值；未设置时按 IEC 默认十进制。设备侧（runtime）不参与
// 这一设置：上位机拿到的 GetForces 文本始终是十进制权威排版，由显示侧再换算。
int DisplayRadix();
void SetDisplayRadix(int radix);   // 只接受 10/16/2，其余忽略

// 值的显示文本（单一事实源：在线监控表、ST 运行值芯片、调试器监视表共用）。
// 只按值形态给结论会丢信息（REAL 显示成整数、字符串显示成 0），所以 iecType 用来
// 决定 BOOL 的 TRUE/FALSE 与字符串的引号形态（'…' 窄串 / "…" 宽串）。
// radix 是显示进制（0 = 取进程默认）：十进制原样，十六进制给 CODESYS 风格 16#…，
// 二进制给 2#…（按 iecType 位宽补零：16 位补 4 个十六进制位 / 16 个二进位）。
std::string ShortestRealText(double v);
std::string FormatIecValueText(const IrValue& v, const std::string& iecType,
                               int radix = 0);

// 按 iecType 的位宽格式化整数（CODESYS 显示模式十六进制/二进制），末位补零；
// 已知位宽的按位宽补零，未知位宽的按"最小可容纳当前值的宽度"补零
// （负数按 64 位补码，与运行期存储宽度一致）。rt 无效便回落十进制。
std::string FormatIntRadix(long long v, int radix, const std::string& iecType);

struct IrSymbol { std::string name; std::string type; };
// type 取值：历史为 "bool" | "int"；后续阶段扩展为 IEC 基本类型规范名
// （BOOL/INT/REAL/…），读侧对未知值按 "int" 处理以保持旧工程可加载。
//
// aux：仅个别 Op 用到的第二操作数常量（目前为字符串赋值的容量上限，
// 0 = 不截断）。加这个字段是为了让字符串容量在**赋值点静态给出**，
// 而不必在解释器里再维护一张"变量名 → 宽度"注册表（那会引入
// 声明与运行期两份真相）。JSON 中可选，缺省 0，旧产物不受影响。
struct IrOp {
    int op = 0;
    std::string name1, name2, name3;
    IrValue literal;
    long long aux = 0;
};
struct IrProgram {
    int version = 1;
    int cycleUs = 1000;
    std::vector<IrSymbol> symbols;
    std::vector<IrOp> ops;
    // 元件归属表（与 ops 同下标，空串 = 这条 Op 不归属任何画布元件）：调试器把
    // 画布断点的元件 id 折成 (seg,pc) 用的就是它。
    //
    // 为什么它跟着产物存盘而不是只活在上位机：设备装载期直接取这份 ops、不重编梯形图，
    // 而上位机过去是**另编一份**来折坐标的 —— 两份产物一旦不一致（例如工程文件里的
    // ir 是空的/过期的），断点就"发得出去、永远不停"或停错指令，是静默错误。
    // CODESYS 的口径是"位置由装载的那份产物回答"（图形编辑器只交出元件 id），
    // 所以这张表必须与它描述的 ops 同在一份产物里。
    // 设备侧不认识这个键（IrFromJson 容忍多余键），协议与设备代码零变更。
    std::vector<std::string> opOwners;
};

// IR JSON 互转，schema（literal 为浮点时追加 literalKind:"real"；缺省=整数，
// 旧工程与旧导出产物无需迁移即可加载）：
// { "version":1, "cycleUs":1000,
//   "symbols":[ {"name":"X0_0","type":"bool"} ],
//   "ops":[ {"op":1,"name1":"Y1","name2":"","name3":"","literal":0} ],
//   "opOwners":["", "R1/0", ...]（仅在非空时写出；条数与 ops 不符时按"没有表"丢弃）}
nlohmann::json IrToJson(const IrProgram& p);
bool IrFromJson(const nlohmann::json& j, IrProgram& out, std::string& err);

// Op 编号常量（runtime/stengine 共用）
namespace ir {
// 整数基础 Op（编号与 third_party/ladder/intcode.h 一致，irvm 解释器按同一
// 编号分派）：runtime 需要 5 号做"变量到变量"拷贝，此前只在 irvm 内部定义
constexpr int OP_SET_VAR_TO_LITERAL = 4;
constexpr int OP_SET_VAR_TO_VARIABLE = 5;
constexpr int OP_SERVO_MOVE = 105, OP_SERVO_HOME = 106, OP_SERVO_ENABLE = 107,
              OP_SERVO_JOG = 108, OP_SERVO_STOP = 109, OP_SERVO_PARAM = 110;
constexpr int OP_JMP = 111, OP_JMP_IF_BIT_CLEAR = 112, OP_JMP_IF_BIT_SET = 113,
              OP_ST_CALL = 114;
// 段结束标记（third_party/ladder/intcode.h 的 INT_END_OF_PROGRAM）。解释器的
// case 255 直接 `pc = n; return`，所以**任何被内联进段的 POU 体都必须先剥掉它** ——
// 否则调用点之后的语句整段不执行。跨语言内联（非 ST 的 FB/FUNCTION）依赖这个常量，
// 故提到 ir:: 而不是让宿主各自写 255。
constexpr int OP_END_OF_PROGRAM = 255;

// ---- 浮点（REAL/LREAL）Op 变体 ----
// 与整数版语义一一对应，但只读写浮点槽：类型分派在 codegen 期按声明类型完成
//（解释器不做隐式提升），因此整数路径的既有产物与行为逐字节不变。
// 比较类刻意落在 IF 组(50-59) 内：解释器的 IF 嵌套扫描（IsIfGroup）与梯形图侧
// INT_IF_GROUP 宏都按该区间计数，放到 130+ 会破坏 ELSE/END_IF 配对。
constexpr int OP_IF_FVAR_LES_LITERAL = 57;         // vars[n1] < literal(Real)
constexpr int OP_IF_FVAR_EQUALS_VARIABLE = 58;     // vars[n1] == vars[n2]（浮点）
constexpr int OP_IF_FVAR_GRT_VARIABLE = 59;        // vars[n1] > vars[n2]（浮点）

constexpr int OP_SET_VAR_TO_REAL = 130;  // vars[n1] := literal(Real)
constexpr int OP_FADD = 131, OP_FSUB = 132, OP_FMUL = 133, OP_FDIV = 134,
              OP_FMOD = 135;             // vars[n1] := vars[n2] <op> vars[n3]
constexpr int OP_FNEG = 136;             // vars[n1] := -vars[n2]
constexpr int OP_FSQRT = 137;            // vars[n1] := sqrt(vars[n2])
constexpr int OP_FVAR_TO_VAR = 138;      // vars[n1] := vars[n2]（浮点拷贝，保持实型）
// 类型转换（IEC 要求 REAL→整型显式；整型→REAL 可隐式加宽）
constexpr int OP_ITOR = 140;   // vars[n1] := (double)vars[n2]
constexpr int OP_RTOI = 141;   // vars[n1] := trunc(vars[n2])  实→整（向零取整）
constexpr int OP_ROUNDF = 142; // vars[n1] := round(vars[n2])  .5 远离零（不是银行家舍入）
constexpr int OP_CEIL = 144;   // vars[n1] := ceil(vars[n2])   实→整（向上取整）
constexpr int OP_FLOOR = 145;  // vars[n1] := floor(vars[n2])  实→整（向下取整）
// 浮点绝对值（内建函数 ABS 的实型变体）
constexpr int OP_FABS = 143;
// IEC 61131-3 算术函数（实型）：逐个命名而非用选择子，便于 IR 转储自解释
constexpr int OP_FSIN = 150, OP_FCOS = 151, OP_FTAN = 152,
              OP_FASIN = 153, OP_FACOS = 154, OP_FATAN = 155,
              OP_FEXP = 156, OP_FLN = 157, OP_FLOG = 158;
constexpr int OP_FPOW = 159;   // vars[n1] := pow(vars[n2], vars[n3])

// ---- 间接寻址（IEC 61131-3 4.2.2.1 / 7）----
// 指针值就是"变量槽编号 + 1"的整数（0 = NULL），由解释器的槽注册表分配；
// 因此指针可以像任何整型一样参与赋值/比较，且天然可序列化进 IR literal。
constexpr int OP_PTR_OF = 160;       // vars[n1] := &name2          （ADR/REF/&x）
constexpr int OP_DEREF_LOAD = 161;   // vars[n1] := vars[ *(name2) ]（p^ 作右值）
constexpr int OP_DEREF_STORE = 162;  // vars[ *(name1) ] := vars[n2]（p^ 作左值）

// ---- 字符串 Op（STRING/CHAR 与 WSTRING/WCHAR 共用；运行期以 std::string 承载）----
// 值的形态是"字符序列"，容量在赋值点由 aux 给出。窄串（STRING/CHAR）按**字节**数，
// 宽串（WSTRING/WCHAR）按**码点**数（IEC 的 WSTRING 存 Unicode 字符，LEN 是字符数）；
// 单位差别用 aux 的高位标记承载，而不是再造一套 OP_WSTR_*：两种形态的算子语义完全
// 同构（只有"数什么"不同），复制 14 个算子只会在日后各改一边时漂移。
// 宽串的字符序列用 UTF-8 承载：码点计数/切片由解释器按 UTF-8 边界走，且 UTF-8 的
// 字节序与码点序一致，所以 OP_IF_STR_LESS 的逐字节比较对 WSTRING 同样是"按字符码
// 比较"（这是 UTF-8 的设计性质，不是巧合；UTF-16 反而要额外处理代理对）。
constexpr long long kStrWideFlag = 1LL << 62;      // aux 高位：按码点计数
constexpr long long kStrCapMask = (1LL << 52) - 1; // 低 52 位：容量（0 = 不截断）
inline long long PackStrAux(long long cap, bool wide) {
    return (cap & kStrCapMask) | (wide ? kStrWideFlag : 0);
}
inline long long StrAuxCap(long long aux) { return aux & kStrCapMask; }
inline bool StrAuxWide(long long aux) { return (aux & kStrWideFlag) != 0; }

constexpr int OP_SET_VAR_TO_STR = 165;   // vars[n1] := literal(Str)，aux = 容量|宽标记
constexpr int OP_STR_ASSIGN = 166;       // vars[n1] := vars[n2]，aux = 容量|宽标记
constexpr int OP_STR_LEN = 167;          // vars[n1] := LEN(vars[n2])           整型结果
                                         // （aux 只带宽标记：决定数字节还是数码点）
constexpr int OP_STR_CAT = 168;          // vars[n1] := vars[n2] + vars[n3]
constexpr int OP_STR_LEFT = 169;         // vars[n1] := LEFT(vars[n2], vars[n3])
constexpr int OP_STR_RIGHT = 170;        // vars[n1] := RIGHT(vars[n2], vars[n3])
constexpr int OP_STR_FIND = 171;         // vars[n1] := FIND(vars[n2], vars[n3]) 1 基，0=未找到
                                         // （aux 只带宽标记：位置按字节还是码点）
// 窄串 ↔ 宽串转码（IEC 未定义具体编码，本项目约定：STRING 的字节按 Latin-1 码位
// 解释）。WSTRING_TO_STRING 遇到 > 0xFF 的码点无法表示：告警一次并以 '?' 代替，
// 而不是静默丢弃。
constexpr int OP_STR_TO_WSTR = 180;      // vars[n1](宽) := Latin-1→UTF-8(vars[n2])
constexpr int OP_WSTR_TO_STR = 181;      // vars[n1](窄) := UTF-8→Latin-1(vars[n2])
// 日期时间族 ↔ 文本（IEC 的 TIME_TO_STRING / STRING_TO_TIME / DATE_TO_STRING …）。
// 文本形态就是 IEC 字面量的"体"（去掉类型前缀），与词法层折叠字面量用的是同一份
// 换算（common/TimeText），所以 STRING_TO_x(TIME_TO_STRING(v)) == v 天然成立。
// aux = 种类：0=TIME(ms) 1=DATE(天) 2=TOD(当日 ms) 3=DT(纪元 ms)。
constexpr int OP_TIME_FORMAT = 182;      // vars[n1](str) := 文本(vars[n2])
constexpr int OP_STR_TO_TIME = 183;      // vars[n1](int) := 解析 vars[n2] 的日期时间文本
// 逻辑时钟（毫秒）：vars[n1] := 解释器累计的周期时长。标准库的定时器要用时间源，
// 而 IEC 没有统一的"取当前时间"函数（matiec 用 {__SET_VAR(...,__CURRENT_TIME)}
// 这个内部 pragma 把 C 运行时的时钟灌进 FB 的 CURRENT_TIME 变量）。这里给一个
// 显式、可测的版本：按**基周期推进**而不是墙上时钟，所以 selftest 与调试器单步
// 里定时器照样确定性复现；要换墙上时钟只改 IrInterpreter::SetCycleTimeUs 的来源。
constexpr int OP_TIME_NOW = 184;         // vars[n1](int) := 当前逻辑时钟（ms）
// BCD（压缩十进制）互转：半字节 0..9 表示一位十进制。语义照 matiec 的
// __bcd_to_uint / __uint_to_bcd / __test_bcd（lib/C/iec_std_lib.h:701-727）。
// 非法半字节（>9）在参考里是"ENO 置假、结果 0"；本项目还没有运行期 ENO 通道
// （见审计 §19.4），所以这里按既有故障口径：告警一次 + 结果为 0。
constexpr int OP_BCD_TO_BIN = 185;       // vars[n1](int) := BCD 解码(vars[n2])
constexpr int OP_BIN_TO_BCD = 186;       // vars[n1](int) := BCD 编码(vars[n2])
// 枚举转换的"无匹配"故障点：stengine 把 <E>_TO_x / x_TO_<E> 展开成"逐值比较 +
// 命中即写结果"的序列，全部不命中时走到这里。参考在同一位置写的是 `ENO := FALSE`
// （create_enumtype_conversion_functions.cc 生成的 ST 函数体），本项目还没有运行期
// ENO 通道（见审计 §19.4），所以按既有故障口径：告警一次并停止本段。
// name1 = 完整告警文本（不参与变量解析）。
// 调用上下文的 ENO 栈：StLink 每次展开一个 POU 体，都在体的两端发这一对
//（被调方有 ENO 形参才发）。解释器遇到运行期故障时，把**栈上全部** ENO 置 0
// 再停止本段 —— IEC 的"一处失败，整条调用链都失败"在文本语言里的落法。
constexpr int OP_ENO_PUSH = 188;         // name1 = 当次调用的 ENO 槽名
constexpr int OP_ENO_POP = 189;          // 该次调用正常结束，弹出上下文

// 任务控制服务（IEC 61131-3 的 t.STOP()/t.START()/t.RESET()）：name1 = 任务名，
// aux = 0 STOP / 1 START / 2 RESET。真做不做由宿主的回调决定（见
// IrInterpreter::SetTaskControl）—— 解释器自己不懂调度，所以**没有回调时是故障**
// 而不是静默跳过（编辑器仿真正属于没通道的情形）。
constexpr int OP_TASK_CTL = 190;

constexpr int OP_TRAP_ENUM = 187;        // 无条件故障：name1 = 消息
// 下面两个是**条件 Op**：与 50-59 同属 IF 组，参与 ELSE/END_IF 的嵌套计数
// （见 intcode.h 的 INT_IF_GROUP 与 IrInterpreter 的 IsIfGroup，两处区间须一致）。
constexpr int OP_IF_STR_EQUALS = 172;    // vars[n1] == vars[n2]（字符串）
constexpr int OP_IF_STR_LESS = 173;      // vars[n1] <  vars[n2]（字符串）
// 字符串与数值的互转（IEC 的 TO_STRING / <整数>_TO_STRING / STRING_TO_<整数>）。
// 解析失败（STRING_TO_INT("abc")）结果取 0 并告警一次：标准未定义非法文本的
// 数值结果，静默给个像样但错的数比报错更糟。
constexpr int OP_STR_TO_INT = 175;       // vars[n1](int) := 解析 vars[n2] 的数值
constexpr int OP_STR_TO_REAL = 176;      // vars[n1](real) := 解析 vars[n2] 的数值
constexpr int OP_STR_FROM_INT = 177;     // vars[n1](str) := 十进制(vars[n2])，aux = 容量
constexpr int OP_STR_FROM_REAL = 178;    // vars[n1](str) := 最短往返表示(vars[n2])，aux = 容量
// 子界（INT(0..100) 一类）的**运行期**越界陷阱：常量赋值在编译期就查住了，变量→
// 变量的值只有跑起来才知道，所以必须在赋值点前插一条检查。越界 = 运行期故障，
// 与下标越界/空指针解引用同口径：告警一次并停止本段（不把越界值写进变量，
// 也不静默取模 —— 后者会让下一周期拿着被篡改的值继续算）。
constexpr int OP_TRAP_RANGE = 179;       // name1 = 待查值；name2 = 目标变量名（只为文案）；
                                         // literal = 下界，aux = 上界
// ST 结构体/数组元素访问（stengine 生成；解释器维护"名字缓冲"拼出运行时变量名，
// 例：arr[i].x → BASE "arr" / APPEND_IDX i / APPEND_STR ".x" / LOAD dest，
// 平面名为 "arr[2].x"（下标为运行期值的十进制）。每次访问都以 BASE 重置缓冲，
// 因此表达式内多次元素访问互相不干扰。
constexpr int OP_ELEM_BASE = 120;        // name1 = 名字缓冲初值（常量前缀段）
constexpr int OP_ELEM_APPEND_STR = 121;  // name1 = 追加的常量段（StLink 重定址豁免！片段非法标识符）
constexpr int OP_ELEM_APPEND_IDX = 122;  // name1 = 下标变量名（追加 "[" + 十进制值 + "]"）；
                                         // literal 打包维度边界 [lo,hi]（各 32 位二补码，
                                         // PackElemBounds/UnpackElemBounds）供运行时越界检查；
                                         // literal==0 表示不检查（[0..0] 数组/旧产物）
constexpr int OP_ELEM_LOAD = 123;        // name1 = 目标；vars[name1] := vars[缓冲]
constexpr int OP_ELEM_STORE = 124;       // name1 = 源；vars[缓冲] := vars[name1]
constexpr int OP_ISQRT = 125;            // name1 = dest, name2 = src（整数平方根，向下取整）
// 指针基址：把元素缓冲里的**指针槽名**（值为槽编号+1）替换成被指向变量的基名
// （slotNames_[值-1]），后续 APPEND/LOAD/STORE 照旧。stengine 的 p^[i] / p^.field /
// pp^^[i] 经此落地：多级就是本 Op 连续多次（中间层名字指向的仍是指针槽）。首段的
// name1 = 指针槽名（省掉前置 ELEM_BASE）；链式后续段 name1 为空 = 读当前缓冲（上一
// 层解析出的中间指针槽名）。空指针/悬垂值按故障停段（与 OP_DEREF_LOAD 同判据）。
constexpr int OP_ELEM_VBASE = 126;

// ---- 数据处理指令族（信捷 XDPPro 对齐；190 以上为 stengine 专用扩展区）----
// 纯函数族（信捷"数据处理/数学函数"组；每个都是 name1=目标 的表达式求值）：
constexpr int OP_SEXT = 191;             // vars[n1] := 对 vars[n2] 低 literal 位符号扩展
constexpr int OP_ZEXT = 192;             // vars[n1] := vars[n2] & 低 literal 位全 1 掩码
constexpr int OP_BITS_TO_REAL = 193;     // real[n1] := 以 vars[n2] 低 32 位为 IEEE754 单精度位型
constexpr int OP_REAL_TO_BITS = 194;     // vars[n1] := real[n2] 的 IEEE754 单精度位型
constexpr int OP_SWAP_BYTES = 195;       // vars[n1] := vars[n2] 低 aux(2/4) 字节序反转（SWAP/DSWAP）
constexpr int OP_POPCNT = 196;           // vars[n1] := vars[n2] 置 1 位计数（信捷 SUM）
constexpr int OP_RAND = 197;             // vars[n1] := [0, literal) 均匀伪随机数（信捷 RAND）
constexpr int OP_NUM_TO_HEX = 198;       // str[n1] := vars[n2] 的十六进制文本，aux = 位宽（4/8 半角数字）
constexpr int OP_HEX_TO_NUM = 199;       // vars[n1] := 解析 str[n2] 的十六进制文本（0x/16# 前缀可选）
constexpr int OP_BIT_TEST = 200;         // vars[n1] := (vars[n2] >> vars[n3]) & 1（信捷 BON）
constexpr int OP_REAL_IS_OK = 201;       // vars[n1] := real[n2] 有限（非 NaN/±Inf）? 1 : 0（信捷 FloatCheck）
// 64 位位模式复制（XDPPro"数据处理/位模式复制"组的 LREAL 档，4 个入口共用这两个 Op）：
// 与 193/194 同形，只是位宽取满 —— IEEE754 双精度位型要 64 位整数承载，
// 32 位那份做不到（会把高 32 位截掉）。
constexpr int OP_BITS_TO_LREAL = 244;    // real[n1] := 以 vars[n2] 的 64 位为 IEEE754 双精度位型
constexpr int OP_LREAL_TO_BITS = 245;    // vars[n1] := real[n2] 的 IEEE754 双精度位型
// 按位取反（位串语义）。与 OP_NOT(27) 分开是有意的：
//   · OP_NOT 是**逻辑非**（!x → 0/1），它是 ST 里 !、边沿检测、布尔归一化的承重
//     原语，改语义会波及十几处降级；
//   · IEC 61131-3 对位串/整型的 NOT 要求**按位取反**（结果类型 = 操作数类型）。
// 两者对 BOOL 等价、对 WORD/DWORD/LINT 等不等价，故分成两个 Op。
// literal = 声明位宽（8/16/32/64…）。literal 缺省/非法时按 64 位存储宽度取反，
// 与 ROL/ROR 的缺省口径一致。位宽由 codegen 按声明类型下传（ST）或由宿主在装载期
// 按声明表补注（LD/FBD：元件只存变量名，编译期拿不到类型）。
constexpr int OP_BIT_NOT = 246;          // vars[n1] := ~vars[n2]，在 literal 位宽内取反

// 数组批量运算族（信捷"数组批量运算"组 + 传送族的块指令）。数组以**基名**寻址：
// 元素槽是 "基名[i]" 文本键（与 OP_ELEM_* 的运行期元素名同构），aux = 首维下界
// （ARRAY[0..7] 与 ARRAY[1..8] 的元素键都按声明下界起算），literal = 元素个数。
// 目标/源实参必须是数组变量名（codegen 期校验，不落临时槽 —— 拷贝临时槽只会
// 复制到不存在的基名槽，这正是"数组实参经 $st 临时槽传递全部丢值"的教训）。
constexpr int OP_ARY_ADD = 202;          // D[i] := S1[i] + S2[i]
constexpr int OP_ARY_SUB = 203;          // D[i] := S1[i] - S2[i]
constexpr int OP_ARY_MUL = 204;          // D[i] := S1[i] * S2[i]
constexpr int OP_ARY_DIV = 205;          // D[i] := S1[i] / S2[i]（除零 = 0，同整数除法口径）
constexpr int OP_ARY_MOD = 206;          // D[i] := S1[i] mod S2[i]（模 0 = 0）
constexpr int OP_ARY_AND = 207;          // D[i] := S1[i] and S2[i]
constexpr int OP_ARY_OR = 208;           // D[i] := S1[i] or  S2[i]
constexpr int OP_ARY_XOR = 209;          // D[i] := S1[i] xor S2[i]
constexpr int OP_ARY_MAX = 210;          // vars[n1] := max(S[i])
constexpr int OP_ARY_MIN = 211;          // vars[n1] := min(S[i])
constexpr int OP_ARY_SUM = 212;          // vars[n1] := Σ S[i]
constexpr int OP_ARY_AVE = 213;          // real[n1] := Σ S[i] / n（实型均值）
constexpr int OP_ARY_SORT = 214;         // S[1..n] 原地升序排序（D := S，name2 = 基名）
constexpr int OP_ARY_SEARCH = 215;       // vars[n1] := S 中首个等于 vars[n3] 的 1 基序号，无则 0
constexpr int OP_ARY_COPY = 216;         // BMOV：D[i] := S[i]（整槽拷贝，kind 保持）
constexpr int OP_ARY_FILL = 217;         // FMOV：D[i] := vars[n2]（整槽拷贝，kind 随来源）
constexpr int OP_XCH = 218;              // 交换 vars[n1] ↔ vars[n2]（信捷 XCH，整槽交换）
constexpr int OP_WTOB = 219;             // D[2k-1] := S[k] 低字节；D[2k] := S[k] 高字节（字拆字节）
constexpr int OP_BTOW = 220;             // D[k] := S[2k-1] | S[2k]<<8（字节拼字）

// ---- 扩展指令库（日期和时间 / 字符串 / 文件操作）的宿主能力。命名带 STR_/FILE_/
// SYS_ 前缀与 IEC 标准 op 区分；约定与字符串族一致：aux = PackStrAux(容量, 宽)，
// 宽串按码点处理。文件族用句柄表（解释器内 FILE* 映射，句柄 1 基、0 = 失败）。
constexpr int OP_SYS_EPOCH_MS = 221;     // vars[n1](int) := 墙上时钟 本地 epoch 毫秒
constexpr int OP_SYS_SET_CLOCK = 222;    // vars[n1] := 按 vars[n2](epoch ms) 设置本地时钟，成功 1/0
constexpr int OP_STR_CASE = 223;         // vars[n1] := 大/小写(vars[n2])；name3 = "U"/"L"；aux = 容量|宽
constexpr int OP_STR_TRIM = 224;         // vars[n1] := 去空白(vars[n2])；name3 = "L"(左)/"R"(右)；aux = 容量|宽
constexpr int OP_STR_BYTE_SUM = 225;     // vars[n1](int) := Σ 各字节值(vars[n2])（StringSum）
constexpr int OP_STR_BYTE_LEN = 226;     // vars[n1](int) := 字节数(vars[n2])（宽串按 UTF-8 编码后）
constexpr int OP_STR_ADD_DELIM = 227;    // vars[n1](str) := 千分位文本(vars[n2](real))；name3 = ""(REAL)/"L"(LREAL)
constexpr int OP_STR_SUB_DELIM = 228;    // vars[n1](real) := 去千分位/空白解析(vars[n2])；name3 = ""(REAL)/"L"
// 文件族：name2/name3 是**变量名**（值在槽里），不是字面量 —— 文件名/句柄都是运行期值。
constexpr int OP_FILE_OPEN = 229;        // vars[n1] := 句柄(0=失败)；name2 = 文件名，name3 = 模式 "r"/"w"/"a"
constexpr int OP_FILE_CLOSE = 230;       // vars[n1] := 成功 1/0；name2 = 句柄变量名
constexpr int OP_FILE_GETS = 231;        // vars[n1](str) := 一行(去换行，EOF = 空)；name2 = 句柄；aux = 容量|宽
constexpr int OP_FILE_EOF = 232;         // vars[n1] := EOF 1/0；name2 = 句柄变量名
constexpr int OP_FILE_PUTS = 233;        // vars[n1] := 成功 1/0；name2 = 句柄；name3 = 串变量名（写一行）
constexpr int OP_FILE_SEEK = 234;        // vars[n1] := 成功 1/0；name2 = 句柄；name3 = 位置变量名
constexpr int OP_FILE_TELL = 235;        // vars[n1] := 位置(-1 = 失败)；name2 = 句柄变量名
constexpr int OP_FILE_COPY = 236;        // vars[n1] := 成功 1/0；name2 = 源文件，name3 = 目标文件
constexpr int OP_FILE_REMOVE = 237;      // vars[n1] := 成功 1/0；name2 = 文件名
constexpr int OP_FILE_RENAME = 238;      // vars[n1] := 成功 1/0；name2 = 旧名，name3 = 新名
constexpr int OP_DIR_CREATE = 239;       // vars[n1] := 成功 1/0；name2 = 目录名
constexpr int OP_DIR_REMOVE = 240;       // vars[n1] := 成功 1/0；name2 = 目录名
constexpr int OP_FILE_FIND = 241;        // vars[n1](str) := 匹配列表(换行分隔)；name2 = 模式；aux = 容量
// FileWriteVar2/FileReadVar2 的值槽形态：aux 高 8 位 = 类型（0 整 / 1 实 / 2 串），
// 低 52 位仍是容量（串形态用）。
constexpr long long kFileValKindShift = 56;                 // aux 高 8 位
constexpr long long kFileValKindMask = 0xFFLL << kFileValKindShift;
inline long long PackFileValAux(long long kind, long long cap) { return (kind << kFileValKindShift) | cap; }
inline long long FileValKind(long long aux) { return (aux & kFileValKindMask) >> kFileValKindShift; }
constexpr int OP_FILE_WRITE_VAL = 242;   // vars[n1] := 成功 1/0；name2 = 句柄；name3 = 值变量名；aux = 类型|容量
constexpr int OP_FILE_READ_VAL = 243;    // vars[name1] := 读到的值；name2 = 句柄；aux = 类型|容量

// ---- MC 运动控制原语族（FR-6/FR-7；__MC_* ST 内建函数的产码目标）----
// 编号 260 起：既有最大 Op 为 245（244/245 是 64 位位模式复制），246-259 仍是
// 隔离带，255 是 INT_END_OF_PROGRAM（third_party/ladder/intcode.h），
// IF 组 50-59 亦不冲突。
// 解释器只做"搬运"：整型/浮点参数先经各自的 STAGE Op 按参数槽号暂存（LREAL 走
// 浮点暂存，绝不压成整数），OP_MC_CMD 把整包打成 rt::McCommand 投给运动宿主
//（IrInterpreter::SetMotionHost）；命令语义/仲裁在 motion 层，解释器不解释。
constexpr int OP_MC_STAGE_I = 260;       // literal=参数槽号（kMcArg*）；vars[name1](整) → 整型暂存
constexpr int OP_MC_STAGE_R = 261;       // literal=参数槽号（kMcRArg*）；real[name1] → 浮点暂存
constexpr int OP_MC_CMD = 262;           // literal=McCmdKind；name1=位置向量 LREAL 数组基名
                                         // （""=无向量），aux=向量元素数；
                                         // name2=立即整数结果槽（""=无），
                                         // name3=立即浮点结果槽（""=无）
constexpr int OP_MC_GET_I = 263;         // vars[n1] := host.getI(vars[n2] 轴号, literal selector)
                                         // name3 非空时 selector 改为 vars[name3]（运行期值）
constexpr int OP_MC_GET_R = 264;         // real[n1] := host.getR(vars[n2] 轴号, literal selector)
                                         // name3 规则同 263

// 执行块（LD 的 ELEM_EXEC）描述 Op：literal = 片段序号，代码文本随 IR 的
// ir["execSnippets"] 旁路带出（与 opOwners 同一通道：不进工程文件、不下发设备）。
// 它是**上位机展开用的占位**，由宿主在 BuildPou 里就地换成真实 Op 序列（用与 LD 同一张
// 工程声明表编，作用域 = 所在页的变量，照 CODESYS 的 Execute Box：文本内联在本网络元素上、
// 按所在 POU 解析，见 [B]InsertExecuteBoxCommand / STSnippetMetaObject）。
// 解释器**永远不该看到它** —— 展开失败必须致命，落到"未知 Op"就是"调用点之后整段静默
// 不执行"那种最难查的错（同 OP_END_OF_PROGRAM 的那条教训）。编号与 intcode.h 的
// INT_EXEC_ST 同号（描述 Op 一律两侧同号，见 OP_ST_CALL = 114）。
constexpr int OP_EXEC_ST = 265;

// MC 命令子码（stengine 产码与 irvm/宿主分派的共同契约；FR-6）。
enum class McCmdKind : long long {
    None = 0,
    // 单轴（__MC_POWER 与 __MC_MOVE 的 cmd 子码）
    Power = 1,
    MoveAbs, MoveRel, MoveVel, MoveAdd, MoveSuper,
    Halt, Stop, Reset, Home, SetPos, JogFwd, JogBack,
    // JogFwd/JogBack 为规格列出的具名子码；JogLevel 是 MC_Jog 电平统一入口：
    // iargs[kMcArgI1] 方向掩码（bit0=正转, bit1=反转，0=两电平皆撤），宿主每拍
    // 调 SetJog。ReleaseStop 供 MC_Stop 的 Execute 下降沿解除轴锁定。
    JogLevel, ReleaseStop,
    // 探针（__MC_PROBE / __MC_PROBE_ABORT；触发位置在 rargs[kMcRArgR1]）
    ProbeArm = 21,
    ProbeAbort,
    // SDO 读写（__MC_SDO_R/W/RB/WB；ParameterNumber 打包字在 iargs[kMcArgI1]）
    SdoRead = 31,
    SdoWrite,
    SdoReadBool,
    SdoWriteBool,
    // 轴组（__MC_GRP_CMD；位置向量在 vector 字段，cmd 子码在 iargs[kMcArgCmd]）
    GrpPower = 40,
    GrpMoveDirect,
    GrpMoveLinear,
    GrpMoveCircular,
    GrpStop,
    GrpHalt,
    GrpInterrupt,
    GrpContinue,
    GrpSetOverride,
    GrpSetPos,
    GrpHome,
    GrpReset,
    // 主从（__MC_GEAR/__MC_CAM/__MC_PHASE/__MC_CAM_SELECT）
    // 占 60 区：40 区轴组有 12 个命令到 51，50 会与之撞码。
    GearIn = 60,
    GearInPos,
    GearOut,
    CamSelect,
    CamIn,
    CamOut,
    Phasing,
};

// McCommand 参数槽号锚点（stengine 产码与 irvm 解包的共同契约；各 FB 原语按
// FR-6 的引脚序把实参 STAGE 到固定槽，具体命令只取自己关心的槽）。
constexpr int kMcArgAxis = 0;            // 主轴/本组 id（DINT，AXIS_REF.Id）
constexpr int kMcArgAxis2 = 1;           // 第二轴/从轴 id（主从类、圆弧辅助）
constexpr int kMcArgCmd = 2;             // 命令子码：cmd/dir/BufferMode/edge 等
constexpr int kMcArgI1 = 3;              // 其余整型参数（enable 掩码/param 打包字…）
constexpr int kMcArgI2 = 4;
constexpr int kMcArgI3 = 5;
constexpr int kMcArgI4 = 6;
constexpr int kMcRArgPos = 0;            // 位置（工程单位 LREAL，MC_MoveAbsolute/Relative…）
constexpr int kMcRArgVel = 1;            // 速度
constexpr int kMcRArgAcc = 2;            // 加速度
constexpr int kMcRArgDec = 3;            // 减速度
constexpr int kMcRArgJerk = 4;           // Jerk（本版保留，不影响梯形曲线）
constexpr int kMcRArgR1 = 5;             // 其余浮点参数（trigger/syncPos/phase/override…）

// OP_ELEM_APPEND_IDX 的维度边界打包/解包（lo/hi 各占 32 位；lo、hi 需在
// int32 范围内）。lo==hi==0 时打包结果为 0，与"无边界"同值 —— 该退化情形
// 放弃运行时检查，换取得 literal==0 作为旧编译产物的兼容哨兵。
inline long long PackElemBounds(long long lo, long long hi) {
    return (static_cast<unsigned long long>(static_cast<unsigned int>(lo)) << 32) |
           static_cast<unsigned long long>(static_cast<unsigned int>(hi));
}
inline bool UnpackElemBounds(long long lit, long long* lo, long long* hi) {
    if (lit == 0) return false;
    const unsigned long long u = static_cast<unsigned long long>(lit);
    *lo = static_cast<int>(static_cast<unsigned int>(u >> 32));
    *hi = static_cast<int>(static_cast<unsigned int>(u & 0xFFFFFFFFULL));
    return true;
}
// INT_SERVO_PARAM 槽位
constexpr int SP_POS = 0, SP_SPEED = 1, SP_ACC = 2, SP_DEC = 3, SP_ABS = 4, SP_ENABLE = 5;
} // namespace ir

} // namespace ladderapp
