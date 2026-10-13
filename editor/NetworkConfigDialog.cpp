// 网络组态对话框实现：端口列表 + 每端口的协议勾选与参数表单 + 内置服务端口 +
// 数据链接表（远程设备的过程数据 → 本机 %IB/%QB 段的映射）。
#include "NetworkConfigDialog.h"

#include <algorithm>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

namespace {

// 协议名 -> 界面名。勾选的是"开放这个连接"，实现与否见底部说明，别在文案里
// 把预留协议说成已实现。
struct ProtocolLabel {
    const char* key;
    const char* text;
};

const std::vector<ProtocolLabel>& SerialProtocols()
{
    static const std::vector<ProtocolLabel> kProtocols = {
        {"modbus_master", QT_TRANSLATE_NOOP("QObject", "Modbus 主站")},
        {"modbus_slave", QT_TRANSLATE_NOOP("QObject", "Modbus 从站")},
        {"free", QT_TRANSLATE_NOOP("QObject", "自由协议")},
    };
    return kProtocols;
}

const std::vector<ProtocolLabel>& EtherProtocols()
{
    static const std::vector<ProtocolLabel> kProtocols = {
        {"modbus_tcp_master", QT_TRANSLATE_NOOP("QObject", "ModbusTCP 主站")},
        {"modbus_tcp_slave", QT_TRANSLATE_NOOP("QObject", "ModbusTCP 从站")},
        {"melsec_master", QT_TRANSLATE_NOOP("QObject", "Melsec 主站")},
        {"enip_scanner", QT_TRANSLATE_NOOP("QObject", "EtherNet/IP 主站")},
        {"enip_adapter", QT_TRANSLATE_NOOP("QObject", "EtherNet/IP 从站")},
    };
    return kProtocols;
}

QStringList BaudRates()
{
    return {"1200", "2400", "4800", "9600", "19200", "38400", "57600", "115200"};
}

// 端口下拉项（顺序即界面顺序）。端口数随控制器型号固定 4 个。
const std::vector<ProtocolLabel>& PortChoices()
{
    static const std::vector<ProtocolLabel> kPorts = {
        {"COM0", QT_TRANSLATE_NOOP("QObject", "COM0 (RS232)")},
        {"COM1", QT_TRANSLATE_NOOP("QObject", "COM1 (RS485)")},
        {"ETH_A", QT_TRANSLATE_NOOP("QObject", "网口A")},
        {"ETH_B", QT_TRANSLATE_NOOP("QObject", "网口B")},
    };
    return kPorts;
}

bool IsSerialPortId(const std::string& port)
{
    return port.rfind("COM", 0) == 0;
}

// 组合框 userData 里存机器可读的 key（协议名/端口 id），界面文字只是给人看的
std::string ComboKey(const QComboBox* cb)
{
    return cb->currentData().toString().toStdString();
}

// 映像段摘要：count=0 表示该方向没绑定（只服务/诊断）
QString SegmentText(int byte, int count)
{
    if (count <= 0) return QObject::tr("-");
    return QStringLiteral("%1 +%2").arg(byte).arg(count);
}

const ProtocolLabel* FindLabel(const std::vector<ProtocolLabel>& labels,
                               const std::string& key)
{
    for (const auto& p : labels)
        if (key == p.key) return &p;
    return nullptr;
}

} // namespace

NetworkConfigDialog::NetworkConfigDialog(const ladderapp::NetworkConfig& cfg,
                                         QWidget* parent)
    : MDialog(parent)
{
    setWindowTitle(tr("网络组态"));
    setModal(true);
    resize(800, 640);

    auto* root = new QVBoxLayout(this);
    auto* columns = new QHBoxLayout;
    root->addLayout(columns, 1);

    // ---- 左：端口列表（本控制器型号固定 2 串口 + 2 网口 + 内置服务）----
    auto* left = new QVBoxLayout;
    left->addWidget(new QLabel(tr("端口"), this));
    m_ports = new QListWidget(this);
    m_ports->setUniformItemSizes(true);
    left->addWidget(m_ports, 1);
    columns->addLayout(left, 0);

    m_stack = new QStackedWidget(this);
    columns->addWidget(m_stack, 1);

    // 串口按 initial 顺序，但界面位置固定：索引 0=COM0, 1=COM1（端口数写死 2）
    const ladderapp::SerialPortConfig* serials[2] = {};
    for (const auto& s : cfg.serial) {
        if (s.id == "COM0") serials[0] = &s;
        if (s.id == "COM1") serials[1] = &s;
    }
    const ladderapp::EthernetPortConfig* ethers[2] = {};
    for (const auto& e : cfg.ethernet) {
        if (e.id == "ETH_A") ethers[0] = &e;
        if (e.id == "ETH_B") ethers[1] = &e;
    }

    buildSerialPage(0, serials[0] ? *serials[0] : ladderapp::SerialPortConfig{},
                    tr("COM0 (RS232)"));
    {
        ladderapp::SerialPortConfig com1;
        com1.id = "COM1";
        com1.type = "RS485";
        if (serials[1] != nullptr) com1 = *serials[1];
        buildSerialPage(1, com1, tr("COM1 (RS485)"));
    }
    buildEtherPage(0, ethers[0] ? *ethers[0] : ladderapp::EthernetPortConfig{},
                   tr("网口A（Ethernet）"));
    {
        ladderapp::EthernetPortConfig ethB;
        ethB.id = "ETH_B";
        ethB.ip = "192.168.2.100";
        if (ethers[1] != nullptr) ethB = *ethers[1];
        buildEtherPage(1, ethB, tr("网口B（Ethernet）"));
    }
    buildDevicesPage(cfg);
    buildServicePage(cfg);

    m_ports->setCurrentRow(0);

    auto* okBtn = new QPushButton(tr("确定"), this);
    okBtn->setObjectName("netOkBtn");
    auto* cancelBtn = new QPushButton(tr("取消"), this);
    columns->addWidget(okBtn);
    columns->addWidget(cancelBtn);

    // 实现状态如实标注：这些协议的运行时驱动（Modbus RTU/TCP 主从站、Melsec MC、
    // EtherNet/IP 主从站、自由协议）均已随引擎实现并经回环链路验证；串口走
    // Win32 Comm API，以太网走 Winsock2。EtherCAT 主站的从站/轴/映像 I/O 表
    // 在 EtherCAT 组态页，这里只给入口。
    auto* hint = new QLabel(
        tr("Modbus RTU/TCP（主站/从站）、Melsec MC、EtherNet/IP（主站/从站）、"
           "自由协议、OPC UA、LA1 设备服务均已随运行时引擎实现。"
           "端口勾的是“连接开着”，数据怎么走看「数据链接」页。"
           "EtherCAT 主站从站/轴/映像 I/O 见「网络组态 → EtherCAT 组态…」。"));
    hint->setWordWrap(true);
    root->addWidget(hint);

    connect(m_ports, &QListWidget::currentRowChanged, m_stack,
            &QStackedWidget::setCurrentIndex);
    // 必须走本类 override 的 accept()（组态期校验）：绑 &QDialog::accept 会
    // 直接调基类实现，虚派发不发生，校验被绕过
    connect(okBtn, &QPushButton::clicked, this, [this] { accept(); });
    connect(cancelBtn, &QPushButton::clicked, this, &QDialog::reject);
}

void NetworkConfigDialog::buildSerialPage(int index,
                                           const ladderapp::SerialPortConfig& cfg,
                                           QString title)
{
    // 端口数与顺序固定：index 越界说明以后改了控制器型号，必须同步 UI 与默认表
    Q_ASSERT(index == 0 || index == 1);
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);

    auto* protoGroup = new QGroupBox(tr("协议（可多选）"), page);
    auto* protoLay = new QGridLayout(protoGroup);
    int col = 0;
    for (const auto& p : SerialProtocols()) {
        auto* chk = new QCheckBox(QObject::tr(p.text), protoGroup);
        chk->setChecked(cfg.Has(p.key));
        protoLay->addWidget(chk, 0, col++);
        m_serialChecks[index].emplace_back(p.key, chk);
    }
    lay->addWidget(protoGroup);

    auto* form = new QFormLayout;
    SerialUi& ui = m_serialUi[size_t(index)];
    ui.type = new QComboBox(page);
    ui.type->addItems({tr("RS232"), tr("RS485")});
    ui.type->setCurrentText(QString::fromStdString(cfg.type));
    form->addRow(tr("接口"), ui.type);
    ui.baud = new QComboBox(page);
    ui.baud->addItems(BaudRates());
    ui.baud->setCurrentText(QString::number(cfg.baud));
    form->addRow(tr("波特率"), ui.baud);
    ui.parity = new QComboBox(page);
    ui.parity->addItems({tr("偶校验"), tr("奇校验"), tr("无校验")});
    ui.parity->setCurrentIndex(cfg.parity >= 0 && cfg.parity <= 2 ? cfg.parity : 0);
    form->addRow(tr("校验"), ui.parity);
    ui.dataBits = new QComboBox(page);
    ui.dataBits->addItems({"7", "8"});
    ui.dataBits->setCurrentText(QString::number(cfg.dataBits));
    form->addRow(tr("数据位"), ui.dataBits);
    ui.stopBits = new QComboBox(page);
    ui.stopBits->addItems({"1", "2"});
    ui.stopBits->setCurrentText(QString::number(cfg.stopBits));
    form->addRow(tr("停止位"), ui.stopBits);
    ui.unitId = new QSpinBox(page);
    ui.unitId->setRange(0, 247);
    ui.unitId->setValue(cfg.unitId);
    form->addRow(tr("从站地址 / 主站对端地址"), ui.unitId);
    ui.respMs = new QSpinBox(page);
    ui.respMs->setRange(10, 60000);
    ui.respMs->setSuffix(tr(" ms"));
    ui.respMs->setValue(cfg.responseTimeoutMs);
    form->addRow(tr("响应超时"), ui.respMs);
    ui.frameMs = new QSpinBox(page);
    ui.frameMs->setRange(0, 1000);
    ui.frameMs->setSuffix(tr(" ms"));
    ui.frameMs->setValue(cfg.interFrameDelayMs);
    form->addRow(tr("帧间隔"), ui.frameMs);
    lay->addLayout(form);
    lay->addStretch(1);

    m_stack->addWidget(page);
    m_ports->addItem(title);
}

void NetworkConfigDialog::buildEtherPage(int index,
                                          const ladderapp::EthernetPortConfig& cfg,
                                          QString title)
{
    Q_ASSERT(index == 0 || index == 1);
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);

    auto* protoGroup = new QGroupBox(tr("协议（可多选）"), page);
    auto* protoLay = new QGridLayout(protoGroup);
    int row = 0, col = 0;
    for (const auto& p : EtherProtocols()) {
        auto* chk = new QCheckBox(QObject::tr(p.text), protoGroup);
        chk->setChecked(cfg.Has(p.key));
        protoLay->addWidget(chk, row, col);
        if (++col >= 3) { col = 0; ++row; }
        m_ethChecks[index].emplace_back(p.key, chk);
    }
    lay->addWidget(protoGroup);

    auto* form = new QFormLayout;
    EtherUi& ui = m_ethUi[size_t(index)];
    ui.dhcp = new QCheckBox(tr("DHCP 自动获取"), page);
    ui.dhcp->setChecked(cfg.dhcp);
    form->addRow(tr("IP 获取方式"), ui.dhcp);
    ui.ip = new QLineEdit(QString::fromStdString(cfg.ip), page);
    form->addRow(tr("IP 地址"), ui.ip);
    ui.mask = new QLineEdit(QString::fromStdString(cfg.mask), page);
    form->addRow(tr("子网掩码"), ui.mask);
    ui.gateway = new QLineEdit(QString::fromStdString(cfg.gateway), page);
    form->addRow(tr("网关"), ui.gateway);
    ui.tcpPort = new QSpinBox(page);
    ui.tcpPort->setRange(1, 65535);
    ui.tcpPort->setValue(cfg.tcpPort);
    form->addRow(tr("TCP 端口（从站监听 / 主站对端）"), ui.tcpPort);
    ui.peerIp = new QLineEdit(QString::fromStdString(cfg.peerIp), page);
    ui.peerIp->setPlaceholderText(tr("主站协议填写对从站 IP，从站监听留空"));
    form->addRow(tr("主站对端 IP"), ui.peerIp);
    ui.unitId = new QSpinBox(page);
    ui.unitId->setRange(0, 247);
    ui.unitId->setValue(cfg.unitId);
    form->addRow(tr("Modbus 单元号"), ui.unitId);
    ui.timeoutMs = new QSpinBox(page);
    ui.timeoutMs->setRange(100, 60000);
    ui.timeoutMs->setSuffix(tr(" ms"));
    ui.timeoutMs->setValue(cfg.timeoutMs);
    form->addRow(tr("主站响应超时"), ui.timeoutMs);
    lay->addLayout(form);
    lay->addStretch(1);

    m_stack->addWidget(page);
    m_ports->addItem(title);
}

void NetworkConfigDialog::buildServicePage(const ladderapp::NetworkConfig& cfg)
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->addWidget(new QLabel(tr("内置服务（不挂在端口上，属控制器对外连接）"), page));

    auto* form = new QFormLayout;
    auto addPort = [&](const QString& label, int value, QSpinBox** out) {
        auto* sp = new QSpinBox(page);
        sp->setRange(0, 65535);
        sp->setSpecialValueText(tr("关闭"));
        sp->setValue(value);
        form->addRow(label, sp);
        *out = sp;
    };
    addPort(tr("Modbus TCP 从站"), cfg.modbusServerPort, &m_modbusPort);
    addPort(tr("OPC UA 服务器"), cfg.opcUaServerPort, &m_uaPort);
    addPort(tr("LA1 设备服务（编辑器接入）"), cfg.deviceServerPort, &m_devPort);
    lay->addLayout(form);
    lay->addWidget(new QLabel(
        tr("运行时未显式指定 --modbusport/--uaport/--devport 时按这里的端口起服务；"
           "命令行指定则以命令行为准。端口 0 = 关闭该服务。"), page));
    lay->addStretch(1);

    m_stack->addWidget(page);
    m_ports->addItem(tr("内置服务"));
}

void NetworkConfigDialog::buildDevicesPage(const ladderapp::NetworkConfig& cfg)
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);

    auto* intro = new QLabel(
        tr("数据链接：把远程设备的过程数据映射进本机映像。端口上勾协议说“这条"
           "链路开着”，这里说“数据怎么走”——主站问哪台设备、从哪个地址开始、"
           "读回来的数据落进 %IB/%QB 哪一段。不配任何链接 = 不产生过程数据"
           "交换（老工程行为不变）。"), page);
    intro->setWordWrap(true);
    lay->addWidget(intro);

    m_devices = cfg.devices;

    m_devTable = new QTableWidget(page);
    m_devTable->setObjectName("devTable");
    m_devTable->setColumnCount(10);
    m_devTable->setHorizontalHeaderLabels(
        {tr("启用"), tr("端口"), tr("协议"), tr("设备名"), tr("对端"),
         tr("单元/站号"), tr("%IB 段"), tr("%QB 段"), tr("寄存器/D区首址"),
         tr("轮询")});
    m_devTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_devTable->setSelectionMode(QAbstractItemView::SingleSelection);
    m_devTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_devTable->verticalHeader()->setVisible(false);
    m_devTable->horizontalHeader()->setSectionResizeMode(
        3, QHeaderView::Stretch);
    lay->addWidget(m_devTable, 2);

    auto* btns = new QHBoxLayout;
    auto* addBtn = new QPushButton(tr("添加链接"), page);
    auto* delBtn = new QPushButton(tr("删除链接"), page);
    btns->addWidget(addBtn);
    btns->addWidget(delBtn);
    btns->addStretch(1);
    lay->addLayout(btns);

    // ---- 下方：当前选中设备的字段表单（含协议专属与映像绑定）----
    m_devFormBox = new QGroupBox(tr("链接属性"), page);
    auto* form = new QFormLayout(m_devFormBox);
    m_devEnabled = new QCheckBox(tr("启用"), m_devFormBox);
    form->addRow(tr("状态"), m_devEnabled);
    m_devLinkPort = new QComboBox(m_devFormBox);
    m_devLinkPort->setObjectName("devLinkPort");
    for (const auto& p : PortChoices())
        m_devLinkPort->addItem(QObject::tr(p.text), QString::fromStdString(p.key));
    form->addRow(tr("所属端口"), m_devLinkPort);
    m_devProto = new QComboBox(m_devFormBox);
    form->addRow(tr("协议"), m_devProto);
    m_devName = new QLineEdit(m_devFormBox);
    m_devName->setPlaceholderText(tr("日志/诊断用，可空"));
    form->addRow(tr("设备名"), m_devName);
    m_devHost = new QLineEdit(m_devFormBox);
    m_devHost->setPlaceholderText(tr("主站填对从站 IP；空 = 继承端口「主站对端 IP」"));
    form->addRow(tr("对端 IP"), m_devHost);
    m_devTcpPort = new QSpinBox(m_devFormBox);
    m_devTcpPort->setRange(0, 65535);
    m_devTcpPort->setSpecialValueText(tr("继承端口"));
    form->addRow(tr("TCP 端口"), m_devTcpPort);
    m_devUnit = new QSpinBox(m_devFormBox);
    m_devUnit->setRange(0, 247);
    m_devUnit->setSpecialValueText(tr("继承端口"));
    form->addRow(tr("单元号 / 站号"), m_devUnit);
    m_devAddr = new QSpinBox(m_devFormBox);
    m_devAddr->setRange(0, 65535);
    form->addRow(tr("寄存器 / D区首址"), m_devAddr);
    m_devAux = new QSpinBox(m_devFormBox);
    m_devAux->setRange(0, 65535);
    form->addRow(tr("协议专属（Melsec 网络号 / CIP 汇编实例）"), m_devAux);
    m_devInByte = new QSpinBox(m_devFormBox);
    m_devInByte->setRange(0, ladderapp::IoConfig::kBytesMax);
    m_devInCount = new QSpinBox(m_devFormBox);
    m_devInCount->setObjectName("devInCount");
    m_devInCount->setRange(0, ladderapp::IoConfig::kBytesMax);
    auto* inRow = new QHBoxLayout;
    inRow->addWidget(m_devInByte);
    inRow->addWidget(new QLabel(tr("+"), m_devFormBox));
    inRow->addWidget(m_devInCount);
    inRow->addWidget(new QLabel(tr("字节"), m_devFormBox));
    inRow->addStretch(1);
    form->addRow(tr("%IB 起始字节 + 长度"), inRow);
    m_devOutByte = new QSpinBox(m_devFormBox);
    m_devOutByte->setRange(0, ladderapp::IoConfig::kBytesMax);
    m_devOutCount = new QSpinBox(m_devFormBox);
    m_devOutCount->setRange(0, ladderapp::IoConfig::kBytesMax);
    auto* outRow = new QHBoxLayout;
    outRow->addWidget(m_devOutByte);
    outRow->addWidget(new QLabel(tr("+"), m_devFormBox));
    outRow->addWidget(m_devOutCount);
    outRow->addWidget(new QLabel(tr("字节"), m_devFormBox));
    outRow->addStretch(1);
    form->addRow(tr("%QB 起始字节 + 长度"), outRow);
    m_devPollMs = new QSpinBox(m_devFormBox);
    m_devPollMs->setRange(0, 60000);
    m_devPollMs->setSpecialValueText(tr("每次扫描"));
    m_devPollMs->setSuffix(tr(" ms"));
    form->addRow(tr("轮询周期"), m_devPollMs);
    lay->addWidget(m_devFormBox);

    // 选中行变化 → 表单换成该设备的字段（loadDevicesForm 内部会挡信号，不回调）
    connect(m_devTable, &QTableWidget::currentItemChanged, this,
            [this](QTableWidgetItem*, QTableWidgetItem*) {
                const int row = m_devTable->currentRow();
                if (row >= 0 && row < int(m_devices.size())) loadDevicesForm(row);
            });

    // 表格里勾"启用"= 快速停用/恢复某条链接，直接写回数据
    connect(m_devTable, &QTableWidget::itemChanged, this,
            [this](QTableWidgetItem* it) {
                if (it == nullptr || it->column() != 0) return;
                const int row = it->row();
                if (row < 0 || row >= int(m_devices.size())) return;
                const bool en = it->checkState() == Qt::Checked;
                if (m_devices[size_t(row)].enabled == en) return;
                m_devices[size_t(row)].enabled = en;
                refreshDevicesTable();
            });

    // 表单任何改动即时写回并刷新表格当前行
    const auto commit = [this] { commitDevicesForm(); };
    connect(m_devEnabled, &QCheckBox::clicked, this, commit);
    connect(m_devName, &QLineEdit::textChanged, this, commit);
    connect(m_devHost, &QLineEdit::textChanged, this, commit);
    for (QSpinBox* sp : {m_devTcpPort, m_devUnit, m_devAddr, m_devAux,
                         m_devInByte, m_devInCount, m_devOutByte, m_devOutCount,
                         m_devPollMs}) {
        connect(sp, QOverload<int>::of(&QSpinBox::valueChanged), this, commit);
    }
    connect(m_devLinkPort, &QComboBox::currentIndexChanged, this, [this](int) {
        commitDevicesForm();
        if (m_selDev < 0) return;   // 无选中行（此时表单已置灰，正常进不来）
        // 协议列表随介质切换：串口只列串口协议，网口只列网口协议
        const std::string& port = m_devices[size_t(m_selDev)].port;
        const std::string& keep = m_devices[size_t(m_selDev)].protocol;
        const auto& list = IsSerialPortId(port) ? SerialProtocols()
                                                : EtherProtocols();
        {
            const QSignalBlocker blocker(m_devProto);
            m_devProto->clear();
            for (const auto& p : list)
                m_devProto->addItem(QObject::tr(p.text), QString::fromStdString(p.key));
            for (int i = 0; i < m_devProto->count(); ++i) {
                if (m_devProto->itemData(i).toString().toStdString() == keep) {
                    m_devProto->setCurrentIndex(i);
                    break;
                }
            }
        }
        // 介质变了而旧协议不在新名单里：以表单首个为准写回，免得表里存着
        // ResolveDevice 会拒的岔协议
        if (FindLabel(list, ComboKey(m_devProto)) == nullptr)
            m_devices[size_t(m_selDev)].protocol = ComboKey(m_devProto);
        commitDevicesForm();
    });
    connect(m_devProto, &QComboBox::currentIndexChanged, this, commit);

    connect(addBtn, &QPushButton::clicked, this, [this] {
        ladderapp::NetworkDevice dev;   // 默认挂网口A：当前最常用
        dev.protocol = "modbus_tcp_master";
        m_devices.push_back(dev);
        refreshDevicesTable();
        m_devTable->setCurrentCell(int(m_devices.size()) - 1, 1);
        loadDevicesForm(int(m_devices.size()) - 1);
    });
    connect(delBtn, &QPushButton::clicked, this, [this] {
        if (m_selDev < 0 || m_devices.empty()) return;
        m_devices.erase(m_devices.begin() + m_selDev);
        refreshDevicesTable();
        if (!m_devices.empty()) {
            const int row = std::min(m_selDev, int(m_devices.size()) - 1);
            m_devTable->setCurrentCell(row, 1);
            loadDevicesForm(row);
        }
    });

    // 打开对话框默认选中第一条链接（不是最后一条）：组态工程打开时用户
    // 要看的是第一个设备，删除行后的保留逻辑另在 refreshDevicesTable 里
    m_selDev = m_devices.empty() ? -1 : 0;
    refreshDevicesTable();
}

void NetworkConfigDialog::refreshDevicesTable()
{
    if (m_devTable == nullptr) return;
    // 整表重建时挡选中变化信号：选中项由本函数末尾显式恢复，避免递归
    const QSignalBlocker blocker(m_devTable);
    m_devTable->setRowCount(int(m_devices.size()));
    for (size_t r = 0; r < m_devices.size(); ++r) {
        const ladderapp::NetworkDevice& d = m_devices[r];
        auto makeItem = [](const QString& text) {
            auto* it = new QTableWidgetItem(text);
            it->setFlags(it->flags() & ~Qt::ItemIsEditable);
            return it;
        };
        auto* chk = new QTableWidgetItem;
        chk->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsSelectable |
                      Qt::ItemIsEnabled);
        chk->setCheckState(d.enabled ? Qt::Checked : Qt::Unchecked);
        m_devTable->setItem(int(r), 0, chk);
        m_devTable->setItem(int(r), 1, makeItem(QString::fromStdString(d.port)));
        const ProtocolLabel* label =
            IsSerialPortId(d.port) ? FindLabel(SerialProtocols(), d.protocol)
                                   : FindLabel(EtherProtocols(), d.protocol);
        m_devTable->setItem(int(r), 2,
                            makeItem(label != nullptr ? QObject::tr(label->text)
                                                      : tr("（未知协议）")));
        m_devTable->setItem(int(r), 3, makeItem(
            QString::fromStdString(d.name)));
        m_devTable->setItem(int(r), 4, makeItem(
            d.host.empty() ? tr("-") : QString::fromStdString(d.host)));
        m_devTable->setItem(int(r), 5, makeItem(QString::number(d.unit)));
        m_devTable->setItem(int(r), 6, makeItem(SegmentText(d.inByte, d.inCount)));
        m_devTable->setItem(int(r), 7,
                            makeItem(SegmentText(d.outByte, d.outCount)));
        m_devTable->setItem(int(r), 8, makeItem(QString::number(d.addr)));
        m_devTable->setItem(int(r), 9, makeItem(
            d.pollMs > 0 ? tr("%1 ms").arg(d.pollMs) : tr("每周期")));
    }
    if (m_selDev >= int(m_devices.size())) m_selDev = int(m_devices.size()) - 1;
    if (m_selDev >= 0) {
        m_devTable->setCurrentCell(m_selDev, 1);
        loadDevicesForm(m_selDev);
    } else {
        m_devTable->clearSelection();
        m_devFormBox->setEnabled(false);   // 空表：没有可编辑的行
    }
}

void NetworkConfigDialog::loadDevicesForm(int row)
{
    m_selDev = row;
    const bool ok = row >= 0 && row < int(m_devices.size());
    m_devFormBox->setEnabled(ok);
    if (!ok) return;
    const ladderapp::NetworkDevice& d = m_devices[size_t(row)];

    // 装载表单期间挡住一切写回：此刻的设值不是用户输入
    QSignalBlocker b0(m_devEnabled);
    QSignalBlocker b1(m_devLinkPort);
    QSignalBlocker b2(m_devProto);
    QSignalBlocker b3(m_devName);
    QSignalBlocker b4(m_devHost);
    QSignalBlocker b5(m_devTcpPort);
    QSignalBlocker b6(m_devUnit);
    QSignalBlocker b7(m_devAddr);
    QSignalBlocker b8(m_devAux);
    QSignalBlocker b9(m_devInByte);
    QSignalBlocker b10(m_devInCount);
    QSignalBlocker b11(m_devOutByte);
    QSignalBlocker b12(m_devOutCount);
    QSignalBlocker b13(m_devPollMs);

    m_devEnabled->setChecked(d.enabled);
    const bool serial = IsSerialPortId(d.port);
    const auto& ports = PortChoices();
    const ProtocolLabel* portLabel = FindLabel(ports, d.port);
    if (portLabel != nullptr) {
        m_devLinkPort->setCurrentText(QObject::tr(portLabel->text));
    } else {
        m_devLinkPort->setCurrentIndex(serial ? 0 : 2);
    }
    const auto& protos = serial ? SerialProtocols() : EtherProtocols();
    m_devProto->clear();
    for (const auto& p : protos)
        m_devProto->addItem(QObject::tr(p.text), QString::fromStdString(p.key));
    const ProtocolLabel* pLabel = FindLabel(protos, d.protocol);
    if (pLabel != nullptr) {
        m_devProto->setCurrentText(QObject::tr(pLabel->text));
    } else if (m_devProto->count() > 0) {
        // 工程里存了名单外协议（手改 JSON 才会有）：以表单口径为准写回，
        // 不让表里留着连装载期 ResolveDevice 都过不了的岔协议
        m_devProto->setCurrentIndex(0);
        m_devices[size_t(row)].protocol = ComboKey(m_devProto);
    }
    m_devName->setText(QString::fromStdString(d.name));
    m_devHost->setText(QString::fromStdString(d.host));
    m_devTcpPort->setValue(d.tcpPort);
    m_devUnit->setValue(d.unit);
    m_devAddr->setValue(d.addr);
    m_devAux->setValue(d.aux);
    m_devInByte->setValue(d.inByte);
    m_devInCount->setValue(d.inCount);
    m_devOutByte->setValue(d.outByte);
    m_devOutCount->setValue(d.outCount);
    m_devPollMs->setValue(d.pollMs);
}

void NetworkConfigDialog::commitDevicesForm()
{
    if (m_selDev < 0 || m_devTable == nullptr) return;
    if (m_selDev >= int(m_devices.size())) return;
    ladderapp::NetworkDevice& d = m_devices[size_t(m_selDev)];
    d.enabled = m_devEnabled->isChecked();
    d.port = ComboKey(m_devLinkPort);
    d.protocol = ComboKey(m_devProto);
    d.name = m_devName->text().trimmed().toStdString();
    d.host = m_devHost->text().trimmed().toStdString();
    d.tcpPort = m_devTcpPort->value();
    d.unit = m_devUnit->value();
    d.addr = m_devAddr->value();
    d.aux = m_devAux->value();
    d.inByte = m_devInByte->value();
    d.inCount = m_devInCount->value();
    d.outByte = m_devOutByte->value();
    d.outCount = m_devOutCount->value();
    d.pollMs = m_devPollMs->value();
    refreshDevicesTable();
}

bool NetworkConfigDialog::ValidateDevices(QString* err) const
{
    // 装载期 ResolveDevice 的口径提前到组态期：非法绑定进不了工程
    const ladderapp::NetworkConfig cfg = Result();
    for (size_t i = 0; i < cfg.devices.size(); ++i) {
        const ladderapp::NetworkDevice& d = cfg.devices[i];
        if (!d.enabled) continue;   // 停用的链接不校验，保存后装载期再报
        ladderapp::ResolvedDevice rd;
        std::string why;
        if (!cfg.ResolveDevice(d, rd, &why)) {
            if (err != nullptr)
                *err = tr("第 %1 条数据链接无效：%2")
                           .arg(i + 1)
                           .arg(QString::fromStdString(why));
            return false;
        }
    }
    return true;
}

void NetworkConfigDialog::accept()
{
    // 把用户带到数据链接页，别让报错和出错的地方隔着好几页
    QString err;
    if (!ValidateDevices(&err)) {
        QMessageBox::warning(this, tr("组态有误"), err);
        m_ports->setCurrentRow(
            m_stack->indexOf(m_devTable->parentWidget()));
        return;   // 留在对话框里接着改
    }
    QDialog::accept();
}

ladderapp::NetworkConfig NetworkConfigDialog::Result() const
{
    ladderapp::NetworkConfig out;
    auto collect = [](const std::vector<std::pair<std::string, QCheckBox*>>& checks,
                      std::vector<std::string>* dst) {
        for (const auto& [key, chk] : checks)
            if (chk->isChecked()) dst->push_back(key);
    };

    for (int i = 0; i < 2; ++i) {
        ladderapp::SerialPortConfig s;
        s.id = (i == 0) ? "COM0" : "COM1";
        s.type = m_serialUi[size_t(i)].type->currentText() == tr("RS485")
                     ? "RS485" : "RS232";
        collect(m_serialChecks[i], &s.protocols);
        s.baud = m_serialUi[size_t(i)].baud->currentText().toInt();
        s.parity = m_serialUi[size_t(i)].parity->currentIndex();
        s.dataBits = m_serialUi[size_t(i)].dataBits->currentText().toInt();
        s.stopBits = m_serialUi[size_t(i)].stopBits->currentText().toInt();
        s.unitId = m_serialUi[size_t(i)].unitId->value();
        s.responseTimeoutMs = m_serialUi[size_t(i)].respMs->value();
        s.interFrameDelayMs = m_serialUi[size_t(i)].frameMs->value();
        out.serial.push_back(std::move(s));
    }
    for (int i = 0; i < 2; ++i) {
        ladderapp::EthernetPortConfig e;
        e.id = (i == 0) ? "ETH_A" : "ETH_B";
        e.dhcp = m_ethUi[size_t(i)].dhcp->isChecked();
        e.ip = m_ethUi[size_t(i)].ip->text().trimmed().toStdString();
        e.peerIp = m_ethUi[size_t(i)].peerIp->text().trimmed().toStdString();
        e.mask = m_ethUi[size_t(i)].mask->text().trimmed().toStdString();
        e.gateway = m_ethUi[size_t(i)].gateway->text().trimmed().toStdString();
        collect(m_ethChecks[i], &e.protocols);
        e.tcpPort = m_ethUi[size_t(i)].tcpPort->value();
        e.unitId = m_ethUi[size_t(i)].unitId->value();
        e.timeoutMs = m_ethUi[size_t(i)].timeoutMs->value();
        out.ethernet.push_back(std::move(e));
    }
    out.modbusServerPort = m_modbusPort->value();
    out.opcUaServerPort = m_uaPort->value();
    out.deviceServerPort = m_devPort->value();
    out.devices = m_devices;
    return out;
}
