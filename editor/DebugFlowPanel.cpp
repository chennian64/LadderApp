#include "DebugFlowPanel.h"

#include <QAction>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QToolButton>
#include <QVBoxLayout>

namespace {

QToolButton* MakeActionButton(QAction* act, const QString& objName, QWidget* parent)
{
    auto* btn = new QToolButton(parent);
    btn->setObjectName(objName);
    btn->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    btn->setAutoRaise(false);
    btn->setMinimumHeight(28);
    if (act != nullptr) {
        btn->setDefaultAction(act);
    } else {
        btn->setEnabled(false);
    }
    return btn;
}

} // namespace

DebugFlowPanel::DebugFlowPanel(const DebugFlowActions& actions, QWidget* parent)
    : QWidget(parent)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(6, 6, 6, 6);
    root->setSpacing(6);

    // 顶部状态条：运行态徽章 + 位置/周期 + 断点计数
    auto* statusRow = new QHBoxLayout;
    m_stateBadge = new QLabel(this);
    m_stateBadge->setObjectName(QStringLiteral("flowStateBadge"));
    m_stateBadge->setAlignment(Qt::AlignCenter);
    m_stateBadge->setMinimumWidth(110);

    m_locationLabel = new QLabel(this);
    m_locationLabel->setObjectName(QStringLiteral("flowLocationLabel"));
    m_locationLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    m_bpCountLabel = new QLabel(this);
    m_bpCountLabel->setObjectName(QStringLiteral("flowBpCountLabel"));

    statusRow->addWidget(m_stateBadge);
    statusRow->addWidget(m_locationLabel, 1);
    statusRow->addWidget(m_bpCountLabel);
    root->addLayout(statusRow);

    // 流程控制按钮组
    auto* flowBox = new QGroupBox(tr("流程控制"), this);
    auto* flowRow = new QHBoxLayout(flowBox);
    flowRow->setContentsMargins(6, 6, 6, 6);
    flowRow->setSpacing(6);
    flowRow->addWidget(MakeActionButton(actions.start, QStringLiteral("flowStartBtn"), flowBox));
    flowRow->addWidget(MakeActionButton(actions.cont, QStringLiteral("flowContinueBtn"), flowBox));
    flowRow->addWidget(MakeActionButton(actions.stepCycle, QStringLiteral("flowStepCycleBtn"), flowBox));
    flowRow->addWidget(MakeActionButton(actions.stepLine, QStringLiteral("flowStepLineBtn"), flowBox));
    flowRow->addWidget(MakeActionButton(actions.runToCursor, QStringLiteral("flowRunToCursorBtn"), flowBox));
    flowRow->addWidget(MakeActionButton(actions.stop, QStringLiteral("flowStopBtn"), flowBox));
    flowRow->addStretch();
    root->addWidget(flowBox);

    // 断点与在线值快捷组
    auto* auxBox = new QGroupBox(tr("断点与在线值"), this);
    auto* auxRow = new QHBoxLayout(auxBox);
    auxRow->setContentsMargins(6, 6, 6, 6);
    auxRow->setSpacing(6);
    auxRow->addWidget(MakeActionButton(actions.bpToggle, QStringLiteral("flowBpToggleBtn"), auxBox));
    auxRow->addWidget(MakeActionButton(actions.bpDisable, QStringLiteral("flowBpDisableBtn"), auxBox));
    auxRow->addWidget(MakeActionButton(actions.writeVal, QStringLiteral("flowWriteValBtn"), auxBox));
    auxRow->addWidget(MakeActionButton(actions.forceVal, QStringLiteral("flowForceValBtn"), auxBox));
    auxRow->addStretch();
    root->addWidget(auxBox);

    root->addStretch();
    UpdateState(DebugFlowState{});
}

void DebugFlowPanel::UpdateState(const DebugFlowState& st)
{
    QString badgeText;
    QString badgeStyle;
    if (!st.active) {
        badgeText = tr("未启动");
        badgeStyle = QStringLiteral("padding:2px 8px;border-radius:3px;background:#555;color:#fff;");
    } else if (st.nativeBlocked) {
        badgeText = tr("原生后端（禁单步）");
        badgeStyle = QStringLiteral("padding:2px 8px;border-radius:3px;background:#c9302c;color:#fff;");
    } else if (st.paused) {
        badgeText = st.remote ? tr("远程暂停") : tr("断点暂停");
        badgeStyle = QStringLiteral("padding:2px 8px;border-radius:3px;background:#ec971f;color:#fff;");
    } else if (st.remote) {
        badgeText = tr("远程调试运行中");
        badgeStyle = QStringLiteral("padding:2px 8px;border-radius:3px;background:#286090;color:#fff;");
    } else {
        badgeText = tr("本机仿真运行中");
        badgeStyle = QStringLiteral("padding:2px 8px;border-radius:3px;background:#2e8540;color:#fff;");
    }
    m_stateBadge->setText(badgeText);
    m_stateBadge->setStyleSheet(badgeStyle);

    QString locText = tr("周期 #%1").arg(st.cycle);
    if (!st.location.trimmed().isEmpty()) {
        locText += QStringLiteral("  |  ") + st.location.trimmed();
    }
    m_locationLabel->setText(locText);
    m_bpCountLabel->setText(tr("断点：%1 个").arg(st.bpCount));
}
