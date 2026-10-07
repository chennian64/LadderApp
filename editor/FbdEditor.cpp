// FBD 图形编辑器实现。画布/图元配色走 EditorSettings（选项→编辑器页可配，
// 默认=原硬编码的 Dark+ 灰阶）；连线为三次贝塞尔。
#include "FbdEditor.h"

#include <QApplication>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QMenu>
#include <QPainterPathStroker>
#include <QGuiApplication>
#include <QHash>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPalette>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSizePolicy>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "ladderapp/iec/FbdModel.hpp"
#include "ladderapp/common/IrModel.hpp"  // ShortestRealText（实型常量的显示文本）
#include "ladderapp/common/TimeText.hpp"  // ParseTimeText（常量节点里的时长字面量）

#include "EditorWindow.h"  // EditorWindow::eventFilter（画布页快捷键转发）
#include "AppIcons.h"      // 右键菜单图标
#include "HintLabel.h"     // 可缩的提示行（长提示不该顶高本页最小宽度）
#include "StEditor.h"      // StEditor（焦点判据里的文本页；复合控件）
#include "ldmicro.h"       // StCallPouInfo
#include "maincontrols.h"  // EditorServices：可调用目录 + 输入助手跨 DLL 出口

namespace {

using namespace ladderapp::EditorSettings;   // Canvas::Color / Canvas 角色枚举

// 文件内简写：FBD 画布组按角色取当前主题色（匿名空间的函数在本文件所有
// 成员函数定义里都可见，含 FbdBaseItem/FbdScene 的类外定义）
QColor FbdCanvasColor(int role)
{
    return ladderapp::EditorSettings::Canvas::Color(
        ladderapp::EditorSettings::Canvas::Fbd, role);
}

// 块类目颜色（选项→编辑器→FBD 的四个类别强调色）
QColor BlockColor(const QString& type)
{
    static const char* boolOps[] = {"AND", "OR", "XOR", "NOT"};
    static const char* arith[] = {"ADD", "SUB", "MUL", "DIV", "MOD", "MOVE"};
    static const char* cmp[] = {"EQ", "NE", "GT", "LT", "GE", "LE"};
    for (const char* t : boolOps)
        if (type == t) return Canvas::Color(Canvas::Fbd, Canvas::FbdAccentBool);
    for (const char* t : arith)
        if (type == t) return Canvas::Color(Canvas::Fbd, Canvas::FbdAccentArith);
    for (const char* t : cmp)
        if (type == t) return Canvas::Color(Canvas::Fbd, Canvas::FbdAccentCmp);
    return Canvas::Color(Canvas::Fbd, Canvas::FbdAccentOther);  // 定时器/计数器/边沿
}

// ---- 画布/节点配色：EditorSettings 画布组供值（深浅主题各一套）----
// paint 在每次重绘时取色：设置变更经 EditorSettings 监听器（ApplyCanvasSettings）
// 触发全量重绘换装，主题切换则经 PaletteChange 走同一条路。类目强调色
// （BlockColor）深浅主题共用同一默认。
bool CanvasDark()
{
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}
QColor CanvasBgColor()    { return Canvas::Color(Canvas::Fbd, Canvas::FbdBg); }
QColor CanvasGridColor()  { return Canvas::Color(Canvas::Fbd, Canvas::FbdGrid); }
QColor NodeBodyColor()    { return Canvas::Color(Canvas::Fbd, Canvas::FbdBody); }
QColor NodePinNameColor() { return Canvas::Color(Canvas::Fbd, Canvas::FbdPinName); }
QColor NodeLabelColor()   { return Canvas::Color(Canvas::Fbd, Canvas::FbdLabel); }
QColor NodeVarBodyColor() { return Canvas::Color(Canvas::Fbd, Canvas::FbdVarBody); }
QColor NodeSelColor()     { return Canvas::Color(Canvas::Fbd, Canvas::FbdSel); }
QColor NodeTextColor()    { return Canvas::Color(Canvas::Fbd, Canvas::FbdText); }
QColor DragLineColor()    { return Canvas::Color(Canvas::Fbd, Canvas::FbdDragLine); }

constexpr qreal kRowH = 22.0;
constexpr qreal kHeaderH = 22.0;
constexpr qreal kPinR = 4.0;
constexpr qreal kNodeH = 28.0;      // var/out 图元单行高度
constexpr qreal kLiveH = 15.0;      // 运行值芯片那一行

// 在线运行值芯片的配色（与调试表/变量表的在线态同一套：绿底深字）
// 芯片描边是 1px 细节，未开放配置，仍按主题内定
QColor LiveChipBg()    { return Canvas::Color(Canvas::Fbd, Canvas::FbdChipBg); }
QColor LiveChipBorder(){ return CanvasDark() ? QColor(0x3f, 0x8a, 0x55) : QColor(0x2f, 0x8a, 0x4a); }
QColor LiveChipText()  { return Canvas::Color(Canvas::Fbd, Canvas::FbdChipText); }

// var/out 的高度：单行；有运行值芯片时多一行。芯片画在名字下方。
static qreal NodeHeight(bool hasLive)
{
    return hasLive ? kNodeH + kLiveH : kNodeH;
}

const QRegularExpression kIdent(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));

} // namespace

// ==================== 块类型的引脚解析（内建块 / POU 块） ====================
//
// 编译器的引脚规则在 FbdModel::FbdPinsFromIface（与编辑器共用，见该函数注释）。
// 这里只负责把"blockType 字符串"落到一份具体的引脚表：先查 21 个内建块，再查
// 可调用目录（EditorServices 那份，由 EditorWindow::refreshStSupport 注入），
// 目录里没有就按 2 进 1 出兜底 —— 画布宁可画歪也不要让节点凭空消失，
// 编译器会点名报"未知功能块类型"或"引脚号越界"。
FbdBlockPins FbdResolveBlockPins(const std::string& blockType)
{
    FbdBlockPins r;
    if (ladderapp::FbdFindBlock(blockType) != nullptr)
        return r;   // 内建块：引脚名直接取 FbdInputPins/FbdOutputPins
    if (blockType.empty())
        return r;
    r.isPou = true;
    const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
    for (const auto& e : cat) {
        if (!e.name.compare(QString::fromStdString(blockType), Qt::CaseInsensitive))
            continue;
        if (e.isFunctionBlock) {
            // FB：输入侧 = VAR_INPUT + VAR_IN_OUT，输出侧 = VAR_OUTPUT + VAR_IN_OUT。
            // 目录条目只给了 inputs/outputs/inOuts 任一为空时退回 params 按段归类
            // （老注入路径只填 params，见 insertassistant.cpp showDetail 的同法兜底）。
            std::vector<std::string> in, out, io;
            for (const auto& n : e.inputs) in.push_back(n.toStdString());
            for (const auto& n : e.outputs) out.push_back(n.toStdString());
            for (const auto& n : e.inOuts) io.push_back(n.toStdString());
            if (e.params.isEmpty() && (e.inputs.isEmpty() || e.outputs.isEmpty())) {
                for (const auto& q : e.params) {
                    if (q.dir == QLatin1String("VAR_INPUT")) in.push_back(q.name.toStdString());
                    else if (q.dir == QLatin1String("VAR_OUTPUT")) out.push_back(q.name.toStdString());
                    else io.push_back(q.name.toStdString());
                }
            }
            const auto pins = FbdPinsFromIface(in, out, io, {}, false);
            r.in = pins.in;
            r.out = pins.out;
        } else {
            // FUNCTION：形参域 = inputs（目录已把 VAR 声明都收进 inputs），
            // 返回值 = outputs 的唯一元素（refreshStSupport 按 IEC 惯例填）。
            std::vector<std::string> in, out;
            for (const auto& n : e.inputs) in.push_back(n.toStdString());
            for (const auto& n : e.outputs) out.push_back(n.toStdString());
            const auto pins = FbdPinsFromIface(in, {}, {},
                                                 out.empty() ? std::string()
                                                             : out.front(),
                                                 true);
            r.in = pins.in;
            r.out = pins.out;
        }
        r.ok = true;
        return r;
    }
    return r;   // isPou=true 但 ok=false：目录里还没有这个 POU 的签名
}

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
    // 吸附开着时把拖动落点取整到网格。放在 itemChange 里而不是 mouseMoveEvent：
    // 这样撤销/重做回放、AutoLayout 置坐标、程序化 setPos 走的都是同一条规则，
    // 不会出现"手动拖的吸附、程序摆的不吸附"。
    if (change == ItemPositionChange && m_scene != nullptr && m_scene->snap()) {
        const QPointF snapped = m_scene->SnapPos(value.toPointF());
        if (snapped != value.toPointF()) return snapped;
    }
    if (change == ItemPositionHasChanged && m_scene != nullptr) {
        m_scene->RebuildEdges();
        emit m_scene->graphChanged();
    }
    return QGraphicsObject::itemChange(change, value);
}

// F7 诊断红框。选中态（蓝/白）与错误态（红）同时存在时以红优先 —— 诊断
// 期间用户大概率正选中着那个节点，不能让选中色把红框盖掉。
QColor FbdBaseItem::ErrorColor()
{
    return FbdCanvasColor(Canvas::FbdError);
}

void FbdBaseItem::setHasError(bool on)
{
    if (m_hasError == on) return;
    m_hasError = on;
    // 描边是缓存进离屏位图的：不丢弃缓存的话，红框要等下次 invalidate 才出现
    const QGraphicsItem::CacheMode m = cacheMode();
    setCacheMode(QGraphicsItem::NoCache);
    setCacheMode(m);
    update();
}

// ============================ FbdBlockItem ============================

FbdBlockItem::FbdBlockItem(FbdScene* scene, const FbdNode& n)
    : FbdBaseItem(scene, QString::fromStdString(n.id))
{
    m_type = QString::fromStdString(n.blockType);
    m_label = QString::fromStdString(n.label);
    m_hideUnused = n.hideUnused;   // "隐藏未使用参数"随节点落盘（见 FbdNode 注释）
    const FbdBlockInfo* b = FbdFindBlock(n.blockType);
    m_pins = FbdResolveBlockPins(n.blockType);
    if (m_pins.isPou && m_pins.ok) {
        m_in = int(m_pins.in.size());
        m_out = int(m_pins.out.size());
    } else {
        m_in = b ? b->inputs : 2;
        m_out = b ? b->outputs : 1;
    }
    // 有状态判据与 FbdCompiler 那条 hasState 同源：6 个内建有状态块，或目录里的
    // FUNCTION_BLOCK（FB 成员按 <实例>_<成员> 持有状态）。FUNCTION 无状态，
    // 不需要实例名 —— 编译器会给它一个自动名。
    m_hasState = b != nullptr &&
                 (b->type == std::string("TON") || b->type == std::string("TOF") ||
                  b->type == std::string("CTU") || b->type == std::string("CTD") ||
                  b->type == std::string("R_TRIG") || b->type == std::string("F_TRIG"));
    if (!m_hasState && m_pins.isPou && m_pins.ok) {
        const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
        for (const auto& e : cat)
            if (!e.name.compare(m_type, Qt::CaseInsensitive))
                m_hasState = e.isFunctionBlock;
    }
    m_w = qMax<qreal>(110, 46 + QFontMetricsF(QGuiApplication::font())
                                  .horizontalAdvance(m_type) * 1.4);
    setPos(n.x, n.y);
    QString tip = m_type;
    if (m_label.isEmpty() && m_hasState)
        tip += tr("（未命名实例）");
    else if (!m_label.isEmpty())
        tip += QStringLiteral(" — ") + m_label;
    if (m_pins.isPou && !m_pins.ok)
        tip += tr("\n（可调用目录里还没有这个 POU 的签名：引脚按 2 进 1 出 画，"
                  "F8 编译会点名报错）");
    if (m_pins.isPou)
        tip += tr("\n双击编辑源码 · 右键更多操作（更新参数 / 隐藏未使用参数）");
    setToolTip(tip);
}

void FbdBlockItem::setLabel(const QString& l)
{
    m_label = l;
    setToolTip(m_type + (m_label.isEmpty() ? QString() : QStringLiteral(" — ") + m_label));
    update();
}

// ---- "隐藏未使用参数"：只画有连线的引脚 ----
//
// 可见引脚号序列：关闭时恒等于全量 0..n-1；开启时取"有连线的引脚"按号排序
// （连线状态由场景在每次连线变化时经 SetConnectedPins 下发）。引脚号（模型
// 索引）与显示行的换算只在显示层做 —— 连线与编译器都按引脚号存取，行为不变。
std::vector<int> FbdBlockItem::VisiblePins(bool output) const
{
    const int count = output ? m_out : m_in;
    if (!m_hideUnused) {
        std::vector<int> all(count);
        for (int i = 0; i < count; ++i) all[i] = i;
        return all;
    }
    const QSet<int>& conn = output ? m_connOut : m_connIn;
    std::vector<int> vis(conn.cbegin(), conn.cend());
    std::sort(vis.begin(), vis.end());
    // 引脚号越界的连线（更新参数前的旧连线）不算可见，也不能把行号算丢
    vis.erase(std::remove_if(vis.begin(), vis.end(),
                             [count](int i) { return i < 0 || i >= count; }),
              vis.end());
    return vis;
}

int FbdBlockItem::VisibleRow(bool output, int idx) const
{
    const std::vector<int> vis = VisiblePins(output);
    const auto it = std::find(vis.begin(), vis.end(), idx);
    return it != vis.end() ? int(it - vis.begin()) : -1;
}

void FbdBlockItem::SetHideUnused(bool on)
{
    if (m_hideUnused == on) return;
    m_hideUnused = on;
    prepareGeometryChange();   // 行数变了：包围盒/连线端点都要重算
    update();
    if (m_scene != nullptr) m_scene->RebuildEdges();
}

void FbdBlockItem::SetConnectedPins(const QSet<int>& inPins, const QSet<int>& outPins)
{
    if (!m_hideUnused) {
        m_connIn = inPins;   // 记住即可：开启开关那一刻就要用
        m_connOut = outPins;
        return;
    }
    const std::vector<int> wasIn = VisiblePins(false);
    const std::vector<int> wasOut = VisiblePins(true);
    m_connIn = inPins;
    m_connOut = outPins;
    const std::vector<int> nowIn = VisiblePins(false);
    const std::vector<int> nowOut = VisiblePins(true);
    if (wasIn != nowIn || wasOut != nowOut) {
        prepareGeometryChange();
        update();
        // 不在这里调 RebuildEdges：调用方（updateEdgePaths）紧接着就会重算全部
        // 连线路径，再进一遍会无限递归
    }
}

// 更新参数：用户改过被调 POU 的接口后，按可调用目录重解析一次签名。
// 只有引脚数变了才需要调用方清理越界连线 —— 目录里查不到（ok=false）不动，
// 避免一次目录抖动把画布画成兜底形态。
bool FbdBlockItem::ReloadPins()
{
    if (!m_pins.isPou) return false;
    const FbdBlockPins fresh = FbdResolveBlockPins(m_type.toStdString());
    if (!fresh.ok) return false;
    const int oldIn = m_in, oldOut = m_out;
    m_pins = fresh;
    m_in = int(m_pins.in.size());
    m_out = int(m_pins.out.size());
    // 有状态判据与构造函数同一条：目录里的 FUNCTION_BLOCK 要实例名
    m_hasState = false;
    const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
    for (const auto& e : cat)
        if (!e.name.compare(m_type, Qt::CaseInsensitive)) m_hasState = e.isFunctionBlock;
    m_w = qMax<qreal>(110, 46 + QFontMetricsF(QGuiApplication::font())
                                  .horizontalAdvance(m_type) * 1.4);
    prepareGeometryChange();
    update();
    if (m_scene != nullptr) m_scene->RebuildEdges();
    return m_in != oldIn || m_out != oldOut;
}

// 实例名行：块底边额外留一行放它 —— 原来硬贴在最下面一行引脚名上，
// 多引脚的块（TON 的 PT/ET、CTU 的 CV）看着就像"PT 和实例名糊在一起"。
constexpr qreal kLabelH = 15.0;

QRectF FbdBlockItem::boundingRect() const
{
    // 隐藏未使用参数时按可见行数算高（全藏起来就只剩标题带 + 实例名行）
    const int rows = m_hideUnused
                         ? qMax<int>(VisiblePins(false).size(), VisiblePins(true).size())
                         : qMax(m_in, m_out);
    return QRectF(0, 0, m_w, kHeaderH + rows * kRowH + (m_label.isEmpty() ? 4 : kLabelH));
}

void FbdBlockItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    const QColor accent = BlockColor(m_type);

    p->setRenderHint(QPainter::Antialiasing);
    // 描边三态：诊断红 > 选中色 > 类目色（见 FbdBaseItem::ErrorColor 的说明）
    p->setPen(QPen(hasError() ? ErrorColor() : (isSelected() ? NodeSelColor() : accent),
                   hasError() ? 3 : (isSelected() ? 2 : 1)));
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

    // 引脚与引脚名。POU 块取引签名推出的名字，内建块取块库；两者都没有就退回
    // 序号（目录缺签名时的兜底画法，见构造函数）。隐藏未使用参数时只画有连线
    // 的引脚（VisiblePins 给的是引脚号，行号由 VisibleRow 换算）。
    const auto inNames = m_pins.isPou && m_pins.ok
                             ? m_pins.in
                             : FbdInputPins(m_type.toStdString());
    const auto outNames = m_pins.isPou && m_pins.ok
                              ? m_pins.out
                              : FbdOutputPins(m_type.toStdString());
    const auto drawPins = [&](bool output) {
        const std::vector<int> vis = VisiblePins(output);
        const auto& names = output ? outNames : inNames;
        for (int idx : vis) {
            const QPointF c = PinPos(output, idx);
            p->setBrush(output ? Canvas::Color(Canvas::Fbd, Canvas::FbdAccentArith)
                               : Canvas::Color(Canvas::Fbd, Canvas::FbdAccentBool));
            p->setPen(Qt::NoPen);
            p->drawEllipse(c, kPinR, kPinR);
            p->setPen(NodePinNameColor());
            const QString nm = idx < int(names.size())
                                   ? QString::fromStdString(names[idx])
                                   : QString::number(idx);
            p->drawText(QRectF(output ? c.x() - 68 : c.x() + 8,
                               r.top() + kHeaderH + VisibleRow(output, idx) * kRowH,
                               60, kRowH),
                        Qt::AlignVCenter | (output ? Qt::AlignRight : Qt::AlignLeft), nm);
        }
    };
    drawPins(false);
    drawPins(true);
    // 实例名：单独占底部一行（boundingRect 已为它留出行高，见 kLabelH）
    if (!m_label.isEmpty()) {
        p->setPen(NodeLabelColor());
        p->drawText(QRectF(r.left() + 6, r.bottom() - kLabelH - 1, r.width() - 12, kLabelH),
                    Qt::AlignLeft | Qt::AlignVCenter, m_label);
    }
}

QPointF FbdBlockItem::PinPos(bool output, int idx) const
{
    const QRectF r = boundingRect();
    const int row = VisibleRow(output, idx);
    // 被隐藏的引脚没有自己的行：钉在标题带中线，调用方（HitPin/画布枚举）不会
    // 把它当真引脚用 —— 有连线时引脚必然可见（掩码就是连线表推出来的）
    if (row < 0)
        return QPointF(output ? r.right() : r.left(), r.top() + kHeaderH / 2);
    const qreal y = r.top() + kHeaderH + row * kRowH + kRowH / 2;
    return output ? QPointF(r.right(), y) : QPointF(r.left(), y);
}

int FbdBlockItem::PinCount(bool output) const { return output ? m_out : m_in; }

// 隐藏模式下被藏起来的引脚不参与命中（点不出连线、拖不成端点），否则那些
// 引脚全挤在兜底坐标上，命中区互相重叠
int FbdBlockItem::HitPin(const QPointF& scenePos, bool* output) const
{
    const QPointF local = mapFromScene(scenePos);
    for (int out = 0; out < 2; ++out) {
        for (int idx : VisiblePins(out == 1)) {
            const QPointF p = PinPos(out == 1, idx);
            if (QLineF(p, local).length() <= 9.0) {
                if (output) *output = out == 1;
                return idx;
            }
        }
    }
    return -1;
}

// 无状态块的属性对话框：不再是只读信息框了 —— 列出真实引脚表（内建块取块库、
// POU 块取签名），顺手把"这个块要连线"说清楚。返回 false：没有可改的东西。
bool FbdBlockItem::EditProperties(QWidget* parent)
{
    if (m_hasState) {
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
        if (t == m_label) return false;
        // 场景负责唯一性：重名它会**拒绝**改动并返回 false，如实告诉用户，
        // 不能让对话框关掉了却没改名（原来这里无条件 return true）。
        if (!m_scene->RenameInstance(this, t)) {
            QMessageBox::warning(parent, tr("实例名"),
                                 tr("实例名 “%1” 已被画布上另一个块占用，未改名。").arg(t));
            return false;
        }
        return true;
    }

    // 引脚名（内建块 / POU 块各有来源）
    const auto inNames = m_pins.isPou && m_pins.ok
                             ? m_pins.in
                             : FbdInputPins(m_type.toStdString());
    const auto outNames = m_pins.isPou && m_pins.ok
                              ? m_pins.out
                              : FbdOutputPins(m_type.toStdString());
    QStringList lines;
    lines << tr("块类型：%1%2").arg(m_type,
                                   m_pins.isPou ? tr("（POU 块）") : QString());
    auto pinLine = [&](const QString& dir, int count,
                       const std::vector<std::string>& names) {
        QStringList ns;
        for (int i = 0; i < count; ++i)
            ns << (i < int(names.size()) ? QString::fromStdString(names[i])
                                         : QString::number(i));
        lines << tr("%1 %2 个：%3").arg(dir).arg(count).arg(ns.join(QStringLiteral(", ")));
    };
    pinLine(tr("输入"), m_in, inNames);
    pinLine(tr("输出"), m_out, outNames);
    lines << tr("该类型块无实例状态，无需属性。");
    if (m_pins.isPou && !m_pins.ok) {
        lines << tr("可调用目录里还没有这个 POU 的签名，上面的引脚是按 2 进 1 出 "
                    "画的；F8 编译会点名报错。");
    }
    QMessageBox::information(parent, m_type, lines.join(QLatin1Char('\n')));
    return false;
}

// ==================== 整图复制/粘贴 ====================
//
// 取"选中节点 + 它们之间的连线"这个子图。只复制节点会粘出一堆悬空线，
// 比不复制更难收拾；连线两端都必须被选中才带上（半选中的那条留在原图）。
bool FbdScene::CollectSelection(FbdGraph* out, QPointF* minPos) const
{
    QSet<QString> picked;
    for (const FbdBaseItem* it : m_items)
        if (it->isSelected()) picked.insert(it->id());
    if (picked.isEmpty()) return false;

    out->nodes.clear();
    out->edges.clear();
    double x0 = 0, y0 = 0;
    bool first = true;
    for (const FbdBaseItem* it : m_items) {
        if (!it->isSelected()) continue;
        FbdNode n;
        n.id = it->id().toStdString();
        n.kind = it->kind().toStdString();
        n.x = it->pos().x();
        n.y = it->pos().y();
        if (auto* b = qobject_cast<const FbdBlockItem*>(it)) {
            n.blockType = b->blockType().toStdString();
            n.label = b->label().toStdString();
            n.hideUnused = b->IsHideUnused();
        } else if (auto* v = qobject_cast<const FbdVarItem*>(it)) {
            n.label = v->name().toStdString();
        } else if (auto* c = qobject_cast<const FbdConstItem*>(it)) {
            n.value = c->value();
            n.realValue = c->realValue();
            n.isReal = c->isReal();
            n.litText = c->litText().toStdString();
        } else if (auto* o = qobject_cast<const FbdOutItem*>(it)) {
            n.label = o->name().toStdString();
        }
        out->nodes.push_back(std::move(n));
        if (first) {
            x0 = it->pos().x();
            y0 = it->pos().y();
            first = false;
        } else {
            x0 = qMin(x0, it->pos().x());
            y0 = qMin(y0, it->pos().y());
        }
    }
    for (const FbdEdgeItem* ei : m_edges) {
        if (!picked.contains(QString::fromStdString(ei->edge().from))) continue;
        if (!picked.contains(QString::fromStdString(ei->edge().to))) continue;
        out->edges.push_back(ei->edge());
    }
    *minPos = QPointF(x0, y0);
    return true;
}

// 子图落地：id 全部重新分配（直接沿用会与画布上现有节点撞 id，模型就废了），
// 坐标按 minPos 平移到落点。新节点全部选中，便于接着拖动或再复制。
void FbdScene::PasteSubGraph(const FbdGraph& sub, const QPointF& dropAt)
{
    if (sub.nodes.empty()) return;
    // 找现有最大序号，后续 id 从它往后发（InsertAt 用的是同一个约定）
    long long maxN = 0;
    for (const FbdBaseItem* it : m_items) {
        const QString idn = it->id().mid(1);
        bool ok = false;
        const long long v = idn.toLongLong(&ok);
        if (ok) maxN = qMax(maxN, v);
    }
    double x0 = 0, y0 = 0;
    bool first = true;
    for (const auto& n : sub.nodes) {
        if (first) {
            x0 = n.x;
            y0 = n.y;
            first = false;
        }
    }

    clearSelection();
    QHash<QString, QString> idMap;   // 旧 id -> 新 id
    for (const auto& n : sub.nodes) {
        FbdNode c = n;
        ++maxN;
        idMap.insert(QString::fromStdString(n.id),
                     QStringLiteral("n") + QString::number(maxN));
        c.id = ("n" + std::to_string(maxN));
        c.x = n.x - x0 + dropAt.x();
        c.y = n.y - y0 + dropAt.y();

        FbdBaseItem* it = nullptr;
        if (c.kind == "block") it = new FbdBlockItem(this, c);
        else if (c.kind == "var") it = new FbdVarItem(this, c);
        else if (c.kind == "const") it = new FbdConstItem(this, c);
        else if (c.kind == "out") it = new FbdOutItem(this, c);
        if (it == nullptr) continue;
        m_items.append(it);
        addItem(it);
        it->setSelected(true);
    }
    for (const auto& e : sub.edges) {
        const QString from = idMap.value(QString::fromStdString(e.from));
        const QString to = idMap.value(QString::fromStdString(e.to));
        if (from.isEmpty() || to.isEmpty()) continue;   // 端点没落地：这条边丢弃
        FbdEdge ne;
        ne.from = from.toStdString();
        ne.fromPin = e.fromPin;
        ne.to = to.toStdString();
        ne.toPin = e.toPin;
        addEdgeItem(ne);
    }
    updateEdgePaths();
    emitChanged();
}

// ============================ Var / Const / Out ============================

// 运行值芯片：绿底圆角小标签，画在名字下方一行。CODESYS 在线式。
static void DrawLiveChip(QPainter* p, const QRectF& node, const QString& text)
{
    if (text.isEmpty()) return;
    const QFontMetricsF fm(p->font());
    // 小一号字：芯片是辅助信息，不该和变量名抢视觉权重
    QFont f = p->font();
    f.setPointSizeF(qMax(6.0, f.pointSizeF() - 2.0));
    const qreal w = qMin<qreal>(fm.horizontalAdvance(text) + 10.0, node.width() - 12.0);
    QRectF chip(node.left() + 6, node.top() + kNodeH - 3.0, w, kLiveH - 2.0);
    p->save();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(LiveChipBorder(), 1));
    p->setBrush(LiveChipBg());
    p->drawRoundedRect(chip, 3, 3);
    p->setFont(f);
    p->setPen(LiveChipText());
    // 文字按可用宽度截断（长串/长数值不撑破节点）
    p->drawText(chip.adjusted(4, 0, -4, 0), Qt::AlignVCenter,
                fm.elidedText(text, Qt::ElideRight, int(chip.width() - 8)));
    p->restore();
}

// 芯片的增删会让节点变高/变矮：先通知场景（它要重算连线端点），再重画。
// 高度变了必须 prepareGeometryChange：自定义 boundingRect 的图元在改尺寸前
// 不通知，场景索引里的旧包围盒就留着，连线端点与命中检测都会偏。
// QGraphicsItem 没有 updateGeometry（那是 QWidget 的），别照抄 QWidget 的写法。
void FbdVarItem::setLive(const QString& text)
{
    if (m_live == text) return;
    prepareGeometryChange();
    m_live = text;
    update();
    if (m_scene != nullptr) m_scene->RebuildEdges();
}

// 节点宽度：芯片文本太长时不撑破边界盒 —— 宁可画窄、让 drawText 截断，
// 也不能让包围盒比画出来的还大（否则命中区偏大、连线端点错位）。
static qreal NodeWidthFor(const QString& live)
{
    if (live.isEmpty()) return 96.0;
    const QFontMetricsF fm(QGuiApplication::font());
    return qBound<qreal>(96.0, fm.horizontalAdvance(live) + 26.0, 200.0);
}

qreal FbdVarItem::Height() const { return NodeHeight(!m_live.isEmpty()); }
QRectF FbdVarItem::boundingRect() const { return QRectF(0, 0, NodeWidthFor(m_live), Height()); }

void FbdVarItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(hasError() ? ErrorColor() : (isSelected() ? NodeSelColor()
                                                              : Canvas::Color(Canvas::Fbd, Canvas::FbdAccentBool)),
                   hasError() ? 3 : (isSelected() ? 2 : 1)));
    p->setBrush(NodeVarBodyColor());
    p->drawRoundedRect(r, 6, 6);
    p->setPen(NodeTextColor());
    // 名字占上面一行（有芯片时只占上半格，避免和芯片挤在一起）
    const QRectF nameRow(0, 0, r.width(), hasLive() ? kNodeH : r.height());
    p->drawText(nameRow.adjusted(8, 0, -14, 0), Qt::AlignVCenter, m_name);
    // 未声明变量：名字底下红色波浪线（画在文字之上，避免被节点描边压住）
    if (m_undeclared) {
        p->save();
        p->setPen(QPen(UndeclaredColor(), 1.4));
        const QRectF tr = nameRow.adjusted(8, 0, -14, 0);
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
    DrawLiveChip(p, r, m_live);
    p->setBrush(Canvas::Color(Canvas::Fbd, Canvas::FbdAccentArith));
    p->setPen(Qt::NoPen);
    const QPointF c = PinPos(true, 0);
    p->drawEllipse(c, kPinR, kPinR);
}

QPointF FbdVarItem::PinPos(bool output, int) const
{
    // 输出引脚跟着节点高度走（芯片让节点变高时连线不会脱节）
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

// 常量节点的显示文本：整数原样；实型用最短往返文本（1.5 而不是 1.500000），
// 与在线监视表的实型显示同一条（ShortestRealText）。
// 时长字面量（T#2s）按**原文**显示：TIME 引脚要的就是标准格式，换成毫秒数字反而
// 看不出写的是秒还是毫秒。
static QString ConstText(long long iv, bool isReal, double rv, const QString& lit)
{
    if (!lit.isEmpty()) return lit;
    return isReal ? QString::fromStdString(ladderapp::ShortestRealText(rv))
                  : QString::number(iv);
}

void FbdConstItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(hasError() ? ErrorColor() : (isSelected() ? NodeSelColor()
                                                              : QColor(0x8a, 0x8a, 0x8a)),
                   hasError() ? 3 : (isSelected() ? 2 : 1)));
    p->setBrush(CanvasDark() ? QColor(0x26, 0x26, 0x26) : QColor(0xf6, 0xf4, 0xec));
    p->drawRoundedRect(r, 6, 6);
    p->setPen(CanvasDark() ? QColor(0xb5, 0xce, 0xa8) : QColor(0x1a, 0x7f, 0x37));
    p->drawText(r.adjusted(6, 0, -14, 0), Qt::AlignVCenter,
                ConstText(m_value, m_isReal, m_realValue, m_litText));
    p->setBrush(Canvas::Color(Canvas::Fbd, Canvas::FbdAccentArith));
    p->setPen(Qt::NoPen);
    const QPointF c = PinPos(true, 0);
    p->drawEllipse(c, kPinR, kPinR);
}

QPointF FbdConstItem::PinPos(bool output, int) const
{
    return output ? QPointF(boundingRect().right(), boundingRect().center().y())
                  : QPointF();
}

// 常量值：模型是 long long（编译器按 int64 算）或 double（REAL/LREAL 字面量），
// 原来用 getInt 限在 int32 —— 超出 2147483647 的字面量在对话框里根本填不进去。
// 自己收文本：先按整数试（base 0，认 0x / 0b / 0 前缀，与解释器解析字面量的
// 口径一致，见 IrInterpreter.cpp 的 ST_TO_INT 注释），不成立再按实型试（含
// 小数/指数）—— 顺序不能反，"5" 必须先落整数，否则纯数字一敲就变成实型常量，
// 下游整型块会因"实型值写非实型目标"被编译器拒掉。
bool FbdConstItem::EditProperties(QWidget* parent)
{
    bool ok = false;
    const QString s = QInputDialog::getText(
        parent, tr("常量"), tr("常量值："), QLineEdit::Normal,
        ConstText(m_value, m_isReal, m_realValue, m_litText), &ok);
    if (!ok) return false;
    const QString t = s.trimmed();
    // 去掉 IEC 的数字分隔符（1_000_000）再解析
    QString plain = t;
    plain.remove(QLatin1Char('_'));
    if (plain.isEmpty()) {
        QMessageBox::warning(parent, tr("常量"), tr("“%1” 不是合法数值。").arg(t));
        return false;
    }
    // 时长字面量（T#2s / TIME#200ms）：存原文、按原文显示，编译期换算成毫秒
    //（本运行时的 TIME 口径就是毫秒）。TIME 引脚（内部 TON/TOF 的 PT、库里 FB 的
    // TIME 形参）写标准格式即可 —— 与 CODESYS 的画布写法一致。
    if (plain.contains(QLatin1Char('#'))) {
        long long ms = 0;
        std::string why;
        if (!ladderapp::ParseTimeText(ladderapp::TimeKind::Time, plain.toStdString(), &ms,
                                      &why)) {
            QMessageBox::warning(parent, tr("常量"),
                                 tr("“%1” 不是合法的时间字面量：%2\n"
                                    "标准写法如 T#2s / T#200ms / T#1.5s。")
                                     .arg(t, QString::fromStdString(why)));
            return false;
        }
        if (m_litText == plain) return false;
        m_litText = plain;
        m_value = ms;         // 毫秒等值（若被当数值读，值与字面量同义）
        m_realValue = 0.0;
        m_isReal = false;
        update();
        return true;
    }
    m_litText.clear();        // 改成普通数值：时长字面量让位
    bool numOk = false;
    const qlonglong v = plain.toLongLong(&numOk, 0);   // base 0：认 0x / 0b / 0 前缀
    if (numOk) {
        if (!m_isReal && v == m_value && m_litText.isEmpty()) return false;
        m_value = v;
        m_realValue = 0.0;
        m_isReal = false;
        update();
        return true;
    }
    bool dOk = false;
    const double d = plain.toDouble(&dOk);
    if (!dOk) {
        QMessageBox::warning(parent, tr("常量"),
                             tr("“%1” 不是合法数值（整数或 REAL 字面量）。").arg(t));
        return false;
    }
    if (m_isReal && d == m_realValue) return false;
    m_realValue = d;
    m_value = 0;
    m_isReal = true;
    update();
    return true;
}

void FbdOutItem::setLive(const QString& text)
{
    if (m_live == text) return;
    prepareGeometryChange();   // 见 FbdVarItem::setLive 的说明
    m_live = text;
    update();
    if (m_scene != nullptr) m_scene->RebuildEdges();
}

qreal FbdOutItem::Height() const { return NodeHeight(!m_live.isEmpty()); }
QRectF FbdOutItem::boundingRect() const { return QRectF(0, 0, NodeWidthFor(m_live), Height()); }

void FbdOutItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    p->setRenderHint(QPainter::Antialiasing);
    p->setPen(QPen(hasError() ? ErrorColor() : (isSelected() ? NodeSelColor()
                                                              : Canvas::Color(Canvas::Fbd, Canvas::FbdAccentCmp)),
                   hasError() ? 3 : (isSelected() ? 2 : 1)));
    p->setBrush(CanvasDark() ? QColor(0x2e, 0x26, 0x1e) : QColor(0xfa, 0xf3, 0xe4));
    p->drawRoundedRect(r, 6, 6);
    p->setPen(NodeTextColor());
    const QRectF nameRow(0, 0, r.width(), hasLive() ? kNodeH : r.height());
    p->drawText(nameRow.adjusted(14, 0, -8, 0), Qt::AlignVCenter, m_name);
    if (m_undeclared) {
        p->save();
        p->setPen(QPen(UndeclaredColor(), 1.4));
        const QRectF tr = nameRow.adjusted(14, 0, -8, 0);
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
    DrawLiveChip(p, r, m_live);
    p->setBrush(Canvas::Color(Canvas::Fbd, Canvas::FbdAccentBool));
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
    // 步长取自 FbdEditor::SnapStep()：网格画 24、吸附也按 24，两处各写一个
    // 字面量的话改了一处就会出现"看着在网格上、实际没吸附"
    const int step = static_cast<int>(FbdEditor::SnapStep());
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
    // 瓦片要按"一个场景单位 = 多少**设备**像素"来栅格化：视图缩放（transform.m11）
    // 也要算进去。只取 devicePixelRatioF 的话，放大后网格线被拉糊（与 SFC 页同一口径，
    // 那边注释里记着同一个坑）。
    const auto vs = views();
    qreal scale = 1.0;
    qreal dpr = qApp->devicePixelRatio();
    if (!vs.isEmpty()) {
        scale = vs.first()->transform().m11();
        dpr = vs.first()->devicePixelRatioF();
    }
    return qMax<qreal>(scale * dpr, 1.0);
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

// F7 诊断标红：出错节点 id -> 红框。id 不在画布上（手改工程文件删过节点）
// 就跳过，不报错 —— 诊断标红是辅助显示，不该反过来制造一条新错误。
void FbdScene::setNodeErrors(const QStringList& elementIds)
{
    m_errorIds = elementIds;
    for (FbdBaseItem* it : m_items)
        it->setHasError(elementIds.contains(it->id()));
}

// F7 诊断双击定位：选中该节点并滚到视野中央（与 SFC 的 HighlightElement 同口径）
void FbdScene::HighlightElement(const QString& elementId)
{
    if (elementId.isEmpty()) return;
    FbdBaseItem* hit = itemById(elementId);
    if (hit == nullptr) return;
    clearSelection();
    hit->setSelected(true);
    if (!views().isEmpty()) {
        views().first()->centerOn(hit);
        views().first()->ensureVisible(hit, 80, 80);
    }
}

// 按吸附开关把场景坐标取整。吸附关时**原样返回**：网格只是背景装饰，
// 用户手摆的位置被偷偷挪到别的点，比不吸附更难排查。
QPointF FbdScene::SnapPos(const QPointF& p) const
{
    if (!m_snap) return p;
    const double s = FbdEditor::SnapStep();
    return QPointF(std::round(p.x() / s) * s, std::round(p.y() / s) * s);
}

void FbdScene::SelectAll()
{
    for (FbdBaseItem* it : m_items) it->setSelected(true);
    update();
}

// 自动整理：按数据流分层。
//
// 分层规则（"节点 = 它的所有前驱层号 + 1" 的最长路径）：源节点（var/const）
// 是第 0 层，块与 out 依次后推。同一层的节点按原有 y 排序后等距摆放，于是
// 上游恒在左侧、同一列上下对齐，连线不再交叉回折。
//
// 只 setPos 改坐标 —— 图与连线一个都不动，所以语义不变、可直接撤销。
void FbdScene::AutoLayout()
{
    if (m_items.isEmpty()) return;

    // 1) 分层：先按现有的 item 顺序建 id -> 索引，再算每个节点的层号
    QHash<QString, int> idxOf;
    for (int i = 0; i < m_items.size(); ++i)
        idxOf.insert(m_items[i]->id(), i);
    std::vector<QList<FbdEdgeItem*>> incoming(m_items.size());
    for (FbdEdgeItem* e : m_edges) {
        const int to = idxOf.value(QString::fromStdString(e->edge().to), -1);
        const int from = idxOf.value(QString::fromStdString(e->edge().from), -1);
        if (to >= 0 && from >= 0 && from != to) incoming[to].append(e);
    }
    std::vector<int> level(m_items.size(), 0);
    // 迭代到不动点（最长路径）：图里若有环就停在某个值，但 FBD 编译器本来就
    // 拒绝组合环（见 FbdCompiler 的"存在反馈环"），所以这里收敛是有保证的；
    // 万一有环（比如手改工程文件），上限 32 层只是防止退化。
    for (int pass = 0; pass < 32; ++pass) {
        bool changed = false;
        for (int i = 0; i < m_items.size(); ++i) {
            int best = 0;
            for (FbdEdgeItem* e : incoming[i]) {
                const int from = idxOf.value(QString::fromStdString(e->edge().from), -1);
                if (from >= 0) best = qMax(best, level[from] + 1);
            }
            if (best != level[i]) { level[i] = best; changed = true; }
        }
        if (!changed) break;
    }

    // 2) 分列：同层按**原 y** 排（保留用户摆的上下顺序），列内紧凑排布
    //
    //  间距不用固定常量：变量/常量节点只有 28 高，多引脚块 + 实例名行能到 110。
    //  统一按最高节点给行距，5 个 28 高的源节点就被拉成 440px 的长条，连线跟
    //  着变成两条交叉大对角线 —— 比整理前还乱。所以行距按**各图元自身高度**
    //  加固定余量，列宽同理按该列最宽的图元算。
    constexpr double kRowGap = 30.0;  // 同列相邻图元之间留的连线拐弯空间
    constexpr double kColGap = 90.0;  // 相邻列之间留的横向连线空间
    const int maxLevel = *std::max_element(level.begin(), level.end());
    QVector<QList<int>> byLevel(maxLevel + 1);
    for (int i = 0; i < m_items.size(); ++i) byLevel[level[i]].append(i);
    for (int l = 0; l <= maxLevel; ++l) {
        QList<int>& col = byLevel[l];
        std::sort(col.begin(), col.end(), [this](int a, int b) {
            return m_items[a]->pos().y() < m_items[b]->pos().y();
        });
    }
    QVector<double> colW(maxLevel + 1, 0.0);
    QVector<double> colH(maxLevel + 1, 0.0);
    for (int l = 0; l <= maxLevel; ++l) {
        for (int i : byLevel[l]) {
            const QRectF r = m_items[i]->boundingRect();
            colW[l] = qMax(colW[l], r.width());
            colH[l] += r.height() + kRowGap;
        }
        colH[l] = qMax(0.0, colH[l] - kRowGap);   // 最后一项后面不用留白
    }
    const double maxColH = *std::max_element(colH.begin(), colH.end());

    // 3) 落位。起点用原内容包围盒的左上角：整理只该改"排布"，不该把整张图
    //    平移到画布另一头（用户以为图丢了）。列内纵向居中，短列的图元不会
    //    孤零零地贴在顶上，块的输入输出两端大致对着它那一列的中线。
    QRectF before;
    for (FbdBaseItem* it : m_items) before = before.united(it->sceneBoundingRect());
    const QPointF origin(before.left(), before.top());
    double x = origin.x();
    for (int l = 0; l <= maxLevel; ++l) {
        double y = origin.y() + (maxColH - colH[l]) / 2.0;
        for (int i : byLevel[l]) {
            m_items[i]->setPos(x, y);
            y += m_items[i]->boundingRect().height() + kRowGap;
        }
        x += colW[l] + kColGap;
    }
    updateEdgePaths();
    emitChanged();
}

// 运行值芯片下发：按名字（小写）给 var/out 图元挂文本。
// 文本变了的图元必须作废离屏缓存 —— 芯片每拍都在变，缓存住就是"值不更新"。
// 节点高度随芯片增删而变（多一行/少一行），所以要重算连线端点。
void FbdScene::setLiveValues(const std::map<std::string, std::string>& lowerText)
{
    m_live = lowerText;
    for (FbdBaseItem* it : m_items) {
        // 表的键是 std::string（小写名），QString 查表要显式转一下
        const auto apply = [&](const QString& name, FbdBaseItem* item) {
            const auto i2 = m_live.find(name.toStdString());
            const QString text =
                i2 != m_live.end() ? QString::fromStdString(i2->second) : QString();
            if (auto* v = dynamic_cast<FbdVarItem*>(item)) v->setLive(text);
            else if (auto* o = dynamic_cast<FbdOutItem*>(item)) o->setLive(text);
            // NoCache -> DeviceCoordinateCache 的来回切换强制丢弃旧位图
            // （芯片每拍都在变，缓存住就是"值不更新"）
            item->setCacheMode(QGraphicsItem::NoCache);
            item->setCacheMode(QGraphicsItem::DeviceCoordinateCache);
        };
        if (auto* v = dynamic_cast<FbdVarItem*>(it)) apply(v->name(), it);
        else if (auto* o = dynamic_cast<FbdOutItem*>(it)) apply(o->name(), it);
    }
    updateEdgePaths();   // 节点高度变了（多一行芯片），连线端点要跟着动
}

// 右键菜单：连线 = 断开；图元 = 编辑/剪贴板/（POU 块）源码与参数；空白 = 全选/粘贴。
// 与参考实现的口径一致：右键块时先把它选中（点选语义），复制/剪切作用于选中集。
void FbdScene::SetLocked(bool on)
{
    if (m_locked == on) return;
    m_locked = on;
    // 拖动靠图元自己的 ItemIsMovable，锁的时候一并摘掉；选中/聚焦留着
    //（在线态要能点中一个块看它的值）。解锁时按原样装回去。
    for (FbdBaseItem* it : m_items) {
        if (it == nullptr) continue;
        it->setFlag(QGraphicsItem::ItemIsMovable, !on);
    }
    // 锁定时把可能正在进行的连线拖拽收掉（临时橡皮筋留在图上会一直误导人）
    if (m_dragLine != nullptr) {
        removeItem(m_dragLine);
        delete m_dragLine;
        m_dragLine = nullptr;
    }
    m_dragItem = nullptr;
    m_dragPin = -1;
    m_dragOut = false;
    m_dragEdge = nullptr;
    update();
}

void FbdScene::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    // 在线监视/调试态：右键菜单里全是改图动作（插块、断线、删节点、改属性），
    // 整条路直接不走 —— 与 CODESYS"登录后 POU 只读"一致。
    if (m_locked) {
        event->accept();
        return;
    }
    const QPointF sp = event->scenePos();
    // ---- 连线：断开（点中后按 Del 是另一种入口；两者走同一条清理路径）----
    for (FbdEdgeItem* ei : m_edges) {
        if (!ei->shape().contains(ei->mapFromScene(sp)))
            continue;
        QMenu menu;
        QAction* del = menu.addAction(AppIcons::Get(QStringLiteral("tb_delete")),
                                      tr("断开连线（删除）"));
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

    // ---- 图元：按类型给菜单 ----
    FbdBaseItem* hit = nullptr;
    FbdBlockItem* pouBlock = nullptr;
    for (QGraphicsItem* gi : items(sp)) {
        if (auto* fb = qgraphicsitem_cast<FbdBaseItem*>(gi)) {
            hit = fb;
            break;
        }
    }
    if (hit != nullptr) {
        // 右键点中的图元若不在选中集里，就把它变成唯一选中（与资源管理器同口径）
        if (!hit->isSelected()) {
            clearSelection();
            hit->setSelected(true);
        }
        pouBlock = qobject_cast<FbdBlockItem*>(hit);

        QMenu menu;
        QAction* srcAct = nullptr;
        QAction* propAct = nullptr;
        QAction* refreshAct = nullptr;
        QAction* hideAct = nullptr;
        if (pouBlock != nullptr) {
            srcAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_window")),
                                    tr("编辑源码（到下一层）"));
            propAct = menu.addAction(tr("属性…"));
            menu.addSeparator();
            refreshAct = menu.addAction(tr("更新参数"));
            refreshAct->setStatusTip(tr("被调 POU 的接口改过之后，按可调用目录重画引脚"));
            hideAct = menu.addAction(tr("隐藏未使用参数"));
            hideAct->setCheckable(true);
            hideAct->setChecked(pouBlock->IsHideUnused());
            hideAct->setEnabled(pouBlock->PinsOk());
            menu.addSeparator();
        } else {
            propAct = menu.addAction(tr("属性…"));
            menu.addSeparator();
        }
        QAction* cutAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_cut")), tr("剪切"));
        QAction* copyAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_copy")), tr("复制"));
        QAction* pasteAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_paste")), tr("粘贴"));
        QAction* delAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_delete")), tr("删除"));
        menu.addSeparator();
        QAction* selAllAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_select_all")),
                                            tr("全选"));
        cutAct->setEnabled(!m_items.isEmpty());
        copyAct->setEnabled(!m_items.isEmpty());
        pasteAct->setEnabled(true);   // 无剪贴板时 PasteSelection 自己什么都不做

        QAction* chosen = menu.exec(event->screenPos());
        if (chosen != nullptr) {
            if (chosen == srcAct && pouBlock != nullptr) {
                emit pouSourceRequested(pouBlock->blockType());
            } else if (chosen == propAct && hit != nullptr) {
                EditItemProperties(hit);
            } else if (chosen == refreshAct && pouBlock != nullptr) {
                RefreshPouBlockPins(pouBlock);
            } else if (chosen == hideAct && pouBlock != nullptr) {
                pouBlock->SetHideUnused(!pouBlock->IsHideUnused());
                emitChanged();   // 落盘开关（FbdNode::hideUnused）变了
            } else if (chosen == cutAct) {
                emit cutRequested();
            } else if (chosen == copyAct) {
                emit copyRequested();
            } else if (chosen == pasteAct) {
                emit pasteRequested(sp);
            } else if (chosen == delAct) {
                DeleteSelected();
            } else if (chosen == selAllAct) {
                SelectAll();
            }
        }
        event->accept();
        return;
    }

    // ---- 空白处：全选 / 粘贴（粘贴落到鼠标位置）----
    QMenu menu;
    QAction* pasteAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_paste")), tr("粘贴"));
    QAction* selAllAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_select_all")),
                                        tr("全选"));
    QAction* chosen = menu.exec(event->screenPos());
    if (chosen == pasteAct)
        emit pasteRequested(sp);
    else if (chosen == selAllAct)
        SelectAll();
    event->accept();
    QGraphicsScene::contextMenuEvent(event);
}

// "更新参数"：被调 POU 的接口改过之后（refreshStSupport 已把新签名注入目录），
// 让画布上的块重解析引脚；引脚数变了的块顺手清掉越界连线 —— 留着既画不对
// （PinPos 拿不到行号）编译器也会报"引脚号越界"。
void FbdScene::RefreshPouBlockPins(FbdBlockItem* item)
{
    if (item == nullptr) return;
    if (!item->ReloadPins()) return;
    PruneStaleBlockEdges(item);
}

// 清掉一个块的越界连线（引脚号超出当前签名范围）。更新参数/接口变更后的收尾。
void FbdScene::PruneStaleBlockEdges(FbdBlockItem* item)
{
    const QString id = item->id();
    const int inCount = item->PinCount(false);
    const int outCount = item->PinCount(true);
    bool pruned = false;
    for (int k = m_edges.size() - 1; k >= 0; --k) {
        FbdEdgeItem* ei = m_edges[k];
        const bool badIn = QString::fromStdString(ei->edge().to) == id &&
                           ei->edge().toPin >= inCount;
        const bool badOut = QString::fromStdString(ei->edge().from) == id &&
                            ei->edge().fromPin >= outCount;
        if (!badIn && !badOut) continue;
        removeItem(ei);
        m_edges.removeAt(k);
        delete ei;
        pruned = true;
    }
    if (pruned) emitChanged();
}

// 目录注入/变更后的全量重解析：页签装载时目录往往还没编出来（refreshStSupport
// 是防抖异步的），块的引脚会落在"2 进 1 出按序号画"的兜底形态 —— 目录一到位
// 就把所有 POU 块拉回真签名，用户不用逐块手动"更新参数"。
void FbdScene::RefreshPouBlockPinsAll()
{
    for (FbdBaseItem* it : m_items) {
        if (auto* b = qobject_cast<FbdBlockItem*>(it); b != nullptr && b->IsPouBlock()) {
            if (b->ReloadPins()) PruneStaleBlockEdges(b);
        }
    }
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
            n.hideUnused = b->IsHideUnused();
        } else if (auto* v = qobject_cast<FbdVarItem*>(it)) {
            n.label = v->name().toStdString();
        } else if (auto* c = qobject_cast<FbdConstItem*>(it)) {
            n.value = c->value();
            n.realValue = c->realValue();
            n.isReal = c->isReal();
            n.litText = c->litText().toStdString();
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
    ei->setPen(QPen(FbdCanvasColor(Canvas::FbdEdge), 1.6));
    ei->setFlag(QGraphicsItem::ItemIsSelectable, true);   // 点中后可 Del 断开
    addItem(ei);
    m_edges.append(ei);
}

// 配色/主题变更后重设连线 pen（选中态的橙+白在 paint 里现设，不受影响）
void FbdScene::RetuneEdgePens()
{
    const QPen pen(FbdCanvasColor(Canvas::FbdEdge), 1.6);
    for (FbdEdgeItem* ei : m_edges)
        ei->setPen(pen);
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
    // "隐藏未使用参数"需要每个 POU 块的连线掩码：边表就是事实源，这里顺带重算
    // 下发（装载/连线/断线/拖动都过这里，块上的可见行数随之增减）。
    QHash<QString, QPair<QSet<int>, QSet<int>>> conn;   // id -> (入脚, 出脚)
    for (const FbdEdgeItem* ei : m_edges) {
        conn[QString::fromStdString(ei->edge().to)].first.insert(ei->edge().toPin);
        conn[QString::fromStdString(ei->edge().from)].second.insert(ei->edge().fromPin);
    }
    for (FbdBaseItem* it : m_items)
        if (auto* b = qobject_cast<FbdBlockItem*>(it)) {
            const auto c = conn.value(b->id());
            b->SetConnectedPins(c.first, c.second);
        }
    for (FbdEdgeItem* ei : m_edges)
        ei->UpdatePath(this);
}

// 状态块实例名唯一。返回 false = 与别的块重名，**未改动** —— 调用方要提示
// 用户，不能静默丢弃（原来是无条件 return true，对话框关掉了名字却没变）。
bool FbdScene::RenameInstance(FbdBlockItem* item, const QString& label)
{
    for (FbdBaseItem* it : m_items) {
        if (it == item) continue;
        if (auto* b = qobject_cast<FbdBlockItem*>(it))
            if (b->label() == label) return false;
    }
    item->setLabel(label);
    emitChanged();
    return true;
}

QString FbdScene::MakeUniqueInstanceName(const QString& base) const
{
    for (const FbdBaseItem* it : m_items) {
        if (const auto* b = qobject_cast<const FbdBlockItem*>(it))
            if (b->label() == base) return base;
    }
    for (int k = 1; k < 10000; ++k) {
        const QString cand = base + QString::number(k);
        bool taken = false;
        for (const FbdBaseItem* it : m_items) {
            if (const auto* b = qobject_cast<const FbdBlockItem*>(it))
                if (b->label() == cand) { taken = true; break; }
        }
        if (!taken) return cand;
    }
    return base;
}

void FbdScene::InsertAt(const QPointF& scenePos, const QString& what)
{
    // "pou:<名>" = 插一个 POU 块（工具箱扩展指令的落地形式，与框内"插入功能块/
    // 函数"按钮走同一条路径）。其余按 21 个内建块 / var / const / out 处理。
    if (what.startsWith(QLatin1String("pou:"))) {
        InsertPouBlock(scenePos, what.mid(4));
        return;
    }
    FbdNode n;
    const QPointF at = SnapPos(scenePos);   // 吸附关时原样返回
    n.x = at.x();
    n.y = at.y();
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
        // 存块库里的规范拼写。FbdFindBlock 大小写不敏感，但落盘/编译的
        // blockType 会拿去和 FbdCompiler 的分派串做**精确**比较 —— 直接存用户
        // 传来的原样拼写，手输小写 "ton" 就会编译成"未知功能块类型 'ton'"。
        const FbdBlockInfo* bi = FbdFindBlock(what.toStdString());
        if (bi == nullptr) {
            // 不是内建块名：再当 POU 名试一次（目录里能查到就建 POU 块）。
            // 两条路都不通才提示 —— 原来是**静默返回**，用户点了"放置"什么
            // 都没发生也拿不到任何原因。
            if (FbdResolveBlockPins(what.toStdString()).isPou) {
                InsertPouBlock(scenePos, what);
                return;
            }
            return;
        }
        n.blockType = bi->type;
        // 有状态块（TON/TOF/CTU/CTD/R_TRIG/F_TRIG）必须有实例名，编译器会
        // 报错。插入时就给一个自动名，而不是等双击才发现少了名字。
        if (bi->type == std::string("TON") || bi->type == std::string("TOF") ||
            bi->type == std::string("CTU") || bi->type == std::string("CTD") ||
            bi->type == std::string("R_TRIG") || bi->type == std::string("F_TRIG"))
            n.label = MakeUniqueInstanceName(QString::fromLatin1(bi->type)).toStdString();
    }

    FbdBaseItem* it = nullptr;
    if (n.kind == "block") it = new FbdBlockItem(this, n);
    else if (n.kind == "var") it = new FbdVarItem(this, n);
    else if (n.kind == "const") it = new FbdConstItem(this, n);
    else if (n.kind == "out") it = new FbdOutItem(this, n);
    if (it == nullptr) return;
    // 连着放几个节点时不要全叠在视图正中：按已有节点数往下错开一格。
    if (m_items.count() > 0) {
        const int k = m_items.count();
        n.x = scenePos.x() + (k % 4) * 28;
        n.y = scenePos.y() + (k / 4) * 28;
        it->setPos(n.x, n.y);
    }
    m_items.append(it);
    addItem(it);
    it->setSelected(true);
    emitChanged();
}

// POU 块插入：blockType = 目录里的 POU 名。FB 必须有实例名（状态按
// <实例>_<成员> 持有），这里自动补一个唯一名；FUNCTION 无状态，留空即可
// （编译器会给它自动名）。
FbdBlockItem* FbdScene::InsertPouBlock(const QPointF& scenePos, const QString& pouName,
                                       const QString& instanceName)
{
    const FbdBlockPins pins = FbdResolveBlockPins(pouName.toStdString());
    if (!pins.isPou) return nullptr;
    FbdNode n;
    n.kind = "block";
    n.blockType = pouName.toStdString();
    n.id = "n" + std::to_string(m_items.count() + 1);
    for (const FbdBaseItem* it : m_items) {
        const QString idn = it->id().mid(1);
        bool ok = false;
        const long long v = idn.toLongLong(&ok);
        if (ok) n.id = "n" + std::to_string(v + 1);
    }
    const QPointF at = SnapPos(scenePos);   // 吸附关时原样返回
    n.x = at.x();
    n.y = at.y();
    if (!instanceName.isEmpty()) {
        n.label = instanceName.toStdString();
    } else {
        // 目录里是 FUNCTION_BLOCK 才补实例名
        bool isFb = false;
        for (const auto& e : EditorServices::GetStCallCatalog())
            if (!e.name.compare(pouName, Qt::CaseInsensitive)) isFb = e.isFunctionBlock;
        if (isFb)
            n.label = MakeUniqueInstanceName(pouName.left(1) + pouName.mid(1)).toStdString();
    }
    auto* it = new FbdBlockItem(this, n);
    m_items.append(it);
    addItem(it);
    it->setSelected(true);
    emitChanged();
    return it;
}

// 删除全部选中项（框选多个后按一次 Del 就该全删）。原来边循环和节点循环各
// break 一次，一次按键只删一个 —— 多选形同虚设。
void FbdScene::DeleteSelected()
{
    if (m_locked) return;   // 在线监视/调试态：删除是改图，两条入口（Del 键、右键）都挡
    bool changed = false;
    // 选中边：倒着删，removeOne 不影响前面下标的元素
    for (int i = m_edges.size() - 1; i >= 0; --i) {
        FbdEdgeItem* ei = m_edges[i];
        if (!ei->isSelected()) continue;
        if (ei == m_dragEdge) m_dragEdge = nullptr;   // 正在被拖的连线被删：别留悬空指针
        removeItem(ei);
        m_edges.removeAt(i);
        delete ei;
        changed = true;
    }
    // 选中节点（级联删除连线）。QList 是连续存储：级联删除在 range-for 里
    // removeOne 会挪动后续元素、end 迭代器读到已删除对象的陈旧槽位，可对
    // 同一条边双重释放 —— 同样倒着删（m_items 的 removeAt 不挪动更小的下标）。
    for (int i = m_items.size() - 1; i >= 0; --i) {
        FbdBaseItem* it = m_items[i];
        if (!it->isSelected()) continue;
        const QString id = it->id();
        for (int k = m_edges.size() - 1; k >= 0; --k) {
            FbdEdgeItem* ei = m_edges[k];
            if (ei->edge().from != id && ei->edge().to != id) continue;
            if (ei == m_dragEdge) m_dragEdge = nullptr;   // 同上：级联删除也要清
            removeItem(ei);
            m_edges.removeAt(k);
            delete ei;
        }
        removeItem(it);
        m_items.removeAt(i);
        delete it;
        changed = true;
    }
    if (changed)
        emitChanged();
}

void FbdScene::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    // 在线监视/调试态：不走"拖引脚起线 / 抓端点改接"这套自定义命中，
    // 交给基类做普通选中 —— 点中一个块看它的实时值还是要能的。
    if (m_locked) {
        QGraphicsScene::mousePressEvent(event);
        return;
    }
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

// 编辑一个图元的属性（双击 / 右键"属性…"共用）。var/out 节点提交后**立刻**查
// 符号表（宿主注入的闸门；判据与编译期同一张表）：未声明就提示 + 就地"添加变量"。
// 用户选"回去改名"就再弹一次属性框，而不是把拼错的名字画在图上等主窗口的防抖红线。
// 循环退出时只要有过一次编辑就要发变化信号 —— 最后一轮取消也得算改过，否则
// 节点上的名字与图数据不同步（脏标记也丢了）。返回 true = 内容有变化。
bool FbdScene::EditItemProperties(FbdBaseItem* hit)
{
    // 在线监视/调试态：属性框是改图入口（双击与右键"属性…"都汇到这里），
    // 一处挡住两条路。
    if (m_locked || hit == nullptr) return false;
    QWidget* parent = views().isEmpty() ? nullptr : views().first();
    bool changed = hit->EditProperties(parent);
    bool applied = changed;
    while (changed && m_nameGate && !hit->operandName().isEmpty() &&
           !m_nameGate(hit->operandName(), parent)) {
        changed = hit->EditProperties(parent);
        applied = true;
    }
    if (applied) emitChanged();
    return applied;
}

void FbdScene::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    // 双击图元：POU 块 = 打开被调 POU 的源码编辑页（用户自定义 FB/函数/外部源码
    // 库的主入口，右键"编辑源码（到下一层）"走同一条信号）；其余图元 = 编辑属性
    //（"双击节点编辑属性"提示的实现）。
    FbdBaseItem* hit = nullptr;
    for (QGraphicsItem* gi : items(event->scenePos())) {
        if (auto* fb = qgraphicsitem_cast<FbdBaseItem*>(gi)) {
            hit = fb;
            break;
        }
    }
    if (hit != nullptr) {
        if (auto* b = qobject_cast<FbdBlockItem*>(hit); b != nullptr && b->IsPouBlock()) {
            emit pouSourceRequested(b->blockType());
            event->accept();
            return;
        }
        EditItemProperties(hit);
        event->accept();
        return;
    }
    QGraphicsScene::mouseDoubleClickEvent(event);
}

// ---- 整图复制/粘贴 ----
//
// 剪贴板是进程内一份 FbdGraph（不上系统剪贴板）：FBD 子图是 JSON，装进
// QClipboard 还得序列化/反序列化 + MIME 约定，而工程内"从一页粘到另一页"已
// 是全部用法（跨应用粘贴 FBD 图元没有对应的对端格式）。想跨应用就用工程的
// 导入/导出，那条路本来就带着 FBD JSON。
void FbdEditor::CopySelection()
{
    QPointF minPos;
    m_clipboard.nodes.clear();
    m_clipboard.edges.clear();
    if (m_scene->CollectSelection(&m_clipboard, &minPos))
        m_clipMinPos = minPos;
    emit clipboardChanged();
}

void FbdEditor::CutSelection()
{
    if (m_editLocked) return;   // 剪切=复制+删除，在线态只留复制
    QPointF minPos;
    m_clipboard.nodes.clear();
    m_clipboard.edges.clear();
    if (m_scene->CollectSelection(&m_clipboard, &minPos)) {
        m_clipMinPos = minPos;
        // 连线随之级联删除（DeleteSelected 内部处理），节点也一并删掉
        m_scene->DeleteSelected();
    }
    emit clipboardChanged();
}

void FbdEditor::PasteSelection()
{
    if (m_editLocked) return;
    if (m_clipboard.nodes.empty()) return;
    // 落点：视图中心。粘贴出来的内容全部选中（PasteSubGraph 内部做），
    // 可以接着拖动或再复制一次。
    QPointF dropAt = m_clipMinPos;
    if (m_view != nullptr)
        dropAt = m_view->mapToScene(m_view->viewport()->rect().center());
    m_scene->PasteSubGraph(m_clipboard, dropAt);
}

void FbdEditor::PasteSelectionAt(const QPointF& scenePos)
{
    if (m_editLocked) return;
    if (m_clipboard.nodes.empty()) return;
    m_scene->PasteSubGraph(m_clipboard, scenePos);
}

bool FbdEditor::HasClipboard() const { return !m_clipboard.nodes.empty(); }

// ======================= 画布页快捷键（主窗口转发） =======================
//
// Ctrl+Z/X/C/V 在画布上收不到：画布不是文本控件，编辑器的内建命令只服务于
// 文本框，而编辑菜单**故意不注册 QKeySequence**（见 EditorWindow.cpp 里那段
// 注释 —— 避免 Qt 歧义快捷键）。结果就是菜单标签写着 Ctrl+Z，画布上却按不动。
//
// 这里在应用级装 ShortcutOverride 过滤器补上：焦点在画布时把组合键转到本页的
// Undo/Redo/Cut/Copy/Paste。判据是"焦点控件不是文本编辑器"而不是"当前页是
// 画布"——声明区表格、变量表这些输入控件在自己的页签上也得能正常 Ctrl+V。
// 对应动作不可用时不吞按键（与用户看到的菜单禁用态一致）。
namespace {
bool IsTextEditingWidget(QWidget* w)
{
    if (w == nullptr) return false;
    if (qobject_cast<QPlainTextEdit*>(w) != nullptr) return true;
    if (qobject_cast<QLineEdit*>(w) != nullptr) return true;
    if (qobject_cast<QAbstractSpinBox*>(w) != nullptr) return true;
    return false;
}
} // namespace

bool EditorWindow::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() != QEvent::ShortcutOverride)
        return QObject::eventFilter(watched, event);
    auto* ke = static_cast<QKeyEvent*>(event);
    if ((ke->modifiers() & ~(Qt::ControlModifier | Qt::ShiftModifier)) != Qt::NoModifier)
        return QObject::eventFilter(watched, event);
    const bool ctrl = ke->modifiers().testFlag(Qt::ControlModifier);
    const bool shift = ke->modifiers().testFlag(Qt::ShiftModifier);
    const int key = ke->key();

    // 只有画布页才接管；文本页 / 输入框一律放行给内建命令
    FbdEditor* fbd = activeFbdEditor();
    MainControl* ld = activeLdControl();
    if (fbd == nullptr && ld == nullptr)
        return QObject::eventFilter(watched, event);
    if (IsTextEditingWidget(QApplication::focusWidget()))
        return QObject::eventFilter(watched, event);

    // 当前菜单里对应项是禁用的就别吞（与用户看到的菜单状态一致）
    const bool canUndo = fbd != nullptr ? fbd->CanUndo() : ld->CanUndo();
    const bool canRedo = fbd != nullptr ? fbd->CanRedo() : ld->CanRedo();

    if (ctrl && !shift && key == Qt::Key_Z) {
        if (!canUndo) return QObject::eventFilter(watched, event);
        editUndo();
        return true;
    }
    if (ctrl && (key == Qt::Key_Y || (shift && key == Qt::Key_Z))) {
        if (!canRedo) return QObject::eventFilter(watched, event);
        editRedo();
        return true;
    }
    if (ctrl && key == Qt::Key_X) {
        if (fbd == nullptr) return QObject::eventFilter(watched, event);
        editCut();
        return true;
    }
    if (ctrl && key == Qt::Key_C) {
        if (fbd == nullptr) return QObject::eventFilter(watched, event);
        editCopy();
        return true;
    }
    if (ctrl && key == Qt::Key_V) {
        if (fbd == nullptr || !fbd->HasClipboard())
            return QObject::eventFilter(watched, event);
        editPaste();
        return true;
    }
    return QObject::eventFilter(watched, event);
}

// ---- 在线监视/调试态的编辑锁 ----
// 整块画布转只读：改图的命令（右键菜单、双击改属性、拖引脚连线、拖图元）全部停摆，
// 取值/缩放/吸附/诊断标红/值芯片照常。宿主在 applyMonitorStateToTabs 里下发，
// 与 LD 的 MainControl::SetMonitorMode、ST/IL 正文的 setReadOnly 同一口径。
void FbdEditor::SetEditLocked(bool on)
{
    m_editLocked = on;
    if (m_scene != nullptr) m_scene->SetLocked(on);
}

// ---- 在线运行值芯片 ----
//// 两个表是同一帧的两种视图：数值表用于判"这个变量在本拍有没有值"，文本表用于
// 显示（已按声明类型格式化 —— REAL 带小数、STRING 带引号，只出整数会让人以为
// 变量没值）。取文本表为准、数值表只作"存在性"参考：F7 那条路产出的 text 表
// 覆盖的就是全部可见变量，数值表反而可能多出内部量（$ 前缀那些）。
void FbdEditor::SetLiveValues(const std::map<std::string, long long>& values,
                              const std::map<std::string, std::string>& text)
{
    Q_UNUSED(values);
    std::map<std::string, std::string> lower;
    for (const auto& kv : text) {
        std::string k = kv.first;
        for (auto& c : k) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        lower[k] = kv.second;
    }
    m_scene->setLiveValues(lower);
}

// ---- 布局 ----
//
// 吸附默认**关**：网格只是背景装饰（drawBackground 一直在画），打开吸附等于
// 接管用户的坐标 —— 想摆精确位置的人反而不便。想开的人点工具条那个按钮。
//
// SetSnap 是**唯一**的开关入口（工具条勾选、程序调用都走它），开启的那一步
// 顺带把现有节点摆正：否则"吸附开没开"对新插入的节点生效、对已有的不生效，
// 同一张图里两套坐标规则，比开关本身还费解。
void FbdEditor::SetSnap(bool on)
{
    if (m_snap == on) return;
    m_snap = on;
    if (on) {
        // 摆正必须在 setSnap(true) **之前**：开了吸附，AutoLayout 落位时会被
        // itemChange 二次取整到 24 的倍数，整理出来的排布等于被推翻重来
        AutoLayout();
    }
    m_scene->setSnap(on);
}

void FbdEditor::ToggleSnap()
{
    SetSnap(!m_snap);
}

void FbdEditor::SelectAll() { m_scene->SelectAll(); }

void FbdEditor::AutoLayout()
{
    if (m_editLocked) return;   // 整理会挪图元并置脏，在线态不算"只看看"
    // 整理出的列宽/行高是按图元实际尺寸算的，不是 24 的整数倍。吸附开着的话
    // itemChange 会把落位二次取整，整理白做 —— 先临时关掉再恢复。
    const bool wasSnap = m_snap;
    m_scene->setSnap(false);
    m_scene->AutoLayout();
    m_scene->setSnap(wasSnap);
}

// ---- F7 诊断在画布上的定位 ----
void FbdEditor::HighlightElement(const QString& elementId)
{
    m_scene->HighlightElement(elementId);
}

void FbdEditor::SetNodeErrors(const QStringList& elementIds)
{
    m_errorIds = elementIds;
    m_scene->setNodeErrors(elementIds);
}

void FbdEditor::SetDeclTypes(const std::map<std::string, std::string>& declTypes)
{
    m_declTypes.clear();
    for (const auto& kv : declTypes) {
        std::string k = kv.first;
        for (auto& c : k) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        m_declTypes[k] = kv.second;
    }
    emit declTypesChanged();
}

// ============================ FbdEditor ============================

FbdEditor::FbdEditor(QWidget* parent) : QWidget(parent)
{
    // 配色设置变更 → ApplyCanvasSettings 热换装（主题切换走 changeEvent 同一路）
    m_envListenerId = ladderapp::EditorSettings::AddListener(
        [this] { ApplyCanvasSettings(); });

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
    // POU 块（工程/库里的 FB 与 FUNCTION）：编译器一直支持（编成 OP_ST_CALL），
    // 但此前画布上**没有任何入口** —— 只能往工程文件里手写 blockType，而且画布
    // 会按 2 进 1 出画出错的引脚。这个按钮补上那条入口。
    auto* btnPou = new QToolButton(bar);
    btnPou->setText(tr("插入功能块/函数…"));
    btnPou->setToolTip(
        tr("从可调用目录里挑一个 FB/FUNCTION 作为 POU 块插入\n"
           "引脚数与引脚名按该 POU 的接口推导（VAR_INPUT/VAR_OUTPUT/VAR_IN_OUT）"));
    bl->addWidget(btnPou);
    bl->addSpacing(12);
    auto* btnDel = new QToolButton(bar);
    btnDel->setText(tr("删除选中（Del）"));
    btnDel->setToolTip(tr("删除选中的节点或连线（可多选）\n"
                          "连线也可以点中后按 Del，或直接右键"));
    bl->addWidget(btnDel);
    // 网格吸附（可勾选）+ 自动整理：FBD 此前既没有吸附也没有整理
    auto* btnSnap = new QToolButton(bar);
    btnSnap->setText(tr("对齐网格"));
    btnSnap->setCheckable(true);
    btnSnap->setToolTip(tr("插入与拖动时把节点摆到网格上\n（默认关：网格只是背景装饰）"));
    bl->addWidget(btnSnap);
    auto* btnLayout = new QToolButton(bar);
    btnLayout->setText(tr("自动整理"));
    btnLayout->setToolTip(tr("按数据流重排：上游在左、同列对齐、连线尽量短\n"
                             "只改坐标，图与连线不动，随时可撤销"));
    bl->addWidget(btnLayout);
    bl->addSpacing(12);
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
    // 长提示走 HintLabel：可缩 + 省略号，不参与本页最小宽度（否则窗口缩不回来）
    auto* hint = new HintLabel(
        tr("从输出引脚拖到输入引脚建立连线 · 抓住输入引脚上的线拖开松手即断开"
           "（拖到别的引脚＝改接）· 点连线后 Del / 右键也能断开 · "
           "双击功能块/函数进源码，其余节点编辑属性"),
        bar);
    bl->addStretch(1);
    bl->addWidget(hint, 1);

    // 工具栏整条进横向滚动区：按钮再多也只让滚动条出现，不把这一页（进而主窗口）的
    // 最小宽度顶起来 —— 窄窗口下按钮不会整排消失，滚一下就能点到（宽度够时看不出区别）。
    auto* barScroll = new QScrollArea(this);
    barScroll->setObjectName(QStringLiteral("canvasToolbarScroll"));
    barScroll->setWidget(bar);
    barScroll->setWidgetResizable(true);
    barScroll->setFrameShape(QFrame::NoFrame);
    barScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    barScroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    barScroll->setSizeAdjustPolicy(QAbstractScrollArea::AdjustToContents);
    barScroll->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    lay->addWidget(barScroll);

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
    view->installEventFilter(this);               // Del 键删除选中（不要装两遍）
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
    connect(btnPou, &QToolButton::clicked, this, &FbdEditor::InsertPouBlockInteractive);
    connect(btnDel, &QToolButton::clicked, m_scene, &FbdScene::DeleteSelected);
    // 勾上吸附即刻把现有节点摆正（SetSnap 内部做，见那里的说明），所以这里
    // 只管把勾选态回写，别自己再调一遍整理
    connect(btnSnap, &QToolButton::clicked, this, [this, btnSnap](bool on) {
        SetSnap(on);
        btnSnap->setChecked(m_snap);
    });
    connect(btnLayout, &QToolButton::clicked, this, [this] { AutoLayout(); });
    connect(m_scene, &FbdScene::graphChanged, this, &FbdEditor::contentChanged);
    // 撤销快照：内容每次变化（插入/删除/连线/属性/拖动）先记录上一状态
    connect(m_scene, &FbdScene::graphChanged, this, [this] { RecordSnapshot(); });
    // 场景右键菜单的整图命令：剪贴板在编辑器上，场景只发请求
    connect(m_scene, &FbdScene::copyRequested, this, &FbdEditor::CopySelection);
    connect(m_scene, &FbdScene::cutRequested, this, &FbdEditor::CutSelection);
    connect(m_scene, &FbdScene::pasteRequested, this, &FbdEditor::PasteSelectionAt);
    // 双击/右键 POU 块 -> 宿主（EditorWindow 经 createPouPage 接线）开源码页
    connect(m_scene, &FbdScene::pouSourceRequested, this, &FbdEditor::pouSourceRequested);
    m_currentSnap = Snapshot();
}

void FbdEditor::LoadFrom(const ladderapp::FbdGraph& g)
{
    m_scene->LoadGraph(g);
    // 初始视口对准内容（否则图元偏在画布一角需手动滚动）
    if (!m_scene->views().isEmpty() && !m_scene->itemsBoundingRect().isNull())
        m_scene->views().first()->centerOn(m_scene->itemsBoundingRect().center());
    // LoadGraph 重建了全部图元（未声明标记与诊断红框都是图元上的字段，新图元
    // 都是 false），所以要把两份名单重放一遍 —— 否则撤销/重做或外部装载之后
    // 红色波浪线与红框全没了。
    m_scene->setUndeclaredNames(m_undeclared);
    m_scene->setNodeErrors(m_errorIds);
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
    if (m_editLocked) return;
    if (m_undo.isEmpty())
        return;
    m_redo.append(m_currentSnap);
    m_currentSnap = m_undo.takeLast();
    ApplySnapshot(m_currentSnap);
}

void FbdEditor::Redo()
{
    if (m_editLocked) return;
    if (m_redo.isEmpty())
        return;
    m_undo.append(m_currentSnap);
    m_currentSnap = m_redo.takeLast();
    ApplySnapshot(m_currentSnap);
}

void FbdEditor::DeleteSelected()
{
    if (m_editLocked) return;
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
        // 网格瓦片按 zoom×dpr 重建（见 FbdScene::GridDpr），缓存的背景位图也作废
        // —— 少了这一句，放大后背景还是按上一档缩放画的（与 SFC 页同一处理）
        m_view->resetCachedContent();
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
            DeleteSelected();   // 走编辑器这一层，在线锁才拦得住（不直连 scene）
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
    if (m_editLocked) return;
    if (m_scene == nullptr || m_scene->views().isEmpty()) return;
    auto* v = m_scene->views().first();
    const QPointF center =
        v->mapToScene(v->viewport()->rect().center());
    m_scene->InsertAt(center, what);
}

FbdEditor::~FbdEditor()
{
    if (m_envListenerId >= 0)
        ladderapp::EditorSettings::RemoveListener(m_envListenerId);
}

void FbdEditor::ApplyCanvasSettings()
{
    if (m_scene != nullptr) {
        m_scene->setBackgroundBrush(CanvasBgColor());
        m_scene->RetuneEdgePens();
        // 底色/网格/图元配色都变了：离屏缓存全部作废
        m_scene->InvalidateItemCaches();
        m_scene->update();
    }
    if (m_view != nullptr)
        m_view->resetCachedContent();   // 丢掉 CacheBackground 的背景位图
}

void FbdEditor::changeEvent(QEvent* ev)
{
    QWidget::changeEvent(ev);
    // 主题切换：画布底色/网格按新主题取色并整幅重绘。Qt 6 的
    // ApplicationPaletteChange 不进 changeEvent()（QWidget::event 里直接
    // resolvePalette），到这里的是 resolve 后补发的 PaletteChange
    if (ev->type() == QEvent::ApplicationPaletteChange ||
        ev->type() == QEvent::PaletteChange) {
        ApplyCanvasSettings();
    }
}

// 未声明变量标注：给 var/out 节点打标，节点名底下画红色波浪线。
// 名单是小写比较（IEC 标识符不区分大小写）。
// 同时把名单留在 FbdEditor 上：LoadGraph 重建图元后要重放（否则撤销一次
// 波浪线就全没了）。
void FbdEditor::SetUndeclaredNames(const QStringList& names)
{
    QSet<QString> lower;
    for (const QString& n : names) {
        const QString t = n.trimmed();
        if (!t.isEmpty()) lower.insert(t.toLower());
    }
    m_undeclared = lower;
    if (m_scene != nullptr) m_scene->setUndeclaredNames(lower);
}

// 属性提交的校验闸门转交给画布（判据在宿主那侧：符号表与编译期同一张）
void FbdEditor::SetNameGate(FbdScene::NameGate gate)
{
    if (m_scene != nullptr) m_scene->setNameGate(std::move(gate));
}

// ---- POU 块插入 ----

// 弹"输入助手"挑一个 FB/FUNCTION 落到视图中心。目录里只保留 POU 条目
// （insertCmd==0 才是 ST 调用盒形态；insertCmd!=0 是梯形图元件，在 FBD 里
// 不该出现），否则会挑到 TON 这类"有专属 LD 元件"的条目却插不进画布。
void FbdEditor::InsertPouBlockInteractive()
{
    if (m_editLocked) return;
    QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
    QList<StCallPouInfo> pou;
    for (const auto& e : cat)
        if (e.insertCmd == 0) pou.push_back(e);
    if (pou.isEmpty()) {
        QMessageBox::information(
            this, tr("插入功能块/函数"),
            tr("可调用目录为空：工程里还没有编出 FUNCTION_BLOCK / FUNCTION。\n"
               "先在左侧写一个功能块或函数（语言不限），再回到这里插入。"));
        return;
    }
    StCallPouInfo picked;
    if (!EditorServices::ShowInsertAssistant(pou, &picked, this)) return;
    if (!InsertPouBlockAtViewCenter(picked.name)) {
        QMessageBox::warning(this, tr("插入功能块/函数"),
                             tr("“%1” 不在可调用目录里，无法作为 POU 块插入。")
                                 .arg(picked.name));
    }
}

FbdBlockItem* FbdEditor::InsertPouBlockAtViewCenter(const QString& pouName)
{
    if (m_scene == nullptr || m_scene->views().isEmpty()) return nullptr;
    auto* v = m_scene->views().first();
    const QPointF center = v->mapToScene(v->viewport()->rect().center());
    return m_scene->InsertPouBlock(center, pouName);
}
