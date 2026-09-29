// EditorWindow 实现：POU 多页签主窗口（v3 多语言工程）。
// 约定：保存/检查/调试前先 syncEditorsToDoc() 把各页签编辑器内容拉回 m_doc，
// 之后全部走文档模型（与运行时 LoadAndCompile 同构），UI 不直接参与编译。
#include "EditorWindow.h"

#include <QApplication>
#include <QCloseEvent>
#include <QDockWidget>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableWidget>
#include <QTextBlock>
#include <QTextCursor>
#include <QToolBar>
#include <QVBoxLayout>
#include <functional>
#include <QHBoxLayout>
#include <QActionGroup>
#include <algorithm>
#include <cstdio>
#include <set>

#include <nlohmann/json.hpp>

#include "AppIcons.h"
#include "AddVarDialog.h"
#include "DeviceManager.h"
#include "EtherCatConfigDialog.h"
#include "EtherCatMonitor.h"
#include "FramelessShell.h"
#include "MDialog.h"
#include "LibraryManagerDialog.h"
#include "MemoryDialog.h"
#include "MemoryPanel.h"
#include "NetworkConfigDialog.h"
#include "Theme.h"
#include "FbdEditor.h"
#include "IlEditor.h"
#include "IlHighlighter.h"
#include "MessagePanel.h"
#include "PouDialogs.h"
#include "ProjectExplorer.h"
#include "SfcEditor.h"
#include "drawwindow.h"      // DrawWidget（视图缩放）
#include "TasksDialog.h"
#include "StDebugger.h"
#include "StEditor.h"
#include "StHighlighter.h"
#include "StPouEditor.h"
#include "ToolboxWidget.h"
#include "PouDeclPane.h"
#include "StandardLibrary.h"
#include "VarScope.h"
#include "VarScope.h"
#include "AddVarDialog.h"
#include <QSplitter>
#include "ladderapp/common/StDecl.hpp"
#include "circuit.h"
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
#include "ladderapp/iec/SfcCompiler.hpp"
#include "ladderapp/iec/SfcModel.hpp"
#include "ladderapp/st/StEngine.hpp"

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
    ladderapp::StIncludeMap inc(QStringLiteral("类型").toStdString());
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

// 工程文件所在目录：{#include} 的解析基准（未保存的工程没有目录，退回当前工作目录）。
std::string ProjDirOf(const QString& filePath)
{
    if (filePath.isEmpty()) return std::string();
    return QFileInfo(filePath).absolutePath().toStdString();
}

// 数据类型（TYPE）页签名（非标识符，不会与 POU 名冲突）
const QString kTypesTabName = QStringLiteral("数据类型");
// 资源使用表页签名
const QString kResTabName = QStringLiteral("资源使用表");
// 工程配置页签名（非标识符，不会与 POU 名冲突）
const QString kGlobalsTabName = QStringLiteral("全局变量");
const QString kTasksTabName = QStringLiteral("任务配置");
const QString kEtherCatTabName = QStringLiteral("EtherCAT");

// ---- POU 编译（与 runtime::LoadAndCompile 同构，供检查/调试共用） ----
struct PouBuild {
    bool ok = false;
    std::vector<ladderapp::IrOp> ops;
    std::vector<int> opLines;                       // 1 基相对行（-1=无），仅 ST/IL
    std::vector<std::pair<int, QString>> errors;    // (行号 0=无定位, 消息)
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
    // LD：完整编译产物（符号表供外部变量集推导）
    ladderapp::IrProgram ldIr;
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
    return s;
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
    b.ok = true;
    return b;
}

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
};

// 批量编译可调用 POU（FUNCTION_BLOCK / FUNCTION）：{#include} 先展开，再按依赖顺序
// 编译（前向引用 —— 源码里被调方写在后面对编译器不再是错误）。标准库与前缀同
// runtime::LoadAndCompile：工程同名定义覆盖库版本。
FbBatch CompileFbBatch(const std::vector<const ladderapp::PouDoc*>& projectPous,
                       const std::string& projDir, const ladderapp::StTypeTable* types)
{
    FbBatch batch;
    std::vector<const ladderapp::PouDoc*> all;
    for (const auto& libPou : ladderapp::IecStandardLibrary()) all.push_back(&libPou);
    for (const auto& libPou : ladderapp::McMotionLibrary()) all.push_back(&libPou);
    for (const auto& libPou : ladderapp::IecExtensionLibrary()) all.push_back(&libPou);
    for (const auto* p : projectPous) {
        // 与 runtime::LoadAndCompile 同一条约束：非 ST 的 FB/FUNCTION 没有链接路径
        if (p->language != ladderapp::PouLanguage::St) {
            batch.ok = false;
            batch.errors.emplace_back(
                QString::fromStdString(p->name), 0,
                QObject::tr("FUNCTION_BLOCK/FUNCTION 目前仅支持 ST 语言（当前 %1）")
                    .arg(QString::fromLatin1(ladderapp::PouLangName(p->language)).toUpper()));
            continue;
        }
        all.push_back(p);
    }

    std::vector<ladderapp::StPouSource> srcs;
    std::vector<ladderapp::StIncludeMap> incs;  // 与 srcs 平行（同一下标 = 同一个 POU）
    std::vector<const ladderapp::PouDoc*> srcDocs;
    for (const auto* p : all) {
        ladderapp::StIncludeMap inc(p->name);
        if (!inc.Expand(p->text, projDir, projDir)) {
            batch.ok = false;
            for (const auto& d : inc.diags())
                batch.errors.emplace_back(QString::fromStdString(p->name), 0,
                                          QString::fromStdString(d.message));
            continue;
        }
        srcs.push_back(ladderapp::StPouSource{p->name, inc.text(), {}});
        incs.push_back(std::move(inc));
        srcDocs.push_back(p);
    }

    std::vector<ladderapp::StCompileResult> results;
    std::vector<ladderapp::StError> errs;
    if (!ladderapp::StEngine::CompileInDependencyOrder(srcs, types, &results, &batch.catalog,
                                                       &errs))
        batch.ok = false;
    for (size_t i = 0; i < results.size(); ++i) {
        if (!results[i].ok) {
            for (const auto& e : results[i].errors) {
                const auto [line, msg] = StDiagEntry(incs[i], e.line, e.col,
                                                     QString::fromStdString(e.message));
                batch.errors.emplace_back(QString::fromStdString(srcDocs[i]->name), line, msg);
            }
            continue;
        }
        PouBuild b = BuildFromSt(results[i]);
        batch.linked[srcDocs[i]->name] = LinkedOf(b);
        batch.builds[srcDocs[i]->name] = std::move(b);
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
              MessagePanel* panel)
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
                          QString::fromStdString(pouName), 0);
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

PouBuild BuildPou(const ladderapp::PouDoc& pou,
                  const std::vector<std::pair<std::string, std::string>>& extDecls,
                  int cycleUs,
                  const ladderapp::StTypeTable* types = nullptr,
                  const ladderapp::StPouCatalog* catalog = nullptr,
                  const std::string& projDir = std::string(),
                  const std::vector<std::string>* tasks = nullptr)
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
    // 与 runtime::LoadAndCompile 的约束保持一致：FUNCTION_BLOCK/FUNCTION 目前只有
    // ST 有链接路径。缺这条检查时编辑器显示"编译通过"，要到装载阶段才 rc=2 失败。
    if (pou.kind != ladderapp::PouKind::Program &&
        pou.language != ladderapp::PouLanguage::St) {
        return fail(0, QObject::tr("FUNCTION_BLOCK/FUNCTION 目前仅支持 ST 语言（当前 %1）")
                           .arg(QString::fromLatin1(ladderapp::PouLangName(pou.language))
                                    .toUpper()));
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
        ladderapp::FbdCompiler fc(cycleUs);
        // 与 IL/ST 分支同源：变量表 + 外部可见变量。不传就会退化成"名字照写"，
        // 出现"编辑器能过、装载期报错"（或反过来）的那种不一致结论。
        std::vector<std::string> fbdVars;
        for (const auto& v : pou.vars) fbdVars.push_back(v.name);
        for (const auto& [n, t] : extDecls) fbdVars.push_back(n);
        auto r = fc.Compile(pou.name, g, fbdVars);
        if (!r.ok) {
            for (const auto& e : r.errors)
                out.errors.emplace_back(
                    0, QObject::tr("[%1] %2")
                           .arg(QString::fromStdString(e.nodeId),
                                QString::fromStdString(e.message)));
            return out;
        }
        out.ops = std::move(r.ops);
        out.ok = true;
        return out;
    }
    if (pou.language == ladderapp::PouLanguage::Sfc) {
        ladderapp::SfcChart ch;
        std::string jerr;
        if (!ladderapp::SfcFromJson(pou.sfc, ch, jerr))
            return fail(0, QObject::tr("SFC 数据无效：%1").arg(QString::fromStdString(jerr)));
        ladderapp::SfcCompiler sc(cycleUs);
        auto r = sc.Compile(pou.name, ch, externals);
        if (!r.ok) {
            for (const auto& e : r.errors)
                out.errors.emplace_back(
                    0, QObject::tr("%1：%2")
                           .arg(QString::fromStdString(e.context),
                                QString::fromStdString(e.message)));
            return out;
        }
        out.ops = std::move(r.ops);
        out.ok = true;
        return out;
    }
    if (pou.language == ladderapp::PouLanguage::Ld) {
        // LD POU：梯形图源 JSON -> IR（与保存路径一致）
        const QByteArray bytes =
            QJsonDocument(JsonToQJsonObject(pou.ladder)).toJson(QJsonDocument::Compact);
        char* irText = CompileLadderToIR(bytes.constData(), cycleUs);
        if (irText == nullptr)
            return fail(0, QObject::tr("梯形图编译失败（空梯级或未完成元件）"));
        json irJson = json::parse(irText, nullptr, false);
        FreeString(irText);
        ladderapp::IrProgram ir;
        std::string irErr;
        if (irJson.is_discarded() ||
            !ladderapp::IrFromJson(irJson, ir, irErr))
            return fail(0, QObject::tr("IR 解析失败：%1")
                               .arg(QString::fromStdString(irErr)));
        out.ldIr = std::move(ir);
        out.ops = out.ldIr.ops;
        out.ok = true;
        return out;
    }
    return fail(0, QObject::tr("不支持的 POU 语言"));
}

} // namespace

EditorWindow::EditorWindow()
{
    setWindowTitle(tr("LadderApp — IEC 61131-3 控制器"));
    resize(1440, 860);

    m_explorer = new ProjectExplorer(this);
    m_msgs = new MessagePanel(this);
    buildDebugPanel();

    // 中央页签：各 POU 按语言打开（LD POU = 内嵌梯形图控件实例）
    m_tabs = new QTabWidget;
    m_tabs->setDocumentMode(true);
    m_tabs->setMovable(false);
    m_tabs->setTabsClosable(true);
    setCentralWidget(m_tabs);
    // 切页签：刷新编辑菜单/工具栏的启用态，并切换"编辑器工具条"内容
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int) {
        updateEditMenuState();
        rebuildEditorToolBar();
    });
    connect(m_tabs, &QTabWidget::tabCloseRequested, this, [this](int index) {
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
        if (m_resPage != nullptr && m_tabs->widget(index) == m_resPage) {
            closeResourceTab();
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
        for (const auto& [name, tab] : m_pouTabs) {
            if (tab.page == m_tabs->widget(index)) {
                closePouTab(name, false);
                return;
            }
        }
    });

    // ---- 菜单 ----
    m_menuBar = new QMenuBar(this);
    QMenu* fileMenu = m_menuBar->addMenu(tr("文件(&F)"));
    fileMenu->addAction(tr("新建工程"), QKeySequence::New, this, &EditorWindow::newProject);
    fileMenu->addAction(tr("打开工程(.ldproj)…"), QKeySequence::Open, this, &EditorWindow::openProject);
    fileMenu->addAction(tr("保存工程"), QKeySequence::Save, this, &EditorWindow::saveProject);
    fileMenu->addAction(tr("另存为…"), QKeySequence::SaveAs, this, &EditorWindow::saveProjectAs);
    fileMenu->addSeparator();
    fileMenu->addAction(tr("退出"), QKeySequence::Quit, this, &QWidget::close);

    // 编辑：作用于当前页签编辑器（文本控件走内建命令，LD 页转发 MainControl）。
    // 不注册快捷键 —— 编辑器自身的 Ctrl+Z/X/C/V 继续生效，避免 Qt 歧义快捷键。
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
    connect(editMenu, &QMenu::aboutToShow, this, &EditorWindow::updateEditMenuState);

    QMenu* pouMenu = m_menuBar->addMenu(tr("工程(&P)"));
    pouMenu->addAction(tr("新建 POU…"), QKeySequence::New, this, &EditorWindow::addPou);
    pouMenu->addAction(tr("全局变量…"), this, &EditorWindow::editGlobals);
    pouMenu->addAction(tr("任务配置…"), this, &EditorWindow::editTasks);
    pouMenu->addAction(tr("EtherCAT 配置…"), this, &EditorWindow::etherCatConfig);
    pouMenu->addAction(tr("库管理器…"), this, &EditorWindow::openLibraryManager);
    pouMenu->addAction(tr("网络组态…"), this, &EditorWindow::openNetworkConfig);
    pouMenu->addAction(tr("记忆区…"), this, &EditorWindow::openMemoryConfig);

    // 设备菜单：设备管理器（LA1 协议连 runtime）
    QMenu* devMenu = m_menuBar->addMenu(tr("设备(&E)"));
    devMenu->addAction(tr("设备管理器"), this, &EditorWindow::openDeviceManager);

    // 视图：各停靠面板开关（buildDocks 里填充，保证关掉的面板有统一恢复入口）
    m_viewMenu = m_menuBar->addMenu(tr("视图(&V)"));
    // 视图缩放：作用于当前页签（梯形图画布 或 SFC 画布），也支持画布上 Ctrl+滚轮
    {
        QAction* zIn = m_viewMenu->addAction(tr("放大(&I)"));
        zIn->setShortcut(QKeySequence::ZoomIn);
        zIn->setStatusTip(tr("放大当前视图（Ctrl+= / 画布上 Ctrl+滚轮）"));
        connect(zIn, &QAction::triggered, this, [this] { ZoomCurrentView(1.25); });
        QAction* zOut = m_viewMenu->addAction(tr("缩小(&O)"));
        zOut->setShortcut(QKeySequence::ZoomOut);
        zOut->setStatusTip(tr("缩小当前视图（Ctrl+- / 画布上 Ctrl+滚轮）"));
        connect(zOut, &QAction::triggered, this, [this] { ZoomCurrentView(1.0 / 1.25); });
        QAction* zRst = m_viewMenu->addAction(tr("实际大小(&R)"));
        zRst->setShortcut(QKeySequence(QStringLiteral("Ctrl+0")));
        zRst->setStatusTip(tr("缩放回到 100%"));
        connect(zRst, &QAction::triggered, this, [this] { ZoomCurrentView(0.0); });
        m_viewMenu->addSeparator();
    }

    QMenu* toolMenu = m_menuBar->addMenu(tr("工具(&T)"));
    m_toolMenu = toolMenu;
    QAction* checkAct = toolMenu->addAction(tr("语法检查（全部 POU）"), this,
                                            &EditorWindow::checkSyntax);
    checkAct->setShortcut(QKeySequence(Qt::Key_F7));

    // 主题切换：SwitchTheme 写 QSettings 并热切换；调色板广播驱动标题栏
    // 图标 / 画布 / 行号栏自适配，语法高亮需手动重调（RetuneAll）
    QMenu* themeMenu = toolMenu->addMenu(tr("主题(&H)"));
    auto* themeGroup = new QActionGroup(themeMenu);
    QAction* darkAct = themeMenu->addAction(tr("深色(&D)"));
    QAction* lightAct = themeMenu->addAction(tr("浅色(&L)"));
    darkAct->setCheckable(true);
    lightAct->setCheckable(true);
    themeGroup->addAction(darkAct);
    themeGroup->addAction(lightAct);
    darkAct->setChecked(ladderapp::CurrentTheme() == ladderapp::Theme::Dark);
    lightAct->setChecked(ladderapp::CurrentTheme() == ladderapp::Theme::Light);
    connect(darkAct, &QAction::triggered, this, [this] {
        ladderapp::SwitchTheme(ladderapp::Theme::Dark);
        StHighlighter::RetuneAll();
        IlHighlighter::RetuneAll();
        AppIcons::RetuneAll();       // 图标墨线色随主题走（浅色底深板岩/深色底亮线）
        refreshToolBarIcons();
    });
    connect(lightAct, &QAction::triggered, this, [this] {
        ladderapp::SwitchTheme(ladderapp::Theme::Light);
        StHighlighter::RetuneAll();
        IlHighlighter::RetuneAll();
        AppIcons::RetuneAll();
        refreshToolBarIcons();
    });

    QMenu* dbgMenu = m_menuBar->addMenu(tr("调试(&D)"));
    m_actStart = dbgMenu->addAction(tr("启动调试"), this, &EditorWindow::startDebug);
    m_actContinue = dbgMenu->addAction(tr("继续"), this, &EditorWindow::debugContinue);
    m_actStep = dbgMenu->addAction(tr("单周期"), this, &EditorWindow::debugStepCycle);
    m_actStepLine = dbgMenu->addAction(tr("单行步进"), this, &EditorWindow::debugStepLine);
    m_actStop = dbgMenu->addAction(tr("停止调试"), this, &EditorWindow::stopDebug);
    m_actContinue->setShortcut(QKeySequence(Qt::Key_F5));
    m_actStep->setShortcut(QKeySequence(Qt::Key_F10));
    m_actStepLine->setShortcut(QKeySequence(Qt::Key_F11));
    m_actStop->setShortcut(QKeySequence("Shift+F5"));

    QMenu* helpMenu = m_menuBar->addMenu(tr("帮助(&H)"));
    helpMenu->addAction(tr("关于 LadderApp…"), this, &EditorWindow::showAbout);

    // ---- 停靠区 ----
    buildDocks();

    // ---- 工具栏（CODESYS 风格：标准 + 编辑器专用）----
    // 放在最后建：编辑/调试命令复用菜单 action，停靠区的在线监控开关也已就位
    buildToolBars();

    // 状态栏
    m_pathLabel = new QLabel(this);
    m_stateLabel = new QLabel(this);
    m_devLabel = new QLabel(this);
    m_devLabel->setObjectName(QStringLiteral("hintLabel"));
    statusBar()->addWidget(m_pathLabel);
    statusBar()->addPermanentWidget(m_devLabel);
    statusBar()->addPermanentWidget(m_stateLabel);
    onDeviceConnectionChanged(false, QString());

    // 工程管理器
    connect(m_explorer, &ProjectExplorer::pouActivated,
            this, &EditorWindow::openPouTab);
    connect(m_explorer, &ProjectExplorer::addPouRequested,
            this, &EditorWindow::addPou);
    connect(m_explorer, &ProjectExplorer::deletePouRequested,
            this, &EditorWindow::deletePou);
    connect(m_explorer, &ProjectExplorer::renamePouRequested,
            this, &EditorWindow::renamePou);
    connect(m_explorer, &ProjectExplorer::globalsRequested,
            this, &EditorWindow::editGlobals);
    connect(m_explorer, &ProjectExplorer::tasksRequested,
            this, &EditorWindow::editTasks);
    connect(m_explorer, &ProjectExplorer::typesRequested,
            this, &EditorWindow::openTypes);
    connect(m_explorer, &ProjectExplorer::libraryRequested,
            this, &EditorWindow::openLibraryManager);
    connect(m_explorer, &ProjectExplorer::networkRequested,
            this, &EditorWindow::openNetworkConfig);
    connect(m_explorer, &ProjectExplorer::ethercatRequested,
            this, &EditorWindow::etherCatConfig);
    connect(m_explorer, &ProjectExplorer::diagnosticsRequested,
            this, &EditorWindow::showDiagnostics);
    connect(m_explorer, &ProjectExplorer::resourceUsageRequested,
            this, &EditorWindow::showResourceUsage);
    connect(m_explorer, &ProjectExplorer::deviceRequested,
            this, &EditorWindow::openDeviceManager);

    // 工具箱：双击条目按语言路由插入
    connect(m_toolbox, &ToolboxWidget::insertRequested,
            this, &EditorWindow::insertFromToolbox);

    // 记录最近获得焦点的文本控件：编辑菜单弹出后焦点已离开编辑器，
    // 只能靠记录回查（页签关闭时 QPointer 自动置空，不会悬空）
    connect(qApp, &QApplication::focusChanged, this,
            [this](QWidget*, QWidget* now) {
                if (QWidget* t = TextTargetAt(now))
                    m_lastTextTarget = t;
            });

    // 资源使用表页签：切到它时按当前文档刷新
    connect(m_tabs, &QTabWidget::currentChanged, this, [this](int) {
        if (m_resPage != nullptr && m_tabs->currentWidget() == m_resPage)
            refreshResourceTab();
    });

    // 配置页签（任务/全局变量）编辑后合并刷新设备树（节流，避免逐字符重建）
    m_cfgTimer.setInterval(400);
    m_cfgTimer.setSingleShot(true);
    connect(&m_cfgTimer, &QTimer::timeout, this, [this] { m_explorer->Rebuild(m_doc); });

    // 消息双击定位
    connect(m_msgs, &MessagePanel::jumpRequested, this,
            [this](const QString& pou, int line) {
                if (pou == kTypesTabName) {
                    openTypes();
                    if (m_typesEditor != nullptr && line > 0) {
                        const QTextBlock b =
                            m_typesEditor->document()->findBlockByNumber(line - 1);
                        if (b.isValid()) {
                            QTextCursor c(b);
                            m_typesEditor->setTextCursor(c);
                            m_typesEditor->centerCursor();
                            m_typesEditor->setFocus();
                        }
                    }
                    return;
                }
                openPouTab(pou);
                const auto it = m_pouTabs.find(pou);
                if (it == m_pouTabs.end()) return;
                if (auto* sp = qobject_cast<StPouEditor*>(it->second.editor)) {
                    sp->GotoLine(line);
                } else if (auto* se = qobject_cast<StEditor*>(it->second.editor)) {
                    const QTextBlock b = se->document()->findBlockByNumber(line - 1);
                    if (b.isValid()) {
                        QTextCursor c(b);
                        se->setTextCursor(c);
                        se->centerCursor();
                        se->setFocus();
                    }
                } else if (auto* ie = qobject_cast<IlEditor*>(it->second.editor)) {
                    ie->GotoLine(line);
                    ie->setFocus();
                }
            });

    // 调试会话信号
    connect(m_dbg, &StDebugger::paused, this, &EditorWindow::onDebugPaused);
    connect(m_dbg, &StDebugger::cycleFinished, this, &EditorWindow::onDebugCycleFinished);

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

    // 无边框壳（须在菜单创建后调用）；标题栏图标 -> 关于对话框
    if (FramelessTitleBar* bar = FramelessShell::InstallMainWindow(this, m_menuBar))
        connect(bar, &FramelessTitleBar::iconClicked, this, &EditorWindow::showAbout);
}

void EditorWindow::buildDocks()
{
    QDockWidget* left = new QDockWidget(tr("设备"), this);
    left->setObjectName(QStringLiteral("explorerDock"));
    left->setWidget(m_explorer);
    addDockWidget(Qt::LeftDockWidgetArea, left);

    QDockWidget* msg = new QDockWidget(tr("消息"), this);
    msg->setObjectName(QStringLiteral("msgDock"));
    msg->setWidget(m_msgs);
    addDockWidget(Qt::BottomDockWidgetArea, msg);

    m_dbgDock = new QDockWidget(tr("调试"), this);
    m_dbgDock->setObjectName(QStringLiteral("dbgDock"));
    m_dbgDock->setWidget(m_dbgPanelWidget);
    addDockWidget(Qt::BottomDockWidgetArea, m_dbgDock);
    tabifyDockWidget(msg, m_dbgDock);
    msg->raise();
    m_dbgDock->hide();
    // 底部停靠区初始高度收窄（消息为空时不占大块空白）
    resizeDocks({msg}, {120}, Qt::Vertical);

    // 在线监控（右侧，默认隐藏；工具菜单提供开关）
    m_monDock = new QDockWidget(tr("在线监控"), this);
    m_monDock->setObjectName(QStringLiteral("monitorDock"));
    m_monitor = new EtherCatMonitor(this);
    m_monDock->setWidget(m_monitor);
    addDockWidget(Qt::RightDockWidgetArea, m_monDock);
    m_monDock->hide();
    // 快照广播 -> LD/ST 编辑器运行值芯片
    connect(m_monitor, &EtherCatMonitor::varsUpdated,
            this, &EditorWindow::onMonitorVars);

    // 指令工具箱（右区默认页，与在线监控停靠复用）
    m_toolDock = new QDockWidget(tr("工具箱"), this);
    m_toolDock->setObjectName(QStringLiteral("toolboxDock"));
    m_toolbox = new ToolboxWidget(this);
    m_toolDock->setWidget(m_toolbox);
    addDockWidget(Qt::RightDockWidgetArea, m_toolDock);
    tabifyDockWidget(m_toolDock, m_monDock);
    m_toolDock->raise();
    resizeDocks({m_toolDock}, {340}, Qt::Horizontal);
    if (m_toolMenu != nullptr) {
        QAction* monAct = m_monDock->toggleViewAction();
        monAct->setText(tr("在线监控"));
        monAct->setShortcut(QKeySequence(Qt::Key_F9));
        m_toolMenu->addAction(monAct);
    }
    // 视图菜单：所有停靠面板的开关（面板被关掉后有统一恢复入口）
    if (m_viewMenu != nullptr) {
        auto addDockToggle = [this](QDockWidget* dock, const QString& text) {
            if (dock == nullptr)
                return;
            QAction* a = dock->toggleViewAction();
            a->setText(text);
            m_viewMenu->addAction(a);
        };
        addDockToggle(left, tr("设备树"));
        addDockToggle(m_toolDock, tr("工具箱"));
        addDockToggle(m_monDock, tr("在线监控"));
        addDockToggle(msg, tr("消息面板"));
        addDockToggle(m_dbgDock, tr("调试面板"));
    }
    syncMonitor();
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
    connect(m_btnStart, &QPushButton::clicked, this, &EditorWindow::startDebug);
    connect(m_btnContinue, &QPushButton::clicked, this, &EditorWindow::debugContinue);
    connect(m_btnStep, &QPushButton::clicked, this, &EditorWindow::debugStepCycle);
    connect(m_btnStepLine, &QPushButton::clicked, this, &EditorWindow::debugStepLine);
    connect(m_btnStop, &QPushButton::clicked, this, &EditorWindow::stopDebug);
    m_dbgState = new QLabel(tr("未调试"), panel);
    tools->addWidget(m_btnStart);
    tools->addWidget(m_btnContinue);
    tools->addWidget(m_btnStep);
    tools->addWidget(m_btnStepLine);
    tools->addWidget(m_btnStop);
    tools->addWidget(m_dbgState, 1);
    lay->addLayout(tools);

    // 变量监视表：变量 | 值（双击改值 = 强制）
    m_dbgVars = new QTableWidget(0, 2, panel);
    m_dbgVars->setHorizontalHeaderLabels({tr("变量"), tr("值")});
    m_dbgVars->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_dbgVars->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_dbgVars->verticalHeader()->setVisible(false);
    m_dbgVars->setEditTriggers(QAbstractItemView::DoubleClicked);
    m_dbgVars->setMinimumHeight(120);
    connect(m_dbgVars, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (m_dbgVarUpdating || it->column() != 1) return;
        const QString name = m_dbgVars->item(it->row(), 0)->text();
        bool ok = false;
        const long long v = it->text().toLongLong(&ok);
        if (ok && m_dbg && m_dbg->Active()) {
            m_dbg->ForceVar(name, v);
            refreshDebugVars();  // 回读规范化显示
        } else {
            refreshDebugVars();  // 非法输入还原
        }
    });
    lay->addWidget(m_dbgVars);

    panel->setObjectName(QStringLiteral("debugPanel"));
    m_dbgPanelWidget = panel;
}

//-----------------------------------------------------------------------------
// 状态栏 / dirty / 梯形图轮询
//-----------------------------------------------------------------------------
void EditorWindow::setDirty(bool dirty)
{
    if (m_dirty == dirty)
        return;
    m_dirty = dirty;
    updateTitleBar();
}

void EditorWindow::updateTitleBar()
{
    // 启动后尚未新建/打开工程：标题不带工程名，别让人以为已经有个空工程
    if (m_filePath.isEmpty() && m_doc.pous.empty()) {
        setWindowTitle(tr("LadderApp"));
        m_pathLabel->setText(tr("工程: 未打开（Ctrl+N 新建 / Ctrl+O 打开）"));
        m_stateLabel->setText(QString());
        m_explorer->SetProjectName(QString());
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
}

// "故障诊断"名实相符：先跑一遍全工程检查（结果进消息面板），再置前消息页
void EditorWindow::showDiagnostics()
{
    checkSyntax();
    QDockWidget* msg = findChild<QDockWidget*>(QStringLiteral("msgDock"));
    if (msg != nullptr) {
        msg->show();
        msg->raise();
    }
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
    m_resPanel->reload(m_doc);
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
    if (id.startsWith(QStringLiteral("st:"))) {
        const QString text = ToolboxWidget::StSnippet(id.mid(3));
        if (text.isEmpty()) return;
        QWidget* cur = m_tabs->currentWidget();
        StEditor* se = (cur != nullptr) ? cur->findChild<StEditor*>() : nullptr;
        if (se == nullptr) {
            statusBar()->showMessage(tr("ST 片段须在 ST 页签中使用"), 4000);
            return;
        }
        QTextCursor c = se->textCursor();
        c.insertText(text);
        se->setTextCursor(c);
        se->setFocus();
        return;
    }
}

QString EditorWindow::ldCircuitJson(MainControl* mc) const
{
    // 不用 MainControl::SaveJson（会以 Simulate 的注释副本回写 Circuit）
    QJsonObject obj;
    mc->GetCircuit()->SaveProjectToBuffer(obj);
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
    for (const auto& [name, tab] : m_pouTabs) {
        if (tab.lang != ladderapp::PouLanguage::Ld) continue;
        auto* mc = qobject_cast<MainControl*>(tab.editor);
        if (mc == nullptr) continue;
        const QString cur = ldCircuitJson(mc);
        const auto it = m_ldSnapshots.find(name);
        if (it == m_ldSnapshots.end())
            m_ldSnapshots.emplace(name, cur);  // 新开页建立基线，不置 dirty
        else if (it->second != cur) {
            it->second = cur;
            setDirty(true);
        }
    }
    syncRegisteredIo();
}

//-----------------------------------------------------------------------------
// 编辑器 -> 文档同步
//-----------------------------------------------------------------------------
void EditorWindow::syncEditorsToDoc()
{
    // 配置页签（全局变量 / 任务配置 / EtherCAT）
    syncConfigTabs();

    // 数据类型（TYPE）源码
    if (m_typesEditor != nullptr)
        m_doc.stTypes = m_typesEditor->toPlainText().toStdString();

    for (const auto& [name, tab] : m_pouTabs) {
        ladderapp::PouDoc* pou = m_doc.FindPou(name.toStdString());
        if (pou == nullptr) continue;
        if (tab.lang == ladderapp::PouLanguage::Ld) {
            // LD POU：内嵌梯形图控件电路 -> pou.ladder
            if (auto* mc = qobject_cast<MainControl*>(tab.editor)) {
                const json ladder = json::parse(
                    ldCircuitJson(mc).toUtf8().constData(), nullptr, false);
                if (!ladder.is_discarded())
                    pou->ladder = ladder;
            }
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
        out->editor = e;
        editorWidget = e;
    } else if (pou.language == ladderapp::PouLanguage::Sfc) {
        auto* e = new SfcEditor;
        ladderapp::SfcChart ch;
        std::string jerr;
        if (ladderapp::SfcFromJson(pou.sfc, ch, jerr))
            e->LoadFrom(ch);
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
                                QString::fromStdString(pou.name))
                           + QObject::tr(" 变量声明"));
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
        // 声明表的注释灌进梯形图的 IO 描述表：操作数悬浮/注释框共用同一份
        for (const auto& v : pou.vars) {
            if (v.comment.empty()) continue;
            char name[128], desc[384];
            snprintf(name, sizeof(name), "%s", v.name.c_str());
            snprintf(desc, sizeof(desc), "%s", v.comment.c_str());
            mc->SetIOName(name, desc);
        }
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
                                QString::fromStdString(pou.name))
                           + QObject::tr(" 变量声明"));
        decl->LoadDecl(QString::fromStdString(
            ladderapp::GenerateStDeclText(pou.vars)));
        decl->setMaximumHeight(190);
        lay->addWidget(decl);
        out->decl = decl;
        connect(decl, &PouDeclPane::contentsChanged, this,
                [this] { setDirty(true); });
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
        connect(e, &StPouEditor::breakpointsChanged, this,
                &EditorWindow::collectBreakpoints);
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
        connect(e, &StEditor::breakpointsChanged, this,
                &EditorWindow::collectBreakpoints);
        connect(e, &StEditor::wordCommitted, this,
                [this, name, e](const QString& w, int, int) {
                    onWordCommitted(name, e, w);
                });
    } else if (auto* e = qobject_cast<IlEditor*>(editor)) {
        connect(e, &QPlainTextEdit::textChanged, this, [this, name] {
            setDirty(true);
            m_stRefreshTimer.start(300);
        });
        connect(e, &IlEditor::wordCommitted, this,
                [this, name, e](const QString& w, int, int) {
                    onWordCommitted(name, e, w);
                });
    } else if (auto* e = qobject_cast<FbdEditor*>(editor)) {
        connect(e, &FbdEditor::contentChanged, this, [this] { setDirty(true); });
    } else if (auto* e = qobject_cast<SfcEditor*>(editor)) {
        connect(e, &SfcEditor::contentChanged, this, [this] { setDirty(true); });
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
    const int index = m_tabs->addTab(
        page, ProjectExplorer::PouIcon(pou->language, pou->kind), name);
    m_tabs->setTabToolTip(
        index, tr("%1 · %2")
                   .arg(QString::fromLatin1(ladderapp::PouKindName(pou->kind)),
                        QString::fromLatin1(ladderapp::PouLangName(pou->language)).toUpper()));
    m_pouTabs[name] = tab;
    m_tabs->setCurrentIndex(index);
    if (tab.lang == ladderapp::PouLanguage::Ld)
        syncRegisteredIo();  // 新梯形图控件补登 EtherCAT IO 位
    m_stRefreshTimer.start(50);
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

void EditorWindow::closePouTab(const QString& name, bool eraseDoc){
    const auto it = m_pouTabs.find(name);
    if (it == m_pouTabs.end()) return;
    if (it->second.lang != ladderapp::PouLanguage::Ld)
        syncClosedTabToDoc(name);   // 非 LD 语言：关页前把编辑内容写回文档
    if (it->second.lang == ladderapp::PouLanguage::Ld) {
        auto* mc = qobject_cast<MainControl*>(it->second.editor);
        if (mc != nullptr) {
            // 关页前把电路内容同步回文档（LD 无 300ms 文本刷新路径）
            ladderapp::PouDoc* pou = m_doc.FindPou(name.toStdString());
            if (pou != nullptr) {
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
    m_typesEditor = e;
    m_typesPage = e;
    connect(e, &QPlainTextEdit::textChanged, this, [this] {
        setDirty(true);
        m_stRefreshTimer.start(300);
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

// ---- 库管理器：导入/删除/更新/创建库（内容拷贝进工程，见 LibraryDoc.hpp）----
void EditorWindow::openLibraryManager()
{
    syncEditorsToDoc();   // 先回写，库 POU 的导入冲突按最新源码判定
    LibraryManagerDialog dlg(m_doc, this);
    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;
    if (!dlg.Changed()) return;
    // 工程对象变了（POU/TYPE 增删）：树、ST 补全/输入助手、保存状态全部重建
    m_explorer->Rebuild(m_doc);
    m_stRefreshTimer.start(50);
    setDirty(true);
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
    MemoryDialog dlg(m_doc, this);
    connect(&dlg, &MemoryDialog::capacityChanged, this, [this, &dlg] {
        m_doc.memory = dlg.Result();
        setDirty(true);          // 划分随工程保存，下次装载按新容量校验
    });
    connect(&dlg, &MemoryDialog::refreshRequested, this, [this, &dlg] {
        syncEditorsToDoc();      // "重新统计"前先把编辑器页签内容刷回文档
        dlg.Reload(m_doc);
    });
    MDialog::Exec(&dlg);
    m_doc.memory = dlg.Result();
}

// ---- 设备管理器（Device 页签，LA1 协议连 runtime）----
void EditorWindow::openDeviceManager()
{
    if (m_devicePage == nullptr) {
        m_devicePage = new DeviceManager(this);
        connect(m_devicePage, &DeviceManager::connectionChanged,
                this, &EditorWindow::onDeviceConnectionChanged);
        const int index = m_tabs->addTab(
            m_devicePage, AppIcons::Get(QStringLiteral("device")),
            tr("Device"));
        m_tabs->setTabToolTip(
            index, tr("设备管理器 · 经 LA1 协议连接 LadderRuntime"
                      "（通信设置 / 系统设置 / 状态 / 信息 / 日志）"));
    }
    const int index = m_tabs->indexOf(m_devicePage);
    if (index >= 0) m_tabs->setCurrentIndex(index);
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
    closeResourceTab();
    // EtherCAT 页签内容随工程整体更换：先清"未应用"标记再关，避免旧数据写进新工程
    m_ecDirty = false;
    closeEtherCatTab();
    if (m_globalsW != nullptr)
        m_globalsW->Reload(m_doc.globals);
    if (m_tasksW != nullptr) {
        m_tasksW->SetPrograms(m_doc.pous);
        m_tasksW->Reload(m_doc.tasks);
    }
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
    if (!ladderapp::ProjectDoc::LoadFromFile(path.toUtf8().constData(), doc, err)) {
        QMessageBox::critical(this, tr("打开失败"),
                              tr("无法加载工程文件：\n%1\n%2")
                                  .arg(path, QString::fromStdString(err)));
        return false;
    }
    m_doc = std::move(doc);
    m_filePath = path;
    loadFromDoc();
    return true;
}

void EditorWindow::openPou(const QString& name)
{
    openPouTab(name);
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
    addBtn(main, "tb_check", tr("语法检查"), tr("语法检查（全部 POU）(F7)"),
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
    if (m_monDock != nullptr) {
        QAction* monAct = m_monDock->toggleViewAction();   // 在线监控（可勾选）
        monAct->setIcon(AppIcons::Get(QStringLiteral("tb_monitor")));
        main->addAction(monAct);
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

// 切换主题后重取工具条图标：图标库里的前景线色随主题变（浅色底深板岩 /
// 深色底亮线），菜单复用的那几个 action 也一并刷新
void EditorWindow::refreshToolBarIcons()
{
    for (QToolBar* tb : findChildren<QToolBar*>()) {
        for (QAction* a : tb->actions()) {
            const QVariant k = a->property("iconKey");
            if (k.isValid())
                a->setIcon(AppIcons::Get(k.toString()));
        }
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
    if (m_monDock != nullptr)
        m_monDock->toggleViewAction()->setIcon(AppIcons::Get(QStringLiteral("tb_monitor")));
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

void EditorWindow::rebuildEditorToolBar()
{
    if (m_tbEdit == nullptr) return;
    const QString kind = currentPouLanguage();
    if (kind == m_tbEditKind) return;    // 类型没变：不重建，避免闪
    m_tbEditKind = kind;
    m_tbEdit->clear();

    const bool graph = (kind == QStringLiteral("ld") || kind == QStringLiteral("fbd")
                        || kind == QStringLiteral("sfc"));
    m_tbEdit->setVisible(graph);
    if (!graph) return;

    auto addBtn = [this](const char* icon, const QString& text, const QString& tip,
                         const std::function<void()>& fn) {
        QAction* a = m_tbEdit->addAction(AppIcons::Get(QLatin1String(icon)), text);
        a->setProperty("iconKey", QLatin1String(icon));   // 切主题后据此重取图标
        a->setToolTip(tip.isEmpty() ? text : tip);
        a->setStatusTip(a->toolTip());
        connect(a, &QAction::triggered, this, [fn] { fn(); });
    };

    if (kind == QStringLiteral("ld")) {
        // 梯形图：网络 / 触点 / 线圈 / 运算块 / 折叠（CODESYS LD 工具条的第一排）
        addBtn("rung", tr("插入网络"), tr("在当前网络下方插入新网络"),
               [this] { insertLdElement(0x15); });
        addBtn("comment", tr("网络注释"), tr("给当前网络插入/切换注释行"),
               [this] { insertLdElement(0x20); });
        m_tbEdit->addSeparator();
        addBtn("contact_no", tr("常开触点"), tr("插入常开触点 [MNU_INSERT_CONTACTS]"),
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
        addBtn("branch", tr("并联分支"), tr("先选中触点，再插入并联分支"),
               [this] { insertLdElement(0x106); });
        addBtn("block", tr("运算块"), tr("插入 POU/FB 调用块（可编辑引脚）"),
               [this] { insertLdElement(0x52); });
        addBtn("block", tr("空运算块"),
               tr("插入不带 EN/ENO 的运算块（空框；走输入助手选指令/POU/FB）"),
               [this] { insertLdElement(0x128); });
        addBtn("search", tr("输入助手"), tr("打开输入助手选择指令 / 变量"),
               [this] {
                   if (MainControl* mc = activeLdControl()) mc->InsertViaAssistant();
               });
        m_tbEdit->addSeparator();
        addBtn("tb_fold_all", tr("折叠全部网络"), tr("把所有网络折叠成一行表头"),
               [this] { insertLdElement(0x111); });
        addBtn("tb_unfold_all", tr("展开全部网络"), tr("展开所有网络"),
               [this] { insertLdElement(0x112); });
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
        m_tbEdit->addSeparator();
        addBtn("tb_delete", tr("删除选中"), tr("删除选中的节点或连线（Del）—— 点连线选中即可断开"),
               [this] {
                   if (auto* fe = qobject_cast<FbdEditor*>(activePageEditor()))
                       fe->DeleteSelected();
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
    if (page == nullptr)
        return;
    if (auto* sfc = page->findChild<SfcEditor*>()) {         // SFC 页
        if (factor <= 0.0)
            sfc->SetZoom(1.0);
        else
            sfc->ZoomBy(factor);
        return;
    }
    if (auto* fbd = page->findChild<FbdEditor*>()) {         // FBD 页
        if (factor <= 0.0)
            fbd->SetZoom(1.0);
        else
            fbd->ZoomBy(factor);
        return;
    }
    if (DrawWidget* dw = ladderCanvasOf(page)) {             // 梯形图页（含 FBD）
        if (factor <= 0.0)
            dw->SetZoom(1.0);
        else
            dw->SetZoom(dw->Zoom() * factor);
    }
}

double EditorWindow::CurrentViewZoom() const
{
    QWidget* page = (m_tabs != nullptr) ? m_tabs->currentWidget() : nullptr;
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

void EditorWindow::syncMonitor()
{
    if (m_monitor == nullptr)
        return;
    // SetProject 在引擎已启动时返回 false（热重装未实现）。原实现丢弃返回值，
    // 于是编辑器继续可写、监视页却仍显示下载时映像的数据，差异无人知晓。
    if (!m_monitor->SetProject(m_doc, m_filePath) && m_msgs != nullptr) {
        m_msgs->AddMessage(MessagePanel::Warning,
                           tr("在线运行中：本次工程改动未下发，监视页仍对应下载时的映像"
                              "（停止运行或实现热重装后才会同步）"));
    }
}

// 在线监控变量快照 -> 各 POU 编辑器的运行值显示：
// LD POU 直写其 Simulate（方块输出引脚画黑底白字芯片，存储本就是位/整数）；
// ST POU 推给正文编辑器（标识符后内联芯片，文本已按值形态+声明类型格式化好）。
void EditorWindow::onMonitorVars(const std::map<std::string, long long>& values,
                                 const std::map<std::string, std::string>& text)
{
    QMap<QString, QString> vals;
    for (const auto& v : text)
        vals.insert(QString::fromStdString(v.first), QString::fromStdString(v.second));

    for (auto& kv : m_pouTabs) {
        PouTab& tab = kv.second;
        if (tab.lang == ladderapp::PouLanguage::Ld) {
            auto* mc = qobject_cast<MainControl*>(tab.editor);
            if (mc == nullptr || mc->GetSimulate() == nullptr) continue;
            if (values.empty()) mc->GetSimulate()->ClearMonitorValues();
            else mc->GetSimulate()->PushMonitorValues(values);
        } else if (tab.lang == ladderapp::PouLanguage::St) {
            auto* e = qobject_cast<StPouEditor*>(tab.editor);
            if (e == nullptr || e->Body() == nullptr) continue;
            e->Body()->SetLiveValues(vals);
        }
    }
}

void EditorWindow::showMonitor()
{
    if (m_monDock == nullptr) return;
    m_monDock->show();
    if (m_monitor != nullptr) m_monitor->Connect();
}

bool EditorWindow::doSave(const QString& path)
{
    syncEditorsToDoc();
    std::string err;

    // 各 LD POU：梯形图源 JSON -> IR（保存失败立即中止；其他语言由 F7/运行时报告）
    for (auto& pou : m_doc.pous) {
        if (pou.language != ladderapp::PouLanguage::Ld) continue;
        const QByteArray ladderBytes =
            QJsonDocument(JsonToQJsonObject(pou.ladder)).toJson(QJsonDocument::Compact);
        char* irText = CompileLadderToIR(ladderBytes.constData(), m_doc.ethercat.cycleUs);
        if (irText == nullptr) {
            QMessageBox::critical(this, tr("保存失败"),
                                  tr("梯形图 '%1' 编译 IR 失败。\n"
                                     "请检查梯形图是否存在空梯级或编辑未完成的元件。")
                                      .arg(QString::fromStdString(pou.name)));
            return false;
        }
        json irJson = json::parse(irText, nullptr, false);
        FreeString(irText);
        ladderapp::IrProgram ir;
        if (irJson.is_discarded() || !ladderapp::IrFromJson(irJson, ir, err)) {
            QMessageBox::critical(this, tr("保存失败"),
                                  tr("梯形图 '%1' IR 解析失败：%2")
                                      .arg(QString::fromStdString(pou.name),
                                           QString::fromStdString(err)));
            return false;
        }
        pou.ir = std::move(ir);
    }

    if (!m_doc.SaveToFile(path.toUtf8().constData(), err)) {
        QMessageBox::critical(this, tr("保存失败"),
                              tr("写入工程文件失败：\n%1")
                                  .arg(QString::fromStdString(err)));
        return false;
    }

    m_filePath = path;
    setDirty(false);
    updateTitleBar();
    m_explorer->Rebuild(m_doc);
    syncMonitor();
    statusBar()->showMessage(tr("已保存 %1").arg(QDir::toNativeSeparators(path)), 5000);
    return true;
}

bool EditorWindow::saveProject()
{
    if (m_filePath.isEmpty())
        return saveProjectAs();
    return doSave(m_filePath);
}

bool EditorWindow::saveProjectAs()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("另存为"), m_filePath, tr("Ladder 工程文件 (*.ldproj)"));
    if (path.isEmpty())
        return false;
    return doSave(path);
}

bool EditorWindow::confirmDiscard()
{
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
    if (!confirmDiscard()) {
        event->ignore();
        return;
    }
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
    event->accept();
}

//-----------------------------------------------------------------------------
// POU 管理（新建/删除/重命名/全局变量）
//-----------------------------------------------------------------------------
void EditorWindow::addPou()
{
    NewPouDialog dlg(this);
    if (MDialog::Exec(&dlg) != QDialog::Accepted)
        return;
    ladderapp::PouDoc pou = dlg.Result();
    if (m_doc.FindPou(pou.name) != nullptr) {
        QMessageBox::warning(this, tr("新建 POU"),
                             tr("POU 名 '%1' 已被使用。")
                                 .arg(QString::fromStdString(pou.name)));
        return;
    }
    m_doc.pous.push_back(std::move(pou));
    m_explorer->Rebuild(m_doc);
    if (m_tasksW != nullptr)
        m_tasksW->SetPrograms(m_doc.pous);   // 任务页签"可添加程序"同步
    openPouTab(QString::fromStdString(m_doc.pous.back().name));
    setDirty(true);
}

void EditorWindow::deletePou(const QString& name)
{
    if (m_doc.FindPou(name.toStdString()) == nullptr)
        return;
    const auto r = QMessageBox::question(
        this, tr("删除 POU"), tr("确定删除 POU '%1' 吗？任务引用将一并移除。").arg(name),
        QMessageBox::Yes | QMessageBox::No);
    if (r != QMessageBox::Yes)
        return;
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
    const bool wasOpen = m_pouTabs.count(name) > 0;
    const std::string old = name.toStdString();
    const std::string neu = nn.toStdString();
    closePouTab(name, false);
    pou->name = neu;
    for (auto& t : m_doc.tasks) {
        std::replace(t.pous.begin(), t.pous.end(), old, neu);
    }
    if (m_tasksW != nullptr) {
        m_tasksW->SetPrograms(m_doc.pous);
        m_tasksW->Reload(m_doc.tasks);   // 任务里的旧名引用同步重命名
    }
    m_explorer->Rebuild(m_doc);
    if (wasOpen)
        openPouTab(nn);
    setDirty(true);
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
        m_doc.tasks = w->Result();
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

// 配置页签 -> 文档（保存/检查/调试前统一拉取；EtherCAT 仅在有未应用编辑时落笔）
void EditorWindow::syncConfigTabs()
{
    if (m_globalsW != nullptr)
        m_doc.globals = m_globalsW->Result();
    if (m_tasksW != nullptr)
        m_doc.tasks = m_tasksW->Result();
    if (m_ecPage != nullptr && m_ecDirty)
        applyEtherCatPage();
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
        const std::string msg = loadErr.empty() ? saveErr : loadErr;
        if (msg.find("io") != std::string::npos) {
            statusBar()->showMessage(
                tr("I/O 组态无效，未应用：%1").arg(QString::fromStdString(msg)), 8000);
            return;
        }
    }
    m_doc.io = io;
    applyEtherCat(m_ecW->result());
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

//-----------------------------------------------------------------------------
// F7 语法检查（全工程多语言）
//-----------------------------------------------------------------------------
void EditorWindow::checkSyntax()
{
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
                                   tr("类型: %1").arg(incErr.trimmed()), kTypesTabName);
                ++errCount;
            }
            for (const auto& e : terrs) {
                m_msgs->AddMessage(MessagePanel::Error,
                                   tr("类型(%1): %2").arg(e.line).arg(
                                       QString::fromStdString(e.message)),
                                   kTypesTabName, e.line);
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
    const FbBatch fb = CompileFbBatch(fbPous, ProjDirOf(m_filePath), &types);
    for (const auto& [pouName, line, msg] : fb.errors) {
        m_msgs->AddMessage(MessagePanel::Error, tr("%1(%2): %3").arg(pouName).arg(line).arg(msg),
                           pouName, line);
        ++errCount;
    }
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
                               QString::fromStdString(p.name), line);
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
                                   QString::fromStdString(ldName), 0);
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
        errCount += CheckLink(ldName, ldOpVec, linked, m_msgs);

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
        for (const auto& [line, msg] : b.errors) {
            m_msgs->AddMessage(MessagePanel::Error,
                               tr("%1(%2): %3")
                                   .arg(QString::fromStdString(pou->name))
                                   .arg(line)
                                   .arg(msg),
                               QString::fromStdString(pou->name), line);
            ++errCount;
        }
        // {disable code generation} 的 PROGRAM 没有执行体：装载期不接受它当执行段
        if (b.ok && b.declarationOnly) {
            m_msgs->AddMessage(MessagePanel::Error,
                               tr("PROGRAM 只有声明没有实现（源码位于 {disable code "
                                  "generation} 段内），不能作为执行段装入"),
                               QString::fromStdString(pou->name), 0);
            ++errCount;
        }
        // 链接期错误（未定义被调 POU / 调用环 / 重复形参 / FB 缺实例名）在这里就要
        // 报出来：语法过但展不开，装载阶段同样会 rc=3 失败，编辑器不能显示"通过"。
        if (b.ok) errCount += CheckLink(pou->name, b.ops, linked, m_msgs);
    }

    if (errCount == 0) {
        m_msgs->AddMessage(MessagePanel::Info,
                           tr("语法检查通过（%1 个 POU）").arg(m_doc.pous.size()));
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
    syncEditorsToDoc();

    QList<StCallPouInfo> cat;
    QStringList words;
    // 未声明变量检测的符号表。与 words 分开：words 是"能补全出来的候选"
    // （含关键字/类型/POU 名），m_scope 要的是"哪些名字确实是变量"，
    // 两者口径不同，混在一起会把关键字/类型名当成"已声明变量"从而永远查不出
    // 漏检，也无法区分"未声明变量"与"关键字"。
    VarScope scope;
    QStringList declaredNames;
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
    const FbBatch fb = CompileFbBatch(fbPous, ProjDirOf(m_filePath), &types);
    // 导入的 POU 归属哪个库：输入助手按库名分组（与 CODESYS 一样，库条目归在
    // 库名下而不是 "Project POUs"），版本号取库的版本
    std::map<std::string, const ladderapp::LibraryRef*> libOfPou;
    for (const auto& l : m_doc.libraries)
        for (const auto& p : l.pous) libOfPou[p] = &l;

    for (const auto& p : m_doc.pous) {
        if (p.language == ladderapp::PouLanguage::St) {
            if (p.kind != ladderapp::PouKind::Program) {
                const auto bit = fb.builds.find(p.name);
                if (bit != fb.builds.end()) {
                    const PouBuild& b = bit->second;
                    StCallPouInfo info;
                    info.name = QString::fromStdString(p.name);
                    info.isFunctionBlock = (p.kind == ladderapp::PouKind::FunctionBlock);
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
                    }
                    // 带类型/段/注释的完整接口：从声明源码里抽（输入助手用）
                    for (const auto& v : ladderapp::ParseStDecls(p.text).vars) {
                        StCallParamInfo q;
                        q.name = QString::fromStdString(v.name);
                        q.type = QString::fromStdString(v.type);
                        q.dir = QString::fromStdString(
                            ladderapp::StClassKeyword(v.cls));
                        q.comment = QString::fromStdString(v.comment);
                        info.params.push_back(q);
                    }
                    const auto libIt = libOfPou.find(p.name);
                    info.library = libIt != libOfPou.end()
                                       ? QString::fromStdString(libIt->second->name)
                                       : tr("Project POUs");
                    info.group = info.isFunctionBlock ? tr("功能块") : tr("函数");
                    info.version = libIt != libOfPou.end()
                                       ? QString::fromStdString(libIt->second->version)
                                       : QStringLiteral("Project, 0.1.0");
                    info.doc = LeadingCommentToDoc(
                        QString::fromStdString(p.text));
                    cat.push_back(std::move(info));
                    ifaces[p.name] = {b.inputs, b.outputs};
                    for (const auto& v : b.inOuts)
                        ifaces[p.name].first.push_back(v);
                }
            } else {
                // 词法级变量收集（PROGRAM 语法错误也尽力提供补全）
                for (const auto& v : ladderapp::StEngine::CollectDeclaredVars(p.text)) {
                    words << QString::fromStdString(v);
                    declaredNames << QString::fromStdString(v);
                }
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

    // 共享变量：全局 + 各 LD POU IR 符号 + ioBits + 轴状态变量
    for (const auto& g : m_doc.globals) {
        words << QString::fromStdString(g.name);
        declaredNames << QString::fromStdString(g.name);
    }
    for (const auto& p : m_doc.pous) {
        if (p.language != ladderapp::PouLanguage::Ld) continue;
        const QByteArray ladderBytes =
            QJsonDocument(JsonToQJsonObject(p.ladder)).toJson(QJsonDocument::Compact);
        char* irText = CompileLadderToIR(ladderBytes.constData(), m_doc.ethercat.cycleUs);
        if (irText == nullptr) continue;
        json irJson = json::parse(irText, nullptr, false);
        FreeString(irText);
        if (irJson.is_discarded()) continue;
        ladderapp::IrProgram ir;
        std::string err;
        if (!ladderapp::IrFromJson(irJson, ir, err)) continue;
        for (const auto& s : ir.symbols) {
            words << QString::fromStdString(s.name);
            // 梯形图的操作数名 = 这个 POU 自己编译出的 IR 符号。先记下来，
            // 等符号表定型后再判哪些没声明（这些**不能**进 declaredNames：
            // 留着的话梯形图里每个触点/线圈都"已声明"，检测彻底失效）
            ldOperands[QString::fromStdString(p.name)]
                << QString::fromStdString(s.name);
        }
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
            instMembers[QString::fromStdString(op.name2)] = members;
        }
    }
    for (const auto& b : m_doc.ethercat.ioBits) {
        words << QString::fromStdString(b.name);
        declaredNames << QString::fromStdString(b.name);
    }
    for (const auto& a : m_doc.ethercat.axes) {
        words << QString::fromStdString(a.name);  // AXIS_REF 实例（AX0.Id 的基名）
        declaredNames << QString::fromStdString(a.name);
        for (const auto& v : ladderapp::AxisStatusVars(a.name)) {
            words << QString::fromStdString(v);
            declaredNames << QString::fromStdString(v);
        }
    }
    for (const auto& g : m_doc.ethercat.groups) {
        words << QString::fromStdString(g.name);  // AXIS_GROUP_REF 实例
        declaredNames << QString::fromStdString(g.name);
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
        for (const auto& gn : l.globals)
            declaredNames << QString::fromStdString(gn);
    }
    // 任务名（T1.STOP() 这类调用）
    for (const auto& t : TaskNamesOf(m_doc))
        nonVarNames << QString::fromStdString(t);

    // 符号表定型：未声明检测的"已声明"侧
    declaredNames.removeDuplicates();
    nonVarNames.removeDuplicates();
    scope.AddDeclared(declaredNames);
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
    // 内置标准库（TON/CTU/RS/数学/比较/位运算 + stengine 内建函数）并入目录
    {
        QSet<QString> seen;
        for (const auto& e : cat) seen.insert(e.name);
        for (const auto& e : StandardLibraryCatalog())
            if (!seen.contains(e.name)) cat.push_back(e);
    }
    EditorServices::SetStCallCatalog(cat);
    for (const auto& [name, tab] : m_pouTabs) {
        if (auto* e = qobject_cast<StPouEditor*>(tab.editor)) {
            e->SetCompletionWords(words);
            e->SetInstanceMembers(instMembers);
        } else if (auto* se = qobject_cast<StEditor*>(tab.editor)) {
            se->SetCompletionWords(words);
            se->SetInstanceMembers(instMembers);
        }
    }
    if (m_typesEditor != nullptr) {
        m_typesEditor->SetCompletionWords(words);
        m_typesEditor->SetInstanceMembers(instMembers);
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
        if (DrawWidget* dw = ladderCanvasOf(tab.page))
            dw->SetUndeclaredNames(m_ldUndeclared.value(pouName));
    } else if (auto* fe = qobject_cast<FbdEditor*>(tab.editor)) {
        QStringList labels;
        for (const auto& n : fe->Graph().nodes)
            if (n.kind == "var" || n.kind == "out")
                labels << QString::fromStdString(n.label);
        fe->SetUndeclaredNames(scope.UndeclaredAmong(labels));
    } else if (auto* se = qobject_cast<SfcEditor*>(tab.editor)) {
        // SFC 画布上唯一以 ST 文本呈现、且能被下划线标到的，是**转换条件**。
        // 动作体只在"动作定义"对话框里以文本编辑，画布上只画限定符/定时量，
        // 所以不参与标注（否则动作体里的名字会把无关的转换也标红）。
        QStringList names;
        for (const auto& t : se->Chart().transitions)
            for (const auto& r : scope.ScanSt(QString::fromStdString(t.condition)))
                names << r.text;
        se->SetUndeclaredNames(names);
    }
}

void EditorWindow::onWordCommitted(const QString& pouName, QWidget* editor,
                                   const QString& word)
{
    if (word.isEmpty()) return;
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
// 调试：多语言段构建 + irvm 内嵌仿真
//-----------------------------------------------------------------------------
void EditorWindow::collectBreakpoints()
{
    if (!m_dbg || !m_dbg->Active()) return;
    QSet<int> bps;
    for (const auto& [name, tab] : m_pouTabs) {
        const auto base = m_dbgBase.find(name.toStdString());
        if (base == m_dbgBase.end()) continue;
        if (auto* e = qobject_cast<StPouEditor*>(tab.editor)) {
            // 断点行已是全文相对行（含定义区偏移），与行基直接换算
            for (int line : e->Breakpoints())
                bps.insert(base->second + line - 1);
        } else if (auto* se = qobject_cast<StEditor*>(tab.editor)) {
            for (int line : se->Breakpoints())
                bps.insert(base->second + line - 1);
        }
    }
    m_dbg->SetBreakpoints(bps);
}

void EditorWindow::startDebug()
{
    if (m_dbg->Active()) return;
    syncEditorsToDoc();

    // 0) 工程 TYPE 数据类型声明（内置 AXIS_REF/AXIS_GROUP_REF 随之入表）
    ladderapp::StTypeTable types;
    {
        std::vector<ladderapp::StError> terrs;
        QString incErr;
        if (!LoadProjectTypeTable(m_doc, ProjDirOf(m_filePath), types, &incErr, &terrs)) {
            QString msg = incErr;
            for (const auto& e : terrs)
                msg += tr("类型(%1:%2): %3\n")
                           .arg(e.line)
                           .arg(e.col)
                           .arg(QString::fromStdString(e.message));
            ShowCritical(tr("启动调试失败"), tr("TYPE 声明解析失败：\n%1").arg(msg));
            return;
        }
    }

    // 1) 共享变量全集（PROGRAM 外部变量）：IO 位 + 轴变量 + 全局变量 + 各 POU
    //    声明变量（各 LD POU 符号在步骤 3 编译后补入）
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

    // 2) FB/FUNCTION 编译 -> 链接目录 + POU 互调签名表（含标准库）
    //    {#include} 展开 + 按依赖顺序编译（前向引用），与 runtime::LoadAndCompile
    //    的 FB 段同构；少了 catalog 这一路，ST 里的 POU 调用/FB 实例声明会在编辑器里
    //    报"未知类型/不支持的函数"，而装载期却能正常展开——编辑器与运行期结论相反。
    std::vector<const ladderapp::PouDoc*> fbPous;
    for (const auto& p : m_doc.pous)
        if (p.kind != ladderapp::PouKind::Program) fbPous.push_back(&p);
    const FbBatch fb = CompileFbBatch(fbPous, ProjDirOf(m_filePath), &types);
    if (!fb.ok) {
        QString msg;
        for (const auto& [pouName, line, m] : fb.errors)
            msg += tr("%1(%2): %3\n").arg(pouName).arg(line).arg(m);
        ShowCritical(tr("启动调试失败"), tr("FB/FUNCTION 编译失败：\n%1").arg(msg));
        return;
    }
    const std::map<std::string, ladderapp::StLinkedPou>& linked = fb.linked;
    const ladderapp::StPouCatalog& catalog = fb.catalog;

    // 3) 逐 LD POU 编译（符号表入外部变量集，ops 供 ST_CALL 扫描）
    std::vector<std::pair<std::string, std::vector<ladderapp::IrOp>>> ldOps;
    for (const auto& p : m_doc.pous) {
        if (p.language != ladderapp::PouLanguage::Ld) continue;
        const std::vector<std::string> taskNames = TaskNamesOf(m_doc);
        PouBuild b = BuildPou(p, {}, m_doc.ethercat.cycleUs, &types, nullptr,
                              ProjDirOf(m_filePath), &taskNames);
        if (!b.ok) {
            QString msg;
            for (const auto& [line, m] : b.errors)
                msg += tr("%1(%2): %3\n")
                           .arg(QString::fromStdString(p.name))
                           .arg(line)
                           .arg(m);
            ShowCritical(tr("启动调试失败"),
                                  tr("梯形图 '%1' 编译失败：\n%2")
                                      .arg(QString::fromStdString(p.name), msg));
            return;
        }
        for (const auto& s : b.ldIr.symbols) extSet.insert(s.name);
        ldOps.emplace_back(p.name, std::move(b.ops));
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

    // 3) 文档行基：按声明顺序为 ST/IL POU 分配互不重叠的行号区间
    m_dbgBase.clear();
    m_dbgRanges.clear();
    int cur = 1;
    for (const auto& p : m_doc.pous) {
        if (p.language != ladderapp::PouLanguage::St &&
            p.language != ladderapp::PouLanguage::Il)
            continue;
        const int lines = static_cast<int>(
            std::count(p.text.begin(), p.text.end(), '\n') + 1);
        m_dbgBase[p.name] = cur;
        m_dbgRanges.push_back({p.name, cur, lines});
        cur += lines + 1;  // POU 间留 1 空行隔断
    }
    auto docLineOf = [this](const std::string& pou, int relLine) -> int {
        if (relLine < 0) return -1;
        const auto it = m_dbgBase.find(pou);
        return it == m_dbgBase.end() ? -1 : it->second + relLine - 1;
    };

    // 5) 各 PROGRAM POU 按任务顺序、按语言编译为执行段
    //    （LD 为正式 POU 语言：BuildPou 编译其梯形图源，ST_CALL 内联展开）
    std::vector<std::vector<ladderapp::IrOp>> segments;
    std::vector<std::vector<int>> opDocLines;
    std::vector<std::pair<std::string, std::string>> addrBindings;
    // FUNCTION 省略实例名时的自动序号：跨段共享，避免两段各自从 1 起导致
    // 同一 FUNCTION 的局部槽在前缀上相互别用
    std::map<std::string, int> fnOrdinals;
    for (const auto& name : m_doc.ProgramOrder()) {
        const ladderapp::PouDoc* pou = m_doc.FindPou(name);
        if (pou == nullptr || pou->kind != ladderapp::PouKind::Program) continue;
        const std::vector<std::string> taskNames = TaskNamesOf(m_doc);
        PouBuild b = BuildPou(*pou, extDecls, m_doc.ethercat.cycleUs, &types,
                              &catalog, ProjDirOf(m_filePath), &taskNames);
        if (!b.ok) {
            QString msg;
            for (const auto& [line, m] : b.errors)
                msg += tr("%1(%2): %3\n")
                           .arg(QString::fromStdString(pou->name))
                           .arg(line)
                           .arg(m);
            ShowCritical(tr("启动调试失败"),
                                  tr("POU '%1' 编译失败：\n%2")
                                      .arg(QString::fromStdString(pou->name), msg));
            return;
        }
        // {disable code generation} 的 PROGRAM 没有执行体：装载期不接受它当执行段
        if (b.declarationOnly) {
            ShowCritical(tr("启动调试失败"),
                         tr("POU '%1' 只有声明没有实现（源码位于 {disable code "
                            "generation} 段内），不能作为执行段装入")
                             .arg(QString::fromStdString(pou->name)));
            return;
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
        if (anyCall && !linked.empty()) {
            std::vector<ladderapp::StLinkError> linkErrs;
            if (!ladderapp::ExpandStCalls(b.ops, linked, &linkErrs, &outLines,
                                          &outLinePous, &fnOrdinals, &b.opLines)) {
                QString msg;
                for (const auto& e : linkErrs)
                    msg += tr("Op[%1]: %2\n")
                               .arg(e.opIndex)
                               .arg(QString::fromStdString(e.message));
                ShowCritical(tr("启动调试失败"),
                                      tr("POU '%1' ST_CALL 展开失败：\n%2")
                                              .arg(QString::fromStdString(pou->name), msg));
                return;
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
        for (const auto& [nm, addr] : b.addrOf) addrBindings.emplace_back(nm, addr);
    }

    // 6) 建会话 + 断点 + UI 进入调试态
    QString err;
    if (!m_dbg->Build(std::move(segments), std::move(opDocLines),
                      std::move(addrBindings), m_doc.io, &err)) {
        ShowCritical(tr("启动调试失败"), err);
        return;
    }
    // I/O 配置落到仿真时的差异（仿真无主站、off 不接板）—— 不静默改语义，说给你听
    if (!m_dbg->IoNote().isEmpty()) statusBar()->showMessage(m_dbg->IoNote(), 8000);
    collectBreakpoints();
    m_dbgCycle = 0;
    for (const auto& [name, tab] : m_pouTabs) {
        if (auto* e = qobject_cast<StPouEditor*>(tab.editor))
            e->SetReadOnly(true);
        else if (auto* se = qobject_cast<StEditor*>(tab.editor))
            se->setReadOnly(true);
    }
    if (m_typesEditor != nullptr)
        m_typesEditor->setReadOnly(true);
    m_dbgDock->show();
    m_dbgDock->raise();  // 与“消息”停靠页同区堆叠时置前
    raise();
    refreshDebugVars();
    updateDebugUi();
    debugStepCycle();  // 启动即执行第一个周期（遇断点停）
}

void EditorWindow::stopDebug()
{
    if (!m_dbg || !m_dbg->Active()) return;
    m_dbg->Reset();
    clearPauseHighlights();
    m_dbgVars->setRowCount(0);
    m_dbgDock->hide();
    m_dbgState->setText(tr("未调试"));
    for (const auto& [name, tab] : m_pouTabs) {
        if (auto* e = qobject_cast<StPouEditor*>(tab.editor))
            e->SetReadOnly(false);
        else if (auto* se = qobject_cast<StEditor*>(tab.editor))
            se->setReadOnly(false);
    }
    if (m_typesEditor != nullptr)
        m_typesEditor->setReadOnly(false);
    updateDebugUi();
}

void EditorWindow::debugContinue()
{
    if (!m_dbg || !m_dbg->Active()) return;
    m_dbg->Continue();  // 结果经 paused/cycleFinished 信号驱动 UI
}

void EditorWindow::debugStepCycle()
{
    if (!m_dbg || !m_dbg->Active()) return;
    m_dbg->StepCycle();
}

void EditorWindow::debugStepLine()
{
    if (!m_dbg || !m_dbg->Active()) return;
    m_dbg->StepLine();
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

void EditorWindow::onDebugPaused(int docLine)
{
    clearPauseHighlights();
    refreshDebugVars();
    if (docLine > 0) {
        // 文档行 -> (POU，相对行)，切到对应页签并高亮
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
            m_dbgState->setText(tr("已暂停：%1 行 %2（F5 继续 / F10 单周期 / F11 单行）")
                                    .arg(name).arg(rel));
            updateDebugUi();
            return;
        }
    }
    m_dbgState->setText(tr("已暂停：梯形图段"));
    updateDebugUi();
}

void EditorWindow::onDebugCycleFinished()
{
    ++m_dbgCycle;
    clearPauseHighlights();
    refreshDebugVars();
    m_dbgState->setText(tr("周期 %1 完成（F5 下一周期 / F10 重跑）").arg(m_dbgCycle));
    updateDebugUi();
}

void EditorWindow::refreshDebugVars()
{
    if (!m_dbg || !m_dbg->Active()) return;
    m_dbgVarUpdating = true;
    // 声明类型查表：FB 实例的状态槽叫 "实例名_形参名"，所以除了精确匹配还要按
    // 后缀（"_名字"）回退一次；查不到就按值形态显示（不硬猜类型）。
    std::map<std::string, std::string> declTypes;
    for (const auto& g : m_doc.globals) declTypes[g.name] = g.type;
    for (const auto& p : m_doc.pous)
        for (const auto& v : p.vars) declTypes[v.name] = v.type;
    auto declTypeOf = [&declTypes](const std::string& name) -> std::string {
        auto it = declTypes.find(name);
        if (it != declTypes.end()) return it->second;
        const size_t us = name.find('_');
        if (us != std::string::npos && us + 1 < name.size()) {
            // "实例_变量"：取第一个下划线之后的部分再查一次（被调 POU 的声明类型）
            it = declTypes.find(name.substr(us + 1));
            if (it != declTypes.end()) return it->second;
        }
        return {};
    };
    // 非内部变量（$ 前缀）在前，其余按名排序
    std::vector<std::pair<std::string, std::string>> rows;
    for (const auto& [k, v] : m_dbg->Vars())
        // 按值形态 + 声明类型给文本：只出 AsInt 的话 REAL 丢小数、STRING/WSTRING
        // 直接显示 0（看起来像"变量没值"，实际值就在槽里）
        rows.emplace_back(k, ladderapp::FormatIecValueText(v, declTypeOf(k)));
    std::sort(rows.begin(), rows.end(),
              [](const auto& a, const auto& b) {
                  const bool ai = !a.first.empty() && a.first[0] == '$';
                  const bool bi = !b.first.empty() && b.first[0] == '$';
                  if (ai != bi) return ai < bi;
                  return a.first < b.first;
              });
    m_dbgVars->setRowCount(static_cast<int>(rows.size()));
    for (int i = 0; i < static_cast<int>(rows.size()); ++i) {
        auto* nameIt = m_dbgVars->item(i, 0);
        auto* valIt = m_dbgVars->item(i, 1);
        if (!nameIt) {
            nameIt = new QTableWidgetItem;
            m_dbgVars->setItem(i, 0, nameIt);
            valIt = new QTableWidgetItem;
            m_dbgVars->setItem(i, 1, valIt);
        }
        nameIt->setText(QString::fromStdString(rows[i].first));
        nameIt->setFlags(nameIt->flags() & ~Qt::ItemIsEditable);
        valIt->setText(QString::fromStdString(rows[i].second));
    }
    m_dbgVarUpdating = false;
}

void EditorWindow::updateDebugUi()
{
    const bool active = m_dbg && m_dbg->Active();
    m_actStart->setEnabled(!active);
    m_actContinue->setEnabled(active);
    m_actStep->setEnabled(active);
    m_actStepLine->setEnabled(active);
    m_actStop->setEnabled(active);
    // 底部面板按钮同步置灰（原实现只管菜单 action，面板按钮点了没反应）
    if (m_btnStart != nullptr) {
        m_btnStart->setEnabled(!active);
        m_btnContinue->setEnabled(active);
        m_btnStep->setEnabled(active);
        m_btnStepLine->setEnabled(active);
        m_btnStop->setEnabled(active);
    }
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
    const bool graph = qobject_cast<FbdEditor*>(ed) != nullptr ||
                       qobject_cast<SfcEditor*>(ed) != nullptr;
    m_actUndo->setEnabled(hasText || ld || graph);
    m_actRedo->setEnabled(hasText || ld || graph);
    m_actCut->setEnabled(hasText || ld);
    m_actCopy->setEnabled(hasText || ld);
    m_actPaste->setEnabled(hasText || ld);
    m_actDelete->setEnabled(ld || graph);   // 文本删除沿用键盘 Delete
}

void EditorWindow::editUndo()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { p->undo(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { l->undo(); return; }
    if (auto* mc = activeLdControl()) { mc->Undo(); return; }
    QWidget* ed = activePageEditor();
    if (auto* f = qobject_cast<FbdEditor*>(ed)) { f->Undo(); return; }
    if (auto* s = qobject_cast<SfcEditor*>(ed)) { s->Undo(); return; }
}

void EditorWindow::editRedo()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { p->redo(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { l->redo(); return; }
    if (auto* mc = activeLdControl()) { mc->Redo(); return; }
    QWidget* ed = activePageEditor();
    if (auto* f = qobject_cast<FbdEditor*>(ed)) { f->Redo(); return; }
    if (auto* s = qobject_cast<SfcEditor*>(ed)) { s->Redo(); return; }
}

void EditorWindow::editCut()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { p->cut(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { l->cut(); return; }
    if (auto* mc = activeLdControl()) mc->CutSelected();
}

void EditorWindow::editCopy()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { p->copy(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { l->copy(); return; }
    if (auto* mc = activeLdControl()) mc->CopySelected();
}

void EditorWindow::editPaste()
{
    QWidget* t = editTextTarget();
    if (auto* p = qobject_cast<QPlainTextEdit*>(t)) { p->paste(); return; }
    if (auto* l = qobject_cast<QLineEdit*>(t)) { l->paste(); return; }
    if (auto* mc = activeLdControl()) mc->PasteSelected();
}

void EditorWindow::editDelete()
{
    if (auto* mc = activeLdControl()) {
        mc->DeleteSelected();
        return;
    }
    QWidget* ed = activePageEditor();
    if (auto* f = qobject_cast<FbdEditor*>(ed)) { f->DeleteSelected(); return; }
    if (auto* s = qobject_cast<SfcEditor*>(ed)) { s->DeleteSelected(); return; }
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
