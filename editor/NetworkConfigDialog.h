#pragma once
// 网络组态对话框（CODESYS Device → 网络组态的极简版）：把控制器上所有通信连接
// 摆到明面上 —— 串口 COM0(RS232)/COM1(RS485)、以太网 网口A/网口B、内置服务
// （Modbus TCP 从站 / OPC UA / LA1 设备服务）逐个端口配置：
//   一个端口可同时开多种协议（CODESYS 就是端口下的复选框，如网口同时跑
//   Modbus TCP 主站 + 从站）。协议名与参数存进工程 network 段（见 ProjectDoc）。
// EtherCAT 主站另有组态页（轴/从站/映像 I/O），本对话框给入口，不重复它的表格。
#include <QDialog>
#include <QString>
#include <vector>

#include "MDialog.h"
#include "ladderapp/common/ProjectDoc.hpp"

class QCheckBox;
class QComboBox;
class QGroupBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QSpinBox;
class QStackedWidget;
class QTableWidget;

class NetworkConfigDialog : public MDialog
{
    Q_OBJECT
public:
    explicit NetworkConfigDialog(const ladderapp::NetworkConfig& initial,
                                 QWidget* parent = nullptr);
    ladderapp::NetworkConfig Result() const;

    // 数据链接合法性（与装载期 ResolveDevice 同口径）。err 指明第几条、什么
    // 毛病。accept() 靠它挡住非法组态；调用方（含测试）也可单独问。
    bool ValidateDevices(QString* err = nullptr) const;

private:
    void buildSerialPage(int index, const ladderapp::SerialPortConfig& cfg,
                         QString title);
    void buildEtherPage(int index, const ladderapp::EthernetPortConfig& cfg,
                         QString title);
    void buildServicePage(const ladderapp::NetworkConfig& cfg);
    void buildDevicesPage(const ladderapp::NetworkConfig& cfg);

    // 数据链接页：表格（设备列表）与下方表单（当前选中设备的字段）公用同一份
    // m_devices；表单任何改动即时写回并刷新表格当前行
    void loadDevicesForm(int row);
    void commitDevicesForm();
    void refreshDevicesTable();

    void accept() override;

    QListWidget* m_ports{nullptr};      // 左侧端口列表（决定右侧切哪一页）
    QStackedWidget* m_stack{nullptr};
    // 每端口的协议勾选：协议名 -> 复选框
    std::vector<std::pair<std::string, QCheckBox*>> m_serialChecks[2];
    std::vector<std::pair<std::string, QCheckBox*>> m_ethChecks[2];
    // 服务端口（Modbus TCP 从站 / OPC UA / LA1 设备服务）
    QSpinBox* m_modbusPort{nullptr};
    QSpinBox* m_uaPort{nullptr};
    QSpinBox* m_devPort{nullptr};
    // 端口详情控件（按页指针取，端口数固定 2+2）
    struct SerialUi {
        QComboBox* type{nullptr};
        QComboBox* baud{nullptr};
        QComboBox* parity{nullptr};
        QComboBox* dataBits{nullptr};
        QComboBox* stopBits{nullptr};
        QSpinBox* unitId{nullptr};
        QSpinBox* respMs{nullptr};
        QSpinBox* frameMs{nullptr};
    };
    struct EtherUi {
        QCheckBox* dhcp{nullptr};
        QLineEdit* ip{nullptr};
        QLineEdit* peerIp{nullptr};
        QLineEdit* mask{nullptr};
        QLineEdit* gateway{nullptr};
        QSpinBox* tcpPort{nullptr};
        QSpinBox* unitId{nullptr};
        QSpinBox* timeoutMs{nullptr};
    };
    std::vector<SerialUi> m_serialUi{2};
    std::vector<EtherUi> m_ethUi{2};

    // 数据链接页：设备列表 + 当前选中设备的字段表单（进程数据映射 %I/%Q）
    QTableWidget* m_devTable{nullptr};
    QGroupBox* m_devFormBox{nullptr};   // 字段表单容器（无选中设备时置灰）
    std::vector<ladderapp::NetworkDevice> m_devices;
    int m_selDev{-1};                    // 当前编辑行，-1 = 无设备
    QCheckBox* m_devEnabled{nullptr};
    QComboBox* m_devLinkPort{nullptr};   // 注意与服务页的 m_devPort（LA1 服务端口）区分
    QComboBox* m_devProto{nullptr};
    QLineEdit* m_devName{nullptr};
    QLineEdit* m_devHost{nullptr};
    QSpinBox* m_devTcpPort{nullptr};
    QSpinBox* m_devUnit{nullptr};
    QSpinBox* m_devAddr{nullptr};
    QSpinBox* m_devAux{nullptr};
    QSpinBox* m_devInByte{nullptr};
    QSpinBox* m_devInCount{nullptr};
    QSpinBox* m_devOutByte{nullptr};
    QSpinBox* m_devOutCount{nullptr};
    QSpinBox* m_devPollMs{nullptr};
};
