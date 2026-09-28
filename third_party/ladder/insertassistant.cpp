//-----------------------------------------------------------------------------
// 输入助手（对齐 CODESYS 的"调用助手"对话框）：从"库 → 分组 → 条目"的目录树
// 里挑一个可插入对象，右侧实时给出文档与形参接口，确定后由调用方落地。
//
// 目录数据由编辑器注入（EditorServices::SetStCallCatalog）：内置标准库条目
// 带 insertCmd（直接走 ProcessMenu 生成对应 ELEM_*），用户 POU 条目 insertCmd=0
// （生成一个预配置好的 ST_CALL 指令盒）。
//-----------------------------------------------------------------------------
#include "ldmicro.h"
#include "maincontrols.h"

#include <QCheckBox>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSplitter>
#include <QTabWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {

// 目录条目 -> 树节点的用户数据（QVariant 里存下标，避免拷贝整个结构）
const int kRoleIndex = Qt::UserRole + 1;

QString KindText(const StCallPouInfo& e)
{
    if(e.insertCmd != 0) return QObject::tr("LD element");
    return e.isFunctionBlock ? QStringLiteral("FUNCTION_BLOCK")
                             : QStringLiteral("FUNCTION");
}

// 类别过滤项
enum KindFilter { kfAll = 0, kfBlock, kfFunction, kfElement };

} // namespace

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
    dlg.resize(760, 620);

    auto* lay = new QVBoxLayout(&dlg);
    lay->setContentsMargins(10, 10, 10, 10);

    auto* top = new QHBoxLayout;
    lay->addLayout(top, 3);

    // ---- 左：文本搜索 / 类别 两个 tab ----
    auto* tabs = new QTabWidget(&dlg);
    auto* searchPage = new QWidget(tabs);
    auto* searchLay = new QVBoxLayout(searchPage);
    searchLay->setContentsMargins(4, 4, 4, 4);
    auto* find = new QLineEdit(searchPage);
    find->setPlaceholderText(QObject::tr("Search"));
    auto* hits = new QListWidget(searchPage);
    searchLay->addWidget(find);
    searchLay->addWidget(hits, 1);

    auto* catPage = new QWidget(tabs);
    auto* catLay = new QVBoxLayout(catPage);
    catLay->setContentsMargins(4, 4, 4, 4);
    auto* kinds = new QListWidget(catPage);
    kinds->addItem(QObject::tr("All"));
    kinds->addItem(QObject::tr("Function Blocks"));
    kinds->addItem(QObject::tr("Functions"));
    kinds->addItem(QObject::tr("Ladder Elements"));
    kinds->setCurrentRow(0);
    catLay->addWidget(kinds, 1);

    tabs->addTab(searchPage, QObject::tr("Text Search"));
    tabs->addTab(catPage, QObject::tr("Category"));
    top->addWidget(tabs, 1);

    // ---- 右：目录树 ----
    auto* tree = new QTreeWidget(&dlg);
    tree->setColumnCount(3);
    tree->setHeaderLabels({QObject::tr("Name"), QObject::tr("Type"),
                           QObject::tr("Origin")});
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    tree->header()->setSectionResizeMode(2, QHeaderView::Interactive);
    tree->setColumnWidth(2, 260);
    tree->setRootIsDecorated(true);
    top->addWidget(tree, 3);

    // ---- 三个勾选 ----
    auto* optRow = new QHBoxLayout;
    lay->addLayout(optRow);
    auto* cbStructured = new QCheckBox(QObject::tr("&Structured display"), &dlg);
    cbStructured->setChecked(true);
    auto* cbFormat = new QCheckBox(QObject::tr("Format &parameters on insert"), &dlg);
    cbFormat->setChecked(true);
    cbFormat->setEnabled(false);
    cbFormat->setToolTip(QObject::tr(
        "形参映射始终按目录生成，无\"不格式化\"形态"));
    auto* cbNs = new QCheckBox(QObject::tr("Add &namespace on insert"), &dlg);
    cbNs->setEnabled(false);
    cbNs->setToolTip(QObject::tr("本工程模型没有命名空间概念"));
    optRow->addWidget(cbStructured);
    optRow->addStretch(2);
    optRow->addWidget(cbFormat);
    optRow->addStretch(1);
    optRow->addWidget(cbNs);
    optRow->addStretch(2);

    // ---- 文档 + 接口 ----
    auto* lower = new QVBoxLayout;
    lay->addLayout(lower, 2);
    auto* docBox = new QGroupBox(QObject::tr("&Documentation"), &dlg);
    auto* docLay = new QVBoxLayout(docBox);
    docLay->setContentsMargins(6, 4, 6, 6);
    auto* doc = new QPlainTextEdit(docBox);
    doc->setReadOnly(true);
    doc->setMaximumHeight(96);
    docLay->addWidget(doc);
    lower->addWidget(docBox);

    auto* ifBox = new QGroupBox(&dlg);
    auto* ifLay = new QVBoxLayout(ifBox);
    ifLay->setContentsMargins(6, 4, 6, 6);
    auto* iface = new QTreeWidget(ifBox);
    iface->setColumnCount(4);
    iface->setHeaderLabels({QString(), QObject::tr("Type"),
                            QObject::tr("Section"), QObject::tr("Comment")});
    iface->setRootIsDecorated(false);
    iface->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    iface->setMaximumHeight(120);
    ifLay->addWidget(iface);
    lower->addWidget(ifBox);

    auto* buttons = new QDialogButtonBox(
        QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    buttons->button(QDialogButtonBox::Ok)->setText(QObject::tr("OK"));
    buttons->button(QDialogButtonBox::Cancel)->setText(QObject::tr("Cancel"));
    lay->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);

    int filter = kfAll;
    QString needle;

    const auto passFilter = [&](const StCallPouInfo& e) {
        if(filter == kfBlock && !(e.insertCmd == 0 && e.isFunctionBlock)) return false;
        if(filter == kfFunction && !(e.insertCmd == 0 && !e.isFunctionBlock)) return false;
        if(filter == kfElement && e.insertCmd == 0) return false;
        if(!needle.isEmpty() &&
           !e.name.contains(needle, Qt::CaseInsensitive) &&
           !e.group.contains(needle, Qt::CaseInsensitive) &&
           !e.library.contains(needle, Qt::CaseInsensitive)) return false;
        return true;
    };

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

    const auto rebuild = [&]() {
        tree->clear();
        hits->clear();
        const bool structured = cbStructured->isChecked();
        QHash<QString, QTreeWidgetItem*> libs, groups;
        for(int i = 0; i < cat.count(); i++) {
            const StCallPouInfo& e = cat[i];
            if(!passFilter(e)) continue;
            QTreeWidgetItem* leaf = nullptr;
            if(structured) {
                QTreeWidgetItem* lib = libs.value(e.library, nullptr);
                if(!lib) {
                    lib = new QTreeWidgetItem(tree);
                    lib->setText(0, e.library);
                    lib->setText(1, QObject::tr("Library"));
                    lib->setText(2, e.version);
                    libs.insert(e.library, lib);
                }
                const QString gk = e.library + QLatin1Char('/') + e.group;
                QTreeWidgetItem* grp = groups.value(gk, nullptr);
                if(!grp) {
                    grp = e.group.isEmpty() ? lib : new QTreeWidgetItem(lib);
                    if(!e.group.isEmpty()) {
                        grp->setText(0, e.group);
                        grp->setText(1, QObject::tr("Group"));
                        groups.insert(gk, grp);
                    }
                }
                leaf = new QTreeWidgetItem(grp);
            } else {
                leaf = new QTreeWidgetItem(tree);
            }
            leaf->setText(0, e.name);
            leaf->setText(1, KindText(e));
            leaf->setText(2, e.version);
            leaf->setData(0, kRoleIndex, i);
            hits->addItem(QStringLiteral("%1  (%2)").arg(e.name, KindText(e)));
            hits->item(hits->count() - 1)->setData(kRoleIndex, i);
        }
        tree->expandAll();
    };

    const auto selectedIdx = [&]() {
        for(const QTreeWidgetItem* it : tree->selectedItems())
            if(it->data(0, kRoleIndex).isValid())
                return it->data(0, kRoleIndex).toInt();
        return -1;
    };

    QObject::connect(tree, &QTreeWidget::currentItemChanged, &dlg,
                     [&](QTreeWidgetItem* cur, QTreeWidgetItem*) {
        if(cur && cur->data(0, kRoleIndex).isValid())
            showDetail(cur->data(0, kRoleIndex).toInt());
    });
    QObject::connect(hits, &QListWidget::currentRowChanged, &dlg, [&](int row) {
        if(row < 0 || row >= hits->count()) return;
        showDetail(hits->item(row)->data(kRoleIndex).toInt());
    });
    QObject::connect(find, &QLineEdit::textChanged, &dlg, [&](const QString& t) {
        needle = t.trimmed();
        if(!needle.isEmpty()) tabs->setCurrentWidget(searchPage);
        rebuild();
    });
    QObject::connect(kinds, &QListWidget::currentRowChanged, &dlg, [&](int row) {
        filter = row < 0 ? kfAll : row;
        rebuild();
    });
    QObject::connect(cbStructured, &QCheckBox::toggled, &dlg,
                     [&]() { rebuild(); });

    rebuild();
    // 打开时先选中第一个条目，文档/接口面板不至于一片空白
    for(int i = 0; i < cat.count(); i++) {
        const auto items = tree->findItems(cat[i].name, Qt::MatchExactly, 0);
        if(items.isEmpty() || !items.first()->data(0, kRoleIndex).isValid())
            continue;
        tree->setCurrentItem(items.first());
        showDetail(i);
        break;
    }

    if(Dialogs::Exec(&dlg) != QDialog::Accepted) return FALSEQ;
    const int idx = selectedIdx();
    if(idx < 0 || idx >= cat.count()) return FALSEQ;
    *out = cat[idx];
    return TRUEQ;
}
