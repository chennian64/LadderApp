// SFC 顺序功能图编辑器实现。绘图配色与全局暗色主题一致：
// 步为圆角框（初始步双框、绿色描边），动作块列于步下方，转换为横向短线（橙色），
// 连线为步底边 → 转换 → 下一顶边。双击步/转换弹出编辑对话框。
#include "SfcEditor.h"
#include "MDialog.h"

#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QSet>
#include <QToolButton>
#include <QTableWidget>
#include <QVBoxLayout>
#include <cmath>
#include <map>
#include <set>

namespace {

constexpr qreal kStepW = 120.0;
constexpr qreal kStepH = 40.0;
constexpr qreal kActH = 20.0;
constexpr qreal kTransW = 48.0;
constexpr qreal kTransH = 6.0;

// ---- 画布/图元配色跟随主题（与 FbdEditor.cpp 同一套灰阶约定）----
// paint 每次重绘取色，调色板广播触发的重绘即可换装
bool CanvasDark()
{
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}
QColor CanvasBgColor()    { return CanvasDark() ? QColor(0x1a, 0x1a, 0x1a) : QColor(0xf7, 0xf7, 0xf8); }
QColor CanvasGridColor()  { return CanvasDark() ? QColor(0x23, 0x23, 0x23) : QColor(0xe2, 0xe3, 0xe5); }
QColor StepBodyColor()    { return CanvasDark() ? QColor(0x20, 0x26, 0x33) : QColor(0xe9, 0xf1, 0xfb); }
QColor ActBodyColor()     { return CanvasDark() ? QColor(0x28, 0x2c, 0x34) : QColor(0xdf, 0xe9, 0xf5); }
QColor ActBorderColor()   { return CanvasDark() ? QColor(0x3a, 0x40, 0x4a) : QColor(0xc5, 0xcb, 0xd3); }
QColor NodeTextColor()    { return CanvasDark() ? QColor(0xec, 0xec, 0xec) : QColor(0x1f, 0x1f, 0x1f); }
QColor NodeSubTextColor() { return CanvasDark() ? QColor(0xb8, 0xc4, 0xd0) : QColor(0x5a, 0x64, 0x70); }
QColor NodeSelColor()     { return CanvasDark() ? QColor(0xff, 0xff, 0xff) : QColor(0x00, 0x66, 0xbf); }
QColor LinkColor()        { return CanvasDark() ? QColor(0x66, 0x70, 0x7c) : QColor(0xa9, 0xb0, 0xb8); }

const QRegularExpressionValidator* IdentValidator()
{
    static const QRegularExpressionValidator v(
        QRegularExpression(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$")));
    return &v;
}

QWidget* DialogParent(SfcScene* scene)
{
    return scene->views().isEmpty() ? nullptr
                                    : static_cast<QWidget*>(scene->views().first());
}

} // namespace

// ============================ 步图元 ============================

SfcStepItem::SfcStepItem(SfcScene* scene, const SfcStep& s)
    : m_scene(scene)
{
    m_id = QString::fromStdString(s.id);
    m_name = QString::fromStdString(s.name);
    m_initial = s.initial;
    m_actions = s.actions;
    setPos(s.x, s.y);
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    setToolTip(m_name + (m_initial ? QStringLiteral("（初始步）") : QString()));
}

void SfcStepItem::setName(const QString& n)
{
    m_name = n;
    setToolTip(m_name + (m_initial ? QStringLiteral("（初始步）") : QString()));
    update();
}

void SfcStepItem::setInitial(bool on)
{
    m_initial = on;
    setToolTip(m_name + (m_initial ? QStringLiteral("（初始步）") : QString()));
    update();
}

void SfcStepItem::setActions(const std::vector<SfcActionAssoc>& a)
{
    m_actions = a;
    prepareGeometryChange();
    update();
}

void SfcStepItem::SyncFromChart(const SfcStep& s)
{
    m_id = QString::fromStdString(s.id);
    m_name = QString::fromStdString(s.name);
    m_initial = s.initial;
    m_actions = s.actions;
    setPos(s.x, s.y);
    prepareGeometryChange();
}

QRectF SfcStepItem::boundingRect() const
{
    return QRectF(0, 0, kStepW, kStepH + m_actions.size() * kActH);
}

QPointF SfcStepItem::BottomPoint() const
{
    return mapToScene(QPointF(kStepW / 2, kStepH));
}

QPointF SfcStepItem::TopPoint() const
{
    return mapToScene(QPointF(kStepW / 2, 0));
}

void SfcStepItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    p->setRenderHint(QPainter::Antialiasing);
    const QColor accent = m_initial ? QColor(0x2f, 0xb3, 0x7e)
                                    : QColor(0x4f, 0x8c, 0xff);
    const QRectF box(0, 0, kStepW, kStepH);

    p->setPen(QPen(isSelected() ? NodeSelColor() : accent,
                   isSelected() ? 2 : 1.4));
    p->setBrush(StepBodyColor());
    p->drawRoundedRect(box, 8, 8);
    if (m_initial)  // 初始步：双边框
        p->drawRoundedRect(box.adjusted(3, 3, -3, -3), 5, 5);

    p->setPen(NodeTextColor());
    p->drawText(box, Qt::AlignCenter, m_name);

    // 动作块（名称 + 限定符[+ 时间]）
    for (size_t i = 0; i < m_actions.size(); ++i) {
        const QRectF ab(4, kStepH + 2 + i * kActH, kStepW - 8, kActH - 3);
        p->setPen(QPen(ActBorderColor(), 1));
        p->setBrush(ActBodyColor());
        p->drawRoundedRect(ab, 3, 3);
        // 限定符右对齐；定时限定符把时间写在其左侧（不带时间时退化为原样）。
        // 右侧文字比动作名长得多（"T#250ms SD"），用小一号字并先量宽，动作名
        // 按剩余宽度省略 —— 否则两者会叠字
        QString qual = QString::fromStdString(m_actions[i].qualifier);
        const QString at = QString::fromStdString(m_actions[i].time).trimmed();
        if (!at.isEmpty()) qual = at + QLatin1Char(' ') + qual;
        const QFont baseFont = p->font();
        QFont qualFont = baseFont;
        qualFont.setPointSizeF(baseFont.pointSizeF() - 1.0);
        const QFontMetrics fm(baseFont);
        const QFontMetrics qfm(qualFont);
        const int qualW = qfm.horizontalAdvance(qual);
        p->setPen(NodeSubTextColor());
        p->drawText(ab.adjusted(8, 0, -(qualW + 14), 0), Qt::AlignVCenter,
                    fm.elidedText(QString::fromStdString(m_actions[i].action),
                                  Qt::ElideRight, qMax(0, int(ab.width()) - qualW - 12)));
        p->setFont(qualFont);
        p->setPen(CanvasDark() ? QColor(0x8a, 0x9a, 0xaa) : QColor(0x8a, 0x8f, 0x96));
        p->drawText(ab.adjusted(ab.width() - qualW - 8, 0, -6, 0),
                    Qt::AlignVCenter | Qt::AlignRight, qual);
        p->setFont(baseFont);
    }
}

QVariant SfcStepItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionHasChanged && m_scene != nullptr)
        emit m_scene->chartChanged();
    return QGraphicsObject::itemChange(change, value);
}

void SfcStepItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    m_scene->EditStepDialog(this);
    QGraphicsObject::mouseDoubleClickEvent(event);
}

// ============================ 转换图元 ============================

SfcTransitionItem::SfcTransitionItem(SfcScene* scene, const SfcTransition& t,
                                     QPointF pos)
    : m_scene(scene)
{
    m_id = QString::fromStdString(t.id);
    for (const auto& f : t.from) m_from << QString::fromStdString(f);
    for (const auto& tt : t.to) m_to << QString::fromStdString(tt);
    m_condition = QString::fromStdString(t.condition);
    setPos(pos);
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
}

void SfcTransitionItem::SetEndpoints(const QStringList& froms, const QStringList& tos)
{
    m_from = froms;
    m_to = tos;
}

void SfcTransitionItem::setCondition(const QString& c)
{
    m_condition = c;
    update();
}

void SfcTransitionItem::SyncFromChart(const SfcTransition& t)
{
    m_id = QString::fromStdString(t.id);
    m_from.clear();
    for (const auto& f : t.from) m_from << QString::fromStdString(f);
    m_to.clear();
    for (const auto& tt : t.to) m_to << QString::fromStdString(tt);
    m_condition = QString::fromStdString(t.condition);
}

QRectF SfcTransitionItem::boundingRect() const
{
    return QRectF(-kTransW / 2 - 60, -kTransH / 2 - 20, kTransW + 120, kTransH + 24);
}

void SfcTransitionItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    p->setRenderHint(QPainter::Antialiasing);
    const QRectF bar(-kTransW / 2, -kTransH / 2, kTransW, kTransH);
    p->setPen(Qt::NoPen);
    p->setBrush(isSelected() ? NodeSelColor() : QColor(0xe8, 0x8b, 0x3a));
    p->drawRect(bar);
    // IEC 61131-3 并行分支双横线：多源（汇合）上侧 / 多目标（分叉）下侧
    if (m_from.size() > 1)
        p->drawRect(QRectF(-kTransW / 2, -kTransH / 2 - 4, kTransW, 2));
    if (m_to.size() > 1)
        p->drawRect(QRectF(-kTransW / 2, kTransH / 2 + 2, kTransW, 2));

    // 条件标注（横杠上方）
    p->setPen(NodeSubTextColor());
    p->drawText(QRectF(-kTransW / 2 - 60, -kTransH / 2 - 20, kTransW + 120, 16),
                Qt::AlignCenter, m_condition);
}

QVariant SfcTransitionItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionHasChanged && m_scene != nullptr)
        emit m_scene->chartChanged();
    return QGraphicsObject::itemChange(change, value);
}

void SfcTransitionItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    m_scene->EditTransitionDialog(this);
    QGraphicsObject::mouseDoubleClickEvent(event);
}

// ============================ 场景 ============================

SfcScene::SfcScene(QObject* parent) : QGraphicsScene(parent)
{
    setSceneRect(-2000, -2000, 4000, 4000);
    setBackgroundBrush(CanvasBgColor());
    // 步/转换拖动时连线跟随（chartChanged 仅由图元移动与编辑触发，无递归）
    connect(this, &SfcScene::chartChanged, this, &SfcScene::updateLinks);
}

void SfcScene::drawBackground(QPainter* p, const QRectF& rect)
{
    QGraphicsScene::drawBackground(p, rect);
    p->setPen(QPen(CanvasGridColor(), 1));
    constexpr qreal grid = 24.0;
    qreal x = rect.left() - std::fmod(rect.left(), grid);
    for (; x < rect.right(); x += grid)
        p->drawLine(QLineF(x, rect.top(), x, rect.bottom()));
    qreal y = rect.top() - std::fmod(rect.top(), grid);
    for (; y < rect.bottom(); y += grid)
        p->drawLine(QLineF(rect.left(), y, rect.right(), y));
}

SfcStepItem* SfcScene::stepById(const QString& id) const
{
    for (SfcStepItem* s : m_steps)
        if (s->id() == id) return s;
    return nullptr;
}

// 转换初始位置：全部源步底边中点均值与全部目标步顶边中点均值的中点
QPointF SfcScene::MidpointOf(const SfcTransition& t) const
{
    QPointF fromAvg, toAvg;
    int nf = 0, nt = 0;
    for (const auto& f : t.from) {
        SfcStepItem* s = stepById(QString::fromStdString(f));
        if (s != nullptr) { fromAvg += s->BottomPoint(); ++nf; }
    }
    for (const auto& tt : t.to) {
        SfcStepItem* s = stepById(QString::fromStdString(tt));
        if (s != nullptr) { toAvg += s->TopPoint(); ++nt; }
    }
    if (nf == 0 || nt == 0) return QPointF(0, 0);
    return (fromAvg / nf + toAvg / nt) / 2;
}

void SfcScene::LoadChart(const SfcChart& c)
{
    clear();
    m_steps.clear();
    m_transitions.clear();
    m_links.clear();
    m_actions = c.actions;

    for (const auto& s : c.steps) {
        auto* it = new SfcStepItem(this, s);
        m_steps.append(it);
        addItem(it);
    }
    for (const auto& t : c.transitions) {
        auto* it = new SfcTransitionItem(this, t, MidpointOf(t));
        m_transitions.append(it);
        addItem(it);
    }
    updateLinks();
}

SfcChart SfcScene::Chart() const
{
    SfcChart c;
    c.actions = m_actions;
    for (SfcStepItem* s : m_steps) {
        SfcStep st;
        st.id = s->id().toStdString();
        st.name = s->stepName().toStdString();
        st.initial = s->isInitial();
        st.x = s->pos().x();
        st.y = s->pos().y();
        st.actions = s->actions();
        c.steps.push_back(std::move(st));
    }
    for (SfcTransitionItem* t : m_transitions) {
        SfcTransition tr;
        tr.id = t->id().toStdString();
        for (const QString& f : t->fromIds()) tr.from.push_back(f.toStdString());
        for (const QString& tt : t->toIds()) tr.to.push_back(tt.toStdString());
        tr.condition = t->condition().toStdString();
        c.transitions.push_back(std::move(tr));
    }
    return c;
}

void SfcScene::addLink(const QString& transId)
{
    auto* path = new QGraphicsPathItem;
    path->setZValue(-1);
    path->setPen(QPen(LinkColor(), 1.6));
    path->setData(1, transId);
    addItem(path);
    m_links[transId].append(path);
}

void SfcScene::updateLinks()
{
    // 连线按转换分组：每条转换 = froms.size() + tos.size() 条线
    //   （源步底边 -> 转换横杠上沿；横杠下沿 -> 目标步顶边）
    QSet<QString> alive;
    for (SfcTransitionItem* t : m_transitions) {
        alive.insert(t->id());
        QList<QGraphicsPathItem*>& paths = m_links[t->id()];
        const int need = t->fromIds().size() + t->toIds().size();
        while (paths.size() < need)
            addLink(t->id());
        while (paths.size() > need) {
            QGraphicsPathItem* p = paths.takeLast();
            removeItem(p);
            delete p;
        }
        int idx = 0;
        const QPointF barTop = t->pos() + QPointF(0, -kTransH / 2);
        const QPointF barBot = t->pos() + QPointF(0, kTransH / 2);
        for (const QString& fid : t->fromIds()) {
            QPainterPath path;
            SfcStepItem* from = stepById(fid);
            if (from != nullptr) {
                path.moveTo(from->BottomPoint());
                path.lineTo(barTop);
            }
            paths[idx++]->setPath(path);
        }
        for (const QString& tid : t->toIds()) {
            QPainterPath path;
            SfcStepItem* to = stepById(tid);
            if (to != nullptr) {
                path.moveTo(barBot);
                path.lineTo(to->TopPoint());
            }
            paths[idx++]->setPath(path);
        }
    }
    // 清理孤儿连线（转换已被删除）
    for (auto it = m_links.begin(); it != m_links.end();) {
        if (!alive.contains(it.key())) {
            for (QGraphicsPathItem* p : it.value()) {
                removeItem(p);
                delete p;
            }
            it = m_links.erase(it);
        } else {
            ++it;
        }
    }
}

// 现有 id 序号最大值 + 1（步前缀 "s"、转换前缀 "t"）
static long long NextSeq(const QList<SfcStepItem*>& steps,
                         const QList<SfcTransitionItem*>& trans, char prefix)
{
    long long maxN = 0;
    if (prefix == 's') {
        for (SfcStepItem* s : steps) {
            bool ok = false;
            const long long v = s->id().mid(1).toLongLong(&ok);
            if (ok && s->id().startsWith(QLatin1Char('s'))) maxN = qMax(maxN, v);
        }
    } else {
        for (SfcTransitionItem* t : trans) {
            bool ok = false;
            const long long v = t->id().mid(1).toLongLong(&ok);
            if (ok && t->id().startsWith(QLatin1Char('t'))) maxN = qMax(maxN, v);
        }
    }
    return maxN + 1;
}

void SfcScene::AddStepBelow(SfcStepItem* above)
{
    SfcStep s;
    const long long n = NextSeq(m_steps, m_transitions, 's');
    s.id = "s" + std::to_string(n);
    s.name = "Step" + std::to_string(n);
    if (above != nullptr) {
        s.x = above->pos().x();
        s.y = above->pos().y() + above->boundingRect().height() + 70;
    } else if (!views().isEmpty()) {
        const QPointF center = views().first()->mapToScene(
            views().first()->viewport()->rect().center());
        s.x = center.x() - kStepW / 2;
        s.y = center.y();
    }
    if (m_steps.isEmpty())  // 首个步默认初始步
        s.initial = true;

    auto* it = new SfcStepItem(this, s);
    m_steps.append(it);
    addItem(it);
    it->setSelected(true);

    if (above != nullptr) {  // 有源步：自动带一条转换
        SfcTransition t;
        const long long tn = NextSeq(m_steps, m_transitions, 't');
        t.id = "t" + std::to_string(tn);
        t.from = {above->id().toStdString()};
        t.to = {s.id};
        t.condition = "FALSE";
        auto* ti = new SfcTransitionItem(
            this, t, (above->BottomPoint() + it->TopPoint()) / 2);
        m_transitions.append(ti);
        addItem(ti);
        updateLinks();
    }
    emit chartChanged();
}

void SfcScene::ConnectTo(SfcStepItem* from)
{
    if (from == nullptr) return;
    QMenu menu;
    for (SfcStepItem* s : m_steps) {
        if (s == from) continue;
        connect(menu.addAction(s->stepName()), &QAction::triggered, this,
                [this, from, s] {
                    SfcTransition t;
                    const long long tn = NextSeq(m_steps, m_transitions, 't');
                    t.id = "t" + std::to_string(tn);
                    t.from = {from->id().toStdString()};
                    t.to = {s->id().toStdString()};
                    t.condition = "FALSE";
                    auto* ti = new SfcTransitionItem(
                        this, t, (from->BottomPoint() + s->TopPoint()) / 2);
                    m_transitions.append(ti);
                    addItem(ti);
                    updateLinks();
                    emit chartChanged();
                });
    }
    if (m_steps.size() <= 1)
        menu.addAction(tr("（没有其他步可作为目标）"))->setEnabled(false);
    menu.exec(QCursor::pos());
}

void SfcScene::DeleteSelected()
{
    bool changed = false;
    // 选中的转换
    for (SfcTransitionItem* t : m_transitions) {
        if (!t->isSelected()) continue;
        for (QGraphicsPathItem* p : m_links.value(t->id())) {
            removeItem(p);
            delete p;
        }
        m_links.remove(t->id());
        removeItem(t);
        m_transitions.removeOne(t);
        delete t;
        changed = true;
        break;
    }
    // 选中的步（级联删除其转换）
    for (SfcStepItem* s : m_steps) {
        if (!s->isSelected()) continue;
        const QString id = s->id();
        const QList<SfcTransitionItem*> transitions = m_transitions;
        for (SfcTransitionItem* t : transitions) {
            if (t->fromIds().contains(id) || t->toIds().contains(id)) {
                for (QGraphicsPathItem* p : m_links.value(t->id())) {
                    removeItem(p);
                    delete p;
                }
                m_links.remove(t->id());
                removeItem(t);
                m_transitions.removeOne(t);
                delete t;
            }
        }
        removeItem(s);
        m_steps.removeOne(s);
        delete s;
        changed = true;
        break;
    }
    if (changed) {
        updateLinks();
        emit chartChanged();
    }
}

SfcStepItem* SfcScene::SelectedStep() const
{
    for (SfcStepItem* s : m_steps)
        if (s->isSelected()) return s;
    return nullptr;
}

void SfcScene::Relayout()
{
    // 重排：把所有转换吸附回首源步/末目标步之间（步位置不动）
    for (SfcTransitionItem* t : m_transitions) {
        const QStringList froms = t->fromIds();
        const QStringList tos = t->toIds();
        if (froms.isEmpty() || tos.isEmpty()) continue;
        SfcStepItem* from = stepById(froms.front());
        SfcStepItem* to = stepById(tos.back());
        if (from != nullptr && to != nullptr)
            t->setPos((from->BottomPoint() + to->TopPoint()) / 2);
    }
    updateLinks();
}

// ---- 双击步：名称 / 初始步 / 动作块 ----
void SfcScene::EditStepDialog(SfcStepItem* item)
{
    QDialog dlg(DialogParent(this));
    dlg.setWindowTitle(tr("编辑步"));
    auto* lay = new QVBoxLayout(&dlg);

    auto* form = new QFormLayout;
    auto* nameEdit = new QLineEdit(item->stepName(), &dlg);
    nameEdit->setValidator(IdentValidator());
    auto* initCheck = new QCheckBox(tr("初始步（图表必须恰有一个）"), &dlg);
    initCheck->setChecked(item->isInitial());
    form->addRow(tr("步名："), nameEdit);
    form->addRow(QString(), initCheck);
    lay->addLayout(form);

    lay->addWidget(new QLabel(tr("动作块："), &dlg));
    QStringList qualItems;
    for (const auto& q : ladderapp::SfcSupportedQualifiers())
        qualItems << QString::fromStdString(q);
    auto* table = new QTableWidget(int(item->actions().size()), 3, &dlg);
    table->setHorizontalHeaderLabels({tr("动作"), tr("限定符"), tr("时间")});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->setVisible(false);
    table->setMinimumHeight(120);
    // 一行 = 一个动作挂接。时间列只在定时限定符（L/D/SD/DS/SL）下可编辑 ——
    // 判据用 SfcIsTimedQualifier（与编译器同一事实源）。构造集中在这里，
    // 初始填充与"添加动作块"共用。
    auto makeRow = [&](int r, const QString& act, const QString& qual,
                       const QString& time) {
        auto* nameC = new QComboBox(table);
        nameC->setEditable(true);
        for (const auto& a : m_actions)
            nameC->addItem(QString::fromStdString(a.name));
        nameC->setCurrentText(act);
        table->setCellWidget(r, 0, nameC);
        auto* qualC = new QComboBox(table);
        qualC->addItems(qualItems);
        // 工程文件里可能带着本版本不支持的限定符（加载不再拦截，交给编译报错）；
        // 若不在下拉项里，非编辑态会把显示退化成第一项并在保存时静默改写，故补进去。
        if (!qual.isEmpty() && !qualItems.contains(qual)) qualC->addItem(qual);
        qualC->setCurrentText(qual.isEmpty() ? QStringLiteral("N") : qual);
        table->setCellWidget(r, 1, qualC);
        auto* timeEdit = new QLineEdit(time, table);
        timeEdit->setPlaceholderText(QStringLiteral("T#100ms"));
        timeEdit->setEnabled(
            ladderapp::SfcIsTimedQualifier(qualC->currentText().toStdString()));
        connect(qualC, &QComboBox::currentTextChanged, timeEdit,
                [timeEdit](const QString& q) {
                    timeEdit->setEnabled(
                        ladderapp::SfcIsTimedQualifier(q.toStdString()));
                });
        table->setCellWidget(r, 2, timeEdit);
    };
    for (int r = 0; r < table->rowCount(); ++r) {
        const SfcActionAssoc& as = item->actions()[r];
        makeRow(r, QString::fromStdString(as.action),
                QString::fromStdString(as.qualifier),
                QString::fromStdString(as.time));
    }

    auto* rowBtns = new QHBoxLayout;
    auto* btnAdd = new QToolButton(&dlg);
    btnAdd->setText(tr("添加动作块"));
    auto* btnDel = new QToolButton(&dlg);
    btnDel->setText(tr("删除选中行"));
    rowBtns->addWidget(btnAdd);
    rowBtns->addWidget(btnDel);
    rowBtns->addStretch(1);
    lay->addLayout(rowBtns);
    lay->addWidget(table);

    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                    &dlg);
    lay->addWidget(bb);
    connect(btnAdd, &QToolButton::clicked, &dlg, [&] {
        const int r = table->rowCount();
        table->insertRow(r);
        makeRow(r, QString(), QStringLiteral("N"), QString());
    });
    connect(btnDel, &QToolButton::clicked, &dlg, [table, &dlg] {
        const int r = table->currentRow();
        if (r >= 0)
            table->removeRow(r);
        else
            QMessageBox::information(&dlg, tr("删除"), tr("请先选中一行。"));
    });
    // 校验通过才关闭对话框：原实现先关窗再校验，失败时用户输入全部丢失
    connect(bb, &QDialogButtonBox::accepted, &dlg, [&] {
        QString why;
        const QString newName = nameEdit->text().trimmed();
        if (newName.isEmpty()) {
            why = tr("步名不能为空。");
        } else {
            for (SfcStepItem* s : m_steps) {
                if (s != item && s->stepName() == newName) {
                    why = tr("步名 '%1' 已被使用。").arg(newName);
                    break;
                }
            }
        }
        if (why.isEmpty()) {
            std::vector<std::string> seen;
            for (int r = 0; r < table->rowCount(); ++r) {
                auto* nameC = qobject_cast<QComboBox*>(table->cellWidget(r, 0));
                if (nameC == nullptr) continue;
                const QString an = nameC->currentText().trimmed();
                if (an.isEmpty()) continue;
                if (!QRegularExpression(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"))
                         .match(an).hasMatch()) {
                    why = tr("动作名 '%1' 不是合法标识符。").arg(an);
                    break;
                }
                bool dup = false;
                for (const auto& s : seen) {
                    if (s == an.toStdString()) {
                        dup = true;
                        break;
                    }
                }
                if (dup) {
                    why = tr("动作 '%1' 重复挂接。").arg(an);
                    break;
                }
                seen.push_back(an.toStdString());
            }
        }
        if (why.isEmpty()) {
            // 定时限定符必须带动作时间 —— 这里拦一道，免得存下去等编译器报错
            for (int r = 0; r < table->rowCount(); ++r) {
                auto* qualC = qobject_cast<QComboBox*>(table->cellWidget(r, 1));
                auto* timeEdit = qobject_cast<QLineEdit*>(table->cellWidget(r, 2));
                if (qualC == nullptr) continue;
                if (!ladderapp::SfcIsTimedQualifier(qualC->currentText().toStdString()))
                    continue;
                if (timeEdit == nullptr || timeEdit->text().trimmed().isEmpty()) {
                    why = tr("限定符 '%1' 需要动作时间（如 T#100ms，或一个变量名）。")
                              .arg(qualC->currentText());
                    break;
                }
            }
        }
        if (!why.isEmpty()) {
            QMessageBox::warning(&dlg, tr("编辑步"), why);
            return;   // 不关窗，输入保留
        }
        dlg.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;

    const QString newName = nameEdit->text().trimmed();
    // 收集动作挂接（校验已在对话框内完成）
    std::vector<SfcActionAssoc> acts;
    for (int r = 0; r < table->rowCount(); ++r) {
        auto* nameC = qobject_cast<QComboBox*>(table->cellWidget(r, 0));
        auto* qualC = qobject_cast<QComboBox*>(table->cellWidget(r, 1));
        auto* timeEdit = qobject_cast<QLineEdit*>(table->cellWidget(r, 2));
        if (nameC == nullptr) continue;
        const QString an = nameC->currentText().trimmed();
        if (an.isEmpty()) continue;
        SfcActionAssoc as;
        as.action = an.toStdString();
        as.qualifier = qualC != nullptr ? qualC->currentText().toStdString() : "N";
        // 非定时限定符的时间框是禁用态，其内容不随行保存（校验已拦定时缺时间）
        if (timeEdit != nullptr && ladderapp::SfcIsTimedQualifier(as.qualifier))
            as.time = timeEdit->text().trimmed().toStdString();
        acts.push_back(std::move(as));
    }

    item->setName(newName);
    if (initCheck->isChecked()) {  // 唯一初始步：清掉其他步的初始标记
        for (SfcStepItem* s : m_steps)
            if (s != item) s->setInitial(false);
    }
    item->setInitial(initCheck->isChecked());
    item->setActions(acts);
    emit chartChanged();
}

// ---- 双击转换：条件 + 并行分支端点（多源汇合 / 多目标分叉） ----
void SfcScene::EditTransitionDialog(SfcTransitionItem* item)
{
    QDialog dlg(DialogParent(this));
    dlg.setWindowTitle(tr("编辑转换"));
    auto* lay = new QVBoxLayout(&dlg);

    auto* form = new QFormLayout;
    auto* condEdit = new QLineEdit(item->condition(), &dlg);
    form->addRow(tr("条件（ST 表达式）："), condEdit);
    lay->addLayout(form);

    auto* cols = new QHBoxLayout;
    auto makeEndpointColumn = [&](const QString& title, QStringList ids,
                                  QListWidget** listOut, QToolButton** addOut,
                                  QToolButton** delOut) {
        auto* box = new QVBoxLayout;
        box->addWidget(new QLabel(title, &dlg));
        auto* lst = new QListWidget(&dlg);
        lst->addItems(ids);
        lst->setMinimumHeight(110);
        box->addWidget(lst);
        auto* row = new QHBoxLayout;
        auto* add = new QToolButton(&dlg);
        add->setText(tr("添加…"));
        auto* del = new QToolButton(&dlg);
        del->setText(tr("移除选中"));
        row->addWidget(add);
        row->addWidget(del);
        box->addLayout(row);
        cols->addLayout(box);
        *listOut = lst;
        *addOut = add;
        *delOut = del;
    };
    QListWidget* fromList = nullptr;
    QListWidget* toList = nullptr;
    QToolButton *addFrom = nullptr, *delFrom = nullptr;
    QToolButton *addTo = nullptr, *delTo = nullptr;
    makeEndpointColumn(tr("源步（全部激活才触发）"), item->fromIds(),
                       &fromList, &addFrom, &delFrom);
    makeEndpointColumn(tr("目标步（触发后全部激活）"), item->toIds(),
                       &toList, &addTo, &delTo);
    lay->addLayout(cols);

    // 添加端点：弹出目标步菜单（已在列表中的步禁选）
    auto connectAdd = [&](QToolButton* btn, QListWidget* lst) {
        connect(btn, &QToolButton::clicked, &dlg, [this, &dlg, lst] {
            QMenu menu(&dlg);
            QSet<QString> present;
            for (int i = 0; i < lst->count(); ++i)
                present.insert(lst->item(i)->data(Qt::UserRole).toString());
            for (SfcStepItem* s : m_steps) {
                if (present.contains(s->id())) continue;
                const QString id = s->id();
                const QString name = s->stepName();
                connect(menu.addAction(name), &QAction::triggered, &dlg,
                        [lst, id, name] {
                            auto* it = new QListWidgetItem(name, lst);
                            it->setData(Qt::UserRole, id);
                        });
            }
            if (menu.isEmpty())
                menu.addAction(tr("（无可选步）"))->setEnabled(false);
            menu.exec(QCursor::pos());
        });
    };
    connectAdd(addFrom, fromList);
    connectAdd(addTo, toList);
    auto connectDel = [&](QToolButton* btn, QListWidget* lst) {
        connect(btn, &QToolButton::clicked, &dlg, [lst] {
            const int r = lst->currentRow();
            if (r >= 0) delete lst->takeItem(r);
        });
    };
    connectDel(delFrom, fromList);
    connectDel(delTo, toList);

    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                    &dlg);
    lay->addWidget(bb);
    // 校验通过才关闭对话框（原实现关窗后才校验，失败时输入丢失）
    connect(bb, &QDialogButtonBox::accepted, &dlg, [&] {
        QString why;
        if (condEdit->text().trimmed().isEmpty())
            why = tr("条件不能为空（永不触发的转换请写 FALSE）。");
        else if (fromList->count() == 0 || toList->count() == 0)
            why = tr("转换至少需要一个源步和一个目标步。");
        if (!why.isEmpty()) {
            QMessageBox::warning(&dlg, tr("编辑转换"), why);
            return;
        }
        dlg.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;

    const QString c = condEdit->text().trimmed();
    QStringList froms, tos;
    for (int i = 0; i < fromList->count(); ++i)
        froms << fromList->item(i)->data(Qt::UserRole).toString();
    for (int i = 0; i < toList->count(); ++i)
        tos << toList->item(i)->data(Qt::UserRole).toString();

    item->setCondition(c);
    item->SetEndpoints(froms, tos);
    updateLinks();
    emit chartChanged();
}

// ---- 动作定义表 ----
void SfcScene::EditActionsDialog()
{
    QDialog dlg(DialogParent(this));
    dlg.setWindowTitle(tr("动作定义"));
    dlg.resize(560, 420);
    auto* lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(
        tr("动作名与 ST 语句体（挂接步激活时执行；S/R 由限定符决定存储行为）："), &dlg));

    auto* body = new QHBoxLayout;
    auto* list = new QListWidget(&dlg);
    list->setFixedWidth(180);
    auto* edit = new QPlainTextEdit(&dlg);
    edit->setPlaceholderText(tr("// ST 语句序列，如：\nMotor := 1;"));
    body->addWidget(list);
    body->addWidget(edit, 1);
    lay->addLayout(body);

    auto* btns = new QHBoxLayout;
    auto* btnAdd = new QToolButton(&dlg);
    btnAdd->setText(tr("添加"));
    auto* btnRen = new QToolButton(&dlg);
    btnRen->setText(tr("重命名"));
    auto* btnDel = new QToolButton(&dlg);
    btnDel->setText(tr("删除"));
    btns->addWidget(btnAdd);
    btns->addWidget(btnRen);
    btns->addWidget(btnDel);
    btns->addStretch(1);
    lay->addLayout(btns);

    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                    &dlg);
    lay->addWidget(bb);

    // 在局部副本上编辑，确定后一次性提交（登记改名/删除以同步各步挂接）
    std::vector<SfcAction> tmp = m_actions;
    std::map<std::string, std::string> renames;  // 旧名 → 新名
    std::set<std::string> removed;

    auto Reload = [list, edit, &tmp] {
        list->clear();
        for (const auto& a : tmp)
            list->addItem(QString::fromStdString(a.name));
        if (list->count() > 0)
            list->setCurrentRow(0);
        else
            edit->clear();
    };
    Reload();
    connect(list, &QListWidget::currentRowChanged, edit, [list, edit, &tmp] {
        const int r = list->currentRow();
        if (r < 0 || r >= int(tmp.size())) return;
        edit->setPlainText(QString::fromStdString(tmp[size_t(r)].body));
    });
    connect(edit, &QPlainTextEdit::textChanged, list, [list, edit, &tmp] {
        const int r = list->currentRow();
        if (r < 0 || r >= int(tmp.size())) return;
        tmp[size_t(r)].body = edit->toPlainText().toStdString();
    });
    connect(btnAdd, &QToolButton::clicked, this, [&tmp, Reload] {
        auto exists = [&tmp](const std::string& nm) {
            for (const auto& a : tmp)
                if (a.name == nm) return true;
            return false;
        };
        long long n = static_cast<long long>(tmp.size()) + 1;
        while (exists("Action" + std::to_string(n))) ++n;
        tmp.push_back({"Action" + std::to_string(n), ""});
        Reload();
    });
    connect(btnRen, &QToolButton::clicked, this, [this, list, &tmp, &renames] {
        const int r = list->currentRow();
        if (r < 0 || r >= int(tmp.size())) return;
        const std::string oldName = tmp[size_t(r)].name;
        bool ok = false;
        const QString s = QInputDialog::getText(
            DialogParent(this), tr("重命名动作"), tr("新动作名："), QLineEdit::Normal,
            QString::fromStdString(oldName), &ok);
        if (!ok) return;
        const std::string newName = s.trimmed().toStdString();
        if (!QRegularExpression(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"))
                 .match(s.trimmed()).hasMatch()) {
            QMessageBox::warning(DialogParent(this), tr("重命名动作"),
                                 tr("动作名必须是合法标识符。"));
            return;
        }
        for (const auto& a : tmp) {
            if (a.name == newName && a.name != oldName) {
                QMessageBox::warning(DialogParent(this), tr("重命名动作"),
                                     tr("动作名 '%1' 已被使用。").arg(s.trimmed()));
                return;
            }
        }
        tmp[size_t(r)].name = newName;
        renames[oldName] = newName;
        list->item(r)->setText(QString::fromStdString(newName));
    });
    connect(btnDel, &QToolButton::clicked, this, [list, &tmp, &removed, Reload] {
        const int r = list->currentRow();
        if (r < 0 || r >= int(tmp.size())) return;
        removed.insert(tmp[size_t(r)].name);
        tmp.erase(tmp.begin() + r);
        Reload();
    });
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;

    m_actions = tmp;
    // 同步各步挂接的引用（改名/删除后）
    for (SfcStepItem* s : m_steps) {
        auto acts = s->actions();
        bool touched = false;
        for (auto& a : acts) {
            const auto rn = renames.find(a.action);
            if (rn != renames.end()) {
                a.action = rn->second;
                touched = true;
            }
        }
        if (!removed.empty()) {
            std::vector<SfcActionAssoc> kept;
            for (const auto& a : acts) {
                if (removed.count(a.action) == 0)
                    kept.push_back(a);
                else
                    touched = true;
            }
            acts.swap(kept);
        }
        if (touched) s->setActions(acts);
    }
    emit chartChanged();
}

// ============================ 编辑器控件 ============================

SfcEditor::SfcEditor(QWidget* parent) : QWidget(parent)
{
    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->setSpacing(0);

    auto* bar = new QWidget(this);
    bar->setObjectName(QStringLiteral("canvasToolbar"));
    auto* bl = new QHBoxLayout(bar);
    bl->setContentsMargins(8, 6, 8, 6);
    bl->setSpacing(6);

    auto* btnAdd = new QToolButton(bar);
    btnAdd->setText(tr("添加步"));
    btnAdd->setObjectName(QStringLiteral("accentButton"));
    bl->addWidget(btnAdd);
    auto* btnConn = new QToolButton(bar);
    btnConn->setText(tr("连接到…"));
    bl->addWidget(btnConn);
    auto* btnActs = new QToolButton(bar);
    btnActs->setText(tr("动作定义"));
    bl->addWidget(btnActs);
    bl->addSpacing(12);
    auto* btnDel = new QToolButton(bar);
    btnDel->setText(tr("删除选中（Del）"));
    bl->addWidget(btnDel);
    auto* btnAlign = new QToolButton(bar);
    btnAlign->setText(tr("吸附转换"));
    bl->addWidget(btnAlign);
    auto* hint = new QLabel(
        tr("添加步自动带转换 · 连接可实现分支/跳转 · 双击步或转换编辑"), bar);
    hint->setObjectName(QStringLiteral("hintLabel"));
    bl->addStretch(1);
    bl->addWidget(hint);

    lay->addWidget(bar);

    auto* view = new QGraphicsView(new SfcScene(this), this);
    m_scene = qobject_cast<SfcScene*>(view->scene());
    view->setRenderHint(QPainter::Antialiasing);
    view->setDragMode(QGraphicsView::RubberBandDrag);
    view->setFrameShape(QFrame::NoFrame);
    view->installEventFilter(this);  // Del 键删除选中
    lay->addWidget(view, 1);

    connect(btnAdd, &QToolButton::clicked, this,
            [this] { m_scene->AddStepBelow(m_scene->SelectedStep()); });
    connect(btnConn, &QToolButton::clicked, this, [this] {
        SfcStepItem* sel = m_scene->SelectedStep();
        if (sel == nullptr) {
            QMessageBox::information(this, tr("连接"), tr("请先选中一个源步。"));
            return;
        }
        m_scene->ConnectTo(sel);
    });
    connect(btnActs, &QToolButton::clicked, m_scene, &SfcScene::EditActionsDialog);
    connect(btnDel, &QToolButton::clicked, m_scene, &SfcScene::DeleteSelected);
    connect(btnAlign, &QToolButton::clicked, m_scene, &SfcScene::Relayout);
    connect(m_scene, &SfcScene::chartChanged, this, &SfcEditor::contentChanged);
    // 撤销快照：内容每次变化先记录上一状态
    connect(m_scene, &SfcScene::chartChanged, this, [this] { RecordSnapshot(); });
    m_currentSnap = Snapshot();
}

bool SfcEditor::eventFilter(QObject* watched, QEvent* event)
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

void SfcEditor::changeEvent(QEvent* ev)
{
    QWidget::changeEvent(ev);
    // 主题切换（调色板广播）：画布底色/网格按新主题取色并整幅重绘
    if (ev->type() == QEvent::ApplicationPaletteChange && m_scene != nullptr) {
        m_scene->setBackgroundBrush(CanvasBgColor());
        m_scene->update();
    }
}

void SfcEditor::LoadFrom(const ladderapp::SfcChart& c)
{
    m_scene->LoadChart(c);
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

ladderapp::SfcChart SfcEditor::Chart() const
{
    return m_scene->Chart();
}

nlohmann::json SfcEditor::Snapshot() const
{
    return ladderapp::SfcToJson(m_scene->Chart());
}

void SfcEditor::RecordSnapshot()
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

void SfcEditor::ApplySnapshot(const nlohmann::json& snap)
{
    ladderapp::SfcChart ch;
    std::string err;
    if (!ladderapp::SfcFromJson(snap, ch, err))
        return;
    m_loadingSnap = true;
    LoadFrom(ch);
    m_loadingSnap = false;
    emit contentChanged();
}

void SfcEditor::Undo()
{
    if (m_undo.isEmpty())
        return;
    m_redo.append(m_currentSnap);
    m_currentSnap = m_undo.takeLast();
    ApplySnapshot(m_currentSnap);
}

void SfcEditor::Redo()
{
    if (m_redo.isEmpty())
        return;
    m_undo.append(m_currentSnap);
    m_currentSnap = m_redo.takeLast();
    ApplySnapshot(m_currentSnap);
}

void SfcEditor::DeleteSelected()
{
    m_scene->DeleteSelected();
}
