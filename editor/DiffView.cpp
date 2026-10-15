#include "DiffView.h"

#include <QColor>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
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

// 处置痕迹（对侧没有这一列，它的接受态只在"左Pane 显示哪一份"上体现；我方
// 一张表两栏，用符号把 接受/拒绝 标在差异符号后面，未处理留空）。
QString AcceptMarkFor(int accept)
{
    switch(accept) {
    case diffcore::AcceptAccepted: return QStringLiteral("✓");
    case diffcore::AcceptRejected: return QStringLiteral("✗");
    default:                       return QString();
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
    // 单格接受/拒绝 + 全部接受/全部拒绝（对侧 AcceptSingle / SetAllAcceptStates
    // 两条路都有；对侧没有独立的 Reject 方法，拒绝=把该格翻回"未处理=保左"，
    // 我方把"明确保留本地"做成一个可见的态，点完在表格里留痕）。
    m_accept = new QPushButton(tr("接受"), this);
    m_accept->setObjectName(QStringLiteral("diffAccept"));
    m_reject = new QPushButton(tr("拒绝"), this);
    m_reject->setObjectName(QStringLiteral("diffReject"));
    m_acceptAll = new QPushButton(tr("全部接受"), this);
    m_acceptAll->setObjectName(QStringLiteral("diffAcceptAll"));
    m_rejectAll = new QPushButton(tr("全部拒绝"), this);
    m_rejectAll->setObjectName(QStringLiteral("diffRejectAll"));
    // 回写出口（对侧 Finish(bCommit)）：只有宿主给了出口才可点。
    m_apply = new QPushButton(tr("应用并关闭"), this);
    m_apply->setObjectName(QStringLiteral("diffApply"));
    m_apply->setEnabled(false);
    auto *close = new QPushButton(tr("关闭"), this);
    close->setObjectName(QStringLiteral("diffClose"));

    bar->addWidget(m_prev);
    bar->addWidget(m_next);
    bar->addWidget(m_detail);
    bar->addWidget(m_accept);
    bar->addWidget(m_reject);
    bar->addWidget(m_acceptAll);
    bar->addWidget(m_rejectAll);
    bar->addWidget(m_apply);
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
    connect(m_accept, &QPushButton::clicked, this, [this] { acceptRow(currentRow()); });
    connect(m_reject, &QPushButton::clicked, this, [this] { rejectRow(currentRow()); });
    connect(m_acceptAll, &QPushButton::clicked, this, [this] { acceptAll(); });
    connect(m_rejectAll, &QPushButton::clicked, this, [this] { rejectAll(); });
    connect(m_apply, &QPushButton::clicked, this, [this] { applyNow(); });
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    // 选中行一变，单格两把按钮就得重算可用态（没选中差异行时点"接受"是无操作）
    connect(m_table, &QTableWidget::currentCellChanged, this,
            [this] { updateButtons(); });

    refreshSummary();
    const int first = diffcore::FirstDiff(m_result);
    if(first >= 0) selectRow(first);
    updateButtons();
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
    if(m_result.diffCount() == 0) {
        m_summary->setText(tr("两侧一致（%1 行）").arg(rowCount()));
        return;
    }
    QString text = tr("%1（共 %2 行）").arg(summaryText()).arg(rowCount());
    // 处置进度只在动手之后才占位：一开框就写"已接受 0 · 待处理 3"是把噪声当信息
    const int acc = diffcore::AcceptedCount(m_result);
    const int pend = diffcore::PendingCount(m_result);
    if(acc > 0 || pend < m_result.diffCount())
        text += tr(" · 已接受 %1 · 待处理 %2").arg(acc).arg(pend);
    m_summary->setText(text);
}

void DiffView::refreshRow(int row)
{
    if(m_table == nullptr || row < 0 || row >= rowCount()) return;
    const diffcore::Row &r = m_result.rows[row];

    const QString accept = (row < (int)m_result.accepts.size())
                               ? AcceptMarkFor(m_result.accepts[(size_t)row]) : QString();
    auto *mark = new QTableWidgetItem(MarkerFor(r.state) + accept);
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
    if(!m_result.isDiff(row)) return;   // 相同的行没有可处置的
    m_result.accepts[(size_t)row] = diffcore::AcceptAccepted;
    refreshRow(row);
    refreshSummary();
    updateButtons();
}

void DiffView::rejectRow(int row)
{
    if(row < 0 || row >= rowCount()) return;
    if(!m_result.isDiff(row)) return;
    m_result.accepts[(size_t)row] = diffcore::AcceptRejected;
    refreshRow(row);
    refreshSummary();
    updateButtons();
}

int DiffView::acceptOfRow(int row) const
{
    if(row < 0 || row >= rowCount()) return -1;
    if(row >= (int)m_result.accepts.size()) return -1;
    return static_cast<int>(m_result.accepts[(size_t)row]);
}

void DiffView::acceptAll()
{
    diffcore::SetAllAccepts(m_result, diffcore::AcceptAccepted);
    for(int row = 0; row < rowCount(); ++row) refreshRow(row);
    refreshSummary();
    updateButtons();
}

void DiffView::rejectAll()
{
    diffcore::SetAllAccepts(m_result, diffcore::AcceptRejected);
    for(int row = 0; row < rowCount(); ++row) refreshRow(row);
    refreshSummary();
    updateButtons();
}

void DiffView::setApplyHook(std::function<bool(const diffcore::Result &, QString *)> fn)
{
    m_applyHook = std::move(fn);
    updateButtons();
}

bool DiffView::applyNow()
{
    if(!m_applyHook) return false;
    QString why;
    const bool done = m_applyHook(m_result, &why);
    if(!done) {
        QMessageBox::warning(this, tr("应用差异"),
                             why.isEmpty() ? tr("回写没成功。") : why);
        return false;
    }
    // 对侧 Finish 就是差异视图的收尾动作：写完这一步，视图已经完成使命。
    accept();
    return true;
}

void DiffView::updateButtons()
{
    const int row = currentRow();
    const bool diffRow = row >= 0 && row < rowCount() && m_result.isDiff(row);
    if(m_accept != nullptr) m_accept->setEnabled(diffRow);
    if(m_reject != nullptr) m_reject->setEnabled(diffRow);
    const bool hasDiff = m_result.diffCount() > 0;
    if(m_acceptAll != nullptr) m_acceptAll->setEnabled(hasDiff);
    if(m_rejectAll != nullptr) m_rejectAll->setEnabled(hasDiff);
    // 一格都没接受 ⇒ 没有要写回的东西（对侧 IsDirty 同口径），按钮留着只会
    // 让人以为"点了会做点什么"
    if(m_apply != nullptr)
        m_apply->setEnabled(static_cast<bool>(m_applyHook) && diffcore::IsDirty(m_result));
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
