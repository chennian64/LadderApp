#include "AlarmConfigDialog.h"

#include "AlarmTextListDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

using ladderapp::AlarmAckMethod;
using ladderapp::AlarmClassDef;
using ladderapp::AlarmConfig;
using ladderapp::AlarmDef;
using ladderapp::AlarmGroupDef;
using ladderapp::AlarmKind;
using ladderapp::AlarmStorageConfig;
using ladderapp::AlarmStorageLimit;
using ladderapp::AlarmTextList;
using ladderapp::AlarmTextListRow;

namespace {

enum Col {
    ColEnabled = 0,
    ColName,
    ColVar,
    ColKind,
    ColLimit,
    ColDeadband,
    ColDelay,
    ColClass,
    ColGroup,
    ColParent,
    ColDeactivation,
    ColMessage,
    ColLimitHigh,
    ColMinPending,
    ColLatchVars,
    ColCount,
};

// 类表：名称 / 优先级 / 归档 / 确认方式 / 单独确认 / 确认权限。
enum CCol {
    CColName = 0,
    CColPriority,
    CColArchiving,
    CColAck,
    CColAckSep,
    CColAckGroup,
    CColCount,
};

AlarmKind KindOf(int value)
{
    switch (value) {
        case 1: return AlarmKind::Above;
        case 2: return AlarmKind::Below;
        case 3: return AlarmKind::Change;
        case 4: return AlarmKind::InArea;
        case 5: return AlarmKind::OutOfArea;
        case 6: return AlarmKind::Event;
        default: return AlarmKind::Digital;
    }
}

void FillKindCombo(QComboBox* kind)
{
    kind->addItem(AlarmConfigDialog::tr("数字量（TRUE）"), int(AlarmKind::Digital));
    kind->addItem(AlarmConfigDialog::tr("模拟量上限（≥阈值）"), int(AlarmKind::Above));
    kind->addItem(AlarmConfigDialog::tr("模拟量下限（≤阈值）"), int(AlarmKind::Below));
    kind->addItem(AlarmConfigDialog::tr("变化（值改变）"), int(AlarmKind::Change));
    kind->addItem(AlarmConfigDialog::tr("区间内（阈值..上限）"), int(AlarmKind::InArea));
    kind->addItem(AlarmConfigDialog::tr("区间外（<阈值或>上限）"), int(AlarmKind::OutOfArea));
    kind->addItem(AlarmConfigDialog::tr("事件（上升沿）"), int(AlarmKind::Event));
}

void FillAckGroupCombo(QComboBox* box, const QString& selected)
{
    box->addItem(AlarmConfigDialog::tr("默认（写权限）"), QString());
    box->addItem(QStringLiteral("Guest"), QStringLiteral("Guest"));
    box->addItem(QStringLiteral("Operator"), QStringLiteral("Operator"));
    box->addItem(QStringLiteral("Developer"), QStringLiteral("Developer"));
    box->addItem(QStringLiteral("Administrator"), QStringLiteral("Administrator"));
    const int idx = box->findData(selected, Qt::MatchFixedString);
    box->setCurrentIndex(idx >= 0 ? idx : 0);
}

// 确认方式在对侧是枚举名（ACK/REP/REP_ACK/ACK_REP/ACK_REP_ACK），界面上就按原名显示，
// 释义走 tooltip —— 翻译这些标识符只会让工程文件与界面两个说法对不上。
const struct {
    AlarmAckMethod method;
    const char* text;
} kAckMethods[] = {
    {AlarmAckMethod::Ack, "ACK"},
    {AlarmAckMethod::Rep, "REP"},
    {AlarmAckMethod::RepAck, "REP_ACK"},
    {AlarmAckMethod::AckRep, "ACK_REP"},
    {AlarmAckMethod::AckRepAck, "ACK_REP_ACK"},
};

AlarmAckMethod AckOf(const QString& text, bool* ok = nullptr)
{
    for (const auto& e : kAckMethods) {
        if (text.compare(QLatin1String(e.text), Qt::CaseInsensitive) == 0) {
            if (ok) *ok = true;
            return e.method;
        }
    }
    if (ok) *ok = false;
    return AlarmAckMethod::Ack;
}

bool SameClassSet(const std::vector<AlarmClassDef>& a, const std::vector<AlarmClassDef>& b)
{
    if (a.size() != b.size()) return false;
    for (size_t i = 0; i < a.size(); ++i) {
        if (QString::fromStdString(a[i].name).compare(QString::fromStdString(b[i].name),
                                                      Qt::CaseInsensitive) != 0)
            return false;
        if (a[i].priority != b[i].priority || a[i].archiving != b[i].archiving ||
            a[i].ack != b[i].ack ||
            a[i].acknowledgeSeparately != b[i].acknowledgeSeparately ||
            QString::fromStdString(a[i].minAckGroup)
                    .compare(QString::fromStdString(b[i].minAckGroup), Qt::CaseInsensitive) != 0 ||
            !a[i].displayOptions.empty() || !b[i].displayOptions.empty() ||
            !a[i].notificationActions.empty() || !b[i].notificationActions.empty())
            return false;
    }
    return true;
}

// 删报警时把它的文本行一并从组列表里摘掉：对侧 TextListAdapter.RemoveId 就是这个
// 动作。改名不自动搬家（表里每敲一个字都触发写回，按差值猜新旧名会误删文本）。
void RemoveTextRows(AlarmTextList& list, const QStringList& names)
{
    if (names.isEmpty()) return;
    list.rows.erase(std::remove_if(list.rows.begin(), list.rows.end(),
                                   [&names](const AlarmTextListRow& r) {
                                       for (const QString& n : names) {
                                           if (QString::fromStdString(r.id).compare(
                                                   n, Qt::CaseInsensitive) == 0)
                                               return true;
                                       }
                                       return false;
                                   }),
                    list.rows.end());
}

}  // namespace

QString AlarmConfigDialog::ackText(AlarmAckMethod m) const
{
    switch (m) {
        case AlarmAckMethod::Rep:       return QStringLiteral("REP");
        case AlarmAckMethod::RepAck:    return QStringLiteral("REP_ACK");
        case AlarmAckMethod::AckRep:    return QStringLiteral("ACK_REP");
        case AlarmAckMethod::AckRepAck: return QStringLiteral("ACK_REP_ACK");
        case AlarmAckMethod::Ack:       break;
    }
    return QStringLiteral("ACK");
}

// 五种确认方式的释义逐条取自 AlarmManager 库自己的注释（"报警在哪些事件依次发生之后
// 才算不活动"），不是按字面猜的。
QString AlarmConfigDialog::ackHint(AlarmAckMethod m) const
{
    switch (m) {
        case AlarmAckMethod::Ack:
            return tr("确认后才收口；原因先消失不算，报警继续挂着等人确认");
        case AlarmAckMethod::Rep:
            return tr("原因消失即收口，不需要人确认");
        case AlarmAckMethod::RepAck:
            return tr("原因消失后仍挂在列表里，等人确认");
        case AlarmAckMethod::AckRep:
            return tr("先确认（转为已确认、仍活动），等原因消失收口");
        case AlarmAckMethod::AckRepAck:
            return tr("确认 → 原因消失 → 再确认，走完才算完");
    }
    return QString();
}

AlarmConfigDialog::AlarmConfigDialog(const ladderapp::ProjectDoc& doc, QWidget* parent,
                                     bool embedded)
    : QDialog(parent)
{
    if (!embedded) {
        setWindowTitle(tr("报警配置"));
        setMinimumSize(980, 620);
    }
    auto* main = new QVBoxLayout(this);

    auto* intro = new QLabel(
        tr("报警定义随工程保存、随下载进入设备；这张表只说\"什么条件算报警\"。"
           "谁现在报着、谁没确认、历史事件在设备管理器「报警」页看（在线）。"),
        this);
    intro->setWordWrap(true);
    intro->setObjectName(QStringLiteral("hintLabel"));
    main->addWidget(intro);

    // ---- 报警类 + 报警组（两张对象表并排）----
    auto* objects = new QHBoxLayout;
    auto* groupBox = new QGroupBox(tr("报警类（优先级 / 归档 / 确认方式）"), this);
    auto* gmain = new QVBoxLayout(groupBox);
    auto* gbar = new QHBoxLayout;
    auto* addClassBtn = new QPushButton(tr("添加类"), groupBox);
    auto* wizardClassBtn = new QPushButton(tr("从模板新建…"), groupBox);
    auto* delClassBtn = new QPushButton(tr("删除选中类"), groupBox);
    auto* dispOptBtn = new QPushButton(tr("显示样式…"), groupBox);
    auto* notifyActBtn = new QPushButton(tr("通知动作…"), groupBox);
    addClassBtn->setObjectName(QStringLiteral("alarmClassAdd"));
    wizardClassBtn->setObjectName(QStringLiteral("alarmClassWizard"));
    wizardClassBtn->setToolTip(tr("使用报警类模板向导创建新类（可从内置模板或已有报警类复制优先级、归档、确认方式、显示样式与通知动作）"));
    delClassBtn->setObjectName(QStringLiteral("alarmClassRemove"));
    dispOptBtn->setObjectName(QStringLiteral("alarmClassDisplayOpts"));
    notifyActBtn->setObjectName(QStringLiteral("alarmClassNotifyActions"));
    dispOptBtn->setToolTip(tr("配置选中报警类在各状态（active/acknowledged/waiting/normal）的前景色、背景色与字体样式"));
    notifyActBtn->setToolTip(tr("配置选中报警类在状态转换（raised/cleared/ack/autoack）时触发的变量写入或消息通知动作"));
    gbar->addWidget(addClassBtn);
    gbar->addWidget(wizardClassBtn);
    gbar->addWidget(delClassBtn);
    gbar->addWidget(dispOptBtn);
    gbar->addWidget(notifyActBtn);
    auto* gHint = new QLabel(
        tr("归档=该类的事件写进设备的报警历史（跨重启还在）；确认方式=这条报警要依次"
           "发生哪些事件才算收口。删掉一个类，引用它的报警会被拒绝写入。"),
        groupBox);
    gHint->setObjectName(QStringLiteral("hintLabel"));
    gHint->setWordWrap(true);
    gbar->addWidget(gHint, 1);
    gmain->addLayout(gbar);

    m_classTable = new QTableWidget(0, CColCount, groupBox);
    m_classTable->setObjectName(QStringLiteral("alarmClassTable"));
    m_classTable->setHorizontalHeaderLabels(
        {tr("名称"), tr("优先级 0..255"), tr("归档"), tr("确认方式"), tr("单独确认"),
         tr("确认权限")});
    m_classTable->verticalHeader()->setVisible(false);
    m_classTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_classTable->setAlternatingRowColors(true);
    m_classTable->horizontalHeader()->setSectionResizeMode(CColName, QHeaderView::Stretch);
    m_classTable->horizontalHeader()->setSectionResizeMode(CColAck, QHeaderView::Fixed);
    m_classTable->setColumnWidth(CColAck, 130);
    m_classTable->horizontalHeader()->setSectionResizeMode(CColPriority, QHeaderView::Fixed);
    m_classTable->setColumnWidth(CColPriority, 95);
    m_classTable->horizontalHeader()->setSectionResizeMode(CColArchiving, QHeaderView::Fixed);
    m_classTable->setColumnWidth(CColArchiving, 54);
    m_classTable->horizontalHeader()->setSectionResizeMode(CColAckSep, QHeaderView::Fixed);
    m_classTable->setColumnWidth(CColAckSep, 70);
    m_classTable->horizontalHeader()->setSectionResizeMode(CColAckGroup, QHeaderView::Fixed);
    m_classTable->setColumnWidth(CColAckGroup, 115);
    m_classTable->setMaximumHeight(150);
    gmain->addWidget(m_classTable);
    objects->addWidget(groupBox, 2);

    auto* grpBox = new QGroupBox(tr("报警组（按组过滤）"), this);
    grpBox->setMinimumWidth(360);   // 三列（名称/抑制/文本列表）在窄窗口下不挤成横向滚动
    auto* groupMain = new QVBoxLayout(grpBox);
    auto* groupBar = new QHBoxLayout;
    auto* addGroupBtn = new QPushButton(tr("添加组"), grpBox);
    auto* delGroupBtn = new QPushButton(tr("删除选中组"), grpBox);
    auto* textListBtn = new QPushButton(tr("文本列表…"), grpBox);
    addGroupBtn->setObjectName(QStringLiteral("alarmGroupAdd"));
    delGroupBtn->setObjectName(QStringLiteral("alarmGroupRemove"));
    textListBtn->setObjectName(QStringLiteral("alarmGroupTextList"));
    textListBtn->setToolTip(
        tr("编辑选中组的文本列表：消息按报警名索引，可加多种语言的译文。"));
    groupBar->addWidget(addGroupBtn);
    groupBar->addWidget(delGroupBtn);
    groupBar->addWidget(textListBtn);
    groupBar->addStretch(1);
    groupMain->addLayout(groupBar);
    m_groupTable = new QTableWidget(0, 4, grpBox);
    m_groupTable->setObjectName(QStringLiteral("alarmGroupTable"));
    m_groupTable->setHorizontalHeaderLabels(
        {tr("名称"), tr("抑制表达式"), tr("文本列表"), tr("存储")});
    m_groupTable->verticalHeader()->setVisible(false);
    m_groupTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_groupTable->setAlternatingRowColors(true);
    m_groupTable->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    m_groupTable->setColumnWidth(0, 160);
    m_groupTable->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_groupTable->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    m_groupTable->setColumnWidth(2, 130);
    m_groupTable->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Fixed);
    m_groupTable->setColumnWidth(3, 110);
    m_groupTable->setMaximumHeight(150);
    groupMain->addWidget(m_groupTable);

    // 共享对象选择：文本列表（内嵌 / 项目级对象）与存储（项目缺省 / 具名对象）。
    // 存储下拉同时也是"底部容量行在编辑谁"：选对象 = 编辑那个对象的档位。
    auto* refRow = new QHBoxLayout;
    refRow->addWidget(new QLabel(tr("文本列表："), grpBox));
    m_textListTarget = new QComboBox(grpBox);
    m_textListTarget->setObjectName(QStringLiteral("alarmGroupTextListTarget"));
    m_textListTarget->setMinimumWidth(150);
    refRow->addWidget(m_textListTarget);
    auto* newTextListBtn = new QPushButton(tr("新建共享…"), grpBox);
    newTextListBtn->setObjectName(QStringLiteral("alarmTextListNew"));
    refRow->addWidget(newTextListBtn);
    refRow->addSpacing(12);
    refRow->addWidget(new QLabel(tr("存储："), grpBox));
    m_storageTarget = new QComboBox(grpBox);
    m_storageTarget->setObjectName(QStringLiteral("alarmGroupStorageTarget"));
    m_storageTarget->setMinimumWidth(130);
    refRow->addWidget(m_storageTarget);
    auto* newStorageBtn = new QPushButton(tr("新建…"), grpBox);
    newStorageBtn->setObjectName(QStringLiteral("alarmStorageNew"));
    refRow->addWidget(newStorageBtn);
    refRow->addStretch(1);
    groupMain->addLayout(refRow);
    auto* groupHint = new QLabel(
        tr("报警行按名字引用组；留空 = 未分组。组名也是可视化元素（报警表/报警横幅）"
           "的过滤项，__All 表示所有组。抑制表达式为 TRUE 时组内报警不再触发"
           "（可写 IEC 标准函数，如 ABS/LIMIT），已活动的报警不受影响。文本列表随组"
           "保存、随工程下载。"),
        grpBox);
    groupHint->setObjectName(QStringLiteral("hintLabel"));
    groupHint->setWordWrap(true);
    groupMain->addWidget(groupHint);
    objects->addWidget(grpBox, 1);

    main->addLayout(objects);

    // ---- 报警存储容量（对侧是存储对象上的 FileLimit 三档）----
    auto* srow = new QHBoxLayout;
    srow->addWidget(new QLabel(tr("报警存储："), this));
    m_storageLimit = new QComboBox(this);
    m_storageLimit->setObjectName(QStringLiteral("alarmStorageLimit"));
    m_storageLimit->addItem(tr("按条数"), QStringLiteral("count"));
    m_storageLimit->addItem(tr("按大小"), QStringLiteral("size"));
    m_storageLimit->addItem(tr("不限制"), QStringLiteral("none"));
    m_storageLimit->setToolTip(
        tr("对侧同样是三档：无限制 / 按条数 / 按大小。按大小时条数 = 每 32 KB 一块、"
           "一块 364 条、扣 192 KB 固定开销，所以 512 KB ≈ 3640 条。"));
    srow->addWidget(m_storageLimit);
    m_storageCount = new QSpinBox(this);
    m_storageCount->setObjectName(QStringLiteral("alarmStorageCount"));
    m_storageCount->setRange(1, int(ladderapp::kAlarmStorageHardCap));
    m_storageCount->setSuffix(QStringLiteral(" ") + tr("条"));
    srow->addWidget(m_storageCount);
    m_storageSize = new QSpinBox(this);
    m_storageSize->setObjectName(QStringLiteral("alarmStorageSize"));
    m_storageSize->setRange(224, 1024 * 1024);
    m_storageSize->setSuffix(QStringLiteral(" KB"));
    srow->addWidget(m_storageSize);
    m_storagePath = new QLineEdit(this);
    m_storagePath->setObjectName(QStringLiteral("alarmStoragePath"));
    m_storagePath->setPlaceholderText(tr("落盘路径（空 = boot 目录）"));
    m_storagePath->setMinimumWidth(130);
    srow->addWidget(m_storagePath);
    m_storageSubdir = new QLineEdit(this);
    m_storageSubdir->setObjectName(QStringLiteral("alarmStorageSubdir"));
    m_storageSubdir->setPlaceholderText(tr("子目录（可选）"));
    m_storageSubdir->setMinimumWidth(90);
    srow->addWidget(m_storageSubdir);
    m_storageStopWhenFull = new QCheckBox(tr("满容量停止写入"), this);
    m_storageStopWhenFull->setObjectName(QStringLiteral("alarmStorageStopWhenFull"));
    m_storageStopWhenFull->setToolTip(
        tr("勾选后达到容量上限时停止记录新报警历史（保留已有记录，不环形覆盖）"));
    srow->addWidget(m_storageStopWhenFull);
    m_storageHint = new QLabel(this);
    m_storageHint->setObjectName(QStringLiteral("hintLabel"));
    srow->addWidget(m_storageHint, 1);
    main->addLayout(srow);

    connect(addClassBtn, &QPushButton::clicked, this, [this] { addClass(); });
    connect(wizardClassBtn, &QPushButton::clicked, this, [this] { addClassFromWizard(); });
    connect(delClassBtn, &QPushButton::clicked, this, [this] { removeClasses(); });
    connect(m_classTable, &QTableWidget::itemChanged, this, [this](QTableWidgetItem*) {
        if (!m_loading) collectAndEmit();
    });
    connect(addGroupBtn, &QPushButton::clicked, this, [this] { addGroup(); });
    connect(delGroupBtn, &QPushButton::clicked, this, [this] { removeGroups(); });
    connect(textListBtn, &QPushButton::clicked, this, [this] { editGroupTextList(); });
    connect(m_groupTable, &QTableWidget::itemChanged, this, [this](QTableWidgetItem*) {
        if (!m_loading) collectAndEmit();
    });
    connect(m_groupTable, &QTableWidget::itemSelectionChanged, this, [this] {
        if (!m_loading) refreshGroupObjectTargets();
    });
    connect(m_textListTarget, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (m_loading) return;
                const int r = m_groupTable->currentRow();
                if (r < 0 || r >= static_cast<int>(m_groupTextListNames.size())) return;
                m_groupTextListNames[std::size_t(r)] =
                    m_textListTarget->currentData().toString().trimmed().toStdString();
                refreshGroupTextListSummary();
                collectAndEmit();
            });
    connect(m_storageTarget, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (m_loading) return;
                const int r = m_groupTable->currentRow();
                if (r >= 0 && r < static_cast<int>(m_groupStorageNames.size()))
                    m_groupStorageNames[std::size_t(r)] =
                        m_storageTarget->currentData().toString().trimmed().toStdString();
                // 底部容量行跟着切到"这个组用的档位"上
                loadStorageWidgetsForTarget();
                collectAndEmit();
            });
    connect(newTextListBtn, &QPushButton::clicked, this, [this] { createTextListObject(); });
    connect(newStorageBtn, &QPushButton::clicked, this, [this] { createStorageObject(); });
    const auto onStorage = [this] {
        syncStorageWidgets();
        if (!m_loading) applyStorageWidgets();
    };
    connect(m_storageLimit, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [onStorage](int) { onStorage(); });
    connect(m_storageCount, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onStorage](int) { onStorage(); });
    connect(m_storageSize, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [onStorage](int) { onStorage(); });
    connect(m_storagePath, &QLineEdit::editingFinished, this,
            [onStorage]() { onStorage(); });
    connect(m_storageSubdir, &QLineEdit::editingFinished, this,
            [onStorage]() { onStorage(); });
    connect(m_storageStopWhenFull, &QCheckBox::toggled, this,
            [onStorage](bool) { onStorage(); });

    // ---- 报警 ----
    auto* bar = new QHBoxLayout;
    auto* addBtn = new QPushButton(tr("添加报警"), this);
    auto* delBtn = new QPushButton(tr("删除选中"), this);
    auto* exportCsvBtn = new QPushButton(tr("导出定义 CSV…"), this);
    auto* importCsvBtn = new QPushButton(tr("导入定义 CSV…"), this);
    addBtn->setObjectName(QStringLiteral("alarmAdd"));
    delBtn->setObjectName(QStringLiteral("alarmRemove"));
    exportCsvBtn->setObjectName(QStringLiteral("alarmExportDefsCsv"));
    importCsvBtn->setObjectName(QStringLiteral("alarmImportDefsCsv"));
    bar->addWidget(addBtn);
    bar->addWidget(delBtn);
    bar->addWidget(exportCsvBtn);
    bar->addWidget(importCsvBtn);
    m_hint = new QLabel(this);
    m_hint->setObjectName(QStringLiteral("hintLabel"));
    bar->addWidget(m_hint, 1);
    main->addLayout(bar);

    m_table = new QTableWidget(0, ColCount, this);
    m_table->setObjectName(QStringLiteral("alarmConfigTable"));
    m_table->setHorizontalHeaderLabels(
        {tr("启用"), tr("名称"), tr("监视变量"), tr("条件"), tr("阈值"), tr("回差"),
         tr("延时(ms)"), tr("报警类"), tr("报警组"), tr("上级报警"), tr("抑制表达式"),
         tr("消息"), tr("上限"), tr("最短待决(ms)"), tr("锁存变量")});
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    m_table->horizontalHeader()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColVar, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColDeactivation, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColMessage, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColKind, QHeaderView::Fixed);
    m_table->setColumnWidth(ColKind, 150);
    m_table->horizontalHeader()->setSectionResizeMode(ColClass, QHeaderView::Fixed);
    m_table->setColumnWidth(ColClass, 110);
    m_table->horizontalHeader()->setSectionResizeMode(ColEnabled, QHeaderView::Fixed);
    m_table->setColumnWidth(ColEnabled, 52);
    for (int c : {ColLimit, ColDeadband, ColDelay, ColGroup, ColParent, ColLimitHigh,
                  ColMinPending, ColLatchVars}) {
        m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        m_table->setColumnWidth(
            c, (c == ColGroup || c == ColParent || c == ColLatchVars) ? 120 : 82);
    }
    if (auto* h = m_table->horizontalHeaderItem(ColDeactivation))
        h->setToolTip(tr("IEC 布尔表达式；为 TRUE 时这条报警不再触发。已经活动的报警"
                         "不受影响，抑制也不会代替消因或确认。"));
    if (auto* h = m_table->horizontalHeaderItem(ColMessage))
        h->setToolTip(tr("组文本列表里没有这条报警的缺省文本时，显示这里的消息；"
                         "文本列表优先。"));
    main->addWidget(m_table, 1);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("hintLabel"));
    m_status->setWordWrap(true);
    main->addWidget(m_status);

    connect(addBtn, &QPushButton::clicked, this, [this] { addAlarm(); });
    connect(delBtn, &QPushButton::clicked, this, [this] { removeSelected(); });
    connect(exportCsvBtn, &QPushButton::clicked, this, [this] { exportAlarmDefsCsv(); });
    connect(importCsvBtn, &QPushButton::clicked, this, [this] { importAlarmDefsCsv(); });
    connect(dispOptBtn, &QPushButton::clicked, this, [this] { editClassDisplayOptions(); });
    connect(notifyActBtn, &QPushButton::clicked, this, [this] { editClassNotificationActions(); });
    connect(m_table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (!m_loading && it != nullptr && it->column() == ColName) {
            const QString prevName = it->data(Qt::UserRole + 10).toString();
            const QString nextName = it->text().trimmed();
            if (!prevName.isEmpty() && !nextName.isEmpty() &&
                prevName.compare(nextName, Qt::CaseInsensitive) != 0) {
                auto* grpBox = qobject_cast<QComboBox*>(m_table->cellWidget(it->row(), ColGroup));
                const std::string grpName =
                    grpBox ? grpBox->currentData().toString().trimmed().toStdString() : std::string();
                AlarmConfig tmp;
                for (int g = 0; g < m_groupTable->rowCount(); ++g) {
                    AlarmGroupDef gd;
                    gd.name = m_groupTable->item(g, 0) ? m_groupTable->item(g, 0)->text().trimmed().toStdString() : std::string();
                    if (g < static_cast<int>(m_groupTextLists.size())) gd.textList = m_groupTextLists[std::size_t(g)];
                    if (g < static_cast<int>(m_groupTextListNames.size())) gd.textListName = m_groupTextListNames[std::size_t(g)];
                    tmp.groups.push_back(std::move(gd));
                }
                tmp.textLists = m_textLists;
                if (ladderapp::SyncAlarmTextOnRenameOrMove(
                        tmp, prevName.toStdString(), nextName.toStdString(), grpName, grpName)) {
                    for (int g = 0; g < static_cast<int>(tmp.groups.size()) && g < static_cast<int>(m_groupTextLists.size()); ++g)
                        m_groupTextLists[std::size_t(g)] = std::move(tmp.groups[std::size_t(g)].textList);
                    m_textLists = std::move(tmp.textLists);
                    refreshGroupTextListSummary();
                }
            }
            const bool wasLoading = m_loading;
            m_loading = true;
            it->setData(Qt::UserRole + 10, nextName);
            m_loading = wasLoading;
            refreshParentComboBoxes();
        }
        if (!m_loading) collectAndEmit();
    });

    rebuild(doc);
}

void AlarmConfigDialog::Reload(const ladderapp::ProjectDoc& doc)
{
    rebuild(doc);
}

int AlarmConfigDialog::AlarmCount() const
{
    return m_table != nullptr ? m_table->rowCount() : 0;
}

int AlarmConfigDialog::ClassCount() const
{
    return m_classTable != nullptr ? m_classTable->rowCount() : 0;
}

int AlarmConfigDialog::GroupCount() const
{
    return m_groupTable != nullptr ? m_groupTable->rowCount() : 0;
}

void AlarmConfigDialog::fillGroupComboBox(QComboBox* box, const QString& selected) const
{
    if (box == nullptr) return;
    const QSignalBlocker blocker(box);
    box->clear();
    box->addItem(tr("（未分组）"), QString());   // 空 = 不属于任何组
    for (int r = 0; r < m_groupTable->rowCount(); ++r) {
        const QString name = m_groupTable->item(r, 0)
                                 ? m_groupTable->item(r, 0)->text().trimmed()
                                 : QString();
        if (name.isEmpty()) continue;
        box->addItem(name, name);
    }
    int idx = box->findData(selected, Qt::MatchFixedString);
    if (idx < 0 && !selected.isEmpty()) {
        // 引用不存在的组：照样列出，让这一行看起来是坏的（静默丢掉等于替用户改了组）
        box->addItem(selected, selected);
        idx = box->count() - 1;
    }
    if (idx >= 0) box->setCurrentIndex(idx);
}

void AlarmConfigDialog::rebuildGroupTable(const ladderapp::AlarmConfig& cfg)
{
    m_groupTextLists.clear();
    m_groupTextLists.reserve(cfg.groups.size());
    m_groupTextListNames.clear();
    m_groupStorageNames.clear();
    m_groupTable->setRowCount(static_cast<int>(cfg.groups.size()));
    for (int r = 0; r < static_cast<int>(cfg.groups.size()); ++r) {
        const AlarmGroupDef& g = cfg.groups[std::size_t(r)];
        m_groupTable->setItem(r, 0, new QTableWidgetItem(QString::fromStdString(g.name)));
        m_groupTable->setItem(r, 1,
                              new QTableWidgetItem(QString::fromStdString(g.deactivation)));
        m_groupTextLists.push_back(g.textList);
        m_groupTextListNames.push_back(g.textListName);
        m_groupStorageNames.push_back(g.storageName);
        // 摘要按"这个组实际用的表"来算：引用了共享对象就显示对象名，内嵌就看行数。
        const AlarmTextList* effective = ladderapp::EffectiveGroupTextList(cfg, g);
        QString summary = QStringLiteral("—");
        if (!g.textListName.empty()) {
            summary = tr("→ %1").arg(QString::fromStdString(g.textListName));
        } else if (effective != nullptr && !effective->IsDefault()) {
            summary = tr("%1 行 / %2 种语言")
                          .arg(effective->rows.size())
                          .arg(effective->languages.size() +
                               (effective->defaultLanguage.empty() ? 0 : 1));
        }
        auto* tl = new QTableWidgetItem(summary);
        tl->setFlags(tl->flags() & ~Qt::ItemIsEditable);
        tl->setToolTip(g.textListName.empty()
                           ? tr("点「文本列表…」编辑该组的消息译文")
                           : tr("引用共享对象「%1」：改一次，引用它的组都跟着变")
                                 .arg(QString::fromStdString(g.textListName)));
        m_groupTable->setItem(r, 2, tl);
        auto* st = new QTableWidgetItem(g.storageName.empty()
                                            ? tr("缺省")
                                            : QString::fromStdString(g.storageName));
        st->setFlags(st->flags() & ~Qt::ItemIsEditable);
        st->setToolTip(tr("组的历史落在哪个存储对象上；缺省 = 项目的报警存储档位"));
        m_groupTable->setItem(r, 3, st);
    }
}

void AlarmConfigDialog::fillClassComboBox(QComboBox* box, const QString& selected) const
{
    if (box == nullptr) return;
    const QSignalBlocker blocker(box);
    box->clear();
    for (int r = 0; r < m_classTable->rowCount(); ++r) {
        const QString name = m_classTable->item(r, CColName)
                                 ? m_classTable->item(r, CColName)->text().trimmed()
                                 : QString();
        if (name.isEmpty()) continue;
        box->addItem(name, name);
    }
    int idx = box->findData(selected, Qt::MatchFixedString);
    if (idx < 0 && !selected.isEmpty()) {
        // 引用已经指向一个不在表里的类：照样列出来，让用户看见这行是坏的（静默丢掉
        // 会得到"改了个类名，所有报警都跑到第一档去了"）。
        box->addItem(selected, selected);
        idx = box->count() - 1;
    }
    if (idx >= 0) box->setCurrentIndex(idx);
}

void AlarmConfigDialog::fillParentComboBox(QComboBox* box, int row,
                                           const QString& selected) const
{
    if (box == nullptr) return;
    const QSignalBlocker blocker(box);
    box->clear();
    box->addItem(tr("（无）"), QString());
    for (int r = 0; r < m_table->rowCount(); ++r) {
        if (r == row) continue;      // 不能把自己设为上级（校验也拒这条）
        const QString n = m_table->item(r, ColName)
                              ? m_table->item(r, ColName)->text().trimmed()
                              : QString();
        if (n.isEmpty()) continue;
        box->addItem(n, n);
    }
    int idx = box->findData(selected, Qt::MatchFixedString);
    if (idx < 0 && !selected.isEmpty()) {
        box->addItem(selected, selected);
        idx = box->count() - 1;
    }
    if (idx >= 0) box->setCurrentIndex(idx);
}

void AlarmConfigDialog::refreshParentComboBoxes()
{
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto* box = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColParent));
        if (box != nullptr) fillParentComboBox(box, r, box->currentData().toString());
    }
}

void AlarmConfigDialog::rebuildClassTable(const ladderapp::AlarmConfig& cfg)
{
    const auto& classes = ladderapp::EffectiveAlarmClasses(cfg);
    m_classExtras.clear();
    m_classExtras.reserve(classes.size());
    m_classTable->setRowCount(static_cast<int>(classes.size()));
    for (int r = 0; r < static_cast<int>(classes.size()); ++r) {
        const AlarmClassDef& c = classes[std::size_t(r)];
        m_classExtras.push_back(ClassExtra{c.displayOptions, c.notificationActions});
        m_classTable->setItem(r, CColName,
                              new QTableWidgetItem(QString::fromStdString(c.name)));
        m_classTable->setItem(r, CColPriority,
                              new QTableWidgetItem(QString::number(c.priority)));
        auto* arch = new QTableWidgetItem;
        arch->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        arch->setCheckState(c.archiving ? Qt::Checked : Qt::Unchecked);
        arch->setToolTip(tr("勾了：这一类的事件写进设备的报警历史文件"));
        m_classTable->setItem(r, CColArchiving, arch);

        auto* ack = new QComboBox(m_classTable);
        for (const auto& e : kAckMethods) {
            ack->addItem(QString::fromLatin1(e.text), QString::fromLatin1(e.text));
            ack->setItemData(ack->count() - 1, ackHint(e.method), Qt::ToolTipRole);
        }
        ack->setCurrentIndex(ack->findData(ackText(c.ack)));
        ack->setToolTip(ackHint(c.ack));
        m_classTable->setCellWidget(r, CColAck, ack);
        connect(ack, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, ack](int) {
                    if (ack != nullptr) ack->setToolTip(ackHint(AckOf(ack->currentText())));
                    if (!m_loading) collectAndEmit();
                });

        auto* sep = new QTableWidgetItem;
        sep->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        sep->setCheckState(c.acknowledgeSeparately ? Qt::Checked : Qt::Unchecked);
        sep->setToolTip(tr("勾了：「全部确认」跳过此类，必须按名称逐条确认"));
        m_classTable->setItem(r, CColAckSep, sep);

        auto* grp = new QComboBox(m_classTable);
        FillAckGroupCombo(grp, QString::fromStdString(c.minAckGroup));
        m_classTable->setCellWidget(r, CColAckGroup, grp);
        connect(grp, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) {
                    if (!m_loading) collectAndEmit();
                });
    }
}

void AlarmConfigDialog::refreshGroupObjectTargets()
{
    const int r = m_groupTable->currentRow();
    const std::string tlRef =
        (r >= 0 && r < static_cast<int>(m_groupTextListNames.size()))
            ? m_groupTextListNames[std::size_t(r)]
            : std::string();
    const std::string stRef =
        (r >= 0 && r < static_cast<int>(m_groupStorageNames.size()))
            ? m_groupStorageNames[std::size_t(r)]
            : std::string();
    {
        const QSignalBlocker blocker(m_textListTarget);
        m_textListTarget->clear();
        m_textListTarget->addItem(tr("（内嵌）"), QString());
        for (const auto& o : m_textLists)
            m_textListTarget->addItem(QString::fromStdString(o.name),
                                      QString::fromStdString(o.name));
        int idx = m_textListTarget->findData(QString::fromStdString(tlRef));
        if (idx < 0 && !tlRef.empty()) {
            // 引用悬空也照样列出来：让这一行看起来是坏的，而不是悄悄改回内嵌
            m_textListTarget->addItem(QString::fromStdString(tlRef),
                                      QString::fromStdString(tlRef));
            idx = m_textListTarget->count() - 1;
        }
        m_textListTarget->setCurrentIndex(idx >= 0 ? idx : 0);
        m_textListTarget->setEnabled(r >= 0);
    }
    {
        const QSignalBlocker blocker(m_storageTarget);
        m_storageTarget->clear();
        m_storageTarget->addItem(tr("缺省（项目存储）"), QString());
        for (const auto& o : m_storages)
            m_storageTarget->addItem(QString::fromStdString(o.name),
                                     QString::fromStdString(o.name));
        int idx = m_storageTarget->findData(QString::fromStdString(stRef));
        if (idx < 0 && !stRef.empty()) {
            m_storageTarget->addItem(QString::fromStdString(stRef),
                                     QString::fromStdString(stRef));
            idx = m_storageTarget->count() - 1;
        }
        m_storageTarget->setCurrentIndex(idx >= 0 ? idx : 0);
        m_storageTarget->setEnabled(r >= 0);
    }
    loadStorageWidgetsForTarget();
}

void AlarmConfigDialog::loadStorageWidgetsForTarget()
{
    const QString name = m_storageTarget->currentData().toString();
    ladderapp::AlarmStorageConfig cfg = m_defaultStorage;
    for (const auto& o : m_storages) {
        if (QString::fromStdString(o.name).compare(name, Qt::CaseInsensitive) == 0) {
            cfg = o.config;
            break;
        }
    }
    const bool wasLoading = m_loading;
    m_loading = true;   // 装载控件不该被当成"用户改了档位"
    const int idx = m_storageLimit->findData(
        QString::fromLatin1(ladderapp::AlarmStorageLimitName(cfg.limit)));
    if (idx >= 0) m_storageLimit->setCurrentIndex(idx);
    m_storageCount->setValue(cfg.count > 0 ? int(cfg.count) : 500);
    m_storageSize->setValue(cfg.sizeKb > 0 ? int(cfg.sizeKb) : 512);
    if (m_storagePath != nullptr) m_storagePath->setText(QString::fromStdString(cfg.path));
    if (m_storageSubdir != nullptr)
        m_storageSubdir->setText(QString::fromStdString(cfg.subdirectory));
    if (m_storageStopWhenFull != nullptr)
        m_storageStopWhenFull->setChecked(cfg.stopWhenFull);
    m_loading = wasLoading;
    syncStorageWidgets();
}

void AlarmConfigDialog::applyStorageWidgets()
{
    const QString mode = m_storageLimit->currentData().toString();
    ladderapp::AlarmStorageConfig s;
    s.limit = mode == QLatin1String("none")   ? ladderapp::AlarmStorageLimit::None
              : mode == QLatin1String("size") ? ladderapp::AlarmStorageLimit::Size
                                              : ladderapp::AlarmStorageLimit::Count;
    s.count = static_cast<unsigned long long>(m_storageCount->value());
    s.sizeKb = static_cast<unsigned long long>(m_storageSize->value());
    if (m_storagePath != nullptr) s.path = m_storagePath->text().trimmed().toStdString();
    if (m_storageSubdir != nullptr)
        s.subdirectory = m_storageSubdir->text().trimmed().toStdString();
    if (m_storageStopWhenFull != nullptr)
        s.stopWhenFull = m_storageStopWhenFull->isChecked();
    const QString name = m_storageTarget->currentData().toString();
    if (name.isEmpty()) {
        m_defaultStorage = s;
    } else {
        for (auto& o : m_storages) {
            if (QString::fromStdString(o.name).compare(name, Qt::CaseInsensitive) == 0) {
                o.config = s;
                break;
            }
        }
    }
    collectAndEmit();
}

void AlarmConfigDialog::createTextListObject()
{
    bool ok = false;
    const QString name = QInputDialog::getText(
                             this, tr("新建文本列表对象"),
                             tr("对象名（字母 / 数字 / 下划线）："), QLineEdit::Normal,
                             QString(), &ok)
                             .trimmed();
    if (!ok || name.isEmpty()) return;
    for (const auto& o : m_textLists) {
        if (QString::fromStdString(o.name).compare(name, Qt::CaseInsensitive) == 0) {
            setStatus(tr("文本列表「%1」已经存在").arg(name), true);
            return;
        }
    }
    ladderapp::AlarmTextListObject obj;
    obj.name = name.toStdString();
    m_textLists.push_back(std::move(obj));
    const int r = m_groupTable->currentRow();
    if (r >= 0 && r < static_cast<int>(m_groupTextListNames.size())) {
        m_groupTextListNames[std::size_t(r)] = name.toStdString();
        m_groupTextLists[std::size_t(r)] = ladderapp::AlarmTextList();
    }
    refreshGroupObjectTargets();
    refreshGroupTextListSummary();
    collectAndEmit();
}

void AlarmConfigDialog::createStorageObject()
{
    bool ok = false;
    const QString name = QInputDialog::getText(
                             this, tr("新建报警存储对象"),
                             tr("对象名（字母 / 数字 / 下划线）："), QLineEdit::Normal,
                             QString(), &ok)
                             .trimmed();
    if (!ok || name.isEmpty()) return;
    for (const auto& o : m_storages) {
        if (QString::fromStdString(o.name).compare(name, Qt::CaseInsensitive) == 0) {
            setStatus(tr("报警存储「%1」已经存在").arg(name), true);
            return;
        }
    }
    ladderapp::AlarmStorageObject obj;
    obj.name = name.toStdString();
    obj.config = m_defaultStorage;    // 从项目缺省档起步，再在底部行里改
    m_storages.push_back(std::move(obj));
    const int r = m_groupTable->currentRow();
    if (r >= 0 && r < static_cast<int>(m_groupStorageNames.size())) {
        m_groupStorageNames[std::size_t(r)] = name.toStdString();
        if (auto* item = m_groupTable->item(r, 3)) {
            const QSignalBlocker blocker(m_groupTable);
            item->setText(name);
        }
    }
    refreshGroupObjectTargets();
    collectAndEmit();
}

void AlarmConfigDialog::syncStorageWidgets()
{
    const QString mode = m_storageLimit->currentData().toString();
    m_storageCount->setEnabled(mode == QLatin1String("count"));
    m_storageSize->setEnabled(mode == QLatin1String("size"));
    ladderapp::AlarmStorageConfig s;
    s.limit = mode == QLatin1String("none")   ? ladderapp::AlarmStorageLimit::None
             : mode == QLatin1String("size")  ? ladderapp::AlarmStorageLimit::Size
                                              : ladderapp::AlarmStorageLimit::Count;
    s.count = static_cast<unsigned long long>(m_storageCount->value());
    s.sizeKb = static_cast<unsigned long long>(m_storageSize->value());
    const std::size_t records =
        ladderapp::AlarmStorageRecords(s, ladderapp::kAlarmStorageHardCap);
    if (s.limit == ladderapp::AlarmStorageLimit::Size) {
        // 把对侧那条换算显式说出来：用户填 KB，实际生效的是条数
        m_storageHint->setText(tr("设备侧保留最近 %1 条（由 %2 KB 按每 32 KB≈364 条换算，"
                                  "扣 192 KB 固定开销）")
                                   .arg(records)
                                   .arg(s.sizeKb));
    } else if (s.limit == ladderapp::AlarmStorageLimit::None) {
        m_storageHint->setText(tr("不限制：设备侧仍按 %1 条的内存硬顶收")
                                   .arg(records));
    } else {
        m_storageHint->setText(tr("设备侧保留最近 %1 条历史").arg(records));
    }
}

void AlarmConfigDialog::rebuild(const ladderapp::ProjectDoc& doc)
{
    m_loading = true;
    m_candidates.clear();
    for (const auto& [name, type] : ladderapp::VisibleVarDecls(doc)) {
        Q_UNUSED(type);
        const QString n = QString::fromStdString(name);
        if (!m_candidates.contains(n)) m_candidates << n;
    }
    m_hint->setText(tr("可绑定的变量 %1 个（全局变量 / POU 声明 / IO 位 / 轴状态）")
                        .arg(m_candidates.size()));

    m_textLists = doc.alarms.textLists;
    m_storages = doc.alarms.storages;
    m_defaultStorage = doc.alarms.storage;
    rebuildClassTable(doc.alarms);
    rebuildGroupTable(doc.alarms);
    {
        const auto& s = m_defaultStorage;
        const int idx = m_storageLimit->findData(
            QString::fromLatin1(ladderapp::AlarmStorageLimitName(s.limit)));
        if (idx >= 0) m_storageLimit->setCurrentIndex(idx);
        m_storageCount->setValue(s.count > 0 ? int(s.count) : 500);
        m_storageSize->setValue(s.sizeKb > 0 ? int(s.sizeKb) : 512);
        syncStorageWidgets();
    }
    refreshGroupObjectTargets();

    // 展平成一张可编辑的表：未分组的行在前，然后按组顺序。归属这一列因此只是"改归属"
    // 的编辑器，写回时再按它分派回各组（组是容器，见 ProjectDoc.hpp 的 AlarmGroupDef）。
    std::vector<std::pair<AlarmDef, QString>> rows;
    for (const auto& a : doc.alarms.ungrouped) rows.push_back({a, QString()});
    for (const auto& g : doc.alarms.groups)
        for (const auto& a : g.alarms)
            rows.push_back({a, QString::fromStdString(g.name)});

    m_table->setRowCount(static_cast<int>(rows.size()));
    for (int r = 0; r < static_cast<int>(rows.size()); ++r) {
        const AlarmDef& a = rows[static_cast<size_t>(r)].first;
        auto* en = new QTableWidgetItem;
        en->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        en->setCheckState(a.enabled ? Qt::Checked : Qt::Unchecked);
        m_table->setItem(r, ColEnabled, en);
        auto* nameIt = new QTableWidgetItem(QString::fromStdString(a.name));
        nameIt->setData(Qt::UserRole + 10, QString::fromStdString(a.name));
        m_table->setItem(r, ColName, nameIt);
        m_table->setItem(r, ColVar, new QTableWidgetItem(QString::fromStdString(a.var)));

        auto* kind = new QComboBox(m_table);
        FillKindCombo(kind);
        const int kidx = kind->findData(int(a.kind));
        kind->setCurrentIndex(kidx >= 0 ? kidx : 0);
        m_table->setCellWidget(r, ColKind, kind);
        connect(kind, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) {
                    if (!m_loading) collectAndEmit();
                });

        m_table->setItem(r, ColLimit, new QTableWidgetItem(QString::number(a.limit)));
        m_table->setItem(r, ColDeadband,
                         new QTableWidgetItem(QString::number(a.deadband)));
        m_table->setItem(r, ColDelay, new QTableWidgetItem(QString::number(a.delayMs)));

        auto* cls = new QComboBox(m_table);
        fillClassComboBox(cls, QString::fromStdString(a.className));
        m_table->setCellWidget(r, ColClass, cls);
        connect(cls, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) {
                    if (!m_loading) collectAndEmit();
                });

        auto* grp = new QComboBox(m_table);
        fillGroupComboBox(grp, rows[static_cast<size_t>(r)].second);
        grp->setProperty("prevGroup", rows[static_cast<size_t>(r)].second);
        m_table->setCellWidget(r, ColGroup, grp);
        connect(grp, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this, grp](int) {
                    if (m_loading) return;
                    const QString oldGrp = grp->property("prevGroup").toString();
                    const QString newGrp = grp->currentData().toString().trimmed();
                    grp->setProperty("prevGroup", newGrp);
                    if (oldGrp.compare(newGrp, Qt::CaseInsensitive) != 0) {
                        int rowIdx = -1;
                        for (int rr = 0; rr < m_table->rowCount(); ++rr) {
                            if (m_table->cellWidget(rr, ColGroup) == grp) { rowIdx = rr; break; }
                        }
                        if (rowIdx >= 0 && m_table->item(rowIdx, ColName) != nullptr) {
                            const std::string alarmName =
                                m_table->item(rowIdx, ColName)->text().trimmed().toStdString();
                            AlarmConfig tmp;
                            for (int g = 0; g < m_groupTable->rowCount(); ++g) {
                                AlarmGroupDef gd;
                                gd.name = m_groupTable->item(g, 0) ? m_groupTable->item(g, 0)->text().trimmed().toStdString() : std::string();
                                if (g < static_cast<int>(m_groupTextLists.size())) gd.textList = m_groupTextLists[std::size_t(g)];
                                if (g < static_cast<int>(m_groupTextListNames.size())) gd.textListName = m_groupTextListNames[std::size_t(g)];
                                tmp.groups.push_back(std::move(gd));
                            }
                            tmp.textLists = m_textLists;
                            if (ladderapp::SyncAlarmTextOnRenameOrMove(
                                    tmp, alarmName, alarmName, oldGrp.toStdString(), newGrp.toStdString())) {
                                for (int g = 0; g < static_cast<int>(tmp.groups.size()) && g < static_cast<int>(m_groupTextLists.size()); ++g)
                                    m_groupTextLists[std::size_t(g)] = std::move(tmp.groups[std::size_t(g)].textList);
                                m_textLists = std::move(tmp.textLists);
                                refreshGroupTextListSummary();
                            }
                        }
                    }
                    collectAndEmit();
                });
        auto* par = new QComboBox(m_table);
        fillParentComboBox(par, r, QString::fromStdString(a.higherPrioName));
        m_table->setCellWidget(r, ColParent, par);
        connect(par, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                [this](int) {
                    if (!m_loading) collectAndEmit();
                });
        m_table->setItem(
            r, ColDeactivation,
            new QTableWidgetItem(QString::fromStdString(a.deactivation)));
        m_table->setItem(r, ColMessage,
                         new QTableWidgetItem(QString::fromStdString(a.message)));
        m_table->setItem(r, ColLimitHigh,
                         new QTableWidgetItem(QString::number(a.limitHigh)));
        m_table->setItem(r, ColMinPending,
                         new QTableWidgetItem(QString::number(a.minPendingTimeMs)));
        QStringList lvs;
        for (const auto& lv : a.latchVars) lvs << QString::fromStdString(lv);
        m_table->setItem(r, ColLatchVars,
                         new QTableWidgetItem(lvs.join(QStringLiteral(", "))));
    }
    refreshParentComboBoxes();   // 全表建完才能按"除自己以外的名字"填下拉
    m_loading = false;

    if (rows.empty()) {
        setStatus(tr("还没有报警。点「添加报警」新建一条；填好变量后立即写入工程。"), false);
    } else {
        setStatus(tr("%1 条报警 / %2 个类 / %3 个组（修改即写入工程）")
                      .arg(rows.size())
                      .arg(ClassCount())
                      .arg(GroupCount()),
                  false);
    }
}

void AlarmConfigDialog::collectAndEmit()
{
    AlarmConfig cfg;
    for (int r = 0; r < m_classTable->rowCount(); ++r) {
        AlarmClassDef c;
        if (auto* it = m_classTable->item(r, CColName))
            c.name = it->text().trimmed().toStdString();
        const QString prio = m_classTable->item(r, CColPriority)
                                 ? m_classTable->item(r, CColPriority)->text().trimmed()
                                 : QString();
        bool ok = false;
        c.priority = prio.isEmpty() ? 100 : prio.toInt(&ok);
        if (!prio.isEmpty() && !ok) {
            setStatus(tr("第 %1 个类的优先级不是整数").arg(r + 1), true);
            return;
        }
        if (auto* it = m_classTable->item(r, CColArchiving))
            c.archiving = it->checkState() == Qt::Checked;
        if (auto* ack = qobject_cast<QComboBox*>(m_classTable->cellWidget(r, CColAck)))
            c.ack = AckOf(ack->currentText());
        if (auto* sep = m_classTable->item(r, CColAckSep))
            c.acknowledgeSeparately = sep->checkState() == Qt::Checked;
        if (auto* grp = qobject_cast<QComboBox*>(m_classTable->cellWidget(r, CColAckGroup)))
            c.minAckGroup = grp->currentData().toString().trimmed().toStdString();
        if (r >= 0 && r < static_cast<int>(m_classExtras.size())) {
            c.displayOptions = m_classExtras[std::size_t(r)].displayOptions;
            c.notificationActions = m_classExtras[std::size_t(r)].notificationActions;
        }
        cfg.classes.push_back(std::move(c));
    }
    // 表内容与内建三档一致时不落类表：那是"没有改过"，写进文件只会让每个工程都带上
    // 一份可推导的数据（读侧空表 = 用内建档）。
    if (SameClassSet(cfg.classes, ladderapp::DefaultAlarmClasses())) cfg.classes.clear();

    for (int r = 0; r < m_groupTable->rowCount(); ++r) {
        AlarmGroupDef g;
        if (auto* it = m_groupTable->item(r, 0))
            g.name = it->text().trimmed().toStdString();
        if (auto* it = m_groupTable->item(r, 1))
            g.deactivation = it->text().trimmed().toStdString();
        const std::string ref =
            r < static_cast<int>(m_groupTextListNames.size())
                ? m_groupTextListNames[std::size_t(r)]
                : std::string();
        g.textListName = ref;
        // 引用共享对象时组内嵌表必须为空（装载期会拒绝两者并存）
        if (ref.empty() && r < static_cast<int>(m_groupTextLists.size()))
            g.textList = m_groupTextLists[std::size_t(r)];
        if (r < static_cast<int>(m_groupStorageNames.size()))
            g.storageName = m_groupStorageNames[std::size_t(r)];
        cfg.groups.push_back(std::move(g));
    }

    cfg.storage = m_defaultStorage;
    cfg.textLists = m_textLists;
    cfg.storages = m_storages;

    for (int r = 0; r < m_table->rowCount(); ++r) {
        AlarmDef a;
        if (auto* it = m_table->item(r, ColEnabled))
            a.enabled = it->checkState() == Qt::Checked;
        if (auto* it = m_table->item(r, ColName))
            a.name = it->text().trimmed().toStdString();
        if (auto* it = m_table->item(r, ColVar))
            a.var = it->text().trimmed().toStdString();
        if (auto* kind = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColKind)))
            a.kind = KindOf(kind->currentData().toInt());
        if (auto* cls = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColClass)))
            a.className = cls->currentData().toString().trimmed().toStdString();

        auto readDouble = [this, r](int col, double* out) {
            const QString t = m_table->item(r, col) ? m_table->item(r, col)->text().trimmed()
                                                    : QString();
            if (t.isEmpty()) { *out = 0.0; return true; }
            bool ok = false;
            const double v = QLocale::c().toDouble(t, &ok);
            if (ok) *out = v;
            return ok;
        };
        if (!readDouble(ColLimit, &a.limit)) {
            setStatus(tr("第 %1 行的阈值不是数字").arg(r + 1), true);
            return;
        }
        if (!readDouble(ColDeadband, &a.deadband)) {
            setStatus(tr("第 %1 行的回差不是数字").arg(r + 1), true);
            return;
        }
        bool ok = false;
        const int delay = m_table->item(r, ColDelay)
                              ? m_table->item(r, ColDelay)->text().trimmed().toInt(&ok)
                              : 0;
        if (m_table->item(r, ColDelay) &&
            !m_table->item(r, ColDelay)->text().trimmed().isEmpty() && !ok) {
            setStatus(tr("第 %1 行的延时不是整数").arg(r + 1), true);
            return;
        }
        a.delayMs = delay;
        QString grpName;
        if (auto* grp = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColGroup)))
            grpName = grp->currentData().toString().trimmed();
        if (auto* par = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColParent)))
            a.higherPrioName = par->currentData().toString().trimmed().toStdString();
        if (auto* it = m_table->item(r, ColDeactivation))
            a.deactivation = it->text().trimmed().toStdString();
        if (auto* it = m_table->item(r, ColMessage))
            a.message = it->text().trimmed().toStdString();
        if (!readDouble(ColLimitHigh, &a.limitHigh)) {
            setStatus(tr("第 %1 行的上限不是数字").arg(r + 1), true);
            return;
        }
        bool okMin = false;
        const int minPend = m_table->item(r, ColMinPending)
                                ? m_table->item(r, ColMinPending)->text().trimmed().toInt(&okMin)
                                : 0;
        if (m_table->item(r, ColMinPending) &&
            !m_table->item(r, ColMinPending)->text().trimmed().isEmpty() && !okMin) {
            setStatus(tr("第 %1 行的最短待决时间不是整数").arg(r + 1), true);
            return;
        }
        a.minPendingTimeMs = minPend;
        if (auto* it = m_table->item(r, ColLatchVars)) {
            const QStringList parts =
                it->text().split(QLatin1Char(','), Qt::SkipEmptyParts);
            for (const QString& p : parts) {
                const QString trimmed = p.trimmed();
                if (!trimmed.isEmpty()) a.latchVars.push_back(trimmed.toStdString());
            }
        }
        // 归属在这里落地：容器结构里"行在哪个组"就是它的归属，所以按这一列分派。
        if (grpName.isEmpty()) {
            cfg.ungrouped.push_back(std::move(a));
            continue;
        }
        bool placed = false;
        for (auto& g : cfg.groups) {
            if (QString::fromStdString(g.name).compare(grpName, Qt::CaseInsensitive) != 0)
                continue;
            g.alarms.push_back(std::move(a));
            placed = true;
            break;
        }
        if (!placed) {
            // 只可能来自手工改过的工程（下拉里留着那个不存在的组名）：静默塞进
            // "未分组"等于替用户改了归属，宁可不写。
            setStatus(tr("未写入：第 %1 行的报警组「%2」不在组表里")
                          .arg(r + 1)
                          .arg(grpName),
                      true);
            return;
        }
    }

    std::string why;
    if (!ladderapp::ValidateAlarms(cfg, why)) {
        // Not applied: the last valid table stays in the project. Saving a
        // half-filled row would make the project unloadable (load validates too).
        setStatus(tr("未写入：%1").arg(QString::fromStdString(why)), true);
        return;
    }
    setStatus(tr("已写入工程（%1 条报警 / %2 个类 / %3 个组）")
                  .arg(cfg.AlarmCount())
                  .arg(ladderapp::EffectiveAlarmClasses(cfg).size())
                  .arg(cfg.groups.size()),
              false);
    emit alarmsChanged(cfg);
}

void AlarmConfigDialog::addClass()
{
    m_loading = true;
    const int r = m_classTable->rowCount();
    m_classTable->insertRow(r);
    QString name;
    for (int i = 1;; ++i) {
        name = QStringLiteral("Class%1").arg(i);
        bool taken = false;
        for (int k = 0; k < m_classTable->rowCount(); ++k) {
            if (k == r) continue;
            if (m_classTable->item(k, CColName) &&
                m_classTable->item(k, CColName)->text().compare(name, Qt::CaseInsensitive) ==
                    0) {
                taken = true;
                break;
            }
        }
        if (!taken) break;
    }
    m_classTable->setItem(r, CColName, new QTableWidgetItem(name));
    m_classTable->setItem(r, CColPriority, new QTableWidgetItem(QStringLiteral("100")));
    auto* arch = new QTableWidgetItem;
    arch->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    arch->setCheckState(Qt::Checked);
    arch->setToolTip(tr("勾了：这一类的事件写进设备的报警历史文件"));
    m_classTable->setItem(r, CColArchiving, arch);
    auto* ack = new QComboBox(m_classTable);
    for (const auto& e : kAckMethods) {
        ack->addItem(QString::fromLatin1(e.text), QString::fromLatin1(e.text));
        ack->setItemData(ack->count() - 1, ackHint(e.method), Qt::ToolTipRole);
    }
    ack->setCurrentIndex(0);
    ack->setToolTip(ackHint(AlarmAckMethod::Ack));
    m_classTable->setCellWidget(r, CColAck, ack);
    connect(ack, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, ack](int) {
                if (ack != nullptr) ack->setToolTip(ackHint(AckOf(ack->currentText())));
                if (!m_loading) collectAndEmit();
            });
    auto* sep = new QTableWidgetItem;
    sep->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    sep->setCheckState(Qt::Unchecked);
    sep->setToolTip(tr("勾了：「全部确认」跳过此类，必须按名称逐条确认"));
    m_classTable->setItem(r, CColAckSep, sep);
    auto* grp = new QComboBox(m_classTable);
    FillAckGroupCombo(grp, QString());
    m_classTable->setCellWidget(r, CColAckGroup, grp);
    connect(grp, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!m_loading) collectAndEmit();
            });
    m_classExtras.push_back(ClassExtra{});
    m_loading = false;
    m_classTable->selectRow(r);
    // 新类要出现在已有报警行的下拉里，否则"加完类还得重开对话框"。
    for (int k = 0; k < m_table->rowCount(); ++k) {
        auto* box = qobject_cast<QComboBox*>(m_table->cellWidget(k, ColClass));
        if (box == nullptr) continue;
        const QString keep = box->currentData().toString();
        fillClassComboBox(box, keep.isEmpty() ? name : keep);
    }
    collectAndEmit();
}

std::vector<ladderapp::AlarmClassDef> AlarmConfigDialog::BuiltinClassTemplates()
{
    std::vector<AlarmClassDef> out;
    // 1) Error（严重错误：优先级 10、归档、REP_ACK、红字淡红底）
    {
        AlarmClassDef c;
        c.name = "Error";
        c.priority = 10;
        c.archiving = true;
        c.ack = AlarmAckMethod::RepAck;
        ladderapp::AlarmDisplayOption act;
        act.state = "active";
        act.fgColor = "#B71C1C";
        act.bgColor = "#FFEBEE";
        act.bold = true;
        c.displayOptions.push_back(act);
        ladderapp::AlarmDisplayOption wait;
        wait.state = "waiting";
        wait.fgColor = "#C62828";
        wait.bgColor = "#FFF3E0";
        c.displayOptions.push_back(wait);
        out.push_back(std::move(c));
    }
    // 2) Warning（警告：优先级 30、归档、REP、橙字淡黄底）
    {
        AlarmClassDef c;
        c.name = "Warning";
        c.priority = 30;
        c.archiving = true;
        c.ack = AlarmAckMethod::Rep;
        ladderapp::AlarmDisplayOption act;
        act.state = "active";
        act.fgColor = "#E65100";
        act.bgColor = "#FFF8E1";
        act.bold = true;
        c.displayOptions.push_back(act);
        out.push_back(std::move(c));
    }
    // 3) Info（信息提示：优先级 100、不归档、REP、蓝字淡蓝底）
    {
        AlarmClassDef c;
        c.name = "Info";
        c.priority = 100;
        c.archiving = false;
        c.ack = AlarmAckMethod::Rep;
        ladderapp::AlarmDisplayOption act;
        act.state = "active";
        act.fgColor = "#0D47A1";
        act.bgColor = "#E3F2FD";
        c.displayOptions.push_back(act);
        out.push_back(std::move(c));
    }
    // 4) Safety（安全联锁：优先级 0、归档、ACK_REP_ACK、单独确认、操作员及以上权限）
    {
        AlarmClassDef c;
        c.name = "Safety";
        c.priority = 0;
        c.archiving = true;
        c.ack = AlarmAckMethod::AckRepAck;
        c.acknowledgeSeparately = true;
        c.minAckGroup = "Operator";
        ladderapp::AlarmDisplayOption act;
        act.state = "active";
        act.fgColor = "#FFFFFF";
        act.bgColor = "#B71C1C";
        act.bold = true;
        c.displayOptions.push_back(act);
        ladderapp::AlarmDisplayOption acked;
        acked.state = "acknowledged";
        acked.fgColor = "#B71C1C";
        acked.bgColor = "#FFCDD2";
        c.displayOptions.push_back(acked);
        out.push_back(std::move(c));
    }
    return out;
}

bool AlarmConfigDialog::AddClassFromTemplate(const QString& rawName,
                                             const ladderapp::AlarmClassDef& tpl)
{
    const QString name = rawName.trimmed();
    if (name.isEmpty()) {
        setStatus(tr("报警类名称不能为空"), true);
        return false;
    }
    // 标识符格式校验（与 ValidateAlarms 一致：字母/下划线开头，后接字母/数字/下划线）
    const auto isIdentStart = [](QChar ch) {
        return ch == QLatin1Char('_') || ch.isLetter();
    };
    const auto isIdentChar = [](QChar ch) {
        return ch == QLatin1Char('_') || ch.isLetterOrNumber();
    };
    if (!isIdentStart(name[0])) {
        setStatus(tr("报警类名称「%1」必须以字母或下划线开头").arg(name), true);
        return false;
    }
    for (int i = 1; i < name.size(); ++i) {
        if (!isIdentChar(name[i])) {
            setStatus(tr("报警类名称「%1」只能包含字母、数字和下划线").arg(name), true);
            return false;
        }
    }
    for (int k = 0; k < m_classTable->rowCount(); ++k) {
        if (m_classTable->item(k, CColName) &&
            m_classTable->item(k, CColName)->text().compare(name, Qt::CaseInsensitive) == 0) {
            setStatus(tr("报警类「%1」已存在").arg(name), true);
            return false;
        }
    }

    m_loading = true;
    const int r = m_classTable->rowCount();
    m_classTable->insertRow(r);
    m_classTable->setItem(r, CColName, new QTableWidgetItem(name));
    const int prio = std::clamp(tpl.priority, 0, 255);
    m_classTable->setItem(r, CColPriority, new QTableWidgetItem(QString::number(prio)));
    auto* arch = new QTableWidgetItem;
    arch->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    arch->setCheckState(tpl.archiving ? Qt::Checked : Qt::Unchecked);
    arch->setToolTip(tr("勾了：这一类的事件写进设备的报警历史文件"));
    m_classTable->setItem(r, CColArchiving, arch);

    auto* ack = new QComboBox(m_classTable);
    int ackIdx = 0;
    for (const auto& e : kAckMethods) {
        ack->addItem(QString::fromLatin1(e.text), QString::fromLatin1(e.text));
        ack->setItemData(ack->count() - 1, ackHint(e.method), Qt::ToolTipRole);
        if (e.method == tpl.ack) ackIdx = ack->count() - 1;
    }
    ack->setCurrentIndex(ackIdx);
    ack->setToolTip(ackHint(tpl.ack));
    m_classTable->setCellWidget(r, CColAck, ack);
    connect(ack, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this, ack](int) {
                if (ack != nullptr) ack->setToolTip(ackHint(AckOf(ack->currentText())));
                if (!m_loading) collectAndEmit();
            });

    auto* sep = new QTableWidgetItem;
    sep->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    sep->setCheckState(tpl.acknowledgeSeparately ? Qt::Checked : Qt::Unchecked);
    sep->setToolTip(tr("勾了：「全部确认」跳过此类，必须按名称逐条确认"));
    m_classTable->setItem(r, CColAckSep, sep);

    auto* grp = new QComboBox(m_classTable);
    FillAckGroupCombo(grp, QString::fromStdString(tpl.minAckGroup));
    m_classTable->setCellWidget(r, CColAckGroup, grp);
    connect(grp, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!m_loading) collectAndEmit();
            });

    ClassExtra extra;
    extra.displayOptions = tpl.displayOptions;
    extra.notificationActions = tpl.notificationActions;
    m_classExtras.push_back(std::move(extra));
    m_loading = false;

    m_classTable->selectRow(r);
    for (int k = 0; k < m_table->rowCount(); ++k) {
        auto* box = qobject_cast<QComboBox*>(m_table->cellWidget(k, ColClass));
        if (box == nullptr) continue;
        const QString keep = box->currentData().toString();
        fillClassComboBox(box, keep.isEmpty() ? name : keep);
    }
    collectAndEmit();
    return true;
}

void AlarmConfigDialog::addClassFromWizard()
{
    // 收集候选模板：0 = 无模板（空白类），随后是内置标准模板，再随后是当前工程已有报警类。
    // 对齐 CODESYS AlarmClassWizardController + AlarmClassWizardPage：
    //   _nameTextBox（新类名） + _cmbTemplates（模板下拉） + 预览 + 实例化。
    struct TemplateItem {
        QString label;
        AlarmClassDef def;
    };
    std::vector<TemplateItem> templates;
    {
        AlarmClassDef blank;
        blank.priority = 100;
        blank.archiving = true;
        blank.ack = AlarmAckMethod::Ack;
        templates.push_back({tr("（不使用模板 — 空白报警类）"), std::move(blank)});
    }
    for (const auto& t : BuiltinClassTemplates()) {
        templates.push_back({
            tr("内置模板 / %1（优先级 %2，%3）")
                .arg(QString::fromStdString(t.name))
                .arg(t.priority)
                .arg(ackText(t.ack)),
            t,
        });
    }
    // 当前工程中已存在的报警类也可作为模板复制
    for (int r = 0; r < m_classTable->rowCount(); ++r) {
        const QString cname =
            m_classTable->item(r, CColName) ? m_classTable->item(r, CColName)->text().trimmed()
                                            : QString();
        if (cname.isEmpty()) continue;
        AlarmClassDef c;
        c.name = cname.toStdString();
        bool ok = false;
        const int prio = m_classTable->item(r, CColPriority)
                             ? m_classTable->item(r, CColPriority)->text().toInt(&ok)
                             : 100;
        c.priority = ok ? std::clamp(prio, 0, 255) : 100;
        c.archiving = m_classTable->item(r, CColArchiving) &&
                      m_classTable->item(r, CColArchiving)->checkState() == Qt::Checked;
        if (auto* ack = qobject_cast<QComboBox*>(m_classTable->cellWidget(r, CColAck)))
            c.ack = AckOf(ack->currentText());
        c.acknowledgeSeparately = m_classTable->item(r, CColAckSep) &&
                                  m_classTable->item(r, CColAckSep)->checkState() == Qt::Checked;
        if (auto* grp = qobject_cast<QComboBox*>(m_classTable->cellWidget(r, CColAckGroup)))
            c.minAckGroup = grp->currentData().toString().toStdString();
        if (static_cast<std::size_t>(r) < m_classExtras.size()) {
            c.displayOptions = m_classExtras[static_cast<std::size_t>(r)].displayOptions;
            c.notificationActions = m_classExtras[static_cast<std::size_t>(r)].notificationActions;
        }
        templates.push_back({
            tr("当前工程 / %1（优先级 %2，%3）")
                .arg(cname)
                .arg(c.priority)
                .arg(ackText(c.ack)),
            std::move(c),
        });
    }

    // 生成默认不重名类名
    QString defaultName;
    for (int i = 1;; ++i) {
        defaultName = QStringLiteral("AlarmClass%1").arg(i);
        bool taken = false;
        for (int k = 0; k < m_classTable->rowCount(); ++k) {
            if (m_classTable->item(k, CColName) &&
                m_classTable->item(k, CColName)->text().compare(defaultName, Qt::CaseInsensitive) == 0) {
                taken = true;
                break;
            }
        }
        if (!taken) break;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("新建报警类向导"));
    dlg.setMinimumWidth(460);
    auto* lay = new QVBoxLayout(&dlg);
    auto* form = new QFormLayout;

    auto* nameEdit = new QLineEdit(defaultName, &dlg);
    nameEdit->setObjectName(QStringLiteral("alarmClassWizardName"));
    nameEdit->selectAll();
    form->addRow(tr("新报警类名称："), nameEdit);

    auto* tplCombo = new QComboBox(&dlg);
    tplCombo->setObjectName(QStringLiteral("alarmClassWizardTemplates"));
    for (const auto& item : templates) tplCombo->addItem(item.label);
    form->addRow(tr("从模板复制："), tplCombo);
    lay->addLayout(form);

    auto* preview = new QLabel(&dlg);
    preview->setWordWrap(true);
    preview->setObjectName(QStringLiteral("hintLabel"));
    lay->addWidget(preview);

    auto* errLabel = new QLabel(&dlg);
    errLabel->setStyleSheet(QStringLiteral("color: #c62828;"));
    errLabel->setWordWrap(true);
    lay->addWidget(errLabel);

    auto updatePreview = [&]() {
        const int idx = tplCombo->currentIndex();
        if (idx < 0 || static_cast<std::size_t>(idx) >= templates.size()) return;
        const AlarmClassDef& d = templates[static_cast<std::size_t>(idx)].def;
        preview->setText(
            tr("模板参数：优先级 %1 · 归档 %2 · 确认方式 %3 · 单独确认 %4 · 权限 %5 · "
               "显示样式 %6 项 · 通知动作 %7 项")
                .arg(d.priority)
                .arg(d.archiving ? tr("是") : tr("否"))
                .arg(ackText(d.ack))
                .arg(d.acknowledgeSeparately ? tr("是") : tr("否"))
                .arg(d.minAckGroup.empty() ? tr("不限") : QString::fromStdString(d.minAckGroup))
                .arg(d.displayOptions.size())
                .arg(d.notificationActions.size()));
    };
    connect(tplCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg,
            [updatePreview](int) { updatePreview(); });
    updatePreview();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    lay->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, [&]() {
        const QString nm = nameEdit->text().trimmed();
        if (nm.isEmpty()) {
            errLabel->setText(tr("请输入报警类名称。"));
            nameEdit->setFocus();
            return;
        }
        const auto isStart = [](QChar ch) { return ch == QLatin1Char('_') || ch.isLetter(); };
        const auto isChar = [](QChar ch) { return ch == QLatin1Char('_') || ch.isLetterOrNumber(); };
        bool valid = isStart(nm[0]);
        for (int i = 1; valid && i < nm.size(); ++i) valid = isChar(nm[i]);
        if (!valid) {
            errLabel->setText(tr("名称必须为合法标识符（字母或下划线开头，仅含字母/数字/下划线）。"));
            nameEdit->setFocus();
            return;
        }
        for (int k = 0; k < m_classTable->rowCount(); ++k) {
            if (m_classTable->item(k, CColName) &&
                m_classTable->item(k, CColName)->text().compare(nm, Qt::CaseInsensitive) == 0) {
                errLabel->setText(tr("报警类「%1」已存在，请换一个名称。").arg(nm));
                nameEdit->setFocus();
                return;
            }
        }
        dlg.accept();
    });

    if (dlg.exec() != QDialog::Accepted) return;
    const int idx = std::clamp(tplCombo->currentIndex(), 0, static_cast<int>(templates.size()) - 1);
    AddClassFromTemplate(nameEdit->text().trimmed(),
                         templates[static_cast<std::size_t>(idx)].def);
}

void AlarmConfigDialog::removeClasses()
{
    const auto rows = m_classTable->selectionModel() != nullptr
                          ? m_classTable->selectionModel()->selectedRows()
                          : QModelIndexList();
    if (rows.isEmpty()) {
        setStatus(tr("先在类表里选中要删除的行"), true);
        return;
    }
    QList<int> idx;
    for (const QModelIndex& i : rows) idx << i.row();
    std::sort(idx.begin(), idx.end(), std::greater<int>());
    m_loading = true;
    for (int r : idx) {
        m_classTable->removeRow(r);
        if (r >= 0 && r < static_cast<int>(m_classExtras.size()))
            m_classExtras.erase(m_classExtras.begin() + r);
    }
    // 行号变了：报警行的类下拉要按新表重建（保留原选择，找不到的原样列出来）。
    for (int k = 0; k < m_table->rowCount(); ++k) {
        auto* box = qobject_cast<QComboBox*>(m_table->cellWidget(k, ColClass));
        if (box != nullptr) fillClassComboBox(box, box->currentData().toString());
    }
    m_loading = false;
    collectAndEmit();
}

void AlarmConfigDialog::addGroup()
{
    m_loading = true;
    const int r = m_groupTable->rowCount();
    m_groupTable->insertRow(r);
    QString name;
    for (int i = 1;; ++i) {
        name = QStringLiteral("Group%1").arg(i);
        bool taken = false;
        for (int k = 0; k < m_groupTable->rowCount(); ++k) {
            if (k == r) continue;
            if (m_groupTable->item(k, 0) &&
                m_groupTable->item(k, 0)->text().compare(name, Qt::CaseInsensitive) == 0) {
                taken = true;
                break;
            }
        }
        if (!taken) break;
    }
    m_groupTable->setItem(r, 0, new QTableWidgetItem(name));
    m_groupTable->setItem(r, 1, new QTableWidgetItem(QString()));
    auto* tl = new QTableWidgetItem(QStringLiteral("—"));
    tl->setFlags(tl->flags() & ~Qt::ItemIsEditable);
    m_groupTable->setItem(r, 2, tl);
    auto* st = new QTableWidgetItem(tr("缺省"));
    st->setFlags(st->flags() & ~Qt::ItemIsEditable);
    m_groupTable->setItem(r, 3, st);
    // 三份并行台账（内嵌表 / 文本列表引用 / 存储引用）必须与行号对齐
    const auto n = static_cast<std::size_t>(m_groupTable->rowCount());
    m_groupTextLists.resize(n);
    m_groupTextListNames.resize(n);
    m_groupStorageNames.resize(n);
    m_loading = false;
    m_groupTable->selectRow(r);
    for (int k = 0; k < m_table->rowCount(); ++k) {
        auto* box = qobject_cast<QComboBox*>(m_table->cellWidget(k, ColGroup));
        if (box != nullptr) fillGroupComboBox(box, box->currentData().toString());
    }
    collectAndEmit();
}

void AlarmConfigDialog::removeGroups()
{
    const auto rows = m_groupTable->selectionModel() != nullptr
                          ? m_groupTable->selectionModel()->selectedRows()
                          : QModelIndexList();
    if (rows.isEmpty()) {
        setStatus(tr("先在组表里选中要删除的行"), true);
        return;
    }
    QList<int> idx;
    for (const QModelIndex& i : rows) idx << i.row();
    std::sort(idx.begin(), idx.end(), std::greater<int>());
    QStringList names;
    for (int r : idx) {
        const QString n = m_groupTable->item(r, 0) ? m_groupTable->item(r, 0)->text()
                                                   : QString();
        if (!n.isEmpty()) names << n;
    }
    // 组是容器：删组就连同组里的报警行一起删（对侧就是这个行为）。删之前把"会一起
    // 走掉几条"报出来 —— 让人以为只是摘掉一个标签，比多删几条更难查。
    QList<int> doomedRows;
    for (int r = m_table->rowCount() - 1; r >= 0; --r) {
        auto* box = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColGroup));
        const QString g = box ? box->currentData().toString() : QString();
        if (!g.isEmpty() && names.contains(g, Qt::CaseInsensitive)) doomedRows << r;
    }
    if (!doomedRows.isEmpty() &&
        QMessageBox::question(this, tr("删除报警组"),
                              tr("组「%1」里还有 %2 条报警，一并删除？")
                                  .arg(names.join(QStringLiteral("、")))
                                  .arg(doomedRows.size())) != QMessageBox::Yes)
        return;
    m_loading = true;
    for (int r : idx) {
        m_groupTable->removeRow(r);
        if (r >= 0 && r < static_cast<int>(m_groupTextLists.size()))
            m_groupTextLists.erase(m_groupTextLists.begin() + r);
        if (r >= 0 && r < static_cast<int>(m_groupTextListNames.size()))
            m_groupTextListNames.erase(m_groupTextListNames.begin() + r);
        if (r >= 0 && r < static_cast<int>(m_groupStorageNames.size()))
            m_groupStorageNames.erase(m_groupStorageNames.begin() + r);
    }
    for (int r : doomedRows) m_table->removeRow(r);   // 从大往小删，行号不会串
    refreshParentComboBoxes();
    for (int k = 0; k < m_table->rowCount(); ++k) {
        auto* box = qobject_cast<QComboBox*>(m_table->cellWidget(k, ColGroup));
        if (box != nullptr) fillGroupComboBox(box, box->currentData().toString());
    }
    m_loading = false;
    // 选中的行可能刚被删掉：底部"存储/文本列表"选择器要回到"未选组"的空态，
    // 否则会继续编辑一个已经不存在的组的引用。
    refreshGroupObjectTargets();
    collectAndEmit();
}

void AlarmConfigDialog::refreshGroupTextListSummary()
{
    const QSignalBlocker blocker(m_groupTable);
    for (int r = 0; r < m_groupTable->rowCount(); ++r) {
        QString text = QStringLiteral("—");
        if (r < static_cast<int>(m_groupTextListNames.size()) &&
            !m_groupTextListNames[std::size_t(r)].empty()) {
            text = tr("→ %1")
                       .arg(QString::fromStdString(m_groupTextListNames[std::size_t(r)]));
        } else if (r < static_cast<int>(m_groupTextLists.size())) {
            const AlarmTextList& tl = m_groupTextLists[std::size_t(r)];
            if (!tl.IsDefault()) {
                text = tr("%1 行 / %2 种语言")
                           .arg(tl.rows.size())
                           .arg(tl.languages.size() +
                                (tl.defaultLanguage.empty() ? 0 : 1));
            }
        }
        auto* item = m_groupTable->item(r, 2);
        if (item == nullptr) {
            item = new QTableWidgetItem;
            item->setFlags(item->flags() & ~Qt::ItemIsEditable);
            m_groupTable->setItem(r, 2, item);
        }
        item->setText(text);
    }
}

bool AlarmConfigDialog::ApplyGroupTextList(int groupRow, const AlarmTextList& list,
                                          const QString& objectName)
{
    if (groupRow < 0 || groupRow >= m_groupTable->rowCount()) {
        setStatus(tr("先在组表里选中一个组"), true);
        return false;
    }
    std::string why;
    if (!ladderapp::ValidateAlarmTextList(list, why)) {
        setStatus(tr("未写入：%1").arg(QString::fromStdString(why)), true);
        return false;
    }
    const std::size_t row = std::size_t(groupRow);
    if (m_groupTextLists.size() < static_cast<std::size_t>(m_groupTable->rowCount()))
        m_groupTextLists.resize(static_cast<std::size_t>(m_groupTable->rowCount()));
    if (m_groupTextListNames.size() < static_cast<std::size_t>(m_groupTable->rowCount()))
        m_groupTextListNames.resize(static_cast<std::size_t>(m_groupTable->rowCount()));
    const QString name = objectName.trimmed();
    if (name.isEmpty()) {
        m_groupTextLists[row] = list;
        m_groupTextListNames[row].clear();
    } else {
        // 共享对象：同名（大小写不敏感）就改那一份，否则新建。组内嵌表让位给引用。
        bool found = false;
        for (auto& o : m_textLists) {
            if (QString::fromStdString(o.name).compare(name, Qt::CaseInsensitive) != 0)
                continue;
            o.list = list;
            found = true;
            break;
        }
        if (!found) {
            ladderapp::AlarmTextListObject obj;
            obj.name = name.toStdString();
            obj.list = list;
            m_textLists.push_back(std::move(obj));
        }
        m_groupTextListNames[row] = name.toStdString();
        m_groupTextLists[row] = ladderapp::AlarmTextList();
    }
    refreshGroupObjectTargets();
    refreshGroupTextListSummary();
    collectAndEmit();
    return true;
}

QString AlarmConfigDialog::GroupTextListObject(int groupRow) const
{
    if (groupRow < 0 || groupRow >= static_cast<int>(m_groupTextListNames.size()))
        return QString();
    return QString::fromStdString(m_groupTextListNames[std::size_t(groupRow)]);
}

QString AlarmConfigDialog::GroupStorageObject(int groupRow) const
{
    if (groupRow < 0 || groupRow >= static_cast<int>(m_groupStorageNames.size()))
        return QString();
    return QString::fromStdString(m_groupStorageNames[std::size_t(groupRow)]);
}

void AlarmConfigDialog::editGroupTextList()
{
    int r = m_groupTable->currentRow();
    if (m_groupTable->selectionModel() != nullptr) {
        const auto sel = m_groupTable->selectionModel()->selectedRows();
        if (!sel.isEmpty()) r = sel.first().row();
    }
    if (r < 0 || r >= m_groupTable->rowCount()) {
        setStatus(tr("先在组表里选中一个组"), true);
        return;
    }
    const QString gname = m_groupTable->item(r, 0)
                              ? m_groupTable->item(r, 0)->text().trimmed()
                              : QString();
    // 文本列表是组自己的：能补的行只有**这个组里**的报警。跨组搬行会把译文留在
    // 旧组里，运行时按组取词就永远取不到 —— 那属于"移动报警"要一起处理的语义。
    QStringList names;
    for (int k = 0; k < m_table->rowCount(); ++k) {
        auto* box = qobject_cast<QComboBox*>(m_table->cellWidget(k, ColGroup));
        if (box == nullptr ||
            box->currentData().toString().compare(gname, Qt::CaseInsensitive) != 0)
            continue;
        if (auto* it = m_table->item(k, ColName)) {
            const QString n = it->text().trimmed();
            if (!n.isEmpty()) names << n;
        }
    }
    // 引用共享对象时编辑的就是那一份（改一次，引用它的组都跟着变）。
    const QString ref = GroupTextListObject(r);
    AlarmTextList list;
    if (!ref.isEmpty()) {
        for (const auto& o : m_textLists)
            if (QString::fromStdString(o.name).compare(ref, Qt::CaseInsensitive) == 0) {
                list = o.list;
                break;
            }
    } else if (r < static_cast<int>(m_groupTextLists.size())) {
        list = m_groupTextLists[std::size_t(r)];
    }
    AlarmTextListDialog dlg(gname, list, names, this, ref);
    if (dlg.exec() != QDialog::Accepted) return;
    ApplyGroupTextList(r, dlg.TextList(), dlg.ObjectName());
}

void AlarmConfigDialog::addAlarm()
{
    if (m_candidates.isEmpty()) {
        QMessageBox::information(
            this, tr("添加报警"),
            tr("工程里还没有可绑定的变量。先声明一个全局变量或 POU 变量，再来加报警。"));
        return;
    }
    // Unique default name: Alarm1, Alarm2, ...
    QString name;
    for (int i = 1;; ++i) {
        name = QStringLiteral("Alarm%1").arg(i);
        bool taken = false;
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (m_table->item(r, ColName) &&
                m_table->item(r, ColName)->text().compare(name, Qt::CaseInsensitive) == 0) {
                taken = true;
                break;
            }
        }
        if (!taken) break;
    }

    m_loading = true;
    const int r = m_table->rowCount();
    m_table->insertRow(r);
    auto* en = new QTableWidgetItem;
    en->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    en->setCheckState(Qt::Checked);
    m_table->setItem(r, ColEnabled, en);
    m_table->setItem(r, ColName, new QTableWidgetItem(name));
    m_table->setItem(r, ColVar, new QTableWidgetItem(m_candidates.first()));
    auto* kind = new QComboBox(m_table);
    FillKindCombo(kind);
    m_table->setCellWidget(r, ColKind, kind);
    connect(kind, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!m_loading) collectAndEmit();
            });
    m_table->setItem(r, ColLimit, new QTableWidgetItem(QStringLiteral("0")));
    m_table->setItem(r, ColDeadband, new QTableWidgetItem(QStringLiteral("0")));
    m_table->setItem(r, ColDelay, new QTableWidgetItem(QStringLiteral("0")));
    auto* cls = new QComboBox(m_table);
    fillClassComboBox(cls, QStringLiteral("Error"));
    m_table->setCellWidget(r, ColClass, cls);
    connect(cls, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!m_loading) collectAndEmit();
            });
    auto* grp = new QComboBox(m_table);
    fillGroupComboBox(grp, QString());
    m_table->setCellWidget(r, ColGroup, grp);
    connect(grp, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!m_loading) collectAndEmit();
            });
    auto* par = new QComboBox(m_table);
    fillParentComboBox(par, r, QString());
    m_table->setCellWidget(r, ColParent, par);
    connect(par, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (!m_loading) collectAndEmit();
            });
    m_table->setItem(r, ColDeactivation, new QTableWidgetItem(QString()));
    m_table->setItem(r, ColMessage, new QTableWidgetItem(QString()));
    m_table->setItem(r, ColLimitHigh, new QTableWidgetItem(QStringLiteral("0")));
    m_table->setItem(r, ColMinPending, new QTableWidgetItem(QStringLiteral("0")));
    m_table->setItem(r, ColLatchVars, new QTableWidgetItem(QString()));
    m_loading = false;
    refreshParentComboBoxes();   // 新行也要出现在别的行的"上级报警"候选里
    m_table->selectRow(r);
    collectAndEmit();
}

void AlarmConfigDialog::removeSelected()
{
    const auto rows = m_table->selectionModel() != nullptr
                          ? m_table->selectionModel()->selectedRows()
                          : QModelIndexList();
    if (rows.isEmpty()) {
        setStatus(tr("先选中要删除的行"), true);
        return;
    }
    // Remove from the bottom up so earlier indexes stay valid.
    QList<int> idx;
    for (const QModelIndex& i : rows) idx << i.row();
    std::sort(idx.begin(), idx.end(), std::greater<int>());
    QStringList doomedNames;
    for (int r : idx) {
        if (auto* it = m_table->item(r, ColName)) {
            const QString n = it->text().trimmed();
            if (!n.isEmpty()) doomedNames << n;
        }
    }
    m_loading = true;
    for (int r : idx) m_table->removeRow(r);
    // 对侧删报警时会 TextListAdapter.RemoveId；这里跟着做，旧译文不留在组里当孤儿。
    for (auto& tl : m_groupTextLists) RemoveTextRows(tl, doomedNames);
    refreshGroupTextListSummary();
    refreshParentComboBoxes();
    m_loading = false;
    collectAndEmit();
}

void AlarmConfigDialog::editClassDisplayOptions()
{
    const int row = m_classTable != nullptr ? m_classTable->currentRow() : -1;
    if (row < 0 || row >= static_cast<int>(m_classExtras.size())) {
        setStatus(tr("请先在报警类表中选中一个报警类"), true);
        return;
    }
    const QString clsName = m_classTable->item(row, CColName)
                                ? m_classTable->item(row, CColName)->text().trimmed()
                                : QString();
    QDialog dlg(this);
    dlg.setWindowTitle(tr("显示样式 — %1").arg(clsName));
    dlg.setMinimumSize(640, 320);
    auto* lay = new QVBoxLayout(&dlg);
    auto* hint = new QLabel(
        tr("配置各报警状态的前景色/背景色（#RRGGBB 或留空继承）与字体样式；在线报警表与可视化报警表/横幅按当前状态自动应用。"),
        &dlg);
    hint->setWordWrap(true);
    lay->addWidget(hint);

    auto* tbl = new QTableWidget(4, 7, &dlg);
    tbl->setObjectName(QStringLiteral("alarmDisplayOptsTable"));
    tbl->setHorizontalHeaderLabels(
        {tr("状态"), tr("前景色"), tr("背景色"), tr("字体名"), tr("字号"), tr("粗体"), tr("斜体")});
    tbl->verticalHeader()->setVisible(false);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    tbl->setColumnWidth(0, 110);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Fixed);
    tbl->setColumnWidth(4, 60);
    tbl->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    tbl->setColumnWidth(5, 50);
    tbl->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Fixed);
    tbl->setColumnWidth(6, 50);

    const QStringList states = {QStringLiteral("active"), QStringLiteral("acknowledged"),
                                QStringLiteral("waiting"), QStringLiteral("normal")};
    const auto& curOpts = m_classExtras[std::size_t(row)].displayOptions;
    for (int i = 0; i < states.size(); ++i) {
        ladderapp::AlarmDisplayOption opt;
        opt.state = states[i].toStdString();
        for (const auto& existing : curOpts) {
            if (QString::fromStdString(existing.state).compare(states[i], Qt::CaseInsensitive) == 0) {
                opt = existing;
                break;
            }
        }
        auto* stIt = new QTableWidgetItem(states[i]);
        stIt->setFlags(stIt->flags() & ~Qt::ItemIsEditable);
        tbl->setItem(i, 0, stIt);
        tbl->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(opt.fgColor)));
        tbl->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(opt.bgColor)));
        tbl->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(opt.fontName)));
        tbl->setItem(i, 4, new QTableWidgetItem(opt.fontSize > 0 ? QString::number(opt.fontSize) : QString()));
        auto* boldIt = new QTableWidgetItem;
        boldIt->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        boldIt->setCheckState(opt.bold ? Qt::Checked : Qt::Unchecked);
        tbl->setItem(i, 5, boldIt);
        auto* italIt = new QTableWidgetItem;
        italIt->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        italIt->setCheckState(opt.italic ? Qt::Checked : Qt::Unchecked);
        tbl->setItem(i, 6, italIt);
    }
    lay->addWidget(tbl, 1);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(btns);
    if (dlg.exec() != QDialog::Accepted) return;

    std::vector<ladderapp::AlarmDisplayOption> next;
    for (int i = 0; i < tbl->rowCount(); ++i) {
        ladderapp::AlarmDisplayOption opt;
        opt.state = states[i].toStdString();
        opt.fgColor = tbl->item(i, 1) ? tbl->item(i, 1)->text().trimmed().toStdString() : std::string();
        opt.bgColor = tbl->item(i, 2) ? tbl->item(i, 2)->text().trimmed().toStdString() : std::string();
        opt.fontName = tbl->item(i, 3) ? tbl->item(i, 3)->text().trimmed().toStdString() : std::string();
        opt.fontSize = tbl->item(i, 4) ? std::max(0, tbl->item(i, 4)->text().trimmed().toInt()) : 0;
        opt.bold = tbl->item(i, 5) && tbl->item(i, 5)->checkState() == Qt::Checked;
        opt.italic = tbl->item(i, 6) && tbl->item(i, 6)->checkState() == Qt::Checked;
        if (!opt.fgColor.empty() || !opt.bgColor.empty() || !opt.fontName.empty() ||
            opt.fontSize > 0 || opt.bold || opt.italic) {
            next.push_back(std::move(opt));
        }
    }
    m_classExtras[std::size_t(row)].displayOptions = std::move(next);
    collectAndEmit();
}

void AlarmConfigDialog::editClassNotificationActions()
{
    const int row = m_classTable != nullptr ? m_classTable->currentRow() : -1;
    if (row < 0 || row >= static_cast<int>(m_classExtras.size())) {
        setStatus(tr("请先在报警类表中选中一个报警类"), true);
        return;
    }
    const QString clsName = m_classTable->item(row, CColName)
                                ? m_classTable->item(row, CColName)->text().trimmed()
                                : QString();
    QDialog dlg(this);
    dlg.setWindowTitle(tr("通知动作 — %1").arg(clsName));
    dlg.setMinimumSize(720, 340);
    auto* lay = new QVBoxLayout(&dlg);
    auto* hint = new QLabel(
        tr("支持 variable（写变量值）与 message（写运行日志）；状态转换填写逗号分隔的 raised / cleared / ack / autoack（留空表示全部）；抑制表达式为 TRUE 时跳过该动作。"),
        &dlg);
    hint->setWordWrap(true);
    lay->addWidget(hint);

    auto* bar = new QHBoxLayout;
    auto* addAct = new QPushButton(tr("添加动作"), &dlg);
    auto* delAct = new QPushButton(tr("删除选中"), &dlg);
    bar->addWidget(addAct);
    bar->addWidget(delAct);
    bar->addStretch(1);
    lay->addLayout(bar);

    auto* tbl = new QTableWidget(0, 5, &dlg);
    tbl->setObjectName(QStringLiteral("alarmNotifyActionsTable"));
    tbl->setHorizontalHeaderLabels(
        {tr("类型"), tr("目标（变量名/消息）"), tr("写入值"), tr("状态转换"), tr("抑制表达式")});
    tbl->verticalHeader()->setVisible(false);
    tbl->setSelectionBehavior(QAbstractItemView::SelectRows);
    tbl->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Fixed);
    tbl->setColumnWidth(0, 100);
    tbl->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Fixed);
    tbl->setColumnWidth(2, 90);
    tbl->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    tbl->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);

    auto appendRow = [tbl](const ladderapp::AlarmNotificationAction& na) {
        const int r = tbl->rowCount();
        tbl->insertRow(r);
        auto* typeBox = new QComboBox(tbl);
        typeBox->addItem(QStringLiteral("variable"), QStringLiteral("variable"));
        typeBox->addItem(QStringLiteral("message"), QStringLiteral("message"));
        typeBox->addItem(QStringLiteral("call"), QStringLiteral("call"));
        typeBox->setToolTip(QStringLiteral(
            "variable: 写变量；message: 记录消息日志；call: 触发回调目标/FB 实例（目标填实例或标志名，值可填附加参数）"));
        const int ti = typeBox->findData(QString::fromStdString(na.type).toLower());
        typeBox->setCurrentIndex(ti >= 0 ? ti : 0);
        tbl->setCellWidget(r, 0, typeBox);
        tbl->setItem(r, 1, new QTableWidgetItem(QString::fromStdString(na.target)));
        tbl->setItem(r, 2, new QTableWidgetItem(QString::fromStdString(na.value)));
        QStringList trs;
        for (const auto& t : na.transitions) trs << QString::fromStdString(t);
        tbl->setItem(r, 3, new QTableWidgetItem(trs.join(QStringLiteral(", "))));
        tbl->setItem(r, 4, new QTableWidgetItem(QString::fromStdString(na.deactivation)));
    };
    for (const auto& na : m_classExtras[std::size_t(row)].notificationActions) appendRow(na);

    connect(addAct, &QPushButton::clicked, &dlg, [&] {
        ladderapp::AlarmNotificationAction na;
        na.type = "variable";
        na.value = "1";
        na.transitions = {"raised"};
        appendRow(na);
    });
    connect(delAct, &QPushButton::clicked, &dlg, [&] {
        const int r = tbl->currentRow();
        if (r >= 0) tbl->removeRow(r);
    });
    lay->addWidget(tbl, 1);

    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(btns);
    if (dlg.exec() != QDialog::Accepted) return;

    std::vector<ladderapp::AlarmNotificationAction> next;
    for (int i = 0; i < tbl->rowCount(); ++i) {
        auto* typeBox = qobject_cast<QComboBox*>(tbl->cellWidget(i, 0));
        ladderapp::AlarmNotificationAction na;
        na.type = typeBox ? typeBox->currentData().toString().toStdString() : "variable";
        na.target = tbl->item(i, 1) ? tbl->item(i, 1)->text().trimmed().toStdString() : std::string();
        na.value = tbl->item(i, 2) ? tbl->item(i, 2)->text().trimmed().toStdString() : std::string();
        const QString rawTr = tbl->item(i, 3) ? tbl->item(i, 3)->text() : QString();
        for (const QString& part : rawTr.split(QLatin1Char(','), Qt::SkipEmptyParts)) {
            const QString s = part.trimmed().toLower();
            if (!s.isEmpty()) na.transitions.push_back(s.toStdString());
        }
        na.deactivation = tbl->item(i, 4) ? tbl->item(i, 4)->text().trimmed().toStdString() : std::string();
        if (!na.target.empty()) next.push_back(std::move(na));
    }
    m_classExtras[std::size_t(row)].notificationActions = std::move(next);
    collectAndEmit();
}

void AlarmConfigDialog::exportAlarmDefsCsv()
{
    const QString path = QFileDialog::getSaveFileName(
        this, tr("导出报警定义 CSV"), QStringLiteral("alarms.csv"),
        tr("CSV 文件 (*.csv);;所有文件 (*.*)"));
    if (path.isEmpty()) return;

    auto esc = [](const QString& s) {
        if (!s.contains(QLatin1Char(',')) && !s.contains(QLatin1Char('"')) &&
            !s.contains(QLatin1Char('\n')) && !s.contains(QLatin1Char('\r')))
            return s;
        QString out = s;
        out.replace(QLatin1Char('"'), QStringLiteral("\"\""));
        return QStringLiteral("\"") + out + QStringLiteral("\"");
    };

    QFile f(path);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatus(tr("导出失败：无法写入 %1").arg(path), true);
        return;
    }
    // UTF-8 BOM for Excel compatibility
    f.write("\xEF\xBB\xBF");
    f.write("enabled,name,var,kind,limit,deadband,delayMs,class,group,parent,deactivation,message,limitHigh,minPendingTimeMs,latchVars\r\n");

    for (int r = 0; r < m_table->rowCount(); ++r) {
        const bool enabled = m_table->item(r, ColEnabled) &&
                             m_table->item(r, ColEnabled)->checkState() == Qt::Checked;
        auto cellText = [this, r](int c) {
            return m_table->item(r, c) ? m_table->item(r, c)->text().trimmed() : QString();
        };
        auto* kindBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColKind));
        const QString kindStr = kindBox
            ? QString::fromLatin1(ladderapp::AlarmKindName(KindOf(kindBox->currentData().toInt())))
            : QStringLiteral("digital");
        auto* clsBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColClass));
        const QString clsStr = clsBox ? clsBox->currentData().toString().trimmed() : QString();
        auto* grpBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColGroup));
        const QString grpStr = grpBox ? grpBox->currentData().toString().trimmed() : QString();
        auto* parBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColParent));
        const QString parStr = parBox ? parBox->currentData().toString().trimmed() : QString();

        const QStringList cols = {
            enabled ? QStringLiteral("true") : QStringLiteral("false"),
            esc(cellText(ColName)),
            esc(cellText(ColVar)),
            esc(kindStr),
            esc(cellText(ColLimit)),
            esc(cellText(ColDeadband)),
            esc(cellText(ColDelay)),
            esc(clsStr),
            esc(grpStr),
            esc(parStr),
            esc(cellText(ColDeactivation)),
            esc(cellText(ColMessage)),
            esc(cellText(ColLimitHigh)),
            esc(cellText(ColMinPending)),
            esc(cellText(ColLatchVars)),
        };
        f.write((cols.join(QLatin1Char(',')) + QStringLiteral("\r\n")).toUtf8());
    }
    f.close();
    setStatus(tr("已导出 %1 条报警定义到 %2").arg(m_table->rowCount()).arg(path), false);
}

void AlarmConfigDialog::importAlarmDefsCsv()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("导入报警定义 CSV"), QString(),
        tr("CSV 文件 (*.csv);;所有文件 (*.*)"));
    if (path.isEmpty()) return;

    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) {
        setStatus(tr("导入失败：无法读取 %1").arg(path), true);
        return;
    }
    QString text = QString::fromUtf8(f.readAll());
    f.close();
    if (text.startsWith(QChar(0xFEFF))) text.remove(0, 1);

    // RFC 4180 CSV parser
    std::vector<QStringList> rows;
    QStringList curRow;
    QString field;
    bool inQuote = false;
    for (int i = 0; i < text.size(); ++i) {
        const QChar ch = text[i];
        if (inQuote) {
            if (ch == QLatin1Char('"')) {
                if (i + 1 < text.size() && text[i + 1] == QLatin1Char('"')) {
                    field += QLatin1Char('"');
                    ++i;
                } else {
                    inQuote = false;
                }
            } else {
                field += ch;
            }
        } else {
            if (ch == QLatin1Char('"')) {
                inQuote = true;
            } else if (ch == QLatin1Char(',')) {
                curRow << field;
                field.clear();
            } else if (ch == QLatin1Char('\r') || ch == QLatin1Char('\n')) {
                if (ch == QLatin1Char('\r') && i + 1 < text.size() &&
                    text[i + 1] == QLatin1Char('\n'))
                    ++i;
                curRow << field;
                field.clear();
                if (!(curRow.size() == 1 && curRow[0].trimmed().isEmpty()))
                    rows.push_back(std::move(curRow));
                curRow.clear();
            } else {
                field += ch;
            }
        }
    }
    if (!field.isEmpty() || !curRow.isEmpty()) {
        curRow << field;
        if (!(curRow.size() == 1 && curRow[0].trimmed().isEmpty()))
            rows.push_back(std::move(curRow));
    }
    if (rows.empty()) {
        setStatus(tr("CSV 文件为空"), true);
        return;
    }

    // Skip header row if first row starts with "enabled" or "name"
    std::size_t startIdx = 0;
    if (!rows[0].isEmpty()) {
        const QString h0 = rows[0][0].trimmed().toLower();
        if (h0 == QLatin1String("enabled") || h0 == QLatin1String("启用")) startIdx = 1;
    }

    int added = 0;
    int updated = 0;
    m_loading = true;
    for (std::size_t i = startIdx; i < rows.size(); ++i) {
        const QStringList& cols = rows[i];
        auto at = [&cols](int idx) {
            return idx < cols.size() ? cols[idx].trimmed() : QString();
        };
        const QString name = at(1);
        if (name.isEmpty()) continue;

        const QString enStr = at(0).toLower();
        const bool enabled = !(enStr == QLatin1String("false") || enStr == QLatin1String("0") ||
                               enStr == QLatin1String("no"));
        AlarmKind kind = AlarmKind::Digital;
        ladderapp::AlarmKindFromName(at(3).toStdString(), kind);

        // Find existing row by name (case-insensitive)
        int r = -1;
        for (int row = 0; row < m_table->rowCount(); ++row) {
            if (m_table->item(row, ColName) &&
                m_table->item(row, ColName)->text().trimmed().compare(name, Qt::CaseInsensitive) == 0) {
                r = row;
                break;
            }
        }
        if (r < 0) {
            r = m_table->rowCount();
            m_table->insertRow(r);
            auto* en = new QTableWidgetItem;
            en->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            m_table->setItem(r, ColEnabled, en);
            m_table->setItem(r, ColName, new QTableWidgetItem(name));
            m_table->setItem(r, ColVar, new QTableWidgetItem);
            auto* kindBox = new QComboBox(m_table);
            FillKindCombo(kindBox);
            m_table->setCellWidget(r, ColKind, kindBox);
            connect(kindBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                    [this](int) { if (!m_loading) collectAndEmit(); });
            m_table->setItem(r, ColLimit, new QTableWidgetItem);
            m_table->setItem(r, ColDeadband, new QTableWidgetItem);
            m_table->setItem(r, ColDelay, new QTableWidgetItem);
            auto* clsBox = new QComboBox(m_table);
            fillClassComboBox(clsBox, QStringLiteral("Error"));
            m_table->setCellWidget(r, ColClass, clsBox);
            connect(clsBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                    [this](int) { if (!m_loading) collectAndEmit(); });
            auto* grpBox = new QComboBox(m_table);
            fillGroupComboBox(grpBox, QString());
            m_table->setCellWidget(r, ColGroup, grpBox);
            connect(grpBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                    [this](int) { if (!m_loading) collectAndEmit(); });
            auto* parBox = new QComboBox(m_table);
            fillParentComboBox(parBox, r, QString());
            m_table->setCellWidget(r, ColParent, parBox);
            connect(parBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
                    [this](int) { if (!m_loading) collectAndEmit(); });
            m_table->setItem(r, ColDeactivation, new QTableWidgetItem);
            m_table->setItem(r, ColMessage, new QTableWidgetItem);
            m_table->setItem(r, ColLimitHigh, new QTableWidgetItem);
            m_table->setItem(r, ColMinPending, new QTableWidgetItem);
            m_table->setItem(r, ColLatchVars, new QTableWidgetItem);
            ++added;
        } else {
            ++updated;
        }

        m_table->item(r, ColEnabled)->setCheckState(enabled ? Qt::Checked : Qt::Unchecked);
        m_table->item(r, ColName)->setText(name);
        m_table->item(r, ColName)->setData(Qt::UserRole + 10, name);
        m_table->item(r, ColVar)->setText(at(2));
        if (auto* kindBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColKind))) {
            const int ki = kindBox->findData(static_cast<int>(kind));
            if (ki >= 0) kindBox->setCurrentIndex(ki);
        }
        m_table->item(r, ColLimit)->setText(at(4).isEmpty() ? QStringLiteral("0") : at(4));
        m_table->item(r, ColDeadband)->setText(at(5).isEmpty() ? QStringLiteral("0") : at(5));
        m_table->item(r, ColDelay)->setText(at(6).isEmpty() ? QStringLiteral("0") : at(6));
        if (auto* clsBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColClass))) {
            const QString c = at(7);
            fillClassComboBox(clsBox, c.isEmpty() ? QStringLiteral("Error") : c);
        }
        if (auto* grpBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, ColGroup))) {
            fillGroupComboBox(grpBox, at(8));
        }
        m_table->item(r, ColDeactivation)->setText(at(10));
        m_table->item(r, ColMessage)->setText(at(11));
        m_table->item(r, ColLimitHigh)->setText(at(12).isEmpty() ? QStringLiteral("0") : at(12));
        m_table->item(r, ColMinPending)->setText(at(13).isEmpty() ? QStringLiteral("0") : at(13));
        m_table->item(r, ColLatchVars)->setText(at(14));
    }
    refreshParentComboBoxes();
    // Apply parent selections after all rows exist
    for (std::size_t i = startIdx; i < rows.size(); ++i) {
        const QStringList& cols = rows[i];
        if (cols.size() <= 9) continue;
        const QString name = cols[1].trimmed();
        const QString parent = cols[9].trimmed();
        if (name.isEmpty()) continue;
        for (int row = 0; row < m_table->rowCount(); ++row) {
            if (m_table->item(row, ColName) &&
                m_table->item(row, ColName)->text().trimmed().compare(name, Qt::CaseInsensitive) == 0) {
                if (auto* parBox = qobject_cast<QComboBox*>(m_table->cellWidget(row, ColParent))) {
                    const int pi = parBox->findData(parent);
                    parBox->setCurrentIndex(pi >= 0 ? pi : 0);
                }
                break;
            }
        }
    }
    m_loading = false;
    collectAndEmit();
    setStatus(tr("CSV 导入完成：新增 %1 条，更新 %2 条").arg(added).arg(updated), false);
}

void AlarmConfigDialog::setStatus(const QString& text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color:#e06c6c;")
                                  : QStringLiteral("color:#6aa86a;"));
}
