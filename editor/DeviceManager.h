#pragma once
// 设备管理器（中央页签）：左侧分组导航 + 右侧属性页，经 DeviceClient（LA1
// 协议，见 ladderapp/common/DeviceProtocol.hpp）连接 LadderRuntime 并读写设备
// 参数。分组组织参考 CODESYS/InoProShop 的设备管理器。
//
// 已实现（真实读写）：通信设置 / 应用 / 备份和恢复 / PLC设置 / 日志 /
//     系统设置（错误运行模式、掉电保存、网络、时间与时区）/ 升级（版本查询）/
//     状态（运行控制 + 变量快照）/ 信息 / OPC UA（直连 runtime 内置服务器，
//     browse + 读写）/ Modbus TCP（直连 runtime 内置从站，按地址表读写）
// 占位（runtime 未提供该服务）：用户和组 / 文件夹 / PLC shell
#include <QJsonObject>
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
    QString AddressText() const;   // "ip:port"；未连接为空（状态栏用）

signals:
    // EditorWindow 据此刷新状态栏的设备指示
    void connectionChanged(bool up, const QString& text);

private:
    using Handler = std::function<void(const QJsonObject&)>;

    // ---- 通用 ----
    void req(quint16 service, const QJsonObject& body, Handler handler);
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
    QWidget* buildPlaceholderPage(const QString& title, const QString& why);
    QWidget* buildLogPage();
    QWidget* buildSystemPage();
    QWidget* buildUpgradePage();
    QWidget* buildStatusPage();
    QWidget* buildInfoPage();
    QWidget* buildOpcUaPage();   // OPC UA 直连页（runtime 内置 OPC UA 服务器）
    QWidget* buildModbusPage();  // Modbus TCP 直连页（runtime 内置从站）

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
    void refreshApp();                 // GetApp：工程/POU + 任务 + 执行顺序
    void refreshLog();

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
};
