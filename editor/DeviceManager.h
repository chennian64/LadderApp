#pragma once
// 设备管理器（中央页签）：左侧分组导航 + 右侧属性页，经 DeviceClient（LA1
// 协议，见 ladderapp/common/DeviceProtocol.hpp）连接 LadderRuntime 并读写设备
// 参数。分组组织参考 CODESYS/InoProShop 的设备管理器。
//
// 已实现（真实读写）：通信设置 / 应用 / 备份和恢复 / PLC设置 / 日志 /
//     系统设置（错误运行模式、掉电保存、网络、时间与时区）/ 升级（版本查询）/
//     状态（运行控制 + 变量快照）/ 强制（ForceVars / ReleaseForce / GetForces，
//     服务端 0x0014-0x0016 已实现）/ 信息 / OPC UA（直连 runtime 内置服务器，
//     browse + 读写）/ Modbus TCP（直连 runtime 内置从站，按地址表读写）/
//     程序（Download 0x0017：full 停机重装 / change 在线修改）/
//     源代码（GetSrc 0x0018 取回整个工程 / GetProg 0x0019 上载可运行程序）/
//     Trace（采样记录：GetTrace 0x0052 / SetTrace 0x0053，曲线 + 双游标测量 + 采样点表 + CSV）/
//     用户和组（GetUsers 0x0042 / SetUsers 0x0043 + Login 0x0004 会话令牌）
// 有意不提供：PLC shell（状态/强制/日志/故障诊断页已覆盖现场常用操作）
#include <QJsonArray>
#include <QJsonObject>
#include <QDateTime>
#include <QMap>
#include <QPointer>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include <functional>
#include <vector>

#include "DeviceClient.h"
#include "ModbusClient.h"
#include "OpcUaClient.h"
#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/common/AccessControl.hpp"

class QCheckBox;
class QComboBox;
class QDateEdit;
class QDialog;
class QDoubleSpinBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QStackedWidget;
class QTableWidget;
class QTimeEdit;
class QTimer;

// Text -> JSON value using the same order as the server-side parser
// (bool -> integer -> float -> string). Exposed so the recipe and visualization
// pages do not have to carry a third copy of the rules.
QJsonValue DeviceValueFromText(const QString& text);

// 报警页"按组过滤"的匹配规则（纯函数，判据直接测它，不需要连设备）。
// want = "__all" 全部；"__none" 只看未分组；否则按组名（大小写不敏感）。
// 对侧的过滤串就是"组名列表或 __All"（[AO]AlarmManagerToolkit.cs:14-59），
// __none 这一档是本方的：组还是引用而不是容器，报警可以不属于任何组。
bool AlarmGroupMatches(const QString& rowGroup, const QString& want);

// 日志/故障诊断条目的文本**在收件时一次定稿**（对齐 CODESYS：IMessage.Text 由创建端
// 给定，消息/日志视图逐字显示，不在显示层二次翻译）。纯函数，判据直接测它。
QJsonArray FinalizeMessageTexts(const QJsonArray& entries);

// 报警历史导出的可选项，按对侧那份配置模型的字段来（[AE]Export/
// AlarmStorageExportConfigController.cs：TimestampFrom/TimestampTo/ExportAll/
// FormattedOutput）。我方没做的：分隔符与日期/时间/实数格式可配（见 §36.4）。
struct AlarmCsvOptions {
    bool all = true;             // 不筛时间范围
    QDateTime from;              // 起始（含）
    QDateTime to;                // 结束（含）
    bool formatted = true;       // true=给人看（中文表头与事件词），false=给脚本读（原文与机器列名）
    QString sep = QStringLiteral(",");
    QString dateFormat = QStringLiteral("yyyy-MM-dd");
    QString timeFormat = QStringLiteral("HH:mm:ss.zzz");
    int realPrecision = 6;
};

// 时间范围筛选（纯函数）：按记录里的 wallClock（"yyyy-MM-dd HH:mm:ss.zzz"）落在
// [from, to] 内保留。取不到时间戳的行**不**在筛选时保留 —— 它无法被定位到时间轴上，
// 蒙算进去会让台账里出现"不知道什么时候发生"的行冒充范围内数据。
QJsonArray FilterAlarmEventsByTime(const QJsonArray& events, const QDateTime& from,
                                   const QDateTime& to);

// 报警历史 → CSV（RFC4180 引号 + BOM + CRLF，与配方/Trace 导出同一个口径）。
// 纯函数：判据直接喂 QJsonArray 看引号与列序，不需要连设备。事件顺序按传入原样
//（GetAlarms 回的是旧→新，导出保持旧→新，方便按时间追加进台账）。
QString AlarmHistoryToCsv(const QJsonArray& events, bool formatted = true,
                          const AlarmCsvOptions& opt = AlarmCsvOptions{});

// Trace 归档（.trace JSON 格式，包含配置、触发状态与采样点列，支持离线回放与跨会话保存）。
QByteArray TraceArchiveToJson(const QJsonObject& snapshot, const QString& traceName);
bool TraceArchiveFromJson(const QByteArray& raw, QJsonObject& outSnapshot,
                          QString& outName, QString& why);

class DeviceManager : public QWidget
{
    Q_OBJECT
public:
    explicit DeviceManager(QWidget* parent = nullptr);

    bool IsConnected() const { return m_client.IsConnected(); }
    // whether a connect attempt is in flight (the reconnect poll yields to it; same criterion as DeviceClient)
    bool IsConnecting() const { return m_client.IsConnecting(); }
    // Programmatic connect (called after the host launches the virtual PLC): fill the two
    // boxes on the communication settings page, then reuse doConnect - what the user sees is the pair that actually connected.
    void ConnectTo(const QString& host, quint16 port);
    // Only pre-fills the address boxes (used when the active device changes): does not
    // connect and does not change an address the user typed when the device declares
    // none.
    void SetTargetAddress(const QString& host, int port);
    // Explicit disconnect (host tears down the virtual PLC; no-op when not connected)
    void Disconnect();
    QString AddressText() const;   // "ip:port"；未连接为空（状态栏用）
    // 设备侧 GetState 的 loaded：工程是否已装载。断点/单步被拒最常见的原因就是它
    // 还是假（"连上了但还没下载"），调用方据此给出人话而不是等设备回一个错误码。
    bool DeviceLoaded() const { return m_deviceLoaded; }
    // 切换显示进制后按缓存重排两页的表（不重新发请求；1s 轮询随后也会按新口径刷新）
    void ApplyDisplayRadix();

    // 设备树「故障诊断」节点走这里：切到诊断页并立刻拉一次设备诊断缓冲区（GetDiag）。
    // 以前那个节点只跑本地 checkSyntax，看到的是编译检查结果，跟设备诊断毫无关系。
    void ShowDiagnostics();

    // 口令复杂度策略 UI 读写（对齐 §2.5，与 GetUsers/SetUsers 的 policy 字段同步）
    ladderapp::PasswordPolicy CurrentPasswordPolicy() const;
    void ApplyPasswordPolicyJson(const QJsonObject& policyObj);

    // 设备树「Trace」节点走这里：切到 Trace 页；离线时用工程里的配置回填表单。
    void ShowTrace();

    // Trace 定义属于应用、随工程保存；本页只负责表单、下发与回读。provider 在连接
    // 建立时给出工程里的**全部**对象（一个应用可以有多个具名 Trace），saver 在用户点
    // 「应用配置」时把整份表写回工程 —— 离线也先存工程，连接后自动下发。
    // 任务名列表由 tasksProvider 给（绑定任务的下拉），页面上不维护第二份任务表。
    void SetTraceSettingsProvider(
        std::function<std::vector<ladderapp::TraceSettings>()> provider);
    void SetTraceSettingsSaver(
        std::function<void(const std::vector<ladderapp::TraceSettings>&)> saver);
    void SetTraceTasksProvider(std::function<std::vector<std::string>()> provider);
    // 切换工程/设备/应用时重置离线 Trace 表单缓存，防止旧工程配置串台覆盖新工程
    void ResetProjectTrace();

    // 能力协商：Hello 的 capabilities 里是否通告了这个服务名（ServiceName 的字符串）。
    // 未连接 / 未握手时一律 false —— 能力未知不能当"有"用，否则调试 UI 会亮着却发不出请求。
    bool HasCapability(const QString& name) const;

    // ---- 在线调试（LA1 0x0090-0x0092）----
    // 本类只做收发，语义（谁算断点、暂停落在哪）由调用方解释：与"业务在 DeviceManager
    // 页里"的既有分工一致。done 在应答到达时回调一次，失败（超时/断线/被拒）也回调，
    // 只是 reply 里带 ok:false 与 code —— 调用方不必再挂超时。
    using DebugReply = std::function<void(const QJsonObject& reply)>;
    // 整批替换断点表（空数组 = 清断点）；请求体 {bps:[{seg,pc},...]}
    void DebugSetBreakpoints(const QJsonArray& bps, DebugReply done);
    // cmd = "continue" | "step" | "cycle"（见 DeviceProtocol.hpp 的语义说明）
    void DebugControl(const QString& cmd, DebugReply done);
    // 轮询用：{state,paused,seg,pc,breakCount,native}
    void QueryDebugStatus(DebugReply done);

    // ---- 「在线」菜单的下载入口（与"程序"页的"下载到设备"同一条通路）----
    // text = .ldproj 工程文本（调用方负责先保存：下发的应当是磁盘上那份）。
    // onlineChange=false 完整下载（停机重装、清强制）/ true 在线修改（不打断运行）。
    // 未连接或文本为空时返回 false 并给出可直接展示的 why；成功即发出请求，
    // 结果照旧回显在"程序"页的提示上（含逐条诊断）。
    bool DownloadProjectText(const QString& text, bool onlineChange, QString* why);

    // ---- 「清除保持数据」（LA1 服务 0x0084）----
    // PERSISTENT 变量归声明初值、落盘保持文件一并删除（RETAIN 不在此列：冷复位才清）。
    // 未连接时不发请求，直接以 persistentCleared(false, why) 收口。
    void ClearPersistentData();

    // ---- 设备变量快照（GetVars 缓存）----
    // 原始 {名字: 值}。不额外发请求 —— 状态页的 1s 轮询本来就在拉这份数据，同一份
    // 数据几个消费者（状态页/强制页/调试面板/编辑器的值芯片），谁都不该再问设备要
    // 一次。怎么排版由消费侧决定：设备管理器按 ForceValueText，编辑器按 IEC 口径。
    QJsonObject VarSnapshotJson() const { return m_forceVarsJson; }

    // ---- 写值 / 强制（ForceVars 0x0014 / ReleaseForce 0x0015 / GetForces 0x0016）----
    // 编辑器侧的"改值"入口（POU 声明表「值」列、调试面板右键）走这里。本类只做收发，
    // 语义由调用方决定；值文本按与服务端同一套约定解析（ParseForceText：bool ->
    // 整数 -> 浮点 -> 字符串 —— 判定顺序与服务端 JsonToForceValue 必须一致）。
    // 回调：ok=false 时 why 可直接展示；ok=true 时 note 可能带补充说明（可空）。
    using ForceDone = std::function<void(bool ok, const QString& note)>;
    void RequestForce(const QString& name, const QString& valueText, ForceDone done);
    void RequestReleaseForce(const QString& name, ForceDone done);
    void RequestReleaseAllForces(ForceDone done);

    // ---- 一般变量读写（配方 / 可视化页复用；LA1 GetVars / SetVars）----
    // 与 RequestForce 的分界：这里是**写一次**（SetVars），程序下一拍再赋值就
    // 盖掉；强制（ForceVars）是"此后任何写都被吞掉"。配方/画面按钮要的是前者。
    // names 为空 = 全量快照；回调里的 vars 是 {名字: 值} 原样应答（失败时为空）。
    using VarsReadDone =
        std::function<void(bool ok, const QJsonObject& vars, const QString& why)>;
    void RequestVars(const QStringList& names, VarsReadDone done);
    using VarsWriteDone = std::function<void(bool ok, const QString& note)>;
    void RequestSetVars(const QJsonObject& vars, VarsWriteDone done);
    // 报警快照（GetAlarms）：可视化页的报警表/横幅用。回包原样交给调用方（含
    // alarms/events/languages），语言空 = 各组缺省列；失败时 reply 为空。
    using AlarmsReadDone =
        std::function<void(bool ok, const QJsonObject& reply, const QString& why)>;
    void RequestAlarms(int maxEvents, const QString& language, AlarmsReadDone done);
    // 确认报警（AckAlarms）：names 非空 = 确认这几条；all = true = 全部确认。
    // 两者都空时**本地就拒**（服务端也拒，但为一个必然失败的结果跑一次往返是噪声）。
    // 回调给"实际确认了几条"、"设备上不认识的报警名"与"因类权限没确认的报警名"，
    // 现场据此判断是不是选错了行/权限不够。
    using AckAlarmsDone = std::function<void(bool ok, int acked, const QStringList& unknown,
                                             const QStringList& denied, const QString& why)>;
    void RequestAckAlarms(const QStringList& names, bool all, AckAlarmsDone done);
    // 谁被强制 -> 权威显示文本（GetForces 的最近一次回读，与强制页同一份缓存）
    QJsonObject ForceMapJson() const { return m_forceMap; }

signals:
    // EditorWindow 据此刷新状态栏的设备指示
    void connectionChanged(bool up, const QString& text);
    // GetVars 快照刷新（调试面板的变量表跟着重排；进制切换后也随之变）
    void varsSnapshotChanged();
    // 用户在右键"显示模式"里换了进制：主窗口据此切换进程设置并刷新其余面板
    void displayRadixChanged(int radix);
    // 清除保持数据的结果（本页没有常驻提示行，由宿主显示到状态栏/消息面板）
    void persistentCleared(bool ok, const QString& text);
    // 完整下载 / 在线修改的回执（程序页自己也会显示）。宿主的"下载后自动写配方"
    // 这类动作挂在这里：ok=false 时 text 为空，成功时是程序页那行摘要。
    void downloadFinished(bool ok, const QString& text);
    // 故障诊断页里双击带行号的条目：source = POU 名、line = 源码行。
    // 宿主据此定位编辑器（与消息面板 jumpRequested 同一条跳转通路）；
    // line<=0 的系统级诊断不发这个信号（没处可跳）。
    void jumpToSource(const QString& source, int line);
    // "Scan subnet...": the scan needs to see the project (to add a found controller as
    // a device), so the host runs it; this page only emits the intent. Same dialog as
    // the device-tree entry.
    void scanRequested();

private:
    using Handler = std::function<void(const QJsonObject&)>;

    // ---- 通用 ----
    void req(quint16 service, const QJsonObject& body, Handler handler,
             int timeoutMs = 0);   // 0 = 客户端默认（4s）
    // 应答失败 -> 弹框 + 返回 false；成功返回 true
    bool requireOk(const QString& what, const QJsonObject& reply);
    void setConnectedUi(bool up);
    void registerOp(QPushButton* b);   // 与连接状态联动启停的按钮
    void setUaOpsEnabled(bool up);     // OPC UA 页操作控件随连接状态启停

    // ---- 连接 ----
    void doConnect();
    void doDisconnect();
    void onHello(const QJsonObject& r);
    void onTransportError(const QString& msg);
    void pollState();                  // 定时：状态 + 变量快照

    // ---- 页面构建 ----
    QWidget* buildCommPage();
    QWidget* buildAppPage();
    QWidget* buildBackupPage();
    QWidget* buildPlcPage();
    QWidget* buildProgramPage();
    QWidget* buildForcePage();
    QWidget* buildLogPage();
    QWidget* buildDiagPage();               // 故障诊断（GetDiag/AckDiag/ClearDiag）
    QWidget* buildSystemPage();
    QWidget* buildUpgradePage();
    QWidget* buildStatusPage();
    QWidget* buildTracePage();      // Trace 采样记录（GetTrace/SetTrace）
    QWidget* buildAlarmsPage();     // 报警（GetAlarms/AckAlarms）
    QWidget* buildInfoPage();
    QWidget* buildOpcUaPage();   // OPC UA 直连页（runtime 内置 OPC UA 服务器）
    QWidget* buildModbusPage();  // Modbus TCP 直连页（runtime 内置从站）
    QWidget* buildSourcePage();  // 源代码 / 可运行程序：上载与下载
    QWidget* buildUsersPage();   // 用户和组（GetUsers/SetUsers + 登录状态）

    // ---- 页面数据 ----
    void readSettings(bool warn = true);
    void writeSettings();
    void readNet(bool warn = true);
    void applyAdapter(int index);      // 选中网口 -> 填 IP 输入行
    void writeNet();
    void identifyDevice();
    void readTime(bool warn = true);
    void setTime(bool usePcNow);

    void fillState(const QJsonObject& state);
    void refreshVars();
    void refreshTaskStats();         // GetTaskStats：任务监视表
    void fillTaskStatsRows(const QJsonObject& r);
    // Trace（采样记录）：拉一次快照 / 下发配置 / 开始-停止-清空 / 导出 CSV
    void refreshTrace(bool syncConfig = false);
    void fillTrace(const QJsonObject& r, bool syncConfig);
    void sendTraceAction(const QString& action);
    void exportTraceCsv();
    void saveTraceArchive();
    void loadTraceArchive();
    void updateTraceTriggerFields();   // enable level/tolerance only for level triggers
    void refreshTraceCursorReadout();  // chart measurement -> delta + per-channel table
    ladderapp::TraceSettings currentTraceSettings() const;   // widgets -> model
    ladderapp::TraceSettings collectTraceForm(const QString& name) const;  // 可选名字
    void applyTraceSettingsToForm(const ladderapp::TraceSettings& s);
    QJsonObject traceSettingsJson(const ladderapp::TraceSettings& s) const;
    bool traceConfigMatches(const QJsonObject& have,
                            const ladderapp::TraceSettings& s) const;
    void pushTraceSettings(const ladderapp::TraceSettings& s, const QString& what);
    void loadProjectTraceIfNeeded();   // offline: fill the form once from the project
    bool pushProjectTraceOnConnect();  // non-default project object -> device, once per connect
    // ---- Trace 多对象（页面本地副本；工程侧仍是权威）----
    void refreshTraceObjects();        // 对象下拉 + 任务下拉（按当前工程）
    void selectTraceObject(int index); // 选中并回填表单
    void stashTraceForm();             // 表单 -> m_traceList（不写工程）
    void commitTraceList();            // m_traceList -> 工程（置脏 + 重建树）
    int traceIndexOf(const QString& name) const;
    QStringList traceTaskNames() const;
    void fillVarsRows();             // 缓存 -> 状态页变量表（换进制时重排用）
    std::vector<QStringList> varRows(const QString& filter) const;  // 缓存 -> 行（唯一排版口径）
    void showRadixMenu(QWidget* host, const QPoint& pos);  // 右键"显示模式"
    void refreshApp();                 // GetApp：工程/POU + 任务 + 执行顺序
    void refreshLog();

    // ---- 用户与组（身份）----
    void startAsyncLogin(int attempt = 0);  // 握手发现"配了用户"时异步登录状态机（无 QEventLoop 嵌套）
    void finishConnected(const QJsonObject& r);
    void resetPollBusyFlags();
    void readUsers(bool warn = true);  // GetUsers：用户表 + 固定组权限
    void fillUsers(const QJsonObject& r);
    void sendUsers();                  // 把当前表格 + 本次新口令整体下发（SetUsers）
    void addUser();
    void removeUser();
    void changeUserPassword();
    void updateLoginLabel();           // 连接状态行的"已登录：user（组）"

    // ---- 程序（整包下载 / 在线修改）----
    void downloadProgram(bool onlineChange);  // false=full 停机重装 / true=change 在线
    void onDownloadReply(const QJsonObject& r, bool onlineChange);

    // ---- 源代码 / 可运行程序（GetSrc 取回工程 / GetProg 上载程序文件）----
    void fetchSource();       // GetSrc：整个工程的代码（含源码）
    void fetchProgram();      // GetProg：可运行程序文件（只有 IR 段与组态）
    void onFetchReply(const QJsonObject& r, bool programFile);
    void saveFetchedText();   // 取回的文本另存为 .ldproj / .ldapp

    // ---- 强制（ForceVars / ReleaseForce / GetForces）----
    void refreshForces();              // GetVars（当前值）+ GetForces（谁被强制）
    void fillForceRows();              // 缓存 + 过滤条件 -> 表格（不发起请求）
    void forceSelected();              // 按"值"列输入强制选中变量
    void releaseSelected();
    void releaseAllForces();

    // ---- 互操作（LA1 GetMap 地址表 + Modbus/OPC UA 直连读写）----
    void fetchMap();                   // 连接后拉地址表（Modbus 四区 + OPC UA 节点）
    void onGetMap(const QJsonObject& r);
    void modbusConnect();
    void modbusDisconnect();
    void refreshModbusMapTable();
    void modbusReadSelected();         // 按选中地址区读
    void modbusWriteSelected();        // 只允许写线圈区/保持区
    void opcUaConnect();
    void opcUaDisconnect();
    void refreshOpcUaNodes();          // browse 根对象 -> 填节点表
    void refreshOpcUaValues();         // 读全部节点值
    void opcUaReadSelected();
    void opcUaWriteSelected();

    static void setIpRow(QSpinBox* const row[4], const QString& ip);
    static QString ipRowText(QSpinBox* const row[4]);

    // ---- 控件 ----
    QListWidget* m_nav{nullptr};       // 左侧分组导航
    QStackedWidget* m_stack{nullptr};  // 右侧属性页

    // 通信设置
    QLineEdit* m_host{nullptr};
    QSpinBox* m_port{nullptr};
    QPushButton* m_connectBtn{nullptr};
    QLabel* m_connState{nullptr};
    QTableWidget* m_caps{nullptr};

    // 系统设置
    QCheckBox* m_errConfig{nullptr};
    QCheckBox* m_errSystem{nullptr};
    QCheckBox* m_errFlash{nullptr};
    QCheckBox* m_errSd{nullptr};
    QComboBox* m_powerSave{nullptr};
    QComboBox* m_adapter{nullptr};
    QRadioButton* m_manualIp{nullptr};
    QRadioButton* m_dhcp{nullptr};
    QSpinBox* m_ip[4]{};
    QSpinBox* m_mask[4]{};
    QSpinBox* m_gw[4]{};
    QLineEdit* m_plcTime{nullptr};      // PLC 当前时间（只读）
    QDateEdit* m_date{nullptr};
    QTimeEdit* m_time{nullptr};
    QComboBox* m_tz{nullptr};
    QLabel* m_pcTime{nullptr};
    QLabel* m_plcTz{nullptr};
    QLabel* m_sysHint{nullptr};

    // 状态
    QLabel* m_runState{nullptr};
    QLabel* m_runInfo{nullptr};
    QPushButton* m_runBtn{nullptr};
    QPushButton* m_pauseBtn{nullptr};
    QPushButton* m_stopBtn{nullptr};
    QTableWidget* m_vars{nullptr};
    QLineEdit* m_varFilter{nullptr};
    // 任务监视（状态页）：每任务一行，列见 buildStatusPage 里的表头
    QTableWidget* m_taskStats{nullptr};
    QLabel* m_taskSummary{nullptr};
    int m_statusNavRow{-1};          // "状态"页在导航里的行号（只在该页可见时轮询任务统计与刷新变量表）
    int m_forceNavRow{-1};           // "强制"页在导航里的行号（只在该页可见时刷新强制表）
    bool m_varsTableDirty{false};
    bool m_forceTableDirty{false};
    bool m_alarmFilterActiveStyle{false};

    // Trace（采样记录）
    QComboBox* m_traceObject{nullptr};    // 对象选择（名字就是协议里的 name）
    QComboBox* m_traceTask{nullptr};      // 绑定的任务（首项 = 每个扫描周期）
    QLineEdit* m_traceVars{nullptr};      // 采样变量表（逗号/空格分隔）
    QSpinBox* m_traceDecim{nullptr};      // 每 N 个节拍采一点
    QSpinBox* m_traceCap{nullptr};        // 环形容量（点）
    QLineEdit* m_traceTrigger{nullptr};   // 触发变量（空 = 无触发）
    QComboBox* m_traceEdge{nullptr};      // 触发沿
    QLineEdit* m_traceExpr{nullptr};      // 触发表达式（非空 = 表达式触发）
    QDoubleSpinBox* m_traceLevel{nullptr};  // threshold for above/below/equal triggers
    QDoubleSpinBox* m_traceTol{nullptr};    // equality tolerance (0 = exact)
    QDoubleSpinBox* m_traceHyst{nullptr};   // 回差（0 = 触发后锁存）
    QSpinBox* m_tracePre{nullptr};        // 预触发保留点数（0 = 按容量）
    QSpinBox* m_tracePost{nullptr};       // 触发后再采多少点停
    QCheckBox* m_traceRepeat{nullptr};    // 重复触发模式
    QLabel* m_traceHint{nullptr};         // 状态摘要（armed/已触发/点数）
    QTableWidget* m_traceTable{nullptr};
    class TraceChart* m_traceChart{nullptr};
    QCheckBox* m_traceCursors{nullptr};      // dual measurement cursors on/off
    QLabel* m_traceCursorInfo{nullptr};      // dt readout (A/B times are drawn on the chart)
    QTableWidget* m_traceCursorTable{nullptr};  // per-channel A / B / delta
    int m_traceNavRow{-1};                // 只在该页可见时 1s 轮询
    bool m_traceFormLoaded{false};        // 表单已从工程/设备回填过（离线重进不覆盖未应用编辑）
    bool m_traceFilling{false};           // 正在回填：控件信号不当作"用户改了对象名"
    std::vector<ladderapp::TraceSettings> m_traceList;   // 页面本地副本
    int m_traceIndex = 0;
    std::function<std::vector<ladderapp::TraceSettings>()> m_traceProvider;
    std::function<void(const std::vector<ladderapp::TraceSettings>&)> m_traceSaver;
    std::function<std::vector<std::string>()> m_traceTasksProvider;

    // 报警（工程里定义、设备上求值）
    QTableWidget* m_alarmTable{nullptr};   // 配置 + 当前状态
    QTableWidget* m_alarmEvents{nullptr};  // 历史事件（raised/cleared/ack）
    QLabel* m_alarmSummary{nullptr};       // 配置/活动/未确认计数
    // 上一次确认因类权限被拒的报警名（AckAlarms 的 denied）。摘要每帧由 fillAlarms
    // 重写，提示必须挂在独立的成员上，否则下一拍轮询就把它冲掉。
    QString m_alarmAckDeniedNote;
    QComboBox* m_alarmGroupFilter{nullptr};  // 按组过滤（__All 语义：全部 / 未分组 / 组名）
    QComboBox* m_alarmLanguage{nullptr};     // 报警文本列表语言（空 = 缺省列）
    QJsonArray m_alarmEventCache;            // 最近一次 GetAlarms 的历史（导出 CSV 用）
    QLabel* m_alarmHint{nullptr};          // 没有配置时的引导
    int m_alarmNavRow{-1};
    void refreshAlarms();
    void fillAlarms(const QJsonObject& r);
    void exportAlarmCsv();
    void ackSelectedAlarms();
    void ackAllAlarms();
    void raiseSelectedAlarmEvent();

    // 信息
    QTableWidget* m_info{nullptr};

    // 应用 / PLC设置
    QLabel* m_appName{nullptr};
    QLabel* m_appPath{nullptr};
    QTableWidget* m_pous{nullptr};
    QTableWidget* m_tasks{nullptr};
    QPlainTextEdit* m_order{nullptr};

    // 程序（下载 / 在线修改）
    QLabel* m_progFile{nullptr};       // 选中的 .ldproj（路径 + 大小）
    QRadioButton* m_dlFull{nullptr};   // full：停机重装
    QRadioButton* m_dlChange{nullptr}; // change：在线修改（不打断运行）
    QPushButton* m_dlBtn{nullptr};
    QLabel* m_dlHint{nullptr};         // 上次下载结果
    QString m_dlText;                  // 选中的工程文本（下载时读取）
    QString m_dlPath;                  // 选中文件的路径（结果提示里回显）

    // 源代码 / 可运行程序（上载页）
    QPlainTextEdit* m_srcView{nullptr};   // 取回的文本（只读预览）
    QPushButton* m_srcBtn{nullptr};       // 取回工程源代码（GetSrc）
    QPushButton* m_progBtn{nullptr};      // 上载可运行程序（GetProg）
    QPushButton* m_srcSave{nullptr};      // 另存为 .ldproj / .ldapp
    QPushButton* m_srcToProg{nullptr};    // 把可运行程序文件下载回设备（Download full）
    QLabel* m_srcHint{nullptr};
    QString m_srcText;                    // 取回的文本（另存时用）
    QString m_srcName;                    // 设备侧文件名
    bool m_srcIsProgram = false;          // true = 当前文本是可运行程序文件

    // 用户与组（身份）
    QTableWidget* m_users{nullptr};       // 用户表：名字/组/启用/口令
    QTableWidget* m_groups{nullptr};      // 固定组 + 权限（只读，说明"每档能做什么"）
    QLabel* m_userHint{nullptr};          // "未配置用户 = 不设防"这类状态说明
    QLabel* m_loginState{nullptr};        // 当前登录身份（页内显示）
    QString m_loginUser;                  // 当前登录用户名（空 = 未登录/免登录）
    QString m_loginGroup;                 // 当前登录组
    // 本次会话里改过的口令：只有这些会随 SetUsers 下发；其余用户的条目不带
    // password（= 保留设备上的原口令，界面不需要、也拿不到旧口令）。
    QMap<QString, QString> m_pendingPasswords;
    quint64 m_usersVersion{0};  // 设备返回的用户表乐观并发版本号
    // 口令复杂度策略（对齐 §2.5，与 GetUsers/SetUsers 的 policy 字段同步）
    QSpinBox* m_policyMinLen{nullptr};
    QCheckBox* m_policyUpper{nullptr};
    QCheckBox* m_policyLower{nullptr};
    QCheckBox* m_policyDigit{nullptr};
    QCheckBox* m_policySpecial{nullptr};

    // 强制
    QTableWidget* m_forceVars{nullptr};
    QLineEdit* m_forceFilter{nullptr};
    QLineEdit* m_forceValue{nullptr};
    QLabel* m_forceHint{nullptr};
    QJsonObject m_forceVarsJson;       // GetVars 全量快照（名 -> 值）
    QJsonObject m_forceMap;            // GetForces 的 名字 -> 显示文本（刷新周期用）

    // 日志（对侧「日志」选项卡：成分/时间戳/严重性/描述 四列 + 五档严重性开关
    // + 成分下拉 + 搜索 + 分页 + 自动滚动 + 保存）
    QTableWidget* m_log{nullptr};
    // 严重性开关（可勾选，全勾=不屏蔽）。数组下标是**显示顺序**，与 LogLevel 的
    // 数值顺序不同：对侧按钮排的是 警告/错误/例外/信息/调试（官方帮助页原文顺序）。
    QPushButton* m_logLevelBtn[5]{nullptr, nullptr, nullptr, nullptr, nullptr};
    QComboBox* m_logSource{nullptr};        // 成分（<所有组件> = 不过滤）
    QLineEdit* m_logSearch{nullptr};        // 在消息中搜索（命中高亮）
    QPushButton* m_logNextHit{nullptr};
    QPushButton* m_logPrevHit{nullptr};
    QCheckBox* m_logAutoScroll{nullptr};
    QCheckBox* m_logAutoRefresh{nullptr};
    QPushButton* m_logOlder{nullptr};       // 较旧一页
    QPushButton* m_logNewer{nullptr};       // 较新一页
    QPushButton* m_logLatest{nullptr};      // 跳到最新
    QLabel* m_logPageInfo{nullptr};
    QTimer* m_logTimer{nullptr};            // 自动刷新节拍
    QVector<QJsonObject> m_logRows;         // 已载入条目（seq 升序）
    int m_logOffset{0};                     // 从最新一端跳过多少条（分页游标）
    QVector<int> m_logHits;                 // 当前表格里命中搜索的行
    int m_logHitCursor{-1};
    bool m_logSortAsc{true};                // 点列标题的排序方向（下一次点击用）
    unsigned logLevelMask() const;
    int logPageSize() const;
    void fetchLog(bool older);              // 拉一页（较旧 = 用 beforeSeq 游标）
    void renderLogPage();                   // 把当前页铺进表格 + 搜索高亮
    void applyLogSearchHighlight();         // 按搜索框内容重刷高亮与命中表
    void stepLogHit(bool backward);         // 下一个/上一个命中
    void saveLogToFile();                   // 保存当前显示的日志事件
    QString logLevelName(int level) const;
    // 日志落盘（设备设置里的 logToFile 一族，改完写回 SetSettings 立即生效）
    QCheckBox* m_logToFile{nullptr};
    QLineEdit* m_logDir{nullptr};
    QSpinBox* m_logMaxKb{nullptr};
    QSpinBox* m_logMaxFiles{nullptr};
    QSpinBox* m_logMaxEntries{nullptr};
    QLabel* m_logFileHint{nullptr};

    // 故障诊断页（设备诊断缓冲区，与日志是两条通路：这边有诊断码、可确认、可清除）
    QTableWidget* m_diag{nullptr};
    // 严重性开关（可勾选，全勾=不屏蔽）。数组下标 = DiagSeverity（信息0/警告1/错误2/
    // 严重错误3）；与日志页那五个按钮不是同一套词表 —— 对侧本来就是两套（见文档 §9.1）。
    QPushButton* m_diagSevBtn[4]{nullptr, nullptr, nullptr, nullptr};
    QCheckBox* m_diagUnackedOnly{nullptr};   // 只看未确认（GetDiag 的 unackedOnly）
    QLabel* m_diagHint{nullptr};             // 未确认错误数 / 提示
    QJsonArray m_diagEntries;                // 最近一次 GetDiag 的全量条目
    int m_diagNavRow{-1};                    // 「故障诊断」在左侧导航里的行号
    void refreshDiag();
    void renderDiag();
    unsigned diagSeverityMask() const;
    QLabel* m_backupPath{nullptr};
    QLabel* m_verLabel{nullptr};

    // OPC UA 直连页（runtime 内置 OPC UA 服务器）
    QLineEdit* m_uaUrl{nullptr};       // 端点 opc.tcp://ip:port（GetMap 预填可改）
    QPushButton* m_uaConnectBtn{nullptr};
    QPushButton* m_uaBrowseBtn{nullptr};
    QPushButton* m_uaReadBtn{nullptr};
    QPushButton* m_uaWriteBtn{nullptr};
    QPushButton* m_uaValuesBtn{nullptr};
    QLabel* m_uaState{nullptr};        // 连接状态
    QLabel* m_uaResult{nullptr};       // 浏览/读写结果提示
    QLineEdit* m_uaValue{nullptr};
    QTableWidget* m_uaNodes{nullptr};
    QString m_uaRoot;                  // 根对象 NodeId（GetMap rootNodeId）
    int m_uaBrowseGen{0};              // 浏览代次：后发起的浏览作废先前的结果

    // Modbus TCP 直连页（runtime 内置从站）
    QSpinBox* m_mbPort{nullptr};       // 从站端口（GetMap 预填，可改）
    QPushButton* m_mbConnectBtn{nullptr};
    QPushButton* m_mbMapBtn{nullptr};
    QPushButton* m_mbReadBtn{nullptr};
    QPushButton* m_mbWriteBtn{nullptr};
    QLabel* m_mbState{nullptr};        // 连接状态
    QLabel* m_mbTarget{nullptr};       // 目标 ip（来自通信设置）
    QLabel* m_mbResult{nullptr};       // 读写结果提示
    QLineEdit* m_mbValue{nullptr};
    QTableWidget* m_mbMap{nullptr};    // 四区地址表（区/地址/数量/名称/类型/读写）
    QJsonObject m_mbMapJson;           // GetMap 应答的 modbus 段
    QJsonObject m_uaMapJson;           // GetMap 应答的 opcua 段

    // ---- 运行状态 ----
    DeviceClient m_client;
    ModbusClient m_modbus;             // Modbus TCP 主站（直连 runtime 从站）
    OpcUaClient m_opcUa;               // OPC UA 客户端（直连 runtime 服务器）
    QTimer* m_pollTimer{nullptr};
    QJsonObject m_hello;               // 最近一次 Hello 应答
    QJsonObject m_settings;            // 最近一次 GetSettings 结果（写入时合并）
    std::vector<QPushButton*> m_opButtons;
    bool m_uiConnected{false};
    bool m_deviceLoaded{false};        // 最近一次 GetState 的 loaded（断线即失效）
    // pollState 各请求在途守卫：防止慢链路/高负载下 1s 轮询堆积并发请求
    bool m_stateBusy{false};
    bool m_varsBusy{false};
    bool m_forcesBusy{false};
    bool m_taskStatsBusy{false};
    bool m_diagBusy{false};
    bool m_traceBusy{false};
    bool m_alarmsBusy{false};
    bool m_errorDialogOpen{false};     // 防止异步回调连续失败导致模态警告框堆叠重入
    bool m_disconnecting{false};       // 显式断开/关闭销毁期抑制在途请求弹出模态警告框
    QPointer<QDialog> m_loginDialog;   // 异步登录对话框（断开连接时自动关闭）
    QStringList m_traceTableHeaders;   // 缓存 Trace 表格表头，避免每秒重复重设
    QJsonObject m_lastTraceSnapshot;   // 最近一次在线/归档 Trace 快照（用于 .trace 归档保存）
    bool m_traceArchiveMode{false};    // true = 当前展示的是离线加载的 .trace 归档，暂停在线轮询覆盖
};
