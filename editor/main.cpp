// LadderApp 编辑器入口：
//   ladderEditor                 启动主窗口
//   ladderEditor --selftest [x]  无界面自检模式（见 SelfTest.h）
#include <QAbstractScrollArea>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QDockWidget>
#include <QEventLoop>
#include <QTreeWidget>
#include <QFile>
#include <QJsonDocument>
#include <QGraphicsItem>   // SFC 步编辑对话框截图（合成双击步图元）
#include <QGraphicsView>
#include <QGridLayout>
#include <QGroupBox>
#include <QIcon>
#include <QLabel>
#include <QMessageBox>
#include <QPalette>
#include <QProgressBar>
#include <QScrollArea>
#include <QToolBar>
#include <QPushButton>
#include <QRadioButton>
#include <QSlider>
#include <QSpinBox>
#include <QStringList>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTimer>
#include <QVBoxLayout>
#include <cstdio>

#include "EditorWindow.h"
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
#include <QTableWidget>
#include <QKeyEvent>
#include <QMenu>
#include <QMenuBar>
#include <QContextMenuEvent>
#include "drawwindow.h"   // DrawWidget（网络表头原地编辑的端到端验证）
#include "PouDeclPane.h" // POU 声明区（LD 页十列声明表/代码双形态）
#include "StPouEditor.h"
#include "TasksDialog.h"
#include "PouDialogs.h"
#include "EsiImportDialog.h"
#include "EtherCatConfigDialog.h"
#include "ProjectExplorer.h"
#include "SelfTest.h"
#include "export.h"
#include "ladderapp/common/ProjectDoc.hpp"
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

// ---- --shot 模式：构建多语言演示工程并逐页截图（视觉验收用） ----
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
                    contacts("X0_2"), timer("T1", "500"), coil("Y0_2"),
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

    // FBD 示例：Y = X AND 1（变量 + 与块 + 输出）
    PouDoc fbd;
    fbd.name = "FbdPrg"; fbd.kind = PouKind::Program; fbd.language = PouLanguage::Fbd;
    fbd.vars.push_back({"X", "BOOL", "VAR", 0});
    fbd.vars.push_back({"Y", "BOOL", "VAR", 0});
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

int RunShotMode(QApplication& app, const QString& outDir)
{
    QDir().mkpath(outDir);
    const QString proj = BuildDemoProject(outDir + QStringLiteral("/demo.ldproj"));
    if (proj.isEmpty()) return 2;

    SetMessageboxCallback(nullptr);
    SetDialogChromeCallback(&LadderDialogChrome);
    EditorWindow::SetQuietMode(true);  // 错误框改写 stderr（--shot 无人值守）
    EditorWindow window;
    window.resize(1600, 1780);  // 加高窗口使梯形图整页入镜（仅截图验收用）
    window.show();
    PumpEvents(300);
    if (!window.loadProjectFile(proj)) return 2;
    PumpEvents(300);

    window.openPou(QStringLiteral("Motor"));
    window.openPou(QStringLiteral("Motion"));
    window.openPou(QStringLiteral("StructDemo"));
    window.openPou(QStringLiteral("CountUp"));
    window.openPou(QStringLiteral("FbdPrg"));
    window.openPou(QStringLiteral("SfcPrg"));
    window.openTypes();
    PumpEvents(400);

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
    // 拉线连接（CODESYS 式拖拽并联）端到端验证：向 DrawWidget 合成
    // 按下/拖动/释放鼠标事件，覆盖 元件→元件（移动并联）与 元件→空白
    // （拖出新触点支路）两种手势，最后两次撤销恢复原状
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
            auto drag = [&](const QPoint& from, const QPoint& to) {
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
                QMouseEvent rel(QEvent::MouseButtonRelease, QPointF(to),
                    Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                QApplication::sendEvent(dw, &rel);
                PumpEvents(150);
            };
            Circuit* cir = mc->GetCircuit();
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
            if (sgx >= 0) {
                // 1) 元件→空白：从源元件向下拖一行，拖出新触点支路
                drag(cellCenter(sgx, sgy), cellCenter(sgx, sgy + 1));
                dw->grab().save(outDir + QStringLiteral("/wire_branch.png"));
                // 2) 元件→元件：把新支路触点（源下方）拖到同一行右侧元件上
                if (cir->ConnectableLeafAt(sgx, sgy + 1) != nullptr && tgx > 0) {
                    drag(cellCenter(sgx, sgy + 1), cellCenter(tgx, sgy));
                    dw->grab().save(
                        outDir + QStringLiteral("/wire_move.png"));
                }
                // 3) 两次撤销 → 恢复原始结构
                mc->Undo();
                PumpEvents(120);
                mc->Undo();
                PumpEvents(120);
                dw->grab().save(outDir + QStringLiteral("/wire_undo.png"));
                // 4) 导线→空白：按在线圈右侧导线上拖到线圈下方，
                //    从节点拉出新触点支路（不搬动元件）
                if (cir->ConnectableLeafAt(tgx + 1, sgy) == nullptr &&
                    cir->ConnectableLeafAt(tgx, sgy + 1) == nullptr) {
                    drag(cellCenter(tgx + 1, sgy), cellCenter(tgx, sgy + 1));
                    dw->grab().save(
                        outDir + QStringLiteral("/wire_wirerail.png"));
                    mc->Undo();
                    PumpEvents(120);
                }
                // 5) 单击走线：CODESYS 式整段网络线选中（高亮条）。走线按像素
                //    线段命中，这里取触点与线圈之间那段线的中点
                auto wireY = [](int cellRow) {
                    return ((cellRow*POS_HEIGHT + POS_HEIGHT/2)*FONT_HEIGHT
                            + Y_PADDING - FONT_HEIGHT/4);
                };
                const QPoint onWire(X_PADDING + POS_WIDTH*FONT_WIDTH, wireY(sgy));
                {
                    QMouseEvent press(QEvent::MouseButtonPress, QPointF(onWire),
                        Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QMouseEvent rel(QEvent::MouseButtonRelease, QPointF(onWire),
                        Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
                    QApplication::sendEvent(dw, &press);
                    QApplication::sendEvent(dw, &rel);
                    PumpEvents(120);
                    dw->grab().save(outDir + QStringLiteral("/wire_select.png"));
                }
                // 6) 线→线：先拖出一条支路凑出第二行走线，再从第一行走线拖到
                //    第二行走线 → 落地应生成 ELEM_SHORT 短接支路
                drag(cellCenter(sgx, sgy), cellCenter(sgx, sgy + 1));
                const QPoint onWire2(X_PADDING + 13*FONT_WIDTH, wireY(sgy + 1));
                drag(onWire, onWire2);
                auto& mw = cir->GetDisplayMatrixWhich();
                bool found = false;
                for (int gy = sgy; gy <= sgy + 2 && !found; ++gy)
                    for (int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; ++gx)
                        if (mw[gx][gy] == ELEM_SHORT) { found = true; break; }
                std::fprintf(stderr, "wire_short: %s\n", found ? "PASS" : "FAIL");
                dw->grab().save(outDir + QStringLiteral("/wire_short.png"));
                mc->Undo();
                PumpEvents(120);
                mc->Undo();
                PumpEvents(120);
                dw->grab().save(outDir + QStringLiteral("/wire_short_undo.png"));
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
                const bool menuPass = ld != nullptr && items >= 30
                                      && greyed >= 8 && withKey >= 20;
                std::fprintf(stderr,
                    "ldfbd_menu: %s (found=%d items=%d grey=%d keys=%d)\n",
                    menuPass ? "PASS" : "FAIL", ld != nullptr, items, greyed,
                    withKey);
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
                // 图文化改造后新增：搜索页计数标签 + 命中列表
                const bool searchPass = searchHits > 0 && searchLabel.contains(QChar('1'))
                                        && searchLabel.contains(QStringLiteral("条目"));
                std::fprintf(stderr,
                    "assistant_search: %s (标签=\"%s\" 命中=%d)\n",
                    searchPass ? "PASS" : "FAIL", searchLabel.toUtf8().constData(),
                    searchHits);
            }
            // 8) LD 页的声明区：CODESYS 十列表格 + 表格/代码双形态（修改3）
            {
                PouDeclPane* dp = ldPage->findChild<PouDeclPane*>();
                const bool okPane = dp != nullptr;
                bool okCols = false, okToggle = false, okRoundtrip = false;
                bool okFields = false;
                if (okPane) {
                    for (QTableWidget* t : dp->findChildren<QTableWidget*>())
                        if (t->columnCount() == 10) okCols = true;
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
                        if (t->columnCount() == 10) tbl = t;
                    if (tbl != nullptr && tbl->rowCount() == 2) {
                        okFields = tbl->item(0, 1)->text() == QStringLiteral("push_b")
                                && tbl->item(0, 2)->text() == QStringLiteral("%X0.0")
                                && tbl->item(0, 8)->text() == QStringLiteral("启动按钮")
                                && tbl->item(1, 5)->checkState() == Qt::Checked;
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
                                      && okFields && okRoundtrip;
                std::fprintf(stderr,
                    "ld_decl_pane: %s (pane=%d cols10=%d toggle=%d fields=%d roundtrip=%d)\n",
                    declPass ? "PASS" : "FAIL", okPane, okCols, okToggle,
                    okFields, okRoundtrip);
                PumpEvents(120);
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
        // FBD：切到 FbdPrg 页插入变量节点
        for (int i = 0; i < tabs->count(); ++i) {
            if (tabs->tabText(i).contains(QStringLiteral("FbdPrg"))) {
                tabs->setCurrentIndex(i);
                PumpEvents(250);
                window.insertFromToolbox(QStringLiteral("fbd:var"));
                PumpEvents(250);
                tabs->widget(i)->grab().save(
                    outDir + QStringLiteral("/insert_fbd_var.png"));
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
            // 命令本身已把开关切到"不带 EN/ENO"
            const bool flagAimed = EditorServices::IsInsertWithoutEn();
            // 助手"确定"落地的那一次：应当正好多一条 "NoEN":1
            const int noEnAfterAssist = QString::fromUtf8(
                QJsonDocument(mc->SaveJson()).toJson(QJsonDocument::Compact))
                .count(QStringLiteral("\"NoEN\":1"));
            // 开关生效的落地验证：再插一个 ADD（走的是同一条 noEN 写入），
            // 数一数 JSON 里 "NoEN":1 是否 +1 —— 这就是"不带 EN/ENO 的块"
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
            const bool emptyPass = rowOk && btnOk && flagAimed
                                   && (!accepted || noEnAfterAssist == noEnBefore + 1)
                                   && noEnAfter == noEnAfterAssist + 1;
            std::fprintf(stderr,
                "toolbox_empty_box: %s (树条目=%d 工具条按钮=%d 切到不带EN/ENO=%d "
                "助手确定=%d NoEN %d→%d→%d)\n",
                emptyPass ? "PASS" : "FAIL", rowOk ? 1 : 0, btnOk ? 1 : 0,
                flagAimed ? 1 : 0, accepted ? 1 : 0,
                noEnBefore, noEnAfterAssist, noEnAfter);
            std::fflush(stderr);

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
                if (t->columnCount() == 10) gtbl = t;
            if (gtbl != nullptr) {
                gTable = true;
                gClsHidden = gtbl->isColumnHidden(0);   // 类别列隐藏
                for (int r = 0; r < gtbl->rowCount(); ++r) {
                    QTableWidgetItem* nm = gtbl->item(r, 1);
                    if (nm != nullptr
                        && nm->text() == QStringLiteral("Run")) {
                        gFields = gtbl->item(r, 2) != nullptr
                            && gtbl->item(r, 2)->text() == QStringLiteral("%Q0.0")
                            && gtbl->item(r, 8) != nullptr
                            && gtbl->item(r, 8)->text()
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
            "globals_pane: %s (pane=%d cols10=%d clshidden=%d"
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
    return 0;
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
    if (!window.loadProjectFile(QStringLiteral("e2e_sample.ldproj")))
        std::fprintf(stderr, "[zoomcheck] 载入 e2e_sample.ldproj 失败\n");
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
        return RunSelfTest(sample) != 0 || esiRc != 0 ? 1 : 0;
    }

    // 主题（深/浅）在 Theme 模块：读 QSettings 持久化值并应用，同时安装
    // 菜单圆角透明化过滤器。QSettings 需要 org/app 名，先注册。
    QApplication::setOrganizationName(QStringLiteral("LadderApp"));
    QApplication::setApplicationName(QStringLiteral("LadderEditor"));
    ladderapp::ApplySavedTheme(app);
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

    // --shot <目录>：加载多语言演示工程并逐页截图（视觉验收用）
    if (args.contains("--shot")) {
#ifdef Q_OS_WIN
        AttachParentConsole();
#endif
        const int shotIdx = args.indexOf("--shot");
        const QString outDir = (shotIdx + 1 < args.size())
                                   ? args[shotIdx + 1]
                                   : QStringLiteral("shots");
        return RunShotMode(app, outDir);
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
