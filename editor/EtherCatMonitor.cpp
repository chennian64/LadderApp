// EtherCAT 在线监控页实现：连接控制 + 三表（轴/IO/变量）轮询刷新。
// 值全部来自 rt::RuntimeEngine::VarsSnapshot()（整周期持锁的一致性快照）。
#include "EtherCatMonitor.h"

#include <QBrush>
#include <QCheckBox>
#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

#include "RuntimeEngine.h"

namespace {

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

void EtherCatMonitor::buildUi()
{
    // ---- 连接控制行 ----
    m_adapter = new QComboBox(this);
    m_adapter->setToolTip(tr("EtherCAT 网卡（ListAllAdapters 枚举）"));
    m_refreshBtn = new QPushButton(tr("刷新网卡"), this);
    m_fake = new QCheckBox(tr("模拟模式（无硬件）"), this);
    m_fake->setChecked(true);
    m_connectBtn = new QPushButton(tr("连接"), this);

    m_runBtn = new QPushButton(tr("运行"), this);
    m_pauseBtn = new QPushButton(tr("暂停"), this);
    m_stopBtn = new QPushButton(tr("停止"), this);
    m_runBtn->setEnabled(false);
    m_pauseBtn->setEnabled(false);
    m_stopBtn->setEnabled(false);

    m_state = new QLabel(tr("未连接"), this);
    m_state->setObjectName(QStringLiteral("hintLabel"));

    auto* ctrl = new QHBoxLayout;
    ctrl->addWidget(new QLabel(tr("网卡"), this));
    ctrl->addWidget(m_adapter, 2);
    ctrl->addWidget(m_refreshBtn);
    ctrl->addWidget(m_fake);
    ctrl->addWidget(m_connectBtn);
    ctrl->addSpacing(12);
    ctrl->addWidget(m_runBtn);
    ctrl->addWidget(m_pauseBtn);
    ctrl->addWidget(m_stopBtn);
    ctrl->addStretch();
    ctrl->addWidget(m_state);

    // ---- 轴状态表 ----
    m_axes = new QTableWidget(0, 8, this);
    m_axes->setHorizontalHeaderLabels({tr("轴"), tr("从站"), tr("位置"), tr("速度"),
                                       tr("忙碌"), tr("到位"), tr("错误"), tr("已回零")});
    m_axes->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_axes->verticalHeader()->setVisible(false);
    m_axes->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_axes->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_axes->setFrameShape(QFrame::NoFrame);

    // ---- IO 位表 ----
    m_io = new QTableWidget(0, 6, this);
    m_io->setHorizontalHeaderLabels({tr("名称"), tr("从站"), tr("位"), tr("方向"),
                                     tr("值"), tr("强制输入")});
    m_io->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    m_io->verticalHeader()->setVisible(false);
    m_io->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_io->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_io->setFrameShape(QFrame::NoFrame);

    // ---- 变量表 ----
    m_vars = new QTableWidget(0, 2, this);
    m_vars->setHorizontalHeaderLabels({tr("变量"), tr("值")});
    m_vars->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    m_vars->verticalHeader()->setVisible(false);
    m_vars->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_vars->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_vars->setFrameShape(QFrame::NoFrame);
    m_varFilter = new QLineEdit(this);
    m_varFilter->setPlaceholderText(tr("按名称过滤变量…"));
    m_varFilter->setClearButtonEnabled(true);
    connect(m_varFilter, &QLineEdit::textChanged, this,
            [this] { m_vars->setRowCount(0); });  // 触发下次 poll 全量重建

    auto* varsPane = new QWidget(this);
    auto* varsLay = new QVBoxLayout(varsPane);
    varsLay->setContentsMargins(0, 0, 0, 0);
    varsLay->setSpacing(2);
    varsLay->addWidget(m_varFilter);
    varsLay->addWidget(m_vars, 1);

    auto pane = [this](const QString& title, QWidget* w) {
        auto* box = new QWidget(this);
        auto* lay = new QVBoxLayout(box);
        lay->setContentsMargins(0, 0, 0, 0);
        lay->setSpacing(2);
        lay->addWidget(new QLabel(title, box));
        lay->addWidget(w, 1);
        return box;
    };
    auto* axesPane = pane(tr("轴状态"), m_axes);
    auto* ioPane = pane(tr("IO 位"), m_io);

    auto* body = new QVBoxLayout;
    body->setSpacing(6);
    body->addWidget(axesPane, 3);
    body->addWidget(ioPane, 3);
    body->addWidget(varsPane, 4);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->addLayout(ctrl);
    lay->addLayout(body, 1);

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

    refreshAdapters();
    updateControls();
}

bool EtherCatMonitor::SetProject(const ladderapp::ProjectDoc& doc,
                                 const QString& filePath)
{
    if (m_engine) return false;
    m_doc = doc;
    m_filePath = filePath;
    rebuildTables();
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
        QMessageBox::warning(this, tr("在线监控"),
                             tr("工程尚未保存，请先保存工程后再连接。"));
        return;
    }
    setCursor(Qt::WaitCursor);
    auto eng = std::make_unique<ladderapp::rt::RuntimeEngine>();
    eng->SetFakeMode(m_fake->isChecked());
    const int rc = eng->LoadAndCompile(m_filePath.toUtf8().constData());
    if (rc != 0) {
        unsetCursor();
        QMessageBox::critical(this, tr("在线监控"),
                              tr("工程加载/编译失败（代码 %1）。\n请先执行“语法检查”（F7）查看诊断。")
                                  .arg(rc));
        return;
    }
    std::string err;
    const std::string adapter =
        m_fake->isChecked() ? std::string() : m_adapter->currentText().toStdString();
    if (!eng->StartEtherCat(adapter, err)) {
        unsetCursor();
        QMessageBox::critical(this, tr("在线监控"),
                              tr("EtherCAT 初始化失败：\n%1")
                                  .arg(QString::fromStdString(err)));
        return;
    }
    eng->SetState(ladderapp::rt::RunState::Running);
    eng->StartScanThread();
    m_engine = std::move(eng);
    unsetCursor();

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
    updateControls();
    m_state->setText(tr("未连接"));
    emit connectionChanged(false);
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
    m_vars->setRowCount(0);
}

void EtherCatMonitor::poll()
{
    if (!m_engine) return;
    const std::map<std::string, long long> snap = m_engine->VarsSnapshot();
    auto get = [&snap](const std::string& k) -> long long {
        const auto it = snap.find(k);
        return it != snap.end() ? it->second : 0;
    };

    // 轴状态：值来自运行时注入的 <轴>_ACT_POS/_ACT_SPD/_BUSY/_DONE/_ERR/_HOMED
    const auto& axes = m_doc.ethercat.axes;
    for (int r = 0; r < int(axes.size()) && r < m_axes->rowCount(); ++r) {
        const auto names = ladderapp::AxisStatusVars(axes[r].name);
        auto setv = [this](int row, int col, const QString& text,
                           const QBrush& fg = QBrush()) {
            if (auto* it = m_axes->item(row, col)) {
                it->setText(text);
                it->setForeground(fg);
            }
        };
        setv(r, 2, QString::number(get(names[0])));
        setv(r, 3, QString::number(get(names[1])));
        setv(r, 4, get(names[2]) ? tr("是") : tr("否"),
             get(names[2]) ? QBrush(QColor(0xe8, 0xa0, 0x3a)) : QBrush());
        setv(r, 5, get(names[3]) ? tr("是") : tr("否"),
             get(names[3]) ? QBrush(QColor(0x2f, 0xb3, 0x7e)) : QBrush());
        setv(r, 6, get(names[4]) ? tr("是") : tr("否"),
             get(names[4]) ? QBrush(QColor(0xe0, 0x4f, 0x4f)) : QBrush());
        setv(r, 7, get(names[5]) ? tr("是") : tr("否"));
    }

    // IO 位：值 = 变量表同名位；输入位的强制复选框与快照同步
    const auto& bits = m_doc.ethercat.ioBits;
    for (int r = 0; r < int(bits.size()) && r < m_io->rowCount(); ++r) {
        const long long v = get(bits[r].name);
        if (auto* it = m_io->item(r, 4)) {
            it->setText(v ? QStringLiteral("1") : QStringLiteral("0"));
            it->setForeground(v ? QBrush(QColor(0x2f, 0xb3, 0x7e)) : QBrush());
        }
        if (bits[r].input) {
            if (auto* chk = qobject_cast<QCheckBox*>(m_io->cellWidget(r, 5))) {
                QSignalBlocker block(chk);
                chk->setChecked(v != 0);
                chk->setEnabled(m_engine && m_engine->FakeMode());
            }
        }
    }

    // 变量表：行数与过滤结果一致时原位更新值，否则全量重建
    // 值文本按"值形态 + 声明类型"给：整数视图会把 REAL 的小数抹掉、把 STRING/WSTRING
    // 显示成 0（值明明在槽里，看起来却像没值），所以这里走 FormatIecValueText。
    const std::map<std::string, ladderapp::IrValue> values = m_engine->VarValues();
    const auto& types = m_engine->VarTypes();
    std::map<std::string, std::string> text;
    for (const auto& kv : values) {
        const auto ti = types.find(kv.first);
        text.emplace(kv.first,
                     ladderapp::FormatIecValueText(kv.second,
                                                   ti == types.end() ? std::string()
                                                                     : ti->second));
    }
    const QString filter = m_varFilter->text().trimmed();
    auto isVisible = [&filter](const std::string& name) {
        return filter.isEmpty() ||
               QString::fromStdString(name).contains(filter, Qt::CaseInsensitive);
    };
    int matches = 0;
    for (const auto& kv : snap)
        if (isVisible(kv.first)) ++matches;
    if (matches > 0 && m_vars->rowCount() == matches) {
        int r = 0;
        for (const auto& kv : snap) {
            if (!isVisible(kv.first)) continue;
            const auto ti = text.find(kv.first);
            m_vars->item(r, 1)->setText(
                QString::fromStdString(ti == text.end() ? std::to_string(kv.second)
                                                        : ti->second));
            ++r;
        }
    } else {
        m_vars->setRowCount(0);
        for (const auto& kv : snap) {
            if (!isVisible(kv.first)) continue;
            const int r = m_vars->rowCount();
            m_vars->insertRow(r);
            auto* k = new QTableWidgetItem(QString::fromStdString(kv.first));
            const auto ti = text.find(kv.first);
            auto* v = new QTableWidgetItem(QString::fromStdString(
                ti == text.end() ? std::to_string(kv.second) : ti->second));
            v->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
            m_vars->setItem(r, 0, k);
            m_vars->setItem(r, 1, v);
        }
    }

    // 状态行
    m_state->setText(tr("%1 · 周期 %2 μs · %3")
                         .arg(StateText(m_engine->State()))
                         .arg(m_engine->EffectiveCycleUs())
                         .arg(m_engine->FakeMode() ? tr("模拟模式") : tr("真实网卡")));

    // 广播给 LD/ST 编辑器（运行值芯片）；同帧快照保证各视图显示一致
    emit varsUpdated(snap, text);
}
