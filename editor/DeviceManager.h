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
//     源代码（GetSrc 0x0018 取回整个工程 / GetProg 0x0019 上载可运行程序）
// 占位（runtime 未提供该服务）：用户和组 / PLC shell
#include <QJsonObject>
#include <QStringList>
#include <QVector>
#include <QWidget>

#include <functional>
#include <vector>

#include "DeviceClient.h"
#include "ModbusClient.h"
#include "OpcUaClient.h"

class QCheckBox;
class QComboBox;
class QDateEdit;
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
    // Explicit disconnect (host tears down the virtual PLC; no-op when not connected)
    void Disconnect() { m_client.Disconnect(); }
    QString AddressText() const;   // "ip:port"；未连接为空（状态栏用）
    // 设备侧 GetState 的 loaded：工程是否已装载。断点/单步被拒最常见的原因就是它
    // 还是假（"连上了但还没下载"），调用方据此给出人话而不是等设备回一个错误码。
    bool DeviceLoaded() const { return m_deviceLoaded; }
    // 切换显示进制后按缓存重排两页的表（不重新发请求；1s 轮询随后也会按新口径刷新）
    void ApplyDisplayRadix();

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
    QWidget* buildPlaceholderPage(const QString& title, const QString& why);
    QWidget* buildLogPage();
    QWidget* buildSystemPage();
    QWidget* buildUpgradePage();
    QWidget* buildStatusPage();
    QWidget* buildInfoPage();
    QWidget* buildOpcUaPage();   // OPC UA 直连页（runtime 内置 OPC UA 服务器）
    QWidget* buildModbusPage();  // Modbus TCP 直连页（runtime 内置从站）
    QWidget* buildSourcePage();  // 源代码 / 可运行程序：上载与下载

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
    void fillVarsRows();             // 缓存 -> 状态页变量表（换进制时重排用）
    std::vector<QStringList> varRows(const QString& filter) const;  // 缓存 -> 行（唯一排版口径）
    void showRadixMenu(QWidget* host, const QPoint& pos);  // 右键"显示模式"
    void refreshApp();                 // GetApp：工程/POU + 任务 + 执行顺序
    void refreshLog();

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

    // 强制
    QTableWidget* m_forceVars{nullptr};
    QLineEdit* m_forceFilter{nullptr};
    QLineEdit* m_forceValue{nullptr};
    QLabel* m_forceHint{nullptr};
    QJsonObject m_forceVarsJson;       // GetVars 全量快照（名 -> 值）
    QJsonObject m_forceMap;            // GetForces 的 名字 -> 显示文本（刷新周期用）

    // 日志 / 备份 / 升级
    QPlainTextEdit* m_log{nullptr};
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
};
