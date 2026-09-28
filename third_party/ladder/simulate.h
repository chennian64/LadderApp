#ifndef SIMULATE_H
#define SIMULATE_H
#include "linuxUI.h"
#include "export.h"  // LD_EXPORT（编辑器经 DLL 调用监控值写入接口）
struct SingleBitItem {
    BOOL powered;
};

struct Variable {
    SWORD   val;
    DWORD   usedFlags;
};

struct AdcShadow {
    SWORD   val;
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
    BOOL _simulateRedrawAfterNextCycle{false};
    int _simulateUartTxCountdown{0};
    int _queuedUartCharacter{0};
    int _cyclesPerTimerTick{0};
    int _intPc{0};
    std::map<std::string,SingleBitItem> _singleBitItems;
    std::map<std::string,Variable> _variables;
    std::map<std::string,AdcShadow> _adcShadows;
    std::map<std::string,std::string> _commments;
    std::map<std::string,long long> _monitorValues;   // 在线监控快照（显示用）
    bool _monitorActive{false};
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
    void SetAdcShadow(char *name, SWORD val);
    SWORD GetAdcShadow(char *name);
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
    void SimulationToggleContact(char *name);
    // ---- 在线监控值通道：EtherCatMonitor 的变量快照直写仿真存储（位名写
    // _singleBitItems，其余写 _variables），方块据此显示实时值芯片；
    // 仅作显示数据源，不参与 intcode 求值，与本地仿真互斥使用 ----
    void PushMonitorValues(const std::map<std::string,long long>& values);
    void ClearMonitorValues();
    bool HasMonitorValues()const{return _monitorActive;}
    void SetInSimulateMode(bool mode){_inSimulationMode=mode;}
    bool IsInSimulateMode()const{return _inSimulationMode;}
    bool IsRuning()const{return _simulating;}
    bool IsAttached()const{return _isAttached;}
    void SetAttached(bool attached);
Q_SIGNALS:
    void UpdateSettings();
    void Update();
private:
    char *MarkUsedVariable(char *name, DWORD flag);
    static char *ConflictText(DWORD had, DWORD add);
    void MarkWithCheck(char *name, int flag);
    void CheckVariableNamesCircuit(int which, void *elem);
    void CheckVariableNames(void);
    void IfConditionTrue(void);
    void IfConditionFalse(void);
    void SetLeafState(IntOp* a);
    void SimulateIntCode();
};




#endif // SIMULATE_H
