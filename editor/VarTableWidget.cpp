#include "VarTableWidget.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <algorithm>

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

} // namespace

VarTableWidget::VarTableWidget(bool global, QWidget* parent, bool stMode)
    : QWidget(parent), m_global(global), m_stMode(stMode)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);

    if (m_stMode) {
        // ST 模式列序与 CODESYS 声明表一致：十列
        m_colCls = 0; m_colName = 1; m_colAddr = 2; m_colType = 3;
        m_colInit = 4; m_colRetain = 5; m_colConst = 6; m_colAccess = 7;
        m_colComment = 8; m_colAttrs = 9;
    } else {
        m_colName = 0; m_colCls = 1; m_colType = 2; m_colInit = 3;
    }

    const int cols = m_stMode ? 10 : 4;
    m_table = new QTableWidget(0, cols, this);
    QStringList headers{tr("名称"), tr("类别"), tr("类型"), tr("初始值")};
    if (m_stMode)
        headers = {tr("类别"), tr("名称"), tr("地址"), tr("数据类型"), tr("初值"),
                   tr("保持"), tr("常量"), tr("网络公开"), tr("注释"), tr("特性")};
    for (int i = 0; i < headers.size(); ++i)
        m_table->setHorizontalHeaderItem(i, new QTableWidgetItem(headers[i]));
    m_table->horizontalHeader()->setSectionResizeMode(m_colName, QHeaderView::Stretch);
    for (int c : {m_colCls, m_colType, m_colInit, m_colAddr, m_colAccess,
                  m_colRetain, m_colConst, m_colComment, m_colAttrs}) {
        if (c < 0) continue;
        m_table->horizontalHeader()->setSectionResizeMode(c, QHeaderView::Fixed);
        // 类别/网络公开两列是下拉框，80px 会把 "VAR_INPUT" 截成 "VAR_INP"
        const int w = c == m_colComment ? 160
                    : c == m_colType     ? 130
                    : c == m_colCls      ? 112
                    : c == m_colAccess   ? 96
                                         : 80;
        m_table->setColumnWidth(c, w);
    }
    m_table->verticalHeader()->setVisible(false);
    m_table->setAlternatingRowColors(true);
    m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
    if (m_global)
        m_table->hideColumn(m_colCls);
    lay->addWidget(m_table);

    // 行操作
    auto* btnRow = new QHBoxLayout(this);
    btnRow->setContentsMargins(0, 4, 0, 0);
    auto* btnAdd = new QPushButton(tr("添加变量"), this);
    auto* btnDel = new QPushButton(tr("删除选中"), this);
    btnRow->addWidget(btnAdd);
    btnRow->addWidget(btnDel);
    if (m_stMode) {
        // 行序就是生成源码的声明顺序，CODESYS 也给了上下移按钮
        auto* btnUp = new QPushButton(tr("上移"), this);
        auto* btnDown = new QPushButton(tr("下移"), this);
        btnRow->addWidget(btnUp);
        btnRow->addWidget(btnDown);
        connect(btnUp, &QPushButton::clicked, this, [this] { moveSelected(-1); });
        connect(btnDown, &QPushButton::clicked, this, [this] { moveSelected(1); });
    }
    btnRow->addStretch(1);
    lay->addLayout(btnRow);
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
        emit changed();
        m_table->setCurrentCell(row, m_colName);
    });
    connect(btnDel, &QPushButton::clicked, this, [this] {
        const auto rows = m_table->selectionModel()->selectedRows();
        m_updating = true;
        for (int i = rows.size() - 1; i >= 0; --i)
            m_table->removeRow(rows[i].row());
        m_updating = false;
        emit changed();
    });

    connect(m_table, &QTableWidget::cellChanged, this,
            &VarTableWidget::onCellChanged);
}

void VarTableWidget::SetVars(const std::vector<ladderapp::VarDecl>& vars)
{
    m_updating = true;
    m_table->setRowCount(0);
    for (const auto& v : vars)
        addRow(v);
    m_updating = false;
}

void VarTableWidget::addRow(const ladderapp::VarDecl& v)
{
    const int row = m_table->rowCount();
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
        connect(clsBox, &QComboBox::currentIndexChanged, this, [this](int) { emit changed(); });
        connect(typeBox, &QComboBox::currentIndexChanged, this, [this](int) { emit changed(); });
        return;
    }

    m_table->setItem(row, m_colAddr,
                     new QTableWidgetItem(QString::fromStdString(v.address)));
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

    connect(clsBox, &QComboBox::currentIndexChanged, this, [this](int) { emit changed(); });
    connect(typeBox, &QComboBox::currentIndexChanged, this, [this](int) { emit changed(); });
    connect(typeBox, &QComboBox::editTextChanged, this, [this](const QString&) {
        if (!m_updating) emit changed();
    });
    connect(accBox, &QComboBox::currentIndexChanged, this, [this](int) { emit changed(); });
}

std::vector<ladderapp::VarDecl> VarTableWidget::Vars() const
{
    std::vector<ladderapp::VarDecl> out;
    for (int r = 0; r < m_table->rowCount(); ++r) {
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
void VarTableWidget::moveSelected(int delta)
{
    const int row = m_table->currentRow();
    const int to = row + delta;
    if (row < 0 || to < 0 || to >= m_table->rowCount()) return;
    std::vector<ladderapp::VarDecl> vars = Vars();
    if (row >= int(vars.size()) || to >= int(vars.size())) return;
    std::swap(vars[size_t(row)], vars[size_t(to)]);
    SetVars(vars);
    m_table->setCurrentCell(row + delta, m_colName);
    emit changed();
}

void VarTableWidget::onCellChanged(int row, int col)
{
    if (m_updating) return;
    // 名称列保持唯一：重名时提示并拒绝（简单起见恢复空，避免覆盖）
    if (col == m_colName) {
        const QString name = m_table->item(row, m_colName)->text();
        for (int r = 0; r < m_table->rowCount(); ++r) {
            if (r != row && m_table->item(r, m_colName)->text() == name) {
                m_updating = true;
                m_table->item(row, m_colName)->setText(QString());
                m_updating = false;
                break;
            }
        }
    }
    emit changed();
}
