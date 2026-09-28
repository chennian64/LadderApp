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
void SetStCallCatalog(const QList<StCallPouInfo>& cat) { _stCallCatalog = cat; }
QList<StCallPouInfo> GetStCallCatalog() { return _stCallCatalog; }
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
    SetMenuBackgroundBlur(ArithmeticMenu);
    SetMenuBackgroundBlur(FileMenu);
    SetMenuBackgroundBlur(InstructionMenu);
    SetMenuBackgroundBlur(EditMenu);
    SetMenuBackgroundBlur(SimulateMenu);
    SetMenuBackgroundBlur(TimersMenu);
    SetMenuBackgroundBlur(CountersMenu);
    SetMenuBackgroundBlur(ComparisonMenu);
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
    MainMenu->addMenu(EditMenu);
    MainMenu->addMenu(InstructionMenu);
    MainMenu->addMenu(SimulateMenu);
    return FileMenu;
}
static QTranslator translate;
void MainControl::LoadLang(void)
{
    Configuration config;
    auto lang=config.getString("language");
    if(lang=="chisim"){
        if(translate.load(":/cn.qm")){
            qApp->installTranslator(&translate);
        }
    }else{
        qApp->removeTranslator(&translate);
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
    QStatusBar* StatusGrid = new QStatusBar(this);
    PackBoxMenu->addWidget(splitter);
    for(int i = 0; i<3;i++)
    {
        StatusBar[i] = new QLabel(StatusGrid);
        StatusBar[i]->setText(QObject::tr("LDDiagram Started"));
        StatusGrid->addPermanentWidget(StatusBar[i], 1);
    }
    PackBoxMenu->addWidget(StatusGrid);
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
    EnableMenuItemQ(EditMenu, PushRungUpMenu,
        canPushUp ? MF_ENABLEDQ : MF_GRAYEDQ);
    EnableMenuItemQ(EditMenu, PushRungDownMenu,
        canPushDown ? MF_ENABLEDQ : MF_GRAYEDQ);
    EnableMenuItemQ(EditMenu, DeleteRungMenu,
        (_plc->numRungs > 1) ? MF_ENABLEDQ : MF_GRAYEDQ);

    EnableMenuItemQ(InstructionMenu, NegateMenu,
        canNegate ? MF_ENABLEDQ : MF_GRAYEDQ);
    EnableMenuItemQ(InstructionMenu, MakeNormalMenu,
        canNormal ? MF_ENABLEDQ : MF_GRAYEDQ);
    EnableMenuItemQ(InstructionMenu, MakeRisingMenu,
        canRising ? MF_ENABLEDQ : MF_GRAYEDQ);
    EnableMenuItemQ(InstructionMenu, MakeFallingMenu,
        canFalling ? MF_ENABLEDQ : MF_GRAYEDQ);
    EnableMenuItemQ(InstructionMenu, MakeResetOnlyMenu,
        canResetOnly ? MF_ENABLEDQ : MF_GRAYEDQ);
    EnableMenuItemQ(InstructionMenu, MakeSetOnlyMenu,
        canSetOnly ? MF_ENABLEDQ : MF_GRAYEDQ);

    EnableMenuItemQ(InstructionMenu, InsertCommentMenu,
        canInsertComment ? MF_ENABLEDQ : MF_GRAYEDQ);

    EnableMenuItemQ(EditMenu, DeleteElementMenu,
        canDelete ? MF_ENABLEDQ : MF_GRAYEDQ);

    int t;
    t = canInsertEnd ? MF_ENABLEDQ : MF_GRAYEDQ;
    EnableMenuItemQ(InstructionMenu, InsertCoilMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertResMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertMovMenu, t);
    EnableMenuItemQ(InstructionMenu, ArithmeticMenu, t);

    EnableMenuItemQ(InstructionMenu, InsertAddMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertSubMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertMulMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertDivMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertAndMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertOrMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertXorMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertNotMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertNegMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertModMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertShlMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertShrMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertRolMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertRorMenu, t);

    EnableMenuItemQ(InstructionMenu, InsertCtcMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertShiftRegMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertLutMenu, t);

    // Disable tool buttons along with menus
    EnableMenuItemQ(nullptr, CoilBtn, t);
    EnableMenuItemQ(nullptr, NegCoilBtn, t);
    EnableMenuItemQ(nullptr, SetCoilBtn, t);
    EnableMenuItemQ(nullptr, ResetCoilBtn, t);
    EnableMenuItemQ(nullptr, MovBtn, t);
    EnableMenuItemQ(nullptr, ShlBtn, t);
    EnableMenuItemQ(nullptr, AddBtn, t);
    EnableMenuItemQ(nullptr, SubBtn, t);
    EnableMenuItemQ(nullptr, MulBtn, t);
    EnableMenuItemQ(nullptr, DivBtn, t);

    t = canInsertOther ? MF_ENABLEDQ : MF_GRAYEDQ;
    EnableMenuItemQ(InstructionMenu, InsertTonMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertTofMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertOsrMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertOsfMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertRtoMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertContactsMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertCtuMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertCtdMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertEquMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertNeqMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertGrtMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertGeqMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertLesMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertLeqMenu, t);
    EnableMenuItemQ(InstructionMenu, InsertRangeMenu, t);
    EnableMenuItemQ(nullptr, ContactBtn, t);
    EnableMenuItemQ(nullptr, NegContactBtn, t);
    EnableMenuItemQ(nullptr, RisingContactBtn, t);
    EnableMenuItemQ(nullptr, FallingContactBtn, t);
    EnableMenuItemQ(nullptr, TonBtn, t);
    EnableMenuItemQ(nullptr, TofBtn, t);
    EnableMenuItemQ(nullptr, CtuBtn, t);
    EnableMenuItemQ(nullptr, CtdBtn, t);
    EnableMenuItemQ(nullptr, EqCmpBtn, t);
    EnableMenuItemQ(nullptr, NeqCmpBtn, t);
}

//-----------------------------------------------------------------------------
// Set the enabled state of the undo/redo menus.
//-----------------------------------------------------------------------------
void MainControl::SetUndoEnabled(BOOL undoEnabled, BOOL redoEnabled)
{
    EnableMenuItemQ(EditMenu, UndoMenu, undoEnabled ? MF_ENABLEDQ : MF_GRAYEDQ);
    EnableMenuItemQ(EditMenu, RedoMenu, redoEnabled ? MF_ENABLEDQ : MF_GRAYEDQ);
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
        _drawWindow->KillTimer(_drawWindow, TIMER_BLINK_CURSORQ);
        EnableMenuItemQ(SimulateMenu, StartSimulationMenu, MF_ENABLEDQ);
        EnableMenuItemQ(SimulateMenu, SingleCycleMenu, MF_ENABLEDQ);

        EnableMenuItemQ(FileMenu, OpenMenu, MF_GRAYEDQ);
        EnableMenuItemQ(FileMenu, SaveMenu, MF_GRAYEDQ);
        EnableMenuItemQ(FileMenu, SaveAsMenu, MF_GRAYEDQ);
        EnableMenuItemQ(FileMenu, NewMenu, MF_GRAYEDQ);
        EnableMenuItemQ(TopMenu, EditMenu, MF_GRAYEDQ);
        EnableMenuItemQ(TopMenu, InstructionMenu, MF_GRAYEDQ);
        CheckMenuItemQ(SimulateMenu, SimulationModeMenu, MF_CHECKEDQ);

        // Disable our easy-access toolbox
        EnableMenuItemQ(nullptr, ContactBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, NegContactBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, RisingContactBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, FallingContactBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, CoilBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, NegCoilBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, SetCoilBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, ResetCoilBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, MovBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, ShlBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, AddBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, SubBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, MulBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, DivBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, TonBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, TofBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, CtuBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, CtdBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, EqCmpBtn, MF_GRAYEDQ);
        EnableMenuItemQ(nullptr, NeqCmpBtn, MF_GRAYEDQ);

        if(!_simulate->ClearSimulationData()){
            ToggleSimulationMode();
        }
    }
    else {
        RealTimeSimulationRunning = FALSEQ;
        _drawWindow->KillTimer(_drawWindow, TIMER_SIMULATEQ);
        _drawWindow->SetTimer(_drawWindow, TIMER_BLINK_CURSORQ, 500);
        EnableMenuItemQ(SimulateMenu, StartSimulationMenu, MF_GRAYEDQ);
        EnableMenuItemQ(SimulateMenu, StopSimulationMenu, MF_GRAYEDQ);
        EnableMenuItemQ(SimulateMenu, SingleCycleMenu, MF_GRAYEDQ);

        EnableMenuItemQ(FileMenu, OpenMenu, MF_ENABLEDQ);
        EnableMenuItemQ(FileMenu, SaveMenu, MF_ENABLEDQ);
        EnableMenuItemQ(FileMenu, SaveAsMenu, MF_ENABLEDQ);
        EnableMenuItemQ(FileMenu, NewMenu, MF_ENABLEDQ);

        EnableMenuItemQ(TopMenu, EditMenu, MF_ENABLEDQ);
        EnableMenuItemQ(TopMenu, InstructionMenu, MF_ENABLEDQ);

        //Enable our Easy-access Toolbar
        WhatCanWeDoFromCursorAndTopology();

        CheckMenuItemQ(SimulateMenu, SimulationModeMenu, MF_UNCHECKEDQ);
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
    EnableMenuItemQ(SimulateMenu, StartSimulationMenu, MF_GRAYEDQ);
    EnableMenuItemQ(SimulateMenu, StopSimulationMenu, MF_ENABLEDQ);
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

    EnableMenuItemQ(SimulateMenu, StartSimulationMenu, MF_ENABLEDQ);
    EnableMenuItemQ(SimulateMenu, StopSimulationMenu, MF_GRAYEDQ);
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
        ProgramChanged();\
        } \
    }
BOOL MainControl::CheckSaveUserCancels(bool close)
{
    _needSave=false;
    if(!ProgramChangedNotSaved) {
        // no problem
        return FALSEQ;
    }

    int r = MessageBoxQ(QObject::tr("The program has changed since it was last saved.\r\n\r\n"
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

    if(!GetSaveFileNameQ(&ofn))
        return FALSEQ;
    QJsonObject prog;
    if(!_circuit->SaveProjectToBuffer(prog)) {
        Error(_("Couldn't write to '%s'."), CurrentSaveFile);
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
                Error(_("Couldn't write to '%s'."), CurrentSaveFile);
                return FALSEQ;
            }
        }catch (...) {
            Error(_("Couldn't write to '%s'."), CurrentSaveFile);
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
            Error(_("Couldn't write to '%s'."), CurrentSaveFile);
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
                    Error(_("Couldn't write to '%s'."), CurrentSaveFile);
                    return FALSEQ;
                }
            }catch (...) {
                Error(_("Couldn't write to '%s'."), CurrentSaveFile);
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
        Error(_("Couldn't open '%s'."), "buffer");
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
            Error(_("Couldn't open '%s'."), fileName.toUtf8().data());
            CurrentSaveFile[0] = '\0';
        } else {
            ProgramChangedNotSaved = FALSEQ;
            UpdateMainWindowTitleBar();
            strcpy(CurrentSaveFile, fileName.toUtf8());
            _circuit->UndoFlush();
        }
    }else{
        Error(_("Couldn't open '%s'."), fileName.toUtf8().data());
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

    if(!GetOpenFileNameQ(&ofn))
        return;
    QFile file(tempSaveFile);
    if(file.open(QIODevice::ReadOnly)){
        auto doc=QJsonDocument::fromJson(file.readAll());
        auto prog=doc.object();
        file.close();
        if(!_circuit->LoadProjectFromBuffer(prog)) {
            Error(_("Couldn't open '%s'."), tempSaveFile);
            CurrentSaveFile[0] = '\0';
        } else {
            ProgramChangedNotSaved = TRUEQ;
            UpdateMainWindowTitleBar();
            strcpy(CurrentSaveFile, tempSaveFile);
            _circuit->UndoFlush();
        }
    }else{
        Error(_("Couldn't open '%s'."), tempSaveFile);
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
    NMHDRQ h;
    h.code = LVN_ITEMACTIVATEQ;
    h.TreeFrom = IoList;
    h.item.iItem = IoList->indexOfTopLevelItem(item);
    h.item.iSubItem = column;
    _ioList->IoListProc(&h);
}
void MainControl::EditSelectedElement()
{
    CHANGING_PROGRAM(_circuit->EditSelectedElement())
}
void MainControl::EditElementMouseDoubleclick(int x, int y)
{
    auto sim=IsSimulate();
    if(!sim){
        CHANGING_PROGRAM(_circuit->EditElementMouseDoubleclick(x,y,_simulate))
    }else{
        _circuit->EditElementMouseDoubleclick(x,y,_simulate);
    }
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
void MainControl::MoveCursorKeyboard(int keyCode)
{
    _circuit->MoveCursorKeyboard(keyCode);
}
void MainControl::MoveCursorMouseClick(int x, int y)
{
    _circuit->MoveCursorMouseClick(x,y,_drawWindow->GetColsAvailable());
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
            CHANGING_PROGRAM(_circuit->AddComment(_("--add comment here--")))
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
int MainControl::GetCursorTimer()const
{
    return _drawWindow->GetCursorTimer();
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
    if(_thisControl!=nullptr){
        ReleaseFont();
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
        _thisControl=nullptr;
    }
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
    MakeDialogBoxClass();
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
    _drawWindow->SetTimer(_drawWindow, TIMER_BLINK_CURSORQ, 500);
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
void ProgramChanged()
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
void AddDescription(char *name, char *desc)
{
    MainControl::_thisControl->SetIOName(name,desc);
}
const char* GetDescription(char* name)
{
    return MainControl::_thisControl->GetIOName(name);
}
