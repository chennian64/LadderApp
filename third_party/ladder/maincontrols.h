#ifndef MAINCONTROLS_H
#define MAINCONTROLS_H
#include "export.h"
#include "ldmicro.h"
#include <QToolBar>
#include <QIcon>
#include <QStringList>
class IOList;
class QStatusBar;
class Simulate;
class Circuit;
class DrawWidget;
class IntCodeBuilder;
struct LadderData {
    PlcProgram* plc{nullptr};
    Circuit* circuit{nullptr};
    IntCodeBuilder* builder{nullptr};
    Simulate* simulate{nullptr};
    bool isAttached{false};
    bool isInEditor{false};
    int lastTime{0};
};

// ST_CALL 目录结构（StCallParamInfo / StCallPouInfo）已挪到 ldmicro.h：
// 梯形图库内的对话框（输入助手、ST_CALL 配置）也要用，而 ldmicro.h 不 include 本文件。
/// 编辑器服务入口：对话框/绘制代码通知与查询主控件状态（原全局函数收口于此）
class LD_EXPORT EditorServices {
public:
    EditorServices() = delete;
    static void ProgramChanged();
    static void AddDescription(char *name, char *desc);
    static const char* GetDescription(char *name);
    static void SetStCallCatalog(const QList<StCallPouInfo>& cat);
    static QList<StCallPouInfo> GetStCallCatalog();
    // 插入运算框的 EN/ENO 选择（CODESYS 式）：开启后，比较/数学/传送指令
    // 插入为"无 EN/ENO 版本"（首行仅类型名，能量线穿过框缘）；
    // 定时器/计数器/RS 等功能块恒带 EN/ENO，不受影响
    static void SetInsertWithoutEn(bool on);
    static bool IsInsertWithoutEn();
};
// LD_EXPORT：编辑器（ladderEditor）经 DLL 直接嵌入 MainControl
class LD_EXPORT MainControl:public QDialog
{
    Q_OBJECT
private:
    QAction* ContactBtn{nullptr};
    QAction* NegContactBtn{nullptr};
    QAction* RisingContactBtn{nullptr};
    QAction* FallingContactBtn{nullptr};
    QAction* CoilBtn{nullptr};
    QAction* NegCoilBtn{nullptr};
    QAction* SetCoilBtn{nullptr};
    QAction* ResetCoilBtn{nullptr};
    QAction* RsBtn{nullptr};
    QAction* ResetTimerBtn{nullptr};
    QAction* TonBtn{nullptr};
    QAction* TofBtn{nullptr};
    QAction* RtoBtn{nullptr};
    QAction* EqCmpBtn{nullptr};
    QAction* NeqCmpBtn{nullptr};
    QAction* MovBtn{nullptr};
    QAction* ShlBtn{nullptr};
    QAction* AddBtn{nullptr};
    QAction* SubBtn{nullptr};
    QAction* MulBtn{nullptr};
    QAction* DivBtn{nullptr};
    QAction* CtuBtn{nullptr};
    QAction* CtdBtn{nullptr};
    QToolBar* EasyAccessTool{nullptr};
    QLabel* StatusBar[3]{};
    MenuPtr FileMenu{nullptr};
    MenuPtr EditMenu{nullptr};
    MenuPtr InstructionMenu{nullptr};
    MenuPtr SimulateMenu{nullptr};
    MenuPtr LdFbdMenu{nullptr};      // CODESYS 式 LD/FBD 菜单
    MenuPtr TopMenu{nullptr};
    MenuPtr ScrollWindow{nullptr};
    QAction* NewMenu{nullptr};
    QAction* OpenMenu{nullptr};
    QAction* SaveMenu{nullptr};
    QAction* SaveAsMenu{nullptr};
    QAction* ExitMenu{nullptr};
    QAction* UndoMenu{nullptr};
    QAction* RedoMenu{nullptr};
    QAction* PushRungUpMenu{nullptr};
    QAction* PushRungDownMenu{nullptr};
    QAction* InsertRungBeforeMenu{nullptr};
    QAction* InsertRungAfterMenu{nullptr};
    QAction* DeleteElementMenu{nullptr};
    QAction* DeleteRungMenu{nullptr};
    QAction* CopyElementMenu{nullptr};
    QAction* MoveElementMenu{nullptr};
    QAction* PasteElementMenu{nullptr};
    QAction* CopyRungMenu{nullptr};
    QAction* MoveRungMenu{nullptr};
    QAction* PasteRungMenu{nullptr};
    QAction* AddToParentMenu{nullptr};
    QAction* InsertCommentMenu{nullptr};
    QAction* InsertContactsMenu{nullptr};
    QAction* InsertCoilMenu{nullptr};
    QAction* InsertTonMenu{nullptr};
    QAction* InsertTofMenu{nullptr};
    QAction* InsertRtoMenu{nullptr};
    QAction* InsertResMenu{nullptr};
    QAction* InsertRsMenu{nullptr};
    QAction* InsertOsrMenu{nullptr};
    QAction* InsertOsfMenu{nullptr};
    QAction* InsertCtuMenu{nullptr};
    QAction* InsertCtdMenu{nullptr};
    QAction* InsertCtcMenu{nullptr};
    QAction* InsertAddMenu{nullptr};
    QAction* InsertSubMenu{nullptr};
    QAction* InsertMulMenu{nullptr};
    QAction* InsertDivMenu{nullptr};
    QAction* InsertModMenu{nullptr};
    QAction* InsertAndMenu{nullptr};
    QAction* InsertOrMenu{nullptr};
    QAction* InsertXorMenu{nullptr};
    QAction* InsertNotMenu{nullptr};
    QAction* InsertNegMenu{nullptr};
    QAction* InsertShlMenu{nullptr};
    QAction* InsertShrMenu{nullptr};
    QAction* InsertRolMenu{nullptr};
    QAction* InsertRorMenu{nullptr};
    QAction* InsertMovMenu{nullptr};
    QAction* InsertEquMenu{nullptr};
    QAction* InsertNeqMenu{nullptr};
    QAction* InsertGrtMenu{nullptr};
    QAction* InsertGeqMenu{nullptr};
    QAction* InsertLesMenu{nullptr};
    QAction* InsertLeqMenu{nullptr};
    QAction* InsertRangeMenu{nullptr};
    QAction* InsertShiftRegMenu{nullptr};
    QAction* InsertLutMenu{nullptr};
    QAction* InsertServoMoveMenu{nullptr};
    QAction* InsertServoHomeMenu{nullptr};
    QAction* InsertServoEnableMenu{nullptr};
    QAction* InsertServoJogMenu{nullptr};
    QAction* InsertServoStopMenu{nullptr};
    QAction* InsertStCallMenu{nullptr};
    QAction* StCallAddInputMenu{nullptr};
    MenuPtr  ServoMenu{nullptr};
    QAction* MakeNormalMenu{nullptr};
    QAction* NegateMenu{nullptr};
    QAction* MakeRisingMenu{nullptr};
    QAction* MakeFallingMenu{nullptr};
    QAction* MakeSetOnlyMenu{nullptr};
    QAction* MakeResetOnlyMenu{nullptr};
    MenuPtr  ArithmeticMenu{nullptr};
    QAction* SimulationModeMenu{nullptr};
    QAction* StartSimulationMenu{nullptr};
    QAction* StopSimulationMenu{nullptr};
    QAction* SingleCycleMenu{nullptr};
    int   ScrollWidth{0};
    int   ScrollHeight{0};
    BOOL  NeedHoriz{false};
    QTreeWidget*  IoList{nullptr};
    int   IoListSelectionPoint{0};
    BOOL  IoListOutOfSync{false};
    UINT  IoListHeight = 100;
    int   IoListTop{0};
    BOOL  RealTimeSimulationRunning{false};
    QMenuBar* MainMenu{nullptr};
    QStatusBar* MainStatusBar{nullptr};
    Simulate* _simulate{nullptr};
    char   CurrentSaveFile[MAX_PATH]{};
    PlcProgram* _plc;
    BOOL ProgramChangedNotSaved{false};
    QIcon*   MWIcon{nullptr};
    QScrollArea*  Scrollbar{nullptr};
    QSignalMapper* CommandMapper{nullptr};
    Circuit* _circuit{nullptr};
    DrawWidget* _drawWindow{nullptr};
    IOList* _ioList{nullptr};
    IntCodeBuilder* _builder{nullptr};
    bool _fromLD{false};
    int  m_lastRungTarget{-1};   // 最近一次网络右键菜单点中的梯级
    QList<QMetaObject::Connection> _connections;
    bool _needSave{false};
public:
    static MainControl* _thisControl;
public:
    MainControl()=default;
    ~MainControl()override=default;
    MenuPtr MakeMainWindowMenus(void);
    // CODESYS 式 "LD/FBD" 菜单：把散在 Edit/Instructions 里的命令按 CODESYS 的
    // 条目与顺序重排一遍，并补上原来没有的分支/参数/网络标题等命令
    void BuildLdFbdMenu();
    PlcProgram* GetProg()const{return _plc;}
    void LoadLang(void);
    void MakeMainWindowControls(void);
    void UpdateMainWindowTitleBar(void);
    void SetMenusEnabled(BOOL canNegate, BOOL canNormal, BOOL canRising,BOOL canFalling,
                         BOOL canResetOnly,BOOL canSetOnly, BOOL canDelete, BOOL canInsertEnd,
                         BOOL canInsertOther,BOOL canPushDown, BOOL canPushUp, BOOL canInsertComment);
    void SetUndoEnabled(BOOL undoEnabled, BOOL redoEnabled);
    void ToggleSimulationMode(void);
    void RefreshControlsToSettings(void);
    void GenerateIoListDontLoseSelection(void);
    void MainWindowResized(void);
    void StartSimulation(void);
    void StopSimulation(void);
    void ToolBarHandler(void);
    void CreateToolBar(void);
    void MenuHandler(void);
    void Init(LadderData* ld=nullptr);
    void EditSelectedElement();
    void EditElementMouseDoubleclick(int x, int y);
    // 框外实参方块（PT/PV、输出值/变量方块）双击：选中该元件并进入编辑
    void EditElementLeaf(ElemLeaf *leaf);
    void Undo();
    void Redo();
    BOOL CanUndo();
    BOOL CanRedo();
    void UndoFlush();
    void MoveCursorKeyboard(int keyCode);
    void MoveCursorMouseClick(int x, int y);
    BOOL MoveCursorTopLeft(void);
    void MoveCursorNear(int gx, int gy);
    // 拉线连接（CODESYS 式）：拖拽两端网格坐标，重构为并联支路
    // srcIsWire/dstIsWire：两端是否按/落在画出来的走线上（由 DrawWidget 按像素
    // 线段判定）；两端都是走线时落地生成短接支路而非新触点支路
    bool WireConnect(int gxSrc, int gySrc, int gxDst, int gyDst,
                     bool srcIsWire = false, bool dstIsWire = false);
    void SelectElement(int gx, int gy, int state);
    void ProcessMenu(int code);
    // 网络（梯级）右键菜单：命令直接作用于点名的那个梯级，不依赖光标选中——
    // 折叠起来的梯级在显示矩阵里没有登记格，靠光标定位不到它
    void ProcessRungMenu(int code, int rung);
    // 表头原地编辑提交（程序段名称 / 网络注释）
    void CommitRungText(int rung, BOOL forComment, const char *text);
    // 网络级命令的目标梯级：光标所在梯级优先，取不到（比如折叠了）就用最近一次
    // 右键菜单点中的那个
    int CurrentRungTarget() const;
    // 打开 CODESYS 式"输入助手"，按选中的目录条目落地一个元件/指令盒
    void InsertViaAssistant();
    bool IsSimulate()const;
    // 编辑器（ladderEditor）把本控件作为页签内嵌时调用：收掉自带的菜单栏/工具栏/
    // 状态栏（主窗口已有一套，重复显示即"窗口里的窗口"），并停用 File 菜单里会
    // 绕过工程文档的 New/Open/Save/SaveAs/Exit（其 Ctrl+S/Ctrl+O 同时让位给主窗口）。
    // 编辑能力保留：字母快捷键、右键菜单、主窗口"编辑"菜单经 CopySelected 等转发。
    void SetEmbeddedMode(void);
    // 编辑命令转发（嵌入时主窗口"编辑"菜单的出口）
    void CopySelected();
    void CutSelected();
    void PasteSelected();
    void DeleteSelected();
    void SetShiftDown(bool shift);
    bool IsMonitor()const{return _fromLD;}
    Circuit* GetCircuit()const{return _circuit;}
    QScrollArea* GetScrollArea()const{return Scrollbar;}
    int GetIOListTop()const{return IoListTop;}
    int GetSimulateTimer()const;
    void UndoRemember();
    void ProgramChanged(void);
    Simulate* GetSimulate()const{return _simulate;}
    void Release();
    void Load(const QString& fileName);
    void LoadJson(const QJsonObject& obj);
    QJsonObject SaveJson();
    bool NeedSave()const{return _needSave;}
    void SetIOName(char* name,char* desc);
    const char* GetIOName(char* name)const;
    BOOL CheckSaveUserCancels(bool close=false);
    QMenuBar* GetMenuBar()const{return MainMenu;}
public:
    void resizeEvent(QResizeEvent *event)override;
    void closeEvent(QCloseEvent* event)override;
private:
    BOOL SaveAsDialog(void);
    BOOL SaveProgram(void);
    void OpenDialog(void);
    void ActivateItem(QTreeWidgetItem* item, int column);
    void WhatCanWeDoFromCursorAndTopology();
Q_SIGNALS:
    void onSave(const char* doc);
};


#endif // MAINCONTROLS_H
