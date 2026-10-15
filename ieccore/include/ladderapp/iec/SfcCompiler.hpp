#pragma once
// ieccore 模块：SFC 编译器 —— 将 SfcChart 编译为通用 IR Op 序列。
// 纯 C++17，无 Qt。转换条件与动作体复用 stengine（合成 PROGRAM 包装编译，
// 外部变量 = 工程共享变量表），因此 SFC 动作内可用完整 ST 语句子集。
//
// 动作体语言：ST 与 IL 都支持（IEC 不要求动作体是 ST，matiec 的 body_state 两种都认）。
// 转换条件同样两种都支持（IEC §6.5：条件可以用任意 IEC 语言写）—— IL 条件下编译时
// 在用户指令之后追加 `ST <条件目标>`，把累加器里的值取出来当条件。
//
// 宏步（step.subchart）：子图整体在宿主步激活期间运行（宿主失活 → 子图全部步复位）；
// 子图初始步由宿主步的激活沿驱动 —— 首次进入与失活后重进共用同一条路径。
// 互锁（assoc.interlock）：ST 布尔表达式，只闸体的执行与指示器，不干涉 S/R 存储。
// 指示器（assoc.indicators）：动作生效（含互锁）期间写真的已声明变量。
// 步超时（step.timeout/timeoutFlag）：激活且 T >= 限值时把监视变量写 1，其余写 0。
// 步成员 <步>.X / <步>.T：可在条件/动作体/互锁里引用（子图可看自己的 + 祖先的
// 步名，同名以子图为准；.T 是累计激活时间，仅对被引用/带超时的步维护）。
//
// 每扫描周期语义（全部编译为 IR，由 irvm 执行）：
//   0. 运行期标志段（CODESYS 生成式 ST 周期头，段序逐段对齐 SFCImplementations-
//      Collector 的 Implementations）：tip 沿两槽 → SFCInit/SFCReset 重初始化
//      （Init 跳本拍、Reset 贯穿）→ SFCPause/SFCQuitError 冻结跳拍 →
//      SFCTrans := FALSE。详见 SfcCompiler.cpp 的 0~0.8 节。
//   1. 首周期初始化：根图初始步激活（$SFC_<pou>_INIT 标志）
//   2. 逐转换求 fire = 源步X AND 条件（子图再 AND 宿主步 X；条件先过 tip 族
//      改写 (cond) AND NOT SFCTipMode OR TipEdge）
//   3. 步状态方程：X' = (X AND NOT OR(出边fire)) OR OR(入边fire)（子图乘宿主 X）
//   4. 动作执行：N=激活期间；P=激活沿；S/R=存储标志置/复位；定时族/互锁/指示器；
//      步超时监视同时写 timeoutFlag 与（SFCEnableLimit 门控的）错误三元组
//   5. 动作守卫 + 体；随后转换触发处置 SFCTrans := TRUE / SFCCurrentStep := '<后继>'
//   6. 步上一拍状态保存（P 沿检测用）
#include <string>
#include <vector>

#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/iec/IlEngine.hpp"
#include "ladderapp/iec/SfcFlags.hpp"
#include "ladderapp/iec/SfcModel.hpp"
#include "ladderapp/st/StEngine.hpp"   // StTypeTable / StPouCatalog（动作体调 POU 用）

namespace ladderapp {

// element -> ops span (canvas breakpoints / single-step / pause highlight). [firstOp, lastOp) is the
// MAIN BLOCK's interval: for a transition = condition + fire, for a step = the state equation
// (action guards/timing are emitted in later segments and not merged in -- merging would make
// "paused on this step" land somewhere semantically unrelated).
// key = step id / transition id, the same ids as `SfcError::element` and
// `SfcScene::HighlightElement`.
// Elements inside a macro-step sub-diagram carry a layer-chain prefix (host step id + "/", nested
// chains concatenate, e.g. "s2/s5/"): sub-diagram ids are re-issued from s0 in each diagram, so
// without the chain they collide within one segment (the breakpoint lands on the sub-diagram's
// node but stops on the parent's same-id step). Root-diagram keys are byte-for-byte unchanged,
// and diagnostics (`SfcError::element`) also stay bare ids -- sub-diagram diagnostics land on the
// sub-diagram window's canvas, where bare ids are correct.
// The three boundaries match FbdNodeSpan: compile-time indices (recompute after ExpandStCalls),
// spans mark ownership only, breakpoints hit the first op only.
struct SfcElementSpan {
    std::string element;   // step id or transition id (sub-diagram elements carry the layer-chain prefix)
    int firstOp = 0;
    int lastOp = 0;        // exclusive
};

struct SfcError {
    std::string context;   // 出错对象描述（"步 Step0"、"转换 S0->S1"、"动作 Act1"）
    std::string message;
    // 出错对象在画布上的元素 id（步 id / 转换 id；动作与全局诊断为空）。
    // 编辑器拿它把 F7 诊断双击定位到具体图元 —— SFC 没有"源码行"，行号恒 0。
    std::string element;
};

struct SfcCompileResult {
    bool ok = false;
    std::vector<IrOp> ops;   // 编译产物（失败时为空）
    std::vector<SfcError> errors;
    // 警告：图上值得改但不拦编译的问题（死步/不可达步）。与 errors 分开是因为
    // 宿主要按严重度展示 —— 混进 errors 会让"能跑的工程"被判为编译失败。
    std::vector<SfcError> warnings;
    // element -> ops span (DFS order of units, parent diagram before sub-diagrams). See SfcElementSpan.
    std::vector<SfcElementSpan> elementSpans;
    // 运行期标志槽记账（CODESYS FlagDefinition 的 12 个已实现项，逐项一行）。
    // slot 是有效写目标（SfcFlagTarget：工程同名变量优先，否则内部槽），
    // bound 标记是否绑到工程变量。与 SfcStepActivationVarName 同一本契约：
    // 宿主/监控表/单测按这里的名字寻址，改编译器拼法必须同步改这里。
    std::vector<SfcFlagSlot> flagSlots;
};

// 宿主 POU 的成员解析表（CODESYS：转移可引用 POU 子对象"转移"，SFC 动作可引用
// POU 子对象"动作"）。pair = <成员名, 展平 FUNCTION 名>。
struct SfcOwnerMembers {
    std::string owner;                                       // 宿主名（解析 owner.名 用）
    std::vector<std::pair<std::string, std::string>> actions;
    std::vector<std::pair<std::string, std::string>> transitions;
};

// 步激活状态槽名 —— **外部激活入口**（编辑器与运行期只有这一条拼法）。
// 编译产物里每个步有一个 BOOL 状态槽 "$SFC_<pou>_X_<步名>"（根图口径；与
// SfcCompiler.cpp 的 xVarOf 同拼法：u.pre = "$SFC_" + pouName，u.pre + "_X_" + 步名）。
// 它既是"该步是否激活"的唯一真相，也是"置步 / 复位步"（CODESYS 的 activate step）
// 的落点：把这个槽当强制目标下发，运行期的强制表会吞掉步状态方程的写入，该步就停在
// 被置的状态上（置位=TRUE 保持激活 / 复位=FALSE 保持失活），撤强制后恢复自然演化。
// 之所以能这么做，是因为步方程 `X' = (X AND NOT out) OR in` 走的是普通写槽，
// 而 IrInterpreter::SetVar 的第一句就是 `if (ForcedBlocks(name)) return;`。
// **契约**：本函数产出的名字必须是编译器发过的槽名，否则画布上置步"看着成功、
// 运行期毫无反应"。EditorWindow 用它拼强制目标名；sfc_test 用它对齐编译器产物。
inline std::string SfcStepActivationVarName(const std::string& pouName,
                                            const std::string& stepName) {
    return "$SFC_" + pouName + "_X_" + stepName;
}

class SfcCompiler {
public:
    explicit SfcCompiler(int cycleUs = 1000) : cycleUs_(cycleUs) {}

    // pouName 用于内部状态变量命名；externalVars 为条件/动作体可引用的变量全集。
    // ilCtx：IL 动作体的声明表（POU 自己的 var + 工程可见变量，带类型）。
    // **图里有 IL 动作体却没给这张表就直接报错**：没有它，IL 编出来的是"名字照写、
    // 类型未知"的退化产物 —— 未声明名不点名、REAL/位串不分流，表现是"编辑器里看着
    // 过了、下载后行为不对"。宁可报错也不悄悄退化（宿主侧 IL POU 走的是同一张表，
    // 见 RuntimeEngine::BuildIlContext）。
    //
    // types / catalog：动作体与转换条件里的 **POU 调用**需要它们 —— 与 ST POU 同一
    // 口径（stengine 的 Compile 收这两张表）。以前这里只传 externalVars，动作体里
    // 写 `fb1(IN := x)` 会得到"未解析的调用"，而 IL 动作体的 `CAL` 甚至能编出
    // OP_ST_CALL 却没有展开路径（运行期撞"未知 Op"整段停）。
    // 现在两张表都传下去，产物里的 OP_ST_CALL 由宿主在装载期统一 ExpandStCalls。
    void SetTypes(const StTypeTable* types) { types_ = types; }
    void SetCatalog(const StPouCatalog* catalog) { catalog_ = catalog; }

    // externalDecls：外部变量**带类型**表（名字, 类型名），可空。SFC 没有源码声明段，
    // 本 POU 的变量表（含 FB 实例声明 `Cnt1 : Cnt`）就是靠它进动作体/转换条件的可见
    // 集 —— 只给名字不给类型时，动作体里 `Cnt1(EN := x)` 会退化成"'Cnt1' 是变量，
    // 不是 FB 实例"（实例类型查不到），于是"图看着画对了、编不过"。
    SfcCompileResult Compile(
        const std::string& pouName, const SfcChart& chart,
        const std::vector<std::string>& externalVars,
        const IlContext* ilCtx = nullptr,
        const StTypeTable* types = nullptr,
        const StPouCatalog* catalog = nullptr,
        const std::vector<std::pair<std::string, std::string>>* externalDecls = nullptr,
        const SfcOwnerMembers* ownerMembers = nullptr);

private:
    int cycleUs_;
    const StTypeTable* types_ = nullptr;
    const StPouCatalog* catalog_ = nullptr;
};

} // namespace ladderapp
