#include "LocalHsioPanel.h"
#include "Theme.h"

#include "ladderapp/common/LocalHsioSim.hpp"

#include <QCheckBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QListWidget>
#include <QRadioButton>
#include <QSpinBox>
#include <QStackedWidget>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

using ladderapp::LocalHsioConfig;
using ladderapp::LocalHsioSim;

namespace {
// 端子轨行：用途标注 + 端子名。被占用时用途换成"高速输入/PWM输出"并换主题色
// —— 端子占用关系是固定的（结构体注释），这里只把状态画出来。
// the "two" texts go through tr() and are passed by the caller (QString); no local fromUtf8 anymore.
QString RailText(bool claimed, const QString& general, const QString& claimedText,
                 const QString& name)
{
    return QStringLiteral("%1  ——  %2")
        .arg(claimed ? claimedText : general, name);
}

QString RailAccentStyle()
{
    return QStringLiteral("color:%1; font-weight:bold;")
        .arg(ladderapp::SemanticHex(ladderapp::SemanticRole::Warning));
}
QString OnStyle()
{
    return QStringLiteral("color:%1; font-weight:bold;")
        .arg(ladderapp::SemanticHex(ladderapp::SemanticRole::Success));
}
QString OffStyle()
{
    return QStringLiteral("color:%1;")
        .arg(ladderapp::SemanticHex(ladderapp::SemanticRole::Muted));
}

// 状态值 -> TRUE/FALSE 文本（GX 的位监视口径）
QString BitText(bool on) { return on ? QStringLiteral("TRUE") : QStringLiteral("FALSE"); }
}  // namespace

LocalHsioPanel::LocalHsioPanel(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void LocalHsioPanel::buildUi()
{
    // ---- 左侧导航 ----
    m_nav = new QListWidget(this);
    m_nav->setFixedWidth(150);
    m_nav->addItem(tr("基本配置"));
    m_nav->addItem(tr("I/O映射"));
    m_nav->addItem(tr("IEC对象"));
    m_nav->addItem(tr("状态"));
    m_nav->addItem(tr("信息"));
    m_nav->setCurrentRow(0);

    m_stack = new QStackedWidget(this);
    m_stack->addWidget(buildBasicPage());
    m_stack->addWidget(buildMapPage());
    m_stack->addWidget(buildIecPage());
    m_stack->addWidget(buildStatusPage());
    m_stack->addWidget(buildStubPage(
        tr("信息"),
        tr("本地高速IO：CPU 本体端子 X0–X7（输入）/ Y0–Y3（输出）。\n"
           "组态随工程文件 localHsio 段保存；全缺省时不写该段。\n"
           "高速通道的运行期仿真只在编辑器调试会话内有效（状态页可启停）。")));

    auto* lay = new QHBoxLayout(this);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->addWidget(m_nav);
    lay->addWidget(m_stack, 1);

    connect(m_nav, &QListWidget::currentRowChanged,
            m_stack, &QStackedWidget::setCurrentIndex);
}

QWidget* LocalHsioPanel::buildBasicPage()
{
    auto* page = new QWidget(this);
    auto* row = new QHBoxLayout(page);   // X 轨 | 中部参数 | PWM+Y 轨
    row->setSpacing(14);

    // ---- 输入端子轨 X0..X7 ----
    auto* xCol = new QVBoxLayout;
    xCol->setSpacing(10);
    for (int i = 0; i < LocalHsioConfig::kXCount; ++i) {
        m_xRail[i] = new QLabel(page);
        xCol->addWidget(m_xRail[i]);
    }
    xCol->addStretch(1);
    row->addLayout(xCol);

    // ---- 中部：高速计数器 / 滤波 / 停止后输出 ----
    auto* mid = new QVBoxLayout;
    mid->setSpacing(10);

    auto* hscBox = new QGroupBox(tr("高速计数器"), page);
    auto* hscLay = new QVBoxLayout(hscBox);
    for (int i = 0; i < LocalHsioConfig::kHscCount; ++i) {
        m_hsc[i] = new QCheckBox(tr("计数器 %1").arg(i), hscBox);
        m_hsc[i]->setToolTip(tr("使能后占用输入端子 X%1（按高速输入滤波采样）").arg(i));
        hscLay->addWidget(m_hsc[i]);
        connect(m_hsc[i], &QCheckBox::toggled, this, [this] {
            if (!m_loading) {
                refreshTerminals();
                emit changed();
            }
        });
    }
    mid->addWidget(hscBox);

    auto* filtBox = new QGroupBox(tr("X0 - X7 输入滤波参数"), page);
    auto* filtForm = new QFormLayout(filtBox);
    m_generalFilter = new QSpinBox(filtBox);
    m_generalFilter->setRange(0, 1000);
    m_generalFilter->setSuffix(tr(" ms"));
    m_hsFilter = new QSpinBox(filtBox);
    m_hsFilter->setRange(0, 1000);
    // 高速输入的滤波档位以 200ns 为一档（GX 同口径）：显示"1  200ns"两段
    m_hsFilter->setSuffix(tr(" × 200ns"));
    filtForm->addRow(tr("一般输入："), m_generalFilter);
    filtForm->addRow(tr("高速输入："), m_hsFilter);
    connect(m_generalFilter, &QSpinBox::valueChanged, this,
            [this](int) { if (!m_loading) emit changed(); });
    connect(m_hsFilter, &QSpinBox::valueChanged, this,
            [this](int) { if (!m_loading) emit changed(); });
    mid->addWidget(filtBox);

    auto* stopBox = new QGroupBox(tr("PLC停止后输出状态"), page);
    auto* stopLay = new QVBoxLayout(stopBox);
    m_holdOnStop = new QRadioButton(tr("输出保持"), stopBox);
    m_presetOnStop = new QRadioButton(tr("输出预设值"), stopBox);
    stopLay->addWidget(m_holdOnStop);
    stopLay->addWidget(m_presetOnStop);
    auto* presetRow = new QHBoxLayout;
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i) {
        m_yPreset[i] = new QCheckBox(tr("Y%1 ON").arg(i), stopBox);
        m_yPreset[i]->setToolTip(tr("停止时 Y%1 的预设电平（勾 = ON）").arg(i));
        presetRow->addWidget(m_yPreset[i]);
        connect(m_yPreset[i], &QCheckBox::toggled, this, [this](bool) {
            if (!m_loading) emit changed();
        });
    }
    presetRow->addStretch(1);
    stopLay->addLayout(presetRow);
    // 只有"输出预设值"被选中时预设行才有意义：保持态下置灰，免得勾了没生效
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i)
        m_yPreset[i]->setEnabled(false);
    connect(m_holdOnStop, &QRadioButton::toggled, this, [this](bool hold) {
        for (int i = 0; i < LocalHsioConfig::kYCount; ++i)
            m_yPreset[i]->setEnabled(!hold);
        if (!m_loading) emit changed();
    });
    mid->addWidget(stopBox);
    mid->addStretch(1);
    row->addLayout(mid, 1);

    // ---- PWM 输出（频率/占空比）+ 输出端子轨 Y0..Y3 ----
    auto* pwmBox = new QGroupBox(tr("PWM输出"), page);
    auto* pwmLay = new QVBoxLayout(pwmBox);
    for (int j = 0; j < LocalHsioConfig::kPwmCount; ++j) {
        const int y = LocalHsioConfig::kPwmOutput[j];
        m_pwm[j] = new QCheckBox(tr("Y%1").arg(y), pwmBox);
        m_pwm[j]->setToolTip(tr("在输出端子 Y%1 上使能 PWM 输出").arg(y));
        pwmLay->addWidget(m_pwm[j]);

        auto* form = new QFormLayout;
        form->setContentsMargins(16, 0, 0, 0);
        m_pwmFreq[j] = new QSpinBox(pwmBox);
        m_pwmFreq[j]->setRange(LocalHsioConfig::kFreqMin, LocalHsioConfig::kFreqMax);
        m_pwmFreq[j]->setSuffix(tr(" Hz"));
        m_pwmDuty[j] = new QSpinBox(pwmBox);
        m_pwmDuty[j]->setRange(LocalHsioConfig::kDutyMin, LocalHsioConfig::kDutyMax);
        m_pwmDuty[j]->setSuffix(tr(" %"));
        form->addRow(tr("频率："), m_pwmFreq[j]);
        form->addRow(tr("占空比："), m_pwmDuty[j]);
        pwmLay->addLayout(form);
        connect(m_pwm[j], &QCheckBox::toggled, this, [this, j] {
            if (!m_loading) {
                refreshTerminals();
                refreshPwmParams();
                emit changed();
            }
        });
        connect(m_pwmFreq[j], &QSpinBox::valueChanged, this,
                [this](int) { if (!m_loading) emit changed(); });
        connect(m_pwmDuty[j], &QSpinBox::valueChanged, this,
                [this](int) { if (!m_loading) emit changed(); });
    }
    auto* rightCol = new QVBoxLayout;
    rightCol->addWidget(pwmBox);
    auto* yCol = new QVBoxLayout;
    yCol->setSpacing(10);
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i) {
        m_yRail[i] = new QLabel(page);
        yCol->addWidget(m_yRail[i]);
    }
    yCol->addStretch(1);
    rightCol->addLayout(yCol);
    rightCol->addStretch(1);
    row->addLayout(rightCol);

    refreshTerminals();
    refreshPwmParams();
    return page;
}

// I/O映射页：CPU 本体端子与过程映像的固定对应关系（直线 1:1，结构体注释里的
// 约定）。只读表 —— 没有可组态的东西，列表本身就是全部内容。
QWidget* LocalHsioPanel::buildMapPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(12, 12, 12, 12);

    auto* note = new QLabel(
        tr("CPU 本体端子按直线 1:1 映射进过程映像（固定对应，不提供重映射）："), page);
    note->setWordWrap(true);
    lay->addWidget(note);

    auto* table = new QTableWidget(
        LocalHsioConfig::kXCount + LocalHsioConfig::kYCount, 3, page);
    table->setHorizontalHeaderLabels({tr("端子"), tr("过程映像地址"), tr("方向")});
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    int r = 0;
    for (int i = 0; i < LocalHsioConfig::kXCount; ++i, ++r) {
        table->setItem(r, 0, new QTableWidgetItem(tr("X%1").arg(i)));
        table->setItem(r, 1, new QTableWidgetItem(QStringLiteral("%%IX0.%1").arg(i)));
        table->setItem(r, 2, new QTableWidgetItem(tr("输入")));
    }
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i, ++r) {
        table->setItem(r, 0, new QTableWidgetItem(tr("Y%1").arg(i)));
        table->setItem(r, 1, new QTableWidgetItem(QStringLiteral("%%QX0.%1").arg(i)));
        table->setItem(r, 2, new QTableWidgetItem(tr("输出")));
    }
    table->resizeColumnsToContents();
    lay->addWidget(table);
    return page;
}

// IEC对象页：使能通道派生的 IEC 变量清单。名字是固定派生规则（HSC 通道 i 的
// 当前值 = HSCi_CVNT…），调试会话把 HSC 当前值按这个名字写进变量快照，监视表
// /声明区因此能直接看到高速计数器的值 —— 表里同时给出每个名字的说明。
QWidget* LocalHsioPanel::buildIecPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(12, 12, 12, 12);

    auto* note = new QLabel(
        tr("使能的高速通道按固定规则派生以下 IEC 变量（调试会话中随状态页刷新，"
           "可在监视表查看）："), page);
    note->setWordWrap(true);
    lay->addWidget(note);

    auto* table = new QTableWidget(page);
    table->setColumnCount(3);
    table->setHorizontalHeaderLabels({tr("变量"), tr("类型"), tr("说明")});
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    auto addRow = [table](const QString& name, const QString& type,
                          const QString& desc) {
        const int r = table->rowCount();
        table->insertRow(r);
        table->setItem(r, 0, new QTableWidgetItem(name));
        table->setItem(r, 1, new QTableWidgetItem(type));
        table->setItem(r, 2, new QTableWidgetItem(desc));
    };
    for (int ch = 0; ch < LocalHsioConfig::kHscCount; ++ch) {
        if (!m_hsc[ch]->isChecked()) continue;
        addRow(tr("HSC%1_CVNT").arg(ch), QStringLiteral("DINT"),
               tr("计数器 %1 当前值（X%2 输入的沿计数）").arg(ch).arg(ch));
        addRow(tr("HSC%1_RISE").arg(ch), QStringLiteral("DINT"),
               tr("计数器 %1 上升沿计数").arg(ch));
        addRow(tr("HSC%1_FALL").arg(ch), QStringLiteral("DINT"),
               tr("计数器 %1 下降沿计数").arg(ch));
    }
    for (int j = 0; j < LocalHsioConfig::kPwmCount; ++j) {
        const int y = LocalHsioConfig::kPwmOutput[j];
        if (!m_pwm[j]->isChecked()) continue;
        addRow(tr("PWM%1_FREQ").arg(j), QStringLiteral("INT"),
               tr("PWM %1 输出频率（组态于基本配置页）").arg(j));
        addRow(tr("PWM%1_DUTY").arg(j), QStringLiteral("INT"),
               tr("PWM %1 占空比 %（组态于基本配置页）").arg(j));
        addRow(tr("PWM%1_OUT").arg(j), QStringLiteral("BOOL"),
               tr("PWM %1 当前波形电平（输出端子 Y%1）").arg(y));
    }
    if (table->rowCount() == 0) {
        auto* empty = new QLabel(tr("（没有使能任何高速通道）"), page);
        lay->addWidget(empty);
    }
    table->resizeColumnsToContents();
    lay->addWidget(table);
    lay->addStretch(1);
    return page;
}

// 状态页：仿真运行开关 + X 拨钮（预置输入电平）+ 通道实时值。
// 数据源是宿主推进的 LocalHsioSim；没挂句柄（未调试）显示"未连接"。
QWidget* LocalHsioPanel::buildStatusPage()
{
    auto* page = new QWidget(this);
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(12, 12, 12, 12);
    lay->setSpacing(10);

    // ---- 运行开关行 ----
    auto* runRow = new QHBoxLayout;
    m_runBtn = new QToolButton(page);
    m_runBtn->setText(tr("RUN"));
    m_runBtn->setCheckable(true);
    m_runBtn->setToolTip(tr("启动/停止本地高速IO仿真（仅在编辑器调试会话内有效）"));
    runRow->addWidget(m_runBtn);
    m_runState = new QLabel(tr("未连接（启动调试会话后可用）"), page);
    runRow->addWidget(m_runState, 1);
    lay->addLayout(runRow);

    // ---- X 拨钮（输入电平预置）----
    auto* xBox = new QGroupBox(tr("输入端子"), page);
    auto* xLay = new QHBoxLayout(xBox);
    for (int i = 0; i < LocalHsioConfig::kXCount; ++i) {
        auto* col = new QVBoxLayout;
        m_xToggle[i] = new QCheckBox(tr("X%1").arg(i), xBox);
        m_xToggle[i]->setToolTip(tr("预置 X%1 的输入电平（调试会话中写入 %I 映像，"
                                    "高速计数器由此计沿）").arg(i));
        col->addWidget(m_xToggle[i]);
        m_xState[i] = new QLabel(xBox);
        col->addWidget(m_xState[i]);
        xLay->addLayout(col);
        connect(m_xToggle[i], &QCheckBox::toggled, this, [this, i](bool on) {
            if (m_sim != nullptr) m_sim->FeedX(i, on);
            RefreshStatus();
        });
    }
    lay->addWidget(xBox);

    // ---- 高速计数器实时值 ----
    auto* hscBox = new QGroupBox(tr("高速计数器"), page);
    auto* hscForm = new QFormLayout(hscBox);
    for (int ch = 0; ch < LocalHsioConfig::kHscCount; ++ch) {
        auto* rowLay = new QHBoxLayout;
        m_hscCount[ch] = new QLabel(QStringLiteral("0"), hscBox);
        m_hscCount[ch]->setMinimumWidth(90);
        m_hscRise[ch] = new QLabel(hscBox);
        m_hscFall[ch] = new QLabel(hscBox);
        rowLay->addWidget(m_hscCount[ch]);
        rowLay->addWidget(m_hscRise[ch]);
        rowLay->addWidget(m_hscFall[ch]);
        rowLay->addStretch(1);
        hscForm->addRow(tr("计数器 %1（X%2）：").arg(ch).arg(ch), rowLay);
    }
    lay->addWidget(hscBox);

    // ---- PWM / 输出端子实时值 ----
    auto* yBox = new QGroupBox(tr("输出端子"), page);
    auto* yForm = new QFormLayout(yBox);
    for (int j = 0; j < LocalHsioConfig::kPwmCount; ++j) {
        m_pwmState[j] = new QLabel(yBox);
        yForm->addRow(tr("PWM %1（Y%2）：").arg(j)
                          .arg(LocalHsioConfig::kPwmOutput[j]), m_pwmState[j]);
    }
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i) {
        m_yState[i] = new QLabel(yBox);
        yForm->addRow(tr("Y%1：").arg(i), m_yState[i]);
    }
    lay->addWidget(yBox);
    lay->addStretch(1);

    connect(m_runBtn, &QToolButton::toggled, this, [this](bool on) {
        m_runBtn->setText(on ? QStringLiteral("STOP") : QStringLiteral("RUN"));
        emit runToggled(on);
        RefreshStatus();
    });
    return page;
}

QWidget* LocalHsioPanel::buildStubPage(const QString& title,
                                       const QString& text) const
{
    auto* page = new QWidget;
    auto* lay = new QVBoxLayout(page);
    lay->setContentsMargins(12, 12, 12, 12);
    auto* t = new QLabel(title, page);
    t->setStyleSheet(QStringLiteral("font-weight:bold;"));
    lay->addWidget(t);
    auto* body = new QLabel(text, page);
    body->setWordWrap(true);
    lay->addWidget(body);
    lay->addStretch(1);
    return page;
}

void LocalHsioPanel::refreshTerminals()
{
    // 占用关系只看勾选态：勾了就是占用，端子轨跟着换标注（Load 后也会重跑一遍，
    // 所以 m_cfg 之类的基线不需要 —— Result/Load 直接走控件）
    for (int i = 0; i < LocalHsioConfig::kXCount; ++i) {
        const bool hs = i < LocalHsioConfig::kHscCount && m_hsc[i]->isChecked();
        m_xRail[i]->setText(RailText(hs, QObject::tr("一般输入"), QObject::tr("高速输入"),
                                     tr("X%1").arg(i)));
        m_xRail[i]->setStyleSheet(hs ? RailAccentStyle() : QString());
    }
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i) {
        const bool pwm =
            (i == LocalHsioConfig::kPwmOutput[0] && m_pwm[0]->isChecked()) ||
            (i == LocalHsioConfig::kPwmOutput[1] && m_pwm[1]->isChecked());
        m_yRail[i]->setText(RailText(pwm, QObject::tr("一般输出"), QObject::tr("PWM输出"),
                                     tr("Y%1").arg(i)));
        m_yRail[i]->setStyleSheet(pwm ? RailAccentStyle() : QString());
    }
}

void LocalHsioPanel::refreshPwmParams()
{
    for (int j = 0; j < LocalHsioConfig::kPwmCount; ++j) {
        const bool on = m_pwm[j]->isChecked();
        m_pwmFreq[j]->setEnabled(on);
        m_pwmDuty[j]->setEnabled(on);
    }
}

void LocalHsioPanel::rebuildStatusRows()
{
    // 占用端子的通道行常显，其余置灰 —— 与基本配置页的勾选一致
    for (int ch = 0; ch < LocalHsioConfig::kHscCount; ++ch) {
        const bool on = m_hsc[ch]->isChecked();
        m_hscCount[ch]->setEnabled(on);
        m_hscRise[ch]->setEnabled(on);
        m_hscFall[ch]->setEnabled(on);
    }
}

void LocalHsioPanel::RefreshStatus()
{
    if (m_sim == nullptr) {
        m_runState->setText(tr("未连接（启动调试会话后可用）"));
        return;
    }
    m_runState->setText(m_sim->Running()
                            ? tr("RUN：高速计数 / PWM 波形按基本配置页的组态运行")
                            : tr("STOP：计数值冻结，输出端子按停止组态"));
    // 输入端子：拨钮电平 + 当前读数（拨钮写进仿真器，这里回读展示一致）
    for (int i = 0; i < LocalHsioConfig::kXCount; ++i) {
        const bool on = m_sim->X(i);
        m_xState[i]->setText(BitText(on));
        m_xState[i]->setStyleSheet(on ? OnStyle() : OffStyle());
    }
    // 高速计数器
    for (int ch = 0; ch < LocalHsioConfig::kHscCount; ++ch) {
        m_hscCount[ch]->setText(tr("当前值 %1").arg(m_sim->Count(ch)));
        m_hscRise[ch]->setText(tr("升沿 %1").arg(m_sim->Rises(ch)));
        m_hscFall[ch]->setText(tr("降沿 %1").arg(m_sim->Falls(ch)));
    }
    // PWM
    for (int j = 0; j < LocalHsioConfig::kPwmCount; ++j) {
        const int y = LocalHsioConfig::kPwmOutput[j];
        if (m_sim->Config().pwm[j]) {
            m_pwmState[j]->setText(tr("波形 %1（频率 %2 Hz · 占空比 %3%）")
                                       .arg(BitText(m_sim->Y(y)))
                                       .arg(m_sim->Config().pwmFreq[j])
                                       .arg(m_sim->Config().pwmDuty[j]));
        } else {
            m_pwmState[j]->setText(tr("未使能"));
        }
    }
    // 输出端子电平（含停机态）
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i) {
        m_yState[i]->setText(BitText(m_sim->Y(i)));
        m_yState[i]->setStyleSheet(m_sim->Y(i) ? OnStyle() : OffStyle());
    }
    rebuildStatusRows();
}

void LocalHsioPanel::Load(const LocalHsioConfig& cfg)
{
    m_loading = true;
    for (int i = 0; i < LocalHsioConfig::kHscCount; ++i)
        m_hsc[i]->setChecked(cfg.hsc[i]);
    for (int i = 0; i < LocalHsioConfig::kPwmCount; ++i) {
        m_pwm[i]->setChecked(cfg.pwm[i]);
        m_pwmFreq[i]->setValue(cfg.pwmFreq[i]);
        m_pwmDuty[i]->setValue(cfg.pwmDuty[i]);
    }
    m_generalFilter->setValue(cfg.generalFilterMs);
    m_hsFilter->setValue(cfg.highSpeedFilterNs200);
    (cfg.holdOnStop ? m_holdOnStop : m_presetOnStop)->setChecked(true);
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i) {
        m_yPreset[i]->setChecked(cfg.yPreset[i]);
        m_yPreset[i]->setEnabled(!cfg.holdOnStop);   // 保持态下预设行置灰
    }
    m_loading = false;
    refreshTerminals();
    refreshPwmParams();
}

LocalHsioConfig LocalHsioPanel::Result() const
{
    LocalHsioConfig out;
    for (int i = 0; i < LocalHsioConfig::kHscCount; ++i)
        out.hsc[i] = m_hsc[i]->isChecked();
    for (int i = 0; i < LocalHsioConfig::kPwmCount; ++i) {
        out.pwm[i] = m_pwm[i]->isChecked();
        out.pwmFreq[i] = m_pwmFreq[i]->value();
        out.pwmDuty[i] = m_pwmDuty[i]->value();
    }
    out.generalFilterMs = m_generalFilter->value();
    out.highSpeedFilterNs200 = m_hsFilter->value();
    out.holdOnStop = m_holdOnStop->isChecked();
    for (int i = 0; i < LocalHsioConfig::kYCount; ++i)
        out.yPreset[i] = m_yPreset[i]->isChecked();
    return out;
}
