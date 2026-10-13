// 「网络组态」页签实现：可视化拓扑 + 设备目录 + 从站参数。
#include "NetTopologyDialog.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSpinBox>
#include <QSplitter>
#include <QToolButton>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>

#include <algorithm>

#include "AppIcons.h"
#include "DeviceCatalog.h"
#include "EcatTopologyView.h"
#include "HintLabel.h"

using namespace ladderapp;

namespace {

// 设备目录树：拖动时把"型号"打包成拓扑画布认识的载荷
class CatalogTree : public QTreeWidget
{
public:
    explicit CatalogTree(QWidget* parent) : QTreeWidget(parent) {}

protected:
    QStringList mimeTypes() const override { return {DeviceCatalog::MimeType()}; }
    QMimeData* mimeData(const QList<QTreeWidgetItem*>& items) const override
    {
        if (items.isEmpty()) return nullptr;               // 厂商分组行：不可拖
        const int idx = items.first()->data(0, Qt::UserRole).toInt();
        const auto& devs = DeviceCatalog::Instance().Devices();
        if (idx < 0 || idx >= int(devs.size())) return nullptr;
        return DeviceCatalog::MakeMime(devs[size_t(idx)]);
    }
};

QString KindLabelOf(const QString& kind)
{
    // label translated via the "Lang" context (same as DeviceCatalog::KindLabel)
    return QCoreApplication::translate("Lang",
                                       EcatKindLabel(kind.toStdString()));
}

const char* kKinds[] = {"coupler", "di", "do", "io", "ai", "ao", "drive", "other", nullptr};

}  // namespace

NetTopologyDialog::NetTopologyDialog(const ProjectDoc& doc, QWidget* parent, bool embedded)
    : QDialog(parent), m_doc(doc)
{
    if (!embedded) {
        setWindowTitle(tr("网络组态（EtherCAT 从站拓扑）"));
        setMinimumSize(900, 620);
    }
    buildUi(doc, embedded);
    // 打开即按文档画一遍链路（含未落库的参照：轴/IO 位徽标）
    m_view->SetModel(doc.ethercat.esiDevices, doc.ethercat.cycleUs, doc.ethercat.axes,
                     doc.ethercat.ioBits);
    refreshParamPanel();
}

void NetTopologyDialog::buildUi(const ProjectDoc& doc, bool embedded)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    // ---- 工具栏 ----
    auto* bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("canvasToolbar"));
    auto* bl = new QHBoxLayout(bar);
    bl->setContentsMargins(8, 6, 8, 6);
    bl->setSpacing(6);
    auto addBtn = [&](const QString& text, const QString& tip, auto slot) {
        auto* b = new QToolButton(bar);
        b->setText(text);
        b->setToolTip(tip);
        connect(b, &QToolButton::clicked, this, slot);
        bl->addWidget(b);
        return b;
    };
    auto* addDev = addBtn(tr("添加设备"),
                          tr("把右侧设备目录里选中的型号追加到链路末尾\n"
                             "（也可以直接把目录里的设备拖到画布上的插入位置）"),
                          [this] { addSelectedDevice(); });
    addDev->setObjectName(QStringLiteral("accentButton"));
    addDev->setProperty("probeAnchor", QStringLiteral("ntAddDev"));   // stable probe/test anchor (objectName is occupied by the stylesheet)
    m_delBtn = addBtn(tr("删除从站（Del）"), tr("删除选中的从站（后面的站号自动前移）"),
                      [this] { m_view->RemoveCurrent(); });
    m_delBtn->setObjectName(QStringLiteral("ntDelSlave"));   // stable probe/test anchor (text varies by language)
    m_leftBtn = addBtn(tr("◀ 左移"), tr("与左边一台交换位置（站号随之交换）"),
                       [this] { m_view->MoveCurrent(-1); });
    m_rightBtn = addBtn(tr("右移 ▶"), tr("与右边一台交换位置（站号随之交换）"),
                        [this] { m_view->MoveCurrent(1); });
    addBtn(tr("重编站号"), tr("站号 = 链路位置 + 1（CODESYS 的自动站号语义）"),
           [this] {
               m_view->Renumber();
               refreshParamPanel();
               emit changed();
           });
    bl->addSpacing(12);
    addBtn(tr("载入 ESI 文件…"),
           tr("导入厂商 ESI（XML）作为外部设备：解析后进设备库，可反复拖用"),
           [this] { importEsiFile(); });
    addBtn(tr("打开设备库目录"), tr("用户 ESI 库所在目录（导入的 ESI 都存这里）"),
           [] {
               QDesktopServices::openUrl(
                   QUrl::fromLocalFile(DeviceCatalog::Instance().LibraryDir()));
           });
    addBtn(tr("端口与协议…"), tr("串口 / 网口 / 内置服务端口的协议配置（原网络组态对话框）"),
           [this] { emit portsRequested(); });
    bl->addSpacing(12);
    bl->addWidget(new QLabel(tr("缩放："), bar));
    addBtn(QStringLiteral("−"), tr("缩小视图（Ctrl+滚轮）"),
           [this] { m_view->ZoomBy(1.0 / 1.25); });
    auto* zoomReset = addBtn(QStringLiteral("100%"), tr("恢复 100%"), [this] { m_view->ResetZoom(); });
    addBtn(QStringLiteral("＋"), tr("放大视图（Ctrl+滚轮）"), [this] { m_view->ZoomBy(1.25); });
    bl->addStretch(1);
    auto* hint = new HintLabel(
        tr("拖：从右侧设备目录拖一台设备到画布即插入从站 · 画布内拖动从站可左右重排 · "
           "双击从站编辑参数 · 站号 = 链路位置（自动分配）"),
        bar);
    bl->addWidget(hint, 1);

    // 工具栏整条进横向滚动区：按钮再多也不顶宽这一页（与 FBD/SFC 页同一做法）
    auto* barScroll = new QScrollArea(this);
    barScroll->setObjectName(QStringLiteral("canvasToolbarScroll"));
    barScroll->setWidget(bar);
    barScroll->setWidgetResizable(true);
    barScroll->setFrameShape(QFrame::NoFrame);
    barScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    barScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    barScroll->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    barScroll->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    root->addWidget(barScroll);

    // ---- 主体：左画布 + 右设备目录 ----
    auto* split = new QSplitter(Qt::Horizontal, this);
    m_view = new EcatTopologyView(split);
    m_view->setObjectName(QStringLiteral("ecatTopology"));
    split->addWidget(m_view);

    auto* side = new QWidget(split);
    auto* sideLay = new QVBoxLayout(side);
    sideLay->setContentsMargins(8, 6, 8, 6);
    sideLay->setSpacing(4);
    sideLay->addWidget(new QLabel(tr("设备目录（拖到画布插入）"), side));
    m_search = new QLineEdit(side);
    m_search->setPlaceholderText(tr("搜索型号 / 名称 / 厂商…"));
    m_search->setClearButtonEnabled(true);
    sideLay->addWidget(m_search);
    m_catalog = new CatalogTree(side);
    m_catalog->setHeaderLabels({tr("型号"), tr("说明")});
    m_catalog->setColumnWidth(0, 116);   // EK1100/EL1008 这种 6~7 字符的型号要放得下
    m_catalog->header()->setStretchLastSection(true);
    m_catalog->setRootIsDecorated(true);
    m_catalog->setSelectionMode(QAbstractItemView::SingleSelection);
    m_catalog->setDragEnabled(true);
    m_catalog->setDragDropMode(QAbstractItemView::DragOnly);
    m_catalog->setContextMenuPolicy(Qt::CustomContextMenu);
    sideLay->addWidget(m_catalog, 1);
    m_emptyHint = new HintLabel(
        tr("内置型号来自本机型号表；「用户 ESI 库」是你导入的 ESI 文件，随工程反复使用。"),
        side);
    m_emptyHint->setWordWrap(true);
    sideLay->addWidget(m_emptyHint);
    split->addWidget(side);
    split->setStretchFactor(0, 3);
    split->setStretchFactor(1, 1);
    split->setSizes({800, 320});
    root->addWidget(split, 1);

    // ---- 从站参数 ----
    auto* box = new QGroupBox(tr("从站参数（选中从站后编辑，立即记入草稿）"), this);
    auto* grid = new QGridLayout(box);
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(6);
    m_station = new QLabel(QStringLiteral("—"), box);
    m_type = new QLineEdit(box);
    m_type->setPlaceholderText(tr("型号，如 EK1100 / EL1008 / SV660N"));
    m_name = new QLineEdit(box);
    m_name->setPlaceholderText(tr("设备名（可为空）"));
    m_kind = new QComboBox(box);
    for (int i = 0; kKinds[i] != nullptr; ++i)
        m_kind->addItem(KindLabelOf(QString::fromLatin1(kKinds[i])),
                        QString::fromLatin1(kKinds[i]));
    m_vendor = new QLabel(QStringLiteral("—"), box);
    m_source = new QLabel(QStringLiteral("—"), box);
    m_source->setTextInteractionFlags(Qt::TextSelectableByMouse);
    m_refs = new QLabel(QStringLiteral("—"), box);
    m_refs->setTextInteractionFlags(Qt::TextSelectableByMouse);

    grid->addWidget(new QLabel(tr("站号："), box), 0, 0);
    grid->addWidget(m_station, 0, 1);
    grid->addWidget(new QLabel(tr("型号："), box), 0, 2);
    grid->addWidget(m_type, 0, 3);
    grid->addWidget(new QLabel(tr("设备名："), box), 1, 0);
    grid->addWidget(m_name, 1, 1, 1, 3);
    grid->addWidget(new QLabel(tr("类别："), box), 2, 0);
    grid->addWidget(m_kind, 2, 1);
    grid->addWidget(new QLabel(tr("厂商："), box), 2, 2);
    grid->addWidget(m_vendor, 2, 3);
    grid->addWidget(new QLabel(tr("来源："), box), 3, 0);
    grid->addWidget(m_source, 3, 1, 1, 3);
    grid->addWidget(new QLabel(tr("引用："), box), 4, 0);
    grid->addWidget(m_refs, 4, 1, 1, 3);
    grid->setColumnStretch(1, 1);
    grid->setColumnStretch(3, 1);

    auto* acts = new QHBoxLayout;
    m_axisBtn = new QPushButton(tr("添加为轴"), box);
    m_axisBtn->setObjectName(QStringLiteral("ntAddAxis"));   // stable probe/test anchor (text varies by language)
    m_axisBtn->setToolTip(tr("按该从站的站号建一条轴（AXIS_REF），默认 1:1 工程单位\n"
                             "轴表在「EtherCAT 组态」页签里可以再细调"));
    m_bitsBtn = new QPushButton(tr("生成 IO 位…"), box);
    m_bitsBtn->setToolTip(tr("按点数生成该从站的 IO 位映射（粗配）\n"
                             "要按 PDO 精确映射请用「载入 ESI 文件…」勾选条目"));
    acts->addWidget(m_axisBtn);
    acts->addWidget(m_bitsBtn);
    acts->addStretch();
    if (embedded) {
        auto* apply = new QPushButton(tr("应用到工程"), box);
        apply->setObjectName(QStringLiteral("accentButton"));
        apply->setProperty("probeAnchor", QStringLiteral("ntApply"));   // stable probe/test anchor (objectName is occupied by the stylesheet)
        apply->setToolTip(tr("把当前链路写入工程（保存 / 运行检查前也会自动应用）"));
        connect(apply, &QPushButton::clicked, this, [this] { emit applyRequested(); });
        acts->addWidget(apply);
    }
    grid->addLayout(acts, 5, 0, 1, 4);

    root->addWidget(box);

    // ---- 状态行（校验 / 悬空引用提示）----
    m_status = new HintLabel(this);
    m_status->setContentsMargins(10, 2, 10, 6);
    root->addWidget(m_status);

    if (!embedded) {
        auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(bb, &QDialogButtonBox::accepted, this, &QDialog::accept);
        connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
        root->addWidget(bb);
    }

    // ---- 接线 ----
    connect(m_search, &QLineEdit::textChanged, this, [this](const QString&) { rebuildCatalog(); });
    connect(m_catalog, &QTreeWidget::itemDoubleClicked, this, [this](QTreeWidgetItem* it, int) {
        if (it != nullptr && it->data(0, Qt::UserRole).toInt() >= 0) addSelectedDevice();
    });
    connect(m_catalog, &QWidget::customContextMenuRequested, this, [this](const QPoint& pos) {
        QTreeWidgetItem* it = m_catalog->itemAt(pos);
        if (it == nullptr || it->data(0, Qt::UserRole).toInt() < 0) return;
        const int idx = it->data(0, Qt::UserRole).toInt();
        const auto& devs = DeviceCatalog::Instance().Devices();
        if (idx < 0 || idx >= int(devs.size())) return;
        const EcCatalogDevice& d = devs[size_t(idx)];
        QMenu menu(this);
        QAction* aAdd = menu.addAction(tr("插入到链路末尾"));
        QAction* aDelFile = nullptr;
        if (!d.builtin && !d.file.isEmpty())
            aDelFile = menu.addAction(tr("从设备库删除该 ESI 文件…"));
        QAction* hit = menu.exec(m_catalog->viewport()->mapToGlobal(pos));
        if (hit == aAdd) {
            m_catalog->setCurrentItem(it);
            addSelectedDevice();
        } else if (hit != nullptr && hit == aDelFile) {
            const auto r = QMessageBox::question(
                this, tr("删除设备库文件"),
                tr("从设备库删除 %1？\n（文件会从设备库目录移除，工程里已插入的从站不受影响）")
                    .arg(QFileInfo(d.file).fileName()));
            if (r == QMessageBox::Yes) {
                QString err;
                if (!DeviceCatalog::Instance().RemoveEsi(d.file, &err))
                    QMessageBox::warning(this, tr("删除设备库文件"), err);
                rebuildCatalog();
            }
        }
    });
    connect(m_view, &EcatTopologyView::selectionChanged, this,
            [this](int) { refreshParamPanel(); });
    connect(m_view, &EcatTopologyView::structureChanged, this, [this] {
        refreshParamPanel();
        emit changed();
    });
    connect(m_view, &EcatTopologyView::zoomChanged, this, [zoomReset](qreal z) {
        zoomReset->setText(QStringLiteral("%1%").arg(int(z * 100 + 0.5)));
    });
    connect(m_view, &EcatTopologyView::paramsRequested, this, [this](int) {
        m_type->setFocus();
        m_type->selectAll();
    });
    connect(m_view, &EcatTopologyView::axisRequested, this, [this](int) { addAxisForCurrent(); });
    connect(m_view, &EcatTopologyView::bitsRequested, this, [this](int) { addBitsForCurrent(); });
    connect(m_type, &QLineEdit::textEdited, this, [this](const QString&) { applyParamsFromUi(); });
    connect(m_name, &QLineEdit::textEdited, this, [this](const QString&) { applyParamsFromUi(); });
    connect(m_kind, &QComboBox::currentIndexChanged, this, [this](int) { applyParamsFromUi(); });
    connect(m_axisBtn, &QPushButton::clicked, this, [this] { addAxisForCurrent(); });
    connect(m_bitsBtn, &QPushButton::clicked, this, [this] { addBitsForCurrent(); });

    rebuildCatalog();
    updateStatusLine();
}

//-----------------------------------------------------------------------------
// 设备目录
//-----------------------------------------------------------------------------
void NetTopologyDialog::rebuildCatalog()
{
    if (m_catalog == nullptr) return;
    const DeviceCatalog& cat = DeviceCatalog::Instance();
    const std::vector<int> hits = cat.Search(m_search != nullptr ? m_search->text() : QString());
    const auto& devs = cat.Devices();

    m_catalog->clear();
    QString curVendor;
    QTreeWidgetItem* group = nullptr;
    for (int idx : hits) {
        if (idx < 0 || idx >= int(devs.size())) continue;
        const EcCatalogDevice& d = devs[size_t(idx)];
        if (group == nullptr || d.vendor != curVendor) {
            curVendor = d.vendor;
            // Group titles are translated at display time (msgids extracted from the DeviceCatalog table's NOOP);
            // comparisons still use the source curVendor (the data), so language switches don't affect grouping.
            group = new QTreeWidgetItem(
                m_catalog, {QObject::tr(curVendor.toUtf8().constData()), QString()});
            group->setFirstColumnSpanned(false);
            group->setFlags(Qt::ItemIsEnabled);   // 分组行：不可选（也就拖不动）
            QFont f = group->font(0);
            f.setBold(true);
            group->setFont(0, f);
            group->setIcon(0, AppIcons::Get(QStringLiteral("folder")));
            curVendor = d.vendor;
        }
        auto* item = new QTreeWidgetItem(group, {d.type, d.Detail()});
        item->setIcon(0, AppIcons::Get(QStringLiteral("ec_") + (d.kind.isEmpty() ? QStringLiteral("other") : d.kind)));
        item->setData(0, Qt::UserRole, idx);
        item->setToolTip(0, tr("%1\n类别：%2\n来源：%3")
                                .arg(d.name.isEmpty()
                                         ? d.type
                                         : QObject::tr(d.name.toUtf8().constData()))
                                .arg(d.KindLabel())
                                .arg(d.file.isEmpty() ? tr("内置型号表")
                                                      : QDir::toNativeSeparators(d.file)));
        item->setToolTip(1, item->toolTip(0));
    }
    m_catalog->expandAll();
    if (m_emptyHint != nullptr) {
        const int nUser = int(std::count_if(devs.begin(), devs.end(),
                                            [](const EcCatalogDevice& d) { return !d.builtin; }));
        m_emptyHint->setFullText(
            hits.empty()
                ? tr("没有匹配的设备。可用「载入 ESI 文件…」把厂商 ESI 加进设备库后再拖。")
                : tr("内置 %1 个型号 · 用户 ESI 库 %2 个（库目录见工具栏「打开设备库目录」）")
                      .arg(devs.size() - nUser)
                      .arg(nUser));
    }
}

void NetTopologyDialog::addSelectedDevice()
{
    QTreeWidgetItem* it = m_catalog != nullptr ? m_catalog->currentItem() : nullptr;
    if (it == nullptr || it->data(0, Qt::UserRole).toInt() < 0) {
        QMessageBox::information(this, tr("添加设备"),
                                 tr("先在右侧设备目录里选中一个型号。"));
        return;
    }
    const int idx = it->data(0, Qt::UserRole).toInt();
    const auto& devs = DeviceCatalog::Instance().Devices();
    if (idx < 0 || idx >= int(devs.size())) return;
    const int at = m_view->InsertDevice(devs[size_t(idx)], -1);
    m_view->SetCurrentIndex(at);
    refreshParamPanel();
    emit changed();
}

void NetTopologyDialog::importEsiFile()
{
    const QString path = QFileDialog::getOpenFileName(
        this, tr("载入 ESI 文件"), QString(), tr("ESI 文件 (*.xml);;所有文件 (*)"));
    if (path.isEmpty()) return;
    QString err;
    int added = 0;
    if (!DeviceCatalog::Instance().ImportEsi(path, &err, &added)) {
        QMessageBox::warning(this, tr("载入 ESI 文件"), err);
        return;
    }
    rebuildCatalog();
    m_status->setFullText(tr("已导入 %1 个设备型号到用户 ESI 库：%2（可直接拖到画布）")
                              .arg(added)
                              .arg(QFileInfo(path).fileName()));
}

//-----------------------------------------------------------------------------
// 参数区 / 状态行
//-----------------------------------------------------------------------------
void NetTopologyDialog::refreshParamPanel()
{
    const int idx = m_view != nullptr ? m_view->CurrentIndex() : -1;
    const auto& slaves = m_view->Slaves();
    const bool has = idx >= 0 && idx < int(slaves.size());

    for (QWidget* w : {static_cast<QWidget*>(m_type), static_cast<QWidget*>(m_name),
                       static_cast<QWidget*>(m_kind), static_cast<QWidget*>(m_axisBtn),
                       static_cast<QWidget*>(m_bitsBtn), static_cast<QWidget*>(m_delBtn),
                       static_cast<QWidget*>(m_leftBtn), static_cast<QWidget*>(m_rightBtn)})
        w->setEnabled(has);
    if (m_delBtn != nullptr) m_delBtn->setEnabled(has);
    if (m_leftBtn != nullptr) m_leftBtn->setEnabled(has && idx > 0);
    if (m_rightBtn != nullptr)
        m_rightBtn->setEnabled(has && idx < int(slaves.size()) - 1);

    if (!has) {
        m_station->setText(QStringLiteral("—"));
        m_loading = true;
        m_type->clear();
        m_name->clear();
        m_kind->setCurrentIndex(int(m_kind->findData(QStringLiteral("other"))));
        m_vendor->setText(QStringLiteral("—"));
        m_source->setText(QStringLiteral("—"));
        m_refs->setText(QStringLiteral("—"));
        m_loading = false;
        updateStatusLine();
        return;
    }

    const EsiDeviceRef& s = slaves[size_t(idx)];
    m_loading = true;
    m_station->setText(tr("站 %1（链路第 %2 台）").arg(s.slave).arg(idx + 1));
    if (m_type->text() != QString::fromStdString(s.type))
        m_type->setText(QString::fromStdString(s.type));
    if (m_name->text() != QString::fromStdString(s.name))
        m_name->setText(QString::fromStdString(s.name));
    const QString kind = QString::fromStdString(EcatKindOf(s));
    const int ki = int(m_kind->findData(kind));
    if (ki >= 0 && m_kind->currentIndex() != ki) m_kind->setCurrentIndex(ki);
    m_vendor->setText(s.vendor.empty() ? tr("（未声明）") : QString::fromStdString(s.vendor));
    m_source->setText(s.file.empty() ? tr("内置型号表 / 手工填写")
                                     : QDir::toNativeSeparators(QString::fromStdString(s.file)));
    const QStringList axes = m_view->AxisRefsOf(idx);
    const int bits = m_view->BitCountOf(idx);
    m_refs->setText(tr("轴：%1 · IO 位：%2")
                        .arg(axes.isEmpty() ? tr("无") : axes.join(QStringLiteral(", ")))
                        .arg(bits));
    m_loading = false;
    updateStatusLine();
}

// 参数区的用户编辑 -> 立即写回草稿（只在这里写回：显示路径写回会让"打开页签"就标脏）
void NetTopologyDialog::applyParamsFromUi()
{
    if (m_loading || m_view == nullptr || m_view->CurrentIndex() < 0) return;
    const int idx = m_view->CurrentIndex();
    EsiDeviceRef now = m_view->Slaves()[size_t(idx)];
    EsiDeviceRef next = now;
    next.type = m_type->text().trimmed().toStdString();
    next.name = m_name->text().trimmed().toStdString();
    next.kind = m_kind->currentData().toString().toStdString();
    if (next.kind.empty()) next.kind = EcatKindOf(next);
    if (next.type == now.type && next.name == now.name && next.kind == now.kind) return;
    m_view->UpdateSlave(idx, next);
    // 型号变了：厂商/来源保持原样（它们是"这台设备从哪来"的追溯信息，不随改名漂移）
    m_vendor->setText(next.vendor.empty() ? tr("（未声明）") : QString::fromStdString(next.vendor));
    emit changed();
}

void NetTopologyDialog::updateStatusLine()
{
    if (m_status == nullptr) return;
    QString why;
    const bool ok = Validate(&why);
    // 悬空引用（轴 / IO 位指向链上不存在的站号）不挡应用，但必须说出来
    const auto& slaves = m_view->Slaves();
    QStringList dangling;
    for (const auto& a : m_doc.ethercat.axes)
        if (a.slave <= 0 || a.slave > int(slaves.size()))
            dangling << tr("轴 %1（站 %2）").arg(QString::fromStdString(a.name)).arg(a.slave);
    for (const auto& b : m_doc.ethercat.ioBits)
        if (b.slave <= 0 || b.slave > int(slaves.size()))
            dangling << tr("IO %1（站 %2）").arg(QString::fromStdString(b.name)).arg(b.slave);
    QString text = slaves.empty()
                       ? tr("链路为空：从右侧设备目录拖一台设备进来。")
                       : tr("链路 %1 台从站").arg(slaves.size());
    if (!ok) text += tr(" · %1").arg(why);
    if (!dangling.isEmpty())
        text += tr(" · 引用不在链路上：%1").arg(dangling.mid(0, 4).join(QStringLiteral("、")) +
                                               (dangling.size() > 4 ? tr(" 等") : QString()));
    m_status->setFullText(text);
    m_status->setStyleSheet((ok && dangling.isEmpty()) ? QString()
                                                       : QStringLiteral("color:#e06c6c;"));
}

//-----------------------------------------------------------------------------
// 联动：加轴 / 生成 IO 位
//-----------------------------------------------------------------------------
QString NetTopologyDialog::uniqueName(const QString& base, const QStringList& used) const
{
    if (!used.contains(base, Qt::CaseInsensitive)) return base;
    for (int i = 1;; ++i) {
        const QString cand = base + QStringLiteral("_%1").arg(i);
        if (!used.contains(cand, Qt::CaseInsensitive)) return cand;
    }
}

void NetTopologyDialog::addAxisForCurrent()
{
    const int idx = m_view->CurrentIndex();
    if (idx < 0) return;
    const EsiDeviceRef s = m_view->Slaves()[size_t(idx)];
    QStringList used;
    for (const auto& a : m_doc.ethercat.axes) used << QString::fromStdString(a.name);
    const QString base = QString::fromStdString(s.type.empty() ? "AX" : s.type)
                             .replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_]")),
                                      QStringLiteral("_"));
    AxisConfig axis;
    axis.name = uniqueName(base.startsWith(QStringLiteral("AX"), Qt::CaseInsensitive)
                               ? base
                               : QStringLiteral("AX_") + base,
                           used)
                    .toStdString();
    axis.slave = s.slave;
    axis.mode = 1;                 // 位置模式（与轴表默认一致）
    axis.home = AxisHomeParam{};
    axis.countsPerUnitNum = 1;     // 1:1：具体缩放由「EtherCAT 组态」页按机械参数改
    axis.countsPerUnitDen = 1;
    axis.unit = "pulse";
    emit addAxisRequested(axis);
    m_status->setFullText(tr("已按站 %1 添加轴 %2（在「EtherCAT 组态」页可细调）")
                              .arg(s.slave)
                              .arg(QString::fromStdString(axis.name)));
}

void NetTopologyDialog::addBitsForCurrent()
{
    const int idx = m_view->CurrentIndex();
    if (idx < 0) return;
    const EsiDeviceRef s = m_view->Slaves()[size_t(idx)];

    // 默认点数：先按型号在设备目录里找同型号（内置表/用户库都算），找不到给 0 让用户填
    int di = 0, doBits = 0, ai = 0, ao = 0;
    for (const auto& d : DeviceCatalog::Instance().Devices()) {
        if (d.type.compare(QString::fromStdString(s.type), Qt::CaseInsensitive) == 0) {
            di = d.diBits;
            doBits = d.doBits;
            ai = d.aiCh;
            ao = d.aoCh;
            break;
        }
    }
    QDialog dlg(this);
    dlg.setWindowTitle(tr("生成 IO 位（站 %1 · %2）").arg(s.slave).arg(QString::fromStdString(s.type)));
    auto* lay = new QVBoxLayout(&dlg);
    auto* note = new QLabel(
        tr("按点数生成该从站的 IO 位映射（粗配，名字可之后在「EtherCAT 组态」页改）。\n"
           "要按 PDO 精确映射（含位偏移），请用「载入 ESI 文件…」勾选条目导入。"),
        &dlg);
    note->setWordWrap(true);
    lay->addWidget(note);
    auto* form = new QFormLayout;
    auto mk = [&](const QString& label, int v) {
        auto* sp = new QSpinBox(&dlg);
        sp->setRange(0, 512);
        sp->setValue(v);
        form->addRow(label, sp);
        return sp;
    };
    QSpinBox* sDi = mk(tr("数字量输入（DI）点数"), di);
    QSpinBox* sDo = mk(tr("数字量输出（DO）点数"), doBits);
    QSpinBox* sAi = mk(tr("模拟量输入（AI）通道"), ai);
    QSpinBox* sAo = mk(tr("模拟量输出（AO）通道"), ao);
    lay->addLayout(form);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(bb);
    if (dlg.exec() != QDialog::Accepted) return;

    QStringList used;
    for (const auto& b : m_doc.ethercat.ioBits) used << QString::fromStdString(b.name);
    const QString prefix = QString::fromStdString(s.type).isEmpty()
                               ? QStringLiteral("ECAT")
                               : QString::fromStdString(s.type);
    std::vector<IoBitConfig> out;
    // DI/DO 每点 1 位（idx = 通道号 = 位偏移）；AI/AO 每通道按 16 位排（与 ESI 导入同口径）
    auto push = [&](int count, int stride, bool input, const QString& tag) {
        for (int i = 0; i < count; ++i) {
            IoBitConfig b;
            b.name = uniqueName(QStringLiteral("%1_%2%3").arg(prefix, tag).arg(i), used)
                         .toStdString();
            used.push_back(QString::fromStdString(b.name));
            b.slave = s.slave;
            b.idx = i * stride;
            b.input = input;
            out.push_back(std::move(b));
        }
    };
    push(sDi->value(), 1, true, QStringLiteral("IN"));
    push(sDo->value(), 1, false, QStringLiteral("OUT"));
    push(sAi->value(), 16, true, QStringLiteral("AI"));
    push(sAo->value(), 16, false, QStringLiteral("AO"));
    if (out.empty()) {
        QMessageBox::information(this, tr("生成 IO 位"), tr("四项点数都是 0，没有生成内容。"));
        return;
    }
    emit addBitsRequested(out);
    m_status->setFullText(tr("已为站 %1 生成 %2 个 IO 位（可在「EtherCAT 组态」页调整）")
                              .arg(s.slave)
                              .arg(out.size()));
}

//-----------------------------------------------------------------------------
// 草稿访问与校验
//-----------------------------------------------------------------------------
std::vector<EsiDeviceRef> NetTopologyDialog::Slaves() const
{
    return m_view != nullptr ? m_view->Slaves() : m_doc.ethercat.esiDevices;
}

bool NetTopologyDialog::Validate(QString* why) const
{
    const auto& slaves = m_view != nullptr ? m_view->Slaves() : m_doc.ethercat.esiDevices;
    for (size_t i = 0; i < slaves.size(); ++i) {
        if (slaves[i].type.empty()) {
            if (why != nullptr) *why = tr("第 %1 台从站的型号为空").arg(i + 1);
            return false;
        }
        if (slaves[i].slave != int(i) + 1) {
            if (why != nullptr)
                *why = tr("第 %1 台从站的站号是 %2，与链路位置不一致 —— 点「重编站号」修正")
                           .arg(i + 1)
                           .arg(slaves[i].slave);
            return false;
        }
    }
    return true;
}

void NetTopologyDialog::Reload(const ProjectDoc& doc)
{
    m_doc = doc;
    if (m_view == nullptr) return;
    const int keep = m_view->CurrentIndex();
    m_view->SetModel(doc.ethercat.esiDevices, doc.ethercat.cycleUs, doc.ethercat.axes,
                     doc.ethercat.ioBits);
    if (keep >= 0 && keep < int(doc.ethercat.esiDevices.size())) m_view->SetCurrentIndex(keep);
    refreshParamPanel();
    rebuildCatalog();
}

void NetTopologyDialog::RefreshRefs(const ProjectDoc& doc)
{
    m_doc = doc;
    if (m_view == nullptr) return;
    // 只换引用：从站链路是页内草稿，可能还没应用到工程（按文档重设会把编辑抹掉）
    m_view->SetReferences(doc.ethercat.axes, doc.ethercat.ioBits);
    refreshParamPanel();
}

void NetTopologyDialog::SelectSlave(int index)
{
    if (m_view == nullptr) return;
    m_view->SetCurrentIndex(index);
    refreshParamPanel();
    m_view->setFocus();
}
