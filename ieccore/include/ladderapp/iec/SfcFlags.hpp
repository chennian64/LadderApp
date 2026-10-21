#pragma once
// ieccore 模块：SFC 运行期标志 —— CODESYS SFCObject 的 FlagDefinition 15 项，
// 名字/类型逐字对齐（.workbuddy/refs/codesys-sfc 的 FlagDefinition.cs:7）。
//
// 这 15 项是 CODESYS 在 SFC 实现块（生成式 ST）里按 POU 级 VAR 声明、由周期头
// 与转换触发段读写的"运行期界面"：HMI 的"初始化/复位/暂停/单步"按钮、错误三元组
// （SFCError/SFCErrorStep/SFCErrorPOU）、当前步名（SFCCurrentStep）、转换发生
// 脉冲（SFCTrans）全部落在它们身上。对齐它们 = SFC 工程的在线行为与对侧一致。
//
// 槽名契约（与 SfcStepActivationVarName 同一风格，宿主/单测只此一种拼法）：
//   · 工程变量表**没有**同名变量时，标志机制读写内部槽
//     "$SFC_<pou>_F_<FLAG>"（IR 平表按 POU 隔离，不会跨 POU 撞名）；
//   · 工程变量表**有**同名变量（不区分大小写）时，以工程变量的声明拼写为准
//     （CODESYS 语义：标志"就是"那个变量 —— Declare=TRUE 时 SFC 对象自己声明，
//     否则由用户声明；生成式 ST 直接读写该变量，没有第二份存储）。此时
//     SfcFlagTarget::bound = true，用户代码里的裸名本来就指向该变量，
//     不需要（也不做）文本接管。
//
// 已实现 12 项；SFCErrorAnalyzation / SFCErrorAnalyzationTable 两项是**表达式
// 分析表**（超时时把转换条件逐子项拆成"名字/地址/值/失败"表），依赖表达式追踪
// 设施，本期延后 —— FlagDefinition 里排在 MAX 哨兵之后，实现时按原序补。
#include <string>
#include <utility>
#include <vector>

namespace ladderapp {

// CODESYS FlagDefinition.cs:7 的 15 项，**顺序逐字一致**（MAX 是哨兵项，
// 不是标志；SfcFlagVarName 之类不对它产生有意义的名字）。
enum class SfcFlag {
    EnableLimit = 0,   // BOOL   时限监视总闸（置 1 才启用 MaxTime 报错）
    Init,              // BOOL   初始化图表并跳过本拍
    Reset,             // BOOL   初始化图表，本拍继续
    QuitError,         // BOOL   确认错误：清错误三元组并冻结本拍
    Pause,             // BOOL   暂停：清错误三元组并冻结本拍
    Error,             // BOOL   时限超限时报置位
    Trans,             // BOOL   本拍有转换触发则为 TRUE（单拍脉冲）
    ErrorStep,         // STRING 超限步名（错误三元组之一）
    ErrorPOU,          // STRING 超限 POU 名（错误三元组之一）
    CurrentStep,       // STRING 当前步名（初始化与每次转换触发时刷新）
    Tip,               // BOOL   单步按钮（沿检测，见 SfcTipEdgeVarName）
    TipMode,           // BOOL   单步模式：置真时普通转换条件被闸断
    Max,               // 哨兵（CODESYS 的 Flags 枚举上界，不是标志）
    ErrorAnalyzation,  // STRING 表达式分析文本（延后，见文件头）
    ErrorAnalyzationTable,  // ARRAY[0..TABLE_UPPER_BOUND] OF ExpressionResult（延后）
};

struct SfcFlagInfo {
    const char* name;        // CODESYS 拼写（用户文本里写的就是它）
    const char* type;        // "BOOL" / "STRING" / 哨兵与分析表的对侧原文
    bool implemented;        // 分析表两项 = false（延后）
};

constexpr int kSfcFlagCount = 15;

// 单项信息（哨兵 MAX 也有一席：name="MAX"、type 为对侧原文、implemented=false）。
const SfcFlagInfo& SfcFlagInfoOf(SfcFlag f);
inline const char* SfcFlagName(SfcFlag f) { return SfcFlagInfoOf(f).name; }
inline const char* SfcFlagType(SfcFlag f) { return SfcFlagInfoOf(f).type; }
inline bool SfcFlagImplemented(SfcFlag f) { return SfcFlagInfoOf(f).implemented; }

// 已实现标志清单（= 除 ErrorAnalyzation/ErrorAnalyzationTable/MAX 外的 12 项）。
// 编译器只对这一清单发射机制；清单由 SfcFlags.cpp 一处定义，改它 = 改覆盖面。
std::vector<SfcFlag> SfcImplementedFlags();

// 内部槽名契约："$SFC_<pou>_F_<FLAG>"（与 SfcStepActivationVarName 同风格）。
// **编译器、sfc_test、编辑器只此一种拼法** —— 工程未声明同名变量时，SFC 机制
// 读写的就是这个槽；监控表/强制表也按它寻址。声明了同名变量时无效
// （见 SfcFlagTarget），边界与 SfcStepActivationVarName 的注释一致。
inline std::string SfcFlagVarName(const std::string& pouName, SfcFlag f) {
    return "$SFC_" + pouName + "_F_" + SfcFlagName(f);
}

// tip 族（SFCTip/SFCTipMode）的内部辅助槽 —— 对侧生成式 ST 里的
// __SFCTipEdge / __SFCTipSave（实现块临时量，没有用户可见名字）：
//   __SFCTipEdge := SFCTip AND NOT __SFCTipSave;  __SFCTipSave := SFCTip;
// 周期头两行，转换条件随即被改写成 (cond) AND NOT SFCTipMode OR TipEdge。
inline std::string SfcTipEdgeVarName(const std::string& pouName) {
    return "$SFC_" + pouName + "_F_TIPEDGE";
}
inline std::string SfcTipSaveVarName(const std::string& pouName) {
    return "$SFC_" + pouName + "_F_TIPSAVE";
}

// 标志机制的有效写目标。externalVars 里命中同名（不区分大小写）时用其**声明
// 拼写**（bound=true；CODESYS"标志即变量"语义），否则用内部槽
// SfcFlagVarName（bound=false）。externalDecls 非空且命中类型不符时返回
// false 并给出错误文本（CODESYS 的 Error.ImpVarHasWrongType：类型对不上不
// 静默写 —— STRING 标志落到 INT 变量上会被解释器按 Str 形态改写槽，把用户的
// 工程变量悄悄变成另一东西，比报错坏得多）。类型只在给得出声明表时核对。
bool SfcFlagTarget(const std::string& pouName, SfcFlag f,
                   const std::vector<std::string>& externalVars,
                   const std::vector<std::pair<std::string, std::string>>* externalDecls,
                   std::string* out, bool* bound, std::string* typeError);

// 编译产物的标志槽记账（每个已实现标志一行）：flag = 标志名（"SFCError"）、
// type = "BOOL"/"STRING"、slot = 有效写目标（SfcFlagTarget 的结论）、
// bound = 是否绑到工程变量（false = 内部槽）。宿主/监控表/诊断按它原样展示
// 这些槽 —— 与 SfcStepActivationVarName 同一本契约：名字必须是编译器发过的。
struct SfcFlagSlot {
    std::string flag;
    std::string type;
    std::string slot;
    bool bound = false;
    // 该标志的机制是否发射（CODESYS FlagUse*）。false 时 slot 为空：编译产物
    // 完全不读写这一项，宿主面板应把它显示成"未启用"而不是一个永远不动的槽。
    bool used = true;
};

} // namespace ladderapp
