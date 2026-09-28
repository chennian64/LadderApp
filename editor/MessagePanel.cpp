#include "MessagePanel.h"

#include <QHeaderView>

namespace {
const int kRolePou = Qt::UserRole;
const int kRoleLine = Qt::UserRole + 1;
}

MessagePanel::MessagePanel(QWidget* parent) : QTreeWidget(parent)
{
    setColumnCount(2);
    setHeaderHidden(true);
    setRootIsDecorated(false);
    setUniformRowHeights(true);
    setSelectionMode(QAbstractItemView::SingleSelection);
    setFrameShape(QFrame::NoFrame);
    // 消息列自适应、图标列固定（否则长消息会把严重度图标挤出可视区）
    header()->setSectionResizeMode(0, QHeaderView::Stretch);
    header()->setSectionResizeMode(1, QHeaderView::Fixed);
    setColumnWidth(1, 28);
    connect(this, &QTreeWidget::itemDoubleClicked, this,
            [this](QTreeWidgetItem* it, int) {
        if (it == nullptr) return;
        const QString pou = it->data(0, kRolePou).toString();
        const int line = it->data(0, kRoleLine).toInt();
        if (!pou.isEmpty() && line > 0)
            emit jumpRequested(pou, line);
    });
}

void MessagePanel::AddMessage(Severity sev, const QString& text, const QString& pou,
                              int line)
{
    auto* it = new QTreeWidgetItem(this);
    it->setText(0, text);
    // 分级色按当前主题取：暗色用粉彩亮色，浅色用加深的对比色
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    const QColor color = sev == Error ? (dark ? QColor(0xf1, 0x6b, 0x6b)
                                              : QColor(0xc4, 0x31, 0x4b))
                       : sev == Warning ? (dark ? QColor(0xe5, 0xc0, 0x7b)
                                                : QColor(0xb0, 0x6e, 0x00))
                                        : (dark ? QColor(0x7b, 0xc8, 0xe5)
                                                : QColor(0x00, 0x5a, 0x9e));
    it->setForeground(0, color);
    const QString icon = sev == Error ? QStringLiteral("✖")
                       : sev == Warning ? QStringLiteral("▲")
                                        : QStringLiteral("ℹ");
    it->setText(1, icon);
    it->setForeground(1, color);
    it->setTextAlignment(1, Qt::AlignCenter);
    it->setData(0, kRolePou, pou);
    it->setData(0, kRoleLine, line);
    scrollToBottom();
}

void MessagePanel::Clear()
{
    clear();
}
