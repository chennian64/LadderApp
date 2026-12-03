// EtherCAT 在线监控页实现：连接控制 + 三表（轴/IO/变量）轮询刷新。
// 值全部来自 rt::RuntimeEngine::VarsSnapshot()（整周期持锁的一致性快照）。
#include "EtherCatMonitor.h"

#include <QBrush>
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStyle>
#include <QTableWidget>
#include <QVBoxLayout>

#include "RuntimeEngine.h"
#include "EditorWindow.h"   // QuietMode()：无人值守时不能弹模态框
#include "MDialog.h"
#include "RadixMenu.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>

namespace {

// 连接失败的弹框。--shot / --selftest 没有人按键，裸 QMessageBox::critical 会把
// 整条跑测挂死在 doConnect 里 —— 与 EditorWindow::ShowCritical 同一条口径：
// quiet 时改写 stderr，同时失败原因已经落进状态栏那行（调用点负责）。
void Alert(QWidget* host, const QString& title, const QString& msg)
{
    if (EditorWindow::QuietMode()) {
        std::fprintf(stderr, "[msgbox] %s: %s\n", title.toUtf8().constData(),
                     msg.toUtf8().constData());
        std::fflush(stderr);
        return;
    }
    QMessageBox::critical(host, title, msg);
}

QString StateText(ladderapp::rt::RunState s)
{
    using ladderapp::rt::RunState;
    switch (s) {
    case RunState::Running: return QObject::tr("运行中");
    case RunState::Paused:  return QObject::tr("已暂停");
    case RunState::Stopped: return QObject::tr("已停止");
    }
    return QObject::tr("未知");
}

// 去掉 IEC 数字里的下划线分隔符（16#FF_FF）
QString StripUnderscore(const QString& s)
{
    QString out;
    out.reserve(s.size());
    for (QChar c : s)
        if (c != QLatin1Char('_')) out += c;
    return out;
}

// 声明表「值」列敲进来的文本 -> IrValue 载体。
//
// 只判**形态**（Int / Real / Str），不判声明类型：真正的类型门禁在运行时的
// ForceValues -> IrInterpreter::SetForce 里（那里才知道槽是什么形态、READ_ONLY、
// 直接寻址单元），判据只有一份，所以这里判错了也只是被那边点名拒绝，不会写坏槽。
// 认得的写法：TRUE/FALSE/ON/OFF、整数、任意基数整数字面量（2#/8#/10#/16#）、
// 实数（含 e 指数）、带引号的字符串（'' 或 $"..."）。T#1s 这类日期时间字面量不在
// 认得的范围（词法层的折叠函数没有对外导出），直接给明确提示而不是猜一个数。
bool ParseForceLiteral(const QString& in, ladderapp::IrValue* out, QString* err)
{
    const QString s = in.trimmed();
    if (s.isEmpty()) {
        if (err) *err = QObject::tr("值为空");
        return false;
    }
    // 布尔（IEC 的 BOOL 在运行期就是 0/1；ON/OFF 也按 1/0 收）
    const QString up = s.toUpper();
    if (up == QLatin1String("TRUE") || up == QLatin1String("ON")) {
        *out = ladderapp::IrValue(1);
        return true;
    }
    if (up == QLatin1String("FALSE") || up == QLatin1String("OFF")) {
        *out = ladderapp::IrValue(0);
        return true;
    }
    // 字符串字面量：'...'（转义 '' 表示一个引号）或 $"..."
    if (s.startsWith(QLatin1Char('\''))) {
        if (!s.endsWith(QLatin1Char('\'')) || s.size() < 2) {
            if (err) *err = QObject::tr("字符串字面量没有闭合的引号");
            return false;
        }
        QString body = s.mid(1, s.size() - 2);
        body.replace(QLatin1String("''"), QLatin1String("'"));
        *out = ladderapp::IrValue::FromStr(body.toStdString());
        return true;
    }
    if (s.startsWith(QLatin1String("$\""))) {
        if (!s.endsWith(QLatin1Char('\"')) || s.size() < 3) {
            if (err) *err = QObject::tr("宽字符串字面量没有闭合的引号");
            return false;
        }
        *out = ladderapp::IrValue::FromStr(
            s.mid(2, s.size() - 3).toStdString());
        return true;
    }
    // 基数整数字面量 2#1010 / 16#FF_FF（不认识的"xx#" 前缀 —— 例如 T#1s、D#… ——
    // 落到下面这个分支，明确报"不认得"而不是猜一个数填进去）
    const int hash = s.indexOf(QLatin1Char('#'));
    if (hash > 0) {
        bool radixOk = false;
        const int r = s.left(hash).toInt(&radixOk);
        const bool radixKnown = radixOk &&
            (r == 2 || r == 8 || r == 10 || r == 16);
        if (radixKnown) {
            const QString body = StripUnderscore(s.mid(hash + 1));
            if (body.isEmpty()) {
                if (err) *err = QObject::tr("基数字面量缺少数值");
                return false;
            }
            const QByteArray b = body.toLatin1();
            char* end = nullptr;
            const unsigned long long v = std::strtoull(b.constData(), &end, r);
            if (end == b.constData() || *end != '\0') {
                if (err) *err = QObject::tr("基数字面量 %1 不是合法的 %2 进制数")
                                    .arg(s).arg(r);
                return false;
            }
            *out = ladderapp::IrValue(static_cast<long long>(v));
            return true;
        }
        if (err) *err = QObject::tr("不认得的字面量 %1（日期时间字面量请改用十进制毫秒数）")
                            .arg(s);
        return false;
    }
    // 十进制整数
    const QString clean = StripUnderscore(s);
    bool intOk = false;
    const long long iv = clean.toLongLong(&intOk, 10);
    if (intOk) {
        *out = ladderapp::IrValue(iv);
        return true;
    }
    // 实数（含 e/E 指数）
    bool realOk = false;
    const double dv = clean.toDouble(&realOk);
    if (realOk) {
        *out = ladderapp::IrValue::FromReal(dv);
        return true;
    }
    // 枚举值之类按名字强制的（运行时点名"不是字符串槽"或收下）
    if (err) *err = QObject::tr("%1 不是可识别的 IEC 值字面量（整数/实数/TRUE/FALSE/"
                                 "带引号字符串/2#·16# 进制数）").arg(s);
    return false;
}

} // namespace

EtherCatMonitor::EtherCatMonitor(QWidget* parent) : QWidget(parent)
{
    buildUi();
    m_pollTimer.setInterval(200);
    connect(&m_pollTimer, &QTimer::timeout, this, &EtherCatMonitor::poll);
}

EtherCatMonitor::~EtherCatMonitor()
{
    m_pollTimer.stop();
    if (m_engine) m_engine->Quit();
}

void EtherCatMonitor::buildControlBar(QWidget* host)
{
    m_adapter = new QComboBox(host);
    m_adapter->setToolTip(tr("EtherCAT 网卡（ListAllAdapters 枚举）"));
    m_adapter->setMinimumWidth(140);
    m_refreshBtn = new QPushButton(tr("刷新"), host);
    m_refreshBtn->setToolTip(tr("重新枚举 EtherCAT 网卡"));
    m_fake = new QCheckBox(tr("模拟模式"), host);
    m_fake->setToolTip(tr("无硬件时用虚拟从站跑（连接前可改）"));
    m_fake->setChecked(true);
    m_connectBtn = new QPushButton(tr("连接"), host);
    m_connectBtn->setObjectName(QStringLiteral("accentButton"));

    m_runBtn = new QPushButton(tr("运行"), host);
    m_pauseBtn = new QPushButton(tr("暂停"), host);
    m_stopBtn = new QPushButton(tr("停止"), host);
    m_runBtn->setEnabled(false);
    m_pauseBtn->setEnabled(false);
    m_stopBtn->setEnabled(false);
    // 在线修改：运行中把编辑器里的工程改动换进去（编译在锁外、换入在锁内，程序
    // 不停）。做成显式动作而不是每次同步自动跑，是因为每次换入都要整工程重编一遍。
    m_applyBtn = new QPushButton(tr("应用工程改动"), host);
    m_applyBtn->setToolTip(tr("在线修改（不打断运行，保留强制）；改了组态段（io/memory/"
                              "network/ethercat/任务/CONFIGURATION）会被拒绝，"
                              "那种改动须停止后完整下载"));
    m_applyBtn->setEnabled(false);

    m_state = new QLabel(tr("未连接"), host);
    m_state->setObjectName(QStringLiteral("runStateBadge"));
    m_state->setProperty("state", QStringLiteral("disconnected"));

    auto* ctrl = new QHBoxLayout(host);
    ctrl->setContentsMargins(6, 2, 6, 2);
    ctrl->setSpacing(6);
    ctrl->addWidget(new QLabel(tr("网卡"), host));
    ctrl->addWidget(m_adapter, 2);
    ctrl->addWidget(m_refreshBtn);
    ctrl->addWidget(m_fake);
    ctrl->addWidget(m_connectBtn);
    ctrl->addSpacing(10);
    ctrl->addWidget(m_runBtn);
    ctrl->addWidget(m_pauseBtn);
    ctrl->addWidget(m_stopBtn);
    ctrl->addWidget(m_applyBtn);
    ctrl->addStretch();
    ctrl->addWidget(m_state);
}

void EtherCatMonitor::buildUi()
{
    // 控制行与两张表是分开的：控制行整体交给宿主放进状态栏（ControlBar），
    // 表留在本控件里由 ShowAxesDialog/ShowIoDialog 弹出来。本控件本身不再
    // 出现在界面上（原来是个右侧停靠面板"在线监控"），它现在是"无界面"的
    // 控制器：持有 RuntimeEngine、轮询、广播快照。
    m_ctrlBar = new QWidget(this);
    m_ctrlBar->setObjectName(QStringLiteral("runControlBar"));
    buildControlBar(m_ctrlBar);

    // 两张表直接挂在 this 下、不进任何布局：它们只会被 showTableDialog reparent
    // 进弹窗，由弹窗的布局给几何。本控件自己从不显示。

    // ---- 轴状态表 ----
    m_axes = new QTableWidget(0, 8, this);
    m_axes->setHorizontalHeaderLabels({tr("轴"), tr("从站"), tr("位置"), tr("速度"),
                                       tr("忙碌"), tr("到位"), tr("错误"), tr("已回零")});
    m_axes->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_axes->verticalHeader()->setVisible(false);
    m_axes->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_axes->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_axes->setFrameShape(QFrame::NoFrame);
    m_axes->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_axes, &QWidget::customContextMenuRequested, this,
            [this](const QPoint& pos) { showRadixMenu(pos, m_axes); });

    // ---- IO 位表 ----
    m_io = new QTableWidget(0, 6, this);
    m_io->setHorizontalHeaderLabels({tr("名称"), tr("从站"), tr("位"), tr("方向"),
                                     tr("值"), tr("强制输入")});
    m_io->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_io->verticalHeader()->setVisible(false);
    m_io->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_io->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_io->setFrameShape(QFrame::NoFrame);
    m_io->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(m_io, &QWidget::customContextMenuRequested, this,
            [this](const QPoint& pos) { showRadixMenu(pos, m_io); });

    connect(m_refreshBtn, &QPushButton::clicked,
            this, &EtherCatMonitor::refreshAdapters);
    connect(m_connectBtn, &QPushButton::clicked, this, [this] {
        if (m_engine) doDisconnect(); else doConnect();
    });
    connect(m_runBtn, &QPushButton::clicked, this, [this] {
        if (m_engine) m_engine->SetState(ladderapp::rt::RunState::Running);
    });
    connect(m_pauseBtn, &QPushButton::clicked, this, [this] {
        if (m_engine) m_engine->SetState(ladderapp::rt::RunState::Paused);
    });
    connect(m_stopBtn, &QPushButton::clicked, this, [this] {
        if (m_engine) m_engine->SetState(ladderapp::rt::RunState::Stopped);
    });
    connect(m_applyBtn, &QPushButton::clicked, this, [this] {
        if (ApplyOnlineChange()) return;
        if (m_lastError.isEmpty()) return;   // 未连接/无待下发：按钮本就是灰的
        QMessageBox::warning(this, tr("在线修改"),
                             tr("在线修改未换入，正在运行的程序原样继续。\n\n%1")
                                 .arg(m_lastError));
    });

    refreshAdapters();
    updateControls();
}

bool EtherCatMonitor::SetProject(const ladderapp::ProjectDoc& doc,
                                 const QString& filePath)
{
    if (m_engine) {
        // 运行中不能就地改装载中的组态/映像，先把最新文档记成"待下发"。原来这里
        // 直接 return false 就什么都不剩了 —— 工程改动永久悬空，用户只能停机重连。
        m_pendingDoc = doc;
        m_hasPending = true;
        updateControls();
        return false;
    }
    m_doc = doc;
    m_filePath = filePath;
    m_hasPending = false;
    rebuildTables();
    return true;
}

bool EtherCatMonitor::ApplyOnlineChange()
{
    m_lastError = QString();
    if (m_engine == nullptr || !m_hasPending) return false;
    // 换入的是内存里的待下发副本：先把画布的最新改动同步进来并重编 LD 的 IR，
    // 否则编辑器只回写 ladder 不回写 ir，换入的就是"ladder 新、ir 旧"的混合体。
    if (m_syncHook && !m_syncHook(false)) {
        m_lastError = tr("画布改动无法同步进待下发工程（见消息面板诊断）");
        return false;
    }

    std::string err;
    const std::string text = m_pendingDoc.SaveToString(&err);
    if (!err.empty()) {
        m_lastError = tr("工程序列化失败：%1").arg(QString::fromStdString(err));
        return false;
    }
    std::vector<std::string> diags;
    double compileMs = 0.0, switchMs = 0.0;
    // 码域只在本函数内成立：0 换入 / 1 解析 / 2 编译 / 3 组态不一致 / 4 未装载
    //（见 RuntimeEngine.h 的 OnlineChange 注释；它和 LoadAndCompile 不共用码语义）
    const int rc = m_engine->OnlineChange(text, &diags, &compileMs, &switchMs);
    if (rc != 0) {
        QString msg;
        for (const auto& d : diags)
            msg += QString::fromStdString(d) + QChar('\n');
        if (rc == 3)
            msg += tr("\n组态段（io/memory/network/ethercat/任务/CONFIGURATION）改了，"
                      "在线修改不接受：须停止运行后完整下载。");
        else if (rc == 2)
            msg += tr("\n逐条诊断（POU:行:列）在 stderr；编辑器里按 F8 语法检查可看同样的诊断。");
        m_lastError = msg;
        return false;
    }
    m_doc = m_pendingDoc;
    m_hasPending = false;
    rebuildTables();       // 轴/IO 行按新工程重建（变量表由 poll 自愈）
    updateControls();
    emit onlineChanged(tr("在线修改已换入：编译 %1 ms，扫描冻结 %2 ms")
                           .arg(compileMs, 0, 'f', 1)
                           .arg(switchMs, 0, 'f', 3));
    return true;
}

bool EtherCatMonitor::Connect()
{
    if (m_engine) return true;
    doConnect();
    return m_engine != nullptr;
}

void EtherCatMonitor::Disconnect()
{
    doDisconnect();
}

bool EtherCatMonitor::ResetRuntime(bool cold, QString* why)
{
    if (m_engine == nullptr) {
        if (why != nullptr)
            *why = tr("未连接运行时：复位只作用于已装载并正在运行的程序。");
        return false;
    }
    if (!m_engine->Reset(cold)) {
        if (why != nullptr)
            *why = tr("%1未被接受：引擎当前状态不允许。")
                       .arg(cold ? tr("冷复位") : tr("热复位"));
        return false;
    }
    poll();   // 立刻回读一帧：表里显示的应当是复位后的初值，不是复位前的残值
    return true;
}

bool EtherCatMonitor::ResetInitialValues(QString* why)
{
    if (m_engine == nullptr) {
        if (why != nullptr)
            *why = tr("未连接运行时：没有可复位的初值。");
        return false;
    }
    m_engine->ReleaseAllForces();   // 先撤强制，否则初值马上又被强制值盖掉
    return ResetRuntime(false, why);
}

bool EtherCatMonitor::Simulating() const
{
    return m_engine != nullptr ? m_engine->FakeMode() : m_fake->isChecked();
}

bool EtherCatMonitor::SetSimulating(bool on, QString* why)
{
    if (m_engine != nullptr) {
        if (why != nullptr)
            *why = tr("运行时已按%1模式装载，换模式要先退出在线再重新连接。")
                       .arg(m_engine->FakeMode() ? tr("模拟") : tr("真实网卡"));
        return false;
    }
    m_fake->setChecked(on);
    return true;
}

void EtherCatMonitor::refreshAdapters()
{
    if (m_engine) return;  // 连接中不变更
    m_adapter->clear();
    ladderapp::rt::RuntimeEngine probe;
    std::vector<std::string> list;
    std::string err;
    if (probe.ListAdapters(list, err)) {
        for (auto& a : list) m_adapter->addItem(QString::fromStdString(a));
        if (m_adapter->count() == 0)
            m_adapter->addItem(tr("（未发现网卡）"));
    } else {
        m_adapter->addItem(tr("（枚举失败：%1）").arg(QString::fromStdString(err)));
    }
}

void EtherCatMonitor::doConnect()
{
    if (m_filePath.isEmpty()) {
        m_state->setText(tr("连接失败：工程未保存"));
        Alert(this, tr("在线监控"), tr("工程尚未保存，请先保存工程后再连接。"));
        return;
    }
    // 连接下载的是磁盘上的工程文件：先让宿主把画布同步进文档、脏了征询保存，
    // 否则"画布是新逻辑、PLC 跑上一次保存的旧逻辑"且界面零提示。
    if (m_syncHook && !m_syncHook(true)) return;
    setCursor(Qt::WaitCursor);
    auto eng = std::make_unique<ladderapp::rt::RuntimeEngine>();
    eng->SetFakeMode(m_fake->isChecked());
    const int rc = eng->LoadAndCompile(m_filePath.toUtf8().constData());
    if (rc != 0) {
        unsetCursor();
        m_state->setText(tr("连接失败：装载/编译不过（代码 %1）").arg(rc));
        Alert(this, tr("在线监控"),
              tr("工程加载/编译失败（代码 %1）。\n请先执行“语法检查”（F8）查看诊断。")
                  .arg(rc));
        return;
    }
    std::string err;
    const std::string adapter =
        m_fake->isChecked() ? std::string() : m_adapter->currentText().toStdString();
    if (!eng->StartEtherCat(adapter, err)) {
        unsetCursor();
        m_state->setText(tr("连接失败：EtherCAT 初始化不过"));
        Alert(this, tr("在线监控"),
              tr("EtherCAT 初始化失败：\n%1").arg(QString::fromStdString(err)));
        return;
    }
    eng->SetState(ladderapp::rt::RunState::Running);
    eng->StartScanThread();
    m_engine = std::move(eng);
    unsetCursor();
    // 新会话的第一帧必须广播（哪怕值恰好与上一轮逐字相同）
    m_hasFrameHash = false;
    m_fmtCache.clear();
    // 刚装载的就是磁盘上这份工程，之前的"待下发"随之失效
    m_hasPending = false;

    rebuildTables();
    updateControls();
    m_pollTimer.start();
    emit connectionChanged(true);
}

void EtherCatMonitor::doDisconnect()
{
    m_pollTimer.stop();
    if (m_engine) {
        m_engine->Quit();  // 停扫描 -> 全轴停止 -> EtherCAT Exit（幂等）
        m_engine.reset();
    }
    m_hasPending = false;
    updateControls();
    m_state->setText(tr("未连接"));
    if (m_state->property("state").toString() != QLatin1String("disconnected")) {
        m_state->setProperty("state", QStringLiteral("disconnected"));
        m_state->style()->unpolish(m_state);
        m_state->style()->polish(m_state);
    }
    emit connectionChanged(false);
    m_hasFrameHash = false;     // 下次连接的第一帧照发
    m_fmtCache.clear();
    emit varsUpdated({}, {});  // 清空 LD/ST 编辑器的运行值芯片
}

void EtherCatMonitor::updateControls()
{
    const bool up = m_engine != nullptr;
    m_adapter->setEnabled(!up);
    m_refreshBtn->setEnabled(!up);
    m_fake->setEnabled(!up);
    m_connectBtn->setText(up ? tr("断开") : tr("连接"));
    m_runBtn->setEnabled(up);
    m_pauseBtn->setEnabled(up);
    m_stopBtn->setEnabled(up);
    m_applyBtn->setEnabled(up && m_hasPending);
    m_applyBtn->setText(m_hasPending ? tr("应用工程改动（有待下发）")
                                     : tr("应用工程改动"));
    // 强制输入列仅模拟模式有意义（真实从站的输入位不可写）
    m_io->setColumnHidden(5, !(up && m_engine->FakeMode()));
}

void EtherCatMonitor::rebuildTables()
{
    // 轴行
    const auto& axes = m_doc.ethercat.axes;
    m_axes->setRowCount(int(axes.size()));
    for (int r = 0; r < int(axes.size()); ++r) {
        const auto& a = axes[r];
        auto put = [this](int row, int col, const QString& text) {
            auto* it = new QTableWidgetItem(text);
            it->setTextAlignment(Qt::AlignCenter);
            m_axes->setItem(row, col, it);
        };
        put(r, 0, QString::fromStdString(a.name));
        put(r, 1, QString::number(a.slave));
        for (int c = 2; c < 8; ++c) put(r, c, QStringLiteral("—"));
    }
    // IO 行（强制输入列挂复选框，模拟模式连接后可点击）
    const auto& bits = m_doc.ethercat.ioBits;
    m_io->setRowCount(int(bits.size()));
    for (int r = 0; r < int(bits.size()); ++r) {
        const auto& b = bits[r];
        auto put = [this](int row, int col, const QString& text) {
            auto* it = new QTableWidgetItem(text);
            it->setTextAlignment(Qt::AlignCenter);
            m_io->setItem(row, col, it);
        };
        put(r, 0, QString::fromStdString(b.name));
        put(r, 1, QString::number(b.slave));
        put(r, 2, QString::number(b.idx));
        put(r, 3, b.input ? tr("输入") : tr("输出"));
        put(r, 4, QStringLiteral("—"));
        if (b.input) {
            auto* chk = new QCheckBox(this);
            chk->setEnabled(false);
            connect(chk, &QCheckBox::toggled, this, [this, slave = b.slave, idx = b.idx](bool on) {
                if (m_engine) m_engine->FakeSetInput(slave, idx, on);
            });
            m_io->setCellWidget(r, 5, chk);
        }
    }
}

void EtherCatMonitor::RefreshDisplay()
{
    // 切换进制后立刻取一帧重排（否则要等 200ms 轮询才换口径，且断开时表已空、
    // 没有可刷的东西：poll 内部的 m_engine 判空正好兜住这种情形）
    poll();
}

void EtherCatMonitor::showRadixMenu(const QPoint& pos, QWidget* host)
{
    ShowRadixMenu(host, pos, [this](int radix) {
        ladderapp::SetDisplayRadix(radix);
        RefreshDisplay();               // 本面板三张表 + 一次快照广播
        emit displayRadixChanged(radix);  // 宿主刷调试监视表/LD-ST 芯片
    });
}

// 监视帧内容指纹的混入器（FNV-1a 64）。键与值都进，分隔符由调用方补：
// 只看 numeric 不够 —— REAL 的整数视图恒 0、STRING 在整数视图里是 0，
// 而芯片显示的是 text。
static std::uint64_t FrameHashMix(std::uint64_t h, const std::string& s)
{
    for (const unsigned char c : s) {
        h ^= c;
        h *= 1099511628211ull;
    }
    return h;
}

void EtherCatMonitor::poll()
{
    if (!m_engine) return;
    // N5：只取一次 VarValues() 快照，整数视图由 IrValue::AsInt() 派生（与 IntSnapshot 口径一致），
    // 省掉 VarsSnapshot() 的第二次全表深拷贝与持锁；并按 (值, 类型, 进制) 缓存格式化文本。
    const std::map<std::string, ladderapp::IrValue> values = m_engine->VarValues();
    const auto& types = m_engine->VarTypes();
    const int radix = ladderapp::DisplayRadix();
    std::map<std::string, long long> snap;
    std::map<std::string, std::string> text;
    for (const auto& kv : values) {
        const auto& v = kv.second;
        snap.emplace(kv.first, v.AsInt());
        const auto ti = types.find(kv.first);
        const std::string& ty = (ti == types.end()) ? std::string() : ti->second;
        const int kind = static_cast<int>(v.kind);
        auto ci = m_fmtCache.find(kv.first);
        if (ci != m_fmtCache.end() &&
            ci->second.kind == kind &&
            ci->second.i == v.i &&
            ci->second.d == v.d &&
            ci->second.s == v.s &&
            ci->second.radix == radix &&
            ci->second.type == ty) {
            text.emplace(kv.first, ci->second.text);
        } else {
            std::string formatted = ladderapp::FormatIecValueText(v, ty, radix);
            FmtCacheEntry& e = m_fmtCache[kv.first];
            e.kind = kind;
            e.i = v.i;
            e.d = v.d;
            e.s = v.s;
            e.type = ty;
            e.radix = radix;
            e.text = formatted;
            text.emplace(kv.first, std::move(formatted));
        }
    }
    auto get = [&snap](const std::string& k) -> long long {
        const auto it = snap.find(k);
        return it != snap.end() ? it->second : 0;
    };

    // 轴状态：仅在轴状态弹窗可见时刷新表格（隐藏时跳过），且逐格判等避免无效重绘
    if (m_axesDlg != nullptr && m_axesDlg->isVisible()) {
        const auto& axes = m_doc.ethercat.axes;
        for (int r = 0; r < int(axes.size()) && r < m_axes->rowCount(); ++r) {
            const auto names = ladderapp::AxisStatusVars(axes[r].name);
            auto setv = [this](int row, int col, const QString& text,
                               const QBrush& fg = QBrush()) {
                if (auto* it = m_axes->item(row, col)) {
                    if (it->text() != text) it->setText(text);
                    if (it->foreground() != fg) it->setForeground(fg);
                }
            };
            setv(r, 2, QString::fromStdString(
                           ladderapp::FormatIntRadix(get(names[0]), radix, "DINT")));
            setv(r, 3, QString::fromStdString(
                           ladderapp::FormatIntRadix(get(names[1]), radix, "DINT")));
            setv(r, 4, get(names[2]) ? tr("是") : tr("否"),
                 get(names[2]) ? QBrush(QColor(0xe8, 0xa0, 0x3a)) : QBrush());
            setv(r, 5, get(names[3]) ? tr("是") : tr("否"),
                 get(names[3]) ? QBrush(QColor(0x2f, 0xb3, 0x7e)) : QBrush());
            setv(r, 6, get(names[4]) ? tr("是") : tr("否"),
                 get(names[4]) ? QBrush(QColor(0xe0, 0x4f, 0x4f)) : QBrush());
            setv(r, 7, get(names[5]) ? tr("是") : tr("否"));
        }
    }

    // IO 位：仅在 IO 弹窗可见时刷新表格（隐藏时跳过），且逐格判等
    if (m_ioDlg != nullptr && m_ioDlg->isVisible()) {
        const auto& bits = m_doc.ethercat.ioBits;
        for (int r = 0; r < int(bits.size()) && r < m_io->rowCount(); ++r) {
            const long long v = get(bits[r].name);
            if (auto* it = m_io->item(r, 4)) {
                const QString txt = v ? QStringLiteral("1") : QStringLiteral("0");
                const QBrush fg = v ? QBrush(QColor(0x2f, 0xb3, 0x7e)) : QBrush();
                if (it->text() != txt) it->setText(txt);
                if (it->foreground() != fg) it->setForeground(fg);
            }
            if (bits[r].input) {
                if (auto* chk = qobject_cast<QCheckBox*>(m_io->cellWidget(r, 5))) {
                    const bool wantChk = (v != 0);
                    const bool wantEn = (m_engine && m_engine->FakeMode());
                    if (chk->isChecked() != wantChk) {
                        QSignalBlocker block(chk);
                        chk->setChecked(wantChk);
                    }
                    if (chk->isEnabled() != wantEn) chk->setEnabled(wantEn);
                }
            }
        }
    }

    // 状态行 + 现代状态徽章联动（文本不变不重设）
    const auto st = m_engine->State();
    const QString stateTxt = tr("%1 · 周期 %2 μs · %3")
                                 .arg(StateText(st))
                                 .arg(m_engine->EffectiveCycleUs())
                                 .arg(m_engine->FakeMode() ? tr("模拟模式") : tr("真实网卡"));
    if (m_state->text() != stateTxt) m_state->setText(stateTxt);
    const QString stateProp =
        (st == ladderapp::rt::RunState::Running) ? QStringLiteral("running")
        : (st == ladderapp::rt::RunState::Paused) ? QStringLiteral("paused")
                                                  : QStringLiteral("stopped");
    if (m_state->property("state").toString() != stateProp) {
        m_state->setProperty("state", stateProp);
        m_state->style()->unpolish(m_state);
        m_state->style()->polish(m_state);
    }

    // 广播给 LD/ST 编辑器（运行值芯片）与各 POU 声明表（监控态「值」列）；
    // 同帧快照保证各视图显示一致。
    // 先比内容指纹：稳态下值逐字不变，而消费端要按"页签数 × 变量数"摊钱
    //（声明表逐行、各画布逐图元）—— 同值帧不进这条路。轴/IO 两张表和状态行
    // 上面已经照常刷过，这里只决定要不要给编辑器发帧。
    std::uint64_t h = 1469598103934665603ull;   // FNV-1a 64 offset basis
    for (const auto& kv : snap) {
        h = FrameHashMix(h, kv.first);
        h ^= static_cast<std::uint64_t>(kv.second);
        h *= 1099511628211ull;
    }
    h = FrameHashMix(h, "\x01");
    for (const auto& kv : text) {
        h = FrameHashMix(h, kv.first);
        h = FrameHashMix(h, kv.second);
    }
    h = FrameHashMix(h, "\x02");
    const bool unchanged = m_hasFrameHash && h == m_frameHash;
    m_frameHash = h;
    m_hasFrameHash = true;
    if (unchanged) return;
    emit varsUpdated(snap, text);
}

// 轴/IO 两张表的弹窗：控制行已进状态栏、变量值已回声明表，面板取消后这两张
// 表改成按需弹窗（右键切显示进制仍然生效 —— 表是同一个实例，poll 照常刷新）。
void EtherCatMonitor::showTableDialog(QDialog*& dlg, QTableWidget* table,
                                      const QString& title, int w, int h)
{
    if (dlg == nullptr) {
        dlg = new QDialog(this);
        // 表是本类的成员，被 reparent 进弹窗；绝不能设 WA_DeleteOnClose ——
        // 那会把表一起销毁，下一次打开（或 poll 刷值）就崩在空指针上。
        dlg->setAttribute(Qt::WA_DeleteOnClose, false);
        MDialog::ApplyChrome(dlg);          // 与主窗口一致的自绘标题栏
        auto* lay = new QVBoxLayout(dlg);
        lay->setContentsMargins(8, 8, 8, 8);
        lay->addWidget(table);              // Qt 自动把它从旧父里移出来
        dlg->resize(w, h);
    }
    dlg->setWindowTitle(title);
    dlg->show();
    dlg->raise();
}

void EtherCatMonitor::ShowAxesDialog()
{
    showTableDialog(m_axesDlg, m_axes, tr("EtherCAT 轴状态"), 760, 420);
    poll();
}

void EtherCatMonitor::ShowIoDialog()
{
    showTableDialog(m_ioDlg, m_io, tr("EtherCAT IO 位"), 640, 420);
    poll();
}

bool EtherCatMonitor::ForceVarText(const QString& name, const QString& text,
                                   QString* why)
{
    if (m_engine == nullptr) {
        if (why != nullptr) *why = tr("运行时未连接");
        return false;
    }
    ladderapp::IrValue v;
    QString err;
    if (!ParseForceLiteral(text.trimmed(), &v, &err)) {
        if (why != nullptr) *why = err;
        return false;
    }
    std::vector<std::pair<std::string, std::string>> rejected;
    const std::size_t n = m_engine->ForceValues({{name.toStdString(), v}}, &rejected);
    if (n == 0) {
        if (why != nullptr) {
            *why = rejected.empty() ? tr("强制未生效")
                                    : QString::fromStdString(rejected.front().second);
        }
        return false;
    }
    return true;
}

bool EtherCatMonitor::WriteVarText(const QString& name, const QString& text,
                                   QString* why)
{
    if (m_engine == nullptr) {
        if (why != nullptr) *why = tr("运行时未连接");
        return false;
    }
    ladderapp::IrValue v;
    QString err;
    if (!ParseForceLiteral(text.trimmed(), &v, &err)) {
        if (why != nullptr) *why = err;
        return false;
    }
    // SetValues = 写一次（按声明类型分流，形态不符进 skipped）。它**不登记强制**，
    // 所以下一拍程序/输入注入会照常覆盖这一格 —— 这正是"写入值"的语义。
    std::vector<std::string> skipped;
    const std::size_t n = m_engine->SetValues({{name.toStdString(), v}}, &skipped);
    if (n == 0) {
        if (why != nullptr) {
            *why = skipped.empty()
                       ? tr("写值未生效（可能该变量已被强制，请先撤除强制）")
                       : tr("变量 %1 不存在").arg(QString::fromStdString(skipped.front()));
        }
        return false;
    }
    return true;
}

std::map<std::string, std::string> EtherCatMonitor::ForceTexts()
{
    std::map<std::string, std::string> out;
    if (m_engine == nullptr) return out;
    const auto forces = m_engine->ForceTable();
    const auto types = m_engine->VarTypesSnapshot();
    for (const auto& kv : forces) {
        std::string iec;
        const auto t = types.find(kv.first);
        if (t != types.end()) iec = t->second;
        out[kv.first] = ladderapp::FormatIecValueText(kv.second, iec);
    }
    return out;
}

bool EtherCatMonitor::ReleaseForce(const QString& name)
{
    return m_engine != nullptr && m_engine->ReleaseForce(name.toStdString());
}

std::size_t EtherCatMonitor::ReleaseAllForces()
{
    return m_engine != nullptr ? m_engine->ReleaseAllForces() : 0;
}
