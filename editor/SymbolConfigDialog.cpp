#include "SymbolConfigDialog.h"

#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QDialogButtonBox>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPalette>
#include <QPushButton>
#include <QStringList>
#include <QTableWidget>
#include <QTreeWidget>
#include <QTreeWidgetItem>
#include <QVBoxLayout>

#include <algorithm>
#include <cctype>
#include <map>
#include <string>

#include "ladderapp/common/ProjectDoc.hpp"
#include "ladderapp/st/StTypeLeaves.hpp"
#include "MDialog.h"

using namespace ladderapp;

namespace {

enum Col { ColExport = 0, ColName, ColType, ColSource, ColAddr, ColAccess, ColNode };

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

std::string LowerAscii(std::string s)
{
    for (char& c : s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return s;
}

// 大小写不敏感查找（IEC 标识符本身大小写不敏感，名单里的大小写不该决定命中）
std::vector<std::string>::iterator FindName(std::vector<std::string>& v,
                                            const std::string& name)
{
    const std::string want = LowerAscii(name);
    for (auto it = v.begin(); it != v.end(); ++it)
        if (LowerAscii(*it) == want) return it;
    return v.end();
}

// 与 ProjectDoc::SymbolAccessOf 同一条规则：先精确名、再根名（第一个 '.' / '[' 之前）。
// 页内没有文档对象，所以在本地名单上复刻这一条 —— 两处判据必须同形，否则页面显示
// "只读"而设备上还能写。
bool ListHas(const std::vector<std::string>& v, const std::string& name)
{
    const std::string low = LowerAscii(name);
    for (const auto& e : v)
        if (LowerAscii(e) == low) return true;
    const size_t cut = low.find_first_of(".[");
    if (cut != std::string::npos && cut > 0) {
        const std::string root = low.substr(0, cut);
        for (const auto& e : v)
            if (LowerAscii(e) == root) return true;
    }
    return false;
}

}  // namespace

SymbolConfigDialog::SymbolConfigDialog(const ProjectDoc& doc, const StTypeTable* types,
                                       QWidget* parent, bool embedded)
    : QDialog(parent)
{
    if (!embedded) {
        setWindowTitle(tr("符号配置（对外导出符号）"));
        setMinimumSize(1000, 600);
    }
    auto* main = new QVBoxLayout(this);

    auto* intro = new QLabel(
        tr("下表 = 运行期装载时对外可见的全部符号（全局变量 + 各 POU 声明表 + IO 位 + "
           "轴状态 + LD 符号表），与 OPC UA 的 Vars 节点、LA1 的 GetMap 节点表同一口径。"
           "清单随声明自动生成、不能手填：要增删符号就改声明表或 EtherCAT 组态。"
           "这一页能改的是“哪些符号对外发布”和“每个符号在 OPC UA 侧能不能写”。"),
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

    m_table = new QTableWidget(0, 7, this);
    m_table->setHorizontalHeaderLabels({tr("导出"), tr("符号"), tr("类型"), tr("来源"),
                                       tr("地址"), tr("访问"), tr("OPC UA 节点标识")});
    m_table->horizontalHeader()->setSectionResizeMode(ColName, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColSource, QHeaderView::Stretch);
    m_table->horizontalHeader()->setSectionResizeMode(ColNode, QHeaderView::Stretch);
    for (int c : {ColExport, ColType, ColAddr, ColAccess}) {
        m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        m_table->setColumnWidth(c, c == ColExport ? 52 : c == ColType ? 110
                                                     : c == ColAddr ? 96 : 168);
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
    m_selectAll = new QPushButton(tr("全部导出"), this);
    m_selectAll->setToolTip(tr("清空“取消导出”名单，恢复成全部符号对外发布"));
    connect(m_selectAll, &QPushButton::clicked, this, [this] {
        if (m_exclude.empty()) return;
        m_exclude.clear();
        m_updating = true;
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (QTableWidgetItem* it = m_table->item(r, ColExport))
                it->setCheckState(Qt::Checked);
        }
        m_updating = false;
        paintAllExportStates();
        applyFilter();
        emitConfig();
    });
    auto* refreshBtn = new QPushButton(tr("刷新"), this);
    refreshBtn->setToolTip(tr("按当前工程重算（声明表改动后不必重开页签）"));
    connect(refreshBtn, &QPushButton::clicked, this, [this] { emit reloadRequested(); });
    m_staleBtn = new QPushButton(tr("失效条目…"), this);
    m_staleBtn->setEnabled(false);
    m_staleBtn->setToolTip(tr("名单里已经不对应任何符号的名字（改名/删声明后留下）；"
                              "没有时置灰"));
    connect(m_staleBtn, &QPushButton::clicked, this, [this] { showStaleEntries(); });
    btns->addWidget(copyBtn);
    btns->addWidget(m_selectAll);
    btns->addWidget(refreshBtn);
    btns->addWidget(m_staleBtn);
    btns->addStretch();
    main->addLayout(btns);

    auto* note = new QLabel(
        tr("取消勾选 = 该符号不再对外发布（OPC UA 的 Vars 节点、GetMap 的 opcua.nodes）。"
           "变量本身仍然存在：程序照常读写、监视表/强制表照常看到、LA1 GetVars 照常读到、"
           "Modbus 地址表也不变（地址按名连续编址，抽掉一个会让后面全体前移）。"
           "“访问”列点击切换：按类型 → 读写 → 只写 → 只读 → 按类型。"
           "按类型 = 字符串族只读、其余可读可写；声明属性 {attribute 'symbol'} 是上限"
           "（CODESYS 的 Maximal），带属性的符号不能在这里改。"
           "访问权只影响 OPC UA 节点，不改变程序与强制表。"
           "结构体/数组符号展开成子节点行（名字即 OPC UA 的 BrowseName，也是运行期槽名），"
           "其权限默认跟随根符号，也可以单独点。"
           "改动随工程保存，下载到设备后由设备端重建 OPC UA 地址空间生效。"),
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
    connect(m_table, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* it) {
        if (m_updating || it == nullptr || it->column() != ColExport) return;
        const QTableWidgetItem* nameIt = m_table->item(it->row(), ColName);
        if (nameIt == nullptr) return;
        toggleExported(nameIt->text(), it->checkState() == Qt::Checked);
    });
    // 访问列：点一下换一档（不给 300 行各塞一个下拉框，也不做成双击编辑）
    connect(m_table, &QTableWidget::cellClicked, this, [this](int row, int col) {
        if (col == ColAccess) cycleAccess(row);
    });
    if (types != nullptr) {
        m_types = *types;
        m_hasTypes = true;
    }
    rebuild(doc);
}

bool SymbolConfigDialog::IsForcedReadOnly(const std::string& name) const
{
    return ListHas(m_readOnly, name) && !ListHas(m_readWrite, name);
}

bool SymbolConfigDialog::IsForcedReadWrite(const std::string& name) const
{
    return ListHas(m_readWrite, name);
}

bool SymbolConfigDialog::IsForcedWriteOnly(const std::string& name) const
{
    return ListHas(m_writeOnly, name);
}

SymbolAccess SymbolConfigDialog::AttributeAccessOf(const std::string& name) const
{
    const auto it = m_attrAccess.find(LowerAscii(name));
    return it == m_attrAccess.end() ? SymbolAccess::Auto : it->second;
}

QString SymbolConfigDialog::AccessText(const std::string& name,
                                       const std::string& type) const
{
    // 声明属性是上限（CODESYS 的 Maximal）：属性在时列表不能再把它改宽/改窄，
    // 页面直接把属性口径写出来，避免"页面显示读写、设备上却只读"。
    switch (AttributeAccessOf(name)) {
    case SymbolAccess::ReadOnly:  return tr("属性 · 只读");
    case SymbolAccess::ReadWrite: return tr("属性 · 读写");
    case SymbolAccess::WriteOnly: return tr("属性 · 只写");
    case SymbolAccess::None:      return tr("属性 · 无访问");
    case SymbolAccess::Auto:      break;
    }
    if (IsForcedReadOnly(name)) return tr("只读");
    if (IsForcedWriteOnly(name)) return tr("只写");
    if (IsForcedReadWrite(name)) return tr("读写");
    // 按类型：与 common 的 IsSymbolWritable 同一判据（字符串族只读）
    return IsStringIecType(type) ? tr("按类型 · 只读") : tr("按类型 · 读写");
}

// 权限单元格：文本与粗体（强制项/属性项加粗）一起刷。
// 只刷样式不刷文本会让点击后列表已变、界面还显示旧档位（selftest 符号访问列）。
void SymbolConfigDialog::refreshAccessCells()
{
    for (int row = 0; row < m_table->rowCount(); ++row) {
        QTableWidgetItem* nm = m_table->item(row, ColName);
        QTableWidgetItem* ty = m_table->item(row, ColType);
        QTableWidgetItem* ac = m_table->item(row, ColAccess);
        if (nm == nullptr || ty == nullptr || ac == nullptr) continue;
        QString n = nm->text();
        if (n.startsWith(QStringLiteral("└ "))) n = n.mid(2);
        const std::string name = n.toStdString();
        ac->setText(AccessText(name, ty->text().toStdString()));
        const bool fromAttr = AttributeAccessOf(name) != SymbolAccess::Auto;
        const bool forced = ListHas(m_readOnly, name) || ListHas(m_readWrite, name) ||
                            ListHas(m_writeOnly, name);
        QFont f = ac->font();
        f.setBold(fromAttr || forced);
        ac->setFont(f);
        ac->setToolTip(
            fromAttr ? tr("声明属性 {attribute 'symbol'} 指定（CODESYS 的 Maximal），"
                        "访问权名单不能改宽/改窄")
                     : forced ? tr("已强制（覆盖按类型的推断）")
                              : tr("按类型：字符串族只读，其余可读可写；"
                                   "点击循环：按类型 → 读写 → 只写 → 只读"));
    }
}

void SymbolConfigDialog::rebuild(const ProjectDoc& doc)
{
    const auto vars = ladderapp::VisibleVarDecls(doc);
    const auto origins = OriginsOf(doc);
    m_count = int(vars.size());
    m_exclude = doc.symbols.exclude;
    m_readOnly = doc.symbols.readOnly;
    m_readWrite = doc.symbols.readWrite;
    m_writeOnly = doc.symbols.writeOnly;
    m_attrAccess.clear();

    m_updating = true;
    m_table->setRowCount(0);
    m_knownNames.clear();
    m_expandedRoots.clear();
    for (const auto& [name, type] : vars) {
        const int r = m_table->rowCount();
        m_table->insertRow(r);
        const QString qname = QString::fromStdString(name);
        const QString qtype = QString::fromStdString(type);
        const auto it = origins.find(name);
        const bool known = it != origins.end();
        const bool exported = IsVarExported(doc, name);
        const SymbolAccess attr = SymbolAttributeAccessOf(doc, name);
        m_attrAccess[LowerAscii(name)] = attr;
        const bool attrNone = (attr == SymbolAccess::None);
        const QString source = known ? it->second.source
                                     : tr("（POU 符号表 / 编译产物）");

        auto* check = new QTableWidgetItem();
        if (attrNone) {
            // 属性 none = 声明级"不发布"：勾选框不该还能点回来（IsVarExported 恒假）
            check->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable);
            check->setCheckState(Qt::Unchecked);
            check->setToolTip(tr("声明属性 {attribute 'symbol' := 'none'}：不对外发布"));
        } else {
            check->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled |
                            Qt::ItemIsSelectable);
            check->setCheckState(exported ? Qt::Checked : Qt::Unchecked);
            check->setToolTip(exported
                                  ? tr("勾选：该符号对外发布（OPC UA Vars 节点 / GetMap）")
                                  : tr("已取消导出：OPC UA 侧不再有该节点，变量本身仍在"));
        }
        m_table->setItem(r, ColExport, check);

        m_table->setItem(r, ColName, new QTableWidgetItem(qname));
        m_table->setItem(r, ColType, new QTableWidgetItem(qtype));
        m_table->setItem(r, ColSource, new QTableWidgetItem(source));
        m_table->setItem(r, ColAddr,
                         new QTableWidgetItem(known ? it->second.address : QString()));
        m_table->setItem(r, ColAccess,
                         new QTableWidgetItem(AccessText(name, type)));
        m_table->setItem(r, ColNode, new QTableWidgetItem(QStringLiteral("var.") + qname));
        paintRowExportState(r, exported);
        m_knownNames.insert(qname.toLower());

        // 聚合符号展开成子节点行。展开走 stengine/StTypeLeaves —— 与运行期建
        // 地址空间是同一个函数，页面上看到的 BrowseName 就是设备上会有的。
        if (!m_hasTypes || !StIsAggregateType(m_types, type)) continue;
        std::vector<StTypeLeaf> leaves;
        std::string why;
        if (!StExpandTypeLeaves(m_types, name, type, leaves, why)) {
            // 展开不了就在父行的类型单元格上说明原因：不造假子节点，也不装作没成员
            if (QTableWidgetItem* t = m_table->item(r, ColType))
                t->setToolTip(tr("未展开：%1").arg(QString::fromStdString(why)));
            continue;   // 成员名核不了：这一根下的名单项不判失效
        }
        m_expandedRoots.insert(qname.toLower());
        for (const auto& leaf : leaves) {
            const int cr = m_table->rowCount();
            m_table->insertRow(cr);
            const QString leafPath = QString::fromStdString(leaf.path);
            // 成员级属性（STRUCT 成员上的 {attribute 'symbol'}）比根声明更具体：
            // 有就听它的，没有才退回根属性。必须先记账再画权限格（AccessText 查表）。
            const SymbolAccess leafAttr =
                leaf.attrs.empty() ? SymbolAttributeAccessOf(doc, leaf.path)
                                   : SymbolAccessFromAttrs(leaf.attrs);
            m_attrAccess[LowerAscii(leaf.path)] = leafAttr;
            auto* nm = new QTableWidgetItem(QStringLiteral("└ ") + leafPath);
            // 子节点行记下根名：父行勾选变了要整组压暗/恢复
            nm->setData(Qt::UserRole, qname);
            // 成员注释（CODESYS 扩展 OPC UA 信息里的"包含属性"）：这里显示的
            // 正是设备端会写进节点 Description 的那一段，不是另算一遍。
            QString leafTip = tr("结构体成员 / 数组元素：名字就是 OPC UA 的 BrowseName，"
                                 "也是运行期的槽名");
            if (!leaf.comment.empty()) {
                leafTip += QStringLiteral("\n") +
                           tr("说明：%1").arg(QString::fromStdString(leaf.comment));
            }
            nm->setToolTip(leafTip);
            m_table->setItem(cr, ColName, nm);
            m_table->setItem(cr, ColType,
                             new QTableWidgetItem(QString::fromStdString(leaf.type)));
            m_table->setItem(cr, ColSource, new QTableWidgetItem(source));
            m_table->setItem(cr, ColAddr, new QTableWidgetItem());
            m_table->setItem(cr, ColAccess,
                             new QTableWidgetItem(AccessText(leaf.path, leaf.type)));
            m_table->setItem(cr, ColNode,
                             new QTableWidgetItem(QStringLiteral("var.") + leafPath));
            // 成员属性 none = 该子节点不发布：父符号勾着也画成"未导出"
            paintRowExportState(cr,
                                exported && leafAttr != SymbolAccess::None);
            m_knownNames.insert(leafPath.toLower());
        }
    }
    m_updating = false;
    refreshAccessCells();
    refreshStaleEntries();
}

void SymbolConfigDialog::paintRowExportState(int row, bool exported)
{
    // 未导出的行整行压暗：一眼能扫出"这些不在 OPC UA 里"，不用逐行看勾。
    // 用调色板的 Disabled/Text 而不是写死灰色 —— 深浅主题下都要看得清。
    const QColor c = QApplication::palette().color(QPalette::Disabled, QPalette::Text);
    for (int col = ColName; col <= ColNode; ++col) {
        if (QTableWidgetItem* it = m_table->item(row, col)) {
            if (exported)
                it->setData(Qt::ForegroundRole, QVariant());
            else
                it->setForeground(c);
        }
    }
}

void SymbolConfigDialog::paintAllExportStates()
{
    for (int r = 0; r < m_table->rowCount(); ++r) {
        const QTableWidgetItem* nm = m_table->item(r, ColName);
        if (nm == nullptr) continue;
        bool exported = false;
        if (const QTableWidgetItem* chk = m_table->item(r, ColExport)) {
            exported = chk->checkState() == Qt::Checked;
        } else {
            // 子节点跟随根符号：根取消导出，整组一起压暗
            const QString root = nm->data(Qt::UserRole).toString();
            exported = FindName(m_exclude, root.toStdString()) == m_exclude.end();
        }
        paintRowExportState(r, exported);
    }
}

void SymbolConfigDialog::toggleExported(const QString& name, bool exported)
{
    const std::string key = name.toStdString();
    auto it = FindName(m_exclude, key);
    if (exported) {
        if (it != m_exclude.end()) m_exclude.erase(it);
    } else if (it == m_exclude.end()) {
        m_exclude.push_back(key);
    }
    // 整表重刷压暗状态（被点的行不一定就是"当前行"，逐行按名单判最稳）
    paintAllExportStates();
    applyFilter();   // 顺带更新"导出 X"计数与当前过滤下的显示数
    emitConfig();
}

void SymbolConfigDialog::cycleAccess(int row)
{
    const QTableWidgetItem* nameIt = m_table->item(row, ColName);
    if (nameIt == nullptr) return;
    // 子节点行的文本带 "└ " 前缀，权限要按真实路径记
    QString raw = nameIt->text();
    if (raw.startsWith(QStringLiteral("└ "))) raw = raw.mid(2);
    const std::string name = raw.toStdString();
    // 属性是 Maximal：属性在时不接受名单改写（页面文字已说明），点一下不动
    if (AttributeAccessOf(name) != SymbolAccess::Auto) return;

    // 循环顺序照 CODESYS 符号配置的访问权点击顺序：读写 → 只写 → 只读 → 按类型。
    // "按类型"是本端的自动档（字符串族只读、其余读写），放在循环末尾当回落。
    auto ro = FindName(m_readOnly, name);
    auto rw = FindName(m_readWrite, name);
    auto wo = FindName(m_writeOnly, name);
    if (ro != m_readOnly.end()) {            // 只读 -> 按类型
        m_readOnly.erase(ro);
    } else if (rw != m_readWrite.end()) {    // 读写 -> 只写
        m_readWrite.erase(rw);
        if (FindName(m_writeOnly, name) == m_writeOnly.end())
            m_writeOnly.push_back(name);
    } else if (wo != m_writeOnly.end()) {    // 只写 -> 只读
        m_writeOnly.erase(wo);
        if (FindName(m_readOnly, name) == m_readOnly.end())
            m_readOnly.push_back(name);
    } else {                                 // 按类型 -> 读写
        m_readWrite.push_back(name);
    }

    refreshAccessCells();
    applyFilter();
    emitConfig();
}

QStringList SymbolConfigDialog::StaleEntries() const
{
    return m_staleEntries;
}

void SymbolConfigDialog::refreshStaleEntries()
{
    m_staleEntries.clear();
    auto scan = [this](const std::vector<std::string>& list, const char* tag) {
        for (const auto& raw : list) {
            const std::string low = LowerAscii(raw);
            if (low.empty()) continue;
            // 成员/下标项：根符号没展开成功就没有判断依据（核不了 ≠ 失效）
            const size_t cut = low.find_first_of(".[");
            if (cut != std::string::npos &&
                !m_expandedRoots.contains(QString::fromStdString(low.substr(0, cut))))
                continue;
            if (m_knownNames.contains(QString::fromStdString(low))) continue;
            m_staleEntries << QString::fromLatin1(tag) + QLatin1Char(':') +
                                  QString::fromStdString(raw);
        }
    };
    scan(m_exclude, "exclude");
    scan(m_readOnly, "readOnly");
    scan(m_readWrite, "readWrite");
    scan(m_writeOnly, "writeOnly");
    if (m_staleBtn != nullptr) {
        m_staleBtn->setEnabled(!m_staleEntries.isEmpty());
        m_staleBtn->setText(m_staleEntries.isEmpty()
                                ? tr("失效条目…")
                                : tr("失效条目（%1）…").arg(m_staleEntries.size()));
    }
    applyFilter();
}

void SymbolConfigDialog::RemoveStaleEntries(const QStringList& keys)
{
    if (keys.isEmpty()) return;
    QSet<QString> selected;
    for (const QString& k : keys) selected.insert(k);
    auto drop = [&selected](std::vector<std::string>& list, const char* tag) {
        const QString prefix = QString::fromLatin1(tag) + QLatin1Char(':');
        const auto it = std::remove_if(
            list.begin(), list.end(), [&](const std::string& n) {
                return selected.contains(prefix + QString::fromStdString(n));
            });
        const bool changed = it != list.end();
        list.erase(it, list.end());
        return changed;
    };
    bool changed = drop(m_exclude, "exclude");
    changed = drop(m_readOnly, "readOnly") || changed;
    changed = drop(m_readWrite, "readWrite") || changed;
    changed = drop(m_writeOnly, "writeOnly") || changed;
    if (!changed) return;   // 键对不上（含大小写不同）：什么都不发，不弄脏工程
    // 失效名字本来就不在表里：只重算压暗/权限格与统计，不改任何可见符号
    paintAllExportStates();
    refreshAccessCells();
    refreshStaleEntries();
    emitConfig();
}

void SymbolConfigDialog::showStaleEntries()
{
    if (m_staleEntries.isEmpty()) return;
    QDialog dlg(this);
    dlg.setWindowTitle(tr("失效条目"));
    auto* lay = new QVBoxLayout(&dlg);
    auto* hint = new QLabel(
        tr("下列名字还留在导出/读写权限名单里，但当前声明表中已经没有同名符号"
           "（改名或删声明后留下的旧名）。勾选“移除选中”只删这些名字，"
           "没勾的条目原样保留。"),
        &dlg);
    hint->setWordWrap(true);
    lay->addWidget(hint);

    auto* tree = new QTreeWidget(&dlg);
    tree->setColumnCount(2);
    tree->setHeaderLabels({tr("名单"), tr("名字")});
    tree->header()->setSectionResizeMode(1, QHeaderView::Stretch);
    auto group = [&](const QString& title) {
        auto* g = new QTreeWidgetItem(tree, {title, QString()});
        g->setFlags(g->flags() | Qt::ItemIsUserCheckable | Qt::ItemIsAutoTristate);
        g->setCheckState(0, Qt::Checked);
        return g;
    };
    QTreeWidgetItem* gEx = group(tr("取消导出"));
    QTreeWidgetItem* gRo = group(tr("强制只读"));
    QTreeWidgetItem* gRw = group(tr("强制读写"));
    QTreeWidgetItem* gWo = group(tr("强制只写"));
    for (const QString& key : m_staleEntries) {
        const int cut = key.indexOf(QLatin1Char(':'));
        if (cut <= 0) continue;
        const QString tag = key.left(cut);
        QTreeWidgetItem* g = tag == QLatin1String("exclude") ? gEx
                             : tag == QLatin1String("readOnly") ? gRo
                             : tag == QLatin1String("writeOnly") ? gWo
                                                                : gRw;
        auto* it = new QTreeWidgetItem(g, {QString(), key.mid(cut + 1)});
        it->setFlags(it->flags() | Qt::ItemIsUserCheckable);
        it->setCheckState(0, Qt::Checked);
        it->setData(1, Qt::UserRole, key);
    }
    tree->expandAll();
    lay->addWidget(tree, 1);

    auto* box = new QDialogButtonBox(&dlg);
    box->addButton(tr("移除选中"), QDialogButtonBox::AcceptRole);
    QPushButton* cancel = box->addButton(QDialogButtonBox::Cancel);
    cancel->setText(tr("取消"));
    QObject::connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(box);
    MDialog::ApplyChrome(&dlg);
    if (dlg.exec() != QDialog::Accepted) return;

    QStringList keys;
    for (QTreeWidgetItem* g : {gEx, gRo, gRw, gWo})
        for (int i = 0; i < g->childCount(); ++i) {
            QTreeWidgetItem* c = g->child(i);
            if (c->checkState(0) == Qt::Checked)
                keys << c->data(1, Qt::UserRole).toString();
        }
    RemoveStaleEntries(keys);
}

void SymbolConfigDialog::emitConfig()
{
    QStringList ex;
    QStringList ro;
    QStringList rw;
    QStringList wo;
    for (const auto& n : m_exclude) ex << QString::fromStdString(n);
    for (const auto& n : m_readOnly) ro << QString::fromStdString(n);
    for (const auto& n : m_readWrite) rw << QString::fromStdString(n);
    for (const auto& n : m_writeOnly) wo << QString::fromStdString(n);
    emit symbolConfigChanged(ex, ro, rw, wo);
}

int SymbolConfigDialog::ExportedCount() const
{
    int n = 0;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        const QTableWidgetItem* it = m_table->item(r, ColExport);
        if (it != nullptr && it->checkState() == Qt::Checked) ++n;
    }
    return n;
}

void SymbolConfigDialog::applyFilter()
{
    const QString needle = m_filter->text().trimmed();
    int shown = 0;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        bool hit = needle.isEmpty();
        if (!hit) {
            for (int c = ColName; c < ColNode && !hit; ++c) {
                if (const QTableWidgetItem* it = m_table->item(r, c))
                    hit = it->text().contains(needle, Qt::CaseInsensitive);
            }
        }
        m_table->setRowHidden(r, !hit);
        if (hit) ++shown;
    }
    const int children = m_table->rowCount() - m_count;
    QString stats = tr("符号 %1 个（导出 %2，子节点 %3，显示 %4）")
                        .arg(m_count)
                        .arg(ExportedCount())
                        .arg(children > 0 ? children : 0)
                        .arg(shown);
    if (!m_staleEntries.isEmpty())
        stats += tr(" · 名单失效 %1").arg(m_staleEntries.size());
    m_stats->setText(stats);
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
            QString cell;
            if (c == ColExport) {
                const QTableWidgetItem* it = m_table->item(r, ColExport);
                // 子节点没有勾选框：导出状态跟着根走，单元格留空
                if (it != nullptr)
                    cell = it->checkState() == Qt::Checked ? tr("是") : tr("否");
            } else if (const QTableWidgetItem* it = m_table->item(r, c)) {
                cell = it->text();
            }
            out += cell + (c + 1 < m_table->columnCount() ? QLatin1Char('\t')
                                                          : QLatin1Char('\n'));
        }
    }
    return out;
}

void SymbolConfigDialog::Reload(const ProjectDoc& doc, const StTypeTable* types)
{
    if (types != nullptr) {
        m_types = *types;
        m_hasTypes = true;
    } else {
        // 类型表现在拿不到（类型段有错 / include 找不到）：清掉旧表。沿用上一次的
        // 表会画出"用户已经改掉的成员"，比不展开更坏。
        m_types = StTypeTable{};
        m_hasTypes = false;
    }
    rebuild(doc);
}
