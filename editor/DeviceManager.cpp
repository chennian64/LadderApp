// 设备管理器实现：左侧分组导航 + 右侧属性页，经 DeviceClient 走 LA1 协议。
// 交互约定：用户点击类操作失败弹框（requireOk）；连接后自动拉一遍只读数据；
// 状态页 1s 轮询（GetState + GetVars），断开即停轮询并停用全部操作按钮。
#include "DeviceManager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateEdit>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTimeEdit>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

#include <QHash>
#include <QJsonArray>

#include "ladderapp/common/DeviceProtocol.hpp"

namespace {

namespace proto = ladderapp::proto;

// 枚举 -> 协议参数（scoped enum 不隐式转整数）
quint16 S(proto::Service s) { return static_cast<quint16>(s); }

QTableWidget* MakeTable(const QStringList& headers, QWidget* parent)
{
    auto* t = new QTableWidget(0, headers.size(), parent);
    t->setHorizontalHeaderLabels(headers);
    t->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    t->verticalHeader()->setVisible(false);
    t->setEditTriggers(QAbstractItemView::NoEditTriggers);
    t->setSelectionBehavior(QAbstractItemView::SelectRows);
    t->setFrameShape(QFrame::NoFrame);
    return t;
}

void SetRows(QTableWidget* t, const std::vector<QStringList>& rows)
{
    t->setRowCount(static_cast<int>(rows.size()));
    for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
        for (int c = 0; c < t->columnCount() && c < static_cast<int>(rows[r].size());
             ++c)
            t->setItem(r, c, new QTableWidgetItem(rows[r][c]));
    }
}

// 4 段 IP 输入行（0-255），点号分隔
QWidget* MakeIpRow(QWidget* parent, QSpinBox* out[4])
{
    auto* w = new QWidget(parent);
    auto* h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    h->setSpacing(2);
    for (int i = 0; i < 4; ++i) {
        auto* s = new QSpinBox(w);
        s->setRange(0, 255);
        s->setFixedWidth(54);
        h->addWidget(s);
        out[i] = s;
        if (i < 3) h->addWidget(new QLabel(QStringLiteral("."), w));
    }
    h->addStretch();
    return w;
}

// 运行状态 -> 中文 + 颜色
void StyleState(QLabel* label, const QString& code)
{
    QString text;
    QString color = QStringLiteral("#c8c8c8");
    if (code == QLatin1String("run")) {
        text = QObject::tr("运行中");
        color = QStringLiteral("#4ec94e");
    } else if (code == QLatin1String("pause")) {
        text = QObject::tr("已暂停");
        color = QStringLiteral("#e8c04a");
    } else if (code == QLatin1String("stop")) {
        text = QObject::tr("已停止");
        color = QStringLiteral("#e06c6c");
    } else {
        text = QObject::tr("未知");
    }
    label->setText(text);
    label->setStyleSheet(QStringLiteral("color:%1;font-weight:bold;").arg(color));
}

QString UptimeText(qint64 ms)
{
    const qint64 s = ms / 1000;
    return QStringLiteral("%1:%2:%3")
        .arg(s / 3600)
        .arg((s % 3600) / 60, 2, 10, QLatin1Char('0'))
        .arg(s % 60, 2, 10, QLatin1Char('0'));
}

} // namespace

// ===========================================================================
DeviceManager::DeviceManager(QWidget* parent) : QWidget(parent)
{
    auto* root = new QHBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    m_nav = new QListWidget(this);
    m_nav->setFixedWidth(180);
    m_nav->setObjectName(QStringLiteral("deviceNav"));
    root->addWidget(m_nav);

    m_stack = new QStackedWidget(this);
    root->addWidget(m_stack, 1);

    // 分组顺序与设备管理器惯例一致（通信 -> 应用 -> 维护 -> 系统 -> 状态/信息）
    auto addNav = [this](const QString& title, QWidget* page) {
        m_nav->addItem(title);
        m_stack->addWidget(page);
    };
    addNav(tr("通信设置"), buildCommPage());
    addNav(tr("应用"), buildAppPage());
    addNav(tr("备份和恢复"), buildBackupPage());
    addNav(tr("PLC设置"), buildPlcPage());
    addNav(tr("用户和组"),
           buildPlaceholderPage(tr("用户和组"),
                                tr("运行时侧的用户/组与权限管理尚未实现，LA1 协议"
                                   "没有对应服务码（连接无需登录）。")));
    addNav(tr("文件夹"),
           buildPlaceholderPage(tr("文件夹"),
                                tr("设备文件浏览与程序上/下载通道尚未实现，LA1 协议"
                                   "没有对应服务码。")));
    addNav(tr("PLC shell"),
           buildPlaceholderPage(tr("PLC shell"),
                                tr("运行时命令行通道尚未实现；设备控制请用\"状态\"页的"
                                   "运行/暂停/停止，日志请用\"日志\"页。")));
    addNav(tr("OPC UA"), buildOpcUaPage());
    addNav(tr("Modbus TCP"), buildModbusPage());
    addNav(tr("日志"), buildLogPage());
    addNav(tr("系统设置"), buildSystemPage());
    addNav(tr("升级"), buildUpgradePage());
    addNav(tr("状态"), buildStatusPage());
    addNav(tr("信息"), buildInfoPage());

    connect(m_nav, &QListWidget::currentRowChanged, m_stack,
            &QStackedWidget::setCurrentIndex);
    m_nav->setCurrentRow(0);

    // ---- 连接生命周期 ----
    connect(&m_client, &DeviceClient::connected, this, [this] {
        m_connState->setText(tr("已连接，正在握手…"));
        QJsonObject body;
        body[QStringLiteral("client")] = QStringLiteral("LadderApp DeviceManager");
        req(S(proto::Service::Hello), body,
            [this](const QJsonObject& r) { onHello(r); });
    });
    connect(&m_client, &DeviceClient::disconnected, this, [this] {
        m_pollTimer->stop();
        m_connState->setText(tr("未连接"));
        if (m_uiConnected) {
            setConnectedUi(false);
            emit connectionChanged(false, QString());
        } else {
            // 连接尝试期的断开（如对端握手前关闭）：同样恢复连接按钮
            setConnectedUi(false);
        }
        // 地址表属于该 runtime，断开 LA1 后直连通道一并收起
        m_modbus.Disconnect();
        m_opcUa.Disconnect();
    });
    connect(&m_client, &DeviceClient::transportError, this,
            &DeviceManager::onTransportError);

    m_pollTimer = new QTimer(this);
    m_pollTimer->setInterval(1000);
    connect(m_pollTimer, &QTimer::timeout, this, &DeviceManager::pollState);

    // ---- Modbus 主站生命周期（状态在 Modbus 页）----
    connect(&m_modbus, &ModbusClient::connected, this, [this] {
        m_mbState->setText(tr("已连接 %1:%2（单元号 %3）")
                               .arg(m_modbus.Host())
                               .arg(m_modbus.Port())
                               .arg(m_modbus.UnitId()));
        m_mbState->setStyleSheet(
            QStringLiteral("color:#4ec94e;font-weight:bold;"));
        m_mbConnectBtn->setText(tr("断开"));
        m_mbReadBtn->setEnabled(true);    // 读写按钮跟 Modbus 直连状态（非 LA1）
        m_mbWriteBtn->setEnabled(true);
        refreshModbusMapTable();
    });
    connect(&m_modbus, &ModbusClient::disconnected, this, [this] {
        m_mbState->setText(tr("未连接"));
        m_mbState->setStyleSheet(QString());
        m_mbConnectBtn->setText(tr("连接"));
        m_mbReadBtn->setEnabled(false);
        m_mbWriteBtn->setEnabled(false);
    });
    connect(&m_modbus, &ModbusClient::transportError, this,
            [this](const QString& msg) {
                m_mbState->setText(tr("失败：%1").arg(msg));
                m_mbState->setStyleSheet(
                    QStringLiteral("color:#e06c6c;font-weight:bold;"));
            });

    // ---- OPC UA 客户端生命周期（状态在 OPC UA 页）----
    connect(&m_opcUa, &OpcUaClient::connectionResult, this,
            [this](bool ok, const QString& err) {
                if (ok) {
                    m_uaState->setText(tr("已连接 %1").arg(m_opcUa.Endpoint()));
                    m_uaState->setStyleSheet(
                        QStringLiteral("color:#4ec94e;font-weight:bold;"));
                    m_uaConnectBtn->setText(tr("断开"));
                    setUaOpsEnabled(true);
                    refreshOpcUaNodes();
                } else {
                    m_uaState->setText(tr("未连接：%1").arg(err));
                    m_uaState->setStyleSheet(
                        QStringLiteral("color:#e06c6c;font-weight:bold;"));
                    m_uaConnectBtn->setText(tr("连接"));
                    m_uaNodes->setRowCount(0);
                    setUaOpsEnabled(false);
                }
            });
    connect(&m_opcUa, &OpcUaClient::disconnected, this, [this] {
        m_uaState->setText(tr("未连接"));
        m_uaState->setStyleSheet(QString());
        m_uaConnectBtn->setText(tr("连接"));
        setUaOpsEnabled(false);
    });

    setConnectedUi(false);
}

QString DeviceManager::AddressText() const
{
    return m_client.IsConnected() ? m_client.PeerAddress() : QString();
}

// ---- 通用 ----------------------------------------------------------------
void DeviceManager::req(quint16 service, const QJsonObject& body,
                        Handler handler)
{
    m_client.Request(service, body, [handler](const QJsonObject& r) {
        if (handler) handler(r);
    });
}

bool DeviceManager::requireOk(const QString& what, const QJsonObject& reply)
{
    if (reply.value(QStringLiteral("ok")).toBool()) return true;
    const QString code = QString::fromLatin1(
        proto::ErrName(reply.value(QStringLiteral("code")).toInt()));
    QMessageBox::warning(
        this, tr("设备请求失败"),
        tr("%1 失败\n原因：%2（%3）")
            .arg(what, reply.value(QStringLiteral("message")).toString(), code));
    return false;
}

void DeviceManager::registerOp(QPushButton* b)
{
    b->setEnabled(false);
    m_opButtons.push_back(b);
}

void DeviceManager::setConnectedUi(bool up)
{
    m_uiConnected = up;
    for (auto* b : m_opButtons) b->setEnabled(up);
    if (up) {
        m_connectBtn->setText(tr("断开"));
        m_connectBtn->setEnabled(true);
    } else {
        m_connectBtn->setText(tr("连接"));
        m_connectBtn->setEnabled(true);
    }
}

// OPC UA 页的操作控件随连接状态启停（浏览/读/写 + 端点/值输入框不随
// m_opButtons 走，因为断开时端点地址仍要允许修改）
void DeviceManager::setUaOpsEnabled(bool up)
{
    if (m_uaBrowseBtn) m_uaBrowseBtn->setEnabled(up);
    if (m_uaReadBtn)   m_uaReadBtn->setEnabled(up);
    if (m_uaWriteBtn)  m_uaWriteBtn->setEnabled(up);
    if (m_uaValuesBtn) m_uaValuesBtn->setEnabled(up);
}

// ---- 连接 ----------------------------------------------------------------
void DeviceManager::doConnect()
{
    const QString host = m_host->text().trimmed();
    if (host.isEmpty()) {
        QMessageBox::warning(this, tr("连接设备"), tr("请先填写设备地址。"));
        return;
    }
    m_connectBtn->setEnabled(false);
    m_connState->setText(
        tr("连接中… %1:%2").arg(host).arg(m_port->value()));
    m_client.ConnectTo(host, static_cast<quint16>(m_port->value()));
}

void DeviceManager::doDisconnect() { m_client.Disconnect(); }

void DeviceManager::onTransportError(const QString& msg)
{
    m_connState->setText(tr("连接失败：%1").arg(msg));
    if (m_uiConnected) {
        m_pollTimer->stop();
        setConnectedUi(false);
        emit connectionChanged(false, QString());
    } else {
        m_connectBtn->setEnabled(true);
        m_connectBtn->setText(tr("连接"));
    }
}

void DeviceManager::onHello(const QJsonObject& r)
{
    if (!requireOk(tr("握手"), r)) {
        doDisconnect();
        // 握手失败时 m_uiConnected 尚未置位，disconnected 处理器不会走
        // setConnectedUi(false)（DeviceClient 只在曾握手成功时才发
        // disconnected），必须在这里恢复按钮，否则连接永久卡死只能重启。
        // 应答失败 / 4s 超时 / 对端在握手期断开（未决请求经 FailAllPending
        // 转成错误应答）都收敛到这条路径。
        setConnectedUi(false);
        m_connState->setText(tr("未连接"));
        return;
    }
    m_hello = r;
    setConnectedUi(true);
    m_connState->setText(tr("已连接 %1:%2")
                             .arg(m_host->text().trimmed())
                             .arg(m_port->value()));
    emit connectionChanged(true, m_client.PeerAddress());

    // ---- 信息页（设备标识）----
    const QJsonObject dev = r.value(QStringLiteral("device")).toObject();
    const QJsonObject protoObj = r.value(QStringLiteral("protocol")).toObject();
    const QJsonObject srv = r.value(QStringLiteral("server")).toObject();
    SetRows(m_info, {
        {tr("厂商"), dev.value("vendor").toString()},
        {tr("产品"), dev.value("product").toString()},
        {tr("型号"), dev.value("model").toString()},
        {tr("序列号"), dev.value("serial").toString()},
        {tr("硬件"), dev.value("hardware").toString()},
        {tr("固件版本"), dev.value("firmware").toString()},
        {tr("运行时版本"), dev.value("runtime").toString()},
        {tr("协议"), QStringLiteral("%1 v%2")
                         .arg(protoObj.value("name").toString())
                         .arg(protoObj.value("version").toInt())},
        {tr("服务端口"), QString::number(srv.value("port").toInt())},
        {tr("接入地址"), m_client.PeerAddress()},
    });

    // ---- 能力表（协议页）----
    QStringList caps;
    const QJsonArray arr =
        r.value(QStringLiteral("capabilities")).toArray();
    for (const auto& v : arr) caps << v.toString();
    SetRows(m_caps, {
        {tr("传输"), QStringLiteral("TCP/IPv4")},
        {tr("协议"), QStringLiteral("LA1 v%1").arg(proto::kVersion)},
        {tr("最大帧负载"), QStringLiteral("%1 KB").arg(proto::kMaxPayload / 1024)},
        {tr("能力数"), QString::number(caps.size())},
        {tr("能力表"), caps.join(QStringLiteral(", "))},
    });

    // ---- 版本页 ----
    m_verLabel->setText(tr("固件 %1 · 运行时 %2 · 协议 LA1 v%3")
                             .arg(dev.value("firmware").toString(),
                                  dev.value("runtime").toString())
                             .arg(proto::kVersion));

    // ---- 连接后拉一遍只读数据（失败不弹框，静默留空）----
    readSettings(false);
    readTime(false);
    readNet(false);
    refreshApp();
    refreshLog();
    fetchMap();                        // 地址表（Modbus 四区 + OPC UA 节点）
    m_pollTimer->start();
    pollState();
}

// ---- 状态轮询 ------------------------------------------------------------
void DeviceManager::pollState()
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    req(S(proto::Service::GetState), body, [this](const QJsonObject& r) {
        if (r.value(QStringLiteral("ok")).toBool())
            fillState(r);
    });
    refreshVars();
}

void DeviceManager::fillState(const QJsonObject& state)
{
    // GetState 应答：{"ok":true,"state":{...}}；SetState 应答：{"ok":true,"state":"run"}
    const QJsonValue sv = state.value(QStringLiteral("state"));
    const QJsonObject s = sv.isObject() ? sv.toObject() : state;
    StyleState(m_runState, s.value(QStringLiteral("state")).toString());
    m_runInfo->setText(
        tr("周期 %1 μs · POU %2 个 · 工程 %3 · 已运行 %4%5")
            .arg(s.value(QStringLiteral("cycleUs")).toDouble())
            .arg(s.value(QStringLiteral("pouCount")).toInt())
            .arg(s.value(QStringLiteral("project")).toString().isEmpty()
                     ? tr("（未装载）")
                     : s.value(QStringLiteral("project")).toString())
            .arg(UptimeText(static_cast<qint64>(
                s.value(QStringLiteral("uptimeMs")).toDouble())))
            .arg(s.value(QStringLiteral("fake")).toBool()
                     ? tr(" · 模拟模式")
                     : QString()));
}

void DeviceManager::refreshVars()
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    req(S(proto::Service::GetVars), body, [this](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) return;
        const QJsonObject vars =
            r.value(QStringLiteral("vars")).toObject();
        const QString filter = m_varFilter->text().trimmed();
        std::vector<QStringList> rows;
        QStringList names = vars.keys();
        names.sort(Qt::CaseInsensitive);
        for (const QString& n : names) {
            if (!filter.isEmpty() &&
                !n.contains(filter, Qt::CaseInsensitive))
                continue;
            const QJsonValue v = vars.value(n);
            QString text;
            if (v.isDouble()) {
                const double d = v.toDouble();
                // 整数值不显示成 1.2e+06 / 12345.0
                text = (d == std::floor(d) && std::fabs(d) < 1e15)
                           ? QString::number(static_cast<qint64>(d))
                           : QString::number(d);
            } else {
                text = v.toVariant().toString();
            }
            rows.push_back({n, text});
        }
        SetRows(m_vars, rows);
    });
}

// ===========================================================================
// 通信设置
// ===========================================================================
QWidget* DeviceManager::buildCommPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("连接参数"), page);
    auto* form = new QFormLayout(g);
    m_host = new QLineEdit(QStringLiteral("127.0.0.1"), g);
    m_host->setPlaceholderText(tr("设备 IP 或主机名"));
    m_port = new QSpinBox(g);
    m_port->setRange(1, 65535);
    m_port->setValue(proto::kDefaultPort);
    form->addRow(tr("设备地址:"), m_host);
    form->addRow(tr("端口:"), m_port);

    auto* row = new QHBoxLayout;
    m_connectBtn = new QPushButton(tr("连接"), g);
    m_connState = new QLabel(tr("未连接"), g);
    m_connState->setObjectName(QStringLiteral("hintLabel"));
    row->addWidget(m_connectBtn);
    row->addSpacing(12);
    row->addWidget(m_connState, 1);
    form->addRow(row);
    connect(m_connectBtn, &QPushButton::clicked, this, [this] {
        if (m_client.IsConnected()) doDisconnect();
        else doConnect();
    });

    auto* hint = new QLabel(
        tr("传输 TCP/IPv4；协议 LA1 v1（16 字节帧头 + UTF-8 JSON 负载），"
           "服务划分参考 IEC 61131-5（连接管理 / 程序控制 / 数据访问 / 时间 / "
           "网络 / 参数 / 诊断）。"),
        page);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);

    auto* g2 = new QGroupBox(tr("协议与设备能力"), page);
    auto* g2lay = new QVBoxLayout(g2);
    m_caps = MakeTable({tr("项"), tr("值")}, g2);
    g2lay->addWidget(m_caps);

    lay->addWidget(g);
    lay->addWidget(hint);
    lay->addWidget(g2, 1);
    return page;
}

// ===========================================================================
// 应用
// ===========================================================================
QWidget* DeviceManager::buildAppPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("装载的工程"), page);
    auto* form = new QFormLayout(g);
    m_appName = new QLabel(tr("（未连接）"), g);
    m_appPath = new QLabel(tr("—"), g);
    m_appPath->setTextInteractionFlags(Qt::TextSelectableByMouse);
    form->addRow(tr("工程:"), m_appName);
    form->addRow(tr("路径:"), m_appPath);

    auto* refresh = new QPushButton(tr("刷新"), g);
    registerOp(refresh);
    connect(refresh, &QPushButton::clicked, this, &DeviceManager::refreshApp);

    auto* gPou = new QGroupBox(tr("POU 列表"), page);
    auto* pl = new QVBoxLayout(gPou);
    m_pous = MakeTable({tr("名称"), tr("类型"), tr("语言")}, gPou);
    pl->addWidget(m_pous);

    lay->addWidget(g);
    lay->addWidget(refresh, 0, Qt::AlignLeft);
    lay->addWidget(gPou, 1);
    return page;
}

void DeviceManager::refreshApp()
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    req(S(proto::Service::GetApp), body, [this](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            m_appName->setText(r.value(QStringLiteral("message")).toString());
            m_appPath->setText(QStringLiteral("—"));
            SetRows(m_pous, {});
            return;
        }
        m_appName->setText(r.value(QStringLiteral("name")).toString());
        m_appPath->setText(r.value(QStringLiteral("path")).toString());
        std::vector<QStringList> rows;
        const QJsonArray pous = r.value(QStringLiteral("pous")).toArray();
        for (const auto& v : pous) {
            const QJsonObject p = v.toObject();
            rows.push_back({p.value("name").toString(),
                            p.value("kind").toString().toUpper(),
                            p.value("language").toString().toUpper()});
        }
        SetRows(m_pous, rows);

        // PLC设置页：任务配置 + 执行顺序（同一份 GetApp 应答）
        std::vector<QStringList> taskRows;
        const QJsonArray tasks = r.value(QStringLiteral("tasks")).toArray();
        for (const auto& v : tasks) {
            const QJsonObject t = v.toObject();
            QStringList pous2;
            for (const auto& p : t.value("pous").toArray())
                pous2 << p.toString();
            taskRows.push_back(
                {t.value("name").toString(),
                 t.value("intervalUs").toDouble() > 0
                     ? QString::number(
                           static_cast<qint64>(t.value("intervalUs").toDouble()))
                     : tr("跟随周期"),
                 QString::number(t.value("priority").toInt()),
                 pous2.join(QStringLiteral(", "))});
        }
        SetRows(m_tasks, taskRows);
        QStringList order;
        for (const auto& v : r.value(QStringLiteral("programOrder")).toArray())
            order << v.toString();
        m_order->setPlainText(order.join(QStringLiteral("\n")));
    });
}

// ===========================================================================
// 备份和恢复
// ===========================================================================
QWidget* DeviceManager::buildBackupPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("设备设置备份"), page);
    auto* gl = new QVBoxLayout(g);
    auto* hint = new QLabel(
        tr("导出/恢复\"系统设置\"页的设备参数（错误运行模式、掉电保存、时区），"
           "以 JSON 文件保存，便于换机或批量部署。"),
        g);
    hint->setWordWrap(true);
    hint->setObjectName(QStringLiteral("hintLabel"));
    gl->addWidget(hint);

    auto* btns = new QHBoxLayout;
    auto* exportBtn = new QPushButton(tr("导出设备设置…"), g);
    auto* importBtn = new QPushButton(tr("从文件恢复…"), g);
    registerOp(exportBtn);
    registerOp(importBtn);
    btns->addWidget(exportBtn);
    btns->addWidget(importBtn);
    btns->addStretch();
    gl->addLayout(btns);

    m_backupPath = new QLabel(tr("尚未导出/恢复"), g);
    m_backupPath->setObjectName(QStringLiteral("hintLabel"));
    m_backupPath->setTextInteractionFlags(Qt::TextSelectableByMouse);
    gl->addWidget(m_backupPath);
    gl->addStretch();

    connect(exportBtn, &QPushButton::clicked, this, [this] {
        QJsonObject body;
        req(S(proto::Service::GetSettings), body, [this](const QJsonObject& r) {
            if (!requireOk(tr("读取设备设置"), r)) return;
            const QString path = QFileDialog::getSaveFileName(
                this, tr("导出设备设置"),
                QStringLiteral("device_settings.json"),
                tr("设备设置 (*.json)"));
            if (path.isEmpty()) return;
            QFile f(path);
            if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                QMessageBox::warning(this, tr("导出失败"),
                                     tr("无法写入文件：%1").arg(path));
                return;
            }
            f.write(QJsonDocument(r.value("settings").toObject()).toJson(
                QJsonDocument::Indented));
            m_backupPath->setText(
                tr("已导出：%1").arg(QFileInfo(path).fileName()));
        });
    });

    connect(importBtn, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("从文件恢复设备设置"), QString(),
            tr("设备设置 (*.json)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QMessageBox::warning(this, tr("恢复失败"),
                                 tr("无法读取文件：%1").arg(path));
            return;
        }
        const QJsonDocument d = QJsonDocument::fromJson(f.readAll());
        if (!d.isObject()) {
            QMessageBox::warning(this, tr("恢复失败"),
                                 tr("文件不是合法的 JSON 对象：%1").arg(path));
            return;
        }
        QJsonObject body;
        body[QStringLiteral("settings")] = d.object();
        req(S(proto::Service::SetSettings), body, [this, path](const QJsonObject& r) {
            if (!requireOk(tr("恢复设备设置"), r)) return;
            m_settings = r.value(QStringLiteral("settings")).toObject();
            readSettings(true);
            m_backupPath->setText(
                tr("已从 %1 恢复并写入设备").arg(QFileInfo(path).fileName()));
        });
    });

    lay->addWidget(g);
    return page;
}

// ===========================================================================
// PLC设置（任务配置 + 执行顺序）
// ===========================================================================
QWidget* DeviceManager::buildPlcPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("任务配置"), page);
    auto* gl = new QVBoxLayout(g);
    m_tasks = MakeTable(
        {tr("任务"), tr("周期 (μs)"), tr("优先级"), tr("POU")}, g);
    gl->addWidget(m_tasks);

    auto* g2 = new QGroupBox(tr("程序执行顺序"), page);
    auto* g2l = new QVBoxLayout(g2);
    m_order = new QPlainTextEdit(g2);
    m_order->setReadOnly(true);
    m_order->setMaximumHeight(150);
    g2l->addWidget(m_order);

    auto* refresh = new QPushButton(tr("刷新"), page);
    registerOp(refresh);
    connect(refresh, &QPushButton::clicked, this,
            &DeviceManager::refreshApp);   // GetApp 同时给任务与执行顺序

    lay->addWidget(g);
    lay->addWidget(g2);
    lay->addWidget(refresh, 0, Qt::AlignLeft);
    return page;
}

// ===========================================================================
// 日志
// ===========================================================================
QWidget* DeviceManager::buildLogPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("runtime 运行日志"), page);
    auto* gl = new QVBoxLayout(g);
    m_log = new QPlainTextEdit(g);
    m_log->setReadOnly(true);
    m_log->setMaximumBlockCount(2000);
    QFont mono = QFontDatabase::systemFont(QFontDatabase::FixedFont);
    m_log->setFont(mono);
    gl->addWidget(m_log);

    auto* btns = new QHBoxLayout;
    auto* refresh = new QPushButton(tr("刷新"), g);
    auto* clear = new QPushButton(tr("清空显示"), g);
    registerOp(refresh);
    btns->addWidget(refresh);
    btns->addWidget(clear);
    btns->addStretch();
    gl->addLayout(btns);

    connect(refresh, &QPushButton::clicked, this,
            &DeviceManager::refreshLog);
    connect(clear, &QPushButton::clicked, m_log, &QPlainTextEdit::clear);

    lay->addWidget(g);
    return page;
}

void DeviceManager::refreshLog()
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    body[QStringLiteral("max")] = 300;
    req(S(proto::Service::GetLog), body, [this](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) return;
        const QJsonArray entries =
            r.value(QStringLiteral("entries")).toArray();
        QStringList lines;
        for (const auto& v : entries) lines << v.toString();
        m_log->setPlainText(lines.join(QLatin1Char('\n')));
    });
}

// ===========================================================================
// 系统设置（错误运行模式 / 掉电保存 / 网络 / 时间）
// ===========================================================================
QWidget* DeviceManager::buildSystemPage()
{
    auto* page = new QWidget(this);
    auto* scroll = new QScrollArea(page);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* inner = new QWidget;
    auto* lay = new QVBoxLayout(inner);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    // ---- 错误时的运行模式 + 掉电保存 ----
    auto* gErr = new QGroupBox(tr("错误时的运行模式"), inner);
    auto* grid = new QGridLayout(gErr);
    m_errConfig = new QCheckBox(tr("组态错误时停机"), gErr);
    m_errSystem = new QCheckBox(tr("系统错误时停机"), gErr);
    m_errFlash = new QCheckBox(tr("Flash 错误时停机"), gErr);
    m_errSd = new QCheckBox(tr("SD 卡错误时停机"), gErr);
    grid->addWidget(m_errConfig, 0, 0);
    grid->addWidget(m_errSystem, 0, 1);
    grid->addWidget(m_errFlash, 1, 0);
    grid->addWidget(m_errSd, 1, 1);

    auto* gSave = new QGroupBox(tr("掉电保存"), inner);
    auto* saveLay = new QHBoxLayout(gSave);
    m_powerSave = new QComboBox(gSave);
    m_powerSave->addItems({tr("RAM"), tr("Flash"), tr("SD 卡")});
    m_powerSave->setItemData(0, QStringLiteral("RAM"));
    m_powerSave->setItemData(1, QStringLiteral("Flash"));
    m_powerSave->setItemData(2, QStringLiteral("SD"));
    saveLay->addWidget(new QLabel(tr("保存位置:"), gSave));
    saveLay->addWidget(m_powerSave);
    saveLay->addStretch();

    auto* setBtns = new QHBoxLayout;
    auto* setRead = new QPushButton(tr("读取设置"), inner);
    auto* setWrite = new QPushButton(tr("写入设置"), inner);
    registerOp(setRead);
    registerOp(setWrite);
    setBtns->addWidget(setRead);
    setBtns->addWidget(setWrite);
    setBtns->addStretch();

    // ---- 网络 ----
    auto* gNet = new QGroupBox(tr("网络"), inner);
    auto* netLay = new QVBoxLayout(gNet);
    auto* netTop = new QHBoxLayout;
    m_adapter = new QComboBox(gNet);
    m_adapter->setMinimumWidth(320);
    netTop->addWidget(new QLabel(tr("网口:"), gNet));
    netTop->addWidget(m_adapter, 1);
    netTop->addStretch();
    netLay->addLayout(netTop);

    auto* ipMode = new QHBoxLayout;
    m_manualIp = new QRadioButton(tr("手动分配 IP"), gNet);
    m_dhcp = new QRadioButton(tr("自动获取 IP（需要 DHCP 服务器）"), gNet);
    m_manualIp->setChecked(true);
    ipMode->addWidget(m_manualIp);
    ipMode->addWidget(m_dhcp);
    ipMode->addStretch();
    netLay->addLayout(ipMode);

    auto* ipForm = new QGridLayout;
    ipForm->addWidget(new QLabel(tr("IP 地址:"), gNet), 0, 0);
    ipForm->addWidget(MakeIpRow(gNet, m_ip), 0, 1);
    ipForm->addWidget(new QLabel(tr("子网掩码:"), gNet), 1, 0);
    ipForm->addWidget(MakeIpRow(gNet, m_mask), 1, 1);
    ipForm->addWidget(new QLabel(tr("网关:"), gNet), 2, 0);
    ipForm->addWidget(MakeIpRow(gNet, m_gw), 2, 1);
    ipForm->setColumnStretch(1, 1);
    netLay->addLayout(ipForm);

    auto* netBtns = new QHBoxLayout;
    auto* netRead = new QPushButton(tr("读取"), gNet);
    auto* netWrite = new QPushButton(tr("写入"), gNet);
    auto* identify = new QPushButton(tr("识别设备"), gNet);
    registerOp(netRead);
    registerOp(netWrite);
    registerOp(identify);
    netBtns->addWidget(netRead);
    netBtns->addWidget(netWrite);
    netBtns->addWidget(identify);
    netBtns->addStretch();
    netLay->addLayout(netBtns);

    // ---- 时间配置 ----
    auto* gTime = new QGroupBox(tr("时间配置"), inner);
    auto* timeLay = new QVBoxLayout(gTime);

    auto* t1 = new QHBoxLayout;
    t1->addWidget(new QLabel(tr("PLC 时间:"), gTime));
    m_plcTime = new QLineEdit(gTime);
    m_plcTime->setReadOnly(true);
    auto* timeRead = new QPushButton(tr("读取"), gTime);
    registerOp(timeRead);
    t1->addWidget(m_plcTime, 1);
    t1->addWidget(timeRead);
    timeLay->addLayout(t1);

    auto* gSet = new QGroupBox(tr("设置时间"), gTime);
    auto* setLay = new QGridLayout(gSet);
    m_date = new QDateEdit(QDate::currentDate(), gSet);
    m_date->setCalendarPopup(true);
    m_date->setDisplayFormat(QStringLiteral("yyyy/MM/dd"));
    m_time = new QTimeEdit(QTime::currentTime(), gSet);
    m_time->setDisplayFormat(QStringLiteral("HH:mm:ss"));
    auto* timeSet = new QPushButton(tr("设置"), gSet);
    auto* timePc = new QPushButton(tr("用 PC 当前时间设置 PLC"), gSet);
    registerOp(timeSet);
    registerOp(timePc);
    setLay->addWidget(new QLabel(tr("日期:"), gSet), 0, 0);
    setLay->addWidget(m_date, 0, 1);
    setLay->addWidget(timeSet, 0, 2);
    setLay->addWidget(new QLabel(tr("时间:"), gSet), 1, 0);
    setLay->addWidget(m_time, 1, 1);
    setLay->addWidget(timePc, 1, 2);
    setLay->setColumnStretch(1, 1);
    timeLay->addWidget(gSet);

    auto* tzLay = new QGridLayout;
    m_tz = new QComboBox(gTime);
    struct { const char* label; const char* id; } kZones[] = {
        {"(UTC+08:00) 北京，重庆，香港", "UTC+08:00"},
        {"(UTC+09:00) 东京，首尔", "UTC+09:00"},
        {"(UTC+00:00) 协调世界时", "UTC+00:00"},
        {"(UTC+01:00) 柏林，巴黎，罗马", "UTC+01:00"},
        {"(UTC-05:00) 纽约，多伦多", "UTC-05:00"},
        {"(UTC-08:00) 洛杉矶，温哥华", "UTC-08:00"},
    };
    for (const auto& z : kZones)
        m_tz->addItem(QString::fromUtf8(z.label), QString::fromLatin1(z.id));
    auto* tzWrite = new QPushButton(tr("写入"), gTime);
    auto* tzRead = new QPushButton(tr("读取"), gTime);
    registerOp(tzWrite);
    registerOp(tzRead);
    m_pcTime = new QLabel(QStringLiteral("—"), gTime);
    m_plcTz = new QLabel(QStringLiteral("—"), gTime);

    tzLay->addWidget(new QLabel(tr("时区:"), gTime), 0, 0);
    tzLay->addWidget(m_tz, 0, 1);
    tzLay->addWidget(tzWrite, 0, 2);
    tzLay->addWidget(new QLabel(tr("当前日期和时间:"), gTime), 1, 0);
    tzLay->addWidget(m_pcTime, 1, 1, 1, 2);
    tzLay->addWidget(new QLabel(tr("PLC 时区:"), gTime), 2, 0);
    tzLay->addWidget(m_plcTz, 2, 1);
    tzLay->addWidget(tzRead, 2, 2);
    tzLay->setColumnStretch(1, 1);
    timeLay->addLayout(tzLay);

    m_sysHint = new QLabel(inner);
    m_sysHint->setObjectName(QStringLiteral("hintLabel"));
    m_sysHint->setWordWrap(true);

    lay->addWidget(gErr);
    lay->addWidget(gSave);
    lay->addLayout(setBtns);
    lay->addWidget(gNet);
    lay->addWidget(gTime);
    lay->addWidget(m_sysHint);
    lay->addStretch();
    scroll->setWidget(inner);

    auto* outer = new QVBoxLayout(page);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->addWidget(scroll);

    // ---- 交互 ----
    connect(setRead, &QPushButton::clicked, this, [this] { readSettings(true); });
    connect(setWrite, &QPushButton::clicked, this, &DeviceManager::writeSettings);
    connect(netRead, &QPushButton::clicked, this, [this] { readNet(true); });
    connect(netWrite, &QPushButton::clicked, this, &DeviceManager::writeNet);
    connect(identify, &QPushButton::clicked, this,
            &DeviceManager::identifyDevice);
    connect(timeRead, &QPushButton::clicked, this,
            [this] { readTime(true); });
    connect(timeSet, &QPushButton::clicked, this, [this] { setTime(false); });
    connect(timePc, &QPushButton::clicked, this, [this] { setTime(true); });
    connect(tzWrite, &QPushButton::clicked, this, [this] {
        QJsonObject s = m_settings;
        s[QStringLiteral("timeZone")] = m_tz->currentData().toString();
        QJsonObject body;
        body[QStringLiteral("settings")] = s;
        req(S(proto::Service::SetSettings), body, [this](const QJsonObject& r) {
            if (!requireOk(tr("写入时区"), r)) return;
            m_settings = r.value(QStringLiteral("settings")).toObject();
            m_sysHint->setText(tr("时区已写入设备设置"));
        });
    });
    connect(tzRead, &QPushButton::clicked, this,
            [this] { readTime(true); });
    connect(m_dhcp, &QRadioButton::toggled, this, [this](bool dhcp) {
        const bool on = !dhcp;
        for (auto* s : m_ip) s->setEnabled(on);
        for (auto* s : m_mask) s->setEnabled(on);
        for (auto* s : m_gw) s->setEnabled(on);
    });
    connect(m_adapter, &QComboBox::currentIndexChanged, this,
            [this](int idx) { applyAdapter(idx); });

    return page;
}

// ---- 系统设置：读写 ------------------------------------------------------
void DeviceManager::readSettings(bool warn)
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    req(S(proto::Service::GetSettings), body, [this, warn](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            if (warn) requireOk(tr("读取设置"), r);
            return;
        }
        m_settings = r.value(QStringLiteral("settings")).toObject();
        m_errConfig->setChecked(m_settings.value("stopOnConfigError").toBool());
        m_errSystem->setChecked(m_settings.value("stopOnSystemError").toBool());
        m_errFlash->setChecked(m_settings.value("stopOnFlashError").toBool());
        m_errSd->setChecked(m_settings.value("stopOnSdError").toBool());
        const QString save = m_settings.value("powerFailSave").toString();
        const int idx = m_powerSave->findData(save);
        m_powerSave->setCurrentIndex(idx >= 0 ? idx : 0);
        const QString tz = m_settings.value("timeZone").toString();
        const int tzIdx = m_tz->findData(tz);
        if (tzIdx >= 0) m_tz->setCurrentIndex(tzIdx);
        if (warn) m_sysHint->setText(tr("设置已读取"));
    });
}

void DeviceManager::writeSettings()
{
    QJsonObject s = m_settings;
    s[QStringLiteral("stopOnConfigError")] = m_errConfig->isChecked();
    s[QStringLiteral("stopOnSystemError")] = m_errSystem->isChecked();
    s[QStringLiteral("stopOnFlashError")] = m_errFlash->isChecked();
    s[QStringLiteral("stopOnSdError")] = m_errSd->isChecked();
    s[QStringLiteral("powerFailSave")] = m_powerSave->currentData().toString();
    QJsonObject body;
    body[QStringLiteral("settings")] = s;
    req(S(proto::Service::SetSettings), body, [this](const QJsonObject& r) {
        if (!requireOk(tr("写入设置"), r)) return;
        m_settings = r.value(QStringLiteral("settings")).toObject();
        m_sysHint->setText(
            tr("设置已写入设备并保存到 %1")
                .arg(r.value(QStringLiteral("path")).toString()));
    });
}

void DeviceManager::readNet(bool warn)
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    req(S(proto::Service::GetNet), body, [this, warn](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            if (warn) requireOk(tr("读取网络"), r);
            return;
        }
        const QJsonArray adps = r.value(QStringLiteral("adapters")).toArray();
        const QString prev = m_adapter->currentData().toString();
        m_adapter->clear();
        for (const auto& v : adps) {
            const QJsonObject a = v.toObject();
            const QString title = QStringLiteral("%1  %2  [%3]")
                                      .arg(a.value("name").toString(),
                                           a.value("ip").toString(),
                                           a.value("dhcp").toBool()
                                               ? tr("DHCP").toUpper()
                                               : tr("静态"));
            m_adapter->addItem(title, QString::number(a.value("index").toInt()));
            m_adapter->setItemData(m_adapter->count() - 1, a, Qt::UserRole + 1);
        }
        int sel = m_adapter->findData(prev);
        m_adapter->setCurrentIndex(sel >= 0 ? sel : 0);
        applyAdapter(m_adapter->currentIndex());
        if (warn)
            m_sysHint->setText(tr("网络配置已读取（%1 个网口）")
                                   .arg(adps.size()));
    });
}

// 把选中网口的地址填进 IP 输入行
void DeviceManager::applyAdapter(int idx)
{
    if (idx < 0) return;
    const QJsonObject a =
        m_adapter->itemData(idx, Qt::UserRole + 1).toJsonObject();
    if (a.isEmpty()) return;
    setIpRow(m_ip, a.value("ip").toString());
    setIpRow(m_mask, a.value("mask").toString());
    setIpRow(m_gw, a.value("gateway").toString());
    if (a.value("dhcp").toBool()) m_dhcp->setChecked(true);
    else m_manualIp->setChecked(true);
}

void DeviceManager::writeNet()
{
    const int idx = m_adapter->currentIndex();
    if (idx < 0) {
        QMessageBox::warning(this, tr("写入网络"), tr("没有可写的网口。"));
        return;
    }
    QJsonObject body;
    body[QStringLiteral("index")] = m_adapter->itemData(idx).toInt();
    if (m_dhcp->isChecked()) {
        body[QStringLiteral("dhcp")] = true;
    } else {
        body[QStringLiteral("dhcp")] = false;
        body[QStringLiteral("ip")] = ipRowText(m_ip);
        body[QStringLiteral("mask")] = ipRowText(m_mask);
        body[QStringLiteral("gateway")] = ipRowText(m_gw);
    }
    req(S(proto::Service::SetNet), body, [this](const QJsonObject& r) {
        if (!requireOk(tr("写入网络"), r)) return;
        m_sysHint->setText(tr("网络配置已写入设备（可能需要重启网卡生效）"));
        readNet(false);
    });
}

void DeviceManager::identifyDevice()
{
    QJsonObject body;
    req(S(proto::Service::Identify), body, [this](const QJsonObject& r) {
        if (!requireOk(tr("识别设备"), r)) return;
        m_sysHint->setText(
            tr("已识别：%1 — %2")
                .arg(r.value(QStringLiteral("serial")).toString(),
                     r.value(QStringLiteral("message")).toString()));
    });
}

void DeviceManager::readTime(bool warn)
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    req(S(proto::Service::GetTime), body, [this, warn](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            if (warn) requireOk(tr("读取时间"), r);
            return;
        }
        const QString t = r.value(QStringLiteral("dateTime")).toString();
        m_plcTime->setText(t);
        m_plcTz->setText(r.value(QStringLiteral("timeZone")).toString());
        m_pcTime->setText(
            QDateTime::currentDateTime().toString(QStringLiteral("yyyy-MM-dd hh:mm:ss")));
        if (warn) m_sysHint->setText(tr("时间已读取"));
    });
}

void DeviceManager::setTime(bool usePcNow)
{
    const QString text =
        usePcNow
            ? QDateTime::currentDateTime().toString(Qt::ISODate)
            : QStringLiteral("%1T%2")
                  .arg(m_date->date().toString(Qt::ISODate),
                       m_time->time().toString(QStringLiteral("HH:mm:ss")));
    QJsonObject body;
    body[QStringLiteral("dateTime")] = text;
    req(S(proto::Service::SetTime), body, [this](const QJsonObject& r) {
        if (!requireOk(tr("设置时间"), r)) return;
        m_plcTime->setText(r.value(QStringLiteral("dateTime")).toString());
        m_sysHint->setText(tr("PLC 时间已设置"));
    });
}

// ===========================================================================
// 升级
// ===========================================================================
QWidget* DeviceManager::buildUpgradePage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("版本信息"), page);
    auto* gl = new QVBoxLayout(g);
    m_verLabel = new QLabel(tr("（未连接）"), g);
    gl->addWidget(m_verLabel);

    auto* check = new QPushButton(tr("检查更新"), g);
    registerOp(check);
    connect(check, &QPushButton::clicked, this, [this] {
        const QJsonArray caps =
            m_hello.value(QStringLiteral("capabilities")).toArray();
        for (const auto& v : caps)
            if (v.toString() == QLatin1String("Upgrade")) {
                QMessageBox::information(this, tr("检查更新"),
                                         tr("设备支持升级服务，请在 runtime 侧接入。"));
                return;
            }
        QMessageBox::information(
            this, tr("检查更新"),
            tr("当前 runtime 的 LA1 能力表不含 Upgrade 服务，"
               "本版本不支持在线升级（请用离线方式更新 runtime）。"));
    });

    auto* hint = new QLabel(
        tr("固件/运行时版本由握手（Hello）报文返回；升级通道未在协议中定义。"),
        page);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);

    lay->addWidget(g);
    lay->addWidget(check, 0, Qt::AlignLeft);
    lay->addWidget(hint);
    lay->addStretch();
    return page;
}

// ===========================================================================
// 状态
// ===========================================================================
QWidget* DeviceManager::buildStatusPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("运行状态"), page);
    auto* gl = new QVBoxLayout(g);
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("状态:"), g));
    m_runState = new QLabel(tr("—"), g);
    StyleState(m_runState, QString());
    top->addWidget(m_runState);
    top->addSpacing(16);
    m_runBtn = new QPushButton(tr("运行"), g);
    m_pauseBtn = new QPushButton(tr("暂停"), g);
    m_stopBtn = new QPushButton(tr("停止"), g);
    registerOp(m_runBtn);
    registerOp(m_pauseBtn);
    registerOp(m_stopBtn);
    top->addWidget(m_runBtn);
    top->addWidget(m_pauseBtn);
    top->addWidget(m_stopBtn);
    top->addStretch();
    gl->addLayout(top);
    m_runInfo = new QLabel(tr("—"), g);
    m_runInfo->setObjectName(QStringLiteral("hintLabel"));
    gl->addWidget(m_runInfo);

    auto sendState = [this](const char* s) {
        QJsonObject body;
        body[QStringLiteral("state")] = QString::fromLatin1(s);
        req(S(proto::Service::SetState), body, [this](const QJsonObject& r) {
            if (!requireOk(tr("切换运行状态"), r)) return;
            fillState(r);  // SetState 应答只带 state，先给即时反馈
            pollState();
        });
    };
    connect(m_runBtn, &QPushButton::clicked, this,
            [sendState] { sendState("run"); });
    connect(m_pauseBtn, &QPushButton::clicked, this,
            [sendState] { sendState("pause"); });
    connect(m_stopBtn, &QPushButton::clicked, this,
            [sendState] { sendState("stop"); });

    auto* gv = new QGroupBox(tr("变量快照"), page);
    auto* glv = new QVBoxLayout(gv);
    auto* filterRow = new QHBoxLayout;
    filterRow->addWidget(new QLabel(tr("过滤:"), gv));
    m_varFilter = new QLineEdit(gv);
    m_varFilter->setPlaceholderText(tr("按名称过滤变量（留空 = 全部）"));
    m_varFilter->setClearButtonEnabled(true);
    connect(m_varFilter, &QLineEdit::textChanged, this,
            [this] { refreshVars(); });
    filterRow->addWidget(m_varFilter, 1);
    glv->addLayout(filterRow);
    m_vars = MakeTable({tr("变量"), tr("值")}, gv);
    glv->addWidget(m_vars);

    lay->addWidget(g);
    lay->addWidget(gv, 1);
    return page;
}

// ===========================================================================
// 信息
// ===========================================================================
QWidget* DeviceManager::buildInfoPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("设备信息"), page);
    auto* gl = new QVBoxLayout(g);
    m_info = MakeTable({tr("项"), tr("值")}, g);
    gl->addWidget(m_info);

    auto* refresh = new QPushButton(tr("重新握手"), g);
    registerOp(refresh);
    connect(refresh, &QPushButton::clicked, this, [this] {
        QJsonObject body;
        body[QStringLiteral("client")] = QStringLiteral("LadderApp DeviceManager");
        req(S(proto::Service::Hello), body,
            [this](const QJsonObject& r) { onHello(r); });
    });

    lay->addWidget(g, 1);
    lay->addWidget(refresh, 0, Qt::AlignLeft);
    return page;
}

// ===========================================================================
// 占位页
// ===========================================================================
QWidget* DeviceManager::buildPlaceholderPage(const QString& title,
                                             const QString& why)
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(12, 12, 12, 12);
    lay->setSpacing(8);

    auto* head = new QLabel(title, page);
    QFont f = head->font();
    f.setPointSize(f.pointSize() + 4);
    f.setBold(true);
    head->setFont(f);

    auto* body = new QLabel(why, page);
    body->setWordWrap(true);
    auto* note = new QLabel(
        tr("该分组暂未实现：LA1 协议能力表中没有对应服务码。"
           "可在\"通信设置\"页查看本 runtime 实际提供的能力。"),
        page);
    note->setObjectName(QStringLiteral("hintLabel"));
    note->setWordWrap(true);

    lay->addWidget(head);
    lay->addWidget(body);
    lay->addWidget(note);
    lay->addStretch();
    return page;
}

// ===========================================================================
// Modbus TCP 直连页 / OPC UA 直连页
// ===========================================================================
namespace {

// 地址表/节点表的列下标（表结构由这两个常量固定）
constexpr int kMbRegion = 0;
constexpr int kMbAddr = 1;
constexpr int kMbCount = 2;
constexpr int kMbName = 3;
constexpr int kMbType = 4;
constexpr int kMbRo = 5;
constexpr int kUaGroup = 0;
constexpr int kUaName = 1;
constexpr int kUaNodeId = 2;
constexpr int kUaType = 3;
constexpr int kUaPerm = 4;
constexpr int kUaValue = 5;

// 四个地址区的区名与 GetMap JSON 键（顺序即表内顺序）
const struct { const char* jsonKey; } kRegions[] = {
    {"coils"}, {"inputs"}, {"holding"}, {"inputRegs"},
};

// 两个寄存器低字在前拼成 32 位
quint32 Pair32(const QVector<quint16>& r, int i = 0)
{
    return quint32(r[i]) | (quint32(r[i + 1]) << 16);
}

// 寄存器区的值 -> 显示文本：REAL 按 IEEE754 单精度，u32/DINT/整型按 32 位
// 低字在前，单寄存器按 u16（类型说明来自地址表，与服务端同源）
QString RegsValueText(const QVector<quint16>& regs, const QString& type)
{
    if (regs.isEmpty()) return QStringLiteral("—");
    if (type == QLatin1String("REAL") || type == QLatin1String("LREAL")) {
        if (regs.size() < 2) return QStringLiteral("—");
        const quint32 bits = Pair32(regs);
        float f = 0.0f;
        std::memcpy(&f, &bits, sizeof(f));
        return QString::number(double(f), 'g', 9);
    }
    if (regs.size() < 2) return QString::number(regs[0]);
    const quint32 bits = Pair32(regs);
    if (type.startsWith(QLatin1String("u32"))) return QString::number(bits);
    return QString::number(qint32(bits));
}

// 位区值 -> 显示文本（0/1 串）
QString BitsValueText(const QVector<bool>& bits)
{
    QString s;
    for (bool b : bits) s.append(b ? QLatin1Char('1') : QLatin1Char('0'));
    return s;
}

// 写入文本 -> 保持寄存器（低字在前）
bool ParseHoldingRegs(const QString& text, const QString& type,
                      QVector<quint16>& out)
{
    bool ok = false;
    quint32 bits = 0;
    if (type == QLatin1String("REAL") || type == QLatin1String("LREAL")) {
        const double d = text.trimmed().toDouble(&ok);
        if (!ok) return false;
        const float f = static_cast<float>(d);
        std::memcpy(&bits, &f, sizeof(f));
    } else {
        const qlonglong v = text.trimmed().toLongLong(&ok);
        if (!ok) return false;
        bits = quint32(qint32(v));
    }
    out.clear();
    out.append(static_cast<quint16>(bits & 0xFFFFu));
    out.append(static_cast<quint16>(bits >> 16));
    return true;
}

// 写入文本 -> 线圈状态
bool ParseCoil(const QString& text, bool& on)
{
    const QString t = text.trimmed().toLower();
    if (t == QLatin1String("1") || t == QLatin1String("true") ||
        t == QLatin1String("on")) {
        on = true;
        return true;
    }
    if (t == QLatin1String("0") || t == QLatin1String("false") ||
        t == QLatin1String("off")) {
        on = false;
        return true;
    }
    return false;
}

// OPC UA 值显示
QString FormatUaValue(const QVariant& v)
{
    if (!v.isValid()) return QStringLiteral("—");
    if (v.typeId() == QMetaType::Bool) return v.toBool() ? QStringLiteral("true")
                                                          : QStringLiteral("false");
    if (v.typeId() == QMetaType::QString) return v.toString();
    if (v.typeId() == QMetaType::Double || v.typeId() == QMetaType::Float)
        return QString::number(v.toDouble(), 'g', 9);
    if (v.canConvert<qlonglong>()) return QString::number(v.toLongLong());
    return v.toString();
}

// 写入文本 -> OPC UA 值（type 为空时按文本形态推断）
QVariant ParseUaValue(const QString& text, const QString& type)
{
    const QString t = text.trimmed();
    if (type == QLatin1String("BOOL")) {
        bool on = false;
        return ParseCoil(t, on) ? QVariant(on) : QVariant();
    }
    if (type == QLatin1String("REAL") || type == QLatin1String("LREAL")) {
        bool ok = false;
        const double d = t.toDouble(&ok);
        return ok ? QVariant(d) : QVariant();
    }
    if (type.startsWith(QLatin1String("STRING")) || type == QLatin1String("CHAR"))
        return QVariant(text);  // 字符串允许为空

    // 未知类型：按 true/false -> 整数 -> 小数 -> 字符串的顺序推断
    if (type.isEmpty()) {
        bool on = false;
        if (ParseCoil(t, on) && (t.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0 ||
                                 t.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0))
            return QVariant(on);
        bool ok = false;
        const qlonglong i = t.toLongLong(&ok);
        if (ok) return QVariant(i);
        const double d = t.toDouble(&ok);
        if (ok) return QVariant(d);
        return QVariant(text);
    }
    bool ok = false;
    const qlonglong v = t.toLongLong(&ok);
    return ok ? QVariant(v) : QVariant();
}

} // namespace

// ---- GetMap：地址表与端点 -------------------------------------------------
void DeviceManager::fetchMap()
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    req(S(proto::Service::GetMap), body,
        [this](const QJsonObject& r) { onGetMap(r); });
}

void DeviceManager::onGetMap(const QJsonObject& r)
{
    if (!r.value(QStringLiteral("ok")).toBool()) return; // 老 runtime：静默留空

    m_mbMapJson = r.value(QStringLiteral("modbus")).toObject();
    m_uaMapJson = r.value(QStringLiteral("opcua")).toObject();

    // Modbus：端口（服务没开时为 0，保留用户当前选择）
    const int mbPort = m_mbMapJson.value(QStringLiteral("port")).toInt();
    if (mbPort > 0) m_mbPort->setValue(mbPort);
    m_mbTarget->setText(m_host->text().trimmed());
    refreshModbusMapTable();

    // OPC UA：根节点 + 端点（服务没启用时 endpoint 为空 -> 按 host:4840 兜底）
    m_uaRoot = m_uaMapJson.value(QStringLiteral("rootNodeId")).toString();
    const int uaPort = m_uaMapJson.value(QStringLiteral("port")).toInt();
    QString ep = m_uaMapJson.value(QStringLiteral("endpoint")).toString();
    if (ep.isEmpty())
        ep = QStringLiteral("opc.tcp://%1:%2")
                 .arg(m_host->text().trimmed())
                 .arg(uaPort > 0 ? uaPort : 4840);
    if (!m_opcUa.IsConnected()) m_uaUrl->setText(ep);

    if (m_uaMapJson.value(QStringLiteral("enabled")).toBool()) {
        m_uaResult->setText(
            tr("服务端命名空间 ns=%1 · 节点 %2 个 · 安全策略 None（匿名）")
                .arg(m_uaMapJson.value(QStringLiteral("namespaceIndex")).toInt())
                .arg(m_uaMapJson.value(QStringLiteral("nodes")).toArray().size()));
    } else {
        m_uaRoot.clear();
        m_uaResult->setText(
            tr("runtime 侧 OPC UA 服务未启动（--uaport 0 或端口绑定失败），"
               "只能看到映射计划，连接不会成功。"));
    }
}

// ---- Modbus 页面 ----------------------------------------------------------
QWidget* DeviceManager::buildModbusPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    // 连接
    auto* conn = new QGroupBox(tr("连接（runtime 内置 Modbus TCP 从站）"), page);
    auto* cl = new QVBoxLayout(conn);
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("目标:"), conn));
    m_mbTarget = new QLabel(QStringLiteral("—"), conn);
    row->addWidget(m_mbTarget);
    row->addSpacing(12);
    row->addWidget(new QLabel(tr("端口:"), conn));
    m_mbPort = new QSpinBox(conn);
    m_mbPort->setRange(1, 65535);
    m_mbPort->setValue(502); // 服务端默认；GetMap 到达后会被覆盖为实际端口
    m_mbPort->setFixedWidth(90);
    row->addWidget(m_mbPort);
    m_mbConnectBtn = new QPushButton(tr("连接"), conn);
    row->addWidget(m_mbConnectBtn);
    m_mbState = new QLabel(tr("未连接"), conn);
    row->addWidget(m_mbState);
    row->addStretch();
    cl->addLayout(row);
    auto* hint = new QLabel(
        tr("目标地址取自\"通信设置\"页；端口由 LA1 GetMap 下发"
           "（服务端默认 502，被占用时启动日志会提示改 1502）。"
           "地址表是 runtime 侧的真实映射，写入立即落到运行时变量。"),
        conn);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    cl->addWidget(hint);
    connect(m_mbConnectBtn, &QPushButton::clicked, this, [this] {
        if (m_modbus.IsConnected()) modbusDisconnect();
        else modbusConnect();
    });

    // 地址表
    auto* mapBox = new QGroupBox(tr("地址表（LA1 GetMap 下发，与服务端同源）"), page);
    auto* ml = new QVBoxLayout(mapBox);
    m_mbMap = MakeTable({tr("区"), tr("地址"), tr("数量"), tr("名称"),
                         tr("类型"), tr("读写")}, mapBox);
    m_mbMap->setMinimumHeight(170);
    ml->addWidget(m_mbMap, 1);
    auto* mapRow = new QHBoxLayout;
    m_mbMapBtn = new QPushButton(tr("重新获取地址表"), mapBox);
    registerOp(m_mbMapBtn);
    mapRow->addWidget(m_mbMapBtn);
    mapRow->addStretch();
    ml->addLayout(mapRow);
    connect(m_mbMapBtn, &QPushButton::clicked, this, [this] { fetchMap(); });

    // 按地址读写
    auto* rw = new QGroupBox(tr("按地址读写"), page);
    auto* rl = new QVBoxLayout(rw);
    auto* rrow = new QHBoxLayout;
    m_mbReadBtn = new QPushButton(tr("读取选中地址"), rw);
    m_mbWriteBtn = new QPushButton(tr("写入选中地址"), rw);
    rrow->addWidget(m_mbReadBtn);
    rrow->addWidget(m_mbWriteBtn);
    rrow->addWidget(new QLabel(tr("值:"), rw));
    m_mbValue = new QLineEdit(rw);
    m_mbValue->setPlaceholderText(
        tr("线圈: 0/1 或 false/true；保持寄存器: 整数（REAL 支持小数）"));
    rrow->addWidget(m_mbValue, 1);
    rl->addLayout(rrow);
    m_mbResult = new QLabel(tr("—"), rw);
    m_mbResult->setObjectName(QStringLiteral("hintLabel"));
    m_mbResult->setWordWrap(true);
    rl->addWidget(m_mbResult);

    lay->addWidget(conn);
    lay->addWidget(mapBox, 1);
    lay->addWidget(rw);

    connect(m_mbReadBtn, &QPushButton::clicked, this,
            &DeviceManager::modbusReadSelected);
    connect(m_mbWriteBtn, &QPushButton::clicked, this,
            &DeviceManager::modbusWriteSelected);
    return page;
}

void DeviceManager::modbusConnect()
{
    const QString host = m_host->text().trimmed();
    if (host.isEmpty()) {
        QMessageBox::warning(this, tr("Modbus TCP"),
                             tr("请先在\"通信设置\"页填写设备地址。"));
        return;
    }
    m_mbTarget->setText(host);
    m_mbState->setStyleSheet(QString());
    m_mbState->setText(
        tr("连接中… %1:%2").arg(host).arg(m_mbPort->value()));
    m_modbus.ConnectTo(host, static_cast<quint16>(m_mbPort->value()));
}

void DeviceManager::modbusDisconnect() { m_modbus.Disconnect(); }

void DeviceManager::refreshModbusMapTable()
{
    const QJsonObject map =
        m_mbMapJson.value(QStringLiteral("map")).toObject();
    m_mbMap->setRowCount(0);
    const char* labels[4] = {"线圈", "离散输入", "保持寄存器", "输入寄存器"};
    for (int reg = 0; reg < 4; ++reg) {
        const QJsonArray arr =
            map.value(QLatin1String(kRegions[reg].jsonKey)).toArray();
        for (const auto& v : arr) {
            const QJsonObject e = v.toObject();
            const int r = m_mbMap->rowCount();
            m_mbMap->insertRow(r);
            auto* regionItem =
                new QTableWidgetItem(QString::fromUtf8(labels[reg]));
            regionItem->setData(Qt::UserRole, reg); // 区序号（读写分派用）
            m_mbMap->setItem(r, kMbRegion, regionItem);
            m_mbMap->setItem(r, kMbAddr,
                             new QTableWidgetItem(QString::number(
                                 e.value(QStringLiteral("addr")).toInt())));
            m_mbMap->setItem(r, kMbCount,
                             new QTableWidgetItem(QString::number(
                                 e.value(QStringLiteral("count")).toInt())));
            m_mbMap->setItem(r, kMbName,
                             new QTableWidgetItem(
                                 e.value(QStringLiteral("name")).toString()));
            m_mbMap->setItem(r, kMbType,
                             new QTableWidgetItem(
                                 e.value(QStringLiteral("type")).toString()));
            m_mbMap->setItem(r, kMbRo,
                             new QTableWidgetItem(
                                 e.value(QStringLiteral("ro")).toBool()
                                     ? tr("只读")
                                     : tr("读写")));
        }
    }
    if (m_mbMap->rowCount() == 0) {
        m_mbResult->setText(tr("暂无地址表：先在\"通信设置\"页连接 runtime，"
                               "或等工程装载完成后重新获取。"));
    } else {
        m_mbResult->setText(tr("地址表共 %1 个条目（线圈 %2 · 离散 %3 · "
                               "保持 %4 · 输入 %5）")
                                .arg(m_mbMap->rowCount())
                                .arg(map.value(QLatin1String("coils")).toArray().size())
                                .arg(map.value(QLatin1String("inputs")).toArray().size())
                                .arg(map.value(QLatin1String("holding")).toArray().size())
                                .arg(map.value(QLatin1String("inputRegs"))
                                         .toArray()
                                         .size()));
    }
}

void DeviceManager::modbusReadSelected()
{
    const int r = m_mbMap->currentRow();
    if (r < 0 || m_mbMap->item(r, kMbRegion) == nullptr) {
        m_mbResult->setText(tr("请先在地址表中选中一行。"));
        return;
    }
    if (!m_modbus.IsConnected()) {
        m_mbResult->setText(tr("Modbus 未连接，请先在上方连接。"));
        return;
    }
    const int reg = m_mbMap->item(r, kMbRegion)->data(Qt::UserRole).toInt();
    const quint16 addr =
        static_cast<quint16>(m_mbMap->item(r, kMbAddr)->text().toUInt());
    const quint16 count =
        static_cast<quint16>(m_mbMap->item(r, kMbCount)->text().toUInt());
    const QString name = m_mbMap->item(r, kMbName)->text();
    const QString type = m_mbMap->item(r, kMbType)->text();
    m_mbResult->setText(tr("读取中…（%1 区 %2）")
                            .arg(m_mbMap->item(r, kMbRegion)->text())
                            .arg(addr));

    if (reg == 0 || reg == 1) { // 线圈 / 离散输入：读位
        const quint8 func = reg == 0 ? 0x01 : 0x02;
        m_modbus.ReadBits(func, addr, count,
            [this, name, addr](bool ok, const QVector<bool>& bits,
                               const QString& err) {
                if (!ok) {
                    m_mbResult->setText(
                        tr("读 %1（地址 %2）失败：%3").arg(name).arg(addr).arg(err));
                    return;
                }
                m_mbValue->setText(BitsValueText(bits));
                m_mbResult->setText(tr("%1 = %2（地址 %3，%4 位）")
                                        .arg(name, BitsValueText(bits))
                                        .arg(addr)
                                        .arg(bits.size()));
            });
        return;
    }
    // 保持寄存器 / 输入寄存器：读字
    const quint8 func = reg == 2 ? 0x03 : 0x04;
    m_modbus.ReadRegs(func, addr, count,
        [this, name, addr, type](bool ok, const QVector<quint16>& regs,
                                 const QString& err) {
            if (!ok) {
                m_mbResult->setText(
                    tr("读 %1（地址 %2）失败：%3").arg(name).arg(addr).arg(err));
                return;
            }
            const QString text = RegsValueText(regs, type);
            m_mbValue->setText(text);
            QStringList raw;
            for (quint16 w : regs) raw << QString::number(w);
            m_mbResult->setText(tr("%1 = %2（地址 %3，寄存器 [%4]）")
                                    .arg(name, text)
                                    .arg(addr)
                                    .arg(raw.join(QLatin1String(", "))));
        });
}

void DeviceManager::modbusWriteSelected()
{
    const int r = m_mbMap->currentRow();
    if (r < 0 || m_mbMap->item(r, kMbRegion) == nullptr) {
        m_mbResult->setText(tr("请先在地址表中选中一行。"));
        return;
    }
    if (!m_modbus.IsConnected()) {
        m_mbResult->setText(tr("Modbus 未连接，请先在上方连接。"));
        return;
    }
    const int reg = m_mbMap->item(r, kMbRegion)->data(Qt::UserRole).toInt();
    if (reg == 1 || reg == 3) {
        m_mbResult->setText(tr("该区只读（%1），写入会被服务端以异常码 02 拒绝。")
                                .arg(m_mbMap->item(r, kMbRegion)->text()));
        return;
    }
    const quint16 addr =
        static_cast<quint16>(m_mbMap->item(r, kMbAddr)->text().toUInt());
    const QString name = m_mbMap->item(r, kMbName)->text();
    const QString type = m_mbMap->item(r, kMbType)->text();
    const QString text = m_mbValue->text();

    auto done = [this, name, addr](bool ok, const QString& err) {
        m_mbResult->setText(ok ? tr("写入 %1（地址 %2）成功。").arg(name).arg(addr)
                               : tr("写入 %1（地址 %2）失败：%3")
                                     .arg(name)
                                     .arg(addr)
                                     .arg(err));
    };

    if (reg == 0) { // 线圈
        bool on = false;
        if (!ParseCoil(text, on)) {
            m_mbResult->setText(tr("线圈值必须是 0/1 或 false/true。"));
            return;
        }
        m_modbus.WriteCoil(addr, on, done);
        return;
    }
    QVector<quint16> regs;
    if (!ParseHoldingRegs(text, type, regs)) {
        m_mbResult->setText(
            type == QLatin1String("REAL") || type == QLatin1String("LREAL")
                ? tr("REAL 值必须是数字（如 12.5）。")
                : tr("值必须是整数（32 位补码，如 -2 或 40000）。"));
        return;
    }
    m_modbus.WriteRegs(addr, regs, done);
}

// ---- OPC UA 页面 ----------------------------------------------------------
QWidget* DeviceManager::buildOpcUaPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    // 连接
    auto* conn = new QGroupBox(tr("连接（runtime 内置 OPC UA 服务器）"), page);
    auto* cl = new QVBoxLayout(conn);
    auto* row = new QHBoxLayout;
    row->addWidget(new QLabel(tr("端点:"), conn));
    m_uaUrl = new QLineEdit(conn);
    m_uaUrl->setPlaceholderText(QStringLiteral("opc.tcp://192.168.0.10:4840"));
    row->addWidget(m_uaUrl, 1);
    m_uaConnectBtn = new QPushButton(tr("连接"), conn);
    row->addWidget(m_uaConnectBtn);
    m_uaState = new QLabel(tr("未连接"), conn);
    row->addWidget(m_uaState);
    cl->addLayout(row);
    auto* hint = new QLabel(
        tr("端点由 LA1 GetMap 下发（默认 4840，被占用时服务端提示改 14840）；"
           "SecurityPolicy None + 匿名登录。节点表来自服务器 browse，"
           "类型/读写属性与服务端地址空间同源。"),
        conn);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    cl->addWidget(hint);
    connect(m_uaConnectBtn, &QPushButton::clicked, this, [this] {
        if (m_opcUa.IsConnected()) opcUaDisconnect();
        else opcUaConnect();
    });

    // 节点表
    auto* box = new QGroupBox(tr("节点表（Objects / LadderRuntime 下的对象与变量）"), page);
    auto* bl = new QVBoxLayout(box);
    auto* brow = new QHBoxLayout;
    m_uaBrowseBtn = new QPushButton(tr("浏览节点"), box);
    m_uaValuesBtn = new QPushButton(tr("刷新全部值"), box);
    m_uaReadBtn = new QPushButton(tr("读取选中"), box);
    m_uaWriteBtn = new QPushButton(tr("写入选中"), box);
    brow->addWidget(m_uaBrowseBtn);
    brow->addWidget(m_uaValuesBtn);
    brow->addWidget(m_uaReadBtn);
    brow->addWidget(m_uaWriteBtn);
    brow->addStretch();
    bl->addLayout(brow);
    m_uaNodes = MakeTable({tr("分组"), tr("名称"), tr("NodeId"), tr("类型"),
                           tr("权限"), tr("值")}, box);
    m_uaNodes->setMinimumHeight(200);
    bl->addWidget(m_uaNodes, 1);
    auto* vrow = new QHBoxLayout;
    vrow->addWidget(new QLabel(tr("值:"), box));
    m_uaValue = new QLineEdit(box);
    m_uaValue->setPlaceholderText(tr("读取后回填；写入前在此编辑"));
    vrow->addWidget(m_uaValue, 1);
    bl->addLayout(vrow);
    m_uaResult = new QLabel(tr("—"), box);
    m_uaResult->setObjectName(QStringLiteral("hintLabel"));
    m_uaResult->setWordWrap(true);
    bl->addWidget(m_uaResult);

    lay->addWidget(conn);
    lay->addWidget(box, 1);

    connect(m_uaBrowseBtn, &QPushButton::clicked, this,
            &DeviceManager::refreshOpcUaNodes);
    connect(m_uaValuesBtn, &QPushButton::clicked, this,
            &DeviceManager::refreshOpcUaValues);
    connect(m_uaReadBtn, &QPushButton::clicked, this,
            &DeviceManager::opcUaReadSelected);
    connect(m_uaWriteBtn, &QPushButton::clicked, this,
            &DeviceManager::opcUaWriteSelected);
    return page;
}

void DeviceManager::opcUaConnect()
{
    QString ep = m_uaUrl->text().trimmed();
    if (ep.isEmpty()) {
        QMessageBox::warning(this, tr("OPC UA"),
                             tr("请先填写端点（opc.tcp://ip:port），"
                                "或在\"通信设置\"页连接 runtime 获取 GetMap。"));
        return;
    }
    if (!ep.startsWith(QLatin1String("opc.tcp://"))) ep = QStringLiteral("opc.tcp://") + ep;
    m_uaUrl->setText(ep);
    m_uaState->setStyleSheet(QString());
    m_uaState->setText(tr("连接中…"));
    m_opcUa.ConnectTo(ep);
}

void DeviceManager::opcUaDisconnect() { m_opcUa.Disconnect(); }

void DeviceManager::refreshOpcUaNodes()
{
    m_uaNodes->setRowCount(0);
    if (!m_opcUa.IsConnected()) {
        m_uaResult->setText(tr("OPC UA 未连接，请先连接端点。"));
        return;
    }
    if (m_uaRoot.isEmpty()) {
        m_uaResult->setText(tr("未获取到根节点 NodeId：先在\"通信设置\"页连接 "
                               "runtime（GetMap 下发 rootNodeId）。"));
        return;
    }
    m_uaResult->setText(tr("浏览中…"));

    m_opcUa.Browse(m_uaRoot,
        [this](bool ok, const QVariant& v, const QString& err) {
            if (!ok) {
                m_uaResult->setText(tr("浏览失败：%1").arg(err));
                return;
            }
            // 节点类型/读写权限来自 GetMap（与服务端地址空间同一份数据）
            QHash<QString, QJsonObject> meta;
            const QJsonArray nodes =
                m_uaMapJson.value(QStringLiteral("nodes")).toArray();
            for (const auto& n : nodes) {
                const QJsonObject o = n.toObject();
                meta.insert(o.value(QStringLiteral("nodeId")).toString(), o);
            }

            // 只要应用自定义命名空间下的引用（ns0 的 HasTypeDefinition 直接跳过）
            struct Group { QString id; QString name; };
            QList<Group> groups;
            for (const QVariant& g : v.toList()) {
                const QVariantMap gm = g.toMap();
                const QString gid = gm.value(QStringLiteral("nodeId")).toString();
                if (!gid.startsWith(QLatin1String("ns="))) continue;
                groups.append({gid, gm.value(QStringLiteral("browseName")).toString()});
            }
            if (groups.isEmpty()) {
                m_uaResult->setText(tr("根对象下没有子对象（工程未装载？）"));
                return;
            }

            auto rows = std::make_shared<QList<QStringList>>();
            auto counter = std::make_shared<int>(groups.size());
            auto finish = [this, rows, counter, meta] {
                if (--(*counter) != 0) return;
                std::sort(rows->begin(), rows->end());
                m_uaNodes->setRowCount(0);
                for (const QStringList& row : *rows) {
                    const int r = m_uaNodes->rowCount();
                    m_uaNodes->insertRow(r);
                    for (int c = 0; c < row.size(); ++c)
                        m_uaNodes->setItem(r, c, new QTableWidgetItem(row[c]));
                }
                m_uaResult->setText(tr("共 %1 个节点（%2 可写）")
                                        .arg(m_uaNodes->rowCount())
                                        .arg([this] {
                                            int w = 0;
                                            for (int r = 0;
                                                 r < m_uaNodes->rowCount(); ++r)
                                                if (m_uaNodes->item(r, kUaPerm)
                                                        ->text() == tr("读写"))
                                                    ++w;
                                            return w;
                                        }()));
            };

            for (const Group& g : groups) {
                m_opcUa.Browse(g.id,
                    [this, g, rows, counter, finish, meta](
                        bool ok2, const QVariant& v2, const QString& err2) {
                        if (ok2) {
                            for (const QVariant& c : v2.toList()) {
                                const QVariantMap cm = c.toMap();
                                const QString cid =
                                    cm.value(QStringLiteral("nodeId")).toString();
                                if (!cid.startsWith(QLatin1String("ns="))) continue;
                                const QJsonObject mo = meta.value(cid);
                                rows->append({
                                    g.name,
                                    cm.value(QStringLiteral("browseName")).toString(),
                                    cid,
                                    mo.value(QStringLiteral("type")).toString(),
                                    mo.value(QStringLiteral("ro")).toBool()
                                        ? tr("只读")
                                        : tr("读写"),
                                    QString(),
                                });
                            }
                        } else {
                            Q_UNUSED(err2);
                        }
                        finish();
                    });
            }
        });
}

void DeviceManager::refreshOpcUaValues()
{
    const int n = m_uaNodes->rowCount();
    if (n == 0) {
        m_uaResult->setText(tr("节点表为空，请先浏览节点。"));
        return;
    }
    auto counter = std::make_shared<int>(0);
    auto finish = [this, counter] {
        if (--(*counter) != 0) return;
        m_uaResult->setText(tr("已刷新 %1 个节点的值").arg(m_uaNodes->rowCount()));
    };
    for (int r = 0; r < n; ++r) {
        if (m_uaNodes->item(r, kUaNodeId) == nullptr) continue;
        const QString nid = m_uaNodes->item(r, kUaNodeId)->text();
        if (nid.isEmpty()) continue;
        ++(*counter);
        m_opcUa.Read(nid,
            [this, r, nid, finish](bool ok, const QVariant& value,
                                   const QString&) {
                if (ok && r < m_uaNodes->rowCount() &&
                    m_uaNodes->item(r, kUaNodeId) != nullptr &&
                    m_uaNodes->item(r, kUaNodeId)->text() == nid) {
                    m_uaNodes->item(r, kUaValue)->setText(FormatUaValue(value));
                }
                finish();
            });
    }
    if (*counter == 0) {
        m_uaResult->setText(tr("没有可读取的节点。"));
        return;
    }
    m_uaResult->setText(tr("读取中…"));
}

void DeviceManager::opcUaReadSelected()
{
    const int r = m_uaNodes->currentRow();
    if (r < 0 || m_uaNodes->item(r, kUaNodeId) == nullptr) {
        m_uaResult->setText(tr("请先在节点表中选中一行。"));
        return;
    }
    const QString nid = m_uaNodes->item(r, kUaNodeId)->text();
    m_uaResult->setText(tr("读取 %1 …").arg(nid));
    m_opcUa.Read(nid,
        [this, r, nid](bool ok, const QVariant& value, const QString& err) {
            if (!ok) {
                m_uaResult->setText(tr("读取失败：%1").arg(err));
                return;
            }
            m_uaValue->setText(FormatUaValue(value));
            if (r < m_uaNodes->rowCount() && m_uaNodes->item(r, kUaValue))
                m_uaNodes->item(r, kUaValue)->setText(FormatUaValue(value));
            m_uaResult->setText(tr("%1 = %2").arg(nid, FormatUaValue(value)));
        });
}

void DeviceManager::opcUaWriteSelected()
{
    const int r = m_uaNodes->currentRow();
    if (r < 0 || m_uaNodes->item(r, kUaNodeId) == nullptr) {
        m_uaResult->setText(tr("请先在节点表中选中一行。"));
        return;
    }
    const QString nid = m_uaNodes->item(r, kUaNodeId)->text();
    const QString type =
        m_uaNodes->item(r, kUaType) ? m_uaNodes->item(r, kUaType)->text()
                                    : QString();
    const QString perm =
        m_uaNodes->item(r, kUaPerm) ? m_uaNodes->item(r, kUaPerm)->text()
                                    : QString();
    if (perm == tr("只读")) {
        m_uaResult->setText(tr("该节点只读（%1），写入会被服务端拒绝。").arg(nid));
        return;
    }
    const QVariant value = ParseUaValue(m_uaValue->text(), type);
    if (!value.isValid()) {
        m_uaResult->setText(
            type == QLatin1String("BOOL")
                ? tr("BOOL 值必须是 0/1 或 false/true。")
                : tr("值不是合法的 %1。").arg(type));
        return;
    }
    m_uaResult->setText(tr("写入 %1 …").arg(nid));
    m_opcUa.Write(nid, value,
        [this, r, nid, text = m_uaValue->text()](bool ok, const QVariant&,
                                                  const QString& err) {
            if (!ok) {
                m_uaResult->setText(tr("写入失败：%1").arg(err));
                return;
            }
            if (r < m_uaNodes->rowCount() && m_uaNodes->item(r, kUaValue))
                m_uaNodes->item(r, kUaValue)->setText(text);
            m_uaResult->setText(tr("写入 %1 = %2 成功").arg(nid, text));
        });
}

// ---- 小工具 --------------------------------------------------------------
void DeviceManager::setIpRow(QSpinBox* const row[4], const QString& ip)
{
    const QStringList parts = ip.split(QLatin1Char('.'));
    for (int i = 0; i < 4; ++i)
        row[i]->setValue(i < parts.size() ? parts[i].toInt() : 0);
}

QString DeviceManager::ipRowText(QSpinBox* const row[4])
{
    return QStringLiteral("%1.%2.%3.%4")
        .arg(row[0]->value())
        .arg(row[1]->value())
        .arg(row[2]->value())
        .arg(row[3]->value());
}
