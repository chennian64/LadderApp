#include "SymbolConfigDialog.h"

#include <QApplication>
#include <QClipboard>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <map>
#include <string>

#include "ladderapp/common/ProjectDoc.hpp"
#include "MDialog.h"

using namespace ladderapp;

namespace {

enum Col { ColName = 0, ColType, ColSource, ColAddr, ColAccess, ColNode };

// 来源与地址：按声明回查（VisibleVarDecls 只给名字与类型，来源要自己归）
struct Origin {
    QString source;
    QString address;
};

std::map<std::string, Origin> OriginsOf(const ProjectDoc& doc)
{
    std::map<std::string, Origin> out;
    auto put = [&out](const std::string& name, const QString& source,
                      const std::string& addr) {
        // 重名先到先得（与 VisibleVarDecls 同一顺序：全局 -> POU -> IO 位 -> 轴状态）
        if (out.find(name) != out.end()) return;
        out.emplace(name, Origin{source, QString::fromStdString(addr)});
    };
    for (const auto& g : doc.globals)
        put(g.name, QObject::tr("全局变量"), g.address);
    for (const auto& p : doc.pous)
        for (const auto& v : p.vars)
            put(v.name, QString::fromStdString(p.name), v.address);
    for (const auto& b : doc.ethercat.ioBits)
        put(b.name, QObject::tr("IO 位"), std::string());
    for (const auto& a : doc.ethercat.axes)
        for (const auto& n : AxisStatusVars(a.name))
            put(n, QObject::tr("轴状态（%1）").arg(QString::fromStdString(a.name)),
                std::string());
    return out;
}

// 字符串类符号在 OPC UA 侧是只读的（WriteCb 只挂在非字符串节点上，见 OpcUaServer）
bool Stringish(const QString& type)
{
    const QString t = type.toUpper();
    return t.contains(QLatin1String("STRING")) || t.contains(QLatin1String("CHAR"));
}

}  // namespace

SymbolConfigDialog::SymbolConfigDialog(const ProjectDoc& doc, QWidget* parent, bool embedded)
    : QDialog(parent)
{
    if (!embedded) {
        setWindowTitle(tr("符号配置（对外导出符号）"));
        setMinimumSize(820, 520);
    }
    auto* main = new QVBoxLayout(this);

    auto* intro = new QLabel(
        tr("下表 = 运行期装载时对外可见的全部符号（全局变量 + 各 POU 声明表 + IO 位 + "
           "轴状态 + LD 符号表），与 OPC UA 的 Vars 节点、LA1 的 GetMap 地址表同一口径。"
           "清单随声明自动生成、不需要手工维护：要增删符号就改声明表或 EtherCAT 组态。"),
        this);
    intro->setWordWrap(true);
    intro->setObjectName(QStringLiteral("hintLabel"));
    main->addWidget(intro);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("过滤："), this));
    m_filter = new QLineEdit(this);
    m_filter->setPlaceholderText(tr("按符号名 / 类型 / 来源过滤"));
    m_filter->setClearButtonEnabled(true);
    top->addWidget(m_filter, 1);
    m_stats = new QLabel(this);
    top->addWidget(m_stats);
    main->addLayout(top);

    m_table = new QTableWidget(0, 6, this);
    m_table->setHorizontalHeaderLabels({tr("符号"), tr("类型"), tr("来源"), tr("地址"),
                                       tr("访问"), tr("OPC UA 节点标识")});
    m_table->horizontalHeader()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColSource, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColNode, QHeaderView::Stretch);
    for (int c : {ColType, ColAddr, ColAccess}) {
        m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        m_table->setColumnWidth(c, c == ColType ? 110 : c == ColAddr ? 100 : 80);
    }
    m_table->verticalHeader()->setVisible(false);
    m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_table->setAlternatingRowColors(true);
    // 不排序：行序 = VisibleVarDecls 顺序，便于与装载日志/GetMap 逐条对齐
    m_table->setSortingEnabled(false);
    main->addWidget(m_table, 1);

    auto* btns = new QHBoxLayout;
    auto* copyBtn = new QPushButton(tr("复制清单"), this);
    copyBtn->setToolTip(tr("整表按制表符分隔复制到剪贴板（贴进表格或发给上位机侧核对）"));
    connect(copyBtn, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(TableText());
        m_stats->setToolTip(tr("已复制到剪贴板"));
    });
    auto* refreshBtn = new QPushButton(tr("刷新"), this);
    refreshBtn->setToolTip(tr("按当前工程重算（声明表改动后不必重开页签）"));
    connect(refreshBtn, &QPushButton::clicked, this, [this] { emit reloadRequested(); });
    btns->addWidget(copyBtn);
    btns->addWidget(refreshBtn);
    btns->addStretch();
    main->addLayout(btns);

    auto* note = new QLabel(
        tr("访问列：非字符串符号可读可写（OPC UA 写回调）；字符串类只读。"
           "Modbus 四区的地址表见 设备管理器 → Modbus TCP（LA1 GetMap 下发）。"),
        this);
    note->setWordWrap(true);
    note->setObjectName(QStringLiteral("hintLabel"));
    main->addWidget(note);

    if (!embedded) {
        auto* box = new QDialogButtonBox(QDialogButtonBox::Close, this);
        box->button(QDialogButtonBox::Close)->setText(tr("关闭"));
        connect(box, &QDialogButtonBox::rejected, this, &QDialog::reject);
        main->addWidget(box);
        MDialog::ApplyChrome(this);
    }

    connect(m_filter, &QLineEdit::textChanged, this, [this](const QString&) { applyFilter(); });
    rebuild(doc);
}

void SymbolConfigDialog::rebuild(const ProjectDoc& doc)
{
    const auto vars = ladderapp::VisibleVarDecls(doc);
    const auto origins = OriginsOf(doc);
    m_count = int(vars.size());

    m_table->setRowCount(0);
    for (const auto& [name, type] : vars) {
        const int r = m_table->rowCount();
        m_table->insertRow(r);
        const QString qname = QString::fromStdString(name);
        const QString qtype = QString::fromStdString(type);
        const auto it = origins.find(name);
        const bool known = it != origins.end();
        m_table->setItem(r, ColName, new QTableWidgetItem(qname));
        m_table->setItem(r, ColType, new QTableWidgetItem(qtype));
        m_table->setItem(r, ColSource,
                         new QTableWidgetItem(known ? it->second.source
                                                    : tr("（POU 符号表 / 编译产物）")));
        m_table->setItem(r, ColAddr,
                         new QTableWidgetItem(known ? it->second.address : QString()));
        m_table->setItem(r, ColAccess,
                         new QTableWidgetItem(Stringish(qtype) ? tr("只读") : tr("可读可写")));
        m_table->setItem(r, ColNode, new QTableWidgetItem(QStringLiteral("var.") + qname));
    }
    applyFilter();
}

void SymbolConfigDialog::applyFilter()
{
    const QString needle = m_filter->text().trimmed();
    int shown = 0;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        bool hit = needle.isEmpty();
        if (!hit) {
            for (int c = 0; c < ColNode && !hit; ++c) {
                if (const QTableWidgetItem* it = m_table->item(r, c))
                    hit = it->text().contains(needle, Qt::CaseInsensitive);
            }
        }
        m_table->setRowHidden(r, !hit);
        if (hit) ++shown;
    }
    m_stats->setText(tr("符号 %1 个（显示 %2）").arg(m_count).arg(shown));
}

QString SymbolConfigDialog::TableText() const
{
    QString out;
    for (int c = 0; c < m_table->columnCount(); ++c) {
        if (const QTableWidgetItem* h = m_table->horizontalHeaderItem(c))
            out += h->text() + (c + 1 < m_table->columnCount() ? QLatin1Char('\t')
                                                               : QLatin1Char('\n'));
    }
    for (int r = 0; r < m_table->rowCount(); ++r) {
        for (int c = 0; c < m_table->columnCount(); ++c) {
            const QTableWidgetItem* it = m_table->item(r, c);
            out += (it ? it->text() : QString()) +
                   (c + 1 < m_table->columnCount() ? QLatin1Char('\t') : QLatin1Char('\n'));
        }
    }
    return out;
}

void SymbolConfigDialog::Reload(const ProjectDoc& doc)
{
    rebuild(doc);
}
