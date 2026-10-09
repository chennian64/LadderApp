#pragma once
// ieccore 模块：IEC 61131-3 IL（指令表，Instruction List）编译引擎。
// 纯 C++17，无 Qt —— UI 与实现分离；编辑器与运行时共用。
//
// 语法与语义按 matiec（stage1_2/iec_bison.yy 的 il_* 规则、stage4/generate_c/
// generate_c_il.cc 的 visit()）逐条对齐：
//   装载/存储：LD LDN ST STN S R S1 R1
//   逻辑：AND(&) ANDN(&N) OR ORN XOR XORN NOT（BOOL 走逻辑、位串走按位取反）
//   运算：ADD SUB MUL DIV MOD（按累加器/操作数的类型分流整型与浮点）
//   比较：GT GE EQ LT LE NE（结果 0/1 存回累加器）
//   调用：CAL/CALC/CALCN <FB 实例>['(' 位置参数或 形参:=实参 ')']、
//         <函数名> '(' 形参表 ')'（il_formal_funct_call）
//   隐式 FB 引脚：S1 R1 CLK CU CD PV IN PT <实例> —— 把累加器赋给该实例的同名引脚
//         （matiec 的 XXX_CAL_operator 就是合成一条 CAL 实例(引脚 := 累加器)）
//   控制：JMP JMPC JMPCN <标签>、RET RETC RETCN
//   括号表达式：<表达式运算符> '(' [操作数] [子 IL] ')' —— 括号内是一段子 IL，
//         用自己的累加器跑完，结果作外层运算符的右操作数（il_expression 语义：
//         子表结果放 implicit_variable_result_back，外层运算符在恢复后的
//         累加器上执行）。因此括号表达式按嵌套深度各占一个累加器槽。
//   操作数：变量 | 整型字面量（10 / 8#17 / 16#FF / 2#1010）| 实型字面量（1.5 / 1E3）
//         | TRUE/FALSE | 直接变量 %IX0.0 | 成员 a.b | 元素 arr[2]
//         | 枚举值 TypeName#Value
//   注释：(* *)（可跨行）与 //；`;` 与换行同义；关键字大小写不敏感。
//
// 声明表：IL POU 的变量声明在工程模型的 PouDoc::vars 里（编辑器的变量表），经
// IlContext.decls 收进来 —— 引擎不解析 VAR…END_VAR 源码（IEC 的 IL POU 声明段
// 与 ST 共用文法，本项目的工程模型已经把它放在源码之外）。有了声明表才有未声明
// 名字点名、按位/逻辑与整型/实型分流、S/R 的"FB 引脚 vs 置位复位"分流、CAL 的
// 实例类型解析。不传声明表时退化为"名字照写、类型未知"（与历史行为一致）。
//
// 执行模型：单累加器（编译为内部临时变量 "$<POU>__acc"，括号表达式按嵌套深度
// 另起一个），全部编译为通用 IR Op 序列（见 common/IrModel.hpp），由 irvm 解释器
// 执行，与梯形图/FBD/SFC 共享同一变量表。调用编成与 ST 同形的 OP_ST_CALL，由宿主
// 送进 common/StLink 的 ExpandStCalls 内联展开 —— 解释器没有 OP_ST_CALL 的处理，
// 不展开就会落到"未知 Op、停止本段"（调用点静默失效）。
#include <string>
#include <utility>
#include <vector>

#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {

struct StTypeTable;
struct StPouSignature;

struct IlError {
    int line = 0, col = 0;   // 1 基
    std::string message;
};

// 一条 IL 声明（ieccore 不反向依赖 ProjectDoc，所以这里只留引擎真正用到的两列）
struct IlVarDecl {
    std::string name;
    std::string type = "INT";
};

// 编译上下文：IL 除了自己的源码，还要知道"这个名字是什么"。
struct IlContext {
    std::vector<IlVarDecl> decls;       // 本 POU 的声明表
    std::vector<IlVarDecl> externals;   // 可见的外部变量（全局 + 其它 POU + IO 位 + 轴状态），
                                        // 宿主从 ProjectDoc::VisibleVarDecls 取
    // 宿主作用域（动作 / 属性访问器子对象）：这里登记的是**宿主 POU 的变量**，
    // 体里写裸名，规范槽名 = selfPrefix + "_" + 名字（"__self_x"）；StLink 在调用
    // 点按接收者实例前缀折回（FB → <实例>_x，PROGRAM → x）。本 POU 同名局部声明优先。
    std::vector<IlVarDecl> ownerDecls;
    std::string selfPrefix = "__self";
    const StTypeTable* types = nullptr; // 结构体/枚举/别名（成员与元素访问解析；可空）
    // 可被调用的 POU 签名（FUNCTION_BLOCK / FUNCTION）。CAL 要靠它把实例名解析到
    // FB 类型，函数调用要靠它把位置参数映射到形参名；为空则这两条给"缺少签名表"。
    const std::vector<StPouSignature>* catalog = nullptr;
};

struct IlCompileResult {
    bool ok = false;
    std::vector<IrOp> ops;      // 编译产物（失败时为空）
    std::vector<int> opLines;   // 与 ops 平行的 1 基源码行号（-1=无）
    std::vector<IlError> errors;
};

class IlEngine {
public:
    // 编译一个 IL POU 体。pouName 用于内部临时变量命名（跨 POU 唯一）。
    IlCompileResult Compile(const std::string& pouName,
                            const std::string& source,
                            const IlContext& ctx = {});
};

} // namespace ladderapp
