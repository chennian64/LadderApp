#pragma once
// ieccore 模块：SFC（顺序功能图，Sequential Function Chart）数据模型。
// 图 = 步（Step，可挂动作块）+ 有向转换（Transition，条件为 ST 表达式）
//     + 动作定义（Action，主体为 ST 语句序列）。
// 选择分支 = 同一源步的多条转换（同拍为真时按 (priority, 图形顺序) 取第一条触发）；
//   并行分支 = 单转换多目标（分叉）/ 多源单目标（汇合，IEC 61131-3 双横线语义：
//   fire = 所有源步激活 AND 条件，触发后所有目标步同时激活）。
//   一个转换不能同时多源又多目标 —— 标准里那是两个图形，编译器报错（不静默）
// 限定符（IEC 61131-3 的动作限定符全集，11 个）：
//   N（步激活期间执行）/ S（置位存储）/ R（复位存储）/ P（激活沿脉冲）/
//   P1（= P）/ P0（失活沿脉冲）/ L（限时，步激活期间至多执行 t）/
//   D（延时，步激活 t 之后执行）/ SD（延时置位存储，延时到即置位且此后保持）/
//   DS（延时置位存储，延时未到就失活则取消）/ SL（置位存储 + t 后自动复位）。
// 后五个是**定时限定符**，动作时间取 TIME 字面量或运行期变量（见 SfcActionAssoc）。
// 扩展（图形语义本体之外的既定口径：IEC Ed.3 与 S7-GRAPH）：
//   宏步（IEC 61131-3 Ed.3）：步内嵌子图（SfcStep.subchart）—— 父步激活期间子图
//     运行，激活沿初始化、失活即整体复位、再次激活重新开始；子图内可见"自己的 +
//     所有祖先的"步名，父图不能引用子图。
//   互锁（S7-GRAPH 的 interlock）：动作挂接上的布尔表达式（SfcActionAssoc.interlock），
//     为假时该动作本拍不执行 —— 只闸执行，S/SL/SD/DS 的置位与 R 的复位不受影响。
//   指示器（IEC Ed.3 的 indicator_name_list）：动作守卫为真期间写真的 BOOL 变量
//    （SfcActionAssoc.indicators），必须是已声明的可写变量。
//   步超时：步连续激活达给定时间后把监视位置真（SfcStep.timeout/timeoutFlag），
//     离开即清零；两个字段必须成对给出。
//   MinTime (CODESYS): a step's outgoing transitions are not evaluated until the
//     step has been active for at least minTime - the trigger contribution
//     changes from `<step>.x` to `<step>.x AND <step>.t >= minTime`.
//   Entry/exit actions (CODESYS E/X cells): a named action executed once on the
//     step's activation / deactivation edge (SfcStep.entryAction/exitAction);
//     same edges as the P/P0 qualifiers.
#include <map>
#include <string>
#include <vector>
#include <nlohmann/json.hpp>

#include "ladderapp/common/IrModel.hpp"

namespace ladderapp {

// 动作体的语言。IEC 61131-3 的动作体不要求必须是 ST（IL 也是文本语言，matiec 的
// body_state 两种都认），所以这里带上语言字段；名单与限定符表同一口径 —— 只在
// SfcSupportedActionLanguages() 一处定义，编辑器下拉、JSON 校验、编译分派都问它。
// "ST" 是默认值，也是所有**没有 lang 字段**的旧工程的语义（读到空即按 ST）。
const std::vector<std::string>& SfcSupportedActionLanguages();
bool SfcIsValidActionLanguage(const std::string& lang);   // 大小写不敏感；空串=默认 ST

struct SfcAction {
    std::string name;      // 动作名（唯一）
    std::string body;      // 语句体（可空：仅作 S/R 存储标志使用）
    std::string language = "ST";   // "ST" | "IL"
};

// 动作挂接（步 → 动作）：限定符 + 定时量。
// time 只对定时限定符有意义，取值二选一：
//   · TIME 字面量（"T#100ms" / "100ms"，编译期折成毫秒）
//   · 变量名（编译期取运行期的当前值；IEC 的动作时间只许字面量，
//     matiec 的 action_time 接受变量，本项目跟随参考）
// 定时量在编译期逐个校验（字面量解析失败且不是已知变量名 → 报错，不静默当 0）。
//
// 两种挂法（IEC 61131-3 的 action_block 两种形式）：
//   · 引用：action 非空、body 空 —— 执行**已定义**的动作（体在 SfcChart.actions 里，
//     多个步共享同一份体）；
//   · 内联：body 非空 —— 体直接写在这条挂接上（IEC 的 "步旁小块"），action 可以
//     留空；编译期给它合成一个唯一动作名（INL_<步>_<序号>），下游与命名动作同路。
// 两者同时给时以 body 为准（内联），action 仅作显示备注、不参与解析。
struct SfcActionAssoc {
    std::string action;
    std::string qualifier = "N";
    std::string time;
    std::string body;                 // 内联体（空 = 引用模式）
    std::string language = "ST";      // 内联体语言，仅 body 非空时有意义
    // 互锁（S7-GRAPH 的 interlock）：布尔 ST 表达式，为假时本动作不执行。
    // 只闸**执行**这一件事 —— 存储类限定符（S/SL/SD/DS）的置位与 R 的复位是
    // 步的历史状态，不受互锁影响（拿互锁去拦存储会做出"互锁抖动丢历史"的怪语义）。
    std::string interlock;
    // 指示器（IEC Ed.3 的 indicator_name_list）：动作的守卫为真期间写 TRUE、
    // 否则写 FALSE。名字必须是已声明的**可写**变量（步状态只读，不能当指示器），
    // 编译期逐个校验；面向 HMI 的“这个动作现在生不生效”的探针。
    std::vector<std::string> indicators;
    // 动作块独立断点（对侧 SFCInternalActionCell 断点；放末尾保持位置聚合初始化兼容）。
    // 键名契约：`<pfx><step.id>#a<index>`（见 CollectSfcBreakpointKeys / SfcCompiler）。
    bool breakpoint = false;
    bool breakpointOff = false;
};

struct SfcStep;
struct SfcTransition;

// 图。先于 SfcStep 定义：宏步的子图（SfcStep.subchart）是**按值内嵌**的 SfcChart
// —— 深拷贝、赋值、JSON 递归全部白拿，不用另做一份子图表。反过来 SfcChart 的
// steps/transitions 用到 C++17 的"不完整类型进 vector"支持（声明可早于完整定义，
// 但 vector 的任何成员被引用时元素类型必须已完整 —— 都在本头文件内闭环）。
struct SfcChart {
    std::vector<SfcAction> actions;
    std::vector<SfcStep> steps;
    std::vector<SfcTransition> transitions;
    // ---- SFC 运行期标志的 per-POU 配置（CODESYS SFC 对象属性页里的 Flags 表；
    // 键 = 标志名 "SFCInit"…，与 SfcFlags.hpp 的 SfcFlagName 同一拼法）----
    // use = 机制是否发射（CODESYS FlagUse*：关掉就完全不读写该标志）；
    // declare = 是否由本图"声明"（CODESYS FlagDeclare*）。本实现没有生成式声明段：
    // 内部槽 $SFC_<pou>_F_<FLAG> 就是"本图声明"的那一份，declare=false 时**不建**
    // 内部槽，要求 POU/工程变量表里已有同名变量 —— 没有就编译报错（对侧同样会在
    // 引用未声明变量处报错，只是报得晚）。
    // **空表 = 旧工程**：按本端改造前的口径全开（use=TRUE、declare=TRUE），旧工程的
    // SFCInit/SFCError 行为不会因为新增了这个键而消失；编辑器"标志设置"对话框把
    // 当前生效值（空表也按全开显示）逐项写出来。表是稀疏的：只存显式改过的项。
    struct FlagOption {
        bool use = true;
        bool declare = true;
    };
    std::map<std::string, FlagOption> flags;
    // CODESYS SFCProperty.CalcActiveTransOnly（缺省 false，随 SFC POU 存盘）：
    // 为真时转换状态量只在**源步全部激活**（对侧 SFCGeneratorTrans.StepCondition）
    // 的拍更新 —— 源步未激活的拍转换槽写 0，而不是跟着条件表达式走。它同时决定
    // 在线时是否给转换挂 `<转换>__` 监视格（见 SFCCellLayouter.cs:489-492）。
    // **必须随工程走而不是用户设置**：它改变生成码，编辑器与运行期必须看到同一个值。
    bool calcActiveTransOnly = false;
};

struct SfcStep {
    std::string id;      // 唯一 id（编辑器生成）
    std::string name;    // 步名（如 Step0；唯一）
    bool initial = false;
    double x = 0, y = 0; // 画布坐标
    std::vector<SfcActionAssoc> actions;  // 挂接的动作块
    // 终止步（IEC 61131-3 的 final step）：画布上双框标记"分支/流程到此结束"。
    // 与 initial 互斥（一个步不能既是起点又是终点）；语义上仍是普通步，编译不变。
    // 放在末尾是刻意的：SfcStep 在单测里按位置聚合初始化，
    // 插在中间会把 x/y/actions 整体错位一位。
    bool final = false;
    // ---- 以下字段同样只能追加在末尾（理由同上：位置聚合初始化） ----
    // 步超时监视：步连续激活时间达到 timeout 后把 timeoutFlag 置 TRUE，否则
    // FALSE（未激活也清 FALSE；重新激活重新计时）。timeout 取 TIME 字面量或
    // 已声明的变量（与动作时间同一解析口径，变量须为 TIME 系）；timeout 与
    // timeoutFlag **必须成对给出** —— 只给一个编译报错（没有监视位的超时
    // 算出来也没人看得见；没有超时的监视位永远是 FALSE，纯浪费）。
    std::string timeout;
    std::string timeoutFlag;
    // 宏步（IEC 61131-3 Ed.3）：子图。父步激活期间子图运行；激活沿初始化子图
    //（子图初始步进入），失活即整体复位（子图所有步状态清零），再次激活重新开始。
    // 子图内可见"自己的 + 所有祖先的"步名（同名时自己的遮蔽祖先的）；父图不能
    // 引用子图的步。id 只在各自图内唯一（编辑器子图重新编号）；动作名跨整棵
    // 图树全局唯一（动作表只有根图一份）。空 subchart.steps = 非宏步（旧工程
    // 读不到该键，天然如此）。
    SfcChart subchart;
    // MinTime (CODESYS): the step must have been active for at least minTime
    // before its outgoing transitions are evaluated - the contribution to a
    // transition's trigger becomes `<step>.x AND <step>.t >= minTime` (t =
    // elapsed time of the current activation). Value follows the step-timeout
    // rules: TIME literal or a declared variable; negative values are a
    // compile error. Empty = no limit (readers of old projects see no key).
    std::string minTime;
    // Entry/exit action (CODESYS E/X cells): the name of an action from the
    // action table, executed once on the step's activation / deactivation edge.
    // Same edges as qualifier P (activation) / P0 (deactivation); the only
    // difference is the storage slot. Empty = none.
    std::string entryAction;
    std::string exitAction;
    // Canvas breakpoints (same rule as LD/FBD: breakpoints belong to the document, persisted with the
    // diagram). JSON keys "Breakpoint"/"BreakpointOff", written only when set -- old projects have
    // no breakpoints without the keys.
    bool breakpoint = false;
    bool breakpointOff = false;
    // Element comment (CODESYS' per-element "Comment" attribute: the editor shows
    // it, and it is multi-line). Purely descriptive - the compiler never reads it,
    // it never affects semantics. Appended at the end on purpose (positional
    // aggregate init in tests/editor). JSON key "Comment", written only when
    // non-empty: readers of old projects see an empty comment.
    std::string comment;
};

struct SfcTransition {
    std::string id;
    std::vector<std::string> from;  // 源步 id（汇合转换 >1，须全部激活才可能触发）
    std::vector<std::string> to;    // 目标步 id（分叉转换 >1，触发后全部激活）
    std::string condition;          // 条件体（引用共享变量表）
    // 转换优先级（IEC 61131-3 的 "(PRIORITY := n)"，跟随参考 matiec 的
    // transition_priority）。同源转换同拍为真时只有排序最前的一条触发：
    // 先比 priority（数字小的先判定），相同再比声明（图形）顺序；0 = 未指定，
    // 与显式写 0 等价 —— 于是未指定的转换排在显式正优先级之前、负优先级之后
    //（参考的插入规则：按升序插到第一个严格更大者之前，未指定者按序追加）。
    int priority = 0;
    // 条件语言（IEC 61131-3 §6.5：转移条件可以用任意 IEC 语言写）。
    // 本实现支持 ST（默认）与 IL —— 与动作体共用同一份名单
    //（SfcSupportedActionLanguages），空串 = ST（旧工程没有该字段）。
    // IL 条件下 condition 是**指令序列**而不是表达式：编译时会在它之后追加
    // `ST <内部条件变量>`，把累加器里的值取出来当条件（见 SfcCompiler）。
    //
    // **必须排在 priority 之后**：这个结构体在测试与编辑器里有大量
    // `{"t1", {"s0"}, {"s1"}, "START", 2}` 这样的位置初始化，把新字段插进中间
    // 会让原来给 priority 的那一项静默变成语言名。
    std::string language;
    // Jump-token transition (SFC jump to a step): no condition body, appended
    // at the end on purpose (positional aggregate init in tests/editor).
    bool jump = false;
    // canvas breakpoint (same as SfcStep: persisted with the diagram via keys "Breakpoint"/"BreakpointOff", written only when set)
    bool breakpoint = false;
    bool breakpointOff = false;
    // Element comment (same as SfcStep: descriptive only, never read by the
    // compiler). Appended at the end on purpose (positional aggregate init).
    std::string comment;
};

// 受支持的动作限定符 —— 单一事实源：编辑器下拉、JSON 校验、编译检查共用此表。
// 此前四处各自硬编码 N/S/R/P，新增限定符（L/D/SD/DS/SL/P0/P1）时极易漏改某处而
// 静默丢数据。补限定符 = 改这里 + SfcCompiler 的执行侧。
const std::vector<std::string>& SfcSupportedQualifiers();
bool SfcIsValidQualifier(const std::string& q);
// 定时限定符（需要动作时间）：L/D/SD/DS/SL。判断只有这一处 —— 编辑器据它启用
// 时间输入框，编译器据它决定是否要求动作时间。
bool SfcIsTimedQualifier(const std::string& q);

// ---- 画布断点的元素 key（单一规则：画布与单测共用这一条，不再是两份镜像）----
// 只收**启用态**的标记：breakpointOff 是"留着标记但不停"，不能进调试器。
// 宏步子图按步逐层内嵌，而子图内 id 在每张图里都从 s0 重编，所以子图元素要带图层链前缀
//（"<宿主步id>/"，再深一层 "<a>/<b>/"）。这个拼法就是与 SfcCompiler 的
// SfcElementSpan::element 的**契约**（见 SfcCompiler 的 elemPfx 注释）：这里产出的 key
// 必须是编译器发过的 key，否则断点在画布上打得上、调试器却永远停不住。
// EditorWindow::elementBreakpoints() 按 POU 分组用本函数；sfc_test 用它在三层以上嵌套
// 对齐编译器（此前宿主侧的拼链是"同一规则的镜像"，三层以上没跑过端到端）。
std::vector<std::string> SfcBreakpointKeys(const SfcChart& chart);

// JSON 互转（schema version:2 —— from/to 恒为数组；v1 字符串端点仍可加载）。
// 增量字段一律"非默认值才写出"，读不到 = 旧工程的原语义，不需要升版本：
// priority（转换优先级）、final（终止步）、body/lang（动作挂接的内联体）、
// timeout/timeoutFlag/subchart（步超时与宏步）、interlock/indicators（互锁与指示器）。
// minTime/entryAction/exitAction (MinTime + entry/exit action cells).
nlohmann::json SfcToJson(const SfcChart& c);
bool SfcFromJson(const nlohmann::json& j, SfcChart& out, std::string& err);

} // namespace ladderapp
