#include "CrossRef.h"

#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QTableWidgetItem>
#include <QTableWidget>
#include <QVBoxLayout>

#include "VarDragTable.h"   // 拖变量入图（载荷约定与画布侧同源）
#include "VarScope.h"
#include "ladderapp/common/ProjectDoc.hpp"

CrossRefPane::CrossRefPane(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(6, 6, 6, 6);
    lay->setSpacing(4);

    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("按变量名或 POU 过滤…"));
    m_filter->setClearButtonEnabled(true);
    connect(m_filter, &QLineEdit::textChanged, this, [this] { fillTable(); });
    lay->addWidget(m_filter);

    // VarDragTable：把这一行的变量名拖到梯形图画布上（落成触点/线圈）——
    // 交叉引用表正是"想复用某个变量"的地方，拖过去比手打一遍靠谱。
    // 七列在这里就设好：表头是按列号写的，零列的表会让表头断言 "visual != -1"。
    auto* dragTable = new VarDragTable(this);
    dragTable->setColumnCount(7);
    dragTable->nameOfRow = [this](int row) {
        auto* it = m_table->item(row, 0);
        return it != nullptr ? it->text() : QString();
    };
    m_table = dragTable;
    m_table->setHorizontalHeaderLabels(
        {tr("变量"), tr("类型"), tr("声明于"), tr("引用所在 POU"), tr("语言"),
         tr("位置"), tr("摘录")});
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setColumnWidth(0, 160);
    m_table->setColumnWidth(1, 90);
    m_table->setColumnWidth(2, 120);
    m_table->setColumnWidth(3, 150);
    m_table->setColumnWidth(5, 130);
    m_table->horizontalHeader()->setStretchLastSection(true);
    lay->addWidget(m_table, 1);

    // 原始下标存在第 0 列的 UserRole 里：过滤之后表格行号与 m_hits 下标就不是一回事
    connect(m_table, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        const QTableWidgetItem* it = m_table->item(row, 0);
        if (it == nullptr) return;
        const QVariant v = it->data(Qt::UserRole);
        if (!v.isValid()) return;
        const CrossRefHit& h = m_hits.at(v.toInt());
        // LD 没有行号，定位信息走 element："rung" 或 "rung/容器下标链"（rung 1 基，
        // 与编译诊断那一侧的元素字段同一口径）。其它语言该字段为空。
        QString elem;
        if (h.rung >= 0) {
            elem = QString::number(h.rung + 1);
            if (!h.ldPath.isEmpty()) elem += QLatin1Char('/') + h.ldPath;
        }
        emit jumpRequested(h.pou, h.line, elem);
    });

    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("hintLabel"));
    m_summary->setWordWrap(true);
    lay->addWidget(m_summary);
}

void CrossRefPane::Rebuild(const ladderapp::ProjectDoc& doc, const VarScope& scope)
{
    m_hits = BuildCrossIndex(doc, scope);
    fillTable();
}

void CrossRefPane::FocusVariable(const QString& name)
{
    m_filter->setText(name);
}

void CrossRefPane::fillTable()
{
    const QString f = m_filter->text().trimmed();
    int shown = 0;
    int vars = 0;
    QString lastName;
    m_table->setRowCount(0);
    for (int i = 0; i < m_hits.size(); ++i) {
        const CrossRefHit& h = m_hits[i];
        if (!f.isEmpty() && !h.var.contains(f, Qt::CaseInsensitive) &&
            !h.pou.contains(f, Qt::CaseInsensitive))
            continue;
        ++shown;
        if (h.var.compare(lastName, Qt::CaseInsensitive) != 0) {   // 变量数按去重计
            ++vars;
            lastName = h.var;
        }
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        auto* nameIt = new QTableWidgetItem(h.var);
        nameIt->setData(Qt::UserRole, i);
        m_table->setItem(row, 0, nameIt);
        m_table->setItem(row, 1, new QTableWidgetItem(h.varType));
        m_table->setItem(row, 2, new QTableWidgetItem(h.declaredBy));
        m_table->setItem(row, 3, new QTableWidgetItem(h.pou));
        m_table->setItem(row, 4, new QTableWidgetItem(h.lang));
        // 位置：文本语言给 行:列（可跳），图形语言给"梯级/节点/转换"（只能开页签）
        const bool jumpable = (h.line > 0);
        auto* posIt = new QTableWidgetItem(
            jumpable ? tr("%1:%2").arg(h.line).arg(h.col) : h.where);
        posIt->setToolTip(jumpable ? tr("双击跳到该处")
                                   : tr("图形语言：双击只打开 POU 页签，无法跳到具体位置"));
        m_table->setItem(row, 5, posIt);
        m_table->setItem(row, 6, new QTableWidgetItem(h.excerpt));
    }
    m_summary->setText(
        tr("共 %1 处引用 · %2 个变量%3。")
            .arg(shown)
            .arg(vars)
            .arg(f.isEmpty() ? QString() : tr("（已按“%1”过滤）").arg(f)) +
        tr("ST/IL 双击跳到行列；LD/FBD/SFC 是图形语言，只定位到梯级/节点/转换。"
           "实例成员（Inst.Q）按实例名计入，不展开到成员。"));
}
