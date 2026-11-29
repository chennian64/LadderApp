// 基础指令测试面板实现。协议侧只走 LA1（DeviceClient），判据只读
// basic_instr_manifest.json —— 与 test/network/basic_instr_host_test.cpp 同一份事实源。
#include "BasicInstrPanel.h"
#include "RuntimeExe.h"    // LocateLadderRuntimeExe / FreeLoopbackPort / RuntimeLauncher

#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileInfoList>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLabel>
#include <QLineEdit>
#include <QMap>
#include <QPlainTextEdit>
#include <QProcess>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStringList>
#include <QTcpServer>
#include <QTableWidget>
#include <QTimer>
#include <QTreeWidget>
#include <algorithm>
#include <functional>

#include "DeviceClient.h"
#include "RuntimeExe.h"   // LocateLadderRuntimeExe / FreeLoopbackPort
#include "ladderapp/common/DeviceProtocol.hpp"

using ladderapp::proto::Service;

struct BasicInstrPanel::Ui {
    DeviceClient* client = nullptr;      // 挂在面板下，由 Qt 析构
    QTreeWidget* tree = nullptr;
    QLineEdit* search = nullptr;
    QLineEdit* manifestPath = nullptr;
    QLineEdit* host = nullptr;
    QSpinBox* port = nullptr;
    QPushButton* loadBtn = nullptr;
    QPushButton* connBtn = nullptr;
    QPushButton* simBtn = nullptr;
    QPushButton* runOneBtn = nullptr;
    QPushButton* runAllBtn = nullptr;
    QPushButton* exportBtn = nullptr;
    QLabel* status = nullptr;
    QTableWidget* vars = nullptr;
    QLabel* detail = nullptr;
    QPlainTextEdit* logView = nullptr;
    QTimer* tick = nullptr;
    QTimer* conn = nullptr;
    QTimer* stopTimer = nullptr;
    qint64 stopDeadline = 0;
};

BasicInstrPanel::BasicInstrPanel(QWidget* parent) : QWidget(parent), u(std::make_shared<Ui>())
{
    buildUi();
    m_client = std::make_unique<DeviceClient>(this);
    u->client = m_client.get();
    connect(u->client, &DeviceClient::connected, this, [this] {
        u->conn->stop();
        m_connDeadline = 0;
        log(QObject::tr("已连接 %1").arg(u->client->PeerAddress()));
        u->connBtn->setText(QObject::tr("断开"));
        u->status->setText(statusText());
        if (m_rewinding) {
            // 冷复位重启完成：时间线回到 s0 之前，接着把刚才那一批重放到目标步
            m_rewinding = false;
            m_curStep = -1;
            pump();
        }
    });
    connect(u->client, &DeviceClient::disconnected, this, [this] {
        u->connBtn->setText(QObject::tr("连接"));
        u->status->setText(statusText());
    });
    connect(u->client, &DeviceClient::transportError, this, [this](const QString& m) {
        log(QObject::tr("传输错误：%1").arg(m));
    });
    connect(u->tick, &QTimer::timeout, this, &BasicInstrPanel::onTick);
    // 连接重试：虚拟 PLC 子进程要先把工程装进引擎（约 1s）才开 LA1 监听，
    // 起进程后立刻连必然被拒；冷复位重启时同理。不重试就会永远停在"未连接"。
    u->conn = new QTimer(this);
    u->conn->setInterval(300);
    connect(u->conn, &QTimer::timeout, this, &BasicInstrPanel::onConnectRetry);
    u->stopTimer = new QTimer(this);
    u->stopTimer->setInterval(50);
    connect(u->stopTimer, &QTimer::timeout, this, &BasicInstrPanel::onStopPlcPoll);
    if (QFileInfo::exists(defaultManifestPath())) loadManifest(defaultManifestPath());
}

BasicInstrPanel::~BasicInstrPanel() { stopSimulationImpl(/*waitSync=*/true); }

QString BasicInstrPanel::defaultManifestPath() const
{
    // 构建产物在 build/<...>/Debug，夹具两件套在仓库根的 artifacts/fixtures：逐级往上找
    QDir dir(QApplication::applicationDirPath());
    for (int i = 0; i < 6; ++i) {
        for (const QString name : {QStringLiteral("artifacts/fixtures/basic_instr_manifest.json"),
                                   QStringLiteral("basic_instr_manifest.json")}) {
            const QString p = dir.filePath(name);
            if (QFileInfo::exists(p)) return QFileInfo(p).absoluteFilePath();
        }
        if (!dir.cdUp()) break;
    }
    return QStringLiteral("artifacts/fixtures/basic_instr_manifest.json");
}

// 定位规则与端口算法都在 RuntimeExe.h：--devdbg 那条自动化通路要起同一个 exe，
// 两处各抄一份的话，换个构建目录就会出现"面板起得来、门起不来"的偏科。
QString BasicInstrPanel::runtimeExePath() const
{
    return LocateLadderRuntimeExe();
}

quint16 BasicInstrPanel::freePort() const
{
    return FreeLoopbackPort();
}

void BasicInstrPanel::buildUi()
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(4);

    auto* row1 = new QHBoxLayout();
    u->manifestPath = new QLineEdit(defaultManifestPath(), this);
    u->manifestPath->setObjectName(QStringLiteral("biManifestPath"));
    u->loadBtn = new QPushButton(QObject::tr("载入清单"), this);
    u->loadBtn->setObjectName(QStringLiteral("biLoad"));
    row1->addWidget(new QLabel(QObject::tr("清单"), this));
    row1->addWidget(u->manifestPath, 1);
    row1->addWidget(u->loadBtn);
    root->addLayout(row1);

    auto* row2 = new QHBoxLayout();
    u->host = new QLineEdit(QStringLiteral("127.0.0.1"), this);
    u->host->setObjectName(QStringLiteral("biHost"));
    u->host->setMaximumWidth(110);
    u->port = new QSpinBox(this);
    u->port->setObjectName(QStringLiteral("biPort"));
    u->port->setRange(1, 65535);
    u->port->setValue(static_cast<int>(ladderapp::proto::kDefaultPort));
    u->connBtn = new QPushButton(QObject::tr("连接"), this);
    u->connBtn->setObjectName(QStringLiteral("biConnect"));
    u->simBtn = new QPushButton(QObject::tr("启动虚拟 PLC"), this);
    u->simBtn->setObjectName(QStringLiteral("biSim"));
    u->status = new QLabel(QObject::tr("未连接"), this);
    u->status->setObjectName(QStringLiteral("biStatus"));
    row2->addWidget(new QLabel(QStringLiteral("host"), this));
    row2->addWidget(u->host);
    row2->addWidget(new QLabel(QStringLiteral("port"), this));
    row2->addWidget(u->port);
    row2->addWidget(u->connBtn);
    row2->addWidget(u->simBtn);
    row2->addWidget(u->status, 1);
    root->addLayout(row2);

    auto* split = new QSplitter(Qt::Horizontal, this);

    auto* leftBox = new QWidget(split);
    auto* lb = new QVBoxLayout(leftBox);
    lb->setContentsMargins(0, 0, 0, 0);
    u->search = new QLineEdit(leftBox);
    u->search->setObjectName(QStringLiteral("biSearch"));
    u->search->setPlaceholderText(QObject::tr("过滤指令/分组…"));
    u->tree = new QTreeWidget(leftBox);
    u->tree->setObjectName(QStringLiteral("biTree"));
    u->tree->setHeaderLabels({ QObject::tr("条目"), QObject::tr("判定") });
    u->tree->setUniformRowHeights(true);
    // 判定表不是输入区：可编辑单元格会拉起就地编辑器，既可能把期望值改掉，
    // 也让真实点击走查在切页时踩到临时控件的生命周期
    u->tree->setEditTriggers(QAbstractItemView::NoEditTriggers);
    lb->addWidget(u->search);
    lb->addWidget(u->tree, 1);

    auto* rightBox = new QWidget(split);
    auto* rb = new QVBoxLayout(rightBox);
    rb->setContentsMargins(0, 0, 0, 0);
    u->detail = new QLabel(QObject::tr("选中左侧条目看细节"), rightBox);
    u->detail->setObjectName(QStringLiteral("biDetail"));
    u->detail->setWordWrap(true);
    u->vars = new QTableWidget(0, 4, rightBox);
    u->vars->setObjectName(QStringLiteral("biVars"));
    u->vars->setHorizontalHeaderLabels({ QObject::tr("变量"), QObject::tr("期望"),
                                         QObject::tr("实得"), QObject::tr("判定") });
    u->vars->setEditTriggers(QAbstractItemView::NoEditTriggers);
    u->vars->horizontalHeader()->setStretchLastSection(true);
    rb->addWidget(u->detail);
    rb->addWidget(u->vars, 1);

    auto* row3 = new QHBoxLayout();
    u->runOneBtn = new QPushButton(QObject::tr("测这一条"), rightBox);
    u->runOneBtn->setObjectName(QStringLiteral("biRunOne"));
    u->runAllBtn = new QPushButton(QObject::tr("全部跑一遍"), rightBox);
    u->runAllBtn->setObjectName(QStringLiteral("biRunAll"));
    u->exportBtn = new QPushButton(QObject::tr("导出结果"), rightBox);
    u->exportBtn->setObjectName(QStringLiteral("biExport"));
    row3->addWidget(u->runOneBtn);
    row3->addWidget(u->runAllBtn);
    row3->addWidget(u->exportBtn);
    row3->addStretch(1);
    rb->addLayout(row3);

    split->addWidget(leftBox);
    split->addWidget(rightBox);
    split->setStretchFactor(0, 2);
    split->setStretchFactor(1, 3);
    root->addWidget(split, 1);

    u->logView = new QPlainTextEdit(this);
    u->logView->setObjectName(QStringLiteral("biLog"));
    u->logView->setReadOnly(true);
    u->logView->setMaximumBlockCount(400);
    u->logView->setFixedHeight(88);
    root->addWidget(u->logView);

    u->tick = new QTimer(this);
    // 采样间隔取 1ms —— 不是"每毫秒发一次"，而是"别自己加延迟"。
    // 真正的节拍由 LA1 往返决定（onTick 用 m_tickBusy 保证同一时刻只有一发在飞，
    // 回来的那一刻才发下一发），所以设成 1ms 的实际效果就是"来回一趟采一次"。
    //
    // 为什么必须这么快：判据里有一类**单扫描脉冲**（TOF 撤供电后的延时保持、
    // RES 同拍清累加器、LD 上升沿触点…），只在一拍内为 1，采到算过、漏采算失败。
    // 这条工程的 212 条库指令编在同一个扫描里，一拍约 2ms，原先写死的 5ms
    // 等于每两拍才看一眼 —— 现场表现就是"今天绿明天红"。
    // basic_instr_host_test 里对这条有同款约定（"一拍至少采 4 次"）。
    u->tick->setInterval(1);

    connect(u->loadBtn, &QPushButton::clicked, this,
            [this] { loadManifest(u->manifestPath->text()); });
    connect(u->connBtn, &QPushButton::clicked, this, &BasicInstrPanel::onConnectClicked);
    connect(u->simBtn, &QPushButton::clicked, this, &BasicInstrPanel::onSimClicked);
    connect(u->runOneBtn, &QPushButton::clicked, this, &BasicInstrPanel::runSelected);
    connect(u->runAllBtn, &QPushButton::clicked, this, &BasicInstrPanel::runAll);
    connect(u->exportBtn, &QPushButton::clicked, this, [this] {
        const QString path = QDir::current().filePath(QStringLiteral("basic_instr_gui_result.txt"));
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            log(QObject::tr("导不出去：%1").arg(path));
            return;
        }
        f.write(summaryText().toUtf8());
        f.close();
        log(QObject::tr("结果已导出：%1").arg(path));
    });
    connect(u->search, &QLineEdit::textChanged, this, &BasicInstrPanel::onSearch);
    connect(u->tree, &QTreeWidget::itemSelectionChanged, this,
            &BasicInstrPanel::onTreeSelection);
    connect(u->tree, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem*, int) { runSelected(); });
}

// ---------------------------------------------------------------------------
// 清单
// ---------------------------------------------------------------------------
bool BasicInstrPanel::loadManifest(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        log(QObject::tr("清单打不开：%1").arg(path));
        return false;
    }
    QJsonParseError pe{};
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll(), &pe);
    if (!doc.isObject()) {
        log(QObject::tr("清单不是对象：%1").arg(pe.errorString()));
        return false;
    }
    const QJsonObject root = doc.object();
    m_steps.clear();
    m_items.clear();
    m_kindOf.clear();
    for (const QJsonValue& v : root.value(QStringLiteral("drive")).toArray()) {
        const QJsonObject o = v.toObject();
        Step st;
        st.label = o.value(QStringLiteral("label")).toString();
        st.writes = o.value(QStringLiteral("writes")).toObject();
        st.cycles = o.value(QStringLiteral("cycles")).toInt(1);
        m_steps.push_back(st);
    }
    for (const QJsonValue& v : root.value(QStringLiteral("expects")).toArray()) {
        const QJsonObject o = v.toObject();
        Item it;
        it.group = o.value(QStringLiteral("group")).toString();
        it.var = o.value(QStringLiteral("var")).toString();
        it.kind = o.value(QStringLiteral("kind")).toString();
        m_kindOf.insert(it.var, it.kind);
        it.expect = static_cast<long long>(o.value(QStringLiteral("expect")).toDouble());
        it.step = o.value(QStringLiteral("step")).toInt();
        it.live = o.value(QStringLiteral("live")).toInt(1);
        it.pulse = o.value(QStringLiteral("pulse")).toInt(0);
        it.note = o.value(QStringLiteral("note")).toString();
        it.name = it.var;
        m_kindOf.insert(it.var, it.kind);
        if (it.live == 0) {
            it.verdict = 3;
            it.note = QObject::tr("单扫描脉冲：%1").arg(it.note);
        }
        m_items.push_back(it);
    }
    const QJsonObject sweep = root.value(QStringLiteral("sweep")).toObject();
    const long long sweepCalls = sweep.value(QStringLiteral("called")).toDouble();
    // 库扫描由上位机写 swTrig 的上升沿触发 SINGLE 任务，夹具把"整个扫描体跑完"
    // 记在 swSweepCalls 上（它是扫描体的最后一条语句）。所以每条库指令的按钮
    // 判据 = 触发一次扫描后 swSweepCalls 被重新写满 —— 不是只看"下发没报错"。
    m_sweepCalls = sweepCalls;
    m_sweepStep = -1;
    for (int i = 0; i < m_steps.size(); ++i) {
        // 清单里 writes 的值是 JSON 数字（DriveWrites 统一写 0/1），不能按 bool 读
        const QJsonValue tv = m_steps[i].writes.value(QStringLiteral("swTrig"));
        if ((tv.isBool() && tv.toBool()) || tv.toDouble(0) != 0.0) {
            m_sweepStep = i;
            break;
        }
    }
    const int trigStep = m_sweepStep;
    if (trigStep < 0 && sweepCalls > 0)
        log(QObject::tr("驱动步里没有 swTrig=1 的触发步，库扫描条目无法在面板上跑"));
    for (const QJsonValue& v : sweep.value(QStringLiteral("rows")).toArray()) {
        const QJsonObject o = v.toObject();
        Item it;
        it.group = QObject::tr("库·") + o.value(QStringLiteral("group")).toString();
        it.name = o.value(QStringLiteral("pou")).toString();
        for (const QJsonValue& r : o.value(QStringLiteral("result")).toArray())
            it.resultSlots << r.toString();
        if (o.value(QStringLiteral("status")).toString() == QLatin1String("skipped")) {
            it.var = it.name;
            it.kind = QStringLiteral("skip");
            it.step = -3;
            it.live = 0;
            it.verdict = 3;
            it.note = o.value(QStringLiteral("reason")).toString();
        } else if (trigStep < 0) {
            it.var = it.name;
            it.kind = QStringLiteral("skip");
            it.step = -3;
            it.live = 0;
            it.verdict = 3;
            it.note = QObject::tr("夹具未生成触发垫片");
        } else {
            it.var = QStringLiteral("swSweepCalls");
            it.kind = QStringLiteral("reg");
            it.expect = sweepCalls;
            it.step = trigStep;
            it.live = 1;
            // SINGLE 任务是异步激活的，凭证什么时候写满取决于调度：按"窗口里采到过"判
            it.pulse = 1;
            it.note = it.resultSlots.isEmpty()
                          ? QObject::tr("无返回值/无输出槽")
                          : QObject::tr("结果槽 %1").arg(it.resultSlots.join(QStringLiteral(", ")));
        }
        m_items.push_back(it);
    }
    for (const QJsonValue& v : root.value(QStringLiteral("ldCoverage")).toArray()) {
        const QJsonObject o = v.toObject();
        if (o.value(QStringLiteral("covered")).toInt() == 1) continue;
        Item it;
        it.group = QObject::tr("LD 未覆盖");
        it.name = o.value(QStringLiteral("item")).toString();
        it.var = it.name;
        it.kind = QStringLiteral("skip");
        it.step = -3;
        it.live = 0;
        it.verdict = 3;
        it.note = o.value(QStringLiteral("note")).toString();
        m_items.push_back(it);
    }
    for (const QJsonValue& v : root.value(QStringLiteral("gaps")).toArray()) {
        const QJsonObject o = v.toObject();
        Item it;
        it.group = QObject::tr("实测偏差/缺口");
        it.name = o.value(QStringLiteral("area")).toString();
        it.var = it.name;
        it.kind = QStringLiteral("gap");
        it.step = -3;
        it.live = 0;
        it.verdict = 3;
        it.note = o.value(QStringLiteral("what")).toString();
        m_items.push_back(it);
    }
    rebuildTree();
    log(QObject::tr("清单已载入：%1 条可测项、%2 个驱动步")
            .arg(m_items.size()).arg(m_steps.size()));
    return true;
}

void BasicInstrPanel::rebuildTree()
{
    u->tree->clear();
    QMap<QString, QTreeWidgetItem*> groups;
    for (int i = 0; i < m_items.size(); ++i) {
        const Item& it = m_items[i];
        QTreeWidgetItem* g = groups.value(it.group, nullptr);
        if (g == nullptr) {
            g = new QTreeWidgetItem(u->tree);
            g->setText(0, it.group);
            groups.insert(it.group, g);
        }
        auto* leaf = new QTreeWidgetItem(g);
        leaf->setText(0, it.name);
        leaf->setData(0, Qt::UserRole, i);
    }
    u->tree->expandToDepth(0);
    refreshVerdicts();
    applyFilter(u->search->text());
}

void BasicInstrPanel::refreshVerdicts()
{
    for (int g = 0; g < u->tree->topLevelItemCount(); ++g) {
        QTreeWidgetItem* gi = u->tree->topLevelItem(g);
        for (int i = 0; i < gi->childCount(); ++i) {
            QTreeWidgetItem* c = gi->child(i);
            const int idx = c->data(0, Qt::UserRole).toInt();
            if (idx < 0 || idx >= m_items.size()) continue;
            const Item& it = m_items[idx];
            QString text;
            switch (it.verdict) {
            case 1: text = QObject::tr("通过"); break;
            case 2: text = QObject::tr("失败"); break;
            case 3: text = QObject::tr("仅按拍判"); break;
            default: text = QString::fromUtf8("—"); break;
            }
            c->setText(1, text);
        }
    }
}

void BasicInstrPanel::applyFilter(const QString& text)
{
    const QString needle = text.trimmed();
    std::function<bool(QTreeWidgetItem*)> walk = [&](QTreeWidgetItem* it) -> bool {
        if (it->childCount() > 0) {
            bool any = false;
            for (int i = 0; i < it->childCount(); ++i)
                any = walk(it->child(i)) || any;
            if (!needle.isEmpty()) it->setHidden(!any);
            return any;
        }
        const int idx = it->data(0, Qt::UserRole).toInt();
        bool hit = needle.isEmpty() || it->text(0).contains(needle, Qt::CaseInsensitive);
        if (!hit && idx >= 0 && idx < m_items.size())
            hit = m_items[idx].note.contains(needle, Qt::CaseInsensitive);
        it->setHidden(!hit);
        return hit;
    };
    for (int i = 0; i < u->tree->topLevelItemCount(); ++i) walk(u->tree->topLevelItem(i));
}

void BasicInstrPanel::onSearch(const QString& text) { applyFilter(text); }

void BasicInstrPanel::onTreeSelection()
{
    const auto sel = u->tree->selectedItems();
    if (sel.isEmpty()) return;
    const int idx = sel.first()->data(0, Qt::UserRole).toInt();
    showDetail(idx);
}

void BasicInstrPanel::showDetail(int idx)
{
    if (idx < 0 || idx >= m_items.size()) return;
    const Item& it = m_items[idx];
    const QString expectTxt = it.kind == QLatin1String("coil")
        ? (it.expect != 0 ? QStringLiteral("TRUE") : QStringLiteral("FALSE"))
        : QString::number(it.expect);
    QString judge;
    if (it.step == -3)
        judge = QObject::tr("不可跑：这一条只作说明（缺口/门禁/仅按拍判）");
    else if (it.live == 0)
        judge = QObject::tr("单扫描脉冲：实时侧采不到，由 --selftest 按拍判");
    else if (it.var == QLatin1String("swSweepCalls"))
        judge = QObject::tr("清零凭证 → 触发库扫描（SINGLE 任务）→ 读回 swSweepCalls=%1")
                    .arg(expectTxt);
    else
        judge = QObject::tr("判据变量 %1，期望 %2（驱动步 %3）")
                    .arg(it.var, expectTxt).arg(it.step);
    u->detail->setText(QString::fromUtf8("<b>%1 · %2</b><br>%3<br>%4")
                           .arg(it.group, it.name, judge, it.note));

    QStringList names;
    if (it.live != 0 && it.step >= 0) names << it.var;
    for (const QString& s : it.resultSlots)
        if (!names.contains(s)) names << s;       // 库指令顺带显示结果槽，便于手查
    u->vars->setRowCount(names.size());
    for (int i = 0; i < names.size(); ++i) {
        const bool judged = (i == 0 && names[i] == it.var && it.live != 0 && it.step >= 0);
        u->vars->setItem(i, 0, new QTableWidgetItem(names[i]));
        u->vars->setItem(i, 1, new QTableWidgetItem(judged ? expectTxt : QStringLiteral("-")));
        u->vars->setItem(i, 2, new QTableWidgetItem(
            m_lastVals.contains(names[i]) ? QString::number(m_lastVals.value(names[i]))
                                          : QStringLiteral("-")));
        u->vars->setItem(i, 3, new QTableWidgetItem(judged
            ? (it.verdict == 1 ? QObject::tr("通过")
                               : it.verdict == 2 ? QObject::tr("失败")
                                                 : QStringLiteral("—"))
            : QObject::tr("参考")));
    }
}

bool BasicInstrPanel::selectItem(const QString& group, const QString& name)
{
    for (int g = 0; g < u->tree->topLevelItemCount(); ++g) {
        QTreeWidgetItem* gi = u->tree->topLevelItem(g);
        if (!group.isEmpty() && gi->text(0) != group) continue;
        for (int i = 0; i < gi->childCount(); ++i) {
            QTreeWidgetItem* c = gi->child(i);
            if (!name.isEmpty() && c->text(0) != name) continue;
            u->tree->setCurrentItem(c);
            showDetail(c->data(0, Qt::UserRole).toInt());
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------
// 连接 / 虚拟 PLC 子进程
// ---------------------------------------------------------------------------
bool BasicInstrPanel::ensureConnected()
{
    if (u->client->IsConnected()) return true;
    log(QObject::tr("未连接：先「启动虚拟 PLC」，或填 host:port 后「连接」"));
    return false;
}

void BasicInstrPanel::onConnectRetry()
{
    if (m_client && m_client->IsConnected()) {
        u->conn->stop();
        m_connDeadline = 0;
        return;
    }
    // 超时判定必须排在"让路"之前：socket 卡在 ConnectingState（对端没应答、
    // 半开连接）时 IsConnecting() 会一直为真，若先让路就永远不再看 deadline，
    // 面板会一直停在跑测中直到上层超时。deadline 为 0 表示"没在等待连接"，
    // 此时 now > 0 恒真，不能当超时用。
    if (m_connDeadline != 0 && QDateTime::currentMSecsSinceEpoch() > m_connDeadline) {
        u->conn->stop();
        m_connDeadline = 0;
        log(QObject::tr("连不上 %1:%2（%3 已过）")
                .arg(u->host->text()).arg(u->port->value())
                .arg(m_plcLog.isEmpty() ? QObject::tr("在线设备")
                                        : QObject::tr("虚拟 PLC 日志 %1").arg(m_plcLog)));
        // 冷复位重启等不到连接：无论 rewinding 与否都要把面板从"跑测中"放出来，
        // 否则 m_busy 永远是 true，整批会干等满 15 分钟才由 film 超时收场。
        if (m_busy) {
            m_rewinding = false;
            finishRun();
        }
        return;
    }
    // 上一次握手还没完成时让路：ConnectTo 一进来就 abort 旧 socket，300ms 的
    // 轮询周期短于"子进程刚起、还在建连"的耗时，硬重连会把每次握手都掐断。
    if (m_client && m_client->IsConnecting()) return;
    if (m_client)
        m_client->ConnectTo(u->host->text(), static_cast<quint16>(u->port->value()));
}

void BasicInstrPanel::beginConnect(int deadlineMs)
{
    m_connDeadline = QDateTime::currentMSecsSinceEpoch() + deadlineMs;
    u->conn->start();
    onConnectRetry();
}

void BasicInstrPanel::onConnectClicked()
{
    if (u->client->IsConnected()) {
        u->client->Disconnect();
        log(QObject::tr("已断开"));
        return;
    }
    beginConnect(10000);
}

void BasicInstrPanel::onSimClicked()
{
    if (m_plc && m_plc->state() != RuntimeLauncher::NotRunning) stopSimulation();
    else startSimulation();
}

bool BasicInstrPanel::startSimulation()
{
    const QString exe = runtimeExePath();
    if (exe.isEmpty()) {
        log(QObject::tr("找不到 ladderRuntime.exe（先构建 ladderRuntime 目标）"));
        return false;
    }
    QDir up = QFileInfo(u->manifestPath->text()).absoluteDir();
    // 被测工程按清单同名找（<x>_manifest.json → <x>.ldproj），与 --uitest 同一口径；
    // 找不到再退回 basic_instr.ldproj 的老命名。
    QString stem = QFileInfo(u->manifestPath->text()).completeBaseName();
    if (stem.endsWith(QStringLiteral("_manifest"))) stem.chop(9);
    QString proj = up.filePath(stem + QStringLiteral(".ldproj"));
    if (!QFileInfo::exists(proj)) proj = up.filePath(QStringLiteral("basic_instr.ldproj"));
    if (!QFileInfo::exists(proj)) {
        log(QObject::tr("找不到虚拟 PLC 工程：%1（先跑 basic_instr_sample）").arg(proj));
        return false;
    }
    const quint16 p = freePort();
    if (p == 0) {
        log(QObject::tr("取不到空闲端口"));
        return false;
    }
    m_plcPort = p;
    m_plcLog = QDir::tempPath() + QStringLiteral("/basic_instr_plc_gui.log");
    if (!m_plc) m_plc.reset(new RuntimeLauncher());
    const QStringList args{ QStringLiteral("--project"), proj,
                            QStringLiteral("--fake"),   QStringLiteral("--io"),
                            QStringLiteral("virtual"),  QStringLiteral("--cycleUs"),
                            QStringLiteral("1000"),     QStringLiteral("--devport"),
                            QString::number(p),
                            // 面板只走 LA1；Modbus/OPC UA 关掉，免得和同时跑着的
                            // 命令行门（basic_instr_host_test）抢固定端口
                            QStringLiteral("--modbusport"), QStringLiteral("0"),
                            QStringLiteral("--uaport"), QStringLiteral("0") };
    log(QObject::tr("启动虚拟 PLC：%1").arg(args.join(QLatin1Char(' '))));
    m_plc->start(exe, args, m_plcLog);
    if (!m_plc->waitForStarted(5000)) {
        log(QObject::tr("子进程没起来：%1").arg(m_plc->errorString()));
        return false;
    }
    u->host->setText(QStringLiteral("127.0.0.1"));
    u->port->setValue(static_cast<int>(p));
    u->simBtn->setText(QObject::tr("停止虚拟 PLC"));
    beginConnect(30000);
    return true;
}

void BasicInstrPanel::stopSimulation()
{
    stopSimulationImpl(/*waitSync=*/false);
}

void BasicInstrPanel::stopSimulationImpl(bool waitSync)
{
    u->conn->stop();
    m_connDeadline = 0;
    u->tick->stop();
    m_tickBusy = false;
    m_curStep = -1;         // 进程一停，PLC 状态就没了：时间线从头算
    if (m_client) m_client->Disconnect();
    if (m_plc && m_plc->state() != RuntimeLauncher::NotRunning) {
        m_plc->terminate();
        if (waitSync) {
            // 仅析构阶段保留短超时同步兜底，防止孤儿进程残留
            if (u && u->stopTimer) u->stopTimer->stop();
            if (!m_plc->waitForFinished(500)) {
                m_plc->kill();
                m_plc->waitForFinished(300);
            }
            log(QObject::tr("虚拟 PLC 已停止，日志：%1").arg(m_plcLog));
        } else {
            // 正常交互停止改为异步非阻塞轮询 + 3s 超时强杀，避免阻塞 UI 线程
            if (m_plc->waitForFinished(0)) {
                log(QObject::tr("虚拟 PLC 已停止，日志：%1").arg(m_plcLog));
            } else if (u && u->stopTimer) {
                u->stopDeadline = QDateTime::currentMSecsSinceEpoch() + 3000;
                u->stopTimer->start();
            }
        }
    }
    if (u) u->simBtn->setText(QObject::tr("启动虚拟 PLC"));
    // 停机后芯片上留的是最后一拍的数，会误导：清掉
    m_lastVals.clear();
    emit varsUpdated({}, {});
}

void BasicInstrPanel::onStopPlcPoll()
{
    if (!m_plc || m_plc->state() == RuntimeLauncher::NotRunning || m_plc->waitForFinished(0)) {
        if (u && u->stopTimer) u->stopTimer->stop();
        log(QObject::tr("虚拟 PLC 已停止，日志：%1").arg(m_plcLog));
        return;
    }
    if (u && QDateTime::currentMSecsSinceEpoch() >= u->stopDeadline) {
        m_plc->kill();
        m_plc->waitForFinished(0);
        u->stopTimer->stop();
        log(QObject::tr("虚拟 PLC 超时强杀完成，日志：%1").arg(m_plcLog));
    }
}

// ---------------------------------------------------------------------------
// 跑：写输入 -> 等拍 -> 回读 -> 判定
// ---------------------------------------------------------------------------
void BasicInstrPanel::runSelected()
{
    const auto sel = u->tree->selectedItems();
    if (sel.isEmpty() || sel.first()->childCount() > 0) {
        log(QObject::tr("先在左侧选中一条"));
        return;
    }
    beginRun({ sel.first()->data(0, Qt::UserRole).toInt() }, QString());
}

void BasicInstrPanel::runAll()
{
    QVector<int> all;
    for (int i = 0; i < m_items.size(); ++i)
        if (m_items[i].live != 0 && m_items[i].step >= 0) all.push_back(i);
    beginRun(all, QObject::tr("整批"));
}

void BasicInstrPanel::setBusy(bool b)
{
    m_busy = b;
    u->runOneBtn->setEnabled(!b);
    u->runAllBtn->setEnabled(!b);
    u->status->setText(b ? QObject::tr("跑测中…") : statusText());
    emit busyChanged(b);
}

QString BasicInstrPanel::statusText() const
{
    const QString link = (m_client && m_client->IsConnected())
        ? QObject::tr("已连接 %1").arg(m_client->PeerAddress())
        : QObject::tr("未连接");
    return QObject::tr("%1 ｜ 通过 %2 / 失败 %3 / 已测 %4")
        .arg(link).arg(m_passed).arg(m_failed).arg(m_run);
}

QString BasicInstrPanel::summaryText() const
{
    QString s = QObject::tr("== 基础指令面板结果 ==\n已测 %1，通过 %2，失败 %3\n")
                    .arg(m_run).arg(m_passed).arg(m_failed);
    for (const Item& it : m_items) {
        if (it.verdict != 1 && it.verdict != 2) continue;
        s += QString::fromUtf8("%1  %2 · %3  %4\n")
                 .arg(it.verdict == 1 ? QStringLiteral("PASS") : QStringLiteral("FAIL"),
                      it.group, it.name, it.note.left(70));
    }
    return s;
}

void BasicInstrPanel::beginRun(QVector<int> itemIdx, const QString& what)
{
    itemIdx.erase(std::remove_if(itemIdx.begin(), itemIdx.end(),
                                 [this](int i) {
                                     return i < 0 || i >= m_items.size() ||
                                            m_items[i].live == 0 ||
                                            m_items[i].step < 0;
                                 }),
                  itemIdx.end());
    if (itemIdx.isEmpty()) {
        log(QObject::tr("没有可实时判定的条目（单扫描脉冲只归 --selftest）"));
        return;
    }
    if (m_busy) {
        log(QObject::tr("上一批还没跑完"));
        return;
    }
    // 判据依赖"从 s0 一路按驱动步走过来"的状态：计数器 CV 是跨步累加的（s3/s5/s7
    // 三个上升沿才是 3），定时器保持也连着。所以队列必须按步号升序走，且走到过
    // 的步不能回头再判。
    std::sort(itemIdx.begin(), itemIdx.end(), [this](int a, int b) {
        return m_items[a].step < m_items[b].step;
    });
    const int want = m_items[itemIdx.first()].step;
    if (!ensureConnected()) return;
    if (want <= m_curStep) {
        const bool isSim = m_plc && m_plc->state() != RuntimeLauncher::NotRunning;
        if (!isSim) {
            // 在线（真机）不能替用户冷复位，只能把驱动步重放一遍并讲明白：
            // 计数/累加类判据会带着上一轮的值，偏大属正常。
            log(QObject::tr("时间线已过 s%1：真机不做冷复位，重放驱动步后判据可能偏大")
                    .arg(m_curStep));
            m_curStep = -1;
        } else {
            log(QObject::tr("时间线已过 s%1：重启虚拟 PLC 从 s0 重放").arg(m_curStep));
            m_queue = itemIdx;
            m_batchLabel = what;
            m_rewinding = true;
            setBusy(true);
            stopSimulation();
            if (!startSimulation()) {
                m_rewinding = false;
                setBusy(false);
                return;
            }
            // 起不来的兜底：超时当作失败收尾，不把面板锁在跑测中。
            // 只认**本轮**的冷复位：上一轮留下的兜底在 m_rewinding 上分不清是谁的
            // —— 上次重启（如单条抽样那次）排下的 40s 定时器，若正好落在这一次
            // 重启的等待窗口里，就会把这次还在等连接的重启判成"没连上"中止整批
            // （实测：批跑刚起 14s 就被上一轮 s26 的兜底杀了，子进程日志里 TCP
            // 22.376s 就接了上位机）。代数不同即让路。
            const int gen = ++m_rewindGen;
            QTimer::singleShot(40000, this, [this, gen] {
                if (!m_rewinding || gen != m_rewindGen) return;
                m_rewinding = false;
                log(QObject::tr("虚拟 PLC 重启后没连上，本次跑测中止"));
                finishRun();
            });
            return;
        }
    }
    m_queue = itemIdx;
    m_batchLabel = what;
    m_batch.clear();
    setBusy(true);
    pump();
}

void BasicInstrPanel::pump()
{
    if (m_rewinding) return;              // 等 connected 信号再推进
    if (m_queue.isEmpty()) { finishRun(); return; }

    const int want = m_items[m_queue.first()].step;
    if (want < 0 || want >= m_steps.size()) {
        QVector<int> rest;
        for (int i = 0; i < m_queue.size(); ++i)
            if (m_items[m_queue[i]].step == want) rest.push_back(m_queue[i]);
        for (int i = m_queue.size() - 1; i >= 0; --i)
            if (m_items[m_queue[i]].step == want) m_queue.removeAt(i);
        for (int idx : rest) m_items[idx].verdict = 3;
        refreshVerdicts();
        pump();
        return;
    }
    // 时间线还差几步：先把中间步"只驱动不判定"地推过去
    if (m_curStep + 1 < want) {
        drive(m_curStep + 1, QVector<int>());
        return;
    }
    QVector<int> judge;
    for (int i = 0; i < m_queue.size(); ++i)
        if (m_items[m_queue[i]].step == want) judge.push_back(m_queue[i]);
    for (int i = m_queue.size() - 1; i >= 0; --i)
        if (m_items[m_queue[i]].step == want) m_queue.removeAt(i);
    drive(want, judge);
}

// 驱动一个步：下发该步输入 -> 等拍 -> （judge 非空则）判定。
void BasicInstrPanel::drive(int step, const QVector<int>& judge)
{
    m_batchStep = step;
    m_batch = judge;
    m_saw.clear();
    m_saw.resize(m_items.size());
    const QJsonObject w = m_steps[step].writes;
    const bool trigSweep = (step == m_sweepStep);
    auto then = [this, step, judge]() { waitCyclesThen(judge, step); };
    if (w.isEmpty() && !trigSweep) {
        then();
        return;
    }
    // 触发库扫描前先把"跑完了"的凭证清零：否则读到的是上一批留下的 212，
    // 这一批即使没触发也会报绿。
    if (trigSweep) {
        u->client->Request(static_cast<quint16>(Service::SetVars),
                           QJsonObject{{QStringLiteral("vars"),
                                       QJsonObject{{QStringLiteral("swSweepCalls"), 0}}}},
                           [this, w, then](const QJsonObject& r) {
                               if (!r.value(QStringLiteral("ok")).toBool())
                                   log(QObject::tr("清零 swSweepCalls 被拒：%1")
                                           .arg(r.value(QStringLiteral("message")).toString()));
                               if (w.isEmpty()) { then(); return; }
                               u->client->Request(
                                   static_cast<quint16>(Service::SetVars),
                                   QJsonObject{{QStringLiteral("vars"), w}},
                                   [this, then](const QJsonObject& rr) {
                                       if (!rr.value(QStringLiteral("ok")).toBool())
                                           log(QObject::tr("下发触发被拒：%1")
                                                   .arg(rr.value(QStringLiteral("message")).toString()));
                                       then();
                                   },
                                   8000);
                           },
                           8000);
        return;
    }
    u->client->Request(static_cast<quint16>(Service::SetVars),
                       QJsonObject{{QStringLiteral("vars"), w}},
                       [this, then](const QJsonObject& r) {
                           if (!r.value(QStringLiteral("ok")).toBool())
                               log(QObject::tr("下发输入被拒：%1")
                                       .arg(r.value(QStringLiteral("message")).toString()));
                           then();
                       },
                       8000);
}

// 等拍按"读 scanCount 到目标值"，不 sleep 猜：虚拟 PLC 一拍几毫秒到几百毫秒都可能，
// 取决于工程里挂了多少东西、机器被别的门压不压着。
void BasicInstrPanel::waitCyclesThen(QVector<int> idxs, int step)
{
    const int need = m_steps[step].cycles;
    const bool trigSweep = (step == m_sweepStep);
    u->client->Request(
        static_cast<quint16>(Service::GetVars),
        QJsonObject{{QStringLiteral("names"), QJsonArray{QStringLiteral("scanCount")}}},
        [this, idxs, need, trigSweep](const QJsonObject& r) {
            const QJsonObject vars = r.value(QStringLiteral("vars")).toObject();
            const long long base = static_cast<long long>(
                vars.value(QStringLiteral("scanCount")).toDouble(-1));
            if (base < 0) {
                log(QObject::tr("读不到 scanCount（工程不是本次夹具？）"));
                for (int i : idxs) { m_items[i].verdict = 2; ++m_failed; ++m_run; }
                refreshVerdicts();
                pump();
                return;
            }
            m_batch = idxs;
            // 等拍看的量分两种：
            //   · 普通批 —— 看 scanCount 走够拍数，程序已经跑过那几拍；
            //   · 库扫描批 —— SINGLE 任务一拍能跑两百毫秒，按拍数等会读到触发前的
            //     旧值，所以直接等凭证本身到位（swSweepCalls 被重新写满）。
            //   只推时间线（没有判定条目）时不等凭证，那一拍该干什么还干什么。
            // 轮询上限是"次数"，所以必须跟着 tick 间隔一起看：间隔从 5ms 改成 1ms
            // 之后同样次数的墙钟时间缩到 1/5，下面两个数按**时间预算**重算过，
            // 否则库扫描批的 30s 会变成 6s，大批量会假超时。
            if (trigSweep && !idxs.isEmpty()) {
                m_waitVar = QStringLiteral("swSweepCalls");
                m_targetValue = m_sweepCalls;
                m_tickLimit = 30000;     // 1ms/次 ≈ 30s：整批 200+ 条库调用一次跑完
            } else {
                m_waitVar = QStringLiteral("scanCount");
                // 与 basic_instr_host_test 对齐：该步就走 cycles 拍。多走一拍，
                // 定时器/计数器类判据就会读到下一步的状态上去。
                m_targetValue = base + need;
                m_tickLimit = 12000;     // 1ms/次 ≈ 12s：机器被别的门压着时一拍能到几百毫秒
            }
            m_tickBudget = 0;
            u->tick->start();
        },
        8000);
}

void BasicInstrPanel::onTick()
{
    if (!m_busy) { u->tick->stop(); return; }
    if (m_tickBusy) return;         // 5ms 一响：上一发还没回来就跳过，不堆请求
    m_tickBusy = true;
    ++m_tickBudget;
    // 等拍的每一次往返顺带把本批判据变量读回来：单扫描脉冲（pulse=1）只在窗口里
    // 亮几毫秒，末了读一次必然漏 —— 与 basic_instr_host_test 一样按"采到过就算"判。
    QJsonArray names{m_waitVar};
    QVector<int> pulseIdx;
    for (int idx : m_batch) {
        if (m_items[idx].pulse == 0 || m_saw.value(idx) != 0) continue;
        const QString& v = m_items[idx].var;
        if (!names.contains(v)) names.append(v);
        pulseIdx.push_back(idx);
    }
    u->client->Request(
        static_cast<quint16>(Service::GetVars),
        QJsonObject{{QStringLiteral("names"), names}},
        [this, pulseIdx](const QJsonObject& r) {
            m_tickBusy = false;
            const QJsonObject vars = r.value(QStringLiteral("vars")).toObject();
            const long long now = static_cast<long long>(
                vars.value(m_waitVar).toDouble(-1));
            for (auto it = vars.begin(); it != vars.end(); ++it)
                m_lastVals.insert(it.key(),
                                  static_cast<long long>(it.value().toDouble()));
            for (int idx : pulseIdx) {
                const Item& it = m_items[idx];
                if (!vars.contains(it.var)) continue;
                const long long v = static_cast<long long>(vars.value(it.var).toDouble());
                const bool hit = it.kind == QLatin1String("real")
                    ? (v != 0 || it.expect == 0) : (v == it.expect);
                if (hit) m_saw[idx] = 1;
            }
            if (now >= m_targetValue || m_tickBudget > m_tickLimit) {
                // 脉冲补采窗：单扫描脉冲只存活一拍，而一次 LA1 往返就接近一拍
                //（实测 3 拍窗口只能采到 2 个样本），窗口稍晚一点就整段错过。
                // 对**还没采到过**的脉冲条目再多看几拍；非脉冲条目不受影响 ——
                // 它们的判据是 readBack 按末值判，读数时机没有被这次延长改动。
                bool unseenPulse = false;
                if (m_waitVar == QLatin1String("scanCount")) {
                    for (int idx : m_batch)
                        if (m_items[idx].pulse != 0 && m_saw.value(idx) == 0) unseenPulse = true;
                }
                if (unseenPulse && now < m_targetValue + 6 && m_tickBudget <= m_tickLimit) {
                    // 继续采，不停止也不回读
                } else {
                    u->tick->stop();
                    if (m_tickBudget > m_tickLimit)
                        log(QObject::tr("等拍超时（%1=%2 目标=%3）")
                                .arg(m_waitVar).arg(now).arg(m_targetValue));
                    readBack(m_batch);
                }
            }
        },
        8000);
}

void BasicInstrPanel::readBack(QVector<int> idxs)
{
    if (idxs.isEmpty()) { AfterRead(); return; }   // 只推时间线，游标照样要前进
    // 一次触发会同时判定 200+ 条库指令，它们共用同一个判据变量：去重后一次读回，
    // 不然 GetVars 负载里全是重复名字。
    QJsonArray names;
    QVector<int> varOf;              // 每个条目 -> names 里的下标
    for (int idx : idxs) {
        const QString& v = m_items[idx].var;
        int at = -1;
        for (int k = 0; k < names.size(); ++k)
            if (names[k].toString() == v) { at = k; break; }
        if (at < 0) { names.append(v); at = static_cast<int>(names.size()) - 1; }
        varOf.push_back(at);
    }
    u->client->Request(
        static_cast<quint16>(Service::GetVars),
        QJsonObject{{QStringLiteral("names"), names}},
        [this, idxs, names, varOf](const QJsonObject& r) {
            const QJsonObject vars = r.value(QStringLiteral("vars")).toObject();
            for (int k = 0; k < idxs.size(); ++k) {
                Item& it = m_items[idxs[k]];
                const QString ask = names[varOf[k]].toString();
                ++m_run;
                if (!vars.contains(ask)) {
                    it.verdict = 2;
                    ++m_failed;
                    log(QObject::tr("%1 · %2：读不到 %3").arg(it.group, it.name, ask));
                    continue;
                }
                const long long got = static_cast<long long>(vars.value(ask).toDouble());
                m_lastVals.insert(ask, got);
                // real 类在 LA1 侧是整数视图（截断），这里只判"非 0 即已算出"，
                // 精确位型比对归 basic_instr_host_test 走 Modbus 保持寄存器
                const bool instant = it.kind == QLatin1String("real")
                    ? (got != 0 || it.expect == 0)
                    : (got == it.expect);
                const bool ok = instant || m_saw.value(idxs[k], 0) != 0;
                it.verdict = ok ? 1 : 2;
                ok ? ++m_passed : ++m_failed;
                if (!ok)
                    log(QObject::tr("%1 · %2：期望 %3 实得 %4（窗口采样 %5 次、采到过=%6、"
                                          "脉冲=%7、步=%8）—— %9")
                            .arg(it.group, it.name).arg(it.expect).arg(got)
                            .arg(m_tickBudget)
                            .arg(m_saw.value(idxs[k], 0) != 0 ? 1 : 0)
                            .arg(it.pulse)
                            .arg(m_batchStep)
                            .arg(it.note.left(48)));
                else if (!instant)
                    log(QObject::tr("%1 · %2：末值 %3，窗口里采到过期望 %4（脉冲量）")
                            .arg(it.group, it.name).arg(got).arg(it.expect));
            }
            refreshVerdicts();
            u->status->setText(statusText());
            AfterRead();
        },
        8000);
}

// 回读之后：推进时间线游标；跑过库扫描触发步就把 swTrig 撤掉，让下一次点按钮
// 仍是上升沿（SINGLE 是"一次触发一次激活"，不撤就不再触发）。
void BasicInstrPanel::AfterRead()
{
    const int doneStep = m_batchStep;
    if (doneStep >= 0) m_curStep = doneStep;
    m_batchStep = -1;
    publishSnapshot();          // 让梯形图/ST 跟着这一步的真值亮起来
    if (doneStep != m_sweepStep) { pump(); return; }
    u->client->Request(static_cast<quint16>(Service::SetVars),
                       QJsonObject{{QStringLiteral("vars"),
                                   QJsonObject{{QStringLiteral("swTrig"), false}}}},
                       [this](const QJsonObject&) { pump(); }, 8000);
}

void BasicInstrPanel::finishRun()
{
    setBusy(false);
    log(QObject::tr("%1 跑完：通过 %2 / 失败 %3 / 累计 %4")
            .arg(m_batchLabel.isEmpty() ? QObject::tr("单条") : m_batchLabel)
            .arg(m_passed).arg(m_failed).arg(m_run));
    refreshVerdicts();
}

void BasicInstrPanel::log(const QString& line) { u->logView->appendPlainText(line); }

// 全量快照：GetVars 不带 names 就是整张变量表。排版文本按清单里的判据形态给
// （coil 排 TRUE/FALSE），LD 芯片只吃数值、ST 芯片吃文本。
void BasicInstrPanel::publishSnapshot()
{
    if (m_client == nullptr || !m_client->IsConnected()) return;
    m_client->Request(static_cast<quint16>(Service::GetVars), QJsonObject{},
                      [this](const QJsonObject& r) {
                          const QJsonObject vars = r.value(QStringLiteral("vars")).toObject();
                          std::map<std::string, long long> numeric;
                          std::map<std::string, std::string> text;
                          for (auto it = vars.begin(); it != vars.end(); ++it) {
                              const long long v =
                                  static_cast<long long>(it.value().toDouble());
                              const QString key = it.key();
                              numeric[key.toStdString()] = v;
                              text[key.toStdString()] =
                                  m_kindOf.value(key) == QLatin1String("coil")
                                  ? (v != 0 ? "TRUE" : "FALSE")
                                  : std::to_string(v);
                              m_lastVals.insert(key, v);
                          }
                          if (!numeric.empty()) emit varsUpdated(numeric, text);
                      },
                      8000);
}
