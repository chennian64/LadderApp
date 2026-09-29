//-----------------------------------------------------------------------------
// Copyright 2007 Jonathan Westhues
//
// This file is part of LDmicro.
// 
// LDmicro is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// 
// LDmicro is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// 
// You should have received a copy of the GNU General Public License
// along with LDmicro.  If not, see <http://www.gnu.org/licenses/>.
//------
//
// Common controls in the main window. The main window consists of the drawing
// area, where the ladder diagram is displayed, plus various controls for
// scrolling, I/O list, menus.
// Jonathan Westhues, Nov 2004
//-----------------------------------------------------------------------------
#include "linuxUI.h"
#include <typeinfo>
#include <stdio.h>
#include <stdlib.h>
#include <QKeySequence>
#include <QStatusBar>
#include "ldmicro.h"
#include <QTranslator>
#include "simulate.h"
#include "maincontrols.h"
#include "circuit.h"
#include "drawwindow.h"
#include "iolist.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QColor>
#include <QtSvg/QSvgRenderer>
#include <QtXml/QDomDocument>
#include <QGraphicsDropShadowEffect>

//-----------------------------------------------------------------------------
// ST_CALL 可调用 POU 目录（见 maincontrols.h）。编辑器在 ST 源变更后注入；
// 对话框与菜单插入逻辑只读。
//-----------------------------------------------------------------------------
static QList<StCallPouInfo> _stCallCatalog;
void EditorServices::SetStCallCatalog(const QList<StCallPouInfo>& cat) { _stCallCatalog = cat; }
QList<StCallPouInfo> EditorServices::GetStCallCatalog() { return _stCallCatalog; }

//-----------------------------------------------------------------------------
// 插入运算框 EN/ENO 选择（工具箱复选框设置；Circuit::AddMath/AddCmp/AddMove 读取）
//-----------------------------------------------------------------------------
static bool _insertWithoutEn = false;
void EditorServices::SetInsertWithoutEn(bool on) { _insertWithoutEn = on; }
bool EditorServices::IsInsertWithoutEn() { return _insertWithoutEn; }
//-----------------------------------------------------------------------------
// Create the top-level menu bar for the main window. Mostly static, but we
// create the "select processor" menu from the list in mcutable.h dynamically.
//-----------------------------------------------------------------------------
MenuPtr MainControl::MakeMainWindowMenus(void)
{
    MenuPtr  TimersMenu = new QMenu(QObject::tr("&Timers"),this);
    MenuPtr  CountersMenu = new QMenu(QObject::tr("C&ounters"),this);
    MenuPtr  ComparisonMenu = new QMenu(QObject::tr("Com&parison Operators"),this);
    
    ArithmeticMenu = new QMenu(QObject::tr("A&rithmetic Operators"),this);
    //int i;
    // Creating various menus
    FileMenu        = new QMenu(QObject::tr("&File"), this);
    EditMenu        = new QMenu(QObject::tr("&Edit"), this);
    InstructionMenu = new QMenu(QObject::tr("&Instructions"), this);
    SimulateMenu    = new QMenu(QObject::tr("&Simulate"), this);
    UiPort::SetMenuBackgroundBlur(ArithmeticMenu);
    UiPort::SetMenuBackgroundBlur(FileMenu);
    UiPort::SetMenuBackgroundBlur(InstructionMenu);
    UiPort::SetMenuBackgroundBlur(EditMenu);
    UiPort::SetMenuBackgroundBlur(SimulateMenu);
    UiPort::SetMenuBackgroundBlur(TimersMenu);
    UiPort::SetMenuBackgroundBlur(CountersMenu);
    UiPort::SetMenuBackgroundBlur(ComparisonMenu);
    // Creating labels for File Menu
    NewMenu = new QAction(QObject::tr("&New"), this);
    NewMenu->setShortcuts(QKeySequence::New);
    OpenMenu = new QAction(QObject::tr("&Open"), this);
    OpenMenu->setShortcuts(QKeySequence::Open);
    SaveMenu = new QAction(QObject::tr("&Save"), this);
    SaveMenu->setShortcuts(QKeySequence::Save);
    SaveAsMenu = new QAction(QObject::tr("&Save As"), this);
    SaveAsMenu->setShortcuts(QKeySequence::SaveAs);
    ExitMenu = new QAction(QObject::tr("&Exit"), this);

    // Appending menu items (labels) to File menu and adding separators
    FileMenu->addAction(NewMenu);
    FileMenu->addAction(OpenMenu);
    FileMenu->addAction(SaveMenu);
    FileMenu->addAction(SaveAsMenu);
    FileMenu->addSeparator();
    //FileMenu->addAction(ExportMenu);
    FileMenu->addSeparator();
    FileMenu->addAction(ExitMenu);

    // Creating labels for Edit Menu
    UndoMenu = new QAction(QObject::tr("&Undo"), this);
    UndoMenu->setShortcuts(QKeySequence::Undo);
    RedoMenu = new QAction(QObject::tr("&Redo"), this);
    RedoMenu->setShortcuts(QKeySequence::Redo);
    InsertRungBeforeMenu = new QAction(QObject::tr("&Insert Rung Before"), this);
    InsertRungBeforeMenu->setShortcut(QKeySequence(Qt::SHIFT + Qt::Key_6));
    InsertRungAfterMenu = new QAction(QObject::tr("&Insert Rung After"), this);
    InsertRungAfterMenu->setShortcut(QKeySequence(Qt::SHIFT + Qt::Key_V));
    PushRungUpMenu = new QAction(QObject::tr("&Move Selected Rung Up"), this);
    PushRungUpMenu->setShortcut(QKeySequence(Qt::SHIFT + Qt::Key_Up));
    PushRungDownMenu = new QAction(QObject::tr("&Move Selected Rung Down"), this);
    PushRungDownMenu->setShortcut(QKeySequence(Qt::SHIFT + Qt::Key_Down));
    DeleteElementMenu = new QAction(QObject::tr("&Delete Selected Element"), this);
    DeleteElementMenu->setShortcut(QKeySequence(Qt::Key_Delete));
    DeleteRungMenu = new QAction(QObject::tr("&Delete Rung"), this);
    DeleteRungMenu->setShortcut(QKeySequence(Qt::SHIFT + Qt::Key_Delete));

    CopyElementMenu = new QAction(QObject::tr("&Copy Element"), this);
    CopyElementMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_C));
    MoveElementMenu = new QAction(QObject::tr("&Move Element"), this);
    MoveElementMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_X));
    PasteElementMenu = new QAction(QObject::tr("&Paste Element"), this);
    PasteElementMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_V));

    CopyRungMenu = new QAction(QObject::tr("&Copy Rung"), this);
    MoveRungMenu = new QAction(QObject::tr("&Move Rung"), this);
    PasteRungMenu = new QAction(QObject::tr("&Paste Rung"), this);
    AddToParentMenu = new QAction(QObject::tr("&Add To Parent"), this);
    AddToParentMenu->setCheckable(true);
    // Appending menu items to Edit menu and adding separators
    EditMenu->addAction(UndoMenu);
    EditMenu->addAction(RedoMenu);
    EditMenu->addSeparator();
    EditMenu->addAction(InsertRungBeforeMenu);
    EditMenu->addAction(InsertRungAfterMenu);
    EditMenu->addAction(PushRungUpMenu);
    EditMenu->addAction(PushRungDownMenu);
    EditMenu->addSeparator();
    EditMenu->addAction(DeleteElementMenu);
    EditMenu->addAction(DeleteRungMenu);
    EditMenu->addAction(CopyElementMenu);
    EditMenu->addAction(CopyRungMenu);
    EditMenu->addAction(MoveElementMenu);
    EditMenu->addAction(MoveRungMenu);
    EditMenu->addAction(PasteElementMenu);
    EditMenu->addAction(PasteRungMenu);
    EditMenu->addAction(AddToParentMenu);
    InsertCommentMenu = new QAction(QObject::tr("&Insert Comment"), this);
    InsertCommentMenu->setShortcut(QKeySequence(Qt::Key_Semicolon));
    InsertContactsMenu = new QAction(QObject::tr("&Insert Contacts"), this);
    InsertContactsMenu->setShortcut(QKeySequence(Qt::Key_C));
    InsertOsrMenu = new QAction(QObject::tr("&Insert OSR (One Shot Rising)"), this);
    InsertOsrMenu->setShortcut(QKeySequence(Qt::Key_Slash));
    InsertOsfMenu = new QAction(QObject::tr("&Insert OSF (One Shot Falling)"), this);
    InsertOsfMenu->setShortcut(QKeySequence(Qt::Key_Backslash));
    InsertTonMenu = new QAction(QObject::tr("&Insert TON (Delayed Turn On)"), this);
    InsertTonMenu->setShortcut(QKeySequence(Qt::Key_O));
    InsertTofMenu = new QAction(QObject::tr("&Insert TOF (Delayed Turn Off)"), this);
    InsertTofMenu->setShortcut(QKeySequence(Qt::Key_F));
    InsertRtoMenu = new QAction(QObject::tr("&Insert RTO (Retentive Delayed Turn On)"),
        this);
    InsertRtoMenu->setShortcut(QKeySequence(Qt::Key_T));
    InsertCtuMenu = new QAction(QObject::tr("&Insert CTU (Count Up)"), this);
    InsertCtuMenu->setShortcut(QKeySequence(Qt::Key_U));
    InsertCtdMenu = new QAction(QObject::tr("&Insert CTD (Count Down)"), this);
    InsertCtdMenu->setShortcut(QKeySequence(Qt::Key_I));
    InsertCtcMenu = new QAction(QObject::tr("&Insert CTC (Count Circular)"), this);
    InsertCtcMenu->setShortcut(QKeySequence(Qt::Key_J));
    InsertEquMenu = new QAction(QObject::tr("&Insert EQU (Compare for Equals)"), this);
    InsertEquMenu->setShortcut(QKeySequence(Qt::Key_Equal));
    InsertNeqMenu = new QAction(QObject::tr("&Insert NEQ (Compare for Not Equals)"),
        this);
    InsertGrtMenu = new QAction(QObject::tr("&Insert GRT (Compare for Greater Than)"),
        this);
    InsertGrtMenu->setShortcut(QKeySequence(Qt::Key_Greater));
    InsertGeqMenu = new QAction(
        QObject::tr("&Insert GEQ (Compare for Greater Than or Equal)"), this);
    InsertGeqMenu->setShortcut(QKeySequence(Qt::Key_Period));
    InsertLesMenu = new QAction(
        QObject::tr("&Insert LES (Compare for Less Than)"), this);
    InsertLesMenu->setShortcut(QKeySequence(Qt::Key_Less));
    InsertLeqMenu = new QAction(
        QObject::tr("&Insert LEQ (Compare for Less Than or Equal)"), this);
    InsertLeqMenu->setShortcut(QKeySequence(Qt::Key_Comma));
    InsertRangeMenu = new QAction(
        QObject::tr("&Insert RANGE(Compare for in range)"), this);
    InsertRangeMenu->setShortcut(QKeySequence(Qt::Key_K));
    InsertCoilMenu = new QAction(QObject::tr("&Insert Coil"), this);
    InsertCoilMenu->setShortcut(QKeySequence(Qt::Key_L));
    InsertResMenu = new QAction(QObject::tr("&Insert RES (Counter/RTO Reset)"), this);
    InsertRsMenu = new QAction(QObject::tr("Insert &RS (Set/Reset Flip-flop)"), this);
    InsertResMenu->setShortcut(QKeySequence(Qt::Key_E));
    InsertMovMenu = new QAction(QObject::tr("&Insert MOV (Move)"), this);
    InsertMovMenu->setShortcut(QKeySequence(Qt::Key_M));
    InsertAddMenu = new QAction(QObject::tr("&Insert ADD (64-bit Integer Add)"), this);
    InsertAddMenu->setShortcut(QKeySequence(Qt::Key_Plus));
    InsertSubMenu = new QAction(
        QObject::tr("&Insert SUB (64-bit Integer Subtract)"), this);
    InsertSubMenu->setShortcut(QKeySequence(Qt::Key_Minus));
    InsertMulMenu = new QAction(
        QObject::tr("&Insert MUL (64-bit Integer Multiply)"), this);
    InsertMulMenu->setShortcut(QKeySequence(Qt::Key_Asterisk));
    InsertDivMenu = new QAction(
        QObject::tr("&Insert DIV (64-bit Integer Division)"), this);
    InsertDivMenu->setShortcut(QKeySequence(Qt::Key_D));
    InsertAndMenu = new QAction(QObject::tr("&Insert AND (64-bit Integer And)"), this);
    InsertAndMenu->setShortcut(QKeySequence(Qt::Key_Ampersand));
    InsertOrMenu = new QAction(
        QObject::tr("&Insert OR (64-bit Integer OR)"), this);
    InsertOrMenu->setShortcut(QKeySequence(Qt::Key_Bar));
    InsertXorMenu = new QAction(
        QObject::tr("&Insert XOR (64-bit Integer XOR)"), this);
    InsertXorMenu->setShortcut(QKeySequence(Qt::Key_AsciiCircum));
    InsertNotMenu = new QAction(
        QObject::tr("&Insert NOT (64-bit Integer NOT)"), this);
    InsertNotMenu->setShortcut(QKeySequence(Qt::Key_Exclam));
    InsertModMenu = new QAction(
        QObject::tr("&Insert MOD (64-bit Integer Module)"), this);
    InsertModMenu->setShortcut(QKeySequence(Qt::Key_Percent));
    InsertNegMenu = new QAction(
        QObject::tr("&Insert NEG (64-bit Integer Negated)"), this);
    InsertNegMenu->setShortcut(QKeySequence(Qt::Key_AsciiTilde));
    InsertShlMenu = new QAction(
        QObject::tr("&Insert SHL (64-bit Integer SHL)"), this);
    InsertShrMenu = new QAction(
        QObject::tr("&Insert SHR (64-bit Integer SHR)"), this);
    InsertRolMenu = new QAction(
        QObject::tr("&Insert ROL (64-bit Integer ROL)"), this);
    InsertRorMenu = new QAction(
        QObject::tr("&Insert ROR (64-bit Integer ROR)"), this);
    InsertShiftRegMenu = new QAction(QObject::tr("&Insert Shift Register"), this);
    InsertLutMenu = new QAction(QObject::tr("&Insert Look-Up Table"), this);
    InsertServoMoveMenu = new QAction(QObject::tr("&Insert SERVO_MOVE (Move Axis)"), this);
    InsertServoHomeMenu = new QAction(QObject::tr("&Insert SERVO_HOME (Home Axis)"), this);
    InsertServoEnableMenu = new QAction(QObject::tr("&Insert SERVO_ENABLE (Enable Axis)"), this);
    InsertServoJogMenu = new QAction(QObject::tr("&Insert SERVO_JOG (Jog Axis)"), this);
    InsertServoStopMenu = new QAction(QObject::tr("&Insert SERVO_STOP (Stop Axis)"), this);
    InsertStCallMenu = new QAction(QObject::tr("&Insert ST_CALL (Call FB/Function)"), this);
    StCallAddInputMenu = new QAction(QObject::tr("Add &Input Contact to Box (add input branch)"), this);
    StCallAddInputMenu->setShortcut(QKeySequence(Qt::Key_B));
    ServoMenu = new QMenu(QObject::tr("&Motion (Servo)"), this);
    MakeNormalMenu = new QAction(QObject::tr("&Make Normal"), this);
    MakeNormalMenu->setShortcut(QKeySequence(Qt::Key_A));
    NegateMenu = new QAction(QObject::tr("&Make Negated"), this);
    NegateMenu->setShortcut(QKeySequence(Qt::Key_N));
    MakeRisingMenu = new QAction(QObject::tr("&Make Rising"), this);
    MakeRisingMenu->setShortcut(QKeySequence(Qt::Key_P));
    MakeFallingMenu = new QAction(QObject::tr("&Make Falling"), this);
    MakeFallingMenu->setShortcut(QKeySequence(Qt::Key_G));
    MakeSetOnlyMenu = new QAction(QObject::tr("&Make Set-Only"), this);
    MakeSetOnlyMenu->setShortcut(QKeySequence(Qt::Key_S));
    MakeResetOnlyMenu = new QAction(QObject::tr("&Make Reset-Only"), this);
    MakeResetOnlyMenu->setShortcut(QKeySequence(Qt::Key_R));

    // Appending menu items to Instruction menu and adding separators
    InstructionMenu->addAction(InsertCommentMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(InsertContactsMenu);
    InstructionMenu->addAction(InsertCoilMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(InsertOsrMenu);
    InstructionMenu->addAction(InsertOsfMenu);
    InstructionMenu->addSeparator();

    TimersMenu->addAction(InsertTonMenu);
    TimersMenu->addAction(InsertTofMenu);
    TimersMenu->addAction(InsertRtoMenu);
    InstructionMenu->addMenu(TimersMenu);
    InstructionMenu->addAction(InsertResMenu);
    InstructionMenu->addAction(InsertRsMenu);
    InstructionMenu->addSeparator();

    CountersMenu->addAction(InsertCtuMenu);
    CountersMenu->addAction(InsertCtdMenu);
    CountersMenu->addAction(InsertCtcMenu);
    InstructionMenu->addMenu(CountersMenu);
    InstructionMenu->addSeparator();
    ComparisonMenu->addAction(InsertEquMenu);
    ComparisonMenu->addAction(InsertNeqMenu);
    ComparisonMenu->addAction(InsertGrtMenu);
    ComparisonMenu->addAction(InsertGeqMenu);
    ComparisonMenu->addAction(InsertLesMenu);
    ComparisonMenu->addAction(InsertLeqMenu);
    ComparisonMenu->addAction(InsertRangeMenu);
    InstructionMenu->addMenu(ComparisonMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(InsertMovMenu);
    ArithmeticMenu->addAction(InsertAddMenu);
    ArithmeticMenu->addAction(InsertSubMenu);
    ArithmeticMenu->addAction(InsertMulMenu);
    ArithmeticMenu->addAction(InsertDivMenu);
    ArithmeticMenu->addAction(InsertAndMenu);
    ArithmeticMenu->addAction(InsertOrMenu);
    ArithmeticMenu->addAction(InsertXorMenu);
    ArithmeticMenu->addAction(InsertNotMenu);
    ArithmeticMenu->addAction(InsertNegMenu);
    ArithmeticMenu->addAction(InsertModMenu);
    ArithmeticMenu->addAction(InsertShlMenu);
    ArithmeticMenu->addAction(InsertShrMenu);
    ArithmeticMenu->addAction(InsertRolMenu);
    ArithmeticMenu->addAction(InsertRorMenu);

    InstructionMenu->addMenu(ArithmeticMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(InsertShiftRegMenu);
    InstructionMenu->addAction(InsertLutMenu);
    InstructionMenu->addSeparator();
    ServoMenu->addAction(InsertServoMoveMenu);
    ServoMenu->addAction(InsertServoHomeMenu);
    ServoMenu->addAction(InsertServoEnableMenu);
    ServoMenu->addAction(InsertServoJogMenu);
    ServoMenu->addAction(InsertServoStopMenu);
    InstructionMenu->addMenu(ServoMenu);
    InstructionMenu->addAction(InsertStCallMenu);
    InstructionMenu->addAction(StCallAddInputMenu);
    InstructionMenu->addSeparator();
    InstructionMenu->addAction(MakeNormalMenu);
    InstructionMenu->addAction(NegateMenu);
    InstructionMenu->addAction(MakeRisingMenu);
    InstructionMenu->addAction(MakeFallingMenu);
    InstructionMenu->addAction(MakeSetOnlyMenu);
    InstructionMenu->addAction(MakeResetOnlyMenu);
    // Creating labels for Simulation Menu
    SimulationModeMenu = new QAction(QObject::tr("&Simulation Mode"), this);
    SimulationModeMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_M));
    StartSimulationMenu = new QAction(QObject::tr("&Start Real-Time Simulation"), this);
    StartSimulationMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_R));
    StopSimulationMenu = new QAction(QObject::tr("&Halt Simulation"), this);
    StopSimulationMenu->setShortcut(QKeySequence(Qt::CTRL + Qt::Key_H));
    SingleCycleMenu = new QAction(QObject::tr("&Single Cycle"), this);
    SingleCycleMenu->setShortcut(QKeySequence(Qt::Key_Space));
    // Appending menu items to Simulate menu and adding separators
    SimulateMenu->addAction(SimulationModeMenu);
    SimulateMenu->addAction(StartSimulationMenu);
    SimulateMenu->addAction(StopSimulationMenu);
    SimulateMenu->addAction(SingleCycleMenu);
    SimulateMenu->addSeparator();

    // Appending the menu item to the menu bar
    MainMenu->addMenu(FileMenu);
    BuildLdFbdMenu();
    MainMenu->addMenu(EditMenu);
    MainMenu->addMenu(InstructionMenu);
    MainMenu->addMenu(SimulateMenu);
    return FileMenu;
}

//-----------------------------------------------------------------------------
// CODESYS 的 "LD/FBD" 菜单：条目与顺序照抄截图，快捷键照抄 CODESYS。
// 四类例外：
//   * 引擎里没有对应概念（标签/跳转/返回/分支起点/并行运算块/执行块/输出连接）
//     的条目摆灰，并在 tooltip 里说明原因，不摆假命令；
//   * 与 File/Edit/Simulate 已有 Ctrl 键冲突的（Ctrl+O 打开、Ctrl+N 新建、
//     Ctrl+R 启动仿真、Ctrl+M 仿真模式），只留菜单项不设快捷键；
//   * 命令一律走 ProcessMenu，与工具栏/右键菜单同一落地函数。
//-----------------------------------------------------------------------------
void MainControl::BuildLdFbdMenu()
{
    LdFbdMenu = new QMenu(QObject::tr("&LD/FBD"), this);

    // 有对应命令的：接 ProcessMenu（与工具栏/右键菜单同一落地路径）
    const auto ok = [this](const QString& t, int code, const QKeySequence& k) {
        QAction* a = LdFbdMenu->addAction(t);
        if(!k.isEmpty()) a->setShortcut(k);
        connect(a, &QAction::triggered, this, [this, code] { ProcessMenu(code); });
    };
    // 引擎里没有对应概念的：照 CODESYS 摆出来但置灰，tooltip 说清为什么
    const auto no = [this](const QString& t, const char* why,
                           const QKeySequence& k = QKeySequence()) {
        QAction* a = LdFbdMenu->addAction(t);
        if(!k.isEmpty()) a->setShortcut(k);   // 置灰项的快捷键不会生效，纯展示
        a->setEnabled(false);
        a->setToolTip(QString::fromUtf8(why));
    };
    const QKeySequence N;                    // 与既有命令抢键的项：不给快捷键
    const auto sub = [this](const QString& t) {
        QMenu* m = LdFbdMenu->addMenu(t);
        return m;
    };
    const auto subOk = [this](QMenu* m, const QString& t, int code,
                              const QKeySequence& k) {
        QAction* a = m->addAction(t);
        if(!k.isEmpty()) a->setShortcut(k);
        connect(a, &QAction::triggered, this, [this, code] { ProcessMenu(code); });
    };

    ok(QObject::tr("Insert Network"), MNU_INSERT_RUNG_BEFORE, QKeySequence(QStringLiteral("Ctrl+I")));
    ok(QObject::tr("Insert Network Below"), MNU_INSERT_RUNG_AFTER, QKeySequence(QStringLiteral("Ctrl+T")));
    // CODESYS 的 Ctrl+O 已被"打开工程"占用
    ok(QObject::tr("Toggle Network Comment"), MNU_RUNG_TOGGLE_COMMENT, N);
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Insert Box Operation"), MNU_INSERT_BOX, QKeySequence(QStringLiteral("Ctrl+B")));
    ok(QObject::tr("Insert Empty Box Operation"), MNU_INSERT_EMPTY_BOX, QKeySequence(QStringLiteral("Ctrl+Shift+B")));
    ok(QObject::tr("Insert Box Operation with EN/ENO"), MNU_INSERT_BOX_ENENO, QKeySequence(QStringLiteral("Ctrl+Shift+E")));
    no(QObject::tr("Insert Empty Box Operation with EN/ENO"),
       "运算块的 EN/ENO 只有一维开关，无此独立形态", N);
    no(QObject::tr("Insert Parallel Box Below"),
       "并联支路用“插入分支/并联触点”", QKeySequence(QStringLiteral("Ctrl+Shift+N")));
    no(QObject::tr("Insert Parallel EnEn Box Below"),
       "同上", N);
    no(QObject::tr("Insert Execution Box"),
       "执行块与运算块在本梯级模型里是同一种元素", QKeySequence(QStringLiteral("Ctrl+Shift+X")));
    ok(QObject::tr("Add Input"), MNU_ST_CALL_ADD_INPUT, QKeySequence(QStringLiteral("Ctrl+Q")));
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Insert Coil"), MNU_INSERT_COIL, QKeySequence(QStringLiteral("Ctrl+Shift+A")));
    ok(QObject::tr("Insert Set Coil"), MNU_INSERT_COIL_S, QKeySequence(QStringLiteral("Ctrl+Shift+S")));
    // CODESYS 的 Ctrl+R 已被"启动仿真"占用，这里用 Ctrl+Shift+R
    ok(QObject::tr("Insert Reset Coil"), MNU_INSERT_COIL_R, QKeySequence(QStringLiteral("Ctrl+Shift+R")));
    ok(QObject::tr("Insert Jump"), MNU_INSERT_JMP, QKeySequence(QStringLiteral("Ctrl+L")));
    ok(QObject::tr("Insert Label"), MNU_INSERT_LBL, N);
    ok(QObject::tr("Insert Return"), MNU_INSERT_RET, QKeySequence(QStringLiteral("Ctrl+Shift+Y")));
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Insert Contact"), MNU_INSERT_CONTACTS, QKeySequence(QStringLiteral("Ctrl+K")));
    ok(QObject::tr("Insert Negated Contact"), MNU_INSERT_CONTACTS_N, QKeySequence(QStringLiteral("Ctrl+Shift+W")));
    // CODESYS 的 Ctrl+R 已被"启动仿真"占用
    ok(QObject::tr("Insert Parallel Contact Below"), MNU_INSERT_PARALLEL_CONTACT_DOWN, N);
    ok(QObject::tr("Insert Parallel Contact Above"), MNU_INSERT_PARALLEL_CONTACT_UP, QKeySequence(QStringLiteral("Ctrl+P")));
    LdFbdMenu->addSeparator();

    // CODESYS 的 Ctrl+N 已被"新建工程"占用
    ok(QObject::tr("Negate"), MNU_NEGATE, N);
    {
        QMenu* m = sub(QObject::tr("Edge Detection"));
        m->setToolTipsVisible(true);
        subOk(m, QObject::tr("Rising Edge"), MNU_MAKE_RISING, QKeySequence(QStringLiteral("Ctrl+E")));
        subOk(m, QObject::tr("Falling Edge"), MNU_MAKE_FALLING, N);
        subOk(m, QObject::tr("No Edge Detection"), MNU_MAKE_NORMAL, N);
    }
    {
        QMenu* m = sub(QObject::tr("Set/Reset"));
        subOk(m, QObject::tr("Set Only"), MNU_MAKE_SET_ONLY, N);
        subOk(m, QObject::tr("Reset Only"), MNU_MAKE_RESET_ONLY, N);
        subOk(m, QObject::tr("Normal"), MNU_MAKE_NORMAL, N);
    }
    no(QObject::tr("Set Output Connection"),
       "输出连接在指令盒的输出引脚上直接改", QKeySequence(QStringLiteral("Ctrl+W")));
    ok(QObject::tr("Insert Branch"), MNU_INSERT_BRANCH, QKeySequence(QStringLiteral("Ctrl+Shift+V")));
    ok(QObject::tr("Insert Branch Above"), MNU_INSERT_BRANCH_ABOVE, QKeySequence(QStringLiteral("Ctrl+Shift+M")));
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Update Parameters"), MNU_UPDATE_STCALL_PARAMS, QKeySequence(QStringLiteral("Ctrl+U")));
    ok(QObject::tr("Delete Unused FB Parameters"), MNU_PRUNE_STCALL_PARAMS, QKeySequence(QStringLiteral("Ctrl+Del")));
    LdFbdMenu->addSeparator();

    ok(QObject::tr("Go To..."), MNU_RUNG_GOTO, QKeySequence(QStringLiteral("Ctrl+Shift+G")));
    ok(QObject::tr("Edit Operand Comment"), MNU_EDIT_OPERAND_COMMENT, QKeySequence(QStringLiteral("Ctrl+J")));
    ok(QObject::tr("Edit Network Title"), MNU_RUNG_EDIT_TITLE, QKeySequence(QStringLiteral("Ctrl+Shift+T")));
    ok(QObject::tr("Edit Network Comment"), MNU_RUNG_EDIT_COMMENT, QKeySequence(QStringLiteral("Ctrl+Shift+C")));
    no(QObject::tr("Set Branch Start"),
       "支路起点由拉线决定，无独立命令", QKeySequence(QStringLiteral("Ctrl+D")));
    no(QObject::tr("Toggle Parallel Mode"),
       "本梯级模型无并行编辑模式", N);
    MainMenu->addMenu(LdFbdMenu);
}
static QTranslator translate;
static bool translateInstalled=false;
void MainControl::LoadLang(void)
{
    Configuration config;
    auto lang=config.getString("language");
    if(lang=="chisim"){
        if(!translateInstalled){  // 多实例共享同一静态翻译器，只装一次
            if(translate.load(":/cn.qm")){
                qApp->installTranslator(&translate);
                translateInstalled=true;
            }
        }
    }else if(translateInstalled){
        qApp->removeTranslator(&translate);
        translateInstalled=false;
    }
}
//-----------------------------------------------------------------------------
// Create the standard Windows controls used in the main window: a Listview
// for the I/O list, and a status bar for settings.
//-----------------------------------------------------------------------------
void MainControl::MakeMainWindowControls(void)
{
    QVBoxLayout* PackBoxMenu = new QVBoxLayout;
    QSplitter *splitter = new QSplitter(Qt::Orientation::Vertical);
    setLayout(PackBoxMenu);
    PackBoxMenu->setMenuBar(MainMenu);
    IoList = new QTreeWidget();
    IoList->setColumnCount(IO_COLUMN_COUNT);
    IoList->setSelectionMode(QAbstractItemView::SingleSelection);
    QStringList ColumnNames = {QObject::tr("Name"),
            QObject::tr("Display"),
            QObject::tr("Type"),
            QObject::tr("State"),
            QObject::tr("HEX"),
            QObject::tr("BIN")};
    IoList->setHeaderLabels(ColumnNames);
    IoList->setColumnWidth(4,200);
    IoList->setColumnWidth(5,200);
    _drawWindow->setAutoFillBackground(true);
    QSize DWSize;
    Scrollbar = new QScrollArea();
    Scrollbar->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    Scrollbar->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOn);
    Scrollbar->setFocusPolicy(Qt::NoFocus);
    DWSize.setHeight(height() - IoListHeight);
    DWSize.setWidth(width());
    _drawWindow->setMinimumHeight(100);
    Scrollbar->resize(DWSize);
    Scrollbar->setWidget(_drawWindow);
    PackBoxMenu->setSpacing(3);
    PackBoxMenu->setContentsMargins(10,0,10,0);
    PackBoxMenu->addWidget(EasyAccessTool);
    splitter->addWidget(Scrollbar);
    DWSize.setWidth(width() -
        (Scrollbar->sizeHint().width()+ sizeHint().width()));
    _drawWindow->resize(DWSize);
    DWSize.setHeight(IoListHeight);
    IoList->resize(DWSize);
    splitter->addWidget(IoList);
    MainStatusBar = new QStatusBar(this);
    PackBoxMenu->addWidget(splitter);
    for(int i = 0; i<3;i++)
    {
        StatusBar[i] = new QLabel(MainStatusBar);
        StatusBar[i]->setText(QObject::tr("LDDiagram Started"));
        MainStatusBar->addPermanentWidget(StatusBar[i], 1);
    }
    PackBoxMenu->addWidget(MainStatusBar);
}

//-----------------------------------------------------------------------------
// Adjust the size and visibility of the scrollbars as necessary, either due
// to a change in the size of the program or a change in the size of the
// window.
//-----------------------------------------------------------------------------
/*void RefreshScrollbars(void)
{
}*/

//-----------------------------------------------------------------------------
// Set up the title bar text for the main window; indicate whether we are in
// simulation or editing mode, and indicate the filename.
//-----------------------------------------------------------------------------
void MainControl::UpdateMainWindowTitleBar(void)
{
    QString line;
    if(_simulate->IsInSimulateMode()){
        if(RealTimeSimulationRunning){
            line=QObject::tr("LDDiagram - Simulation (Running)");
        }else{
            line=QObject::tr("LDDiagram - Simulation (Stopped)");
        }
    }else if(_fromLD){
        line=QObject::tr("LDDiagram - Simulation (Running)");
    }else{
        line=QObject::tr("LDDiagram - Program Editor");
    }
    if(strlen(CurrentSaveFile)>0){
        line+=QString(" - %1").arg(CurrentSaveFile);
        if(ProgramChangedNotSaved){
            line+=QObject::tr(" - (not yet saved)");
        }
    }else{
        line+=QObject::tr(" - (not yet saved)");
    }
    setWindowTitle(line);
    auto parent=qobject_cast<QWidget*>(property("MainDialog").value<QObject*>());
    if(parent!=nullptr){
        parent->setWindowTitle(line);
    }
}

//-----------------------------------------------------------------------------
// Set the enabled state of the logic menu items to reflect where we are on
// the schematic (e.g. can't insert two coils in series).
//-----------------------------------------------------------------------------
void MainControl::SetMenusEnabled(BOOL canNegate, BOOL canNormal, BOOL canRising,BOOL canFalling,
                     BOOL canResetOnly,BOOL canSetOnly, BOOL canDelete, BOOL canInsertEnd,
                     BOOL canInsertOther,BOOL canPushDown, BOOL canPushUp, BOOL canInsertComment)
{
    UiPort::EnableMenuItemQ(EditMenu, PushRungUpMenu,
        canPushUp ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(EditMenu, PushRungDownMenu,
        canPushDown ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(EditMenu, DeleteRungMenu,
        (_plc->numRungs > 1) ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);

    UiPort::EnableMenuItemQ(InstructionMenu, NegateMenu,
        canNegate ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeNormalMenu,
        canNormal ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeRisingMenu,
        canRising ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeFallingMenu,
        canFalling ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeResetOnlyMenu,
        canResetOnly ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(InstructionMenu, MakeSetOnlyMenu,
        canSetOnly ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);

    UiPort::EnableMenuItemQ(InstructionMenu, InsertCommentMenu,
        canInsertComment ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);

    UiPort::EnableMenuItemQ(EditMenu, DeleteElementMenu,
        canDelete ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);

    int t;
    t = canInsertEnd ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ;
    UiPort::EnableMenuItemQ(InstructionMenu, InsertCoilMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertResMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRsMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertMovMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, ArithmeticMenu, t);

    UiPort::EnableMenuItemQ(InstructionMenu, InsertAddMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertSubMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertMulMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertDivMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertAndMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertOrMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertXorMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertNotMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertNegMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertModMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertShlMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertShrMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRolMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRorMenu, t);

    UiPort::EnableMenuItemQ(InstructionMenu, InsertCtcMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertShiftRegMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertLutMenu, t);

    // Disable tool buttons along with menus
    UiPort::EnableMenuItemQ(nullptr, CoilBtn, t);
    UiPort::EnableMenuItemQ(nullptr, NegCoilBtn, t);
    UiPort::EnableMenuItemQ(nullptr, SetCoilBtn, t);
    UiPort::EnableMenuItemQ(nullptr, ResetCoilBtn, t);
    UiPort::EnableMenuItemQ(nullptr, RsBtn, t);
    UiPort::EnableMenuItemQ(nullptr, MovBtn, t);
    UiPort::EnableMenuItemQ(nullptr, ShlBtn, t);
    UiPort::EnableMenuItemQ(nullptr, AddBtn, t);
    UiPort::EnableMenuItemQ(nullptr, SubBtn, t);
    UiPort::EnableMenuItemQ(nullptr, MulBtn, t);
    UiPort::EnableMenuItemQ(nullptr, DivBtn, t);

    t = canInsertOther ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ;
    UiPort::EnableMenuItemQ(InstructionMenu, InsertTonMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertTofMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertOsrMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertOsfMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRtoMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertContactsMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertCtuMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertCtdMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertEquMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertNeqMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertGrtMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertGeqMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertLesMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertLeqMenu, t);
    UiPort::EnableMenuItemQ(InstructionMenu, InsertRangeMenu, t);
    UiPort::EnableMenuItemQ(nullptr, ContactBtn, t);
    UiPort::EnableMenuItemQ(nullptr, NegContactBtn, t);
    UiPort::EnableMenuItemQ(nullptr, RisingContactBtn, t);
    UiPort::EnableMenuItemQ(nullptr, FallingContactBtn, t);
    UiPort::EnableMenuItemQ(nullptr, TonBtn, t);
    UiPort::EnableMenuItemQ(nullptr, TofBtn, t);
    UiPort::EnableMenuItemQ(nullptr, CtuBtn, t);
    UiPort::EnableMenuItemQ(nullptr, CtdBtn, t);
    UiPort::EnableMenuItemQ(nullptr, EqCmpBtn, t);
    UiPort::EnableMenuItemQ(nullptr, NeqCmpBtn, t);
}

//-----------------------------------------------------------------------------
// Set the enabled state of the undo/redo menus.
//-----------------------------------------------------------------------------
void MainControl::SetUndoEnabled(BOOL undoEnabled, BOOL redoEnabled)
{
    UiPort::EnableMenuItemQ(EditMenu, UndoMenu, undoEnabled ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(EditMenu, RedoMenu, redoEnabled ? UiPort::MF_ENABLEDQ : UiPort::MF_GRAYEDQ);
}

//-----------------------------------------------------------------------------
// Toggle whether we are in simulation mode. A lot of options are only
// available in one mode or the other.
//-----------------------------------------------------------------------------
void MainControl::WhatCanWeDoFromCursorAndTopology()
{
    _circuit->WhatCanWeDoFromCursorAndTopology();
}
void MainControl::ToggleSimulationMode(void)
{
    if(_fromLD)
        return;
    _simulate->SetInSimulateMode(!_simulate->IsInSimulateMode());
    if(_simulate->IsInSimulateMode()) {
        UiPort::EnableMenuItemQ(SimulateMenu, StartSimulationMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(SimulateMenu, SingleCycleMenu, UiPort::MF_ENABLEDQ);

        UiPort::EnableMenuItemQ(FileMenu, OpenMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(FileMenu, SaveMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(FileMenu, SaveAsMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(FileMenu, NewMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(TopMenu, EditMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(TopMenu, InstructionMenu, UiPort::MF_GRAYEDQ);
        UiPort::CheckMenuItemQ(SimulateMenu, SimulationModeMenu, UiPort::MF_CHECKEDQ);

        // Disable our easy-access toolbox
        UiPort::EnableMenuItemQ(nullptr, ContactBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, NegContactBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, RisingContactBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, FallingContactBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, CoilBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, NegCoilBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, SetCoilBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, ResetCoilBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, RsBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, MovBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, ShlBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, AddBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, SubBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, MulBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, DivBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, TonBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, TofBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, CtuBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, CtdBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, EqCmpBtn, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(nullptr, NeqCmpBtn, UiPort::MF_GRAYEDQ);

        if(!_simulate->ClearSimulationData()){
            ToggleSimulationMode();
        }
    }
    else {
        RealTimeSimulationRunning = FALSEQ;
        _drawWindow->KillTimer(_drawWindow, TIMER_SIMULATEQ);
        UiPort::EnableMenuItemQ(SimulateMenu, StartSimulationMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(SimulateMenu, StopSimulationMenu, UiPort::MF_GRAYEDQ);
        UiPort::EnableMenuItemQ(SimulateMenu, SingleCycleMenu, UiPort::MF_GRAYEDQ);

        UiPort::EnableMenuItemQ(FileMenu, OpenMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(FileMenu, SaveMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(FileMenu, SaveAsMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(FileMenu, NewMenu, UiPort::MF_ENABLEDQ);

        UiPort::EnableMenuItemQ(TopMenu, EditMenu, UiPort::MF_ENABLEDQ);
        UiPort::EnableMenuItemQ(TopMenu, InstructionMenu, UiPort::MF_ENABLEDQ);

        //Enable our Easy-access Toolbar
        WhatCanWeDoFromCursorAndTopology();

        UiPort::CheckMenuItemQ(SimulateMenu, SimulationModeMenu, UiPort::MF_UNCHECKEDQ);
    }
    UpdateMainWindowTitleBar();
    RefreshControlsToSettings();
}

//-----------------------------------------------------------------------------
// Cause the status bar and the list view to be in sync with the actual data
// structures describing the settings and the I/O configuration. Listview
// does callbacks to get the strings it displays, so it just needs to know
// how many elements to populate.
//-----------------------------------------------------------------------------
void MainControl::RefreshControlsToSettings(void)
{
    QTreeWidgetItem iter;
    QTreeWidgetItem* selection;
    if(!IoListOutOfSync) {
        selection = IoList->currentItem();
        IoListSelectionPoint =IoList->indexOfTopLevelItem(selection);
    }
    NMHDRQ h;
    h.code = LVN_GETDISPINFOQ;
    h.TreeFrom = IoList;
    IoList->clear();
    h.TreeIter.clear();
    for(int i = 0; i < _plc->io.count; i++) {
        h.item.iItem = i;
        _ioList->IoListProc(&h);
    }
    IoList->insertTopLevelItems(0, h.TreeIter);
    if(IoListSelectionPoint >= 0)
    {
        IoList->setCurrentItem(IoList->topLevelItem(IoListSelectionPoint));
    }

    if(_plc->mcu) {
        StatusBar[0]->setText(_plc->mcu->mcuName);
    } 
    else {
        StatusBar[0]->setText(QObject::tr("SoftPLC"));
    }
    auto buf=QString(QObject::tr("cycle time %1 ms")).arg(_plc->cycleTime);

    StatusBar[1]->setText(buf);

    StatusBar[2]->setText(QString::number(_plc->io.count));

}

//-----------------------------------------------------------------------------
// Regenerate the I/O list, keeping the selection in the same place if
// possible.
//-----------------------------------------------------------------------------
void MainControl::GenerateIoListDontLoseSelection(void)
{
    QTreeWidgetItem* selection;
    selection = IoList->currentItem();
    IoListSelectionPoint =IoList->indexOfTopLevelItem(selection);
    IoListSelectionPoint = _ioList->GenerateIoList(IoListSelectionPoint);
    
    // can't just update the listview index; if I/O has been added then the
    // new selection point might be out of range till we refill it
    IoListOutOfSync = TRUEQ;
    RefreshControlsToSettings();
}

//-----------------------------------------------------------------------------
// Called when the main window has been resized. Adjust the size of the
// status bar and the listview to reflect the new window size.
//-----------------------------------------------------------------------------
void MainControl::MainWindowResized(void)
{
    IoListTop = _drawWindow->height();

}

//-----------------------------------------------------------------------------
// Start real-time simulation. Have to update the controls grayed status
// to reflect this.
//-----------------------------------------------------------------------------
void MainControl::StartSimulation(void)
{
    RealTimeSimulationRunning = TRUEQ;
    UiPort::EnableMenuItemQ(SimulateMenu, StartSimulationMenu, UiPort::MF_GRAYEDQ);
    UiPort::EnableMenuItemQ(SimulateMenu, StopSimulationMenu, UiPort::MF_ENABLEDQ);
    _simulate->StartSimulationTimer();
    UpdateMainWindowTitleBar();
}

//-----------------------------------------------------------------------------
// Stop real-time simulation. Have to update the controls grayed status
// to reflect this.
//-----------------------------------------------------------------------------
void MainControl::StopSimulation(void)
{
    RealTimeSimulationRunning = FALSEQ;

    UiPort::EnableMenuItemQ(SimulateMenu, StartSimulationMenu, UiPort::MF_ENABLEDQ);
    UiPort::EnableMenuItemQ(SimulateMenu, StopSimulationMenu, UiPort::MF_GRAYEDQ);
    _drawWindow->KillTimer(_drawWindow, TIMER_SIMULATEQ);
    
    UpdateMainWindowTitleBar();
}
class SVGLoader
{
public:
    SVGLoader(const QColor& color): _color(color){}
    QPixmap changeColor(const QString& fileName){
        QSvgRenderer svgRenderer(changeColorContents(fileName));
        QPixmap pix(svgRenderer.defaultSize());
        pix.fill(Qt::transparent);
        QPainter pixPainter(&pix);
        svgRenderer.render(&pixPainter);
        return pix;
    }
    QByteArray changeColorContents(const QString& fileName){
        QFile file(fileName);
        if(!file.open(QIODevice::ReadOnly))
            return changeColorContents(":/res/svg/funcblock.svg");
        QByteArray baData=file.readAll();
        file.close();
        QDomDocument doc;
        doc.setContent(baData);
        auto delem=doc.documentElement();
        setAttrRecur(delem,_color.name());
        return doc.toByteArray();
    }
    static QPixmap getIconPixmap(const QString& fileName){
        // 直接跟随应用主题调色板（QSettings 与 MV 项目共享注册表，
        // svgColor 有 MV 写入的 @Variant 残留，不可再读取）
        SVGLoader loader(QApplication::palette().color(QPalette::WindowText));
        auto pixmap=loader.changeColor(fileName);
        return pixmap;
    }
private:
    void setAttrRecur(QDomElement &elem,const QString& strattrval){
        auto tagName=elem.tagName();
        if (tagName=="path"||tagName=="polygon"||tagName=="circle"||
                tagName=="ellipse"||tagName=="rect"||tagName=="line"||tagName=="polyline"){
            if(!elem.hasAttribute("class")||elem.hasAttribute("fill"))
                elem.setAttribute("fill", strattrval);
        }
        if(tagName=="text")
            elem.setAttribute("fill",strattrval);
        if(tagName=="style"){
            if(elem.hasChildNodes()){
                auto txtNode=elem.childNodes().at(0).toText();
                auto et=txtNode.toText();
                auto txt=et.data();
                auto ntxt=txt.replace("stroke:#000000",QString("stroke:%1").arg(strattrval));
                et.setData(ntxt);
            }

        }
        // loop all children
        auto cNodes=elem.childNodes();
        for (qint32 i = 0; i < cNodes.count(); i++){
            auto cNode=cNodes.at(i);
            if (!cNode.isElement())
                continue;
            auto elemNext=cNode.toElement();
            setAttrRecur(elemNext, strattrval);
        }
    }
private:
    QColor _color;
};
// 工具栏图标：normal 用主题前景色渲染；disabled 显式提供半透明版——
// Fusion 对 disabled 图标自动灰化（alpha 大幅衰减），黑主题下几乎不可见
static QIcon ToolboxIcon(const QString& fileName)
{
    QIcon icon;
    QPixmap normal = SVGLoader::getIconPixmap(fileName);
    icon.addPixmap(normal, QIcon::Normal);
    QPixmap disabled(normal.size());
    disabled.fill(Qt::transparent);
    QPainter p(&disabled);
    p.setOpacity(0.5);
    p.drawPixmap(0, 0, normal);
    p.end();
    icon.addPixmap(disabled, QIcon::Disabled);
    return icon;
}
void MainControl::CreateToolBar()
{
    EasyAccessTool = new QToolBar(this);
    EasyAccessTool->addSeparator();
    ContactBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/normal_contact.svg"),
                                           QObject::tr("Normal Contact"));
    NegContactBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/negated_contact.svg"),
                                              QObject::tr("Negated Contact"));
    RisingContactBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/rising.svg"),
                                                 QObject::tr("Rising Contact"));
    FallingContactBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/falling.svg"),
                                                  QObject::tr("Falling Contact"));

    EasyAccessTool->addSeparator();
    CoilBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/normal_coil.svg"),
                                        QObject::tr("Normal Coil"));
    NegCoilBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/negated_coil.svg"),
                                           QObject::tr("Negated Coil"));
    SetCoilBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/set_coil.svg"),
                                           QObject::tr("Set Only Coil"));
    ResetCoilBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/reset_coil.svg"),
                                             QObject::tr("Reset Only Coil"));
    RsBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/rs.svg"),
                                      QObject::tr("RS (Set/Reset Flip-flop)"));
    EasyAccessTool->addSeparator();
    TonBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/ton.svg"),
                                       QObject::tr("On Timer"));
    TofBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/toff.svg"),
                                       QObject::tr("Off Timer"));
    EasyAccessTool->addSeparator();
    CtuBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/ctu.svg"),
                                       QObject::tr("Up Counter"));
    CtdBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/ctd.svg"),
                                       QObject::tr("Down Counter"));
    EasyAccessTool->addSeparator();
    EqCmpBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/eq_cmp.svg"),
                                       QObject::tr("EqualTo"));
    NeqCmpBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/neq_cmp.svg"),
                                       QObject::tr("NotEqualTo"));
    EasyAccessTool->addSeparator();
    MovBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/mov_ladder.svg"),
                                       QObject::tr("Mov"));
    ShlBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/sfl_calc.svg"),
                                       QObject::tr("Shl"));
    AddBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/add_calc.svg"),
                                       QObject::tr("Add"));
    SubBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/sub_calc.svg"),
                                       QObject::tr("Substract"));
    MulBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/mul_calc.svg"),
                                       QObject::tr("Multiply"));
    DivBtn = EasyAccessTool->addAction(ToolboxIcon(":/icons/toolbox/div_calc.svg"),
                                       QObject::tr("Divide"));
    EasyAccessTool->addSeparator();
    EasyAccessTool->adjustSize();
    ToolBarHandler();
}

void MainControl::ToolBarHandler()
{
    if(CommandMapper==nullptr)
        CommandMapper = new QSignalMapper (this);
    CommandMapper->setMapping(ContactBtn, MNU_INSERT_CONTACTS);
    CommandMapper->setMapping(NegContactBtn, MNU_INSERT_CONTACTS_N);
    CommandMapper->setMapping(RisingContactBtn, MNU_INSERT_CONTACTS_R);
    CommandMapper->setMapping(FallingContactBtn, MNU_INSERT_CONTACTS_F);
    CommandMapper->setMapping(CoilBtn, MNU_INSERT_COIL);
    CommandMapper->setMapping(NegCoilBtn, MNU_INSERT_COIL_N);
    CommandMapper->setMapping(SetCoilBtn, MNU_INSERT_COIL_S);
    CommandMapper->setMapping(ResetCoilBtn, MNU_INSERT_COIL_R);
    CommandMapper->setMapping(RsBtn, MNU_INSERT_RS);
    CommandMapper->setMapping(TonBtn, MNU_INSERT_TON);
    CommandMapper->setMapping(TofBtn, MNU_INSERT_TOF);
    CommandMapper->setMapping(CtuBtn, MNU_INSERT_CTU);
    CommandMapper->setMapping(CtdBtn, MNU_INSERT_CTD);
    CommandMapper->setMapping(EqCmpBtn, MNU_INSERT_EQU);
    CommandMapper->setMapping(NeqCmpBtn, MNU_INSERT_NEQ);
    CommandMapper->setMapping(MovBtn, MNU_INSERT_MOV);
    CommandMapper->setMapping(ShlBtn, MNU_INSERT_SHL);
    CommandMapper->setMapping(AddBtn, MNU_INSERT_ADD);
    CommandMapper->setMapping(SubBtn, MNU_INSERT_SUB);
    CommandMapper->setMapping(MulBtn, MNU_INSERT_MUL);
    CommandMapper->setMapping(DivBtn, MNU_INSERT_DIV);
    QObject::connect(ContactBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(NegContactBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(RisingContactBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(FallingContactBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(CoilBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(NegCoilBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(SetCoilBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(ResetCoilBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(RsBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(TonBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(TofBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(CtuBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(CtdBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(EqCmpBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(NeqCmpBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(MovBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(ShlBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(AddBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(SubBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(MulBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(DivBtn, SIGNAL(triggered()), CommandMapper, SLOT(map()));
}
void MainControl::MenuHandler(void)
{
    if(CommandMapper==nullptr)
        CommandMapper = new QSignalMapper (this);
    //Create mappings for each menu item
    CommandMapper->setMapping(NewMenu, MNU_NEW);
    CommandMapper->setMapping(OpenMenu, MNU_OPEN);
    CommandMapper->setMapping(SaveMenu, MNU_SAVE);
    CommandMapper->setMapping(SaveAsMenu, MNU_SAVE_AS);
    CommandMapper->setMapping(ExitMenu, MNU_EXIT);
    CommandMapper->setMapping(InsertCommentMenu, MNU_INSERT_COMMENT);
    CommandMapper->setMapping(InsertContactsMenu, MNU_INSERT_CONTACTS);
    CommandMapper->setMapping(InsertCoilMenu, MNU_INSERT_COIL);
    CommandMapper->setMapping(InsertTonMenu, MNU_INSERT_TON);
    CommandMapper->setMapping(InsertTofMenu, MNU_INSERT_TOF);
    CommandMapper->setMapping(InsertRtoMenu, MNU_INSERT_RTO);
    CommandMapper->setMapping(InsertCtuMenu, MNU_INSERT_CTU);
    CommandMapper->setMapping(InsertCtdMenu, MNU_INSERT_CTD);
    CommandMapper->setMapping(InsertCtcMenu, MNU_INSERT_CTC);
    CommandMapper->setMapping(InsertResMenu, MNU_INSERT_RES);
    CommandMapper->setMapping(InsertRsMenu, MNU_INSERT_RS);
    CommandMapper->setMapping(InsertShiftRegMenu, MNU_INSERT_SHIFT_REG);
    CommandMapper->setMapping(InsertLutMenu, MNU_INSERT_LUT);
    CommandMapper->setMapping(InsertOsrMenu, MNU_INSERT_OSR);
    CommandMapper->setMapping(InsertOsfMenu, MNU_INSERT_OSF);
    CommandMapper->setMapping(InsertMovMenu, MNU_INSERT_MOV);
    CommandMapper->setMapping(InsertAddMenu, MNU_INSERT_ADD);
    CommandMapper->setMapping(InsertSubMenu, MNU_INSERT_SUB);
    CommandMapper->setMapping(InsertMulMenu, MNU_INSERT_MUL);
    CommandMapper->setMapping(InsertDivMenu, MNU_INSERT_DIV);
    CommandMapper->setMapping(InsertModMenu, MNU_INSERT_MOD);

    CommandMapper->setMapping(InsertAndMenu, MNU_INSERT_AND);
    CommandMapper->setMapping(InsertXorMenu, MNU_INSERT_XOR);
    CommandMapper->setMapping(InsertOrMenu,  MNU_INSERT_OR);
    CommandMapper->setMapping(InsertNotMenu, MNU_INSERT_NOT);
    CommandMapper->setMapping(InsertNegMenu, MNU_INSERT_NEG);

    CommandMapper->setMapping(InsertShlMenu, MNU_INSERT_SHL);
    CommandMapper->setMapping(InsertShrMenu, MNU_INSERT_SHR);
    CommandMapper->setMapping(InsertRolMenu, MNU_INSERT_ROL);
    CommandMapper->setMapping(InsertRorMenu, MNU_INSERT_ROR);

    CommandMapper->setMapping(InsertEquMenu, MNU_INSERT_EQU);
    CommandMapper->setMapping(InsertNeqMenu, MNU_INSERT_NEQ);
    CommandMapper->setMapping(InsertGrtMenu, MNU_INSERT_GRT);
    CommandMapper->setMapping(InsertGeqMenu, MNU_INSERT_GEQ);
    CommandMapper->setMapping(InsertLesMenu, MNU_INSERT_LES);
    CommandMapper->setMapping(InsertLeqMenu, MNU_INSERT_LEQ);
    CommandMapper->setMapping(InsertRangeMenu, MNU_INSERT_RANGE);
    CommandMapper->setMapping(InsertServoMoveMenu, MNU_INSERT_SERVO_MOVE);
    CommandMapper->setMapping(InsertServoHomeMenu, MNU_INSERT_SERVO_HOME);
    CommandMapper->setMapping(InsertServoEnableMenu, MNU_INSERT_SERVO_ENABLE);
    CommandMapper->setMapping(InsertServoJogMenu, MNU_INSERT_SERVO_JOG);
    CommandMapper->setMapping(InsertServoStopMenu, MNU_INSERT_SERVO_STOP);
    CommandMapper->setMapping(InsertStCallMenu, MNU_INSERT_ST_CALL);
    CommandMapper->setMapping(StCallAddInputMenu, MNU_ST_CALL_ADD_INPUT);
    CommandMapper->setMapping(MakeNormalMenu, MNU_MAKE_NORMAL);
    CommandMapper->setMapping(NegateMenu, MNU_NEGATE);
    CommandMapper->setMapping(MakeRisingMenu, MNU_MAKE_RISING);
    CommandMapper->setMapping(MakeFallingMenu, MNU_MAKE_FALLING);
    CommandMapper->setMapping(MakeSetOnlyMenu, MNU_MAKE_SET_ONLY);
    CommandMapper->setMapping(MakeResetOnlyMenu, MNU_MAKE_RESET_ONLY);
    CommandMapper->setMapping(UndoMenu, MNU_UNDO);
    CommandMapper->setMapping(RedoMenu, MNU_REDO);
    CommandMapper->setMapping(InsertRungBeforeMenu, MNU_INSERT_RUNG_BEFORE);
    CommandMapper->setMapping(InsertRungAfterMenu, MNU_INSERT_RUNG_AFTER);
    CommandMapper->setMapping(DeleteRungMenu, MNU_DELETE_RUNG);
    CommandMapper->setMapping(CopyElementMenu, MNU_COPY_ELEMENT);
    CommandMapper->setMapping(MoveElementMenu, MNU_MOVE_ELEMENT);
    CommandMapper->setMapping(PasteElementMenu, MNU_PASTE_ELEMENT);
    CommandMapper->setMapping(CopyRungMenu, MNU_COPY_RUNG);
    CommandMapper->setMapping(MoveRungMenu, MNU_MOVE_RUNG);
    CommandMapper->setMapping(PasteRungMenu, MNU_PASTE_RUNG);
    CommandMapper->setMapping(PushRungUpMenu, MNU_PUSH_RUNG_UP);
    CommandMapper->setMapping(PushRungDownMenu, MNU_PUSH_RUNG_DOWN);
    CommandMapper->setMapping(DeleteElementMenu, MNU_DELETE_ELEMENT);
    CommandMapper->setMapping(AddToParentMenu, MNU_ADD_TO_PARENT);
    CommandMapper->setMapping(SimulationModeMenu, MNU_SIMULATION_MODE);
    CommandMapper->setMapping(StartSimulationMenu, MNU_START_SIMULATION);
    CommandMapper->setMapping(StopSimulationMenu, MNU_STOP_SIMULATION);
    CommandMapper->setMapping(SingleCycleMenu, MNU_SINGLE_CYCLE);

    QObject::connect(NewMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(OpenMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(SaveMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(SaveAsMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));
    QObject::connect(ExitMenu, SIGNAL(triggered()), CommandMapper, SLOT(map()));

    QObject::connect(InsertCommentMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertContactsMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertCoilMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertTonMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertTofMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRtoMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertCtuMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertCtdMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertCtcMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertResMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRsMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertShiftRegMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertLutMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertOsrMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertOsfMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertMovMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertAddMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertSubMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertMulMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertDivMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertAndMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertOrMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertXorMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertNotMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertNegMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertModMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertShlMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertShrMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRolMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRorMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertEquMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertNeqMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertGrtMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertGeqMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertLesMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertLeqMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRangeMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeNormalMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(NegateMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeRisingMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeFallingMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeSetOnlyMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MakeResetOnlyMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(UndoMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(RedoMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRungBeforeMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(InsertRungAfterMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(CopyRungMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(CopyElementMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MoveRungMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(MoveElementMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(PasteRungMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(PasteElementMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(PushRungUpMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(PushRungDownMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(DeleteElementMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(DeleteRungMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(AddToParentMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(SimulationModeMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(StartSimulationMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(StopSimulationMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));
    QObject::connect(SingleCycleMenu, SIGNAL(triggered()),
        CommandMapper, SLOT(map()));


    //Connect map to combined function call
    QObject::connect (CommandMapper, static_cast<void (QSignalMapper::*)(int)>(&QSignalMapper::mappedInt),
        this, &MainControl::ProcessMenu);
}
#define CHANGING_PROGRAM(x) { \
        if(!IsSimulate()) \
        { \
        UndoRemember(); \
        x; \
        EditorServices::ProgramChanged();\
        } \
    }
//-----------------------------------------------------------------------------
// 网络（梯级）右键菜单：命令作用于点名的梯级下标，绕开"光标所在梯级"的旧
// 取径——折叠起来的梯级在显示矩阵里没有登记格，光标根本定位不过去。
//-----------------------------------------------------------------------------
void MainControl::ProcessRungMenu(int code, int rung)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;
    if(rung < 0 || rung >= _plc->numRungs) return;
    m_lastRungTarget = rung;   // 网络级菜单命令的"最近目标"，供顶部菜单复用

    switch(code) {
        case MNU_COPY_RUNG:
            CHANGING_PROGRAM(_circuit->CopyRung(rung))
            break;

        case MNU_MOVE_RUNG:
            CHANGING_PROGRAM(_circuit->MoveRung(rung))
            break;

        case MNU_PASTE_RUNG:
            CHANGING_PROGRAM(_circuit->PasteRung(rung))
            break;

        case MNU_DELETE_RUNG:
            CHANGING_PROGRAM(_circuit->DeleteSelectedRung(rung))
            break;

        case MNU_INSERT_RUNG_BEFORE:
            CHANGING_PROGRAM(_circuit->InsertRung(FALSEQ, rung))
            break;

        case MNU_INSERT_RUNG_AFTER:
            CHANGING_PROGRAM(_circuit->InsertRung(TRUEQ, rung))
            break;

        case MNU_RUNG_TOGGLE_COLLAPSE:
            _circuit->ToggleRungCollapsed(rung);
            _drawWindow->update();   // 折叠只改视图，不弄脏工程
            break;

        case MNU_RUNG_COLLAPSE_ALL:
            CHANGING_PROGRAM(_circuit->SetAllRungsCollapsed(true))
            break;

        case MNU_RUNG_EXPAND_ALL:
            CHANGING_PROGRAM(_circuit->SetAllRungsCollapsed(false))
            break;

        case MNU_RUNG_TOGGLE_COMMENT:
            _circuit->ToggleRungCommentShown(rung);
            _drawWindow->update();
            break;

        default:
            break;
    }
}

void MainControl::CommitRungText(int rung, BOOL forComment, const char *text)
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;
    if(rung < 0 || rung >= _plc->numRungs) return;

    if(forComment)
        CHANGING_PROGRAM(_circuit->SetRungComment(rung, text))
    else
        CHANGING_PROGRAM(_circuit->SetRungName(rung, text))
}

void MainControl::InsertViaAssistant()
{
    _thisControl = this;
    if(IsSimulate() || IsMonitor()) return;

    StCallPouInfo picked;
    if(!Dialogs::ShowInsertAssistant(EditorServices::GetStCallCatalog(),
                                     &picked, _drawWindow))
        return;

    if(picked.insertCmd != 0) {
        // 内置元件（TON/CTU/ADD/触点/线圈…）：走既有的插入命令
        ProcessMenu(picked.insertCmd);
        return;
    }
    CHANGING_PROGRAM(_circuit->AddStCallFromInfo(picked))
}

int MainControl::CurrentRungTarget() const
{
    const int r = _circuit ? _circuit->RungContainingSelected() : -1;
    if(r >= 0) return r;
    if(m_lastRungTarget >= 0 && m_lastRungTarget < _plc->numRungs)
        return m_lastRungTarget;
    return _plc->numRungs > 0 ? 0 : -1;
}

BOOL MainControl::CheckSaveUserCancels(bool close)
{
    _needSave=false;
    if(!ProgramChangedNotSaved) {
        // no problem
        return FALSEQ;
    }

    int r = UiPort::MessageBoxQ(QObject::tr("The program has changed since it was last saved.\r\n\r\n"
        "Do you want to save the changes?"), QObject::tr("LDDiagram"),
        MB_YESNOCANCELQ , MB_ICONWARNINGQ);
    switch(r) {
    case IDYESQ:{
        if(close){
            _needSave=true;
            return FALSEQ;
        }else{
            if(SaveProgram())
                return FALSEQ;
            return TRUEQ;
        }
    }
        case IDNOQ:
            return FALSEQ;

        case IDCANCELQ:
            return TRUEQ;

        default:
            return TRUEQ;
            oops();
    }
}
#define LDMICRO_PATTERN "LDDiagram Ladder Logic Programs (*.ld)\0*.ld\0" \
                     "All files\0*\0\0"
//-----------------------------------------------------------------------------
// Get a filename with a common dialog box and then save the program to that
// file and then set our default filename to that.
//-----------------------------------------------------------------------------
BOOL MainControl::SaveAsDialog(void)
{
    OPENFILENAMEQ ofn;

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.parentWindow = this;
    ofn.lpstrFilter = LDMICRO_PATTERN;
    ofn.lpstrDefExt = "ld";
    ofn.lpstrFile = CurrentSaveFile;
    ofn.nMaxFile = sizeof(CurrentSaveFile);
    ofn.Flags = OFN_PATHMUSTEXISTQ | OFN_HIDEREADONLYQ | OFN_OVERWRITEPROMPTQ;

    if(!UiPort::GetSaveFileNameQ(&ofn))
        return FALSEQ;
    QJsonObject prog;
    if(!_circuit->SaveProjectToBuffer(prog)) {
        LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
        return FALSEQ;
    } else {
        try{
            QJsonDocument doc(prog);
            doc.toJson();
            QFile file(CurrentSaveFile);
            if(file.open(QIODevice::WriteOnly)){
                 file.write(doc.toJson());
                 file.close();
            }else{
                LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
                return FALSEQ;
            }
        }catch (...) {
            LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
            return FALSEQ;
        }
        ProgramChangedNotSaved = FALSEQ;
        UpdateMainWindowTitleBar();
        return TRUEQ;
    }
}


//-----------------------------------------------------------------------------
// If we already have a filename, save the program to that. Otherwise same
// as Save As. Returns TRUE if it worked, else returns FALSE.
//-----------------------------------------------------------------------------
BOOL MainControl::SaveProgram(void)
{
    if(strlen(CurrentSaveFile)) {
        QJsonObject prog;
        if(!_circuit->SaveProjectToBuffer(prog)) {
            LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
            return FALSEQ;
        } else {
            try{
                QJsonDocument doc(prog);
                if(strcmp(CurrentSaveFile,"buffer") == 0||
                    strcmp(CurrentSaveFile,"") == 0){
                    Q_EMIT onSave(doc.toJson());
                    ProgramChangedNotSaved = FALSEQ;
                    UpdateMainWindowTitleBar();
                    return TRUEQ;
                }
                QFile file(CurrentSaveFile);
                if(file.open(QIODevice::WriteOnly)){
                    file.write(doc.toJson());
                    file.close();
                }else{
                    LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
                    return FALSEQ;
                }
            }catch (...) {
                LdUtil::Error(Lang::Tr("Couldn't write to '%s'."), CurrentSaveFile);
                return FALSEQ;
            }
            ProgramChangedNotSaved = FALSEQ;
            UpdateMainWindowTitleBar();
            return TRUEQ;
        }
    } else {
        return SaveAsDialog();
    }
}
QJsonObject MainControl::SaveJson()
{
    if(_circuit!=nullptr&&_simulate!=nullptr)
        _circuit->SetComments(_simulate->GetComments());
    QJsonObject obj;
    _circuit->SaveProjectToBuffer(obj);
    return obj;
}
void MainControl::LoadJson(const QJsonObject& prog)
{
    if(!_circuit->LoadProjectFromBuffer(prog)) {
        LdUtil::Error(Lang::Tr("Couldn't open '%s'."), "buffer");
        CurrentSaveFile[0] = '\0';
    }else{
        ProgramChangedNotSaved = FALSEQ;
        UpdateMainWindowTitleBar();
        strcpy(CurrentSaveFile, "buffer");
        _circuit->UndoFlush();
    }
    if(_simulate!=nullptr){
        _simulate->SetComments(_circuit->GetComments());
    }
    _drawWindow->repaint();

    GenerateIoListDontLoseSelection();

    UpdateMainWindowTitleBar();
}
void MainControl::Load(const QString& fileName)
{
    QFile file(fileName);
    if(file.open(QIODevice::ReadOnly)){
        auto doc=QJsonDocument::fromJson(file.readAll());
        auto prog=doc.object();
        file.close();
        if(!_circuit->LoadProjectFromBuffer(prog)) {
            LdUtil::Error(Lang::Tr("Couldn't open '%s'."), fileName.toUtf8().data());
            CurrentSaveFile[0] = '\0';
        } else {
            ProgramChangedNotSaved = FALSEQ;
            UpdateMainWindowTitleBar();
            strcpy(CurrentSaveFile, fileName.toUtf8());
            _circuit->UndoFlush();
        }
    }else{
        LdUtil::Error(Lang::Tr("Couldn't open '%s'."), fileName.toUtf8().data());
        CurrentSaveFile[0] = '\0';
    }
    if(_simulate!=nullptr){
        _simulate->SetComments(_circuit->GetComments());
    }
    _drawWindow->repaint();

    GenerateIoListDontLoseSelection();

    UpdateMainWindowTitleBar();
}
//-----------------------------------------------------------------------------
// Load a new program from a file. If it succeeds then set our default filename
// to that, else we end up with an empty file then.
//-----------------------------------------------------------------------------
void MainControl::OpenDialog(void)
{
    OPENFILENAMEQ ofn;

    char tempSaveFile[MAX_PATH] = "";

    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.parentWindow = this;
    ofn.lpstrFilter = LDMICRO_PATTERN;
    ofn.lpstrDefExt = "ld";
    ofn.lpstrFile = tempSaveFile;
    ofn.nMaxFile = sizeof(tempSaveFile);
    ofn.Flags = OFN_PATHMUSTEXISTQ | OFN_HIDEREADONLYQ;

    if(!UiPort::GetOpenFileNameQ(&ofn))
        return;
    QFile file(tempSaveFile);
    if(file.open(QIODevice::ReadOnly)){
        auto doc=QJsonDocument::fromJson(file.readAll());
        auto prog=doc.object();
        file.close();
        if(!_circuit->LoadProjectFromBuffer(prog)) {
            LdUtil::Error(Lang::Tr("Couldn't open '%s'."), tempSaveFile);
            CurrentSaveFile[0] = '\0';
        } else {
            ProgramChangedNotSaved = TRUEQ;
            UpdateMainWindowTitleBar();
            strcpy(CurrentSaveFile, tempSaveFile);
            _circuit->UndoFlush();
        }
    }else{
        LdUtil::Error(Lang::Tr("Couldn't open '%s'."), tempSaveFile);
        CurrentSaveFile[0] = '\0';
    }
    if(_simulate!=nullptr){
        _simulate->SetComments(_circuit->GetComments());
    }
    _drawWindow->repaint();

    GenerateIoListDontLoseSelection();

    UpdateMainWindowTitleBar();
}

//-----------------------------------------------------------------------------
// Housekeeping required when the program changes: mark the program as
// changed so that we ask if user wants to save before exiting, and update
// the I/O list.
//-----------------------------------------------------------------------------
void MainControl::ProgramChanged(void)
{
    ProgramChangedNotSaved = TRUEQ;
    UpdateMainWindowTitleBar();
    GenerateIoListDontLoseSelection();
}
void MainControl::ActivateItem(QTreeWidgetItem* item, int column)
{
    _thisControl=this;  // 多实例：IO 列表激活可能弹出对话框，先修正当前实例
    NMHDRQ h;
    h.code = LVN_ITEMACTIVATEQ;
    h.TreeFrom = IoList;
    h.item.iItem = IoList->indexOfTopLevelItem(item);
    h.item.iSubItem = column;
    _ioList->IoListProc(&h);
}
void MainControl::EditSelectedElement()
{
    _thisControl=this;
    CHANGING_PROGRAM(_circuit->EditSelectedElement())
}
void MainControl::EditElementMouseDoubleclick(int x, int y)
{
    _thisControl=this;
    auto sim=IsSimulate();
    if(!sim){
        CHANGING_PROGRAM(_circuit->EditElementMouseDoubleclick(x,y,_simulate))
    }else{
        _circuit->EditElementMouseDoubleclick(x,y,_simulate);
    }
}
void MainControl::EditElementLeaf(ElemLeaf *leaf)
{
    _thisControl=this;
    if(IsSimulate()) return;   // 仿真模式：双击保留给输入触点翻转
    CHANGING_PROGRAM(_circuit->EditLeafElement(leaf))
}
void MainControl::UndoRemember()
{
    _circuit->UndoRemember();
}
void MainControl::Undo()
{
    _circuit->UndoUndo();
}
void MainControl::Redo()
{
    _circuit->UndoRedo();
}
BOOL MainControl::CanUndo()
{
    return _circuit->CanUndo();
}
BOOL MainControl::CanRedo()
{
    return _circuit->CanRedo();
}
void MainControl::UndoFlush()
{
    _circuit->UndoFlush();
}
void MainControl::SetEmbeddedMode(void)
{
    // 作为页签嵌入编辑器时：自带 chrome 与主窗口重复，File 菜单还会绕过工程
    // 文档直接读写控件私有文件（Ctrl+S/Ctrl+O 亦与主窗口冲突），统一收掉。
    if(MainMenu != nullptr)
        MainMenu->setVisible(false);
    if(EasyAccessTool != nullptr)
        EasyAccessTool->setVisible(false);
    if(MainStatusBar != nullptr)
        MainStatusBar->setVisible(false);
    QAction* fileActs[] = {NewMenu, OpenMenu, SaveMenu, SaveAsMenu, ExitMenu};
    for(QAction* a : fileActs){
        if(a == nullptr)
            continue;
        a->setEnabled(false);
        a->setShortcuts(QList<QKeySequence>());
    }
}
void MainControl::CopySelected()
{
    if(_circuit == nullptr)
        return;
    CHANGING_PROGRAM(_circuit->CopyElement())
    _drawWindow->repaint();
}
void MainControl::CutSelected()
{
    if(_circuit == nullptr)
        return;
    CHANGING_PROGRAM(_circuit->MoveElement())
    _drawWindow->repaint();
}
void MainControl::PasteSelected()
{
    if(_circuit == nullptr)
        return;
    CHANGING_PROGRAM(_circuit->PasteElement())
    _drawWindow->repaint();
}
void MainControl::DeleteSelected()
{
    if(_circuit == nullptr)
        return;
    CHANGING_PROGRAM(_circuit->DeleteSelectedFromProgram())
    _drawWindow->repaint();
}
void MainControl::MoveCursorKeyboard(int keyCode)
{
    _circuit->MoveCursorKeyboard(keyCode);
}
void MainControl::MoveCursorMouseClick(int x, int y)
{
    _circuit->MoveCursorMouseClick(x,y,_drawWindow->GetColsAvailable());
}
//-----------------------------------------------------------------------------
// 拉线连接（CODESYS 式）：把 (gxSrc,gySrc) 处元件拖连到 (gxDst,gyDst) 处元件，
// 重构为并联支路。返回是否成功；跨梯级时给出错误提示，其余失败静默。
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 拉线连接（CODESYS 式）：把 (gxSrc,gySrc) 处拖连到 (gxDst,gyDst) 处。
// 按在元件上：拖到元件＝移动为并联支路；拖到空白＝拖出新触点支路。
// 按在导线上（节点）：拖到元件或空白＝在其旁新建触点支路；拖到另一条导线
// 且分属不同能量行＝拉一条短接连线（ELEM_SHORT 支路）。
// 不搬动既有元件。跨梯级时给出错误提示，其余失败静默。
//-----------------------------------------------------------------------------
bool MainControl::WireConnect(int gxSrc, int gySrc, int gxDst, int gyDst,
    bool srcIsWire, bool dstIsWire)
{
    _thisControl=this;  // 多实例：本次编辑属于当前绘制窗口所在实例
    if(IsSimulate() || IsMonitor()) return false;
    ElemLeaf *src = srcIsWire ? nullptr
                              : _circuit->ConnectableLeafAt(gxSrc, gySrc);
    // 导线/空白处按下：取本行最近元件确定节点所属梯级
    ElemLeaf *rungLeaf = src ? src : _circuit->NearestLeafInRow(gxSrc, gySrc);
    if(!rungLeaf) return false;  // 梯级间空隙，无梯级上下文

    ElemLeaf *dst = _circuit->ConnectableLeafAt(gxDst, gyDst);
    // 线→线：两端都按在画出来的走线上、且分属不同能量行 → 在目标节点所属
    // 元件旁拉一条短接支路（ELEM_SHORT 编译期直通，即 CODESYS 的网络连线）
    if(srcIsWire && dstIsWire && gyDst != gySrc) {
        ElemLeaf *anchor = dst ? dst : _circuit->NearestLeafInRow(gxDst, gyDst);
        if(!anchor) return false;
        if(_circuit->AddShortBranchAt(anchor,
               gySrc < gyDst ? TRUEQ : FALSEQ) == Circuit::WIRE_OK) {
            ProgramChanged();
            return true;
        }
        return false;
    }
    if(dst) {
        if(src && src == dst) return false;  // 拖回自身（如同一方块内引脚间）
        // 落点为元件
        int rc = _circuit->WireConnectProbe(rungLeaf, dst);
        if(rc == Circuit::WIRE_OK) {
            if(src) {
                // 元件拖到元件：移动为并联支路
                rc = _circuit->ConnectLeavesInParallel(src, dst,
                    gyDst < gySrc ? TRUEQ : FALSEQ);
            } else {
                // 从导线拉到元件：在其旁新建触点支路
                rc = _circuit->AddContactBranchAt(dst,
                    gyDst < gySrc ? TRUEQ : FALSEQ);
            }
            if(rc == Circuit::WIRE_OK) {
                ProgramChanged();
                return true;
            }
            return false;
        }
        if(rc == Circuit::WIRE_CROSS_RUNG) {
            LdUtil::Error(Lang::Tr("拉线连接只能在同一梯级内进行；跨梯级请分别搭建。"));
        }
        return false;
    }

    // 落点为空白格：挂靠同列最近元件，拖出一条新触点支路
    ElemLeaf *anchor = nullptr;
    BOOL above = FALSEQ;
    int rc = _circuit->WireAnchorForCell(rungLeaf, gxDst, gyDst, &anchor, &above);
    if(rc == Circuit::WIRE_OK && anchor) {
        if(_circuit->AddContactBranchAt(anchor, above) == Circuit::WIRE_OK) {
            ProgramChanged();
            return true;
        }
        return false;
    }
    if(rc == Circuit::WIRE_CROSS_RUNG) {
        LdUtil::Error(Lang::Tr("拉线连接只能在同一梯级内进行；跨梯级请分别搭建。"));
    }
    return false;
}
BOOL MainControl::MoveCursorTopLeft(void)
{
    return _circuit->MoveCursorTopLeft();
}
void MainControl::MoveCursorNear(int gx, int gy)
{
    _circuit->MoveCursorNear(gx,gy);
}
void MainControl::SelectElement(int gx, int gy, int state)
{
    _circuit->SelectElement(gx,gy,state);
}
void MainControl::ProcessMenu(int code)
{
    _thisControl=this;  // 多实例：菜单指令可能弹出对话框（经 EditorServices 回写 IO 描述）
    switch(code) {
        case MNU_NEW:
            if(CheckSaveUserCancels()) break;
            _circuit->NewProgram();
            _drawWindow->resize(Scrollbar->size());
            strcpy(CurrentSaveFile, "");
            GenerateIoListDontLoseSelection();
            // RefreshScrollbars();
            UpdateMainWindowTitleBar();
            break;

        case MNU_OPEN:
            _drawWindow->resize(Scrollbar->size());
            if(CheckSaveUserCancels()) break;
            OpenDialog();
            break;

        case MNU_SAVE:
            SaveProgram();
            UpdateMainWindowTitleBar();
            break;

        case MNU_SAVE_AS:
            SaveAsDialog();
            UpdateMainWindowTitleBar();
            break;

        case MNU_EXIT:
            if(CheckSaveUserCancels())
                break;
            reject();
            break;

        case MNU_INSERT_COMMENT:
            CHANGING_PROGRAM(_circuit->AddComment(Lang::Tr("--add comment here--")))
            break;

        case MNU_INSERT_CONTACTS:
            CHANGING_PROGRAM(_circuit->AddContact())
            break;

        case MNU_INSERT_CONTACTS_N:
            CHANGING_PROGRAM(_circuit->AddContactNeg())
            break;

        case MNU_INSERT_CONTACTS_R:
            CHANGING_PROGRAM(_circuit->AddContactRising())
            break;

        case MNU_INSERT_CONTACTS_F:
            CHANGING_PROGRAM(_circuit->AddContactFalling())
            break;

        case MNU_INSERT_COIL:
            CHANGING_PROGRAM(_circuit->AddCoil())
            break;

        case MNU_INSERT_COIL_N:
            CHANGING_PROGRAM(_circuit->AddCoilNeg())
            break;

        case MNU_INSERT_COIL_S:
            CHANGING_PROGRAM(_circuit->AddCoilSet())
            break;

        case MNU_INSERT_COIL_R:
            CHANGING_PROGRAM(_circuit->AddCoilRes())
            break;
        case MNU_INSERT_JMP:
            CHANGING_PROGRAM(_circuit->AddJmp())
            break;
        case MNU_INSERT_LBL:
            CHANGING_PROGRAM(_circuit->AddLbl())
            break;
        case MNU_INSERT_RET:
            CHANGING_PROGRAM(_circuit->AddRet())
            break;
        case MNU_INSERT_TON:
            CHANGING_PROGRAM(_circuit->AddTimer(ELEM_TON))
            break;

        case MNU_INSERT_TOF:
            CHANGING_PROGRAM(_circuit->AddTimer(ELEM_TOF))
            break;

        case MNU_INSERT_RTO:
            CHANGING_PROGRAM(_circuit->AddTimer(ELEM_RTO))
            break;

        case MNU_INSERT_CTU:
            CHANGING_PROGRAM(_circuit->AddCounter(ELEM_CTU))
            break;

        case MNU_INSERT_CTD:
            CHANGING_PROGRAM(_circuit->AddCounter(ELEM_CTD))
            break;

        case MNU_INSERT_CTC:
            CHANGING_PROGRAM(_circuit->AddCounter(ELEM_CTC))
            break;

        case MNU_INSERT_RES:
            CHANGING_PROGRAM(_circuit->AddReset())
            break;

        case MNU_INSERT_RS:
            CHANGING_PROGRAM(_circuit->AddRs())
            break;

        case MNU_INSERT_SHIFT_REG:
            CHANGING_PROGRAM(_circuit->AddShiftRegister())
            break;

        case MNU_INSERT_LUT:
            CHANGING_PROGRAM(_circuit->AddLookUpTable())
            break;

        case MNU_INSERT_OSR:
            CHANGING_PROGRAM(_circuit->AddEmpty(ELEM_ONE_SHOT_RISING))
            break;

        case MNU_INSERT_OSF:
            CHANGING_PROGRAM(_circuit->AddEmpty(ELEM_ONE_SHOT_FALLING))
            break;

        case MNU_INSERT_MOV:
            CHANGING_PROGRAM(_circuit->AddMove())
            break;

        {
            int elem;
            case MNU_INSERT_ADD: elem = ELEM_ADD; goto math;
            case MNU_INSERT_SUB: elem = ELEM_SUB; goto math;
            case MNU_INSERT_MUL: elem = ELEM_MUL; goto math;
            case MNU_INSERT_DIV: elem = ELEM_DIV; goto math;
            case MNU_INSERT_AND: elem = ELEM_AND; goto math;
            case MNU_INSERT_OR:  elem = ELEM_OR;  goto math;
            case MNU_INSERT_XOR: elem = ELEM_XOR; goto math;
            case MNU_INSERT_NOT: elem = ELEM_NOT; goto math;
            case MNU_INSERT_NEG: elem = ELEM_NEG; goto math;
            case MNU_INSERT_SHL: elem = ELEM_SHL;  goto math;
            case MNU_INSERT_SHR: elem = ELEM_SHR; goto math;
            case MNU_INSERT_ROL: elem = ELEM_ROL; goto math;
            case MNU_INSERT_ROR: elem = ELEM_ROR; goto math;
            case MNU_INSERT_MOD: elem = ELEM_MOD; goto math;
math:
                CHANGING_PROGRAM(_circuit->AddMath(elem))
                break;
        }

        {
            int elem;
            case MNU_INSERT_EQU: elem = ELEM_EQU; goto cmp;
            case MNU_INSERT_NEQ: elem = ELEM_NEQ; goto cmp;
            case MNU_INSERT_GRT: elem = ELEM_GRT; goto cmp;
            case MNU_INSERT_GEQ: elem = ELEM_GEQ; goto cmp;
            case MNU_INSERT_LES: elem = ELEM_LES; goto cmp;
            case MNU_INSERT_LEQ: elem = ELEM_LEQ; goto cmp;
cmp:
                CHANGING_PROGRAM(_circuit->AddCmp(elem))
                break;
        }
        case MNU_INSERT_RANGE:
            CHANGING_PROGRAM(_circuit->AddRange())
            break;
        case MNU_INSERT_SERVO_MOVE:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_MOVE))
            break;
        case MNU_INSERT_SERVO_HOME:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_HOME))
            break;
        case MNU_INSERT_SERVO_ENABLE:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_ENABLE))
            break;
        case MNU_INSERT_SERVO_JOG:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_JOG))
            break;
        case MNU_INSERT_SERVO_STOP:
            CHANGING_PROGRAM(_circuit->AddServo(ELEM_SERVO_STOP))
            break;
        case MNU_INSERT_ST_CALL:
            CHANGING_PROGRAM(_circuit->AddStCall())
            break;
        case MNU_ST_CALL_ADD_INPUT:
            CHANGING_PROGRAM(_circuit->AddStCallInputBranch())
            break;
        case MNU_MAKE_NORMAL:
            CHANGING_PROGRAM(_circuit->MakeNormalSelected())
            break;

        case MNU_NEGATE:
            CHANGING_PROGRAM(_circuit->NegateSelected())
            break;

        case MNU_MAKE_SET_ONLY:
            CHANGING_PROGRAM(_circuit->MakeSetOnlySelected())
            break;

        case MNU_MAKE_RESET_ONLY:
            CHANGING_PROGRAM(_circuit->MakeResetOnlySelected())
            break;

        case MNU_MAKE_RISING:
            CHANGING_PROGRAM(_circuit->MakeRisingSelected())
            break;

        case MNU_MAKE_FALLING:
            CHANGING_PROGRAM(_circuit->MakeFallingSelected())
            break;

        case MNU_UNDO:
            Undo();
            break;

        case MNU_REDO:
            Redo();
            break;

        case MNU_INSERT_RUNG_BEFORE:
            CHANGING_PROGRAM(_circuit->InsertRung(FALSEQ))
            break;

        // ---- CODESYS "LD/FBD" 菜单补进来的命令 ----
        case MNU_INSERT_BRANCH:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            _circuit->AddShortBranchAt(_circuit->GetSelected(), FALSEQ);
            EditorServices::ProgramChanged();
            break;

        case MNU_INSERT_BRANCH_ABOVE:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            _circuit->AddShortBranchAt(_circuit->GetSelected(), TRUEQ);
            EditorServices::ProgramChanged();
            break;

        case MNU_INSERT_PARALLEL_CONTACT_DOWN:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            _circuit->InsertBranchHere(FALSEQ, FALSEQ);
            EditorServices::ProgramChanged();
            break;

        case MNU_INSERT_PARALLEL_CONTACT_UP:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            _circuit->InsertBranchHere(TRUEQ, FALSEQ);
            EditorServices::ProgramChanged();
            break;

        case MNU_UPDATE_STCALL_PARAMS:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            _circuit->UpdateStCallParams();
            EditorServices::ProgramChanged();
            break;

        case MNU_PRUNE_STCALL_PARAMS:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            _circuit->PruneStCallParams();
            EditorServices::ProgramChanged();
            break;

        // 运算块/空运算块：打开输入助手，按选中的目录条目落地（CODESYS 同行为）
        case MNU_INSERT_BOX:
        case MNU_INSERT_BOX_ENENO:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            EditorServices::SetInsertWithoutEn(false);
            InsertViaAssistant();
            break;

        case MNU_INSERT_EMPTY_BOX:
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            EditorServices::SetInsertWithoutEn(true);
            InsertViaAssistant();
            break;

        case MNU_EDIT_OPERAND_COMMENT: {
            if(IsSimulate() || IsMonitor()) break;   // 仿真/监视态不受理
            char name[MAX_NAME_LEN] = "";
            if(!_circuit->SelectedOperandName(name, sizeof(name))) {
                LdUtil::Error(Lang::Tr("请先选中一个带操作数的元件（触点/线圈/定时器/计数器）。"));
                break;
            }
            char desc[MAX_COMMENT_LEN] = "";
            const char *cur = GetIOName(name);
            if(cur) snprintf(desc, sizeof(desc), "%s", cur);
            QStringList labels;
            labels << QString::fromUtf8(name);
            char *dests[1] = { desc };
            if(Dialogs::ShowSimpleDialog(Lang::Tr("Operand comment"), 1, labels,
                                         0x0, 0x0, 0x0, dests)) {
                SetIOName(name, desc);
                ProgramChanged();
            }
            break;
        }

        case MNU_RUNG_EDIT_TITLE: {
            int r = CurrentRungTarget();
            if(r >= 0 && _drawWindow) _drawWindow->StartRungTextEdit(r, FALSEQ);
            break;
        }

        case MNU_RUNG_EDIT_COMMENT: {
            int r = CurrentRungTarget();
            if(r >= 0 && _drawWindow) _drawWindow->StartRungTextEdit(r, TRUEQ);
            break;
        }

        case MNU_RUNG_GOTO:
            if(_drawWindow) _drawWindow->AskGoToRung(CurrentRungTarget());
            break;

        case MNU_INSERT_RUNG_AFTER:
            CHANGING_PROGRAM(_circuit->InsertRung(TRUEQ))
            break;

        case MNU_DELETE_RUNG:
            CHANGING_PROGRAM(_circuit->DeleteSelectedRung())
            break;

        case MNU_PUSH_RUNG_UP:
            CHANGING_PROGRAM(_circuit->PushRungUp())
            break;

        case MNU_PUSH_RUNG_DOWN:
            CHANGING_PROGRAM(_circuit->PushRungDown())
            break;

        case MNU_DELETE_ELEMENT:
            CHANGING_PROGRAM(_circuit->DeleteSelectedFromProgram())
            break;
        case MNU_ADD_TO_PARENT:
            CHANGING_PROGRAM(_circuit->SetShift(AddToParentMenu->isChecked()))
            break;
        case MNU_SIMULATION_MODE:
            ToggleSimulationMode();
            break;

        case MNU_START_SIMULATION:
            StartSimulation();
            break;

        case MNU_STOP_SIMULATION:
            StopSimulation();
            break;

        case MNU_SINGLE_CYCLE:
            _simulate->SimulateOneCycle(TRUEQ);
            break;

        case MNU_COPY_ELEMENT:
            CHANGING_PROGRAM(_circuit->CopyElement())
            break;

        case MNU_MOVE_ELEMENT:
            CHANGING_PROGRAM(_circuit->MoveElement())
            break;

        case MNU_PASTE_ELEMENT:
            CHANGING_PROGRAM(_circuit->PasteElement())
            break;

        case MNU_COPY_RUNG:
            CHANGING_PROGRAM(_circuit->CopyRung())
            break;

        case MNU_MOVE_RUNG:
            CHANGING_PROGRAM(_circuit->MoveRung())
            break;

        case MNU_PASTE_RUNG:
            CHANGING_PROGRAM(_circuit->PasteRung())
            break;

    }
    _drawWindow->repaint();
}
void MainControl::resizeEvent(QResizeEvent *event)
{
    _drawWindow->resize(Scrollbar->size());
}
void MainControl::closeEvent(QCloseEvent* event)
{
    if(CheckSaveUserCancels(true))
        event->ignore();
    else
    {
        event->accept();
    }
}
int MainControl::GetSimulateTimer()const
{
    return _drawWindow->GetSimulateTimer();
}
bool MainControl::IsSimulate()const
{
    return _simulate->IsInSimulateMode();
}
void MainControl::SetShiftDown(bool shift)
{
    return _circuit->SetShift(shift);
}
void MainControl::Release()
{
    // 多实例：每个实例独立释放；全局字体/翻译器不在此处销毁
    for(auto c:_connections){
        disconnect(c);
    }
    _connections.clear();
    if(_fromLD){
        _simulate->ExitSimulation();
        _simulate->SetDrawWindow(nullptr);
        delete _drawWindow;
        delete _ioList;
    }else{
        _builder->Release();
        _circuit->FreeEntireProgram();
        delete _ioList;
        delete _simulate;
        delete _builder;
        delete _drawWindow;
        delete _circuit;
        delete _plc;
    }
    qApp->removeTranslator(&translate);
    if(_thisControl==this)
        _thisControl=nullptr;
}
void MainControl::Init(LadderData* ld)
{
    Qt::WindowFlags flags=Qt::Dialog;
    flags |=Qt::WindowMinMaxButtonsHint|Qt::WindowCloseButtonHint;
    setWindowFlags(flags);
    _drawWindow=new DrawWidget(this);
    if(ld==nullptr){
        _fromLD=false;
        _plc=new PlcProgram();
        _circuit=new Circuit(_plc);
        _builder=new IntCodeBuilder(_plc);
        _simulate=new Simulate(_plc,_builder,_drawWindow);
        _ioList=new IOList(_plc,_simulate,IoList);
    }else{
        _fromLD=true;
        _plc=ld->plc;
        _circuit=ld->circuit;
        _builder=ld->builder;
        _simulate=ld->simulate;
        _simulate->SetDrawWindow(_drawWindow);
        _ioList=new IOList(_plc,_simulate,IoList);
    }
    LoadLang();
    QSize MwSize(1024,720);
    setWindowIcon(QIcon(LDMICRO_ICON));
    MainMenu=new QMenuBar(this);
    setWindowTitle(QObject::tr("LDDiagram"));
    resize(MwSize);
    CreateToolBar();
    MakeMainWindowMenus();
    UiPort::MakeDialogBoxClass();
    MakeMainWindowControls();
    MainWindowResized();
    MenuHandler();
    _drawWindow->InitForDrawing();
    if(!_fromLD)
        _circuit->NewProgram();
    else{
        MainMenu->setVisible(false);
        EasyAccessTool->setVisible(false);
    }
    strcpy(CurrentSaveFile, "");
    //show();
    GenerateIoListDontLoseSelection();
    UpdateMainWindowTitleBar();
    _connections.append(QObject::connect(IoList, &QTreeWidget::itemActivated,this, &MainControl::ActivateItem));
    _connections.append(QObject::connect(_circuit, &Circuit::EnabledMenu,this, &MainControl::SetMenusEnabled));
    _connections.append(QObject::connect(_circuit, &Circuit::SelectedGxAfterNext,_drawWindow,
                                        &DrawWidget::SelectedAfterNextPaint));
    _connections.append(QObject::connect(_circuit, &Circuit::ScrollSelectedIntoViewAfterNext,_drawWindow,
                                        &DrawWidget::ScrollSelectedIntoViewAfterNextPaintOn));
    _connections.append(QObject::connect(_circuit, &Circuit::UndoEnabled,this, [this](BOOL undoEnabled, BOOL redoEnabled,BOOL update){
        SetUndoEnabled(undoEnabled,redoEnabled);
        if(update){
            RefreshControlsToSettings();
            _drawWindow->repaint();
        }
    }));
    _connections.append(QObject::connect(_simulate, &Simulate::UpdateSettings,this, &MainControl::RefreshControlsToSettings));
    _connections.append(QObject::connect(_simulate, &Simulate::Update,this, [this](){
        _drawWindow->repaint();
        RefreshControlsToSettings();
    }));
    _thisControl=this;
    if(_fromLD){
        _simulate->InitSimulation();
    }
}
MainControl* MainControl::_thisControl=nullptr;
void EditorServices::ProgramChanged()
{
    MainControl::_thisControl->ProgramChanged();
}
void MainControl::SetIOName(char* name,char* desc)
{
    _simulate->SetName(name,desc);
}
const char* MainControl::GetIOName(char* name)const
{
    return _simulate->GetName(name);
}
void EditorServices::AddDescription(char *name, char *desc)
{
    MainControl::_thisControl->SetIOName(name,desc);
}
const char* EditorServices::GetDescription(char* name)
{
    return MainControl::_thisControl->GetIOName(name);
}
