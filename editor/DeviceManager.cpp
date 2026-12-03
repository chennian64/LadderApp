// 设备管理器实现：左侧分组导航 + 右侧属性页，经 DeviceClient 走 LA1 协议。
// 交互约定：用户点击类操作失败弹框（requireOk）；连接后自动拉一遍只读数据；
// 状态页 1s 轮询（GetState + GetVars），断开即停轮询并停用全部操作按钮。
#include "DeviceManager.h"
#include "Theme.h"

#include <QCheckBox>
#include <QComboBox>
#include <QBrush>
#include <QColor>
#include <QDateEdit>
#include <QDateTime>
#include <QDateTimeEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QLocale>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QTextStream>
#include <QTimeEdit>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>
#include <memory>

#include <QHash>
#include <QJsonArray>

#include "ladderapp/common/DeviceProtocol.hpp"
#include "ladderapp/common/IrModel.hpp"   // DisplayRadix / FormatIntRadix（显示进制切换）
#include "DiagI18n.h"
#include "RadixMenu.hpp"
#include "TraceChart.h"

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
    if (t == nullptr) return;
    t->setUpdatesEnabled(false);
    const int rowCount = static_cast<int>(rows.size());
    const int colCount = t->columnCount();
    if (t->rowCount() != rowCount) t->setRowCount(rowCount);
    for (int r = 0; r < rowCount; ++r) {
        const int cols = std::min(colCount, static_cast<int>(rows[r].size()));
        for (int c = 0; c < cols; ++c) {
            QTableWidgetItem* it = t->item(r, c);
            if (it == nullptr) {
                t->setItem(r, c, new QTableWidgetItem(rows[r][c]));
            } else if (it->text() != rows[r][c]) {
                it->setText(rows[r][c]);
            }
        }
    }
    t->setUpdatesEnabled(true);
}

// One number formatting for both the sample table and the cursor readout: integers stay
// integers (counters and state values are the majority, "5.000000" only hurts), and NaN
// (a sample the device could not read) is a dash, never a 0.
QString TraceValueText(double d)
{
    if (std::isnan(d)) return QStringLiteral("—");
    if (std::abs(d) < 1e15 && d == std::floor(d))
        return QString::number(static_cast<qlonglong>(d));
    return QString::number(d, 'g', 8);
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

// 运行状态 -> 中文 + 主题感知高对比度语义色
void StyleState(QLabel* label, const QString& code)
{
    using ladderapp::SemanticRole;
    QString text;
    SemanticRole role = SemanticRole::Muted;
    if (code == QLatin1String("run")) {
        text = QObject::tr("运行中");
        role = SemanticRole::Success;
    } else if (code == QLatin1String("pause")) {
        text = QObject::tr("已暂停");
        role = SemanticRole::Warning;
    } else if (code == QLatin1String("stop")) {
        text = QObject::tr("已停止");
        role = SemanticRole::Error;
    } else {
        text = QObject::tr("未知");
    }
    label->setText(text);
    label->setStyleSheet(QStringLiteral("color:%1;font-weight:bold;")
                             .arg(ladderapp::SemanticHex(role)));
}

QString UptimeText(qint64 ms)
{
    const qint64 s = ms / 1000;
    return QStringLiteral("%1:%2:%3")
        .arg(s / 3600)
        .arg((s % 3600) / 60, 2, 10, QLatin1Char('0'))
        .arg(s % 60, 2, 10, QLatin1Char('0'));
}

// 输入框文本 -> JSON 值。**判定顺序必须与服务端 DeviceServer 的
// JsonToForceValue 一致**（布尔 -> 整数 -> 浮点 -> 字符串），否则"2"会被送成
// 2.0、落进 REAL 语义，或 "2.5" 被送成字符串、被形态判据拒绝。
// 数字一律走 C locale：中文/德语区域设置下 QLocale() 会把 "2.5" 的小数点
// 当成分组分隔符而解析失败，静默降级成字符串。
QJsonValue ParseForceText(const QString& text)
{
    const QString t = text.trimmed();
    if (t.compare(QLatin1String("true"), Qt::CaseInsensitive) == 0)
        return QJsonValue(true);
    if (t.compare(QLatin1String("false"), Qt::CaseInsensitive) == 0)
        return QJsonValue(false);
    bool ok = false;
    const qint64 i = QLocale::c().toLongLong(t, &ok);
    if (ok) return QJsonValue(i);
    const double d = QLocale::c().toDouble(t, &ok);
    if (ok) return QJsonValue(d);
    return QJsonValue(t);
}

// 值 -> 显示文本：数字按进程显示进制（十进制 / 16#… / 2#…）排版。设备侧只给
// 数值、不带声明类型，所以十六进制/二进制按"能容纳该值的最小位宽"补零（负数按
// 64 位补码），口径与 common 的 FormatIntRadix 一致；非整数值（REAL 的小数）
// 保持十进制最短文本。强制的权威显示文本走 GetForces 应答里的 text 字段。
QString ForceValueText(const QJsonValue& v)
{
    if (v.isDouble()) {
        const double d = v.toDouble();
        if (d == std::floor(d) && std::fabs(d) < 1e15) {
            const qint64 i = static_cast<qint64>(d);
            const int radix = ladderapp::DisplayRadix();
            if (radix != 10)
                return QString::fromStdString(
                    ladderapp::FormatIntRadix(i, radix, std::string()));
            return QString::number(i);
        }
        return QString::number(d);
    }
    return v.toVariant().toString();
}

// GetForces 的权威显示文本（十进制）-> 按当前进制换算。只换算"纯整数"的那些：
// 布尔 TRUE/FALSE、带小数点的实数、带引号的字符串没有位串语义，原样保留。
QString RadixText(const QString& text)
{
    if (ladderapp::DisplayRadix() == 10) return text;
    bool ok = false;
    const qint64 i = QLocale::c().toLongLong(text, &ok);
    if (!ok) return text;
    return QString::fromStdString(
        ladderapp::FormatIntRadix(i, ladderapp::DisplayRadix(), std::string()));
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
    addNav(tr("用户和组"), buildUsersPage());
    addNav(tr("程序"), buildProgramPage());
    addNav(tr("源代码"), buildSourcePage());
    addNav(tr("OPC UA"), buildOpcUaPage());
    addNav(tr("Modbus TCP"), buildModbusPage());
    addNav(tr("日志"), buildLogPage());
    // 故障诊断紧挨着日志：两条通路在设备上是分开的（日志=文本事件，诊断=带码/可确认），
    // 但在 IDE 里放一起最顺手。索引留着给设备树「故障诊断」节点跳转用。
    m_diagNavRow = m_nav->count();
    addNav(tr("故障诊断"), buildDiagPage());
    addNav(tr("系统设置"), buildSystemPage());
    addNav(tr("升级"), buildUpgradePage());
    m_statusNavRow = m_nav->count();
    addNav(tr("状态"), buildStatusPage());
    // Trace 紧跟状态页：两者都是"在线看现场"，一个看当前一拍、一个看一段时间
    m_traceNavRow = m_nav->count();
    addNav(tr("Trace"), buildTracePage());
    // 报警挨着 Trace：两者都是"在线看现场"的长跑视图，定义在工程里、状态在设备上
    m_alarmNavRow = m_nav->count();
    addNav(tr("报警"), buildAlarmsPage());
    m_forceNavRow = m_nav->count();
    addNav(tr("强制"), buildForcePage());
    addNav(tr("信息"), buildInfoPage());

    connect(m_nav, &QListWidget::currentRowChanged, m_stack,
            &QStackedWidget::setCurrentIndex);
    connect(m_nav, &QListWidget::currentRowChanged, this, [this](int row) {
        // Offline, the Trace page shows the project's object (not an empty form).
        if (row == m_traceNavRow && !m_client.IsConnected()) loadProjectTraceIfNeeded();
        // 切回状态/强制页时用缓存补刷一帧（隐藏期间已跳过重排）
        if (row == m_statusNavRow && m_varsTableDirty) fillVarsRows();
        if (row == m_forceNavRow && m_forceTableDirty) fillForceRows();
    });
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
        // 会话令牌随连接作废：设备侧 Stop 也会清会话表，但断线重连时本地还留着
        // 旧令牌的话，第一个请求会带一个必然失败的 token，报出来的错还是"需要登录"。
        m_client.SetSessionToken(QString());
        m_loginUser.clear();
        m_loginGroup.clear();
        updateLoginLabel();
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
            QStringLiteral("color:%1;font-weight:bold;")
                .arg(ladderapp::SemanticHex(ladderapp::SemanticRole::Success)));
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
                    QStringLiteral("color:%1;font-weight:bold;")
                        .arg(ladderapp::SemanticHex(ladderapp::SemanticRole::Error)));
            });

    // ---- OPC UA 客户端生命周期（状态在 OPC UA 页）----
    connect(&m_opcUa, &OpcUaClient::connectionResult, this,
            [this](bool ok, const QString& err) {
                if (ok) {
                    m_uaState->setText(tr("已连接 %1").arg(m_opcUa.Endpoint()));
                    m_uaState->setStyleSheet(
                        QStringLiteral("color:%1;font-weight:bold;")
                            .arg(ladderapp::SemanticHex(ladderapp::SemanticRole::Success)));
                    m_uaConnectBtn->setText(tr("断开"));
                    setUaOpsEnabled(true);
                    refreshOpcUaNodes();
                } else {
                    m_uaState->setText(tr("未连接：%1").arg(err));
                    m_uaState->setStyleSheet(
                        QStringLiteral("color:%1;font-weight:bold;")
                            .arg(ladderapp::SemanticHex(ladderapp::SemanticRole::Error)));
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
                         Handler handler, int timeoutMs)
{
    // DeviceClient 的 4s 默认是**默认实参**，这里没法直接转发"没传"，所以显式
    // 分支：0 = 走 4s 默认，>0 = 调用方指定（下载要等整包编译，给 60s）
    const int ms = timeoutMs > 0 ? timeoutMs : 4000;
    m_client.Request(service, body, [handler](const QJsonObject& r) {
        if (handler) handler(r);
    }, ms);
}

bool DeviceManager::requireOk(const QString& what, const QJsonObject& reply)
{
    if (reply.value(QStringLiteral("ok")).toBool()) return true;
    const QString code = QString::fromLatin1(
        proto::ErrName(reply.value(QStringLiteral("code")).toInt()));
    const QString msg = tr("%1 失败\n原因：%2（%3）")
                            .arg(what, reply.value(QStringLiteral("message")).toString(), code);
    // 防重入或显式断开期：不弹出阻塞模态框（避免关闭/销毁宿主窗口时卡死消息泵）
    if (m_errorDialogOpen || m_disconnecting) {
        if (m_connState != nullptr)
            m_connState->setText(tr("%1 失败：%2").arg(what, code));
        return false;
    }
    m_errorDialogOpen = true;
    QMessageBox::warning(this, tr("设备请求失败"), msg);
    m_errorDialogOpen = false;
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
    // 断线后"装载态"这个结论不再成立：留着会让调试面板对着一个空连接放行
    if (!up) m_deviceLoaded = false;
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
void DeviceManager::ConnectTo(const QString& host, quint16 port)
{
    m_host->setText(host);
    m_port->setValue(static_cast<int>(port));
    doConnect();
}

void DeviceManager::SetTargetAddress(const QString& host, int port)
{
    m_host->setText(host);
    if (port > 0 && port <= 65535) m_port->setValue(port);
}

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

void DeviceManager::resetPollBusyFlags()
{
    m_stateBusy = false;
    m_varsBusy = false;
    m_forcesBusy = false;
    m_taskStatsBusy = false;
    m_diagBusy = false;
    m_traceBusy = false;
    m_alarmsBusy = false;
}

void DeviceManager::Disconnect()
{
    doDisconnect();
}

void DeviceManager::doDisconnect()
{
    if (m_disconnecting) return;
    m_disconnecting = true;
    if (m_loginDialog != nullptr) {
        m_loginDialog->close();
        m_loginDialog = nullptr;
    }
    resetPollBusyFlags();
    m_client.Disconnect();
    m_disconnecting = false;
}

void DeviceManager::onTransportError(const QString& msg)
{
    resetPollBusyFlags();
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
    // 设备配了用户表就必须先登录：Hello 里的 auth.users 是唯一可信的信号
    // 改为异步登录状态机，消除 QEventLoop::exec() 嵌套事件循环重入风险。
    const QJsonObject auth = r.value(QStringLiteral("auth")).toObject();
    if (auth.value(QStringLiteral("users")).toBool()) {
        startAsyncLogin(0);
        return;
    }
    finishConnected(r);
}

void DeviceManager::finishConnected(const QJsonObject& r)
{
    setConnectedUi(true);
    m_connState->setText(tr("已连接 %1:%2")
                             .arg(m_host->text().trimmed())
                             .arg(m_port->value()));
    updateLoginLabel();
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
    refreshDiag();                     // 诊断缓冲区：连上就拉一次（设备树节点也走这里）
    // Trace 定义属于应用：工程里有（非默认）就下发工程那份，否则沿用设备会话配置。
    // 下发会清空设备上已采的点 —— 与"下载应用带配置"同一条语义，不叠加旧缓冲。
    if (!pushProjectTraceOnConnect()) refreshTrace(true);
    refreshAlarms();                   // 报警：配置 + 当前状态 + 历史
    readUsers(false);                  // 用户表（没有管理权限时静默留空，不弹框）
    fetchMap();                        // 地址表（Modbus 四区 + OPC UA 节点）
    m_pollTimer->start();
    pollState();
}

// ---- 状态轮询 ------------------------------------------------------------
void DeviceManager::pollState()
{
    if (!m_client.IsConnected()) return;
    if (!m_stateBusy) {
        m_stateBusy = true;
        QJsonObject body;
        req(S(proto::Service::GetState), body, [this](const QJsonObject& r) {
            m_stateBusy = false;
            if (r.value(QStringLiteral("ok")).toBool())
                fillState(r);
        });
    }
    refreshVars();
    // 强制页与状态页共用 1s 轮询：谁被强制、当前值是多少，一眼看是最基本的
    refreshForces();
    // 任务监视只在这一页可见时拉：它每秒一次，没人看的时候白占一条链路
    if (m_statusNavRow >= 0 && m_nav != nullptr && m_nav->currentRow() == m_statusNavRow)
        refreshTaskStats();
    // 诊断页可见时才轮询诊断缓冲区：故障随时会发生，停在那一页的人应当看到它涨；
    // 没停在那一页就不该每秒白拉一次（诊断条目可以到 500 条）。
    if (m_diagNavRow >= 0 && m_nav != nullptr && m_nav->currentRow() == m_diagNavRow)
        refreshDiag();
    // Trace 同一条纪律：只在这一页可见时轮询。它一秒要拉整段采样点（可能上千点），
    // 没人看的时候白占链路还白拼 JSON。
    if (!m_traceArchiveMode && m_traceNavRow >= 0 && m_nav != nullptr &&
        m_nav->currentRow() == m_traceNavRow)
        refreshTrace();
    // 报警同一档：报警状态就在每拍变，停在那一页的人应当看到它涨
    if (m_alarmNavRow >= 0 && m_nav != nullptr && m_nav->currentRow() == m_alarmNavRow)
        refreshAlarms();
}

void DeviceManager::fillState(const QJsonObject& state)
{
    // GetState 应答：{"ok":true,"state":{...}}；SetState 应答：{"ok":true,"state":"run"}
    const QJsonValue sv = state.value(QStringLiteral("state"));
    const QJsonObject s = sv.isObject() ? sv.toObject() : state;
    // 装载态要单独记住：'调试/断点被拒'最常见的原因就是"工程还没装载好"，
    // 而这一点上半机侧只能从 GetState 的 loaded 字段知道（见 DeviceLoaded）
    m_deviceLoaded = s.value(QStringLiteral("loaded")).toBool();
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
    if (!m_client.IsConnected() || m_varsBusy) return;
    m_varsBusy = true;
    QJsonObject body;
    req(S(proto::Service::GetVars), body, [this](const QJsonObject& r) {
        m_varsBusy = false;
        if (!r.value(QStringLiteral("ok")).toBool()) return;
        // 状态页与强制页共用这一份快照：切进制时要从缓存重排表格，不能重新请求
        m_forceVarsJson = r.value(QStringLiteral("vars")).toObject();
        fillVarsRows();
        // 调试面板的变量表也吃这一份（它不自己轮询：同一份数据两个消费者，
        // 谁都不该再发一次 GetVars）
        emit varsSnapshotChanged();
    });
}

void DeviceManager::refreshTaskStats()
{
    if (!m_client.IsConnected() || m_taskStatsBusy) return;
    m_taskStatsBusy = true;
    QJsonObject body;
    req(S(proto::Service::GetTaskStats), body, [this](const QJsonObject& r) {
        m_taskStatsBusy = false;
        if (r.value(QStringLiteral("ok")).toBool()) fillTaskStatsRows(r);
    });
}

void DeviceManager::fillTaskStatsRows(const QJsonObject& r)
{
    if (m_taskStats == nullptr) return;
    const bool scheduled = r.value(QStringLiteral("scheduled")).toBool();
    const qint64 base = static_cast<qint64>(r.value(QStringLiteral("basePeriodUs")).toDouble());
    const QJsonArray tasks = r.value(QStringLiteral("tasks")).toArray();
    if (!scheduled) {
        // 无任务表不是"任务表为空"：运行期每周期全段执行，语义完全不同，
        // 不能显示成一张空表让人以为任务全没了。
        m_taskSummary->setText(tr("工程没有任务表：每扫描周期执行全部程序（无任务调度）"));
        SetRows(m_taskStats, {});
        return;
    }
    m_taskSummary->setText(
        tr("基周期 %1 μs · %2 个任务").arg(base).arg(tasks.size()));
    std::vector<QStringList> rows;
    for (const auto& v : tasks) {
        const QJsonObject t = v.toObject();
        const QString type = t.value(QStringLiteral("type")).toString();
        const qint64 interval = static_cast<qint64>(t.value(QStringLiteral("intervalUs")).toDouble());
        // 非周期任务的"周期"列显示触发方式，不印 0 —— 0 会被读成"没配周期"
        QString intervalText;
        if (type == QLatin1String("cyclic"))
            intervalText = interval > 0 ? QString::number(interval) : tr("跟随");
        else if (type == QLatin1String("freewheeling"))
            intervalText = tr("每周期");
        else
            intervalText = tr("触发");
        rows.push_back({
            t.value(QStringLiteral("name")).toString(),
            type,
            t.value(QStringLiteral("state")).toString(),
            intervalText,
            QString::number(t.value(QStringLiteral("priority")).toInt()),
            QString::number(static_cast<qint64>(t.value(QStringLiteral("activations")).toDouble())),
            QString::number(static_cast<qint64>(t.value(QStringLiteral("lastUs")).toDouble())),
            QString::number(static_cast<qint64>(t.value(QStringLiteral("maxUs")).toDouble())),
            QString::number(static_cast<qint64>(t.value(QStringLiteral("lastIntervalUs")).toDouble())),
            QString::number(static_cast<qint64>(t.value(QStringLiteral("maxJitterUs")).toDouble())),
            QString::number(static_cast<qint64>(t.value(QStringLiteral("overruns")).toDouble())),
        });
    }
    SetRows(m_taskStats, rows);
}

// 缓存 -> 名字|值文本 行；filter 为空即全量。排版口径只有一处（ForceValueText），
// 状态页/强制页/调试面板三处的值文本因此不可能各排各的。
std::vector<QStringList> DeviceManager::varRows(const QString& filter) const
{
    // 编译期临时槽（$ 前缀，如 $st_DebugMain_0）排在最后：它们是编译器自己用的
    // 槽位，不是用户写的变量，按字母序混在前面会把真正的变量挤到看不见的地方。
    // 与调试面板本机那一路（refreshDebugVars）同一条口径。
    std::vector<QStringList> rows;
    QStringList names = m_forceVarsJson.keys();
    names.sort(Qt::CaseInsensitive);
    for (const QString& n : names) {
        if (!filter.isEmpty() && !n.contains(filter, Qt::CaseInsensitive)) continue;
        rows.push_back({n, ForceValueText(m_forceVarsJson.value(n))});
    }
    std::stable_sort(rows.begin(), rows.end(),
                     [](const QStringList& a, const QStringList& b) {
                         const bool ai = a.value(0).startsWith(QLatin1Char('$'));
                         const bool bi = b.value(0).startsWith(QLatin1Char('$'));
                         return ai != bi ? !ai : false;   // 只有"非$ 在前"需要动
                     });
    return rows;
}

// 缓存 -> 状态页变量表（不发起请求；进制切换时也走这里重排）
void DeviceManager::fillVarsRows()
{
    if (m_nav != nullptr && m_statusNavRow >= 0 && m_nav->currentRow() != m_statusNavRow) {
        m_varsTableDirty = true;
        return;
    }
    m_varsTableDirty = false;
    SetRows(m_vars, varRows(m_varFilter->text().trimmed()));
}

void DeviceManager::ApplyDisplayRadix()
{
    // 只改显示口径：两份表都由缓存重排，不动内核
    fillVarsRows();
    fillForceRows();
}

void DeviceManager::showRadixMenu(QWidget* host, const QPoint& pos)
{
    ShowRadixMenu(host, pos, [this](int radix) {
        ladderapp::SetDisplayRadix(radix);
        ApplyDisplayRadix();          // 自己两页先换口径
        emit displayRadixChanged(radix);  // 再通知宿主刷监控/调试/编辑器芯片
    });
}

// ===========================================================================
// 强制（ForceVars / ReleaseForce / GetForces；服务端已实现）
// ===========================================================================
QWidget* DeviceManager::buildForcePage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* hint = new QLabel(
        tr("强制与\"状态\"页的写值不是一回事：写值只改这一格一次，下一拍程序的"
           "赋值或周期头的输入注入就把它覆盖；强制进运行期强制表，此后的程序"
           "赋值、输入注入、上位机写值一律被吞掉，值活到撤除为止"
           "（IEC 61131-5 的 force_variable / release_variable）。"
           "整包下载会清空强制表，在线修改保留。"), page);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    lay->addWidget(hint);

    m_forceFilter = new QLineEdit(page);
    m_forceFilter->setPlaceholderText(tr("按变量名过滤（空 = 全部）"));
    connect(m_forceFilter, &QLineEdit::textChanged,
            this, [this] { fillForceRows(); });
    lay->addWidget(m_forceFilter);

    m_forceVars = MakeTable({tr("变量"), tr("当前值"), tr("强制值"), tr("已强制")},
                            page);
    // 变量名列跟着内容走，其余三列 Stretch 也看得清
    m_forceVars->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::Interactive);
    m_forceVars->setColumnWidth(0, 220);
    m_forceVars->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_forceVars, &QTableWidget::customContextMenuRequested, this,
            [this](const QPoint& pos) { showRadixMenu(m_forceVars, pos); });
    lay->addWidget(m_forceVars, 1);

    auto* ops = new QHBoxLayout;
    m_forceValue = new QLineEdit(page);
    m_forceValue->setPlaceholderText(tr("强制值：1 / 0 / TRUE / FALSE / 数值 / 文本"));
    auto* forceBtn = new QPushButton(tr("强制选中"), page);
    auto* releaseBtn = new QPushButton(tr("撤强制选中"), page);
    auto* releaseAllBtn = new QPushButton(tr("撤全部强制"), page);
    auto* refreshBtn = new QPushButton(tr("刷新"), page);
    registerOp(forceBtn);
    registerOp(releaseBtn);
    registerOp(releaseAllBtn);
    registerOp(refreshBtn);
    ops->addWidget(m_forceValue, 1);
    ops->addWidget(forceBtn);
    ops->addWidget(releaseBtn);
    ops->addWidget(releaseAllBtn);
    ops->addWidget(refreshBtn);
    lay->addLayout(ops);

    m_forceHint = new QLabel(tr("—"), page);
    m_forceHint->setObjectName(QStringLiteral("hintLabel"));
    m_forceHint->setWordWrap(true);
    lay->addWidget(m_forceHint);

    connect(forceBtn, &QPushButton::clicked,
            this, &DeviceManager::forceSelected);
    connect(releaseBtn, &QPushButton::clicked,
            this, &DeviceManager::releaseSelected);
    connect(releaseAllBtn, &QPushButton::clicked,
            this, &DeviceManager::releaseAllForces);
    connect(refreshBtn, &QPushButton::clicked,
            this, &DeviceManager::refreshForces);
    return page;
}

void DeviceManager::refreshForces()
{
    if (!m_client.IsConnected() || m_forcesBusy) return;
    m_forcesBusy = true;
    // 两个请求：GetForces（谁被强制 + 权威显示文本）+ GetVars（全部变量的当前值）。
    // 嵌套发而不是串两轮 DeviceManager::refresh()：这页的数据只在"打开/操作时"
    // 才要，1s 轮询也走这条，两次请求的间隔对操作者无感。
    req(S(proto::Service::GetForces), {}, [this](const QJsonObject& r) {
        QJsonObject map;
        if (r.value(QStringLiteral("ok")).toBool()) {
            for (const auto& v : r.value(QStringLiteral("forces")).toArray()) {
                const QJsonObject f = v.toObject();
                map.insert(f.value(QStringLiteral("name")).toString(),
                           f.value(QStringLiteral("text")).toString());
            }
        }
        m_forceMap = map;
        req(S(proto::Service::GetVars), {}, [this](const QJsonObject& r2) {
            m_forcesBusy = false;
            m_forceVarsJson = r2.value(QStringLiteral("ok")).toBool()
                                  ? r2.value(QStringLiteral("vars")).toObject()
                                  : QJsonObject();
            fillForceRows();
            // 强制表变了 = 设备变量的显示也跟着变（调试面板的强制列、编辑器里的
            // 值芯片）：与状态页那份快照同一个信号，消费者不必各自去问
            emit varsSnapshotChanged();
        });
    });
}

void DeviceManager::fillForceRows()
{
    if (m_nav != nullptr && m_forceNavRow >= 0 && m_nav->currentRow() != m_forceNavRow) {
        m_forceTableDirty = true;
        return;
    }
    m_forceTableDirty = false;
    const QString filter = m_forceFilter->text().trimmed();
    QStringList names = m_forceVarsJson.keys();
    names.sort(Qt::CaseInsensitive);
    std::vector<QStringList> rows;
    rows.reserve(static_cast<std::size_t>(names.size()));
    for (const QString& n : names) {
        if (!filter.isEmpty() && !n.contains(filter, Qt::CaseInsensitive)) continue;
        const QString forced = RadixText(m_forceMap.value(n).toString());
        rows.push_back({n, ForceValueText(m_forceVarsJson.value(n)),
                        forced.isEmpty() ? QStringLiteral("—") : forced,
                        forced.isEmpty() ? QString() : tr("是")});
    }
    SetRows(m_forceVars, rows);
}

void DeviceManager::forceSelected()
{
    if (m_forceVars->currentRow() < 0 ||
        m_forceVars->item(m_forceVars->currentRow(), 0) == nullptr) {
        m_forceHint->setText(tr("先在表里选中一个变量"));
        return;
    }
    const QString name = m_forceVars->item(m_forceVars->currentRow(), 0)->text();
    const QString text = m_forceValue->text().trimmed();
    if (text.isEmpty()) {
        m_forceHint->setText(tr("先填要强制成的值"));
        return;
    }
    QJsonObject vars;
    vars[name] = ParseForceText(text);
    QJsonObject body;
    body[QStringLiteral("vars")] = vars;
    req(S(proto::Service::ForceVars), body, [this, name, text](const QJsonObject& r) {
        // 逐条被拒的原因在 skipped 里（applied==0 时服务端走错误码路径，
        // 也把 skipped 附在应答上，所以两条路径都从这个数组拿）
        const auto skipped = r.value(QStringLiteral("skipped")).toArray();
        if (!r.value(QStringLiteral("ok")).toBool()) {
            QString why = r.value(QStringLiteral("message")).toString();
            for (const auto& v : skipped) {
                const QJsonObject s = v.toObject();
                if (s.value(QStringLiteral("name")).toString() == name)
                    why = s.value(QStringLiteral("why")).toString();
            }
            m_forceHint->setText(tr("强制 %1 失败：%2").arg(name, why));
            return;
        }
        m_forceHint->setText(skipped.isEmpty()
                                 ? tr("已强制 %1 = %2（直到撤除）").arg(name, text)
                                 : tr("已强制 %1 = %2（%3 条被跳过）")
                                       .arg(name, text)
                                       .arg(skipped.size()));
        refreshForces();
    });
}

void DeviceManager::releaseSelected()
{
    if (m_forceVars->currentRow() < 0 ||
        m_forceVars->item(m_forceVars->currentRow(), 0) == nullptr) {
        m_forceHint->setText(tr("先在表里选中一个变量"));
        return;
    }
    const QString name = m_forceVars->item(m_forceVars->currentRow(), 0)->text();
    QJsonObject body;
    body[QStringLiteral("names")] = QJsonArray{name};
    req(S(proto::Service::ReleaseForce), body,
        [this, name](const QJsonObject& r) {
            if (!r.value(QStringLiteral("ok")).toBool()) {
                m_forceHint->setText(tr("撤强制失败：%1")
                                         .arg(r.value(QStringLiteral("message"))
                                                  .toString()));
                return;
            }
            const int released = r.value(QStringLiteral("released")).toInt();
            m_forceHint->setText(released > 0
                                     ? tr("已撤除 %1 的强制（值由下一拍的输入注入与"
                                          "程序执行带回）").arg(name)
                                      : tr("%1 本来就没有被强制").arg(name));
            refreshForces();
        });
}

void DeviceManager::releaseAllForces()
{
    QJsonObject body;
    body[QStringLiteral("all")] = true;
    req(S(proto::Service::ReleaseForce), body, [this](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            m_forceHint->setText(tr("撤全部失败：%1")
                                     .arg(r.value(QStringLiteral("message"))
                                              .toString()));
            return;
        }
        m_forceHint->setText(tr("已撤除 %1 处强制")
                                 .arg(r.value(QStringLiteral("released")).toInt()));
        refreshForces();
    });
}

// ===========================================================================
// 程序（整包下载 full / 在线修改 change；待 runtime 提供 Download 服务）
// ===========================================================================
QWidget* DeviceManager::buildProgramPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* hint = new QLabel(
        tr("整包下发 .ldproj 工程文本（ProjectDoc format 3），对应 CODESYS 的"
           "Download / Online Change 两个入口：\n"
           "· 完整下载：先停机再装载，装载失败保持停机并逐条带回诊断，成功后才"
           "恢复运行，并清空强制表；\n"
           "· 在线修改：编译与组态校验在运行之外完成，只在周期边界换入 —— 扫描"
           "线程最多被冻结一个基周期，程序不重启：同名变量保留现值，强制表保留，"
           "输出与轴状态不中断。IO / 记忆区 / 网络 / EtherCAT / 任务表与当前装载"
           "不一致时被拒绝，要改这些只能完整下载。"), page);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    lay->addWidget(hint);

    auto* g = new QGroupBox(tr("工程文件"), page);
    auto* gl = new QVBoxLayout(g);

    auto* row = new QHBoxLayout;
    auto* browse = new QPushButton(tr("选择 .ldproj…"), g);
    registerOp(browse);
    m_progFile = new QLabel(tr("尚未选择文件"), g);
    m_progFile->setObjectName(QStringLiteral("hintLabel"));
    m_progFile->setTextInteractionFlags(Qt::TextSelectableByMouse);
    row->addWidget(browse);
    row->addWidget(m_progFile, 1);
    gl->addLayout(row);

    m_dlFull = new QRadioButton(tr("完整下载（停机重装，清强制）"), g);
    m_dlChange = new QRadioButton(tr("在线修改（不打断运行，保留强制）"), g);
    m_dlFull->setChecked(true);
    gl->addWidget(m_dlFull);
    gl->addWidget(m_dlChange);

    m_dlBtn = new QPushButton(tr("下载到设备"), g);
    registerOp(m_dlBtn);
    connect(m_dlBtn, &QPushButton::clicked, this,
            [this] { downloadProgram(m_dlChange->isChecked()); });
    gl->addWidget(m_dlBtn, 0, Qt::AlignLeft);

    m_dlHint = new QLabel(tr("—"), g);
    m_dlHint->setObjectName(QStringLiteral("hintLabel"));
    m_dlHint->setWordWrap(true);
    gl->addWidget(m_dlHint);
    gl->addStretch();
    lay->addWidget(g, 1);

    connect(browse, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getOpenFileName(
            this, tr("选择工程文件"), QString(),
            tr("Ladder 工程文件 (*.ldproj)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QMessageBox::warning(this, tr("打开失败"),
                                 tr("无法读取文件：%1").arg(path));
            return;
        }
        const QString text = QString::fromUtf8(f.readAll());
        // 工程文本是单对象 JSON（ProjectDoc::SaveToString）。格式不对就别发：
        // 服务端会整体拒绝，但让用户在点击下载前就看到更省事
        if (!text.trimmed().startsWith(QLatin1Char('{'))) {
            QMessageBox::warning(this, tr("不是工程文件"),
                                 tr("%1 不是 .ldproj 工程文本（应为 JSON 对象）")
                                     .arg(QFileInfo(path).fileName()));
            return;
        }
        m_dlPath = path;
        m_dlText = text;
        m_progFile->setText(tr("%1（%2 KB）")
                                .arg(QFileInfo(path).fileName())
                                .arg(text.size() / 1024.0, 0, 'f', 1));
        m_dlHint->setText(tr("已读取，选好模式后点\"下载到设备\""));
    });
    return page;
}

bool DeviceManager::DownloadProjectText(const QString& text, bool onlineChange,
                                        QString* why)
{
    if (!m_client.IsConnected()) {
        if (why != nullptr)
            *why = tr("未连接设备：先在设备管理器「通信设置」页连接 runtime。");
        return false;
    }
    if (text.trimmed().isEmpty()) {
        if (why != nullptr)
            *why = tr("工程文本为空：请先保存工程再下载。");
        return false;
    }
    // 「程序」页的"选择 .ldproj…"是给用户手挑别处文件用的；菜单这条下发的是
    // 当前工程。两处显示必须跟着改，否则页面上还写着旧文件名、实际下发的却是
    // 另一份，出了问题根本查不到是哪一次下载。
    m_dlText = text;
    m_progFile->setText(tr("当前工程（%1 KB）")
                            .arg(text.size() / 1024.0, 0, 'f', 1));
    (onlineChange ? m_dlChange : m_dlFull)->setChecked(true);
    downloadProgram(onlineChange);
    return true;
}

void DeviceManager::ClearPersistentData()
{
    if (!m_client.IsConnected()) {
        emit persistentCleared(
            false, tr("未连接设备：先在设备管理器「通信设置」页连接 runtime 后重试。"));
        return;
    }
    req(S(proto::Service::ClearPersistent), QJsonObject(), [this](const QJsonObject& r) {
        if (!requireOk(tr("清除保持数据"), r)) {
            emit persistentCleared(false, tr("清除保持数据失败（原因见弹窗）"));
            return;
        }
        const int n = r.value(QStringLiteral("cleared")).toInt();
        // 内存槽清了但落盘文件删不掉时服务端会带回 warning：这种"半清"必须说出来，
        // 否则下次上电又会读回旧值，用户会以为清除没生效
        const QString warn = r.value(QStringLiteral("warning")).toString();
        emit persistentCleared(
            true,
            tr("已清除保持数据：%1 个 PERSISTENT 变量归声明初值，落盘文件已删除").arg(n) +
                (warn.isEmpty() ? QString() : tr("（⚠ %1）").arg(warn)));
    });
}

//-----------------------------------------------------------------------------
// 在线调试（LA1 0x0090-0x0092）：本类只做收发，不判语义
//
// 断点位置是 (seg,pc) 而不是源码行：运行期的 IrOp 没有行字段，"行号 ↔ Op"的映射
// 只在上位机的编译产物里（见 DeviceProtocol.hpp 的说明）。所以"哪些行要变成哪些
// (seg,pc)"由 EditorWindow 换算后传进来，这里不碰。
//-----------------------------------------------------------------------------
bool DeviceManager::HasCapability(const QString& name) const
{
    const QJsonArray caps = m_hello.value(QStringLiteral("capabilities")).toArray();
    for (const QJsonValue& v : caps)
        if (v.toString() == name) return true;
    return false;
}

void DeviceManager::DebugSetBreakpoints(const QJsonArray& bps, DebugReply done)
{
    // 整批替换（空数组 = 清断点）：不做增量 —— 编辑器侧的断点表本来就是一整份，
    // 增量下发还要在两端各维护一份差异，出错时无法判断谁对。
    QJsonObject body;
    body.insert(QStringLiteral("bps"), bps);
    req(S(proto::Service::SetBreakpoints), body, std::move(done));
}

void DeviceManager::DebugControl(const QString& cmd, DebugReply done)
{
    QJsonObject body;
    body.insert(QStringLiteral("cmd"), cmd);
    req(S(proto::Service::DebugControl), body, std::move(done));
}

void DeviceManager::QueryDebugStatus(DebugReply done)
{
    req(S(proto::Service::GetDebugStatus), QJsonObject(), std::move(done));
}

//-----------------------------------------------------------------------------
// 写值 / 强制（编辑器侧的"改值"入口用它；强制页是本类的自用界面，两处同一套请求）
//-----------------------------------------------------------------------------
QJsonValue DeviceValueFromText(const QString& text)
{
    return ParseForceText(text);
}

bool AlarmGroupMatches(const QString& rowGroup, const QString& want)
{
    if (want == QLatin1String("__all")) return true;
    if (want == QLatin1String("__none")) return rowGroup.isEmpty();
    return !rowGroup.isEmpty() &&
           rowGroup.compare(want, Qt::CaseInsensitive) == 0;
}

QJsonArray FinalizeMessageTexts(const QJsonArray& entries)
{
    // 只改 text：seq/level/source 等字段原样带回（分页与过滤按它们走）
    QJsonArray out = entries;
    for (int i = 0; i < out.size(); ++i) {
        QJsonObject o = out.at(i).toObject();
        o[QStringLiteral("text")] =
            DiagI18n::Translate(o.value(QStringLiteral("text")).toString());
        out[i] = o;
    }
    return out;
}

namespace {
QString CsvCell(const QString& s)
{
    const bool quoted = s.contains(QLatin1Char(',')) || s.contains(QLatin1Char('"')) ||
                        s.contains(QLatin1Char('\n')) || s.contains(QLatin1Char('\r'));
    QString out = s;
    out.replace(QLatin1Char('"'), QStringLiteral("\"\""));
    return quoted ? QLatin1Char('"') + out + QLatin1Char('"') : out;
}
}  // namespace

QJsonArray FilterAlarmEventsByTime(const QJsonArray& events, const QDateTime& from,
                                   const QDateTime& to)
{
    QJsonArray kept;
    for (const QJsonValue& v : events) {
        const QString stamp = v.toObject().value(QStringLiteral("wallClock")).toString();
        const QDateTime t = QDateTime::fromString(stamp, QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
        if (!t.isValid()) continue;         // 没时间戳的行不冒充"在范围内"
        if (from.isValid() && t < from) continue;
        if (to.isValid() && t > to) continue;
        kept.append(v);
    }
    return kept;
}

QString AlarmHistoryToCsv(const QJsonArray& events, bool formatted,
                          const AlarmCsvOptions& opt)
{
    const QString sep = opt.sep.isEmpty() ? QStringLiteral(",") : opt.sep;
    QString csv = QChar(0xFEFF);
    const QStringList hdr = formatted
        ? QStringList{QObject::tr("时间"), QObject::tr("事件"), QObject::tr("名称"),
                      QObject::tr("等级"), QObject::tr("优先级"), QObject::tr("值"),
                      QObject::tr("确认用户"), QObject::tr("确认评论"), QObject::tr("消息")}
        : QStringList{QStringLiteral("Timestamp"), QStringLiteral("Event"), QStringLiteral("Name"),
                      QStringLiteral("Class"), QStringLiteral("Priority"), QStringLiteral("UptimeMs"),
                      QStringLiteral("Value"), QStringLiteral("AckUser"), QStringLiteral("AckComment"),
                      QStringLiteral("Message")};
    csv += hdr.join(sep) + QStringLiteral("\r\n");
    const QString dtFmt = opt.dateFormat + QLatin1Char(' ') + opt.timeFormat;
    for (const QJsonValue& v : events) {
        const QJsonObject e = v.toObject();
        QString stamp = e.value(QStringLiteral("wallClock")).toString();
        if (!stamp.isEmpty() && (!opt.dateFormat.isEmpty() || !opt.timeFormat.isEmpty())) {
            const QDateTime dt = QDateTime::fromString(stamp, QStringLiteral("yyyy-MM-dd HH:mm:ss.zzz"));
            if (dt.isValid()) stamp = dt.toString(dtFmt.trimmed());
        }
        const QString uptime = QString::number(qint64(e.value(QStringLiteral("uptimeMs")).toDouble()));
        const QString kind = e.value(QStringLiteral("event")).toString();
        const QString value =
            e.contains(QStringLiteral("value"))
                ? QLocale::c().toString(e.value(QStringLiteral("value")).toDouble(), 'g',
                                        std::clamp(opt.realPrecision, 1, 15))
                : QString();
        const QString prio = e.contains(QStringLiteral("priority"))
                                 ? QString::number(e.value(QStringLiteral("priority")).toInt())
                                 : QString();
        QString timeCell;
        QString kindCell;
        if (formatted) {
            timeCell = !stamp.isEmpty() ? stamp : uptime;
            kindCell = kind == QLatin1String("raised")   ? QObject::tr("报警发生")
                       : kind == QLatin1String("cleared") ? QObject::tr("已恢复")
                       : kind == QLatin1String("ack")     ? QObject::tr("已确认")
                       : kind == QLatin1String("autoack") ? QObject::tr("上级自动确认")
                                                           : kind;
        } else {
            timeCell = stamp;
            kindCell = kind;
        }
        QStringList cols;
        cols << timeCell << kindCell << e.value(QStringLiteral("name")).toString()
             << e.value(QStringLiteral("class")).toString() << prio;
        if (!formatted) cols << uptime;
        cols << value
             << e.value(QStringLiteral("ackUser")).toString()
             << e.value(QStringLiteral("ackComment")).toString()
             << e.value(QStringLiteral("message")).toString();
        QStringList cells;
        for (const QString& c : cols) cells << CsvCell(c);
        csv += cells.join(sep) + QStringLiteral("\r\n");
    }
    return csv;
}

void DeviceManager::RequestVars(const QStringList& names, VarsReadDone done)
{
    if (!m_client.IsConnected()) {
        if (done) done(false, QJsonObject(), tr("未连接设备"));
        return;
    }
    QJsonObject body;
    if (!names.isEmpty()) {
        QJsonArray arr;
        for (const QString& n : names) arr.append(n);
        body.insert(QStringLiteral("names"), arr);
    }
    req(S(proto::Service::GetVars), body, [done](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            if (done)
                done(false, QJsonObject(), r.value(QStringLiteral("message")).toString());
            return;
        }
        if (done) done(true, r.value(QStringLiteral("vars")).toObject(), QString());
    });
}

void DeviceManager::RequestAlarms(int maxEvents, const QString& language,
                                  AlarmsReadDone done)
{
    if (!m_client.IsConnected()) {
        if (done) done(false, QJsonObject(), tr("未连接设备"));
        return;
    }
    QJsonObject body;
    body.insert(QStringLiteral("maxEvents"), maxEvents);
    if (!language.isEmpty()) body.insert(QStringLiteral("lang"), language);
    req(S(proto::Service::GetAlarms), body, [done](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            if (done)
                done(false, QJsonObject(), r.value(QStringLiteral("message")).toString());
            return;
        }
        if (done) done(true, r, QString());
    });
}

void DeviceManager::RequestAckAlarms(const QStringList& names, bool all,
                                    AckAlarmsDone done)
{
    if (!all && names.isEmpty()) {
        if (done) done(false, 0, QStringList(), QStringList(), tr("没有指定要确认的报警"));
        return;
    }
    if (!m_client.IsConnected()) {
        if (done) done(false, 0, QStringList(), QStringList(), tr("未连接设备"));
        return;
    }
    QJsonObject body;
    if (all) {
        body.insert(QStringLiteral("all"), true);
    } else {
        QJsonArray arr;
        for (const QString& n : names) arr.append(n);
        body.insert(QStringLiteral("names"), arr);
    }
    req(S(proto::Service::AckAlarms), body, [done](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            if (done)
                done(false, 0, QStringList(), QStringList(),
                     r.value(QStringLiteral("message")).toString());
            return;
        }
        QStringList unknown;
        for (const auto& v : r.value(QStringLiteral("unknown")).toArray())
            unknown << v.toString();
        // 按类权限拒绝的报警名：设备服务把"确认成功"和"被拒"放在同一个回包里，
        // 调用方必须把它们分开说出来，否则现场只看到"确认了 0 条"。
        QStringList denied;
        for (const auto& v : r.value(QStringLiteral("denied")).toArray())
            denied << v.toString();
        if (done) done(true, r.value(QStringLiteral("acked")).toInt(), unknown, denied,
                       QString());
    });
}

void DeviceManager::RequestSetVars(const QJsonObject& vars, VarsWriteDone done)
{
    if (!m_client.IsConnected()) {
        if (done) done(false, tr("未连接设备"));
        return;
    }
    QJsonObject body;
    body.insert(QStringLiteral("vars"), vars);
    req(S(proto::Service::SetVars), body, [done](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            if (done) done(false, r.value(QStringLiteral("message")).toString());
            return;
        }
        QJsonArray skipped = r.value(QStringLiteral("skipped")).toArray();
        QString note = tr("已写入 %1 个变量").arg(r.value(QStringLiteral("applied")).toInt());
        if (!skipped.isEmpty()) {
            QStringList names;
            for (const auto& v : skipped) names << v.toString();
            note += tr("；设备上没有这些变量：%1").arg(names.join(QStringLiteral(", ")));
        }
        if (done) done(true, note);
    });
}

void DeviceManager::RequestForce(const QString& name, const QString& valueText,
                                ForceDone done)
{
    QJsonObject vars;
    vars.insert(name, ParseForceText(valueText));
    QJsonObject body;
    body.insert(QStringLiteral("vars"), vars);
    req(S(proto::Service::ForceVars), body, [this, name, done](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            // 逐条被拒的原因在 skipped 里（applied==0 时服务端走错误码路径，也把
            // skipped 附在应答上，所以两条路径都从这个数组拿）
            QString why = r.value(QStringLiteral("message")).toString();
            for (const auto& v : r.value(QStringLiteral("skipped")).toArray()) {
                const QJsonObject s = v.toObject();
                if (s.value(QStringLiteral("name")).toString() == name)
                    why = s.value(QStringLiteral("why")).toString();
            }
            if (done) done(false, why);
            return;
        }
        // 成功即刷新一次：强制标记（GetForces）要立刻跟着变，不能等下一轮 1s 轮询
        refreshForces();
        if (done) done(true, QString());
    });
}

void DeviceManager::RequestReleaseForce(const QString& name, ForceDone done)
{
    QJsonObject body;
    body.insert(QStringLiteral("names"), QJsonArray{name});
    req(S(proto::Service::ReleaseForce), body, [this, done](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            if (done) done(false, r.value(QStringLiteral("message")).toString());
            return;
        }
        const int released = r.value(QStringLiteral("released")).toInt();
        refreshForces();
        if (done)
            done(released > 0,
                 released > 0 ? QString() : tr("该变量本来就没有被强制"));
    });
}

void DeviceManager::RequestReleaseAllForces(ForceDone done)
{
    QJsonObject body;
    body.insert(QStringLiteral("all"), true);
    req(S(proto::Service::ReleaseForce), body, [this, done](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            if (done) done(false, r.value(QStringLiteral("message")).toString());
            return;
        }
        const int released = r.value(QStringLiteral("released")).toInt();
        refreshForces();
        if (done) done(true, QString::number(released));
    });
}

void DeviceManager::downloadProgram(bool onlineChange)
{
    if (!m_client.IsConnected()) return;
    if (m_dlText.isEmpty()) {
        m_dlHint->setText(tr("先选择 .ldproj 文件"));
        return;
    }
    QJsonObject body;
    body[QStringLiteral("mode")] =
        onlineChange ? QStringLiteral("change") : QStringLiteral("full");
    body[QStringLiteral("text")] = m_dlText;
    m_dlBtn->setEnabled(false);
    m_dlHint->setText(onlineChange
                          ? tr("正在编译并换入（编译在运行之外进行，可继续监控）…")
                          : tr("正在停机装载（装载成功后自动恢复运行）…"));
    // 整包编译在 runtime 侧做，大工程可能数秒：超时放到 60s（普通请求 4s）
    req(S(proto::Service::Download), body,
        [this, onlineChange](const QJsonObject& r) {
            onDownloadReply(r, onlineChange);
        },
        60000);
}

void DeviceManager::onDownloadReply(const QJsonObject& r, bool onlineChange)
{
    m_dlBtn->setEnabled(m_client.IsConnected());
    if (!requireOk(onlineChange ? tr("在线修改") : tr("完整下载"), r)) {
        // 编译/组态诊断逐条弹出：只给一句 message 的话，"哪一行错了、
        // 是不是组态不让在线改"都得靠猜
        const QStringList diags = [&r] {
            QStringList lines;
            for (const auto& v : r.value(QStringLiteral("diags")).toArray())
                lines << v.toString();
            return lines;
        }();
        if (!diags.isEmpty())
            QMessageBox::warning(
                this, onlineChange ? tr("在线修改被拒绝") : tr("下载失败"),
                tr("设备回带了 %1 条诊断：\n%2")
                    .arg(diags.size())
                    .arg(diags.join(QStringLiteral("\n"))));
        emit downloadFinished(false, QString());
        return;
    }
    const QString compile = QString::number(r.value("compileMs").toDouble(), 'f', 0);
    QString summary = tr("已%1 %2 · 状态 %3 · 编译 %4 ms")
                          .arg(onlineChange ? tr("在线换入") : tr("下载"),
                               r.value(QStringLiteral("name")).toString(),
                               r.value(QStringLiteral("state")).toString(), compile);
    if (onlineChange)
        summary += tr(" · 换入耗时 %1 ms")
                       .arg(QString::number(r.value("switchMs").toDouble(), 'f', 2));
    m_dlHint->setText(summary);
    // 装载的工程换了：应用页 / 状态页 / 强制页的数据全部重拉（变量表可能变了，
    // 强制表也被 full 清空）
    refreshApp();
    pollState();
    emit downloadFinished(true, summary);
}

// ===========================================================================
// 源代码 / 可运行程序（GetSrc 0x0018 / GetProg 0x0019）
// ===========================================================================
QWidget* DeviceManager::buildSourcePage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* hint = new QLabel(
        tr("两类文件，都走同一条装载路径（Download 0x0017 下发的文本）：\n"
           "· 代码（整个工程）：全部 POU 源码 + 变量表 + 组态，设备上要编译后才能跑；\n"
           "· 可运行程序：只有执行段（IR）+ 组态，没有源码，装载时不经过编译器，"
           "起得更快 —— 设备侧按解释或原生直接执行它。\n"
           "下载到设备请用\"程序\"页（选好文件后完整下载 / 在线修改）。"), page);
    hint->setObjectName(QStringLiteral("hintLabel"));
    hint->setWordWrap(true);
    lay->addWidget(hint);

    auto* row = new QHBoxLayout;
    m_srcBtn = new QPushButton(tr("从设备取回代码（整个工程）"), page);
    registerOp(m_srcBtn);
    m_progBtn = new QPushButton(tr("从设备上载可运行程序"), page);
    registerOp(m_progBtn);
    m_srcSave = new QPushButton(tr("另存为…"), page);
    registerOp(m_srcSave);
    m_srcToProg = new QPushButton(tr("把当前程序文件下载回设备"), page);
    registerOp(m_srcToProg);
    row->addWidget(m_srcBtn);
    row->addWidget(m_progBtn);
    row->addWidget(m_srcSave);
    row->addWidget(m_srcToProg);
    row->addStretch();
    lay->addLayout(row);

    m_srcView = new QPlainTextEdit(page);
    m_srcView->setReadOnly(true);
    m_srcView->setLineWrapMode(QPlainTextEdit::NoWrap);
    m_srcView->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    lay->addWidget(m_srcView, 1);

    m_srcHint = new QLabel(tr("—"), page);
    m_srcHint->setObjectName(QStringLiteral("hintLabel"));
    m_srcHint->setWordWrap(true);
    lay->addWidget(m_srcHint);

    connect(m_srcBtn, &QPushButton::clicked, this, [this] { fetchSource(); });
    connect(m_progBtn, &QPushButton::clicked, this, [this] { fetchProgram(); });
    connect(m_srcSave, &QPushButton::clicked, this, [this] { saveFetchedText(); });
    connect(m_srcToProg, &QPushButton::clicked, this, [this] {
        if (m_srcText.isEmpty()) {
            m_srcHint->setText(tr("先上载一个可运行程序文件"));
            return;
        }
        if (!m_srcIsProgram) {
            m_srcHint->setText(tr("当前窗口里是工程代码，下载请用\"程序\"页"));
            return;
        }
        QJsonObject body;
        body[QStringLiteral("mode")] = QStringLiteral("full");
        body[QStringLiteral("text")] = m_srcText;
        m_srcToProg->setEnabled(false);
        m_srcHint->setText(tr("正在停机装载（成功后自动恢复运行）…"));
        req(S(proto::Service::Download), body,
            [this](const QJsonObject& r) { onDownloadReply(r, false); },
            60000);
    });
    return page;
}

void DeviceManager::fetchSource()
{
    if (!m_client.IsConnected()) return;
    m_srcBtn->setEnabled(false);
    m_progBtn->setEnabled(false);
    m_srcHint->setText(tr("正在从设备取回工程源代码…"));
    req(S(proto::Service::GetSrc), QJsonObject(),
        [this](const QJsonObject& r) { onFetchReply(r, false); },
        60000);
}

void DeviceManager::fetchProgram()
{
    if (!m_client.IsConnected()) return;
    m_srcBtn->setEnabled(false);
    m_progBtn->setEnabled(false);
    m_srcHint->setText(tr("正在从设备上载可运行程序…"));
    req(S(proto::Service::GetProg), QJsonObject(),
        [this](const QJsonObject& r) { onFetchReply(r, true); },
        60000);
}

void DeviceManager::onFetchReply(const QJsonObject& r, bool programFile)
{
    m_srcBtn->setEnabled(m_client.IsConnected());
    m_progBtn->setEnabled(m_client.IsConnected());
    if (!requireOk(programFile ? tr("上载可运行程序") : tr("取回工程代码"), r)) {
        m_srcHint->setText(tr("取回失败（见上方错误信息）"));
        return;
    }
    m_srcText = r.value(QStringLiteral("text")).toString();
    m_srcName = r.value(QStringLiteral("name")).toString();
    m_srcIsProgram = programFile;
    m_srcView->setPlainText(m_srcText);
    const double kb = r.value(QStringLiteral("bytes")).toDouble() / 1024.0;
    m_srcHint->setText(tr("已取回 %1（%2 KB）· 设备侧路径 %3 · 点\"另存为…\"保存，"
                          "或经\"程序\"页下载回设备")
                           .arg(programFile ? tr("可运行程序") : tr("工程代码"))
                           .arg(kb, 0, 'f', 1)
                           .arg(r.value(QStringLiteral("path")).toString()));
}

void DeviceManager::saveFetchedText()
{
    if (m_srcText.isEmpty()) {
        m_srcHint->setText(tr("窗口里还没有内容：先取回代码或上载可运行程序"));
        return;
    }
    const QString suggest = m_srcName.isEmpty()
                                ? QString()
                                : QFileInfo(m_srcName).completeBaseName() +
                                      (m_srcIsProgram ? QStringLiteral(".ldapp")
                                                      : QStringLiteral(".ldproj"));
    const QString path = QFileDialog::getSaveFileName(
        this, tr("另存为"), suggest,
        m_srcIsProgram ? tr("可运行程序文件 (*.ldapp);;全部文件 (*)")
                       : tr("Ladder 工程文件 (*.ldproj);;全部文件 (*)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("保存失败"), tr("无法写入文件：%1").arg(path));
        return;
    }
    const qint64 written = f.write(m_srcText.toUtf8());
    f.close();
    if (written != static_cast<qint64>(m_srcText.toUtf8().size())) {
        QMessageBox::warning(this, tr("保存失败"), tr("写入不完整：%1").arg(path));
        return;
    }
    m_srcHint->setText(tr("已保存到 %1").arg(path));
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
    auto* scanBtn = new QPushButton(tr("扫描网段…"), g);
    scanBtn->setObjectName(QStringLiteral("scanSubnet"));
    scanBtn->setToolTip(tr("逐个地址发一次握手（LA1 Hello），把回话的控制器列出来；"
                           "不用知道 IP 就能找到它"));
    m_connState = new QLabel(tr("未连接"), g);
    m_connState->setObjectName(QStringLiteral("hintLabel"));
    row->addWidget(m_connectBtn);
    row->addWidget(scanBtn);
    row->addSpacing(12);
    row->addWidget(m_connState, 1);
    form->addRow(row);
    connect(scanBtn, &QPushButton::clicked, this, [this] { emit scanRequested(); });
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
// 对侧「日志」选项卡的口径（官方帮助页，见 docs 的 E2）：
//   列   = 成分 / 时间戳 / 严重性 / 描述（点列标题按该列排序）
//   控件 = 刷新；成分下拉（含 <所有组件>）；五个严重性按钮，每个同时显示该档条数，
//          点掉即屏蔽、再点恢复；"在消息中搜索"+ 命中高亮 + 跳到下一个/上一个；
//          上/下页（更新的/较旧的消息）与跳到最新；自动滚动；保存当前显示的日志事件。
// editor 不链接 runtime 头（LogLevel 在 RuntimeEngine.h 里），所以档位数值按协议
// 口径在这里写死一份；device_server_test 有一条判据钉住"按钮顺序 = 服务端档位"。
namespace {
struct LogLevelInfo {
    int level;          // LogLevel 数值：调试0 信息1 警告2 错误3 例外4
    const char* name;   // QT_TR_NOOP 文本，用时再 tr()
};
// 显示顺序照抄对侧按钮顺序：警告 / 错误 / 例外 / 信息 / 调试
const LogLevelInfo kLogLevels[5] = {
    {2, QT_TR_NOOP("警告")},
    {3, QT_TR_NOOP("错误")},
    {4, QT_TR_NOOP("例外")},
    {1, QT_TR_NOOP("信息")},
    {0, QT_TR_NOOP("调试")},
};
constexpr int kLogPageSize = 200;   // 一页 200 条（对侧也是分页看，不是全量铺屏）
}  // namespace

QString DeviceManager::logLevelName(int level) const
{
    for (const auto& li : kLogLevels)
        if (li.level == level) return tr(li.name);
    return QStringLiteral("?");
}

int DeviceManager::logPageSize() const { return kLogPageSize; }

QWidget* DeviceManager::buildLogPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("runtime 运行日志"), page);
    auto* gl = new QVBoxLayout(g);

    // ---- 严重性开关：五档，每档带条数 ----
    // 用逐档勾选而不是"≥ 某级"的阈值：对侧就是点掉一档屏蔽那一档（E2），
    // 而且阈值表达不了"只看错误+信息、把警告关掉"这种不连续组合。
    auto* filt = new QHBoxLayout;
    filt->addWidget(new QLabel(tr("严重性"), g));
    for (int i = 0; i < 5; ++i) {
        auto* b = new QPushButton(tr(kLogLevels[i].name), g);
        b->setCheckable(true);
        b->setChecked(true);            // 全勾 = 不屏蔽
        b->setToolTip(tr("点掉即屏蔽这一档，再点恢复"));
        b->setMinimumWidth(84);
        m_logLevelBtn[i] = b;
        filt->addWidget(b);
        connect(b, &QPushButton::toggled, this, [this] { refreshLog(); });
    }

    // ---- 成分下拉（<所有组件> = 不过滤）----
    filt->addSpacing(12);
    filt->addWidget(new QLabel(tr("成分"), g));
    m_logSource = new QComboBox(g);
    m_logSource->setMinimumWidth(140);
    m_logSource->addItem(tr("<所有组件>"), QString());
    connect(m_logSource, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { refreshLog(); });
    filt->addWidget(m_logSource);
    filt->addStretch();
    gl->addLayout(filt);

    // ---- 搜索 + 自动滚动 ----
    auto* searchRow = new QHBoxLayout;
    m_logSearch = new QLineEdit(g);
    m_logSearch->setPlaceholderText(tr("在消息中搜索"));
    m_logSearch->setClearButtonEnabled(true);
    m_logPrevHit = new QPushButton(tr("上一个"), g);
    m_logNextHit = new QPushButton(tr("下一个"), g);
    m_logAutoScroll = new QCheckBox(tr("自动滚动"), g);
    m_logAutoScroll->setChecked(true);
    m_logAutoScroll->setToolTip(tr("刷新后自动滚到最新一条"));
    searchRow->addWidget(m_logSearch, 1);
    searchRow->addWidget(m_logPrevHit);
    searchRow->addWidget(m_logNextHit);
    searchRow->addSpacing(12);
    searchRow->addWidget(m_logAutoScroll);
    gl->addLayout(searchRow);

    // ---- 表格：成分 / 时间戳 / 严重性 / 描述 ----
    m_log = new QTableWidget(0, 4, g);
    m_log->setHorizontalHeaderLabels(
        {tr("成分"), tr("时间戳"), tr("严重性"), tr("描述")});
    m_log->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_log->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_log->setSelectionMode(QAbstractItemView::SingleSelection);
    m_log->setAlternatingRowColors(true);
    m_log->verticalHeader()->setVisible(false);
    m_log->horizontalHeader()->setStretchLastSection(true);
    m_log->setColumnWidth(0, 130);
    m_log->setColumnWidth(1, 190);
    m_log->setColumnWidth(2, 90);
    m_log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    gl->addWidget(m_log, 1);

    // 点列标题按该列排序（对侧同一行为）。默认不排序：日志的时间顺序本身有意义。
    connect(m_log->horizontalHeader(), &QHeaderView::sectionClicked, this,
            [this](int col) {
                const bool asc = m_logSortAsc;
                m_log->sortItems(col, asc ? Qt::AscendingOrder : Qt::DescendingOrder);
                m_logSortAsc = !asc;
            });

    connect(m_logSearch, &QLineEdit::textChanged, this,
            [this](const QString&) { renderLogPage(); });
    connect(m_logNextHit, &QPushButton::clicked, this, [this] { stepLogHit(false); });
    connect(m_logPrevHit, &QPushButton::clicked, this, [this] { stepLogHit(true); });

    // ---- 分页 / 自动刷新 / 保存 ----
    auto* btns = new QHBoxLayout;
    auto* refresh = new QPushButton(tr("刷新"), g);
    m_logOlder = new QPushButton(tr("较旧"), g);
    m_logNewer = new QPushButton(tr("较新"), g);
    m_logLatest = new QPushButton(tr("跳到最新"), g);
    m_logAutoRefresh = new QCheckBox(tr("自动刷新"), g);
    m_logPageInfo = new QLabel(g);
    auto* save = new QPushButton(tr("保存..."), g);
    auto* clear = new QPushButton(tr("清空显示"), g);
    registerOp(refresh);
    registerOp(m_logOlder);
    registerOp(m_logNewer);
    registerOp(m_logLatest);
    btns->addWidget(refresh);
    btns->addWidget(m_logOlder);
    btns->addWidget(m_logNewer);
    btns->addWidget(m_logLatest);
    btns->addWidget(m_logAutoRefresh);
    btns->addWidget(save);
    btns->addWidget(clear);
    btns->addSpacing(12);
    btns->addWidget(m_logPageInfo, 1);
    gl->addLayout(btns);

    connect(refresh, &QPushButton::clicked, this, &DeviceManager::refreshLog);
    connect(m_logOlder, &QPushButton::clicked, this, [this] { fetchLog(true); });
    connect(m_logNewer, &QPushButton::clicked, this, [this] {
        m_logOffset = std::max(0, m_logOffset - kLogPageSize);
        renderLogPage();
        if (m_logAutoScroll->isChecked()) m_log->scrollToBottom();
    });
    connect(m_logLatest, &QPushButton::clicked, this, [this] {
        m_logOffset = 0;
        refreshLog();               // 重拉最新一页（缓冲可能已经翻过去了）
        m_log->scrollToBottom();
    });
    connect(save, &QPushButton::clicked, this, &DeviceManager::saveLogToFile);
    connect(clear, &QPushButton::clicked, this, [this] {
        m_logRows.clear();
        m_logOffset = 0;
        renderLogPage();
    });

    // 自动刷新节拍：只在"停在最新一页"时重拉，否则会把用户正在看的旧页顶掉
    m_logTimer = new QTimer(this);
    m_logTimer->setInterval(2000);
    connect(m_logTimer, &QTimer::timeout, this, [this] {
        if (!isVisible() || !m_logAutoRefresh->isVisible()) return;
        if (!m_logAutoRefresh->isChecked() || !m_client.IsConnected()) return;
        if (m_logOffset != 0) return;
        refreshLog();
    });
    m_logTimer->start();

    // ---- 日志落盘 + 缓冲条数 ----
    // 写下去设备立即生效（ApplySettingsToEngine 同"出错停机"那条通道）。命名与
    // 轮转是中性方案：<prefix>.log 写满 → .log.1 → …，超出份数丢最旧；CODESYS 的
    // %占位符文件名模式要等实机取证 E3，这里不猜。默认关 —— 落盘是"多留一份历史"。
    auto* fileGrp = new QGroupBox(tr("写到文件"), g);
    auto* fl = new QGridLayout(fileGrp);
    m_logToFile = new QCheckBox(tr("启用（重启后仍可回看）"), fileGrp);
    m_logDir = new QLineEdit(fileGrp);
    m_logDir->setPlaceholderText(tr("空 = runtime 工作目录"));
    m_logMaxKb = new QSpinBox(fileGrp);
    m_logMaxKb->setRange(0, 1024 * 1024);
    m_logMaxKb->setSuffix(QStringLiteral(" KB"));
    m_logMaxKb->setSpecialValueText(tr("不按大小轮转"));
    m_logMaxFiles = new QSpinBox(fileGrp);
    m_logMaxFiles->setRange(1, 100);
    // 缓冲条数（对侧 Logger.N.MaxEntries 可配；关着落盘也生效）
    m_logMaxEntries = new QSpinBox(fileGrp);
    m_logMaxEntries->setRange(50, 10000);
    m_logMaxEntries->setSingleStep(50);
    m_logMaxEntries->setSuffix(tr(" 条"));
    m_logFileHint = new QLabel(fileGrp);
    fl->addWidget(m_logToFile, 0, 0, 1, 3);
    fl->addWidget(new QLabel(tr("目录"), fileGrp), 1, 0);
    fl->addWidget(m_logDir, 1, 1, 1, 2);
    fl->addWidget(new QLabel(tr("单文件上限"), fileGrp), 2, 0);
    fl->addWidget(m_logMaxKb, 2, 1);
    fl->addWidget(new QLabel(tr("保留份数"), fileGrp), 3, 0);
    fl->addWidget(m_logMaxFiles, 3, 1);
    fl->addWidget(new QLabel(tr("内存缓冲"), fileGrp), 4, 0);
    fl->addWidget(m_logMaxEntries, 4, 1);
    auto* fileBtns = new QHBoxLayout;
    auto* fileRead = new QPushButton(tr("读取"), fileGrp);
    auto* fileWrite = new QPushButton(tr("写入设备"), fileGrp);
    registerOp(fileRead);
    registerOp(fileWrite);
    fileBtns->addWidget(fileRead);
    fileBtns->addWidget(fileWrite);
    fileBtns->addWidget(m_logFileHint);
    fileBtns->addStretch();
    fl->addLayout(fileBtns, 5, 0, 1, 3);
    gl->addWidget(fileGrp);

    connect(fileRead, &QPushButton::clicked, this, [this] { readSettings(true); });
    connect(fileWrite, &QPushButton::clicked, this, [this] {
        QJsonObject s = m_settings;
        s[QStringLiteral("logToFile")] = m_logToFile->isChecked();
        s[QStringLiteral("logDir")] = m_logDir->text().trimmed();
        s[QStringLiteral("logMaxSizeKb")] = m_logMaxKb->value();
        s[QStringLiteral("logMaxFiles")] = m_logMaxFiles->value();
        s[QStringLiteral("logMaxEntries")] = m_logMaxEntries->value();
        QJsonObject body;
        body[QStringLiteral("settings")] = s;
        req(S(proto::Service::SetSettings), body, [this](const QJsonObject& r) {
            if (!requireOk(tr("写入日志落盘设置"), r)) return;
            m_settings = r.value(QStringLiteral("settings")).toObject();
            m_logFileHint->setText(tr("已写入设备，立即生效"));
        });
    });

    lay->addWidget(g);
    return page;
}

unsigned DeviceManager::logLevelMask() const
{
    unsigned m = 0;
    for (int i = 0; i < 5; ++i)
        if (m_logLevelBtn[i] != nullptr && m_logLevelBtn[i]->isChecked())
            m |= (1u << kLogLevels[i].level);
    return m;
}

void DeviceManager::refreshLog() { fetchLog(false); }

void DeviceManager::fetchLog(bool older)
{
    if (!m_client.IsConnected()) return;
    if (older && m_logRows.isEmpty()) return;   // 还没有基准页，无从"更旧"
    QJsonObject body;
    body[QStringLiteral("max")] = kLogPageSize;
    body[QStringLiteral("levelMask")] = static_cast<int>(logLevelMask());
    const QString src =
        (m_logSource != nullptr) ? m_logSource->currentData().toString() : QString();
    if (!src.isEmpty()) body[QStringLiteral("source")] = src;
    if (older)
        body[QStringLiteral("beforeSeq")] =
            m_logRows.first().value(QStringLiteral("seq")).toDouble();
    req(S(proto::Service::GetLog), body, [this, older](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) return;
        QJsonArray entries = FinalizeMessageTexts(
            r.value(QStringLiteral("entries")).toArray());
        if (older) {
            // 更旧的一页插到前面：m_logRows 始终按 seq 升序，分页只动 offset
            for (int i = entries.size() - 1; i >= 0; --i)
                m_logRows.prepend(entries.at(i).toObject());
            if (entries.isEmpty()) {
                m_logPageInfo->setText(tr("已经是最旧的一页"));
                return;
            }
        } else {
            m_logRows.clear();
            m_logRows.reserve(entries.size());
            for (const auto& v : entries) m_logRows.push_back(v.toObject());
            m_logOffset = 0;
        }
        // 严重性按钮上的条数：不受"这一档被点掉"影响（否则点掉就再也看不到该恢复）。
        // 注意 counts 的下标是 **LogLevel 数值**，按钮顺序是显示顺序，两者不同 ——
        // 这里必须按 kLogLevels[i].level 取，不能按 i 取（否则"错误"会显示信息档的数）。
        const QJsonArray counts = r.value(QStringLiteral("counts")).toArray();
        for (int i = 0; i < 5; ++i) {
            if (m_logLevelBtn[i] == nullptr) continue;
            const int lv = kLogLevels[i].level;
            const qint64 n = (lv < counts.size()) ? counts.at(lv).toInteger() : 0;
            m_logLevelBtn[i]->setText(
                QStringLiteral("%1 %2").arg(tr(kLogLevels[i].name)).arg(n));
        }
        // 成分下拉：候选项来自缓冲区里出现过的模块名（去重），与当前过滤无关
        if (m_logSource != nullptr) {
            const QString keep = m_logSource->currentData().toString();
            const QJsonArray sources = r.value(QStringLiteral("sources")).toArray();
            QStringList names;
            for (const auto& v : sources) names << v.toString();
            QStringList have;
            for (int i = 0; i < m_logSource->count(); ++i)
                have << m_logSource->itemData(i).toString();
            if (names != have.mid(1)) {   // 第 0 项是 <所有组件>
                const QSignalBlocker block(m_logSource);
                m_logSource->clear();
                m_logSource->addItem(tr("<所有组件>"), QString());
                for (const auto& n : names)
                    m_logSource->addItem(n, n);
                const int idx = m_logSource->findData(keep);
                m_logSource->setCurrentIndex(idx >= 0 ? idx : 0);
            }
        }
        renderLogPage();
        if (m_logAutoScroll->isChecked() && m_logOffset == 0) m_log->scrollToBottom();
    });
}

void DeviceManager::renderLogPage()
{
    if (m_log == nullptr) return;
    m_log->setRowCount(0);
    const int total = m_logRows.size();
    int begin = total - m_logOffset - kLogPageSize;
    if (begin < 0) begin = 0;
    int end = total - m_logOffset;
    if (end > total) end = total;
    if (end < begin) end = begin;

    for (int i = begin; i < end; ++i) {
        const QJsonObject& e = m_logRows.at(i);
        const int level = e.value(QStringLiteral("level")).toInt(-1);
        const int row = m_log->rowCount();
        m_log->insertRow(row);
        auto* c0 = new QTableWidgetItem(e.value(QStringLiteral("source")).toString());
        QString stamp = e.value(QStringLiteral("wallClock")).toString();
        if (stamp.size() >= 23) stamp = stamp.mid(11, 12);   // HH:MM:SS.mmm
        auto* c1 = new QTableWidgetItem(stamp);
        auto* c2 = new QTableWidgetItem(logLevelName(level));
        auto* c3 = new QTableWidgetItem(e.value(QStringLiteral("text")).toString());
        // 严重性配色：高对比度主题语义色
        QColor fg;
        if (level == 4 || level == 3)
            fg = ladderapp::SemanticColor(ladderapp::SemanticRole::Error);
        else if (level == 2)
            fg = ladderapp::SemanticColor(ladderapp::SemanticRole::Warning);
        else if (level == 0)
            fg = ladderapp::SemanticColor(ladderapp::SemanticRole::Muted);
        if (fg.isValid()) c2->setForeground(QBrush(fg));
        m_log->setItem(row, 0, c0);
        m_log->setItem(row, 1, c1);
        m_log->setItem(row, 2, c2);
        m_log->setItem(row, 3, c3);
    }
    applyLogSearchHighlight();

    // 页信息：显示的是"哪一段" + 缓冲区首尾（判断还有没有更旧的一页）
    const int shownFrom = total == 0 ? 0 : begin + 1;
    const int shownTo = end;
    m_logPageInfo->setText(tr("第 %1–%2 条 / 已载入 %3 条")
                               .arg(shownFrom)
                               .arg(shownTo)
                               .arg(total));
}

void DeviceManager::applyLogSearchHighlight()
{
    if (m_log == nullptr) return;
    m_logHits.clear();
    m_logHitCursor = -1;
    const QString needle = (m_logSearch != nullptr) ? m_logSearch->text().trimmed()
                                                    : QString();
    const QBrush hitBg(ladderapp::SemanticColor(ladderapp::SemanticRole::SearchHitBg));
    for (int r = 0; r < m_log->rowCount(); ++r) {
        bool hit = false;
        for (int c = 0; c < m_log->columnCount(); ++c) {
            auto* it = m_log->item(r, c);
            if (it == nullptr) continue;
            const bool m = !needle.isEmpty() &&
                           it->text().contains(needle, Qt::CaseInsensitive);
            it->setBackground(m ? hitBg : QBrush());
            if (m) hit = true;
        }
        if (hit) m_logHits.push_back(r);
    }
}

void DeviceManager::stepLogHit(bool backward)
{
    if (m_logHits.isEmpty()) return;
    if (m_logHitCursor < 0) m_logHitCursor = backward ? 0 : -1;
    m_logHitCursor += backward ? -1 : 1;
    if (m_logHitCursor < 0) m_logHitCursor = m_logHits.size() - 1;
    if (m_logHitCursor >= m_logHits.size()) m_logHitCursor = 0;
    const int row = m_logHits.at(m_logHitCursor);
    m_log->setCurrentCell(row, 3);
    m_log->scrollToItem(m_log->item(row, 3), QAbstractItemView::PositionAtCenter);
}

void DeviceManager::saveLogToFile()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("保存日志"), QStringLiteral("runtime_log.txt"),
        tr("文本文件 (*.txt *.log);;所有文件 (*)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
        QMessageBox::warning(this, tr("保存日志"), tr("写不了 %1").arg(path));
        return;
    }
    QTextStream out(&f);
    out.setEncoding(QStringConverter::Utf8);
    // 存"当前显示的事件"（对侧保存按钮的语义），不是整条缓冲区
    out << "时间戳\t成分\t严重性\t描述\n";
    for (int r = 0; r < m_log->rowCount(); ++r) {
        QStringList cols;
        for (int c = 0; c < m_log->columnCount(); ++c) {
            auto* it = m_log->item(r, c);
            cols << (it != nullptr ? it->text() : QString());
        }
        out << cols.join(QLatin1Char('\t')) << "\n";
    }
    f.close();
    m_logFileHint->setText(tr("已保存 %1 条 -> %2").arg(m_log->rowCount()).arg(path));
}

// ===========================================================================
// 故障诊断（设备诊断缓冲区：GetDiag / AckDiag / ClearDiag）
// ===========================================================================
// 与「日志」页是**两条通路**（对侧也是两个视图）：这边每条带诊断码、同因合并计数、
// 可确认、可清除；日志那边是文本事件流。以前设备树的「故障诊断」节点只跑本地
// checkSyntax，设备侧这套结构化诊断在 IDE 里一个入口都没有。
QWidget* DeviceManager::buildDiagPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("设备诊断缓冲区"), page);
    auto* gl = new QVBoxLayout(g);

    // ---- 严重性开关（四档，全勾=不屏蔽）----
    // 词表是诊断缓冲区那套（DiagSeverity：信息/警告/错误/严重错误），
    // 不是日志页那五档 —— 对侧两条通路的严重性本来就是两套。
    static const char* kSevNames[4] = {QT_TR_NOOP("信息"), QT_TR_NOOP("警告"),
                                       QT_TR_NOOP("错误"), QT_TR_NOOP("严重错误")};
    auto* filt = new QHBoxLayout;
    filt->addWidget(new QLabel(tr("严重性"), g));
    for (int i = 0; i < 4; ++i) {
        auto* b = new QPushButton(tr(kSevNames[i]), g);
        b->setCheckable(true);
        b->setChecked(true);
        b->setToolTip(tr("点掉即屏蔽这一档，再点恢复"));
        b->setMinimumWidth(96);
        m_diagSevBtn[i] = b;
        filt->addWidget(b);
        connect(b, &QPushButton::toggled, this, [this] { renderDiag(); });
    }
    filt->addSpacing(12);
    m_diagUnackedOnly = new QCheckBox(tr("只看未确认"), g);
    connect(m_diagUnackedOnly, &QCheckBox::toggled, this,
            [this] { refreshDiag(); });
    filt->addWidget(m_diagUnackedOnly);
    filt->addStretch();
    gl->addLayout(filt);

    // ---- 表格：时间 / 码 / 严重性 / 来源 / 文本 / 次数 / 已确认 ----
    m_diag = new QTableWidget(0, 7, g);
    m_diag->setHorizontalHeaderLabels({tr("时间"), tr("码"), tr("严重性"), tr("来源"),
                                       tr("文本"), tr("次数"), tr("已确认")});
    m_diag->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_diag->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_diag->setSelectionMode(QAbstractItemView::SingleSelection);
    m_diag->setAlternatingRowColors(true);
    m_diag->verticalHeader()->setVisible(false);
    m_diag->horizontalHeader()->setStretchLastSection(false);
    m_diag->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_diag->setColumnWidth(0, 110);
    m_diag->setColumnWidth(1, 70);
    m_diag->setColumnWidth(2, 90);
    m_diag->setColumnWidth(3, 150);
    m_diag->setColumnWidth(5, 60);
    m_diag->setColumnWidth(6, 70);
    m_diag->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    gl->addWidget(m_diag, 1);

    // 双击带行号的诊断条目 -> 宿主把它定位到编辑器里的那行（与消息面板双击同一条
    // 跳转通路，见 EditorWindow::locateDiagnostic）。source 是 POU 名、line 是
    // 源码行；line<=0 的系统级诊断没处可去，不跳。
    connect(m_diag, &QTableWidget::itemDoubleClicked, this,
            [this](QTableWidgetItem* it) {
        if (it == nullptr || it->tableWidget() == nullptr) return;
        QTableWidgetItem* src = it->tableWidget()->item(it->row(), 3);
        if (src == nullptr) return;
        const QString source = src->data(Qt::UserRole).toString();
        const int line = src->data(Qt::UserRole + 1).toInt();
        if (!source.isEmpty() && line > 0) emit jumpToSource(source, line);
    });

    // ---- 操作 ----
    auto* btns = new QHBoxLayout;
    auto* refresh = new QPushButton(tr("刷新"), g);
    auto* ack = new QPushButton(tr("确认全部"), g);
    auto* clear = new QPushButton(tr("清除缓冲区"), g);
    m_diagHint = new QLabel(g);
    registerOp(refresh);
    registerOp(ack);
    registerOp(clear);
    btns->addWidget(refresh);
    btns->addWidget(ack);
    btns->addWidget(clear);
    btns->addSpacing(12);
    btns->addWidget(m_diagHint, 1);
    gl->addLayout(btns);

    connect(refresh, &QPushButton::clicked, this, &DeviceManager::refreshDiag);
    connect(ack, &QPushButton::clicked, this, [this] {
        req(S(proto::Service::AckDiag), QJsonObject(), [this](const QJsonObject& r) {
            if (!requireOk(tr("确认诊断"), r)) return;
            refreshDiag();
        });
    });
    connect(clear, &QPushButton::clicked, this, [this] {
        // 清除是**不可逆**的运维动作（历史没了），先问一句
        if (QMessageBox::question(this, tr("清除诊断缓冲区"),
                                  tr("清空设备上的全部诊断条目？此操作不可撤销。")) !=
            QMessageBox::Yes)
            return;
        req(S(proto::Service::ClearDiag), QJsonObject(), [this](const QJsonObject& r) {
            if (!requireOk(tr("清除诊断"), r)) return;
            refreshDiag();
        });
    });

    lay->addWidget(g);
    return page;
}

void DeviceManager::ShowDiagnostics()
{
    if (m_diagNavRow >= 0) m_nav->setCurrentRow(m_diagNavRow);
    refreshDiag();
}

unsigned DeviceManager::diagSeverityMask() const
{
    unsigned m = 0;
    for (int i = 0; i < 4; ++i)
        if (m_diagSevBtn[i] != nullptr && m_diagSevBtn[i]->isChecked()) m |= (1u << i);
    return m;
}

void DeviceManager::refreshDiag()
{
    if (m_diagHint == nullptr) return;
    if (!m_client.IsConnected()) {
        m_diagHint->setText(tr("未连接设备：先在「通信设置」页连接 runtime"));
        return;
    }
    if (m_diagBusy) return;
    m_diagBusy = true;
    QJsonObject body;
    // max=0 = 不限（诊断缓冲区自身有 500 条上限）。这里**不**让服务端按严重性筛：
    // 按钮上的条数要能显示"被点掉那一档还有多少条"，筛在渲染时做。
    body[QStringLiteral("max")] = 0;
    body[QStringLiteral("unackedOnly")] =
        m_diagUnackedOnly != nullptr && m_diagUnackedOnly->isChecked();
    req(S(proto::Service::GetDiag), body, [this](const QJsonObject& r) {
        m_diagBusy = false;
        if (!r.value(QStringLiteral("ok")).toBool()) return;
        m_diagEntries = FinalizeMessageTexts(
            r.value(QStringLiteral("entries")).toArray());
        renderDiag();
        const qint64 unacked = r.value(QStringLiteral("unackedErrors")).toInteger();
        m_diagHint->setText(tr("未确认错误 %1 条 · 缓冲区 %2 条")
                                .arg(unacked)
                                .arg(m_diagEntries.size()));
    });
}

void DeviceManager::renderDiag()
{
    if (m_diag == nullptr) return;
    static const char* kSevNames[4] = {QT_TR_NOOP("信息"), QT_TR_NOOP("警告"),
                                       QT_TR_NOOP("错误"), QT_TR_NOOP("严重错误")};
    // 每档条数：按全量算，**不受按钮勾选影响**（否则点掉就看不到该恢复多少）
    int counts[4] = {0, 0, 0, 0};
    for (const auto& v : m_diagEntries) {
        const int sev = v.toObject().value(QStringLiteral("severity")).toInt(-1);
        if (sev >= 0 && sev < 4) ++counts[sev];
    }
    for (int i = 0; i < 4; ++i)
        if (m_diagSevBtn[i] != nullptr)
            m_diagSevBtn[i]->setText(
                QStringLiteral("%1 %2").arg(tr(kSevNames[i])).arg(counts[i]));

    const unsigned mask = diagSeverityMask();
    m_diag->setRowCount(0);
    for (const auto& v : m_diagEntries) {
        const QJsonObject e = v.toObject();
        const int sev = e.value(QStringLiteral("severity")).toInt(-1);
        if (sev < 0 || sev >= 32 || (mask & (1u << sev)) == 0u) continue;

        const int row = m_diag->rowCount();
        m_diag->insertRow(row);
        QString stamp = e.value(QStringLiteral("wallClock")).toString();
        if (stamp.size() >= 23) stamp = stamp.mid(11, 12);   // HH:MM:SS.mmm
        QString source = e.value(QStringLiteral("source")).toString();
        const int line = e.value(QStringLiteral("line")).toInt();
        // 双击定位用：宿主按"POU 名 + 行号"找编辑器里的位置。原始的 source/line
        // 先藏进单元格数据（显示列随后会拼成 "source:line"，不能拿显示文本反解）
        const QString rawSource = source;
        if (line > 0) source += QStringLiteral(":%1").arg(line);

        auto* c0 = new QTableWidgetItem(stamp);
        auto* c1 = new QTableWidgetItem(
            QString::number(e.value(QStringLiteral("code")).toInt()));
        auto* c2 = new QTableWidgetItem(tr(kSevNames[sev]));
        auto* c3 = new QTableWidgetItem(source);
        c3->setData(Qt::UserRole, rawSource);
        c3->setData(Qt::UserRole + 1, line);
        auto* c4 = new QTableWidgetItem(e.value(QStringLiteral("text")).toString());
        auto* c5 = new QTableWidgetItem(
            QString::number(e.value(QStringLiteral("count")).toInt()));
        auto* c6 = new QTableWidgetItem(
            e.value(QStringLiteral("acknowledged")).toBool() ? tr("是") : QString());
        // 严重性配色与日志页同一套（高对比度主题语义色）
        if (sev >= 2) c2->setForeground(QBrush(ladderapp::SemanticColor(ladderapp::SemanticRole::Error)));
        else if (sev == 1) c2->setForeground(QBrush(ladderapp::SemanticColor(ladderapp::SemanticRole::Warning)));
        // 未确认的错误行加一层柔和语义底色：深浅主题下皆保持高可读性
        if (sev >= 2 && !e.value(QStringLiteral("acknowledged")).toBool())
            for (auto* it : {c0, c1, c2, c3, c4, c5, c6})
                it->setBackground(QBrush(ladderapp::SemanticColor(ladderapp::SemanticRole::ErrorRowBg)));

        m_diag->setItem(row, 0, c0);
        m_diag->setItem(row, 1, c1);
        m_diag->setItem(row, 2, c2);
        m_diag->setItem(row, 3, c3);
        m_diag->setItem(row, 4, c4);
        m_diag->setItem(row, 5, c5);
        m_diag->setItem(row, 6, c6);
    }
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
        {QT_TRANSLATE_NOOP("QObject", "(UTC+08:00) 北京，重庆，香港"), "UTC+08:00"},
        {QT_TRANSLATE_NOOP("QObject", "(UTC+09:00) 东京，首尔"), "UTC+09:00"},
        {QT_TRANSLATE_NOOP("QObject", "(UTC+00:00) 协调世界时"), "UTC+00:00"},
        {QT_TRANSLATE_NOOP("QObject", "(UTC+01:00) 柏林，巴黎，罗马"), "UTC+01:00"},
        {QT_TRANSLATE_NOOP("QObject", "(UTC-05:00) 纽约，多伦多"), "UTC-05:00"},
        {QT_TRANSLATE_NOOP("QObject", "(UTC-08:00) 洛杉矶，温哥华"), "UTC-08:00"},
    };
    for (const auto& z : kZones)
        m_tz->addItem(QObject::tr(z.label), QString::fromLatin1(z.id));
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
        // 日志落盘那组（日志页建的控件，这里回填；日志页在系统设置页之前建）
        m_logToFile->setChecked(m_settings.value("logToFile").toBool());
        m_logDir->setText(m_settings.value("logDir").toString());
        m_logMaxKb->setValue(static_cast<int>(
            m_settings.value("logMaxSizeKb").toDouble(1024)));
        m_logMaxFiles->setValue(static_cast<int>(
            qBound(1.0, m_settings.value("logMaxFiles").toDouble(5), 100.0)));
        m_logMaxEntries->setValue(static_cast<int>(
            qBound(50.0, m_settings.value("logMaxEntries").toDouble(500), 10000.0)));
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
    auto* originBtn = new QPushButton(tr("出厂复位"), g);
    originBtn->setObjectName(QStringLiteral("originResetBtn"));
    originBtn->setToolTip(tr("CODESYS Reset Origin：停机并清空启动工程、RETAIN/PERSISTENT 保持区、报警历史及全部变量"));
    registerOp(m_runBtn);
    registerOp(m_pauseBtn);
    registerOp(m_stopBtn);
    registerOp(originBtn);
    top->addWidget(m_runBtn);
    top->addWidget(m_pauseBtn);
    top->addWidget(m_stopBtn);
    top->addSpacing(8);
    top->addWidget(originBtn);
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
    connect(originBtn, &QPushButton::clicked, this, [this, sendState] {
        if (QMessageBox::warning(
                this, tr("出厂复位（Reset Origin）"),
                tr("出厂复位将停机并删除启动工程、RETAIN/PERSISTENT 保持数据与报警历史，且不可撤销。\n\n确定继续？"),
                QMessageBox::Yes | QMessageBox::No, QMessageBox::No) != QMessageBox::Yes) {
            return;
        }
        sendState("origin");
    });

    // ---- 任务监视（GetTaskStats）----
    // 对齐 CODESYS 在线任务视图的那几列：谁在跑、跑多久、周期有没有抖、超时几次。
    // 没有这一张表，"任务配了 10ms 却按 1ms 跑"这种事只能靠日志猜。
    auto* gt = new QGroupBox(tr("任务监视"), page);
    auto* gtl = new QVBoxLayout(gt);
    m_taskSummary = new QLabel(tr("—"), gt);
    m_taskSummary->setObjectName(QStringLiteral("hintLabel"));
    gtl->addWidget(m_taskSummary);
    m_taskStats = MakeTable({tr("名称"), tr("类型"), tr("状态"), tr("周期(μs)"),
                             tr("优先级"), tr("激活次数"), tr("上次(μs)"),
                             tr("最大(μs)"), tr("实际周期(μs)"), tr("最大抖动(μs)"),
                             tr("超时次数")},
                            gt);
    gtl->addWidget(m_taskStats);
    lay->addWidget(gt);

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
    // 数字监控值右键切十进制 / 16# / 2# 显示
    m_vars->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_vars, &QTableWidget::customContextMenuRequested, this,
            [this](const QPoint& pos) { showRadixMenu(m_vars, pos); });
    glv->addWidget(m_vars);

    lay->addWidget(g);
    lay->addWidget(gv, 1);
    return page;
}

// ===========================================================================
// Trace（采样记录）
// ===========================================================================
QWidget* DeviceManager::buildTracePage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("采样配置"), page);
    auto* gl = new QVBoxLayout(g);

    // 对象行：一个应用可以有多个具名 Trace（对侧也是 Application 下的多个节点）。
    // 名字就是协议里的 `name`；页面上不再有"第二个真源"，切对象只是切表单。
    auto* rowObj = new QHBoxLayout;
    rowObj->addWidget(new QLabel(tr("对象:"), g));
    m_traceObject = new QComboBox(g);
    m_traceObject->setObjectName(QStringLiteral("traceObject"));
    m_traceObject->setMinimumWidth(150);
    m_traceObject->setToolTip(tr("每个对象独立采样、独立触发；名字随工程保存"));
    rowObj->addWidget(m_traceObject);
    auto* newObjBtn = new QPushButton(tr("新建"), g);
    newObjBtn->setObjectName(QStringLiteral("traceNew"));
    auto* renameObjBtn = new QPushButton(tr("重命名…"), g);
    renameObjBtn->setObjectName(QStringLiteral("traceRename"));
    auto* delObjBtn = new QPushButton(tr("删除"), g);
    delObjBtn->setObjectName(QStringLiteral("traceRemove"));
    rowObj->addWidget(newObjBtn);
    rowObj->addWidget(renameObjBtn);
    rowObj->addWidget(delObjBtn);
    rowObj->addSpacing(16);
    rowObj->addWidget(new QLabel(tr("任务:"), g));
    m_traceTask = new QComboBox(g);
    m_traceTask->setObjectName(QStringLiteral("traceTask"));
    m_traceTask->setToolTip(
        tr("绑定任务后按该任务的激活节拍采样（多任务工程里各对象可有各自的采样率）；"
           "不绑 = 每个扫描周期采"));
    rowObj->addWidget(m_traceTask, 1);
    gl->addLayout(rowObj);

    auto* row1 = new QHBoxLayout;
    row1->addWidget(new QLabel(tr("变量:"), g));
    m_traceVars = new QLineEdit(g);
    m_traceVars->setObjectName(QStringLiteral("traceVars"));
    m_traceVars->setPlaceholderText(tr("逗号或空格分隔，例如 Tank.Level, Pump_Run"));
    row1->addWidget(m_traceVars, 1);
    gl->addLayout(row1);

    auto* row2 = new QHBoxLayout;
    row2->addWidget(new QLabel(tr("抽点间隔:"), g));
    m_traceDecim = new QSpinBox(g);
    m_traceDecim->setObjectName(QStringLiteral("traceDecim"));
    m_traceDecim->setRange(1, 100000);
    m_traceDecim->setSuffix(tr(" 个基周期"));
    row2->addWidget(m_traceDecim);
    row2->addSpacing(12);
    row2->addWidget(new QLabel(tr("容量:"), g));
    m_traceCap = new QSpinBox(g);
    m_traceCap->setObjectName(QStringLiteral("traceCap"));
    m_traceCap->setRange(2, 100000);
    m_traceCap->setSuffix(tr(" 点"));
    row2->addWidget(m_traceCap);
    row2->addSpacing(10);
    row2->addWidget(new QLabel(tr("预触发:"), g));
    m_tracePre = new QSpinBox(g);
    m_tracePre->setObjectName(QStringLiteral("tracePre"));
    m_tracePre->setRange(0, 100000);
    m_tracePre->setSuffix(tr(" 点"));
    m_tracePre->setToolTip(tr("触发前保留的预触发点数（0 = 按缓冲容量）"));
    row2->addWidget(m_tracePre);
    row2->addSpacing(10);
    row2->addWidget(new QLabel(tr("触发后再采:"), g));
    m_tracePost = new QSpinBox(g);
    m_tracePost->setObjectName(QStringLiteral("tracePost"));
    m_tracePost->setRange(0, 100000);
    m_tracePost->setSuffix(tr(" 点"));
    m_tracePost->setToolTip(tr("0 = 一直记到缓冲满或手动停止"));
    row2->addWidget(m_tracePost);
    row2->addSpacing(10);
    m_traceRepeat = new QCheckBox(tr("重复触发"), g);
    m_traceRepeat->setObjectName(QStringLiteral("traceRepeat"));
    m_traceRepeat->setToolTip(tr("触发后采满 postTrigger 点后自动复位等待下一次触发"));
    row2->addWidget(m_traceRepeat);
    row2->addStretch();
    gl->addLayout(row2);

    // 表达式触发行：非空即表达式触发（与变量触发二选一）。回差只对"有阈值的条件"
    // 有意义（电平/表达式），沿触发上它是空设置，所以按条件禁用。
    auto* rowExpr = new QHBoxLayout;
    rowExpr->addWidget(new QLabel(tr("触发表达式:"), g));
    m_traceExpr = new QLineEdit(g);
    m_traceExpr->setObjectName(QStringLiteral("traceExpr"));
    m_traceExpr->setPlaceholderText(tr("留空 = 用下面的变量触发；例如 Level > 80 AND Pump_Run"));
    m_traceExpr->setToolTip(
        tr("ST 布尔表达式（可用 IEC 标准函数）。非空时忽略触发变量与触发条件"));
    rowExpr->addWidget(m_traceExpr, 1);
    rowExpr->addSpacing(12);
    rowExpr->addWidget(new QLabel(tr("回差:"), g));
    m_traceHyst = new QDoubleSpinBox(g);
    m_traceHyst->setObjectName(QStringLiteral("traceHyst"));
    m_traceHyst->setRange(0.0, 1e12);
    m_traceHyst->setDecimals(6);
    m_traceHyst->setMaximumWidth(120);
    m_traceHyst->setToolTip(
        tr("触发后条件要先离开回差带才复位，再次进入才重触发；0 = 触发一次就锁存"));
    rowExpr->addWidget(m_traceHyst);
    gl->addLayout(rowExpr);
    connect(m_traceExpr, &QLineEdit::textChanged, this,
            [this] { updateTraceTriggerFields(); });

    auto* row3 = new QHBoxLayout;
    row3->addWidget(new QLabel(tr("触发变量:"), g));
    m_traceTrigger = new QLineEdit(g);
    m_traceTrigger->setObjectName(QStringLiteral("traceTrigger"));
    m_traceTrigger->setPlaceholderText(tr("留空 = 立即开始"));
    m_traceTrigger->setMaximumWidth(160);
    row3->addWidget(m_traceTrigger);
    row3->addSpacing(12);
    row3->addWidget(new QLabel(tr("触发条件:"), g));
    m_traceEdge = new QComboBox(g);
    m_traceEdge->setObjectName(QStringLiteral("traceEdge"));
    m_traceEdge->addItem(tr("上升沿"), QStringLiteral("rising"));
    m_traceEdge->addItem(tr("下降沿"), QStringLiteral("falling"));
    m_traceEdge->addItem(tr("变化"), QStringLiteral("change"));
    m_traceEdge->addItem(tr("值 ≥ 阈值"), QStringLiteral("above"));
    m_traceEdge->addItem(tr("值 ≤ 阈值"), QStringLiteral("below"));
    m_traceEdge->addItem(tr("值 ≈ 阈值"), QStringLiteral("equal"));
    m_traceEdge->addItem(tr("无"), QStringLiteral("none"));
    row3->addWidget(m_traceEdge);
    row3->addSpacing(12);
    row3->addWidget(new QLabel(tr("阈值:"), g));
    m_traceLevel = new QDoubleSpinBox(g);
    m_traceLevel->setObjectName(QStringLiteral("traceLevel"));
    m_traceLevel->setRange(-1e12, 1e12);
    m_traceLevel->setDecimals(6);
    m_traceLevel->setMaximumWidth(120);
    row3->addWidget(m_traceLevel);
    row3->addSpacing(12);
    row3->addWidget(new QLabel(tr("容差:"), g));
    m_traceTol = new QDoubleSpinBox(g);
    m_traceTol->setObjectName(QStringLiteral("traceTol"));
    m_traceTol->setRange(0.0, 1e12);
    m_traceTol->setDecimals(9);
    m_traceTol->setMaximumWidth(120);
    m_traceTol->setToolTip(tr("仅“值 ≈ 阈值”使用；0 = 精确相等（计数器/整数适用）"));
    row3->addWidget(m_traceTol);
    row3->addStretch();
    gl->addLayout(row3);

    // Level triggers are conditions: unlike an edge they are judged on the first sampled
    // cycle too, so arming while the condition already holds triggers immediately.
    connect(m_traceEdge, &QComboBox::currentIndexChanged, this,
            [this] { updateTraceTriggerFields(); });
    updateTraceTriggerFields();

    auto* row4 = new QHBoxLayout;
    auto* applyBtn = new QPushButton(tr("应用配置"), g);
    applyBtn->setObjectName(QStringLiteral("traceApply"));
    applyBtn->setToolTip(
        tr("配置属于工程：离线时先保存，连接后自动下发；在线时立即下发（会清空已采点）"));
    auto* startBtn = new QPushButton(tr("开始记录"), g);
    startBtn->setObjectName(QStringLiteral("traceStart"));
    auto* stopBtn = new QPushButton(tr("停止"), g);
    stopBtn->setObjectName(QStringLiteral("traceStop"));
    auto* clearBtn = new QPushButton(tr("清空"), g);
    clearBtn->setObjectName(QStringLiteral("traceClear"));
    auto* csvBtn = new QPushButton(tr("导出 CSV…"), g);
    csvBtn->setObjectName(QStringLiteral("traceCsv"));
    auto* saveArcBtn = new QPushButton(tr("保存 .trace…"), g);
    saveArcBtn->setObjectName(QStringLiteral("traceSaveArchive"));
    saveArcBtn->setToolTip(tr("将当前 Trace 配置、触发信息与采样点保存为 .trace 归档文件"));
    auto* loadArcBtn = new QPushButton(tr("加载 .trace…"), g);
    loadArcBtn->setObjectName(QStringLiteral("traceLoadArchive"));
    loadArcBtn->setToolTip(tr("从 .trace 归档文件加载历史 Trace 曲线进行离线测量与回放"));
    // Apply / 归档保存加载在离线时也可使用；开始/停止/清空/在线CSV导出需连接设备。
    for (auto* b : {startBtn, stopBtn, clearBtn, csvBtn}) registerOp(b);
    row4->addWidget(applyBtn);
    row4->addWidget(startBtn);
    row4->addWidget(stopBtn);
    row4->addWidget(clearBtn);
    row4->addWidget(csvBtn);
    row4->addWidget(saveArcBtn);
    row4->addWidget(loadArcBtn);
    row4->addStretch();
    gl->addLayout(row4);

    m_traceHint = new QLabel(tr("—"), g);
    m_traceHint->setObjectName(QStringLiteral("traceHint"));
    gl->addWidget(m_traceHint);
    lay->addWidget(g);

    // 配置只在下发/连接时回填：每次轮询都回写会把正在输入的文本吃掉
    connect(applyBtn, &QPushButton::clicked, this, [this] {
        const ladderapp::TraceSettings s = currentTraceSettings();
        // 先用装载期那套规则校验：那里出错是"整份工程打不开"，在这里拦下来才能
        // 说清是哪一条（名字重了 / 表达式解析不了 / 回差配在沿触发上）。
        std::string why;
        if (!ladderapp::ValidateTraceSettings(s, why)) {
            m_traceHint->setText(tr("配置无效：%1").arg(QString::fromStdString(why)));
            return;
        }
        if (m_traceIndex >= 0 && m_traceIndex < static_cast<int>(m_traceList.size()))
            m_traceList[m_traceIndex] = s;
        else {
            m_traceList.push_back(s);
            m_traceIndex = static_cast<int>(m_traceList.size()) - 1;
            refreshTraceObjects();
            selectTraceObject(m_traceIndex);
        }
        commitTraceList();   // project object, saved with the file
        if (!m_client.IsConnected()) {
            m_traceFormLoaded = true;
            m_traceHint->setText(tr("已保存到工程（未连接设备，连接后自动下发）"));
            return;
        }
        pushTraceSettings(s, tr("下发 Trace 配置"));
    });

    // ---- Trace 对象：新建 / 重命名 / 删除（定义在工程里，设备上只留运行态）----
    auto removeOnDevice = [this](const QString& name) {
        if (!m_client.IsConnected() || name.isEmpty()) return;
        QJsonObject body;
        body[QStringLiteral("action")] = QStringLiteral("remove");
        body[QStringLiteral("name")] = name;
        req(S(proto::Service::SetTrace), body, [this, name](const QJsonObject& r) {
            if (!r.value(QStringLiteral("ok")).toBool())
                m_traceHint->setText(
                    tr("设备侧没有删除「%1」（可能本来就没有这个对象）").arg(name));
        });
    };
    connect(m_traceObject, &QComboBox::currentIndexChanged, this, [this](int i) {
        if (m_traceFilling || i < 0 || i >= static_cast<int>(m_traceList.size())) return;
        if (i == m_traceIndex) return;
        stashTraceForm();       // 换对象只切表单，未应用的编辑留在内存里，不丢
        selectTraceObject(i);
    });
    connect(newObjBtn, &QPushButton::clicked, this, [this] {
        if (m_traceList.size() >= 32) {
            m_traceHint->setText(tr("一个应用最多 32 个 Trace 对象"));
            return;
        }
        stashTraceForm();
        ladderapp::TraceSettings s;
        // 自动取一个没被占用的名字；重命名随时可改。
        for (int n = static_cast<int>(m_traceList.size()) + 1; n < 10000; ++n) {
            const QString cand = QStringLiteral("Trace %1").arg(n);
            if (traceIndexOf(cand) < 0) {
                s.name = cand.toStdString();
                break;
            }
        }
        m_traceList.push_back(s);
        m_traceIndex = static_cast<int>(m_traceList.size()) - 1;
        refreshTraceObjects();
        selectTraceObject(m_traceIndex);
        commitTraceList();
        m_traceHint->setText(
            tr("已新建「%1」：填好参数后点「应用配置」").arg(QString::fromStdString(s.name)));
    });
    connect(renameObjBtn, &QPushButton::clicked, this, [this, removeOnDevice] {
        if (m_traceIndex < 0 || m_traceIndex >= static_cast<int>(m_traceList.size())) return;
        const QString oldName = QString::fromStdString(m_traceList[m_traceIndex].name);
        bool ok = false;
        const QString name =
            QInputDialog::getText(this, tr("重命名 Trace 对象"), tr("对象名："),
                                  QLineEdit::Normal, oldName, &ok)
                .trimmed();
        if (!ok || name.isEmpty() || name == oldName) return;
        if (name.size() > 64) {
            m_traceHint->setText(tr("对象名最长 64 个字符"));
            return;
        }
        if (traceIndexOf(name) >= 0) {
            m_traceHint->setText(tr("已经有叫「%1」的 Trace 对象").arg(name));
            return;
        }
        m_traceList[m_traceIndex].name = name.toStdString();
        refreshTraceObjects();
        selectTraceObject(m_traceIndex);
        commitTraceList();
        if (m_client.IsConnected()) {
            // 设备侧没有"改名"这个动作：按新名字建一份、把旧名字删掉。
            pushTraceSettings(m_traceList[m_traceIndex], tr("重命名 Trace 对象"));
            removeOnDevice(oldName);
        }
    });
    connect(delObjBtn, &QPushButton::clicked, this, [this, removeOnDevice] {
        if (m_traceIndex < 0 || m_traceIndex >= static_cast<int>(m_traceList.size())) return;
        const QString name = QString::fromStdString(m_traceList[m_traceIndex].name);
        if (QMessageBox::question(this, tr("删除 Trace 对象"),
                                  tr("删除「%1」？工程里的配置与设备上已采的点都会丢弃。")
                                      .arg(name)) != QMessageBox::Yes)
            return;
        m_traceList.erase(m_traceList.begin() + m_traceIndex);
        if (m_traceIndex >= static_cast<int>(m_traceList.size()))
            m_traceIndex = static_cast<int>(m_traceList.size()) - 1;
        refreshTraceObjects();
        if (!m_traceList.empty()) {
            selectTraceObject(m_traceIndex);
        } else {
            m_traceIndex = 0;
            m_traceFilling = true;
            applyTraceSettingsToForm(ladderapp::TraceSettings{});
            m_traceFilling = false;
        }
        commitTraceList();
        removeOnDevice(name);
    });
    connect(startBtn, &QPushButton::clicked, this,
            [this] { sendTraceAction(QStringLiteral("start")); });
    connect(stopBtn, &QPushButton::clicked, this,
            [this] { sendTraceAction(QStringLiteral("stop")); });
    connect(clearBtn, &QPushButton::clicked, this,
            [this] { sendTraceAction(QStringLiteral("clear")); });
    connect(csvBtn, &QPushButton::clicked, this, [this] { exportTraceCsv(); });
    connect(saveArcBtn, &QPushButton::clicked, this, [this] { saveTraceArchive(); });
    connect(loadArcBtn, &QPushButton::clicked, this, [this] { loadTraceArchive(); });

    auto* gc = new QGroupBox(tr("曲线"), page);
    auto* gcl = new QVBoxLayout(gc);
    auto* cursorRow = new QHBoxLayout;
    m_traceCursors = new QCheckBox(tr("测量游标"), gc);
    m_traceCursors->setObjectName(QStringLiteral("traceCursors"));
    m_traceCursors->setToolTip(
        tr("勾选后在曲线上拖动 A / B 两条游标，下方给出 Δt 与每路差值"));
    cursorRow->addWidget(m_traceCursors);
    m_traceCursorInfo = new QLabel(tr("未启用"), gc);
    m_traceCursorInfo->setObjectName(QStringLiteral("traceCursorInfo"));
    cursorRow->addWidget(m_traceCursorInfo, 1);
    // Zoom/pan gestures (Ctrl+wheel / middle-drag / double-click) are invisible, so the
    // page carries the three commands as well. "+"/"−"/"1:1" stay language-neutral.
    auto* zoomIn = new QPushButton(QStringLiteral("+"), gc);
    zoomIn->setObjectName(QStringLiteral("traceZoomIn"));
    zoomIn->setFixedWidth(30);
    auto* zoomOut = new QPushButton(QStringLiteral("-"), gc);
    zoomOut->setObjectName(QStringLiteral("traceZoomOut"));
    zoomOut->setFixedWidth(30);
    auto* viewReset = new QPushButton(QStringLiteral("1:1"), gc);
    viewReset->setObjectName(QStringLiteral("traceViewReset"));
    viewReset->setFixedWidth(38);
    cursorRow->addWidget(zoomIn);
    cursorRow->addWidget(zoomOut);
    cursorRow->addWidget(viewReset);
    gcl->addLayout(cursorRow);
    m_traceChart = new TraceChart(gc);
    m_traceChart->setObjectName(QStringLiteral("traceChart"));
    connect(zoomIn, &QPushButton::clicked, this, [this] { m_traceChart->ZoomBy(1.5); });
    connect(zoomOut, &QPushButton::clicked, this, [this] { m_traceChart->ZoomBy(1.0 / 1.5); });
    connect(viewReset, &QPushButton::clicked, this, [this] { m_traceChart->ResetView(); });
    gcl->addWidget(m_traceChart, 1);
    // The chart draws A/B and their timestamps; the table below carries the per-channel
    // numbers, because cramming those into the plot would cover the curves.
    // "A" / "B" / the delta symbol are language-neutral: no tr(), no i18n churn.
    // 区间统计（最小/最大/平均）与斜率都是"两游标之间"的量；通道名列拉伸，数值列
    // 按内容收，八列也不会挤成一团。
    // Min/Max/Avg/Slope stay language-neutral like A/B/Δ (no i18n churn).
    m_traceCursorTable = MakeTable(
        {tr("通道"), QStringLiteral("A"), QStringLiteral("B"),
         QStringLiteral("Δ (B−A)"), QStringLiteral("Min"), QStringLiteral("Max"),
         QStringLiteral("Avg"), QStringLiteral("Slope/s")},
        gc);
    m_traceCursorTable->setObjectName(QStringLiteral("traceCursorTable"));
    m_traceCursorTable->setMaximumHeight(150);
    m_traceCursorTable->horizontalHeader()->setSectionResizeMode(
        0, QHeaderView::Stretch);
    for (int c = 1; c < m_traceCursorTable->columnCount(); ++c)
        m_traceCursorTable->horizontalHeader()->setSectionResizeMode(
            c, QHeaderView::ResizeToContents);
    gcl->addWidget(m_traceCursorTable);
    connect(m_traceCursors, &QCheckBox::toggled, this,
            [this](bool on) { m_traceChart->SetCursorsEnabled(on); });
    connect(m_traceChart, &TraceChart::cursorsChanged, this,
            [this](int, int) { refreshTraceCursorReadout(); });
    lay->addWidget(gc, 2);

    auto* gt = new QGroupBox(tr("采样点"), page);
    auto* gtl = new QVBoxLayout(gt);
    // 第一列是"本对象的节拍序号"：未绑任务时就是基周期号，绑了任务时是该任务的
    // 第几次激活 —— 所以不能再叫"基周期"。
    m_traceTable = MakeTable({tr("采样序号"), tr("时间(ms)")}, gt);
    m_traceTable->setObjectName(QStringLiteral("traceTable"));   // 出图/探针按对象名取
    gtl->addWidget(m_traceTable);
    lay->addWidget(gt, 1);
    // 任务下拉先摆上"每个扫描周期"这一项：没有工程/未连接时也不能是个空框
    //（真的任务表在连接或打开页面时由 refreshTraceObjects 填）。
    refreshTraceObjects();
    return page;
}

void DeviceManager::SetTraceSettingsProvider(
    std::function<std::vector<ladderapp::TraceSettings>()> provider)
{
    m_traceProvider = provider;
}

void DeviceManager::SetTraceSettingsSaver(
    std::function<void(const std::vector<ladderapp::TraceSettings>&)> saver)
{
    m_traceSaver = saver;
}

void DeviceManager::SetTraceTasksProvider(
    std::function<std::vector<std::string>()> provider)
{
    m_traceTasksProvider = provider;
}

int DeviceManager::traceIndexOf(const QString& name) const
{
    for (std::size_t i = 0; i < m_traceList.size(); ++i) {
        if (QString::fromStdString(m_traceList[i].name).compare(name, Qt::CaseInsensitive) == 0)
            return static_cast<int>(i);
    }
    return -1;
}

QStringList DeviceManager::traceTaskNames() const
{
    QStringList out;
    if (m_traceTasksProvider == nullptr) return out;
    for (const auto& n : m_traceTasksProvider()) out << QString::fromStdString(n);
    return out;
}

void DeviceManager::refreshTraceObjects()
{
    if (m_traceObject == nullptr || m_traceTask == nullptr) return;
    const int keep = m_traceIndex >= 0 && m_traceIndex < static_cast<int>(m_traceList.size())
                         ? m_traceIndex
                         : -1;
    m_traceFilling = true;
    m_traceObject->clear();
    for (const auto& t : m_traceList)
        m_traceObject->addItem(QString::fromStdString(t.name));
    if (keep >= 0) m_traceObject->setCurrentIndex(keep);
    else if (!m_traceList.empty()) m_traceObject->setCurrentIndex(0);
    // 任务下拉：首项 = 不绑定（每个扫描周期）。任务表是工程的，页面不另存一份。
    const QString keepTask = m_traceTask->currentData().toString();
    m_traceTask->clear();
    m_traceTask->addItem(tr("（每个扫描周期）"), QString());
    for (const QString& n : traceTaskNames()) m_traceTask->addItem(n, n);
    const int ti = keepTask.isEmpty() ? 0 : m_traceTask->findData(keepTask);
    m_traceTask->setCurrentIndex(ti >= 0 ? ti : 0);
    m_traceFilling = false;
}

void DeviceManager::selectTraceObject(int index)
{
    if (index < 0 || index >= static_cast<int>(m_traceList.size())) return;
    m_traceArchiveMode = false;
    m_traceIndex = index;
    m_traceFilling = true;
    if (m_traceObject->currentIndex() != index) m_traceObject->setCurrentIndex(index);
    applyTraceSettingsToForm(m_traceList[index]);
    m_traceFilling = false;
}

void DeviceManager::stashTraceForm()
{
    if (m_traceIndex < 0 || m_traceIndex >= static_cast<int>(m_traceList.size())) return;
    // 名字以列表为准（表单里没有名字输入框），其余字段取当前控件值。
    const QString name = QString::fromStdString(m_traceList[m_traceIndex].name);
    m_traceList[m_traceIndex] = collectTraceForm(name);
}

void DeviceManager::commitTraceList()
{
    m_traceFormLoaded = true;
    if (m_traceSaver != nullptr) m_traceSaver(m_traceList);
}

void DeviceManager::ShowTrace()
{
    if (m_traceNavRow >= 0) m_nav->setCurrentRow(m_traceNavRow);
    if (!m_client.IsConnected()) loadProjectTraceIfNeeded();
}

void DeviceManager::ResetProjectTrace()
{
    m_traceFormLoaded = false;
    m_traceList.clear();
    m_traceIndex = 0;
    if (m_traceHint != nullptr && !m_client.IsConnected()) {
        loadProjectTraceIfNeeded();
    }
}

void DeviceManager::loadProjectTraceIfNeeded()
{
    if (m_traceFormLoaded || m_traceProvider == nullptr) return;
    m_traceList = m_traceProvider();
    refreshTraceObjects();
    if (m_traceList.empty()) {
        m_traceIndex = 0;
        m_traceFilling = true;
        applyTraceSettingsToForm(ladderapp::TraceSettings{});
        m_traceFilling = false;
        m_traceHint->setText(
            tr("未连接设备：配置可先填好再「应用配置」，会存进工程并在连接后自动下发"));
        return;
    }
    if (m_traceIndex < 0 || m_traceIndex >= static_cast<int>(m_traceList.size()))
        m_traceIndex = 0;
    selectTraceObject(m_traceIndex);
    m_traceHint->setText(tr("未连接设备：配置来自工程，连接后自动下发"));
}

bool DeviceManager::traceConfigMatches(const QJsonObject& have,
                                       const ladderapp::TraceSettings& s) const
{
    // 逐字段比"下发会用到的同一份 JSON"：新增字段自动纳入比较，不会出现
    // "界面上改了、重连后没下发"这种只差一个字段的漏判。
    const QJsonObject want = traceSettingsJson(s);
    for (auto it = want.begin(); it != want.end(); ++it) {
        if (have.value(it.key()) != it.value()) return false;
    }
    return true;
}

bool DeviceManager::pushProjectTraceOnConnect()
{
    if (m_traceProvider == nullptr) return false;
    m_traceList = m_traceProvider();
    refreshTraceObjects();
    if (m_traceList.empty()) return false;
    if (m_traceIndex < 0 || m_traceIndex >= static_cast<int>(m_traceList.size()))
        m_traceIndex = 0;
    selectTraceObject(m_traceIndex);
    for (const auto& s : m_traceList) {
        // A blind SetTrace on every login would clear points the device kept across a
        // reconnect. Read the session config first: only a real difference is pushed;
        // when it matches, the reply also carries the points (one round trip).
        QJsonObject body;
        body[QStringLiteral("name")] = QString::fromStdString(s.name);
        body[QStringLiteral("max")] = 2000;
        req(S(proto::Service::GetTrace), body, [this, s](const QJsonObject& r) {
            const bool ok = r.value(QStringLiteral("ok")).toBool();
            if (ok && r.value(QStringLiteral("exists")).toBool() &&
                traceConfigMatches(r.value(QStringLiteral("config")).toObject(), s)) {
                // 只回填"当前选中的那个"：别的对象的应答不能覆盖用户正在看的表单。
                if (QString::fromStdString(s.name) == m_traceObject->currentText())
                    fillTrace(r, true);
                return;
            }
            pushTraceSettings(s, tr("下发工程 Trace 配置"));
        });
    }
    return true;
}

void DeviceManager::applyTraceSettingsToForm(const ladderapp::TraceSettings& s)
{
    m_traceFormLoaded = true;
    QStringList vars;
    for (const auto& v : s.vars) vars << QString::fromStdString(v);
    m_traceVars->setText(vars.join(QStringLiteral(", ")));
    m_traceDecim->setValue(s.decimation);
    m_traceCap->setValue(s.capacity);
    // 任务绑定：工程里的任务可能刚被删掉。这种名字也要显示的（"绑着一个不存在的
    // 任务"必须看得见，否则保存时会被装载期整份拒绝却不知道为什么）。
    const QString task = QString::fromStdString(s.task);
    int ti = task.isEmpty() ? 0 : m_traceTask->findData(task, Qt::UserRole, Qt::MatchFixedString);
    if (ti < 0) {
        m_traceTask->addItem(tr("%1（工程里已无此任务）").arg(task), task);
        ti = m_traceTask->count() - 1;
    }
    m_traceTask->setCurrentIndex(ti);
    m_traceTrigger->setText(QString::fromStdString(s.triggerVar));
    m_traceExpr->setText(QString::fromStdString(s.triggerExpr));
    const QString edge = QString::fromStdString(s.triggerEdge);
    m_traceEdge->setCurrentIndex(0);
    for (int i = 0; i < m_traceEdge->count(); ++i) {
        if (m_traceEdge->itemData(i).toString() == edge) {
            m_traceEdge->setCurrentIndex(i);
            break;
        }
    }
    m_traceLevel->setValue(s.triggerLevel);
    m_traceTol->setValue(s.triggerTolerance);
    m_traceHyst->setValue(s.triggerHysteresis);
    if (m_tracePre != nullptr) m_tracePre->setValue(s.preTrigger);
    m_tracePost->setValue(s.postTrigger);
    if (m_traceRepeat != nullptr) m_traceRepeat->setChecked(s.repeatTrigger);
    updateTraceTriggerFields();
}

ladderapp::TraceSettings DeviceManager::collectTraceForm(const QString& name) const
{
    ladderapp::TraceSettings s;
    const QString cleanName = name.trimmed();
    s.name = cleanName.isEmpty() ? std::string("Trace") : cleanName.toStdString();
    s.task = m_traceTask->currentData().toString().toStdString();
    // 逗号/分号/空白都当分隔符：用户从声明表复制过来常常是"名 名 名"
    QString norm = m_traceVars->text();
    norm.replace(QLatin1Char(','), QLatin1Char(' '))
        .replace(QLatin1Char(';'), QLatin1Char(' '))
        .replace(QLatin1Char('\n'), QLatin1Char(' '))
        .replace(QLatin1Char('\t'), QLatin1Char(' '));
    for (const QString& raw : norm.split(QLatin1Char(' '), Qt::SkipEmptyParts)) {
        const QString n = raw.trimmed();
        if (n.isEmpty()) continue;
        // IEC 名字大小写不敏感：两列同名不同大小写只会让人以为采样错了。
        bool dup = false;
        for (const std::string& v : s.vars) {
            if (QString::fromStdString(v).compare(n, Qt::CaseInsensitive) == 0) {
                dup = true;
                break;
            }
        }
        if (!dup) s.vars.push_back(n.toStdString());
    }
    s.decimation = m_traceDecim->value();
    s.capacity = m_traceCap->value();
    // 表达式与变量触发二选一：表达式优先（它是更具体的那个控件，且非空时整排
    // 变量控件都被禁用，用户看得见"现在按哪个走"）。
    s.triggerExpr = m_traceExpr->text().trimmed().toStdString();
    if (!s.triggerExpr.empty()) {
        s.triggerEdge = "none";
    } else {
        s.triggerVar = m_traceTrigger->text().trimmed().toStdString();
        s.triggerEdge = s.triggerVar.empty()
                            ? "none"
                            : m_traceEdge->currentData().toString().toStdString();
    }
    s.triggerLevel = m_traceLevel->value();
    s.triggerTolerance = m_traceTol->value();
    s.triggerHysteresis = m_traceHyst->value();
    // 回差只对"有阈值的条件"有意义：沿触发/立即记录时控件是禁用的，禁用控件的
    // 残留值不能跟着存下去（否则装载期会以"回差只适用于电平或表达式"拒绝整份工程，
    // 而用户连改都改不了 —— 输入框是灰的）。
    const bool levelKind = s.triggerEdge == "above" || s.triggerEdge == "below" ||
                           s.triggerEdge == "equal";
    if (s.triggerExpr.empty() && !levelKind) s.triggerHysteresis = 0.0;
    s.preTrigger = m_tracePre != nullptr ? m_tracePre->value() : 0;
    s.postTrigger = m_tracePost->value();
    s.repeatTrigger = m_traceRepeat != nullptr && m_traceRepeat->isChecked();
    return s;
}

ladderapp::TraceSettings DeviceManager::currentTraceSettings() const
{
    return collectTraceForm(m_traceObject != nullptr ? m_traceObject->currentText() : QString());
}

QJsonObject DeviceManager::traceSettingsJson(const ladderapp::TraceSettings& s) const
{
    QJsonArray vars;
    for (const auto& v : s.vars) vars.append(QString::fromStdString(v));
    QJsonObject cfg;
    // 名字与任务都进 config：设备侧按它建通道 / 解析采样节拍，与工程对象同形。
    cfg[QStringLiteral("name")] = QString::fromStdString(s.name);
    cfg[QStringLiteral("task")] = QString::fromStdString(s.task);
    cfg[QStringLiteral("vars")] = vars;
    cfg[QStringLiteral("decimation")] = s.decimation;
    cfg[QStringLiteral("capacity")] = s.capacity;
    cfg[QStringLiteral("triggerVar")] = QString::fromStdString(s.triggerVar);
    cfg[QStringLiteral("triggerEdge")] = QString::fromStdString(s.triggerEdge);
    cfg[QStringLiteral("triggerExpr")] = QString::fromStdString(s.triggerExpr);
    cfg[QStringLiteral("triggerLevel")] = s.triggerLevel;
    cfg[QStringLiteral("triggerTolerance")] = s.triggerTolerance;
    cfg[QStringLiteral("triggerHysteresis")] = s.triggerHysteresis;
    cfg[QStringLiteral("preTrigger")] = s.preTrigger;
    cfg[QStringLiteral("postTrigger")] = s.postTrigger;
    cfg[QStringLiteral("repeatTrigger")] = s.repeatTrigger;
    return cfg;
}

void DeviceManager::pushTraceSettings(const ladderapp::TraceSettings& s, const QString& what)
{
    m_traceArchiveMode = false;
    QJsonObject body;
    body[QStringLiteral("action")] = QStringLiteral("config");
    body[QStringLiteral("name")] = QString::fromStdString(s.name);
    body[QStringLiteral("config")] = traceSettingsJson(s);
    m_traceFormLoaded = true;
    const QString name = QString::fromStdString(s.name);
    req(S(proto::Service::SetTrace), body, [this, what, name](const QJsonObject& r) {
        if (!requireOk(what, r)) return;
        // 只有"应答的对象就是当前选中对象"时才回填表单：给别的对象下发配置不该
        // 把用户正在看的那一份冲掉。
        if (name == m_traceObject->currentText()) fillTrace(r, true);
        refreshTrace();
    });
}

void DeviceManager::sendTraceAction(const QString& action)
{
    m_traceArchiveMode = false;
    QJsonObject body;
    body[QStringLiteral("action")] = action;
    body[QStringLiteral("name")] = m_traceObject->currentText();
    req(S(proto::Service::SetTrace), body, [this](const QJsonObject& r) {
        if (!requireOk(tr("Trace 操作"), r)) return;
        fillTrace(r, false);
        refreshTrace();
    });
}

void DeviceManager::refreshTrace(bool syncConfig)
{
    if (!m_client.IsConnected()) return;
    if (m_traceBusy && !syncConfig) return;
    m_traceBusy = true;
    QJsonObject body;
    // 只拉最近 2000 点：曲线区宽不到 1000 像素，再多点也看不出差别；而每秒把一份
    // 几万点的快照从设备拷过来，那份拷贝是在**扫描锁内**做的，会拖住控制周期。
    // 要全量数据用"导出 CSV"（服务端排版，不经过这里）。
    body[QStringLiteral("max")] = 2000;
    body[QStringLiteral("name")] = m_traceObject->currentText();
    req(S(proto::Service::GetTrace), body, [this, syncConfig](const QJsonObject& r) {
        m_traceBusy = false;
        if (r.value(QStringLiteral("ok")).toBool()) fillTrace(r, syncConfig);
    });
}

void DeviceManager::fillTrace(const QJsonObject& r, bool syncConfig)
{
    if (m_traceTable == nullptr || m_traceChart == nullptr) return;
    m_lastTraceSnapshot = r;

    const QJsonObject cfg = r.value(QStringLiteral("config")).toObject();
    QStringList vars;
    for (const auto& v : cfg.value(QStringLiteral("vars")).toArray())
        vars << v.toString();

    if (syncConfig) {
        m_traceFormLoaded = true;
        m_traceVars->setText(vars.join(QStringLiteral(", ")));
        m_traceDecim->setValue(cfg.value(QStringLiteral("decimation")).toInt(1));
        m_traceCap->setValue(cfg.value(QStringLiteral("capacity")).toInt(1024));
        // 任务绑定：设备回读的就是工程里那份；没有这个任务时保留在列表里显示。
        const QString task = cfg.value(QStringLiteral("task")).toString();
        int ti = task.isEmpty()
                     ? 0
                     : m_traceTask->findData(task, Qt::UserRole, Qt::MatchFixedString);
        if (ti < 0 && !task.isEmpty()) {
            m_traceTask->addItem(tr("%1（设备上没有此任务）").arg(task), task);
            ti = m_traceTask->count() - 1;
        }
        m_traceTask->setCurrentIndex(ti >= 0 ? ti : 0);
        m_traceExpr->setText(cfg.value(QStringLiteral("triggerExpr")).toString());
        m_traceTrigger->setText(cfg.value(QStringLiteral("triggerVar")).toString());
        m_traceLevel->setValue(cfg.value(QStringLiteral("triggerLevel")).toDouble());
        m_traceTol->setValue(cfg.value(QStringLiteral("triggerTolerance")).toDouble());
        m_traceHyst->setValue(cfg.value(QStringLiteral("triggerHysteresis")).toDouble());
        if (m_tracePre != nullptr) m_tracePre->setValue(cfg.value(QStringLiteral("preTrigger")).toInt());
        m_tracePost->setValue(cfg.value(QStringLiteral("postTrigger")).toInt());
        if (m_traceRepeat != nullptr)
            m_traceRepeat->setChecked(cfg.value(QStringLiteral("repeatTrigger")).toBool());
        const QString edge = cfg.value(QStringLiteral("triggerEdge")).toString();
        for (int i = 0; i < m_traceEdge->count(); ++i) {
            if (m_traceEdge->itemData(i).toString() == edge) {
                m_traceEdge->setCurrentIndex(i);
                break;
            }
        }
        updateTraceTriggerFields();
    }

    const bool armed = r.value(QStringLiteral("armed")).toBool();
    const bool trig = r.value(QStringLiteral("triggered")).toBool();
    const int count = r.value(QStringLiteral("count")).toInt();
    const int cap = r.value(QStringLiteral("capacity")).toInt();
    QString hint = armed ? tr("正在记录") : (count > 0 ? tr("已停止") : tr("未开始"));
    if (trig) {
        hint += tr(" · 已触发（第 %1 拍）")
                    .arg(static_cast<qlonglong>(
                        r.value(QStringLiteral("triggerCycle")).toDouble()));
    }
    hint += tr(" · 采样点 %1 / %2").arg(count).arg(cap);
    m_traceHint->setText(hint);

    const QJsonArray pts = r.value(QStringLiteral("points")).toArray();

    // 曲线：全部点，逐列拆成通道（null -> NaN，曲线在那里断开）
    QVector<QVector<double>> cols(static_cast<int>(vars.size()));
    QVector<qint64> times;
    times.reserve(pts.size());
    for (const auto& pv : pts) {
        const QJsonObject p = pv.toObject();
        // Cursors are anchored to these timestamps, so they must come from the device
        // (uptime), not from the editor's wall clock.
        times.append(static_cast<qint64>(p.value(QStringLiteral("uptimeUs")).toDouble()));
        const QJsonArray vals = p.value(QStringLiteral("values")).toArray();
        for (int c = 0; c < vars.size(); ++c) {
            const QJsonValue v = c < vals.size() ? vals[c] : QJsonValue();
            cols[c].append(v.isNull() || v.isUndefined() ? std::nan("") : v.toDouble());
        }
    }
    // 触发点标记：先算出 triggerUs，再与序列合并为一次 SetSeriesWithTrigger（单次重绘）
    qint64 triggerUs = -1;
    if (trig) {
        const double triggerCycle = r.value(QStringLiteral("triggerCycle")).toDouble();
        if (triggerCycle >= 0) {
            for (const auto& pv : pts) {
                const QJsonObject p = pv.toObject();
                if (p.value(QStringLiteral("cycle")).toDouble() >= triggerCycle) {
                    triggerUs =
                        static_cast<qint64>(p.value(QStringLiteral("uptimeUs")).toDouble());
                    break;
                }
            }
        }
    }
    m_traceChart->SetSeriesWithTrigger(vars, cols, times, triggerUs, triggerUs >= 0);
    // The window of samples is replaced on every poll; the cursors keep their instant but
    // their indices (and therefore the readout) may have shifted.
    refreshTraceCursorReadout();

    // 表格：只铺最近 200 点。复用已有 QTableWidgetItem 并包裹 setUpdatesEnabled(false/true)
    constexpr int kMaxRows = 200;
    QStringList headers{tr("采样序号"), tr("时间(ms)")};
    for (const auto& n : vars) headers << n;
    m_traceTable->setUpdatesEnabled(false);
    if (m_traceTableHeaders != headers || m_traceTable->columnCount() != headers.size()) {
        m_traceTable->setColumnCount(headers.size());
        m_traceTable->setHorizontalHeaderLabels(headers);
        m_traceTableHeaders = headers;
    }

    const int total = pts.size();
    const int first = total > kMaxRows ? total - kMaxRows : 0;
    const int rows = total - first;
    if (m_traceTable->rowCount() != rows)
        m_traceTable->setRowCount(rows);
    auto valText = [](const QJsonValue& v) -> QString {
        if (v.isNull() || v.isUndefined()) return QStringLiteral("—");
        return TraceValueText(v.toDouble());
    };
    auto setCell = [this](int rIdx, int cIdx, const QString& text) {
        if (QTableWidgetItem* it = m_traceTable->item(rIdx, cIdx)) {
            if (it->text() != text) it->setText(text);
        } else {
            m_traceTable->setItem(rIdx, cIdx, new QTableWidgetItem(text));
        }
    };
    for (int i = 0; i < rows; ++i) {
        const QJsonObject p = pts[first + i].toObject();
        const QJsonArray vals = p.value(QStringLiteral("values")).toArray();
        setCell(i, 0, QString::number(
            static_cast<qlonglong>(p.value(QStringLiteral("cycle")).toDouble())));
        setCell(i, 1, QString::number(
            p.value(QStringLiteral("uptimeUs")).toDouble() / 1000.0, 'f', 1));
        for (int c = 0; c < vars.size(); ++c) {
            const QJsonValue v = c < vals.size() ? vals[c] : QJsonValue();
            setCell(i, 2 + c, valText(v));
        }
    }
    m_traceTable->setUpdatesEnabled(true);
    // 记录中跟随最新一行（与日志页同口径）；停止后保持用户自己的滚动位置
    if (armed && rows > 0) m_traceTable->scrollToBottom();
}

void DeviceManager::updateTraceTriggerFields()
{
    if (m_traceEdge == nullptr || m_traceLevel == nullptr || m_traceTol == nullptr)
        return;
    // 表达式触发与变量触发互斥：表达式非空时整排变量控件禁用（看得见"现在按哪个走"），
    // 回差则相反 —— 只在"有阈值的条件"（电平/表达式）上可用。
    const bool hasExpr = m_traceExpr != nullptr && !m_traceExpr->text().trimmed().isEmpty();
    const QString kind = m_traceEdge->currentData().toString();
    const bool isLevel = !hasExpr && (kind == QLatin1String("above") ||
                                      kind == QLatin1String("below") ||
                                      kind == QLatin1String("equal"));
    // The threshold only means something for a level trigger; the tolerance only for
    // "equal". Leaving them enabled invites editing a value that is silently ignored.
    m_traceTrigger->setEnabled(!hasExpr);
    m_traceEdge->setEnabled(!hasExpr);
    m_traceLevel->setEnabled(isLevel);
    m_traceTol->setEnabled(!hasExpr && kind == QLatin1String("equal"));
    if (m_traceHyst != nullptr) m_traceHyst->setEnabled(hasExpr || isLevel);
    if (kind == QLatin1String("above"))
        m_traceLevel->setToolTip(tr("判定 值 ≥ 阈值"));
    else if (kind == QLatin1String("below"))
        m_traceLevel->setToolTip(tr("判定 值 ≤ 阈值"));
    else if (kind == QLatin1String("equal"))
        m_traceLevel->setToolTip(tr("判定 |值 − 阈值| ≤ 容差"));
    else
        m_traceLevel->setToolTip(tr("仅“值 ≥ / ≤ 阈值”使用"));
}

void DeviceManager::refreshTraceCursorReadout()
{
    if (m_traceChart == nullptr || m_traceCursorTable == nullptr ||
        m_traceCursorInfo == nullptr)
        return;

    if (!m_traceChart->CursorsEnabled()) {
        m_traceCursorTable->setRowCount(0);
        m_traceCursorInfo->setText(tr("未启用"));
        return;
    }

    const ladderapp::editor::TraceMeasure m = m_traceChart->Measure();
    if (!m.valid) {
        m_traceCursorTable->setRowCount(0);
        m_traceCursorInfo->setText(tr("没有采样点"));
        return;
    }

    m_traceCursorInfo->setText(tr("Δt = %1 ms（A %2 ms → B %3 ms）")
                                   .arg(m.deltaUs / 1000.0, 0, 'f', 1)
                                   .arg(m.aUs / 1000.0, 0, 'f', 1)
                                   .arg(m.bUs / 1000.0, 0, 'f', 1));

    const QStringList names = m_traceChart->SeriesNames();
    const int rows = static_cast<int>(m.aValues.size());
    m_traceCursorTable->setRowCount(rows);
    for (int i = 0; i < rows; ++i) {
        const QString name =
            i < names.size() ? names[i] : tr("通道 %1").arg(i + 1);
        m_traceCursorTable->setItem(i, 0, new QTableWidgetItem(name));
        m_traceCursorTable->setItem(
            i, 1, new QTableWidgetItem(TraceValueText(m.aValues[static_cast<std::size_t>(i)])));
        m_traceCursorTable->setItem(
            i, 2, new QTableWidgetItem(TraceValueText(m.bValues[static_cast<std::size_t>(i)])));
        const auto si = static_cast<std::size_t>(i);
        m_traceCursorTable->setItem(
            i, 3, new QTableWidgetItem(TraceValueText(m.deltaValues[si])));
        const ladderapp::editor::TraceStat st =
            si < m.stats.size() ? m.stats[si] : ladderapp::editor::TraceStat{};
        const QString dash = QStringLiteral("—");
        m_traceCursorTable->setItem(
            i, 4, new QTableWidgetItem(st.valid ? TraceValueText(st.min) : dash));
        m_traceCursorTable->setItem(
            i, 5, new QTableWidgetItem(st.valid ? TraceValueText(st.max) : dash));
        m_traceCursorTable->setItem(
            i, 6, new QTableWidgetItem(st.valid ? TraceValueText(st.avg) : dash));
        m_traceCursorTable->setItem(
            i, 7, new QTableWidgetItem(
                       TraceValueText(si < m.slopes.size()
                                          ? m.slopes[si]
                                          : std::numeric_limits<double>::quiet_NaN())));
    }
}

void DeviceManager::exportTraceCsv()
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    body[QStringLiteral("format")] = QStringLiteral("csv");
    body[QStringLiteral("name")] = m_traceObject->currentText();
    req(S(proto::Service::GetTrace), body, [this](const QJsonObject& r) {
        if (!requireOk(tr("导出 Trace 数据"), r)) return;
        const QString csv = r.value(QStringLiteral("csv")).toString();
        const QString path = QFileDialog::getSaveFileName(
            this, tr("导出 Trace 数据"), QStringLiteral("trace.csv"),
            tr("CSV 文件 (*.csv)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Text)) {
            QMessageBox::warning(this, tr("导出 Trace 数据"),
                                 tr("无法写入 %1").arg(path));
            return;
        }
        QTextStream ts(&f);
        ts << csv;
    });
}

QByteArray TraceArchiveToJson(const QJsonObject& snapshot, const QString& traceName)
{
    QJsonObject doc;
    doc[QStringLiteral("format")] = QStringLiteral("ladderapp.trace");
    doc[QStringLiteral("version")] = 1;
    doc[QStringLiteral("savedAt")] = QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
    doc[QStringLiteral("name")] = traceName.isEmpty() ? QStringLiteral("Trace") : traceName;
    doc[QStringLiteral("config")] = snapshot.value(QStringLiteral("config")).toObject();
    doc[QStringLiteral("armed")] = snapshot.value(QStringLiteral("armed")).toBool(false);
    doc[QStringLiteral("triggered")] = snapshot.value(QStringLiteral("triggered")).toBool(false);
    doc[QStringLiteral("triggerCycle")] = snapshot.value(QStringLiteral("triggerCycle")).toDouble(-1);
    const QJsonArray pts = snapshot.value(QStringLiteral("points")).toArray();
    doc[QStringLiteral("count")] = snapshot.value(QStringLiteral("count")).toInt(pts.size());
    doc[QStringLiteral("capacity")] = snapshot.value(QStringLiteral("capacity")).toInt(
        snapshot.value(QStringLiteral("config")).toObject().value(QStringLiteral("capacity")).toInt(1024));
    doc[QStringLiteral("points")] = pts;
    return QJsonDocument(doc).toJson(QJsonDocument::Indented);
}

bool TraceArchiveFromJson(const QByteArray& raw, QJsonObject& outSnapshot,
                          QString& outName, QString& why)
{
    QJsonParseError err{};
    const QJsonDocument doc = QJsonDocument::fromJson(raw, &err);
    if (err.error != QJsonParseError::NoError || !doc.isObject()) {
        why = QObject::tr("不是有效的 JSON 归档：%1").arg(err.errorString());
        return false;
    }
    const QJsonObject obj = doc.object();
    if (obj.value(QStringLiteral("format")).toString() != QLatin1String("ladderapp.trace")) {
        why = QObject::tr("文件格式不匹配（缺少 ladderapp.trace 标识）");
        return false;
    }
    if (!obj.value(QStringLiteral("config")).isObject() ||
        !obj.value(QStringLiteral("points")).isArray()) {
        why = QObject::tr("归档缺少 config 或 points 字段");
        return false;
    }
    outName = obj.value(QStringLiteral("name")).toString();
    outSnapshot = QJsonObject{};
    outSnapshot[QStringLiteral("ok")] = true;
    outSnapshot[QStringLiteral("config")] = obj.value(QStringLiteral("config")).toObject();
    outSnapshot[QStringLiteral("armed")] = false;
    outSnapshot[QStringLiteral("triggered")] = obj.value(QStringLiteral("triggered")).toBool(false);
    outSnapshot[QStringLiteral("triggerCycle")] = obj.value(QStringLiteral("triggerCycle")).toDouble(-1);
    const QJsonArray pts = obj.value(QStringLiteral("points")).toArray();
    outSnapshot[QStringLiteral("count")] = obj.value(QStringLiteral("count")).toInt(pts.size());
    outSnapshot[QStringLiteral("capacity")] = obj.value(QStringLiteral("capacity")).toInt(1024);
    outSnapshot[QStringLiteral("points")] = pts;
    return true;
}

void DeviceManager::saveTraceArchive()
{
    const QString traceName = m_traceObject != nullptr ? m_traceObject->currentText() : QStringLiteral("Trace");
    const auto writeSnapshot = [this, traceName](const QJsonObject& snap) {
        const QString defName = (traceName.isEmpty() ? QStringLiteral("trace") : traceName) +
                                QStringLiteral(".trace");
        const QString path = QFileDialog::getSaveFileName(
            this, tr("保存 Trace 归档"), defName,
            tr("Trace 归档 (*.trace);;JSON 文件 (*.json)"));
        if (path.isEmpty()) return;
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            QMessageBox::warning(this, tr("保存 Trace 归档"), tr("无法写入 %1").arg(path));
            return;
        }
        f.write(TraceArchiveToJson(snap, traceName));
        if (m_traceHint != nullptr)
            m_traceHint->setText(tr("已保存归档：%1").arg(QFileInfo(path).fileName()));
    };

    if (m_client.IsConnected() && !m_traceArchiveMode) {
        QJsonObject body;
        body[QStringLiteral("name")] = traceName;
        req(S(proto::Service::GetTrace), body, [this, writeSnapshot](const QJsonObject& r) {
            if (!requireOk(tr("保存 Trace 归档"), r)) return;
            writeSnapshot(r);
        });
        return;
    }
    if (m_lastTraceSnapshot.isEmpty()) {
        QMessageBox::information(this, tr("保存 Trace 归档"),
                                 tr("当前没有可保存的 Trace 采样数据。"));
        return;
    }
    writeSnapshot(m_lastTraceSnapshot);
}

void DeviceManager::loadTraceArchive()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("加载 Trace 归档"), QString(),
        tr("Trace 归档 (*.trace);;JSON 文件 (*.json);;所有文件 (*)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        QMessageBox::warning(this, tr("加载 Trace 归档"), tr("无法读取 %1").arg(path));
        return;
    }
    QJsonObject snap;
    QString arcName;
    QString why;
    if (!TraceArchiveFromJson(f.readAll(), snap, arcName, why)) {
        QMessageBox::warning(this, tr("加载 Trace 归档"), why);
        return;
    }
    m_traceArchiveMode = true;
    fillTrace(snap, /*syncConfig=*/true);
    if (m_traceHint != nullptr) {
        m_traceHint->setText(tr("归档「%1」 · %2")
                                 .arg(QFileInfo(path).fileName(), m_traceHint->text()));
    }
}

// ===========================================================================
// Alarms (definitions in the project, state on the device)
// ===========================================================================
QWidget* DeviceManager::buildAlarmsPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(10, 10, 10, 10);
    lay->setSpacing(8);

    auto* g = new QGroupBox(tr("报警状态"), page);
    auto* gl = new QVBoxLayout(g);
    auto* bar = new QHBoxLayout;
    bar->addWidget(new QLabel(tr("按组："), g));
    m_alarmGroupFilter = new QComboBox(g);
    m_alarmGroupFilter->setObjectName(QStringLiteral("alarmGroupFilter"));
    m_alarmGroupFilter->setMinimumWidth(140);
    bar->addWidget(m_alarmGroupFilter);
    bar->addWidget(new QLabel(tr("语言："), g));
    m_alarmLanguage = new QComboBox(g);
    m_alarmLanguage->setObjectName(QStringLiteral("alarmLanguage"));
    m_alarmLanguage->setMinimumWidth(110);
    m_alarmLanguage->addItem(tr("缺省"), QString());
    bar->addWidget(m_alarmLanguage);
    m_alarmSummary = new QLabel(tr("—"), g);
    m_alarmSummary->setObjectName(QStringLiteral("hintLabel"));
    bar->addWidget(m_alarmSummary, 1);
    auto* refreshBtn = new QPushButton(tr("刷新"), g);
    auto* raiseBtn = new QPushButton(tr("触发事件"), g);
    auto* ackSelBtn = new QPushButton(tr("确认选中"), g);
    auto* ackAllBtn = new QPushButton(tr("全部确认"), g);
    raiseBtn->setObjectName(QStringLiteral("alarmRaiseEvent"));
    raiseBtn->setToolTip(tr("手动触发选中的事件型（Event）报警"));
    ackSelBtn->setObjectName(QStringLiteral("alarmAckSelected"));
    ackAllBtn->setObjectName(QStringLiteral("alarmAckAll"));
    bar->addWidget(refreshBtn);
    bar->addWidget(raiseBtn);
    bar->addWidget(ackSelBtn);
    bar->addWidget(ackAllBtn);
    gl->addLayout(bar);

    m_alarmHint = new QLabel(
        tr("工程里还没有报警配置：在 Application → 报警配置 里添加（定义随工程下载到设备）。"),
        g);
    m_alarmHint->setObjectName(QStringLiteral("hintLabel"));
    m_alarmHint->setWordWrap(true);
    gl->addWidget(m_alarmHint);

    m_alarmTable = MakeTable(
        {tr("状态"), tr("名称"), tr("等级"), tr("变量"), tr("当前值"), tr("消息"), tr("锁存值")}, g);
    m_alarmTable->setObjectName(QStringLiteral("alarmTable"));
    gl->addWidget(m_alarmTable, 1);
    lay->addWidget(g, 2);

    auto* gh = new QGroupBox(tr("报警历史"), page);
    auto* ghl = new QVBoxLayout(gh);
    auto* hbar = new QHBoxLayout;
    auto* exportBtn = new QPushButton(tr("导出 CSV…"), gh);
    exportBtn->setObjectName(QStringLiteral("alarmExportCsv"));
    auto* hhint = new QLabel(tr("导出的是设备侧现存的历史（对侧同样是上位机侧生成 CSV）"),
                             gh);
    hhint->setObjectName(QStringLiteral("hintLabel"));
    hbar->addWidget(exportBtn);
    hbar->addWidget(hhint, 1);
    ghl->addLayout(hbar);
    m_alarmEvents = MakeTable(
        {tr("时间"), tr("事件"), tr("名称"), tr("等级"), tr("消息")}, gh);
    m_alarmEvents->setObjectName(QStringLiteral("alarmEvents"));
    ghl->addWidget(m_alarmEvents);
    lay->addWidget(gh, 1);

    connect(refreshBtn, &QPushButton::clicked, this, [this] { refreshAlarms(); });
    connect(raiseBtn, &QPushButton::clicked, this, [this] { raiseSelectedAlarmEvent(); });
    connect(ackSelBtn, &QPushButton::clicked, this, [this] { ackSelectedAlarms(); });
    connect(ackAllBtn, &QPushButton::clicked, this, [this] { ackAllAlarms(); });
    // 换过滤项就重取一次：设备侧一条真相，本地不做二次缓存（页面上本来就在轮询）。
    connect(m_alarmGroupFilter, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { refreshAlarms(); });
    // 语言切换也重取：消息文本由设备侧按文本列表取词，不在本地缓存两份。
    connect(m_alarmLanguage, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { refreshAlarms(); });
    connect(exportBtn, &QPushButton::clicked, this, [this] { exportAlarmCsv(); });
    return page;
}

void DeviceManager::refreshAlarms()
{
    if (!m_client.IsConnected() || m_alarmsBusy) return;
    m_alarmsBusy = true;
    QJsonObject body;
    body[QStringLiteral("maxEvents")] = 200;
    if (m_alarmLanguage != nullptr) {
        const QString lang = m_alarmLanguage->currentData().toString();
        if (!lang.isEmpty()) body[QStringLiteral("lang")] = lang;
    }
    req(S(proto::Service::GetAlarms), body, [this](const QJsonObject& r) {
        m_alarmsBusy = false;
        if (r.value(QStringLiteral("ok")).toBool()) fillAlarms(r);
    });
}

void DeviceManager::fillAlarms(const QJsonObject& r)
{
    const QJsonArray alarms = r.value(QStringLiteral("alarms")).toArray();
    const int configured = r.value(QStringLiteral("configured")).toInt();
    QString summary = tr("配置 %1 条 · 活动 %2 · 未确认 %3")
                          .arg(configured)
                          .arg(r.value(QStringLiteral("active")).toInt())
                          .arg(r.value(QStringLiteral("unacked")).toInt());
    // 上一次确认被类权限拒掉的报警：摘要每拍重建，所以提示挂在成员上一起拼出来。
    if (!m_alarmAckDeniedNote.isEmpty()) summary += QStringLiteral(" · ") + m_alarmAckDeniedNote;
    m_alarmSummary->setText(summary);
    m_alarmHint->setVisible(configured == 0);

    // 按组过滤。对侧的可视化元素拿的就是"组名列表或 __All"这一串
    //（[AO]AlarmManagerToolkit.cs:14-59），这里照做，另加一项"未分组"—— 本方的组还是
    // 引用而不是容器，留空是合法状态（见 §34）。
    if (m_alarmGroupFilter != nullptr) {
        QList<QPair<QString, QString>> wantItems;
        wantItems.append({tr("全部组"), QStringLiteral("__all")});
        wantItems.append({tr("（未分组）"), QStringLiteral("__none")});
        for (const QJsonValue& v : r.value(QStringLiteral("groups")).toArray())
            wantItems.append({v.toString(), v.toString()});
        bool same = (m_alarmGroupFilter->count() == wantItems.size());
        for (int i = 0; same && i < wantItems.size(); ++i) {
            if (m_alarmGroupFilter->itemText(i) != wantItems[i].first ||
                m_alarmGroupFilter->itemData(i).toString() != wantItems[i].second)
                same = false;
        }
        if (!same) {
            const QString keep = m_alarmGroupFilter->currentData().toString();
            const QSignalBlocker blocker(m_alarmGroupFilter);
            m_alarmGroupFilter->clear();
            for (const auto& it : wantItems)
                m_alarmGroupFilter->addItem(it.first, it.second);
            const int idx = m_alarmGroupFilter->findData(keep);
            m_alarmGroupFilter->setCurrentIndex(idx < 0 ? 0 : idx);
        }
    }
    const QString want = m_alarmGroupFilter != nullptr
                             ? m_alarmGroupFilter->currentData().toString()
                             : QStringLiteral("__all");
    QJsonArray shown;
    for (const QJsonValue& v : alarms) {
        if (AlarmGroupMatches(v.toObject().value(QStringLiteral("group")).toString(), want))
            shown.append(v);
    }
    if (m_alarmGroupFilter != nullptr) {
        const bool filtered = shown.size() != alarms.size();
        if (filtered != m_alarmFilterActiveStyle) {
            m_alarmFilterActiveStyle = filtered;
            m_alarmGroupFilter->setStyleSheet(
                filtered ? QStringLiteral("color:%1; font-weight:600;")
                               .arg(ladderapp::SemanticHex(ladderapp::SemanticRole::Warning))
                         : QString());
        }
    }
    // 文本列表语言：首项"缺省"= 不传 lang（各组用自己的缺省列）；其余项来自设备
    // 汇总的语言表（缺省语言码本身也在表里，选中它结果相同）。
    if (m_alarmLanguage != nullptr) {
        QList<QPair<QString, QString>> wantLangs;
        wantLangs.append({tr("缺省"), QString()});
        for (const QJsonValue& v : r.value(QStringLiteral("languages")).toArray()) {
            const QString code = v.toString();
            if (!code.isEmpty()) wantLangs.append({code, code});
        }
        bool same = (m_alarmLanguage->count() == wantLangs.size());
        for (int i = 0; same && i < wantLangs.size(); ++i) {
            if (m_alarmLanguage->itemText(i) != wantLangs[i].first ||
                m_alarmLanguage->itemData(i).toString() != wantLangs[i].second)
                same = false;
        }
        if (!same) {
            const QString keep = m_alarmLanguage->currentData().toString();
            const QSignalBlocker blocker(m_alarmLanguage);
            m_alarmLanguage->clear();
            for (const auto& it : wantLangs)
                m_alarmLanguage->addItem(it.first, it.second);
            const int idx = m_alarmLanguage->findData(keep);
            m_alarmLanguage->setCurrentIndex(idx < 0 ? 0 : idx);
        }
    }

    m_alarmTable->setUpdatesEnabled(false);
    if (m_alarmTable->rowCount() != shown.size()) m_alarmTable->setRowCount(shown.size());
    for (int i = 0; i < shown.size(); ++i) {
        const QJsonObject a = shown[i].toObject();
        const bool active = a.value(QStringLiteral("active")).toBool();
        const bool acked = a.value(QStringLiteral("acked")).toBool();
        const bool enabled = a.value(QStringLiteral("enabled")).toBool();
        const bool pending = a.value(QStringLiteral("pending")).toBool();
        const QString className = a.value(QStringLiteral("class")).toString();
        const QString ackMethod = a.value(QStringLiteral("ack")).toString();
        const int priority = a.value(QStringLiteral("priority")).toInt(100);
        QString state;
        if (!enabled) state = tr("已停用");
        else if (a.value(QStringLiteral("shadowed")).toBool())
            // 纹波抑制：报警照旧活动，只是被活动中的上级自动确认了，不该再算"未确认"
            state = tr("活动 · 上级已自动确认");
        else if (active) state = acked ? tr("活动") : tr("活动 · 未确认");
        else if (pending) state = tr("待决（延时未到）");
        else state = acked ? tr("正常") : tr("已恢复 · 未确认");
        // 等级列印的是**类名**（用户数据，不翻译）：确认方式与归档都挂在类上，
        // 把名字翻成"错误/警告/信息"就把用户自己起的那个档弄丢了。
        QString level = className;
        QString tip = tr("优先级 %1 · 确认方式 %2").arg(priority).arg(ackMethod);
        if (a.value(QStringLiteral("archiving")).toBool())
            tip += tr(" · 事件写入报警历史");
        QString value = tr("—");
        if (a.value(QStringLiteral("readable")).toBool()) {
            value = QString::number(a.value(QStringLiteral("value")).toDouble());
        } else {
            value = tr("读不到");
        }
        QString latchText = tr("—");
        const QJsonObject latchObj = a.value(QStringLiteral("latchValues")).toObject();
        if (!latchObj.isEmpty()) {
            QStringList parts;
            for (auto it = latchObj.constBegin(); it != latchObj.constEnd(); ++it) {
                parts << (it.key() + QLatin1Char('=') +
                          (it.value().isString() ? it.value().toString()
                                                 : QString::number(it.value().toDouble())));
            }
            latchText = parts.join(QStringLiteral(", "));
        }
        const QJsonObject dispObj = a.value(QStringLiteral("display")).toObject();
        const QColor dispFg = dispObj.contains(QStringLiteral("fgColor"))
                                  ? QColor(dispObj.value(QStringLiteral("fgColor")).toString())
                                  : QColor();
        const QColor dispBg = dispObj.contains(QStringLiteral("bgColor"))
                                  ? QColor(dispObj.value(QStringLiteral("bgColor")).toString())
                                  : QColor();
        const bool dispBold = dispObj.value(QStringLiteral("bold")).toBool(false);
        const bool dispItalic = dispObj.value(QStringLiteral("italic")).toBool(false);
        const QString dispFontName = dispObj.value(QStringLiteral("fontName")).toString();
        const int dispFontSize = dispObj.value(QStringLiteral("fontSize")).toInt(0);

        const QString alarmName = a.value(QStringLiteral("name")).toString();
        const QStringList cols = {state,
                                  alarmName,
                                  level,
                                  a.value(QStringLiteral("var")).toString(),
                                  value,
                                  a.value(QStringLiteral("message")).toString(),
                                  latchText};
        const QFont baseFont = m_alarmTable->font();
        for (int c = 0; c < cols.size(); ++c) {
            QTableWidgetItem* item = m_alarmTable->item(i, c);
            if (item == nullptr) {
                item = new QTableWidgetItem(cols[c]);
                m_alarmTable->setItem(i, c, item);
            } else if (item->text() != cols[c]) {
                item->setText(cols[c]);
            }
            QBrush wantFg;
            if (c == 0) {
                // Name is the ack key; keep it on the row instead of re-parsing text.
                if (item->data(Qt::UserRole).toString() != alarmName)
                    item->setData(Qt::UserRole, alarmName);
                if (!acked)
                    wantFg = QBrush(ladderapp::SemanticColor(ladderapp::SemanticRole::Error));
                else if (active)
                    wantFg = QBrush(ladderapp::SemanticColor(ladderapp::SemanticRole::Warning));
                else if (!enabled)
                    wantFg = QBrush(ladderapp::SemanticColor(ladderapp::SemanticRole::Muted));
            }
            if (dispFg.isValid()) wantFg = QBrush(dispFg);
            if (item->foreground() != wantFg) item->setForeground(wantFg);
            const QBrush wantBg = dispBg.isValid() ? QBrush(dispBg) : QBrush();
            if (item->background() != wantBg) item->setBackground(wantBg);
            QFont wantFont = baseFont;
            if (dispBold || dispItalic || !dispFontName.isEmpty() || dispFontSize > 0) {
                if (!dispFontName.isEmpty()) wantFont.setFamily(dispFontName);
                if (dispFontSize > 0) wantFont.setPointSize(dispFontSize);
                if (dispBold) wantFont.setBold(true);
                if (dispItalic) wantFont.setItalic(true);
            }
            if (item->font() != wantFont) item->setFont(wantFont);
            const QString wantTip = (c == 2) ? tip : QString();
            if (item->toolTip() != wantTip) item->setToolTip(wantTip);
        }
    }
    m_alarmTable->setUpdatesEnabled(true);

    const QJsonArray events = r.value(QStringLiteral("events")).toArray();
    m_alarmEventCache = events;   // 「导出 CSV」用的就是这一份（与表格同源，不另取一次）
    m_alarmEvents->setUpdatesEnabled(false);
    if (m_alarmEvents->rowCount() != events.size()) m_alarmEvents->setRowCount(events.size());
    // newest first: the operator wants the latest event at the top
    for (int i = 0; i < events.size(); ++i) {
        const QJsonObject e = events[events.size() - 1 - i].toObject();
        const QString kind = e.value(QStringLiteral("event")).toString();
        // Distinct from the nav label "Alarms": these are event names in a column.
        QString kindText = kind == QLatin1String("raised")   ? tr("报警发生")
                           : kind == QLatin1String("cleared") ? tr("已恢复")
                           : kind == QLatin1String("autoack") ? tr("上级自动确认")
                                                              : tr("已确认");
        QString time = e.value(QStringLiteral("wallClock")).toString();
        if (time.isEmpty())
            time = tr("%1 ms").arg(static_cast<qint64>(
                e.value(QStringLiteral("uptimeMs")).toDouble()));
        // 历史行里的类名/优先级是**事件发生当时**钉进去的：类后来改名或删掉，
        // 这条记录仍然说得出当时是哪一档。
        QString msgText = e.value(QStringLiteral("message")).toString();
        const QJsonObject evLatch = e.value(QStringLiteral("latchValues")).toObject();
        QString evLatchTip;
        if (!evLatch.isEmpty()) {
            QStringList parts;
            for (auto it = evLatch.constBegin(); it != evLatch.constEnd(); ++it) {
                parts << (it.key() + QLatin1Char('=') +
                          (it.value().isString() ? it.value().toString()
                                                 : QString::number(it.value().toDouble())));
            }
            evLatchTip = tr("锁存值: %1").arg(parts.join(QStringLiteral(", ")));
            msgText += QStringLiteral(" [") + parts.join(QStringLiteral(", ")) + QLatin1Char(']');
        }
        const QStringList cols = {time, kindText,
                                  e.value(QStringLiteral("name")).toString(),
                                  e.value(QStringLiteral("class")).toString(),
                                  msgText};
        for (int c = 0; c < cols.size(); ++c) {
            QTableWidgetItem* it = m_alarmEvents->item(i, c);
            if (it == nullptr) {
                it = new QTableWidgetItem(cols[c]);
                m_alarmEvents->setItem(i, c, it);
            } else if (it->text() != cols[c]) {
                it->setText(cols[c]);
            }
            if (it->toolTip() != evLatchTip) it->setToolTip(evLatchTip);
        }
    }
    m_alarmEvents->setUpdatesEnabled(true);
}

void DeviceManager::exportAlarmCsv()
{
    if (m_alarmEventCache.isEmpty()) {
        QMessageBox::information(this, tr("导出报警历史"),
                                 tr("还没有历史：先连上设备并刷新「报警」页。"));
        return;
    }
    // 配置项照对侧那份模型（[AE]AlarmStorageExportConfigController.cs）：
    // 全部 / 起止时间戳 / 排版（formatted 与 raw 两个 writer）。
    QDialog dlg(this);
    dlg.setWindowTitle(tr("导出报警历史"));
    auto* lay = new QFormLayout(&dlg);
    auto* allBox = new QCheckBox(tr("导出全部记录"), &dlg);
    allBox->setObjectName(QStringLiteral("alarmExportAll"));
    allBox->setChecked(true);
    const QDateTime now = QDateTime::currentDateTime();
    auto* from = new QDateTimeEdit(now.addDays(-7), &dlg);
    from->setObjectName(QStringLiteral("alarmExportFrom"));
    from->setCalendarPopup(true);
    from->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    from->setEnabled(false);
    auto* to = new QDateTimeEdit(now, &dlg);
    to->setObjectName(QStringLiteral("alarmExportTo"));
    to->setCalendarPopup(true);
    to->setDisplayFormat(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
    to->setEnabled(false);
    auto* fmt = new QComboBox(&dlg);
    fmt->setObjectName(QStringLiteral("alarmExportFormat"));
    fmt->addItem(tr("排版（给人看）"), true);
    fmt->addItem(tr("原始（给脚本读）"), false);
    auto* sepCombo = new QComboBox(&dlg);
    sepCombo->setObjectName(QStringLiteral("alarmExportSep"));
    sepCombo->addItem(tr("逗号 (,)"), QStringLiteral(","));
    sepCombo->addItem(tr("分号 (;)"), QStringLiteral(";"));
    sepCombo->addItem(tr("制表符 (Tab)"), QStringLiteral("\t"));
    auto* dateFmt = new QComboBox(&dlg);
    dateFmt->setObjectName(QStringLiteral("alarmExportDateFmt"));
    dateFmt->setEditable(true);
    dateFmt->addItems({QStringLiteral("yyyy-MM-dd"), QStringLiteral("dd.MM.yyyy"), QStringLiteral("MM/dd/yyyy")});
    auto* timeFmt = new QComboBox(&dlg);
    timeFmt->setObjectName(QStringLiteral("alarmExportTimeFmt"));
    timeFmt->setEditable(true);
    timeFmt->addItems({QStringLiteral("HH:mm:ss.zzz"), QStringLiteral("HH:mm:ss")});
    auto* realPrec = new QSpinBox(&dlg);
    realPrec->setObjectName(QStringLiteral("alarmExportRealPrec"));
    realPrec->setRange(0, 6);
    realPrec->setValue(3);
    auto* hint = new QLabel(&dlg);
    hint->setObjectName(QStringLiteral("alarmExportHint"));
    hint->setWordWrap(true);
    lay->addRow(allBox);
    lay->addRow(tr("起始："), from);
    lay->addRow(tr("结束："), to);
    lay->addRow(tr("排版："), fmt);
    lay->addRow(tr("分隔符："), sepCombo);
    lay->addRow(tr("日期格式："), dateFmt);
    lay->addRow(tr("时间格式："), timeFmt);
    lay->addRow(tr("浮点小数位："), realPrec);
    lay->addRow(hint);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    lay->addRow(btns);

    // 命中条数实时给出来：筛完是 0 条就别让人导出一份只有表头的文件。
    auto recompute = [this, &dlg, allBox, from, to, hint, btns] {
        const bool all = allBox->isChecked();
        const QDateTime f = from->dateTime();
        const QDateTime t = to->dateTime();
        if (!all && f >= t) {
            // 对侧同一条报错：起止反了又没勾全部，不是"想要全部"，是填错了
            hint->setText(tr("起始时间必须早于结束时间（当前区间取不到任何记录）。"));
            hint->setStyleSheet(QStringLiteral("color:#e06c6c;"));
            btns->button(QDialogButtonBox::Ok)->setEnabled(false);
            return;
        }
        btns->button(QDialogButtonBox::Ok)->setEnabled(true);
        const int total = m_alarmEventCache.size();
        if (all) {
            hint->setText(tr("共 %1 条记录").arg(total));
        } else {
            const int kept = FilterAlarmEventsByTime(m_alarmEventCache, f, t).size();
            hint->setText(tr("区间内 %1 条 / 共 %2 条（没有时间的记录不计入）")
                              .arg(kept)
                              .arg(total));
        }
        hint->setStyleSheet(QString());
        Q_UNUSED(&dlg);
    };
    connect(allBox, &QCheckBox::toggled, &dlg, [allBox, from, to, recompute](bool on) {
        from->setEnabled(!on);
        to->setEnabled(!on);
        recompute();
        Q_UNUSED(allBox);
    });
    connect(from, &QDateTimeEdit::dateTimeChanged, &dlg, [recompute](const QDateTime&) {
        recompute();
    });
    connect(to, &QDateTimeEdit::dateTimeChanged, &dlg, [recompute](const QDateTime&) {
        recompute();
    });
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    recompute();
    if (dlg.exec() != QDialog::Accepted) return;

    QJsonArray picked = m_alarmEventCache;
    if (!allBox->isChecked())
        picked = FilterAlarmEventsByTime(picked, from->dateTime(), to->dateTime());
    if (picked.isEmpty()) {
        QMessageBox::information(this, tr("导出报警历史"), tr("区间内没有记录。"));
        return;
    }
    const bool formatted = fmt->currentData().toBool();
    const QString path = QFileDialog::getSaveFileName(
        this, tr("导出报警历史"),
        formatted ? QStringLiteral("alarm_history.csv")
                  : QStringLiteral("alarm_history_raw.csv"),
        tr("CSV 文件 (*.csv)"));
    if (path.isEmpty()) return;
    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(this, tr("导出报警历史"), tr("无法写入 %1").arg(path));
        return;
    }
    AlarmCsvOptions csvOpts;
    csvOpts.sep = sepCombo->currentData().toString();
    csvOpts.dateFormat = dateFmt->currentText().trimmed();
    csvOpts.timeFormat = timeFmt->currentText().trimmed();
    csvOpts.realPrecision = realPrec->value();
    const QByteArray bytes = AlarmHistoryToCsv(picked, formatted, csvOpts).toUtf8();
    if (f.write(bytes) != bytes.size())
        QMessageBox::warning(this, tr("导出报警历史"), tr("写入不完整：%1").arg(path));
    f.close();
}

void DeviceManager::ackSelectedAlarms()
{
    if (!m_client.IsConnected()) return;
    QJsonArray names;
    const auto rows = m_alarmTable->selectionModel() != nullptr
                          ? m_alarmTable->selectionModel()->selectedRows()
                          : QModelIndexList();
    for (const QModelIndex& idx : rows) {
        if (QTableWidgetItem* it = m_alarmTable->item(idx.row(), 0))
            names.append(it->data(Qt::UserRole).toString());
    }
    if (names.isEmpty()) {
        m_alarmSummary->setText(tr("先选中要确认的报警行（或点「全部确认」）"));
        return;
    }
    QJsonObject body;
    body[QStringLiteral("names")] = names;
    req(S(proto::Service::AckAlarms), body, [this](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            m_alarmSummary->setText(
                tr("确认失败：%1").arg(r.value(QStringLiteral("message")).toString()));
            return;
        }
        QStringList denied;
        for (const auto& v : r.value(QStringLiteral("denied")).toArray())
            denied << v.toString();
        m_alarmAckDeniedNote =
            denied.isEmpty()
                ? QString()
                : tr("%1 条因报警类权限未确认：%2")
                      .arg(denied.size())
                      .arg(denied.join(QStringLiteral(", ")));
        refreshAlarms();
    });
}

void DeviceManager::ackAllAlarms()
{
    if (!m_client.IsConnected()) return;
    QJsonObject body;
    body[QStringLiteral("all")] = true;
    req(S(proto::Service::AckAlarms), body, [this](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            m_alarmSummary->setText(
                tr("确认失败：%1").arg(r.value(QStringLiteral("message")).toString()));
            return;
        }
        QStringList denied;
        for (const auto& v : r.value(QStringLiteral("denied")).toArray())
            denied << v.toString();
        m_alarmAckDeniedNote =
            denied.isEmpty()
                ? QString()
                : tr("%1 条因报警类权限未确认：%2")
                      .arg(denied.size())
                      .arg(denied.join(QStringLiteral(", ")));
        refreshAlarms();
    });
}

void DeviceManager::raiseSelectedAlarmEvent()
{
    if (!m_client.IsConnected()) return;
    const auto rows = m_alarmTable->selectionModel() != nullptr
                          ? m_alarmTable->selectionModel()->selectedRows()
                          : QModelIndexList();
    if (rows.isEmpty()) {
        m_alarmSummary->setText(tr("请先选中一条事件型（Event）报警行"));
        return;
    }
    QTableWidgetItem* it = m_alarmTable->item(rows.first().row(), 0);
    const QString name = it != nullptr ? it->data(Qt::UserRole).toString() : QString();
    if (name.isEmpty()) return;
    QJsonObject body;
    body[QStringLiteral("name")] = name;
    req(S(proto::Service::RaiseAlarmEvent), body, [this, name](const QJsonObject& r) {
        if (!r.value(QStringLiteral("ok")).toBool()) {
            m_alarmSummary->setText(
                tr("触发事件报警失败：%1").arg(r.value(QStringLiteral("message")).toString()));
            return;
        }
        m_alarmSummary->setText(tr("已触发事件报警：%1").arg(name));
        refreshAlarms();
    });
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
    const char* labels[4] = {QT_TRANSLATE_NOOP("QObject", "线圈"), QT_TRANSLATE_NOOP("QObject", "离散输入"), QT_TRANSLATE_NOOP("QObject", "保持寄存器"), QT_TRANSLATE_NOOP("QObject", "输入寄存器")};
    for (int reg = 0; reg < 4; ++reg) {
        const QJsonArray arr =
            map.value(QLatin1String(kRegions[reg].jsonKey)).toArray();
        for (const auto& v : arr) {
            const QJsonObject e = v.toObject();
            const int r = m_mbMap->rowCount();
            m_mbMap->insertRow(r);
            auto* regionItem =
                new QTableWidgetItem(QObject::tr(labels[reg]));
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
    // 每次浏览领一个号：连接成功会自动浏览一次，用户点「浏览节点」又是一次，
    // 两次并发时**后发起的**才是用户想看的，先发起的那次结果直接丢掉
    // （否则它会先清表再重填，把用户已经选中的行连选中态一起抹掉）。
    const int gen = ++m_uaBrowseGen;
    // 重填后按 nodeId 选回原来那一行：后台刷新不该改变"我正看着哪个节点"。
    QString keep;
    if (const int r = m_uaNodes->currentRow(); r >= 0) {
        if (const QTableWidgetItem* it = m_uaNodes->item(r, kUaNodeId))
            keep = it->text();
    }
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
        [this, gen, keep](bool ok, const QVariant& v, const QString& err) {
            if (gen != m_uaBrowseGen) return;   // 已有更新的一次浏览在跑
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
            auto finish = [this, rows, counter, meta, gen, keep] {
                if (--(*counter) != 0) return;
                if (gen != m_uaBrowseGen) return;   // 已被更新的一次浏览取代
                std::sort(rows->begin(), rows->end());
                m_uaNodes->setRowCount(0);
                for (const QStringList& row : *rows) {
                    const int r = m_uaNodes->rowCount();
                    m_uaNodes->insertRow(r);
                    for (int c = 0; c < row.size(); ++c)
                        m_uaNodes->setItem(r, c, new QTableWidgetItem(row[c]));
                }
                // 选回刷新前那一行（节点不在了就不选，别乱指）
                if (!keep.isEmpty()) {
                    for (int r = 0; r < m_uaNodes->rowCount(); ++r) {
                        const QTableWidgetItem* it = m_uaNodes->item(r, kUaNodeId);
                        if (it != nullptr && it->text() == keep) {
                            m_uaNodes->selectRow(r);
                            break;
                        }
                    }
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

// ===========================================================================
// 用户与组（身份）
// ===========================================================================
namespace {

// 用户编辑框：新增用户（名字可填）与改口令（名字/组只读）共用一个形态。
// 组下拉的选项来自设备的 GetUsers（固定四档），不在界面上另写一份 —— 两处各写
// 一份，迟早出现"界面能选、设备不认"的组名。
class UserEditDialog : public QDialog {
public:
    UserEditDialog(QWidget* parent, const QString& title,
                   const QVector<QPair<QString, QString>>& groups, const QString& name,
                   const QString& group, bool nameEditable)
        : QDialog(parent)
    {
        setWindowTitle(title);
        auto* form = new QFormLayout;
        // 这个对话框是用户页的一部分，译文统一挂在 DeviceManager 上下文下
        // （QDialog 子类的 tr() 会落到 UserEditDialog 上下文，英文界面会漏回中文）。
        m_name = new QLineEdit(name, this);
        m_name->setReadOnly(!nameEditable);
        form->addRow(DeviceManager::tr("用户名"), m_name);
        m_group = new QComboBox(this);
        for (const auto& g : groups) m_group->addItem(g.second, g.first);
        if (!group.isEmpty()) {
            const int idx = m_group->findData(group);
            if (idx >= 0) m_group->setCurrentIndex(idx);
        }
        m_group->setEnabled(nameEditable);   // 改组走表格里的"组"列，不在这里改
        form->addRow(DeviceManager::tr("组"), m_group);
        m_pass = new QLineEdit(this);
        m_pass->setEchoMode(QLineEdit::Password);
        m_pass->setPlaceholderText(DeviceManager::tr("至少 4 个字符"));
        form->addRow(DeviceManager::tr("口令"), m_pass);

        auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
        auto* lay = new QVBoxLayout(this);
        lay->addLayout(form);
        lay->addWidget(bb);
        resize(380, 170);
    }
    QString Name() const { return m_name->text().trimmed(); }
    QString Group() const { return m_group->currentData().toString(); }
    QString Password() const { return m_pass->text(); }

private:
    QLineEdit* m_name{nullptr};
    QComboBox* m_group{nullptr};
    QLineEdit* m_pass{nullptr};
};

// 用户表"组"列现在是下拉框：取 id 时先看单元格控件，再看普通 item。
// 两处都读会让"界面显示 A、下发 B"这类错有机会发生，所以只留这一个入口。
QString UserGroupAt(const QTableWidget* table, int row)
{
    if (table == nullptr || row < 0) return QStringLiteral("Guest");
    if (auto* cb = qobject_cast<QComboBox*>(table->cellWidget(row, 1)))
        return cb->currentData().toString();
    return QStringLiteral("Guest");
}

}  // namespace

QWidget* DeviceManager::buildUsersPage()
{
    auto* page = new QWidget;
    auto* lay = new QVBoxLayout(page);

    m_loginState = new QLabel(page);
    QFont lf = m_loginState->font();
    lf.setBold(true);
    m_loginState->setFont(lf);
    lay->addWidget(m_loginState);

    m_userHint = new QLabel(page);
    m_userHint->setWordWrap(true);
    lay->addWidget(m_userHint);

    auto* btns = new QHBoxLayout;
    auto* addBtn = new QPushButton(tr("添加用户…"), page);
    auto* passBtn = new QPushButton(tr("改口令…"), page);
    auto* delBtn = new QPushButton(tr("删除用户"), page);
    auto* refreshBtn = new QPushButton(tr("刷新"), page);
    btns->addWidget(addBtn);
    btns->addWidget(passBtn);
    btns->addWidget(delBtn);
    btns->addStretch(1);
    btns->addWidget(refreshBtn);
    lay->addLayout(btns);

    m_users = MakeTable({tr("用户名"), tr("组"), tr("启用"), tr("口令")}, page);
    m_users->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_users->setSelectionMode(QAbstractItemView::SingleSelection);
    lay->addWidget(m_users, 2);

    auto* policyBox = new QGroupBox(tr("口令复杂度策略"), page);
    auto* policyRow = new QHBoxLayout(policyBox);
    policyRow->addWidget(new QLabel(tr("最小长度:"), policyBox));
    m_policyMinLen = new QSpinBox(policyBox);
    m_policyMinLen->setObjectName(QStringLiteral("userPolicyMinLen"));
    m_policyMinLen->setRange(static_cast<int>(ladderapp::kMinPasswordLength), 64);
    m_policyMinLen->setValue(static_cast<int>(ladderapp::kMinPasswordLength));
    m_policyMinLen->setSuffix(tr(" 位"));
    policyRow->addWidget(m_policyMinLen);
    m_policyUpper = new QCheckBox(tr("含大写字母"), policyBox);
    m_policyUpper->setObjectName(QStringLiteral("userPolicyUpper"));
    policyRow->addWidget(m_policyUpper);
    m_policyLower = new QCheckBox(tr("含小写字母"), policyBox);
    m_policyLower->setObjectName(QStringLiteral("userPolicyLower"));
    policyRow->addWidget(m_policyLower);
    m_policyDigit = new QCheckBox(tr("含数字"), policyBox);
    m_policyDigit->setObjectName(QStringLiteral("userPolicyDigit"));
    policyRow->addWidget(m_policyDigit);
    m_policySpecial = new QCheckBox(tr("含特殊符号"), policyBox);
    m_policySpecial->setObjectName(QStringLiteral("userPolicySpecial"));
    policyRow->addWidget(m_policySpecial);
    policyRow->addStretch();
    auto* applyPolicyBtn = new QPushButton(tr("应用策略"), policyBox);
    applyPolicyBtn->setObjectName(QStringLiteral("userPolicyApply"));
    policyRow->addWidget(applyPolicyBtn);
    lay->addWidget(policyBox);

    auto* grpCap = new QLabel(tr("组与权限（固定四档）"), page);
    QFont gf = grpCap->font();
    gf.setBold(true);
    grpCap->setFont(gf);
    lay->addWidget(grpCap);
    // 表头写「组权限」而不是「权限」：后者已被 OPC UA 节点表当作"访问级别"用掉了
    // （同一个源串只能有一份译文，否则英文界面里这列表头会变成 Access）。
    m_groups = MakeTable({tr("组"), tr("组权限")}, page);
    m_groups->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_groups->horizontalHeader()->setStretchLastSection(true);
    lay->addWidget(m_groups, 1);

    auto* note = new QLabel(
        tr("权限由组决定：管理员可改设备设置与用户表；开发者可下载程序、强制变量；"
           "操作员可启停与写变量；访客只能查看。修改用户表需要管理权限，"
           "且设备要求至少保留一个启用中的管理员。"), page);
    note->setWordWrap(true);
    lay->addWidget(note);

    connect(addBtn, &QPushButton::clicked, this, &DeviceManager::addUser);
    connect(passBtn, &QPushButton::clicked, this, &DeviceManager::changeUserPassword);
    connect(delBtn, &QPushButton::clicked, this, &DeviceManager::removeUser);
    connect(refreshBtn, &QPushButton::clicked, this, [this] { readUsers(); });
    connect(applyPolicyBtn, &QPushButton::clicked, this, [this] { sendUsers(); });
    // 第 2 列“启用”复选框改动同步下发设备（readUsers 内已有 QSignalBlocker 防递归）
    connect(m_users, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (it != nullptr && it->column() == 2) sendUsers();
    });
    registerOp(addBtn);
    registerOp(passBtn);
    registerOp(delBtn);
    registerOp(refreshBtn);
    registerOp(applyPolicyBtn);

    updateLoginLabel();
    return page;
}

ladderapp::PasswordPolicy DeviceManager::CurrentPasswordPolicy() const
{
    ladderapp::PasswordPolicy p;
    if (m_policyMinLen != nullptr) p.minLength = m_policyMinLen->value();
    if (m_policyUpper != nullptr) p.requireUpper = m_policyUpper->isChecked();
    if (m_policyLower != nullptr) p.requireLower = m_policyLower->isChecked();
    if (m_policyDigit != nullptr) p.requireDigit = m_policyDigit->isChecked();
    if (m_policySpecial != nullptr) p.requireSpecial = m_policySpecial->isChecked();
    return p;
}

void DeviceManager::ApplyPasswordPolicyJson(const QJsonObject& policyObj)
{
    const int minLen = std::clamp(
        policyObj.value(QStringLiteral("minLength"))
            .toInt(static_cast<int>(ladderapp::kMinPasswordLength)),
        static_cast<int>(ladderapp::kMinPasswordLength), 64);
    if (m_policyMinLen != nullptr) {
        const QSignalBlocker b(m_policyMinLen);
        m_policyMinLen->setValue(minLen);
    }
    if (m_policyUpper != nullptr) {
        const QSignalBlocker b(m_policyUpper);
        m_policyUpper->setChecked(
            policyObj.value(QStringLiteral("requireUpper")).toBool(false));
    }
    if (m_policyLower != nullptr) {
        const QSignalBlocker b(m_policyLower);
        m_policyLower->setChecked(
            policyObj.value(QStringLiteral("requireLower")).toBool(false));
    }
    if (m_policyDigit != nullptr) {
        const QSignalBlocker b(m_policyDigit);
        m_policyDigit->setChecked(
            policyObj.value(QStringLiteral("requireDigit")).toBool(false));
    }
    if (m_policySpecial != nullptr) {
        const QSignalBlocker b(m_policySpecial);
        m_policySpecial->setChecked(
            policyObj.value(QStringLiteral("requireSpecial")).toBool(false));
    }
}

void DeviceManager::updateLoginLabel()
{
    if (m_loginState == nullptr) return;
    if (!m_client.IsConnected()) {
        m_loginState->setText(tr("未连接"));
        return;
    }
    m_loginState->setText(
        m_loginUser.isEmpty() ? tr("未登录")
                              : tr("已登录：%1（组 %2）").arg(m_loginUser, m_loginGroup));
}

void DeviceManager::startAsyncLogin(int attempt)
{
    if (attempt >= 3) {
        m_connState->setText(tr("未登录，已断开"));
        doDisconnect();
        setConnectedUi(false);
        return;
    }
    if (m_loginDialog != nullptr) {
        m_loginDialog->close();
        m_loginDialog = nullptr;
    }

    auto* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose);
    dlg->setWindowModality(Qt::WindowModal);
    dlg->setWindowTitle(tr("登录设备"));
    m_loginDialog = dlg;

    auto* form = new QFormLayout;
    auto* user = new QLineEdit(dlg);
    auto* pass = new QLineEdit(dlg);
    pass->setEchoMode(QLineEdit::Password);
    form->addRow(tr("用户名"), user);
    form->addRow(tr("口令"), pass);

    auto* statusLbl = new QLabel(dlg);
    statusLbl->setWordWrap(true);
    statusLbl->setStyleSheet(QStringLiteral("color:#d9534f;"));
    statusLbl->hide();

    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, dlg);
    QPushButton* okBtn = bb->button(QDialogButtonBox::Ok);
    auto* lay = new QVBoxLayout(dlg);
    lay->addLayout(form);
    lay->addWidget(statusLbl);
    lay->addWidget(bb);
    dlg->resize(360, 170);

    struct LoginState {
        int attempts = 0;
        bool inFlight = false;
        bool succeeded = false;
    };
    auto st = std::make_shared<LoginState>();
    st->attempts = attempt;

    auto* timeoutTimer = new QTimer(dlg);
    timeoutTimer->setSingleShot(true);
    timeoutTimer->setInterval(5000);

    QPointer<DeviceManager> self(this);
    QPointer<QDialog> dlgPtr(dlg);

    auto handleFailure = [self, dlgPtr, okBtn, statusLbl, st](const QString& reason) {
        if (self == nullptr || dlgPtr == nullptr) return;
        st->inFlight = false;
        st->attempts += 1;
        if (st->attempts >= 3) {
            dlgPtr->reject();
            return;
        }
        if (okBtn != nullptr) okBtn->setEnabled(true);
        statusLbl->setText(tr("%1（剩余 %2 次尝试）").arg(reason).arg(3 - st->attempts));
        statusLbl->show();
    };

    connect(timeoutTimer, &QTimer::timeout, dlg, [st, handleFailure]() {
        if (!st->inFlight) return;
        handleFailure(tr("登录请求超时"));
    });

    connect(bb, &QDialogButtonBox::accepted, dlg,
            [self, dlgPtr, user, pass, okBtn, statusLbl, timeoutTimer, st, handleFailure]() {
                if (self == nullptr || dlgPtr == nullptr || st->inFlight) return;
                const QString u = user->text().trimmed();
                if (u.isEmpty()) {
                    statusLbl->setText(tr("请输入用户名"));
                    statusLbl->show();
                    return;
                }
                st->inFlight = true;
                if (okBtn != nullptr) okBtn->setEnabled(false);
                statusLbl->setText(tr("正在登录…"));
                statusLbl->show();
                timeoutTimer->start();

                self->m_client.Request(
                    S(proto::Service::Login),
                    QJsonObject{{QStringLiteral("user"), u},
                                {QStringLiteral("password"), pass->text()}},
                    [self, dlgPtr, timeoutTimer, st, handleFailure](const QJsonObject& reply) {
                        if (self == nullptr || dlgPtr == nullptr || !st->inFlight) return;
                        timeoutTimer->stop();
                        if (reply.value(QStringLiteral("ok")).toBool()) {
                            st->inFlight = false;
                            st->succeeded = true;
                            self->m_client.SetSessionToken(
                                reply.value(QStringLiteral("token")).toString());
                            self->m_loginUser = reply.value(QStringLiteral("user")).toString();
                            self->m_loginGroup = reply.value(QStringLiteral("group")).toString();
                            dlgPtr->accept();
                            self->finishConnected(self->m_hello);
                            return;
                        }
                        handleFailure(reply.value(QStringLiteral("message"))
                                          .toString(tr("登录失败")));
                    },
                    5000);
            });

    connect(bb, &QDialogButtonBox::rejected, dlg, &QDialog::reject);
    connect(dlg, &QDialog::finished, this, [self, st](int) {
        if (self == nullptr) return;
        self->m_loginDialog = nullptr;
        if (!st->succeeded) {
            self->m_connState->setText(tr("未登录，已断开"));
            self->doDisconnect();
            self->setConnectedUi(false);
        }
    });

    dlg->open();
}

void DeviceManager::readUsers(bool warn)
{
    req(S(proto::Service::GetUsers), QJsonObject{},
        [this, warn](const QJsonObject& r) {
            if (!warn && !r.value(QStringLiteral("ok")).toBool()) return;
            if (!requireOk(tr("读取用户表"), r)) return;
            fillUsers(r);
        });
}

void DeviceManager::fillUsers(const QJsonObject& r)
{
    m_usersVersion = static_cast<quint64>(r.value(QStringLiteral("version")).toDouble(0));
    // 组 id -> 显示名（设备给的固定四档）
    QHash<QString, QString> groupName;
    QVector<QPair<QString, QString>> groups;
    const QJsonArray garr = r.value(QStringLiteral("groups")).toArray();
    for (const auto& v : garr) {
        const QJsonObject g = v.toObject();
        const QString id = g.value(QStringLiteral("id")).toString();
        const QString zh = g.value(QStringLiteral("zh")).toString();
        groupName.insert(id, zh);
        groups.append(qMakePair(id, zh));
    }

    m_groups->setRowCount(0);
    for (const auto& v : garr) {
        const QJsonObject g = v.toObject();
        QStringList perms;
        for (const auto& p : g.value(QStringLiteral("permissions")).toArray()) {
            const QString id = p.toString();
            // 权限 id -> 中文（与协议侧的 PermissionNames 同名同序）
            static const QHash<QString, QString> kZh = {
                {QStringLiteral("view"), tr("查看")},
                {QStringLiteral("write"), tr("写变量")},
                {QStringLiteral("force"), tr("强制")},
                {QStringLiteral("runstop"), tr("运行/停止")},
                {QStringLiteral("download"), tr("下载程序")},
                {QStringLiteral("manage"), tr("管理设备")},
            };
            perms << kZh.value(id, id);
        }
        const int row = m_groups->rowCount();
        m_groups->insertRow(row);
        m_groups->setItem(row, 0, new QTableWidgetItem(g.value(QStringLiteral("zh")).toString()));
        m_groups->setItem(row, 1, new QTableWidgetItem(perms.join(QStringLiteral("、"))));
        m_groups->item(row, 0)->setData(Qt::UserRole, g.value(QStringLiteral("id")).toString());
    }
    m_groups->resizeColumnsToContents();

    const bool enabled = r.value(QStringLiteral("enabled")).toBool();
    m_userHint->setText(
        enabled
            ? tr("设备已启用用户管理：连接后必须先登录，各页按登录账号所在组的权限放行。")
            : tr("设备未配置用户 —— 当前不设防：任何能连到该端口的人都能下载程序、"
                 "改设备设置。建议至少建一个管理员账号。"));
    m_userHint->setStyleSheet(enabled ? QString()
                                      : QStringLiteral("color:#d9534f;"));

    ApplyPasswordPolicyJson(r.value(QStringLiteral("policy")).toObject());

    const QSignalBlocker block(m_users);
    m_users->setRowCount(0);
    for (const auto& v : r.value(QStringLiteral("users")).toArray()) {
        const QJsonObject u = v.toObject();
        const int row = m_users->rowCount();
        m_users->insertRow(row);
        const QString name = u.value(QStringLiteral("name")).toString();
        m_users->setItem(row, 0, new QTableWidgetItem(name));
        // 组列用下拉框：改一个用户的组是这一页最常做的事，走对话框太重。
        // 选中即下发（sendUsers），失败由服务端整笔拒绝并回原因。
        auto* grp = new QComboBox(m_users);
        for (const auto& g : groups) grp->addItem(g.second, g.first);
        const int gi = grp->findData(u.value(QStringLiteral("group")).toString());
        if (gi >= 0) grp->setCurrentIndex(gi);
        connect(grp, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) { sendUsers(); });
        m_users->setCellWidget(row, 1, grp);
        auto* en = new QTableWidgetItem;
        en->setFlags(en->flags() | Qt::ItemIsUserCheckable);
        en->setCheckState(u.value(QStringLiteral("enabled")).toBool() ? Qt::Checked
                                                                     : Qt::Unchecked);
        m_users->setItem(row, 2, en);
        m_users->setItem(row, 3,
                         new QTableWidgetItem(u.value(QStringLiteral("hasPassword")).toBool()
                                                  ? tr("已设置")
                                                  : tr("未设置")));
    }
    m_users->resizeColumnsToContents();
    updateLoginLabel();
}

void DeviceManager::sendUsers()
{
    QJsonArray arr;
    for (int row = 0; row < m_users->rowCount(); ++row) {
        const QTableWidgetItem* nameIt = m_users->item(row, 0);
        if (nameIt == nullptr) continue;
        const QString name = nameIt->text().trimmed();
        if (name.isEmpty()) continue;
        QJsonObject u{{QStringLiteral("name"), name},
                      {QStringLiteral("group"), UserGroupAt(m_users, row)},
                      {QStringLiteral("enabled"),
                       m_users->item(row, 2) != nullptr &&
                           m_users->item(row, 2)->checkState() == Qt::Checked}};
        // 只有本次会话里设过口令的才下发 password；其余不带 = 保留设备上的原口令
        if (m_pendingPasswords.contains(name))
            u.insert(QStringLiteral("password"), m_pendingPasswords.value(name));
        arr.append(u);
    }
    const ladderapp::PasswordPolicy pol = CurrentPasswordPolicy();
    QJsonObject policyObj{
        {QStringLiteral("minLength"), pol.minLength},
        {QStringLiteral("requireUpper"), pol.requireUpper},
        {QStringLiteral("requireLower"), pol.requireLower},
        {QStringLiteral("requireDigit"), pol.requireDigit},
        {QStringLiteral("requireSpecial"), pol.requireSpecial},
    };
    QJsonObject payload{{QStringLiteral("users"), arr},
                        {QStringLiteral("policy"), policyObj}};
    if (m_usersVersion > 0)
        payload.insert(QStringLiteral("expectedVersion"), static_cast<qint64>(m_usersVersion));
    req(S(proto::Service::SetUsers), payload,
        [this](const QJsonObject& r) {
            if (!requireOk(tr("保存用户表"), r)) {
                m_pendingPasswords.clear();
                readUsers(false);   // 写失败回滚表格至设备权威状态，防止 UI 与设备脱节
                return;
            }
            m_pendingPasswords.clear();
            readUsers(false);
        });
}

void DeviceManager::addUser()
{
    QVector<QPair<QString, QString>> groups;
    for (int row = 0; row < m_groups->rowCount(); ++row) {
        if (m_groups->item(row, 0) == nullptr) continue;
        groups.append(qMakePair(m_groups->item(row, 0)->data(Qt::UserRole).toString(),
                                m_groups->item(row, 0)->text()));
    }
    if (groups.isEmpty()) {
        QMessageBox::information(this, tr("添加用户"),
                                 tr("还没从设备读到组列表，请先点「刷新」。"));
        return;
    }
    UserEditDialog dlg(this, tr("添加用户"), groups, QString(),
                       QStringLiteral("Guest"), true);
    if (dlg.exec() != QDialog::Accepted) return;
    if (dlg.Name().isEmpty()) {
        QMessageBox::warning(this, tr("添加用户"), tr("用户名不能为空。"));
        return;
    }
    std::string perr;
    if (!ladderapp::ValidatePasswordPolicy(dlg.Password().toStdString(),
                                           CurrentPasswordPolicy(), perr)) {
        QMessageBox::warning(this, tr("添加用户"), QString::fromStdString(perr));
        return;
    }
    const int row = m_users->rowCount();
    m_users->insertRow(row);
    m_users->setItem(row, 0, new QTableWidgetItem(dlg.Name()));
    auto* grp = new QComboBox(m_users);
    for (int g = 0; g < m_groups->rowCount(); ++g) {
        if (m_groups->item(g, 0) == nullptr) continue;
        grp->addItem(m_groups->item(g, 0)->text(),
                     m_groups->item(g, 0)->data(Qt::UserRole).toString());
    }
    const int gi = grp->findData(dlg.Group());
    if (gi >= 0) grp->setCurrentIndex(gi);
    connect(grp, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { sendUsers(); });
    m_users->setCellWidget(row, 1, grp);
    auto* en = new QTableWidgetItem;
    en->setFlags(en->flags() | Qt::ItemIsUserCheckable);
    en->setCheckState(Qt::Checked);
    m_users->setItem(row, 2, en);
    m_users->setItem(row, 3, new QTableWidgetItem(tr("已设置")));
    m_pendingPasswords.insert(dlg.Name(), dlg.Password());
    sendUsers();
}

void DeviceManager::removeUser()
{
    const int row = m_users->currentRow();
    if (row < 0) {
        QMessageBox::information(this, tr("删除用户"), tr("请先选中一个用户。"));
        return;
    }
    const QString name = m_users->item(row, 0) != nullptr ? m_users->item(row, 0)->text()
                                                         : QString();
    if (QMessageBox::question(this, tr("删除用户"),
                              tr("确定删除用户「%1」？").arg(name),
                              QMessageBox::Ok | QMessageBox::Cancel) != QMessageBox::Ok)
        return;
    m_pendingPasswords.remove(name);
    m_users->removeRow(row);
    sendUsers();
}

void DeviceManager::changeUserPassword()
{
    const int row = m_users->currentRow();
    if (row < 0) {
        QMessageBox::information(this, tr("改口令"), tr("请先选中一个用户。"));
        return;
    }
    const QString name = m_users->item(row, 0) != nullptr ? m_users->item(row, 0)->text()
                                                         : QString();
    const QString group = UserGroupAt(m_users, row);
    QVector<QPair<QString, QString>> groups;
    for (int g = 0; g < m_groups->rowCount(); ++g) {
        if (m_groups->item(g, 0) == nullptr) continue;
        const QString gid = m_groups->item(g, 0)->data(Qt::UserRole).toString();
        if (gid.compare(group, Qt::CaseInsensitive) == 0) {
            groups.append(qMakePair(gid, m_groups->item(g, 0)->text()));
            break;
        }
    }
    if (groups.isEmpty()) groups.append(qMakePair(group, group));
    UserEditDialog dlg(this, tr("改口令"), groups, name, group, false);
    if (dlg.exec() != QDialog::Accepted) return;
    std::string perr;
    if (!ladderapp::ValidatePasswordPolicy(dlg.Password().toStdString(),
                                           CurrentPasswordPolicy(), perr)) {
        QMessageBox::warning(this, tr("改口令"), QString::fromStdString(perr));
        return;
    }
    m_pendingPasswords.insert(name, dlg.Password());
    if (m_users->item(row, 3) != nullptr) m_users->item(row, 3)->setText(tr("已设置"));
    sendUsers();
}
