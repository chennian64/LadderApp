#pragma once
// 基础指令测试面板：把 basic_instr_manifest.json（由 test/fixtures/basic_instr_sample.exe 产出）
// 里的每一条可测项列成树，选中后按上位机的方式真下发输入、等扫描拍、回读结果并判定制。
//
// 为什么放在编辑器里而不是只留命令行用例：现场调一条指令时要"改一个输入看一个结果"，
// 命令行门是整批跑的，改一次要重跑全部门。面板做的是同一件事的"单条"形态，
// 并且与 test/network/basic_instr_host_test.cpp 用同一条协议（LA1）、同一份期望值（清单），
// 两边不会各判一套。
//
// 三种连接形态，同一个面板：
//   · 仿真 —— 「启动虚拟 PLC」用 QProcess 拉起 ladderRuntime.exe --fake --io virtual，
//     端口取系统分配的空闲口，然后按 LA1 连它（无硬件、无网卡）。
//   · 在线 —— 手填 PLC 的 ip:port 连真机（runtime 侧同一套服务）。
//   · 断开 —— 停子进程并收日志，不留孤儿进程。
//
// 单扫描脉冲类判据（上升沿触点、Up 的 Q）实时侧只有几毫秒宽，轮询采不到属正常：
// 清单里那几条标了 live=0，面板把它们标成"仅按拍判"并跳过，改判同名的锁存镜像行
// （ldQ3L / ldQ26L）。原始脉冲由 --selftest 按拍精确判 —— 两边判据不同是刻意分工。
#include <QJsonObject>
#include <QMap>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include <map>
#include <memory>
#include <string>

class QTreeWidget;
class QTreeWidgetItem;
class QLineEdit;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTimer;
class QProcess;
class DeviceClient;
class RuntimeLauncher;

class BasicInstrPanel : public QWidget
{
    Q_OBJECT
public:
    explicit BasicInstrPanel(QWidget* parent = nullptr);
    ~BasicInstrPanel() override;

    // 供 --uitest / 外部调用：按名字拿控件后做真实点击与键盘输入
    Q_INVOKABLE bool loadManifest(const QString& path);
    Q_INVOKABLE bool startSimulation();
    Q_INVOKABLE void stopSimulation();
    void stopSimulationImpl(bool waitSync);
    Q_INVOKABLE bool selectItem(const QString& group, const QString& name);
    Q_INVOKABLE void runSelected();
    Q_INVOKABLE void runAll();
    Q_INVOKABLE int passedCount() const { return m_passed; }
    Q_INVOKABLE int failedCount() const { return m_failed; }
    Q_INVOKABLE int runCount() const { return m_run; }
    Q_INVOKABLE int itemCount() const { return m_items.size(); }
    Q_INVOKABLE QString statusText() const;
    Q_INVOKABLE QString summaryText() const;
    Q_INVOKABLE bool isBusy() const { return m_busy; }

signals:
    void busyChanged(bool busy);
    // 每驱动完一个步就拉一次全量变量快照广播出去：EditorWindow 把它接到既有的
    // onMonitorVars（LD 方块芯片 / ST 内联芯片），于是面板跑测时梯形图是真带电的 ——
    // 数据来自被测的那个 runtime 进程，不是本地仿真另算的一套。
    void varsUpdated(const std::map<std::string, long long>& numeric,
                     const std::map<std::string, std::string>& text);

private slots:
    void onSearch(const QString& text);
    void onTreeSelection();
    void onConnectClicked();
    void onSimClicked();
    void onTick();
    void onConnectRetry();             // 虚拟 PLC 起来前要重试：装载工程约 1s 才监听
    void onStopPlcPoll();              // 非阻塞回收虚拟 PLC 子进程（3s 超时强杀）

private:
    struct Item {
        QString group;
        QString name;      // 展示名（指令名/条目名）
        QString var;       // 判据变量
        QString kind;      // coil / reg / real / info / skip / gap
        long long expect = 0;
        int step = -1;     // 归属驱动步；-3 = 不跑（只作说明）
        int live = 1;      // 0 = 只归 --selftest 判（单扫描脉冲）
        int pulse = 0;     // 1 = 沿/单拍脉冲：等拍窗口里采样到过就算通过
        int verdict = 0;   // 0 未测 1 通过 2 失败 3 跳过（仅按拍判）
        QString note;
        QStringList resultSlots; // 库扫描条目的结果槽（只展示，判据走 swSweepCalls）
    };
    struct Step {
        QString label;
        QJsonObject writes;
        int cycles = 1;
    };

    void buildUi();
    void rebuildTree();
    void refreshVerdicts();
    void applyFilter(const QString& text);
    void showDetail(int idx);
    void log(const QString& line);
    void setBusy(bool b);
    void publishSnapshot();            // 拉全量变量快照并广播给编辑器芯片
    bool ensureConnected();
    void beginConnect(int deadlineMs);   // 起连 + 挂重试（子进程要先装载工程才监听）
    quint16 freePort() const;
    QString runtimeExePath() const;
    QString defaultManifestPath() const;

    void beginRun(QVector<int> itemIdx, const QString& what);
    void pump();                      // 状态机推进
    void drive(int step, const QVector<int>& judge);   // 写一步输入（judge 空 = 只推时间线）
    void waitCyclesThen(QVector<int> idxs, int step);
    void readBack(QVector<int> idxs);
    void AfterRead();                 // 回读后的收尾（推进时间线、撤库扫描触发）
    void finishRun();

    struct Ui;
    std::shared_ptr<Ui> u;
    std::unique_ptr<DeviceClient> m_client;
    // 虚拟 PLC 子进程用 RuntimeLauncher（裸 CreateProcess），不用 QProcess：
    // QProcess::start() 在无控制台的 GUI 父进程下会在建管道那步失败（错误码被
    // Qt 吞成 "pipe: 操作成功完成"），见 RuntimeExe.h 顶部说明。
    std::unique_ptr<RuntimeLauncher> m_plc;
    QString m_plcLog;
    quint16 m_plcPort = 0;

    QVector<Item> m_items;
    QVector<Step> m_steps;
    QVector<int> m_queue;             // 剩余待测条目
    QVector<int> m_batch;             // 本步正在跑的条目（跨异步回调保持）
    QString m_batchLabel;             // 本批说明（日志用）
    int m_batchStep = -1;             // 本批所属驱动步（收尾撤触发要用）
    int m_curStep = -1;               // 时间线游标：最后驱动到的步
    bool m_rewinding = false;         // 正在重启虚拟 PLC 做冷复位
    int m_rewindGen = 0;              // 冷复位代数：40s 兜底只认自己那一轮

    long long m_sweepCalls = 0;       // 清单声明的库扫描调用条数（判据凭证）
    int m_sweepStep = -1;             // 驱动库里 swTrig=1 那一步（触发 SINGLE 任务）
    QString m_waitVar;                // 等拍观测量：scanCount 或库扫描计数
    long long m_targetValue = 0;      // 等拍目标：m_waitVar >= 该值才回读
    int m_tickLimit = 400;            // 等拍轮询次数上限（20ms/次，防死等）
    int m_run = 0, m_passed = 0, m_failed = 0;
    QVector<int> m_saw;               // 条目 pulses 命中锁存（等拍窗口内采到过）
    bool m_busy = false;
    qint64 m_connDeadline = 0;        // 连接重试的截止时刻（0 = 没在重试）
    int m_tickBudget = 0;             // 等拍的轮询上限（防死等）
    bool m_tickBusy = false;          // 5ms 轮询：上一发 GetVars 还没回来就跳过
    QMap<QString, long long> m_lastVals;   // 最近一次回读到的变量值（明细表显示）
    QMap<QString, QString> m_kindOf;       // 判据变量 -> 形态（coil 要排成 TRUE/FALSE）
};
