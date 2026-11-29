//-----------------------------------------------------------------------------
// 输入助手（对齐 CODESYS 的"调用助手"对话框，图文化版）：
//   * 左上两个页签：文本搜索 / 类别；
//   * 类别页：左侧类别列表（全部 + 各库），右侧目录树（名称 / 类型 / 初始），
//     库、分组、功能块、函数、梯形图元件各有图标，类型列按种类着色并倾斜；
//   * 文本搜索页：搜索框 + "发现 N 个条目。" + 结果树，命中片段黄底高亮；
//   * 底部：过滤器下拉、结构化显示/插入时格式化参数/插入时添加命名空间三个勾选、
//     文档面板与形参接口表；按钮为"确定 / 取消"。
// 图标全部用 QPainter 现场绘制：梯图库是独立 DLL，不能用编辑器的图标资源。
//
// 目录数据由编辑器注入（EditorServices::SetStCallCatalog）：内置标准库条目
// 带 insertCmd（直接走 ProcessMenu 生成对应 ELEM_*），用户 POU 条目 insertCmd=0
// （生成一个预配置好的 ST_CALL 指令盒）。
//-----------------------------------------------------------------------------
#include "ldmicro.h"
#include "maincontrols.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFont>
#include <QFontMetrics>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPolygonF>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTabBar>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <functional>

namespace {

// 目录条目 -> 树节点的用户数据（QVariant 里存下标，避免拷贝整个结构）
const int kRoleIndex = Qt::UserRole + 1;

// ---- 图标种类 ----
enum GlyphKind {
    gkLibrary,    // 库：光盘
    gkGroup,      // 分组：包
    gkBlock,      // FUNCTION_BLOCK：带引脚的方块
    gkFunction,   // FUNCTION：菱形
    gkElement,    // 梯形图元件：触点方块
};

// 16x16 逻辑尺寸、2x 贴图（高 DPI 下不糊）
QIcon MakeGlyph(GlyphKind kind)
{
    const int kSize = 16;
    QPixmap pm(kSize * 2, kSize * 2);
    pm.setDevicePixelRatio(2.0);
    pm.fill(Qt::transparent);

    const QColor blue(0x3f, 0x8c, 0xf0);
    const QColor teal(0x2a, 0x9d, 0x8f);
    const QColor amber(0xcf, 0xa2, 0x2b);
    const QColor violet(0x8a, 0x5c, 0xc0);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    const auto tint = [](const QColor& c, int a) {
        return QColor(c.red(), c.green(), c.blue(), a);
    };

    switch(kind) {
    case gkLibrary: {           // 光盘：外圈 + 内圈
        p.setPen(QPen(teal, 1.4));
        p.setBrush(tint(teal, 46));
        p.drawEllipse(QPointF(8, 8), 6.0, 6.0);
        p.setBrush(Qt::NoBrush);
        p.setPen(QPen(QColor(0xff, 0xff, 0xff, 210), 1.2));
        p.drawEllipse(QPointF(8, 8), 2.4, 2.4);
        break;
    }
    case gkGroup: {             // 包/分组：圆角矩形 + 顶部标签
        p.setPen(QPen(amber, 1.3));
        p.setBrush(tint(amber, 40));
        p.drawRoundedRect(QRectF(2.0, 3.0, 12.0, 10.0), 1.6, 1.6);
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(2.0, 6.2), QPointF(14.0, 6.2));
        p.drawLine(QPointF(5.0, 3.0), QPointF(5.0, 6.2));
        break;
    }
    case gkBlock: {             // 功能块：方块 + 左三右一引脚
        p.setPen(QPen(blue, 1.3));
        p.setBrush(tint(blue, 40));
        p.drawRoundedRect(QRectF(4.6, 4.6, 6.8, 6.8), 1.2, 1.2);
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(1.6, 6.6), QPointF(4.6, 6.6));
        p.drawLine(QPointF(1.6, 8.0), QPointF(4.6, 8.0));
        p.drawLine(QPointF(1.6, 9.4), QPointF(4.6, 9.4));
        p.drawLine(QPointF(11.4, 8.0), QPointF(14.4, 8.0));
        break;
    }
    case gkFunction: {          // 函数：菱形
        QPolygonF d;
        d << QPointF(8, 2.4) << QPointF(13.6, 8) << QPointF(8, 13.6) << QPointF(2.4, 8);
        p.setPen(QPen(blue, 1.3));
        p.setBrush(tint(blue, 40));
        p.drawPolygon(d);
        break;
    }
    case gkElement: {           // 梯形图元件：方块内一对触点竖线
        p.setPen(QPen(violet, 1.3));
        p.setBrush(tint(violet, 40));
        p.drawRect(QRectF(3.4, 3.4, 9.2, 9.2));
        p.setBrush(Qt::NoBrush);
        p.drawLine(QPointF(5.6, 5.6), QPointF(5.6, 10.4));
        p.drawLine(QPointF(10.4, 5.6), QPointF(10.4, 10.4));
        break;
    }
    }
    p.end();
    return QIcon(pm);
}

const QIcon& Glyph(GlyphKind kind)
{
    static const QIcon lib = MakeGlyph(gkLibrary);
    static const QIcon grp = MakeGlyph(gkGroup);
    static const QIcon blk = MakeGlyph(gkBlock);
    static const QIcon fun = MakeGlyph(gkFunction);
    static const QIcon elm = MakeGlyph(gkElement);
    switch(kind) {
    case gkLibrary: return lib;
    case gkGroup: return grp;
    case gkBlock: return blk;
    case gkFunction: return fun;
    case gkElement: return elm;
    }
    return lib;
}

QString KindText(const StCallPouInfo& e)
{
    if(e.insertCmd != 0) return QObject::tr("LD element");
    return e.isFunctionBlock ? QStringLiteral("FUNCTION_BLOCK")
                             : QStringLiteral("FUNCTION");
}

QColor KindColor(const StCallPouInfo& e)
{
    if(e.insertCmd != 0) return QColor(0x8a, 0x5c, 0xc0);   // 梯形图元件：紫
    return e.isFunctionBlock ? QColor(0x2f, 0x6c, 0xc4)     // 功能块：蓝
                             : QColor(0x1c, 0x86, 0x6a);    // 函数：绿
}

GlyphKind KindGlyph(const StCallPouInfo& e)
{
    if(e.insertCmd != 0) return gkElement;
    return e.isFunctionBlock ? gkBlock : gkFunction;
}

// ---- 过滤器（组合框）选项，与 CODESYS 的"过滤器(F)"同一作用 ----
enum KindFilter { kfAll = 0, kfBlock, kfFunction, kfElement };

// 搜索结果里把命中片段画成黄底（CODESYS 的黄色高亮）
class MatchDelegate : public QStyledItemDelegate
{
public:
    explicit MatchDelegate(QObject* parent = nullptr) : QStyledItemDelegate(parent) {}

    void setNeedle(const QString& n) { m_needle = n; }

    void paint(QPainter* p, const QStyleOptionViewItem& opt,
               const QModelIndex& idx) const override
    {
        QStyleOptionViewItem o(opt);
        initStyleOption(&o, idx);
        const QString text = o.text;
        if(m_needle.isEmpty() || text.isEmpty()) {
            QStyledItemDelegate::paint(p, opt, idx);
            return;
        }
        QStyle* st = o.widget ? o.widget->style() : QApplication::style();
        // 先按样式画底/选中态：把文字留空，文字自己画（命中片段要黄底）
        QStyleOptionViewItem bg(o);
        bg.text.clear();
        st->drawControl(QStyle::CE_ItemViewItem, &bg, p, o.widget);

        const QRect r = st->subElementRect(QStyle::SE_ItemViewItemText, &o, o.widget);
        const QColor normal = o.palette.color(
            (o.state & QStyle::State_Selected) ? QPalette::HighlightedText
                                               : QPalette::Text);
        const QFontMetrics fm(p->font());
        const QString low = text.toLower();
        const QString ndl = m_needle.toLower();

        int x = r.left();
        int pos = 0;
        const auto drawRun = [&](const QString& s, bool hit) {
            if(s.isEmpty()) return;
            const int w = fm.horizontalAdvance(s);
            if(hit) {
                p->fillRect(QRect(x, r.top() + 1, w, r.height() - 2),
                            QColor(0xff, 0xe6, 0x84));
                p->setPen(QColor(0x1a, 0x1a, 0x1a));
            } else {
                p->setPen(normal);
            }
            p->drawText(QRect(x, r.top(), w + 2, r.height()),
                        Qt::AlignVCenter | Qt::AlignLeft | Qt::TextSingleLine, s);
            x += w;
        };
        for(;;) {
            const int hit = low.indexOf(ndl, pos);
            if(hit < 0) {
                drawRun(text.mid(pos), false);
                break;
            }
            drawRun(text.mid(pos, hit - pos), false);
            drawRun(text.mid(hit, ndl.size()), true);
            pos = hit + ndl.size();
        }
    }

private:
    QString m_needle;
};

// 叶子行：名称（带图标）/ 类型（按种类着色 + 倾斜）/ 初始
QTreeWidgetItem* MakeLeaf(QTreeWidget* tree, QTreeWidgetItem* parent,
                          const StCallPouInfo& e, int idx)
{
    auto* leaf = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(tree);
    leaf->setText(0, e.name);
    leaf->setIcon(0, Glyph(KindGlyph(e)));
    leaf->setText(1, KindText(e));
    QFont tf = leaf->font(1);
    tf.setItalic(true);
    leaf->setFont(1, tf);
    leaf->setForeground(1, KindColor(e));
    leaf->setText(2, e.version);
    leaf->setForeground(2, QColor(0x80, 0x80, 0x80));
    leaf->setData(0, kRoleIndex, idx);
    leaf->setToolTip(0, QStringLiteral("%1\n%2").arg(e.name, KindText(e)));
    return leaf;
}

} // namespace

// The catalog assistant switch (CODESYS IAdapterInputAssistant::InputAssistantAddPOUsCategory,
// Adapter.cs default true): whether the category list gets a separate "POU" class
// (project-owned FB/FUNCTION, insertCmd==0 and not part of a built-in library).
// Same QSettings store/group as the operand assistant.
bool IaPouCategory()
{
    const QSettings s(QStringLiteral("LadderApp"),
                      QStringLiteral("LadderEditor"));
    return s.value(QStringLiteral("ld/iaPouCategory"), true).toBool();
}

BOOL Dialogs::ShowInsertAssistant(const QList<StCallPouInfo>& cat, StCallPouInfo* out,
                         QWidget* parent)
{
    if(cat.isEmpty() || out == nullptr) {
        LdUtil::Error(Lang::Tr(
            "目录为空：先在工程里编译出可用的功能块/函数，或检查标准库注入。"));
        return FALSEQ;
    }

    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Insert Assistant"));
    dlg.resize(840, 650);

    auto* root = new QVBoxLayout(&dlg);
    root->setContentsMargins(10, 8, 10, 8);
    root->setSpacing(6);

    int filter = kfAll;
    QString needle;
    QString category;   // 空 = 全部库
    bool    pouOnly = false;   // the "POU" category selected (project POUs, filtered by the isProjectPou anchor)

    // ---- 左上页签：文本搜索 / 类别 ----
    auto* tabBar = new QTabBar(&dlg);
    tabBar->addTab(QObject::tr("Text Search"));
    tabBar->addTab(QObject::tr("Category"));
    tabBar->setDrawBase(false);
    tabBar->setExpanding(false);
    root->addWidget(tabBar);

    auto* pages = new QStackedWidget(&dlg);
    root->addWidget(pages, 3);

    // 页 0：文本搜索（搜索框 + 命中计数 + 结果树）
    auto* searchPage = new QWidget(pages);
    auto* searchCol = new QVBoxLayout(searchPage);
    searchCol->setContentsMargins(0, 0, 0, 0);
    searchCol->setSpacing(4);
    pages->addWidget(searchPage);

    // 页 1：类别（左类别列表 + 右目录树）
    auto* catPage = new QWidget(pages);
    auto* catLay = new QHBoxLayout(catPage);
    catLay->setContentsMargins(0, 0, 0, 0);
    catLay->setSpacing(6);
    pages->addWidget(catPage);

    auto* cats = new QListWidget(catPage);
    cats->setFixedWidth(190);
    cats->setFrameShape(QFrame::StyledPanel);
    catLay->addWidget(cats);

    // 两页各一棵目录树（都是 名称 / 类型 / 初始 三列）
    const auto makeTree = [&](QWidget* parent) {
        auto* t = new QTreeWidget(parent);
        t->setColumnCount(3);
        t->setHeaderLabels({QObject::tr("Name"), QObject::tr("Type"),
                            QObject::tr("Origin")});
        t->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        t->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
        t->header()->setSectionResizeMode(2, QHeaderView::Interactive);
        t->setColumnWidth(2, 240);
        t->setRootIsDecorated(true);
        t->setIconSize(QSize(16, 16));
        t->setUniformRowHeights(true);
        return t;
    };
    auto* tree = makeTree(catPage);
    catLay->addWidget(tree, 1);
    auto* searchTree = makeTree(searchPage);
    auto* searchDelegate = new MatchDelegate(searchTree);
    searchTree->setItemDelegate(searchDelegate);

    auto* find = new QLineEdit(searchPage);
    find->setPlaceholderText(QObject::tr("Search"));
    find->setClearButtonEnabled(true);
    auto* foundLabel = new QLabel(searchPage);
    // Stable, text-independent anchor for probes/tests: the label text is
    // translated (zh "找到 %1 项。"), so lookups must not match on content.
    foundLabel->setObjectName(QStringLiteral("iaFoundLabel"));
    searchCol->addWidget(find);
    searchCol->addWidget(foundLabel);
    searchCol->addWidget(searchTree, 1);

    // ---- 过滤器 + 结构化显示 ----
    auto* filterRow = new QHBoxLayout;
    root->addLayout(filterRow);
    auto* cbStructured = new QCheckBox(QObject::tr("&Structured display"), &dlg);
    cbStructured->setChecked(true);
    filterRow->addWidget(cbStructured);
    filterRow->addStretch(1);
    filterRow->addWidget(new QLabel(QObject::tr("&Filter"), &dlg));
    auto* filterBox = new QComboBox(&dlg);
    filterBox->addItem(QObject::tr("None"), int(kfAll));
    filterBox->addItem(QObject::tr("Function Blocks"), int(kfBlock));
    filterBox->addItem(QObject::tr("Functions"), int(kfFunction));
    filterBox->addItem(QObject::tr("Ladder Elements"), int(kfElement));
    filterRow->addWidget(filterBox);

    // ---- 插入选项 ----
    auto* optRow = new QHBoxLayout;
    root->addLayout(optRow);
    optRow->addStretch(1);
    auto* cbFormat = new QCheckBox(QObject::tr("Format &parameters on insert"), &dlg);
    cbFormat->setChecked(true);
    cbFormat->setEnabled(false);
    cbFormat->setToolTip(QObject::tr(
        "形参映射始终按目录生成，无\"不格式化\"形态"));
    auto* cbNs = new QCheckBox(QObject::tr("Add &namespace on insert"), &dlg);
    cbNs->setEnabled(false);
    cbNs->setToolTip(QObject::tr("本工程模型没有命名空间概念"));
    optRow->addWidget(cbFormat);
    optRow->addSpacing(16);
    optRow->addWidget(cbNs);

    // ---- 文档 ----
    auto* docBox = new QGroupBox(QObject::tr("&Documentation"), &dlg);
    auto* docLay = new QVBoxLayout(docBox);
    docLay->setContentsMargins(6, 4, 6, 6);
    auto* doc = new QPlainTextEdit(docBox);
    doc->setReadOnly(true);
    doc->setMinimumHeight(72);
    docLay->addWidget(doc);
    root->addWidget(docBox, 1);

    // ---- 形参接口 ----
    auto* ifBox = new QGroupBox(QObject::tr("Interface"), &dlg);
    auto* ifLay = new QVBoxLayout(ifBox);
    ifLay->setContentsMargins(6, 4, 6, 6);
    auto* iface = new QTreeWidget(ifBox);
    iface->setColumnCount(4);
    iface->setHeaderLabels({QString(), QObject::tr("Type"),
                            QObject::tr("Section"), QObject::tr("Comment")});
    iface->setRootIsDecorated(false);
    iface->setUniformRowHeights(true);
    iface->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    iface->header()->setStretchLastSection(true);
    iface->setMaximumHeight(118);
    ifLay->addWidget(iface);
    root->addWidget(ifBox);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("OK"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QObject::tr("Cancel"));
    buttons->button(QDialogButtonBox::Ok)->setDefault(true);
    root->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);

    // ---- 过滤 ----
    const auto passFilter = [&](const StCallPouInfo& e) {
        if(filter == kfBlock && !(e.insertCmd == 0 && e.isFunctionBlock)) return false;
        if(filter == kfFunction && !(e.insertCmd == 0 && !e.isFunctionBlock)) return false;
        if(filter == kfElement && e.insertCmd == 0) return false;
        // the "POU" category keys off the data anchor (the library text is a tr
        // string that follows the UI language and cannot be matched)
        if(pouOnly && !e.isProjectPou) return false;
        if(!category.isEmpty() && e.library != category) return false;
        if(!needle.isEmpty() &&
           !e.name.contains(needle, Qt::CaseInsensitive) &&
           !e.group.contains(needle, Qt::CaseInsensitive) &&
           !e.library.contains(needle, Qt::CaseInsensitive)) return false;
        return true;
    };

    // ---- 右下角文档 + 形参 ----
    const auto showDetail = [&](int idx) {
        if(idx < 0 || idx >= cat.count()) return;
        const StCallPouInfo& e = cat[idx];
        doc->setPlainText(e.doc.isEmpty()
                              ? QStringLiteral("%1 %2").arg(KindText(e), e.name)
                              : e.doc);
        iface->clear();
        const auto addRow = [&](const StCallParamInfo& q) {
            auto* it = new QTreeWidgetItem(iface);
            it->setText(0, q.name);
            it->setText(1, q.type);
            it->setText(2, q.dir);
            it->setText(3, q.comment);
        };
        for(const StCallParamInfo& q : e.params) addRow(q);
        if(e.params.isEmpty()) {
            // 目录只给了形参名（老注入路径）：按名字+方向补一行
            for(const QString& n : e.inputs)
                addRow(StCallParamInfo{n, QStringLiteral("BOOL"),
                                       QStringLiteral("VAR_INPUT"), QString()});
            for(const QString& n : e.inOuts)
                addRow(StCallParamInfo{n, QStringLiteral("BOOL"),
                                       QStringLiteral("VAR_IN_OUT"), QString()});
            for(const QString& n : e.outputs)
                addRow(StCallParamInfo{n, QStringLiteral("BOOL"),
                                       QStringLiteral("VAR_OUTPUT"), QString()});
        }
    };

    // ---- 树构建辅助 ----
    const auto topByText = [&](const QString& text) -> QTreeWidgetItem* {
        for(int k = 0; k < tree->topLevelItemCount(); k++)
            if(tree->topLevelItem(k)->text(0) == text) return tree->topLevelItem(k);
        return nullptr;
    };
    const auto childByText = [](QTreeWidgetItem* parent,
                               const QString& text) -> QTreeWidgetItem* {
        for(int k = 0; k < parent->childCount(); k++)
            if(parent->child(k)->text(0) == text) return parent->child(k);
        return nullptr;
    };
    const auto makeNode = [&](QTreeWidgetItem* parent, const QString& text,
                              bool isLib, const QString& version) {
        auto* it = parent ? new QTreeWidgetItem(parent) : new QTreeWidgetItem(tree);
        it->setText(0, text);
        it->setIcon(0, Glyph(isLib ? gkLibrary : gkGroup));
        it->setText(1, QObject::tr(isLib ? "Library" : "Group"));
        QFont f = it->font(1);
        f.setItalic(true);
        it->setFont(1, f);
        it->setForeground(1, QColor(0x60, 0x60, 0x60));
        it->setText(2, version);
        it->setForeground(2, QColor(0x80, 0x80, 0x80));
        return it;
    };

    // ---- 重建两棵树 ----
    const auto rebuild = [&]() {
        tree->clear();
        searchTree->clear();
        const bool structured = cbStructured->isChecked();
        const bool searching = tabBar->currentIndex() == 0;

        int shown = 0;
        for(int i = 0; i < cat.count(); i++) {
            const StCallPouInfo& e = cat[i];
            if(!passFilter(e)) continue;
            ++shown;
            if(searching) {
                MakeLeaf(searchTree, nullptr, e, i);
                continue;
            }
            if(!structured) {
                MakeLeaf(tree, nullptr, e, i);
                continue;
            }
            // 结构化：全部库 → 库/分组/条目；选定某个库 → 分组/条目
            QTreeWidgetItem* host = nullptr;
            if(category.isEmpty()) {
                host = topByText(e.library);
                if(host == nullptr) host = makeNode(nullptr, e.library, true, e.version);
            }
            if(!e.group.isEmpty()) {
                QTreeWidgetItem* grp = host ? childByText(host, e.group)
                                            : topByText(e.group);
                if(grp == nullptr) grp = makeNode(host, e.group, false, QString());
                host = grp;
            }
            MakeLeaf(tree, host, e, i);
        }
        tree->expandAll();
        searchTree->expandAll();
        searchDelegate->setNeedle(searching ? needle : QString());
        foundLabel->setText(QObject::tr("Found %1 item(s).").arg(shown));
    };

    // ---- Category list: All + the optional "POU" project class + each library (stable order) ----
    // The "POU" item exists only when the data anchor does (project POUs present);
    // its filter key is the pouOnly flag, not text (the library text follows the
    // UI language and cannot be a key).
    const auto rebuildCats = [&]() {
        cats->clear();
        cats->addItem(QObject::tr("All"));
        QStringList libs;
        bool hasProject = false;
        const bool pouCat = IaPouCategory();
        for(const StCallPouInfo& e : cat) {
            if(e.isProjectPou) {
                hasProject = true;
                // With the "POU" class on, project POUs belong to that class only
                // and no longer form a second class under the library text
                // "Project POUs"; with it off (or no project POUs) the old
                // behaviour stands - the library text (tr("Project POUs"))
                // forms the class naturally.
                if(pouCat) continue;
            }
            if(!e.library.isEmpty() && !libs.contains(e.library))
                libs << e.library;
        }
        if(pouCat && hasProject)
            cats->addItem(QObject::tr("POU"));
        for(const QString& l : libs) cats->addItem(l);
        int row = 0;
        if(pouOnly) {
            // the "POU" class always sits first (right after All)
            if(cats->count() > 1 && cats->item(1)->text() == QObject::tr("POU"))
                row = 1;
        } else if(!category.isEmpty()) {
            for(int i = 1; i < cats->count(); i++)
                if(cats->item(i)->text() == category) row = i;
        }
        cats->setCurrentRow(row);
    };

    const auto selectedIdx = [&]() {
        QTreeWidget* t = (tabBar->currentIndex() == 0) ? searchTree : tree;
        for(const QTreeWidgetItem* it : t->selectedItems())
            if(it->data(0, kRoleIndex).isValid())
                return it->data(0, kRoleIndex).toInt();
        return -1;
    };
    const auto syncOk = [&]() {
        buttons->button(QDialogButtonBox::Ok)->setEnabled(selectedIdx() >= 0);
    };

    const auto onCurrentChanged = [&](QTreeWidgetItem* cur, QTreeWidgetItem*) {
        if(cur && cur->data(0, kRoleIndex).isValid())
            showDetail(cur->data(0, kRoleIndex).toInt());
        syncOk();
    };
    QObject::connect(tree, &QTreeWidget::currentItemChanged, &dlg, onCurrentChanged);
    QObject::connect(searchTree, &QTreeWidget::currentItemChanged, &dlg,
                     onCurrentChanged);
    const auto onActivated = [&](QTreeWidgetItem* it, int) {
        if(it && it->data(0, kRoleIndex).isValid()) dlg.accept();   // 双击直接插入
    };
    QObject::connect(tree, &QTreeWidget::itemDoubleClicked, &dlg, onActivated);
    QObject::connect(searchTree, &QTreeWidget::itemDoubleClicked, &dlg, onActivated);

    QObject::connect(tabBar, &QTabBar::currentChanged, &dlg, [&](int i) {
        pages->setCurrentIndex(i);
        rebuild();
        syncOk();
    });
    QObject::connect(find, &QLineEdit::textChanged, &dlg, [&](const QString& t) {
        needle = t.trimmed();
        if(!needle.isEmpty() && tabBar->currentIndex() != 0)
            tabBar->setCurrentIndex(0);     // 一输入就切到文本搜索页
        rebuild();
    });
    QObject::connect(cats, &QListWidget::currentRowChanged, &dlg, [&](int row) {
        // the "POU" class keys off the pouOnly flag, not text (text follows the UI language)
        pouOnly = (row > 0 && cats->item(row)->text() == QObject::tr("POU"));
        category = (row <= 0 || pouOnly) ? QString() : cats->item(row)->text();
        rebuild();
        syncOk();
    });
    QObject::connect(filterBox, &QComboBox::currentIndexChanged, &dlg, [&](int) {
        filter = filterBox->currentData().toInt();
        rebuild();
        syncOk();
    });
    QObject::connect(cbStructured, &QCheckBox::toggled, &dlg, [&]() {
        rebuild();
        syncOk();
    });

    rebuildCats();
    rebuild();
    // 打开时停在"类别"页，并选中第一条，文档/接口面板不至于一片空白
    tabBar->setCurrentIndex(1);
    pages->setCurrentIndex(1);
    {
        QTreeWidgetItem* first = nullptr;
        const std::function<void(QTreeWidgetItem*)> walk =
            [&](QTreeWidgetItem* it) {
                if(first != nullptr) return;
                if(it->data(0, kRoleIndex).isValid()) {
                    first = it;
                    return;
                }
                for(int k = 0; k < it->childCount(); k++) walk(it->child(k));
            };
        for(int k = 0; k < tree->topLevelItemCount() && first == nullptr; k++)
            walk(tree->topLevelItem(k));
        if(first != nullptr) {
            tree->setCurrentItem(first);
            tree->scrollToItem(first);
        }
    }
    syncOk();

    if(Dialogs::Exec(&dlg) != QDialog::Accepted) return FALSEQ;
    const int idx = selectedIdx();
    if(idx < 0 || idx >= cat.count()) return FALSEQ;
    *out = cat[idx];
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 操作数版输入助手（CODESYS NWLTextCell 的 "..." → InputAssistant 的
// Variables/ILOperand 分类）：就地编辑一个引脚实参或实例名时，从宿主注入的
// 符号表候选里搜着挑一个。与上面那个目录助手同款交互，但只有一列候选 ——
// 操作数没有库/分组/接口那些层级。
// entries 为空（宿主没装 SetOperandTableCallback / SetOperandWordsCallback）时
// 退化成普通文本输入框："..." 不能变成"点了没反应"，那样用户只会以为功能坏了。
//
// 开关组（CODESYS IAdapterInputAssistant 的用户可见子集，宿主
// "工具→选项→编辑器→输入助手"写 QSettings 组 ld，本对话框打开时读一次）：
//   iaAddressColumn  地址列（默认 true）：候选带地址时多一列
//   iaSeparateScopes 局部/全局分离（默认 false，同 CODESYS 默认）：候选按
//                   local 字段分三组（局部变量 / 全局变量 / 关键字）
//   iaKeywordCategory 关键字单列一档（默认 true，同 CODESYS 的
//                   InputAssistantUseKeywordsInVariables）：关键字自成一组，
//                   **与 iaSeparateScopes 无关**（对侧的 KeywordsCategory 本就
//                   恒独立于 SeparateLocalAndGlobalVars）—— 不勾才混进平表
//  纯名表（local=-1）两种开关都无外形变化 —— 老宿主行为逐字节不变。
//-----------------------------------------------------------------------------
// 类型过滤（可选，见 LdOperandFilter）：候选带类型时顶部多一个"类型"下拉，
// 按 type 收窄候选（编辑点知道期望类型就经 filter.type 预选，例如 FBD 盒
// 实例名单元格给块类型）。纯名表（type 全空）不显示下拉 —— 老宿主逐字节不变。
//-----------------------------------------------------------------------------
BOOL Dialogs::ShowOperandAssistant(const QVector<LdOperandCandidate>& entries,
                                   const QString& title, const QString& cur,
                                   QString* out, QWidget* parent)
{
    return ShowOperandAssistant(entries, title, cur, out, parent, LdOperandFilter());
}

BOOL Dialogs::ShowOperandAssistant(const QVector<LdOperandCandidate>& entries,
                                   const QString& title, const QString& cur,
                                   QString* out, QWidget* parent,
                                   const LdOperandFilter& filter)
{
    if(out == nullptr) return FALSEQ;
    if(entries.isEmpty()) {
        bool ok = false;
        const QString t = QInputDialog::getText(parent, title, title + ":",
                                                QLineEdit::Normal, cur, &ok);
        if(!ok) return FALSEQ;
        *out = t;
        return TRUEQ;
    }

    // ---- 开关（打开时读一次；对话框不在绘制热路径，QSettings 直读无碍）----
    // 与宿主 OptionsDialog 同一份仓库（显式 org/app：库与编辑器在 DLL 边界两侧）
    const QSettings iaSettings(QStringLiteral("LadderApp"),
                               QStringLiteral("LadderEditor"));
    const bool showAddr = iaSettings.value(QStringLiteral("ld/iaAddressColumn"),
                                           true).toBool();
    const bool separateScopes =
        iaSettings.value(QStringLiteral("ld/iaSeparateScopes"), false).toBool()
        // 只有结构化表（local != -1）才谈得上分组
        && entries[0].local >= 0;
    // Keywords get their own group independently of the local/global split: CODESYS
    // always adds a separate InputAssistantKeywordsCategory (gated by
    // InputAssistantUseKeywordsInVariables, default true), while
    // InputAssistantSeparateLocalAndGlobalVars only splits local vs global. Tying
    // the keyword group to iaSeparateScopes made the default (split off) assistant
    // a flat list, which does not match the reference category structure.
    const bool keywordGroup =
        iaSettings.value(QStringLiteral("ld/iaKeywordCategory"), true).toBool()
        && entries[0].local >= 0;
    // 类型过滤只在候选真带类型时摆出来（纯名表 type 全空 -> 没有下拉可摆）
    const QStringList typeChoices = EditorServices::OperandTypeChoices(entries);

    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    auto* vbox = new QVBoxLayout(&dlg);
    auto* topRow = new QHBoxLayout();
    auto* search = new QLineEdit(&dlg);
    search->setPlaceholderText(QObject::tr("搜索符号…"));
    topRow->addWidget(search, 1);
    QComboBox* typeCombo = nullptr;
    if(typeChoices.size() > 1) {
        typeCombo = new QComboBox(&dlg);
        typeCombo->setObjectName(QStringLiteral("iaTypeCombo"));
        typeCombo->addItem(QObject::tr("全部类型"), QString());
        for(const QString& t : typeChoices) typeCombo->addItem(t, t);
        // 预选：编辑点给的期望类型在候选里就选它（不在就保持"全部类型"，
        // 免得一开就空列表 —— 期望类型可能在本 POU 里一个实例都没有）
        typeCombo->setCurrentIndex(
            EditorServices::OperandTypeComboIndex(typeChoices, filter.type));
        typeCombo->setToolTip(QObject::tr("按类型过滤候选"));
        topRow->addWidget(typeCombo);
    }
    vbox->addLayout(topRow);
    const auto selectedType = [&]() -> QString {
        return typeCombo == nullptr ? QString() : typeCombo->currentData().toString();
    };

    // 名称 / 类型 / 地址 三列；地址列关掉时只两列（类型列吃掉剩余宽度）
    auto* list = new QTreeWidget(&dlg);
    list->setColumnCount(3);
    list->setHeaderLabels({QObject::tr("Name"), QObject::tr("Type"),
                           QObject::tr("Address")});
    list->setRootIsDecorated(separateScopes || keywordGroup);
    list->setUniformRowHeights(true);
    list->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    list->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    list->header()->setSectionResizeMode(2, QHeaderView::Interactive);
    list->setColumnWidth(2, 140);
    list->setColumnHidden(2, !showAddr);
    vbox->addWidget(list, 1);

    auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                     &dlg);
    vbox->addWidget(box);
    QObject::connect(box, SIGNAL(accepted()), &dlg, SLOT(accept()));
    QObject::connect(box, SIGNAL(rejected()), &dlg, SLOT(reject()));

    // 候选下标存在行数据里（分组行不带：它们不是候选）
    const int kRoleIndex = Qt::UserRole + 1;
    const auto makeLeaf = [&](QTreeWidgetItem* host, int idx) {
        auto* it = host ? new QTreeWidgetItem(host) : new QTreeWidgetItem(list);
        it->setText(0, entries[idx].name);
        it->setText(1, entries[idx].type);
        it->setText(2, entries[idx].addr);
        it->setData(0, kRoleIndex, idx);
        return it;
    };
    const auto makeGroup = [&](const QString& text) {
        auto* it = new QTreeWidgetItem(list);
        it->setText(0, text);
        QFont f = it->font(0);
        f.setBold(true);
        it->setFont(0, f);
        return it;
    };

    // 过滤：子串匹配（大小写不敏感），空串显示全部。候选顺序照宿主表原序
    // Locate the current value: walk the whole tree (groups included) for a leaf
    // with the same name and park on it (Enter then re-submits it unchanged
    // instead of silently picking the first entry); no hit = each mode keeps its
    // own first item.
    const auto selectCurrent = [&]() {
        if(cur.isEmpty()) return;
        QTreeWidgetItem* hit = nullptr;
        const std::function<void(QTreeWidgetItem*)> walk =
            [&](QTreeWidgetItem* it) {
                if(hit != nullptr) return;
                for(int k = 0; k < it->childCount(); k++) walk(it->child(k));
                if(hit == nullptr && it->data(0, kRoleIndex).isValid()
                   && it->text(0).compare(cur, Qt::CaseInsensitive) == 0)
                    hit = it;
            };
        for(int k = 0; k < list->topLevelItemCount() && hit == nullptr; k++)
            walk(list->topLevelItem(k));
        if(hit != nullptr) {
            list->setCurrentItem(hit);
            list->scrollToItem(hit);
        }
    };
    const auto refill = [&](const QString& needle) {
        list->clear();
        const QString wantType = selectedType();
        const auto match = [&](int i) {
            if(!EditorServices::OperandMatchesType(entries[i], wantType))
                return false;
            return needle.isEmpty()
                   || entries[i].name.contains(needle, Qt::CaseInsensitive);
        };
        const auto groupOf = [&](int i) {
            return EditorServices::OperandGroupOf(entries[i], separateScopes, keywordGroup);
        };
        // 未成组的候选先按宿主原序平铺（CODESYS 的 Variables 档在前）
        for(int i = 0; i < entries.size(); i++)
            if(groupOf(i) < 0 && match(i)) makeLeaf(nullptr, i);
        // 成组的档各一个父节点（局部/全局/关键字，见 OperandGroupOf 的档位定义）；
        // 组内空着就整组不摆（搜索后不留空标题）
        struct G { int slot; const char* name; };
        const G groups[] = {{0, QT_TR_NOOP("局部变量")},
                            {1, QT_TR_NOOP("全局变量")},
                            {2, QT_TR_NOOP("关键字")}};
        for(const G& g : groups) {
            QTreeWidgetItem* host = nullptr;
            for(int i = 0; i < entries.size(); i++) {
                if(groupOf(i) != g.slot || !match(i)) continue;
                if(host == nullptr) host = makeGroup(QObject::tr(g.name));
                makeLeaf(host, i);
            }
        }
        list->expandAll();
        // 默认停第一个可选中的叶子（组节点不可选）—— 平铺项在前时就是第一项，
        // 全成组时就是第一组的第一个孩子（与旧分组行为一致）
        const std::function<QTreeWidgetItem*(QTreeWidgetItem*)> firstLeaf =
            [&](QTreeWidgetItem* it) -> QTreeWidgetItem* {
                if(it == nullptr) return nullptr;
                if(it->data(0, kRoleIndex).isValid()) return it;
                for(int k = 0; k < it->childCount(); k++)
                    if(QTreeWidgetItem* hit = firstLeaf(it->child(k))) return hit;
                return nullptr;
            };
        for(int k = 0; k < list->topLevelItemCount(); k++)
            if(QTreeWidgetItem* hit = firstLeaf(list->topLevelItem(k))) {
                list->setCurrentItem(hit);
                break;
            }
        selectCurrent();
    };
    QObject::connect(search, &QLineEdit::textChanged, &dlg,
                     [&](const QString& t) { refill(t); });
    if(typeCombo != nullptr)
        QObject::connect(typeCombo,
                         QOverload<int>::of(&QComboBox::currentIndexChanged),
                         &dlg, [&](int) { refill(search->text()); });
    QObject::connect(list, &QTreeWidget::itemDoubleClicked, &dlg, [&](QTreeWidgetItem* it, int) {
        if(it != nullptr && it->data(0, kRoleIndex).isValid()) dlg.accept();
    });
    const auto syncOk = [&]() {
        QTreeWidgetItem* it = list->currentItem();
        const bool has = it != nullptr && it->data(0, kRoleIndex).isValid();
        const bool typed = !search->text().trimmed().isEmpty();
        box->button(QDialogButtonBox::Ok)->setEnabled(has || typed);
    };
    QObject::connect(list, &QTreeWidget::currentItemChanged, &dlg,
                     [&](QTreeWidgetItem*, QTreeWidgetItem*) { syncOk(); });
    QObject::connect(search, &QLineEdit::textChanged, &dlg,
                     [&](const QString&) { syncOk(); });
    if(typeCombo != nullptr)
        QObject::connect(typeCombo,
                         QOverload<int>::of(&QComboBox::currentIndexChanged),
                         &dlg, [&](int) { syncOk(); });
    refill(QString());
    syncOk();

    search->setFocus();
    search->selectAll();
    if(Dialogs::Exec(&dlg) != QDialog::Accepted) return FALSEQ;
    QTreeWidgetItem* it = list->currentItem();
    if(it == nullptr || !it->data(0, kRoleIndex).isValid()) {
        // 没有候选（搜索无结果）而用户按了确定：把搜索框里的字原样回传，
        // 等价于"我就是要写这个名字"（未声明名照样能编，宿主会给红线）
        *out = search->text().trimmed();
        return TRUEQ;
    }
    *out = it->text(0);
    return TRUEQ;
}
