// FBD 图形编辑器实现。绘图配色与全局暗色主题一致；连线为三次贝塞尔。
#include "FbdEditor.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QMenu>
#include <QPainterPathStroker>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QRegularExpression>
#include <QToolButton>
#include <QVBoxLayout>
#include <cmath>

#include "ladderapp/iec/FbdModel.hpp"

namespace {

// 块类目颜色
QColor BlockColor(const QString& type)
{
    static const char* boolOps[] = {"AND", "OR", "XOR", "NOT"};
    static const char* arith[] = {"ADD", "SUB", "MUL", "DIV", "MOD", "MOVE"};
    static const char* cmp[] = {"EQ", "NE", "GT", "LT", "GE", "LE"};
    for (const char* t : boolOps)
        if (type == t) return QColor(0x4f, 0x8c, 0xff);
    for (const char* t : arith)
        if (type == t) return QColor(0x2f, 0xb3, 0x7e);
    for (const char* t : cmp)
        if (type == t) return QColor(0xe8, 0x8b, 0x3a);
    return QColor(0xb0, 0x6c, 0xd8);  // 定时器/计数器/边沿
}

// ---- 画布/节点配色跟随主题（与 dark.qss/light.qss 同一套灰阶）----
// paint 在每次重绘时取色：调色板切换广播触发的全量重绘即可换装，
// 不必逐图元缓存颜色。类目强调色（BlockColor）深浅主题共用。
bool CanvasDark()
{
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}
QColor CanvasBgColor()    { return CanvasDark() ? QColor(0x1a, 0x1a, 0x1a) : QColor(0xf7, 0xf7, 0xf8); }
QColor CanvasGridColor()  { return CanvasDark() ? QColor(0x23, 0x23, 0x23) : QColor(0xe2, 0xe3, 0xe5); }
QColor NodeBodyColor()    { return CanvasDark() ? QColor(0x24, 0x26, 0x2c) : QColor(0xff, 0xff, 0xff); }
QColor NodePinNameColor() { return CanvasDark() ? QColor(0x9a, 0xa6, 0xb4) : QColor(0x5a, 0x64, 0x70); }
QColor NodeLabelColor()   { return CanvasDark() ? QColor(0x77, 0x84, 0x92) : QColor(0x8a, 0x8f, 0x96); }
QColor NodeVarBodyColor() { return CanvasDark() ? QColor(0x20, 0x28, 0x38) : QColor(0xe9, 0xf1, 0xfb); }
QColor NodeSelColor()     { return CanvasDark() ? QColor(0xff, 0xff, 0xff) : QColor(0x00, 0x66, 0xbf); }
QColor NodeTextColor()    { return CanvasDark() ? QColor(0xec, 0xec, 0xec) : QColor(0x1f, 0x1f, 0x1f); }
QColor DragLineColor()    { return CanvasDark() ? QColor(0xff, 0xd5, 0x7a) : QColor(0xd1, 0x86, 0x00); }

constexpr qreal kRowH = 22.0;
constexpr qreal kHeaderH = 22.0;
constexpr qreal kPinR = 4.0;

const QRegularExpression kIdent(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));

} // namespace

// ============================ FbdBaseItem ============================

FbdBaseItem::FbdBaseItem(FbdScene* scene, const QString& id)
    : m_scene(scene), m_id(id)
{
    setFlags(ItemIsMovable | ItemIsSelectable | ItemIsFocusable);
    setFlag(ItemSendsGeometryChanges);
    // 离屏位图缓存（多缓冲）：块的边框/引脚名/文本度量只画一次，滚动、拖动、
    // 其它图元重绘都直接搬位图。DeviceCoordinateCache 在"只平移"时不失效。
    setCacheMode(DeviceCoordinateCache);
}

int FbdBaseItem::HitPin(const QPointF& scenePos, bool* output) const
{
    const QPointF local = mapFromScene(scenePos);
    for (int out = 0; out < 2; ++out) {
        const int n = PinCount(out == 1);
        for (int i = 0; i < n; ++i) {
            const QPointF p = PinPos(out == 1, i);
            if (QLineF(p, local).length() <= 9.0) {
                if (output) *output = out == 1;
                return i;
            }
        }
    }
    return -1;
}

QVariant FbdBaseItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionHasChanged && m_scene != nullptr) {
        m_scene->RebuildEdges();
        emit m_scene->graphChanged();
    }
    return QGraphicsObject::itemChange(change, value);
}

// ============================ FbdBlockItem ============================

FbdBlockItem::FbdBlockItem(FbdScene* scene, const FbdNode& n)
    : FbdBaseItem(scene, QString::fromStdString(n.id))
{
    m_type = QString::fromStdString(n.blockType);
    m_label = QString::fromStdString(n.label);
    const FbdBlockInfo* b = FbdFindBlock(n.blockType);
    m_in = b ? b->inputs : 2;
    m_out = b ? b->outputs : 1;
    m_w = qMax<qreal>(110, 46 + QFontMetricsF(QGuiApplication::font())
                                  .horizontalAdvance(m_type) * 1.4);
    setPos(n.x, n.y);
    setToolTip(m_type + (m_label.isEmpty() ? QString() : QStringLiteral(" — ") + m_label));
}

void FbdBlockItem::setLabel(const QString& l)
{
    m_label = l;
    setToolTip(m_type + (m_label.isEmpty() ? QString() : QStringLiteral(" — ") + m_label));
    update();
}

QRectF FbdBlockItem::boundingRect() const
{
    const int rows = qMax(m_in, m_out);
    return QRectF(0, 0, m_w, kHeaderH + rows * kRowH + 4);
}

void FbdBlockItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    const QColor accent = BlockColor(m_type);

    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(isSelected() ? NodeSelColor() : accent, isSelected() ? 2 : 1));
    p->setBrush(NodeBodyColor());
    p->drawRoundedRect(r, 6, 6);

    // 标题带
    p->setPen(Qt::NoPen);
    p->setBrush(accent.darker(160));
    p->drawRoundedRect(QRectF(r.left(), r.top(), r.width(), kHeaderH), 6, 6);
    p->setClipRect(QRectF(r.left(), r.top(), r.width(), kHeaderH));
    p->drawRect(QRectF(r.left(), r.top() + kHeaderH - 6, r.width(), 6));
    p->setClipping(false);

    p->setPen(QColor(0xec, 0xec, 0xec));
    p->drawText(QRectF(r.left(), r.top(), r.width(), kHeaderH), Qt::AlignCenter, m_type);

    // 引脚与引脚名
    const auto inNames = FbdInputPins(m_type.toStdString());
    const auto outNames = FbdOutputPins(m_type.toStdString());
    p->setPen(NodePinNameColor());
    for (int i = 0; i < m_in; ++i) {
        const QPointF c = PinPos(false, i);
        p->setBrush(QColor(0x4f, 0x8c, 0xff));
        p->setPen(Qt::NoPen);
        p->drawEllipse(c, kPinR, kPinR);
        p->setPen(NodePinNameColor());
        const QString nm = i < int(inNames.size())
                               ? QString::fromStdString(inNames[i])
                               : QString::number(i);
        p->drawText(QRectF(c.x() + 8, r.top() + kHeaderH + i * kRowH, 60, kRowH),
                    Qt::AlignVCenter, nm);
    }
    for (int i = 0; i < m_out; ++i) {
        const QPointF c = PinPos(true, i);
        p->setBrush(QColor(0x2f, 0xb3, 0x7e));
        p->setPen(Qt::NoPen);
        p->drawEllipse(c, kPinR, kPinR);
        p->setPen(NodePinNameColor());
        const QString nm = i < int(outNames.size())
                               ? QString::fromStdString(outNames[i])
                               : QString::number(i);
        p->drawText(QRectF(c.x() - 68, r.top() + kHeaderH + i * kRowH, 60, kRowH),
                    Qt::AlignVCenter | Qt::AlignRight, nm);
    }
    // 实例名
    if (!m_label.isEmpty()) {
        p->setPen(NodeLabelColor());
        p->drawText(QRectF(r.left() + 4, r.bottom() - 18, r.width() - 8, 14),
                    Qt::AlignLeft, m_label);
    }
}

QPointF FbdBlockItem::PinPos(bool output, int idx) const
{
    const QRectF r = boundingRect();
    const qreal y = r.top() + kHeaderH + idx * kRowH + kRowH / 2;
    return output ? QPointF(r.right(), y) : QPointF(r.left(), y);
}

int FbdBlockItem::PinCount(bool output) const { return output ? m_out : m_in; }

bool FbdBlockItem::EditProperties(QWidget* parent)
{
    const FbdBlockInfo* b = FbdFindBlock(m_type.toStdString());
    const bool hasState = b && (m_type == "TON" || m_type == "TOF" ||
                                m_type == "CTU" || m_type == "CTD" ||
                                m_type == "R_TRIG" || m_type == "F_TRIG");
    if (!hasState) {
        QMessageBox::information(parent, m_type,
                                 tr("块类型：%1\n输入 %2 个 / 输出 %3 个\n"
                                    "该类型块无实例状态，无需属性。")
                                     .arg(m_type)
                                     .arg(m_in)
                                     .arg(m_out));
        return false;
    }
    bool ok = false;
    const QString s = QInputDialog::getText(
        parent, tr("实例名"), tr("%1 实例名（用于内部状态变量命名）").arg(m_type),
        QLineEdit::Normal, m_label, &ok);
    if (!ok) return false;
    const QString t = s.trimmed();
    if (!kIdent.match(t).hasMatch()) {
        QMessageBox::warning(parent, tr("实例名"), tr("实例名必须是合法标识符。"));
        return false;
    }
    if (t != m_label) {
        m_scene->RenameInstance(this, t);  // 场景负责唯一性与模型同步
        return true;
    }
    return false;
}

// ============================ Var / Const / Out ============================

void FbdVarItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(isSelected() ? NodeSelColor() : QColor(0x4f, 0x8c, 0xff), 1));
    p->setBrush(NodeVarBodyColor());
    p->drawRoundedRect(r, 6, 6);
    p->setPen(NodeTextColor());
    p->drawText(r.adjusted(8, 0, -14, 0), Qt::AlignVCenter, m_name);
    // 未声明变量：名字底下红色波浪线（画在文字之上，避免被节点描边压住）
    if (m_undeclared) {
        p->save();
        p->setPen(QPen(UndeclaredColor(), 1.4));
        const QRectF tr = r.adjusted(8, 0, -14, 0);
        const qreal tx = tr.left();
        const qreal tw = p->fontMetrics().horizontalAdvance(m_name);
        const qreal ty = tr.center().y() + p->fontMetrics().height() * 0.32;
        QPainterPath path;
        for (int px = 0; px <= int(tw); ++px) {
            const qreal py = ty + qSin(qreal(px) * 2.0 * M_PI / 4.0);
            if (px == 0) path.moveTo(tx, py);
            else path.lineTo(tx + px, py);
        }
        p->drawPath(path);
        p->restore();
    }
    p->setBrush(QColor(0x2f, 0xb3, 0x7e));
    p->setPen(Qt::NoPen);
    const QPointF c = PinPos(true, 0);
    p->drawEllipse(c, kPinR, kPinR);
}

QPointF FbdVarItem::PinPos(bool output, int) const
{
    return output ? QPointF(boundingRect().right(), boundingRect().center().y())
                  : QPointF();
}

bool FbdVarItem::EditProperties(QWidget* parent)
{
    bool ok = false;
    const QString s = QInputDialog::getText(parent, tr("变量"), tr("变量名："),
                                            QLineEdit::Normal, m_name, &ok);
    if (!ok) return false;
    const QString t = s.trimmed();
    if (!kIdent.match(t).hasMatch()) {
        QMessageBox::warning(parent, tr("变量"), tr("变量名必须是合法标识符。"));
        return false;
    }
    m_name = t;
    update();
    return true;
}

void FbdConstItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(isSelected() ? NodeSelColor() : QColor(0x8a, 0x8a, 0x8a), 1));
    p->setBrush(CanvasDark() ? QColor(0x26, 0x26, 0x26) : QColor(0xf6, 0xf4, 0xec));
    p->drawRoundedRect(r, 6, 6);
    p->setPen(CanvasDark() ? QColor(0xb5, 0xce, 0xa8) : QColor(0x1a, 0x7f, 0x37));
    p->drawText(r.adjusted(6, 0, -14, 0), Qt::AlignVCenter, QString::number(m_value));
    p->setBrush(QColor(0x2f, 0xb3, 0x7e));
    p->setPen(Qt::NoPen);
    const QPointF c = PinPos(true, 0);
    p->drawEllipse(c, kPinR, kPinR);
}

QPointF FbdConstItem::PinPos(bool output, int) const
{
    return output ? QPointF(boundingRect().right(), boundingRect().center().y())
                  : QPointF();
}

bool FbdConstItem::EditProperties(QWidget* parent)
{
    bool ok = false;
    const int v = QInputDialog::getInt(parent, tr("常量"), tr("常量值："),
                                       int(m_value), -2147483647, 2147483647,
                                       1, &ok);
    if (!ok) return false;
    m_value = v;
    update();
    return true;
}

void FbdOutItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(isSelected() ? NodeSelColor() : QColor(0xe8, 0x8b, 0x3a), 1));
    p->setBrush(CanvasDark() ? QColor(0x2e, 0x26, 0x1e) : QColor(0xfa, 0xf3, 0xe4));
    p->drawRoundedRect(r, 6, 6);
    p->setPen(NodeTextColor());
    p->drawText(r.adjusted(14, 0, -8, 0), Qt::AlignVCenter, m_name);
    if (m_undeclared) {
        p->save();
        p->setPen(QPen(UndeclaredColor(), 1.4));
        const QRectF tr = r.adjusted(14, 0, -8, 0);
        const qreal tx = tr.left();
        const qreal tw = p->fontMetrics().horizontalAdvance(m_name);
        const qreal ty = tr.center().y() + p->fontMetrics().height() * 0.32;
        QPainterPath path;
        for (int px = 0; px <= int(tw); ++px) {
            const qreal py = ty + qSin(qreal(px) * 2.0 * M_PI / 4.0);
            if (px == 0) path.moveTo(tx, py);
            else path.lineTo(tx + px, py);
        }
        p->drawPath(path);
        p->restore();
    }
    p->setBrush(QColor(0x4f, 0x8c, 0xff));
    p->setPen(Qt::NoPen);
    const QPointF c = PinPos(false, 0);
    p->drawEllipse(c, kPinR, kPinR);
}

QPointF FbdOutItem::PinPos(bool output, int) const
{
    return !output ? QPointF(boundingRect().left(), boundingRect().center().y())
                   : QPointF();
}

bool FbdOutItem::EditProperties(QWidget* parent)
{
    bool ok = false;
    const QString s = QInputDialog::getText(parent, tr("输出"), tr("目标变量名："),
                                            QLineEdit::Normal, m_name, &ok);
    if (!ok) return false;
    const QString t = s.trimmed();
    if (!kIdent.match(t).hasMatch()) {
        QMessageBox::warning(parent, tr("输出"), tr("变量名必须是合法标识符。"));
        return false;
    }
    m_name = t;
    update();
    return true;
}

// ============================ FbdEdgeItem ============================

void FbdEdgeItem::UpdatePath(FbdScene* scene)
{
    FbdBaseItem* from = scene->itemById(QString::fromStdString(m_edge.from));
    FbdBaseItem* to = scene->itemById(QString::fromStdString(m_edge.to));
    if (from == nullptr || to == nullptr) {
        setPath(QPainterPath());
        return;
    }
    const QPointF p1 = from->mapToScene(from->PinPos(true, m_edge.fromPin));
    const QPointF p2 = to->mapToScene(to->PinPos(false, m_edge.toPin));
    QPainterPath path(p1);
    const qreal dx = qMax<qreal>(40, qAbs(p2.x() - p1.x()) / 2);
    path.cubicTo(p1 + QPointF(dx, 0), p2 - QPointF(dx, 0), p2);
    setPath(path);
}

// ============================ FbdScene ============================

FbdScene::FbdScene(QObject* parent) : QGraphicsScene(parent)
{
    setSceneRect(-2000, -2000, 4000, 4000);
    setBackgroundBrush(CanvasBgColor());
}

void FbdScene::drawBackground(QPainter* p, const QRectF& rect)
{
    QGraphicsScene::drawBackground(p, rect);
    // 网格：预生成一格瓦片后纹理平铺（原按视口逐条画线，滚出背景缓存区时
    // 每次都要画上百条线）。瓦片随主题重建，见 InvalidateItemCaches()。
    constexpr int step = 24;
    const qreal dpr = GridDpr();
    if (m_gridTile.isNull() || !qFuzzyCompare(m_gridTileDpr, dpr)) {
        m_gridTile = QImage(QSize(step, step) * dpr, QImage::Format_ARGB32_Premultiplied);
        m_gridTile.setDevicePixelRatio(dpr);
        m_gridTile.fill(Qt::transparent);
        QPainter tp(&m_gridTile);
        tp.setRenderHint(QPainter::Antialiasing, false);
        tp.setPen(QPen(CanvasGridColor(), 1));
        // 落笔收在瓦片内（0.5 起）：半分格线被裁掉会让平铺后的网格线缺一半
        tp.drawLine(QPointF(0.5, 0), QPointF(0.5, step));
        tp.drawLine(QPointF(0, 0.5), QPointF(step, 0.5));
        m_gridTileDpr = dpr;
    }
    p->setPen(Qt::NoPen);
    p->fillRect(rect, QBrush(m_gridTile));
}

qreal FbdScene::GridDpr() const
{
    const auto vs = views();
    if (!vs.isEmpty())
        return qMax<qreal>(vs.first()->devicePixelRatioF(), 1.0);
    return 1.0;
}

// 主题/缩放变化时把背景瓦片与所有图元的离屏缓存作废（下次绘制重建）
void FbdScene::InvalidateItemCaches()
{
    m_gridTile = QImage();
    for (QGraphicsItem* it : items()) {
        const QGraphicsItem::CacheMode m = it->cacheMode();
        if (m == QGraphicsItem::NoCache) continue;
        it->setCacheMode(QGraphicsItem::NoCache);
        it->setCacheMode(m);   // 置回原模式会强制丢弃旧缓存
    }
    update();
}

// 未声明变量标注：按名单给 var/out 图元打标。图元名在双击改名后可能刚变，
// 所以每次都按当前名字重算一遍（而不是记"哪个图元被打过标"）——图元数量是
// 几十级别，重算比维护反向索引更不容易出错。
void FbdScene::setUndeclaredNames(const QSet<QString>& lowerNames)
{
    m_undeclared = lowerNames;
    for (QGraphicsItem* it : items()) {
        // QGraphicsItem 不是 QObject，qobject_cast 用不了；四类节点共用基类
        // Type（见 FbdBaseItem 注释），qgraphicsitem_cast 分不出 var/out，
        // 所以这里走 RTTI
        if (auto* v = dynamic_cast<FbdVarItem*>(it)) {
            v->setUndeclared(m_undeclared.contains(v->name().toLower()));
        } else if (auto* o = dynamic_cast<FbdOutItem*>(it)) {
            o->setUndeclared(m_undeclared.contains(o->name().toLower()));
        }
    }
}

// 右键连线：直接给"删除连线"（点中后按 Del 是另一种入口；两者都走同一条清理路径）
void FbdScene::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    const QPointF sp = event->scenePos();
    for (FbdEdgeItem* ei : m_edges) {
        if (!ei->shape().contains(ei->mapFromScene(sp)))
            continue;
        QMenu menu;
        QAction* del = menu.addAction(tr("断开连线（删除）"));
        QAction* chosen = menu.exec(event->screenPos());
        if (chosen == del) {
            removeItem(ei);
            m_edges.removeOne(ei);
            delete ei;
            emitChanged();
        }
        event->accept();
        return;
    }
    QGraphicsScene::contextMenuEvent(event);
}

FbdBaseItem* FbdScene::itemById(const QString& id) const
{
    for (FbdBaseItem* it : m_items)
        if (it->id() == id) return it;
    return nullptr;
}

void FbdScene::LoadGraph(const FbdGraph& g)
{
    // clear() 会删掉所有图元：先把拖拽状态清干净，否则预览线/被拖连线的指针悬空
    m_dragItem = nullptr;
    m_dragPin = -1;
    m_dragLine = nullptr;
    m_dragEdge = nullptr;
    clear();
    m_items.clear();
    m_edges.clear();

    for (const auto& n : g.nodes) {
        FbdBaseItem* it = nullptr;
        if (n.kind == "block") it = new FbdBlockItem(this, n);
        else if (n.kind == "var") it = new FbdVarItem(this, n);
        else if (n.kind == "const") it = new FbdConstItem(this, n);
        else if (n.kind == "out") it = new FbdOutItem(this, n);
        if (it == nullptr) continue;
        m_items.append(it);
        addItem(it);
    }
    for (const auto& e : g.edges)
        addEdgeItem(e);
    updateEdgePaths();
}

FbdGraph FbdScene::Graph() const
{
    FbdGraph g;
    for (FbdBaseItem* it : m_items) {
        FbdNode n;
        n.id = it->id().toStdString();
        n.kind = it->kind().toStdString();
        n.x = it->pos().x();
        n.y = it->pos().y();
        if (auto* b = qobject_cast<FbdBlockItem*>(it)) {
            n.blockType = b->blockType().toStdString();
            n.label = b->label().toStdString();
        } else if (auto* v = qobject_cast<FbdVarItem*>(it)) {
            n.label = v->name().toStdString();
        } else if (auto* c = qobject_cast<FbdConstItem*>(it)) {
            n.value = c->value();
        } else if (auto* o = qobject_cast<FbdOutItem*>(it)) {
            n.label = o->name().toStdString();
        }
        g.nodes.push_back(std::move(n));
    }
    for (FbdEdgeItem* ei : m_edges)
        g.edges.push_back(ei->edge());
    return g;
}

void FbdScene::addEdgeItem(const FbdEdge& e)
{
    auto* ei = new FbdEdgeItem(e);
    ei->setZValue(-1);
    ei->setPen(QPen(QColor(0x5a, 0xa4, 0xe6), 1.6));
    ei->setFlag(QGraphicsItem::ItemIsSelectable, true);   // 点中后可 Del 断开
    addItem(ei);
    m_edges.append(ei);
}

// 命中区按 9px 宽的描边路径算：1.6px 的细线几乎点不中
QPainterPath FbdEdgeItem::shape() const
{
    QPainterPathStroker st;
    st.setWidth(9.0);
    return st.createStroke(path());
}

// 选中高亮画的是粗线，包围盒要留余量（必须稳定，故用常量外扩）
QRectF FbdEdgeItem::boundingRect() const
{
    return QGraphicsPathItem::boundingRect().adjusted(-4, -4, 4, 4);
}

void FbdEdgeItem::paint(QPainter* p, const QStyleOptionGraphicsItem* opt, QWidget* w)
{
    if (!isSelected()) {
        QGraphicsPathItem::paint(p, opt, w);
        return;
    }
    // 选中：橙色粗线 + 白色内芯，明确"这条线被选中了，按 Del 断开"
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(QPen(QColor(0xff, 0x9b, 0x2c), 4.0, Qt::SolidLine, Qt::RoundCap));
    p->drawPath(path());
    p->setPen(QPen(QColor(0xff, 0xff, 0xff), 1.6, Qt::SolidLine, Qt::RoundCap));
    p->drawPath(path());
}

void FbdEdgeItem::SetTarget(const QString& to, int toPin)
{
    m_edge.to = to.toStdString();
    m_edge.toPin = toPin;
}

void FbdScene::updateEdgePaths()
{
    for (FbdEdgeItem* ei : m_edges)
        ei->UpdatePath(this);
}

void FbdScene::RenameInstance(FbdBlockItem* item, const QString& label)
{
    // 状态块实例名唯一：重复则忽略（属性对话框会重新打开）
    for (FbdBaseItem* it : m_items) {
        if (it == item) continue;
        if (auto* b = qobject_cast<FbdBlockItem*>(it))
            if (b->label() == label) return;
    }
    item->setLabel(label);
    emitChanged();
}

void FbdScene::InsertAt(const QPointF& scenePos, const QString& what)
{
    FbdNode n;
    n.x = scenePos.x();
    n.y = scenePos.y();
    // 生成唯一 id：n<k>
    long long maxN = 0;
    for (FbdBaseItem* it : m_items) {
        const QString idn = it->id().mid(1);
        bool ok = false;
        const long long v = idn.toLongLong(&ok);
        if (ok) maxN = qMax(maxN, v);
    }
    n.id = ("n" + std::to_string(maxN + 1));
    if (what == QStringLiteral("var")) {
        n.kind = "var";
        n.label = "VAR" + std::to_string(maxN + 1);
    } else if (what == QStringLiteral("const")) {
        n.kind = "const";
        n.value = 1;
    } else if (what == QStringLiteral("out")) {
        n.kind = "out";
        n.label = "OUT" + std::to_string(maxN + 1);
    } else {
        n.kind = "block";
        n.blockType = what.toStdString();
        if (FbdFindBlock(what.toStdString()) == nullptr) return;
    }

    FbdBaseItem* it = nullptr;
    if (n.kind == "block") it = new FbdBlockItem(this, n);
    else if (n.kind == "var") it = new FbdVarItem(this, n);
    else if (n.kind == "const") it = new FbdConstItem(this, n);
    else if (n.kind == "out") it = new FbdOutItem(this, n);
    if (it == nullptr) return;
    m_items.append(it);
    addItem(it);
    it->setSelected(true);
    emitChanged();
}

void FbdScene::DeleteSelected()
{
    bool changed = false;
    // 选中边
    for (FbdEdgeItem* ei : m_edges) {
        if (ei->isSelected()) {
            if (ei == m_dragEdge) m_dragEdge = nullptr;   // 正在被拖的连线被删：别留悬空指针
            removeItem(ei);
            m_edges.removeOne(ei);
            delete ei;
            changed = true;
            break;
        }
    }
    // 选中节点（级联删除连线）。QList 是连续存储：级联删除在 range-for 里
    // removeOne 会挪动后续元素、end 迭代器读到已删除对象的陈旧槽位，可对
    // 同一条边双重释放 —— 先拷贝快照再迭代（SfcEditor 同类逻辑同法）。
    for (FbdBaseItem* it : m_items) {
        if (!it->isSelected()) continue;
        const QString id = it->id();
        const QList<FbdEdgeItem*> edges = m_edges;
        for (FbdEdgeItem* ei : edges) {
            if (ei->edge().from == id || ei->edge().to == id) {
                if (ei == m_dragEdge) m_dragEdge = nullptr;   // 同上：级联删除也要清
                removeItem(ei);
                m_edges.removeOne(ei);
                delete ei;
            }
        }
        removeItem(it);
        m_items.removeOne(it);
        delete it;
        changed = true;
        break;
    }
    if (changed)
        emitChanged();
}

void FbdScene::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        const QPointF sp = event->scenePos();
        FbdBaseItem* hitItem = nullptr;
        int pin = -1;
        bool out = false;
        // 引脚优先命中（在候选图元上检测）
        const auto found = items(sp);
        for (QGraphicsItem* gi : found) {
            auto* fb = qgraphicsitem_cast<FbdBaseItem*>(gi);
            if (fb == nullptr) continue;
            const int p = fb->HitPin(sp, &out);
            if (p >= 0) {
                hitItem = fb;
                pin = p;
                break;
            }
        }
        if (hitItem != nullptr) {
            // 引脚命中：仅允许输出侧发起/接收
            if (out) {
                m_dragItem = hitItem;
                m_dragPin = pin;
                m_dragOut = true;
                m_dragEdge = nullptr;   // 从输出引脚起拖：拉新支路，不动既有连线
                QPainterPath path(sp);
                path.lineTo(sp);
                m_dragLine = addPath(path, QPen(DragLineColor(), 1.6, Qt::DashLine));
                m_dragLine->setZValue(10);
                event->accept();
                return;
            }
            // 输入侧：若该引脚上已经接着一条线，则"抓住这条线的端点"——
            // 预览从源节点的输出引脚出发（与 CODESYS 一致），原线先隐藏；
            // 抬起时落在别的输入引脚＝改接，落在空白＝断开。
            FbdEdgeItem* connected = nullptr;
            for (FbdEdgeItem* ei : m_edges) {
                if (ei->edge().to == hitItem->id().toStdString() && ei->edge().toPin == pin) {
                    connected = ei;
                    break;
                }
            }
            if (connected != nullptr) {
                FbdBaseItem* src = itemById(QString::fromStdString(connected->edge().from));
                if (src != nullptr) {
                    m_dragItem = src;
                    m_dragPin = connected->edge().fromPin;
                    m_dragOut = true;
                    m_dragEdge = connected;
                    connected->setVisible(false);
                    QPainterPath path(sp);
                    path.lineTo(sp);
                    m_dragLine = addPath(path, QPen(DragLineColor(), 1.6, Qt::DashLine));
                    m_dragLine->setZValue(10);
                    event->accept();
                    return;
                }
            }
        }
        if (hitItem == nullptr) {
            clearSelection();
        }
    }
    QGraphicsScene::mousePressEvent(event);
}

void FbdScene::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_dragLine != nullptr && m_dragItem != nullptr) {
        QPainterPath path(m_dragItem->mapToScene(
            m_dragItem->PinPos(true, m_dragPin)));
        path.lineTo(event->scenePos());
        m_dragLine->setPath(path);
        event->accept();
        return;
    }
    QGraphicsScene::mouseMoveEvent(event);
}

void FbdScene::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_dragLine != nullptr && m_dragItem != nullptr) {
        const QPointF sp = event->scenePos();
        // 找目标输入引脚
        FbdBaseItem* target = nullptr;
        int pin = -1;
        bool out = false;
        for (QGraphicsItem* gi : items(sp)) {
            auto* fb = qgraphicsitem_cast<FbdBaseItem*>(gi);
            if (fb == nullptr || fb == m_dragItem) continue;
            const int p = fb->HitPin(sp, &out);
            if (p >= 0 && !out) {
                target = fb;
                pin = p;
                break;
            }
        }
        removeItem(m_dragLine);
        delete m_dragLine;
        m_dragLine = nullptr;
        // 是否真的拖动了（只点一下不算）：拖拽断线必须要求有位移，避免误删
        const QPointF downPos = event->buttonDownScenePos(Qt::LeftButton);
        const bool moved = QLineF(downPos, sp).length() > 6.0;
        FbdEdgeItem* dragging = m_dragEdge;     // 正在改接/待断开的既有连线
        bool changed = false;
        if (target != nullptr) {
            // 校验：目标输入未被占用、非重复连线（正在拖的这条自己不算冲突）
            bool exists = false;
            for (FbdEdgeItem* ei : m_edges) {
                if (ei == dragging) continue;
                if (ei->edge().to == target->id().toStdString() &&
                    ei->edge().toPin == pin)
                    exists = true;
            }
            if (!exists) {
                if (dragging != nullptr) {
                    if (moved) {   // 抓住端点拖到别的输入引脚：改接
                        dragging->SetTarget(target->id(), pin);
                        dragging->UpdatePath(this);
                        changed = true;
                    }
                } else {           // 从输出引脚拉起一条新连线
                    FbdEdge e;
                    e.from = m_dragItem->id().toStdString();
                    e.fromPin = m_dragPin;
                    e.to = target->id().toStdString();
                    e.toPin = pin;
                    addEdgeItem(e);
                    changed = true;
                }
            }
        } else if (dragging != nullptr && moved) {
            // 拖到空白/非法位置松手＝断开这条连线
            removeItem(dragging);
            m_edges.removeOne(dragging);
            delete dragging;
            dragging = nullptr;
            changed = true;
        }
        if (dragging != nullptr)
            dragging->setVisible(true);   // 没断开（点一下/落点非法）：原样放回
        if (changed)
            emitChanged();
        m_dragItem = nullptr;
        m_dragPin = -1;
        m_dragEdge = nullptr;
        event->accept();
        return;
    }
    QGraphicsScene::mouseReleaseEvent(event);
}

void FbdScene::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    // 双击图元 = 编辑属性（"双击节点编辑属性"提示的实现）
    FbdBaseItem* hit = nullptr;
    for (QGraphicsItem* gi : items(event->scenePos())) {
        if (auto* fb = qgraphicsitem_cast<FbdBaseItem*>(gi)) {
            hit = fb;
            break;
        }
    }
    if (hit != nullptr) {
        if (hit->EditProperties(views().isEmpty() ? nullptr : views().first()))
            emitChanged();
        event->accept();
        return;
    }
    QGraphicsScene::mouseDoubleClickEvent(event);
}

// ============================ FbdEditor ============================

FbdEditor::FbdEditor(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    auto* bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("canvasToolbar"));
    auto* bl = new QHBoxLayout(bar);
    bl->setContentsMargins(8, 6, 8, 6);
    bl->setSpacing(6);

    bl->addWidget(new QLabel(tr("插入："), bar));
    m_insert = new QComboBox(bar);
    for (const auto& b : FbdBlockLibrary())
        m_insert->addItem(QString::fromLatin1(b.title) + QStringLiteral("  ·  ") +
                              QString::fromLatin1(b.type),
                          QString::fromLatin1(b.type));
    m_insert->insertSeparator(m_insert->count());
    m_insert->addItem(tr("变量节点"), QStringLiteral("var"));
    m_insert->addItem(tr("常量节点"), QStringLiteral("const"));
    m_insert->addItem(tr("输出节点"), QStringLiteral("out"));
    bl->addWidget(m_insert);
    auto* btnAdd = new QToolButton(bar);
    btnAdd->setText(tr("放置"));
    btnAdd->setObjectName(QStringLiteral("accentButton"));
    bl->addWidget(btnAdd);
    bl->addSpacing(12);
    auto* btnDel = new QToolButton(bar);
    btnDel->setText(tr("删除选中（Del）"));
    btnDel->setToolTip(tr("删除选中的节点或连线\n连线也可以点中后按 Del，或直接右键"));
    bl->addWidget(btnDel);
    // 视图缩放：−/100%/＋ + Ctrl+滚轮（与 SFC 页一致）
    bl->addSpacing(12);
    auto* btnZoomOut = new QToolButton(bar);
    btnZoomOut->setText(QStringLiteral("−"));
    btnZoomOut->setToolTip(tr("缩小视图（Ctrl+滚轮）"));
    bl->addWidget(btnZoomOut);
    auto* btnZoomReset = new QToolButton(bar);
    btnZoomReset->setText(tr("100%"));
    btnZoomReset->setToolTip(tr("恢复 100%"));
    bl->addWidget(btnZoomReset);
    auto* btnZoomIn = new QToolButton(bar);
    btnZoomIn->setText(QStringLiteral("＋"));
    btnZoomIn->setToolTip(tr("放大视图（Ctrl+滚轮）"));
    bl->addWidget(btnZoomIn);
    auto* hint = new QLabel(
        tr("从输出引脚拖到输入引脚建立连线 · 抓住输入引脚上的线拖开松手即断开"
           "（拖到别的引脚＝改接）· 点连线后 Del / 右键也能断开 · 双击节点编辑属性"),
        bar);
    hint->setObjectName(QStringLiteral("hintLabel"));
    bl->addStretch(1);
    bl->addWidget(hint);

    lay->addWidget(bar);

    auto* view = new QGraphicsView(new FbdScene(this), this);
    m_scene = qobject_cast<FbdScene*>(view->scene());
    view->setRenderHint(QPainter::Antialiasing);
    view->setDragMode(QGraphicsView::RubberBandDrag);
    view->setFrameShape(QFrame::NoFrame);
    // ---- 渲染/滚动性能（与 SFC 页同一套）----
    // 1) 背景（底色 + 网格）缓存成位图：滚动时按区域位块搬移，不重画网格；
    // 2) 重绘区域按"最小 + 合并"策略算，避免拖一堆连线时整视口重绘；
    // 3) 图元自身 DeviceCoordinateCache（见 FbdBaseItem），只平移时不失效；
    //    视口之外的图元由 QGraphicsView 的 BSP 索引直接剔除，不进入 paint。
    view->setCacheMode(QGraphicsView::CacheBackground);
    view->setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
    view->installEventFilter(this);            // Del 键删除选中
    view->viewport()->installEventFilter(this);   // Ctrl+滚轮缩放
    m_view = view;
    lay->addWidget(view, 1);

    connect(btnZoomIn, &QToolButton::clicked, this, [this] { ZoomBy(1.25); });
    connect(btnZoomOut, &QToolButton::clicked, this, [this] { ZoomBy(1.0 / 1.25); });
    connect(btnZoomReset, &QToolButton::clicked, this, [this] { SetZoom(1.0); });
    connect(this, &FbdEditor::zoomChanged, this, [btnZoomReset](double z) {
        btnZoomReset->setText(QString::number(qRound(z * 100)) + QStringLiteral("%"));
    });
    connect(btnAdd, &QToolButton::clicked, this, [this] {
        const QPointF center = m_scene->views().first()->mapToScene(
            m_scene->views().first()->viewport()->rect().center());
        m_scene->InsertAt(center, m_insert->currentData().toString());
    });
    connect(btnDel, &QToolButton::clicked, m_scene, &FbdScene::DeleteSelected);
    connect(m_scene, &FbdScene::graphChanged, this, &FbdEditor::contentChanged);
    // 撤销快照：内容每次变化（插入/删除/连线/属性/拖动）先记录上一状态
    connect(m_scene, &FbdScene::graphChanged, this, [this] { RecordSnapshot(); });
    m_currentSnap = Snapshot();
    view->installEventFilter(this);   // Del 键删除选中
}

void FbdEditor::LoadFrom(const ladderapp::FbdGraph& g)
{
    m_scene->LoadGraph(g);
    // 初始视口对准内容（否则图元偏在画布一角需手动滚动）
    if (!m_scene->views().isEmpty() && !m_scene->itemsBoundingRect().isNull())
        m_scene->views().first()->centerOn(m_scene->itemsBoundingRect().center());
    if (!m_loadingSnap) {
        // 外部装载（打开页签/换工程）：重置撤销历史
        m_undo.clear();
        m_redo.clear();
        m_currentSnap = Snapshot();
    }
}

nlohmann::json FbdEditor::Snapshot() const
{
    return ladderapp::FbdToJson(m_scene->Graph());
}

void FbdEditor::RecordSnapshot()
{
    if (m_loadingSnap)
        return;
    const nlohmann::json now = Snapshot();
    if (now == m_currentSnap)
        return;
    m_undo.append(m_currentSnap);
    while (m_undo.size() > 50)
        m_undo.removeFirst();
    m_redo.clear();
    m_currentSnap = now;
}

void FbdEditor::ApplySnapshot(const nlohmann::json& snap)
{
    ladderapp::FbdGraph g;
    std::string err;
    if (!ladderapp::FbdFromJson(snap, g, err))
        return;
    m_loadingSnap = true;
    LoadFrom(g);
    m_loadingSnap = false;
    emit contentChanged();
}

void FbdEditor::Undo()
{
    if (m_undo.isEmpty())
        return;
    m_redo.append(m_currentSnap);
    m_currentSnap = m_undo.takeLast();
    ApplySnapshot(m_currentSnap);
}

void FbdEditor::Redo()
{
    if (m_redo.isEmpty())
        return;
    m_undo.append(m_currentSnap);
    m_currentSnap = m_redo.takeLast();
    ApplySnapshot(m_currentSnap);
}

void FbdEditor::DeleteSelected()
{
    m_scene->DeleteSelected();
}

// ---- 视图缩放：QGraphicsView 变换，锚点取视口中心（视觉上原地放大/缩小）----
void FbdEditor::SetZoom(double z)
{
    z = qBound(kZoomMin, z, kZoomMax);
    if (qFuzzyCompare(z, m_zoom))
        return;
    m_zoom = z;
    if (m_view != nullptr) {
        const QPointF center = m_view->mapToScene(m_view->viewport()->rect().center());
        m_view->setTransform(QTransform::fromScale(m_zoom, m_zoom));
        m_view->centerOn(center);
    }
    emit zoomChanged(m_zoom);
}

void FbdEditor::ZoomBy(double factor)
{
    SetZoom(m_zoom * factor);
}

bool FbdEditor::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Delete) {
            m_scene->DeleteSelected();
            return true;
        }
    }
    // Ctrl+滚轮缩放（不带 Ctrl 的滚轮照旧交给视图滚动）
    if (event->type() == QEvent::Wheel) {
        auto* we = static_cast<QWheelEvent*>(event);
        if (we->modifiers() & Qt::ControlModifier) {
            const int dy = we->angleDelta().y();
            if (dy != 0)
                ZoomBy(dy > 0 ? 1.1 : 1.0 / 1.1);
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

ladderapp::FbdGraph FbdEditor::Graph() const
{
    return m_scene->Graph();
}

void FbdEditor::InsertAtViewCenter(const QString& what)
{
    if (m_scene == nullptr || m_scene->views().isEmpty()) return;
    auto* v = m_scene->views().first();
    const QPointF center =
        v->mapToScene(v->viewport()->rect().center());
    m_scene->InsertAt(center, what);
}

void FbdEditor::changeEvent(QEvent* ev)
{
    QWidget::changeEvent(ev);
    // 主题切换（调色板广播）：画布底色/网格按新主题取色并整幅重绘
    if (ev->type() == QEvent::ApplicationPaletteChange && m_scene != nullptr) {
        m_scene->setBackgroundBrush(CanvasBgColor());
        m_scene->InvalidateItemCaches();   // 底色/网格/图元配色都变了：缓存作废
        if (m_view != nullptr)
            m_view->resetCachedContent();  // 丢掉 CacheBackground 的背景位图
        m_scene->update();
    }
}

// 未声明变量标注：给 var/out 节点打标，节点名底下画红色波浪线。
// 名单是小写比较（IEC 标识符不区分大小写）。
void FbdEditor::SetUndeclaredNames(const QStringList& names)
{
    QSet<QString> lower;
    for (const QString& n : names) {
        const QString t = n.trimmed();
        if (!t.isEmpty()) lower.insert(t.toLower());
    }
    if (m_scene != nullptr) m_scene->setUndeclaredNames(lower);
}
