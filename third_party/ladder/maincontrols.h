#ifndef MAINCONTROLS_H
#define MAINCONTROLS_H
#include "export.h"
#include "ldmicro.h"
#include <QToolBar>
#include <QIcon>
#include <QStringList>
#include <QVector>
#include <QPair>

class QLineEdit;   // 操作数自动补全（EditorServices::AttachOperandCompleter）

// 拖变量入图的载荷类型：内容是被拖的变量名（UTF-8 文本）。发送端是编辑器的
// POU 变量表 / 交叉引用表（两个地方的实现见 editor/VarDragTable.h），接收端是
// DrawWidget::dropEvent。与工具箱那条拖放（"application/x-LadderApp-ld-insn"，
// 传菜单码）分开：一个说"插什么元件"，一个说"用哪个变量"，语义不同不合并。
constexpr const char *kLdOperandMime = "application/x-LadderApp-ld-operand";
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
class MainControl;
// 批DN：跨 POU 剪贴板同步钩子（让画布右键复制/剪切与方向性粘贴共享系统剪贴板）
class LD_EXPORT EditorServices {
public:
    EditorServices() = delete;
    static void ProgramChanged();
    static void AddDescription(char *name, char *desc);
    static const char* GetDescription(char *name);
    static void SetStCallCatalog(const QList<StCallPouInfo>& cat);
    static QList<StCallPouInfo> GetStCallCatalog();
    // 目录的**引脚规格**版本号：引脚表变一次 +1（同样的表重复注入不 ++）。
    // InsnBoxRows/Cols 把它当输入（ST_CALL 方块的列数 = outs.size()>1 ? 3 : 2，
    // 行数 = max(ins,outs)），而目录是宿主异步注入的 —— 它必须进 LayoutEpoch，
    // 否则目录到达前算好的布局缓存会一直按"没有引脚"的旧规格复命，落笔按新
    // 规格画，advance/行高就对不上（ld_layout advance mismatch which=0x42）。
    static unsigned long long StCallCatalogGen();
    // CODESYS 式"输入助手"跨 DLL 出口。Dialogs::ShowInsertAssistant 本身不在
    // LD_EXPORT 里（那是梯形图库内部对话框），编辑器要复用它（FBD 插 POU 块、
    // LD 插入助手）就得从这里过一道 —— EditorServices 正是为此存在的服务面。
    static bool ShowInsertAssistant(const QList<StCallPouInfo>& cat,
                                    StCallPouInfo* out, QWidget* parent = nullptr);
    // 插入运算框的 EN/ENO 选择（CODESYS 式）：开启后，比较/数学/传送/RANGE 与
    // RES/RS/查表 插入为"无 EN/ENO 版本"（首行仅类型名，能量线穿过框缘）。
    // Fix (2026-10-07): this used to claim EN/ENO is obligatory for FB-style
    // elements and listed RS among them. CODESYS treats EN/ENO as a box modifier
    // that any box may drop, so RS/RES/LUT now honour the flag too. Only the
    // elements whose trigger *is* the rung power flow cannot drop it (timer,
    // counter, shift register, servo, ST_CALL) - they call TakeNoEnNotice().
    static void SetInsertWithoutEn(bool on);
    static bool IsInsertWithoutEn();
    // One-shot "the modifier does not apply to this element" notice. The latch
    // is reset every time the flag is switched on, so a user who turns the
    // option on and then inserts a timer gets told once - instead of only once
    // per process, which made every later insert look silently wrong.
    static bool TakeNoEnNotice();
    // LD 编辑风格（CODESYS 式）：开启后空程序段渲染为贯通导线（内部仍是占位叶，
    // 点它选中、插入即替换，行为不变），并在选中元件左/右缘显示插入点刻线；
    // 关闭 = 经典 LDmicro 观感（空段画 "--"、无刻线）。只影响绘制层，
    // 模型/序列化/编译全不感知。默认开；编辑器在启动/切换设置时推送。
    static void SetLdCursorStyle(bool codesys);
    static bool IsLdCursorStyle();
    // ---- 属性对话框提交操作数时的符号校验（跨 DLL 钩子的库内出口）----
    // 实现体与钩子存储在 simpledialog.cpp；钩子本体是 export.h 的
    // SetOperandCheckCallback，注册方是编辑器（符号表在那里，库内一张表都没有）。
    // names = 这次要落库的操作数名。CODESYS 式属性框里名字就是一个操作数
    //（变量名或 %IX/%QX/%MX 直接地址；'%' 地址宿主侧直接放行）。返回
    // false = 拦住这次提交，对话框保持打开让用户改名。没注册钩子（独立跑
    // ldmicro）时一律放行 —— 库没有符号表，判不了也不能瞎判。
    // typeHint = 槽的类型提示（LD_OPER_HINT_*，B-2）：宿主"自动声明"时用它决定
    // 声明类型，槽语义由调用点（各属性对话框包装函数）点名。
    static bool CheckOperandNames(const QStringList& names,
                                  int typeHint = LD_OPER_HINT_ANY);
    // 名字是不是当前梯形图程序里的定时器/计数器元件实例（触点引用实例名即读
    // 其完成位，codegen 直接识别，不进工程变量符号表）。属性框对这类名字不走
    // 未声明校验 —— 对应旧版 "Timer pin/Counter pin" 来源单选的放行口径。
    static bool IsTimerCounterOperand(const char* name);
    // 对话框收工、值已写回：通知宿主立刻重算一次未声明红线（LD_NAME_DONE），
    // 让红线"编辑即出"，而不是等 IR 防抖那一轮
    static void NotifyOperandsCommitted();
    // ---- 操作数自动补全（输入框侧的库内出口）----
    // 候选词来自编辑器（跨 DLL 钩子 SetOperandWordsCallback，见 export.h 的说明）；
    // 没注册钩子时返回空表 —— 库里没有符号表，给不出候选也不能拿别的东西凑。
    // AttachOperandCompleter 给一个输入框挂上补全，候选为空时什么都不做
    //（于是"独立跑 ldmicro"与"编辑器里"两种情形共用同一条调用路径）。
    static QStringList OperandWords();
    // 结构化候选（类型/地址/作用域，输入助手的地址列与分组用）：宿主注册了
    // SetOperandTableCallback 就从钩子取；没注册时由 OperandWords 的纯名表
    // 转换而来（type/addr 空、local=-1 未知）—— 两种来源对助手是同一形状
    // （LdOperandCandidate 定义在 ldmicro.h，本文件不重复声明）。
    static QVector<LdOperandCandidate> OperandEntries();
    // ---- 输入助手的类型过滤规则（纯函数：对话框与自检共用同一份口径）----
    // 候选里出现过的类型（去重、保留原拼法、按小写键序）——"类型"下拉的条目
    // （不含"全部类型"那一项）。纯名表返回空表（助手据此不摆下拉）。
    static QStringList OperandTypeChoices(const QVector<LdOperandCandidate>& entries);
    // "类型"下拉的预选下标（0 = "全部类型"，i+1 = types[i]）：type 空、或没命中
    // 任何类型 -> 0。**没命中就退回"全部类型"**是有意的 —— 期望类型可能在本 POU
    // 里一个实例都没有（FBD 盒实例名就是这种：实例名不必是已声明变量），预选到
    // 一个空类型只会让助手一开就是空列表。
    static int OperandTypeComboIndex(const QStringList& types, const QString& type);
    // 单个候选在给定类型过滤下是否入选：type 空 = 不过滤；否则按大小写不敏感
    // 比对候选自带的 type（候选没类型 = 不入选 —— 过滤开着时不给"类型未知"的
    // 名字开后门，否则过滤形同虚设）。
    static bool OperandMatchesType(const LdOperandCandidate& e, const QString& type);
    // 候选的"档位"归属（纯函数：对话框与自检共用同一份口径）。返回值：
    //   0 = 局部变量 / 1 = 全局变量 / 2 = 关键字 / -1 = 不成组（平铺）
    // CODESYS 的 VariableTextCellContext 把关键字摆成**独立的一档**
    //（InputAssistantKeywordsCategory，恒独立于 SeparateLocalAndGlobalVars）；
    // SeparateLocalAndGlobalVars 只管局部/全局那一刀。我方原先把"关键字成组"
    // 绑在 iaSeparateScopes 上，于是默认（分离关）关键字只能混在平表里 ——
    // keywordGroup 把它解耦出来。纯名表（local 全 -1，老宿主）恒 -1：没有
    // 作用域就谈不上分档。
    static int OperandGroupOf(const LdOperandCandidate& e, bool separateScopes,
                              bool keywordGroup);
    static void AttachOperandCompleter(QLineEdit* edit);
    // Panel-side export of the operand input assistant (the "..." button). Like
    // Dialogs::ShowInsertAssistant, Dialogs::ShowOperandAssistant is not in
    // LD_EXPORT (it is an internal ladder-lib dialog); editor-side "..." buttons
    // must go through this service face. true = user picked; *out holds the name.
    // 结构化候选重载：带类型/地址/作用域（地址列与局部/全局分组生效）。
    static bool ShowOperandAssistant(const QVector<LdOperandCandidate>& entries,
                                     const QString& title, const QString& cur,
                                     QString* out, QWidget* parent = nullptr);
    // 带类型过滤的重载：编辑点知道期望类型时给 filter.type，助手按它预选"类型"
    // 下拉（候选没带类型/该类型一个都没有时自动退回"全部类型"）。
    static bool ShowOperandAssistant(const QVector<LdOperandCandidate>& entries,
                                     const QString& title, const QString& cur,
                                     QString* out, QWidget* parent,
                                     const LdOperandFilter& filter);
    // 老签名（纯名表）保留：外部调用方不必跟着改；内部转成结构化候选
    // （type/addr 空、local 未知）。
    static bool ShowOperandAssistant(const QStringList& words, const QString& title,
                                     const QString& cur, QString* out,
                                     QWidget* parent = nullptr);
    // ---- 双击/右键 ST_CALL 盒 -> 打开被调 POU 的源码编辑页 ----
    // 宿主（编辑器）注册钩子：返回 1 = 已打开（工程/源码级库 POU）；0 = 打不了
    // （内建标准/扩展库 POU、目录里查无此名），调用方退回参数映射对话框。
    // 判据在宿主侧：只有它知道哪些 POU 带源码（m_doc.pous）。
    using OpenPouSourceFn = int (*)(const char* pou, void* ctx);
    static void SetOpenPouSourceHook(OpenPouSourceFn fn, void* ctx);
    static bool OpenPouSource(const QString& pou);
    // ---- 在线监视态双击一个值 -> 宿主打开 CODESYS 式"准备值"对话框 ----
    // 监视态下元件不可选中，双击原本没有编辑入口；但 CODESYS 里双击一个值是
    // "为下一次写值/强制准备新值"。画布只负责把双击处的**变量名**交回宿主
    //（只有宿主知道当前运行时是引擎/调试会话/设备，以及该变量当前的值与类型），
    // 由宿主弹对话框并决定后续的 写值 / 强制值 / 释放值。
    using MonitorValueFn = void (*)(const char* name, void* ctx);
    static void SetMonitorValueHook(MonitorValueFn fn, void* ctx);
    static void MonitorValueDoubleClicked(const QString& name);
    // ---- 批BO：在线画布右键「单步到此」-> 宿主（CODESYS 的 Step to this element）----
    // 画布只交出落点那枚元件的断点 key（"R<级>/<下标链>"）。POU 归属与"这一枚能不
    // 能停"的落点校验都在宿主那一处（它才知道当前跑的是本机引擎还是设备会话），
    // 被拒时由宿主把原因摆到状态栏。宿主没注册钩子 = 调试通路没开，菜单里干脆
    // 不出现这一条 —— 与 FBD/CFC/SFC 三张画布同一口径，不留一条点了没反应的项。
    using ElementStepToFn = void (*)(const char* key, void* ctx);
    static void SetElementStepToHook(ElementStepToFn fn, void* ctx);
    static bool HasElementStepToHook();
    static void RequestElementStepTo(const QString& key);
    // ---- 批DJ：在线画布右键「写入值/强制值/释放强制」-> 宿主（对齐 FBD/CFC/SFC）----
    // action: 0 = 写入值, 1 = 强制值, 2 = 释放强制
    using ElementOnlineActionFn = void (*)(const char* varName, int action, void* ctx);
    static void SetElementOnlineActionHook(ElementOnlineActionFn fn, void* ctx);
    static bool HasElementOnlineActionHook();
    static void RequestElementOnlineAction(const QString& varName, int action);
    // ---- 批BR：断点集变了 -> 通知宿主 ----
    // LD 的断点**不落工程文件**（身份就是"元件地址"那条下标链，没有可存的 id），
    // 所以宿主只能靠这一次通知：断点汇总表要重算、本机会话要换命中表、设备会话要
    // 重新折 (seg,pc) 下发。少这一条，在线画布上按了 F9 而设备侧还是旧表 ——
    // "看着设上了、其实没发出去"。与 FBD/SFC/CFC 的 breakpointsChanged 信号同一职责。
    using BpChangedFn = void (*)(void* ctx);
    static void SetBreakpointChangedHook(BpChangedFn fn, void* ctx);
    static void NotifyBreakpointsChanged();
    // ---- 批DN：跨 POU 剪贴板同步钩子（让画布右键复制/剪切与方向性粘贴共享系统剪贴板）----
    using ClipboardSyncFn = void (*)(MainControl* mc, void* ctx);
    using ClipboardHasFn  = bool (*)(void* ctx);
    using ClipboardPullFn = bool (*)(MainControl* mc, void* ctx);
    static void SetClipboardHooks(ClipboardSyncFn pushFn, ClipboardHasFn hasFn,
                                  ClipboardPullFn pullFn, void* ctx);
    static void PushClipboard(MainControl* mc);
    static bool HasExternalClipboard();
    static bool PullClipboard(MainControl* mc);
    // ---- 批DN：LD 画布元件右键符号级操作（0=转到定义, 1=查找所有引用, 2=重命名变量, 3=添加到监视表）----
    using ElementSymbolActionFn = void (*)(const char* name, int action, void* ctx);
    static void SetElementSymbolActionHook(ElementSymbolActionFn fn, void* ctx);
    static bool HasElementSymbolActionHook();
    static void RequestElementSymbolAction(const QString& name, int action);
};
// 库内共用的菜单图标（MainControl::SetMenuIcon 同一条渲染管线）：
// key 以 ':' 开头按 qrc 资源路径渲染（工具条那套单色 SVG），否则按内联
// glyph 键查表（见 maincontrols.cpp MenuIconBody）。墨线色取当前调色板
// 前景色，主题切换后重新取即换色。
LD_EXPORT QIcon LadderMenuIcon(const QString& key);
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
    QAction* InsertConvMenu{nullptr};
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
    // 嵌入模式已把 I/O 列表收掉（监控改由页签上方的变量声明表承担）：
    // 置位后跳过整棵树的重建，别在看不见的控件上白烧
    BOOL  IoListHidden{FALSEQ};
    BOOL  RealTimeSimulationRunning{false};
    QMenuBar* MainMenu{nullptr};
    QStatusBar* MainStatusBar{nullptr};
    Simulate* _simulate{nullptr};
    char   CurrentSaveFile[MAX_PATH]{};
    PlcProgram* _plc{nullptr};   // 必须置空初始化：析构兜底可能在 Init 之前走到
    QIcon*   MWIcon{nullptr};
    QScrollArea*  Scrollbar{nullptr};
    QSignalMapper* CommandMapper{nullptr};
    Circuit* _circuit{nullptr};
    DrawWidget* _drawWindow{nullptr};
    IOList* _ioList{nullptr};
    IntCodeBuilder* _builder{nullptr};
    bool _fromLD{false};
    // 宿主下发的在线监视态：与 _fromLD 一样让 IsMonitor() 为真（从而锁住编辑），
    // 但不能并进 _fromLD —— 那个还承担"工程是从 .ld 文件来的"这层菜单语义。
    bool _monitorMode{false};
    int  m_lastRungTarget{-1};   // 最近一次网络右键菜单点中的梯级
    QList<QMetaObject::Connection> _connections;
    bool _needSave{false};
    bool _released{false};       // Release 幂等闸：显式 Release 后析构兜底再进即空转
    // ---- 菜单图标（实现见 maincontrols.cpp 顶部"菜单图标"一节）----
    // SetMenuIcon 把 action/子菜单与图标键记进登记表并立即渲染；键若以 ':' 开头
    // 按 qrc 资源路径处理（复用工具条图标），否则按内联 SVG glyph 键处理。
    // 调色板变化（主题切换）时 changeEvent → ApplyMenuIcons 按表整体重取，
    // 墨线色跟着调色板走，与工具条 ToolboxIcon 同一口径。
    QVector<QPair<QObject*, QByteArray>> m_menuIconKeys;
    void ApplyOneMenuIcon(QObject* obj, const QByteArray& key);
protected:
    void changeEvent(QEvent* event) override;
public:
    void SetMenuIcon(QObject* obj, const char* key);
    void ApplyMenuIcons();
public:
    static MainControl* _thisControl;
public:
    MainControl()=default;
    ~MainControl()override;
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
    // 线段判定）；两端都是走线时落地生成短接支路而非新触点支路。
    // dstHint：DrawWidget 侧已解析好的落点元件（喂养腿锚定用——落点解析到喂养
    // 方块本体/压在腿行带上时，绘制层改锚到那条腿再交过来）；空则按格反查
    bool WireConnect(int gxSrc, int gySrc, int gxDst, int gyDst,
                     bool srcIsWire = false, bool dstIsWire = false,
                     ElemLeaf *dstHint = nullptr);
    // 元件本体拖动落地（CODESYS 式插入点）：spot 是插入点方位码（复用
    // SELECTED_LEFT/RIGHT/ABOVE/BELOW，由 DrawWidget 经 Circuit::ProbeInsertSpot
    // 探测）。LEFT/RIGHT 走格锚定的 Circuit::DragMoveSelectedElement（内部再走
    // MoveCursorNear 的同一套几何）；ABOVE/BELOW 走 Circuit::DragMoveToParallel
    // 把当前选中元件搬/复制成 target 的上/下并联支路（显式方位，不靠几何推断）。
    // copy=true 为复制。整段事务包在一次 CHANGING_PROGRAM 里，撤销一步到位。
    // SELECTED_INSIDE (G5): dropped dead-centre on a same-family element --
    // whole-element replacement via Circuit::ReplaceSelectedElementAt.
    void DropElementAtSpot(int gx, int gy, ElemLeaf *target, int spot, bool copy);
    // 多选整组拖拽移动/复制落地（单步撤销）
    void DropMultiSelectionAtSpot(int gx, int gy, ElemLeaf *target, int spot, bool copy);
    // Drag-rung reorder landing (G3, CODESYS: drag the network margin bar):
    // move rung `from` to the boundary `before` (see Circuit::MoveRungTo).
    // Same transaction shape as DropElementAtSpot (one undo step).
    void DropRungAt(int from, int before);
    // 左侧栏"新网络"落点（CODESYS 参考图）：在 beforeRung 分界处新建一个网络，
    // 把当前选中元件搬/复制进去（copy=true 为复制）。与 DropElementAtSpot 同口径，
    // 整段事务包在一次 CHANGING_PROGRAM 里（撤销一步到位）。
    void DropElementAsNewRung(int beforeRung, bool copy);
    // 工具箱/变量表拖放落地（并联方位）：把新建叶挂成 target 的上/下并联支路
    //（接管 leaf 所有权），与 ProcessMenu 的插入同口径包在 CHANGING_PROGRAM 里。
    void DropLeafAsParallel(ElemLeaf *target, bool above, int which, ElemLeaf *leaf);
    // 导线删除（CODESYS 式）：删除包含 leaf 的并联支路（整条腿）；leaf 不在
    // 支路里时不动——串联导线是隐式的，模型里没有"断开"表示
    bool DeleteBranchOfLeaf(ElemLeaf *leaf);
    // 把 box 的某个位输入变成喂养支路（CODESYS：BOOL 参数变连线）。row < 0 =
    // 自动取第一个尚未喂养的位输入；row >= 0 = 指定引脚行（在引脚引线上按
    // "插入触点"走这条）。先把 box 设为选中再交给 Circuit（Circuit 的两条加
    // 输入分支路径都以选中项为源），整段包在一次 CHANGING_PROGRAM 里。
    // negated/rising/falling 给支路首触点的形态（默认常开）。
    bool AddBoxInputBranch(ElemLeaf *box, int row,
        BOOL negated = FALSEQ, BOOL rising = FALSEQ, BOOL falling = FALSEQ);
    // Feed-wire re-pin landing (G6, CODESYS: drag a pin piece onto another
    // pin of the same box): move the feed on pin fromRow over to pin toRow.
    // Same transaction shape as DropLeafAsParallel; returns true when the
    // model accepted the re-pin.
    bool DropFeedOnPin(ElemLeaf *box, int fromRow, int toRow);
    // 选中"位输入引脚引线"时的"插入触点"（LD/FBD 菜单/工具条/工具箱共用）：
    // 该 BOOL 形参变成挂触点的喂养支路，与画布上 Ctrl+K 同一条模型路径。
    // 画布的 ShortcutOverride 只拦得住按键，鼠标入口全汇到 ProcessMenu 才第一
    // 次有机会认这个选中态。返回 true = 已按"引脚引线选中"处理（转换失败也在
    // Circuit 层报过错），调用方不再走光标插入；false = 没有引脚选中（或仿真/
    // 监视态），照旧走光标插入。
    bool ContactOnPinSelection(BOOL negated, BOOL rising, BOOL falling);
    void SelectElement(int gx, int gy, int state);
    // 定位到某个梯级里的元件并滚到可见（交叉引用 / 编译诊断的双击跳转用）。
    // path 见 Circuit::SelectElementByPath（"" = 该梯级第一个真实元件；
    // "3"、"3.1" 是容器下标链）。返回 false = 梯级越界或路径不合法，
    // 调用方据此给"找不到"的提示，而不是静默什么都不做。
    BOOL HighlightElement(int rung, const char *path);
    // ---- 批BO：断点身份进设备调试通路（LD 走上 FBD/SFC/CFC 那条已通的链）----
    // 画布上**已启用**的断点清单，元素是 key："R<1起的梯级号>" 或
    // "R<级>/<容器下标链>"。这些字符串与产码侧 CompileLadderToIR 里那条
    // ir["opOwners"] 出自同一个 LdCollectBreakpointKeys，所以逐字节相等；两边一旦
    // 分叉，宿主的 ElementBreakpointOps 就折算出空 (seg,pc) 集，表现成"打了点却
    // 不停"（判据：test/unit/element_bp_test 拿两张表对拍，并要求每个 key 都能反查
    // 回它自己那枚元件）。禁用态不进清单 —— CODESYS 的 Enable/Disable Breakpoint：
    // 标记留着、画布画空心，但不命中。
    QStringList BreakpointKeys() const;
    // 把一个 key 反查回画布元件并滚到可见（设备命中后的高亮 / "单步到此"落点）。
    // 解析刻意留在库里：拼法只有一份，宿主只搬运字符串、不参与拆分规则。
    BOOL HighlightBreakpointKey(const QString &key);
    // 某一枚元件在这棵树里的当前 key（在线右键「单步到此」交出去的那个字符串）。
    // 空串 = 这枚元件没有身份（不属于任何梯级、或是不产码的注释/占位/填充）。
    // 与 BreakpointKeys/产码 opOwners 同源：都问 LdCollectBreakpointKeys 要。
    QString BreakpointKeyOf(const ElemLeaf *leaf) const;
    // 拖变量入图（POU 变量表 / 交叉引用表 / ST 页选中的声明文本 -> 画布）：把操作数
    // 元件落到当前光标处。与工具箱那条拖放（传菜单码）分开：这条传的是**变量名**，
    // 落点插什么由 Circuit::AddOperandAtCursor 按落点闸门决定（触点优先、末端落
    // 线圈）。typeHint 走与属性框同一条符号闸门（EditorServices::
    // CheckOperandNames）：未声明名就地补声明，默认 BOOL（LD 触点/线圈只吃 BOOL）。
    BOOL DropOperandAtCursor(const char *name, int typeHint = LD_OPER_HINT_BOOL);
    // 拖操作数到既有触点/线圈 Inside：仅替换操作数名，保留取反/边沿/置复位标志（一次撤销事务）
    BOOL ReplaceLeafOperand(ElemLeaf *target, const char *name, int typeHint = LD_OPER_HINT_BOOL);
    // 工具箱拖同类元件到既有元件 Inside：切换类型/修饰并保留原操作数与参数（一次撤销事务）
    BOOL ReplaceLeafFromMenu(ElemLeaf *target, int menuCode);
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
    bool HasClipboard() const;
    // 画布当前是否要自己消费 Del（导线选中 / 扩展实参行选中）：宿主 eventFilter 据此让位
    bool WantsDeleteKey() const;
    void SetShiftDown(bool shift);
    bool IsMonitor()const{return _fromLD || _monitorMode;}
    // 上位机在线监视态由宿主下发（原先只有独立跑 .ld 时 _fromLD 才为真，宿主
    // 永远 Init() 传 nullptr，于是画布上 20 多处 IsSimulate()||IsMonitor() 的编辑
    // 闸门全都空转：实时值已经灌在图上，元件却还能照改）。
    void SetMonitorMode(bool on) { _monitorMode = on; }
    bool IsMonitorMode()const { return _monitorMode; }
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
    // ---- F2/F3：扩展实参（CODESYS ExecuteInsertInputCommand / Del 删多余脚）----
    bool BoxAddExtraInputAt(ElemLeaf *box);
    bool BoxInsertExtraInputAt(ElemLeaf *box, int idx);   // F2 drag-insert
    bool BoxRemoveExtraInputAt(ElemLeaf *box, int idx);
    void ToggleBoxExtraFoldAt(ElemLeaf *box);
    // 编辑第 idx 个扩展实参的文本（双击扩展行弹窗后的写回口；纯数据接口，
    // 无弹窗 —— 供 --shot 夹具与对话框调用方复用）
    bool BoxEditExtraInputAt(ElemLeaf *box, int idx, const QString &text);
    // ---- CODESYS NWLTextCell：画布文本单元的就地编辑写回口 ----
    // kind 与 DrawWidget::TextCellHit::kind 同口径（0 类型名 / 1 实例名 /
    // 2 输入实参 / 3 输出目标），idx = 引脚行号，formal = 形参名（kind 2/3）。
    // empty string = clear to "unconnected".
    // Variable slots (those BoxOperandHint recognizes among 2/3/4) pass, before write-back, the SAME
    // symbol gate as the property dialogs: undeclared names go to the editor for lookup and an
    // "add variable" prompt as needed. blockedBySymbol (may be null) tells the caller "the symbol
    // 而不是当成普通写回失败静默丢掉。仿真/监视态不受理（与逐 case 补判过的插入
    // actions verified case-by-case).
    bool BoxEditTextAt(ElemLeaf *box, int kind, int idx, const QString &formal,
                       const QString &text, bool *blockedBySymbol = nullptr);
    // ---- 书签/断点（CODESYS BookmarkMgr / IHasModifiableBreakpoints）----
    // 都不走撤销栈（与 CODESYS 一致）；atRung<0 = 光标所在梯级。
    void ToggleBookmarkAtRung(int atRung = -1);
    void GotoBookmark(BOOL backward);       // F2/Shift+F2：跳相邻书签并滚到可见
    // B-4: element level first - with a (non-comment) element under the
    // cursor F9 toggles the element breakpoint; otherwise it falls back to
    // the rung-level flag (same contract as before).
    void ToggleBreakpointAtRung(int atRung = -1);
    // 禁用/启用断点（CODESYS Enable/Disable Breakpoint）：元素优先、梯级兜底，
    // 只对已打上的断点生效；禁用的断点画空心、仿真不停（见 simulate.cpp 的
    // ReloadBreakpoints 过滤）。
    void ToggleBreakpointOff(int atRung = -1);
    // 批BR：在线只读右键菜单上的「切换断点」——直接对命中的那一枚生效。
    // 只读态不依赖"当前选中"（与同一菜单里的「单步到此」用同一个落点），
    // 注释元件照旧不接受断点（与 F9 那条优先链同一判据）。
    void ToggleBreakpointForElement(ElemLeaf *leaf);
    void ClearBookmarks();
    void ClearBreakpoints();
    // ---- LD 查找/替换（图形页目标；FindReplaceDialog 的 LD 适配用）----
    bool LdFind(const QString &term, bool cs, bool regex, bool whole,
                bool forward);
    int  LdReplaceAll(const QString &from, const QString &to,
                      bool cs, bool whole);
    // "替换"：推进游标到下一处命中并当场改写。返回 1=已替换，0=命中但字段
    // 不可写（折叠元件），-1=没有命中。
    int  LdReplaceOne(const QString &from, const QString &to,
                      bool cs, bool whole);
    // F7：接受在线更改（重拍基线、清外圈）
    void AcceptOnlineChanges();
    // 回退到在线基线（= 不接受这些改动）。返回假 = 还没有基线可退。
    bool RejectOnlineChanges();
    int  OnlineDiffCount() const;
    bool HasOnlineBaseline() const;
    bool NeedSave()const{return _needSave;}
    // 置脏标志（CHANGING_PROGRAM 的副作用之一，见 ProgramChanged）：
    // 编辑命令改过程序就置位、保存流程清位。原在 private 段；uitest 的
    // "在线只读锁"判据要先清位再看命令会不会重新置位（editor/main.cpp），
    // 独立跑 .ld 的保存询问也读它 —— 公开。
    BOOL ProgramChangedNotSaved{false};
    void SetIOName(char* name,char* desc);
    const char* GetIOName(char* name)const;
    BOOL CheckSaveUserCancels(bool close=false);
    QMenuBar* GetMenuBar()const{return MainMenu;}
    // CODESYS 式 "LD/FBD" 菜单（BuildLdFbdMenu 建好，父控件仍是本控件）。嵌入模式下
    // 自带的整条菜单栏被 SetEmbeddedMode 隐藏，编辑器要把这条菜单挂进主窗口菜单栏
    // 才够得着 —— 否则它连条目带快捷键都没有入口。
    QMenu* GetLdFbdMenu()const{return LdFbdMenu;}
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
