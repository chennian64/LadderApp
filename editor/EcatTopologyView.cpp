// EtherCAT 网络拓扑画布实现。配色与 FBD/SFC 画布同一套灰阶约定（换主题只需重绘）。
#include "EcatTopologyView.h"

#include <QApplication>
#include <QContextMenuEvent>
#include <QDrag>
#include <QDragEnterEvent>
#include <QDragLeaveEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QGraphicsItem>
#include <QGraphicsScene>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPainterPath>
#include <QStyleOptionGraphicsItem>
#include <QWheelEvent>

#include <algorithm>
#include <cmath>

#include "AppIcons.h"
#include "DeviceCatalog.h"   // 目录条目（拖放载荷）

namespace {

// ---- 布局：主站在左、总线横穿，从站挂在总线下方一字排开（与 CODESYS 同一观感）----
constexpr qreal kMasterX = 24.0;
constexpr qreal kMasterW = 236.0;   // 与从站盒同宽：标题"PLC 主站"不被挤成省略号
constexpr qreal kMasterH = 62.0;
constexpr qreal kMasterY = kMasterH / 2.0;          // 让主站垂直中心落在总线上（见 TrunkY）
constexpr qreal kBusY = kMasterY + kMasterH / 2.0;  // 总线 y
constexpr qreal kSlaveW = 236.0;
constexpr qreal kSlaveH = 88.0;
constexpr qreal kColGap = 34.0;
constexpr qreal kSlaveY = kBusY + 42.0;
constexpr qreal kFirstX = kMasterX + kMasterW + 64.0;

// ---- 画布/图元配色跟随主题 ----
bool CanvasDark()
{
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}
QColor CanvasBgColor() { return CanvasDark() ? QColor(0x1a, 0x1a, 0x1a) : QColor(0xf7, 0xf7, 0xf8); }
QColor CanvasGridColor() { return CanvasDark() ? QColor(0x23, 0x23, 0x23) : QColor(0xe2, 0xe3, 0xe5); }
QColor BusColor() { return CanvasDark() ? QColor(0x4a, 0x54, 0x62) : QColor(0xa9, 0xb0, 0xb8); }
QColor BoxBgColor() { return CanvasDark() ? QColor(0x22, 0x28, 0x31) : QColor(0xff, 0xff, 0xff); }
QColor BoxBorderColor() { return CanvasDark() ? QColor(0x3a, 0x44, 0x52) : QColor(0xc7, 0xcd, 0xd6); }
QColor TextColor() { return CanvasDark() ? QColor(0xec, 0xec, 0xec) : QColor(0x1f, 0x1f, 0x1f); }
QColor SubTextColor() { return CanvasDark() ? QColor(0xb8, 0xc4, 0xd0) : QColor(0x5a, 0x64, 0x70); }
QColor SelColor() { return CanvasDark() ? QColor(0x7f, 0xb0, 0xff) : QColor(0x00, 0x66, 0xbf); }
QColor WarnColor() { return QColor(0xe5, 0x53, 0x4b); }

// 类别 -> 强调色 / 图标 / 中文标签（与设备目录、工程树同一口径）
QColor KindColor(const QString& kind)
{
    if (kind == QLatin1String("coupler")) return QColor(0x39, 0xc5, 0xcf);
    if (kind == QLatin1String("di")) return QColor(0x2f, 0xb3, 0x7e);
    if (kind == QLatin1String("do")) return QColor(0xe8, 0x8b, 0x3a);
    if (kind == QLatin1String("io")) return QColor(0xb0, 0x6c, 0xd8);
    if (kind == QLatin1String("ai")) return QColor(0x4f, 0x8c, 0xff);
    if (kind == QLatin1String("ao")) return QColor(0xf0, 0xb4, 0x29);
    if (kind == QLatin1String("drive")) return QColor(0xe5, 0x53, 0x4b);
    return QColor(0x8a, 0x94, 0xa2);
}
QString KindIconKey(const QString& kind)
{
    return QStringLiteral("ec_") +
           (kind.isEmpty() ? QStringLiteral("other") : kind);
}
QString KindText(const QString& kind)
{
    // label translated via the "Lang" context (same as DeviceCatalog::KindLabel)
    return QCoreApplication::translate("Lang",
                                       ladderapp::EcatKindLabel(kind.toStdString()));
}

QPainterPath RoundedPath(const QRectF& r, qreal radius)
{
    QPainterPath path;
    path.addRoundedRect(r, radius, radius);
    return path;
}

// 小圆角标签（站号 / 轴 / IO 徽标）
void DrawChip(QPainter* p, const QRectF& r, const QString& text, const QColor& color,
              bool outlined = false)
{
    QFont f = p->font();
    f.setPointSizeF(std::max(6.0, f.pointSizeF() - 1.0));
    p->save();
    p->setFont(f);
    QColor bg = color;
    bg.setAlpha(outlined ? 26 : 46);
    p->setPen(QPen(color, outlined ? 1.0 : 0.0));
    p->setBrush(bg);
    p->drawRoundedRect(r, 4, 4);
    p->setPen(color);
    p->drawText(r, Qt::AlignCenter, text);
    p->restore();
}

// 目录条目 -> 从站记录（画布内拖动重排时也要带上内容，拖到别处同样有意义）
ladderapp::EsiDeviceRef SlaveOf(const EcCatalogDevice& d, int slave)
{
    return d.ToSlave(slave);
}

// 第 index 个槽位的几何（不判断"是否真有这一台"：空态占位框、落点计算都要它）
QRectF SlotRectAt(int index)
{
    return QRectF(kFirstX + qreal(index) * (kSlaveW + kColGap), kSlaveY, kSlaveW, kSlaveH);
}

}  // namespace

//-----------------------------------------------------------------------------
// 图元
//-----------------------------------------------------------------------------
namespace {

// 主站盒：PLC + EtherCAT 主站（周期、从站数）
class MasterItem : public QGraphicsItem
{
public:
    MasterItem(QString title, QString sub) : m_title(std::move(title)), m_sub(std::move(sub))
    {
        setAcceptedMouseButtons(Qt::NoButton);
        setZValue(1);
    }
    QRectF boundingRect() const override { return QRectF(0, 0, kMasterW, kMasterH); }
    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override
    {
        const QRectF r = boundingRect();
        const QColor accent(0x35, 0xc2, 0x87);
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0, 0, 0, CanvasDark() ? 70 : 20));
        p->drawRoundedRect(r.adjusted(0, 2, 0, 4), 9, 9);
        p->setBrush(BoxBgColor());
        p->setPen(QPen(accent, 1.6));
        p->drawRoundedRect(r, 9, 9);
        p->setClipPath(RoundedPath(r, 9));
        p->fillRect(QRectF(r.left(), r.top(), 5, r.height()), accent);
        p->setClipping(false);
        AppIcons::Get(QStringLiteral("ec_master"))
            .paint(p, QRect(int(r.left()) + 14, int(r.top()) + 12, 18, 18));
        QFont f = p->font();
        QFont tf = f;
        tf.setBold(true);
        tf.setPointSizeF(f.pointSizeF() + 0.5);
        p->setFont(tf);
        p->setPen(TextColor());
        p->drawText(QRectF(r.left() + 40, r.top() + 10, r.width() - 50, 20),
                    Qt::AlignLeft | Qt::AlignVCenter, m_title);
        p->setFont(f);
        p->setPen(SubTextColor());
        p->drawText(QRectF(r.left() + 40, r.top() + 31, r.width() - 50, 18),
                    Qt::AlignLeft | Qt::AlignVCenter, m_sub);
    }

private:
    QString m_title;
    QString m_sub;
};

// 从站盒：类别色条 + 图标 + 型号/设备名 + 站号徽标 + 引用徽标（轴 / IO 位）
class SlaveItem : public QGraphicsItem
{
public:
    SlaveItem(int index, ladderapp::EsiDeviceRef slave, QStringList axisRefs, int bitCount,
              bool selected)
        : m_index(index), m_slave(std::move(slave)), m_axisRefs(std::move(axisRefs)),
          m_bits(bitCount), m_selected(selected)
    {
        setZValue(2);
    }
    QRectF boundingRect() const override { return QRectF(0, 0, kSlaveW, kSlaveH); }
    int Index() const { return m_index; }

    void paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*) override
    {
        const QRectF r = boundingRect();
        const QString kind = QString::fromStdString(ladderapp::EcatKindOf(m_slave));
        const QColor accent = KindColor(kind);
        const bool badStation = m_slave.slave != m_index + 1;

        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0, 0, 0, CanvasDark() ? 70 : 20));
        p->drawRoundedRect(r.adjusted(0, 2, 0, 4), 9, 9);
        p->setBrush(BoxBgColor());
        p->setPen(QPen(m_selected ? SelColor() : BoxBorderColor(), m_selected ? 1.8 : 1.2));
        p->drawRoundedRect(r, 9, 9);
        p->setClipPath(RoundedPath(r, 9));
        p->fillRect(QRectF(r.left(), r.top(), 5, r.height()), accent);
        p->setClipping(false);

        AppIcons::Get(KindIconKey(kind))
            .paint(p, QRect(int(r.left()) + 14, int(r.top()) + 12, 18, 18));

        QFont f = p->font();
        QFont tf = f;
        tf.setBold(true);
        tf.setPointSizeF(f.pointSizeF() + 0.5);
        p->setFont(tf);
        p->setPen(TextColor());
        const int textW = int(r.width()) - 40 - 62;   // 右侧留给站号徽标
        p->drawText(QRectF(r.left() + 40, r.top() + 10, textW, 20),
                    Qt::AlignLeft | Qt::AlignVCenter,
                    p->fontMetrics().elidedText(
                        QString::fromStdString(m_slave.type), Qt::ElideRight, textW));
        p->setFont(f);
        p->setPen(SubTextColor());
        const QString sub = m_slave.name.empty() ? KindText(kind)
                                                 : QString::fromStdString(m_slave.name);
        p->drawText(QRectF(r.left() + 40, r.top() + 31, int(r.width()) - 52, 18),
                    Qt::AlignLeft | Qt::AlignVCenter,
                    p->fontMetrics().elidedText(sub, Qt::ElideRight, int(r.width()) - 52));

        // 站号徽标（站号 = 链路位置；不一致时红字提示"点重编站号"）
        const QString st = QObject::tr("站 %1").arg(m_slave.slave);
        const QFontMetrics fm(p->font());
        const int stW = fm.horizontalAdvance(st) + 14;
        DrawChip(p, QRectF(r.right() - stW - 10, r.top() + 10, stW, 18), st,
                 badStation ? WarnColor() : accent);

        // 底行：类别 + 引用（轴 / IO 位）
        qreal x = r.left() + 14;
        const qreal chipY = r.bottom() - 26;
        p->setFont(f);
        p->setPen(SubTextColor());
        const QString kindText = KindText(kind);
        const int kW = fm.horizontalAdvance(kindText) + 2;
        p->drawText(QRectF(x, chipY, kW, 18), Qt::AlignLeft | Qt::AlignVCenter, kindText);
        x += kW + 10;
        for (const QString& a : m_axisRefs) {
            const QString t = QObject::tr("轴 %1").arg(a);
            const int w = fm.horizontalAdvance(t) + 14;
            if (x + w > r.right() - 12) break;
            DrawChip(p, QRectF(x, chipY, w, 18), t, QColor(0x2f, 0xb3, 0x7e));
            x += w + 6;
        }
        if (m_bits > 0) {
            const QString t = QObject::tr("IO %1 位").arg(m_bits);
            const int w = fm.horizontalAdvance(t) + 14;
            if (x + w <= r.right() - 12) {
                DrawChip(p, QRectF(x, chipY, w, 18), t, QColor(0x39, 0xc5, 0xcf));
                x += w + 6;
            }
        }
        // 驱动/伺服没建轴：给出"右键可加轴"的灰提示（CODESYS 也是这么提示未映射设备）
        if (kind == QLatin1String("drive") && m_axisRefs.isEmpty() && x < r.right() - 70) {
            const QString t = QObject::tr("未建轴");
            const int w = fm.horizontalAdvance(t) + 14;
            DrawChip(p, QRectF(x, chipY, w, 18), t, SubTextColor(), /*outlined=*/true);
        }
        // 站号与位置不一致：红字（不静默改，用户点「重编站号」才动）
        if (badStation) {
            p->setPen(WarnColor());
            const QString t = QObject::tr("站号≠位置");
            p->drawText(QRectF(r.left() + 14, r.top() + 52, int(r.width()) - 28, 16),
                        Qt::AlignLeft | Qt::AlignVCenter, t);
        }
    }

private:
    int m_index;
    ladderapp::EsiDeviceRef m_slave;
    QStringList m_axisRefs;
    int m_bits = 0;
    bool m_selected = false;
};

}  // namespace

//-----------------------------------------------------------------------------
// EcatTopologyView
//-----------------------------------------------------------------------------
EcatTopologyView::EcatTopologyView(QWidget* parent) : QGraphicsView(parent)
{
    setScene(new QGraphicsScene(this));
    setRenderHint(QPainter::Antialiasing);
    setFrameShape(QFrame::NoFrame);
    // 不用 Qt 的橡皮筋拖动：这里的鼠标拖动是"把从站拖到新位置"的重排手势
    setDragMode(QGraphicsView::NoDrag);
    setAcceptDrops(true);
    viewport()->setAcceptDrops(true);
    setTransformationAnchor(QGraphicsView::AnchorUnderMouse);
    setResizeAnchor(QGraphicsView::AnchorViewCenter);
    setAlignment(Qt::AlignLeft | Qt::AlignTop);
    setCacheMode(QGraphicsView::CacheBackground);
    setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
    setFocusPolicy(Qt::StrongFocus);
}

QString EcatTopologyView::MoveMimeType()
{
    return QStringLiteral("application/x-ladderapp-ecat-move");
}

bool EcatTopologyView::event(QEvent* e)
{
    // 主题切换：底色/网格/总线都按当前主题取色，而背景位图被 CacheBackground 缓存着
    // —— 不作废的话切浅色后画布还是深色底（与 FBD/SFC 画布同一类故障）。
    // Qt 6 的 ApplicationPaletteChange 在 QWidget::event 里被 resolvePalette 消化，
    // 到 changeEvent 的是补发的 PaletteChange，两处判据都留着才不漏。
    const bool handled = QGraphicsView::event(e);
    if (e->type() == QEvent::ApplicationPaletteChange ||
        e->type() == QEvent::PaletteChange) {
        resetCachedContent();
        viewport()->update();
    }
    return handled;
}

void EcatTopologyView::SetModel(const std::vector<ladderapp::EsiDeviceRef>& slaves, int cycleUs,
                                const std::vector<ladderapp::AxisConfig>& axes,
                                const std::vector<ladderapp::IoBitConfig>& bits)
{
    m_slaves = slaves;
    m_cycleUs = cycleUs;
    m_axes = axes;
    m_bits = bits;
    m_cur = -1;
    m_dropIndex = -1;
    rebuild();
    emit selectionChanged(m_cur);
}

void EcatTopologyView::SetReferences(const std::vector<ladderapp::AxisConfig>& axes,
                                    const std::vector<ladderapp::IoBitConfig>& bits)
{
    m_axes = axes;
    m_bits = bits;
    rebuild();
}

void EcatTopologyView::SetCycleUs(int cycleUs)
{
    if (m_cycleUs == cycleUs) return;
    m_cycleUs = cycleUs;
    rebuild();
}

QStringList EcatTopologyView::AxisRefsOf(int index) const
{
    QStringList out;
    if (index < 0 || index >= int(m_slaves.size())) return out;
    const int slave = m_slaves[size_t(index)].slave;
    for (const auto& a : m_axes)
        if (a.slave == slave) out << QString::fromStdString(a.name);
    return out;
}

int EcatTopologyView::BitCountOf(int index) const
{
    if (index < 0 || index >= int(m_slaves.size())) return 0;
    const int slave = m_slaves[size_t(index)].slave;
    int n = 0;
    for (const auto& b : m_bits)
        if (b.slave == slave) ++n;
    return n;
}

QRectF EcatTopologyView::SlaveBoxRect(int index) const
{
    if (index < 0 || index >= int(m_slaves.size())) return QRectF();
    return SlotRectAt(index);
}

void EcatTopologyView::rebuild()
{
    QGraphicsScene* sc = scene();
    sc->clear();   // 图元全部重建：链路规模是几十台量级，重建比增量同步简单可靠

    auto* master = new MasterItem(tr("PLC 主站 · EtherCAT Master"),
                                  tr("周期 %1 μs · 从站 %2 台")
                                      .arg(m_cycleUs)
                                      .arg(m_slaves.size()));
    master->setPos(kMasterX, kMasterY);
    sc->addItem(master);

    for (size_t i = 0; i < m_slaves.size(); ++i) {
        auto* item = new SlaveItem(int(i), m_slaves[i], AxisRefsOf(int(i)), BitCountOf(int(i)),
                                   int(i) == m_cur);
        item->setPos(SlaveBoxRect(int(i)).topLeft());
        sc->addItem(item);
    }

    // 场景矩形：链路宽度 + 右侧留白（空链路也要够宽，否则空态提示被裁）
    const qreal contentW = kFirstX + qreal(m_slaves.size()) * (kSlaveW + kColGap) + 40.0;
    sc->setSceneRect(QRectF(0, 0, std::max(contentW, 900.0), kSlaveY + kSlaveH + 48.0));
    // 背景是**数据驱动**的（总线长度、每台的支线、空态占位都随链路变），而
    // CacheBackground 只在滚动/缩放时失效缓存 —— 不显式重置的话，加/删从站后
    // 屏幕上留的是上一次的背景：刚加第一台看不到支线、删空之后还留着残线。
    resetCachedContent();
    viewport()->update();
}

void EcatTopologyView::SetCurrentIndex(int index)
{
    if (index < -1 || index >= int(m_slaves.size())) index = -1;
    if (index == m_cur) return;
    m_cur = index;
    rebuild();
    // 设备树双击从站叶进来时链路可能滚在外面：把选中的那台带进视野（已可见则不动）
    if (m_cur >= 0) ensureVisible(SlaveBoxRect(m_cur), 20, 20);
    emit selectionChanged(m_cur);
}

int EcatTopologyView::InsertDevice(const EcCatalogDevice& dev, int index)
{
    if (index < 0 || index > int(m_slaves.size())) index = int(m_slaves.size());
    m_slaves.insert(m_slaves.begin() + index, SlaveOf(dev, index + 1));
    Renumber();   // 站号 = 位置 + 1：插在中间时后面的站号整体后移（CODESYS 的自动站号）
    m_cur = index;
    rebuild();
    emit selectionChanged(m_cur);
    emit structureChanged();
    return index;
}

bool EcatTopologyView::RemoveCurrent()
{
    if (m_cur < 0 || m_cur >= int(m_slaves.size())) return false;
    m_slaves.erase(m_slaves.begin() + m_cur);
    Renumber();
    if (m_cur >= int(m_slaves.size())) m_cur = int(m_slaves.size()) - 1;
    rebuild();
    emit selectionChanged(m_cur);
    emit structureChanged();
    return true;
}

bool EcatTopologyView::MoveCurrent(int delta)
{
    const int to = m_cur + delta;
    if (m_cur < 0 || m_cur >= int(m_slaves.size()) || to < 0 || to >= int(m_slaves.size()))
        return false;
    std::swap(m_slaves[size_t(m_cur)], m_slaves[size_t(to)]);
    m_cur = to;
    Renumber();
    rebuild();
    emit selectionChanged(m_cur);
    emit structureChanged();
    return true;
}

bool EcatTopologyView::UpdateSlave(int index, const ladderapp::EsiDeviceRef& slave)
{
    if (index < 0 || index >= int(m_slaves.size())) return false;
    ladderapp::EsiDeviceRef& cur = m_slaves[size_t(index)];
    // 只比值会被参数区改的字段：站号归本视图管（永远是位置 + 1），来源/产品码不在这改
    if (cur.type == slave.type && cur.name == slave.name && cur.kind == slave.kind)
        return false;
    cur.type = slave.type;
    cur.name = slave.name;
    cur.kind = slave.kind.empty() ? ladderapp::EcatKindOf(slave) : slave.kind;
    rebuild();
    emit structureChanged();
    return true;
}

void EcatTopologyView::Renumber()
{
    ladderapp::EtherCatConfig tmp;   // 与装载期/设备树同一份口径，不再写第二套编号逻辑
    tmp.esiDevices = m_slaves;
    ladderapp::RenumberEtherCatSlaves(tmp);
    m_slaves = std::move(tmp.esiDevices);
}

void EcatTopologyView::ZoomBy(qreal factor)
{
    const qreal next = std::clamp(m_zoom * factor, 0.4, 2.5);
    if (std::abs(next - m_zoom) < 0.001) return;
    m_zoom = next;
    setTransform(QTransform::fromScale(m_zoom, m_zoom));
    resetCachedContent();   // 背景位图按新比例重画（别让上一种缩放的网格/总线留着）
    emit zoomChanged(m_zoom);
}

void EcatTopologyView::ResetZoom()
{
    m_zoom = 1.0;
    setTransform(QTransform());
    resetCachedContent();
    emit zoomChanged(m_zoom);
}

//-----------------------------------------------------------------------------
// 绘制：背景网格 + 总线/支线，前景为落点指示线
//-----------------------------------------------------------------------------
void EcatTopologyView::drawBackground(QPainter* p, const QRectF& rect)
{
    p->fillRect(rect, CanvasBgColor());
    p->setPen(QPen(CanvasGridColor(), 1.0));
    const int step = 16;
    const int x0 = int(std::floor(rect.left() / step)) * step;
    const int y0 = int(std::floor(rect.top() / step)) * step;
    for (int x = x0; x < rect.right(); x += step)
        p->drawLine(QPointF(x, rect.top()), QPointF(x, rect.bottom()));
    for (int y = y0; y < rect.bottom(); y += step)
        p->drawLine(QPointF(rect.left(), y), QPointF(rect.right(), y));

    // 总线：主站右缘 -> 最后一台的支线处（空链路时留到占位框中心）
    const qreal busRight = m_slaves.empty()
                               ? SlotRectAt(0).center().x()
                               : SlotRectAt(int(m_slaves.size()) - 1).center().x();
    p->setPen(QPen(BusColor(), 1.8, Qt::SolidLine, Qt::RoundCap));
    p->drawLine(QPointF(kMasterX + kMasterW, kBusY), QPointF(busRight, kBusY));
    // 主站的端口节点
    p->setPen(Qt::NoPen);
    p->setBrush(QColor(0x35, 0xc2, 0x87));
    p->drawEllipse(QPointF(kMasterX + kMasterW, kBusY), 3.2, 3.2);

    // 每台从站的支线 + 两个节点（总线上一个、设备顶上一个）
    for (size_t i = 0; i < m_slaves.size(); ++i) {
        const qreal cx = SlotRectAt(int(i)).center().x();
        const QString kind = QString::fromStdString(ladderapp::EcatKindOf(m_slaves[i]));
        const QColor accent = KindColor(kind);
        p->setPen(QPen(accent, 1.6, Qt::SolidLine, Qt::RoundCap));
        p->drawLine(QPointF(cx, kBusY), QPointF(cx, kSlaveY));
        p->setPen(Qt::NoPen);
        p->setBrush(accent);
        p->drawEllipse(QPointF(cx, kBusY), 3.0, 3.0);
        p->drawEllipse(QPointF(cx, kSlaveY), 2.4, 2.4);
    }

    // 空链路：虚线占位 + 一句话（第一次进来就知道该往哪儿拖）
    if (m_slaves.empty()) {
        const QRectF slot = SlotRectAt(0);
        p->setPen(QPen(BusColor(), 1.2, Qt::DashLine));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(slot, 9, 9);
        p->setPen(SubTextColor());
        p->drawText(slot, Qt::AlignCenter,
                    tr("从右侧「设备目录」拖一台设备到这里\n（或选中设备后点「添加设备」）"));
    }
}

void EcatTopologyView::drawForeground(QPainter* p, const QRectF& rect)
{
    QGraphicsView::drawForeground(p, rect);
    if (m_dropIndex < 0) return;
    // 落点指示线：插在哪两台之间（画在总线上方，一眼能看出位置）
    const qreal x = SlotRectAt(m_dropIndex).left() - kColGap / 2;
    p->setPen(QPen(SelColor(), 2.0));
    p->drawLine(QPointF(x, kBusY - 16), QPointF(x, kSlaveY + kSlaveH + 8));
    QPolygonF arrow;
    arrow << QPointF(x, kBusY - 22) << QPointF(x - 5, kBusY - 32) << QPointF(x + 5, kBusY - 32);
    p->setBrush(SelColor());
    p->setPen(Qt::NoPen);
    p->drawPolygon(arrow);
}

//-----------------------------------------------------------------------------
// 拖放：设备目录 -> 落点插入；画布内拖动 -> 重排
//-----------------------------------------------------------------------------
int EcatTopologyView::DropIndexAt(const QPointF& scenePos) const
{
    const int n = int(m_slaves.size());
    for (int i = 0; i < n; ++i) {
        if (scenePos.x() < SlotRectAt(i).center().x()) return i;   // 落在第 i 台左半边 = 插它前面
    }
    return n;
}

void EcatTopologyView::dragEnterEvent(QDragEnterEvent* e)
{
    const QMimeData* m = e->mimeData();
    if (m->hasFormat(DeviceCatalog::MimeType()) || m->hasFormat(MoveMimeType())) {
        m_dropIndex = DropIndexAt(mapToScene(e->position().toPoint()));
        e->acceptProposedAction();
        viewport()->update();
        return;
    }
    e->ignore();
}

void EcatTopologyView::dragMoveEvent(QDragMoveEvent* e)
{
    const QMimeData* m = e->mimeData();
    if (!m->hasFormat(DeviceCatalog::MimeType()) && !m->hasFormat(MoveMimeType())) {
        e->ignore();
        return;
    }
    m_dropIndex = DropIndexAt(mapToScene(e->position().toPoint()));
    e->acceptProposedAction();
    viewport()->update();
}

void EcatTopologyView::dragLeaveEvent(QDragLeaveEvent* e)
{
    m_dropIndex = -1;
    viewport()->update();
    QGraphicsView::dragLeaveEvent(e);
}

void EcatTopologyView::dropEvent(QDropEvent* e)
{
    const QMimeData* m = e->mimeData();
    const int drop = DropIndexAt(mapToScene(e->position().toPoint()));
    m_dropIndex = -1;

    if (m->hasFormat(MoveMimeType())) {
        // 画布内重排：插到落点（落点在自身左侧时下标要减 1，否则"移到原处"会变成后移一格）
        const int from = m->data(MoveMimeType()).toInt();
        if (from >= 0 && from < int(m_slaves.size())) {
            ladderapp::EsiDeviceRef moved = m_slaves[size_t(from)];
            m_slaves.erase(m_slaves.begin() + from);
            int to = drop > from ? drop - 1 : drop;
            to = std::clamp(to, 0, int(m_slaves.size()));
            m_slaves.insert(m_slaves.begin() + to, std::move(moved));
            Renumber();
            m_cur = to;
            rebuild();
            emit selectionChanged(m_cur);
            emit structureChanged();
        }
        e->acceptProposedAction();
        return;
    }

    EcCatalogDevice dev;
    if (DeviceCatalog::FromMime(m, &dev)) {
        InsertDevice(dev, drop);
        e->acceptProposedAction();
        return;
    }
    e->ignore();
}

//-----------------------------------------------------------------------------
// 鼠标 / 键盘 / 右键
//-----------------------------------------------------------------------------
void EcatTopologyView::mousePressEvent(QMouseEvent* e)
{
    if (e->button() == Qt::LeftButton) {
        auto* si = dynamic_cast<SlaveItem*>(itemAt(e->position().toPoint()));
        m_pressIdx = si != nullptr ? si->Index() : -1;
        m_pressPos = e->position().toPoint();
        SetCurrentIndex(m_pressIdx);   // 点空白 = 取消选中（m_pressIdx = -1）
    }
    QGraphicsView::mousePressEvent(e);
}

void EcatTopologyView::mouseMoveEvent(QMouseEvent* e)
{
    if (m_pressIdx >= 0 && (e->buttons() & Qt::LeftButton) &&
        (e->position().toPoint() - m_pressPos).manhattanLength() >=
            QApplication::startDragDistance()) {
        const int idx = m_pressIdx;
        m_pressIdx = -1;
        StartInternalDrag(idx, m_pressPos);
        return;
    }
    QGraphicsView::mouseMoveEvent(e);
}

void EcatTopologyView::mouseReleaseEvent(QMouseEvent* e)
{
    m_pressIdx = -1;
    QGraphicsView::mouseReleaseEvent(e);
}

void EcatTopologyView::StartInternalDrag(int index, const QPoint& viewportPos)
{
    if (index < 0 || index >= int(m_slaves.size())) return;
    // 载荷带两个格式：设备内容（拖到别处也认）+ 画布内重排的源下标
    EcCatalogDevice dev;
    {
        const ladderapp::EsiDeviceRef& s = m_slaves[size_t(index)];
        dev.type = QString::fromStdString(s.type);
        dev.name = QString::fromStdString(s.name);
        dev.vendor = QString::fromStdString(s.vendor);
        dev.kind = QString::fromStdString(ladderapp::EcatKindOf(s));
        dev.productCode = s.productCode;
        dev.revision = QString::fromStdString(s.revisionNo);
        dev.file = QString::fromStdString(s.file);
        dev.drive = dev.kind == QLatin1String("drive");
    }
    QMimeData* mime = DeviceCatalog::MakeMime(dev);
    mime->setData(MoveMimeType(), QByteArray::number(index));

    auto* drag = new QDrag(this);
    drag->setMimeData(mime);
    drag->setPixmap(AppIcons::Get(KindIconKey(dev.kind)).pixmap(28, 28));
    drag->setHotSpot(QPoint(14, 14));
    drag->exec(Qt::MoveAction);
    viewport()->update();
}

void EcatTopologyView::mouseDoubleClickEvent(QMouseEvent* e)
{
    if (auto* si = dynamic_cast<SlaveItem*>(itemAt(e->position().toPoint()))) {
        SetCurrentIndex(si->Index());
        emit paramsRequested(si->Index());
        return;
    }
    QGraphicsView::mouseDoubleClickEvent(e);
}

void EcatTopologyView::contextMenuEvent(QContextMenuEvent* e)
{
    auto* si = dynamic_cast<SlaveItem*>(itemAt(e->pos()));
    QMenu menu(this);
    if (si != nullptr) {
        const int idx = si->Index();
        SetCurrentIndex(idx);
        QAction* aParams = menu.addAction(tr("从站参数…"));
        menu.addSeparator();
        QAction* aAxis = menu.addAction(tr("添加为轴（伺服/驱动）"));
        QAction* aBits = menu.addAction(tr("按型号生成 IO 位…"));
        menu.addSeparator();
        QAction* aLeft = menu.addAction(tr("左移"));
        aLeft->setEnabled(idx > 0);
        QAction* aRight = menu.addAction(tr("右移"));
        aRight->setEnabled(idx < int(m_slaves.size()) - 1);
        QAction* aDel = menu.addAction(tr("删除从站"));
        QAction* hit = menu.exec(e->globalPos());
        if (hit == aParams) emit paramsRequested(idx);
        else if (hit == aAxis) emit axisRequested(idx);
        else if (hit == aBits) emit bitsRequested(idx);
        else if (hit == aLeft) MoveCurrent(-1);
        else if (hit == aRight) MoveCurrent(1);
        else if (hit == aDel) RemoveCurrent();
        return;
    }
    // 空白处：这里没有"添加设备"的直接入口（目录在页面右侧），给一句指路就好
    QAction* aHint = menu.addAction(tr("从右侧「设备目录」拖一台设备进来"));
    aHint->setEnabled(false);
    menu.addSeparator();
    QAction* aFirst = menu.addAction(tr("选中第 1 台从站"));
    aFirst->setEnabled(!m_slaves.empty());
    if (menu.exec(e->globalPos()) == aFirst) SetCurrentIndex(0);
}

void EcatTopologyView::keyPressEvent(QKeyEvent* e)
{
    if (e->key() == Qt::Key_Delete && m_cur >= 0) {
        RemoveCurrent();
        return;
    }
    if (e->key() == Qt::Key_Left && (e->modifiers() & Qt::AltModifier)) {
        MoveCurrent(-1);
        return;
    }
    if (e->key() == Qt::Key_Right && (e->modifiers() & Qt::AltModifier)) {
        MoveCurrent(1);
        return;
    }
    QGraphicsView::keyPressEvent(e);
}

void EcatTopologyView::wheelEvent(QWheelEvent* e)
{
    if (e->modifiers() & Qt::ControlModifier) {
        ZoomBy(e->angleDelta().y() > 0 ? 1.25 : 1.0 / 1.25);
        e->accept();
        return;
    }
    QGraphicsView::wheelEvent(e);
}
