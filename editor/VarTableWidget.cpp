#include "VarTableWidget.h"

#include <QComboBox>
#include <QEvent>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QTableWidget>
#include <QToolTip>
#include <QVBoxLayout>
#include <algorithm>
#include <limits>

#include "VarDragTable.h"   // 拖变量入图（载荷约定与画布侧同源）

#include "ladderapp/st/StEngine.hpp"

namespace {

// IEC 基本数据类型：候选项直接取 stengine 的单一事实源，不再在编辑器里抄一份
// （原来这份缺 LINT/ULINT，且与解析/生成两侧清单各自漂移）。
const QStringList& TypeList()
{
    static const QStringList kList = [] {
        QStringList out;
        for (const auto& t : ladderapp::StBasicTypes())
            out << QString::fromLatin1(t.name);
        return out;
    }();
    return kList;
}

// ST 模式类别用完整关键字；通用模式沿用短名
// VAR_STAT 只在 FUNCTION_BLOCK 里合法（StParser 会在别处点名拒绝），放在末尾
// 以保持既有下拉项的索引不变（类别是按名字往返的，不是按序号）
const char* const kClasses[] = {"VAR", "VAR_INPUT", "VAR_OUTPUT", "VAR_IN_OUT",
                                "VAR_TEMP", "VAR_GLOBAL", "VAR_EXTERNAL",
                                "VAR_STAT"};
constexpr int kClassCount = int(sizeof(kClasses) / sizeof(kClasses[0]));

// 网络公开性（CODESYS 的"网络公开"列）：默认/公开/私有
const char* const kAccess[] = {"", "public", "private"};

int TypeIndex(const QString& t)
{
    const QStringList& list = TypeList();
    for (int i = 0; i < list.size(); ++i)
        if (list[i].compare(t, Qt::CaseInsensitive) == 0)
            return i;
    return list.indexOf(QStringLiteral("INT"));  // 未识别类型回退到 INT
}

// 类别名 -> 表格行类别序号（兼容 INPUT/OUTPUT 等短名）
int ClassIndex(const QString& c)
{
    const QString s = c.trimmed().toUpper();
    for (int i = 0; i < kClassCount; ++i)
        if (s == QLatin1String(kClasses[i])) return i;
    // 短名回退
    if (s == QLatin1String("INPUT"))    return 1;
    if (s == QLatin1String("OUTPUT"))   return 2;
    if (s == QLatin1String("IN_OUT"))   return 3;
    if (s == QLatin1String("TEMP"))     return 4;
    if (s == QLatin1String("GLOBAL"))   return 5;
    if (s == QLatin1String("EXTERNAL")) return 6;
    return 0;  // VAR
}

QString ClassName(int idx)
{
    return idx >= 0 && idx < kClassCount ? QLatin1String(kClasses[idx])
                                         : QStringLiteral("VAR");
}

int AccessIndex(const QString& a)
{
    for (int i = 0; i < int(sizeof(kAccess) / sizeof(kAccess[0])); ++i)
        if (a.compare(QLatin1String(kAccess[i]), Qt::CaseInsensitive) == 0) return i;
    return 0;
}

// 可勾选单元格（保持/常量两列用）
QTableWidgetItem* CheckItem(bool on)
{
    auto* it = new QTableWidgetItem;
    it->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled | Qt::ItemIsSelectable);
    it->setCheckState(on ? Qt::Checked : Qt::Unchecked);
    return it;
}

// 复制行生成不冲突的新变量名：Sensor1 -> Sensor2、Motor01 -> Motor02、Enable -> Enable2
QString NextUniqueVarName(const QString& orig, const QStringList& existing)
{
    auto existsCi = [&existing](const QString& cand) {
        for (const QString& n : existing)
            if (n.compare(cand, Qt::CaseInsensitive) == 0) return true;
        return false;
    };
    const QString trimmed = orig.trimmed();
    if (trimmed.isEmpty()) {
        int n = 1;
        QString cand = QStringLiteral("Var");
        while (existsCi(cand)) cand = QStringLiteral("Var") + QString::number(++n);
        return cand;
    }
    static const QRegularExpression reTrail(QStringLiteral("^(.*?)(\\d+)$"));
    const auto m = reTrail.match(trimmed);
    QString prefix = trimmed;
    qint64 num = 2;
    int padWidth = 0;
    if (m.hasMatch()) {
        bool numOk = false;
        const qint64 parsed = m.captured(2).toLongLong(&numOk);
        if (numOk && parsed < (std::numeric_limits<qint64>::max)()) {
            prefix = m.captured(1);
            const QString digits = m.captured(2);
            padWidth = digits.startsWith(QLatin1Char('0')) ? digits.size() : 0;
            num = parsed + 1;
        }
    }
    for (;;) {
        const QString numStr = padWidth > 0
                                   ? QStringLiteral("%1").arg(num, padWidth, 10, QLatin1Char('0'))
                                   : QString::number(num);
        const QString cand = prefix + numStr;
        if (!existsCi(cand)) return cand;
        ++num;
    }
}

} // namespace

VarTableWidget::VarTableWidget(bool global, QWidget* parent, bool stMode)
    : QWidget(parent), m_global(global), m_stMode(stMode)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);

    if (m_stMode) {
        // ST 模式列序与 CODESYS 声明表一致：十列声明列 + 运行期插进来的「值/准备值」
        // 两列（初始隐藏，SetMonitorMode(true) 才展开）。
        m_colCls = 0; m_colName = 1; m_colAddr = 2; m_colType = 3;
        m_colInit = 4; m_colValue = 5; m_colPrep = 6; m_colRetain = 7;
        m_colConst = 8; m_colAccess = 9; m_colComment = 10; m_colAttrs = 11;
    } else {
        m_colName = 0; m_colCls = 1; m_colType = 2; m_colInit = 3;
    }

    // 顶部过滤栏（离线编辑与在线监控态均可用，按名称/类型/地址/注释即时过滤）
    auto* filterRow = new QHBoxLayout;
    filterRow->setContentsMargins(0, 0, 0, 4);
    filterRow->setSpacing(6);
    m_filterEdit = new QLineEdit(this);
    m_filterEdit->setObjectName(QStringLiteral("varFilterEdit"));
    m_filterEdit->setClearButtonEnabled(true);
    m_filterEdit->setPlaceholderText(tr("过滤变量（名称 / 类型 / 地址 / 注释，Esc 清空）"));
    m_filterEdit->installEventFilter(this);
    m_filterCount = new QLabel(this);
    m_filterCount->setObjectName(QStringLiteral("varFilterCount"));
    m_filterCount->setVisible(false);
    filterRow->addWidget(m_filterEdit, 1);
    filterRow->addWidget(m_filterCount);
    lay->addLayout(filterRow);
    connect(m_filterEdit, &QLineEdit::textChanged, this, [this](const QString&) {
        applyFilter();
    });

    const int cols = m_stMode ? 12 : 4;
    // VarDragTable：把这一行的变量名拖到梯形图画布上（落成触点/线圈）。
    // 列数必须在这里就设好：下面的 setHorizontalHeaderItem(i, ...) 是按列号进去的，
    // 零列的表会让表头断言 "visual != -1"（列不存在就谈不上第几个）。
    auto* dragTable = new VarDragTable(this);
    dragTable->setColumnCount(cols);
    dragTable->nameOfRow = [this](int row) {
        auto* it = m_table->item(row, m_colName);
        return it != nullptr ? it->text() : QString();
    };
    m_table = dragTable;
    m_table->installEventFilter(this);
    QStringList headers{tr("名称"), tr("类别"), tr("类型"), tr("初始值")};
    if (m_stMode)
        headers = {tr("类别"), tr("名称"), tr("地址"), tr("数据类型"), tr("初值"),
                   tr("值"), tr("准备值"), tr("保持"), tr("常量"), tr("网络公开"),
                   tr("注释"), tr("特性")};
    for (int i = 0; i < headers.size(); ++i)
        m_table->setHorizontalHeaderItem(i, new QTableWidgetItem(headers[i]));
    m_table->horizontalHeader()->setMinimumSectionSize(44);
    m_table->horizontalHeader()->setSectionResizeMode(m_colName, QHeaderView::Stretch);
    for (int c : {m_colCls, m_colType, m_colInit, m_colAddr, m_colAccess,
                  m_colValue, m_colPrep, m_colRetain, m_colConst, m_colComment,
                  m_colAttrs}) {
        if (c < 0) continue;
        // 勾选列保持紧凑固定，其余列均允许拖拽调宽（长注释/数组类型不再被截断）
        const bool isCheckCol = (c == m_colRetain || c == m_colConst);
        m_table->horizontalHeader()->setSectionResizeMode(
            c, isCheckCol ? QHeaderView::Fixed : QHeaderView::Interactive);
        // 类别/网络公开两列是下拉框，80px 会把 "VAR_INPUT" 截成 "VAR_INP"
        const int w = c == m_colComment ? 160
                    : c == m_colType     ? 130
                    : c == m_colCls      ? 112
                    : c == m_colAccess   ? 96
                    : isCheckCol         ? 52
                    // 值/准备值列要给足宽度：BOOL 只画 FALSE，UINT 要画满
                    // "2#0000000000000000" 才不被截成 "2#0000…"，而截断会让人
                    // 以为值不对（这两列是运行期唯一的读数处）
                    : (c == m_colValue || c == m_colPrep) ? 140
                                          : 80;
        m_table->setColumnWidth(c, w);
    }
    // 运行期两列离线时收起（值/准备值只在监控态有意义）
    for (int c : {m_colValue, m_colPrep}) {
        if (c < 0) continue;
        m_table->setColumnHidden(c, true);
    }
    m_table->verticalHeader()->setVisible(false);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    if (m_global)
        m_table->hideColumn(m_colCls);
    lay->addWidget(m_table);

    // 行操作
    auto* btnRowHost = new QWidget(this);
    m_btnRow = btnRowHost;
    auto* btnRow = new QHBoxLayout(btnRowHost);
    btnRow->setContentsMargins(0, 4, 0, 0);
    auto* btnAdd = new QPushButton(tr("添加变量"), btnRowHost);
    auto* btnDup = new QPushButton(tr("复制行"), btnRowHost);
    btnDup->setToolTip(tr("复制当前选中变量行并自动递增尾号 (Ctrl+D)"));
    auto* btnDel = new QPushButton(tr("删除选中"), btnRowHost);
    btnRow->addWidget(btnAdd);
    btnRow->addWidget(btnDup);
    btnRow->addWidget(btnDel);
    connect(btnDup, &QPushButton::clicked, this, [this] { DuplicateSelectedRow(); });
    if (m_stMode) {
        // 行序就是生成源码的声明顺序，CODESYS 也给了上下移按钮
        auto* btnUp = new QPushButton(tr("上移"), btnRowHost);
        auto* btnDown = new QPushButton(tr("下移"), btnRowHost);
        btnRow->addWidget(btnUp);
        btnRow->addWidget(btnDown);
        connect(btnUp, &QPushButton::clicked, this, [this] { moveSelected(-1); });
        connect(btnDown, &QPushButton::clicked, this, [this] { moveSelected(1); });
    }
    btnRow->addStretch(1);
    lay->addWidget(btnRowHost);
    connect(btnAdd, &QPushButton::clicked, this, [this] {
        const int row = m_table->rowCount();
        QString base = QStringLiteral("Var");
        QString name = base;
        int n = 1;
        auto names = Names();
        while (names.contains(name))
            name = base + QString::number(++n);
        m_updating = true;
        addRow({"", "BOOL",
                m_global ? "GLOBAL" : (m_stMode ? "VAR_INPUT" : "VAR"), 0});
        m_table->item(row, m_colName)->setText(name);
        m_updating = false;
        snapshotNames();
        applyEditability();
        m_table->setRowHidden(row, false);
        emit changed();
        m_table->setCurrentCell(row, m_colName);
    });
    connect(btnDel, &QPushButton::clicked, this, [this] {
        const auto rows = m_table->selectionModel()->selectedRows();
        // 先把被删行的名字收下来：removeRow 之后行号重排，事后再认领就只剩"表变了"。
        // 空名行跳过（没有对应变量，重构侧无对象可删）。
        QStringList deleted;
        for (const auto& mi : rows) {
            const int r = mi.row();
            if (r < 0 || r >= m_table->rowCount()) continue;
            if (QTableWidgetItem* it = m_table->item(r, m_colName)) {
                const QString nm = it->text().trimmed();
                if (!nm.isEmpty()) deleted << nm;
            }
        }
        m_updating = true;
        for (int i = rows.size() - 1; i >= 0; --i)
            m_table->removeRow(rows[i].row());
        m_updating = false;
        snapshotNames();   // 行号变了：旧名快照跟着重排
        applyFilter();
        emit changed();
        // 专门的"这些变量没了"信号（对齐文档 §6.2）：宿主据此做删变量重构。
        // 只在真有删除时发；changed() 先发但语义只是"表变了"。
        if (!deleted.isEmpty()) emit variablesDeleted(deleted);
    });

    connect(m_table, &QTableWidget::cellChanged, this,
            &VarTableWidget::onCellChanged);
}

// 行结构变了（整表重灌/增行/删行）就照当前表格重来一遍快照
void VarTableWidget::snapshotNames()
{
    m_rowNames.clear();
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto* it = m_table->item(r, m_colName);
        m_rowNames.push_back(it != nullptr ? it->text().trimmed() : QString());
    }
}

void VarTableWidget::SetVars(const std::vector<ladderapp::VarDecl>& vars)
{
    m_updating = true;
    m_table->setRowCount(0);
    for (const auto& v : vars)
        addRow(v);
    m_updating = false;
    snapshotNames();
    // 行重建了，行号对不上 m_liveText 的键：清掉，否则刷新会以为新行里的字
    // 是"用户改过的"而永远不覆盖。
    m_liveText.clear();
    // 行是重建的，各格 flags 又回到默认可编辑 —— 监控态下必须重挂只读，
    // 否则重新灌一次声明（切视图/工程重载）就把监控态的只读放开了。
    applyEditability();
    applyFilter();
}

void VarTableWidget::SetFilterText(const QString& text)
{
    if (m_filterEdit != nullptr)
        m_filterEdit->setText(text);
}

QString VarTableWidget::FilterText() const
{
    return m_filterEdit != nullptr ? m_filterEdit->text() : QString();
}

int VarTableWidget::VisibleRowCount() const
{
    int shown = 0;
    for (int r = 0; r < m_table->rowCount(); ++r)
        if (!m_table->isRowHidden(r)) ++shown;
    return shown;
}

void VarTableWidget::applyFilter()
{
    const QString needle = m_filterEdit != nullptr ? m_filterEdit->text().trimmed() : QString();
    const int total = m_table->rowCount();
    if (needle.isEmpty()) {
        for (int r = 0; r < total; ++r)
            m_table->setRowHidden(r, false);
        if (m_filterCount != nullptr) {
            m_filterCount->clear();
            m_filterCount->setVisible(false);
        }
        return;
    }
    int shown = 0;
    for (int r = 0; r < total; ++r) {
        auto cellText = [&](int col) -> QString {
            if (col < 0) return QString();
            if (auto* cb = qobject_cast<QComboBox*>(m_table->cellWidget(r, col)))
                return cb->currentText();
            if (auto* it = m_table->item(r, col))
                return it->text();
            return QString();
        };
        const bool match =
            cellText(m_colName).contains(needle, Qt::CaseInsensitive) ||
            cellText(m_colType).contains(needle, Qt::CaseInsensitive) ||
            cellText(m_colCls).contains(needle, Qt::CaseInsensitive) ||
            cellText(m_colAddr).contains(needle, Qt::CaseInsensitive) ||
            cellText(m_colInit).contains(needle, Qt::CaseInsensitive) ||
            cellText(m_colComment).contains(needle, Qt::CaseInsensitive) ||
            cellText(m_colAttrs).contains(needle, Qt::CaseInsensitive) ||
            (m_monitorMode && cellText(m_colValue).contains(needle, Qt::CaseInsensitive));
        m_table->setRowHidden(r, !match);
        if (match) ++shown;
    }
    if (m_filterCount != nullptr) {
        m_filterCount->setText(tr("显示 %1 / %2").arg(shown).arg(total));
        m_filterCount->setVisible(true);
    }
}

bool VarTableWidget::DuplicateSelectedRow()
{
    if (m_monitorMode || !isEnabled()) return false;
    const int row = m_table->currentRow();
    if (row < 0 || row >= m_table->rowCount() || m_table->isRowHidden(row)) return false;
    ladderapp::VarDecl copy = rowToVar(row);
    const QString newName = NextUniqueVarName(QString::fromStdString(copy.name), Names());
    copy.name = newName.toStdString();
    const int insertAt = row + 1;
    m_updating = true;
    addRow(copy, insertAt);
    m_updating = false;
    snapshotNames();
    applyEditability();
    applyFilter();
    m_table->setRowHidden(insertAt, false);
    m_table->setCurrentCell(insertAt, m_colName);
    emit changed();
    return true;
}

bool VarTableWidget::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_filterEdit && event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape && !m_filterEdit->text().isEmpty()) {
            m_filterEdit->clear();
            return true;
        }
    }
    if (watched == m_table &&
        (event->type() == QEvent::ShortcutOverride || event->type() == QEvent::KeyPress)) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_D && ke->modifiers() == Qt::ControlModifier) {
            if (!m_monitorMode && isEnabled()) {
                if (event->type() == QEvent::ShortcutOverride) {
                    event->accept();
                    return true;
                }
                if (DuplicateSelectedRow()) return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void VarTableWidget::addRow(const ladderapp::VarDecl& v, int insertAt)
{
    const int row = (insertAt >= 0 && insertAt <= m_table->rowCount())
                        ? insertAt
                        : m_table->rowCount();
    m_table->insertRow(row);
    m_table->setItem(row, m_colName, new QTableWidgetItem(QString::fromStdString(v.name)));

    auto* clsBox = new QComboBox;
    for (int i = 0; i < kClassCount; ++i)
        clsBox->addItem(QLatin1String(kClasses[i]));
    clsBox->setCurrentIndex(ClassIndex(QString::fromStdString(v.cls)));
    m_table->setItem(row, m_colCls, new QTableWidgetItem);
    m_table->setCellWidget(row, m_colCls, clsBox);

    auto* typeBox = new QComboBox;
    for (const QString& t : TypeList())
        typeBox->addItem(t);
    if (m_stMode) {
        // ST：类型可自由输入（ARRAY/POINTER/自定义类型等），基本类型作候选
        typeBox->setEditable(true);
        typeBox->setCurrentText(QString::fromStdString(v.type));
    } else {
        typeBox->setCurrentIndex(TypeIndex(QString::fromStdString(v.type)));
    }
    m_table->setItem(row, m_colType, new QTableWidgetItem);
    m_table->setCellWidget(row, m_colType, typeBox);

    // 初值：ST 模式为文本（FALSE/'abc'/Mode#OFF 等），通用模式为数值
    m_table->setItem(row, m_colInit, new QTableWidgetItem(
        m_stMode ? QString::fromStdString(v.initText)
                 : QString::number(v.init)));

    if (!m_stMode) {
        // 四列模式没有 CODESYS 的扩展列，只连基本信号
        connect(clsBox, &QComboBox::currentIndexChanged, this, [this](int) {
            if (!m_updating) emit changed();
        });
        connect(typeBox, &QComboBox::currentIndexChanged, this, [this](int) {
            if (!m_updating) emit changed();
        });
        return;
    }

    m_table->setItem(row, m_colAddr,
                     new QTableWidgetItem(QString::fromStdString(v.address)));
    // 运行期两列：「值」逐帧刷快照，「准备值」记已下发未体现的值。两者都是
    // 运行态读数，不参与 Vars() 往返（声明文本里没有它们）。
    if (m_colValue >= 0) {
        m_table->setItem(row, m_colValue, new QTableWidgetItem);
        m_table->setItem(row, m_colPrep, new QTableWidgetItem);
    }
    m_table->setItem(row, m_colRetain, CheckItem(v.retain));
    m_table->setItem(row, m_colConst, CheckItem(v.constant));

    auto* accBox = new QComboBox;
    accBox->addItem(tr("默认"));
    accBox->addItem(QObject::tr("public"));
    accBox->addItem(QObject::tr("private"));
    accBox->setCurrentIndex(AccessIndex(QString::fromStdString(v.access)));
    m_table->setItem(row, m_colAccess, new QTableWidgetItem);
    m_table->setCellWidget(row, m_colAccess, accBox);

    m_table->setItem(row, m_colComment,
                     new QTableWidgetItem(QString::fromStdString(v.comment)));
    m_table->setItem(row, m_colAttrs,
                     new QTableWidgetItem(QString::fromStdString(v.attrs)));

    connect(clsBox, &QComboBox::currentIndexChanged, this, [this](int) {
        if (!m_updating) emit changed();
    });
    connect(typeBox, &QComboBox::currentIndexChanged, this, [this](int) {
        if (!m_updating) emit changed();
    });
    connect(typeBox, &QComboBox::editTextChanged, this, [this](const QString&) {
        if (!m_updating) emit changed();
    });
    connect(accBox, &QComboBox::currentIndexChanged, this, [this](int) {
        if (!m_updating) emit changed();
    });
}

ladderapp::VarDecl VarTableWidget::rowToVar(int r) const
{
    ladderapp::VarDecl v;
    v.name = m_table->item(r, m_colName)->text().toStdString();
    auto* clsBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, m_colCls));
    auto* typeBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, m_colType));
    v.cls = m_global ? "GLOBAL"
                     : ClassName(clsBox ? clsBox->currentIndex() : 0).toStdString();
    v.type = typeBox ? typeBox->currentText().trimmed().toStdString() : "INT";
    const QString initText = m_table->item(r, m_colInit)->text().trimmed();
    if (m_stMode) {
        v.initText = initText.toStdString();
        v.init = initText.toLongLong(nullptr, 0);
    } else {
        v.init = initText.toLongLong();
    }
    if (m_colAddr >= 0)
        v.address = m_table->item(r, m_colAddr)->text().trimmed().toStdString();
    if (m_colRetain >= 0)
        v.retain = m_table->item(r, m_colRetain)->checkState() == Qt::Checked;
    if (m_colConst >= 0)
        v.constant = m_table->item(r, m_colConst)->checkState() == Qt::Checked;
    if (m_colAccess >= 0) {
        auto* accBox = qobject_cast<QComboBox*>(m_table->cellWidget(r, m_colAccess));
        const int idx = accBox ? accBox->currentIndex() : 0;
        if (idx > 0 && idx < int(sizeof(kAccess) / sizeof(kAccess[0])))
            v.access = kAccess[idx];
    }
    if (m_colComment >= 0)
        v.comment = m_table->item(r, m_colComment)->text().toStdString();
    if (m_colAttrs >= 0)
        v.attrs = m_table->item(r, m_colAttrs)->text().trimmed().toStdString();
    return v;
}

std::vector<ladderapp::VarDecl> VarTableWidget::Vars() const
{
    std::vector<ladderapp::VarDecl> out;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        ladderapp::VarDecl v = rowToVar(r);
        if (!v.name.empty())
            out.push_back(std::move(v));
    }
    return out;
}

QStringList VarTableWidget::Names() const
{
    QStringList out;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        const QString n = m_table->item(r, m_colName)->text();
        if (!n.isEmpty())
            out << n;
    }
    return out;
}

// 整行搬走：行序就是生成源码的声明顺序。走 Vars()/SetVars() 往返，比逐格
// 交换 item+cellWidget 稳（setCellWidget 会删掉目标格上的旧控件）。
int VarTableWidget::VarIndexOfRow(int row) const
{
    if (row < 0 || row >= m_table->rowCount()) return -1;
    int vi = 0;
    for (int r = 0; r < row; ++r)
        if (!m_table->item(r, m_colName)->text().isEmpty()) ++vi;
    // 本行自己没名字就没有对应变量可搬
    if (m_table->item(row, m_colName)->text().isEmpty()) return -1;
    return vi;
}

void VarTableWidget::moveSelected(int delta)
{
    const int row = m_table->currentRow();
    const int to = row + delta;
    if (row < 0 || to < 0 || to >= m_table->rowCount()) return;
    std::vector<ladderapp::VarDecl> vars = Vars();
    // Vars() 会跳过空名行，所以"表行号"与"vars 下标"不是同一套编号。原来的写法
    // 直接拿表行号当 vars 下标用：只要表里存在空名行（新建一行还没起名就是典型），
    // 就会搬错变量，或者在 row >= vars.size() 时直接 return —— 表现为"上移/下移
    // 偶尔按了没反应/搬错了行"。这里按名映射。
    const int vi = VarIndexOfRow(row);
    const int vj = VarIndexOfRow(to);
    if (vi < 0 || vj < 0) return;
    std::swap(vars[size_t(vi)], vars[size_t(vj)]);
    SetVars(vars);
    m_table->setCurrentCell(to, m_colName);
    emit changed();
}

void VarTableWidget::onCellChanged(int row, int col)
{
    if (m_updating || m_valueUpdating) return;
    // 「值」列的改动不是声明改动：它是"把这一格下装/强制成这个值"的动作。
    // 声明文本一个字都没动，所以既不 emit changed()（否则 PouDeclPane 会按
    // Vars() 重排声明、把工程标脏），也不回写声明 —— 只发请求给宿主。
    if (col == m_colValue && m_monitorMode) {
        auto* cell = m_table->item(row, m_colValue);
        if (cell == nullptr) return;
        const QString key = RowKey(row);
        if (key.isEmpty()) return;
        // 先落准备值（运行时还没体现这一格），值真的对上后由 SetLiveValues 清掉
        m_prepared[key] = cell->text();
        repaintPrepared();
        emit forceRequested(m_table->item(row, m_colName)->text(), cell->text());
        return;
    }
    // 名称列保持唯一：重名时提示并拒绝。IEC 61131-3 的 POU 内变量名必须唯一，
    // 撞名只能拒绝。关键是**别把用户刚敲的字悄悄抹掉** —— 原实现直接 setText("")
    // 覆盖掉，界面上一个字都没解释，而紧接着的 emit changed() 会让 PouDeclPane
    // 按 Vars() 重新生成声明文本（空名行被跳过），这一行的名字就此永久丢失。
    // 现在保留用户输入并在单元格里给出原因，同时把光标留在原处。
    if (col == m_colName) {
        const QString name = m_table->item(row, m_colName)->text();
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (r != row && m_table->item(r, m_colName)->text() == name) {
                QTableWidgetItem* cell = m_table->item(row, m_colName);
                cell->setToolTip(
                    tr("变量名 %1 重复（第 %2 行已有同名变量），请换一个").arg(name).arg(r + 1));
                QToolTip::showText(m_table->viewport()->mapToGlobal(
                                       m_table->visualItemRect(cell).bottomLeft()),
                                   cell->toolTip(), m_table);
                m_table->editItem(cell);
                return;   // 拒绝这次改名：不再 emit changed()，让用户改完再提交
            }
        }
        m_table->item(row, m_colName)->setToolTip(QString());
    }
    // 改名：报出旧名，宿主据此做"顺带改引用"的重命名重构。快照可能比表格旧
    // （比如刚 SetVars 过），所以两种情形都按"快照里有就用它"处理。
    QString oldName;
    if (col == m_colName && row >= 0 && row < int(m_rowNames.size()))
        oldName = m_rowNames[row];
    if (col == m_colName && row >= 0 && row < int(m_rowNames.size()))
        m_rowNames[row] = m_table->item(row, m_colName)->text().trimmed();
    emit changed();
    if (col == m_colName && !oldName.isEmpty() &&
        oldName != m_table->item(row, m_colName)->text().trimmed())
        emit nameRenamed(oldName, m_table->item(row, m_colName)->text().trimmed());
}

//-----------------------------------------------------------------------------
// 监控态（运行模式）：声明与监控合一个控件
//-----------------------------------------------------------------------------

QString VarTableWidget::RowKey(int row) const
{
    if (row < 0 || row >= m_table->rowCount()) return QString();
    auto* it = m_table->item(row, m_colName);
    if (it == nullptr) return QString();
    const QString raw = it->text();
    if (row < m_rowKeyCache.size() && m_rowKeyCache[row].first == raw)
        return m_rowKeyCache[row].second;
    if (m_rowKeyCache.size() < m_table->rowCount())
        m_rowKeyCache.resize(m_table->rowCount());
    QString key = raw.trimmed().toLower();
    m_rowKeyCache[row] = {raw, key};
    return key;
}

void VarTableWidget::SetMonitorMode(bool on)
{
    if (m_monitorMode == on) return;
    // 整段都是"视图/可编辑性"的变化，不是用户改数据：隐藏值列、收起行操作、
    // 清运行值列、重挂各格 flags。其中 setText/setFlags 都会走 Qt 的
    // cellChanged -> onCellChanged，而那里把"非值列的改动"当成用户在改声明，
    // 末了 emit changed()。上游 PouDeclPane 接的正是 changed -> 按 Vars() 重排
    // 声明文本 + 通知宿主 setDirty(true) —— 于是**起停调试（进/出运行监控态）
    // 就把工程标脏**，还白改一次用户手写的声明。
    // m_updating 的语义就是"程序在改表，别当用户输入"，这里整段套上。
    const bool wasUpdating = m_updating;
    m_updating = true;
    m_monitorMode = on;
    for (int c : {m_colValue, m_colPrep}) {
        if (c < 0) continue;
        m_table->setColumnHidden(c, !on);
    }
    // 运行模式下声明结构不能改：行操作（添加/删除/上下移）整行收起
    if (m_btnRow != nullptr) m_btnRow->setVisible(!on);
    if (!on) {
        // 离开监控态：准备值已无意义（值列都收起了），一并清掉
        m_prepared.clear();
        m_liveText.clear();
        m_valueUpdating = true;
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (m_colValue >= 0 && m_table->item(r, m_colValue))
                m_table->item(r, m_colValue)->setText(QString());
            if (m_colPrep >= 0 && m_table->item(r, m_colPrep))
                m_table->item(r, m_colPrep)->setText(QString());
        }
        m_valueUpdating = false;
    }
    applyEditability();
    m_updating = wasUpdating;
}

void VarTableWidget::applyEditability()
{
    // 同上：只动 flags 与 tooltip，一格数据都没改。setFlags 在 Qt 内部会走
    // itemChanged -> cellChanged，不挡住就会从 onCellChanged 尾巴上 emit changed()。
    // （SetVars 也调这里：那时 m_loading 通常已经挡住，但声明区的调用方不该依赖
    //  上游的闸门，闸门就近装在这一层。）
    const bool wasUpdating = m_updating;
    m_updating = true;
    const bool ro = m_monitorMode;   // ro = 监控态：声明只读，只有「值」列可写
    for (int r = 0; r < m_table->rowCount(); ++r) {
        for (int c : {m_colCls, m_colName, m_colAddr, m_colType, m_colInit,
                      m_colRetain, m_colConst, m_colComment, m_colAttrs}) {
            if (c < 0) continue;
            auto* it = m_table->item(r, c);
            if (it == nullptr) continue;
            Qt::ItemFlags f = it->flags();
            // 保持/常量两列是勾选格：监控态收掉可勾选与可编辑，离线态恢复可勾选并保持不可直接编辑文本
            const bool isCheckCol = (c == m_colRetain || c == m_colConst);
            if (ro) {
                f &= ~(Qt::ItemIsEditable | Qt::ItemIsUserCheckable);
            } else if (isCheckCol) {
                f |= Qt::ItemIsUserCheckable;
                f &= ~Qt::ItemIsEditable;
            } else {
                f |= Qt::ItemIsEditable;
            }
            it->setFlags(f);
        }
        // 类别/数据类型/网络公开是下拉控件：setEnabled 才真的锁得住
        for (int c : {m_colCls, m_colType, m_colAccess}) {
            if (c < 0) continue;
            if (auto* cb = qobject_cast<QComboBox*>(m_table->cellWidget(r, c)))
                cb->setEnabled(!ro);
        }
        if (m_colValue >= 0) {
            if (auto* it = m_table->item(r, m_colValue)) {
                // 「值」列在监控态可编辑：改它就是下装/强制该变量
                Qt::ItemFlags f = it->flags();
                if (ro) f |= Qt::ItemIsEditable;
                else f &= ~Qt::ItemIsEditable;
                it->setFlags(f);
                it->setToolTip(ro ? tr("运行中：改这一格即向运行时下装/强制该变量")
                                  : QString());
            }
            if (auto* it = m_table->item(r, m_colPrep)) {
                it->setFlags(it->flags() & ~Qt::ItemIsEditable);
                it->setToolTip(tr("已下发、尚未在「值」列体现的值"));
            }
        }
    }
    m_updating = wasUpdating;
}

void VarTableWidget::SetLiveValues(const std::map<std::string, long long>& numeric,
                                   const std::map<std::string, std::string>& text)
{
    if (!m_monitorMode || m_colValue < 0) return;
    // 值形态那份优先：整数视图会把 REAL 显示成 0、把 STRING 显示成空
    QMap<QString, QString> vals;   // 小写名 -> 值文本
    for (const auto& kv : numeric)
        vals.insert(QString::fromStdString(kv.first).toLower(), QString::number(kv.second));
    for (const auto& kv : text)   // 值形态那份覆盖整数那份（下面这轮在后）
        vals.insert(QString::fromStdString(kv.first).toLower(),
                    QString::fromStdString(kv.second));
    SetLiveValuesLowered(vals);
}

// 监视帧的共用入口（宿主一帧只建一次表，见 EditorWindow::onMonitorVars）：
// 旧入口每调一次就把整帧快照重建一张 map，而页签数 × 变量数 才是乘数 ——
// 十个页签开三个 POU 就能把这轮白做的分配放大到几十万次/秒。
void VarTableWidget::SetLiveValuesLowered(const QMap<QString, QString>& lowerVals)
{
    if (!m_monitorMode || m_colValue < 0) return;

    m_valueUpdating = true;   // 下面的 setText 会触发 cellChanged，别当成用户输入
    bool preparedChanged = false;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        const QString key = RowKey(r);
        if (key.isEmpty()) continue;
        const auto it = lowerVals.constFind(key);
        const QString shown = it == lowerVals.constEnd() ? QString() : it.value();
        if (auto* cell = m_table->item(r, m_colValue)) {
            // 只覆盖"上次是我们写进去的那个文本"。用户一改（正在敲或已提交），
            // cell 里的字就和 m_liveText 对不上，这时不能拿快照盖掉他的手笔。
            const auto prev = m_liveText.find(r);
            const bool ours = prev == m_liveText.end() || prev->second == cell->text();
            if (ours) {
                if (cell->text() != shown) cell->setText(shown);
                if (prev == m_liveText.end() || prev->second != shown)
                    m_liveText[r] = shown;
            }
        }
        // 准备值与实际值一致 = 已被运行时接受，收掉
        auto pit = m_prepared.find(key);
        if (pit != m_prepared.end() && pit->second == shown) {
            m_prepared.erase(pit);
            preparedChanged = true;
        }
    }
    m_valueUpdating = false;
    if (preparedChanged) repaintPrepared();
}

void VarTableWidget::SetPrepared(const QString& name, const QString& value)
{
    const QString key = name.trimmed().toLower();
    if (key.isEmpty()) return;
    m_prepared[key] = value;
    // 强制已被运行时接受，这一格交还给快照刷新。不做这一步，"格子里的字与
    // m_liveText 对不上就跳过"的守卫会永远挡住它 —— 格子停在用户敲的字上，
    // 之后即使真值回来了也显示不出来（强制失败时正好该这样，成功时就不该）。
    for (int r = 0; r < m_table->rowCount(); ++r) {
        if (RowKey(r) != key) continue;
        if (auto* cell = m_table->item(r, m_colValue)) m_liveText[r] = cell->text();
        break;
    }
    repaintPrepared();
}

void VarTableWidget::ClearPrepared()
{
    if (m_prepared.empty()) return;
    m_prepared.clear();
    // 强制被拒：格子还留着用户敲的字，把它交回快照，下一帧恢复成真值，
    // 而不是把一个没生效的值挂在界面上让人以为已经下装。
    m_liveText.clear();
    repaintPrepared();
}

void VarTableWidget::repaintPrepared()
{
    if (m_colPrep < 0) return;
    m_valueUpdating = true;
    for (int r = 0; r < m_table->rowCount(); ++r) {
        auto* cell = m_table->item(r, m_colPrep);
        if (cell == nullptr) continue;
        const QString key = RowKey(r);
        auto it = m_prepared.find(key);
        const QString shown = (it == m_prepared.end()) ? QString() : it->second;
        if (cell->text() != shown) cell->setText(shown);
    }
    m_valueUpdating = false;
}
