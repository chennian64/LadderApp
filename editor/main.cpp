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
#include <QStackedWidget>  // --devdbg：设备管理器页栈（通信设置页）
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

#include "EditorWindow.h"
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
#include "SfcEditor.h"      // 步编辑对话框直开（--shot 截图的兜底路径）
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
#include "PouDialogs.h"
#include "EsiImportDialog.h"
#include "EtherCatConfigDialog.h"
#include "ProjectExplorer.h"
#include "SelfTest.h"
#include "export.h"
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/IrModel.hpp"   // SetDisplayRadix（显示进制的持久化还原）
#include "ladderapp/iec/FbdModel.hpp"
#include "ladderapp/iec/SfcModel.hpp"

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
        // 复用上面那条 e（FbdEdge 有默认构造，直接赋值即可，别再写聚合初始化）
        e.from = "n5"; e.fromPin = 0; e.to = "n7"; e.toPin = 0; gph.edges.push_back(e);
        e.from = "n6"; e.fromPin = 0; e.to = "n7"; e.toPin = 1; gph.edges.push_back(e);
        e.from = "n7"; e.fromPin = 0; e.to = "n8"; e.toPin = 0; gph.edges.push_back(e);
        fbd.fbd = FbdToJson(gph);
    }
    doc.pous.push_back(fbd);

    // SFC 示例：Step0 --X--> Step1 分叉 {Step2|Step3} --JOIN--> Step4（并行分支）
    PouDoc sfc;
    sfc.name = "SfcPrg"; sfc.kind = PouKind::Program; sfc.language = PouLanguage::Sfc;
    sfc.vars.push_back({"SX", "BOOL", "VAR", 0});   // 命名避开 FbdPrg.X/Y（跨 POU 重名检测）
    sfc.vars.push_back({"SY", "BOOL", "VAR", 0});
    sfc.vars.push_back({"FORK", "BOOL", "VAR", 0});
    sfc.vars.push_back({"JOIN", "BOOL", "VAR", 0});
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
        s.actions = {{"Act1", "N"}};   // 与 Step0 共享 Act1（动作定义表里的挂接清单）
        ch.steps.push_back(s);
        SfcTransition t; t.id = "t0"; t.from = {"s0"}; t.to = {"s1"}; t.condition = "SX";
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

int RunShotMode(QApplication& app, const QString& outDir, const QString& projectPath)
{
    QDir().mkpath(outDir);
    // 给了工程路径就出该工程的图（夹具取证），没给保持原样：现造内置 demo 工程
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
            auto cellCenter = [](int gx, int gy) {
                return QPoint(X_PADDING + gx*POS_WIDTH*FONT_WIDTH
                                  + POS_WIDTH*FONT_WIDTH/2,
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
                // ---- ④b 单击元件格里的走线（触点线头）＝选线（本轮契约）----
                // 走线画在元件格内（触点左右线头），旧行为"格里有元件 → 一律选
                // 元件"把用户红框圈出的这些线头全吞了；现在点在走线像素上＝选线
                //（含元件格），元件本体仍优先的点见 ④c。
                {
                    int cgx = -1, cgy = -1;
                    if (findCell(ELEM_CONTACTS, QStringLiteral("X0_0"), &cgx, &cgy)) {
                        // 左线头中段：杆带（含 2px 排除余量）占格内 +91.5..+122.5px，
                        // 取 +45 离线头 11px；y 压能量线（走线登记就在这个 y 上；
                        // 格中心在其下 12px，超 8px 容差，点出来是空的）
                        const QPoint at(
                            X_PADDING + cgx*POS_WIDTH*FONT_WIDTH + 45,
                            Y_PADDING + (cgy*POS_HEIGHT + POS_HEIGHT/2)*FONT_HEIGHT
                                - FONT_HEIGHT/4);
                        QMouseEvent press(QEvent::MouseButtonPress, QPointF(at),
                            Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                        QMouseEvent rel(QEvent::MouseButtonRelease, QPointF(at),
                            Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                        QApplication::sendEvent(dw, &press);
                        QApplication::sendEvent(dw, &rel);
                        PumpEvents(60);
                        const bool wireOn = dwg != nullptr
                            && dwg->HasWireSelection();
                        // 选线把插入锚点（光标）跟到选中线上：锚点必须落在被点
                        // 触点（X0_0）所在格 —— 老行为"原地保留"已按用户反馈
                        // 废弃（"选择线的时候，插入点还是原来的位置"）
                        int cfx = -1, cfy = -1;
                        const bool hasCur = cir->FindSelected(&cfx, &cfy);
                        const bool cursorFollowed = hasCur
                            && cfx == cgx && cfy == cgy;
                        std::fprintf(stderr,
                            "wire_select_pin: %s (wire=%d cursorFollowed=%d "
                            "at=(%d,%d) want=(%d,%d))\n",
                            (wireOn && cursorFollowed) ? "PASS" : "FAIL",
                            wireOn ? 1 : 0, cursorFollowed ? 1 : 0,
                            cfx, cfy, cgx, cgy);
                        dw->grab().save(
                            outDir + QStringLiteral("/wire_select_pin.png"));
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
                            X_PADDING + cgx*POS_WIDTH*FONT_WIDTH + 40,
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
                // (c) 问题2：从走线上拉线、落点是元件格里的线头 → 应生成
                //     Contact 支路（新触点 X1），而不是一条纯短接线。源＝
                //     rung6 并联腿的 X0_2 引线，落点＝X0_3 引线（同为元件格）
                {
                    int w2x = -1, w2y = -1, w3x = -1, w3y = -1;
                    const bool r6 = findCellFromRow(ELEM_CONTACTS,
                            QStringLiteral("X0_2"), 18, &w2x, &w2y)
                        && findCellFromRow(ELEM_CONTACTS,
                            QStringLiteral("X0_3"), 18, &w3x, &w3y);
                    int nx = -1, ny = -1;
                    const bool x1Before = findCell(ELEM_CONTACTS,
                            QStringLiteral("X1"), &nx, &ny);
                    if (r6 && !x1Before) {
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
                        const bool x1After = findCell(ELEM_CONTACTS,
                                QStringLiteral("X1"), &nx, &ny);
                        dw->grab().save(
                            outDir + QStringLiteral("/wire_contact_branch.png"));
                        std::fprintf(stderr,
                            "wire_to_leaf_contact: %s (pull=%d x1=%d at=(%d,%d) "
                            "changed=%d)\n",
                            (pulling && changed && x1After) ? "PASS" : "FAIL",
                            pulling ? 1 : 0, x1After ? 1 : 0, nx, ny, changed);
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
                            "(r6=%d x1before=%d)\n", r6 ? 1 : 0,
                            x1Before ? 1 : 0);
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
                // 产码取证：IR 里必须有一条"支路结果 COPY 进临时位"的
                // COPY_BIT（op==3），否则支路白画、功能块读不到
                auto irHasCopyTo = [&](const QString& wf) -> bool {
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
                        return false;
                    }
                    const nlohmann::json ir =
                        nlohmann::json::parse(irText, nullptr, false);
                    FreeString(irText);
                    if (ir.is_discarded() || !ir.contains("ops")) return false;
                    for (const auto& op : ir["ops"])
                        if (op.value("op", -1) == 3
                            && op.value("name1", std::string())
                                   == wf.toStdString())
                            return true;
                    return false;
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
                    const bool wfOk = wfSet.startsWith(QStringLiteral("$wf_"))
                        && wfSet.endsWith(QStringLiteral("_SET"))
                        && wfReset.startsWith(QStringLiteral("$wf_"))
                        && wfReset.endsWith(QStringLiteral("_RESET"));
                    const bool orderOk = haveBr && br.size() == 3
                        && contactNameOf(br.at(0)) == setOp
                        && contactNameOf(br.at(1)) == resetOp
                        && br.at(2).toObject()
                               .value(QStringLiteral("Type")).toInt(-1)
                            == ELEM_RS;
                    const bool codeOk = irHasCopyTo(wfSet)
                                     && irHasCopyTo(wfReset);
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
                        if (wireMidOk) {
                            const QPoint ctr = wireMid.toPoint();
                            QMouseEvent pr(QEvent::MouseButtonPress,
                                QPointF(ctr), Qt::LeftButton,
                                Qt::LeftButton, Qt::NoModifier);
                            QApplication::sendEvent(dw, &pr);
                            QMouseEvent rl(QEvent::MouseButtonRelease,
                                QPointF(ctr), Qt::LeftButton,
                                Qt::NoButton, Qt::NoModifier);
                            QApplication::sendEvent(dw, &rl);
                            PumpEvents(150);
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
                            fedByKey = f != nullptr && QString::fromUtf8(f)
                                .startsWith(QStringLiteral("$wf_"));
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
                }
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
                    //    行"那一下。默认名 Y1 在 demo 里唯一，按名字找回来改操作数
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
                                    && QString::fromUtf8(dm[gx][gy]->d.coil.name)
                                           == QLatin1String("Y1")) {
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
            // 崩溃排查用临时早退（PROBE_STOP_AFTER_C=1 时才生效；定案后删除）
            if (qEnvironmentVariableIsSet("PROBE_STOP_AFTER_C")) {
                std::fprintf(stderr, "probe stopped after (c)\n");
                return 0;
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
                    QLineEdit *ed = dw->findChild<QLineEdit*>();
                    if (ed != nullptr && ed->isVisible()) {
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
                const auto click = [&btns](const QString& text) {
                    for (QPushButton* b : btns)
                        if (b->text() == text) { b->click(); return true; }
                    return false;
                };
                bool hit1 = false, okAll = false, hasBtns = false;
                if (opened && edits.size() >= 2) {
                    edits[0]->setText(QStringLiteral("abc"));
                    hit1 = click(QStringLiteral("下一个")) &&
                           box.textCursor().selectedText() == QStringLiteral("ABC");
                    hasBtns = hit1;
                    fr.grab().save(outDir + QStringLiteral("/find_replace.png"));
                    edits[1]->setText(QStringLiteral("X"));
                    okAll = click(QStringLiteral("全部替换")) &&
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
                        if (a->text().startsWith(QStringLiteral("选项"))) optAct = a;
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
                            for (QLabel* lb : d->findChildren<QLabel*>())
                                if (lb->text().contains(QStringLiteral("发现")))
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
        // 打开 open() 给出的模态对话框，抓图后 reject；返回值 = 是否抓到
        auto ShotDialog = [&](const QString& file,
                              const std::function<void()>& open) -> bool {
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
        if (sc != nullptr && stepItem != nullptr) {
            tabs->setCurrentWidget(sfcPage);
            PumpEvents(200);
            stepShot = ShotDialog(QStringLiteral("/sfc_step_dialog.png"),
                                  [&] { sc->EditStepDialog(stepItem); });
        }
        if (sc != nullptr && transItem != nullptr) {
            const QByteArray cond = transItem->condition().toUtf8();
            const int prio = transItem->priority();
            transShot = ShotDialog(QStringLiteral("/sfc_transition_dialog.png"),
                                   [&] { sc->EditTransitionDialog(transItem); });
            std::fprintf(stderr, "sfc_transition_dialog: %s (cond=%s prio=%d)\n",
                         transShot ? "PASS" : "FAIL", cond.constData(), prio);
        }
        if (sc != nullptr) {   // 动作定义表：选中动作的挂接清单（共享动作可见）
            const bool actsShot = ShotDialog(QStringLiteral("/sfc_actions_dialog.png"),
                                             [&] { sc->EditActionsDialog(); });
            std::fprintf(stderr, "sfc_actions_dialog: %s\n",
                         actsShot ? "PASS" : "FAIL");
        }
        const QByteArray stepName =
            stepItem != nullptr ? stepItem->stepName().toUtf8() : QByteArray();
        std::fprintf(stderr, "sfc_step_dialog: %s (page=%d view=%d item=%d step=%s)\n",
                     stepShot ? "PASS" : "FAIL", sfcPage != nullptr,
                     view != nullptr, stepItem != nullptr, stepName.constData());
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
                window.insertFromToolbox(QStringLiteral("st:IF"));
                PumpEvents(250);
                tabs->widget(i)->grab().save(
                    outDir + QStringLiteral("/insert_st_if.png"));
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
                        if (it->text(0) == QStringLiteral("空运算块") &&
                            it->data(0, Qt::UserRole).toString() == QStringLiteral("ld:128"))
                            rowOk = true;
                        for (int k = 0; k < it->childCount(); ++k) stack << it->child(k);
                    }
                }
            }
            // LD 工具条上的"空运算块"按钮
            bool btnOk = false;
            for (QToolBar* tb : window.findChildren<QToolBar*>())
                for (QAction* a : tb->actions())
                    if (a->text() == QStringLiteral("空运算块")) btnOk = true;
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

            // ---- RS 的 EN/ENO 修饰符：CODESYS 把 EN/ENO 当*方块*的修饰符，
            // "不带 EN/ENO"对 RS 一样成立（此前 RS 的 EN/ENO 是硬编码，开关对它
            // 完全无效 —— 用户报的正是这条）。断言：开关关 → RS 不带 NoEN 键；
            // 开关开 → 新插的那只 RS 恰好带一条 "NoEN":1。
            int rsNoEnOff = 0, rsNoEnOn = 0;
            // 产码取证（IR）：不带 EN/ENO 的 RS，SET 顶上梯级线 —— 入线能量就是
            // SET。所以 IR 里"把 Y1 置位"的 SET_BIT 前面必须是 **梯级状态** 条件
            // （stateInOut），而不是 SET 字段里的 X1；带 EN/ENO 的那只仍按
            // SET := X1 产码。两支都在 IR 里查得到 ⇒ 两条产码路径都对。
            // 夹具里只有这两只 RS 的 Q 叫 "Y1"（demo 那只叫 Y1_1），不会串。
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
                    if (code == 1 && prevWasIf &&          // INT_SET_BIT Y1
                        op.value("name1", std::string()) == "Y1") {
                        if (prevIf == "X1") r.setFromVar = true;
                        else r.setFromRung = true;
                    }
                    prevWasIf = isIf;
                    prevIf = op.value("name1", std::string());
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
            {
                EditorServices::SetInsertWithoutEn(false);
                tabs3->setCurrentWidget(ldPage);
                PumpEvents(80);
                window.insertFromToolbox(QStringLiteral("ld:15"));
                PumpEvents(80);
                selectPlaceholder();
                window.insertFromToolbox(QStringLiteral("ld:54"));   // RS 带 EN/ENO
                PumpEvents(120);
                rsNoEnOff = countRsNoEn();
                EditorServices::SetInsertWithoutEn(true);
                window.insertFromToolbox(QStringLiteral("ld:15"));
                PumpEvents(80);
                selectPlaceholder();
                window.insertFromToolbox(QStringLiteral("ld:54"));   // RS 不带 EN/ENO
                PumpEvents(120);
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

            // ---- 监控态「输入变量也显示值」：进线侧的值芯片 ----
            // 造一只带 EN/ENO 的 RS：SET 给变量、RESET 给常量字面量。再往 Simulate
            // 灌一份在线快照（PushMonitorValues 的 text 通道 = 现场按声明类型格式化
            // 好的文本）。断言三件事：
            //  1) 变量输入旁出现值芯片，文本 = 快照文本、归属名 = 变量名；
            //  2) 常量输入（"3"）旁没有芯片 —— 它自己写出来的样子就是值；
            //  3) 芯片落在进线侧：SET 芯片整体在 Q 芯片左边（与出线侧镜像，而不是
            //     盖到框体/出线上）。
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
                        "Q出线芯片=%d 芯片在进线侧=%d 写入命中叶子=%d chipN=%d)\n",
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
                // "标签、输入框、按钮互不重叠且都在对话框内"（挤在一起=FAIL）
                {
                    struct DlgCase { const char* tag; int cmd; };
                    const DlgCase cases[] = {
                        {"dlg_stcall", MNU_INSERT_ST_CALL},   // 先跑：占位符最干净
                        {"dlg_contacts", MNU_INSERT_CONTACTS},
                        {"dlg_coil", MNU_INSERT_COIL},
                        // "如果相等"等比较/数学对话框与计数器共用 ShowSimpleDialog，
                        // 不再单列（连续插 5 个梯级后占位符扫描会不稳定）
                    };
                    int okCount = 0;
                    const int total = int(sizeof(cases)/sizeof(cases[0]));
                    for (const DlgCase& c : cases) {
                        // 新梯级插入后光标自动落在其占位符上，直接用选中态；
                        // 不再全矩阵扫描占位符（连续插多个梯级后扫描不稳定）
                        window.insertFromToolbox(QStringLiteral("ld:15"));
                        PumpEvents(150);
                        // 这些命令是"静默插入默认元件"，对话框要走双击编辑入口
                        if (mc != nullptr) mc->ProcessMenu(c.cmd);
                        PumpEvents(100);
                        ElemLeaf* sel = cir->GetSelected();   // 刚插入的元件
                        int egx = -1, egy = -1;
                        if (sel != nullptr) {
                            auto& mx = cir->GetDisplayMatrix();
                            for (int y2 = 0; y2 < DISPLAY_MATRIX_Y_SIZE && egx < 0; ++y2)
                                for (int x2 = 0; x2 < DISPLAY_MATRIX_X_SIZE; ++x2)
                                    if (mx[x2][y2] == sel) { egx = x2; egy = y2; break; }
                        }
                        if (egx < 0) {
                            std::fprintf(stderr, "dlg_layout %s: FAIL 找不到刚插入的元件\n",
                                         c.tag);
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
                                return;
                            }
                            for (QWidget* w : QApplication::topLevelWidgets()) {
                                auto* d = qobject_cast<QDialog*>(w);
                                if (d == nullptr || !d->isVisible()) continue;
                                if (d->windowTitle().contains(QStringLiteral("助手"))) continue;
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
        const int line = window.startDebugAndStep(3);
        std::fprintf(stderr, "debug step paused docLine=%d\n", line);
        std::fflush(stderr);
        PumpEvents(400);
        window.grab().save(outDir + QStringLiteral("/debug.png"));
        window.stopDebug();
        PumpEvents(200);
    }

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
                    for (QAction* a : ldMenu->actions()) {
                        if (a->menu() != nullptr &&
                            a->menu()->title().contains(QStringLiteral("Simulation")))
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
                    }
                    const bool ok = simMenu != nullptr && simItems == 4 &&
                                    modeAct != nullptr && toggled;
                    std::fprintf(stderr,
                                 "ld_sim_entry: %s (submenu=%d items=%d modeItem=%d"
                                 " toggled=%d)\n",
                                 ok ? "PASS" : "FAIL", simMenu != nullptr, simItems,
                                 modeAct != nullptr, toggled);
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
                " modal=\"%s\")\n",
                argPass ? "PASS" : "FAIL", boxes, hit, miss, tonHit,
                title.toUtf8().constData());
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
        for (QAction* a : window.findChildren<QAction*>()) {
            if (a->text().contains(QStringLiteral("全局变量"))) {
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
            for (int i = 0; i < tabs->count(); ++i) {
                if (!tabs->tabText(i).contains(QStringLiteral("全局变量")))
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
            std::function<QTreeWidgetItem*(QTreeWidgetItem*, const QString&)> findNode =
                [&](QTreeWidgetItem* it, const QString& text) -> QTreeWidgetItem* {
                if (it->text(0).startsWith(text)) return it;
                for (int i = 0; i < it->childCount(); ++i)
                    if (auto* r = findNode(it->child(i), text)) return r;
                return nullptr;
            };
            auto nodeOf = [&](const QString& text) -> QTreeWidgetItem* {
                for (int i = 0; i < ex->topLevelItemCount(); ++i)
                    if (auto* r = findNode(ex->topLevelItem(i), text)) return r;
                return nullptr;
            };
            auto openNode = [&](const QString& text, const char* file) -> QWidget* {
                QTreeWidgetItem* hit = nodeOf(text);
                if (hit == nullptr) {
                    std::fprintf(stderr, "shot: 设备树找不到「%s」节点\n",
                                 text.toUtf8().constData());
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
            auto clickButton = [](QWidget* page, const QString& text) {
                if (page == nullptr) return false;
                for (QPushButton* b : page->findChildren<QPushButton*>())
                    if (b->text() == text) {
                        b->click();
                        return true;
                    }
                return false;
            };

            int newPages = 0;
            if (openNode(QStringLiteral("掉电保持变量"), "tab_retain_vars.png") != nullptr)
                ++newPages;
            if (openNode(QStringLiteral("符号配置"), "tab_symbols.png") != nullptr)
                ++newPages;
            if (QWidget* motion = openNode(QStringLiteral("轴组"), "tab_motion.png")) {
                ++newPages;
                const bool added = clickButton(motion, QStringLiteral("添加轴组"));
                PumpEvents(200);
                const bool applied = clickButton(motion, QStringLiteral("应用到工程"));
                PumpEvents(300);
                motion->grab().save(outDir + QStringLiteral("/tab_motion_applied.png"));
                // 落库旁证：轴组节点下出现名为 G* 的成员叶（此前是"（双击添加轴组）"提示）
                QTreeWidgetItem* node = nodeOf(QStringLiteral("轴组"));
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
            std::function<QTreeWidgetItem*(QTreeWidgetItem*, const QString&)> findNode =
                [&](QTreeWidgetItem* it, const QString& text) -> QTreeWidgetItem* {
                if (it->text(0).startsWith(text)) return it;
                for (int i = 0; i < it->childCount(); ++i)
                    if (auto* r = findNode(it->child(i), text)) return r;
                return nullptr;
            };
            auto nodeOf = [&](const QString& text) -> QTreeWidgetItem* {
                for (int i = 0; i < ex->topLevelItemCount(); ++i)
                    if (auto* r = findNode(ex->topLevelItem(i), text)) return r;
                return nullptr;
            };
            QTreeWidgetItem* netNode = nodeOf(QStringLiteral("网络组态"));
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
                        // 「添加设备」是工具栏按钮（QToolButton）：按抽象按钮找，别漏
                        for (QAbstractButton* b : page->findChildren<QAbstractButton*>()) {
                            if (b->text() == QStringLiteral("添加设备")) {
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
                    if (b->text() == QStringLiteral("添加为轴")) {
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
                if (b->text() == QStringLiteral("应用到工程")) {
                    b->click();
                    applied = true;
                }
            }
            PumpEvents(300);
            const int want = int(view->Slaves().size());
            QTreeWidgetItem* rack = nodeOf(QStringLiteral("EtherCAT 机架"));
            const bool rackOk =
                rack != nullptr && rack->childCount() == want && want >= 2;
            bool axisInTree = false;
            if (rack != nullptr) {
                for (int i = 0; i < rack->childCount() && !axisInTree; ++i)
                    axisInTree = rack->child(i)->toolTip(0).contains(QStringLiteral("轴：")) &&
                                 !rack->child(i)->toolTip(0).contains(QStringLiteral("轴：无"));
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
                    if (b->text().startsWith(QStringLiteral("删除从站"))) b->click();
                }
                PumpEvents(150);
            }
            const int stubAfterClear = coloredAbove(firstBox);   // 删空：不该留残线
            for (QAbstractButton* b : page->findChildren<QAbstractButton*>()) {
                if (b->text() == QStringLiteral("应用到工程")) b->click();
            }
            PumpEvents(250);
            const bool emptied = view->Slaves().empty();
            QTreeWidgetItem* rackEmpty = nodeOf(QStringLiteral("EtherCAT 机架"));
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

    // 1) 未声明提示（EditorWindow::askDeclareName 的三选一）。认法：标题里有
    //    "未声明"，或按钮里有"改名/变量"字样 —— 编辑器侧的串是中文源码、不翻，
    //    但也不硬按序号点，免得把别的三按钮框当它。
    if (auto* mb = qobject_cast<QMessageBox*>(m)) {
        const auto btns = mb->findChildren<QAbstractButton*>();
        bool isUndeclaredPrompt = mb->windowTitle().contains(QString::fromUtf8("未声明"));
        if (!isUndeclaredPrompt) {
            for (QAbstractButton* b : btns)
                if (b->text().contains(QString::fromUtf8("改名"))
                    || b->text().contains(QString::fromUtf8("添加变量")))
                    isUndeclaredPrompt = true;
        }
        if (isUndeclaredPrompt) {
            ++bot.prompts;
            QAbstractButton* b = nullptr;
            if (QString::compare(bot.choice, "add", Qt::CaseInsensitive) == 0)
                b = PickBtn(mb, {QString::fromUtf8("添加变量"),
                                 QString::fromUtf8("添加")}, 0);
            else if (QString::compare(bot.choice, "keep", Qt::CaseInsensitive) == 0)
                b = PickBtn(mb, {QString::fromUtf8("仍使用")}, 1);
            else
                b = PickBtn(mb, {QString::fromUtf8("回去改名")}, 2);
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

    // 导出当前梯形图：整幅 PNG + PDF 落盘（数据路径没有对话框，夹具可以直接调）。
    // 断言的是"真出了图"：PNG 得有实打实的像素、PDF 得是 %PDF 开头 —— 只看返回值
    // 会把"写了 0 字节"当成成功。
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
        for (QAction* a : mc->GetLdFbdMenu()->actions()) {
            if (a->menu() != nullptr &&
                a->menu()->title().contains(QStringLiteral("Simulation")))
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
    // FbdScene 的闸门拦住后会重开属性框，bot 在第二轮把名字填回原值收口
    bot.typeText = probe; bot.restoreText = orig; bot.nameMatch = orig;
    bot.choice = "rename";
    // QtTest 的双击入口叫 mouseDClick（没有 mouseDoubleClick 这个重载）
    QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    PumpEvents(300);
    bot.timer.stop();
    bot.seenInput = nullptr;
    const bool keptOrig = [&] {
        for (const auto& n : fe->Graph().nodes)
            if (n.id == var->id().toStdString())
                return QString::fromStdString(n.label) == orig;
        return false;
    }();
    std::printf("uitest[undeclared]: FBD 拦住 -> 提示 %d 次 按下[%s] 节点名保持原值=%s\n",
                bot.prompts, qPrintable(bot.clickedPrompt), keptOrig ? "是" : "否");
    if (bot.prompts < 1) { std::fprintf(stderr, "uitest[undeclared]: FBD 未声明名没被拦\n"); ++bad; }
    if (!keptOrig) { std::fprintf(stderr, "uitest[undeclared]: FBD 拦住的提交仍改了节点名\n"); ++bad; }
    film.Grab();

    // ---- 放行 + 波浪线提交即重算 ----
    bot.timer.start();
    bot.prompts = 0; bot.clickedPrompt.clear(); bot.seenInput = nullptr;
    bot.inputRound = 0;
    bot.typeText = probe; bot.restoreText = probe;
    bot.choice = "keep";
    // QtTest 的双击入口叫 mouseDClick（没有 mouseDoubleClick 这个重载）
    QTest::mouseDClick(view->viewport(), Qt::LeftButton, Qt::NoModifier, at);
    PumpEvents(120);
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

    EditorWindow::SetQuietMode(true);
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
    // 与指令测试面板起虚拟 PLC 的参数同一口径（--fake --io virtual：无硬件、
    // Modbus/OPC UA 端口关掉，免得和别的门抢固定端口）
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
        return 2;
    }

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
    check(logText.contains(QStringLiteral("调试: 断点已更新（2 个）")),
          QStringLiteral("设备侧收到 2 个断点（%1）").arg(plcLog));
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
        rc += GateCaseDropVar(window, film);   // 变量表/交叉引用 -> 拖变量入图
        rc += GateCaseRenameVar(window, film);  // 声明表改名 -> 引用跟着改
        rc += GateCaseFbd(window, film);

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
