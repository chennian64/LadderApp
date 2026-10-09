#ifndef SIMULATE_H
#define SIMULATE_H
#include <set>
#include <vector>
#include "linuxUI.h"
#include "export.h"  // LD_EXPORT（编辑器经 DLL 调用监控值写入接口）
struct SingleBitItem {
    BOOL powered;
};

struct Variable {
    SWORD   val;
    DWORD   usedFlags;
    // ---- 浮点形态（REAL 操作数的槽）----
    // 老仿真的存储原先只有 SWORD。梯形图编译器的浮点族（Op 130-134/138、57-59）
    // 此前在仿真里撞 default → 本段其后全部静默停摆。这里给槽加一份浮点存储与
    // 形态位，读写口径与运行期 IrInterpreter 的 IrValue 一致：
    //   · 写整数把槽打成 Int 形态（顺带丢弃浮点值），写实数打成 Real 形态；
    //   · 读实数对 Int 形态的槽按加宽读（(double)val）；读整数对 Real 形态的槽
    //     按截断读（(SWORD)fval）。
    double  fval{0.0};
    BOOL    isReal{FALSEQ};
};

constexpr int VAR_FLAG_TON = 0x00000001;
constexpr int VAR_FLAG_TOF = 0x00000002;
constexpr int VAR_FLAG_RTO = 0x00000004;
constexpr int VAR_FLAG_CTU = 0x00000008;
constexpr int VAR_FLAG_CTD = 0x00000010;
constexpr int VAR_FLAG_CTC = 0x00000020;
constexpr int VAR_FLAG_RES = 0x00000040;
constexpr int VAR_FLAG_ANY = 0x00000080;
constexpr DWORD VAR_FLAG_OTHERWISE_FORGOTTEN = 0x80000000;
#include "intcode.h"
#include "drawwindow.h"
class LD_EXPORT Simulate:public QObject
{
    Q_OBJECT
private:
    BOOL _inSimulationMode{false};
    BOOL _needRedraw{false};
    // G11 真局部失效：本拍差分台账。"带电着色变了哪些槽位"（&leaf->poweredAfter
    // 或 &rungPowered[i] —— SimState 同一机制产出）+ "值/文本变了没有"（变了但
    // 定位不到具体元件）。Update() 的接收方取走画脏区后调 ClearMonitorDirt；
    // 无变化拍保持空。
    std::set<BOOL*> _powDirty;
    bool _varDirty{false};
    BOOL _simulateRedrawAfterNextCycle{false};
    int _simulateUartTxCountdown{0};
    int _queuedUartCharacter{0};
    int _cyclesPerTimerTick{0};
    int _intPc{0};
    std::map<std::string,SingleBitItem> _singleBitItems;
    std::map<std::string,Variable> _variables;
    std::map<std::string,std::string> _commments;
    std::map<std::string,std::string> _monitorText;    // 在线快照的显示文本（芯片用）
    // 强制/准备值标记（纯显示，见 SetForceMarks）：名字 -> 值文本
    std::map<std::string,std::string> _forceText;
    std::map<std::string,std::string> _preparedText;
    bool _monitorActive{false};
    // 中间码里按位使用的名字（触点操作数/线圈目标/位拷贝源目标），见 CollectMonitorBitNames
    std::set<std::string> _monitorBitNames;
    PlcProgram* _plc{nullptr};
    IntCodeBuilder* _intCodeBuilder{nullptr};
    bool _simulating{false};
    BOOL _uARTWindowInitialized{false};
    QDialog* _uartSimulationWindow{nullptr};
    QPlainTextEdit* _uartSimulationTextControl{nullptr};
    BOOL _internalChange{false};
    BYTE _changeChar{0};
    DrawWidget* _drawWindow{nullptr};
    bool _isAttached{false};
public:
    Simulate(PlcProgram* plc,IntCodeBuilder* builder,DrawWidget* drawWindow);
    ~Simulate()=default;
    void SetDrawWindow(DrawWidget* dw){_drawWindow=dw;}
    void SetName(char* name,char* display);
    const char* GetName(char* name)const;
    void SetComments(const QJsonObject& comms);
    QJsonObject GetComments()const;
    BOOL SingleBitOn(char *name);
    void SetSingleBit(char *name, BOOL state);
    void IncrementVariable(char *name);
    void SetSimulationVariable(char *name, SWORD val);
    SWORD GetSimulationVariable(char *name);
    // 浮点槽读写（见 Variable 的浮点形态说明）。GetSimulationReal 对 Int 形态的
    // 槽按加宽读、SetSimulationReal 把槽打成 Real 形态。
    double GetSimulationReal(char *name);
    void SetSimulationReal(char *name, double val);
    bool IsRealVariable(const char *name) const;
    BOOL PlcCycleTimer(BOOL kill = FALSEQ);
    void SimulateOneCycle(BOOL forceRefresh);
    void StartSimulationTimer(void);
    bool ClearSimulationData(void);
    bool InitSimulation(void);
    void ExitSimulation(void);
    QString DescribeForIoList(char *name,bool isVB);
    QString DescribeForIoListDisplay(char *name);
    QString DescribeForIoListHex(char *name,bool isVB);
    QString DescribeForIoListBin(char *name,bool isVB);
    // 名字是否确为本程序的定时器实例（判据来自 IntCodeBuilder 的预扫描，不是
    // "首字母 T"的启发式 —— 那会把 Total/Temp1 这类普通变量也显示成时间）
    bool IsTimerInstanceName(char *name) const;
    // 定时器的时间显示文本（拍数 × 扫描周期 → ms/s；周期口径见实现处说明）
    QString TimerDisplayText(char *name);
    void SimulationToggleContact(char *name);
    // ---- 在线监控值通道：EtherCatMonitor 的变量快照直写仿真存储（位名写
    // _singleBitItems，其余写 _variables），方块据此显示实时值芯片；
    // 仅作显示数据源，不参与 intcode 求值，与本地仿真互斥使用 ----
    // 位名判据 = X/Y/R 前缀的 I/O ∪ 中间码里按位使用的名字（见
    // CollectMonitorBitNames —— ldIn1 这类普通命名的位不凭前缀认）；
    // 快照数值同时写 _variables，字的比较/运算重放（含 X0.3 这类按位读字）
    // 从那里取字值。
    // text 是**同一帧**的已格式化文本（按声明类型：REAL 带小数、STRING 带引号）。
    // 芯片取它，不取数值通道：仿真存储是 SWORD，实数走数值会被截成整数。
    // numeric 仍然要写，触点/线圈的带电外观靠它。
    void PushMonitorValues(const std::map<std::string,long long>& numeric,
                           const std::map<std::string,std::string>& text);
    void ClearMonitorValues();
    // G11：本拍监视态差分台账（见 _powDirty/_varDirty）。emit Update() 后由接收
    // 方消费并 ClearMonitorDirt；台账为空的 emit 也存在（整帧刷新标志触发），
    // 接收方按保守全可见重画处理。
    const std::set<BOOL*> &MonitorPowDirty() const { return _powDirty; }
    bool MonitorVarDirty() const { return _varDirty; }
    void ClearMonitorDirt() { _powDirty.clear(); _varDirty = false; }
    bool HasMonitorValues()const{return _monitorActive;}
    // 在线快照的显示文本；没有该名字返回空串（调用方回落到本地仿真取值）
    QString MonitorText(const QString& name) const;
    // ---- 在线监视的强制/准备值标记（CODESYS 口径）----
    // 与 PushMonitorValues 平行的第二条纯显示通道：forced = 已被强制的"名字 -> 值
    // 文本"，prepared = 已下发但尚未生效的"名字 -> 准备值文本"。画布据此在值/名字
    // 旁画红色 F 标记与准备值标记。两条都不是求值数据源（数值仍只走 _variables /
    // _singleBitItems），所以不影响任何执行结果。名字按原样匹配（大小写敏感），
    // 语义与 _monitorText 一致。
    void SetForceMarks(const std::map<std::string,std::string>& forced,
                       const std::map<std::string,std::string>& prepared);
    // 该名字是否被强制（CODESYS 的 F 标记判据）
    bool IsForcedName(const QString& name) const;
    // 该名字的准备值文本；没有准备值返回空串
    QString PreparedText(const QString& name) const;
    void SetInSimulateMode(bool mode){_inSimulationMode=mode;}
    bool IsInSimulateMode()const{return _inSimulationMode;}
    bool IsRuning()const{return _simulating;}
    bool IsAttached()const{return _isAttached;}
    void SetAttached(bool attached);
    // ---- LD 梯级断点（CODESYS IHasModifiableBreakpoints 的仿真实现）----
    // 仿真启动/重编后调用：按 IntCodeBuilder::rungFirstOpPc 与梯级 breakpoint
    // 标志重建断点 pc 表。命中后本周期照常执行完，然后停摆（仿真定时器停），
    // 画布高亮命中梯级；BreakpointContinue 恢复运行。
    void ReloadBreakpoints(void);
    bool BreakpointPaused(void) const { return _bpPaused; }
    int  BreakpointHitRung(void) const { return _bpHitRung; }
    void BreakpointContinue(void);
Q_SIGNALS:
    void UpdateSettings();
    void Update();
private:
    // 把在线快照的数值灌进仿真存储（PushMonitorValues 与"显示重算"共用）
    void ApplyMonitorNumeric(const std::map<std::string,long long>& numeric);
    // 扫描中间码，收齐按位读写的名字（ApplyMonitorNumeric 的位路由判据）
    void CollectMonitorBitNames();
    char *MarkUsedVariable(char *name, DWORD flag);
    static char *ConflictText(DWORD had, DWORD add);
    void MarkWithCheck(char *name, int flag);
    void CheckVariableNamesCircuit(int which, void *elem);
    void CheckVariableNames(void);
    void IfConditionTrue(void);
    void IfConditionFalse(void);
    void SetLeafState(IntOp* a);
    void SimulateIntCode();
    // 梯级断点表（ReloadBreakpoints 填写）：pc = rungFirstOpPc[rung]
    struct BpEntry { int pc; int rung; };
    std::vector<BpEntry> _bpPcs;
    bool _bpPaused{false};
    bool _bpCycleHit{false};
    int  _bpHitRung{-1};
};




#endif // SIMULATE_H
