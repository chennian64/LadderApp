#include "MessagePanel.h"

#include "DiagI18n.h"

#include <QHeaderView>

namespace {
const int kRolePou = Qt::UserRole;
const int kRoleLine = Qt::UserRole + 1;
const int kRoleElement = Qt::UserRole + 2;   // SFC 画布元素 id
const int kRoleSev = Qt::UserRole + 3;       // Severity（统计条数用，不靠图标字符认）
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
        const QString element = it->data(0, kRoleElement).toString();
        // SFC 的诊断行号恒 0，靠 element 定位到画布图元
        if (!pou.isEmpty() && (line > 0 || !element.isEmpty()))
            emit jumpRequested(pou, line, element);
    });
}

bool MessagePanel::navigable(int i) const
{
    QTreeWidgetItem* it = topLevelItem(i);
    if (it == nullptr) return false;
    const QString pou = it->data(0, kRolePou).toString();
    // 判据与上面的双击跳转保持一致：没有 POU 归属的消息（"运行已停止"这类
    // 全局提示）F4 走到它身上只会原地不动，所以直接跳过
    return !pou.isEmpty() &&
           (it->data(0, kRoleLine).toInt() > 0 ||
            !it->data(0, kRoleElement).toString().isEmpty());
}

bool MessagePanel::StepToNext(bool backward)
{
    const int n = topLevelItemCount();
    int step = backward ? -1 : 1;
    // 从"游标之后"开始找；游标无效时正向从首条、反向从末条起
    int i = m_navRow < 0 || m_navRow >= n ? (backward ? n : -1) : m_navRow;
    for (int k = 0; k < n; ++k) {
        i += step;
        if (i < 0) i = n - 1;
        else if (i >= n) i = 0;
        if (!navigable(i)) continue;
        QTreeWidgetItem* it = topLevelItem(i);
        m_navRow = i;
        setCurrentItem(it);
        scrollToItem(it, QAbstractItemView::PositionAtCenter);
        emit jumpRequested(it->data(0, kRolePou).toString(),
                           it->data(0, kRoleLine).toInt(),
                           it->data(0, kRoleElement).toString());
        return true;
    }
    return false;
}

void MessagePanel::AddMessage(Severity sev, const QString& text, const QString& pou,
                              int line, const QString& element)
{
    // Display-side English (i18n plan B): concatenated CJK diagnostics without a Qt base are replaced
    // here; en mode substitutes phrase by phrase, zh mode passes DiagI18n's empty table through
    // (identity, zero impact).
    const QString shown = DiagI18n::Translate(text);
    auto* it = new QTreeWidgetItem(this);
    it->setText(0, shown);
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
    it->setData(0, kRoleElement, element);
    it->setData(0, kRoleSev, int(sev));
    scrollToBottom();
}

int MessagePanel::CountBySeverity(Severity sev) const
{
    int n = 0;
    for (int i = 0; i < topLevelItemCount(); ++i) {
        QTreeWidgetItem* it = topLevelItem(i);
        if (it != nullptr && it->data(0, kRoleSev).toInt() == int(sev)) ++n;
    }
    return n;
}

void MessagePanel::Clear()
{
    clear();
    m_navRow = -1;   // 列表空了，F4 游标必须回零，否则下次从旧行号起走
}
