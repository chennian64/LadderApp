#pragma once
// common 模块：ST_CALL 内联链接器（加载期把梯形图 IR 中的 OP_ST_CALL 展开为
// 被调 POU 的指令序列）。POU 编译产物由调用方提供（编辑器/运行时经 stengine
// 编译后注入），common 不依赖 stengine —— 用 retVar 是否为空区分
// FUNCTION（非空）/ FUNCTION_BLOCK（空）。
//
// ST_CALL Op 约定（由梯形图 ELEM_ST_CALL 编译产生，schema 见 IrModel.hpp）：
//   op    = ir::OP_ST_CALL (114)
//   name1 = 被调 POU 名（FUNCTION_BLOCK / FUNCTION）
//   name2 = FB 实例名（FUNCTION 可空，空则自动用 "<POU名>_<调用序号>" 前缀）
//   name3 = 参数映射 "形参=实参,形参=实参"（**实参必须是变量名**：画布/源码上写的
//           字面量实参——LD 的 "PT=T#2s"、FBD 的常量节点、ST/IL 的临时槽——都由
//           各自的前端先物化进一个槽再进映射，见 intcode.cpp 的 StCallMapping）
//
// 展开规则：
//   1. 输入注入：映射到 VAR_INPUT（FB）/ 普通形参（FUNCTION）的实参，在 POU 体
//      前emit 实参 → 前缀_形参 的变量拷贝；
//   2. POU 体：全部 name1/name2/name3 按 "前缀_原名" 重定址（POU 自包含，体内
//      所有名字均为内部变量/临时），JMP(111-113) 目标 literal 加体内基址平移；
//   3. 输出拷贝：映射到 VAR_OUTPUT（FB）/ 返回值（FUNCTION）的实参，在体后
//      emit 前缀_形参 → 实参 的变量拷贝。
//   4. VAR_IN_OUT（FB）：体前 实参 → 前缀_形参，体后 前缀_形参 → 实参
//      （拷贝进入/拷出语义，等价于单次调用的按引用传递）。
// FB 实例状态即前缀变量，跨扫描周期保持；同一实例多处调用共享同一组前缀变量。

#include <map>
#include <set>
#include <string>
#include <vector>
#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {

// ---- 标准功能块引脚的 IEC 2/3 版别名（R→RESET、LD→LOAD、S1→SET1、R1→RESET1、
// S→SET、IN→EN）。标准库已按第 3 版声明，旧名要继续能编。
//
// **声明必须在头里、定义放 .cpp**：stengine 的 codegen 与 common 的展开器是两条
// 独立的形参解析路径（EmitPouCall 那条用本地 lambda，不经展开器），两边都得走这条
// 别名表 —— 只在展开器里实现的话，ST 源码里的 `CTU1(CU := x, R := 1)` 会在 codegen
// 阶段就报"没有形参 R"，根本走不到展开器那条兼容路径。
const char* StFormalAlias(const std::string& name);
// 别名回退的形参查找：v 里有 s 就命中；否则把 s 当旧名试它的别名。
// canon 回传**声明处的规范名**（新名）—— 调用方要拿它拼前缀槽名，
// 给别名会拼出 <实例>_R 这种不存在的槽。
bool StFindFormal(const std::vector<std::string>& v, const std::string& s,
                  std::string* canon = nullptr);

// 聚合 VAR_INPUT 形参（结构体/定界数组）逐槽拷贝计划里的一槽。
// suffix 是相对形参基名的平面片段（".Id" / "[0]" / ".m[1]"，不含基名）。
// kind 决定合成的拷贝算子：0=整数/BOOL（OP 5），1=浮点（OP_FVAR_TO_VAR），
// 2=字符串（OP_STR_ASSIGN，cap 为 aux）。由 stengine 枚举后经宿主填入。
struct StLinkedAggSlot {
    std::string suffix;
    int kind = 0;
    long long cap = 0;
};

struct StLinkedAggPlan {
    std::string formal;                  // 形参规范名（声明处大小写）
    std::vector<StLinkedAggSlot> leaves; // 行主序的全部叶子槽
};

// 可被梯形图 ST_CALL 调用的 POU 编译产物
struct StLinkedPou {
    std::vector<IrOp> ops;                  // POU 体指令（JMP literal 为体内 0 基下标）
    std::vector<int> opLines;               // 与 ops 平行的源码行号（1 基；-1=无源行，
                                            // 可为空）。展开时透传给 outLines 供 FB 行断点
    std::vector<std::string> declaredVars;  // 全部 VAR 声明（含 VAR_TEMP 等，用于命名/查重）
    std::vector<std::string> formals;       // FUNCTION 的**形参域**（不含 TEMP/GLOBAL/
                                            // EXTERNAL）；为空时回退 declaredVars，
                                            // 兼容旧调用方
    std::vector<std::string> inputs;        // 仅 FB：VAR_INPUT 名
    std::vector<std::string> outputs;       // 仅 FB：VAR_OUTPUT 名
    std::vector<std::string> inOuts;        // 仅 FB：VAR_IN_OUT 名
    // 聚合 VAR_IN_OUT 形参名（结构体/数组，与 inOuts 同名序的子集）：展开时不做
    // 体前/体后单槽拷贝，而是把体内所有以该形参为基名的访问按标识符段边界整串
    // 重定址到实参平面名（真按引用："sp.Id"→"<实参>.Id"、"p[2]"→"<实参>[2]"）
    std::vector<std::string> inOutAgg;
    // 聚合 VAR_INPUT 形参的逐槽拷贝计划：体前按计划把实参的各叶子槽搬进前缀形参槽
    std::vector<StLinkedAggPlan> inputAgg;
    std::string retVar;                     // 仅 FUNCTION：返回值变量（= POU 名）；
                                            // VOID 函数为空，不能用它区分函数与 FB
    bool isFunction = false;                // FUNCTION（含 VOID 返回）；FB/PROGRAM 为 false
    // 实例自我前缀（OOP：METHOD 与定义了方法的 FB 填 "__self"，其余为空）。方法体
    // 里的裸成员访问在编译期被改写成 "<自我前缀>_<成员>"，展开时按它折回真正的实例
    // 前缀：__self_x -> <实例>_x、单独的 __self -> <实例>。语义上 __self 就是 name2
    // 的别名 —— 不在运行期引入任何新概念（见 docs/OOP实施计划.md 3.4）。
    std::string selfVar;
    std::vector<std::string> sharedVars;    // VAR_GLOBAL/VAR_EXTERNAL 名：展开铺体时
                                            // 不加实例前缀（与 FB 实例化同判据），
                                            // 否则全局被拷成每调用一份、写哪份都不对
    // 该 POU 只编译到了声明（源码落在 {disable code generation} 段里）：接口齐全、
    // 没有可执行体。展开时报错而不是铺开一段空体 —— 静默不执行比报错难查得多。
    bool declarationOnly = false;
    // 宿主是 PROGRAM 的成员：调用没有实例（name2 空），展开时 selfVar 折回**裸名**
    // （__self_x → x），形参/临时量仍按调用点序号前缀。FB 成员为 false。
    bool programScope = false;
    // 聚合 VAR_OUTPUT 形参的逐槽拷回计划（IEC 61131-3 允许聚合输出）：体后按叶子槽
    // 清单合成 前缀_形参→实参 的拷贝（整数 OP 5 / 浮点 OP_FVAR_TO_VAR / 字符串
    // OP_STR_ASSIGN），与 inputAgg 镜像。
    std::vector<StLinkedAggPlan> outputAgg;
};

struct StLinkError {
    int opIndex = -1;  // 出错的 ST_CALL 在输入 ops 中的下标
    std::string message;
};

// 展开 ops 中全部 OP_ST_CALL。任一失败则返回 false 且不修改 ops
//（errs 非空时收集全部错误后一起返回）。
//
// 递归展开：被调 POU 体内还可以再出现 ST_CALL（多层调用）。展开按"遍"进行，
// 每遍把当前段内所有调用铺开，直到不再含 OP_ST_CALL。内嵌调用的**实参侧**与
// **实例名**随外层实例一起前缀（否则展开后会指向未前缀的里层局部名），而被调
// POU 名与"形参"侧保持原样 —— 它们要在下一遍里继续参与查表与映射。
//
// 跳转重映射：展开会在段中插入算子，而 JMP(111-113) 的 literal 是目标的绝对
// 下标，所以每遍结束时都要把"从输入透传来的 JMP"的目标按 inToOut 重映射（含
// 上一遍已铺开的 POU 体）；本遍刚铺开的体内部跳转按 bodyBase 平移，不二次映射。
//
// 环检测：内联是无条件的（运行期没有调用栈），A→B→A 会在装载期无限铺开，所以
// 展开前先对被调图做 DFS 找环，命中即整体失败并报出环路径（对齐 matiec 的
// "POU (…) contains a self-reference and/or belongs in a circular referencing
// loop"，但 matiec 只在声明顺序层面查，这里按实际调用图查）。
//
// outLines/outLinePous（可空）：与展开后 ops 平行的行号/POU 归属数组——POU 体 op
// 填该 POU 的本地源码行号与 POU 名，其余（梯形图/pre/post）填 -1/空串。供调试器
// 把"FB 源码行断点"映射到段内的 Op。
// inLines/inLinePous（可空）：**输入侧**的同源数组。ST 段自带 opLines，展开时必须
// 透传，否则段内自己的算子失去行号、该 POU 的断点整体失效（LD 段没有源行，传空
// 即可，行为与历史一致）。
// fnOrdinals（可空）：FUNCTION 省略实例名时的自动序号表。跨段共享同一张表才能保证
// 同一个 FUNCTION 在不同 PROGRAM 段里不会拿到相同的 "POU_1" 前缀（前缀相同=局部槽
// 相互别用）。传空则每次调用各自从 1 开始（历史行为）。
// outElem / inElem (may be null): a third array parallel to outLines/outLinePous, meaning
// "which canvas element this op belongs to" (FBD = node id, SFC = step/transition id); "" = none.
// Only ops passed through from inputs keep the original key: expander-synthesized copies and
// unfolded POU bodies stay empty -- a body op belongs to the callee's diagram, and mixing it
// into the caller's segment would tangle the element ids of the two diagrams. "Which box to
// report when stopped inside an FB body" = nearest non-empty owner downward from pc; only
// graphical (FBD/SFC) segments feed inElem (LD/ST/IL have no canvas element id, pass empty).
bool ExpandStCalls(std::vector<IrOp>& ops,
                   const std::map<std::string, StLinkedPou>& pous,
                   std::vector<StLinkError>* errs = nullptr,
                   std::vector<int>* outLines = nullptr,
                   std::vector<std::string>* outLinePous = nullptr,
                   std::map<std::string, int>* fnOrdinals = nullptr,
                   const std::vector<int>* inLines = nullptr,
                   const std::vector<std::string>* inLinePous = nullptr,
                   std::vector<std::string>* outElem = nullptr,
                   const std::vector<std::string>* inElem = nullptr,
                   // 批BP：只展开这批 callee 名，其余 OP_ST_CALL **原样留下**（连同它们的
                   // literal=1 续行）交给下游 —— 存盘前的那次展开只处理执行块的 $exec_ 合成体：
                   // 设备侧运行期自己会展开工程里的具名 POU（RuntimeEngine 装载期
                   // ExpandStCalls），但它的链接目录里没有 $exec_，查无此名就是链接失败。
                   // nullptr = 全展开（既有行为，逐字节不变）。
                   const std::set<std::string>* expandOnly = nullptr);

} // namespace ladderapp
