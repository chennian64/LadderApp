// LadderApp 编辑器入口：
//   ladderEditor                 启动主窗口
//   ladderEditor --selftest [x]  无界面自检模式（见 SelfTest.h）
#include <QAbstractScrollArea>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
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
        s = SfcStep{}; s.id = "s3"; s.name = "Step3"; s.x = 200; s.y = 300;
        ch.steps.push_back(s);
        s = SfcStep{}; s.id = "s4"; s.name = "Step4"; s.x = 120; s.y = 440;
        ch.steps.push_back(s);
        SfcTransition t; t.id = "t0"; t.from = {"s0"}; t.to = {"s1"}; t.condition = "SX";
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
                {
                    QTimer closer;
                    closer.setSingleShot(true);
                    closer.setInterval(300);
                    QObject::connect(&closer, &QTimer::timeout, [&]() {
                        for (QWidget* w : QApplication::topLevelWidgets()) {
                            QDialog* d = qobject_cast<QDialog*>(w);
                            if (d == nullptr || !d->isVisible()) continue;
                            if (!d->windowTitle().contains("Insert Assistant"))
                                continue;
                            popped = true;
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
    // SFC 步编辑对话框：合成双击打开步图元（exec 是嵌套模态循环，用一次性
    // 定时器在循环里抓图、再 reject 掉）—— 动作表的第三列"时间"只有真开
    // 一次才看得见
    {
        QWidget* sfcPage = nullptr;
        if (tabs != nullptr) {
            for (int i = 0; i < tabs->count(); ++i)
                if (tabs->tabText(i).contains(QStringLiteral("SfcPrg")))
                    sfcPage = tabs->widget(i);
        }
        auto* view = (sfcPage != nullptr)
                         ? sfcPage->findChild<QGraphicsView*>() : nullptr;
        QGraphicsItem* stepItem = nullptr;
        if (view != nullptr && view->scene() != nullptr) {
            for (QGraphicsItem* it : view->scene()->items()) {
                auto* go = dynamic_cast<QGraphicsObject*>(it);
                if (go != nullptr
                    && QByteArray(go->metaObject()->className()) == "SfcStepItem") {
                    stepItem = it;
                    break;
                }
            }
        }
        bool dialogShot = false;
        bool selHit = false;
        bool hitAt = false;
        bool inView = false;
        QPoint vp;
        if (view != nullptr && stepItem != nullptr) {
            tabs->setCurrentWidget(sfcPage);
            PumpEvents(200);
            QTimer closer;
            closer.setSingleShot(true);
            closer.setInterval(250);
            QObject::connect(&closer, &QTimer::timeout, [&]() {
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
                d->grab().save(outDir + QStringLiteral("/sfc_step_dialog.png"));
                dialogShot = true;
                d->reject();
            });
            closer.start();
            // 目标步可能不在当前视口里（画布可滚动）：先居中，再算视口坐标，
            // 否则合成点击会落在空白处（命中不到图元 → 不选中 → 对话框不开）
            view->centerOn(stepItem);
            PumpEvents(80);
            vp = view->mapFromScene(
                stepItem->mapToScene(stepItem->boundingRect().center()));
            hitAt = (view->itemAt(vp) == stepItem);
            inView = view->viewport()->rect().contains(vp);
            for (int type : {QEvent::MouseButtonPress, QEvent::MouseButtonRelease,
                             QEvent::MouseButtonDblClick}) {
                QMouseEvent ev(static_cast<QEvent::Type>(type), QPointF(vp),
                               Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                QApplication::sendEvent(view, &ev);
            }
            selHit = stepItem->isSelected();
            PumpEvents(500);
        }
        std::fprintf(stderr,
                     "sfc_step_dialog: %s (page=%d view=%d item=%d in=%d hit=%d sel=%d vp=%d,%d)\n",
                     dialogShot ? "PASS" : "FAIL", sfcPage != nullptr,
                     view != nullptr, stepItem != nullptr, inView, hitAt, selHit,
                     vp.x(), vp.y());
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
        QWidget* ldPage = (tabs3 != nullptr && tabs3->count() > 0)
                              ? tabs3->widget(0) : nullptr;
        // LD 页外面套了"声明区 + 梯级"分栏：MainControl 是子控件
        auto* mc = ldPage ? ldPage->findChild<MainControl*>() : nullptr;
        if (mc != nullptr) {
            tabs3->setCurrentWidget(ldPage);
            PumpEvents(200);
            Circuit* cir = mc->GetCircuit();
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
