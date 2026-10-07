#include "RetainVarsDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cctype>

#include "HintLabel.h"   // 长统计行不该顶高本页最小宽度
#include "MDialog.h"

using namespace ladderapp;

namespace {

enum Col { ColSource = 0, ColName, ColType, ColAddr, ColRetain, ColPersist, ColBytes };

QTableWidgetItem* CheckItem(bool on)
{
    auto* it = new QTableWidgetItem;
    it->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    it->setCheckState(on ? Qt::Checked : Qt::Unchecked);
    return it;
}

// 与 RuntimeEngine::ApplyMemoryConfig 同一套 IEC 宽度计量（MemoryPanel 里那份的同一
// 口径）：这类估算只要两处口径不一致，就会出现"这里说装得下、装载期说越界"。
long long IecBytes(const std::string& t)
{
    std::string s;
    for (char c : t) s += static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    if (s == "BOOL" || s == "BIT" || s == "BYTE" || s == "SINT" || s == "USINT") return 1;
    if (s == "WORD" || s == "INT" || s == "UINT" || s == "TIME") return 2;
    if (s == "DWORD" || s == "DINT" || s == "UDINT" || s == "REAL" || s == "DATE") return 4;
    if (s == "LWORD" || s == "LINT" || s == "ULINT" || s == "LREAL" || s == "LDT") return 8;
    return 8;   // STRING / WSTRING / 自定义结构：按槽计
}

}  // namespace

RetainVarsDialog::RetainVarsDialog(const ProjectDoc& doc, QWidget* parent, bool embedded)
    : QDialog(parent), m_embedded(embedded)
{
    if (!embedded) {
        setWindowTitle(tr("掉电保持变量（RETAIN / PERSISTENT）"));
        setMinimumSize(760, 480);
    }
    m_retainCap = doc.memory.retainBytes;

    auto* main = new QVBoxLayout(this);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("显示："), this));
    m_filter = new QComboBox(this);
    m_filter->addItem(tr("全部变量"));
    m_filter->addItem(tr("仅 RETAIN"));
    m_filter->addItem(tr("仅 PERSISTENT"));
    m_filter->addItem(tr("仅带保持属性"));
    m_filter->addItem(tr("未带保持属性"));
    top->addWidget(m_filter);
    top->addSpacing(12);
    // 统计行文本很长（数量 + 字节估算 + 容量）：走 HintLabel，宽度不参与最小宽度计算，
    // 窄窗口下打省略号而不是把整页顶宽
    m_stats = new HintLabel(this);
    top->addWidget(m_stats, 1);
    main->addLayout(top);

    m_table = new QTableWidget(0, 7, this);
    m_table->setHorizontalHeaderLabels({tr("来源"), tr("变量"), tr("数据类型"), tr("地址"),
                                       tr("保持"), tr("掉电保持"), tr("字节")});
    m_table->horizontalHeader()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    for (int c : {ColSource, ColType, ColAddr, ColRetain, ColPersist, ColBytes}) {
        m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        m_table->setColumnWidth(c, c == ColSource ? 110
                                 : c == ColType ? 110
                                 : c == ColAddr ? 100
                                 : c == ColBytes ? 56
                                                : 90);
    }
    m_table->verticalHeader()->setVisible(false);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
    main->addWidget(m_table, 1);

    auto* btns = new QHBoxLayout;
    auto addBtn = [this, btns](const QString& text, const QString& tip, auto slot) {
        auto* b = new QPushButton(text, this);
        b->setToolTip(tip);
        connect(b, &QPushButton::clicked, this, slot);
        btns->addWidget(b);
        return b;
    };
    // 批量作用域：先勾选若干行则该几行，未勾选则作用于当前筛选出来的全部行
    addBtn(tr("标为 RETAIN"),
           tr("标为 RETAIN（不影响 PERSISTENT 列）；作用于选中行，未选中则作用于全部筛选行"),
           [this] { setCheckedRows(ColRetain, true); });
    addBtn(tr("标为 PERSISTENT"),
           tr("标为 PERSISTENT（冷复位/下载都不清，只有\"清除保持数据\"才清）；"
              "作用于选中行，未选中则作用于全部筛选行"),
           [this] { setCheckedRows(ColPersist, true); });
    addBtn(tr("清除保持标记"), tr("两列一并取消；作用于选中行，未选中则作用于全部筛选行"),
           [this] { setCheckedRows(-1, false); });
    btns->addStretch();
    addBtn(tr("清除设备保持数据…"),
           tr("向已连接的 runtime 发 ClearPersistent：PERSISTENT 数据归声明初值并删掉落盘文件"),
           [this] { emit clearRequested(); });
    main->addLayout(btns);

    connect(m_filter, &QComboBox::currentIndexChanged, this, [this](int) { applyFilter(); });
    connect(m_table, &QTableWidget::cellChanged, this, [this](int row, int col) {
        if (m_loading || row < 0 || row >= int(m_rows.size())) return;
        if (col != ColRetain && col != ColPersist) return;
        const QTableWidgetItem* it = m_table->item(row, col);
        const bool on = it != nullptr && it->checkState() == Qt::Checked;
        if (col == ColRetain) m_rows[size_t(row)].retain = on;
        else m_rows[size_t(row)].persistent = on;
        if (row < int(m_touched.size())) m_touched[size_t(row)] = 1;   // 只有它会被回写
        refreshStats();
        emit changed();
    });

    if (embedded) {
        m_hint = new QLabel(
            tr("勾选即时生效：RETAIN 计入掉电保持区（区容量 %1 B），PERSISTENT 走独立"
               "保持文件。这里只改保持属性，类型/地址/初值仍在各 POU 的声明表里改。")
                .arg(m_retainCap),
            this);
        m_hint->setObjectName(QStringLiteral("hintLabel"));
        m_hint->setWordWrap(true);
        main->addWidget(m_hint);
    } else {
        auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        box->button(QDialogButtonBox::Ok)->setText(tr("确定"));
        box->button(QDialogButtonBox::Cancel)->setText(tr("取消"));
        connect(box, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
        main->addWidget(box);
        MDialog::ApplyChrome(this);
    }

    rebuild(doc);
}

void RetainVarsDialog::rebuild(const ProjectDoc& doc)
{
    m_loading = true;
    m_retainCap = doc.memory.retainBytes;
    m_rows.clear();
    m_table->setRowCount(0);

    auto addRow = [this](Row r) {
        const int row = m_table->rowCount();
        m_table->insertRow(row);
        m_table->setItem(row, ColSource,
                         new QTableWidgetItem(r.global ? tr("全局变量") : r.pou));
        m_table->setItem(row, ColName, new QTableWidgetItem(r.name));
        m_table->setItem(row, ColType, new QTableWidgetItem(r.type));
        m_table->setItem(row, ColAddr, new QTableWidgetItem(r.address));
        m_table->setItem(row, ColRetain, CheckItem(r.retain));
        m_table->setItem(row, ColPersist, CheckItem(r.persistent));
        auto* bytes = new QTableWidgetItem(
            QString::number(IecBytes(r.type.toStdString())));
        bytes->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
        m_table->setItem(row, ColBytes, bytes);
        m_rows.push_back(std::move(r));
    };

    for (const auto& g : doc.globals) {
        Row r;
        r.global = true;
        r.name = QString::fromStdString(g.name);
        r.type = QString::fromStdString(g.type);
        r.address = QString::fromStdString(g.address);
        r.retain = g.retain;
        r.persistent = g.persistent;
        addRow(std::move(r));
    }
    for (const auto& p : doc.pous) {
        for (const auto& v : p.vars) {
            Row r;
            r.pou = QString::fromStdString(p.name);
            r.name = QString::fromStdString(v.name);
            r.type = QString::fromStdString(v.type);
            r.address = QString::fromStdString(v.address);
            r.retain = v.retain;
            r.persistent = v.persistent;
            addRow(std::move(r));
        }
    }
    m_touched.assign(m_rows.size(), 0);   // 重新载入 = 回到"没有一行被用户动过"
    m_loading = false;
    applyFilter();
}

void RetainVarsDialog::applyFilter()
{
    const int mode = m_filter->currentIndex();
    for (int r = 0; r < int(m_rows.size()); ++r) {
        const Row& row = m_rows[size_t(r)];
        bool show = true;
        switch (mode) {
        case 1: show = row.retain; break;
        case 2: show = row.persistent; break;
        case 3: show = row.retain || row.persistent; break;
        case 4: show = !row.retain && !row.persistent; break;
        default: break;
        }
        m_table->setRowHidden(r, !show);
    }
    refreshStats();
}

std::vector<int> RetainVarsDialog::visibleRows() const
{
    std::vector<int> out;
    for (int r = 0; r < int(m_rows.size()); ++r)
        if (!m_table->isRowHidden(r)) out.push_back(r);
    return out;
}

void RetainVarsDialog::setCheckedRows(int column, bool on)
{
    // 作用域 = 当前勾选行（多选）或全部筛选行：由用户先用筛选圈定范围，再批量打标
    std::vector<int> target;
    const auto sel = m_table->selectionModel()->selectedRows();
    if (!sel.isEmpty()) {
        for (const QModelIndex& i : sel)
            if (!m_table->isRowHidden(i.row())) target.push_back(i.row());
    } else {
        target = visibleRows();
    }
    m_loading = true;
    for (int r : target) {
        if (r < 0 || r >= int(m_rows.size())) continue;
        if (column == ColRetain || column < 0) {
            m_rows[size_t(r)].retain = on;
            if (auto* it = m_table->item(r, ColRetain))
                it->setCheckState(on ? Qt::Checked : Qt::Unchecked);
        }
        if (column == ColPersist || column < 0) {
            m_rows[size_t(r)].persistent = on;
            if (auto* it = m_table->item(r, ColPersist))
                it->setCheckState(on ? Qt::Checked : Qt::Unchecked);
        }
        if (r < int(m_touched.size())) m_touched[size_t(r)] = 1;
    }
    m_loading = false;
    refreshStats();
    emit changed();
}

void RetainVarsDialog::refreshStats()
{
    int nBoth = 0, nRetain = 0, nPersist = 0;
    long long retainBytes = 0;
    for (const auto& r : m_rows) {
        if (!r.retain && !r.persistent) continue;
        ++nBoth;
        if (r.retain) ++nRetain;
        if (r.persistent) ++nPersist;
        // 只有 RETAIN 计进掉电保持区（PERSISTENT 走独立保持文件，不占该区）
        if (r.retain) retainBytes += IecBytes(r.type.toStdString());
    }
    const int shown = int(visibleRows().size());
    m_stats->setFullText(tr("保持变量 %1 个（RETAIN %2 / PERSISTENT %3）· 表内 %4 行 · "
                            "RETAIN 估算 %5 B / 掉电保持区 %6 B")
                         .arg(nBoth)
                         .arg(nRetain)
                         .arg(nPersist)
                         .arg(shown)
                         .arg(retainBytes)
                         .arg(m_retainCap));
    // 估算超容量就是装载期那条"记忆区越界"，这里提前给红字
    m_stats->setStyleSheet(retainBytes > m_retainCap
                               ? QStringLiteral("color:#e06c6c;")
                               : QString());
}

int RetainVarsDialog::RetainedCount() const
{
    int n = 0;
    for (const auto& r : m_rows)
        if (r.retain || r.persistent) ++n;
    return n;
}

void RetainVarsDialog::ApplyTo(ProjectDoc& doc) const
{
    // 按名字匹配而不是按下标：页签常驻期间声明表可能被增删重排，下标会指错变量。
    // 找不到的变量跳过（它已被删掉，保持属性随之消失，不需要额外处理）。
    for (size_t row = 0; row < m_rows.size(); ++row) {
        const Row& r = m_rows[row];
        // 只写用户在**本页**动过的行：本页是从文档取的快照，整份回写会把别的页签
        // （声明表的"保持"勾选、ST 源码里的 PERSISTENT）刚做的改动按旧值改回去。
        if (row >= m_touched.size() || m_touched[row] == 0) continue;
        const std::string name = r.name.toStdString();
        if (r.global) {
            for (auto& g : doc.globals) {
                if (g.name != name) continue;
                g.retain = r.retain;
                g.persistent = r.persistent;
                break;
            }
            continue;
        }
        for (auto& p : doc.pous) {
            if (p.name != r.pou.toStdString()) continue;
            for (auto& v : p.vars) {
                if (v.name != name) continue;
                v.retain = r.retain;
                v.persistent = r.persistent;
                break;
            }
            break;
        }
    }
}

void RetainVarsDialog::Reload(const ProjectDoc& doc)
{
    rebuild(doc);
}
