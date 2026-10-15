#include "DiffView.h"

#include <QColor>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QTableWidgetItem>
#include <QVBoxLayout>

#include "MDialog.h"

namespace {

// Tints are applied with alpha so they read correctly over both the light and
// the dark palette base (the view paints them on top of the base brush).
QColor TintFor(int state)
{
    switch(state) {
    case diffcore::StateAdded:   return QColor(0, 160, 0, 56);
    case diffcore::StateDeleted: return QColor(210, 40, 40, 56);
    case diffcore::StateChanged: return QColor(220, 160, 0, 72);
    default:                     return QColor(0, 0, 0, 0);
    }
}

QString MarkerFor(int state)
{
    switch(state) {
    case diffcore::StateAdded:   return QStringLiteral("+");
    case diffcore::StateDeleted: return QStringLiteral("-");
    case diffcore::StateChanged: return QStringLiteral("~");
    default:                     return QString();
    }
}

}  // namespace

DiffView::DiffView(const diffcore::Result &result,
                   const QStringList &leftTexts,
                   const QStringList &rightTexts,
                   const QString &leftLabel,
                   const QString &rightLabel,
                   QWidget *parent)
    : QDialog(parent),
      m_result(result),
      m_leftTexts(leftTexts),
      m_rightTexts(rightTexts),
      m_leftLabel(leftLabel),
      m_rightLabel(rightLabel)
{
    setObjectName(QStringLiteral("diffView"));
    setWindowTitle(tr("差异对照 — %1 ↔ %2").arg(m_leftLabel, m_rightLabel));
    setAttribute(Qt::WA_DeleteOnClose, true);
    resize(900, 560);

    auto *root = new QVBoxLayout(this);

    m_table = new QTableWidget(static_cast<int>(m_result.rows.size()), 3, this);
    m_table->setObjectName(QStringLiteral("diffTable"));
    m_table->setHorizontalHeaderLabels(
        {QString(), m_leftLabel, m_rightLabel});
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::SingleSelection);
    m_table->horizontalHeader()->setStretchLastSection(true);
    m_table->setColumnWidth(0, 34);
    m_table->setColumnWidth(1, 420);
    root->addWidget(m_table, 1);

    for(int row = 0; row < rowCount(); ++row)
        refreshRow(row);

    auto *bar = new QHBoxLayout();
    m_summary = new QLabel(this);
    m_summary->setObjectName(QStringLiteral("diffSummary"));
    bar->addWidget(m_summary);
    bar->addStretch(1);

    m_prev = new QPushButton(tr("上一处差异"), this);
    m_prev->setObjectName(QStringLiteral("diffPrev"));
    m_next = new QPushButton(tr("下一处差异"), this);
    m_next->setObjectName(QStringLiteral("diffNext"));
    // Drill-down is opt-in: disabled until a detail provider is supplied.
    m_detail = new QPushButton(tr("详情…"), this);
    m_detail->setObjectName(QStringLiteral("diffDetail"));
    m_detail->setEnabled(false);
    auto *accept = new QPushButton(tr("接受"), this);
    accept->setObjectName(QStringLiteral("diffAccept"));
    auto *reject = new QPushButton(tr("拒绝"), this);
    reject->setObjectName(QStringLiteral("diffReject"));
    auto *close = new QPushButton(tr("关闭"), this);
    close->setObjectName(QStringLiteral("diffClose"));

    bar->addWidget(m_prev);
    bar->addWidget(m_next);
    bar->addWidget(m_detail);
    bar->addWidget(accept);
    bar->addWidget(reject);
    bar->addWidget(close);
    root->addLayout(bar);

    connect(m_next, &QPushButton::clicked, this, [this] { goNextDiff(); });
    connect(m_prev, &QPushButton::clicked, this, [this] { goPrevDiff(); });
    connect(m_detail, &QPushButton::clicked, this, [this] {
        if(!m_detailProvider) return;
        QDialog *d = m_detailProvider(currentRow());
        if(d == nullptr) return;
        MDialog::Exec(d);
    });
    connect(accept, &QPushButton::clicked, this, [this] { acceptRow(currentRow()); });
    connect(reject, &QPushButton::clicked, this, [this] { rejectRow(currentRow()); });
    connect(close, &QPushButton::clicked, this, &QDialog::close);

    refreshSummary();
    const int first = diffcore::FirstDiff(m_result);
    if(first >= 0) selectRow(first);
}

int DiffView::stateOfRow(int row) const
{
    if(row < 0 || row >= rowCount()) return -1;
    return static_cast<int>(m_result.rows[row].state);
}

int DiffView::currentRow() const
{
    return m_table != nullptr ? m_table->currentRow() : -1;
}

void DiffView::selectRow(int row)
{
    if(m_table == nullptr || row < 0 || row >= rowCount()) return;
    m_table->setCurrentCell(row, 1);
    m_table->scrollToItem(m_table->item(row, 1));
}

QString DiffView::summaryText() const
{
    return tr("新增 %1 · 删除 %2 · 修改 %3")
        .arg(m_result.additions)
        .arg(m_result.deletions)
        .arg(m_result.changes);
}

void DiffView::refreshSummary()
{
    if(m_summary == nullptr) return;
    if(m_result.diffCount() == 0)
        m_summary->setText(tr("两侧一致（%1 行）").arg(rowCount()));
    else
        m_summary->setText(tr("%1（共 %2 行）").arg(summaryText()).arg(rowCount()));
}

void DiffView::refreshRow(int row)
{
    if(m_table == nullptr || row < 0 || row >= rowCount()) return;
    const diffcore::Row &r = m_result.rows[row];

    auto *mark = new QTableWidgetItem(MarkerFor(r.state));
    mark->setTextAlignment(Qt::AlignCenter);
    mark->setBackground(TintFor(r.state));
    m_table->setItem(row, 0, mark);

    const QString lt = (r.left >= 0 && r.left < m_leftTexts.size())
                           ? m_leftTexts[r.left] : QString();
    const QString rt = (r.right >= 0 && r.right < m_rightTexts.size())
                           ? m_rightTexts[r.right] : QString();
    auto *l = new QTableWidgetItem(lt);
    l->setBackground(TintFor(r.left >= 0 ? r.state : diffcore::StateSame));
    auto *rr = new QTableWidgetItem(rt);
    rr->setBackground(TintFor(r.right >= 0 ? r.state : diffcore::StateSame));
    m_table->setItem(row, 1, l);
    m_table->setItem(row, 2, rr);
}

void DiffView::acceptRow(int row)
{
    if(row < 0 || row >= rowCount()) return;
    m_result.accepts[row] = diffcore::AcceptAccepted;
    refreshSummary();
}

void DiffView::rejectRow(int row)
{
    if(row < 0 || row >= rowCount()) return;
    m_result.accepts[row] = diffcore::AcceptRejected;
    refreshSummary();
}

void DiffView::setDetailProvider(std::function<QDialog *(int row)> fn)
{
    m_detailProvider = std::move(fn);
    if(m_detail != nullptr) m_detail->setEnabled(static_cast<bool>(m_detailProvider));
}

bool DiffView::goNextDiff()
{
    const int from = currentRow() < 0 ? -1 : currentRow();
    const int next = diffcore::NextDiff(m_result, from);
    if(next < 0) return false;
    selectRow(next);
    return true;
}

bool DiffView::goPrevDiff()
{
    const int from = currentRow() < 0 ? rowCount() : currentRow();
    const int prev = diffcore::PrevDiff(m_result, from);
    if(prev < 0) return false;
    selectRow(prev);
    return true;
}
