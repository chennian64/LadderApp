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

    long long i = 0;
    double d = 0;
    std::string s;
    Kind kind = Kind::Int;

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

// 值的显示文本（单一事实源：在线监控表、ST 运行值芯片、调试器监视表共用）。
// 只按值形态给结论会丢信息（REAL 显示成整数、字符串显示成 0），所以 iecType 用来
// 决定 BOOL 的 TRUE/FALSE 与字符串的引号形态（'…' 窄串 / "…" 宽串）。
std::string ShortestRealText(double v);
std::string FormatIecValueText(const IrValue& v, const std::string& iecType);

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
};

// IR JSON 互转，schema（literal 为浮点时追加 literalKind:"real"；缺省=整数，
// 旧工程与旧导出产物无需迁移即可加载）：
// { "version":1, "cycleUs":1000,
//   "symbols":[ {"name":"X0_0","type":"bool"} ],
//   "ops":[ {"op":1,"name1":"Y1","name2":"","name3":"","literal":0} ] }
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
