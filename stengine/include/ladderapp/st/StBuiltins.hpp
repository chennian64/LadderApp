#pragma once
// stengine 模块：IEC 61131-3 **标准函数 lowering 的唯一一份实现**。
//
// 为什么单独有这一层：标准函数（ABS/MIN/MAX/SEL/MUX/LIMIT/SQRT/TRUNC…/三角/位移/
// LEN/FIND…）在 IR 层不是"一条 Op"，而是一小段序列 —— MIN 是"比较 + 条件跳转"的链，
// SEL 是 IF 组，整数幂要展开成逐次乘法。这段序列以前只写在 `StCodegen::EmitCall` 里，
// IL 侧要支持同一批函数就只能照抄一份。本项目为"两份实现各自漂移"付过学费
// （编辑器与运行时各拼一份外部变量表，结果同一个名字在两边判出不同类型，见
// IlEngine.hpp 的头注释），所以这里把序列本身收成一处，两侧只各自提供
// "第 i 个实参在哪个槽、是什么形态"与"把 Op 发进我自己的缓冲"。
//
// 为什么用**回调结构**而不是虚基类（这不是风格偏好，是两条会出错的机制）：
//   1) 虚函数的默认实参是**静态绑定**的：经基类引用调用时取基类声明里的默认值，
//      派生类改了默认值也不会生效 —— 于是 `Emit(op, n1)` 少写的那个参数可能按
//      错误的一侧取值，编译照过、发出的 Op 是错的。
//   2) `[[noreturn]]` 不进虚表：把 Fail 做成虚函数后，调用方不再知道它不返回，
//      一旦哪个宿主实现真的返回了，共享单元会带着半截状态继续产码。
// 因此约定写死在这里：宿主自己抛异常（ST 的 StDiag / IL 的 FailAt），而共享单元
// 在调用 fail 之后**立刻 return false**，两头都不依赖"不返回"这个假设。
//
// 覆盖面（判据只有一条：名单里的名字在 StCodegen.cpp 的实现里必须有产码分支）：
//   ABS/SQRT、MIN/MAX/LIMIT、SEL/GATE/MUX、SHL/SHR/ROL/ROR、
//   TRUNC/ROUND/CEIL/FLOOR、SIN/COS/TAN/ASIN/ACOS/ATAN/EXP/LN/LOG、LEN/FIND、
//   EXPT（ST 侧的 `**` 运算符也走这里，两种写法共用一份产码）、
//   返回字符串的 CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE（受
//   StBuiltinOps::wantStringSlot 门控，见下）。
// **没搬进共享层**的族仍在各自的语言侧发射，列出来免得被当成已共享。
// 注意"没共享"不等于"另一边不支持" —— 两门语言都接通了，只是各自发一份：
//   - 地址族 ADR/REF/LOC/DREF 与 BITADR/BYTEADR/WORDADR/DWORDADR/LWORDADR：
//     它们要的是变量的**访问路径**而不是值，而共享层只认"槽名 → 槽名"。
//     ST 侧在 `StCodegen::EmitCall`、IL 侧在 `IlEngine::EmitAddrFamily`，
//     两侧判据逐条对齐（同一段源码在两种语言里必须给出同样的结论）。
//     之所以不硬并：ST 拿的是 AccessPath（带 hasBit/bit 与结构体展开后的平面名），
//     IL 拿的是 Operand::access（带 pieces/hasVarIdx 与 FB 扁平名），中间表示不同。
//   - 转换族 `<A>_TO_<B>` / `ANY_TO_<B>` / `TO_<B>`：要常量折叠、枚举表、BCD 宽度，
//     需要的是"实参的静态类型与常量值"这一整层查询，不是现在的形态查询。
//     （IL 侧已接，走 `IlEngine::EmitConvCall`。）
//   - 扩展 `__TIME_MS`（IEC 没有统一的取时函数，非标准，留在 ST 侧）与信捷数据
//     处理族（AS_HEX/FROM_HEX/SEXT/ZEXT/SUM/BON/SWAP/RAND/数组批量族）—— 非标准的
//     东西不进共享单元，共享层只装 IEC 的那一份。
#include <cstddef>
#include <functional>
#include <string>
#include <utility>
#include <vector>

#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/st/StEngine.hpp"  // StBasicType / StBasicTypeInfo（基本类型表是公共的）

namespace ladderapp {
namespace st {

// 枚举类型的形状：转换族的 `<E>_TO_INT` / `INT_TO_<E>` / `<E>_TO_STRING` 那一支要的
// 是用户声明的那张表（枚举不进基本类型表，所以只能由宿主给）。values 按声明顺序，
// canonName 是**声明处的大小写原文** —— 文本形态 'COLOR#RED' 用它，不用用户写的大写。
struct StEnumShape {
    std::vector<std::pair<std::string, long long>> values;
    std::string canonName;
};

// 实参的**类型身份**（转换族要的东西，形态之外的另一半）。
// name 是声明处的类型名（诊断文案与枚举查表用它；字面量/未标注给空串）；
// basic 是基本类型身份 —— 两者不能互推：指针的 name 是被指类型名（`REF_TO INT` 的
// name 是 "INT"），而它在转换侧必须按"不是基本类型"处理，所以身份由宿主直接给。
struct StArgType {
    std::string name;
    StBasicType basic = StBasicType::Unknown;
};

// 共享 lowering 对宿主提供的全部能力。这些查询都不求值、不发 Op（只问类型与
// 字面量），求值只发生在 argSlot 上。
struct StBuiltinOps {
    enum Form { Int = 0, Real = 1, Str = 2 };

    // ---- 实参查询 ----
    // 第 i 个实参求值后落在哪种形态的槽里（字符串/浮点/整数与位串）
    std::function<Form(std::size_t)> argForm;
    // 第 i 个实参是不是宽字符族（WSTRING/WCHAR）：LEN/FIND 的长度与定位按码点数
    std::function<bool(std::size_t)> argWide;
    // 布尔条件实参的类型检查（SEL/GATE 的选择输入 G：IEC 不做真值转换，必须 BOOL）
    std::function<void(std::size_t, const char*)> requireBool;
    // 第 i 个实参是不是**编译期常量整数**（EXPT 的整数幂路径要按指数的值展开成
    // 逐次乘法，值不是运行期算出来的）；不是常量则返回 false，*out 不写。
    std::function<bool(std::size_t, long long*)> constInt;
    // 同上，实型字面量（转换族的"目标为实型"侧要按常量直接落成浮点槽；实→整的
    // 常量折叠要按向零取整读它）。
    std::function<bool(std::size_t, double*)> constReal;
    // 第 i 个实参的类型身份（名字 + 基本类型）。转换族的具名形式、BCD 的宽度推断、
    // 枚举那一侧的查表都问它；形态问 argForm，两者不是一回事。
    std::function<StArgType(std::size_t)> argType;
    // 类型名 → 枚举表（`<E>_TO_INT` / `INT_TO_<E>` / `<E>_TO_STRING` 那一支）。
    // 不是枚举返回 false。**"同一个枚举"按 canonName 比**：别名指向同一枚举时算
    // 同一个（值表是按值传出的，指针身份到不了这一层）。
    std::function<bool(const std::string& typeName, StEnumShape* out)> enumShape;

    // ---- 求值与产出 ----
    // 求值第 i 个实参到指定形态，返回承载它的槽名。整型实参要 Real 形态时由宿主
    // 插一条 OP_ITOR 隐式加宽（IEC 允许 INT→REAL，反向必须显式转换）。
    std::function<std::string(std::size_t, Form)> argSlot;
    std::function<std::string()> newTemp;
    // 发一条 IR Op 进宿主自己的缓冲，返回它在缓冲里的下标（MIN/MAX/LIMIT 的
    // 条件跳转要回填）
    std::function<long long(int op, const std::string& name1, const std::string& name2,
                            const std::string& name3, const IrValue& literal,
                            long long aux)> emit;
    std::function<long long()> here;
    std::function<void(long long opIndex, long long target)> fixup;
    // 语义错误：位置由宿主决定（ST 用调用点的行列，IL 用那条指令的行列）。
    // 调用方必须把它当"不返回"来用，但共享单元仍会在调用后 return false 兜底。
    std::function<void(const std::string& message)> fail;
    // 同上，但位置归第 i 个实参（MIN/MAX 的候选值混类型要点名**那个实参**的位置）
    std::function<void(std::size_t, const std::string& message)> failArg;

    // ---- 调用侧要的结果形态 ----
    // 默认 false = "要一个数值结果"：与搬移前 `StCodegen::EmitCall` 的上下文一致。
    // 置 true = "要一个字符串槽"：ST 侧是 `EmitStringExpr` 里的那条分流，IL 侧是内建
    // 函数当指令用（结果进累加器，形态跟着实参）。**只有这个标记打开时**，
    // CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE 才会被本单元认下 —— 否则
    // `n := CONCAT('a','b')` 这类"数值上下文里出现字符串函数"会拿到一个字符串槽，
    // 把真正的类型错误盖掉（赋值侧那条判据就没机会说话了）。
    bool resultIsString = false;
};

// 这个名字是否由本单元负责（调用侧按它分流，别再自己抄一张名字表）
bool IsSharedBuiltinName(const std::string& callee);

// ---- 转换族的名字规格 ----
// IEC 61131-3 只有 `<源>_TO_<目标>` 与 `ANY_TO_<目标>` 两种拼法；`TO_<目标>` 是各家
// 运行时的通用简写，本项目按别名接受（目标类型是否受支持仍由产码侧给精确报错）。
// BCD 那一组（`<BIN>_TO_BCD[_<BITS>]` / `<BITS>_BCD_TO_<BIN>` / 两种简写）也是**名字
// 上的前后缀**，不是可声明类型 —— 拼法解析归这一层，宽度归一化在下面转换时做。
// 这份解析是 ST 与 IL 共用的唯一出处：两边各自 split 一遍 "_TO_"，早晚一个认
// `INT_TO_TO_REAL` 另一个不认。
struct StConvSpec {
    std::string srcName;   // 大写源类型名，或 "ANY"
    std::string dstName;   // 大写目标类型名
    bool anySrc = false;   // ANY_TO_ / TO_（不带类型守卫，截断是合法语义）
};
// 是转换族的名字则填 out 并返回 true。只认**一处** "_TO_"，且两端都不为空。
bool ParseIecConvName(const std::string& callee, StConvSpec* out);

// 标准函数的**形参名表**出口。表本身在 StParser.cpp 里（唯一事实源是 matiec 的
// VAR_INPUT 段声明），ST 的命名实参对位用它；IL 的内建函数调用也必须用同一张，
// 否则同一个 `f(IN1 := , IN2 := )` 在两种语言里按两张表判，就又是"编辑器说行、
// 装载期说不行"那一类。返回 false = 这个名字没有登记（用户 POU 交给签名对位）。
bool BuiltinCallFormals(const std::string& callee, std::size_t argc,
                        std::vector<std::string>* out);

// 产码。认下来的名字返回 true 并把**结果槽名**写进 result —— 结果一律是新临时量，
// 不会是某个实参本身（`MIN(a, b)` 把结果写进 a 是这类 lowering 最容易犯的错）。
// 不认的名字返回 false，result 不变，调用方继续走它自己的分支。
bool EmitSharedBuiltin(const std::string& callee, std::size_t argc, StBuiltinOps& ops,
                       std::string& result);

// ---- 转换族（`<Src>_TO_<Dst>` / `ANY_TO_<Dst>` / `TO_<Dst>` / BCD 那一组）----
// 与 EmitSharedBuiltin 同一层、同一套约定：判据与文案只有一份，宿主只答"实参声明
// 叫什么、是不是常量、这个名字是不是枚举"。spec 由 ParseIecConvName 给出。
// 认下来就把结果槽写进 result 并返回 true；两侧有一侧既不是基本类型、宿主也查不到
// 那个枚举名时，走 ops.fail 报**精确**的原因（不是"未知指令"那种糊话），并返回 false。
bool EmitSharedConversion(const StConvSpec& spec, const std::string& fnName,
                          std::size_t argc, StBuiltinOps& ops, std::string& result);

// 转换名的**结果类型名**（大写）。BCD 的编码形式（`<BIN>_TO_BCD[_<BITS>]`）结果在
// 位串侧而不是 BCD 侧，这一条判据两边都要用：ST 的表达式类型推断定"能不能赋值"，
// IL 定"累加器换成什么形态"。各算一遍就会出现"同一条转换在两种语言里结果类型不同"。
// 解码简写 `BCD_TO_<BIN>` 的宽度要看看实参，这里给不出来 —— 返回 dstName 原样，
// 由产码侧（EmitSharedConversion）给精确报错。
std::string IecConvTargetName(const StConvSpec& spec);

// 常量值对目标基本类型的越界判据，返回可直接显示的诊断文本（空串 = 在范围内）。
// 赋值侧、形参注入侧与转换族的常量折叠侧共用这一份 —— 三处各写一套范围算法，
// 就会出现"同一个越界常量在赋值里报、在转换里不报"。子范围不在这里判：那是
// 宿主声明上的约束（只有 ST 的类型带子界），由宿主先判。
std::string ConstRangeText(const StBasicTypeInfo& target, long long v,
                           const std::string& what, bool asBitPattern);

// 把整数槽规范到目标类型的位表示：按位宽截断，有符号目标再把符号位搬上去后算术
// 右移回补。全部用既有 Op（AND/SHL/SHR）展开，因此不需要运行期宽度表。
// ST 的 NormalizeToInt 与转换族共用这一份序列。
std::string NormalizeIntTo(StBuiltinOps& ops, const std::string& v,
                           const StBasicTypeInfo& target);

}  // namespace st
}  // namespace ladderapp
