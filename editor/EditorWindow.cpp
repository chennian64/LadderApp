// EditorWindow 实现：POU 多页签主窗口（v3 多语言工程）。
// 约定：保存/检查/调试前先 syncEditorsToDoc() 把各页签编辑器内容拉回 m_doc，
// 之后全部走文档模型（与运行时 LoadAndCompile 同构），UI 不直接参与编译。
#include "EditorWindow.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>     // LD 的系统剪贴板（跨工程粘贴）
#include <QCloseEvent>
#include <QDateTime>     // deadline of the virtual-PLC connect retry
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QSpinBox>
#include <QMimeData>
#include <QDockWidget>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QDialog>            // 查看生成的 ST（CFC）对话框
#include <QDialogButtonBox>
#include <QFont>
#include <QFormLayout>
#include <QGraphicsScene>
#include <QGraphicsView>
#include <QLabel>
#include <QPlainTextEdit>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPageLayout>   // 导出 PDF（QPdfWriter 的页面版式）
#include <QPageSize>
#include <QPdfWriter>
#include <QPolygon>      // page-edge connection marks (print/PDF triangles)
#include <QPrintDialog>  // 打印当前图形页（文件→打印）
#include <QPrinter>
#include <QProcess>      // language switch "restart now": startDetached launches a new instance
#include <QPushButton>
#include <QSettings>
#include <QRegularExpression>
#include <QStatusBar>
#include <QTabWidget>
#include <QMenu>
#include <QTableWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <functional>
#include <QHBoxLayout>
#include <QActionGroup>
#include <algorithm>
#include <cctype>
#include <cstdio>
#include <set>

#include <nlohmann/json.hpp>

#include "AppIcons.h"
#include "AddVarDialog.h"
#include "BasicInstrPanel.h"
#include "DeviceManager.h"
#include "EtherCatConfigDialog.h"
#include "EtherCatMonitor.h"
#include "EdgeMonitorPanel.h"
#include "SfcFlagPanel.h"   // SFC runtime flags: live values of the 12 implemented flags + input flag set/clear buttons
#include "FindReplaceDialog.h"
#include "FramelessShell.h"
#include "MDialog.h"
#ifdef LADDER_ENABLE_AI
#include "MVAIChatEmbed.h"
#include "ai/EditorPlcToolEngine.h"
#endif
#include "LibraryManagerDialog.h"
#include "MemoryDialog.h"
#include "MemoryPanel.h"
#include "PrepareValueDialog.h"
#include "LocalHsioPanel.h"
#include "ladderapp/common/LocalHsioSim.hpp"
#include "MotionConfigDialog.h"
#include "NetTopologyDialog.h"
#include "RetainVarsDialog.h"
#include "SymbolConfigDialog.h"
#include "AlarmConfigDialog.h"
#include "AlarmTextListDialog.h"   // 共享文本列表对象（工程树节点直接打开）
#include "RecipeDialog.h"
#include "VisualizationDialog.h"
#include "CrossRef.h"
#include "StaticAnalysis.h"
#include "PlcTestManager.h"
#include "HelpManualDialog.h"
#include "GitControlDialog.h"
#include "DebugFlowPanel.h"
#include "ladderapp/common/ProjectCrypto.hpp"
#include "EditorSettings.h"
#include "AppLanguage.h"   // UI language (Options > General: preference persisted, restart-to-apply hint)
#include "NetworkConfigDialog.h"
#include "OptionsDialog.h"
#include "DiffView.h"      // 工具→比较 POU…（嵌入 diff 视图）
#include "ladderapp/common/ExprEval.hpp"      // 监视表表达式求值（纯函数，判据在 expr_eval_test）
#include "LdDiff.h"        // LD 梯级级 diff 适配（ladder JSON → 规范化 key）
#include "SfcDiff.h"       // SFC 元素级 diff 适配（chart JSON → 步/转换/动作 key）
#include "CfcDiff.h"       // CFC 元件级 diff 适配（图 → 元件/连线 key + 归并）
#include "ProjectDiff.h"   // 项目级比较（按 POU 名对齐 + 逐 POU 内容 diff）
#include "Theme.h"
#include "FbdEditor.h"
#include "CfcEditor.h"   // CFC 画布（P3）：图元制与 FbdEditor 同形态，模型是 CfcGraph
#include "ladderapp/iec/CfcCompiler.hpp"   // F7 编译 CFC POU 走的那条语言分支
#include "IlEditor.h"
#include "IlHighlighter.h"
#include "MessagePanel.h"
#include "DiagI18n.h"
#include "PouDialogs.h"
#include "ProjectExplorer.h"
#include "DeviceRepositoryDialog.h"
#include "DeviceScanDialog.h"
#include "SfcEditor.h"
#include "drawwindow.h"      // DrawWidget（视图缩放）
#include "TasksDialog.h"
#include "StDebugger.h"
#include "StEditor.h"
#include "StHighlighter.h"
#include "StPouEditor.h"
#include "ToolboxWidget.h"
#include "PouDeclPane.h"
#include "RuntimeExe.h"       // LocateLadderRuntimeExe / FreeLoopbackPort / RuntimeLauncher
#include "StandardLibrary.h"
#include "VarScope.h"
#include "VarScope.h"
#include "AddVarDialog.h"
#include <QSplitter>
#include "ladderapp/common/StDecl.hpp"
#include "circuit.h"
#include "RadixMenu.hpp"
#include "simulate.h"  // Simulate（监控快照直写运行值芯片）
#include "export.h"
#include "ldmicro.h"          // PlcProgram / IO_TYPE_*（ladder 库公共头）
#include "maincontrols.h"
#include "ladderapp/common/IrModel.hpp"
#include "ladderapp/common/IecLib.hpp"
#include "ladderapp/common/IecExtLib.hpp"
#include "ladderapp/common/StInclude.hpp"
#include "ladderapp/common/StLink.hpp"
#include "ladderapp/iec/FbdCompiler.hpp"
#include "ladderapp/iec/FbdModel.hpp"
#include "ladderapp/iec/IlEngine.hpp"
#include "ladderapp/iec/PlcOpenXml.hpp"
#include "ladderapp/iec/SfcCompiler.hpp"
#include "ladderapp/iec/SfcModel.hpp"
#include "ladderapp/st/StEngine.hpp"
#include "PrintPaginate.h"   // print/export pagination (Shrink continuation / Poster tiling / avoidCut / cut marks)
#include "StTokens.h"    // StKeywords(): the keyword class of the structured candidate table (same list as ST completion)

bool ExpandLdExecSnippets(const nlohmann::json& irJson,
                          std::vector<ladderapp::IrOp>& ops,
                          std::vector<std::string>& owners,
                          const std::vector<std::pair<std::string, std::string>>& extDecls,
                          const std::vector<ladderapp::VarDecl>& pouVars,
                          const ladderapp::StTypeTable* types,
                          const ladderapp::StPouCatalog* catalog,
                          const std::vector<std::string>* tasks,
                          std::vector<std::string>* errs);


namespace {

using nlohmann::json;

QJsonObject JsonToQJsonObject(const json& j)
{
    return QJsonDocument::fromJson(
               QString::fromStdString(j.dump()).toUtf8()).object();
}

// 沿父链找可编辑文本控件（QPlainTextEdit / QLineEdit），编辑器页签里的
// 实现区、声明区、ST/IL 正文都由它们承载
QWidget* TextTargetAt(QWidget* w)
{
    for (QWidget* p = w; p != nullptr; p = p->parentWidget()) {
        if (qobject_cast<QPlainTextEdit*>(p) != nullptr ||
            qobject_cast<QLineEdit*>(p) != nullptr)
            return p;
    }
    return nullptr;
}

// 把 EtherCAT 派生变量/IO 位登记进梯形图 IO 列表（语义同 IOList::AppendIo；
// 被重建清掉的部分由 pollLadder 定期补齐，见 v2 版注释）。
bool AppendIoEntry(PlcProgram* plc, const std::string& name, int type)
{
    if (name.empty())
        return false;
    for (int i = 0; i < plc->io.count; i++) {
        if (strcmp(plc->io.assignment[i].name, name.c_str()) == 0) {
            if (type != IO_TYPE_GENERAL &&
                plc->io.assignment[i].type == IO_TYPE_GENERAL) {
                plc->io.assignment[i].type = type;
                return true;
            }
            return false;
        }
    }
    if (plc->io.count >= MAX_IO)
        return false;
    auto& e = plc->io.assignment[plc->io.count];
    e.type = type;
    e.pin = NO_PIN_ASSIGNED;
    strncpy(e.name, name.c_str(), MAX_NAME_LEN - 1);
    e.name[MAX_NAME_LEN - 1] = '\0';
    plc->io.count++;
    return true;
}

QString IdentPattern() { return QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"); }

// 类型段的 {#include} 展开（与装载期同一套 StIncludeMap）：类型段同样支持包含，
// 少了这一步就成"运行期能装载、编辑器报类型错"两边结论相反。
std::string ExpandTypesSource(const std::string& text, const std::string& projDir,
                              QString* incErr)
{
    ladderapp::StIncludeMap inc(QObject::tr("类型").toStdString());
    if (!inc.Expand(text, projDir, projDir)) {
        if (incErr != nullptr) {
            *incErr = QString();
            for (const auto& d : inc.diags())
                *incErr += QString::fromStdString(d.where + ": " + d.message) +
                           QStringLiteral("\n");
        }
        return {};
    }
    return inc.text();
}

// 装载工程类型表：先内置运动控制类型（AXIS_REF/AXIS_GROUP_REF），后工程自带
// TYPE —— 与 runtime LoadAndCompile 同一份顺序，工程重名定义会被 ParseTypes
// 以"重复类型"拒绝。includeErr 非空表示 {#include} 展开失败；typeErrs 收集
// TYPE 语法错（可空）。内置源解析失败只可能是发版事故，直接返回 false。
bool LoadProjectTypeTable(const ladderapp::ProjectDoc& doc,
                          const std::string& projDir,
                          ladderapp::StTypeTable& types,
                          QString* includeErr = nullptr,
                          std::vector<ladderapp::StError>* typeErrs = nullptr)
{
    // 内置运动控制类型与工程 TYPE 必须拼进同一段源码只解析一次：ParseTypes 每次
    // 调用都会清空 out，分两次会把内置类型冲掉，也无法拒绝工程对内置类型的重名定义。
    const std::string builtin = ladderapp::IecBuiltinTypeSource();
    if (doc.stTypes.empty())
        return ladderapp::StEngine::ParseTypes(builtin, types, typeErrs);
    QString incErr;
    const std::string typeSrc = ExpandTypesSource(doc.stTypes, projDir, &incErr);
    if (!incErr.isEmpty()) {
        if (includeErr != nullptr) *includeErr = incErr;
        return false;
    }
    const int builtinLines =
        static_cast<int>(std::count(builtin.begin(), builtin.end(), '\n') + 1);
    std::vector<ladderapp::StError> local;
    std::vector<ladderapp::StError>* errs = typeErrs != nullptr ? typeErrs : &local;
    const bool ok =
        ladderapp::StEngine::ParseTypes(builtin + "\n" + typeSrc, types, errs);
    // 工程侧错误行号换算回工程 DUT 文本（内置源不可能报错，落在前缀里的行保留原样）
    if (!ok && typeErrs != nullptr)
        for (auto& e : *typeErrs)
            if (e.line > builtinLines) e.line -= builtinLines;
    return ok;
}

// 变量声明的段别归一：编辑器声明表写 "INPUT"/"VAR_INPUT" 两种形态都收，输出统一为
// INPUT / OUTPUT / IN_OUT / VAR / TEMP / EXTERNAL / GLOBAL。
std::string VarClsOf(const std::string& cls)
{
    std::string s;
    s.reserve(cls.size());
    for (char c : cls) s += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    const std::string kVar = "VAR";
    if (s.rfind(kVar, 0) == 0 && s.size() > kVar.size() && s[kVar.size()] == '_')
        s = s.substr(kVar.size() + 1);
    return s;
}

// 内联进段之前整理被调 FB/FUNCTION 体（与 runtime/RuntimeEngine.cpp 的同名函数
// 同一语义，装载期还会再过一遍、幂等）：
//  1) 体尾的 END_OF_PROGRAM(255) 剥掉：它是"段结束"标记，留在被内联的体里会把
//     调用方剩下的部分整段截断（解释器 case 255 直接 `pc = n; return`）。
//     LD/IL/FBD/SFC 的编译器都以它收尾，只有 ST 的 FB/FUNCTION 体不带。
//  2) 体**内部**的 255（IL 的 RET/RETC/RETCN 就编成它）改写成 OP_JMP、目标=体长，
//     "提前返回"语义在内联后由 StLink 平移到本体的输出拷出位置，不能一刀全剥。
void PreparePouBodyForInline(std::vector<ladderapp::IrOp>* ops)
{
    if (ops == nullptr) return;
    while (!ops->empty() && ops->back().op == ladderapp::ir::OP_END_OF_PROGRAM)
        ops->pop_back();
    for (auto& o : *ops) {
        if (o.op != ladderapp::ir::OP_END_OF_PROGRAM) continue;
        o.op = ladderapp::ir::OP_JMP;
        o.name1.clear();
        o.name2.clear();
        o.name3.clear();
        o.literal = ladderapp::IrValue(static_cast<long long>(ops->size()));
    }
}

// LD 成员（动作 / 方法 / 属性访问器）的 IR 槽名改写：LD 是保存期按裸名编译的，
// 成员体进入合成 FUNCTION 后，宿主变量槽必须带 __self 前缀，StLink 才能在调用点
// 折成 <实例>_x（FB）或 x（PROGRAM）。在这里把 IR 里所有命中宿主变量名的操作数
// 收口改写 —— 元件类型很多（触点/线圈/定时器/ST_CALL…），在 IR 层只有 name1-3 三处。
static std::string LowerCopy(const std::string& s) {
    std::string r;
    r.reserve(s.size());
    for (char ch : s)
        r += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return r;
}

void RewriteLdMemberIr(ladderapp::IrProgram* ir,
                       const std::set<std::string>& ownerVars)
{
    if (ir == nullptr || ownerVars.empty()) return;
    const auto isOwner = [&](const std::string& n) {
        if (n.empty() || n[0] == '$' || n[0] == '%') return false;
        std::string low;
        for (char ch : n)
            low += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return ownerVars.count(low) > 0;
    };
    const auto ownerOf = [&](const std::string& n) {
        return std::string("__self_") + n;
    };
    for (auto& op : ir->ops) {
        if (isOwner(op.name1)) op.name1 = ownerOf(op.name1);
        if (isOwner(op.name2)) op.name2 = ownerOf(op.name2);
        // name3 = "形参=实参(,形参=实参)*"：只改等号后的实参 token
        if (!op.name3.empty()) {
            std::string out3;
            size_t pos = 0;
            bool first = true;
            while (pos < op.name3.size()) {
                const size_t comma = op.name3.find(',', pos);
                std::string pair = op.name3.substr(
                    pos, comma == std::string::npos ? std::string::npos : comma - pos);
                const size_t eq = pair.find('=');
                if (eq != std::string::npos) {
                    std::string actual = pair.substr(eq + 1);
                    if (isOwner(actual))
                        pair = pair.substr(0, eq + 1) + ownerOf(actual);
                }
                if (!first) out3 += ",";
                out3 += pair;
                first = false;
                if (comma == std::string::npos) break;
                pos = comma + 1;
            }
            op.name3 = std::move(out3);
        }
    }
    for (auto& s : ir->symbols)
        if (isOwner(s.name)) s.name = ownerOf(s.name);
}

// 工程文件所在目录：{#include} 的解析基准（未保存的工程没有目录，退回当前工作目录）。
std::string ProjDirOf(const QString& filePath)
{
    if (filePath.isEmpty()) return std::string();
    return QFileInfo(filePath).absolutePath().toStdString();
}

// 数据类型（TYPE）页签名（非标识符，不会与 POU 名冲突）
const QString kTypesTabName = QObject::tr("数据类型");
const QString kConfigTabName = QObject::tr("配置");
// 资源使用表页签名
const QString kResTabName = QObject::tr("资源使用表");
// 工程配置页签名（非标识符，不会与 POU 名冲突）
const QString kGlobalsTabName = QObject::tr("全局变量");
const QString kTasksTabName = QObject::tr("任务配置");
const QString kEtherCatTabName = QStringLiteral("EtherCAT");
const QString kMotionTabName = QObject::tr("运动组态");
const QString kNetTopoTabName = QObject::tr("网络组态");
const QString kRetainTabName = QObject::tr("掉电保持变量");
const QString kSymbolsTabName = QObject::tr("符号配置");
const QString kAlarmsTabName = QObject::tr("报警配置");
const QString kRecipesTabName = QObject::tr("配方");
const QString kVisuTabName = QObject::tr("可视化");
const QString kHsioTabName = QObject::tr("本地高速IO");

// ---- POU 编译（与 runtime::LoadAndCompile 同构，供检查/调试共用） ----
// Element -> ops compile-time spans: same shape as FbdNodeSpan / SfcElementSpan
// (key = canvas element id, [firstOp, lastOp) in emission order). The host only splats it into a per-op ownership table for the debug session.
struct PouElementSpan {
    std::string key;
    int firstOp = 0;
    int lastOp = 0;   // exclusive
};

struct PouBuild {
    bool ok = false;
    std::vector<ladderapp::IrOp> ops;
    std::vector<int> opLines;                       // 1 基相对行（-1=无），仅 ST/IL
    std::vector<std::pair<int, QString>> errors;    // (行号 0=无定位, 消息)
    // 与 errors 同序的画布元素 id：SFC 诊断用（SFC 没有行号，行号恒 0，
    // 双击跳转靠它选中具体的步/转换）。其它语言留空。
    // 单开一条通道而不改 errors 的 pair 类型：那会波及十来处结构化绑定，
    // 为一种语言的定位把所有语言的错误循环改一遍不划算
    std::vector<QString> errorElements;
    // 警告（与 errors 分开）：死图/不可达步这类"图上值得改但能跑"的提示，
    // 混进 errors 会让能跑的工程被判成编译失败
    std::vector<std::pair<int, QString>> warnings;
    // ST FB/FUNCTION 接口（链接/实例前缀变量推导 + POU 互调的签名表）
    std::vector<std::string> declaredVars, inputs, outputs, inOuts;
    // 带类型的接口（与上面三组名字同序）：POU 互调的实参校验要靠它
    std::vector<ladderapp::StParamInfo> inputDecls, outputDecls, inOutDecls;
    std::vector<ladderapp::StParamInfo> varDecls;   // FUNCTION 形参域（不含 TEMP 等）
    // 聚合 VAR_INPUT（结构体/数组）的逐槽拷贝计划：LinkedOf 搬进 StLinkedPou
    std::vector<ladderapp::StAggInputPlan> inputAggPlans;
    // 聚合 VAR_OUTPUT 的逐槽拷回计划（IEC 61131-3 允许聚合输出）
    std::vector<ladderapp::StAggInputPlan> outputAggPlans;
    std::string retVar;
    std::string retType;
    std::vector<std::string> sharedVars;   // VAR_GLOBAL/EXTERNAL：StLink 铺体豁免前缀
    // 定位变量（x AT %MW0）的名字→地址：仿真/调试建会话时交解释器引到 I/O 映像
    std::vector<std::pair<std::string, std::string>> addrOf;
    ladderapp::StPouKind kind = ladderapp::StPouKind::Program;
    // 只有声明没有实现（源码在 {disable code generation} 段内）：签名可用、不可调用
    bool declarationOnly = false;
    // OOP：实例自我前缀（"__self"，FB 与其方法都非空）；方法按显示名进链接目录时用
    std::string selfVar;
    // OOP：基类名 / ABSTRACT / FINAL / 全部状态成员（含继承链）/ 本类方法表
    std::string extendsName;
    bool isAbstract = false;
    bool isFinal = false;
    std::vector<ladderapp::StFbMember> fbMembers;
    std::vector<ladderapp::StMethodInfo> methodDecls;
    // OOP：本 FB 声明的方法的独立编译产物（方法 = 展平名 <类型>_<方法> 的 FUNCTION，
    // 装载期与主 POU 一样要进链接目录，否则编辑器的 ST_CALL 校验会把 inst.M() 报成
    // "引用了不存在或未编译的 POU"）
    std::vector<ladderapp::StMethodResult> methods;
    // LD：完整编译产物（符号表供外部变量集推导）
    ladderapp::IrProgram ldIr;
    // CFC：图物化出来的 ST 文本（"查看生成的 ST"对话框的唯一数据源）。
    // 只有 CFC 这条文本路线会填；ST/IL 的源码本身就是文本，图形语言的产物在 ops 里。
    std::string generatedSt;
    // FBD/SFC: element -> ops compile-time spans (the map behind canvas breakpoints / pause echo).
    // **Compile-time** indices: a load-time ExpandStCalls rewrites the op arrays and voids them all,
    // so they are splatted into the per-op ownership table once inside buildDebugImage and never exported.
    std::vector<PouElementSpan> elementSpans;
};

// 编译产物 -> 调用侧签名 / 链接目录项。三处宿主（checkSyntax / startDebug /
// refreshStSupport）都必须用同一份推导，否则会出现"编辑器说能编、装载期报不可调用"。
ladderapp::StPouSignature SignatureOf(const PouBuild& b,
                                      const std::string& fallbackName)
{
    ladderapp::StPouSignature s;
    s.name = fallbackName;
    s.kind = b.kind;
    s.inputs = b.inputDecls;
    s.outputs = b.outputDecls;
    s.inOuts = b.inOutDecls;
    s.varDecls = b.varDecls;
    s.retVar = b.retVar;
    s.retType = b.retType;
    // OOP 元数据：派生类编译时靠基类的 members 重建声明段，调用点靠 methods 做
    // 继承链解算（编辑器与原运行时的这一份推导必须一致，见函数头注释）。
    s.selfVar = b.selfVar;
    s.extendsName = b.extendsName;
    s.isAbstract = b.isAbstract;
    s.isFinal = b.isFinal;
    s.members = b.fbMembers;
    s.methods = b.methodDecls;
    return s;
}

// 非 ST 的 FB/FUNCTION（IL/FBD/SFC/LD）没有 ST 那样"编译结果里自带接口"的来源，
// 接口只能从变量表的 cls 列派生 —— 与 runtime::LoadAndCompile 的 SignatureOfPouDoc
// 同一判据，否则会出现"编辑器说能编、装载期说不可调用"。
void FillInterfaceFromVars(PouBuild& b, const ladderapp::PouDoc& pou)
{
    const bool isFunc = pou.kind == ladderapp::PouKind::Function;
    b.kind = isFunc ? ladderapp::StPouKind::Function : ladderapp::StPouKind::FunctionBlock;
    // 返回值变量 = 与 POU 同名的那个变量（IEC 惯例）。它只当返回值用，不再进
    // outputs/varDecls —— 否则位置实参的元数会多算一个（ST 侧调 Dbl(21) 报
    // "缺少实参 Dbl"）。与 runtime::LoadAndCompile 的 SignatureOfPouDoc 同一判据。
    std::string retName;
    if (isFunc) {
        std::string low;
        for (char c : pou.name) low += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (const auto& v : pou.vars) {
            std::string vl;
            for (char c : v.name) vl += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            if (vl == low) { retName = v.name; b.retVar = v.name; b.retType = v.type; break; }
        }
    }
    for (const auto& v : pou.vars) {
        b.declaredVars.push_back(v.name);
        // 合成层为非 ST 成员注入的隐式返回槽：不占接口形参
        if (v.cls.empty()) continue;
        if (!retName.empty() && v.name == retName) continue;
        ladderapp::StParamInfo p;
        p.name = v.name;
        p.type = v.type;
        const std::string cls = VarClsOf(v.cls);
        if (cls == "INPUT") {
            b.inputs.push_back(v.name);
            b.inputDecls.push_back(p);
            if (isFunc) b.varDecls.push_back(p);
        } else if (cls == "OUTPUT") {
            b.outputs.push_back(v.name);
            b.outputDecls.push_back(p);
            if (isFunc) b.varDecls.push_back(p);
        } else if (cls == "IN_OUT") {
            b.inOuts.push_back(v.name);
            b.inOutDecls.push_back(p);
            if (isFunc) b.varDecls.push_back(p);
        } else if (cls == "GLOBAL" || cls == "EXTERNAL") {
            b.sharedVars.push_back(v.name);   // StLink 铺体豁免前缀（否则全局被拷成每调用一份）
        }
    }
}

ladderapp::StLinkedPou LinkedOf(const PouBuild& b)
{
    ladderapp::StLinkedPou lp;
    lp.ops = b.ops;
    lp.opLines = b.opLines;
    lp.declaredVars = b.declaredVars;
    for (const auto& p : b.varDecls) lp.formals.push_back(p.name);
    lp.inputs = b.inputs;
    lp.outputs = b.outputs;
    lp.inOuts = b.inOuts;
    // 聚合形参元数据：StLink 按引用改址 / 逐槽拷入（与 runtime 同构）
    for (const auto& p : b.inOutDecls)
        if (p.agg != 0) lp.inOutAgg.push_back(p.name);
    for (const auto& pl : b.inputAggPlans) {
        ladderapp::StLinkedAggPlan cp;
        cp.formal = pl.formal;
        for (const auto& s : pl.leaves)
            cp.leaves.push_back({s.suffix, s.kind, s.cap});
        lp.inputAgg.push_back(std::move(cp));
    }
    for (const auto& pl : b.outputAggPlans) {
        ladderapp::StLinkedAggPlan cp;
        cp.formal = pl.formal;
        for (const auto& s : pl.leaves)
            cp.leaves.push_back({s.suffix, s.kind, s.cap});
        lp.outputAgg.push_back(std::move(cp));
    }
    lp.retVar = b.retVar;
    lp.isFunction = b.kind == ladderapp::StPouKind::Function;
    lp.sharedVars = b.sharedVars;
    lp.declarationOnly = b.declarationOnly;
    lp.selfVar = b.selfVar;   // OOP：装载期按它把 __self_<成员> 折回 <实例>_<成员>
    return lp;
}

// ST 编译结果 -> PouBuild（批量编译与单 POU 编译共用同一份搬运）
PouBuild BuildFromSt(const ladderapp::StCompileResult& r)
{
    PouBuild b;
    b.ops = r.ops;
    b.opLines = r.opLines;
    b.declaredVars = r.declaredVars;
    b.inputs = r.inputs;
    b.outputs = r.outputs;
    b.inOuts = r.inOuts;
    b.inputDecls = r.inputDecls;
    b.outputDecls = r.outputDecls;
    b.inOutDecls = r.inOutDecls;
    b.varDecls = r.varDecls;
    b.inputAggPlans = r.inputAggPlans;
    b.outputAggPlans = r.outputAggPlans;
    b.retVar = r.retVar;
    b.retType = r.retType;
    b.sharedVars = r.sharedVars;
    b.addrOf = r.addrOf;
    b.kind = r.kind;
    b.declarationOnly = r.declarationOnly;
    b.selfVar = r.selfVar;
    b.extendsName = r.extendsName;
    b.isAbstract = r.isAbstract;
    b.isFinal = r.isFinal;
    b.fbMembers = r.fbMembers;
    b.methodDecls = r.methodDecls;
    b.methods = r.methods;   // OOP：方法与主 POU 都要进链接目录（见 CompileFbBatch）
    b.ok = true;
    return b;
}

// 方法编译产物 -> 链接目录项。方法与 FUNCTION 完全同构，只是多一个实例自我前缀
// （selfVar），装载期由 StLink 按它把 __self_<成员> 折回 <实例>_<成员>。
ladderapp::StLinkedPou LinkedOfMethod(const ladderapp::StMethodResult& m)
{
    ladderapp::StLinkedPou lp;
    lp.ops = m.ops;
    lp.opLines = m.opLines;
    lp.declaredVars = m.declaredVars;
    for (const auto& p : m.sig.varDecls) lp.formals.push_back(p.name);
    for (const auto& p : m.sig.inputs) lp.inputs.push_back(p.name);
    for (const auto& p : m.sig.outputs) lp.outputs.push_back(p.name);
    for (const auto& p : m.sig.inOuts) lp.inOuts.push_back(p.name);
    lp.retVar = m.sig.retVar;
    lp.isFunction = true;
    lp.sharedVars = m.sharedVars;
    lp.declarationOnly = m.declarationOnly;
    lp.selfVar = m.selfVar;
    return lp;
}

// IR 级库导出的编译回调（定义在本文件末尾、openLibraryManager 之后；这里提前声明，
// 供 openLibraryManager 注入给库管理器"创建库"的 IR 级选项）。
// 注意放在匿名命名空间**之外**：定义在 3097 一带是全局函数，两处必须同域，
// 否则匿名命名空间里的声明与全局定义对不上，链接期报"无法解析的外部符号"。
bool CompilePouIrBodiesFor(const ladderapp::ProjectDoc& doc, const std::string& projDir,
                           int cycleUs, const std::vector<std::string>& names,
                           std::map<std::string, IrPouExport>& out,
                           std::vector<std::string>& errs);



// 一条诊断 -> 消息面板条目（行号 + 消息）。错误落在被包含文件里时行号对主文本没有
// 意义，改成把"文件:行:列"写进消息、行号置 0（不假装能跳转）。
std::pair<int, QString> StDiagEntry(const ladderapp::StIncludeMap& inc, int line, int col,
                                    const QString& msg)
{
    if (inc.IsMainLine(line))
        return {line, QObject::tr("%1:%2: %3").arg(line).arg(col).arg(msg)};
    return {0, QObject::tr("[%1] %2")
                   .arg(QString::fromStdString(inc.Locate(line, col)), msg)};
}

// 一批 FB/FUNCTION 的编译产物 + 接口目录（checkSyntax / startDebug / refreshStSupport
// 三条路径共用同一份推导，避免"编辑器说能编、装载期报不可调用"）。
struct FbBatch {
    bool ok = true;
    std::map<std::string, PouBuild> builds;   // POU 名 -> 编译产物（含标准库，同名后者覆盖）
    ladderapp::StPouCatalog catalog;
    std::map<std::string, ladderapp::StLinkedPou> linked;
    std::vector<std::tuple<QString, int, QString>> errors;  // (POU 名, 行(0=无定位), 消息)
    // 与 errors 同序的画布元素 id（SFC 诊断用：步 id/步名、转换 id，行号恒 0）。
    // 其它语言为空；索引错位时按"无定位"处理
    std::vector<QString> errorElements;
    // 警告（与 errors 分开：能跑的工程不能被判成编译失败）。目前只有 SFC 有
    std::vector<std::tuple<QString, int, QString>> warnings;
};

// BuildPou 定义在下面（它自己也会用到 FbBatch 之外的东西），这里先声明：非 ST 的
// FB/FUNCTION 由 CompileFbBatch 分派给它编译。
PouBuild BuildPou(const ladderapp::PouDoc& pou,
                  const std::vector<std::pair<std::string, std::string>>& extDecls,
                  int cycleUs,
                  const ladderapp::StTypeTable* types = nullptr,
                  const ladderapp::StPouCatalog* catalog = nullptr,
                  const std::string& projDir = std::string(),
                  const std::vector<std::string>* tasks = nullptr,
                  const std::vector<ladderapp::VarDecl>* memberOwnerVars = nullptr,
                  const ladderapp::SfcOwnerMembers* sfcOwner = nullptr);

// 把单条 ST FB/FUNCTION/INTERFACE 编译结果吸收到 FbBatch。
// 内置三库进程级缓存与工程 FB 编译共用这一个函数，避免快慢路径字段漂移。
void IngestEditorStFbResult(const std::string& pouName,
                            const ladderapp::StCompileResult& r,
                            FbBatch& batch)
{
    if (!r.ok) return;
    // INTERFACE 只提供契约（方法签名已随 catalog 登记，IMPLEMENTS 的核对靠它）。
    // 它没有体、不能被调用，所以不进 linked/builds —— 留一个空体条目会让它在
    // ST_CALL 候选表里被当成可调用 POU（LD/FBD 画布就能选到它）。
    if (r.kind == ladderapp::StPouKind::Interface) return;
    // 能编过但不该静默放过的提醒（目前只有 OOP 的"方法局部名遮住同名成员"）：
    // 与 SFC 的死图/不可达步同一条通道（面板里的 Warning，不计入错误数）。
    for (const auto& w : r.warnings)
        batch.warnings.emplace_back(QString::fromStdString(pouName), w.line,
                                    QString::fromStdString(w.message));
    PouBuild b = BuildFromSt(r);
    // OOP：方法也进链接目录（展平名 <类型>_<方法>）—— 少了这一步，程序里
    // `inst.M()` 会在编辑器的 ST_CALL 校验里被报成"引用了不存在或未编译的 POU"，
    // 而装载期其实是好的（两处结论必须一致，见文件头的宿主接线注释）。
    for (const auto& m : b.methods) {
        if (!m.ok) continue;
        batch.linked[m.sig.name] = LinkedOfMethod(m);
    }
    batch.linked[pouName] = LinkedOf(b);
    batch.builds[pouName] = std::move(b);
}

// 编辑器侧内置 IEC 三库（IecStandardLibrary / McMotionLibrary / IecExtensionLibrary）
// 的进程级只读编译缓存：refreshStSupport（300ms 防抖）、checkSyntax、buildDebugImage、
// showCfcGeneratedSt、recompileLdIr、IR 导出 6 条路径都经由 CompileFbBatch，缓存后
// 避免每次输入/检查/调试都在 UI 线程重编约 255 个内置 ST POU。
struct EditorBuiltinLibCache {
    bool ok = false;
    FbBatch batch;
    std::set<std::string> lowerNames;  // 三库全部 POU 及签名的小写名集合
};

const EditorBuiltinLibCache& GetEditorBuiltinLibCache()
{
    static const EditorBuiltinLibCache kCache = [] {
        EditorBuiltinLibCache c;
        std::vector<const ladderapp::PouDoc*> libPous;
        for (const auto& p : ladderapp::IecStandardLibrary()) libPous.push_back(&p);
        for (const auto& p : ladderapp::McMotionLibrary()) libPous.push_back(&p);
        for (const auto& p : ladderapp::IecExtensionLibrary()) libPous.push_back(&p);
        for (const auto* pp : libPous)
            c.lowerNames.insert(LowerCopy(pp->name));

        ladderapp::StTypeTable builtinTypes;
        std::vector<ladderapp::StError> terrs;
        if (!ladderapp::StEngine::ParseTypes(ladderapp::IecBuiltinTypeSource(),
                                             builtinTypes, &terrs))
            return c;

        std::vector<ladderapp::StPouSource> libSrcs;
        std::vector<const ladderapp::PouDoc*> stLibPous;
        libSrcs.reserve(libPous.size());
        stLibPous.reserve(libPous.size());
        for (const auto* pp : libPous) {
            if (pp->language != ladderapp::PouLanguage::St) return c;
            libSrcs.push_back(ladderapp::StPouSource{pp->name, pp->text, {}});
            stLibPous.push_back(pp);
        }

        std::vector<ladderapp::StCompileResult> libResults;
        std::vector<ladderapp::StError> libErrs;
        if (!ladderapp::StEngine::CompileInDependencyOrder(libSrcs, &builtinTypes,
                                                           &libResults, &c.batch.catalog,
                                                           &libErrs))
            return c;

        for (size_t i = 0; i < stLibPous.size() && i < libResults.size(); ++i)
            IngestEditorStFbResult(stLibPous[i]->name, libResults[i], c.batch);
        for (const auto& sig : c.batch.catalog)
            c.lowerNames.insert(LowerCopy(sig.name));
        c.ok = true;
        return c;
    }();
    return kCache;
}

// 批量编译可调用 POU（FUNCTION_BLOCK / FUNCTION）：{#include} 先展开，再按依赖顺序
// 编译（前向引用 —— 源码里被调方写在后面对编译器不再是错误）。标准库与前缀同
// runtime::LoadAndCompile：工程同名定义覆盖库版本。
FbBatch CompileFbBatch(const std::vector<const ladderapp::PouDoc*>& projectPous,
                       const std::string& projDir, const ladderapp::StTypeTable* types,
                       int cycleUs = 1000,
                       const std::vector<std::pair<std::string, std::string>>* extDecls = nullptr,
                       const ladderapp::ProjectDoc* projDoc = nullptr)
{
    FbBatch batch;
    const EditorBuiltinLibCache& libCache = GetEditorBuiltinLibCache();

    // POU 子对象的接口桩：成员体还没编译，先把签名登记进目录 —— 宿主 POU 自己的
    // 体与其它 POU 对成员（动作/方法/属性/转移）的调用才能在编译期解析；
    // 真实签名编译完后按名覆盖（upsertSig，见下面的成员编译段）。
    ladderapp::MemberSynthesis earlySyn;
    if (projDoc != nullptr)
        earlySyn = ladderapp::SynthesizeMemberPous(*projDoc);

    std::set<std::string> overriddenLower;
    for (const auto* p : projectPous)
        overriddenLower.insert(LowerCopy(p->name));
    for (const auto& sp : earlySyn.items)
        overriddenLower.insert(LowerCopy(sp.pou.name));

    bool hasLibOverride = false;
    for (const auto& nm : overriddenLower) {
        if (libCache.lowerNames.count(nm)) {
            hasLibOverride = true;
            break;
        }
    }

    // 内置运动库依赖 AXIS_REF / AXIS_GROUP_REF；若上游类型表解析失败导致缺失内置类型，
    // 或工程自定义 TYPE 与内置库 POU 名/基本类型重名，则退出快路径按实际 types 重编。
    const bool hasBuiltinTypes =
        types != nullptr &&
        types->structs.count("AXIS_REF") > 0 &&
        types->structs.count("AXIS_GROUP_REF") > 0;
    bool typeConflictsLib = false;
    if (types != nullptr) {
        auto checkTypeConflict = [&](const std::string& typeName) {
            if (typeConflictsLib) return;
            if (libCache.lowerNames.count(LowerCopy(typeName)) ||
                ladderapp::StIsBasicType(typeName))
                typeConflictsLib = true;
        };
        for (const auto& kv : types->structs) checkTypeConflict(kv.first);
        for (const auto& kv : types->unions)  checkTypeConflict(kv.first);
        for (const auto& kv : types->enums)   checkTypeConflict(kv.first);
        for (const auto& kv : types->aliases) checkTypeConflict(kv.first);
    }

    const bool useBuiltinCache =
        libCache.ok && hasBuiltinTypes && !hasLibOverride && !typeConflictsLib;

    std::vector<const ladderapp::PouDoc*> all;
    std::vector<const ladderapp::PouDoc*> nonSt;   // 非 ST 的 FB/FUNCTION：分派编译
    if (useBuiltinCache) {
        batch.catalog = libCache.batch.catalog;
        batch.builds = libCache.batch.builds;
        batch.linked = libCache.batch.linked;
        batch.warnings = libCache.batch.warnings;
    } else {
        auto addBuiltinIfNotOverridden = [&](const std::vector<ladderapp::PouDoc>& lib) {
            for (const auto& libPou : lib) {
                if (overriddenLower.count(LowerCopy(libPou.name))) continue;
                all.push_back(&libPou);
            }
        };
        addBuiltinIfNotOverridden(ladderapp::IecStandardLibrary());
        addBuiltinIfNotOverridden(ladderapp::McMotionLibrary());
        addBuiltinIfNotOverridden(ladderapp::IecExtensionLibrary());
    }
    for (const auto* p : projectPous) {
        // 非 ST 的 FB/FUNCTION 也支持（IL/FBD/SFC/LD）：它们没有 {#include}（那是 ST
        // 的预处理指示），体在下面的分派编译里用各自语言的编译器产出。接口从变量表
        // 派生，与 runtime::LoadAndCompile 的 SignatureOfPouDoc 同一判据。
        if (p->language != ladderapp::PouLanguage::St) {
            nonSt.push_back(p);
            continue;
        }
        all.push_back(p);
    }
    // 非 ST 的签名先进目录（接口只读变量表，不必先编译），ST 侧才能调它们。
    for (const auto* p : nonSt) {
        PouBuild b;
        FillInterfaceFromVars(b, *p);
        batch.catalog.push_back(SignatureOf(b, p->name));
    }

    for (const auto& sp : earlySyn.items)
        batch.catalog.push_back(
            ladderapp::StEngine::MemberStubSignature(sp));

    // 宿主 -> SFC 解析表（非 ST 的 SFC POU 编译时用）：动作/转移成员名 → 展平条目
    std::map<std::string, ladderapp::SfcOwnerMembers> sfcOwners;
    for (const auto& sp : earlySyn.items) {
        if (sp.memberKind != ladderapp::PouMemberKind::Action &&
            sp.memberKind != ladderapp::PouMemberKind::Transition)
            continue;
        auto& o = sfcOwners[LowerCopy(sp.owner)];
        o.owner = sp.owner;
        if (sp.memberKind == ladderapp::PouMemberKind::Action)
            o.actions.push_back({sp.member, sp.pou.name});
        else
            o.transitions.push_back({sp.member, sp.pou.name});
    }

    std::vector<ladderapp::StPouSource> srcs;
    std::vector<ladderapp::StIncludeMap> incs;  // 与 srcs 平行（同一下标 = 同一个 POU）
    std::vector<const ladderapp::PouDoc*> srcDocs;
    for (const auto* p : all) {
        ladderapp::StIncludeMap inc(p->name);
        if (!inc.Expand(p->text, projDir, projDir)) {
            batch.ok = false;
            for (const auto& d : inc.diags()) {
                batch.errors.emplace_back(QString::fromStdString(p->name), 0,
                                          QString::fromStdString(d.message));
                batch.errorElements.push_back(QString());   // 展开错误无画布元素
            }
            continue;
        }
        srcs.push_back(ladderapp::StPouSource{p->name, inc.text(), {}});
        incs.push_back(std::move(inc));
        srcDocs.push_back(p);
    }

    std::vector<ladderapp::StCompileResult> results;
    std::vector<ladderapp::StError> errs;
    if (!srcs.empty() &&
        !ladderapp::StEngine::CompileInDependencyOrder(srcs, types, &results, &batch.catalog,
                                                       &errs))
        batch.ok = false;
    for (size_t i = 0; i < results.size(); ++i) {
        // 失败条目是默认构造的（CompileInDependencyOrder 只把**成功**的结果写进 out，
        // errors 恒空），这里只管产物；诊断全从下面的 errs 落地。
        IngestEditorStFbResult(srcDocs[i]->name, results[i], batch);
    }
    // 真错误在 errs（StError 自带 pou 名）。按名回查各自的 include 映射，因为
    // {#include} 展开后的行号不等于文档行号；查不到名或没有行号的（循环依赖那种
    // 整批总结）原样报，别硬套一个定位。
    if (!errs.empty()) {
        std::map<std::string, size_t> idxOf;
        for (size_t i = 0; i < srcDocs.size(); ++i) idxOf[srcDocs[i]->name] = i;
        for (const auto& e : errs) {
            const QString pouName = QString::fromStdString(e.pou);
            const auto it = idxOf.find(e.pou);
            if (e.line <= 0 || it == idxOf.end()) {
                batch.errors.emplace_back(pouName, e.line, QString::fromStdString(e.message));
                batch.errorElements.push_back(QString());   // ST 无画布元素
                continue;
            }
            const auto [line, msg] = StDiagEntry(incs[it->second], e.line, e.col,
                                                 QString::fromStdString(e.message));
            batch.errors.emplace_back(pouName, line, msg);
            batch.errorElements.push_back(QString());
        }
    }

    // 非 ST 的 FB/FUNCTION：分派到各自语言的编译器（catalog 里已有全部 ST 签名，
    // 所以它们能调 ST；反过来 ST 也能调它们 —— 签名在前面已进目录）。
    // 依赖序用"重试到不动点"，与 runtime::LoadAndCompile 的非 ST 段同一形态。
    {
        std::set<const ladderapp::PouDoc*> done;
        bool progress = true;
        while (progress && done.size() < nonSt.size()) {
            progress = false;
            for (const auto* p : nonSt) {
                if (done.count(p)) continue;
                const std::vector<std::pair<std::string, std::string>> ext =
                    extDecls != nullptr ? *extDecls
                                        : std::vector<std::pair<std::string, std::string>>{};
                const ladderapp::SfcOwnerMembers* som = nullptr;
                if (auto fit = sfcOwners.find(LowerCopy(p->name));
                    fit != sfcOwners.end()) som = &fit->second;
                PouBuild b = BuildPou(*p, ext, cycleUs, types, &batch.catalog,
                                      projDir, nullptr, nullptr, som);
                // 警告（目前只有 SFC 的死图/不可达步）照报：FB/FUNCTION 也可能是 SFC
                for (const auto& [wl, wm] : b.warnings)
                    batch.warnings.emplace_back(QString::fromStdString(p->name), wl, wm);
                if (!b.ok) {   // 记下来：可能只是被调方还没编出来，下一轮再试
                    if (done.size() + 1 == nonSt.size() && !progress) {
                        for (size_t i = 0; i < b.errors.size(); ++i) {
                            batch.ok = false;
                            batch.errors.emplace_back(
                                QString::fromStdString(p->name), b.errors[i].first,
                                b.errors[i].second);
                            batch.errorElements.push_back(
                                i < b.errorElements.size() ? b.errorElements[i]
                                                           : QString());
                        }
                    }
                    continue;
                }
                FillInterfaceFromVars(b, *p);
                PreparePouBodyForInline(&b.ops);
                batch.linked[p->name] = LinkedOf(b);
                batch.builds[p->name] = std::move(b);
                done.insert(p);
                progress = true;
            }
        }
        // 一轮都没编出来的（真错误）：逐个编译一次取错误信息
        for (const auto* p : nonSt) {
            if (done.count(p)) continue;
            const std::vector<std::pair<std::string, std::string>> ext =
                extDecls != nullptr ? *extDecls
                                    : std::vector<std::pair<std::string, std::string>>{};
            const ladderapp::SfcOwnerMembers* som = nullptr;
            if (auto fit = sfcOwners.find(LowerCopy(p->name));
                fit != sfcOwners.end()) som = &fit->second;
            PouBuild b = BuildPou(*p, ext, cycleUs, types, &batch.catalog,
                                  projDir, nullptr, nullptr, som);
            batch.ok = false;
            if (b.errors.empty()) {
                batch.errors.emplace_back(QString::fromStdString(p->name), 0,
                                          QObject::tr("编译失败（被调 POU 不可用或存在循环依赖）"));
                batch.errorElements.push_back(QString());
            }
            for (size_t i = 0; i < b.errors.size(); ++i) {
                batch.errors.emplace_back(QString::fromStdString(p->name),
                                          b.errors[i].first, b.errors[i].second);
                batch.errorElements.push_back(
                    i < b.errorElements.size() ? b.errorElements[i] : QString());
            }
        }
    }

    // ---- POU 子对象（动作/方法/属性/转移）合成与编译 ----
    // 顶层 POU 此刻都已编完（宿主签名/体在目录里），成员直接复用开头已算好的
    // earlySyn（projDoc 为 const，中途不变），免去重复调用 SynthesizeMemberPous。
    if (projDoc != nullptr) {
        const ladderapp::MemberSynthesis& syn = earlySyn;
        for (const auto& em : syn.errors) {
            batch.ok = false;
            batch.errors.emplace_back(QString(), 0,
                                      QString::fromStdString(em));
            batch.errorElements.push_back(QString());
        }
        // 属性元数据注入宿主签名：成员体与外部 POU 解析 inst.P 的依据
        for (const auto& sp : syn.items) {
            if (sp.memberKind != ladderapp::PouMemberKind::Property) continue;
            for (auto& sig : batch.catalog) {
                if (QString::fromStdString(sig.name).compare(
                        QString::fromStdString(sp.owner),
                        Qt::CaseInsensitive) != 0)
                    continue;
                std::string propType = sp.returnType;
                if (propType.empty())
                    for (const auto& v : sp.pou.vars)
                        if (v.name == "Value") propType = v.type;
                ladderapp::StPropertyInfo* dst = nullptr;
                for (auto& pp : sig.properties)
                    if (QString::fromStdString(pp.name).compare(
                            QString::fromStdString(sp.member),
                            Qt::CaseInsensitive) == 0)
                        dst = &pp;
                if (dst == nullptr) {
                    ladderapp::StPropertyInfo pi;
                    pi.name = sp.member;
                    pi.type = propType;
                    pi.hasGet = (sp.accessor == "Get");
                    pi.hasSet = (sp.accessor == "Set");
                    sig.properties.push_back(std::move(pi));
                } else {
                    if (sp.accessor == "Get") dst->hasGet = true;
                    if (sp.accessor == "Set") dst->hasSet = true;
                    if (dst->type.empty()) dst->type = propType;
                }
            }
        }
        // 签名登记：按名覆盖接口桩（否则桩与真实签名并存）
        const auto upsertSig = [&](const ladderapp::StPouSignature& s) {
            for (auto& q : batch.catalog)
                if (q.name == s.name) { q = s; return; }
            batch.catalog.push_back(s);
        };
        const size_t n = syn.items.size();
        std::vector<char> done(n, 0);
        bool progress = true;
        while (progress) {
            progress = false;
            for (size_t i = 0; i < n; ++i) {
                if (done[i]) continue;
                const ladderapp::SyntheticPou& sp = syn.items[i];

                // 抽象方法：只登记接口（catalog）+ 声明型链接条目（调用被拒）
                if (sp.declarationOnly) {
                    PouBuild ib;
                    FillInterfaceFromVars(ib, sp.pou);
                    upsertSig(SignatureOf(ib, sp.pou.name));
                    ladderapp::StLinkedPou lp = LinkedOf(ib);
                    lp.isFunction = true;
                    lp.selfVar = "__self";
                    lp.programScope = sp.programOwner;
                    lp.declarationOnly = true;
                    batch.linked[sp.pou.name] = std::move(lp);
                    done[i] = 1;
                    progress = true;
                    continue;
                }

                // 错误里点名的符号若指向还没编完的成员 → 本轮推迟
                const auto deferrable =
                    [&](const std::vector<ladderapp::StError>& es) {
                        for (const auto& e : es)
                            for (size_t k = 0; k < n; ++k)
                                if (!done[k] &&
                                    syn.items[k].pou.name == e.symbol)
                                    return true;
                        return false;
                    };

                if (sp.pou.language == ladderapp::PouLanguage::St) {
                    ladderapp::StEngine::StMemberCompileInput ci;
                    ci.flatName = sp.pou.name;
                    ci.ownerType = sp.owner;
                    ci.baseName = sp.member;
                    ci.retType = sp.returnType;
                    ci.programOwner = sp.programOwner;
                    ci.bodyText = sp.pou.text;
                    ci.vars = sp.pou.vars;
                    ci.isMethod =
                        sp.memberKind == ladderapp::PouMemberKind::Method;
                    if (ci.isMethod) {
                        if (const ladderapp::PouDoc* op =
                                projDoc->FindPou(sp.owner)) {
                            if (const ladderapp::PouMemberDoc* mm =
                                    ladderapp::FindMember(*op, sp.member)) {
                                ci.isOverride = mm->isOverride;
                                ci.isFinal = mm->isFinal;
                                ci.isAbstract = mm->isAbstract;
                            }
                        }
                    }
                    ladderapp::StMethodResult mres =
                        ladderapp::StEngine::CompileMember(
                            ci, types,
                            batch.catalog.empty() ? nullptr : &batch.catalog,
                            nullptr);
                    if (!mres.ok) {
                        if (deferrable(mres.errors)) continue;
                        batch.ok = false;
                        for (const auto& e : mres.errors) {
                            batch.errors.emplace_back(
                                QString::fromStdString(sp.owner), 0,
                                QString::fromStdString(e.message));
                            batch.errorElements.push_back(QString());
                        }
                        done[i] = 1;
                        progress = true;
                        continue;
                    }
                    ladderapp::StLinkedPou lp = LinkedOfMethod(mres);
                    lp.programScope = sp.programOwner;
                    batch.linked[mres.sig.name] = std::move(lp);
                    upsertSig(mres.sig);
                    done[i] = 1;
                    progress = true;
                } else {
                    // 宿主 POU 的变量表：成员体（IL/FBD）经它看到宿主全部变量
                    const ladderapp::PouDoc* ownerPd = projDoc->FindPou(sp.owner);
                    static const std::vector<ladderapp::VarDecl> kNoOwner;
                    const std::vector<ladderapp::VarDecl>& ownerVars =
                        ownerPd != nullptr ? ownerPd->vars : kNoOwner;
                    PouBuild b = BuildPou(sp.pou, {}, cycleUs, types,
                                          &batch.catalog, projDir, nullptr,
                                          ownerPd != nullptr ? &ownerVars : nullptr);
                    if (!b.ok) {
                        bool anyPending = false;
                        for (size_t k = 0; k < n; ++k)
                            if (!done[k]) anyPending = true;
                        if (anyPending) continue;   // 等成员/被调方下一轮
                        batch.ok = false;
                        for (const auto& [ln, em] : b.errors) {
                            batch.errors.emplace_back(
                                QString::fromStdString(sp.owner), ln, em);
                            batch.errorElements.push_back(QString());
                        }
                        done[i] = 1;
                        progress = true;
                        continue;
                    }
                    FillInterfaceFromVars(b, sp.pou);
                    // 成员返回槽=成员原名（不是展平名，FillInterfaceFromVars
                    // 的同名判定不适用）
                    if (!sp.returnType.empty()) {
                        b.retVar = sp.member;
                        b.retType = sp.returnType;
                    }
                    // 图形体首补宿主类初值块（ST 路径 CompileMember 已自带）
                    if (ownerPd != nullptr)
                        PrependOwnerInitBlock(b.ops, sp.owner, ownerPd->vars);
                    PreparePouBodyForInline(&b.ops);
                    ladderapp::StLinkedPou lp = LinkedOf(b);
                    lp.selfVar = "__self";
                    lp.programScope = sp.programOwner;
                    batch.linked[sp.pou.name] = std::move(lp);
                    upsertSig(SignatureOf(b, sp.pou.name));
                    done[i] = 1;
                    progress = true;
                }
            }
        }
        // 始终没编出来的成员（成员互调死结/真错误）：点名报出
        for (size_t i = 0; i < n; ++i) {
            if (done[i]) continue;
            const ladderapp::SyntheticPou& sp = syn.items[i];
            batch.ok = false;
            batch.errors.emplace_back(
                QString::fromStdString(sp.owner), 0,
                QObject::tr("成员 '%1' 编译失败（很可能与其它成员互相调用：本运行时"
                            "按内联展开执行、没有调用栈，成员递归不受支持）")
                    .arg(QString::fromStdString(sp.pou.name)));
            batch.errorElements.push_back(QString());
        }
    }
    return batch;
}

// ST_CALL 链接期校验：对 ops 的副本展开一次，把链接错误报进消息面板，返回条数。
// 装载期（runtime::LoadAndCompile、startDebug）本来就会展开，这里提前展开是为了
// 让"语法检查通过"与"能装载执行"给出同一个结论——未定义被调 POU / 调用环 /
// 重复形参 / FB 缺实例名都属于只在装载期才暴露的问题。
int CheckLink(const std::string& pouName,
              const std::vector<ladderapp::IrOp>& ops,
              const std::map<std::string, ladderapp::StLinkedPou>& linked,
              MessagePanel* panel,
              MessagePanel::Category category = MessagePanel::Compile)
{
    if (panel == nullptr || linked.empty()) return 0;
    const bool anyCall = std::any_of(ops.begin(), ops.end(),
                                     [](const ladderapp::IrOp& o) {
                                         return o.op == ladderapp::ir::OP_ST_CALL;
                                     });
    if (!anyCall) return 0;
    std::vector<ladderapp::IrOp> copy = ops;
    std::vector<ladderapp::StLinkError> errs;
    if (ladderapp::ExpandStCalls(copy, linked, &errs)) return 0;
    for (const auto& e : errs)
        panel->AddMessage(MessagePanel::Error,
                          QObject::tr("%1: ST_CALL 链接失败(Op[%2]): %3")
                              .arg(QString::fromStdString(pouName))
                              .arg(e.opIndex)
                              .arg(QString::fromStdString(e.message)),
                          QString::fromStdString(pouName), 0, QString(), category);
    return static_cast<int>(errs.size());
}

// 工程里的任务名清单。ST 里写 `T1.STOP()` 时编译器照着它校验任务名 ——
// **必须与装载期传给 stengine 的是同一份来源**（runtime 读 project_.tasks），
// 否则就成了"编辑器报错、下载后能跑"那种两边结论不一致的老毛病。
std::vector<std::string> TaskNamesOf(const ladderapp::ProjectDoc& doc) {
    std::vector<std::string> v;
    for (const auto& t : doc.tasks) v.push_back(t.name);
    return v;
}

// 把工程的声明表摊平成 LD 编译器的可选类型表入参（export.h 的 LdVarTypeTable）。
// 为什么要有这张表：梯形图元件只把操作数文本存进 ElemLeaf，编译链里没有类型信息，
// 纯名字（speed）看不出是 INT 还是 REAL —— 编译器只在这张表查到 REAL/LREAL，或
// 字面量带小数点/指数时才发浮点变体 Op（判据见 intcode.cpp 的 ClassifyOperand）。
// entry 里是两个 const char*，指向 decls 内部的 std::string，所以 decls 必须在
// 编译调用期间活着且不被改动（scratch 同理，别在拿到表后再往 decls 里加东西）。
static LdVarTypeTable MakeLdVarTypes(
    const std::vector<std::pair<std::string, std::string>>& decls,
    std::vector<LdVarTypeEntry>& scratch)
{
    // 位串/整型才有声明位宽（BOOL 记 1 位）；实型/字符串/时间族给 0，意思是
    // "产码期不要按位宽回绕"。判据与运行期补注完全同源（stengine 基本类型表），
    // 因为 ladder.dll 不链 stengine，只能由宿主算好递进去 —— 见 export.h。
    auto bitsOf = [](const std::string& t) -> int {
        const ladderapp::StBasicType bt = ladderapp::StClassifyBasic(t);
        const ladderapp::StBasicTypeInfo* info = ladderapp::StFindBasic(bt);
        if (info == nullptr || info->isReal || info->isString ||
            ladderapp::StIsTimeFamily(bt))
            return 0;
        return info->bits;
    };
    scratch.clear();
    scratch.reserve(decls.size());
    for (const auto& [n, t] : decls)
        scratch.push_back({n.c_str(), t.c_str(), bitsOf(t)});
    LdVarTypeTable table;
    table.entries = scratch.empty() ? nullptr : scratch.data();
    table.count = static_cast<int>(scratch.size());
    return table;
}

// 取梯形图编译器（ladder.dll）这次编译采集到的诊断，每项一行；致命行带 "致命: "
// 前缀。必须在 CompileLadderToIR 返回后**立刻**取 —— 诊断表按"一次编译"为单位，
// 下一次编译会把它清掉。以前编译报错只进 stderr，WIN32 GUI 子系统里没人看得见，
// 用户看到的一直是"编译成功"。
static QString TakeLadderDiagnosticText()
{
    char* raw = TakeLadderDiagnostics();
    if (raw == nullptr)
        return QString();
    const QString text = QString::fromUtf8(raw);
    FreeString(raw);
    return text;
}

// 梯形图诊断 + **坐标**：rung 是 1 基梯级下标（0 = 与该级无关，例如装载期检查）。
// 为什么要有坐标：LD 的错误文本是纯文本，双击只能切页签；带上"第几级"就能像
// FBD/SFC 那样把画布定位过去（见消息面板双击的 LD 分支）。
struct LdDiagRow {
    int rung{0};
    bool fatal{false};
    QString text;
};
static QVector<LdDiagRow> TakeLadderDiagnosticRows()
{
    QVector<LdDiagRow> rows;
    char* raw = TakeLadderDiagnosticsEx();
    if (raw == nullptr)
        return rows;
    const QString all = QString::fromUtf8(raw);
    FreeString(raw);
    for (const QString& line : all.split(QLatin1Char('\n'), Qt::SkipEmptyParts)) {
        // "rung\t致命\t文本"：文本里可能带制表符，所以只拆前两个分隔符
        const int t1 = line.indexOf(QLatin1Char('\t'));
        if (t1 < 0) continue;
        const int t2 = line.indexOf(QLatin1Char('\t'), t1 + 1);
        if (t2 < 0) continue;
        LdDiagRow r;
        r.rung = line.left(t1).toInt();
        r.fatal = line.mid(t1 + 1, t2 - t1 - 1) == QLatin1String("1");
        r.text = line.mid(t2 + 1).trimmed();
        rows.push_back(r);
    }
    return rows;
}

// 诊断 -> 消息面板要用的定位字段：LD 用"第几级"（element 存下标字符串，
// 双击跳转按它定位；行号恒 0 —— LD 没有源码行这个概念）。
static QString LdDiagElementOf(const LdDiagRow& d)
{
    return d.rung > 0 ? QString::number(d.rung) : QString();
}
static QString LdDiagTextOf(const LdDiagRow& d)
{
    return d.rung > 0 ? QObject::tr("第 %1 级：%2").arg(d.rung).arg(d.text) : d.text;
}

// LD 的定位串（交叉引用与编译诊断共用一个字段）："梯级" 或 "梯级/容器下标链"，
// 梯级是 **1 基**（给人看的那套：诊断里 "第 3 级"、交叉引用里 "梯级 3" 都是它），
// 路径见 Circuit::SelectElementByPath。调用画布前记得减一（模型是 0 基）。
static bool ParseLdElement(const QString& element, int* rung, QString* lane)
{
    if (element.isEmpty()) return false;
    const int slash = element.indexOf(QLatin1Char('/'));
    bool ok = false;
    const int v = (slash < 0 ? element : element.left(slash)).toInt(&ok);
    if (!ok || v <= 0) return false;
    if (rung != nullptr) *rung = v;
    if (lane != nullptr) *lane = slash < 0 ? QString() : element.mid(slash + 1);
    return true;
}

// 归属表（与 ops 同下标，空串 = 这条 Op 不归属任何画布元件）压成 span —— 得到与
// FBD/SFC/CFC **同一形状**的表，后面摊平成 opElements、连 ST_CALL 内联展开的重算都走
// 既有那一段（这也是为什么不在这里另起一张 LD 专用表）。产码侧与取存盘产物那两条路
// 共用这一份，避免两处各数一遍游程。
std::vector<PouElementSpan> SpansFromOwners(const std::vector<std::string>& owners)
{
    std::vector<PouElementSpan> spans;
    std::string runKey;
    int runFirst = 0;
    const int n = static_cast<int>(owners.size());
    for (int i = 0; i <= n; i++) {
        const std::string key = (i < n) ? owners[i] : std::string();
        if (i > 0 && key == runKey) continue;
        if (!runKey.empty()) spans.push_back({runKey, runFirst, i});
        runKey = key;
        runFirst = i;
    }
    return spans;
}

PouBuild BuildPou(const ladderapp::PouDoc& pou,
                  const std::vector<std::pair<std::string, std::string>>& extDecls,
                  int cycleUs,
                  const ladderapp::StTypeTable* types,
                  const ladderapp::StPouCatalog* catalog,
                  const std::string& projDir,
                  const std::vector<std::string>* tasks,
                  const std::vector<ladderapp::VarDecl>* memberOwnerVars,
                  const ladderapp::SfcOwnerMembers* sfcOwner)
{
    PouBuild out;
    // 外部变量名列表：ST 的 externalVars 与 SFC 只认名字，IL 还要类型做分流
    std::vector<std::string> externals;
    externals.reserve(extDecls.size());
    for (const auto& [n, t] : extDecls) externals.push_back(n);
    auto fail = [&out](int line, const QString& msg) {
        out.errors.emplace_back(line, msg);
        return out;
    };
    // FB/FUNCTION 不再限定 ST：IL/FBD/SFC/LD 写的 FB/FUNCTION 走各自语言的编译器，
    // 接口由 FillInterfaceFromVars 从变量表派生（调用方是 CompileFbBatch / 装载期
    // LoadAndCompile，两处判据一致）。
    if (pou.language == ladderapp::PouLanguage::Ir) {
        // IR 级库 POU：没有源码（{#include} 也无从谈起），体就是随库导入的编译
        // 产物 —— 与装载期 compileBody 的 Ir 分支同源；不在这里派生接口，照旧由
        // 调用方的 FillInterfaceFromVars 从变量表派生。
        if (pou.ir.ops.empty())
            return fail(0, QObject::tr("IR POU 没有编译产物（库文件损坏或导出不完整）"));
        out.ops = pou.ir.ops;
        out.ok = true;
        return out;
    }
    // {#include "file"}：先展开再编译（同 runtime::LoadAndCompile）。展开失败即停 ——
    // 不展开就编译会让指令静默变成一条被忽略的 pragma。
    ladderapp::StIncludeMap inc(pou.name);
    if (pou.language == ladderapp::PouLanguage::St ||
        pou.language == ladderapp::PouLanguage::Il) {
        if (!inc.Expand(pou.text, projDir, projDir)) {
            for (const auto& d : inc.diags())
                out.errors.emplace_back(0, QString::fromStdString(d.message));
            return out;
        }
    }
    if (pou.language == ladderapp::PouLanguage::St) {
        ladderapp::StEngine st;
        // PROGRAM 可引用共享变量表；FB/FUNCTION 自包含（形参即接口）
        const auto r = st.Compile(pou.name, inc.text(),
                                  pou.kind == ladderapp::PouKind::Program
                                      ? externals
                                      : std::vector<std::string>{},
                                  types, catalog, tasks,
                                  // 外部结构体（AX0:AXIS_REF）成员访问需要类型
                                  pou.kind == ladderapp::PouKind::Program
                                      ? &extDecls : nullptr);
        if (!r.ok) {
            for (const auto& e : r.errors)
                out.errors.push_back(StDiagEntry(inc, e.line, e.col,
                                                 QString::fromStdString(e.message)));
            return out;
        }
        return BuildFromSt(r);
    }
    if (pou.language == ladderapp::PouLanguage::Il) {
        ladderapp::IlEngine il;
        // IL 与 ST 共用同一套词法，{#include} 同样成立。
        // 声明表：本 POU 变量表 + 外部变量（带类型）。IL 没有源码声明段（本项目的
        // 变量声明在变量表里），不喂进来就只剩"名字照写、类型未知"的退化行为 ——
        // 未声明名点名、类型分流、S/R 与 CAL 的实例分流全都失效。
        ladderapp::IlContext ctx;
        for (const auto& v : pou.vars)
            ctx.decls.push_back(ladderapp::IlVarDecl{v.name, v.type});
        for (const auto& [n, t] : extDecls)
            ctx.externals.push_back(ladderapp::IlVarDecl{n, t});
        if (memberOwnerVars != nullptr)
            for (const auto& v : *memberOwnerVars)
                ctx.ownerDecls.push_back(ladderapp::IlVarDecl{v.name, v.type});
        ctx.types = types;
        ctx.catalog = catalog;
        auto r = il.Compile(pou.name, inc.text(), ctx);
        if (!r.ok) {
            for (const auto& e : r.errors)
                out.errors.push_back(StDiagEntry(inc, e.line, e.col,
                                                 QString::fromStdString(e.message)));
            return out;
        }
        out.ops = std::move(r.ops);
        out.opLines = std::move(r.opLines);
        out.ok = true;
        return out;
    }
    if (pou.language == ladderapp::PouLanguage::Fbd) {
        ladderapp::FbdGraph g;
        std::string jerr;
        if (!ladderapp::FbdFromJson(pou.fbd, g, jerr))
            return fail(0, QObject::tr("FBD 数据无效：%1").arg(QString::fromStdString(jerr)));
        ladderapp::FbdCompiler fc;
        // 与 IL/ST 分支同源：变量表 + 外部可见变量。不传就会退化成"名字照写"，
        // 出现"编辑器能过、装载期报错"（或反过来）的那种不一致结论。
        std::vector<std::string> fbdVars;
        for (const auto& v : pou.vars) fbdVars.push_back(v.name);
        for (const auto& [n, t] : extDecls) fbdVars.push_back(n);
        // 带类型的声明表（同 SFC 分支的 sfcDecls）：FBD 的 REAL 通道按它判实型
        // （与 LD 的 ClassifyOperand 同一判据），链式算术的实型性沿连线前推。
        std::vector<std::pair<std::string, std::string>> fbdTyped = extDecls;
        for (const auto& v : pou.vars) fbdTyped.emplace_back(v.name, v.type);
        // 宿主变量（成员体）：裸名进可见表/类型表（本 POU 同名形参已先在前面，局部优先）
        std::vector<std::pair<std::string, std::string>> ownerPairs;
        if (memberOwnerVars != nullptr) {
            for (const auto& v : *memberOwnerVars) {
                fbdVars.push_back(v.name);
                fbdTyped.emplace_back(v.name, v.type);
                ownerPairs.emplace_back(v.name, v.type);
            }
        }
        // 与装载期同一口径：catalog 给进去，块节点的 blockType 可以是 POU 名
        // （FB/FUNCTION），编出的 OP_ST_CALL 由 CheckLink 提前展开校验。
        auto r = fc.Compile(pou.name, g, fbdVars, catalog, &fbdTyped,
                            ownerPairs.empty() ? nullptr : &ownerPairs);
        if (!r.ok) {
            // 逐条把 nodeId 放进 errorElements（画布定位用）：F7 报出的
            // "[n3] 输入引脚 1 未连线"必须能在画布上点亮 n3，否则用户得自己
            // 数节点去猜。错误文本里**不再**重复拼 "[id] "——元素列已经带了，
            // 两处拼一起在消息面板里就成了 "[n3] [n3] ..."。
            for (const auto& e : r.errors) {
                out.errors.emplace_back(0, QString::fromStdString(e.message));
                out.errorElements.push_back(QString::fromStdString(e.nodeId));
            }
            return out;
        }
        out.ops = std::move(r.ops);
        // Node id -> ops span: a breakpoint lands on the first Op emitted by that node (same key
        // convention as errorElements / FbdEditor::HighlightElement)
        for (const auto& s : r.nodeSpans)
            out.elementSpans.push_back({s.nodeId, s.firstOp, s.lastOp});
        out.ok = true;
        return out;
    }
    if (pou.language == ladderapp::PouLanguage::Cfc) {
        // CFC：图 -> 生成的 ST 文本 -> stengine（与装载期同一条路，见
        // RuntimeEngine.cpp 的 case PouLanguage::Cfc）。诊断的 element 是元件 id，
        // F7 双击就能在画布上点亮那个元件，与 FBD 的 [n3] 同一套键。
        ladderapp::CfcGraph g;
        std::string jerr;
        if (!ladderapp::CfcFromJson(pou.cfc, g, jerr))
            return fail(0, QObject::tr("CFC 数据无效：%1").arg(QString::fromStdString(jerr)));
        std::vector<std::string> cfcVars = externals;
        for (const auto& v : pou.vars) cfcVars.push_back(v.name);
        std::vector<std::pair<std::string, std::string>> cfcDecls = extDecls;
        for (const auto& v : pou.vars) cfcDecls.emplace_back(v.name, v.type);
        ladderapp::CfcCompiler cc;
        // 工艺参数发射形态按 POU 种类分档（对侧 [CO]Common.cs:65-75）：FUNCTION —— 含
        // 我方编译成合成 FUNCTION POU 的 method/action/transition/属性访问器体 —— 走
        // 调用点内联（每拍生效），PROGRAM/FB 走复位期一次。装载期给的是同一条判据
        // （RuntimeEngine 的 case PouLanguage::Cfc），两侧不一致就会出现"编辑期改得住、
        // 下载后被覆盖"这种只有实机才暴露的差。
        const auto paramEmission = pou.kind == ladderapp::PouKind::Function
                                       ? ladderapp::CfcParamEmission::InlineEachScan
                                       : ladderapp::CfcParamEmission::InitOncePerReset;
        auto r = cc.Compile(pou.name, g, cfcVars, types, catalog, &cfcDecls, paramEmission);
        for (const auto& w : r.warnings)
            out.warnings.emplace_back(
                0, QObject::tr("%1：%2")
                       .arg(QString::fromStdString(w.context),
                            QString::fromStdString(w.message)));
        if (!r.ok) {
            for (const auto& e : r.errors) {
                out.errors.emplace_back(0, QString::fromStdString(e.message));
                out.errorElements.push_back(QString::fromStdString(e.element));
            }
            return out;
        }
        out.ops = std::move(r.ops);
        for (const auto& s : r.elementSpans)
            out.elementSpans.push_back({s.element, s.firstOp, s.lastOp});
        out.generatedSt = std::move(r.generatedSt);   // "查看生成的 ST"（P9 语言模型查看器）
        out.ok = true;
        return out;
    }
    if (pou.language == ladderapp::PouLanguage::Sfc) {
        ladderapp::SfcChart ch;
        std::string jerr;
        if (!ladderapp::SfcFromJson(pou.sfc, ch, jerr))
            return fail(0, QObject::tr("SFC 数据无效：%1").arg(QString::fromStdString(jerr)));
        ladderapp::SfcCompiler sc(cycleUs);
        // 与装载期同一口径：
        //  - IL 动作体走同一份声明表（不喂就是"编辑器说必须给表、装载期却能编"的
        //    两边不一致），CAL 编出的 OP_ST_CALL 由 CheckLink 提前展开校验；
        //  - 类型表 + 签名表：动作体里的 POU 调用需要它们才解析得出被调 POU。
        ladderapp::IlContext ictx;
        for (const auto& v : pou.vars)
            ictx.decls.push_back(ladderapp::IlVarDecl{v.name, v.type});
        for (const auto& [n, t] : extDecls)
            ictx.externals.push_back(ladderapp::IlVarDecl{n, t});
        ictx.types = types;
        ictx.catalog = catalog;
        // 本 POU 的变量表带类型进动作体的可见集（同装载期）：否则动作体里的
        // `Cnt1(EN := x)` 退化成"'Cnt1' 是变量、不是 FB 实例"。
        // 本 POU 的变量表要**带类型**进动作体的外部表：FB 实例（`Cnt1 : Cnt`）的类型名
        // 是 FB 名，stengine 会照签名表把它认成 FB 实例（否则退化成普通变量）。
        std::vector<std::pair<std::string, std::string>> sfcDecls = extDecls;
        std::vector<std::string> sfcExt = externals;
        for (const auto& v : pou.vars) {
            sfcDecls.emplace_back(v.name, v.type);
            sfcExt.push_back(v.name);
        }
        auto r = sc.Compile(pou.name, ch, sfcExt, &ictx, types, catalog, &sfcDecls,
                            sfcOwner);
        for (const auto& w : r.warnings)
            out.warnings.emplace_back(
                0, QObject::tr("%1：%2")
                       .arg(QString::fromStdString(w.context),
                            QString::fromStdString(w.message)));
        if (!r.ok) {
            for (const auto& e : r.errors) {
                out.errors.emplace_back(
                    0, QObject::tr("%1：%2")
                           .arg(QString::fromStdString(e.context),
                                QString::fromStdString(e.message)));
                out.errorElements.push_back(QString::fromStdString(e.element));
            }
            return out;
        }
        out.ops = std::move(r.ops);
        // Step id / transition id -> ops span (same key convention as SfcError::element and
        // SfcScene::HighlightElement, so breakpoints and diagnostic jumps cannot fork into two rules)
        for (const auto& s : r.elementSpans)
            out.elementSpans.push_back({s.element, s.firstOp, s.lastOp});
        out.ok = true;
        return out;
    }
    if (pou.language == ladderapp::PouLanguage::Ld) {
        // LD POU：梯形图源 JSON -> IR（与保存路径一致）
        const QByteArray bytes =
            QJsonDocument(JsonToQJsonObject(pou.ladder)).toJson(QJsonDocument::Compact);
        // 第三参给编译器派生名分命名空间：多个 LD POU 共用一张全局槽表，
        // 不加标签时各自的边沿记忆量会撞在同一个名字上
        const QByteArray pouName = QByteArray::fromStdString(pou.name);
        // 第四参 = 工程声明表：梯形图元件只存操作数文本，纯名字（speed）看不出
        // INT 还是 REAL，编译器只在这张表查到实型时才发浮点变体 Op（nullptr/查不到
        // 一律走整数路径，见 intcode.cpp 的 ClassifyOperand）。
        std::vector<LdVarTypeEntry> ldTypeScratch;
        const LdVarTypeTable ldTypes = MakeLdVarTypes(extDecls, ldTypeScratch);
        char* irText = CompileLadderToIR(bytes.constData(), cycleUs,
                                         pouName.constData(), &ldTypes);
        const QVector<LdDiagRow> diags = TakeLadderDiagnosticRows();
        if (irText == nullptr) {
            // 编译器报的每一条都要到达用户：逐条进诊断，再给总体结论
            if (diags.isEmpty())
                return fail(0, QObject::tr("梯形图编译失败（空梯级或未完成元件）"));
            for (const LdDiagRow& d : diags) {
                // 定位用 element（"第几级"），不用行号：LD 没有源码行，
                // 行号字段留着 0 才不会在消息里显示成 "Main(0)"
                out.errors.emplace_back(0, LdDiagTextOf(d));
                out.errorElements.push_back(LdDiagElementOf(d));
            }
            return fail(0, QObject::tr("梯形图编译失败：%1 条致命诊断（见下方逐条）")
                               .arg(diags.size()));
        }
        // 非致命的那几条（空梯级、注释梯级…）不能算错误 —— 能跑的工程
        // 不能被判成编译失败，但它们也不再静默消失
        for (const LdDiagRow& d : diags)
            if (!d.fatal) out.warnings.emplace_back(0, LdDiagTextOf(d));
        json irJson = json::parse(irText, nullptr, false);
        FreeString(irText);
        ladderapp::IrProgram ir;
        std::string irErr;
        if (irJson.is_discarded() ||
            !ladderapp::IrFromJson(irJson, ir, irErr))
            return fail(0, QObject::tr("IR 解析失败：%1")
                               .arg(QString::fromStdString(irErr)));
        // 批BO/批BP：先取产码侧的归属表（与 ops 同下标），再展开执行块 —— 铺体会改变条数，
        // 归属必须跟着重算，所以走 ExpandStCalls 的 inElem/outElem，不在这里数第二遍。
        std::vector<std::string> ldOwners;
        if (irJson.contains("opOwners") && irJson["opOwners"].is_array())
            for (const auto& o : irJson["opOwners"])
                ldOwners.push_back(o.is_string() ? o.get<std::string>()
                                                 : std::string());
        std::vector<std::string> execErrs;
        if (!ExpandLdExecSnippets(irJson, ir.ops, ldOwners, extDecls, pou.vars,
                                  types, catalog, tasks, &execErrs)) {
            for (const auto& m : execErrs)
                out.errors.emplace_back(0, QString::fromStdString(m));
            return fail(0, QObject::tr("梯形图执行块（EXEC）编译失败：%1 条诊断（见下方逐条）")
                               .arg(execErrs.size()));
        }
        out.ldIr = std::move(ir);
        out.ops = out.ldIr.ops;
        // 批BO：LD 的元素归属来自产码侧的 opOwners（见 SpansFromOwners：与 FBD/SFC/CFC
        // 同一形状的表）。这张表在上位机用于折 (seg,pc)；存盘那一份随 pou.ir 一起写
        // （IrProgram::opOwners，设备侧不认这个键、装载期忽略），因为折坐标必须对着
        // 设备真正执行的那份字节 —— 见 buildDebugImage 的 LD 分支。
        out.elementSpans = SpansFromOwners(ldOwners);
        out.ok = true;
        return out;
    }
    return fail(0, QObject::tr("不支持的 POU 语言"));
}

} // namespace

// 批BP：见上面声明处的说明。定义在匿名命名空间之外，好让判据与 recompileLdIr 共用同一份。
bool ExpandLdExecSnippets(const nlohmann::json& irJson,
                          std::vector<ladderapp::IrOp>& ops,
                          std::vector<std::string>& owners,
                          const std::vector<std::pair<std::string, std::string>>& extDecls,
                          const std::vector<ladderapp::VarDecl>& pouVars,
                          const ladderapp::StTypeTable* types,
                          const ladderapp::StPouCatalog* catalog,
                          const std::vector<std::string>* tasks,
                          std::vector<std::string>* errs)
{
    auto failWith = [&](const std::string& m) {
        if (errs != nullptr) errs->push_back(m);
        return false;
    };
    if (!irJson.contains("execSnippets") || !irJson["execSnippets"].is_array() ||
        irJson["execSnippets"].empty())
        return true;   // 没有执行块：一条 Op 都不动

    std::vector<std::string> snips;
    for (const auto& s : irJson["execSnippets"])
        snips.push_back(s.is_object() && s.contains("code") && s["code"].is_string()
                            ? s["code"].get<std::string>() : std::string());

    // 片段的作用域 = 这一页能看见的名字（工程外部声明 + 本页变量表）。CODESYS 的
    // Execute Box 就是按所在 POU 解析：文本住在盒子自己的 STSnippetMetaObject 里，
    // 那个对象连 Name 都是空的，没法被"调用"（见批 BP 取证）。
    // **要去重**：VisibleVarDecls 已经把本页变量表收进去了，再并一次 pou.vars 会让
    // stengine 报"重复声明"（存盘路径实测两条诊断就是这么来的）。
    std::vector<std::string> visible;
    for (const auto& [n, t] : extDecls) visible.push_back(n);
    for (const auto& v : pouVars)
        if (std::find(visible.begin(), visible.end(), v.name) == visible.end())
            visible.push_back(v.name);

    std::map<std::string, ladderapp::StLinkedPou> bodies;
    std::set<std::string> only;
    for (auto& o : ops) {
        if (o.op != ladderapp::ir::OP_EXEC_ST) continue;
        const int id = static_cast<int>(o.literal.AsInt());
        if (id < 0 || id >= static_cast<int>(snips.size()))
            return failWith(QObject::tr("执行块片段序号 %1 越界（共 %2 段）")
                                .arg(id).arg(snips.size()).toStdString());
        const QString callee = QStringLiteral("__exec_%1").arg(id);
        ladderapp::StEngine st;
        const std::string body = "PROGRAM " + callee.toStdString() + "\n" +
                                 snips[static_cast<size_t>(id)] + "\nEND_PROGRAM";
        const auto r = st.Compile(callee.toStdString(), body, visible, types,
                                  catalog, tasks, &extDecls);
        if (!r.ok) {
            for (const auto& e : r.errors)
                if (errs != nullptr) errs->push_back(e.message);
            return failWith(QObject::tr("执行块内的 ST 编译失败").toStdString());
        }
        ladderapp::StLinkedPou lp = LinkedOf(BuildFromSt(r));
        lp.sharedVars = visible;   // 本页可见名铺体时**不加实例前缀**（原样直通）
        // 体内不许留段尾标记：解释器 case 255 直接 `pc = n; return`，留着就是
        // "这条之后整段静默不执行"。
        while (!lp.ops.empty() &&
               lp.ops.back().op == ladderapp::ir::OP_END_OF_PROGRAM)
            lp.ops.pop_back();
        only.insert(callee.toStdString());
        bodies[callee.toStdString()] = std::move(lp);
        o.op = ladderapp::ir::OP_ST_CALL;
        // 实例名必须显式给：展开器只允许 **FUNCTION** 省略实例名（其余缺实例直接报
        // "调用缺少实例名"，判据 TestExpandExecOnly 抓到的就是这条）。合成体按盒发号，
        // 在这份编译里唯一，所以前缀 = 盒名，各盒的盒内局部量互不串。
        o.name1 = callee.toStdString();
        o.name2 = callee.toStdString();
        o.name3.clear();   // 无形参映射
    }
    if (only.empty()) return true;

    std::vector<std::string> newOwners;
    const bool haveOwners = owners.size() == ops.size();
    std::vector<ladderapp::StLinkError> linkErrs;
    if (!ladderapp::ExpandStCalls(ops, bodies, &linkErrs, nullptr, nullptr, nullptr,
                                  nullptr, nullptr,
                                  haveOwners ? &newOwners : nullptr,
                                  haveOwners ? &owners : nullptr, &only)) {
        for (const auto& e : linkErrs)
            if (errs != nullptr)
                errs->push_back(QObject::tr("Op[%1]: %2")
                                    .arg(e.opIndex)
                                    .arg(QString::fromStdString(e.message))
                                    .toStdString());
        return false;
    }
    if (haveOwners && newOwners.size() == ops.size()) owners.swap(newOwners);
    // 收尾自查：存盘的 IR 里不能再有指向 __exec_ 的调用（设备侧的链接目录只含工程
    // 具名 POU，查无此名就是链接失败/这一盒不执行）
    for (const auto& o : ops)
        if (o.op == ladderapp::ir::OP_ST_CALL &&
            o.name1.rfind("__exec_", 0) == 0)
            return failWith(QObject::tr("执行块展开后仍残留指向 %1 的调用")
                                .arg(QString::fromStdString(o.name1)).toStdString());
    return true;
}

namespace {
// 菜单图标统一从图标库取，并把键记在 iconKey 属性上：切主题后
// refreshToolBarIcons 会遍历整个菜单栏按属性重取（墨线色随主题变）
void SetMenuIcon(QAction* a, const char* key)
{
    if (a == nullptr) return;
    a->setIcon(AppIcons::Get(QLatin1String(key)));
    a->setProperty("iconKey", QLatin1String(key));
}

// 微分监视器的"添加"候选：全部可见 BOOL 变量（全局 + 各 POU 声明 + IO 位 +
// 轴状态量），名字 -> 声明注释。每开一次对话框现取一遍 —— 声明表随时在变，
// 缓存必然过期。
std::map<QString, QString> EdgeMonitorCandidates(const ladderapp::ProjectDoc& doc)
{
    std::map<QString, QString> out;
    auto put = [&out](const std::string& name, const std::string& type,
                      const std::string& comment) {
        const QString t = QString::fromStdString(type).toUpper();
        if (!t.isEmpty() && t != QStringLiteral("BOOL") &&
            t != QStringLiteral("SAFEBOOL"))
            return;   // 微分监视的"沿"只对位量有意义，其它类型不进候选
        out.emplace(QString::fromStdString(name), QString::fromStdString(comment));
    };
    for (const auto& g : doc.globals) put(g.name, g.type, g.comment);
    for (const auto& p : doc.pous)
        for (const auto& v : p.vars) put(v.name, v.type, v.comment);
    for (const auto& b : doc.ethercat.ioBits) put(b.name, "BOOL", "");
    for (const auto& a : doc.ethercat.axes)
        for (const auto& v : ladderapp::AxisStatusVars(a.name)) put(v, "BOOL", "");
    return out;
}

// 变量挂在哪个任务：找第一个声明它的 PROGRAM，再找把它排进 pous 的首个任务。
// 没配任务（单任务按声明序）或变量不属于任何 PROGRAM，都显示 "—"。
QString EdgeMonitorTaskOf(const ladderapp::ProjectDoc& doc, const QString& var)
{
    const std::string name = var.toStdString();
    for (const auto& p : doc.pous) {
        if (p.kind != ladderapp::PouKind::Program) continue;
        const bool has = std::any_of(p.vars.begin(), p.vars.end(),
                                     [&](const ladderapp::VarDecl& v) {
                                         return v.name == name;
                                     });
        if (!has) continue;
        for (const auto& t : doc.tasks)
            if (std::find(t.pous.begin(), t.pous.end(), p.name) != t.pous.end())
                return QString::fromStdString(t.name);
        return QString();   // PROGRAM 存在但没排进任何任务
    }
    return QString();
}
} // namespace

EditorWindow::EditorWindow()
    : EditorWindow(ladderapp::EditorHostOptions{}, nullptr)
{
}

EditorWindow::EditorWindow(const ladderapp::EditorHostOptions& hostOpts, QWidget* parent)
    : QMainWindow(parent)
    , m_hostOpts(hostOpts)
{
    ladderapp::InitEditorCoreResources();
    setWindowTitle(tr("LadderApp — IEC 61131-3 控制器"));
    resize(1440, 860);

    // 梯形图属性框（触点/线圈/定时器/数学框…）提交操作数名时过来查符号表。
    // 符号表在这个进程的这一侧，ladder.dll 里一张表都没有，所以走回调
    // （形态与 export.h 里 SetMessageboxCallback/SetDialogChromeCallback 同族）。
    SetOperandCheckCallback(&EditorWindow::ldOperandCheck, this);
    // 同一侧的另一个钩子：属性框的操作数输入框要挂自动补全，候选词（声明表 +
    // 类型 + POU 名 + 符号，与 ST 补全同一份）也只在这个进程里有 —— 库那边
    // 只负责"问一次、装到输入框上"。见简化对话框的 AttachOperandCompleter。
    SetOperandWordsCallback(&EditorWindow::ldOperandWords, this);
    // Structured candidate table (the source the input assistant's "address
    // column" and "separate local/global" switches consume): the same "the
    // symbol table lives in the host" rationale as above - the hook hands over
    // entries with type/address/scope attached.
    SetOperandTableCallback(&EditorWindow::ldOperandTable, this);
    // LD 画布双击/右键用户自定义 FB/函数盒（ST_CALL）时过来打开 POU 源码页：
    // "能不能开"要看本工程的 POU 名册，判据只能在宿主这侧
    EditorServices::SetOpenPouSourceHook(&EditorWindow::ldOpenPouSource, this);
    // 在线监视态双击画布上的一个值 -> 弹"准备值"对话框（CODESYS 口径）。画布只把
    // 变量名交回来，写值/强制/释放怎么落到运行时由宿主按当前运行态分流。
    EditorServices::SetMonitorValueHook(&EditorWindow::ldMonitorValueHook, this);
    // 批BO：LD 画布右键「单步到此」。与 FBD 在建页时 SetElementStepHook 同一挂法：
    // 钩子在 = 这是真编辑器（--shot/--selftest 那种不带窗口的宿主不注册，菜单里就
    // 不出现这一条）；有没有活的调试会话由共用的落点校验去判，被拒给状态栏一句原因。
    EditorServices::SetElementStepToHook(&EditorWindow::ldElementStepTo, this);
    EditorServices::SetElementOnlineActionHook(&EditorWindow::ldElementOnlineAction, this);
    // 批DN：跨 POU 剪贴板同步（右键复制/剪切/方向性粘贴）& 画布右键符号级导航/重构/监视
    EditorServices::SetClipboardHooks(&EditorWindow::ldClipboardPushHook,
                                      &EditorWindow::ldClipboardHasHook,
                                      &EditorWindow::ldClipboardPullHook, this);
    EditorServices::SetElementSymbolActionHook(&EditorWindow::ldElementSymbolAction, this);
    // 批BR：LD 断点集变了要通知宿主。LD 的断点不落工程文件（身份就是"元件地址"那条
    // 下标链），宿主没有第二条路知道它变了：断点汇总表重算、本机会话换命中表、
    // 设备会话重新折 (seg,pc) 下发。缺这一条就是"画布上按了 F9、设备侧还是旧表"。
    EditorServices::SetBreakpointChangedHook(&EditorWindow::ldBreakpointsChanged, this);

    // 编辑器环境设置（选项→编辑器页）变更 → 推送梯形图画布配色与编辑风格。
    // FBD/SFC/侧边栏各自注册监听，只有 LD 在 ladder.dll 里够不着设置中枢，
    // 由宿主代推（这里也顺便当"新建 LD 页"的初值来源之一）。
    m_ldListenerId = ladderapp::EditorSettings::AddListener([this] {
        ApplyLdCanvasSettings(ladderapp::CurrentTheme());
        ApplyLdCursorStyle();
    });
    ApplyLdCanvasSettings(ladderapp::CurrentTheme());
    ApplyLdCursorStyle();

    m_explorer = new ProjectExplorer(this);
    m_msgs = new MessagePanel(this);
    buildDebugPanel();

    // 中央页签：各 POU 按语言打开（LD POU = 内嵌梯形图控件实例）
    m_tabs = new QTabWidget;
    m_tabs->setDocumentMode(true);
    m_tabs->setMovable(true);
    m_tabs->setTabsClosable(true);
    // 文档模式页签栏 Fusion 会画一条横贯整栏的 base 线（palette.light，深色
    // 主题下是纯白），页签盖不住最后一个右侧的空档，看起来就是凭空多出白线；
    // 页签自身的 QSS 边框已经足够，base 关掉。
    m_tabs->tabBar()->setDrawBase(false);
    m_tabs->tabBar()->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_tabs->tabBar(), &QWidget::customContextMenuRequested, this,
            &EditorWindow::showTabContextMenu);
    setCentralWidget(m_tabs);
    // 切页签：清掉不属于当前页的旧文本焦点，刷新编辑菜单/工具栏启用态、切换编辑器工具条并联动工具箱
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int) {
        if (m_lastTextTarget != nullptr) {
            QWidget* curPage = m_tabs->currentWidget();
            if (curPage == nullptr ||
                (m_lastTextTarget != curPage && !curPage->isAncestorOf(m_lastTextTarget))) {
                m_lastTextTarget.clear();
            }
        }
        updateEditMenuState();
        rebuildEditorToolBar();
        syncLdFbdMenu();   // LD 页挂上它自带的 LD/FBD 菜单，切走摘掉
        if (m_toolbox != nullptr)
            m_toolbox->SetActiveLanguage(currentPouLanguage());
        updateStatusIndicators();
        // 调试/在线监视切页签：向新可见页签补推一帧实时值。隐藏页每帧不刷
        // （onMonitorVars 的 applyLiveValues / pushLiveCanvasToTab 都跳过），
        // 不补推就会停在上一次可见时的旧值上。
        const QString curPou = currentPouName();
        if (!curPou.isEmpty()) {
            if (m_dbgMode == DbgMode::Sim && m_dbg != nullptr && m_dbg->Active()) {
                pushLiveValuesToTab(curPou, m_lastDbgNumeric, m_lastDbgText);
            } else if (m_monitorState && !m_lastMonNumeric.empty()) {
                pushLiveValuesToTab(curPou, m_lastMonNumeric, m_lastMonText);
            }
        }
        refreshSfcFlagsForCurrentTab();
        if (m_monitor != nullptr) m_monitor->InvalidateFrameCache();
    });
    connect(m_tabs, &QTabWidget::tabCloseRequested, this,
            [this](int index) { closeTabAt(index); });

    // ---- 菜单 ----
    m_menuBar = new QMenuBar(this);
    QMenu* fileMenu = m_menuBar->addMenu(tr("文件(&F)"));
    SetMenuIcon(fileMenu->addAction(tr("新建工程"), QKeySequence::New, this, &EditorWindow::newProject),
                "tb_new");
    SetMenuIcon(fileMenu->addAction(tr("打开工程(.ldproj)…"), QKeySequence::Open, this, &EditorWindow::openProject),
                "tb_open");
    m_recentMenu = fileMenu->addMenu(tr("最近打开的工程"));
    SetMenuIcon(m_recentMenu->menuAction(), "tb_open");
    rebuildRecentMenu();
    SetMenuIcon(fileMenu->addAction(tr("保存工程"), QKeySequence::Save, this, &EditorWindow::saveProject),
                "tb_save");
    SetMenuIcon(fileMenu->addAction(tr("另存为…"), QKeySequence::SaveAs, this, &EditorWindow::saveProjectAs),
                "tb_saveas");
    SetMenuIcon(fileMenu->addAction(tr("工程保护（口令加密）…"), this, &EditorWindow::configureProjectProtection),
                "lock");
    fileMenu->addSeparator();
    // IEC 61131-10（PLCopen TC6）：与 CODESYS/TwinCAT 交换 ST/IL/FBD POU、
    // 全局变量与任务。LD/SFC 是自有图形模型，导出/导入时明确点名跳过。
    SetMenuIcon(fileMenu->addAction(tr("导出 PLCopen XML…"), this, &EditorWindow::exportPlcOpenXml),
                "tb_export");
    SetMenuIcon(fileMenu->addAction(tr("导入 PLCopen XML…"), this, &EditorWindow::importPlcOpenXml),
                "tb_import");
    // Export the current graphic page (PNG/PDF): LD canvas grab / SFC/FBD
    // full-scene render - one shared "full-canvas" path (the PLCopen route
    // explicitly skips graphic languages; this is the only take-out channel,
    // and before this only --shot could render a full page).
    SetMenuIcon(fileMenu->addAction(tr("导出当前图形页…"), this,
                                    &EditorWindow::exportLadderImage),
                "tb_export");
    // Print (lightweight take on CODESYS File > Print): same full-canvas
    // render + pagination as export, with the sink being a QPrinter
    // (QPrintDialog picks the printer).
    SetMenuIcon(fileMenu->addAction(tr("打印当前图形页…"), QKeySequence::Print, this,
                                    &EditorWindow::printLadder),
                "tb_export");
    // CFC 逐页打印（P6）：CFC 的页是一等 item，逐页出图比整幅分幅更贴近实机
    SetMenuIcon(fileMenu->addAction(tr("打印 CFC 各页…"), this, &EditorWindow::printCfcPages),
                "tb_export");
    fileMenu->addSeparator();
    SetMenuIcon(fileMenu->addAction(tr("退出"), QKeySequence::Quit, this, &QWidget::close),
                "tb_exit");

    // 编辑：作用于当前页签编辑器（文本控件走内建命令，LD 页转发 MainControl）。
    // 不给文本页注册快捷键 —— 编辑器自身的 Ctrl+Z/X/C/V 继续生效，避免 Qt 歧义。
    // 画布（LD/FBD/SFC）不是文本控件，收不到内建命令，所以快捷键走
    // ApplicationShortcut：画布获得焦点时直接生效，文本页不受影响
    //（ApplicationShortcut 在输入框里也优先于 WidgetShortcut，故必须用
    //  Qt::WidgetWithChildrenShortcut 之外的手段 —— 见下面的条件判断）。
    QMenu* editMenu = m_menuBar->addMenu(tr("编辑(&E)"));
    m_actUndo = editMenu->addAction(tr("撤销") + QStringLiteral("\tCtrl+Z"), this,
                                    &EditorWindow::editUndo);
    m_actRedo = editMenu->addAction(tr("重做") + QStringLiteral("\tCtrl+Y"), this,
                                    &EditorWindow::editRedo);
    editMenu->addSeparator();
    m_actCut = editMenu->addAction(tr("剪切") + QStringLiteral("\tCtrl+X"), this,
                                   &EditorWindow::editCut);
    m_actCopy = editMenu->addAction(tr("复制") + QStringLiteral("\tCtrl+C"), this,
                                    &EditorWindow::editCopy);
    m_actPaste = editMenu->addAction(tr("粘贴") + QStringLiteral("\tCtrl+V"), this,
                                     &EditorWindow::editPaste);
    m_actDelete = editMenu->addAction(tr("删除") + QStringLiteral("\tDel"), this,
                                      &EditorWindow::editDelete);
    // 图标记 iconKey 属性（切主题随菜单栏一起刷新）；工具条复用这几个 action，
    // buildToolBars 里还会再设一遍同样的键
    SetMenuIcon(m_actUndo, "tb_undo");
    SetMenuIcon(m_actRedo, "tb_redo");
    SetMenuIcon(m_actCut, "tb_cut");
    SetMenuIcon(m_actCopy, "tb_copy");
    SetMenuIcon(m_actPaste, "tb_paste");
    SetMenuIcon(m_actDelete, "tb_delete");
    // 查找/替换 与 消息导航：这两组要**真的注册快捷键**（不像上面那几条只把键
    // 写在文本里显示）—— Ctrl+F/Ctrl+H/F4 没有任何控件自己吃掉，注册了才生效。
    editMenu->addSeparator();
    m_actFind = editMenu->addAction(tr("查找…"), this,
                                    [this] { showFindReplace(false); });
    m_actFind->setShortcut(QKeySequence::Find);          // Ctrl+F
    SetMenuIcon(m_actFind, "search");
    m_actFind->setStatusTip(tr("在当前页的文本里查找（ST / IL / 声明区源码视图）"));
    m_actReplace = editMenu->addAction(tr("替换…"), this,
                                       [this] { showFindReplace(true); });
    m_actReplace->setShortcut(QKeySequence::Replace);    // Ctrl+H
    SetMenuIcon(m_actReplace, "search");
    editMenu->addSeparator();
    {
        QAction* next = editMenu->addAction(tr("后一个消息"), this,
                                            [this] { stepMessage(false); });
        next->setShortcut(QKeySequence(Qt::Key_F4));
        SetMenuIcon(next, "msg_panel");
        next->setStatusTip(tr("跳到下一条可定位的诊断（环形；与双击消息同一通路）"));
        QAction* prev = editMenu->addAction(tr("前一个消息"), this,
                                            [this] { stepMessage(true); });
        prev->setShortcut(QKeySequence(Qt::SHIFT + Qt::Key_F4));
        SetMenuIcon(prev, "msg_panel");
    }
    // 画布页的快捷键：在 QApplication 上装 ShortcutOverride 事件过滤器，
    // 只在"当前页是画布且不在文本控件里"时吞掉 Ctrl 组合并转到 editXxx，
    // 其余一律 pass —— 文本页的内建 Ctrl+Z/X/C/V 完全不受影响。
    qApp->installEventFilter(this);
    // "粘贴"的启用态每次菜单弹出时重算（aboutToShow → updateEditMenuState，
    // 它会问 HasClipboard），所以不需要额外订阅 FbdEditor::clipboardChanged。
    connect(editMenu, &QMenu::aboutToShow, this, &EditorWindow::updateEditMenuState);

    // 视图：各停靠面板开关（buildDocks 里填充，保证关掉的面板有统一恢复入口）
    m_viewMenu = m_menuBar->addMenu(tr("视图(&V)"));
    // 视图缩放：作用于当前页签（梯形图画布 或 SFC 画布），也支持画布上 Ctrl+滚轮
    {
        QAction* zIn = m_viewMenu->addAction(tr("放大(&I)"));
        zIn->setShortcut(QKeySequence::ZoomIn);
        zIn->setStatusTip(tr("放大当前视图（Ctrl+= / 画布上 Ctrl+滚轮）"));
        SetMenuIcon(zIn, "tb_zoom_in");
        connect(zIn, &QAction::triggered, this, [this] { ZoomCurrentView(1.25); });
        QAction* zOut = m_viewMenu->addAction(tr("缩小(&O)"));
        zOut->setShortcut(QKeySequence::ZoomOut);
        zOut->setStatusTip(tr("缩小当前视图（Ctrl+- / 画布上 Ctrl+滚轮）"));
        SetMenuIcon(zOut, "tb_zoom_out");
        connect(zOut, &QAction::triggered, this, [this] { ZoomCurrentView(1.0 / 1.25); });
        QAction* zRst = m_viewMenu->addAction(tr("实际大小(&R)"));
        zRst->setShortcut(QKeySequence(QStringLiteral("Ctrl+0")));
        zRst->setStatusTip(tr("缩放回到 100%"));
        SetMenuIcon(zRst, "tb_zoom_reset");
        connect(zRst, &QAction::triggered, this, [this] { ZoomCurrentView(0.0); });
        m_viewMenu->addSeparator();
    }
    // 数值显示进制（十进制 / 16# / 2#）：监控表、调试监视表、LD/ST 芯片、
    // 设备管理器两页共用；进程级设置，落 QSettings
    AttachDisplayModeMenu(m_viewMenu,
                          [this](int radix) { applyDisplayRadix(radix); });
    m_viewMenu->addSeparator();

    QMenu* pouMenu = m_menuBar->addMenu(tr("工程(&P)"));
    SetMenuIcon(pouMenu->addAction(tr("新建 POU…"), QKeySequence(QStringLiteral("Ctrl+Shift+N")),
                                   this, &EditorWindow::addPou),
                "pou_new");
    QAction* globalsAct =
        pouMenu->addAction(tr("全局变量…"), this, &EditorWindow::editGlobals);
    globalsAct->setObjectName(QStringLiteral("ewGlobalsAct"));   // stable probe/test anchor (the visible text varies with language)
    SetMenuIcon(globalsAct, "globals");
    SetMenuIcon(pouMenu->addAction(tr("任务配置…"), this, &EditorWindow::editTasks),
                "taskcfg");
    SetMenuIcon(pouMenu->addAction(tr("EtherCAT 配置…"), this, &EditorWindow::etherCatConfig),
                "ethercat");
    SetMenuIcon(pouMenu->addAction(tr("库管理器…"), this, &EditorWindow::openLibraryManager),
                "library");
    SetMenuIcon(pouMenu->addAction(tr("网络组态（从站拓扑）…"), this,
                                   [this] { openNetTopologyTab(-1); }),
                "network");
    SetMenuIcon(pouMenu->addAction(tr("端口与协议…"), this, &EditorWindow::openNetworkConfig),
                "network");
    SetMenuIcon(pouMenu->addAction(tr("记忆区…"), this, &EditorWindow::openMemoryConfig),
                "memory");
    SetMenuIcon(pouMenu->addAction(tr("交叉引用表…"), this, [this] { openCrossRef(); }),
                "crossref");
    SetMenuIcon(pouMenu->addAction(tr("重构：重命名变量…"), this, [this] { openRenameVariable(); }),
                "crossref");
    SetMenuIcon(pouMenu->addAction(tr("静态分析与代码度量…"), this, &EditorWindow::openStaticAnalysis),
                "diag");
    SetMenuIcon(pouMenu->addAction(tr("PLC 单元测试管理器…"), this, &EditorWindow::openPlcTestManager),
                "run");
    SetMenuIcon(pouMenu->addAction(tr("版本控制 (Git)…"), this, &EditorWindow::openGitControl),
                "config");
    SetMenuIcon(pouMenu->addAction(tr("配置（CONFIGURATION）…"), this, &EditorWindow::openConfig),
                "config");

    // ---- 编译 ----
    // 此前只有"工具→语法检查"，编译是连接/下载时隐式发生的：想"只编一次看看"
    // 没有入口，诊断攒了一屏也无处清。
    // 检查程序从 F7 挪到 **F8**：F7 按 CODESYS 口径让给「强制值」（调试菜单，
    // 见 image 的 CODESYS 调试档：写入值 Ctrl+F7 / 强制值 F7 / 释放值 Alt+F7）。
    // 两个 QAction 抢同一个快捷键会被 Qt 判成 ambiguous，谁也不触发 —— 必须让位。
    m_compileMenu = m_menuBar->addMenu(tr("编译(&C)"));
    {
        QAction* checkAct = m_compileMenu->addAction(tr("检查程序"), this,
                                                     &EditorWindow::checkSyntax);
        checkAct->setShortcut(QKeySequence(Qt::Key_F8));
        checkAct->setStatusTip(tr("语法检查（全部 POU）(F8)"));
        SetMenuIcon(checkAct, "tb_check");
        QAction* buildAct = m_compileMenu->addAction(tr("编译"), this,
                                                    [this] { compileProject(false); });
        buildAct->setShortcut(QKeySequence(QStringLiteral("Ctrl+F11")));
        SetMenuIcon(buildAct, "tb_build");
        buildAct->setStatusTip(tr("全工程检查 + 重编梯形图的 IR 产物"
                                  "（下载与在线换入用的就是这份产物）"));
        QAction* rebuildAct = m_compileMenu->addAction(tr("重新编译"), this,
                                                      [this] { compileProject(true); });
        rebuildAct->setShortcut(QKeySequence(QStringLiteral("Ctrl+F12")));
        SetMenuIcon(rebuildAct, "tb_build");
        rebuildAct->setStatusTip(tr("先丢掉已有的 IR 产物，再整篇重编"
                                    "（本工程没有增量缓存，两者差别只在此）"));
        m_compileMenu->addSeparator();
        m_compileMenu->addAction(tr("清除"), this,
                                 [this] { clearMessages(false); })->setStatusTip(
            tr("清空消息面板"));
        m_compileMenu->addAction(tr("清除全部"), this,
                                 [this] { clearMessages(true); })->setStatusTip(
            tr("清空消息面板 + 撤掉各 ST 页的断点"));
    }

    // ---- 在线 ----
    // CODESYS 的"在线"档。这些命令后端一直都在，只是埋在设备管理器的某几页里，
    // 用户看不到"登录 / 下载 / 复位"这些动词。两条在线通路各自的入口分得很清：
    //   登录/退出/应用工程改动/复位/仿真 -> 本机运行时（EtherCatMonitor 的引擎）
    //   下载/在线修改                    -> 已连接的远程设备（LA1，设备管理器）
    //   Virtual PLC (current project)    -> launch a runtime child process (--fake), then the device path
    m_onlineMenu = m_menuBar->addMenu(tr("在线(&O)"));
    m_actLogin = m_onlineMenu->addAction(tr("登录到运行时"), this,
                                         &EditorWindow::onlineLogin);
    m_actLogin->setShortcut(QKeySequence(QStringLiteral("Alt+F8")));
    SetMenuIcon(m_actLogin, "tb_run");
    m_actLogin->setStatusTip(tr("装载当前工程并起扫描线程"
                                "（要一键连/断请用工具条的“连接运行”）"));
    m_actLogout = m_onlineMenu->addAction(tr("退出在线"), this,
                                          &EditorWindow::onlineLogout);
    m_actLogout->setShortcut(QKeySequence(QStringLiteral("Ctrl+F8")));
    SetMenuIcon(m_actLogout, "tb_stop");
    m_actLogout->setStatusTip(tr("停扫描线程 -> 全轴停止 -> 断开总线（幂等）"));
    m_onlineMenu->addSeparator();
    m_actDownload = m_onlineMenu->addAction(tr("下载"), this,
                                            [this] { onlineDownload(false); });
    SetMenuIcon(m_actDownload, "tb_download");
    m_actDownload->setStatusTip(tr("完整下载到已连接的设备：停机重装、清空强制表"));
    m_actOnlineChange = m_onlineMenu->addAction(tr("在线修改"), this,
                                                [this] { onlineDownload(true); });
    SetMenuIcon(m_actOnlineChange, "tb_download");
    m_actOnlineChange->setStatusTip(tr("在线换入到已连接的设备：不打断运行、保留强制，"
                                       "改了组态段会被拒绝"));
    m_actApplyChanges = m_onlineMenu->addAction(tr("应用工程改动"), this,
                                                &EditorWindow::onlineApplyChanges);
    SetMenuIcon(m_actApplyChanges, "tb_continue");
    m_actApplyChanges->setStatusTip(tr("把待下发的工程换入**本机运行时**"
                                       "（与状态栏控制行同一个动作）"));
    m_onlineMenu->addSeparator();
    {
        QAction* hot = m_onlineMenu->addAction(tr("热复位"), this,
                                               [this] { onlineReset(0); });
        QAction* cold = m_onlineMenu->addAction(tr("冷复位"), this,
                                                [this] { onlineReset(1); });
        QAction* init = m_onlineMenu->addAction(tr("初始值复位"), this,
                                                [this] { onlineReset(2); });
        hot->setStatusTip(tr("变量回到声明初值，RETAIN 变量保留现值"));
        cold->setStatusTip(tr("全部变量（含 RETAIN）回到初值，等同首次下载"));
        init->setStatusTip(tr("先撤掉全部强制，再热复位"
                              "（不撤强制的话初值马上又被强制值盖掉）"));
        for (QAction* a : { hot, cold, init }) SetMenuIcon(a, "tb_reset");
        m_actResets = { hot, cold, init };
    }
    m_onlineMenu->addSeparator();
    m_actSim = m_onlineMenu->addAction(tr("仿真"), this, &EditorWindow::toggleSimulation);
    m_actSim->setCheckable(true);
    m_actSim->setStatusTip(tr("模拟模式：不碰真实网卡，用虚拟从站跑。"
                              "运行时装载时就定了，换模式要先退出在线"));
    SetMenuIcon(m_actSim, "tb_monitor");
    m_onlineMenu->addSeparator();
    m_actVplc = m_onlineMenu->addAction(tr("虚拟 PLC（当前工程）"), this,
                                        &EditorWindow::toggleVirtualPlc);
    m_actVplc->setCheckable(true);
    m_actVplc->setStatusTip(tr("拉起 ladderRuntime.exe（--fake --io virtual）跑当前工程，"
                               "并经 LA1 连进设备管理器 —— 模拟现场、不碰真实硬件"));
    SetMenuIcon(m_actVplc, "device");
    m_onlineMenu->addSeparator();
    // 原"设备"菜单只有这一条，且下载/登录都在此处了，就并进来（少一档菜单，
    // 也让"设备管理器"出现在用户找它的那个位置）
    SetMenuIcon(m_onlineMenu->addAction(tr("设备管理器…"), this,
                                        &EditorWindow::openDeviceManager),
                "device");
    connect(m_onlineMenu, &QMenu::aboutToShow, this, &EditorWindow::updateOnlineMenuState);

    // ---- 调试 ----
    QMenu* dbgMenu = m_menuBar->addMenu(tr("调试(&D)"));
    // 启动 = 按面板里的"目标"走：本机仿真（内嵌 irvm）或设备远程调试（LA1）
    m_actStart = dbgMenu->addAction(tr("启动调试"), this,
                                    &EditorWindow::startDebugFromTarget);
    m_actContinue = dbgMenu->addAction(tr("继续"), this, &EditorWindow::debugContinue);
    m_actStep = dbgMenu->addAction(tr("单周期"), this, &EditorWindow::debugStepCycle);
    m_actStepLine = dbgMenu->addAction(tr("单行步进"), this, &EditorWindow::debugStepLine);
    m_actStop = dbgMenu->addAction(tr("停止调试"), this, &EditorWindow::stopDebug);
    SetMenuIcon(m_actStart, "tb_run");
    SetMenuIcon(m_actContinue, "tb_continue");
    SetMenuIcon(m_actStep, "tb_step");
    SetMenuIcon(m_actStepLine, "tb_step");
    SetMenuIcon(m_actStop, "tb_stop");
    m_actContinue->setShortcut(QKeySequence(Qt::Key_F5));
    m_actStep->setShortcut(QKeySequence(Qt::Key_F10));
    m_actStepLine->setShortcut(QKeySequence(Qt::Key_F11));
    m_actStop->setShortcut(QKeySequence("Shift+F5"));
    // 运行到光标：一次性断点 + 继续。与"打点再继续"的差别是"一次性"——不进
    // gutter 与断点表。ST/IL 页以光标行为准；画布上的等价物是各画布右键的
    // "单步到此"（同一套一次性表，见 stepToCanvasElement）。
    m_actRunToCursor = dbgMenu->addAction(tr("运行到光标"), this,
                                          &EditorWindow::runToCursorText);
    m_actRunToCursor->setShortcut(QKeySequence(QStringLiteral("Ctrl+F10")));
    m_actRunToCursor->setStatusTip(
        tr("从当前位置继续，停在当前光标行（一次性断点，不进断点表）"));
    SetMenuIcon(m_actRunToCursor, "m_bp");
    // Breakpoints: the model lives in the LD page widget; this window only forwards (insertLdElement
    // already carries the non-LD-page fallback tip). No F9 binding here -- on a canvas F9 is claimed
    // by the canvas itself via ShortcutOverride (toggle breakpoint); elsewhere it stays with the
    // toolbar's connect & run.
    dbgMenu->addSeparator();
    m_actBpToggle = dbgMenu->addAction(
        tr("切换断点"), this, [this] { insertLdElement(MNU_BREAKPOINT_TOGGLE); });
    SetMenuIcon(m_actBpToggle, "m_bp");
    m_actBpToggle->setStatusTip(tr("在当前元件/梯级上切换断点（画布上也可用 F9）"));
    m_actBpDisable = dbgMenu->addAction(
        tr("禁用/启用断点"), this, [this] { insertLdElement(MNU_BREAKPOINT_DISABLE); });
    SetMenuIcon(m_actBpDisable, "m_bp_off");
    m_actBpDisable->setStatusTip(tr("只对已打上断点的元件/梯级有效：仿真跳过但标记保留"));

    // ---- 在线值命令（CODESYS 的 写入值/强制值/释放值）----
    // 与 CODESYS 分工一致：先双击画布上的值设"准备值"，再用这两条把它下发 ——
    //   写入值(Ctrl+F7)：改一次，下一拍被程序/输入覆盖，**不带 F 标记**；
    //   强制值(F7)：冻结该格（程序与输入都写不进去），**带红色 F 标记**；
    //   释放值(Alt+F7)：撤掉全部强制，F 标记消失。
    dbgMenu->addSeparator();
    m_actWriteVal = dbgMenu->addAction(tr("写入值"), this,
                                       [this] { applyLdPrepared(false); });
    m_actWriteVal->setShortcut(QKeySequence(QStringLiteral("Ctrl+F7")));
    m_actWriteVal->setStatusTip(
        tr("把准备值写入一次：改这一格，下一拍就被程序/输入覆盖（无 F 标记）"));
    SetMenuIcon(m_actWriteVal, "tb_download");
    m_actForceVal = dbgMenu->addAction(tr("强制值"), this,
                                       [this] { applyLdPrepared(true); });
    m_actForceVal->setShortcut(QKeySequence(Qt::Key_F7));
    m_actForceVal->setStatusTip(
        tr("把准备值强制下去：冻结这一格直到释放（带红色 F 标记）"));
    SetMenuIcon(m_actForceVal, "release_force");
    m_actReleaseVal = dbgMenu->addAction(tr("释放值"), this,
                                         [this] { releaseLdForces(); });
    m_actReleaseVal->setShortcut(QKeySequence(QStringLiteral("Alt+F7")));
    m_actReleaseVal->setStatusTip(tr("释放当前运行时的全部强制，F 标记消失"));
    SetMenuIcon(m_actReleaseVal, "tb_reset");
    // ---- 在线对照的两条收口（F7 四色外圈的"接受 / 回退"）----
    // 外圈此前只有绘制，**没有任何入口**：LD 的 AcceptOnlineChanges 只被 --shot 探针调过。
    // 接受 = 把当前画布认作新基线（外圈清掉）；回退 = 退回进监视那一刻的基线。
    dbgMenu->addSeparator();
    m_actAcceptOnline = dbgMenu->addAction(tr("接受在线更改为新基线"), this,
                                           [this] { applyOnlineDiffChoice(true); });
    m_actAcceptOnline->setObjectName(QStringLiteral("ewAcceptOnlineAct"));
    m_actAcceptOnline->setStatusTip(
        tr("把画布现在这版认作基线，清掉新增/删除/更改的四色外圈"));
    m_actRejectOnline = dbgMenu->addAction(tr("回退到在线基线"), this,
                                           [this] { applyOnlineDiffChoice(false); });
    m_actRejectOnline->setObjectName(QStringLiteral("ewRejectOnlineAct"));
    m_actRejectOnline->setStatusTip(
        tr("丢掉本地还没下发的改动，把画布退回进入监视时那一刻的那版"));
    updateValueCmdState();

    // ---- 工具 ----
    // 语法检查搬去"编译"档了；这一档留主题与在线面板入口，末尾补"选项…"
    QMenu* toolMenu = m_menuBar->addMenu(tr("工具(&T)"));
    m_toolMenu = toolMenu;

    // 主题切换：SwitchTheme 写 QSettings 并热切换；调色板广播驱动标题栏
    // 图标 / 画布 / 行号栏自适配，语法高亮需手动重调（RetuneAll）
    QMenu* themeMenu = toolMenu->addMenu(tr("主题(&H)"));
    themeMenu->setIcon(AppIcons::Get(QStringLiteral("theme")));
    themeMenu->setProperty("iconKey", QStringLiteral("theme"));
    auto* themeGroup = new QActionGroup(themeMenu);
    QAction* darkAct = themeMenu->addAction(tr("深色(&D)"));
    QAction* lightAct = themeMenu->addAction(tr("浅色(&L)"));
    darkAct->setCheckable(true);
    lightAct->setCheckable(true);
    SetMenuIcon(darkAct, "theme_dark");
    SetMenuIcon(lightAct, "theme_light");
    themeGroup->addAction(darkAct);
    themeGroup->addAction(lightAct);
    darkAct->setChecked(ladderapp::CurrentTheme() == ladderapp::Theme::Dark);
    lightAct->setChecked(ladderapp::CurrentTheme() == ladderapp::Theme::Light);
    connect(darkAct, &QAction::triggered, this,
            [this] { applyTheme(ladderapp::Theme::Dark); });
    connect(lightAct, &QAction::triggered, this,
            [this] { applyTheme(ladderapp::Theme::Light); });
    toolMenu->addSeparator();
    QAction* ldDiffAct =
        toolMenu->addAction(tr("比较 POU…"), this, &EditorWindow::showLdDiff);
    // Stable, text-independent probe/test anchor (caption is translated).
    ldDiffAct->setObjectName(QStringLiteral("ewLdDiffAct"));
    SetMenuIcon(ldDiffAct, "tb_window");
    ldDiffAct->setStatusTip(tr("把当前 POU 与另一个 LD/SFC POU 逐元素对照"));
    QAction* prjDiffAct =
        toolMenu->addAction(tr("比较工程…"), this, &EditorWindow::showProjectDiff);
    prjDiffAct->setObjectName(QStringLiteral("ewProjectDiffAct"));
    SetMenuIcon(prjDiffAct, "tb_window");
    prjDiffAct->setStatusTip(tr("选两个 .ldproj，逐 POU 对照差异"));
    toolMenu->addSeparator();
    // CFC 的"语言模型查看器"：把当前 CFC POU 物化出来的 ST 文本显示出来。
    // 对应 CODESYS 的 ViewLanguageModelCommand —— 它是 CFC 唯一的可读物证
    // （引脚表达式、隐式变量、{attribute 'hide'}、发射序都在里面）。
    QAction* cfcStAct =
        toolMenu->addAction(tr("查看生成的 ST（CFC）…"), this, &EditorWindow::showCfcGeneratedSt);
    cfcStAct->setObjectName(QStringLiteral("ewCfcStAct"));
    SetMenuIcon(cfcStAct, "cfc");
    cfcStAct->setStatusTip(tr("把当前 CFC POU 物化出来的 ST 文本显示出来（排错 / 对齐 CODESYS）"));
    toolMenu->addSeparator();
    QAction* optionsAct =
        toolMenu->addAction(tr("选项…"), this, &EditorWindow::showOptions);
    // Stable, text-independent anchor for probes/tests: the caption is
    // translated (en "Options…"), so lookups must not match on text.
    optionsAct->setObjectName(QStringLiteral("ewOptionsAct"));
    SetMenuIcon(optionsAct, "config");

    // ---- 窗口 ----
    // 此前完全没有这一档：切页签只能点标签、停靠布局关一次软件就全复位。
    m_windowMenu = m_menuBar->addMenu(tr("窗口(&W)"));
    {
        QAction* next = m_windowMenu->addAction(tr("下一个编辑器"), this,
                                                [this] { nextEditor(false); });
        next->setShortcut(QKeySequence(QStringLiteral("Ctrl+F6")));
        SetMenuIcon(next, "tb_window");
        QAction* prev = m_windowMenu->addAction(tr("上一个编辑器"), this,
                                                [this] { nextEditor(true); });
        prev->setShortcut(QKeySequence(QStringLiteral("Ctrl+Shift+F6")));
        SetMenuIcon(prev, "tb_window");
        m_windowMenu->addAction(tr("关闭所有编辑器"), this,
                                &EditorWindow::closeAllEditors);
        m_windowMenu->addSeparator();
        QAction* rst = m_windowMenu->addAction(tr("重置窗口布局"), this, [this] {
            applyDefaultLayout();
            statusBar()->showMessage(tr("已恢复默认停靠布局"), 4000);
        });
        SetMenuIcon(rst, "tb_window");
        rst->setStatusTip(tr("回到默认排布：左设备树 / 底消息+调试 / 右工具箱+指令测试"));
        m_windowListSep = m_windowMenu->addSeparator();
    }
    connect(m_windowMenu, &QMenu::aboutToShow, this, &EditorWindow::rebuildWindowMenu);

    QMenu* helpMenu = m_menuBar->addMenu(tr("帮助(&H)"));
    SetMenuIcon(helpMenu->addAction(tr("帮助手册与指令参考…"), QKeySequence::HelpContents,
                                    this, &EditorWindow::openHelpManual),
                "help_about");
    helpMenu->addSeparator();
    SetMenuIcon(helpMenu->addAction(tr("关于 LadderApp…"), this, &EditorWindow::showAbout),
                "help_about");

    // ---- 停靠区 ----
    buildDocks();

    // ---- 工具栏（CODESYS 风格：标准 + 编辑器专用）----
    // 放在最后建：编辑/调试命令复用菜单 action，停靠区的在线监控开关也已就位
    buildToolBars();

    // 状态栏
    m_pathLabel = new QLabel(this);
    m_posLabel = new QLabel(this);
    m_posLabel->setObjectName(QStringLiteral("statusPosLabel"));
    m_posLabel->setVisible(false);
    m_zoomBtn = new QToolButton(this);
    m_zoomBtn->setObjectName(QStringLiteral("statusZoomBtn"));
    m_zoomBtn->setAutoRaise(true);
    m_zoomBtn->setPopupMode(QToolButton::MenuButtonPopup);
    m_zoomBtn->setText(QStringLiteral("100%"));
    m_zoomBtn->setToolTip(tr("点击恢复 100%，下拉选择缩放比例 (Ctrl+0)"));
    {
        auto* zm = new QMenu(m_zoomBtn);
        for (int pct : {50, 75, 100, 125, 150, 200}) {
            zm->addAction(QStringLiteral("%1%").arg(pct), this, [this, pct] {
                SetCurrentViewZoom(pct / 100.0);
            });
        }
        m_zoomBtn->setMenu(zm);
    }
    connect(m_zoomBtn, &QToolButton::clicked, this, [this] { ZoomCurrentView(0.0); });
    m_zoomBtn->setVisible(false);
    m_stateLabel = new QLabel(this);
    m_devLabel = new QLabel(this);
    m_devLabel->setObjectName(QStringLiteral("hintLabel"));
    statusBar()->addWidget(m_pathLabel);
    statusBar()->addPermanentWidget(m_posLabel);
    statusBar()->addPermanentWidget(m_zoomBtn);
    statusBar()->addPermanentWidget(m_devLabel);
    statusBar()->addPermanentWidget(m_stateLabel);
    onDeviceConnectionChanged(false, QString());
    updateStatusIndicators();

    // 工程管理器
    connect(m_explorer, &ProjectExplorer::pouActivated,
            this, &EditorWindow::openPouTab);
    connect(m_explorer, &ProjectExplorer::addPouRequested,
            this, &EditorWindow::addPou);
    connect(m_explorer, &ProjectExplorer::addPouInFolderRequested,
            this, &EditorWindow::addPouInFolder);
    connect(m_explorer, &ProjectExplorer::addFolderRequested,
            this, &EditorWindow::addPouFolder);
    connect(m_explorer, &ProjectExplorer::renameFolderRequested,
            this, &EditorWindow::renamePouFolder);
    connect(m_explorer, &ProjectExplorer::deleteFolderRequested,
            this, &EditorWindow::deletePouFolder);
    connect(m_explorer, &ProjectExplorer::movePouRequested,
            this, &EditorWindow::movePouToFolder);
    connect(m_explorer, &ProjectExplorer::moveFolderRequested,
            this, &EditorWindow::movePouFolder);
    connect(m_explorer, &ProjectExplorer::deletePouRequested,
            this, &EditorWindow::deletePou);
    connect(m_explorer, &ProjectExplorer::renamePouRequested,
            this, &EditorWindow::renamePou);
    connect(m_explorer, &ProjectExplorer::addMemberRequested,
            this, &EditorWindow::addMember);
    connect(m_explorer, &ProjectExplorer::renameMemberRequested,
            this, &EditorWindow::renameMember);
    connect(m_explorer, &ProjectExplorer::deleteMemberRequested,
            this, &EditorWindow::deleteMember);
    connect(m_explorer, &ProjectExplorer::memberActivated,
            this, &EditorWindow::openMemberTab);
    connect(m_explorer, &ProjectExplorer::globalsRequested,
            this, &EditorWindow::editGlobals);
    connect(m_explorer, &ProjectExplorer::tasksRequested,
            this, &EditorWindow::editTasks);
    connect(m_explorer, &ProjectExplorer::typesRequested,
            this, &EditorWindow::openTypes);
    connect(m_explorer, &ProjectExplorer::configRequested,
            this, &EditorWindow::openConfig);
    connect(m_explorer, &ProjectExplorer::libraryRequested,
            this, &EditorWindow::openLibraryManager);
    connect(m_explorer, &ProjectExplorer::netTopologyRequested,
            this, &EditorWindow::openNetTopologyTab);
    connect(m_explorer, &ProjectExplorer::netPortsRequested,
            this, &EditorWindow::openNetworkConfig);
    connect(m_explorer, &ProjectExplorer::ethercatRequested,
            this, &EditorWindow::etherCatConfig);
    connect(m_explorer, &ProjectExplorer::motionRequested,
            this, &EditorWindow::openMotionTab);
    connect(m_explorer, &ProjectExplorer::retainRequested,
            this, &EditorWindow::openRetainTab);
    connect(m_explorer, &ProjectExplorer::symbolsRequested,
            this, &EditorWindow::openSymbolsTab);
    connect(m_explorer, &ProjectExplorer::alarmsRequested,
            this, &EditorWindow::openAlarmsTab);
    // 共享文本列表对象：直接从树上打开那一份（组按引用共享，不需要先进报警配置页）。
    connect(m_explorer, &ProjectExplorer::alarmTextListRequested, this,
            [this](const QString& name) {
                int at = -1;
                for (std::size_t i = 0; i < m_doc.alarms.textLists.size(); ++i) {
                    if (QString::fromStdString(m_doc.alarms.textLists[i].name)
                            .compare(name, Qt::CaseInsensitive) == 0) {
                        at = static_cast<int>(i);
                        break;
                    }
                }
                if (at < 0) return;
                QStringList alarms;
                for (const auto& a : m_doc.alarms.FlatAlarms())
                    alarms << QString::fromStdString(a.name);
                AlarmTextListDialog dlg(tr("共享对象"), m_doc.alarms.textLists[at].list,
                                        alarms, this, name);
                if (dlg.exec() != QDialog::Accepted) return;
                if (dlg.ObjectName().isEmpty()) {
                    // 共享对象不能"改成内嵌"：那会把引用它的组都断掉，语义太隐晦。
                    QMessageBox::warning(
                        this, tr("共享文本列表"),
                        tr("共享对象的对象名不能清空。要改回组内嵌，请在报警配置页"
                           "把该组的文本列表选回「（内嵌）」。"));
                    return;
                }
                std::string why;
                if (!ladderapp::ValidateAlarmTextList(dlg.TextList(), why)) {
                    QMessageBox::warning(this, tr("共享文本列表"),
                                         tr("未写入：%1").arg(QString::fromStdString(why)));
                    return;
                }
                m_doc.alarms.textLists[std::size_t(at)].list = dlg.TextList();
                setDirty(true);
                if (m_explorer != nullptr) m_explorer->Rebuild(m_doc);
            });
    connect(m_explorer, &ProjectExplorer::recipesRequested,
            this, &EditorWindow::openRecipesTab);
    connect(m_explorer, &ProjectExplorer::visualizationRequested,
            this, &EditorWindow::openVisualizationTab);
    connect(m_explorer, &ProjectExplorer::traceRequested,
            this, &EditorWindow::showTrace);
    connect(m_explorer, &ProjectExplorer::diagnosticsRequested,
            this, &EditorWindow::showDiagnostics);
    connect(m_explorer, &ProjectExplorer::resourceUsageRequested,
            this, &EditorWindow::showResourceUsage);
    connect(m_explorer, &ProjectExplorer::hsioRequested,
            this, &EditorWindow::openLocalHsioTab);
    connect(m_explorer, &ProjectExplorer::deviceRequested,
            this, &EditorWindow::openDeviceManager);
    connect(m_explorer, &ProjectExplorer::renameDeviceRequested,
            this, &EditorWindow::renameDevice);
    connect(m_explorer, &ProjectExplorer::devicePropertiesRequested,
            this, &EditorWindow::showDeviceProperties);
    connect(m_explorer, &ProjectExplorer::replaceDeviceRequested,
            this, &EditorWindow::replaceDevice);
    connect(m_explorer, &ProjectExplorer::addDeviceRequested,
            this, &EditorWindow::addDevice);
    connect(m_explorer, &ProjectExplorer::removeDeviceRequested,
            this, &EditorWindow::removeDevice);
    connect(m_explorer, &ProjectExplorer::setActiveDeviceRequested,
            this, &EditorWindow::setActiveDevice);
    connect(m_explorer, &ProjectExplorer::deviceRepositoryRequested,
            this, &EditorWindow::showDeviceRepository);
    connect(m_explorer, &ProjectExplorer::scanDevicesRequested,
            this, &EditorWindow::scanDevices);
    connect(m_explorer, &ProjectExplorer::addApplicationRequested,
            this, &EditorWindow::addApplication);
    connect(m_explorer, &ProjectExplorer::removeApplicationRequested,
            this, &EditorWindow::removeApplication);
    connect(m_explorer, &ProjectExplorer::renameApplicationRequested,
            this, &EditorWindow::renameApplication);
    connect(m_explorer, &ProjectExplorer::setActiveApplicationRequested,
            this, &EditorWindow::setActiveApplication);

    // 工具箱：双击条目按语言路由插入
    connect(m_toolbox, &ToolboxWidget::insertRequested,
            this, &EditorWindow::insertFromToolbox);

    // 记录最近获得焦点的文本控件：编辑菜单弹出后焦点已离开编辑器，
    // 只能靠记录回查（页签关闭时 QPointer 自动置空，不会悬空）。
    // 焦点切回图形画布（LD/FBD/SFC/CFC）时必须清空，防止常驻搜索框/监视表达式框
    // 长期劫持画布的 Ctrl+Z / 复制粘贴。
    connect(qApp, &QApplication::focusChanged, this,
            [this](QWidget*, QWidget* now) {
                if (QWidget* t = TextTargetAt(now)) {
                    m_lastTextTarget = t;
                } else if (now != nullptr && !qobject_cast<QMenu*>(now) &&
                           !qobject_cast<QMenuBar*>(now)) {
                    // 焦点落入非菜单/非文本控件（如画布/视图）时清除陈旧文本焦点
                    for (QWidget* p = now; p != nullptr; p = p->parentWidget()) {
                        if (qobject_cast<MainControl*>(p) ||
                            qobject_cast<FbdEditor*>(p) ||
                            qobject_cast<SfcEditor*>(p) ||
                            qobject_cast<CfcEditor*>(p)) {
                            m_lastTextTarget.clear();
                            break;
                        }
                    }
                }
            });

    // 资源使用表页签：切到它时按当前文档刷新
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int) {
        if (m_resPage != nullptr && m_tabs->currentWidget() == m_resPage)
            refreshResourceTab();
        // 保持变量 / 符号清单也是从文档现算的视图：切回前台时按最新声明重算。
        // 保持变量页只回写"用户在本页动过的行"（见 RetainVarsDialog::ApplyTo），
        // 所以重载不会把别的页签刚做的保持改动丢掉。
        if (m_retainW != nullptr && m_tabs->currentWidget() == m_retainPage)
            m_retainW->Reload(m_doc);
        if (m_symbolsW != nullptr && m_tabs->currentWidget() == m_symbolsPage)
            m_symbolsW->Reload(m_doc);
        // 网络组态页的引用徽标（该从站被哪些轴/IO 位引用）按最新文档重算；
        // 有未应用的编辑时不重载 —— 那会把草稿里的从站链路按文档改回去。
        if (m_netTopoW != nullptr && m_tabs->currentWidget() == m_netTopoPage &&
            !m_netTopoDirty)
            m_netTopoW->Reload(m_doc);
        pushForceMarks();
    });

    // 配置页签（任务/全局变量）编辑后合并刷新设备树（节流，避免逐字符重建）
    m_cfgTimer.setInterval(400);
    m_cfgTimer.setSingleShot(true);
    connect(&m_cfgTimer, &QTimer::timeout, this, [this] {
        m_explorer->Rebuild(m_doc);
    });

    // 消息双击 / F4 定位：定位逻辑收在 locateDiagnostic()（设备诊断页双击复用
    // 同一出口，见 openDeviceManager 里的 connect）
    connect(m_msgs, &MessagePanel::jumpRequested, this,
            &EditorWindow::locateDiagnostic);

    // 调试会话信号
    connect(m_dbg, &StDebugger::paused, this, &EditorWindow::onDebugPaused);
    connect(m_dbg, &StDebugger::cycleFinished, this, &EditorWindow::onDebugCycleFinished);

    // Free-run driver for local simulation. The 30ms tick only paces UI refresh; scan ticks are
    // caught up to the wall clock in debugRunTick (interpreter clock 1ms/tick), decoupling speed from refresh rate.
    m_dbgRunTimer.setInterval(30);
    connect(&m_dbgRunTimer, &QTimer::timeout, this, &EditorWindow::debugRunTick);

    // ST 支持刷新 debounce（补全词表/ST_CALL 目录）。单发是 debounce 的语义
    // 本体：start() 重置计时，缺 setSingleShot 会退化成 300ms 常驻轮询，
    // 每次触发都全量重编 FB/FUNCTION 与各 LD POU 的 IR。
    m_stRefreshTimer.setSingleShot(true);
    connect(&m_stRefreshTimer, &QTimer::timeout, this, &EditorWindow::refreshStSupport);

    // 启动时不带任何工程：不预建 POU、不开页签，界面停在"未打开工程"状态。
    // 默认 Main 梯形图程序只在"新建工程"（newProject）时才生成。

    // 梯形图内容轮询（覆盖内嵌菜单新建/打开/编辑等全部路径）
    connect(&m_pollTimer, &QTimer::timeout, this, &EditorWindow::pollLadder);
    m_pollTimer.start(500);

    updateDebugUi();
    updateTitleBar();
    updateOnlineMenuState();

    // 停靠布局：回位到上次关闭时的排布（默认开，可在 工具→选项 里关掉）。
    // 必须在所有 dock/toolbar 都建好之后调 —— restoreState 认不到 objectName 时
    // 只会把它们丢回默认位置且不留任何提示，那种"半恢复"比不恢复更难查。
    // 自动化/截图模式或非 Standalone 宿主模式跳过：那几条通路要的是可复现的排布。
    if (!sQuiet_ && !m_hostOpts.skipLayoutRestore &&
        m_hostOpts.hostMode == ladderapp::EditorHostMode::Standalone) {
        restoreWindowLayout();
    }

    // 无边框壳仅在 Standalone 模式启用；Owned/Embedded 模式下交由宿主或原生窗口托管。
    if (m_hostOpts.hostMode == ladderapp::EditorHostMode::Standalone) {
        if (FramelessTitleBar* bar = FramelessShell::InstallMainWindow(this, m_menuBar))
            connect(bar, &FramelessTitleBar::iconClicked, this, &EditorWindow::showAbout);
    } else {
        setMenuBar(m_menuBar);
    }

    applyHostViewConfig();
}

// 子控件析构时会往回发信号：BasicInstrPanel 的析构里 stopSimulation() 会 emit
// varsUpdated。那时本窗口已经在析构、m_pouTabs 里的编辑器正被逐个销毁，
// onMonitorVars 再去 qobject_cast + 写运行值就是访问半死对象（Qt 会 assert
// "class destructor may have already run" 直接打断）。把这几条"运行值"通路
// 先断开，再让 QMainWindow 基类去拆子控件。
// 这不是本次改造新引入的：老 onMonitorVars 同样遍历 m_pouTabs，只是原来
// qobject_cast 落空就 continue，撞上的时机没暴露出来。
EditorWindow::~EditorWindow()
{
    // 先摘掉"以本窗口为接收者"的全部连接，再让子对象开始析构。
    // 子对象的析构发生在 ~QWidget 的 deleteChildren 阶段：晚于本函数体，早于
    // ~QObject 的自动断连。QGraphicsScene::~QGraphicsScene 会走 clear() →
    // removeItemHelper → **emit selectionChanged()**，而这条信号正挂在本窗口的
    // updateStatusIndicators 上（connectEditorSignals / FBD/SFC/CFC 分支）。此时
    // 派生类析构已经跑完：Debug 版报 qt_assert_x "Called object is not of the
    // correct type"，Release 版在槽里读已释放的 m_tabs，崩在
    // QStackedLayout::currentWidget。实测栈：
    //   ~EditorWindow → ~QTabWidget → ~FbdEditor → ~FbdScene → clear() → 槽。
    // 注意 Qt 的 disconnect 不接受 sender=nullptr 的通配（直接 warning + false），
    // 所以按"每个子对象 → 本窗口"逐个断；收尾阶段没有槽该再跑，全断最省事。
    for (QObject* child : findChildren<QObject*>())
        disconnect(child, nullptr, this, nullptr);
    if (m_ldListenerId >= 0)
        ladderapp::EditorSettings::RemoveListener(m_ldListenerId);
    if (m_biPanel != nullptr) disconnect(m_biPanel, nullptr, this, nullptr);
    if (m_monitor != nullptr) disconnect(m_monitor, nullptr, this, nullptr);
    // 批BR：先把"梯形图自带菜单"从菜单栏摘掉，再让子对象开始析构。
    // syncLdFbdMenu 给 MainControl::destroyed 挂的那条 lambda 在关窗时仍会被调用
    //（Qt 的自动断连发生在 ~QObject 里，与子对象删除的先后不可依赖），那时它抓着的
    // QAction 与 QMenu 可能已经随着菜单/页面一起销毁 —— 判据是 m_ldFbdMenuAct == act，
    // 所以这里先摘干净并置空，那条 lambda 就自然落空（等价于把摘除做成幂等动作）。
    // 触发场景实测：--devdbg 收尾停在 LD 页时退出即崩在 MainControl::~MainControl。
#ifdef LADDER_ENABLE_AI
    if (m_aiHost != nullptr) {
        m_aiHost->setHostToolEngine(nullptr);
        m_aiHost->shutdown();
    }
#endif
    if (m_menuBar != nullptr && m_ldFbdMenuAct != nullptr) {
        m_menuBar->removeAction(m_ldFbdMenuAct);
        m_ldFbdMenuAct = nullptr;
    }
    // 批DN：窗口析构时清零全部指向本实例的 ladder.dll 静态钩子，避免多窗口或自测中
    // 后续独立 MainControl 回调到已释放的 EditorWindow*（0xc0000409）。
    SetOperandCheckCallback(nullptr, nullptr);
    SetOperandWordsCallback(nullptr, nullptr);
    SetOperandTableCallback(nullptr, nullptr);
    EditorServices::SetOpenPouSourceHook(nullptr, nullptr);
    EditorServices::SetMonitorValueHook(nullptr, nullptr);
    EditorServices::SetElementStepToHook(nullptr, nullptr);
    EditorServices::SetElementOnlineActionHook(nullptr, nullptr);
    EditorServices::SetClipboardHooks(nullptr, nullptr, nullptr, nullptr);
    EditorServices::SetElementSymbolActionHook(nullptr, nullptr);
    EditorServices::SetBreakpointChangedHook(nullptr, nullptr);
}

//-----------------------------------------------------------------------------
// LD 画布配色推送（选项→编辑器→梯形图；ladder.dll 够不着设置中枢，宿主代推）
//-----------------------------------------------------------------------------
void EditorWindow::ApplyLdCanvasSettings(ladderapp::Theme t)
{
    using namespace ladderapp::EditorSettings::Canvas;
    const auto ld = [&](int role) { return Color(Ld, role, t); };
    const auto builtin = [&](bool dark, const QColor& d, const QColor& l) {
        return dark ? d : l;
    };
    const bool dark = t == ladderapp::Theme::Dark;

    // 完整方案：开放项 ← 画布组设置；未开放项 ← draw.cpp 内置方案同值
    //（两处默认值必须保持一致，见 kLdRoles 的注释）
    SyntaxHighlightingColours s{};
    s.bg         = ld(LdBg);
    s.def        = ld(LdDef);
    s.selected   = ld(LdSelected);
    s.op         = builtin(dark, QColor(255, 166, 90), QColor(255, 150, 90));
    s.punct      = builtin(dark, QColor(190, 190, 190), QColor(0, 0, 0));
    s.lit        = ld(LdLit);
    s.name       = ld(LdName);
    s.rungNum    = ld(LdRungNum);
    s.comment    = ld(LdComment);
    s.bus        = ld(LdBus);
    s.simBg      = builtin(dark, QColor(24, 24, 24), QColor(255, 255, 255));
    s.simRungNum = builtin(dark, QColor(150, 150, 150), QColor(130, 130, 130));
    s.simOff     = ld(LdSimOff);
    s.simOn      = ld(LdSimOn);
    s.simBusLeft = builtin(dark, QColor(86, 156, 255), QColor(0, 0, 255));
    s.simBusRight = builtin(dark, QColor(160, 200, 255), QColor(150, 150, 255));
    s.boxFill    = ld(LdBoxFill);
    s.boxBorder  = ld(LdBoxBorder);
    s.slotFill   = builtin(dark, QColor(24, 24, 24), QColor(255, 255, 255));
    s.chipBg     = ld(LdChipBg);
    s.chipText   = ld(LdChipText);
    s.errText    = ladderapp::EditorSettings::TokenColor(ladderapp::TokenRole::Error, t);
    // 得电蓝底上的标记墨色（P/N、取反斜线）：暗色主题的得电蓝是亮天蓝，黑墨
    // 压上去读不出来，那一档要白墨。默认值与 draw.cpp 的内置兜底保持一致。
    s.simMark    = builtin(dark, QColor(255, 255, 255), QColor(0, 0, 0));

    DrawWidget::SetDefaultSyntaxColours(s);   // 之后新建的画布继承这一份
    for (DrawWidget* dw : findChildren<DrawWidget*>())
        dw->ApplyHighlightColours(s);         // 已存在的画布热更新
}

//-----------------------------------------------------------------------------
// LD 编辑风格推送（选项→编辑器→梯形图；同配色一条链，经 EditorSettings 监听器）
//-----------------------------------------------------------------------------
void EditorWindow::ApplyLdCursorStyle()
{
    EditorServices::SetLdCursorStyle(
        ladderapp::EditorSettings::LdCodesysStyle());
    // 风格只影响绘制层（占位符渲染/插入点刻线）：作废内容版本并立即重绘
    for (DrawWidget* dw : findChildren<DrawWidget*>())
        dw->update();
}

//-----------------------------------------------------------------------------
// "操作数尺寸"改过（工具→选项→编辑器 → OperandSizesDialog 确定）。
// 库侧 LdSetOperandSizes 已落盘并改了进程级内存态；度量不在
// RungFingerprint 里，只作废指纹画布仍按旧格子排版，必须整幅重算 ——
// update() 会经 MarkContentDirty 清指纹/显示矩阵/实参方块登记表并立刻调度重绘。
//-----------------------------------------------------------------------------
void EditorWindow::ApplyLdOperandSizes()
{
    for (DrawWidget* dw : findChildren<DrawWidget*>())
        dw->update();
}

//-----------------------------------------------------------------------------
// 页签关闭（页签 X 按钮与 窗口→关闭所有编辑器 共用同一条路径）
//-----------------------------------------------------------------------------
void EditorWindow::closeTabAt(int index)
{
    if (m_devicePage != nullptr && m_tabs->widget(index) == m_devicePage) {
        closeDeviceTab();   // 关闭页签会销毁设备管理器（连接随之断开）
        return;
    }
    if (m_typesPage != nullptr && m_tabs->widget(index) == m_typesPage) {
        // 关页签前把源码同步回文档（同 POU 页签语义：关视图不丢内容）
        if (m_typesEditor != nullptr)
            m_doc.stTypes = m_typesEditor->toPlainText().toStdString();
        closeTypesTab();
        return;
    }
    if (m_configPage != nullptr && m_tabs->widget(index) == m_configPage) {
        if (m_configEditor != nullptr)
            m_doc.configText = m_configEditor->toPlainText().toStdString();
        closeConfigTab();
        return;
    }
    if (m_resPage != nullptr && m_tabs->widget(index) == m_resPage) {
        closeResourceTab();
        return;
    }
    if (m_crossRefPage != nullptr && m_tabs->widget(index) == m_crossRefPage) {
        closeCrossRefTab();
        return;
    }
    if (m_globalsPage != nullptr && m_tabs->widget(index) == m_globalsPage) {
        closeGlobalsTab();
        return;
    }
    if (m_tasksPage != nullptr && m_tabs->widget(index) == m_tasksPage) {
        closeTasksTab();
        return;
    }
    if (m_ecPage != nullptr && m_tabs->widget(index) == m_ecPage) {
        closeEtherCatTab();
        return;
    }
    if (m_motionPage != nullptr && m_tabs->widget(index) == m_motionPage) {
        closeMotionTab();
        return;
    }
    if (m_netTopoPage != nullptr && m_tabs->widget(index) == m_netTopoPage) {
        closeNetTopologyTab();
        return;
    }
    if (m_retainPage != nullptr && m_tabs->widget(index) == m_retainPage) {
        closeRetainTab();
        return;
    }
    if (m_symbolsPage != nullptr && m_tabs->widget(index) == m_symbolsPage) {
        closeSymbolsTab();
        return;
    }
    if (m_alarmsPage != nullptr && m_tabs->widget(index) == m_alarmsPage) {
        closeAlarmsTab();
        return;
    }
    if (m_recipesPage != nullptr && m_tabs->widget(index) == m_recipesPage) {
        closeRecipesTab();
        return;
    }
    if (m_visuPage != nullptr && m_tabs->widget(index) == m_visuPage) {
        closeVisualizationTab();
        return;
    }
    if (m_hsioPage != nullptr && m_tabs->widget(index) == m_hsioPage) {
        closeHsioTab();
        return;
    }
    for (const auto& [name, tab] : m_pouTabs) {
        if (tab.page == m_tabs->widget(index)) {
            closePouTab(name, false);
            return;
        }
    }
}

//-----------------------------------------------------------------------------
// 编译菜单
//-----------------------------------------------------------------------------
void EditorWindow::compileProject(bool rebuild)
{
    if (rebuild) {
        // 本工程没有增量缓存：不主动丢掉已有产物，"重新编译"就与"编译"完全等价，
        // 那就不该摆两个菜单项骗人。清掉 LD 的 ir 之后，recompileLdIr 只能从头算。
        for (auto& pou : m_doc.pous)
            if (pou.language == ladderapp::PouLanguage::Ld) pou.ir = ladderapp::IrProgram();
    }
    checkSyntax();          // 它自己会先 syncEditorsToDoc + 清空消息面板
    const bool irOk = recompileLdIr(false);
    const int errN = m_msgs->CountBySeverity(MessagePanel::Error);
    const int warnN = m_msgs->CountBySeverity(MessagePanel::Warning);
    const bool ok = errN == 0 && irOk;
    m_msgs->AddMessage(ok ? MessagePanel::Info : MessagePanel::Error,
                       ok ? tr("编译通过：%1 个 POU，%2 条警告")
                             .arg(int(m_doc.pous.size())).arg(warnN)
                          : tr("编译失败：%1 条错误（逐条诊断见上方）").arg(errN));
    statusBar()->showMessage(ok ? tr("编译通过") : tr("编译失败"), 5000);
    updateOnlineMenuState();   // 产物新了，"下载/应用工程改动"的可用性跟着变
}

void EditorWindow::clearAllBreakpoints()
{
    for (const auto& [name, tab] : m_pouTabs) {
        (void)name;
        if (auto* sp = qobject_cast<StPouEditor*>(tab.editor)) {
            if (sp->Body() != nullptr) sp->Body()->ClearBreakpoints();
        } else if (auto* se = qobject_cast<StEditor*>(tab.editor)) {
            se->ClearBreakpoints();
        } else if (auto* fe = qobject_cast<FbdEditor*>(tab.editor)) {
            // canvas marks: now that element breakpoints are sent to the device too, "clear all"
            // must take them or the device keeps stopping at marks the table no longer shows
            fe->ClearBreakpoints();
        } else if (auto* sfe = qobject_cast<SfcEditor*>(tab.editor)) {
            sfe->ClearBreakpoints();
        } else if (auto* ce = qobject_cast<CfcEditor*>(tab.editor)) {
            ce->ClearBreakpoints();
        } else if (auto* mc = qobject_cast<MainControl*>(tab.editor)) {
            // 批BO 补漏（--devdbg 实测出来的）：LD 的断点两级都要清（元件级 + 梯级级）
            if (Circuit* c = mc->GetCircuit()) {
                c->ClearAllElementBreakpoints();
                c->ClearAllRungBreakpoints();
            }
            for (DrawWidget* dw : mc->findChildren<DrawWidget*>()) dw->update();
        }
        // IlEditor 当前无独立持久断点状态（仅轻量文本编辑与运行到光标）
    }
    collectBreakpoints();   // 本机会话（若在跑）同步换表
    if (m_dbgMode == DbgMode::Remote) sendBreakpointsToDevice();
    else refreshBreakpointList();
}

void EditorWindow::clearMessages(bool all)
{
    if (m_msgs != nullptr) m_msgs->Clear();
    if (all) clearAllBreakpoints();
    statusBar()->showMessage(all ? tr("已清空消息与断点") : tr("已清空消息"), 4000);
}

//-----------------------------------------------------------------------------
// 在线菜单
//-----------------------------------------------------------------------------
void EditorWindow::onlineLogin()
{
    if (m_monitor == nullptr) return;
    if (m_monitor->Connected()) {
        statusBar()->showMessage(tr("运行时已经在线：要换工程或换模式请先「退出在线」"), 6000);
        return;
    }
    showMonitor();   // 内含 prepareOnlineDoc（同步画布 + 脏了征询保存）与失败弹窗
    updateOnlineMenuState();
}

void EditorWindow::onlineLogout()
{
    if (m_monitor == nullptr || !m_monitor->Connected()) {
        statusBar()->showMessage(tr("当前没有在线会话"), 4000);
        return;
    }
    m_monitor->Disconnect();
    updateOnlineMenuState();
}

void EditorWindow::onlineDownload(bool onlineChange)
{
    const QString what = onlineChange ? tr("在线修改") : tr("下载");
    if (m_devicePage == nullptr || !m_devicePage->IsConnected()) {
        // 目标不清容易误判：本机运行时的"应用工程改动"和设备侧的"下载"是两条通路
        openDeviceManager();
        statusBar()->showMessage(
            tr("%1 的目标是**已连接的设备**：请在打开的「通信设置」页连接 runtime").arg(what),
            8000);
        return;
    }
    if (m_filePath.isEmpty()) {
        statusBar()->showMessage(tr("工程尚未保存：下载下发的是磁盘上那份文件"), 6000);
        return;
    }
    if (m_dirty && !saveProject()) return;
    // Which application goes to the device is a real choice, not an implicit one: with
    // several applications "download" used to mean "whichever one happens to be
    // loaded". Picking another one loads it first (the same swap the tree performs),
    // then the ordinary path below downloads it.
    QString appName;
    QString overrideText;
    {
        const std::vector<ladderapp::ApplicationInstance> apps =
            ladderapp::EffectiveApplications(m_doc.applications);
        const int active = ladderapp::EffectiveActiveApplicationIndex(m_doc);
        if (apps.size() > 1) {
            QStringList items;
            for (const auto& a : apps) {
                items << QString::fromStdString(a.name) +
                             (a.IsLoaded() ? tr("（装载中）") : tr("（未装载）"));
            }
            bool ok = false;
            const QString picked = QInputDialog::getItem(
                this, tr("下载目标应用"),
                tr("把哪个应用下载到设备？"), items, active,
                false, &ok);
            if (!ok) return;
            const int at = items.indexOf(picked);
            if (at < 0) return;
            appName = QString::fromStdString(apps[size_t(at)].name);
            if (at != active) {
                // 不强行切换在线编辑器上下文（否则在线态会被 confirmSwitchLoadedContext 拦截成死锁）：
                // 在文档副本上换入目标应用并序列化下发，不影响当前打开的页签。
                syncEditorsToDoc();
                ladderapp::ProjectDoc tmpDoc = m_doc;
                std::string why;
                if (!ladderapp::SetActiveApplication(tmpDoc, size_t(at), why)) {
                    QMessageBox::warning(
                        this, tr("下载目标应用"),
                        tr("切不过去：%1").arg(QString::fromStdString(why)));
                    return;
                }
                std::string saveErr;
                const std::string saved = tmpDoc.SaveToString(&saveErr);
                if (!saveErr.empty()) {
                    QMessageBox::warning(
                        this, tr("下载目标应用"),
                        tr("序列化目标应用失败：%1").arg(QString::fromStdString(saveErr)));
                    return;
                }
                overrideText = QString::fromStdString(saved);
            }
        } else if (!apps.empty()) {
            appName = QString::fromStdString(apps[0].name);
        }
    }
    QString text = overrideText;
    if (text.isEmpty()) {
        QFile f(m_filePath);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            statusBar()->showMessage(tr("读取工程文件失败：%1").arg(m_filePath), 6000);
            return;
        }
        text = QString::fromUtf8(f.readAll());
    }

    // ---- 调试映射：拿**即将下发的这份文本**编一份镜像缓存起来 ----
    // 为什么是这里，不是"连接设备时"：断点坐标是 (seg,pc)，设备不认源码行号 ——
    // "行号 ↔ Op"的映射只存在于上位机的编译产物里，而它必须与设备里真正跑的那份
    // IR 同源。下载这一刻是两者唯一的对齐点；连接时再编一份，既是白搭的启动开销，
    // 又制造了第三个可能与设备不一致的产物（不一致的映射 = 断点落到别的指令上，
    // 静默错误）。工程一改即作废（见 setDirty），不是重新下载就不恢复。
    {
        ladderapp::ProjectDoc devDoc;
        std::string loadErr;
        DebugImage img;
        QString imgWhy;
        if (ladderapp::ProjectDoc::LoadFromString(text.toStdString(), devDoc, loadErr) &&
            buildDebugImage(devDoc, ProjDirOf(m_filePath), &img, &imgWhy)) {
            m_devDbgImage = std::move(img);
            m_devDbgValid = true;
            m_devDbgWhy.clear();
        } else {
            m_devDbgImage = DebugImage();
            m_devDbgValid = false;
            m_devDbgWhy = imgWhy.isEmpty() ? QString::fromStdString(loadErr) : imgWhy;
            // 下载照样往下走：编不出映射是"调试不可用"，不是"不该下载"
            m_msgs->AddMessage(MessagePanel::Warning,
                               tr("本次下载的工程编不出调试映射：%1 —— 设备侧的断点/"
                                  "单步将不可用")
                                   .arg(m_devDbgWhy));
        }
        refreshBreakpointList();
    }
    // 下载会换掉设备里的程序：执行位置重置、引擎主动清断点（见 RuntimeEngine::
    // DebugDisable），旧会话的暂停位置也就无从谈起了 —— 会话结束，镜像用新的。
    if (m_dbgMode == DbgMode::Remote) stopRemoteDebug();

    QString why;
    if (!m_devicePage->DownloadProjectText(text, onlineChange, &why)) {
        statusBar()->showMessage(why, 8000);
        return;
    }
    m_msgs->AddMessage(MessagePanel::Info,
                       (onlineChange ? tr("已发起在线修改（不打断运行，结果回显在设备管理器"
                                         "「程序」页）")
                                    : tr("已发起完整下载（停机重装，结果回显在设备管理器"
                                         "「程序」页）")) +
                           (appName.isEmpty() ? QString()
                                              : tr(" · 应用：%1").arg(appName)));
    updateOnlineMenuState();
}

void EditorWindow::onlineApplyChanges()
{
    if (m_monitor == nullptr) return;
    if (!m_monitor->Connected()) {
        statusBar()->showMessage(tr("本机运行时未在线：这一条只作用于正在跑的引擎"), 6000);
        return;
    }
    if (!m_monitor->HasPendingChange()) {
        statusBar()->showMessage(tr("没有待下发的工程改动"), 4000);
        return;
    }
    if (!m_monitor->ApplyOnlineChange()) {
        const QString err = m_monitor->LastError();
        if (!err.isEmpty())
            m_msgs->AddMessage(MessagePanel::Error, tr("在线修改未换入：%1").arg(err));
    }
    updateOnlineMenuState();
}

void EditorWindow::onlineReset(int kind)
{
    if (m_monitor == nullptr) return;
    QString why;
    const bool ok = kind == 2 ? m_monitor->ResetInitialValues(&why)
                              : m_monitor->ResetRuntime(kind == 1, &why);
    if (!ok) {
        m_msgs->AddMessage(MessagePanel::Warning, why);
        statusBar()->showMessage(why, 7000);
        return;
    }
    m_msgs->AddMessage(MessagePanel::Info,
                       kind == 0 ? tr("热复位完成：变量回到声明初值，RETAIN 变量保留现值")
                       : kind == 1 ? tr("冷复位完成：全部变量（含 RETAIN）回到初值")
                                   : tr("初始值复位完成：已撤除全部强制并热复位"));
}

void EditorWindow::toggleSimulation()
{
    if (m_monitor == nullptr) return;
    QString why;
    if (!m_monitor->SetSimulating(!m_monitor->Simulating(), &why))
        statusBar()->showMessage(why, 7000);
    updateOnlineMenuState();
}

// ---- Virtual PLC (current project) --------------------------------------------
// The whole-project flavor of BasicInstrPanel's "launch ladderRuntime.exe --fake --io virtual":
// it runs the project being edited instead of a fixed test fixture, and uses the device manager's LA1 path -
// download / online edit / force / remote debug all follow the existing paths. The runtime only
// loads from disk, so prepareOnlineDoc's save gate runs first; the breakpoint map is frozen at download
// time, so a full download is repeated after the handshake to align m_devDbgImage with the device IR (see onlineDownload).
void EditorWindow::toggleVirtualPlc()
{
    if (m_vplc && m_vplc->state() != RuntimeLauncher::NotRunning) {
        stopVirtualPlc();
        statusBar()->showMessage(tr("虚拟 PLC 已停止"), 6000);
        return;
    }
    if (m_filePath.isEmpty() && !saveProjectAs()) return;  // never saved to disk: give it a home first
    if (!prepareOnlineDoc(true)) return;                   // ask to save when dirty
    const QString exe = LocateLadderRuntimeExe();
    if (exe.isEmpty()) {
        ShowCritical(tr("虚拟 PLC"),
                     tr("找不到 ladderRuntime.exe（先构建 ladderRuntime 目标）"));
        return;
    }
    const quint16 port = FreeLoopbackPort();
    if (port == 0) {
        statusBar()->showMessage(tr("取不到空闲端口"), 6000);
        return;
    }
    m_vplcPort = port;
    m_vplcLog = QDir::tempPath() + QStringLiteral("/ladderapp_vplc.log");
    if (!m_vplc) m_vplc = std::make_unique<RuntimeLauncher>();
    // --project is mandatory: without one (and without a startup project) the runtime exits immediately (main.cpp)
    const QStringList args{
        QStringLiteral("--project"),    m_filePath,
        QStringLiteral("--fake"),       QStringLiteral("--io"),
        QStringLiteral("virtual"),      QStringLiteral("--cycleUs"),
        QStringLiteral("1000"),         QStringLiteral("--devport"),
        QString::number(port),
        // the device manager uses LA1 only; Modbus/OPC UA are off so they don't hold their default ports
        QStringLiteral("--modbusport"), QStringLiteral("0"),
        QStringLiteral("--uaport"),     QStringLiteral("0") };
    m_vplc->start(exe, args, m_vplcLog);
    if (!m_vplc->waitForStarted(5000)) {
        ShowCritical(tr("虚拟 PLC"),
                     tr("子进程没起来：%1").arg(m_vplc->errorString()));
        return;
    }
    m_msgs->AddMessage(MessagePanel::Info,
                       tr("虚拟 PLC 已启动（LA1 端口 %1，日志 %2）")
                           .arg(port)
                           .arg(QDir::toNativeSeparators(m_vplcLog)));
    m_vplcAutoDl = true;
    openDeviceManager();                       // idempotent: just switches to the tab when it already exists
    // devport starts listening only after the project is loaded/compiled, so a direct connect usually hits "not listening yet":
    // retry every 300ms like BasicInstrPanel, giving up once the deadline passes
    m_vplcDeadline = QDateTime::currentMSecsSinceEpoch() + 60000;
    if (m_vplcRetry == nullptr) {
        m_vplcRetry = new QTimer(this);
        m_vplcRetry->setInterval(300);
        connect(m_vplcRetry, &QTimer::timeout, this, &EditorWindow::vplcConnectTick);
    }
    vplcConnectTick();
    m_vplcRetry->start();
}

void EditorWindow::vplcConnectTick()
{
    if (m_devicePage == nullptr) return;
    if (m_devicePage->IsConnected()) {         // handshake done: onDeviceConnectionChanged takes over
        m_vplcRetry->stop();
        return;
    }
    if (QDateTime::currentMSecsSinceEpoch() > m_vplcDeadline) {
        m_vplcRetry->stop();
        m_vplcAutoDl = false;
        statusBar()->showMessage(tr("虚拟 PLC 连接超时，日志 %1")
                                     .arg(QDir::toNativeSeparators(m_vplcLog)), 10000);
        return;
    }
    // ConnectTo aborts the previous socket: an in-flight handshake must be left alone (same criterion as BasicInstrPanel)
    if (!m_devicePage->IsConnecting())
        m_devicePage->ConnectTo(QStringLiteral("127.0.0.1"), m_vplcPort);
}

void EditorWindow::stopVirtualPlc(bool waitSync)
{
    m_vplcAutoDl = false;
    if (m_vplcRetry != nullptr) m_vplcRetry->stop();
    if (m_devicePage != nullptr) m_devicePage->Disconnect();
    if (m_vplc && m_vplc->state() != RuntimeLauncher::NotRunning) {
        m_vplc->terminate();
        if (waitSync) {
            // 仅析构/关闭窗口阶段保留短超时兜底，避免残留孤儿进程
            if (m_vplcStopTimer != nullptr) m_vplcStopTimer->stop();
            if (!m_vplc->waitForFinished(500)) {
                m_vplc->kill();
                m_vplc->waitForFinished(300);
            }
        } else {
            // UI 停止操作改为非阻塞异步轮询 + 3s 超时强杀，避免卡住主线程
            if (!m_vplc->waitForFinished(0)) {
                m_vplcStopDeadline = QDateTime::currentMSecsSinceEpoch() + 3000;
                if (m_vplcStopTimer == nullptr) {
                    m_vplcStopTimer = new QTimer(this);
                    m_vplcStopTimer->setInterval(50);
                    connect(m_vplcStopTimer, &QTimer::timeout, this, &EditorWindow::pollVplcStop);
                }
                m_vplcStopTimer->start();
            }
        }
    }
    if (m_actVplc != nullptr) m_actVplc->setChecked(false);
}

void EditorWindow::pollVplcStop()
{
    if (!m_vplc || m_vplc->state() == RuntimeLauncher::NotRunning || m_vplc->waitForFinished(0)) {
        if (m_vplcStopTimer != nullptr) m_vplcStopTimer->stop();
        if (m_actVplc != nullptr) m_actVplc->setChecked(false);
        return;
    }
    if (QDateTime::currentMSecsSinceEpoch() >= m_vplcStopDeadline) {
        m_vplc->kill();
        m_vplc->waitForFinished(0);
        if (m_vplcStopTimer != nullptr) m_vplcStopTimer->stop();
        if (m_actVplc != nullptr) m_actVplc->setChecked(false);
    }
}

void EditorWindow::updateOnlineMenuState()
{
    if (m_onlineMenu == nullptr) return;
    const bool up = m_monitor != nullptr && m_monitor->Connected();
    const bool deviceUp = m_devicePage != nullptr && m_devicePage->IsConnected();
    const QString needLogin = tr("本机运行时未在线：这一条作用于正在运行的程序");
    const QString needDevice =
        tr("未连接设备：这一条下发到设备（先在「在线→设备管理器」的通信设置页连接 runtime）");
    if (m_actLogin != nullptr) {
        m_actLogin->setEnabled(!up);
        m_actLogin->setToolTip(up ? tr("运行时已在线") : QString());
    }
    if (m_actLogout != nullptr) {
        m_actLogout->setEnabled(up);
        m_actLogout->setToolTip(up ? QString() : needLogin);
    }
    if (m_actApplyChanges != nullptr) {
        const bool can = up && m_monitor->HasPendingChange();
        m_actApplyChanges->setEnabled(can);
        m_actApplyChanges->setToolTip(
            can ? QString()
            : (up ? tr("没有待下发的工程改动") : needLogin));
    }
    for (QAction* a : { m_actDownload, m_actOnlineChange }) {
        if (a == nullptr) continue;
        a->setEnabled(deviceUp);
        a->setToolTip(deviceUp ? QString() : needDevice);
    }
    for (QAction* a : m_actResets) {
        if (a == nullptr) continue;
        a->setEnabled(up);
        a->setToolTip(up ? QString() : needLogin);
    }
    if (m_actSim != nullptr) {
        m_actSim->setChecked(m_monitor != nullptr && m_monitor->Simulating());
        m_actSim->setEnabled(!up);
        m_actSim->setToolTip(up ? tr("运行时装载时已定了模式，换模式要先退出在线")
                                : QString());
    }
    if (m_actVplc != nullptr)
        m_actVplc->setChecked(m_vplc != nullptr &&
                              m_vplc->state() != RuntimeLauncher::NotRunning);
    updateValueCmdState();
}

//-----------------------------------------------------------------------------
// 窗口菜单 + 布局持久化
//-----------------------------------------------------------------------------
namespace {
// 布局状态的版本号：停靠面板改名/增删时抬这个值，让旧存档整体失效
//（QMainWindow::restoreState 对不认识的 objectName 只会忽略，忽略一半比全丢更难查）
constexpr int kLayoutVersion = 1;

bool layoutRestoreEnabled()
{
    return QSettings().value(QStringLiteral("ui/restoreLayout"), true).toBool();
}
} // namespace

void EditorWindow::nextEditor(bool backward)
{
    const int n = m_tabs->count();
    if (n == 0) return;
    int i = m_tabs->currentIndex() + (backward ? -1 : 1);
    if (i < 0) i = n - 1;
    else if (i >= n) i = 0;
    m_tabs->setCurrentIndex(i);
}

void EditorWindow::closeAllEditors()
{
    // 从后往前关：closeTabAt 会销毁页签，前面的 index 不受影响
    for (int i = m_tabs->count() - 1; i >= 0; --i) closeTabAt(i);
}

void EditorWindow::rebuildWindowMenu()
{
    if (m_windowMenu == nullptr || m_windowListSep == nullptr) return;
    // 摘掉上一次生成的那一段（锚点之后的全部条目；QAction 由菜单持有）
    bool after = false;
    for (QAction* a : m_windowMenu->actions()) {
        if (after) { delete a; continue; }
        if (a == m_windowListSep) after = true;
    }
    const int n = m_tabs->count();
    for (int i = 0; i < n; ++i) {
        QAction* a = m_windowMenu->addAction(m_tabs->tabText(i));
        a->setCheckable(true);
        a->setChecked(i == m_tabs->currentIndex());
        connect(a, &QAction::triggered, this, [this, i] { m_tabs->setCurrentIndex(i); });
    }
    if (n == 0)
        m_windowMenu->addAction(tr("（没有打开的编辑器）"))->setEnabled(false);
}

void EditorWindow::applyDefaultLayout()
{
    // 与 buildDocks 的初始排布同构：左=设备树，底=消息+调试（tabify，消息在前），
    // 右=工具箱+指令测试（tabify，工具箱在前）。只搬已有的停靠，不重建它们。
    if (m_explorerDock != nullptr) {
        addDockWidget(Qt::LeftDockWidgetArea, m_explorerDock);
        m_explorerDock->show();
    }
    if (m_msgDock != nullptr) {
        addDockWidget(Qt::BottomDockWidgetArea, m_msgDock);
        m_msgDock->show();
    }
    if (m_dbgDock != nullptr) addDockWidget(Qt::BottomDockWidgetArea, m_dbgDock);
    if (m_msgDock != nullptr && m_dbgDock != nullptr)
        tabifyDockWidget(m_msgDock, m_dbgDock);
    if (m_msgDock != nullptr) m_msgDock->raise();
    if (m_toolDock != nullptr) {
        addDockWidget(Qt::RightDockWidgetArea, m_toolDock);
        m_toolDock->show();
    }
    if (m_biDock != nullptr) addDockWidget(Qt::RightDockWidgetArea, m_biDock);
    if (m_toolDock != nullptr && m_biDock != nullptr)
        tabifyDockWidget(m_toolDock, m_biDock);
    if (m_toolDock != nullptr) m_toolDock->raise();
    if (m_msgDock != nullptr && m_dbgDock != nullptr)
        resizeDocks({ m_msgDock, m_dbgDock }, { 120, 200 }, Qt::Vertical);
    if (m_explorerDock != nullptr && m_toolDock != nullptr)
        resizeDocks({ m_explorerDock, m_toolDock }, { 260, 340 }, Qt::Horizontal);
    if (m_tbMain != nullptr) m_tbMain->setVisible(true);
    m_tbEditKind.clear();     // 让编辑器工具条按当前页签类型重建（含可见性）
    rebuildEditorToolBar();
}

void EditorWindow::saveWindowLayout()
{
    // 自动化/截图或宿主嵌入态跑的是受控排布，存回去会把用户正常布局覆盖掉
    if (sQuiet_ || m_hostOpts.skipLayoutRestore ||
        m_hostOpts.hostMode != ladderapp::EditorHostMode::Standalone ||
        !layoutRestoreEnabled()) {
        return;
    }
    QSettings s;
    s.setValue(QStringLiteral("ui/windowState"), saveState(kLayoutVersion));
}

bool EditorWindow::restoreWindowLayout()
{
    if (m_hostOpts.skipLayoutRestore ||
        m_hostOpts.hostMode != ladderapp::EditorHostMode::Standalone ||
        !layoutRestoreEnabled()) {
        return false;
    }
    const QByteArray st =
        QSettings().value(QStringLiteral("ui/windowState")).toByteArray();
    if (st.isEmpty()) return false;
    return restoreState(st, kLayoutVersion);
}

//-----------------------------------------------------------------------------
// 工具→选项…
//-----------------------------------------------------------------------------
void EditorWindow::applyTheme(ladderapp::Theme t)
{
    if (m_scopedTheme) ladderapp::ApplyThemeToWidget(this, t);
    else ladderapp::SwitchTheme(t);
    StHighlighter::RetuneAll();
    IlHighlighter::RetuneAll();
    AppIcons::RetuneAll();   // 图标墨线色随主题走（浅色底深板岩/深色底亮线）
    refreshToolBarIcons();
    if (m_explorer != nullptr) m_explorer->Rebuild(m_doc);
    if (m_toolbox != nullptr) m_toolbox->RetuneIcons();
#ifdef LADDER_ENABLE_AI
    if (m_aiHost != nullptr) m_aiHost->setDarkTheme(t == ladderapp::Theme::Dark);
#endif
    // LD 画布不在调色板广播的换装路径里（方案在构造时抓走），主题切换后
    // 把默认方案换成新主题的一份再热推；FBD/SFC/CFC/侧边栏走各自 PaletteChange
    ApplyLdCanvasSettings(t);
}

void EditorWindow::refreshSettingMenuChecks()
{
    // 主题与进制的菜单项按 iconKey 认（SetMenuIcon / AddRadixActions 都记了这个键）：
    // 选项页改完必须回勾，否则菜单显示的还是旧值，看着就像"设置没生效"。
    for (QAction* a : findChildren<QAction*>()) {
        if (!a->isCheckable()) continue;
        const QString key = a->property("iconKey").toString();
        if (key.isEmpty()) continue;
        if (key == QLatin1String("theme_dark"))
            a->setChecked(ladderapp::CurrentTheme() == ladderapp::Theme::Dark);
        else if (key == QLatin1String("theme_light"))
            a->setChecked(ladderapp::CurrentTheme() == ladderapp::Theme::Light);
        else if (key == QLatin1String("radix_dec"))
            a->setChecked(ladderapp::DisplayRadix() == 10);
        else if (key == QLatin1String("radix_hex"))
            a->setChecked(ladderapp::DisplayRadix() == 16);
        else if (key == QLatin1String("radix_bin"))
            a->setChecked(ladderapp::DisplayRadix() == 2);
    }
}

// 工具→查看生成的 ST（CFC）…：CFC 的唯一可读物证。
// 走与 checkSyntax / 导出完全相同的编译路径（LoadProjectTypeTable + CompileFbBatch +
// BuildPou），所以对话框里看到的文本就是装载期要编的那份 —— 排错时不会"编辑器一套、
// 装载期另一套"。对应 CODESYS 的 ViewLanguageModelCommand。
void EditorWindow::showCfcGeneratedSt()
{
    syncEditorsToDoc();
    const QString name = currentComparablePouName();
    const ladderapp::PouDoc* pou =
        name.isEmpty() ? nullptr : m_doc.FindPou(name.toStdString());
    if (pou == nullptr) {
        QMessageBox::information(this, tr("查看生成的 ST"),
                                 tr("请先切到一个 CFC POU 页签。"));
        return;
    }
    if (pou->language != ladderapp::PouLanguage::Cfc) {
        QMessageBox::information(
            this, tr("查看生成的 ST"),
            tr("「%1」不是 CFC POU。这条查看器只对 CFC 有意义 —— "
               "ST/IL 的源码本身就是文本，图形语言的产物在编译结果里。").arg(name));
        return;
    }

    // 工程类型表（ST 编译共用；类型不对时下游全是连锁错，先挡在这里）
    ladderapp::StTypeTable types;
    {
        QString incErr;
        std::vector<ladderapp::StError> terrs;
        if (!LoadProjectTypeTable(m_doc, ProjDirOf(m_filePath), types, &incErr, &terrs)) {
            QStringList msgs;
            if (!incErr.isEmpty()) msgs << incErr;
            for (const auto& e : terrs) msgs << QString::fromStdString(e.message);
            QMessageBox::warning(this, tr("查看生成的 ST"),
                                 tr("工程类型表编译失败：\n%1").arg(msgs.join(QLatin1Char('\n'))));
            return;
        }
    }
    std::vector<const ladderapp::PouDoc*> fbPous;
    for (const auto& p : m_doc.pous)
        if (p.kind != ladderapp::PouKind::Program) fbPous.push_back(&p);
    std::vector<std::pair<std::string, std::string>> extDecls;
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(m_doc))
        extDecls.push_back({n, t});
    const FbBatch fb = CompileFbBatch(fbPous, ProjDirOf(m_filePath), &types,
                                      m_doc.ethercat.cycleUs, &extDecls, &m_doc);
    const std::vector<std::string> taskNames = TaskNamesOf(m_doc);
    const PouBuild b = BuildPou(*pou, extDecls, m_doc.ethercat.cycleUs, &types,
                                &fb.catalog, ProjDirOf(m_filePath), &taskNames);
    if (!b.ok) {
        QStringList msgs;
        for (const auto& e : b.errors) msgs << e.second;
        QMessageBox::warning(this, tr("查看生成的 ST"),
                             tr("CFC 编译失败，没有可查看的 ST：\n%1")
                                 .arg(msgs.join(QLatin1Char('\n'))));
        return;
    }
    if (b.generatedSt.empty()) {
        QMessageBox::information(this, tr("查看生成的 ST"),
                                 tr("「%1」是空的：画布上还没有元件。").arg(name));
        return;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("生成的 ST — %1").arg(name));
    dlg.resize(760, 560);
    auto* lay = new QVBoxLayout(&dlg);
    auto* hint = new QLabel(tr("CFC 图物化出来的 ST 文本（只读）。发射序 = 画布文档序；"
                               "隐式变量带 {attribute 'hide'}。"), &dlg);
    hint->setWordWrap(true);
    lay->addWidget(hint);
    auto* view = new QPlainTextEdit(&dlg);
    view->setReadOnly(true);
    view->setLineWrapMode(QPlainTextEdit::NoWrap);
    view->setFont(QFont(QStringLiteral("Consolas"), 10));
    view->setPlainText(QString::fromStdString(b.generatedSt));
    lay->addWidget(view, 1);
    auto* box = new QDialogButtonBox(QDialogButtonBox::Close, &dlg);
    connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(box);
    dlg.exec();
}

namespace {

// 一次 POU 对照的全部载荷：键表 + 标签 + 回写要用的左右两份数据。
// 比较与回写**共用这一个走法**：键表与归并必须是同一次遍历，否则行号对不上，
// "接受这一格"会写到别的元件上去（对侧 NWLDiff 也是一份 _diffItems 两头用）。
struct PouDiffData {
    diffcore::Result res;
    QStringList lTexts, rTexts;
    int mergeKind = 0;                 // 0=LD 梯级 1=SFC 元素 2=CFC 元件/连线
    QJsonObject lLadderObj, rLadderObj;
    QJsonObject lChartObj, rChartObj;
    QJsonArray lProg, rProg;
    ladderapp::CfcGraph lGraph, rGraph;
    std::vector<cfcdiff::Entry> lEntries, rEntries;   // CFC：每格落在哪张表第几个
};

bool BuildPouDiff(const ladderapp::PouDoc& l, const ladderapp::PouDoc& r,
                  PouDiffData* d, QString* why)
{
    const bool cfc = l.language == ladderapp::PouLanguage::Cfc ||
                     r.language == ladderapp::PouLanguage::Cfc;
    const bool sfc = l.language == ladderapp::PouLanguage::Sfc ||
                     r.language == ladderapp::PouLanguage::Sfc;
    std::vector<std::string> lk, rk;
    if (cfc) {
        // CFC：元件级（以元件为身份，文本/修饰进签名，坐标不进）。页是容器不进
        // 键表；连接按"源引脚 > 目标引脚"当一条键 —— 走法在 cfcdiff 那一处。
        d->mergeKind = 2;
        std::string lerr, rerr;
        if (!ladderapp::CfcFromJson(l.cfc, d->lGraph, lerr) ||
            !ladderapp::CfcFromJson(r.cfc, d->rGraph, rerr)) {
            if (why) *why = QObject::tr("CFC 图读不出来，无法比较。");
            return false;
        }
        d->lEntries = cfcdiff::GraphEntries(d->lGraph);
        d->rEntries = cfcdiff::GraphEntries(d->rGraph);
        for (const auto& e : d->lEntries) { lk.push_back(e.key); d->lTexts.append(e.label); }
        for (const auto& e : d->rEntries) { rk.push_back(e.key); d->rTexts.append(e.label); }
    } else if (sfc) {
        // SFC：元素级（步/转换/动作），画布坐标不算差异
        d->mergeKind = 1;
        d->lChartObj = JsonToQJsonObject(l.sfc);
        d->rChartObj = JsonToQJsonObject(r.sfc);
        sfcdiff::ChartKeyLabels(d->lChartObj, false, false, &lk, &d->lTexts);
        sfcdiff::ChartKeyLabels(d->rChartObj, false, false, &rk, &d->rTexts);
    } else {
        // LD：梯级级（对齐 CODESYS NWLDiff：先按 network 对齐，再看元素）
        d->mergeKind = 0;
        d->lLadderObj = JsonToQJsonObject(l.ladder);
        d->rLadderObj = JsonToQJsonObject(r.ladder);
        d->lProg = lddiff::ProgramOf(d->lLadderObj);
        d->rProg = lddiff::ProgramOf(d->rLadderObj);
        lk = lddiff::RungKeys(d->lProg, false, false);
        rk = lddiff::RungKeys(d->rProg, false, false);
        for (int i = 0; i < d->lProg.size(); ++i)
            d->lTexts.append(lddiff::RungLabel(d->lProg.at(i), i));
        for (int i = 0; i < d->rProg.size(); ++i)
            d->rTexts.append(lddiff::RungLabel(d->rProg.at(i), i));
    }
    d->res = diffcore::Compare(lk, rk);
    return true;
}

// 归并出来的新正文（整份，不是补丁）：三种语言各占一个字段，用哪一个由
// mergeKind 说。
struct MergedBody {
    int mergeKind = 0;
    json ladder = json::object();
    json sfc = json::object();
    json cfc = json::object();
};

json QJsonValueToJson(const QJsonDocument& doc)
{
    const json parsed = json::parse(doc.toJson(QJsonDocument::Compact).toStdString(),
                                    nullptr, false);
    return parsed.is_discarded() ? json() : parsed;
}

bool MergePouDiff(const PouDiffData& d, const diffcore::Result& res,
                  MergedBody* out, QString* why)
{
    // 行数对不上 = 对话框开着的时候文档被改过（撤销回放、另一个会话）。这时按
    // 行号取内容会写错元件，只能拒绝，让人重新比较。
    if (res.rows.size() != d.res.rows.size()) {
        if (why) *why = QObject::tr("两侧内容有变，请关闭对照窗口后重新比较。");
        return false;
    }
    // 局部名不叫 slots：Qt 把它定义成关键字宏（public），一叫它这几行就全散。
    const std::vector<diffcore::VirtualSlot> pick = diffcore::VirtualLeft(res);
    out->mergeKind = d.mergeKind;

    if (d.mergeKind == 2) {
        // 整图重建交给适配器（页保留、几何过滤、发号器取水位都在它那一处，
        // 与键表同一个走法）
        out->cfc = ladderapp::CfcToJson(
            cfcdiff::MergeGraph(d.lGraph, d.rGraph, pick));
        return true;
    }

    if (d.mergeKind == 1) {
        const QJsonObject merged =
            sfcdiff::MergeChart(d.lChartObj, d.rChartObj, pick, false, false);
        out->sfc = QJsonValueToJson(QJsonDocument(merged));
        if (out->sfc.is_null()) {
            if (why) *why = QObject::tr("归并后的 SFC 图转不回文档（JSON 解析失败）。");
            return false;
        }
        return true;
    }

    QJsonObject merged = d.lLadderObj;
    merged.insert(QStringLiteral("Program"),
                  lddiff::MergeProgram(d.lProg, d.rProg, pick));
    out->ladder = QJsonValueToJson(QJsonDocument(merged));
    if (out->ladder.is_null()) {
        if (why) *why = QObject::tr("归并后的梯级表转不回文档（JSON 解析失败）。");
        return false;
    }
    return true;
}

}  // namespace

// 回写的落地（对侧 *EmbeddedDiffViewer.Finish(bCommit)：整表重建左对象，没有
// 按格补丁）。右方 POU 一字不动。
bool EditorWindow::applyPouDiff(const QString& leftName, const QString& rightName,
                                const diffcore::Result& res, QString* why)
{
    const ladderapp::PouDoc* lp = m_doc.FindPou(leftName.toStdString());
    const ladderapp::PouDoc* rp = m_doc.FindPou(rightName.toStdString());
    if (lp == nullptr || rp == nullptr) {
        if (why) *why = tr("工程里已经没有「%1」或「%2」了，写不回去。")
                            .arg(leftName, rightName);
        return false;
    }
    PouDiffData d;
    if (!BuildPouDiff(*lp, *rp, &d, why)) return false;
    MergedBody body;
    if (!MergePouDiff(d, res, &body, why)) return false;

    ladderapp::PouDoc* dst = m_doc.FindPou(leftName.toStdString());
    if (dst == nullptr) {
        if (why) *why = tr("工程里已经没有「%1」了，写不回去。").arg(leftName);
        return false;
    }
    switch (body.mergeKind) {
    case 2: dst->cfc = body.cfc; break;
    case 1: dst->sfc = body.sfc; break;
    default: dst->ladder = body.ladder; break;
    }

    // 文档变了要落到活页签：画布上的元件是建页时从文档装载出来的，不回灌看见的
    // 就还是旧图，用户接着编辑一次会把旧内容整份写回 —— 等于这次回写白做。
    reloadPouPage(leftName);
    setDirty(true);
    statusBar()->showMessage(
        tr("已把 %1 处差异写回「%2」（未处理的保留本地）")
            .arg(diffcore::AcceptedCount(res)).arg(leftName),
        8000);
    return true;
}

// 只读查询：按语言取某个 POU 的正文 JSON（文本类语言给空 —— 比较器不产它们）。
nlohmann::json EditorWindow::pouBodyOf(const QString& name) const
{
    const ladderapp::PouDoc* p = m_doc.FindPou(name.toStdString());
    if (p == nullptr) return nlohmann::json();
    switch (p->language) {
    case ladderapp::PouLanguage::Ld:  return p->ladder;
    case ladderapp::PouLanguage::Sfc: return p->sfc;
    case ladderapp::PouLanguage::Cfc: return p->cfc;
    case ladderapp::PouLanguage::Fbd: return p->fbd;
    default:                          return nlohmann::json();
    }
}

void EditorWindow::showLdDiff()
{
    // 先把各页签的编辑器内容刷回文档，否则比较的是上一次保存的快照
    syncEditorsToDoc();
    // 可比 POU：LD（梯级 JSON）与 SFC（图 JSON）各有一条适配器；
    // 其它语言没有可逐元素对齐的图。
    QStringList names;
    for (const auto& p : m_doc.pous)
        if (p.language == ladderapp::PouLanguage::Ld ||
            p.language == ladderapp::PouLanguage::Sfc ||
            p.language == ladderapp::PouLanguage::Cfc)
            names.append(QString::fromStdString(p.name));
    if (names.size() < 2) {
        QMessageBox::information(
            this, tr("比较 POU"),
            tr("至少需要两个梯形图（LD）、顺序功能图（SFC）或连续功能图（CFC）POU 才能比较。"));
        return;
    }

    // 左侧：当前页签的 POU；不在可比页上时退回第一个
    QString leftName = currentComparablePouName();
    if (leftName.isEmpty() || !names.contains(leftName))
        leftName = names.first();

    QStringList candidates = names;
    candidates.removeAll(leftName);
    bool ok = false;
    const QString rightName = QInputDialog::getItem(
        this, tr("比较 POU"),
        tr("把「%1」与哪个 POU 逐元素对照？").arg(leftName),
        candidates, 0, false, &ok);
    if (!ok || rightName.isEmpty()) return;

    const ladderapp::PouDoc* lp = m_doc.FindPou(leftName.toStdString());
    const ladderapp::PouDoc* rp = m_doc.FindPou(rightName.toStdString());
    if (lp == nullptr || rp == nullptr) return;

    // 键表 + 标签 + 回写载荷一次算齐（与 applyPouDiff 共用同一个走法）
    PouDiffData d;
    QString why;
    if (!BuildPouDiff(*lp, *rp, &d, &why)) {
        QMessageBox::warning(this, tr("比较 POU"), why);
        return;
    }

    auto* dlg = new DiffView(d.res, d.lTexts, d.rTexts, leftName, rightName, this);
    if (d.mergeKind == 0) {
        // 只有 LD 需要"梯级 → 元件"这一层下钻（SFC/CFC 的键表本来就是元素级）。
        // 对侧是 NWLDiff 对齐 network、NetworkDiff 再对齐元素的两段式。
        const QJsonArray lProg = d.lProg, rProg = d.rProg;
        const diffcore::Result snap = d.res;
        dlg->setObjectName(QStringLiteral("ldRungDiffView"));
        dlg->setDetailProvider(
            [lProg, rProg, snap, leftName, rightName, this](int row) -> QDialog* {
                if (row < 0 || row >= (int)snap.rows.size()) return nullptr;
                const diffcore::Row& r = snap.rows[(size_t)row];
                if (r.state == diffcore::StateSame) return nullptr;
                std::vector<std::string> lk, rk;
                QStringList ll, rl;
                if (r.left >= 0 && r.left < lProg.size())
                    lddiff::RungElementKeys(lProg.at(r.left), false, false, &lk, &ll);
                if (r.right >= 0 && r.right < rProg.size())
                    lddiff::RungElementKeys(rProg.at(r.right), false, false, &rk, &rl);
                if (lk.empty() && rk.empty()) return nullptr;
                auto* sub = new DiffView(diffcore::Compare(lk, rk), ll, rl,
                                         leftName + tr(" · 梯级 %1").arg(r.left + 1),
                                         rightName + tr(" · 梯级 %1").arg(r.right + 1),
                                         this);
                sub->setObjectName(QStringLiteral("ldElemDiffView"));
                return sub;
            });
    }

    // 回写出口：对侧三个 *EmbeddedDiffViewer 的 Finish(bCommit) 都是"整表重建左
    // 对象"（NWL 清空 NetworkList 再 append 虚拟左、CFC Items.Clear() 再加、SFC
    // RemoveSegmentContent(Root) 再加），没有按格补丁这条路。这里同形，并且把
    // 归并与落地都交给 applyPouDiff —— 模态框驱动不了，这条路必须能被闸门直接调用。
    dlg->setApplyHook([this, leftName, rightName](const diffcore::Result& r,
                                                 QString* w) -> bool {
        return applyPouDiff(leftName, rightName, r, w);
    });
    MDialog::Exec(dlg);   // 统一模态入口（主题/居中/销毁）
}

void EditorWindow::showProjectDiff()
{
    // 项目级比较：选两个 .ldproj（左=基线，右=对照），逐 POU 对照
    const QString leftPath = QFileDialog::getOpenFileName(
        this, tr("选择基线工程"), QString(), tr("LadderApp 工程 (*.ldproj)"));
    if (leftPath.isEmpty()) return;
    const QString rightPath = QFileDialog::getOpenFileName(
        this, tr("选择对照工程"), QString(), tr("LadderApp 工程 (*.ldproj)"));
    if (rightPath.isEmpty()) return;

    ladderapp::ProjectDoc left, right;
    std::string err;
    if (!ladderapp::ProjectDoc::LoadFromFile(leftPath.toStdString(), left, err)) {
        QMessageBox::warning(this, tr("比较工程"),
                             tr("无法读取基线工程：%1").arg(QString::fromStdString(err)));
        return;
    }
    if (!ladderapp::ProjectDoc::LoadFromFile(rightPath.toStdString(), right, err)) {
        QMessageBox::warning(this, tr("比较工程"),
                             tr("无法读取对照工程：%1").arg(QString::fromStdString(err)));
        return;
    }

    const std::vector<projectdiff::Entry> le = projectdiff::EntriesOf(left, false, false);
    const std::vector<projectdiff::Entry> re = projectdiff::EntriesOf(right, false, false);
    std::vector<diffcore::Result> subs;
    const diffcore::Result res = projectdiff::Compare(left, right, false, false, &subs);

    const QString leftLabel = QFileInfo(leftPath).fileName();
    const QString rightLabel = QFileInfo(rightPath).fileName();

    auto entryLabel = [](const projectdiff::Entry& e) {
        return QStringLiteral("%1 (%2)")
            .arg(QString::fromStdString(e.name),
                 QString::fromStdString(e.lang).toUpper());
    };
    QStringList lTexts, rTexts;
    for (const auto& e : le) lTexts.append(entryLabel(e));
    for (const auto& e : re) rTexts.append(entryLabel(e));

    auto* dlg = new DiffView(res, lTexts, rTexts, leftLabel, rightLabel, this);
    // 下钻：选中一行 → 打开该 POU 的逐元素 diff（键摘要）
    dlg->setDetailProvider(
        [this, res, subs, le, re](int row) -> QDialog* {
            if (row < 0 || row >= (int)subs.size()) return nullptr;
            const diffcore::Row& top = res.rows[(std::size_t)row];
            if (top.left < 0 || top.right < 0) return nullptr;  // 单侧存在：无内容可对照
            if (subs[(std::size_t)row].rows.empty()) return nullptr;
            auto summary = [](const std::string& key) {
                QString s = QString::fromStdString(key);
                const int colon = s.indexOf(QLatin1Char(':'));
                if (colon >= 0) s = s.mid(colon + 1);
                if (s.size() > 90) s = s.left(87) + QStringLiteral("...");
                return s;
            };
            QStringList ls, rs;
            for (const auto& k : le[(std::size_t)top.left].keys) ls.append(summary(k));
            for (const auto& k : re[(std::size_t)top.right].keys) rs.append(summary(k));
            return new DiffView(subs[(std::size_t)row], ls, rs,
                                QString::fromStdString(le[(std::size_t)top.left].name),
                                QString::fromStdString(re[(std::size_t)top.right].name),
                                this);
        });
    MDialog::Exec(dlg);
}

void EditorWindow::showOptions()
{
    if (m_options == nullptr) {
        m_options = new OptionsDialog(this);
        // "操作数尺寸…"子对话框在编辑器页内就地应用（库侧落盘），这里只接
        // "该重算了"的信号让各 LD 画布作废布局缓存。对话框是单例，只接一次
        connect(m_options, &OptionsDialog::ldOperandSizesChanged, this,
                &EditorWindow::ApplyLdOperandSizes);
    }
    m_options->Load();
    // 快捷键表按菜单栏里真实的 QAction 生成：本程序不支持改键位，但"哪个命令占着
    // 哪个键"要能一次看全 —— LD/FBD 菜单挂进来时会因撞键被摘掉快捷键，
    // 那张表是唯一能说清"键去哪儿了"的地方。
    QList<QPair<QString, QString>> rows;
    for (QAction* a : findChildren<QAction*>()) {
        QString name = a->text();
        QString key = a->shortcut().toString(QKeySequence::NativeText);
        if (key.isEmpty()) {
            // 编辑菜单那几条只把键写在文本的 "\t" 后面（不注册，让位给控件内建
            // 命令）—— 菜单上显示的是什么，表里就该是什么
            const int tab = name.indexOf(QLatin1Char('\t'));
            if (tab < 0) continue;
            key = name.mid(tab + 1);
            name.truncate(tab);
        }
        // 助记符别打进表里："放大(&I)" 要显示成 "放大"，单独一个 & 也要去掉
        name.remove(QRegularExpression(QStringLiteral("\\(&[A-Za-z]\\)")));
        name.remove(QLatin1Char('&'));
        if (name.isEmpty() || key.isEmpty()) continue;
        rows.append({ name, key });
    }
    std::sort(rows.begin(), rows.end(),
              [](const QPair<QString, QString>& l, const QPair<QString, QString>& r) {
                  return l.first < r.first;
              });
    m_options->SetShortcutRows(rows);

    if (MDialog::Exec(m_options) != QDialog::Accepted) return;
    const OptionsDialog::Values v = m_options->Get();
    // 编辑器页（字体/缩进/语法配色）在对话框里实时应用过，这里只负责落盘；
    // 取消路径的回滚在 OptionsDialog::reject() 里完成
    ladderapp::EditorSettings::Save();
    QSettings s;
    s.setValue(QStringLiteral("ui/restoreLayout"), v.restoreLayout);
    s.setValue(QStringLiteral("find/caseSensitive"), v.findCase);
    s.setValue(QStringLiteral("find/wholeWords"), v.findWord);
    s.setValue(QStringLiteral("find/regex"), v.findRegex);
    // 键与 OptionsDialog.cpp 的 kKeyAutoDeclare 同名常量一致（B-2）
    s.setValue(QStringLiteral("ld/autoDeclare"), v.autoDeclare);
    // Input-assistant switches (read by insertassistant.cpp / ldOperandTable when they open)
    s.setValue(QStringLiteral("ld/iaAddressColumn"), v.iaAddressColumn);
    s.setValue(QStringLiteral("ld/iaSeparateScopes"), v.iaSeparateScopes);
    s.setValue(QStringLiteral("ld/iaKeywords"), v.iaKeywords);
    s.setValue(QStringLiteral("ld/iaPouCategory"), v.iaPouCategory);
    s.setValue(QStringLiteral("ld/iaKeywordCategory"), v.iaKeywordCategory);
    // Print pagination (read by EditorWindow::printLadder / exportLadderTo when they paint)
    s.setValue(QStringLiteral("print/fitMethod"), v.printFit);
    s.setValue(QStringLiteral("print/avoidElementsCut"), v.printAvoidCut);
    s.setValue(QStringLiteral("print/markConnections"), v.printMarkConnections);
    if (v.theme != ladderapp::CurrentTheme()) applyTheme(v.theme);
    if (v.radix != ladderapp::DisplayRadix()) applyDisplayRadix(v.radix);
    if (m_finder != nullptr) m_finder->SetMatchOptions(v.findCase, v.findWord, v.findRegex);
    refreshSettingMenuChecks();

    // UI language (applies on restart): remember the current effective language code, compare after writing -
    // unchanged (e.g. Auto -> zh_CN on a Chinese system) means no nag; only a real change prompts a restart.
    const QString langBefore = ladderapp::ResolvedLanguageCode();
    ladderapp::SetUiLanguagePref(v.language);
    if (langBefore != ladderapp::ResolvedLanguageCode()) {
        QMessageBox box(this);
        box.setIcon(QMessageBox::Information);
        box.setWindowTitle(tr("界面语言"));
        box.setText(tr("界面语言已更改，重启编辑器后生效。"));
        QPushButton* restartBtn = box.addButton(tr("立即重启"), QMessageBox::AcceptRole);
        box.addButton(tr("稍后"), QMessageBox::RejectRole);
        box.exec();
        // go through the normal close flow (confirmDiscard handles unsaved projects); only on a real close launch the new instance,
        // a cancelled close keeps the current language, with the preference on disk taking effect next start.
        if (box.clickedButton() == restartBtn && close()) {
            QProcess::startDetached(QCoreApplication::applicationFilePath(), QStringList());
            qApp->quit();
        }
    }
}

//-----------------------------------------------------------------------------
// 编辑→查找/替换 · 编辑→前/后一个消息
//-----------------------------------------------------------------------------
void EditorWindow::showFindReplace(bool replaceMode)
{
    auto* ed = qobject_cast<QPlainTextEdit*>(editTextTarget());
    MainControl* ld = nullptr;
    if (ed == nullptr) {
        // LD 图形页也能查/换（CODESYS IEditorBasedFindReplace）：走 MainControl
        // 的实参表遍历。FBD/SFC 仍置灰 —— 没有文本缓冲也没有实参表。
        ld = activeLdControl();
        if (ld == nullptr) {
            statusBar()->showMessage(tr("当前页没有可查找的文本（图形画布没有字符缓冲）"), 6000);
            return;
        }
    }
    if (m_finder == nullptr) m_finder = new FindReplaceDialog(this);
    if (ld != nullptr) m_finder->SetLdTarget(ld);
    else m_finder->SetTarget(ed);
    m_finder->Open(replaceMode);
}

void EditorWindow::stepMessage(bool backward)
{
    if (m_msgs == nullptr) return;
    if (m_msgs->MessageCount() == 0) {
        statusBar()->showMessage(tr("消息面板是空的：先按 F8 检查程序"), 5000);
        return;
    }
    // F4 是"我要去看结果"的动作：面板被关掉或压在调试面板底下时先抬起来
    if (m_msgDock != nullptr) {
        if (!m_msgDock->isVisible()) m_msgDock->show();
        m_msgDock->raise();
    }
    if (!m_msgs->StepToNext(backward))
        statusBar()->showMessage(tr("没有可定位的消息：这些诊断都没带 POU 归属"), 6000);
}

// ST 编辑器按行定位（没行号 / 行越界时啥也不做）
static void JumpStEditorToLine(StEditor* e, int line)
{
    if (e == nullptr || line <= 0) return;
    const QTextBlock b = e->document()->findBlockByNumber(line - 1);
    if (!b.isValid()) return;
    e->setTextCursor(QTextCursor(b));
    e->centerCursor();
    e->setFocus();
}

// 诊断定位的唯一出口：消息面板双击/F4（MessagePanel::jumpRequested）与设备
// 管理器「故障诊断」页双击（DeviceManager::jumpToSource）都收到这里。
// 语言分流：ST/IL 走源码行；SFC/FBD/CFC/LD 没有"行"，走画布元素 id。
void EditorWindow::locateDiagnostic(const QString& pou, int line,
                                    const QString& element)
{
    if (pou == kTypesTabName) {
        openTypes();
        JumpStEditorToLine(m_typesEditor, line);
        return;
    }
    if (pou == kConfigTabName) {
        openConfig();
        JumpStEditorToLine(m_configEditor, line);
        return;
    }
    openPouTab(pou);
    const auto it = m_pouTabs.find(pou);
    if (it == m_pouTabs.end()) return;
    if (auto* se = qobject_cast<SfcEditor*>(it->second.editor)) {
        // SFC 没有行号：诊断带的是画布元素 id（步 id/步名、转换 id）
        se->HighlightElement(element);
        se->setFocus();
        return;
    }
    if (auto* fe = qobject_cast<FbdEditor*>(it->second.editor)) {
        // FBD 同理：诊断带的是节点 id（"输入引脚 1 未连线"要能落到图元上）
        fe->HighlightElement(element);
        fe->setFocus();
        return;
    }
    if (auto* ce = qobject_cast<CfcEditor*>(it->second.editor)) {
        // CFC 同 FBD/SFC：诊断与 elementSpans 的键都是元件 id
        ce->HighlightElement(element);
        ce->setFocus();
        return;
    }
    if (auto* mc = qobject_cast<MainControl*>(it->second.editor)) {
        // LD：element 里带的是"第几级"（编译器经 TakeLadderDiagnosticsEx
        // 给出来的坐标）。定位到那一级的第一个元件并选中 —— 画布自带
        // 滚到可见，于是双击错误真的能看见出错的那一级；element 空
        //（老诊断/无坐标）时才退回"只把焦点放进画布"。
        bool located = false;
        int rung = 0;
        QString lane;
        if (ParseLdElement(element, &rung, &lane)) {
            const QByteArray laneUtf8 = lane.toUtf8();
            located = mc->HighlightElement(rung - 1, laneUtf8.constData()) != 0;
        }
        if (!located && !element.isEmpty()) {
            statusBar()->showMessage(
                tr("定位失败：诊断带的梯级号 %1 在当前图上找不到"
                   "（图改过？重新编译一次）").arg(element), 6000);
        }
        mc->setFocus(Qt::OtherFocusReason);
        return;
    }
    if (auto* sp = qobject_cast<StPouEditor*>(it->second.editor)) {
        sp->GotoLine(line);
    } else if (auto* se = qobject_cast<StEditor*>(it->second.editor)) {
        JumpStEditorToLine(se, line);
    } else if (auto* ie = qobject_cast<IlEditor*>(it->second.editor)) {
        ie->GotoLine(line);
        ie->setFocus();
    }
}

// SFC 标志的**有效名字**（面板读值与写值共用这一个出口）。名字一律由 ieccore 的
// SfcFlagTarget 给：工程声明表命中同名变量时 CODESYS 的语义是"标志即变量"（bound=true，
// 用声明拼写），没命中才是内部槽 "$SFC_<pou>_F_<FLAG>"。
// 之前面板与写值各自拼 SfcFlagVarName，绑定态下读的是一个不存在的键（值列恒 "—"）、
// 写的是一格不存在的变量（点了没反应）—— 同一条规则抄两遍就会各抄错一半，这里收成一处。
static QString SfcFlagEffectiveName(const ladderapp::ProjectDoc& doc,
                                    const QString& pouName, ladderapp::SfcFlag f,
                                    QString* why)
{
    if (pouName.isEmpty()) return QString();
    std::vector<std::string> names;
    std::vector<std::pair<std::string, std::string>> decls;
    const ladderapp::PouDoc* pou = doc.FindPou(pouName.toStdString());
    if (pou != nullptr)
        for (const auto& v : pou->vars) {
            names.push_back(v.name);
            decls.emplace_back(v.name, v.type);
        }
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(doc)) {
        names.push_back(n);
        decls.emplace_back(n, t);
    }
    std::string slot;
    bool bound = false;
    std::string typeError;
    if (!ladderapp::SfcFlagTarget(pouName.toStdString(), f, names, &decls, &slot, &bound,
                                  &typeError)) {
        if (why != nullptr) *why = QString::fromStdString(typeError);
        return QString();
    }
    return QString::fromStdString(slot);
}

void EditorWindow::buildDocks()
{
    QDockWidget* left = new QDockWidget(tr("设备"), this);
    left->setObjectName(QStringLiteral("explorerDock"));
    left->setWidget(m_explorer);
    addDockWidget(Qt::LeftDockWidgetArea, left);
    m_explorerDock = left;

    QDockWidget* msg = new QDockWidget(tr("消息"), this);
    msg->setObjectName(QStringLiteral("msgDock"));
    msg->setWidget(m_msgs);
    addDockWidget(Qt::BottomDockWidgetArea, msg);
    m_msgDock = msg;
    // 对侧视图标题口径：「消息 - N个错误，M警告，K条消息」。面板只出文案，
    // 标题由宿主（停靠页标题栏）渲染 —— 增删消息时都会推一次
    connect(m_msgs, &MessagePanel::summaryChanged, msg,
            [msg](const QString& s) { msg->setWindowTitle(s); });
    msg->setWindowTitle(m_msgs->SummaryText());

    m_dbgDock = new QDockWidget(tr("调试"), this);
    m_dbgDock->setObjectName(QStringLiteral("dbgDock"));
    m_dbgDock->setWidget(m_dbgPanelWidget);
    addDockWidget(Qt::BottomDockWidgetArea, m_dbgDock);
    tabifyDockWidget(msg, m_dbgDock);
    msg->raise();
    m_dbgDock->hide();
    // 底部停靠区初始高度收窄（消息为空时不占大块空白）
    resizeDocks({msg}, {120}, Qt::Vertical);

    // 在线运行控制：**没有独立面板**。EtherCatMonitor 退成"无界面"的控制器
    // （持有 RuntimeEngine、200ms 轮询、广播变量快照），它的控制行整体并进
    // 状态栏 —— CODESYS 的运行控制本来就在状态栏（停止/仿真那排按钮）。
    // 变量的运行值也不再由独立监视表显示：回各 POU 的声明表看（声明与监控是
    // 同一个控件，见 runtimeActive/updateMonitorState）。
    m_monitor = new EtherCatMonitor(this);
    connect(m_monitor, &EtherCatMonitor::displayRadixChanged,
            this, &EditorWindow::applyDisplayRadix);
    // 连接/应用改动前由面板回调这里同步画布与 LD IR（见 prepareOnlineDoc）
    m_monitor->SetOnlineSyncHook([this](bool forConnect) {
        return prepareOnlineDoc(forConnect);
    });
    // 快照广播 -> LD/ST/FBD/SFC 编辑器运行值芯片 + 各 POU 声明表的「值」列
    connect(m_monitor, &EtherCatMonitor::varsUpdated,
            this, &EditorWindow::onMonitorVars);
    // 在线修改换入成功 -> 消息面板留痕（扫描被冻结多久是可实时性证据）
    connect(m_monitor, &EtherCatMonitor::onlineChanged, this, [this](const QString& info) {
        if (m_msgs != nullptr) m_msgs->AddMessage(MessagePanel::Info, info);
        updateOnlineMenuState();   // 换入成功后"待下发"清空，那条命令该回灰
    });
    // 连接/断开改变"运行态"，声明区要在声明态/监控态之间跟着切
    connect(m_monitor, &EtherCatMonitor::connectionChanged, this,
            [this](bool up) { Q_UNUSED(up); updateMonitorState(); updateOnlineMenuState(); });
    // 控制行改为独立的紧凑底部工具栏：解放状态栏给诊断/提示与短消息，避免 1366×768 或
    // 150%+ DPI 下整排控件挤爆状态栏；同时也支持视图菜单开关与自由停靠。
    auto* runBar = new QToolBar(tr("运行控制"), this);
    runBar->setObjectName(QStringLiteral("runControlToolBar"));
    runBar->setMovable(true);
    runBar->setFloatable(false);
    runBar->addWidget(m_monitor->ControlBar());
    addToolBar(Qt::BottomToolBarArea, runBar);
    m_runToolBar = runBar;
    // 监视控件本体必须显式藏起来：它是 new 成主窗口子控件的"无界面控制器"，不进任何
    // 布局，而 Qt 在父窗口 show() 时会把没被显式隐藏的子控件一起显示 —— 于是它以默认
    // 几何 (0,0,100x30) 贴在窗口左上角，两张监视表（也是裸子控件、未进布局）的表头就
    // 画到标题栏/菜单栏上去了（"标题"那坨叠字就是这么来的）。
    // 控制行在上面已 reparent 进状态栏，不受这里影响；两张表只会在弹窗里出现
    //（见 EtherCatMonitor::buildUi 的说明）。
    m_monitor->hide();

    // 指令工具箱（右区默认页，与在线监控停靠复用）
    m_toolDock = new QDockWidget(tr("工具箱"), this);
    m_toolDock->setObjectName(QStringLiteral("toolboxDock"));
    m_toolbox = new ToolboxWidget(this);
    m_toolDock->setWidget(m_toolbox);
    addDockWidget(Qt::RightDockWidgetArea, m_toolDock);
    m_toolDock->raise();
    resizeDocks({m_toolDock}, {340}, Qt::Horizontal);

    // 微分监视器（底区，与消息/调试同区堆叠，默认收起）：登记 BOOL 变量，
    // 运行期按快照帧计上升/下降沿。三条快照通路（在线轮询 / 指令测试面板 /
    // 调试会话每周期）都往它嘴里喂，见 onMonitorVars / feedEdgeMonitorFromDebug。
    m_edgeDock = new QDockWidget(tr("微分监视器"), this);
    m_edgeDock->setObjectName(QStringLiteral("edgeMonitorDock"));
    m_edgeMon = new EdgeMonitorPanel(m_edgeDock);
    m_edgeMon->SetVariableProvider(
        [this] { return EdgeMonitorCandidates(m_doc); });
    m_edgeMon->SetTaskResolver(
        [this](const QString& var) { return EdgeMonitorTaskOf(m_doc, var); });
    connect(m_edgeMon, &EdgeMonitorPanel::entriesChanged,
            this, [this] { setDirty(true); });
    // 批 DE：启动微分监视时立即补喂最新快照建立基线，并失效帧指纹，防止稳态下吞掉第一枚边沿
    connect(m_edgeMon, &EdgeMonitorPanel::monitorStarted, this, [this] {
        if (m_edgeMon == nullptr) return;
        if (m_dbgMode == DbgMode::Sim && m_dbg != nullptr && m_dbg->Active() &&
            !m_lastDbgNumeric.empty()) {
            m_edgeMon->FeedSnapshot(m_lastDbgNumeric);
        } else if (m_monitorState && !m_lastMonNumeric.empty()) {
            m_edgeMon->FeedSnapshot(m_lastMonNumeric);
        }
        if (m_monitor != nullptr) m_monitor->InvalidateFrameCache();
    });
    m_edgeDock->setWidget(m_edgeMon);
    addDockWidget(Qt::BottomDockWidgetArea, m_edgeDock);
    tabifyDockWidget(m_dbgDock, m_edgeDock);
    m_edgeDock->hide();

    // 独立调试流程控制面板（底区，与调试面板同区堆叠，默认收起，视图菜单可开关；对齐 §3.6 ④）
    m_flowDock = new QDockWidget(tr("流程控制"), this);
    m_flowDock->setObjectName(QStringLiteral("debugFlowDock"));
    DebugFlowActions flowActs;
    flowActs.start = m_actStart;
    flowActs.cont = m_actContinue;
    flowActs.stepCycle = m_actStep;
    flowActs.stepLine = m_actStepLine;
    flowActs.runToCursor = m_actRunToCursor;
    flowActs.stop = m_actStop;
    flowActs.bpToggle = m_actBpToggle;
    flowActs.bpDisable = m_actBpDisable;
    flowActs.writeVal = m_actWriteVal;
    flowActs.forceVal = m_actForceVal;
    m_flowPanel = new DebugFlowPanel(flowActs, m_flowDock);
    m_flowPanel->setObjectName(QStringLiteral("debugFlowPanel"));
    m_flowDock->setWidget(m_flowPanel);
    addDockWidget(Qt::BottomDockWidgetArea, m_flowDock);
    tabifyDockWidget(m_dbgDock, m_flowDock);
    m_flowDock->hide();

    // SFC 运行期标志面板（底区，与微分监视器同区堆叠，默认收起）：CODESYS
    // FlagDefinition 15 项里的 12 个已实现项各一行，值列随快照帧刷新（BOOL 读
    // 数值帧、STRING 读文本帧）；输入标志（Init/Reset/QuitError/Pause/Tip/
    // TipMode/EnableLimit）带置/清按钮 = 在线态 SFC 工具条的对等物。喂帧见
    // onMonitorVars / feedEdgeMonitorFromDebug（与画布点灯同一帧）；写值交回
    // writeOrForceVar —— 与 FBD 画布写值/画布置步同一出口，不复算分发。
    m_sfcFlagDock = new QDockWidget(tr("SFC 标志"), this);
    m_sfcFlagDock->setObjectName(QStringLiteral("sfcFlagDock"));
    m_sfcFlags = new SfcFlagPanel(m_sfcFlagDock);
    m_sfcFlags->setObjectName(QStringLiteral("sfcFlagPanel"));
    // 面板读值与下面写值走**同一个**解析出口（工程声明表命中同名变量时 CODESYS 的语义是
    // "标志即变量"，读写都落那个工程变量；没命中才落内部槽）。
    m_sfcFlags->setSlotResolver([this](const QString& p, ladderapp::SfcFlag f, QString* why) {
        return SfcFlagEffectiveName(m_doc, p, f, why);
    });
    connect(m_sfcFlags, &SfcFlagPanel::flagWriteRequested, this,
            [this](const QString& pou, ladderapp::SfcFlag flag, bool on) {
                QString why;
                const QString name = SfcFlagEffectiveName(m_doc, pou, flag, &why);
                if (name.isEmpty()) {
                    // 同名但类型不符（CODESYS 判"标志与同名工程变量必须同型"）：点名，
                    // 不拿内部槽的名字去写一格不存在的变量
                    m_sfcFlags->ShowNote(tr("写入被拒：%1").arg(why));
                    return;
                }
                QString rwhy;
                if (!writeOrForceVar(
                        name, on ? QStringLiteral("TRUE")
                                 : QStringLiteral("FALSE"),
                        /*force=*/false, &rwhy)) {
                    // 诚实回绝：离线/无运行时时不静默丢（与画布写值同口径）
                    m_sfcFlags->ShowNote(tr("写入被拒：%1").arg(rwhy));
                    return;
                }
                m_sfcFlags->ShowNote(
                    tr("已写入 %1 = %2")
                        .arg(name, on ? QStringLiteral("TRUE")
                                      : QStringLiteral("FALSE")));
                // 写完推一帧：本地调试停在断点上不会自己前进，"点了没反应"
                // 会被读成"没写进去"
                pushForceMarks();
                if (m_dbg != nullptr && m_dbg->Active()) refreshDebugVars();
            });
    m_sfcFlagDock->setWidget(m_sfcFlags);
    addDockWidget(Qt::BottomDockWidgetArea, m_sfcFlagDock);
    tabifyDockWidget(m_edgeDock, m_sfcFlagDock);
    m_sfcFlagDock->hide();
    connect(m_sfcFlagDock, &QDockWidget::visibilityChanged, this, [this](bool vis) {
        if (!vis) return;
        refreshSfcFlagsForCurrentTab();
        if (m_monitor != nullptr) m_monitor->InvalidateFrameCache();
    });

    // 基础指令测试面板（右区，默认隐藏）。它自己起虚拟 PLC 子进程并按 LA1 连，
    // 所以不依赖工程是否已装载；objectName 是给 --uitest 的 findChild 用的。
    m_biDock = new QDockWidget(tr("指令测试"), this);
    m_biDock->setObjectName(QStringLiteral("basicInstrDock"));
    m_biPanel = new BasicInstrPanel(m_biDock);
    m_biDock->setWidget(m_biPanel);
    addDockWidget(Qt::RightDockWidgetArea, m_biDock);
    tabifyDockWidget(m_toolDock, m_biDock);
    m_biDock->hide();

#ifdef LADDER_ENABLE_AI
    // AI 助手嵌入式停靠页（右区，默认隐藏；首次展开时按需懒加载 MVAIChat + WebEngine）
    m_aiDock = new QDockWidget(tr("AI 助手"), this);
    m_aiDock->setObjectName(QStringLiteral("aiChatDock"));
    {
        auto* placeholder = new QLabel(tr("正在初始化 AI 助手…"), m_aiDock);
        placeholder->setAlignment(Qt::AlignCenter);
        m_aiDock->setWidget(placeholder);
    }
    addDockWidget(Qt::RightDockWidgetArea, m_aiDock);
    tabifyDockWidget(m_toolDock, m_aiDock);
    m_aiDock->hide();
    connect(m_aiDock, &QDockWidget::visibilityChanged, this, [this](bool visible) {
        if (visible) ensureAiAssistantInitialized();
    });
#endif
    // 面板跑测时读到的变量快照 -> LD 方块芯片 / ST 内联芯片 / 声明表「值」列。
    // 走的是与在线运行同一条显示通路，所以面板一按，梯形图上就看到带电。
    connect(m_biPanel, &BasicInstrPanel::varsUpdated,
            this, &EditorWindow::onMonitorVars);
    // 工具菜单：原"在线监控"面板开关没了，改为两张按需弹窗的入口（轴状态/IO 位，
    // 表还在只是不再常驻右区）
    if (m_toolMenu != nullptr && m_monitor != nullptr) {
        m_toolMenu->addAction(tr("EtherCAT 轴状态…"), this,
                              [this] { m_monitor->ShowAxesDialog(); });
        m_toolMenu->addAction(tr("EtherCAT IO 位…"), this,
                              [this] { m_monitor->ShowIoDialog(); });
    }
    // 视图菜单：所有停靠面板的开关（面板被关掉后有统一恢复入口）
    if (m_viewMenu != nullptr) {
        auto addDockToggle = [this](QDockWidget* dock, const QString& text,
                                    const char* icon) {
            if (dock == nullptr)
                return;
            QAction* a = dock->toggleViewAction();
            a->setText(text);
            SetMenuIcon(a, icon);
            m_viewMenu->addAction(a);
        };
        addDockToggle(left, tr("设备树"), "device");
        addDockToggle(m_toolDock, tr("工具箱"), "toolbox_panel");
        addDockToggle(m_biDock, tr("指令测试"), "basic");
        addDockToggle(m_aiDock, tr("AI 助手"), "ai_assistant");
        addDockToggle(msg, tr("消息面板"), "msg_panel");
        addDockToggle(m_dbgDock, tr("调试面板"), "debug_panel");
        addDockToggle(m_edgeDock, tr("微分监视器"), "tb_monitor");
        addDockToggle(m_sfcFlagDock, tr("SFC 标志"), "pou_sfc");
        addDockToggle(m_flowDock, tr("流程控制"), "tb_step");
        // A "connect/disconnect runtime" button used to hang at this spot. Runtime control now lives
        // in the toolbar's connect & run (which owns F9) plus the status-bar runtime widgets; the
        // Online menu keeps login/logout (Alt+F8 / Ctrl+F8) as in CODESYS.
    }
    syncMonitor();
    updateMonitorState();
}

void EditorWindow::buildDebugPanel()
{
    m_dbg = new StDebugger(this);

    auto* panel = new QWidget(this);
    auto* lay = new QVBoxLayout(panel);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->setSpacing(4);

    auto* tools = new QHBoxLayout;
    m_btnStart = new QPushButton(tr("启动"), panel);
    m_btnContinue = new QPushButton(tr("继续"), panel);
    m_btnStep = new QPushButton(tr("单周期"), panel);
    m_btnStepLine = new QPushButton(tr("单行"), panel);
    m_btnStop = new QPushButton(tr("停止"), panel);
    connect(m_btnStart, &QPushButton::clicked, this,
            &EditorWindow::startDebugFromTarget);
    connect(m_btnContinue, &QPushButton::clicked, this, &EditorWindow::debugContinue);
    connect(m_btnStep, &QPushButton::clicked, this, &EditorWindow::debugStepCycle);
    connect(m_btnStepLine, &QPushButton::clicked, this, &EditorWindow::debugStepLine);
    connect(m_btnStop, &QPushButton::clicked, this, &EditorWindow::stopDebug);
    m_dbgState = new QLabel(tr("未调试"), panel);
    // objectName 给 --devdbg/--uitest 的 findChild 定位用（与指令测试面板同一约定）
    m_dbgState->setObjectName(QStringLiteral("dbgState"));
    tools->addWidget(m_btnStart);
    tools->addWidget(m_btnContinue);
    tools->addWidget(m_btnStep);
    tools->addWidget(m_btnStepLine);
    tools->addWidget(m_btnStop);
    tools->addWidget(m_dbgState, 1);
    lay->addLayout(tools);

    // 目标：本机仿真（内嵌 irvm）还是设备（LA1 远程调试）。设备项未连接时置灰但
    // 保留在列表里 —— "为什么不能选设备"比"根本没有这一项"更好回答。
    auto* targetRow = new QHBoxLayout;
    targetRow->addWidget(new QLabel(tr("目标:"), panel));
    m_dbgTarget = new QComboBox(panel);
    m_dbgTarget->addItem(tr("本机仿真"));
    m_dbgTarget->addItem(tr("设备（未连接）"));
    m_dbgTarget->setToolTip(tr("本机仿真 = 编辑器内嵌解释器跑一遍；"
                               "设备 = 经 LA1 在已连接的 runtime 里断点/单步"));
    connect(m_dbgTarget, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                refreshBreakpointList();
                updateDebugUi();
            });
    targetRow->addWidget(m_dbgTarget, 1);
    m_dbgTarget->setObjectName(QStringLiteral("dbgTarget"));
    m_dbgBpState = new QLabel(panel);
    m_dbgBpState->setObjectName(QStringLiteral("dbgBpState"));
    m_dbgBpState->setStyleSheet(QStringLiteral("color:#8a8a8a;"));
    targetRow->addWidget(m_dbgBpState, 2);
    lay->addLayout(targetRow);

    // 断点汇总（跨 POU）：ST/IL 的断点在各自 gutter 上点，这里只做汇总与下发入口。
    // 没有这一处，设备侧断点就没有可见的落点（LD/FBD 还没有就地断点 UI）。
    auto* bpRow = new QHBoxLayout;
    m_dbgBpTable = new QTableWidget(0, 2, panel);
    m_dbgBpTable->setObjectName(QStringLiteral("dbgBpTable"));
    m_dbgBpTable->setHorizontalHeaderLabels({tr("POU"), tr("位置")});
    m_dbgBpTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_dbgBpTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    m_dbgBpTable->verticalHeader()->setVisible(false);
    m_dbgBpTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_dbgBpTable->setMaximumHeight(96);
    // the ST/IL column holds doc lines, FBD/SFC hold canvas element ids (the one F9 marked). Both
    // coordinate systems fold into (seg,pc) on the way to the device: lines through opDocLines,
    // element keys through opElements (the same ownership table the local session uses, so a device
    // run and a local run stop on the same Op).
    m_dbgBpTable->setToolTip(tr("ST/IL 按源码行、FBD/SFC 按画布元素（选中后 F9 切换）；"
                                "设备调试按下载期固化的映射把两者换算成段内指令号下发"));
    bpRow->addWidget(m_dbgBpTable, 1);
    auto* bpBtns = new QVBoxLayout;
    m_btnBpSend = new QPushButton(tr("下发断点"), panel);
    m_btnBpClear = new QPushButton(tr("清除全部"), panel);
    m_btnBpSend->setToolTip(tr("把当前断点表换算成 (seg,pc) 下发到设备（LA1 0x0090）"));
    m_btnBpClear->setToolTip(tr("清空所有 POU 的断点，并清掉设备侧已下发的断点"));
    connect(m_btnBpSend, &QPushButton::clicked, this, [this] {
        if (m_dbgMode == DbgMode::Remote) {
            sendBreakpointsToDevice();
            return;
        }
        statusBar()->showMessage(
            tr("断点在启动设备调试时下发；本机仿真的断点走调试会话自己的换算"), 8000);
    });
    connect(m_btnBpClear, &QPushButton::clicked, this, [this] {
        clearAllBreakpoints();
    });
    bpBtns->addWidget(m_btnBpSend);
    bpBtns->addWidget(m_btnBpClear);
    bpBtns->addStretch(1);
    bpRow->addLayout(bpBtns);
    lay->addLayout(bpRow);

    // 监视表达式输入行（Watch 1..4 的最小形态）：任意只读表达式，回车即加。
    // 求值规则见 editor/ExprEval（纯函数、有独立单测）；这里只负责输入与展示。
    {
        auto* watchRow = new QHBoxLayout;
        watchRow->addWidget(new QLabel(tr("监视表达式"), panel));
        m_watchExprInput = new QLineEdit(panel);
        m_watchExprInput->setObjectName(QStringLiteral("watchExprInput"));
        m_watchExprInput->setPlaceholderText(
            tr("例：Motor1_Speed > 100  或  ABS(Axis1.Pos - Axis1.Target) < 0.5  或  MAX(A, B)"));
        // 函数名单写在这里：名字猜不出来，而监视窗里最常打错的正是名字与实参个数。
        m_watchExprInput->setToolTip(
            tr("支持 IEC 标准函数：ABS/SQRT/TRUNC/ROUND/CEIL/FLOOR、"
               "SIN/COS/TAN/ASIN/ACOS/ATAN/EXP/LN/LOG/EXPT、"
               "MIN/MAX/LIMIT/SEL/GATE/MUX、SHL/SHR/ROL/ROR、"
               "LEN/FIND/CONCAT/LEFT/RIGHT/MID/INSERT/DELETE/REPLACE、"
               "类型转换（INT_TO_REAL、TO_WORD 等）"));
        m_watchExprInput->setClearButtonEnabled(true);
        watchRow->addWidget(m_watchExprInput, 1);
        auto* addWatch = new QPushButton(tr("添加"), panel);
        addWatch->setObjectName(QStringLiteral("watchExprAdd"));
        addWatch->setToolTip(tr("把表达式加进监视表（只读；右键可删除）"));
        watchRow->addWidget(addWatch);
        lay->addLayout(watchRow);
        auto addExpr = [this] {
            if (m_watchExprInput == nullptr) return;
            const QString e = m_watchExprInput->text().trimmed();
            if (e.isEmpty()) return;
            if (m_watchExprs.contains(e)) {
                statusBar()->showMessage(tr("监视表达式已存在：%1").arg(e), 4000);
                return;
            }
            m_watchExprs << e;
            m_watchExprInput->clear();
            // 没有会话时表是空的（值来自解释器快照），先记下并说清什么时候能看到
            if (m_dbg == nullptr || !m_dbg->Active()) {
                statusBar()->showMessage(
                    tr("已记录监视表达式 '%1'，启动调试后显示结果").arg(e), 5000);
                return;
            }
            refreshDebugVars();
        };
        connect(addWatch, &QPushButton::clicked, this, addExpr);
        connect(m_watchExprInput, &QLineEdit::returnPressed, this, addExpr);
    }

    // 变量监视表：变量 | 值（双击改值 = 强制）| 强制标记（右键解除）
    // 支持从 LD 画布 / 变量表直接拖入操作数（kLdOperandMime 或纯文本）加入监视表达式。
    // 设备调试时这张表是空的：表里的值来自内嵌解释器的快照，设备变量在设备管理器
    // 「状态」页看 —— 两种来源的值混在一张表里，"这个值是从哪儿来的"就无法回答。
    class WatchVarTable : public QTableWidget {
    public:
        std::function<void(const QString&)> onOperandDrop;
        explicit WatchVarTable(QWidget* parent) : QTableWidget(0, 3, parent) {
            setAcceptDrops(true);
            viewport()->setAcceptDrops(true);
            viewport()->installEventFilter(this);
            setDragDropMode(QAbstractItemView::DropOnly);
            setDefaultDropAction(Qt::CopyAction);
        }
        static QString extract(const QMimeData* md) {
            if (md == nullptr) return {};
            if (md->hasFormat(QLatin1String(kLdOperandMime)))
                return QString::fromUtf8(md->data(QLatin1String(kLdOperandMime))).trimmed();
            if (md->hasText())
                return md->text().trimmed().section(QLatin1Char('\n'), 0, 0).trimmed();
            return {};
        }
    protected:
        bool eventFilter(QObject* obj, QEvent* e) override {
            if (obj == viewport()) {
                if (e->type() == QEvent::DragEnter) {
                    auto* de = static_cast<QDragEnterEvent*>(e);
                    if (!extract(de->mimeData()).isEmpty()) {
                        de->acceptProposedAction();
                        return true;
                    }
                } else if (e->type() == QEvent::DragMove) {
                    auto* de = static_cast<QDragMoveEvent*>(e);
                    if (!extract(de->mimeData()).isEmpty()) {
                        de->acceptProposedAction();
                        return true;
                    }
                } else if (e->type() == QEvent::Drop) {
                    auto* de = static_cast<QDropEvent*>(e);
                    const QString expr = extract(de->mimeData());
                    if (!expr.isEmpty()) {
                        if (onOperandDrop) onOperandDrop(expr);
                        de->acceptProposedAction();
                        return true;
                    }
                }
            }
            return QTableWidget::eventFilter(obj, e);
        }
        void dragEnterEvent(QDragEnterEvent* e) override {
            if (!extract(e->mimeData()).isEmpty()) {
                e->acceptProposedAction();
                return;
            }
            QTableWidget::dragEnterEvent(e);
        }
        void dragMoveEvent(QDragMoveEvent* e) override {
            if (!extract(e->mimeData()).isEmpty()) {
                e->acceptProposedAction();
                return;
            }
            QTableWidget::dragMoveEvent(e);
        }
        void dropEvent(QDropEvent* e) override {
            const QString expr = extract(e->mimeData());
            if (!expr.isEmpty()) {
                if (onOperandDrop) onOperandDrop(expr);
                e->acceptProposedAction();
                return;
            }
            QTableWidget::dropEvent(e);
        }
    };
    auto* watchTbl = new WatchVarTable(panel);
    watchTbl->onOperandDrop = [this](const QString& e) {
        if (e.isEmpty()) return;
        if (m_watchExprs.contains(e)) {
            statusBar()->showMessage(tr("监视表达式已存在：%1").arg(e), 4000);
            return;
        }
        m_watchExprs << e;
        if (m_dbg == nullptr || !m_dbg->Active()) {
            statusBar()->showMessage(
                tr("已记录监视表达式 '%1'，启动调试后显示结果").arg(e), 5000);
            return;
        }
        refreshDebugVars();
    };
    m_dbgVars = watchTbl;
    m_dbgVars->setObjectName(QStringLiteral("dbgVars"));
    m_dbgVars->setToolTip(tr("本机仿真：内嵌解释器的变量快照（双击改值 = 强制）。"
                             "设备调试：设备侧 GetVars 快照（写值走 POU 声明表「值」"
                             "列 = ForceVars；这里右键可撤除强制）"));
    m_dbgVars->setHorizontalHeaderLabels({tr("变量"), tr("值"), tr("强制")});
    m_dbgVars->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_dbgVars->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_dbgVars->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    m_dbgVars->verticalHeader()->setVisible(false);
    m_dbgVars->setEditTriggers(QAbstractItemView::DoubleClicked);
    m_dbgVars->setMinimumHeight(120);
    connect(m_dbgVars, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (m_dbgVarUpdating || it->column() != 1) return;
        if (m_dbgVars->item(it->row(), 0) == nullptr) return;
        const QString name = m_dbgVars->item(it->row(), 0)->text();
        // 原来这里只认 toLongLong：REAL/LREAL/STRING 一律"非法"，敲进去的字被静默
        // 还原、还不给任何提示；而且会话没起来时 else 分支的 refreshDebugVars()
        // 会在 !Active() 处提前返回，垃圾文本就留在格子里不还原。
        // 现在交给 StDebugger::ForceVar 按槽位形态分流，并把失败原因报出来。
        if (m_dbg != nullptr && m_dbg->Active()) {
            std::string why;
            if (!m_dbg->ForceVar(name, it->text(), why)) {
                statusBar()->showMessage(
                    tr("强制 %1 失败：%2").arg(name, QString::fromStdString(why)), 6000);
            }
            refreshDebugVars();  // 回读规范化显示（含被拒时还原）
            return;
        }
        statusBar()->showMessage(tr("调试会话未运行，无法强制 %1").arg(name), 4000);
        m_dbgVarUpdating = true;
        it->setText(QString());
        m_dbgVarUpdating = false;
    });
    // 监视表上"双击=强制"有入口，解除却只能去设备管理器的强制页 —— 而那条路要走
    // LA1 连接，仿真调试时根本没有。这里补右键：已强制的行可单条解除，或全部解除。
    // 设备调试态走同一个右键，但落到设备侧的 ReleaseForce（0x0015）上。
    m_dbgVars->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_dbgVars, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        const bool remote = m_dbgMode == DbgMode::Remote;
        const int row = m_dbgVars->rowAt(pos.y());
        // 监视表达式行（排在表头最前）只提供"删除"：它不是变量，谈不上强制/解除
        if (row >= 0 && row < m_watchExprs.size()) {
            QMenu exprMenu(m_dbgVars);
            QAction* del = exprMenu.addAction(tr("删除监视表达式 '%1'")
                                                  .arg(m_watchExprs.at(row)));
            if (exprMenu.exec(m_dbgVars->viewport()->mapToGlobal(pos)) == del) {
                m_watchExprs.removeAt(row);
                refreshDebugVars();
            }
            return;
        }
        if (!remote && (m_dbg == nullptr || !m_dbg->Active())) return;
        QTableWidgetItem* nameIt = row < 0 ? nullptr : m_dbgVars->item(row, 0);
        const QJsonObject devForces =
            remote ? m_devicePage->ForceMapJson() : QJsonObject();
        const bool forcedHere =
            nameIt != nullptr &&
            (remote ? !devForces.value(nameIt->text()).toString().isEmpty()
                    : m_dbg->IsForced(nameIt->text()));
        const bool anyForced = remote ? !devForces.isEmpty() : m_dbg->ForcedCount() > 0;
        QMenu menu(m_dbgVars);
        QAction* releaseOne = nullptr;
        if (nameIt != nullptr) {
            releaseOne = menu.addAction(AppIcons::Get(QStringLiteral("release_force")),
                                        tr("解除强制 '%1'").arg(nameIt->text()));
            releaseOne->setEnabled(forcedHere);
        }
        QAction* releaseAll = menu.addAction(AppIcons::Get(QStringLiteral("release_force")),
                                             tr("全部解除强制"));
        releaseAll->setEnabled(anyForced);
        QAction* picked = menu.exec(m_dbgVars->viewport()->mapToGlobal(pos));
        if (picked == nullptr) return;
        if (remote) {
            if (picked == releaseOne) {
                const QString name = nameIt->text();
                m_devicePage->RequestReleaseForce(
                    name, [this, name](bool ok, const QString& note) {
                        statusBar()->showMessage(
                            ok ? tr("已撤除设备侧 %1 的强制").arg(name)
                               : tr("撤除设备侧强制 %1 未生效：%2").arg(name, note),
                            6000);
                        onDeviceVarsSnapshot();   // 标记立刻回读，不等下一轮 1s 轮询
                    });
            } else if (picked == releaseAll) {
                m_devicePage->RequestReleaseAllForces([this](bool ok, const QString& note) {
                    statusBar()->showMessage(
                        ok ? tr("已撤除设备侧 %1 处强制").arg(note)
                           : tr("撤除设备侧全部强制未生效：%1").arg(note),
                        6000);
                    onDeviceVarsSnapshot();
                });
            }
            return;
        }
        if (picked == releaseOne) {
            if (!m_dbg->ReleaseForce(nameIt->text())) {
                statusBar()->showMessage(
                    tr("解除强制 %1 失败：该变量当前不是强制态").arg(nameIt->text()), 5000);
            }
        } else if (picked == releaseAll) {
            m_dbg->ReleaseAll();
        }
        refreshDebugVars();
    });
    lay->addWidget(m_dbgVars);

    panel->setObjectName(QStringLiteral("debugPanel"));
    m_dbgPanelWidget = panel;
    // 设备调试轮询：只在远程调试态跑（200ms，够跟手又不至于把设备问出噪音）
    m_devDbgPoll = new QTimer(this);
    m_devDbgPoll->setInterval(200);
    connect(m_devDbgPoll, &QTimer::timeout, this, &EditorWindow::pollDeviceDebugStatus);
    refreshBreakpointList();
}

//-----------------------------------------------------------------------------
// 状态栏 / dirty / 梯形图轮询
//-----------------------------------------------------------------------------
void EditorWindow::setDirty(bool dirty)
{
    ++m_docVersion;
    if (m_sfcFlags != nullptr) m_sfcFlags->InvalidateSlots();
    if (!dirty) m_stSupportSyncedAll = false;
    if (m_dirty == dirty)
        return;
    m_dirty = dirty;
    // 编辑一旦发生，下载期固化的调试映射就可能整体错位（增删 POU、改 ST 行数都会
    // 挪动行基），拿它下发的断点会落到别的指令上。作废是**粘**的：再保存也不恢复，
    // 只有重新下载才产生与设备里跑的程序同源的新映射。
    if (dirty) invalidateRemoteImage(tr("工程已修改，映射与设备里跑的程序不再同源"));
    updateTitleBar();
    emit projectDirtyChanged(m_dirty);
}

void EditorWindow::updateTitleBar()
{
    // 启动后尚未新建/打开工程：标题不带工程名，别让人以为已经有个空工程
    if (m_filePath.isEmpty() && m_doc.pous.empty()) {
        setWindowTitle(tr("LadderApp"));
        m_pathLabel->setText(tr("工程: 未打开（Ctrl+N 新建 / Ctrl+O 打开）"));
        m_stateLabel->setText(QString());
        m_explorer->SetProjectName(QString());
        // 消息面板「工程」列同一来源（对侧该列显示工程名）
        if (m_msgs != nullptr) m_msgs->SetProjectName(QString());
        if (m_edgeMon != nullptr) m_edgeMon->SetAppName(QString());
        return;
    }
    const QString path = m_filePath.isEmpty()
                             ? tr("(未命名工程)")
                             : QDir::toNativeSeparators(m_filePath);
    setWindowTitle(tr("LadderApp — %1%2")
                       .arg(path, m_dirty ? tr(" [*]") : QString()));
    m_pathLabel->setText(tr("工程: %1").arg(path));
    m_stateLabel->setText(m_dirty ? tr("● 未保存") : tr("已保存"));
    // 设备树根节点 = 工程名（文件名去扩展名；未保存为空显示"未命名工程"）
    m_explorer->SetProjectName(m_filePath.isEmpty()
                                   ? QString()
                                   : QFileInfo(m_filePath).completeBaseName());
    // 消息面板「工程」列同一个来源
    if (m_msgs != nullptr)
        m_msgs->SetProjectName(m_filePath.isEmpty()
                                   ? QString()
                                   : QFileInfo(m_filePath).completeBaseName());
    // 微分监视器顶栏的"应用名"跟同一来源（GX 顶栏显示的是应用/工程名）
    if (m_edgeMon != nullptr)
        m_edgeMon->SetAppName(m_filePath.isEmpty()
                                  ? QString()
                                  : QFileInfo(m_filePath).completeBaseName());
}

// 设备树「故障诊断」= **设备侧**的诊断缓冲区（IEC 61131-5 的 diagnostic），不是本地
// 编译检查。以前这里跑一遍 checkSyntax 再把消息面板置前 —— 名字与内容对不上：设备
// 那边带码、同因合并计数、可确认可清除的条目，在 IDE 里一个入口都没有。
// 现在切到设备管理器的「故障诊断」页（GetDiag/AckDiag/ClearDiag），本地语法检查仍由
// 编译/检查（F7）那条路负责，两者不混。
void EditorWindow::showDiagnostics()
{
    openDeviceManager();
    if (m_devicePage != nullptr) m_devicePage->ShowDiagnostics();
}

void EditorWindow::showTrace()
{
    openDeviceManager();
    if (m_devicePage != nullptr) m_devicePage->ShowTrace();
}

// "资源使用表"：独立页签（不再往消息面板塞文本、不再覆盖 F7 检查结果）
void EditorWindow::showResourceUsage()
{
    openResourceTab();
}

void EditorWindow::openResourceTab()
{
    if (m_resPage != nullptr) {
        refreshResourceTab();
        m_tabs->setCurrentWidget(m_resPage);
        return;
    }
    auto* page = new QWidget;
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);
    // 与 MemoryDialog 共用记忆区主体面板：六区卡片（容量旋钮即划分）+ 定位清单
    auto* panel = new MemoryPanel(page);
    lay->addWidget(panel);
    m_resPanel = panel;
    m_resPage = page;
    connect(panel, &MemoryPanel::capacityChanged, this, [this] {
        m_doc.memory = m_resPanel->Result();
        setDirty(true);          // 划分随工程保存，下次装载按新容量校验
    });
    connect(panel, &MemoryPanel::refreshRequested, this, [this] {
        syncEditorsToDoc();      // "重新统计"前先把编辑器页签内容刷回文档
        refreshResourceTab();
    });
    const int index = m_tabs->addTab(page, AppIcons::Get(QStringLiteral("resources")),
                                     kResTabName);
    m_tabs->setTabToolTip(index, tr("资源使用表 · 记忆区划分与定位清单"));
    m_tabs->setCurrentIndex(index);
    refreshResourceTab();
}

void EditorWindow::closeResourceTab()
{
    if (m_resPage == nullptr) return;
    const int index = m_tabs->indexOf(m_resPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_resPage->deleteLater();
    m_resPage = nullptr;
    m_resPanel = nullptr;
}

void EditorWindow::refreshResourceTab()
{
    if (m_resPanel == nullptr) return;
    // 面板的数据源是 m_doc（全局表 + 各 POU 的 AT 定位变量），而编辑器页签里的
    // 声明改动只有 syncEditorsToDoc() 才进 m_doc。原来"切到资源使用表页签"这条
    // 自动路径直接 reload(m_doc)，看到的是上一次同步的旧快照 —— 刚在声明区敲的
    // `AT %MW…` 地址不会出现在表里；只有手点"重新统计"那条路径（它先 sync 了一次）
    // 才看得到。同一个面板两条刷新路径口径不一致，这里补齐。
    syncEditorsToDoc();
    m_resPanel->reload(m_doc);
}

// ---- 交叉引用表 ----
// 数据源是文档本身 + refreshStSupport 已经维护好的符号表（m_scope），所以这里
// 一次编译都不做：图形语言的 POU 也照收（只是给不到行号）。
void EditorWindow::openRenameVariable(const QString& initialName)
{
    syncEditorsToDoc();
    QDialog dlg(this);
    dlg.setWindowTitle(tr("重构：重命名变量"));
    dlg.setMinimumWidth(380);
    auto* lay = new QFormLayout(&dlg);
    auto* scopeBox = new QComboBox(&dlg);
    scopeBox->addItem(tr("全局作用域（全工程同步）"), QString());
    const QString curPou = currentPouName();
    int curPouIdx = -1;
    for (const auto& p : m_doc.pous) {
        const QString pn = QString::fromStdString(p.name);
        scopeBox->addItem(tr("POU: %1").arg(pn), pn);
        if (!curPou.isEmpty() && pn.compare(curPou, Qt::CaseInsensitive) == 0)
            curPouIdx = scopeBox->count() - 1;
    }
    auto* oldEdit = new QLineEdit(&dlg);
    oldEdit->setPlaceholderText(tr("原变量名（区分标识符边界，不区分大小写）"));
    if (!initialName.trimmed().isEmpty()) {
        oldEdit->setText(initialName.trimmed());
        // 若当前 POU 声明了该局部变量则预选当前 POU，否则保留全局作用域
        if (curPouIdx >= 0) {
            if (PouDeclPane* dp = declPaneOf(curPou); dp != nullptr && dp->HasVar(initialName.trimmed()))
                scopeBox->setCurrentIndex(curPouIdx);
        }
    }
    auto* newEdit = new QLineEdit(&dlg);
    newEdit->setPlaceholderText(tr("新变量名（合法 IEC 标识符）"));
    lay->addRow(tr("作用域:"), scopeBox);
    lay->addRow(tr("原变量名:"), oldEdit);
    lay->addRow(tr("新变量名:"), newEdit);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    lay->addRow(btns);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (!initialName.trimmed().isEmpty()) newEdit->setFocus();
    if (dlg.exec() != QDialog::Accepted) return;
    QString why;
    if (!renameVariable(oldEdit->text().trimmed(), newEdit->text().trimmed(),
                        scopeBox->currentData().toString(), &why)) {
        QMessageBox::warning(this, tr("重命名变量失败"),
                             why.isEmpty() ? tr("无法重命名该变量。") : why);
    }
}

void EditorWindow::openStaticAnalysis()
{
    syncEditorsToDoc();
    if (!m_scopeReady) refreshStSupport();
    auto runNow = [this]() -> StaticReport {
        syncEditorsToDoc();
        refreshStSupport();
        return RunStaticAnalysis(m_doc, m_scope);
    };
    StaticAnalysisDialog dlg(RunStaticAnalysis(m_doc, m_scope), runNow, this);
    connect(&dlg, &StaticAnalysisDialog::jumpToPou, this, [this](const QString& pou) {
        openPouTab(pou);
    });
    dlg.exec();
}

void EditorWindow::openGitControl()
{
    const QString workDir = m_filePath.isEmpty()
                                ? QDir::currentPath()
                                : QFileInfo(m_filePath).absolutePath();
    GitControlDialog dlg(workDir, this);
    dlg.exec();
}

void EditorWindow::openHelpManual()
{
    HelpManualDialog dlg(QString(), this);
    dlg.exec();
}

void EditorWindow::openPlcTestManager()
{
    syncEditorsToDoc();
    const QString incDir = m_filePath.isEmpty()
                               ? QString()
                               : QFileInfo(m_filePath).absolutePath();
    auto runner = [this, incDir](const QVector<PlcTestCase>& cases) -> PlcTestSuiteReport {
        syncEditorsToDoc();
        return RunPlcTestSuite(m_doc, incDir, cases);
    };
    PlcTestManagerDialog dlg(m_plcTestCases, runner, this);
    dlg.SetProgressRunner([this, incDir](const QVector<PlcTestCase>& cases,
                                         const PlcTestProgressFn& onProgress) -> PlcTestSuiteReport {
        syncEditorsToDoc();
        return RunPlcTestSuite(m_doc, incDir, cases, onProgress);
    });
    dlg.exec();
    m_plcTestCases = dlg.Cases();
}

void EditorWindow::configureProjectProtection()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("工程保护（口令加密）"));
    dlg.resize(420, 210);
    auto* root = new QVBoxLayout(&dlg);
    auto* stateLbl = new QLabel(
        m_projectPassword.isEmpty()
            ? tr("当前状态：未加密（明文 JSON 保存）")
            : tr("当前状态：已启用口令保护（保存时使用 PBKDF2 + HMAC-SHA256 认证加密）"),
        &dlg);
    stateLbl->setWordWrap(true);
    root->addWidget(stateLbl);

    auto* form = new QFormLayout;
    auto* pass1 = new QLineEdit(&dlg);
    pass1->setEchoMode(QLineEdit::Password);
    pass1->setPlaceholderText(tr("至少 4 个字符"));
    auto* pass2 = new QLineEdit(&dlg);
    pass2->setEchoMode(QLineEdit::Password);
    form->addRow(tr("新工程口令:"), pass1);
    form->addRow(tr("确认口令:"), pass2);
    root->addLayout(form);

    auto* row = new QHBoxLayout;
    auto* clearBtn = new QPushButton(tr("解除口令保护"), &dlg);
    clearBtn->setEnabled(!m_projectPassword.isEmpty());
    row->addWidget(clearBtn);
    row->addStretch();
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    row->addWidget(btns);
    root->addLayout(row);

    bool cleared = false;
    connect(clearBtn, &QPushButton::clicked, &dlg, [&] {
        cleared = true;
        dlg.accept();
    });
    connect(btns, &QDialogButtonBox::accepted, &dlg, [&] {
        const QString p1 = pass1->text();
        if (p1.size() < static_cast<int>(ladderapp::kMinProjectPasswordLength)) {
            QMessageBox::warning(&dlg, dlg.windowTitle(), tr("工程口令至少 4 个字符。"));
            return;
        }
        if (p1 != pass2->text()) {
            QMessageBox::warning(&dlg, dlg.windowTitle(), tr("两次输入的口令不一致。"));
            return;
        }
        dlg.accept();
    });
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (dlg.exec() != QDialog::Accepted) return;
    if (cleared) {
        m_projectPassword.clear();
        setDirty(true);
        statusBar()->showMessage(tr("已解除工程口令保护，下次保存将恢复明文格式"), 5000);
    } else {
        m_projectPassword = pass1->text();
        setDirty(true);
        statusBar()->showMessage(tr("已设置工程口令保护，保存工程后生效"), 5000);
    }
}

void EditorWindow::openCrossRef(const QString& focusName)
{
    syncEditorsToDoc();
    openCrossRefTab();
    if (!m_scopeReady) {
        // 符号表还没出来（刚装载工程）：跑一次同步刷新，判据才不会漏掉变量
        refreshStSupport();
    }
    if (m_crossRef != nullptr) {
        m_crossRef->Rebuild(m_doc, m_scope);
        if (!focusName.isEmpty()) m_crossRef->FocusVariable(focusName);
    }
}

void EditorWindow::openCrossRefTab()
{
    if (m_crossRefPage == nullptr) {
        m_crossRef = new CrossRefPane(this);
        m_crossRefPage = m_crossRef;
        connect(m_crossRef, &CrossRefPane::jumpRequested, this,
                [this](const QString& pou, int line, const QString& element) {
                    openPouTab(pou);
                    const auto it = m_pouTabs.find(pou);
                    // LD：没有行号，但索引里算了机器定位（梯级 + 容器下标链），
                    // 双击引用应当**选中那个元件并滚到可见**（CODESYS 的交叉引用
                    // 跳转就是这个行为），而不是只把页签切过来让人自己数。
                    if (!element.isEmpty()) {
                        if (it != m_pouTabs.end()) {
                            if (auto* mc = qobject_cast<MainControl*>(it->second.editor)) {
                                int rung = 0;
                                QString lane;
                                if (ParseLdElement(element, &rung, &lane)) {
                                    const QByteArray laneUtf8 = lane.toUtf8();
                                    if (!mc->HighlightElement(rung - 1,
                                                              laneUtf8.constData())) {
                                        statusBar()->showMessage(
                                            tr("该引用在当前图上找不到（元件被删或图改过？"
                                               "）：梯级 %1").arg(rung),
                                            6000);
                                    }
                                }
                                mc->setFocus(Qt::OtherFocusReason);
                            }
                        }
                        return;
                    }
                    if (line <= 0) return;   // 图形语言但没有定位串：只开页签
                    if (it == m_pouTabs.end()) return;
                    if (auto* sp = qobject_cast<StPouEditor*>(it->second.editor)) {
                        sp->GotoLine(line);
                    } else if (auto* ie = qobject_cast<IlEditor*>(it->second.editor)) {
                        ie->GotoLine(line);
                        ie->setFocus();
                    } else if (auto* se = qobject_cast<StEditor*>(it->second.editor)) {
                        const QTextBlock b =
                            se->document()->findBlockByNumber(line - 1);
                        if (!b.isValid()) return;
                        se->setTextCursor(QTextCursor(b));
                        se->centerCursor();
                        se->setFocus();
                    }
                });
    }
    if (m_tabs->indexOf(m_crossRefPage) < 0) {
        const int index = m_tabs->addTab(
            m_crossRefPage, AppIcons::Get(QStringLiteral("search")), tr("交叉引用"));
        m_tabs->setTabToolTip(
            index, tr("交叉引用表 · 变量在全工程里的引用点（ST/IL 可跳到行列）"));
    }
    m_tabs->setCurrentWidget(m_crossRefPage);
}

void EditorWindow::closeCrossRefTab()
{
    if (m_crossRefPage == nullptr) return;
    const int index = m_tabs->indexOf(m_crossRefPage);
    if (index >= 0) m_tabs->removeTab(index);
    m_crossRefPage->deleteLater();
    m_crossRefPage = nullptr;
    m_crossRef = nullptr;
}

void EditorWindow::gotoDefinition(const QString& pouContext, const QString& ident)
{
    const QString id = ident.trimmed();
    if (id.isEmpty()) return;

    auto findLineInText = [&id](const QString& text) -> int {
        const QRegularExpression re(
            QStringLiteral("\\b%1\\b").arg(QRegularExpression::escape(id)),
            QRegularExpression::CaseInsensitiveOption);
        const QStringList lines = text.split(QLatin1Char('\n'));
        for (int i = 0; i < lines.size(); ++i) {
            if (re.match(lines[i]).hasMatch()) return i;
        }
        return -1;
    };

    // 1) 当前 POU（或成员宿主 POU）的局部声明
    QStringList scopeCandidates;
    if (!pouContext.isEmpty()) {
        scopeCandidates << pouContext;
        const QStringList parts = pouContext.split(QStringLiteral("::"));
        if (parts.size() >= 2 && !scopeCandidates.contains(parts[0]))
            scopeCandidates << parts[0];
    }
    for (const QString& ctx : scopeCandidates) {
        PouDeclPane* decl = declPaneOf(ctx);
        bool hasLocal = (decl != nullptr && decl->HasVar(id));
        if (!hasLocal && !ctx.contains(QStringLiteral("::"))) {
            if (const ladderapp::PouDoc* sp = m_doc.FindPou(ctx.toStdString())) {
                for (const auto& v : sp->vars) {
                    if (QString::fromStdString(v.name).compare(id, Qt::CaseInsensitive) == 0) {
                        openPouTab(ctx);
                        decl = declPaneOf(ctx);
                        hasLocal = (decl != nullptr);
                        break;
                    }
                }
            }
        }
        if (hasLocal && decl != nullptr) {
            if (const auto it = m_pouTabs.find(ctx); it != m_pouTabs.end())
                m_tabs->setCurrentWidget(it->second.page);
            if (decl->View() == 1 || !decl->MonitorMode()) {
                const int line = findLineInText(decl->DeclText());
                if (line >= 0) {
                    decl->GotoDeclLine(line);
                    statusBar()->showMessage(tr("已转到局部声明：%1.%2").arg(ctx, id), 4000);
                    return;
                }
            }
            decl->setFocus();
            statusBar()->showMessage(tr("已转到局部声明：%1.%2").arg(ctx, id), 4000);
            return;
        }
    }

    // 2) 全局变量表
    for (const auto& g : m_doc.globals) {
        if (QString::fromStdString(g.name).compare(id, Qt::CaseInsensitive) == 0) {
            openGlobalsTab();
            statusBar()->showMessage(tr("已转到全局变量：%1").arg(id), 4000);
            return;
        }
    }

    // 3) 工程 POU（PROGRAM / FUNCTION_BLOCK / FUNCTION / INTERFACE）
    for (const auto& p : m_doc.pous) {
        if (QString::fromStdString(p.name).compare(id, Qt::CaseInsensitive) == 0) {
            openPouTab(QString::fromStdString(p.name));
            statusBar()->showMessage(
                tr("已转到 POU：%1").arg(QString::fromStdString(p.name)), 4000);
            return;
        }
    }

    // 4) 数据类型（TYPE...END_TYPE）
    if (!m_doc.stTypes.empty()) {
        const QString typesText = QString::fromStdString(m_doc.stTypes);
        const QRegularExpression typeDeclRe(
            QStringLiteral("^\\s*%1\\s*:").arg(QRegularExpression::escape(id)),
            QRegularExpression::CaseInsensitiveOption |
                QRegularExpression::MultilineOption);
        const QRegularExpressionMatch m = typeDeclRe.match(typesText);
        if (m.hasMatch()) {
            openTypes();
            if (m_typesEditor != nullptr) {
                QTextCursor tc = m_typesEditor->textCursor();
                tc.setPosition(m.capturedStart());
                m_typesEditor->setTextCursor(tc);
                m_typesEditor->centerCursor();
                m_typesEditor->setFocus();
            }
            statusBar()->showMessage(tr("已转到数据类型：%1").arg(id), 4000);
            return;
        }
    }

    statusBar()->showMessage(tr("未找到 “%1” 的定义（可能是内置类型或标准库函数）").arg(id), 4000);
}

void EditorWindow::showTabContextMenu(const QPoint& pos)
{
    if (m_tabs == nullptr || m_tabs->tabBar() == nullptr) return;
    const int idx = m_tabs->tabBar()->tabAt(pos);
    if (idx < 0 || idx >= m_tabs->count()) return;

    QWidget* clickedPage = m_tabs->widget(idx);
    QString revealPou;
    for (const auto& [name, tab] : m_pouTabs) {
        if (tab.page == clickedPage) {
            revealPou = tab.isMember ? tab.ownerName : name;
            break;
        }
    }

    QMenu menu(this);
    QAction* actClose = menu.addAction(tr("关闭当前页签"));
    QAction* actCloseOthers = menu.addAction(tr("关闭其他页签"));
    actCloseOthers->setEnabled(m_tabs->count() > 1);
    QAction* actCloseRight = menu.addAction(tr("关闭右侧页签"));
    actCloseRight->setEnabled(idx + 1 < m_tabs->count());
    QAction* actCloseAll = menu.addAction(tr("关闭所有页签"));
    QAction* actReveal = nullptr;
    if (!revealPou.isEmpty() && m_explorer != nullptr) {
        menu.addSeparator();
        actReveal = menu.addAction(tr("在设备树中定位"));
    }

    QAction* chosen = menu.exec(m_tabs->tabBar()->mapToGlobal(pos));
    if (chosen == nullptr) return;
    if (chosen == actClose) {
        closeTabAt(idx);
    } else if (chosen == actCloseOthers) {
        QList<QWidget*> targets;
        for (int i = 0; i < m_tabs->count(); ++i)
            if (i != idx) targets << m_tabs->widget(i);
        for (QWidget* w : targets) {
            const int curIdx = m_tabs->indexOf(w);
            if (curIdx >= 0) closeTabAt(curIdx);
        }
    } else if (chosen == actCloseRight) {
        QList<QWidget*> targets;
        for (int i = idx + 1; i < m_tabs->count(); ++i)
            targets << m_tabs->widget(i);
        for (QWidget* w : targets) {
            const int curIdx = m_tabs->indexOf(w);
            if (curIdx >= 0) closeTabAt(curIdx);
        }
    } else if (chosen == actCloseAll) {
        closeAllEditors();
    } else if (chosen == actReveal && !revealPou.isEmpty() && m_explorer != nullptr) {
        if (m_explorerDock != nullptr) {
            m_explorerDock->show();
            m_explorerDock->raise();
        }
        m_explorer->RevealPou(revealPou);
    }
}

void EditorWindow::addRecentProject(const QString& path)
{
    if (path.isEmpty() || sQuiet_) return;
    const QString norm = QDir::toNativeSeparators(QFileInfo(path).absoluteFilePath());
    QSettings s;
    QStringList list = s.value(QStringLiteral("ui/recentProjects")).toStringList();
    for (int i = list.size() - 1; i >= 0; --i) {
        if (QDir::toNativeSeparators(QFileInfo(list[i]).absoluteFilePath())
                .compare(norm, Qt::CaseInsensitive) == 0)
            list.removeAt(i);
    }
    list.prepend(norm);
    while (list.size() > 10) list.removeLast();
    s.setValue(QStringLiteral("ui/recentProjects"), list);
    rebuildRecentMenu();
}

void EditorWindow::rebuildRecentMenu()
{
    if (m_recentMenu == nullptr) return;
    m_recentMenu->clear();
    const QStringList list =
        QSettings().value(QStringLiteral("ui/recentProjects")).toStringList();
    if (list.isEmpty()) {
        QAction* empty = m_recentMenu->addAction(tr("（无）"));
        empty->setEnabled(false);
        return;
    }
    for (int i = 0; i < list.size(); ++i) {
        const QString p = list[i];
        const QFileInfo fi(p);
        const QString numPrefix = (i < 9) ? QStringLiteral("&%1").arg(i + 1)
                                          : QStringLiteral("1&0");
        const QString label = QStringLiteral("%1 %2 — %3")
                                  .arg(numPrefix,
                                       fi.fileName(),
                                       QDir::toNativeSeparators(fi.absolutePath()));
        QAction* a = m_recentMenu->addAction(label);
        a->setToolTip(p);
        connect(a, &QAction::triggered, this, [this, p] {
            if (!QFileInfo::exists(p)) {
                QMessageBox::warning(this, tr("打开工程"),
                                     tr("工程文件已不存在，将从最近列表移除：\n%1").arg(p));
                QSettings s;
                QStringList cur = s.value(QStringLiteral("ui/recentProjects")).toStringList();
                cur.removeAll(p);
                s.setValue(QStringLiteral("ui/recentProjects"), cur);
                rebuildRecentMenu();
                return;
            }
            if (!confirmDiscard()) return;
            loadProjectFile(p);
        });
    }
    m_recentMenu->addSeparator();
    m_recentMenu->addAction(tr("清除最近记录"), this, [this] {
        QSettings().remove(QStringLiteral("ui/recentProjects"));
        rebuildRecentMenu();
    });
}

void EditorWindow::insertFromToolbox(const QString& id)
{
    if (id.startsWith(QStringLiteral("ld:"))) {
        bool ok = false;
        const int code = id.mid(3).toInt(&ok, 16);
        if (!ok) return;
        // LD 页外面套了一层"声明区 + 梯级"分栏，MainControl 是它的子控件
        auto* mc = m_tabs->currentWidget()
                   ? m_tabs->currentWidget()->findChild<MainControl*>()
                   : nullptr;
        if (mc == nullptr) {
            statusBar()->showMessage(tr("梯形图指令须在 LD 页签中使用"), 4000);
            return;
        }
        mc->ProcessMenu(code);
        return;
    }
    if (id.startsWith(QStringLiteral("fbd:"))) {
        QWidget* cur = m_tabs->currentWidget();
        for (const auto& [name, tab] : m_pouTabs) {
            (void)name;
            if (tab.page != cur) continue;
            if (auto* fe = qobject_cast<FbdEditor*>(tab.editor))
                fe->InsertAtViewCenter(id.mid(4));
            else
                statusBar()->showMessage(tr("FBD 图节点须在 FBD 页签中使用"), 4000);
            return;
        }
        statusBar()->showMessage(tr("FBD 图节点须在 FBD 页签中使用"), 4000);
        return;
    }
    if (id.startsWith(QStringLiteral("cfc:"))) {
        // CFC 元件（盒/输入/输出/网标/跳转/标签/返回/选择器/构造器/注释/页）：
        // 双击工具箱条目 -> 当前 CFC 页的视图中心落地。与 FBD 分支同一形态，
        // 引脚数由 CfcScene::InsertElement 按种类给（见 CfcEditor::InsertAtViewCenter）。
        // cfc:tool.* 是鼠标工具（指针/输入引脚/输出引脚），只切画布的点击语义，不落元件。
        CfcEditor* ce = activeCfcEditor();
        if (ce == nullptr) {
            statusBar()->showMessage(tr("CFC 元件须在 CFC 页签中使用"), 4000);
            return;
        }
        const QString what = id.mid(4);
        if (what == QLatin1String("tool.select")) ce->SetTool(CfcTool::Select);
        else if (what == QLatin1String("tool.inpin")) ce->SetTool(CfcTool::AddInputPin);
        else if (what == QLatin1String("tool.outpin")) ce->SetTool(CfcTool::AddOutputPin);
        else ce->InsertAtViewCenter(what);
        return;
    }
    if (id.startsWith(QStringLiteral("sfc:"))) {
        // SFC elements (step / macro step / branch leg): double-click drops at the current SFC page's view center; drag-drop goes through
        // SfcEditor's viewport event filter (it resolves the element from the drop point, see SfcScene::DropStep)
        QWidget* cur = m_tabs->currentWidget();
        for (const auto& [name, tab] : m_pouTabs) {
            (void)name;
            if (tab.page != cur) continue;
            if (auto* se = qobject_cast<SfcEditor*>(tab.editor)) {
                if (!se->InsertToolboxElement(id))
                    statusBar()->showMessage(
                        tr("落点上没有能接住的元素（画布只读，或那枚步没有可分支的出边）"),
                        4000);
            } else
                statusBar()->showMessage(tr("SFC 元素须在 SFC 页签中使用"), 4000);
            return;
        }
        statusBar()->showMessage(tr("SFC 元素须在 SFC 页签中使用"), 4000);
        return;
    }
    if (id.startsWith(QStringLiteral("pou:"))) {
        if (runtimeActive()) {
            statusBar()->showMessage(tr("运行/监视态下不可插入指令"), 4000);
            return;
        }
        // 扩展指令（IecExtensionLibrary 的 POU）：双击工具箱条目的落地路由。
        // 形参接口从 EditorServices 目录取 —— refreshStSupport 把扩展库与工程 POU
        // 注入了同一份目录；这里查不到说明工程还没装载完（目录还是空的）。
        const QString name = id.mid(4);
        const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
        const StCallPouInfo* info = nullptr;
        for (const auto& e : cat)
            if (e.name == name) { info = &e; break; }
        if (info == nullptr) {
            statusBar()->showMessage(
                tr("目录中还没有指令 %1（工程装载完成后可用）").arg(name), 4000);
            return;
        }
        if (auto* fe = activeFbdEditor()) {
            fe->InsertPouBlockAtViewCenter(name);
            return;
        }
        if (auto* mc = activeLdControl()) {
            if (!mc->IsMonitor() && !mc->IsSimulate()) {
                if (auto* c = mc->GetCircuit()) c->AddStCallFromInfo(*info);
            }
            return;
        }
        QWidget* cur = m_tabs->currentWidget();
        if (cur != nullptr) {
            // ST/IL 页：插入调用文本模板（FB 带实例名 + 声明提醒；函数带返回值注释）
            QPlainTextEdit* te = cur->findChild<StEditor*>();
            if (te == nullptr) te = cur->findChild<IlEditor*>();
            if (te != nullptr) {
                if (te->isReadOnly()) return;
                QStringList args;
                QString firstOut;
                for (const auto& q : info->params) {
                    if (q.dir == QLatin1String("VAR_OUTPUT")) {
                        if (firstOut.isEmpty()) firstOut = q.name;
                        continue;
                    }
                    args << (q.name + QStringLiteral(" := "));
                }
                QString text;
                if (info->isFunctionBlock) {
                    const QString inst = name.toLower() + QStringLiteral("_1");
                    text = inst + QLatin1Char('(') + args.join(QStringLiteral(", "))
                           + QStringLiteral(");\n(* 记得在声明区声明实例：%1 : %2; *)\n")
                                 .arg(inst, name);
                } else {
                    text = name + QLatin1Char('(') + args.join(QStringLiteral(", "))
                           + QStringLiteral(");");
                    if (!firstOut.isEmpty())
                        text += QStringLiteral("  (* 返回值 -> %1 *)").arg(firstOut);
                    text += QLatin1Char('\n');
                }
                QTextCursor c = te->textCursor();
                c.insertText(text);
                te->setTextCursor(c);
                te->setFocus();
                return;
            }
        }
        statusBar()->showMessage(tr("扩展指令须在 LD / FBD / ST / IL 页签中使用"), 4000);
        return;
    }
    if (id.startsWith(QStringLiteral("st:"))) {
        const QString text = ToolboxWidget::StSnippet(id.mid(3));
        if (text.isEmpty()) return;
        QWidget* cur = m_tabs->currentWidget();
        StEditor* se = (cur != nullptr) ? cur->findChild<StEditor*>() : nullptr;
        if (se == nullptr) {
            statusBar()->showMessage(tr("ST 片段须在 ST 页签中使用"), 4000);
            return;
        }
        if (se->isReadOnly() || runtimeActive()) {
            statusBar()->showMessage(tr("运行/监视态下不可插入 ST 片段"), 4000);
            return;
        }
        QTextCursor c = se->textCursor();
        c.insertText(text);
        se->setTextCursor(c);
        se->setFocus();
        return;
    }
}

QString EditorWindow::ldCircuitJson(MainControl* mc, bool withBreakpoints) const
{
    // 不用 MainControl::SaveJson（会以 Simulate 的注释副本回写 Circuit）
    QJsonObject obj;
    mc->GetCircuit()->SaveProjectToBuffer(
        obj, withBreakpoints ? TRUEQ : FALSEQ);
    return QJsonDocument(obj).toJson(QJsonDocument::Compact);
}

bool EditorWindow::sQuiet_ = false;

// quiet（自动化）模式下错误框改写 stderr，避免 --shot 无人值守时模态阻塞
void EditorWindow::ShowCritical(const QString& title, const QString& msg)
{
    if (sQuiet_) {
        std::fprintf(stderr, "[msgbox] %s: %s\n", title.toUtf8().constData(),
                     msg.toUtf8().constData());
        std::fflush(stderr);
        return;
    }
    QMessageBox::critical(this, title, msg);
}

void EditorWindow::pollLadder()
{
    bool ladderChanged = false;
    for (const auto& [name, tab] : m_pouTabs) {
        if (tab.lang != ladderapp::PouLanguage::Ld) continue;
        auto* mc = qobject_cast<MainControl*>(tab.editor);
        if (mc == nullptr) continue;
        // 批BR：断点**不参与"工程改过没有"的判定**。LD 的断点确实随工程存盘
        // （Breakpoint/RungBreakpoint 那几个稀疏键），但它不是语义改动：算进比较里，
        // 按一下 F9 就变成"工程已修改 → 设备调试映射作废 → 会话被收掉"，
        // 而 CODESYS 与本页 FBD/SFC/CFC 的既有规则都是"设断点不标脏"。
        // 空闲短路：Circuit::EditGen() 在任意编辑/撤销/重载时递增（断点切换不递增）；
        // 版本号未变时 O(1) 跳过全量 JSON 序列化与字符串比对，消除空闲 500ms 轮询开销。
        Circuit* cir = mc->GetCircuit();
        const uint64_t gen = cir != nullptr ? cir->EditGen() : 0;
        const auto it = m_ldSnapshots.find(name);
        if (it != m_ldSnapshots.end() && gen != 0 && it->second.editGen == gen)
            continue;
        const QString cur = ldCircuitJson(mc, false);
        if (it == m_ldSnapshots.end()) {
            m_ldSnapshots.emplace(name, LdPollSnapshot{gen, cur});  // 新开页建立基线，不置 dirty
        } else {
            it->second.editGen = gen;
            if (it->second.json != cur) {
                it->second.json = cur;
                setDirty(true);
                ladderChanged = true;
            }
        }
    }
    syncRegisteredIo();
    // 梯形图改动也要触发"未声明变量"重算：m_ldUndeclared 是在 refreshStSupport 里
    // 从 m_doc.pous[*].ladder 编译出来的，而那份 ladder 只有 syncEditorsToDoc() 才
    // 会更新。原来梯形图编辑完全不重算（该定时器只由 ST/IL/类型页的文本变化启动），
    // 后果是：在梯形图里加一个未声明的操作数不会出现红波浪线，删掉已声明的操作数后
    // 红波浪线还赖着不走，ST/IL 的补全词表也一直停在旧符号集 —— 直到碰巧在 ST 页
    // 上敲一个字才刷新。复用已有的节流定时器（m_cfgTimer 同款做法）。
    if (ladderChanged) {
        // S1：梯形图编辑仅同步当前活动页签，避免每改一笔就序列化工程中全部 FBD/CFC/SFC 页签
        syncEditorsToDoc(/*activeTabOnly=*/true);
        m_stRefreshTimer.start(50);
    }
}

//-----------------------------------------------------------------------------
// 编辑器 -> 文档同步
//-----------------------------------------------------------------------------
void EditorWindow::syncEditorsToDoc(bool activeTabOnly)
{
    ++m_docVersion;
    // 配置页签（全局变量 / 任务配置 / EtherCAT）
    syncConfigTabs();

    // 微分监视器登记随工程保存（计数是运行期状态，不落盘）
    if (m_edgeMon != nullptr) m_doc.edgeMonitor = m_edgeMon->Entries();

    // 数据类型（TYPE）源码
    if (m_typesEditor != nullptr)
        m_doc.stTypes = m_typesEditor->toPlainText().toStdString();

    // CONFIGURATION 源码
    if (m_configEditor != nullptr)
        m_doc.configText = m_configEditor->toPlainText().toStdString();

    const QString activePou = activeTabOnly ? currentPouName() : QString();
    for (const auto& [name, tab] : m_pouTabs) {
        if (activeTabOnly && !activePou.isEmpty() && name != activePou) continue;
        // POU 子对象：FindPou 找不到，走成员专用回写
        if (tab.isMember) {
            syncMemberTab(name, tab);
            continue;
        }
        ladderapp::PouDoc* pou = m_doc.FindPou(name.toStdString());
        if (pou == nullptr) continue;
        if (tab.lang == ladderapp::PouLanguage::Ld) {
            // LD POU：内嵌梯形图控件电路 -> pou.ladder
            if (auto* mc = qobject_cast<MainControl*>(tab.editor)) {
                // 工程周期可能被改过：把画布口径拉齐后再序列化，ladder.Cycle
                // 才会与 ethercat.cycleUs 同值（断点/定时器显示都读这个口径）。
                if (PlcProgram* plc = mc->GetProg(); plc != nullptr)
                    plc->cycleTime = m_doc.ethercat.cycleUs > 0
                                         ? m_doc.ethercat.cycleUs
                                         : 1000;
                const json ladder = json::parse(
                    ldCircuitJson(mc).toUtf8().constData(), nullptr, false);
                if (!ladder.is_discarded())
                    pou->ladder = ladder;
            }
            // 声明表也要同步！原来这里直接 continue，跳过了下面那句
            // pou->vars = tab.decl->Vars() —— LD 页的声明表（唯一编辑入口）改了
            // 之后文档里仍是旧值：保存丢掉新变量、编译按旧声明做、重命名看不见
            // 新名字。continue 是为了跳过下面按语言的正文回写，不是跳过声明。
            if (tab.decl != nullptr)
                pou->vars = tab.decl->Vars();
            continue;
        }
        switch (tab.lang) {
        case ladderapp::PouLanguage::St:
            // 定义区(声明表/声明文本) + 实现区重组为完整源码后回写
            if (auto* e = qobject_cast<StPouEditor*>(tab.editor))
                pou->text = e->Text().toStdString();
            break;
        case ladderapp::PouLanguage::Il:
            if (auto* e = qobject_cast<QPlainTextEdit*>(tab.editor))
                pou->text = e->toPlainText().toStdString();
            break;
        case ladderapp::PouLanguage::Fbd:
            if (auto* e = qobject_cast<FbdEditor*>(tab.editor))
                pou->fbd = ladderapp::FbdToJson(e->Graph());
            break;
        case ladderapp::PouLanguage::Cfc:
            if (auto* e = qobject_cast<CfcEditor*>(tab.editor))
                pou->cfc = ladderapp::CfcToJson(e->Graph());
            break;
        case ladderapp::PouLanguage::Sfc:
            if (auto* e = qobject_cast<SfcEditor*>(tab.editor))
                pou->sfc = ladderapp::SfcToJson(e->Chart());
            break;
        default: break;
        }
        if (tab.decl != nullptr)
            pou->vars = tab.decl->Vars();
    }
}

//-----------------------------------------------------------------------------
// POU 页签
//-----------------------------------------------------------------------------
QWidget* EditorWindow::createPouPage(const ladderapp::PouDoc& pou, PouTab* out)
{
    out->lang = pou.language;
    QWidget* editorWidget = nullptr;
    QWidget* page = nullptr;

    if (pou.language == ladderapp::PouLanguage::St) {
        // CODESYS 风格：上=定义（声明表/声明文本双视图），下=实现（语句体）
        auto* e = new StPouEditor;
        e->Load(pou);
        out->editor = e;
        editorWidget = e;
        page = e;  // 整页即分栏编辑器，不再外挂变量表
    } else if (pou.language == ladderapp::PouLanguage::Il) {
        auto* e = new IlEditor;
        new IlHighlighter(e->document());
        e->setPlainText(QString::fromStdString(pou.text));
        out->editor = e;
        editorWidget = e;
    } else if (pou.language == ladderapp::PouLanguage::Fbd) {
        auto* e = new FbdEditor;
        ladderapp::FbdGraph g;
        std::string jerr;
        if (ladderapp::FbdFromJson(pou.fbd, g, jerr))
            e->LoadFrom(g);
        // var/out 节点的名字是双击后的输入框收的，收完直接落图：把闸门塞给画布，
        // 提交那一刻去查编译期那一张表。编辑器与画布同进程，用不上跨 DLL 钩子
        // （那条是给 ladder.dll 里的 LD 属性框走的，见 ldOperandCheck）。
        // asWord=true：节点上就是一个裸标识符，不是表达式。
        // 块实例名不查 —— 状态块存的是 <实例>_<成员> 那套 LDmicro 实例槽，
        // 工程符号表里永远没有它，拦下来只会误报（与 §27.9 口径一致）。
        const QString fbdPou = QString::fromStdString(pou.name);
        e->SetNameGate([this, fbdPou](const QString& text, QWidget* parent) {
            return gateGraphNames(fbdPou, text, parent, true);
        });
        // Canvas "write value / force value" menu in online/debug state: the delivery rule is the exact same one the debug panel and LD canvas use
        // (writeOrForceVar dispatches by path: local runtime / device LA1 / local-sim forcing table).
        // the canvas only hands over the variable name and value text - three copies of the dispatch would drift.
        e->SetValueWriteHook([this](const QString& name, const QString& text,
                                    bool force, QString* why) {
            if (!writeOrForceVar(name, text, force, why)) return false;
            // refresh a frame right after the write so the chip reflects the cell immediately; a debug session parked on a
            // breakpoint will not advance by itself, and "no reaction on click" reads as "the value did not get in".
            pushForceMarks();
            if (m_dbg != nullptr && m_dbg->Active()) refreshDebugVars();
            return true;
        });
        // 画布上的"释放强制"：撤这一格的冻结走宿主现成的单条撤强制出口（此前撤除只有
        // 监视表右键与调试菜单「释放值」两条路，画布看得见 F 角标却要自己去别处找）
        e->SetValueReleaseHook([this](const QString& name, QString* why) {
            if (!releaseOneForce(name, why)) return false;
            pushForceMarks();
            if (m_dbg != nullptr && m_dbg->Active()) refreshDebugVars();
            return true;
        });
        // 双击/右键 POU 块 -> 打开被调 POU 的源码编辑页（工程/源码级库 POU；
        // 内建库查无此名时给一句提示，别让"点了没反应"）
        connect(e, &FbdEditor::pouSourceRequested, this,
                [this](const QString& pouName) {
                    if (!openPouSourceFromCanvas(pouName)) {
                        ShowCritical(tr("编辑源码"),
                                     tr("工程里没有名为 “%1” 的功能块/函数"
                                        "（内建库 POU 没有可编辑源码）。").arg(pouName));
                    }
                });
        // 画布右键「单步到此」：交出右键落点那枚的 id，POU 归属与落点校验在宿主一处
        e->SetElementStepHook([this, fbdPou](const QString& key) {
            onCanvasStepToElement(fbdPou, key);
        });
        out->editor = e;
        editorWidget = e;
    } else if (pou.language == ladderapp::PouLanguage::Cfc) {
        // CFC 画布：模型是唯一真相（CfcGraph），图元只投影元件；与 FBD 同一道名字闸门
        // 与同一套"双击盒身打开被调 POU 源码"的通路。
        auto* e = new CfcEditor;
        ladderapp::CfcGraph g;
        std::string jerr;
        if (ladderapp::CfcFromJson(pou.cfc, g, jerr))
            e->LoadFrom(g);
        const QString cfcPou = QString::fromStdString(pou.name);
        e->SetNameGate([this, cfcPou](const QString& text, QWidget* parent) {
            return gateGraphNames(cfcPou, text, parent, true);
        });
        // 连线按类型着色（P8）与"按接口次序重排引脚"（P8）的底料：本 POU 的声明变量。
        // 名统一小写做键（与画布/监视同一口径）；开关在 CFC 右键菜单里切，缺省关 ——
        // 不开时这份表不影响任何渲染。
        {
            std::map<std::string, std::string> types;
            std::vector<std::string> iface;
            iface.reserve(pou.vars.size());
            for (const auto& v : pou.vars) {
                if (v.name.empty()) continue;
                std::string key = v.name;
                for (char& c : key) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
                types[key] = v.type;
                iface.push_back(v.name);
            }
            e->SetWireTypeMap(std::move(types));
            e->SetInterfaceVars(std::move(iface));
            // 在线/调试态的写值 / 强制 / 释放强制：交回宿主那一份 writeOrForceVar /
            // releaseOneForce（与 FBD 画布、画布置步、SFC 标志面板同一个出口）。
            // 之前 CFC 只有角标显示，F 标记画得出来却没有任何下发入口。
            e->SetValueHooks(
                [this](const QString& name, const QString& text, bool force,
                       QString* why) {
                    if (!writeOrForceVar(name, text, force, why)) return false;
                    pushForceMarks();
                    if (m_dbg != nullptr && m_dbg->Active()) refreshDebugVars();
                    return true;
                },
                [this](const QString& name, QString* why) {
                    if (!releaseOneForce(name, why)) return false;
                    pushForceMarks();
                    if (m_dbg != nullptr && m_dbg->Active()) refreshDebugVars();
                    return true;
                });
        // 画布右键「单步到此」：交出右键落点那枚的 id，POU 归属与落点校验在宿主一处
        e->SetElementStepHook([this, cfcPou](const QString& key) {
            onCanvasStepToElement(cfcPou, key);
        });
        // 内联单元格输入助手（F2 / Ctrl+Space / 右侧 "..." 按钮）
        e->SetInlineAssistantHook([](const QString& cur, bool isBoxType,
                                     QString* picked, QWidget* parent) -> bool {
            if (picked == nullptr) return false;
            if (isBoxType) {
                StCallPouInfo pou;
                if (!EditorServices::ShowInsertAssistant(EditorServices::GetStCallCatalog(),
                                                         &pou, parent))
                    return false;
                *picked = pou.name;
                return true;
            }
            return EditorServices::ShowOperandAssistant(
                EditorServices::OperandEntries(), QObject::tr("输入助手"), cur, picked, parent);
        });
        // 工具栏「插入功能块/函数」入口
        e->SetPouPickerHook([](CfcEditor::PouBlockSpec* spec, QWidget* parent) -> bool {
            if (spec == nullptr) return false;
            const QList<StCallPouInfo> catalog = EditorServices::GetStCallCatalog();
            if (catalog.isEmpty()) return false;
            StCallPouInfo picked;
            if (!EditorServices::ShowInsertAssistant(catalog, &picked, parent)) return false;
            spec->name = picked.name;
            spec->inputs = picked.inputs;
            spec->outputs = picked.outputs;
            spec->isFunction = !picked.isFunctionBlock;
            return true;
        });
        }
        connect(e, &CfcEditor::pouSourceRequested, this,
                [this](const QString& pouName) {
                    if (!openPouSourceFromCanvas(pouName)) {
                        ShowCritical(tr("编辑源码"),
                                     tr("工程里没有名为 “%1” 的功能块/函数"
                                        "（内建库 POU 没有可编辑源码）。").arg(pouName));
                    }
                });
        // 图一变就置脏并重算未声明名（与 FBD/SFC 同口径）。断点不算语义改动，不置脏。
        connect(e, &CfcEditor::contentChanged, this, [this] {
            setDirty(true);
            m_stRefreshTimer.start(300);
        });
        connect(e, &CfcEditor::breakpointsChanged, this, [this] {
            onBreakpointsEdited();
            collectBreakpoints();
        });
        connect(e, &CfcEditor::hintMessage, this, [this](const QString& text) {
            statusBar()->showMessage(text, 4000);
        });
        out->editor = e;
        editorWidget = e;
    } else if (pou.language == ladderapp::PouLanguage::Sfc) {
        auto* e = new SfcEditor;
        ladderapp::SfcChart ch;
        std::string jerr;
        if (ladderapp::SfcFromJson(pou.sfc, ch, jerr))
            e->LoadFrom(ch);
        // 转换条件与动作体是一段 ST 表达式（可以引用多个变量），所以 asWord=false：
        // 由 gateGraphNames 用 ST 扫描器把里面的未声明名逐个挑出来。
        // When the condition language is IL (SfcTransition::language) the IL table
        // is used instead - otherwise mnemonics like LD/STN get rejected as
        // undeclared names (the dialog passes isIl from its language combo).
        const QString sfcPou = QString::fromStdString(pou.name);
        e->SetNameGate([this, sfcPou](const QString& text, QWidget* parent, bool isIl) {
            return gateGraphNames(sfcPou, text, parent, false, LD_OPER_HINT_ANY, isIl);
        });
        // 在线"置步/复位步"（CODESYS 的 activate step）：步没有"可写变量"，对等入口是把该步
        // 的编译产物状态槽 $SFC_<pou>_X_<步名> 当强制目标下发（见 SfcStepActivationVarName；
        // 强制表吞掉步状态方程的写入，于是该步停在被置的状态上，撤强制恢复自然演化）。
        // 落哪条通路（本机仿真 / 本机运行时 / 设备 LA1）全由 writeOrForceVar 判 —— 与 FBD
        // 画布的写值/强制同一口径，画布那边不复算第二套。
        e->SetStepActivateHook([this, sfcPou](const QString& stepName,
                                              SfcStepActivate what, QString* why) {
            const QString name = QString::fromStdString(ladderapp::SfcStepActivationVarName(
                sfcPou.toStdString(), stepName.toStdString()));
            if (what == SfcStepActivate::Release) return releaseOneForce(name, why);
            const QString val = what == SfcStepActivate::Activate ? QStringLiteral("TRUE")
                                                                  : QStringLiteral("FALSE");
            if (!writeOrForceVar(name, val, /*force=*/true, why)) return false;
            pushForceMarks();   // 立刻刷角标；设备侧是异步的，下一帧监视快照会补上
            if (m_dbg != nullptr && m_dbg->Active()) refreshDebugVars();
            return true;
        });
        // 画布右键「单步到此」：交出右键落点那枚的 id，POU 归属与落点校验在宿主一处
        e->SetElementStepHook([this, sfcPou](const QString& key) {
            onCanvasStepToElement(sfcPou, key);
        });
        out->editor = e;
        editorWidget = e;
    } else if (pou.language == ladderapp::PouLanguage::Ld) {
        // LD POU：每实例一个内嵌梯形图控件（Init 内部改窗口标志，须还原为 Widget）
        auto* mc = new MainControl;
        mc->Init();
        mc->setWindowFlags(Qt::Widget);
        // 嵌入模式：收掉自带菜单栏/工具栏/状态栏（与主窗口重复，File 菜单还会
        // 绕过工程文档）；编辑能力保留在快捷键/右键菜单/主窗口"编辑"菜单里
        mc->SetEmbeddedMode();
        connect(mc, &QDialog::rejected, mc, [mc] { mc->show(); });
        if (pou.ladder.is_object() && !pou.ladder.empty())
            mc->LoadJson(JsonToQJsonObject(pou.ladder));
        // 画布扫描周期 ≡ 工程 EtherCAT 周期（µs）。画布自带的仿真/在线监视重放
        // 与落到 ladder.Cycle 的值必须是同一个数，否则定时器按 ladder 里那个数
        // 计拍、仿真又按另一种单位跳拍（见 simulate.cpp 的 StartSimulationTimer）。
        if (PlcProgram* plc = mc->GetProg(); plc != nullptr)
            plc->cycleTime = m_doc.ethercat.cycleUs > 0 ? m_doc.ethercat.cycleUs : 1000;
        out->editor = mc;
        editorWidget = mc;

        // CODESYS 式：声明区就在这个 POU 的梯级之上，表格/代码双形态可切。
        // 表格是权威存储（落 pou.vars），代码视图由 common::StDecl 生成/回读。
        page = new QWidget;
        auto* ldLay = new QVBoxLayout(page);
        ldLay->setContentsMargins(0, 0, 0, 0);
        ldLay->setSpacing(0);
        auto* splitter = new QSplitter(Qt::Vertical, page);
        auto* decl = new PouDeclPane(splitter);
        decl->SetTitle(QStringLiteral("%1 %2")
                           .arg(QLatin1String(ladderapp::PouKindName(pou.kind)),
                                QString::fromStdString(pou.name)));
        decl->LoadDecl(QString::fromStdString(
            ladderapp::GenerateStDeclText(pou.vars)));
        splitter->addWidget(decl);
        splitter->addWidget(mc);
        splitter->setStretchFactor(0, 1);
        splitter->setStretchFactor(1, 4);
        splitter->setChildrenCollapsible(false);
        splitter->setSizes({170, 620});
        ldLay->addWidget(splitter);
        out->decl = decl;
        connect(decl, &PouDeclPane::contentsChanged, this,
                [this] { setDirty(true); });
        // 声明表里改名 = 重命名重构：引用散在别的 POU 的正文/图形里，本控件够不着
        connect(decl, &PouDeclPane::varRenamed, this,
                [this, pouName = QString::fromStdString(pou.name)](const QString& from,
                                                                  const QString& to) {
                    QString why;
                    if (!renameVariable(from, to, pouName, &why) && !why.isEmpty())
                        statusBar()->showMessage(why, 8000);
                });
        connect(decl, &PouDeclPane::forceRequested, this,
                [this, pouName = QString::fromStdString(pou.name)](const QString& n,
                                                                  const QString& v) {
                    onDeclForce(pouName, n, v);
                });
        // 声明表的注释灌进梯形图的 IO 描述表：操作数悬浮/注释框共用同一份
        for (const auto& v : pou.vars) {
            if (v.comment.empty()) continue;
            char name[128], desc[384];
            snprintf(name, sizeof(name), "%s", v.name.c_str());
            snprintf(desc, sizeof(desc), "%s", v.comment.c_str());
            mc->SetIOName(name, desc);
        }
    } else if (pou.language == ladderapp::PouLanguage::Ir) {
        // IR 级库 POU：无源码，不可编辑/调试。给一个只读接口页：顶部说明 + 只读
        // 声明文本（接口就是调用所需的全部信息）。不建 PouDeclPane —— PouTab::decl
        // 保持空，关页同步（syncClosedTabToDoc）就不会写回任何东西。
        page = new QWidget;
        auto* lay = new QVBoxLayout(page);
        lay->setContentsMargins(8, 6, 8, 6);
        lay->setSpacing(6);
        auto* note = new QLabel(
            tr("IR 级库 POU：仅含编译产物，无源码 —— 不可编辑、不可调试（ST 调试器\n"
               "无法单步进入）。接口如下，可被工程 POU 像普通 %1 一样调用。")
                .arg(QLatin1String(ladderapp::PouKindName(pou.kind))),
            page);
        note->setWordWrap(true);
        lay->addWidget(note);
        auto* declView = new QPlainTextEdit(page);
        declView->setReadOnly(true);
        declView->setPlainText(QString::fromStdString(
            ladderapp::GenerateStDeclText(pou.vars)));
        declView->setPlaceholderText(tr("（该 POU 没有接口声明）"));
        lay->addWidget(declView, 1);
    } else {
        return nullptr;
    }

    if (page == nullptr) {
        // IL/FBD/SFC 页：编辑器 + 变量声明表（下沿固定高度）
        page = new QWidget;
        auto* lay = new QVBoxLayout(page);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(0);
        lay->addWidget(editorWidget, 1);
        auto* decl = new PouDeclPane(page);
        decl->SetTitle(QStringLiteral("%1 %2")
                           .arg(QLatin1String(ladderapp::PouKindName(pou.kind)),
                                QString::fromStdString(pou.name)));
        decl->LoadDecl(QString::fromStdString(
            ladderapp::GenerateStDeclText(pou.vars)));
        decl->setMaximumHeight(190);
        lay->addWidget(decl);
        out->decl = decl;
        connect(decl, &PouDeclPane::contentsChanged, this,
                [this] { setDirty(true); });
        // 声明表里改名 = 重命名重构（与 LD 页那条同一口径）
        connect(decl, &PouDeclPane::varRenamed, this,
                [this, pouName = QString::fromStdString(pou.name)](const QString& from,
                                                                  const QString& to) {
                    QString why;
                    if (!renameVariable(from, to, pouName, &why) && !why.isEmpty())
                        statusBar()->showMessage(why, 8000);
                });
        connect(decl, &PouDeclPane::forceRequested, this,
                [this, pouName = QString::fromStdString(pou.name)](const QString& n,
                                                                  const QString& v) {
                    onDeclForce(pouName, n, v);
                });
    }

    connectEditorSignals(QString::fromStdString(pou.name), out->editor);
    out->page = page;
    return page;
}

void EditorWindow::connectEditorSignals(const QString& name, QWidget* editor)
{
    if (auto* e = qobject_cast<StPouEditor*>(editor)) {
        // 定义区/实现区任一变化 -> 标脏 + 延迟刷新补全词表
        connect(e, &StPouEditor::contentsChanged, this, [this, name] {
            setDirty(true);
            m_stRefreshTimer.start(300);
        });
        // 定义区监控态改「值」列 -> 强制该变量
        connect(e, &StPouEditor::forceRequested, this,
                [this, name](const QString& n, const QString& v) {
                    onDeclForce(name, n, v);
                });
        connect(e, &StPouEditor::breakpointsChanged, this, [this] {
            collectBreakpoints();    // 本机会话（若在跑）跟着换表
            onBreakpointsEdited();   // 汇总表 + 设备侧立即重新下发
        });
        // 实现区右键「运行到光标」/「转到定义」/「查找交叉引用」+ 状态栏坐标 + 悬停符号提示
        if (e->Body() != nullptr) {
            connect(e->Body(), &StEditor::runToCursorRequested, this,
                    &EditorWindow::runToCursorText);
            connect(e->Body(), &StEditor::goToDefinitionRequested, this,
                    [this, name](const QString& ident) { gotoDefinition(name, ident); });
            connect(e->Body(), &StEditor::findReferencesRequested, this,
                    [this](const QString& ident) { openCrossRef(ident); });
            connect(e->Body(), &QPlainTextEdit::cursorPositionChanged, this,
                    &EditorWindow::updateStatusIndicators);
            connect(e->Body(), &QPlainTextEdit::selectionChanged, this,
                    &EditorWindow::updateStatusIndicators);
            e->SetSymbolHoverProvider([this, name](const QString& ident) {
                return formatSymbolHoverTip(name, ident);
            });
        }
        // 敲完一个标识符 -> 判未声明、弹"添加变量"
        connect(e->Body(), &StEditor::wordCommitted, this,
                [this, name, e](const QString& w, int, int) {
                    onWordCommitted(name, e->Body(), w);
                });
    } else if (auto* e = qobject_cast<StEditor*>(editor)) {
        connect(e, &QPlainTextEdit::textChanged, this, [this] {
            setDirty(true);
            m_stRefreshTimer.start(300);
        });
        connect(e, &StEditor::breakpointsChanged, this, [this] {
            collectBreakpoints();
            onBreakpointsEdited();
        });
        connect(e, &StEditor::runToCursorRequested, this,
                &EditorWindow::runToCursorText);
        connect(e, &StEditor::goToDefinitionRequested, this,
                [this, name](const QString& ident) { gotoDefinition(name, ident); });
        connect(e, &StEditor::findReferencesRequested, this,
                [this](const QString& ident) { openCrossRef(ident); });
        connect(e, &QPlainTextEdit::cursorPositionChanged, this,
                &EditorWindow::updateStatusIndicators);
        connect(e, &QPlainTextEdit::selectionChanged, this,
                &EditorWindow::updateStatusIndicators);
        e->SetSymbolHoverProvider([this, name](const QString& ident) {
            return formatSymbolHoverTip(name, ident);
        });
        connect(e, &StEditor::wordCommitted, this,
                [this, name, e](const QString& w, int, int) {
                    onWordCommitted(name, e, w);
                });
    } else if (auto* e = qobject_cast<IlEditor*>(editor)) {
        connect(e, &QPlainTextEdit::textChanged, this, [this, name] {
            setDirty(true);
            m_stRefreshTimer.start(300);
        });
        connect(e, &QPlainTextEdit::cursorPositionChanged, this,
                &EditorWindow::updateStatusIndicators);
        connect(e, &QPlainTextEdit::selectionChanged, this,
                &EditorWindow::updateStatusIndicators);
        // IL 页签右键「运行到光标」-> 同 ST 那条路
        connect(e, &IlEditor::runToCursorRequested, this,
                &EditorWindow::runToCursorText);
        connect(e, &IlEditor::wordCommitted, this,
                [this, name, e](const QString& w, int, int) {
                    onWordCommitted(name, e, w);
                });
    } else if (auto* e = qobject_cast<FbdEditor*>(editor)) {
        // 内容一变就清掉 F7 的红框：诊断针对的是**旧图**，改完还挂着红框等于
        // 报一个已经不存在的错。同时补上 m_stRefreshTimer（与 ST/IL 同口径）——
        // 否则改完变量名，未声明波浪线要等别的事件才重算。
        connect(e, &FbdEditor::contentChanged, this, [this, e] {
            setDirty(true);
            e->SetNodeErrors({});
            m_stRefreshTimer.start(300);
        });
        // F9 toggled a breakpoint: the summary table and both sessions (local table swap / device push) must follow.
        // breakpoints do not dirty the project - a breakpoint is not a semantic edit, and dirtying would turn "toggled a breakpoint" into "project has unsaved changes".
        connect(e, &FbdEditor::breakpointsChanged, this, [this] {
            onBreakpointsEdited();
            collectBreakpoints();
        });
        // Refused canvas action (e.g. F9 with nothing to toggle): transient status-bar hint.
        connect(e, &FbdEditor::hintMessage, this, [this](const QString& text) {
            statusBar()->showMessage(text, 4000);
        });
        connect(e, &FbdEditor::zoomChanged, this,
                [this](double) { updateStatusIndicators(); });
        if (auto* gv = e->findChild<QGraphicsView*>()) {
            if (gv->scene() != nullptr)
                connect(gv->scene(), &QGraphicsScene::selectionChanged, this,
                        &EditorWindow::updateStatusIndicators);
        }
    } else if (auto* e = qobject_cast<SfcEditor*>(editor)) {
        // same rule as FBD: any chart edit clears the diagnostic badges - they describe the **old** chart,
        // and leaving red dots after an edit reports an error that no longer exists
        connect(e, &SfcEditor::contentChanged, this, [this, e] {
            setDirty(true);
            e->SetMarkedElements({});
            m_stRefreshTimer.start(300);
        });
        connect(e, &SfcEditor::breakpointsChanged, this, [this] {
            onBreakpointsEdited();
            collectBreakpoints();
        });
        connect(e, &SfcEditor::hintMessage, this, [this](const QString& text) {
            statusBar()->showMessage(text, 4000);
        });
        connect(e, &SfcEditor::zoomChanged, this,
                [this](double) { updateStatusIndicators(); });
        if (auto* gv = e->findChild<QGraphicsView*>()) {
            if (gv->scene() != nullptr)
                connect(gv->scene(), &QGraphicsScene::selectionChanged, this,
                        &EditorWindow::updateStatusIndicators);
        }
    } else if (auto* e = qobject_cast<CfcEditor*>(editor)) {
        if (auto* gv = e->findChild<QGraphicsView*>()) {
            if (gv->scene() != nullptr)
                connect(gv->scene(), &QGraphicsScene::selectionChanged, this,
                        &EditorWindow::updateStatusIndicators);
        }
    } else if (auto* mc = qobject_cast<MainControl*>(editor)) {
        if (DrawWidget* dw = ladderCanvasOf(mc)) {
            connect(dw, &DrawWidget::zoomChanged, this,
                    [this](double) { updateStatusIndicators(); });
        }
        if (Circuit* cir = mc->GetCircuit()) {
            connect(cir, &Circuit::EnabledMenu, this,
                    [this] { updateStatusIndicators(); });
        }
    }
    Q_UNUSED(name);
}

void EditorWindow::openPouTab(const QString& name)
{
    const auto existing = m_pouTabs.find(name);
    if (existing != m_pouTabs.end()) {
        m_tabs->setCurrentWidget(existing->second.page);
        return;
    }
    const ladderapp::PouDoc* pou = m_doc.FindPou(name.toStdString());
    if (pou == nullptr) return;
    PouTab tab;
    QWidget* page = createPouPage(*pou, &tab);
    if (page == nullptr) return;
    // 先登记再挂页签：addTab 插入**第一个**页签时 Qt 会同步发一次
    // currentChanged（-1→0），那一刻 currentWidget 已是本页 —— 登记晚了，
    // activePageEditor() 按登记表查不到本页，currentChanged 里那三步（编辑
    // 菜单态 / 编辑器工具条 / LD/FBD 菜单挂载）全部落空；随后的 setCurrentIndex
    // 因索引没变不会补发信号，LD/FBD 菜单于是要切一次页签才出现。
    m_pouTabs[name] = tab;
    const int index = m_tabs->addTab(
        page, ProjectExplorer::PouIcon(pou->language, pou->kind), name);
    m_tabs->setTabToolTip(
        index, tr("%1 · %2")
                   .arg(QString::fromLatin1(ladderapp::PouKindName(pou->kind)),
                        QString::fromLatin1(ladderapp::PouLangName(pou->language)).toUpper()));
    m_tabs->setCurrentIndex(index);
    if (tab.lang == ladderapp::PouLanguage::Ld)
        syncRegisteredIo();  // 新梯形图控件补登 EtherCAT IO 位
    // 运行中才开的页签：声明区一上来就得是监控态（值/准备值两列展开、结构只读），
    // 否则会先闪一下可编辑的声明表
    applyMonitorStateToTabs();
    m_stRefreshTimer.start(50);
    if (m_hostOpts.viewMode != ladderapp::EditorViewMode::FullIde) {
        applyHostViewConfig();
    }
}

// 关页签前的单页回写（IL/FBD/SFC/ST；LD 在 closePouTab 里带 Release 单独处理）。
// 原实现只在保存/检查/调试前才拉取，编辑后直接关页签会静默丢改动。
void EditorWindow::syncClosedTabToDoc(const QString& name)
{
    const auto it = m_pouTabs.find(name);
    if (it == m_pouTabs.end())
        return;
    ladderapp::PouDoc* pou = m_doc.FindPou(name.toStdString());
    if (pou == nullptr)
        return;
    switch (it->second.lang) {
    case ladderapp::PouLanguage::St:
        if (auto* e = qobject_cast<StPouEditor*>(it->second.editor))
            pou->text = e->Text().toStdString();
        break;
    case ladderapp::PouLanguage::Il:
        if (auto* e = qobject_cast<QPlainTextEdit*>(it->second.editor))
            pou->text = e->toPlainText().toStdString();
        break;
    case ladderapp::PouLanguage::Fbd:
        if (auto* e = qobject_cast<FbdEditor*>(it->second.editor))
            pou->fbd = ladderapp::FbdToJson(e->Graph());
        break;
    case ladderapp::PouLanguage::Cfc:
        if (auto* e = qobject_cast<CfcEditor*>(it->second.editor))
            pou->cfc = ladderapp::CfcToJson(e->Graph());
        break;
    case ladderapp::PouLanguage::Sfc:
        if (auto* e = qobject_cast<SfcEditor*>(it->second.editor))
            pou->sfc = ladderapp::SfcToJson(e->Chart());
        break;
    default:
        break;
    }
    if (it->second.decl != nullptr)
        pou->vars = it->second.decl->Vars();
}

// 文档 -> 已开的页签（syncClosedTabToDoc 的反方向）。差异视图的回写、以及任何
// "直接改了 m_doc"的路径都要走这里重灌：画布上的元件是建页时从文档装载出来的，
// 不回灌用户看到的还是旧图，接着编辑一次就把旧内容整份写回文档 —— 那次回写白做。
// 装载用的是 createPouPage 建页时那同一套 LoadFrom/LoadJson，不另发明第二份口径。
// 页没开时直接返回（下次开页自然按文档新建）。
void EditorWindow::reloadPouPage(const QString& name)
{
    const auto it = m_pouTabs.find(name);
    if (it == m_pouTabs.end()) return;
    const ladderapp::PouDoc* pou = m_doc.FindPou(name.toStdString());
    if (pou == nullptr) return;
    QWidget* w = it->second.editor;
    switch (it->second.lang) {
    case ladderapp::PouLanguage::Ld:
        if (auto* mc = qobject_cast<MainControl*>(w)) {
            mc->LoadJson(JsonToQJsonObject(pou->ladder));
            // 重灌会把 Cycle 从 ladder JSON 读回来；以工程周期为准再压一次。
            if (PlcProgram* plc = mc->GetProg(); plc != nullptr)
                plc->cycleTime = m_doc.ethercat.cycleUs > 0 ? m_doc.ethercat.cycleUs : 1000;
        }
        break;
    case ladderapp::PouLanguage::Fbd:
        if (auto* e = qobject_cast<FbdEditor*>(w)) {
            ladderapp::FbdGraph g;
            std::string jerr;
            if (ladderapp::FbdFromJson(pou->fbd, g, jerr)) e->LoadFrom(g);
        }
        break;
    case ladderapp::PouLanguage::Sfc:
        if (auto* e = qobject_cast<SfcEditor*>(w)) {
            ladderapp::SfcChart ch;
            std::string jerr;
            if (ladderapp::SfcFromJson(pou->sfc, ch, jerr)) e->LoadFrom(ch);
        }
        break;
    case ladderapp::PouLanguage::Cfc:
        if (auto* e = qobject_cast<CfcEditor*>(w)) {
            ladderapp::CfcGraph g;
            std::string jerr;
            if (ladderapp::CfcFromJson(pou->cfc, g, jerr)) e->LoadFrom(g);
        }
        break;
    default:
        break;   // ST/IL 是文本页，正文类语言的比较不产图，没有"按元素归并"这回事
    }
}

void EditorWindow::closePouTab(const QString& name, bool eraseDoc){
    const auto it = m_pouTabs.find(name);
    if (it == m_pouTabs.end()) return;
    // 成员页（含属性外层）：走成员关闭（内层 Get/Set 一并清）
    if (it->second.isMember) {
        const QStringList parts = name.split(QStringLiteral("::"));
        if (parts.size() >= 2)
            closeMemberTab(parts[0], parts[1]);
        return;
    }
    if (it->second.lang != ladderapp::PouLanguage::Ld)
        syncClosedTabToDoc(name);   // 非 LD 语言：关页前把编辑内容写回文档
    if (it->second.lang == ladderapp::PouLanguage::Ld) {
        auto* mc = qobject_cast<MainControl*>(it->second.editor);
        if (mc != nullptr) {
            // 关页前把电路内容同步回文档（LD 无 300ms 文本刷新路径）
            ladderapp::PouDoc* pou = m_doc.FindPou(name.toStdString());
            if (pou != nullptr) {
                // 声明表也要回写：它只在 syncEditorsToDoc()/syncClosedTabToDoc()
                // 里进 m_doc，而 LD 分支既不走后者、这里又直接 Release 了页签，
                // 少这一句就是"改完变量表关页签 → 新变量静默消失"。
                if (it->second.decl != nullptr)
                    pou->vars = it->second.decl->Vars();
                if (PlcProgram* plc = mc->GetProg(); plc != nullptr)
                    plc->cycleTime = m_doc.ethercat.cycleUs > 0
                                         ? m_doc.ethercat.cycleUs
                                         : 1000;
                const json ladder = json::parse(
                    ldCircuitJson(mc).toUtf8().constData(), nullptr, false);
                if (!ladder.is_discarded())
                    pou->ladder = ladder;
            }
            mc->Release();  // 释放梯形图库实例（电路/仿真/IO 列表）
        }
        m_ldSnapshots.erase(name);
    }
    const int index = m_tabs->indexOf(it->second.page);
    if (index >= 0) {
        m_tabs->removeTab(index);  // 页面部件随 removeTab 由 Qt 删除（Qt::WA_DeleteOnClose 无关）
        it->second.page->deleteLater();
    }
    m_pouTabs.erase(it);
    if (eraseDoc) {
        auto& pous = m_doc.pous;
        pous.erase(std::remove_if(pous.begin(), pous.end(),
                                  [&name](const ladderapp::PouDoc& p) {
                                      return p.name == name.toStdString();
                                  }),
                   pous.end());
    }
}

StEditor* EditorWindow::stEditorOf(const QString& name) const
{
    const auto it = m_pouTabs.find(name);
    if (it == m_pouTabs.end()) return nullptr;
    return qobject_cast<StEditor*>(it->second.editor);
}

// 数据类型（TYPE...END_TYPE）编辑页：结构体/枚举/别名声明源，随工程保存
void EditorWindow::openTypes()
{
    if (m_typesPage != nullptr) {
        m_tabs->setCurrentWidget(m_typesPage);
        return;
    }
    auto* e = new StEditor;
    new StHighlighter(e->document());
    e->setPlainText(QString::fromStdString(m_doc.stTypes));
    e->setReadOnly(runtimeActive());
    m_typesEditor = e;
    m_typesPage = e;
    connect(e, &QPlainTextEdit::textChanged, this, [this] {
        setDirty(true);
        m_stRefreshTimer.start(300);
    });
    connect(e, &QPlainTextEdit::cursorPositionChanged, this,
            &EditorWindow::updateStatusIndicators);
    connect(e, &QPlainTextEdit::selectionChanged, this,
            &EditorWindow::updateStatusIndicators);
    e->SetSymbolHoverProvider([this](const QString& ident) {
        return formatSymbolHoverTip(QString(), ident);
    });
    const int index = m_tabs->addTab(
        e, ProjectExplorer::PouIcon(ladderapp::PouLanguage::St,
                                    ladderapp::PouKind::FunctionBlock),
        kTypesTabName);
    m_tabs->setTabToolTip(index, tr("数据类型 · TYPE...END_TYPE（结构体 / 枚举 / 别名）"));
    m_tabs->setCurrentIndex(index);
    m_stRefreshTimer.start(50);
}

void EditorWindow::closeTypesTab()
{
    if (m_typesPage == nullptr) return;
    const int index = m_tabs->indexOf(m_typesPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_typesPage->deleteLater();
    m_typesPage = nullptr;
    m_typesEditor = nullptr;
}

// 配置（CONFIGURATION...END_CONFIGURATION）源码页：装载期据此实例化 PROGRAM、
// 把配置级/资源级 VAR_GLOBAL 并入全局表、派生 TASK 调度表（见 RuntimeEngine 那条链）。
// 骨架以注释形态预置：注释不参与解析，抄错也不会引入语法错误，而空白页等于把
// 文法留给用户去翻文档。
void EditorWindow::openConfig()
{
    if (m_configPage != nullptr) {
        m_tabs->setCurrentWidget(m_configPage);
        return;
    }
    auto* e = new StEditor;
    new StHighlighter(e->document());
    const QString cfg = QString::fromStdString(m_doc.configText);
    e->setPlainText(cfg.isEmpty()
                        ? tr("(* CONFIGURATION 骨架（本段是注释，照抄要改的那几行）：\n"
                             "CONFIGURATION 配置名\n"
                             "  VAR_GLOBAL\n"
                             "    全局名 : INT := 0;\n"
                             "  END_VAR\n"
                             "  TASK(任务名(INTERVAL := T#20ms, PRIORITY := 1));\n"
                             "  PROGRAM 实例名 : POU名 WITH 任务名;\n"
                             "  RESOURCE 资源名 ON 资源类型名\n"
                             "    TASK(任务名(SINGLE, PRIORITY := 2));\n"
                             "    PROGRAM 实例名2 : POU名2 WITH 任务名;\n"
                             "  END_RESOURCE\n"
                             "END_CONFIGURATION\n"
                             "*)\n"
                             "\n"
                             "说明：INTERVAL 必须是 TIME 字面量；PRIORITY 必写；\n"
                             "SINGLE 与 INTERVAL 互斥；被实例化的 POU 只能是 ST PROGRAM。\n")
                        : cfg);
    m_configEditor = e;
    m_configPage = e;
    e->setReadOnly(runtimeActive());
    connect(e, &QPlainTextEdit::textChanged, this, [this] {
        setDirty(true);
        m_stRefreshTimer.start(300);
    });
    connect(e, &QPlainTextEdit::cursorPositionChanged, this,
            &EditorWindow::updateStatusIndicators);
    connect(e, &QPlainTextEdit::selectionChanged, this,
            &EditorWindow::updateStatusIndicators);
    e->SetSymbolHoverProvider([this](const QString& ident) {
        return formatSymbolHoverTip(QString(), ident);
    });
    const int index = m_tabs->addTab(
        e, ProjectExplorer::PouIcon(ladderapp::PouLanguage::St,
                                    ladderapp::PouKind::FunctionBlock),
        kConfigTabName);
    m_tabs->setTabToolTip(
        index, tr("配置 · CONFIGURATION...END_CONFIGURATION（实例化 PROGRAM / 任务绑定 "
                  "/ 配置级全局变量）；改了组态段须停机完整下载，在线修改不接受"));
    m_tabs->setCurrentIndex(index);
    m_stRefreshTimer.start(50);
}

void EditorWindow::closeConfigTab()
{
    if (m_configPage == nullptr) return;
    const int index = m_tabs->indexOf(m_configPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_configPage->deleteLater();
    m_configPage = nullptr;
    m_configEditor = nullptr;
}

// ---- 库管理器：导入/删除/更新/创建库（内容拷贝进工程，见 LibraryDoc.hpp）----
void EditorWindow::openLibraryManager()
{
    syncEditorsToDoc();   // 先回写，库 POU 的导入冲突按最新源码判定
    // 库管理器持有 ProjectDoc& 并在对话框打开期间**就地改**它（ImportLibrary /
    // RemoveLibrary 都是直接写 m_doc），所以按"取消"或点标题栏 ✕ 关闭时，改动已经
    // 留在内存工程里了：m_dirty 还是 false、设备树还是旧的，用户完全察觉不到，
    // 而下一次不相关的 Ctrl+S 就把它写进了文件 —— 整段是"取消"也救不回来的那种
    // 数据损坏。这里先存一份快照（ProjectDoc 是纯值聚合，直接拷贝即可，不必绕
    // JSON 往返），取消且确有改动时回滚。
    // 紧邻的 syncEditorsToDoc() 保证了此刻 m_doc 就等于各页签看到的内容，所以回滚后
    // 页签与文档仍然自洽，不需要重建页签，也不用动 m_dirty。
    const ladderapp::ProjectDoc snapshot = m_doc;
    LibraryManagerDialog dlg(m_doc, this);
    // IR 级库导出的编译回调：走本窗口的编译路径（与 F7 检查同源），见
    // CompilePouIrBodiesFor。编译发生在导出确认时，用的是对话框就地改完后的 m_doc。
    dlg.SetIrBodyCompiler(
        [this](const std::vector<std::string>& names,
               std::map<std::string, IrPouExport>& out,
               std::vector<std::string>& errs) {
            return CompilePouIrBodiesFor(m_doc, ProjDirOf(m_filePath),
                                         m_doc.ethercat.cycleUs, names, out, errs);
        });
    if (MDialog::Exec(&dlg) != QDialog::Accepted) {
        if (dlg.Changed()) {
            m_doc = snapshot;
            m_explorer->Rebuild(m_doc);
            m_stRefreshTimer.start(50);
        }
        return;
    }
    if (!dlg.Changed()) return;
    // 同步受影响的已打开页签：关闭被删或被库更新覆盖的 POU 页签，重载类型/全局/任务/符号/保持视图，
    // 防止下次 syncEditorsToDoc() 用旧页签内容静默回滚刚导入或更新的库。
    {
        QStringList toClose;
        QStringList toReopen;
        for (const auto& [tabName, tab] : m_pouTabs) {
            (void)tab;
            const std::string stdName = tabName.toStdString();
            const ladderapp::PouDoc* nowPou = m_doc.FindPou(stdName);
            const ladderapp::PouDoc* oldPou = snapshot.FindPou(stdName);
            if (nowPou == nullptr) {
                toClose << tabName;
            } else if (oldPou == nullptr || nowPou->text != oldPou->text ||
                       nowPou->vars.size() != oldPou->vars.size() ||
                       nowPou->ladder != oldPou->ladder ||
                       nowPou->fbd != oldPou->fbd ||
                       nowPou->sfc != oldPou->sfc ||
                       nowPou->cfc != oldPou->cfc) {
                toClose << tabName;
                toReopen << tabName;
            }
        }
        for (const QString& nm : toClose) closePouTab(nm, false);
        for (const QString& nm : toReopen) openPouTab(nm);
        if (m_typesEditor != nullptr)
            m_typesEditor->setPlainText(QString::fromStdString(m_doc.stTypes));
        if (m_globalsW != nullptr)
            m_globalsW->Reload(m_doc.globals);
        if (m_tasksW != nullptr) {
            m_tasksW->SetPrograms(m_doc.pous);
            m_tasksW->Reload(m_doc.tasks);
        }
        if (m_retainW != nullptr) m_retainW->Reload(m_doc);
        if (m_symbolsW != nullptr) m_symbolsW->Reload(m_doc);
    }
    // 工程对象变了（POU/TYPE 增删）：树、ST 补全/输入助手、保存状态全部重建
    m_explorer->Rebuild(m_doc);
    m_stRefreshTimer.start(50);
    setDirty(true);
}

//-----------------------------------------------------------------------------
// 网络组态（可视化拓扑）：主站 + 从站链路 + 设备目录，拖入外部节点。
// 与运动组态同一套"草稿 -> 应用到工程"口径；slave >= 0 = 打开后定位到该从站。
//-----------------------------------------------------------------------------
void EditorWindow::openNetTopologyTab(int slave)
{
    if (m_netTopoPage != nullptr) {
        m_netTopoW->Reload(m_doc);   // 轴 / IO 位 / ESI 列表可能刚改过
        m_tabs->setCurrentWidget(m_netTopoPage);
        if (slave >= 0) m_netTopoW->SelectSlave(slave);
        return;
    }
    syncEditorsToDoc();   // 从站引用徽标要按最新轴 / IO 位算
    auto* w = new NetTopologyDialog(m_doc, nullptr, /*embedded=*/true);
    connect(w, &NetTopologyDialog::changed, this, [this] {
        m_netTopoDirty = true;
        setDirty(true);
        m_cfgTimer.start();   // 设备树上的从站叶/计数跟着刷新（合并节流）
    });
    connect(w, &NetTopologyDialog::applyRequested, this,
            &EditorWindow::applyNetTopologyPage);
    connect(w, &NetTopologyDialog::portsRequested, this, &EditorWindow::openNetworkConfig);
    connect(w, &NetTopologyDialog::addAxisRequested, this,
            &EditorWindow::addAxisFromNetTopo);
    connect(w, &NetTopologyDialog::addBitsRequested, this,
            &EditorWindow::addBitsFromNetTopo);
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("network")),
                                     kNetTopoTabName);
    m_tabs->setTabToolTip(
        index,
        tr("EtherCAT 从站链路 + 设备目录（拖入外部节点）· 站号 = 链路位置 · "
           "点\"应用到工程\"或保存时自动应用"));
    m_tabs->setCurrentIndex(index);
    m_netTopoPage = w;
    m_netTopoW = w;
    m_netTopoDirty = false;
    if (slave >= 0) w->SelectSlave(slave);
}

void EditorWindow::closeNetTopologyTab()
{
    if (m_netTopoPage == nullptr) return;
    if (m_netTopoDirty)
        applyNetTopologyPage();   // 关页前不让编辑丢（校验不过就留在工程外）
    const int index = m_tabs->indexOf(m_netTopoPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_netTopoPage->deleteLater();
    m_netTopoPage = nullptr;
    m_netTopoW = nullptr;
    m_netTopoDirty = false;
}

void EditorWindow::applyNetTopologyPage()
{
    if (m_netTopoW == nullptr) {
        m_netTopoDirty = false;
        return;
    }
    QString why;
    if (!m_netTopoW->Validate(&why)) {
        statusBar()->showMessage(tr("网络组态未应用：%1").arg(why), 8000);
        return;
    }
    m_doc.ethercat.esiDevices = m_netTopoW->Slaves();
    // 站号 = 链路位置：落库前再走一次公共口径，防止别处改过顺序
    ladderapp::RenumberEtherCatSlaves(m_doc.ethercat);
    m_netTopoDirty = false;
    m_explorer->Rebuild(m_doc);   // 机架 / 从站叶 / 轴 / IO 位计数跟着变
    setDirty(true);
    statusBar()->showMessage(tr("网络组态已应用到工程（%1 台从站）")
                                 .arg(m_doc.ethercat.esiDevices.size()),
                             4000);
}

// 从站 -> 一条轴 / 一批 IO 位：页内算好条目，这里落库（命名冲突挡在这里，不让脏名字进工程）
void EditorWindow::addAxisFromNetTopo(const ladderapp::AxisConfig& axis)
{
    for (const auto& a : m_doc.ethercat.axes) {
        if (a.name == axis.name) {
            statusBar()->showMessage(
                tr("轴 %1 已存在，未添加（可在网络组态页改型号后重试）")
                    .arg(QString::fromStdString(axis.name)),
                8000);
            return;
        }
    }
    m_doc.ethercat.axes.push_back(axis);
    // 只换引用：从站链路还可能是未应用的草稿，按文档重载会把它抹掉
    if (m_netTopoW != nullptr) m_netTopoW->RefreshRefs(m_doc);
    m_explorer->Rebuild(m_doc);
    setDirty(true);
    m_cfgTimer.start();
    statusBar()->showMessage(tr("已添加轴 %1（站 %2）")
                                 .arg(QString::fromStdString(axis.name))
                                 .arg(axis.slave),
                             4000);
}

void EditorWindow::addBitsFromNetTopo(const std::vector<ladderapp::IoBitConfig>& bits)
{
    int added = 0;
    for (const auto& b : bits) {
        bool clash = false;
        for (const auto& e : m_doc.ethercat.ioBits) {
            if (e.name == b.name) {
                clash = true;
                break;
            }
        }
        if (clash) continue;   // 同名位已存在：跳过而不是覆盖（名字是导出符号）
        m_doc.ethercat.ioBits.push_back(b);
        ++added;
    }
    if (m_netTopoW != nullptr) m_netTopoW->RefreshRefs(m_doc);   // 同上：不动从站草稿
    m_explorer->Rebuild(m_doc);
    if (added > 0) setDirty(true);
    m_cfgTimer.start();
    statusBar()->showMessage(added > 0
                                 ? tr("已添加 %1 个 IO 位").arg(added)
                                 : tr("没有新增 IO 位（同名条目已存在）"),
                             4000);
}

// ---- 网络组态：串口/网口协议与内置服务端口（CODESYS Device → 网络组态）----
void EditorWindow::openNetworkConfig()
{
    syncEditorsToDoc();
    NetworkConfigDialog dlg(m_doc.network, this);
    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;
    m_doc.network = dlg.Result();
    m_explorer->Rebuild(m_doc);
    setDirty(true);
}

// ---- 记忆区（CODESYS 编译 → 记忆区）----
// 口径来自工程：容量在 memory 段、清单是各 POU/全局变量的 AT 定位，
// 两者都只随工程变化，所以是"编译视图"而不是"运行期视图" —— 离线就能画全。
// 装载期 runtime 拿同一份 memory 定容并拒绝越界，两边不会对不上。
void EditorWindow::openMemoryConfig()
{
    syncEditorsToDoc();
    // 容量是"边调边生效"的（capacityChanged 实时写回 m_doc），所以先留底：
    // 取消要连划分带未保存标记一起回退，否则按下 Cancel 工程却留下了新容量。
    const ladderapp::MemoryConfig memSnapshot = m_doc.memory;
    const bool wasDirty = m_dirty;
    MemoryDialog dlg(m_doc, this);
    connect(&dlg, &MemoryDialog::capacityChanged, this, [this, &dlg] {
        m_doc.memory = dlg.Result();
        setDirty(true);          // 划分随工程保存，下次装载按新容量校验
    });
    connect(&dlg, &MemoryDialog::refreshRequested, this, [this, &dlg] {
        syncEditorsToDoc();      // "重新统计"前先把编辑器页签内容刷回文档
        dlg.Reload(m_doc);
    });
    if (MDialog::Exec(&dlg) != QDialog::Accepted) {
        m_doc.memory = memSnapshot;
        setDirty(wasDirty);
        refreshResourceTab();    // 资源使用表页签是同一份划分的另一个实时视图
        return;
    }
    m_doc.memory = dlg.Result();
}

// ---- 设备管理器（Device 页签，LA1 协议连 runtime）----
bool EditorWindow::confirmSwitchLoadedContext()
{
    if (m_dbg != nullptr || m_dbgMode != DbgMode::None) {
        QMessageBox::information(
            this, tr("先停止调试"),
            tr("正在调试。切换设备或应用会重载编辑器里的程序，先停止调试再切。"));
        return false;
    }
    if (m_devicePage != nullptr && m_devicePage->IsConnected()) {
        QMessageBox::information(
            this, tr("先断开设备"),
            tr("当前已连接设备。切换设备或应用会重载编辑器里的程序，"
               "先断开连接再切。"));
        return false;
    }
    return true;
}

void EditorWindow::renameDevice(int index)
{
    // The device name goes into the project file (devices section). Old projects have an
    // empty table, so fill in the one default device first: otherwise the rename edits the
    // rendered node while the file keeps an empty table.
    const std::vector<ladderapp::DeviceInstance> devs =
        ladderapp::EffectiveDevices(m_doc.devices);
    if (index < 0 || index >= int(devs.size())) return;
    const QString old = QString::fromStdString(devs[size_t(index)].name);
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("重命名设备"), tr("设备名："),
                                               QLineEdit::Normal, old, &ok)
                             .trimmed();
    if (!ok || name.isEmpty() || name == old) return;

    std::string why;
    // RenameDevice trims, checks uniqueness against the whole table, and only
    // commits on success (see ProjectDoc.hpp); the UI keeps no rules of its own.
    if (!ladderapp::RenameDevice(m_doc, size_t(index), name.toStdString(), why)) {
        QMessageBox::warning(this, tr("重命名设备"),
                             tr("这个设备名不能用：%1").arg(QString::fromStdString(why)));
        return;
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
}

void EditorWindow::showDeviceProperties(int index)
{
    const std::vector<ladderapp::DeviceInstance> devs =
        ladderapp::EffectiveDevices(m_doc.devices);
    if (index < 0 || index >= int(devs.size())) return;
    const ladderapp::DeviceInstance d = devs[size_t(index)];
    const ladderapp::DeviceTypeInfo* type = ladderapp::FindDeviceType(d.typeId);

    QDialog dlg(this);
    dlg.setWindowTitle(tr("设备属性"));
    auto* form = new QFormLayout;
    auto* nameEdit = new QLineEdit(QString::fromStdString(d.name), &dlg);
    nameEdit->setObjectName(QStringLiteral("deviceName"));
    form->addRow(tr("设备名"), nameEdit);

    // The type is switchable (any installed PLC description). Switching changes the
    // identity and the parameter table below; this device's program and I/O
    // configuration stay where they are -- that is what "replace" means here.
    auto* typeCombo = new QComboBox(&dlg);
    typeCombo->setObjectName(QStringLiteral("deviceTypeCombo"));
    for (const auto& t : ladderapp::DeviceTypes()) {
        if (!t.plc) continue;
        typeCombo->addItem(
            QString::fromStdString(t.label + "  ·  " + t.vendor + " " + t.version),
            QString::fromStdString(t.id));
    }
    for (int i = 0; i < typeCombo->count(); ++i) {
        if (typeCombo->itemData(i).toString() == QString::fromStdString(d.typeId)) {
            typeCombo->setCurrentIndex(i);
            break;
        }
    }
    if (type == nullptr) {
        // Uninstalled type: show it as it is and still let the user pick an installed
        // one -- never substitute silently.
        typeCombo->addItem(tr("（未安装：%1）").arg(QString::fromStdString(d.typeId)),
                           QString::fromStdString(d.typeId));
        typeCombo->setCurrentIndex(typeCombo->count() - 1);
    }
    form->addRow(tr("类型"), typeCombo);

    // With several devices the address is what actually tells them apart: switching the
    // active device pre-fills these two values into the device manager (fills only, no
    // connect).
    auto* hostEdit = new QLineEdit(QString::fromStdString(ladderapp::DeviceHost(d)), &dlg);
    hostEdit->setObjectName(QStringLiteral("deviceHost"));
    hostEdit->setPlaceholderText(tr("设备 IP 或主机名（可留空）"));
    form->addRow(tr("设备地址"), hostEdit);
    auto* portSpin = new QSpinBox(&dlg);
    portSpin->setObjectName(QStringLiteral("devicePort"));
    portSpin->setRange(0, 65535);
    portSpin->setSpecialValueText(tr("默认"));
    portSpin->setValue(ladderapp::DevicePort(d));
    form->addRow(tr("端口"), portSpin);

    // ---- parameter table of the selected description ----
    // Values are kept per key and carried across a type change in this dialog, so
    // picking another type does not silently throw away what the user just typed.
    nlohmann::json values = d.params.is_object() ? d.params : nlohmann::json::object();
    auto* paramHost = new QWidget(&dlg);
    auto* paramForm = new QFormLayout(paramHost);
    paramForm->setContentsMargins(0, 0, 0, 0);
    form->addRow(QString(), paramHost);

    struct ParamRow {
        QString key;
        ladderapp::DeviceParamType type = ladderapp::DeviceParamType::Text;
        QWidget* widget = nullptr;
    };
    std::vector<ParamRow> rows;

    const auto harvest = [&values, &rows]() {
        for (const ParamRow& r : rows) {
            const std::string key = r.key.toStdString();
            switch (r.type) {
                case ladderapp::DeviceParamType::Int:
                    values[key] =
                        static_cast<qint64>(static_cast<QSpinBox*>(r.widget)->value());
                    break;
                case ladderapp::DeviceParamType::Float:
                    values[key] = static_cast<QDoubleSpinBox*>(r.widget)->value();
                    break;
                case ladderapp::DeviceParamType::Bool:
                    values[key] = static_cast<QCheckBox*>(r.widget)->isChecked();
                    break;
                case ladderapp::DeviceParamType::Choice:
                    values[key] =
                        static_cast<QComboBox*>(r.widget)->currentText().toStdString();
                    break;
                case ladderapp::DeviceParamType::Text:
                    values[key] = static_cast<QLineEdit*>(r.widget)->text().toStdString();
                    break;
            }
        }
    };

    const auto clearRows = [paramForm]() {
        while (paramForm->count() > 0) {
            QLayoutItem* item = paramForm->takeAt(0);
            delete item->widget();
            delete item;
        }
    };

    // The description parser already proved these parse; a failure here can only mean
    // "0", never a crash.
    const auto defaultInt = [](const ladderapp::DeviceParamDef& p) {
        bool ok = false;
        const int v = QString::fromStdString(p.defaultValue).toInt(&ok);
        return ok ? v : 0;
    };
    const auto defaultDouble = [](const ladderapp::DeviceParamDef& p) {
        bool ok = false;
        const double v = QString::fromStdString(p.defaultValue).toDouble(&ok);
        return ok ? v : 0.0;
    };

    const auto rebuild = [&](const ladderapp::DeviceTypeInfo* t) {
        clearRows();
        rows.clear();
        paramHost->setVisible(t != nullptr && !t->params.empty());
        if (t == nullptr) return;
        for (const auto& p : t->params) {
            const auto it = values.find(p.key);
            QWidget* w = nullptr;
            switch (p.type) {
                case ladderapp::DeviceParamType::Int: {
                    auto* sb = new QSpinBox(paramHost);
                    sb->setRange(p.hasMin ? int(p.min) : -2147483647,
                                 p.hasMax ? int(p.max) : 2147483647);
                    sb->setValue(it != values.end() && it->is_number_integer() ? it->get<int>()
                                                                             : defaultInt(p));
                    if (!p.unit.empty())
                        sb->setSuffix(QStringLiteral(" ") + QString::fromStdString(p.unit));
                    w = sb;
                    break;
                }
                case ladderapp::DeviceParamType::Float: {
                    auto* dsb = new QDoubleSpinBox(paramHost);
                    dsb->setDecimals(3);
                    dsb->setRange(p.hasMin ? p.min : -1.0e12, p.hasMax ? p.max : 1.0e12);
                    dsb->setValue(it != values.end() && it->is_number()
                                      ? it->get<double>()
                                      : defaultDouble(p));
                    if (!p.unit.empty())
                        dsb->setSuffix(QStringLiteral(" ") + QString::fromStdString(p.unit));
                    w = dsb;
                    break;
                }
                case ladderapp::DeviceParamType::Bool: {
                    auto* cb = new QCheckBox(paramHost);
                    cb->setChecked(it != values.end() && it->is_boolean()
                                       ? it->get<bool>()
                                       : p.defaultValue == "true");
                    w = cb;
                    break;
                }
                case ladderapp::DeviceParamType::Choice: {
                    auto* cb = new QComboBox(paramHost);
                    for (const auto& o : p.options)
                        cb->addItem(QString::fromStdString(o));
                    const QString want =
                        it != values.end() && it->is_string()
                            ? QString::fromStdString(it->get<std::string>())
                            : QString::fromStdString(p.defaultValue);
                    const int at = cb->findText(want);
                    cb->setCurrentIndex(at >= 0 ? at : 0);
                    w = cb;
                    break;
                }
                case ladderapp::DeviceParamType::Text: {
                    auto* le = new QLineEdit(paramHost);
                    le->setText(it != values.end() && it->is_string()
                                    ? QString::fromStdString(it->get<std::string>())
                                    : QString::fromStdString(p.defaultValue));
                    w = le;
                    break;
                }
            }
            if (w == nullptr) continue;
            if (!p.note.empty()) w->setToolTip(QString::fromStdString(p.note));
            w->setObjectName(QStringLiteral("deviceParam_") +
                             QString::fromStdString(p.key));
            paramForm->addRow(QString::fromStdString(p.label), w);
            rows.push_back(ParamRow{QString::fromStdString(p.key), p.type, w});
        }
    };
    rebuild(type);

    auto* note = new QLabel(type != nullptr ? QString::fromStdString(type->note)
                                            : QString(), &dlg);
    note->setWordWrap(true);
    note->setObjectName(QStringLiteral("hintLabel"));
    form->addRow(QString(), note);
    connect(typeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [&](int) {
                harvest();
                const ladderapp::DeviceTypeInfo* nt = ladderapp::FindDeviceType(
                    typeCombo->currentData().toString().toStdString());
                rebuild(nt);
                note->setText(nt != nullptr ? QString::fromStdString(nt->note) : QString());
            });

    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    auto* lay = new QVBoxLayout(&dlg);
    lay->addLayout(form);
    lay->addWidget(bb);
    dlg.resize(460, 380);
    if (dlg.exec() != QDialog::Accepted) return;
    harvest();

    // Do every edit on a copy and swap it in at once: a successful rename followed by a
    // failing type change must not leave a half-applied result.
    ladderapp::ProjectDoc edited = m_doc;
    std::string why;
    if (!ladderapp::RenameDevice(edited, size_t(index), nameEdit->text().toStdString(),
                                 why)) {
        QMessageBox::warning(this, tr("设备属性"),
                             tr("设备名不能用：%1").arg(QString::fromStdString(why)));
        return;
    }
    const std::string typeId = typeCombo->currentData().toString().toStdString();
    std::vector<std::string> changes;
    // Keeping the current type must not run through the repository: an uninstalled
    // description would otherwise make the name/address fields uneditable.
    if (typeId != d.typeId &&
        !ladderapp::ReplaceDevice(edited, size_t(index), typeId, &changes, why)) {
        QMessageBox::warning(this, tr("设备属性"),
                             tr("类型换不了：%1").arg(QString::fromStdString(why)));
        return;
    }
    std::vector<ladderapp::DeviceInstance> after =
        ladderapp::EffectiveDevices(edited.devices);
    if (!ladderapp::SetDeviceAddress(after[size_t(index)], hostEdit->text().toStdString(),
                                     portSpin->value(), why)) {
        QMessageBox::warning(this, tr("设备属性"),
                             tr("地址不能用：%1").arg(QString::fromStdString(why)));
        return;
    }
    const ladderapp::DeviceTypeInfo* nt = ladderapp::FindDeviceType(typeId);
    if (nt != nullptr) {
        nlohmann::json params = after[size_t(index)].params.is_object()
                                    ? after[size_t(index)].params
                                    : nlohmann::json::object();
        // Only keys the selected description declares: a parameter dropped by the type
        // change must not come back through a widget of the old table.
        for (const auto& p : nt->params) {
            const auto it = values.find(p.key);
            if (it != values.end()) params[p.key] = *it;
        }
        std::string perr;
        if (!ladderapp::ValidateDeviceParams(*nt, params, perr)) {
            QMessageBox::warning(
                this, tr("设备属性"),
                tr("参数不能用：%1").arg(QString::fromStdString(perr)));
            return;
        }
        after[size_t(index)].params = std::move(params);
    }
    edited.devices = std::move(after);
    m_doc = std::move(edited);
    setDirty(true);
    m_explorer->Rebuild(m_doc);
    if (!changes.empty()) {
        QStringList lines;
        for (const auto& c : changes) lines << QString::fromStdString(c);
        QMessageBox::information(
            this, tr("设备属性"),
            tr("设备已换成新描述，以下内容跟着变了：\n%1").arg(lines.join(QStringLiteral("\n"))));
    }
}

void EditorWindow::replaceDevice(int index)
{
    const std::vector<ladderapp::DeviceInstance> devs =
        ladderapp::EffectiveDevices(m_doc.devices);
    if (index < 0 || index >= int(devs.size())) return;
    const ladderapp::DeviceInstance d = devs[size_t(index)];
    const ladderapp::DeviceTypeInfo* cur = ladderapp::FindDeviceType(d.typeId);

    QDialog dlg(this);
    dlg.setWindowTitle(tr("替换设备"));
    auto* form = new QFormLayout;
    form->addRow(tr("设备"),
                 new QLabel(QString::fromStdString(d.name), &dlg));
    form->addRow(tr("当前类型"),
                 new QLabel(cur != nullptr
                                ? QString::fromStdString(cur->label + "  ·  " + cur->vendor +
                                                         " " + cur->version)
                                : tr("（未安装：%1）").arg(QString::fromStdString(d.typeId)),
                            &dlg));
    auto* typeCombo = new QComboBox(&dlg);
    typeCombo->setObjectName(QStringLiteral("replaceTypeCombo"));
    for (const auto& t : ladderapp::DeviceTypes()) {
        if (!t.plc || t.id == d.typeId) continue;
        typeCombo->addItem(
            QString::fromStdString(t.label + "  ·  " + t.vendor + " " + t.version),
            QString::fromStdString(t.id));
    }
    if (typeCombo->count() == 0) {
        QMessageBox::information(
            this, tr("替换设备"),
            tr("设备存储库里没有另一种可换的 PLC 类型（「设备存储库…」里可以安装描述）。"));
        return;
    }
    form->addRow(tr("换成"), typeCombo);
    auto* note = new QLabel(
        tr("设备名、地址与本机程序/组态都保留；新描述里没有的参数会被丢弃，"
           "超出新描述参数的默认范围的值会改回默认值。换完会列出改了什么。"),
        &dlg);
    note->setWordWrap(true);
    note->setObjectName(QStringLiteral("hintLabel"));
    form->addRow(QString(), note);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    auto* lay = new QVBoxLayout(&dlg);
    lay->addLayout(form);
    lay->addWidget(bb);
    dlg.resize(460, 220);
    if (dlg.exec() != QDialog::Accepted) return;

    std::vector<std::string> changes;
    std::string why;
    if (!ladderapp::ReplaceDevice(
            m_doc, size_t(index), typeCombo->currentData().toString().toStdString(),
            &changes, why)) {
        QMessageBox::warning(this, tr("替换设备"),
                             tr("换不了：%1").arg(QString::fromStdString(why)));
        return;
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
    QString msg = tr("设备「%1」已替换。").arg(QString::fromStdString(d.name));
    if (!changes.empty()) {
        QStringList lines;
        for (const auto& c : changes) lines << QString::fromStdString(c);
        msg += tr("\n以下内容跟着变了：\n%1").arg(lines.join(QStringLiteral("\n")));
    }
    QMessageBox::information(this, tr("替换设备"), msg);
}

void EditorWindow::addDevice()
{
    std::vector<const ladderapp::DeviceTypeInfo*> types;
    for (const auto& t : ladderapp::DeviceTypes())
        if (t.plc) types.push_back(&t);
    if (types.empty()) {
        QMessageBox::information(this, tr("插入设备"),
                                 tr("设备存储库里没有可用的 PLC 类型。"));
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle(tr("插入设备"));
    auto* form = new QFormLayout;
    const int n = int(ladderapp::EffectiveDevices(m_doc.devices).size());
    // Not translated on purpose: the device name is an identifier written into the
    // project file (and referenced by activeDevice), so it must not follow the UI
    // language.
    auto* nameEdit = new QLineEdit(QStringLiteral("Device %1").arg(n + 1), &dlg);
    nameEdit->setObjectName(QStringLiteral("deviceName"));
    form->addRow(tr("设备名"), nameEdit);
    auto* typeCombo = new QComboBox(&dlg);
    typeCombo->setObjectName(QStringLiteral("deviceTypeCombo"));
    for (const auto* t : types) {
        typeCombo->addItem(
            QString::fromStdString(t->label + "  ·  " + t->vendor + " " + t->version),
            QString::fromStdString(t->id));
    }
    form->addRow(tr("类型"), typeCombo);
    auto* note = new QLabel(
        tr("每台设备有自己的程序与 I/O 组态：新设备从空白程序和默认组态起步，"
           "不复制当前设备的程序。插完右键它选「设为活动设备」开始编辑。"),
        &dlg);
    note->setWordWrap(true);
    note->setObjectName(QStringLiteral("hintLabel"));
    form->addRow(QString(), note);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    auto* lay = new QVBoxLayout(&dlg);
    lay->addLayout(form);
    lay->addWidget(bb);
    dlg.resize(440, 240);
    if (dlg.exec() != QDialog::Accepted) return;

    std::string why;
    if (!ladderapp::AddDevice(m_doc, nameEdit->text().toStdString(),
                              typeCombo->currentData().toString().toStdString(), why)) {
        QMessageBox::warning(this, tr("插入设备"),
                             tr("插不进来：%1").arg(QString::fromStdString(why)));
        return;
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
}

void EditorWindow::removeDevice(int index)
{
    const std::vector<ladderapp::DeviceInstance> devs =
        ladderapp::EffectiveDevices(m_doc.devices);
    if (index < 0 || index >= int(devs.size())) return;
    const QString name = QString::fromStdString(devs[size_t(index)].name);
    if (QMessageBox::question(
            this, tr("删除设备"),
            tr("从工程里删除设备「%1」？\n它的程序（POU、任务、报警、配方、画面）与"
               "I/O 组态会一起删除，其他设备不受影响。此操作不能撤销。")
                .arg(name)) != QMessageBox::Yes)
        return;
    std::string why;
    if (!ladderapp::RemoveDevice(m_doc, size_t(index), why)) {
        QMessageBox::warning(this, tr("删除设备"),
                             tr("删不掉：%1").arg(QString::fromStdString(why)));
        return;
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
}

void EditorWindow::setActiveDevice(int index)
{
    if (!confirmSwitchLoadedContext()) return;
    const std::vector<ladderapp::DeviceInstance> devs =
        ladderapp::EffectiveDevices(m_doc.devices);
    if (index < 0 || index >= int(devs.size())) return;
    const QString name = QString::fromStdString(devs[size_t(index)].name);
    // The open POU tabs are the truth for the device being left: flush them into the
    // document first, otherwise the switch captures a stale program and the edits
    // disappear with the tabs (same rule as switching applications).
    syncEditorsToDoc();
    std::string why;
    if (!ladderapp::SetActiveDevice(m_doc, size_t(index), why)) {
        QMessageBox::warning(this, tr("设为活动设备"),
                             tr("切不过去：%1").arg(QString::fromStdString(why)));
        return;
    }
    // The whole device context changed underneath every tab (program + I/O
    // configuration), so reload exactly like opening a project.
    loadFromDoc();
    setDirty(true);
    const std::vector<ladderapp::DeviceInstance> after =
        ladderapp::EffectiveDevices(m_doc.devices);
    if (index < int(after.size())) {
        const ladderapp::DeviceInstance& d = after[size_t(index)];
        // Fill the address only, do not connect: switching the download target is not the
        // same as reaching it.
        if (m_devicePage != nullptr) {
            const QString host = QString::fromStdString(ladderapp::DeviceHost(d));
            if (!host.isEmpty())
                m_devicePage->SetTargetAddress(host, ladderapp::DevicePort(d));
        }
        statusBar()->showMessage(tr("活动设备：%1（下载目标）").arg(name), 6000);
    }
}

void EditorWindow::showDeviceRepository()
{
    DeviceRepositoryDialog dlg(this);
    dlg.exec();
    if (dlg.Changed()) {
        // The repository changed: devices that showed "unknown type" may now be known.
        // The project itself is untouched.
        m_explorer->Rebuild(m_doc);
    }
}

void EditorWindow::scanDevices()
{
    DeviceScanDialog dlg(this);
    const std::vector<ladderapp::DeviceInstance> devs =
        ladderapp::EffectiveDevices(m_doc.devices);
    if (!devs.empty()) {
        const ladderapp::DeviceInstance& active =
            devs[size_t(ladderapp::EffectiveActiveDeviceIndex(m_doc))];
        const int port = ladderapp::DevicePort(active);
        if (port > 0) dlg.SetDefaultPort(port);
    }
    if (dlg.exec() != QDialog::Accepted) return;
    const DeviceScanner::Result r = dlg.Selected();

    if (dlg.WantsUseAddress()) {
        if (m_devicePage != nullptr) {
            m_devicePage->SetTargetAddress(r.host, r.port);
            openDeviceManager();
        }
        statusBar()->showMessage(
            tr("连接地址已填入设备管理器：%1:%2").arg(r.host).arg(r.port), 6000);
        return;
    }
    if (!dlg.WantsAddDevice()) return;

    // A found controller is added as this product's controller: the scan reports a
    // product/model, not a description id, so claiming "it is type X" would be a guess.
    int n = int(devs.size());
    QString name;
    for (int i = 1; i <= 1000; ++i) {
        name = QStringLiteral("Device %1").arg(n + i);
        bool taken = false;
        for (const auto& d : devs) {
            if (QString::fromStdString(d.name).compare(name, Qt::CaseInsensitive) == 0)
                taken = true;
        }
        if (!taken) break;
    }
    std::string why;
    if (!ladderapp::AddDevice(m_doc, name.toStdString(), "ladderapp.plc", why)) {
        QMessageBox::warning(this, tr("扫描设备"),
                             tr("加不进来：%1").arg(QString::fromStdString(why)));
        return;
    }
    std::vector<ladderapp::DeviceInstance> after =
        ladderapp::EffectiveDevices(m_doc.devices);
    if (!ladderapp::SetDeviceAddress(after.back(), r.host.toStdString(), int(r.port),
                                     why)) {
        QMessageBox::warning(this, tr("扫描设备"),
                             tr("地址不能用：%1").arg(QString::fromStdString(why)));
    } else {
        m_doc.devices = std::move(after);
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
    statusBar()->showMessage(
        tr("已添加设备「%1」→ %2:%3（右键它选「设为活动设备」）")
            .arg(name)
            .arg(r.host)
            .arg(r.port),
        8000);
}

void EditorWindow::addApplication()
{
    const int n = int(ladderapp::EffectiveApplications(m_doc.applications).size());
    bool ok = false;
    const QString name =
        QInputDialog::getText(this, tr("添加应用"), tr("应用名："), QLineEdit::Normal,
                              QStringLiteral("App%1").arg(n + 1), &ok)
            .trimmed();
    if (!ok || name.isEmpty()) return;
    std::string why;
    if (!ladderapp::AddApplication(m_doc, name.toStdString(), why)) {
        QMessageBox::warning(this, tr("添加应用"),
                             tr("加不进来：%1").arg(QString::fromStdString(why)));
        return;
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
    statusBar()->showMessage(
        tr("已添加应用「%1」（未装载：右键它选「设为活动应用」切换）").arg(name), 8000);
}

void EditorWindow::removeApplication(int index)
{
    const std::vector<ladderapp::ApplicationInstance> apps =
        ladderapp::EffectiveApplications(m_doc.applications);
    if (index < 0 || index >= int(apps.size())) return;
    const QString name = QString::fromStdString(apps[size_t(index)].name);
    if (QMessageBox::question(
            this, tr("删除应用"),
            tr("删除应用「%1」及其程序（POU、任务、报警、配方、画面）？\n"
               "此操作不能撤销。")
                .arg(name)) != QMessageBox::Yes)
        return;
    std::string why;
    if (!ladderapp::RemoveApplication(m_doc, size_t(index), why)) {
        QMessageBox::warning(this, tr("删除应用"),
                             tr("删不掉：%1").arg(QString::fromStdString(why)));
        return;
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
}

void EditorWindow::renameApplication(int index)
{
    const std::vector<ladderapp::ApplicationInstance> apps =
        ladderapp::EffectiveApplications(m_doc.applications);
    if (index < 0 || index >= int(apps.size())) return;
    const QString old = QString::fromStdString(apps[size_t(index)].name);
    bool ok = false;
    const QString name =
        QInputDialog::getText(this, tr("重命名应用"), tr("应用名："), QLineEdit::Normal,
                              old, &ok)
            .trimmed();
    if (!ok || name.isEmpty() || name == old) return;
    std::string why;
    if (!ladderapp::RenameApplication(m_doc, size_t(index), name.toStdString(), why)) {
        QMessageBox::warning(this, tr("重命名应用"),
                             tr("这个应用名不能用：%1")
                                 .arg(QString::fromStdString(why)));
        return;
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
}

void EditorWindow::setActiveApplication(int index)
{
    if (!confirmSwitchLoadedContext()) return;
    const std::vector<ladderapp::ApplicationInstance> apps =
        ladderapp::EffectiveApplications(m_doc.applications);
    if (index < 0 || index >= int(apps.size())) return;
    const QString name = QString::fromStdString(apps[size_t(index)].name);
    // The open POU tabs are the truth for the *current* application: flush them into
    // the document first, otherwise the switch would capture a stale program and the
    // edits would disappear with the tabs.
    syncEditorsToDoc();
    std::string why;
    if (!ladderapp::SetActiveApplication(m_doc, size_t(index), why)) {
        QMessageBox::warning(this, tr("切换应用"),
                             tr("切不过去：%1").arg(QString::fromStdString(why)));
        return;
    }
    // Reload everything (tabs, tree, compile state) exactly like opening a project:
    // the loaded application changed underneath every tab.
    loadFromDoc();
    setDirty(true);
    statusBar()->showMessage(tr("已装载应用「%1」").arg(name), 6000);
}

void EditorWindow::openDeviceManager()
{
    DeviceManager* dm = ensureDeviceManager();
    int index = m_tabs->indexOf(dm);
    if (index < 0) {
        index = m_tabs->addTab(dm, AppIcons::Get(QStringLiteral("device")), tr("Device"));
        m_tabs->setTabToolTip(
            index, tr("设备管理器 · 经 LA1 协议连接 LadderRuntime"
                      "（通信设置 / 系统设置 / 状态 / 信息 / 日志）"));
    }
    m_tabs->setCurrentIndex(index);
}

DeviceManager* EditorWindow::ensureDeviceManager()
{
    if (m_devicePage != nullptr) return m_devicePage;
    {
        m_devicePage = new DeviceManager(this);
        connect(m_devicePage, &DeviceManager::connectionChanged,
                this, &EditorWindow::onDeviceConnectionChanged);
        connect(m_devicePage, &DeviceManager::displayRadixChanged,
                this, &EditorWindow::applyDisplayRadix);
        // 设备变量快照（状态页 1s 轮询的那一份）-> 调试面板变量表：设备调试态下面板
        // 不再空着。两条来源各管各的：本机仿真的值来自内嵌解释器，设备的值来自
        // GetVars，只在各自的调试态往这张表里写，不混排。
        connect(m_devicePage, &DeviceManager::varsSnapshotChanged,
                this, &EditorWindow::onDeviceVarsSnapshot);
        // 清除保持数据的结果：状态栏 + 消息面板各留一条（错误也要能事后回查）
        connect(m_devicePage, &DeviceManager::persistentCleared, this,
                [this](bool ok, const QString& text) {
                    statusBar()->showMessage(text, ok ? 6000 : 10000);
                    m_msgs->AddMessage(ok ? MessagePanel::Info : MessagePanel::Error, text);
                });
        // 「故障诊断」页双击带行号的条目 -> 与消息面板同一条定位通路
        // （locateDiagnostic）。诊断的 source 是 POU 名、line 是源码行；
        // line<=0 的系统级诊断 DeviceManager 不发这个信号。
        connect(m_devicePage, &DeviceManager::jumpToSource, this,
                [this](const QString& source, int line) {
                    locateDiagnostic(source, line, QString());
                });
        // The scan dialog needs the project (to add a found controller as a device), so
        // the page only asks for it.
        connect(m_devicePage, &DeviceManager::scanRequested, this,
                &EditorWindow::scanDevices);
        // Write the active recipe once after a successful download. CODESYS has no such
        // switch - its download only pushes the recipe *files*, and loading values into
        // variables stays a runtime command - so this is an explicit product option,
        // off by default (see RecipeConfig::autoActivateOnDownload). It is a write, not
        // a force: the program may overwrite the values on the next scan.
        connect(m_devicePage, &DeviceManager::downloadFinished, this,
                [this](bool ok, const QString&) {
                    if (!ok) return;
                    const ladderapp::RecipeConfig& cfg = m_doc.recipes;
                    if (!cfg.autoActivateOnDownload) return;
                    const int gi =
                        ladderapp::FindRecipeGroupIndex(cfg, cfg.activeGroup);
                    if (gi < 0) {
                        m_msgs->AddMessage(
                            MessagePanel::Warning,
                            tr("下载后自动写配方：没有选中的配方组，未写入"));
                        return;
                    }
                    const ladderapp::RecipeGroup& g = cfg.groups[std::size_t(gi)];
                    const int ri = ladderapp::FindRecipeIndex(g, cfg.active);
                    if (ri < 0) {
                        m_msgs->AddMessage(
                            MessagePanel::Warning,
                            tr("下载后自动写配方：配方组「%1」里没有选中的配方，未写入")
                                .arg(QString::fromStdString(g.name)));
                        return;
                    }
                    QJsonObject vars;
                    QString why;
                    int clamped = 0;
                    const ladderapp::RecipeDef& recipe =
                        g.recipes[std::size_t(ri)];
                    if (!RecipeDialog::BuildWritePayload(g, recipe, cfg.rangePolicy, {},
                                                         &vars, &why, &clamped)) {
                        m_msgs->AddMessage(
                            MessagePanel::Error,
                            tr("下载后自动写配方「%1」失败：%2")
                                .arg(QString::fromStdString(recipe.name), why));
                        return;
                    }
                    const QString recipeName =
                        QString::fromStdString(recipe.name);
                    const int count = vars.size();
                    m_devicePage->RequestSetVars(
                        vars, [this, recipeName, clamped, count](
                                  bool wrote, const QString& note) {
                            if (!wrote) {
                                m_msgs->AddMessage(
                                    MessagePanel::Error,
                                    tr("下载后自动写配方「%1」失败：%2")
                                        .arg(recipeName, note));
                                return;
                            }
                            m_msgs->AddMessage(
                                MessagePanel::Info,
                                tr("下载后已写入配方「%1」（%2 个参数%3）")
                                    .arg(recipeName)
                                    .arg(count)
                                    .arg(clamped > 0
                                             ? tr("，%1 个值按范围限制")
                                                   .arg(clamped)
                                             : QString()));
                        });
                });
        // Trace 定义属于应用、随工程保存：页面向宿主取当前对象表，并在「应用配置」
        // 时写回 m_doc。闭包读 m_doc 而不是拷贝，换工程/切应用后不需要重新接线。
        // 一个应用可以有多个具名对象（对侧也是 Application 下多个 Trace 节点）。
        m_devicePage->SetTraceSettingsProvider(
            [this] { return m_doc.traces; });
        m_devicePage->SetTraceSettingsSaver(
            [this](const std::vector<ladderapp::TraceSettings>& list) {
                m_doc.traces = list;
                setDirty(true);
                // The tree carries one node per object (and a variable count); keep it in
                // step with what the user just applied (even while offline).
                if (m_explorer != nullptr) m_explorer->Rebuild(m_doc);
            });
        // 绑定任务的下拉：任务表是工程的，页面不再维护第二份。
        m_devicePage->SetTraceTasksProvider([this] {
            std::vector<std::string> names;
            names.reserve(m_doc.tasks.size());
            for (const auto& t : m_doc.tasks) names.push_back(t.name);
            return names;
        });
    }
    return m_devicePage;
}

void EditorWindow::closeDeviceTab()
{
    if (m_devicePage == nullptr) return;
    const int index = m_tabs->indexOf(m_devicePage);
    if (index >= 0) m_tabs->removeTab(index);
    m_devicePage->deleteLater();
    m_devicePage = nullptr;
    onDeviceConnectionChanged(false, QString());  // 析构不发信号，手动复位指示
}

void EditorWindow::onDeviceConnectionChanged(bool up, const QString& text)
{
    updateOnlineMenuState();   // 下载/在线修改 的目标就是这条 LA1 连接
    // Final step of the virtual PLC: the --project process is loaded, but the breakpoint map only hardens at download
    // time - after the handshake, one full download aligns m_devDbgImage with the device IR.
    // the connect-retry timer stops here too (IsConnected already holds; the next tick would stop it anyway).
    if (up && m_vplcAutoDl) {
        m_vplcAutoDl = false;
        if (m_vplcRetry != nullptr) m_vplcRetry->stop();
        onlineDownload(false);
    }
    // 调试目标下拉跟着连接走：设备项未连接时仍然列出（"为什么不能选它"比"没有这一项"
    // 更好回答），tooltip 直接说去哪儿连。
    if (m_dbgTarget != nullptr) {
        m_dbgTarget->setItemText(1, up ? tr("设备 %1").arg(text) : tr("设备（未连接）"));
        m_dbgTarget->setItemData(
            1,
            up ? tr("经 LA1 在已连接的 runtime 里断点/单步")
               : tr("未连接设备：先在设备管理器「通信设置」页连接 runtime"),
            Qt::ToolTipRole);
        if (!up && m_dbgMode == DbgMode::Remote) {
            stopRemoteDebug();
            statusBar()->showMessage(tr("设备连接已断开：调试会话结束"), 8000);
        }
    }
    // 换个设备（或断线）后原生后端的结论不再成立：等下一次状态轮询重新判定
    m_devDbgNative = false;
    updateDebugUi();
    emit deviceConnectionChanged(up);
    if (m_devLabel == nullptr) return;
    if (up) {
        m_devLabel->setText(tr("● 设备已连接 %1").arg(text));
        m_devLabel->setStyleSheet(QStringLiteral("color:#4ec94e;"));
    } else {
        m_devLabel->setText(tr("○ 设备未连接"));
        m_devLabel->setStyleSheet(QStringLiteral("color:#8a8a8a;"));
    }
}

// 截图/自动化：启动调试并单行步进（验证步进路径 + 调试停靠页展示）
int EditorWindow::startDebugAndStep(int steps)
{
    startDebug();
    if (!m_dbg->Active()) return 0;
    // automation needs stepping semantics: the free run armed by startDebug stops, one full tick first, then a single line
    // (same convention as the old "start = run the first cycle"; the stepping assertions do not change).
    stopDebugFreeRun();
    m_dbg->StepCycle();
    int line = 0;
    for (int i = 0; i < steps; ++i) {
        m_dbg->StepLine();
        if (m_dbg->Paused()) {
            line = m_dbg->PauseDocLine();
            break;
        }
    }
    return line;
}

void EditorWindow::rebuildTabsFromDoc()
{
    closeTypesTab();
    closeConfigTab();
    closeResourceTab();
    // EtherCAT 页签内容随工程整体更换：先清"未应用"标记再关，避免旧数据写进新工程
    m_ecDirty = false;
    closeEtherCatTab();
    // 运动组态同理：旧工程的轴组/凸轮表不能跟着页签留到新工程上
    m_motionDirty = false;
    closeMotionTab();
    // 网络组态同理：从站链路属于工程，换工程时草稿必须一起清掉
    m_netTopoDirty = false;
    closeNetTopologyTab();
    // 本地高速IO 同理：旧工程的通道占用/滤波/停止输出不跟着页签留到新工程上
    closeHsioTab();
    // 报警 / 配方 / 可视化同属工程内容：页签里的草稿不能跨工程存活
    closeAlarmsTab();
    closeRecipesTab();
    closeVisualizationTab();
    if (m_devicePage != nullptr)
        m_devicePage->ResetProjectTrace();
    if (m_globalsW != nullptr)
        m_globalsW->Reload(m_doc.globals);
    if (m_tasksW != nullptr) {
        m_tasksW->SetPrograms(m_doc.pous);
        m_tasksW->Reload(m_doc.tasks);
    }
    // 保持变量/符号清单都是从文档现算的只读视图：直接按新文档重画
    if (m_retainW != nullptr)
        m_retainW->Reload(m_doc);
    if (m_symbolsW != nullptr)
        m_symbolsW->Reload(m_doc);
    for (const auto& [name, tab] : m_pouTabs) {
        (void)name;
        if (tab.lang == ladderapp::PouLanguage::Ld) {
            if (auto* mc = qobject_cast<MainControl*>(tab.editor))
                mc->Release();
        }
        const int index = m_tabs->indexOf(tab.page);
        if (index >= 0)
            m_tabs->removeTab(index);
        tab.page->deleteLater();
    }
    m_pouTabs.clear();
    m_ldSnapshots.clear();
    m_explorer->Rebuild(m_doc);
    m_msgs->Clear();
}

//-----------------------------------------------------------------------------
// 新建 / 打开 / 保存
//-----------------------------------------------------------------------------
void EditorWindow::newProject()
{
    if (!confirmDiscard())
        return;
    m_doc = ladderapp::ProjectDoc{};
    m_filePath.clear();
    m_projectPassword.clear();
    // 默认 Main 梯形图程序（InoPro 风格：新工程自带 Main）
    ladderapp::PouDoc mainPou;
    mainPou.name = "Main";
    mainPou.kind = ladderapp::PouKind::Program;
    mainPou.language = ladderapp::PouLanguage::Ld;
    m_doc.pous.push_back(std::move(mainPou));
    registerEtherCatIo();
    rebuildTabsFromDoc();
    openPouTab(QStringLiteral("Main"));
    setDirty(false);
    updateTitleBar();   // setDirty 状态没变时不会刷新标题（"未打开工程" → 未命名工程）
}

void EditorWindow::openProject()
{
    if (!confirmDiscard())
        return;
    const QString path = QFileDialog::getOpenFileName(
        this, tr("打开工程"), QString(), tr("Ladder 工程文件 (*.ldproj)"));
    if (path.isEmpty())
        return;
    loadProjectFile(path);
}

bool EditorWindow::loadProjectFile(const QString& path)
{
    ladderapp::ProjectDoc doc;
    std::string err;
    QString unlockedPassword;
    QFile rawFile(path);
    bool handledEncrypted = false;
    if (rawFile.open(QIODevice::ReadOnly)) {
        const std::string raw = rawFile.readAll().toStdString();
        rawFile.close();
        if (ladderapp::IsEncryptedProjectText(raw)) {
            handledEncrypted = true;
            std::string plain;
            bool decrypted = false;
            for (int attempt = 0; attempt < 3; ++attempt) {
                bool ok = false;
                const QString pass = QInputDialog::getText(
                    this, tr("解锁受保护工程"),
                    attempt == 0
                        ? tr("工程已启用口令保护，请输入工程口令：")
                        : tr("口令错误，请重试（第 %1/3 次）：").arg(attempt + 1),
                    QLineEdit::Password, QString(), &ok);
                if (!ok) return false;
                if (ladderapp::DecryptProjectText(raw, pass.toStdString(), plain, err)) {
                    unlockedPassword = pass;
                    decrypted = true;
                    break;
                }
            }
            if (!decrypted) {
                QMessageBox::critical(this, tr("解锁失败"),
                                      tr("无法解锁受保护工程：\n%1\n%2")
                                          .arg(path, QString::fromStdString(err)));
                return false;
            }
            if (!ladderapp::ProjectDoc::LoadFromString(plain, doc, err)) {
                QMessageBox::critical(this, tr("打开失败"),
                                      tr("解密成功但工程内容解析失败：\n%1\n%2")
                                          .arg(path, QString::fromStdString(err)));
                return false;
            }
        }
    }
    if (!handledEncrypted &&
        !ladderapp::ProjectDoc::LoadFromFile(path.toUtf8().constData(), doc, err)) {
        QMessageBox::critical(this, tr("打开失败"),
                              tr("无法加载工程文件：\n%1\n%2")
                                  .arg(path, QString::fromStdString(err)));
        return false;
    }
    m_projectPassword = unlockedPassword;
    // 装载期降级（例如 ioBits.bits 超出过程映像上限被夹住）必须点名：
    // 工程照样打得开，但图纸与实际绑定已经不一致，悄悄改最坏。
    std::vector<std::string> loadWarnings = doc.loadWarnings;
    m_doc = std::move(doc);
    m_filePath = path;
    addRecentProject(path);
    loadFromDoc();
#ifdef LADDER_ENABLE_AI
    if (m_aiHost != nullptr) {
        m_aiHost->setProjectDir(QFileInfo(path).absolutePath());
    }
#endif
    if (m_msgs != nullptr) {
        for (const auto& w : loadWarnings)
            m_msgs->AddMessage(MessagePanel::Warning,
                               tr("工程装载降级：%1").arg(QString::fromStdString(w)));
    }
    return true;
}

void EditorWindow::openPou(const QString& name)
{
    openPouTab(name);
}

void EditorWindow::openMemberTabByName(const QString& owner, const QString& member)
{
    openMemberTab(owner, member);
}

std::vector<std::pair<QString, QString>> EditorWindow::pouRoster() const
{
    std::vector<std::pair<QString, QString>> out;
    out.reserve(m_doc.pous.size());
    for (const auto& p : m_doc.pous)
        out.emplace_back(QString::fromStdString(p.name),
                         QString::fromLatin1(ladderapp::PouLangName(p.language)));
    return out;
}

void EditorWindow::loadFromDoc()
{
    // 工程重建前必须结束活动调试会话：否则 m_dbg 仍持旧工程的段/行映射，
    // F5/F10/F11 执行的是旧工程、暂停高亮按旧行号错位；且重建后新页签不受
    // 只读约束、Active() 早退也无法重启会话。stopDebug 会恢复现存页签的
    // 可编辑状态，必须在 rebuildTabsFromDoc 关页之前调。
    stopDebug();
    rebuildTabsFromDoc();
    registerEtherCatIo();
    // 微分监视器登记随工程切换（LoadEntries 不标脏：装载不算编辑）
    if (m_edgeMon != nullptr) m_edgeMon->LoadEntries(m_doc.edgeMonitor);
    // 打开首个 LD POU 页（保持"打开工程即见梯形图"的体验）
    for (const auto& p : m_doc.pous) {
        if (p.language == ladderapp::PouLanguage::Ld) {
            openPouTab(QString::fromStdString(p.name));
            break;
        }
    }
    setDirty(false);
    updateTitleBar();  // setDirty 同值早退，这里强制刷新标题/路径标签
    syncMonitor();
    applyHostViewConfig();
    emit projectLoaded();
}

//-----------------------------------------------------------------------------
// 工具栏（CODESYS 风格）：一条标准工具条 + 一条随当前编辑器切换的专用工具条。
// 文件/编辑/调试这些命令一律复用菜单里同一批 QAction（撤销/重做/剪贴/调试的
// 启用态由 updateEditMenuState / updateDebugUi 统一刷新，工具栏自动跟着变），
// 只有菜单里没留 action 引用的（新建/打开/保存/语法检查/缩放）才另建。
//-----------------------------------------------------------------------------
void EditorWindow::buildToolBars()
{
    // ---- 标准工具条 ----
    auto* main = new QToolBar(tr("标准"), this);
    main->setObjectName(QStringLiteral("mainToolbar"));
    main->setMovable(false);
    main->setFloatable(false);
    main->setIconSize(QSize(20, 20));
    main->setToolButtonStyle(Qt::ToolButtonIconOnly);
    addToolBar(Qt::TopToolBarArea, main);
    m_tbMain = main;

    auto addBtn = [this](QToolBar* tb, const char* icon, const QString& text,
                         const QString& tip, const std::function<void()>& fn) {
        QAction* a = tb->addAction(AppIcons::Get(QLatin1String(icon)), text);
        a->setProperty("iconKey", QLatin1String(icon));   // 切主题后据此重取图标
        a->setToolTip(tip.isEmpty() ? text : tip);
        a->setStatusTip(a->toolTip());
        connect(a, &QAction::triggered, this, [fn] { fn(); });
        return a;
    };

    addBtn(main, "tb_new", tr("新建工程"), tr("新建工程 (Ctrl+N)"), [this] { newProject(); });
    addBtn(main, "tb_open", tr("打开工程"), tr("打开工程 (Ctrl+O)"), [this] { openProject(); });
    addBtn(main, "tb_save", tr("保存工程"), tr("保存工程 (Ctrl+S)"), [this] { saveProject(); });
    main->addSeparator();

    if (m_actUndo != nullptr) {
        m_actUndo->setIcon(AppIcons::Get(QStringLiteral("tb_undo")));
        main->addAction(m_actUndo);
    }
    if (m_actRedo != nullptr) {
        m_actRedo->setIcon(AppIcons::Get(QStringLiteral("tb_redo")));
        main->addAction(m_actRedo);
    }
    main->addSeparator();
    if (m_actCut != nullptr) {
        m_actCut->setIcon(AppIcons::Get(QStringLiteral("tb_cut")));
        main->addAction(m_actCut);
    }
    if (m_actCopy != nullptr) {
        m_actCopy->setIcon(AppIcons::Get(QStringLiteral("tb_copy")));
        main->addAction(m_actCopy);
    }
    if (m_actPaste != nullptr) {
        m_actPaste->setIcon(AppIcons::Get(QStringLiteral("tb_paste")));
        main->addAction(m_actPaste);
    }
    if (m_actDelete != nullptr) {
        m_actDelete->setIcon(AppIcons::Get(QStringLiteral("tb_delete")));
        main->addAction(m_actDelete);
    }
    main->addSeparator();
    addBtn(main, "tb_check", tr("语法检查"), tr("语法检查（全部 POU）(F8)"),
           [this] { checkSyntax(); });
    main->addSeparator();

    // 调试：复用调试菜单的 action（启用态由 updateDebugUi 统一置灰）
    if (m_actStart != nullptr) {
        m_actStart->setIcon(AppIcons::Get(QStringLiteral("tb_run")));
        main->addAction(m_actStart);
    }
    if (m_actContinue != nullptr) {
        m_actContinue->setIcon(AppIcons::Get(QStringLiteral("tb_continue")));
        main->addAction(m_actContinue);
    }
    if (m_actStep != nullptr) {
        m_actStep->setIcon(AppIcons::Get(QStringLiteral("tb_step")));
        main->addAction(m_actStep);
    }
    if (m_actStepLine != nullptr) {
        m_actStepLine->setIcon(AppIcons::Get(QStringLiteral("tb_step")));
        main->addAction(m_actStepLine);
    }
    if (m_actStop != nullptr) {
        m_actStop->setIcon(AppIcons::Get(QStringLiteral("tb_stop")));
        main->addAction(m_actStop);
    }
    if (m_monitor != nullptr) {
        // 原"在线监控"面板的按钮没有了（运行控制已进状态栏）；这里放一个
        // 直接连/断的按钮 —— 免得"开始监控"要先伸手去状态栏找网卡下拉框。
        // F9 落在这条开关上（不是"在线→登录到运行时"）：F9 一直是"连/断"的肌肉
        // 记忆，而登录项在已在线时是置灰的 —— 置灰项占着活键就成了死键。
        QAction* toggle = addBtn(main, "tb_monitor", tr("连接运行"),
                   tr("连接/断开运行时（画布外按 F9；画布上按 F9 是切换断点。"
                      "也可用状态栏的连接按钮）"),
                   [this] {
                       if (m_monitor == nullptr) return;
                       if (m_monitor->Connected()) m_monitor->Disconnect();
                       else showMonitor();
                   });
        toggle->setShortcut(QKeySequence(Qt::Key_F9));
    }
    main->addSeparator();
    addBtn(main, "tb_zoom_in", tr("放大"), tr("放大当前视图 (Ctrl+=)"),
           [this] { ZoomCurrentView(1.25); });
    addBtn(main, "tb_zoom_out", tr("缩小"), tr("缩小当前视图 (Ctrl+-)"),
           [this] { ZoomCurrentView(1.0 / 1.25); });
    addBtn(main, "tb_zoom_reset", tr("实际大小"), tr("缩放回到 100% (Ctrl+0)"),
           [this] { ZoomCurrentView(0.0); });

    // ---- 编辑器工具条（随页签重建）----
    // 与标准工具条分两排（CODESYS 也是两排），窄窗口时才不会把它挤进溢出菜单
    addToolBarBreak(Qt::TopToolBarArea);
    m_tbEdit = new QToolBar(tr("编辑器"), this);
    m_tbEdit->setObjectName(QStringLiteral("editorToolbar"));
    m_tbEdit->setMovable(false);
    m_tbEdit->setFloatable(false);
    m_tbEdit->setIconSize(QSize(20, 20));
    m_tbEdit->setToolButtonStyle(Qt::ToolButtonIconOnly);
    addToolBar(Qt::TopToolBarArea, m_tbEdit);
    rebuildEditorToolBar();
}

// 切换主题后重取图标：图标库里的前景线色随主题变（浅色底深板岩 /
// 深色底亮线）。工具条按 iconKey 属性重取；菜单栏（含子菜单与挂在里面
// 的停靠开关/进制项）整棵递归一遍，凡带 iconKey 的 action 一并重取。
void EditorWindow::refreshToolBarIcons()
{
    for (QToolBar* tb : findChildren<QToolBar*>()) {
        for (QAction* a : tb->actions()) {
            const QVariant k = a->property("iconKey");
            if (k.isValid())
                a->setIcon(AppIcons::Get(k.toString()));
        }
    }
    if (m_menuBar != nullptr) {
        // 子菜单标题本身也可能带图标（显示模式/主题），QMenu::icon 一并刷
        const std::function<void(QMenu*)> walk = [&](QMenu* m) {
            const QVariant mk = m->property("iconKey");
            if (mk.isValid())
                m->setIcon(AppIcons::Get(mk.toString()));
            for (QAction* a : m->actions()) {
                const QVariant k = a->property("iconKey");
                if (k.isValid())
                    a->setIcon(AppIcons::Get(k.toString()));
                if (a->menu() != nullptr)
                    walk(a->menu());
            }
        };
        for (QAction* a : m_menuBar->actions())
            if (a->menu() != nullptr)
                walk(a->menu());
    }
    QAction* reuse[] = {
        m_actUndo, m_actRedo, m_actCut, m_actCopy, m_actPaste, m_actDelete,
        m_actStart, m_actContinue, m_actStep, m_actStepLine, m_actStop,
    };
    const char* keys[] = {
        "tb_undo", "tb_redo", "tb_cut", "tb_copy", "tb_paste", "tb_delete",
        "tb_run", "tb_continue", "tb_step", "tb_step", "tb_stop",
    };
    for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
        if (reuse[i] != nullptr)
            reuse[i]->setIcon(AppIcons::Get(QLatin1String(keys[i])));
    }
}

// 当前页签对应哪种 POU 语言（LD/FBD/SFC 才有专用工具条）
QString EditorWindow::currentPouLanguage() const
{
    QWidget* cur = (m_tabs != nullptr) ? m_tabs->currentWidget() : nullptr;
    if (cur == nullptr) return QString();
    for (const auto& [name, tab] : m_pouTabs) {
        (void)name;
        if (tab.page != cur) continue;
        return QString::fromLatin1(ladderapp::PouLangName(tab.lang));   // "ld"/"st"/…
    }
    // 页签登记表可能还没就绪（建页过程中信号先到）：按页面里的编辑器兜底判定
    if (cur->findChild<MainControl*>() != nullptr) return QStringLiteral("ld");
    if (cur->findChild<FbdEditor*>() != nullptr) return QStringLiteral("fbd");
    if (cur->findChild<SfcEditor*>() != nullptr) return QStringLiteral("sfc");
    if (cur->findChild<CfcEditor*>() != nullptr) return QStringLiteral("cfc");
    if (cur->findChild<StPouEditor*>() != nullptr || qobject_cast<StEditor*>(cur) != nullptr)
        return QStringLiteral("st");
    if (cur->findChild<IlEditor*>() != nullptr || qobject_cast<IlEditor*>(cur) != nullptr)
        return QStringLiteral("il");
    return QString();
}

// 当前页签的 POU 名（就地声明这类"作用于当前页"的功能用它定位声明表）。
// 兜底逻辑比 currentPouLanguage 少一层：名字只能来自登记表，登记表没就绪就
// 老实返回空，调用方按"没有 POU 上下文"处理。
QString EditorWindow::currentPouName() const
{
    QWidget* cur = (m_tabs != nullptr) ? m_tabs->currentWidget() : nullptr;
    if (cur == nullptr) return QString();
    for (const auto& [name, tab] : m_pouTabs)
        if (tab.page == cur) return name;
    return QString();
}

void EditorWindow::insertLdElement(int mnuCode)
{
    MainControl* mc = activeLdControl();
    if (mc == nullptr) {
        statusBar()->showMessage(tr("梯形图指令须在 LD 页签中使用"), 4000);
        return;
    }
    mc->ProcessMenu(mnuCode);
}

//-----------------------------------------------------------------------------
// LD/FBD 菜单挂载：LD 页在前台时，把该页 LD 控件自带的 "LD/FBD" 菜单插进主窗口
// 菜单栏（"工程"之后、"在线"之前 —— 与 CODESYS 的 …工程 → LD/FBD → 编译… 同序），
// 切走/关页摘掉。
//
// 为什么要挂：内嵌模式（MainControl::SetEmbeddedMode）会把控件自带的整条菜单栏藏起来，
// 这条菜单连同它二十多条命令与快捷键就没有入口了（编辑器工具栏只覆盖其中一部分）。
//
// 冲突处理：QAction 快捷键是 WindowShortcut 语义，同一窗口里两条动作同键即判歧义、
// **两边都不触发**（实测：挂在隐藏菜单上不生效，挂进可见菜单栏即生效）。所以挂之前
// 先把与主窗口已有快捷键撞车的条目摘掉快捷键（条目照旧可点，tooltip 说明原因），
// 主窗口自己的键（Ctrl+Shift+S 另存为、Ctrl+Q 退出…）保持可用。
//-----------------------------------------------------------------------------
namespace {
// syncLdFbdMenu 摘键前存原值的动态属性名 —— 可逆的关键（见该函数注释）
constexpr const char kLdOrigKey[] = "_ldFbdOrigShortcut";
constexpr const char kLdOrigTip[] = "_ldFbdOrigToolTip";
} // namespace

void EditorWindow::syncLdFbdMenu()
{
    if (m_ldFbdMenuAct != nullptr) {          // 先摘掉上一次挂的
        m_menuBar->removeAction(m_ldFbdMenuAct);
        m_ldFbdMenuAct = nullptr;
    }
    MainControl* mc = activeLdControl();
    QMenu* ld = (mc != nullptr) ? mc->GetLdFbdMenu() : nullptr;
    if (ld == nullptr) return;

    // 这条菜单自己的动作（含子菜单）：冲突扫描要跳过它们，后面摘键也只摘它们
    QSet<const QAction*> own;
    const std::function<void(QMenu*)> collectOwn = [&](QMenu* m) {
        for (QAction* a : m->actions()) {
            own.insert(a);
            if (a->menu() != nullptr) collectOwn(a->menu());
        }
    };
    collectOwn(ld);
    // 先把上一次摘掉的键还回去，再按**当前这一页**重算冲突。原来只摘不还：
    // 主窗口的"替换"(Ctrl+H) 只在文本页启用，可是去过一次 ST 页之后，回到 LD 页
    // 梯形图的"停止仿真"也永久失去 Ctrl+H 了 —— 摘除必须是每帧重算的可逆动作。
    const std::function<void(QMenu*)> restoreKeys = [&](QMenu* m) {
        for (QAction* a : m->actions()) {
            const QVariant orig = a->property(kLdOrigKey);
            if (orig.isValid()) {
                a->setShortcut(QKeySequence(orig.toString()));
                a->setToolTip(a->property(kLdOrigTip).toString());
                // 置回无效值：下面的判据是 property().isValid()，等价于删属性
                //（QObject::removeProperty 在 QAction* 上不可见）
                a->setProperty(kLdOrigKey, QVariant());
                a->setProperty(kLdOrigTip, QVariant());
            }
            if (a->menu() != nullptr) restoreKeys(a->menu());
        }
    };
    restoreKeys(ld);
    // 主窗口现有的快捷键（停用的动作本来就不会触发，不计入）
    QSet<QString> taken;
    for (QAction* a : findChildren<QAction*>()) {
        if (own.contains(a) || !a->isEnabled()) continue;
        for (const QKeySequence& k : a->shortcuts())
            if (!k.isEmpty()) taken.insert(k.toString(QKeySequence::PortableText));
    }
    for (const QAction* ca : own) {
        QAction* a = const_cast<QAction*>(ca);
        const QKeySequence k = a->shortcut();
        if (!a->isEnabled() || k.isEmpty()) continue;
        if (!taken.contains(k.toString(QKeySequence::PortableText))) continue;
        a->setProperty(kLdOrigKey, k.toString(QKeySequence::PortableText));
        a->setProperty(kLdOrigTip, a->toolTip());
        a->setToolTip(tr("快捷键 %1 已归主窗口（切到梯形图页时本条自己会拿回去）")
                          .arg(k.toString(QKeySequence::NativeText)));
        a->setShortcut(QKeySequence());
    }
    // 菜单 tooltip 打开：置灰项"为什么灰"与上面被摘键项"快捷键去哪了"都写在
    // tooltip 里，不打开就等于没写。
    ld->setToolTipsVisible(true);
    // 挂位：CODESYS 的档位顺序是 …工程 → LD/FBD → 编译…，所以插在"编译"档之前。
    // 原来插在 bar[1]（"文件"之后），是因为那时主窗口没有独立的编辑档、与梯形图
    // 库独立版的 File → LD/FBD → Edit 同序；现在照 CODESYS 走。
    QAction* anchor = m_compileMenu != nullptr ? m_compileMenu->menuAction() : nullptr;
    const QList<QAction*> bar = m_menuBar->actions();
    m_ldFbdMenuAct = anchor != nullptr
                         ? m_menuBar->insertMenu(anchor, ld)
                         : (bar.size() > 1 ? m_menuBar->insertMenu(bar[1], ld)
                                           : m_menuBar->addMenu(ld));
    // 页关掉时菜单随之销毁：把菜单栏上的引用一并摘掉，别留悬空动作
    QAction* const act = m_ldFbdMenuAct;
    connect(mc, &QObject::destroyed, this, [this, act] {
        if (m_ldFbdMenuAct == act) {
            m_menuBar->removeAction(act);
            m_ldFbdMenuAct = nullptr;
        }
    });
}

void EditorWindow::rebuildEditorToolBar()
{
    if (m_tbEdit == nullptr) return;
    const QString kind = currentPouLanguage();
    if (kind == m_tbEditKind) return;    // 类型没变：不重建，避免闪
    m_tbEditKind = kind;
    m_tbEdit->clear();

    const bool graph = (kind == QStringLiteral("ld") || kind == QStringLiteral("fbd")
                        || kind == QStringLiteral("sfc") || kind == QStringLiteral("cfc"));
    m_tbEdit->setVisible(graph);
    if (!graph) return;

    auto addBtn = [this](const char* icon, const QString& text, const QString& tip,
                         const std::function<void()>& fn) {
        QAction* a = m_tbEdit->addAction(AppIcons::Get(QLatin1String(icon)), text);
        a->setProperty("iconKey", QLatin1String(icon));   // 切主题后据此重取图标
        a->setToolTip(tip.isEmpty() ? text : tip);
        a->setStatusTip(a->toolTip());
        connect(a, &QAction::triggered, this, [fn] { fn(); });
        return a;
    };

    if (kind == QStringLiteral("ld")) {
        // 梯形图：网络 / 触点 / 线圈 / 运算块 / 折叠（CODESYS LD 工具条的第一排）
        addBtn("rung", tr("插入网络"), tr("在当前网络下方插入新网络"),
               [this] { insertLdElement(0x15); });
        addBtn("comment", tr("注释框"), tr("在当前网络插入一个梯级注释框（元件）"),
               [this] { insertLdElement(0x20); });
        m_tbEdit->addSeparator();
        addBtn("contact_no", tr("常开触点"), tr("插入常开触点"),
               [this] { insertLdElement(0x21); });
        addBtn("contact_nc", tr("常闭触点"), tr("插入常闭触点"),
               [this] { insertLdElement(0x47); });
        addBtn("contact_edge_up", tr("上升沿触点"), tr("插入上升沿触点"),
               [this] { insertLdElement(0x92); });
        addBtn("contact_edge_dn", tr("下降沿触点"), tr("插入下降沿触点"),
               [this] { insertLdElement(0x93); });
        m_tbEdit->addSeparator();
        addBtn("coil", tr("线圈"), tr("插入输出线圈"),
               [this] { insertLdElement(0x22); });
        addBtn("coil_neg", tr("取反线圈"), tr("插入取反输出线圈"),
               [this] { insertLdElement(0x48); });
        addBtn("coil_s", tr("置位线圈"), tr("插入置位线圈（S）"),
               [this] { insertLdElement(0x49); });
        addBtn("coil_r", tr("复位线圈"), tr("插入复位线圈（R）"),
               [this] { insertLdElement(0x4a); });
        m_tbEdit->addSeparator();
        // 0x106 是 MNU_ADD_TO_PARENT（"加入父级"勾选项的开关），不是分支命令 ——
        // 发过去会静默清掉该模式、还白占一格撤销栈、把工程标脏，却一根分支都不插。
        // 真正的分支是 MNU_INSERT_BRANCH = 0x120（与工具箱"分支"条目一致）。
        addBtn("branch", tr("并联分支"), tr("先选中触点，再插入并联分支"),
               [this] { insertLdElement(0x120); });
        addBtn("block", tr("运算块"), tr("插入 POU/FB 调用块（可编辑引脚）"),
               [this] { insertLdElement(0x52); });
        QAction* emptyBoxAct =
            addBtn("block", tr("空运算块"),
                   tr("插入不带 EN/ENO 的运算块（空框；走输入助手选指令/POU/FB）"),
                   [this] { insertLdElement(0x128); });
        emptyBoxAct->setObjectName(QStringLiteral("ewTbEmptyBox"));   // stable probe/test anchor
        addBtn("search", tr("输入助手"), tr("打开输入助手选择指令 / 变量"),
               [this] {
                   if (MainControl* mc = activeLdControl()) mc->InsertViaAssistant();
               });
        m_tbEdit->addSeparator();
        addBtn("tb_fold_all", tr("折叠全部网络"), tr("把所有网络折叠成一行表头"),
               [this] { insertLdElement(0x111); });
        addBtn("tb_unfold_all", tr("展开全部网络"), tr("展开所有网络"),
               [this] { insertLdElement(0x112); });
        addBtn("comment", tr("网络注释行"), tr("显示/隐藏当前网络的注释行"),
               [this] { insertLdElement(0x113); });
        return;
    }

    if (kind == QStringLiteral("fbd")) {
        // FBD：插入变量/常量/输出/功能块 + 删除
        addBtn("fbd", tr("插入变量"), tr("在视图中央插入变量节点"),
               [this] { insertFromToolbox(QStringLiteral("fbd:var")); });
        addBtn("fbd_const", tr("插入常量"), tr("在视图中央插入常量节点"),
               [this] { insertFromToolbox(QStringLiteral("fbd:const")); });
        addBtn("io_out", tr("插入输出"), tr("在视图中央插入输出节点"),
               [this] { insertFromToolbox(QStringLiteral("fbd:out")); });
        // POU 块（工程/库里的 FB 与 FUNCTION）：编译器一直支持，画布此前没有入口
        addBtn("block", tr("插入功能块/函数"),
               tr("打开输入助手挑一个 FB/FUNCTION 作为 POU 块插入\n"
                  "引脚数与引脚名按该 POU 的接口推导"),
               [this] {
                   if (auto* fe = qobject_cast<FbdEditor*>(activePageEditor()))
                       fe->InsertPouBlockInteractive();
               });
        addBtn("tb_select_all", tr("全选"), tr("选中全部节点（Ctrl+A）"),
               [this] {
                   if (auto* fe = qobject_cast<FbdEditor*>(activePageEditor()))
                       fe->SelectAll();
               });
        m_tbEdit->addSeparator();
        // 布局：网格吸附开关 + 自动整理。SFC 那页有"吸附转换"，FBD 此前既没有
        // 吸附也没有整理，连线全靠手拉。
        addBtn("shift", tr("对齐到网格"),
               tr("把选中节点与连线摆正到网格（吸附开/关）"),
               [this] {
                   if (auto* fe = qobject_cast<FbdEditor*>(activePageEditor()))
                       fe->ToggleSnap();
               });
        addBtn("network", tr("自动整理"),
               tr("按数据流重排节点：上游在左、同一列对齐、连线尽量短"),
               [this] {
                   if (auto* fe = qobject_cast<FbdEditor*>(activePageEditor()))
                       fe->AutoLayout();
               });
        addBtn("tb_delete", tr("删除选中"), tr("删除选中的节点或连线（Del）—— 点连线选中即可断开"),
               [this] {
                   if (auto* fe = qobject_cast<FbdEditor*>(activePageEditor()))
                       fe->DeleteSelected();
               });
        return;
    }

    if (kind == QStringLiteral("cfc")) {
        // CFC：插入输入/输出/功能块 + 按数据流/拓扑整理 + 页幅面 + 删除
        addBtn("fbd", tr("插入输入"), tr("在视图中央插入 CFC 输入元件"),
               [this] { insertFromToolbox(QStringLiteral("cfc:input")); });
        addBtn("io_out", tr("插入输出"), tr("在视图中央插入 CFC 输出元件"),
               [this] { insertFromToolbox(QStringLiteral("cfc:output")); });
        addBtn("block", tr("插入功能块/函数"),
               tr("打开输入助手挑一个 FB/FUNCTION 作为 CFC 运算块插入\n"
                  "引脚数与引脚名按该 POU 的接口推导"),
               [this] {
                   if (auto* ce = activeCfcEditor()) ce->InsertPouBlockInteractive();
               });
        m_tbEdit->addSeparator();
        addBtn("network", tr("按数据流整理"),
               tr("按数据流网络连续化重排 CFC 元件执行次序（OrderByDataFlow）"),
               [this] {
                   if (auto* ce = activeCfcEditor()) ce->OrderByDataFlow();
               });
        addBtn("shift", tr("编辑页幅面"),
               tr("修改当前 CFC 工作表 / 页的名称、说明与宽高幅面"),
               [this] {
                   if (auto* ce = activeCfcEditor()) ce->EditPageSizeInteractive(-1);
               });
        addBtn("tb_delete", tr("删除选中"), tr("删除选中的 CFC 元件或连线（Del）"),
               [this] {
                   if (auto* ce = activeCfcEditor()) ce->DeleteSelected();
               });
        return;
    }

    // SFC：加步 / 连接 / 动作 / 删除 / 吸附
    addBtn("pou_sfc", tr("添加步"), tr("在选中步下方（或视图中央）添加一个步"),
           [this] {
               if (auto* se = qobject_cast<SfcEditor*>(activePageEditor())) se->AddStep();
           });
    addBtn("network", tr("连接到…"), tr("把选中步连接到目标步（自动带转换）"),
           [this] {
               if (auto* se = qobject_cast<SfcEditor*>(activePageEditor())) se->ConnectSelected();
           });
    addBtn("st", tr("动作定义"), tr("编辑选中步的动作（ST）"),
           [this] {
               if (auto* se = qobject_cast<SfcEditor*>(activePageEditor())) se->EditStepActions();
           });
    m_tbEdit->addSeparator();
    addBtn("shift", tr("吸附转换"), tr("把转换重新吸附到步的中心线"),
           [this] {
               if (auto* se = qobject_cast<SfcEditor*>(activePageEditor())) se->AutoLayout();
           });
    addBtn("tb_delete", tr("删除选中"), tr("删除选中的步/转换（Del）"),
           [this] {
               if (auto* se = qobject_cast<SfcEditor*>(activePageEditor())) se->DeleteSelected();
           });
}

//-----------------------------------------------------------------------------
// 视图缩放：找到当前页签里的画布（梯形图 DrawWidget / SFC 的 QGraphicsView），
// 按 factor 相对缩放；factor <= 0 表示回到 100%。
//-----------------------------------------------------------------------------
DrawWidget* EditorWindow::ladderCanvasOf(QWidget* page) const
{
    if (page == nullptr)
        return nullptr;
    const auto areas = page->findChildren<QScrollArea*>();
    for (QScrollArea* sa : areas) {
        if (sa->widget() != nullptr &&
            QByteArray(sa->widget()->metaObject()->className()).contains("DrawWidget"))
            return qobject_cast<DrawWidget*>(sa->widget());
    }
    return nullptr;
}

void EditorWindow::ZoomCurrentView(double factor)
{
    QWidget* page = (m_tabs != nullptr) ? m_tabs->currentWidget() : nullptr;
    if (auto* sub = qobject_cast<QTabWidget*>(page))
        page = sub->currentWidget();
    if (page == nullptr)
        return;
    if (auto* sfc = page->findChild<SfcEditor*>()) {         // SFC 页
        if (factor <= 0.0)
            sfc->SetZoom(1.0);
        else
            sfc->ZoomBy(factor);
        updateStatusIndicators();
        return;
    }
    if (auto* fbd = page->findChild<FbdEditor*>()) {         // FBD 页
        if (factor <= 0.0)
            fbd->SetZoom(1.0);
        else
            fbd->ZoomBy(factor);
        updateStatusIndicators();
        return;
    }
    if (DrawWidget* dw = ladderCanvasOf(page)) {             // 梯形图页（含 FBD）
        if (factor <= 0.0)
            dw->SetZoom(1.0);
        else
            dw->SetZoom(dw->Zoom() * factor);
        updateStatusIndicators();
    }
}

void EditorWindow::SetCurrentViewZoom(double zoom)
{
    QWidget* page = (m_tabs != nullptr) ? m_tabs->currentWidget() : nullptr;
    if (auto* sub = qobject_cast<QTabWidget*>(page))
        page = sub->currentWidget();
    if (page == nullptr)
        return;
    const double z = qBound(0.25, zoom, 4.0);
    if (auto* sfc = page->findChild<SfcEditor*>()) {
        sfc->SetZoom(z);
    } else if (auto* fbd = page->findChild<FbdEditor*>()) {
        fbd->SetZoom(z);
    } else if (DrawWidget* dw = ladderCanvasOf(page)) {
        dw->SetZoom(z);
    }
    updateStatusIndicators();
}

double EditorWindow::CurrentViewZoom() const
{
    QWidget* page = (m_tabs != nullptr) ? m_tabs->currentWidget() : nullptr;
    if (auto* sub = qobject_cast<QTabWidget*>(page))
        page = sub->currentWidget();
    if (page == nullptr)
        return 1.0;
    if (auto* sfc = page->findChild<SfcEditor*>())
        return sfc->Zoom();
    if (auto* fbd = page->findChild<FbdEditor*>())
        return fbd->Zoom();
    if (DrawWidget* dw = ladderCanvasOf(page))
        return dw->Zoom();
    return 1.0;
}

void EditorWindow::updateStatusIndicators()
{
    if (m_posLabel == nullptr || m_zoomBtn == nullptr)
        return;
    QWidget* page = (m_tabs != nullptr) ? m_tabs->currentWidget() : nullptr;
    if (auto* sub = qobject_cast<QTabWidget*>(page))
        page = sub->currentWidget();
    if (page == nullptr) {
        m_posLabel->clear();
        m_posLabel->setVisible(false);
        m_zoomBtn->setVisible(false);
        return;
    }

    // 1) 缩放控件：仅对可缩放图形画布（LD / FBD / SFC）显示
    const bool zoomable = (page->findChild<SfcEditor*>() != nullptr ||
                           page->findChild<FbdEditor*>() != nullptr ||
                           ladderCanvasOf(page) != nullptr);
    if (zoomable) {
        m_zoomBtn->setText(QStringLiteral("%1%").arg(qRound(CurrentViewZoom() * 100.0)));
        m_zoomBtn->setVisible(true);
    } else {
        m_zoomBtn->setVisible(false);
    }

    // 2) 位置 / 选区状态标签
    QString posText;
    auto fmtTextCursor = [this](const QPlainTextEdit* te) -> QString {
        if (te == nullptr) return QString();
        const QTextCursor tc = te->textCursor();
        const int line = tc.blockNumber() + 1;
        const int col = tc.positionInBlock() + 1;
        const int sel = tc.hasSelection() ? qAbs(tc.selectionEnd() - tc.selectionStart()) : 0;
        if (sel > 0)
            return tr("行 %1, 列 %2（已选 %3 字符）").arg(line).arg(col).arg(sel);
        return tr("行 %1, 列 %2").arg(line).arg(col);
    };

    if (auto* spe = qobject_cast<StPouEditor*>(page)) {
        posText = fmtTextCursor(spe->Body());
    } else if (auto* se = qobject_cast<StEditor*>(page)) {
        posText = fmtTextCursor(se);
    } else if (auto* stSub = page->findChild<StPouEditor*>()) {
        posText = fmtTextCursor(stSub->Body());
    } else if (auto* il = page->findChild<IlEditor*>()) {
        posText = fmtTextCursor(il);
    } else if (auto* mc = page->findChild<MainControl*>()) {
        if (Circuit* cir = mc->GetCircuit()) {
            const int total = cir->RungCount();
            const int rung = cir->RungContainingSelected();
            if (rung >= 0)
                posText = tr("网络 %1 / %2").arg(rung + 1).arg(total);
            else if (total > 0)
                posText = tr("共 %1 个网络").arg(total);
            if (cir->HasMultiSelection()) {
                const int nSel = 1 + cir->MultiSelectionCount();
                posText += tr(" · 已选 %1 项").arg(nSel);
            }
        }
    } else if (auto* fbd = page->findChild<FbdEditor*>()) {
        int selN = 0;
        if (auto* gv = fbd->findChild<QGraphicsView*>())
            if (gv->scene() != nullptr) selN = gv->scene()->selectedItems().size();
        posText = selN > 0 ? tr("FBD · 已选 %1 项").arg(selN) : tr("FBD");
    } else if (auto* cfc = page->findChild<CfcEditor*>()) {
        int selN = 0;
        if (auto* gv = cfc->findChild<QGraphicsView*>())
            if (gv->scene() != nullptr) selN = gv->scene()->selectedItems().size();
        posText = selN > 0 ? tr("CFC · 已选 %1 项").arg(selN) : tr("CFC");
    } else if (auto* sfc = page->findChild<SfcEditor*>()) {
        int selN = 0;
        if (auto* gv = sfc->findChild<QGraphicsView*>())
            if (gv->scene() != nullptr) selN = gv->scene()->selectedItems().size();
        posText = selN > 0 ? tr("SFC · 已选 %1 项").arg(selN) : tr("SFC");
    } else if (auto* stDirect = page->findChild<StEditor*>()) {
        posText = fmtTextCursor(stDirect);
    }

    m_posLabel->setText(posText);
    m_posLabel->setVisible(!posText.isEmpty());
}

QString EditorWindow::formatSymbolHoverTip(const QString& pouContext, const QString& ident) const
{
    const QString id = ident.trimmed();
    if (id.isEmpty()) return QString();

    auto formatVar = [this](const QString& scopeLabel, const ladderapp::VarDecl& v) -> QString {
        QString head = QStringLiteral("%1 %2 : %3")
                           .arg(QString::fromStdString(v.cls.empty() ? std::string("VAR") : v.cls),
                                QString::fromStdString(v.name),
                                QString::fromStdString(v.type));
        if (!v.address.empty())
            head += QStringLiteral(" AT %1").arg(QString::fromStdString(v.address));
        const QString initStr = !v.initText.empty()
                                    ? QString::fromStdString(v.initText)
                                    : (v.init != 0 ? QString::number(v.init) : QString());
        if (!initStr.isEmpty())
            head += QStringLiteral(" := %1").arg(initStr);
        if (v.retain) head += QStringLiteral(" [RETAIN]");
        if (v.constant) head += QStringLiteral(" [CONSTANT]");
        QStringList lines{head};
        if (!scopeLabel.isEmpty())
            lines << tr("作用域: %1").arg(scopeLabel);
        if (!v.comment.empty())
            lines << tr("说明: %1").arg(QString::fromStdString(v.comment));
        return lines.join(QLatin1Char('\n'));
    };

    auto varsOfPou = [&](const QString& pName) -> std::vector<ladderapp::VarDecl> {
        const auto it = m_pouTabs.find(pName);
        if (it != m_pouTabs.end()) {
            if (auto* spe = qobject_cast<StPouEditor*>(it->second.editor))
                return spe->Vars();
            if (it->second.decl != nullptr)
                return it->second.decl->Vars();
        }
        if (const auto* p = m_doc.FindPou(pName.toStdString()))
            return p->vars;
        return {};
    };

    const QString ownerCtx = pouContext.contains(QStringLiteral("::"))
                                 ? pouContext.section(QStringLiteral("::"), 0, 0)
                                 : pouContext;

    auto findVarInList = [](const std::vector<ladderapp::VarDecl>& list,
                            const QString& nm, ladderapp::VarDecl* out) -> bool {
        for (const auto& v : list) {
            if (QString::fromStdString(v.name).compare(nm, Qt::CaseInsensitive) == 0) {
                *out = v;
                return true;
            }
        }
        return false;
    };

    // 1) "inst.member" 限定形式：先查实例类型，再查成员定义（工程 FB 或标准库目录）
    if (id.contains(QLatin1Char('.'))) {
        const QString inst = id.section(QLatin1Char('.'), 0, 0);
        const QString mem = id.section(QLatin1Char('.'), 1, 1);
        if (!inst.isEmpty() && !mem.isEmpty()) {
            ladderapp::VarDecl instDecl;
            bool foundInst = false;
            if (!pouContext.isEmpty())
                foundInst = findVarInList(varsOfPou(pouContext), inst, &instDecl);
            if (!foundInst && ownerCtx != pouContext && !ownerCtx.isEmpty())
                foundInst = findVarInList(varsOfPou(ownerCtx), inst, &instDecl);
            if (!foundInst)
                foundInst = findVarInList(m_doc.globals, inst, &instDecl);
            if (foundInst) {
                const QString typeName = QString::fromStdString(instDecl.type);
                ladderapp::VarDecl memDecl;
                if (findVarInList(varsOfPou(typeName), mem, &memDecl))
                    return formatVar(QStringLiteral("%1 (%2)").arg(inst, typeName), memDecl);
                for (const StCallPouInfo& ci : EditorServices::GetStCallCatalog()) {
                    if (ci.name.compare(typeName, Qt::CaseInsensitive) != 0) continue;
                    for (const StCallParamInfo& p : ci.params) {
                        if (p.name.compare(mem, Qt::CaseInsensitive) == 0) {
                            QStringList lines{
                                QStringLiteral("%1 %2.%3 : %4")
                                    .arg(p.dir, inst, p.name, p.type),
                                tr("来自功能块类型: %1").arg(ci.name)};
                            if (!p.comment.isEmpty())
                                lines << tr("说明: %1").arg(p.comment);
                            return lines.join(QLatin1Char('\n'));
                        }
                    }
                }
            }
        }
        return QString();
    }

    // 2) 当前 POU / 成员局部变量
    ladderapp::VarDecl v;
    if (!pouContext.isEmpty() && findVarInList(varsOfPou(pouContext), id, &v))
        return formatVar(pouContext, v);
    if (ownerCtx != pouContext && !ownerCtx.isEmpty() &&
        findVarInList(varsOfPou(ownerCtx), id, &v))
        return formatVar(ownerCtx, v);

    // 3) 全局变量
    if (findVarInList(m_doc.globals, id, &v))
        return formatVar(tr("全局变量"), v);

    // 4) 工程 POU
    for (const auto& p : m_doc.pous) {
        if (QString::fromStdString(p.name).compare(id, Qt::CaseInsensitive) == 0) {
            return QStringLiteral("%1 %2 (%3)")
                .arg(QLatin1String(ladderapp::PouKindName(p.kind)),
                     QString::fromStdString(p.name),
                     QString::fromLatin1(ladderapp::PouLangName(p.language)).toUpper());
        }
    }

    // 5) 内置/标准库可调用 POU
    for (const StCallPouInfo& ci : EditorServices::GetStCallCatalog()) {
        if (ci.name.compare(id, Qt::CaseInsensitive) == 0) {
            QStringList ins, outs;
            for (const StCallParamInfo& p : ci.params) {
                const QString item = QStringLiteral("%1:%2").arg(p.name, p.type);
                if (p.dir == QLatin1String("VAR_OUTPUT")) outs << item;
                else ins << item;
            }
            QString sig = QStringLiteral("%1 %2(%3)")
                              .arg(ci.isFunctionBlock ? QStringLiteral("FUNCTION_BLOCK")
                                                      : QStringLiteral("FUNCTION"),
                                   ci.name, ins.join(QStringLiteral(", ")));
            if (!outs.isEmpty())
                sig += QStringLiteral(" -> ") + outs.join(QStringLiteral(", "));
            return sig;
        }
    }
    return QString();
}

void EditorWindow::syncMonitor()
{
    if (m_monitor == nullptr)
        return;
    // 引擎已在跑时 SetProject 返回 false：运行中的装载不能就地改，改动交给监视页
    // 记成"待下发"，由页上「应用工程改动」走在线修改换入（组态段改动仍须停机重装）。
    // 原实现丢弃返回值，于是编辑器继续可写、监视页却仍显示下载时映像的数据，
    // 差异无人知晓。
    if (!m_monitor->SetProject(m_doc, m_filePath) && m_msgs != nullptr) {
        m_msgs->AddMessage(MessagePanel::Info,
                           tr("在线运行中：本次工程改动已记下，可在「在线监控」页点"
                              "「应用工程改动」在线换入；改了组态段（io/memory/network/"
                              "ethercat/任务/CONFIGURATION）须停止后完整下载"));
    }
}

// 强制表里属于某个 POU 根图的**步激活槽**（$SFC_<pou>_X_<步名>）-> 步名（小写）集合。
// 在线"置步/复位步"就是把这些槽当强制目标下发（见 SfcStepActivationVarName）；画布据此
// 画 "F" 角标。子图槽名形如 $sfc_<pou>_M0_x_<步>，锚在 pou 名后的 _x_ 上天然排除
//（与 SfcEditor::BuildLiveFrame 同一手法）。
static QSet<QString> ForcedSfcSteps(const QString& pouName,
                                    const std::map<std::string, std::string>& forced)
{
    QSet<QString> out;
    const QString prefix = QStringLiteral("$sfc_") + pouName.toLower() +
                           QStringLiteral("_x_");
    for (const auto& kv : forced) {
        const QString k = QString::fromStdString(kv.first).toLower();
        if (!k.startsWith(prefix)) continue;
        out.insert(k.mid(prefix.size()));
    }
    return out;
}

// 在线监控变量快照 -> 各 POU 编辑器的运行值显示：
// LD POU 直写其 Simulate（方块输出引脚画黑底白字芯片，存储本就是位/整数）；
// ST POU 推给正文编辑器（标识符后内联芯片，文本已按值形态+声明类型格式化好）。
void EditorWindow::onMonitorVars(const std::map<std::string, long long>& values,
                                 const std::map<std::string, std::string>& text)
{
    // 一帧只建一份「小写名 -> 显示文本」：声明表与 ST 内联芯片共用这一份。
    // 以前每个页签各把整帧快照重建一张 map —— 代价是 页签数 × 变量数，不是变量数。
    const QMap<QString, QString> liveQ = BuildLiveQ(values, text);

    // 声明表就是监控表：同一帧快照也灌进各 POU 声明区的「值」列（CODESYS 的
    // declaration 上方就是实时值，不需要另开监视表）。
    applyLiveValues(liveQ);

    // 微分监视器吃同一帧快照（在线轮询 / 指令测试面板）。空帧 = 断开时的
    // 空广播，跳过它，别把面板里已有的基线和"监视中"状态冲掉。
    if (m_edgeMon != nullptr && !values.empty()) m_edgeMon->FeedSnapshot(values);

    // 画布下发收口到 pushLiveCanvasToTab（LD/ST/SFC/FBD/CFC 五套分发只写一遍）。
    // skipHiddenCanvas 与 LD 的 G12（可见区过滤）同口径：隐藏页不重放中间码 /
    // 不刷画布，空帧例外 —— 断开时仍逐页清，否则切回隐藏页会显示过期值且无人再清。
    const QString activePou = currentPouName();
    for (auto& kv : m_pouTabs)
        pushLiveCanvasToTab(kv.first, kv.second, values, text, liveQ,
                            /*skipHiddenCanvas=*/true);

    // SFC 标志面板：只跟当前页 —— 活动页是 SFC 才喂真实 POU 名（其余页喂空 =
    // 值列全 "—"，翻页不跳表）。与上面 Sfc 分支的画布点灯同一帧快照；标志槽
    // 前缀是 _F_（见 SfcFlagVarName），与步状态槽 _X_ 不会混。
    if (m_sfcFlags != nullptr) {
        QString sfcPou;
        QSet<QString> unused;
        if (auto* se = qobject_cast<SfcEditor*>(activePageEditor())) {
            sfcPou = activePou;
            unused = se->DisabledFlagNames();
        }
        m_sfcFlags->SetUnusedFlags(unused);
        m_sfcFlags->FeedFrame(sfcPou, values, text);
    }

    // 记下这一帧的显示文本（"准备值"对话框的"当前值"列用它），并把强制/准备标记
    // （F / p）推给 LD 画布 —— 强制可能来自本帧之外的其他入口（声明表、调试面板），
    // 所以每帧同步一次而不是只在"我们自己的下发动作"后同步。
    // 记下这一帧：隐藏页（声明表与画布）在切回时靠它补推；空帧不记 —— 那是
    // 断开时的清场帧，留着只会把停机前的旧值补推回来。
    if (!values.empty()) {
        m_lastMonNumeric = values;
        m_lastMonText = text;
        if (!text.empty()) m_lastValueText = text;
    }
    pushForceMarks();
}

void EditorWindow::showMonitor()
{
    // 不再有"在线监控"面板要拉起来：变量值由各 POU 的声明表显示（声明与监控是
    // 同一个控件）。这里只负责把运行时连上。
    if (m_monitor == nullptr) return;
    // 连接前的同步/保存征询已收口在 prepareOnlineDoc（doConnect 的钩子也会走
    // 同一条路），这里只负责把运行时装起来并连上。
    if (!prepareOnlineDoc(true)) return;
    m_monitor->Connect();
}

//-----------------------------------------------------------------------------
// 声明与监控合一（CODESYS 口径）
//-----------------------------------------------------------------------------

// 运行态 = 在线引擎在跑 || 本地梯形图仿真在跑 || 调试会话在跑。
// 三者任一为真，各 POU 的声明区就进入监控态；都停了就回到可编辑的声明态。
// 只认"在跑"不认"已连接"：连着但处于停止/暂停时变量表不该被锁住（CODESYS 里
// 停止状态下声明表照样能改，改完重新下载）。
bool EditorWindow::runtimeActive() const
{
    // 在线：引擎连着就一直算在线态（暂停/停止时快照照样广播，值只是不动）——
    // 与 CODESYS 一致：一旦登录，声明区就是监控视图，不会中途变回可编辑。
    if (m_monitor != nullptr && m_monitor->Connected()) return true;
    // 画布内嵌仿真：只看当前前台的 LD 页，判据 = **已进入仿真模式**（B-1 起）。
    // 它与触点点按切换（circuit.cpp 的 SimulationToggleContact）、写值/强制下发
    // 共用一个生命周期：进入模式 = 画布自己的存储就是运行现场。此前把
    // IsRuning()（周期内重入标志，几乎恒假）一并当判据，等于这一支从不成立，
    // 独立 LDmicro / 自动化(--shot) 路径因此拿不到值命令。嵌入式宿主里
    // "启动/停止/单周期"特意置灰（值由宿主推快照，见 BuildLdFbdMenu），但模式
    // 本身可进 —— 进了就按"画布自己算"的口径给全能力，与触点切换同一条线。
    if (auto* mc = activeLdControl()) {
        if (auto* sim = mc->GetSimulate();
            sim != nullptr && sim->IsInSimulateMode())
            return true;
    }
    // 本地调试会话（irvm 内嵌仿真）
    if (m_dbg != nullptr && m_dbg->Active()) return true;
    // 设备调试会话（LA1）：声明区同样切监控视图 —— 会话本身不改设备运行状态，
    // 但"正在调试"这件事对编辑器的编辑权限是有约束的，与在线登录同一条口径。
    if (m_dbgMode == DbgMode::Remote) return true;
    return false;
}

void EditorWindow::updateMonitorState()
{
    const bool on = runtimeActive();
    updateValueCmdState();   // 写入值/强制值/释放值 只在运行态可用（先于早退）
    if (on == m_monitorState) return;
    m_monitorState = on;
    // 跨越一次监控态就丢掉上一轮的末帧：重连/换工程后的第一帧（≤200ms）之前，
    // 切页签不能把上次会话的值补推回来。
    m_lastMonNumeric.clear();
    m_lastMonText.clear();
    applyMonitorStateToTabs();
    updateEditMenuState();
    if (m_msgs == nullptr) return;
    if (on)
        m_msgs->AddMessage(MessagePanel::Info,
                           tr("已进入在线监视：画布与声明表只读，停止运行或退出在线后可编辑"));
    else
        m_msgs->AddMessage(MessagePanel::Info, tr("运行已停止：变量声明表回到可编辑"));
}

// 把当前监控态下发到每个 POU 的声明区。运行中才开的页签也要跟着进来，
// 所以新开页签时也调一次（updateMonitorState 在状态没变时会早退）。
void EditorWindow::applyMonitorStateToTabs()
{
    for (auto& kv : m_pouTabs) {
        PouTab& tab = kv.second;
        // LD 页的画布自己也要进监视态：编辑闸门（插入/删除/改名/拖放/梯级上下移）
        // 都挂在 MainControl::IsMonitor() 上，不下发就是"图上已是实时值、元件照改"。
        if (auto* mc = qobject_cast<MainControl*>(tab.editor))
            mc->SetMonitorMode(m_monitorState);
        // ST 页的声明区在 StPouEditor 内部（LD/IL/FBD/SFC 在 PouTab::decl）
        if (auto* e = qobject_cast<StPouEditor*>(tab.editor)) {
            if (e->Decl() != nullptr) e->Decl()->SetMonitorMode(m_monitorState);
        } else if (tab.decl != nullptr) {
            tab.decl->SetMonitorMode(m_monitorState);
        }
    }
    // FBD/SFC 画布的编辑锁走下面 applyBodyReadOnly() 一条路（判据是 runtimeActive()，
    // 比 m_monitorState 宽：本地调试会话、画布内建仿真都算）。不要在这里再写一遍——
    // 两处写同一个标志就是"各锁各的、退出后没人解锁"的老毛病。
    applyBodyReadOnly();
}

// POU 正文的只读态：与声明区同一个判据（runtimeActive），但走的是各编辑器自己的
// 锁 —— 文本控件是 setReadOnly，图形画布是 SetEditLocked（画布不是文本控件，
// 没有 readOnly 属性，得由它自己把改图入口全停掉）。
void EditorWindow::applyBodyReadOnly()
{
    const bool ro = runtimeActive();
    for (auto& kv : m_pouTabs) {
        PouTab& tab = kv.second;
        if (auto* e = qobject_cast<StPouEditor*>(tab.editor)) {
            e->SetReadOnly(ro);
        } else if (auto* se = qobject_cast<StEditor*>(tab.editor)) {
            se->setReadOnly(ro);
        } else if (tab.lang == ladderapp::PouLanguage::Il) {
            // IL 正文与 ST 同理：调试/在线期间改正文会挪动后续 POU 的行基线，
            // 暂停高亮就会落到错的 POU / 错的行。
            if (auto* ie = qobject_cast<QPlainTextEdit*>(tab.editor))
                ie->setReadOnly(ro);
        } else if (auto* fe = qobject_cast<FbdEditor*>(tab.editor)) {
            fe->SetEditLocked(ro);
        } else if (auto* sce = qobject_cast<SfcEditor*>(tab.editor)) {
            sce->SetEditLocked(ro);
        } else if (auto* ce = qobject_cast<CfcEditor*>(tab.editor)) {
            ce->SetEditLocked(ro);
        }
    }
    if (m_typesEditor != nullptr) m_typesEditor->setReadOnly(ro);
    if (m_configEditor != nullptr) m_configEditor->setReadOnly(ro);
}

// 本帧唯一一份「小写名 -> 显示文本」。合并口径与 VarTableWidget 旧实现逐字一致：
// 先用整数视图兜底（REAL 的小数会丢、STRING 会成空），再让值形态的文本覆盖；
// 大小写在键上归一到小写（IEC 标识符不分大小写，RowKey / 芯片查表都是这个口径）。
QMap<QString, QString> EditorWindow::BuildLiveQ(
    const std::map<std::string, long long>& numeric,
    const std::map<std::string, std::string>& text)
{
    QMap<QString, QString> liveQ;
    for (const auto& kv : numeric)
        liveQ.insert(QString::fromStdString(kv.first).toLower(), QString::number(kv.second));
    for (const auto& kv : text)   // 值形态那份覆盖整数那份
        liveQ.insert(QString::fromStdString(kv.first).toLower(),
                     QString::fromStdString(kv.second));
    return liveQ;
}

// 一帧快照 -> 一个页签的画布。五套分发（LD 芯片 / ST 内联芯片 / SFC 激活步 /
// FBD 引脚芯片 / CFC 元件芯片）只在这里写一遍 —— 本机仿真与在线监视的差别只剩
// "推哪些页签"（skipHiddenCanvas），不再各写一份迟早漂移的实现。
//
// 空帧（断开/停止）例外：不按可见性过滤，逐页清 —— 留监视态的隐藏页切回来会显示
// 过期值，且此后没有下一帧来清。
void EditorWindow::pushLiveCanvasToTab(
    const QString& pouName, PouTab& tab,
    const std::map<std::string, long long>& numeric,
    const std::map<std::string, std::string>& text,
    const QMap<QString, QString>& liveQ, bool skipHiddenCanvas)
{
    const bool empty = numeric.empty();
    const bool hidden = skipHiddenCanvas && pouName != currentPouName();

    if (tab.lang == ladderapp::PouLanguage::Ld) {
        auto* mc = qobject_cast<MainControl*>(tab.editor);
        if (mc == nullptr || mc->GetSimulate() == nullptr) return;
        if (empty) {
            mc->GetSimulate()->ClearMonitorValues();
            return;
        }
        if (hidden) return;   // 隐藏页：不灌、不重放中间码（G12）
        mc->GetSimulate()->PushMonitorValues(numeric, text);
        reportUndeclaredLive(pouName, numeric);
        return;
    }
    if (tab.lang == ladderapp::PouLanguage::St) {
        auto* e = qobject_cast<StPouEditor*>(tab.editor);
        if (e == nullptr || e->Body() == nullptr) return;
        if (!empty && hidden) return;   // 隐藏页：不比对、不重绘（切回时 currentChanged 补推）
        // 共用本帧 liveQ（QMap 隐式共享：比较与赋值都不再按变量数摊钱）
        e->Body()->SetLiveValuesLowered(liveQ);
        return;
    }
    if (tab.lang == ladderapp::PouLanguage::Sfc) {
        // 运行期把每个步编译成 $SFC_<pou>_X_<步名>（唯一带 _X_ 的内部变量），
        // 值非 0 即该步激活；按步名（不是步 id）匹配，与 SetLiveSteps 同口径。
        auto* se = qobject_cast<SfcEditor*>(tab.editor);
        if (se == nullptr) return;
        if (!empty && hidden) return;
        // 一帧只扫一遍变量表：根图与已打开的宏步子图在线监视窗口同步更新
        se->UpdateLiveValues(pouName, empty ? std::map<std::string, long long>{} : numeric,
                             !empty);
        return;
    }
    if (tab.lang == ladderapp::PouLanguage::Fbd) {
        // FBD 画布：给每个 var/out 图元挂当前值芯片。快照里没有的节点留空，
        // 不画 0 —— "没值"和"值是 0"是两回事。共用本帧 liveQ（场景判等后早退）。
        auto* fe = qobject_cast<FbdEditor*>(tab.editor);
        if (fe == nullptr || (!empty && hidden)) return;
        fe->SetLiveValues(liveQ);
        return;
    }
    if (tab.lang == ladderapp::PouLanguage::Cfc) {
        // CFC 画布：元件值芯片 + 连线流量着色。表达式 / 盒形参槽没有单个值，
        // 元件留空、连线落回中性色（"没值"≠"值是 0"）。同样吃共享 liveQ。
        auto* ce = qobject_cast<CfcEditor*>(tab.editor);
        if (ce == nullptr || (!empty && hidden)) return;
        ce->SetLiveValuesLowered(liveQ);
    }
}

// 快照下发到各声明表的「值」列。声明区与 LD/ST 芯片读的是同一帧快照，所以
// 声明表里显示的值和梯形图方块上的芯片永远是同一个值。
// 只刷当前可见页：隐藏页的声明表每行 RowKey + setText 是白付的（切回时由
// currentChanged 用最后一帧补推一帧）；空帧例外 —— 停机/断开时逐页清，
// 否则隐藏页切回来还挂着上一轮的值，而且此后没有下一帧来清。
void EditorWindow::applyLiveValues(const QMap<QString, QString>& liveQ)
{
    if (!m_monitorState) return;
    const bool empty = liveQ.isEmpty();
    const QString active = currentPouName();
    for (auto& kv : m_pouTabs) {
        if (!empty && kv.first != active) continue;
        applyLiveValuesToTab(kv.second, liveQ);
    }
}

void EditorWindow::applyLiveValuesToTab(PouTab& tab, const QMap<QString, QString>& liveQ)
{
    if (auto* e = qobject_cast<StPouEditor*>(tab.editor)) {
        if (e->Decl() != nullptr) e->Decl()->SetLiveValuesLowered(liveQ);
    } else if (tab.decl != nullptr) {
        tab.decl->SetLiveValuesLowered(liveQ);
    }
}

// 声明表「值」列改值 -> 强制。按当前运行态分流：在线引擎走 Engine 的强制表；
// 设备会话走 LA1 的 ForceVars；本地调试会话走调试器的强制表；画布内嵌仿真走
// simulate.* 的本地强制表（B-1）。一个都没有时绝不假装成功，明确告知。
void EditorWindow::onDeclForce(const QString& pouName, const QString& name,
                               const QString& value)
{
    Q_UNUSED(pouName);
    // QTableWidget 的 cellChanged 是**每敲一个键**就发一次，不是提交时发一次。
    // 而下面每条分支都要给用户一句话，不去重的话敲 "12" 会在消息面板里刷两行。
    // 消息文本不含用户敲的值，所以同一格连着敲就得到完全相同的一句 —— 按文本
    // 去重即可（改了别的格/换了名，文本就不同，不会误吞）。
    auto say = [this](MessagePanel::Severity lv, const QString& msg) {
        if (m_msgs == nullptr) return;
        if (msg == m_lastForceMsg) return;   // 同一句连着敲，别刷屏
        m_lastForceMsg = msg;
        m_msgs->AddMessage(lv, msg);
    };
    QString why;
    if (m_monitor != nullptr && m_monitor->Connected()) {
        if (m_monitor->ForceVarText(name, value, &why)) {
            if (auto* d = declPaneOf(pouName)) d->SetPrepared(name, value);
            return;
        }
        say(MessagePanel::Error,
            tr("强制 %1 = %2 未生效：%3").arg(name, value, why));
        // 失败就把准备值收掉，否则"准备值"永远挂着，用户以为还在下发中
        if (auto* d = declPaneOf(pouName)) d->ClearPrepared();
        return;
    }
    if (m_dbgMode == DbgMode::Remote) {
        // 设备侧就是 ForceVars：值写进去并冻结，程序后续写入被吞掉并告警一次
        //（与在线登录那条路同语义）。不看调试映射是否新鲜 —— 强制按变量名走，
        // 名字对不上设备会以"未知变量"回绝，比默默不写要诚实。
        if (m_devicePage == nullptr || !m_devicePage->IsConnected()) {
            say(MessagePanel::Error, tr("设备未连接：%1 写不进去").arg(name));
            return;
        }
        m_devicePage->RequestForce(
            name, value, [this, pouName, name, value, say](bool ok, const QString& why) {
                if (!ok) {
                    // 失败就把准备值收掉，否则"准备值"永远挂着，用户以为还在下发中
                    if (auto* d = declPaneOf(pouName)) d->ClearPrepared();
                    say(MessagePanel::Error,
                        tr("设备侧下装 %1 = %2 未生效：%3").arg(name, value, why));
                    return;
                }
                // 已下发未体现：值列旁边挂准备值，设备快照回读到同一个值时自动收掉
                if (auto* d = declPaneOf(pouName)) d->SetPrepared(name, value);
                say(MessagePanel::Info,
                    tr("已向设备下装并强制 %1 = %2（撤除前程序写入被吞掉）")
                        .arg(name, value));
            });
        return;
    }
    if (m_dbg != nullptr && m_dbg->Active()) {
        std::string reason;
        const bool ok = m_dbg->ForceVar(name, value, reason);
        say(ok ? MessagePanel::Info : MessagePanel::Error,
            ok ? tr("调试会话已强制 %1 = %2").arg(name, value)
               : tr("调试会话无法强制 %1 = %2：%3")
                     .arg(name, value, QString::fromStdString(reason)));
        return;
    }
    // 画布内嵌仿真（独立 LDmicro / 自动化路径）：强制进 simulate.* 的本地强制表，
    // 每拍重施（程序写进去的值被盖回），与在线/调试两条路同语义
    if (auto* mc = activeLdControl()) {
        if (auto* sim = mc->GetSimulate();
            sim != nullptr && sim->IsInSimulateMode()) {
            QString w;
            const bool ok = sim->LocalWriteValue(name, value, /*asForce=*/true, &w);
            say(ok ? MessagePanel::Info : MessagePanel::Error,
                ok ? tr("仿真已强制 %1 = %2（撤除前程序写入被盖回）").arg(name, value)
                   : tr("仿真无法强制 %1 = %2：%3").arg(name, value, w));
            pushForceMarks();
            return;
        }
    }
    say(MessagePanel::Info,
        tr("当前没有可写的运行时：%1 的值下一拍就会被程序或输入覆盖。"
           "要固定它请进入画布仿真、在线连接或调试会话。").arg(name));
}

//-----------------------------------------------------------------------------
// CODESYS 式准备值（LD 画布）
//-----------------------------------------------------------------------------
// 画布双击回调（EditorServices 钩子的 C 入口）：转发到窗口方法。
void EditorWindow::ldMonitorValueHook(const char* name, void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self == nullptr || name == nullptr) return;
    self->openPrepareValueDialog(QString::fromUtf8(name));
}

// 批BO：LD 画布「单步到此」。画布只交出那一枚的断点 key，POU 归属在这里按当前页签
// 认（与 insertLdElement 同一套：弹菜单的那个画布就是活动页的编辑器）；落点校验与
// 被拒时的状态栏提示都复用三张画布共用的那一个出口，不在 LD 这边复算第二套规则。
void EditorWindow::ldElementStepTo(const char* key, void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self == nullptr || key == nullptr || *key == '\0') return;
    if (self->activeLdControl() == nullptr) return;
    const QString pou = self->currentPouName();
    if (pou.isEmpty()) return;
    self->onCanvasStepToElement(pou, QString::fromUtf8(key));
}

void EditorWindow::ldElementOnlineAction(const char* varName, int action, void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self == nullptr || varName == nullptr || *varName == '\0') return;
    const QString name = QString::fromUtf8(varName);
    QString why;
    if (action == 2) {
        if (!self->releaseOneForce(name, &why)) {
            QMessageBox::warning(self, tr("释放强制"),
                                 why.isEmpty() ? tr("未能释放 %1 的强制状态").arg(name) : why);
            return;
        }
    } else {
        const bool force = (action == 1);
        bool ok = false;
        const QString text = QInputDialog::getText(
            self, force ? tr("强制值") : tr("写入值"),
            force ? tr("输入变量 %1 的强制值（冻结直至释放）：").arg(name)
                  : tr("输入变量 %1 的写入值：").arg(name),
            QLineEdit::Normal, QString(), &ok);
        if (!ok || text.trimmed().isEmpty()) return;
        if (!self->writeOrForceVar(name, text.trimmed(), force, &why)) {
            QMessageBox::warning(self, force ? tr("强制值") : tr("写入值"),
                                 why.isEmpty() ? tr("操作失败") : why);
            return;
        }
    }
    self->pushForceMarks();
    if (self->m_dbg != nullptr && self->m_dbg->Active()) self->refreshDebugVars();
}

void EditorWindow::ldClipboardPushHook(MainControl* mc, void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self != nullptr && mc != nullptr) self->pushLdClipboard(mc);
}

bool EditorWindow::ldClipboardHasHook(void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    return self != nullptr && self->ldClipboardAvailable();
}

bool EditorWindow::ldClipboardPullHook(MainControl* mc, void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    return self != nullptr && mc != nullptr && self->pullLdClipboard(mc);
}

void EditorWindow::ldElementSymbolAction(const char* name, int action, void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self == nullptr || name == nullptr || *name == '\0') return;
    const QString sym = QString::fromUtf8(name).trimmed();
    if (sym.isEmpty()) return;
    switch (action) {
    case 0: // 转到定义
        self->gotoDefinition(self->currentPouName(), sym);
        break;
    case 1: // 查找所有引用
        self->openCrossRef(sym);
        break;
    case 2: // 重命名变量
        self->openRenameVariable(sym);
        break;
    case 3: // 添加到监视表
        if (self->m_watchExprs.contains(sym)) {
            self->statusBar()->showMessage(tr("监视表达式已存在：%1").arg(sym), 4000);
        } else {
            self->m_watchExprs << sym;
            if (self->m_dbg == nullptr || !self->m_dbg->Active()) {
                self->statusBar()->showMessage(
                    tr("已添加到监视表 '%1'，启动调试后显示结果").arg(sym), 5000);
            } else {
                self->refreshDebugVars();
                self->statusBar()->showMessage(tr("已添加到监视表：%1").arg(sym), 4000);
            }
        }
        if (self->m_dbgDock != nullptr) {
            self->m_dbgDock->show();
            self->m_dbgDock->raise();
        }
        break;
    default:
        break;
    }
}

// 批BR：LD 画布断点集变更的 C 入口。做与 FBD/SFC/CFC 的 breakpointsChanged 同一件事：
// 汇总表重算 + 本机会话换命中表；远程会话另发一次断点表。断点不标脏工程
// （它不是语义改动，标脏会把"设了个断点"变成"工程有未保存改动"）。
void EditorWindow::ldBreakpointsChanged(void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self == nullptr) return;
    self->onBreakpointsEdited();
    self->collectBreakpoints();
}

// 最近一帧快照里该变量的显示文本（"当前值"列）。名字先按原样查，再退化为
// 大小写不敏感查一遍 —— 画布上的名字与运行时的槽名大小写未必逐字一致。
QString EditorWindow::lastValueText(const QString& name) const
{
    const auto exact = m_lastValueText.find(name.toStdString());
    if (exact != m_lastValueText.end()) return QString::fromStdString(exact->second);
    for (const auto& kv : m_lastValueText)
        if (QString::fromStdString(kv.first).compare(name, Qt::CaseInsensitive) == 0)
            return QString::fromStdString(kv.second);
    return QString();
}

// 变量在工程声明表里的 IEC 类型名（"类型(T)"列与 BOOL 判定）。工程声明是
// 唯一权威来源（运行期槽形态在"还没被写过"时不可靠）。
QString EditorWindow::ldVarType(const QString& name) const
{
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(m_doc))
        if (QString::fromStdString(n).compare(name, Qt::CaseInsensitive) == 0)
            return QString::fromStdString(t);
    return QString();
}

// 与 gateGraphNames（图形语言属性提交那条）完全同源的判据：m_scope（POU 变量 +
// 全局 + 库/IO 映射）+ 当前 POU 的**实时**声明表。只查裸标识符 —— 成员/下标链、
// %直接寻址与字面量不进声明表，放行。m_scope 未就绪时不判：空表会把一切名字
// 当成未声明，监视态双击就没法用了。
bool EditorWindow::monitorNameUndeclared(const QString& name) const
{
    if (!m_scopeReady) return false;
    if (!VarScope::IsIdent(name)) return false;
    VarScope scope = m_scope;
    if (PouDeclPane* decl = declPaneOf(currentPouName())) {
        QStringList own;
        for (const auto& v : decl->Vars())
            own << QString::fromStdString(v.name);
        scope.AddDeclared(own);
    }
    return scope.IsUndeclaredName(name);
}

void EditorWindow::openPrepareValueDialog(const QString& name)
{
    if (!runtimeActive()) {
        statusBar()->showMessage(
            tr("准备值只在在线监视/调试时可用：先登录在线或启动调试"), 5000);
        return;
    }
    // CODESYS 自动声明：画布上点到的名字也可能是"当初坚持使用"的未声明操作数
    // —— 对它设准备值无从谈起（运行时根本没有这个槽）。自动声明开（默认，B-2）
    // 就直接按 BOOL 落一条（双击监视值本就是位变量场景）继续原意图；关掉时弹
    // 同一个 AddVarDialog（默认类型即 BOOL），用户自己定。声明完都按原意图继续。
    if (monitorNameUndeclared(name)) {
        const QString pouName = currentPouName();
        if (pouName.isEmpty()) return;
        if (autoDeclareEnabled()) {
            if (!autoDeclareName(pouName, name, LD_OPER_HINT_BOOL)) {
                statusBar()->showMessage(
                    tr("无法把 %1 加进 %2 的变量表（同名已存在）").arg(name, pouName),
                    6000);
                return;
            }
            openPrepareValueDialog(name);    // 已声明：按原意图继续
            return;
        }
        if (m_askingUndeclared) return;
        m_askingUndeclared = true;
        AddVarDialog dlg(name, pouName, this);
        const int r = MDialog::Exec(&dlg);
        m_askingUndeclared = false;
        if (r != QDialog::Accepted) return;
        if (!declareVar(pouName, dlg.Result())) {
            statusBar()->showMessage(
                tr("无法把 %1 加进 %2 的变量表（同名已存在）").arg(name, pouName),
                6000);
            return;
        }
        markUndeclaredForTab(pouName);   // 画布红线跟着撤（不等防抖）
        openPrepareValueDialog(name);    // 已声明：按原意图继续
        return;
    }
    const QString type = ldVarType(name);
    const bool isBool = type.compare(QStringLiteral("BOOL"), Qt::CaseInsensitive) == 0;
    const QString cur = lastValueText(name);
    QString forcedText;
    const bool forced = ldIsForced(name, &forcedText);
    const QString prepared = m_ldPrepared.value(name);

    // CODESYS：BOOL 不弹窗 —— 双击直接把准备值在 TRUE/FALSE 间切换。切换基准是
    // "生效值"（已有准备值优先，否则当前值）；切出来的值与当前值相同时收掉准备
    // 值（画布上不再显示 = 什么都没准备）。**已被强制的** BOOL 例外：照 CODESYS
    // 重开对话框改强制值本身（翻转准备值对已冻结的格没有意义）。非 BOOL 仍弹框。
    if (isBool && !forced) {
        const QString effective = !prepared.isEmpty() ? prepared : cur;
        const bool effTrue =
            effective.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0 ||
            effective == QStringLiteral("1");
        const QString next = effTrue ? QStringLiteral("FALSE") : QStringLiteral("TRUE");
        if (!cur.isEmpty() && next.compare(cur, Qt::CaseInsensitive) == 0) {
            m_ldPrepared.remove(name);
            pushForceMarks();
            statusBar()->showMessage(
                tr("%1 的准备值与当前值相同，不设准备值").arg(name), 5000);
            return;
        }
        m_ldPrepared.insert(name, next);
        pushForceMarks();
        statusBar()->showMessage(
            tr("%1 准备值 = %2（Ctrl+F7 写入值 / F7 强制值）").arg(name, next), 6000);
        return;
    }

    PrepareValueDialog dlg(this, name, type, cur, prepared, isBool, forced);
    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;

    switch (dlg.Chosen()) {
    case PrepareValueDialog::DeletePrepared:
        m_ldPrepared.remove(name);
        pushForceMarks();
        statusBar()->showMessage(tr("已删除 %1 的准备值").arg(name), 4000);
        return;
    case PrepareValueDialog::ReleaseForce: {
        QString why;
        if (releaseOneForce(name, &why))
            statusBar()->showMessage(tr("已解除 %1 的强制").arg(name), 4000);
        else
            statusBar()->showMessage(
                tr("解除 %1 的强制失败：%2").arg(name, why), 6000);
        pushForceMarks();
        return;
    }
    case PrepareValueDialog::Prepare:
    default: {
        const QString v = dlg.ValueText();
        if (v.isEmpty()) {
            statusBar()->showMessage(tr("准备值为空，未设置"), 4000);
            return;
        }
        // CODESYS：准备值与当前值相同就不显示准备值（等于什么都没准备）
        if (!cur.isEmpty() && v.compare(cur, Qt::CaseInsensitive) == 0) {
            m_ldPrepared.remove(name);
            pushForceMarks();
            statusBar()->showMessage(
                tr("%1 的准备值与当前值相同，不设准备值").arg(name), 5000);
            return;
        }
        m_ldPrepared.insert(name, v);
        pushForceMarks();
        statusBar()->showMessage(
            tr("%1 准备值 = %2（Ctrl+F7 写入值 / F7 强制值）").arg(name, v), 6000);
        return;
    }
    }
}

// 调试菜单「写入值」/「强制值」：把准备值表整体下发。逐条报失败原因（不静默吞），
// 成功的条数汇总一句。下发后清空准备值表（CODESYS 也是下发即收准备值）。
void EditorWindow::applyLdPrepared(bool asForce)
{
    if (m_ldPrepared.isEmpty()) {
        statusBar()->showMessage(
            tr("没有准备值：先在监视态双击画布上的一个值设准备值"), 5000);
        return;
    }
    int okN = 0;
    QStringList errs;
    const QMap<QString, QString> batch = m_ldPrepared;   // 下发期间可能被回调改，先拷贝
    for (auto it = batch.constBegin(); it != batch.constEnd(); ++it) {
        QString why;
        if (writeOrForceVar(it.key(), it.value(), asForce, &why)) {
            ++okN;
            m_ldPrepared.remove(it.key());
        } else {
            errs << tr("%1（%2）").arg(it.key(), why);
        }
    }
    pushForceMarks();
    if (errs.isEmpty())
        statusBar()->showMessage(
            asForce ? tr("已强制 %1 个值（带 F 标记，Alt+F7 释放）").arg(okN)
                    : tr("已写入 %1 个值（一次性，无 F 标记）").arg(okN), 6000);
    else
        statusBar()->showMessage(
            tr("%1 个成功，失败 %2 个：%3")
                .arg(okN).arg(errs.size()).arg(errs.join(QStringLiteral("；"))), 9000);
}

void EditorWindow::releaseLdForces()
{
    if (m_monitor != nullptr && m_monitor->Connected()) {
        const auto n = m_monitor->ReleaseAllForces();
        pushForceMarks();
        statusBar()->showMessage(n > 0 ? tr("已释放 %1 个强制值").arg(n)
                                       : tr("当前没有强制值"), 5000);
        return;
    }
    if (m_dbgMode == DbgMode::Remote && m_devicePage != nullptr) {
        m_devicePage->RequestReleaseAllForces([this](bool, const QString&) {
            pushForceMarks();
        });
        statusBar()->showMessage(tr("已请求设备侧释放全部强制"), 5000);
        return;
    }
    if (m_dbg != nullptr && m_dbg->Active()) {
        const auto n = m_dbg->ReleaseAll();
        pushForceMarks();
        statusBar()->showMessage(n > 0 ? tr("已释放 %1 个强制值").arg(n)
                                       : tr("当前没有强制值"), 5000);
        return;
    }
    // 画布内嵌仿真：撤掉 simulate.* 的本地强制表
    if (auto* mc = activeLdControl()) {
        if (auto* sim = mc->GetSimulate();
            sim != nullptr && sim->IsInSimulateMode()) {
            const int n = sim->LocalReleaseAllForces();
            pushForceMarks();
            statusBar()->showMessage(n > 0 ? tr("已释放 %1 个强制值").arg(n)
                                           : tr("当前没有强制值"), 5000);
            return;
        }
    }
    statusBar()->showMessage(tr("当前没有在线的运行时，无可释放的强制"), 4000);
}

void EditorWindow::refreshSfcFlagsForCurrentTab()
{
    if (m_sfcFlags == nullptr) return;
    QString sfcPou;
    QSet<QString> unused;
    if (auto* se = qobject_cast<SfcEditor*>(activePageEditor())) {
        sfcPou = currentPouName();
        unused = se->DisabledFlagNames();
    }
    m_sfcFlags->SetUnusedFlags(unused);
    if (m_dbgMode == DbgMode::Sim && m_dbg != nullptr && m_dbg->Active()) {
        m_sfcFlags->FeedFrame(sfcPou, m_lastDbgNumeric, m_lastDbgText);
    } else if (m_monitorState && !m_lastMonNumeric.empty()) {
        m_sfcFlags->FeedFrame(sfcPou, m_lastMonNumeric, m_lastMonText);
    } else {
        m_sfcFlags->FeedFrame(QString(), {}, {});
    }
}

void EditorWindow::pushForceMarks()
{
    const std::map<std::string, std::string> forced = currentForceTexts();
    std::map<std::string, std::string> prep;
    for (auto it = m_ldPrepared.constBegin(); it != m_ldPrepared.constEnd(); ++it)
        prep[it.key().toStdString()] = it.value().toStdString();
    // S2：强制/准备表内容变化时递增代次；仅刷新当前可见页签，且同一代次不重复刷图元。
    if (forced != m_lastForceMap || prep != m_lastPrepMap) {
        m_lastForceMap = forced;
        m_lastPrepMap = prep;
        ++m_forceMarksGen;
    }
    QWidget* curPage = m_tabs != nullptr ? m_tabs->currentWidget() : nullptr;
    for (auto& kv : m_pouTabs) {
        PouTab& tab = kv.second;
        if (curPage != nullptr && tab.page != curPage) continue;
        if (tab.lastForceGen == m_forceMarksGen) continue;
        if (tab.lang == ladderapp::PouLanguage::Ld) {
            auto* mc = qobject_cast<MainControl*>(tab.editor);
            if (mc == nullptr || mc->GetSimulate() == nullptr) continue;
            mc->GetSimulate()->SetForceMarks(forced, prep);
        } else if (tab.lang == ladderapp::PouLanguage::Fbd) {
            auto* fe = qobject_cast<FbdEditor*>(tab.editor);
            if (fe == nullptr) continue;
            fe->SetForceMarks(forced, prep);
        } else if (tab.lang == ladderapp::PouLanguage::Sfc) {
            auto* se = qobject_cast<SfcEditor*>(tab.editor);
            if (se == nullptr) continue;
            se->SetForcedSteps(ForcedSfcSteps(kv.first, forced));
        } else if (tab.lang == ladderapp::PouLanguage::Cfc) {
            auto* ce = qobject_cast<CfcEditor*>(tab.editor);
            if (ce == nullptr) continue;
            ce->SetForceMarks(forced, prep);
        }
        tab.lastForceGen = m_forceMarksGen;
    }
}

bool EditorWindow::writeOrForceVar(const QString& name, const QString& value,
                                   bool force, QString* why)
{
    if (m_monitor != nullptr && m_monitor->Connected())
        return force ? m_monitor->ForceVarText(name, value, why)
                     : m_monitor->WriteVarText(name, value, why);
    if (m_dbgMode == DbgMode::Remote && m_devicePage != nullptr) {
        if (!m_devicePage->IsConnected()) {
            if (why != nullptr) *why = tr("设备未连接");
            return false;
        }
        if (!force) {
            // 一次性写值直接走 LA1 SetVars（与配方/可视化同一通路；程序下一拍可覆盖）
            QJsonObject vars;
            vars.insert(name, value);
            m_devicePage->RequestSetVars(vars, [this](bool ok, const QString& note) {
                if (!ok && !note.isEmpty())
                    statusBar()->showMessage(tr("写值失败：%1").arg(note), 6000);
            });
            return true;
        }
        m_devicePage->RequestForce(name, value,
                                   [this](bool, const QString&) { pushForceMarks(); });
        return true;
    }
    if (m_dbg != nullptr && m_dbg->Active()) {
        std::string r;
        const bool ok = force ? m_dbg->ForceVar(name, value, r)
                              : m_dbg->WriteVar(name, value, r);
        if (!ok && why != nullptr) *why = QString::fromStdString(r);
        return ok;
    }
    // 画布内嵌仿真（独立 LDmicro / 自动化路径）：写入口在 simulate.* 里
    // （LocalWriteValue）。放在最后 —— 在线/调试在跑时它们才是真正的运行时，
    // 不能被画布自己的存储遮蔽。
    if (auto* mc = activeLdControl()) {
        if (auto* sim = mc->GetSimulate();
            sim != nullptr && sim->IsInSimulateMode()) {
            QString w;
            const bool ok = sim->LocalWriteValue(name, value, force, &w);
            if (!ok && why != nullptr) *why = w;
            return ok;
        }
    }
    if (why != nullptr)
        *why = tr("当前没有在线的运行时（请先登录在线或启动调试）");
    return false;
}

bool EditorWindow::releaseOneForce(const QString& name, QString* why)
{
    if (m_monitor != nullptr && m_monitor->Connected())
        return m_monitor->ReleaseForce(name);
    if (m_dbgMode == DbgMode::Remote && m_devicePage != nullptr) {
        m_devicePage->RequestReleaseForce(name, [this](bool, const QString&) {
            pushForceMarks();
        });
        return true;   // 异步下发，已发出
    }
    if (m_dbg != nullptr && m_dbg->Active()) return m_dbg->ReleaseForce(name);
    // 画布内嵌仿真：单条释放走 simulate.* 的本地强制表（与上面同序，最后兜底）
    if (auto* mc = activeLdControl()) {
        if (auto* sim = mc->GetSimulate();
            sim != nullptr && sim->IsInSimulateMode() && sim->LocalReleaseForce(name))
            return true;
    }
    if (why != nullptr) *why = tr("当前没有可释放的运行时");
    return false;
}

std::map<std::string, std::string> EditorWindow::currentForceTexts()
{
    if (m_monitor != nullptr && m_monitor->Connected()) return m_monitor->ForceTexts();
    if (m_dbgMode == DbgMode::Remote && m_devicePage != nullptr) {
        std::map<std::string, std::string> out;
        const QJsonObject fm = m_devicePage->ForceMapJson();
        for (auto it = fm.constBegin(); it != fm.constEnd(); ++it)
            out[it.key().toStdString()] = it.value().toString().toStdString();
        return out;
    }
    if (m_dbg != nullptr && m_dbg->Active()) return m_dbg->ForceTexts();
    // 画布内嵌仿真：强制表在 simulate.* 里（F 标记 / 对话框 forced 判据共用）
    if (auto* mc = activeLdControl()) {
        if (auto* sim = mc->GetSimulate();
            sim != nullptr && sim->IsInSimulateMode())
            return sim->LocalForceTexts();
    }
    return {};
}

// 该变量当前是否被强制；forcedText 回带强制值文本（对话框"当前值"旁提示用）
bool EditorWindow::ldIsForced(const QString& name, QString* forcedTextOut) const
{
    // 非 const 通路：currentForceTexts() 会问运行时。这里只做只读查询，用
    // const_cast 复用同一实现（运行时侧读强制表本身是线程安全的）。
    auto* self = const_cast<EditorWindow*>(this);
    const auto fm = self->currentForceTexts();
    const auto it = fm.find(name.toStdString());
    if (it == fm.end()) {
        for (const auto& kv : fm)
            if (QString::fromStdString(kv.first).compare(name, Qt::CaseInsensitive) == 0) {
                if (forcedTextOut != nullptr) *forcedTextOut =
                    QString::fromStdString(kv.second);
                return true;
            }
        return false;
    }
    if (forcedTextOut != nullptr) *forcedTextOut = QString::fromStdString(it->second);
    return true;
}

// 三条"值"命令的启用态：进入运行态（在线/调试）才可用。
void EditorWindow::updateValueCmdState()
{
    const bool run = runtimeActive();
    if (m_actWriteVal != nullptr) m_actWriteVal->setEnabled(run);
    if (m_actForceVal != nullptr) m_actForceVal->setEnabled(run);
    if (m_actReleaseVal != nullptr) m_actReleaseVal->setEnabled(run);
    // 在线对照两条只在"当前页是 LD 且已有基线"时可点（别的语言没有这套外圈）
    MainControl* mc = activeLdControl();
    const bool hasBase = mc != nullptr && mc->HasOnlineBaseline();
    if (m_actAcceptOnline != nullptr) m_actAcceptOnline->setEnabled(hasBase);
    if (m_actRejectOnline != nullptr) m_actRejectOnline->setEnabled(hasBase);
}

void EditorWindow::applyOnlineDiffChoice(bool accept)
{
    MainControl* mc = activeLdControl();
    if (mc == nullptr) {
        statusBar()->showMessage(tr("当前页不是梯形图：在线对照的外圈只画在 LD 画布上"), 6000);
        return;
    }
    if (!mc->HasOnlineBaseline()) {
        statusBar()->showMessage(tr("还没有在线基线（先进监视再谈接受/回退）"), 6000);
        return;
    }
    if (accept) {
        mc->AcceptOnlineChanges();
        statusBar()->showMessage(tr("已把当前这版认作在线基线"), 5000);
        return;
    }
    if (!mc->RejectOnlineChanges()) {
        statusBar()->showMessage(tr("回退失败：基线装不回去"), 6000);
        return;
    }
    setDirty(true);
    statusBar()->showMessage(tr("已回退到进入监视时那一版（本地未下发的改动已丢弃）"), 6000);
}

void EditorWindow::applyDisplayRadix(int radix)
{
    ladderapp::SetDisplayRadix(radix);  // 只认 10/16/2，其余忽略
    QSettings s;
    s.setValue(QStringLiteral("ui/displayRadix"), ladderapp::DisplayRadix());
    if (m_dbg != nullptr) refreshDebugVars();  // 调试监视表
    // LD/ST 运行值芯片由监视页重新广播同一帧快照带出来
    if (m_monitor != nullptr) m_monitor->RefreshDisplay();
    if (m_devicePage != nullptr) m_devicePage->ApplyDisplayRadix();
    // 设备调试态：芯片/声明表/调试面板的值文本也要按新进制重排（缓存的原始快照
    // 还在，重新格式化一次即可，不必等下一帧轮询）
    if (m_dbgMode == DbgMode::Remote) onDeviceVarsSnapshot();
}

bool EditorWindow::recompileLdIr(bool dialogs)
{
    // LD 的 REAL 操作数要工程声明表才认得出实型变量（见 MakeLdVarTypes 的说明）；
    // 表在循环外算一次，所有 LD POU 共用。
    std::vector<std::pair<std::string, std::string>> ldDecls;
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(m_doc))
        ldDecls.push_back({n, t});
    std::vector<LdVarTypeEntry> ldTypeScratch;
    const LdVarTypeTable ldTypes = MakeLdVarTypes(ldDecls, ldTypeScratch);

    // 批BP：执行块（EXEC）的展开上下文 —— 与 BuildPou 那条路同一套（工程类型表 +
    // POU 目录 + 任务名），否则就是"同一段盒内代码在调试里编得过、保存后设备上不认"
    // 的两份走法。整批 FB 编译不便宜，所以**懒建**：只有真出现执行块的工程才付这份代价。
    std::unique_ptr<ladderapp::StTypeTable> execTypes;
    std::unique_ptr<FbBatch> execFb;
    std::vector<std::string> execTasks;
    const std::string execProjDir = ProjDirOf(m_filePath);
    auto ensureExecContext = [&]() -> bool {
        if (execFb != nullptr) return true;
        auto types = std::make_unique<ladderapp::StTypeTable>();
        QString incErr;
        std::vector<ladderapp::StError> terrs;
        if (!LoadProjectTypeTable(m_doc, execProjDir, *types, &incErr,
                                  &terrs)) {
            if (m_msgs != nullptr) {
                if (!incErr.isEmpty())
                    m_msgs->AddMessage(MessagePanel::Error,
                                       tr("工程类型表解析失败：%1").arg(incErr));
                for (const auto& e : terrs)
                    m_msgs->AddMessage(MessagePanel::Error,
                                       QString::fromStdString(e.message));
            }
            return false;
        }
        std::vector<const ladderapp::PouDoc*> fbs;
        for (const auto& p : m_doc.pous)
            if (p.kind != ladderapp::PouKind::Program) fbs.push_back(&p);
        execTypes = std::move(types);
        execFb = std::make_unique<FbBatch>(
            CompileFbBatch(fbs, execProjDir, execTypes.get(),
                           m_doc.ethercat.cycleUs, &ldDecls, &m_doc));
        execTasks = TaskNamesOf(m_doc);
        return true;
    };

    std::string err;
    std::vector<std::pair<size_t, ladderapp::IrProgram>> freshIr;
    for (size_t pouIdx = 0; pouIdx < m_doc.pous.size(); ++pouIdx) {
        auto& pou = m_doc.pous[pouIdx];
        if (pou.language != ladderapp::PouLanguage::Ld) continue;
        const QByteArray ladderBytes =
            QJsonDocument(JsonToQJsonObject(pou.ladder)).toJson(QJsonDocument::Compact);
        const QByteArray pouName = QByteArray::fromStdString(pou.name);
        char* irText = CompileLadderToIR(ladderBytes.constData(),
                                         m_doc.ethercat.cycleUs, pouName.constData(),
                                         &ldTypes);
        const QString pouNameQ = QString::fromStdString(pou.name);
        const QVector<LdDiagRow> diags = TakeLadderDiagnosticRows();
        if (irText == nullptr) {
            // 诊断逐条进消息面板，弹窗里也带上：以前这里只有一句"请检查空梯级"，
            // 真正的原因全在 stderr 里没人看得见
            QString detail;
            for (const LdDiagRow& d : diags) {
                const QString shown = LdDiagTextOf(d);
                detail += QStringLiteral("\n  · %1").arg(shown);
                if (m_msgs != nullptr)
                    m_msgs->AddMessage(MessagePanel::Error, shown, pouNameQ, 0,
                                       LdDiagElementOf(d));
            }
            if (detail.isEmpty())
                detail = tr("\n  · 空梯级或编辑未完成的元件");
            if (dialogs)
                ShowCritical(tr("保存失败"),
                             tr("梯形图 '%1' 编译 IR 失败：%2")
                                 .arg(pouNameQ, detail));
            return false;
        }
        for (const LdDiagRow& d : diags) {
            if (d.fatal) continue;
            if (m_msgs != nullptr)
                m_msgs->AddMessage(MessagePanel::Warning, LdDiagTextOf(d), pouNameQ, 0,
                                   LdDiagElementOf(d));
        }
        json irJson = json::parse(irText, nullptr, false);
        FreeString(irText);
        ladderapp::IrProgram ir;
        if (irJson.is_discarded() || !ladderapp::IrFromJson(irJson, ir, err)) {
            if (dialogs) {
                ShowCritical(tr("保存失败"),
                             tr("梯形图 '%1' IR 解析失败：%2")
                                 .arg(QString::fromStdString(pou.name),
                                      QString::fromStdString(err)));
            } else if (m_msgs != nullptr) {
                m_msgs->AddMessage(MessagePanel::Error,
                                   tr("梯形图 '%1' IR 解析失败：%2")
                                       .arg(pouNameQ,
                                            QString::fromStdString(err)));
            }
            return false;
        }
        // 批BP：**存盘前必须把执行块铺平**。设备装载期直接取 pou.ir.ops 执行、不重编，
        // 而它自己的链接目录只由工程里的具名 POU 构成 —— 描述 Op 或指向 __exec_ 的调用
        // 留到这份 IR 里，症状就是"编辑器里能跑、下到设备后这一盒静默不执行"。
        // 与 BuildPou 共用同一个展开入口（ExpandLdExecSnippets），不存在第二条走法。
        //
        // 批BR：归属表**随这份产物存盘**（IrProgram::opOwners）。调试折坐标读的必须
        // 是设备真正执行的那份 ops，而那张表只有和它们同下标才有意义 —— 铺体改变条数
        // 时 ExpandLdExecSnippets 会一并重算，所以存的就是设备吃的那份的表。
        std::vector<std::string> ldOwners;
        if (irJson.contains("opOwners") && irJson["opOwners"].is_array())
            for (const auto& o : irJson["opOwners"])
                ldOwners.push_back(o.is_string() ? o.get<std::string>() : std::string());
        if (irJson.contains("execSnippets") && irJson["execSnippets"].is_array() &&
            !irJson["execSnippets"].empty()) {
            if (!ensureExecContext()) return false;
            std::vector<std::string> execErrs;
            if (!ExpandLdExecSnippets(irJson, ir.ops, ldOwners, ldDecls, pou.vars,
                                      execTypes.get(), &execFb->catalog, &execTasks,
                                      &execErrs)) {
                QString detail;
                for (const auto& m : execErrs) {
                    const QString shown = QString::fromStdString(m);
                    detail += QStringLiteral("\n  · %1").arg(shown);
                    if (m_msgs != nullptr)
                        m_msgs->AddMessage(MessagePanel::Error, shown, pouNameQ, 0,
                                           QString());
                }
                if (dialogs)
                    ShowCritical(tr("保存失败"),
                                 tr("梯形图 '%1' 的执行块（EXEC）编译失败：%2")
                                     .arg(pouNameQ, detail));
                return false;
            }
        }
        // 长度对不上 = 产码侧自己没铺平（新加的 Op 忘了登记归属）：这份产物就没有表，
        // 调试映射会据此点名"没有归属表"，而不是拿短一截的表去折坐标
        if (ldOwners.size() == ir.ops.size()) ir.opOwners = std::move(ldOwners);
        else ir.opOwners.clear();
        freshIr.emplace_back(pouIdx, std::move(ir));
    }
    for (auto& [pouIdx, ir] : freshIr)
        m_doc.pous[pouIdx].ir = std::move(ir);

    // ---- LD 成员（动作/方法/转移/属性访问器）：保存期同口径编译 ----
    // 产物经 RewriteLdMemberIr 把宿主变量槽改成 __self_前缀，合成 FUNCTION 内联时
    // StLink 折回实例槽；成员 tab 的 ladder JSON 已由 syncEditorsToDoc 回写。
    for (ladderapp::PouDoc& owner : m_doc.pous) {
        // FUNCTION 没有子对象；INTERFACE 的方法写在源码体里、也没有画布成员
        if (owner.kind == ladderapp::PouKind::Function ||
            owner.kind == ladderapp::PouKind::Interface)
            continue;
        std::set<std::string> ownerVarNames;
        for (const auto& v : owner.vars) {
            std::string low;
            for (char ch : v.name)
                low += static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
            ownerVarNames.insert(low);
        }
        const auto compileOne = [&](const std::string& who,
                                    const nlohmann::json& ldJson,
                                    ladderapp::IrProgram* dst) -> bool {
            if (dst == nullptr) return false;
            const QByteArray bytes =
                QJsonDocument(JsonToQJsonObject(ldJson)).toJson(QJsonDocument::Compact);
            const QByteArray flat = QByteArray::fromStdString(
                who);   // 成员展平名（仅用于内部临时变量命名空间）
            char* irText = CompileLadderToIR(bytes.constData(),
                                             m_doc.ethercat.cycleUs, flat.constData(),
                                             &ldTypes);
            const QString whoQ = QString::fromStdString(who);
            const QVector<LdDiagRow> diags = TakeLadderDiagnosticRows();
            if (irText == nullptr) {
                QString detail;
                for (const LdDiagRow& d : diags) {
                    const QString shown = LdDiagTextOf(d);
                    detail += QStringLiteral("\n  · %1").arg(shown);
                    if (m_msgs != nullptr)
                        m_msgs->AddMessage(MessagePanel::Error, shown, whoQ, 0,
                                           LdDiagElementOf(d));
                }
                if (detail.isEmpty())
                    detail = tr("\n  · 空梯级或编辑未完成的元件");
                if (dialogs)
                    ShowCritical(tr("保存失败"),
                                 tr("梯形图 '%1' 编译 IR 失败：%2").arg(whoQ, detail));
                return false;
            }
            for (const LdDiagRow& d : diags) {
                if (d.fatal) continue;
                if (m_msgs != nullptr)
                    m_msgs->AddMessage(MessagePanel::Warning, LdDiagTextOf(d), whoQ, 0,
                                       LdDiagElementOf(d));
            }
            json irJson = json::parse(irText, nullptr, false);
            FreeString(irText);
            ladderapp::IrProgram ir;
            std::string err;
            if (irJson.is_discarded() || !ladderapp::IrFromJson(irJson, ir, err)) {
                if (m_msgs != nullptr)
                    m_msgs->AddMessage(MessagePanel::Error,
                                       tr("梯形图 '%1' IR 解析失败：%2")
                                           .arg(whoQ, QString::fromStdString(err)));
                return false;
            }
            RewriteLdMemberIr(&ir, ownerVarNames);
            *dst = std::move(ir);
            return true;
        };
        for (ladderapp::PouMemberDoc& mbr : owner.members) {
            const std::string flat0 =
                ladderapp::FlatMemberName(owner.name, mbr.name);
            if (mbr.kind != ladderapp::PouMemberKind::Property) {
                if (mbr.language == ladderapp::PouLanguage::Ld &&
                    !compileOne(flat0, mbr.ladder, &mbr.ir))
                    return false;
            } else {
                if (mbr.getter.present &&
                    mbr.getter.language == ladderapp::PouLanguage::Ld &&
                    !compileOne(flat0 + "_Get", mbr.getter.ladder, &mbr.getter.ir))
                    return false;
                if (mbr.setter.present &&
                    mbr.setter.language == ladderapp::PouLanguage::Ld &&
                    !compileOne(flat0 + "_Set", mbr.setter.ladder, &mbr.setter.ir))
                    return false;
            }
        }
    }
    return true;
}

bool EditorWindow::prepareOnlineDoc(bool forConnect)
{
    // 在线动作（连接/应用工程改动）前的收口：先把编辑器内容同步进文档。
    // 连接下载的是磁盘文件，脏了征询保存；应用改动换入的是内存副本，把 LD
    // 的 IR 重编一遍 —— IR 平时只有 doSave/F7 才重编，不补这一步换入的就是
    // "ladder 新、ir 旧"的文档。
    syncEditorsToDoc();
    if (forConnect) {
        if (m_dirty && !m_filePath.isEmpty()) {
            // quiet（--shot / --selftest）没有人按键：按默认按钮"保存"走下去。
            // 这里原来是裸的 QMessageBox::question，无人值守会整条挂在模态框上
            // （ShowCritical 有 quiet 分支，这个框漏了）。
            const QMessageBox::StandardButton r = sQuiet_
                ? QMessageBox::Save
                : QMessageBox::question(
                      this, tr("在线监控"),
                      tr("工程有未保存的修改。\n\n在线监控下载的是磁盘上的工程文件，未保存的改动"
                         "不会生效。现在保存吗？"),
                      QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel,
                      QMessageBox::Save);
            if (r == QMessageBox::Cancel) return false;
            if (r == QMessageBox::Save && !doSave(m_filePath)) return false;
        }
    } else if (!recompileLdIr(false)) {
        if (m_msgs != nullptr)
            m_msgs->AddMessage(MessagePanel::Error,
                               tr("在线修改中止：梯形图有编译不过的改动（见上方诊断），"
                                  "正在运行的程序原样继续。"));
        return false;
    }
    syncMonitor();
    return true;
}

bool EditorWindow::doSave(const QString& path)
{
    syncEditorsToDoc();
    std::string err;
    if (!recompileLdIr(true)) return false;

    if (!m_projectPassword.isEmpty()) {
        const std::string plain = m_doc.SaveToString(&err);
        std::string encrypted;
        if ((plain.empty() && !err.empty()) ||
            !ladderapp::EncryptProjectText(plain, m_projectPassword.toStdString(),
                                           encrypted, err)) {
            ShowCritical(tr("保存失败"),
                         tr("加密工程文件失败：\n%1").arg(QString::fromStdString(err)));
            return false;
        }
        QFile outFile(path);
        if (!outFile.open(QIODevice::WriteOnly | QIODevice::Truncate) ||
            outFile.write(encrypted.data(), static_cast<qint64>(encrypted.size())) !=
                static_cast<qint64>(encrypted.size())) {
            ShowCritical(tr("保存失败"),
                         tr("写入加密工程文件失败：\n%1").arg(path));
            return false;
        }
    } else if (!m_doc.SaveToFile(path.toUtf8().constData(), err)) {
        ShowCritical(tr("保存失败"),
                     tr("写入工程文件失败：\n%1").arg(QString::fromStdString(err)));
        return false;
    }

    m_filePath = path;
    addRecentProject(path);
    setDirty(false);
    updateTitleBar();
    m_explorer->Rebuild(m_doc);
    syncMonitor();
#ifdef LADDER_ENABLE_AI
    if (m_aiHost != nullptr) {
        m_aiHost->setProjectDir(QFileInfo(path).absolutePath());
    }
#endif
    statusBar()->showMessage(tr("已保存 %1").arg(QDir::toNativeSeparators(path)), 5000);
    return true;
}

bool EditorWindow::saveProject()
{
    if (m_filePath.isEmpty())
        return saveProjectAs();
    return doSave(m_filePath);
}

bool EditorWindow::saveProjectSnapshot(const QString& path)
{
    syncConfigTabs();     // 配置页签里的未落笔编辑（保持变量/运动组态等）
    syncEditorsToDoc();
    // LD 重编失败不中止：重编只刷新 PouDoc::ir，与"结构/组态往返"无关；无人值守
    // 的探针跑到最后时，演示工程里往往已被前面的探针留了空梯级，不该因此存不下。
    (void)recompileLdIr(false);
    std::string err;
    if (!m_doc.SaveToFile(path.toUtf8().constData(), err)) {
        std::fprintf(stderr, "saveProjectSnapshot: %s\n", err.c_str());
        return false;
    }
    return true;
}

bool EditorWindow::saveProjectAs()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("另存为"), m_filePath, tr("Ladder 工程文件 (*.ldproj)"));
    if (path.isEmpty())
        return false;
    return doSave(path);
}

//-----------------------------------------------------------------------------
// Export the current graphic page (full canvas) as PNG or PDF.
//
// The data path is separate from "picking a file": exportLadderTo is the pure
// save-to-disk (self-tests/fixtures/scripts call it directly), while the menu
// entry only asks for the file name. Full canvas, not viewport: the LD canvas
// widget is content-sized (it grows to the content inside the QScrollArea), so
// grab() yields the whole ladder; SFC/FBD are QGraphicsViews, where the full
// picture comes from RenderFullCanvas() rendering the scene (background and
// grid included). PDF/print share one pagination recipe (PaintGraphPages;
// modes live in Options -> Editor -> "打印分幅" / Print pagination - don't write it twice).
//-----------------------------------------------------------------------------

// Pagination painter (print and PDF export share this one recipe; the
// algorithm lives in PrintPaginate.h):
//   - Shrink (default) = scale to page width, continue vertically - a
//     pixel-for-pixel replica of the historic behaviour;
//   - Poster = 1:1 at a 96dpi base, tiled in both directions (optional avoidCut);
//   - markConnections = red page-edge marks where a cut crosses content.
// QPrinter and QPdfWriter are both QPagedPaintDevice; the resolution comes
// from the caller (resolution() lives on the two subclasses, not on the base).
// Returns the number of pages used.
static int PaintGraphPages(QPainter& p, QPagedPaintDevice& dev, const QPixmap& pm,
                           int resolution,
                           const QVector<QRect>* keepOut = nullptr)
{
    const QRect page = dev.pageLayout().paintRectPixels(resolution);
    // The three switch keys match OptionsDialog (print/*); both sites must
    // share the defaults: Shrink + both off = the historic output recipe
    const QSettings s;
    ladderapp::GraphPrintOptions opt;
    opt.fit = s.value(QStringLiteral("print/fitMethod"),
                      int(ladderapp::PrintFit::Shrink)).toInt() ==
                      int(ladderapp::PrintFit::Poster)
                  ? ladderapp::PrintFit::Poster
                  : ladderapp::PrintFit::Shrink;
    opt.avoidCut =
        s.value(QStringLiteral("print/avoidElementsCut"), false).toBool();
    // Enablement chain as in the options page (CODESYS hangs markConnections
    // below avoidCut; our Shrink mode cuts content by nature, so it stays open):
    // when the chain is not satisfied the stored tick does not take effect
    const bool markAllowed =
        opt.fit == ladderapp::PrintFit::Shrink ||
        (opt.fit == ladderapp::PrintFit::Poster && opt.avoidCut);
    opt.markConnections =
        markAllowed &&
        s.value(QStringLiteral("print/markConnections"), false).toBool();

    qreal scale = 1.0;
    const QVector<ladderapp::GraphPrintSlice> slices = ladderapp::PaginateGraph(
        pm.size(), page.size(), opt, resolution, pm.toImage(), &scale, keepOut);
    if(slices.isEmpty()) return 0;

    for(int i = 0; i < slices.size(); ++i) {
        if(i > 0) dev.newPage();
        const ladderapp::GraphPrintSlice& sl = slices[i];
        // Shrink takes the full page width (pixel-identical to the historic
        // output); Poster uses the 1:1 scale
        const int destW = opt.fit == ladderapp::PrintFit::Shrink
                              ? page.width()
                              : qRound(sl.w * scale);
        const QRect dest(0, 0, destW, qRound(sl.h * scale));
        p.drawPixmap(dest, pm, QRect(sl.x, sl.y, sl.w, sl.h));
        if(!opt.markConnections) continue;
        // Connection marks: where a cut crosses content, both neighbouring
        // pages get a red triangle pointing to the other page (the left/top
        // marks derive from the neighbour's cutContentRight/Bottom - both sides
        // of one cut are marked). Size ~1mm (scales with the output dpi); the
        // colour is theme-independent: the mark belongs to the printed sheet.
        const int m = qMax(8, resolution / 24);
        const int cx = dest.center().x();
        const int cy = dest.center().y();
        p.setPen(Qt::NoPen);
        p.setBrush(QColor(200, 40, 40));
        const auto tri = [&p](const QPoint& a, const QPoint& b, const QPoint& c) {
            QPolygon poly;
            poly << a << b << c;
            p.drawPolygon(poly);
        };
        if(sl.cutContentRight && sl.rightNeighbor)   // right edge, apex to the right
            tri({dest.right() - m, cy - m / 2}, {dest.right() - m, cy + m / 2},
                {dest.right(), cy});
        if(sl.col > 0 && slices[i - 1].cutContentRight)   // left edge, apex to the left
            tri({dest.left() + m, cy - m / 2}, {dest.left() + m, cy + m / 2},
                {dest.left(), cy});
        if(sl.cutContentBottom && sl.bottomNeighbor)   // bottom edge, apex down
            tri({cx - m / 2, dest.bottom() - m}, {cx + m / 2, dest.bottom() - m},
                {cx, dest.bottom()});
        if(sl.row > 0 && slices[i - sl.cols].cutContentBottom)   // top edge, apex up
            tri({cx - m / 2, dest.top() + m}, {cx + m / 2, dest.top() + m},
                {cx, dest.top()});
    }
    return slices.size();
}

//-----------------------------------------------------------------------------
// Full-canvas render of the current graphic page: SFC / FBD whole scene, else
// the LD canvas grab. Export and print share this one page-type dispatch (do
// not write another "what is the current page" check on either side). Text
// pages (ST/declarations/config) and empty diagrams return a null pixmap, with
// a human-readable reason filled into why - both callers turn it straight into
// a status-bar / dialog message.
//-----------------------------------------------------------------------------
QPixmap EditorWindow::currentGraphPixmap(QString* why, QVector<QRect>* keepOut) const
{
    auto empty = [why](const QString& s) {
        if (why != nullptr) *why = s;
        return QPixmap();
    };
    if (keepOut != nullptr) keepOut->clear();   // LD 页留空 = 分幅退回像素探针
    if (SfcEditor* sfc = activeSfcEditor()) {          // SFC page
        const QPixmap pm = sfc->RenderFullCanvas(keepOut);
        return pm.isNull() ? empty(tr("SFC 图是空的：没有可导出的内容。")) : pm;
    }
    if (FbdEditor* fbd = activeFbdEditor()) {          // FBD page
        const QPixmap pm = fbd->RenderFullCanvas(keepOut);
        return pm.isNull() ? empty(tr("FBD 图是空的：没有可导出的内容。")) : pm;
    }
    if (CfcEditor* cfc = activeCfcEditor()) {          // CFC page
        const QPixmap pm = cfc->RenderFullCanvas(keepOut);
        return pm.isNull() ? empty(tr("CFC 图是空的：没有可导出的内容。")) : pm;
    }
    if (MainControl* mc = activeLdControl()) {         // LD page
        DrawWidget* canvas = ladderCanvasOf(mc);
        const QPixmap pm = canvas != nullptr ? canvas->grab() : QPixmap();
        // 打印分幅的坐标避让：元件/走线/表头文字框从画布同一份几何导出
        //（内容坐标 × 缩放 = 视口逻辑像素 × DPR = 导出位图像素）。grab() 已
        // 触发过一趟绘制，登记表是这一幅图的。
        if (keepOut != nullptr && canvas != nullptr && !pm.isNull()) {
            const qreal dpr = pm.devicePixelRatio();
            for (const QRect& r : canvas->ContentKeepOutRects()) {
                const QRect v = canvas->ToWidget(r);
                keepOut->append(
                    QRect(qRound(v.left() * dpr), qRound(v.top() * dpr),
                          qRound(v.width() * dpr), qRound(v.height() * dpr))
                        .adjusted(-1, -1, 1, 1));
            }
        }
        return pm.isNull() ? empty(tr("画布渲染失败（拿不到整幅图）。")) : pm;
    }
    return empty(tr("当前页没有可导出的图形（梯形图/功能块图/SFC/CFC）：先切到图形页再试。"));
}

bool EditorWindow::exportLadderTo(const QString& path, QString* why)
{
    auto say = [why](const QString& s) {
        if (why != nullptr) *why = s;
    };
    if (path.isEmpty()) {
        say(tr("没有给文件名。"));
        return false;
    }
    QVector<QRect> keepOut;
    const QPixmap pm = currentGraphPixmap(why, &keepOut);
    if (pm.isNull()) {
        // currentGraphPixmap fills why for every failure shape; the guard is
        // just for callers that passed no why (the API allows nullptr).
        if (why != nullptr && why->isEmpty())
            say(tr("画布渲染失败（拿不到整幅图）。"));
        return false;
    }
    if (path.endsWith(QStringLiteral(".pdf"), Qt::CaseInsensitive)) {
        QPdfWriter w(path);
        w.setPageSize(QPageSize(QPageSize::A4));
        w.setPageOrientation(QPageLayout::Landscape);
        w.setResolution(300);
        w.setTitle(QFileInfo(path).completeBaseName());
        QPainter p(&w);
        if (!p.isActive()) {
            say(tr("打不开 PDF 写入器：%1").arg(path));
            return false;
        }
        // Same pagination recipe as printLadder (Options -> Editor ->
        // "打印分幅" / Print pagination: Shrink by default, Poster/avoidCut/
        // connection marks optional)
        PaintGraphPages(p, w, pm, w.resolution(), &keepOut);
        p.end();
        return true;
    }
    if (!pm.save(path)) {
        say(tr("写文件失败：%1").arg(path));
        return false;
    }
    return true;
}

//-----------------------------------------------------------------------------
// Print the current graphic page: same data path as exportLadderTo (the full
// canvas from currentGraphPixmap), with the sink being a QPrinter - scaled to
// the page width, paged vertically (each page draws one slice of the source).
// CODESYS prints through its report system; this is the lightweight take:
// print the current graphic page as one full picture.
//-----------------------------------------------------------------------------
void EditorWindow::printLadder()
{
    QString gwhy;
    QVector<QRect> keepOut;
    const QPixmap pm = currentGraphPixmap(&gwhy, &keepOut);
    if (pm.isNull()) {
        statusBar()->showMessage(gwhy, 6000);
        return;
    }
    QPrinter printer(QPrinter::HighResolution);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageOrientation(QPageLayout::Portrait);
    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle(tr("打印当前图形页"));
    if (dlg.exec() != QDialog::Accepted) return;
    QPainter p(&printer);
    if (!p.isActive()) {
        QMessageBox::warning(this, tr("打印当前图形页"), tr("打不开打印机。"));
        return;
    }
    // Shared with PDF export (PaintGraphPages; the switches: Options -> Editor -> "打印分幅" / Print pagination)
    const int pages = PaintGraphPages(p, printer, pm, printer.resolution(), &keepOut);
    p.end();
    statusBar()->showMessage(tr("已发送到打印机（%1 页）").arg(pages), 8000);
}

// CFC 逐页打印（P6）：每张 CFC 页出一张纸，页名当标题，跨页网标带"→ 页 N"续接标记。
// 没有页的旧 CFC 图回退到整幅打印（与 printLadder 同路）。
void EditorWindow::printCfcPages()
{
    CfcEditor* cfc = activeCfcEditor();
    if (cfc == nullptr) {
        statusBar()->showMessage(tr("先切到一个 CFC POU 页签。"), 6000);
        return;
    }
    const std::vector<long> pages = cfc->PageIds();
    if (pages.empty()) { printLadder(); return; }   // 无页：整幅打印

    std::vector<QPixmap> pms;
    pms.reserve(pages.size());
    for (long pid : pages) {
        QPixmap pm = cfc->RenderPage(pid);
        if (!pm.isNull()) pms.push_back(pm);
    }
    if (pms.empty()) {
        statusBar()->showMessage(tr("CFC 各页都是空的：没有可打印的内容。"), 6000);
        return;
    }
    QPrinter printer(QPrinter::HighResolution);
    printer.setPageSize(QPageSize(QPageSize::A4));
    printer.setPageOrientation(QPageLayout::Landscape);
    QPrintDialog dlg(&printer, this);
    dlg.setWindowTitle(tr("打印 CFC 各页"));
    if (dlg.exec() != QDialog::Accepted) return;
    QPainter p(&printer);
    if (!p.isActive()) {
        QMessageBox::warning(this, tr("打印 CFC 各页"), tr("打不开打印机。"));
        return;
    }
    const QRectF area = printer.pageRect(QPrinter::DevicePixel);
    for (size_t i = 0; i < pms.size(); ++i) {
        if (i > 0) printer.newPage();
        const QSizeF sz = pms[i].size().scaled(area.size().toSize(), Qt::KeepAspectRatio);
        const QRectF dst(area.x() + (area.width() - sz.width()) / 2.0,
                         area.y() + (area.height() - sz.height()) / 2.0, sz.width(), sz.height());
        p.drawPixmap(dst, pms[i], QRectF(pms[i].rect()));
    }
    p.end();
    statusBar()->showMessage(tr("已发送到打印机（%1 页）").arg(pms.size()), 8000);
}

void EditorWindow::exportLadderImage(){
    const QString dir = m_filePath.isEmpty()
                            ? QDir::homePath()
                            : QFileInfo(m_filePath).absolutePath();
    const QString base = m_filePath.isEmpty()
                             ? QStringLiteral("ladder")
                             : QFileInfo(m_filePath).completeBaseName();
    const QString path = QFileDialog::getSaveFileName(
        this, tr("导出当前图形页"),
        QDir(dir).filePath(base + QStringLiteral(".png")),
        tr("PNG 图片 (*.png);;PDF 文档 (*.pdf)"));
    if (path.isEmpty()) return;
    QString why;
    if (!exportLadderTo(path, &why)) {
        QMessageBox::warning(this, tr("导出当前图形页"), why);
        return;
    }
    const QFileInfo fi(path);
    m_msgs->AddMessage(MessagePanel::Info,
                       tr("已导出当前图形页：%1（%2 KB）")
                           .arg(fi.fileName())
                           .arg(qMax<qint64>(1, fi.size() / 1024)));
    statusBar()->showMessage(tr("已导出 %1").arg(fi.fileName()), 8000);
}

// ---- IEC 61131-10（PLCopen TC6）交换 ----
// 导出用"磁盘上的工程"：先保存再从 .ldproj 读。内存态到 ProjectDoc 的收集
// 与保存期 LD 重编是保存路径专属的，绕开它们导出的内容可能与磁盘不一致。
void EditorWindow::exportPlcOpenXml()
{
    if (m_dirty) {
        if (m_filePath.isEmpty() ? !saveProjectAs() : !doSave(m_filePath))
            return;
    }
    if (m_filePath.isEmpty()) {
        QMessageBox::warning(this, tr("导出 PLCopen XML"), tr("工程尚未保存，请先保存工程。"));
        return;
    }
    const QFileInfo fi(m_filePath);
    const QString path = QFileDialog::getSaveFileName(
        this, tr("导出 PLCopen XML"), fi.dir().filePath(fi.completeBaseName() + ".xml"),
        tr("PLCopen XML (*.xml)"));
    if (path.isEmpty())
        return;
    ladderapp::ProjectDoc doc;
    std::string err;
    if (!ladderapp::ProjectDoc::LoadFromFile(m_filePath.toStdString(), doc, err)) {
        QMessageBox::critical(this, tr("导出 PLCopen XML"),
                              tr("读工程失败：%1").arg(QString::fromStdString(err)));
        return;
    }
    ladderapp::PlcOpenResult res;
    if (!ExportPlcOpenXmlFile(doc, fi.completeBaseName().toStdString(),
                              path.toStdString(), res, err)) {
        QMessageBox::critical(this, tr("导出 PLCopen XML"),
                              tr("导出失败：%1").arg(QString::fromStdString(err)));
        return;
    }
    const QString msg = res.warnings.empty()
                            ? tr("已导出：%1").arg(path)
                            : tr("已导出（有 %1 项跳过）：\n%2")
                                  .arg(res.warnings.size())
                                  .arg(QString::fromStdString(
                                      [&] {
                                          std::string s;
                                          for (const auto& w : res.warnings) {
                                              if (!s.empty()) s += "\n";
                                              s += w;
                                          }
                                          return s;
                                      }()));
    QMessageBox::information(this, tr("导出 PLCopen XML"), msg);
}

void EditorWindow::importPlcOpenXml()
{
    if (!confirmDiscard())
        return;
    const QString path = QFileDialog::getOpenFileName(
        this, tr("导入 PLCopen XML"), QString(), tr("PLCopen XML (*.xml)"));
    if (path.isEmpty())
        return;
    ladderapp::ProjectDoc doc;
    ladderapp::PlcOpenResult res;
    std::string err;
    if (!ImportPlcOpenXmlFile(path.toStdString(), doc, res, err)) {
        QMessageBox::critical(this, tr("导入 PLCopen XML"),
                              tr("导入失败：%1").arg(QString::fromStdString(err)));
        return;
    }
    // 落成 .ldproj 再走完整装载路径：页签/变量表/类型表按工程装载重建，
    // 直接改 m_doc 会留下半套旧 UI。
    const QString ldproj = QFileDialog::getSaveFileName(
        this, tr("导入结果另存为工程"), QString(), tr("Ladder 工程文件 (*.ldproj)"));
    if (ldproj.isEmpty())
        return;
    if (!doc.SaveToFile(ldproj.toStdString(), err)) {
        QMessageBox::critical(this, tr("导入 PLCopen XML"),
                              tr("写工程失败：%1").arg(QString::fromStdString(err)));
        return;
    }
    if (!loadProjectFile(ldproj))
        return;
    if (!res.warnings.empty()) {
        std::string s;
        for (const auto& w : res.warnings) {
            if (!s.empty()) s += "\n";
            s += w;
        }
        QMessageBox::warning(this, tr("导入 PLCopen XML"),
                             tr("导入完成（有 %1 项提示）：\n%2")
                                 .arg(res.warnings.size())
                                 .arg(QString::fromStdString(s)));
    }
}

bool EditorWindow::confirmDiscard()
{
    // 关闭/切换前先强制采样一次梯形图快照，消除 500ms 轮询窗口期内刚改完就关闭导致不提示保存的漏口
    pollLadder();
    if (!m_dirty)
        return true;
    if (sQuiet_)   // 自动化/截图：不弹模态，按"不保存"处理
        return true;
    const auto r = QMessageBox::question(
        this, tr("保存确认"), tr("当前工程已修改，是否保存？"),
        QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel);
    if (r == QMessageBox::Cancel)
        return false;
    if (r == QMessageBox::Yes) {
        if (saveProject())
            return true;
        // 保存未完成（另存为被取消 / 写盘失败）：留在窗口并给出可见反馈，
        // 否则用户看到的是"点了关闭毫无反应"
        ShowCritical(tr("未保存"), tr("工程未保存完成，关闭操作已取消。"));
        return false;
    }
    return true;
}

void EditorWindow::closeEvent(QCloseEvent* event)
{
    if (m_hostCloseVeto && m_hostCloseVeto()) {
        event->ignore();
        return;
    }
    if (!m_skipClosePrompt && !confirmDiscard()) {
        event->ignore();
        return;
    }
#ifdef LADDER_ENABLE_AI
    if (m_aiHost != nullptr) {
        m_aiHost->setHostToolEngine(nullptr);
        m_aiHost->shutdown();
    }
#endif
    saveWindowLayout();   // 停靠/工具条排布：不存的话每次启动都回到默认（CODESYS 会记住）
    stopVirtualPlc(/*waitSync=*/true);  // 窗口关闭时短超时同步回收子进程，避免残留孤儿进程
    if (!m_ladderReleased) {
        m_ladderReleased = true;
        m_pollTimer.stop();
        for (const auto& [name, tab] : m_pouTabs) {
            (void)name;
            if (tab.lang == ladderapp::PouLanguage::Ld) {
                if (auto* mc = qobject_cast<MainControl*>(tab.editor))
                    mc->Release();
            }
        }
    }
    emit hostCloseRequested();
    event->accept();
}

//-----------------------------------------------------------------------------
// POU 管理（新建/删除/重命名/全局变量）
//-----------------------------------------------------------------------------
void EditorWindow::addPou()
{
    addPouInFolder(QString());
}

void EditorWindow::addPouInFolder(const QString& folder)
{
    NewPouDialog dlg(this);
    if (!folder.isEmpty())
        dlg.SetFolderHint(folder);   // 让用户看见这一个落在哪个分组里
    if (MDialog::Exec(&dlg) != QDialog::Accepted)
        return;
    ladderapp::PouDoc pou = dlg.Result();
    if (m_doc.FindPou(pou.name) != nullptr) {
        QMessageBox::warning(this, tr("新建 POU"),
                             tr("POU 名 '%1' 已被使用。")
                                 .arg(QString::fromStdString(pou.name)));
        return;
    }
    // 分组只写到 group：POU 名仍全局唯一，引用不带前缀（同 CODESYS 的文件夹）
    pou.group = folder.toStdString();
    ladderapp::EnsureFolderPath(m_doc.pouFolders, pou.group);
    m_doc.pous.push_back(std::move(pou));
    m_explorer->Rebuild(m_doc);
    if (m_tasksW != nullptr)
        m_tasksW->SetPrograms(m_doc.pous);   // 任务页签"可添加程序"同步
    openPouTab(QString::fromStdString(m_doc.pous.back().name));
    setDirty(true);
}

//-----------------------------------------------------------------------------
// POU 分组（文件夹）
//   · 数据只有两处：ProjectDoc::pouFolders（台账，含空文件夹与建立顺序）与
//     PouDoc::group（归属路径）。两者必须一起改 —— 只改一处要么树里多出个空壳、
//     要么 POU 掉回根目录。
//   · 路径工具（拆分/拼接/校验/前缀补全）在 common，编辑器与装载期同一套规则。
//-----------------------------------------------------------------------------
namespace {

// 同层重名检查：只比"文件夹 vs 文件夹" —— 同一层不能有两个同名文件夹（路径就是
// 文件夹的身份，重了以后"移动到分组"菜单里两条一模一样）。
// 与 POU 同名**不拦**：POU 名与文件夹路径是两套命名空间（POU 名全局唯一、引用不
// 带前缀），树上靠图标区分。实测里"POU 叫 Motion，想建一个 Motion 分组"是最常见
// 的用法，拦它只会逼用户改名。
// selfPath = 正在改名/移动的那个文件夹（自己与自己的子孙不算冲突）
bool FolderNameTaken(const ladderapp::ProjectDoc& doc, const std::string& parent,
                     const std::string& leaf, const std::string& selfPath)
{
    const std::string selfPrefix = selfPath.empty() ? std::string() : selfPath + "/";
    for (const std::string& f : ladderapp::AllFolderPaths(doc)) {
        if (f == selfPath || (!selfPrefix.empty() && f.rfind(selfPrefix, 0) == 0))
            continue;
        const std::vector<std::string> parts = ladderapp::SplitGroupPath(f);
        if (parts.empty()) continue;
        const std::string parentOf = ladderapp::JoinGroupPath(
            std::vector<std::string>(parts.begin(), parts.end() - 1));
        if (parentOf == parent && parts.back() == leaf) return true;
    }
    return false;
}

}  // namespace

void EditorWindow::addPouFolder(const QString& parent)
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("新建文件夹"), tr("文件夹名："),
                                               QLineEdit::Normal,
                                               tr("新建文件夹"), &ok)
                             .trimmed();
    if (!ok || name.isEmpty()) return;
    const std::string parentPath = parent.toStdString();
    const std::string path = ladderapp::JoinGroupPath(
        parentPath.empty()
            ? std::vector<std::string>{name.toStdString()}
            : std::vector<std::string>{parentPath, name.toStdString()});
    std::string why;
    if (!ladderapp::GroupPathValid(path, &why)) {
        QMessageBox::warning(this, tr("新建文件夹"),
                             tr("文件夹名不可用：%1").arg(QString::fromStdString(why)));
        return;
    }
    if (FolderNameTaken(m_doc, parentPath, name.toStdString(), std::string())) {
        QMessageBox::warning(
            this, tr("新建文件夹"),
            tr("同一层里已经有文件夹 '%1' 了。同名文件夹会分不清（\"移动到分组\"菜单里"
               "会列出两条一样的路径），换个名字，或先把已有那个用起来。")
                .arg(QString::fromStdString(path)));
        return;
    }
    ladderapp::EnsureFolderPath(m_doc.pouFolders, path);
    setDirty(true);
    m_explorer->Rebuild(m_doc);
    m_explorer->RevealFolder(QString::fromStdString(path));
}

void EditorWindow::renamePouFolder(const QString& path)
{
    const QString cur = path;
    if (cur.isEmpty()) return;
    const std::vector<std::string> parts = ladderapp::SplitGroupPath(cur.toStdString());
    if (parts.empty()) return;
    const std::string parentPath = ladderapp::JoinGroupPath(
        std::vector<std::string>(parts.begin(), parts.end() - 1));
    bool ok = false;
    const QString name = QInputDialog::getText(
                             this, tr("重命名文件夹"), tr("新名称："), QLineEdit::Normal,
                             QString::fromStdString(parts.back()), &ok)
                             .trimmed();
    if (!ok || name.isEmpty() || name == QString::fromStdString(parts.back())) return;
    const std::string newLeaf = name.toStdString();
    const std::string newPath = ladderapp::JoinGroupPath(
        parentPath.empty() ? std::vector<std::string>{newLeaf}
                           : std::vector<std::string>{parentPath, newLeaf});
    std::string why;
    if (!ladderapp::GroupPathValid(newPath, &why)) {
        QMessageBox::warning(this, tr("重命名文件夹"),
                             tr("名称不可用：%1").arg(QString::fromStdString(why)));
        return;
    }
    if (FolderNameTaken(m_doc, parentPath, newLeaf, cur.toStdString())) {
        QMessageBox::warning(
            this, tr("重命名文件夹"),
            tr("同一层里已经有文件夹 '%1' 了。").arg(QString::fromStdString(newPath)));
        return;
    }
    const std::string oldPath = cur.toStdString();
    const std::string oldPrefix = oldPath + "/";
    // 台账 + 归属 + 子孙路径一起搬（改一半会让子树掉回根目录）
    for (auto& f : m_doc.pouFolders) {
        if (f == oldPath) f = newPath;
        else if (f.rfind(oldPrefix, 0) == 0) f = newPath + f.substr(oldPath.size());
    }
    for (auto& p : m_doc.pous) {
        if (p.group == oldPath) p.group = newPath;
        else if (p.group.rfind(oldPrefix, 0) == 0)
            p.group = newPath + p.group.substr(oldPath.size());
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
    m_explorer->RevealFolder(QString::fromStdString(newPath));
}

void EditorWindow::deletePouFolder(const QString& path)
{
    if (path.isEmpty()) return;
    const std::string target = path.toStdString();
    const std::string prefix = target + "/";
    std::vector<std::string> inside;   // 文件夹内（含子孙）的 POU
    for (const auto& p : m_doc.pous)
        if (p.group == target || p.group.rfind(prefix, 0) == 0) inside.push_back(p.name);
    int subCount = 0;
    for (const std::string& f : ladderapp::AllFolderPaths(m_doc))
        if (f.rfind(prefix, 0) == 0) ++subCount;

    bool removePous = false;
    if (inside.empty()) {
        const auto r = QMessageBox::question(
            this, tr("删除文件夹"),
            tr("删除文件夹 '%1'%2？").arg(path, subCount == 0
                                                    ? QString()
                                                    : tr("（含 %1 个子文件夹）").arg(subCount)),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r != QMessageBox::Yes) return;
    } else {
        // 有 POU 就必须问清楚：默认动作是"保留 POU"（删文件夹不该顺手删代码）
        QMessageBox box(QMessageBox::Question, tr("删除文件夹"),
                        tr("文件夹 '%1' 里有 %2 个 POU%3。要一并删除它们吗？")
                            .arg(path)
                            .arg(int(inside.size()))
                            .arg(subCount == 0
                                     ? QString()
                                     : tr("（含 %1 个子文件夹）").arg(subCount)),
                        QMessageBox::NoButton, this);
        QPushButton* keepBtn = box.addButton(tr("保留 POU（移到上一层，子文件夹一并删除）"),
                                             QMessageBox::AcceptRole);
        QPushButton* delBtn =
            box.addButton(tr("连同 POU 一起删除"), QMessageBox::DestructiveRole);
        box.addButton(tr("取消"), QMessageBox::RejectRole);
        box.setDefaultButton(keepBtn);
        MDialog::Exec(&box);
        if (box.clickedButton() == keepBtn) removePous = false;
        else if (box.clickedButton() == delBtn) removePous = true;
        else return;   // 取消
    }

    if (removePous) {
        for (const std::string& name : inside) {
            closePouTab(QString::fromStdString(name), true);
            for (auto& t : m_doc.tasks) {
                t.pous.erase(std::remove(t.pous.begin(), t.pous.end(), name),
                             t.pous.end());
            }
        }
        m_doc.pous.erase(std::remove_if(m_doc.pous.begin(), m_doc.pous.end(),
                                        [&](const ladderapp::PouDoc& p) {
                                            return std::find(inside.begin(), inside.end(),
                                                             p.name) != inside.end();
                                        }),
                         m_doc.pous.end());
        if (m_tasksW != nullptr) {
            m_tasksW->SetPrograms(m_doc.pous);
            m_tasksW->Reload(m_doc.tasks);
        }
    } else {
        // 保留 POU：一律移到被删文件夹的上一层（子树结构不保留 —— 子树里的文件夹
        // 本身也在被删之列，留一半的层级会让人以为删除没生效）
        const std::vector<std::string> parts = ladderapp::SplitGroupPath(target);
        const std::string parentPath = ladderapp::JoinGroupPath(
            std::vector<std::string>(parts.begin(), parts.end() - 1));
        for (auto& p : m_doc.pous) {
            if (p.group == target || p.group.rfind(prefix, 0) == 0)
                p.group = parentPath;
        }
    }
    // 台账里删掉自己与全部子孙（子孙路径在台账里未必单独登记过，前缀判定一次覆盖）
    m_doc.pouFolders.erase(
        std::remove_if(m_doc.pouFolders.begin(), m_doc.pouFolders.end(),
                       [&](const std::string& f) {
                           return f == target || f.rfind(prefix, 0) == 0;
                       }),
        m_doc.pouFolders.end());
    setDirty(true);
    m_explorer->Rebuild(m_doc);
}

void EditorWindow::movePouToFolder(const QString& pou, const QString& folder)
{
    ladderapp::PouDoc* p = m_doc.FindPou(pou.toStdString());
    if (p == nullptr) return;
    const std::string target = folder.toStdString();
    if (p->group == target) return;
    if (!target.empty()) {
        std::string why;
        if (!ladderapp::GroupPathValid(target, &why)) {
            QMessageBox::warning(this, tr("移动 POU"),
                                 tr("目标分组不可用：%1").arg(QString::fromStdString(why)));
            return;
        }
        ladderapp::EnsureFolderPath(m_doc.pouFolders, target);
    }
    p->group = target;
    setDirty(true);
    m_explorer->Rebuild(m_doc);
    m_explorer->RevealPou(pou);
}

void EditorWindow::movePouFolder(const QString& folder, const QString& target)
{
    const std::string from = folder.toStdString();
    const std::string to = target.toStdString();
    if (from.empty() || from == to) return;
    if (!to.empty() && to.rfind(from + "/", 0) == 0) {
        QMessageBox::warning(this, tr("移动文件夹"),
                             tr("不能把文件夹 '%1' 移动到它自己的子文件夹里。").arg(folder));
        return;
    }
    const std::vector<std::string> parts = ladderapp::SplitGroupPath(from);
    if (parts.empty()) return;
    const std::string newPath = ladderapp::JoinGroupPath(
        to.empty() ? std::vector<std::string>{parts.back()}
                   : std::vector<std::string>{to, parts.back()});
    if (FolderNameTaken(m_doc, to, parts.back(), from)) {
        QMessageBox::warning(this, tr("移动文件夹"),
                             tr("目标位置已经有文件夹 '%1' 了。")
                                 .arg(QString::fromStdString(newPath)));
        return;
    }
    const std::string fromPrefix = from + "/";
    for (auto& f : m_doc.pouFolders) {
        if (f == from) f = newPath;
        else if (f.rfind(fromPrefix, 0) == 0) f = newPath + f.substr(from.size());
    }
    for (auto& p : m_doc.pous) {
        if (p.group == from) p.group = newPath;
        else if (p.group.rfind(fromPrefix, 0) == 0)
            p.group = newPath + p.group.substr(from.size());
    }
    setDirty(true);
    m_explorer->Rebuild(m_doc);
    m_explorer->RevealFolder(QString::fromStdString(newPath));
}

void EditorWindow::deletePou(const QString& name)
{
    if (m_doc.FindPou(name.toStdString()) == nullptr)
        return;
    // 交叉引用检查：别的 POU 的源码文本、接口表（FB 实例声明的类型列）、
    // LD/FBD/SFC 图点名了它，删掉后那些位置就是编译错误。点名列出（默认停在
    // "否"），用户确认后才继续 —— 与"任务引用将一并移除"同一层确认。
    const QRegularExpression re(QStringLiteral("\\b%1\\b")
                                    .arg(QRegularExpression::escape(name)),
                                QRegularExpression::CaseInsensitiveOption);
    const std::string needle = name.toStdString();
    QStringList refs;
    auto scanText = [&](const std::string& pouName, const std::string& text) {
        if (text.empty() || refs.contains(QString::fromStdString(pouName))) return;
        if (re.match(QString::fromStdString(text)).hasMatch())
            refs << QString::fromStdString(pouName);
    };
    auto scanPou = [&](const ladderapp::PouDoc& p) {
        if (p.name == needle) return;   // 自己引自己（递归调用）不拦自己的删除
        scanText(p.name, p.text);
        for (const auto& v : p.vars) {
            if (QString::fromStdString(v.type).compare(name, Qt::CaseInsensitive) == 0) {
                if (!refs.contains(QString::fromStdString(p.name)))
                    refs << QString::fromStdString(p.name);
                break;
            }
        }
        scanText(p.name, p.ladder.dump());
        scanText(p.name, p.fbd.dump());
        scanText(p.name, p.sfc.dump());
        scanText(p.name, p.cfc.dump());
    };
    for (const auto& p : m_doc.pous) scanPou(p);
    if (!refs.isEmpty()) {
        const auto r = QMessageBox::warning(
            this, tr("删除 POU"),
            tr("POU '%1' 被以下 POU 引用，删除后它们将无法编译：\n%2\n\n仍要删除吗？")
                .arg(name, refs.join(QStringLiteral("、"))),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (r != QMessageBox::Yes)
            return;
    } else {
        const auto r = QMessageBox::question(
            this, tr("删除 POU"), tr("确定删除 POU '%1' 吗？任务引用将一并移除。").arg(name),
            QMessageBox::Yes | QMessageBox::No);
        if (r != QMessageBox::Yes)
            return;
    }
    closePouTab(name, true);
    for (auto& t : m_doc.tasks) {
        t.pous.erase(std::remove(t.pous.begin(), t.pous.end(), name.toStdString()),
                     t.pous.end());
    }
    if (m_tasksW != nullptr) {
        m_tasksW->SetPrograms(m_doc.pous);
        m_tasksW->Reload(m_doc.tasks);   // 被删 POU 从任务列表里消失
    }
    m_explorer->Rebuild(m_doc);
    setDirty(true);
}

//-----------------------------------------------------------------------------
// POU 重命名的引用重写（renamePou 专用）。POU 名在工程里出现在这些地方：
//   · ST/IL 源码文本（调用 Old(...)、FB 实例类型行 inst : Old;、递归自调用）
//   · 变量声明表 type 列（LD/IL/FBD/SFC 的接口表）
//   · 梯形图 JSON 的 ST_CALL 方块（{"StCall":{"Pou":…}}）
//   · FBD JSON 的 POU 块（{"kind":"block","blockType":…}）
//   · SFC JSON 的转换条件 / 动作体（ST/IL 文本）
//   · 全局变量表 type 列、TYPE 段、CONFIGURATION 段（PROGRAM 实例绑定）
//   · FUNCTION 的返回值变量（表项名 = POU 名，本体里的引用也得跟）
// 与 deletePou 的交叉引用检查（同名单）对齐：能检查到的地方，重命名就重写到。
//-----------------------------------------------------------------------------
namespace {

char LowerChA(char c) { return static_cast<char>(std::tolower(static_cast<unsigned char>(c))); }

bool IEqA(const std::string& a, const std::string& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); i++)
        if (LowerChA(a[i]) != LowerChA(b[i])) return false;
    return true;
}

bool IsIdentStartA(unsigned char c) { return std::isalpha(c) != 0 || c == '_'; }
bool IsIdentCharA(unsigned char c) { return std::isalnum(c) != 0 || c == '_'; }

// ST/IL 源码文本里标识符的**代码位置**重写：把 from（大小写不敏感；替换写出 to
// 的拼法）换成 to，返回替换次数。跳过规则与 VarScope 的扫描器同一口径 ——
// 注释（// 与 (* *)，可嵌套）、字符串（'…' / "…"，$ 转义与 '' 双写）、直接地址
// （%IX0.0）、成员/枚举访问（.x / #x）、编译指示 {…} 一律不动；行首 `name:` /
// `name :=` 是标签或赋值目标（不是 POU 引用）也跳过；IL 的 JMP/JMPC/JMPCN 操作数
// 是标签，跳过。于是"改 POU 名"只命中调用/类型位置，不误伤同名变量、字符串与
// 注释 —— 与 deletePou 那条 \b 正则（纯文本、会误报）不同，这里是会落笔的。
int RewriteStIdents(std::string& text, const std::string& from, const std::string& to)
{
    if (from.empty()) return 0;
    std::string out;
    out.reserve(text.size());
    const size_t n = text.size();
    size_t i = 0;
    int count = 0;
    bool lineStart = true;   // 本行迄今只有空白
    bool suppress = false;   // 上一个词是 JMP/JMPC/JMPCN：下一个词是标签
    while (i < n) {
        const char c = text[i];
        // 行注释（'\n' 留给主循环，好重置行首/抑制态）
        if (c == '/' && i + 1 < n && text[i + 1] == '/') {
            while (i < n && text[i] != '\n') out += text[i++];
            continue;
        }
        // 块注释（matiec 允许嵌套）
        if (c == '(' && i + 1 < n && text[i + 1] == '*') {
            int depth = 1;
            out += text[i++];
            out += text[i++];
            while (i < n && depth > 0) {
                if (text[i] == '(' && i + 1 < n && text[i + 1] == '*') {
                    depth++;
                    out += text[i++];
                    out += text[i++];
                } else if (text[i] == '*' && i + 1 < n && text[i + 1] == ')') {
                    depth--;
                    out += text[i++];
                    out += text[i++];
                } else {
                    out += text[i++];
                }
            }
            lineStart = false;
            suppress = false;
            continue;
        }
        // 字符串字面量（含转义与双写引号的整体跳过）
        if (c == '\'' || c == '"') {
            const char q = c;
            out += text[i++];
            while (i < n) {
                if (text[i] == '$' && i + 1 < n) {
                    out += text[i++];
                    out += text[i++];
                } else if (text[i] == q) {
                    out += text[i++];
                    if (i < n && text[i] == q) {
                        out += text[i++];
                        continue;
                    }
                    break;
                } else {
                    out += text[i++];
                }
            }
            lineStart = false;
            suppress = false;
            continue;
        }
        // 编译指示 {…}
        if (c == '{') {
            while (i < n && text[i] != '}') out += text[i++];
            if (i < n) out += text[i++];
            lineStart = false;
            suppress = false;
            continue;
        }
        // 直接地址 %IX0.0 / %MW100
        if (c == '%') {
            out += text[i++];
            while (i < n && (std::isalnum(static_cast<unsigned char>(text[i])) != 0 ||
                             text[i] == '_' || text[i] == '.'))
                out += text[i++];
            lineStart = false;
            suppress = false;
            continue;
        }
        if (IsIdentStartA(static_cast<unsigned char>(c))) {
            const size_t s = i;
            while (i < n && IsIdentCharA(static_cast<unsigned char>(text[i]))) ++i;
            const std::string word = text.substr(s, i - s);
            // 行首 `word:` 是标签或声明行（不是 POU 引用），跳过；但 `word :=`
            // 不同 —— FUNCTION 的**隐式返回值变量**就叫函数名（StCodegen：
            // "函数名即返回值变量"），`Old := expr` 这种行首赋值必须随函数名走。
            bool labelDef = false;
            if (lineStart) {
                size_t k = i;
                while (k < n && (text[k] == ' ' || text[k] == '\t')) ++k;
                if (k < n && text[k] == ':')
                    labelDef = (k + 1 >= n || text[k + 1] != '=');
            }
            const bool member = !out.empty() &&
                                (out.back() == '.' || out.back() == '#');
            if (!member && !labelDef && !suppress && IEqA(word, from)) {
                out += to;
                count++;
            } else {
                out += word;
            }
            suppress = IEqA(word, "jmp") || IEqA(word, "jmpc") || IEqA(word, "jmpcn");
            lineStart = false;
            continue;
        }
        if (c == '\n') {
            lineStart = true;
            suppress = false;
        } else if (std::isspace(static_cast<unsigned char>(c)) == 0) {
            lineStart = false;
            suppress = false;
        }
        out += text[i++];
    }
    text.swap(out);
    return count;
}

// 梯形图 JSON 里 ST_CALL 方块的 Pou 引用：叶子对象形如
// {"StCall":{"Pou":"…","Instance":"…","Mapping":"…"}}，嵌套深度不定（梯级/并联
// 子树都在 JSON 里），所以整棵树递归走一遍，只认 "StCall" 里的 "Pou"。
void RewriteLdJsonPouRefs(json& j, const std::string& from, const std::string& to)
{
    if (j.is_object()) {
        const auto st = j.find("StCall");
        if (st != j.end() && st->is_object()) {
            const auto p = st->find("Pou");
            if (p != st->end() && p->is_string() && IEqA(p->get<std::string>(), from))
                *p = to;
        }
        for (auto& [key, val] : j.items()) {
            (void)key;
            RewriteLdJsonPouRefs(val, from, to);
        }
    } else if (j.is_array()) {
        for (auto& e : j)
            RewriteLdJsonPouRefs(e, from, to);
    }
}

// FBD JSON 里 POU 块（{"kind":"block","blockType":<POU 名>}）。内建块（TON/TOF…）
// 的 blockType 也是名字，FbdFindBlock 认得它们；被改的 POU 自己叫内建块名时无法
// 区分意图（POU 与内建块同名），保守不动。
void RewriteFbdJsonPouRefs(json& j, const std::string& from, const std::string& to)
{
    if (ladderapp::FbdFindBlock(from) != nullptr) return;
    std::function<void(json&)> walk = [&](json& node) {
        if (node.is_object()) {
            const auto kind = node.find("kind");
            const auto bt = node.find("blockType");
            if (kind != node.end() && kind->is_string() && *kind == "block" &&
                bt != node.end() && bt->is_string() &&
                IEqA(bt->get<std::string>(), from))
                *bt = to;
            for (auto& [key, val] : node.items()) {
                (void)key;
                walk(val);
            }
        } else if (node.is_array()) {
            for (auto& e : node)
                walk(e);
        }
    };
    walk(j);
}

// SFC JSON 里以 ST/IL 文本或变量名存的字段：转换条件（"condition"）、动作体
// （"body"，含步旁内联体）、挂接互锁（"interlock"）、步超时监视位（"timeoutFlag"）、
// 指示器名单（"indicators"，字符串数组）。动作时间（"time"）与步超时（"timeout"）
// 可能写 TIME 字面量（T#5s），不是名字空间，跳过。宏步子图是同层的 "subchart"
// 键（嵌套对象），走递归自然覆盖。
void RewriteSfcJsonTextRefs(json& j, const std::string& from, const std::string& to)
{
    if (j.is_object()) {
        for (auto& [key, val] : j.items()) {
            if (val.is_string() &&
                (key == "condition" || key == "body" || key == "interlock" ||
                 key == "timeoutFlag")) {
                std::string t = val.get<std::string>();
                if (RewriteStIdents(t, from, to) > 0)
                    val = t;
            } else if (val.is_array() && key == "indicators") {
                for (auto& e : val) {
                    if (!e.is_string()) continue;
                    std::string t = e.get<std::string>();
                    if (RewriteStIdents(t, from, to) > 0)
                        e = t;
                }
            } else {
                RewriteSfcJsonTextRefs(val, from, to);
            }
        }
    } else if (j.is_array()) {
        for (auto& e : j)
            RewriteSfcJsonTextRefs(e, from, to);
    }
}

// {"StCall":{"Mapping":"形参=实参,…"}} 里实参一栏的重写（形式保留，只换核心名）。
// 返回是否有改动。
bool RewriteLdMappingActuals(std::string& m, const std::string& from, const std::string& to)
{
    bool changed = false;
    std::string out;
    size_t pos = 0;
    for (;;) {
        const size_t comma = m.find(',', pos);
        std::string seg = m.substr(pos, comma == std::string::npos
                                            ? std::string::npos : comma - pos);
        const size_t eq = seg.find('=');
        if (eq != std::string::npos) {
            const std::string actual = seg.substr(eq + 1);
            const size_t a = actual.find_first_not_of(" \t");
            const size_t b = actual.find_last_not_of(" \t");
            if (a != std::string::npos) {
                const std::string core = actual.substr(a, b - a + 1);
                if (IEqA(core, from)) {
                    seg = seg.substr(0, eq + 1) + actual.substr(0, a) + to +
                          actual.substr(b + 1);
                    changed = true;
                }
            }
        }
        out += seg;
        if (comma == std::string::npos) break;
        out += ',';
        pos = comma + 1;
    }
    if (changed) m = out;
    return changed;
}

// 梯形图 JSON 里以**变量名**存的叶子操作数字段（各 ElemLeaf 的 name/src/dest/…
// 一层，键名与 circuit.cpp SaveElemToBuffer 的字段名一致）。Jmp/Lbl 的 Name 是
// 标签不是变量，整棵子树跳过。只对被改 POU 自身调用：FUNCTION 的返回值变量恒与
// 函数同名（FillInterfaceFromVars 按"同名变量"认返回值），函数改名时它在本体内
// 的引用（线圈/触点/MOVE 目标/ST_CALL 实参…）必须一起搬，否则改名后函数丢了
// 返回值，调用点静默拿不到结果。
bool IsLdOperandKeyA(const std::string& k)
{
    static const char* kKeys[] = {"Name",  "Src",      "Dest", "Op1", "Op2",
                                  "Instance", "Set",   "Reset", "Q",  "Max",
                                  "Min",   "Base",     "Op",   "Delay", "Index",
                                  "Position", "Speed", "Acc",  "Dec"};
    for (const char* s : kKeys)
        if (k == s) return true;
    return false;
}

void RewriteLdJsonOperandRefs(json& j, const std::string& from, const std::string& to)
{
    if (j.is_object()) {
        for (auto& [key, val] : j.items()) {
            if (key == "Jmp") continue;   // 标签空间（ELEM_JMP/ELEM_LBL 共用）
            if (val.is_string()) {
                if (key == "Mapping") {
                    std::string m = val.get<std::string>();
                    if (RewriteLdMappingActuals(m, from, to)) val = m;
                } else if (IsLdOperandKeyA(key) &&
                           IEqA(val.get<std::string>(), from)) {
                    val = to;
                }
            } else {
                RewriteLdJsonOperandRefs(val, from, to);
            }
        }
    } else if (j.is_array()) {
        for (auto& e : j)
            RewriteLdJsonOperandRefs(e, from, to);
    }
}

// FBD JSON 里节点的 label（变量名 / 块实例名）。同样只对被改 POU 自身用：改的是
// FUNCTION 时，图里与旧名相同的 label 只能是被改名的返回值变量（变量表内名字
// 唯一），var/out 节点必须跟着改。
void RewriteFbdJsonVarLabelRefs(json& j, const std::string& from, const std::string& to)
{
    std::function<void(json&)> walk = [&](json& node) {
        if (node.is_object()) {
            const auto lb = node.find("label");
            if (lb != node.end() && lb->is_string() &&
                IEqA(lb->get<std::string>(), from))
                *lb = to;
            for (auto& [key, val] : node.items()) {
                (void)key;
                walk(val);
            }
        } else if (node.is_array()) {
            for (auto& e : node)
                walk(e);
        }
    };
    walk(j);
}

// ---- CFC JSON 重写（走模型，别手抠 JSON 键：文本槽的下标约定住在 CfcModel 里）----
// 变量引用只住在两个槽里：输入/输出元件的**名字槽**（表达式 / 赋值目标），以及
// 盒的**实例名槽**（FB 实例变量）。**引脚标签是形参名不是变量**（[CO]CFCBoxElement
// 的实参来自连线，见 CfcCompiler::argExpr），网标名是网络标识、选择器/构造器的
// 输出/输入文本是成员名 —— 都不是变量，一律不改。
void RewriteCfcJsonVarRefs(json& j, const std::string& from, const std::string& to)
{
    if (!j.is_object() || j.empty()) return;
    ladderapp::CfcGraph g;
    std::string err;
    if (!ladderapp::CfcFromJson(j, g, err)) return;   // 读不出来就别动（别把坏档写得更坏）
    bool touched = false;
    for (auto& e : g.items) {
        if (e.kind == ladderapp::cfc::Input || e.kind == ladderapp::cfc::Output) {
            std::string n = e.name();
            if (RewriteStIdents(n, from, to) > 0) { e.setName(n); touched = true; }
        } else if (e.kind == ladderapp::cfc::Box) {
            std::string inst = e.instance();
            if (RewriteStIdents(inst, from, to) > 0) { e.setInstance(inst); touched = true; }
        }
    }
    if (touched) j = ladderapp::CfcToJson(g);
}

// POU 名引用：CFC 盒的名字槽就是被调 POU / 运算符名。内建运算符名与转换名不认
// （与 FBD 的 FbdFindBlock 守卫同一取舍：与内建块同名的 POU 无法区分意图）。
void RewriteCfcJsonPouRefs(json& j, const std::string& from, const std::string& to)
{
    if (!j.is_object() || j.empty()) return;
    if (ladderapp::CfcFindOperator(from) != nullptr) return;
    std::string conv;
    if (ladderapp::CfcIsConversionName(from, conv)) return;
    ladderapp::CfcGraph g;
    std::string err;
    if (!ladderapp::CfcFromJson(j, g, err)) return;
    bool touched = false;
    for (auto& e : g.items) {
        if (e.kind != ladderapp::cfc::Box) continue;
        std::string n = e.name();
        if (RewriteStIdents(n, from, to) > 0) { e.setName(n); touched = true; }
    }
    if (touched) j = ladderapp::CfcToJson(g);
}

} // namespace

void EditorWindow::renamePou(const QString& name)
{
    ladderapp::PouDoc* pou = m_doc.FindPou(name.toStdString());
    if (pou == nullptr) return;
    bool ok = false;
    const QString s = QInputDialog::getText(this, tr("重命名 POU"), tr("新名称："),
                                            QLineEdit::Normal, name, &ok);
    if (!ok) return;
    const QString nn = s.trimmed();
    if (!QRegularExpression(IdentPattern()).match(nn).hasMatch()) {
        QMessageBox::warning(this, tr("重命名 POU"), tr("名称必须是合法标识符。"));
        return;
    }
    if (nn == name) return;
    if (m_doc.FindPou(nn.toStdString()) != nullptr) {
        QMessageBox::warning(this, tr("重命名 POU"),
                             tr("POU 名 '%1' 已被使用。").arg(nn));
        return;
    }
    const std::string old = name.toStdString();
    const std::string neu = nn.toStdString();

    // 各页签里可能还有未回写的编辑内容：先全量回写，再把"点了旧名"的页签/配置页
    // 关掉再重写 —— 打开中的控件持有旧文本，若不关，下一次 syncEditorsToDoc 会把
    // 重写顶回去（引用复活成旧名，编译才报"未知 POU"）。
    syncEditorsToDoc();

    // 命中粗判：与 deletePou 的交叉引用检查同一张判据表（源码文本 / 接口类型列 /
    // LD/FBD/SFC 图 JSON；宽进严出 —— 多关一个页签只是少一次视图状态，漏关会让
    // 重写被顶掉）。
    const QRegularExpression re(
        QStringLiteral("\\b%1\\b").arg(QRegularExpression::escape(name)),
        QRegularExpression::CaseInsensitiveOption);
    auto said = [&re](const std::string& t) {
        return !t.empty() && re.match(QString::fromStdString(t)).hasMatch();
    };
    QStringList affected;
    for (const auto& [tabName, tab] : m_pouTabs) {
        (void)tab;
        const ladderapp::PouDoc* p = m_doc.FindPou(tabName.toStdString());
        if (p == nullptr) continue;
        bool hit = (tabName == name);
        if (!hit) {
            hit = said(p->text);
            for (const auto& v : p->vars) {
                if (hit) break;
                hit = said(v.type);
            }
            if (!hit)
                hit = said(p->ladder.dump()) || said(p->fbd.dump()) || said(p->sfc.dump()) ||
                      said(p->cfc.dump());
        }
        if (hit) affected << tabName;
    }
    bool globalsHit = false;
    for (const auto& g : m_doc.globals) {
        if (said(g.type)) {
            globalsHit = true;
            break;
        }
    }
    const bool reopenTypes = m_typesPage != nullptr && said(m_doc.stTypes);
    const bool reopenConfig = m_configPage != nullptr && said(m_doc.configText);
    const bool reopenGlobals = m_globalsPage != nullptr && globalsHit;

    for (const QString& nm : affected)
        closePouTab(nm, false);
    if (reopenTypes) closeTypesTab();
    if (reopenConfig) closeConfigTab();
    if (reopenGlobals) closeGlobalsTab();

    // 文档层改名 + 全部引用重写（含被改 POU 自己：递归调用、自身声明行）
    pou->name = neu;
    for (auto& t : m_doc.tasks) {
        std::replace(t.pous.begin(), t.pous.end(), old, neu);
    }
    // FUNCTION 的返回值变量恒与函数同名（ST 里是隐式变量，其余语言按"与 POU
    // 同名的表项"认，见 FillInterfaceFromVars）：表项名与它在本体图里的引用一起
    // 搬；没有这条表项时什么都不动（别把恰好同名的普通变量当成返回值改了）。
    if (pou->kind == ladderapp::PouKind::Function) {
        bool hadRetVar = false;
        for (auto& v : pou->vars) {
            if (IEqA(v.name, old)) {
                v.name = neu;
                hadRetVar = true;
            }
        }
        if (hadRetVar) {
            RewriteLdJsonOperandRefs(pou->ladder, old, neu);
            RewriteFbdJsonVarLabelRefs(pou->fbd, old, neu);
            RewriteCfcJsonVarRefs(pou->cfc, old, neu);
        }
    }
    for (auto& p : m_doc.pous) {
        RewriteStIdents(p.text, old, neu);
        for (auto& v : p.vars)
            RewriteStIdents(v.type, old, neu);
        RewriteLdJsonPouRefs(p.ladder, old, neu);
        RewriteFbdJsonPouRefs(p.fbd, old, neu);
        RewriteSfcJsonTextRefs(p.sfc, old, neu);
        RewriteCfcJsonPouRefs(p.cfc, old, neu);
    }
    for (auto& g : m_doc.globals)
        RewriteStIdents(g.type, old, neu);
    RewriteStIdents(m_doc.stTypes, old, neu);
    RewriteStIdents(m_doc.configText, old, neu);

    if (m_tasksW != nullptr) {
        m_tasksW->SetPrograms(m_doc.pous);
        m_tasksW->Reload(m_doc.tasks);   // 任务里的旧名引用同步重命名
    }
    m_explorer->Rebuild(m_doc);
    if (reopenTypes) openTypes();
    if (reopenConfig) openConfig();
    if (reopenGlobals) openGlobalsTab();
    for (const QString& nm : affected)
        openPouTab(nm == name ? nn : nm);
    m_stRefreshTimer.start(50);   // 补全词/未声明扫描按新名重来
    setDirty(true);
}

// ============================================================================
// POU 子对象（动作/方法/属性/转移）：添加 / 重命名 / 删除 / 页签关闭
// 成员页签键约定："<宿主>::<成员>"（Task 6 建页时照此）。
// ============================================================================

namespace {

// 成员 -> 合成 PouDoc（只为复用 createPouPage；synth.name = 页签键）。
// acc 非空时按访问器（Get/Set）的语言与实现体合成。
ladderapp::PouDoc MakeMemberSynth(const ladderapp::PouDoc& owner,
                                  const ladderapp::PouMemberDoc& m,
                                  const QString& key,
                                  ladderapp::PropertyAccessor* acc)
{
    ladderapp::PouDoc s;
    s.name = key.toStdString();
    s.kind = owner.kind;
    s.vars = m.vars;
    if (acc != nullptr) {
        s.language = acc->language;
        s.text = acc->text;
        s.fbd = acc->fbd;
        s.sfc = acc->sfc;
        s.ladder = acc->ladder;
        s.cfc = acc->cfc;
    } else {
        s.language = m.language;
        s.text = m.text;
        s.fbd = m.fbd;
        s.sfc = m.sfc;
        s.ladder = m.ladder;
        s.cfc = m.cfc;
    }
    // ST：StPouEditor::SplitText 没有头行时整段会丢。补 "<kind> <key>" 头行；
    // 方法形参 / Set 的 Value 形参随声明段一起灌（头仅解析用，不回写）。
    if (s.language == ladderapp::PouLanguage::St) {
        std::vector<ladderapp::VarDecl> decls = s.vars;
        if (acc != nullptr) {
            // 是 Set 访问器：体内可见 Value : propType
            const bool isSet =
                key.endsWith(QStringLiteral("::Set"));
            if (isSet) {
                decls.clear();
                ladderapp::VarDecl v;
                v.name = "Value";
                v.cls = "INPUT";
                v.type = m.propType;
                decls.push_back(v);
            } else {
                decls.clear();
            }
        }
        const std::string declText = ladderapp::GenerateStDeclText(decls);
        s.text = std::string(ladderapp::PouKindName(owner.kind)) + " " +
                 key.toStdString() + "\n" +
                 (declText.empty() ? std::string() : declText + "\n") +
                 s.text;
    }
    return s;
}

const char* MemberIconKeyOf(ladderapp::PouMemberKind kind)
{
    using ladderapp::PouMemberKind;
    switch (kind) {
    case PouMemberKind::Action:     return "member_action";
    case PouMemberKind::Method:     return "member_method";
    case PouMemberKind::Property:   return "member_property";
    case PouMemberKind::Transition: return "member_transition";
    }
    return "member_action";
}

} // namespace

void EditorWindow::addMember(const QString& owner, int kindInt)
{
    ladderapp::PouDoc* ownerPou = m_doc.FindPou(owner.toStdString());
    if (ownerPou == nullptr ||
        ownerPou->kind == ladderapp::PouKind::Function ||
        ownerPou->kind == ladderapp::PouKind::Interface)
        return;   // FUNCTION/INTERFACE 不可拥有子对象（树菜单也不会给入口）
    const auto kind = ladderapp::PouMemberKind(kindInt);
    NewMemberDialog dlg(kind, m_doc, owner, this);
    if (MDialog::Exec(&dlg) != QDialog::Accepted)
        return;
    ladderapp::PouMemberDoc member = dlg.Result();
    if (ladderapp::FindMember(*ownerPou, member.name) != nullptr) {
        QMessageBox::warning(this, tr("添加对象"),
                             tr("宿主 %1 下已存在名为 '%2' 的成员。")
                                 .arg(owner, QString::fromStdString(member.name)));
        return;
    }
    if (m_doc.FindPou(ladderapp::FlatMemberName(ownerPou->name, member.name)) !=
        nullptr) {
        QMessageBox::warning(this, tr("添加对象"),
                             tr("内部展平名 %1 与现有 POU 冲突，请换个名字。")
                                 .arg(QString::fromStdString(ladderapp::FlatMemberName(
                                     ownerPou->name, member.name))));
        return;
    }
    ownerPou->members.push_back(std::move(member));
    m_explorer->Rebuild(m_doc);
    setDirty(true);
    openMemberTab(owner, QString::fromStdString(
                             ownerPou->members.back().name));
}

void EditorWindow::deleteMember(const QString& owner, const QString& member)
{
    ladderapp::PouDoc* ownerPou = m_doc.FindPou(owner.toStdString());
    if (ownerPou == nullptr) return;
    if (ladderapp::FindMember(*ownerPou, member.toStdString()) == nullptr)
        return;
    const auto r = QMessageBox::question(
        this, tr("删除成员"),
        tr("确定删除 %1 的成员 '%2' 吗？打开中的该成员页签将一并关闭。")
            .arg(owner, member),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (r != QMessageBox::Yes) return;
    // 先回写其余页签的在途编辑，再关成员页、删模型，避免下一次回写把成员"复活"
    syncEditorsToDoc();
    closeMemberTab(owner, member);
    auto& ms = ownerPou->members;
    ms.erase(std::remove_if(ms.begin(), ms.end(),
                            [&](const ladderapp::PouMemberDoc& x) {
                                return x.name == member.toStdString();
                            }),
             ms.end());
    m_explorer->Rebuild(m_doc);
    setDirty(true);
}

void EditorWindow::renameMember(const QString& owner, const QString& member)
{
    ladderapp::PouDoc* ownerPou = m_doc.FindPou(owner.toStdString());
    if (ownerPou == nullptr) return;
    ladderapp::PouMemberDoc* m =
        ladderapp::FindMember(*ownerPou, member.toStdString());
    if (m == nullptr) return;
    bool ok = false;
    const QString s = QInputDialog::getText(this, tr("重命名成员"),
                                            tr("新名称："), QLineEdit::Normal,
                                            member, &ok);
    if (!ok) return;
    const QString nn = s.trimmed();
    if (!QRegularExpression(IdentPattern()).match(nn).hasMatch()) {
        QMessageBox::warning(this, tr("重命名成员"),
                             tr("名称必须是合法标识符。"));
        return;
    }
    if (nn == member) return;
    if (ladderapp::FindMember(*ownerPou, nn.toStdString()) != nullptr) {
        QMessageBox::warning(this, tr("重命名成员"),
                             tr("宿主 %1 下已存在名为 '%2' 的成员。")
                                 .arg(owner, nn));
        return;
    }
    if (m_doc.FindPou(ladderapp::FlatMemberName(ownerPou->name,
                                                nn.toStdString())) != nullptr) {
        QMessageBox::warning(this, tr("重命名成员"),
                             tr("内部展平名 %1 与现有 POU 冲突，请换个名字。")
                                 .arg(QString::fromStdString(ladderapp::FlatMemberName(
                                     ownerPou->name, nn.toStdString()))));
        return;
    }

    syncEditorsToDoc();
    closeMemberTab(owner, member);

    const std::string old = member.toStdString();
    const std::string neu = nn.toStdString();
    const std::string oldFlat = ladderapp::FlatMemberName(ownerPou->name, old);
    const std::string newFlat = ladderapp::FlatMemberName(ownerPou->name, neu);
    // 成员访问形如 inst.Member(...) / THIS.Member —— 全工程 ST/IL 文本里的
    // ".<旧名>" 重写；宿主本体里另有裸名调用（PRG 动作），一并重写。
    const QRegularExpression dotRe(
        QStringLiteral("\\.") + QRegularExpression::escape(member) +
            QStringLiteral("\\b"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression bareRe(
        QStringLiteral("\\b") + QRegularExpression::escape(member) +
            QStringLiteral("\\b"),
        QRegularExpression::CaseInsensitiveOption);
    const QRegularExpression flatRe(
        QStringLiteral("\\b") +
            QRegularExpression::escape(QString::fromStdString(oldFlat)) +
            QStringLiteral("\\b"),
        QRegularExpression::CaseInsensitiveOption);
    for (auto& p : m_doc.pous) {
        QString t = QString::fromStdString(p.text);
        t.replace(dotRe, QStringLiteral(".") + nn);
        if (p.name == ownerPou->name)
            t.replace(bareRe, nn);
        p.text = t.toStdString();
        // LD/FBD/SFC 图形 JSON：调用盒存的是展平名
        for (nlohmann::json* jj : {&p.ladder, &p.fbd, &p.sfc}) {
            if (!jj->is_object() && !jj->is_array()) continue;
            QString d = QString::fromStdString(jj->dump());
            d.replace(flatRe, QString::fromStdString(newFlat));
            nlohmann::json reparsed =
                nlohmann::json::parse(d.toStdString(), nullptr, false);
            if (!reparsed.is_discarded()) *jj = std::move(reparsed);
        }
    }
    m->name = neu;
    m_explorer->Rebuild(m_doc);
    setDirty(true);
}

void EditorWindow::openMemberTab(const QString& owner, const QString& member)
{
    const QString key = owner + QStringLiteral("::") + member;
    if (const auto exist = m_pouTabs.find(key); exist != m_pouTabs.end()) {
        m_tabs->setCurrentWidget(exist->second.page);
        return;
    }
    ladderapp::PouDoc* ownerPou = m_doc.FindPou(owner.toStdString());
    if (ownerPou == nullptr) return;
    ladderapp::PouMemberDoc* m =
        ladderapp::FindMember(*ownerPou, member.toStdString());
    if (m == nullptr) return;

    if (m->kind == ladderapp::PouMemberKind::Property) {
        // 属性页：外层 QTabWidget；Get/Set 各为合成成员体子页
        auto* outer = new QTabWidget;
        PouTab ot;
        ot.isMember = true;
        ot.ownerName = owner;
        ot.lang = m->language;
        ot.page = outer;
        const auto addAcc = [&](bool present, const QString& suffix,
                                ladderapp::PropertyAccessor* acc,
                                const char* icon) {
            if (!present) return;
            const QString ak = key + QStringLiteral("::") + suffix;
            PouTab at;
            QWidget* ap = createPouPage(
                MakeMemberSynth(*ownerPou, *m, ak, acc), &at);
            at.isMember = true;
            at.ownerName = owner;
            m_pouTabs[ak] = at;
            outer->addTab(ap, AppIcons::Get(QLatin1String(icon)), suffix);
        };
        addAcc(m->getter.present, QStringLiteral("Get"), &m->getter,
               "accessor_get");
        addAcc(m->setter.present, QStringLiteral("Set"), &m->setter,
               "accessor_set");
        connect(outer, &QTabWidget::currentChanged, this,
                [this](int) { updateStatusIndicators(); });
        m_pouTabs[key] = ot;
        const int idx = m_tabs->addTab(
            outer, AppIcons::Get(QStringLiteral("member_property")), member);
        m_tabs->setCurrentIndex(idx);
    } else {
        PouTab t;
        QWidget* page = createPouPage(
            MakeMemberSynth(*ownerPou, *m, key, nullptr), &t);
        t.isMember = true;
        t.ownerName = owner;
        m_pouTabs[key] = t;
        const int idx = m_tabs->addTab(
            page, AppIcons::Get(QLatin1String(MemberIconKeyOf(m->kind))),
            member);
        m_tabs->setCurrentIndex(idx);
    }
}

void EditorWindow::syncMemberTab(const QString& key, const PouTab& tab)
{
    if (tab.editor == nullptr) return;   // 属性外层条目（无编辑器）
    const QStringList parts = key.split(QStringLiteral("::"));
    if (parts.size() < 2) return;
    ladderapp::PouDoc* ownerPou = m_doc.FindPou(parts[0].toStdString());
    if (ownerPou == nullptr) return;
    ladderapp::PouMemberDoc* m =
        ladderapp::FindMember(*ownerPou, parts[1].toStdString());
    if (m == nullptr) return;
    const bool accGet = parts.size() == 3 && parts[2] == QStringLiteral("Get");
    const bool accSet = parts.size() == 3 && parts[2] == QStringLiteral("Set");
    ladderapp::PropertyAccessor* acc =
        accGet ? &m->getter : accSet ? &m->setter : nullptr;

    // 实现体指针（成员或访问器同构）
    std::string* text = acc != nullptr ? &acc->text : &m->text;
    nlohmann::json* fbd = acc != nullptr ? &acc->fbd : &m->fbd;
    nlohmann::json* sfc = acc != nullptr ? &acc->sfc : &m->sfc;
    nlohmann::json* ld = acc != nullptr ? &acc->ladder : &m->ladder;
    nlohmann::json* cfc = acc != nullptr ? &acc->cfc : &m->cfc;
    if (tab.lang == ladderapp::PouLanguage::Ld) {
        if (auto* mc = qobject_cast<MainControl*>(tab.editor)) {
            const json ladder = json::parse(
                ldCircuitJson(mc).toUtf8().constData(), nullptr, false);
            if (!ladder.is_discarded()) *ld = ladder;
        }
    } else {
        switch (tab.lang) {
        case ladderapp::PouLanguage::St:
            if (auto* e = qobject_cast<StPouEditor*>(tab.editor))
                *text = e->Body()->toPlainText().toStdString();
            break;
        case ladderapp::PouLanguage::Il:
            if (auto* e = qobject_cast<QPlainTextEdit*>(tab.editor))
                *text = e->toPlainText().toStdString();
            break;
        case ladderapp::PouLanguage::Fbd:
            if (auto* e = qobject_cast<FbdEditor*>(tab.editor))
                *fbd = ladderapp::FbdToJson(e->Graph());
            break;
        case ladderapp::PouLanguage::Sfc:
            if (auto* e = qobject_cast<SfcEditor*>(tab.editor))
                *sfc = ladderapp::SfcToJson(e->Chart());
            break;
        case ladderapp::PouLanguage::Cfc:
            if (auto* e = qobject_cast<CfcEditor*>(tab.editor))
                *cfc = ladderapp::CfcToJson(e->Graph());
            break;
        default: break;
        }
    }
    // 方法形参（非 ST 的 tab.decl；ST 的声明区在 StPouEditor 内；访问器不写）
    if (acc == nullptr && m->kind == ladderapp::PouMemberKind::Method) {
        if (tab.decl != nullptr)
            m->vars = tab.decl->Vars();
        else if (auto* e = qobject_cast<StPouEditor*>(tab.editor))
            m->vars = e->Decl()->Vars();
    }
}

void EditorWindow::closeMemberTab(const QString& owner, const QString& member)
{
    const QString key = owner + QStringLiteral("::") + member;
    // 1) 回写全部相关条目（外层+Get/Set），释放 LD 实例
    for (const auto& [k, t] : m_pouTabs) {
        if (k != key && !k.startsWith(key + QStringLiteral("::"))) continue;
        syncMemberTab(k, t);
        if (t.lang == ladderapp::PouLanguage::Ld) {
            if (auto* mc = qobject_cast<MainControl*>(t.editor)) mc->Release();
        }
        m_ldSnapshots.erase(k);
    }
    // 2) 顶层 m_tabs 移除外层页（内层子页随父部件一起删除）
    if (const auto ot = m_pouTabs.find(key); ot != m_pouTabs.end()) {
        const int index = m_tabs->indexOf(ot->second.page);
        if (index >= 0) {
            m_tabs->removeTab(index);
            ot->second.page->deleteLater();
        }
    }
    // 3) 擦除全部相关条目
    for (auto it = m_pouTabs.begin(); it != m_pouTabs.end();) {
        if (it->first == key ||
            it->first.startsWith(key + QStringLiteral("::")))
            it = m_pouTabs.erase(it);
        else
            ++it;
    }
}

//-----------------------------------------------------------------------------
// 变量改名 + **全工程引用重写**（声明表改了名就调它）。
//
// 之前只有"改声明那一格"：声明变新名，各 POU 正文/图形里的引用留在旧名上，编译期
// 报未声明 —— 用户看到的是"我明明改了名，怎么一片红"。改写器（ST/IL 按标识符位置、
// LD 按操作数键白名单、FBD 按节点标签、SFC 按文本片段）此前只服务于 POU 名重命名，
// 这里复用到变量上。可见性按作用域判：变量只在自己 POU 里可见；全局变量在没有同名
// 局部**遮蔽**的 POU 里可见（遮蔽时那个名字指的是局部变量，不能跟着改）。
//
// 时序与 renamePou 同一口径：先 syncEditorsToDoc 拿到最新正文，把命中页签关掉再改
// 文档，最后重开 —— 打开中的控件持有旧文本，不关会让下一次回写把新名顶回旧名。
//-----------------------------------------------------------------------------
bool EditorWindow::renameVariable(const QString& from, const QString& to,
                                  const QString& scopePou, QString* why)
{
    const QString f = from.trimmed();
    const QString t = to.trimmed();
    auto say = [why](const QString& s) {
        if (why != nullptr) *why = s;
    };
    if (f.isEmpty() || t.isEmpty() || f == t) return false;
    if (!QRegularExpression(IdentPattern()).match(t).hasMatch()) {
        say(tr("'%1' 不是合法标识符：变量名用字母/数字/下划线，且不以数字开头。").arg(t));
        return false;
    }
    // 作用域先解析、后回写。交互改名路径上，声明表里的新名要等**这一次**
    // syncEditorsToDoc() 才第一次落 m_doc（cellChanged 的顺序是 changed() 先发、
    // nameRenamed() 后发，而宿主只把 changed 当"标脏"，不动 m_doc）—— 放到 sync
    // 之后再按旧名找声明，会因为"文档里已经是新名"误报"没有名为旧名的变量"，
    // 引用重写整个跳过：单方面对、引用全掉。程序化调用（自检/夹具）进入时文档
    // 通常还是旧名，两种入口都落在同一侧。
    const std::string old = f.toStdString();

    // 谁声明了它：全局变量，还是某个 POU 的局部。**同名在不同 POU 里是不同变量**。
    // 优先看调用方明确给出的 scopePou：若该 POU 自己声明了同名局部变量，
    // 它遮蔽了全局变量，本次重命名只作用于该局部（避免把其他 POU 的全局变量反改错）。
    const auto declares = [&old](const ladderapp::PouDoc& p) {
        for (const auto& v : p.vars)
            if (IEqA(v.name, old)) return true;
        return false;
    };
    QString scope = scopePou.trimmed();
    bool isGlobal = false;
    bool localShadow = false;
    if (!scope.isEmpty()) {
        const ladderapp::PouDoc* sp = m_doc.FindPou(scope.toStdString());
        if (sp != nullptr && declares(*sp)) localShadow = true;
    }
    if (!localShadow) {
        for (const auto& g : m_doc.globals) {
            if (IEqA(g.name, old)) {
                isGlobal = true;
                break;
            }
        }
    }
    if (!isGlobal) {
        if (scope.isEmpty()) {
            for (const auto& p : m_doc.pous) {
                if (declares(p)) {
                    scope = QString::fromStdString(p.name);
                    break;
                }
            }
        }
        const ladderapp::PouDoc* sp =
            scope.isEmpty() ? nullptr : m_doc.FindPou(scope.toStdString());
        if (sp == nullptr || !declares(*sp)) {
            say(isGlobal ? tr("全局变量表里没有名为 %1 的声明。").arg(f)
                         : (scope.isEmpty()
                                ? tr("工程里没有名为 %1 的变量声明：引用改不了"
                                     "（先确认名字拼写）。").arg(f)
                                : tr("%1 里没有名为 %2 的变量。").arg(scope, f)));
            return false;
        }
    }
    const std::string neu = t.toStdString();
    // 目标名冲突校验（在 syncEditorsToDoc 之前检查，避免把已有同名声明合并/写重）
    if (isGlobal) {
        for (const auto& g : m_doc.globals) {
            if (IEqA(g.name, neu) && !IEqA(g.name, old)) {
                say(tr("全局变量表中已存在名为 %1 的变量，无法重命名。").arg(t));
                return false;
            }
        }
    } else if (const ladderapp::PouDoc* sp = m_doc.FindPou(scope.toStdString())) {
        for (const auto& v : sp->vars) {
            if (IEqA(v.name, neu) && !IEqA(v.name, old)) {
                say(tr("%1 中已存在名为 %2 的变量，无法重命名。").arg(scope, t));
                return false;
            }
        }
    }
    syncEditorsToDoc();
    const auto inScope = [&scope](const ladderapp::PouDoc& p) {
        return !scope.isEmpty() &&
               QString::fromStdString(p.name).compare(scope, Qt::CaseInsensitive) == 0;
    };

    // 命中粗判（决定要关哪些页签）：与 renamePou 同一张判据表，宽进严出
    const QRegularExpression re(
        QStringLiteral("\\b%1\\b").arg(QRegularExpression::escape(f)),
        QRegularExpression::CaseInsensitiveOption);
    auto said = [&re](const std::string& s) {
        return !s.empty() && re.match(QString::fromStdString(s)).hasMatch();
    };
    QStringList affected;
    QSet<QString> affectedSet;
    for (const auto& [tabName, tab] : m_pouTabs) {
        if (tab.isMember) {
            // 成员页签（Owner::Member 或 Owner::Member::Get/Set）：按成员正文及各图形段判定
            const QStringList parts = tabName.split(QStringLiteral("::"));
            if (parts.size() < 2) continue;
            const QString topKey = parts[0] + QStringLiteral("::") + parts[1];
            if (affectedSet.contains(topKey)) continue;
            const ladderapp::PouDoc* ownerPou = m_doc.FindPou(parts[0].toStdString());
            if (ownerPou == nullptr) continue;
            const ladderapp::PouMemberDoc* md =
                ladderapp::FindMember(*ownerPou, parts[1].toStdString());
            if (md == nullptr) continue;
            bool hit = said(md->text) || said(md->ladder.dump()) || said(md->fbd.dump()) ||
                       said(md->sfc.dump()) || said(md->cfc.dump()) ||
                       said(md->getter.text) || said(md->setter.text) ||
                       said(md->getter.ladder.dump()) || said(md->getter.fbd.dump()) ||
                       said(md->getter.sfc.dump()) || said(md->getter.cfc.dump()) ||
                       said(md->setter.ladder.dump()) || said(md->setter.fbd.dump()) ||
                       said(md->setter.sfc.dump()) || said(md->setter.cfc.dump());
            if (!hit) {
                for (const auto& v : md->vars) {
                    if (IEqA(v.name, old) || said(v.type)) { hit = true; break; }
                }
            }
            if (hit) {
                affectedSet.insert(topKey);
                affected << topKey;
            }
            continue;
        }
        const ladderapp::PouDoc* p = m_doc.FindPou(tabName.toStdString());
        if (p == nullptr) continue;
        bool hit = said(p->text) || said(p->ladder.dump()) || said(p->fbd.dump()) ||
                   said(p->sfc.dump()) || said(p->cfc.dump());
        if (!hit) {
            for (const auto& v : p->vars) {
                // 声明表里的名字也要算上：**声明它的那个 POU** 必须一起关重开，
                // 否则它的声明表仍持有旧名，下一次回写就把改名顶回去。
                if (IEqA(v.name, old) || said(v.type)) {
                    hit = true;
                    break;
                }
            }
        }
        if (hit && !affectedSet.contains(tabName)) {
            affectedSet.insert(tabName);
            affected << tabName;
        }
    }
    for (const QString& nm : affected)
        closePouTab(nm, false);

    int touched = 0;    // 真正改到引用的 POU 数（给消息面板一个数）
    for (auto& p : m_doc.pous) {
        const bool own = inScope(p);
        if (isGlobal) {
            // 全局变量：每个 POU 都看得见，除非它自己声明了同名局部 —— 那时这个名字
            // 指的是它自己的变量，跟着改就是改错了别人的变量。
            if (declares(p)) continue;
        } else if (!own) {
            continue;   // 局部变量只在自己 POU 里可见
        }
        if (own && !isGlobal) {
            // 声明表里的名字：表格是权威（交互路径上上面的 syncEditorsToDoc() 已把
            // 新名落进 p.vars，这里是空转）；程序化调用（文档还没回过写）时兜这一句。
            for (auto& v : p.vars) {
                if (IEqA(v.name, old)) v.name = neu;
            }
        }
        if (RewriteStIdents(p.text, old, neu) > 0) ++touched;
        RewriteLdJsonOperandRefs(p.ladder, old, neu);
        RewriteFbdJsonVarLabelRefs(p.fbd, old, neu);
        RewriteSfcJsonTextRefs(p.sfc, old, neu);
        RewriteCfcJsonVarRefs(p.cfc, old, neu);
        for (auto& v : p.vars)
            RewriteStIdents(v.type, old, neu);
        for (auto& m : p.members) {
            auto stTextShadows = [&old](const std::string& stText) {
                if (stText.empty()) return false;
                const auto parsed = ladderapp::ParseStDecls(stText);
                for (const auto& v : parsed.vars) {
                    if (IEqA(v.name, old)) return true;
                }
                return false;
            };
            bool memberShadows = false;
            for (const auto& v : m.vars) {
                if (IEqA(v.name, old)) { memberShadows = true; break; }
            }
            if (!memberShadows && m.language == ladderapp::PouLanguage::St)
                memberShadows = stTextShadows(m.text);
            if (!memberShadows) {
                if (RewriteStIdents(m.text, old, neu) > 0) ++touched;
                RewriteLdJsonOperandRefs(m.ladder, old, neu);
                RewriteFbdJsonVarLabelRefs(m.fbd, old, neu);
                RewriteSfcJsonTextRefs(m.sfc, old, neu);
                RewriteCfcJsonVarRefs(m.cfc, old, neu);
            }
            auto rewriteAcc = [&](ladderapp::PropertyAccessor& acc) {
                if (!acc.present) return;
                if (acc.language == ladderapp::PouLanguage::St && stTextShadows(acc.text))
                    return;
                if (RewriteStIdents(acc.text, old, neu) > 0) ++touched;
                RewriteLdJsonOperandRefs(acc.ladder, old, neu);
                RewriteFbdJsonVarLabelRefs(acc.fbd, old, neu);
                RewriteSfcJsonTextRefs(acc.sfc, old, neu);
                RewriteCfcJsonVarRefs(acc.cfc, old, neu);
            };
            rewriteAcc(m.getter);
            rewriteAcc(m.setter);
            for (auto& v : m.vars)
                RewriteStIdents(v.type, old, neu);
        }
    }
    for (auto& g : m_doc.globals) {
        if (isGlobal && IEqA(g.name, old)) g.name = neu;
        RewriteStIdents(g.type, old, neu);
    }

    // 级联同步全部周边子系统（任务事件变量 / 符号权限表 / 报警 / 配方 / HMI / Trace / 微分监视器），
    // 防止重命名后悬空或令原本只读/禁导的符号静默暴露。
    auto renameRef = [&](std::string& ref) {
        if (IEqA(ref, old)) {
            ref = neu;
        } else if (ref.size() > old.size() &&
                   (ref[old.size()] == '.' || ref[old.size()] == '[') &&
                   IEqA(ref.substr(0, old.size()), old)) {
            ref.replace(0, old.size(), neu);
        }
    };
    if (isGlobal) {
        for (auto& tk : m_doc.tasks) renameRef(tk.eventVar);
        for (auto* vec : {&m_doc.symbols.exclude, &m_doc.symbols.readOnly,
                          &m_doc.symbols.readWrite, &m_doc.symbols.writeOnly}) {
            for (auto& s : *vec) renameRef(s);
        }
        auto rewriteAlarmItem = [&](ladderapp::AlarmDef& a) {
            renameRef(a.var);
            RewriteStIdents(a.deactivation, old, neu);
            for (auto& lv : a.latchVars) renameRef(lv);
        };
        for (auto& ac : m_doc.alarms.classes) {
            for (auto& n : ac.notificationActions) {
                RewriteStIdents(n.deactivation, old, neu);
                if (n.type == "variable" || n.type == "call") renameRef(n.target);
            }
        }
        for (auto& a : m_doc.alarms.ungrouped) rewriteAlarmItem(a);
        for (auto& ag : m_doc.alarms.groups) {
            RewriteStIdents(ag.deactivation, old, neu);
            for (auto& a : ag.alarms) rewriteAlarmItem(a);
        }
        for (auto& rg : m_doc.recipes.groups) {
            for (auto& rp : rg.params) renameRef(rp.var);
            for (auto& rd : rg.recipes)
                for (auto& rv : rd.values) renameRef(rv.var);
        }
        for (auto& pg : m_doc.visualizations.pages) {
            for (auto& el : pg.elements) {
                renameRef(el.var);
                renameRef(el.alarmSortColumnVar);
                renameRef(el.alarmSortDirVar);
                renameRef(el.invisibleVar);
                renameRef(el.colorVar);
                renameRef(el.disableVar);
                renameRef(el.xOffsetVar);
                renameRef(el.yOffsetVar);
                renameRef(el.blinkVar);
                for (auto& tv : el.trendVars) renameRef(tv);
            }
        }
        for (auto& trc : m_doc.traces) {
            for (auto& v : trc.vars) renameRef(v);
            renameRef(trc.triggerVar);
            RewriteStIdents(trc.triggerExpr, old, neu);
        }
        for (auto& em : m_doc.edgeMonitor) renameRef(em.name);
        for (QString& we : m_watchExprs) {
            std::string s = we.toStdString();
            if (RewriteStIdents(s, old, neu) > 0) we = QString::fromStdString(s);
        }
        if (m_symbolsW != nullptr) m_symbolsW->Reload(m_doc, nullptr);
        if (m_alarmsW != nullptr) m_alarmsW->Reload(m_doc);
        if (m_visuW != nullptr && !m_visuW->HasUnappliedEdits()) m_visuW->Reload(m_doc);
    }

    if (m_tasksW != nullptr) m_tasksW->SetPrograms(m_doc.pous);
    m_explorer->Rebuild(m_doc);
    for (const QString& nm : affected) {
        const QStringList parts = nm.split(QStringLiteral("::"));
        if (parts.size() >= 2)
            openMemberTab(parts[0], parts[1]);
        else
            openPouTab(nm);
    }
    m_stRefreshTimer.start(50);   // 补全词表/未声明扫描按新名重来
    setDirty(true);
    if (m_msgs != nullptr) {
        m_msgs->AddMessage(MessagePanel::Info,
                           tr("变量重命名：%1 → %2（%3 个 POU 的引用已同步）")
                               .arg(f, t)
                               .arg(touched));
    }
    say(QString());
    return true;
}

//-----------------------------------------------------------------------------
// 工程配置页签：全局变量 / 任务配置 / EtherCAT 组态
// （与 POU、数据类型同为中央页签；编辑即时生效，保存/检查前统一拉取）
//-----------------------------------------------------------------------------
void EditorWindow::editGlobals()
{
    openGlobalsTab();
}

void EditorWindow::editTasks()
{
    openTasksTab();
}

void EditorWindow::etherCatConfig()
{
    openEtherCatTab();
}

void EditorWindow::openGlobalsTab()
{
    if (m_globalsPage != nullptr) {
        m_tabs->setCurrentWidget(m_globalsPage);
        return;
    }
    auto* w = new GlobalsDialog(m_doc.globals, nullptr, /*embedded=*/true);
    connect(w, &GlobalsDialog::changed, this, [this, w] {
        m_doc.globals = w->Result();
        setDirty(true);
        m_cfgTimer.start();          // 设备树计数刷新（合并节流）
        m_stRefreshTimer.start(50);  // 补全词表刷新
    });
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("globals")),
                                     kGlobalsTabName);
    m_tabs->setTabToolTip(index, tr("全局变量（VAR_GLOBAL）· 编辑即时生效"));
    m_tabs->setCurrentIndex(index);
    m_globalsPage = w;
    m_globalsW = w;
}

void EditorWindow::closeGlobalsTab()
{
    if (m_globalsPage == nullptr) return;
    const int index = m_tabs->indexOf(m_globalsPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_globalsPage->deleteLater();
    m_globalsPage = nullptr;
    m_globalsW = nullptr;
}

void EditorWindow::openTasksTab()
{
    if (m_tasksPage != nullptr) {
        m_tabs->setCurrentWidget(m_tasksPage);
        return;
    }
    auto* w = new TasksDialog(m_doc.tasks, m_doc.pous, nullptr, /*embedded=*/true);
    connect(w, &TasksDialog::changed, this, [this, w] {
        const std::vector<ladderapp::TaskConfig> prev = m_doc.tasks;
        m_doc.tasks = w->Result();
        // 任务重命名或删除时联动同步 Trace 的任务绑定，避免保存后下次加载因悬空任务名被拒载
        auto hasTask = [this](const std::string& nm) {
            for (const auto& tc : m_doc.tasks)
                if (QString::fromStdString(tc.name).compare(QString::fromStdString(nm),
                                                            Qt::CaseInsensitive) == 0)
                    return true;
            return false;
        };
        int detached = 0;
        for (auto& trc : m_doc.traces) {
            if (trc.task.empty() || hasTask(trc.task)) continue;
            // 若旧列表与新列表等长且同位置仅改名，自动同步到新任务名
            bool renamed = false;
            if (prev.size() == m_doc.tasks.size()) {
                for (std::size_t idx = 0; idx < prev.size(); ++idx) {
                    if (QString::fromStdString(prev[idx].name)
                            .compare(QString::fromStdString(trc.task),
                                     Qt::CaseInsensitive) == 0 &&
                        !m_doc.tasks[idx].name.empty()) {
                        trc.task = m_doc.tasks[idx].name;
                        renamed = true;
                        break;
                    }
                }
            }
            if (!renamed) {
                trc.task.clear();
                ++detached;
            }
        }
        if (detached > 0 && statusBar() != nullptr) {
            statusBar()->showMessage(
                tr("已自动解绑 %1 个指向已删任务的 Trace（改按基周期采样）").arg(detached),
                6000);
        }
        setDirty(true);
        m_cfgTimer.start();          // 设备树任务节点刷新（合并节流）
    });
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("taskcfg")),
                                     kTasksTabName);
    m_tabs->setTabToolTip(index, tr("任务配置 · 编辑即时生效，保存工程时写入工程文件"));
    m_tabs->setCurrentIndex(index);
    m_tasksPage = w;
    m_tasksW = w;
}

void EditorWindow::closeTasksTab()
{
    if (m_tasksPage == nullptr) return;
    const int index = m_tabs->indexOf(m_tasksPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_tasksPage->deleteLater();
    m_tasksPage = nullptr;
    m_tasksW = nullptr;
}

void EditorWindow::openEtherCatTab()
{
    if (m_ecPage != nullptr) {
        m_tabs->setCurrentWidget(m_ecPage);
        return;
    }
    auto* w = new EtherCatConfigDialog(m_doc.ethercat, m_doc.io, nullptr,
                                       /*embedded=*/true);
    connect(w, &EtherCatConfigDialog::changed, this, [this] {
        m_ecDirty = true;
        setDirty(true);
    });
    connect(w, &EtherCatConfigDialog::applyRequested, this,
            &EditorWindow::applyEtherCatPage);
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("ethercat")),
                                     kEtherCatTabName);
    m_tabs->setTabToolTip(
        index, tr("EtherCAT 与 I/O 组态 · 点\"应用到工程\"或保存时自动应用"));
    m_tabs->setCurrentIndex(index);
    m_ecPage = w;
    m_ecW = w;
    m_ecDirty = false;
}

void EditorWindow::closeEtherCatTab()
{
    if (m_ecPage == nullptr) return;
    if (m_ecDirty)
        applyEtherCatPage();   // 关页前不让编辑丢
    const int index = m_tabs->indexOf(m_ecPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_ecPage->deleteLater();
    m_ecPage = nullptr;
    m_ecW = nullptr;
    m_ecDirty = false;
}

//-----------------------------------------------------------------------------
// 运动组态页签（轴组 / 凸轮表）：与 EtherCAT 同一套"编辑 -> 应用到工程"口径。
// 数据落在同一个 ethercat 段，但由本页独占 groups/camTables 两段（见 applyEtherCatPage）。
//-----------------------------------------------------------------------------
void EditorWindow::openMotionTab()
{
    if (m_motionPage != nullptr) {
        m_tabs->setCurrentWidget(m_motionPage);
        return;
    }
    syncEditorsToDoc();   // 轴表可能刚改过：成员轴解析要按最新轴表
    auto* w = new MotionConfigDialog(m_doc.ethercat, nullptr, /*embedded=*/true);
    connect(w, &MotionConfigDialog::changed, this, [this] {
        m_motionDirty = true;
        setDirty(true);
    });
    connect(w, &MotionConfigDialog::applyRequested, this,
            &EditorWindow::applyMotionPage);
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("cam")),
                                     kMotionTabName);
    m_tabs->setTabToolTip(
        index, tr("轴组 / 凸轮表（ethercat.groups / camTables）· 点\"应用到工程\"或保存时自动应用"));
    m_tabs->setCurrentIndex(index);
    m_motionPage = w;
    m_motionW = w;
    m_motionDirty = false;
}

void EditorWindow::closeMotionTab()
{
    if (m_motionPage == nullptr) return;
    if (m_motionDirty)
        applyMotionPage();   // 关页前不让编辑丢（校验不过就留在工程外，见 applyMotionPage）
    const int index = m_tabs->indexOf(m_motionPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_motionPage->deleteLater();
    m_motionPage = nullptr;
    m_motionW = nullptr;
    m_motionDirty = false;
}

void EditorWindow::applyMotionPage()
{
    if (m_motionW == nullptr) {
        m_motionDirty = false;
        return;
    }
    QString why;
    if (!m_motionW->Validate(&why)) {
        // 不落笔：非法组态进了工程，装载期会以记忆区/运动层错误在别处炸出来
        statusBar()->showMessage(tr("运动组态未应用：%1").arg(why), 8000);
        return;
    }
    m_doc.ethercat.groups = m_motionW->Groups();
    m_doc.ethercat.camTables = m_motionW->CamTables();
    m_motionDirty = false;
    m_explorer->Rebuild(m_doc);   // 轴组/凸轮表节点计数与成员跟着变
    setDirty(true);
    syncMonitor();                // 组/表是运行期消费的：在线时让监控侧跟着重载
    statusBar()->showMessage(tr("运动组态已应用到工程（轴组 %1 个 / 凸轮表 %2 个）")
                                 .arg(m_doc.ethercat.groups.size())
                                 .arg(m_doc.ethercat.camTables.size()),
                             4000);
}

//-----------------------------------------------------------------------------
// 掉电保持变量页签（RETAIN / PERSISTENT 总览与编辑）
//-----------------------------------------------------------------------------
void EditorWindow::openRetainTab()
{
    if (m_retainPage != nullptr) {
        m_retainW->Reload(m_doc);   // 声明表可能刚改过（勾了保持 / 删了变量）
        m_tabs->setCurrentWidget(m_retainPage);
        return;
    }
    syncEditorsToDoc();
    auto* w = new RetainVarsDialog(m_doc, nullptr, /*embedded=*/true);
    connect(w, &RetainVarsDialog::changed, this, [this, w] {
        w->ApplyTo(m_doc);       // 勾选即生效：保持属性是声明的一部分
        setDirty(true);
        m_cfgTimer.start();      // 设备树计数刷新（合并节流）
    });
    connect(w, &RetainVarsDialog::clearRequested, this,
            &EditorWindow::clearDevicePersistent);
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("retain")),
                                     kRetainTabName);
    m_tabs->setTabToolTip(
        index, tr("RETAIN（掉电保持区）/ PERSISTENT（独立保持文件）变量总览 · 勾选即时生效"));
    m_tabs->setCurrentIndex(index);
    m_retainPage = w;
    m_retainW = w;
}

void EditorWindow::closeRetainTab()
{
    if (m_retainPage == nullptr) return;
    const int index = m_tabs->indexOf(m_retainPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_retainPage->deleteLater();
    m_retainPage = nullptr;
    m_retainW = nullptr;
}

void EditorWindow::clearDevicePersistent()
{
    // 设备侧入口在设备管理器（LA1 客户端在它手里）。页签没建就先建出来：一次
    // "清除保持数据"不该以"你得先去点开设备管理器页"为前提。
    if (m_devicePage == nullptr)
        openDeviceManager();
    if (m_devicePage == nullptr) {
        statusBar()->showMessage(tr("清除保持数据失败：设备管理器不可用"), 8000);
        return;
    }
    if (!m_devicePage->IsConnected()) {
        statusBar()->showMessage(
            tr("清除保持数据需要先连接设备（设备管理器 → 通信设置）"), 8000);
        return;
    }
    m_devicePage->ClearPersistentData();   // 结果走 persistentCleared 信号
}

//-----------------------------------------------------------------------------
// 符号配置页签（对外导出符号清单 + 导出勾选；清单本身随声明自动生成，不可手填）
//-----------------------------------------------------------------------------
void EditorWindow::openSymbolsTab()
{
    // 结构体/数组符号能不能展开成子节点，取决于工程 TYPE 表（含 {#include} 展开）。
    // 类型段有错时页面只是不展开，并在类型列 tooltip 里说明 —— 不假装符号没有成员。
    auto loadTypes = [this](ladderapp::StTypeTable* out) {
        QString incErr;
        std::vector<ladderapp::StError> errs;
        return LoadProjectTypeTable(m_doc, ProjDirOf(m_filePath), *out, &incErr, &errs);
    };
    if (m_symbolsPage != nullptr) {
        ladderapp::StTypeTable types;
        const bool ok = loadTypes(&types);
        m_symbolsW->Reload(m_doc, ok ? &types : nullptr);   // 声明表/组态可能刚改过
        m_tabs->setCurrentWidget(m_symbolsPage);
        return;
    }
    syncEditorsToDoc();
    ladderapp::StTypeTable types;
    const bool typesOk = loadTypes(&types);
    auto* w = new SymbolConfigDialog(m_doc, typesOk ? &types : nullptr, nullptr,
                                     /*embedded=*/true);
    connect(w, &SymbolConfigDialog::reloadRequested, this, [this, w, loadTypes] {
        syncEditorsToDoc();
        ladderapp::StTypeTable fresh;
        const bool ok = loadTypes(&fresh);
        w->Reload(m_doc, ok ? &fresh : nullptr);
    });
    // 导出勾选 + 读写权限一起写回工程：三个名单只影响对外发布通道
    // （OPC UA 的 Vars 节点 / GetMap 的 opcua.nodes），不动程序与 Modbus 地址表。
    connect(w, &SymbolConfigDialog::symbolConfigChanged, this,
            [this](const QStringList& exclude, const QStringList& readOnly,
                   const QStringList& readWrite, const QStringList& writeOnly) {
                ladderapp::SymbolExportConfig cfg;
                for (const QString& s : exclude) cfg.exclude.push_back(s.toStdString());
                for (const QString& s : readOnly) cfg.readOnly.push_back(s.toStdString());
                for (const QString& s : readWrite)
                    cfg.readWrite.push_back(s.toStdString());
                for (const QString& s : writeOnly)
                    cfg.writeOnly.push_back(s.toStdString());
                if (cfg.exclude == m_doc.symbols.exclude &&
                    cfg.readOnly == m_doc.symbols.readOnly &&
                    cfg.readWrite == m_doc.symbols.readWrite &&
                    cfg.writeOnly == m_doc.symbols.writeOnly)
                    return;   // 无实质变化（重建表时的回声不算改动）
                m_doc.symbols = std::move(cfg);
                setDirty(true);   // 随工程保存，下载到设备后重建地址空间生效
            });
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("symbol")),
                                     kSymbolsTabName);
    m_tabs->setTabToolTip(
        index, tr("对外导出符号（OPC UA Vars 节点 / LA1 GetMap 节点表）· 勾选发布 + 读写权限；"
                  "结构体/数组展开成子节点"));
    m_tabs->setCurrentIndex(index);
    m_symbolsPage = w;
    m_symbolsW = w;
}

void EditorWindow::closeSymbolsTab()
{
    if (m_symbolsPage == nullptr) return;
    const int index = m_tabs->indexOf(m_symbolsPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_symbolsPage->deleteLater();
    m_symbolsPage = nullptr;
    m_symbolsW = nullptr;
}

//-----------------------------------------------------------------------------
// Alarms tab (definitions on the project side; live state lives on the device
// manager's "Alarms" page)
//-----------------------------------------------------------------------------
void EditorWindow::openAlarmsTab()
{
    if (m_alarmsPage != nullptr) {
        // Declaration table may have changed -> refresh the variable candidates.
        m_alarmsW->Reload(m_doc);
        m_tabs->setCurrentWidget(m_alarmsPage);
        return;
    }
    syncEditorsToDoc();
    auto* w = new AlarmConfigDialog(m_doc, nullptr, /*embedded=*/true);
    connect(w, &AlarmConfigDialog::alarmsChanged, this,
            [this](const ladderapp::AlarmConfig& cfg) {
                m_doc.alarms = cfg;
                setDirty(true);   // saved with the project; evaluated by the device after download
            });
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("alarm")),
                                     kAlarmsTabName);
    m_tabs->setTabToolTip(
        index, tr("报警定义（随工程保存）：监视变量 / 条件 / 阈值 / 回差 / 延时 / 等级；"
                  "活动状态与历史在设备管理器「报警」页"));
    m_tabs->setCurrentIndex(index);
    m_alarmsPage = w;
    m_alarmsW = w;
}

void EditorWindow::closeAlarmsTab()
{
    if (m_alarmsPage == nullptr) return;
    const int index = m_tabs->indexOf(m_alarmsPage);
    if (index >= 0) m_tabs->removeTab(index);
    m_alarmsPage->deleteLater();
    m_alarmsPage = nullptr;
    m_alarmsW = nullptr;
}

//-----------------------------------------------------------------------------
// Recipes tab (read current values / write the whole recipe; LA1 GetVars/SetVars)
//-----------------------------------------------------------------------------
void EditorWindow::openRecipesTab()
{
    if (m_recipesPage != nullptr) {
        if (!m_recipesW->HasUnappliedEdits()) m_recipesW->Reload(m_doc);
        m_tabs->setCurrentWidget(m_recipesPage);
        return;
    }
    syncEditorsToDoc();
    auto* w = new RecipeDialog(m_doc, ensureDeviceManager(), nullptr, /*embedded=*/true);
    connect(w, &RecipeDialog::recipesChanged, this,
            [this](const ladderapp::RecipeConfig& cfg) {
                m_doc.recipes = cfg;
                setDirty(true);
            });
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("recipe")),
                                     kRecipesTabName);
    m_tabs->setTabToolTip(
        index, tr("配方（随工程保存）：配方组共享一张参数表，组内每条配方是一组值；"
                  "可读取设备当前值，也可把一条配方写入设备"));
    m_tabs->setCurrentIndex(index);
    m_recipesPage = w;
    m_recipesW = w;
}

void EditorWindow::closeRecipesTab()
{
    if (m_recipesPage == nullptr) return;
    const int index = m_tabs->indexOf(m_recipesPage);
    if (index >= 0) m_tabs->removeTab(index);
    m_recipesPage->deleteLater();
    m_recipesPage = nullptr;
    m_recipesW = nullptr;
}

//-----------------------------------------------------------------------------
// Visualization tab (page editing + online preview; no WebVisu)
//-----------------------------------------------------------------------------
void EditorWindow::openVisualizationTab()
{
    if (m_visuPage != nullptr) {
        if (!m_visuW->HasUnappliedEdits())
            m_visuW->Reload(m_doc);
        m_tabs->setCurrentWidget(m_visuPage);
        return;
    }
    syncEditorsToDoc();
    auto* w = new VisualizationDialog(m_doc, ensureDeviceManager(), nullptr,
                                      /*embedded=*/true);
    connect(w, &VisualizationDialog::visualizationChanged, this,
            [this](const ladderapp::VisualizationConfig& cfg) {
                m_doc.visualizations = cfg;
                setDirty(true);
            });
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("visu")),
                                     kVisuTabName);
    m_tabs->setTabToolTip(
        index, tr("可视化画面（随工程保存）：拖元素布画面、绑变量；勾「在线预览」按 500ms "
                  "轮询设备值（报警表/横幅轮询 GetAlarms），按钮点击写一次值"));
    m_tabs->setCurrentIndex(index);
    m_visuPage = w;
    m_visuW = w;
}

void EditorWindow::closeVisualizationTab()
{
    if (m_visuPage == nullptr) return;
    const int index = m_tabs->indexOf(m_visuPage);
    if (index >= 0) m_tabs->removeTab(index);
    m_visuPage->deleteLater();
    m_visuPage = nullptr;
    m_visuW = nullptr;
}

//-----------------------------------------------------------------------------
// 本地高速IO 页签（CPU 本体 X/Y 端子与高速通道组态；随工程 localHsio 段保存）
//-----------------------------------------------------------------------------
void EditorWindow::openLocalHsioTab()
{
    if (m_hsioPage != nullptr) {
        // 已打开时直接切到前台，不再盲目 Reload 覆盖用户尚未保存的勾选修改
        m_tabs->setCurrentWidget(m_hsioPage);
        return;
    }
    syncEditorsToDoc();
    auto* w = new LocalHsioPanel(this);
    w->Load(m_doc.localHsio);
    connect(w, &LocalHsioPanel::changed, this, [this] { setDirty(true); });
    // 状态页 RUN/STOP -> 仿真器启停（组态改动已在 changed 里置脏，启动时
    // hsioStartSimulation 用的是文档最新值）
    connect(w, &LocalHsioPanel::runToggled, this,
            [this](bool on) { hsioStartSimulation(on); });
    // 页签若开着，运行开关的文案要与既有仿真态一致（重开页签时按钮回默认 RUN）
    if (m_hsioSim != nullptr && m_hsioSim->Running())
        w->SetRunButton(true);
    const int index = m_tabs->addTab(w, AppIcons::Get(QStringLiteral("hsio")),
                                     kHsioTabName);
    m_tabs->setTabToolTip(
        index, tr("CPU 本体 X0–X7 / Y0–Y3 端子、高速计数器、PWM、输入滤波与"
                  "停止后输出状态 · 随工程 localHsio 段保存"));
    m_tabs->setCurrentIndex(index);
    m_hsioPage = w;
    m_hsioW = w;
}

void EditorWindow::closeHsioTab()
{
    if (m_hsioPage == nullptr) return;
    const int index = m_tabs->indexOf(m_hsioPage);
    if (index >= 0)
        m_tabs->removeTab(index);
    m_hsioPage->deleteLater();
    m_hsioPage = nullptr;
    m_hsioW = nullptr;
}

// 配置页签 -> 文档（保存/检查/调试前统一拉取；EtherCAT 仅在有未应用编辑时落笔）
void EditorWindow::syncConfigTabs()
{
    if (m_globalsW != nullptr)
        m_doc.globals = m_globalsW->Result();
    if (m_tasksW != nullptr)
        m_doc.tasks = m_tasksW->Result();
    if (m_hsioW != nullptr)
        m_doc.localHsio = m_hsioW->Result();
    if (m_ecPage != nullptr && m_ecDirty)
        applyEtherCatPage();
    if (m_motionPage != nullptr && m_motionDirty)
        applyMotionPage();
    if (m_netTopoPage != nullptr && m_netTopoDirty)
        applyNetTopologyPage();
    if (m_retainW != nullptr)
        m_retainW->ApplyTo(m_doc);   // 页签是同一份标记的编辑视图，落笔即生效
}

//-----------------------------------------------------------------------------
// EtherCAT 配置 + IO 登记
//-----------------------------------------------------------------------------
void EditorWindow::applyEtherCatPage()
{
    if (m_ecW == nullptr) {
        m_ecDirty = false;
        return;
    }
    QString why;
    if (!m_ecW->Validate(&why)) {
        statusBar()->showMessage(tr("EtherCAT 配置未应用：%1").arg(why), 8000);
        return;
    }
    const ladderapp::IoConfig io = m_ecW->ioResult();
    // 通道表合不合法只有一份口径：装载期那套（ProjectDoc 读 io 段）。这里拿当前
    // 工程换掉 io 段存一遍再读回来，读回来说"不合法"就不落笔 —— 存下一份运行时
    // 装不上的组态，等于把错误推到现场去查。
    ladderapp::ProjectDoc probe = m_doc;
    probe.io = io;
    std::string saveErr, loadErr;
    const std::string text = probe.SaveToString(&saveErr);
    ladderapp::ProjectDoc back;
    if (text.empty() || !ladderapp::ProjectDoc::LoadFromString(text, back, loadErr)) {
        // 原来这里只在报错文本里**含 "io"** 时才拒绝，其余失败一律往下走到
        // "m_doc.io = io" 把组态落进去 —— 也就是"存都存不进去 / 读不回来"的配置
        // 反而被应用了，错误被推到现场才炸。既然这一趟往返的唯一目的就是确认
        // "这份 io 段运行时装得上"，任何失败都该拒落，措辞上区分"io 不合法"
        // 与"序列化/反序列化本身出错"即可。
        const std::string msg = loadErr.empty() ? saveErr : loadErr;
        const bool ioRelated = msg.find("io") != std::string::npos;
        statusBar()->showMessage(
            ioRelated
                ? tr("I/O 组态无效，未应用：%1").arg(QString::fromStdString(msg))
                : tr("组态未应用（工程序列化/反序列化失败）：%1")
                      .arg(QString::fromStdString(msg)),
            8000);
        return;
    }
    m_doc.io = io;
    // 这一页只编"轴表 / IO 位 / ESI / 映像 I/O"，运动组态（轴组、凸轮表）在运动组态
    // 页签里编。result() 只回填它自己那几段，直接整体赋值会把 groups/camTables 抹成
    // 空 —— 表现就是"点一次应用到工程，工程里的轴组/凸轮表静默消失"。这两段从
    // 当前文档带过来，谁编的谁负责。
    ladderapp::EtherCatConfig cfg = m_ecW->result();
    cfg.groups = m_doc.ethercat.groups;
    cfg.camTables = m_doc.ethercat.camTables;
    applyEtherCat(cfg);
    m_ecDirty = false;
    statusBar()->showMessage(tr("EtherCAT 配置已应用到工程"), 4000);
}

void EditorWindow::applyEtherCat(const ladderapp::EtherCatConfig& cfg)
{
    m_doc.ethercat = cfg;
    for (const auto& [name, tab] : m_pouTabs) {
        (void)name;
        if (tab.lang != ladderapp::PouLanguage::Ld) continue;
        if (auto* mc = qobject_cast<MainControl*>(tab.editor))
            mc->ProgramChanged();  // 重建 IO 列表（清除已不在配置中的旧登记项）
    }
    registerEtherCatIo();
    m_explorer->Rebuild(m_doc);
    setDirty(true);
    syncMonitor();
}

void EditorWindow::registerEtherCatIo()
{
    m_registeredIo.clear();
    auto add = [this](const std::string& name, int type) {
        if (!name.empty())
            m_registeredIo.push_back({name, type});
    };
    for (const auto& a : m_doc.ethercat.axes) {
        const auto vars = ladderapp::AxisStatusVars(a.name);
        add(vars[0], IO_TYPE_GENERAL);          // AXi_ACT_POS (int)
        add(vars[1], IO_TYPE_GENERAL);          // AXi_ACT_SPD (int)
        add(vars[2], IO_TYPE_INTERNAL_RELAY);   // AXi_BUSY   (bool)
        add(vars[3], IO_TYPE_INTERNAL_RELAY);   // AXi_DONE
        add(vars[4], IO_TYPE_INTERNAL_RELAY);   // AXi_ERR
        add(vars[5], IO_TYPE_INTERNAL_RELAY);   // AXi_HOMED
    }
    for (const auto& b : m_doc.ethercat.ioBits) {
        add(b.name, b.input ? IO_TYPE_DIG_INPUT : IO_TYPE_DIG_OUTPUT);
    }
    syncRegisteredIo();
}

void EditorWindow::syncRegisteredIo()
{
    for (const auto& [pouName, tab] : m_pouTabs) {
        (void)pouName;
        if (tab.lang != ladderapp::PouLanguage::Ld) continue;
        auto* mc = qobject_cast<MainControl*>(tab.editor);
        if (mc == nullptr) continue;
        PlcProgram* plc = mc->GetProg();
        bool changed = false;
        for (const auto& [name, type] : m_registeredIo)
            changed = AppendIoEntry(plc, name, type) || changed;
        if (changed)
            mc->RefreshControlsToSettings();
    }
}

namespace {

//-----------------------------------------------------------------------------
// IR 级库导出：把 FB/FUNCTION 编译成 IR 体（库管理器"创建库"的 IR 级选项）
//-----------------------------------------------------------------------------
// 与 checkSyntax 同一条编译路径（LoadProjectTypeTable + CompileFbBatch），导出的
// 编译产物与检查/装载期看到的完全一致。PROGRAM 不进库，names 只应含 FB/FUNCTION。
// 只收集被导出 POU 自己的编译诊断：工程里其他 POU 编不过（与本次导出无关）不该
// 挡住一个本身完好的 POU 出库 —— 但它调用的 POU 编不出来时，它的名字就不会出现在
// builds 里，错误仍然会落到它头上。
bool CompilePouIrBodiesFor(const ladderapp::ProjectDoc& doc, const std::string& projDir,
                           int cycleUs, const std::vector<std::string>& names,
                           std::map<std::string, IrPouExport>& out,
                           std::vector<std::string>& errs)
{
    out.clear();
    errs.clear();
    ladderapp::StTypeTable types;
    {
        QString incErr;
        std::vector<ladderapp::StError> terrs;
        if (!LoadProjectTypeTable(doc, projDir, types, &incErr, &terrs)) {
            if (!incErr.isEmpty()) errs.push_back(incErr.toStdString());
            for (const auto& e : terrs) errs.push_back("类型: " + e.message);
            return false;
        }
    }
    std::vector<const ladderapp::PouDoc*> fbPous;
    for (const auto& p : doc.pous)
        if (p.kind != ladderapp::PouKind::Program) fbPous.push_back(&p);
    std::vector<std::pair<std::string, std::string>> extDeclsList;
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(doc))
        extDeclsList.push_back({n, t});
    const FbBatch fb = CompileFbBatch(fbPous, projDir, &types, cycleUs, &extDeclsList,
                                      &doc);
    for (const auto& n : names) {
        const auto it = fb.builds.find(n);
        if (it != fb.builds.end() && it->second.ok) {
            IrPouExport ex;
            ex.ir.ops = it->second.ops;
            // 体尾 END_OF_PROGRAM 剥掉、体内 255（IL 的 RET）改写成体尾跳转。
            // ST 产物本身不带、LD/IL 产物带 —— 统一整理一次，装载期再做一遍（幂等）。
            PreparePouBodyForInline(&ex.ir.ops);   // 本文件的匿名命名空间里（见上方定义）
            ex.retVar = it->second.retVar;    // FUNCTION 返回值（ST 恒为 POU 名）
            ex.retType = it->second.retType;
            out[n] = std::move(ex);
            continue;
        }
        bool named = false;
        for (const auto& [pouName, line, msg] : fb.errors) {
            if (pouName.toStdString() != n) continue;
            errs.push_back(n + ": " + msg.toStdString());
            named = true;
        }
        if (!named)
            errs.push_back(n + ": 编译失败（不是可导出的 FB/FUNCTION，或其调用的 POU 不可用）");
    }
    return errs.empty();
}

} // namespace

//-----------------------------------------------------------------------------
// F7 语法检查（全工程多语言）
//-----------------------------------------------------------------------------
void EditorWindow::checkSyntax()
{
    // N7：同步全工程编译提供忙态光标与状态栏反馈（RAII 保证所有早退路径恢复）
    struct WaitCursorGuard {
        bool active{false};
        WaitCursorGuard() {
            if (QApplication::instance() != nullptr) {
                QApplication::setOverrideCursor(Qt::WaitCursor);
                active = true;
            }
        }
        ~WaitCursorGuard() {
            if (active) QApplication::restoreOverrideCursor();
        }
    } waitGuard;
    if (statusBar() != nullptr) statusBar()->showMessage(tr("正在检查全工程语法…"));
    syncEditorsToDoc();
    m_msgs->Clear();
    int errCount = 0;

    // 0) 工程 TYPE 数据类型声明（ST POU 编译共用；内置 AXIS_REF/AXIS_GROUP_REF
    //    随类型表一并可见）
    ladderapp::StTypeTable types;
    {
        std::vector<ladderapp::StError> terrs;
        QString incErr;
        if (!LoadProjectTypeTable(m_doc, ProjDirOf(m_filePath), types, &incErr, &terrs)) {
            if (!incErr.isEmpty()) {
                m_msgs->AddMessage(MessagePanel::Error,
                                   tr("类型: %1").arg(incErr.trimmed()),
                                   kTypesTabName, 0, QString(),
                                   MessagePanel::Precompile);
                ++errCount;
            }
            for (const auto& e : terrs) {
                m_msgs->AddMessage(MessagePanel::Error,
                                   tr("类型(%1): %2").arg(e.line).arg(
                                       QString::fromStdString(e.message)),
                                   kTypesTabName, e.line, QString(),
                                   MessagePanel::Precompile);
                ++errCount;
            }
        }
    }

    // 0.5) CONFIGURATION 源。它只在装载期生效（实例化 / 配置级全局并入 / 调度表派生
    //      都在 RuntimeEngine 那条链上），但**拒绝的原因必须在这里就能看见**：否则
    //      用户面对的只有"启动调试失败（代码 5）"，逐条诊断落在 stderr。
    //      判据与 RuntimeEngine 同源：先 {#include} 展开，再 ParseConfiguration，
    //      最后查实例引用的 POU 是不是 ST PROGRAM。
    if (!m_doc.configText.empty()) {
        const std::string projDir = ProjDirOf(m_filePath);
        ladderapp::StIncludeMap cfgInc("CONFIGURATION");
        if (!cfgInc.Expand(m_doc.configText, projDir, projDir)) {
            for (const auto& d : cfgInc.diags()) {
                m_msgs->AddMessage(MessagePanel::Error,
                                   tr("配置: %1").arg(QString::fromStdString(d.message)),
                                   kConfigTabName, 0, QString(),
                                   MessagePanel::Precompile);
                ++errCount;
            }
        } else {
            ladderapp::StConfiguration cfg;
            std::vector<ladderapp::StError> cerrs;
            if (!ladderapp::StEngine::ParseConfiguration(cfgInc.text(), cfg, &types,
                                                          &cerrs)) {
                for (const auto& e : cerrs) {
                    const auto [line, msg] =
                        StDiagEntry(cfgInc, e.line, e.col,
                                    QString::fromStdString(e.message));
                    m_msgs->AddMessage(MessagePanel::Error, msg, kConfigTabName,
                                       line, QString(), MessagePanel::Precompile);
                    ++errCount;
                }
            }
            std::vector<const ladderapp::StConfigInstance*> insts;
            for (const auto& in : cfg.instances) insts.push_back(&in);
            for (const auto& r : cfg.resources)
                for (const auto& in : r.instances) insts.push_back(&in);
            for (const auto* in : insts) {
                const ladderapp::PouDoc* p = m_doc.FindPou(in->pou);
                QString why;
                if (p == nullptr)
                    why = tr("实例 '%1' 引用的 '%2' 不是本工程的 POU")
                              .arg(QString::fromStdString(in->name),
                                   QString::fromStdString(in->pou));
                else if (p->kind != ladderapp::PouKind::Program)
                    why = tr("实例 '%1' 引用的 '%2' 不是 PROGRAM")
                              .arg(QString::fromStdString(in->name),
                                   QString::fromStdString(in->pou));
                else if (p->language != ladderapp::PouLanguage::St)
                    // 与装载期同口径：其它语言的符号表分不出局部与全局，改名会连
                    // 全局一起改，所以是拒绝而不是硬做
                    why = tr("实例 '%1' 引用的 '%2' 是 %3；实例化本版本只支持 ST PROGRAM")
                              .arg(QString::fromStdString(in->name),
                                   QString::fromStdString(in->pou),
                                   QString::fromUtf8(ladderapp::PouLangName(
                                       p->language)));
                if (why.isEmpty()) continue;
                const auto [line, msg] = StDiagEntry(cfgInc, in->line, in->col, why);
                m_msgs->AddMessage(MessagePanel::Error, msg, kConfigTabName,
                                   line, QString(), MessagePanel::Precompile);
                ++errCount;
            }
        }
    }

    // 1) 共享变量全集（PROGRAM 外部变量）：IO 位 + 轴变量 + 全局变量 + 各 POU
    //    声明变量 + 各 LD POU 符号 + FB 实例前缀变量
    std::set<std::string> extSet;
    for (const auto& b : m_doc.ethercat.ioBits) extSet.insert(b.name);
    for (const auto& a : m_doc.ethercat.axes) {
        extSet.insert(a.name);  // AXIS_REF 实例（成员访问只需基名）
        for (const auto& v : ladderapp::AxisStatusVars(a.name))
            extSet.insert(v);
    }
    for (const auto& g : m_doc.ethercat.groups)
        extSet.insert(g.name);  // AXIS_GROUP_REF 实例
    for (const auto& g : m_doc.globals) extSet.insert(g.name);
    for (const auto& p : m_doc.pous) {
        for (const auto& v : p.vars) extSet.insert(v.name);
    }

    // 2) 先编 FB/FUNCTION（含标准库）：{#include} 展开 + 按依赖顺序编译（前向引用 ——
    //    被调方在源码里写在后面对编译器不再是错误）。接口供实例前缀变量推导与
    //    POU 互调签名表，路径与 runtime::LoadAndCompile 的 FB 段同构。
    std::vector<const ladderapp::PouDoc*> fbPous;
    for (const auto& p : m_doc.pous)
        if (p.kind != ladderapp::PouKind::Program) fbPous.push_back(&p);
    // extDecls 要给进去：非 ST 的 FB/FUNCTION 编译时 IL 要类型分流、FBD 要严格模式
    // 的可见变量表（不给就退化成"名字照写"，与装载期结论不一致）。
    std::vector<std::pair<std::string, std::string>> extDeclsList;
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(m_doc)) extDeclsList.push_back({n, t});
    const FbBatch fb = CompileFbBatch(fbPous, ProjDirOf(m_filePath), &types,
                                      m_doc.ethercat.cycleUs, &extDeclsList,
                                      &m_doc);
    for (size_t i = 0; i < fb.errors.size(); ++i) {
        const auto& [pouName, line, msg] = fb.errors[i];
        // element：SFC 的画布图元 id（FB/FUNCTION 也能用 SFC 写，别丢了定位）
        const QString elem =
            i < fb.errorElements.size() ? fb.errorElements[i] : QString();
        m_msgs->AddMessage(MessagePanel::Error, tr("%1(%2): %3").arg(pouName).arg(line).arg(msg),
                           pouName, line, elem, MessagePanel::Precompile);
        ++errCount;
    }
    for (const auto& [pouName, line, msg] : fb.warnings)
        m_msgs->AddMessage(MessagePanel::Warning, tr("%1(%2): %3").arg(pouName).arg(line).arg(msg),
                           pouName, line, QString(), MessagePanel::Precompile);
    const std::map<std::string, PouBuild>& fbBuilds = fb.builds;
    const ladderapp::StPouCatalog& catalog = fb.catalog;
    const std::map<std::string, ladderapp::StLinkedPou>& linked = fb.linked;

    // 3) 逐 LD POU 编译（符号表入共享变量集，ops 供 ST_CALL 校验）
    std::vector<std::pair<std::string, std::vector<ladderapp::IrOp>>> ldOps;
    for (const auto& p : m_doc.pous) {
        if (p.language != ladderapp::PouLanguage::Ld) continue;
        // 任务名清单要活到编译结束：取临时量地址成不了左值
        const std::vector<std::string> taskNames = TaskNamesOf(m_doc);
        PouBuild b = BuildPou(p, {}, m_doc.ethercat.cycleUs, &types, nullptr, ProjDirOf(m_filePath), &taskNames);
        for (const auto& [line, msg] : b.errors) {
            m_msgs->AddMessage(MessagePanel::Error,
                               tr("%1(%2): %3")
                                   .arg(QString::fromStdString(p.name))
                                   .arg(line)
                                   .arg(msg),
                               QString::fromStdString(p.name), line, QString(),
                               MessagePanel::Precompile);
            ++errCount;
        }
        if (!b.ok) continue;
        for (const auto& s : b.ldIr.symbols) extSet.insert(s.name);
        ldOps.emplace_back(p.name, std::move(b.ops));
    }
    for (const auto& [ldName, ops] : ldOps) {
        for (const auto& op : ops) {
            if (op.op != ladderapp::ir::OP_ST_CALL || op.literal != 0) continue;
            const auto it = fbBuilds.find(op.name1);
            if (it == fbBuilds.end()) {
                m_msgs->AddMessage(MessagePanel::Error,
                                   tr("ST_CALL 引用了不存在或未编译的 POU '%1'")
                                       .arg(QString::fromStdString(op.name1)),
                                   QString::fromStdString(ldName), 0, QString(),
                                   MessagePanel::Precompile);
                ++errCount;
                continue;
            }
            for (const auto& v : it->second.inputs) extSet.insert(op.name2 + "_" + v);
            for (const auto& v : it->second.outputs) extSet.insert(op.name2 + "_" + v);
            // VAR_IN_OUT 同样是实例前缀变量；漏掉它会让 PROGRAM 引用 实例_IN_OUT名
            // 时报"未声明变量"，而 runtime::LoadAndCompile 却把它加进了外部集
            for (const auto& v : it->second.inOuts) extSet.insert(op.name2 + "_" + v);
        }
    }
    // LD 段的链接期校验：未定义被调 / 调用环 / 重复形参 / FB 缺实例名
    for (const auto& [ldName, ldOpVec] : ldOps)
        errCount += CheckLink(ldName, ldOpVec, linked, m_msgs, MessagePanel::Precompile);

    // 外部变量带类型：IL 的声明表要靠类型做分流，ST/SFC 只用名字（列表内容与
    // 只有名字时逐字节一致，顺序也保持 extSet 的顺序）
    std::map<std::string, std::string> typeOfExt;   // 小写名 -> 类型
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(m_doc)) {
        std::string ln;
        ln.reserve(n.size());
        for (char c : n)
            ln += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        typeOfExt.emplace(std::move(ln), t);
    }
    std::vector<std::pair<std::string, std::string>> extDecls;
    extDecls.reserve(extSet.size());
    for (const auto& n : extSet) {
        std::string ln;
        ln.reserve(n.size());
        for (char c : n)
            ln += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const auto it = typeOfExt.find(ln);
        extDecls.emplace_back(n, it == typeOfExt.end() ? std::string() : it->second);
    }

    // 4) 逐 PROGRAM POU 按语言编译（LD 已在步骤 3 编译）
    for (const auto& name : m_doc.ProgramOrder()) {
        const ladderapp::PouDoc* pou = m_doc.FindPou(name);
        if (pou == nullptr || pou->kind != ladderapp::PouKind::Program) continue;
        if (pou->language == ladderapp::PouLanguage::Ld) continue;
        const std::vector<std::string> taskNames = TaskNamesOf(m_doc);
        PouBuild b = BuildPou(*pou, extDecls, m_doc.ethercat.cycleUs, &types,
                              &catalog, ProjDirOf(m_filePath), &taskNames);
        // 图形页：把出错画布元素的 id 收起来，循环后一次性下发（FBD 红框、SFC 红点；
        // element-id conventions match each side's double-click resolution - a jump that fails to highlight means the two rules forked)
        QStringList graphErrIds;
        for (size_t i = 0; i < b.errors.size(); ++i) {
            const int line = b.errors[i].first;
            const QString elem =
                i < b.errorElements.size() ? b.errorElements[i] : QString();
            if ((pou->language == ladderapp::PouLanguage::Fbd ||
                 pou->language == ladderapp::PouLanguage::Sfc) && !elem.isEmpty())
                graphErrIds << elem;
            m_msgs->AddMessage(MessagePanel::Error,
                               tr("%1(%2): %3")
                                   .arg(QString::fromStdString(pou->name))
                                   .arg(line)
                                   .arg(b.errors[i].second),
                               QString::fromStdString(pou->name), line, elem,
                               MessagePanel::Precompile);
            ++errCount;
        }
        {
            // m_pouTabs 按 QString 键；POU 名在文档侧是 std::string，不换算的话
            // std::map<QString, …>::find 直接编不过（与其余调用点同一写法）
            const auto tit = m_pouTabs.find(QString::fromStdString(pou->name));
            if (tit != m_pouTabs.end()) {
                if (auto* fe = qobject_cast<FbdEditor*>(tit->second.editor))
                    fe->SetNodeErrors(graphErrIds);
                else if (auto* se = qobject_cast<SfcEditor*>(tit->second.editor))
                    se->SetMarkedElements(graphErrIds);
            }
        }
        // 警告不计入错误数（死图/不可达步是"值得改"，不是"编不过"）
        for (const auto& [line, msg] : b.warnings)
            m_msgs->AddMessage(MessagePanel::Warning,
                               tr("%1(%2): %3")
                                   .arg(QString::fromStdString(pou->name))
                                   .arg(line)
                                   .arg(msg),
                               QString::fromStdString(pou->name), line, QString(),
                               MessagePanel::Precompile);
        // {disable code generation} 的 PROGRAM 没有执行体：装载期不接受它当执行段
        if (b.ok && b.declarationOnly) {
            m_msgs->AddMessage(MessagePanel::Error,
                               tr("PROGRAM 只有声明没有实现（源码位于 {disable code "
                                  "generation} 段内），不能作为执行段装入"),
                               QString::fromStdString(pou->name), 0, QString(),
                               MessagePanel::Precompile);
            ++errCount;
        }
        // 链接期错误（未定义被调 POU / 调用环 / 重复形参 / FB 缺实例名）在这里就要
        // 报出来：语法过但展不开，装载阶段同样会 rc=3 失败，编辑器不能显示"通过"。
        if (b.ok) errCount += CheckLink(pou->name, b.ops, linked, m_msgs,
                                        MessagePanel::Precompile);
    }

    if (errCount == 0) {
        m_msgs->AddMessage(MessagePanel::Info,
                           tr("语法检查通过（%1 个 POU）").arg(m_doc.pous.size()),
                           QString(), 0, QString(), MessagePanel::Precompile);
        statusBar()->showMessage(tr("语法检查通过"), 5000);
    } else {
        statusBar()->showMessage(tr("语法检查：%1 个错误").arg(errCount), 5000);
    }
    // 结果要看得见：与调试面板同区堆叠时把消息页置前（否则检查完看不到任何输出）
    if (QDockWidget* msg = findChild<QDockWidget*>(QStringLiteral("msgDock"))) {
        msg->show();
        msg->raise();
    }
}

//-----------------------------------------------------------------------------
// ST 支持刷新（补全词表 + ST_CALL 目录），300ms debounce
//-----------------------------------------------------------------------------
void EditorWindow::refreshStSupport()
{
    syncEditorsToDoc(/*activeTabOnly=*/m_stSupportSyncedAll);
    m_stSupportSyncedAll = true;

    QList<StCallPouInfo> cat;
    QStringList words;
    // 未声明变量检测的符号表。与 words 分开：words 是"能补全出来的候选"
    // （含关键字/类型/POU 名），m_scope 要的是"哪些名字确实是变量"，
    // 两者口径不同，混在一起会把关键字/类型名当成"已声明变量"从而永远查不出
    // 漏检，也无法区分"未声明变量"与"关键字"。
    VarScope scope;
    QStringList declaredNames;
    // 全局侧名字单独记一份（与 declaredNames 同一遍收，不会漂移）：输入助手要把符号
    // 按作用域拆成"局部/全局"两组，这里收的就是"全局"那一侧（全局表 + EtherCAT I/O +
    // 轴/组状态 + 库全局）。各 POU 自己的局部名不在这里，按页签现算（localVarNamesOf）。
    QStringList globalNames;
    QStringList nonVarNames;
    QMap<QString, QStringList> instMembers;  // FB 实例名 -> 成员
    // 梯形图各 POU 的操作数名（= 该 POU 编译出的 IR 符号）。符号表定型后
    // 据此算"哪些操作数没声明"，供 LD 画布画红色波浪线
    QMap<QString, QStringList> ldOperands;
    std::map<std::string, std::pair<std::vector<std::string>,
                                    std::vector<std::string>>>
        ifaces;  // POU 名 -> (inputs, outputs)

    // TYPE 声明（解析失败不影响补全；类型名照常进词表）。内置运动控制类型
    // AXIS_REF/AXIS_GROUP_REF 永远在表里（成员补全/未声明检测依赖它们）。
    ladderapp::StTypeTable types;
    std::vector<ladderapp::StError> terrs;
    LoadProjectTypeTable(m_doc, ProjDirOf(m_filePath), types, nullptr, &terrs);
    // 项目 FB/FUNCTION 的接口：批量编译（{#include} 展开 + 按依赖顺序，前向引用不再是
    // 错误）。失败不报错——补全尽力而为，真编译错误由 F7/启动调试给出。
    std::vector<const ladderapp::PouDoc*> fbPous;
    for (const auto& p : m_doc.pous)
        if (p.kind != ladderapp::PouKind::Program) fbPous.push_back(&p);
    std::vector<std::pair<std::string, std::string>> extDeclsList;
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(m_doc)) extDeclsList.push_back({n, t});
    // 按 FB/FUNCTION 内容与类型/外部声明指纹缓存 CompileFbBatch 结果：编辑 PROGRAM 时
    // 指纹不变，直接复用上次编译结果，避免每次 300ms 防抖重复全量重编。
    const std::string projDir = ProjDirOf(m_filePath);
    std::string fbKey;
    fbKey.reserve(1024);
    fbKey.append(projDir).push_back('\x1e');
    fbKey.append(std::to_string(m_doc.ethercat.cycleUs)).push_back('\x1e');
    fbKey.append(m_doc.stTypes).push_back('\x1e');
    for (const auto& [n, t] : extDeclsList) {
        fbKey.append(n).push_back(':');
        fbKey.append(t).push_back(';');
    }
    fbKey.push_back('\x1e');
    for (const auto& l : m_doc.libraries) {
        fbKey.append(l.name).push_back('@');
        fbKey.append(l.version).push_back(':');
        fbKey.append(l.file).push_back(';');
    }
    fbKey.push_back('\x1e');
    for (const ladderapp::PouDoc* p : fbPous) {
        fbKey.append(p->name).push_back('|');
        fbKey.append(std::to_string(static_cast<int>(p->kind))).push_back('|');
        fbKey.append(std::to_string(static_cast<int>(p->language))).push_back('|');
        fbKey.append(p->text).push_back('|');
        for (const auto& v : p->vars) {
            fbKey.append(v.cls).push_back(',');
            fbKey.append(v.name).push_back(',');
            fbKey.append(v.type).push_back(',');
            fbKey.append(v.initText).push_back(';');
        }
        if (p->language == ladderapp::PouLanguage::Ld) fbKey.append(p->ladder.dump());
        else if (p->language == ladderapp::PouLanguage::Fbd) fbKey.append(p->fbd.dump());
        else if (p->language == ladderapp::PouLanguage::Sfc) fbKey.append(p->sfc.dump());
        else if (p->language == ladderapp::PouLanguage::Cfc) fbKey.append(p->cfc.dump());
        fbKey.push_back('\x1f');
    }
    static std::string s_fbCacheKey;
    static FbBatch s_fbCacheVal;
    if (s_fbCacheKey != fbKey) {
        s_fbCacheVal = CompileFbBatch(fbPous, projDir, &types,
                                      m_doc.ethercat.cycleUs, &extDeclsList,
                                      &m_doc);
        s_fbCacheKey = fbKey;
    }
    const FbBatch& fb = s_fbCacheVal;
    // 导入的 POU 归属哪个库：输入助手按库名分组（与 CODESYS 一样，库条目归在
    // 库名下而不是 "Project POUs"），版本号取库的版本
    std::map<std::string, const ladderapp::LibraryRef*> libOfPou;
    for (const auto& l : m_doc.libraries)
        for (const auto& p : l.pous) libOfPou[p] = &l;

    for (const auto& p : m_doc.pous) {
        if (p.kind != ladderapp::PouKind::Program) {
            // 可被调用的 POU（FB / FUNCTION）：**不限语言**。
            // LD / IL / FBD / SFC 写的功能块与函数在装载期同样内联进调用方，所以它们
            // 也必须进梯形图的 ST_CALL 候选表 —— 否则"编得出来却选不到"，等于白支持。
            const auto bit = fb.builds.find(p.name);
            if (bit != fb.builds.end()) {
                const PouBuild& b = bit->second;
                StCallPouInfo info;
                info.name = QString::fromStdString(p.name);
                info.isFunctionBlock = (p.kind == ladderapp::PouKind::FunctionBlock);
                info.callable = true;   // 工程自己的 POU：装载期内联，能链接
                if (info.isFunctionBlock) {
                    for (const auto& v : b.inputs)
                        info.inputs << QString::fromStdString(v);
                    for (const auto& v : b.outputs)
                        info.outputs << QString::fromStdString(v);
                    for (const auto& v : b.inOuts)
                        info.inOuts << QString::fromStdString(v);
                } else {
                    // FUNCTION：形参域 = varDecls（编译器已排除 TEMP/GLOBAL/EXTERNAL）；
                    // 用 declaredVars 会把 VAR_TEMP 列成可绑定入参，与调用侧元数检查矛盾
                    for (const auto& v : b.varDecls)
                        info.inputs << QString::fromStdString(v.name);
                    info.outputs << QString::fromStdString(b.retVar);
                    info.retType = QString::fromStdString(b.retType);
                }
                // 带类型/段/注释的完整接口（输入助手用）：
                //   ST 从声明源码抽（唯一事实源是源码）；其余语言的接口本来就写在
                //   变量表里（那个 POU 没有源码声明段），从 p.vars 取同一份。
                if (p.language == ladderapp::PouLanguage::St) {
                    for (const auto& v : ladderapp::ParseStDecls(p.text).vars) {
                        StCallParamInfo q;
                        q.name = QString::fromStdString(v.name);
                        q.type = QString::fromStdString(v.type);
                        q.dir = QString::fromStdString(
                            ladderapp::StClassKeyword(v.cls));
                        q.comment = QString::fromStdString(v.comment);
                        info.params.push_back(q);
                    }
                    info.doc = LeadingCommentToDoc(QString::fromStdString(p.text));
                } else {
                    for (const auto& v : p.vars) {
                        StCallParamInfo q;
                        q.name = QString::fromStdString(v.name);
                        q.type = QString::fromStdString(v.type);
                        q.dir = QString::fromStdString(
                            ladderapp::StClassKeyword(v.cls));
                        q.comment = QString::fromStdString(v.comment);
                        info.params.push_back(q);
                    }
                }
                const auto libIt = libOfPou.find(p.name);
                info.library = libIt != libOfPou.end()
                                   ? QString::fromStdString(libIt->second->name)
                                   : tr("Project POUs");
                // Data anchor (the filter criterion of the input assistant's
                // "POU" category): do NOT match on the library text - that is a
                // tr string and reads differently on an English UI.
                info.isProjectPou = (libIt == libOfPou.end());
                info.group = info.isFunctionBlock ? tr("功能块") : tr("函数");
                info.version = libIt != libOfPou.end()
                                   ? QString::fromStdString(libIt->second->version)
                                   : QStringLiteral("Project, 0.1.0");
                cat.push_back(std::move(info));
                ifaces[p.name] = {b.inputs, b.outputs};
                for (const auto& v : b.inOuts)
                    ifaces[p.name].first.push_back(v);
            }
        } else if (p.language == ladderapp::PouLanguage::St) {
            // 词法级变量收集（PROGRAM 语法错误也尽力提供补全）
            for (const auto& v : ladderapp::StEngine::CollectDeclaredVars(p.text)) {
                words << QString::fromStdString(v);
                declaredNames << QString::fromStdString(v);
            }
        }
        // IL/FBD/SFC 的声明表变量；ST POU 的声明在源码里，上面已收
        for (const auto& v : p.vars) {
            words << QString::fromStdString(v.name);
            declaredNames << QString::fromStdString(v.name);
        }
        words << QString::fromStdString(p.name);      // POU 名可补全
        nonVarNames << QString::fromStdString(p.name);  // 但它不是变量
    }

    // POU 成员（动作/方法/属性/转移）的展平 FUNCTION：fb.catalog 里 ownerFb/baseName
    // 非空的条目就是。LD 调用盒 / FBD POU 块按展平名选成员，输入助手按宿主分组展示。
    {
        QSet<QString> haveNames;
        for (const auto& e : cat) haveNames.insert(e.name);
        for (const auto& sig : fb.catalog) {
            if (sig.ownerFb.empty() || sig.baseName.empty()) continue;
            const QString flat = QString::fromStdString(sig.name);
            if (haveNames.contains(flat)) continue;
            StCallPouInfo info;
            info.name = flat;
            info.isFunctionBlock = false;
            info.callable = true;       // 工程 POU 展平后的成员方法/函数
            const auto toParam = [](const ladderapp::StParamInfo& p) {
                StCallParamInfo q;
                q.name = QString::fromStdString(p.name);
                q.type = QString::fromStdString(p.type);
                q.dir = QStringLiteral("VAR_INPUT");
                return q;
            };
            for (const auto& p : sig.inputs) {
                info.inputs << QString::fromStdString(p.name);
                info.params.push_back(toParam(p));
            }
            // 返回槽（成员原名）作为唯一输出；VOID 成员没有
            if (!sig.retVar.empty())
                info.outputs << QString::fromStdString(sig.retVar);
            info.retType = QString::fromStdString(sig.retType);
            info.library = tr("%1 的成员").arg(
                QString::fromStdString(sig.ownerFb));
            info.group = tr("POU 成员");
            info.version = QStringLiteral("Project, 0.1.0");
            cat.push_back(std::move(info));
            words << flat;
            nonVarNames << flat;
        }
    }

    // 共享变量：全局 + 各 LD POU IR 符号 + ioBits + 轴状态变量
    for (const auto& g : m_doc.globals) {
        words << QString::fromStdString(g.name);
        declaredNames << QString::fromStdString(g.name);
        globalNames << QString::fromStdString(g.name);
    }
    // 与保存路径同一张声明表：这里编出来的 IR 符号要拿去判"未声明的操作数"，
    // 类型表缺席的话 REAL 变量的浮点 Op 就不会出现，两条路径的 IR 会不一致。
    std::vector<std::pair<std::string, std::string>> ldDecls;
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(m_doc))
        ldDecls.push_back({n, t});
    std::vector<LdVarTypeEntry> ldTypeScratch;
    const LdVarTypeTable ldTypes = MakeLdVarTypes(ldDecls, ldTypeScratch);
    // 逐 POU 的 LD IR 符号缓存。这段循环原先每 300 ms 防抖就把**全部** LD POU
    // 重新序列化→CompileLadderToIR→解析 JSON→IrFromJson 一遍，只为拿操作数名；
    // 大工程下逐键打字会被它拖出可感知的延迟。键 = 梯级图 + 周期 + 声明表 +
    // FB 接口表（fbKey），四项任一变化才重编；每个 POU 只留最新一份，内存有界。
    struct LdIrSymCache {
        std::string sig;
        std::vector<std::string> symbols;
        std::vector<std::pair<std::string, QStringList>> instMembers;
    };
    static std::map<std::string, LdIrSymCache> s_ldIrCache;
    std::string ldTypeKey;
    for (const auto& [n, t] : ldDecls) {
        ldTypeKey += n;
        ldTypeKey += '\x1e';
        ldTypeKey += t;
        ldTypeKey += '\x1f';
    }
    for (const auto& p : m_doc.pous) {
        if (p.language != ladderapp::PouLanguage::Ld) continue;
        const std::string sig = p.name + '\x1e' + p.ladder.dump() + '\x1e' +
                                std::to_string(m_doc.ethercat.cycleUs) + '\x1e' +
                                ldTypeKey + '\x1e' + fbKey;
        LdIrSymCache& entry = s_ldIrCache[p.name];
        if (entry.sig != sig) {
            entry.sig.clear();
            entry.symbols.clear();
            entry.instMembers.clear();
            const QByteArray ladderBytes =
                QJsonDocument(JsonToQJsonObject(p.ladder)).toJson(QJsonDocument::Compact);
            const QByteArray pouName = QByteArray::fromStdString(p.name);
            char* irText = CompileLadderToIR(ladderBytes.constData(),
                                             m_doc.ethercat.cycleUs, pouName.constData(),
                                             &ldTypes);
            if (irText != nullptr) {
                json irJson = json::parse(irText, nullptr, false);
                FreeString(irText);
                ladderapp::IrProgram ir;
                std::string err;
                if (!irJson.is_discarded() && ladderapp::IrFromJson(irJson, ir, err)) {
                    for (const auto& s : ir.symbols)
                        entry.symbols.push_back(s.name);
                    // FB 实例成员：ST_CALL 配置 (实例, POU) -> "实例." 点补全
                    for (const auto& op : ir.ops) {
                        if (op.op != ladderapp::ir::OP_ST_CALL || op.literal != 0) continue;
                        const auto it = ifaces.find(op.name1);
                        if (it == ifaces.end()) continue;
                        QStringList members;
                        for (const auto& v : it->second.first)
                            members << QString::fromStdString(v);
                        for (const auto& v : it->second.second)
                            members << QString::fromStdString(v);
                        entry.instMembers.emplace_back(op.name2, std::move(members));
                    }
                    entry.sig = sig;
                }
            }
        }
        for (const auto& s : entry.symbols) {
            words << QString::fromStdString(s);
            // 梯形图的操作数名 = 这个 POU 自己编译出的 IR 符号。先记下来，
            // 等符号表定型后再判哪些没声明（这些**不能**进 declaredNames：
            // 留着的话梯形图里每个触点/线圈都"已声明"，检测彻底失效）
            ldOperands[QString::fromStdString(p.name)] << QString::fromStdString(s);
        }
        for (const auto& [inst, members] : entry.instMembers)
            instMembers[QString::fromStdString(inst)] = members;
    }
    // 上面这轮的 LD 编译诊断不属于任何一次用户触发的检查/编译：不在这里取走，
    // 下一次 F7/调试的 TakeLadderDiagnosticRows() 会把它们当成那次编译的结果。
    (void)TakeLadderDiagnosticRows();
    for (const auto& b : m_doc.ethercat.ioBits) {
        words << QString::fromStdString(b.name);
        declaredNames << QString::fromStdString(b.name);
        globalNames << QString::fromStdString(b.name);
    }
    for (const auto& a : m_doc.ethercat.axes) {
        words << QString::fromStdString(a.name);  // AXIS_REF 实例（AX0.Id 的基名）
        declaredNames << QString::fromStdString(a.name);
        globalNames << QString::fromStdString(a.name);
        for (const auto& v : ladderapp::AxisStatusVars(a.name)) {
            words << QString::fromStdString(v);
            declaredNames << QString::fromStdString(v);
            globalNames << QString::fromStdString(v);
        }
    }
    for (const auto& g : m_doc.ethercat.groups) {
        words << QString::fromStdString(g.name);  // AXIS_GROUP_REF 实例
        declaredNames << QString::fromStdString(g.name);
        globalNames << QString::fromStdString(g.name);
    }
    // TYPE 声明：类型名 + 结构体成员名（补全）。类型名与成员名都不是变量：
    // 放进 declaredNames 会让"引用了不存在的变量"永远查不出来
    for (const auto& [tn, members] : types.structs) {
        words << QString::fromStdString(tn);
        nonVarNames << QString::fromStdString(tn);
        for (const auto& m : members) {
            words << QString::fromStdString(m.name);
            nonVarNames << QString::fromStdString(m.name);
        }
    }
    for (const auto& [en, vals] : types.enums) {
        words << QString::fromStdString(en);
        nonVarNames << QString::fromStdString(en);
        for (const auto& v : vals) nonVarNames << QString::fromStdString(v.first);
    }
    for (const auto& [an, target] : types.aliases) {
        words << QString::fromStdString(an);
        nonVarNames << QString::fromStdString(an);
    }

    // 库带进来的 POU 名不是变量（引用它们是调用）；库自带的全局变量则是真正
    // 可见的变量，要进 declared，否则引用库常量会误报未声明
    for (const auto& l : m_doc.libraries) {
        for (const auto& pn : l.pous)
            nonVarNames << QString::fromStdString(pn);
        for (const auto& gn : l.globals) {
            declaredNames << QString::fromStdString(gn);
            globalNames << QString::fromStdString(gn);
        }
    }
    // 任务名（T1.STOP() 这类调用）
    for (const auto& t : TaskNamesOf(m_doc))
        nonVarNames << QString::fromStdString(t);

    // 符号表定型：未声明检测的"已声明"侧
    declaredNames.removeDuplicates();
    nonVarNames.removeDuplicates();
    scope.AddDeclared(declaredNames);
    // 同一批名字的**类型**（运行值芯片按它挑显示格式：REAL 得带小数）。
    // 走另一条入口是因为类型在 VarDecl 里、名字在 QStringList 里，从头再收一遍
    // 比把 declaredNames 改成 map 波及的下游少（词表/补全都吃 QStringList）。
    {
        std::map<std::string, std::string> typed;
        auto put = [&](const std::string& n, const std::string& t) {
            if (!n.empty()) typed.emplace(n, t);
        };
        for (const auto& p : m_doc.pous)
            for (const auto& v : p.vars) put(v.name, v.type);
        for (const auto& g : m_doc.globals) put(g.name, g.type);
        for (const auto& b : m_doc.ethercat.ioBits) put(b.name, "BOOL");
        for (const auto& a : m_doc.ethercat.axes) {
            put(a.name, "AXIS_REF");
            const auto names = ladderapp::AxisStatusVars(a.name);
            for (size_t i = 0; i < names.size(); ++i)
                put(names[i], i < 2 ? "DINT" : "BOOL");
        }
        for (const auto& g : m_doc.ethercat.groups) put(g.name, "AXIS_GROUP_REF");
        for (const auto& l : m_doc.libraries)
            for (const auto& gn : l.globals) put(gn, "");
        scope.AddDeclaredTyped(typed);
    }
    scope.AddNonVar(nonVarNames);
    m_scope = std::move(scope);
    m_scopeReady = true;

    // 梯形图：符号表定型后才能判操作数有没有声明。逐个 LD POU 算一次，
    // 结果缓存给画布（markUndeclaredForTab 直接取，不再重编 IR）
    m_ldUndeclared.clear();
    for (auto it = ldOperands.cbegin(); it != ldOperands.cend(); ++it) {
        // 本 POU 自己声明的变量也要算（声明表可能刚在编辑器里改过）
        VarScope one = m_scope;
        if (PouDeclPane* decl = declPaneOf(it.key())) {
            QStringList own;
            for (const auto& v : decl->Vars())
                own << QString::fromStdString(v.name);
            one.AddDeclared(own);
        }
        QSet<QString> und;
        for (const QString& op : one.UndeclaredAmong(it.value()))
            und.insert(op.toLower());
        if (!und.isEmpty()) m_ldUndeclared.insert(it.key(), und);
    }

    words.removeDuplicates();
    // 内置标准库（TON/CTU/RS/数学/比较/位运算 + stengine 内建函数）与内置 ST 库
    // （IecStandardLibrary + IecExtensionLibrary）的 StCallPouInfo 均为进程级静态数据
    // （界面语言只在重启后生效）：首次构造并缓存，避免 300ms 防抖每次重跑
    // StandardLibraryCatalog 重建及约 236 次 ParseStDecls / LeadingCommentToDoc。
    // 形参接口从 ST 源码声明抽（与上面工程 ST POU 同一判据），文档取源码头注释。
    // 库私有助手（__ 前缀）不进。注入的是 EditorServices 这一份目录，所以输入助手能按
    // 库名分组选到它们，工具箱「扩展指令/标准库」的 pou: 直插路由也从这里拿接口 ——
    // 两个入口用同一份事实源，不会一个能选一个不能。
    static const QList<StCallPouInfo> kStdCat = StandardLibraryCatalog();
    static const QList<StCallPouInfo> kBuiltinLibCat = [] {
        QList<StCallPouInfo> list;
        for (const auto* lib : { &ladderapp::IecStandardLibrary(),
                                 &ladderapp::IecExtensionLibrary() }) {
            const bool isExt = (lib == &ladderapp::IecExtensionLibrary());
            const QString libLabel = isExt ? EditorWindow::tr("Extension")
                                           : EditorWindow::tr("Standard");
            const QString fbGroup = EditorWindow::tr("功能块");
            const QString fnGroup = EditorWindow::tr("函数");
            const QString verLabel = isExt
                ? EditorWindow::tr("Extension, 1.0.0 (LadderApp - built in)")
                : EditorWindow::tr("Standard, 1.0.0 (LadderApp - built in)");
            for (const auto& p : *lib) {
                const QString n = QString::fromStdString(p.name);
                if (n.startsWith(QStringLiteral("__"))) continue;
                StCallPouInfo info;
                info.name = n;
                info.isFunctionBlock = (p.kind == ladderapp::PouKind::FunctionBlock);
                info.callable = true;   // 内置库 POU：装载期先编库，能链接
                for (const auto& v : ladderapp::ParseStDecls(p.text).vars) {
                    StCallParamInfo q;
                    q.name = QString::fromStdString(v.name);
                    q.type = QString::fromStdString(v.type);
                    q.dir = QString::fromStdString(ladderapp::StClassKeyword(v.cls));
                    q.comment = QString::fromStdString(v.comment);
                    info.params.push_back(q);
                    // 引脚表（inputs/outputs/inOuts）必须跟着一起填：LD 的 ST_CALL
                    // 方块按它画左右引脚和行 0 的能量进/出线，FBD 的 POU 块按它推
                    // 引脚数。只填 params 会让这类方块画成"一个引脚都没有"——能量
                    // 进线跟着不画，走线看着就是断的（Up/Down/PLS/BOUT… 全中）。
                    // 三组名字与上面的 params 同源（同一遍声明解析），不会漂移。
                    if (q.dir == QLatin1String("VAR_INPUT")) info.inputs << q.name;
                    else if (q.dir == QLatin1String("VAR_OUTPUT")) info.outputs << q.name;
                    else if (q.dir == QLatin1String("VAR_IN_OUT")) info.inOuts << q.name;
                }
                info.doc = LeadingCommentToDoc(QString::fromStdString(p.text));
                info.library = libLabel;
                info.group = info.isFunctionBlock ? fbGroup : fnGroup;
                info.version = verLabel;
                list.push_back(std::move(info));
            }
        }
        return list;
    }();
    {
        QSet<QString> seen;
        seen.reserve(cat.size() + kStdCat.size());
        for (const auto& e : cat) seen.insert(e.name);
        for (const auto& e : kStdCat)
            if (!seen.contains(e.name)) cat.push_back(e);
        for (const auto& e : kStdCat) seen.insert(e.name);
        for (const auto& info : kBuiltinLibCat) {
            if (seen.contains(info.name)) continue;
            cat.push_back(info);
            words << info.name;   // ST 补全词表也带上：敲名字能补出来
        }
    }
    EditorServices::SetStCallCatalog(cat);
    // 留一份给 LD 属性框的自动补全（同一次算出来的词表，不再另算一遍）：
    // 库侧经 SetOperandWordsCallback 回来取，见 ldOperandWords
    m_stWords = words;
    // 全局侧词表（输入助手的"全局变量"那一组）：与 declaredNames 同一遍收出来的
    // globalNames，去重后留着；各 POU 的局部名按页签现算（localVarNamesOf）。
    globalNames.removeDuplicates();
    m_globalWords = globalNames;
    for (const auto& [name, tab] : m_pouTabs) {
        if (auto* e = qobject_cast<StPouEditor*>(tab.editor)) {
            e->SetCompletionWords(words);
            e->SetInstanceMembers(instMembers);
        } else if (auto* se = qobject_cast<StEditor*>(tab.editor)) {
            se->SetCompletionWords(words);
            se->SetInstanceMembers(instMembers);
        } else if (auto* fe = qobject_cast<FbdEditor*>(tab.editor)) {
            // 目录刚注入/更新：FBD 页的 POU 块重解析引脚（块构造早于目录注入时
            // 停在"按序号画"的兜底形态；被调 POU 接口改过时这里也一并拉直）
            fe->RefreshPouBlocks();
        }
    }
    if (m_typesEditor != nullptr) {
        m_typesEditor->SetCompletionWords(words);
        m_typesEditor->SetInstanceMembers(instMembers);
    }
    if (m_configEditor != nullptr) {
        // 配置源里要写实例名、WITH 任务名、VAR_GLOBAL 与连接变量名，候选集同类型页
        m_configEditor->SetCompletionWords(words);
        m_configEditor->SetInstanceMembers(instMembers);
    }
    // 符号表变了，各编辑器的红色波浪线要跟着重画
    markUndeclared();
}

//-----------------------------------------------------------------------------
// 未声明变量：红色波浪下划线 + "添加变量"弹窗
//-----------------------------------------------------------------------------
PouDeclPane* EditorWindow::declPaneOf(const QString& pouName) const
{
    const auto it = m_pouTabs.find(pouName);
    if (it == m_pouTabs.end()) return nullptr;
    // ST 页的声明区在 StPouEditor 内部，PouTab::decl 为空
    if (it->second.decl != nullptr) return it->second.decl;
    if (auto* e = qobject_cast<StPouEditor*>(it->second.editor))
        return e->Decl();
    return nullptr;
}

// 某 POU 自己的声明名（输入助手"局部变量"那一组）。来源与符号表同源：ST 的声明在
// 源码声明段里，其余语言在声明表 p.vars 里；声明面板是实时编辑的、可能比文档新，
// 所以并进去 —— 与 LD 未声明检测那条路同一优先级（它也用 decl->Vars()）。
QStringList EditorWindow::localVarNamesOf(const QString& pouName) const
{
    QStringList out;
    for (const auto& p : m_doc.pous) {
        if (QString::fromStdString(p.name) != pouName) continue;
        if (p.language == ladderapp::PouLanguage::St)
            for (const auto& v : ladderapp::StEngine::CollectDeclaredVars(p.text))
                out << QString::fromStdString(v);
        for (const auto& v : p.vars) out << QString::fromStdString(v.name);
        break;
    }
    if (PouDeclPane* decl = declPaneOf(pouName))
        for (const auto& v : decl->Vars())
            if (!v.name.empty()) out << QString::fromStdString(v.name);
    out.removeDuplicates();
    return out;
}

void EditorWindow::markUndeclared()
{
    for (const auto& [name, tab] : m_pouTabs)
        markUndeclaredForTab(name);
}

// 给一个 POU 页签重算未声明变量，并把结果下发到该页签的各个编辑器/画布。
// 文本类（ST 实现区/定义区、IL）走各自高亮器；图形类（LD 画布、FBD/SFC 图元）
// 只需要"哪些名字未声明"这个集合，位置由画布自己掌握。
void EditorWindow::markUndeclaredForTab(const QString& pouName)
{
    const auto it = m_pouTabs.find(pouName);
    if (it == m_pouTabs.end()) return;
    PouTab& tab = it->second;

    // 本 POU 自己的声明也算"已声明"：ST 声明在源码里（CollectDeclaredVars 已
    // 收），但**正在编辑**的声明表可能比文档新（用户刚在表格里加了一行），
    // 这里再并一次，避免刚声明完还画波浪线
    VarScope scope = m_scope;
    if (PouDeclPane* decl = declPaneOf(pouName)) {
        QStringList own;
        for (const auto& v : decl->Vars())
            own << QString::fromStdString(v.name);
        scope.AddDeclared(own);
    }

    if (auto* e = qobject_cast<StPouEditor*>(tab.editor)) {
        QSet<QString> names;
        for (const auto& r : scope.ScanSt(e->Body()->toPlainText()))
            names.insert(r.text.toLower());
        if (e->BodyHighlighter() != nullptr) e->BodyHighlighter()->SetUndeclared(names);
        // 定义区只标"引用了未声明变量"的地方：声明段本身不算引用，
        // 而 ScanSt 已跳过 VAR..END_VAR，所以整段扫一遍即可
        if (auto* dh = e->DeclHighlighter()) {
            QSet<QString> dnames;
            for (const auto& r : scope.ScanSt(e->Decl()->DeclText()))
                dnames.insert(r.text.toLower());
            dh->SetUndeclared(dnames);
        }
    } else if (auto* ie = qobject_cast<IlEditor*>(tab.editor)) {
        QSet<QString> names;
        for (const auto& r : scope.ScanIl(ie->toPlainText()))
            names.insert(r.text.toLower());
        if (ie->Highlighter() != nullptr) ie->Highlighter()->SetUndeclared(names);
    } else if (tab.editor != nullptr &&
               qobject_cast<MainControl*>(tab.editor) != nullptr) {
        // 梯形图：名单在 refreshStSupport 里随 IR 一起算好了（那里才有条件拿到
        // 定型后的符号表），这里直接下发。画布按名字逐个判定，所以未完成的
        // 梯级上哪几个操作数没声明就标哪几个。
        if (DrawWidget* dw = ladderCanvasOf(tab.page)) {
            if (qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
                fprintf(stderr, "click_dbg editor push undeclared(tab) n=%d\n",
                        (int)m_ldUndeclared.value(pouName).size());
            dw->SetUndeclaredNames(m_ldUndeclared.value(pouName));
        }
    } else if (auto* fe = qobject_cast<FbdEditor*>(tab.editor)) {
        QStringList labels;
        for (const auto& n : fe->Graph().nodes)
            if (n.kind == "var" || n.kind == "out")
                labels << QString::fromStdString(n.label);
        fe->SetUndeclaredNames(scope.UndeclaredAmong(labels));
        // 本 POU 的声明表也下发：运行值芯片按它挑格式（REAL 要带小数）。
        // 变量的声明在 PouDeclPane 里（可能比文档新），所以与符号表的类型并一次。
        std::map<std::string, std::string> decls = scope.Declared();
        if (PouDeclPane* decl = declPaneOf(pouName))
            for (const auto& v : decl->Vars())
                if (!v.name.empty())
                    decls.emplace(v.name, v.type);   // 先到先得，不覆盖
        fe->SetDeclTypes(decls);
    } else if (auto* se = qobject_cast<SfcEditor*>(tab.editor)) {
        // SFC 画布上直接以文本呈现的只有**转换条件**（红线画在条件文本下）。
        // 动作体/内联体在对话框里编辑，那边用同一份扫描器现算现标（见下）；
        // 步名虽然也是条件里合法的布尔引用，但工程符号表里没有它们，
        // 由 SfcScene::filterStepNames 统一滤掉，免得误标成"未声明"。
        // 宏步子图（可逐层嵌套）的条件一并收：名单按根场景一份存，子图窗口打开时
        // 原样下发，各层画布用"自己 + 祖先步名"滤（见 setAncestorStepNames）。
        const ladderapp::SfcChart rootChart = se->Chart();
        QStringList names;
        std::function<void(const ladderapp::SfcChart&)> walkSfc =
            [&names, &scope, &walkSfc](const ladderapp::SfcChart& ch) {
                for (const auto& t : ch.transitions) {
                    // The condition language picks the scanner table (same test
                    // as SfcCompiler's langIs("IL")): IL mnemonics are not in
                    // the ST keyword table, so an ST scan flags all of them.
                    const QString cond = QString::fromStdString(t.condition);
                    const bool il = QString::fromStdString(t.language)
                                        .compare(QStringLiteral("IL"),
                                                 Qt::CaseInsensitive) == 0;
                    const QList<UndeclaredRef> rs = il ? scope.ScanIl(cond)
                                                       : scope.ScanSt(cond);
                    for (const auto& r : rs) names << r.text;
                }
                for (const auto& s : ch.steps)
                    walkSfc(s.subchart);
            };
        walkSfc(rootChart);
        se->SetUndeclaredNames(names);
        // 输入助手的符号按作用域拆开（CODESYS 的 Variables 类别里"局部/全局"是两个独立
        // 开关）：本 POU 自己的声明 + 全项目可见名。宿主那份混表 m_stWords 留给别的入口，
        // 画布不该拿一份分不出作用域的词表去当"符号"。
        se->SetScopedOperandWords(localVarNamesOf(pouName), m_globalWords);
        // 动作体编辑器要一个"给文本返回未声明集"的扫描器：与 ST 页同一张符号表
        //（含 POU 变量/全局/类型/POU 名），IL 指令名走 ScanIl 的指令表，
        // 扫错了会把 LD/ST 这类助记符误判成变量
        se->SetBodyScanner([scope](const QString& text, bool isIl) {
            QSet<QString> out;
            const QList<UndeclaredRef> rs =
                isIl ? scope.ScanIl(text) : scope.ScanSt(text);
            for (const auto& r : rs) out.insert(r.text.toLower());
            return out;
        });
    }
}

void EditorWindow::onWordCommitted(const QString& pouName, QWidget* editor,
                                   const QString& word)
{
    if (word.isEmpty()) return;
    if (runtimeActive()) return;
    if (auto* pte = qobject_cast<QPlainTextEdit*>(editor); pte != nullptr && pte->isReadOnly())
        return;
    if (m_askingUndeclared) return;   // 弹窗期间不再重入
    // 符号表还没算出来时不判：空表会把所有名字都当成未声明，敲一句就弹一串窗
    if (!m_scopeReady) return;

    // 判定用"本 POU 视图 + 实时声明表"，而不是 m_scope 那份 debounce 快照：
    // 用户敲得快的时候快照可能还没刷新，用它判会漏报刚敲出来的名字
    VarScope scope = m_scope;
    if (PouDeclPane* decl = declPaneOf(pouName)) {
        QStringList own;
        for (const auto& v : decl->Vars())
            own << QString::fromStdString(v.name);
        scope.AddDeclared(own);
    }
    if (!scope.IsUndeclaredName(word)) return;

    m_askingUndeclared = true;
    // 弹窗不能在 keyPressEvent 里直接 exec：那会让编辑器在处理按键的过程中跑一整轮
    // 嵌套事件循环（补全弹窗、光标状态都会被搅乱）。排到事件队列末尾，等这一轮
    // 按键处理完再弹。
    QTimer::singleShot(0, this, [this, pouName, word] {
        AddVarDialog dlg(word, pouName, this);
        const int r = MDialog::Exec(&dlg);
        m_askingUndeclared = false;
        if (r != QDialog::Accepted) return;
        if (!declareVar(pouName, dlg.Result())) return;
        // 声明完立刻把这条的波浪线撤掉（不等下一次 debounce）
        markUndeclaredForTab(pouName);
    });
    Q_UNUSED(editor);
}

bool EditorWindow::declareVar(const QString& pouName, const ladderapp::VarDecl& v)
{
    PouDeclPane* decl = declPaneOf(pouName);
    if (decl == nullptr) return false;
    if (!decl->AppendVar(v)) return false;   // 同名已存在
    setDirty(true);
    // 声明表变了 -> 补全词表与符号表都要跟上
    m_stRefreshTimer.start(50);
    return true;
}

//-----------------------------------------------------------------------------
// 图形语言（LD/FBD/SFC）属性提交的"就地校验"
//
// 为什么单独有一条：三种图形语言的名字是**逐个元件**填进属性框的，走不到 ST 那条
// wordCommitted 路径上，于是属性框只用字符集 validator 限了一下，拼错的名字照收，
// 红线要等 IR 防抖重算才出（LD 甚至是整张图重编一遍 IR），也没有"就地声明"入口。
// 这里把判据收口成与 ST 完全同一条：同一张 m_scope（POU 变量 + VisibleVarDecls +
// 全局 + ioBits/轴，见 refreshStSupport）+ 本 POU 的**实时**声明表 + 同一个
// AddVarDialog。放行口径也照 §27.9（编译期那两条）：只查裸标识符，
// %直接寻址、a.b / a[1] 成员与下标链、字面量在只有一张名字表时判不了 —— 放过，
// 误报比漏报烦人。
//-----------------------------------------------------------------------------

namespace {
// 值得拿去查符号表的形态：只有"整体是一个 IEC 标识符"。其余（'%' 直接寻址、
// 带 '.'/'['的成员与下标链、数字/16#/2#/字符串/时间字面量）一律放行 ——
// 与 FbdCompiler 严格模式那两条放行同口径，别造出"编辑器拦、编译器不管"的新分裂。
bool WorthChecking(const QString& name)
{
    return VarScope::IsIdent(name);
}

// 槽类型提示 -> 声明类型名（B-2）：NUM 槽给 INT（LD 字运算的默认宽度），
// 其余（BOOL/ANY）给 BOOL —— 与 CODESYS 推断不出上下文时的兜底 BOOL 同口径。
// 自动声明与 AddVarDialog 预选共用这一份映射，两处别各写各的。
QString DeclTypeNameForHint(int hint)
{
    return hint == LD_OPER_HINT_NUM ? QStringLiteral("INT") : QStringLiteral("BOOL");
}
} // namespace

bool EditorWindow::gateGraphNames(const QString& pouName, const QString& text,
                                  QWidget* parent, bool asWord, int typeHint, bool isIl)
{
    // 表还没算出来时不判：空表会把所有名字都当成未声明，一次提交弹一串窗
    if (!m_scopeReady) return true;
    if (text.trimmed().isEmpty()) return true;

    // 用"本 POU 视图 + 实时声明表"而不是 m_scope 那份 debounce 快照：
    // 声明表可能刚加了一行还没进防抖，用它判会把刚声明的名字再问一遍
    VarScope scope = m_scope;
    if (PouDeclPane* decl = declPaneOf(pouName)) {
        QStringList own;
        for (const auto& v : decl->Vars())
            own << QString::fromStdString(v.name);
        scope.AddDeclared(own);
    }
    // 成员体还可见宿主 POU 的变量（动作/方法/属性/转移 同 CODESYS）
    if (const auto mit = m_pouTabs.find(pouName);
        mit != m_pouTabs.end() && mit->second.isMember &&
        !mit->second.ownerName.isEmpty()) {
        if (const ladderapp::PouDoc* op = m_doc.FindPou(
                mit->second.ownerName.toStdString())) {
            QStringList own;
            for (const auto& v : op->vars)
                own << QString::fromStdString(v.name);
            scope.AddDeclared(own);
        }
    }

    QStringList names;
    if (asWord) {
        const QString t = text.trimmed();
        if (WorthChecking(t) && scope.IsUndeclaredName(t)) names << t;
    } else {
        // 表达式（SFC 转换条件/动作体）：用 ST 扫描器把里面的未声明名挑出来，
        // 注释/字符串/关键字/调用名那套跳过规则与 ST 页完全共用。
        // IL conditions switch to the IL table: mnemonics like LD/STN are not ST
        // keywords, scanning them with the ST table flags the whole condition.
        const QList<UndeclaredRef> rs = isIl ? scope.ScanIl(text) : scope.ScanSt(text);
        for (const auto& r : rs) names << r.text;
        names.removeDuplicates();
    }

    // 无论拦住还是放行，本轮改动落库后都要**同步**刷一次红线。落库发生在
    // 调用处（属性框的 accept 分支）之后，所以排到事件队列末尾等它写完。
    QTimer::singleShot(0, this, [this, pouName] {
        m_graphRefreshPending.remove(pouName);
        refreshGraphUndeclaredNow(pouName);
    });
    m_graphRefreshPending.insert(pouName);

    if (names.isEmpty()) return true;
    // 自动化模式（--selftest/--uitest/--shot）：模态框会把无人值守的流程挂死，
    // 这里只记一行 stderr 然后放行 —— 红线照样画，取证看截图。
    if (sQuiet_) {
        std::fprintf(stderr, "[undeclared] %s: %s\n",
                     pouName.toUtf8().constData(),
                     names.join(QLatin1Char(',')).toUtf8().constData());
        std::fflush(stderr);
        return true;
    }
    if (m_askingUndeclared) return true;   // 已经在问了：不叠第二层弹窗

    m_askingUndeclared = true;
    bool allowed = true;
    for (const QString& n : names) {
        if (!askDeclareName(pouName, n, parent, typeHint)) { allowed = false; break; }
    }
    m_askingUndeclared = false;
    return allowed;
}

// 自动声明开关（工具→选项→常规→智能编码）。键与 OptionsDialog.cpp 的
// kKeyAutoDeclare、showOptions 的写入点必须一致。
// Default **off** = an undeclared name prompts first (three-way choice -> set name/class/address/
// type/initial value in "添加变量…" / "Add Variable…"), confirmed before entering the table - matching CODESYS
// in-place declaration (asked once, user decides, otherwise nothing added). The checkbox enables silent auto-declare (VAR_INPUT per slot hint).
bool EditorWindow::autoDeclareEnabled() const
{
    const QSettings s;
    return s.value(QStringLiteral("ld/autoDeclare"), false).toBool();
}

// 静默自动声明一条（B-2）：不弹任何窗。既没声明表、又同名已存在时返回 false，
// 由调用方决定后续（LD 提交路径放行交给红线/F7，监视态双击只提示不继续）。
bool EditorWindow::autoDeclareName(const QString& pouName, const QString& name,
                                   int typeHint)
{
    ladderapp::VarDecl v;
    v.name = name.toStdString();
    // 类别照 AddVarDialog 的默认（VAR_INPUT）：自动路径没有问的余地，
    // 产出的那条必须是"同一对话框一路默认点确定"会得到的那条
    v.cls = "VAR_INPUT";
    v.type = DeclTypeNameForHint(typeHint).toStdString();
    if (!declareVar(pouName, v)) return false;
    // 声明完立刻把红线撤掉（不等 IR 防抖那一轮）
    markUndeclaredForTab(pouName);
    return true;
}

// 提交了未声明名字时的落点：默认（自动声明关）走三选一（就地加声明（默认按钮）/
// 坚持用这个名字（放行，交给 F7 与红线去说）/ 回去改名（拦住，属性框保持打开）），
// picking "添加变量…" / "Add Variable…" opens AddVarDialog for class/address/type/initial value - only confirmation inserts it.
// checking "自动声明" / "Auto-declare" in Tools > Options skips all that and declares silently from the slot hint. Both paths share the same AddVarDialog / declareVar flow.
// AddVarDialog，落库同样走 declareVar -> 当前 POU 变量表。
bool EditorWindow::askDeclareName(const QString& pouName, const QString& name,
                                  QWidget* parent, int typeHint)
{
    // CODESYS 式自动声明：不弹三选一，按槽类型提示直接落声明。落库失败
    // （该页没有声明表）也放行 —— 自动路径的意义就是不停下来，红线与 F7 兜底。
    if (autoDeclareEnabled()) {
        autoDeclareName(pouName, name, typeHint);
        return true;
    }

    // 第 4 参是 StandardButtons（不是 Icon）—— 图标已在第 1 参给过了，
    // 这里传 NoButton：三个按钮下面用 addButton 加，别让 Qt 再塞一个 Ok
    QMessageBox box(QMessageBox::Warning, tr("未声明的变量"),
                    tr("“%1” 没有在 %2 的可见变量表里声明。").arg(name, pouName),
                    QMessageBox::NoButton, parent ? parent : this);
    box.setInformativeText(tr(
        "这里查的就是编译期那一张表（本 POU 变量 + 全局 + 库/IO 映射）：\n"
        "放行的名字在装载期与运行期同样查不到，只会凭空多出一个 0 值槽。\n"
        "现在为它添加声明，还是回去改名？"));
    // setDefaultButton 只收 QPushButton* 或 StandardButton，不收 QAbstractButton*
    // （addButton 的重载返回 QPushButton*，别把它存成基类指针再传回来）
    QPushButton* add = box.addButton(tr("添加变量…"), QMessageBox::ActionRole);
    box.addButton(tr("仍使用这个名字"), QMessageBox::AcceptRole);
    QAbstractButton* rename = box.addButton(tr("回去改名"), QMessageBox::RejectRole);
    box.setDefaultButton(add);
    box.exec();
    if (box.clickedButton() != add) {
        // 选"回去改名"要拦住；点 X 关窗按同一口径处理（没打算就地声明）
        return box.clickedButton() == rename ? false : true;
    }

    // 预选类型按槽提示（B-2）：NUM 槽给 INT，其余 BOOL —— 与自动声明同一份映射
    AddVarDialog dlg(name, pouName, parent ? parent : this,
                     DeclTypeNameForHint(typeHint));
    if (MDialog::Exec(&dlg) != QDialog::Accepted) return false;  // 取消：回去改名
    const ladderapp::VarDecl v = dlg.Result();
    if (!declareVar(pouName, v)) {
        // 声明没落成（同名已存在 / 这页没有声明表）：别静默吞掉，说清楚再放行，
        // 让 F7 与红线去兜最终一致性
        ShowCritical(tr("添加变量失败"),
                     tr("无法把 %1 加进 %2 的变量表（同名已存在或该页没有声明表）。")
                         .arg(name, pouName));
        return true;
    }
    return true;
}

// 属性提交后的同步重算：LD 只编这一个 POU 的 IR，FBD/SFC 只是重扫名字。
// 防抖那条路（m_stRefreshTimer → refreshStSupport）继续留着兜"元件被删除/整图
// 改动"这类没走属性框的变化 —— 它要重编全工程所有 FB，不能挂在每次改动上跑。
void EditorWindow::refreshGraphUndeclaredNow(const QString& pouName)
{
    const auto it = m_pouTabs.find(pouName);
    if (it == m_pouTabs.end()) return;
    if (it->second.lang == ladderapp::PouLanguage::Ld) {
        refreshLdUndeclaredNow(pouName);
        return;
    }
    markUndeclaredForTab(pouName);
}

// LD 的"编辑即判"：把这一个 POU 的操作数名单取出来现判，立刻下发画布。
// 判据与 refreshStSupport 里那条防抖路径一字一样（同一张 m_scope + 本 POU 实时
// 声明表 + 本 POU 自己编出的 IR 符号），只是范围缩到一个 POU：单 POU 的 IR 编译
// 很便宜（不碰 ST/FB 那套全工程编译），换来的是属性一提交红线就到位。
void EditorWindow::refreshLdUndeclaredNow(const QString& pouName)
{
    if (!m_scopeReady) return;
    const auto it = m_pouTabs.find(pouName);
    if (it == m_pouTabs.end()) return;
    auto* mc = qobject_cast<MainControl*>(it->second.editor);
    if (mc == nullptr || mc->GetCircuit() == nullptr) return;

    const QByteArray ladder = ldCircuitJson(mc).toUtf8();
    const QByteArray pouUtf8 = pouName.toUtf8();
    // 类型表照 doSave/补全那两趟同源（m_doc 的可见声明），三处编出的 IR 才同形
    std::vector<std::pair<std::string, std::string>> ldDecls;
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(m_doc))
        ldDecls.push_back({n, t});
    std::vector<LdVarTypeEntry> ldTypeScratch;
    const LdVarTypeTable ldTypes = MakeLdVarTypes(ldDecls, ldTypeScratch);
    char* irText = CompileLadderToIR(ladder.constData(), m_doc.ethercat.cycleUs,
                                    pouUtf8.constData(), &ldTypes);
    if (irText == nullptr) {
        // 编不出来（空梯级/半截图）：名单维持上一次的结果，别把红线清空让人
        // 以为"没错了"。真正的错误由 F7/装载期那条诊断路径点名。
        return;
    }
    QStringList operands;
    {
        json irJson = json::parse(irText, nullptr, false);
        FreeString(irText);
        if (irJson.is_discarded()) return;
        ladderapp::IrProgram ir;
        std::string err;
        if (!ladderapp::IrFromJson(irJson, ir, err)) return;
        for (const auto& s : ir.symbols)
            operands << QString::fromStdString(s.name);
    }

    VarScope scope = m_scope;
    if (PouDeclPane* decl = declPaneOf(pouName)) {
        QStringList own;
        for (const auto& v : decl->Vars())
            own << QString::fromStdString(v.name);
        scope.AddDeclared(own);
    }
    QSet<QString> und;
    for (const QString& op : scope.UndeclaredAmong(operands))
        und.insert(op.toLower());
    // 缓存一并更新：防抖那一轮重算时不要把刚判好的名单再刷回旧值
    if (und.isEmpty()) m_ldUndeclared.remove(pouName);
    else               m_ldUndeclared.insert(pouName, und);
    if (DrawWidget* dw = ladderCanvasOf(it->second.page)) {
        if (qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            fprintf(stderr, "click_dbg editor push undeclared(now) n=%d\n",
                    (int)und.size());
        dw->SetUndeclaredNames(und);
    }
}

// 运行期快照核对：这一帧里有没有"本 POU 用到了却没在变量表声明"的变量。
// 为什么必须在这里喊：运行期对未声明名是"自动建槽照常执行"（IrInterpreter 的
// SetVar 与本地仿真器的 SetSimulationVariable 同此，见各自注释），所以画布上
// 照样点亮、值也照样有 —— 用户看到的就是"没定义却能亮"。
// 判据直接复用 m_ldUndeclared（画布红浪线那一份，由 m_scope + 本 POU 实时声明表
// 算出），不另写一套符号比较：两处各算各的，迟早会在"哪些名字算未声明"上分叉。
// 只报不拦：本地试跑仍可用，但"下载到设备"前必须补齐声明。
void EditorWindow::reportUndeclaredLive(const QString& pouName,
                                        const std::map<std::string, long long>& values)
{
    if (m_msgs == nullptr || values.empty()) return;
    const auto it = m_ldUndeclared.constFind(pouName);
    if (it == m_ldUndeclared.constEnd() || it->isEmpty()) return;
    QStringList hit;
    for (const auto& kv : values) {
        if (it->contains(QString::fromStdString(kv.first).toLower()))
            hit << QString::fromStdString(kv.first);
    }
    if (hit.isEmpty()) return;
    hit.sort();
    const QString names = hit.join(QLatin1String(", "));
    if (m_undeclaredLiveReported.value(pouName) == names) return;   // 同一组别再刷
    m_undeclaredLiveReported.insert(pouName, names);
    m_msgs->AddMessage(MessagePanel::Warning,
                       tr("%1: 变量 %2 未在变量表声明；本机运行按新变量自动建槽执行"
                          "（画布会点亮），下载到设备前请先在变量表声明。")
                           .arg(pouName, names),
                       pouName);
    statusBar()->showMessage(tr("%1 有未声明变量：%2").arg(pouName, names), 8000);
}

QString EditorWindow::currentLdPouName() const
{
    // 钩子是"当前正在编辑的那个梯形图控件"里的属性框发出来的：按控件反查页签，
    // 反查不到（比如监控/仿真用的 MainControl）就没有上下文，交给调用处放行
    MainControl* mc = activeLdControl();
    if (mc == nullptr) return QString();
    for (const auto& [name, tab] : m_pouTabs)
        if (tab.editor == mc) return name;
    return QString();
}

QString EditorWindow::currentComparablePouName() const
{
    // 当前页签的 POU 名（LD / SFC / CFC 都有可比适配器）。按页签控件反查；
    // 反查不到（监控页/无页签）就没有上下文，交给调用处退回第一个。
    if (m_tabs == nullptr) return QString();
    QWidget* cur = m_tabs->currentWidget();
    if (cur == nullptr) return QString();
    for (const auto& [name, tab] : m_pouTabs)
        if (tab.page == cur) return name;
    return QString();
}

// 梯形图库（ladder.dll）的属性框在"确定"时过来查名字 —— 符号表在编辑器这一侧，
// 库里一张表都没有，所以只能回调（跨 DLL 形态与 SetMessageboxCallback 同一条）。
// typeHint（export.h 的 LD_OPER_HINT_*）：属性框按槽语义点名，自动声明与
// AddVarDialog 预选类型用它；老式调用方给 ANY。
int EditorWindow::ldOperandCheck(int stage, const char* name, int typeHint, void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self == nullptr) return 1;
    const QString pouName = self->currentLdPouName();
    if (pouName.isEmpty()) return 1;   // 不在可编辑的梯形图页上：判不了，放行
    if (stage == LD_NAME_DONE) {
        // 值已写回元件：同步刷一次红线（属性提交这一路的"编辑即判"）
        self->refreshGraphUndeclaredNow(pouName);
        return 1;
    }
    return self->gateGraphNames(pouName, QString::fromUtf8(name ? name : ""),
                               self, true, typeHint)
               ? 1
               : 0;
}

// LD 属性框的操作数输入框要自动补全，来问候选词（SetOperandWordsCallback 的落地）。
// 词表就是 refreshStSupport 算给 ST 补全的那一份（声明表 + 类型 + POU 名 + 符号），
// 不再为 LD 另算一遍 —— 两处各算各的，早晚会在"哪些名字可写"上给出不同答案。
char* EditorWindow::ldOperandWords(void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self == nullptr) return nullptr;
    // 还没算过（工程刚开、防抖那一轮没到）就先算一次：属性框是同步问的，
    // 返回空表等于"这次没候选"，用户会以为补全坏了
    if (self->m_stWords.isEmpty() && !self->m_doc.pous.empty())
        self->refreshStSupport();
    const QByteArray text = self->m_stWords.join(QLatin1Char('\n')).toUtf8();
    // 约定：钩子返回的串由库侧 FreeString 释放（与 TakeLadderDiagnostics 同族）
    char* out = new char[static_cast<size_t>(text.size()) + 1]{};
    memcpy(out, text.constData(), static_cast<size_t>(text.size()));
    return out;
}

//-----------------------------------------------------------------------------
// Structured candidate table (the SetOperandTableCallback landing): the source
// the input assistant's "address column" and "separate local/global" switches
// consume. Same "the symbol table lives in the host" rationale as
// ldOperandWords; computed on demand (synchronous call), entries carry
// type/address/scope:
//    1 = current POU local (live declaration table + PouDoc.vars + ST source names)
//    0 = global (m_doc.globals)
//    2 = keywords (the iaKeywords switch, default true; same word list as StEditor completion)
//   -1 = unknown scope (mixed-table fallback: EtherCAT I/O, axis/group state, library globals, POU names...)
// The fallback class keeps the candidate set a **superset** of the plain name
// list - otherwise the assistant would be weaker than the property-box completer.
//-----------------------------------------------------------------------------
const LdOperandTable* EditorWindow::ldOperandTable(void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self == nullptr) return nullptr;
    // Same "compute first when it has never run" guard as ldOperandWords
    if (self->m_stWords.isEmpty() && !self->m_doc.pous.empty())
        self->refreshStSupport();
    const QString pouName = self->currentLdPouName();

    self->m_operandTableBytes.clear();
    self->m_operandTableStore.clear();
    // The entry's const char* must point into storage that outlives the call:
    // the QByteArrays go into a vector and the pointers take constData (their
    // data lives on the heap, so vector reallocation does not move it)
    const auto intern = [self](const QString& s) -> const char* {
        self->m_operandTableBytes.emplace_back(s.toUtf8());
        return self->m_operandTableBytes.back().constData();
    };
    QSet<QString> seen;   // declaration table wins on duplicates, first come first served (same dedup as the plain list)
    const auto add = [&](const QString& name, const QString& type,
                         const QString& addr, int local) {
        if (name.isEmpty() || seen.contains(name)) return;
        seen.insert(name);
        LdOperandEntry e;
        e.name = intern(name);
        e.type = type.isEmpty() ? nullptr : intern(type);
        e.addr = addr.isEmpty() ? nullptr : intern(addr);
        e.local = local;
        self->m_operandTableStore.push_back(e);
    };

    // 1) Current POU local: the live declaration table wins (a row the user just
    //    added is in there), PouDoc.vars is the fallback; ST source declarations
    //    contribute names only (types would need declaration parsing - showing no
    //    type beats showing a wrong one)
    if (PouDeclPane* decl = self->declPaneOf(pouName)) {
        for (const auto& v : decl->Vars()) {
            if (v.name.empty()) continue;
            add(QString::fromStdString(v.name), QString::fromStdString(v.type),
                QString::fromStdString(v.address), 1);
        }
    }
    for (const auto& p : self->m_doc.pous) {
        if (QString::fromStdString(p.name) != pouName) continue;
        for (const auto& v : p.vars)
            add(QString::fromStdString(v.name), QString::fromStdString(v.type),
                QString::fromStdString(v.address), 1);
        if (p.language == ladderapp::PouLanguage::St) {
            for (const auto& v : ladderapp::StEngine::CollectDeclaredVars(p.text))
                add(QString::fromStdString(v), QString(), QString(), 1);
        }
        break;
    }
    // 2) Global table (type/address present)
    for (const auto& g : self->m_doc.globals)
        add(QString::fromStdString(g.name), QString::fromStdString(g.type),
            QString::fromStdString(g.address), 0);
    // 3) Keywords (CODESYS InputAssistantUseKeywordsInVariables, default true):
    //    the same word list StEditor.cpp's completion pool uses (StTokens.h)
    {
        const QSettings s(QStringLiteral("LadderApp"),
                          QStringLiteral("LadderEditor"));
        if (s.value(QStringLiteral("ld/iaKeywords"), true).toBool())
            for (const QString& k : StKeywords())
                add(k, QString(), QString(), 2);
    }
    // 4) Fallback: the remaining mixed-table names join as "unknown scope" (candidate set >= the plain list)
    for (const QString& w : self->m_stWords)
        add(w, QString(), QString(), -1);

    self->m_operandTableHdr.entries =
        self->m_operandTableStore.empty() ? nullptr
                                          : self->m_operandTableStore.data();
    self->m_operandTableHdr.count =
        static_cast<int>(self->m_operandTableStore.size());
    return &self->m_operandTableHdr;
}

// LD 画布双击/右键 ST_CALL 盒（EditorServices::OpenPouSource 钩子的落地函数）。
// 返回 1 = 已处理（开了源码页，或明确告知"无源码可编"）；0 = 打不了（目录里
// 查无此名），梯形图侧退回参数映射对话框 —— 内建标准/扩展库 POU 走这条。
int EditorWindow::ldOpenPouSource(const char* pou, void* ctx)
{
    auto* self = static_cast<EditorWindow*>(ctx);
    if (self == nullptr || pou == nullptr || pou[0] == '\0') return 0;
    return self->openPouSourceFromCanvas(QString::fromUtf8(pou)) ? 1 : 0;
}

// 打开一个被调 POU 的源码编辑页（LD 双击/右键 与 FBD 画布双击/右键共用）。
// IEC 标识符大小写不敏感：块上存的拼写来自目录，但手改工程文件可能出现
// 大小写漂移，这里按不敏感匹配一次。返回 true = 请求已被处理（无论是否
// 真的开页 —— IR 级库 POU 会给"无源码"提示而不是静默）；false = 工程里
// 没有这个 POU（内建库），调用方自行回退。
bool EditorWindow::openPouSourceFromCanvas(const QString& pouName)
{
    if (pouName.trimmed().isEmpty()) return false;
    const ladderapp::PouDoc* pou = nullptr;
    QString pouRealName;
    for (const auto& p : m_doc.pous) {
        if (QString::fromStdString(p.name).compare(pouName.trimmed(),
                                                   Qt::CaseInsensitive) == 0) {
            pou = &p;
            pouRealName = QString::fromStdString(p.name);
            break;
        }
    }
    if (pou == nullptr) return false;
    if (pou->kind == ladderapp::PouKind::Program) return false;
    if (pou->language == ladderapp::PouLanguage::Ir) {
        // IR 级库 POU 只带编译产物：明确告诉用户"能调用、没有源码"，
        // 比静默不动作或误开一个只读页都诚实
        ShowCritical(tr("编辑源码"),
                     tr("“%1” 是 IR 级库导入的 POU：仅含编译产物，无源码可编辑\n"
                        "（接口可调用、可监视，实现不可查看）。")
                         .arg(pouRealName));
        return true;
    }
    openPouTab(pouRealName);
    return true;
}

//-----------------------------------------------------------------------------
// 调试：多语言段构建（调试镜像）+ irvm 内嵌仿真 / LA1 设备远程调试
//
// 两条通路（本机仿真、设备）共用同一次编译：段的划分、Op 顺序、(seg,pc)↔文档行
// 的映射必须是同一份，否则暂停回显和断点位置各说各话。编译只在一处
// （buildDebugImage），两条路各自决定把镜像交给谁 —— 内嵌解释器，或下载期缓存
// 起来供设备的断点换算。
//-----------------------------------------------------------------------------
void EditorWindow::collectBreakpoints()
{
    if (!m_dbg || !m_dbg->Active()) return;
    // 一次性断点（运行到光标/单步到此）与常驻断点折叠进同一张表：解释器只认
    // (seg,pc)，两张表分开推会互相覆盖（SetBreakpoints 是整体替换）。
    m_dbg->SetBreakpoints(breakpointDocLines() + m_oneShotLines);
    QHash<QString, QStringList> elems = elementBreakpoints();
    for (auto it = m_oneShotElements.cbegin(); it != m_oneShotElements.cend(); ++it) {
        QStringList& dst = elems[it.key()];
        for (const QString& k : it.value())
            if (!dst.contains(k)) dst.append(k);
    }
    m_dbg->SetElementBreakpoints(elems);
}

// canvas element breakpoints: grouped by POU name (every chart names its nodes "n3"; without the POU
// qualifier they would leak into each other's charts). Disabled ones (breakpointOff) stay out - they mean "keep the mark, do not stop".
QHash<QString, QStringList> EditorWindow::elementBreakpoints() const
{
    QHash<QString, QStringList> out;
    for (const auto& [name, tab] : m_pouTabs) {
        if (auto* fe = qobject_cast<FbdEditor*>(tab.editor)) {
            QStringList keys;
            for (const auto& n : fe->Graph().nodes)
                if (n.breakpoint && !n.breakpointOff)
                    keys << QString::fromStdString(n.id);
            if (!keys.isEmpty()) out.insert(name, keys);
        } else if (auto* se = qobject_cast<SfcEditor*>(tab.editor)) {
            // Layer-chain spelling is ONE shared rule now (ladderapp::SfcBreakpointKeys), not a second
            // copy living here: it must match SfcCompiler's SfcElementSpan::element keys byte for byte,
            // or a breakpoint the canvas sets is never reached by the debugger. sfc_test pins that
            // alignment at 3+ nesting levels (the old copy had only ever run at two).
            QStringList keys;
            for (const auto& k : ladderapp::SfcBreakpointKeys(se->Chart()))
                keys << QString::fromStdString(k);
            if (!keys.isEmpty()) out.insert(name, keys);
        } else if (auto* ce = qobject_cast<CfcEditor*>(tab.editor)) {
            // CFC 元素断点的键 = 元件 id 的十进制串（与 CfcCompiler::CfcElementSpan::element
            // 同一套键）。禁用的（state 2）不进表 —— 与 FBD 的 breakpointOff 同口径。
            QStringList keys;
            for (const auto& kv : ce->Breakpoints())
                if (kv.second == 1) keys << QString::number(kv.first);
            if (!keys.isEmpty()) out.insert(name, keys);
        } else if (auto* mc = qobject_cast<MainControl*>(tab.editor)) {
            // 批BO：LD 的断点键由库里那份唯一拼法给（"R<级>" / "R<级>/<下标链>"），
            // 与产码侧的 opOwners 同源。此前 LD 断点只在编辑器本地仿真里命中，设备
            // 会话拿不到 (seg,pc) —— 差别就在这张表：画布打得上点，折不出 pc。
            // 禁用态由库里滤掉（与 FBD 的 breakpointOff 同口径）。
            const QStringList keys = mc->BreakpointKeys();
            if (!keys.isEmpty()) out.insert(name, keys);
        }
    }
    return out;
}

// 各 ST/IL 页的断点 -> 全局文档行。断点属于"文档的哪一行"，不属于某个会话，
// 所以换算规则只有这一处：本机仿真与设备远程调试读的是同一份集合。
// 行基按**当前文档**现算，不依赖会话 —— 没在调试时断点汇总表也要有内容。
QSet<int> EditorWindow::breakpointDocLines() const
{
    std::map<std::string, int> base;
    computeDocLineBase(m_doc, &base, nullptr);
    QSet<int> bps;
    for (const auto& [name, tab] : m_pouTabs) {
        const auto it = base.find(name.toStdString());
        if (it == base.end()) continue;
        if (auto* e = qobject_cast<StPouEditor*>(tab.editor)) {
            // 断点行已是全文相对行（含定义区偏移），与行基直接换算
            for (int line : e->Breakpoints())
                bps.insert(it->second + line - 1);
        } else if (auto* se = qobject_cast<StEditor*>(tab.editor)) {
            for (int line : se->Breakpoints())
                bps.insert(it->second + line - 1);
        }
    }
    return bps;
}

void EditorWindow::computeDocLineBase(const ladderapp::ProjectDoc& doc,
                                      std::map<std::string, int>* base,
                                      std::vector<DbgRange>* ranges)
{
    if (base != nullptr) base->clear();
    if (ranges != nullptr) ranges->clear();
    int cur = 1;
    for (const auto& p : doc.pous) {
        if (p.language != ladderapp::PouLanguage::St &&
            p.language != ladderapp::PouLanguage::Il)
            continue;
        const int lines = static_cast<int>(
            std::count(p.text.begin(), p.text.end(), '\n') + 1);
        if (base != nullptr) (*base)[p.name] = cur;
        if (ranges != nullptr) ranges->push_back({p.name, cur, lines});
        cur += lines + 1;  // POU 间留 1 空行隔断
    }
}

bool EditorWindow::buildDebugImage(const ladderapp::ProjectDoc& doc,
                                  const std::string& projDir,
                                  DebugImage* out, QString* why)
{
    // 0) 工程 TYPE 数据类型声明（内置 AXIS_REF/AXIS_GROUP_REF 随之入表）
    ladderapp::StTypeTable types;
    {
        std::vector<ladderapp::StError> terrs;
        QString incErr;
        if (!LoadProjectTypeTable(doc, projDir, types, &incErr, &terrs)) {
            QString msg = incErr;
            for (const auto& e : terrs)
                msg += tr("类型(%1:%2): %3\n")
                           .arg(e.line)
                           .arg(e.col)
                           .arg(QString::fromStdString(e.message));
            *why = tr("TYPE 声明解析失败：\n%1").arg(msg);
            return false;
        }
    }

    // 1) 共享变量全集（PROGRAM 外部变量）：IO 位 + 轴变量 + 全局变量 + 各 POU
    //    声明变量（各 LD POU 符号在步骤 3 编译后补入）
    std::set<std::string> extSet;
    for (const auto& b : doc.ethercat.ioBits) extSet.insert(b.name);
    for (const auto& a : doc.ethercat.axes) {
        extSet.insert(a.name);  // AXIS_REF 实例（成员访问只需基名）
        for (const auto& v : ladderapp::AxisStatusVars(a.name))
            extSet.insert(v);
    }
    for (const auto& g : doc.ethercat.groups)
        extSet.insert(g.name);  // AXIS_GROUP_REF 实例
    for (const auto& g : doc.globals) extSet.insert(g.name);
    for (const auto& p : doc.pous) {
        for (const auto& v : p.vars) extSet.insert(v.name);
    }

    // 2) FB/FUNCTION 编译 -> 链接目录 + POU 互调签名表（含标准库）
    //    {#include} 展开 + 按依赖顺序编译（前向引用），与 runtime::LoadAndCompile
    //    的 FB 段同构；少了 catalog 这一路，ST 里的 POU 调用/FB 实例声明会在编辑器里
    //    报"未知类型/不支持的函数"，而装载期却能正常展开——编辑器与运行期结论相反。
    std::vector<const ladderapp::PouDoc*> fbPous;
    for (const auto& p : doc.pous)
        if (p.kind != ladderapp::PouKind::Program) fbPous.push_back(&p);
    std::vector<std::pair<std::string, std::string>> extDeclsList;
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(doc)) extDeclsList.push_back({n, t});
    const FbBatch fb = CompileFbBatch(fbPous, projDir, &types,
                                      doc.ethercat.cycleUs, &extDeclsList,
                                      &doc);
    if (!fb.ok) {
        QString msg;
        for (const auto& [pouName, line, m] : fb.errors)
            // diagnostic text into the error box (modal in non-quiet mode / [msgbox] on stderr in quiet mode),
            // English-ized at the display end like the panel - AddMessage is idempotent, so no double substitution
            msg += tr("%1(%2): %3\n").arg(pouName).arg(line).arg(DiagI18n::Translate(m));
        *why = tr("FB/FUNCTION 编译失败：\n%1").arg(msg);
        return false;
    }
    const std::map<std::string, ladderapp::StLinkedPou>& linked = fb.linked;
    const ladderapp::StPouCatalog& catalog = fb.catalog;

    // 3) 逐 LD POU 取**存盘产物**（符号表入外部变量集，ops 供 ST_CALL 扫描）
    //    批BR：这里不再另编一遍梯形图。设备装载期用的就是 pou.ir.ops
    //    （runtime/RuntimeEngine.cpp 的 LD 分支直接取它、不重编），断点坐标要折得准，
    //    上位机就必须对着同一份字节算 —— CODESYS 也是这个形状：画布只交出元件 id，
    //    "id → 代码位置"由装载的那份产物回答。以前这里编第二份，两份一错位
    //    （例如文件里的 ir 是空的），症状是断点"发得出去、永远不停"，是静默错误。
    std::vector<std::pair<std::string, std::vector<ladderapp::IrOp>>> ldOps;
    for (const auto& p : doc.pous) {
        if (p.language != ladderapp::PouLanguage::Ld) continue;
        if (p.ir.ops.empty()) {
            // 有梯级却没有编译产物 = 这份文件里的 IR 是空的/过期的（手写或旧版本产物）。
            // 说清楚，别让它折出一个"设备里没有的位置"。
            bool hasRungs = false;
            if (p.ladder.is_object() && p.ladder.contains("Program") &&
                p.ladder["Program"].is_array())
                hasRungs = !p.ladder["Program"].empty();
            if (hasRungs) {
                *why = tr("梯形图 '%1' 在工程文件里没有编译产物（ir 是空的）："
                          "先保存一次再下载，调试映射折的就是文件里那份指令")
                           .arg(QString::fromStdString(p.name));
                return false;
            }
        }
        for (const auto& s : p.ir.symbols) extSet.insert(s.name);
        ldOps.emplace_back(p.name, p.ir.ops);
    }
    for (const auto& [ldName, ops] : ldOps) {
        for (const auto& op : ops) {
            if (op.op != ladderapp::ir::OP_ST_CALL || op.literal != 0) continue;
            const auto it = linked.find(op.name1);
            if (it == linked.end()) continue;  // ExpandStCalls 会报链接错误
            for (const auto& v : it->second.inputs) extSet.insert(op.name2 + "_" + v);
            for (const auto& v : it->second.outputs) extSet.insert(op.name2 + "_" + v);
            // VAR_IN_OUT 同样是实例前缀变量；漏掉它会让 PROGRAM 引用 实例_IN_OUT名
            // 时报"未声明变量"，而 runtime::LoadAndCompile 却把它加进了外部集
            for (const auto& v : it->second.inOuts) extSet.insert(op.name2 + "_" + v);
        }
    }
    // 外部变量带类型（与 checkSyntax 同一推导）：IL 的声明表要靠类型做分流
    std::map<std::string, std::string> typeOfExt;   // 小写名 -> 类型
    for (const auto& [n, t] : ladderapp::VisibleVarDecls(doc)) {
        std::string ln;
        ln.reserve(n.size());
        for (char c : n)
            ln += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        typeOfExt.emplace(std::move(ln), t);
    }
    std::vector<std::pair<std::string, std::string>> extDecls;
    extDecls.reserve(extSet.size());
    for (const auto& n : extSet) {
        std::string ln;
        ln.reserve(n.size());
        for (char c : n)
            ln += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        const auto it = typeOfExt.find(ln);
        extDecls.emplace_back(n, it == typeOfExt.end() ? std::string() : it->second);
    }

    // 2.5) 声明位宽表：SHL/SHR/ROL/ROR/按位 NOT 必须按**操作数声明位宽**回绕
    // （IEC 61131-3，结果类型 = 操作数类型）。ST 段在编译期就带上了；LD/FBD 段的
    // 元件/图元只存变量名，编译期拿不到类型，由调试会话在 Build 时按这张表补注
    // —— 否则编辑器里 `w : WORD` 的移位按 64 位槽算，和现场运行对不上。
    // VisibleVarDecls 是"本 POU 看得见的变量"那份（含全局/接口），LD 符号引用的是
    // 同一批名字。ST POU 自己的 VAR 在源码里，由编译器解析，位宽已在 Op 上。
    {
        std::map<std::string, int> bits;
        for (const auto& [n, t] : ladderapp::VisibleVarDecls(doc)) {
            const ladderapp::StBasicType bt =
                ladderapp::StClassifyBasic(t);
            const auto* info = ladderapp::StFindBasic(bt);
            if (info == nullptr || info->isReal || info->isString ||
                ladderapp::StIsTimeFamily(bt))
                continue;
            bits[n] = info->bits;
        }
        out->typeBits = std::move(bits);
    }

    // 3) 文档行基：按声明顺序为 ST/IL POU 分配互不重叠的行号区间
    std::map<std::string, int> base;
    std::vector<DbgRange> ranges;
    computeDocLineBase(doc, &base, &ranges);
    auto docLineOf = [&base](const std::string& pou, int relLine) -> int {
        if (relLine < 0) return -1;
        const auto it = base.find(pou);
        return it == base.end() ? -1 : it->second + relLine - 1;
    };

    // 5) 各 PROGRAM POU 按任务顺序、按语言编译为执行段
    //    （LD 为正式 POU 语言：BuildPou 编译其梯形图源，ST_CALL 内联展开）
    std::vector<std::vector<ladderapp::IrOp>> segments;
    std::vector<std::vector<int>> opDocLines;
    std::vector<std::vector<std::string>> opElements;
    std::vector<std::string> segPous;   // 与 segments 平行：暂停回显要说"停在哪个 POU"
    std::vector<std::pair<std::string, std::string>> addrBindings;
    // FUNCTION 省略实例名时的自动序号：跨段共享，避免两段各自从 1 起导致
    // 同一 FUNCTION 的局部槽在前缀上相互别用
    std::map<std::string, int> fnOrdinals;
    for (const auto& name : doc.ProgramOrder()) {
        const ladderapp::PouDoc* pou = doc.FindPou(name);
        if (pou == nullptr || pou->kind != ladderapp::PouKind::Program) continue;
        PouBuild b;
        if (pou->language == ladderapp::PouLanguage::Ld) {
            // 批BR：LD 段直接取设备装载的那份产物（pou.ir.ops），归属表取同一份里的
            // opOwners。这里**不再编第二份梯形图**：上位机另编一份，就等于让断点坐标
            // 折在一份"设备上不存在"的字节上 —— 两份一错位，断点发得出去却永远不停
            // （#12 实测到的就是这个：设备侧 DebugLd#0，上位机 DebugLd#21）。
            b.ops = pou->ir.ops;
            b.elementSpans = SpansFromOwners(pou->ir.opOwners);
            if (!pou->ir.ops.empty() && b.elementSpans.empty())
                out->ldNoOwners.push_back(pou->name);
            b.ok = true;
        } else {
            const std::vector<std::string> taskNames = TaskNamesOf(doc);
            b = BuildPou(*pou, extDecls, doc.ethercat.cycleUs, &types,
                         &catalog, projDir, &taskNames);
        }
        if (!b.ok) {
            QString msg;
            for (const auto& [line, m] : b.errors)
                msg += tr("%1(%2): %3\n")
                           .arg(QString::fromStdString(pou->name))
                           .arg(line)
                           .arg(DiagI18n::Translate(m));
            *why = tr("POU '%1' 编译失败：\n%2")
                       .arg(QString::fromStdString(pou->name), msg);
            return false;
        }
        // {disable code generation} 的 PROGRAM 没有执行体：装载期不接受它当执行段
        if (b.declarationOnly) {
            *why = tr("POU '%1' 只有声明没有实现（源码位于 {disable code "
                      "generation} 段内），不能作为执行段装入")
                       .arg(QString::fromStdString(pou->name));
            return false;
        }
        // ST_CALL 内联展开：LD 段（梯形图 ST_CALL 元件）与 ST 段（源码里的 POU 调用/
        // FB 实例语句）产出的是同一种 Op，所以两侧都必须展开。解释器没有 OP_ST_CALL
        // 的 case，未展开的调用会落到"未知 Op"并终止整段执行——调试器里表现为
        // "这行之后静默不执行"。
        const bool anyCall = std::any_of(b.ops.begin(), b.ops.end(),
                                         [](const ladderapp::IrOp& o) {
                                             return o.op == ladderapp::ir::OP_ST_CALL;
                                         });
        std::vector<int> outLines;
        std::vector<std::string> outLinePous;
        // canvas element ownership: compile-time spans are splatted into a per-op array (one key covers the segment it emitted).
        // expansion changes the op count and voids compile-time indices on the spot - the same trap as opDocLines, so this
        // array is handed to the expander to be recomputed alongside.
        std::vector<std::string> opElem;
        if (!b.elementSpans.empty()) {
            opElem.assign(b.ops.size(), std::string());
            for (const auto& sp : b.elementSpans)
                for (int i = sp.firstOp;
                     i < sp.lastOp && i < static_cast<int>(opElem.size()); ++i)
                    opElem[i] = sp.key;
        }
        std::vector<std::string> outElem;
        if (anyCall && !linked.empty()) {
            std::vector<ladderapp::StLinkError> linkErrs;
            if (!ladderapp::ExpandStCalls(b.ops, linked, &linkErrs, &outLines,
                                          &outLinePous, &fnOrdinals, &b.opLines,
                                          nullptr, &outElem, &opElem)) {
                QString msg;
                for (const auto& e : linkErrs)
                    msg += tr("Op[%1]: %2\n")
                               .arg(e.opIndex)
                               .arg(QString::fromStdString(e.message));
                *why = tr("POU '%1' ST_CALL 展开失败：\n%2")
                           .arg(QString::fromStdString(pou->name), msg);
                return false;
            }
        }
        std::vector<int> lines;
        lines.reserve(b.ops.size());
        if (pou->language == ladderapp::PouLanguage::Ld) {
            // 梯形图 Op 无源行；只有内联进来的 FB 体带行号
            for (size_t i = 0; i < b.ops.size(); ++i) {
                if (i < outLinePous.size() && !outLinePous[i].empty())
                    lines.push_back(docLineOf(outLinePous[i], outLines[i]));
                else
                    lines.push_back(-1);
            }
        } else if (pou->language == ladderapp::PouLanguage::St ||
                   pou->language == ladderapp::PouLanguage::Il) {
            // 展开后 op 数会变，b.opLines 不再与 ops 平行：一律用展开器回填的
            // 归属数组（透传段保持本 POU 行号，体内段折算到 FB 文档行）
            if (!outLines.empty()) {
                for (size_t i = 0; i < b.ops.size(); ++i) {
                    if (i < outLinePous.size() && !outLinePous[i].empty())
                        lines.push_back(docLineOf(outLinePous[i], outLines[i]));
                    else
                        lines.push_back(docLineOf(pou->name, outLines[i]));
                }
            } else {
                for (int ln : b.opLines) lines.push_back(docLineOf(pou->name, ln));
            }
        } else {
            lines.assign(b.ops.size(), -1);  // FBD/SFC：无源行映射
        }
        segments.push_back(std::move(b.ops));
        opDocLines.push_back(std::move(lines));
        // only graphic segments have an element table: expanded ones take the post-expansion table (indices parallel to ops), unexpanded ones keep the
        // compile-time splat as final. LD/ST/IL segments leave it empty (they have no canvas element ids).
        std::vector<std::string> elems;
        if (!b.elementSpans.empty())
            elems = !outElem.empty() ? std::move(outElem) : std::move(opElem);
        opElements.push_back(std::move(elems));
        segPous.push_back(pou->name);
        for (const auto& [nm, addr] : b.addrOf) addrBindings.emplace_back(nm, addr);
    }

    out->segments = std::move(segments);
    out->opDocLines = std::move(opDocLines);
    out->opElements = std::move(opElements);
    out->segPous = std::move(segPous);
    out->addrBindings = std::move(addrBindings);
    out->base = std::move(base);
    out->ranges = std::move(ranges);
    return true;
}

// "启动"按钮/菜单的统一入口：按调试面板里的目标分流（本机仿真 / 设备远程调试）
void EditorWindow::startDebugFromTarget()
{
    if (m_dbgTarget != nullptr && m_dbgTarget->currentIndex() > 0) {
        startRemoteDebug();
        return;
    }
    startDebug();
}

// 断点在编辑器里改了（ST/IL 的 gutter 点击）
void EditorWindow::onBreakpointsEdited()
{
    refreshBreakpointList();
    if (m_dbgMode == DbgMode::Remote) sendBreakpointsToDevice();
}

// 本机仿真调试：同一份镜像喂给内嵌 irvm 会话（会话内另有变量强制/微分监视等）。
void EditorWindow::startDebug()
{
    if (m_dbg->Active()) return;
    struct WaitCursorGuard {
        bool active{false};
        WaitCursorGuard() {
            if (QApplication::instance() != nullptr) {
                QApplication::setOverrideCursor(Qt::WaitCursor);
                active = true;
            }
        }
        ~WaitCursorGuard() {
            if (active) QApplication::restoreOverrideCursor();
        }
    } waitGuard;
    if (statusBar() != nullptr) statusBar()->showMessage(tr("正在编译并启动仿真调试…"));
    syncEditorsToDoc();
    // 批BR：LD 段现在取自存盘产物（与设备同源），所以本机会话启动前先把梯形图 IR
    // 重编一遍 —— 等价于 CODESYS 的"调试前先生成"。少了这一步，画布上刚改过的梯级
    // 不会进镜像，本机会话会去调试上一版产物。
    if (!recompileLdIr(false)) {
        ShowCritical(tr("启动调试失败"),
                     tr("梯形图编译 IR 失败（详见消息面板「梯形图」条目）"));
        return;
    }
    DebugImage img;
    QString why;
    if (!buildDebugImage(m_doc, ProjDirOf(m_filePath), &img, &why)) {
        ShowCritical(tr("启动调试失败"), why);
        return;
    }
    m_dbgMode = DbgMode::Sim;
    m_dbg->SetTypeBits(std::move(img.typeBits));
    // 当前会话的映射（暂停回显/断点换算都用这一份，见 breakpointDocLines）
    m_dbgBase = std::move(img.base);
    m_dbgRanges = std::move(img.ranges);
    m_dbgSegPous = std::move(img.segPous);

    // 6) 建会话 + 断点 + UI 进入调试态
    QString err;
    if (!m_dbg->Build(std::move(img.segments), std::move(img.opDocLines),
                      std::vector<std::string>(m_dbgSegPous),
                      std::move(img.opElements),
                      std::move(img.addrBindings), m_doc.io, &err)) {
        m_dbgMode = DbgMode::None;
        ShowCritical(tr("启动调试失败"), err);
        return;
    }
    // I/O 配置落到仿真时的差异（仿真无主站、off 不接板）—— 不静默改语义，说给你听
    if (!m_dbg->IoNote().isEmpty()) statusBar()->showMessage(m_dbg->IoNote(), 8000);
    // 本地高速IO 状态页接上新仿真器（X 拨钮/HSC/PWM 都经虚拟通道进出）；
    // 已在仿真中的把组态热更新进仿真器。RUN 态沿用上一次：会话重建不等于用户
    // 想停 —— 与"重新下载后程序接着跑"同一口径。
    if (m_hsioW != nullptr)
        m_hsioW->AttachSim(m_hsioSim);
    if (m_hsioSim != nullptr && m_hsioSim->Running())
        hsioStartSimulation(true);
    collectBreakpoints();
    m_dbgCycle = 0;
    // 正文只读：判据在 runtimeActive()（调试会话已建起来，这里就是真）。
    // 不再在本函数里手写一遍 setReadOnly —— 与在线监视共用一条派生判据，
    // 才不会出现在线/FBD/SFC 各锁各的、退出后没人解锁的两张皮。
    applyBodyReadOnly();
    m_dbgDock->show();
    m_dbgDock->raise();  // 与"消息"停靠页同区堆叠时置前
    raise();
    // 本机仿真的表可双击改值（= 强制）；设备调试态把它设成只读，切回来要还回去
    m_dbgVars->setEditTriggers(QAbstractItemView::DoubleClicked);
    refreshDebugVars();
    updateDebugUi();
    startDebugFreeRun();  // start = cyclic scan (CODESYS start = RUN; stops only on a breakpoint hit)
}

void EditorWindow::stopDebug()
{
    stopDebugFreeRun();
    // 会话收尾：一次性断点直接丢表，不重折 —— 本机解释器随后 Reset，设备侧由
    // stopRemoteDebug 清空整张断点表，两边都没有"留着下一轮生效"的入口。
    m_oneShotLines.clear();
    m_oneShotElements.clear();
    // 设备调试的"停止"= 退出调试会话（清设备断点、停轮询），**不**改变设备的运行
    // 状态：机器是停是走是现场的事，退出调试顺手把它启动起来太危险。
    if (m_dbgMode == DbgMode::Remote) {
        stopRemoteDebug();
        m_dbgDock->hide();
        // stopRemoteDebug 已把 m_dbgMode 落回 None，正文按派生判据复位。
        // 原来这条分支直接 return，设备调试退出后 ST/IL 正文永久停在只读态。
        applyBodyReadOnly();
        return;
    }
    if (!m_dbg || !m_dbg->Active()) return;
    m_dbg->Reset();
    // 会话没了，HSIO 仿真也就没有推进者与落地点：停掉并摘下状态页的数据源
    //（仿真器对象留着，下次会话 RUN 时按最新组态热更新复用 —— 计数保留）。
    if (m_hsioSim != nullptr) {
        m_hsioSim->SetRunning(false);
        if (m_hsioW != nullptr) {
            m_hsioW->AttachSim(nullptr);
            m_hsioW->RefreshStatus();
        }
    }
    clearPauseHighlights();
    // 调试期间推给各画布的最后一帧值随会话一起过期：不发空帧收掉，LD 方块芯片与
    // 能量流着色、ST 内联芯片、FBD 引脚、SFC 激活步、声明表「值」列就停在最后一张
    // 快照上（"停止了梯形图还带电"；与 stopRemoteDebug 同一口径）。必须在
    // updateDebugUi 之前发：那一步把 m_monitorState 落回 false，声明表那半边的
    // applyLiveValues 闸门就不再放行。
    onMonitorVars({}, {});
    m_dbgVars->setRowCount(0);
    m_dbgDock->hide();
    m_dbgState->setText(tr("未调试"));
    // 先落调试态，再按派生判据决定正文还锁不锁：还连着在线/还在跑内建仿真时
    // **不能**解锁（原来这里无条件 setReadOnly(false)，把仍在线的正文放开了）。
    m_dbgMode = DbgMode::None;
    applyBodyReadOnly();
    updateDebugUi();
}

void EditorWindow::debugContinue()
{
    if (m_dbgMode == DbgMode::Remote) {
        devDebugControl(QStringLiteral("continue"));
        return;
    }
    if (!m_dbg || !m_dbg->Active()) return;
    // continue = back to the cyclic scan (breakpoints still stop), not just one tick - same semantics as CODESYS "continue".
    // 「继续」同语义；要一拍一拍看用「单周期」。结果经 paused/cycleFinished 驱动 UI
    startDebugFreeRun();
}

void EditorWindow::debugStepCycle()
{
    if (m_dbgMode == DbgMode::Remote) {
        // 与设备协议里 cycle 同义：跑完一整个扫描周期后仍停着（断点表保留）
        devDebugControl(QStringLiteral("cycle"));
        return;
    }
    if (!m_dbg || !m_dbg->Active()) return;
    stopDebugFreeRun();  // stepping and free run are exclusive: stop the loop, then run one whole tick
    m_dbg->StepCycle();
}

void EditorWindow::debugStepLine()
{
    if (m_dbgMode == DbgMode::Remote) {
        // 设备侧只有"跑到下一个断点或本周期末"这一种单步（源码行号不进设备），
        // 所以这里对应协议里的 step，不是本机会话那种逐行步进。
        devDebugControl(QStringLiteral("step"));
        return;
    }
    if (!m_dbg || !m_dbg->Active()) return;
    stopDebugFreeRun();  // same: stop the loop, then one line
    m_dbg->StepLine();
}

//-----------------------------------------------------------------------------
// 运行到光标 / 画布单步到此（CODESYS 的 Run to cursor 与 FBD 画布"单步到此"）
//
// 形态 = 一次性断点 + 继续。与"打一个断点再按继续"的差别全在"一次性"上：
// gutter 和断点表里不会出现用户没打过的点（落了还得记得撤，而这两个入口从来都是
// 用完就走的）。命中暂停（onDebugPaused / applyRemoteDebugStatus 的暂停分支）或
// 停止调试即撤，撤的时候按当前那条路重折一遍断点表。
//
// 两条路共用同一套一次性表，各自折叠进自己的下发：本机走 collectBreakpoints，
// 设备走 sendBreakpointsToDevice（那里已经把一次性表并进 (seg,pc) 折叠）。
//
// 下发前必须问"这个落点真有一个可停的 Op"（StDebugger::DocLineMapsToOp /
// ElementMapsToOp，设备侧直接查 m_devDbgImage）：注释、空行、声明行、纯数据源、
// 展开后无主的键都没有落点，发了也白等 —— 本机自由运行会一直跑，设备侧永远等不到
// 暂停，用户看到的是"点了没反应"。
//-----------------------------------------------------------------------------
void EditorWindow::runToCursorText()
{
    if (m_dbgMode == DbgMode::None) {
        statusBar()->showMessage(
            tr("运行到光标要在调试会话里用：先在调试面板「启动调试」"), 5000);
        return;
    }
    const QString pou = currentPouName();
    const auto it = m_pouTabs.find(pou);
    if (pou.isEmpty() || it == m_pouTabs.end()) {
        statusBar()->showMessage(tr("运行到光标只对 ST/IL 页签有效（以光标所在行为准）"),
                                 5000);
        return;
    }
    int relLine = -1;
    if (auto* sp = qobject_cast<StPouEditor*>(it->second.editor)) {
        if (sp->Body() != nullptr)
            relLine = sp->Body()->textCursor().blockNumber() + 1 + sp->BodyOffset();
    } else if (auto* se = qobject_cast<StEditor*>(it->second.editor)) {
        relLine = se->textCursor().blockNumber() + 1;
    } else if (auto* ie = qobject_cast<IlEditor*>(it->second.editor)) {
        relLine = ie->textCursor().blockNumber() + 1;
    }
    if (relLine <= 0) {
        statusBar()->showMessage(tr("运行到光标只对 ST/IL 页签有效（以光标所在行为准）"),
                                 5000);
        return;
    }
    runToCursorAtLine(pou, relLine);
}

void EditorWindow::runToCursorAtLine(const QString& pou, int relLine)
{
    if (m_dbgMode == DbgMode::None) {
        statusBar()->showMessage(
            tr("运行到光标要在调试会话里用：先在调试面板「启动调试」"), 5000);
        return;
    }
    // 相对行 -> 全局文档行：与断点折叠（breakpointDocLines）同一本行基账。远程态
    // 的镜像编自"磁盘上那一份"（也就是下载那一份），行基仍按当前文档算 —— 工程
    // 改过之后 invalidateRemoteImage 已经收掉了会话，能走到这里说明行基还有效。
    std::map<std::string, int> base;
    computeDocLineBase(m_doc, &base, nullptr);
    const auto bit = base.find(pou.toStdString());
    if (bit == base.end()) {
        statusBar()->showMessage(
            tr("这一页不在调试镜像里（成员/属性页暂不支持运行到光标）"), 5000);
        return;
    }
    const int docLine = bit->second + relLine - 1;
    bool maps = false;
    if (m_dbgMode == DbgMode::Remote) {
        if (!m_devDbgValid) {
            statusBar()->showMessage(m_devDbgWhy.isEmpty()
                                         ? tr("还没有可用的调试映射：先「下载」一次")
                                         : m_devDbgWhy,
                                     6000);
            return;
        }
        for (const auto& lines : m_devDbgImage.opDocLines)
            for (int line : lines)
                if (line == docLine) { maps = true; break; }
    } else if (m_dbg != nullptr && m_dbg->Active()) {
        maps = m_dbg->DocLineMapsToOp(docLine);
    }
    if (!maps) {
        statusBar()->showMessage(
            tr("第 %1 行没有可停的执行点（注释/空行/声明行，或该语言没有指令映射）")
                .arg(relLine),
            6000);
        return;
    }
    m_oneShotLines.insert(docLine);
    if (m_dbgMode == DbgMode::Remote) {
        sendBreakpointsToDevice();   // 一次性表已并进 (seg,pc) 折叠
        devDebugControl(QStringLiteral("continue"));
    } else {
        collectBreakpoints();
        debugContinue();
    }
    statusBar()->showMessage(
        tr("运行到第 %1 行（一次性；命中即停，F5 可随时接手）").arg(relLine), 6000);
}

bool EditorWindow::stepToCanvasElement(const QString& pou, const QString& key,
                                       QString* why)
{
    if (m_dbgMode == DbgMode::None) {
        if (why != nullptr)
            *why = tr("单步到此要在调试会话里用：先在调试面板「启动调试」");
        return false;
    }
    if (pou.isEmpty() || key.isEmpty()) {
        if (why != nullptr) *why = tr("这一枚没有可停的执行点（拿不到元素标识）");
        return false;
    }
    bool maps = false;
    if (m_dbgMode == DbgMode::Remote) {
        if (!m_devDbgValid) {
            if (why != nullptr)
                *why = m_devDbgWhy.isEmpty() ? tr("还没有可用的调试映射：先「下载」一次")
                                             : m_devDbgWhy;
            return false;
        }
        maps = !ElementBreakpointOps(m_devDbgImage.opElements, m_devDbgImage.segPous,
                                     pou, key)
                    .empty();
    } else if (m_dbg != nullptr && m_dbg->Active()) {
        maps = m_dbg->ElementMapsToOp(pou, key);
    }
    if (!maps) {
        // 纯数据源（var/out/输入元件）、展开后无主的键：画布上点得动，执行上没有
        // 落点。说清楚比摆一个必然被拒的条目好，也比默默不反应好。
        if (why != nullptr)
            *why = tr("这一枚没有可停的执行点（纯数据源，或展开后不独占指令）");
        return false;
    }
    QStringList& dst = m_oneShotElements[pou];
    if (!dst.contains(key)) dst.append(key);
    if (m_dbgMode == DbgMode::Remote) {
        sendBreakpointsToDevice();
        devDebugControl(QStringLiteral("continue"));
    } else {
        collectBreakpoints();
        debugContinue();
    }
    statusBar()->showMessage(
        tr("单步到这一枚（一次性；命中即停，F5 可随时接手）"), 6000);
    return true;
}

// 三张画布（FBD/SFC/CFC）右键「单步到此」的共用落点：画布只交出"落点那枚的本地 id"，
// POU 归属与落点校验都在 stepToCanvasElement 一处，被拒时把它的原因摆到状态栏
// （画布自己不复算第二套"哪一枚能停"）。
void EditorWindow::onCanvasStepToElement(const QString& pou, const QString& key)
{
    QString why;
    if (!stepToCanvasElement(pou, key, &why))
        statusBar()->showMessage(why, 6000);
}

void EditorWindow::clearOneShotRun()
{
    if (m_oneShotLines.isEmpty() && m_oneShotElements.isEmpty()) return;
    m_oneShotLines.clear();
    m_oneShotElements.clear();
    // 撤了一次性断点要重折：本机把解释器的断点表换回常驻集；设备把 (seg,pc) 集
    // 重发一遍（不重发的话一次性断点还留在设备上，下一拍它还会停，而界面上那一行
    // 已经没有断点了 —— 暂停落在"没有断点的地方"比不暂停更难查）。
    if (m_dbgMode == DbgMode::Remote) {
        if (m_devDbgValid) sendBreakpointsToDevice();
    } else if (m_dbg != nullptr && m_dbg->Active()) {
        collectBreakpoints();
    }
}

void EditorWindow::clearPauseHighlights()
{
    for (const auto& [name, tab] : m_pouTabs) {
        if (auto* e = qobject_cast<StPouEditor*>(tab.editor))
            e->SetPauseLine(0);
        else if (auto* se = qobject_cast<StEditor*>(tab.editor))
            se->SetPauseLine(0);
    }
}

// 段序 -> POU 名：段与 PROGRAM 一一对应（见 runtime/OnlineChange.cpp 的断言），
// 所以即便这条暂停没有源行映射，也能说清"停在哪个 POU"。
static QString SegPouName(const std::vector<std::string>& pous, int seg)
{
    if (seg < 0 || seg >= static_cast<int>(pous.size())) return QString();
    return QString::fromStdString(pous[seg]);
}

// 文档行 -> (POU，相对行)：切到对应页签并高亮。本机仿真与设备远程调试共用 ——
// "暂停落在哪一行"在两边的含义完全一样，不该各写一遍。
bool EditorWindow::highlightDocLine(int docLine, QString* where)
{
    for (const auto& r : m_dbgRanges) {
        if (docLine < r.base || docLine >= r.base + r.count) continue;
        const QString name = QString::fromStdString(r.pou);
        openPouTab(name);
        const auto it = m_pouTabs.find(name);
        if (it == m_pouTabs.end()) break;
        const int rel = docLine - r.base + 1;
        if (auto* e = qobject_cast<StPouEditor*>(it->second.editor))
            e->SetPauseLine(rel);
        else if (auto* se = qobject_cast<StEditor*>(it->second.editor))
            se->SetPauseLine(rel);
        else if (auto* ie = qobject_cast<IlEditor*>(it->second.editor))
            ie->GotoLine(rel);
        if (where != nullptr) *where = tr("%1 行 %2").arg(name).arg(rel);
        return true;
    }
    return false;
}

// graphic segments have no "source line": a pause can only be resolved to a canvas element - switch to that POU's tab
// and highlight it through the same exit F7 diagnostics use (HighlightElement = select + scroll into view).
// the key convention matches the compile-time element spans (FBD node id / SFC step id / transition id);
// a fork shows up as "diagnostics can jump there but breakpoints will not stick".
bool EditorWindow::highlightPauseElement(const QString& pou, const QString& element)
{
    if (pou.isEmpty() || element.isEmpty()) return false;
    openPouTab(pou);
    const auto it = m_pouTabs.find(pou);
    if (it == m_pouTabs.end()) return false;
    if (auto* fe = qobject_cast<FbdEditor*>(it->second.editor)) {
        fe->HighlightElement(element);
        return true;
    }
    if (auto* se = qobject_cast<SfcEditor*>(it->second.editor)) {
        // sub-chart element keys carry the layer chain ("s2/s5"): the on-screen canvas only shows the root chart, so highlight the **host
        // macro step**, and the status bar line carries the full chain (open the sub-chart from the macro step properties to see inside).
        // root-chart keys have no slash and pass through as-is.
        const int slash = element.indexOf(QLatin1Char('/'));
        se->HighlightElement(slash < 0 ? element : element.left(slash));
        return true;
    }
    if (auto* ce = qobject_cast<CfcEditor*>(it->second.editor)) {
        // CFC 断点暂停：element 是元件 id，点亮该元件（与 FBD/SFC 同一出口）
        ce->HighlightElement(element);
        return true;
    }
    if (auto* mc = qobject_cast<MainControl*>(it->second.editor)) {
        // 批BO：LD 的暂停高亮。key 是 "R<级>/<下标链>"，解析留在库里（拼法只有
        // 一份），宿主不拆 "R" 前缀；落点走 HighlightElement，与交叉引用双击跳转
        // 同一个出口 —— 所以"诊断能跳过去"与"断点能停在该枚"用的是同一套下标。
        return mc->HighlightBreakpointKey(element) ? true : false;
    }
    return false;
}

void EditorWindow::onDebugPaused(int docLine)
{
    stopDebugFreeRun();           // a breakpoint stops the free run (CODESYS: hit = pause)
    clearOneShotRun();            // 一次性断点命中即撤（运行到光标/单步到此用完就走）
    clearPauseHighlights();
    // 断点暂停也有一帧：边沿监视计到暂停那一刻的沿，变量表随后读**同一份**快照。
    // 两次 Vars() 之间没有执行，各取一次只是白拷一份全量（M3 当初修的是同一种浪费）。
    const auto snap = (m_dbg != nullptr && m_dbg->Active())
                          ? m_dbg->Vars()
                          : std::map<std::string, ladderapp::IrValue>();
    feedEdgeMonitorFromDebug(snap);
    refreshDebugVarsFrom(snap);
    // HSIO 仿真跟调试节拍走：暂停这一拍也推进（按暂停点的输入快照），通道
    // 变量随后在 refreshDebugVars 的帧里可见 —— 实际推进在 feedEdgeMonitor
    // 之前做会重复计拍，这里与监视帧同一次收口完成（见 hsioTickFrame 调用点）。
    refreshHsioFrame();
    QString where;
    if (docLine > 0 && highlightDocLine(docLine, &where)) {
        m_dbgState->setText(
            tr("已暂停：%1（F5 继续 / F10 单周期 / F11 单行）").arg(where));
        updateDebugUi();
        return;
    }
    // 没有源行落点（LD/FBD/SFC 段的本体）：图形段按画布元素认那一枚并点亮它，
    // when ownership cannot be resolved (LD segments, pure source elements) only "paused in POU" remains to say
    const QString segPou = SegPouName(m_dbgSegPous, m_dbg->PauseSeg());
    const QString elem = m_dbg->PauseElement();
    if (!segPou.isEmpty() && !elem.isEmpty() && highlightPauseElement(segPou, elem)) {
        m_dbgState->setText(
            tr("已暂停：%1 的 %2（F5 继续 / F10 单周期 / F11 单行）")
                .arg(segPou, elem));
        updateDebugUi();
        return;
    }
    m_dbgState->setText(segPou.isEmpty()
                            ? tr("已暂停")
                            : tr("已暂停：%1（图形段，没有源码行）").arg(segPou));
    updateDebugUi();
}

void EditorWindow::onDebugCycleFinished()
{
    ++m_dbgCycle;
    if (m_dbgRunTimer.isActive()) {
        // free run: monitor frames keep arriving (edge/HSC ticks must not be dropped), but the variable table / tags / status page refresh on
        // the tick beat (debugRunTick drains them) - rebuilding the whole table every tick would choke the UI.
        feedEdgeMonitorFromDebug();
        if (m_hsioSim != nullptr) m_hsioFrame = hsioTickFrame();
        return;
    }
    // 非 free-run 收口：边沿与变量表共用一份快照 —— 两次 Vars() 之间没有执行，
    // 各取一次拿到的是两份逐字相同的全量拷贝（含 STRING 深拷贝）。
    const auto snap = (m_dbg != nullptr && m_dbg->Active())
                          ? m_dbg->Vars()
                          : std::map<std::string, ladderapp::IrValue>();
    feedEdgeMonitorFromDebug(snap);
    refreshHsioFrame();           // HSIO 仿真同一拍推进：HSC/PWM 变量进监视帧
    clearPauseHighlights();
    refreshDebugVarsFrom(snap);
    m_dbgState->setText(tr("周期 %1 完成（F5 继续运行 / F10 重跑）").arg(m_dbgCycle));
    updateDebugUi();
}

// free run (CODESYS "start/continue" semantics): cyclic scan, stops only on a breakpoint hit.
// the driver is a timer, not a tight loop - the UI must stay alive and monitor frames drain on the beat.
// ticks are caught up to the wall clock: the interpreter clock advances 1ms per tick (IrInterpreter::SetCycleTimeUs default),
// so TON/TOF are observed at real-machine speed under the 1ms/tick pace, independent of the UI refresh rate.
void EditorWindow::startDebugFreeRun()
{
    if (m_dbgMode != DbgMode::Sim || m_dbg == nullptr || !m_dbg->Active()) return;
    clearPauseHighlights();   // resuming from a breakpoint: once running, nothing is "parked on a line"
    if (!m_dbgRunTimer.isActive()) {
        m_dbgRunClock.start();
        m_dbgRunTimer.start();
    }
    m_dbgState->setText(tr("运行中（周期 %1）").arg(m_dbgCycle));
}

void EditorWindow::stopDebugFreeRun()
{
    m_dbgRunTimer.stop();
}

void EditorWindow::debugRunTick()
{
    if (m_dbgMode != DbgMode::Sim || m_dbg == nullptr || !m_dbg->Active()) {
        stopDebugFreeRun();
        return;
    }
    qint64 due = m_dbgRunClock.restart();   // logical clock 1ms/tick <-> wall clock 1ms/tick
    if (due < 1) due = 1;
    if (due > 100) due = 100;   // no catch-up burst after a stall (same rule as the runtime scan loop)
    QElapsedTimer wallBudget;
    wallBudget.start();
    for (qint64 i = 0; i < due && m_dbgRunTimer.isActive(); ++i) {
        m_dbg->Continue();   // run one tick; a breakpoint hit stops the timer via paused
        if (m_dbg->Paused()) return;
        if (wallBudget.elapsed() >= 10) break;  // 单帧最多占 10ms 主线程，把事件循环让回 UI
    }
    if (m_hsioW != nullptr && m_hsioSim != nullptr) m_hsioW->RefreshStatus();
    refreshDebugVars();
    m_dbgState->setText(tr("运行中（周期 %1）").arg(m_dbgCycle));
}

//-----------------------------------------------------------------------------
// 设备远程调试（LA1 0x0090-0x0092：断点 / 单步 / 暂停位置回显）
//
// 与本机仿真（上一段）的分工：编译产物同源（buildDebugImage），执行在设备里。
// 三种操作直接映射协议的三种 cmd（continue / step / cycle）；断点按 (seg,pc) 下发
// —— 设备不解析源码行号（运行期的 IrOp 没有行字段），"行号 ↔ Op"的换算只在上位机
// 的编译产物里。暂停位置靠 GetDebugStatus 轮询回读（协议的主动推送通道尚未启用）。
// 映射只认"最近一次下载固化下来的那一份"，工程一改即作废（见 onlineDownload /
// invalidateRemoteImage）：拿旧映射下发断点会落到别的指令上，是静默错误。
//-----------------------------------------------------------------------------
void EditorWindow::invalidateRemoteImage(const QString& why)
{
    m_devDbgValid = false;
    m_devDbgWhy = why;
    if (m_dbgMode == DbgMode::Remote) {
        // 会话还能继续（继续/单周期不依赖映射），但断点与暂停高亮都不再可信。
        // 与其显示一个可能错位的位置，不如把会话收掉、把原因说清楚。
        stopRemoteDebug();
        if (m_dbgDock != nullptr) m_dbgDock->hide();
        statusBar()->showMessage(
            tr("设备调试已结束：%1（重新下载后可再次调试）").arg(why), 10000);
    }
    refreshBreakpointList();
}

bool EditorWindow::remoteDebugReady(QString* why) const
{
    if (m_devicePage == nullptr || !m_devicePage->IsConnected()) {
        if (why != nullptr)
            *why = tr("未连接设备：先在设备管理器「通信设置」页连接 runtime");
        return false;
    }
    // 能力协商：三个调试服务是同一批引入的，验一个就够 —— 但必须验，否则对着
    // 老版本运行时会发一串必然失败的请求（现象是"点了没反应"）。
    if (!m_devicePage->HasCapability(QStringLiteral("SetBreakpoints"))) {
        if (why != nullptr)
            *why = tr("设备未通告调试服务（0x0090-0x0092）：运行时版本过旧");
        return false;
    }
    // 设备装载态：断点下发在"工程还没装载好"时会被设备以 kNotLoaded 拒掉，
    // 表现为"点了启动没反应"。在这里先拦住并把原因说成人话。
    if (!m_devicePage->DeviceLoaded()) {
        if (why != nullptr)
            *why = tr("设备尚未装载工程：先「在线→下载」一次"
                      "（调试映射也在那一步固化）");
        return false;
    }
    if (!m_devDbgValid) {
        if (why != nullptr)
            *why = m_devDbgWhy.isEmpty()
                       ? tr("还没有可用的调试映射：先「下载」一次，映射在下发成功那一刻固化")
                       : m_devDbgWhy;
        return false;
    }
    if (m_devDbgNative) {
        if (why != nullptr)
            *why = tr("设备当前是原生代码后端（不经过解释器），断点/单步无处可挂");
        return false;
    }
    return true;
}

void EditorWindow::startRemoteDebug()
{
    if (m_dbgMode == DbgMode::Remote) return;
    if (m_dbgDock != nullptr) {
        m_dbgDock->show();
        m_dbgDock->raise();
    }
    QString why;
    if (!remoteDebugReady(&why)) {
        m_dbgState->setText(tr("设备调试无法启动：%1").arg(why));
        statusBar()->showMessage(why, 10000);
        updateDebugUi();
        return;
    }
    // 镜像是下载那一份文本编出来的，段序/Op 序与设备里跑的一致 —— 所以这里可以
    // 直接把文档行换成 (seg,pc) 下发，不需要设备侧再编译一遍。
    m_dbgMode = DbgMode::Remote;
    m_dbgBase = m_devDbgImage.base;
    m_dbgRanges = m_devDbgImage.ranges;
    m_dbgSegPous = m_devDbgImage.segPous;
    m_devDbgPaused = false;
    m_devDbgSeg = -1;
    m_devDbgPc = -1;
    m_devDbgSent = false;
    m_devDbgSentCount = 0;
    // 变量表切到设备来源：只读（改值/强制在设备管理器「强制」页），内容立刻用最近
    // 一次 GetVars 快照填上；之后由 DeviceManager 的 1s 轮询继续供数（见
    // onDeviceVarsSnapshot）。设备侧没有推送通道，只能回读。
    // 监控态要先立起来：芯片/声明表那半边由 applyLiveValues 的闸门把关，晚一步就
    // 得等下一帧（1s）才有值。
    m_dbgVars->setEditTriggers(QAbstractItemView::NoEditTriggers);
    updateMonitorState();
    onDeviceVarsSnapshot();
    clearPauseHighlights();
    sendBreakpointsToDevice();
    if (m_devDbgPoll != nullptr) m_devDbgPoll->start(200);
    m_dbgState->setText(tr("设备调试：%1").arg(m_devicePage->AddressText()));
    updateDebugUi();
    pollDeviceDebugStatus();
}

void EditorWindow::stopRemoteDebug()
{
    if (m_devDbgPoll != nullptr) m_devDbgPoll->stop();
    m_devDbgPollBusy = false;
    // 清设备断点：断点属于"这次会话"。留着它，下一个接手这台机器的人会莫名停住，
    // 而且他已经找不到是谁设的（映射只在上位机手里）。
    if (m_devicePage != nullptr && m_devicePage->IsConnected())
        m_devicePage->DebugSetBreakpoints(QJsonArray(), nullptr);
    const bool wasPaused = m_devDbgPaused;
    m_devDbgPaused = false;
    m_devDbgSent = false;
    m_devDbgSentCount = 0;
    m_devDbgSeg = -1;
    m_devDbgPc = -1;
    m_dbgMode = DbgMode::None;
    if (m_dbgVars != nullptr) {
        m_dbgVars->setEditTriggers(QAbstractItemView::DoubleClicked);  // 还给本机仿真
        m_dbgVars->setRowCount(0);   // 设备值不该留在一张"本机快照"的表里
    }
    // 编辑器里的值也要一起收掉：会话结束 = 这批值已经过期，芯片/声明表「值」列还
    // 亮着会让"梯形图上还带电"变成假象（空帧就是这条显示通路的清除指令）。
    // 此时 m_monitorState 还没落回 false（updateDebugUi 在最后），闸门放行。
    onMonitorVars({}, {});
    clearPauseHighlights();
    if (m_dbgState != nullptr) {
        m_dbgState->setText(
            wasPaused ? tr("设备调试已结束；设备仍停在暂停位置"
                           "（要放它跑，去设备管理器「状态」页继续运行）")
                      : tr("未调试"));
    }
    refreshBreakpointList();
    updateDebugUi();
}

void EditorWindow::devDebugControl(const QString& cmd)
{
    if (m_devicePage == nullptr || !m_devicePage->IsConnected()) {
        statusBar()->showMessage(tr("设备未连接"), 5000);
        return;
    }
    if (!m_devDbgValid) {   // 会话途中被作废（工程改过）：不再往下发，别猜
        statusBar()->showMessage(m_devDbgWhy, 8000);
        return;
    }
    if (m_devDbgNative) {
        statusBar()->showMessage(
            tr("设备是原生代码后端：不支持单步/继续（关闭原生后端并重新下载后可用）"),
            8000);
        return;
    }
    m_devicePage->DebugControl(cmd, [this, cmd](const QJsonObject& r) {
        if (m_dbgMode != DbgMode::Remote) return;
        if (!r.value(QStringLiteral("ok")).toBool()) {
            statusBar()->showMessage(
                tr("调试命令 %1 被拒：%2")
                    .arg(cmd, r.value(QStringLiteral("message")).toString()),
                8000);
            return;
        }
        applyRemoteDebugStatus(r);
    });
}

void EditorWindow::pollDeviceDebugStatus()
{
    if (m_dbgMode != DbgMode::Remote || m_devicePage == nullptr) return;
    if (!m_devicePage->IsConnected()) return;   // 断线由连接状态信号收口
    if (m_devDbgPollBusy) return;               // 上一拍还没回来，不叠请求
    m_devDbgPollBusy = true;
    m_devicePage->QueryDebugStatus([this](const QJsonObject& r) {
        m_devDbgPollBusy = false;
        if (m_dbgMode != DbgMode::Remote) return;
        applyRemoteDebugStatus(r);
    });
}

// 调试状态 -> 面板与暂停高亮。轮询与 DebugControl 的应答同一个口径：设备侧这两个
// 服务回的是同一组字段（state/paused/seg/pc/breakCount/native）。
void EditorWindow::applyRemoteDebugStatus(const QJsonObject& reply)
{
    if (!reply.value(QStringLiteral("ok")).toBool()) return;   // 失败已在调用处提示
    m_devDbgNative = reply.value(QStringLiteral("native")).toBool();
    // 设备侧断点数变了要重排断点页眉：下发是异步的，"已下发 2 个（设备侧共 0 个）"
    // 这种半截数字留着会让人以为设备没收到
    const int prevCount = m_devDbgBreakCount;
    m_devDbgBreakCount = reply.value(QStringLiteral("breakCount")).toInt();
    if (m_devDbgBreakCount != prevCount) refreshBreakpointList();
    m_devDbgPaused = reply.value(QStringLiteral("paused")).toBool();
    m_devDbgSeg = reply.value(QStringLiteral("seg")).toInt(-1);
    m_devDbgPc = reply.value(QStringLiteral("pc")).toInt(-1);
    const QString stateName =
        reply.value(QStringLiteral("state")).toObject().value(QStringLiteral("state")).toString();
    const QString segPou = SegPouName(m_devDbgImage.segPous, m_devDbgSeg);

    if (m_devDbgNative) {
        if (m_dbgState != nullptr)
            m_dbgState->setText(tr("设备是原生代码后端：断点/单步无处可挂，面板已禁用"));
        updateDebugUi();
        return;
    }
    if (!m_devDbgPaused) {
        clearPauseHighlights();
        // 单步/单周期跑完一整拍时，引擎停在暂停态但解释器不在任何断点上（paused
        // 为假）—— 与"停在断点"分开说：那种情况下没有可指认的指令位置，别硬指一个。
        const bool heldPause = stateName == QLatin1String("pause");
        if (m_dbgState != nullptr) {
            m_dbgState->setText(
                heldPause
                    ? tr("设备已暂停（周期末或停止位；F5 继续 / F10 单周期 / F11 单步）")
                    : tr("设备运行中（%1）· 断点 %2 个")
                          .arg(stateName.isEmpty() ? tr("未知") : stateName)
                          .arg(m_devDbgBreakCount));
        }
        updateDebugUi();
        return;
    }
    // 暂停：先把 (seg,pc) 折算回文档行（只有 ST/IL 段有源行；LD/FBD/SFC 段本体为 -1）
    // 一次性断点命中即撤：不撤的话下一轮轮询它还在设备上，暂停会落在界面上已经
    // 没有断点的位置（"没有断点却停了"比"不停"更难查）。
    clearOneShotRun();
    clearPauseHighlights();
    int docLine = -1;
    if (m_devDbgSeg >= 0 &&
        m_devDbgSeg < static_cast<int>(m_devDbgImage.opDocLines.size())) {
        const auto& lines = m_devDbgImage.opDocLines[m_devDbgSeg];
        if (m_devDbgPc >= 0 && m_devDbgPc < static_cast<int>(lines.size()))
            docLine = lines[m_devDbgPc];
    }
    QString where;
    if (docLine > 0 && highlightDocLine(docLine, &where)) {
        if (m_dbgState != nullptr)
            m_dbgState->setText(tr("设备已暂停：%1（F5 继续 / F10 单周期 / F11 单步）")
                                    .arg(where));
    } else {
        // graphic segment (FBD/SFC): there is no source line, so resolve the pause through the
        // element ownership table and light that item up -- same rule as the local session's
        // PauseElement (ElementOwnerAt: stopped inside an unfolded FB body it reports the box or
        // transition that called it in). When nothing owns the position, fall back to "which POU".
        const QString elem =
            ElementOwnerAt(m_devDbgImage.opElements, m_devDbgSeg, m_devDbgPc);
        if (!segPou.isEmpty() && !elem.isEmpty() && highlightPauseElement(segPou, elem)) {
            if (m_dbgState != nullptr)
                m_dbgState->setText(
                    tr("设备已暂停：%1 的 %2（F5 继续 / F10 单周期 / F11 单步）")
                        .arg(segPou, elem));
        } else {
            // 没有源行落点：切到那个 POU 的页签 —— 高亮不了具体行，至少让人看到是哪个 POU
            if (!segPou.isEmpty()) openPouTab(segPou);
            if (m_dbgState != nullptr) {
                m_dbgState->setText(
                    segPou.isEmpty()
                        ? tr("设备已暂停：段 %1 第 %2 条指令（F5 继续 / F10 单周期 / F11 单步）")
                              .arg(m_devDbgSeg)
                              .arg(m_devDbgPc)
                        : tr("设备已暂停：%1 第 %2 条指令（该语言暂无元素映射，"
                             "F5 继续 / F10 单周期 / F11 单步）")
                              .arg(segPou)
                              .arg(m_devDbgPc));
            }
        }
    }
    updateDebugUi();
}

// breakpoints -> the (seg,pc) set the device speaks. Three sources fold into one batch:
//   - ST/IL document lines, through opDocLines;
//   - canvas element keys (FBD nodes / SFC steps and transitions), through opElements --
//     the same ownership table the local session uses (ElementBreakpointOps), so a device
//     session and a local run stop on the same Op for the same breakpoint;
//   - LD canvas keys (rung "R3" and element "R3/2.1"), through opElements -- 批BO：LD
//     的编译器现在会随 IR 多给一张与 ops 同下标的 opOwners（上位机专用，不进工程、
//     不下发），折出来的就是这里要的 span。此前 LD 断点只有编辑器本地仿真认，
//     设备会话折不出 pc —— 同一枚元件在本地与设备上停在同一条 Op。
// The device never learns about lines or element ids: identity mapping stays editor-side, so
// any device speaking the 0x0090 shape works without a protocol change.
void EditorWindow::sendBreakpointsToDevice()
{
    if (m_devicePage == nullptr || !m_devicePage->IsConnected()) return;
    if (!m_devDbgValid) {   // 映射作废时不下发（调用处已经把原因说给用户了）
        refreshBreakpointList();
        return;
    }
    QJsonArray bps;
    // defensive dedup: the line table and the element table are separate sources folding into ONE
    // position space, and the device-side count is user-visible -- a duplicate would inflate it
    // without adding a stop point.
    std::set<std::pair<int, int>> seen;
    auto addBp = [&bps, &seen](int seg, int pc) {
        if (!seen.insert({seg, pc}).second) return;
        QJsonObject bp;
        bp.insert(QStringLiteral("seg"), seg);
        bp.insert(QStringLiteral("pc"), pc);
        bps.append(bp);
    };
    for (int line : breakpointDocLines() + m_oneShotLines) {
        for (size_t seg = 0; seg < m_devDbgImage.opDocLines.size(); ++seg) {
            const auto& lines = m_devDbgImage.opDocLines[seg];
            for (int pc = 0; pc < static_cast<int>(lines.size()); ++pc) {
                if (lines[pc] != line) continue;
                addBp(static_cast<int>(seg), pc);
                // 一行只挂**第一个** Op：一行可能编出多个 Op（FB 调用展开等），
                // 而设备侧的单步只有"跑到下一个断点"这一种，同行的第二个断点会让
                // 单步原地停在同一个源码行上，看起来像没动。
                // （本机会话不受此限：它有 StepLine 逐行步进，所以那边保持"全挂"。）
                break;
            }
        }
    }
    // 一次性元素断点（画布单步到此）与常驻元素断点折叠进同一批：(seg,pc) 去重由
    // addBp 负责，两边同一个落点只会发一次。
    QHash<QString, QStringList> elemBps = elementBreakpoints();
    int unfolded = 0;
    for (auto it = m_oneShotElements.cbegin(); it != m_oneShotElements.cend(); ++it) {
        QStringList& dst = elemBps[it.key()];
        for (const QString& k : it.value())
            if (!dst.contains(k)) dst.append(k);
    }
    for (auto it = elemBps.cbegin(); it != elemBps.cend(); ++it)
        for (const QString& key : it.value()) {
            const auto locs = ElementBreakpointOps(m_devDbgImage.opElements,
                                                   m_devDbgImage.segPous, it.key(), key);
            for (const auto& loc : locs) addBp(loc.first, loc.second);
            // 批BR：一枚都折不出来 = 这个断点在设备上没有落点。以前它只是"批次里少
            // 一个坐标"，界面上看不见 —— 现象就是"设了、发了、永远不停"。点名它。
            if (locs.empty()) ++unfolded;
        }
    m_devDbgUnfolded = unfolded;
    // 批BO #12 取证（临时）：折出来的落点与镜像段长打一行，便于和 PLC 日志对表
    if (qEnvironmentVariableIsSet("LADDERAPP_BP_TRACE")) {
        QString segs;
        for (size_t s = 0; s < m_devDbgImage.segments.size(); ++s)
            segs += QStringLiteral(" %1#%2").arg(QString::fromStdString(m_devDbgImage.segPous[s]))
                        .arg(m_devDbgImage.segments[s].size());
        std::fprintf(stderr, "bp_trace: image segs:%s\n", segs.toLocal8Bit().constData());
        for (const QJsonValue& v : bps) {
            const QJsonObject o = v.toObject();
            std::fprintf(stderr, "bp_trace: -> seg=%d pc=%d\n",
                         o.value(QStringLiteral("seg")).toInt(),
                         o.value(QStringLiteral("pc")).toInt());
        }
    }
    m_devDbgSent = true;
    m_devDbgSentCount = bps.size();
    m_devicePage->DebugSetBreakpoints(bps, [this](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            m_devDbgSent = false;
            statusBar()->showMessage(
                tr("断点下发失败：%1").arg(r.value(QStringLiteral("message")).toString()),
                8000);
        }
        refreshBreakpointList();
    });
}

// 断点汇总表：跨 POU 列出"现在有哪些断点"，并说清它们能不能下发到设备（映射是否
// 有效）。没有这一处，图形语言的断点就完全没有可见的落点（LD/FBD 侧还没有就地 UI）。
void EditorWindow::refreshBreakpointList()
{
    if (m_dbgBpTable == nullptr) return;
    const QSet<int> lines = breakpointDocLines();
    std::map<std::string, int> base;
    std::vector<DbgRange> ranges;
    computeDocLineBase(m_doc, &base, &ranges);
    QVector<QPair<QString, int>> rows;
    for (int line : lines) {
        for (const auto& r : ranges) {
            if (line < r.base || line >= r.base + r.count) continue;
            rows.push_back({QString::fromStdString(r.pou), line - r.base + 1});
            break;
        }
    }
    std::sort(rows.begin(), rows.end(), [](const QPair<QString, int>& a,
                                           const QPair<QString, int>& b) {
        return a.first == b.first ? a.second < b.second : a.first < b.first;
    });
    // canvas breakpoints follow the same POU's line breakpoints: graphic segments have no "line" to sort by, so the position column holds the element id
    // (the one F9 marked); sorting still prefers POU, then position
    QVector<QPair<QString, QString>> pos;
    for (const auto& r : rows)
        pos.push_back({r.first, QString::number(r.second)});
    const QHash<QString, QStringList> elemBps = elementBreakpoints();
    for (auto it = elemBps.cbegin(); it != elemBps.cend(); ++it)
        for (const QString& k : it.value()) pos.push_back({it.key(), k});
    std::sort(pos.begin(), pos.end(), [](const QPair<QString, QString>& a,
                                          const QPair<QString, QString>& b) {
        return a.first == b.first ? a.second < b.second : a.first < b.first;
    });
    m_dbgBpTable->setRowCount(pos.size());
    for (int i = 0; i < pos.size(); ++i) {
        auto* nameIt = new QTableWidgetItem(pos[i].first);
        auto* lineIt = new QTableWidgetItem(pos[i].second);
        nameIt->setFlags(nameIt->flags() & ~Qt::ItemIsEditable);
        lineIt->setFlags(lineIt->flags() & ~Qt::ItemIsEditable);
        m_dbgBpTable->setItem(i, 0, nameIt);
        m_dbgBpTable->setItem(i, 1, lineIt);
    }
    if (m_dbgBpState != nullptr) {
        QString text;
        if (m_dbgMode == DbgMode::Remote)
            // N = what the last push actually carried (lines + elements after the (seg,pc) fold);
            // the device-side number is what the device acked -- a gap between them means some
            // breakpoint owns no op and could not be folded into a position.
            text = tr("已下发 %1 个（设备侧共 %2 个）")
                       .arg(m_devDbgSentCount)
                       .arg(m_devDbgBreakCount);
        else if (m_devDbgValid)
            text = tr("映射就绪（%1 个断点）：启动设备调试时下发").arg(pos.size());
        else
            text = m_devDbgWhy.isEmpty()
                       ? tr("映射未就绪：先下载一次（见「在线→下载」）")
                       : tr("映射不可用：%1").arg(m_devDbgWhy);
        // 批BR：两类"看得见却停不下来"的成因点名（折不出落点的断点 / 有指令却没归属表
        // 的 LD 产物），宁可多说一句，不要再留"发了但永远不停"这种无从下手的静默态。
        if (m_devDbgValid && m_devDbgUnfolded > 0)
            text += tr(" · %1 枚画布断点折不出落点").arg(m_devDbgUnfolded);
        if (!m_devDbgImage.ldNoOwners.empty())
            text += tr(" · 梯形图 %1 的产物没有归属表（保存一次工程即可）")
                        .arg(QString::fromStdString(m_devDbgImage.ldNoOwners[0]));
        m_dbgBpState->setText(text);
    }
    if (m_btnBpSend != nullptr) m_btnBpSend->setEnabled(m_devDbgValid && pos.size() > 0);
    if (m_btnBpClear != nullptr) m_btnBpClear->setEnabled(true);
}

void EditorWindow::feedEdgeMonitorFromDebug()
{
    if (!m_dbg || !m_dbg->Active()) return;
    feedEdgeMonitorFromDebug(m_dbg->Vars());
}

void EditorWindow::feedEdgeMonitorFromDebug(
    const std::map<std::string, ladderapp::IrValue>& snap)
{
    if (!m_dbg || !m_dbg->Active()) return;
    // IrValue -> 0/1：调试快照是全量槽位（含 FB 实例内部量），非 0 即当 TRUE
    // 判沿。REAL 槽按 d != 0、STRING 槽按非空 —— 微分监视登记的通常是 BOOL
    // 声明名，落不到这两种形态，但 IO 位/实例成员混进快照时也不至于崩。
    std::map<std::string, long long> numeric;
    std::map<std::string, std::string> text;   // STRING 槽的显示文本：SFC 标志面板的 CurrentStep/ErrorStep 一族读它
    for (const auto& [k, v] : snap) {
        if (v.kind == ladderapp::IrValue::Kind::Str) {
            text.emplace(k, v.s);
            numeric.emplace(k, v.s.empty() ? 0 : 1);
            continue;
        }
        const long long n = v.kind == ladderapp::IrValue::Kind::Int ? v.i
                            : v.kind == ladderapp::IrValue::Kind::Real
                                ? (v.d != 0 ? 1 : 0)
                                : (!v.s.empty() ? 1 : 0);
        numeric.emplace(k, n);
    }
    if (m_edgeMon != nullptr && !numeric.empty()) m_edgeMon->FeedSnapshot(numeric);
    // SFC 标志面板：与上面同一帧。只跟当前页（活动页是 SFC 才喂 POU 名，
    // 其余页喂空 = 值列 "—"）。
    if (m_sfcFlags != nullptr) {
        QString sfcPou;
        QSet<QString> unused;
        if (auto* se = qobject_cast<SfcEditor*>(activePageEditor())) {
            sfcPou = currentPouName();
            unused = se->DisabledFlagNames();
        }
        m_sfcFlags->SetUnusedFlags(unused);
        m_sfcFlags->FeedFrame(sfcPou, numeric, text);
    }
}

//-----------------------------------------------------------------------------
// 本地高速IO 运行期仿真（调试会话内驱动；组态在本地高速IO 页签）
//-----------------------------------------------------------------------------

// 状态页 RUN/STOP：建/拆仿真器。RUN 时按当前文档组态构造，X 端子电平初始为
// 虚拟通道输入位（拨钮先于 RUN 扳动也不丢电平）；STOP 时按组态把 Y 摆成
// 保持/预设（LocalHsioSim::SetRunning(false) 的语义），随后一次输出推送落进
// 虚拟通道 —— 程序此后不再运行，输出位就是"停机输出"。
void EditorWindow::hsioStartSimulation(bool on)
{
    if (on) {
        if (m_hsioSim != nullptr && m_hsioSim->Running()) return;
        if (m_dbg == nullptr || !m_dbg->Active()) {
            if (m_hsioW != nullptr) m_hsioW->RefreshStatus();
            return;   // 没有调试会话就没有推进者，开关只改文案（状态页已提示）
        }
        if (m_hsioSim == nullptr)
            m_hsioSim = new ladderapp::LocalHsioSim(m_doc.localHsio);
        else
            m_hsioSim->LoadConfig(m_doc.localHsio);
        // X 电平以拨钮/通道现状为起点：把虚拟通道输入位灌回仿真器
        auto& ch = m_dbg->Io();
        for (int i = 0; i < ladderapp::LocalHsioConfig::kXCount; ++i)
            m_hsioSim->FeedX(i, ch.ReadInputBit(static_cast<size_t>(i)));
        m_hsioSim->SetRunning(true);
        if (m_msgs != nullptr)
            m_msgs->AddMessage(MessagePanel::Info,
                               tr("本地高速IO仿真已启动：X 拨钮经 %I 映像进入程序，"
                                  "HSC 按沿计数，PWM 波形写 %Q 映像"));
    } else {
        if (m_hsioSim == nullptr) return;
        m_hsioSim->SetRunning(false);
        hsioPushOutputs();   // 停机输出（保持/预设）落到虚拟通道
        if (m_msgs != nullptr)
            m_msgs->AddMessage(MessagePanel::Info, tr("本地高速IO仿真已停止"));
    }
    if (m_hsioW != nullptr) m_hsioW->RefreshStatus();
}

// 推进一拍（一个调试周期 = 一拍）并产出通道变量帧：
//   HSC<ch>_CVNT/RISE/FALL —— 当前值/升沿/降沿（DINT），监视表直接可见；
//   PWM<j>_OUT —— 当前波形电平（BOOL），同样进帧。
// 拨钮电平只在周期头读一次（过程映像语义：程序看到的是本周期头的输入快照，
// 周期内扳拨钮影响的是下一拍）。
std::map<std::string, long long> EditorWindow::hsioTickFrame()
{
    std::map<std::string, long long> frame;
    if (m_hsioSim == nullptr || m_dbg == nullptr || !m_dbg->Active())
        return frame;
    auto& ch = m_dbg->Io();
    for (int i = 0; i < ladderapp::LocalHsioConfig::kXCount; ++i)
        m_hsioSim->FeedX(i, ch.ReadInputBit(static_cast<size_t>(i)));
    m_hsioSim->Tick(static_cast<double>(m_doc.ethercat.cycleUs) / 1000.0);
    hsioPushOutputs();
    char key[32];
    for (int c = 0; c < ladderapp::LocalHsioConfig::kHscCount; ++c) {
        if (!m_hsioSim->Config().hsc[c]) continue;
        std::snprintf(key, sizeof(key), "HSC%d_CVNT", c);
        frame.emplace(key, m_hsioSim->Count(c));
        std::snprintf(key, sizeof(key), "HSC%d_RISE", c);
        frame.emplace(key, m_hsioSim->Rises(c));
        std::snprintf(key, sizeof(key), "HSC%d_FALL", c);
        frame.emplace(key, m_hsioSim->Falls(c));
    }
    for (int j = 0; j < ladderapp::LocalHsioConfig::kPwmCount; ++j) {
        if (!m_hsioSim->Config().pwm[j]) continue;
        std::snprintf(key, sizeof(key), "PWM%d_OUT", j);
        frame.emplace(key, m_hsioSim->Y(ladderapp::LocalHsioConfig::kPwmOutput[j]) ? 1 : 0);
    }
    return frame;
}

// 仿真 Y 电平 -> 虚拟通道输出位。PWM 使能端子的波形由此落地；未使能端子
// 写 false 会顶掉程序对同一 %QX 位的写入 —— 本体端子被 PWM 组态占用后就不再
// 是一般输出，GX 同语义，状态页端子轨上已标"PWM输出"。
void EditorWindow::hsioPushOutputs()
{
    if (m_hsioSim == nullptr || m_dbg == nullptr || !m_dbg->Active()) return;
    auto& ch = m_dbg->Io();
    for (int i = 0; i < ladderapp::LocalHsioConfig::kYCount; ++i)
        ch.WriteOutputBit(static_cast<size_t>(i), m_hsioSim->Y(i));
}

// 拍收口：推进一拍、帧存成员（refreshDebugVars 把它附加进监视表）、状态页
// 回读刷新。没在调试会话里就什么都不做（仿真器没有推进者）。
void EditorWindow::refreshHsioFrame()
{
    if (m_hsioSim == nullptr) return;
    m_hsioFrame = hsioTickFrame();
    if (m_hsioW != nullptr) m_hsioW->RefreshStatus();
}

std::map<std::string, std::string> EditorWindow::DeclTypeMapOf(
    const ladderapp::ProjectDoc& doc)
{
    std::map<std::string, std::string> types;
    for (const auto& g : doc.globals) types[g.name] = g.type;
    for (const auto& p : doc.pous)
        for (const auto& v : p.vars) types[v.name] = v.type;
    return types;
}

std::string EditorWindow::DeclTypeLookup(const std::map<std::string, std::string>& types,
                                         const std::string& name)
{
    auto it = types.find(name);
    if (it != types.end()) return it->second;
    const size_t us = name.find('_');
    if (us != std::string::npos && us + 1 < name.size()) {
        // "实例_变量"：取第一个下划线之后的部分再查一次（被调 POU 的声明类型）
        it = types.find(name.substr(us + 1));
        if (it != types.end()) return it->second;
    }
    return {};
}

const std::map<std::string, std::string>& EditorWindow::cachedDeclTypeMap() const
{
    if (m_declTypeCacheVersion != m_docVersion) {
        m_declTypeCache = DeclTypeMapOf(m_doc);
        m_declTypeCacheVersion = m_docVersion;
    }
    return m_declTypeCache;
}

// 单个页签的实时值下发：声明表与画布同一个出口。
// 用途有两处：本机仿真每拍只推当前可见页；在线监视切页签时用最后一帧补推
// （隐藏页不逐帧刷，见 applyLiveValues / pushLiveCanvasToTab）。
void EditorWindow::pushLiveValuesToTab(
    const QString& pouName,
    const std::map<std::string, long long>& numeric,
    const std::map<std::string, std::string>& text)
{
    auto it = m_pouTabs.find(pouName);
    if (it == m_pouTabs.end()) return;
    PouTab& tab = it->second;
    // 本机仿真不走 applyLiveValues 的监控态闸门（那条是**在线监控**专用），
    // 这里直接灌声明表；VarTableWidget 自己的 m_monitorMode 闸门仍在。
    const QMap<QString, QString> liveQ = BuildLiveQ(numeric, text);
    applyLiveValuesToTab(tab, liveQ);
    // 画布分发与在线监视同一个出口（以前这里抄了一份，SFC/FBD/CFC 分支已经漂移）
    pushLiveCanvasToTab(pouName, tab, numeric, text, liveQ, /*skipHiddenCanvas=*/false);
}

void EditorWindow::refreshDebugVars()
{
    if (!m_dbg || !m_dbg->Active()) return;
    refreshDebugVarsFrom(m_dbg->Vars());
}

void EditorWindow::refreshDebugVarsFrom(const std::map<std::string, ladderapp::IrValue>& snap)
{
    if (!m_dbg || !m_dbg->Active()) return;
    m_dbgVarUpdating = true;
    const std::map<std::string, std::string>& declTypes = cachedDeclTypeMap();
    // 一份快照两处用（变量行 + 表达式求值）：两次调 Vars() 会拿到两个时刻的值，
    // 同一屏里 "N=5" 与 "N*2=12" 这种自相矛盾就是这么来的。
    // （快照由调用方给：同一拍还要喂边沿监视时只取一次，见 onDebugPaused。）
    // 表达式求值的变量查找：先精确名，再大小写不敏感兜底（IEC 标识符不分大小写，
    // 用户敲 n 与工程里的 N 应当指同一格）。类型表用来区分 BOOL 与整数 —— 槽里
    // 都是 0/1，不给 BOOL 身份的话 TRUE AND ... 会被判成"BOOL 不支持算术"。
    auto lookup = [&snap, &declTypes](const std::string& name, ladderapp::expreval::Value& out) {
        auto it = snap.find(name);
        if (it == snap.end()) {
            auto lowEq = [](const std::string& a, const std::string& b) {
                if (a.size() != b.size()) return false;
                for (std::size_t i = 0; i < a.size(); ++i)
                    if (std::tolower(static_cast<unsigned char>(a[i])) !=
                        std::tolower(static_cast<unsigned char>(b[i])))
                        return false;
                return true;
            };
            for (auto p = snap.begin(); p != snap.end(); ++p)
                if (lowEq(p->first, name)) { it = p; break; }
            if (it == snap.end()) return false;
        }
        const std::string ty = DeclTypeLookup(declTypes, it->first);
        if (ty == "BOOL") {
            out = ladderapp::expreval::Value::Bool(it->second.i != 0);
        } else if (it->second.kind == ladderapp::IrValue::Kind::Real) {
            out = ladderapp::expreval::Value::Real(it->second.d);
        } else if (it->second.kind == ladderapp::IrValue::Kind::Str) {
            out = ladderapp::expreval::Value::Str(it->second.s);
        } else {
            out = ladderapp::expreval::Value::Int(it->second.i);
        }
        return true;
    };

    // 声明类型查询（给求值器的位宽与类型转换用）：与上面的查找同一条口径 ——
    // 先精确名，再大小写不敏感兜底（IEC 标识符不分大小写，用户敲 n 与 N 是同一格）。
    auto typeOf = [&declTypes](const std::string& name) {
        std::string t = DeclTypeLookup(declTypes, name);
        if (!t.empty()) return t;
        auto lowEq = [](const std::string& a, const std::string& b) {
            if (a.size() != b.size()) return false;
            for (std::size_t i = 0; i < a.size(); ++i)
                if (std::tolower(static_cast<unsigned char>(a[i])) !=
                    std::tolower(static_cast<unsigned char>(b[i])))
                    return false;
            return true;
        };
        for (const auto& kv : declTypes)
            if (lowEq(kv.first, name)) return kv.second;
        return std::string();
    };

    // 变量行：非内部变量（$ 前缀）在前，其余按名排序。
    // N8：本轮同步构造 numeric / text，调试表与下方声明表/画布共用同一份格式化文本，
    // 避免同一帧对每个变量调两次 FormatIecValueText。
    std::map<std::string, long long> dbgNumeric;
    std::map<std::string, std::string> dbgText;
    std::vector<std::pair<std::string, std::string>> varRows;
    varRows.reserve(snap.size() + m_hsioFrame.size());
    for (const auto& [k, v] : snap) {
        // 按值形态 + 声明类型给文本：只出 AsInt 的话 REAL 丢小数、STRING/WSTRING
        // 直接显示 0（看起来像"变量没值"，实际值就在槽里）
        std::string formatted = ladderapp::FormatIecValueText(v, DeclTypeLookup(declTypes, k));
        dbgNumeric[k] = v.i;
        dbgText[k] = formatted;
        varRows.emplace_back(k, std::move(formatted));
    }
    // 本地高速IO 通道变量（HSC*_CVNT/RISE/FALL、PWM*_OUT）附加在表尾：
    // 它们不在解释器槽表里（仿真器住在会话外），但监视表是"运行值的唯一窗口"
    for (const auto& [k, n] : m_hsioFrame) {
        std::string s = std::to_string(n);
        dbgNumeric[k] = n;
        dbgText[k] = s;
        varRows.emplace_back(k, std::move(s));
    }
    std::sort(varRows.begin(), varRows.end(),
              [](const auto& a, const auto& b) {
                  const bool ai = !a.first.empty() && a.first[0] == '$';
                  const bool bi = !b.first.empty() && b.first[0] == '$';
                  if (ai != bi) return ai < bi;
                  return a.first < b.first;
              });
    // 监视表达式排最前（先算再拼，不能先拼后排序 —— 排序会把它们打散到变量堆里）。
    // 求值失败给 "—" + 原因，不印 0：0 会被读成"这个表达式的值就是 0"。
    std::vector<std::pair<std::string, std::string>> rows;
    std::vector<std::string> tips;   // 与 rows 平行；空 = 没有提示
    for (const QString& expr : m_watchExprs) {
        ladderapp::expreval::Value v;
        std::string why;
        const bool ok = ladderapp::expreval::Eval(expr.toStdString(), lookup, typeOf, v, why);
        rows.emplace_back(expr.toStdString(), ok ? ladderapp::expreval::Format(v) : "—");
        tips.push_back(ok ? std::string() : why);
    }
    const int exprCount = static_cast<int>(rows.size());
    for (const auto& r : varRows) {
        rows.push_back(r);
        tips.emplace_back();
    }
    m_dbgVars->setUpdatesEnabled(false);
    m_dbgVars->setRowCount(static_cast<int>(rows.size()));
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        auto* nameIt = m_dbgVars->item(i, 0);
        auto* valIt = m_dbgVars->item(i, 1);
        auto* markIt = m_dbgVars->item(i, 2);
        if (!nameIt) {
            nameIt = new QTableWidgetItem;
            m_dbgVars->setItem(i, 0, nameIt);
            valIt = new QTableWidgetItem;
            m_dbgVars->setItem(i, 1, valIt);
            markIt = new QTableWidgetItem;
            m_dbgVars->setItem(i, 2, markIt);
        }
        const QString nameQ = QString::fromStdString(rows[i].first);
        if (nameIt->text() != nameQ) nameIt->setText(nameQ);
        if (nameIt->flags() & Qt::ItemIsEditable)
            nameIt->setFlags(nameIt->flags() & ~Qt::ItemIsEditable);
        const QString valQ = QString::fromStdString(rows[i].second);
        if (valIt->text() != valQ) valIt->setText(valQ);
        const bool isExpr = i < exprCount;
        if (isExpr) {
            // 表达式行不是变量：值列**不可编辑**。可编辑的话双击会走 itemChanged
            // 那条路，拿表达式原文当变量名去 ForceVar（必然失败还弹一句莫名其妙的错）。
            if (valIt->flags() & Qt::ItemIsEditable)
                valIt->setFlags(valIt->flags() & ~Qt::ItemIsEditable);
            nameIt->setToolTip(tr("监视表达式（右键可删除）"));
            valIt->setToolTip(tips[i].empty() ? tr("监视表达式的求值结果")
                                              : QString::fromStdString(tips[i]));
            const QString eqMark = QStringLiteral("=");
            if (markIt->text() != eqMark) markIt->setText(eqMark);
            markIt->setToolTip(tr("监视表达式"));
            if (markIt->flags() & Qt::ItemIsEditable)
                markIt->setFlags(markIt->flags() & ~Qt::ItemIsEditable);
            continue;
        }
        // 强制态要在表里看得见：被强制的槽会吞掉程序的后续写入，只显示值不显示标记
        // 会让人以为"程序算错了"，其实值是被冻结的。
        const bool forced = m_dbg->IsForced(nameQ);
        const QString fMark = forced ? QStringLiteral("●") : QString();
        if (markIt->text() != fMark) markIt->setText(fMark);
        markIt->setToolTip(forced ? tr("已强制：右键可解除") : QString());
        if (markIt->flags() & Qt::ItemIsEditable)
            markIt->setFlags(markIt->flags() & ~Qt::ItemIsEditable);
    }
    m_dbgVars->setUpdatesEnabled(true);
    m_dbgVarUpdating = false;

    // 同一帧快照也下发到各 POU 的声明表「值」列。不做的话：梯形图方块上的芯片和
    // 下方调试面板都是实时值，上方声明表却停在初始 FALSE —— 同一个变量在同一屏
    // 里出现两个值，用户完全对不上号（本轮排查的就是这个）。
    //
    // 为什么不能靠 applyLiveValues 那条现成的路：它是**在线监控**专用，入口有
    // `if (!m_monitorState) return`，而本机仿真不走监控态；而
    // VarTableWidget::SetLiveValues 自己的闸门是 `if (!m_monitorMode) return`
    // （值列只在监控态可见），那个闸门在这里已经满足（值列可见即 monitorMode）。
    // 所以这里直接下发，不复用 applyLiveValues 的 m_monitorState 判断。
    //
    // 用上面那份 snap，不再取第二次：本机仿真的解释器只在 UI 线程里推进
    // （debugRunTick / onDebugPaused 调 Continue），两次 Vars() 之间没有执行，
    // 两份快照逐字相同 —— 再取一次只是把整表深拷贝（含 STRING 槽）白做一遍，
    // 还会给"两处显示差一拍"留下把柄。真要按不同帧显示就是 bug，不是优化。
    {
        if (!dbgText.empty()) m_lastValueText = dbgText;   // "准备值"对话框的"当前值"来源
        m_lastDbgNumeric = dbgNumeric;
        m_lastDbgText = dbgText;
        // 仅向当前可见页签推送本帧实时值（隐藏页签在切回时由 currentChanged 补推一帧）
        const QString activePou = currentPouName();
        if (!activePou.isEmpty())
            pushLiveValuesToTab(activePou, dbgNumeric, dbgText);
    }
    // 本机仿真同样把强制/准备标记推给 LD 画布（调试会话的强制来自监视表双击/
    // 声明表，本函数是每拍收口，正好当同步点）。
    pushForceMarks();
}

// ---- 设备调试态的变量值：GetVars 快照 -> 编辑器显示通路 ----
// 与本机那条（refreshDebugVars/onMonitorVars）的分工：那个的源是内嵌解释器的槽表，
// 这个的源是设备回读的快照。两者只在各自的调试态往同一批显示位置里写，不混排 ——
// "这个值是从哪儿来的"必须有唯一答案。
//
// 为什么要走 onMonitorVars 而不是自己画：ST 内联芯片、LD 方块芯片、FBD 引脚、
// SFC 激活步、各声明表的「值」列、微分监视器都在那一处收口。设备调试时它们的源
// 换成设备快照，显示形态（排版/类型）与在线/本机调试完全一致，用户看不出区别。
void EditorWindow::onDeviceVarsSnapshot()
{
    if (m_dbgMode != DbgMode::Remote || m_devicePage == nullptr) return;
    std::map<std::string, long long> numeric;
    std::map<std::string, std::string> text;
    buildDeviceVarsViews(m_devicePage->VarSnapshotJson(), &numeric, &text);
    onMonitorVars(numeric, text);
    fillDeviceVarsTable(text, numeric);
}

void EditorWindow::buildDeviceVarsViews(const QJsonObject& snapshot,
                                        std::map<std::string, long long>* numeric,
                                        std::map<std::string, std::string>* text) const
{
    if (numeric == nullptr || text == nullptr) return;
    const std::map<std::string, std::string>& declTypes = cachedDeclTypeMap();
    for (auto it = snapshot.constBegin(); it != snapshot.constEnd(); ++it) {
        const std::string name = it.key().toStdString();
        const std::string type = DeclTypeLookup(declTypes, name);
        const QJsonValue v = it.value();
        ladderapp::IrValue iv;
        long long n = 0;
        if (v.isBool()) {
            n = v.toBool() ? 1 : 0;
            iv = ladderapp::IrValue(n);
        } else if (v.isString()) {
            const QString s = v.toString();
            n = s.isEmpty() ? 0 : 1;
            iv = ladderapp::IrValue::FromStr(s.toStdString());
        } else if (v.isDouble()) {
            const double d = v.toDouble();
            // 形态按**声明类型**判：设备只回数值，REAL 与 DINT 在 JSON 里都是数字。
            // 查不到声明就按"有小数才是实型"这条保守判据（不硬猜）。
            const bool real = type.find("REAL") != std::string::npos || d != std::floor(d);
            if (real) {
                n = d != 0.0 ? 1 : 0;
                iv = ladderapp::IrValue::FromReal(d);
            } else {
                n = static_cast<long long>(d);
                iv = ladderapp::IrValue(n);
            }
        } else {
            continue;   // null/对象/数组：设备变量表里没有这种形态，跳过而不是编一个
        }
        numeric->emplace(name, n);
        text->emplace(name, ladderapp::FormatIecValueText(iv, type));
    }
}

void EditorWindow::fillDeviceVarsTable(const std::map<std::string, std::string>& text,
                                       const std::map<std::string, long long>& numeric)
{
    if (m_dbgVars == nullptr) return;
    // 与 refreshDebugVars 同一条排序：编译期临时槽（$ 前缀）排最后 —— 它们不是
    // 用户写的变量，混在前面会把真正的变量挤出视野
    std::vector<std::pair<std::string, std::string>> varRows;
    varRows.reserve(text.size());
    for (const auto& kv : text) varRows.push_back(kv);
    std::sort(varRows.begin(), varRows.end(), [](const auto& a, const auto& b) {
        const bool ai = !a.first.empty() && a.first[0] == '$';
        const bool bi = !b.first.empty() && b.first[0] == '$';
        if (ai != bi) return ai < bi;
        return a.first < b.first;
    });

    // 远程调试同样支持监视表达式求值（与本机仿真对等）
    std::vector<std::pair<std::string, std::string>> rows;
    std::vector<std::string> tips;
    if (!m_watchExprs.isEmpty() && m_devicePage != nullptr) {
        const QJsonObject snap = m_devicePage->VarSnapshotJson();
        const std::map<std::string, std::string>& declTypes = cachedDeclTypeMap();
        auto lookup = [&](const std::string& nm, ladderapp::expreval::Value& out) -> bool {
            const QString qn = QString::fromStdString(nm);
            QJsonValue v = snap.value(qn);
            if (v.isUndefined()) {
                for (auto it = snap.constBegin(); it != snap.constEnd(); ++it) {
                    if (it.key().compare(qn, Qt::CaseInsensitive) == 0) {
                        v = it.value();
                        break;
                    }
                }
            }
            if (v.isUndefined() || v.isNull()) return false;
            const std::string tp = DeclTypeLookup(declTypes, nm);
            if (v.isBool()) {
                out = ladderapp::expreval::Value::Bool(v.toBool());
                return true;
            }
            if (v.isString()) {
                out = ladderapp::expreval::Value::Str(v.toString().toStdString());
                return true;
            }
            if (v.isDouble()) {
                const double d = v.toDouble();
                if (tp == "BOOL") {
                    out = ladderapp::expreval::Value::Bool(d != 0.0);
                    return true;
                }
                const bool real = tp.find("REAL") != std::string::npos || d != std::floor(d);
                out = real ? ladderapp::expreval::Value::Real(d)
                           : ladderapp::expreval::Value::Int(static_cast<long long>(d));
                return true;
            }
            return false;
        };
        auto typeOf = [&](const std::string& nm) -> std::string {
            return DeclTypeLookup(declTypes, nm);
        };
        for (const QString& expr : m_watchExprs) {
            ladderapp::expreval::Value ev;
            std::string why;
            const bool ok = ladderapp::expreval::Eval(expr.toStdString(), lookup, typeOf, ev, why);
            rows.emplace_back(expr.toStdString(), ok ? ladderapp::expreval::Format(ev) : "—");
            tips.push_back(ok ? std::string() : why);
        }
    }
    const int exprCount = static_cast<int>(rows.size());
    for (const auto& r : varRows) {
        rows.push_back(r);
        tips.emplace_back();
    }

    m_dbgVarUpdating = true;   // 填表期间不触发 itemChanged 的强制分支
    m_dbgVars->setRowCount(static_cast<int>(rows.size()));
    const QJsonObject forces = m_devicePage != nullptr ? m_devicePage->ForceMapJson()
                                                       : QJsonObject();
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        auto* nameIt = m_dbgVars->item(i, 0);
        auto* valIt = m_dbgVars->item(i, 1);
        auto* markIt = m_dbgVars->item(i, 2);
        if (nameIt == nullptr) {
            nameIt = new QTableWidgetItem;
            m_dbgVars->setItem(i, 0, nameIt);
            valIt = new QTableWidgetItem;
            m_dbgVars->setItem(i, 1, valIt);
            markIt = new QTableWidgetItem;
            m_dbgVars->setItem(i, 2, markIt);
        }
        nameIt->setText(QString::fromStdString(rows[i].first));
        nameIt->setFlags(nameIt->flags() & ~Qt::ItemIsEditable);
        if (i < exprCount) {
            valIt->setText(QString::fromStdString(rows[i].second));
            valIt->setFlags(valIt->flags() & ~Qt::ItemIsEditable);
            nameIt->setToolTip(tr("监视表达式（右键可删除）"));
            valIt->setToolTip(tips[i].empty() ? tr("监视表达式的求值结果")
                                              : QString::fromStdString(tips[i]));
            markIt->setText(QStringLiteral("="));
            markIt->setToolTip(tr("监视表达式"));
            markIt->setFlags(markIt->flags() & ~Qt::ItemIsEditable);
            continue;
        }
        // 文本视图优先，缺了才回落整数视图（两者在同一帧里由同一处格式化产出）
        auto vIt = text.find(rows[i].first);
        const long long num = numeric.count(rows[i].first) ? numeric.at(rows[i].first) : 0;
        valIt->setText(vIt != text.end() ? QString::fromStdString(vIt->second)
                                         : QString::number(num));
        valIt->setFlags(valIt->flags() & ~Qt::ItemIsEditable);
        // 强制标记：被强制的槽会吞掉程序的后续写入，只显示值不显示标记会让人以为
        // "程序算错了"，其实值是被冻住的（与本机会话那张表同一个记号）。
        // 强制的"写"入口在声明表「值」列（onDeclForce）与强制页，这张表保持只读。
        const QString forcedText =
            forces.value(QString::fromStdString(rows[i].first)).toString();
        const bool forced = !forcedText.isEmpty();
        markIt->setText(forced ? QStringLiteral("●") : QString());
        markIt->setToolTip(forced ? tr("已强制为 %1：程序写入被吞掉（右键可撤除）")
                                        .arg(forcedText)
                                  : QString());
        markIt->setFlags(markIt->flags() & ~Qt::ItemIsEditable);
    }
    m_dbgVarUpdating = false;
}

void EditorWindow::updateDebugUi()
{
    const bool sim = m_dbgMode == DbgMode::Sim && m_dbg && m_dbg->Active();
    const bool remote = m_dbgMode == DbgMode::Remote;
    const bool active = sim || remote;
    // 设备侧只有"跑到下一个断点或本周期末"这一种单步（源码行号不进设备）：远程态
    // 下按钮文案跟着变 —— 还叫"单行"会让人以为设备按源码行走。
    if (m_btnStepLine != nullptr) m_btnStepLine->setText(remote ? tr("单步") : tr("单行"));
    if (m_actStepLine != nullptr) {
        m_actStepLine->setText(remote ? tr("单步（下一断点）") : tr("单行步进"));
        m_actStepLine->setStatusTip(remote ? tr("设备侧单步：跑到下一个断点或本周期末")
                                           : QString());
    }
    // 原生代码后端不过解释器：断点/单步无处可挂，协议要求上位机据此禁用调试 UI
    const bool blocked = remote && m_devDbgNative;
    const bool ctl = active && !blocked;
    const auto enable = [](const QPointer<QAction>& a, bool on) {
        if (a != nullptr) a->setEnabled(on);
    };
    enable(m_actStart, !active);
    // 菜单项写明当前目标是哪一个：调试面板可能没露出来（停靠页被关掉/被消息面板
    // 压着），只写"启动调试"会让人不知道自己会启动到哪儿去
    if (m_actStart != nullptr) {
        const bool devTarget = m_dbgTarget != nullptr && m_dbgTarget->currentIndex() > 0;
        m_actStart->setText(devTarget ? tr("启动调试（设备）") : tr("启动调试（本机仿真）"));
    }
    enable(m_actContinue, ctl);
    enable(m_actStep, ctl);
    enable(m_actStepLine, ctl);
    // 运行到光标只在调试会话里可用（一次性断点要挂在会话的断点表上）；原生后端
    // 与单步同判据 —— 断点无处可挂时"跑到某行"同样无从谈起。
    enable(m_actRunToCursor, ctl);
    enable(m_actStop, active);
    // 断点：编辑态可打/可禁，运行态交给画布 F9/右键（那里同样拒绝运行态改点）
    enable(m_actBpToggle, !active);
    enable(m_actBpDisable, !active);
    // 底部面板按钮同步置灰（原实现只管菜单 action，面板按钮点了没反应）
    if (m_btnStart != nullptr) {
        m_btnStart->setEnabled(!active);
        m_btnContinue->setEnabled(ctl);
        m_btnStep->setEnabled(ctl);
        m_btnStepLine->setEnabled(ctl);
        m_btnStop->setEnabled(active);
    }
    if (m_dbgTarget != nullptr) m_dbgTarget->setEnabled(!active);
    // 调试会话也是一种运行态：声明区要跟着在声明态/监控态之间切（见 runtimeActive）
    if (m_flowPanel != nullptr) {
        DebugFlowState fs;
        fs.active = active;
        fs.remote = remote;
        fs.nativeBlocked = blocked;
        fs.paused = active && !m_dbgRunTimer.isActive();
        fs.cycle = m_dbgCycle;
        fs.location = m_dbgState != nullptr ? m_dbgState->text() : QString();
        fs.bpCount = m_dbgBpTable != nullptr ? m_dbgBpTable->rowCount() : 0;
        m_flowPanel->UpdateState(fs);
    }
    updateMonitorState();
}

//-----------------------------------------------------------------------------
// 编辑菜单（作用对象：当前页签编辑器）
//-----------------------------------------------------------------------------
QWidget* EditorWindow::activePageEditor() const
{
    QWidget* cur = m_tabs != nullptr ? m_tabs->currentWidget() : nullptr;
    if (cur == nullptr)
        return nullptr;
    if (cur == m_typesPage)
        return m_typesEditor;
    if (cur == m_configPage)
        return m_configEditor;
    for (const auto& [name, tab] : m_pouTabs) {
        if (tab.page == cur)
            return tab.editor;
    }
    return nullptr;
}

MainControl* EditorWindow::activeLdControl() const
{
    return qobject_cast<MainControl*>(activePageEditor());
}

// FBD 画布：剪切/复制/粘贴的转发目标。与 activeLdControl 同口径（按当前页签
// 的编辑器类型判，不看焦点）——画布获得焦点时 editTextTarget 必然为空，
// 焦点无关才正确。
FbdEditor* EditorWindow::activeFbdEditor() const
{
    return qobject_cast<FbdEditor*>(activePageEditor());
}

// SFC canvas: same shape as activeFbdEditor (the clipboard commands route here)
SfcEditor* EditorWindow::activeSfcEditor() const
{
    return qobject_cast<SfcEditor*>(activePageEditor());
}

// CFC canvas: same shape as activeFbdEditor / activeSfcEditor. Also the render
// source for print/PDF (currentGraphPixmap) and the toolbox insert target.
CfcEditor* EditorWindow::activeCfcEditor() const
{
    return qobject_cast<CfcEditor*>(activePageEditor());
}

QWidget* EditorWindow::editTextTarget() const
{
    // 最近聚焦的文本控件优先（菜单弹出后焦点已离开编辑器），
    // 其次退到当前页签主编辑器（ST 分栏无焦点时作用于实现区）
    if (m_lastTextTarget != nullptr && m_lastTextTarget->isVisible())
        return m_lastTextTarget;
    QWidget* ed = activePageEditor();
    if (qobject_cast<QPlainTextEdit*>(ed) != nullptr)
        return ed;
    if (auto* sp = qobject_cast<StPouEditor*>(ed))
        return sp->Body();
    return nullptr;
}

void EditorWindow::updateEditMenuState()
{
    const bool hasText = editTextTarget() != nullptr;
    const bool ld = activeLdControl() != nullptr;
    QWidget* ed = activePageEditor();
    FbdEditor* fbd = qobject_cast<FbdEditor*>(ed);
    SfcEditor* sfc = qobject_cast<SfcEditor*>(ed);
    CfcEditor* cfc = qobject_cast<CfcEditor*>(ed);
    const bool graph = fbd != nullptr || sfc != nullptr || cfc != nullptr;
    // FBD/SFC/CFC 画布都接剪切/复制/粘贴了（见 editCut/editCopy/editPaste）：
    // "粘贴"还要看剪贴板有没有内容，没内容时置灰比点了没反应好。
    const bool fbdClip = fbd != nullptr && fbd->HasClipboard();
    const bool sfcClip = sfc != nullptr && sfc->HasClipboard();
    const bool cfcClip = cfc != nullptr && cfc->HasClipboard();
    // 运行态（在线/仿真/调试）：改图动作一律置灰，别让人点了没反应去猜。
    // "复制"留着 —— 它不改图，CODESYS 在线态也照样能复制走内容。
    const bool editable = !m_monitorState;
    // QPointer：action 可能已随工具条/菜单栏重建而析构（切页签的信号就来在这时候）
    const auto enable = [](const QPointer<QAction>& a, bool on) {
        if (a != nullptr) a->setEnabled(on);
    };
    enable(m_actUndo, editable && (hasText || ld || graph));
    enable(m_actRedo, editable && (hasText || ld || graph));
    // LD 的"粘贴"同样要看有没有东西可粘：库内缓冲（同实例内复制过的）或系统
    // 剪贴板上的 LD 载荷（另一个实例/工程复制来的）任一有，才置亮
    const bool ldClip =
        ld && activeLdControl() != nullptr &&
        (ldClipboardAvailable() || activeLdControl()->GetCircuit()->HasClipboard());
    enable(m_actCut, editable && (hasText || ld || fbd != nullptr || sfc != nullptr || cfc != nullptr));
    enable(m_actCopy, hasText || ld || fbd != nullptr || sfc != nullptr || cfc != nullptr);
    enable(m_actPaste, editable && (hasText || ldClip || fbdClip || sfcClip || cfcClip));
    enable(m_actDelete, editable && (ld || graph));   // 文本删除沿用键盘 Delete
    // 查找/替换：文本页走字符缓冲；LD 图形页走 MainControl 的实参表遍历
    //（CODESYS IEditorBasedFindReplace 口径）。FBD/SFC 仍置灰 —— 没有文本
    // 缓冲也没有实参表。置灰时把原因写进 tooltip —— 否则用户以为"坏了"。
    const bool ldFind = ld;
    const QString graphTip =
        tr("当前页是图形画布，没有可查找的文本；切到 ST/IL 页签或声明区的源码视图再试");
    for (const QPointer<QAction>& a : { m_actFind, m_actReplace }) {
        if (a == nullptr) continue;
        const bool isRepl = (a == m_actReplace);
        const bool ok = (hasText || ldFind) && (!isRepl || editable);
        a->setEnabled(ok);
        const QString tip =
            !(hasText || ldFind)
                ? graphTip
                : (isRepl && !editable ? tr("运行/监视态下不可替换") : QString());
        a->setToolTip(tip);
        a->setStatusTip(tip.isEmpty() ? tr("在当前页的文本里查找/替换") : tip);
    }
}

void EditorWindow::editUndo()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { if (!p->isReadOnly()) p->undo(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { if (!l->isReadOnly()) l->undo(); return; }
    if (runtimeActive()) return;
    if (auto* mc = activeLdControl()) { mc->Undo(); return; }
    QWidget* ed = activePageEditor();
    if (auto* f = qobject_cast<FbdEditor*>(ed)) { f->Undo(); return; }
    if (auto* s = qobject_cast<SfcEditor*>(ed)) { s->Undo(); return; }
    if (auto* c = qobject_cast<CfcEditor*>(ed)) { c->Undo(); return; }
}

void EditorWindow::editRedo()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { if (!p->isReadOnly()) p->redo(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { if (!l->isReadOnly()) l->redo(); return; }
    if (runtimeActive()) return;
    if (auto* mc = activeLdControl()) { mc->Redo(); return; }
    QWidget* ed = activePageEditor();
    if (auto* f = qobject_cast<FbdEditor*>(ed)) { f->Redo(); return; }
    if (auto* s = qobject_cast<SfcEditor*>(ed)) { s->Redo(); return; }
    if (auto* c = qobject_cast<CfcEditor*>(ed)) { c->Redo(); return; }
}

// ---- LD 的系统剪贴板（跨工程/跨实例粘贴）----
// 载荷就是库侧那两个 JSON 缓冲的文本打包（Circuit::ClipboardPayload）。库内部
// 那份进程内缓冲仍然管用（同实例内粘贴不必过剪贴板），这里只是把它**也**放到
// 系统剪贴板上，让"从 A 工程复制、到 B 工程粘贴"成为可能。
// MIME 用私有类型 + 纯文本兜底：粘到别处（记事本/别的软件）看到的是 JSON 文本，
// 不会变成一坨乱码，也方便出问题时人眼看内容。
static const char* kLdClipMime = "application/x-ladderapp-ld";

void EditorWindow::pushLdClipboard(MainControl* mc)
{
    if (mc == nullptr) return;
    const std::string payload = mc->GetCircuit()->ClipboardPayload();
    if (payload.empty()) return;   // 没有可搬的东西：不要清掉用户原有的剪贴板
    QMimeData* md = new QMimeData;
    const QByteArray bytes(payload.c_str(), static_cast<int>(payload.size()));
    md->setData(QString::fromLatin1(kLdClipMime), bytes);
    md->setText(QString::fromUtf8(bytes));
    QApplication::clipboard()->setMimeData(md);
}

// 粘贴前把系统剪贴板的载荷灌回库缓冲：**只在剪贴板确实是我们的载荷时**才灌
//（否则会拿一段随便复制来的文字顶掉库里的缓冲）。返回是否灌进去了。
bool EditorWindow::pullLdClipboard(MainControl* mc)
{
    if (mc == nullptr) return false;
    const QMimeData* md = QApplication::clipboard()->mimeData();
    if (md == nullptr || !md->hasFormat(QString::fromLatin1(kLdClipMime))) return false;
    const QByteArray bytes = md->data(QString::fromLatin1(kLdClipMime));
    return mc->GetCircuit()->SetClipboardPayload(bytes.toStdString()) != 0;
}

bool EditorWindow::ldClipboardAvailable() const
{
    const QMimeData* md = QApplication::clipboard()->mimeData();
    return md != nullptr && md->hasFormat(QString::fromLatin1(kLdClipMime));
}

void EditorWindow::editCut()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { if (!p->isReadOnly()) p->cut(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { if (!l->isReadOnly()) l->cut(); return; }
    if (runtimeActive()) return;
    if (auto* mc = activeLdControl()) {
        mc->CutSelected();
        pushLdClipboard(mc);
        return;
    }
    // 画布不是文本控件，编辑器的内建 Ctrl+X 到不了这里 —— 必须显式转发，
    // 否则 FBD 页的"剪切"是空操作（与"删掉选中"只差一个粘贴）。
    if (auto* f = activeFbdEditor()) { f->CutSelection(); return; }
    if (auto* s = activeSfcEditor()) { s->CutSelection(); return; }
    if (auto* c = activeCfcEditor()) { c->CutSelection(); return; }
}

void EditorWindow::editCopy()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { p->copy(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { l->copy(); return; }
    if (auto* mc = activeLdControl()) {
        mc->CopySelected();
        pushLdClipboard(mc);
        return;
    }
    if (auto* f = activeFbdEditor()) { f->CopySelection(); return; }
    if (auto* s = activeSfcEditor()) { s->CopySelection(); return; }
    if (auto* c = activeCfcEditor()) { c->CopySelection(); return; }
}

void EditorWindow::editPaste()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { if (!p->isReadOnly()) p->paste(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { if (!l->isReadOnly()) l->paste(); return; }
    if (runtimeActive()) return;
    if (auto* mc = activeLdControl()) {
        // 外部载荷（另一个实例/另一个工程复制的）先灌回库缓冲，再走原粘贴路径；
        // 灌不进去（剪贴板不是我们的东西）就沿用库内那份，语义与从前一致。
        // 落地仍然是 Circuit::PasteElement/PasteRung，所以重名避让、注释护栏
        // 这些既有语义一条不落 —— 跨工程粘贴不会因为"名字来自别的工程"而失控。
        if (pullLdClipboard(mc)) {
            mc->PasteSelected();
            setDirty(true);
            return;
        }
        mc->PasteSelected();
        return;
    }
    if (auto* f = activeFbdEditor()) { f->PasteSelection(); return; }
    if (auto* s = activeSfcEditor()) { s->PasteSelection(); return; }
    if (auto* c = activeCfcEditor()) { c->PasteSelection(); return; }
}

void EditorWindow::editDelete()
{
    // 与 copy/cut/paste 同口径先问文本目标：原来这里直接落到画布，双击表头给
    // 网络改名（焦点在 QLineEdit 里）时按 Del 删掉的是图元而不是字符。
    // 焦点在文本控件里时 Del 归该控件自己处理（删字符/清选区），不往画布转发。
    QWidget* t = editTextTarget();
    if (qobject_cast<QLineEdit*>(t) != nullptr ||
        qobject_cast<QPlainTextEdit*>(t) != nullptr)
        return;
    if (runtimeActive()) return;
    if (auto* mc = activeLdControl()) {
        mc->DeleteSelected();
        return;
    }
    QWidget* ed = activePageEditor();
    if (auto* f = qobject_cast<FbdEditor*>(ed)) { f->DeleteSelected(); return; }
    if (auto* s = qobject_cast<SfcEditor*>(ed)) { s->DeleteSelected(); return; }
    if (auto* c = qobject_cast<CfcEditor*>(ed)) { c->DeleteSelected(); return; }
}

//-----------------------------------------------------------------------------
// 帮助
//-----------------------------------------------------------------------------
void EditorWindow::showAbout()
{
    QMessageBox box(this);
    box.setWindowTitle(tr("关于 LadderApp"));
    if (!windowIcon().isNull())
        box.setIconPixmap(windowIcon().pixmap(48, 48));
    box.setTextFormat(Qt::RichText);
    box.setText(tr("<b>LadderApp</b> — IEC 61131-3 多语言 PLC 编程环境<br/>"
                   "梯形图 LD · 结构化文本 ST · 指令表 IL · 功能块图 FBD · "
                   "顺序功能图 SFC"));
    box.setInformativeText(
        tr("工程文件：*.ldproj<br/>版本 0.1.0"));
    box.setStandardButtons(QMessageBox::Ok);
    box.setDefaultButton(QMessageBox::Ok);
    MDialog::ApplyChrome(&box);
    box.exec();
}

//-----------------------------------------------------------------------------
// AI 助手嵌入式停靠面板（MVAIChat 进程内深度集成）
//-----------------------------------------------------------------------------
void EditorWindow::ensureAiAssistantInitialized()
{
#ifdef LADDER_ENABLE_AI
    if (m_aiHost != nullptr || m_aiDock == nullptr) return;

    ladderapp::plctools::PlcHostCallbacks cb;
    cb.getLiveDoc = [this]() -> ladderapp::ProjectDoc* {
        syncEditorsToDoc();
        return &m_doc;
    };
    cb.getProjectPath = [this]() -> std::string {
        return m_filePath.toUtf8().toStdString();
    };
    cb.getActivePou = [this]() -> std::string {
        return currentPouName().toUtf8().toStdString();
    };
    cb.onDocMutated = [this](const std::string& pouName, const std::string& /*action*/) {
        refreshPouFromDoc(QString::fromUtf8(pouName.c_str()));
    };
    cb.onRenameVar = [this](const std::string& from, const std::string& to,
                            const std::string& scopePou, std::string& why) -> bool {
        QString qWhy;
        const bool ok = renameVariable(
            QString::fromUtf8(from.c_str()),
            QString::fromUtf8(to.c_str()),
            QString::fromUtf8(scopePou.c_str()),
            &qWhy);
        if (!ok) why = qWhy.toUtf8().toStdString();
        return ok;
    };
    cb.onGetHostDiagnostics = [this]() -> nlohmann::json {
        if (m_dirty || m_msgs == nullptr || m_msgs->MessageCount() == 0) {
            return nullptr;  // 文档有未编译改动或面板为空，回退到实时编译检查
        }
        nlohmann::json diags = nlohmann::json::array();
        const int n = m_msgs->MessageCount();
        for (int i = 0; i < n; ++i) {
            diags.push_back(m_msgs->MessageTextAt(i).toUtf8().toStdString());
        }
        const int errCount = m_msgs->CountBySeverity(MessagePanel::Error)
                           + m_msgs->CountBySeverity(MessagePanel::CriticalError);
        return {
            {"ok", errCount == 0},
            {"source", "editor_message_panel"},
            {"error_count", errCount},
            {"warning_count", m_msgs->CountBySeverity(MessagePanel::Warning)},
            {"summary", m_msgs->SummaryText().toUtf8().toStdString()},
            {"diagnostics", diags}
        };
    };

    m_aiPlcEngine = std::make_unique<EditorPlcToolEngine>(std::move(cb));
    m_aiHost = new MVAIChatPanelHost(this);
    m_aiHost->setHostToolEngine(m_aiPlcEngine.get());

    QWidget* panel = m_aiHost->createEmbeddedWidget(m_aiDock, QStringLiteral("IEC 61131-3 ST"));
    if (panel != nullptr) {
        m_aiDock->setWidget(panel);
    }

    if (!m_filePath.isEmpty()) {
        m_aiHost->setProjectDir(QFileInfo(m_filePath).absolutePath());
    }
    m_aiHost->setDarkTheme(palette().color(QPalette::Window).lightness() < 128);

    connect(m_aiHost, &MVAIChatPanelHost::insertCodeRequested, this, [this](const QString& code) {
        if (code.isEmpty() || m_tabs == nullptr) return;
        QWidget* cur = m_tabs->currentWidget();
        if (cur == nullptr) return;
        QPlainTextEdit* te = cur->findChild<StEditor*>();
        if (te == nullptr) te = cur->findChild<IlEditor*>();
        if (te != nullptr && !te->isReadOnly()) {
            te->insertPlainText(code);
            setDirty(true);
        }
    });
#endif
}

void EditorWindow::refreshPouFromDoc(const QString& pouName)
{
    setDirty(true);
    if (m_explorer != nullptr) m_explorer->Rebuild(m_doc);

    if (pouName == QStringLiteral("__types__")) {
        if (m_typesEditor != nullptr) {
            m_typesEditor->setPlainText(QString::fromStdString(m_doc.stTypes));
        }
        return;
    }
    if (pouName == QStringLiteral("__config__")) {
        if (m_configEditor != nullptr) {
            m_configEditor->setPlainText(QString::fromStdString(m_doc.configText));
        }
        return;
    }

    if (pouName.isEmpty() || pouName == QStringLiteral("__globals__")) {
        // 全工程级变更（如 PLCopen 导入 / 全局变量改动）：同步所有已开页签
        if (m_typesEditor != nullptr) {
            m_typesEditor->setPlainText(QString::fromStdString(m_doc.stTypes));
        }
        if (m_configEditor != nullptr) {
            m_configEditor->setPlainText(QString::fromStdString(m_doc.configText));
        }
        for (const auto& kv : m_pouTabs) {
            const ladderapp::PouDoc* p = m_doc.FindPou(kv.first.toStdString());
            if (p == nullptr) continue;
            if (kv.second.lang == ladderapp::PouLanguage::St) {
                if (auto* sp = qobject_cast<StPouEditor*>(kv.second.editor)) sp->Load(*p);
            } else if (kv.second.lang == ladderapp::PouLanguage::Il) {
                if (auto* ie = qobject_cast<IlEditor*>(kv.second.editor))
                    ie->setPlainText(QString::fromStdString(p->text));
                if (kv.second.decl != nullptr)
                    kv.second.decl->LoadDecl(QString::fromStdString(ladderapp::GenerateStDeclText(p->vars)));
            } else {
                reloadPouPage(kv.first);
                if (kv.second.decl != nullptr)
                    kv.second.decl->LoadDecl(QString::fromStdString(ladderapp::GenerateStDeclText(p->vars)));
            }
        }
        return;
    }

    const ladderapp::PouDoc* pou = m_doc.FindPou(pouName.toStdString());
    if (pou == nullptr) return;

    auto it = m_pouTabs.find(pouName);
    if (it == m_pouTabs.end()) {
        openPouTab(pouName);
        return;
    }

    if (it->second.lang == ladderapp::PouLanguage::St) {
        if (auto* sp = qobject_cast<StPouEditor*>(it->second.editor)) sp->Load(*pou);
    } else if (it->second.lang == ladderapp::PouLanguage::Il) {
        if (auto* ie = qobject_cast<IlEditor*>(it->second.editor))
            ie->setPlainText(QString::fromStdString(pou->text));
        if (it->second.decl != nullptr)
            it->second.decl->LoadDecl(QString::fromStdString(ladderapp::GenerateStDeclText(pou->vars)));
    } else {
        reloadPouPage(pouName);
        if (it->second.decl != nullptr)
            it->second.decl->LoadDecl(QString::fromStdString(ladderapp::GenerateStDeclText(pou->vars)));
    }
}

void EditorWindow::setHostViewMode(ladderapp::EditorViewMode mode, const QString& targetPou)
{
    m_hostOpts.viewMode = mode;
    if (!targetPou.isEmpty()) m_hostOpts.targetPou = targetPou;
    applyHostViewConfig();
}

void EditorWindow::setHostUiFlags(unsigned flags)
{
    m_hostOpts.uiFlags = flags;
    applyHostViewConfig();
}

void EditorWindow::applyHostTheme(ladderapp::Theme t)
{
    applyTheme(t);
}

void EditorWindow::applyHostViewConfig()
{
    const auto mode = m_hostOpts.viewMode;
    const unsigned flags = m_hostOpts.uiFlags;
    const bool isFull = (mode == ladderapp::EditorViewMode::FullIde);

    auto setDockVis = [](QDockWidget* d, bool vis) {
        if (d != nullptr) d->setVisible(vis);
    };

    if (!isFull) {
        if (m_menuBar != nullptr) m_menuBar->setVisible(false);
        if (m_tbMain != nullptr) m_tbMain->setVisible(false);
        if (m_runToolBar != nullptr) m_runToolBar->setVisible(false);
        if (statusBar() != nullptr) statusBar()->setVisible(false);
        setDockVis(m_explorerDock, false);
        setDockVis(m_toolDock, false);
        setDockVis(m_msgDock, false);
        setDockVis(m_dbgDock, false);
        setDockVis(m_edgeDock, false);
        setDockVis(m_sfcFlagDock, false);
        setDockVis(m_flowDock, false);
        setDockVis(m_aiDock, false);
    } else {
        // FullIde 模式下仅按显式 uiFlags 隐藏指定部件，不强行打开用户已关闭/restoreState 恢复的停靠窗
        if (m_menuBar != nullptr && (flags & ladderapp::UiFlagHideMenuBar))
            m_menuBar->setVisible(false);
        if (m_tbMain != nullptr && (flags & ladderapp::UiFlagHideToolBars))
            m_tbMain->setVisible(false);
        if (m_runToolBar != nullptr && (flags & ladderapp::UiFlagHideRunControl))
            m_runToolBar->setVisible(false);
        if (statusBar() != nullptr && (flags & ladderapp::UiFlagHideStatusBar))
            statusBar()->setVisible(false);
        if (flags & ladderapp::UiFlagHideExplorer) setDockVis(m_explorerDock, false);
        if (flags & ladderapp::UiFlagHideToolbox) setDockVis(m_toolDock, false);
        if (flags & ladderapp::UiFlagHideBottomDocks) {
            setDockVis(m_msgDock, false);
            setDockVis(m_dbgDock, false);
            setDockVis(m_edgeDock, false);
            setDockVis(m_sfcFlagDock, false);
            setDockVis(m_flowDock, false);
        }
        if (flags & ladderapp::UiFlagHideAiDock) {
            setDockVis(m_aiDock, false);
        }
    }

    if (m_tabs != nullptr) {
        m_tabs->tabBar()->setVisible(isFull);
    }

    if (mode == ladderapp::EditorViewMode::DeviceManager ||
        mode == ladderapp::EditorViewMode::TraceView) {
        if (m_tbEdit != nullptr) m_tbEdit->setVisible(false);
        openDeviceManager();
        if (mode == ladderapp::EditorViewMode::TraceView && m_devicePage != nullptr) {
            m_devicePage->ShowTrace();
        }
        return;
    }

    if (mode == ladderapp::EditorViewMode::PouEditor ||
        mode == ladderapp::EditorViewMode::VarMonitor ||
        mode == ladderapp::EditorViewMode::LadderCanvas) {
        QString target = m_hostOpts.targetPou;
        if (target.isEmpty() && !m_doc.pous.empty()) {
            if (mode == ladderapp::EditorViewMode::LadderCanvas) {
                for (const auto& p : m_doc.pous) {
                    if (p.language == ladderapp::PouLanguage::Ld) {
                        target = QString::fromStdString(p.name);
                        break;
                    }
                }
            }
            if (target.isEmpty()) target = QString::fromStdString(m_doc.pous.front().name);
        }
        if (!target.isEmpty() && m_pouTabs.find(target) == m_pouTabs.end()) {
            openPouTab(target);
        } else if (!target.isEmpty()) {
            m_tabs->setCurrentWidget(m_pouTabs[target].page);
        }
        if (m_tbEdit != nullptr) {
            const bool showEditTb = (mode == ladderapp::EditorViewMode::PouEditor ||
                                     mode == ladderapp::EditorViewMode::LadderCanvas) &&
                                    !(flags & ladderapp::UiFlagHideToolBars);
            if (!showEditTb) m_tbEdit->setVisible(false);
            else rebuildEditorToolBar();
        }
        for (const auto& [name, tab] : m_pouTabs) {
            (void)name;
            if (mode == ladderapp::EditorViewMode::LadderCanvas) {
                if (tab.decl != nullptr) tab.decl->hide();
                if (tab.editor != nullptr) tab.editor->show();
            } else if (mode == ladderapp::EditorViewMode::VarMonitor) {
                if (tab.lang == ladderapp::PouLanguage::St) {
                    if (auto* sp = qobject_cast<StPouEditor*>(tab.editor)) {
                        if (sp->Decl() != nullptr) {
                            sp->Decl()->show();
                            sp->Decl()->setMaximumHeight(QWIDGETSIZE_MAX);
                        }
                        if (sp->Body() != nullptr) sp->Body()->hide();
                    }
                } else {
                    if (tab.editor != nullptr) tab.editor->hide();
                    if (tab.decl != nullptr) {
                        tab.decl->show();
                        tab.decl->setMaximumHeight(QWIDGETSIZE_MAX);
                    }
                }
            } else {
                if (tab.lang == ladderapp::PouLanguage::St) {
                    if (auto* sp = qobject_cast<StPouEditor*>(tab.editor)) {
                        if (sp->Decl() != nullptr) sp->Decl()->show();
                        if (sp->Body() != nullptr) sp->Body()->show();
                    }
                } else {
                    if (tab.editor != nullptr) tab.editor->show();
                    if (tab.decl != nullptr) {
                        tab.decl->show();
                        if (tab.lang != ladderapp::PouLanguage::Ld)
                            tab.decl->setMaximumHeight(190);
                    }
                }
            }
        }
        return;
    }

    // FullIde: restore default visibility of PouTab components
    for (const auto& [name, tab] : m_pouTabs) {
        (void)name;
        if (tab.lang == ladderapp::PouLanguage::St) {
            if (auto* sp = qobject_cast<StPouEditor*>(tab.editor)) {
                if (sp->Decl() != nullptr) sp->Decl()->show();
                if (sp->Body() != nullptr) sp->Body()->show();
            }
        } else {
            if (tab.editor != nullptr) tab.editor->show();
            if (tab.decl != nullptr) {
                tab.decl->show();
                if (tab.lang != ladderapp::PouLanguage::Ld)
                    tab.decl->setMaximumHeight(190);
            }
        }
    }
    rebuildEditorToolBar();
}

bool EditorWindow::loadProjectFromString(const QString& text, QString* why)
{
    ladderapp::ProjectDoc doc;
    std::string err;
    if (!ladderapp::ProjectDoc::LoadFromString(text.toStdString(), doc, err)) {
        if (why != nullptr) *why = QString::fromStdString(err);
        return false;
    }
    m_projectPassword.clear();
    std::vector<std::string> loadWarnings = doc.loadWarnings;
    m_doc = std::move(doc);
    m_filePath.clear();
    loadFromDoc();
    if (m_msgs != nullptr) {
        for (const auto& w : loadWarnings)
            m_msgs->AddMessage(MessagePanel::Warning,
                               tr("工程装载降级：%1").arg(QString::fromStdString(w)));
    }
    return true;
}

QString EditorWindow::saveProjectToString(QString* why)
{
    syncConfigTabs();
    syncEditorsToDoc();
    (void)recompileLdIr(false);
    std::string err;
    std::string out = m_doc.SaveToString(&err);
    if (out.empty() && !err.empty()) {
        if (why != nullptr) *why = QString::fromStdString(err);
        return QString();
    }
    return QString::fromStdString(out);
}

bool EditorWindow::connectDeviceHost(const QString& host, quint16 port)
{
    if (host.trimmed().isEmpty() || port == 0) return false;
    DeviceManager* dm = ensureDeviceManager();
    if (dm == nullptr) return false;
    dm->ConnectTo(host.trimmed(), port);
    return true;
}

void EditorWindow::disconnectDeviceHost()
{
    if (m_devicePage != nullptr) m_devicePage->Disconnect();
}

bool EditorWindow::downloadToDeviceHost(bool onlineChange, QString* why)
{
    if (m_devicePage == nullptr || !m_devicePage->IsConnected()) {
        if (why != nullptr) *why = tr("未连接到设备");
        return false;
    }
    QString serErr;
    const QString text = saveProjectToString(&serErr);
    if (text.isEmpty()) {
        if (why != nullptr) *why = serErr.isEmpty() ? tr("工程序列化失败") : serErr;
        return false;
    }
    return m_devicePage->DownloadProjectText(text, onlineChange, why);
}

QJsonObject EditorWindow::compileCheckCurrent()
{
    checkSyntax();
    QJsonArray diags;
    int errCount = 0;
    int warnCount = 0;
    QString summary;
    if (m_msgs != nullptr) {
        const int n = m_msgs->MessageCount();
        for (int i = 0; i < n; ++i) {
            diags.append(m_msgs->MessageTextAt(i));
        }
        errCount = m_msgs->CountBySeverity(MessagePanel::Error) +
                   m_msgs->CountBySeverity(MessagePanel::CriticalError);
        warnCount = m_msgs->CountBySeverity(MessagePanel::Warning);
        summary = m_msgs->SummaryText();
    }
    QJsonObject res;
    res.insert(QStringLiteral("ok"), errCount == 0);
    res.insert(QStringLiteral("errorCount"), errCount);
    res.insert(QStringLiteral("warningCount"), warnCount);
    res.insert(QStringLiteral("summary"), summary);
    res.insert(QStringLiteral("diagnostics"), diags);
    return res;
}
