#pragma once
// ieccore 模块：FBD 编译器 —— 将 FbdGraph 编译为通用 IR Op 序列。
// 纯 C++17，无 Qt。执行顺序按数据流拓扑排序（反馈环报错）。
// 布尔块输入统一归一化为 0/1。
//
// 三处与旧注释相反、别再照抄的语义：
//  · 定时器每拍的增量取自解释器逻辑时钟（OP_TIME_NOW 差分），**不是**编译期
//    写死的 cycleUs，也不是"每拍加一个基周期"—— 挂在比基周期慢的任务上的
//    FBD 段那样算会让定时器按 N 倍速跑。PT 单位是**毫秒**（LD 的 Delay 按 μs，
//    两种图形语言刻度不一致，见 basic_instr_manifest.json 的 gaps 条目）。
//  · 计数器判据按 IEC：CTU 出 Q 用 CV >= PV，**CTD 出 Q 用 CV <= 0**。
//    梯形图库的 CTD 用 CV >= PV，与这里不同 —— 两者不是"语义与梯形图库一致"。
//  · 有状态块（TON/TOF/CTU/CTD/R_TRIG/F_TRIG）与 FB 实例的跨周期内部量，
//    名字经 FbdCompileResult::stateVars 报给宿主登记，否则只活在解释器里。
#include <string>
#include <vector>

#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/iec/FbdModel.hpp"
#include "ladderapp/st/StEngine.hpp"   // StPouCatalog：POU 块（调 FB/FUNCTION）

namespace ladderapp {

struct FbdError {
    std::string nodeId;   // 出错节点（画布定位用；拓扑/边错误可为空）
    std::string message;
};

// element -> op span (the mapping used by canvas breakpoints / single-step / pause highlight).
// [firstOp, lastOp) is the ops interval this node emits, appended in emission (topological) order.
// Three boundaries to state:
//   - These are COMPILE-TIME indices. When the host loads, StLink::ExpandStCalls rewrites the op
//     array (one call becomes a segment), voiding every span -- same pitfall as opDocLines;
//     consumers must recompute from the expansion table afterwards, never use this as-is (see the
//     DebugImage section in EditorWindow).
//   - A span marks ownership, not execution exclusivity: blocks with EN gates sit inside
//     IF...END_IF and the span still emits temporaries for other nodes. So breakpoints hit the
//     FIRST op only (same rule as LD element breakpoints); "which element is paused" is looked up
//     as "the narrowest span containing this pc".
//   - Nodes that emit no op (out pins left empty etc.) are not in this table: giving them a span
//     would only produce "set but never stopping" breakpoints.
struct FbdNodeSpan {
    std::string nodeId;
    int firstOp = 0;
    int lastOp = 0;   // exclusive
};

struct FbdCompileResult {
    bool ok = false;
    std::vector<IrOp> ops;   // 编译产物（失败时为空）
    std::vector<FbdError> errors;
    // node -> ops span (emission order). See FbdNodeSpan's three boundaries.
    std::vector<FbdNodeSpan> nodeSpans;
    // 本段新建的跨周期状态槽（TON/TOF 的 acc、CTU/CTD 的 cv/clkp、R/F_TRIG 的
    // clkp…），名字 → 类型。宿主（RuntimeEngine）拿它把状态槽登记进共享变量表，
    // 否则这些槽只活在解释器里：编辑器调试面板看不到，OPC UA / Modbus 侧按
    // VisibleVarDecls 枚举也枚举不到 —— 等于定时器的当前累计时间对外不可见。
    std::vector<std::pair<std::string, std::string>> stateVars;
};

class FbdCompiler {
public:
    // 无需构造参数。历史上有过一个 cycleUs 实参：TON/TOF 的每拍增量现已改成从
    // 解释器逻辑时钟（OP_TIME_NOW）现算真实间隔 —— 编译期写死的 ethercat.cycleUs
    // 在有任务表时不等于该 POU 的实际执行周期，会让定时器按 N 倍速跑
    // （详见 FbdCompiler.cpp 里 $sys_*_cycleUs 那段注释）。那个实参留着只会让人
    // 以为改它有效，故删掉。
    FbdCompiler() = default;

    // pouName 用于内部临时变量命名（跨 POU 唯一）。externalVars = 本 POU 看得见的
    // 变量名（接口 + 工程全局 + IO 位 + 轴状态）：为空是退化模式（老调用方只给图，
    // 名字照写），非空是严格模式 —— var/out 节点引用表里没有的名字就报错，不再让
    // 解释器"读即建 0"把拼错变量名变成静默错。判据与 IL 的 IlContext 同一条。
    //
    // catalog（可空）：可调用 POU（FB/FUNCTION）的签名表。给了它，块节点的 blockType
    // 除了 22 个内建块之外还可以是**一个 POU 名** —— 编成与 LD/ST/IL 同形的
    // OP_ST_CALL(114)，由宿主在装载期统一 ExpandStCalls 内联展开。不给就是旧行为
    // （只认内建块，POU 名报"未知功能块类型"）。
    //
    // typedVars（可空）：带类型的声明表（接口 + 工程全局 + IO 位 + 轴状态），
    // 实型判定与 LD 的 ClassifyOperand 同一条（声明文本 REAL/LREAL、实型字面量）：
    // 算术四则/比较块在任一操作数为实型时发浮点 Op 变体（OP_F*），整型操作数由
    // 解释器按 AsReal 加宽读；跨块的类型沿连线前推（ADD 出 REAL 喂进下游 MUL，
    // 下游也知道那是实型），否则链式表达式会在第二环被整数 Op 按整数视图读掉小数。
    // 不给 = 旧行为（整数路径逐字节不变，与"没给表就不升级"的退化口径一致）。
    FbdCompileResult Compile(const std::string& pouName, const FbdGraph& graph,
                             const std::vector<std::string>& externalVars = {},
                             const StPouCatalog* catalog = nullptr,
                             const std::vector<std::pair<std::string, std::string>>* typedVars =
                                 nullptr,
                             // 宿主作用域（动作 / 属性访问器子对象）：这些名字是宿主 POU
                             // 的变量，体里写裸名，规范槽名 = selfPrefix_名字；StLink 在调用
                             // 点按实例前缀折回。本 POU 同名局部变量优先（不出现在此表即可）。
                             const std::vector<std::pair<std::string, std::string>>* ownerVars =
                                 nullptr,
                             const std::string& selfPrefix = "__self");
};

} // namespace ladderapp
