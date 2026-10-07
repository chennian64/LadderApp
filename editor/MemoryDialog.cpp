#include "MemoryDialog.h"

#include <QHBoxLayout>
#include <QPushButton>
#include <QVBoxLayout>

#include "MemoryPanel.h"

using namespace ladderapp;

MemoryDialog::MemoryDialog(const ProjectDoc& doc, QWidget* parent,
                           const MemUsageReport* liveReport)
    : MDialog(parent)
{
    setWindowTitle(tr("记忆区"));
    // 六张卡的固有高度约 660px：默认给到 720 一屏放得下（矮窗口走卡片列滚动）
    resize(1040, 720);
    // 没有下限的话，用户把窗口往下拖时收缩量全部由右侧分配表吸收（卡片列在
    // QScrollArea 里自带竖向滚动），表格会被压到只剩几行且不出现滚动条。
    setMinimumSize(720, 420);

    m_panel = new MemoryPanel(this);
    m_panel->reload(doc, liveReport);
    connect(m_panel, &MemoryPanel::capacityChanged,
            this, &MemoryDialog::capacityChanged);
    connect(m_panel, &MemoryPanel::refreshRequested,
            this, &MemoryDialog::refreshRequested);

    auto* close = new QPushButton(tr("关闭"), this);
    close->setDefault(true);
    connect(close, &QPushButton::clicked, this, &QDialog::accept);
    auto* foot = new QHBoxLayout;
    foot->addStretch(1);
    foot->addWidget(close);

    auto* content = new QVBoxLayout;
    content->addWidget(m_panel, 1);
    content->addLayout(foot);
    setContentLayout(content);
}

const MemoryConfig& MemoryDialog::Result() const
{
    return m_panel->Result();
}

void MemoryDialog::Reload(const ProjectDoc& doc, const MemUsageReport* liveReport)
{
    m_panel->reload(doc, liveReport);
}
