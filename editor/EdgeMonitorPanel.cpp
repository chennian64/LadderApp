#include "EdgeMonitorPanel.h"

#include <algorithm>

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

namespace {
// 列布局：变量名/注释拉伸，其余按内容。GX 同序。
constexpr int kColName = 0;
constexpr int kColCond = 1;
constexpr int kColTask = 2;
constexpr int kColCount = 3;
constexpr int kColState = 4;
constexpr int kColComment = 5;
constexpr int kColCountTotal = 6;

QString LowerName(const QString& s)
{
    return s.trimmed().toLower();
}
}  // namespace

EdgeMonitorPanel::EdgeMonitorPanel(QWidget* parent) : QWidget(parent)
{
    buildUi();
}

void EdgeMonitorPanel::buildUi()
{
    // ---- 顶栏：启动 / 停止 / 应用名（GX 顶栏同款布局）----
    auto* top = new QHBoxLayout;
    m_start = new QPushButton(tr("启动"), this);
    m_stop = new QPushButton(tr("停止"), this);
    m_appName = new QLabel(this);
    // 启动 = 清零重来并开始判沿；停止 = 冻结。可用性跟着状态走，
    // updateMonitorState 的"运行态"由宿主喂快照这个动作体现，不再另设挂钩。
    connect(m_start, &QPushButton::clicked, this, &EdgeMonitorPanel::startMonitor);
    connect(m_stop, &QPushButton::clicked, this, &EdgeMonitorPanel::stopMonitor);
    top->addWidget(m_start);
    top->addWidget(m_stop);
    top->addSpacing(12);
    top->addWidget(m_appName, 1);

    // ---- 登记表：变量名 | 条件 | 任务 | 计数 | 状态 | 注释 ----
    m_table = new QTableWidget(0, kColCountTotal, this);
    m_table->setHorizontalHeaderLabels({tr("变量名"), tr("条件"), tr("任务"),
                                        tr("计数"), tr("状态"), tr("注释")});
    m_table->horizontalHeader()->setSectionResizeMode(kColName, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(kColCond,
                                                      QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(kColTask,
                                                      QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(kColCount,
                                                      QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(kColState,
                                                      QHeaderView::ResizeToContents);
    m_table->horizontalHeader()->setSectionResizeMode(kColComment,
                                                      QHeaderView::Stretch);
    m_table->verticalHeader()->setVisible(false);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    // 只有"注释"列可编辑（变量名/条件是登记的主键，改它们等于删了重加；
    // 条件列是单元格下拉，走 setCellWidget 不走 itemChanged）
    m_table->setEditTriggers(QAbstractItemView::DoubleClicked);
    connect(m_table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (m_loading || it == nullptr || it->column() != kColComment) return;
        const int row = it->row();
        if (row < 0 || row >= m_rows.size()) return;
        m_rows[row].comment = it->text();
        emit entriesChanged();
    });

    // ---- 底栏：添加 / 删除（GX 底栏同款）----
    auto* bottom = new QHBoxLayout;
    auto* addBtn = new QPushButton(tr("添加"), this);
    auto* delBtn = new QPushButton(tr("删除"), this);
    connect(addBtn, &QPushButton::clicked, this, &EdgeMonitorPanel::appendEntryDialog);
    connect(delBtn, &QPushButton::clicked, this, &EdgeMonitorPanel::removeSelectedRows);
    bottom->addWidget(addBtn);
    bottom->addWidget(delBtn);
    bottom->addStretch(1);

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(4, 4, 4, 4);
    lay->setSpacing(4);
    lay->addLayout(top);
    lay->addWidget(m_table);
    lay->addLayout(bottom);

    SetAppName(QString());
}

void EdgeMonitorPanel::SetAppName(const QString& name)
{
    m_appName->setText(tr("应用名: %1").arg(name.isEmpty() ? QStringLiteral("—") : name));
}

QString EdgeMonitorPanel::conditionText(int row) const
{
    if (row < 0 || row >= m_rows.size()) return QString();
    return m_rows[row].rise ? tr("上升沿") : tr("下降沿");
}

void EdgeMonitorPanel::addRow(const QString& name, bool rise, const QString& comment,
                              const QString& task)
{
    const QString trimmed = name.trimmed();
    m_rows.append({trimmed, trimmed.toLower().toStdString(), rise, comment});
    m_counts.append(0);
    m_hasPrev.append(false);
    m_prev.append(false);
    const int r = m_table->rowCount();
    m_table->insertRow(r);

    auto* nameIt = new QTableWidgetItem(m_rows.last().name);
    nameIt->setFlags(nameIt->flags() & ~Qt::ItemIsEditable);
    m_table->setItem(r, kColName, nameIt);

    // 条件列：单元格内下拉。改了就记账（Entries() 以 m_rows 为准，表格只是视图）
    auto* cond = new QComboBox(this);
    cond->addItem(tr("上升沿"));
    cond->addItem(tr("下降沿"));
    cond->setCurrentIndex(rise ? 0 : 1);
    connect(cond, &QComboBox::currentIndexChanged, this, [this](int idx) {
        // sender 所在行即该格：按单元格反查行号（没有按名字查的歧义）
        auto* box = qobject_cast<QComboBox*>(sender());
        if (box == nullptr || m_loading) return;
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (m_table->cellWidget(r, kColCond) != box) continue;
            if (r < m_rows.size()) {
                m_rows[r].rise = idx == 0;
                m_hasPrev[r] = false;   // 条件换了，基线作废，下一帧重新立
                emit entriesChanged();
            }
            break;
        }
    });
    m_table->setCellWidget(r, kColCond, cond);

    auto* taskIt = new QTableWidgetItem(task.isEmpty() ? QStringLiteral("—") : task);
    taskIt->setFlags(taskIt->flags() & ~Qt::ItemIsEditable);
    taskIt->setToolTip(task.isEmpty()
                           ? tr("该变量不属于任何已排任务的 PROGRAM")
                           : tr("该变量所属 PROGRAM 所排入的任务"));
    m_table->setItem(r, kColTask, taskIt);

    auto* countIt = new QTableWidgetItem(QStringLiteral("0"));
    countIt->setFlags(countIt->flags() & ~Qt::ItemIsEditable);
    m_table->setItem(r, kColCount, countIt);

    auto* stateIt = new QTableWidgetItem(m_running ? tr("监视中") : tr("未启动"));
    stateIt->setFlags(stateIt->flags() & ~Qt::ItemIsEditable);
    m_table->setItem(r, kColState, stateIt);

    m_table->setItem(r, kColComment, new QTableWidgetItem(comment));
}

std::map<QString, QString> EdgeMonitorPanel::candidates() const
{
    return m_provider ? m_provider() : std::map<QString, QString>();
}

void EdgeMonitorPanel::appendEntryDialog()
{
    const std::map<QString, QString> pool = candidates();

    QDialog dlg(this);
    dlg.setWindowTitle(tr("添加微分监视"));
    auto* form = new QFormLayout(&dlg);
    auto* name = new QComboBox(&dlg);
    name->setEditable(true);
    for (const auto& [n, c] : pool) name->addItem(n);
    name->setInsertPolicy(QComboBox::NoInsert);
    auto* cond = new QComboBox(&dlg);
    cond->addItem(tr("上升沿"));
    cond->addItem(tr("下降沿"));
    auto* comment = new QLineEdit(&dlg);
    // 选中候选里已有的名字就带出它的声明注释；手输名字则注释保持用户所敲
    QObject::connect(name, &QComboBox::currentTextChanged, &dlg,
                     [&pool, comment](const QString& text) {
                         const auto it = pool.find(text.trimmed());
                         comment->setText(it == pool.end() ? QString() : it->second);
                     });
    form->addRow(tr("变量名"), name);
    form->addRow(tr("条件"), cond);
    form->addRow(tr("注释"), comment);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                      &dlg);
    QObject::connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(btns);

    if (dlg.exec() != QDialog::Accepted) return;
    const QString n = name->currentText().trimmed();
    if (n.isEmpty()) {
        QMessageBox::warning(this, tr("添加微分监视"), tr("变量名不能为空。"));
        return;
    }
    const bool rise = cond->currentIndex() == 0;
    // 同名同条件视为重复登记（同一名可同时登记上升/下降沿各一行）
    for (int r = 0; r < m_rows.size(); ++r) {
        if (LowerName(m_rows[r].name) == LowerName(n) && m_rows[r].rise == rise) {
            QMessageBox::warning(this, tr("添加微分监视"),
                                 tr("“%1”（%2）已经在监视列表里。")
                                     .arg(n, rise ? tr("上升沿") : tr("下降沿")));
            return;
        }
    }
    addRow(n, rise, comment->text().trimmed(),
           m_taskOf ? m_taskOf(n) : QString());
    emit entriesChanged();
}

void EdgeMonitorPanel::removeSelectedRows()
{
    // 倒序删：选中行集转列表后从大到小删，行号才不会因删前面的行而漂移
    QList<int> rows;
    const QModelIndexList sel = m_table->selectionModel()->selectedRows();
    for (const QModelIndex& idx : sel)
        if (!rows.contains(idx.row())) rows.append(idx.row());
    if (rows.isEmpty()) return;   // 没选中就什么都不删（GX 同款沉默行为）
    std::sort(rows.begin(), rows.end(), std::greater<int>());
    for (int r : rows) {
        if (r < 0 || r >= m_rows.size()) continue;
        m_table->removeRow(r);
        m_rows.removeAt(r);
        m_counts.removeAt(r);
        m_hasPrev.removeAt(r);
        m_prev.removeAt(r);
    }
    emit entriesChanged();
}

void EdgeMonitorPanel::startMonitor()
{
    if (m_running) return;
    // 启动 = 计数清零 + 基线作废：第一帧立基线，第二帧起才判沿。
    m_running = true;
    std::fill(m_counts.begin(), m_counts.end(), 0);
    std::fill(m_hasPrev.begin(), m_hasPrev.end(), false);
    for (int r = 0; r < m_table->rowCount(); ++r)
        setStatus(r, tr("监视中"));
    m_start->setEnabled(false);
    m_stop->setEnabled(true);
    emit monitorStarted();
}

void EdgeMonitorPanel::stopMonitor()
{
    if (!m_running) return;
    m_running = false;   // 计数与基线保留：再点启动才清零
    for (int r = 0; r < m_table->rowCount(); ++r)
        setStatus(r, tr("已停止"));
    m_start->setEnabled(true);
    m_stop->setEnabled(false);
}

long long EdgeMonitorPanel::CountOf(const QString& name) const
{
    const QString ln = LowerName(name);
    for (int r = 0; r < m_rows.size(); ++r)
        if (LowerName(m_rows[r].name) == ln) return m_counts[r];
    return -1;
}

void EdgeMonitorPanel::setStatus(int row, const QString& text)
{
    if (auto* it = m_table->item(row, kColState)) it->setText(text);
}

void EdgeMonitorPanel::FeedSnapshot(const std::map<std::string, long long>& numeric)
{
    if (!m_running || numeric.empty() || m_rows.isEmpty()) return;
    // 在线引擎/调试器给的键已是小写，直接按预缓存小写键查表（N13），
    // 不再每帧把整张 numeric 重建一份小写 map；若外部调用方传入混合大小写键，
    // 仅对未命中的登记行做一次按行兜底比对。
    auto findVal = [&numeric](const Row& row) -> std::map<std::string, long long>::const_iterator {
        auto it = numeric.find(row.lowerKey);
        if (it != numeric.end()) return it;
        const std::string exact = row.name.toStdString();
        if (exact != row.lowerKey) {
            it = numeric.find(exact);
            if (it != numeric.end()) return it;
        }
        for (auto p = numeric.begin(); p != numeric.end(); ++p) {
            if (p->first.size() != row.lowerKey.size()) continue;
            bool eq = true;
            for (std::size_t i = 0; i < p->first.size(); ++i) {
                if (static_cast<char>(std::tolower(static_cast<unsigned char>(p->first[i]))) !=
                    row.lowerKey[i]) {
                    eq = false;
                    break;
                }
            }
            if (eq) return p;
        }
        return numeric.end();
    };
    for (int r = 0; r < m_rows.size(); ++r) {
        const auto it = findVal(m_rows[r]);
        if (it == numeric.end()) {
            m_hasPrev[r] = false;   // 丢过帧，基线作废
            setStatus(r, tr("无值"));
            continue;
        }
        const bool now = it->second != 0;
        if (!m_hasPrev[r]) {
            m_prev[r] = now;        // 首帧：立基线，不判沿
            m_hasPrev[r] = true;
            setStatus(r, tr("监视中"));
            continue;
        }
        const bool hit = m_rows[r].rise ? (!m_prev[r] && now) : (m_prev[r] && !now);
        if (hit) {
            ++m_counts[r];
            if (auto* cell = m_table->item(r, kColCount))
                cell->setText(QString::number(m_counts[r]));
        }
        m_prev[r] = now;
        setStatus(r, tr("监视中"));
    }
}

std::vector<ladderapp::EdgeMonitorEntry> EdgeMonitorPanel::Entries() const
{
    std::vector<ladderapp::EdgeMonitorEntry> out;
    out.reserve(m_rows.size());
    for (const Row& r : m_rows)
        out.push_back({r.name.toStdString(), r.rise ? "rise" : "fall",
                       r.comment.toStdString()});
    return out;
}

void EdgeMonitorPanel::LoadEntries(const std::vector<ladderapp::EdgeMonitorEntry>& entries)
{
    m_loading = true;
    m_table->setRowCount(0);
    m_rows.clear();
    m_counts.clear();
    m_hasPrev.clear();
    m_prev.clear();
    for (const auto& e : entries) {
        const QString n = QString::fromStdString(e.name).trimmed();
        if (n.isEmpty()) continue;
        addRow(n, e.condition != "fall", QString::fromStdString(e.comment), QString());
    }
    m_loading = false;
    // 不发 entriesChanged：装载路径上 setDirty(false) 已在后面，这里发一发会把
    // 刚打开的工程立刻标成"未保存"
}
