#ifndef MAINCONTROLS_H
#define MAINCONTROLS_H
#include "export.h"
#include "ldmicro.h"
#include <QToolBar>
#include <QIcon>
#include <QStringList>
class IOList;
class Simulate;
class Circuit;
class DrawWidget;
class IntCodeBuilder;
typedef struct tagLadderData{
    PlcProgram* plc{nullptr};
    Circuit* circuit{nullptr};
    IntCodeBuilder* builder{nullptr};
    Simulate* simulate{nullptr};
    bool isAttached{false};
    bool isInEditor{false};
    int lastTime{0};
}LadderData;

// ST_CALL 可调用 POU 目录：编辑器在 ST 源加载/变更后注入（SetStCallCatalog），
// 供 ST_CALL 插入/编辑对话框展示 POU 列表与形参接口（对话框在梯形图库内，
// 无法直接访问 stengine）。
struct LD_EXPORT StCallPouInfo {
    QString name;
    bool isFunctionBlock = false;
    QStringList inputs;   // FB: VAR_INPUT 名；FUNCTION: 可传入形参（全部 VAR）
    QStringList outputs;  // FB: VAR_OUTPUT 名；FUNCTION: 单元素 = 返回值名
};
LD_EXPORT void SetStCallCatalog(const QList<StCallPouInfo>& cat);
LD_EXPORT QList<StCallPouInfo> GetStCallCatalog();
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
    QList<QMetaObject::Connection> _connections;
    bool _needSave{false};
public:
    static MainControl* _thisControl;
public:
    MainControl()=default;
    ~MainControl()override=default;
    MenuPtr MakeMainWindowMenus(void);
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
    void Undo();
    void Redo();
    BOOL CanUndo();
    BOOL CanRedo();
    void UndoFlush();
    void MoveCursorKeyboard(int keyCode);
    void MoveCursorMouseClick(int x, int y);
    BOOL MoveCursorTopLeft(void);
    void MoveCursorNear(int gx, int gy);
    void SelectElement(int gx, int gy, int state);
    void ProcessMenu(int code);
    bool IsSimulate()const;
    void SetShiftDown(bool shift);
    bool IsMonitor()const{return _fromLD;}
    Circuit* GetCircuit()const{return _circuit;}
    QScrollArea* GetScrollArea()const{return Scrollbar;}
    int GetIOListTop()const{return IoListTop;}
    int GetCursorTimer()const;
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
