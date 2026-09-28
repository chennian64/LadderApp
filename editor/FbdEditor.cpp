// FBD 图形编辑器实现。绘图配色与全局暗色主题一致；连线为三次贝塞尔。
#include "FbdEditor.h"

#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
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
    p->setPen(QPen(CanvasGridColor(), 1));
    constexpr qreal step = 24.0;
    qreal x = rect.left() - std::fmod(rect.left(), step);
    for (; x < rect.right(); x += step)
        p->drawLine(QLineF(x, rect.top(), x, rect.bottom()));
    qreal y = rect.top() - std::fmod(rect.top(), step);
    for (; y < rect.bottom(); y += step)
        p->drawLine(QLineF(rect.left(), y, rect.right(), y));
}

FbdBaseItem* FbdScene::itemById(const QString& id) const
{
    for (FbdBaseItem* it : m_items)
        if (it->id() == id) return it;
    return nullptr;
}

void FbdScene::LoadGraph(const FbdGraph& g)
{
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
    addItem(ei);
    m_edges.append(ei);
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
                QPainterPath path(sp);
                path.lineTo(sp);
                m_dragLine = addPath(path, QPen(DragLineColor(), 1.6, Qt::DashLine));
                m_dragLine->setZValue(10);
                event->accept();
                return;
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
        if (target != nullptr) {
            // 校验：目标输入未被占用、非重复连线
            bool exists = false;
            for (FbdEdgeItem* ei : m_edges) {
                if (ei->edge().to == target->id().toStdString() &&
                    ei->edge().toPin == pin)
                    exists = true;
            }
            if (!exists) {
                FbdEdge e;
                e.from = m_dragItem->id().toStdString();
                e.fromPin = m_dragPin;
                e.to = target->id().toStdString();
                e.toPin = pin;
                addEdgeItem(e);
                emitChanged();
            }
        }
        m_dragItem = nullptr;
        m_dragPin = -1;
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
    bl->addWidget(btnDel);
    auto* hint = new QLabel(tr("从输出引脚拖到输入引脚建立连线 · 双击节点编辑属性"), bar);
    hint->setObjectName(QStringLiteral("hintLabel"));
    bl->addStretch(1);
    bl->addWidget(hint);

    lay->addWidget(bar);

    auto* view = new QGraphicsView(new FbdScene(this), this);
    m_scene = qobject_cast<FbdScene*>(view->scene());
    view->setRenderHint(QPainter::Antialiasing);
    view->setDragMode(QGraphicsView::RubberBandDrag);
    view->setFrameShape(QFrame::NoFrame);
    lay->addWidget(view, 1);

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

bool FbdEditor::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Delete) {
            m_scene->DeleteSelected();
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
        m_scene->update();
    }
}
