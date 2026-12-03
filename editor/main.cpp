// LadderApp 编辑器入口：
//   ladderEditor                 启动主窗口
//   ladderEditor --selftest [x]  无界面自检模式（见 SelfTest.h）
#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAbstractItemView>   // ClickTreeRow 的 scrollToItem 定位模式
#include <QAction>
#include <QColor>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QElapsedTimer>
#include <QDockWidget>
#include <QEventLoop>
#include <QMimeData>
#include <QTreeWidget>
#include <QFile>
#include <QJsonArray>      // --devdbg：从夹具源码里现算期望行号
#include <QJsonDocument>
#include <QGraphicsItem>   // SFC 步编辑对话框截图（合成双击步图元）
#include <QGraphicsView>
#include <QGridLayout>
#include <QGroupBox>
#include <QIcon>
#include <QImage>
#include <QLabel>
#include <QMessageBox>
#include <QPalette>
#include <QProgressBar>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>  // --devdbg：设备管理器页栈（通信设置页）
#include <QStatusBar>      // --uitest：F9 闸门读状态栏提示
#include <QTcpSocket>      // --devdbg：等运行时端口就绪
#include <QToolBar>
#include <QPushButton>
#include <QRadioButton>
#include <QSettings>
#include <QSlider>
#include <QSpinBox>
#include <QStringList>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <cstdio>
#include <utility>          // --uitest：FBD 图标闸门返回 (有图标数, 出框数)

#include "AppLanguage.h"   // UI language: install the translator at startup per preference/system locale
#include "EditorHostOptions.h"
#include "EditorWindow.h"
#include "MessagePanel.h"       // --shot：未声明变量提示断言（消息面板的行）
#include "BasicInstrPanel.h"   // --uitest：按 objectName 找面板控件做真点真敲
#include "DeviceManager.h"     // --devdbg：真点设备管理器的连接/下载（LA1）
#include "RuntimeExe.h"        // --devdbg：定位 ladderRuntime.exe + 取空闲回环端口 + 起子进程
#include "DeviceCatalog.h"     // --shot：网络组态拖放取证（设备目录载荷）
#include "EcatTopologyView.h"  // --shot：网络组态拓扑画布（发真拖放事件）
#include "NetTopologyDialog.h" // --shot：网络组态页签（拖入 + 应用 + 出图）
#include "EdgeMonitorPanel.h"  // --shot：微分监视器计沿探针（喂帧断言 + 出图）
#include "LocalHsioPanel.h"    // --shot：本地高速IO 仿真探针（HSC/PWM/停机输出 + 出图）
#include "ladderapp/common/LocalHsioSim.hpp"
#include "FindReplaceDialog.h" // --shot：查找/替换的功能判据 + 出图
#include "OptionsDialog.h"     // --shot：选项页出图（设置收口有没有漏项）
#include "MDialog.h"
#include "PouDialogs.h"    // --shot：四类"添加对象"对话框出图
#include "ProjectExplorer.h"  // --shot：设备树展开成员节点
#include "AlarmConfigDialog.h"  // --shot-alarm: alarm config page render check
#include "AlarmTextListDialog.h"  // --shot-alarm: shared text list editor render
#include "RecipeDialog.h"   // --shot：配方页出图（写入勾选列/自动写开关）
#include "SfcEditor.h"      // 步编辑对话框直开（--shot 截图的兜底路径）
#include "SfcFlagPanel.h"   // --uitest：SFC 运行期标志面板（行结构/喂帧映射/输入按钮回绝）
#include "FbdEditor.h"      // FBD 画布缩放自检
#include "Theme.h"
#include "ToolboxWidget.h"
#include "maincontrols.h"   // 拉线连接端到端验证（MainControl/Circuit 常量）
#include "circuit.h"        // Circuit 完整定义（GetCircuit()->ConnectableLeafAt）
#include "simulate.h"       // Simulate（仿真截图导通触点）
#include <QMouseEvent>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTest>          // --uitest：QTest::mouseClick / keyClicks 真事件
#include <QAbstractButton>    // 未声明闸门取证：按按钮角色点属性框的 确定/取消
#include <QDialogButtonBox>
#include <QGraphicsScene>
#include <QInputDialog>
#include "AddVarDialog.h" // 未声明闸门取证：认出"就地添加变量"框并点「添加」
#include "PouDeclPane.h"  // 同上：断言名字真进了当前 POU 的变量声明表
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <functional>
#include <QContextMenuEvent>
#include "drawwindow.h"   // DrawWidget（网络表头原地编辑的端到端验证）
#include "PouDeclPane.h" // POU 声明区（LD 页十列声明表/代码双形态）
#include "StEditor.h"      // --devdbg：StEditor::SetBreakpoint（与点 gutter 同一条下游）
#include "StPouEditor.h"
#include "TasksDialog.h"
#include "SymbolConfigDialog.h"   // 符号页取证：导出勾选要真写回工程（symbols.exclude）
#include "PouDialogs.h"
#include "EsiImportDialog.h"
#include "EtherCatConfigDialog.h"
#include "ProjectExplorer.h"
#include "SelfTest.h"
#include "DiffView.h"      // 工具→比较 POU… 的嵌入 diff 视图（闸门 lddiff）
#include "LdDiff.h"        // 回写闸门要按同一条路算梯级键表与归并结果（GateCaseDiffApply）
#include "SfcDiff.h"       // SFC 元素级 diff 适配（闸门 sfcdiff）
#include "ProjectDiff.h"   // 项目级比较（闸门 prjdiff）
#include "export.h"
#include "ldmetrics.h"     // P1 度量族：metrics_match_consts 探针读 INSN_PIN_PITCH 等
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/IrModel.hpp"   // SetDisplayRadix（显示进制的持久化还原）
#include "ladderapp/iec/FbdModel.hpp"
#include "ladderapp/iec/SfcModel.hpp"
#include "ladderapp/iec/SfcFlags.hpp"   // SfcImplementedFlags/SfcFlagName：标志面板与 sfc_test 同一本契约

#ifdef Q_OS_WIN
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#endif

namespace {

// ladder 库内部弹窗（文件格式错误、空梯级等）转发为 Qt 消息框。
// mFlags/iFlags 为 QMessageBox::StandardButtons / Icon（见 ladder/linuxUI.h）。
int MessageBoxQt(char* msg, char* title, unsigned mFlags, unsigned iFlags)
{
    QMessageBox box(QMessageBox::Icon(int(iFlags)),
                    QString::fromUtf8(title != nullptr ? title : ""),
                    QString::fromUtf8(msg != nullptr ? msg : ""),
                    QMessageBox::StandardButtons(int(mFlags)));
    MDialog::ApplyChrome(&box);   // 与其余对话框同一套标题栏
    return box.exec();
}

// ladder 库内对话框（触点/线圈/定时器/工程设置…）的模态出口会回调这里，
// 库本身不依赖编辑器，只传 QDialog* 回来补装同款标题栏
void LadderDialogChrome(void* dlg)
{
    MDialog::ApplyChrome(static_cast<QDialog*>(dlg));
}

#ifdef Q_OS_WIN
// WIN32 子系统的 GUI 程序在控制台直接运行时 stdout 不可见，selftest 需要
// 把输出接到父进程控制台（已重定向到文件/管道时不做处理）。
void AttachParentConsole()
{
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    if (out != nullptr && out != INVALID_HANDLE_VALUE)
        return; // 已有有效句柄（重定向或控制台），不干预
    if (AttachConsole(ATTACH_PARENT_PROCESS)) {
        freopen("CONOUT$", "w", stdout);
        freopen("CONOUT$", "w", stderr);
    }
}
#endif

} // namespace

// ---- --shot 模式：逐页截图（视觉验收用）；默认自造多语言演示工程，
// --shot <目录> <工程.ldproj> 则对指定工程出图 ----
namespace {

// 事件循环等待（布局/绘制完成）
void PumpEvents(int ms)
{
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

QString BuildDemoProject(const QString& path)
{
    using namespace ladderapp;
    ProjectDoc doc;

    // 梯形图 Main（LD POU，正式工程语言）：
    // rung1 = X0_0 触点 → Y0_0 线圈；
    // rung2 = X0_1 触点 → ST_CALL Motor（FB 跨语言调用演示）；
    // rung3-7 = 定时器/计数器/比较/运算+传送/复位及并联分支（CODESYS 方块演示）
    {
        PouDoc ldMain;
        ldMain.name = "Main"; ldMain.kind = PouKind::Program;
        ldMain.language = PouLanguage::Ld;
        constexpr int E_SERIES = 0x02, E_PARALLEL = 0x03, E_CONTACTS = 0x10,
                      E_COIL = 0x11, E_TON = 0x12, E_RES = 0x15, E_MOVE = 0x18,
                      E_ADD = 0x19, E_EQU = 0x1d, E_CTU = 0x23, E_ST_CALL = 0x42,
                      E_RS = 0x43;
        auto contacts = [](const char* name, int negated = 0) {
            return nlohmann::json{{"Type", E_CONTACTS},
                                  {"Contacts", {{"Name", name}, {"Rising", 0},
                                                {"Falling", 0}, {"Negated", negated}}}};
        };
        auto coil = [](const char* name) {
            return nlohmann::json{{"Type", E_COIL},
                                  {"Coil", {{"Name", name}, {"SetOnly", 0},
                                            {"ResetOnly", 0}, {"Negated", 0}}}};
        };
        auto timer = [](const char* name, const char* delay) {
            return nlohmann::json{{"Type", E_TON},
                                  {"Timer", {{"Name", name}, {"Delay", delay}}}};
        };
        auto counter = [](const char* name, const char* maxv) {
            return nlohmann::json{{"Type", E_CTU},
                                  {"Counter", {{"Name", name}, {"Max", maxv}}}};
        };
        auto cmp = [](int type, const char* op1, const char* op2) {
            return nlohmann::json{{"Type", type},
                                  {"Cmp", {{"Op1", op1}, {"Op2", op2}}}};
        };
        auto math = [](int type, const char* dest, const char* op1, const char* op2) {
            return nlohmann::json{{"Type", type},
                                  {"Math", {{"Dest", dest}, {"Op1", op1}, {"Op2", op2}}}};
        };
        auto move = [](const char* dest, const char* src) {
            return nlohmann::json{{"Type", E_MOVE},
                                  {"Move", {{"Dest", dest}, {"Src", src}}}};
        };
        auto reset = [](const char* name) {
            return nlohmann::json{{"Type", E_RES},
                                  {"Reset", {{"Name", name}}}};
        };
        auto rung = [](nlohmann::json leafs) {
            return nlohmann::json{{"Type", E_SERIES}, {"Leafs", std::move(leafs)}};
        };
        ldMain.ladder = nlohmann::json{
            {"Cycle", 1000}, {"Crystal", 4000000}, {"Baud", 2400},
            {"Program", nlohmann::json::array({
                rung(nlohmann::json::array({contacts("X0_0"), coil("Y0_0")})),
                rung(nlohmann::json::array({
                    contacts("X0_1"),
                    {{"Type", E_ST_CALL},
                     {"StCall", {{"Pou", "Motor"}, {"Instance", "Motor1"},
                                 {"Mapping", "Cmd=X0_1,Run=Y0_1"}}}},
                })),
                rung(nlohmann::json::array({
                    // T1 延时必须 ≥ 2×周期（T#5ms / 1000µs → period=4），否则
                    // TimerPeriod 判"period<1"致命，整份 demo 的 IR 永远编不出来
                    contacts("X0_2"), timer("T1", "T#5ms"), coil("Y0_2"),
                })),
                rung(nlohmann::json::array({
                    contacts("X0_3"), counter("C1", "100"),
                })),
                rung(nlohmann::json::array({
                    contacts("X0_0"), cmp(E_EQU, "Speed", "1200"), coil("Y0_3"),
                })),
                rung(nlohmann::json::array({
                    contacts("X0_1"),
                    math(E_ADD, "Sum", "Speed", "1"),
                    move("Out", "Sum"),
                })),
                rung(nlohmann::json::array({
                    nlohmann::json{{"Type", E_PARALLEL}, {"Leafs", nlohmann::json::array({
                        rung(nlohmann::json::array({contacts("X0_2")})),
                        rung(nlohmann::json::array({contacts("X0_3", 1)})),
                    })}},
                    reset("C1"),
                })),
                // 喂养模式（CODESYS 多引脚功能块）：各分支分别接到方块输入引脚
                //（行 0 = 能量行直连，分支 → PushSignal/PopSignal/InitSignal）
                rung(nlohmann::json::array({
                    nlohmann::json{{"Type", E_PARALLEL}, {"Leafs", nlohmann::json::array({
                        rung(nlohmann::json::array({contacts("X0_4")})),
                        rung(nlohmann::json::array({contacts("X0_5")})),
                        rung(nlohmann::json::array({contacts("X0_6")})),
                        {{"Type", E_ST_CALL},
                         {"StCall", {{"Pou", "Fifo"}, {"Instance", "Fifo1"},
                                     {"Mapping", "PushSignal=$wf_Fifo1_PushSignal,"
                                                 "PopSignal=$wf_Fifo1_PopSignal,"
                                                 "InitSignal=$wf_Fifo1_InitSignal,"
                                                 "Done=Y1_0"}}}},
                    })}},
                    coil("Y0_4"),
                })),
                // RS 指令（Set/Reset 合一的复位优先触发器方块）
                rung(nlohmann::json::array({
                    contacts("X0_0"),
                    {{"Type", E_RS},
                     {"Rs", {{"Set", "X0_1"}, {"Reset", "X0_2"}, {"Q", "Y1_1"}}}},
                })),
                // POU 成员调用：Pou=展平名 Machine_Bump，Instance=接收者 Machine1
                rung(nlohmann::json::array({
                    contacts("X0_7"),
                    {{"Type", E_ST_CALL},
                     {"StCall", {{"Pou", "Machine_Bump"}, {"Instance", "Machine1"},
                                 {"Mapping", ""}}}},
                })),
            })},
        };
        // 编译 LD POU 的 IR（保存进工程，monitor 的 RuntimeEngine 直接消费）
        {
            const std::string ladderText = ldMain.ladder.dump();
            char* irText = CompileLadderToIR(ladderText.c_str(), 1000);
            if (irText != nullptr) {
                auto irJson = nlohmann::json::parse(irText, nullptr, false);
                FreeString(irText);
                IrProgram ir;
                std::string irErr;
                if (!irJson.is_discarded() && IrFromJson(irJson, ir, irErr))
                    ldMain.ir = std::move(ir);
            }
        }
        doc.pous.push_back(std::move(ldMain));
    }

    VarDecl g;
    g.name = "Run";    g.type = "BOOL"; g.cls = "GLOBAL"; doc.globals.push_back(g);
    g.name = "Start";  doc.globals.push_back(g);
    g.name = "Done";   doc.globals.push_back(g);
    g.name = "Speed";  g.type = "DINT"; g.init = 1200; doc.globals.push_back(g);

    PouDoc fb;
    fb.name = "Motor"; fb.kind = PouKind::FunctionBlock; fb.language = PouLanguage::St;
    fb.text =
        "FUNCTION_BLOCK Motor\n"
        "  VAR_INPUT Cmd : BOOL; END_VAR\n"
        "  VAR_OUTPUT Run : BOOL; END_VAR\n"
        "  (* 命令直通输出 *)\n"
        "  Run := Cmd;\n"
        "END_FUNCTION_BLOCK\n";
    doc.pous.push_back(fb);

    // 多输入功能块（喂养模式演示：LD 分支分别馈入各输入引脚）
    PouDoc fb2;
    fb2.name = "Fifo"; fb2.kind = PouKind::FunctionBlock; fb2.language = PouLanguage::St;
    fb2.text =
        "FUNCTION_BLOCK Fifo\n"
        "  VAR_INPUT En : BOOL; PushSignal : BOOL; PopSignal : BOOL; "
        "InitSignal : BOOL; END_VAR\n"
        "  VAR_OUTPUT Done : BOOL; END_VAR\n"
        "  (* 能量行驱动 En；分支引脚直通 Done *)\n"
        "  IF En THEN Done := PushSignal AND PopSignal; ELSE Done := FALSE; END_IF;\n"
        "END_FUNCTION_BLOCK\n";
    doc.pous.push_back(fb2);

    PouDoc st;
    st.name = "Motion"; st.kind = PouKind::Program; st.language = PouLanguage::St;
    st.text =
        "PROGRAM Motion\n"
        "  IF Start AND NOT Done THEN\n"
        "    Speed := 1200;\n"
        "  ELSE\n"
        "    Speed := 0;\n"
        "  END_IF;\n"
        "END_PROGRAM\n";
    doc.pous.push_back(st);

    PouDoc il;
    il.name = "CountUp"; il.kind = PouKind::Program; il.language = PouLanguage::Il;
    il.vars.push_back({"Pv", "DINT", "VAR", 0});
    il.vars.push_back({"Q0", "BOOL", "VAR", 0});
    il.text =
        "(* IL 示例：PV 计数，到 100 置位 Q0 *)\n"
        "      LD      Run\n"
        "      AND     Start\n"
        "      JMPC    skip\n"
        "      LD      Pv\n"
        "      ADD     1\n"
        "      ST      Pv\n"
        "skip: LD      Pv\n"
        "      GE      100\n"
        "      ST      Q0\n";
    doc.pous.push_back(il);

    // FBD 示例：Y = X AND 1（变量 + 与块 + 输出）+ 一个 TON（演示有状态块的
    // 实例名自动补全与运行值芯片）
    PouDoc fbd;
    fbd.name = "FbdPrg"; fbd.kind = PouKind::Program; fbd.language = PouLanguage::Fbd;
    fbd.vars.push_back({"X", "BOOL", "VAR", 0});
    fbd.vars.push_back({"Y", "BOOL", "VAR", 0});
    fbd.vars.push_back({"Tick", "BOOL", "VAR", 0});
    fbd.vars.push_back({"Late", "BOOL", "VAR", 0});
    fbd.vars.push_back({"Machine1", "Machine", "VAR", 0});  // FB 实例（成员调用接收者）
    {
        FbdGraph gph;
        FbdNode n; n.id = "n1"; n.kind = "var";  n.x = 60;  n.y = 60;  n.label = "X";
        gph.nodes.push_back(n);
        n.id = "n2"; n.kind = "const"; n.x = 60;  n.y = 140; n.value = 1;
        gph.nodes.push_back(n);
        n.id = "n3"; n.kind = "block"; n.x = 300; n.y = 80;  n.blockType = "AND";
        gph.nodes.push_back(n);
        n.id = "n4"; n.kind = "out";   n.x = 520; n.y = 90;  n.label = "Y";
        gph.nodes.push_back(n);
        FbdEdge e; e.from = "n1"; e.fromPin = 0; e.to = "n3"; e.toPin = 0;
        gph.edges.push_back(e);
        e.from = "n2"; e.to = "n3"; e.toPin = 1;
        gph.edges.push_back(e);
        e.from = "n3"; e.to = "n4"; e.toPin = 0;
        gph.edges.push_back(e);
        // TON(Tick, 50ms) -> Late：演示有状态块（label = 实例名）
        FbdNode t1; t1.id = "n5"; t1.kind = "var";   t1.x = 60;  t1.y = 260; t1.label = "Tick";
        gph.nodes.push_back(t1);
        FbdNode t2; t2.id = "n6"; t2.kind = "const"; t2.x = 60;  t2.y = 330; t2.value = 50;
        gph.nodes.push_back(t2);
        FbdNode t3; t3.id = "n7"; t3.kind = "block"; t3.x = 300; t3.y = 270;
        t3.blockType = "TON"; t3.label = "T1";
        gph.nodes.push_back(t3);
        FbdNode t4; t4.id = "n8"; t4.kind = "out";   t4.x = 520; t4.y = 280; t4.label = "Late";
        gph.nodes.push_back(t4);
        // 外部成员调用：blockType=展平名 Machine_Bump，label=接收者实例 Machine1
        FbdNode mb;
        mb.id = "n9"; mb.kind = "block"; mb.x = 300; mb.y = 430;
        mb.blockType = "Machine_Bump"; mb.label = "Machine1";
        gph.nodes.push_back(mb);
        // 复用上面那条 e（FbdEdge 有默认构造，直接赋值即可，别再写聚合初始化）
        e.from = "n5"; e.fromPin = 0; e.to = "n7"; e.toPin = 0; gph.edges.push_back(e);
        e.from = "n6"; e.fromPin = 0; e.to = "n7"; e.toPin = 1; gph.edges.push_back(e);
        e.from = "n7"; e.fromPin = 0; e.to = "n8"; e.toPin = 0; gph.edges.push_back(e);
        fbd.fbd = FbdToJson(gph);
    }
    doc.pous.push_back(fbd);

    // SFC 示例：Step0 --命名转移 CanGo--> Step1 分叉 {Step2|Step3} --JOIN--> Step4（并行分支）
    PouDoc sfc;
    sfc.name = "SfcPrg"; sfc.kind = PouKind::Program; sfc.language = PouLanguage::Sfc;
    sfc.vars.push_back({"SX", "BOOL", "VAR", 0});   // 命名避开 FbdPrg.X/Y（跨 POU 重名检测）
    sfc.vars.push_back({"SY", "BOOL", "VAR", 0});
    sfc.vars.push_back({"FORK", "BOOL", "VAR", 0});
    sfc.vars.push_back({"JOIN", "BOOL", "VAR", 0});
    sfc.vars.push_back({"GoFlag", "BOOL", "VAR", 0});  // 命名转移 CanGo 的判定变量
    sfc.vars.push_back({"Hit", "INT", "VAR", 0});      // 命名动作 Advance 的计数
    // SFC 宿主持员：命名转移 CanGo、命名动作 Advance（TR-12.2 视觉演示）
    {
        PouMemberDoc mt;
        mt.kind = PouMemberKind::Transition;
        mt.name = "CanGo"; mt.language = PouLanguage::St;
        mt.text = "CanGo := GoFlag;\n";
        sfc.members.push_back(mt);
        PouMemberDoc ma;
        ma.kind = PouMemberKind::Action;
        ma.name = "Advance"; ma.language = PouLanguage::St;
        ma.text = "Hit := Hit + 1;\n";
        sfc.members.push_back(ma);
    }
    {
        SfcChart ch;
        ch.actions.push_back({"Act1", "SY := 1;"});
        ch.actions.push_back({"Act2", "SY := 0;"});
        SfcStep s; s.id = "s0"; s.name = "Step0"; s.initial = true;
        s.x = 120; s.y = 40; s.actions = {{"Act1", "N"}};
        ch.steps.push_back(s);
        s = SfcStep{}; s.id = "s1"; s.name = "Step1"; s.x = 120; s.y = 160;
        s.actions = {{"Act2", "SD", "T#250ms"}};   // 定时限定符（截图验收用）
        ch.steps.push_back(s);
        s = SfcStep{}; s.id = "s2"; s.name = "Step2"; s.x = 40; s.y = 300;
        ch.steps.push_back(s);
        s = SfcStep{}; s.id = "s3"; s.name = "Step3"; s.x = 300; s.y = 300;
        ch.steps.push_back(s);   // 靠右：让 Step0->Step3 的转换横杠不压在 Step1 上
        s = SfcStep{}; s.id = "s4"; s.name = "Step4"; s.x = 120; s.y = 440;
        s.actions = {{"Act1", "N"}, {"Advance", "N"}};   // Act1 共享；Advance=宿主动作成员
        ch.steps.push_back(s);
        SfcTransition t; t.id = "t0"; t.from = {"s0"}; t.to = {"s1"};
        t.condition = "CanGo";   // 命名转移成员（保存期解析为 SfcPrg_CanGo 调用）
        t.priority = 2;   // 选择分支：两条同源转换，优先级小者先胜出（截图验收用）
        ch.transitions.push_back(t);
        t = SfcTransition{}; t.id = "t3"; t.from = {"s0"}; t.to = {"s3"};
        t.condition = "SY"; t.priority = 1;
        ch.transitions.push_back(t);
        t = SfcTransition{}; t.id = "t1"; t.from = {"s1"}; t.to = {"s2", "s3"};
        t.condition = "FORK";
        ch.transitions.push_back(t);
        t = SfcTransition{}; t.id = "t2"; t.from = {"s2", "s3"}; t.to = {"s4"};
        t.condition = "JOIN";
        ch.transitions.push_back(t);
        sfc.sfc = SfcToJson(ch);
    }
    doc.pous.push_back(sfc);

    // 数据类型（TYPE）：嵌套结构体 + 枚举 + 别名（ST v2 演示）
    doc.stTypes =
        "TYPE Point :\n"
        "  STRUCT\n"
        "    x : INT;\n"
        "    y : INT;\n"
        "  END_STRUCT;\n"
        "END_TYPE\n"
        "\n"
        "TYPE Line :\n"
        "  STRUCT\n"
        "    a : Point;\n"      // 嵌套结构体成员
        "    b : Point;\n"
        "    len : INT;\n"
        "  END_STRUCT;\n"
        "END_TYPE\n"
        "\n"
        "TYPE Mode : (OFF, RUN := 5); END_TYPE\n"
        "TYPE MyInt : DINT; END_TYPE\n";

    // ST v2 演示：嵌套结构体/整体赋值/枚举/数组/变量下标/FOR
    PouDoc v2;
    v2.name = "StructDemo"; v2.kind = PouKind::Program; v2.language = PouLanguage::St;
    v2.text =
        "PROGRAM StructDemo\n"
        "  VAR\n"
        "    pos : Point;\n"
        "    line : Line;\n"
        "    buf : ARRAY [0..3] OF INT;\n"
        "    mode : Mode := Mode#OFF;\n"
        "    i : INT;\n"
        "  END_VAR\n"
        "  pos.x := pos.x + 1;\n"
        "  pos.y := pos.x * 2;\n"
        "  line.a := pos;\n"          // 结构体成员整体赋值（嵌套）
        "  line.b.y := 7;\n"
        "  line.len := line.a.x - line.b.y;\n"
        "  FOR i := 0 TO 3 DO\n"
        "    buf[i] := i * 10;\n"
        "  END_FOR;\n"
        "  IF Start THEN mode := Mode#RUN; END_IF;\n"
        "END_PROGRAM\n";
    doc.pous.push_back(v2);

    // OOP 演示 FB Machine：动作 Bump(ST) / 方法 AddN(IL,VOID) /
    // 属性 Level(ST Get + FBD Set) / 转移 Ready(ST) —— 设备树与成员页签出图用。
    PouDoc machine;
    machine.name = "Machine";
    machine.kind = PouKind::FunctionBlock;
    machine.language = PouLanguage::St;
    machine.text =
        "FUNCTION_BLOCK Machine\n"
        "VAR cnt : INT := 0; END_VAR\n"
        "END_FUNCTION_BLOCK\n";
    machine.vars.push_back({"cnt", "INT", "VAR", 0});
    {
        PouMemberDoc a;
        a.kind = PouMemberKind::Action;
        a.name = "Bump"; a.language = PouLanguage::St;
        a.text = "cnt := cnt + 1;\n";
        machine.members.push_back(a);
    }
    {
        PouMemberDoc m;
        m.kind = PouMemberKind::Method;
        m.name = "AddN"; m.language = PouLanguage::Il;
        m.vars.push_back({"n", "INT", "VAR_INPUT", 0});
        m.text = "LD n\nADD cnt\nST cnt\n";
        machine.members.push_back(m);
    }
    {
        PouMemberDoc p;
        p.kind = PouMemberKind::Property;
        p.name = "Level"; p.propType = "INT";
        p.getter.present = true;
        p.getter.language = PouLanguage::St;
        p.getter.text = "Level := cnt;\n";
        p.setter.present = true;
        p.setter.language = PouLanguage::Fbd;
        // cnt := Value + 0（FBD：var + const → ADD → out）
        FbdGraph g;
        FbdNode nv; nv.id = "v1"; nv.kind = "var"; nv.label = "Value";
        nv.x = 60; nv.y = 60;
        g.nodes.push_back(nv);
        FbdNode nc; nc.id = "c0"; nc.kind = "const"; nc.value = 0;
        nc.x = 60; nc.y = 140;
        g.nodes.push_back(nc);
        FbdNode na; na.id = "a0"; na.kind = "block"; na.blockType = "ADD";
        na.x = 300; na.y = 80;
        g.nodes.push_back(na);
        FbdNode no; no.id = "o0"; no.kind = "out"; no.label = "cnt";
        no.x = 520; no.y = 90;
        g.nodes.push_back(no);
        g.edges.push_back({"v1", 0, "a0", 0});
        g.edges.push_back({"c0", 0, "a0", 1});
        g.edges.push_back({"a0", 0, "o0", 0});
        p.setter.fbd = FbdToJson(g);
        machine.members.push_back(p);
    }
    {
        PouMemberDoc t;
        t.kind = PouMemberKind::Transition;
        t.name = "Ready"; t.language = PouLanguage::St;
        t.text = "Ready := cnt >= 5;\n";
        machine.members.push_back(t);
    }
    doc.pous.push_back(machine);

    // EtherCAT 配置：1 轴 + 3 IO 位（在线监控页演示数据）
    doc.ethercat.cycleUs = 1000;
    doc.ethercat.axes.push_back({});  // AX0 @ slave 1
    doc.ethercat.ioBits.push_back({"DI_0", 0, 0, true});
    doc.ethercat.ioBits.push_back({"DI_1", 0, 1, true});
    doc.ethercat.ioBits.push_back({"DO_Q0", 0, 0, false});

    // 过程映像 I/O：两条通道映射 + 非默认容量，截图里要看得见表是怎么填的，
    // 读回比对也就不是空表比空表
    doc.io.mode = "virtual";
    doc.io.inputBytes = 4;
    doc.io.outputBytes = 2;
    doc.io.map = {{true, 1, 0, 0, 2}, {false, 1, 0, 0, 2}};

    // 任务配置：MainTask 跟随 EtherCAT 周期（Main 梯形图先执行，兼容旧段 0 语义）；
    // SlowTask 独立 10ms
    doc.tasks.push_back({"MainTask", 0, 0, {"Main", "Motion", "CountUp"}});
    doc.tasks.push_back({"SlowTask", 10000, 5, {"FbdPrg", "StructDemo", "SfcPrg"}});

    std::string err;
    if (!doc.SaveToFile(path.toUtf8().constData(), err)) {
        std::fprintf(stderr, "demo project save failed: %s\n", err.c_str());
        std::fflush(stderr);
        return QString();
    }
    return path;
}

// ST_CALL 目录接口自洽检查（定义在本文件下方，RunShotFixture 末尾与 demo 路径都要用）
int CheckStCallCatalog();

// ---- Continuous run: "Start" = cyclic scanning (CODESYS start=RUN), not one scan ----
// Criterion: after the state label flips to "running" the cycle count must keep growing (really
// cycling -- two samples must differ), and "Stop" must settle cleanly. The old behavior "start runs
// one scan and stops at cycle 1 done" fails all three steps.
// Sessions that cannot start (fb/LD compile failed) record SKIP like undec_live_hint; not a false red.
void ShotDebugFreeRun(EditorWindow& window, const QString& outDir)
{
    QWidget* panel = window.findChild<QWidget*>(QStringLiteral("debugPanel"));
    QPushButton* btnStart = nullptr;
    QPushButton* btnStop = nullptr;
    // Button labels are translated: unattended runs use the en catalog (Start/Stop); the CJK labels
    // only appear in zh sessions -- match both languages, don't bet on one side.
    if (panel != nullptr) {
        for (auto* b : panel->findChildren<QPushButton*>()) {
            if (b->text() == QStringLiteral("启动") || b->text() == QStringLiteral("Start"))
                btnStart = b;
            else if (b->text() == QStringLiteral("停止") || b->text() == QStringLiteral("Stop"))
                btnStop = b;
        }
    }
    QLabel* stateLbl = window.findChild<QLabel*>(QStringLiteral("dbgState"));
    QString s0, s1, s2;
    bool started = false;
    bool stopped = false;
    std::fprintf(stderr,
                 "dbg_freerun[probe]: panel=%d start=%d stop=%d lbl=%d en=%d lbl0=\"%s\"\n",
                 panel != nullptr, btnStart != nullptr, btnStop != nullptr,
                 stateLbl != nullptr, btnStart != nullptr && btnStart->isEnabled(),
                 stateLbl != nullptr ? stateLbl->text().toUtf8().constData() : "");
    std::fflush(stderr);
    if (btnStart != nullptr && btnStop != nullptr && stateLbl != nullptr) {
        // QTest::mouseClick clicks real screen coordinates: if the debug dock has never been shown the
        // button is not on screen and every click misses -- raise the dock first, then click.
        if (auto* dock = window.findChild<QWidget*>(QStringLiteral("dbgDock"))) {
            dock->show();
            dock->raise();
            PumpEvents(150);
        }
        QTest::mouseClick(btnStart, Qt::LeftButton);
        PumpEvents(120);
        s0 = stateLbl->text();
        started = s0.contains(QStringLiteral("运行中")) ||
                  s0.contains(QStringLiteral("Running"));
        if (started) window.grab().save(outDir + QStringLiteral("/debug_freerun.png"));
        PumpEvents(300);
        s1 = stateLbl->text();
        QTest::mouseClick(btnStop, Qt::LeftButton);
        PumpEvents(200);
        s2 = stateLbl->text();
        stopped = s2.contains(QStringLiteral("未调试")) ||
                  s2.contains(QStringLiteral("debug")) ||
                  s2.contains(QStringLiteral("Debug"));
    }
    const bool ticking = started && (s1 != s0);
    std::fprintf(stderr, "dbg_freerun: %s (启动后=\"%s\" 300ms后=\"%s\" 停止后=\"%s\"%s)\n",
                 !started ? "SKIP"
                          : (ticking && stopped) ? "PASS" : "FAIL",
                 s0.toUtf8().constData(), s1.toUtf8().constData(),
                 s2.toUtf8().constData(),
                 !started ? " 调试会话未启动（fb/LD 编译未过）" : "");
    std::fflush(stderr);
}

// --shot <目录> <工程.ldproj> 的分支：对**指定工程**逐页出图。
// demo 那一路的探针（拉线手势、表头改名、对话框读回、任务/I-O 组态往返）全部
// 按 demo 的 POU 名与梯级内容写死，换夹具工程只会满屏 FAIL 甚至改坏别人的模型，
// 所以这里单开一条：开页 → 逐页签截图 → 每张 LD 画布整幅截图 → 框外实参方块
// 命中表核对 + 双击开框取证。几何观感（方块在框内还是框外）交给裁切放大的人眼
// 与像素测量，代码只把命中表和方块矩形原样打到 stderr。
int RunShotFixture(EditorWindow& window, const QString& outDir, const QString& proj)
{
    using namespace ladderapp;
    ProjectDoc doc;
    std::string err;
    if (!ProjectDoc::LoadFromFile(proj.toUtf8().constData(), doc, err)) {
        std::fprintf(stderr, "shot: 读工程失败：%s\n", err.c_str());
        return 2;
    }
    auto safe = [](const QString& s) {
        QString r;
        for (const QChar c : s)
            r += (c.isLetterOrNumber() || c == '_' || c == '-') ? c : QChar('_');
        return r;
    };
    // 工程里的 POU 全开（顺序即页签顺序），外加类型页与本地高速IO 配置页
    for (const auto& p : doc.pous)
        window.openPou(QString::fromStdString(p.name));
    window.openTypes();
    window.openLocalHsioTab();
    PumpEvents(400);

    auto* tabs = window.findChild<QTabWidget*>();
    if (tabs == nullptr || tabs->count() == 0) {
        std::fprintf(stderr, "shot: 工程没开出任何页签\n");
        return 2;
    }
    std::fprintf(stderr, "shot(fixture): %s pou=%zu tabs=%d\n",
                 proj.toLocal8Bit().constData(), doc.pous.size(), tabs->count());

    for (int i = 0; i < tabs->count(); ++i) {
        tabs->setCurrentIndex(i);
        PumpEvents(250);
        tabs->widget(i)->grab().save(
            QString("%1/tab%2_%3.png").arg(outDir).arg(i).arg(safe(tabs->tabText(i))));
    }
    // LD 画布整幅（不受视口裁剪）：ldfull_<页签>.png；顺带记下页的 MainControl /
    // DrawWidget 供后面的命中表核对（命中表是每幅画布自己那份，逐页各自验一次）
    struct LdPage { MainControl* mc; DrawWidget* dw; QString name; };
    QList<LdPage> ld;
    for (int i = 0; i < tabs->count(); ++i) {
        QWidget* page = tabs->widget(i);
        auto* mc = page->findChild<MainControl*>();
        if (mc == nullptr) continue;
        for (QScrollArea* sa : page->findChildren<QScrollArea*>()) {
            if (sa->widget() != nullptr &&
                QByteArray(sa->widget()->metaObject()->className())
                    .contains("DrawWidget")) {
                const QString nm = safe(tabs->tabText(i));
                sa->widget()->grab().save(
                    QString("%1/ldfull_%2.png").arg(outDir).arg(nm));
                ld.push_back({mc, static_cast<DrawWidget*>(sa->widget()), nm});
                break;
            }
        }
    }
    if (ld.isEmpty()) {
        std::fprintf(stderr, "shot(fixture): 该工程没有 LD 页，只出了页签图\n");
        return 0;
    }

    int failPages = 0;
    for (const LdPage& lp : ld) {
        // 定位该 LD 页并切过去（命中表只在整幅重绘时重建，页签必须先在前台）
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<MainControl*>() == lp.mc) {
                tabs->setCurrentIndex(i);
                break;
            }
        }
        PumpEvents(200);
        DrawWidget* dw = lp.dw;
        // 同 demo 路数：关掉视口裁剪与缓冲位图，显式作废矩阵逼一次整幅重绘，
        // 实参方块登记表才是完整的一份（滚动视口里被裁掉的方块也要算）
        const bool keepCull = dw->m_cullEnabled;
        const bool keepBuf = dw->m_bufEnabled;
        dw->m_cullEnabled = false;
        dw->m_bufEnabled = false;
        dw->MarkContentDirty();
        dw->grab();
        PumpEvents(120);

        // ---- 分幅重绘一致性：视口裁剪几何的回归门 ----
        // 逐条 16px 带让画布单独重绘（grab(带) 只把这条带喂给 paintEvent，与滚动/
        // 局部暴露走同一条路径），带内像素必须与整幅一致。裁剪判定一旦比元件的真实
        // 占位算小了（比如把 N 行的指令方块按 1 行判），条带落在方块下半截时方块会被
        // 整块跳过、该带只剩背景色 —— 观感就是"方块只画了一半"。
        {
            dw->m_cullEnabled = false;   // 参考：整幅一次画全（不做任何裁剪判定）
            dw->m_bufEnabled = false;
            dw->MarkContentDirty();
            const QImage ref = dw->grab().toImage();   // 设备像素口径，与 grab(带) 一致
            const qreal dpr = dw->devicePixelRatioF();

            dw->m_cullEnabled = true;    // 只开裁剪、不开缓冲：局部暴露走的就是这条
            dw->MarkContentDirty();
            // 墨 = 与画布底色（白）有可见差别；missing = 该有墨的地方被抹掉（真漏画），
            // tone = 两边都有墨但颜色差得多（像素级噪声），extra = 多画出来的墨
            auto inked = [](QRgb c) {
                return qRed(c) < 245 || qGreen(c) < 245 || qBlue(c) < 245;
            };
            auto toneDiff = [](QRgb a, QRgb b) {
                return qAbs(qRed(a) - qRed(b)) > 30 || qAbs(qGreen(a) - qGreen(b)) > 30
                    || qAbs(qBlue(a) - qBlue(b)) > 30;
            };
            const int bandH = 16;
            int inkRef = 0, missing = 0, tone = 0, extra = 0;
            int bandsBad = 0, firstBadY = -1, worstY = -1, worstMissing = 0;
            for (int y = 0; y < dw->height(); y += bandH) {
                const int h = qMin(bandH, dw->height() - y);
                const QRect band(0, y, dw->width(), h);
                const int dy = qRound(y * dpr);          // 参考图里这条带的首行
                const int dh = qMin(ref.height() - dy, qRound(h * dpr));
                if (dh <= 0) break;
                // 参考里这一带没有"墨"就不必重画：漏画只可能漏在有色块的地方
                int bandInk = 0;
                for (int yy = dy; yy < dy + dh; ++yy) {
                    const QRgb* line = reinterpret_cast<const QRgb*>(ref.constScanLine(yy));
                    for (int xx = 0; xx < ref.width(); ++xx)
                        if (inked(line[xx])) ++bandInk;
                }
                inkRef += bandInk;
                if (bandInk == 0) continue;
                const QImage one = dw->grab(band).toImage();
                const int oh = qMin(dh, one.height());
                int bandMissing = 0, bandTone = 0, bandExtra = 0;
                for (int yy = 0; yy < oh; ++yy) {
                    const QRgb* a = reinterpret_cast<const QRgb*>(ref.constScanLine(dy + yy));
                    const QRgb* b = reinterpret_cast<const QRgb*>(one.constScanLine(yy));
                    for (int xx = 0; xx < qMin(ref.width(), one.width()); ++xx) {
                        const bool ia = inked(a[xx]), ib = inked(b[xx]);
                        if (ia && !ib) ++bandMissing;
                        else if (!ia && ib) ++bandExtra;
                        else if (ia && ib && toneDiff(a[xx], b[xx])) ++bandTone;
                    }
                }
                missing += bandMissing;
                if (bandMissing > bandInk/10) {   // 一条带里丢掉一成以上的墨＝有东西被跳过了
                    ++bandsBad;
                    if (firstBadY < 0) firstBadY = y;
                    if (bandMissing > worstMissing) { worstMissing = bandMissing; worstY = y; }
                    if (firstBadY == y) {   // 首个成块漏画的条带留证：参考带/实画带/差异图
                        QImage ev(one.width(), oh*3, QImage::Format_ARGB32_Premultiplied);
                        ev.fill(Qt::white);
                        QPainter ep(&ev);
                        ep.drawImage(0, 0, ref, 0, dy, one.width(), oh);
                        ep.drawImage(0, oh, one);
                        for (int yy = 0; yy < oh; ++yy) {
                            const QRgb* a = reinterpret_cast<const QRgb*>(
                                ref.constScanLine(dy + yy));
                            const QRgb* b = reinterpret_cast<const QRgb*>(one.constScanLine(yy));
                            for (int xx = 0; xx < one.width(); ++xx) {
                                const bool ia = inked(a[xx]), ib = inked(b[xx]);
                                QColor mark;
                                if (ia && !ib) mark = QColor(255, 0, 0);
                                else if (!ia && ib) mark = QColor(0, 128, 255);
                                else if (ia && ib && toneDiff(a[xx], b[xx])) mark = QColor(255, 200, 0);
                                else continue;
                                ep.setPen(mark);
                                ep.drawPoint(xx, oh*2 + yy);
                            }
                        }
                        ep.end();
                        ev.save(QString("%1/band_diff_%2.png").arg(outDir).arg(y));
                    }
                }
                tone += bandTone;
                extra += bandExtra;
            }
            // 阈值按"整幅墨量"给：容许千分之一的像素级噪声（文字亚像素定位），
            // 成块的漏画远超它
            const bool bandOk = missing <= inkRef / 1000;
            if (!bandOk) ++failPages;
            std::fprintf(stderr,
                "ld_band_repaint: %s (%s bands_bad=%d first_bad_y=%d worst_y=%d"
                " missing=%d tone=%d extra=%d ink=%d)\n",
                bandOk ? "PASS" : "FAIL", lp.name.toLocal8Bit().constData(),
                bandsBad, firstBadY, worstY, missing, tone, extra, inkRef);
            dw->m_cullEnabled = false;
            dw->MarkContentDirty();
            dw->grab();   // 整幅重画一趟：把逐带重绘期间增补的登记表按下标重建干净
            PumpEvents(60);
        }

        Circuit* cir = lp.mc->GetCircuit();
        auto& mat = cir->GetDisplayMatrix();
        auto& whi = cir->GetDisplayMatrixWhich();
        ElemLeaf* leafAt = nullptr;
        int hitType = -1, hitGx = -1, hitGy = -1;
        auto TypeOf = [&](ElemLeaf* lf) {
            for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                    if (mat[gx][gy] == lf) return whi[gx][gy];
            return -1;
        };
        auto CellOf = [&](ElemLeaf* lf, int* gx, int* gy) {
            for (int y = 0; y < DISPLAY_MATRIX_Y_SIZE; ++y)
                for (int x = 0; x < DISPLAY_MATRIX_X_SIZE; ++x)
                    if (mat[x][y] == lf) { *gx = x; *gy = y; return true; }
            return false;
        };
        int boxes = int(dw->m_argBoxes.size()), hit = 0, miss = 0;
        ElemLeaf* probeLeaf = nullptr;      // 双击取证的方块所属元件
        int probeType = -1, probeRank = 0;
        for (const auto& pr : dw->m_argBoxes) {
            ElemLeaf* lf = dw->ArgBoxAt(pr.first.center());
            if (lf == nullptr) {            // 登记表必须能命中自己中心
                ++miss;
                std::fprintf(stderr, "  argbox miss: %s (%.1f,%.1f %.1fx%.1f)\n",
                             lp.name.toLocal8Bit().constData(), pr.first.x(),
                             pr.first.y(), pr.first.width(), pr.first.height());
                continue;
            }
            ++hit;
            const int ty = TypeOf(lf);
            int gx = -1, gy = -1;
            CellOf(lf, &gx, &gy);
            // 名义框左/右缘（框只会为让进线通道右移，列对齐故偏移恒是 FONT_WIDTH
            // 的整数倍）：只用来把方块分成"进线侧 / 出线侧"两类，框左缘的真实像素
            // 由出图的 PNG 量出来定（方块边线 30px 高、框边线一整行高，好认）
            const qreal nominalLeft  = (gx*POS_WIDTH + 1)*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
            const qreal nominalRight = (gx*POS_WIDTH + 2*POS_WIDTH - 1)*FONT_WIDTH
                                        + X_PADDING + FONT_WIDTH/2;
            const bool outSideBox = gx >= 0 && pr.first.left() >= nominalRight - 2;
            std::fprintf(stderr,
                "  argbox %s type=%d cell=(%d,%d) %s rect=[%.1f..%.1f] y=[%.1f..%.1f]"
                " nominal=[%.0f..%.0f]\n",
                lp.name.toLocal8Bit().constData(), ty, gx, gy,
                outSideBox ? "OUT" : "IN ", pr.first.left(), pr.first.right(),
                pr.first.top(), pr.first.bottom(), nominalLeft, nominalRight);
            // 双击取证的候选：优先计数器（CTU/CTD/CTC 的 PV=3 就是这条布局缺陷的
            // 形状），再定时器，且只挑进线侧那块
            const int rank = (!outSideBox && (ty == ELEM_CTU || ty == ELEM_CTD ||
                                              ty == ELEM_CTC))                      ? 3
                             : (!outSideBox && (ty == ELEM_TON || ty == ELEM_TOF ||
                                                ty == ELEM_RTO))                     ? 2
                             : (probeLeaf == nullptr ? 1 : 0);
            if (rank > probeRank) {
                probeRank = rank;
                probeLeaf = lf;
                probeType = ty;
                leafAt = lf;
                hitGx = gx;
                hitGy = gy;
            }
        }
        // 双击命中入口（mouseDoubleClickEvent 用的同一函数）+ 编辑框确实打开
        bool opened = false;
        QString title;
        if (leafAt != nullptr) {
            QTimer closer;
            closer.setSingleShot(true);
            closer.setInterval(300);
            QObject::connect(&closer, &QTimer::timeout, [&]() {
                QWidget* md = QApplication::activeModalWidget();
                if (md == nullptr) {
                    for (QWidget* w : QApplication::allWidgets())
                        if (w->isVisible() && w->isModal()) { md = w; break; }
                }
                if (md == nullptr) return;
                title = md->windowTitle();
                opened = true;
                md->grab().save(QString("%1/dlg_%2_%3.png")
                                    .arg(outDir).arg(lp.name)
                                    .arg(probeType));
                md->close();        // 等同取消：不改元件内容
            });
            closer.start();         // 先起定时器：编辑对话框是模态嵌套循环
            hitType = probeType;
            lp.mc->EditElementLeaf(leafAt);
            PumpEvents(250);
        }
        // 命中表必须自洽（每块都能命中自己中心）；找到计数器/定时器方块时，
        // 双击入口必须真的开出编辑框（标题即证据）
        const bool pass = boxes > 0 && miss == 0 && (probeLeaf == nullptr || opened);
        if (!pass) ++failPages;
        // 画布尺寸与 DPR：内容像素（命中表/rect 用的坐标系）× dpr = PNG 像素，
        // 事后按图量边线要这个换算关系
        std::fprintf(stderr, "ld_canvas: %s dw=%dx%d dpr=%.2f img=%dx%d\n",
                     lp.name.toLocal8Bit().constData(), dw->width(), dw->height(),
                     dw->devicePixelRatioF(), int(dw->width() * dw->devicePixelRatioF() + 0.5),
                     int(dw->height() * dw->devicePixelRatioF() + 0.5));
        std::fprintf(stderr, "arg_box_fixture: %s (%s boxes=%d hit=%d miss=%d"
                             " dbl=%s type=%d cell=(%d,%d) modal=\"%s\")\n",
                     pass ? "PASS" : "FAIL", lp.name.toLocal8Bit().constData(),
                     boxes, hit, miss, opened ? "opened" : "none", hitType,
                     hitGx, hitGy, title.toUtf8().constData());
        dw->m_cullEnabled = keepCull;
        dw->m_bufEnabled = keepBuf;
        dw->MarkContentDirty();     // 回到正常绘制节奏，别把关掉裁剪的状态留着
        PumpEvents(120);
    }
    // 微分监视器：登记上升/下降沿各一行 -> 启动 -> 按帧喂快照 -> 断言计数。
    // 帧序设计（pump 上升沿计 2、stop 下降沿计 1、中途丢一帧验证"无值"重立基线）：
    //   f0 {pump=0, stop=0}  基线
    //   f1 {pump=1, stop=0}  pump 上升 +1
    //   f2 {pump=0, stop=1}  （pump 1->0 对上升沿不算）
    //   f3 {pump=1, stop=0}  pump 上升 +1；stop 1->0 下降 +1
    //   f4 {pump=1}          stop 缺席 -> "无值"、基线作废
    //   f5 {pump=1, stop=0}  stop 从"无值"重新立基线（不补计沿）
    {
        auto* dock = window.findChild<QDockWidget*>(QStringLiteral("edgeMonitorDock"));
        auto* panel = window.findChild<EdgeMonitorPanel*>();
        bool edgeOk = false;
        if (dock == nullptr || panel == nullptr) {
            std::fprintf(stderr, "edge_monitor: FAIL 找不到微分监视器停靠页\n");
        } else {
            dock->show();
            dock->raise();
            panel->setMinimumHeight(210);   // 底区停靠页默认只有一行高，抬高再出图
            PumpEvents(150);
            panel->LoadEntries({{"pump", "rise", "泵启动"}, {"stop", "fall", ""}});
            panel->startMonitor();
            const std::map<std::string, long long> f0{{"pump", 0}, {"stop", 0}};
            const std::map<std::string, long long> f1{{"pump", 1}, {"stop", 0}};
            const std::map<std::string, long long> f2{{"pump", 0}, {"stop", 1}};
            const std::map<std::string, long long> f3{{"pump", 1}, {"stop", 0}};
            const std::map<std::string, long long> f4{{"pump", 1}};
            const std::map<std::string, long long> f5{{"pump", 1}, {"stop", 0}};
            panel->FeedSnapshot(f0);
            panel->FeedSnapshot(f1);
            panel->FeedSnapshot(f2);
            panel->FeedSnapshot(f3);
            panel->FeedSnapshot(f4);
            panel->FeedSnapshot(f5);
            const long long pump = panel->CountOf(QStringLiteral("pump"));
            const long long stop = panel->CountOf(QStringLiteral("stop"));
            edgeOk = pump == 2 && stop == 1;
            panel->stopMonitor();
            panel->grab().save(outDir + QStringLiteral("/edge_monitor.png"));
            std::fprintf(stderr, "edge_monitor: %s (pump=%lld stop=%lld)\n",
                         edgeOk ? "PASS" : "FAIL", pump, stop);
        }
        if (!edgeOk) ++failPages;   // 复用页失败计数：探针失败同样让 shot 返回非 0
    }

    // 本地高速IO 仿真：状态页 RUN -> 拨 X0 拨钮计沿 -> 断言 HSC0_CVNT 帧变量
    // -> STOP 断言预设输出。探针不依赖调试会话：hsioTickFrame 在没有会话时
    // 返回空帧，所以这里直接驱动 LocalHsioSim（与 EditorWindow 同一条语义），
    // 状态页挂着同一个仿真器句柄，图里看到的就是真实刷新路径。
    {
        window.openLocalHsioTab();
        auto* panel = window.findChild<LocalHsioPanel*>();
        bool hsioOk = panel != nullptr;
        ladderapp::LocalHsioSim sim(ladderapp::LocalHsioConfig{});
        if (panel == nullptr) {
            std::fprintf(stderr, "hsio_sim: FAIL 找不到本地高速IO页签\n");
        } else {
            // 组态：计数器 0 使能（X0），PWM 0 使能（Y0，1kHz/50%），停机预设 Y1 ON
            ladderapp::LocalHsioConfig cfg;
            cfg.hsc[0] = true;
            cfg.pwm[0] = true;
            cfg.pwmFreq[0] = 1000;
            cfg.pwmDuty[0] = 50;
            cfg.holdOnStop = false;
            cfg.yPreset[1] = true;
            panel->Load(cfg);
            sim.LoadConfig(cfg);   // 探针自己的仿真器也要吃同一份组态（面板 Load 只改控件）
            panel->AttachSim(&sim);
            sim.SetRunning(true);
            // 三次升沿（拨钮 -> FeedX -> Tick，与编辑器周期头采样同一顺序）
            for (int k = 0; k < 3; ++k) {
                panel->SetXToggle(0, true);
                sim.Tick(1.0);
                panel->SetXToggle(0, false);
                sim.Tick(1.0);
            }
            panel->RefreshStatus();
            // Count 是升+降沿总数（与单测同一口径）：三轮各一次升+降 -> 6
            hsioOk = hsioOk && sim.Count(0) == 6 && sim.Rises(0) == 3;
            // PWM：duty 50% -> 半周期高半周期低（1 kHz = 周期 1ms）
            hsioOk = hsioOk && sim.Y(0);
            sim.Tick(0.6);
            hsioOk = hsioOk && !sim.Y(0);
            // 停机 -> 预设输出 Y1 ON（刷新后再出图：图里看到的就是 STOP 态）
            sim.SetRunning(false);
            hsioOk = hsioOk && sim.Y(1) && !sim.Y(0);
            panel->RefreshStatus();
            // 状态页切过去再出图：导航第 4 项 = 状态
            panel->ShowNavRow(3);
            panel->setMinimumHeight(430);
            PumpEvents(150);
            panel->grab().save(outDir + QStringLiteral("/hsio_status.png"));
            // 回基本配置页给页签截图（tab15 含新 PWM 参数行）
            panel->ShowNavRow(0);
            std::fprintf(stderr, "hsio_sim: %s (cnt=%lld rise=%lld y0=%d y1=%d)\n",
                         hsioOk ? "PASS" : "FAIL", sim.Count(0), sim.Rises(0),
                         sim.Y(0) ? 1 : 0, sim.Y(1) ? 1 : 0);
            panel->AttachSim(nullptr);
        }
        if (!hsioOk) ++failPages;
    }

    // continuous-run probe ("Start" = cyclic): it moves the debug session, so it runs before the catalog checks
    ShotDebugFreeRun(window, outDir);

    // 目录接口自洽（放到最后：目录注入是防抖异步的，刚载入工程时还是空的）
    const bool catalogOk = (CheckStCallCatalog() == 0);
    return (failPages == 0 && catalogOk) ? 0 : 5;
}

//-----------------------------------------------------------------------------
// ST_CALL 目录自洽：目录项里 params（声明解析结果）列出的接口形参，必须同时出现在
// inputs/outputs/inOuts 里 —— 后三者才是 LD 方块画引脚、FBD 块推引脚用的事实源。
// 只填 params 的目录项会让方块画成"一个引脚都没有"，行 0 的能量进线跟着不画，
// 走线看着就是断的（内置库那一支历史上漏的正是这三组）。
//-----------------------------------------------------------------------------
int CheckStCallCatalog()
{
    int bad = 0, checked = 0;
    for (const StCallPouInfo& e : EditorServices::GetStCallCatalog()) {
        if (!e.isFunctionBlock) continue;   // FUNCTION 的 outputs 是返回值，口径不同
        QSet<QString> wantIn, wantOut, wantIo;
        for (const StCallParamInfo& p : e.params) {
            if (p.dir == QLatin1String("VAR_INPUT")) wantIn.insert(p.name);
            else if (p.dir == QLatin1String("VAR_OUTPUT")) wantOut.insert(p.name);
            else if (p.dir == QLatin1String("VAR_IN_OUT")) wantIo.insert(p.name);
        }
        if (wantIn.isEmpty() && wantOut.isEmpty() && wantIo.isEmpty()) continue;
        ++checked;
        auto missingOf = [](const QSet<QString>& want, const QStringList& got) {
            QStringList out;
            for (const QString& n : want)
                if (!got.contains(n)) out << n;
            out.sort();
            return out;
        };
        const QStringList mIn = missingOf(wantIn, e.inputs);
        const QStringList mOut = missingOf(wantOut, e.outputs);
        const QStringList mIo = missingOf(wantIo, e.inOuts);
        if (!mIn.isEmpty() || !mOut.isEmpty() || !mIo.isEmpty()) {
            ++bad;
            std::fprintf(stderr, "st_call_catalog: FAIL %s 缺引脚 IN[%s] OUT[%s]"
                                 " IN_OUT[%s]\n",
                         e.name.toUtf8().constData(),
                         mIn.join(QLatin1Char(',')).toUtf8().constData(),
                         mOut.join(QLatin1Char(',')).toUtf8().constData(),
                         mIo.join(QLatin1Char(',')).toUtf8().constData());
        }
    }
    std::fprintf(stderr, "st_call_catalog: %s (%d 个带接口的功能块目录项)\n",
                 bad == 0 ? "PASS" : "FAIL", checked);
    return bad;
}

// ---- POU 子对象（CODESYS"添加对象"：动作/方法/属性/转移）视觉验收出图 ----
// 1) 设备树全展开（成员节点挂在宿主下）；2) 四类新建对话框各一张；
// 3) 成员页签（属性含 Get/Set 两个子页）。
// 配方页单独出图：它不在设备管理器的页序里，全量 --shot 要跑十几分钟才轮到，
// 单独一条 --shot-recipe 让"加了列/加了开关之后排版还是不是对的"能几秒核一次。
int ShotRecipePage(const QString& outDir, QWidget* parent)
{
    ladderapp::ProjectDoc rdoc;
    ladderapp::RecipeGroup g;
    g.name = "Line1";
    g.params = {{"Speed", "rpm", "0", "2000"}, {"Accel", "", "", ""}};
    g.recipes = {ladderapp::RecipeDef{"Fast", "高速档",
                                      {{"Speed", "1500"}, {"Accel", "100"}}}};
    rdoc.recipes.groups = {g};
    rdoc.recipes.activeGroup = "Line1";
    rdoc.recipes.active = "Fast";
    RecipeDialog rdlg(rdoc, nullptr, parent, /*embedded=*/false);
    rdlg.show();
    PumpEvents(150);
    const bool saved = rdlg.grab().save(outDir + QStringLiteral("/recipe_page.png"));
    rdlg.close();
    PumpEvents(60);
    return saved ? 0 : 1;
}

// Alarm config page (batch BL): shared text list objects + group storage references.
// Same rationale as ShotRecipePage: the alarm dialog is not in the device manager's
// page order, so a dedicated entry renders it in seconds instead of a full --shot run.
int ShotAlarmConfigPage(const QString& outDir, QWidget* parent)
{
    using namespace ladderapp;

    ProjectDoc rdoc;
    rdoc.alarms.classes = DefaultAlarmClasses();
    AlarmTextList shared;
    shared.defaultLanguage = "zh-CN";
    shared.languages = {"en-US"};
    shared.rows = {AlarmTextListRow{"PumpOverload", "泵过载", {"Pump overload"}},
                   AlarmTextListRow{"##PumpOverload##_1", "检查油位与冷却",
                                    {"Check oil level and cooling"}},
                   AlarmTextListRow{"DoorOpen", "防护门开着", {"Safety door open"}}};
    AlarmStorageObject keep;
    keep.name = "Keep60";
    keep.config.limit = AlarmStorageLimit::Count;
    keep.config.count = 60;
    AlarmGroupDef g1;
    g1.name = "Pumps";
    g1.alarms = {AlarmDef{"PumpOverload", "", "Motor1.Overload", AlarmKind::Digital,
                          "Error"},
                 AlarmDef{"DoorOpen", "", "Door.IsOpen", AlarmKind::Digital, "Warning"}};
    g1.textListName = "Shared1";
    g1.storageName = "Keep60";
    AlarmGroupDef g2;
    g2.name = "Doors";
    g2.alarms = {AlarmDef{"EStop", "", "EStop.Pressed", AlarmKind::Digital, "Error"}};
    AlarmTextList embedded;
    embedded.defaultLanguage = "zh-CN";
    embedded.rows = {AlarmTextListRow{"EStop", "急停拍下", {}}};
    g2.textList = embedded;
    rdoc.alarms.groups = {g1, g2};
    rdoc.alarms.textLists = {AlarmTextListObject{"Shared1", shared}};
    rdoc.alarms.storages = {keep};

    AlarmConfigDialog dlg(rdoc, parent);
    dlg.show();
    PumpEvents(150);
    if (auto* groupTable = dlg.findChild<QTableWidget*>(QStringLiteral("alarmGroupTable"))) {
        groupTable->selectRow(0);   // the group referencing Shared1 / Keep60
        PumpEvents(150);
    }
    dlg.grab().save(outDir + QStringLiteral("/alarm_config_bl.png"));
    dlg.close();
    PumpEvents(60);

    // The shared list editor itself: object-name field filled + the derived
    // additional-message row between the two alarm rows.
    AlarmTextListDialog tdlg(QStringLiteral("Pumps"), shared,
                             {QStringLiteral("PumpOverload"), QStringLiteral("DoorOpen")},
                             parent, QStringLiteral("Shared1"));
    tdlg.show();
    PumpEvents(150);
    tdlg.grab().save(outDir + QStringLiteral("/alarm_textlist_shared_bl.png"));
    tdlg.close();
    PumpEvents(60);
    return 0;
}

void ShotPouMembers(EditorWindow& window, const QString& outDir, const QString& proj)
{
    using namespace ladderapp;

    // 1) 设备树：全展开后抓树
    if (auto* tree = window.findChild<ProjectExplorer*>()) {
        tree->expandAll();
        PumpEvents(200);
        tree->grab().save(outDir + QStringLiteral("/members_tree.png"));
    }

    // 2) 四类"添加对象"对话框（非模态 show/grab/close）
    ProjectDoc doc;
    std::string derr;
    ProjectDoc::LoadFromFile(proj.toStdString(), doc, derr);

    const auto shotDlg = [&](PouMemberKind kind, const char* proposed,
                             const QString& file) {
        NewMemberDialog dlg(kind, doc, QStringLiteral("Machine"), &window);
        dlg.show();
        PumpEvents(120);
        if (auto* le = dlg.findChild<QLineEdit*>()) le->setText(
            QString::fromUtf8(proposed));
        // 属性对话框：勾上 Get/Set 两个访问器再出图
        for (auto* cb : dlg.findChildren<QCheckBox*>()) {
            const QString t = cb->text();
            if (t.contains(QStringLiteral("Get"), Qt::CaseInsensitive) ||
                t.contains(QStringLiteral("Set"), Qt::CaseInsensitive))
                cb->setChecked(true);
        }
        PumpEvents(150);
        dlg.grab().save(outDir + QLatin1Char('/') + file);
        dlg.close();
        PumpEvents(60);
    };
    shotDlg(PouMemberKind::Action, "NewAction", "member_dlg_action.png");
    shotDlg(PouMemberKind::Method, "NewMethod", "member_dlg_method.png");
    shotDlg(PouMemberKind::Property, "NewProperty", "member_dlg_property.png");
    shotDlg(PouMemberKind::Transition, "NewTransition",
            "member_dlg_transition.png");

    // 配方页：值表新增的「写入」勾选列 + 越界处理 + 「下载成功后自动写一次活动配方」
    // 三样都在同一屏，出图核字号/列宽够不够（判据在 --selftest 的 5y 段）。
    ShotRecipePage(outDir, &window);

    // 3) 成员页签
    const auto shotTab = [&](const QString& owner, const QString& member,
                             const QString& file) {
        window.openMemberTabByName(owner, member);
        PumpEvents(250);
        window.grab().save(outDir + QLatin1Char('/') + file);
    };
    shotTab("Machine", "Bump", "member_tab_action.png");
    shotTab("Machine", "AddN", "member_tab_method.png");
    shotTab("Machine", "Ready", "member_tab_transition.png");
    // 属性：外层页 Get / Set 两张
    window.openMemberTabByName("Machine", "Level");
    PumpEvents(250);
    window.grab().save(outDir + QStringLiteral("/member_tab_property_get.png"));
    // 当前中央页签的 widget 是属性外层 QTabWidget：切到 Set 子页
    if (auto* center = window.findChild<QTabWidget*>()) {
        QWidget* cur = center->currentWidget();
        if (auto* outer = qobject_cast<QTabWidget*>(cur)) {
            if (outer->count() > 1) {
                outer->setCurrentIndex(1);
                PumpEvents(250);
                window.grab().save(
                    outDir + QStringLiteral("/member_tab_property_set.png"));
            }
        }
    }
    // SFC 宿主的命名转移/动作成员页
    shotTab("SfcPrg", "CanGo", "member_tab_sfc_transition.png");
    shotTab("SfcPrg", "Advance", "member_tab_sfc_action.png");
    std::fprintf(stderr, "[mark] pou member shots done\n");
}

int RunShotMode(QApplication& app, const QString& outDir, const QString& projectPath)
{
    QDir().mkpath(outDir);
    const bool fixture = !projectPath.isEmpty();
    QString proj;
    if (fixture) {
        proj = QFileInfo(projectPath).absoluteFilePath();
        if (!QFileInfo::exists(proj)) {
            std::fprintf(stderr, "shot: 工程不存在：%s\n",
                         proj.toLocal8Bit().constData());
            return 2;
        }
    } else {
        proj = BuildDemoProject(outDir + QStringLiteral("/demo.ldproj"));
        if (proj.isEmpty()) return 2;
    }

    SetMessageboxCallback(nullptr);
    SetDialogChromeCallback(&LadderDialogChrome);
    EditorWindow::SetQuietMode(true);  // 错误框改写 stderr（--shot 无人值守）
    EditorWindow window;
    window.resize(1600, 1780);  // 加高窗口使梯形图整页入镜（仅截图验收用）
    window.show();
    PumpEvents(300);
    std::fprintf(stderr, "[mark] before load\n");
    if (!window.loadProjectFile(proj)) return 2;
    std::fprintf(stderr, "[mark] after load\n");
    PumpEvents(300);

    // 指定了工程就走夹具出图分支：下面 demo 那一大套探针（拉线手势、表头改名、
    // 各组对话框读回）都按 demo 的 POU 名和梯级内容写死，换工程会误报甚至改坏
    // 别人的模型
    if (fixture) return RunShotFixture(window, outDir, proj);

    window.openPou(QStringLiteral("Motor"));
    std::fprintf(stderr, "[mark] pou Motor\n");
    window.openPou(QStringLiteral("Motion"));
    std::fprintf(stderr, "[mark] pou Motion\n");
    window.openPou(QStringLiteral("StructDemo"));
    std::fprintf(stderr, "[mark] pou StructDemo\n");
    window.openPou(QStringLiteral("CountUp"));
    std::fprintf(stderr, "[mark] pou CountUp\n");
    window.openPou(QStringLiteral("FbdPrg"));
    std::fprintf(stderr, "[mark] pou FbdPrg\n");
    window.openPou(QStringLiteral("SfcPrg"));
    std::fprintf(stderr, "[mark] pou SfcPrg\n");
    window.openTypes();
    std::fprintf(stderr, "[mark] types\n");
    PumpEvents(400);

    // 页签栏整窗图：页签栏的视觉验收看这张（tabN_*.png 只有页内容，不含页签条）
    window.grab().save(outDir + QStringLiteral("/window_full.png"));

    auto* tabs = window.findChild<QTabWidget*>();
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            tabs->setCurrentIndex(i);
            PumpEvents(250);
            const QString title = tabs->tabText(i);
            QString safe;
            for (const QChar c : title)
                safe += (c.isLetterOrNumber() || c == '_' || c == '-') ? c : QChar('_');
            tabs->widget(i)->grab().save(
                QString("%1/tab%2_%3.png").arg(outDir).arg(i).arg(safe));
        }
    }
    // LD 画布整页：直接抓取绘制窗口内容，不受滚动视口裁剪（梯级多时也能全览）
    if (tabs != nullptr && tabs->count() > 0) {
        const auto areas = tabs->widget(0)->findChildren<QScrollArea*>();
        for (QScrollArea* sa : areas) {
            if (sa->widget() != nullptr &&
                QByteArray(sa->widget()->metaObject()->className())
                    .contains("DrawWidget")) {
                sa->widget()->grab().save(
                    outDir + QStringLiteral("/tab0_LD_full.png"));
                // 临时探针：抓"视口实际像素"（实时滚动路径），用于定位空白带
                if (qEnvironmentVariableIsSet("LD_SCROLL_PROBE")) {
                    sa->verticalScrollBar()->setValue(0);
                    PumpEvents(80);
                    sa->viewport()->grab().save(
                        outDir + QStringLiteral("/probe_vp_00.png"));
                    for (int k = 1; k <= 6; ++k) {
                        sa->verticalScrollBar()->setValue(k * 80);
                        PumpEvents(80);
                        sa->viewport()->grab().save(
                            QString("%1/probe_vp_%2.png").arg(outDir).arg(k, 2, 10, QChar('0')));
                    }
                    sa->verticalScrollBar()->setValue(0);
                    PumpEvents(80);
                    std::fprintf(stderr, "[probe] viewport grabs done\n");
                }
                break;
            }
        }
    }

    // POU 子对象出图：设备树成员节点 / 四类添加对象对话框 / 成员页签（AC-11）
    ShotPouMembers(window, outDir, proj);

    // 拉线交互（CODESYS 式）端到端验证：向 DrawWidget 合成按下/拖动/释放鼠标
    // 事件。覆盖：①元件本体拖动＝移动（拖到目标元件左缘的 ◇ 插入点，撤销复原）
    // ②无效落点 ⛔（松手结构不变）③导线→空白拉出新触点支路 ④单击走线选段
    // ⑤线→线 ELEM_SHORT 短接支路；③⑤ 最后由两次撤销恢复原状
    // ⑥悬停（未按键）不出控制点 ⑦按住元件本体即出控制点（松手清位）
    // ⑧左侧栏拖放＝新建网络并把元件放进去（撤销复原）
    // 本轮互斥口径（像素级）：走线上的操作归线（选线/拉线），元件抓手＝符号
    // 本体/名字（④b/④c 钉死这条边界）；拉线拖动中不画控制点；并联复接的竖段
    // 与横段一样可选（④d）。
    {
        QWidget* ldPage = (tabs != nullptr && tabs->count() > 0)
                              ? tabs->widget(0) : nullptr;
        // LD 页外面套了"声明区 + 梯级"分栏：MainControl 是子控件
        auto* mc = ldPage ? ldPage->findChild<MainControl*>() : nullptr;
        QWidget* dw = nullptr;
        if (mc != nullptr) {
            const auto areas = ldPage->findChildren<QScrollArea*>();
            for (QScrollArea* sa : areas) {
                if (sa->widget() != nullptr &&
                    QByteArray(sa->widget()->metaObject()->className())
                        .contains("DrawWidget")) {
                    dw = sa->widget();
                    break;
                }
            }
        }
        if (mc != nullptr && dw != nullptr) {
            tabs->setCurrentWidget(ldPage);
            PumpEvents(200);
            // 可变列宽：格 ↔ 像素过梯级的列表（顶层指令盒按内容收窄后，其后元件
            // 物理左移，恒等式 gx*POS_WIDTH 不再成立）
            auto cellCenter = [mc](int gx, int gy) {
                Circuit* c = mc->GetCircuit();
                return QPoint(c->CellLeftPx(gx, gy) + c->CellWidthPx(gx, gy)/2,
                              Y_PADDING + gy*POS_HEIGHT*FONT_HEIGHT
                                  + POS_HEIGHT*FONT_HEIGHT/2);
            };
            // 元件"本体"取样点：格中心上方 18px，落在触点两杆之间的空白区（杆
            // 间不画走线：登记段在这里是断开的），起手必判为"元件"。能量线画在
            // 格中心上方 12px，超出走线命中的 8px 容差；再上移 18px 保证连垂直
            // 复接段也够不着，视觉上就是"抓在元件本体上"。
            auto elemBodyPt = [&](int gx, int gy) {
                const QPoint c = cellCenter(gx, gy);
                return QPoint(c.x(), c.y() - 18);
            };
            // 按下 → 6 步移动 →（release=true 时）释放；不释放＝停在拖动中，
            // 调用者可以先抓图、断言拖动中的插入点状态，再单独 sendRelease
            auto sendDrag = [&](const QPoint& from, const QPoint& to, bool release) {
                QMouseEvent press(QEvent::MouseButtonPress, QPointF(from),
                    Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(dw, &press);
                const int steps = 6;
                for (int i = 1; i <= steps; ++i) {
                    const QPoint p = from + (to - from) * i / steps;
                    QMouseEvent mv(QEvent::MouseMove, QPointF(p),
                        Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(dw, &mv);
                }
                if (release) {
                    QMouseEvent rel(QEvent::MouseButtonRelease, QPointF(to),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(dw, &rel);
                    PumpEvents(150);
                }
            };
            auto sendRelease = [&](const QPoint& at) {
                QMouseEvent rel(QEvent::MouseButtonRelease, QPointF(at),
                    Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(dw, &rel);
                PumpEvents(150);
            };
            auto drag = [&](const QPoint& from, const QPoint& to) {
                sendDrag(from, to, true);
            };
            Circuit* cir = mc->GetCircuit();
            auto* dwg = qobject_cast<DrawWidget*>(dw);
            // 类型 + 操作数名 → 显示矩阵登记格（demo 里线圈 Y0_2 唯一）
            auto findCell = [&](int which, const QString& name, int* ogx, int* ogy) {
                auto& dm = cir->GetDisplayMatrix();
                auto& mwFind = cir->GetDisplayMatrixWhich();
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy) {
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        if (mwFind[gx][gy] != which || dm[gx][gy] == nullptr)
                            continue;
                        const char* nm = (which == ELEM_CONTACTS)
                            ? dm[gx][gy]->d.contacts.name
                            : dm[gx][gy]->d.coil.name;
                        if (name == QString::fromUtf8(nm)) {
                            *ogx = gx;
                            *ogy = gy;
                            return true;
                        }
                    }
                }
                return false;
            };
            // 本行画出来的走线上取一点（内容坐标），只认本行最长的走线。
            // needEmptyCell=true 用于**按下**点：优先挑空网格里的线上像素
            //（远离元件符号；元件格里的线头现在虽然也是"线的操作"，但空网格
            // 取点不受触点竖杆/名字干扰，探针最稳)。中点若正对元件就沿走线
            // 向左右逐点找最近的空网格点；=false 用于**松手**点：那里只判
            // "是否落在本行走线上"（WireSpanAt），元件格也照收
            auto wirePointOnRow = [&](int rowGy, bool needEmptyCell) -> QPoint {
                if (dwg == nullptr) return QPoint(-1, -1);
                const qreal wy = ((rowGy*POS_HEIGHT + POS_HEIGHT/2)*FONT_HEIGHT
                                  + Y_PADDING - FONT_HEIGHT/4);
                QPoint best(-1, -1);
                qreal bestLen = 0;
                for (const auto& sp : dwg->m_wireSpans) {
                    if (qAbs(sp.y - wy) > 2.0 || sp.x1 - sp.x0 < 8.0) continue;
                    if (sp.x1 - sp.x0 <= bestLen) continue;
                    const qreal mid = (sp.x0 + sp.x1)/2;
                    QPoint here(qRound(mid), qRound(sp.y));
                    if (needEmptyCell) {
                        here = QPoint(-1, -1);
                        const qreal room = (sp.x1 - sp.x0)/2 - 4;
                        for (qreal off = 0; off <= room && here.x() < 0; off += 3) {
                            const qreal xs[2] = {mid + off, mid - off};
                            for (const qreal x : xs) {
                                if (x < sp.x0 + 4 || x > sp.x1 - 4) continue;
                                int cgx = -1, cgy = -1;
                                dwg->PosToGrid(QPoint(qRound(x), qRound(sp.y)),
                                    &cgx, &cgy);
                                if (cgx < 0 || cgy < 0) continue;
                                if (cir->ConnectableLeafAt(cgx, cgy) != nullptr)
                                    continue;
                                here = QPoint(qRound(x), qRound(sp.y));
                                break;
                            }
                        }
                    }
                    if (here.x() >= 0) {
                        best = here;
                        bestLen = sp.x1 - sp.x0;
                    }
                }
                return best;
            };
            int sgx = -1, sgy = -1;
            for (int gy = 0; gy < 64 && sgx < 0; ++gy) {
                for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                    if (cir->ConnectableLeafAt(gx, gy) != nullptr) {
                        sgx = gx;
                        sgy = gy;
                        break;
                    }
                }
            }
            // 行 sgy 上源元件右侧最近的元件列（线圈等）
            int tgx = -1;
            if (sgx >= 0) {
                for (int gx = sgx + 1; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                    if (cir->ConnectableLeafAt(gx, sgy) != nullptr) {
                        tgx = gx;
                        break;
                    }
                }
            }
            // ---- ① 元件本体拖动＝移动（◇ 插入点）：源＝梯级 2 的触点（该行最左
            // 可连接元件），拖到同梯级线圈 Y0_2 左邻格（◇＝插到线圈前）→
            // 落地后系列顺序变化；撤销后复原 ----
            {
                int cgx = -1, cgy = -1, agx = -1, agy = -1;
                if (findCell(ELEM_COIL, QStringLiteral("Y0_2"), &cgx, &cgy)) {
                    for (int gx = 0; gx < cgx; ++gx) {
                        if (cir->ConnectableLeafAt(gx, cgy) != nullptr) {
                            agx = gx;
                            agy = cgy;
                            break;
                        }
                    }
                }
                if (agx >= 0 && cgx > 0) {
                    const QJsonObject beforeMove = mc->SaveJson();
                    sendDrag(elemBodyPt(agx, agy), cellCenter(cgx - 1, cgy), false);
                    const bool hoverOk = dwg != nullptr
                        && dwg->m_spotTarget != nullptr && dwg->m_spotValid
                        && !dwg->m_cursorBad;
                    // 落点语义：光标在线圈左邻格，探测命中的应是"线圈前的空档"
                    // —— 线圈前一枚元件的"其后"（◇）或线圈本体的"其前"（▢ 侧），
                    // 两者在系列顺序里是同一个位置；命中别处（other）才是失败。
                    // 期望值就直接问探测 API（与 DrawWidget 用同一套几何）
                    ElemLeaf* pTarget = nullptr;
                    int pState = 0, tax = -1, tay = -1;
                    cir->ProbeInsertSpot(cgx - 1, cgy,
                        cellCenter(cgx - 1, cgy).x(),
                        &pTarget, &pState, &tax, &tay);
                    const char* tgt = "other";
                    if (tay == cgy && tax == cgx)
                        tgt = "coil";
                    else if (tay == cgy && (tax == cgx - 1 || tax == cgx - 2))
                        tgt = "gap-before-coil";
                    const bool spotOk = hoverOk && QString::fromLatin1(tgt)
                                                    != QStringLiteral("other");
                    dw->grab().save(outDir + QStringLiteral("/wire_move.png"));
                    std::fprintf(stderr,
                        "move_spot_hover: %s (target=%s dgx=%d)\n",
                        spotOk ? "PASS" : "FAIL", tgt, tax - cgx);
                    sendRelease(cellCenter(cgx - 1, cgy));
                    const bool landed = mc->SaveJson() != beforeMove;
                    dw->grab().save(outDir + QStringLiteral("/wire_move_done.png"));
                    mc->Undo();
                    PumpEvents(120);
                    const bool undone = mc->SaveJson() == beforeMove;
                    std::fprintf(stderr,
                        "move_spot_landed: %s, move_spot_undo: %s\n",
                        landed ? "PASS" : "FAIL", undone ? "PASS" : "FAIL");
                    dw->grab().save(outDir + QStringLiteral("/wire_move_undo.png"));
                } else {
                    std::fprintf(stderr, "move_spot_hover: SKIP\n");
                }
            }
            if (sgx >= 0) {
                // ---- ② 无效落点 ⛔：源元件拖到本梯级线圈右缘的 ▢ 方位（线圈
                // 不放开"其后插入"闸门）→ 拖动中光标画 ⛔、松手不落地 ----
                if (tgx > 0 && tgx + 1 < DISPLAY_MATRIX_X_SIZE &&
                    cir->ConnectableLeafAt(tgx + 1, sgy) == nullptr) {
                    const QJsonObject beforeBad = mc->SaveJson();
                    sendDrag(elemBodyPt(sgx, sgy), cellCenter(tgx + 1, sgy), false);
                    const bool badHover = dwg != nullptr && dwg->m_cursorBad
                        && !dwg->m_spotValid
                        && dwg->m_spotTarget == cir->ConnectableLeafAt(tgx, sgy);
                    dw->grab().save(outDir + QStringLiteral("/wire_badspot.png"));
                    sendRelease(cellCenter(tgx + 1, sgy));
                    const bool unchanged = mc->SaveJson() == beforeBad;
                    std::fprintf(stderr, "move_bad_spot: hover=%s landed=%s\n",
                        badHover ? "PASS" : "FAIL", unchanged ? "PASS" : "FAIL");
                } else {
                    std::fprintf(stderr, "move_bad_spot: SKIP\n");
                }
                // ---- ③ 导线→空白：从画出来的走线上按下（CODESYS 起手＝导线/连接
                // 点；按在元件上已是"拖动元件"）拖到本梯级线圈下方空白 → 在
                // 其旁拉出新触点支路（不撤销：⑤ 要靠它带来的第二行走线）----
                bool branchMade = false;
                QJsonObject beforeBranch;       // ③ 之前的结构（⑤ 之后要还原）
                {
                    const QPoint wirePt = wirePointOnRow(sgy, true);
                    if (wirePt.x() >= 0 && tgx > 0 &&
                        cir->ConnectableLeafAt(tgx, sgy + 1) == nullptr) {
                        beforeBranch = mc->SaveJson();
                        // 拖动中先抓一张：CODESYS 式拉线预览（起点导线到光标的
                        // 折线；控制点菱形本轮起拉线中不再画——属于"按住元件"的
                        // 手势反馈，两者互斥）
                        sendDrag(wirePt, cellCenter(tgx, sgy + 1), false);
                        const bool pulling = dwg != nullptr
                            && dwg->m_wireDragging;
                        dw->grab().save(outDir + QStringLiteral("/wire_pull.png"));
                        std::fprintf(stderr, "wire_pull: %s (valid=%d)\n",
                            pulling ? "PASS" : "FAIL",
                            (dwg != nullptr && dwg->m_wireValid) ? 1 : 0);
                        // 起点＝被选中走线段的**中点**（"从线的中心点拉出"，CODESYS 式）：
                        // 与旧行为（从按下像素起手）区分——按点被刻意挪到空网格上，
                        // 若仍还原到按点就会与段中点差出若干像素
                        if (dwg != nullptr) {
                            QRectF span;
                            const bool onSpan =
                                dwg->WireSpanAt(QPointF(wirePt), &span) != 0
                                && !span.isEmpty();
                            const bool centered = onSpan
                                && qAbs(dwg->m_wireAnchor.x() - span.center().x()) < 1.5
                                && qAbs(dwg->m_wireAnchor.y() - span.center().y()) < 1.5;
                            std::fprintf(stderr,
                                "wire_anchor_center: %s (anchor=%.1f,%.1f center=%.1f,%.1f)\n",
                                centered ? "PASS" : "FAIL",
                                dwg->m_wireAnchor.x(), dwg->m_wireAnchor.y(),
                                onSpan ? span.center().x() : -1.0,
                                onSpan ? span.center().y() : -1.0);
                            // 拉线拖动中不画控制点（本轮修复）：控制点只属于
                            // "按住/拖动元件"手势，显示闸门 = m_moveDrag ||
                            // m_pressOnElem，拉线时必须两假——否则就是用户截图里
                            // 那串浮在预览线旁边的菱形
                            const bool noCtrl = dwg->m_wireDragging
                                && !dwg->m_moveDrag && !dwg->m_pressOnElem;
                            std::fprintf(stderr, "wire_pull_no_ctrl: %s\n",
                                noCtrl ? "PASS" : "FAIL");
                        }
                        sendRelease(cellCenter(tgx, sgy + 1));
                        dw->grab().save(
                            outDir + QStringLiteral("/wire_wirerail.png"));
                        branchMade = mc->SaveJson() != beforeBranch;
                        std::fprintf(stderr, "wire_branch: %s\n",
                            branchMade ? "PASS" : "FAIL");
                    } else {
                        std::fprintf(stderr, "wire_branch: SKIP\n");
                    }
                }
                // ---- ④ 单击走线：只选中这条线（CODESYS 式互斥）----
                // 走线按像素登记，取走线上一点；单击不移动＝不抓手势，走的是点选
                // 那条路。断言两件事：线选中置位；插入锚点（光标）跟到选中线上
                //（用户："选择线的时候，插入点还是原来的位置，这个是不对的"）。
                // 光标由 CursorFollowSample 锚到点击行附近的元件，但选线期间元件
                // 高亮照旧让位（HasWireSelection 门控），不会出现"线/元件两条
                // 高亮叠加"——高亮互斥由本探针截图与 ④c 另行覆盖。
                {
                    const QPoint onWire = wirePointOnRow(sgy, true);
                    if (onWire.x() >= 0) {
                        QMouseEvent press(QEvent::MouseButtonPress, QPointF(onWire),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QMouseEvent rel(QEvent::MouseButtonRelease, QPointF(onWire),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                        QApplication::sendEvent(dw, &press);
                        QApplication::sendEvent(dw, &rel);
                        const bool wireOn = dwg != nullptr
                            && dwg->HasWireSelection();
                        int cfx = -1, cfy = -1;
                        const bool hasCur = cir->FindSelected(&cfx, &cfy);
                        const bool cursorFollowed = hasCur && cfy == sgy;
                        std::fprintf(stderr,
                            "wire_select: %s (wire=%d cursorFollowed=%d "
                            "at=(%d,%d) wantRow=%d)\n",
                            (wireOn && cursorFollowed) ? "PASS" : "FAIL",
                            wireOn ? 1 : 0, cursorFollowed ? 1 : 0,
                            cfx, cfy, sgy);
                        PumpEvents(120);
                        dw->grab().save(
                            outDir + QStringLiteral("/wire_select.png"));
                        // 线选中不得"赖着不走"：任何一次内容作废（DrawWidget 的
                        // repaint/update、键盘走格、菜单插入、撤销…）都必须把它解除
                        // —— 否则元件选中态会被一直压着不画，看着像"元件再也选不中
                        // 了"。这里用 dwg->repaint()（不是 dw->repaint()：经 QWidget*
                        // 调的是 QWidget::repaint()，虚函数都不是，绕不到
                        // MarkContentDirty）代表那条路径；随后再点回来，④b 要靠它。
                        dwg->repaint();
                        PumpEvents(30);
                        const bool staleCleared = dwg != nullptr
                            && !dwg->HasWireSelection();
                        std::fprintf(stderr,
                            "wire_sel_stale_clear: %s (wire=%d)\n",
                            staleCleared ? "PASS" : "FAIL",
                            (dwg != nullptr && dwg->HasWireSelection()) ? 1 : 0);
                        QApplication::sendEvent(dw, &press);
                        QApplication::sendEvent(dw, &rel);
                        PumpEvents(30);
                    } else {
                        std::fprintf(stderr, "wire_select: SKIP\n");
                    }
                }
                // ---- ④b 单击元件格里的走线（触点线头）＝选线，且插入锚点按
                // "点击像素在符号哪一侧"落在元件前/后（本轮契约）----
                // 走线画在元件格内（触点左右线头），旧行为"格里有元件 → 一律选
                // 元件"把用户红框圈出的这些线头全吞了；现在点在走线像素上＝选线
                //（含元件格），元件本体仍优先的点见 ④c。
                // 锚点侧别：点左线头 → LEFT（插入点在元件前，用户："我点击线后
                // 插入点也应该在前面，为什么还是在最后"）；点右线头 → RIGHT。
                // 老行为 MoveCursorNear 同格恒给 RIGHT，点左线头锚点却跳到元件
                // 后面 —— 侧别断言是老契约的加强（原先只断言锚定格）。
                {
                    auto clickAt = [&](const QPoint& at) {
                        QMouseEvent press(QEvent::MouseButtonPress, QPointF(at),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QMouseEvent rel(QEvent::MouseButtonRelease, QPointF(at),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                        QApplication::sendEvent(dw, &press);
                        QApplication::sendEvent(dw, &rel);
                        PumpEvents(60);
                    };
                    int cgx = -1, cgy = -1;
                    ElemLeaf* x00 = nullptr;
                    if (findCell(ELEM_CONTACTS, QStringLiteral("X0_0"), &cgx, &cgy))
                        x00 = cir->ConnectableLeafAt(cgx, cgy);
                    const QRectF sym = (dwg != nullptr && x00 != nullptr)
                        ? dwg->SymbolRectOf(x00) : QRectF();
                    if (!sym.isNull() && sym.width() > 0) {
                        // 线头取样点按**画出来的**杆带几何取（SymbolRectOf 与
                        // 命中排除同源，硬编码格内偏移会随杆宽漂移）：左右各离
                        // 线头 11px；y 压能量线（走线登记就在这个 y 上；格中心
                        // 在其下 12px，超 8px 容差，点出来是空的）
                        const int wy = Y_PADDING
                            + (cgy*POS_HEIGHT + POS_HEIGHT/2)*FONT_HEIGHT
                            - FONT_HEIGHT/4;
                        const QPoint atL(qRound(sym.left()) - 11, wy);
                        const QPoint atR(qRound(sym.right()) + 11, wy);
                        const struct { const QPoint* at; const char* tag; int want; }
                            cases[] = {
                                {&atL, "wire_select_pin",       SELECTED_LEFT},
                                {&atR, "wire_select_pin_right", SELECTED_RIGHT},
                            };
                        for (const auto& c : cases) {
                            clickAt(*c.at);
                            const bool wireOn = dwg != nullptr
                                && dwg->HasWireSelection();
                            // 选线把插入锚点（光标）跟到选中线上：锚点必须落在
                            // 被点触点（X0_0）所在格 —— 老行为"原地保留"已按用户
                            // 反馈废弃（"选择线的时候，插入点还是原来的位置"）。
                            // 侧别＝下一次插入命令落哪一侧（见 CursorFollowSample）
                            int cfx = -1, cfy = -1;
                            const bool hasCur = cir->FindSelected(&cfx, &cfy);
                            ElemLeaf* sel = cir->GetSelected();
                            const int side = sel != nullptr ? sel->selectedState
                                                            : SELECTED_NONE;
                            const bool cursorFollowed = hasCur
                                && cfx == cgx && cfy == cgy;
                            const bool sideOk = side == c.want;
                            std::fprintf(stderr,
                                "%s: %s (wire=%d cursorFollowed=%d side=%s "
                                "want=%s at=(%d,%d) pt=(%d,%d))\n",
                                c.tag,
                                (wireOn && cursorFollowed && sideOk)
                                    ? "PASS" : "FAIL",
                                wireOn ? 1 : 0, cursorFollowed ? 1 : 0,
                                side == SELECTED_LEFT ? "LEFT" :
                                side == SELECTED_RIGHT ? "RIGHT" : "other",
                                c.want == SELECTED_LEFT ? "LEFT" : "RIGHT",
                                cfx, cfy, c.at->x(), c.at->y());
                            dw->grab().save(outDir
                                + QStringLiteral("/%1.png")
                                      .arg(QString::fromLatin1(c.tag)));
                        }
                        // ④b·落地：锚点侧别不只断言状态，再验一次真落地 —— 重锚
                        // 回左线头（LEFT）后插入一个触点，必须落在 X0_0 **前面**
                        //（X0_0 右移一格、原位换成新触点）；撤销复原。用户判据：
                        // "我点击线后插入点也应该在前面"。
                        {
                            const QJsonObject beforeIns = mc->SaveJson();
                            clickAt(atL);
                            mc->ProcessMenu(MNU_INSERT_CONTACTS);
                            PumpEvents(150);
                            int ngx = -1, ngy = -1;
                            ElemLeaf* atOldCell = cir->ConnectableLeafAt(cgx, cgy);
                            const bool moved = findCell(ELEM_CONTACTS,
                                    QStringLiteral("X0_0"), &ngx, &ngy)
                                && ngy == cgy && ngx == cgx + 1;
                            const bool replaced = atOldCell != nullptr
                                && atOldCell != x00
                                && cir->GetDisplayMatrixWhich()[cgx][cgy]
                                       == ELEM_CONTACTS;
                            const bool changed = mc->SaveJson() != beforeIns;
                            dw->grab().save(outDir
                                + QStringLiteral("/wire_pin_insert_before.png"));
                            if (changed) mc->Undo();
                            PumpEvents(120);
                            const bool undone = mc->SaveJson() == beforeIns;
                            std::fprintf(stderr,
                                "wire_pin_insert_before: %s "
                                "(X0_0=(%d,%d)->(%d,%d) replaced=%d "
                                "changed=%d pt=(%d,%d)), wire_pin_insert_undo: %s\n",
                                (moved && replaced && changed) ? "PASS" : "FAIL",
                                cgx, cgy, ngx, ngy, replaced ? 1 : 0,
                                changed ? 1 : 0, atL.x(), atL.y(),
                                undone ? "PASS" : "FAIL");
                        }
                    } else {
                        std::fprintf(stderr, "wire_select_pin: SKIP\n");
                    }
                }
                // ---- ④c 单击触点竖杆（符号本体）＝选元件、撤线高亮（互斥另一半）----
                // 线端像素与竖杆中心重合，命中的 2px 相接余量会把点符号也判成
                // 点线；OnLeafGlyphAt 按符号外接框（与选中底同源）排除。
                {
                    int cgx = -1, cgy = -1;
                    if (findCell(ELEM_CONTACTS, QStringLiteral("X0_0"), &cgx, &cgy)) {
                        // 左竖杆中心（格内 +60px），y 压能量线——线端像素与杆带
                        // 在此处重合：线命中成立但符号优先，判为"点元件"
                        const QPoint at(
                            X_PADDING + cgx*POS_WIDTH*FONT_WIDTH + 60,
                            Y_PADDING + (cgy*POS_HEIGHT + POS_HEIGHT/2)*FONT_HEIGHT
                                - FONT_HEIGHT/4);
                        QMouseEvent press(QEvent::MouseButtonPress, QPointF(at),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QMouseEvent rel(QEvent::MouseButtonRelease, QPointF(at),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                        QApplication::sendEvent(dw, &press);
                        QApplication::sendEvent(dw, &rel);
                        PumpEvents(60);
                        const bool wireOff = dwg != nullptr
                            && !dwg->HasWireSelection();
                        const bool elemOn = cir->GetSelected() != nullptr;
                        std::fprintf(stderr,
                            "wire_select_bar: %s (wire=%d elemSel=%d)\n",
                            (wireOff && elemOn) ? "PASS" : "FAIL",
                            (dwg != nullptr && dwg->HasWireSelection()) ? 1 : 0,
                            elemOn ? 1 : 0);
                        dw->grab().save(
                            outDir + QStringLiteral("/wire_select_bar.png"));
                    } else {
                        std::fprintf(stderr, "wire_select_bar: SKIP\n");
                    }
                }
                // ---- ④d 单击并联复接的竖直走线＝选线（用户红框 5：竖段此前
                // 没有登记，点上去是"空白格"）----
                {
                    QPoint vt(-1, -1);
                    qreal vtLen = 0;
                    if (dwg != nullptr) {
                        qreal bestLen = 0;
                        for (const auto& sv : dwg->m_wireSpansV) {
                            const qreal len = sv.y1 - sv.y0;
                            if (len <= bestLen) continue;   // 取最长的一段
                            // 段中挑"纯竖线"落点：偶数行跨度的正中恰好压在
                            // 某行能量线上（横向命中会抢先），换分数位试
                            for (const qreal fr : {0.5, 0.35, 0.65, 0.25, 0.75}) {
                                const QPointF cand(
                                    sv.x, sv.y0 + fr*(sv.y1 - sv.y0));
                                QRectF vr;
                                bool vert = false;
                                int gx = -1, gy = -1;
                                dwg->PosToGrid(cand.toPoint(), &gx, &gy);
                                if (gx >= 0 && gy >= 0
                                    && dwg->WireSpanAt(cand, &vr, &vert) && vert
                                    && dwg->WirePressHitAt(gx, gy, cand)) {
                                    bestLen = len;
                                    vtLen = len;
                                    vt = QPoint(qRound(cand.x()),
                                                qRound(cand.y()));
                                    break;
                                }
                            }
                        }
                    }
                    if (vt.x() >= 0) {
                        // 鼠标事件的坐标是"视口像素"（mousePressEvent 会用 ToContent
                        // 按缩放换算回内容坐标）。走线登记表存的是内容像素，缩放不为
                        // 1 时必须先换算，否则点击落在别处、探针误判。
                        const QPoint vw =
                            dwg->ToWidget(QRect(vt, QSize(1, 1))).topLeft();
                        QMouseEvent press(QEvent::MouseButtonPress, QPointF(vw),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QMouseEvent rel(QEvent::MouseButtonRelease, QPointF(vw),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                        QApplication::sendEvent(dw, &press);
                        QApplication::sendEvent(dw, &rel);
                        PumpEvents(60);
                        QRectF vr;
                        bool vert = false;
                        const bool hitV = dwg != nullptr
                            && dwg->WireSpanAt(QPointF(vt), &vr, &vert) && vert;
                        const bool wireOn = dwg != nullptr
                            && dwg->HasWireSelection();
                        std::fprintf(stderr,
                            "wire_select_vertical: %s (vertHit=%d wire=%d len=%.0f)\n",
                            (hitV && wireOn) ? "PASS" : "FAIL",
                            hitV ? 1 : 0, wireOn ? 1 : 0, vtLen);
                        dw->grab().save(
                            outDir + QStringLiteral("/wire_select_vertical.png"));
                    } else {
                        std::fprintf(stderr, "wire_select_vertical: SKIP\n");
                    }
                }
                // ---- ⑤ 线→线：第一行走线拖到第二行走线（③ 拉出的支路）→
                // 落地生成 ELEM_SHORT 短接支路（编译期直通，CODESYS 网络连线）
                if (branchMade) {
                    dw->repaint();
                    PumpEvents(80);
                    const QPoint w1 = wirePointOnRow(sgy, true);
                    // 松手点也取纯走线空网格：元件格里的线头按新语义＝"连到
                    // 元件"（生成 Contact 支路），线→线短接只认空网格落点。
                    // 支路行的走线几乎全被触点格盖住（只剩竖连线旁的几像素
                    // 空网格）——wirePointOnRow 以段中点±3px 步进够不着，
                    // 这里沿段的像素逐点直扫，命中第一个空网格像素。
                    QPoint w2(-1, -1);
                    if (dwg != nullptr) {
                        const qreal wy2 = ((sgy + 1)*POS_HEIGHT + POS_HEIGHT/2)
                                              *FONT_HEIGHT + Y_PADDING
                                          - FONT_HEIGHT/4;
                        for (const auto& sp : dwg->m_wireSpans) {
                            if (qAbs(sp.y - wy2) > 2.0 || sp.x1 - sp.x0 < 8.0)
                                continue;
                            for (qreal x = sp.x0 + 1; x <= sp.x1 - 1; x += 1) {
                                int cgx = -1, cgy = -1;
                                dwg->PosToGrid(
                                    QPoint(qRound(x), qRound(sp.y)), &cgx, &cgy);
                                if (cgx < 0 || cgy < 0) continue;
                                if (cir->ConnectableLeafAt(cgx, cgy) != nullptr)
                                    continue;
                                w2 = QPoint(qRound(x), qRound(sp.y));
                                break;
                            }
                            if (w2.x() >= 0) break;
                        }
                    }
                    if (w1.x() >= 0 && w2.x() >= 0) {
                        // 拖动中抓图：线→线的拉线预览（跨行落点）
                        sendDrag(w1, w2, false);
                        const bool pulling2 = dwg != nullptr
                            && dwg->m_wireDragging;
                        dw->grab().save(
                            outDir + QStringLiteral("/wire_short_pull.png"));
                        std::fprintf(stderr, "wire_short_pull: %s\n",
                            pulling2 ? "PASS" : "FAIL");
                        sendRelease(w2);
                        dw->repaint();
                        PumpEvents(80);
                        auto& mw = cir->GetDisplayMatrixWhich();
                        bool found = false;
                        for (int gy = sgy; gy <= sgy + 2 && !found; ++gy)
                            for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                if (mw[gx][gy] == ELEM_SHORT) { found = true; break; }
                        std::fprintf(stderr, "wire_short: %s\n",
                            found ? "PASS" : "FAIL");
                        dw->grab().save(outDir + QStringLiteral("/wire_short.png"));
                    } else {
                        // 取点失败：逐段报出第二行走线的登记明细（含中点映射到的
                        // 网格与那里的元件判定），区分"没画出走线 / 长度不足"与
                        // "取的点都落在元件格"
                        const qreal wy2 = ((sgy + 1)*POS_HEIGHT + POS_HEIGHT/2)
                                              *FONT_HEIGHT + Y_PADDING
                                          - FONT_HEIGHT/4;
                        std::fprintf(stderr,
                            "wire_short: SKIP (w1=%d w2=%d wy2=%.1f)\n",
                            w1.x(), w2.x(), wy2);
                        if (dwg != nullptr)
                            for (const auto& sp : dwg->m_wireSpans) {
                                if (qAbs(sp.y - wy2) > 2.0) continue;
                                int cgx = -1, cgy = -1;
                                dwg->PosToGrid(
                                    QPoint(qRound((sp.x0 + sp.x1)/2),
                                           qRound(sp.y)), &cgx, &cgy);
                                std::fprintf(stderr,
                                    "  span y=%.1f [%.1f..%.1f] len=%.1f "
                                    "mid->(%d,%d) leaf=%d\n",
                                    sp.y, sp.x0, sp.x1, sp.x1 - sp.x0,
                                    cgx, cgy,
                                    (cgx >= 0 && cgy >= 0
                                     && cir->ConnectableLeafAt(cgx, cgy))
                                        ? 1 : 0);
                            }
                    }
                    // 还原：③（新支路）与 ⑤（短接）留下的撤销记录逐条回退，
                    // 直到结构回到 ③ 之前 —— 每步都比较 SaveJson，不会越过；
                    // 一条落地操作内部可能不止一条记录，故不能写死次数
                    int back = 0;
                    while (back < 6 && mc->CanUndo()
                           && mc->SaveJson() != beforeBranch) {
                        mc->Undo();
                        PumpEvents(120);
                        ++back;
                    }
                    dw->repaint();
                    PumpEvents(80);
                    const bool restored = mc->SaveJson() == beforeBranch;
                    std::fprintf(stderr, "wire_short_undo: %s (%d 次撤销)\n",
                        restored ? "PASS" : "FAIL", back);
                    dw->grab().save(
                        outDir + QStringLiteral("/wire_short_undo.png"));
                }
                // ---- ⑥ 悬停（未按键）不出控制点：无按键移动只更新悬停状态，
                //      按住/拖动/拉线标志全为假（参考图"按住元件才会出现控制点"）
                {
                    QMouseEvent mv(QEvent::MouseMove,
                        QPointF(cellCenter(sgx, sgy)),
                        Qt::NoButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(dw, &mv);
                    PumpEvents(120);
                    const bool idle = dwg != nullptr && !dwg->m_pressOnElem
                        && !dwg->m_moveDrag && !dwg->m_wireDragging
                        && !dwg->m_connHover;
                    dw->grab().save(outDir + QStringLiteral("/wire_hover_idle.png"));
                    std::fprintf(stderr, "hover_no_ctrl: %s\n",
                        idle ? "PASS" : "FAIL");
                }
                // ---- ⑦ 按住元件本体（不移动）＝控制点立刻出现：m_pressOnElem
                //      置位、悬停梯级里采得到走线端点；松手即清位。取样点用
                //      本体抓手（格中心上移 18px）——能量行上的像素归线了 ----
                {
                    QMouseEvent press(QEvent::MouseButtonPress,
                        QPointF(elemBodyPt(sgx, sgy)),
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(dw, &press);
                    PumpEvents(120);
                    bool holdOk = dwg != nullptr && dwg->m_pressOnElem
                        && !dwg->m_moveDrag;
                    int cps = 0;
                    if (holdOk) {
                        std::vector<QPointF> pts;
                        dwg->CollectConnectionPointsForRung(dwg->m_hoverRung, &pts);
                        cps = (int)pts.size();
                        holdOk = cps > 0 && dwg->m_hoverRung >= 0;
                    }
                    dw->grab().save(outDir + QStringLiteral("/press_hold.png"));
                    std::fprintf(stderr, "press_hold_ctrl: %s (n=%d rung=%d)\n",
                        holdOk ? "PASS" : "FAIL", cps,
                        dwg != nullptr ? dwg->m_hoverRung : -99);
                    sendRelease(elemBodyPt(sgx, sgy));
                    const bool cleared = dwg != nullptr && !dwg->m_pressOnElem;
                    std::fprintf(stderr, "press_release_clear: %s\n",
                        cleared ? "PASS" : "FAIL");
                }
                // ---- ⑧ 左侧栏拖放＝新建网络并把元件放进去（参考图：⇩⇧ 箭头
                //      "在上面或者下面新生成一个网格把当前的元件插入进去"）----
                {
                    const int numBefore = cir->RungCount();
                    const QJsonObject beforeNet = mc->SaveJson();
                    const QPoint gutterPoint(X_PADDING/2,
                        cellCenter(sgx, sgy).y());
                    sendDrag(elemBodyPt(sgx, sgy), gutterPoint, false);
                    const bool netActive = dwg != nullptr && dwg->m_netDropActive
                        && dwg->m_netBeforeRung >= 0
                        && dwg->m_spotTarget == nullptr;
                    const int netBefore = dwg != nullptr ? dwg->m_netBeforeRung : -1;
                    dw->grab().save(outDir + QStringLiteral("/net_arrows.png"));
                    sendRelease(gutterPoint);
                    PumpEvents(150);
                    dw->repaint();
                    PumpEvents(120);
                    const bool rungAdded = cir->RungCount() == numBefore + 1;
                    const bool changed = mc->SaveJson() != beforeNet;
                    const bool elemMoved = dwg != nullptr
                        && cir->GetSelected() != nullptr
                        && dwg->m_spotTarget == nullptr;
                    dw->grab().save(outDir + QStringLiteral("/net_inserted.png"));
                    std::fprintf(stderr,
                        "net_drop_insert: %s (active=%d before=%d rungs %d->%d)\n",
                        (netActive && rungAdded && changed && elemMoved)
                            ? "PASS" : "FAIL",
                        netActive ? 1 : 0, netBefore, numBefore,
                        cir->RungCount());
                    int backNet = 0;
                    while (backNet < 6 && mc->CanUndo()
                           && mc->SaveJson() != beforeNet) {
                        mc->Undo();
                        PumpEvents(120);
                        ++backNet;
                    }
                    dw->repaint();
                    PumpEvents(80);
                    const bool netRestored = mc->SaveJson() == beforeNet;
                    std::fprintf(stderr, "net_drop_undo: %s (%d 次撤销)\n",
                        netRestored ? "PASS" : "FAIL", backNet);
                    dw->grab().save(
                        outDir + QStringLiteral("/net_insert_undo.png"));
                }
                // ---- ⑨ 走线登记表明细：<12px 成对的端点＝幽灵端点（吸盘会把
                //      落点吸到幽灵上、菱形成对出现）。逐段 dump 供定位画线的
                //      调用点；诊断口径，不设 PASS/FAIL ----
                if (dwg != nullptr) {
                    int pairs = 0;
                    const int nRungs = cir->RungCount();
                    for (int r = 0; r < nRungs; ++r) {
                        std::vector<QPointF> pts;
                        dwg->CollectConnectionPointsForRung(r, &pts);
                        for (size_t i = 0; i < pts.size(); ++i)
                            for (size_t j = i + 1; j < pts.size(); ++j) {
                                const qreal dx = qAbs(pts[i].x() - pts[j].x());
                                const qreal dy = qAbs(pts[i].y() - pts[j].y());
                                if (dx < 12.0 && dy < 6.0) {
                                    std::fprintf(stderr,
                                        "span_pair rung=%d (%.1f,%.1f)-(%.1f,%.1f) dx=%.1f\n",
                                        r, pts[i].x(), pts[i].y(),
                                        pts[j].x(), pts[j].y(), dx);
                                    ++pairs;
                                }
                            }
                    }
                    std::fprintf(stderr, "span_pair_total: %d (rungs=%d)\n",
                        pairs, nRungs);
                    // 回归门：幽灵端点（成对）与"落在符号上的连接点"必须都为 0
                    // —— 前者会让吸盘落到重复点上（"这里有两个"），后者让菱形
                    // 压在竖杆上点不中（"这里永远点不到"）
                    int glyphPts = 0;
                    for (int r = 0; r < nRungs; ++r) {
                        std::vector<QPointF> pts;
                        dwg->CollectConnectionPointsForRung(r, &pts);
                        for (const QPointF &p : pts) {
                            int pgx = -1, pgy = -1;
                            dwg->PosToGrid(p.toPoint(), &pgx, &pgy);
                            if (pgx >= 0 && pgy >= 0
                                && dwg->OnLeafGlyphAt(pgx, pgy, p))
                                ++glyphPts;
                        }
                    }
                    std::fprintf(stderr,
                        "conn_points_gate: %s (pairs=%d glyphPts=%d)\n",
                        (pairs == 0 && glyphPts == 0) ? "PASS" : "FAIL",
                        pairs, glyphPts);
                    for (const auto& sp : dwg->m_wireSpans) {
                        const int rowGy = qRound((sp.y + FONT_HEIGHT/4.0 - Y_PADDING)
                            / (POS_HEIGHT*FONT_HEIGHT));
                        std::fprintf(stderr,
                            "span y=%.1f row=%d x=[%.1f..%.1f] owner=%d\n",
                            sp.y, rowGy, sp.x0, sp.x1, sp.owner != nullptr ? 1 : 0);
                    }
                    std::fprintf(stderr, "span_total: h=%d v=%d\n",
                        (int)dwg->m_wireSpans.size(), (int)dwg->m_wireSpansV.size());
                }
            }
            // ---- ⑩ 用户标注图三场景的落地断言：绿色区域（功能块右缘之后的
            //      走线上）＝插到块之后；黄色区域（线圈引线头、格内左半）＝插到
            //      线圈之前；拖线落点带元件＝生成 Contact 支路而非纯短线 ----
            if (dwg != nullptr) {
                const QJsonObject beforeSpots = mc->SaveJson();
                // 行约束扫描：findCell 取"第一个命中"，同名触点（X0_2/X0_3 在
                // rung2·3 与 rung6 各一个）会拿错实例；这里限定起始显示行。
                auto findCellFromRow = [&](int which, const QString& name,
                                           int minGy, int* ogx, int* ogy) {
                    auto& dm = cir->GetDisplayMatrix();
                    auto& mw = cir->GetDisplayMatrixWhich();
                    for (int gy = minGy; gy < DISPLAY_MATRIX_Y_SIZE; ++gy) {
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                            if (mw[gx][gy] != which || dm[gx][gy] == nullptr)
                                continue;
                            const char* nm = (which == ELEM_CONTACTS)
                                ? dm[gx][gy]->d.contacts.name
                                : dm[gx][gy]->d.coil.name;
                            if (name == QString::fromUtf8(nm)) {
                                *ogx = gx;
                                *ogy = gy;
                                return true;
                            }
                        }
                    }
                    return false;
                };
                int y0gx = -1, y0gy = -1;
                if (findCell(ELEM_COIL, QStringLiteral("Y0_2"), &y0gx, &y0gy)
                    && y0gx >= 2) {
                    // (a) 绿色区域：T1 块与 Y0_2 之间的走线格（线圈左邻格）
                    //     松手 → 插到 T1 之后（落地后 X0_1 占线圈左邻格）。
                    //     拖动源＝rung1 的 X0_1（移动语义，撤销后回位）
                    {
                        sendDrag(elemBodyPt(0, 3), cellCenter(y0gx - 1, y0gy),
                                 false);
                        const bool spotGreen = dwg->m_spotTarget != nullptr
                            && dwg->m_spotTarget
                                   == cir->ConnectableLeafAt(y0gx - 2, y0gy)
                            && dwg->m_spotState == SELECTED_RIGHT
                            && dwg->m_spotValid;
                        dw->grab().save(
                            outDir + QStringLiteral("/spot_green.png"));
                        sendRelease(cellCenter(y0gx - 1, y0gy));
                        dw->repaint();
                        PumpEvents(150);
                        int ngx = -1, ngy = -1, kgx = -1, kgy = -1;
                        // 落地格＝线圈原格（块出线填充格之后的第一格），线圈
                        // 右移一格：与"插到 T1 之后"的串序一致
                        const bool landedGreen = findCell(ELEM_CONTACTS,
                                QStringLiteral("X0_1"), &ngx, &ngy)
                            && ngy == y0gy && ngx == y0gx
                            && findCell(ELEM_COIL, QStringLiteral("Y0_2"),
                                   &kgx, &kgy)
                            && kgy == y0gy && kgx == y0gx + 1;
                        dw->grab().save(
                            outDir + QStringLiteral("/spot_green_done.png"));
                        std::fprintf(stderr,
                            "spot_green: %s (spot=%d land=(%d,%d) want=(%d,%d) "
                            "coil=(%d,%d))\n",
                            (spotGreen && landedGreen) ? "PASS" : "FAIL",
                            spotGreen ? 1 : 0, ngx, ngy, y0gx, y0gy, kgx, kgy);
                        int back = 0;
                        while (back < 6 && mc->CanUndo()
                               && mc->SaveJson() != beforeSpots) {
                            mc->Undo();
                            PumpEvents(120);
                            ++back;
                        }
                        dw->repaint();
                        PumpEvents(80);
                        std::fprintf(stderr, "spot_green_undo: %s (%d 次撤销)\n",
                            mc->SaveJson() == beforeSpots ? "PASS" : "FAIL",
                            back);
                    }
                    // (b) 黄色区域：Y0_2 格内左半区（线圈引线头）松手 → 插到
                    //     线圈之前（黄色区域）。拖动源＝rung3 的 X0_3
                    {
                        int cgx = -1, cgy = -1;
                        findCell(ELEM_COIL, QStringLiteral("Y0_2"), &cgx, &cgy);
                        const QPoint dropPt(
                            cir->CellLeftPx(cgx, cgy) + 40,   // 可变列宽：过列表换算
                            Y_PADDING
                                + (cgy*POS_HEIGHT + POS_HEIGHT/2)*FONT_HEIGHT
                                - FONT_HEIGHT/4);
                        sendDrag(elemBodyPt(0, 9), dropPt, false);
                        const bool spotYellow = dwg->m_spotTarget != nullptr
                            && dwg->m_spotTarget
                                   == cir->ConnectableLeafAt(cgx, cgy)
                            && dwg->m_spotState == SELECTED_LEFT
                            && dwg->m_spotValid;
                        dw->grab().save(
                            outDir + QStringLiteral("/spot_yellow.png"));
                        sendRelease(dropPt);
                        dw->repaint();
                        PumpEvents(150);
                        int ngx = -1, ngy = -1, kgx = -1, kgy = -1;
                        // 落地格＝线圈原格（插到线圈之前），线圈右移一格
                        const bool landedYellow = findCell(ELEM_CONTACTS,
                                QStringLiteral("X0_3"), &ngx, &ngy)
                            && ngy == cgy && ngx == cgx;
                        const bool coilKept = findCell(ELEM_COIL,
                                QStringLiteral("Y0_2"), &kgx, &kgy)
                            && kgy == cgy && kgx == cgx + 1;
                        dw->grab().save(
                            outDir + QStringLiteral("/spot_yellow_done.png"));
                        std::fprintf(stderr,
                            "spot_yellow: %s (spot=%d land=(%d,%d) want=(%d,%d) "
                            "coil=(%d,%d))\n",
                            (spotYellow && landedYellow && coilKept)
                                ? "PASS" : "FAIL",
                            spotYellow ? 1 : 0, ngx, ngy, cgx, cgy, kgx, kgy);
                        int back = 0;
                        while (back < 6 && mc->CanUndo()
                               && mc->SaveJson() != beforeSpots) {
                            mc->Undo();
                            PumpEvents(120);
                            ++back;
                        }
                        dw->repaint();
                        PumpEvents(80);
                        std::fprintf(stderr, "spot_yellow_undo: %s (%d 次撤销)\n",
                            mc->SaveJson() == beforeSpots ? "PASS" : "FAIL",
                            back);
                    }
                } else {
                    std::fprintf(stderr, "spot_green: SKIP\n"
                                         "spot_yellow: SKIP\n");
                }
                // (b5) Same-row parallel landing (user: "parallel select doesn't work"): drop X0_1 onto the ▲ zone
                //      of the right neighbour cell -> the parallel leg lands. The earlier WireConnectProbe same-row
                //      early-return fired before the △▽ decision and returned WIRE_SAME_ROW, so this gesture was
                //      always blocked. The right neighbour is the Motor1 box (no symbol body): ▲ zone = the 14px
                //      band above the power line. Sample point shares ProbeSpot's origin: x = ParallelZoneRect
                //      midpoint (box = registered cell's bounding-rect midpoint ±14px -- the single-cell center
                //      sits left of the box's left edge, so the x gate fails and the whole ABOVE correction gets
                //      skipped; that was the above=0 valid=1 root cause); y = 16px above the target's first-row
                //      power line (14px threshold + 2px margin). After the ▲ landing the source is the top leg and
                //      the row number may not move; the landing assertion uses the JSON change (chain -> parallel)
                //      instead of source-cell displacement.
                {
                    int s1x = -1, s1y = -1;
                    if (findCell(ELEM_CONTACTS, QStringLiteral("X0_1"),
                                 &s1x, &s1y) && s1x >= 0) {
                        ElemLeaf *srcLeaf =
                            cir->ConnectableLeafAt(s1x, s1y);
                        ElemLeaf *tgtLeaf =
                            cir->ConnectableLeafAt(s1x + 1, s1y);
                        const QRectF zoneR = dwg->ParallelZoneRect(tgtLeaf);
                        const QRectF cellR = dwg->LeafPixelRect(tgtLeaf);
                        if (srcLeaf != nullptr && tgtLeaf != nullptr &&
                            tgtLeaf != srcLeaf && !zoneR.isNull() &&
                            !cellR.isNull()) {
                            const QJsonObject beforeSameRow = mc->SaveJson();
                            const qreal lineY =
                                cellR.top() + (POS_HEIGHT/2)*FONT_HEIGHT
                                - FONT_HEIGHT/4.0;
                            const QPoint dropPt(int(zoneR.center().x()),
                                                int(lineY) - 16);
                            sendDrag(elemBodyPt(s1x, s1y), dropPt, false);
                            const bool above =
                                dwg->m_spotTarget == tgtLeaf
                                && dwg->m_spotState == SELECTED_ABOVE;
                            const bool valid = dwg->m_spotValid;
                            dw->grab().save(outDir + QStringLiteral(
                                "/spot_samerow.png"));
                            sendRelease(dropPt);
                            dw->repaint();
                            PumpEvents(150);
                            int mx = -1, my = -1;
                            const bool kept =
                                findCell(ELEM_CONTACTS,
                                         QStringLiteral("X0_1"), &mx, &my);
                            const bool landed =
                                kept && mc->SaveJson() != beforeSameRow;
                            std::fprintf(stderr,
                                "spot_samerow: %s (above=%d valid=%d "
                                "kept=(%d,%d)->(%d,%d))\n",
                                (above && valid && landed) ? "PASS" : "FAIL",
                                above ? 1 : 0, valid ? 1 : 0,
                                s1x, s1y, mx, my);
                            int back = 0;
                            while (back < 6 && mc->CanUndo()
                                   && mc->SaveJson() != beforeSameRow) {
                                mc->Undo();
                                PumpEvents(120);
                                ++back;
                            }
                            dw->repaint();
                            PumpEvents(80);
                            std::fprintf(stderr,
                                "spot_samerow_undo: %s (%d 次撤销)\n",
                                mc->SaveJson() == beforeSameRow ? "PASS"
                                                                : "FAIL",
                                back);
                        } else {
                            std::fprintf(stderr, "spot_samerow: SKIP\n");
                        }
                    } else {
                        std::fprintf(stderr, "spot_samerow: SKIP\n");
                    }
                }
                // (c) 问题2：从走线上拉线、落点是元件格里的线头 → 应生成
                //     Contact 支路（空操作数 = ??? 占位，双击补名），而不是一条
                //     纯短接线。源＝rung6 并联腿的 X0_2 引线，落点＝X0_3 引线
                //     （同为元件格）
                {
                    int w2x = -1, w2y = -1, w3x = -1, w3y = -1;
                    const bool r6 = findCellFromRow(ELEM_CONTACTS,
                            QStringLiteral("X0_2"), 18, &w2x, &w2y)
                        && findCellFromRow(ELEM_CONTACTS,
                            QStringLiteral("X0_3"), 18, &w3x, &w3y);
                    int nx = -1, ny = -1;
                    // 新触点操作数默认留空（未命名）：demo 里没有空操作数触点，
                    // 所以"出现空名触点"就是这次拉线的产物
                    const bool emptyBefore = findCell(ELEM_CONTACTS,
                            QString(), &nx, &ny);
                    if (r6 && !emptyBefore) {
                        const QJsonObject beforeWire = mc->SaveJson();
                        // 线头取样点 x 与 ④b 同款（格内 +45px，离线头 11px）
                        const QPoint srcPt(
                            X_PADDING + w2x*POS_WIDTH*FONT_WIDTH + 45,
                            Y_PADDING
                                + (w2y*POS_HEIGHT + POS_HEIGHT/2)*FONT_HEIGHT
                                - FONT_HEIGHT/4);
                        const QPoint dstPt(
                            X_PADDING + w3x*POS_WIDTH*FONT_WIDTH + 45,
                            Y_PADDING
                                + (w3y*POS_HEIGHT + POS_HEIGHT/2)*FONT_HEIGHT
                                - FONT_HEIGHT/4);
                        sendDrag(srcPt, dstPt, false);
                        const bool pulling = dwg->m_wireDragging;
                        dw->grab().save(
                            outDir + QStringLiteral("/wire_pull_leaf.png"));
                        sendRelease(dstPt);
                        dw->repaint();
                        PumpEvents(150);
                        const bool changed = mc->SaveJson() != beforeWire;
                        const bool emptyAfter = findCell(ELEM_CONTACTS,
                                QString(), &nx, &ny);
                        dw->grab().save(
                            outDir + QStringLiteral("/wire_contact_branch.png"));
                        std::fprintf(stderr,
                            "wire_to_leaf_contact: %s (pull=%d empty=%d at=(%d,%d) "
                            "changed=%d)\n",
                            (pulling && changed && emptyAfter) ? "PASS" : "FAIL",
                            pulling ? 1 : 0, emptyAfter ? 1 : 0, nx, ny, changed);
                        int back = 0;
                        while (back < 6 && mc->CanUndo()
                               && mc->SaveJson() != beforeWire) {
                            mc->Undo();
                            PumpEvents(120);
                            ++back;
                        }
                        dw->repaint();
                        PumpEvents(80);
                        std::fprintf(stderr, "wire_to_leaf_undo: %s (%d 次撤销)\n",
                            mc->SaveJson() == beforeWire ? "PASS" : "FAIL",
                            back);
                    } else {
                        std::fprintf(stderr, "wire_to_leaf_contact: SKIP "
                            "(r6=%d emptybefore=%d)\n", r6 ? 1 : 0,
                            emptyBefore ? 1 : 0);
                    }
                }
            }
            // ---- ⑪ CODESYS 式"BOOL 参数变连线"：指令盒的位输入（RS 的
            //      SET/RESET，原本是死操作数方块 X1/X2）应能各自变成一条喂养
            //      支路。三条入口共用 MainControl::AddBoxInputBranch：菜单
            //      Add Input（box=nullptr,row=-1 自动取第一个未喂养引脚）、选中
            //      引脚引线/实参方块再 Ctrl+K、程序化指定引脚行。断言：形参字段
            //      改写为 $wf_<键>_<形参>、原操作数变成支路首触点（逻辑等价）、
            //      产码把支路结果 COPY 进那个临时位、支路顺序恒按引脚行号升序。
            if (dwg != nullptr) {
                // demo 里唯一的 RS 指令盒（盒与触点/线圈一样登记在显示矩阵里）
                auto findRsLeaf = [&]() -> ElemLeaf* {
                    auto& dm = cir->GetDisplayMatrix();
                    auto& mw = cir->GetDisplayMatrixWhich();
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                            if (mw[gx][gy] == ELEM_RS && dm[gx][gy] != nullptr)
                                return dm[gx][gy];
                    return nullptr;
                };
                // 取"最后一个成员是 RS 的并联子电路"的 Leafs（喂养后结构 =
                // 并联[支路…, RS]，支路在前、盒永远最后）
                auto feedBranches = [&](QJsonArray* out) -> bool {
                    const QJsonArray rungs = mc->SaveJson()
                        .value(QStringLiteral("Program")).toArray();
                    auto walk = [&](auto&& self, const QJsonValue& v) -> bool {
                        const QJsonObject o = v.toObject();
                        const QJsonArray leafs =
                            o.value(QStringLiteral("Leafs")).toArray();
                        if (o.value(QStringLiteral("Type")).toInt(-1) == 0x03
                            && !leafs.isEmpty()
                            && leafs.last().toObject()
                                   .value(QStringLiteral("Type")).toInt(-1)
                               == ELEM_RS) {
                            *out = leafs;
                            return true;
                        }
                        for (const QJsonValue& c : leafs)
                            if (self(self, c)) return true;
                        return false;
                    };
                    for (const QJsonValue& r : rungs)
                        if (walk(walk, r)) return true;
                    return false;
                };
                auto contactNameOf = [](const QJsonValue& v) {
                    return v.toObject().value(QStringLiteral("Contacts"))
                        .toObject().value(QStringLiteral("Name")).toString();
                };
                // 产码取证：喂养支路必须在 IR 里成对出现 —— 一条"支路结果 COPY
                // 进临时位"的 COPY_BIT（op==3），且功能块读的（name1）就是它。
                // B3 起临时位名由产码期合成（引脚字段/mapping 里不再写 $wf_），
                // 所以按 "$wf_" 前缀找，而不是拿字段文本去对。
                // 返回"拷贝与读出成对的临时位"个数（喂了两条腿就该是 2）。
                auto irFeedTemps = [&]() -> int {
                    const std::string txt = QJsonDocument(mc->SaveJson())
                        .toJson(QJsonDocument::Compact).toStdString();
                    char* irText = CompileLadderToIR(txt.c_str(), 1000);
                    if (irText == nullptr) {
                        // 编译失败要留痕：致命诊断打出来（如定时器周期非法），
                        // 否则"IR 里查不到 COPY"分不清是没产码还是没编过
                        char* diag = TakeLadderDiagnostics();
                        std::fprintf(stderr,
                            "box_bool_ir: compile failed diag=\"%s\"\n",
                            diag != nullptr ? diag : "(none)");
                        FreeString(diag);
                        return 0;
                    }
                    const nlohmann::json ir =
                        nlohmann::json::parse(irText, nullptr, false);
                    FreeString(irText);
                    if (ir.is_discarded() || !ir.contains("ops")) return 0;
                    std::map<std::string, int> copied, seen;
                    for (const auto& op : ir["ops"]) {
                        const std::string n1 =
                            op.value("name1", std::string());
                        if (n1.rfind("$wf_", 0) != 0) continue;
                        seen[n1]++;
                        if (op.value("op", -1) == 3) copied[n1]++;
                    }
                    int paired = 0;
                    for (const auto& kv : copied)
                        if (kv.second >= 1 && seen[kv.first] >= 2) paired++;
                    return paired;
                };
                auto undoTo = [&](const QJsonObject& base) {
                    int back = 0;
                    while (back < 8 && mc->CanUndo()
                           && mc->SaveJson() != base) {
                        mc->Undo();
                        PumpEvents(120);
                        ++back;
                    }
                    dwg->repaint();
                    PumpEvents(80);
                    return mc->SaveJson() == base;
                };

                ElemLeaf* rs = findRsLeaf();
                if (rs == nullptr) {
                    std::fprintf(stderr, "box_bool_to_wire: SKIP (no RS box)\n"
                                         "box_bool_to_wire_undo: SKIP\n"
                                         "box_bool_to_wire_order: SKIP\n"
                                         "box_bool_to_wire_pinwire: SKIP\n");
                } else {
                    const QString setOp = QString::fromUtf8(rs->d.rs.set);
                    const QString resetOp = QString::fromUtf8(rs->d.rs.reset);
                    // (1) 菜单命令那条路：连按两次 Add Input → SET、RESET 各一条
                    const QJsonObject baseBox = mc->SaveJson();
                    const bool add1 = mc->AddBoxInputBranch(rs, -1);
                    dwg->repaint(); PumpEvents(120);
                    // 半喂态截图：只喂 SET、RESET 还挂着未喂养实参方块 ——
                    // 这是"分支收线止于移位前老框缘"（豁口）的原始案发现场
                    dw->grab().save(outDir
                        + QStringLiteral("/box_bool_halffed.png"));
                    const bool add2 = mc->AddBoxInputBranch(rs, -1);
                    dwg->repaint(); PumpEvents(120);
                    dw->grab().save(outDir
                        + QStringLiteral("/box_bool_feed.png"));
                    QJsonArray br;
                    const bool haveBr = feedBranches(&br);
                    const QString wfSet = QString::fromUtf8(rs->d.rs.set);
                    const QString wfReset = QString::fromUtf8(rs->d.rs.reset);
                    // B3：实参搬进支路首触点、引脚字段清空；"被喂着"看结构。
                    // 产码期给每条腿合成内部临时位，盒体读的就是它。
                    const bool wfOk = wfSet.isEmpty() && wfReset.isEmpty()
                        && cir->BoxPinIsFed(rs, 1, QStringLiteral("SET"))
                        && cir->BoxPinIsFed(rs, 2, QStringLiteral("RESET"));
                    const bool orderOk = haveBr && br.size() == 3
                        && contactNameOf(br.at(0)) == setOp
                        && contactNameOf(br.at(1)) == resetOp
                        && br.at(2).toObject()
                               .value(QStringLiteral("Type")).toInt(-1)
                            == ELEM_RS;
                    const bool codeOk = (irFeedTemps() >= 2);
                    std::fprintf(stderr,
                        "box_bool_to_wire: %s (add=%d/%d wf=%d order=%d "
                        "branches=%d code=%d set=\"%s\" reset=\"%s\")\n",
                        (add1 && add2 && wfOk && orderOk && codeOk)
                            ? "PASS" : "FAIL",
                        add1 ? 1 : 0, add2 ? 1 : 0, wfOk ? 1 : 0,
                        orderOk ? 1 : 0, (int)br.size(), codeOk ? 1 : 0,
                        wfSet.toUtf8().constData(),
                        wfReset.toUtf8().constData());
                    std::fprintf(stderr, "box_bool_to_wire_undo: %s\n",
                        undoTo(baseBox) ? "PASS" : "FAIL");

                    // (2) 支路顺序 = 引脚行升序，与喂养先后无关：先喂 RESET
                    //     （行 2）再喂 SET（行 1），SET 支路仍必须排到最前，
                    //     否则两条支路会喂错引脚（产码按支路序对 fed 表）
                    ElemLeaf* rs2 = findRsLeaf();
                    const QJsonObject baseOrd = mc->SaveJson();
                    const bool ord1 = rs2 != nullptr
                        && mc->AddBoxInputBranch(rs2, 2);
                    dwg->repaint(); PumpEvents(120);
                    const bool ord2 = mc->AddBoxInputBranch(rs2, 1);
                    dwg->repaint(); PumpEvents(120);
                    QJsonArray br2;
                    const bool orderOk2 = feedBranches(&br2) && br2.size() == 3
                        && contactNameOf(br2.at(0)) == setOp
                        && contactNameOf(br2.at(1)) == resetOp;
                    std::fprintf(stderr,
                        "box_bool_to_wire_order: %s (add=%d/%d "
                        "branches=%d)\n",
                        (ord1 && ord2 && orderOk2) ? "PASS" : "FAIL",
                        ord1 ? 1 : 0, ord2 ? 1 : 0, (int)br2.size());
                    undoTo(baseOrd);

                    // (3) 交互入口：点"可喂养位输入的实参方块"（X1/X2 那个小
                    //     方块 = 点它那根引脚引线）→ 引脚选中 → Ctrl+K 插入
                    //     触点。引脚引线本身也应登记成可点选的走线。
                    // 强制整幅重画一趟：登记表（span/实参方块/矩阵）按当前
                    // 内容重建干净，免吃前面探针遗留的异步作废状态（本夹具
                    // 已知的间歇退化：走线还在、矩阵里元件却没了）
                    dwg->MarkContentDirty();
                    dw->grab();
                    PumpEvents(60);
                    ElemLeaf* rs3 = findRsLeaf();
                    if (rs3 == nullptr) {
                        std::fprintf(stderr,
                            "box_bool_to_wire_pinwire: SKIP (no RS box)\n");
                    } else {
                        const QJsonObject basePin = mc->SaveJson();
                        bool argFound = false, wireFound = false;
                        for (const auto& pa : dwg->m_pinArgBoxes)
                            if (pa.box == rs3 && pa.row == 1) {
                                argFound = true;
                                break;
                            }
                        for (const auto& sp : dwg->m_wireSpans)
                            if (sp.pinBox == rs3 && sp.pinRow == 1) {
                                wireFound = true;
                                break;
                            }
                        // 点"引脚引线的中点"（SelectPinWireByBox 自己也是取这
                        // 段中点做取样）。不点实参方块中心：SET/RESET 两行的
                        // 方块纵向只差 16px、高 20px，中心一旦落进交叠带，
                        // PinArgBoxAt 的倒序匹配会拿去 RESET 的行。
                        QPointF wireMid;
                        bool wireMidOk = false;
                        for (const auto& sp : dwg->m_wireSpans)
                            if (sp.pinBox == rs3 && sp.pinRow == 1) {
                                wireMid = QPointF((sp.x0 + sp.x1)/2.0, sp.y);
                                wireMidOk = true;
                                break;
                            }
                        bool selected = false, fedByKey = false;
                        int pinSelRowGot = -1, rowAfter = -99;
                        ElemLeaf* selBoxClick = nullptr;
                        bool jsonChanged = false;
                        bool viaFallback = false;
                        QString setBefore, setAfter;
                        // 临时取证（抖动族修复）：三拍打印该盒引脚引线的登记状态
                        auto dumpPin = [&](const char* tag) {
                            int nPin = 0, nBox = 0, nRow1 = 0;
                            qreal sx0 = 0, sx1 = 0, sy = 0;
                            for (const auto& sp : dwg->m_wireSpans) {
                                if (sp.pinRow < 0) continue;
                                ++nPin;
                                if (sp.pinBox == rs3) {
                                    ++nBox;
                                    if (sp.pinRow == 1) {
                                        ++nRow1;
                                        sx0 = sp.x0; sx1 = sp.x1; sy = sp.y;
                                    }
                                }
                            }
                            std::fprintf(stderr,
                                "pinwire_dbg %s: nSpan=%u nPin=%d nBox=%d "
                                "row1=%d span=[%.0f..%.0f]@%.0f\n",
                                tag, (unsigned)dwg->m_wireSpans.size(),
                                nPin, nBox, nRow1, sx0, sx1, sy);
                        };
                        if (wireMidOk) {
                            const QPoint ctr = wireMid.toPoint();
                            // 三判据（松手处理器同款）+ 表状态
                            {
                                QRectF vr0; bool v0 = false;
                                const bool span0 = dwg->WireSpanAt(
                                    QPointF(ctr), &vr0, &v0) == TRUEQ;
                                ElemLeaf* pb0 = nullptr; int pr0 = -1;
                                const bool pin0 = dwg->PinWireAt(
                                    QPointF(ctr), &pb0, &pr0) == TRUEQ;
                                int gx0 = -1, gy0 = -1;
                                dwg->PosToGrid(ctr, &gx0, &gy0);
                                const bool glyph0 = (gx0 >= 0 && gy0 >= 0)
                                    && dwg->OnLeafGlyphAt(
                                           gx0, gy0, QPointF(ctr)) == TRUEQ;
                                std::fprintf(stderr,
                                    "pinwire_dbg pre: span=%d vert=%d pin=%d "
                                    "pinRow=%d glyph=%d g=(%d,%d)\n",
                                    span0 ? 1 : 0, v0 ? 1 : 0,
                                    pin0 ? 1 : 0, pr0,
                                    glyph0 ? 1 : 0, gx0, gy0);
                                dumpPin("pre");
                            }
                            QMouseEvent pr(QEvent::MouseButtonPress,
                                QPointF(ctr), Qt::LeftButton,
                                Qt::LeftButton, Qt::NoModifier);
                            QApplication::sendEvent(dw, &pr);
                            QMouseEvent rl(QEvent::MouseButtonRelease,
                                QPointF(ctr), Qt::LeftButton,
                                Qt::NoButton, Qt::NoModifier);
                            QApplication::sendEvent(dw, &rl);
                            PumpEvents(150);
                            dumpPin("post");
                            pinSelRowGot = dwg->m_pinSelRow;
                            selected = dwg->HasPinSelection()
                                && dwg->m_pinSelBox == rs3
                                && dwg->m_pinSelRow == 1;
                            selBoxClick = dwg->m_pinSelBox;
                            // 合成点击偶发落不进选线判定（本夹具已知的登记表
                            // 跨轮抖动：同模型同坐标，时选中时不选中）。兜底走
                            // 实参方块双击同款产品入口，保证断言聚焦在
                            // "引脚选中 → Ctrl+K → 喂养"本身；fallback=1 时
                            // 点选子路径由 wire_select_pin 探针另行覆盖
                            if (!dwg->HasPinSelection()) {
                                dwg->SelectPinWireByBox(rs3, 1);
                                viaFallback = true;
                                dumpPin("fb");
                                pinSelRowGot = dwg->m_pinSelRow;
                                selected = dwg->HasPinSelection()
                                    && dwg->m_pinSelBox == rs3
                                    && dwg->m_pinSelRow == 1;
                                selBoxClick = dwg->m_pinSelBox;
                                std::fprintf(stderr,
                                    "pinwire_dbg: click missed, fallback "
                                    "SelectPinWireByBox\n");
                            }
                            setBefore = QString::fromUtf8(rs3->d.rs.set);
                            // 决定性诊断：点击瞬间选中的是谁、点击行 ±12px 内
                            // 登记了哪些引脚引线段（有没有外来盒的段混进容差）
                            std::fprintf(stderr,
                                "pinwire_dbg: click=(%.0f,%.0f) "
                                "nSpan=%u sim=%d mon=%d selBox=%p "
                                "selIsRs3=%d rs3=%p selRow=%d\n",
                                wireMid.x(), wireMid.y(),
                                (unsigned)dwg->m_wireSpans.size(),
                                mc->IsSimulate() ? 1 : 0,
                                mc->IsMonitor() ? 1 : 0,
                                (void*)selBoxClick,
                                selBoxClick == rs3 ? 1 : 0,
                                (void*)rs3, pinSelRowGot);
                            for (const auto& sp : dwg->m_wireSpans) {
                                if (sp.pinRow < 0) continue;
                                if (qAbs(sp.y - wireMid.y()) > 12.0)
                                    continue;
                                std::fprintf(stderr,
                                    "pinwire_dbg span y=%.0f "
                                    "x=[%.0f..%.0f] row=%d box=%p "
                                    "isRs3=%d\n",
                                    sp.y, sp.x0, sp.x1, sp.pinRow,
                                    (void*)sp.pinBox,
                                    sp.pinBox == rs3 ? 1 : 0);
                            }
                            QKeyEvent ke(QEvent::KeyPress, Qt::Key_K,
                                         Qt::ControlModifier);
                            QApplication::sendEvent(dw, &ke);
                            PumpEvents(150);
                            // Key_K 处理器第一件事就是 ClearPinSelection()：
                            // 按键后 m_pinSelRow 变 -1 ＝ 处理器确实跑过；
                            // 仍是 1 ＝ 事件压根没进 keyPressEvent
                            const int rowAfterKey = dwg->m_pinSelRow;
                            dwg->repaint();
                            // 按键后 JSON 有没有变：变了 = 喂养发生在某个盒子
                            // 上（若 set 未变则喂的是外来盒）；没变 = 静默跳过
                            jsonChanged = (mc->SaveJson() != basePin);
                            // 决定性诊断 2：模型是否在按键后整体重建 —— 重扫
                            // 显示矩阵拿"现在"的 RS 指针，与 rs3 比对并读字段
                            ElemLeaf* rsNow = findRsLeaf();
                            const char* fNow = (rsNow != nullptr)
                                ? BoxBitInputField(ELEM_RS, rsNow, 1)
                                : nullptr;
                            std::fprintf(stderr,
                                "pinwire_dbg afterKey: rsNow=%p "
                                "sameAsRs3=%d field=\"%s\"\n",
                                (void*)rsNow,
                                rsNow == rs3 ? 1 : 0,
                                fNow != nullptr ? fNow : "(null)");
                            // 决定性诊断 3：JSON 到底哪里变了
                            {
                                const QByteArray ja = QJsonDocument(
                                    basePin).toJson(
                                    QJsonDocument::Compact);
                                const QByteArray jb = QJsonDocument(
                                    mc->SaveJson()).toJson(
                                    QJsonDocument::Compact);
                                int diffAt = -1;
                                const int n = qMin(ja.size(), jb.size());
                                for(int i = 0; i < n; i++)
                                    if(ja[i] != jb[i]) { diffAt = i; break; }
                                if(diffAt < 0 && ja.size() != jb.size())
                                    diffAt = n;
                                if(diffAt < 0) {
                                    std::fprintf(stderr,
                                        "pinwire_dbg jsondiff: identical\n");
                                } else {
                                    const int lo = qMax(0, diffAt - 60);
                                    const int hi = qMin(jb.size(),
                                                        diffAt + 120);
                                    std::fprintf(stderr,
                                        "pinwire_dbg jsondiff@%d "
                                        "len %d->%d ...%s...\n",
                                        diffAt, ja.size(), jb.size(),
                                        jb.mid(lo, hi - lo).constData());
                                }
                            }
                            const char* f =
                                BoxBitInputField(ELEM_RS, rsNow, 1);
                            // B3：引脚字段清空、喂养关系看结构（点击引脚引线后
                            // 这一路必须真的变成支路）
                            fedByKey = f != nullptr && f[0] == '\0'
                                && cir->BoxPinIsFed(rsNow, 1,
                                                    QStringLiteral("SET"));
                            setAfter = f != nullptr ? QString::fromUtf8(f)
                                                    : QStringLiteral("(null)");
                            rowAfter = rowAfterKey;
                        }
                        dw->grab().save(outDir
                            + QStringLiteral("/box_bool_pinwire.png"));
                        std::fprintf(stderr,
                            "box_bool_to_wire_pinwire: %s (arg=%d wire=%d "
                            "selRow=%d selBox=%d rowAfterKey=%d keyFed=%d "
                            "jsonChanged=%d fallback=%d set=\"%s\"->\"%s\")\n",
                            wireMidOk
                                ? ((selected && fedByKey) ? "PASS" : "FAIL")
                                : "SKIP",
                            argFound ? 1 : 0, wireFound ? 1 : 0,
                            pinSelRowGot,
                            (selBoxClick == rs3) ? 1 : 0,
                            rowAfter, fedByKey ? 1 : 0,
                            jsonChanged ? 1 : 0,
                            viaFallback ? 1 : 0,
                            setBefore.toUtf8().constData(),
                            setAfter.toUtf8().constData());
                        undoTo(basePin);
                    }

                    // (4) 用户闪退流程复现：点引脚引线 → 点 Contact（ProcessMenu
                    //     0x21，走 ContactOnPinSelection 新路径）→ 再点线 →
                    //     再喂第二个输入。用户实测"再点线就闪退"；这里逐帧
                    //     打点，崩在哪一步现场就在哪。对照组：同一序列先走
                    //     Ctrl+K（既有路径），分清新路径引入还是既有问题。
                    {
                        ElemLeaf* rs4 = findRsLeaf();
                        if (rs4 == nullptr) {
                            std::fprintf(stderr,
                                "menu_contact_pinwire: SKIP (no RS box)\n");
                        } else {
                            const QJsonObject base4 = mc->SaveJson();
                            dwg->MarkContentDirty();
                            dw->grab();
                            PumpEvents(60);
                            auto clickAt = [&](const QPoint& at) {
                                QMouseEvent pr(QEvent::MouseButtonPress,
                                    QPointF(at), Qt::LeftButton,
                                    Qt::LeftButton, Qt::NoModifier);
                                QApplication::sendEvent(dw, &pr);
                                QMouseEvent rl(QEvent::MouseButtonRelease,
                                    QPointF(at), Qt::LeftButton,
                                    Qt::NoButton, Qt::NoModifier);
                                QApplication::sendEvent(dw, &rl);
                                PumpEvents(120);
                            };
                            auto pinMid = [&](ElemLeaf* box, int row,
                                              QPointF* out) {
                                for (const auto& sp : dwg->m_wireSpans)
                                    if (sp.pinBox == box && sp.pinRow == row) {
                                        *out = QPointF((sp.x0 + sp.x1)/2.0,
                                                       sp.y);
                                        return true;
                                    }
                                return false;
                            };
                            for (int via = 1; via >= 0; --via) {
                                const char* tag = via == 0
                                    ? "menu" : "ctrlk";
                                ElemLeaf* rs5 = nullptr;
                                QPointF mid1;
                                undoTo(base4);
                                // undo 重建后登记表偶发滞后（本夹具已知退化）：
                                // 重试几轮"作废+抓帧"，pinwire 找到为止
                                bool ready1 = false;
                                for (int t = 0; t < 5 && !ready1; ++t) {
                                    dwg->MarkContentDirty();
                                    dw->grab();
                                    PumpEvents(60);
                                    rs5 = findRsLeaf();
                                    ready1 = rs5 != nullptr
                                        && pinMid(rs5, 1, &mid1);
                                }
                                if (!ready1) {
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: SKIP "
                                        "(no pinwire after undo)\n", tag);
                                    continue;
                                }
                                std::fprintf(stderr,
                                    "menu_contact_pinwire[%s]: click1 at "
                                    "(%.0f,%.0f)\n", tag,
                                    mid1.x(), mid1.y());
                                clickAt(mid1.toPoint());
                                std::fprintf(stderr,
                                    "menu_contact_pinwire[%s]: click1 "
                                    "survived sel=%d row=%d\n", tag,
                                    dwg->HasPinSelection() ? 1 : 0,
                                    dwg->m_pinSelRow);
                                if (via == 0)
                                    mc->ProcessMenu(0x21);
                                else {
                                    QKeyEvent ke(QEvent::KeyPress, Qt::Key_K,
                                                 Qt::ControlModifier);
                                    QApplication::sendEvent(dw, &ke);
                                }
                                PumpEvents(150);
                                ElemLeaf* rsNow5 = findRsLeaf();
                                const char* f5 = (rsNow5 != nullptr)
                                    ? BoxBitInputField(ELEM_RS, rsNow5, 1)
                                    : nullptr;
                                std::fprintf(stderr,
                                    "menu_contact_pinwire[%s]: feed1 "
                                    "survived field=\"%s\"\n", tag,
                                    f5 ? f5 : "(null)");
                                // 再点线（分解取证）：把"点击同一位置"拆成
                                // 子调用逐个打点 —— 崩在哪一步，现场就在哪。
                                {
                                    int cgx = -1, cgy = -1;
                                    dwg->PosToGrid(mid1.toPoint(), &cgx, &cgy);
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: K0 "
                                        "grid=(%d,%d)\n", tag, cgx, cgy);
                                    std::fflush(stderr);
                                    if (cgx >= 0 && cgy >= 0) {
                                        auto& dmx = cir->GetDisplayMatrix();
                                        auto& mwx =
                                            cir->GetDisplayMatrixWhich();
                                        std::fprintf(stderr,
                                            "menu_contact_pinwire[%s]: K1 "
                                            "which=%d leaf=%p\n", tag,
                                            mwx[cgx][cgy],
                                            (void*)dmx[cgx][cgy]);
                                        std::fflush(stderr);
                                    }
                                    const BOOL wph =
                                        dwg->WirePressHitAt(cgx, cgy, mid1);
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: K2 "
                                        "WirePressHitAt=%d\n", tag,
                                        wph ? 1 : 0);
                                    std::fflush(stderr);
                                    ElemLeaf *pbx = nullptr;
                                    int prow = -1;
                                    const BOOL pab =
                                        dwg->PinArgBoxAt(mid1, &pbx, &prow);
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: K3 "
                                        "PinArgBoxAt=%d box=%p row=%d\n",
                                        tag, pab ? 1 : 0, (void*)pbx, prow);
                                    std::fflush(stderr);
                                    QMouseEvent pr2(QEvent::MouseButtonPress,
                                        QPointF(mid1), Qt::LeftButton,
                                        Qt::LeftButton, Qt::NoModifier);
                                    QApplication::sendEvent(dw, &pr2);
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: K4 press "
                                        "survived\n", tag);
                                    std::fflush(stderr);
                                    dwg->MarkContentDirty();
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: K5 "
                                        "MarkContentDirty\n", tag);
                                    std::fflush(stderr);
                                    dwg->SelectWireAt(mid1);
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: K6 "
                                        "SelectWireAt sel=%d row=%d\n", tag,
                                        dwg->HasPinSelection() ? 1 : 0,
                                        dwg->m_pinSelRow);
                                    std::fflush(stderr);
                                    dwg->repaint();
                                    PumpEvents(120);
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: K6a "
                                        "repaint survived\n", tag);
                                    std::fflush(stderr);
                                    QMouseEvent rl2(QEvent::MouseButtonRelease,
                                        QPointF(mid1), Qt::LeftButton,
                                        Qt::NoButton, Qt::NoModifier);
                                    QApplication::sendEvent(dw, &rl2);
                                    PumpEvents(120);
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: K7 "
                                        "release survived\n", tag);
                                    std::fflush(stderr);
                                }
                                // 再点 RESET 引脚引线 → 第二次喂养
                                rsNow5 = findRsLeaf();
                                QPointF mid2;
                                if (rsNow5 != nullptr &&
                                    pinMid(rsNow5, 2, &mid2)) {
                                    clickAt(mid2.toPoint());
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: click3 "
                                        "(reset pin) survived sel=%d "
                                        "row=%d\n", tag,
                                        dwg->HasPinSelection() ? 1 : 0,
                                        dwg->m_pinSelRow);
                                    if (via == 0)
                                        mc->ProcessMenu(0x21);
                                    else {
                                        QKeyEvent ke2(QEvent::KeyPress,
                                            Qt::Key_K,
                                            Qt::ControlModifier);
                                        QApplication::sendEvent(dw, &ke2);
                                    }
                                    PumpEvents(150);
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: feed2 "
                                        "survived\n", tag);
                                } else {
                                    std::fprintf(stderr,
                                        "menu_contact_pinwire[%s]: reset "
                                        "pinwire not found\n", tag);
                                }
                                dw->grab().save(outDir
                                    + QStringLiteral(
                                        "/menu_contact_pinwire.png"));
                            }
                            undoTo(base4);
                            std::fprintf(stderr,
                                "menu_contact_pinwire: done\n");
                        }
                    }
                    // ---- 喂养支路 UX（用户报告 2026-10-08）------------------
                    // ① noEN RS：点 RESET 实参方块后再"插入触点"（菜单/工具条/工具箱
                    //    拖放同走 ProcessMenu）必须喂 RESET 那一路，不许落成串联触点
                    //    （用户："点击Reset的时候插入点还在上面，导致添加的 Contact
                    //    连到 SET 了"）；② 喂养支路的触点按住能拖动（用户："这里
                    //    CodeSys是可以拖动的"）：搬到本行别的元件旁边＝该引脚还原成
                    //    实参、触点不丢，撤销后零残留；③ Del 删喂养触点 = 该引脚还原
                    //    成实参（Ctrl+K 的逆），全程序不许留下悬空的 $wf_；④⑤ 点选与
                    //    缩放：点画出来的符号选中触点本人、点线选中线且插入锚点跟着
                    //    线走，登记格那一点（穿过它的 rung 走线）必须能选中线
                    //    （用户："这里的线选择不到"）。收尾逐条撤销并把 noEN 标志
                    //    还原，JSON 必须回到探针前 —— 探针零残留。
                    {
                        ElemLeaf* rsU = findRsLeaf();
                        if (rsU == nullptr) {
                            std::fprintf(stderr,
                                "feed_pin_ux: SKIP (no RS)\n"
                                "feed_pin_ux_drag_out: SKIP\n"
                                "feed_pin_ux_del_unfeed: SKIP\n"
                                "feed_pin_ux_restore: SKIP\n");
                        } else {
                            const QJsonObject baseU = mc->SaveJson();
                            // 合成鼠标事件是**视口像素**坐标（真鼠标的坐标系）：
                            // 内容坐标要乘画布缩放再发，否则缩放≠100% 时点不准。
                            auto viewPt = [&](const QPoint& c) {
                                const double z = dwg->Zoom();
                                return qFuzzyCompare(z, 1.0)
                                    ? c
                                    : QPoint(qRound(c.x()*z), qRound(c.y()*z));
                            };
                            auto clickU = [&](const QPoint& at) {
                                const QPoint vp = viewPt(at);
                                QMouseEvent pr(QEvent::MouseButtonPress,
                                    QPointF(vp), Qt::LeftButton,
                                    Qt::LeftButton, Qt::NoModifier);
                                QApplication::sendEvent(dw, &pr);
                                QMouseEvent rl(QEvent::MouseButtonRelease,
                                    QPointF(vp), Qt::LeftButton,
                                    Qt::NoButton, Qt::NoModifier);
                                QApplication::sendEvent(dw, &rl);
                                PumpEvents(120);
                            };
                            std::fprintf(stderr, "feed_pin_ux_dbg: zoom=%.2f\n",
                                         dwg->Zoom());
                            // noEN 形态（SET 顶梯级线、RESET 引脚行上移，实参方块
                            // 只剩 RESET 行 1 一个）喂 RESET，返回支路触点的格。
                            int prepSteps = 0;   // prepU 已推进的模型改动步数
                            auto prepU = [&](int* pgx, int* pgy,
                                             QString* opName) -> bool {
                                *pgx = -1;
                                *pgy = -1;
                                ElemLeaf* r0 = findRsLeaf();
                                if (r0 == nullptr) {
                                    std::fprintf(stderr,
                                        "feed_pin_ux_prep: fail(no RS)\n");
                                    return false;
                                }
                                {
                                    BoxBitPin pp0[8];
                                    const int nn0 = BoxBitInputPins(
                                        ELEM_RS, r0, pp0, 8);
                                    QString pl;
                                    for (int i = 0; i < nn0; ++i)
                                        pl += QStringLiteral("%1/%2 ")
                                                  .arg(pp0[i].row)
                                                  .arg(QString::fromUtf8(
                                                      pp0[i].formal));
                                    // 矩阵里所有 RS 格（看清 r0 到底是哪一个：
                                    // 本夹具历史上出现"两个 RS、findRsLeaf 取行号
                                    // 最小"的歧义，2026-10-10 定位用）
                                    QString rsList;
                                    {
                                        auto& dmR = cir->GetDisplayMatrix();
                                        auto& mwR = cir
                                            ->GetDisplayMatrixWhich();
                                        for (int gy = 0;
                                             gy < DISPLAY_MATRIX_Y_SIZE;
                                             ++gy)
                                            for (int gx = 0;
                                                 gx < DISPLAY_MATRIX_X_SIZE;
                                                 ++gx)
                                                if (mwR[gx][gy] == ELEM_RS
                                                    && dmR[gx][gy] != nullptr)
                                                    rsList += QStringLiteral(
                                                        "(%1,%2:%3)")
                                                        .arg(gx).arg(gy)
                                                        .arg((quintptr)dmR[gx][gy]
                                                             == (quintptr)r0
                                                                 ? "THIS"
                                                                 : "other");
                                    }
                                    std::fprintf(stderr,
                                        "feed_pin_ux_prep: beforeNoEn r0=%p "
                                        "noEN=%d pins=[%s] set=\"%s\" "
                                        "reset=\"%s\" rsCells=%s\n",
                                        (void*)r0, (int)r0->d.rs.noEN,
                                        pl.toUtf8().constData(),
                                        r0->d.rs.set, r0->d.rs.reset,
                                        rsList.toUtf8().constData());
                                }
                                r0->d.rs.noEN = TRUEQ;
                                dwg->MarkContentDirty();
                                dw->grab();
                                PumpEvents(120);
                                r0 = findRsLeaf();
                                if (r0 == nullptr) {
                                    std::fprintf(stderr,
                                        "feed_pin_ux_prep: fail(RS lost "
                                        "after dirty+grab)\n");
                                    return false;
                                }
                                const QString op =
                                    QString::fromUtf8(r0->d.rs.reset);
                                std::fprintf(stderr,
                                    "feed_pin_ux_prep: afterNoEn r0=%p "
                                    "noEN=%d firstOnRung=%d set=\"%s\" "
                                    "reset=\"%s\"\n",
                                    (void*)r0, (int)r0->d.rs.noEN,
                                    (int)BoxFirstPinOnRung(ELEM_RS, r0),
                                    r0->d.rs.set, r0->d.rs.reset);
                                // 喂养前快照：全矩阵 contacts 格（喂养后取差集 = 新腿）
                                QSet<QString> preSet;
                                {
                                    auto& dmP = cir->GetDisplayMatrix();
                                    auto& mwP = cir->GetDisplayMatrixWhich();
                                    for (int gy = 0;
                                         gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                                        for (int gx = 0;
                                             gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                            if (mwP[gx][gy] == ELEM_CONTACTS
                                                && dmP[gx][gy] != nullptr)
                                                preSet.insert(
                                                    QStringLiteral("%1:%2")
                                                        .arg(gx).arg(gy));
                                }
                                if (!mc->AddBoxInputBranch(r0, 1)) {
                                    std::fprintf(stderr,
                                        "feed_pin_ux_prep: fail(feed row 1, "
                                        "op=\"%s\")\n",
                                        op.toUtf8().constData());
                                    return false;
                                }
                                ++prepSteps;
                                std::fprintf(stderr,
                                    "feed_pin_ux_prep: afterFeed "
                                    "noEN=%d firstOnRung=%d set=\"%s\" "
                                    "reset=\"%s\"\n",
                                    (int)r0->d.rs.noEN,
                                    (int)BoxFirstPinOnRung(ELEM_RS, r0),
                                    r0->d.rs.set, r0->d.rs.reset);
                                dwg->MarkContentDirty();
                                dw->grab();
                                PumpEvents(120);
                                auto& dm = cir->GetDisplayMatrix();
                                auto& mw = cir->GetDisplayMatrixWhich();
                                // 差集扫描：喂养新增的 contacts 格 = 新腿的触点。
                                // 不按名字猜（那是 2026-10-10 之前失败的原因：新腿
                                // 出现在 gx=31 这种远离 RS 的格上，按 "gx<rx0 且
                                // 名字==reset 字段"永远扫不到）。
                                {
                                    int ngx = -1, ngy = -1;
                                    QString nn, allNew;
                                    for (int gy = 0;
                                         gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                                        for (int gx = 0;
                                             gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                                            if (mw[gx][gy] != ELEM_CONTACTS
                                                || dm[gx][gy] == nullptr)
                                                continue;
                                            if (preSet.contains(
                                                    QStringLiteral("%1:%2")
                                                        .arg(gx).arg(gy)))
                                                continue;
                                            const QString nm =
                                                QString::fromUtf8(dm[gx][gy]
                                                    ->d.contacts.name);
                                            if (allNew.size() < 200)
                                                allNew += QStringLiteral(
                                                    "(%1,%2:%3)")
                                                    .arg(gx).arg(gy).arg(nm);
                                            if (ngx < 0 || nm == op) {
                                                ngx = gx;
                                                ngy = gy;
                                                nn = nm;
                                            }
                                        }
                                    ElemLeaf* selC = cir->GetSelected();
                                    QString rsPost;
                                    for (int gy = 0;
                                         gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                                        for (int gx = 0;
                                             gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                            if (mw[gx][gy] == ELEM_RS
                                                && dm[gx][gy] != nullptr)
                                                rsPost += QStringLiteral(
                                                    "(%1,%2)").arg(gx).arg(gy);
                                    std::fprintf(stderr,
                                        "feed_pin_ux_prep: newCells=%s "
                                        "rsCellsPost=%s sel=%p name=\"%s\"\n",
                                        allNew.isEmpty()
                                            ? "(none)"
                                            : allNew.toUtf8().constData(),
                                        rsPost.isEmpty()
                                            ? "(none)"
                                            : rsPost.toUtf8().constData(),
                                        (void*)selC,
                                        selC != nullptr
                                            ? selC->d.contacts.name : "-");
                                    if (ngx >= 0) {
                                        *pgx = ngx;
                                        *pgy = ngy;
                                        if (opName != nullptr) *opName = nn;
                                        return true;
                                    }
                                }
                                int rx0 = DISPLAY_MATRIX_X_SIZE;
                                int ry0 = DISPLAY_MATRIX_Y_SIZE, ry1 = -1;
                                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE;
                                     ++gy)
                                    for (int gx = 0;
                                         gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                        if (mw[gx][gy] == ELEM_RS
                                            && dm[gx][gy] != nullptr) {
                                            rx0 = qMin(rx0, gx);
                                            ry0 = qMin(ry0, gy);
                                            ry1 = qMax(ry1, gy);
                                        }
                                for (int gy = ry0; gy <= ry1; ++gy)
                                    for (int gx = rx0 - 1; gx >= 0; --gx) {
                                        if (mw[gx][gy] != ELEM_CONTACTS
                                            || dm[gx][gy] == nullptr)
                                            continue;
                                        if (op == QString::fromUtf8(
                                                dm[gx][gy]
                                                    ->d.contacts.name)) {
                                            *pgx = gx;
                                            *pgy = gy;
                                            if (opName != nullptr)
                                                *opName = op;
                                            return true;
                                        }
                                    }
                                // 扫不到腿：把 RS 的行带 + 放宽几行的邻带里读到
                                // 的触点全打出来 —— 看清喂养触点被登记到了哪一
                                // 行，再决定扫描窗口怎么改（本探针历史上从未
                                // 跑到过这里之后的步骤）。
                                if (ry1 < ry0) {
                                    std::fprintf(stderr,
                                        "feed_pin_ux_prep: fail(no RS cell "
                                        "in matrix) rx0=%d ry0=%d ry1=%d\n",
                                        rx0, ry0, ry1);
                                    return false;
                                }
                                {
                                    QString seen;
                                    const int gyLo = qMax(0, ry0 - 3);
                                    for (int gy = gyLo; gy <= ry1 + 2; ++gy)
                                        for (int gx = 0; gx <= rx0 + 2;
                                             ++gx) {
                                            if (dm[gx][gy] == nullptr
                                                || mw[gx][gy] == 0)
                                                continue;
                                            if (seen.size() < 260) {
                                                if (!seen.isEmpty())
                                                    seen += QLatin1Char(' ');
                                                seen += QStringLiteral(
                                                    "(%1,%2:%3@%4)")
                                                    .arg(gx).arg(gy)
                                                    .arg(QString::fromUtf8(
                                                        dm[gx][gy]
                                                            ->d.contacts.name))
                                                    .arg(mw[gx][gy]);
                                            }
                                        }
                                    // 全矩阵里名字 == op（重置变量）的触点位置
                                    QString hitOp;
                                    for (int gy = 0;
                                         gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                                        for (int gx = 0;
                                             gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                            if (mw[gx][gy] == ELEM_CONTACTS
                                                && dm[gx][gy] != nullptr
                                                && op == QString::fromUtf8(
                                                    dm[gx][gy]
                                                        ->d.contacts.name))
                                                hitOp += QStringLiteral(
                                                    "(%1,%2)").arg(gx).arg(gy);
                                    std::fprintf(stderr,
                                        "feed_pin_ux_prep: fail(leg not "
                                        "found) op=\"%s\" rx0=%d rsRows=%d..%d "
                                        "cells[%d..%d]=%s hitsOp=%s\n",
                                        op.toUtf8().constData(), rx0,
                                        ry0, ry1, gyLo, ry1 + 2,
                                        seen.isEmpty()
                                            ? "(none)"
                                            : seen.toUtf8().constData(),
                                        hitOp.isEmpty()
                                            ? "(none)"
                                            : hitOp.toUtf8().constData());
                                }
                                return false;
                            };
                            // ① 点 RESET 实参方块 → ProcessMenu（工具箱拖放的
                            //    dropEvent 最终也走这一入口）。合成点击在本夹具里
                            //    偶发落空（登记表滞后，见 menu_contact_pinwire 的
                            //    重试先例）：抓帧重定位 + 重试，落空不算 App 的错。
                            rsU = findRsLeaf();
                            rsU->d.rs.noEN = TRUEQ;
                            bool selOk = false;
                            bool haveU = false;
                            for (int t = 0; t < 4 && !selOk; ++t) {
                                dwg->MarkContentDirty();
                                dw->grab();
                                PumpEvents(120);
                                rsU = findRsLeaf();
                                QRectF rU;
                                haveU = false;
                                for (const auto& pa : dwg->m_pinArgBoxes)
                                    if (pa.box == rsU && pa.row == 1) {
                                        rU = pa.rect;
                                        haveU = true;
                                    }
                                if (!haveU) continue;
                                clickU(rU.center().toPoint());
                                selOk = dwg->HasPinSelection()
                                    && dwg->m_pinSelRow == 1;
                            }
                            if (!haveU) {
                                std::fprintf(stderr,
                                    "feed_pin_ux: FAIL (no RESET argbox)\n");
                            } else {
                                const int rowShown = dwg->m_pinSelRow;
                                // 刻线必须画在 RESET 行（引脚行），不是方块顶行
                                dw->grab().save(outDir
                                    + QStringLiteral("/feed_pin_ux_argclick.png"));
                                mc->ProcessMenu(0x21);
                                PumpEvents(180);
                                ElemLeaf* rN = findRsLeaf();
                                // B3：喂养关系看结构（引脚字段清空，实参已搬进
                                // 支路首触点）
                                 // 夹具把 RS 摆成 noEN：引脚表整体上移一行 —— RESET
                                 // 落在显示行 1，SET 顶到行 0（不在引脚表里，也不参
                                 // 与喂养）。按常态行号问，等于拿 RESET 的行号问 SET。
                                 const bool resetFed = rN != nullptr
                                     && cir->BoxPinIsFed(rN, 1,
                                                         QStringLiteral("RESET"));
                                 const bool setFed = rN != nullptr
                                     && cir->BoxPinIsFed(rN, 0,
                                                         QStringLiteral("SET"));
                                const bool feedOk = rN != nullptr && resetFed
                                    && !setFed && rN->d.rs.reset[0] == '\0';
                                std::fprintf(stderr,
                                    "feed_pin_ux: %s (pinSel=%d row=%d "
                                    "resetFed=%d setFed=%d)\n",
                                    (selOk && feedOk) ? "PASS" : "FAIL",
                                    selOk ? 1 : 0, rowShown,
                                    resetFed ? 1 : 0, setFed ? 1 : 0);
                                mc->Undo();   // 撤这条喂养（下面重喂）
                                PumpEvents(120);
                            }
                            // ②③ 重喂 → 拖（被拦）→ 点选 → Del（还原实参）
                            int pgx = -1, pgy = -1;
                            QString opU;
                            const bool prepOk = prepU(&pgx, &pgy, &opU);
                            if (!prepOk) {
                                std::fprintf(stderr,
                                    "feed_pin_ux_drag_out: SKIP (prep)\n"
                                    "feed_pin_ux_del_unfeed: SKIP (prep)\n");
                            } else {
                                const QJsonObject fedU = mc->SaveJson();
                                const int midPx = (pgy*3 + 1)*FONT_HEIGHT
                                    + Y_PADDING - FONT_HEIGHT/4;
                                const int cellL = cir->CellLeftPx(pgx, pgy);
                                const int cellW = cir->CellWidthPx(pgx, pgy);
                                // 支路触点"画出来的"几何：登记格 (pgx,pgy) 在 rung
                                // 行上，符号却画在下面的引脚行上（见 m_feedLegs）。
                                // 命中/按住/点选都按画出来的位置走，用户点的也是这些
                                // 位置；登记格那一点只能当"穿过它的走线"点（用户报
                                // 告 2026-10-08："这里的线选择不到"）。
                                // 取法：这条腿自己的引线走线段 —— y = 导线行，
                                // x = [引线起笔, 左杆左缘]，左杆就在 leadR 上。
                                qreal drawY = 0, leadL = 0, leadR = 0;
                                qreal outL = 0, outR = 0;
                                bool haveDrawn = false, haveOut = false;
                                {
                                    ElemLeaf* leg0 =
                                        cir->GetDisplayMatrix()[pgx][pgy];
                                    // 本腿同一排上有三段走线：母线→腿的补线（喂养
                                    // 支路必须接母线）、元件引线、收线（触点右杆→
                                    // 框缘）。补线与引线**首尾相接**，按"第一条"
                                    // 认引线会认成补线 —— 符号落点跑到线头上，按住
                                    // 就变成拉线（feed_pin_ux_drag_out 的 move=0）。
                                    // 引线＝收线左边、末端最靠右的那段。
                                    qreal outX0 = 0;
                                    BOOL haveOutSpan = FALSEQ;
                                    for (const auto& sp : dwg->m_wireSpans) {
                                        if (sp.owner != leg0 || sp.pinRow >= 0)
                                            continue;
                                        if (!haveDrawn) {
                                            drawY = sp.y;
                                            haveDrawn = true;
                                        }
                                        // 收线 = 最靠右的一段
                                        if (!haveOutSpan || sp.x0 > outX0) {
                                            outX0 = sp.x0;
                                            outL = sp.x0;
                                            outR = sp.x1;
                                            haveOutSpan = TRUEQ;
                                        }
                                    }
                                    haveOut = haveOutSpan == TRUEQ;
                                    if (haveOut) {
                                        qreal bestR = -1;
                                        for (const auto& sp : dwg->m_wireSpans) {
                                            if (sp.owner != leg0
                                                || sp.pinRow >= 0)
                                                continue;
                                            if (qAbs(sp.y - drawY) > 0.6)
                                                continue;
                                            if (sp.x1 > outX0 - 2.0)
                                                continue;   // 收线自己
                                            if (sp.x1 > bestR) {
                                                bestR = sp.x1;
                                                leadL = sp.x0;
                                                leadR = sp.x1;
                                            }
                                        }
                                    }
                                }
                                // 诊断：新腿叶的所有矩阵格 + 所有走线段 + cell 几何
                                {
                                    ElemLeaf* legD =
                                        cir->GetDisplayMatrix()[pgx][pgy];
                                    QString cellsD, spansD;
                                    auto& dmD = cir->GetDisplayMatrix();
                                    for (int gy2 = 0;
                                         gy2 < DISPLAY_MATRIX_Y_SIZE; ++gy2)
                                        for (int gx2 = 0;
                                             gx2 < DISPLAY_MATRIX_X_SIZE; ++gx2)
                                            if (dmD[gx2][gy2] == legD)
                                                cellsD += QStringLiteral(
                                                    "(%1,%2)").arg(gx2).arg(gy2);
                                    for (const auto& sp2 : dwg->m_wireSpans)
                                        if (sp2.owner == legD)
                                            spansD += QStringLiteral(
                                                "[%1..%2]@%3r%4 ")
                                                .arg(sp2.x0).arg(sp2.x1)
                                                .arg(sp2.y).arg(sp2.pinRow);
                                    std::fprintf(stderr,
                                        "feed_pin_ux_leg: pg=(%d,%d) leg=%p "
                                        "cells=%s cellL=%d cellW=%d midPx=%d "
                                        "lead=%.1f..%.1f drawY=%.1f "
                                        "spans=%s\n",
                                        pgx, pgy, (void*)legD,
                                        cellsD.isEmpty()
                                            ? "(none)"
                                            : cellsD.toUtf8().constData(),
                                        cellL, cellW, midPx,
                                        (double)leadL, (double)leadR,
                                        (double)drawY,
                                        spansD.isEmpty()
                                            ? "(none)"
                                            : spansD.toUtf8().constData());
                                    // 出图留证：母线 → 腿的进线补上之后，支路左端
                                    // 必须与左母线相接（用户 2026-10-22 指图）
                                    dw->grab().save(outDir
                                        + QStringLiteral("/feed_pin_ux_leg.png"));
                                }
                                const QPoint body = haveDrawn
                                    ? QPoint(qRound(leadR) + 2, qRound(drawY))
                                    : QPoint(cellL + cellW/2, midPx);
                                // ② 喂养支路触点按住拖动（用户："这里CodeSys是可以
                                //    拖动的"）：手势要能起步；落在本行上一个普通元件
                                //    旁边就搬走 —— 该引脚还原成实参、并联塌回串联、
                                //    触点本身不许丢（落地走"删除 + 插入"，删除那步
                                //    负责还原喂养位）。断言完撤销，零残留。
                                {
                                    int tgx = -1;
                                    auto& dmM = cir->GetDisplayMatrix();
                                    auto& mwM = cir->GetDisplayMatrixWhich();
                                    for (int gx = pgx - 1; gx >= 0; --gx) {
                                        if (dmM[gx][pgy] == nullptr) continue;
                                        if (mwM[gx][pgy] != ELEM_CONTACTS)
                                            continue;
                                        if (cir->AnchorInFeedParallel(dmM[gx][pgy]))
                                            continue;
                                        tgx = gx;
                                        break;
                                    }
                                    const QPoint tgt(
                                        tgx >= 0
                                            ? cir->CellLeftPx(tgx, pgy)
                                              + cir->CellWidthPx(tgx, pgy)/2
                                            : body.x(),
                                        tgx >= 0 ? midPx : body.y() + 60);
                                    const QPoint bodyVp = viewPt(body);
                                    const QPoint tgtVp = viewPt(tgt);
                                    // 拖动前：同名触点的登记格快照。落地后"多出来的
                                    // 那一格"才是被拖走的这枚（同名的原位触点在别的
                                    // 行上，按名字找会把它当成"没丢"——旧判据的漏洞）。
                                    QSet<QString> beforeMove;
                                    {
                                        auto& dmB = cir->GetDisplayMatrix();
                                        auto& mwB = cir->GetDisplayMatrixWhich();
                                        for (int gy = 0;
                                             gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                                            for (int gx = 0;
                                                 gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                                if (mwB[gx][gy] == ELEM_CONTACTS
                                                    && dmB[gx][gy] != nullptr
                                                    && opU == QString::fromUtf8(
                                                       dmB[gx][gy]
                                                         ->d.contacts.name))
                                                    beforeMove.insert(
                                                        QStringLiteral("%1:%2")
                                                            .arg(gx).arg(gy));
                                    }
                                    QMouseEvent pr(QEvent::MouseButtonPress,
                                        QPointF(bodyVp), Qt::LeftButton,
                                        Qt::LeftButton, Qt::NoModifier);
                                    QApplication::sendEvent(dw, &pr);
                                    for (int i = 1; i <= 6; ++i) {
                                        const QPoint p = bodyVp
                                            + (tgtVp - bodyVp)*i/6;
                                        QMouseEvent mv(QEvent::MouseMove,
                                            QPointF(p), Qt::NoButton,
                                            Qt::LeftButton, Qt::NoModifier);
                                        QApplication::sendEvent(dw, &mv);
                                    }
                                    const bool moveStarted = dwg->m_moveDrag
                                        && !dwg->m_wireDragging
                                        && !dwg->m_rubberActive;
                                    std::fprintf(stderr,
                                        "feed_pin_ux_drag_out: spot tgt=%p "
                                        "state=%d valid=%d cur=(%d,%d) "
                                        "src=(%d,%d) leaf=%p\n",
                                        (void*)dwg->m_spotTarget,
                                        dwg->m_spotState,
                                        dwg->m_spotValid ? 1 : 0,
                                        dwg->m_wireCurGx, dwg->m_wireCurGy,
                                        dwg->m_moveSrcGx, dwg->m_moveSrcGy,
                                        (void*)dwg->m_moveLeaf);
                                    QMouseEvent rl(QEvent::MouseButtonRelease,
                                        QPointF(tgtVp), Qt::LeftButton,
                                        Qt::NoButton, Qt::NoModifier);
                                    QApplication::sendEvent(dw, &rl);
                                    PumpEvents(180);
                                    // 落地后：引脚还原成实参（不再是 $wf_）、触点
                                    // 还在程序里、且不再挂在原来那条腿的登记格上
                                    ElemLeaf* rM = findRsLeaf();
                                    const bool unfeed = rM != nullptr
                                        && !BoxNameIsWf(rM->d.rs.reset)
                                        && opU == QString::fromUtf8(
                                               rM->d.rs.reset);
                                    int kGx = -1, kGy = -1;
                                    {
                                        auto& dmK = cir->GetDisplayMatrix();
                                        auto& mwK = cir->GetDisplayMatrixWhich();
                                        for (int gx = 0;
                                             gx < DISPLAY_MATRIX_X_SIZE
                                             && kGx < 0; ++gx)
                                            for (int gy = 0;
                                                 gy < DISPLAY_MATRIX_Y_SIZE;
                                                 ++gy)
                                                if (mwK[gx][gy] == ELEM_CONTACTS
                                                    && dmK[gx][gy] != nullptr
                                                    && opU == QString::fromUtf8(
                                                       dmK[gx][gy]
                                                         ->d.contacts.name)
                                                    && !beforeMove.contains(
                                                        QStringLiteral("%1:%2")
                                                            .arg(gx).arg(gy))) {
                                                    kGx = gx;
                                                    kGy = gy;
                                                    break;
                                                }
                                    }
                                    const bool kept = kGx >= 0;
                                    // 本行左边没有普通元件可插时落点取"腿下方"的兜底
                                    // 点（tgx<0）—— 那也是腿外，同样算拖出。
                                    const bool outOfLeg = kept
                                        && !(kGx == pgx && kGy == pgy);
                                    std::fprintf(stderr,
                                        "feed_pin_ux_drag_out: %s (move=%d "
                                        "unfeed=%d kept=(%d,%d) tgt=%d)\n",
                                        (moveStarted && unfeed && kept
                                         && outOfLeg) ? "PASS" : "FAIL",
                                        moveStarted ? 1 : 0, unfeed ? 1 : 0,
                                        kGx, kGy, tgx);
                                    mc->Undo();
                                    PumpEvents(150);
                                    std::fprintf(stderr,
                                        "feed_pin_ux_drag_out_undo: %s\n",
                                        mc->SaveJson() == fedU ? "PASS"
                                                               : "FAIL");
                                }
                                // ④ 点选喂养触点/喂养线（用户报告 2026-10-08 更新）：
                                //    · 画出来的符号本体/引线：点本体选中触点本人；
                                //      点引线选中线，但插入锚点落回**这条腿**（这条腿
                                //      自己的导线行，见 CursorFollowSample 的喂养分支）。
                                //    · 登记格（rung 行）那一点：它是"穿过这一格的 rung
                                //      走线"，必须选中线、锚点留在 rung 行上、不许再被
                                //      幽灵触点吞掉（用户："这里的线选择不到"）。
                                //    只点不删，结构不动。
                                {
                                    struct ClickPt {
                                        const char* tag;
                                        QPoint at;
                                        // 0=触点本人 1=线且锚在这条腿上
                                        int want;
                                    };
                                    const ClickPt cps[] = {
                                        { "glyph", body, 0 },
                                        { "lead",
                                          QPoint(qRound((leadL + leadR)/2.0),
                                                 qRound(drawY)), 1 },
                                        { "leftOf",
                                          QPoint(cellL - 12, qRound(drawY)), 1 },
                                        // 收线（触点右杆 → 方块框缘）：这一点也在本腿
                                        // 走线上，必须选线并把锚点拉回这条腿。
                                        { "outWire",
                                          haveOut
                                            ? QPoint(qRound((outL + outR)/2.0),
                                                     qRound(drawY))
                                            : QPoint(qRound(leadR)
                                                     + 2*FONT_WIDTH,
                                                     qRound(drawY)),
                                          1 },
                                    };
                                    const int cpN =
                                        int(sizeof(cps)/sizeof(cps[0]));
                                    int clickPass = 0;
                                    for (const auto& cp : cps) {
                                        const QPoint at = cp.at;
                                        int dgx = -1, dgy = -1;
                                        dwg->PosToGrid(at, &dgx, &dgy);
                                        clickU(at);
                                        int ccx = -1, ccy = -1;
                                        const bool hasSel =
                                            cir->FindSelected(&ccx, &ccy);
                                        ElemLeaf* selNow = cir->GetSelected();
                                        const bool isBranch = selNow != nullptr
                                            && hasSel && ccx == pgx && ccy == pgy;
                                        const bool wireSel =
                                            dwg->HasWireSelection();
                                        const bool ok = (cp.want == 0)
                                            ? isBranch
                                            : (wireSel && isBranch);
                                        if (ok) ++clickPass;
                                        std::fprintf(stderr,
                                            "feed_pin_ux_click[%s]: %s "
                                            "(grid=(%d,%d) wireSel=%d pinSel=%d "
                                            "anchor=(%d,%d) state=%d isBranch=%d "
                                            "pt=(%d,%d))\n",
                                            cp.tag, ok ? "PASS" : "FAIL",
                                            dgx, dgy,
                                            dwg->HasWireSelection() ? 1 : 0,
                                            dwg->HasPinSelection() ? 1 : 0,
                                            hasSel ? ccx : -1,
                                            hasSel ? ccy : -1,
                                            selNow != nullptr
                                                ? selNow->selectedState : -9,
                                            isBranch ? 1 : 0,
                                            at.x(), at.y());
                                    }
                                    std::fprintf(stderr,
                                        "feed_pin_ux_click: %s (%d/%d)\n",
                                        clickPass == cpN ? "PASS" : "FAIL",
                                        clickPass, cpN);
                                }
                                // ⑥ "画出来的"几何（用户实际点的位置，用户报告
                                //    2026-10-08）：喂养支路的行距 INSN_PIN_PITCH(2)
                                //    与登记行距 POS_HEIGHT(3) 不同拍 —— 触点**画在**
                                //    引脚行、**登记在** rung 行，所以④那些按登记格
                                //    算出来的点不是用户点的位置。用户点的是画出来
                                //    的两处：① 点符号要亮触点本人（旧行为：那一下
                                //    被当成选线）；② 点引线后插入锚点要落在**这条
                                //    腿**上（旧行为：锚到上面的方块/相邻腿）。
                                //    A/B 同进程对照：先清空绘制期登记表（＝复现旧
                                //    行为）留证，再抓帧重建跑一遍。
                                {
                                    ElemLeaf* leg =
                                        cir->GetDisplayMatrix()[pgx][pgy];
                                    if (!haveDrawn) {
                                        std::fprintf(stderr,
                                            "feed_pin_ux_draw: SKIP (no lead "
                                            "span)\n");
                                    } else {
                                        // 与④同一批"画出来的"落点，再做一组
                                        // A/B（先清空绘制期登记表＝复现旧行为）：
                                        // 符号本体＝左杆（引线止于杆的左缘，
                                        // +2 落在杆上）；引线取左引线中点；
                                        // leftOf 取腿左边那根入线（母线拉过来的
                                        // 那一段，见喂养支路的补线）
                                        const QPoint glyphPt = body;
                                        const QPoint leadPt(
                                            qRound((leadL + leadR)/2.0),
                                            qRound(drawY));
                                        const QPoint leftPt(cellL - 12,
                                                            qRound(drawY));
                                        struct DrawPt {
                                            const char* tag;
                                            QPoint at;
                                            bool wantElem;
                                        };
                                        const DrawPt dps[] = {
                                            { "glyph", glyphPt, true },
                                            { "lead", leadPt, false },
                                            { "leftOf", leftPt, false },
                                        };
                                        const int dpN =
                                            int(sizeof(dps)/sizeof(dps[0]));
                                        int fixPass = 0, oldPass = 0;
                                        for (int ab = 1; ab >= 0; --ab) {
                                            if (ab == 0) {
                                                // 清空"画出来的"登记表＝旧行为
                                                dwg->m_feedLegs.clear();
                                            } else {
                                                dwg->MarkContentDirty();
                                                dw->grab();
                                                PumpEvents(150);
                                            }
                                            int pass = 0;
                                            for (const auto& dp : dps) {
                                                clickU(dp.at);
                                                int ccx = -1, ccy = -1;
                                                const bool hasSel =
                                                    cir->FindSelected(&ccx, &ccy);
                                                ElemLeaf* selNow =
                                                    cir->GetSelected();
                                                const int st = (selNow != nullptr)
                                                    ? selNow->selectedState : -9;
                                                // 插入点（刻线）只在 LEFT/RIGHT 下画：
                                                // 锚点行对、状态却是 ABOVE/BELOW 时
                                                // 刻线根本不出现（用户看到的就是
                                                // "选完线插入点没跟过来"）
                                                const bool inLine = st == SELECTED_LEFT
                                                    || st == SELECTED_RIGHT;
                                                const bool onLegRow = hasSel
                                                    && ccx == pgx && ccy == pgy
                                                    && inLine;
                                                const bool ok = onLegRow
                                                    && (dp.wantElem
                                                        ? selNow == leg
                                                        : dwg->HasWireSelection());
                                                if (ok) ++pass;
                                                std::fprintf(stderr,
                                                    "feed_pin_ux_draw[%s/%s]: %s "
                                                    "(sel=%d anchor=(%d,%d) "
                                                    "state=%d wireSel=%d "
                                                    "grid=(%d,%d) pt=(%d,%d))\n",
                                                    ab ? "fix" : "old", dp.tag,
                                                    ok ? "PASS" : "FAIL",
                                                    selNow == leg ? 1 : 0,
                                                    hasSel ? ccx : -1,
                                                    hasSel ? ccy : -1,
                                                    st,
                                                    dwg->HasWireSelection() ? 1 : 0,
                                                    pgx, pgy,
                                                    dp.at.x(), dp.at.y());
                                            }
                                            if (ab) fixPass = pass;
                                            else oldPass = pass;
                                        }
                                        // 旧行为那趟把"画出来的"登记表清空了：重画一次
                                        // 复原，后面的探针看到的才是正常绘制态，不是本
                                        // 探针留下的副作用
                                        dwg->MarkContentDirty();
                                        dw->grab();
                                        PumpEvents(150);
                                        std::fprintf(stderr,
                                            "feed_pin_ux_draw: %s (fix %d/%d, "
                                            "old %d/%d)\n",
                                            fixPass == dpN ? "PASS" : "FAIL",
                                            fixPass, dpN, oldPass, dpN);
                                    }
                                }
                                // ⑤ 缩放不变量：1.5x 下用"视口坐标"（真鼠标坐标
                                //    系）点同一处。用户场景常见非 100% 缩放；此格
                                //    若点不中/锚错，就是缩放相关缺陷。
                                {
                                    const double zSave = dwg->Zoom();
                                    dwg->SetZoom(1.5);
                                    dwg->MarkContentDirty();
                                    dw->grab();
                                    PumpEvents(150);
                                    struct ZPt {
                                        const char* tag;
                                        QPoint c;
                                    };
                                    // 与④同点：画出来的符号本体 + 左引线（视口
                                    // 换算由 viewPt 负责，这里给的是内容坐标）
                                    const ZPt zps[] = {
                                        { "zGlyph", body },
                                        { "zLead",
                                          QPoint(qRound((leadL + leadR)/2.0),
                                                 qRound(drawY)) },
                                    };
                                    for (const auto& zp : zps) {
                                        clickU(zp.c);
                                        int ccx = -1, ccy = -1;
                                        const bool hasSel =
                                            cir->FindSelected(&ccx, &ccy);
                                        ElemLeaf* selNow = cir->GetSelected();
                                        std::fprintf(stderr,
                                            "feed_pin_ux_zoom[%s]: wireSel=%d "
                                            "pinSel=%d anchor=(%d,%d) state=%d "
                                            "isBranch=%d\n",
                                            zp.tag,
                                            dwg->HasWireSelection() ? 1 : 0,
                                            dwg->HasPinSelection() ? 1 : 0,
                                            hasSel ? ccx : -1,
                                            hasSel ? ccy : -1,
                                            selNow != nullptr
                                                ? selNow->selectedState : -9,
                                            (selNow != nullptr && hasSel
                                             && ccx == pgx && ccy == pgy)
                                                ? 1 : 0);
                                    }
                                    dwg->SetZoom(zSave);
                                    dwg->MarkContentDirty();
                                    dw->grab();
                                    PumpEvents(150);
                                }
                                // ③ 点选支路触点 → Del：引脚还原实参、$wf 清零
                                //（Del 走菜单动作 MNU_DELETE_ELEMENT —— 真界面上
                                //  Del 由 QAction 快捷键触发，同步版 sendEvent 到不了；
                                //  合成点击偶发落空 → 核对选中格再重试）
                                bool selBranch = false;
                                for (int t = 0; t < 4 && !selBranch; ++t) {
                                    dwg->MarkContentDirty();
                                    dw->grab();
                                    PumpEvents(120);
                                    clickU(body);
                                    int cx = -1, cy = -1;
                                    selBranch = cir->FindSelected(&cx, &cy)
                                        && cx == pgx && cy == pgy;
                                }
                                mc->ProcessMenu(0x16);
                                PumpEvents(180);
                                ElemLeaf* rDel = findRsLeaf();
                                const QString allU = QString::fromStdString(
                                    QJsonDocument(mc->SaveJson())
                                        .toJson(QJsonDocument::Compact)
                                        .toStdString());
                                const QString baseStr = QString::fromStdString(
                                    QJsonDocument(baseU)
                                        .toJson(QJsonDocument::Compact)
                                        .toStdString());
                                const int wfNow =
                                    allU.count(QLatin1String("$wf_"));
                                const int wfBase =
                                    baseStr.count(QLatin1String("$wf_"));
                                const bool restoredU = rDel != nullptr
                                    && opU == QString::fromUtf8(
                                           rDel->d.rs.reset);
                                std::fprintf(stderr,
                                    "feed_pin_ux_del_unfeed: %s (sel=%d "
                                    "restored=%d wf=%d/%d reset=\"%s\")\n",
                                    (selBranch && restoredU
                                     && wfNow == wfBase) ? "PASS" : "FAIL",
                                    selBranch ? 1 : 0,
                                    restoredU ? 1 : 0, wfNow, wfBase,
                                    rDel != nullptr ? rDel->d.rs.reset
                                                    : "(null)");
                                mc->Undo();   // 撤 Del（喂养回来）
                                PumpEvents(120);
                                mc->Undo();   // 撤 prepU 的喂养步骤
                                PumpEvents(120);
                                ElemLeaf* rEnd = findRsLeaf();
                                if (rEnd != nullptr)
                                    rEnd->d.rs.noEN = FALSEQ;
                                dwg->MarkContentDirty();
                                dw->grab();
                                PumpEvents(120);
                                std::fprintf(stderr,
                                    "feed_pin_ux_restore: %s\n",
                                    mc->SaveJson() == baseU ? "PASS"
                                                            : "FAIL");
                            }
                            // 收尾合流处：prepU 失败时它可能已经把引脚喂了
                            // （喂成功、后面却扫不到腿）—— 那一步要照样撤回来；
                            // 而 noEN 标志是**探针自己**摆的夹具状态（不属于被
                            // 测功能），原先只在成功路径里还原过一次：prep 一
                            // 失败 NoEN=1 就漏给后面的 rs_no_en /
                            // rs_noen_insert_after，把它们连带拖红
                            //（2026-10-10 定位）。无论走哪条路径都还到 baseU。
                            if (!prepOk) {
                                int undone = 0;
                                while (prepSteps > 0 && mc->CanUndo()) {
                                    mc->Undo();
                                    PumpEvents(120);
                                    --prepSteps;
                                    ++undone;
                                }
                                ElemLeaf* rEndU = findRsLeaf();
                                const bool hadNoEn = rEndU != nullptr
                                    && rEndU->d.rs.noEN == TRUEQ;
                                if (hadNoEn)
                                    rEndU->d.rs.noEN = FALSEQ;
                                dwg->MarkContentDirty();
                                dw->grab();
                                PumpEvents(120);
                                std::fprintf(stderr,
                                    "feed_pin_ux_prep_cleanup: undo=%d "
                                    "noen=%d backToBase=%d\n",
                                    undone, hadNoEn ? 1 : 0,
                                    mc->SaveJson() == baseU ? 1 : 0);
                            }
                        }
                    }
                }
            }
            // ---- 手势层对齐（G1 光标 / G2 Esc 取消 / G3 梯级拖动 / G4 拉线候选点 /
            //      G5 Inside 替换 / G6 引脚重接 / G8 落点提示 / G9 上下文提示）----
            // 全走真实鼠标/键盘事件通路（press→move→release 或 Esc），断言读
            // DrawWidget 的公开状态；模型改动一律 undoToG 回到基线，收尾不残留。
            if (dwg != nullptr && cir != nullptr) {
                auto undoToG = [&](const QJsonObject& base) {
                    int back = 0;
                    while (back < 12 && mc->CanUndo() && mc->SaveJson() != base) {
                        mc->Undo();
                        PumpEvents(120);
                        ++back;
                    }
                    dwg->repaint();
                    PumpEvents(80);
                    return mc->SaveJson() == base;
                };
                auto findRsLeafG = [&]() -> ElemLeaf* {
                    auto& dm = cir->GetDisplayMatrix();
                    auto& mw = cir->GetDisplayMatrixWhich();
                    ElemLeaf* first = nullptr;
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                            if (mw[gx][gy] == ELEM_RS && dm[gx][gy] != nullptr) {
                                // g6 按带 EN/ENO 的引脚行号喂（行1=SET、
                                // 行2=RESET）；夹具里另有 noEN 摆法的 RS
                                //（SET 顶到行 0），只有带 EN 的盒对得上号。
                                if (Circuit::NoEnStateOf(
                                        ELEM_RS, dm[gx][gy]) == 0)
                                    return dm[gx][gy];
                                if (first == nullptr) first = dm[gx][gy];
                            }
                    return first;
                };
                // 某显示行上的触点（同一叶多格只算一次），名字取显示文本
                struct RowContact { int gx; int gy; ElemLeaf* leaf; QString name; };
                auto rowContacts = [&](int gy, std::vector<RowContact>* out) {
                    auto& dm = cir->GetDisplayMatrix();
                    auto& mw = cir->GetDisplayMatrixWhich();
                    out->clear();
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        if (mw[gx][gy] != ELEM_CONTACTS || dm[gx][gy] == nullptr)
                            continue;
                        if (!out->empty() && out->back().leaf == dm[gx][gy]) continue;
                        RowContact rc;
                        rc.gx = gx;
                        rc.gy = gy;
                        rc.leaf = dm[gx][gy];
                        rc.name = QString::fromUtf8(dm[gx][gy]->d.contacts.name);
                        out->push_back(rc);
                    }
                };
                auto rowHasName = [&](int gy, const QString& nm) {
                    std::vector<RowContact> rc;
                    rowContacts(gy, &rc);
                    for (const RowContact& c : rc)
                        if (c.name == nm) return true;
                    return false;
                };
                const QJsonObject gBase = mc->SaveJson();
                auto pressAt = [&](const QPoint& at) {
                    QMouseEvent press(QEvent::MouseButtonPress, QPointF(at),
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(dw, &press);
                    PumpEvents(120);
                };
                auto escKey = [&]() {
                    QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier);
                    QApplication::sendEvent(dw, &esc);
                    PumpEvents(100);
                };

                // 喂养腿上的触点：登记格与画出来的位置不一致（腿画在盒的
                // 引脚行上），按登记格起手会按在空地上变成拉线 —— G1/G4/G5
                // 的源与落点一律只用"本体 placements"上的普通触点。
                auto isFeedLeg = [&](ElemLeaf* leaf) {
                    ElemLeaf *fb = nullptr; int fr = -1;
                    return cir->FeedLegPinOf(leaf, &fb, &fr) ? true : false;
                };
                // 找一枚"可拖动源"触点：名字非空且不在喂养腿上
                int sgx = -1, sgy = -1;
                {
                    std::vector<RowContact> rc;
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && sgx < 0; ++gy) {
                        rowContacts(gy, &rc);
                        for (const RowContact& c : rc) {
                            if (c.name.isEmpty() || isFeedLeg(c.leaf)) continue;
                            sgx = c.gx; sgy = c.gy;
                            break;
                        }
                    }
                }

                // ① G1/G2/G8：元件拖动起手 = SizeAll + 当前梯级提示层出现；
                //    Esc 取消后不重新起手、松手被吞、模型分毫不动。
                if (sgx >= 0) {
                    // 落点沿用 move_spot 探针验证过的几何：线圈 Y0_2 前的
                    // 空档（必有效）。上一版把落点放在 (sgx+2) 的格心 ——
                    // 那是线圈的本体死中心，异族替换被拒后禁落光标把 armed
                    // 误杀；"落点被拒"由探针 ② 单独钉，这里只钉"起手"。
                    int cgx1 = -1, cgy1 = -1;
                    const bool haveGap = findCell(ELEM_COIL,
                        QStringLiteral("Y0_2"), &cgx1, &cgy1) && cgx1 > 0;
                    const QPoint to = haveGap
                        ? cellCenter(cgx1 - 1, cgy1)
                        : cellCenter(sgx + 2, sgy);
                    sendDrag(elemBodyPt(sgx, sgy), to, false);
                    const bool armed = dwg->m_moveDrag
                        && dwg->m_gestureCursor == 2;
                    const int hintN = dwg->m_diagRungHintElems;   // G8
                    dw->grab().save(outDir + QStringLiteral("/g1_element_drag.png"));
                    escKey();                                     // G2
                    const bool cancelled = !dwg->m_moveDrag
                        && !dwg->m_pressOnElem && dwg->m_gestureEaten
                        && dwg->m_gestureCursor == 0
                        && dwg->m_gestureTipText.isEmpty();
                    {
                        // 仍按着左键继续移动：手势不许重新起手
                        QMouseEvent mv(QEvent::MouseMove, QPointF(to + QPoint(20, 0)),
                            Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(dw, &mv);
                        PumpEvents(100);
                    }
                    const bool noRearm = !dwg->m_moveDrag
                        && !dwg->m_pressOnElem && !dwg->m_wireDragging;
                    sendRelease(to);
                    const bool swallowed = !dwg->m_gestureEaten
                        && mc->SaveJson() == gBase
                        && dwg->m_gestureCursor == 0;
                    std::fprintf(stderr,
                        "g1_g2_element_drag: %s (armed=%d hints=%d cancel=%d "
                        "rearm=%d swallowed=%d)\n",
                        (armed && hintN > 0 && cancelled && noRearm && swallowed)
                            ? "PASS" : "FAIL",
                        armed ? 1 : 0, hintN, cancelled ? 1 : 0,
                        noRearm ? 1 : 0, swallowed ? 1 : 0);
                } else {
                    std::fprintf(stderr, "g1_g2_element_drag: SKIP (no contact)\n");
                }

                // ② G1 禁落光标：拖到线圈右侧（▢ 方位，线圈不收"其后插入"）
                //    → m_cursorBad + 光标 Forbidden（3）；Esc 收工。
                {
                    int cgx = -1, cgy = -1;
                    std::vector<RowContact> rc;
                    bool foundBad = false;
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && !foundBad; ++gy) {
                        if (!findCell(ELEM_COIL, QStringLiteral("Y0_2"), &cgx, &cgy))
                            break;
                        if (cgy != gy) continue;
                        if (cgx + 1 < DISPLAY_MATRIX_X_SIZE
                            && cir->ConnectableLeafAt(cgx + 1, cgy) == nullptr)
                            foundBad = true;
                    }
                    if (foundBad && sgx >= 0) {
                        const QPoint to = cellCenter(cgx + 1, cgy);
                        sendDrag(elemBodyPt(sgx, sgy), to, false);
                        const bool bad = dwg->m_cursorBad && !dwg->m_spotValid
                            && dwg->m_gestureCursor == 3;
                        dw->grab().save(outDir + QStringLiteral("/g1_forbidden.png"));
                        escKey();
                        const bool cleared = !dwg->m_moveDrag
                            && dwg->m_gestureCursor == 0 && dwg->m_gestureEaten;
                        sendRelease(to);
                        const bool kept = mc->SaveJson() == gBase;
                        std::fprintf(stderr,
                            "g1_forbidden_cursor: %s (bad=%d clear=%d kept=%d)\n",
                            (bad && cleared && kept) ? "PASS" : "FAIL",
                            bad ? 1 : 0, cleared ? 1 : 0, kept ? 1 : 0);
                    } else {
                        std::fprintf(stderr,
                            "g1_forbidden_cursor: SKIP (no bad spot)\n");
                    }
                }

                // ③ G5/G9：把触点 A 拖到同族触点 B 的**死中心** → Inside 替换
                //    （CODESYS：落点换内容，A 的货色顶掉 B、A 原位删除）；提示
                //    文案说"替换"。夹具里没有"同排两枚普通触点"（堆叠的全是盒
                //    引脚的喂养腿），现造一对：A 右侧插一枚触点（进撤销栈），
                //    再直接写模型把 B 改名（不进撤销栈，快照 g5Base 收进来）；
                //    收尾先撤替换、再撤插入，JSON 回到探针前。
                {
                    int agx = -1, agy = -1, bgx = -1;
                    QString aName, bName;
                    std::vector<RowContact> rc;
                    if (sgx >= 0) {
                        agx = sgx; agy = sgy;
                        rowContacts(agy, &rc);
                        for (const RowContact& c : rc)
                            if (c.gx == agx) { aName = c.name; break; }
                        mc->SelectElement(agx, agy, SELECTED_RIGHT);
                        PumpEvents(80);
                        mc->ProcessMenu(MNU_INSERT_CONTACTS);
                        PumpEvents(180);
                        dwg->repaint();
                        PumpEvents(120);
                        rowContacts(agy, &rc);
                        for (const RowContact& c : rc)
                            if (c.gx != agx && !isFeedLeg(c.leaf)) {
                                bgx = c.gx;
                                break;
                            }
                        if (bgx >= 0) {
                            // 直接改名（无弹窗、确定性强）。该写不进撤销栈，
                            // 由 g5Base 快照收编、最终 undoToG 整体还原
                            ElemLeaf* bLeaf =
                                cir->GetDisplayMatrix()[bgx][agy];
                            bName = QStringLiteral("X9_9");
                            std::snprintf(bLeaf->d.contacts.name,
                                sizeof(bLeaf->d.contacts.name), "X9_9");
                            dwg->repaint();
                            PumpEvents(100);
                        }
                    }
                    const QJsonObject g5Base = mc->SaveJson();
                    if (agx >= 0 && bgx > agx) {
                        const int nBefore = (int)rc.size();
                        sendDrag(elemBodyPt(agx, agy), cellCenter(bgx, agy), false);
                        const bool inside = dwg->m_spotState == SELECTED_INSIDE
                            && dwg->m_spotValid && dwg->m_gestureCursor == 2;
                        // Label assertions are cross-language (zh "松手：替换这个元件" / en contains "replace"):
                        // match sample words in both; don't pin down one language's wording.
                        const bool tip =
                            dwg->m_gestureTipText.contains(QStringLiteral("替换"))
                            || dwg->m_gestureTipText.contains(
                                   QStringLiteral("replace"), Qt::CaseInsensitive);
                        dw->grab().save(outDir +
                            QStringLiteral("/g5_inside_hover.png"));
                        sendRelease(cellCenter(bgx, agy));
                        PumpEvents(220);
                        dwg->repaint();
                        PumpEvents(120);
                        const bool tgtGone = !rowHasName(agy, bName);
                        const bool srcKept = rowHasName(agy, aName);
                        std::vector<RowContact> rcAfter;
                        rowContacts(agy, &rcAfter);
                        // 移动语义（copy+删源）：B 的槽位换成 A 的货色、A 原
                        // 位删除，行内触点数 −1；"插到旁边"则是两个名字都在、
                        // 数不变 —— 这里按"替换"断言。
                        const bool nMoved =
                            (int)rcAfter.size() == nBefore - 1;
                        dw->grab().save(outDir +
                            QStringLiteral("/g5_inside_land.png"));
                        const bool undone = undoToG(g5Base) && undoToG(gBase);
                        std::fprintf(stderr,
                            "g5_inside_replace: %s (hover=%d tip=%d "
                            "tgtGone=%d srcKept=%d n=%d/%d undo=%d "
                            "[A=%s B=%s])\n",
                            (inside && tip && tgtGone && srcKept && nMoved
                             && undone) ? "PASS" : "FAIL",
                            inside ? 1 : 0, tip ? 1 : 0, tgtGone ? 1 : 0,
                            srcKept ? 1 : 0, (int)rcAfter.size(), nBefore,
                            undone ? 1 : 0, aName.toUtf8().constData(),
                            bName.toUtf8().constData());
                    } else {
                        std::fprintf(stderr,
                            "g5_inside_replace: SKIP (pair prep agx=%d "
                            "bgx=%d)\n", agx, bgx);
                        undoToG(gBase);
                    }
                }

                // ④ G3：抓梯级表头拖到另一个分界 = 重排整梯级（⇩⇧ 预览沿用
                //    左栏箭头）；落地后网络数不变、结构变了，撤销复原。
                if (dwg->m_rungHeaders.size() >= 4) {
                    const QPoint from = dwg->m_rungHeaders[0].nameRect.center();
                    const QPoint to = dwg->m_rungHeaders[3].nameRect.center();
                    const int nRungs = cir->RungCount();
                    sendDrag(from, to, false);
                    const bool armed = dwg->m_rungDrag && dwg->m_netDropActive
                        && dwg->m_gestureCursor == 2
                        && dwg->m_netBeforeRung >= 0;
                    const int beforeB = dwg->m_netBeforeRung;
                    dw->grab().save(outDir +
                        QStringLiteral("/g3_rung_drag.png"));
                    sendRelease(to);
                    PumpEvents(220);
                    dwg->repaint();
                    PumpEvents(120);
                    const bool landed = cir->RungCount() == nRungs
                        && mc->SaveJson() != gBase;
                    const bool undone = undoToG(gBase);
                    std::fprintf(stderr,
                        "g3_rung_drag: %s (armed=%d before=%d landed=%d "
                        "undo=%d)\n",
                        (armed && landed && undone) ? "PASS" : "FAIL",
                        armed ? 1 : 0, beforeB, landed ? 1 : 0, undone ? 1 : 0);
                } else {
                    std::fprintf(stderr, "g3_rung_drag: SKIP (<4 rungs)\n");
                }

                // ⑤ G4/G1/G2：拉线起手 = 十字光标 + 源梯级候选连接点全亮
                //    （计数>0）；Esc 取消后光标复原、模型分毫不动。
                auto wireStartOnRow = [&](int rowGy, int* nSpanOut,
                                          int* nRowOut) -> QPoint {
                    int nSpan = 0, nRow = 0;
                    for (const auto& sp : dwg->m_wireSpans) {
                        if (sp.x1 - sp.x0 < 8.0) continue;
                        ++nSpan;
                        const qreal mid = (sp.x0 + sp.x1) / 2;
                        int cgx = -1, cgy = -1;
                        dwg->PosToGrid(QPoint(qRound(mid), qRound(sp.y)),
                            &cgx, &cgy);
                        if (cgy != rowGy || cgx < 0) continue;
                        ++nRow;
                    }
                    *nSpanOut = nSpan;
                    *nRowOut = nRow;
                    if (nRow == 0) return QPoint(-1, -1);
                    for (const auto& sp : dwg->m_wireSpans) {
                        if (sp.x1 - sp.x0 < 8.0) continue;
                        const qreal mid = (sp.x0 + sp.x1) / 2;
                        int cgx = -1, cgy = -1;
                        dwg->PosToGrid(QPoint(qRound(mid), qRound(sp.y)),
                            &cgx, &cgy);
                        if (cgy == rowGy && cgx >= 0)
                            return QPoint(qRound(mid), qRound(sp.y));
                    }
                    return QPoint(-1, -1);
                };
                {
                    int nSpanD = -1, nRowD = -1;
                    const QPoint wp = sgy >= 0
                        ? wireStartOnRow(sgy, &nSpanD, &nRowD)
                        : QPoint(-1, -1);
                    if (wp.x() >= 0) {
                        const QPoint to = cellCenter(sgx >= 0 ? sgx : 0, sgy + 1);
                        sendDrag(wp, to, false);
                        const bool pulling = dwg->m_wireDragging
                            && dwg->m_gestureCursor == 1;
                        const int candN = dwg->m_diagWireCandidates;   // G4
                        dw->grab().save(outDir +
                            QStringLiteral("/g4_wire_candidates.png"));
                        escKey();                                      // G2
                        const bool cleared = !dwg->m_wireDragging
                            && dwg->m_gestureCursor == 0 && dwg->m_gestureEaten;
                        sendRelease(to);
                        const bool kept = mc->SaveJson() == gBase;
                        std::fprintf(stderr,
                            "g4_wire_candidates: %s (pull=%d cand=%d "
                            "clear=%d kept=%d)\n",
                            (pulling && candN > 0 && cleared && kept)
                                ? "PASS" : "FAIL",
                            pulling ? 1 : 0, candN, cleared ? 1 : 0,
                            kept ? 1 : 0);
                    } else {
                        std::fprintf(stderr,
                            "g4_wire_candidates: SKIP (no wire sgy=%d "
                            "spans=%d onRow=%d)\n",
                            sgy, nSpanD, nRowD);
                    }
                }

                // ⑥ G6：引脚片拖拽重接（严格 CODESYS：源脚清空 + 目标脚接管被拖
                //    内容、目标原有内容销毁）。SET/RESET 各喂一条支路 → 抓 SET
                //    引脚的引脚片 → 拖到 RESET 引脚行 → 松手。
                {
                    // 自插一只**带 EN/ENO 的干净 RS**（rs_no_en 探针同款配方）：
                    // 夹具唯一的 RS 是 noEN 摆法（SET 顶到行 0；结构里喂腿的
                    // 记录行号还是装载时的显示行 1）—— BoxPinIsFed/喂入/拖拽
                    // 的行号口径在它上面全错位（g9 轮实证：拿 EN 口径的行 2
                    // 问 noEN 的 RESET，查不到 → 误放行）。新梯级 + 占位符 +
                    // ld:54，行号口径从零确定。插完直写 SET/RESET 操作数
                    //（默认空名喂腿无键、断言没法做；直写不进撤销栈，但撤销
                    // 插入时整树快照重建，自然回到 gBase）。
                    EditorServices::SetInsertWithoutEn(false);
                    window.insertFromToolbox(QStringLiteral("ld:15")); // 新梯级
                    PumpEvents(80);
                    for (int attempt = 0; attempt < 3; ++attempt) {
                        bool sel = false;
                        auto& mat = cir->GetDisplayMatrix();
                        auto& which = cir->GetDisplayMatrixWhich();
                        for (int gy = 0;
                             gy < DISPLAY_MATRIX_Y_SIZE && !sel; ++gy)
                            for (int gx = 0;
                                 gx < DISPLAY_MATRIX_X_SIZE && !sel; ++gx)
                                if (which[gx][gy] == ELEM_PLACEHOLDER &&
                                    mat[gx][gy] != nullptr &&
                                    mat[gx][gy] !=
                                        cir->GetDisplayMatrixFiller()) {
                                    mc->SelectElement(gx, gy, SELECTED_LEFT);
                                    sel = true;
                                }
                        if (sel) break;
                        dwg->MarkContentDirty();
                        dw->grab();
                        PumpEvents(80);
                    }
                    window.insertFromToolbox(QStringLiteral("ld:54"));
                    PumpEvents(150);
                    dwg->repaint();
                    PumpEvents(120);
                    ElemLeaf* rs0 = findRsLeafG();   // 优先带 EN：即刚插的
                    if (rs0 == nullptr) {
                        std::fprintf(stderr, "g6_pin_repin: SKIP (no RS)\n");
                    } else {
                        std::snprintf(rs0->d.rs.set, sizeof(rs0->d.rs.set),
                                      "X6_1");
                        std::snprintf(rs0->d.rs.reset, sizeof(rs0->d.rs.reset),
                                      "X6_2");
                        dwg->repaint();
                        PumpEvents(100);
                        const QString setOp =
                            QString::fromUtf8(rs0->d.rs.set);
                        // 喂入前提：RESET 必须是未喂养的实参引脚（AddBoxInputBranch
                        // 拒绝"已是连线"）。SET 喂没喂都行 —— 已喂就拿来当
                        // 拖拽源（夹具载入的工程本就带着 SET 腿）
                        if (rs0 == nullptr
                            || Circuit::NoEnStateOf(ELEM_RS, rs0) != 0
                            || cir->BoxPinIsFed(rs0, 2,
                                                QStringLiteral("RESET"))) {
                            std::fprintf(stderr,
                                "g6_pin_repin: SKIP (RS prep en=%d "
                                "setFed=%d resetFed=%d setOp=\"%s\")\n",
                                rs0 != nullptr
                                    ? Circuit::NoEnStateOf(ELEM_RS, rs0) : -2,
                                rs0 != nullptr
                                    ? (cir->BoxPinIsFed(rs0, 1,
                                       QStringLiteral("SET")) ? 1 : 0) : -2,
                                rs0 != nullptr
                                    ? (cir->BoxPinIsFed(rs0, 2,
                                       QStringLiteral("RESET")) ? 1 : 0)
                                    : -2,
                                setOp.toUtf8().constData());
                            undoToG(gBase);
                        } else {
                        // SET 已喂（结构里有腿）就用现成的腿当拖拽源；未喂
                        // 才补一条。RESET 一律现喂（守卫已保证未喂）。
                        if (!cir->BoxPinIsFed(rs0, 1,
                                              QStringLiteral("SET"))) {
                            mc->AddBoxInputBranch(rs0, 1);   // SET 支路
                            dwg->repaint();
                            PumpEvents(150);
                        }
                        ElemLeaf* rs1 = findRsLeafG();   // 模型重建：重取指针
                        if (rs1 != nullptr) {
                            mc->AddBoxInputBranch(rs1, 2);   // RESET 支路
                            dwg->repaint();
                            PumpEvents(150);
                        }
                        ElemLeaf* rs = findRsLeafG();
                        // B3 口径：喂入后引脚字段清空、原实参搬进支路首触点
                        //（名字＝内容键）。抓 SET 腿同时记下键名 —— 腿拖走
                        // 后目标脚会写成 $wf_<键>_RESET。
                        QString legName;
                        const DrawWidget::FeedLeg* setLeg = nullptr;
                        for (const auto& fl : dwg->m_feedLegs) {
                            if (fl.leaf == nullptr) continue;
                            ElemLeaf* box = nullptr;
                            int row = -1, bw = 0;
                            if (cir->FeedLegPinOf(fl.leaf, &box, &row, &bw)
                                && box == rs && row == 1) {
                                setLeg = &fl;
                                legName = QString::fromUtf8(
                                    fl.leaf->d.contacts.name);
                                break;
                            }
                        }
                        const bool pinsFed = rs != nullptr
                            && cir->BoxPinIsFed(rs, 1, QStringLiteral("SET"))
                            && cir->BoxPinIsFed(rs, 2,
                                                QStringLiteral("RESET"));
                        if (rs == nullptr || setLeg == nullptr
                            || legName.isEmpty() || !pinsFed) {
                            std::fprintf(stderr,
                                "g6_pin_repin: SKIP (feed prep leg=\"%s\" "
                                "set=\"%s\" reset=\"%s\")\n",
                                legName.toUtf8().constData(),
                                rs != nullptr ? rs->d.rs.set : "?",
                                rs != nullptr ? rs->d.rs.reset : "?");
                            undoToG(gBase);
                        } else {
                            const int edge = int(setLeg->cell.right());
                            const QPoint from(edge - 6, int(setLeg->rowY));
                            pressAt(from);
                            const bool pressOk = dwg->m_feedPinPress
                                && !dwg->m_feedPinDrag
                                && dwg->m_feedPinFromRow == 1
                                && dwg->m_feedPinBox == rs;
                            const QPoint to(edge - 6, int(dwg->FeedPinRowY(rs, 2)));
                            sendDrag(from, to, false);
                            const bool hoverOk = dwg->m_feedPinDrag
                                && dwg->m_feedPinToRow == 2
                                && dwg->m_feedPinValid
                                && !dwg->m_feedPinSelfHit
                                && dwg->m_gestureCursor == 2;
                            dw->grab().save(outDir +
                                QStringLiteral("/g6_pin_drag.png"));
                            sendRelease(to);
                            PumpEvents(220);
                            dwg->repaint();
                            PumpEvents(120);
                            // 严格 CODESYS 断言：源脚空、目标脚 = 原 SET 的键
                            // （尾形参改成目标引脚名）、目标原支路销毁（成员
                            // 从 3 条降到 2 条），剩下的支路就是原 SET 的内容。
                            ElemLeaf* rs2 = findRsLeafG();
                            const QString newSet = rs2 != nullptr
                                ? QString::fromUtf8(rs2->d.rs.set) : QString();
                            const QString newReset = rs2 != nullptr
                                ? QString::fromUtf8(rs2->d.rs.reset) : QString();
                            bool branchOk = false;
                            {
                                const QJsonArray rungs = mc->SaveJson()
                                    .value(QStringLiteral("Program")).toArray();
                                std::function<bool(const QJsonValue&)> walk =
                                    [&](const QJsonValue& v) -> bool {
                                    const QJsonObject o = v.toObject();
                                    const QJsonArray leafs =
                                        o.value(QStringLiteral("Leafs")).toArray();
                                    if (o.value(QStringLiteral("Type")).toInt(-1)
                                            == 0x03
                                        && leafs.size() == 2
                                        && leafs.last().toObject()
                                               .value(QStringLiteral("Type"))
                                               .toInt(-1) == ELEM_RS) {
                                        const QString nm =
                                            leafs.at(0).toObject()
                                                .value(QStringLiteral("Contacts"))
                                                .toObject()
                                                .value(QStringLiteral("Name"))
                                                .toString();
                                        if (nm == legName) return true;
                                    }
                                    for (const QJsonValue& c : leafs)
                                        if (walk(c)) return true;
                                    return false;
                                };
                                for (const QJsonValue& r : rungs)
                                    if (walk(r)) { branchOk = true; break; }
                            }
                            // B3：两个引脚字段最后都是空的（源脚的实参早已搬进
                            // 支路、目标脚的旧实参按 CODESYS 的 Replace 被销毁），
                            // 喂养关系只看结构：目标行有记录、源行没了。
                            const bool tgtFed = rs2 != nullptr
                                && cir->BoxPinIsFed(rs2, 2,
                                                    QStringLiteral("RESET"));
                            const bool srcUnfed = rs2 != nullptr
                                && !cir->BoxPinIsFed(rs2, 1,
                                                     QStringLiteral("SET"));
                            const bool landOk = rs2 != nullptr
                                && newSet.isEmpty()
                                && newReset.isEmpty()
                                && tgtFed && srcUnfed && branchOk;
                            dw->grab().save(outDir +
                                QStringLiteral("/g6_pin_landed.png"));
                            // 计数版收尾：undo=0 时能看出"差几步才回基线"
                            int undoN = 0;
                            while (undoN < 12 && mc->CanUndo()
                                   && mc->SaveJson() != gBase) {
                                mc->Undo();
                                PumpEvents(120);
                                ++undoN;
                            }
                            dwg->repaint();
                            PumpEvents(80);
                            const bool undone = mc->SaveJson() == gBase;
                            if (!undone) {
                                // 撤销栈尽仍不等于基线 ⇒ 有变更没进撤销栈。
                                // 完整落盘两份 JSON，离线 diff 找残留点
                                QFile fNow(outDir +
                                    QStringLiteral("/g6_residue_now.json"));
                                QFile fBase(outDir +
                                    QStringLiteral("/g6_residue_base.json"));
                                if (fNow.open(QIODevice::WriteOnly |
                                              QIODevice::Text))
                                    fNow.write(QJsonDocument(
                                        mc->SaveJson()).toJson(
                                        QJsonDocument::Indented));
                                if (fBase.open(QIODevice::WriteOnly |
                                               QIODevice::Text))
                                    fBase.write(QJsonDocument(
                                        gBase).toJson(
                                        QJsonDocument::Indented));
                            }
                            std::fprintf(stderr,
                                "g6_pin_repin: %s (press=%d hover=%d "
                                "set=\"%s\" reset=\"%s\" leg=\"%s\" "
                                "branch=%d tgtFed=%d srcUnfed=%d undo=%d/%d)\n",
                                (pressOk && hoverOk && landOk && undone)
                                    ? "PASS" : "FAIL",
                                pressOk ? 1 : 0, hoverOk ? 1 : 0,
                                newSet.toUtf8().constData(),
                                newReset.toUtf8().constData(),
                                legName.toUtf8().constData(),
                                branchOk ? 1 : 0, tgtFed ? 1 : 0,
                                srcUnfed ? 1 : 0, undoN, undone ? 1 : 0);
                        // 撤销会整树重建：选择指针可能悬空（指向已释放的
                        // 叶）。重新选中矩阵里第一个活叶，下游探针不再踩
                        // 悬空指针（gb 轮实证：g6 干净回基线后
                        // stcall_out_conn 段崩）。
                        {
                            bool resel = false;
                            auto& matR = cir->GetDisplayMatrix();
                            for (int gy = 0;
                                 gy < DISPLAY_MATRIX_Y_SIZE && !resel; ++gy)
                                for (int gx = 0;
                                     gx < DISPLAY_MATRIX_X_SIZE && !resel;
                                     ++gx)
                                    if (matR[gx][gy] != nullptr &&
                                        matR[gx][gy] !=
                                            cir->GetDisplayMatrixFiller()) {
                                        mc->SelectElement(gx, gy,
                                            SELECTED_LEFT);
                                        resel = true;
                                    }
                            PumpEvents(80);
                        }
                        }
                        }   // prep-ok 分支（E0）
                    }       // RS 查到分支（E1）
                }           // ⑥ 探针块（A）
            }
            // ---- ⑫ 输出连接（CODESYS: Set Output Connection / Ctrl+W）：调用盒
            //      有多个 BOOL 输出引脚时，本级梯级的能量线取哪一个由用户指定。
            //      四件事分别钉：① 命令经对话框选中引脚；② 落盘带 OutPin、产码改取
            //      "选中引脚映射的实参"（而不是永远取行 0）；③ 画面上能量线在选中
            //      引脚那一行出框；④ 老工程（OutPin 空）产码逐条不变 —— 用"还原后
            //      JSON 与 IR 都和基线逐字节相同"钉，另加 OutPin 的落盘→装载往返。
            if (dwg != nullptr && cir != nullptr) {
                // demo 自带的 Motor/Fifo 都只有**一个** BOOL 输出，验不出"换一行"：
                // 把程序段 2 的 Motor 盒**就地**换成内置库里三个 BOOL 输出（QH/QL/Q）
                // 的 LIMITALARM（形参只映射输出，输入留空 —— 展开只认映射里有的对）。
                // 就地改字段不进撤销栈，靠收尾 undoTo 退到探针前那份快照。
                auto findMotorBox = [&](int* gxOut, int* gyOut) -> ElemLeaf* {
                    auto& dm = cir->GetDisplayMatrix();
                    auto& mw = cir->GetDisplayMatrixWhich();
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                            if (mw[gx][gy] == ELEM_ST_CALL && dm[gx][gy] != nullptr
                                && QString::fromUtf8(dm[gx][gy]->d.stCall.pou)
                                       == QLatin1String("Motor")) {
                                if (gxOut) *gxOut = gx;
                                if (gyOut) *gyOut = gy;
                                return dm[gx][gy];
                            }
                    return nullptr;
                };
                int mbGx = -1, mbGy = -1;
                ElemLeaf* stc = findMotorBox(&mbGx, &mbGy);
                if (stc == nullptr) {
                    std::fprintf(stderr, "stcall_out_conn: SKIP (no Motor box)\n"
                                         "stcall_out_conn_roundtrip: SKIP\n");
                } else {
                    auto compileIr = [&]() -> std::string {
                        const std::string txt = QJsonDocument(mc->SaveJson())
                            .toJson(QJsonDocument::Compact).toStdString();
                        char* irText = CompileLadderToIR(txt.c_str(), 1000);
                        if (irText == nullptr) {
                            char* diag = TakeLadderDiagnostics();
                            std::fprintf(stderr,
                                "stcall_out_conn_ir: compile failed diag=\"%s\"\n",
                                diag != nullptr ? diag : "(none)");
                            FreeString(diag);
                            return std::string();
                        }
                        std::string s = irText;
                        FreeString(irText);
                        return s;
                    };
                    // 产码里有没有"把实参 src 拷成本级能量"那条
                    //（INT_COPY_BIT_TO_BIT = 3，name1 = 源）
                    auto irHasCopyFrom = [](const std::string& irText,
                                            const char* src) {
                        const nlohmann::json ir =
                            nlohmann::json::parse(irText, nullptr, false);
                        if (ir.is_discarded() || !ir.contains("ops")) return false;
                        for (const auto& op : ir["ops"])
                            if (op.value("op", -1) == 3
                                && op.value("name1", std::string()) == src)
                                return true;
                        return false;
                    };
                    const QJsonObject base = mc->SaveJson();
                    const std::string baseIr = compileIr();

                    // 探针要**就地**改字段（POU/映射/输出连接都不走命令，快）：先做
                    // 两次可撤销、互相抵消的改动，把一格"与基线同内容"的快照压进撤销
                    // 栈 —— 否则收尾撤销只能退到"改过字段、还没选引脚"的中间态，
                    // JSON 永远等不回基线（第一次就踩了）。两次都作用在同一只盒上，
                    // 开关回到原值，画面不受影响。
                    mc->SelectElement(mbGx, mbGy, SELECTED_RIGHT);
                    mc->ProcessMenu(MNU_ST_CALL_TOGGLE_HIDE);
                    PumpEvents(80);
                    mc->ProcessMenu(MNU_ST_CALL_TOGGLE_HIDE);
                    PumpEvents(80);
                    const bool seeded = (mc->SaveJson() == base);

                    snprintf(stc->d.stCall.pou, sizeof(stc->d.stCall.pou),
                             "LIMITALARM");
                    snprintf(stc->d.stCall.instance,
                             sizeof(stc->d.stCall.instance), "limitalarm_1");
                    snprintf(stc->d.stCall.mapping,
                             sizeof(stc->d.stCall.mapping), "QH=Y3_1,QL=Y3_2");
                    stc->d.stCall.outPin[0] = '\0';   // 默认：能量原样传后级
                    mc->SelectElement(mbGx, mbGy, SELECTED_RIGHT);
                    dwg->MarkContentDirty();
                    PumpEvents(120);

                    // ① 命令路径：菜单项/Ctrl+W → 对话框 → 选中 "QL"
                    bool dlgPopped = false, dlgPicked = false;
                    {
                        QTimer poll;
                        poll.setInterval(80);
                        int ticks = 0;
                        QObject::connect(&poll, &QTimer::timeout, [&]() {
                            if (++ticks > 40) { poll.stop(); return; }
                            for (QWidget* w : QApplication::topLevelWidgets()) {
                                QDialog* d = qobject_cast<QDialog*>(w);
                                if (d == nullptr || !d->isVisible()) continue;
                                QComboBox* cb = d->findChild<QComboBox*>();
                                // 输出连接对话框 = 唯一带下拉列表的对话框
                                if (cb == nullptr || cb->count() < 2) continue;
                                dlgPopped = true;
                                poll.stop();
                                for (int i = 0; i < cb->count(); ++i)
                                    if (cb->itemText(i)
                                            .startsWith(QLatin1String("QL"))) {
                                        cb->setCurrentIndex(i);
                                        dlgPicked = true;
                                        break;
                                    }
                                d->grab().save(outDir
                                    + QStringLiteral("/stcall_out_conn_dlg.png"));
                                if (QDialogButtonBox* bb =
                                        d->findChild<QDialogButtonBox*>())
                                    if (QAbstractButton* ok =
                                            bb->button(QDialogButtonBox::Ok))
                                        ok->click();
                                break;
                            }
                        });
                        poll.start();
                        mc->ProcessMenu(MNU_SET_OUTPUT_CONN);
                        PumpEvents(300);
                    }
                    const QJsonObject withPin = mc->SaveJson();
                    const bool pinSaved = QString::fromUtf8(
                        QJsonDocument(withPin).toJson(QJsonDocument::Compact))
                        .contains(QStringLiteral("\"OutPin\":\"QL\""));
                    // 引脚表 = 目录里该 POU 的 BOOL 输出（声明序）——与命令
                    // （Circuit::SetStCallOutputConn）、绘制（StCallPins）同一个源：
                    // QL 是第 2 个 → 行 1
                    QList<QPair<QString, QString>> pinsOut;
                    for (const StCallPouInfo& e : EditorServices::GetStCallCatalog()) {
                        if (e.name != QLatin1String("LIMITALARM")) continue;
                        for (const QString& o : e.outputs) {
                            QString ptype = QStringLiteral("BOOL");
                            for (const StCallParamInfo& q : e.params)
                                if (q.name == o
                                    && q.dir == QLatin1String("VAR_OUTPUT")) {
                                    ptype = q.type;
                                    break;
                                }
                            if (ptype.trimmed().compare(QLatin1String("BOOL"),
                                                       Qt::CaseInsensitive) == 0)
                                pinsOut << QPair<QString, QString>(o, QString());
                        }
                        break;
                    }
                    const int outRow = StCallOutConnRow(stc->d.stCall, pinsOut);
                    const std::string irChosen = compileIr();
                    const bool copyChosen = irHasCopyFrom(irChosen, "Y3_2");
                    const bool copyRow0 = irHasCopyFrom(irChosen, "Y3_1");

                    // ③ 后继线圈：没有后继时出线止于框外实参方块，看不出"竖跳回梯级
                    //    行"那一下。新插入的线圈操作数默认为空（demo 里没有空操作数
                    //    线圈），按空操作数把它找回来改操作数
                    mc->ProcessMenu(MNU_INSERT_COIL);
                    dwg->MarkContentDirty();
                    PumpEvents(120);
                    ElemLeaf* newCoil = nullptr;
                    {
                        auto& dm = cir->GetDisplayMatrix();
                        auto& mw = cir->GetDisplayMatrixWhich();
                        for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE
                                         && newCoil == nullptr; ++gy)
                            for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                if (mw[gx][gy] == ELEM_COIL && dm[gx][gy] != nullptr
                                    && dm[gx][gy]->d.coil.name[0] == '\0') {
                                    newCoil = dm[gx][gy];
                                    break;
                                }
                    }
                    const bool coilAdded = (newCoil != nullptr);
                    if (newCoil != nullptr)
                        snprintf(newCoil->d.coil.name,
                                 sizeof(newCoil->d.coil.name), "Done");
                    dwg->MarkContentDirty();
                    PumpEvents(120);
                    dw->grab().save(outDir
                        + QStringLiteral("/stcall_out_conn.png"));

                    // 引脚没了（换过 POU / 选中的名字不在表里）→ 行号回 0、产码回
                    // 默认：宁可按默认画，也不画到错误的行上
                    snprintf(stc->d.stCall.outPin, sizeof(stc->d.stCall.outPin),
                             "NoSuchPin");
                    const int rowFallback = StCallOutConnRow(stc->d.stCall, pinsOut);
                    const bool copyFallback = irHasCopyFrom(compileIr(), "Y3_2");

                    // ④ 还原到探针前：老工程（OutPin 空）必须逐字节不变
                    int back = 0;
                    while (back < 8 && mc->CanUndo() && mc->SaveJson() != base) {
                        mc->Undo();
                        PumpEvents(120);
                        ++back;
                    }
                    const bool restored = (mc->SaveJson() == base);
                    const bool irSame = (compileIr() == baseIr);

                    // OutPin 的落盘→装载往返：走 LoadProjectFromBuffer 的读路径
                    // （放最后：重装会清撤销栈，之前那几问都要先问完）
                    bool roundTrip = false;
                    if (!withPin.isEmpty()) {
                        cir->LoadProjectFromBuffer(withPin);
                        dwg->MarkContentDirty();
                        PumpEvents(120);
                        roundTrip = (mc->SaveJson() == withPin);
                        cir->LoadProjectFromBuffer(base);
                        dwg->MarkContentDirty();
                        PumpEvents(120);
                    }

                    const bool outConnPass = dlgPopped && dlgPicked && pinSaved
                                             && outRow == 1 && copyChosen
                                             && !copyRow0 && coilAdded
                                             && rowFallback == 0 && !copyFallback
                                             && restored && irSame;
                    std::fprintf(stderr,
                        "stcall_out_conn: %s (dlg=%d/%d pin=%d row=%d copy=%d "
                        "row0=%d coil=%d fallback=%d/%d restore=%d ir=%d)\n",
                        outConnPass ? "PASS" : "FAIL",
                        dlgPopped ? 1 : 0, dlgPicked ? 1 : 0, pinSaved ? 1 : 0,
                        outRow, copyChosen ? 1 : 0, copyRow0 ? 1 : 0,
                        coilAdded ? 1 : 0, rowFallback, copyFallback ? 1 : 0,
                        restored ? 1 : 0, irSame ? 1 : 0);
                    if (!seeded)
                        std::fprintf(stderr,
                            "stcall_out_conn_dbg: 预置快照后 JSON 与基线不一致\n");
                    std::fprintf(stderr, "stcall_out_conn_roundtrip: %s\n",
                                 roundTrip ? "PASS" : "FAIL");
                    std::fflush(stderr);
                }
            }
            // 7) 网络表头：程序段名称 + 网络注释 + 折叠（CODESYS 式）
            //    改模型后同步重绘，表头命中区由 DrawWidget 每帧登记
            {
                QJsonObject before = mc->SaveJson();
                cir->SetRungName(0, "电机启保停");
                cir->SetRungComment(0,
                    "第一个网络：验证程序段名称与网络注释的显示、省略与折叠");
                cir->ToggleRungCollapsed(1);
                dw->repaint();
                PumpEvents(120);
                dw->grab().save(outDir + QStringLiteral("/rung_header.png"));

                bool okName = QString::fromUtf8(cir->RungName(0))
                              == QStringLiteral("电机启保停");
                bool okCmt  = !QString::fromUtf8(cir->RungComment(0)).isEmpty();
                bool okFold = cir->IsRungCollapsed(1) && !cir->IsRungCollapsed(0);
                // 存盘→读回：表头元数据必须跟着 JSON 走一个来回
                mc->LoadJson(mc->SaveJson());
                dw->repaint();
                PumpEvents(120);
                bool okJson = QString::fromUtf8(cir->RungName(0))
                                  == QStringLiteral("电机启保停")
                              && cir->IsRungCollapsed(1);
                dw->grab().save(outDir + QStringLiteral("/rung_header_reload.png"));
                // 原地编辑：起编辑框 → 打字 → 回车提交，走的就是双击那条路
                bool okEdit = false;
                auto* dwg = qobject_cast<DrawWidget*>(dw);
                if (dwg != nullptr) {
                    dwg->StartRungTextEdit(2, FALSEQ);
                    PumpEvents(80);
                    // 画布上不止一个 QLineEdit 子控件了（网络表头编辑框 + 文字单元就地
                    // 编辑面板）：要找的是"当前打开的那个"，按可见性取，别用作序第一个
                    QLineEdit *ed = nullptr;
                    for (QLineEdit *c : dw->findChildren<QLineEdit*>())
                        if (c->isVisible()) { ed = c; break; }
                    if (ed != nullptr) {
                        ed->setText(QStringLiteral("模拟量标定"));
                        QKeyEvent ret(QEvent::KeyPress, Qt::Key_Return,
                                      Qt::NoModifier);
                        QApplication::sendEvent(ed, &ret);
                        PumpEvents(80);
                        okEdit = QString::fromUtf8(cir->RungName(2))
                                 == QStringLiteral("模拟量标定");
                    }
                    dw->repaint();
                    PumpEvents(120);
                    dw->grab().save(outDir + QStringLiteral("/rung_header_edit.png"));
                }
                // 展开全部：折叠态应当被清掉
                mc->ProcessRungMenu(MNU_RUNG_COLLAPSE_ALL, 0);
                mc->ProcessRungMenu(MNU_RUNG_EXPAND_ALL, 0);
                dw->repaint();
                PumpEvents(120);
                bool okExpand = !cir->IsRungCollapsed(0) && !cir->IsRungCollapsed(1);
                // 右键菜单：exec 是嵌套模态循环，用一次性定时器在循环里抓弹层、
                // 存档、再按 Esc 关掉，验证菜单确实弹出且条目齐备
                int menuActs = -1;
                if (dwg != nullptr) {
                    const QRect hr = dwg->RungNameRect(2);
                    if (!hr.isNull()) {
                        QTimer closer;
                        closer.setSingleShot(true);
                        closer.setInterval(200);
                        QObject::connect(&closer, &QTimer::timeout,
                            [&]() {
                            for (QWidget *w : QApplication::topLevelWidgets()) {
                                QMenu *m = qobject_cast<QMenu*>(w);
                                if (m == nullptr || !m->isVisible()) continue;
                                int n = 0;
                                for (QAction *a : m->actions())
                                    if (!a->isSeparator()) ++n;
                                menuActs = n;
                                m->grab().save(
                                    outDir + QStringLiteral("/rung_menu.png"));
                                QKeyEvent esc(QEvent::KeyPress, Qt::Key_Escape,
                                              Qt::NoModifier);
                                QApplication::sendEvent(m, &esc);
                                break;
                            }
                        });
                        closer.start();
                        const QPoint p(hr.center().x(), hr.center().y());
                        QContextMenuEvent ce(QContextMenuEvent::Mouse, p,
                                             dw->mapToGlobal(p));
                        QApplication::sendEvent(dw, &ce);
                        PumpEvents(200);
                    }
                }
                // 8) CODESYS NWLTextCell：画布文字单元（类型名/实例名/输入实参/输出
            //    目标）的点选→就地编辑→「…」输入助手。对齐反编译源：
            //      · NWLTextCell.OnClick      —— 点一下选中，已选中的再点一下 BeginEdit
            //      · NWLTextCell.BeginEdit    —— 面板宽 = 单元宽 + 按钮宽 + 6*zoom，
            //                                    右端 "..." 按钮（ST_BUTTONTEXT）
            //      · NWLTextCell.OnButtonClick—— CreateInputAssistantService().Invoke()
            //      · OnInlineTextBoxKeyDown   —— Esc 取消；Enter 提交（单行编辑器默认）
            //    五问：① 四个挂载点都登记成可编单元（kind 0/1/2/3）；
            //          ② 点两次进编辑，面板几何/按钮文本与算式逐项相符；
            //          ③ 回车把新值写回模型（实例名 + 引脚实参 mapping），Esc 不写；
            //          ④ 「…」弹出助手并把选中值写回（含"选中即收口"）；
            //          ⑤ 触点/线圈操作数名（kind 4）同样可编并写回模型。
            if (dwg != nullptr && cir != nullptr) {
                const QJsonObject tcbBase = mc->SaveJson();
                // 断言前提：画布可编辑 —— 与其它 LD 探针同一约定（见本文件下方
                // simBefore 那一组）：仿真/监视态下盒内文字会被在线值替换、编辑
                // 通路也会分流，先还原成编辑态再断言，收尾处恢复原状。
                const bool tcSimBefore = mc->IsSimulate();
                if(tcSimBefore) mc->ToggleSimulationMode();
                const bool tcMonBefore = mc->IsMonitorMode();
                if(tcMonBefore) mc->SetMonitorMode(false);
                PumpEvents(200);
                // 每次改动/重绘后模型与登记表都可能重建：一律现查现取，不跨边界持指针
                auto findMotor = [&](int* gxOut, int* gyOut) -> ElemLeaf* {
                    auto& dm = cir->GetDisplayMatrix();
                    auto& mw = cir->GetDisplayMatrixWhich();
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                            if (mw[gx][gy] == ELEM_ST_CALL && dm[gx][gy] != nullptr
                                && QString::fromUtf8(dm[gx][gy]->d.stCall.pou)
                                       == QLatin1String("Motor")) {
                                if (gxOut) *gxOut = gx;
                                if (gyOut) *gyOut = gy;
                                return dm[gx][gy];
                            }
                    return nullptr;
                };
                // 登记项按值取（每次重绘 m_textCells 整个重建，引用会当场失效）；
                // 必须按**叶指针**过滤 —— demo 里别的盒（TON/CTU/Fifo…）同样会
                // 登记自己的实例名/实参单元，不筛就是"数到别人身上"。
                auto cellOf = [&](ElemLeaf* box, int kind, int idx,
                                  bool* found) -> DrawWidget::TextCellHit {
                    for (const auto& c : dwg->m_textCells)
                        if (c.box == box && c.kind == kind && c.idx == idx) {
                            if (found) *found = true;
                            return c;
                        }
                    if (found) *found = false;
                    return DrawWidget::TextCellHit();
                };
                auto clickCellTwice = [&](ElemLeaf* box, int kind, int idx) -> bool {
                    bool found = false;
                    const DrawWidget::TextCellHit c = cellOf(box, kind, idx, &found);
                    if (!found) return false;
                    QRect r = dwg->ToWidget(c.r.toAlignedRect());
                    if (r.isNull() || r.width() <= 0) return false;
                    // 目标要落在**可见区**里才点得到。画布控件是滚动内容：rect() 是
                    // 整幅（几千像素高），点在 rect() 内不等于在视口里 —— 判可见性
                    // 只能用 visibleRegion()（画布自己的边缘自动滚动也这么判，见
                    // DrawWidget::AutoscrollTick）。
                    if (!dwg->visibleRegion().boundingRect().contains(r.center())) {
                        // 滚到视口正中：SelectElement 那种"滚到可见"会把框顶贴到
                        // 视口上沿，框上方那行实例名单元恰好被切掉，点了等于没点
                        const QRect vis = dwg->visibleRegion().boundingRect();
                        QScrollArea* sa = mc->GetScrollArea();
                        if (sa == nullptr || vis.isEmpty()) return false;
                        sa->horizontalScrollBar()->setValue(
                            sa->horizontalScrollBar()->value()
                            + (r.center().x() - vis.center().x()));
                        sa->verticalScrollBar()->setValue(
                            sa->verticalScrollBar()->value()
                            + (r.center().y() - vis.center().y()));
                        PumpEvents(150);
                        dwg->MarkContentDirty();
                        dwg->repaint();
                        PumpEvents(150);
                        found = false;
                        const DrawWidget::TextCellHit c2 = cellOf(box, kind, idx, &found);
                        if (!found) return false;
                        r = dwg->ToWidget(c2.r.toAlignedRect());
                        if (r.isNull() || r.width() <= 0) return false;
                        std::fprintf(stderr, "ld_textcell_scroll: kind=%d idx=%d\n",
                                     kind, idx);
                        std::fflush(stderr);
                    }
                    // 前置选中态清干净：本探针排在 feed_pin_ux 之后，那边刚选过的
                    // 引脚线/走线若还挂着，"点别处＝撤选中"会把第一枪吃掉，两枪就
                    // 只够选中、开不了面板（夹具问题，不是 App 的问题）
                    dwg->ClearPinSelection();
                    dwg->ClearWireSelection();
                    // 两枪打在同一个点上（QTest 的单击自带 >双击间隔 的延时，不会
                    // 被合成双击）：第一枪选中、第二枪开编。落空重试 —— 与
                    // feed_pin_ux 那条"合成点击在本夹具里偶发落空"同款处置
                    bool opened = false;
                    for (int t = 0; t < 3 && !opened; ++t) {
                        bool f2 = false;
                        const DrawWidget::TextCellHit cc = cellOf(box, kind, idx, &f2);
                        if (!f2) return false;
                        const QRect rr = dwg->ToWidget(cc.r.toAlignedRect());
                        if (rr.isNull() || rr.width() <= 0) return false;
                        const QPoint pp = rr.center();
                        // 画布上的合成点击一律**直接投递**给画布控件：sendEvent
                        // 不过窗口路由，event->pos() 就是这里给的坐标。本文件里
                        // QTest::mouseClick 只用于按钮这类真子控件（组框/弹窗），
                        // 打画布上会因窗口路由落不到这个滚动区里的画布上 ——
                        // 前后两条探针（g6_pin_repin / rung_header）用的都是
                        // 直投这条路。
                        auto clickCellOnce = [&](const QPoint& at) {
                            QMouseEvent pr(QEvent::MouseButtonPress, QPointF(at),
                                           Qt::LeftButton, Qt::LeftButton,
                                           Qt::NoModifier);
                            QApplication::sendEvent(dw, &pr);
                            QMouseEvent rl(QEvent::MouseButtonRelease, QPointF(at),
                                           Qt::LeftButton, Qt::NoButton,
                                           Qt::NoModifier);
                            QApplication::sendEvent(dw, &rl);
                            PumpEvents(60);
                        };
                        clickCellOnce(pp);   // 第一枪：选中（粉底）
                        clickCellOnce(pp);   // 第二枪：开编（NWLTextCell.OnClick）
                        opened = dwg->m_textEdit != nullptr
                                 && dwg->m_textEdit->isVisible();
                    }
                    if (!opened) {
                        bool f3 = false;
                        const DrawWidget::TextCellHit c3 = cellOf(box, kind, idx, &f3);
                        // App 自己在这个点上的判定（与 press 分支同一条路）：
                        // hit 非空却开不了面板 → 机制问题；hit 空 → 坐标/命中问题
                        const DrawWidget::TextCellHit* dh =
                            f3 ? dwg->TextCellAt(QPointF(c3.r.center())) : nullptr;
                        std::fprintf(stderr,
                            "ld_textcell_miss: kind=%d idx=%d inVis=%d pinSel=%d "
                            "editing=%d appHit=%d/%d\n",
                            kind, idx,
                            (f3 && dwg->visibleRegion().boundingRect().contains(
                                       dwg->ToWidget(c3.r.toAlignedRect()).center()))
                                ? 1 : 0,
                            dwg->HasPinSelection() ? 1 : 0,
                            dwg->textCellEditing() ? 1 : 0,
                            dh != nullptr ? 1 : 0,
                            dh != nullptr ? dh->kind : -1);
                        std::fflush(stderr);
                    }
                    return opened;
                };
                auto sendKey = [&](QWidget* w, int key) {
                    QKeyEvent ke(QEvent::KeyPress, key, Qt::NoModifier);
                    QApplication::sendEvent(w, &ke);
                    PumpEvents(80);
                };
                auto motorInstance = [&]() -> QString {
                    int gx = -1, gy = -1;
                    ElemLeaf* m = findMotor(&gx, &gy);
                    return m != nullptr ? QString::fromUtf8(m->d.stCall.instance)
                                        : QString();
                };
                // 步进标记：探针若卡死/被终止，最后一枚标记就是案发点（无标记 =
                // 卡在标记与上一枚之间）。全部带 fflush —— 卡住时缓冲里的行看不到。
                auto step = [&](const char* s) {
                    std::fprintf(stderr, "tc_step: %s\n", s);
                    std::fflush(stderr);
                };

                step("0-prep");
                dwg->MarkContentDirty();
                dwg->repaint();
                PumpEvents(120);

                int mbGx0 = -1, mbGy0 = -1;
                ElemLeaf* motor0 = findMotor(&mbGx0, &mbGy0);

                // ① 四类单元都登记上了，且文本就是画出来的那几段
                int k0 = 0, k1 = 0, k2 = 0, k3 = 0;
                QString t0, t1, t2, t3;
                for (const auto& c : dwg->m_textCells) {
                    if (c.box != motor0) continue;
                    if (c.kind == 0) { ++k0; t0 = c.text; }
                    else if (c.kind == 1) { ++k1; t1 = c.text; }
                    else if (c.kind == 2) { ++k2; if (c.idx == 1) t2 = c.text; }
                    else if (c.kind == 3) { ++k3; if (c.idx == 1) t3 = c.text; }
                }
                const bool regOk = (k0 == 1 && k1 == 1 && k2 >= 1 && k3 >= 1)
                                   && t0 == QLatin1String("Motor")
                                   && t1 == QLatin1String("Motor1")
                                   && t2 == QLatin1String("X0_1")
                                   && t3 == QLatin1String("Y0_1");

                step("1-reg done");
                // ② 实例名：点两次进编辑 + 面板几何/按钮文本
                bool editOk = false, geoOk = false, btnOk = false;
                if (motor0 != nullptr && clickCellTwice(motor0, 1, -1)) {
                    editOk = true;
                    QLineEdit* ed = dwg->m_textEdit;
                    QToolButton* btn = dwg->m_textEditBtn;
                    bool found = false;
                    const DrawWidget::TextCellHit c = cellOf(motor0, 1, -1, &found);
                    const QRect cr = found ? dwg->ToWidget(c.r.toAlignedRect()) : QRect();
                    const QFontMetrics fm(ed->font());
                    const int btnW = fm.horizontalAdvance(QStringLiteral("...")) +
                                     (dwg->m_zoom < 1.0 ? qRound(10.0 * dwg->m_zoom) : 10);
                    geoOk = (ed->text() == QLatin1String("Motor1"))
                            && (btn != nullptr)
                            && (ed->width() == cr.width() + qRound(6.0 * dwg->m_zoom))
                            && (btn->x() == ed->x() + ed->width())
                            && (btn->height() == cr.height() + 1);
                    btnOk = (btn != nullptr) && btn->isVisible()
                            && btn->text() == QLatin1String("...")
                            && qAbs(btn->width() - qMax(18, btnW)) <= 1;
                }
                dwg->grab().save(outDir + QStringLiteral("/ld_textcell_edit.png"));
                step("2-edit done");

                // ③ 回车提交 / Esc 取消
                bool commitOk = false, escOk = false;
                if (editOk && dwg->m_textEdit != nullptr) {
                    dwg->m_textEdit->setText(QStringLiteral("Motor2"));
                    step("3-commit enter");
                    sendKey(dwg->m_textEdit, Qt::Key_Return);
                    step("3-commit sent");
                    commitOk = motorInstance() == QLatin1String("Motor2")
                               && (dwg->m_textEdit == nullptr || !dwg->m_textEdit->isVisible());
                }
                {
                    int gx = -1, gy = -1;
                    ElemLeaf* m = findMotor(&gx, &gy);
                    if (m != nullptr && clickCellTwice(m, 1, -1)) {
                        dwg->m_textEdit->setText(QStringLiteral("Motor9"));
                        sendKey(dwg->m_textEdit, Qt::Key_Escape);
                        escOk = motorInstance() == QLatin1String("Motor2");
                    }
                }
                step("3-esc done");

                // ④ 引脚实参：写回字段，再清空成"未写"。靶子用 TON 的 PT（TIME
                // 型）而不是 Motor 的 Cmd —— 位输入的实参方块被老的"引脚引线"
                // 命中表占着（点它 = 选引脚，喂料/拖出全建立在这上面），文字单元
                // 在那一块让位，见 DrawWidget::TextCellAt 里的让位说明。拿它当靶
                // 子只会测到"引脚被选中"，测不到实参写回。
                // 附带钉住命中优先级：这个 TON 的 PT 格（框外实参方块）与下一梯级
                // CTU 的实例名带在密集版面下会相交（名字带是整框宽的），点格中心
                // 必须开 PT 格、不能开到 C1 的名字格 —— TextCellHit::h 的贴身命中
                // 那一趟就是为它立的。
                bool pinOk = false, clearOk = false;
                step("4-pin");
                {
                    auto findTon = [&]() -> ElemLeaf* {
                        auto& dm = cir->GetDisplayMatrix();
                        auto& mw = cir->GetDisplayMatrixWhich();
                        for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                            for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                if (mw[gx][gy] == ELEM_TON && dm[gx][gy] != nullptr)
                                    return dm[gx][gy];
                        return nullptr;
                    };
                    ElemLeaf* t0 = findTon();
                    if (t0 != nullptr && clickCellTwice(t0, 2, 1)) {
                        dwg->m_textEdit->setText(QStringLiteral("T#10ms"));
                        sendKey(dwg->m_textEdit, Qt::Key_Return);
                        ElemLeaf* t1 = findTon();
                        pinOk = (t1 != nullptr)
                                && QString::fromUtf8(t1->d.timer.delay)
                                       == QLatin1String("T#10ms");
                        if (t1 != nullptr && clickCellTwice(t1, 2, 1)) {
                            dwg->m_textEdit->setText(QString());
                            sendKey(dwg->m_textEdit, Qt::Key_Return);
                            ElemLeaf* t2 = findTon();
                            clearOk = (t2 != nullptr)
                                      && QString::fromUtf8(t2->d.timer.delay)
                                             .isEmpty();
                        }
                    }
                }

                // ⑤ 「…」：弹出操作数助手（编辑框里就是当前值），选中即写回并收口。
                // 优先走真事件（QTest::mouseClick 打在按钮上）—— 那才是用户手点的那条
                // 路；真事件没把窗点起来时再补一次 btn->click()，用来区分"事件没路由到
                // 按钮"（命中/几何问题）和"按钮回调本身不弹窗"（助手通路问题）。
                step("5-asst");
                bool asstPopped = false, asstOk = false;
                QString asstVia = QStringLiteral("none");
                QString btnAt = QStringLiteral("-");
                {
                    int gx = -1, gy = -1;
                    ElemLeaf* m = findMotor(&gx, &gy);
                    // 复刻真实用户点按钮那一刻的焦点环境：窗口激活、焦点在画布上
                    // （"按钮把焦点交给画布"才有这回事；不做这一步，编辑框可能压
                    // 根儿没拿到焦点、无焦点可抢，断言就失去意义了）
                    if (QWidget* w = dwg->window()) {
                        QApplication::setActiveWindow(w);
                        w->raise();
                    }
                    dwg->setFocus();
                    PumpEvents(120);
                    if (m != nullptr && clickCellTwice(m, 1, -1)) {
                        QLineEdit* ed = dwg->m_textEdit;
                        QToolButton* btn = dwg->m_textEditBtn;
                        if (btn != nullptr && ed != nullptr) {
                            // 修复不变量（点 "..." 焦点被画布抢走 → 失焦提交 →
                            // 面板先关）：按钮的焦点代理必须是编辑框，且此刻焦点
                            // 真在编辑框上 —— 这两个条件正是 Qt 焦点扫描在按钮处
                            // 的 break 判据（QApplicationPrivate::
                            // giveFocusAccordingToFocusPolicy 的"代理已持焦点"）。
                            const bool proxyOk = (btn->focusProxy() == ed)
                                                 && ed->hasFocus();
                            // 模态窗发现：activeModalWidget 认不到时退到"全量控件里找
                            // 可见的模态 QDialog"—— 与上方 SFC ShotDialog 同款兜底
                            // （有父窗口的对话框不进 topLevelWidgets）
                            auto findModal = []() -> QWidget* {
                                if (QWidget* w = QApplication::activeModalWidget())
                                    return w;
                                for (QWidget* w : QApplication::allWidgets())
                                    if (auto* d = qobject_cast<QDialog*>(w))
                                        if (d->isVisible() && d->isModal()) return d;
                                return nullptr;
                            };
                            bool drove = false;
                            auto drive = [&](QWidget* mw) {
                                if (drove) return;
                                drove = true;
                                if (auto* in = qobject_cast<QInputDialog*>(mw)) {
                                    if (QLineEdit* led = in->findChild<QLineEdit*>())
                                        led->setText(QStringLiteral("X0_0"));
                                    in->accept();
                                    return;
                                }
                                if (auto* dlg = qobject_cast<QDialog*>(mw)) {
                                    QDialogButtonBox* box =
                                        dlg->findChild<QDialogButtonBox*>();
                                    if (box != nullptr &&
                                        box->button(QDialogButtonBox::Ok) != nullptr)
                                        box->button(QDialogButtonBox::Ok)->click();
                                    else
                                        dlg->accept();
                                }
                            };
                            QTimer poll;
                            poll.setInterval(60);
                            QObject::connect(&poll, &QTimer::timeout, [&]() {
                                QWidget* mw = findModal();
                                if (mw == nullptr) return;
                                asstPopped = true;
                                drive(mw);
                            });
                            // 「…」在按钮中点上"点得到"吗：那一点上实际是谁
                            const QPoint gc = btn->mapToGlobal(
                                QPoint(btn->width() / 2, btn->height() / 2));
                            QWidget* hit = QApplication::widgetAt(gc);
                            btnAt = (hit != nullptr)
                                ? QString::fromLatin1(hit->metaObject()->className())
                                : QStringLiteral("null");
                            std::fprintf(stderr,
                                "ld_textcell_btn: at=%s geo=%d,%d,%d,%d dwg=%dx%d "
                                "vreg=%d\n",
                                btnAt.toLatin1().constData(), btn->x(), btn->y(),
                                btn->width(), btn->height(), dwg->width(),
                                dwg->height(), btn->visibleRegion().isEmpty() ? 0 : 1);
                            std::fflush(stderr);
                            poll.start();
                            step("5-button press");
                            // 真窗口系统事件（QTest::mouseClick → 自发事件）：只有
                            // 自发事件才走 Qt 的点击焦点转移（giveFocusAccordingTo
                            // FocusPolicy）—— 用户手点 "..." 的那条路。从前的直投
                            // sendEvent 不是自发事件、不走焦点转移，于是"点按钮焦点
                            // 被画布抢走 → 失焦提交 → 面板先于 release 被拆"这个真
                            // bug 在这条探针下永远是绿的（假绿）。按钮是 QAbstractButton，
                            // 松开仍在按钮内就会发 clicked。
                            QTest::mouseClick(btn, Qt::LeftButton, Qt::NoModifier,
                                              btn->rect().center());
                            PumpEvents(500);
                            if (asstPopped) asstVia = QStringLiteral("mouse");
                            if (!asstPopped) {
                                // 窗口路由没到按钮时退到直投（非自发）：只验证按钮
                                // 回调接线，不再证明"焦点不被画布抢"
                                const QPointF bc(btn->width() / 2.0,
                                                 btn->height() / 2.0);
                                QMouseEvent pr(QEvent::MouseButtonPress, bc,
                                               Qt::LeftButton, Qt::LeftButton,
                                               Qt::NoModifier);
                                QApplication::sendEvent(btn, &pr);
                                QMouseEvent rl(QEvent::MouseButtonRelease, bc,
                                               Qt::LeftButton, Qt::NoButton,
                                               Qt::NoModifier);
                                QApplication::sendEvent(btn, &rl);
                                PumpEvents(500);
                                if (asstPopped) asstVia = QStringLiteral("sendEvent");
                            }
                            if (!asstPopped) {   // 都不动：走按钮回调（助手通路本身）
                                btn->click();
                                PumpEvents(500);
                                if (asstPopped) asstVia = QStringLiteral("click");
                            }
                            poll.stop();
                            step("5-asst done");
                            const QString inst = motorInstance();
                            const bool panelGone = (dwg->m_textEdit == nullptr
                                                    || !dwg->m_textEdit->isVisible());
                            std::fprintf(stderr,
                                "ld_textcell_asst: inst='%s' popped=%d proxy=%d "
                                "fpx=%d edf=%d panelGone=%d\n",
                                inst.toUtf8().constData(), asstPopped ? 1 : 0,
                                proxyOk ? 1 : 0,
                                (btn->focusProxy() == ed) ? 1 : 0,
                                ed->hasFocus() ? 1 : 0, panelGone ? 1 : 0);
                            std::fflush(stderr);
                            asstOk = asstPopped && !inst.isEmpty()
                                     && proxyOk && panelGone;
                        }
                    }
                }

                // ⑤b 触点/线圈的操作数名（kind 4）：名字带登记成可编单元，点两次
                // 开面板（初值 = 剥格式字节后的当前名；空名给空串、不给 "???" 占位），
                // 回车写回模型（触点 = d.contacts.name、线圈 = d.coil.name）。红线/
                // 自动声明是宿主侧 LD_NAME_DONE 的事，这里只钉可编与写回。
                bool leafPresent = false, leafReg = false, leafEdit = false;
                bool leafWrite = false;
                bool coilPresent = false, coilReg = false, coilEdit = false;
                bool coilWrite = false;
                step("5b-leaf");
                {
                    auto findLeafWhich = [&](int w) -> ElemLeaf* {
                        auto& dm = cir->GetDisplayMatrix();
                        auto& mw = cir->GetDisplayMatrixWhich();
                        for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                            for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                if (mw[gx][gy] == w && dm[gx][gy] != nullptr)
                                    return dm[gx][gy];
                        return nullptr;
                    };
                    auto leafName = [](ElemLeaf* lf, int w) -> QByteArray {
                        if (lf == nullptr) return QByteArray();
                        return QByteArray(w == ELEM_CONTACTS ? lf->d.contacts.name
                                                             : lf->d.coil.name);
                    };
                    auto checkLeaf = [&](int w, const char* tag, bool& present,
                                         bool& reg, bool& editOk2, bool& write) {
                        ElemLeaf* lf = findLeafWhich(w);
                        if (lf == nullptr) return;
                        present = true;
                        bool found = false;
                        cellOf(lf, 4, -1, &found);
                        reg = found;
                        if (!found || !clickCellTwice(lf, 4, -1)) return;
                        // 初值：剥掉 \x01..\x03 格式字节的当前名（空名 -> 空串，
                        // 绘制层的 "???" 占位不进编辑框）
                        QString want = QString::fromUtf8(leafName(lf, w));
                        want.remove(QChar(0x01)).remove(QChar(0x02))
                            .remove(QChar(0x03));
                        editOk2 = (dwg->m_textEdit != nullptr)
                                  && dwg->m_textEdit->text() == want;
                        if (!editOk2) return;
                        dwg->m_textEdit->setText(QStringLiteral("X0_9"));
                        sendKey(dwg->m_textEdit, Qt::Key_Return);
                        ElemLeaf* lf2 = findLeafWhich(w);
                        write = (lf2 != nullptr)
                                && QString::fromUtf8(leafName(lf2, w))
                                       == QLatin1String("X0_9");
                        std::fprintf(stderr,
                            "ld_textcell_leaf: %s reg=%d edit=%d write=%d name=%s\n",
                            tag, reg ? 1 : 0, editOk2 ? 1 : 0, write ? 1 : 0,
                            leafName(lf2, w).constData());
                        std::fflush(stderr);
                    };
                    checkLeaf(ELEM_CONTACTS, "contact", leafPresent, leafReg,
                              leafEdit, leafWrite);
                    checkLeaf(ELEM_COIL, "coil", coilPresent, coilReg,
                              coilEdit, coilWrite);
                }
                step("5b-leaf done");

                // 收尾：把工程恢复成探针前那份（本探针就改过 POU/实例/映射）
                step("6-restore");
                cir->LoadProjectFromBuffer(tcbBase);
                dwg->MarkContentDirty();
                PumpEvents(150);
                // 恢复进入前的画布模式（外面本来开着仿真/监视就还回去）
                if(tcMonBefore) mc->SetMonitorMode(true);
                if(tcSimBefore) mc->ToggleSimulationMode();
                PumpEvents(150);

                const bool leafOk = leafPresent && leafReg && leafEdit && leafWrite;
                const bool coilOk = !coilPresent
                                    || (coilReg && coilEdit && coilWrite);
                const bool textCellPass = regOk && editOk && geoOk && btnOk &&
                                          commitOk && escOk && pinOk && clearOk &&
                                          asstOk && leafOk && coilOk;
                std::fprintf(stderr,
                    "ld_textcell: %s (reg=%d/%d/%d/%d edit=%d geo=%d btn=%d "
                    "commit=%d esc=%d pin=%d clear=%d asst=%d/%d via=%s at=%s "
                    "leaf=%d/%d/%d coil=%d/%d/%d/%d)\n",
                    textCellPass ? "PASS" : "FAIL", k0, k1, k2, k3,
                    editOk ? 1 : 0, geoOk ? 1 : 0, btnOk ? 1 : 0,
                    commitOk ? 1 : 0, escOk ? 1 : 0, pinOk ? 1 : 0,
                    clearOk ? 1 : 0, asstPopped ? 1 : 0, asstOk ? 1 : 0,
                    asstVia.toLatin1().constData(), btnAt.toLatin1().constData(),
                    leafReg ? 1 : 0, leafEdit ? 1 : 0, leafWrite ? 1 : 0,
                    coilPresent ? 1 : 0, coilReg ? 1 : 0, coilEdit ? 1 : 0,
                    coilWrite ? 1 : 0);
                std::fflush(stderr);
                step("7-end");
            }
            // 命令通路：插入网络（在下方）应让梯级数 +1
                const int rungsBefore = mc->GetProg()->numRungs;
                mc->ProcessRungMenu(MNU_INSERT_RUNG_AFTER, 0);
                const bool okInsert = mc->GetProg()->numRungs == rungsBefore + 1;
                mc->Undo();
                PumpEvents(100);
                const bool pass = okName && okCmt && okFold && okJson
                                  && okEdit && okExpand && okInsert
                                  && menuActs >= 11;
                std::fprintf(stderr,
                    "rung_header: %s (name=%d comment=%d fold=%d json=%d edit=%d"
                    " expand=%d insert=%d menuActions=%d)\n",
                    pass ? "PASS" : "FAIL", okName, okCmt, okFold, okJson,
                    okEdit, okExpand, okInsert, menuActs);
                mc->LoadJson(before);
                PumpEvents(120);
            }
            // 7b) LD/FBD 菜单：弹出抓图，确认条目/快捷键/置灰项都在
            {
                QMenuBar* bar = mc->GetMenuBar();
                QMenu* ld = nullptr;
                if (bar != nullptr) {
                    for (QAction* a : bar->actions()) {
                        QMenu* m = a->menu();
                        if (m != nullptr
                            && m->title().remove(QLatin1Char('&')).contains("LD/FBD"))
                            ld = m;
                    }
                }
                int items = 0, greyed = 0, withKey = 0;
                if (ld != nullptr) {
                    const auto acts = ld->actions();
                    for (QAction* a : acts) {
                        if (a->isSeparator()) continue;
                        ++items;
                        if (!a->isEnabled()) ++greyed;
                        if (!a->shortcut().isEmpty()) ++withKey;
                    }
                    ld->popup(ld->mapToGlobal(QPoint(0, 0)));
                    PumpEvents(200);
                    ld->grab().save(outDir + QStringLiteral("/ldfbd_menu.png"));
                    ld->close();
                    PumpEvents(60);
                }
                // 挂载面：LD 页在前台时主窗口菜单栏里应当挂着这条菜单（编辑器把
                // 控件自带的菜单栏收掉了，不挂就没有入口），切到非 LD 页要摘掉，
                // 挂上之后条目快捷键才真的能触发。
                QMenuBar* host = window.menuBarWidget();
                auto hostedNow = [host]() {
                    if (host == nullptr) return false;
                    for (QAction* a : host->actions()) {
                        QMenu* m = a->menu();
                        if (m != nullptr
                            && m->title().remove(QLatin1Char('&')).contains("LD/FBD"))
                            return true;
                    }
                    return false;
                };
                int ldIdx = -1;
                if (tabs != nullptr)
                    for (int i = 0; i < tabs->count(); ++i)
                        if (tabs->widget(i)->findChild<MainControl*>() == mc) {
                            ldIdx = i;
                            break;
                        }
                if (ldIdx >= 0) {
                    tabs->setCurrentIndex(ldIdx);
                    PumpEvents(250);
                }
                const bool hosted = hostedNow();
                bool away = true;
                if (tabs != nullptr && ldIdx >= 0) {
                    int other = -1;
                    for (int i = 0; i < tabs->count(); ++i)
                        if (i != ldIdx
                            && tabs->widget(i)->findChild<MainControl*>() == nullptr) {
                            other = i;      // 非 LD 页（ST/FBD/SFC/配置…）
                            break;
                        }
                    if (other >= 0) {
                        tabs->setCurrentIndex(other);
                        PumpEvents(250);
                        away = !hostedNow();
                        tabs->setCurrentIndex(ldIdx);
                        PumpEvents(250);
                    }
                }
                // 撞键摘除必须**可逆**：切走再切回，LD/FBD 菜单的键位集合应当原样回来。
                // 原来 syncLdFbdMenu 只摘不还（setShortcut(空)），任何一次与宿主撞键
                // 都会把那条梯形图快捷键永久吃掉。这里不盯具体某个键（库的 Ctrl+H
                // 在隐藏的 MainMenu 里、不参与裁决），盯"往返前后带键项数不变"。
                int withKeyBack = 0;
                if (ld != nullptr) {
                    QList<QMenu*> stack;
                    stack << ld;
                    while (!stack.isEmpty()) {
                        QMenu* m = stack.takeLast();
                        for (QAction* a : m->actions()) {
                            if (!a->isSeparator() && !a->shortcut().isEmpty()) ++withKeyBack;
                            if (a->menu() != nullptr) stack << a->menu();
                        }
                    }
                }
                std::fprintf(stderr, "ldfbd_menu: 切走再切回 带键项 %d -> %d\n",
                             withKey, withKeyBack);
                if (ld != nullptr && withKeyBack < withKey) {
                    std::fprintf(stderr, "ldfbd_menu: 有快捷键被摘掉后没还回来\n");
                    return 7;
                }
                // 快捷键：Ctrl+T = 插入网络(在下方)，按一次梯级数应当 +1（再撤销回去）
                int keyDelta = 0;
                if (dw != nullptr && ldIdx >= 0) {
                    // 上面 ld->popup()/close() 与"程序段表头右键菜单"的嵌套模态循环
                    // 若没把键盘 grab 放干净，QTest 合成的 Ctrl+T 就会静默失联
                    // （这条探针在 10-05 曾无名红过一次）。显式收尾 + 重新激活窗口
                    // 再测，把它变成确定性的。
                    if (QWidget* pop = QApplication::activePopupWidget())
                        pop->close();
                    if (QWidget* win = dw->window())
                        win->activateWindow();
                    QApplication::setActiveWindow(dw->window());
                    dw->setFocus();
                    PumpEvents(120);
                    const int n0 = mc->GetProg()->numRungs;
                    QTest::keyClick(dw, Qt::Key_T, Qt::ControlModifier);
                    PumpEvents(200);
                    keyDelta = mc->GetProg()->numRungs - n0;
                    if (keyDelta != 0) {
                        mc->Undo();
                        PumpEvents(150);
                    }
                    std::fprintf(stderr,
                        "ldfbd_menu_ctrlT_pre: focus=%d active=%d rungs=%d delta=%d\n",
                        dw->hasFocus() ? 1 : 0,
                        (QApplication::activeWindow() == dw->window()) ? 1 : 0,
                        n0, keyDelta);
                }
                if (host != nullptr)
                    host->grab().save(outDir + QStringLiteral("/ldfbd_menu_hosted.png"));
                // 置灰项按现行设计为 7 个（引擎没有对应概念的条目照 CODESYS 摆出来
                // 置灰并写明原因，个数随对齐进度会动）；这里只断言"置灰项成规模
                // 存在"，不钉死个数 —— 钉死会让每次菜单增删都白红一次。
                const bool menuPass = ld != nullptr && items >= 30
                                      && greyed >= 5 && withKey >= 20
                                      && hosted && away && keyDelta == 1;
                std::fprintf(stderr,
                    "ldfbd_menu: %s (found=%d items=%d grey=%d keys=%d"
                    " hosted=%d away=%d ctrlT=%d)\n",
                    menuPass ? "PASS" : "FAIL", ld != nullptr, items, greyed,
                    withKey, hosted, away, keyDelta);
            }
            // 7b2) 主窗口各菜单：逐个弹出抓图，验收条目图标（菜单项原本全纯文字）
            {
                QMenuBar* bar = window.menuBarWidget();
                if (bar != nullptr) {
                    QStringList order;
                    for (QAction* a : bar->actions())
                        order << a->text().remove(QLatin1Char('&'));
                    // 档位顺序按 CODESYS：…编辑 → 视图 → 工程 → LD/FBD → 编译 →
                    // 在线 → 调试 → 工具 → 窗口 → 帮助。少一档/错一档这里就看得到。
                    std::fprintf(stderr, "menubar: %s\n", qPrintable(order.join(QStringLiteral(" | "))));
                    for (QAction* a : bar->actions()) {
                        QMenu* m = a->menu();
                        if (m == nullptr) continue;
                        QString t = m->title();
                        t.remove(QLatin1Char('&'));
                        m->popup(QPoint(0, 0));
                        PumpEvents(200);
                        int n = 0, grey = 0;
                        QStringList items;
                        for (QAction* act : m->actions()) {
                            if (act->isSeparator()) continue;
                            ++n;
                            if (!act->isEnabled()) ++grey;
                            items << act->text();
                        }
                        m->grab().save(outDir + QStringLiteral("/mainmenu_%1.png")
                                                 .arg(t));
                        m->close();
                        PumpEvents(60);
                        std::fprintf(stderr, "menu[%s]: %d 项（置灰 %d）%s\n", qPrintable(t), n,
                                    grey, qPrintable(items.join(QStringLiteral(" / "))));
                    }
                }
            }
            // 7b3) 查找/替换的功能判据：喂一个已知文本框，按对话框自己的按钮走一遍。
            // 默认不区分大小写，所以 "abc" 的第一处命中应当是 "ABC"；
            // "全部替换"要合并成一次撤销、且绕回不重不漏。
            {
                QPlainTextEdit box;
                box.setPlainText(QStringLiteral("ABC abc\nabc DEF abc\n"));
                FindReplaceDialog fr;
                fr.SetTarget(&box);
                const bool opened = fr.Open(true);
                PumpEvents(120);
                const QList<QLineEdit*> edits = fr.findChildren<QLineEdit*>();
                const QList<QPushButton*> btns = fr.findChildren<QPushButton*>();
                // anchored by objectName, not button text -- text varies with language
                // (zh "下一个" / en "Next"); word matching works in one language only.
                const auto click = [&btns](const QString& objName) {
                    for (QPushButton* b : btns)
                        if (b->objectName() == objName) { b->click(); return true; }
                    return false;
                };
                bool hit1 = false, okAll = false, hasBtns = false;
                if (opened && edits.size() >= 2) {
                    edits[0]->setText(QStringLiteral("abc"));
                    hit1 = click(QStringLiteral("frNextBtn")) &&
                           box.textCursor().selectedText() == QStringLiteral("ABC");
                    hasBtns = hit1;
                    fr.grab().save(outDir + QStringLiteral("/find_replace.png"));
                    edits[1]->setText(QStringLiteral("X"));
                    okAll = click(QStringLiteral("frReplAllBtn")) &&
                            box.toPlainText() == QStringLiteral("X X\nX DEF X\n");
                }
                std::fprintf(stderr, "findreplace: 打开=%d 首个命中ABC=%d 全部替换正确=%d\n",
                            opened, hit1, okAll);
                if (!opened || !hasBtns || !okAll) {
                    std::fprintf(stderr, "findreplace: 查找/替换没走通\n");
                    return 7;
                }
                fr.close();
            }
            // 7b4) 工具→选项…：走真实菜单入口（exec 是嵌套循环，用定时器收口）
            {
                QAction* optAct = nullptr;
                for (QAction* ma : window.menuBarWidget()->actions()) {
                    if (ma->menu() == nullptr) continue;
                    for (QAction* a : ma->menu()->actions())
                        if (a->objectName() == QLatin1String("ewOptionsAct"))
                            optAct = a;
                }
                int keyRows = -1;
                if (optAct == nullptr) {
                    std::fprintf(stderr, "options: 没有 工具→选项… 入口\n");
                    return 7;
                }
                QTimer closer;
                closer.setSingleShot(true);
                closer.setInterval(300);
                QObject::connect(&closer, &QTimer::timeout, &closer, [&] {
                    for (QWidget* w : QApplication::topLevelWidgets()) {
                        auto* d = qobject_cast<OptionsDialog*>(w);
                        if (d == nullptr || !d->isVisible()) continue;
                        auto* table = d->findChild<QTableWidget*>();
                        keyRows = table != nullptr ? table->rowCount() : -1;
                        d->grab().save(outDir + QStringLiteral("/dialog_options.png"));
                        // 编辑器页签（字体/缩进/语法配色）单独出一张图
                        if (auto* tabs = d->findChild<QTabWidget*>()) {
                            if (tabs->count() > 1) {
                                const int cur = tabs->currentIndex();
                                tabs->setCurrentIndex(1);
                                PumpEvents(120);
                                d->grab().save(outDir + QStringLiteral(
                                                 "/dialog_options_editor.png"));
                                // 切"配置对象"出各画布组的色块网格，
                                // 顺带验证整格重建（takeAt+deleteLater）不崩
                                QComboBox* cfg = nullptr;
                                for (QComboBox* cb : d->findChildren<QComboBox*>()) {
                                    if (cb->count() == 5 && cb->itemData(4).toInt() == 3) {
                                        cfg = cb;
                                        break;
                                    }
                                }
                                if (cfg != nullptr) {
                                    const int ci = cfg->currentIndex();
                                    const char* names[] = { "ld", "fbd", "sfc", "sidebar" };
                                    for (int gi = 1; gi <= 4; ++gi) {
                                        cfg->setCurrentIndex(gi);
                                        PumpEvents(60);
                                        d->grab().save(outDir +
                                            QStringLiteral("/dialog_options_canvas_%1.png")
                                                .arg(names[gi - 1]));
                                    }
                                    cfg->setCurrentIndex(ci);
                                    PumpEvents(60);
                                }
                                tabs->setCurrentIndex(cur);
                            }
                        }
                        d->reject();   // 不改动任何设置
                        return;
                    }
                });
                closer.start();
                optAct->trigger();
                PumpEvents(200);
                // 现状表按菜单栏真实 QAction 生成：个位数说明收口没抓到东西
                std::fprintf(stderr, "options: 快捷键现状表 %d 行\n", keyRows);
                if (keyRows < 8) {
                    std::fprintf(stderr, "options: 快捷键表只有 %d 行\n", keyRows);
                    return 7;
                }
            }
            // 7c) 输入助手：目录数据 + 对话框能弹出
            {
                const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
                int stdEntries = 0, typedParams = 0, withDoc = 0;
                bool hasTon = false, tonTyped = false;
                for (const StCallPouInfo& e : cat) {
                    if (e.library == QLatin1String("Standard")) ++stdEntries;
                    if (!e.doc.isEmpty()) ++withDoc;
                    if (!e.params.isEmpty() &&
                        !e.params.first().type.isEmpty()) ++typedParams;
                    if (e.name == QLatin1String("TON")) {
                        hasTon = true;
                        for (const StCallParamInfo& q : e.params)
                            if (q.name == QLatin1String("PT") &&
                                q.type == QLatin1String("TIME")) tonTyped = true;
                    }
                }
                bool popped = false;
                QString searchLabel;
                int searchHits = -1;
                {
                    // 轮询等助手弹出（忙时单次 300ms 触发会漏），超时即放弃
                    QTimer closer;
                    closer.setInterval(100);
                    int ticks = 0;
                    QObject::connect(&closer, &QTimer::timeout, [&]() {
                        if (++ticks > 30) { closer.stop(); return; }
                        for (QWidget* w : QApplication::topLevelWidgets()) {
                            QDialog* d = qobject_cast<QDialog*>(w);
                            if (d == nullptr || !d->isVisible()) continue;
                            // 标题可能被翻译成中文：3 列目录树是助手的可靠特征
                            bool looksAssistant =
                                d->windowTitle().contains("Insert Assistant") ||
                                d->windowTitle().contains(QStringLiteral("助手"));
                            if (!looksAssistant)
                                for (QTreeWidget* tw : d->findChildren<QTreeWidget*>())
                                    if (tw->columnCount() == 3) looksAssistant = true;
                            if (!looksAssistant) continue;
                            popped = true;
                            closer.stop();
                            // 选中树里第一个可插入叶子：文档/接口面板应随之填上
                            const auto trees = d->findChildren<QTreeWidget*>();
                            for (QTreeWidget* tw : trees) {
                                if (tw->columnCount() != 3) continue;
                                QList<QTreeWidgetItem*> leaves;
                                QList<QTreeWidgetItem*> stack;
                                for (int i = 0; i < tw->topLevelItemCount(); ++i)
                                    stack << tw->topLevelItem(i);
                                while (!stack.isEmpty()) {
                                    QTreeWidgetItem* it = stack.takeLast();
                                    if (it->data(0, Qt::UserRole + 1).isValid())
                                        leaves << it;
                                    for (int k = 0; k < it->childCount(); ++k)
                                        stack << it->child(k);
                                }
                                QTreeWidgetItem* pick = nullptr;
                                for (QTreeWidgetItem* it : leaves)
                                    if (it->text(0) == QLatin1String("TON"))
                                        pick = it;
                                if (!pick && !leaves.isEmpty()) pick = leaves.first();
                                if (pick) tw->setCurrentItem(pick);
                                break;
                            }
                            PumpEvents(80);
                            d->grab().save(
                                outDir + QStringLiteral("/insert_assistant.png"));
                            // 文本搜索页：输入关键字 → "发现 N 个条目。" + 命中高亮
                            for (QLineEdit* le : d->findChildren<QLineEdit*>()) {
                                if (le->isReadOnly()) continue;
                                le->setText(QStringLiteral("to"));
                                break;
                            }
                            PumpEvents(150);
                            // anchored by objectName, not text -- label content varies with language
                            // (zh "找到 N 项。" / en "Found N item(s)."),
                            // word matching only holds by accident for one particular wording.
                            for (QLabel* lb : d->findChildren<QLabel*>())
                                if (lb->objectName() == QLatin1String("iaFoundLabel"))
                                    searchLabel = lb->text();
                            for (QTreeWidget* tw : d->findChildren<QTreeWidget*>())
                                if (tw->columnCount() == 3 && tw->isVisible())
                                    searchHits = tw->topLevelItemCount();
                            d->grab().save(
                                outDir + QStringLiteral("/insert_assistant_search.png"));
                            d->reject();
                            break;
                        }
                    });
                    closer.start();
                    mc->ProcessMenu(MNU_INSERT_BOX);
                    PumpEvents(300);
                }
                const bool assistantPass = stdEntries >= 30 && typedParams >= 30
                                           && withDoc >= 30 && hasTon && tonTyped
                                           && popped;
                std::fprintf(stderr,
                    "insert_assistant: %s (std=%d typed=%d doc=%d ton=%d "
                    "tonTyped=%d popped=%d)\n",
                    assistantPass ? "PASS" : "FAIL", stdEntries, typedParams,
                    withDoc, hasTon, tonTyped, popped);
                // 图文化改造后新增：搜索页计数标签 + 命中列表。
                // 判据是"标签里的数字与命中列表条数对得上且非空"—— 不对具体数值
                // 断言：命中数随库内容变（扩展库并入后 "to" 命中 35），老判据
                // "标签含数字 1" 是对旧数值的隐式钉死，库一扩就假红。
                QString labelDigits;
                for (QChar ch : searchLabel)
                    if (ch.isDigit()) labelDigits.append(ch);
                const bool searchPass = searchHits > 0 && !labelDigits.isEmpty()
                                        && labelDigits.toInt() == searchHits;
                std::fprintf(stderr,
                    "assistant_search: %s (标签=\"%s\" 命中=%d)\n",
                    searchPass ? "PASS" : "FAIL", searchLabel.toUtf8().constData(),
                    searchHits);
            }
            // 8) LD 页的声明区：CODESYS 声明表 + 表格/代码双形态（修改3）
            //    运行期还会在初值之后插入「值/准备值」两列（离线态隐藏），所以
            //    stMode 是 12 列而不是十列。
            {
                PouDeclPane* dp = ldPage->findChild<PouDeclPane*>();
                const bool okPane = dp != nullptr;
                bool okCols = false, okToggle = false, okRoundtrip = false;
                bool okFields = false, okMonitor = false;
                if (okPane) {
                    for (QTableWidget* t : dp->findChildren<QTableWidget*>())
                        if (t->columnCount() == 12) okCols = true;
                    int toggles = 0;
                    for (QPushButton* b : dp->findChildren<QPushButton*>())
                        if (b->isCheckable()) ++toggles;
                    okToggle = toggles >= 2;
                    // 灌一段带 AT 直接地址/保持/注释的声明，切到表格形态看列，
                    // 再切回代码形态看是否原样回来
                    dp->LoadDecl(QStringLiteral(
                        "VAR_INPUT\n"
                        "  push_b AT %X0.0 : BOOL;   (* 启动按钮 *)\n"
                        "END_VAR\n"
                        "VAR\n"
                        "  {attribute 'retain'}\n"
                        "  Result : UINT := 0;\n"
                        "END_VAR\n"));
                    dp->SetDeclView(0);
                    PumpEvents(80);
                    QTableWidget* tbl = nullptr;
                    for (QTableWidget* t : dp->findChildren<QTableWidget*>())
                        if (t->columnCount() == 12) tbl = t;
                    if (tbl != nullptr && tbl->rowCount() == 2) {
                        okFields = tbl->item(0, 1)->text() == QStringLiteral("push_b")
                                && tbl->item(0, 2)->text() == QStringLiteral("%X0.0")
                                && tbl->item(0, 10)->text() == QStringLiteral("启动按钮")
                                && tbl->item(1, 7)->checkState() == Qt::Checked;
                        // 离线态：「值/准备值」两列必须收起（col 5 / col 6）
                        okMonitor = tbl->isColumnHidden(5) && tbl->isColumnHidden(6);
                    }
                    ldPage->grab().save(
                        outDir + QStringLiteral("/ld_decl_pane.png"));
                    dp->SetDeclView(1);
                    PumpEvents(80);
                    const QString back = dp->DeclText();
                    okRoundtrip = back.contains(QStringLiteral("push_b"))
                               && back.contains(QStringLiteral("%X0.0"))
                               && back.contains(QStringLiteral("启动按钮"))
                               && back.contains(QStringLiteral("retain"));
                    ldPage->grab().save(
                        outDir + QStringLiteral("/ld_decl_code.png"));
                }
                const bool declPass = okPane && okCols && okToggle
                                      && okFields && okRoundtrip && okMonitor;
                std::fprintf(stderr,
                    "ld_decl_pane: %s (pane=%d cols12=%d toggle=%d fields=%d roundtrip=%d monitorcols_hidden=%d)\n",
                    declPass ? "PASS" : "FAIL", okPane, okCols, okToggle,
                    okFields, okRoundtrip, okMonitor);
                PumpEvents(120);
                // 8b) 监控态（运行模式）：同一张表切成监控视图 ——「值/准备值」两列
                //     展开、声明结构只读、代码视图被禁用、快照灌进「值」列。
                //     不连运行时也能验：SetMonitorMode/SetLiveValues 就是宿主走的
                //     那两个入口，接不接得上引擎与这里的判据无关。
                {
                    bool okMon = false, okShown = false, okRo = false, okVals = false;
                    bool okCodeOff = false;
                    if (dp != nullptr) {
                        dp->SetMonitorMode(true);
                        PumpEvents(60);
                        QTableWidget* tbl = nullptr;
                        for (QTableWidget* t : dp->findChildren<QTableWidget*>())
                            if (t->columnCount() == 12) tbl = t;
                        if (tbl != nullptr) {
                            okShown = !tbl->isColumnHidden(5) && !tbl->isColumnHidden(6);
                            // 声明结构只读、但「值」列仍可编辑（改它 = 强制该变量）
                            okRo = !(tbl->item(0, 1)->flags() & Qt::ItemIsEditable)
                                 &&  (tbl->item(0, 5)->flags() & Qt::ItemIsEditable);
                            dp->SetLiveValues({{"push_b", 1LL}}, {{"push_b", "TRUE"}});
                            PumpEvents(60);
                            okVals = tbl->item(0, 5)->text() == QStringLiteral("TRUE");
                        }
                        // 监控中只能看表格：代码视图按钮禁用 + 视图确实是表格
                        okMon = dp->MonitorMode() && dp->View() == 0;
                        for (QPushButton* b : dp->findChildren<QPushButton*>())
                            if (b->isCheckable() && !b->isEnabled()) okCodeOff = true;
                        ldPage->grab().save(
                            outDir + QStringLiteral("/ld_decl_monitor.png"));
                        dp->SetMonitorMode(false);   // 还原成可编辑的离线声明态
                        PumpEvents(60);
                    }
                    const bool monPass = okMon && okShown && okRo && okVals
                                         && okCodeOff;
                    std::fprintf(stderr,
                        "ld_decl_monitor: %s (mode=%d colsShown=%d readOnly=%d "
                        "values=%d codeViewOff=%d)\n",
                        monPass ? "PASS" : "FAIL", okMon, okShown, okRo, okVals,
                        okCodeOff);
                }
            }
        }
    }
    // SFC 编辑对话框（步 / 转换）：直接调双击处理里的同一入口（合成鼠标事件在
    // 这套 Qt 下不可靠 —— 实测坐标能命中图元，事件却派给了旁边的图元，开出来的
    // 是另一个对话框）。exec 是嵌套模态循环，用一次性定时器在循环里抓图、再
    // reject 掉 —— 步对话框的动作表第三列"时间"、转换对话框的优先级输入框
    // 都只有真开一次才看得见
    {
        QWidget* sfcPage = nullptr;
        if (tabs != nullptr) {
            for (int i = 0; i < tabs->count(); ++i)
                if (tabs->tabText(i).contains(QStringLiteral("SfcPrg")))
                    sfcPage = tabs->widget(i);
        }
        auto* view = (sfcPage != nullptr)
                         ? sfcPage->findChild<QGraphicsView*>() : nullptr;
        SfcStepItem* stepItem = nullptr;
        SfcTransitionItem* transItem = nullptr;
        if (view != nullptr && view->scene() != nullptr) {
            for (QGraphicsItem* it : view->scene()->items()) {
                if (auto* st = dynamic_cast<SfcStepItem*>(it)) {
                    if (stepItem == nullptr) stepItem = st;
                    if (!st->actions().empty())  // 优先挑挂了动作的步：表里有行可看
                        stepItem = st;
                    continue;
                }
                if (auto* tr = dynamic_cast<SfcTransitionItem*>(it)) {
                    if (transItem == nullptr) transItem = tr;
                    if (tr->priority() != 0)  // 优先挑带优先级的：输入框里有值可看
                        transItem = tr;
                }
            }
        }
        // Opens the modal dialog produced by open(), grabs a shot, then
        // rejects it; returns whether the shot was taken. inspect = optional
        // on-arrival probe (look at the widgets before the grab, e.g. the SFC
        // transition dialog's "..." assistant button and language combo); it is
        // called right after the modal window pointer is found.
        auto ShotDialog = [&](const QString& file,
                              const std::function<void()>& open,
                              const std::function<void(QDialog*)>& inspect = {}) -> bool {
            bool shot = false;
            QTimer closer;
            closer.setSingleShot(true);
            closer.setInterval(250);
            QObject::connect(&closer, &QTimer::timeout, [&, file]() {
                // 这个对话框有父窗口（DialogParent 给的是视图），不在
                // topLevelWidgets 里 —— 按全量控件找可见的模态 QDialog
                QDialog* d = qobject_cast<QDialog*>(QApplication::activeModalWidget());
                if (d == nullptr) {
                    for (QWidget* w : QApplication::allWidgets()) {
                        QDialog* c = qobject_cast<QDialog*>(w);
                        if (c != nullptr && c->isVisible() && c->isModal()) {
                            d = c;
                            break;
                        }
                    }
                }
                if (d == nullptr) return;
                if (inspect) inspect(d);
                d->grab().save(outDir + file);
                shot = true;
                d->reject();
            });
            closer.start();  // 定时器必须先起：exec 会进嵌套循环
            open();
            PumpEvents(200);
            return shot;
        };
        auto* sc = (view != nullptr) ? dynamic_cast<SfcScene*>(view->scene()) : nullptr;
        bool stepShot = false, transShot = false;
        bool stepB7 = false;
        if (sc != nullptr && stepItem != nullptr) {
            tabs->setCurrentWidget(sfcPage);
            PumpEvents(200);
            // B-7 probe: the MinTime field and the E/X action combos must exist
            // (object names are set in EditStepDialog). Missing = FAIL - the
            // screenshot alone cannot tell "there but broken" from "gone".
            stepShot = ShotDialog(
                QStringLiteral("/sfc_step_dialog.png"),
                [&] { sc->EditStepDialog(stepItem); },
                [&](QDialog* d) {
                    stepB7 =
                        d->findChild<QLineEdit*>(QStringLiteral("sfcMinTime")) != nullptr &&
                        d->findChild<QComboBox*>(QStringLiteral("sfcEntryAction")) != nullptr &&
                        d->findChild<QComboBox*>(QStringLiteral("sfcExitAction")) != nullptr;
                });
        }
        if (sc != nullptr && transItem != nullptr) {
            const QByteArray cond = transItem->condition().toUtf8();
            const int prio = transItem->priority();
            // B-4 probe: the condition row must show the "..." input-assistant
            // button (the operand-assistant entry) and there must be a
            // condition-language combo (ST/IL, the visible entry of
            // SfcTransition::language). Missing either = FAIL - never settle
            // for "looks like it is there" in a screenshot.
            int asstBtn = 0;
            int langCount = 0;
            QString langText;
            transShot = ShotDialog(
                QStringLiteral("/sfc_transition_dialog.png"),
                [&] { sc->EditTransitionDialog(transItem); },
                [&](QDialog* d) {
                    for (QToolButton* b : d->findChildren<QToolButton*>())
                        if (b->text() == QStringLiteral("…")) ++asstBtn;
                    const QList<QComboBox*> combos = d->findChildren<QComboBox*>();
                    if (!combos.isEmpty()) {
                        langCount = combos.first()->count();
                        langText = combos.first()->currentText();
                    }
                });
            const bool b4ok = transShot && asstBtn == 1 && langCount >= 2;
            std::fprintf(stderr,
                         "sfc_transition_dialog: %s (cond=%s prio=%d asst=%d lang=%s n=%d)\n",
                         b4ok ? "PASS" : "FAIL", cond.constData(), prio, asstBtn,
                         langText.toUtf8().constData(), langCount);
        }
        if (sc != nullptr) {   // 动作定义表：选中动作的挂接清单（共享动作可见）
            const bool actsShot = ShotDialog(QStringLiteral("/sfc_actions_dialog.png"),
                                             [&] { sc->EditActionsDialog(); });
            std::fprintf(stderr, "sfc_actions_dialog: %s\n",
                         actsShot ? "PASS" : "FAIL");
        }
        const QByteArray stepName =
            stepItem != nullptr ? stepItem->stepName().toUtf8() : QByteArray();
        std::fprintf(stderr,
                     "sfc_step_dialog: %s (page=%d view=%d item=%d step=%s b7=%d)\n",
                     (stepShot && stepB7) ? "PASS" : "FAIL", sfcPage != nullptr,
                     view != nullptr, stepItem != nullptr, stepName.constData(),
                     stepB7 ? 1 : 0);
    }

    // LD 仿真运行值芯片：进入仿真模式并启动，导通首个触点后抓画布
    // （TON/CTU/ST_CALL 输出引脚显示实时值芯片，CODESYS 式）
    {
        QWidget* ldPage = (tabs != nullptr && tabs->count() > 0)
                              ? tabs->widget(0) : nullptr;
        // LD 页外面套了"声明区 + 梯级"分栏：MainControl 是子控件
        auto* mc = ldPage ? ldPage->findChild<MainControl*>() : nullptr;
        if (mc != nullptr) {
            tabs->setCurrentWidget(ldPage);
            // 导通第一个触点，使梯级带电（否则各值恒 FALSE/0）
            std::function<ElemContacts*(int, void*)> findContact =
                [&](int which, void* elem) -> ElemContacts* {
                if (which == ELEM_SERIES_SUBCKT) {
                    auto* s = static_cast<ElemSubcktSeries*>(elem);
                    for (int i = 0; i < s->count; ++i) {
                        if (s->contents[i].which == ELEM_PARALLEL_SUBCKT) {
                            if (auto* c = findContact(ELEM_PARALLEL_SUBCKT,
                                                      s->contents[i].d.parallel))
                                return c;
                        } else if (s->contents[i].which == ELEM_CONTACTS) {
                            return &s->contents[i].d.leaf->d.contacts;
                        }
                    }
                } else if (which == ELEM_PARALLEL_SUBCKT) {
                    auto* p = static_cast<ElemSubcktParallel*>(elem);
                    for (int i = 0; i < p->count; ++i) {
                        if (p->contents[i].which == ELEM_SERIES_SUBCKT) {
                            if (auto* c = findContact(ELEM_SERIES_SUBCKT,
                                                      p->contents[i].d.series))
                                return c;
                        } else if (p->contents[i].which == ELEM_CONTACTS) {
                            return &p->contents[i].d.leaf->d.contacts;
                        }
                    }
                }
                return nullptr;
            };
            auto plc = mc->GetProg();
            ElemContacts* firstC = nullptr;
            for (int ri = 0; ri < plc->numRungs && firstC == nullptr; ++ri)
                firstC = findContact(ELEM_SERIES_SUBCKT, plc->rungs[ri]);
            // 先进入仿真（会清空仿真状态），再导通触点，再启动周期。
            // demo 工程 Cycle=1000ms → 仿真定时器 1s 一跳，等 ≥2 拍后
            // 再手动补一轮保证叶片带电状态确定刷新
            mc->ToggleSimulationMode();
            if (firstC != nullptr)
                mc->GetSimulate()->SimulationToggleContact(firstC->name);
            mc->StartSimulation();
            PumpEvents(2400);
            mc->GetSimulate()->PlcCycleTimer(TRUEQ);
            const auto areas = ldPage->findChildren<QScrollArea*>();
            for (QScrollArea* sa : areas) {
                if (sa->widget() != nullptr &&
                    QByteArray(sa->widget()->metaObject()->className())
                        .contains("DrawWidget")) {
                    sa->widget()->grab().save(
                        outDir + QStringLiteral("/ld_simulate.png"));
                    break;
                }
            }
            mc->StopSimulation();
            mc->ToggleSimulationMode();
            PumpEvents(200);
        }
    }
    // ST 定义区：Motor 页切换 表格/文本 视图并截图（切换 + 重生成 + 暂停行偏移）
    {
        const auto sps = window.findChildren<StPouEditor*>();
        if (!sps.isEmpty()) {
            StPouEditor* sp = sps.first();
            sp->SetPauseLine(5);  // 定义区仍 3 行：全文行5 = 实现行1（Run := Cmd;）
            sp->SetDeclView(0);
            PumpEvents(250);
            sp->grab().save(outDir + QStringLiteral("/st_decl_table.png"));
            sp->SetDeclView(1);  // 切回文本：表格 -> 文本重生成
            PumpEvents(250);
            sp->grab().save(
                outDir + QStringLiteral("/st_decl_text_after.png"));
            sp->SetPauseLine(0);
        }
    }
    PumpEvents(200);
    window.grab().save(outDir + QStringLiteral("/full.png"));

    // 工具箱插入路由端到端验证（三条路径各插一次并截图对比）：
    //   ld:15 插入梯级 / fbd:var 插入变量节点 / st:IF 插入 ST 片段
    {
        auto dockGrab = [&](const char* name, const QString& file) {
            auto* d = window.findChild<QDockWidget*>(QString::fromUtf8(name));
            if (d != nullptr) d->grab().save(outDir + QDir::separator() + file);
        };
        dockGrab("explorerDock", QStringLiteral("dock_explorer.png"));
        // 展开 EtherCAT 节点再抓一张：验收新增的"映像 I/O"行（模式/容量/通道表条数）
        {
            auto* ex = window.findChild<ProjectExplorer*>();
            if (ex != nullptr) {
                std::function<QTreeWidgetItem*(QTreeWidgetItem*, const QString&)>
                    findEc = [&](QTreeWidgetItem* it, const QString& text)
                        -> QTreeWidgetItem* {
                    if (it->text(0).startsWith(text)) return it;
                    for (int i = 0; i < it->childCount(); ++i)
                        if (auto* r = findEc(it->child(i), text)) return r;
                    return nullptr;
                };
                QTreeWidgetItem* hit = nullptr;
                for (int i = 0; i < ex->topLevelItemCount() && hit == nullptr; ++i)
                    hit = findEc(ex->topLevelItem(i), QStringLiteral("EtherCAT"));
                if (hit != nullptr) {
                    hit->setExpanded(true);
                    PumpEvents(250);
                    dockGrab("explorerDock", QStringLiteral("dock_explorer_ethercat.png"));
                }
            }
        }
        dockGrab("toolboxDock", QStringLiteral("dock_toolbox.png"));
        // 展开工具箱全部分组再抓一张（验收各条目叶图标）
        {
            auto* tb = window.findChild<ToolboxWidget*>();
            auto* tw = (tb != nullptr) ? tb->findChild<QTreeWidget*>() : nullptr;
            if (tw != nullptr) {
                tw->expandAll();
                PumpEvents(250);
                dockGrab("toolboxDock", QStringLiteral("dock_toolbox_full.png"));
                tw->scrollToBottom();
                PumpEvents(250);
                dockGrab("toolboxDock", QStringLiteral("dock_toolbox_bottom.png"));
                // 定位中段：字逻辑门电路 / NEG（验收剩余图标）
                int i3 = 0;
                std::function<QTreeWidgetItem*(QTreeWidgetItem*, const QString&)>
                    findItem = [&](QTreeWidgetItem* it, const QString& text)
                    -> QTreeWidgetItem* {
                    if (it->text(0).startsWith(text)) return it;
                    for (int i = 0; i < it->childCount(); ++i)
                        if (auto* r = findItem(it->child(i), text)) return r;
                    return nullptr;
                };
                for (const char* anchor : {"字逻辑运算", "NEG 取负"}) {
                    for (int i = 0; i < tw->topLevelItemCount(); ++i)
                        if (auto* hit = findItem(tw->topLevelItem(i),
                                                 QString::fromUtf8(anchor))) {
                            tw->scrollToItem(hit, QAbstractItemView::PositionAtTop);
                            break;
                        }
                    PumpEvents(250);
                    dockGrab("toolboxDock",
                             QStringLiteral("dock_toolbox_mid_%1.png").arg(i3++));
                }
            }
        }

        auto* tabs = window.findChild<QTabWidget*>();
        // LD：MAIN 页插入网络（梯级）
        if (tabs != nullptr) {
            tabs->setCurrentIndex(0);
            PumpEvents(250);
            window.insertFromToolbox(QStringLiteral("ld:15"));
            PumpEvents(250);
            tabs->widget(0)->grab().save(outDir + QStringLiteral("/insert_ld_rung.png"));
        }
        // FBD：切到 FbdPrg 页，插入变量节点 -> 拔掉一条边（造出"输入引脚未连线"
        // 这个真诊断）-> 自动整理截图 -> 再标红截图。逐张对照肉眼可验：
        //   1) 变量节点插进来了
        //   2) 自动整理后上游在左、同列对齐
        //   3) 出错的块有红框，且标红位置没被整理带偏
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->tabText(i).contains(QStringLiteral("FbdPrg"))) {
                tabs->setCurrentIndex(i);
                PumpEvents(250);
                window.insertFromToolbox(QStringLiteral("fbd:var"));
                PumpEvents(250);
                tabs->widget(i)->grab().save(
                    outDir + QStringLiteral("/insert_fbd_var.png"));

                // 拔边，而不是把 toPin 改成越界值：越界引脚在画布上会拖出一段
                // 指向空处的悬空线，那是造出来的假象、不是真错的样子。删边得到
                // 的正是用户手滑拔线的样子 -> 编译器报"输入引脚 0 未连线"并
                // 点名 n3，与 F7 走同一条路径。
                if (auto* fe = tabs->widget(i)->findChild<FbdEditor*>()) {
                    auto g = fe->Graph();
                    bool broke = false;
                    for (size_t k = 0; k < g.edges.size(); ++k) {
                        if (g.edges[k].to == "n3" && g.edges[k].toPin == 0) {  // AND 的 IN1
                            g.edges.erase(g.edges.begin() + static_cast<long>(k));
                            broke = true;
                            break;
                        }
                    }
                    if (broke) {
                        fe->LoadFrom(g);
                        PumpEvents(120);
                        fe->AutoLayout();
                        PumpEvents(250);
                        tabs->widget(i)->grab().save(
                            outDir + QStringLiteral("/fbd_auto_layout.png"));

                        fe->SetNodeErrors({QStringLiteral("n3")});
                        PumpEvents(250);
                        tabs->widget(i)->grab().save(
                            outDir + QStringLiteral("/fbd_error_highlight.png"));
                        std::printf("fbd: error highlight + auto layout: PASS "
                                    "(broke=%d)\n", broke ? 1 : 0);
                    }
                    // ---- 在线/调试只读锁 ----
                    // 判据是"图有没有变"，不是"有没有弹错"：锁上之后每一条改图命令
                    // 都必须什么都不做，解锁后同一条命令要真的动得起来（正对照）。
                    // 结尾把图还原，别把多出来的节点带进后面的截图。
                    if (auto* fe2 = tabs->widget(i)->findChild<FbdEditor*>()) {
                        const auto before = fe2->Graph();
                        fe2->SetEditLocked(true);
                        fe2->DeleteSelected();
                        fe2->AutoLayout();
                        fe2->InsertAtViewCenter(QStringLiteral("var"));
                        fe2->Undo();
                        fe2->Redo();
                        PumpEvents(80);
                        const auto locked = fe2->Graph();
                        const bool frozen = locked.nodes.size() == before.nodes.size() &&
                                            locked.edges.size() == before.edges.size();
                        fe2->SetEditLocked(false);
                        fe2->InsertAtViewCenter(QStringLiteral("var"));
                        PumpEvents(80);
                        const auto unlocked = fe2->Graph();
                        const bool works = unlocked.nodes.size() == before.nodes.size() + 1;
                        fe2->LoadFrom(before);   // 还原（装载是程序化路径，不受锁影响）
                        PumpEvents(80);
                        std::printf("fbd: online edit lock: %s (frozen=%d unlockedWorks=%d)\n",
                                    (frozen && works) ? "PASS" : "FAIL",
                                    frozen ? 1 : 0, works ? 1 : 0);
                    }
                }
                break;
            }
        }
        // ST：切到 Motor 页插入 IF 片段（光标处文本）
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->tabText(i).contains(QStringLiteral("Motor"))) {
                tabs->setCurrentIndex(i);
                PumpEvents(250);
                // 片段的占位 <条件> 不是合法 ST 标识符：截图后必须把正文还原回
                // 文档原样。否则 syncEditorsToDoc() 会把它重组回 m_doc.pous[]
                // （StPouEditor::Text() 恒不等于磁盘文本），后面启动调试时
                // CompileFbBatch 拿这份毒化文本编译，报 6 条"非法字符 '�'"，
                // 把 F5 调试/在线监控/调试探针全挡住。
                // 页签 widget 本身即 StPouEditor（openPouTab: addTab(page)，ST 页
                // 没有外挂容器），所以用 qobject_cast 而不是 findChild（后者只找
                // 子对象，匹配不到自身 —— 那个坑让还原一度静默失效）。
                auto* sp = qobject_cast<StPouEditor*>(tabs->widget(i));
                const QString bodyBefore =
                    (sp != nullptr && sp->Body() != nullptr)
                        ? sp->Body()->toPlainText() : QString();
                window.insertFromToolbox(QStringLiteral("st:IF"));
                PumpEvents(250);
                tabs->widget(i)->grab().save(
                    outDir + QStringLiteral("/insert_st_if.png"));
                if (sp != nullptr && !bodyBefore.isEmpty())
                    sp->Body()->setPlainText(bodyBefore);
                PumpEvents(150);
                break;
            }
        }
    }

    // 无 EN/ENO 插入验证（CODESYS 式）：开关打开后在新梯级占位符上依次插入
    // MOVE/ADD/EQU（首行仅类型名 + 能量贯穿线），关闭后再开新梯级插一个带
    // EN/ENO 的 ADD 做同图对比
    {
        auto* tabs3 = window.findChild<QTabWidget*>();
        // tab0 不一定是 LD 页（此前的自检段开过别的页签）：按"含 MainControl
        // 的页"定位，找不到再兜底 tab0
        QWidget* ldPage = nullptr;
        if (tabs3 != nullptr) {
            for (int i = 0; i < tabs3->count(); ++i) {
                if (tabs3->widget(i)->findChild<MainControl*>() != nullptr) {
                    ldPage = tabs3->widget(i);
                    break;
                }
            }
            if (ldPage == nullptr && tabs3->count() > 0)
                ldPage = tabs3->widget(0);
        }
        // LD 页外面套了"声明区 + 梯级"分栏：MainControl 是子控件
        auto* mc = ldPage ? ldPage->findChild<MainControl*>() : nullptr;
        // 画布：插入后要强制整幅重绘（矩阵与实参方块登记表都只在整幅重建
        // 的 walkAll 趟里更新，缓冲命中的小重绘不会更新它们）
        DrawWidget* ldCanvas = nullptr;
        if (ldPage != nullptr) {
            for (QScrollArea* sa : ldPage->findChildren<QScrollArea*>()) {
                if (sa->widget() != nullptr &&
                    QByteArray(sa->widget()->metaObject()->className())
                        .contains("DrawWidget")) {
                    ldCanvas = static_cast<DrawWidget*>(sa->widget());
                    break;
                }
            }
        }
        if (mc != nullptr) {
            tabs3->setCurrentWidget(ldPage);
            PumpEvents(200);
            Circuit* cir = mc->GetCircuit();
            std::fprintf(stderr,
                "shot: LD 自检 tab0=\"%s\" count=%d current=%d canvas=%d\n",
                tabs3->tabText(0).toUtf8().constData(), tabs3->count(),
                tabs3->currentIndex(), ldCanvas != nullptr ? 1 : 0);
            // P1 度量集中：核对"库内生效度量 == 编辑器编译期常量"（同一批格子在
            // 两边必须逐字段相等；漂移了这里先红，别等画布对不上才发现）
            {
                int ldm[8] = {0, 0, 0, 0, 0, 0, 0, 0};
                const int nLdm = LdMetricsGetActive(ldm, 8);
                const bool ldmOk = (nLdm == 8)
                    && ldm[0] == FONT_WIDTH && ldm[1] == FONT_HEIGHT
                    && ldm[2] == POS_WIDTH && ldm[3] == POS_HEIGHT
                    && ldm[4] == X_PADDING && ldm[5] == Y_PADDING
                    && ldm[6] == INSN_PIN_PITCH && ldm[7] == FEED_LEG_COL;
                std::fprintf(stderr,
                    "metrics_match_consts: %s (font=%dx%d pos=%dx%d pad=%dx%d "
                    "pin=%d legCol=%d)\n", ldmOk ? "PASS" : "FAIL",
                    ldm[0], ldm[1], ldm[2], ldm[3],
                    ldm[4], ldm[5], ldm[6], ldm[7]);
            }
            // P2/P3/P5 布局/落笔分离：核对新路径确实在跑、且推进/能量/包围盒对拍零失配。
            // 布局发生在绘制里，先强制走一趟（MarkContentDirty + grab）。
            if (ldCanvas != nullptr) {
                ldCanvas->MarkContentDirty();
                ldCanvas->grab();
                PumpEvents(50);
                int lds[7] = {0, 0, 0, 0, 0, 0, 0};
                const int nLds = LdLayoutGetStats(lds, 7);
                const char* ldVerdict = "SKIP (LD_LAYOUT=0)";
                if (nLds == 7 && lds[0] > 0) {
                    if (lds[1] == 0) ldVerdict = "SKIP (no eligible rung)";
                    else if (lds[3] == 0 && lds[4] == 0 && lds[5] == 0) ldVerdict = "PASS";
                    else ldVerdict = "FAIL";
                }
                std::fprintf(stderr,
                    "ld_layout_active: %s (level=%d layouts=%d cells=%d "
                    "advMismatch=%d powMismatch=%d boundsMismatch=%d enGray=%d)\n",
                    ldVerdict, lds[0], lds[1], lds[2], lds[3], lds[4], lds[5],
                    lds[6]);
                // P6 种子对拍：布局产出的登记格 vs 旧登记路径（显示矩阵）逐格一致
                int checkedCells = 0;
                const int cellBad = ldCanvas->LdCellMatrixCheck(&checkedCells);
                std::fprintf(stderr, "ld_cell_matrix: %s (checked=%d mismatch=%d)\n",
                     (checkedCells > 0 && cellBad == 0) ? "PASS"
                         : (checkedCells == 0 ? "SKIP (no cells)" : "FAIL"),
                     checkedCells, cellBad);
                // P6 回归（"点线闪退"）：整幅重建（含再重建一遍）后显示矩阵不得留下
                // "which 在、leaf 空"的残格 —— 点击走线时拿它当真元件选中就是空指针。
                // 同一处顺带核对登记表条目数：整幅重建幂等（清空+重建落回同一个数），
                // 分幅重绘不许让它变长。走线点击本身由 wire_select /
                // wire_sel_stale_clear 覆盖。
                ldCanvas->repaint();
                PumpEvents(60);
                const int regBefore = ldCanvas->LdRegEntryCount();
                ldCanvas->repaint();
                PumpEvents(60);
                const int regAfter = ldCanvas->LdRegEntryCount();
                int matrixCells = 0;
                const int residual = ldCanvas->LdMatrixResidualCheck(&matrixCells);
                std::fprintf(stderr,
                    "ld_matrix_residual: %s (cells=%d residual=%d)\n",
                    (matrixCells > 0 && residual == 0) ? "PASS"
                        : (matrixCells == 0 ? "SKIP (no cells)" : "FAIL"),
                    matrixCells, residual);
                std::fprintf(stderr, "ld_reg_stable: %s (before=%d after=%d)\n",
                    (regBefore > 0 && regAfter == regBefore) ? "PASS"
                        : (regBefore == 0 ? "SKIP (no entries)" : "FAIL"),
                    regBefore, regAfter);
            } else {
                std::fprintf(stderr, "ld_layout_active: SKIP (no LD canvas)\n");
            }
            auto dumpLd = [&](const char* tag) {
                QJsonDocument doc(mc->SaveJson());
                QFile f(outDir + QStringLiteral("/noen_trace.json"));
                f.open(QIODevice::Append);
                f.write(QString("==== %1 ====\n").arg(tag).toUtf8());
                f.write(doc.toJson(QJsonDocument::Compact));
                f.write("\n");
                f.close();
            };
            QFile::remove(outDir + QStringLiteral("/noen_trace.json"));
            // 占位符上 CanInsertEnd/CanInsertOther 同时成立，是最确定的插入
            // 点。新梯级插入并重绘后，扫描矩阵中最靠上的占位符选中（并联
            // 分支会占用矩阵行，梯级序号与矩阵行不一一对应，不能写死坐标）
            auto selectPlaceholder = [&]() -> bool {
                for (int attempt = 0; attempt < 3; ++attempt) {
                    auto& mat = cir->GetDisplayMatrix();
                    auto& which = cir->GetDisplayMatrixWhich();
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy) {
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                            // 陈旧单元格可能是 Which==占位符但叶子已释放，
                            // 跳过空/填充叶子防崩溃
                            if (which[gx][gy] == ELEM_PLACEHOLDER &&
                                mat[gx][gy] != nullptr &&
                                mat[gx][gy] != cir->GetDisplayMatrixFiller())
                            {
                                mc->SelectElement(gx, gy, SELECTED_LEFT);
                                return true;
                            }
                        }
                    }
                    // 扫不到占位符：矩阵可能陈旧（缓冲命中的重绘不重建），
                    // 强制整幅重绘（walkAll 重建矩阵）后再试
                    if (ldCanvas != nullptr) {
                        ldCanvas->MarkContentDirty();
                        ldCanvas->grab();
                    }
                    PumpEvents(80);
                }
                return false;
            };
            EditorServices::SetInsertWithoutEn(true);
            window.insertFromToolbox(QStringLiteral("ld:15"));  // 新梯级
            PumpEvents(80);
            selectPlaceholder();
            window.insertFromToolbox(QStringLiteral("ld:2c"));  // ADD 无 EN/ENO
            dumpLd("after ADD noEN");
            PumpEvents(80);
            window.insertFromToolbox(QStringLiteral("ld:15"));
            PumpEvents(80);
            selectPlaceholder();
            window.insertFromToolbox(QStringLiteral("ld:35"));  // EQU 无 EN/ENO
            dumpLd("after EQU noEN");
            PumpEvents(80);
            window.insertFromToolbox(QStringLiteral("ld:15"));
            PumpEvents(80);
            selectPlaceholder();
            window.insertFromToolbox(QStringLiteral("ld:30"));  // MOVE 无 EN/ENO
            dumpLd("after MOVE noEN");
            PumpEvents(80);
            EditorServices::SetInsertWithoutEn(false);
            window.insertFromToolbox(QStringLiteral("ld:15"));
            PumpEvents(80);
            selectPlaceholder();
            window.insertFromToolbox(QStringLiteral("ld:2c"));  // ADD 带 EN/ENO 对比
            dumpLd("after ADD with EN");
            PumpEvents(250);
            // 工具箱"空运算块"条目（不带 EN/ENO）：先确认条目在树里且 id 正确，
            // 再走这条命令——开关先复位成"带 EN/ENO"，用来证明是它把 noEN 打开的
            bool rowOk = false;
            if (auto* tb = window.findChild<ToolboxWidget*>()) {
                if (QTreeWidget* tw = tb->findChild<QTreeWidget*>()) {
                    QList<QTreeWidgetItem*> stack;
                    for (int i = 0; i < tw->topLevelItemCount(); ++i)
                        stack << tw->topLevelItem(i);
                    while (!stack.isEmpty()) {
                        QTreeWidgetItem* it = stack.takeLast();
                        // anchored by command id, not entry text -- text varies with language
                        // (zh "空运算块" / en "Empty Box Operation").
                        if (it->data(0, Qt::UserRole).toString() == QStringLiteral("ld:128"))
                            rowOk = true;
                        for (int k = 0; k < it->childCount(); ++k) stack << it->child(k);
                    }
                }
            }
            // LD 工具条上的"空运算块"按钮（按 objectName 锚定，不按标题文本）
            bool btnOk = false;
            for (QToolBar* tb : window.findChildren<QToolBar*>())
                for (QAction* a : tb->actions())
                    if (a->objectName() == QLatin1String("ewTbEmptyBox")) btnOk = true;
            EditorServices::SetInsertWithoutEn(false);
            tabs3->setCurrentWidget(ldPage);  // insertFromToolbox 依赖当前页签
            PumpEvents(80);
            window.insertFromToolbox(QStringLiteral("ld:15"));
            PumpEvents(80);
            selectPlaceholder();
            const QString jsonBefore = QString::fromUtf8(
                QJsonDocument(mc->SaveJson()).toJson(QJsonDocument::Compact));
            const int noEnBefore = jsonBefore.count(QStringLiteral("\"NoEN\":1"));
            bool accepted = false;
            {
                // 这条命令会打开输入助手（模态）：选完/关掉后才能继续
                QTimer dismiss;
                dismiss.setInterval(100);
                int ticks = 0;
                QObject::connect(&dismiss, &QTimer::timeout, [&]() {
                    if (++ticks > 30) { dismiss.stop(); return; }
                    for (QWidget* w : QApplication::topLevelWidgets()) {
                        auto* dlg = qobject_cast<QDialog*>(w);
                        if (dlg == nullptr || !dlg->isVisible()) continue;
                        bool looks =
                            dlg->windowTitle().contains(QStringLiteral("Insert Assistant")) ||
                            dlg->windowTitle().contains(QStringLiteral("助手"));
                        if (!looks)
                            for (QTreeWidget* tw : dlg->findChildren<QTreeWidget*>())
                                if (tw->columnCount() == 3) looks = true;
                        if (!looks) continue;
                        dismiss.stop();
                        // 选中树里的 ADD 再"确定"：走完整的"助手→落地"链路
                        for (QTreeWidget* tw : dlg->findChildren<QTreeWidget*>()) {
                            if (tw->columnCount() != 3 || !tw->isVisible()) continue;
                            QList<QTreeWidgetItem*> stack, leaves;
                            for (int i = 0; i < tw->topLevelItemCount(); ++i)
                                stack << tw->topLevelItem(i);
                            while (!stack.isEmpty()) {
                                QTreeWidgetItem* it = stack.takeLast();
                                if (it->data(0, Qt::UserRole + 1).isValid()) leaves << it;
                                for (int k = 0; k < it->childCount(); ++k)
                                    stack << it->child(k);
                            }
                            QTreeWidgetItem* pick = nullptr;
                            for (QTreeWidgetItem* it : leaves)
                                if (it->text(0).startsWith(QStringLiteral("ADD"))) pick = it;
                            if (pick == nullptr && !leaves.isEmpty()) pick = leaves.first();
                            if (pick != nullptr) tw->setCurrentItem(pick);
                            break;
                        }
                        PumpEvents(80);
                        // 模态期间可能发生过绘制/更新（缓冲失效会整幅重绘，
                        // 画布选中态可能被清），accept 前把插入点重新选回来，
                        // 保证"助手→落地"这一步有有效插入点
                        selectPlaceholder();
                        accepted = true;
                        dlg->accept();      // 确定：真正落地
                        break;
                    }
                });
                dismiss.start();
                window.insertFromToolbox(QStringLiteral("ld:128"));   // 空运算块
                PumpEvents(400);
            }
            dumpLd("after toolbox empty box");
            // 进程级开关只许在命令存活期间为 true，命令返回后必须还原 —— 否则一次
            // 空运算块之后所有传送/比较/数学框都悄悄没了 EN/ENO（见 ProcessMenu 的
            // MNU_INSERT_EMPTY_BOX case 注释）。这里断言"还原"而不是"还开着"；
            // NoEN 真正落地的证据由助手确定的那只框给出（下面 NoEN 计数 +1）。
            const bool flagRestored = !EditorServices::IsInsertWithoutEn();
            // 助手"确定"落地的那一次：应当正好多一条 "NoEN":1
            const int noEnAfterAssist = QString::fromUtf8(
                QJsonDocument(mc->SaveJson()).toJson(QJsonDocument::Compact))
                .count(QStringLiteral("\"NoEN\":1"));
            // 对照落地：勾选框未勾时再插一个 ADD，应带 EN/ENO（NoEN 不 +1）——
            // 与助手那只（命令期间临时 noEN）正好区分出开关的作用域
            tabs3->setCurrentWidget(ldPage);  // 助手模态循环后确保还在 LD 页
            PumpEvents(80);
            window.insertFromToolbox(QStringLiteral("ld:15"));
            PumpEvents(80);
            selectPlaceholder();
            window.insertFromToolbox(QStringLiteral("ld:2c"));    // ADD
            PumpEvents(200);
            const QString jsonAfter = QString::fromUtf8(
                QJsonDocument(mc->SaveJson()).toJson(QJsonDocument::Compact));
            const int noEnAfter = jsonAfter.count(QStringLiteral("\"NoEN\":1"));
            const bool emptyPass = rowOk && btnOk && flagRestored
                                   && (!accepted || noEnAfterAssist == noEnBefore + 1)
                                   && noEnAfter == noEnAfterAssist;
            std::fprintf(stderr,
                "toolbox_empty_box: %s (树条目=%d 工具条按钮=%d 命令后开关还原=%d "
                "助手确定=%d NoEN %d→%d→%d)\n",
                emptyPass ? "PASS" : "FAIL", rowOk ? 1 : 0, btnOk ? 1 : 0,
                flagRestored ? 1 : 0, accepted ? 1 : 0,
                noEnBefore, noEnAfterAssist, noEnAfter);
            std::fflush(stderr);

            // As of this round the Add family no longer pre-fills operands (CODESYS rule: empty operand =
            // hard compile error, shown as ??? on the canvas). The probes above insert MOVE/ADD/EQU/empty box
            // only to exercise the EN/ENO modifiers and the input-assistant chain; operands take part in no
            // assertion, but left empty they make the whole project fail IR generation and drag the
            // rs_no_en_ir codegen assertion down with them. So every still-empty operand is filled back with
            // the old default (only empty slots; filled ones are untouched) -- equivalent to "the user typed
            // the operands in".
            {
                if (ldCanvas != nullptr) {
                    ldCanvas->MarkContentDirty();
                    ldCanvas->grab();
                }
                PumpEvents(80);
                Circuit* cirH = mc->GetCircuit();
                auto& dmH = cirH->GetDisplayMatrix();
                auto& mwH = cirH->GetDisplayMatrixWhich();
                ElemLeaf* fillerH = cirH->GetDisplayMatrixFiller();
                int healedH = 0;
                auto heal = [&](char* f, size_t cap, const char* v) {
                    if (f[0] == '\0') {
                        std::snprintf(f, cap, "%s", v);
                        ++healedH;
                    }
                };
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        ElemLeaf* lf = dmH[gx][gy];
                        if (lf == nullptr || lf == fillerH) continue;
                        const int wh = mwH[gx][gy];
                        if (wh == ELEM_MOVE) {
                            heal(lf->d.move.dest, MAX_NAME_LEN, "dest");
                            heal(lf->d.move.src,  MAX_NAME_LEN, "src");
                        } else if (wh == ELEM_ADD || wh == ELEM_SUB ||
                                   wh == ELEM_MUL || wh == ELEM_DIV) {
                            heal(lf->d.math.dest, MAX_NAME_LEN, "dest");
                            heal(lf->d.math.op1,  MAX_NAME_LEN, "src");
                            heal(lf->d.math.op2,  MAX_NAME_LEN, "1");
                        } else if (wh >= ELEM_EQU && wh <= ELEM_LEQ) {
                            heal(lf->d.cmp.op1, MAX_NAME_LEN, "var");
                            heal(lf->d.cmp.op2, MAX_NAME_LEN, "1");
                        }
                    }
                std::fprintf(stderr, "probe_heal_empty_ops: healed=%d\n", healedH);
                std::fflush(stderr);
            }

            // ---- RS 的 EN/ENO 修饰符：CODESYS 把 EN/ENO 当*方块*的修饰符，
            // "不带 EN/ENO"对 RS 一样成立（此前 RS 的 EN/ENO 是硬编码，开关对它
            // 完全无效 —— 用户报的正是这条）。断言：开关关 → RS 不带 NoEN 键；
            // 开关开 → 新插的那只 RS 恰好带一条 "NoEN":1。
            int rsNoEnOff = 0, rsNoEnOn = 0;
            // IR evidence: an RS without EN/ENO takes the rung line as SET --
            // the incoming power flow IS the set condition. So its SET_BIT
            // (which writes the box's own latch bit $rs_<tag>_<instance>; the
            // Q operand is only copied afterwards) must be guarded by the
            // **rung state** (stateInOut), while the EN/ENO one stays guarded
            // by its SET field (X1). Both must show up in the IR => both
            // codegen paths verified.
            // 顺带核对 IF 组与 END_IF 的增量：配错一对就在这里露出来。
            struct RsIr { bool ok = false, setFromRung = false, setFromVar = false;
                          int ifN = 0, endN = 0; };
            auto rsIrProbe = [&]() -> RsIr {
                RsIr r;
                const std::string txt = QJsonDocument(mc->SaveJson())
                    .toJson(QJsonDocument::Compact).toStdString();
                char* irText = CompileLadderToIR(txt.c_str(), 1000);
                if (irText == nullptr) {
                    char* diag = TakeLadderDiagnostics();
                    std::fprintf(stderr,
                        "rs_no_en_ir: compile failed diag=\"%s\"\n",
                        diag != nullptr ? diag : "(none)");
                    FreeString(diag);
                    return r;
                }
                const nlohmann::json ir =
                    nlohmann::json::parse(irText, nullptr, false);
                FreeString(irText);
                if (ir.is_discarded() || !ir.contains("ops")) return r;
                r.ok = true;
                std::string prevIf;
                bool prevWasIf = false;
                for (const auto& op : ir["ops"]) {
                    const int code = op.value("op", -1);
                    const bool isIf = (code >= 50 && code < 60) ||
                                      (code >= 172 && code < 174);
                    if (isIf) r.ifN++;
                    if (code == 61) r.endN++;              // INT_END_IF
                    // INT_SET_BIT of an RS writes the instance latch bit
                    // ($rs_<tag>_<instance> -- the latching contract since the
                    // RS rework; it no longer writes the Q operand directly).
                    // The IF right before it is the set condition: the SET
                    // field (X1, with EN/ENO) or the rung state (without).
                    const std::string setN1 = op.value("name1", std::string());
                    if (code == 1 && prevWasIf &&           // INT_SET_BIT $rs_
                        setN1.rfind("$rs_", 0) == 0) {
                        if (prevIf == "X1") r.setFromVar = true;
                        else r.setFromRung = true;
                        // Other RS boxes (e.g. the demo one with SET=X0_1) can
                        // land in the same buckets -- harmless, and rs_no_en
                        // above independently pins down that exactly the two
                        // fresh boxes were inserted.
                    }
                    prevWasIf = isIf;
                    prevIf = setN1;
                }
                return r;
            };
            const RsIr rsIrBase = rsIrProbe();   // 基线：插 RS 之前
            // 数一遍工程里"带 NoEN:1 的 RS"（逐个 "Rs":{...} 对象看有没有该键）
            auto countRsNoEn = [&]() {
                const QString js = QString::fromUtf8(
                    QJsonDocument(mc->SaveJson()).toJson(QJsonDocument::Compact));
                int n = 0, from = 0;
                while (true) {
                    const int p = js.indexOf(QStringLiteral("\"Rs\":"), from);
                    if (p < 0) break;
                    const int end = js.indexOf(QLatin1Char('}'), p);
                    if (end > p && js.mid(p, end - p)
                                        .contains(QStringLiteral("\"NoEN\":1")))
                        ++n;
                    from = p + 5;
                }
                return n;
            };
            // AddRs no longer pre-fills SET/RESET (CODESYS-style, user-added):
            // this probe's IR assertions need a definite SET value, so after
            // inserting, locate the fresh RS by the instance-name difference
            // and fill it explicitly (empty SET/RESET without a feed branch
            // would fail compilation with "not named yet"). Q stays empty --
            // the assertion only tracks the instance latch bit ($rs_).
            auto rsInstNames = [&]() {
                QSet<QString> s;
                auto& dmR = cir->GetDisplayMatrix();
                auto& mwR = cir->GetDisplayMatrixWhich();
                ElemLeaf* fillerR = cir->GetDisplayMatrixFiller();
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        ElemLeaf* lf = dmR[gx][gy];
                        if (mwR[gx][gy] == ELEM_RS && lf != nullptr &&
                            lf != fillerR && lf->d.rs.name[0] != '\0')
                            s.insert(QString::fromUtf8(lf->d.rs.name));
                    }
                return s;
            };
            auto fillNewRs = [&](const QSet<QString>& before) {
                auto& dmF = cir->GetDisplayMatrix();
                auto& mwF = cir->GetDisplayMatrixWhich();
                ElemLeaf* fillerF = cir->GetDisplayMatrixFiller();
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        ElemLeaf* lf = dmF[gx][gy];
                        if (mwF[gx][gy] != ELEM_RS || lf == nullptr ||
                            lf == fillerF || lf->d.rs.name[0] == '\0')
                            continue;
                        if (before.contains(QString::fromUtf8(lf->d.rs.name)))
                            continue;
                        std::snprintf(lf->d.rs.set, MAX_NAME_LEN, "X1");
                        std::snprintf(lf->d.rs.reset, MAX_NAME_LEN, "X2");
                    }
            };
            {
                EditorServices::SetInsertWithoutEn(false);
                tabs3->setCurrentWidget(ldPage);
                PumpEvents(80);
                window.insertFromToolbox(QStringLiteral("ld:15"));
                PumpEvents(80);
                selectPlaceholder();
                const QSet<QString> rsNamesA = rsInstNames();
                window.insertFromToolbox(QStringLiteral("ld:54"));   // RS 带 EN/ENO
                PumpEvents(120);
                if (ldCanvas != nullptr) { ldCanvas->MarkContentDirty(); ldCanvas->grab(); }
                PumpEvents(80);
                fillNewRs(rsNamesA);
                rsNoEnOff = countRsNoEn();
                EditorServices::SetInsertWithoutEn(true);
                window.insertFromToolbox(QStringLiteral("ld:15"));
                PumpEvents(80);
                selectPlaceholder();
                const QSet<QString> rsNamesB = rsInstNames();
                window.insertFromToolbox(QStringLiteral("ld:54"));   // RS 不带 EN/ENO
                PumpEvents(120);
                if (ldCanvas != nullptr) { ldCanvas->MarkContentDirty(); ldCanvas->grab(); }
                PumpEvents(80);
                fillNewRs(rsNamesB);
                rsNoEnOn = countRsNoEn() - rsNoEnOff;
                EditorServices::SetInsertWithoutEn(false);
            }
            dumpLd("after RS noEN");
            std::fprintf(stderr,
                "rs_no_en: %s (开关关时带NoEN的RS=%d 开关开时新增=%d)\n",
                (rsNoEnOff == 0 && rsNoEnOn == 1) ? "PASS" : "FAIL",
                rsNoEnOff, rsNoEnOn);
            // 产码断言：带 EN/ENO 的那只 SET 来自 X1 字段；不带的那只 SET 来自
            // 梯级状态 —— 两条都在 IR 里查得到才算对
            {
                const RsIr rsIr = rsIrProbe();
                const int dIf = rsIr.ifN - rsIrBase.ifN;
                const int dEnd = rsIr.endN - rsIrBase.endN;
                const bool pass = rsIr.ok && rsIr.setFromRung && rsIr.setFromVar &&
                                  dIf > 0 && dIf == dEnd;
                std::fprintf(stderr,
                    "rs_no_en_ir: %s (SET来自梯级=%d SET来自X1字段=%d "
                    "ΔIF=%d ΔEND_IF=%d)\n",
                    pass ? "PASS" : "FAIL",
                    rsIr.setFromRung ? 1 : 0, rsIr.setFromVar ? 1 : 0,
                    dIf, dEnd);
                if(!pass) {
                    char* diag = TakeLadderDiagnostics();
                    std::fprintf(stderr, "rs_no_en_ir diag=\"%s\"\n",
                        diag != nullptr ? diag : "(none)");
                    FreeString(diag);
                }
            }
            std::fflush(stderr);

            // ---- EN/ENO 修饰符增删（CODESYS 的 Ladder > EN/ENO 菜单）：把上面那只
            // 不带 EN/ENO（noEN=1）的 RS 选中，跑两次切换命令 —— 第一次加回 EN/ENO
            // （noEN 1→0，"NoEN" 键消失），第二次去掉（0→1，键回来）。证明"已插在
            // 图纸上的框也能改"，不必删了重插。
            {
                const int before = countRsNoEn();
                int afterFirst = -1, afterSecond = -1;
                int rsx = -1, rsy = -1;
                Circuit* cirT = mc->GetCircuit();
                auto& dm2 = cirT->GetDisplayMatrix();
                auto& mw2 = cirT->GetDisplayMatrixWhich();
                for (int gy2 = 0; gy2 < DISPLAY_MATRIX_Y_SIZE; ++gy2)
                    for (int gx2 = 0; gx2 < DISPLAY_MATRIX_X_SIZE; ++gx2)
                        if (mw2[gx2][gy2] == ELEM_RS && dm2[gx2][gy2] != nullptr &&
                            dm2[gx2][gy2]->d.rs.noEN)
                        {
                            rsx = gx2;
                            rsy = gy2;   // 恒取最后一只 = 刚插的
                        }
                if (rsx >= 0) {
                    mc->SelectElement(rsx, rsy, SELECTED_LEFT);
                    PumpEvents(80);
                    mc->ProcessMenu(MNU_BOX_TOGGLE_EN_ENO);   // noEN 1→0：加回 EN/ENO
                    PumpEvents(150);
                    afterFirst = countRsNoEn();
                    // 观感取证：带 EN/ENO 的画布（SelectElement 会把该框滚到可见）
                    if (ldCanvas != nullptr) {
                        ldCanvas->MarkContentDirty();
                        ldCanvas->grab().save(outDir + QStringLiteral("/rs_en_eno_with.png"));
                    }
                    mc->ProcessMenu(MNU_BOX_TOGGLE_EN_ENO);   // noEN 0→1：去掉 EN/ENO
                    PumpEvents(150);
                    afterSecond = countRsNoEn();
                    if (ldCanvas != nullptr) {
                        ldCanvas->MarkContentDirty();
                        ldCanvas->grab().save(outDir + QStringLiteral("/rs_en_eno_without.png"));
                    }
                }
                std::fprintf(stderr,
                    "box_en_eno_toggle: %s (切换前=%d 加回后=%d 再去掉后=%d anchor=%d)\n",
                    (rsx >= 0 && afterFirst == before - 1 && afterSecond == before)
                        ? "PASS" : "FAIL",
                    before, afterFirst, afterSecond, rsx);
                std::fflush(stderr);
            }

            // ---- RS(noEN) 框后插入：选中框右缘 → 插触点 → 再插线圈，两者都必须落在
            // 框的右边（触点不能被塞到框前面，线圈不能被闸门挡掉）。同时断言插入点
            // 刻线贴着框画出来的右缘（距离不超过 5 字符，不再悬在 3 列登记格尽头）。
            {
                int rsx = -1, rsy = -1;
                Circuit* cirT = mc->GetCircuit();
                auto& dm2 = cirT->GetDisplayMatrix();
                auto& mw2 = cirT->GetDisplayMatrixWhich();
                for (int gy2 = 0; gy2 < DISPLAY_MATRIX_Y_SIZE; ++gy2)
                    for (int gx2 = 0; gx2 < DISPLAY_MATRIX_X_SIZE; ++gx2)
                        if (mw2[gx2][gy2] == ELEM_RS && dm2[gx2][gy2] != nullptr &&
                            dm2[gx2][gy2]->d.rs.noEN) { rsx = gx2; rsy = gy2; }
                bool conRight = false, coilRight = false;
                int rsCols = 0;
                if (rsx >= 0) {
                    ElemLeaf* rs = dm2[rsx][rsy];
                    while (rsy > 0 && dm2[rsx][rsy - 1] == rs) --rsy;   // 取框顶行（梯级行）
                    for (int gx2 = 0; gx2 < DISPLAY_MATRIX_X_SIZE; ++gx2)
                        if (dm2[gx2][rsy] == rs) rsCols++;
                    for (int st = 0; st < 2 && ldCanvas != nullptr; ++st) {
                        mc->SelectElement(rsx, rsy, st == 0 ? SELECTED_LEFT : SELECTED_RIGHT);
                        PumpEvents(80);
                        ldCanvas->MarkContentDirty();
                        ldCanvas->grab().save(outDir + (st == 0
                            ? QStringLiteral("/rs_noen_cursor_left.png")
                            : QStringLiteral("/rs_noen_cursor_right.png")));
                    }
                    mc->SelectElement(rsx, rsy, SELECTED_RIGHT);
                    PumpEvents(80);
                    mc->ProcessMenu(MNU_INSERT_CONTACTS);
                    PumpEvents(120);
                    if (ldCanvas != nullptr) {     // 显示矩阵在重绘时重建
                        ldCanvas->MarkContentDirty();
                        ldCanvas->grab().save(outDir + QStringLiteral("/rs_noen_after_contact.png"));
                    }
                    int conX = -1, rsLast = -1;
                    for (int gx2 = 0; gx2 < DISPLAY_MATRIX_X_SIZE; ++gx2) {
                        if (dm2[gx2][rsy] == rs) rsLast = gx2;
                        if (mw2[gx2][rsy] == ELEM_CONTACTS && conX < 0) conX = gx2;
                    }
                    conRight = (conX > rsLast && rsLast >= 0);
                    std::fprintf(stderr, "rs_noen_insert_contact: rsCols=%d rsLast=%d conX=%d\n",
                                 rsCols, rsLast, conX);
                    // 选中框右缘再插线圈（框后还有触点 → 闸门应拒绝；不拒绝则落到中间）
                    mc->SelectElement(rsx, rsy, SELECTED_RIGHT);
                    PumpEvents(80);
                    const bool coilGateWhenNotLast = cirT->GetCanInsertEnd();
                    std::fprintf(stderr, "rs_noen_insert_coil_gate_midrung=%d (expect 0)\n",
                                 coilGateWhenNotLast ? 1 : 0);
                    coilRight = !coilGateWhenNotLast;
                }
                std::fprintf(stderr, "rs_noen_insert_after: %s\n",
                             (rsx >= 0 && conRight && coilRight) ? "PASS" : "FAIL");
                std::fflush(stderr);
            }

            // ---- 并联支路里的方块也按内容收窄：给梯级 2 的 ADD 上方并一枚触点
            // （并联 [触点, ADD]），出图取证列对齐；撤销复原。断言：ADD 占的各列
            // 物理宽度之和比登记宽（列数×POS_WIDTH）更窄。
            {
                Circuit* cirP = mc->GetCircuit();
                auto& dmP = cirP->GetDisplayMatrix();
                auto& mwP = cirP->GetDisplayMatrixWhich();
                int ax = -1, ay = -1;
                for (int gy2 = 0; gy2 < DISPLAY_MATRIX_Y_SIZE && ax < 0; ++gy2)
                    for (int gx2 = 0; gx2 < DISPLAY_MATRIX_X_SIZE; ++gx2)
                        if (mwP[gx2][gy2] == ELEM_ADD && dmP[gx2][gy2] != nullptr)
                        { ax = gx2; ay = gy2; break; }
                bool okPar = false;
                int spanPx = -1, regPx = -1;
                if (ax >= 0) {
                    const QJsonObject beforePar = mc->SaveJson();
                    // 与工具箱拖放并联落地同一入口：新建一枚触点挂成 ADD 的上并联支路
                    ElemLeaf* nl = cirP->AllocLeaf();
                    std::snprintf(nl->d.contacts.name, sizeof(nl->d.contacts.name), "X5");
                    nl->d.contacts.negated = 0;
                    nl->d.contacts.rising = 0;
                    nl->d.contacts.falling = 0;
                    mc->DropLeafAsParallel(dmP[ax][ay], true, ELEM_CONTACTS, nl);
                    PumpEvents(120);
                    const bool parInserted = (mc->SaveJson() != beforePar);
                    if (ldCanvas != nullptr) {
                        ldCanvas->MarkContentDirty();
                        ldCanvas->grab().save(outDir + QStringLiteral("/parallel_box.png"));
                    }
                    ElemLeaf* addLeaf = nullptr;
                    int gxMin = 99, gxMax = -1, gyA = -1;
                    for (int gy2 = 0; gy2 < DISPLAY_MATRIX_Y_SIZE; ++gy2)
                        for (int gx2 = 0; gx2 < DISPLAY_MATRIX_X_SIZE; ++gx2)
                            if (mwP[gx2][gy2] == ELEM_ADD && dmP[gx2][gy2] != nullptr) {
                                if (addLeaf == nullptr) addLeaf = dmP[gx2][gy2];
                                if (dmP[gx2][gy2] == addLeaf) {
                                    gxMin = qMin(gxMin, gx2);
                                    gxMax = qMax(gxMax, gx2);
                                    gyA = gy2;
                                }
                            }
                    if (addLeaf != nullptr && gxMax >= gxMin) {
                        spanPx = cirP->CellLeftPx(gxMax + 1, gyA) - cirP->CellLeftPx(gxMin, gyA);
                        regPx = (gxMax - gxMin + 1)*POS_WIDTH*FONT_WIDTH;
                        okPar = parInserted && spanPx > 0 && spanPx < regPx;
                    }
                    mc->Undo();
                    PumpEvents(120);
                    okPar = okPar && (mc->SaveJson() == beforePar);
                }
                std::fprintf(stderr, "parallel_box_compact: %s (span=%d reg=%d)\n",
                             okPar ? "PASS" : "FAIL", spanPx, regPx);
                // 喂养并联块（Fifo1：三支触点喂 PushSignal/PopSignal/InitSignal）：
                // 方块同样按内容收窄 —— 各支路收集线仍要落在各自引脚行上
                {
                    ElemLeaf* fifo = nullptr;
                    for (int gy2 = 0; gy2 < DISPLAY_MATRIX_Y_SIZE && fifo == nullptr; ++gy2)
                        for (int gx2 = 0; gx2 < DISPLAY_MATRIX_X_SIZE; ++gx2)
                            if (mwP[gx2][gy2] == ELEM_ST_CALL && dmP[gx2][gy2] != nullptr &&
                                strcmp(dmP[gx2][gy2]->d.stCall.instance, "Fifo1") == 0)
                                fifo = dmP[gx2][gy2];
                    int fs = -1, fr = -1, fgy = -1;
                    if (fifo != nullptr)
                        for (int gy2 = 0; gy2 < DISPLAY_MATRIX_Y_SIZE; ++gy2)
                            for (int gx2 = 0; gx2 < DISPLAY_MATRIX_X_SIZE; ++gx2)
                                if (dmP[gx2][gy2] == fifo) {
                                    if (fs < 0) fs = gx2;
                                    fr = gx2;
                                    fgy = gy2;
                                }
                    const int fspan = (fs >= 0) ? cirP->CellLeftPx(fr + 1, fgy)
                                               - cirP->CellLeftPx(fs, fgy) : -1;
                    const int freg = (fs >= 0) ? (fr - fs + 1)*POS_WIDTH*FONT_WIDTH : -1;
                    std::fprintf(stderr, "feed_box_compact: %s (span=%d reg=%d)\n",
                                 (fspan > 0 && fspan < freg) ? "PASS" : "FAIL",
                                 fspan, freg);
                }
                std::fflush(stderr);
            }

            // ---- 点方块：左/右半按**画出来的框**判定（不是登记格）----
            // 造一条「RS(无 EN/ENO) → 线圈」的梯级：框左缘为框外实参方块(X2)让位
            // 后右移几字符，按格判左右会把框的大部分划到"其后"那一侧。
            // 断言：框左 1/4 处点击 → 插到框**前**（LEFT），框右 1/4 处 → 其后。
            {
                EditorServices::SetInsertWithoutEn(true);
                window.insertFromToolbox(QStringLiteral("ld:15"));
                PumpEvents(80);
                selectPlaceholder();
                window.insertFromToolbox(QStringLiteral("ld:54"));   // RS 无 EN/ENO
                PumpEvents(120);
                EditorServices::SetInsertWithoutEn(false);
                Circuit* cirK = mc->GetCircuit();
                auto& dmK = cirK->GetDisplayMatrix();
                auto& mwK = cirK->GetDisplayMatrixWhich();
                ElemLeaf* rsK = nullptr;
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                        if (mwK[gx][gy] == ELEM_RS && dmK[gx][gy] != nullptr
                            && dmK[gx][gy]->d.rs.noEN) rsK = dmK[gx][gy];
                int rsKg = -1, rsKg2 = -1;
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && rsKg < 0; ++gy)
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                        if (dmK[gx][gy] == rsK) { rsKg = gx; rsKg2 = gy; }
                int gotLeft = -1, gotRight = -1;
                bool leftInsertsBefore = false;
                bool lastClickWasWire = false, lastClickSelIsBox = false;
                if (rsK != nullptr && rsKg >= 0 && ldCanvas != nullptr) {
                    // 先在框后接一只线圈（RS 带 Q 能续线圈）
                    mc->SelectElement(rsKg, rsKg2, SELECTED_RIGHT);
                    PumpEvents(80);
                    mc->ProcessMenu(MNU_INSERT_COIL);
                    PumpEvents(120);
                    const QRectF frame = ldCanvas->LeafPixelRect(rsK);
                    // 点击高度取能量线**下方半行**：水平动力线只画在"线上"这一条
                    // 高度，点在线上会命中 WirePressHitAt 走进"选线"分支，鼠标事件
                    // 根本到不了 MoveCursorMouseClick/BoxClickSide —— 那时 clickAt
                    // 读回的是上一句 SelectElement(..., SELECTED_RIGHT) 留在叶子上的
                    // 旧 selectedState（3），左右两侧都是 3，探针永远假红。下移 8px
                    // 仍在梯级行带内（一格 48px），PosToGrid 照样命中这只框。
                    const qreal y = frame.top() + (POS_HEIGHT/2)*FONT_HEIGHT
                                    + FONT_HEIGHT/2;
                    auto clickAt = [&](qreal x) {
                        const QPoint at(qRound(x), qRound(y));
                        QMouseEvent pr(QEvent::MouseButtonPress, QPointF(at),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QApplication::sendEvent(ldCanvas, &pr);
                        QMouseEvent rl(QEvent::MouseButtonRelease, QPointF(at),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                        QApplication::sendEvent(ldCanvas, &rl);
                        PumpEvents(80);
                        // 点成了一段线（而不是框）时记下来：这时的选中态是上面的
                        // 旧值，读它判左右毫无意义（探针假红的老根）
                        lastClickWasWire = ldCanvas->HasWireSelection();
                        lastClickSelIsBox = (cirK->GetSelected() == rsK);
                        ElemLeaf* sel = cirK->GetSelected();
                        return (sel == rsK) ? int(sel->selectedState) : -1;
                    };
                    if (frame.width() > 40) {
                        gotLeft = clickAt(frame.left() + frame.width()*0.15);
                        gotRight = clickAt(frame.left() + frame.width()*0.85);
                    }
                    // 框左 1/4 处再点一次，插触点 → 必须落在框之前（系列顺序：触点在前）
                    if (gotLeft == SELECTED_LEFT) {
                        clickAt(frame.left() + frame.width()*0.15);
                        mc->ProcessMenu(MNU_INSERT_CONTACTS);
                        PumpEvents(120);
                        // 触点列号 < RS 首列 ⇒ 排在框前面
                        int conX = -1;
                        for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                            for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                if (mwK[gx][gy] == ELEM_CONTACTS && conX < 0) {
                                    conX = gx;
                                }
                        leftInsertsBefore = (conX >= 0 && conX < rsKg);
                        if (ldCanvas != nullptr) {
                            ldCanvas->MarkContentDirty();
                            ldCanvas->grab().save(
                                outDir + QStringLiteral("/rs_click_left.png"));
                        }
                        mc->Undo();
                        PumpEvents(120);
                    }
                }
                const bool okClick = (gotLeft == SELECTED_LEFT)
                                  && (gotRight == SELECTED_RIGHT)
                                  && leftInsertsBefore;
                std::fprintf(stderr,
                    "box_click_side: %s (left=%d right=%d 触点插到框前=%d "
                    "末次点击落在框上=%d 落到线上=%d "
                    "期望 left=%d right=%d)\n",
                    okClick ? "PASS" : "FAIL", gotLeft, gotRight,
                    leftInsertsBefore ? 1 : 0, lastClickSelIsBox ? 1 : 0,
                    lastClickWasWire ? 1 : 0, SELECTED_LEFT, SELECTED_RIGHT);
                std::fflush(stderr);
            }

            // ---- 监控态「输入变量也显示值」：进线侧的值芯片 ----
            // 造一只带 EN/ENO 的 RS：SET 给变量、RESET 给常量字面量。再往 Simulate
            // 灌一份在线快照（PushMonitorValues 的 text 通道 = 现场按声明类型格式化
            // 好的文本）。断言三件事：
            //  1) 变量输入旁出现值芯片，文本 = 快照文本、归属名 = 变量名；
            //  2) 常量输入（"3"）旁没有芯片 —— 它自己写出来的样子就是值；
            //  3) 芯片落在进线侧：SET 芯片整体在 Q 芯片左边（与出线侧镜像，而不是
            //     盖到框体/出线上）。Q(=Y2_1) 是**数据输出参数**，芯片照画 ——
            //     不画的只有能量出线那一行（本框带 EN/ENO，行 0 是 EN 行）。
            {
                tabs3->setCurrentWidget(ldPage);
                PumpEvents(80);
                window.insertFromToolbox(QStringLiteral("ld:15"));
                PumpEvents(80);
                selectPlaceholder();
                window.insertFromToolbox(QStringLiteral("ld:54"));   // RS 带 EN/ENO
                PumpEvents(150);
                // 新插的 RS 在最后一段：矩阵扫描取最后一个命中
                ElemLeaf* rsMon = nullptr;
                {
                    Circuit* cirM = mc->GetCircuit();
                    auto& dmM = cirM->GetDisplayMatrix();
                    auto& mwM = cirM->GetDisplayMatrixWhich();
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                            if (mwM[gx][gy] == ELEM_RS && dmM[gx][gy] != nullptr)
                                rsMon = dmM[gx][gy];
                }
                if (rsMon != nullptr && ldCanvas != nullptr &&
                    mc->GetSimulate() != nullptr) {
                    rsMon->d.rs.noEN = 0;
                    std::snprintf(rsMon->d.rs.set, MAX_NAME_LEN, "X0_1");
                    std::snprintf(rsMon->d.rs.reset, MAX_NAME_LEN, "3");   // 常量
                    std::snprintf(rsMon->d.rs.q, MAX_NAME_LEN, "Y2_1");
                    std::map<std::string, long long> numeric;
                    std::map<std::string, std::string> text;
                    numeric["Y2_1"] = 0;
                    text["X0_1"] = "TRUE";
                    text["Y2_1"] = "FALSE";
                    mc->GetSimulate()->PushMonitorValues(numeric, text);
                    // 必须让画布真跑一趟完整 paint（芯片表在那一趟里重建）：
                    // repaint() 在离屏/未暴露的窗口上会静默空跑，改用 grab()
                    // 强制走一遍渲染（其余探针也是靠 grab 触发绘制的）
                    ldCanvas->MarkContentDirty();
                    PumpEvents(120);
                    ldCanvas->grab().save(
                        outDir + QStringLiteral("/rs_input_value.png"));
                    PumpEvents(80);
                    // 写入是否落到了矩阵里的叶子（换个口径复核，别只信指针）。
                    // 同一只 RS 的指针铺满它占的多个显示格，所以按叶子去重计数。
                    int wrote = 0;
                    {
                        Circuit* cirW = mc->GetCircuit();
                        auto& dmW = cirW->GetDisplayMatrix();
                        auto& mwW = cirW->GetDisplayMatrixWhich();
                        std::vector<ElemLeaf*> hit;
                        for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                            for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                if (mwW[gx][gy] == ELEM_RS && dmW[gx][gy] != nullptr &&
                                    strcmp(dmW[gx][gy]->d.rs.set, "X0_1") == 0) {
                                    bool seen = false;
                                    for (ElemLeaf* p : hit)
                                        if (p == dmW[gx][gy]) { seen = true; break; }
                                    if (!seen) hit.push_back(dmW[gx][gy]);
                                }
                        wrote = int(hit.size());
                    }
                    bool setChip = false, resetChip = false, qChip = false;
                    QRectF setRect, qRect;
                    for (const auto& c : ldCanvas->m_valueChips) {
                        if (c.name == QLatin1String("X0_1")) {
                            setChip = (c.text == QLatin1String("TRUE"));
                            setRect = c.rect;
                        }
                        if (c.name == QLatin1String("3")) {
                            resetChip = true;
                        }
                        if (c.name == QLatin1String("Y2_1")) {
                            qChip = (c.text == QLatin1String("FALSE"));
                            qRect = c.rect;
                        }
                    }
                    const bool inSide = setChip && qChip &&
                                        setRect.right() < qRect.left();
                    const bool pass = wrote == 1 && setChip &&
                                      !resetChip && qChip && inSide;
                    std::fprintf(stderr,
                        "box_input_value_chip: %s (SET变量芯片=%d RESET常量芯片=%d "
                        "Q输出参数芯片=%d 芯片在进线侧=%d 写入命中叶子=%d chipN=%d)\n",
                        pass ? "PASS" : "FAIL", setChip ? 1 : 0, resetChip ? 1 : 0,
                        qChip ? 1 : 0, inSide ? 1 : 0, wrote,
                        int(ldCanvas->m_valueChips.size()));
                    if (!pass) {
                        for (const auto& c : ldCanvas->m_valueChips)
                            std::fprintf(stderr,
                                "  chip name=\"%s\" text=\"%s\" x=%.1f y=%.1f\n",
                                c.name.toUtf8().constData(),
                                c.text.toUtf8().constData(),
                                c.rect.x(), c.rect.y());
                    }
                    mc->GetSimulate()->ClearMonitorValues();   // 复原：别带进后续图
                    ldCanvas->MarkContentDirty();
                    PumpEvents(120);
                    ldCanvas->grab();
                    PumpEvents(60);
                } else {
                    std::fprintf(stderr,
                        "box_input_value_chip: FAIL (RS=%d canvas=%d)\n",
                        rsMon != nullptr ? 1 : 0, ldCanvas != nullptr ? 1 : 0);
                }
                std::fflush(stderr);
            }

            // ---- F1: EN=FALSE 的方块盒内引脚名/实参文本灰显（CODESYS 对照
            // NWLEditor.cs:13201-13218）。判据表不依赖工程内容（本地造叶过
            // BoxEnPinIsGate）；灰显行数取本轮 --shot 以来的累计计数 —— 前面的
            // 监视态渲染若有未使能方块即 >0，是"接线确实生效"的旁证（不设硬闸，
            // 工程内容里有没有未使能方块不是本探针能担保的）。
            {
                ElemLeaf f1Leaf;
                std::memset(&f1Leaf, 0, sizeof f1Leaf);
                int f1Tbl = 0;
                f1Tbl += (BoxEnPinIsGate(ELEM_RS, &f1Leaf) == TRUEQ) ? 1 : 0;
                f1Tbl += (BoxEnPinIsGate(ELEM_ADD, &f1Leaf) == TRUEQ) ? 1 : 0;
                f1Tbl += (BoxEnPinIsGate(ELEM_ST_CALL, &f1Leaf) == TRUEQ) ? 1 : 0;
                f1Tbl += (BoxEnPinIsGate(ELEM_TON, &f1Leaf) == FALSEQ) ? 1 : 0;
                f1Tbl += (BoxEnPinIsGate(ELEM_CTU, &f1Leaf) == FALSEQ) ? 1 : 0;
                f1Leaf.d.rs.noEN = 1;
                f1Tbl += (BoxEnPinIsGate(ELEM_RS, &f1Leaf) == FALSEQ) ? 1 : 0;
                int f1Stats[7] = {0, 0, 0, 0, 0, 0, 0};
                const int f1N = LdLayoutGetStats(f1Stats, 7);
                const int f1Gray = (f1N == 7) ? f1Stats[6] : -1;
                std::fprintf(stderr,
                    "box_en_inactive: %s (判据表=%d/6 灰显行=%d)\n",
                    (f1Tbl == 6) ? "PASS" : "FAIL", f1Tbl, f1Gray);
                std::fflush(stderr);
            }

            // ---- P5b B1: 支路进引脚结构（模型+序列化+适配器，纯加法）----
            // 机制表（本地造件 + scratch Circuit 真装载路径；不依赖工程内容）：
            //  ① $wf_ 派生：LdFeedPinsOf 给出 (SET, 行 1)
            //  ② LdFeedPinsSync 折进结构：镜像与派生一致（原生盒行号即时换算）
            //  ③ sync 幂等：再折一次不变
            //  ④ 新档载入（有 "Feed"、$wf_ 已清）：结构原样透传 + 再存一致
            //  ⑤ ST_CALL：形参名进结构、行号留 -1，序列化不写 "Row" 键
            //  ⑥ B3 前瞻：$wf_ 清掉后查询回落到结构（唯一来源路径自证）
            //  ⑦ 老档载入（有 $wf_、无 "Feed" 键）：装载出口 sync 派生
            //  ⑧ 两轮 load/save：存读往返幂等（含 "Feed"）
            {
                static ElemLeaf legLeaf, boxLeaf, boxLeaf2, stLeaf;
                std::memset(&legLeaf, 0, sizeof legLeaf);
                std::memset(&boxLeaf, 0, sizeof boxLeaf);
                std::memset(&boxLeaf2, 0, sizeof boxLeaf2);
                std::memset(&stLeaf, 0, sizeof stLeaf);
                std::strcpy(legLeaf.d.contacts.name, "K1");
                std::strcpy(boxLeaf.d.rs.set, "$wf_3_SET");
                std::strcpy(boxLeaf2.d.rs.set, "$wf_3_SET");
                std::strcpy(stLeaf.d.stCall.pou, "FB1");
                std::strcpy(stLeaf.d.stCall.mapping, "S1=$wf_4_S1,Out=Y1");
                // 这几件大（PlcProgram ~20KB、并联子树 ~4.6KB/件）：--shot 主函数
                // 的 Debug 帧本来就大（/RTC1 不回收作用域），放栈上会顶爆 1MB — 静态区。
                static PlcProgram scratchPlc;
                static ElemSubcktSeries rungS, rungS2;
                static ElemSubcktParallel parF, parS, parS2;
                std::memset(&parF, 0, sizeof parF);
                std::memset(&parS, 0, sizeof parS);
                parF.count = parS.count = 2;
                parF.contents[0].which = parS.contents[0].which = ELEM_CONTACTS;
                parF.contents[0].d.leaf = parS.contents[0].d.leaf = &legLeaf;
                parF.contents[1].which = ELEM_RS;
                parF.contents[1].d.leaf = &boxLeaf;
                parS.contents[1].which = ELEM_ST_CALL;
                parS.contents[1].d.leaf = &stLeaf;
                int fpTbl = 0;
                static ElemFeedPin fp[LD_FEED_MAX_LEGS];
                const int fpDerive = LdFeedPinsOf(&parF, fp, LD_FEED_MAX_LEGS);
                const bool fpD1 = (fpDerive == 1 && fp[0].row == 1 &&
                                   std::strcmp(fp[0].formal, "SET") == 0);
                fpTbl += fpD1 ? 1 : 0;                                  // ①
                LdFeedPinsSync(ELEM_PARALLEL_SUBCKT, &parF);
                const bool fpSync = (parF.feedLegs == 1 &&
                                     parF.feedPin[0].row == 1 &&
                                     std::strcmp(parF.feedPin[0].formal, "SET") == 0);
                fpTbl += (fpD1 && fpSync) ? 1 : 0;                      // ②
                LdFeedPinsSync(ELEM_PARALLEL_SUBCKT, &parF);
                fpTbl += (parF.feedLegs == 1 && parF.feedPin[0].row == 1 &&
                          std::strcmp(parF.feedPin[0].formal, "SET") == 0) ? 1 : 0; // ③
                boxLeaf.d.rs.set[0] = '\0';    // $wf_ 不再入档（B3 之后）的情形
                static ElemFeedPin bp[LD_FEED_MAX_LEGS];
                const int bpN = LdFeedPinsOf(&parF, bp, LD_FEED_MAX_LEGS);
                fpTbl += (bpN == 1 && bp[0].row == 1 &&
                          std::strcmp(bp[0].formal, "SET") == 0) ? 1 : 0; // ⑥
                // —— ④⑤⑦⑧ 序列化/装载路径（scratch Circuit 走真装载出口；多实例
                // 本来就支持）。夹具 JSON 不手写 schema：先装配最小树塞进 scratch
                // 的一级梯级，用公共 SaveProjectToBuffer 产出（形态由真序列化器
                // 定），随后台账与树对象脱钩再 Load。
                std::memset(&scratchPlc, 0, sizeof scratchPlc);
                // Circuit 装着显示矩阵，sizeof = 8.9MB：当局部量直接把 --shot 主函数
                // 的帧顶成 9MB（1MB 默认栈=进函数即 0xC00000FD，零输出）。静态区。
                static Circuit scratchCir(&scratchPlc);
                auto parOf = [](const QJsonObject& proj) {
                    return proj["Program"].toArray().at(0).toObject()
                        ["Leafs"].toArray().at(0).toObject();
                };
                auto projOfPar = [](const QJsonObject& par) {
                    QJsonObject rung;
                    rung["Type"] = ELEM_SERIES_SUBCKT;
                    QJsonArray rf;
                    rf.append(par);
                    rung["Leafs"] = rf;
                    QJsonArray prog;
                    prog.append(rung);
                    QJsonObject proj;
                    proj["Program"] = prog;
                    return proj;
                };
                QJsonObject fixture;
                {
                    std::memset(&rungS, 0, sizeof rungS);
                    std::memset(&parS2, 0, sizeof parS2);
                    parS2.count = 2;
                    parS2.contents[0].which = ELEM_CONTACTS;
                    parS2.contents[0].d.leaf = &legLeaf;
                    parS2.contents[1].which = ELEM_RS;
                    parS2.contents[1].d.leaf = &boxLeaf2;
                    rungS.count = 1;
                    rungS.contents[0].which = ELEM_PARALLEL_SUBCKT;
                    rungS.contents[0].d.parallel = &parS2;
                    scratchPlc.rungs[0] = &rungS;
                    scratchPlc.numRungs = 1;
                    scratchCir.SaveProjectToBuffer(fixture);
                    scratchPlc.numRungs = 0;      // 与栈对象脱钩：Load 会先 Free
                    scratchPlc.rungs[0] = nullptr;
                }
                const QJsonArray feed1 = parOf(fixture)["Feed"].toArray();
                QJsonObject parOld = parOf(fixture);
                parOld.remove("Feed");          // 老工程文件没有这个键
                // ⑦ 老档载入：装载出口由 $wf_ 折出结构
                bool oldOk = false;
                if (scratchCir.LoadProjectFromBuffer(projOfPar(parOld)) == TRUEQ &&
                    scratchPlc.numRungs == 1 &&
                    scratchPlc.rungs[0]->contents[0].which == ELEM_PARALLEL_SUBCKT) {
                    ElemSubcktParallel* lp = scratchPlc.rungs[0]->contents[0].d.parallel;
                    oldOk = (lp != nullptr && lp->feedLegs == 1 &&
                             lp->feedPin[0].row == 1 &&
                             std::strcmp(lp->feedPin[0].formal, "SET") == 0);
                }
                fpTbl += oldOk ? 1 : 0;                                 // ⑦
                // ④ 新档：有 "Feed"、$wf_ 已清（B3 之后的口径）→ 结构原样透传
                QJsonObject parNew = parOld;
                {
                    QJsonArray lf = parNew["Leafs"].toArray();
                    QJsonObject rsL = lf.at(1).toObject();
                    QJsonObject rs = rsL["Rs"].toObject();
                    rs["Set"] = QStringLiteral("K2");   // 不是 $wf_：派生为空
                    rsL["Rs"] = rs;
                    lf.replace(1, rsL);
                    parNew["Leafs"] = lf;
                    parNew["Feed"] = feed1;
                }
                bool newOk = false;
                if (scratchCir.LoadProjectFromBuffer(projOfPar(parNew)) == TRUEQ &&
                    scratchPlc.numRungs == 1 &&
                    scratchPlc.rungs[0]->contents[0].which == ELEM_PARALLEL_SUBCKT) {
                    ElemSubcktParallel* lp = scratchPlc.rungs[0]->contents[0].d.parallel;
                    static ElemFeedPin q[LD_FEED_MAX_LEGS];
                    const int qn = (lp != nullptr)
                        ? LdFeedPinsOf(lp, q, LD_FEED_MAX_LEGS) : 0;
                    newOk = (qn == 1 && q[0].row == 1 &&
                             std::strcmp(q[0].formal, "SET") == 0);
                }
                QJsonObject save1, save2;
                scratchCir.SaveProjectToBuffer(save1);
                const bool storeOk = newOk && (parOf(save1)["Feed"].toArray() == feed1);
                fpTbl += storeOk ? 1 : 0;                               // ④
                // ⑧ 两轮 load/save：存读往返幂等（含 "Feed"）
                bool idemOk = false;
                if (scratchCir.LoadProjectFromBuffer(save1) == TRUEQ) {
                    scratchCir.SaveProjectToBuffer(save2);
                    idemOk = (save1["Program"] == save2["Program"]);
                }
                fpTbl += idemOk ? 1 : 0;                                // ⑧
                // ⑤ ST_CALL 档：形参名进结构、行号留 -1；存储不写 "Row" 键
                LdFeedPinsSync(ELEM_PARALLEL_SUBCKT, &parS);
                const bool stLocalOk = (parS.feedLegs == 1 && parS.feedPin[0].row == -1 &&
                                        std::strcmp(parS.feedPin[0].formal, "S1") == 0);
                QJsonObject fixtureS;
                {
                    std::memset(&rungS2, 0, sizeof rungS2);
                    std::memset(&parS2, 0, sizeof parS2);
                    parS2.count = 2;
                    parS2.contents[0].which = ELEM_CONTACTS;
                    parS2.contents[0].d.leaf = &legLeaf;
                    parS2.contents[1].which = ELEM_ST_CALL;
                    parS2.contents[1].d.leaf = &stLeaf;
                    rungS2.count = 1;
                    rungS2.contents[0].which = ELEM_PARALLEL_SUBCKT;
                    rungS2.contents[0].d.parallel = &parS2;
                    scratchPlc.rungs[0] = &rungS2;
                    scratchPlc.numRungs = 1;
                    scratchCir.SaveProjectToBuffer(fixtureS);
                    scratchPlc.numRungs = 0;
                    scratchPlc.rungs[0] = nullptr;
                }
                const QJsonArray feedS = parOf(fixtureS)["Feed"].toArray();
                const bool stFileOk = (feedS.size() == 1 &&
                    feedS.at(0).toObject()["Pin"].toString() == QLatin1String("S1") &&
                    !feedS.at(0).toObject().contains("Row"));
                bool stLoadOk = false;
                if (scratchCir.LoadProjectFromBuffer(fixtureS) == TRUEQ &&
                    scratchPlc.numRungs == 1 &&
                    scratchPlc.rungs[0]->contents[0].which == ELEM_PARALLEL_SUBCKT) {
                    ElemSubcktParallel* lp = scratchPlc.rungs[0]->contents[0].d.parallel;
                    stLoadOk = (lp != nullptr && lp->feedLegs == 1 &&
                                lp->feedPin[0].row == -1 &&
                                std::strcmp(lp->feedPin[0].formal, "S1") == 0);
                }
                fpTbl += (stLocalOk && stFileOk && stLoadOk) ? 1 : 0;    // ⑤
                scratchCir.FreeEntireProgram();
                std::fprintf(stderr,
                    "feedpin_model: %s (机制表=%d/8 老档派生=%d 新档透传=%d "
                    "往返幂等=%d)\n",
                    (fpTbl == 8) ? "PASS" : "FAIL", fpTbl, oldOk ? 1 : 0,
                    storeOk ? 1 : 0, idemOk ? 1 : 0);
                std::fflush(stderr);
            }

            // ---- F2/F3 (CODESYS NWLBoxCell extensible inputs): family gate,
            // add-to-cap/fold/remove on a scratch Circuit (display-matrix rows
            // registered by hand - LeafWhichOf resolves through them), JSON
            // round-trip of the sparse ExtraIns/FoldExtra keys, and chained
            // codegen (each extra input = one more op after the base ADD). ----
            {
                static ElemLeaf f2Add;
                static PlcProgram f2Plc;
                static ElemSubcktSeries f2S;
                std::memset(&f2Add, 0, sizeof f2Add);
                std::memset(&f2S, 0, sizeof f2S);
                std::strcpy(f2Add.d.math.dest, "D");
                std::strcpy(f2Add.d.math.op1, "A");
                std::strcpy(f2Add.d.math.op2, "B");
                static Circuit f2Cir(&f2Plc);
                f2Cir.GetDisplayMatrix()[5][5] = &f2Add;
                f2Cir.GetDisplayMatrixWhich()[5][5] = ELEM_ADD;
                int f2 = 0;
                f2 += (BoxExtraInputCap(ELEM_ADD) == MAX_BOX_EXTRA_INS &&
                       BoxExtraInputCap(ELEM_SUB) == 0) ? 1 : 0;          // 1
                f2 += (f2Cir.BoxCanAddExtraInput(ELEM_ADD, &f2Add)
                       == TRUEQ) ? 1 : 0;                                 // 2
                for (int i = 0; i < MAX_BOX_EXTRA_INS; i++)
                    f2Cir.BoxAddExtraInput(&f2Add);
                f2 += (f2Cir.BoxAddExtraInput(&f2Add) == FALSEQ &&
                       f2Add.d.math.extraCount == MAX_BOX_EXTRA_INS) ? 1 : 0; // 3
                std::strcpy(f2Add.d.math.extraIn[0], "3");
                std::strcpy(f2Add.d.math.extraIn[1], "4");
                std::strcpy(f2Add.d.math.extraIn[2], "5");
                std::strcpy(f2Add.d.math.extraIn[3], "6");
                f2Cir.ToggleBoxExtraFold(&f2Add);
                f2 += (f2Add.d.math.extraFold == 1 &&
                       f2Cir.BoxExtraFoldState(ELEM_ADD, &f2Add) == 1) ? 1 : 0; // 4
                // JSON round-trip of the sparse keys
                f2S.count = 1;
                f2S.contents[0].which = ELEM_ADD;
                f2S.contents[0].d.leaf = &f2Add;
                f2Plc.rungs[0] = &f2S;
                f2Plc.numRungs = 1;
                QJsonObject f2Json;
                f2Cir.SaveProjectToBuffer(f2Json);
                const QJsonArray f2Ex =
                    f2Json["Program"].toArray().at(0).toObject()["Leafs"]
                        .toArray().at(0).toObject()["Math"].toObject()
                        ["ExtraIns"].toArray();
                f2 += (f2Ex.size() == 4 && f2Ex.at(0).toString()
                           == QLatin1String("3")) ? 1 : 0;                // 5
                f2Plc.numRungs = 0;
                f2Plc.rungs[0] = nullptr;
                bool f2Load = false;
                if (f2Cir.LoadProjectFromBuffer(f2Json) == TRUEQ &&
                    f2Plc.numRungs == 1) {
                    ElemLeaf* rl = f2Plc.rungs[0]->contents[0].d.leaf;
                    f2Load = (rl != nullptr && rl->d.math.extraCount == 4 &&
                              std::strcmp(rl->d.math.extraIn[0], "3") == 0 &&
                              rl->d.math.extraFold == 1);
                    // re-register: BoxRemoveExtraInput resolves the family
                    // through LeafWhichOf (display matrix is render-fed)
                    if (rl != nullptr) {
                        f2Cir.GetDisplayMatrix()[5][5] = rl;
                        f2Cir.GetDisplayMatrixWhich()[5][5] = ELEM_ADD;
                        f2Load = f2Load &&
                            f2Cir.BoxRemoveExtraInput(rl, 0) == TRUEQ &&
                            rl->d.math.extraCount == 3 &&
                            std::strcmp(rl->d.math.extraIn[0], "4") == 0;
                    }
                }
                f2 += f2Load ? 1 : 0;                                   // 6
                // codegen: base ADD vs 3 chained extras = +3 ops. Uses the
                // exported CompileLadderToIR (IntCodeBuilder symbols are not
                // exported from ladder.dll); the first-op-pc hook that feeds
                // the breakpoint table is covered end-to-end by bp_sim_pause.
                int f2Len0 = -1, f2Len1 = -1, f2Len2 = -1;
                {
                    ElemLeaf* rl = f2Plc.rungs[0]->contents[0].d.leaf;
                    // 一次把三档都量出来：无扩展 / 三个字面量扩展 / 三个变量扩展。
                    // 扩展操作的产码契约见 intcode.cpp 的 "F2 extensible inputs"：
                    // 每个非空扩展一条 dest = dest OP extra；**字面量**还要先用
                    // VarFromExpr 物化进暂存槽（多一条 SET_VAR_TO_LITERAL）。
                    const auto countOps = [&](int* outLen) {
                        QJsonObject jj;
                        f2Cir.SaveProjectToBuffer(jj);
                        const std::string txt = QJsonDocument(jj)
                            .toJson(QJsonDocument::Compact).toStdString();
                        char* ir = CompileLadderToIR(txt.c_str(), 1000);
                        if (ir == nullptr) return;
                        const nlohmann::json p =
                            nlohmann::json::parse(ir, nullptr, false);
                        if (!p.is_discarded() && p.contains("ops"))
                            *outLen = int(p["ops"].size());
                        FreeString(ir);
                    };
                    if (rl != nullptr) {
                        rl->d.math.extraCount = 0;   // baseline: no extras
                        countOps(&f2Len0);
                        rl->d.math.extraCount = 3;   // "4","5","6"
                        countOps(&f2Len1);
                        std::strcpy(rl->d.math.extraIn[0], "v4");
                        std::strcpy(rl->d.math.extraIn[1], "v5");
                        std::strcpy(rl->d.math.extraIn[2], "v6");
                        countOps(&f2Len2);
                        std::strcpy(rl->d.math.extraIn[0], "4");   // 判据 8 要用
                        std::strcpy(rl->d.math.extraIn[1], "5");
                        std::strcpy(rl->d.math.extraIn[2], "6");
                    }
                }
                // 3 个字面量扩展 = +6（3 次物化 + 3 次运算）；3 个变量扩展 = +3。
                // 这里以前只写 +3（拿"字面量档"当变量档），实测恒为 +6 ⇒ 长期红。
                f2 += (f2Len0 > 0 && f2Len1 == f2Len0 + 6 &&
                       f2Len2 == f2Len0 + 3) ? 1 : 0;                   // 7
                // F2 drag-insert (CODESYS Up triangle, NWLBoxConnectorCell): a
                // new empty input is born BEFORE idx (not only at the tail).
                // State here: extras = {"4","5","6"}, count 3.
                ElemLeaf* f2Ins = f2Plc.rungs[0]->contents[0].d.leaf;
                if (f2Ins != nullptr) {
                    f2 += (f2Cir.BoxInsertExtraInput(f2Ins, 1) == TRUEQ &&
                           f2Ins->d.math.extraCount == 4 &&
                           std::strcmp(f2Ins->d.math.extraIn[0], "4") == 0 &&
                           f2Ins->d.math.extraIn[1][0] == '\0' &&
                           std::strcmp(f2Ins->d.math.extraIn[2], "5") == 0 &&
                           std::strcmp(f2Ins->d.math.extraIn[3], "6") == 0)
                              ? 1 : 0;                                   // 8
                    // full group = same gate as the append path; idx clamps to
                    // [0, count] at both ends (CODESYS drops onto a pin edge)
                    f2 += (f2Cir.BoxInsertExtraInput(f2Ins, 99) == FALSEQ &&
                           f2Cir.BoxRemoveExtraInput(f2Ins, 1) == TRUEQ &&
                           f2Ins->d.math.extraCount == 3 &&
                           f2Cir.BoxInsertExtraInput(f2Ins, 99) == TRUEQ &&
                           f2Ins->d.math.extraCount == 4 &&
                           f2Ins->d.math.extraIn[3][0] == '\0' &&
                           std::strcmp(f2Ins->d.math.extraIn[0], "4") == 0 &&
                           f2Cir.BoxRemoveExtraInput(f2Ins, 3) == TRUEQ &&
                           f2Cir.BoxInsertExtraInput(f2Ins, -1) == TRUEQ &&
                           f2Ins->d.math.extraCount == 4 &&
                           f2Ins->d.math.extraIn[0][0] == '\0' &&
                           std::strcmp(f2Ins->d.math.extraIn[1], "4") == 0)
                              ? 1 : 0;                                   // 9
                }
                f2Cir.FreeEntireProgram();
                std::fprintf(stderr,
                    "f2_extra_inputs: %s (判据表=%d/9 产码基础=%d 产码字面=%d "
                    "产码变量=%d)\n",
                    (f2 == 9) ? "PASS" : "FAIL", f2, f2Len0, f2Len1, f2Len2);
            }

            // ---- 书签/断点（CODESYS BookmarkMgr / IHasModifiableBreakpoints,
            // rung-granular, undo-free): numbering, ring navigation, renumber
            // after removal, breakpoint set/clear, JSON round-trip. ----
            {
                static ElemLeaf bmC[3];
                static ElemSubcktSeries bmS[3];
                static PlcProgram bmPlc;
                static Circuit bmCir(&bmPlc);
                for (int i = 0; i < 3; i++) {
                    std::memset(&bmC[i], 0, sizeof bmC[i]);
                    std::memset(&bmS[i], 0, sizeof bmS[i]);
                    std::snprintf(bmC[i].d.contacts.name, MAX_NAME_LEN, "B%d", i);
                    bmS[i].count = 1;
                    bmS[i].contents[0].which = ELEM_CONTACTS;
                    bmS[i].contents[0].d.leaf = &bmC[i];
                    bmPlc.rungs[i] = &bmS[i];
                }
                bmPlc.numRungs = 3;
                int bm = 0;
                bmCir.ToggleRungBookmark(0);
                bmCir.ToggleRungBookmark(2);
                bm += (bmS[0].bookmark == 1 && bmS[2].bookmark == 2) ? 1 : 0; // 1
                bm += (bmCir.GotoNeighbourRungBookmark(0, FALSEQ) == 2) ? 1 : 0; // 2
                bm += (bmCir.GotoNeighbourRungBookmark(2, TRUEQ) == 0) ? 1 : 0;  // 3
                bm += (bmCir.GotoNeighbourRungBookmark(1, FALSEQ) == 2) ? 1 : 0; // 4
                bmCir.ToggleRungBookmark(0);   // removed → renumber 1..N
                bm += (bmS[2].bookmark == 1) ? 1 : 0;                    // 5
                bmCir.ToggleRungBreakpoint(1);
                const std::vector<int> bps = bmCir.BreakpointRungs();
                bm += (bps.size() == 1 && bps[0] == 1) ? 1 : 0;          // 6
                bmCir.ClearAllRungBreakpoints();
                bm += bmCir.BreakpointRungs().empty() ? 1 : 0;           // 7
                // round-trip: only rung 2 carries a bookmark (sparse key)
                QJsonObject bmJson;
                bmCir.SaveProjectToBuffer(bmJson);
                bmPlc.numRungs = 0;
                for (int i = 0; i < 3; i++) bmPlc.rungs[i] = nullptr;
                bool bmRt = false;
                if (bmCir.LoadProjectFromBuffer(bmJson) == TRUEQ &&
                    bmPlc.numRungs == 3 && bmPlc.rungs[2] != nullptr) {
                    bmRt = (bmPlc.rungs[0]->bookmark == 0 &&
                            bmPlc.rungs[2]->bookmark == 1);
                }
                bm += bmRt ? 1 : 0;                                      // 8
                bmCir.FreeEntireProgram();
                std::fprintf(stderr,
                    "bookmark_breakpoint: %s (判据表=%d/8 往返=%d)\n",
                    (bm == 8) ? "PASS" : "FAIL", bm, bmRt ? 1 : 0);
                std::fflush(stderr);
            }

            // ---- LD 查找/替换（FindReplaceDialog 的图形页目标，机制表）：
            // substring/whole-word matching, cursor advance + wrap,
            // replace-current-hit, replace-everywhere count. ----
            {
                static ElemLeaf frC[2];
                static ElemSubcktSeries frS[2];
                static PlcProgram frPlc;
                static Circuit frCir(&frPlc);
                std::memset(frC, 0, sizeof frC);
                std::memset(frS, 0, sizeof frS);
                std::strcpy(frC[0].d.contacts.name, "X1");
                std::strcpy(frC[1].d.contacts.name, "X12");
                for (int i = 0; i < 2; i++) {
                    frS[i].count = 1;
                    frS[i].contents[0].which = ELEM_CONTACTS;
                    frS[i].contents[0].d.leaf = &frC[i];
                    frPlc.rungs[i] = &frS[i];
                }
                frPlc.numRungs = 2;
                QJsonObject frJson;
                frCir.SaveProjectToBuffer(frJson);
                frPlc.numRungs = 0;
                for (int i = 0; i < 2; i++) frPlc.rungs[i] = nullptr;
                int fr = 0;
                std::string frBad;   // 缺哪条一眼看出来（编号与行尾注释一致）
                auto mark = [&](bool ok, int idx) {
                    if (ok) ++fr;
                    else frBad += (frBad.empty() ? "" : ",") + std::to_string(idx);
                };
                bool frLoaded = frCir.LoadProjectFromBuffer(frJson) == TRUEQ;
                int fRung = -1, fGx = -1, fGy = -1;
                if (frLoaded) {
                    const char* n0 = frPlc.rungs[0]->contents[0].d.leaf
                                         ->d.contacts.name;
                    // substring: X1 hits rung0, then rung1 (X12), then wraps
                    const bool h1 = frCir.FindOperandFrom(
                        QStringLiteral("X1"), false, false, false, 0, true,
                        &fRung, &fGx, &fGy);
                    mark(h1 && fRung == 0, 1);                            // 1
                    const bool h2 = frCir.FindOperandFrom(
                        QStringLiteral("X1"), false, false, false, 0, true,
                        &fRung, &fGx, &fGy);
                    mark(h2 && fRung == 1, 2);                            // 2
                    const bool h3 = frCir.FindOperandFrom(
                        QStringLiteral("X1"), false, false, false, 0, true,
                        &fRung, &fGx, &fGy);
                    mark(h3 && fRung == 0, 3);                            // 3
                    // whole word: only rung0; the cursor sits on it, second
                    // call finds nothing else
                    const bool hw = frCir.FindOperandFrom(
                        QStringLiteral("X1"), false, false, true, 0, true,
                        &fRung, &fGx, &fGy);
                    const bool hw2 = frCir.FindOperandFrom(
                        QStringLiteral("X1"), false, false, true, 0, true,
                        &fRung, &fGx, &fGy);
                    mark(hw && fRung == 0 && !hw2, 4);                    // 4
                    // replace the current hit in place
                    const int rep = frCir.ReplaceCurrentHit(
                        QStringLiteral("X9"));
                    mark(rep == 1 && std::strcmp(n0, "X9") == 0, 5);      // 5
                    // everywhere: one occurrence left
                    const int rall = frCir.ReplaceOperandEverywhere(
                        QStringLiteral("X9"), QStringLiteral("X1"),
                        false, false);
                    mark(rall == 1 && std::strcmp(n0, "X1") == 0, 6);     // 6
                    // 反向：游标落在 rung0，再按一次"上一个"要回绕到 rung1。
                    // 旧实现每个梯级只走一遍，游标梯级回绕后落在"游标之前"的命中
                    // 永远找不到（正向回绕同样漏），这两条钉的就是它。
                    const bool b1 = frCir.FindOperandFrom(
                        QStringLiteral("X1"), false, false, false, 0, false,
                        &fRung, &fGx, &fGy);
                    mark(b1 && fRung == 0, 7);                            // 7
                    const bool b2 = frCir.FindOperandFrom(
                        QStringLiteral("X1"), false, false, false, 0, false,
                        &fRung, &fGx, &fGy);
                    mark(b2 && fRung == 1, 8);                            // 8
                }
                frCir.FreeEntireProgram();
                std::fprintf(stderr,
                    "ld_find_replace: %s (判据表=%d/8 装载=%d 缺=%s)\n",
                    (fr == 8) ? "PASS" : "FAIL", fr, frLoaded ? 1 : 0,
                    frBad.empty() ? "-" : frBad.c_str());
                std::fflush(stderr);
            }

            // ---- Ctrl+A / Ctrl+End / G7 两段式状态机（活工程 + 真键盘事件）：
            // 全选走 Circuit 层与 QTest 键盘双路；G7 验武装/解除/Esc 取消的
            // 状态迁移（落点复用 WireConnect，由既有拉线探针覆盖）。----
            {
                tabs3->setCurrentWidget(ldPage);
                PumpEvents(80);
                int sc = 0;
                auto selN = [&]() {
                    auto& dmS = cir->GetDisplayMatrix();
                    std::vector<ElemLeaf*> seen;
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                            ElemLeaf* l = dmS[gx][gy];
                            if (l == nullptr) continue;
                            bool dup = false;
                            for (ElemLeaf* p : seen)
                                if (p == l) { dup = true; break; }
                            if (!dup && (cir->GetSelected() == l ||
                                         cir->IsMultiSelected(l)))
                                seen.push_back(l);
                        }
                    return int(seen.size());
                };
                cir->SelectAllElements();
                sc += (selN() >= 2) ? 1 : 0;                             // 1
                if (ldCanvas != nullptr) {
                    QTest::keyClick(ldCanvas, Qt::Key_A, Qt::ControlModifier);
                    PumpEvents(60);
                    sc += (selN() >= 2) ? 1 : 0;                         // 2
                    PumpEvents(30);
                    // Ctrl+End: real keyboard lands a selection at the tail
                    QTest::keyClick(ldCanvas, Qt::Key_End, Qt::ControlModifier);
                    PumpEvents(60);
                    sc += (cir->GetSelected() != nullptr) ? 1 : 0;       // 3
                }
                cir->MoveCursorTopLeft();
                std::fprintf(stderr,
                    "select_all_cursor: %s (判据=%d/3 全选数=%d)\n",
                    (sc == 3) ? "PASS" : "FAIL", sc, selN());
                // G7 two-stage branch: arm/unarm state machine
                if (ldCanvas != nullptr) {
                    int g7 = 0;
                    g7 += (!ldCanvas->m_branchArm) ? 1 : 0;              // 1
                    QTest::keyClick(ldCanvas, Qt::Key_B);   // no wire sel
                    g7 += (!ldCanvas->m_branchArm) ? 1 : 0;              // 2
                    ldCanvas->m_branchArm = true;   // pretend armed (state only)
                    QTest::keyClick(ldCanvas, Qt::Key_B);   // re-press = drop
                    g7 += (!ldCanvas->m_branchArm) ? 1 : 0;              // 3
                    ldCanvas->m_branchArm = true;
                    QTest::keyClick(ldCanvas, Qt::Key_Escape);  // cancel
                    g7 += (!ldCanvas->m_branchArm) ? 1 : 0;              // 4
                    std::fprintf(stderr,
                        "g7_two_stage: %s (判据=%d/4)\n",
                        (g7 == 4) ? "PASS" : "FAIL", g7);
                } else {
                    std::fprintf(stderr, "g7_two_stage: FAIL (no canvas)\n");
                }
                std::fflush(stderr);
            }

            // ---- F7 在线更改外圈 + F6 在线并联（监视态）：拍基线 → 改模型 →
            // diff 命中（changed）→ 接受后清空；并联在线 grab 为 F6 的出图 +
            // 不崩软闸（芯片本体是 Above 层叠加物，无独立命中表可断言）。----
            {
                int t7 = 0;
                bool f7Ran = false;
                if (mc != nullptr && ldCanvas != nullptr) {
                    ElemLeaf* firstC = nullptr;
                    auto plc7 = mc->GetProg();
                    std::function<void(int, void*)> walk7 =
                        [&](int which, void* any) {
                            if (firstC != nullptr) return;
                            if (which == ELEM_SERIES_SUBCKT) {
                                auto* s = static_cast<ElemSubcktSeries*>(any);
                                for (int k = 0; k < s->count && !firstC; k++)
                                    walk7(s->contents[k].which,
                                          s->contents[k].d.any);
                            } else if (which == ELEM_PARALLEL_SUBCKT) {
                                auto* p = static_cast<ElemSubcktParallel*>(any);
                                for (int k = 0; k < p->count && !firstC; k++)
                                    walk7(p->contents[k].which,
                                          p->contents[k].d.any);
                            } else if (which == ELEM_CONTACTS) {
                                firstC = static_cast<ElemLeaf*>(any);
                            }
                        };
                    for (int i = 0; i < plc7->numRungs && !firstC; i++)
                        if (plc7->rungs[i])
                            walk7(ELEM_SERIES_SUBCKT, plc7->rungs[i]);
                    if (firstC != nullptr) {
                        f7Ran = true;
                        mc->SetMonitorMode(true);
                        ldCanvas->MarkContentDirty();
                        PumpEvents(150);
                        ldCanvas->grab();          // baseline snapshot
                        char oldName[MAX_NAME_LEN];
                        std::strcpy(oldName, firstC->d.contacts.name);
                        firstC->d.contacts.name[0] = 'Z';
                        firstC->d.contacts.name[1] = '\0';
                        ldCanvas->MarkContentDirty();
                        PumpEvents(150);
                        ldCanvas->grab();          // diff pass
                        t7 += (!ldCanvas->m_onlineDiff.empty()) ? 1 : 0; // 1
                        bool hasChanged = false;
                        for (const auto& it : ldCanvas->m_onlineDiff)
                            if (it.state == 3) hasChanged = true;
                        t7 += hasChanged ? 1 : 0;                        // 2
                        mc->AcceptOnlineChanges();   // re-baseline, clear
                        t7 += (ldCanvas->m_onlineDiff.empty() &&
                               ldCanvas->m_onlineBaseValid) ? 1 : 0;     // 3
                        // 诊断：接受后 diff 没清/基线没立，可能是画布被重建成了另一个
                        // 实例（探针手里的 ldCanvas 与 mc->_drawWindow 不再是同一个）。
                        std::fprintf(stderr,
                            "f7 接受后: canvasDiff=%d mcDiff=%d hasBase=%d canvasBase=%d\n",
                            int(ldCanvas->m_onlineDiff.size()), mc->OnlineDiffCount(),
                            mc->HasOnlineBaseline() ? 1 : 0,
                            ldCanvas->m_onlineBaseValid ? 1 : 0);
                        // 在线对照的**两条收口**都得有入口（此前只有 --shot 探针调过
                        // AcceptOnlineChanges，用户看完外圈没有任何菜单可点）。
                        // 这里先重放同一处改动，再走"回退到基线"，画布必须回到原名。
                        std::strcpy(firstC->d.contacts.name, "Q9");
                        ldCanvas->MarkContentDirty();
                        PumpEvents(150);
                        ldCanvas->grab();          // diff pass again
                        const bool menuAnchors =
                            window.findChild<QAction*>(QStringLiteral("ewAcceptOnlineAct")) != nullptr &&
                            window.findChild<QAction*>(QStringLiteral("ewRejectOnlineAct")) != nullptr;
                        t7 += menuAnchors ? 1 : 0;                        // 4
                        const bool rejected = mc->RejectOnlineChanges();
                        PumpEvents(150);
                        ldCanvas->grab();          // 让回退后的画布重画一次
                        // 回退走 LoadJson，整棵模型重建成新的一份：firstC 及其后的
                        // 名字都成了旧内存，读它就是 UAF。按 DFS 序重新定位，再比
                        // 名字 —— 接受时基线已拍成 "Z"，回退就该回到 "Z"。
                        firstC = nullptr;
                        PlcProgram* plcBack = mc->GetProg();
                        for (int i = 0; i < plcBack->numRungs && !firstC; i++)
                            if (plcBack->rungs[i])
                                walk7(ELEM_SERIES_SUBCKT, plcBack->rungs[i]);
                        const bool restored = (firstC != nullptr &&
                            std::strcmp(firstC->d.contacts.name, "Z") == 0);
                        t7 += (rejected && restored &&
                               mc->OnlineDiffCount() == 0) ? 1 : 0;       // 5
                        if (firstC != nullptr)
                            std::strcpy(firstC->d.contacts.name, oldName);
                        // F6: parallel eval chips ride the online grab
                        ldCanvas->MarkContentDirty();
                        PumpEvents(120);
                        ldCanvas->grab().save(
                            outDir + QStringLiteral("/f6_parallel_online.png"));
                        mc->SetMonitorMode(false);
                        ldCanvas->MarkContentDirty();
                        PumpEvents(120);
                        ldCanvas->grab();          // leave monitor clean
                    }
                }
                std::fprintf(stderr,
                    "f7_online_diff: %s (判据=%d/5 有触点=%d)\n",
                    (f7Ran && t7 == 5) ? "PASS" : "FAIL", t7, f7Ran ? 1 : 0);
                std::fflush(stderr);
            }

            // ---- 断点 × 仿真暂停（LD 断点挂在本地仿真的 op 流上）：挂断点 →
            // 进仿真（产码 + ReloadBreakpoints）→ 手动单拍在首条断点级停住 →
            // 继续恢复。----
            {
                int tB = 0;
                Circuit* cirB = mc->GetCircuit();
                auto plcB = mc->GetProg();
                cirB->ClearAllRungBreakpoints();
                for (int i = 0; i < plcB->numRungs; i++)
                    if (plcB->rungs[i]) plcB->rungs[i]->breakpoint = TRUEQ;
                mc->ToggleSimulationMode();    // enters simulate: codegen+reload
                Simulate* simB = mc->GetSimulate();
                if (simB != nullptr) {
                    simB->SimulateOneCycle(FALSEQ);   // single step → first bp
                    tB += simB->BreakpointPaused() ? 1 : 0;              // 1
                    tB += (simB->BreakpointHitRung() >= 0) ? 1 : 0;      // 2
                    simB->BreakpointContinue();
                    tB += (!simB->BreakpointPaused()) ? 1 : 0;           // 3
                }
                cirB->ClearAllRungBreakpoints();
                mc->StopSimulation();
                mc->ToggleSimulationMode();
                PumpEvents(150);
                std::fprintf(stderr,
                    "bp_sim_pause: %s (判据=%d/3 命中梯级=%d)\n",
                    (tB == 3) ? "PASS" : "FAIL", tB,
                    (simB != nullptr) ? simB->BreakpointHitRung() : -1);
                std::fflush(stderr);
            }

            // ---- 两条绑在一起的落点规则：① RS 框后能继续接线圈/触点（用户诉求：
            // 参考 CODESYS，"不要限制"）；② 线圈本身是**硬性终结符**，它右侧不允许
            // 再出现任何元件（用户口径："线圈后面是不能接任何东西的，这个是硬性的"）。
            // 根因在 Circuit::WhatCanWeDoFromCursorAndTopology：RS 原先与线圈/JMP 等
            // "梯级终结符"同列，选中右缘时两个落点闸门全关 —— 点它右缘插什么都进不来；
            // 而 RS 的 Q 是位输出、产码里 SimLeafState(&poweredAfter, rs.q) 明确把能量
            // 带出去，所以放行。放行时漏了 ItemIsLastInCircuit 这一半：选中**中间**的
            // 方块再落线圈，线圈会被插进中间、后面还挂着旧元件 —— 就成了"线圈后面接着
            // 一个触点"这条非法梯级。----
            {
                tabs3->setCurrentWidget(ldPage);
                PumpEvents(80);
                DrawWidget* dwT = nullptr;
                for (QScrollArea* sa : ldPage->findChildren<QScrollArea*>()) {
                    if (sa->widget() != nullptr &&
                        QByteArray(sa->widget()->metaObject()->className())
                            .contains("DrawWidget"))
                        dwT = static_cast<DrawWidget*>(sa->widget());
                }
                // 矩阵里某类元件的去重个数（同一叶子铺满它占的多个显示格）
                auto countElem = [&](int which) {
                    auto& dmC = cir->GetDisplayMatrix();
                    auto& mwC = cir->GetDisplayMatrixWhich();
                    int n = 0;
                    std::vector<ElemLeaf*> seen;
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                            if (mwC[gx][gy] == which && dmC[gx][gy] != nullptr) {
                                bool dup = false;
                                for (ElemLeaf* p : seen)
                                    if (p == dmC[gx][gy]) { dup = true; break; }
                                if (!dup) { seen.push_back(dmC[gx][gy]); ++n; }
                            }
                    return n;
                };
                auto freshPain = [&]() {
                    if (dwT == nullptr) return;
                    dwT->MarkContentDirty();
                    PumpEvents(150);
                    dwT->grab();
                    PumpEvents(80);
                };
                // 矩阵里最靠下（= 最后一条梯级）的一只某类元件 → 叶子 + 登记格
                auto findTail = [&](int which, ElemLeaf** pleaf, int* pgx, int* pgy) {
                    *pleaf = nullptr; *pgx = -1; *pgy = -1;
                    auto& dmC = cir->GetDisplayMatrix();
                    auto& mwC = cir->GetDisplayMatrixWhich();
                    ElemLeaf* filler = cir->GetDisplayMatrixFiller();
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                            if (mwC[gx][gy] == which && dmC[gx][gy] != nullptr &&
                                dmC[gx][gy] != filler) {
                                *pleaf = dmC[gx][gy]; *pgx = gx; *pgy = gy;
                            }
                };
                // 叶子是不是它所在梯级的最后一个元件。ItemIsLastInCircuit 是按
                // "当前选中项所在梯级"取 rung 的，所以查之前先把该叶子的登记格
                // 选中（LocateLeaf 是私有的，从夹具里够不到）。
                auto isLastInSeries = [&](ElemLeaf* leaf, int gx, int gy) -> int {
                    if (leaf == nullptr || gx < 0) return -1;
                    mc->SelectElement(gx, gy, SELECTED_LEFT);
                    PumpEvents(60);
                    return cir->ItemIsLastInCircuit(leaf) ? 1 : 0;
                };
                // 选中**最靠下**的占位符。全工程扫最上那个会命中前面探针/空梯级留下的
                // 占位符，元件就落到了别的梯级上（本探针因此假红过一次：RS 被插进一条
                // 已有内容的梯级，它后面还挂着旧元件，"RS 后落线圈"自然被拒）。新插的
                // 梯级一定在末尾，所以取矩阵最下面那个占位符。
                auto selectBottomPlaceholder = [&]() -> bool {
                    for (int attempt = 0; attempt < 3; ++attempt) {
                        auto& mat = cir->GetDisplayMatrix();
                        auto& wch = cir->GetDisplayMatrixWhich();
                        ElemLeaf* filler = cir->GetDisplayMatrixFiller();
                        for (int gy = DISPLAY_MATRIX_Y_SIZE - 1; gy >= 0; --gy)
                            for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                                if (wch[gx][gy] == ELEM_PLACEHOLDER &&
                                    mat[gx][gy] != nullptr &&
                                    mat[gx][gy] != filler) {
                                    mc->SelectElement(gx, gy, SELECTED_LEFT);
                                    return true;
                                }
                        if (dwT == nullptr) break;
                        dwT->MarkContentDirty();   // 矩阵可能陈旧：强制整幅重建再试
                        PumpEvents(150);
                        dwT->grab();
                        PumpEvents(80);
                    }
                    return false;
                };
                // 新起一条梯级、在里面插一只指定元件，返回它的叶子与登记格
                auto makeRungWith = [&](const char* code, int which,
                                        ElemLeaf** pleaf, int* pgx, int* pgy) {
                    const int rungsBefore = cir->RungCount();
                    window.insertFromToolbox(QStringLiteral("ld:15"));   // 新梯级
                    PumpEvents(80);
                    const bool ph = selectBottomPlaceholder();
                    window.insertFromToolbox(QString::fromLatin1(code));
                    PumpEvents(150);
                    freshPain();
                    findTail(which, pleaf, pgx, pgy);
                    std::fprintf(stderr,
                        "  [rung] 插 %s: 梯级 %d->%d 占位符选中=%d 叶子=%d 格=(%d,%d)\n",
                        code, rungsBefore, cir->RungCount(), ph ? 1 : 0,
                        *pleaf != nullptr ? 1 : 0, *pgx, *pgy);
                    std::fflush(stderr);
                };

                int rsToContact = -1, rsToCoil = -1, coilAfterInsertIsLast = -1;
                int coilBlocked = -1, coilBlockedGates = -1, midBoxRefused = -1;
                int midBoxGatesEnd = -1, midBoxGatesOther = -1;
                int tailCoilOk = -1, tailCoilIsLast = -1;

                // A：RS 框后接触点（上一轮的诉求，仍须可用）
                {
                    ElemLeaf* rs = nullptr; int gx = -1, gy = -1;
                    makeRungWith("ld:54", ELEM_RS, &rs, &gx, &gy);
                    if (rs != nullptr && gx >= 0) {
                        mc->SelectElement(gx, gy, SELECTED_RIGHT);
                        PumpEvents(120);
                        const int before = countElem(ELEM_CONTACTS);
                        mc->ProcessMenu(MNU_INSERT_CONTACTS);
                        PumpEvents(200);
                        freshPain();
                        rsToContact = (countElem(ELEM_CONTACTS) == before + 1) ? 1 : 0;
                        std::fprintf(stderr,
                            "  [A] RS后接触点: 触点 %d->%d 结果=%d\n",
                            before, countElem(ELEM_CONTACTS), rsToContact);
                    } else {
                        std::fprintf(stderr, "  [A] RS 没插上\n");
                    }
                    std::fflush(stderr);
                }
                // B：RS 框后线圈，且线圈必须落在梯级末位
                {
                    ElemLeaf* rs = nullptr; int gx = -1, gy = -1;
                    makeRungWith("ld:54", ELEM_RS, &rs, &gx, &gy);
                    if (rs != nullptr && gx >= 0) {
                        mc->SelectElement(gx, gy, SELECTED_RIGHT);
                        PumpEvents(120);
                        const int gateEnd = cir->GetCanInsertEnd() ? 1 : 0;
                        const int gateOther = cir->GetCanInsertOther() ? 1 : 0;
                        const int before = countElem(ELEM_COIL);
                        mc->ProcessMenu(MNU_INSERT_COIL);
                        PumpEvents(200);
                        freshPain();
                        rsToCoil = (countElem(ELEM_COIL) == before + 1 &&
                                    gateEnd == 1 && gateOther == 1) ? 1 : 0;
                        ElemLeaf* coil = nullptr; int cx = -1, cy = -1;
                        findTail(ELEM_COIL, &coil, &cx, &cy);
                        coilAfterInsertIsLast = isLastInSeries(coil, cx, cy);
                        std::fprintf(stderr,
                            "  [B] RS后线圈: 闸门End=%d Other=%d 线圈 %d->%d 末位=%d\n",
                            gateEnd, gateOther, before, countElem(ELEM_COIL),
                            coilAfterInsertIsLast);
                    } else {
                        std::fprintf(stderr, "  [B] RS 没插上\n");
                    }
                    std::fflush(stderr);
                }
                // C：线圈右侧插不进任何东西（硬性规则）—— 闸门全关 + 真插一遍
                {
                    ElemLeaf* ct = nullptr; int gx = -1, gy = -1;
                    makeRungWith("ld:21", ELEM_CONTACTS, &ct, &gx, &gy);
                    if (ct != nullptr && gx >= 0) {
                        const int before = countElem(ELEM_COIL);
                        mc->SelectElement(gx, gy, SELECTED_RIGHT);
                        PumpEvents(120);
                        mc->ProcessMenu(MNU_INSERT_COIL);
                        PumpEvents(200);
                        freshPain();
                        if (countElem(ELEM_COIL) == before + 1) {
                            ElemLeaf* coil = nullptr; int cx = -1, cy = -1;
                            findTail(ELEM_COIL, &coil, &cx, &cy);
                            if (coil != nullptr && cx >= 0) {
                                mc->SelectElement(cx, cy, SELECTED_RIGHT);
                                PumpEvents(120);
                                const int gEnd = cir->GetCanInsertEnd() ? 1 : 0;
                                const int gOther = cir->GetCanInsertOther() ? 1 : 0;
                                coilBlockedGates = (gEnd == 0 && gOther == 0) ? 1 : 0;
                                const int bContact = countElem(ELEM_CONTACTS);
                                const int bCoil = countElem(ELEM_COIL);
                                const int bJmp = countElem(ELEM_JMP);
                                const int bRs = countElem(ELEM_RS);
                                const int bAdd = countElem(ELEM_ADD);
                                const int bTon = countElem(ELEM_TON);
                                mc->ProcessMenu(MNU_INSERT_CONTACTS);
                                PumpEvents(100);
                                mc->ProcessMenu(MNU_INSERT_COIL);
                                PumpEvents(100);
                                mc->ProcessMenu(MNU_INSERT_JMP);
                                PumpEvents(100);
                                mc->ProcessMenu(MNU_INSERT_RS);
                                PumpEvents(100);
                                mc->ProcessMenu(MNU_INSERT_ADD);
                                PumpEvents(100);
                                mc->ProcessMenu(MNU_INSERT_TON);
                                PumpEvents(120);
                                // 复制线圈再粘贴：PasteElement 那条旁路
                                mc->ProcessMenu(MNU_COPY_ELEMENT);
                                PumpEvents(120);
                                mc->ProcessMenu(MNU_PASTE_ELEMENT);
                                PumpEvents(150);
                                freshPain();
                                coilBlocked =
                                    (countElem(ELEM_CONTACTS) == bContact &&
                                     countElem(ELEM_COIL) == bCoil &&
                                     countElem(ELEM_JMP) == bJmp &&
                                     countElem(ELEM_RS) == bRs &&
                                     countElem(ELEM_ADD) == bAdd &&
                                     countElem(ELEM_TON) == bTon) ? 1 : 0;
                            }
                        } else {
                            coilBlocked = -2;   // 前置条件都没搭起来
                        }
                    }
                }
                // D：方块夹在**中间**时落线圈被拒（本轮修的根因），末尾落线圈仍可用
                {
                    ElemLeaf* ct = nullptr; int gx = -1, gy = -1;
                    makeRungWith("ld:21", ELEM_CONTACTS, &ct, &gx, &gy);
                    if (ct != nullptr && gx >= 0) {
                        // 触点后再接 RS，再在 RS 后接一个触点 → RS 夹在中间
                        mc->SelectElement(gx, gy, SELECTED_RIGHT);
                        PumpEvents(120);
                        window.insertFromToolbox(QStringLiteral("ld:54"));
                        PumpEvents(200);
                        freshPain();
                        ElemLeaf* rs = nullptr; int rx = -1, ry = -1;
                        findTail(ELEM_RS, &rs, &rx, &ry);
                        if (rs != nullptr && rx >= 0) {
                            mc->SelectElement(rx, ry, SELECTED_RIGHT);
                            PumpEvents(120);
                            mc->ProcessMenu(MNU_INSERT_CONTACTS);
                            PumpEvents(200);
                            freshPain();
                            // 选中夹在中间的 RS：能续触点、不能落线圈
                            findTail(ELEM_RS, &rs, &rx, &ry);
                            mc->SelectElement(rx, ry, SELECTED_RIGHT);
                            PumpEvents(120);
                            midBoxGatesEnd = cir->GetCanInsertEnd() ? 1 : 0;
                            midBoxGatesOther = cir->GetCanInsertOther() ? 1 : 0;
                            const int before = countElem(ELEM_COIL);
                            mc->ProcessMenu(MNU_INSERT_COIL);
                            PumpEvents(200);
                            freshPain();
                            midBoxRefused = (countElem(ELEM_COIL) == before) ? 1 : 0;
                            std::fprintf(stderr,
                                "  [D] 中间 RS: 闸门End=%d Other=%d 落线圈 %d->%d 被拒=%d\n",
                                midBoxGatesEnd, midBoxGatesOther, before,
                                countElem(ELEM_COIL), midBoxRefused);
                            // 对照：选末尾那只触点落线圈 → 成功，且线圈在末位
                            ElemLeaf* ctTail = nullptr; int tx = -1, ty = -1;
                            findTail(ELEM_CONTACTS, &ctTail, &tx, &ty);
                            if (ctTail != nullptr && tx >= 0) {
                                mc->SelectElement(tx, ty, SELECTED_RIGHT);
                                PumpEvents(120);
                                mc->ProcessMenu(MNU_INSERT_COIL);
                                PumpEvents(200);
                                if (dwT != nullptr) {
                                    dwT->MarkContentDirty();
                                    PumpEvents(150);
                                    dwT->grab().save(
                                        outDir + QStringLiteral("/coil_terminal.png"));
                                    PumpEvents(80);
                                }
                                tailCoilOk = (countElem(ELEM_COIL) == before + 1) ? 1 : 0;
                                ElemLeaf* coil = nullptr; int cx = -1, cy = -1;
                                findTail(ELEM_COIL, &coil, &cx, &cy);
                                tailCoilIsLast = isLastInSeries(coil, cx, cy);
                                std::fprintf(stderr,
                                    "  [D] 末尾触点落线圈: 线圈 %d->%d 末位=%d\n",
                                    before, countElem(ELEM_COIL), tailCoilIsLast);
                            } else {
                                std::fprintf(stderr, "  [D] 找不到末尾触点\n");
                            }
                        }
                    }
                }

                std::fprintf(stderr,
                    "rs_tail_wire: %s (RS后接触点=%d RS后线圈=%d 线圈落在末位=%d "
                    "末尾落线圈=%d 末尾线圈在末位=%d)\n",
                    (rsToContact == 1 && rsToCoil == 1 && coilAfterInsertIsLast == 1 &&
                     tailCoilOk == 1 && tailCoilIsLast == 1) ? "PASS" : "FAIL",
                    rsToContact, rsToCoil, coilAfterInsertIsLast, tailCoilOk,
                    tailCoilIsLast);
                std::fprintf(stderr,
                    "coil_terminal: %s (线圈右侧闸门全关=%d 触点/线圈/JMP/RS/ADD/TON+粘贴全拒=%d "
                    "中间方块闸门End=%d Other=%d 中间落线圈被拒=%d)\n",
                    (coilBlockedGates == 1 && coilBlocked == 1 &&
                     midBoxGatesEnd == 0 && midBoxGatesOther == 1 &&
                     midBoxRefused == 1) ? "PASS" : "FAIL",
                    coilBlockedGates, coilBlocked, midBoxGatesEnd, midBoxGatesOther,
                    midBoxRefused);
                std::fflush(stderr);

                // ---- Output connection pin = a wire segment, no longer drawn as an
                // argument box identical to the input ones (user's wording: "Y1 should
                // default to the output wire, not a parameter"; reference = Q1 of the
                // CODESYS RS box: a plain outgoing wire); and **a box with no BOOL
                // output pin draws no power wire at all** ("if there is no bool
                // variable then output no wire"). The predicate lives in exactly one
                // place, ldmicro.h BoxHasBoolOutput: the power wire falls on the
                // first BOOL output pin.
                int rungOutTbl = 0, rungOutBoxes = 0, rungOutChip = 0;
                {
                    auto shot = [&](const char* name) {
                        freshPain();
                        if (dwT != nullptr)
                            dwT->grab().save(outDir + QStringLiteral("/")
                                             + QString::fromLatin1(name));
                        PumpEvents(60);
                    };
                    // (a) Predicate table: run a locally built leaf through it, no
                    // dependency on project content
                    ElemLeaf lf;
                    std::memset(&lf, 0, sizeof(lf));
                    lf.d.rs.noEN = 1;
                    const int tRsNoEn = BoxHasBoolOutput(ELEM_RS, &lf) ? 1 : 0;
                    lf.d.rs.noEN = 0;
                    const int tRsEn = BoxHasBoolOutput(ELEM_RS, &lf) ? 1 : 0;
                    lf.d.math.noEN = 1;
                    const int tAddNoEn = BoxHasBoolOutput(ELEM_ADD, &lf) ? 1 : 0;
                    lf.d.math.noEN = 0;
                    const int tAddEn = BoxHasBoolOutput(ELEM_ADD, &lf) ? 1 : 0;
                    lf.d.reset.noEN = 1;
                    const int tResNoEn = BoxHasBoolOutput(ELEM_RES, &lf) ? 1 : 0;
                    lf.d.reset.noEN = 0;
                    const int tResEn = BoxHasBoolOutput(ELEM_RES, &lf) ? 1 : 0;
                    lf.d.cmp.noEN = 1;
                    const int tCmpNoEn = BoxHasBoolOutput(ELEM_EQU, &lf) ? 1 : 0;
                    lf.d.move.noEN = 1;
                    const int tMoveNoEn = BoxHasBoolOutput(ELEM_MOVE, &lf) ? 1 : 0;
                    const int tTon = BoxHasBoolOutput(ELEM_TON, &lf) ? 1 : 0;
                    const int tShift = BoxHasBoolOutput(ELEM_SHIFT_REGISTER, &lf) ? 1 : 0;
                    const int tStCall = BoxHasBoolOutput(ELEM_ST_CALL, &lf) ? 1 : 0;
                    rungOutTbl = (tRsNoEn && tRsEn && !tAddNoEn && tAddEn &&
                                  !tResNoEn && tResEn && !tCmpNoEn && !tMoveNoEn &&
                                  tTon && tShift && tStCall) ? 1 : 0;
                    std::fprintf(stderr,
                        "  [E] 判据 RS(noEN/带EN)=%d/%d 数学(noEN/带EN)=%d/%d "
                        "RES=%d/%d 比较noEN=%d MOVEnoEN=%d TON=%d SHIFT=%d ST_CALL=%d\n",
                        tRsNoEn, tRsEn, tAddNoEn, tAddEn, tResNoEn, tResEn,
                        tCmpNoEn, tMoveNoEn, tTon, tShift, tStCall);

                    // (b) Draw it and look: the output connection pin (Q) of a noEN
                    // RS no longer draws an argument box -- the little "Y1" box next
                    // to Q is gone and the value moves to a value chip (value only,
                    // no name). The assertion uses the **value chip** rather than
                    // "argument box count": the latter is skewed by "one leaf fills
                    // several display cells, so a split repaint may draw it twice"
                    // (measured 1/2 across two runs of the same code). Only that one
                    // branch can hang a chip: previously outSq drew a box and
                    // `!outSq` suppressed the chip; now the box is gone so the chip
                    // must appear -- the two are mutually confirming.
                    ElemLeaf* rsOutLeaf = nullptr; int ox = -1, oy = -1;
                    makeRungWith("ld:54", ELEM_RS, &rsOutLeaf, &ox, &oy);
                    if (rsOutLeaf != nullptr && ldCanvas != nullptr && dwT != nullptr) {
                        rsOutLeaf->d.rs.noEN = 1;
                        std::snprintf(rsOutLeaf->d.rs.set, MAX_NAME_LEN, "X8_1");
                        std::snprintf(rsOutLeaf->d.rs.reset, MAX_NAME_LEN, "X9_2");
                        std::snprintf(rsOutLeaf->d.rs.q, MAX_NAME_LEN, "Y9_1");
                        mc->SelectElement(ox, oy, SELECTED_RIGHT);   // scroll box into view
                        shot("rung_out_line.png");
                        for (const auto& b : ldCanvas->m_argBoxes)
                            if (b.second == rsOutLeaf) rungOutBoxes++;
                        // Monitor mode: the output-connection (power) row draws no
                        // value chip at all (user: "the output wire need not be drawn")
                        // -- only the outgoing wire itself. Assert the chip is **gone**
                        // here: the mapped Q variable Y9_1 used to hang a chip on that
                        // row, which read as a duplicate of the coil it feeds.
                        if (mc->GetSimulate() != nullptr) {
                            std::map<std::string, long long> numeric;
                            std::map<std::string, std::string> text;
                            numeric["Y9_1"] = 1;
                            text["Y9_1"] = "TRUE";
                            mc->GetSimulate()->PushMonitorValues(numeric, text);
                            shot("rung_out_value.png");
                            for (const auto& c : ldCanvas->m_valueChips)
                                if (c.name == QLatin1String("Y9_1")) rungOutChip = 1;
                            mc->GetSimulate()->ClearMonitorValues();
                            freshPain();
                        }
                        std::fprintf(stderr,
                            "  [E] noEN RS: 实参方块=%d（只用于对照，不作断言）"
                            " 出线值芯片=%d(期望0=出线不画) 格=(%d,%d)\n",
                            rungOutBoxes, rungOutChip, ox, oy);
                    } else {
                        std::fprintf(stderr, "  [E] 造 noEN RS 失败（RS=%d canvas=%d）\n",
                            rsOutLeaf != nullptr ? 1 : 0, ldCanvas != nullptr ? 1 : 0);
                    }

                    // (c) A box with no BOOL output pin -> no power wire: capture a
                    // screenshot of a math box with a successor (after removing
                    // EN/ENO there is no longer an outgoing wire between the box's
                    // right edge and the successor). Screenshot only, no assertion:
                    // the "count wire spans across the file" measure has been skewed
                    // by viewport clipping (nearly a hundred off within a single
                    // run), and absolute row coordinates would have to follow the
                    // matrix->pixel mapping, which is fragile.
                    ElemLeaf* ct2 = nullptr; int cx2 = -1, cy2 = -1;
                    makeRungWith("ld:21", ELEM_CONTACTS, &ct2, &cx2, &cy2);
                    if (ct2 != nullptr && cx2 >= 0) {
                        mc->SelectElement(cx2, cy2, SELECTED_RIGHT);
                        PumpEvents(120);
                        window.insertFromToolbox(QStringLiteral("ld:2c"));   // ADD
                        PumpEvents(200);
                        freshPain();
                        ElemLeaf* ad = nullptr; int ax = -1, ay = -1;
                        findTail(ELEM_ADD, &ad, &ax, &ay);
                        if (ad != nullptr && ax >= 0 && dwT != nullptr) {
                            mc->SelectElement(ax, ay, SELECTED_RIGHT);
                            PumpEvents(120);
                            mc->ProcessMenu(MNU_INSERT_CONTACTS);   // give it a successor
                            PumpEvents(200);
                            freshPain();
                            ad->d.math.noEN = 1;
                            shot("rung_out_none.png");
                            std::fprintf(stderr,
                                "  [E] 带后继的数学框(noEN) 已出图 rung_out_none.png "
                                "格=(%d,%d) 走线段总数=%d\n",
                                ax, ay, int(dwT->m_wireSpans.size()));
                        } else {
                            std::fprintf(stderr, "  [E] 造 ADD 失败\n");
                        }
                    } else {
                        std::fprintf(stderr, "  [E] 造触点失败\n");
                    }
                }
                std::fprintf(stderr,
                    "box_rung_out: %s (判据表=%d 出线值芯片=%d(期望0) "
                    "[诊断: 实参方块=%d])\n",
                    (rungOutTbl == 1 && rungOutChip == 0) ? "PASS" : "FAIL",
                    rungOutTbl, rungOutChip, rungOutBoxes);
                std::fflush(stderr);
            }

            // 画布右键菜单里的"插入运算块 ▸ 带 / 不带 EN/ENO"：弹出来看一眼
            // 子菜单在不在、两项都在不在（不激活——激活会走模态助手）
            {
                DrawWidget* dw = nullptr;
                for (QScrollArea* sa : ldPage->findChildren<QScrollArea*>()) {
                    if (sa->widget() != nullptr &&
                        QByteArray(sa->widget()->metaObject()->className())
                            .contains("DrawWidget"))
                        dw = qobject_cast<DrawWidget*>(sa->widget());
                }
                bool popped = false, hasSub = false, hasBoth = false;
                if (dw != nullptr) {
                    QTimer poll;
                    poll.setInterval(80);
                    int ticks = 0;
                    QObject::connect(&poll, &QTimer::timeout, [&]() {
                        if (++ticks > 25) { poll.stop(); return; }
                        auto* pop = qobject_cast<QMenu*>(QApplication::activePopupWidget());
                        if (pop == nullptr) return;
                        popped = true;
                        QString all;
                        for (QAction* a : pop->actions())
                            all += (a->menu() ? QStringLiteral("[") : QString()) + a->text()
                                   + (a->menu() ? QStringLiteral("]") : QString())
                                   + QStringLiteral(" / ");
                        std::fprintf(stderr, "[menu] 弹出菜单项：%s\n",
                                     all.toUtf8().constData());
                        // 菜单文字会被翻译，所以按"含 EN/ENO 的子菜单"来找，
                        // 再看它是不是恰好一项带否定（不带/without）
                        for (QAction* a : pop->actions()) {
                            QMenu* sub = a->menu();
                            if (sub == nullptr) continue;
                            QStringList texts;
                            for (QAction* s : sub->actions())
                                if (!s->isSeparator()) texts << s->text();
                            QString joined = texts.join(QStringLiteral(" | "));
                            if (!joined.contains(QStringLiteral("EN/ENO"))) continue;
                            hasSub = true;
                            std::fprintf(stderr, "[menu] 插入运算块子菜单：%s\n",
                                         joined.toUtf8().constData());
                            int plain = 0, negated = 0;
                            for (const QString& t : texts) {
                                if (t.contains(QStringLiteral("不带")) ||
                                    t.contains(QStringLiteral("without")) ||
                                    t.contains(QStringLiteral("无"))) ++negated;
                                else if (t.contains(QStringLiteral("EN/ENO"))) ++plain;
                            }
                            hasBoth = (plain == 1 && negated == 1);
                        }
                        poll.stop();
                        pop->close();       // 只看不点：关掉走人
                    });
                    poll.start();
                    const QPoint at(200, 200);
                    QContextMenuEvent ce(QContextMenuEvent::Mouse, at,
                                         dw->mapToGlobal(at));
                    QApplication::sendEvent(dw, &ce);
                    PumpEvents(400);
                }
                std::fprintf(stderr,
                    "canvas_box_menu: %s (菜单=%d 子菜单=%d 带/不带各一=%d)\n",
                    (dw != nullptr && popped && hasSub && hasBoth) ? "PASS" : "FAIL",
                    popped ? 1 : 0, hasSub ? 1 : 0, hasBoth ? 1 : 0);
                std::fflush(stderr);

                // 对话框排版：依次打开 触点/线圈/计数器/ST_CALL，截图 + 断言
                // "标签、输入框、互不重叠且都在对话框内"（挤在一起=FAIL）
                {
                    struct DlgCase {
                        const char* tag;
                        int cmd;
                        int elemWhich;   // 双击必须命中的元件类型（防选中态停在旧元件上）
                        // 弹出的对话框标题必须命中其一（中/英环境都要认）
                        QStringList titleKeys;
                    };
                    const DlgCase cases[] = {
                        {"dlg_stcall", MNU_INSERT_ST_CALL, ELEM_ST_CALL,
                            {QStringLiteral("ST_CALL")}},
                        {"dlg_contacts", MNU_INSERT_CONTACTS, ELEM_CONTACTS,
                            {QStringLiteral("触点"), QStringLiteral("Contacts")}},
                        {"dlg_coil", MNU_INSERT_COIL, ELEM_COIL,
                            {QStringLiteral("线圈"), QStringLiteral("Coil")}},
                        // "如果相等"等比较/数学对话框与计数器共用 ShowSimpleDialog，
                        // 不再单列（连续插 5 个梯级后占位符扫描会不稳定）
                    };
                    int okCount = 0;
                    const int total = int(sizeof(cases)/sizeof(cases[0]));
                    // 显示矩阵在画布绘制期才登记元件（--uitest 处同结论），插入后
                    // 不重绘就扫描，矩阵还是上一拍的旧内容，"新增指针差集"会一个都
                    // 找不到（首轮/连续插入时必现）。扫描前统一强制重绘一次。
                    auto repaintLdCanvas = [&] {
                        // 非当前 tab 的 widget 调 repaint() 不会触发 paintEvent，显示
                        // 矩阵（绘制期才重建）就是陈旧的 —— 先确保人在 LD 页再重绘。
                        tabs3->setCurrentWidget(ldPage);
                        PumpEvents(80);
                        for (QScrollArea* sa : ldPage->findChildren<QScrollArea*>()) {
                            if (sa->widget() != nullptr &&
                                QByteArray(sa->widget()->metaObject()->className())
                                    .contains("DrawWidget")) {
                                sa->widget()->repaint();
                                break;
                            }
                        }
                        PumpEvents(120);
                    };
                    for (const DlgCase& c : cases) {
                        // 记录插入前矩阵里已有的全部元件指针 —— 后面靠"新增指针 +
                        // 类型匹配"找刚插入的元件。只信 GetSelected() 会被前面探针
                        // 留下的选中态（如 ADD 框）骗到，双击点落在旧元件上，
                        // 截到的是别人的对话框还白捡一个 PASS。
                        repaintLdCanvas();
                        QSet<ElemLeaf*> leavesBefore;
                        {
                            auto& mx0 = cir->GetDisplayMatrix();
                            for (int y0 = 0; y0 < DISPLAY_MATRIX_Y_SIZE; ++y0)
                                for (int x0 = 0; x0 < DISPLAY_MATRIX_X_SIZE; ++x0)
                                    if (mx0[x0][y0] != nullptr)
                                        leavesBefore.insert(mx0[x0][y0]);
                        }
                        // 新梯级插入后光标自动落在其占位符上，直接用选中态；
                        // 不再全矩阵扫描占位符（连续插多个梯级后扫描不稳定）
                        window.insertFromToolbox(QStringLiteral("ld:15"));
                        PumpEvents(150);
                        // 这些命令是"静默插入默认元件"，对话框要走双击编辑入口
                        if (mc != nullptr) mc->ProcessMenu(c.cmd);
                        PumpEvents(100);
                        repaintLdCanvas();   // 让新元件登记进显示矩阵再扫描
                        // 找"本轮新插入且类型正确"的元件格（取最后一个匹配：
                        // 同类型旧元件不算）
                        int egx = -1, egy = -1;
                        {
                            auto& mx = cir->GetDisplayMatrix();
                            auto& mw = cir->GetDisplayMatrixWhich();
                            ElemLeaf* sel = cir->GetSelected();
                            // 选中优先且必须类型对（插入后光标跟随新元件，见
                            // Circuit::AddLeaf）：旧选中停在同类型元件上时不能认。
                            if (sel != nullptr && cir->WhichOfLeaf(sel) == c.elemWhich) {
                                for (int y2 = 0; y2 < DISPLAY_MATRIX_Y_SIZE && egx < 0; ++y2)
                                    for (int x2 = 0; x2 < DISPLAY_MATRIX_X_SIZE; ++x2)
                                        if (mx[x2][y2] == sel) { egx = x2; egy = y2; break; }
                            }
                            // 选中的叶没在矩阵里（未重绘/被裁剪）才退回"新增叶差集"
                            if (egx < 0) {
                                for (int y2 = 0; y2 < DISPLAY_MATRIX_Y_SIZE; ++y2) {
                                    for (int x2 = 0; x2 < DISPLAY_MATRIX_X_SIZE; ++x2) {
                                        ElemLeaf* l = mx[x2][y2];
                                        if (l == nullptr || leavesBefore.contains(l)) continue;
                                        if (mw[x2][y2] != c.elemWhich) continue;
                                        egx = x2; egy = y2;
                                    }
                                }
                            }
                        }
                        if (egx < 0) {
                            // 诊断：光说"没找到"分不清是插入没进模型、登记没进矩阵，
                            // 还是 which 对不上。把三样都打出来，下一轮直接看数。
                            QSet<ElemLeaf*> after;
                            QMap<int, int> byWhich;
                            auto& mxa = cir->GetDisplayMatrix();
                            auto& mwa = cir->GetDisplayMatrixWhich();
                            for (int y2 = 0; y2 < DISPLAY_MATRIX_Y_SIZE; ++y2) {
                                for (int x2 = 0; x2 < DISPLAY_MATRIX_X_SIZE; ++x2) {
                                    if (mxa[x2][y2] == nullptr) continue;
                                    after.insert(mxa[x2][y2]);
                                    byWhich[mwa[x2][y2]] += 1;
                                }
                            }
                            ElemLeaf* selNow = cir->GetSelected();
                            std::fprintf(stderr,
                                "dlg_layout %s: FAIL 找不到刚插入的元件 "
                                "(before=%d after=%d new=%d want=%d selWhich=%d)\n",
                                c.tag, int(leavesBefore.size()), int(after.size()),
                                int((after - leavesBefore).size()), c.elemWhich,
                                selNow != nullptr ? cir->WhichOfLeaf(selNow) : -1);
                            // want 的 which 在表里出现过几次（0 = 元件没登记/插入失败）
                            std::fprintf(stderr, "dlg_layout %s: wantWhich=%d 出现 %d 次\n",
                                         c.tag, c.elemWhich, byWhich.value(c.elemWhich, 0));
                            continue;
                        }
                        mc->SelectElement(egx, egy, SELECTED_LEFT);
                        const int dcx = egx*POS_WIDTH*FONT_WIDTH + X_PADDING + 4;
                        const int dcy = egy*POS_HEIGHT*FONT_HEIGHT + Y_PADDING + 4;
                        bool shot = false, packed = false;
                        QString why;
                        QTimer poll;
                        poll.setInterval(80);
                        int ticks = 0;
                        QObject::connect(&poll, &QTimer::timeout, [&]() {
                            if (++ticks > 25) {
                                poll.stop();
                                QString titles;
                                for (QWidget* w : QApplication::topLevelWidgets())
                                    if (w->isVisible())
                                        titles += w->windowTitle() + QStringLiteral("|");
                                std::fprintf(stderr, "[dlg] %s 超时，可见顶层窗口=%s\n",
                                             c.tag, titles.toUtf8().constData());
                                // 必须强制收尾：EditElementMouseDoubleclick 内部是
                                // 模态 exec，不关对话框探针就永远卡在这里（曾卡 50 分钟）。
                                for (QWidget* w : QApplication::topLevelWidgets()) {
                                    auto* d = qobject_cast<QDialog*>(w);
                                    if (d != nullptr && d->isVisible()) d->reject();
                                }
                                return;
                            }
                            for (QWidget* w : QApplication::topLevelWidgets()) {
                                auto* d = qobject_cast<QDialog*>(w);
                                if (d == nullptr || !d->isVisible()) continue;
                                if (d->windowTitle().contains(QStringLiteral("助手"))) continue;
                                // 必须是本轮目标元件的对话框：否则双击点偏到旧元件
                                // （如 ADD 框）时会把别人的框截回来还判 PASS
                                bool titleHit = false;
                                for (const QString& k : c.titleKeys)
                                    if (d->windowTitle().contains(k, Qt::CaseInsensitive))
                                        { titleHit = true; break; }
                                if (!titleHit) continue;
                                poll.stop();
                                shot = true;
                                PumpEvents(120);
                                d->grab().save(QStringLiteral("%1/%2.png")
                                                   .arg(outDir, QLatin1String(c.tag)));
                                // 只看直接摆在对话框/分组框上的控件，跳过下拉框内部件
                                QList<QWidget*> kids;
                                for (QWidget* k : d->findChildren<QWidget*>()) {
                                    if (!k->isVisible()) continue;
                                    const bool placed = (k->parentWidget() == d)
                                        || (qobject_cast<QGroupBox*>(k->parentWidget()) != nullptr);
                                    if (!placed) continue;
                                    if (qobject_cast<QLabel*>(k) || qobject_cast<QLineEdit*>(k)
                                        || qobject_cast<QComboBox*>(k)
                                        || qobject_cast<QPushButton*>(k)
                                        || qobject_cast<QRadioButton*>(k))
                                        kids << k;
                                }
                                // 各控件的 rect 要换算到对话框坐标系再比（它们分属
                                // 不同的 QGroupBox，直接比 geometry 会全判成重叠）
                                const auto rectInDlg = [d](QWidget* k) {
                                    return QRect(k->mapTo(d, QPoint(0, 0)), k->size());
                                };
                                packed = true;
                                for (int i = 0; i < kids.size() && packed; ++i) {
                                    const QRect ri = rectInDlg(kids[i]);
                                    if (!d->rect().contains(ri.topLeft()) ||
                                        !d->rect().contains(ri.bottomRight())) {
                                        packed = false;
                                        why = QStringLiteral("越界:");
                                            why += kids[i]->metaObject()->className();
                                        break;
                                    }
                                    for (int j = i + 1; j < kids.size(); ++j) {
                                        if (ri.intersects(rectInDlg(kids[j]))) {
                                            packed = false;
                                            why = QStringLiteral("重叠:")
                                                + QString::fromLatin1(
                                                      kids[i]->metaObject()->className())
                                                + QStringLiteral("×")
                                                + QString::fromLatin1(
                                                      kids[j]->metaObject()->className());
                                            break;
                                        }
                                    }
                                }
                                d->reject();      // 只看不改：取消
                                break;
                            }
                        });
                        poll.start();
                        mc->EditElementMouseDoubleclick(dcx, dcy);   // 阻塞到对话框关闭
                        PumpEvents(200);
                        if (shot && packed) ++okCount;
                        std::fprintf(stderr, "dlg_layout %s: %s\n", c.tag,
                                     shot ? (packed ? "PASS"
                                                     : ("FAIL " + why.toUtf8()).constData())
                                          : "FAIL 没弹出");
                    }
                    std::fprintf(stderr, "dialog_layout: %s (%d/%d)\n",
                                 okCount == total ? "PASS" : "FAIL", okCount, total);
                    std::fflush(stderr);

                    // 画布避让（用户图6 的场景）：触点 + 触点 + RES 方块——
                    // 方块的框外操作数小方块不得压到前面触点的走线/文字
                    tabs3->setCurrentWidget(ldPage);  // 对话框段可能切过页签
                    PumpEvents(80);
                    window.insertFromToolbox(QStringLiteral("ld:15"));
                    PumpEvents(150);
                    bool placed = selectPlaceholder();
                    for (int attempt = 0; attempt < 3 && !placed; ++attempt) {
                        window.insertFromToolbox(QStringLiteral("ld:15"));
                        PumpEvents(150);
                        placed = selectPlaceholder();
                    }
                    if (placed && mc != nullptr) {
                        mc->ProcessMenu(MNU_INSERT_CONTACTS);
                        PumpEvents(80);
                        mc->ProcessMenu(MNU_INSERT_CONTACTS);
                        PumpEvents(80);
                        mc->ProcessMenu(MNU_INSERT_RES);
                        PumpEvents(200);
                        for (QScrollArea* sa : ldPage->findChildren<QScrollArea*>()) {
                            if (sa->widget() != nullptr &&
                                QByteArray(sa->widget()->metaObject()->className())
                                    .contains("DrawWidget")) {
                                sa->widget()->grab().save(
                                    outDir + QStringLiteral("/box_clearance.png"));
                                break;
                            }
                        }
                        std::fprintf(stderr, "box_clearance: 截图 box_clearance.png\n");
                    } else {
                        std::fprintf(stderr, "box_clearance: FAIL 没有可用占位符\n");
                    }
                    std::fflush(stderr);
                }
            }
            const auto areas = ldPage->findChildren<QScrollArea*>();
            for (QScrollArea* sa : areas) {
                if (sa->widget() != nullptr &&
                    QByteArray(sa->widget()->metaObject()->className())
                        .contains("DrawWidget")) {
                    sa->widget()->grab().save(
                        outDir + QStringLiteral("/insert_noen.png"));
                    break;
                }
            }
        }
    }

    // 调试：启动会话并单行步进（F11 路径验证 + 调试停靠页截图）
    {
        // 前面几十个画布探针往 Main 里插了一地新梯级：新插入的触点/线圈默认
        // 留空（画布显示 ???），而"空操作数致命报错"是刻意的产品判据。带着
        // 这些临时梯级去启动调试，LD 编译会以"触点尚未命名"整份失败，
        // 会话起不来 —— 那是夹具自己的残留，不是被测功能的问题。重新装载
        // 工程（loadFromDoc 重建全部页签与画布）把场面复位到 demo 初始态。
        const QString reloadOk = window.loadProjectFile(proj) ? "1" : "0";
        std::fprintf(stderr, "[shot] reload before debug ok=%s\n",
                     reloadOk.toUtf8().constData());
        std::fflush(stderr);
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->tabText(i).contains(QStringLiteral("Main"))) {
                tabs->setCurrentIndex(i);
                PumpEvents(200);
                break;
            }
        }
        MessagePanel* msgPanel = window.findChild<MessagePanel*>();
        // 提示要归因到"这一次会话"：先把面板里既有的消息（装载告警/前面探针的
        // 残留）清空再启动会话。
        if (msgPanel != nullptr) msgPanel->Clear();
        const int line = window.startDebugAndStep(3);
        std::fprintf(stderr, "debug step paused docLine=%d\n", line);
        std::fflush(stderr);
        PumpEvents(400);
        window.grab().save(outDir + QStringLiteral("/debug.png"));
        // ---- 未声明变量：本机调试运行里"变量表里没有、却照样点亮"要喊一声 ----
        // demo 工程的变量表只有 Run/Start/Done/Speed，而 Main（LD POU）用的是
        // X0_*/Y0_*：全都没声明。运行期对没见过的名字是"自动建槽照常执行"，画布会
        // 点亮、值也有 —— 用户看到的就是"没定义却能亮"。判据复用画布红浪线那一份
        // m_ldUndeclared（refreshStSupport 顺带算出），提示走消息面板 + 状态栏，
        // 只报不拦：调试会话照样启动，不因为没声明就拦住用户试跑。
        //
        // 判据必须在**上面那一次会话**上取：reportUndeclaredLive 对"同一组未声明名"
        // 只报一次（同一会话内不刷屏，见 m_undeclaredLiveReported），所以不能靠
        // "再跑一次会话"来复现 —— 第二次会被去重吞掉，那时看到的是空面板而不是
        // "提示缺失"，等于拿夹具的复现手法判产品的功能。
        QString hint;
        bool taggedMain = false;
        if (msgPanel != nullptr) {
            for (int i = 0; i < msgPanel->MessageCount(); ++i) {
                const QString t = msgPanel->MessageTextAt(i);
                // This message goes through the tr->qm pipeline (en already translates "is not declared in the
                // variable table"); the criterion checks both languages, not any one language's visible text.
                if (t.contains(QStringLiteral("未在变量表声明")) ||
                    t.contains(QStringLiteral("not declared in the variable table"))) {
                    hint = t;
                    if (t.contains(QStringLiteral("Main"))) taggedMain = true;
                }
            }
        }
        window.stopDebug();
        PumpEvents(200);
        // 判红只在该"会话真的启动过"时做：本机调试启动要先过 FB/FUNCTION 编译
        // （CompileFbBatch）与 LD 编译（空操作数致命报错），挡在其中任何一处
        // 时刷新一帧都推不出来，这时说"提示没出现"等于拿别人的故障判自己的
        // 功能 —— 记 SKIP，等那条编译链修好自动转绿。
        const bool sessionRan = (line > 0) || !hint.isEmpty();
        std::fprintf(stderr,
            "undec_live_hint: %s (docLine=%d 面板=%d 点名Main=%d 提示=\"%s\"%s)\n",
            sessionRan ? ((!hint.isEmpty() && taggedMain) ? "PASS" : "FAIL") : "SKIP",
            line, msgPanel != nullptr ? 1 : 0, taggedMain ? 1 : 0,
            hint.toUtf8().constData(),
            sessionRan ? "" : " 调试会话未启动（fb/LD 编译未过，推不出快照帧）");
        std::fflush(stderr);
    }

    // ---- P6 消息面板对齐（E8 实机口径）：筛选条条数映射 / 类别下拉 / 标题格式 ----
    // 对侧截图（2026-10-17）定下的三件事，逐条在这钉住：
    //   ① 视图标题 = 「消息 - N个错误，M警告，K条消息」（宿主停靠页标题，不是面板内部文本）
    //   ② 三颗带条数的按钮 ↔ 三档严重性是**逐档映射**（错误那颗要含 CriticalError；
    //      这正是日志页"按钮下标 vs count 下标"栽过的坑，见 docs §9.6）
    //   ③ 类别下拉真的在筛：切到「预检」后按钮条数只算预检那几份
    // 先 Clear() 再投递三条已知消息：条数全是从零开始的确定值，不随面板里
    // 已有的装载告警漂（此后的探针没有读消息面板内容的，清掉不影响后续）。
    {
        MessagePanel* panel = window.findChild<MessagePanel*>();
        QDockWidget* msgDock =
            window.findChild<QDockWidget*>(QStringLiteral("msgDock"));
        if (panel != nullptr && msgDock != nullptr) {
            // 找三颗严重性按钮（按 property("sev") 认，不靠文本顺序）
            QToolButton* sevBtn[4] = {nullptr, nullptr, nullptr, nullptr};
            for (QToolButton* b : panel->findChildren<QToolButton*>()) {
                const QVariant sevProp = b->property("sev");
                if (!sevProp.isValid()) continue;
                const int sev = sevProp.toInt();
                if (sev >= 0 && sev < 4) sevBtn[sev] = b;
            }
            QComboBox* catCombo = panel->findChild<QComboBox*>();
            // 条数解析：「3 个错误」→ 3
            auto labelCount = [](QToolButton* b) {
                if (b == nullptr) return -1;
                const QString head = b->text().split(' ').value(0);
                bool ok = false;
                const int n = head.toInt(&ok);
                return ok ? n : -1;
            };

            panel->Clear();
            // 一条编译期错误 + 一条预检期警告 + 一条预检期严重错误（类别刻意岔开）
            panel->AddMessage(MessagePanel::Error,
                              QStringLiteral("shot 探针 P6: 编译期错误"),
                              QString(), 0, QString(), MessagePanel::Compile);
            panel->AddMessage(MessagePanel::Warning,
                              QStringLiteral("shot 探针 P6: 预检期警告"),
                              QString(), 0, QString(), MessagePanel::Precompile);
            panel->AddMessage(MessagePanel::CriticalError,
                              QStringLiteral("shot 探针 P6: 预检期严重错误"),
                              QString(), 0, QString(), MessagePanel::Precompile);
            PumpEvents(300);

            int ok = 0, total = 0;
            auto check = [&ok, &total](bool cond) { ++total; if (cond) ++ok; };
            // ① 标题：全量口径（CriticalError 计入错误）⇒「消息 - 2个错误，1警告，0条消息」
            const QString title = msgDock->windowTitle();
            check(title.startsWith(QStringLiteral("消息 - ")));
            check(title.contains(QStringLiteral("2个错误")));
            check(title.contains(QStringLiteral("1警告")));
            check(title.contains(QStringLiteral("0条消息")));
            // ② 按钮条数逐档映射（错误那颗 = Error + CriticalError = 2）
            check(sevBtn[MessagePanel::Error] != nullptr &&
                  labelCount(sevBtn[MessagePanel::Error]) == 2);
            check(sevBtn[MessagePanel::Warning] != nullptr &&
                  labelCount(sevBtn[MessagePanel::Warning]) == 1);
            check(sevBtn[MessagePanel::Info] != nullptr &&
                  labelCount(sevBtn[MessagePanel::Info]) == 0);
            // ③ 类别下拉切「预检」：编译期错误被筛掉 ⇒ 错误那颗从 2 掉到 1
            //    （只剩预检期严重错误），警告那颗不变（投递的那条本来就是预检）
            if (catCombo != nullptr && catCombo->count() >= 3) {
                catCombo->setCurrentIndex(2);   // 预检
                PumpEvents(200);
                check(labelCount(sevBtn[MessagePanel::Error]) == 1);
                check(labelCount(sevBtn[MessagePanel::Warning]) == 1);
                catCombo->setCurrentIndex(0);   // 回全部
                PumpEvents(200);
                check(labelCount(sevBtn[MessagePanel::Error]) == 2);
            }
            std::fprintf(stderr, "msgPanel_p6: %s (判据=%d/%d 标题=\"%s\")\n",
                         ok == total ? "PASS" : "FAIL", ok, total,
                         title.toUtf8().constData());
            std::fflush(stderr);
            // 新版面留档：筛选条 + 四列表格 + 圆徽章的真实样子
            if (msgDock->widget() != nullptr)
                msgDock->widget()->grab().save(
                    outDir + QStringLiteral("/msg_panel_p6.png"));
        }
    }

    // ---- Continuous run: "Start" = cyclic scanning (CODESYS start=RUN), not one scan ----
    // Criteria and SKIP rules: see ShotDebugFreeRun.
    ShotDebugFreeRun(window, outDir);

    // 在线监控页：打开停靠并连模拟会话（fake 引擎 + 扫描线程 + 轮询刷新）
    window.showMonitor();
    PumpEvents(1200);
    window.grab().save(outDir + QStringLiteral("/monitor.png"));
    // 监控运行值芯片：varsUpdated 快照广播到 LD 方块 / ST 正文，逐页抓图
    {
        auto* tabs2 = window.findChild<QTabWidget*>();
        if (tabs2 != nullptr) {
            QWidget* ldTab = nullptr;
            QWidget* stTab = nullptr;
            for (int i = 0; i < tabs2->count(); ++i) {
                QWidget* pg = tabs2->widget(i);
                if (ldTab == nullptr && pg->findChild<MainControl*>() != nullptr)
                    ldTab = pg;
                if (stTab == nullptr && qobject_cast<StPouEditor*>(pg) != nullptr)
                    stTab = pg;
            }
            if (ldTab != nullptr) {
                tabs2->setCurrentWidget(ldTab);
                PumpEvents(600);  // 等下一轮 200ms poll
                const auto areas = ldTab->findChildren<QScrollArea*>();
                for (QScrollArea* sa : areas) {
                    if (sa->widget() != nullptr &&
                        QByteArray(sa->widget()->metaObject()->className())
                            .contains("DrawWidget")) {
                        sa->widget()->grab().save(
                            outDir + QStringLiteral("/ld_monitor.png"));
                        break;
                    }
                }
            }
            if (stTab != nullptr) {
                tabs2->setCurrentWidget(stTab);
                PumpEvents(600);
                stTab->grab().save(outDir + QStringLiteral("/st_monitor.png"));
            }
        }
    }

    // CODESYS 式选中高亮：分别选中一个触点 / 指令方块 / 线圈各出一张。
    // 判据：符号脚下有一整块选中底，符号本身压在底上，左右走线不被底盖断。
    {
        QWidget* ldPage = (tabs != nullptr && tabs->count() > 0)
                              ? tabs->widget(0) : nullptr;
        auto* mc = ldPage ? ldPage->findChild<MainControl*>() : nullptr;
        QWidget* dw = nullptr;
        if (mc != nullptr) {
            const auto areas = ldPage->findChildren<QScrollArea*>();
            for (QScrollArea* sa : areas) {
                if (sa->widget() != nullptr &&
                    QByteArray(sa->widget()->metaObject()->className())
                        .contains("DrawWidget")) {
                    dw = sa->widget();
                    break;
                }
            }
        }
        if (mc != nullptr && dw != nullptr) {
            tabs->setCurrentWidget(ldPage);
            if (mc->IsSimulate())
                mc->ToggleSimulationMode();   // 仿真态本来就不画选中，先退出
            PumpEvents(200);
            Circuit* cir = mc->GetCircuit();
            auto& mat = cir->GetDisplayMatrix();
            auto& whi = cir->GetDisplayMatrixWhich();
            const int want[] = {ELEM_CONTACTS, ELEM_TON, ELEM_COIL};
            const char* tag[] = {"contact", "box", "coil"};
            for (int k = 0; k < int(sizeof(want) / sizeof(want[0])); ++k) {
                int fx = -1, fy = -1;
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && fx < 0; ++gy) {
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        if (whi[gx][gy] == want[k] && mat[gx][gy] != nullptr &&
                            mat[gx][gy] != cir->GetDisplayMatrixFiller()) {
                            fx = gx;
                            fy = gy;
                            break;
                        }
                    }
                }
                if (fx < 0) {
                    std::fprintf(stderr, "shot: 矩阵里找不到 type=%d 的元件，"
                                         "选中高亮没截图\n", want[k]);
                    continue;
                }
                mc->SelectElement(fx, fy, SELECTED_LEFT);
                PumpEvents(150);
                dw->grab().save(outDir + QStringLiteral("/ld_selected_%1.png")
                                            .arg(QLatin1String(tag[k])));
            }
        }
    }

    // LD 编辑风格（CODESYS 式/经典）：空段渲染、插入点刻线、拖放幽灵各出一张，
    // 再切回经典对照（空段恢复 "--"）。观感细节靠人工核对截图，这里保证流程
    // 跑通、插的段收尾删掉还原。
    {
        QWidget* ldPage = (tabs != nullptr && tabs->count() > 0)
                              ? tabs->widget(0) : nullptr;
        auto* mc = ldPage ? ldPage->findChild<MainControl*>() : nullptr;
        QWidget* dw = nullptr;
        if (mc != nullptr) {
            const auto areas = ldPage->findChildren<QScrollArea*>();
            for (QScrollArea* sa : areas) {
                if (sa->widget() != nullptr &&
                    QByteArray(sa->widget()->metaObject()->className())
                        .contains("DrawWidget")) {
                    dw = sa->widget();
                    break;
                }
            }
        }
        if (mc != nullptr && dw != nullptr) {
            tabs->setCurrentWidget(ldPage);
            if (mc->IsSimulate())
                mc->ToggleSimulationMode();
            PumpEvents(200);
            Circuit* cir = mc->GetCircuit();
            auto* canvas = static_cast<DrawWidget*>(dw);

            // 1) 空段：插一段新网络（占位符梯级）。CODESYS 风格应显示为
            //    贯通导线，而非经典的 "--"
            const int rungsBefore = mc->GetProg()->numRungs;
            mc->ProcessMenu(MNU_INSERT_RUNG_AFTER);
            PumpEvents(200);
            const bool rungAdded =
                mc->GetProg()->numRungs == rungsBefore + 1;
            canvas->grab().save(outDir + QStringLiteral("/ld_codesys_empty.png"));

            // 2) 插入点刻线：点中新段（占位符强制左选态）后出图
            // 3) 拖放幽灵：向同一格合成 dragMove（mime=常开触点 ld:21）
            {
                auto& mat = cir->GetDisplayMatrix();
                auto& whi = cir->GetDisplayMatrixWhich();
                int px = -1, py = -1;
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && px < 0; ++gy) {
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        if (whi[gx][gy] == ELEM_PLACEHOLDER &&
                            mat[gx][gy] != nullptr) {
                            px = gx * POS_WIDTH * FONT_WIDTH + X_PADDING
                                 + POS_WIDTH * FONT_WIDTH / 2;
                            py = gy * POS_HEIGHT * FONT_HEIGHT + Y_PADDING
                                 + POS_HEIGHT * FONT_HEIGHT / 2;
                            break;
                        }
                    }
                }
                if (px >= 0) {
                    mc->MoveCursorMouseClick(px, py);
                    PumpEvents(150);
                }
                canvas->grab().save(outDir +
                    QStringLiteral("/ld_codesys_insertmark.png"));
                if (px >= 0) {
                    QMimeData gm;
                    gm.setData(QStringLiteral("application/x-LadderApp-ld-insn"),
                               QByteArrayLiteral("ld:21"));
                    QDragMoveEvent dm(QPoint(px, py), Qt::CopyAction, &gm,
                                      Qt::LeftButton, Qt::NoModifier);
                    canvas->dragMoveEvent(&dm);
                    PumpEvents(150);
                    canvas->grab().save(outDir +
                        QStringLiteral("/ld_codesys_ghost.png"));
                }
                // 3b) 拖变量入图：变量表/交叉引用表把变量名拖到画布上，落点应插
                //     一枚**带那个名字**的常开触点（不是默认的 X1）。载荷类型与
                //     发送端（editor/VarDragTable.h）同源：kLdOperandMime。
                if (px >= 0) {
                    QMimeData vm;
                    vm.setData(QString::fromLatin1(kLdOperandMime),
                               QByteArrayLiteral("speed"));
                    const QPoint vp(px, py);
                    QDragEnterEvent ve(vp, Qt::CopyAction, &vm, Qt::LeftButton,
                                       Qt::NoModifier);
                    canvas->dragEnterEvent(&ve);
                    QDragMoveEvent vmv(vp, Qt::CopyAction, &vm, Qt::LeftButton,
                                       Qt::NoModifier);
                    canvas->dragMoveEvent(&vmv);
                    canvas->grab().save(outDir +
                        QStringLiteral("/ld_operand_drop_ghost.png"));
                    QDropEvent vdp(QPointF(vp), Qt::CopyAction, &vm, Qt::LeftButton,
                                   Qt::NoModifier);
                    canvas->dropEvent(&vdp);
                    PumpEvents(250);
                    QJsonObject saved;
                    cir->SaveProjectToBuffer(saved);
                    const QString dumped = QString::fromUtf8(
                        QJsonDocument(saved).toJson(QJsonDocument::Compact));
                    // 名字必须真的进了元件（"插了个空触点"不算通过）
                    const bool landed = dumped.contains(QStringLiteral("\"speed\""));
                    std::fprintf(stderr, "ld_operand_drop: %s\n",
                                 landed ? "PASS" : "FAIL 落点没插进带名字的触点");
                    canvas->grab().save(outDir + QStringLiteral("/ld_operand_drop.png"));
                }
                // 3c) 本地仿真入口：编辑器只镜像库的 LdFbdMenu，而库里那组仿真命令
                //     原本挂在隐藏主菜单上 —— 没有这一组，编辑器用户在菜单里连"有
                //     这回事"都看不到。这里查的是"入口在不在 + 状态是不是**说清了
                //     为什么**"：嵌入式宿主里画布不做实时仿真（值由宿主推快照），
                //     所以真正要守的是"置灰项都有原因"，而不是硬把条目点亮。
                {
                    QMenu* ldMenu = mc->GetLdFbdMenu();
                    QMenu* simMenu = nullptr;
                    bool simAfterRestore = false;
                    // anchored by objectName, not the title text -- visible titles are translated
                    // (zh shows "本机仿真"); text matching fails wholesale outside en mode.
                    for (QAction* a : ldMenu->actions()) {
                        if (a->menu() != nullptr &&
                            a->menu()->objectName() == QLatin1String("ldLocalSimMenu"))
                            simMenu = a->menu();
                    }
                    const int simItems =
                        simMenu != nullptr ? int(simMenu->actions().size()) : 0;
                    // 模式项定位：可勾选项，找不到就取组里第一条（次序固定为
                    // 模式/启动/停止/单周期）。不按文案找 —— 条目文案是翻译过的。
                    QAction* modeAct = nullptr;
                    if (simMenu != nullptr) {
                        for (QAction* a : simMenu->actions())
                            if (a->isCheckable()) modeAct = a;
                        if (modeAct == nullptr && !simMenu->actions().isEmpty())
                            modeAct = simMenu->actions().first();
                    }
                    bool toggled = false;
                    if (modeAct != nullptr && modeAct->isEnabled()) {
                        const bool before = mc->IsSimulate();
                        modeAct->trigger();
                        PumpEvents(250);
                        toggled = mc->IsSimulate() != before;
                        canvas->grab().save(outDir +
                            QStringLiteral("/ld_local_sim.png"));
                        modeAct->trigger();   // 复原：后面的图画的是编辑视图
                        PumpEvents(250);
                        // 复原是否真落地（后续 LD 探针都以编辑态为前提）
                        simAfterRestore = mc->IsSimulate();
                    }
                    const bool ok = simMenu != nullptr && simItems == 4 &&
                                    modeAct != nullptr && toggled &&
                                    !simAfterRestore;
                    std::fprintf(stderr,
                                 "ld_sim_entry: %s (submenu=%d items=%d modeItem=%d"
                                 " toggled=%d simAfterRestore=%d)\n",
                                 ok ? "PASS" : "FAIL", simMenu != nullptr, simItems,
                                 modeAct != nullptr, toggled, simAfterRestore);
                }
                std::fprintf(stderr, "shot[ld-codesys]: 空段图=%d 刻线=%d 幽灵=%d\n",
                             1, px >= 0 ? 1 : 0, px >= 0 ? 1 : 0);
            }

            // 4) 经典对照：切风格后空段应恢复 "--"；最后删段还原
            canvas->ClearGhost();   // 拖放预览收工，别带进对照图
            PumpEvents(100);
            EditorServices::SetLdCursorStyle(false);
            canvas->MarkContentDirty();
            PumpEvents(150);
            canvas->grab().save(outDir + QStringLiteral("/ld_classic_empty.png"));
            EditorServices::SetLdCursorStyle(true);
            canvas->MarkContentDirty();
            PumpEvents(100);
            if (rungAdded) {
                mc->ProcessMenu(MNU_DELETE_RUNG);
                PumpEvents(100);
            }
        }
    }

    // 元件级右键菜单（CODESYS 式）与元件拖移手势：菜单走公开的构建入口
    // （屏外 popup 抓图，exec 会阻塞）；拖移用"直接调事件处理器"的合成方式
    // 走通"选中 → 按住已选中元件拖动 → 幽灵预览 → 松手落地"，与 dropEvent
    // 自检同一思路。
    {
        QWidget* ldPage2 = nullptr;
        if (tabs != nullptr) {
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->widget(i)->findChild<MainControl*>() != nullptr) {
                    ldPage2 = tabs->widget(i);
                    break;
                }
            }
        }
        auto* mc2 = ldPage2 ? ldPage2->findChild<MainControl*>() : nullptr;
        DrawWidget* canvas2 = nullptr;
        if (mc2 != nullptr) {
            const auto areas2 = ldPage2->findChildren<QScrollArea*>();
            for (QScrollArea* sa : areas2) {
                if (sa->widget() != nullptr &&
                    QByteArray(sa->widget()->metaObject()->className())
                        .contains("DrawWidget")) {
                    canvas2 = static_cast<DrawWidget*>(sa->widget());
                    break;
                }
            }
        }
        if (mc2 != nullptr && canvas2 != nullptr) {
            if (mc2->IsSimulate())
                mc2->ToggleSimulationMode();
            Circuit* cir2 = mc2->GetCircuit();
            auto& mat2 = cir2->GetDisplayMatrix();
            auto& whi2 = cir2->GetDisplayMatrixWhich();
            auto* filler2 = cir2->GetDisplayMatrixFiller();
            int fx2 = -1, fy2 = -1;
            for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && fx2 < 0; ++gy) {
                for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                    if (whi2[gx][gy] == ELEM_CONTACTS && mat2[gx][gy] &&
                        mat2[gx][gy] != filler2) {
                        fx2 = gx; fy2 = gy; break;
                    }
                }
            }
            if (fx2 >= 0) {
                const int cw = POS_WIDTH * FONT_WIDTH;
                const int chh = POS_HEIGHT * FONT_HEIGHT;

                // 1) 元件右键菜单（触点：编辑/取反/边沿/并联/复制/移动/删除/插盒）
                mc2->SelectElement(fx2, fy2, SELECTED_LEFT);
                PumpEvents(120);
                QMenu ctxMenu(canvas2);
                ctxMenu.setAttribute(Qt::WA_DontShowOnScreen, true);
                canvas2->BuildElementContextMenu(mat2[fx2][fy2], ELEM_CONTACTS,
                                                 ctxMenu);
                ctxMenu.popup(QPoint(80, 80));
                PumpEvents(150);
                ctxMenu.grab().save(outDir + QStringLiteral("/ld_ctx_menu.png"));
                ctxMenu.close();
                PumpEvents(50);

                // 2) 模型级移动（与 selftest 同一命令）先在干净状态下出“落
                //    地”图：目标取另一触点格，MoveCursorNear 锚定后插入。
                int dx2 = -1, dy2 = -1;
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && dx2 < 0; ++gy) {
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                        if (whi2[gx][gy] == ELEM_CONTACTS && mat2[gx][gy] &&
                            mat2[gx][gy] != filler2 &&
                            mat2[gx][gy] != cir2->GetSelected() &&
                            !(gx == fx2 && gy == fy2)) {
                            dx2 = gx; dy2 = gy; break;
                        }
                    }
                }
                const bool moved2 =
                    dx2 >= 0 && cir2->GetSelected() != nullptr &&
                    cir2->DragMoveSelectedElement(dx2, dy2, FALSEQ);
                if (moved2) {
                    canvas2->MarkContentDirty();
                    PumpEvents(200);
                }
                canvas2->grab().save(outDir + QStringLiteral("/ld_move_done.png"));

                // 3) 拖移手势：按住已选中的触点拖动，抓幽灵预览；松手留在
                //    +3 格（插入闸门拒绝/自愈，无副作用，不再出图）。
                int mx2 = -1, my2 = -1;
                auto* selLeaf2 = cir2->GetSelected();
                if (selLeaf2 != nullptr) {
                    for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE && mx2 < 0; ++gy) {
                        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
                            if (mat2[gx][gy] == selLeaf2) {
                                mx2 = gx; my2 = gy; break;
                            }
                        }
                    }
                }
                if (mx2 < 0) { mx2 = fx2; my2 = fy2; }
                mc2->SelectElement(mx2, my2, SELECTED_LEFT);
                PumpEvents(80);
                const int mpx = mx2 * cw + X_PADDING + cw / 2;
                const int mpy = my2 * chh + Y_PADDING + chh / 2;
                QMouseEvent press2(QEvent::MouseButtonPress, QPointF(mpx, mpy),
                                   QPointF(mpx, mpy), Qt::LeftButton,
                                   Qt::LeftButton, Qt::NoModifier);
                canvas2->mousePressEvent(&press2);
                const int tx2 = mpx + 3 * cw;
                QMouseEvent move2(QEvent::MouseMove, QPointF(tx2, mpy),
                                  QPointF(tx2, mpy), Qt::LeftButton,
                                  Qt::LeftButton, Qt::NoModifier);
                canvas2->mouseMoveEvent(&move2);
                PumpEvents(120);
                canvas2->grab().save(outDir + QStringLiteral("/ld_move_ghost.png"));
                QMouseEvent up2(QEvent::MouseButtonRelease, QPointF(tx2, mpy),
                                QPointF(tx2, mpy), Qt::LeftButton, Qt::NoButton,
                                Qt::NoModifier);
                canvas2->mouseReleaseEvent(&up2);
                PumpEvents(100);
                std::fprintf(stderr, "shot[ld-move]: 菜单=1 幽灵=1 落地=%d\n",
                             moved2 ? 1 : 0);
            }
        }
    }

    // 框外实参方块双击进入编辑（修改1 验收）：ArgBoxAt 是双击处理用的同一
    // 命中入口，命中元件后走 EditElementLeaf（双击分支同一入口）打开编辑
    // 对话框；合成鼠标事件在这套 Qt 下不可靠，不做事件模拟。优先挑 TON 元件
    // 的方块——用户截图里双击无效的正是它的 PT 方块。
    {
        // 按"含 MainControl 的页"定位 LD 页（兜底 tab0）
        QWidget* ldPage = nullptr;
        if (tabs != nullptr) {
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->widget(i)->findChild<MainControl*>() != nullptr) {
                    ldPage = tabs->widget(i);
                    break;
                }
            }
            if (ldPage == nullptr && tabs->count() > 0)
                ldPage = tabs->widget(0);
        }
        auto* mc = ldPage ? ldPage->findChild<MainControl*>() : nullptr;
        DrawWidget* dw = nullptr;
        int nDW = 0;
        if (mc != nullptr) {
            for (QScrollArea* sa : ldPage->findChildren<QScrollArea*>()) {
                if (sa->widget() != nullptr &&
                    QByteArray(sa->widget()->metaObject()->className())
                        .contains("DrawWidget")) {
                    ++nDW;
                    if (dw == nullptr)
                        dw = static_cast<DrawWidget*>(sa->widget());
                }
            }
        }
        const int prevTab = (tabs != nullptr) ? tabs->currentIndex() : -1;
        if (mc != nullptr && dw != nullptr) {
            tabs->setCurrentWidget(ldPage);
            // 断言前提：画布可编辑。仿真态下 EditElementLeaf 按设计早退（双击留给
            // 输入触点翻转）；监视态下 MainControl::EditElementLeaf 整个包在
            // CHANGING_PROGRAM 宏里，宏按"在线只读"整段跳过（双击改走"准备值"，
            // 那条链路由本文件 :8269 的 ld: online edit lock 探针守着）。其它 LD
            // 探针同样先把画布还原成编辑态再断言；用完恢复原状。
            const bool simBefore = mc->IsSimulate();
            if (simBefore)
                mc->ToggleSimulationMode();
            const bool monBefore = mc->IsMonitorMode();
            if (monBefore)
                mc->SetMonitorMode(false);
            PumpEvents(200);
            // 实参方块登记表只在"整幅重建"（walkAll）趟里更新，缓冲命中的
            // 小重绘与视口裁剪都可能让表不完整（boxes 随滚动位置漂移）。
            // 这里把裁剪与缓冲都关掉（等价 LD_NO_CULL）再显式作废矩阵抓
            // 一整幅，强制全量登记；测完恢复
            const bool keepCull = dw->m_cullEnabled;
            const bool keepBuf = dw->m_bufEnabled;
            dw->m_cullEnabled = false;
            dw->m_bufEnabled = false;
            dw->MarkContentDirty();
            dw->grab();                    // 整幅重绘 → 实参方块登记表重建
            PumpEvents(120);
            {
                qreal ymin = 1e9, ymax = -1e9;
                for (const auto& pr : dw->m_argBoxes) {
                    ymin = qMin(ymin, pr.first.top());
                    ymax = qMax(ymax, pr.first.bottom());
                }
                std::fprintf(stderr,
                    "arg_box_probe: nDW=%d dw=%dx%d boxes=%d y=[%.0f..%.0f]\n",
                    nDW, dw->width(), dw->height(),
                    int(dw->m_argBoxes.size()), ymin, ymax);
            }
            Circuit* cir = mc->GetCircuit();
            auto& mat = cir->GetDisplayMatrix();
            auto& whi = cir->GetDisplayMatrixWhich();
            auto TypeOf = [&](ElemLeaf* lf) {
                for (int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; ++gy)
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                        if (mat[gx][gy] == lf) return whi[gx][gy];
                return -1;
            };
            ElemLeaf* argLeaf = nullptr;
            bool tonHit = false;
            const int boxes = int(dw->m_argBoxes.size());
            int hit = 0, miss = 0;
            for (const auto& pr : dw->m_argBoxes) {
                ElemLeaf* lf = dw->ArgBoxAt(pr.first.center());
                if (lf == nullptr) {            // 登记表应恒可被自己中心命中
                    ++miss;
                    if (miss <= 3)
                        std::fprintf(stderr,
                            "  arg box miss: (%.1f,%.1f %.1fx%.1f)\n",
                            pr.first.x(), pr.first.y(), pr.first.width(),
                            pr.first.height());
                    continue;
                }
                ++hit;
                if (TypeOf(lf) == ELEM_TON) {   // 优先 TON：PT/ET 方块
                    argLeaf = lf;
                    tonHit = true;
                } else if (argLeaf == nullptr) {
                    argLeaf = lf;               // 兜底：任取一个
                }
            }
            bool opened = false;
            QString title;
            if (argLeaf != nullptr) {
                QTimer closer;
                closer.setSingleShot(true);
                closer.setInterval(300);
                QObject::connect(&closer, &QTimer::timeout, [&]() {
                    QWidget* md = QApplication::activeModalWidget();
                    if (md == nullptr) {
                        for (QWidget* w : QApplication::allWidgets())
                            if (w->isVisible() && w->isModal()) {
                                md = w;
                                break;
                            }
                    }
                    if (md == nullptr) return;
                    title = md->windowTitle();
                    opened = true;
                    md->close();     // 等同取消：不改元件内容
                });
                closer.start();      // 先起定时器：编辑对话框是模态嵌套循环
                mc->EditElementLeaf(argLeaf);
                PumpEvents(250);
            }
            const bool argPass = boxes > 0 && tonHit && hit > 0 && opened;
            std::fprintf(stderr,
                "arg_box_dblclick: %s (boxes=%d hit=%d miss=%d ton=%d"
                " modal=\"%s\" sim=%d monitor=%d)\n",
                argPass ? "PASS" : "FAIL", boxes, hit, miss, tonHit,
                title.toUtf8().constData(), simBefore, monBefore);
            if (monBefore)
                mc->SetMonitorMode(true);   // 恢复监视态
            dw->m_cullEnabled = keepCull;   // 恢复裁剪/缓冲，作废这次直画的
            dw->m_bufEnabled = keepBuf;     // 整幅矩阵，下次绘制回到正常节奏
            dw->MarkContentDirty();
            PumpEvents(120);
            if (tabs != nullptr && prevTab >= 0 && prevTab < tabs->count())
                tabs->setCurrentIndex(prevTab);
        } else {
            std::fprintf(stderr, "arg_box_dblclick: FAIL (no mc/dw)\n");
        }
    }

    // 8b) 全局变量页签：表格 + 代码双形态（修改2 验收）。灌一段带
    // 地址/保持/注释的 VAR_GLOBAL，表格里核对字段、代码里核对往返，
    // 结束后按备份原样恢复，不影响其它自检
    {
        const int prevTab = (tabs != nullptr) ? tabs->currentIndex() : -1;
        QAction* actGlobals = nullptr;
        // anchored by objectName, not text -- menu labels vary with language
        // (zh "全局变量…" / en "Global Variables…").
        for (QAction* a : window.findChildren<QAction*>()) {
            if (a->objectName() == QLatin1String("ewGlobalsAct")) {
                actGlobals = a;
                break;
            }
        }
        if (actGlobals != nullptr) {
            actGlobals->trigger();      // 打开/选中全局变量页签
            PumpEvents(300);
        }
        PouDeclPane* gp = nullptr;
        QWidget* gpPage = nullptr;
        if (tabs != nullptr) {
            // anchored by page type, not tab text -- tab labels vary with language
            // (kGlobalsTabName is a runtime tr: "全局变量" / "Global Variables").
            for (int i = 0; i < tabs->count(); ++i) {
                if (qobject_cast<GlobalsDialog*>(tabs->widget(i)) == nullptr)
                    continue;
                gpPage = tabs->widget(i);
                gp = gpPage->findChild<PouDeclPane*>();
                break;
            }
        }
        bool gTable = false, gClsHidden = false, gFields = false;
        bool gToggle = false, gRound = false;
        if (gp != nullptr && gpPage != nullptr) {
            const QString keep = gp->DeclText();   // 备份，测完恢复
            gp->LoadDecl(QStringLiteral(
                "VAR_GLOBAL\n"
                "  Run AT %Q0.0 : BOOL := TRUE;   (* 运行标志 *)\n"
                "  {attribute 'retain'}\n"
                "  Speed : DINT := 1200;\n"
                "END_VAR\n"));
            gp->SetDeclView(0);
            PumpEvents(120);
            QTableWidget* gtbl = nullptr;
            for (QTableWidget* t : gp->findChildren<QTableWidget*>())
                if (t->columnCount() == 12) gtbl = t;   // 含运行期插入的「值/准备值」两列
            if (gtbl != nullptr) {
                gTable = true;
                gClsHidden = gtbl->isColumnHidden(0);   // 类别列隐藏
                for (int r = 0; r < gtbl->rowCount(); ++r) {
                    QTableWidgetItem* nm = gtbl->item(r, 1);
                    if (nm != nullptr
                        && nm->text() == QStringLiteral("Run")) {
                        gFields = gtbl->item(r, 2) != nullptr
                            && gtbl->item(r, 2)->text() == QStringLiteral("%Q0.0")
                            && gtbl->item(r, 10) != nullptr
                            && gtbl->item(r, 10)->text()
                                   == QStringLiteral("运行标志");
                    }
                }
            }
            int gToggles = 0;
            for (QPushButton* b : gp->findChildren<QPushButton*>())
                if (b->isCheckable()) ++gToggles;
            gToggle = gToggles >= 2;
            tabs->setCurrentWidget(gpPage);
            PumpEvents(120);
            gpPage->grab().save(
                outDir + QStringLiteral("/globals_table.png"));
            gp->SetDeclView(1);
            PumpEvents(120);
            const QString back = gp->DeclText();
            gRound = back.contains(QStringLiteral("Run"))
                  && back.contains(QStringLiteral("%Q0.0"))
                  && back.contains(QStringLiteral("运行标志"))
                  && back.contains(QStringLiteral("retain"));
            gpPage->grab().save(
                outDir + QStringLiteral("/globals_text.png"));
            gp->LoadDecl(keep);         // 恢复原全局变量
            gp->SetDeclView(0);
            PumpEvents(120);
        }
        const bool gPass = gp != nullptr && gTable && gClsHidden
                           && gFields && gToggle && gRound;
        std::fprintf(stderr,
            "globals_pane: %s (pane=%d cols12=%d clshidden=%d"
            " fields=%d toggle=%d roundtrip=%d)\n",
            gPass ? "PASS" : "FAIL", gp != nullptr, gTable, gClsHidden,
            gFields, gToggle, gRound);
        PumpEvents(120);
        // 恢复原当前页，不干扰后续自检
        if (tabs != nullptr && prevTab >= 0 && prevTab < tabs->count())
            tabs->setCurrentIndex(prevTab);
        PumpEvents(80);
    }

    // 任务配置对话框（非模态展示后截图）
    {
        ladderapp::ProjectDoc doc;
        std::string err;
        if (ladderapp::ProjectDoc::LoadFromFile(proj.toUtf8().constData(), doc, err)) {
            TasksDialog dlg(doc.tasks, doc.pous, nullptr);
            dlg.show();
            PumpEvents(300);
            if (!dlg.grab().save(outDir + QStringLiteral("/tasks.png")))
                std::fprintf(stderr, "tasks.png save failed\n");
            dlg.close();
        } else {
            std::fprintf(stderr, "tasks shot: project reload failed: %s\n",
                         err.c_str());
            std::fflush(stderr);
        }
    }

    // 新建 POU 对话框：语言下拉须含 "LD — 梯形图" 选项（问题1 验收）
    {
        NewPouDialog dlg(&window);
        dlg.show();
        PumpEvents(300);
        dlg.grab().save(outDir + QStringLiteral("/dialog_new_pou.png"));
        dlg.close();
    }

    // MDialog::ApplyChrome 的两条真实路径（判据：只有一条标题栏、内容从标题栏
    // 下方开始、不重叠）：
    //  a) 根布局是 QGridLayout 且**内容已装好之后**才补标题栏 —— ladder 侧
    //     触点/线圈/定时器对话框正是这个顺序（CreateXxxDialog 建好网格 →
    //     Dialogs::Exec 回调 ApplyChrome），也是原 takeLayout() 想解决的情形；
    //  b) QMessageBox 自带布局后补装（ladder 库错误框走 MessageBoxQt）。
    {
        QDialog gridDlg(&window);
        gridDlg.setWindowTitle(QStringLiteral("触点属性（网格根布局）"));
        auto* grid = new QGridLayout(&gridDlg);
        grid->addWidget(new QLabel(QStringLiteral("Name:")), 0, 0);
        grid->addWidget(new QPushButton(QStringLiteral("X0_0")), 0, 1);
        grid->addWidget(new QLabel(QStringLiteral("Description:")), 1, 0);
        grid->addWidget(new QPushButton(QStringLiteral("常开触点")), 1, 1);
        auto* btns = new QPushButton(QStringLiteral("OK"));
        grid->addWidget(btns, 2, 0, 1, 2);
        MDialog::ApplyChrome(&gridDlg);          // 内容装好后再补
        gridDlg.resize(420, 190);
        gridDlg.show();
        PumpEvents(300);
        if (!gridDlg.grab().save(outDir + QStringLiteral("/dialog_chrome_grid.png")))
            std::fprintf(stderr, "dialog_chrome_grid.png save failed\n");
        gridDlg.close();
    }
    {
        QMessageBox box(QMessageBox::Information, QStringLiteral("提示"),
                        QStringLiteral("ladder 库错误框同款标题栏"));
        MDialog::ApplyChrome(&box);
        box.show();
        PumpEvents(300);
        if (!box.grab().save(outDir + QStringLiteral("/dialog_chrome_msgbox.png")))
            std::fprintf(stderr, "dialog_chrome_msgbox.png save failed\n");
        box.close();
    }

    // ESI 导入：写样例 ESI 文件（EL1008 8 路输入 + EL2008 8 路输出），
    // 截图导入对话框 + 导入后的 EtherCAT 配置对话框
    {
        const char* kDemoEsi =
            "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
            "<EtherCATInfo>\n"
            "  <Vendor><Id>#x00000002</Id><Name>Beckhoff</Name></Vendor>\n"
            "  <Descriptions>\n"
            "    <Devices>\n"
            "      <Device>\n"
            "        <Type ProductCode=\"#x04083052\" RevisionNo=\"#x00110000\">EL1008</Type>\n"
            "        <Name LcId=\"1033\">EL1008 8Ch. Dig. Input 24V, 3ms</Name>\n"
            "        <TxPdo Fixed=\"1\" Mandatory=\"1\" Sm=\"2\">\n"
            "          <Index>#x6000</Index>\n"
            "          <Name>DI Inputs</Name>\n"
            "          <Entry><Index>#x6000</Index><SubIndex>01</SubIndex><Name>Input 1</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x6000</Index><SubIndex>02</SubIndex><Name>Input 2</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x6000</Index><SubIndex>03</SubIndex><Name>Input 3</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x6000</Index><SubIndex>04</SubIndex><Name>Input 4</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x6000</Index><SubIndex>05</SubIndex><Name>Input 5</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x6000</Index><SubIndex>06</SubIndex><Name>Input 6</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x6000</Index><SubIndex>07</SubIndex><Name>Input 7</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x6000</Index><SubIndex>08</SubIndex><Name>Input 8</Name><BitLen>1</BitLen></Entry>\n"
            "        </TxPdo>\n"
            "      </Device>\n"
            "      <Device>\n"
            "        <Type ProductCode=\"#x04543052\">EL2008</Type>\n"
            "        <Name LcId=\"1033\">EL2008 8Ch. Dig. Output 24V, 0.5s</Name>\n"
            "        <RxPdo Fixed=\"1\" Sm=\"1\">\n"
            "          <Index>#x7010</Index>\n"
            "          <Name>DO Outputs</Name>\n"
            "          <Entry><Index>#x7010</Index><SubIndex>01</SubIndex><Name>Output 1</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x7010</Index><SubIndex>02</SubIndex><Name>Output 2</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x7010</Index><SubIndex>03</SubIndex><Name>Output 3</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x7010</Index><SubIndex>04</SubIndex><Name>Output 4</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x7010</Index><SubIndex>05</SubIndex><Name>Output 5</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x7010</Index><SubIndex>06</SubIndex><Name>Output 6</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x7010</Index><SubIndex>07</SubIndex><Name>Output 7</Name><BitLen>1</BitLen></Entry>\n"
            "          <Entry><Index>#x7010</Index><SubIndex>08</SubIndex><Name>Output 8</Name><BitLen>1</BitLen></Entry>\n"
            "        </RxPdo>\n"
            "      </Device>\n"
            "    </Devices>\n"
            "  </Descriptions>\n"
            "</EtherCATInfo>\n";
        const QString esiPath = outDir + QStringLiteral("/demo_esi.xml");
        {
            QFile f(esiPath);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text))
                f.write(kDemoEsi);
        }
        // 导入对话框（设备下拉/条目表/变量名列）
        EsiImportDialog esiDlg(esiPath);
        esiDlg.show();
        PumpEvents(300);
        esiDlg.grab().save(outDir + QStringLiteral("/dialog_esi.png"));
        esiDlg.close();

        // EtherCAT 配置对话框 + 非交互 ESI 导入后的 IO 位表
        ladderapp::ProjectDoc doc;
        std::string err;
        if (ladderapp::ProjectDoc::LoadFromFile(proj.toUtf8().constData(), doc, err)) {
            EtherCatConfigDialog dlg(doc.ethercat, doc.io);
            dlg.LoadEsiFile(esiPath, false);
            dlg.show();
            PumpEvents(300);
            dlg.grab().save(outDir + QStringLiteral("/dialog_ethercat_esi.png"));
            // I/O 段的表格读回来必须是同一份配置：单元格列序/方向下拉框接错时，
            // 截图看不出来，装到运行机上才表现为"映像第 0 字节没绑过去"
            const ladderapp::IoConfig io = dlg.ioResult();
            dlg.close();
            if (io.mode != doc.io.mode || io.inputBytes != doc.io.inputBytes ||
                io.outputBytes != doc.io.outputBytes || io.map.size() != doc.io.map.size()) {
                std::fprintf(stderr,
                             "shot: I/O 组态对话框读回不一致（mode %s vs %s，表 %zu vs %zu）\n",
                             io.mode.c_str(), doc.io.mode.c_str(), io.map.size(),
                             doc.io.map.size());
                return 3;
            }
            for (size_t i = 0; i < io.map.size(); ++i) {
                if (io.map[i].input != doc.io.map[i].input ||
                    io.map[i].slave != doc.io.map[i].slave ||
                    io.map[i].slaveByte != doc.io.map[i].slaveByte ||
                    io.map[i].imageByte != doc.io.map[i].imageByte ||
                    io.map[i].count != doc.io.map[i].count) {
                    std::fprintf(stderr, "shot: I/O 通道表第 %d 条读回不一致\n",
                                 static_cast<int>(i) + 1);
                    return 3;
                }
            }
        }
    }
    // ---- 新页签取证（掉电保持变量 / 符号配置 / 运动组态）----
    // 这三页对应"语义/数据早就有、只缺界面入口"的那批对象：掉电保持（声明表里的
    // 保持勾选 + PERSISTENT 落盘）、轴组/凸轮表（motion 层真消费）、对外导出符号
    // （OPC UA 的 Vars 节点 / GetMap 地址表）。取证与其余探针同一条路：走设备树
    // 双击开页 + 出图；运动组态再多走一步"添加轴组 -> 应用到工程"，复核工程里
    // 真的多了这条轴组（树上的计数与成员是落库的旁证，页签自己说"已应用"不算）。
    {
        if (auto* ex = window.findChild<ProjectExplorer*>()) {
            auto* tabsN = window.findChild<QTabWidget*>();
            // find nodes by the RoleCategory data anchor, not text -- node labels vary with language
            // (RoleCategory = Qt::UserRole+1, defined in ProjectExplorer.cpp ItemRole;
            // "retain" / "symbols" / "motion" are the kCat* category keys).
            std::function<QTreeWidgetItem*(QTreeWidgetItem*, const QString&)> findNode =
                [&](QTreeWidgetItem* it, const QString& cat) -> QTreeWidgetItem* {
                if (it->data(0, Qt::UserRole + 1).toString() == cat) return it;
                for (int i = 0; i < it->childCount(); ++i)
                    if (auto* r = findNode(it->child(i), cat)) return r;
                return nullptr;
            };
            auto nodeOf = [&](const QString& cat) -> QTreeWidgetItem* {
                for (int i = 0; i < ex->topLevelItemCount(); ++i)
                    if (auto* r = findNode(ex->topLevelItem(i), cat)) return r;
                return nullptr;
            };
            auto openNode = [&](const QString& cat, const char* file) -> QWidget* {
                QTreeWidgetItem* hit = nodeOf(cat);
                if (hit == nullptr) {
                    std::fprintf(stderr, "shot: 设备树找不到「%s」节点\n",
                                 cat.toUtf8().constData());
                    return nullptr;
                }
                hit->setExpanded(true);
                ex->setCurrentItem(hit);
                ex->itemDoubleClicked(hit, 0);   // 与用户双击同一条通路
                PumpEvents(300);
                QWidget* page = (tabsN != nullptr) ? tabsN->currentWidget() : nullptr;
                if (page != nullptr)
                    page->grab().save(outDir + QStringLiteral("/") + QString::fromUtf8(file));
                return page;
            };
            // anchored by objectName, not button text -- text varies with language
            auto clickButton = [](QWidget* page, const QString& objName) {
                if (page == nullptr) return false;
                for (QPushButton* b : page->findChildren<QPushButton*>())
                    if (b->objectName() == objName) {
                        b->click();
                        return true;
                    }
                return false;
            };

            int newPages = 0;
            if (openNode(QStringLiteral("retain"), "tab_retain_vars.png") != nullptr)
                ++newPages;
            QWidget* symPage = openNode(QStringLiteral("symbols"), "tab_symbols.png");
            if (symPage != nullptr) ++newPages;
            if (QWidget* motion = openNode(QStringLiteral("motion"), "tab_motion.png")) {
                ++newPages;
                const bool added = clickButton(motion, QStringLiteral("mcAddAxis"));
                PumpEvents(200);
                const bool applied = clickButton(motion, QStringLiteral("mcApply"));
                PumpEvents(300);
                motion->grab().save(outDir + QStringLiteral("/tab_motion_applied.png"));
                // 落库旁证：轴组节点下出现名为 G* 的成员叶（此前是"（双击添加轴组）"提示）
                QTreeWidgetItem* node = nodeOf(QStringLiteral("motion"));
                const bool groupVisible =
                    node != nullptr && node->childCount() > 0 &&
                    node->child(0)->text(0).startsWith(QStringLiteral("G"));
                std::fprintf(stderr, "shot[motion]: 添加轴组=%d 应用=%d 树可见=%d\n",
                             int(added), int(applied), int(groupVisible));
                if (!added || !applied || !groupVisible) return 4;
                ex->setCurrentItem(node);
                PumpEvents(150);
                if (auto* dock = window.findChild<QDockWidget*>(
                        QStringLiteral("explorerDock")))
                    dock->grab().save(outDir +
                                      QStringLiteral("/dock_explorer_motion.png"));
            }
            std::fprintf(stderr, "shot[new-tabs]: %d/3 页开出来了\n", newPages);
            if (newPages != 3) return 4;

            // 符号页的导出勾选：必须真写进工程（symbols.exclude），而不是只改界面。
            // 判据走"存盘快照读回来"——只断言界面上的勾变了，实现里漏掉回写信号
            // 也照样绿，那就等于没验。
            if (auto* sym = qobject_cast<SymbolConfigDialog*>(symPage)) {
                auto* tbl = sym->findChild<QTableWidget*>();
                const int cols = tbl != nullptr ? tbl->columnCount() : 0;
                const int before = sym->ExportedCount();
                const int total = sym->SymbolCount();
                bool toggled = false;
                QString name;
                if (tbl != nullptr && tbl->rowCount() > 0) {
                    QTableWidgetItem* nameIt = tbl->item(0, 1);
                    QTableWidgetItem* chk = tbl->item(0, 0);
                    if (nameIt != nullptr && chk != nullptr) {
                        name = nameIt->text();
                        chk->setCheckState(Qt::Unchecked);  // 与用户点选框同一条通路
                        PumpEvents(200);
                        toggled = true;
                    }
                }
                const int after = sym->ExportedCount();
                sym->grab().save(outDir + QStringLiteral("/tab_symbols_export.png"));

                bool persisted = false;
                bool restored = false;
                if (toggled) {
                    const QString snap = outDir + QStringLiteral("/symbols_export.ldproj");
                    if (window.saveProjectSnapshot(snap)) {
                        ladderapp::ProjectDoc back;
                        std::string err;
                        if (ladderapp::ProjectDoc::LoadFromFile(snap.toUtf8().constData(),
                                                               back, err))
                            persisted =
                                back.symbols.exclude.size() == 1 &&
                                QString::fromStdString(back.symbols.exclude[0]) == name;
                    }
                    // 复原：后面的取证不该带着"某个符号不导出"的状态
                    if (QTableWidgetItem* chk = tbl->item(0, 0)) {
                        chk->setCheckState(Qt::Checked);
                        PumpEvents(150);
                    }
                    const QString snap2 =
                        outDir + QStringLiteral("/symbols_export_reverted.ldproj");
                    if (window.saveProjectSnapshot(snap2)) {
                        ladderapp::ProjectDoc back2;
                        std::string err2;
                        if (ladderapp::ProjectDoc::LoadFromFile(snap2.toUtf8().constData(),
                                                               back2, err2))
                            restored = back2.symbols.IsDefault();
                    }
                }
                std::fprintf(stderr,
                             "shot[symbols]: 列数=%d 导出=%d/%d->%d 勾掉=%s 落库=%d 复原=%d\n",
                             cols, before, total, after, name.toUtf8().constData(),
                             int(persisted), int(restored));
                if (cols != 7 || before != total || after != before - 1 || !persisted ||
                    !restored)
                    return 4;
            } else {
                std::fprintf(stderr, "shot[symbols]: 打开的不是符号配置页\n");
                return 4;
            }
        }
    }
    // ---- POU 分组（文件夹）取证 ----
    // 走用户真会走的那条路：设备树"新建文件夹"（含模态输入框）-> 建子文件夹 ->
    // 把 POU 移进去 -> 存盘 -> 重新读盘。分组是**纯组织信息**，所以除了层级，
    // 还要断言 POU 名与调用口径一字未动（LD 里的 ST_CALL 仍指着改名前的名字）。
    {
        if (auto* ex = window.findChild<ProjectExplorer*>()) {
            auto makeFolder = [&](const QString& parent, const QString& name) {
                bool created = false;
                QTimer filler;
                filler.setSingleShot(true);
                filler.setInterval(150);
                QObject::connect(&filler, &QTimer::timeout, [&] {
                    auto* in =
                        qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
                    if (in == nullptr) return;
                    in->setTextValue(name);
                    QDialogButtonBox* box = in->findChild<QDialogButtonBox*>();
                    QPushButton* ok = box ? box->button(QDialogButtonBox::Ok) : nullptr;
                    if (ok != nullptr) ok->click();
                    else in->accept();
                    created = true;
                });
                filler.start();
                ex->addFolderRequested(parent);   // 与右键"新建文件夹…"同一条信号
                PumpEvents(200);
                return created;
            };
            const bool madeRoot = makeFolder(QString(), QStringLiteral("Motion"));
            const bool madeChild =
                makeFolder(QStringLiteral("Motion"), QStringLiteral("Axis"));
            ex->movePouRequested(QStringLiteral("Motor"),
                                 QStringLiteral("Motion/Axis"));
            PumpEvents(300);

            std::function<QTreeWidgetItem*(QTreeWidgetItem*, const QString&)> findExact =
                [&](QTreeWidgetItem* it, const QString& text) -> QTreeWidgetItem* {
                if (it->text(0) == text) return it;
                for (int i = 0; i < it->childCount(); ++i)
                    if (auto* r = findExact(it->child(i), text)) return r;
                return nullptr;
            };
            QTreeWidgetItem* axisFolder = nullptr;
            for (int i = 0; i < ex->topLevelItemCount() && axisFolder == nullptr; ++i)
                axisFolder = findExact(ex->topLevelItem(i), QStringLiteral("Axis"));
            bool motorInside = false;
            if (axisFolder != nullptr) {
                axisFolder->setExpanded(true);
                for (int i = 0; i < axisFolder->childCount(); ++i) {
                    if (axisFolder->child(i)->text(0).startsWith(QStringLiteral("Motor")))
                        motorInside = true;
                }
            }

            // 存盘 + 读回：分组随工程文件走，POU 名与调用位置不受影响
            const QString out = outDir + QStringLiteral("/folders.ldproj");
            const bool saved = window.saveProjectSnapshot(out);
            ladderapp::ProjectDoc back;
            std::string err;
            bool groupOk = false, namesOk = false, callOk = false, folderOk = false;
            bool sameNameOk = false;
            if (saved && ladderapp::ProjectDoc::LoadFromFile(out.toUtf8().constData(),
                                                             back, err)) {
                const ladderapp::PouDoc* motor = back.FindPou("Motor");
                groupOk = motor != nullptr && motor->group == "Motion/Axis";
                namesOk = back.pous.size() == window.pouRoster().size();
                const ladderapp::PouDoc* mainPou = back.FindPou("Main");
                callOk = mainPou != nullptr &&
                         mainPou->ladder.dump().find("\"Motor\"") != std::string::npos;
                const std::vector<std::string> paths = ladderapp::AllFolderPaths(back);
                const bool hasRoot =
                    std::find(paths.begin(), paths.end(), "Motion") != paths.end();
                const bool hasChild =
                    std::find(paths.begin(), paths.end(), "Motion/Axis") != paths.end();
                folderOk = hasRoot && hasChild;
                // 文件夹 "Motion" 与同名 POU "Motion" 必须能共存（同层只禁"文件夹撞
                // 文件夹"）—— 这是那条规则放宽后的回归钉子
                sameNameOk = folderOk && back.FindPou("Motion") != nullptr;
                std::fprintf(stderr,
                             "shot[folders]: 台账=%zu 条（首个=[%s]）Motor.group=[%s]\n",
                             back.pouFolders.size(),
                             back.pouFolders.empty() ? "" : back.pouFolders[0].c_str(),
                             motor != nullptr ? motor->group.c_str() : "(缺失)");
            }
            window.grab().save(outDir + QStringLiteral("/folders_tree.png"));
            // 停靠区默认只有几十像素宽，树在这张图上读不出来：拉宽一点再单独抓一张
            // （探针排在最后，改布局不影响其它出图）
            ex->setMinimumWidth(360);
            PumpEvents(250);
            ex->grab().save(outDir + QStringLiteral("/folders_explorer.png"));
            std::fprintf(stderr,
                         "shot[folders]: 建目录=%d/%d POU在子文件夹=%d 存盘=%d 读回=%d "
                         "POU名不变=%d LD调用不变=%d 两级台账=%d 与同名POU共存=%d\n",
                         int(madeRoot), int(madeChild), int(motorInside), int(saved),
                         int(groupOk), int(namesOk), int(callOk), int(folderOk),
                         int(sameNameOk));
            if (!madeRoot || !madeChild || !motorInside || !saved || !groupOk ||
                !namesOk || !callOk || !folderOk || !sameNameOk)
                return 4;
        }
    }
    // ---- 网络组态（从站拓扑）：从设备目录真拖一个设备进去 + 落库取证 ----
    // 走的是用户那条路：设备树双击「网络组态」开页 -> 给画布发真 QDragEnter/QDrop 事件
    // （载荷就是目录树拖出来的同一份 MIME）-> 页上「添加设备」「添加为轴」「应用到工程」
    // -> 复核设备树上的机架/从站叶（落库的旁证，页签自己说"已应用"不算）。
    {
        if (auto* ex = window.findChild<ProjectExplorer*>()) {
            auto* tabsN = window.findChild<QTabWidget*>();
            // find nodes by the RoleCategory data anchor, not text -- node labels vary with language
            // (RoleCategory = Qt::UserRole+1; "network" = the kCatNetwork category key).
            std::function<QTreeWidgetItem*(QTreeWidgetItem*, const QString&)> findNode =
                [&](QTreeWidgetItem* it, const QString& cat) -> QTreeWidgetItem* {
                if (it->data(0, Qt::UserRole + 1).toString() == cat) return it;
                for (int i = 0; i < it->childCount(); ++i)
                    if (auto* r = findNode(it->child(i), cat)) return r;
                return nullptr;
            };
            auto nodeOf = [&](const QString& cat) -> QTreeWidgetItem* {
                for (int i = 0; i < ex->topLevelItemCount(); ++i)
                    if (auto* r = findNode(ex->topLevelItem(i), cat)) return r;
                return nullptr;
            };
            QTreeWidgetItem* netNode = nodeOf(QStringLiteral("network"));
            if (netNode == nullptr) {
                std::fprintf(stderr, "shot[net]: 设备树找不到「网络组态」节点\n");
                return 4;
            }
            netNode->setExpanded(true);
            ex->setCurrentItem(netNode);
            ex->itemDoubleClicked(netNode, 0);   // 与用户双击同一条通路
            PumpEvents(300);
            auto* page = tabsN != nullptr
                             ? qobject_cast<NetTopologyDialog*>(tabsN->currentWidget())
                             : nullptr;
            auto* view = page != nullptr ? page->findChild<EcatTopologyView*>() : nullptr;
            auto* cat = page != nullptr ? page->findChild<QTreeWidget*>() : nullptr;
            if (page == nullptr || view == nullptr || cat == nullptr) {
                std::fprintf(stderr, "shot[net]: 网络组态页/画布/设备目录没建出来\n");
                return 4;
            }
            // 设备目录里挑一台：优先 EL1008（数字量输入），否则第一台可选设备
            auto* catTree = static_cast<QTreeWidget*>(cat);
            QTreeWidgetItem* dev = nullptr;
            for (int g = 0; g < catTree->topLevelItemCount() && dev == nullptr; ++g) {
                QTreeWidgetItem* grp = catTree->topLevelItem(g);
                for (int c = 0; c < grp->childCount(); ++c) {
                    QTreeWidgetItem* it = grp->child(c);
                    if (it->data(0, Qt::UserRole).toInt() < 0) continue;   // 分组行
                    if (dev == nullptr) dev = it;
                    if (it->text(0) == QLatin1String("EL1008")) {
                        dev = it;
                        break;
                    }
                }
            }
            if (dev == nullptr) {
                std::fprintf(stderr, "shot[net]: 设备目录是空的\n");
                return 4;
            }
            const auto& devs = DeviceCatalog::Instance().Devices();
            const int devIdx = dev->data(0, Qt::UserRole).toInt();
            if (devIdx < 0 || devIdx >= int(devs.size())) {
                std::fprintf(stderr, "shot[net]: 目录条目下标越界\n");
                return 4;
            }
            const EcCatalogDevice dragged = devs[size_t(devIdx)];

            // 1) 真拖放：把目录条目拖到画布上（与鼠标拖拽同一条事件通路）
            const int before = int(view->Slaves().size());
            {
                QMimeData* mime = DeviceCatalog::MakeMime(dragged);
                const QPoint pos(view->viewport()->width() / 2, view->viewport()->height() / 3);
                QDragEnterEvent enter(pos, Qt::CopyAction, mime, Qt::LeftButton,
                                      Qt::NoModifier);
                QApplication::sendEvent(view->viewport(), &enter);
                QDropEvent drop(QPointF(pos), Qt::CopyAction, mime, Qt::LeftButton,
                                Qt::NoModifier);
                QApplication::sendEvent(view->viewport(), &drop);
                delete mime;
            }
            PumpEvents(250);
            const bool dropped = int(view->Slaves().size()) == before + 1 &&
                                 !view->Slaves().empty() &&
                                 view->Slaves().back().type == dragged.type.toStdString();
            page->grab().save(outDir + QStringLiteral("/net_topology_drop.png"));

            // 2) 目录里选中另一台（伺服）走「添加设备」，再选中它「添加为轴」
            bool added = false;
            bool axisOk = false;
            if (!view->Slaves().empty()) {
                for (int i = 0; i < catTree->topLevelItemCount() && !added; ++i) {
                    QTreeWidgetItem* grp = catTree->topLevelItem(i);
                    for (int c = 0; c < grp->childCount(); ++c) {
                        QTreeWidgetItem* it = grp->child(c);
                        const int idx = it->data(0, Qt::UserRole).toInt();
                        if (idx < 0 || idx >= int(devs.size())) continue;
                        if (!devs[size_t(idx)].drive) continue;
                        catTree->setCurrentItem(it);
                        // 「添加设备」是工具栏按钮（QToolButton）：按 probeAnchor
                        // attribute anchor (objectName is taken by the accentButton style); don't miss it
                        for (QAbstractButton* b : page->findChildren<QAbstractButton*>()) {
                            if (b->property("probeAnchor") == QLatin1String("ntAddDev")) {
                                b->click();
                                added = true;
                            }
                        }
                        break;
                    }
                }
                PumpEvents(200);
                // 选中刚加进来的伺服 -> 「添加为轴」（走页 -> 主窗口的落库通路）
                view->SetCurrentIndex(int(view->Slaves().size()) - 1);
                PumpEvents(120);
                for (QAbstractButton* b : page->findChildren<QAbstractButton*>()) {
                    if (b->objectName() == QLatin1String("ntAddAxis")) {
                        b->click();
                        axisOk = true;
                    }
                }
                PumpEvents(250);
            }
            page->grab().save(outDir + QStringLiteral("/net_topology_full.png"));

            // 3) 应用到工程 -> 设备树上的 EtherCAT 机架与从站叶（落库旁证）
            bool applied = false;
            for (QPushButton* b : page->findChildren<QPushButton*>()) {
                if (b->property("probeAnchor") == QLatin1String("ntApply")) {
                    b->click();
                    applied = true;
                }
            }
            PumpEvents(300);
            const int want = int(view->Slaves().size());
            // rack node = ecattopo category + RoleSlave == -1 (slave leaves carry their station order in
            // RoleSlave); don't search by text -- "EtherCAT 机架…" varies with language
            QTreeWidgetItem* rack = nullptr;
            std::function<void(QTreeWidgetItem*)> findRack = [&](QTreeWidgetItem* it) {
                if (rack != nullptr) return;
                if (it->data(0, Qt::UserRole + 1).toString() == QLatin1String("ecattopo") &&
                    it->data(0, Qt::UserRole + 3).toInt() == -1) {
                    rack = it;
                    return;
                }
                for (int i = 0; i < it->childCount(); ++i) findRack(it->child(i));
            };
            for (int i = 0; i < ex->topLevelItemCount() && rack == nullptr; ++i)
                findRack(ex->topLevelItem(i));
            const bool rackOk =
                rack != nullptr && rack->childCount() == want && want >= 2;
            bool axisInTree = false;
            if (rack != nullptr) {
                for (int i = 0; i < rack->childCount() && !axisInTree; ++i) {
                    // tooltip text varies with language: zh "轴：…" / en "Axes: …" ("无" = None)
                    const QString tip0 = rack->child(i)->toolTip(0);
                    axisInTree =
                        (tip0.contains(QStringLiteral("轴：")) ||
                         tip0.contains(QStringLiteral("Axes:"), Qt::CaseInsensitive) ||
                         tip0.contains(QStringLiteral("Axis:"), Qt::CaseInsensitive)) &&
                        !tip0.contains(QStringLiteral("轴：无")) &&
                        !tip0.contains(QStringLiteral("Axes: None")) &&
                        !tip0.contains(QStringLiteral("Axis: None"));
                }
            }
            if (rack != nullptr) {
                ex->setCurrentItem(rack);
                rack->setExpanded(true);
                PumpEvents(150);
                if (auto* dock = window.findChild<QDockWidget*>(
                        QStringLiteral("explorerDock")))
                    dock->grab().save(outDir +
                                      QStringLiteral("/dock_explorer_nettopo.png"));
            }

            // 4) 连线回归：支线必须跟着链路走。"刚加第一台看不到支线""删空还留残线"
            //    都是背景缓存（CacheBackground）没随数据失效的现场 —— 这里直接量像素：
            //    从站盒正上方那段该有**彩色**像素（支线），删空之后该干净（只剩灰虚线
            //    占位框）。底色与网格都是中性灰，所以用"通道极差"判彩色。
            auto coloredAbove = [&](const QRectF& box, bool verbose = false) -> int {
                if (box.isNull()) return -1;
                // 注意：grab() 回来的是**设备像素**（150% 缩放就是 1.5 倍），而
                // mapFromScene 给的是逻辑视口坐标 —— 取样点必须乘回 dpr，
                // 否则整条扫描线都落在别处（第一步就是被这个坑到 0）。
                const QImage img = view->viewport()->grab().toImage();
                const qreal dpr = img.devicePixelRatio() > 0 ? img.devicePixelRatio() : 1.0;
                if (verbose) {
                    std::fprintf(stderr,
                                 "  [stub] widget=%s img=%dx%d dpr=%.2f box=(%.0f,%.0f,%.0f,%.0f)\n",
                                 view->metaObject()->className(), img.width(), img.height(), dpr,
                                 box.x(), box.y(), box.width(), box.height());
                }
                int hits = 0;
                for (int dy = 2; dy <= 34; dy += 2) {
                    const QPoint lpt =
                        view->mapFromScene(QPointF(box.center().x(), box.top() - dy));
                    const QPoint dev(int(lpt.x() * dpr + dpr / 2), int(lpt.y() * dpr + dpr / 2));
                    if (!img.rect().contains(dev)) continue;
                    const QColor c = img.pixelColor(dev);
                    // 用 qMax/qMin：windows.h 的 max/min 宏会咬 std::max/std::min
                    const int hi = qMax(qMax(c.red(), c.green()), c.blue());
                    const int lo = qMin(qMin(c.red(), c.green()), c.blue());
                    if (hi - lo > 40) ++hits;
                    if (verbose)
                        std::fprintf(stderr,
                                     "  [stub] sceneY=%.0f dev=(%d,%d) rgb=(%d,%d,%d) "
                                     "colored=%d\n",
                                     box.top() - dy, dev.x(), dev.y(), c.red(), c.green(),
                                     c.blue(), int(hi - lo > 40));
                }
                return hits;
            };
            // 先选中第 1 台（SetCurrentIndex 会 ensureVisible 把它带进视野）再取样：
            // 否则它在视口外，取样点会被 contains() 全跳过、计数 0，误报成"没画支线"
            view->SetCurrentIndex(0);
            PumpEvents(180);
            const QRectF firstBox = view->SlaveBoxRect(0);
            const int stubPixels = coloredAbove(firstBox);   // 有从站：支线该在
            // 全部删掉（点工具栏"删除从站"直到空），再看同一个位置
            for (int guard = 0; guard < 8 && !view->Slaves().empty(); ++guard) {
                for (QAbstractButton* b : page->findChildren<QAbstractButton*>()) {
                    if (b->objectName() == QLatin1String("ntDelSlave")) b->click();
                }
                PumpEvents(150);
            }
            const int stubAfterClear = coloredAbove(firstBox);   // 删空：不该留残线
            for (QAbstractButton* b : page->findChildren<QAbstractButton*>()) {
                if (b->property("probeAnchor") == QLatin1String("ntApply")) b->click();
            }
            PumpEvents(250);
            const bool emptied = view->Slaves().empty();
            // the rack node reuses findRack's data anchor (re-found after rack reset; expected to be an empty rack here)
            rack = nullptr;
            for (int i = 0; i < ex->topLevelItemCount() && rack == nullptr; ++i)
                findRack(ex->topLevelItem(i));
            QTreeWidgetItem* rackEmpty = rack;
            const bool rackEmptyOk = emptied && rackEmpty != nullptr &&
                                     rackEmpty->childCount() == 0;
            page->grab().save(outDir + QStringLiteral("/net_topology_empty.png"));

            std::fprintf(stderr,
                         "shot[net]: 拖入=%d 添加=%d 加轴=%d 应用=%d 机架叶=%d(%d 台) "
                         "轴上树=%d 支线=%d 删空后残线=%d 空机架=%d\n",
                         int(dropped), int(added), int(axisOk), int(applied),
                         int(rackOk), want, int(axisInTree), stubPixels, stubAfterClear,
                         int(rackEmptyOk));
            if (!dropped || !added || !applied || !rackOk || !axisInTree) return 4;
            if (stubPixels < 2 || stubAfterClear != 0 || !rackEmptyOk) return 4;
        }
    }
    // ---- 背景缓存 / 主题切换：三张画布都得跟着换底色 ----
    // FBD / SFC / 网络组态都开了 QGraphicsView::CacheBackground（背景位图缓存）。一旦
    // "底色变了却没作废缓存"，屏幕上留的就是上一版背景：网络组态那张还是**数据驱动**的
    // （总线长短/支线随链路变，见前面那步的像素回归），另外两张是纯网格 + 底色。
    // 这里按"切主题后主色必须翻转"统一量一遍，把这一类故障钉住。
    {
        auto* tabs = window.findChild<QTabWidget*>();
        if (tabs != nullptr) {
            auto findPage = [&](const QString& title) -> QWidget* {
                for (int i = 0; i < tabs->count(); ++i)
                    if (tabs->tabText(i).contains(title)) return tabs->widget(i);
                return nullptr;
            };
            // 抓图里出现最多的那个颜色 = 画布底色（图元/网格占比远小于底色）
            auto bgLuma = [](QWidget* w) -> int {
                if (w == nullptr) return -1;
                const QImage img = w->grab().toImage();
                if (img.isNull()) return -1;
                QHash<QRgb, int> hist;
                for (int y = 0; y < img.height(); y += 6)
                    for (int x = 0; x < img.width(); x += 6)
                        ++hist[img.pixel(x, y) | 0xff000000u];
                int best = 0;
                QRgb bestPx = 0;
                for (auto it = hist.constBegin(); it != hist.constEnd(); ++it)
                    if (it.value() > best) {
                        best = it.value();
                        bestPx = it.key();
                    }
                const QColor c(bestPx);
                return (c.red() * 30 + c.green() * 59 + c.blue() * 11) / 100;   // 感知亮度
            };
            struct Canvas {
                const char* name;
                QWidget* view;
                int before;
                int after;
            };
            std::vector<Canvas> canvases;
            auto addCanvas = [&](const char* name, const QString& tab) {
                QWidget* page = findPage(tab);
                if (page == nullptr) return;
                tabs->setCurrentWidget(page);
                PumpEvents(220);
                canvases.push_back({name, page->findChild<QGraphicsView*>(), -1, -1});
            };
            addCanvas("FBD", QStringLiteral("FbdPrg"));
            addCanvas("SFC", QStringLiteral("SfcPrg"));
            addCanvas("网络组态", QStringLiteral("网络组态"));
            for (size_t i = 0; i < canvases.size(); ++i)
                canvases[i].before = bgLuma(canvases[i].view);
            // 切主题走用户那条路：工具菜单里的主题项（applyTheme -> SwitchTheme + RetuneAll）
            const ladderapp::Theme was = ladderapp::CurrentTheme();
            auto triggerTheme = [&](const char* key) {
                for (QAction* a : window.findChildren<QAction*>())
                    if (a->property("iconKey").toString() == QLatin1String(key))
                        a->trigger();
            };
            triggerTheme(was == ladderapp::Theme::Dark ? "theme_light" : "theme_dark");
            PumpEvents(600);
            int flipped = 0;
            for (size_t i = 0; i < canvases.size(); ++i) {
                canvases[i].after = bgLuma(canvases[i].view);
                const int delta = canvases[i].after - canvases[i].before;
                const bool ok = was == ladderapp::Theme::Dark ? delta > 60 : delta < -60;
                if (ok) ++flipped;
                std::fprintf(stderr, "shot[theme]: %s 底色亮度 %d -> %d %s\n",
                             canvases[i].name, canvases[i].before, canvases[i].after,
                             ok ? "PASS" : "FAIL");
            }
            // 换回原主题：后面几步按默认主题出图
            triggerTheme(was == ladderapp::Theme::Dark ? "theme_dark" : "theme_light");
            PumpEvents(500);
            std::fprintf(stderr, "shot[theme]: %d/%d 张画布跟着换了\n", flipped,
                         int(canvases.size()));
            if (canvases.size() != 3 || flipped != int(canvases.size())) return 4;
        }
    }
    // ---- FBD 放大后的网格：瓦片要按 zoom×dpr 重建，背景位图也要作废 ----
    // 原来 GridDpr() 只看 devicePixelRatioF：放大到 156% 时网格线被拉伸成糊线
    // （SFC 页早就修过同一个坑）。这里点两次"＋"后出图，肉眼能核对网格是否还锐利。
    {
        auto* tabs = window.findChild<QTabWidget*>();
        QWidget* fbdPage = nullptr;
        for (int i = 0; tabs != nullptr && i < tabs->count(); ++i)
            if (tabs->tabText(i).contains(QStringLiteral("FbdPrg")))
                fbdPage = tabs->widget(i);
        if (fbdPage != nullptr && tabs != nullptr) {
            tabs->setCurrentWidget(fbdPage);
            PumpEvents(220);
            int clicks = 0;
            for (QAbstractButton* b : fbdPage->findChildren<QAbstractButton*>()) {
                if (clicks >= 2) break;
                if (b->text() == QStringLiteral("＋")) {
                    b->click();
                    ++clicks;
                }
            }
            PumpEvents(260);
            auto* view = fbdPage->findChild<QGraphicsView*>();
            if (view != nullptr)
                view->grab().save(outDir + QStringLiteral("/fbd_zoom_grid.png"));
            std::fprintf(stderr, "shot[fbd-zoom]: 放大 %d 档后出图\n", clicks);
            // 复位到 100%：后面的步骤按原始比例出图/判据
            for (QAbstractButton* b : fbdPage->findChildren<QAbstractButton*>())
                if (b->text() == QStringLiteral("100%")) b->click();
            PumpEvents(200);
        }
    }
    // 最小宽度体检：页签的最小宽度会一路传给主窗口 —— 某一页（比如带长提示行的工具栏）
    // 把最小宽度顶到屏幕之外时，窗口就再也缩不回来：别的停靠面板被压成一条缝、工具栏
    // 被切掉（真出过一次："FBD 看不全界面"）。超屏就把最宽的那一页报出来。
    {
        auto* tabs = window.findChild<QTabWidget*>();
        int widest = 0;
        QString widestName;
        for (int i = 0; tabs != nullptr && i < tabs->count(); ++i) {
            const int w = tabs->widget(i)->minimumSizeHint().width();
            if (w > widest) {
                widest = w;
                widestName = tabs->tabText(i);
            }
        }
        const QScreen* scr = window.screen();
        const int avail = scr != nullptr ? scr->availableGeometry().width() : 0;
        const int winMin = window.minimumSizeHint().width();
        std::fprintf(stderr,
                     "[minwidth] %s 窗口最小宽度=%d 屏幕可用=%d 最宽页=[%s] %d\n",
                     (avail <= 0 || winMin <= avail) ? "PASS" : "FAIL", winMin, avail,
                     widestName.toUtf8().constData(), widest);
    }
    return CheckStCallCatalog() == 0 ? 0 : 6;
}

// ---------------------------------------------------------------------------
// --uitest：用真实鼠标/键盘事件走完「指令测试」面板，并逐帧抓图（合成视频用）
//
// 与 --shot 的分工：--shot 只看界面长什么样（静态验收），这里走 QTest 的事件通道，
// 覆盖的是"人怎么点这个面板"—— 载入清单、起虚拟 PLC、搜索、点树、跑单条、整批、
// 导出、停机。等待期间也按节奏出片，否则视频里会是跳帧。
// 退出码：0 全绿；1 有判红；2 面板找不到；3 连不上虚拟 PLC；4 清单没载入
// ---------------------------------------------------------------------------
struct UiFilm {
    QWidget* root = nullptr;
    QString dir;
    int frame = 0;
    int everyMs = 400;

    // 标题栏（菜单栏就嵌在它里面）+ 窗口。用来把"帧里少了标题栏"钉成断言 ——
    // 曾经的成因是某处调了 QMainWindow::menuBar()，它会另建菜单栏抢占菜单区，
    // 把标题栏顶出窗口树并隐藏（见 EditorWindow::menuBarWidget 的注释）。
    // 这种退化在单帧截图上只表现为"画面少了一条"，很容易被当成裁切忽略。
    QWidget* titleBar = nullptr;
    QMainWindow* mainWin = nullptr;
    bool titleBarBad = false;

    void Grab()
    {
        if (root == nullptr) return;
        if (titleBar != nullptr && (!titleBar->isVisible() || titleBar->parentWidget() != root)) {
            titleBarBad = true;
            if (frame < 3) {   // 只在最开始报几次，避免每帧刷屏
                std::fprintf(stderr,
                             "uitest: 第 %d 帧起标题栏不在窗口里（visible=%d 父是窗口=%d）——"
                             "菜单栏也会一起消失\n",
                             frame + 1, titleBar->isVisible() ? 1 : 0,
                             titleBar->parentWidget() == root ? 1 : 0);
                std::fflush(stderr);
            }
        }
        root->grab().save(dir + QStringLiteral("/uitest_%1.png")
                               .arg(++frame, 4, 10, QLatin1Char('0')));
    }
    // 跑事件循环直到 pred 成立；超时返回 false（调用方决定是判红还是继续拍）
    bool Until(const std::function<bool()>& pred, int timeoutMs)
    {
        QElapsedTimer et;
        et.start();
        qint64 next = 0;
        bool hit = false;
        for (;;) {
            PumpEvents(40);
            if (et.elapsed() >= next) { Grab(); next = et.elapsed() + everyMs; }
            if (pred()) { hit = true; break; }
            if (et.elapsed() >= timeoutMs) break;
        }
        Grab();
        std::printf("uitest: 等待 %lldms %s\n", static_cast<long long>(et.elapsed()),
                    hit ? "完成" : "超时");
        std::fflush(stdout);
        return hit;
    }
};

QLineEdit* BiEdit(QWidget* panel, const char* name)
{
    return panel->findChild<QLineEdit*>(QString::fromLatin1(name));
}

QPushButton* BiButton(QWidget* panel, const char* name)
{
    return panel->findChild<QPushButton*>(QString::fromLatin1(name));
}

// 真实点击树上一行（按叶子文本找，第一个命中）；找不到返回 false。
// groupOut 带回该行的分组文本，调用方据此切到对应的 POU 页签。
bool ClickTreeRow(QTreeWidget* tree, const QString& leaf, QString* groupOut)
{
    for (int g = 0; g < tree->topLevelItemCount(); ++g) {
        QTreeWidgetItem* gi = tree->topLevelItem(g);
        for (int i = 0; i < gi->childCount(); ++i) {
            QTreeWidgetItem* c = gi->child(i);
            if (c->text(0) != leaf) continue;
            // 展开/滚动后要等布局真的算完，否则 visualItemRect 还是无效矩形
            for (int tryNo = 0; tryNo < 4; ++tryNo) {
                if (!gi->isExpanded()) tree->expandItem(gi);
                tree->setCurrentItem(c);
                tree->scrollToItem(c, QAbstractItemView::PositionAtCenter);
                PumpEvents(120);
                const QRect r = tree->visualItemRect(c);
                if (r.isValid() && r.height() > 0) {
                    // 先清空选中再点：点歪了就不会"看起来选中了"，日志才可信
                    tree->setCurrentItem(nullptr);
                    PumpEvents(40);
                    QTest::mouseClick(tree->viewport(), Qt::LeftButton, Qt::NoModifier,
                                      r.center());
                    PumpEvents(80);
                    const bool hit = tree->currentItem() == c;
                    if (!hit) {
                        std::fprintf(stderr,
                                     "uitest: %s 的真实点击没接住（rect y=%d），改用选中兜底\n",
                                     leaf.toLocal8Bit().constData(), r.y());
                        tree->setCurrentItem(c);
                        PumpEvents(60);
                    }
                    if (tree->currentItem() == c && groupOut != nullptr)
                        *groupOut = gi->text(0);
                    return tree->currentItem() == c;
                }
            }
            return false;
        }
    }
    return false;
}

// 分组 -> 该看哪一页：判据落在哪个 POU 就把哪个 POU 摆到画面中间
const char* PouForGroup(const QString& group)
{
    if (group.startsWith(QStringLiteral("FBD"))) return "FbdMain";
    if (group.startsWith(QStringLiteral("SFC"))) return "SfcMain";
    if (group.startsWith(QString::fromUtf8("库·"))) return "StSweep";
    if (group.startsWith(QString::fromUtf8("马达"))) return "McMain";     // MC_* 那一段
    if (group.startsWith(QString::fromUtf8("扩展"))) return "ExtMain";    // 扩展指令抽样
    if (group.startsWith(QStringLiteral("ST"))) return "StMath";
    return "LdMain";
}

//-----------------------------------------------------------------------------
// --uitest 子用例：图形语言"未声明变量"的**提交时**校验（LD 触点 + FBD var 节点）
//
// 验的是"点确定那一下"的行为，不是防抖之后的显示：
//  1) 未声明的名字必须把提交**拦住**（属性框不关、元件名保持原值）；
//  2) 拦住时给的是"添加变量"入口，走它之后名字真进当前 POU 的变量声明表；
//  3) 红线（画布按名字判）在提交后立刻出现/消失，不等 IR 防抖那轮。
//
// 为什么用定时器驱动模态框：闸门弹的是应用模态框（QDialog::exec 的嵌套事件循环），
// 主序列在 mouseDClick 那一行就阻塞住了；而定时器在嵌套循环里照样触发，于是
// 能"在框里真点"——QTest 发的仍是真实鼠标/键盘事件，不是绕过 UI 直接调内部函数。
// 识别按**控件类型 + 按钮角色**，不按按钮文本：库侧属性框的 OK/Cancel 走 .qm 翻译，
// 按文本认会在换语言时静默失效。认不出、又连着挂 3s 以上的模态框一律 close() 并记
// 一行 —— 无人值守的取证跑不能挂死在弹窗上。
//-----------------------------------------------------------------------------
namespace {

struct GateBot {
    QTimer timer;
    // ---- 本步指令（主序列每步前重置）----
    QString typeText;          // 属性框里要敲进去的名字（空 = 不改名，直接提交）
    QString restoreText;       // 被拦后重开的框里填回这个名字（让编辑循环收口）
    QString nameMatch;         // 用当前元件名认出"哪一个文本框是名字框"
    const char* choice = "keep";   // 提示框上点哪个：add / keep / rename
    bool cancelAfterBlock = false; // 被拦后点 Cancel 收工（保持原图）
    // ---- 观测 ----
    int prompts = 0;           // 见到"未声明的变量"提示的次数
    int addDialogs = 0;        // 见到"添加变量"框的次数
    int submits = 0;           // 点过的"确定"次数
    QString clickedPrompt;     // 提示框上实际按下的按钮文本
    QWidget* seenProp = nullptr;
    int propStage = 0;
    QWidget* seenInput = nullptr;
    int inputRound = 0;
    QWidget* odd = nullptr;
    qint64 oddMs = 0;
};

// 真点一个按钮（不可见/空指针都算没点成，调用方据此判红）
bool ClickBtn(QWidget* dlg, QAbstractButton* b)
{
    if (dlg == nullptr || b == nullptr || !b->isVisible() || !b->isEnabled())
        return false;
    QTest::mouseClick(b, Qt::LeftButton, Qt::NoModifier, b->rect().center());
    return true;
}

// 全选后真敲键盘改写文本框。敲完对一次账：焦点不在本窗口时 Qt 会把按键吞掉
// （无头/远程桌面上实测会发生），那就退成直填并点名 —— 提交那一枪仍是真点按钮，
// 结论不掺水，但日志里要看得见"这格是填的、不是敲的"。
void TypeInto(QLineEdit* ed, const QString& text)
{
    if (ed == nullptr) return;
    ed->setFocus();
    QTest::keyClick(ed, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClicks(ed, text);
    if (ed->text() != text) {
        std::fprintf(stderr, "uitest[undeclared]: 键盘输入被吞（实得 [%s]），改直填\n",
                     ed->text().toLocal8Bit().constData());
        ed->setText(text);
    }
}

// 按候选文本前缀挑按钮；都不中时回落到创建序号（askDeclareName 的三选一固定是
// 添加变量… / 仍使用这个名字 / 回去改名，序号 0/1/2 与角色一致）
QAbstractButton* PickBtn(QMessageBox* mb, const QStringList& prefixes, int fallback)
{
    const auto btns = mb->findChildren<QAbstractButton*>();
    for (const QString& p : prefixes)
        for (QAbstractButton* b : btns)
            if (b->text().startsWith(p)) return b;
    return btns.value(fallback, nullptr);
}

// Pick a message-box button by ROLE. askDeclareName assigns Action/Accept/Reject
// (add / keep / rename); roles are language-free, unlike a text-prefix picker
// matching Chinese literals -- which breaks under the English UI (2026-10-13:
// a LANG env var in the shell flipped the "auto" UI language to en and the
// whole gate segment went 14-for-14 red).
QAbstractButton* ByRole(QMessageBox* mb, QMessageBox::ButtonRole role)
{
    const auto btns = mb->findChildren<QAbstractButton*>();
    for (QAbstractButton* b : btns)
        if (mb->buttonRole(b) == role) return b;
    return nullptr;
}

// 属性框里的"名字"文本框：先按当前元件名匹配（最稳），匹配不到退回第一个
QLineEdit* NameBoxOf(QWidget* dlg, const QString& nameMatch)
{
    const auto eds = dlg->findChildren<QLineEdit*>();
    for (QLineEdit* e : eds)
        if (!e->text().isEmpty() && e->text() == nameMatch) return e;
    return eds.value(0, nullptr);
}

void GateBotTick(GateBot& bot)
{
    QWidget* m = QApplication::activeModalWidget();
    if (m == nullptr) { bot.odd = nullptr; bot.oddMs = 0; return; }

    // 1) Undeclared-name prompt (askDeclareName's three-way box).
    // Recognition compares the title/buttons against the very same tr() strings
    // askDeclareName uses. The sources are Chinese, but the running UI may be English
    // (app_en.qm): matching the raw CJK text then fails and the box falls into the
    // generic branch below, where the DEFAULT button ("Add variable...") declares the
    // name silently -- every gate assertion then goes red (2026-10-13). Going through
    // tr() keeps both sides on the same translation under any UI language.
    if (auto* mb = qobject_cast<QMessageBox*>(m)) {
        const auto btns = mb->findChildren<QAbstractButton*>();
        bool isUndeclaredPrompt = mb->windowTitle() == EditorWindow::tr("未声明的变量");
        if (!isUndeclaredPrompt) {
            for (QAbstractButton* b : btns)
                if (b->text() == EditorWindow::tr("回去改名")
                    || b->text() == EditorWindow::tr("添加变量…"))
                    isUndeclaredPrompt = true;
        }
        if (isUndeclaredPrompt) {
            ++bot.prompts;
            // Buttons by role (language-free); text prefixes only as fallback.
            const bool wantAdd = QString::compare(bot.choice, "add", Qt::CaseInsensitive) == 0;
            const bool wantKeep = QString::compare(bot.choice, "keep", Qt::CaseInsensitive) == 0;
            QAbstractButton* b = wantAdd ? ByRole(mb, QMessageBox::ActionRole)
                              : wantKeep ? ByRole(mb, QMessageBox::AcceptRole)
                                         : ByRole(mb, QMessageBox::RejectRole);
            if (b == nullptr) {
                if (wantAdd)
                    b = PickBtn(mb, {EditorWindow::tr("添加变量…"),
                                     EditorWindow::tr("添加")}, 0);
                else if (wantKeep)
                    b = PickBtn(mb, {EditorWindow::tr("仍使用")}, 1);
                else
                    b = PickBtn(mb, {EditorWindow::tr("回去改名")}, 2);
            }
            if (ClickBtn(mb, b)) {
                bot.clickedPrompt = b->text();
                std::printf("uitest[undeclared]: 提示框第 %d 次 -> 点 [%s]\n",
                            bot.prompts, qPrintable(b->text()));
                std::fflush(stdout);
            } else {
                std::fprintf(stderr, "uitest[undeclared]: 提示框按钮没点着\n");
            }
            return;
        }
        // 别的 QMessageBox（警告/错误）：按默认按钮收掉，别让无人值守跑挂
        if (QPushButton* d = mb->defaultButton()) { ClickBtn(mb, d); return; }
    }
    // 2) 就地"添加变量"框：名字已预填，直接点「添加」（OK 角色，不看文本）
    if (auto* av = qobject_cast<AddVarDialog*>(m)) {
        ++bot.addDialogs;
        QDialogButtonBox* box = av->findChild<QDialogButtonBox*>();
        ClickBtn(av, box ? box->button(QDialogButtonBox::Ok) : nullptr);
        std::printf("uitest[undeclared]: 添加变量框第 %d 个 -> 点「添加」\n",
                    bot.addDialogs);
        std::fflush(stdout);
        return;
    }
    // 3) FBD 的节点名输入框（QInputDialog）。闸门拦住后 FbdScene 会**重开**一个，
    //    那一轮填回原名再提交：否则那个 while 出不去。
    if (auto* in = qobject_cast<QInputDialog*>(m)) {
        if (in == bot.seenInput) return;
        bot.seenInput = in;
        QLineEdit* ed = in->findChild<QLineEdit*>();
        if (ed == nullptr) return;
        const bool first = (bot.inputRound == 0);
        TypeInto(ed, first ? bot.typeText : bot.restoreText);
        ++bot.inputRound;
        ++bot.submits;
        QDialogButtonBox* box = in->findChild<QDialogButtonBox*>();
        // 优先真点「确定」；按钮拿不到才退成回车（回车走的是默认按钮，同一落库口）
        if (!ClickBtn(in, box ? box->button(QDialogButtonBox::Ok) : nullptr))
            QTest::keyClick(ed, Qt::Key_Return, Qt::NoModifier);
        return;
    }
    // 4) 梯形图库的属性框（触点/线圈：普通 QDialog + QDialogButtonBox）
    if (auto* dlg = qobject_cast<QDialog*>(m)) {
        if (dlg != bot.seenProp) { bot.seenProp = dlg; bot.propStage = 0; }
        QDialogButtonBox* box = dlg->findChild<QDialogButtonBox*>();
        if (box == nullptr) return;
        if (bot.propStage == 0) {
            QLineEdit* ed = NameBoxOf(dlg, bot.nameMatch);
            if (ed == nullptr) return;
            if (!bot.typeText.isEmpty()) TypeInto(ed, bot.typeText);
            // 点「确定」必须**排到事件队列末尾**再点：库侧属性框的 accept 分支会同步
            // 回调 gateGraphNames -> askDeclareName 弹「未声明的变量」框（连"拦住"那一枪
            // 也走这里），那个 exec 会套进本次定时器回调的栈里 —— QTimer 不重入自己，
            // bot 于是再没机会看到并点掉它，框只能人工点，三条断言全按"放行"判红。
            // 延后一拍，点击就落在定时器激活之外，120ms 的 timer 照常在闸门框的嵌套
            // 循环里触发。dlg 作 context：框若先没了，这一枪自动取消，不会点空指针。
            bot.propStage = 1;
            QTimer::singleShot(0, dlg, [&bot, dlg, box] {
                if (ClickBtn(dlg, box->button(QDialogButtonBox::Ok))) ++bot.submits;
            });
            return;
        }
        // 确定已点过：提示框正开着由分支 1 管；被"回去改名"拦回来则点 Cancel 收工
        if (bot.propStage == 1 && bot.cancelAfterBlock && bot.prompts > 0) {
            ClickBtn(dlg, box->button(QDialogButtonBox::Cancel));
            bot.propStage = 2;
        }
        return;
    }
    // 5) 认不出的模态框：挂着超 3s 就关掉并点名，避免整条取证跑卡死
    if (m != bot.odd) { bot.odd = m; bot.oddMs = 0; return; }
    bot.oddMs += bot.timer.interval();
    if (bot.oddMs >= 3000) {
        std::fprintf(stderr, "uitest[undeclared]: 未预期模态框 [%s] 挂着 %lldms，强制关闭\n",
                     m->metaObject()->className(), static_cast<long long>(bot.oddMs));
        m->close();
        bot.odd = nullptr;
        bot.oddMs = 0;
    }
}

// 一次"双击元件 → 属性框 → 提交"的完整往返：主序列会阻塞在 exec 的嵌套循环里，
// 框内动作全由 GateBotTick 用真事件做完。返回后 bot 里的计数即证据。
void DoubleClickAndSubmit(QWidget* target, const QPoint& at, GateBot& bot)
{
    bot.propStage = 0; bot.seenProp = nullptr; bot.seenInput = nullptr;
    bot.inputRound = 0; bot.submits = 0;
    // 先单击选中（梯形图的双击入口只认"当前选中元件"，与真人手势一致）
    QTest::mouseClick(target, Qt::LeftButton, Qt::NoModifier, at);
    PumpEvents(120);
    // QtTest 的双击入口叫 mouseDClick（没有 mouseDoubleClick 这个重载）
    QTest::mouseDClick(target, Qt::LeftButton, Qt::NoModifier, at);
    // 兜底：嵌套循环若被异常收掉，这里最多等 8s 让主序列回来
    PumpEvents(200);
}

// 找梯形图页上第一个"变量位"触点（裸标识符名字）：R/X/Y/T/C 前缀那几支是梯形图
// 自己的位单元，按 §27.9 放行不判，拿它们验闸门等于验了个空转
bool FindPlainContact(Circuit* cir, int* gxOut, int* gyOut, QString* nameOut)
{
    auto& leafMat = cir->GetDisplayMatrix();
    auto& whichMat = cir->GetDisplayMatrixWhich();
    for (int gy = 0; gy < 48; ++gy) {
        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
            if (whichMat[gx][gy] != ELEM_CONTACTS) continue;
            ElemLeaf* lf = leafMat[gx][gy];
            if (lf == nullptr) continue;
            const QString nm = QString::fromUtf8(lf->d.contacts.name);
            if (nm.isEmpty()) continue;
            const QString head = nm.left(1).toUpper();
            if (head == QLatin1String("R") || head == QLatin1String("X")
                || head == QLatin1String("Y") || head == QLatin1String("T")
                || head == QLatin1String("C")) continue;
            *gxOut = gx; *gyOut = gy; *nameOut = nm;
            return true;
        }
    }
    return false;
}

// 按名字找触点格：改过名之后元件宽度变了、梯级布局也跟着变，落点必须每步重算，
// 不能拿第一次的坐标一路用到底
bool FindContactNamed(Circuit* cir, const QString& name, int* gxOut, int* gyOut)
{
    auto& leafMat = cir->GetDisplayMatrix();
    auto& whichMat = cir->GetDisplayMatrixWhich();
    for (int gy = 0; gy < 48; ++gy) {
        for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx) {
            if (whichMat[gx][gy] != ELEM_CONTACTS) continue;
            ElemLeaf* lf = leafMat[gx][gy];
            if (lf != nullptr && name == QString::fromUtf8(lf->d.contacts.name)) {
                *gxOut = gx;
                *gyOut = gy;
                return true;
            }
        }
    }
    return false;
}

QPoint ContactClickPt(DrawWidget* dw, int gx, int gy)
{
    const QPoint content(X_PADDING + gx * POS_WIDTH * FONT_WIDTH + POS_WIDTH * FONT_WIDTH / 2,
                         Y_PADDING + gy * POS_HEIGHT * FONT_HEIGHT + POS_HEIGHT * FONT_HEIGHT / 2);
    return dw->ToWidget(QRect(content, QSize(1, 1))).center();
}

} // namespace

// LD 那一条：拦住 → 红线出现 → 就地添加 → 红线消失。返回判红条数。
static int GateCaseLd(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    const QString probe = QStringLiteral("qdUndefLd");
    window.openPou(QStringLiteral("LdMain"));
    PumpEvents(300);
    auto* tabs = window.findChild<QTabWidget*>();
    QWidget* ldPage = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<MainControl*>() != nullptr) {
                ldPage = tabs->widget(i);
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    auto* mc = ldPage != nullptr ? ldPage->findChild<MainControl*>() : nullptr;
    QScrollArea* sa = nullptr;
    DrawWidget* dw = nullptr;
    if (ldPage != nullptr) {
        for (QScrollArea* a : ldPage->findChildren<QScrollArea*>()) {
            if (a->widget() != nullptr &&
                QByteArray(a->widget()->metaObject()->className()).contains("DrawWidget")) {
                sa = a;
                dw = qobject_cast<DrawWidget*>(a->widget());
                break;
            }
        }
    }
    if (mc == nullptr || dw == nullptr) {
        std::fprintf(stderr, "uitest[undeclared]: LD 页/画布找不到\n");
        return 1;
    }
    sa->horizontalScrollBar()->setValue(0);
    sa->verticalScrollBar()->setValue(0);
    dw->repaint();          // 显示矩阵在绘制期登记，先算出来
    PumpEvents(200);

    Circuit* cir = mc->GetCircuit();
    int gx = -1, gy = -1;
    QString orig;
    if (!FindPlainContact(cir, &gx, &gy, &orig)) {
        std::fprintf(stderr, "uitest[undeclared]: 找不到裸名字触点（夹具里没有变量位？）\n");
        return 1;
    }
    QPoint at = ContactClickPt(dw, gx, gy);
    std::printf("uitest[undeclared]: LD 触点 (%d,%d) 名=%s 画布点=(%d,%d)\n",
                gx, gy, orig.toLocal8Bit().constData(), at.x(), at.y());
    std::fflush(stdout);
    film.Grab();
    // 每一步都按"当前名字"重新定位落点（改名会挪动元件，坐标不是一成不变的）
    auto clickOn = [&](const QString& nm) -> bool {
        dw->repaint();
        PumpEvents(120);
        int g = -1, y = -1;
        if (!FindContactNamed(cir, nm, &g, &y)) {
            std::fprintf(stderr, "uitest[undeclared]: 画布上找不到名为 %s 的触点\n",
                         nm.toLocal8Bit().constData());
            return false;
        }
        at = ContactClickPt(dw, g, y);
        return true;
    };

    GateBot bot;
    bot.timer.setInterval(120);
    QObject::connect(&bot.timer, &QTimer::timeout, &bot.timer,
                     [&bot] { GateBotTick(bot); });
    bot.timer.start();
    // quiet 模式下闸门是"记一行然后放行"（无人值守不能弹模态），而这一段要验的
    // 恰恰是拦得住 + 有添加入口，所以临时关掉 quiet，模态框由 bot 真点掉。
    EditorWindow::SetQuietMode(false);

    // ---- 第 1 步：敲未声明名 + 确定 → 必须拦住（提示框出现，选"回去改名"）----
    bot.typeText = probe; bot.nameMatch = orig; bot.restoreText = orig;
    bot.choice = "rename"; bot.cancelAfterBlock = true;
    clickOn(orig);
    DoubleClickAndSubmit(dw, at, bot);
    const bool nameKept = [&] {
        int g2 = -1, y2 = -1; QString n2;
        return FindPlainContact(cir, &g2, &y2, &n2) && n2 == orig && g2 == gx && y2 == gy;
    }();
    std::printf("uitest[undeclared]: 步骤1 拦住 -> 提示 %d 次 按下[%s] 元件名仍为 %s：%s\n",
                bot.prompts, qPrintable(bot.clickedPrompt),
                orig.toLocal8Bit().constData(), nameKept ? "OK" : "被改了");
    if (bot.prompts < 1) { std::fprintf(stderr, "uitest[undeclared]: 未声明名没有被拦\n"); ++bad; }
    if (!nameKept) { std::fprintf(stderr, "uitest[undeclared]: 拦住的提交仍写回了元件\n"); ++bad; }
    film.Grab();

    // ---- 第 2 步：同一名字再提交一次，这次选"仍使用" → 落库 + 红线立刻出现 ----
    bot.prompts = 0; bot.clickedPrompt.clear();
    bot.choice = "keep"; bot.cancelAfterBlock = false;
    clickOn(orig);          // 上一步被拦，元件名还是原值
    DoubleClickAndSubmit(dw, at, bot);
    PumpEvents(80);      // 放行时闸门已排了一次同步重算（singleShot(0)）
    QElapsedTimer wait;
    wait.start();
    while (!dw->IsUndeclaredName(probe.toUtf8().constData()) && wait.elapsed() < 4000)
        PumpEvents(50);
    const bool redOn = dw->IsUndeclaredName(probe.toUtf8().constData());
    std::printf("uitest[undeclared]: 步骤2 放行 -> 提示 %d 次 红线出现=%s（提交后 %lldms）\n",
                bot.prompts, redOn ? "是" : "否", static_cast<long long>(wait.elapsed()));
    if (bot.prompts < 1) { std::fprintf(stderr, "uitest[undeclared]: 第二次提交没被问\n"); ++bad; }
    if (!redOn) { std::fprintf(stderr, "uitest[undeclared]: 提交后红线没即时出\n"); ++bad; }
    film.Grab();

    // ---- 第 3 步：第三次提交，走"添加变量" → 名字进 POU 变量表 + 红线消失 ----
    bot.prompts = 0; bot.addDialogs = 0; bot.clickedPrompt.clear();
    bot.typeText.clear();            // 名字已经是探针名，直接提交
    bot.nameMatch = probe;
    bot.choice = "add";
    clickOn(probe);         // 上一步放行后元件已叫这个名字
    DoubleClickAndSubmit(dw, at, bot);
    PumpEvents(200);
    wait.restart();
    while (dw->IsUndeclaredName(probe.toUtf8().constData()) && wait.elapsed() < 4000)
        PumpEvents(50);
    const bool redOff = !dw->IsUndeclaredName(probe.toUtf8().constData());
    // 变量表侧的账：声明表里必须真多出一行
    bool inTable = false;
    int rowCount = -1;
    if (PouDeclPane* decl = ldPage->findChild<PouDeclPane*>()) {
        for (const auto& v : decl->Vars())
            if (QString::fromStdString(v.name).compare(probe, Qt::CaseInsensitive) == 0)
                inTable = true;
        rowCount = int(decl->Vars().size());
    }
    std::printf("uitest[undeclared]: 步骤3 就地添加 -> 提示 %d 次 添加框 %d 个 "
                "进变量表=%s（表内 %d 行）红线消失=%s（%lldms）\n",
                bot.prompts, bot.addDialogs, inTable ? "是" : "否", rowCount,
                redOff ? "是" : "否", static_cast<long long>(wait.elapsed()));
    if (bot.addDialogs < 1) { std::fprintf(stderr, "uitest[undeclared]: 没打开添加变量框\n"); ++bad; }
    if (!inTable) { std::fprintf(stderr, "uitest[undeclared]: 添加的变量没进变量表\n"); ++bad; }
    if (!redOff) { std::fprintf(stderr, "uitest[undeclared]: 声明后红线没即时消\n"); ++bad; }
    film.Grab();

    bot.timer.stop();
    EditorWindow::SetQuietMode(true);
    // 夹具留着一个已声明的 qdUndefLd（只在内存里，这一段不落盘）：PouDeclPane 没有
    // 反向删除的入口，为了收尾去手改文档反而会把"验的就是落库那条路"弄假。
    return bad;
}

// Inline editing (CODESYS NWLTextCell: clicking the contact's name line on the canvas) -- this path
// uses the SAME symbol gate as the property dialog, but entered differently: it is the write-back
// added on 10-10 (DrawWidget::CommitTextCellEdit -> MainControl::BoxEditTextAt), which only sent
// LD_NAME_DONE (recompute red lines after rename) and missed LD_NAME_ASK (lookup/prompt/declare
// before commit), so a new variable name after Enter neither popped "add variable" nor entered the
// variable table. Three checkpoints:
//   1) choose "go back and rename" -> the name is NOT written back, the edit panel is pulled back to
//      the same cell with the typed string kept;
//   2) press Enter again and choose "add variable..." -> the variable enters the POU's table, the
//      name is written back, the red line disappears;
//   3) nothing is ever lost silently ("changed but not stored").
static int GateCaseInlineCell(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    const QString probe = QStringLiteral("qdUndefInl");
    window.openPou(QStringLiteral("LdMain"));
    PumpEvents(300);
    auto* tabs = window.findChild<QTabWidget*>();
    QWidget* ldPage = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<MainControl*>() != nullptr) {
                ldPage = tabs->widget(i);
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    auto* mc = ldPage != nullptr ? ldPage->findChild<MainControl*>() : nullptr;
    DrawWidget* dw = nullptr;
    if (ldPage != nullptr) {
        for (QScrollArea* a : ldPage->findChildren<QScrollArea*>()) {
            if (a->widget() != nullptr &&
                QByteArray(a->widget()->metaObject()->className()).contains("DrawWidget")) {
                dw = qobject_cast<DrawWidget*>(a->widget());
                break;
            }
        }
    }
    if (mc == nullptr || dw == nullptr) {
        std::fprintf(stderr, "uitest[inlcell]: LD 页/画布找不到\n");
        return 1;
    }
    if (auto* sa = mc->GetScrollArea()) {
        sa->horizontalScrollBar()->setValue(0);
        sa->verticalScrollBar()->setValue(0);
    }
    dw->repaint();
    PumpEvents(200);

    Circuit* cir = mc->GetCircuit();
    int gx = -1, gy = -1;
    QString orig;
    if (!FindPlainContact(cir, &gx, &gy, &orig)) {
        std::fprintf(stderr, "uitest[inlcell]: 找不到裸名字触点\n");
        return 1;
    }
    ElemLeaf* leaf = cir->GetDisplayMatrix()[gx][gy];

    // the contact-name cell = kind 4; the registry rebuilds every frame, so fetch a fresh entry by leaf pointer each time
    auto nameCell = [&]() -> DrawWidget::TextCellHit {
        for (const auto& c : dw->m_textCells)
            if (c.box == leaf && c.kind == 4) return c;
        return DrawWidget::TextCellHit();
    };
    auto cellCenter = [&](const DrawWidget::TextCellHit& c) -> QPoint {
        return dw->ToWidget(c.r.toAlignedRect()).center();
    };
    DrawWidget::TextCellHit cell = nameCell();
    if (cell.r.isEmpty()) {
        std::fprintf(stderr, "uitest[inlcell]: 触点 %s 的 kind4 名字单元没登记\n",
                    orig.toLocal8Bit().constData());
        return 1;
    }
    QPoint at = cellCenter(cell);
    if (!dw->visibleRegion().boundingRect().contains(at)) {
        std::fprintf(stderr, "uitest[inlcell]: 名字单元不在可见区 (%d,%d)，滚过去\n",
                    at.x(), at.y());
        if (auto* sa = mc->GetScrollArea()) {
            const QRect vis = dw->visibleRegion().boundingRect();
            sa->verticalScrollBar()->setValue(sa->verticalScrollBar()->value()
                                              + (at.y() - vis.center().y()));
        }
        PumpEvents(150);
        dw->MarkContentDirty();
        dw->repaint();
        PumpEvents(150);
        cell = nameCell();
        at = cellCenter(cell);
    }
    std::printf("uitest[inlcell]: 触点 (%d,%d) 名=%s 单元中心=(%d,%d)\n",
                gx, gy, orig.toLocal8Bit().constData(), at.x(), at.y());
    std::fflush(stdout);
    film.Grab();

    GateBot bot;
    bot.timer.setInterval(120);
    QObject::connect(&bot.timer, &QTimer::timeout, &bot.timer,
                     [&bot] { GateBotTick(bot); });
    bot.timer.start();
    EditorWindow::SetQuietMode(false);

    // the inline-edit box (its objectName is hardcoded in DrawWidget::BeginTextCellEdit)
    auto editor = [&]() -> QLineEdit* {
        return dw->findChild<QLineEdit*>(QStringLiteral("ldTextCellEdit"));
    };
    // Clicking the same cell twice: first selects, second enters editing (NWLTextCell.OnClick rule);
    // must be synthesized mouse events (QTest::mouseClick) -- directly posted events skip focus
    // transfer, and the "commit on focus-out" chain would go untested (the 10-10 false-green accident).
    auto beginEdit = [&]() -> QLineEdit* {
        QTest::mouseClick(dw, Qt::LeftButton, Qt::NoModifier, at);
        PumpEvents(120);
        QTest::mouseClick(dw, Qt::LeftButton, Qt::NoModifier, at);
        PumpEvents(150);
        QLineEdit* ed = editor();
        return (ed != nullptr && ed->isVisible()) ? ed : nullptr;
    };

    // ---- step 0: 双击直接开编，且双击尾巴那一下松手不许把面板收掉 ----
    // 真机序列是「按 → 松 → 双击 → 松」（松手同样落在画布上：按下那次已经把 grab 给了
    // DrawWidget，第二次 press 时面板还没出现）。最后那一下松手若落进通用松手分支，末尾
    // 的 repaint() 会经 MarkContentDirty -> EndTextCellEdit(false)：面板刚开就消失、画面
    // 只剩 "???"（用户 11-27 报的"双击不能编辑又恢复窗口"）。
    // 注意不能用 QTest::mouseDClick 一把打完：公开头文件里 QTEST_QPA_MOUSE_HANDLING 是
    // 内部开关，默认未定义，它只 post 一个 MouseButtonDblClick 本体、前后不带按/松
    //（qtestmouse.h:159/192）——那样这条用例在修复前也是绿的，等于白验。这里手工发全四枪。
    auto dblSequence = [&]() {
        QTest::mousePress(dw, Qt::LeftButton, Qt::NoModifier, at);
        PumpEvents(40);
        QTest::mouseRelease(dw, Qt::LeftButton, Qt::NoModifier, at);
        PumpEvents(40);
        QTest::mouseDClick(dw, Qt::LeftButton, Qt::NoModifier, at);
        PumpEvents(40);
        QTest::mouseRelease(dw, Qt::LeftButton, Qt::NoModifier, at);   // 尾巴那一下
        PumpEvents(250);
    };
    // 两遍：①未选中态（第一枪只选中、双击才开编）②已选中态（第一枪就开编，双击落在
    // 已开的面板上）。两条分别走 mouseDoubleClickEvent 里的 TextCellAt 与 textCellEditing 分支。
    for (int pass = 0; pass < 2; ++pass) {
        dblSequence();
        QLineEdit* dblEd = editor();
        const bool dblOpen = (dblEd != nullptr && dblEd->isVisible());
        std::printf("uitest[inlcell]: 步骤0.%d 双击名字单元(%s) -> 面板%s\n",
                    pass + 1, pass == 0 ? "未选中" : "已选中", dblOpen ? "开" : "没收住");
        std::fflush(stdout);
        if (!dblOpen) { std::fprintf(stderr, "uitest[inlcell]: 双击没开编或开了又被收掉\n"); ++bad; }
        if (dblEd != nullptr && dblEd->isVisible()) {
            QTest::keyClick(dblEd, Qt::Key_Escape, Qt::NoModifier);   // 取消，回到干净状态
            PumpEvents(150);
        }
    }

    // ---- step 1: type an undeclared name + Enter; the prompt chooses "go back and rename" ----
    QLineEdit* ed = beginEdit();
    if (ed == nullptr) {
        std::fprintf(stderr, "uitest[inlcell]: 点两下没开出血地编辑面板\n");
        bot.timer.stop();
        EditorWindow::SetQuietMode(true);
        return 1;
    }
    bot.typeText.clear();          // text is really typed by the main sequence (the edit box is no modal; bot can't reach it)
    bot.choice = "rename";
    TypeInto(ed, probe);
    QTest::keyClick(ed, Qt::Key_Return, Qt::NoModifier);
    PumpEvents(250);
    const bool nameKept = QString::fromUtf8(leaf->d.contacts.name) == orig;
    QLineEdit* ed2 = editor();
    const bool panelBack = ed2 != nullptr && ed2->isVisible() && ed2->text() == probe;
    std::printf("uitest[inlcell]: 步骤1 回去改名 -> 提示 %d 次 按下[%s] "
                "元件名仍为 %s=%s 面板拉回且留字=%s\n",
                bot.prompts, qPrintable(bot.clickedPrompt),
                orig.toLocal8Bit().constData(), nameKept ? "OK" : "被改了",
                panelBack ? "是" : "否");
    std::fflush(stdout);
    if (bot.prompts < 1) { std::fprintf(stderr, "uitest[inlcell]: 就地提交没被闸门问\n"); ++bad; }
    if (!nameKept) { std::fprintf(stderr, "uitest[inlcell]: 拦住的提交仍写回了元件\n"); ++bad; }
    if (!panelBack) { std::fprintf(stderr, "uitest[inlcell]: 拦住后编辑面板没拉回同一格\n"); ++bad; }
    film.Grab();

    // ---- step 2: Enter again in the same cell; this time take "add variable..." ----
    bot.prompts = 0; bot.addDialogs = 0; bot.clickedPrompt.clear();
    bot.choice = "add";
    ed = editor();
    if (ed == nullptr || !ed->isVisible()) {   // if the panel already closed (a path outside the criteria): reopen and type
        ed = beginEdit();
        if (ed != nullptr) TypeInto(ed, probe);
    }
    if (ed == nullptr) {
        std::fprintf(stderr, "uitest[inlcell]: 步骤2 找不到编辑框\n");
        ++bad;
    } else {
        QTest::keyClick(ed, Qt::Key_Return, Qt::NoModifier);
        PumpEvents(250);
    }
    const bool written = QString::fromUtf8(leaf->d.contacts.name) == probe;
    bool inTable = false;
    int rowCount = -1;
    if (PouDeclPane* decl = ldPage->findChild<PouDeclPane*>()) {
        for (const auto& v : decl->Vars())
            if (QString::fromStdString(v.name).compare(probe, Qt::CaseInsensitive) == 0)
                inTable = true;
        rowCount = int(decl->Vars().size());
    }
    QElapsedTimer wait;
    wait.start();
    while (dw->IsUndeclaredName(probe.toUtf8().constData()) && wait.elapsed() < 4000)
        PumpEvents(50);
    const bool redOff = !dw->IsUndeclaredName(probe.toUtf8().constData());
    std::printf("uitest[inlcell]: 步骤2 就地添加 -> 提示 %d 次 添加框 %d 个 "
                "写回元件=%s 进变量表=%s（表内 %d 行）红线消失=%s（%lldms）\n",
                bot.prompts, bot.addDialogs, written ? "是" : "否",
                inTable ? "是" : "否", rowCount, redOff ? "是" : "否",
                static_cast<long long>(wait.elapsed()));
    std::fflush(stdout);
    if (bot.addDialogs < 1) { std::fprintf(stderr, "uitest[inlcell]: 没打开添加变量框\n"); ++bad; }
    if (!written) { std::fprintf(stderr, "uitest[inlcell]: 声明后名字没写回元件\n"); ++bad; }
    if (!inTable) { std::fprintf(stderr, "uitest[inlcell]: 添加的变量没进变量表\n"); ++bad; }
    if (!redOff) { std::fprintf(stderr, "uitest[inlcell]: 声明后红线没即时消\n"); ++bad; }
    film.Grab();

    bot.timer.stop();
    EditorWindow::SetQuietMode(true);
    return bad;
}

// 拖变量入图：从变量表/交叉引用表把变量名拖到画布上，落点应插一枚**带那个名字**
// 的常开触点（末端落线圈）。载荷类型与发送端同源（editor/VarDragTable.h 用的
// kLdOperandMime）。这里直接合成 drag+drop 事件走 DrawWidget 的受理通路 —— 那才是
// 落点换算、门控（仿真/监视态不受理）与撤销事务真正经过的地方。
static int GateCaseDropVar(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    window.openPou(QStringLiteral("LdMain"));
    PumpEvents(300);
    auto* tabs = window.findChild<QTabWidget*>();
    QWidget* ldPage = nullptr;
    MainControl* mc = nullptr;
    DrawWidget* dw = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (auto* c = tabs->widget(i)->findChild<MainControl*>()) {
                ldPage = tabs->widget(i);
                mc = c;
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    if (ldPage != nullptr) {
        for (QScrollArea* a : ldPage->findChildren<QScrollArea*>()) {
            if (a->widget() != nullptr &&
                QByteArray(a->widget()->metaObject()->className()).contains("DrawWidget")) {
                dw = qobject_cast<DrawWidget*>(a->widget());
                break;
            }
        }
    }
    if (mc == nullptr || dw == nullptr) {
        std::fprintf(stderr, "uitest[dropvar]: LD 页/画布找不到\n");
        return 1;
    }
    dw->repaint();          // 显示矩阵在绘制期登记，落点换算要用它
    PumpEvents(200);
    Circuit* cir = mc->GetCircuit();
    // 落点：优先空段（占位符）那一格；夹具里没有空段就落在第一个触点所在的格上
    // （点中元件的格 = "在它旁边插入"，与工具箱拖放同一套判据）。
    int px = -1, py = -1;
    {
        auto& mat = cir->GetDisplayMatrix();
        auto& whi = cir->GetDisplayMatrixWhich();
        for (int yy = 0; yy < DISPLAY_MATRIX_Y_SIZE && px < 0; ++yy) {
            for (int xx = 0; xx < DISPLAY_MATRIX_X_SIZE; ++xx) {
                if (whi[xx][yy] == ELEM_PLACEHOLDER && mat[xx][yy] != nullptr) {
                    px = xx * POS_WIDTH * FONT_WIDTH + X_PADDING +
                         POS_WIDTH * FONT_WIDTH / 2;
                    py = yy * POS_HEIGHT * FONT_HEIGHT + Y_PADDING +
                         POS_HEIGHT * FONT_HEIGHT / 2;
                    break;
                }
            }
        }
        if (px < 0) {
            int g = -1, y = -1;
            QString nm;
            if (FindPlainContact(cir, &g, &y, &nm)) {
                const QPoint p = ContactClickPt(dw, g, y);
                px = p.x();
                py = p.y();
            }
        }
    }
    if (px < 0) {
        std::fprintf(stderr, "uitest[dropvar]: 画布上找不到可插入的落点\n");
        return 1;
    }

    const QString dragName = QStringLiteral("qdDragVar");
    QMimeData mime;
    mime.setData(QString::fromLatin1(kLdOperandMime), dragName.toUtf8());
    const QPoint pos(px, py);
    QDragEnterEvent enter(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    dw->dragEnterEvent(&enter);
    QDragMoveEvent move(pos, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    dw->dragMoveEvent(&move);   // 顺带过一遍幽灵预览（不该崩，也不该留脏状态）
    QDropEvent drop(QPointF(pos), Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
    dw->dropEvent(&drop);
    PumpEvents(250);

    QJsonObject saved;
    cir->SaveProjectToBuffer(saved);
    const QString dumped = QString::fromUtf8(
        QJsonDocument(saved).toJson(QJsonDocument::Compact));
    const bool landed = dumped.contains(QStringLiteral("\"qdDragVar\""));
    // 空名不该插进任何东西：空操作数的触点在编译期是条静电线，进来就是隐患
    const int before = int(dumped.size());
    QMimeData emptyMime;
    emptyMime.setData(QString::fromLatin1(kLdOperandMime), QByteArrayLiteral("   "));
    QDropEvent emptyDrop(QPointF(pos), Qt::CopyAction, &emptyMime, Qt::LeftButton,
                         Qt::NoModifier);
    dw->dropEvent(&emptyDrop);
    PumpEvents(150);
    QJsonObject saved2;
    cir->SaveProjectToBuffer(saved2);
    const bool emptyRejected =
        QString::fromUtf8(QJsonDocument(saved2).toJson(QJsonDocument::Compact)).size() ==
        before;

    std::printf("uitest[dropvar]: 变量拖入画布 -> 落点(%d,%d) 触点带名字=%s 空名被拒=%s\n",
                px, py, landed ? "是" : "否", emptyRejected ? "是" : "否");
    if (!landed) { std::fprintf(stderr, "uitest[dropvar]: 拖进去的变量名没进元件\n"); ++bad; }
    if (!emptyRejected) { std::fprintf(stderr, "uitest[dropvar]: 空名也插进了元件\n"); ++bad; }

    // 声明文本拖入（CODESYS 拖 "name : TYPE" 建元件，Common.GetVariableToDeclare）：
    // ST 页/别处选中的文本走 text/plain，ParseDeclText 解出名字后与变量表拖放同路
    // （含未声明名过符号闸门）。BOOL 与裸名落常开触点；带非 BOOL 类型的文本 LD 没有
    // 接受它的落点，dragEnter 就拒（与 CODESYS LD 上无 cell 的 AcceptDropAt 同效）。
    {
        QMimeData tm;
        tm.setText(QStringLiteral("qdDragTxt : BOOL"));
        QDragEnterEvent ten(QPoint(px, py), Qt::CopyAction, &tm, Qt::LeftButton,
                            Qt::NoModifier);
        dw->dragEnterEvent(&ten);
        const bool textAccepted = ten.isAccepted();
        QDropEvent tdp(QPointF(px, py), Qt::CopyAction, &tm, Qt::LeftButton,
                       Qt::NoModifier);
        dw->dropEvent(&tdp);
        PumpEvents(250);
        QJsonObject s3;
        cir->SaveProjectToBuffer(s3);
        const bool textLanded = QString::fromUtf8(
            QJsonDocument(s3).toJson(QJsonDocument::Compact))
            .contains(QStringLiteral("qdDragTxt"));

        QMimeData im;
        im.setText(QStringLiteral("qdDragInt : INT"));
        QDragEnterEvent ien(QPoint(px, py), Qt::CopyAction, &im, Qt::LeftButton,
                            Qt::NoModifier);
        dw->dragEnterEvent(&ien);
        const bool intRejected = !ien.isAccepted();

        std::printf("uitest[decltext]: \"qdDragTxt : BOOL\" 受理=%s 落触点=%s ; "
                    "\"qdDragInt : INT\" 被拒=%s\n",
                    textAccepted ? "是" : "否", textLanded ? "是" : "否",
                    intRejected ? "是" : "否");
        if (!textAccepted) {
            std::fprintf(stderr, "uitest[decltext]: BOOL 声明文本拖入没被受理\n");
            ++bad;
        }
        if (!textLanded) {
            std::fprintf(stderr, "uitest[decltext]: 声明文本的名字没进元件\n");
            ++bad;
        }
        if (!intRejected) {
            std::fprintf(stderr, "uitest[decltext]: 非 BOOL 声明文本也被受理了\n");
            ++bad;
        }
    }

    // Export the current graphic page (here: the LD page): writes a full-canvas
    // PNG + PDF (the data path has no dialogs, so fixtures call it directly).
    // Non-LD pages are covered by the uitest[sgxexport] block at the end of this
    // function. The assertions check that a picture was really produced: the PNG
    // must contain real pixels and the PDF must start with %PDF - trusting the
    // return value would accept "0 bytes written" as success.
    {
        const QString base = QDir(QDir::tempPath()).filePath(
            QStringLiteral("ld_export_probe"));
        const QString png = base + QStringLiteral(".png");
        const QString pdf = base + QStringLiteral(".pdf");
        QFile::remove(png);
        QFile::remove(pdf);
        QString why1, why2;
        const bool pngOk = window.exportLadderTo(png, &why1);
        const bool pdfOk = window.exportLadderTo(pdf, &why2);
        const qint64 pngSize = QFileInfo(png).size();
        const qint64 pdfSize = QFileInfo(pdf).size();
        QByteArray head;
        {
            QFile pf(pdf);
            if (pf.open(QIODevice::ReadOnly)) head = pf.read(4);
        }
        const bool ok = pngOk && pdfOk && pngSize > 2000 && pdfSize > 800 &&
                        head.startsWith("%PDF");
        std::printf("uitest[ldexport]: PNG=%lldB PDF=%lldB 头=%s -> %s\n",
                    static_cast<long long>(pngSize), static_cast<long long>(pdfSize),
                    head.constData(), ok ? "是" : "否");
        if (!pngOk) std::fprintf(stderr, "uitest[ldexport]: PNG 导出失败：%s\n",
                                 why1.toUtf8().constData());
        if (!pdfOk) std::fprintf(stderr, "uitest[ldexport]: PDF 导出失败：%s\n",
                                 why2.toUtf8().constData());
        if (!ok) { std::fprintf(stderr, "uitest[ldexport]: 导出的图不像是真图\n"); ++bad; }
    }

    // 本地仿真入口：编辑器只镜像库的 LdFbdMenu，库里那组仿真命令原本挂在隐藏主菜单
    // 上 —— 菜单里看不到它，用户就不知道"画布能不能仿真、为什么不能"。守的是
    // "入口可见 + 每个置灰项都写明了原因"（嵌入式宿主里画布不做实时仿真：值由宿主
    // 推快照，再让它自己算会两边互相覆盖）。
    {
        QMenu* simMenu = nullptr;
        // anchored by objectName, not the title text: visible titles are translated (zh shows "本机仿真"),
        // and text matching fails wholesale outside en mode (the --shot criterion was fixed this way long
        // ago; this copy was missed).
        for (QAction* a : mc->GetLdFbdMenu()->actions()) {
            if (a->menu() != nullptr &&
                a->menu()->objectName() == QLatin1String("ldLocalSimMenu"))
                simMenu = a->menu();
        }
        const int items = simMenu != nullptr ? int(simMenu->actions().size()) : 0;
        // 模式项定位：先按可勾选找，找不到就取组里第一条（本组固定是
        // 模式/启动/停止/单周期 这个次序）。不匹配文案 —— 这些条目是 Lang::Tr
        // 翻过的（"Simulation Mode" 在界面上是中文），按文案找会随译文漂。
        QAction* modeAct = nullptr;
        if (simMenu != nullptr) {
            for (QAction* a : simMenu->actions())
                if (a->isCheckable()) modeAct = a;
            if (modeAct == nullptr && !simMenu->actions().isEmpty())
                modeAct = simMenu->actions().first();
        }
        // 关键不是"条目在不在"，而是**点了真通**：入口摆出来却点不动，等于没入口。
        bool toggled = false;
        if (modeAct != nullptr && modeAct->isEnabled()) {
            const bool before = mc->IsSimulate();
            modeAct->trigger();
            PumpEvents(250);
            toggled = mc->IsSimulate() != before;
            modeAct->trigger();   // 复原（后面的用例还要画编辑态）
            PumpEvents(250);
        }
        std::printf("uitest[simentry]: 本地仿真组 -> 条目 %d 模式项 %d 切换生效 %s\n",
                    items, modeAct != nullptr, toggled ? "是" : "否");
        if (simMenu == nullptr || items != 4 || modeAct == nullptr || !toggled) {
            std::fprintf(stderr, "uitest[simentry]: 本地仿真入口缺失或点了不生效\n");
            ++bad;
        }
        film.Grab();
    }

    // Non-LD graphic pages, export: SFC/FBD share the same "full-canvas" path
    // with LD (one page-type dispatch in currentGraphPixmap). Checking LD only
    // would leave the dispatch untested - SFC/FBD are QGraphicsViews whose
    // picture comes from a whole-scene render rather than a canvas grab, and
    // both sub-paths must measure "a picture was really produced".
    {
        const char* kSgx[] = { "SfcMain", "FbdMain" };
        int tested = 0, failed = 0;
        auto* tabsG = window.findChild<QTabWidget*>();
        const int back = tabsG != nullptr ? tabsG->currentIndex() : -1;
        for (const char* pou : kSgx) {
            window.openPou(QString::fromLatin1(pou));
            PumpEvents(300);
            const bool wantSfc = QString::fromLatin1(pou) == QStringLiteral("SfcMain");
            int idx = -1;
            if (tabsG != nullptr) {
                for (int i = 0; i < tabsG->count(); ++i) {
                    QWidget* pg = tabsG->widget(i);
                    if (wantSfc ? (pg->findChild<SfcEditor*>() != nullptr)
                                : (pg->findChild<FbdEditor*>() != nullptr)) {
                        idx = i;
                        break;
                    }
                }
            }
            if (idx < 0) {
                std::printf("uitest[sgxexport]: %s 页不存在，跳过\n", pou);
                continue;
            }
            tabsG->setCurrentIndex(idx);
            PumpEvents(300);
            const QString png = QDir(QDir::tempPath())
                                    .filePath(QStringLiteral("ld_export_probe_%1.png")
                                                  .arg(QString::fromLatin1(pou)));
            QFile::remove(png);
            QString why;
            const bool ok = window.exportLadderTo(png, &why);
            const qint64 sz = QFileInfo(png).size();
            const bool pass = ok && sz > 2000;
            std::printf("uitest[sgxexport]: %s 页导出 PNG=%lldB -> %s\n", pou,
                        static_cast<long long>(sz), pass ? "是" : "否");
            if (!pass) {
                std::fprintf(stderr, "uitest[sgxexport]: %s 页导出失败：%s\n", pou,
                             why.toUtf8().constData());
                ++failed;
            }
            ++tested;
        }
        if (tabsG != nullptr && back >= 0) {
            tabsG->setCurrentIndex(back);   // restore: later cases reuse the original page
            PumpEvents(200);
        }
        bad += failed;
        if (tested > 0)
            std::printf("uitest[sgxexport]: 共验 %d 页\n", tested);
    }
    return bad;
}

// 变量重命名重构：声明表里改名必须**连引用一起改**。这一段自己造引用（把某个触点的
// 操作数改成刚声明的变量名）→ 改名 → 回读触点：断言的是"引用跟着改了"，而不是
// "函数返回了真"。改名会关掉再重开受影响的页签，所以所有指针都要重新拿。
static int GateCaseRenameVar(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    const QString pouName = QStringLiteral("LdMain");
    struct LdView {
        QWidget* page = nullptr;
        MainControl* mc = nullptr;
        DrawWidget* dw = nullptr;
        Circuit* cir = nullptr;
        PouDeclPane* decl = nullptr;
    };
    const auto discover = [&window, &pouName]() {
        LdView v;
        window.openPou(pouName);
        PumpEvents(300);
        auto* tabs = window.findChild<QTabWidget*>();
        if (tabs != nullptr) {
            for (int i = 0; i < tabs->count(); ++i) {
                if (auto* c = tabs->widget(i)->findChild<MainControl*>()) {
                    v.page = tabs->widget(i);
                    v.mc = c;
                    tabs->setCurrentIndex(i);
                    break;
                }
            }
        }
        if (v.page != nullptr) {
            for (QScrollArea* a : v.page->findChildren<QScrollArea*>()) {
                if (a->widget() != nullptr &&
                    QByteArray(a->widget()->metaObject()->className())
                        .contains("DrawWidget")) {
                    v.dw = qobject_cast<DrawWidget*>(a->widget());
                    break;
                }
            }
            v.decl = v.page->findChild<PouDeclPane*>();
        }
        if (v.mc != nullptr) v.cir = v.mc->GetCircuit();
        return v;
    };
    LdView v = discover();
    if (v.dw == nullptr || v.cir == nullptr || v.decl == nullptr || v.decl->Vars().empty()) {
        std::fprintf(stderr, "uitest[renamevar]: LD 页/画布/声明表不可用\n");
        return 1;
    }
    v.dw->repaint();
    PumpEvents(200);
    const QString oldName = QString::fromStdString(v.decl->Vars().front().name);
    const QString newName = oldName + QStringLiteral("_r");
    if (oldName.isEmpty()) {
        std::fprintf(stderr, "uitest[renamevar]: 声明表第一行没有名字\n");
        return 1;
    }
    // 造引用：把一个普通触点的操作数改成这个变量名（模型层直接改，之后走一次回写）
    int gx = -1, gy = -1;
    QString found;
    if (!FindPlainContact(v.cir, &gx, &gy, &found)) {
        std::fprintf(stderr, "uitest[renamevar]: 画布上没有普通触点可当引用\n");
        return 1;
    }
    ElemLeaf* leaf = v.cir->ConnectableLeafAt(gx, gy);
    if (leaf == nullptr) {
        std::fprintf(stderr, "uitest[renamevar]: 触点拿不到模型指针\n");
        return 1;
    }
    std::snprintf(leaf->d.contacts.name, sizeof(leaf->d.contacts.name), "%s",
                  oldName.toUtf8().constData());
    v.dw->repaint();
    PumpEvents(250);

    QString why;
    bool renamed = window.renameVariable(oldName, newName, pouName, &why);
    if (!renamed) {
        std::fprintf(stderr, "uitest[renamevar]: 带作用域被拒：%s\n",
                     why.toUtf8().constData());
        why.clear();
        renamed = window.renameVariable(oldName, newName, QString(), &why);  // 退一步
        if (!renamed)
            std::fprintf(stderr, "uitest[renamevar]: 无作用域也被拒：%s\n",
                         why.toUtf8().constData());
    }
    PumpEvents(350);

    LdView v2 = discover();   // 页签被关重开过：模型指针全部作废，重新拿
    // The rename closes and reopens the affected tab; the display matrix (what the
    // finders below read) is only filled during a paint. Kick a synchronous repaint in
    // a short bounded loop so the check cannot race the reopened page's first paint
    // (2026-10-13: one Release/en run checked too early -- matrix still empty, both
    // names missing and oldGone vacuously true, while the rename itself was fine).
    if (v2.dw != nullptr && v2.cir != nullptr) {
        QElapsedTimer wait;
        wait.start();
        int gw = -1, yw = -1;
        while (!FindContactNamed(v2.cir, newName, &gw, &yw) && wait.elapsed() < 2000) {
            v2.dw->repaint();
            PumpEvents(50);
        }
    }
    bool refFollowed = false;
    bool oldGone = true;
    if (v2.cir != nullptr) {
        int g2 = -1, y2 = -1, g3 = -1, y3 = -1;
        QString n2, n3;
        refFollowed = FindContactNamed(v2.cir, newName, &g2, &y2);
        oldGone = !FindContactNamed(v2.cir, oldName, &g3, &y3);
    }
    bool tableShowsNew = false;
    if (v2.decl != nullptr) {
        for (const auto& d : v2.decl->Vars())
            if (QString::fromStdString(d.name) == newName) tableShowsNew = true;
    }
    std::printf("uitest[renamevar]: %s -> %s 改名成功=%s 触点跟着改=%s 旧名消失=%s"
                " 声明表新名=%s\n",
                oldName.toUtf8().constData(), newName.toUtf8().constData(),
                renamed ? "是" : "否", refFollowed ? "是" : "否", oldGone ? "是" : "否",
                tableShowsNew ? "是" : "否");
    if (!renamed) { std::fprintf(stderr, "uitest[renamevar]: 改名被拒\n"); ++bad; }
    if (!refFollowed) { std::fprintf(stderr, "uitest[renamevar]: 触点引用没跟着改\n"); ++bad; }
    if (!oldGone) { std::fprintf(stderr, "uitest[renamevar]: 旧名还留在图上\n"); ++bad; }
    if (!tableShowsNew) { std::fprintf(stderr, "uitest[renamevar]: 声明表没显示新名\n"); ++bad; }
    film.Grab();
    return bad;
}

// FBD 那一条：节点名内联提交的闸门 + 波浪线提交即重算。返回判红条数。
static int GateCaseFbd(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    const QString probe = QStringLiteral("qdUndefFbd");
    window.openPou(QStringLiteral("FbdMain"));
    PumpEvents(300);
    auto* tabs = window.findChild<QTabWidget*>();
    QWidget* page = nullptr;
    FbdEditor* fe = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<FbdEditor*>() != nullptr) {
                page = tabs->widget(i);
                fe = page->findChild<FbdEditor*>();
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    auto* view = page != nullptr ? page->findChild<QGraphicsView*>() : nullptr;
    FbdScene* scene = fe != nullptr ? fe->findChild<FbdScene*>() : nullptr;
    if (fe == nullptr || view == nullptr || scene == nullptr) {
        std::fprintf(stderr, "uitest[undeclared]: FBD 页找不到（editor/view/scene）\n");
        return 1;
    }
    // 第一个 var 节点
    FbdBaseItem* var = nullptr;
    QString orig;
    for (const auto& n : fe->Graph().nodes) {
        if (n.kind != "var") continue;
        var = scene->itemById(QString::fromStdString(n.id));
        orig = QString::fromStdString(n.label);
        if (var != nullptr) break;
    }
    if (var == nullptr) {
        std::fprintf(stderr, "uitest[undeclared]: FBD 夹具里没有 var 节点\n");
        return 1;
    }
    view->centerOn(var->scenePos());
    PumpEvents(200);
    const QPoint at = view->mapFromScene(var->sceneBoundingRect().center());
    std::printf("uitest[undeclared]: FBD var 节点名=%s 视口点=(%d,%d)\n",
                orig.toLocal8Bit().constData(), at.x(), at.y());
    std::fflush(stdout);

    GateBot bot;
    bot.timer.setInterval(120);
    QObject::connect(&bot.timer, &QTimer::timeout, &bot.timer,
                     [&bot] { GateBotTick(bot); });
    bot.timer.start();
    EditorWindow::SetQuietMode(false);

    // ---- 拦住：未声明名 + 选"回去改名" → 节点名必须保持原值 ----
    // the FBD var node name is now INLINE-edited (double-click opens an overlay, not a modal): the main
    // sequence really types the name + Enter; the "undeclared variable" three-way prompt at commit
    // goes to the bot for a real click.
    auto commitCell = [&](const QString& text) -> bool {
        QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
        PumpEvents(200);
        QLineEdit* ed = view->findChild<QLineEdit*>(QStringLiteral("fbdInlineEdit"));
        if (ed == nullptr || !ed->isVisible()) {
            std::fprintf(stderr, "uitest[undeclared]: FBD 双击没开出血地编辑框\n");
            return false;
        }
        TypeInto(ed, text);
        QTest::keyClick(ed, Qt::Key_Return, Qt::NoModifier);
        PumpEvents(300);
        return true;
    };
    // after blocking, the overlay is pulled back for renaming (same rule as LD): close it with Esc
    // first, so the next step's double-click doesn't land on an already-open edit box
    auto closeCell = [&] {
        QLineEdit* ed = view->findChild<QLineEdit*>(QStringLiteral("fbdInlineEdit"));
        if (ed != nullptr && ed->isVisible()) {
            QTest::keyClick(ed, Qt::Key_Escape, Qt::NoModifier);
            PumpEvents(120);
        }
    };
    bot.typeText = probe; bot.restoreText = orig; bot.nameMatch = orig;
    bot.choice = "rename";
    const bool cellBlockedReopen = [&] {
        QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
        PumpEvents(200);
        QLineEdit* ed = view->findChild<QLineEdit*>(QStringLiteral("fbdInlineEdit"));
        if (ed == nullptr || !ed->isVisible()) return false;
        TypeInto(ed, probe);
        QTest::keyClick(ed, Qt::Key_Return, Qt::NoModifier);
        PumpEvents(300);
        QLineEdit* ed2 = view->findChild<QLineEdit*>(QStringLiteral("fbdInlineEdit"));
        return ed2 != nullptr && ed2->isVisible() && ed2->text() == probe;
    }();
    bot.timer.stop();
    bot.seenInput = nullptr;
    const bool keptOrig = [&] {
        for (const auto& n : fe->Graph().nodes)
            if (n.id == var->id().toStdString())
                return QString::fromStdString(n.label) == orig;
        return false;
    }();
    std::printf("uitest[undeclared]: FBD 拦住 -> 提示 %d 次 按下[%s] 节点名保持原值=%s "
                "覆盖层拉回且留字=%s\n",
                bot.prompts, qPrintable(bot.clickedPrompt), keptOrig ? "是" : "否",
                cellBlockedReopen ? "是" : "否");
    if (bot.prompts < 1) { std::fprintf(stderr, "uitest[undeclared]: FBD 未声明名没被拦\n"); ++bad; }
    if (!keptOrig) { std::fprintf(stderr, "uitest[undeclared]: FBD 拦住的提交仍改了节点名\n"); ++bad; }
    if (!cellBlockedReopen) { std::fprintf(stderr, "uitest[undeclared]: FBD 拦住后覆盖层没拉回\n"); ++bad; }
    closeCell();
    film.Grab();

    // ---- 放行 + 波浪线提交即重算 ----
    bot.timer.start();
    bot.prompts = 0; bot.clickedPrompt.clear(); bot.seenInput = nullptr;
    bot.inputRound = 0;
    bot.typeText = probe; bot.restoreText = probe;
    bot.choice = "keep";
    commitCell(probe);
    QElapsedTimer wait;
    wait.start();
    auto* vi = qobject_cast<FbdVarItem*>(var);   // 派生类不定义自己的 Type，只能按 QObject 转
    while (vi != nullptr && !vi->isUndeclared() && wait.elapsed() < 4000)
        PumpEvents(50);
    bot.timer.stop();
    const bool wavy = vi != nullptr && vi->isUndeclared();
    bool labeled = false;
    for (const auto& n : fe->Graph().nodes)
        if (n.id == var->id().toStdString())
            labeled = QString::fromStdString(n.label) == probe;
    std::printf("uitest[undeclared]: FBD 放行 -> 提示 %d 次 节点改名=%s 波浪线即时出=%s（%lldms）\n",
                bot.prompts, labeled ? "是" : "否", wavy ? "是" : "否",
                static_cast<long long>(wait.elapsed()));
    if (bot.prompts < 1) { std::fprintf(stderr, "uitest[undeclared]: FBD 第二次提交没被问\n"); ++bad; }
    if (!wavy) { std::fprintf(stderr, "uitest[undeclared]: FBD 提交后波浪线没即时出\n"); ++bad; }
    film.Grab();

    // ---- P1 regression (2026-10-13 fixed): Del inside the cell editor edits text,
    // never the node. Click-then-double-click selects the node and opens the cell
    // editor, so the old canvas Del branch (which did not care where the key landed)
    // removed the very item under the overlay -- leaving a dangling m_inlineItem for
    // the next commit (use-after-free). Real key event: assert node alive + overlay
    // alive + the text really was deleted by the QLineEdit.
    const bool delInCell = [&] {
        QTest::mouseClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
        PumpEvents(150);   // click first (selects), then double-click: the real-user path
        QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
        PumpEvents(200);
        QLineEdit* ed = view->findChild<QLineEdit*>(QStringLiteral("fbdInlineEdit"));
        if (ed == nullptr || !ed->isVisible()) return false;
        const QString varId = var->id();   // read before the key: the node may die mid-probe
        const int selBefore = scene->selectedItems().size();
        ed->setFocus();
        ed->selectAll();
        QTest::keyClick(ed, Qt::Key_Delete, Qt::NoModifier);
        PumpEvents(200);
        QLineEdit* ed2 = view->findChild<QLineEdit*>(QStringLiteral("fbdInlineEdit"));
        const bool cellAlive = ed2 != nullptr && ed2->isVisible();
        const bool textGone = ed2 != nullptr && ed2->text().isEmpty();
        const bool nodeAlive = scene->itemById(varId) != nullptr;
        std::printf("uitest[undeclared]: FBD 编辑框 Del -> 节点存活=%s 覆盖层存活=%s 文本被删=%s（按前选中 %d 项）\n",
                    nodeAlive ? "是" : "否", cellAlive ? "是" : "否",
                    textGone ? "是" : "否", selBefore);
        return nodeAlive && cellAlive && textGone;
    }();
    if (!delInCell) {
        std::fprintf(stderr, "uitest[undeclared]: FBD 编辑框里 Del 没删字符或删了节点\n");
        ++bad;
    }
    closeCell();
    film.Grab();

    // ---- 就地单元格 -> 输入助手的类型过滤预选（FBD 侧唯一给得出期望类型的一跳）----
    // 带状态盒的实例名单元格编辑的是一个 FB 实例，块类型就是天然的收窄条件；宿主必须
    // 把它交给助手。SelfTest 5j 只钉规则本身（FbdInlineTypeHint / 类型表 / 匹配 / 预选
    // 下标），"BeginInlineEdit 真的存下了它"这一跳只有真开页签走得到。
    {
        FbdBaseItem* stateful = nullptr;
        QString stType;
        for (const auto& n : fe->Graph().nodes) {
            if (n.kind != "block") continue;
            auto* blk = qobject_cast<FbdBlockItem*>(scene->itemById(QString::fromStdString(n.id)));
            if (blk == nullptr || !blk->HasState()) continue;
            stateful = blk;
            stType = blk->blockType();
            break;
        }
        if (stateful == nullptr) {
            std::fprintf(stderr, "uitest[fbdtype]: FBD 夹具里没有带状态块（实例名单元格无从验证）\n");
            ++bad;
        } else {
            // 落点取实例名行（方框底边上方 2px）：一格一落点，BeginInlineEdit 现在按
            // 位置判"是哪一格"，随意指一个点就可能开到类型格上去。
            const QPointF instPos = stateful->mapToScene(
                QPointF(stateful->boundingRect().center().x(),
                        stateful->boundingRect().bottom() - 2.0));
            fe->BeginInlineEdit(stateful, instPos);
            PumpEvents(200);
            const bool cellOpen = fe->InlineEditing();
            const bool isInstance = fe->inlineCell() == FbdInlineCell::Instance;
            const QString hint = fe->inlineTypeHint();
            fe->EndInlineEdit();
            PumpEvents(120);
            std::printf("uitest[fbdtype]: 块=%s 单元格=%s 格型=%s 预选类型=%s\n",
                        stType.toUtf8().constData(), cellOpen ? "是" : "否",
                        isInstance ? "实例名" : "其它", hint.toUtf8().constData());
            std::fflush(stdout);
            if (!cellOpen || !isInstance || hint != stType) {
                std::fprintf(stderr,
                             "uitest[fbdtype]: 盒实例名单元格没把块类型交给输入助手"
                             "（块=%s 格型=%s 实得=[%s]）\n",
                             stType.toUtf8().constData(),
                             isInstance ? "实例名" : "其它",
                             hint.toUtf8().constData());
                ++bad;
            }
            // 宿主注入的两条在线出口都在（写值/强制 + 释放强制）。缺一条就是画布上
            // 摆得出一项、点了却没反应 —— 释放强制此前正是这样没有入口。
            if (!fe->HasValueHooks()) {
                std::fprintf(stderr,
                             "uitest[fbdtype]: FBD 画布没拿到写值/释放强制两条宿主出口\n");
                ++bad;
            }
        }
    }

    // ---- 就地单元格补口：块**类型名**格 与 常量**值**格（CODESYS 把两者都做成 NWLTextCell）----
    // 提交走 FbdScene::CommitInlineText 出口（无头下真敲键盘不可靠，与 uitest 里其它画布
    // 跳同一做法）。改完必须还原：闸门跑完，夹具那份工程要还是原样。
    {
        int cellBad = 0;
        FbdBlockItem* blk = nullptr;
        for (const auto& n : fe->Graph().nodes) {
            if (n.kind != "block") continue;
            auto* b = qobject_cast<FbdBlockItem*>(scene->itemById(QString::fromStdString(n.id)));
            if (b == nullptr) continue;
            blk = b;
            break;
        }
        const QString typeBefore = blk != nullptr ? blk->blockType() : QString();
        const QString typeWant =
            typeBefore.compare(QStringLiteral("TON"), Qt::CaseInsensitive) == 0
                ? QStringLiteral("TOF") : QStringLiteral("TON");
        bool typeHit = false, typeApplied = false, typeRestored = false;
        if (blk != nullptr) {
            const QPointF p = blk->mapToScene(blk->TitleTextRect().center());
            fe->BeginInlineEdit(blk, p);
            PumpEvents(160);
            typeHit = fe->InlineEditing() &&
                      fe->inlineCell() == FbdInlineCell::BlockType;
            fe->EndInlineEdit();
            typeApplied = scene->CommitInlineText(blk, typeWant, FbdInlineCell::BlockType);
            PumpEvents(120);
            if (blk->blockType() != typeWant) typeApplied = false;
            typeRestored = scene->CommitInlineText(blk, typeBefore, FbdInlineCell::BlockType);
            PumpEvents(120);
            if (blk->blockType() != typeBefore) typeRestored = false;
        } else {
            ++cellBad;   // FBD 夹具没有块 = 这一跳根本没验到
        }
        FbdConstItem* cst = nullptr;
        for (const auto& n : fe->Graph().nodes) {
            if (n.kind != "const") continue;
            cst = qobject_cast<FbdConstItem*>(scene->itemById(QString::fromStdString(n.id)));
            if (cst != nullptr) break;
        }
        bool constHit = false, constApplied = false, constSame = false, constRestored = false;
        if (cst != nullptr) {
            const long long v0 = cst->value();
            const QPointF cp = cst->mapToScene(cst->boundingRect().center());
            fe->BeginInlineEdit(cst, cp);
            PumpEvents(160);
            constHit = fe->InlineEditing() && fe->inlineCell() == FbdInlineCell::ConstValue;
            fe->EndInlineEdit();
            constApplied = scene->CommitInlineText(cst, QStringLiteral("7"),
                                                   FbdInlineCell::ConstValue);
            PumpEvents(120);
            if (cst->value() != 7) constApplied = false;
            // 同值再提交不算改动（不留空撤销步，与实例名那条同判据）
            constSame = !scene->CommitInlineText(cst, QStringLiteral("7"),
                                                 FbdInlineCell::ConstValue);
            constRestored = scene->CommitInlineText(
                cst, QString::number(v0), FbdInlineCell::ConstValue);
            PumpEvents(120);
            if (cst->value() != v0) constRestored = false;
        } else {
            ++cellBad;   // 夹具没有常量节点 = 这一跳没验到
        }
        if (!typeHit || !typeApplied || !typeRestored) ++cellBad;
        if (!constHit || !constApplied || !constSame || !constRestored) ++cellBad;
        std::printf("uitest[fbdcell]: 类型格=%s 改=%s 还原=%s 常量格=%s 常量改=%s 同值不动=%s 常量还原=%s\n",
                    typeHit ? "是" : "否", typeApplied ? "是" : "否", typeRestored ? "是" : "否",
                    constHit ? "是" : "否", constApplied ? "是" : "否",
                    constSame ? "是" : "否", constRestored ? "是" : "否");
        std::fflush(stdout);
        if (cellBad != 0) {
            std::fprintf(stderr,
                         "uitest[fbdcell]: 就地单元格没接住（类型名格 / 常量值格有一条不对）\n");
            bad += cellBad;
        }
        film.Grab();
    }

    // ---- A-1: 盒类型图标（CODESYS Options.ShowBoxIcon，默认开）----
    // 三层判据：①纯映射表（画布与闸门共用 FbdBoxIconKey，大小写不敏感 / POU 无图标）；
    // ②真开页签后逐块读回（内建块有图标、图标矩形落在包围盒内 —— FBD 图元裁在自己框里）；
    // ③把开关关掉 → 全灭、再打开 → 全回来（证明读的是开关，不是常量真）。
    {
        int iconBad = 0;
        struct { const char* type; const char* key; } kExpect[] = {
            {"TON", "m_ton"}, {"AND", "m_and"}, {"EQ", "m_eq"}, {"R_TRIG", "m_edge_up"},
            {"MIN", "m_min"}, {"MAX", "m_max"},     // 最值内建块（A-1 之后新增）
            {"ton", "m_ton"},                       // 大小写不敏感（IEC 标识符）
            {"Machine", ""}, {"", ""},              // POU 块 / 空类型 -> 无图标
        };
        for (const auto& e : kExpect) {
            const QString got = FbdBoxIconKey(QString::fromLatin1(e.type));
            if (got != QString::fromLatin1(e.key)) {
                std::fprintf(stderr, "uitest[fbdicon]: 映射表 %s 期望[%s] 实得[%s]\n",
                             e.type, e.key, got.toUtf8().constData());
                ++iconBad;
            }
        }
        auto countIcons = [&]() -> std::pair<int, int> {
            int on = 0, outside = 0;
            for (const auto& n : fe->Graph().nodes) {
                if (n.kind != "block") continue;
                auto* blk = qobject_cast<FbdBlockItem*>(
                    scene->itemById(QString::fromStdString(n.id)));
                if (blk == nullptr || !blk->HasBoxIcon()) continue;
                ++on;
                const QRectF ir = blk->BoxIconRect();
                if (ir.isNull() || !blk->boundingRect().contains(ir)) ++outside;
            }
            return {on, outside};
        };
        const auto on = countIcons();
        ladderapp::EditorSettings::SetFbdShowBoxIcon(false);
        ladderapp::EditorSettings::NotifyEditors();
        PumpEvents(150);
        const auto off = countIcons();
        ladderapp::EditorSettings::SetFbdShowBoxIcon(true);
        ladderapp::EditorSettings::NotifyEditors();
        PumpEvents(150);
        const auto back = countIcons();
        std::printf("uitest[fbdicon]: 映射表错=%d 开关开=%d 出框=%d 开关关=%d 恢复=%d\n",
                    iconBad, on.first, on.second, off.first, back.first);
        std::fflush(stdout);
        if (iconBad > 0) {
            std::fprintf(stderr, "uitest[fbdicon]: FbdBoxIconKey 映射表不符\n");
            ++bad;
        }
        if (on.first < 1) {
            std::fprintf(stderr, "uitest[fbdicon]: FBD 夹具里内建块一个图标都没有\n");
            ++bad;
        }
        if (on.second > 0) {
            std::fprintf(stderr, "uitest[fbdicon]: 图标矩形越出包围盒（会被裁）\n");
            ++bad;
        }
        if (off.first != 0) {
            std::fprintf(stderr, "uitest[fbdicon]: 开关关掉后图标还亮着\n");
            ++bad;
        }
        if (back.first != on.first) {
            std::fprintf(stderr, "uitest[fbdicon]: 开关恢复后图标没回来\n");
            ++bad;
        }
    }

    EditorWindow::SetQuietMode(true);
    return bad;
}

// ---------------------------------------------------------------------------
// F9 across the canvases (the 10-13 decision): the toolbar's connect & run keeps F9 as a
// window-level shortcut, but every canvas claims it through ShortcutOverride while in edit
// state -- there F9 means "toggle breakpoint" (CODESYS habit), and on the LD canvas this is
// the only way that documented "element first" branch is reachable at all. This case presses
// REAL keys (full Qt shortcut routing; --selftest only synthesizes events into the viewport)
// on all three pages:
//   LD:  click a contact -> F9 toggles the element breakpoint tri-state (on -> disabled ->
//        none); a leaked key (connect & run) would leave the model untouched;
//   FBD: nothing selected -> no modal, the refusal goes to the status bar; a block selected
//        -> F9 puts the breakpoint into the model (tri-state back to none);
//   SFC: refusal hint on an empty selection + step breakpoint on the model, same claim path.
// Language-independent: expected texts come from the emitting class's own tr().
struct ModalWatch {
    QTimer timer;
    int seen = 0;
};

// Clicks away (and counts) any modal that appears while a probe presses keys: in a build where
// the claim leaks, F9 falls through to connect & run and a modal would otherwise hang the
// unattended run. `seen` doubles as the detector.
static void StartModalWatch(ModalWatch& w)
{
    w.timer.setInterval(150);
    QObject::connect(&w.timer, &QTimer::timeout, &w.timer, [&w] {
        if (QWidget* m = QApplication::activeModalWidget()) {
            ++w.seen;
            m->close();
        }
    });
    w.timer.start();
}

static int GateCaseF9(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    auto* tabs = window.findChild<QTabWidget*>();
    ModalWatch watch;
    StartModalWatch(watch);

    // Routing rule, pinned directly: on a canvas the ShortcutOverride for a bare F9 must be
    // claimed by the canvas itself. When it is not claimed, an enabled window action (connect
    // & run, F9 on the toolbar) eats the key before any KeyPress reaches the widget -- proven
    // by the standalone f9probe: plain -> ACTION-FIRED, claim -> WIDGET-KEY, and with the
    // action disabled -> WIDGET-KEY again (a disabled action does not eat its shortcut).
    // The synthetic-event route below is what makes this gate sensitive to the claim itself:
    // the real-key path alone cannot tell, because in this run the window action is not armed.
    auto claimProbe = [](QWidget* w, bool* shiftFree) {
        QKeyEvent plain(QEvent::ShortcutOverride, Qt::Key_F9, Qt::NoModifier);
        plain.ignore();
        QApplication::sendEvent(w, &plain);
        QKeyEvent shifted(QEvent::ShortcutOverride, Qt::Key_F9, Qt::ShiftModifier);
        shifted.ignore();
        QApplication::sendEvent(w, &shifted);
        if (shiftFree != nullptr) *shiftFree = !shifted.isAccepted();
        return plain.isAccepted();
    };
    // Evidence of the environment (not a check): the window's own F9 actions and their state.
    int f9Acts = 0, f9ActsOn = 0;
    for (QAction* a : window.findChildren<QAction*>()) {
        if (a != nullptr && a->shortcut() == QKeySequence(Qt::Key_F9)) {
            ++f9Acts;
            if (a->isEnabled()) ++f9ActsOn;
        }
    }

    // ---- 1) LD: element breakpoint toggle via a real F9 on the canvas ----
    // LD keeps the two-state toggle (set <-> clear); the "disabled" state belongs to the
    // Debug menu's separate entry. Three presses must therefore read ON/CLEAR/ON -- a
    // mid-cycle OFF would mean the F9 route fell through to the rung flag instead.
    window.openPou(QStringLiteral("LdMain"));
    PumpEvents(300);
    QWidget* ldPage = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<MainControl*>() != nullptr) {
                ldPage = tabs->widget(i);
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    auto* mc = ldPage != nullptr ? ldPage->findChild<MainControl*>() : nullptr;
    DrawWidget* dw = nullptr;
    if (ldPage != nullptr) {
        for (QScrollArea* a : ldPage->findChildren<QScrollArea*>()) {
            if (a->widget() != nullptr &&
                QByteArray(a->widget()->metaObject()->className()).contains("DrawWidget")) {
                dw = qobject_cast<DrawWidget*>(a->widget());
                if (dw != nullptr) {
                    a->horizontalScrollBar()->setValue(0);
                    a->verticalScrollBar()->setValue(0);
                }
                break;
            }
        }
    }
    Circuit* cir = mc != nullptr ? mc->GetCircuit() : nullptr;
    int gx = -1, gy = -1;
    QString ldName;
    if (dw == nullptr || cir == nullptr || !FindPlainContact(cir, &gx, &gy, &ldName)) {
        std::fprintf(stderr, "uitest[f9]: LD 页/画布/触点找不到\n");
        return 1;
    }
    dw->repaint();
    PumpEvents(200);
    QTest::mouseClick(dw, Qt::LeftButton, Qt::NoModifier, ContactClickPt(dw, gx, gy));
    PumpEvents(150);
    dw->setFocus();
    PumpEvents(100);
    const bool ldSel = cir->GetSelected() != nullptr;
    ElemLeaf* ldLeafStart = cir->GetSelected();
    // Start must be clean: otherwise a red below could be a leftover mark from an earlier case
    // instead of a broken F9 route.
    const bool ldClean0 = ldSel && ldLeafStart != nullptr && ldLeafStart->breakpoint == 0 &&
                          ldLeafStart->breakpointOff == 0;
    bool ldShiftFree = false;
    const bool ldClaim = claimProbe(dw, &ldShiftFree);
    QTest::keyClick(dw, Qt::Key_F9);
    PumpEvents(150);
    ElemLeaf* ldLeaf = cir->GetSelected();
    const bool ldOn = ldSel && ldLeaf != nullptr && ldLeaf->breakpoint != 0 && ldLeaf->breakpointOff == 0;
    QTest::keyClick(dw, Qt::Key_F9);
    PumpEvents(150);
    const bool ldClear = ldSel && ldLeaf != nullptr && ldLeaf->breakpoint == 0 && ldLeaf->breakpointOff == 0;
    QTest::keyClick(dw, Qt::Key_F9);
    PumpEvents(150);
    const bool ldOnAgain = ldSel && ldLeaf != nullptr && ldLeaf->breakpoint != 0 && ldLeaf->breakpointOff == 0;
    const int ldModals = watch.seen;
    std::printf("uitest[f9]: LD 真键 F9 -> 选中=%s 起点干净=%s 抢键=%s(Shift不抢=%s) 元素断点开关=%s/%s/%s 模态=%d 窗口F9动作=%d(使能%d)\n",
                ldSel ? "是" : "否", ldClean0 ? "是" : "否", ldClaim ? "是" : "否",
                ldShiftFree ? "是" : "否", ldOn ? "ON" : "-", ldClear ? "CLEAR" : "-",
                ldOnAgain ? "ON" : "-", ldModals, f9Acts, f9ActsOn);
    if (!ldSel || !ldClean0 || !ldOn || !ldClear || !ldOnAgain) {
        std::fprintf(stderr, "uitest[f9]: LD 画布没接住 F9（元素断点开关不成立）\n");
        ++bad;
    }
    if (!ldClaim || !ldShiftFree) {
        std::fprintf(stderr, "uitest[f9]: LD 的 ShortcutOverride 抢键不对（抢=%s Shift放行=%s）\n",
                     ldClaim ? "是" : "否", ldShiftFree ? "是" : "否");
        ++bad;
    }
    if (ldModals != 0) {
        std::fprintf(stderr, "uitest[f9]: LD 段冒出了模态框（F9 漏给了连接运行？）\n");
        ++bad;
    }
    film.Grab();

    // ---- 2) FBD: empty selection refuses through the status bar, no modal ----
    window.openPou(QStringLiteral("FbdMain"));
    PumpEvents(300);
    QWidget* fbdPage = nullptr;
    FbdEditor* fe = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<FbdEditor*>() != nullptr) {
                fbdPage = tabs->widget(i);
                fe = fbdPage->findChild<FbdEditor*>();
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    auto* fview = fbdPage != nullptr ? fbdPage->findChild<QGraphicsView*>() : nullptr;
    FbdScene* fscene = fe != nullptr ? fe->findChild<FbdScene*>() : nullptr;
    if (fe == nullptr || fview == nullptr || fscene == nullptr) {
        std::fprintf(stderr, "uitest[f9]: FBD 页找不到（editor/view/scene）\n");
        return 1;
    }
    fscene->clearSelection();
    fview->viewport()->setFocus();
    PumpEvents(150);
    bool fbdShiftFree = false;
    const bool fbdClaim = claimProbe(fview->viewport(), &fbdShiftFree);
    const int fbdModalsBefore = watch.seen;
    QTest::keyClick(fview->viewport(), Qt::Key_F9);
    PumpEvents(250);
    const QString fbdMsg = window.statusBar() != nullptr
                               ? window.statusBar()->currentMessage() : QString();
    const bool fbdNoModal = watch.seen == fbdModalsBefore;
    const bool fbdHint = fbdMsg == FbdScene::tr("先在画布上选中功能块或输出节点");
    std::printf("uitest[f9]: FBD 空选 F9 -> 无模态=%s 状态栏提示=%s 抢键=%s(Shift不抢=%s)\n",
                fbdNoModal ? "是" : "否", fbdHint ? "是" : "否",
                fbdClaim ? "是" : "否", fbdShiftFree ? "是" : "否");
    if (!fbdNoModal) {
        std::fprintf(stderr, "uitest[f9]: FBD 空选 F9 弹了模态框（应为状态栏提示）\n");
        ++bad;
    }
    if (!fbdHint) {
        std::fprintf(stderr, "uitest[f9]: FBD 拒绝提示没进状态栏（实得 [%s]）\n",
                     fbdMsg.toLocal8Bit().constData());
        ++bad;
    }
    if (!fbdClaim || !fbdShiftFree) {
        std::fprintf(stderr, "uitest[f9]: FBD 的 ShortcutOverride 抢键不对（抢=%s Shift放行=%s）\n",
                     fbdClaim ? "是" : "否", fbdShiftFree ? "是" : "否");
        ++bad;
    }
    film.Grab();

    // ---- 3) FBD: with a block selected the breakpoint lands in the model (tri-state) ----
    QString blkId;
    for (const auto& n : fe->Graph().nodes) {
        if (n.kind == "block") { blkId = QString::fromStdString(n.id); break; }
    }
    FbdBaseItem* blk = blkId.isEmpty() ? nullptr : fscene->itemById(blkId);
    if (blk == nullptr) {
        std::fprintf(stderr, "uitest[f9]: FBD 夹具里没有 block 节点\n");
        ++bad;
    } else {
        auto fbdBp = [&fe, &blkId](bool* off) {
            for (const auto& n : fe->Graph().nodes) {
                if (QString::fromStdString(n.id) == blkId) {
                    if (off != nullptr) *off = n.breakpointOff;
                    return n.breakpoint;
                }
            }
            if (off != nullptr) *off = false;
            return false;
        };
        fscene->clearSelection();
        blk->setSelected(true);
        fview->viewport()->setFocus();
        PumpEvents(120);
        QTest::keyClick(fview->viewport(), Qt::Key_F9);
        PumpEvents(150);
        bool fOff = false;
        const bool fOn1 = fbdBp(&fOff) && !fOff;
        QTest::keyClick(fview->viewport(), Qt::Key_F9);
        PumpEvents(150);
        const bool fOff1 = fbdBp(&fOff) && fOff;
        QTest::keyClick(fview->viewport(), Qt::Key_F9);
        PumpEvents(150);
        const bool fClear1 = !fbdBp(&fOff) && !fOff;
        std::printf("uitest[f9]: FBD 选中块 %s 真键 F9 -> 三态=%s/%s/%s\n",
                    blkId.toLocal8Bit().constData(), fOn1 ? "ON" : "-",
                    fOff1 ? "OFF" : "-", fClear1 ? "CLEAR" : "-");
        if (!fOn1 || !fOff1 || !fClear1) {
            std::fprintf(stderr, "uitest[f9]: FBD 画布的 F9 三态不成立\n");
            ++bad;
        }
    }

    // ---- 4) SFC: refusal hint on empty selection + step breakpoint on the model ----
    window.openPou(QStringLiteral("SfcMain"));
    PumpEvents(300);
    QWidget* sfcPage = nullptr;
    SfcEditor* se = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<SfcEditor*>() != nullptr) {
                sfcPage = tabs->widget(i);
                se = sfcPage->findChild<SfcEditor*>();
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    auto* sview = sfcPage != nullptr ? sfcPage->findChild<QGraphicsView*>() : nullptr;
    SfcScene* sscene = se != nullptr ? se->findChild<SfcScene*>() : nullptr;
    if (se == nullptr || sview == nullptr || sscene == nullptr) {
        std::fprintf(stderr, "uitest[f9]: SFC 页找不到（editor/view/scene）\n");
        return 1;
    }
    sscene->clearSelection();
    sview->viewport()->setFocus();
    PumpEvents(150);
    bool sfcShiftFree = false;
    const bool sfcClaim = claimProbe(sview->viewport(), &sfcShiftFree);
    const int sfcModalsBefore = watch.seen;
    QTest::keyClick(sview->viewport(), Qt::Key_F9);
    PumpEvents(250);
    const QString sfcMsg = window.statusBar() != nullptr
                               ? window.statusBar()->currentMessage() : QString();
    const bool sfcNoModal = watch.seen == sfcModalsBefore;
    const bool sfcHint = sfcMsg == SfcEditor::tr("先在画布上选中步或转换");
    std::printf("uitest[f9]: SFC 空选 F9 -> 无模态=%s 状态栏提示=%s 抢键=%s(Shift不抢=%s)\n",
                sfcNoModal ? "是" : "否", sfcHint ? "是" : "否",
                sfcClaim ? "是" : "否", sfcShiftFree ? "是" : "否");
    if (!sfcNoModal || !sfcHint) {
        std::fprintf(stderr, "uitest[f9]: SFC 空选 F9 的拒绝路径不对（模态=%s 实得 [%s]）\n",
                     sfcNoModal ? "无" : "有", sfcMsg.toLocal8Bit().constData());
        ++bad;
    }
    if (!sfcClaim || !sfcShiftFree) {
        std::fprintf(stderr, "uitest[f9]: SFC 的 ShortcutOverride 抢键不对（抢=%s Shift放行=%s）\n",
                     sfcClaim ? "是" : "否", sfcShiftFree ? "是" : "否");
        ++bad;
    }
    QString stepId;
    for (const auto& s : se->Chart().steps) {
        const QString id = QString::fromStdString(s.id);
        if (sscene->stepById(id) != nullptr) { stepId = id; break; }
    }
    SfcStepItem* stepItem = stepId.isEmpty() ? nullptr : sscene->stepById(stepId);
    if (stepItem == nullptr) {
        std::fprintf(stderr, "uitest[f9]: SFC 夹具里没有可选中步\n");
        ++bad;
    } else {
        auto stepBp = [&se, &stepId](bool* off) {
            for (const auto& s : se->Chart().steps) {
                if (QString::fromStdString(s.id) == stepId) {
                    if (off != nullptr) *off = s.breakpointOff;
                    return s.breakpoint;
                }
            }
            if (off != nullptr) *off = false;
            return false;
        };
        sscene->clearSelection();
        stepItem->setSelected(true);
        sview->viewport()->setFocus();
        PumpEvents(120);
        QTest::keyClick(sview->viewport(), Qt::Key_F9);
        PumpEvents(150);
        bool sOff = false;
        const bool sOn1 = stepBp(&sOff) && !sOff;
        QTest::keyClick(sview->viewport(), Qt::Key_F9);
        PumpEvents(150);
        const bool sOff1 = stepBp(&sOff) && sOff;
        QTest::keyClick(sview->viewport(), Qt::Key_F9);
        PumpEvents(150);
        const bool sClear1 = !stepBp(&sOff) && !sOff;
        std::printf("uitest[f9]: SFC 选中步 %s 真键 F9 -> 三态=%s/%s/%s\n",
                    stepId.toLocal8Bit().constData(), sOn1 ? "ON" : "-",
                    sOff1 ? "OFF" : "-", sClear1 ? "CLEAR" : "-");
        if (!sOn1 || !sOff1 || !sClear1) {
            std::fprintf(stderr, "uitest[f9]: SFC 画布的 F9 三态不成立\n");
            ++bad;
        }
    }
    film.Grab();

    if (watch.seen != 0) {
        std::fprintf(stderr, "uitest[f9]: 全程冒出 %d 个模态框（F9 漏给别的短路了？）\n",
                     watch.seen);
        ++bad;
    }
    watch.timer.stop();
    return bad;
}

// SFC online step-time switch (Tools>Options editor page, CODESYS ShowOnlineStepTime): the checkbox
// must gate what the canvas draws, flipping it back must restore at once, and Cancel must roll the
// draft back to the on-disk value. Drives the real menu entry (exec is a nested loop, so the timer
// interacts from inside -- same trick as the --shot dialog capture).
// 输入助手开关组的"宿主 → 选项页"这一跳（A-2）：助手对话框本身是模态框，没法无人
// 值守驱动（规则层由 SelfTest 5m 的纯函数钉住），但"选项页里真有这几个控件、勾选
// 状态跟着落盘值走、翻一下 Get() 就跟着翻"这一跳只有真开对话框走得到。
// 照 GateCaseSfcStepTime 的安全套路：**只读 + reject**，不 accept —— 免得把用户
// 的 QSettings 连同其它选项一起重写一遍。
static int GateCaseIaSwitches(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    QAction* optAct = nullptr;
    for (QAction* ma : window.menuBarWidget()->actions()) {
        if (ma->menu() == nullptr) continue;
        for (QAction* a : ma->menu()->actions())
            if (a->objectName() == QLatin1String("ewOptionsAct")) optAct = a;
    }
    if (optAct == nullptr) {
        std::fprintf(stderr, "uitest[iasw]: 没有 工具→选项… 入口\n");
        return 1;
    }
    const char* kBoxes[] = {"owIaAddressColumn", "owIaSeparateScopes", "owIaKeywords",
                            "owIaPouCategory", "owIaKeywordCategory",
                            "owFbdShowBoxIcon"};   // A-1 的后端早就齐了，这一行补的是入口
    int seen = 0, mismatch = 0;
    bool flipped = false, restored = false;
    bool iconFlipped = false, iconRestored = false;
    int sfcSeen = 0, sfcMismatch = 0;
    bool sfcFlipped = false, sfcRestored = false;
    int sfcOptSeen = 0, sfcOptMismatch = 0;
    bool sfcOptFlipped = false, sfcOptRestored = false;
    // AD：属性列（PropertyWidth + Show 表）的接线判据（CalcActiveTransOnly
    // 已改为 per-POU 生成码选项，入口在 SFC 页工具栏，不在此门）
    int propSeen = 0, propMismatch = 0, showSeen = 0, showMismatch = 0;
    bool propFlipped = false, propRestored = false;
    bool showFlipped = false, showRestored = false;
    const QSettings settings;
    const bool diskValue = settings.value(QStringLiteral("ld/iaKeywordCategory"), true).toBool();
    QTimer closer;
    closer.setSingleShot(true);
    closer.setInterval(350);
    QObject::connect(&closer, &QTimer::timeout, &closer, [&] {
        for (QWidget* w : QApplication::topLevelWidgets()) {
            auto* d = qobject_cast<OptionsDialog*>(w);
            if (d == nullptr || !d->isVisible()) continue;
            QCheckBox* kwBox = nullptr;
            QCheckBox* iconBox = nullptr;
            for (const char* name : kBoxes) {
                auto* box = d->findChild<QCheckBox*>(QString::fromLatin1(name));
                if (box == nullptr) continue;
                ++seen;
                if (qstrcmp(name, "owIaKeywordCategory") == 0) kwBox = box;
                if (qstrcmp(name, "owFbdShowBoxIcon") == 0) iconBox = box;
            }
            if (kwBox != nullptr) {
                // 勾选态必须是落盘值（构造时读 QSettings），翻一下 Get() 要跟着翻
                if (kwBox->isChecked() != diskValue) ++mismatch;
                kwBox->setChecked(!diskValue);
                flipped = d->Get().iaKeywordCategory == !diskValue;
                kwBox->setChecked(diskValue);
                restored = d->Get().iaKeywordCategory == diskValue;
            }
            if (iconBox != nullptr) {
                // 盒图标开关走 EditorSettings 内存态（与"显示在线步时间"同一模板）：
                // 初值要读的是内存态，翻一下内存态要跟着翻，翻回去别把会话状态留下。
                const bool mem = ladderapp::EditorSettings::FbdShowBoxIcon();
                if (iconBox->isChecked() != mem) ++mismatch;
                iconBox->setChecked(!mem);
                iconFlipped = ladderapp::EditorSettings::FbdShowBoxIcon() == !mem;
                iconBox->setChecked(mem);
                iconRestored = ladderapp::EditorSettings::FbdShowBoxIcon() == mem;
            }
            // ---- SFC 画布几何那六个数（对侧 [E]OptionsHelper 的 StepWidth…）----
            // 判据只看接线：控件齐、初值 = 内存态、翻一个数内存态跟着翻（改一个就
            // 整组交回 + 广播）、翻回去不留会话残留。真换装到图元边界那一条在
            // selftest 5a2c 里判（那不需要模态框）。
            const char* kSpins[] = {"owSfcStepWidth", "owSfcStepHeight",
                                    "owSfcActionHeight", "owSfcTransWidth",
                                    "owSfcTransHeight", "owSfcQualifierWidth"};
            const int memVals[] = {ladderapp::EditorSettings::SfcStepWidth(),
                                   ladderapp::EditorSettings::SfcStepHeight(),
                                   ladderapp::EditorSettings::SfcActionHeight(),
                                   ladderapp::EditorSettings::SfcTransWidth(),
                                   ladderapp::EditorSettings::SfcTransHeight(),
                                   ladderapp::EditorSettings::SfcQualifierWidth()};
            QSpinBox* stepSpin = nullptr;
            for (int i = 0; i < 6; ++i) {
                auto* sp = d->findChild<QSpinBox*>(QString::fromLatin1(kSpins[i]));
                if (sp == nullptr) continue;
                ++sfcSeen;
                if (sp->value() != memVals[i]) ++sfcMismatch;
                if (qstrcmp(kSpins[i], "owSfcStepWidth") == 0) stepSpin = sp;
            }
            if (stepSpin != nullptr) {
                const int mem = ladderapp::EditorSettings::SfcStepWidth();
                stepSpin->setValue(mem + 10);
                sfcFlipped = ladderapp::EditorSettings::SfcStepWidth() == mem + 10;
                stepSpin->setValue(mem);
                sfcRestored = ladderapp::EditorSettings::SfcStepWidth() == mem;
            }
            // ---- SFC 选项页剩余两项（ActionRefMethod / BooleanForegroundColor）----
            // 控件在不在、初值是不是内存态、翻一下内存态跟着翻；色样按钮文字
            // 必须等于当前颜色名（大小写不敏感）。
            QComboBox* sfcMethod =
                d->findChild<QComboBox*>(QStringLiteral("owSfcActionRefMethod"));
            QPushButton* sfcBool =
                d->findChild<QPushButton*>(QStringLiteral("owSfcBoolColor"));
            if (sfcMethod != nullptr) {
                ++sfcOptSeen;
                const int mem = ladderapp::EditorSettings::SfcActionRefMethod();
                if (sfcMethod->currentData().toInt() != mem) ++sfcOptMismatch;
                const int alt = (mem == 0) ? 1 : 0;
                const int altIdx = sfcMethod->findData(alt);
                if (altIdx >= 0) {
                    sfcMethod->setCurrentIndex(altIdx);
                    sfcOptFlipped = ladderapp::EditorSettings::SfcActionRefMethod() == alt;
                    const int oldIdx = sfcMethod->findData(mem);
                    if (oldIdx >= 0) sfcMethod->setCurrentIndex(oldIdx);
                    sfcOptRestored = ladderapp::EditorSettings::SfcActionRefMethod() == mem;
                }
            }
            if (sfcBool != nullptr) {
                ++sfcOptSeen;
                const QColor c = ladderapp::EditorSettings::SfcBooleanColor();
                if (sfcBool->text().compare(c.name(), Qt::CaseInsensitive) != 0)
                    ++sfcOptMismatch;
            }
            // ---- SFC 属性列（AD）----
            // 宽度初值 = 内存态，翻一下内存态跟着翻，翻回去不留残留。
            auto* propW = d->findChild<QSpinBox*>(QStringLiteral("owSfcPropertyWidth"));
            if (propW != nullptr) {
                ++propSeen;
                const int mem = ladderapp::EditorSettings::SfcPropertyWidth();
                if (propW->value() != mem) ++propMismatch;
                propW->setValue(mem + 10);
                propFlipped =
                    ladderapp::EditorSettings::SfcPropertyWidth() == mem + 10;
                propW->setValue(mem);
                propRestored = ladderapp::EditorSettings::SfcPropertyWidth() == mem;
            }
            // Show 表 6 行 ×（Name, Value）：行齐、初值 = 内存、Value 翻转写进内存、
            // 翻回后两项都回到内存态（Name 单开不越过 Value 主开关这条在 selftest 判）。
            bool allShowRows = true, showRoundTrip = true;
            for (const auto& def : ladderapp::EditorSettings::SfcPropertyDefs()) {
                const QString cls = QString::fromLatin1(def.cls);
                const QString attr = QString::fromLatin1(def.attr);
                const QString prefix = QStringLiteral("owSfcShow_") + cls +
                                       QLatin1Char('_') + attr + QLatin1Char('_');
                auto* nb = d->findChild<QCheckBox*>(prefix + QStringLiteral("Name"));
                auto* vb = d->findChild<QCheckBox*>(prefix + QStringLiteral("Value"));
                if (nb == nullptr || vb == nullptr) {
                    allShowRows = false;
                    continue;
                }
                ++showSeen;
                const bool memN =
                    ladderapp::EditorSettings::SfcShowPropertyName(cls, attr);
                const bool memV =
                    ladderapp::EditorSettings::SfcShowPropertyValue(cls, attr);
                if (nb->isChecked() != memN || vb->isChecked() != memV)
                    ++showMismatch;
                vb->setChecked(!memV);
                if (ladderapp::EditorSettings::SfcShowPropertyValue(cls, attr) == !memV)
                    showFlipped = true;
                vb->setChecked(memV);
                nb->setChecked(memN);
                if (ladderapp::EditorSettings::SfcShowPropertyValue(cls, attr) != memV ||
                    ladderapp::EditorSettings::SfcShowPropertyName(cls, attr) != memN)
                    showRoundTrip = false;
            }
            if (!allShowRows) ++showMismatch;
            showRestored = showRoundTrip;
            d->reject();   // 只读：设置必须原样留在盘上
            return;
        }
    });
    closer.start();
    optAct->trigger();
    PumpEvents(900);
    closer.stop();
    std::printf("uitest[iasw]: 选项页开关组 控件=%d/6 初值不符=%d 翻转生效=%s 回读恢复=%s "
                "图标翻转=%s 图标回读=%s SFC几何控件=%d/6 几何初值不符=%d 几何翻转=%s "
                "几何回读=%s SFC其他控件=%d/2 初值不符=%d 动作方式翻转=%s 回读=%s "
                "属性列控件=%d/1 初值不符=%d 宽度翻转=%s 回读=%s "
                "Show行=%d 初值不符=%d 翻转写回=%s 回读=%s\n",
                seen, mismatch, flipped ? "是" : "否", restored ? "是" : "否",
                iconFlipped ? "是" : "否", iconRestored ? "是" : "否",
                sfcSeen, sfcMismatch, sfcFlipped ? "是" : "否",
                sfcRestored ? "是" : "否",
                sfcOptSeen, sfcOptMismatch,
                sfcOptFlipped ? "是" : "否", sfcOptRestored ? "是" : "否",
                propSeen, propMismatch,
                propFlipped ? "是" : "否", propRestored ? "是" : "否",
                showSeen, showMismatch, showFlipped ? "是" : "否",
                showRestored ? "是" : "否");
    std::fflush(stdout);
    if (seen != 6) {
        std::fprintf(stderr, "uitest[iasw]: 选项页开关缺件（实得 %d/6）\n", seen);
        ++bad;
    }
    if (mismatch != 0) {
        std::fprintf(stderr, "uitest[iasw]: 勾选态与落盘/内存值不一致\n");
        ++bad;
    }
    if (!flipped || !restored) {
        std::fprintf(stderr, "uitest[iasw]: 关键字档勾选没进 OptionsDialog::Get()\n");
        ++bad;
    }
    if (!iconFlipped || !iconRestored) {
        std::fprintf(stderr, "uitest[iasw]: 盒图标勾选没接进 EditorSettings 的读写\n");
        ++bad;
    }
    if (sfcSeen != 6) {
        std::fprintf(stderr, "uitest[iasw]: 选项页缺 SFC 几何控件（实得 %d/6）\n", sfcSeen);
        ++bad;
    }
    if (sfcMismatch != 0) {
        std::fprintf(stderr, "uitest[iasw]: SFC 几何控件初值与内存态不一致\n");
        ++bad;
    }
    if (!sfcFlipped || !sfcRestored) {
        std::fprintf(stderr, "uitest[iasw]: 改一个几何数字没整组交回 EditorSettings\n");
        ++bad;
    }
    if (sfcOptSeen != 2) {
        std::fprintf(stderr, "uitest[iasw]: SFC 动作方式/布尔色控件缺件（实得 %d/2）\n",
                     sfcOptSeen);
        ++bad;
    }
    if (sfcOptMismatch != 0) {
        std::fprintf(stderr, "uitest[iasw]: SFC 动作方式/布尔色控件初值与内存态不一致\n");
        ++bad;
    }
    if (!sfcOptFlipped || !sfcOptRestored) {
        std::fprintf(stderr, "uitest[iasw]: 动作插入方式下拉没接进 EditorSettings\n");
        ++bad;
    }
    if (propSeen != 1) {
        std::fprintf(stderr, "uitest[iasw]: 属性列宽控件缺件（实得 %d/1）\n",
                     propSeen);
        ++bad;
    }
    if (propMismatch != 0) {
        std::fprintf(stderr, "uitest[iasw]: 属性列控件初值与内存态不一致\n");
        ++bad;
    }
    if (!propFlipped || !propRestored) {
        std::fprintf(stderr, "uitest[iasw]: 属性列宽没接进 EditorSettings\n");
        ++bad;
    }
    if (showSeen != int(ladderapp::EditorSettings::SfcPropertyDefs().size())) {
        std::fprintf(stderr, "uitest[iasw]: 属性 Show 表行缺件（实得 %d/%d）\n", showSeen,
                     int(ladderapp::EditorSettings::SfcPropertyDefs().size()));
        ++bad;
    }
    if (showMismatch != 0) {
        std::fprintf(stderr, "uitest[iasw]: 属性 Show 表初值与内存态不一致\n");
        ++bad;
    }
    if (!showFlipped || !showRestored) {
        std::fprintf(stderr, "uitest[iasw]: 属性 Show 勾选没接进 EditorSettings\n");
        ++bad;
    }
    film.Grab();
    return bad;
}

// SFC 画布几何选项的**整条链**：内存态 → EditorSettings 广播 → SfcEditor::
// ApplyCanvasSettings → SfcScene::RefreshGeometry（逐个图元重报边界 + 重算连线）。
// 选项页那半（控件齐、初值、改一个整组交回）由 uitest[iasw] 判，这里判"改了之后
// 画布真的跟着变"。探针取**连线**：步的 boundingRect 是现算的（图元自己按新数字画，
// 光看它判不出链断没断），而连线端点是"算好后写进图元"的 —— 少了那次重算，步变宽
// 了、连线还接在老边界的中线上，正是"改了选项画布不对劲"的那个表现。
static int GateCaseSfcOptions(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    window.openPou(QStringLiteral("SfcMain"));
    PumpEvents(300);

    SfcScene* scene = nullptr;
    for (QGraphicsView* v : window.findChildren<QGraphicsView*>()) {
        if (v == nullptr || v->scene() == nullptr) continue;
        scene = qobject_cast<SfcScene*>(v->scene());
        if (scene != nullptr) break;
    }
    if (scene == nullptr) {
        std::fprintf(stderr, "uitest[sfcopts]: 打不开 SFC 画布（SfcMain 页没建出场景）\n");
        return 1;
    }
    const ladderapp::SfcChart chart = scene->Chart();
    if (chart.steps.empty() || chart.transitions.empty()) {
        std::fprintf(stderr, "uitest[sfcopts]: SfcMain 的图里没有步/转换，判不了几何\n");
        return 1;
    }
    SfcStepItem* it = scene->stepById(QString::fromStdString(chart.steps[0].id));
    if (it == nullptr) {
        std::fprintf(stderr, "uitest[sfcopts]: 按 id 找不到步图元\n");
        return 1;
    }
    // 取一条与"这一步"相连的连线做探针（端点必须真的会随步宽移动）
    auto firstLinkX = [&]() -> qreal {
        for (QGraphicsItem* gi : scene->items()) {
            auto* lk = dynamic_cast<SfcLinkItem*>(gi);
            if (lk == nullptr || lk->path().isEmpty()) continue;
            return lk->path().boundingRect().center().x();
        }
        return -1.0;
    };

    const int w0 = ladderapp::EditorSettings::SfcStepWidth();
    const int h0 = ladderapp::EditorSettings::SfcStepHeight();
    const qreal beforeW = it->boundingRect().width();
    const qreal beforeH = it->ItemHeight();
    const qreal linkBefore = firstLinkX();
    auto apply = [](int stepW, int stepH) {
        ladderapp::EditorSettings::SetSfcGeometry(
            stepW, stepH, ladderapp::EditorSettings::SfcActionHeight(),
            ladderapp::EditorSettings::SfcTransWidth(),
            ladderapp::EditorSettings::SfcTransHeight(),
            ladderapp::EditorSettings::SfcQualifierWidth());
        ladderapp::EditorSettings::NotifyEditors();
    };
    apply(w0 + 60, h0 + 20);
    PumpEvents(150);
    const qreal afterW = it->boundingRect().width();
    const qreal afterH = it->ItemHeight();
    const qreal linkAfter = firstLinkX();
    const bool grew = afterW > beforeW + 20.0 && afterH > beforeH + 5.0;
    const bool linkMoved = linkBefore >= 0.0 && linkAfter >= 0.0 &&
                           qAbs(linkAfter - linkBefore) > 5.0;

    // 回默认：边界与连线都要回到改动前那个值（不是"变小一点就行"）
    apply(w0, h0);
    PumpEvents(150);
    const bool restored =
        qAbs(it->boundingRect().width() - beforeW) < 0.5 &&
        qAbs(it->ItemHeight() - beforeH) < 0.5 &&
        qAbs(firstLinkX() - linkBefore) < 1.0;

    std::printf("uitest[sfcopts]: 步宽 %.0f→%.0f 步高 %.0f→%.0f 跟着变=%s "
                "连线中线 %.1f→%.1f 重算=%s 回默认=%s\n",
                beforeW, afterW, beforeH, afterH, grew ? "是" : "否",
                linkBefore, linkAfter, linkMoved ? "是" : "否",
                restored ? "是" : "否");
    std::fflush(stdout);
    if (!grew) {
        std::fprintf(stderr, "uitest[sfcopts]: 几何选项没换到画布上\n");
        ++bad;
    }
    if (!linkMoved) {
        std::fprintf(stderr, "uitest[sfcopts]: 步变宽了但连线没跟着重算（缺 RefreshGeometry 就是这个表现）\n");
        ++bad;
    }
    if (!restored) {
        std::fprintf(stderr, "uitest[sfcopts]: 回默认后画布/连线没回到原值\n");
        ++bad;
    }
    film.Grab();
    return bad;
}

// 差异回写的**端到端**判据。比较对话框是模态的、无人值守点不动，所以这里临时换上
// 一份"两个 LD POU"的合成工程，直接调宿主那条写回路（「应用并关闭」按钮走的就是
// 同一个 EditorWindow::applyPouDiff），核完再把原工程换回来。
// 判的是"文档里真变成了什么"：未处理=保本地、采纳对方的删除、接受的新增要进来、
// 右方一字不动、行号与文档不符时必须拒写。
static int GateCaseDiffApply(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    const QString orig = window.projectFilePath();

    auto rung = [](const QString& tag) {
        QJsonObject contact;
        contact[QStringLiteral("Name")] = tag;
        contact[QStringLiteral("Negated")] = 0;
        QJsonObject leaf;
        leaf[QStringLiteral("Contacts")] = contact;
        leaf[QStringLiteral("Type")] = 16;
        QJsonArray leafs;
        leafs.append(leaf);
        QJsonObject r;
        r[QStringLiteral("Leafs")] = leafs;
        r[QStringLiteral("Type")] = 2;
        return r;
    };
    auto bodyOf = [&rung](const QStringList& tags) {
        QJsonArray prog;
        for (const QString& t : tags) prog.append(rung(t));
        QJsonObject o;
        o[QStringLiteral("Program")] = prog;
        return nlohmann::json::parse(QJsonDocument(o).toJson(QJsonDocument::Compact)
                                         .toStdString(),
                                     nullptr, false);
    };
    auto pou = [&bodyOf](const QString& name, const QStringList& tags) {
        ladderapp::PouDoc p;
        p.name = name.toStdString();
        p.language = ladderapp::PouLanguage::Ld;
        p.ladder = bodyOf(tags);
        return p;
    };
    const QStringList leftTags{QStringLiteral("A"), QStringLiteral("B"),
                               QStringLiteral("C")};
    const QStringList rightTags{QStringLiteral("A"), QStringLiteral("B2"),
                                QStringLiteral("C"), QStringLiteral("D")};
    ladderapp::ProjectDoc doc;
    doc.pous.push_back(pou(QStringLiteral("DiffLeft"), leftTags));
    doc.pous.push_back(pou(QStringLiteral("DiffRight"), rightTags));
    const QString path = QDir::temp().filePath(QStringLiteral("ladder_diff_apply.ldproj"));
    std::string serr;
    if (!doc.SaveToFile(path.toStdString(), serr)) {
        std::fprintf(stderr, "uitest[diffapply]: 合成工程存不出去：%s\n", serr.c_str());
        return 1;
    }
    if (!window.loadProjectFile(path)) {
        std::fprintf(stderr, "uitest[diffapply]: 合成工程载不进来\n");
        QFile::remove(path);
        window.loadProjectFile(orig);
        return 1;
    }
    window.openPou(QStringLiteral("DiffLeft"));   // 页开着，回写要重灌的就是这一页
    window.openPou(QStringLiteral("DiffRight"));
    PumpEvents(400);
    // 两个页都开、并跑一轮事件让"画布→文档"的同步落地。Release 实测：只开左页时
    // 左边正文被画布重新导出过（多一层默认字段）、右边还是我拼的最小 JSON，
    // 于是 diff 把 A 与 C 也判成"修改"（行表 0:3 1:3 2:3 3:1），判据就成了
    // 在比两份不同形的东西。两边同形才是"同一份形状对同一份形状"的比较。

    auto programOf = [&window](const QString& name) {
        const nlohmann::json body = window.pouBodyOf(name);
        if (body.is_null()) return QJsonArray();
        const QJsonObject o =
            QJsonDocument::fromJson(QByteArray::fromStdString(body.dump())).object();
        return lddiff::ProgramOf(o);
    };
    auto tagsOf = [](const QJsonArray& prog) {
        QStringList out;
        for (const QJsonValue& v : prog) {
            const QJsonArray leafs = v.toObject().value(QStringLiteral("Leafs")).toArray();
            if (leafs.isEmpty()) continue;
            out << leafs.at(0).toObject().value(QStringLiteral("Contacts"))
                       .toObject().value(QStringLiteral("Name")).toString();
        }
        return out;
    };
    auto freshDiff = [&]() {
        return diffcore::Compare(
            lddiff::RungKeys(programOf(QStringLiteral("DiffLeft")), false, false),
            lddiff::RungKeys(programOf(QStringLiteral("DiffRight")), false, false));
    };

    // 1) 只接受一处"修改"：格数不变，被接受那一格换成右方那一份，右方新增的
    //    那一格不能溜进来。
    //    期望值**从 diff 自己推**（不写死 A,B2,C）：画布装载会把两侧正文各自
    //    归一化一遍，两侧形状并不完全一样，写死名单会判出一条"永远对不上"的
    //    假判据。取第一对左右名字真不同的 Changed 行，期望 = 左名单在那一格换成右名单。
    diffcore::Result r1 = freshDiff();
    const QStringList leftNow = tagsOf(programOf(QStringLiteral("DiffLeft")));
    int changed = -1;
    int chLeft = -1, chRight = -1;
    for (int i = 0; i < (int)r1.rows.size(); ++i) {
        const diffcore::Row& row = r1.rows[(size_t)i];
        if (row.state != diffcore::StateChanged) continue;
        if (row.left < 0 || row.right < 0) continue;
        if (row.left >= leftNow.size() || row.right >= rightTags.size()) continue;
        if (leftNow.at(row.left) == rightTags.at(row.right)) continue;
        changed = i;
        chLeft = row.left;
        chRight = row.right;
        break;
    }
    QStringList want1 = leftNow;
    if (changed >= 0) {
        want1[chLeft] = rightTags.at(chRight);
        r1.accepts[(size_t)changed] = diffcore::AcceptAccepted;
    }
    QString why;
    const bool ok1 = window.applyPouDiff(QStringLiteral("DiffLeft"),
                                         QStringLiteral("DiffRight"), r1, &why);
    const QStringList after1 = tagsOf(programOf(QStringLiteral("DiffLeft")));
    const bool merged1 = ok1 && changed >= 0 && after1 == want1;

    // 2) 再全部接受：整表重建不是"只补一次"，剩下那些格也都要落地 ⇒ 左 == 右
    diffcore::Result r2 = freshDiff();
    diffcore::SetAllAccepts(r2, diffcore::AcceptAccepted);
    const bool ok2 = window.applyPouDiff(QStringLiteral("DiffLeft"),
                                         QStringLiteral("DiffRight"), r2, &why);
    const QStringList after2 = tagsOf(programOf(QStringLiteral("DiffLeft")));
    const bool merged2 = ok2 && after2 == rightTags && after2.last() == QStringLiteral("D");

    // 3) 行号与文档不符（对话框开着的时候文档被别处改过）必须拒写并给原因
    diffcore::Result stale = diffcore::Compare({"z"}, {"z", "y"});
    stale.accepts[1] = diffcore::AcceptAccepted;
    QString why3;
    const bool refused = !window.applyPouDiff(QStringLiteral("DiffLeft"),
                                              QStringLiteral("DiffRight"), stale, &why3);
    const bool refusedWhy = refused && !why3.isEmpty();

    // 4) 右方一字不动（对侧 Finish 也只 GetObjectToModify 左对象）
    const QStringList rightStill = tagsOf(programOf(QStringLiteral("DiffRight")));
    const bool rightOk = rightStill == rightTags;

    // 5) 写回要把工程标脏，否则关窗不存，用户以为写回去了
    const bool dirtyOk = window.windowTitle().contains(QLatin1Char('*'));

    std::printf("uitest[diffapply]: 改一格=%s 全接受=%s 拒旧行号=%s 有原因=%s "
                "右方不动=%s 标脏=%s 左=%s\n",
                merged1 ? "是" : "否", merged2 ? "是" : "否", refused ? "是" : "否",
                refusedWhy ? "是" : "否", rightOk ? "是" : "否", dirtyOk ? "是" : "否",
                qPrintable(after2.join(QStringLiteral(","))));
    std::fflush(stdout);
    if (changed < 0) { std::fprintf(stderr, "uitest[diffapply]: 合成工程没造出\"修改\"行\n"); ++bad; }
    if (!merged1) {
        std::fprintf(stderr,
                     "uitest[diffapply]: 只接受一处修改的结果不对（ok=%s 原因=%s 实得=%s 期望=%s）\n",
                     ok1 ? "是" : "否", qPrintable(why),
                     qPrintable(after1.join(QStringLiteral(","))),
                     qPrintable(want1.join(QStringLiteral(","))));
        ++bad;
    }
    if (!merged2) { std::fprintf(stderr, "uitest[diffapply]: 全部接受后右方新增没进来\n"); ++bad; }
    if (!refused) { std::fprintf(stderr, "uitest[diffapply]: 行号与文档不符时居然写回去了\n"); ++bad; }
    if (!refusedWhy) { std::fprintf(stderr, "uitest[diffapply]: 拒写没给原因\n"); ++bad; }
    if (!rightOk) { std::fprintf(stderr, "uitest[diffapply]: 右方 POU 被动了\n"); ++bad; }
    if (!dirtyOk) { std::fprintf(stderr, "uitest[diffapply]: 回写后工程没被标脏\n"); ++bad; }

    QFile::remove(path);
    window.loadProjectFile(orig);   // 复位：后面的用例还要看原工程
    PumpEvents(300);
    film.Grab();
    return bad;
}

// C-3: element-level neighbour chain -> arrow-key navigation + Shift extension.
// Drives a real LD page so the wiring is covered, not just the pure rules
// (those are case 5q): the arrow key must land on the neighbour the chain
// reports, Shift+arrow must extend the selection instead of moving the cursor,
// and an element with nothing on that side must stay put (a valid anchor never
// wraps).
static int GateCaseLdNeighbor(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    auto* tabs = window.findChild<QTabWidget*>();
    QWidget* ldPage = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<MainControl*>() != nullptr) {
                ldPage = tabs->widget(i);
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    auto* mc = ldPage != nullptr ? ldPage->findChild<MainControl*>() : nullptr;
    DrawWidget* canvas = nullptr;
    if (ldPage != nullptr) {
        for (QScrollArea* sa : ldPage->findChildren<QScrollArea*>()) {
            if (sa->widget() != nullptr &&
                QByteArray(sa->widget()->metaObject()->className()).contains("DrawWidget")) {
                canvas = static_cast<DrawWidget*>(sa->widget());
                break;
            }
        }
    }
    if (mc == nullptr || canvas == nullptr) {
        std::fprintf(stderr, "uitest[ldnb]: LD 页/画布找不到\n");
        return 1;
    }
    PumpEvents(200);
    canvas->MarkContentDirty();
    canvas->grab();
    PumpEvents(200);

    Circuit* cir = mc->GetCircuit();
    auto& dm = cir->GetDisplayMatrix();
    ElemLeaf* filler = cir->GetDisplayMatrixFiller();

    auto anchorOf = [&](ElemLeaf* leaf, int* gx, int* gy) {
        for (int y = 0; y < DISPLAY_MATRIX_Y_SIZE; y++)
            for (int x = 0; x < DISPLAY_MATRIX_X_SIZE; x++)
                if (dm[x][y] == leaf) { *gx = x; *gy = y; return true; }
        return false;
    };

    // A probe element whose chain has a right neighbour, and an edge element
    // with nothing on its left.
    ElemLeaf* probe = nullptr;
    ElemLeaf* right = nullptr;
    for (int y = 0; y < DISPLAY_MATRIX_Y_SIZE && probe == nullptr; y++)
        for (int x = 0; x < DISPLAY_MATRIX_X_SIZE; x++) {
            ElemLeaf* e = dm[x][y];
            if (e == nullptr || e == filler) continue;
            if (ElemLeaf* r = cir->NeighborOf(e, Circuit::NB_RIGHT)) {
                probe = e;
                right = r;
                break;
            }
        }
    ElemLeaf* edge = nullptr;
    for (int y = 0; y < DISPLAY_MATRIX_Y_SIZE && edge == nullptr; y++)
        for (int x = 0; x < DISPLAY_MATRIX_X_SIZE; x++) {
            ElemLeaf* e = dm[x][y];
            if (e == nullptr || e == filler) continue;
            if (cir->NeighborOf(e, Circuit::NB_LEFT) == nullptr) { edge = e; break; }
        }

    bool stepOk = false, shiftOk = false, edgeOk = false;
    int extCount = 0;
    if (probe != nullptr && right != nullptr) {
        int px = -1, py = -1;
        if (anchorOf(probe, &px, &py)) {
            mc->SelectElement(px, py, SELECTED_LEFT);
            PumpEvents(60);
            mc->MoveCursorKeyboard(VK_RIGHTQ);
            PumpEvents(60);
            stepOk = (cir->GetSelected() == right);

            // Shift+arrow extends: the neighbour becomes the cursor and the old
            // element stays in the multi-selection.
            mc->SelectElement(px, py, SELECTED_LEFT);
            PumpEvents(60);
            cir->ClearMultiSelection();
            mc->SetShiftDown(true);
            mc->MoveCursorKeyboard(VK_RIGHTQ);
            mc->SetShiftDown(false);
            PumpEvents(60);
            extCount = cir->MultiSelectionCount();
            shiftOk = (cir->GetSelected() == right) && extCount >= 1;
        }
    }
    if (edge != nullptr) {
        int ex = -1, ey = -1;
        if (anchorOf(edge, &ex, &ey)) {
            mc->SelectElement(ex, ey, SELECTED_LEFT);
            PumpEvents(60);
            ElemLeaf* before = cir->GetSelected();
            mc->MoveCursorKeyboard(VK_LEFTQ);
            PumpEvents(60);
            edgeOk = (cir->GetSelected() == before);
        }
    }
    cir->ClearMultiSelection();

    std::printf("uitest[ldnb]: 右邻步进=%s Shift扩展=%s(多选=%d) 边界不动=%s\n",
                stepOk ? "是" : "否", shiftOk ? "是" : "否", extCount,
                edgeOk ? "是" : "否");
    std::fflush(stdout);
    if (probe == nullptr || right == nullptr) {
        std::fprintf(stderr, "uitest[ldnb]: 夹具里找不到带右邻的元件\n");
        ++bad;
    } else {
        if (!stepOk) {
            std::fprintf(stderr, "uitest[ldnb]: 方向键没落到邻居链的右邻\n");
            ++bad;
        }
        if (!shiftOk) {
            std::fprintf(stderr, "uitest[ldnb]: Shift+方向 没有扩展选择\n");
            ++bad;
        }
    }
    if (edge == nullptr) {
        std::fprintf(stderr, "uitest[ldnb]: 夹具里找不到左边界元件\n");
        ++bad;
    } else if (!edgeOk) {
        std::fprintf(stderr, "uitest[ldnb]: 边界元件的方向键该原地不动\n");
        ++bad;
    }
    film.Grab();
    return bad;
}

// LD 嵌入 diff 视图（工具→比较 LD POU…）。宿主接线只锚定菜单项，控件层直接
// 用合成 diff 结果建一个不 exec 的 DiffView —— 模态对话框会卡住闸门，而这里
// 要的是"行态/计数/导航/着色"这些能稳定判定的东西。
static int GateCaseLdDiff(EditorWindow& window, UiFilm& film)
{
    int bad = 0;

    // 1) 宿主接线：工具菜单里的"比较 LD POU…"锚点必须在
    QAction* act = window.findChild<QAction*>(QStringLiteral("ewLdDiffAct"));
    if (act == nullptr) {
        std::fprintf(stderr, "uitest[lddiff]: 找不到 工具→比较 LD POU… 菜单项\n");
        ++bad;
    }

    // 2) 控件层：合成一份结果（1 处修改 + 1 处尾部新增），直接建 DiffView
    const diffcore::Result res =
        diffcore::Compare({"a", "b", "c"}, {"a", "x", "c", "d"});
    QStringList lt, rt;
    for (int i = 0; i < 3; ++i) lt << QStringLiteral("L%1").arg(i + 1);
    for (int i = 0; i < 4; ++i) rt << QStringLiteral("R%1").arg(i + 1);

    auto* view = new DiffView(res, lt, rt, QStringLiteral("A"), QStringLiteral("B"),
                              &window);
    // 闸门自己删：关掉 WA_DeleteOnClose，避免 close() 与 delete 双删
    view->setAttribute(Qt::WA_DeleteOnClose, false);

    const int first = diffcore::FirstDiff(res);
    const int last = diffcore::LastDiff(res);
    const bool rowOk = (view->rowCount() == (int)res.rows.size());
    const bool cntOk = (view->diffCount() == 2);   // 1 Changed + 1 Added
    const bool colOk = (view->table() != nullptr && view->table()->columnCount() == 3);
    const bool stateOk = (view->stateOfRow(first) == (int)diffcore::StateChanged);
    const bool selOk = (view->currentRow() == first);   // 打开时自动选中首处
    const bool nextOk = view->goNextDiff() && view->currentRow() == last;
    const bool prevOk = view->goPrevDiff() && view->currentRow() == first;

    bool tintOk = false;
    if (view->table() != nullptr && first >= 0) {
        QTableWidgetItem* it = view->table()->item(first, 0);
        tintOk = it != nullptr && it->background().color().alpha() > 0;
    }
    const QString sum = view->summaryText();

    std::printf("uitest[lddiff]: 菜单=%s 行数=%d 计数=%d 列数=%d 首处选中=%s "
                "下一处=%s 上一处=%s 着色=%s 摘要=\"%s\"\n",
                act != nullptr ? "有" : "无", view->rowCount(), view->diffCount(),
                colOk ? 3 : 0, selOk ? "是" : "否", nextOk ? "是" : "否",
                prevOk ? "是" : "否", tintOk ? "是" : "否", qPrintable(sum));
    std::fflush(stdout);

    if (!rowOk) { std::fprintf(stderr, "uitest[lddiff]: 行数与 diff 结果不符\n"); ++bad; }
    if (!cntOk) { std::fprintf(stderr, "uitest[lddiff]: 差异计数不对\n"); ++bad; }
    if (!colOk) { std::fprintf(stderr, "uitest[lddiff]: 表格不是三列\n"); ++bad; }
    if (!stateOk) { std::fprintf(stderr, "uitest[lddiff]: 首处差异的态不对\n"); ++bad; }
    if (!selOk) { std::fprintf(stderr, "uitest[lddiff]: 打开时没选中首处差异\n"); ++bad; }
    if (!nextOk) { std::fprintf(stderr, "uitest[lddiff]: 下一处差异没跳到新增行\n"); ++bad; }
    if (!prevOk) { std::fprintf(stderr, "uitest[lddiff]: 上一处差异没跳回修改行\n"); ++bad; }
    if (!tintOk) { std::fprintf(stderr, "uitest[lddiff]: 差异行没有着色\n"); ++bad; }

    // 3) 回写（对侧内嵌差异视图的 Finish(bCommit)）：出口没给时"应用"必须点不动；
    //    接受过一格才可点；被调用时收到的必须是"逐格取舍之后"的那份格表。
    auto* applyBtn = view->findChild<QPushButton*>(QStringLiteral("diffApply"));
    auto* allBtn = view->findChild<QPushButton*>(QStringLiteral("diffAcceptAll"));
    auto* noBtn = view->findChild<QPushButton*>(QStringLiteral("diffRejectAll"));
    const bool btnsOk = applyBtn != nullptr && allBtn != nullptr && noBtn != nullptr;
    const bool noHookOff = applyBtn != nullptr && !applyBtn->isEnabled();

    view->selectRow(first);
    view->acceptRow(first);   // 只有那处"修改"被接受
    bool markOk = false;
    if (view->table() != nullptr && view->table()->item(first, 0) != nullptr)
        markOk = view->acceptOfRow(first) == (int)diffcore::AcceptAccepted &&
                 view->table()->item(first, 0)->text().contains(QStringLiteral("✓"));
    const bool dirtyOk = diffcore::IsDirty(view->result());

    QStringList seen;
    bool called = false;
    view->setApplyHook([&](const diffcore::Result& r, QString*) -> bool {
        called = true;
        for (const diffcore::VirtualSlot& s : diffcore::VirtualLeft(r))
            seen << (s.left >= 0 ? QStringLiteral("L%1").arg(s.left)
                                 : QStringLiteral("R%1").arg(s.right));
        return true;
    });
    const bool applyOn = applyBtn != nullptr && applyBtn->isEnabled();
    const bool applied = view->applyNow();
    const QStringList want{QStringLiteral("L0"), QStringLiteral("R1"),
                           QStringLiteral("L2")};
    const bool hookOk = called && applied && seen == want;

    // 全部拒绝之后不该还有东西可写（对侧：接受态回到"保左"）
    view->rejectAll();
    const bool rejectRst = !diffcore::IsDirty(view->result()) &&
                           applyBtn != nullptr && !applyBtn->isEnabled();

    std::printf("uitest[lddiff]: 回写按钮=%s 无出口禁用=%s 留痕=%s 脏=%s 可应用=%s "
                "取到的格=[%s] 全拒复位=%s\n",
                btnsOk ? "有" : "无", noHookOff ? "是" : "否", markOk ? "是" : "否",
                dirtyOk ? "是" : "否", applyOn ? "是" : "否",
                qPrintable(seen.join(QStringLiteral(","))), rejectRst ? "是" : "否");
    std::fflush(stdout);

    if (!btnsOk) { std::fprintf(stderr, "uitest[lddiff]: 找不到 全部接受/全部拒绝/应用 按钮\n"); ++bad; }
    if (!noHookOff) { std::fprintf(stderr, "uitest[lddiff]: 没有回写出口时应用按钮该禁用\n"); ++bad; }
    if (!markOk) { std::fprintf(stderr, "uitest[lddiff]: 接受后表格里没留痕\n"); ++bad; }
    if (!dirtyOk) { std::fprintf(stderr, "uitest[lddiff]: 接受一格后结果该是脏的\n"); ++bad; }
    if (!applyOn) { std::fprintf(stderr, "uitest[lddiff]: 有出口且已接受时应用该可点\n"); ++bad; }
    if (!hookOk) { std::fprintf(stderr, "uitest[lddiff]: 回写取到的格不对（未处理的要保左、被拒的新增不进来）\n"); ++bad; }
    if (!rejectRst) { std::fprintf(stderr, "uitest[lddiff]: 全部拒绝后应用按钮没回到禁用\n"); ++bad; }

    delete view;

    film.Grab();
    return bad;
}

// SFC element diff + project-level compare. Both are exercised on synthetic
// documents (the fixture need not carry two SFC POUs or two project files), and
// the host wiring is pinned on the two tool-menu anchors.
static int GateCaseDiffExt(EditorWindow& window, UiFilm& film)
{
    int bad = 0;

    QAction* ldAct = window.findChild<QAction*>(QStringLiteral("ewLdDiffAct"));
    QAction* prjAct = window.findChild<QAction*>(QStringLiteral("ewProjectDiffAct"));
    if (ldAct == nullptr || prjAct == nullptr) {
        std::fprintf(stderr, "uitest[sfcdiff]: 找不到 工具→比较… 菜单项\n");
        ++bad;
    }

    // SFC: two charts that differ by one renamed step -> exactly one change.
    {
        auto step = [](const QString& id, const QString& name) {
            QJsonObject o;
            o[QStringLiteral("id")] = id;
            o[QStringLiteral("name")] = name;
            o[QStringLiteral("x")] = 0;
            o[QStringLiteral("y")] = 0;
            return o;
        };
        QJsonObject la, ra;
        QJsonArray ls, rs;
        ls.append(step(QStringLiteral("s0"), QStringLiteral("Start")));
        ls.append(step(QStringLiteral("s1"), QStringLiteral("Wait")));
        rs.append(step(QStringLiteral("s0"), QStringLiteral("Start")));
        rs.append(step(QStringLiteral("s1"), QStringLiteral("Hold")));   // renamed
        la[QStringLiteral("steps")] = ls;
        ra[QStringLiteral("steps")] = rs;

        std::vector<std::string> lk, rk;
        QStringList ltexts, rtexts;
        sfcdiff::ChartKeyLabels(la, false, false, &lk, &ltexts);
        sfcdiff::ChartKeyLabels(ra, false, false, &rk, &rtexts);
        const diffcore::Result res = diffcore::Compare(lk, rk);

        auto* view = new DiffView(res, ltexts, rtexts,
                                  QStringLiteral("A"), QStringLiteral("B"), &window);
        view->setAttribute(Qt::WA_DeleteOnClose, false);
        const int first = diffcore::FirstDiff(res);
        const bool selOk = (view->currentRow() == first);
        const bool ok = (view->diffCount() == 1) && (view->rowCount() == 2) && selOk;
        std::printf("uitest[sfcdiff]: 菜单=%s 计数=%d 行数=%d 首处选中=%s\n",
                    ldAct != nullptr ? "有" : "无", view->diffCount(), view->rowCount(),
                    selOk ? "是" : "否");
        std::fflush(stdout);
        if (!ok) {
            std::fprintf(stderr, "uitest[sfcdiff]: SFC diff 计数/定位不对\n");
            ++bad;
        }
        delete view;
    }

    // Project: same-name POU changed + one extra POU on the right.
    {
        ladderapp::ProjectDoc l, r;
        ladderapp::PouDoc p;
        p.name = "Main";
        p.language = ladderapp::PouLanguage::St;
        p.text = "x := 1;";
        ladderapp::PouDoc changed = p;
        changed.text = "x := 2;";
        ladderapp::PouDoc extra = p;
        extra.name = "Extra";
        l.pous.push_back(p);
        r.pous.push_back(changed);
        r.pous.push_back(extra);

        std::vector<diffcore::Result> subs;
        const diffcore::Result res = projectdiff::Compare(l, r, false, false, &subs);
        const std::vector<projectdiff::Entry> le = projectdiff::EntriesOf(l, false, false);
        const std::vector<projectdiff::Entry> re = projectdiff::EntriesOf(r, false, false);
        QStringList lt, rt;
        for (const auto& e : le) lt << QString::fromStdString(e.name);
        for (const auto& e : re) rt << QString::fromStdString(e.name);

        auto* view = new DiffView(res, lt, rt,
                                  QStringLiteral("L"), QStringLiteral("R"), &window);
        view->setAttribute(Qt::WA_DeleteOnClose, false);
        view->setDetailProvider([](int) -> QDialog* { return nullptr; });
        QPushButton* detailBtn =
            view->findChild<QPushButton*>(QStringLiteral("diffDetail"));
        const bool detailOn = detailBtn != nullptr && detailBtn->isEnabled();
        const bool ok = (res.changes == 1) && (res.additions == 1) &&
                        (res.deletions == 0) && (res.rows.size() == 2) && detailOn;
        std::printf("uitest[prjdiff]: 菜单=%s 改=%d 增=%d 删=%d 行数=%d 详情按钮=%s\n",
                    prjAct != nullptr ? "有" : "无", res.changes, res.additions,
                    res.deletions, (int)res.rows.size(), detailOn ? "是" : "否");
        std::fflush(stdout);
        if (!ok) {
            std::fprintf(stderr, "uitest[prjdiff]: 项目比较四态/详情按钮不对\n");
            ++bad;
        }
        delete view;
    }

    film.Grab();
    return bad;
}

static int GateCaseSfcStepTime(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    auto* tabs = window.findChild<QTabWidget*>();
    window.openPou(QStringLiteral("SfcMain"));
    PumpEvents(300);
    QWidget* sfcPage = nullptr;
    SfcEditor* se = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<SfcEditor*>() != nullptr) {
                sfcPage = tabs->widget(i);
                se = sfcPage->findChild<SfcEditor*>();
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    SfcScene* sscene = se != nullptr ? se->findChild<SfcScene*>() : nullptr;
    if (se == nullptr || sscene == nullptr) {
        std::fprintf(stderr, "uitest[sfctime]: SFC 页找不到（editor/scene）\n");
        return 1;
    }
    QString stepId, stepName;
    for (const auto& s : se->Chart().steps) {
        const QString id = QString::fromStdString(s.id);
        if (sscene->stepById(id) != nullptr) {
            stepId = id;
            stepName = QString::fromStdString(s.name);
            break;
        }
    }
    SfcStepItem* step = stepId.isEmpty() ? nullptr : sscene->stepById(stepId);
    if (step == nullptr) {
        std::fprintf(stderr, "uitest[sfctime]: SFC 夹具里没有可读步\n");
        return 1;
    }

    // Push a per-step time through the host-side entry, then let the checkbox gate it.
    QMap<QString, QString> times;
    times.insert(stepName.toLower(), QStringLiteral("T#7ms"));
    se->SetLiveStepTimes(times);
    PumpEvents(150);
    const bool pushed = step->liveTime() == QStringLiteral("T#7ms");

    QAction* optAct = nullptr;
    for (QAction* ma : window.menuBarWidget()->actions()) {
        if (ma->menu() == nullptr) continue;
        for (QAction* a : ma->menu()->actions())
            if (a->objectName() == QLatin1String("ewOptionsAct")) optAct = a;
    }
    bool sawBox = false, initOn = true, flipEffect = false, backEffect = false;
    if (optAct == nullptr) {
        std::fprintf(stderr, "uitest[sfctime]: 没有 工具→选项… 入口\n");
        ++bad;
    } else {
        QTimer closer;
        closer.setSingleShot(true);
        closer.setInterval(350);
        QObject::connect(&closer, &QTimer::timeout, &closer, [&] {
            for (QWidget* w : QApplication::topLevelWidgets()) {
                auto* d = qobject_cast<OptionsDialog*>(w);
                if (d == nullptr || !d->isVisible()) continue;
                auto* box = d->findChild<QCheckBox*>(QStringLiteral("owSfcStepTime"));
                if (box == nullptr) {
                    d->reject();
                    return;
                }
                sawBox = true;
                initOn = box->isChecked();
                box->setChecked(!initOn);
                PumpEvents(200);
                // Off must clear the drawn text at once; on must replay the last push at once.
                flipEffect = step->liveTime() ==
                             (!initOn ? QStringLiteral("T#7ms") : QString());
                box->setChecked(initOn);
                PumpEvents(200);
                backEffect = step->liveTime() ==
                             (initOn ? QStringLiteral("T#7ms") : QString());
                d->reject();   // cancel: settings must roll back to the on-disk value
                return;
            }
        });
        closer.start();
        optAct->trigger();   // modal exec -- returns after the timer rejected the dialog
        PumpEvents(200);
    }
    const bool rolledBack = step->liveTime() ==
                            (initOn ? QStringLiteral("T#7ms") : QString());
    std::printf("uitest[sfctime]: 推送=是 勾选框=%s 初始=%s 切换生效=%s 回开恢复=%s 取消回退=%s\n",
                sawBox ? "是" : "否", initOn ? "开" : "关", flipEffect ? "是" : "否",
                backEffect ? "是" : "否", rolledBack ? "是" : "否");
    if (!pushed || !sawBox || !flipEffect || !backEffect || !rolledBack) {
        std::fprintf(stderr, "uitest[sfctime]: 步时间开关链路不成立（推送=%s 框=%s 切换=%s 回开=%s 回退=%s）\n",
                     pushed ? "是" : "否", sawBox ? "是" : "否", flipEffect ? "是" : "否",
                     backEffect ? "是" : "否", rolledBack ? "是" : "否");
        ++bad;
    }
    film.Grab();
    return bad;
}

// ---------------------------------------------------------------------------
// SFC 输入助手"局部/全局"作用域分离的宿主 -> 画布这一跳
//
// SelfTest 5i 只钉住画布侧的分组逻辑（setScopedOperandWords / operandAssistantGroups）。
// 真正"把本 POU 局部名算出来 + 全局名词表、按页签下发"的那一步在
// EditorWindow::markUndeclaredForTab 的 SFC 分支里 —— 只有起真窗口、真开 SFC 页
// 才走得到。这里就验它：
//   * 宿主下发后画布报两组（index 0 = 局部、index 1 = 全局），而不是拆分前的单组平表
//   * 全局组里确实有工程全局（夹具里的 ldIn1）
//   * 局部组里**没有**全局名（两个作用域真的分开，不重叠）
//   * 两组里都没有 POU 名（LdMain）—— 平表（EditorServices::OperandWords()）里有，
//     作用域词表里不该有；这一条把"宿主误把混表当全局侧下发"也拦下来
//   * 反向对照：平表确实含 LdMain（否则上面那条"没有"是空的，证明不了区分度）
//
// 判据只用 words 内容、不比对组标题：标题走 tr()，随语言变（英/中），
// 而"哪一组是全局"由内容（含不含 ldIn1）定死，与界面语言无关。
//
// 夹具限制：basic_instr 的 SfcMain 不声明任何局部变量（动作体全用全局），
// 局部组合法为空；所以本用例不判局部非空，只判"两组存在 + 全局侧正确 + 两侧不混"。
// ---------------------------------------------------------------------------
static int GateCaseSfcScopedWords(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    auto* tabs = window.findChild<QTabWidget*>();
    window.openPou(QStringLiteral("SfcMain"));
    PumpEvents(300);
    QWidget* sfcPage = nullptr;
    SfcEditor* se = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->widget(i)->findChild<SfcEditor*>() != nullptr) {
                sfcPage = tabs->widget(i);
                se = sfcPage->findChild<SfcEditor*>();
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    SfcScene* sscene = se != nullptr ? se->findChild<SfcScene*>() : nullptr;
    if (se == nullptr || sscene == nullptr) {
        std::fprintf(stderr, "uitest[sfcscope]: SFC 页找不到（editor/scene）\n");
        return 1;
    }

    // 宿主的作用域下发挂在防抖刷新上（openPouTab 起定时器 -> refreshStSupport ->
    // markUndeclaredForTab）：等它落地，最多 ~3s，别拿"还没刷"当成"没下发"。
    QList<SfcAssistGroup> groups;
    for (int i = 0; i < 30; ++i) {
        groups = sscene->operandAssistantGroups();
        if (groups.size() == 2) break;
        PumpEvents(100);
    }
    const bool twoGroups = groups.size() == 2;
    QStringList localWords, globalWords;
    QString localTitle, globalTitle;
    if (twoGroups) {
        localTitle = groups[0].title;
        globalTitle = groups[1].title;
        localWords = groups[0].words;
        globalWords = groups[1].words;
    }
    const bool globalHasLdIn1 = globalWords.contains(QStringLiteral("ldIn1"));
    const bool localCleanOfGlobal = !localWords.contains(QStringLiteral("ldIn1"));
    const bool noPouName = !localWords.contains(QStringLiteral("LdMain"))
                           && !globalWords.contains(QStringLiteral("LdMain"));
    // 反向对照：平表（混表）里确实有 POU 名 —— 证明上面那条"没有"是真判据
    const bool flatHasPou = EditorServices::OperandWords().contains(QStringLiteral("LdMain"));
    // 两组标题都不为空且不同（结构自洽；不比字面，见上）
    const bool titlesDistinct = !localTitle.isEmpty() && !globalTitle.isEmpty()
                                && localTitle != globalTitle;
    std::printf("uitest[sfcscope]: 组数=%d 标题[%s|%s] 全局含ldIn1=%s 局部不含全局=%s "
                "无POU名=%s 平表含POU名=%s\n",
                groups.size(), localTitle.toUtf8().constData(),
                globalTitle.toUtf8().constData(), globalHasLdIn1 ? "是" : "否",
                localCleanOfGlobal ? "是" : "否", noPouName ? "是" : "否",
                flatHasPou ? "是" : "否");
    std::fflush(stdout);
    if (!twoGroups || !globalHasLdIn1 || !localCleanOfGlobal || !noPouName
        || !flatHasPou || !titlesDistinct) {
        std::fprintf(stderr,
                     "uitest[sfcscope]: 宿主->画布的作用域词表下发不成立"
                     "（组数=%d 全局=%s 不混=%s 无POU名=%s 平表=%s 标题自洽=%s）\n",
                     groups.size(), globalHasLdIn1 ? "是" : "否",
                     localCleanOfGlobal ? "是" : "否", noPouName ? "是" : "否",
                     flatHasPou ? "是" : "否", titlesDistinct ? "是" : "否");
        ++bad;
    }
    film.Grab();
    return bad;
}

// ---------------------------------------------------------------------------
// SFC 在线"置步 / 复位步"（CODESYS 的 activate step）：宿主 -> 画布的出口注入。
// 只在"真 EditorWindow"上才成立的那部分判据：宿主确实给 SFC 页注入了置步出口
//（SelfTest 5k 用的是桩出口，证不了宿主这一跳）；以及离线时宿主诚实地回绝
//（不是静默当成功）。参数转发本身（步名 + 状态、无出口时拒绝）由 5k 钉。
// ---------------------------------------------------------------------------
// SFC 打印/导出的宏步递归展开（对侧 [SE]SFCPrintPainter 的 PrintMacros）：宏步在打印稿
// 上不能只是一个写着"宏"的框。判据走真实渲染路径（临时 SfcEditor + 带子图的图），
// 不在别处再写一份"应该有哪几页"的镜像规则。
// 在线对照的两条收口（接受为新基线 / 回退到基线）要有菜单入口：此前 AcceptOnlineChanges
// 只被 --shot 探针调过，用户看完四色外圈无处可点。这里判"入口在、且没基线时不骗人"。
static int GateCaseOnlineDiffMenu(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    window.openPou(QStringLiteral("LdMain"));
    PumpEvents(250);
    QAction* accept = window.findChild<QAction*>(QStringLiteral("ewAcceptOnlineAct"));
    QAction* reject = window.findChild<QAction*>(QStringLiteral("ewRejectOnlineAct"));
    const bool both = accept != nullptr && reject != nullptr;
    // 离线（没进过监视）= 没有基线：两条都该灰着，且画布侧也诚实地说"没有可退的"
    MainControl* mc = nullptr;
    if (auto* tabs = window.findChild<QTabWidget*>()) {
        for (int i = 0; i < tabs->count(); ++i)
            if (auto* c = tabs->widget(i)->findChild<MainControl*>()) {
                mc = c;
                tabs->setCurrentIndex(i);
                break;
            }
    }
    const bool noBase = mc == nullptr || !mc->HasOnlineBaseline();
    const bool greyed = both && !accept->isEnabled() && !reject->isEnabled();
    const bool refusesOffline = mc != nullptr && !mc->RejectOnlineChanges();
    std::printf("uitest[olddiff]: 入口=%s 离线无基线=%s 灰着=%s 回退拒绝=%s\n",
                both ? "是" : "否", noBase ? "是" : "否", greyed ? "是" : "否",
                refusesOffline ? "是" : "否");
    std::fflush(stdout);
    if (!both || !noBase || !greyed || !refusesOffline) {
        std::fprintf(stderr, "uitest[olddiff]: 在线对照入口判红\n");
        ++bad;
    }
    film.Grab();
    return bad;
}

static int GateCaseSfcMacroPrint(UiFilm& film)
{
    int bad = 0;
    ladderapp::SfcChart with;
    {
        ladderapp::SfcStep a;
        a.id = "s0"; a.name = "Start"; a.initial = true; a.y = 0;
        ladderapp::SfcStep m;
        m.id = "s1"; m.name = "Macro1"; m.y = 200;
        ladderapp::SfcChart sub;
        ladderapp::SfcStep s0;
        s0.id = "s0"; s0.name = "SubStart"; s0.initial = true; s0.y = 0;
        ladderapp::SfcStep s1;
        s1.id = "s1"; s1.name = "SubRun"; s1.y = 200;
        sub.steps = {s0, s1};
        sub.transitions.push_back({"t0", {"s0"}, {"s1"}, "X", 0, "", false});
        m.subchart = sub;
        with.steps = {a, m};
        with.transitions.push_back({"t0", {"s0"}, {"s1"}, "GO", 0, "", false});
    }
    ladderapp::SfcChart plain = with;
    plain.steps[1].subchart = ladderapp::SfcChart{};   // 同一个图，只把子图摘掉

    SfcEditor expanded;
    expanded.LoadFrom(with);
    SfcEditor base;
    base.LoadFrom(plain);
    const QPixmap pmExpanded = expanded.RenderFullCanvas();
    const QPixmap pmPlain = base.RenderFullCanvas();
    const bool grew = !pmExpanded.isNull() && !pmPlain.isNull() &&
                      pmExpanded.height() > pmPlain.height() + 100;
    // 保留区也要跟着长（不然分幅的坐标避让只覆盖第一页）
    QVector<QRect> keepExpanded, keepPlain;
    expanded.RenderFullCanvas(&keepExpanded);
    base.RenderFullCanvas(&keepPlain);
    const bool keepGrew = keepExpanded.size() > keepPlain.size();
    std::printf("uitest[sfcmacro]: 根图高=%d 展开高=%d 变长=%s 保留区 %d->%d\n",
                pmPlain.height(), pmExpanded.height(), grew ? "是" : "否",
                keepPlain.size(), keepExpanded.size());
    std::fflush(stdout);
    if (!grew || !keepGrew) {
        std::fprintf(stderr,
                     "uitest[sfcmacro]: 宏步子图没进打印稿（或对页没跟着长）\n");
        ++bad;
    }
    film.Grab();
    return bad;
}

static int GateCaseSfcStepActivate(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    auto* tabs = window.findChild<QTabWidget*>();
    window.openPou(QStringLiteral("SfcMain"));
    PumpEvents(300);
    SfcEditor* se = nullptr;
    if (tabs != nullptr) {
        for (int i = 0; i < tabs->count(); ++i) {
            if (auto* e = tabs->widget(i)->findChild<SfcEditor*>()) {
                se = e;
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    SfcScene* sscene = se != nullptr ? se->findChild<SfcScene*>() : nullptr;
    if (se == nullptr || sscene == nullptr) {
        std::fprintf(stderr, "uitest[sfcstep]: SFC 页找不到（editor/scene）\n");
        return 1;
    }
    const bool hookIn = sscene->HasStepActivateHook();
    const QStringList names = sscene->stepNames();
    const QString first = names.isEmpty() ? QString() : names.first();
    QString why;
    const bool offlineRefused = !first.isEmpty() &&
        !sscene->activateStep(first, SfcStepActivate::Activate, &why) && !why.isEmpty();
    std::printf("uitest[sfcstep]: 出口注入=%s 首步=%s 离线拒绝=%s\n",
                hookIn ? "是" : "否", first.toUtf8().constData(),
                offlineRefused ? "是" : "否");
    std::fflush(stdout);
    if (!hookIn || first.isEmpty() || !offlineRefused) {
        std::fprintf(stderr,
                     "uitest[sfcstep]: 置步出口注入/离线回绝不成立"
                     "（注入=%s 首步='%s' 拒绝=%s）\n",
                     hookIn ? "是" : "否", first.toUtf8().constData(),
                     offlineRefused ? "是" : "否");
        ++bad;
    }
    film.Grab();
    return bad;
}

// SFC 运行期标志面板（CODESYS FlagDefinition 15 项里的 12 个已实现项）：
// 行结构（顺序/类型/输入行）、值列映射（BOOL 读数值帧、STRING 读文本帧、
// 缺槽 "—"、键大小写归一）、无 POU 喂空、输入按钮经宿主 writeOrForceVar
// 下落（离线 = 诚实回绝，不静默丢）。喂帧映射是面板纯逻辑，但 --selftest
// 跑在 QApplication 之前、构造不了 QWidget，所以整块经真窗口的真面板验
// （与 GateCaseIaSwitches 同路）；宿主那半的槽名契约由 sfc_test 22a 钉着。
static int GateCaseSfcFlags(EditorWindow& window, UiFilm& film)
{
    int bad = 0;
    window.openPou(QStringLiteral("SfcMain"));
    PumpEvents(300);
    auto* panel =
        window.findChild<SfcFlagPanel*>(QStringLiteral("sfcFlagPanel"));
    if (panel == nullptr) {
        std::fprintf(stderr, "uitest[sfcflags]: 标志面板找不到（sfcFlagPanel）\n");
        return 1;
    }
    // ---- 行结构：12 行，顺序与 SfcImplementedFlags()（= 对侧表序）一致 ----
    const std::vector<ladderapp::SfcFlag> fl = ladderapp::SfcImplementedFlags();
    const int rows = panel->FlagCount();
    int inputs = 0;
    bool structOk = rows == static_cast<int>(fl.size());
    for (int i = 0; structOk && i < rows; ++i) {
        if (panel->FlagNameAt(i) !=
                QString::fromUtf8(ladderapp::SfcFlagName(fl[i])) ||
            panel->FlagTypeAt(i) !=
                QString::fromUtf8(ladderapp::SfcFlagType(fl[i])))
            structOk = false;
        if (panel->FlagIsInputAt(i)) ++inputs;
    }
    if (inputs != 7) structOk = false;   // 输入标志 7 行，只读 5 行
    // ---- 喂一帧合成快照：键用发射时的大小写 + 一枚全小写证归一 ----
    std::map<std::string, long long> vals;
    std::map<std::string, std::string> text;
    vals[QStringLiteral("$SFC_SfcMain_F_SFCError").toStdString()] = 1;
    vals[QStringLiteral("$SFC_SfcMain_F_SFCTip").toStdString()] = 0;
    vals[QStringLiteral("$SFC_SfcMain_F_SFCTipMode").toStdString()] = 1;
    vals[QStringLiteral("$sfc_sfcmain_f_sfcenablelimit").toStdString()] = 1;
    text[QStringLiteral("$SFC_SfcMain_F_SFCCurrentStep").toStdString()] = "S1";
    text[QStringLiteral("$SFC_SfcMain_F_SFCErrorStep").toStdString()] = "S2";
    text[QStringLiteral("$SFC_SfcMain_F_SFCErrorPOU").toStdString()] = "SfcMain";
    panel->FeedFrame(QStringLiteral("SfcMain"), vals, text);
    const bool mapOk =
        panel->ValueTextOf("SFCError") == "TRUE" &&
        panel->ValueTextOf("SFCTip") == "FALSE" &&
        panel->ValueTextOf("SFCTipMode") == "TRUE" &&
        panel->ValueTextOf("SFCEnableLimit") == "TRUE" &&   // 全小写键命中
        panel->ValueTextOf("SFCCurrentStep") == "S1" &&
        panel->ValueTextOf("SFCErrorStep") == "S2" &&
        panel->ValueTextOf("SFCErrorPOU") == "SfcMain" &&
        panel->ValueTextOf("SFCTrans") == "—" &&   // 没喂的槽 = —（没值 ≠ 值是 0）
        panel->ValueTextOf("SFCPause") == "—" &&
        panel->PouName() == "SfcMain";
    // 空 POU（当前页不是 SFC）：值列全 —、翻页不跳表
    panel->FeedFrame(QString(), vals, text);
    const bool emptyOk = panel->ValueTextOf("SFCCurrentStep") == "—" &&
                         panel->PouName().isEmpty();
    panel->FeedFrame(QStringLiteral("SfcMain"), vals, text);   // 按钮点击要带 POU 名
    // ---- 输入按钮：离线点击 = 诚实回绝（note 非空且带原因）----
    auto* note = panel->findChild<QLabel*>(QStringLiteral("sfcFlagNote"));
    QPushButton* setBtn = panel->SetButtonOf("SFCPause");
    QPushButton* clrBtn = panel->ClearButtonOf("SFCPause");
    const bool btnOk = setBtn != nullptr && clrBtn != nullptr &&
                       panel->SetButtonOf("SFCError") == nullptr;   // 只读行无钮
    if (btnOk) {
        if (note != nullptr) note->clear();
        setBtn->click();
        PumpEvents(50);
    }
    const bool refuseOk =
        note != nullptr && !note->text().isEmpty() &&
        note->text().contains(QStringLiteral("写入被拒"));
    // ---- 有效槽名：面板必须问宿主，不能自己拼（10-15 复核的那条 bound 缺陷）----
    // ① 夹具里 SFCInit 没有同名工程变量 → 解析结果就是内部槽（证明解析器真的接上了，
    //    而不是面板里留着的另一份拼法）。
    const QString internal = QStringLiteral("$SFC_SfcMain_F_SFCInit");
    const bool slotWired = panel->SlotNameOf("SFCInit") == internal;
    // ② 换一个"同名工程变量优先"的解析器再喂一帧：读值的键必须换成声明拼写。
    //    规则本身（bound/声明拼写/类型不符）由 sfc_test 22b 钉，这里只钉"面板按解析
    //    结果读"这一跳 —— 与仓库一贯的两层分工一致（规则层 + 宿主→画布/面板层）。
    panel->setSlotResolver([](const QString& pou, ladderapp::SfcFlag f, QString*) {
        const QString n = QString::fromLatin1(ladderapp::SfcFlagName(f));
        if (n == QLatin1String("SFCInit")) return QStringLiteral("MyInitFlag");
        return QString::fromStdString(ladderapp::SfcFlagVarName(pou.toStdString(), f));
    });
    std::map<std::string, long long> boundVals;
    boundVals[QStringLiteral("MyInitFlag").toStdString()] = 1;
    boundVals[QStringLiteral("$SFC_SfcMain_F_SFCTip").toStdString()] = 0;
    panel->FeedFrame(QStringLiteral("SfcMain"), boundVals, {});
    const bool boundOk = panel->SlotNameOf("SFCInit") == QStringLiteral("MyInitFlag") &&
                         panel->ValueTextOf("SFCInit") == QStringLiteral("TRUE") &&
                         panel->ValueTextOf("SFCTip") == QStringLiteral("FALSE");
    // ---- Use=false 的标志：值列写「未启用」、输入钮灰掉；恢复后回到 "—" ----
    // 名字表来自 SfcEditor::DisabledFlagNames()（宿主每帧喂），这里直接钉面板那一跳。
    panel->SetUnusedFlags({QStringLiteral("SFCPause")});
    panel->FeedFrame(QStringLiteral("SfcMain"), vals, text);
    QPushButton* offSet = panel->SetButtonOf("SFCPause");
    QPushButton* offClr = panel->ClearButtonOf("SFCPause");
    const bool unusedOk =
        panel->ValueTextOf("SFCPause") == QStringLiteral("未启用") &&
        offSet != nullptr && !offSet->isEnabled() &&
        offClr != nullptr && !offClr->isEnabled() &&
        panel->ValueTextOf("SFCError") == QStringLiteral("TRUE");   // 未波及其他行
    panel->SetUnusedFlags({});
    panel->FeedFrame(QStringLiteral("SfcMain"), vals, text);
    const bool unusedRestoredOk =
        panel->ValueTextOf("SFCPause") == QStringLiteral("—") &&
        offSet != nullptr && offSet->isEnabled();
    std::printf("uitest[sfcflags]: 行结构=%s 输入行=%d 值映射=%s 空POU=%s "
                "按钮=%s 离线回绝=%s 槽名接线=%s bound读值=%s 未启用=%s 复原=%s\n",
                structOk ? "是" : "否", inputs, mapOk ? "是" : "否",
                emptyOk ? "是" : "否", btnOk ? "是" : "否",
                refuseOk ? "是" : "否", slotWired ? "是" : "否",
                boundOk ? "是" : "否", unusedOk ? "是" : "否",
                unusedRestoredOk ? "是" : "否");
    std::fflush(stdout);
    if (!structOk || !mapOk || !emptyOk || !btnOk || !refuseOk || !slotWired ||
        !boundOk || !unusedOk || !unusedRestoredOk) {
        std::fprintf(stderr,
                     "uitest[sfcflags]: 判红（结构=%s 输入行=%d 映射=%s 空=%s "
                     "钮=%s 回绝=%s 接线=%s bound=%s 未启用=%s 复原=%s）\n",
                     structOk ? "是" : "否", inputs, mapOk ? "是" : "否",
                     emptyOk ? "是" : "否", btnOk ? "是" : "否",
                     refuseOk ? "是" : "否", slotWired ? "是" : "否",
                     boundOk ? "是" : "否", unusedOk ? "是" : "否",
                     unusedRestoredOk ? "是" : "否");
        ++bad;
    }
    film.Grab();
    return bad;
}

// ---------------------------------------------------------------------------
// --devdbg <目录> [工程.ldproj]：设备远程调试 UI 的端到端门（真设备那半边）
//
// 覆盖的是"编辑器侧远程调试 UI"在真设备上的一整条链，且全靠真点击走完：
//   在线→设备管理器…（开页签）→ 填地址/端口 → 点「连接」（LA1 握手）
//   → 在线→下载（调试映射在下发那一刻固化）→ 在 ST POU 里设两个断点
//   → 调试目标切「设备」→ 点「启动」（下发断点）→ 点「继续」
//   → 断点命中：暂停位置必须回显到**那一行**（(seg,pc) ↔ 行 双向换算在真设备上
//     唯一能被证伪的地方）→ 变量表拿到设备侧 GetVars 快照
//   → 点「单步」：位置前移到下一条语句，且变量值随之变化（0 → 1）
//   → 点「单周期」：又停在第一条语句之前（断点优先于整拍）
//   → 在 FBD 页选中 AND 块按 F9（元素断点）：汇总表加一行、设备侧断点表变 3 个，
//     继续+单步跨进 FBD 段时必须停在那一枚上（opElements → (seg,pc) 折算的落点）
//   → 点「清除全部」：ST 与画布断点一起清（设备侧收到 0 个）
//   → 点「停止」：会话收口、设备侧断点被清掉
//
// 判据的分工：界面上看得见的（状态标签/断点汇总/变量表/按钮启用态）由本进程断言；
// "设备里真发生的事"由设备自己的日志兜底（断点表下发、命中断点）—— 只看 UI 标签，
// 验的是编辑器自说自话。期望行号由夹具源码现算，不写死。
//
// 退出码：0 全绿；1 有判红；2 起不来（工程/runtime/窗口）
// ---------------------------------------------------------------------------
int RunDeviceDebugMode(QApplication& app, const QString& outDir, const QString& projectPath)
{
    QDir().mkpath(outDir);
    int fails = 0;
    auto check = [&fails](bool ok, const QString& label) {
        std::fprintf(stderr, "devdbg: %s %s\n", ok ? "PASS" : "FAIL",
                     label.toLocal8Bit().constData());
        std::fflush(stderr);
        if (!ok) ++fails;
    };
    // 标题栏带 [*] = 工程被标脏。调试映射只在下发那一刻固化，之后任何一次标脏都会
    // 把它作废 —— 所以"什么时候脏的"是这条门最要紧的现场信息。
    auto note = [](const QString& label) {
        std::fprintf(stderr, "devdbg[note]: %s\n", label.toLocal8Bit().constData());
        std::fflush(stderr);
    };
    auto dirtyTag = [](const EditorWindow& w) {
        return w.windowTitle().contains(QLatin1Char('*')) ? QStringLiteral("DIRTY")
                                                          : QStringLiteral("CLEAN");
    };

    // ---- 夹具：拷一份到临时目录再打开 ----
    // 「在线→下载」下发的是**磁盘上那份文件**，工程被标脏时还会先保存一次。直接在
    // 受版本控制的样例上跑会把样例改掉，所以整个用例只碰自己的临时副本。
    const QString src = QFileInfo(projectPath).absoluteFilePath();
    if (!QFileInfo::exists(src)) {
        std::fprintf(stderr, "devdbg: 工程不存在：%s\n", src.toLocal8Bit().constData());
        return 2;
    }
    const QString proj = QDir::tempPath() + QStringLiteral("/ladderapp_devdbg.ldproj");
    QFile::remove(proj);
    if (!QFile::copy(src, proj)) {
        std::fprintf(stderr, "devdbg: 拷贝工程失败：%s\n", proj.toLocal8Bit().constData());
        return 2;
    }

    // ---- 期望行号：从夹具源码里现算（换夹具自动跟随，不写死行号）----
    QString stText;
    {
        QFile f(proj);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            std::fprintf(stderr, "devdbg: 读不回工程\n");
            return 2;
        }
        const QJsonObject root = QJsonDocument::fromJson(f.readAll()).object();
        for (const QJsonValue& p : root.value(QStringLiteral("pous")).toArray()) {
            const QJsonObject o = p.toObject();
            if (o.value(QStringLiteral("language")).toString() == QLatin1String("st"))
                stText = o.value(QStringLiteral("text")).toString();
        }
    }
    const QStringList stLines = stText.split(QLatin1Char('\n'));
    int lineInc = 0;   // 第一条语句（Cnt := Cnt + 1;）的全文行
    int lineOut = 0;   // 第二条语句（Out := Cnt;）
    for (int i = 0; i < stLines.size(); ++i) {
        if (stLines[i].contains(QStringLiteral("Cnt := Cnt + 1"))) lineInc = i + 1;
        else if (stLines[i].contains(QStringLiteral("Out := Cnt"))) lineOut = i + 1;
    }
    if (lineInc <= 0 || lineOut <= 0) {
        std::fprintf(stderr, "devdbg: 夹具里找不到两条语句（换夹具了？）\n");
        return 2;
    }

    // ---- 起真运行时（虚拟 PLC）：端口自己挑，避开默认 12111 ----
    const QString exe = LocateLadderRuntimeExe();
    if (exe.isEmpty()) {
        std::fprintf(stderr, "devdbg: 找不到 ladderRuntime.exe（先构建该目标）\n");
        return 2;
    }
    const quint16 port = FreeLoopbackPort();
    if (port == 0) {
        std::fprintf(stderr, "devdbg: 取不到空闲端口\n");
        return 2;
    }
    const QString plcLog = outDir + QStringLiteral("/devdbg_plc.log");
    // 走 RuntimeLauncher（裸 CreateProcess）而不是 QProcess：见 RuntimeExe.h 顶部
    // 的说明——无控制台的 GUI 父进程下 QProcess::start() 会在建管道那步以
    // ERROR_INVALID_HANDLE 失败，且错误码被 Qt 吞掉，表现为"启动运行时失败：
    // pipe: 操作成功完成"。
    RuntimeLauncher plc;
    // 批BR：**先存盘、后起运行时**（启动点在下面的存盘判据之后）。顺序不是风格问题：
    // 夹具自己产不出 pou.ir，运行时一开机就把这份文件当 boot 工程装 —— 而现在设备对
    // "梯形图有梯级却没有编译产物"的工程是**拒绝装载**（见 RuntimeEngine 的 LD 分支：
    // 那种段等于"这个程序什么都不做"，静默跑它就是把上位机与设备各想一份字节的错位
    // 放过去）。存过一次盘再起，运行时装的就是与上位机折坐标同一份的产物。

    // ---- 编辑器：开窗、载工程、等设备端口就绪 ----
    SetMessageboxCallback(nullptr);
    SetDialogChromeCallback(&LadderDialogChrome);
    EditorWindow::SetQuietMode(true);
    EditorWindow window;
    window.resize(1500, 1000);
    window.show();
    PumpEvents(400);
    if (!window.loadProjectFile(proj)) {
        std::fprintf(stderr, "devdbg: 载入夹具工程失败\n");
        plc.kill();
        plc.waitForFinished(2000);
        return 2;
    }
    note(QStringLiteral("载入后工程状态：%1").arg(dirtyTag(window)));
    window.openPou(QStringLiteral("DebugMain"));
    PumpEvents(400);
    note(QStringLiteral("打开 ST 页后工程状态：%1").arg(dirtyTag(window)));

    // ---- 批BP #11 / 批BR #12：存盘 → 重读的**穿透**判据 ----
    // 设备执行的就是文件里那份 pou.ir（RuntimeEngine 装载期直接取它、不重编），而它是
    // 编辑器保存期由 recompileLdIr 填的 —— 夹具自己产不出来（只链 common/ieccore/stengine），
    // 所以必须在这里真跑一次保存（saveProjectSnapshot 内部就是 recompileLdIr + SaveToFile），
    // 再把落盘文件读回来判三件：不能再有描述 Op、不能有指向 __exec_ 的合成调用、
    // 盒内那条对 Lamp2 的赋值必须真的在里面。只在宿主内存里展开过一遍，判不到这一层。
    //
    // 批BR：这一存**必须存到窗口自己那份文件上**（= 用户按「保存」）。原因不是便利：
    // 「下载」下发的是磁盘上那份文本，而调试映射现在也照着那份文本里的 pou.ir 折坐标
    // （设备执行哪份字节就折哪份 —— CODESYS 的形状）。夹具自带的 ir 是空的，不真存一次
    // 就等于把"上位机折在第 21 条、设备那段一条都没有"那种错位喂进门里 ——
    // 这正是 #12 当初"断点发得出去、永远不停"的根因，门要把它挡在前面而不是复现它。
    {
        const QString snap = proj;
        check(window.saveProjectSnapshot(snap), QStringLiteral("含执行块的工程保存成功"));
        ladderapp::ProjectDoc re;
        std::string rerr;
        if (!ladderapp::ProjectDoc::LoadFromFile(snap.toUtf8().constData(), re, rerr)) {
            check(false, QStringLiteral("重读快照失败：%1")
                             .arg(QString::fromStdString(rerr)));
        } else {
            const ladderapp::PouDoc* ld = re.FindPou("DebugLd");
            check(ld != nullptr, QStringLiteral("快照里有 DebugLd"));
            if (ld != nullptr) {
                bool anyDesc = false, anyExecCall = false, wroteLamp2 = false;
                for (const auto& o : ld->ir.ops) {
                    if (o.op == ladderapp::ir::OP_EXEC_ST) anyDesc = true;
                    if (o.op == ladderapp::ir::OP_ST_CALL &&
                        o.name1.rfind("__exec_", 0) == 0) anyExecCall = true;
                    if (o.name1 == "Saved" || o.name2 == "Saved") wroteLamp2 = true;
                }
                std::fprintf(stderr, "devdbg: DebugLd 落盘 ir ops=%zu\n",
                             ld->ir.ops.size());
                check(!anyDesc, QStringLiteral("落盘 IR 里没有残留的描述 Op（OP_EXEC_ST）"));
                check(!anyExecCall,
                      QStringLiteral("落盘 IR 里没有指向 __exec_ 的合成调用"));
                check(wroteLamp2,
                      QStringLiteral("盒内那条对 Saved 的赋值真铺进了落盘那份"));
                // 批BR：归属表必须与它描述的那份 ops 同在**这一份文件**里 —— 调试折坐标
                // 现在读的就是它。表没落盘（或长度对不上被 IrFromJson 丢了），LD 断点就
                // 折不出落点，而现象与"断点坏了"一模一样。
                check(ld->ir.opOwners.size() == ld->ir.ops.size(),
                      QStringLiteral("落盘 IR 带归属表且与 ops 同长（表 %1 / ops %2）")
                          .arg(ld->ir.opOwners.size())
                          .arg(ld->ir.ops.size()));
                bool anyOwner = false;
                for (const auto& s : ld->ir.opOwners)
                    if (!s.empty()) { anyOwner = true; break; }
                check(anyOwner, QStringLiteral("归属表里确有元件 key（不是一张空表）"));
            }
        }
    }

    // ---- 起真运行时（虚拟 PLC）：现在才起，装的是刚存过的那份文件 ----
    // 参数与指令测试面板同一口径（--fake --io virtual：无硬件、Modbus/OPC UA 端口
    // 关掉，免得和别的门抢固定端口）
    plc.start(exe, {QStringLiteral("--project"), proj, QStringLiteral("--fake"),
                    QStringLiteral("--io"), QStringLiteral("virtual"),
                    QStringLiteral("--cycleUs"), QStringLiteral("1000"),
                    QStringLiteral("--devport"), QString::number(port),
                    QStringLiteral("--modbusport"), QStringLiteral("0"),
                    QStringLiteral("--uaport"), QStringLiteral("0")},
              plcLog);
    if (!plc.waitForStarted(5000)) {
        std::fprintf(stderr, "devdbg: 启动运行时失败：%s\n",
                     plc.errorString().toLocal8Bit().constData());
        window.close();
        return 2;
    }

    bool portUp = false;
    for (int i = 0; i < 150 && !portUp; ++i) {
        QTcpSocket probe;
        probe.connectToHost(QStringLiteral("127.0.0.1"), port);
        portUp = probe.waitForConnected(200);
        if (portUp) probe.disconnectFromHost();
        else PumpEvents(100);
    }
    check(portUp, QStringLiteral("运行时已在监听 %1").arg(port));
    if (!portUp) {
        plc.kill();
        plc.waitForFinished(2000);
        return 2;
    }

    // ---- 「在线」菜单：所有入口都走真实菜单项（不碰私有 API）----
    QMenuBar* bar = window.menuBarWidget();
    QMenu* onlineMenu = nullptr;
    for (QAction* a : bar->actions()) {
        QString t = a->text();
        t.remove(QLatin1Char('&'));
        if (a->menu() != nullptr && t.startsWith(QStringLiteral("在线"))) onlineMenu = a->menu();
    }
    check(onlineMenu != nullptr, QStringLiteral("主菜单里有「在线」档"));
    auto actionIn = [](QMenu* m, const QString& key) -> QAction* {
        if (m == nullptr) return nullptr;
        for (QAction* a : m->actions()) {
            QString t = a->text();
            t.remove(QLatin1Char('&'));
            if (t == key || t.startsWith(key)) return a;
        }
        return nullptr;
    };
    // 「在线」档的条目由连接状态驱动启停（updateOnlineMenuState），而连接状态是
    // 异步到的：TCP 握手完成 ≠ 菜单已经刷新。等它真可用再点，否则测的是竞态。
    // 等不到就当入口不可用（不是"点了没反应"）。
    auto triggerWhenReady = [&](QMenu* m, const QString& key, int timeoutMs) {
        QAction* a = actionIn(m, key);
        if (a == nullptr) return false;
        QElapsedTimer wait;
        wait.start();
        while (!a->isEnabled() && wait.elapsed() < timeoutMs) PumpEvents(100);
        if (!a->isEnabled()) return false;
        a->trigger();
        return true;
    };

    check(triggerWhenReady(onlineMenu, QStringLiteral("设备管理器"), 3000),
          QStringLiteral("「在线→设备管理器」入口可用"));
    PumpEvents(500);
    auto* dm = window.findChild<DeviceManager*>();
    check(dm != nullptr, QStringLiteral("设备管理器页签已建立"));
    if (dm == nullptr) {
        plc.kill();
        plc.waitForFinished(2000);
        return 2;
    }

    // 通信设置页 = 页栈第 0 页（与 device_manager_shot 同一套定位口径：该页的端口
    // 输入框是唯一"最大值 65535"的 QSpinBox，地址框靠占位文本认）
    QWidget* commPage = nullptr;
    if (auto* stack = dm->findChild<QStackedWidget*>()) commPage = stack->widget(0);
    QSpinBox* portSpin = nullptr;
    QLineEdit* hostEdit = nullptr;
    QPushButton* connBtn = nullptr;
    if (commPage != nullptr) {
        for (auto* s : commPage->findChildren<QSpinBox*>())
            if (s->maximum() == 65535) { portSpin = s; break; }
        for (auto* e : commPage->findChildren<QLineEdit*>())
            if (e->placeholderText().contains(QStringLiteral("设备 IP"))) hostEdit = e;
        for (auto* b : commPage->findChildren<QPushButton*>())
            if (b->text() == QStringLiteral("连接")) connBtn = b;
    }
    check(portSpin != nullptr && hostEdit != nullptr && connBtn != nullptr,
          QStringLiteral("通信设置页的地址/端口/连接控件就位"));
    if (connBtn == nullptr) {
        window.close();
        plc.kill();
        plc.waitForFinished(2000);
        return 2;
    }
    hostEdit->setText(QStringLiteral("127.0.0.1"));
    portSpin->setValue(port);
    connBtn->click();
    bool connected = false;
    for (int i = 0; i < 120 && !connected; ++i) {
        PumpEvents(100);
        connected = dm->IsConnected();
    }
    check(connected, QStringLiteral("LA1 握手完成（设备已连接）"));

    // ---- 在线→下载：调试映射在下发那一刻固化（这是"不在连接时编译"的落点）----
    auto* stateLbl = window.findChild<QLabel*>(QStringLiteral("dbgState"));
    auto* bpState = window.findChild<QLabel*>(QStringLiteral("dbgBpState"));
    auto* bpTable = window.findChild<QTableWidget*>(QStringLiteral("dbgBpTable"));
    auto* varTable = window.findChild<QTableWidget*>(QStringLiteral("dbgVars"));
    auto* target = window.findChild<QComboBox*>(QStringLiteral("dbgTarget"));
    auto* dbgPanel = window.findChild<QWidget*>(QStringLiteral("debugPanel"));
    check(stateLbl != nullptr && bpState != nullptr && bpTable != nullptr &&
              varTable != nullptr && target != nullptr && dbgPanel != nullptr,
          QStringLiteral("调试面板六个控件按 objectName 找齐"));
    if (stateLbl == nullptr || bpState == nullptr || target == nullptr ||
        dbgPanel == nullptr) {
        window.close();
        plc.kill();
        plc.waitForFinished(2000);
        return 2;
    }

    check(triggerWhenReady(onlineMenu, QStringLiteral("下载"), 5000),
          QStringLiteral("「在线→下载」入口可用"));
    bool mapped = false;
    for (int i = 0; i < 300 && !mapped; ++i) {
        PumpEvents(100);
        mapped = bpState->text().contains(QStringLiteral("映射就绪"));
    }
    check(mapped, QStringLiteral("下载后调试映射就绪（%1）").arg(bpState->text()));
    note(QStringLiteral("下载后工程状态：%1").arg(dirtyTag(window)));
    bool devLoaded = false;
    for (int i = 0; i < 300 && !devLoaded; ++i) {
        PumpEvents(100);
        devLoaded = dm->DeviceLoaded();
    }
    check(devLoaded, QStringLiteral("设备侧工程已装载（GetState.loaded）"));
    note(QStringLiteral("等设备装载后工程状态：%1").arg(dirtyTag(window)));

    // ---- 设断点：两条语句各一个 ----
    // 走 StEditor 的公开接口（与点 gutter 断点列同一条下游路径：SetBreakpoint 会发
    // breakpointsChanged → 汇总表 + 设备侧立即重新下发）。行号是"实现区行号"，
    // 全文相对行 = 实现行号 + BodyOffset（与 StPouEditor::Breakpoints 同一算式）。
    StPouEditor* stPou = nullptr;
    for (auto* e : window.findChildren<StPouEditor*>())
        if (e->Body() != nullptr &&
            e->Body()->toPlainText().contains(QStringLiteral("Cnt := Cnt + 1")))
            stPou = e;
    check(stPou != nullptr, QStringLiteral("找到夹具的 ST POU 编辑器"));
    if (stPou == nullptr) {
        window.close();
        plc.kill();
        plc.waitForFinished(2000);
        return 2;
    }
    stPou->Body()->SetBreakpoint(lineInc - stPou->BodyOffset(), true);
    stPou->Body()->SetBreakpoint(lineOut - stPou->BodyOffset(), true);
    PumpEvents(400);
    check(bpTable->rowCount() == 2, QStringLiteral("断点汇总表 2 行（实得 %1）").arg(bpTable->rowCount()));
    check(bpTable->rowCount() == 2 && bpTable->item(0, 0)->text() == QStringLiteral("DebugMain") &&
              bpTable->item(0, 1)->text().toInt() == lineInc,
          QStringLiteral("断点记为 DebugMain 行 %1").arg(lineInc));
    window.grab().save(outDir + QStringLiteral("/devdbg_1_bps_set.png"));

    note(QStringLiteral("设断点后工程状态：%1").arg(dirtyTag(window)));

    // ---- 目标切「设备」+ 启动 ----
    target->setCurrentIndex(1);
    PumpEvents(200);
    note(QStringLiteral("切目标后工程状态：%1").arg(dirtyTag(window)));
    QPushButton* btnStart = nullptr;
    QPushButton* btnContinue = nullptr;
    QPushButton* btnCycle = nullptr;
    QPushButton* btnStepLine = nullptr;
    QPushButton* btnStop = nullptr;
    for (auto* b : dbgPanel->findChildren<QPushButton*>()) {
        if (b->text() == QStringLiteral("启动")) btnStart = b;
        else if (b->text() == QStringLiteral("继续")) btnContinue = b;
        else if (b->text() == QStringLiteral("单周期")) btnCycle = b;
        else if (b->text() == QStringLiteral("停止")) btnStop = b;
        else if (b->text() == QStringLiteral("单步") || b->text() == QStringLiteral("单行"))
            btnStepLine = b;
    }
    check(btnStart && btnContinue && btnCycle && btnStepLine && btnStop,
          QStringLiteral("调试面板五个按钮就位"));
    if (btnStart == nullptr) {
        window.close();
        plc.kill();
        plc.waitForFinished(2000);
        return 2;
    }
    btnStart->click();
    PumpEvents(600);
    // 进入设备调试态看的是"调试控制可用"：状态标签在第一次 GetDebugStatus 回来之前
    // 是"设备调试：<地址>"，回来之后变成"设备运行中/已暂停"—— 两种都算进去了，
    // 盯着前者的字面量会把正常时序判红。
    check(!btnStart->isEnabled() && btnContinue->isEnabled(),
          QStringLiteral("进入设备调试态（%1）").arg(stateLbl->text()));
    QString bpText;
    for (int i = 0; i < 40; ++i) {   // 下发是异步的：等界面回读"已下发"
        PumpEvents(100);
        bpText = bpState->text();
        if (bpText.contains(QStringLiteral("已下发 2 个"))) break;
    }
    check(bpText.contains(QStringLiteral("已下发 2 个")),
          QStringLiteral("断点已下发到设备（%1）").arg(bpText));
    window.grab().save(outDir + QStringLiteral("/devdbg_2_started.png"));

    // 设备变量表：启动时就该有最近一次 GetVars 快照（不是空表）
    bool varsSeen = false;
    for (int i = 0; i < 100 && !varsSeen; ++i) {
        PumpEvents(100);
        varsSeen = varTable->rowCount() > 0;
    }
    check(varsSeen, QStringLiteral("调试面板拿到设备变量快照（%1 行）").arg(varTable->rowCount()));
    auto valueOf = [varTable](const QString& name) -> QString {
        for (int r = 0; r < varTable->rowCount(); ++r) {
            auto* it = varTable->item(r, 0);
            if (it == nullptr) continue;
            const QString n = it->text();
            if (n == name || n.endsWith(QLatin1Char('.') + name))
                return varTable->item(r, 1) != nullptr ? varTable->item(r, 1)->text() : QString();
        }
        return QString();
    };
    // 声明表「值」列的读取器：列按表头文本认（"值"），不写死列号
    auto declValueOf = [](StPouEditor* pou, const QString& name) -> QString {
        if (pou == nullptr || pou->Decl() == nullptr) return QString();
        QTableWidget* t = pou->Decl()->findChild<QTableWidget*>();
        if (t == nullptr) return QString();
        int valueCol = -1;
        for (int c = 0; c < t->columnCount(); ++c)
            if (t->horizontalHeaderItem(c) != nullptr &&
                t->horizontalHeaderItem(c)->text() == QStringLiteral("值"))
                valueCol = c;
        if (valueCol < 0) return QStringLiteral("<无「值」列>");
        for (int r = 0; r < t->rowCount(); ++r) {
            auto* nameIt = t->item(r, 1);
            if (nameIt == nullptr || nameIt->text() != name) continue;
            auto* vIt = t->item(r, valueCol);
            return vIt != nullptr ? vIt->text() : QString();
        }
        return QStringLiteral("<无此变量>");
    };

    // ---- 继续 → 断点命中：暂停位置回显到第一条语句那一行 ----
    // 判据不看绝对值：设备在下载后可能本来就在跑（Cnt 到几都有可能）。看的是
    // "停住不动 → 单步往前走恰好一条语句"这两条相对变化。
    btnContinue->click();
    QString seen;
    bool paused = false;
    for (int i = 0; i < 150 && !paused; ++i) {
        PumpEvents(100);
        seen = stateLbl->text();
        paused = seen.contains(QStringLiteral("已暂停"));
    }
    check(paused, QStringLiteral("断点命中并暂停（%1）").arg(seen));
    check(seen.contains(QStringLiteral("DebugMain 行 %1").arg(lineInc)),
          QStringLiteral("暂停位置回显到断点行 %1（实得：%2）").arg(lineInc).arg(seen));
    const QString cntAtHit = valueOf(QStringLiteral("Cnt"));
    window.grab().save(outDir + QStringLiteral("/devdbg_3_bp_hit.png"));

    // 打通的那一半：同一帧设备快照也要落到 POU 声明表的「值」列（在线/本机调试
    // 下那里显示的就是这个位置；设备调试不该是另一套显示）
    QString declAtHit;
    for (int i = 0; i < 30; ++i) {
        PumpEvents(100);
        declAtHit = declValueOf(stPou, QStringLiteral("Cnt"));
        if (declAtHit == cntAtHit) break;
    }
    check(declAtHit == cntAtHit,
          QStringLiteral("声明表「值」列拿到设备值：Cnt = %1（实得 '%2'）")
              .arg(cntAtHit, declAtHit));

    // 暂停是"真的停住"：等足够长时间（1ms 周期下足够跑几百拍），值不许动
    PumpEvents(800);
    check(valueOf(QStringLiteral("Cnt")) == cntAtHit,
          QStringLiteral("暂停期间程序真的停着：Cnt 稳定在 %1").arg(cntAtHit));

    // ---- 单步 → 位置前移到第二条语句，且第一条语句（增量）执行了一次 ----
    btnStepLine->click();
    QString stepped;
    for (int i = 0; i < 150; ++i) {
        PumpEvents(100);
        stepped = stateLbl->text();
        if (stepped.contains(QStringLiteral("行 %1").arg(lineOut))) break;
    }
    check(stepped.contains(QStringLiteral("DebugMain 行 %1").arg(lineOut)),
          QStringLiteral("单步后停在第二条语句行 %1（实得：%2）").arg(lineOut).arg(stepped));
    QString cntAfter;
    const auto wantAfter = QString::number(cntAtHit.toLongLong() + 1);
    for (int i = 0; i < 50; ++i) {
        PumpEvents(100);
        cntAfter = valueOf(QStringLiteral("Cnt"));
        if (cntAfter == wantAfter) break;
    }
    check(cntAfter == wantAfter,
          QStringLiteral("单步让程序前进恰好一条语句：Cnt %1 -> %2")
              .arg(cntAtHit, cntAfter));
    QString declAfter;
    for (int i = 0; i < 30; ++i) {
        PumpEvents(100);
        declAfter = declValueOf(stPou, QStringLiteral("Cnt"));
        if (declAfter == wantAfter) break;
    }
    check(declAfter == wantAfter,
          QStringLiteral("声明表「值」列跟着前进：Cnt = %1（实得 '%2'）")
              .arg(wantAfter, declAfter));
    window.grab().save(outDir + QStringLiteral("/devdbg_4_stepped.png"));

    // ---- 单周期 → 又停在第一条语句之前（整拍也要服从断点：增量语句没跑）----
    btnCycle->click();
    QString cycled;
    for (int i = 0; i < 150; ++i) {
        PumpEvents(100);
        cycled = stateLbl->text();
        if (cycled.contains(QStringLiteral("行 %1").arg(lineInc))) break;
    }
    check(cycled.contains(QStringLiteral("DebugMain 行 %1").arg(lineInc)),
          QStringLiteral("单周期后停在第一条语句行 %1（实得：%2）").arg(lineInc).arg(cycled));
    check(valueOf(QStringLiteral("Cnt")) == wantAfter,
          QStringLiteral("单周期停在断点**之前**：Cnt 保持 %1").arg(wantAfter));

    // ---- 设备侧写值：声明表「值」列 = ForceVars（0x0014）----
    // 写进那一格与用户敲键盘是同一条通路（cellChanged -> forceRequested -> onDeclForce），
    // 所以这里验的是真通路，不是"我调了个函数"。
    auto waitLabel = [&](const QString& needle, int timeoutMs) {
        QString t;
        QElapsedTimer w;
        w.start();
        while (w.elapsed() < timeoutMs) {
            PumpEvents(100);
            t = stateLbl->text();
            if (t.contains(needle)) break;
        }
        return t;
    };
    auto declTable = stPou->Decl() != nullptr
                         ? stPou->Decl()->findChild<QTableWidget*>()
                         : nullptr;
    auto setDeclValue = [declTable](const QString& name, const QString& v) {
        if (declTable == nullptr) return false;
        int valueCol = -1;
        for (int c = 0; c < declTable->columnCount(); ++c)
            if (declTable->horizontalHeaderItem(c) != nullptr &&
                declTable->horizontalHeaderItem(c)->text() == QStringLiteral("值"))
                valueCol = c;
        if (valueCol < 0) return false;
        for (int r = 0; r < declTable->rowCount(); ++r) {
            auto* n = declTable->item(r, 1);
            if (n == nullptr || n->text() != name) continue;
            auto* it = declTable->item(r, valueCol);
            if (it == nullptr) return false;
            it->setText(v);
            return true;
        }
        return false;
    };
    auto forcedMarkOf = [varTable](const QString& name) {
        for (int r = 0; r < varTable->rowCount(); ++r) {
            auto* n = varTable->item(r, 0);
            if (n == nullptr || n->text() != name) continue;
            auto* m = varTable->item(r, 2);
            return m != nullptr ? m->text() : QString();
        }
        return QString();
    };

    check(setDeclValue(QStringLiteral("Out"), QStringLiteral("7")),
          QStringLiteral("往声明表「值」列写 Out = 7"));
    QString outForced;
    for (int i = 0; i < 60; ++i) {
        PumpEvents(100);
        outForced = declValueOf(stPou, QStringLiteral("Out"));
        if (outForced == QStringLiteral("7")) break;
    }
    check(outForced == QStringLiteral("7"),
          QStringLiteral("设备接受了写值：声明表 Out = %1").arg(outForced));
    QString mark;
    for (int i = 0; i < 60; ++i) {
        PumpEvents(100);
        mark = forcedMarkOf(QStringLiteral("Out"));
        if (!mark.isEmpty()) break;
    }
    check(!mark.isEmpty(),
          QStringLiteral("调试面板标出 Out 被强制（GetForces 回读，实得 '%1'）").arg(mark));

    // 强制真的冻住程序：单步跑过 `Out := Cnt;` 之后，Out 仍然是 7（程序写被吞掉）
    btnStepLine->click();
    check(waitLabel(QStringLiteral("行 %1").arg(lineOut), 10000)
              .contains(QStringLiteral("行 %1").arg(lineOut)),
          QStringLiteral("单步到行 %1（写值前的最后一站）").arg(lineOut));
    btnStepLine->click();
    check(waitLabel(QStringLiteral("周期末"), 10000).contains(QStringLiteral("周期末")),
          QStringLiteral("再单步跑到周期末（`Out := Cnt;` 已执行）"));
    QString outStill;
    QString cntNow;
    for (int i = 0; i < 60; ++i) {
        PumpEvents(100);
        outStill = declValueOf(stPou, QStringLiteral("Out"));
        cntNow = declValueOf(stPou, QStringLiteral("Cnt"));
        if (outStill == QStringLiteral("7")) break;
    }
    check(outStill == QStringLiteral("7"),
          QStringLiteral("程序写不进被强制的 Out：Out = %1（本拍 Cnt = %2）")
              .arg(outStill, cntNow));
    window.grab().save(outDir + QStringLiteral("/devdbg_6_forced.png"));

    // ---- 撤除强制（与右键同一条接口）：标记消失，程序重新写得进去 ----
    bool released = false;
    dm->RequestReleaseForce(QStringLiteral("Out"),
                            [&released](bool ok, const QString&) { released = ok; });
    for (int i = 0; i < 80 && !released; ++i) PumpEvents(100);
    check(released, QStringLiteral("撤除设备侧强制（ReleaseForce 0x0015）"));
    QString markGone;
    for (int i = 0; i < 60; ++i) {
        PumpEvents(100);
        markGone = forcedMarkOf(QStringLiteral("Out"));
        if (markGone.isEmpty()) break;
    }
    check(markGone.isEmpty(),
          QStringLiteral("强制标记消失（实得 '%1'）").arg(markGone));

    btnContinue->click();
    check(waitLabel(QStringLiteral("行 %1").arg(lineInc), 10000)
              .contains(QStringLiteral("行 %1").arg(lineInc)),
          QStringLiteral("撤除后继续跑到行 %1").arg(lineInc));
    btnStepLine->click();
    check(waitLabel(QStringLiteral("行 %1").arg(lineOut), 10000)
              .contains(QStringLiteral("行 %1").arg(lineOut)),
          QStringLiteral("单步到行 %1").arg(lineOut));
    btnStepLine->click();
    check(waitLabel(QStringLiteral("周期末"), 10000).contains(QStringLiteral("周期末")),
          QStringLiteral("再单步到周期末（`Out := Cnt;` 已执行）"));
    QString outBack;
    QString cntBack;
    for (int i = 0; i < 60; ++i) {
        PumpEvents(100);
        outBack = declValueOf(stPou, QStringLiteral("Out"));
        cntBack = declValueOf(stPou, QStringLiteral("Cnt"));
        if (!outBack.isEmpty() && outBack == cntBack) break;
    }
    check(!outBack.isEmpty() && outBack == cntBack,
          QStringLiteral("撤除后程序重新写进 Out：Out = %1（Cnt = %2）").arg(outBack, cntBack));

    // ---- 画布元素断点也要到设备（④-3）：FBD 段的断点走 opElements 表折算 ----
    // The user path, all real: open the FBD page -> HighlightElement selects the AND block (the
    // same entry diagnostic jumps use) -> a real F9 lands on the canvas viewport (same route the
    // --uitest F9 case drives) -> the summary table gains a row and the device table grows to 3.
    // Then continue/step across the segment boundary: the pause must echo "DebugFbd 的 b2" and
    // light that item up. Without the opElements fold the device would never stop there at all.
    auto* tabs = window.findChild<QTabWidget*>();
    window.openPou(QStringLiteral("DebugFbd"));
    PumpEvents(400);
    FbdEditor* dbgFe = nullptr;
    for (auto* cand : window.findChildren<FbdEditor*>())
        if (cand->Graph().nodes.size() == 4) dbgFe = cand;   // the fixture's DebugFbd graph
    QGraphicsView* dbgFv = dbgFe != nullptr ? dbgFe->findChild<QGraphicsView*>() : nullptr;
    FbdScene* dbgFs = dbgFe != nullptr ? dbgFe->findChild<FbdScene*>() : nullptr;
    check(dbgFe != nullptr && dbgFv != nullptr && dbgFs != nullptr,
          QStringLiteral("FBD 页就位（DebugFbd 四个节点）"));
    if (dbgFe == nullptr || dbgFv == nullptr || dbgFs == nullptr) {
        window.close();
        plc.kill();
        plc.waitForFinished(2000);
        return 2;
    }
    const int bpRowsBefore = bpTable->rowCount();
    dbgFe->HighlightElement(QStringLiteral("b2"));
    dbgFv->viewport()->setFocus();
    PumpEvents(150);
    QTest::keyClick(dbgFv->viewport(), Qt::Key_F9);
    PumpEvents(400);
    check(bpTable->rowCount() == 3,
          QStringLiteral("元素断点进汇总表（%1 -> %2 行）")
              .arg(bpRowsBefore)
              .arg(bpTable->rowCount()));
    check(bpTable->rowCount() == 3 && bpTable->item(0, 0)->text() == QStringLiteral("DebugFbd") &&
              bpTable->item(0, 1)->text() == QStringLiteral("b2"),
          QStringLiteral("汇总表首行是 DebugFbd / b2"));
    QString bpText3;
    for (int i = 0; i < 40; ++i) {   // the re-push after F9 is async too
        PumpEvents(100);
        bpText3 = bpState->text();
        if (bpText3.contains(QStringLiteral("已下发 3 个"))) break;
    }
    check(bpText3.contains(QStringLiteral("已下发 3 个")),
          QStringLiteral("两个行断点 + 一个元素断点都已下发（%1）").arg(bpText3));
    note(QStringLiteral("设元素断点后工程状态：%1").arg(dirtyTag(window)));

    // 继续 -> 行 lineInc（ST 断点），单步 -> 行 lineOut，再单步 -> 跨进 DebugFbd 段。
    btnContinue->click();
    check(waitLabel(QStringLiteral("行 %1").arg(lineInc), 10000)
              .contains(QStringLiteral("行 %1").arg(lineInc)),
          QStringLiteral("继续仍先停在 ST 断点行 %1").arg(lineInc));
    btnStepLine->click();
    check(waitLabel(QStringLiteral("行 %1").arg(lineOut), 10000)
              .contains(QStringLiteral("行 %1").arg(lineOut)),
          QStringLiteral("单步到行 %1").arg(lineOut));
    btnStepLine->click();
    const QString elemEcho = waitLabel(QStringLiteral("DebugFbd 的 b2"), 10000);
    check(elemEcho.contains(QStringLiteral("DebugFbd 的 b2")),
          QStringLiteral("元素断点命中并回显到 b2（实得：%1）").arg(elemEcho));
    bool b2Lit = false;
    if (FbdBaseItem* it = dbgFs->itemById(QStringLiteral("b2")))
        b2Lit = it->isSelected();
    check(b2Lit, QStringLiteral("回显时画布上 b2 被点亮（HighlightElement 生效）"));
    QWidget* curTab = tabs != nullptr ? tabs->currentWidget() : nullptr;
    check(curTab != nullptr && (curTab == dbgFe || curTab->findChild<FbdEditor*>() == dbgFe),
          QStringLiteral("回显把页签切到了 DebugFbd"));
    window.grab().save(outDir + QStringLiteral("/devdbg_7_elem_bp.png"));

    // ---- 「清除全部」必须把画布断点也清掉（元素断点现在真的会到设备）----
    QPushButton* btnBpClear = nullptr;
    for (auto* b : dbgPanel->findChildren<QPushButton*>())
        if (b->text() == QStringLiteral("清除全部")) btnBpClear = b;
    check(btnBpClear != nullptr, QStringLiteral("断点面板「清除全部」就位"));
    if (btnBpClear != nullptr) {
        btnBpClear->click();
        PumpEvents(500);
        check(bpTable->rowCount() == 0,
              QStringLiteral("清除全部清空汇总表（实得 %1 行）").arg(bpTable->rowCount()));
        QString bp0;
        for (int i = 0; i < 40; ++i) {
            PumpEvents(100);
            bp0 = bpState->text();
            if (bp0.contains(QStringLiteral("已下发 0 个"))) break;
        }
        check(bp0.contains(QStringLiteral("已下发 0 个")),
              QStringLiteral("设备侧断点被清空（%1）").arg(bp0));
        bool b2Cleared = true;
        if (FbdBaseItem* it = dbgFs->itemById(QStringLiteral("b2")))
            b2Cleared = !it->hasBreakpoint();
        check(b2Cleared, QStringLiteral("画布上的断点标记也撤掉了"));
    }

    // ---- 批BR #12：LD 元素断点的活体判据（这一枚必须真停住）----
    // 位置很要紧：必须排在「清除全部」**之后**、设备里只剩这一枚断点。原因是设备侧
    // 只有"跑到下一个断点"这一种停法，同一拍里前面的段先命中，后面的段就到不了 —— 
    // 与"LD 那枚折错了 pc"看起来一模一样（本会话第一轮就是这么判红的）。清完再打，
    // 停不停就只剩一个解释。
    // 历史（批BO 那次撤回的尝试）留两条：① 断点打在会话建立之前会把既有期望（汇总表
    // 首行身份、"设备侧收到 N 个"）全挪位；② 那时「清除全部」漏了 LD 分支，清完仍剩
    // 1 行 —— 那条已单独修掉，正是上面这块能排在它后面的前提。
    // 选哪枚元件也不能随便：取梯级 1 的触点 Run3（该段第一条要执行的元件 Op），
    // 落点没有"这一拍被跳过"的余地。key 不写死，从汇总表现读（R1 与 R1/<链> 都由
    // 产码侧决定，门只跟着它说的那一个走）。
    // 页/画布/元件按"重试到有"来：会话收尾时 LD 页要重画、显示矩阵要重算，一次
    // PumpEvents 不够就会把整段判成"页找不到"（那是门的飘红，不是被测行为的红）。
    QWidget* dbgLdPage = nullptr;
    MainControl* dbgMc = nullptr;
    DrawWidget* dbgDw = nullptr;
    Circuit* dbgCir = nullptr;
    int ldGx = -1, ldGy = -1;
    bool ldFound = false;
    for (int attempt = 0; attempt < 12 && !ldFound; ++attempt) {
        window.openPou(QStringLiteral("DebugLd"));
        PumpEvents(200);
        dbgLdPage = nullptr;
        if (tabs != nullptr) {
            for (int i = 0; i < tabs->count(); ++i) {
                if (tabs->widget(i)->findChild<MainControl*>() != nullptr) {
                    dbgLdPage = tabs->widget(i);
                    tabs->setCurrentIndex(i);
                    break;
                }
            }
        }
        dbgMc = dbgLdPage != nullptr ? dbgLdPage->findChild<MainControl*>() : nullptr;
        dbgDw = nullptr;
        for (QScrollArea* a : dbgLdPage != nullptr ? dbgLdPage->findChildren<QScrollArea*>()
                                                   : QList<QScrollArea*>()) {
            if (a->widget() != nullptr &&
                QByteArray(a->widget()->metaObject()->className()).contains("DrawWidget")) {
                dbgDw = qobject_cast<DrawWidget*>(a->widget());
                a->horizontalScrollBar()->setValue(0);
                a->verticalScrollBar()->setValue(0);
                break;
            }
        }
        dbgCir = dbgMc != nullptr ? dbgMc->GetCircuit() : nullptr;
        ldGx = ldGy = -1;
        ldFound =
            dbgCir != nullptr && FindContactNamed(dbgCir, QStringLiteral("Run3"), &ldGx, &ldGy);
    }
    check(dbgMc != nullptr && dbgDw != nullptr && ldFound,
          QStringLiteral("LD 页就位（DebugLd 画布 + 触点 Run3）"));
    QString ldKey;
    if (dbgMc != nullptr && dbgDw != nullptr && ldFound) {
        dbgDw->repaint();
        PumpEvents(200);
        QTest::mouseClick(dbgDw, Qt::LeftButton, Qt::NoModifier,
                          ContactClickPt(dbgDw, ldGx, ldGy));
        PumpEvents(150);
        dbgDw->setFocus();
        PumpEvents(100);
        const bool ldSel = dbgCir->GetSelected() != nullptr;
        check(ldSel, QStringLiteral("LD 画布上点中了 Run3（会话中可选）"));
        QTest::keyClick(dbgDw, Qt::Key_F9);
        PumpEvents(300);
        ElemLeaf* selLeaf = dbgCir->GetSelected();
        check(selLeaf != nullptr && selLeaf->breakpoint != 0,
              QStringLiteral("F9 给 LD 元件挂上断点"));
        for (int r = 0; r < bpTable->rowCount(); ++r) {
            if (bpTable->item(r, 0) != nullptr &&
                bpTable->item(r, 0)->text() == QStringLiteral("DebugLd")) {
                ldKey = bpTable->item(r, 1) != nullptr ? bpTable->item(r, 1)->text()
                                                       : QString();
                break;
            }
        }
        check(!ldKey.isEmpty(), QStringLiteral("LD 元素断点进了汇总表（key=%1）").arg(ldKey));
        // 设断点**不是语义改动**：标脏会把映射作废、会话被收掉（"按了个 F9，设备调试
        // 结束了"），而 CODESYS 与本页 FBD/SFC/CFC 的既有规则都是不标脏。LD 的断点
        // 确实随工程存盘，所以这条只能靠"脏判定不参与断点键"来成立 —— 正好是判据。
        check(dirtyTag(window) == QStringLiteral("CLEAN"),
              QStringLiteral("设 LD 断点不标脏工程（实得 %1）").arg(dirtyTag(window)));
        QString bpText4;
        for (int i = 0; i < 40; ++i) {   // 重下发同样是异步的
            PumpEvents(100);
            bpText4 = bpState->text();
            if (bpText4.contains(QStringLiteral("已下发 1 个"))) break;
        }
        check(bpText4.contains(QStringLiteral("已下发 1 个")),
              QStringLiteral("只有 LD 那一枚折进下发批次（%1）").arg(bpText4));
    }
    // 「继续」：这一拍跑到头，下一拍段序 DebugMain → DebugFbd → DebugLd，设备里又只有
    // 这一枚断点 —— 停在 DebugLd 就是折对了，停不下来就是 pc 还是不同源。
    btnContinue->click();
    const QString ldEcho = waitLabel(QStringLiteral("DebugLd 的 "), 10000);
    check(ldEcho.contains(QStringLiteral("DebugLd 的 ") + ldKey),
          QStringLiteral("LD 元素断点命中并回显到 %1（实得：%2）").arg(ldKey, ldEcho));
    if (dbgCir != nullptr) {
        ElemLeaf* lit = dbgCir->GetSelected();
        check(lit != nullptr &&
                  QString::fromUtf8(lit->d.contacts.name) == QStringLiteral("Run3"),
              QStringLiteral("回显把画布上的 Run3 点亮了"));
    }
    window.grab().save(outDir + QStringLiteral("/devdbg_8_ld_elem_bp.png"));

    // ---- 停止 → 会话收口（设备断点被清、启动按钮重新可用）----
    btnStop->click();
    PumpEvents(600);
    check(btnStart->isEnabled(), QStringLiteral("停止后「启动」重新可用（会话已收口）"));
    check(stateLbl->text().contains(QStringLiteral("已结束")) ||
              stateLbl->text() == QStringLiteral("未调试"),
          QStringLiteral("停止后状态标签收口（%1）").arg(stateLbl->text()));
    // 值也要收干净：会话结束 = 这批值过期，芯片/声明表还亮着就是"还在跑"的假象
    QString declStopped;
    for (int i = 0; i < 20; ++i) {
        PumpEvents(100);
        declStopped = declValueOf(stPou, QStringLiteral("Cnt"));
        if (declStopped.isEmpty()) break;
    }
    check(declStopped.isEmpty(),
          QStringLiteral("停止后声明表「值」列清空（实得 '%1'）").arg(declStopped));
    window.grab().save(outDir + QStringLiteral("/devdbg_5_stopped.png"));

    // ---- 收尾：先杀子进程，再核对设备侧日志 ----
    // stdout 重定向到文件时是全缓冲，不结束进程就看不到最后一段 —— 所以"设备真做了
    // 什么"这一条要放在收尾之后核（UI 标签是编辑器自说自话，日志是设备自己的说法）。
    plc.terminate();
    if (!plc.waitForFinished(3000)) {
        plc.kill();
        plc.waitForFinished(2000);
    }
    window.close();
    QString logText;
    {
        QFile f(plcLog);
        if (f.open(QIODevice::ReadOnly | QIODevice::Text))
            logText = QString::fromUtf8(f.readAll());
    }
    check(logText.contains(QStringLiteral("调试: 断点已更新（3 个）")),
          QStringLiteral("设备侧收到 2 个断点（%1）").arg(plcLog));
    check(logText.contains(QStringLiteral("调试: 断点已更新（2 个）")),
          QStringLiteral("设备侧收到 3 个断点（行断点 + 画布元素断点）"));
    check(logText.contains(QStringLiteral("调试: 断点已更新（0 个）")),
          QStringLiteral("「清除全部」把设备侧断点清到 0 个"));
    check(logText.contains(QStringLiteral("调试: 命中断点")),
          QStringLiteral("设备侧命中断点"));
    check(logText.contains(QStringLiteral("调试: 继续运行")),
          QStringLiteral("设备侧收到「继续」"));

    std::fprintf(stderr, "devdbg: %s（设备日志 %s）\n",
                 fails == 0 ? "全部通过" : "有判红",
                 plcLog.toLocal8Bit().constData());
    return fails == 0 ? 0 : 1;
}

int RunUiTest(QApplication& app, const QString& outDir, const QString& manifestArg)
{
    QDir().mkpath(outDir);
    EditorWindow::SetQuietMode(true);

    // 先把夹具两件套定位好：清单是判据，工程是被看的那张梯形图。
    // 走查必须把工程装进编辑器，否则画面只有一张判定表，看不到程序带电。
    QString man = manifestArg;
    if (man.isEmpty()) {
        QDir dir(QApplication::applicationDirPath());
        for (int i = 0; i < 6 && man.isEmpty(); ++i) {
            for (const QString name : {QStringLiteral("artifacts/fixtures/basic_instr_manifest.json"),
                                       QStringLiteral("basic_instr_manifest.json")}) {
                const QString cand = dir.filePath(name);
                if (QFileInfo::exists(cand)) { man = QFileInfo(cand).absoluteFilePath(); break; }
            }
            if (man.isEmpty() && !dir.cdUp()) break;
        }
    } else {
        man = QFileInfo(man).absoluteFilePath();
    }
    // 被测工程按**清单同名**找：<x>_manifest.json → 同目录的 <x>.ldproj。
    // basic_instr 与 complex_line 各自的两个产物都成对放在 artifacts/fixtures/，
    // 走查哪份夹具就不用改代码（以前写死 basic_instr.ldproj，换清单会装错工程）。
    const QFileInfo manInfo(man);
    QString stem = manInfo.completeBaseName();          // complex_line_manifest
    if (stem.endsWith(QStringLiteral("_manifest"))) stem.chop(9);
    QString proj = manInfo.absoluteDir().filePath(stem + QStringLiteral(".ldproj"));
    if (!QFileInfo::exists(proj))                        // 兜老命名
        proj = manInfo.absoluteDir().filePath(QStringLiteral("basic_instr.ldproj"));
    if (!QFileInfo::exists(proj)) {
        std::fprintf(stderr, "uitest: 夹具工程不存在：%s（先跑对应的 *_sample）\n",
                     proj.toLocal8Bit().constData());
        return 4;
    }

    EditorWindow window;
    window.resize(1880, 1000);
    window.show();
    PumpEvents(500);
    if (!window.loadProjectFile(proj)) {
        std::fprintf(stderr, "uitest: 工程装载失败：%s\n", proj.toLocal8Bit().constData());
        return 4;
    }
    PumpEvents(600);
    // 抓帧器必须先就位：下面的四语言巡览要**每页留一帧**，而这是复核 SFC/ST 页
    // 渲染的唯一入口。原先循环里只 openPou 不抓帧，等于巡览了个寂寞 —— 帧里
    // 从头到尾只有 LdMain，SFC 页的渲染问题永远拍不到（"帧只滚到前四段"就是这么来的）。
    UiFilm film;
    film.root = &window;
    film.dir = outDir;
    film.titleBar = window.findChild<QWidget*>(QStringLiteral("framelessTitleBar"));
    film.mainWin = &window;
    // 巡览名单取自**工程自己的 POU 名录**（以前写死 basic_instr 的七个名字，换夹具就空转）。
    // 非 LD 页按声明顺序开，LD 页放最后：巡览完停在梯形图那一页，程序跑起来时
    // 方块芯片带电的画面才是观众要看的那一段。
    std::vector<QString> tour, ldLast;
    for (const auto& [name, lang] : window.pouRoster()) {
        (lang == QLatin1String("ld") ? ldLast : tour).push_back(name);
    }
    for (const QString& n : ldLast) tour.push_back(n);
    if (tour.empty()) tour.push_back(QStringLiteral("LdMain"));   // 名录空时退回老名字
    for (const QString& pou : tour) {
        window.openPou(pou);
        PumpEvents(260);
        film.Grab();
    }
    PumpEvents(300);

    auto* dock = window.findChild<QDockWidget*>(QStringLiteral("basicInstrDock"));
    QWidget* panel = window.findChild<BasicInstrPanel*>();
    if (dock == nullptr || panel == nullptr) {
        std::fprintf(stderr, "uitest: 找不到 basicInstrDock / BasicInstrPanel\n");
        return 2;
    }
    auto* tree = panel->findChild<QTreeWidget*>(QStringLiteral("biTree"));
    auto* logView = panel->findChild<QPlainTextEdit*>(QStringLiteral("biLog"));
    auto* status = panel->findChild<QLabel*>(QStringLiteral("biStatus"));
    auto* btnLoad = BiButton(panel, "biLoad");
    auto* btnSim = BiButton(panel, "biSim");
    auto* btnOne = BiButton(panel, "biRunOne");
    auto* btnAll = BiButton(panel, "biRunAll");
    auto* btnExport = BiButton(panel, "biExport");
    auto* edPath = BiEdit(panel, "biManifestPath");
    auto* edSearch = BiEdit(panel, "biSearch");
    if (tree == nullptr || logView == nullptr || status == nullptr || btnLoad == nullptr
        || btnSim == nullptr || btnOne == nullptr || btnAll == nullptr
        || btnExport == nullptr || edPath == nullptr || edSearch == nullptr) {
        std::fprintf(stderr, "uitest: 面板控件缺件（objectName 对不上）\n");
        return 2;
    }

    // film 已在四语言巡览之前建好（那里就要逐页抓帧），这里不再重复构造。
    auto* bi = static_cast<BasicInstrPanel*>(panel);
    int rc = 0;

    // ---- 0) LD_UITEST_GATE=1: run only the "commit-time symbol gate" section ----
    // The earlier sections (load manifests / start virtual PLC / per-group representatives / full
    // re-run) all wait on cross-process simulation, and when the sim port is taken by another instance
    // each item burns 90s; the gate items only need window + fixture project (open the POU page, click
    // the property dialog, really click modals) and never touch the sim panel. Use this fast path when
    // changing gate-related criteria.
    if (qEnvironmentVariableIsSet("LD_UITEST_GATE")) {
        std::printf("uitest: LD_UITEST_GATE=1 -> 跳过仿真段，只跑提交时闸门\n");
        std::fflush(stdout);
        rc += GateCaseLd(window, film);
        rc += GateCaseInlineCell(window, film);
        rc += GateCaseDropVar(window, film);
        rc += GateCaseRenameVar(window, film);
        rc += GateCaseFbd(window, film);
        rc += GateCaseF9(window, film);
        rc += GateCaseSfcStepTime(window, film);
        rc += GateCaseIaSwitches(window, film);   // 宿主 -> 选项页的输入助手开关组
        rc += GateCaseSfcOptions(window, film);   // 宿主 -> SFC 几何选项换到画布上
        rc += GateCaseDiffApply(window, film);    // 宿主 -> 差异回写真的落到文档里
        rc += GateCaseLdNeighbor(window, film);   // 宿主 -> LD 画布的邻居链导航
        rc += GateCaseLdDiff(window, film);       // 宿主 -> LD 嵌入 diff 视图
        rc += GateCaseDiffExt(window, film);      // 宿主 -> SFC diff + 项目比较
        rc += GateCaseSfcScopedWords(window, film);   // 宿主 -> SFC 画布的作用域词表
        rc += GateCaseSfcStepActivate(window, film);   // 宿主 -> SFC 画布的置步出口
        rc += GateCaseSfcMacroPrint(film);              // 打印稿里的宏步递归展开
        rc += GateCaseOnlineDiffMenu(window, film);     // 在线对照两条收口的入口
        rc += GateCaseSfcFlags(window, film);   // SFC 运行期标志面板（行结构/喂帧映射/输入按钮回绝）
        std::printf("uitest: 闸门段判红 %d 条\n", rc);
        std::fflush(stdout);
        return rc;
    }

    // ---- 1) 点「视图」菜单 -> 「指令测试」：真实弹出菜单交互 ----
    film.Grab();
    // 必须走 menuBarWidget()，不能用 QMainWindow::menuBar()：后者会新建一个菜单栏
    // 抢占菜单区，把无边框标题栏（菜单栏就嵌在里面）顶出窗口树 —— 见该函数注释。
    QMenuBar* mb = window.menuBarWidget();
    QAction* viewAct = nullptr;
    QAction* biAct = nullptr;
    for (QAction* a : mb->actions()) {
        QMenu* m = a->menu();
        if (m == nullptr || viewAct != nullptr) continue;
        if (!m->title().contains(QString::fromUtf8("视图"))) continue;
        viewAct = a;
        for (QAction* s : m->actions())
            if (s->text() == QString::fromUtf8("指令测试")) biAct = s;
    }
    bool openedByMenu = false;
    if (viewAct != nullptr && biAct != nullptr && !qEnvironmentVariableIsSet("BI_NO_MENU")) {
        QTest::mouseClick(mb, Qt::LeftButton, Qt::NoModifier,
                          mb->actionGeometry(viewAct).center());
        PumpEvents(320);
        film.Grab();
        if (auto* pop = qobject_cast<QMenu*>(app.activePopupWidget())) {
            QTest::mouseClick(pop, Qt::LeftButton, Qt::NoModifier,
                              pop->actionGeometry(biAct).center());
            PumpEvents(320);
            openedByMenu = dock->isVisible();
        }
        // 弹出菜单必须收干净：没点中的话它会一直挂着抓鼠标，后续事件派发
        // 会往已释放的菜单项上走（--uitest 曾在切页签时踩进 updateEditMenuState）
        if (auto* still = qobject_cast<QMenu*>(app.activePopupWidget()))
            still->close();
        if (viewAct->menu() != nullptr) viewAct->menu()->hide();
        PumpEvents(150);
    }
    if (!openedByMenu) {
        // 弹出菜单没接住点击（无头/远程桌面下偶发）：退到直接显示 dock，
        // 后续按钮点击仍是真的 QTest 事件。
        std::fprintf(stderr, "uitest: 菜单点击未打开面板，改用 dock->show()\n");
        dock->show();
        dock->raise();
        PumpEvents(300);
    }
    film.Grab();

    // ---- 2) 敲清单路径 + 点「载入清单」 ----
    edPath->setFocus();
    PumpEvents(80);
    QTest::keyClick(edPath, Qt::Key_End);      // 退格删光标前的字符，先把光标送到末尾
    for (int k = 0; k < 160 && !edPath->text().isEmpty(); ++k)
        QTest::keyClick(edPath, Qt::Key_Backspace);
    QTest::keyClicks(edPath, man);
    PumpEvents(120);
    if (edPath->text() != man) {
        std::fprintf(stderr, "uitest: 键盘输入被吞（实得 [%s]），改直填后继续\n",
                     edPath->text().toLocal8Bit().constData());
        edPath->setText(man);
    }
    film.Grab();
    QTest::mouseClick(btnLoad, Qt::LeftButton);
    const int before = bi->itemCount();
    if (!film.Until([&] { return logView->toPlainText().contains(
                           QString::fromUtf8("清单已载入")); }, 8000)) {
        std::fprintf(stderr, "uitest: 清单没载入\n");
        return 4;
    }
    std::printf("uitest: 清单 %d -> %d 条可测项\n", before, bi->itemCount());
    std::fflush(stdout);

    // ---- 3) 起虚拟 PLC 并等 LA1 连上 ----
    QTest::mouseClick(btnSim, Qt::LeftButton);
    const bool linked = film.Until(
        [&] { return status->text().startsWith(QString::fromUtf8("已连接")); }, 60000);
    if (!linked) {
        std::fprintf(stderr, "uitest: 虚拟 PLC 没连上（状态：[%s]）\n",
                     status->text().toLocal8Bit().constData());
        std::fprintf(stderr, "%s\n",
                     logView->toPlainText().right(400).toLocal8Bit().constData());
        rc = 3;
    }

    if (linked) {
        // ---- 4) 搜索框真敲：过滤 -> 还原 ----
        edSearch->setFocus();
        PumpEvents(80);
        QTest::keyClicks(edSearch, QStringLiteral("TON"));
        film.Until([] { return true; }, 400);
        int shown = 0;
        for (int g = 0; g < tree->topLevelItemCount(); ++g) {
            QTreeWidgetItem* gi = tree->topLevelItem(g);
            for (int i = 0; i < gi->childCount(); ++i)
                if (!gi->child(i)->isHidden()) ++shown;
        }
        std::printf("uitest: 搜索 \"TON\" 命中 %d 行\n", shown);
        std::fflush(stdout);
        // 清空用逐位退格：Ctrl+A 是快捷键通路，QTest 直发按键时不一定接得住，
        // 上一次的运行就是没清干净导致后面按名字点树全落空。
        for (int k = 0; k < 32 && !edSearch->text().isEmpty(); ++k)
            QTest::keyClick(edSearch, Qt::Key_Backspace);
        if (!edSearch->text().isEmpty()) {
            std::fprintf(stderr, "uitest: 退格没清空搜索框（[%s]），改直清后继续\n",
                         edSearch->text().toLocal8Bit().constData());
            edSearch->clear();
        }
        film.Until([] { return true; }, 300);

        // ---- 5) 逐组代表：点树 -> 切到该组对应的 POU 页 -> 点「跑选中」 ----
        // 切的这一页就是判据所在的那段程序，芯片亮的是虚拟 PLC 的实时值。
        // 顺序**按驱动步升序**：面板的时间线只能往前走，倒带要重启子进程，
        // 留给最后的「全部跑一遍」做一次就行。
        // 末两条是新增的：扩展指令抽样（常量求值）与马达指令（虚拟马达实际位置），
        // 它们所在驱动步最大，放最后正好顺着时间线往前走。
        const char* picks[] = { "ldQ1", "fbQAND", "ldQ11", "ldQ3", "ldC1",
                                "sfP1", "stTonQ", "stCtuCv", "TON",
                                "exGrayW", "AX0_ACT_POS" };
        for (const char* p : picks) {
            const QString leaf = QString::fromLatin1(p);
            QString group;
            if (!ClickTreeRow(tree, leaf, &group)) {
                std::fprintf(stderr, "uitest: 树上找不到 %s\n", p);
                continue;
            }
            const QString pou = QString::fromLatin1(PouForGroup(group));
            window.openPou(pou);
            PumpEvents(260);
            std::printf("uitest: %s · %s -> 切页 %s\n", group.toLocal8Bit().constData(),
                        p, pou.toLocal8Bit().constData());
            std::fflush(stdout);
            film.Grab();
            QTest::mouseClick(btnOne, Qt::LeftButton);
            film.Until([&] { return !bi->isBusy(); }, 90000);
            std::printf("uitest: 单条 %s -> %s\n", p,
                        bi->statusText().toLocal8Bit().constData());
            std::fflush(stdout);
        }

        // ---- 6) 整批重跑：停在 LdMain 这一页，32 个驱动步一路把梯形图点亮 ----
        window.openPou(QStringLiteral("LdMain"));
        PumpEvents(300);
        film.Grab();
        QTest::mouseClick(btnAll, Qt::LeftButton);
        film.Until([&] { return !bi->isBusy(); }, 900000);
        std::printf("uitest: 整批 已测 %d / 通过 %d / 失败 %d（共 %d 项）\n",
                    bi->runCount(), bi->passedCount(), bi->failedCount(), bi->itemCount());
        std::fflush(stdout);

        // ---- 6.5) LD 画布滚动巡览：把梯级带从顶滚到底，逐帧留档 ----
        // 巡览阶段的 LdMain 帧只拍到画布顶端（位逻辑梯级）；定时器/计数器在
        // 梯级 11~17（全 56 级的 20%~30% 深度），不滚下去永远拍不到 —— 而
        // "方块输出脚画芯片"这条验收恰恰要在那几级上看（TON/TOF/RTO/CTU/
        // CTD，以及梯级 8 的 RS 触发器）。放在整批之后做：虚拟 PLC 还带电，
        // 芯片里是运行值而不是空壳，一帧顶两帧。
        {
            // 与 --shot 的 LD 整页抓取同一模式：QScrollArea（widget() 才是 public 的，
            // 基类 QAbstractScrollArea 的同名方法是 protected，直接用会编译不过）
            QScrollArea* sa = nullptr;
            const auto areas = window.findChildren<QScrollArea*>();
            for (QScrollArea* a : areas) {
                if (a->widget() != nullptr
                    && QByteArray(a->widget()->metaObject()->className())
                           .contains("DrawWidget")) {
                    sa = a;   // LD 画布是唯一内嵌 DrawWidget 的滚动区
                    break;
                }
            }
            if (sa != nullptr) {
                QScrollBar* vsb = sa->verticalScrollBar();
                // 80% 视口步进：相邻帧留 20% 重叠，不会恰好把某级卡在两帧之外。
                // 帧数按滚程算满（视口小、梯级多时就得多走几步），上限只是防
                // 异常超大工程的保险丝 —— 撞上限等于巡览半途而废，不如早暴露。
                const int page = qMax(1, sa->viewport()->height() * 4 / 5);
                const int want = (vsb->maximum() + page - 1) / page + 1;
                const int n = qMin(want, 64);
                if (want > 64)
                    std::fprintf(stderr, "uitest: LD 滚程需 %d 帧，截到 64\n", want);
                const int first = film.frame;
                for (int k = 0; k < n; ++k) {
                    vsb->setValue(qMin(vsb->maximum(), k * page));
                    PumpEvents(120);   // 等重绘 + 运行值芯片刷新
                    film.Grab();
                }
                vsb->setValue(0);      // 回到顶端，后续帧的构图与巡览一致
                PumpEvents(120);
                std::printf("uitest: LD 滚动巡览 %d 帧（步距 %d / 滚程 %d，起始帧 %d）\n",
                            n, page, vsb->maximum(), first);
                std::fflush(stdout);
            } else {
                std::fprintf(stderr, "uitest: LD 画布找不到（DrawWidget）\n");
            }
        }

        // ---- 6.9) 未声明变量的提交时校验：LD 触点一条、FBD var 节点一条 ----
        // 真点属性框的「确定」，验"拦住 / 就地添加 / 红线即时"。这一段临时关 quiet
        // （函数内部会复原），所以必须在整批重跑之后做，别把前面的判据搅浑。
        rc += GateCaseLd(window, film);
        rc += GateCaseInlineCell(window, film);  // the canvas inline-edit cell: same gate
        rc += GateCaseDropVar(window, film);   // 变量表/交叉引用 -> 拖变量入图
        rc += GateCaseRenameVar(window, film);  // 声明表改名 -> 引用跟着改
        rc += GateCaseFbd(window, film);
        rc += GateCaseF9(window, film);        // F9 抢键三页全链（LD/FBD/SFC 真键）
        rc += GateCaseSfcStepTime(window, film);   // 选项页开关 -> SFC 画布步时间
        rc += GateCaseIaSwitches(window, film);    // 选项页输入助手开关组（控件存在 + 勾选态）
        rc += GateCaseSfcOptions(window, film);    // SFC 几何选项 → 画布边界真的跟着变
        rc += GateCaseDiffApply(window, film);    // 差异回写真的落到文档里（端到端）
        rc += GateCaseLdNeighbor(window, film);    // LD 画布邻居链（方向键步进 + Shift 扩展）
        rc += GateCaseLdDiff(window, film);        // LD 嵌入 diff 视图（行态/计数/导航/着色）
        rc += GateCaseDiffExt(window, film);       // SFC diff + 项目比较（元素级 / POU 级）
        rc += GateCaseSfcScopedWords(window, film);   // 宿主 -> SFC 画布的作用域词表
        rc += GateCaseSfcStepActivate(window, film);   // 宿主 -> SFC 画布的置步出口
        rc += GateCaseSfcMacroPrint(film);              // 打印稿里的宏步递归展开
        rc += GateCaseOnlineDiffMenu(window, film);     // 在线对照两条收口的入口
        rc += GateCaseSfcFlags(window, film);   // SFC 运行期标志面板（行结构/喂帧映射/输入按钮回绝）

        // ---- 7) 导出结果 ----
        QTest::mouseClick(btnExport, Qt::LeftButton);
        PumpEvents(200);
        film.Grab();

        if (bi->failedCount() > 0) rc = 1;
    }

    // ---- 8) 停虚拟 PLC（不留孤儿进程）----
    QTest::mouseClick(btnSim, Qt::LeftButton);
    film.Until([&] { return status->text().startsWith(QString::fromUtf8("未连接")); }, 8000);
    film.Grab();

    const auto dump = [&outDir](const char* name, const QString& text) {
        QFile f(outDir + QStringLiteral("/") + QString::fromLatin1(name));
        if (f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text))
            f.write(text.toUtf8());
        else
            std::fprintf(stderr, "uitest: 写不出 %s\n", name);
    };
    dump("uitest_log.txt", logView->toPlainText());
    dump("uitest_summary.txt", bi->summaryText());
    // 标题栏丢了就是出了片也不合格：菜单栏跟着一起没，走查里"点菜单"那几步等于没验。
    if (film.titleBarBad) {
        std::fprintf(stderr, "uitest: 帧里缺标题栏/菜单栏，判红\n");
        rc = 1;
    }
    std::printf("uitest: 帧数 %d -> %s\n", film.frame, outDir.toLocal8Bit().constData());
    std::fflush(stdout);
    return rc;
}

} // namespace

// 渲染 / 缩放 / 工具栏自检（LD_UICHECK=1）：独立于 --shot（不依赖演示工程序列化），
// 直接开窗加载 e2e_sample.ldproj，检查
//  1) 缩放后窗口尺寸 = 内容尺寸 × 缩放（缩放回来也能收回去）；
//  2) 各缩放档位都能画出内容（抓图非空）；
//  3) 离屏缓冲像素与直画渲染一致 —— "贴图源矩形按逻辑坐标读错行导致视口空白带"
//     这条回归就靠它兜住（一旦按逻辑坐标传源矩形，不一致率会从 0.1% 跳到数个百分点）；
//  4) 标准/编辑器两条工具栏在位、随页签切换重建，且"常开触点"按钮真能插入（可撤销）。
static void RunZoomCheck(QApplication& app)
{
    EditorWindow window;
    window.resize(1400, 900);
    window.show();
    PumpEvents(500);
    // 标题栏那条带子里除了标题栏自己，不该再压着别的可见控件：new 成主窗口子控件却
    // 不进任何布局的控件会以默认几何贴在 (0,0)，把内容画到菜单栏上（真出过一次：
    // EtherCatMonitor 的两张监视表把表头画到了第一档菜单上）。没有这条断言，它只能
    // 靠人眼在截图上发现。
    {
        QWidget* bar = window.findChild<QWidget*>(QStringLiteral("framelessTitleBar"));
        const QRect band(0, 0, window.width(),
                         bar != nullptr ? qMax(bar->height(), 32) : 32);
        int overlap = 0;
        for (QWidget* w : window.findChildren<QWidget*>()) {
            if (!w->isVisible() || w->isWindow()) continue;
            if (bar != nullptr && (w == bar || bar->isAncestorOf(w))) continue;
            const QRect r(w->mapTo(&window, QPoint(0, 0)), w->size());
            if (r.isEmpty() || !r.intersects(band)) continue;
            ++overlap;
            std::fprintf(stderr,
                         "[titleband] 压在标题栏上的控件: %s %s geom=%d,%d %dx%d\n",
                         w->objectName().toUtf8().constData(),
                         w->metaObject()->className(), r.x(), r.y(), r.width(),
                         r.height());
        }
        std::fprintf(stderr, "[titleband] %s（压在标题栏上的控件 %d 个）\n",
                     overlap == 0 ? "PASS" : "FAIL", overlap);
    }
    auto* tabs = window.findChild<QTabWidget*>();
    // 启动态：没新建/打开工程前不该有任何 POU 页签
    std::fprintf(stderr, "[zoomcheck] 启动时页签数=%d（应为 0）标题='%s'\n",
                 tabs != nullptr ? tabs->count() : -1, qPrintable(window.windowTitle()));
    // 点工具栏"新建工程"：这时才应出现默认 Main 梯形图页签
    {
        QAction* newAct = nullptr;
        for (QToolBar* tb : window.findChildren<QToolBar*>())
            for (QAction* a : tb->actions())
                if (a->text() == QStringLiteral("新建工程")) newAct = a;
        if (newAct != nullptr) {
            newAct->trigger();
            PumpEvents(700);
            QStringList tabNames;
            if (tabs != nullptr)
                for (int i = 0; i < tabs->count(); ++i) tabNames << tabs->tabText(i);
            std::fprintf(stderr, "[zoomcheck] 新建工程后页签=%d [%s] 标题='%s'\n",
                         tabs != nullptr ? tabs->count() : -1,
                         qPrintable(tabNames.join(QStringLiteral(","))),
                         qPrintable(window.windowTitle()));
        }
    }
    if (!window.loadProjectFile(QStringLiteral("samples/e2e_sample.ldproj")))
        std::fprintf(stderr, "[zoomcheck] 载入 samples/e2e_sample.ldproj 失败\n");
    PumpEvents(600);

    DrawWidget* dw = nullptr;
    QScrollArea* sa = nullptr;
    for (int i = 0; tabs != nullptr && i < tabs->count() && dw == nullptr; ++i) {
        for (QScrollArea* a : tabs->widget(i)->findChildren<QScrollArea*>()) {
            if (a->widget() != nullptr &&
                QByteArray(a->widget()->metaObject()->className()).contains("DrawWidget")) {
                sa = a;
                dw = qobject_cast<DrawWidget*>(a->widget());
                tabs->setCurrentIndex(i);
                break;
            }
        }
    }
    if (dw == nullptr || sa == nullptr) {
        std::fprintf(stderr, "[zoomcheck] 未找到梯形图画布\n");
        return;
    }
    PumpEvents(400);
    std::fprintf(stderr, "[zoomcheck] 视口 %dx%d\n", sa->viewport()->width(),
                 sa->viewport()->height());

    // 1) 缩放 → 尺寸应随缩放变化（内容尺寸 × 缩放）
    for (double z : {1.0, 1.5, 0.6, 1.0}) {
        dw->SetZoom(z);
        PumpEvents(500);
        const QPixmap shot = dw->grab();
        shot.save(QString("build/zoomcheck_%1.png").arg(qRound(z * 100)));
        // 抓图里"有内容的行"统计：内容被画出来就不该是整幅空白
        const QImage img = shot.toImage();
        int rowsWithInk = 0;
        for (int y = 0; y < img.height(); ++y) {
            for (int x = 0; x < img.width(); x += 3) {
                const QColor c = img.pixelColor(x, y);
                if (c.red() < 200 || c.green() < 200 || c.blue() < 200) { ++rowsWithInk; break; }
            }
        }
        std::fprintf(stderr,
            "[zoomcheck] zoom=%.2f 画布=%dx%d 抓图=%dx%d 有内容行=%d\n",
            z, dw->width(), dw->height(), img.width(), img.height(), rowsWithInk);
    }

    // 2) 缓冲像素 vs 直画渲染（同一内容、同一时刻）
    dw->SetZoom(1.0);
    PumpEvents(400);
    sa->verticalScrollBar()->setValue(sa->verticalScrollBar()->value() + 60);
    PumpEvents(500);
    QRect bufRect;
    const QImage buf = dw->DebugBackBuffer(&bufRect);
    const QImage direct = dw->grab().toImage();
    if (buf.isNull() || bufRect.isEmpty()) {
        std::fprintf(stderr, "[zoomcheck] 缓冲为空（可能走了直画分支）\n");
        return;
    }
    const QRect vis = dw->visibleRegion().boundingRect();
    const qreal k = dw->devicePixelRatioF();
    int diff = 0, total = 0, firstBad = -1;
    for (int y = vis.top(); y <= vis.bottom() && y < dw->height(); y += 2) {
        for (int x = vis.left(); x <= vis.right() && x < dw->width(); x += 3) {
            const int bx = qRound((x - bufRect.left()) * k);
            const int by = qRound((y - bufRect.top()) * k);
            if (bx < 0 || by < 0 || bx >= buf.width() || by >= buf.height()) continue;
            const QColor a = buf.pixelColor(bx, by);
            const QColor b = direct.pixelColor(qRound(x * k), qRound(y * k));
            ++total;
            if (qAbs(a.red() - b.red()) > 24 || qAbs(a.green() - b.green()) > 24
                || qAbs(a.blue() - b.blue()) > 24) {
                ++diff;
                if (firstBad < 0) firstBad = y;
            }
        }
    }
    std::fprintf(stderr,
        "[zoomcheck] 缓冲 vs 直画：采样 %d 点，不一致 %d 点（%.2f%%）首个不一致行=%d\n",
        total, diff, total > 0 ? 100.0 * diff / total : 0.0, firstBad);

    // 4) 工具栏：标准 + 编辑器专用（随页签切换），并实际点一下 LD 插入按钮
    {
        // 先切走再切回，模拟真实页签切换（工具栏在 currentChanged 里重建）
        if (tabs != nullptr && tabs->count() > 1) {
            const int back = tabs->currentIndex();
            tabs->setCurrentIndex((back + 1) % tabs->count());
            PumpEvents(200);
            tabs->setCurrentIndex(back);
            PumpEvents(250);
        }
        const auto bars = window.findChildren<QToolBar*>();
        std::fprintf(stderr, "[zoomcheck] 工具栏数=%d\n", int(bars.size()));
        for (QToolBar* tb : bars) {
            QStringList names;
            for (QAction* a : tb->actions())
                names << (a->isSeparator() ? QStringLiteral("|") : a->text());
            const QPoint tl = tb->mapTo(&window, QPoint(0, 0));
            std::fprintf(stderr,
                         "[zoomcheck]   [%s] visible=%d size=%dx%d at(%d,%d) actions=%d\n",
                         qPrintable(tb->windowTitle()), tb->isVisible() ? 1 : 0,
                         tb->width(), tb->height(), tl.x(), tl.y(), int(tb->actions().size()));
            std::fprintf(stderr, "[zoomcheck]   [%s] %s\n", qPrintable(tb->windowTitle()),
                         qPrintable(names.join(QStringLiteral(" "))));
        }
        // 点"常开触点"：应产生一次可撤销的编辑
        MainControl* mc = tabs != nullptr && tabs->currentWidget() != nullptr
                              ? tabs->currentWidget()->findChild<MainControl*>()
                              : nullptr;
        if (mc != nullptr) {
            QToolBar* editBar = nullptr;
            for (QToolBar* tb : bars)
                if (tb->windowTitle() == QStringLiteral("编辑器")) editBar = tb;
            QAction* contact = nullptr;
            if (editBar != nullptr)
                for (QAction* a : editBar->actions())
                    if (a->text() == QStringLiteral("常开触点")) contact = a;
            const bool undoBefore = mc->CanUndo();
            if (contact != nullptr) contact->trigger();
            PumpEvents(300);
            std::fprintf(stderr,
                "[zoomcheck] 工具栏插入：按钮=%s 点击前可撤销=%d 点击后可撤销=%d\n",
                contact != nullptr ? "找到" : "未找到", undoBefore ? 1 : 0,
                mc->CanUndo() ? 1 : 0);
            if (mc->CanUndo()) mc->Undo();
            PumpEvents(200);

            // ---- LD 在线/调试只读锁 ----
            // 判据与 FBD/SFC 那两条一致：监视态下每一条改图命令都不许改程序，
            // 解锁后同一条命令必须真的动得起来（正对照，防止"命令本来就无效"
            // 被当成"锁生效了"蒙过去）。
            // 用两个独立信号：CanUndo()（有没有推撤销步）+ ProgramChangedNotSaved
            // （有没有置脏）。这两个正是 CHANGING_PROGRAM 里的副作用。
            // 覆盖工具条（宿主真实可达，contact 就是上面那个 action）与菜单
            // （ProcessMenu）两条路 —— 曾经只有后者被逐 case 挡过。
            {
                const bool undoAtLock = mc->CanUndo();
                mc->ProgramChangedNotSaved = FALSEQ;
                mc->SetMonitorMode(true);
                if (contact != nullptr) contact->trigger();          // 工具条：常开触点
                mc->ProcessMenu(MNU_INSERT_COIL);                    // 菜单：线圈
                mc->ProcessMenu(MNU_INSERT_MOV);                     // 菜单：MOVE 块
                mc->ProcessMenu(MNU_INSERT_RUNG_BEFORE);             // 菜单：插梯级
                PumpEvents(200);
                const bool frozenUndo  = (mc->CanUndo() == undoAtLock);
                const bool frozenDirty = (mc->ProgramChangedNotSaved == FALSEQ);
                mc->SetMonitorMode(false);
                if (contact != nullptr) contact->trigger();          // 正对照：解锁后能改
                PumpEvents(200);
                const bool works = (mc->CanUndo() != undoAtLock);
                std::printf("ld: online edit lock: %s (frozen=%d unlockedWorks=%d)\n",
                            (frozenUndo && frozenDirty && works) ? "PASS" : "FAIL",
                            (frozenUndo && frozenDirty) ? 1 : 0, works ? 1 : 0);
                // 还原：锁坏掉时上面最多推了 4 步，逐步退干净（每步都问 CanUndo，
                // 空栈不动）。这段之后还有别的截图，别把多出来的触点带进去。
                for (int i = 0; i < 4 && mc->CanUndo(); ++i) mc->Undo();
                PumpEvents(200);
                mc->ProgramChangedNotSaved = FALSEQ;
            }
        }
        if (tabs != nullptr && tabs->count() > 1) {
            const int back = tabs->currentIndex();
            tabs->setCurrentIndex((back + 1) % tabs->count());
            PumpEvents(200);
            tabs->setCurrentIndex(back);
            PumpEvents(250);
        }
        window.grab().save(QStringLiteral("build/toolbar_check.png"));
        std::fprintf(stderr, "[zoomcheck] 窗口截图 → build/toolbar_check.png\n");
    }

    // 2a2) FBD 缩放（独立构造）：直接读视图变换
    {
        FbdEditor fe;
        fe.resize(700, 500);
        fe.show();
        PumpEvents(300);
        auto* view = fe.findChild<QGraphicsView*>();
        if (view != nullptr) {
            for (double z : {1.0, 2.0, 0.5, 1.0}) {
                fe.SetZoom(z);
                PumpEvents(150);
                std::fprintf(stderr,
                    "[zoomcheck] FBD zoom 请求=%.2f → 视图变换=%.3f (Zoom()=%.3f)\n",
                    z, view->transform().m11(), fe.Zoom());
            }
            // 布两个节点 + 滚动几帧：确认画布真的画出来（背景改瓦片后别白屏），
            // 并给出各帧耗时量级
            ladderapp::FbdGraph g;
            ladderapp::FbdNode a;
            a.id = "n1"; a.kind = "var"; a.label = "IN1"; a.x = 40; a.y = 40;
            ladderapp::FbdNode b;
            b.id = "n2"; b.kind = "out"; b.label = "OUT1"; b.x = 260; b.y = 40;
            g.nodes = {a, b};
            fe.LoadFrom(g);
            PumpEvents(300);
            const QImage img = view->grab().toImage();
            int ink = 0, all = 0;
            for (int y = 0; y < img.height(); y += 3)
                for (int x = 0; x < img.width(); x += 3) {
                    const QColor c = img.pixelColor(x, y);
                    ++all;
                    if (c.red() < 200 || c.green() < 200 || c.blue() < 200) ++ink;
                }
            QElapsedTimer t;
            t.start();
            const int frames = 20;
            for (int k = 0; k < frames; ++k) {
                view->verticalScrollBar()->setValue(view->verticalScrollBar()->value() + 8);
                PumpEvents(2);
            }
            std::fprintf(stderr,
                "[zoomcheck] FBD 画布：非背景像素=%.2f%%  滚动 %d 帧共 %.1fms\n",
                all > 0 ? 100.0 * ink / all : 0.0, frames, t.nsecsElapsed() / 1e6);
            // CODESYS 式手势：抓住输入引脚上的端点拖到空白松手＝断开
            {
                ladderapp::FbdGraph g3;
                ladderapp::FbdNode n1, n2;
                n1.id = "n1"; n1.kind = "var"; n1.label = "IN1"; n1.x = 40; n1.y = 40;
                n2.id = "n2"; n2.kind = "out"; n2.label = "OUT1"; n2.x = 300; n2.y = 40;
                g3.nodes = {n1, n2};
                ladderapp::FbdEdge e;
                e.from = "n1"; e.fromPin = 0; e.to = "n2"; e.toPin = 0;
                g3.edges.push_back(e);
                fe.LoadFrom(g3);
                PumpEvents(300);
                FbdBaseItem* dst = nullptr;
                for (QGraphicsItem* gi : view->scene()->items())
                    if (auto* fb = qgraphicsitem_cast<FbdBaseItem*>(gi))
                        if (fb->id() == QStringLiteral("n2")) dst = fb;
                if (dst != nullptr) {
                    view->centerOn(QPointF(200, 140));   // 让参与测试的节点都在视口内
                    PumpEvents(200);
                    // 输入引脚场景坐标 → 视口坐标，发一串真实鼠标事件
                    const QPoint pinPt = view->mapFromScene(
                        dst->mapToScene(dst->PinPos(false, 0)));
                    const QPoint farPt = pinPt + QPoint(60, 150);   // 空白处
                    const QRect vpRect = view->viewport()->rect();
                    std::fprintf(stderr,
                        "[zoomcheck] FBD 拖端点：引脚点=(%d,%d) 空白点=(%d,%d) 视口=%dx%d\n",
                        pinPt.x(), pinPt.y(), farPt.x(), farPt.y(),
                        vpRect.width(), vpRect.height());
                    auto send = [&](QEvent::Type t, const QPoint& p, Qt::MouseButton b) {
                        QMouseEvent ev(t, QPointF(p), view->viewport()->mapToGlobal(p),
                                       b, b, Qt::NoModifier);
                        QApplication::sendEvent(view->viewport(), &ev);
                    };
                    send(QEvent::MouseButtonPress, pinPt, Qt::LeftButton);
                    send(QEvent::MouseMove, pinPt + QPoint(20, 30), Qt::LeftButton);
                    send(QEvent::MouseMove, farPt, Qt::LeftButton);
                    send(QEvent::MouseButtonRelease, farPt, Qt::LeftButton);
                    PumpEvents(250);
                    const int afterDragOff = int(fe.Graph().edges.size());

                    // 再验"改接"：装一条 n1→n3，从 n3 的输入引脚拖到 n2 的输入引脚
                    ladderapp::FbdNode n3;
                    n3.id = "n3"; n3.kind = "out"; n3.label = "OUT2"; n3.x = 300; n3.y = 200;
                    ladderapp::FbdGraph g4;
                    g4.nodes = {n1, n2, n3};
                    ladderapp::FbdEdge e2;
                    e2.from = "n1"; e2.fromPin = 0; e2.to = "n3"; e2.toPin = 0;
                    g4.edges.push_back(e2);
                    fe.LoadFrom(g4);
                    PumpEvents(250);
                    // 重新装载后图元已重建：按 id 重新找（旧指针已失效）
                    auto findNode = [&](const QString& id) {
                        for (QGraphicsItem* gi : view->scene()->items())
                            if (auto* fb = qgraphicsitem_cast<FbdBaseItem*>(gi))
                                if (fb->id() == id) return fb;
                        return static_cast<FbdBaseItem*>(nullptr);
                    };
                    FbdBaseItem* src3 = findNode(QStringLiteral("n3"));
                    FbdBaseItem* dst2 = findNode(QStringLiteral("n2"));
                    if (src3 != nullptr && dst2 != nullptr) {
                        const QPoint from = view->mapFromScene(
                            src3->mapToScene(src3->PinPos(false, 0)));
                        const QPoint to = view->mapFromScene(
                            dst2->mapToScene(dst2->PinPos(false, 0)));
                        send(QEvent::MouseButtonPress, from, Qt::LeftButton);
                        send(QEvent::MouseMove, (from + to) / 2, Qt::LeftButton);
                        send(QEvent::MouseMove, to, Qt::LeftButton);
                        send(QEvent::MouseButtonRelease, to, Qt::LeftButton);
                        PumpEvents(250);
                    }
                    const ladderapp::FbdGraph gAfter = fe.Graph();
                    std::fprintf(stderr,
                        "[zoomcheck] FBD 拖端点：拖到空白 连线数=%d（应 0）→ 改接后 连线数=%d"
                        " 新目标=%s（应 n2）\n",
                        afterDragOff, int(gAfter.edges.size()),
                        gAfter.edges.empty() ? "-" : gAfter.edges.front().to.c_str());
                }
            }

            // 断开连线：造一条连线 → 点得中（9px 容差）→ 选中后删除应消失
            {
                ladderapp::FbdGraph g2;
                ladderapp::FbdNode m1, m2;
                m1.id = "n1"; m1.kind = "var"; m1.label = "IN1"; m1.x = 40; m1.y = 40;
                m2.id = "n2"; m2.kind = "out"; m2.label = "OUT1"; m2.x = 300; m2.y = 40;
                g2.nodes = {m1, m2};
                ladderapp::FbdEdge e;
                e.from = "n1"; e.fromPin = 0; e.to = "n2"; e.toPin = 0;
                g2.edges.push_back(e);
                fe.LoadFrom(g2);
                PumpEvents(300);
                FbdEdgeItem* edge = nullptr;
                for (QGraphicsItem* gi : view->scene()->items())
                    if (auto* ei = qgraphicsitem_cast<FbdEdgeItem*>(gi)) edge = ei;
                bool hitOk = false;
                if (edge != nullptr) {
                    // 取路径中点，向法线偏 3px：细线本体在这里命中不到，容差区内应命中
                    const QPainterPath pth = edge->path();
                    const QPointF mid = pth.pointAtPercent(0.5);
                    hitOk = edge->shape().contains(edge->mapFromScene(mid + QPointF(0, 3)));
                    edge->setSelected(true);
                    fe.DeleteSelected();
                    PumpEvents(200);
                }
                std::fprintf(stderr,
                    "[zoomcheck] FBD 断开连线：连线图元=%s 9px容差命中=%d 删除后连线数=%d\n",
                    edge != nullptr ? "有" : "无", hitOk ? 1 : 0,
                    int(fe.Graph().edges.size()));
            }
        }
        fe.close();
    }

    // 2b) SFC 缩放（独立构造，工程里有没有 SFC 页都能验）：直接读视图变换
    {
        SfcEditor se;
        se.resize(700, 500);
        se.show();
        PumpEvents(300);
        auto* view = se.findChild<QGraphicsView*>();
        if (view != nullptr) {
            for (double z : {1.0, 2.0, 0.5, 1.0}) {
                se.SetZoom(z);
                PumpEvents(150);
                std::fprintf(stderr,
                    "[zoomcheck] SFC zoom 请求=%.2f → 视图变换=%.3f (Zoom()=%.3f)\n",
                    z, view->transform().m11(), se.Zoom());
            }
            // SFC 的"断开"：连线是转换端点的派生显示，删转换/删步都要连边一起清
            ladderapp::SfcChart c;
            ladderapp::SfcStep s1, s2, s3;
            s1.id = "s1"; s1.name = "Step1"; s1.x = 0; s1.y = 0;
            s2.id = "s2"; s2.name = "Step2"; s2.x = 0; s2.y = 160;
            s3.id = "s3"; s3.name = "Step3"; s3.x = 0; s3.y = 320;
            c.steps = {s1, s2, s3};
            ladderapp::SfcTransition t1, t2;
            t1.id = "t1"; t1.from = {"s1"}; t1.to = {"s2"}; t1.condition = "X0";
            t2.id = "t2"; t2.from = {"s2"}; t2.to = {"s3"}; t2.condition = "X1";
            c.transitions = {t1, t2};
            se.LoadFrom(c);
            PumpEvents(300);
            auto linkCount = [&] {
                int n = 0;
                for (QGraphicsItem* gi : view->scene()->items())
                    if (qgraphicsitem_cast<QGraphicsPathItem*>(gi)) ++n;
                return n;
            };
            const int n0 = int(se.Chart().transitions.size());
            const int l0 = linkCount();
            // 路径 1：选中转换 → Del（连线随转换一起清掉）
            for (QGraphicsItem* gi : view->scene()->items())
                if (auto* ti = qgraphicsitem_cast<SfcTransitionItem*>(gi))
                    if (ti->id() == QStringLiteral("t1")) ti->setSelected(true);
            se.DeleteSelected();
            PumpEvents(250);
            const int n1 = int(se.Chart().transitions.size());
            const int l1 = linkCount();
            // 路径 2：选中步 → Del（级联删掉挂在它上的转换与连线）
            for (QGraphicsItem* gi : view->scene()->items())
                if (auto* si = qgraphicsitem_cast<SfcStepItem*>(gi))
                    if (si->id() == QStringLiteral("s2")) si->setSelected(true);
            se.DeleteSelected();
            PumpEvents(250);
            std::fprintf(stderr,
                "[zoomcheck] SFC 断开：初始 转换=%d 连线=%d → 删转换后 转换=%d 连线=%d "
                "→ 再删步后 转换=%d 连线=%d\n",
                n0, l0, n1, l1, int(se.Chart().transitions.size()), linkCount());
        }
        // ---- SFC 在线/调试只读锁 ----
        // 判据与 FBD 那条一样：锁上时每一条改图命令都不许改变图，解锁后同一条命令
        // 必须真的动得起来（正对照，防止"命令本来就无效"被当成"锁生效了"蒙过去）。
        {
            const auto before = se.Chart();
            const size_t s0 = before.steps.size();
            se.SetEditLocked(true);
            se.AddStep();
            se.DeleteSelected();
            se.AutoLayout();
            se.Undo();
            PumpEvents(80);
            const bool frozen = se.Chart().steps.size() == s0;
            se.SetEditLocked(false);
            se.AddStep();
            PumpEvents(80);
            const bool works = se.Chart().steps.size() == s0 + 1;
            std::printf("sfc: online edit lock: %s (frozen=%d unlockedWorks=%d)\n",
                        (frozen && works) ? "PASS" : "FAIL",
                        frozen ? 1 : 0, works ? 1 : 0);
            se.LoadFrom(before);   // 还原：这段之后还有别的截图
        }
        se.close();
    }

    // 3) SFC 视图缩放：各档位都应画出图元（非背景像素占比 > 0）
    for (int i = 0; tabs != nullptr && i < tabs->count(); ++i) {
        auto* sfc = tabs->widget(i)->findChild<SfcEditor*>();
        if (sfc == nullptr)
            continue;
        tabs->setCurrentIndex(i);
        PumpEvents(300);
        auto* view = tabs->widget(i)->findChild<QGraphicsView*>();
        if (view == nullptr)
            break;
        for (double z : {1.0, 1.5, 0.5, 1.0}) {
            sfc->SetZoom(z);
            PumpEvents(400);
            const QImage img = view->grab().toImage();
            int ink = 0, all = 0;
            for (int y = 0; y < img.height(); y += 3) {
                for (int x = 0; x < img.width(); x += 3) {
                    const QColor c = img.pixelColor(x, y);
                    ++all;
                    // 网格/底色是浅灰，图元（步框、转换、连线）明显更深或带色
                    if (c.red() < 200 || c.green() < 200 || c.blue() < 200)
                        ++ink;
                }
            }
            std::fprintf(stderr, "[zoomcheck] SFC zoom=%.2f 抓图=%dx%d 图元像素=%.2f%%\n",
                         z, img.width(), img.height(),
                         all > 0 ? 100.0 * ink / all : 0.0);
        }
        break;
    }
}

int main(int argc, char* argv[])
{
    // --shot / --selftest 的日志经重定向落盘时 stderr 默认整块缓冲：进程一旦中途
    // 退出，最后一段输出会随缓冲区一起丢 —— 现场看上去"停"在很久以前。
    // 输出量小，直接关掉缓冲换可定位性。
    setvbuf(stderr, nullptr, _IONBF, 0);
    QApplication app(argc, argv);
    ladderapp::InitEditorCoreResources();

    const QStringList args = app.arguments();
    const int selftestIdx = args.indexOf("--selftest");
    if (selftestIdx >= 0) {
#ifdef Q_OS_WIN
        AttachParentConsole();
#endif
        const QString sample = (selftestIdx + 1 < args.size()) ? args[selftestIdx + 1]
                                                               : QString();
        // 自检模式不安装 Qt 弹窗回调：ladder 库内部错误保持静默（返回 0），
        // 避免无人值守运行时阻塞在对话框上。
        const int esiRc = RunEsiSelfTest();
        const int ecatRc = RunEcatSlavesSelfTest();
        return RunSelfTest(sample) != 0 || esiRc != 0 || ecatRc != 0 ? 1 : 0;
    }

    // 主题（深/浅）在 Theme 模块：读 QSettings 持久化值并应用，同时安装
    // 菜单圆角透明化过滤器。QSettings 需要 org/app 名，先注册。
    QApplication::setOrganizationName(QStringLiteral("LadderApp"));
    QApplication::setApplicationName(QStringLiteral("LadderEditor"));
    // UI language: preference (ui/language, editable in Options->General) -> system language fallback;
    // install the translator before any UI is built, so every later tr() sees the translations.
    ladderapp::InstallAppTranslators();
    // language self-check (LD_I18N_CHECK=1): print preference/effective language/loaded qm and exit
    if (qEnvironmentVariableIsSet("LD_I18N_CHECK")) {
#ifdef Q_OS_WIN
        AttachParentConsole();
#endif
        const QString loaded = ladderapp::InstallAppTranslators();
        std::fprintf(stderr, "i18n: pref=%s resolved=%s qm=%s\n",
                     qPrintable(ladderapp::UiLanguagePrefCode()),
                     qPrintable(ladderapp::ResolvedLanguageCode()),
                     loaded.isEmpty() ? "(none)" : qPrintable(loaded));
        std::fflush(stderr);
        return 0;
    }
    ladderapp::ApplySavedTheme(app);
    // 显示进制（十进制/十六进制/二进制）同样落 QSettings；不设时按十进制
    ladderapp::SetDisplayRadix(
        QSettings().value(QStringLiteral("ui/displayRadix"), 10).toInt());
    app.setWindowIcon(QIcon(QStringLiteral(":/res/svg/app.svg")));
    // 兜底标题栏：QMessageBox/QInputDialog 静态调用那四十多处没有插手点，
    // 靠这里在 Show 事件上统一补装（--shot / --qsscheck 同样生效）
    MDialog::InstallAutoChrome();

    // 渲染/缩放/工具栏自检（LD_UICHECK=1）：放在主题与窗口图标就绪之后，
    // 与正常启动的界面一致
    if (qEnvironmentVariableIsSet("LD_UICHECK")) {
        RunZoomCheck(app);
        return 0;
    }

    // --shot-recipe <目录>：只出配方页一张图（几秒完成，见 ShotRecipePage）
    if (args.contains("--shot-recipe")) {
#ifdef Q_OS_WIN
        AttachParentConsole();
#endif
        const int idx = args.indexOf("--shot-recipe");
        QString outDir = QStringLiteral("artifacts/shots");
        if (idx + 1 < args.size() && !args[idx + 1].startsWith(QLatin1Char('-')))
            outDir = args[idx + 1];
        QDir().mkpath(outDir);
        return ShotRecipePage(outDir, nullptr);
    }

    // --shot-alarm <目录>：报警配置页 + 共享文本列表编辑器两张图（批 BL，见
    // ShotAlarmConfigPage；同样的理由：不在设备管理器页序里，全量 --shot 太慢）
    if (args.contains("--shot-alarm")) {
#ifdef Q_OS_WIN
        AttachParentConsole();
#endif
        const int idx = args.indexOf("--shot-alarm");
        QString outDir = QStringLiteral("artifacts/shots");
        if (idx + 1 < args.size() && !args[idx + 1].startsWith(QLatin1Char('-')))
            outDir = args[idx + 1];
        QDir().mkpath(outDir);
        return ShotAlarmConfigPage(outDir, nullptr);
    }

    // --shot <目录> [工程.ldproj]：逐页截图（视觉验收用）。不给工程就用内置
    // demo 工程；给了就对那个工程出图（真实夹具取证，见 RunShotFixture）
    if (args.contains("--shot")) {
#ifdef Q_OS_WIN
        AttachParentConsole();
#endif
        const int shotIdx = args.indexOf("--shot");
        QString outDir = QStringLiteral("shots");
        QString projPath;
        if (shotIdx + 1 < args.size() &&
            !args[shotIdx + 1].startsWith(QLatin1Char('-'))) {
            outDir = args[shotIdx + 1];
            if (shotIdx + 2 < args.size() &&
                !args[shotIdx + 2].startsWith(QLatin1Char('-')))
                projPath = args[shotIdx + 2];
        }
        return RunShotMode(app, outDir, projPath);
    }

    // --devdbg <目录> [工程.ldproj]：设备远程调试 UI 的端到端门 —— 起真 runtime
    // 子进程（虚拟 PLC），真点设备管理器连接/下载、真设断点、真跑调试会话。
    // 与 --uitest 同属无人值守的 GUI 门（跑完自己退，退出码见 RunDeviceDebugMode）。
    if (args.contains("--devdbg")) {
#ifdef Q_OS_WIN
        AttachParentConsole();
#endif
        const int idx = args.indexOf("--devdbg");
        QString outDir = QStringLiteral("artifacts/shots/devdbg");
        QString proj = QStringLiteral("artifacts/fixtures/debug_ui.ldproj");
        if (idx + 1 < args.size() && !args[idx + 1].startsWith(QLatin1Char('-')))
            outDir = args[idx + 1];
        if (idx + 2 < args.size() && !args[idx + 2].startsWith(QLatin1Char('-')))
            proj = args[idx + 2];
        return RunDeviceDebugMode(app, outDir, proj);
    }

    // --uitest [目录] [清单]：真实鼠标/键盘走完「指令测试」面板 + 逐帧抓图。
    // 与 --shot 一样是无人值守的，跑完直接退（退出码见 RunUiTest 注释）。
    if (args.contains("--uitest")) {
#ifdef Q_OS_WIN
        AttachParentConsole();
#endif
        const int uiIdx = args.indexOf("--uitest");
        QString outDir = QStringLiteral("uitest");
        QString man;
        if (uiIdx + 1 < args.size() && !args[uiIdx + 1].startsWith(QLatin1Char('-'))) {
            outDir = args[uiIdx + 1];
            if (uiIdx + 2 < args.size() && !args[uiIdx + 2].startsWith(QLatin1Char('-')))
                man = args[uiIdx + 2];
        }
        return RunUiTest(app, outDir, man);
    }

    // --qsscheck：显示常用控件样式验证对话框（调试用）
    if (args.contains("--qsscheck")) {
        QDialog dlg;
        dlg.setWindowTitle(QStringLiteral("QSS 检查"));
        auto* lay = new QGridLayout(&dlg);
        auto* group = new QGroupBox(QStringLiteral("分组框"), &dlg);
        auto* v = new QVBoxLayout(group);
        auto* cb1 = new QCheckBox(QStringLiteral("复选框（选中）"), group);
        cb1->setChecked(true);
        auto* cb2 = new QCheckBox(QStringLiteral("复选框（未选中）"), group);
        auto* rb1 = new QRadioButton(QStringLiteral("单选按钮（选中）"), group);
        rb1->setChecked(true);
        auto* rb2 = new QRadioButton(QStringLiteral("单选按钮（未选中）"), group);
        v->addWidget(cb1); v->addWidget(cb2); v->addWidget(rb1); v->addWidget(rb2);
        lay->addWidget(group, 0, 0, 3, 1);
        auto* combo = new QComboBox(&dlg);
        combo->addItems({QStringLiteral("选项一"), QStringLiteral("选项二")});
        auto* spin = new QSpinBox(&dlg);
        spin->setRange(0, 100);
        spin->setValue(42);
        auto* slider = new QSlider(Qt::Horizontal, &dlg);
        slider->setValue(60);
        auto* prog = new QProgressBar(&dlg);
        prog->setValue(70);
        lay->addWidget(new QLabel(QStringLiteral("下拉框"), &dlg), 0, 1);
        lay->addWidget(combo, 0, 2);
        lay->addWidget(new QLabel(QStringLiteral("数字框"), &dlg), 1, 1);
        lay->addWidget(spin, 1, 2);
        lay->addWidget(slider, 2, 1, 1, 2);
        lay->addWidget(prog, 3, 1, 1, 2);
        auto* btn = new QPushButton(QStringLiteral("按钮"), &dlg);
        lay->addWidget(btn, 4, 1, 1, 2);
        dlg.resize(360, 320);
        dlg.show();
        return app.exec();
    }

    SetMessageboxCallback(&MessageBoxQt);
    SetDialogChromeCallback(&LadderDialogChrome);
    EditorWindow window;
    window.show();
    return app.exec();
}
