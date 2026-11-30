#include "RecipeDialog.h"

#include <QComboBox>
#include <QCheckBox>
#include <QCoreApplication>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>

#include "DeviceManager.h"

using ladderapp::RecipeConfig;
using ladderapp::RecipeDef;
using ladderapp::RecipeGroup;
using ladderapp::RecipeParam;
using ladderapp::RecipeValue;

namespace {

// Device value -> editable text. Same rendering rules as the rest of the IDE:
// BOOL as TRUE/FALSE, integral numbers without a trailing ".0".
QString ValueText(const QJsonValue& v)
{
    if (v.isBool()) return v.toBool() ? QStringLiteral("TRUE") : QStringLiteral("FALSE");
    if (v.isDouble()) {
        const double d = v.toDouble();
        if (std::floor(d) == d && std::fabs(d) < 1e15)
            return QString::number(static_cast<qint64>(d));
        return QString::number(d, 'g', 10);
    }
    return v.toVariant().toString();
}

bool SameName(const std::string& a, const QString& b)
{
    return QString::fromStdString(a).compare(b, Qt::CaseInsensitive) == 0;
}

// Value of `var` in a recipe, or an empty string when the recipe leaves it unset.
QString ValueOf(const RecipeDef& recipe, const std::string& var)
{
    for (const RecipeValue& v : recipe.values) {
        if (QString::fromStdString(v.var).compare(QString::fromStdString(var),
                                                  Qt::CaseInsensitive) == 0)
            return QString::fromStdString(v.value);
    }
    return QString();
}

// Value text -> the JSON value the device service takes. `[1, 2, 3]` is an element list
// for an ARRAY/STRUCT variable; anything else is one value (number / bool / text, the
// same order as the rest of the IDE). A list that is not closed is refused here instead
// of being sent as text: the runtime would only be able to say "not a number", far away
// from the cell that caused it. Elements are split on commas and cannot contain commas
// themselves - an element list is a list of scalars, not a CSV field.
bool RecipeTextToJson(const QString& raw, QJsonValue* out, QString* error)
{
    const QString t = raw.trimmed();
    if (t.startsWith(QLatin1Char('['))) {
        if (!t.endsWith(QLatin1Char(']'))) {
            *error = QCoreApplication::translate("RecipeDialog",
                                                 "数组值要以 ] 结尾：%1")
                         .arg(t);
            return false;
        }
        const QString inner = t.mid(1, t.size() - 2).trimmed();
        QJsonArray arr;
        if (!inner.isEmpty()) {
            const QStringList parts = inner.split(QLatin1Char(','));
            for (const QString& part : parts) {
                const QString one = part.trimmed();
                if (one.isEmpty()) {
                    *error = QCoreApplication::translate(
                                 "RecipeDialog", "数组值里有空元素：%1")
                                 .arg(t);
                    return false;
                }
                arr.append(DeviceValueFromText(one));
            }
        }
        *out = arr;
        return true;
    }
    *out = DeviceValueFromText(t);
    return true;
}

}  // namespace

RecipeDialog::RecipeDialog(const ladderapp::ProjectDoc& doc, DeviceManager* device,
                           QWidget* parent, bool embedded)
    : QDialog(parent), m_device(device)
{
    // The device manager is torn down when its own tab is closed; a dangling
    // pointer here would crash the first "read"/"write" click afterwards.
    if (m_device != nullptr)
        connect(m_device, &QObject::destroyed, this, [this] { m_device = nullptr; });
    if (!embedded) {
        setWindowTitle(tr("配方"));
        setMinimumSize(980, 620);
    }
    auto* main = new QVBoxLayout(this);

    auto* intro = new QLabel(
        tr("一个配方组 = 一张共享参数表（变量 + 说明 + 可选最小/最大值）+ 组内若干配方"
           "（值集）。写入设备是写一次（SetVars）：程序下一拍若重新赋值会盖掉它 —— "
           "配方给的是初值/设定值，不是强制。值按设备的声明类型解释：字符串变量原样收"
           "（按容量截断），数值变量收十进制或 16#/2#，数组变量按 [1, 2, 3] 逐元素写。"
           "「写入」列没勾的行不参与本次写入（值仍留在配方里）。越界处理按对侧配方管理器："
           "原样写入 / 限制到最小最大值 / 整条阻止。每个配方组可导出/导入 CSV"
           "（Excel 可直接打开；空单元格 = 该配方不设置此参数）。"),
        this);
    intro->setWordWrap(true);
    intro->setObjectName(QStringLiteral("hintLabel"));
    main->addWidget(intro);

    auto* groupRow = new QHBoxLayout;
    groupRow->addWidget(new QLabel(tr("配方组："), this));
    m_groups = new QComboBox(this);
    m_groups->setObjectName(QStringLiteral("recipeGroupCombo"));
    m_groups->setMinimumWidth(180);
    groupRow->addWidget(m_groups);
    m_addGroup = new QPushButton(tr("新建组"), this);
    m_delGroup = new QPushButton(tr("删除组"), this);
    m_renameGroup = new QPushButton(tr("重命名组…"), this);
    m_addGroup->setObjectName(QStringLiteral("recipeGroupAdd"));
    m_delGroup->setObjectName(QStringLiteral("recipeGroupRemove"));
    m_renameGroup->setObjectName(QStringLiteral("recipeGroupRename"));
    groupRow->addWidget(m_addGroup);
    groupRow->addWidget(m_delGroup);
    groupRow->addWidget(m_renameGroup);
    groupRow->addStretch(1);
    main->addLayout(groupRow);

    auto* policyRow = new QHBoxLayout;
    policyRow->addWidget(new QLabel(tr("越界处理："), this));
    m_rangePolicy = new QComboBox(this);
    m_rangePolicy->setObjectName(QStringLiteral("recipeRangePolicy"));
    m_rangePolicy->addItem(tr("原样写入"),
                           static_cast<int>(ladderapp::RecipeRangePolicy::WriteAsIs));
    m_rangePolicy->addItem(tr("限制到最小/最大值"),
                           static_cast<int>(ladderapp::RecipeRangePolicy::ClampToLimit));
    m_rangePolicy->addItem(tr("不写入（整条阻止）"),
                           static_cast<int>(ladderapp::RecipeRangePolicy::BlockWrite));
    policyRow->addWidget(m_rangePolicy);
    auto* policyHint =
        new QLabel(tr("只在写入设备时生效；只检查能解析为数字的值。"), this);
    policyHint->setObjectName(QStringLiteral("hintLabel"));
    policyRow->addWidget(policyHint);
    policyRow->addStretch(1);
    main->addLayout(policyRow);

    // The auto-write switch gets its own row: sharing the policy row squeezed the hint
    // into an ellipsis at 1080px, and the hint is the only place that explains what the
    // range policy does.
    m_autoActivate = new QCheckBox(tr("下载成功后自动写一次活动配方"), this);
    m_autoActivate->setObjectName(QStringLiteral("recipeAutoActivate"));
    // CODESYS has no such switch (its download only pushes the recipe files), so this is
    // an explicit product choice - say what it does and what it is not.
    m_autoActivate->setToolTip(
        tr("下载（或在线修改）成功后，把当前配方组里选中的配方写一次到设备变量。\n"
           "对侧的「下载时覆盖配方文件」管的是控制器上的配方文件，本工程没有设备侧"
           "配方库，所以这里是本产品的工作流选项：默认关；写一次不等于强制，"
           "程序下一拍仍可覆盖。"));
    main->addWidget(m_autoActivate);

    // 组级 Recipe Manager 设置行（存储目录 / 扩展名 / 自动保存 / 覆盖策略）
    auto* grpSetRow = new QHBoxLayout;
    grpSetRow->addWidget(new QLabel(tr("存储目录："), this));
    m_groupStoragePath = new QLineEdit(this);
    m_groupStoragePath->setObjectName(QStringLiteral("recipeGroupStoragePath"));
    m_groupStoragePath->setPlaceholderText(tr("默认目录"));
    m_groupStoragePath->setMinimumWidth(140);
    grpSetRow->addWidget(m_groupStoragePath);
    grpSetRow->addWidget(new QLabel(tr("扩展名："), this));
    m_groupFileExt = new QLineEdit(this);
    m_groupFileExt->setObjectName(QStringLiteral("recipeGroupFileExt"));
    m_groupFileExt->setFixedWidth(96);
    m_groupFileExt->setText(QStringLiteral(".txtrecipe"));
    grpSetRow->addWidget(m_groupFileExt);
    m_groupAutoSave = new QCheckBox(tr("自动保存"), this);
    m_groupAutoSave->setObjectName(QStringLiteral("recipeGroupAutoSave"));
    m_groupAutoSave->setChecked(true);
    grpSetRow->addWidget(m_groupAutoSave);
    m_groupOverwrite = new QCheckBox(tr("下载时覆盖"), this);
    m_groupOverwrite->setObjectName(QStringLiteral("recipeGroupOverwrite"));
    m_groupOverwrite->setChecked(true);
    grpSetRow->addWidget(m_groupOverwrite);
    grpSetRow->addStretch(1);
    main->addLayout(grpSetRow);

    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(tr("配方："), this));
    m_recipes = new QComboBox(this);
    m_recipes->setObjectName(QStringLiteral("recipeCombo"));
    m_recipes->setMinimumWidth(200);
    top->addWidget(m_recipes);
    m_addRecipe = new QPushButton(tr("新建"), this);
    m_delRecipe = new QPushButton(tr("删除"), this);
    m_renameRecipe = new QPushButton(tr("重命名…"), this);
    auto* importBtn = new QPushButton(tr("导入 CSV…"), this);
    auto* exportBtn = new QPushButton(tr("导出 CSV…"), this);
    m_addRecipe->setObjectName(QStringLiteral("recipeAdd"));
    m_delRecipe->setObjectName(QStringLiteral("recipeRemove"));
    m_renameRecipe->setObjectName(QStringLiteral("recipeRename"));
    importBtn->setObjectName(QStringLiteral("recipeImport"));
    exportBtn->setObjectName(QStringLiteral("recipeExport"));
    top->addWidget(m_addRecipe);
    top->addWidget(m_delRecipe);
    top->addWidget(m_renameRecipe);
    top->addSpacing(12);
    top->addWidget(importBtn);
    top->addWidget(exportBtn);
    top->addStretch(1);
    main->addLayout(top);

    m_comment = new QLabel(tr("—"), this);
    m_comment->setObjectName(QStringLiteral("hintLabel"));
    m_comment->setWordWrap(true);
    main->addWidget(m_comment);

    m_values = new QTableWidget(0, 7, this);
    m_values->setObjectName(QStringLiteral("recipeValues"));
    m_values->setHorizontalHeaderLabels(
        {tr("参数"), tr("说明"), tr("最小值"), tr("最大值"), tr("值"), tr("写入"), tr("类型")});
    m_values->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Interactive);
    m_values->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    m_values->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Interactive);
    m_values->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Interactive);
    m_values->horizontalHeader()->setSectionResizeMode(4, QHeaderView::Stretch);
    m_values->horizontalHeader()->setSectionResizeMode(5, QHeaderView::Fixed);
    m_values->setColumnWidth(0, 260);
    m_values->setColumnWidth(2, 90);
    m_values->setColumnWidth(3, 90);
    m_values->setColumnWidth(5, 52);
    m_values->horizontalHeader()->setSectionResizeMode(6, QHeaderView::Interactive);
    m_values->setColumnWidth(6, 86);
    m_values->verticalHeader()->setVisible(false);
    m_values->setSelectionBehavior(QAbstractItemView::SelectRows);
    m_values->setAlternatingRowColors(true);
    main->addWidget(m_values, 1);

    auto* ops = new QHBoxLayout;
    auto* addParamBtn = new QPushButton(tr("添加参数…"), this);
    auto* delParamBtn = new QPushButton(tr("删除参数"), this);
    auto* renameParamBtn = new QPushButton(tr("重命名参数…"), this);
    auto* allRowsBtn = new QPushButton(tr("全选"), this);
    auto* noRowsBtn = new QPushButton(tr("全不选"), this);
    auto* readBtn = new QPushButton(tr("读取当前值"), this);
    auto* writeBtn = new QPushButton(tr("写入设备"), this);
    addParamBtn->setObjectName(QStringLiteral("recipeAddParam"));
    delParamBtn->setObjectName(QStringLiteral("recipeRemoveParam"));
    renameParamBtn->setObjectName(QStringLiteral("recipeRenameParam"));
    allRowsBtn->setObjectName(QStringLiteral("recipeRowsAll"));
    noRowsBtn->setObjectName(QStringLiteral("recipeRowsNone"));
    readBtn->setObjectName(QStringLiteral("recipeRead"));
    writeBtn->setObjectName(QStringLiteral("recipeWrite"));
    ops->addWidget(addParamBtn);
    ops->addWidget(delParamBtn);
    ops->addWidget(renameParamBtn);
    ops->addStretch(1);
    ops->addWidget(allRowsBtn);
    ops->addWidget(noRowsBtn);
    ops->addWidget(readBtn);
    ops->addWidget(writeBtn);
    main->addLayout(ops);

    m_status = new QLabel(this);
    m_status->setObjectName(QStringLiteral("hintLabel"));
    m_status->setWordWrap(true);
    main->addWidget(m_status);

    connect(m_groups, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (m_loading) return;
                loadGroup(index);
            });
    connect(m_rangePolicy, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) {
                if (m_loading) return;
                const auto policy = static_cast<ladderapp::RecipeRangePolicy>(
                    m_rangePolicy->currentData().toInt());
                if (policy == m_cfg.rangePolicy) return;
                m_cfg.rangePolicy = policy;
                commit();
            });
    connect(m_recipes, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int index) {
                if (m_loading) return;
                loadRecipe(index);
            });
    connect(m_addGroup, &QPushButton::clicked, this, [this] { addGroup(); });
    connect(m_delGroup, &QPushButton::clicked, this, [this] { removeGroup(); });
    connect(m_renameGroup, &QPushButton::clicked, this, [this] { renameGroup(); });
    connect(m_addRecipe, &QPushButton::clicked, this, [this] { addRecipe(); });
    connect(m_delRecipe, &QPushButton::clicked, this, [this] { removeRecipe(); });
    connect(m_renameRecipe, &QPushButton::clicked, this, [this] { renameRecipe(); });
    connect(importBtn, &QPushButton::clicked, this, [this] { importCsv(); });
    connect(exportBtn, &QPushButton::clicked, this, [this] { exportCsv(); });
    connect(addParamBtn, &QPushButton::clicked, this, [this] { addParam(); });
    connect(delParamBtn, &QPushButton::clicked, this, [this] { removeParam(); });
    connect(renameParamBtn, &QPushButton::clicked, this, [this] { renameParam(); });
    connect(readBtn, &QPushButton::clicked, this, [this] { readCurrentValues(); });
    connect(writeBtn, &QPushButton::clicked, this, [this] { writeToDevice(); });
    auto setAllRows = [this](bool on) {
        m_loading = true;
        for (int i = 0; i < m_values->rowCount(); ++i)
            if (auto* it = m_values->item(i, 5))
                it->setCheckState(on ? Qt::Checked : Qt::Unchecked);
        m_loading = false;
    };
    connect(allRowsBtn, &QPushButton::clicked, this, [setAllRows] { setAllRows(true); });
    connect(noRowsBtn, &QPushButton::clicked, this, [setAllRows] { setAllRows(false); });
    connect(m_autoActivate, &QCheckBox::toggled, this, [this](bool on) {
        if (m_loading) return;
        if (m_cfg.autoActivateOnDownload == on) return;
        m_cfg.autoActivateOnDownload = on;
        commit();
    });
    auto syncGroupSettings = [this]() {
        if (m_loading) return;
        RecipeGroup* g = CurrentGroup();
        if (g == nullptr) return;
        const std::string sp = m_groupStoragePath->text().trimmed().toStdString();
        std::string ext = m_groupFileExt->text().trimmed().toStdString();
        if (ext.empty()) ext = ".txtrecipe";
        const bool as = m_groupAutoSave->isChecked();
        const bool ow = m_groupOverwrite->isChecked();
        if (g->storagePath == sp && g->fileExtension == ext &&
            g->autoSave == as && g->overwriteExisting == ow) return;
        g->storagePath = sp;
        g->fileExtension = ext;
        g->autoSave = as;
        g->overwriteExisting = ow;
        commit();
    };
    connect(m_groupStoragePath, &QLineEdit::editingFinished, this, syncGroupSettings);
    connect(m_groupFileExt, &QLineEdit::editingFinished, this, syncGroupSettings);
    connect(m_groupAutoSave, &QCheckBox::toggled, this, [syncGroupSettings](bool) { syncGroupSettings(); });
    connect(m_groupOverwrite, &QCheckBox::toggled, this, [syncGroupSettings](bool) { syncGroupSettings(); });
    connect(m_values, &QTableWidget::itemChanged, this, [this](QTableWidgetItem* item) {
        if (m_loading) return;
        // The "write" column is a per-write filter, not project data: toggling it must
        // not flush the table or emit a change (otherwise every click would mark the
        // project dirty and re-save an unchanged recipe).
        if (item != nullptr && item->column() == 5) return;
        flushTable();
        commit();
    });

    rebuild(doc);
}

void RecipeDialog::Reload(const ladderapp::ProjectDoc& doc)
{
    rebuild(doc);
}

int RecipeDialog::RecipeCount() const
{
    int n = 0;
    for (const RecipeGroup& g : m_cfg.groups) n += static_cast<int>(g.recipes.size());
    return n;
}

int RecipeDialog::GroupCount() const
{
    return static_cast<int>(m_cfg.groups.size());
}

RecipeGroup* RecipeDialog::CurrentGroup()
{
    if (m_currentGroup < 0 || m_currentGroup >= static_cast<int>(m_cfg.groups.size()))
        return nullptr;
    return &m_cfg.groups[std::size_t(m_currentGroup)];
}

const RecipeGroup* RecipeDialog::CurrentGroup() const
{
    if (m_currentGroup < 0 || m_currentGroup >= static_cast<int>(m_cfg.groups.size()))
        return nullptr;
    return &m_cfg.groups[std::size_t(m_currentGroup)];
}

void RecipeDialog::rebuild(const ladderapp::ProjectDoc& doc)
{
    m_candidates.clear();
    for (const auto& [name, type] : ladderapp::VisibleVarDecls(doc)) {
        Q_UNUSED(type);
        const QString n = QString::fromStdString(name);
        if (!m_candidates.contains(n)) m_candidates << n;
    }
    m_cfg = doc.recipes;
    m_loading = true;
    const int policyAt =
        m_rangePolicy->findData(static_cast<int>(m_cfg.rangePolicy));
    m_rangePolicy->setCurrentIndex(policyAt >= 0 ? policyAt : 0);
    if (m_autoActivate != nullptr)
        m_autoActivate->setChecked(m_cfg.autoActivateOnDownload);
    m_loading = false;
    int select = ladderapp::FindRecipeGroupIndex(m_cfg, m_cfg.activeGroup);
    if (select < 0 && !m_cfg.groups.empty()) select = 0;
    refreshGroupCombo(select);
}

void RecipeDialog::refreshGroupCombo(int select)
{
    m_loading = true;
    m_groups->clear();
    for (const auto& g : m_cfg.groups)
        m_groups->addItem(QString::fromStdString(g.name));
    if (select >= 0 && select < m_groups->count())
        m_groups->setCurrentIndex(select);
    m_loading = false;
    loadGroup(m_groups->currentIndex());
}

void RecipeDialog::refreshRecipeCombo(int select)
{
    m_loading = true;
    m_recipes->clear();
    if (const RecipeGroup* g = CurrentGroup()) {
        for (const auto& r : g->recipes)
            m_recipes->addItem(QString::fromStdString(r.name));
    }
    if (select >= 0 && select < m_recipes->count())
        m_recipes->setCurrentIndex(select);
    m_loading = false;
    loadRecipe(m_recipes->currentIndex());
}

void RecipeDialog::loadGroup(int index)
{
    m_loading = true;
    m_currentGroup =
        (index >= 0 && index < static_cast<int>(m_cfg.groups.size())) ? index : -1;
    m_recipes->clear();
    if (m_currentGroup < 0) {
        m_cfg.activeGroup.clear();
        m_cfg.active.clear();
        m_groupStoragePath->clear();
        m_groupStoragePath->setEnabled(false);
        m_groupFileExt->setText(QStringLiteral(".txtrecipe"));
        m_groupFileExt->setEnabled(false);
        m_groupAutoSave->setChecked(true);
        m_groupAutoSave->setEnabled(false);
        m_groupOverwrite->setChecked(true);
        m_groupOverwrite->setEnabled(false);
        m_loading = false;
        loadRecipe(-1);
        return;
    }
    const RecipeGroup& g = m_cfg.groups[std::size_t(m_currentGroup)];
    m_cfg.activeGroup = g.name;   // UI selection, persisted with the next edit
    m_groupStoragePath->setEnabled(true);
    m_groupStoragePath->setText(QString::fromStdString(g.storagePath));
    m_groupFileExt->setEnabled(true);
    m_groupFileExt->setText(QString::fromStdString(
        g.fileExtension.empty() ? std::string(".txtrecipe") : g.fileExtension));
    m_groupAutoSave->setEnabled(true);
    m_groupAutoSave->setChecked(g.autoSave);
    m_groupOverwrite->setEnabled(true);
    m_groupOverwrite->setChecked(g.overwriteExisting);
    for (const auto& r : g.recipes)
        m_recipes->addItem(QString::fromStdString(r.name));
    const int select = ladderapp::FindRecipeIndex(g, m_cfg.active);
    if (select >= 0)
        m_recipes->setCurrentIndex(select);
    else if (m_recipes->count() > 0)
        m_recipes->setCurrentIndex(0);
    m_loading = false;
    loadRecipe(m_recipes->currentIndex());
}

void RecipeDialog::loadRecipe(int index)
{
    m_loading = true;
    m_values->setRowCount(0);
    m_current =
        (index >= 0 && index < m_recipes->count()) ? index : -1;
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) {
        m_cfg.active.clear();
        m_values->setHorizontalHeaderLabels(
            {tr("参数"), tr("说明"), tr("最小值"), tr("最大值"), tr("值"), tr("写入"), tr("类型")});
        m_comment->setText(tr("还没有配方组。点「新建组」输入名字，然后设置参数与配方。"));
        m_loading = false;
        setStatus(tr("还没有配方组"), false);
        return;
    }
    if (m_current < 0) {
        m_cfg.active.clear();
    } else if (m_current < static_cast<int>(g->recipes.size())) {
        m_cfg.active = g->recipes[std::size_t(m_current)].name;
    }
    const RecipeDef* recipe =
        (m_current >= 0 && m_current < static_cast<int>(g->recipes.size()))
            ? &g->recipes[std::size_t(m_current)]
            : nullptr;
    m_values->setRowCount(static_cast<int>(g->params.size()));
    m_values->setHorizontalHeaderLabels(
        {tr("参数"), tr("说明"), tr("最小值"), tr("最大值"),
         recipe != nullptr ? tr("值（%1）").arg(QString::fromStdString(recipe->name))
                           : tr("值"),
         tr("写入"), tr("类型")});
    for (int i = 0; i < static_cast<int>(g->params.size()); ++i) {
        const RecipeParam& p = g->params[std::size_t(i)];
        auto* varItem = new QTableWidgetItem(QString::fromStdString(p.var));
        varItem->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
        m_values->setItem(i, 0, varItem);
        m_values->setItem(i, 1, new QTableWidgetItem(QString::fromStdString(p.comment)));
        m_values->setItem(i, 2, new QTableWidgetItem(QString::fromStdString(p.min)));
        m_values->setItem(i, 3, new QTableWidgetItem(QString::fromStdString(p.max)));
        auto* valueItem = new QTableWidgetItem(
            recipe != nullptr ? ValueOf(*recipe, p.var) : QString());
        if (recipe == nullptr)
            valueItem->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled);
        m_values->setItem(i, 4, valueItem);
        // Every row starts checked: the default write is the whole recipe, and the
        // selection is a UI filter (not part of the project) so switching recipes must
        // not carry a stale subset over.
        auto* writeItem = new QTableWidgetItem;
        writeItem->setFlags(Qt::ItemIsSelectable | Qt::ItemIsEnabled |
                            Qt::ItemIsUserCheckable);
        writeItem->setCheckState(Qt::Checked);
        m_values->setItem(i, 5, writeItem);
        m_values->setItem(i, 6, new QTableWidgetItem(QString::fromStdString(p.type)));
    }
    if (recipe != nullptr) {
        m_comment->setText(recipe->comment.empty()
                               ? tr("（无说明）")
                               : QString::fromStdString(recipe->comment));
    } else {
        m_comment->setText(tr("该配方组还没有配方。点「新建」添加一个值集。"));
    }
    m_loading = false;
    if (recipe != nullptr) {
        setStatus(tr("配方组「%1」· 配方「%2」· %3 个参数")
                      .arg(QString::fromStdString(g->name))
                      .arg(QString::fromStdString(recipe->name))
                      .arg(g->params.size()),
                  false);
    } else {
        setStatus(tr("配方组「%1」· %2 个参数（还没有配方）")
                      .arg(QString::fromStdString(g->name))
                      .arg(g->params.size()),
                  false);
    }
}

void RecipeDialog::flushTable()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) return;
    const int rows = std::min(m_values->rowCount(), static_cast<int>(g->params.size()));
    for (int i = 0; i < rows; ++i) {
        RecipeParam& p = g->params[std::size_t(i)];
        if (auto* it = m_values->item(i, 1))
            p.comment = it->text().trimmed().toStdString();
        if (auto* it = m_values->item(i, 2))
            p.min = it->text().trimmed().toStdString();
        if (auto* it = m_values->item(i, 3))
            p.max = it->text().trimmed().toStdString();
        if (auto* it = m_values->item(i, 6))
            p.type = it->text().trimmed().toStdString();
    }
    if (m_current < 0 || m_current >= static_cast<int>(g->recipes.size())) return;
    RecipeDef& r = g->recipes[std::size_t(m_current)];
    r.values.clear();
    for (int i = 0; i < rows; ++i) {
        const QString value =
            m_values->item(i, 4) ? m_values->item(i, 4)->text().trimmed() : QString();
        if (value.isEmpty()) continue;   // empty cell = this recipe leaves it unset
        RecipeValue v;
        v.var = g->params[std::size_t(i)].var;
        v.value = value.toStdString();
        r.values.push_back(std::move(v));
    }
}

void RecipeDialog::commit()
{
    std::string why;
    if (!ladderapp::ValidateRecipes(m_cfg, why)) {
        m_invalid = true;
        // Not applied: the project keeps the last valid table (a half-filled row
        // saved into the file would make the project unloadable next time).
        setStatus(tr("未写入工程：%1").arg(QString::fromStdString(why)), true);
        return;
    }
    m_invalid = false;
    int recipes = 0;
    for (const RecipeGroup& g : m_cfg.groups)
        recipes += static_cast<int>(g.recipes.size());
    setStatus(tr("已写入工程（%1 个配方组，%2 个配方）")
                  .arg(static_cast<int>(m_cfg.groups.size()))
                  .arg(recipes),
              false);
    emit recipesChanged(m_cfg);
}

void RecipeDialog::addGroup()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("新建配方组"), tr("配方组名："),
                                               QLineEdit::Normal, QString(), &ok)
                             .trimmed();
    if (!ok || name.isEmpty()) return;
    if (ladderapp::FindRecipeGroupIndex(m_cfg, name.toStdString()) >= 0) {
        QMessageBox::warning(this, tr("新建配方组"),
                             tr("配方组「%1」已存在").arg(name));
        return;
    }
    RecipeGroup g;
    g.name = name.toStdString();
    m_cfg.groups.push_back(std::move(g));
    refreshGroupCombo(static_cast<int>(m_cfg.groups.size()) - 1);
    commit();
}

void RecipeDialog::removeGroup()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) return;
    const QString name = QString::fromStdString(g->name);
    const int recipes = static_cast<int>(g->recipes.size());
    if (QMessageBox::question(this, tr("删除配方组"),
                              tr("删除配方组「%1」及其 %2 个配方？")
                                  .arg(name)
                                  .arg(recipes)) != QMessageBox::Yes)
        return;
    const bool wasActive = SameName(m_cfg.activeGroup, name);
    m_cfg.groups.erase(m_cfg.groups.begin() + m_currentGroup);
    if (wasActive) {
        m_cfg.activeGroup.clear();
        m_cfg.active.clear();
    }
    const int select = std::min(m_currentGroup, static_cast<int>(m_cfg.groups.size()) - 1);
    refreshGroupCombo(select);
    commit();
}

void RecipeDialog::renameGroup()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) return;
    bool ok = false;
    const QString oldName = QString::fromStdString(g->name);
    const QString name = QInputDialog::getText(this, tr("重命名配方组"),
                                               tr("配方组名："), QLineEdit::Normal,
                                               oldName, &ok)
                             .trimmed();
    if (!ok || name.isEmpty() || name == oldName) return;
    if (ladderapp::FindRecipeGroupIndex(m_cfg, name.toStdString()) >= 0) {
        QMessageBox::warning(this, tr("重命名配方组"),
                             tr("配方组「%1」已存在").arg(name));
        return;
    }
    g->name = name.toStdString();
    if (SameName(m_cfg.activeGroup, oldName)) m_cfg.activeGroup = g->name;
    refreshGroupCombo(m_currentGroup);
    commit();
}

void RecipeDialog::addRecipe()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) {
        setStatus(tr("先新建或选中一个配方组"), true);
        return;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("新建配方"), tr("配方名："),
                                               QLineEdit::Normal, QString(), &ok)
                             .trimmed();
    if (!ok || name.isEmpty()) return;
    if (ladderapp::FindRecipeIndex(*g, name.toStdString()) >= 0) {
        QMessageBox::warning(this, tr("新建配方"),
                             tr("配方「%1」已存在").arg(name));
        return;
    }
    RecipeDef r;
    r.name = name.toStdString();
    g->recipes.push_back(std::move(r));
    refreshRecipeCombo(static_cast<int>(g->recipes.size()) - 1);
    commit();
}

void RecipeDialog::removeRecipe()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr || m_current < 0 || m_current >= static_cast<int>(g->recipes.size()))
        return;
    const QString name = QString::fromStdString(g->recipes[std::size_t(m_current)].name);
    if (QMessageBox::question(this, tr("删除配方"),
                              tr("删除配方「%1」？").arg(name)) != QMessageBox::Yes)
        return;
    const bool wasActive = SameName(m_cfg.active, name);
    g->recipes.erase(g->recipes.begin() + m_current);
    if (wasActive) m_cfg.active.clear();
    const int select = std::min(m_current, static_cast<int>(g->recipes.size()) - 1);
    refreshRecipeCombo(select);
    commit();
}

void RecipeDialog::renameRecipe()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr || m_current < 0 || m_current >= static_cast<int>(g->recipes.size()))
        return;
    RecipeDef& r = g->recipes[std::size_t(m_current)];
    bool ok = false;
    const QString oldName = QString::fromStdString(r.name);
    const QString name = QInputDialog::getText(this, tr("重命名配方"), tr("配方名："),
                                               QLineEdit::Normal, oldName, &ok)
                             .trimmed();
    if (!ok || name.isEmpty() || name == oldName) return;
    if (ladderapp::FindRecipeIndex(*g, name.toStdString()) >= 0) {
        QMessageBox::warning(this, tr("重命名配方"),
                             tr("配方「%1」已存在").arg(name));
        return;
    }
    r.name = name.toStdString();
    if (SameName(m_cfg.active, oldName)) m_cfg.active = r.name;
    refreshRecipeCombo(m_current);
    commit();
}

void RecipeDialog::addParam()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) {
        setStatus(tr("先新建或选中一个配方组"), true);
        return;
    }
    flushTable();
    QString var;
    for (const QString& c : m_candidates) {
        bool used = false;
        for (const RecipeParam& p : g->params) {
            if (QString::fromStdString(p.var).compare(c, Qt::CaseInsensitive) == 0) {
                used = true;
                break;
            }
        }
        if (!used) {
            var = c;
            break;
        }
    }
    bool ok = false;
    var = QInputDialog::getText(this, tr("添加参数"), tr("变量名："),
                                QLineEdit::Normal, var, &ok)
              .trimmed();
    if (!ok || var.isEmpty()) return;
    RecipeParam p;
    p.var = var.toStdString();
    std::string why;
    if (!ladderapp::AddRecipeParam(*g, p, why)) {
        setStatus(QString::fromStdString(why), true);
        return;
    }
    loadRecipe(m_current);
    commit();
}

void RecipeDialog::removeParam()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) {
        setStatus(tr("先新建或选中一个配方组"), true);
        return;
    }
    flushTable();
    const int row = m_values->currentRow();
    if (row < 0 || row >= static_cast<int>(g->params.size())) {
        setStatus(tr("先选中一个参数行"), true);
        return;
    }
    const RecipeParam& p = g->params[std::size_t(row)];
    const QString var = QString::fromStdString(p.var);
    int refs = 0;
    for (const RecipeDef& r : g->recipes) {
        for (const RecipeValue& v : r.values) {
            if (QString::fromStdString(v.var).compare(var, Qt::CaseInsensitive) == 0) {
                ++refs;
                break;
            }
        }
    }
    if (refs > 0 &&
        QMessageBox::question(this, tr("删除参数"),
                              tr("删除参数「%1」？本组 %2 个配方里的该值会一起删除。")
                                  .arg(var)
                                  .arg(refs)) != QMessageBox::Yes)
        return;
    if (!ladderapp::RemoveRecipeParam(*g, var.toStdString())) {
        setStatus(tr("参数「%1」不在本组里").arg(var), true);
        return;
    }
    loadRecipe(m_current);
    commit();
}

void RecipeDialog::renameParam()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) {
        setStatus(tr("先新建或选中一个配方组"), true);
        return;
    }
    flushTable();
    const int row = m_values->currentRow();
    if (row < 0 || row >= static_cast<int>(g->params.size())) {
        setStatus(tr("先选中一个参数行"), true);
        return;
    }
    const QString oldVar = QString::fromStdString(g->params[std::size_t(row)].var);
    bool ok = false;
    const QString newVar = QInputDialog::getText(this, tr("重命名参数"),
                                                 tr("新变量名："), QLineEdit::Normal,
                                                 oldVar, &ok)
                               .trimmed();
    if (!ok || newVar.isEmpty() || newVar == oldVar) return;
    std::string why;
    if (!ladderapp::RenameRecipeParam(*g, oldVar.toStdString(), newVar.toStdString(),
                                      why)) {
        setStatus(QString::fromStdString(why), true);
        return;
    }
    loadRecipe(m_current);
    commit();
}

void RecipeDialog::importCsv()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) {
        setStatus(tr("先新建或选中一个配方组"), true);
        return;
    }
    flushTable();
    std::string why;
    // Do not merge into a table that is already invalid: the project still holds the
    // last valid version, and silently mixing an import into broken rows would make
    // "which row came from the file" impossible to answer.
    if (!ladderapp::ValidateRecipes(m_cfg, why)) {
        setStatus(tr("当前表格有错，先修正再导入：%1").arg(QString::fromStdString(why)),
                  true);
        return;
    }
    const QString path = QFileDialog::getOpenFileName(
        this, tr("导入配方 CSV"), QString(),
        tr("CSV 文件 (*.csv);;所有文件 (*)"));
    if (path.isEmpty()) return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        setStatus(tr("打不开「%1」：%2").arg(path, file.errorString()), true);
        return;
    }
    const QByteArray bytes = file.readAll();
    if (file.error() != QFileDevice::NoError) {
        setStatus(tr("读取「%1」失败：%2").arg(path, file.errorString()), true);
        return;
    }
    RecipeGroup incoming;
    if (!ladderapp::RecipesFromCsv(bytes.toStdString(), incoming, why)) {
        setStatus(tr("导入失败：%1").arg(QString::fromStdString(why)), true);
        return;
    }
    // Merge into a copy: a failed merge must leave the current group untouched.
    RecipeGroup merged = *g;
    int paramsAdded = 0;
    for (const RecipeParam& p : incoming.params) {
        if (ladderapp::FindRecipeParamIndex(merged, p.var) >= 0) continue;
        std::string err;
        if (!ladderapp::AddRecipeParam(merged, p, err)) {
            setStatus(tr("导入失败：%1").arg(QString::fromStdString(err)), true);
            return;
        }
        ++paramsAdded;
    }
    int replaced = 0;
    int added = 0;
    for (const RecipeDef& r : incoming.recipes) {
        const int at = ladderapp::FindRecipeIndex(merged, r.name);
        if (at >= 0) {
            merged.recipes[std::size_t(at)] = r;
            ++replaced;
        } else {
            merged.recipes.push_back(r);
            ++added;
        }
    }
    if (!ladderapp::ValidateRecipeGroup(merged, why)) {
        setStatus(tr("导入失败：%1").arg(QString::fromStdString(why)), true);
        return;
    }
    *g = std::move(merged);
    refreshRecipeCombo(
        ladderapp::FindRecipeIndex(*g, incoming.recipes.front().name));
    commit();
    if (m_invalid) return;
    setStatus(tr("已导入 %1 个配方（新增 %2、覆盖 %3）到配方组「%4」，新增 %5 个参数")
                  .arg(static_cast<int>(incoming.recipes.size()))
                  .arg(added)
                  .arg(replaced)
                  .arg(QString::fromStdString(g->name))
                  .arg(paramsAdded),
              false);
}

void RecipeDialog::exportCsv()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr) {
        setStatus(tr("先新建或选中一个配方组"), true);
        return;
    }
    flushTable();
    if (g->recipes.empty()) {
        setStatus(tr("这个配方组还没有可导出的配方"), true);
        return;
    }
    std::string why;
    if (!ladderapp::ValidateRecipes(m_cfg, why)) {
        setStatus(tr("当前表格有错，先修正再导出：%1").arg(QString::fromStdString(why)),
                  true);
        return;
    }
    QString path = QFileDialog::getSaveFileName(this, tr("导出配方 CSV"),
                                                QStringLiteral("recipes.csv"),
                                                tr("CSV 文件 (*.csv);;所有文件 (*)"));
    if (path.isEmpty()) return;
    if (!path.endsWith(QStringLiteral(".csv"), Qt::CaseInsensitive))
        path += QStringLiteral(".csv");
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        setStatus(tr("写不了「%1」：%2").arg(path, file.errorString()), true);
        return;
    }
    // BOM only for the file: Excel on a Chinese Windows reads BOM-less UTF-8 as GBK;
    // the common function stays BOM-free because it is also used for memory round-trips.
    const QByteArray bytes =
        QByteArray("\xEF\xBB\xBF") +
        QByteArray::fromStdString(ladderapp::RecipesToCsv(*g));
    if (file.write(bytes) != bytes.size()) {
        setStatus(tr("写入「%1」失败：%2").arg(path, file.errorString()), true);
        return;
    }
    file.close();
    setStatus(tr("已导出 %1 个配方到「%2」（配方组「%3」）")
                  .arg(static_cast<int>(g->recipes.size()))
                  .arg(path)
                  .arg(QString::fromStdString(g->name)),
              false);
}

void RecipeDialog::readCurrentValues()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr || m_current < 0 ||
        m_current >= static_cast<int>(g->recipes.size())) {
        setStatus(tr("先新建或选中一个配方"), true);
        return;
    }
    if (m_device == nullptr || !m_device->IsConnected()) {
        setStatus(tr("未连接设备：读取当前值需要在线的 runtime"), true);
        return;
    }
    flushTable();
    QStringList names;
    for (const RecipeParam& p : g->params)
        if (!p.var.empty()) names << QString::fromStdString(p.var);
    if (names.isEmpty()) {
        setStatus(tr("这个配方组还没有参数"), true);
        return;
    }
    const QString groupName = QString::fromStdString(g->name);
    const QString recipeName =
        QString::fromStdString(g->recipes[std::size_t(m_current)].name);
    QPointer<RecipeDialog> self(this);
    m_device->RequestVars(
        names,
        [self, groupName, recipeName](bool ok, const QJsonObject& vars,
                                      const QString& why) {
            if (self == nullptr) return;
            if (!ok) {
                self->setStatus(tr("读取失败：%1").arg(why), true);
                return;
            }
            // The request is asynchronous: the user may have switched groups or recipes
            // while it was in flight. Never pour the old result into the new table.
            const RecipeGroup* cur = self->CurrentGroup();
            const bool same =
                cur != nullptr &&
                QString::fromStdString(cur->name).compare(groupName,
                                                          Qt::CaseInsensitive) == 0 &&
                self->m_current >= 0 &&
                self->m_current < static_cast<int>(cur->recipes.size()) &&
                QString::fromStdString(
                    cur->recipes[std::size_t(self->m_current)].name)
                        .compare(recipeName, Qt::CaseInsensitive) == 0;
            if (!same) {
                self->setStatus(tr("读取完成，但期间切换了配方，结果已丢弃"), false);
                return;
            }
            int read = 0;
            int missing = 0;
            self->m_loading = true;
            for (int i = 0; i < self->m_values->rowCount(); ++i) {
                auto* varItem = self->m_values->item(i, 0);
                if (varItem == nullptr) continue;
                const QString name = varItem->text().trimmed();
                if (!vars.contains(name)) { ++missing; continue; }
                if (auto* valItem = self->m_values->item(i, 4)) {
                    valItem->setText(ValueText(vars.value(name)));
                    ++read;
                }
            }
            self->m_loading = false;
            self->flushTable();
            self->commit();
            if (self->m_invalid) return;
            self->setStatus(tr("已从设备读取 %1 个值%2")
                                .arg(read)
                                .arg(missing > 0
                                         ? tr("（%1 个参数设备上没有）").arg(missing)
                                         : QString()),
                            missing > 0);
        });
}

bool RecipeDialog::BuildWritePayload(const ladderapp::RecipeGroup& group,
                                     const ladderapp::RecipeDef& recipe,
                                     ladderapp::RecipeRangePolicy policy,
                                     const std::vector<std::string>& only,
                                     QJsonObject* vars, QString* error, int* clamped)
{
    if (error != nullptr) error->clear();
    if (clamped != nullptr) *clamped = 0;
    if (vars != nullptr) *vars = QJsonObject();
    const ladderapp::RecipeRangeResult range =
        ladderapp::ApplyRecipeRangePolicy(group, recipe, policy);
    if (!range.ok) {
        if (error != nullptr) *error = QString::fromStdString(range.error);
        return false;
    }
    const std::vector<RecipeValue> picked =
        ladderapp::FilterRecipeValues(range.values, only);
    if (picked.empty()) {
        if (error != nullptr)
            *error = QCoreApplication::translate(
                "RecipeDialog", "没有要写入的值（行都未勾选，或这个配方都没设置）");
        return false;
    }
    QJsonObject out;
    for (const RecipeValue& value : picked) {
        QJsonValue jv;
        QString why;
        if (!RecipeTextToJson(QString::fromStdString(value.value), &jv, &why)) {
            if (error != nullptr)
                *error = QCoreApplication::translate("RecipeDialog", "参数「%1」：%2")
                             .arg(QString::fromStdString(value.var), why);
            return false;
        }
        out.insert(QString::fromStdString(value.var), jv);
    }
    if (vars != nullptr) *vars = out;
    if (clamped != nullptr) *clamped = range.clamped;
    return true;
}

void RecipeDialog::writeToDevice()
{
    RecipeGroup* g = CurrentGroup();
    if (g == nullptr || m_current < 0 ||
        m_current >= static_cast<int>(g->recipes.size())) {
        setStatus(tr("先新建或选中一个配方"), true);
        return;
    }
    if (m_device == nullptr || !m_device->IsConnected()) {
        setStatus(tr("未连接设备：写入配方需要在线的 runtime"), true);
        return;
    }
    flushTable();
    // Which rows go: checked ones that carry a value. Unchecked rows keep their values
    // in the recipe (the filter is about this write, not about the data).
    std::vector<std::string> only;
    int unchecked = 0;
    for (int i = 0; i < m_values->rowCount() &&
                    i < static_cast<int>(g->params.size());
         ++i) {
        auto* box = m_values->item(i, 5);
        if (box != nullptr && box->checkState() != Qt::Checked) {
            ++unchecked;
            continue;
        }
        if (auto* cell = m_values->item(i, 4)) {
            if (!cell->text().trimmed().isEmpty())
                only.push_back(g->params[std::size_t(i)].var);
        }
    }
    if (only.empty()) {
        setStatus(tr("没有勾选要写入的行（「写入」列全没勾，或勾的行都没有值）"), true);
        return;
    }
    QJsonObject vars;
    QString error;
    int clamped = 0;
    if (!BuildWritePayload(*g, g->recipes[std::size_t(m_current)], m_cfg.rangePolicy,
                           only, &vars, &error, &clamped)) {
        setStatus(tr("未写入设备：%1").arg(error), true);
        return;
    }
    QPointer<RecipeDialog> self(this);
    m_device->RequestSetVars(vars, [self, clamped, unchecked](bool ok, const QString& note) {
        if (self == nullptr) return;
        if (!ok) {
            self->setStatus(tr("写入失败：%1").arg(note), true);
            return;
        }
        QString suffix;
        if (clamped > 0) suffix += tr("（%1 个值按范围限制后写入）").arg(clamped);
        if (unchecked > 0) suffix += tr("（%1 行未勾选，未写）").arg(unchecked);
        self->setStatus(note + suffix, false);
    });
}

void RecipeDialog::setStatus(const QString& text, bool error)
{
    m_status->setText(text);
    m_status->setStyleSheet(error ? QStringLiteral("color:#e06c6c;")
                                  : QStringLiteral("color:#6aa86a;"));
}
