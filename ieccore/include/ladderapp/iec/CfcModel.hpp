#pragma once
// ieccore 模块：CFC（连续功能图，IEC 61131-3 第 3 版图形语言）数据模型。
//
// 结构口径逐项对齐 CODESYS 反编译底账（.workbuddy/refs/codesys-cfc，比对文档
// docs/CODESYS-CFC反编译比对与移植可行性-2026-10-14.md）：
//   · 文档 = 一张扁平 items 表，**页本身也是 item**（[CO]CFCPage.cs:14-94），
//     items 序 = 语句发射序（[CO]AbstractCFCItemVisitor.cs:8-36 的固定遍历序）；
//   · 连接只存引脚 id 对（[CO]CFCConnection.cs:14-22），**连线的几何在另一张表**，
//     且只在有控制点时才落盘（[CO]CFCRoutingPathTable.cs:33-48）；
//   · 元件的块名/实例名/引脚标签都是**带自己 id 的文本项**，按
//     `Texts[输入数+输出数]` = 块名、`[…+1]` = 实例名、`Texts[i]` = 第 i 输入标签
//     的下标约定排布（[CO]CFCBoxElement.cs:745-771,1468-1511）；
//   · 修饰挂在**引脚**上而不是连线上（[CO]AbstractCFCPin.cs:11-33）：
//     Negated / SetReset(0,1,2=:=,S=,R=) / SetResetRef(3=REF=) / PretendsToBeConnected。
// id 是 long 顺序号（[CO]AddRemoveIdsVisitor.cs:61-82，不是 GUID），
// 由文档级发号器统一分配；Guid 在 CODESYS 里只用于类型标记与元件分组，
// 本模型把分组降级成一个 long 号（CfcElement::groupId）。
#include <map>
#include <set>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>

namespace ladderapp {

// ---- 元件种类（[CO]/[CE] 一一对应）----
// box          功能块/运算符/POU 调用（[CO]CFCBoxElement.cs）
// input        取值元件：0 入 1 出，文本就是表达式本身（[CO]CFCInputElement.cs:18-22）
// output       赋值元件：1 入 0 出，发射 `<名> := <源表达式>;`（[CO]CFCOutputElement.cs:64-115）
// sourceMark   源连接标号（1 入 0 出）—— 给信号命名，值往这里灌
// sinkMark     汇连接标号（0 入 1 出）—— 按名字取回源标号的表达式
// jump/label/return  页内控制流（[CO]CFCJumpElement.cs:62-89 发射 IF..JMP）
// selector     多路选择器（enum 受限，[CO]CFCSelectorElement.cs:71-95）
// composer     结构体/数组构造器（[CO]CFCComposerElement.cs:66-112）
// comment      注释框（无引脚）
// page         页（名字与说明是它的 texts[0]/texts[1]）
namespace cfc {

enum Kind {
    Box = 0,
    Input,
    Output,
    SourceMark,
    SinkMark,
    Jump,
    Label,
    Return,
    Selector,
    Composer,
    Comment,
    Page,
};
const char* KindName(Kind k);
bool KindFromName(const std::string& s, Kind& out);

// 引脚修饰（[CO]AbstractCFCPin.cs:132-163 的双字段编码：3 只存在于 setResetRef）。
enum SetResetRef {
    SrrAssign = 0,   // :=
    SrrSet = 1,      // S=
    SrrReset = 2,    // R=
    SrrRef = 3,      // REF=（本运行时不支持，编译期按对侧旧版本口径直接报错）
};

// 调用种类（[CO]CFCBoxElement.cs KindOfCall 的取值域）。本阶段实现 0/1/3/7 四形，
// 其余值在 JSON 里保留原样以工程文件不破，编译期按"未支持"点名 —— 对侧 2/5/6
// 是限定名/成员访问形态，7 之后是方法/属性（P9 的属性访问器宿主才需要）。
enum KindOfCall {
    KocOperator = 0,       // 运算符盒（中缀或函数式）
    KocFunction = 1,       // FUNCTION 调用：结果写隐式变量
    KocQualifiedName = 2,  // <Name>.<输出>（限定名取值，未实现）
    KocInstance = 3,       // FB 实例调用：<实例>(实参)，输出读 <实例>.<输出>
    KocFunctionMulti = 4,  // 返回值 + 多输出（归到 KocFunction 处理）
    KocQualifiedInstance = 5,
    KocInstanceAlias = 6,
    KocSideEffectOnly = 7,  // 只调用不取值（PROGRAM/FB 无主输出的形态）
    KocMethodResult = 8,
    KocPropertyGet = 9,
};

} // namespace cfc

// 文本项：块名/实例名/引脚标签/表达式/页名都走这一个类型（各自有 id，
// 交叉引用与 diff 才指得准 —— [CO]CFCRefactoringSupport.cs:60-193 就是按
// Text/Parameter 的 item id 定位引用点的）。
struct CfcText {
    long id = -1;
    std::string text;
    bool modifiable = true;   // EN/ENO 这类固定标签不可改（[CE]SingleEnEnoAction.cs:44-58）
};

struct CfcPin {
    long id = -1;
    int setReset = cfc::SrrAssign;  // 目标侧修饰（仅 output 元件的输入脚有语义）
    bool negated = false;           // 取反泡（NOT(expr)）
    bool pretendsConnected = false; // 画布显示为已连，实际未连（对侧同名属性）
    // IN_OUT 形参脚。**只在输入侧占一个脚**：对侧 CFC 与 FBD 在这里不是一套形状 ——
    // [CO]RefactoringAddVariableVisitor.cs:96-131 里 Scope==4（IN_OUT）建的是
    // CFCInOutPin（Direction==2）而 AddVariable 收的列表是 item.Inputs，
    // 旁边配的是一个 InputElement（实参名），不是输出脚。
    // 所以 CFC 里"回写的值"就写进那个实参变量本身，别按 FbdPinsFromIface 那样
    // 在两侧各造一个脚（那会让 IN_OUT 被映射两次，StLink 会判"形参重复映射"）。
    bool inOut = false;
};

// 工艺参数（[CO]CFCParameter.cs:12-127）：挂在**盒元件**上的一条"形参名 -> 值"，
// 用来给配方/工艺场景预设 FB 输入，不必在画布上摆一串常量块。字段逐项对齐对侧：
// Identifier/Value/InitialValue/Type + 展示用的 Category/Unit/Min/Max/Description。
// Instance 不在存档里，是"收集时"从宿主盒的实例名槽回填的（对侧 CFCParameterManager
// .Collect 同一做法：`p.Instance = <盒的实例名>`）——同一实例名下有多条参数即
// AmbigousInstanceUsage，合成初始化方法时按实例分组会指不准。
struct CfcParameter {
    long id = -1;
    std::string identifier;      // 形参名（被调 FB 接口上的名字）
    std::string value;           // 当前值；空 = 这条不发射
    std::string initialValue;    // 初值（Value 为空时由界面回退显示）
    std::string type;            // 类型文本（供编辑器做值校验/输入助手）
    int origin = 0;              // ParameterOrigin（对侧 3.5.7 起；0 = 默认）
    // 纯展示/编辑辅助字段（不参与发射）
    std::string category, unit, min, max, description;
    // 收集时回填（不落盘）
    std::string instance;
};

struct CfcElement {
    long id = -1;
    cfc::Kind kind = cfc::Box;
    std::string kindStr;         // JSON 原文（渲染/诊断用，模型判定用 kind）
    long pageId = 0;             // 归属页（0 = 无页语境，CODESYS 的 OwningPageId）
    long groupId = 0;            // 元件分组（CODESYS 是 Guid）
    int executionOrder = -1;     // 用户钉住的执行次序号（-1 = 未钉）
    double x = 0, y = 0, w = 0, h = 0;   // 绝对包围盒（页内单位，编译期不用）
    bool visible = true;         // 叠放次序由 items 序 + 该位表达？（P4 用，先占位）

    // ---- box 专用 ----
    int kindOfCall = cfc::KocOperator;
    bool enEno = false;          // EN/ENO 门（[CE]SingleEnEnoAction.cs）
    bool containsExtensibleInputs = false;  // 可扩展输入（AND/OR/…）
    bool forced = false;         // 允许强制（CanForceValue）
    std::string typeName;        // composer/selector 的类型文本
    double marginWidth = 0;      // 页的页边宽度（[CO]CFCPage.cs 的 MarginWidth），仅 page 用

    std::vector<CfcPin> inputs;
    std::vector<CfcPin> outputs;
    // 文本项，**排布按 CODESYS 下标约定**：
    //   [0..inputs) = 输入标签、[inputs, inputs+outputs) = 输出标签、
    //   [inputs+outputs] = 块名、[inputs+outputs+1] = 实例名。
    // 引脚增删必须同步搬这里（[CO]RefactoringReorderVariablesVisitor.cs:44-122
    // 的对侧做法就是 Inputs/Outputs/Texts 一起动）。走下面的成员函数，别裸改。
    std::vector<CfcText> texts;
    // 工艺参数（只盒元件有）：参数表与"准备参数"表。对侧是 ICFCElement.Parameters /
    // ICFCElement4.PreparedParameters 两份（[CO]CFCParameterManager.cs:42-74 两份都收）。
    std::vector<CfcParameter> parameters;
    std::vector<CfcParameter> preparedParameters;

    // ---- 文本槽读写（下标约定的唯一出口，别让调用方自己算下标）----
    std::string name() const;        // texts[inputs+outputs]
    std::string instance() const;    // texts[inputs+outputs+1]
    std::string inputText(size_t i) const;
    std::string outputText(size_t j) const;
    void setName(const std::string& s);
    void setInstance(const std::string& s);
    void setInputText(size_t i, const std::string& s);
    void setOutputText(size_t j, const std::string& s);
    // 把 texts 补到 inputs+outputs+2（名与实例两个尾槽）。没有引脚的元件
    // （标签/注释/页）一次 Append* 都不会跑，不补这一步 setName 就静默失败。
    // 新文本项的 id 留 -1，由图级入口（InsertElement/FromJson）统一发号。
    void EnsureTextSlots();
    // 引脚增删：同步搬 texts，保证上表下标约定不被破坏
    void AppendInput(std::string label = std::string());
    void AppendOutput(std::string label = std::string());
    void RemoveInput(size_t i);
    void RemoveOutput(size_t j);
    // 在 index 处插入一脚（index<0 或越界 = 追加到末尾），同步搬 texts。
    // 用于"接口里新增变量 → 盒上补一脚"（[CO]RefactoringAddVariableVisitor.cs:278-292）。
    void InsertInput(size_t index, std::string label = std::string());
    void InsertOutput(size_t index, std::string label = std::string());
};

struct CfcConnection {
    long id = -1;
    long sourcePinId = -1;   // 输出侧引脚 id
    long destPinId = -1;     // 输入侧引脚 id
};

// 连线路径点（[CO]CFCPoint.cs:13-31：X/Y 是整数栅格坐标，IsJoint 表示干线共享点，
// Flags 256 表示用户控制点）。**只有含控制点的路径才落盘**，其余每次重算。
struct CfcPoint {
    int x = 0;
    int y = 0;
    bool joint = false;
    bool controlPoint = false;
};

struct CfcRoutingPath {
    long connectionId = -1;
    std::vector<CfcPoint> points;
    bool locked = false;     // 锁定：只平移不重排（[CE]ConnectionRoutingVisitor.cs:100-140）
};

// 轴对齐矩形（路由障碍物；不引 Qt，保持 ieccore 无 GUI 依赖）。
struct CfcRect {
    double x = 0, y = 0, w = 0, h = 0;
};

struct CfcGraph {
    std::vector<CfcElement> items;    // 文档序 == 发射序
    std::vector<CfcConnection> connections;
    std::vector<CfcRoutingPath> paths;
    long nextId = 1;                  // 发号器（[CO]AddRemoveIdsVisitor.cs:31 的口径）

    // ---- 引脚 id ↔ 元件/下标 解析（对侧靠 OwningList.Owner 上溯，这里建表）----
    // 连接按引脚 id 存，所以"引脚属于哪个元件、是第几个引脚"必须能反查 ——
    // 与 CODESYS 同一理由：画布拖动/重排/复制粘贴都只改元件，不该去改连线。
    struct PinRef {
        int elementIndex = -1;   // items 下标
        bool input = true;       // 输入侧还是输出侧
        int pinIndex = -1;
    };
    void BuildIndex(std::map<long, PinRef>& pins,
                    std::map<long, const CfcConnection*>& bySourcePin,
                    std::map<long, const CfcConnection*>& byDestPin) const;

    long AllocId();
};

// 元件文本槽访问的自由函数版本（CfcElement 是容器里的值类型，成员函数与
// 下标访问同样可用，这里只是把"取不到就空串"的规则集中一处）。
std::string CfcElementName(const CfcElement& e);
std::string CfcElementInstance(const CfcElement& e);

// ---- 隐式变量命名（[CO]Common.cs:154-169）----
// CODESYS 现行拼法是 `<POU 或动作名>__ImpVar__<引脚 id>`（3.5.3 之前是单下划线
// 外加 `{implicit on/off}` 包夹）。这里用引脚 id 而不是输出下标：对侧
// `GetImplicitVariable(i)` 传的下标只在"一个元件内"唯一，跨元件同名会撞；
// 我们用全局唯一引脚 id 后，隐式变量集合天然与 items 序无关。
std::string CfcImplicitVarName(const std::string& pouName, long pinId);
bool CfcIsImplicitVar(const std::string& name);

// ---- 排序与反馈（[CE]GfxEdAdapter.cs:1200-1540 的 MakeNetwork/OrderNetwork/FindFeedbacks）----
// CFC 的"连续"语义不是延迟原语：发射序 = items 序，反馈边上读到的就是上一拍的槽值
// （IR 变量跨扫描驻留，见 FbdCompiler.cpp:463-476 同一机制）。所以这里只做两件事：
//   1) 网络分组（无向连通分量）—— 逐网络排序，网络之间不互相牵制；
//   2) 反馈标记 —— 某个输入引脚的传递闭包能回到自己，就是反馈（对侧
//      FindFeedbacks/HasFeedback 的 memo 化 DFS，bool[] 按输入脚下标存）。
struct CfcOrderInfo {
    // (元件 id, 输入脚下标) -> 该输入读的是上一拍值
    std::map<std::pair<long, int>, bool> feedback;
    std::vector<std::vector<long>> networks;   // 每网络的元件 id 集（按 items 序）
};
CfcOrderInfo CfcAnalyzeOrder(const CfcGraph& g);

// 把 items 按数据流重排（"按拓扑整理"命令的实现，[CE]OrderByTopologyCommand）。
// 规则与对侧一致：
//   · 钉了 executionOrder 的元件与 selector **不动**（对侧把它们留在原位当锚）；
//   · 其余元件按"所有已排序的前驱都到齐了才入列"推进；
//   · 推不动（成环）时按原相对次序整批落下 —— 环就是这么断的。
// 返回假 = 有环（次序仍然是合法的确定性序，只是调用方该提示用户）。
bool CfcOrderByTopology(CfcGraph& g);

// 选中域整理（对侧 [CE]OrderByTopologyCommand 的 requiresSelection:true：只把**选中的**
// 逐条摘出来按拓扑插回，未选的不跟着挪）。我方口径：非选中元件的位置一格不动，选中元件
// 按"整图拓扑序里的名次"升序填回它们原本占的那些槽 —— 比整图重排更可控（用户挑几个块
// 整理，不该把别人也搬走）。ids 为空 = 什么都不做，返回假（对侧那条命令直接灰着）。
// 返回假 = 全图有环（次序仍然是确定性的，调用方该提示用户）。
bool CfcOrderByTopologySelected(CfcGraph& g, const std::vector<long>& ids);

// 按数据流整理执行次序（对侧 [CE]OrderByDataFlowCommand + GfxEdAdapter.cs:1071-1155）：
// 把产出语句的元件按数据流连通分量（网络）分组，网络间按页序→左上角 (y, x) 排，
// 网络内按数据流拓扑（上游先于下游，同层按 x→y）连续排列；钉了 executionOrder 的
// 元件保留锚点语义。返回假 = 存在反馈环（仍产出确定性序）。
bool CfcOrderByDataFlow(CfcGraph& g);

// 手动钉第 N 位（对侧 [CE]SetExecutionOrderCommand + SetExecutionOrderAction.cs:25-46：
// 单选一个产出语句的元件，弹框输入 N，把它插到"执行序==N"的那个元件前面）。
// 同时把 executionOrder 字段写成 N —— 这正是它从此变成锚点的机制（CfcOrderByTopology
// 不动钉了序的元件）。ordinal<1、元件不产出语句、或选的元件不在图里 → 返回假且不动图。
// N 超出元件总数时钳到末位（对侧同样是"落到最后一个之后"，不是报错）。
bool CfcSetExecutionOrder(CfcGraph& g, long id, int ordinal);

// 当前发射名次（1-based，只数**产出语句**的元件 —— 与对侧 FillExecutionOrderTable 同一
// 口径）。不产出语句或查不到时返回 -1。对话框显示"现在第几位"、判据都读它。
int CfcExecutionOrdinal(const CfcGraph& g, long id);

// 产出语句的元件总数（对话框用它说"N 最大能填到几"）
int CfcEmitterCount(const CfcGraph& g);

// 插入元件时维持拓扑：先按用户给的落点插，再就地做一次局部整理
// （对侧 TopologicalInsert，[CO]RefactoringAddVariableVisitor.cs 的 DoActionFinal）。
void CfcTopologicalInsert(CfcGraph& g, const CfcElement& e);

// ---- 重构：接口变量 ↔ 盒引脚（[CO]Refactoring{Add,Remove,Reorder}VariablesVisitor.cs）----
// CFC 的引脚标签就是形参名，所以"接口里改了变量"必须同步搬到盒的引脚上：不搬，
// 编译期会报"形参对不上"，全局改名会留悬空名。三个操作都只动 pins/texts 两组，
// 且**保持 texts 的下标约定**（[输入标签][输出标签][块名][实例名]）不被破坏。
//
// 与对侧 CanChangeText 的取舍：对侧按"引用点偏移量 + 长度"做区间替换，并在替换前
// 复核该区间仍是旧名（防陈旧引用）。我方引脚文本槽里存的是完整表达式，重写走
// **整词替换**（见 EditorWindow::RewriteStIdents），天然不受偏移量陈旧影响 ——
// 同一道防线换了个更稳的实现，故不另设 CanChangeText。

// 重排：按 newOrder 里的名字（大小写不敏感）重排输入/输出脚；名字不在该元件上的
// 项跳过，未列名的脚按原相对序补到末尾（对侧 ReorderPins/ReorderTexts 同形）。
// 返回实际发生位移的脚数（0 = 无需改动，调用方据此跳过落盘）。
int CfcReorderPins(CfcElement& e, const std::vector<std::string>& newInputOrder,
                   const std::vector<std::string>& newOutputOrder);

// 删脚：按标签名（大小写不敏感）删输入/输出脚及其文本槽。返回删掉的脚数。
int CfcRemovePinByLabel(CfcElement& e, const std::string& label, bool input);

// 删"未用"的输入脚（**镂空**，不是只摘尾巴）：逆序扫 [keepMin, size) 这一段，没接线的
// 脚连脚带文本槽一起摘。连线按**引脚 id** 存（CfcConnection::destPinId），摘脚只让后面
// 的脚下标前移、RemoveInput 同步搬文本槽 —— 所以"摘中间脚要整批改映射"这个顾虑实际
// 不存在（对侧也是按引脚对象删，不是按下标）。前提：引脚标签与形参一一对应的盒
// （POU 调用盒）不走这条 —— 它的脚按标签对位，摘一个就让后面的形参错位；可扩展段
// （containsExtensibleInputs 的运算符盒，AND/OR/MIN/MAX…）多一个少一个都合法，编译器
// 本来就是按次序收操作数。keepMin = 至少要留几个输入脚（可变元数运算符至少 2）。
// 返回删掉的脚数。
int CfcRemoveUnusedInputPins(CfcGraph& g, long elementId, size_t keepMin);

// EN/ENO 门（[CE]SingleEnEnoAction.cs）：**开 = 在 0 号位插一枚 EN 输入脚 + 一枚 ENO
// 输出脚，关 = 把这两枚摘掉**。不是只翻 enEno 标志：编译器把 inputs[0] 当 EN、outputs[0]
// 当 ENO（CfcCompiler 的 firstIn / mainOut 都按这个偏移算），只翻标志会让原来的 0 号脚
// 被重新解释成 EN —— 标志开着、语义整体错位。插/摘都走 InsertInput/RemoveInput（同步搬
// texts 的下标约定），新脚/新文本槽的 id 由本函数统一发（g.AllocId）。
// ENO 插在 0 号位后，FUNCTION 的返回值脚自然落到 1 号位 —— 正是编译器期望的位置
// （mainOut = enEno ? 1 : 0）。EN/ENO 两枚标签是固定标签（modifiable=false，画布不给改）。
// 返回 false = 没改：已是目标态、盒上已有 EN/ENO 同名脚（插了就是两枚 EN，另一枚成死脚）、
// 或 EN 脚还接着线（摘脚会静默丢连线）。原因写进 why（可空）。
bool CfcSetEnEno(CfcGraph& g, long elementId, bool on, std::string* why);

// 图级"删变量"：删掉名字槽正好是 varName 的输入/输出元件（连同其连线），
// 再删掉盒上标签等于 varName 的脚（连同其连线）。返回删掉的元件数。
// 名字槽是含该标识符的复合表达式时不删元件（只留由调用方做整词重写）——
// 与对侧 HandleInputOrOutput 的"表达式有副作用则只改文本"同一保守口径。
int CfcDropVariable(CfcGraph& g, const std::string& varName);

// 剪掉两端引脚已不存在的连线（引脚被删/被重排后的收尾，防悬空连接）。
// 返回剪掉的连线数。
int CfcPruneConnections(CfcGraph& g);

// ---- 分组（[CE]AbstractElementGroupAction.cs:39-73）----
// 对侧把"选中元件 + 与它们相连的连线"都盖同一个 ElementGroupId（Guid）；
// 我方连线没有 groupId 字段（连接表只存引脚 id 对、几何是派生的），所以**只给元件盖号**。
// 分组纯属组织信息：不参与编译、不改发射序、不改存档语义（groupId 已是稀疏键往返）。
long CfcGroupElements(CfcGraph& g, const std::vector<long>& ids);   // 返回新组号，0 = 没有可分组元件
int CfcUngroupElements(CfcGraph& g, long groupId);                  // 复位该组全部元件，返回条数
std::vector<long> CfcGroupMembers(const CfcGraph& g, long groupId); // 该组成员 id（文档序）

// ---- 叠放序（[CE]GfxEdAdapter 的 SendToFront / SendToBack）----
// **警告**：CFC 的 items 序 = 语句发射序（见本文件头注释），所以"置前/置后"**不是**
// 纯显示动作 —— 它会改变程序语义（对侧同一个 List 既管画也管执行，确实如此）。
// 调用方（画布菜单）必须先向用户确认，再调这里。返回是否真的动了。
bool CfcSendToFront(CfcGraph& g, const std::vector<long>& ids);   // 移到 items 末尾（最后发射、画在最上层）
bool CfcSendToBack(CfcGraph& g, const std::vector<long>& ids);    // 移到 items 开头（最先发射、画在最下层）

// ---- 连线按数据类型着色（[CE]GfxEdAdapter.GetPenForType + OptionsHelper.LineColors）----
// 对侧是"用户可配的 类型 -> 颜色 表"（缺省空表 = 全黑），配在 EditLineColorsDialog。
// 这里只做**纯映射**：类型文本 -> 颜色档；颜色档由画布翻成 QColor。
// 返回 0 = 默认（空/未知/非基本类型），>0 = 具体档位。
enum CfcColorSlot {
    CfcColorDefault = 0,
    CfcColorBool = 1,          // BOOL
    CfcColorBitStr = 2,        // BYTE / WORD / DWORD / LWORD
    CfcColorIntSigned = 3,     // SINT / INT / DINT / LINT
    CfcColorIntUnsigned = 4,   // USINT / UINT / UDINT / ULINT
    CfcColorReal = 5,          // REAL / LREAL
    CfcColorString = 6,        // STRING / WSTRING / CHAR / WCHAR
    CfcColorTime = 7,          // TIME / LTIME / DATE / TOD / DT 族
    CfcColorOther = 8,         // 其它（枚举/结构/数组元素…）
};
// 大小写不敏感；能吃命名空间前缀（NS.TYPE）、数组（ARRAY[..] OF T）与参数后缀（STRING(80)）。
int CfcTypeColorSlot(const std::string& typeText);

// ---- 工艺参数与合成初始化方法（[CO]CFCParameterManager / CFCParameterInitializationMethodObject）----
// 参数收集结果：每条参数带上它的宿主盒实例名（对侧 Collect 回填 Instance）。
struct CfcParamRef {
    long elementId = -1;         // 宿主盒元件 id（合成时发 `{p <id>}` 定位）
    std::string elementName;     // 宿主盒的块名
    CfcParameter param;          // param.instance 已回填
    bool prepared = false;       // 来自 PreparedParameters 表
};
struct CfcParamSet {
    std::vector<CfcParamRef> params;   // 按 (实例名, 元件 id, 形参名) 稳定排序
    bool ambiguousInstance = false;    // 同一实例名出现在多个盒上（AmbigousInstanceUsage）
};
CfcParamSet CfcCollectParameters(const CfcGraph& g);

// 合成初始化方法的命名（对侧 Common.cs:51-55 的三条常量）：
//   方法名  __InitializeParameters_<POU>     返回类型 BOOL
//   标志位  __bInitParameters_<POU>
std::string CfcParameterInitMethodName(const std::string& pouName);
std::string CfcParameterInitVariableName(const std::string& pouName);
const char* CfcParameterInitReturnType();   // "BOOL"

// 合成初始化方法体（只读文本，供"查看生成的 ST"/导出用）：
// 每条有值参数发一行 `<实例>.<形参> := <值>;`，前置 `{p <元件 id>}` 定位注释
// （对侧 CFCParameterInitializationMethodObject.cs:186-219 同一形制）。
// 参数为空时返回空串（调用方据此判定"没有初始化方法"）。
std::string CfcSynthesizeParameterInit(const std::string& pouName, const CfcGraph& g);

// 参数表列的**稳定键**，顺序就是对话框的列序（对侧 [CE]ParameterModel.cs:41-48 的 8 列
// Parameter/Type/Value/InitialValue/Min/Max/Unit/Description，再加一列**只读**的"准备值"）。
// 标题由对话框按当前界面语言 tr()，判据只认键 —— 界面文案随语言变，不能拿它当锚点。
const std::vector<std::string>& CfcParamColumns();
int CfcParamColumnIndex(const std::string& key);   // 找不到返回 -1
// 一条参数合不合格。空串 = 合格；非空 = 人话原因（对话框据此拒绝关闭并点名到行）。
// 规则：形参名必须是合法标识符；值可以留空（留空 = 这条不发射，对侧 :212 同）；
// 给了 Min/Max 且都是数值时，值也必须是数值且落在界内。
std::string CfcParamValidate(const CfcParameter& p);
// 准备值提升（[CE]IncurPreparedParametersAction.cs）：把 preparedParameters 的值写进
// parameters 里的同名项（Origin==0 那条），随后清空 prepared。返回提升的条数。
// prepared 里有 parameters 没有的形参名时**新增一条**（对侧也是按标识符找，找不到就
// 由准备值表补位）。
size_t CfcAcceptPreparedParameters(CfcElement& e);

// ---- 双向合并 diff 与影子图元（[CE]CFCDiff.cs / CFCShadowElementCell.cs）----
// 对侧那套 diff 挂在 ProjectCompare 的虚拟行/AcceptState/IDiffItem 上，与宿主强耦合；
// 这里抽出**与宿主无关的结构差**：以元件 id 为身份键（id 跨改名稳定，见头注释），
// 逐项比对；连线按 (源引脚 id, 目标引脚 id) 对为键。影子图元是"另一侧独有的元件
// 在当前侧画成半透明幽灵"，让差量在**原位**可见（对侧 CFCShadowElementCell 同旨）。
enum class CfcDiffState { Same, Added, Removed, Changed, OrderChanged };

struct CfcDiffEntry {
    bool isConnection = false;   // true = 连线条目，false = 元件条目
    CfcDiffState state = CfcDiffState::Same;
    long id = -1;                // 元件 id 或连线 id（右图优先，右图没有则用左图 id）
    long srcPin = -1, dstPin = -1;   // 仅连线条目
};

struct CfcDiffResult {
    std::vector<CfcDiffEntry> entries;   // 仅含非 Same 的条目（Same 不进表，省内存）
    int additions = 0;                   // 右图新增
    int deletions = 0;                   // 左图独有（右图删除）
    int changes = 0;                     // 两侧都有但内容变了
    int orderChanges = 0;                // 两侧内容相同但执行序/页归属变了（软差异）
};

// ignoreWhitespace：比较文本槽时折叠空白；ignoreComments：忽略注释元件的差异。
CfcDiffResult CfcDiff(const CfcGraph& left, const CfcGraph& right,
                      bool ignoreWhitespace = false, bool ignoreComments = false);

// 影子图元：在 base 画布上，为 other 独有（base 没有）的元件各产出一条幽灵，
// 位置取该元件在 other 里的包围盒（对侧影子沿用原侧坐标）。
struct CfcShadow {
    long elementId = -1;
    CfcDiffState state = CfcDiffState::Added;   // Added = 只在 other 有（base 该补）
    double x = 0, y = 0, w = 0, h = 0;
    std::string label;                           // 供幽灵上写字（块名/元件种类名）
};
std::vector<CfcShadow> CfcShadowItems(const CfcGraph& base, const CfcGraph& other);

// 元件的规范化签名（diff 与"是否有改动"判定共用；文本槽按序拼，空白按开关折叠）。
std::string CfcElementSignature(const CfcElement& e, bool ignoreWhitespace = false,
                                bool ignoreComments = false);

// ---- 绕径路由（[CE]RoutingTable.cs / [CE]ConnectionRoutingVisitor）----
// 纯几何、不碰图：从 (ax,ay) 引出、到 (bx,by) 接入，绕开 obstacles 里的矩形，
// 返回**含首尾引脚点**的正交折线（相邻点必共线，H/V 交替）。exitDx/entryDx 是
// 两端水平短桩（对侧引脚外伸段）。
//
// **两段式**：
//   1) 先按对侧惯用形状生成一条候选（正向 H-V-H + 竖段通道避障，反向绕上/下自由
//      通道），整条做净空校验；**干净就原样返回**（与通道选择版逐字节一致）。
//   2) 候选被挡（同行连线中间有元件、墙后绕行、回折会压住自己的块…）时上
//      **Lee 波面**（`CfcRouteWavefront`）：1 栅格步长、4 邻域、A* 带折角代价与
//      中点偏好、障碍按 clearance 膨胀、步数上限 maxSteps（对侧 500）。
//   3) 波面也没路（超上限/搜索框过大）时回退候选 —— 至少给一条确定的折线；
//      **并如实报告**（report：fellBack + 卡在哪，见 CfcRouteFail），
//      调用方（画布）据此把这条线标成警示态，不静默。
//
// 失败报告不改变几何：report 只带信息，旧调用点不传即行为不变。

// Lee 波面绕行（[CE]RoutingTable.cs:1004-1086 PerformBroadcast + SparsePointArray）。
// 与对侧的差异只有两点，都是**收紧**：① 对侧是纯 BFS（只最小化步数， staircase
// 折角多），这里 A* 给折角记 bendCost，先少折角再短；② 落点加一个很小的"中点偏好"
// （<1 步），让无障碍时仍走两引脚中间那条通道，观感与对侧手工排版一致。
// 方向约束（否则最短解会回折压住源引脚那一列）：起始不许朝 -x，到达目标桩
// 也不许朝 -x —— 入口短桩本来就是 +x 方向，回折等于绕着目标引脚画一个钩。
// 存储与对侧一样是**稀疏**的（[CE]SparsePointArray.cs：字典键 (x<<16)|y）：态表
// cost/parent 与障碍位图按 32×32 块按需分配，没碰过的块不占内存 —— 只有堆打包的
// 23 位 state 字段还约束 cells < 2^21。
struct CfcRouteOptions {
    double clearance = 6.0;    // 与障碍的净空（同对侧 kRouteClear）
    int    maxSteps  = 500;    // 步数预算（对侧 nMaxDistance = 500）
    int    maxPops   = 60000;  // A* 出堆次数上限：超了放弃，由调用方回退候选（对侧的 breakAfter）
    int    slack     = 24;     // 搜索框在"引脚+障碍"包围盒外再放宽多少栅格
    double bendCost  = 10.0;   // 每个折角折算的步数（>1 才会真的去少折角）
    double exitDx    = 12.0;   // 出口水平短桩长（同 CfcRouteOrthogonal 的形参）
    double entryDx   = 12.0;   // 入口水平短桩长
};

// 绕行失败原因 —— 对侧 RoutingTable 把绕不出的连线记进 `_unroutableConnections`
// （AddUnroutableConnection/SaveUnroutableConnections），这里是等价物：
// 静默回退候选是最难归因的"没反应"，必须能说出卡在哪。
enum class CfcRouteFail {
    None,        // 没失败（含波面成功、候选本就干净）
    Blocked,     // 起点/终点所在栅格就被膨胀后的障碍挡住
    StepBudget,  // maxSteps 内找不到路（对侧 nMaxDistance）
    PopBudget,   // 出堆次数超 maxPops（活太多，宁可折线丑不可卡 UI）
    BoxTooLarge, // 搜索框/态块预算超限
};
struct CfcRouteReport {
    bool fellBack = false;              // 最终交回的是回退候选，不是干净路
    CfcRouteFail why = CfcRouteFail::None;
};
std::vector<CfcPoint> CfcRouteOrthogonal(double ax, double ay, double bx, double by,
                                         const std::vector<CfcRect>& obstacles,
                                         double exitDx = 12.0, double entryDx = 12.0,
                                         CfcRouteReport* report = nullptr);
std::vector<CfcPoint> CfcRouteWavefront(double ax, double ay, double bx, double by,
                                        const std::vector<CfcRect>& obstacles,
                                        const CfcRouteOptions& opt = CfcRouteOptions(),
                                        CfcRouteFail* why = nullptr);

// ---- 共享起点整组路由（对侧 [CE]RoutingTable.RouteAllConnections 的 joint 语义）----
// 对侧把**同一起点**（同一输出引脚/同一点）的多条连线放在一次广播里寻路：回填每条
// 目的路径时，路上遇到已被别的连线占用的点就 PerformJoint —— 新线在那里并入干路，
// 并把该点写进对方的路径（FillRoutingPathTable）。效果是扇出时后加的线贴着已有干路
// 走成 T 形分叉，而不是另起一条平行线。
//
// 这里做等价的最小实现：同起点的一组先各自算最短折线（fixed 非空的存盘/锁定路径不
// 重算），再按折线长度从长到短作为干路候选；每条较短连线尝试在干路的每个可并入点
// 分叉，**只有"干路前缀 + 分叉段"的总长不大于它自己独立走线时才并入** —— 对侧的
// joint 只发生在最短路上，长出来的绕路不会被 BFS 选中。分叉段必须与干路在并入点
// 垂直（否则是叠在干路上而不是 T 形），且不得再压回干路。
//
// 输出与 reqs 同序；fixed 路径原样回填、report 清零。纯函数、无 Qt 依赖。
struct CfcGroupRouteRequest {
    CfcPoint dest;                    // 目的引脚栅格点
    std::vector<CfcRect> obstacles;   // 该连接的路由障碍（含两端宿主块，短桩有豁免）
    std::vector<CfcPoint> fixed;      // 非空 = 存盘/锁定路径：整条不重算
};
struct CfcGroupRouteResult {
    std::vector<CfcPoint> points;
    CfcRouteReport report;
};
std::vector<CfcGroupRouteResult> CfcRouteSharedStart(
    const CfcPoint& start, const std::vector<CfcGroupRouteRequest>& reqs);

// 干线结点（关节）标注 —— 对侧 [CE]RoutingTable.cs IsJointByConnections 的口径：
// 一个（栅格）点的四邻域里 **≥3 个方向有连线经过**（任意一条折线的某段覆盖该邻点，
// 端点与段内部都算），它就是干线结点。直行(2 向)/拐角(2 向)/端点(≤2 向)都不是；
// T 形分叉(3)与十字(4)才是。这正是"多连线共享干结点"的几何定义：两条线叠在同一段
// 干路上，分叉点（含段内部的穿越点）即 joint。
// 输入必须是同屏**所有**连线的当前折线（干路本来就是跨连线才看得见），输出是所有
// joint 点的去重列表（世界栅格坐标）。空 paths / 单点折线返回空表，不抛。
// joint 是**派生属性**（像自动路由本身一样每次重算）：模型已带 CfcPoint::joint 字段
// 供含控制点的存盘路径表达，但场景侧一律以本函数重算为准，不依赖落盘值。
std::vector<CfcPoint> CfcMarkJoints(const std::vector<std::vector<CfcPoint>>& paths);

// ---- 连线控制点编辑（[CE]MoveConnectionLineAction / ConnectionRoutingVisitor）----
// 路径表只在"含控制点或锁定"时保留（CfcToJson 同规则）。这些操作按需建路径、
// 改控制点，并在"删到没有控制点且未锁定"时把整条路径移出表（回到自动路由）。
// 插入控制点时若还没有存盘路径，用 basePath（画布算出的自动折线）当底稿。
// 返回新控制点在路径点数组里的下标；失败返回 -1。
int CfcAddControlPoint(CfcGraph& g, long connectionId, const std::vector<CfcPoint>& basePath,
                       int x, int y);
bool CfcMoveControlPoint(CfcGraph& g, long connectionId, int index, int x, int y);
bool CfcRemoveControlPoint(CfcGraph& g, long connectionId, int index);
// 平移某一段（线段拖动）：段 i 连接点 i 与 i+1；水平段改 y、竖直段改 x。
bool CfcMoveSegment(CfcGraph& g, long connectionId, int segIndex, int delta);
void CfcSetPathLocked(CfcGraph& g, long connectionId, bool locked);
void CfcClearRoutingPath(CfcGraph& g, long connectionId);   // 回到自动路由

// 跨页网标解析：汇标号 → 源标号（按名，大小写不敏感）。
// 未找到/重名分别给诊断，口径同 [CO]CFCSinkConnectionMark.cs:68-85,258-280。
struct CfcMarkResolve {
    const CfcElement* source = nullptr;   // 解析到的源标号，未找到为空
    std::string error;                    // 非空 = SourceConnectionMarkNotExisting / MultipleSource…
};
CfcMarkResolve CfcResolveMark(const CfcGraph& g, const CfcElement& sink);

// ---- 页（对侧页是一等 item，不是一种容器：[CO]CFCPage.cs:14-94）----
// 页的名字/说明就是它的 texts[0]/texts[1]，幅面就是元件自己的 bounds；元素靠 pageId
// 归属。**页不产语句**，所以调整页序不会改变发射序（元素之间的相对次序一个不动）。
std::vector<long> CfcPageIds(const CfcGraph& g);            // 文档序
std::string CfcPageName(const CfcElement& page);
std::string CfcPageDescription(const CfcElement& page);
void CfcSetPageName(CfcElement& page, const std::string& name);
void CfcSetPageDescription(CfcElement& page, const std::string& text);

// 越界判据：归属该页、但包围盒不在页幅面里的元素 id。对侧在"编辑工作表"对话框里
// 用 boundingRectangle 包含关系做同一件事（[CE]EditWorkingSheetDialog.cs:91-194），
// 只是它拦在保存那一刻，我方先报出来让画布画红框、对话框再决定拦不拦。
std::vector<long> CfcElementsOutsidePage(const CfcGraph& g, long pageId);

// 页序命令（对侧 MovePageUp/MovePageDown + SendPageToBack/SendPageToFront）。
// delta 是两个相邻页之间的位移，越界返回 false 且不改图。
bool CfcMovePage(CfcGraph& g, long pageId, int delta);

// 双击网标跳页：汇标号 -> 同名源标号所在的页（对侧 GetNeighborCell 就是这个动作，
// [CE]CFCSourceConnectionMarkCell.cs:41-52、CFCSinkConnectionMarkCell.cs:39-49）。
// 返回目标页 id；解析失败给诊断文案，与编译期共用同一句判据。
long CfcMarkNeighborPage(const CfcGraph& g, const CfcElement& mark, std::string& why);

// JSON 互转（schema version:1；与 FbdToJson 同一稀疏键风格：默认值不写键，
// 老工程与工具看到的字节不变）
nlohmann::json CfcToJson(const CfcGraph& g);
bool CfcFromJson(const nlohmann::json& j, CfcGraph& out, std::string& err);

} // namespace ladderapp
