// FBD 图形编辑器实现。画布/图元配色走 EditorSettings（选项→编辑器页可配，
// 默认=原硬编码的 Dark+ 灰阶）；连线为三次贝塞尔。
#include "FbdEditor.h"

#include <QApplication>
#include <QAbstractSpinBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDropEvent>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QMenu>
#include <QMimeData>
#include <QPainterPathStroker>
#include <QGuiApplication>
#include <QHash>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPalette>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSizePolicy>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>

#include "ladderapp/iec/FbdModel.hpp"
#include "SceneKeepOut.h"   // 打印分幅的保留区矩形（RenderFullCanvas）
#include "ladderapp/common/IrModel.hpp"  // ShortestRealText（实型常量的显示文本）
#include "ladderapp/common/TimeText.hpp"  // ParseTimeText（常量节点里的时长字面量）

#include "EditorWindow.h"  // EditorWindow::eventFilter（画布页快捷键转发）
#include "AppIcons.h"      // 右键菜单图标
#include "HintLabel.h"     // 可缩的提示行（长提示不该顶高本页最小宽度）
#include "StEditor.h"      // StEditor（焦点判据里的文本页；复合控件）
#include "ldmicro.h"       // StCallPouInfo
#include "maincontrols.h"  // EditorServices：可调用目录 + 输入助手跨 DLL 出口
#include "SfcEditor.h"     // SfcEditor type for activeSfcEditor() shortcut routing
#include "CfcEditor.h"     // CfcEditor type for activeCfcEditor() shortcut routing
#include "ToolboxWidget.h" // ToolboxWidget::DragMime（工具箱拖放进 FBD 画布）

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
constexpr qreal kExtBtn = 14.0;     // "+"/"−" expand-input buttons in the title band
constexpr qreal kBoxIcon = 14.0;    // box-type icon in the title band's left slot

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
// 这里只负责把"blockType 字符串"落到一份具体的引脚表：先查 24 个内建块，再查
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
        if (e.name.compare(QString::fromStdString(blockType), Qt::CaseInsensitive) != 0)
            continue;
        if (e.isFunctionBlock) {
            // FB：输入侧 = VAR_INPUT + VAR_IN_OUT，输出侧 = VAR_OUTPUT + VAR_IN_OUT。
            // 目录条目只给了 inputs/outputs/inOuts 任一为空时退回 params 按段归类
            // （老注入路径只填 params，见 insertassistant.cpp showDetail 的同法兜底）。
            std::vector<std::string> in, out, io;
            for (const auto& n : e.inputs) in.push_back(n.toStdString());
            for (const auto& n : e.outputs) out.push_back(n.toStdString());
            for (const auto& n : e.inOuts) io.push_back(n.toStdString());
            if (!e.params.isEmpty() && (e.inputs.isEmpty() || e.outputs.isEmpty())) {
                for (const auto& q : e.params) {
                    if (q.dir == QLatin1String("VAR_INPUT")) {
                        if (e.inputs.isEmpty()) in.push_back(q.name.toStdString());
                    } else if (q.dir == QLatin1String("VAR_OUTPUT")) {
                        if (e.outputs.isEmpty()) out.push_back(q.name.toStdString());
                    } else {
                        if (e.inOuts.isEmpty()) io.push_back(q.name.toStdString());
                    }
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

// Output-pin realness of a POU block for the shared realness resolver
// (FbdModel::FbdComputeRealness): same rule as the compiler's pouOutIsReal,
// fed from the canvas's callable catalog. FUNCTION: the catalog output IS the
// return variable, its type text carried in retType. FB: the output pin name
// looked up among the declared parameter types. Anything unknown counts as
// not-real -- a missing signature fails the compile with its own, clearer
// error anyway, and the menu must not disable entries for no reason.
static bool CatalogPouOutIsReal(const std::string& blockType, int pin)
{
    if (pin < 0) return false;
    const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
    for (const auto& e : cat) {
        if (e.name.compare(QString::fromStdString(blockType), Qt::CaseInsensitive) != 0)
            continue;
        if (!e.retType.isEmpty())
            return pin == 0 && ladderapp::FbdIsRealTypeText(e.retType.toStdString());
        const FbdBlockPins pins = FbdResolveBlockPins(blockType);
        if (static_cast<size_t>(pin) >= pins.out.size()) return false;
        const QString outName = QString::fromStdString(pins.out[static_cast<size_t>(pin)]);
        for (const auto& p : e.params)
            if (p.name.compare(outName, Qt::CaseInsensitive) == 0)
                return ladderapp::FbdIsRealTypeText(p.type.toStdString());
        return false;
    }
    return false;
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
        m_scene->ScheduleRebuildEdges(/*pinsChanged=*/false);
        if (m_scene->isDraggingNodes())
            m_scene->markDragNodeMoved();
        else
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

// breakpoint flags persist with the node (FbdNode::breakpoint); the item side is display-only.
void FbdBaseItem::setBreakpoint(bool on, bool off)
{
    const bool o = on && off;      // disabled state only applies to an already-set breakpoint
    if (m_breakpoint == on && m_breakpointOff == o) return;
    m_breakpoint = on;
    m_breakpointOff = o;
    const QGraphicsItem::CacheMode m = cacheMode();
    setCacheMode(QGraphicsItem::NoCache);
    setCacheMode(m);
    update();
}

// drawn under the ink (LD uses its Below layer for the same reason: a plate over pin/block names smears them).
void FbdBaseItem::DrawBreakpointPlate(QPainter* p)
{
    if (!m_breakpoint) return;
    const QRectF plate = boundingRect().adjusted(-2.0, -2.0, 2.0, 2.0);
    p->save();
    p->setRenderHint(QPainter::Antialiasing, false);
    if (m_breakpointOff) {
        p->setPen(QPen(QColor(0xF0, 0x80, 0x80), 1.2));   // hollow outline: still here, but no stop
        p->setBrush(Qt::NoBrush);
        p->drawRect(plate);
    } else {
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0xF0, 0x80, 0x80));            // LightCoral
        p->drawRect(plate);
    }
    p->restore();
}

// ---- 盒类型图标（CODESYS Options.ShowBoxIcon，默认开）----
//
// 图标来源是工具箱那套内联 glyph 表（maincontrols.cpp MenuIconBody 的键），经
// LadderMenuIcon 渲染 —— 与工具条/右键菜单同一条绘制链，墨线色取自调色板，
// 主题切换自动换色。只映射 24 个内建块；POU 块（blockType 是用户 POU 名）与
// 未知类型没有图标，返回空串。大小写不敏感，与 FbdFindBlock 同一口径（IEC 标识符）。
QString FbdBoxIconKey(const QString& blockType)
{
    const QString t = blockType.trimmed().toUpper();
    static const QHash<QString, QString> kKeys = {
        // 布尔逻辑
        {QStringLiteral("AND"), QStringLiteral("m_and")},
        {QStringLiteral("OR"),  QStringLiteral("m_or")},
        {QStringLiteral("XOR"), QStringLiteral("m_xor")},
        {QStringLiteral("NOT"), QStringLiteral("m_not")},
        // 算术
        {QStringLiteral("ADD"),  QStringLiteral("m_add")},
        {QStringLiteral("SUB"),  QStringLiteral("m_sub")},
        {QStringLiteral("MUL"),  QStringLiteral("m_mul")},
        {QStringLiteral("DIV"),  QStringLiteral("m_div")},
        {QStringLiteral("MOD"),  QStringLiteral("m_mod")},
        {QStringLiteral("MIN"),  QStringLiteral("m_min")},
        {QStringLiteral("MAX"),  QStringLiteral("m_max")},
        {QStringLiteral("MOVE"), QStringLiteral("m_move")},
        // 比较
        {QStringLiteral("EQ"), QStringLiteral("m_eq")},
        {QStringLiteral("NE"), QStringLiteral("m_neq")},
        {QStringLiteral("GT"), QStringLiteral("m_grt")},
        {QStringLiteral("LT"), QStringLiteral("m_les")},
        {QStringLiteral("GE"), QStringLiteral("m_geq")},
        {QStringLiteral("LE"), QStringLiteral("m_leq")},
        // 定时器 / 计数器 / 边沿
        {QStringLiteral("TON"), QStringLiteral("m_ton")},
        {QStringLiteral("TOF"), QStringLiteral("m_tof")},
        {QStringLiteral("CTU"), QStringLiteral("m_ctu")},
        {QStringLiteral("CTD"), QStringLiteral("m_ctd")},
        {QStringLiteral("R_TRIG"), QStringLiteral("m_edge_up")},
        {QStringLiteral("F_TRIG"), QStringLiteral("m_edge_dn")},
    };
    return kKeys.value(t);
}

namespace {

// LadderMenuIcon 每次调用都重建 QSvgRenderer + 三档位图；画布重绘里逐块调用太贵，
// 按"键 + 当前墨线色"缓存：主题切换 = 新键，自然换色，旧档只多占两三个图标。
QIcon CachedBoxIcon(const QString& key)
{
    const QString ck = key + QLatin1Char('@') +
                       QApplication::palette().color(QPalette::WindowText).name();
    static QHash<QString, QIcon> cache;
    const auto it = cache.constFind(ck);
    if (it != cache.constEnd()) return it.value();
    const QIcon icon = LadderMenuIcon(key);
    cache.insert(ck, icon);
    return icon;
}

} // namespace

// ============================ FbdBlockItem ============================

FbdBlockItem::FbdBlockItem(FbdScene* scene, const FbdNode& n)
    : FbdBaseItem(scene, QString::fromStdString(n.id))
{
    ApplyType(n);
    setPos(n.x, n.y);
}

// 类型 -> 引脚基数/扩展输入/EN-ENO/有状态/宽度/提示 的唯一推导处。构造与
// FbdScene::ChangeBlockType 共用这一份：抄两遍就会长出"新建的块与改过类型的块
// 行为不同"的差（改过类型的块留着旧类型的扩展脚，编译器按新类型的引脚表取值）。
void FbdBlockItem::ApplyType(const FbdNode& n)
{
    prepareGeometryChange();   // 改类型会动宽高与行位（构造路径上这句无害）
    m_type = QString::fromStdString(n.blockType);
    m_label = QString::fromStdString(n.label);
    m_hideUnused = n.hideUnused;   // "隐藏未使用参数"随节点落盘（见 FbdNode 注释）
    const FbdBlockInfo* b = FbdFindBlock(n.blockType);
    m_pins = FbdResolveBlockPins(n.blockType);
    if (m_pins.isPou && m_pins.ok) {
        m_baseIn = int(m_pins.in.size());
        m_baseOut = int(m_pins.out.size());
    } else {
        m_baseIn = b ? b->inputs : 2;
        m_baseOut = b ? b->outputs : 1;
    }
    // Extra inputs / EN-ENO are built-in block features: POU pins come from the
    // signature and are fixed, so both flags are dropped there (the compiler
    // reports them as errors instead of silently wiring ghost pins). Loaded
    // counts are NOT clamped to the UI cap: the editor must draw what the file
    // says, or canvas and compiler would disagree.
    if (b != nullptr) {
        m_extraIn = qMax(0, n.extraInputs);
        m_en = n.hasEn;
    } else {
        // 扩展输入与 EN/ENO 是**内建块**的功能（POU 块的引脚来自签名，固定）：换到非内建
        // 类型时不关掉这两个标志，编译器就会收到"POU 块带 EN/扩展脚"的节点并点名报错。
        m_extraIn = 0;
        m_en = false;
    }
    m_in = m_baseIn + m_extraIn + (m_en ? 1 : 0);
    m_out = m_baseOut + (m_en ? 1 : 0);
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
    else
        tip += tr("\n右键“引脚布局”可装载 EN/ENO%1")
                   .arg(CanExtend() ? tr("、增删扩展输入引脚（标题带右上角的 +/−）")
                                    : QString());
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

// 盒类型图标：开关关 / 该类型没有图标 → 无（画与不画、标题是否让位都看这一处）。
// 矩形留在 boundingRect 之内（左槽，与标题带同高），FBD 图元被裁在自己的框里，
// 挂到框外会被裁掉。
bool FbdBlockItem::HasBoxIcon() const
{
    return ladderapp::EditorSettings::FbdShowBoxIcon() && !FbdBoxIconKey(m_type).isEmpty();
}

QRectF FbdBlockItem::BoxIconRect() const
{
    if (!HasBoxIcon()) return QRectF();
    const QRectF r = boundingRect();
    return QRectF(r.left() + 3, r.top() + (kHeaderH - kBoxIcon) / 2.0, kBoxIcon, kBoxIcon);
}

// "+"/"−" expand-input buttons in the title band (CODESYS shows the same pair
// as "(- ... +"). enabled=false means the action is blocked right now (the last
// extra pin is wired), so the button is drawn dimmed: visible but inert.
static void DrawExtendButton(QPainter* p, const QRectF& rr, bool plus, bool enabled)
{
    if (rr.isNull()) return;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    QColor ink(0xec, 0xec, 0xec);
    if (!enabled) ink.setAlpha(110);
    p->setPen(QPen(ink, 1.2));
    p->setBrush(QColor(255, 255, 255, 36));
    p->drawRoundedRect(rr, 3, 3);
    const QPointF c = rr.center();
    const qreal h = rr.width() * 0.27;
    p->drawLine(QPointF(c.x() - h, c.y()), QPointF(c.x() + h, c.y()));
    if (plus)
        p->drawLine(QPointF(c.x(), c.y() - h), QPointF(c.x(), c.y() + h));
    p->restore();
}

// 标题带里"类型名"那格：右侧让给 +/− 扩展按钮，左侧让给块图标（有图标时居中标题
// 也让出同样的宽度）。paint 与就地编辑命中都走这里。
QRectF FbdBlockItem::TitleTextRect() const
{
    const QRectF r = boundingRect();
    QRectF titleR(r.left(), r.top(), r.width(), kHeaderH);
    if (CanExtend()) titleR.adjust(0, 0, -(kExtBtn * 2 + 7), 0);
    const QRectF iconR = BoxIconRect();
    if (!iconR.isNull()) titleR.adjust(kBoxIcon + 6, 0, 0, 0);
    return titleR;
}

void FbdBlockItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    const QColor accent = BlockColor(m_type);

    DrawBreakpointPlate(p);
    p->setRenderHint(QPainter::Antialiasing);
    // 描边三态：诊断红 > 选中色 > 类目色（见 FbdBaseItem::ErrorColor 的说明）
    p->setPen(QPen(hasError() ? ErrorColor() : (isSelected() ? NodeSelColor() : accent),
                   hasError() ? 2.5 : (isSelected() ? 2.0 : 1.2)));
    p->setBrush(NodeBodyColor());
    p->drawRoundedRect(r, 7, 7);

    // 标题带
    p->save();
    p->setPen(Qt::NoPen);
    p->setBrush(accent.darker(145));
    p->drawRoundedRect(QRectF(r.left(), r.top(), r.width(), kHeaderH), 7, 7);
    p->setClipRect(QRectF(r.left(), r.top(), r.width(), kHeaderH), Qt::IntersectClip);
    p->drawRect(QRectF(r.left(), r.top() + kHeaderH - 7, r.width(), 7));
    p->restore();

    // Reserve the button slots at top right so the centered title never covers them
    QRectF titleR = TitleTextRect();
    // Box-type icon in the title band's left slot (CODESYS Options.ShowBoxIcon, default
    // on). Kept inside boundingRect: FBD figures are clipped to their frame, so an icon
    // hung outside it would be cut off. The centered title gives up the same slot width.
    const QRectF iconR = BoxIconRect();
    if (!iconR.isNull())
        CachedBoxIcon(FbdBoxIconKey(m_type)).paint(p, iconR.toRect(), Qt::AlignCenter, QIcon::Normal);
    p->setPen(QColor(0xf4, 0xf7, 0xfb));
    p->drawText(titleR, Qt::AlignCenter, m_type);
    // Extend buttons: "−" left, "+" right; minus only with extra pins, dimmed when blocked
    DrawExtendButton(p, MinusButtonRect(), false, CanRemoveExtraInput());
    DrawExtendButton(p, PlusButtonRect(), true, true);

    // Pins and pin names: dynamic column width based on block width so left/right labels
    // never collide on narrow blocks or get needlessly clipped on wide blocks.
    const QFontMetricsF pinFm(p->font());
    const qreal pinColW = qMax<qreal>(22.0, r.width() * 0.5 - 12.0);
    const auto drawPins = [&](bool output) {
        const std::vector<int> vis = VisiblePins(output);
        for (int idx : vis) {
            const QPointF c = PinPos(output, idx);
            p->setBrush(output ? Canvas::Color(Canvas::Fbd, Canvas::FbdAccentArith)
                               : Canvas::Color(Canvas::Fbd, Canvas::FbdAccentBool));
            p->setPen(QPen(NodeBodyColor(), 1.2));
            p->drawEllipse(c, kPinR, kPinR);
            p->setPen(NodePinNameColor());
            const QString label = pinFm.elidedText(PinName(output, idx), Qt::ElideRight, pinColW);
            p->drawText(QRectF(output ? c.x() - 8.0 - pinColW : c.x() + 8.0,
                               r.top() + kHeaderH + VisibleRow(output, idx) * kRowH,
                               pinColW, kRowH),
                        Qt::AlignVCenter | (output ? Qt::AlignRight : Qt::AlignLeft),
                        label);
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

// ---- Extra input pins / EN-ENO (built-ins; layout = [lib pins][extra][EN]) ----
//
// The item owns layout and painting only; edge remapping and undo snapshots go
// through the scene helpers (FbdScene::AddBlockExtraInput etc.). The compiler
// uses the same layout (FbdCompiler's nodePinCount), so both sides must keep
// agreeing that "EN sits after the extra pins".

// Same extensibility test as FbdCompiler (FbdBlockExtensible): menu, hotspots and
// compiler share it.
bool FbdBlockItem::CanExtend() const
{
    return !m_pins.isPou && ladderapp::FbdBlockExtensible(m_type.toStdString());
}

// Can the last extra pin be removed? A wire on the doomed row blocks removal:
// dropping the pin would leave that edge out of range (unpaintable and a compile
// error -- worse than asking the user to unhook first). The test reads the
// scene-pushed connection mask, which updateEdgePaths recomputes on every change.
bool FbdBlockItem::CanRemoveExtraInput() const
{
    if (m_extraIn <= 0) return false;
    return !m_connIn.contains(m_baseIn + m_extraIn - 1);
}

// "+"/"−" hotspots (item-local rects in the title band). A hidden button returns
// an empty rect (an empty rect never contains a point), so painting and hit
// testing stay consistent by construction.
QRectF FbdBlockItem::PlusButtonRect() const
{
    if (!CanExtend() || m_extraIn >= MaxExtraInputs()) return QRectF();
    const QRectF r = boundingRect();
    return QRectF(r.right() - 3 - kExtBtn, r.top() + (kHeaderH - kExtBtn) / 2.0,
                  kExtBtn, kExtBtn);
}

QRectF FbdBlockItem::MinusButtonRect() const
{
    if (!CanExtend() || m_extraIn <= 0) return QRectF();
    const QRectF r = boundingRect();
    return QRectF(r.right() - 3 - kExtBtn * 2 - 2, r.top() + (kHeaderH - kExtBtn) / 2.0,
                  kExtBtn, kExtBtn);
}

int FbdBlockItem::HitExtendButton(const QPointF& scenePos) const
{
    const QPointF local = mapFromScene(scenePos);
    if (PlusButtonRect().contains(local)) return 1;
    if (MinusButtonRect().contains(local)) return 2;
    return 0;
}

bool FbdBlockItem::SetExtraInputs(int n)
{
    if (!CanExtend()) return false;
    n = qBound(0, n, MaxExtraInputs());
    if (n == m_extraIn) return false;
    prepareGeometryChange();   // row count changed: bounds and edge endpoints move
    m_extraIn = n;
    m_in = m_baseIn + m_extraIn + (m_en ? 1 : 0);
    update();
    // No edge rebuild here: EN sits after the extra pins, so index remapping is
    // the scene's job -- doing it locally would paint a frame whose paths use the
    // new rows while the edge list still points at the old ones.
    return true;
}

bool FbdBlockItem::SetEn(bool on)
{
    if (m_pins.isPou) return false;   // built-ins only (same rule as the compiler)
    if (m_en == on) return false;
    prepareGeometryChange();
    m_en = on;
    m_in = m_baseIn + m_extraIn + (m_en ? 1 : 0);
    m_out = m_baseOut + (m_en ? 1 : 0);
    update();
    return true;
}

// Pin display name: POU blocks use the signature names, built-ins the library.
// Extra pins continue the library naming (IN3, IN4...): all five extensible
// built-ins name their pins IN<k>, so the next free number is idx+1. EN/ENO are
// drawn by those two names. Anything else (POU without signature) falls back to
// the plain index.
QString FbdBlockItem::PinName(bool output, int idx) const
{
    if (output) {
        if (m_en && idx == EnoPinIndex()) return QStringLiteral("ENO");
        const auto names = m_pins.isPou && m_pins.ok ? m_pins.out
                                                     : FbdOutputPins(m_type.toStdString());
        return idx < int(names.size()) ? QString::fromStdString(names[idx])
                                       : QString::number(idx);
    }
    if (m_en && idx == EnPinIndex()) return QStringLiteral("EN");
    const auto names = m_pins.isPou && m_pins.ok ? m_pins.in
                                                 : FbdInputPins(m_type.toStdString());
    if (idx < int(names.size())) return QString::fromStdString(names[idx]);
    if (!m_pins.isPou && idx < m_baseIn + m_extraIn && !names.empty())
        return QStringLiteral("IN") + QString::number(idx + 1);
    return QString::number(idx);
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

    // Pin names all come from PinName (extra IN3..., EN/ENO naming -- same exit as the canvas)
    QStringList lines;
    lines << tr("块类型：%1%2").arg(m_type,
                                   m_pins.isPou ? tr("（POU 块）") : QString());
    auto pinLine = [&](bool output) {
        QStringList ns;
        const int count = output ? m_out : m_in;
        for (int i = 0; i < count; ++i) ns << PinName(output, i);
        lines << tr("%1 %2 个：%3")
                     .arg(output ? tr("输出") : tr("输入"))
                     .arg(count)
                     .arg(ns.join(QStringLiteral(", ")));
    };
    pinLine(false);
    pinLine(true);
    lines << tr("该类型块无实例状态，无需属性。");
    if (!m_pins.isPou) {
        lines << tr("右键“引脚布局”可装载 EN/ENO%1。")
                     .arg(CanExtend() ? tr("，标题带右上角的 +/− 可增删扩展输入引脚")
                                      : QString());
    }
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
        n.breakpoint = it->hasBreakpoint();      // breakpoints travel with the clipboard (copying a subgraph that has some)
        n.breakpointOff = it->breakpointOff();
        if (auto* b = qobject_cast<const FbdBlockItem*>(it)) {
            n.blockType = b->blockType().toStdString();
            n.label = b->label().toStdString();
            n.hideUnused = b->IsHideUnused();
            n.extraInputs = b->ExtraInputs();   // pin layout travels with the node (or copy loses it)
            n.hasEn = b->HasEn();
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
    // Anchor = the clip's min corner (topmost-leftmost), same rule as the SFC
    // canvas and the copy-side minPos - not the first node in the clip, whose
    // list order is arbitrary.
    double x0 = 0, y0 = 0;
    bool first = true;
    for (const auto& n : sub.nodes) {
        if (first) {
            x0 = n.x;
            y0 = n.y;
            first = false;
        } else {
            x0 = qMin(x0, n.x);
            y0 = qMin(y0, n.y);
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
        if (c.kind == "block") {
            auto* blk = new FbdBlockItem(this, c);
            if (blk->HasState()) {
                QString desired = blk->label();
                if (desired.isEmpty()) desired = blk->blockType();
                const QString uniq = MakeUniqueInstanceName(desired);
                if (uniq != blk->label()) blk->setLabel(uniq);
            }
            it = blk;
        } else if (c.kind == "var") it = new FbdVarItem(this, c);
        else if (c.kind == "const") it = new FbdConstItem(this, c);
        else if (c.kind == "out") it = new FbdOutItem(this, c);
        if (it == nullptr) continue;
        it->setBreakpoint(c.breakpoint, c.breakpointOff);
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
        ne.mod = e.mod;   // the modifier is part of the edge: dropping it desyncs paste from source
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

// 强制 / 准备值标记（CODESYS 口径）：红底反白 "F" 与蓝底反白 "<值>"，与 LD 侧
// draw.cpp 的 DrawForceBadge / DrawPreparedBadge 同色同形。画在名字行内**右对齐**
// —— 图元绘制被裁在 boundingRect 之内，把角标挂到框外会被直接裁掉（LD 那张是
// 独立一层，不受此限，别照搬它的"贴芯片右缘外侧"）。
// 先画准备值（最右），F 再往左排 —— 与 LD 的排布一致（F 在左、<值> 在右）。
// 纯显示：不参与求值，值仍只走 setLiveValues。
static void DrawForceBadges(QPainter* p, const QRectF& nameRow, bool forced,
                            const QString& prepared)
{
    if (!forced && prepared.isEmpty()) return;
    p->save();
    p->setRenderHint(QPainter::Antialiasing, false);
    QFont f = p->font();
    f.setPointSizeF(qMax(6.0, f.pointSizeF() - 3.0));
    f.setBold(true);
    p->setFont(f);
    const QFontMetricsF fm(p->font());
    const qreal h = qMin<qreal>(13.0, qMax<qreal>(9.0, nameRow.height() - 2.0));
    const qreal y = nameRow.center().y() - h / 2.0;
    qreal x = nameRow.right() - 2.0;   // 从右往左排
    const auto badge = [&](const QString& text, const QColor& bg) {
        const qreal w = fm.horizontalAdvance(text) + 6.0;
        const QRectF r(x - w, y, w, h);
        p->setPen(Qt::NoPen);
        p->setBrush(bg);
        p->drawRect(r);
        p->setPen(QPen(QColor(0xFF, 0xFF, 0xFF)));
        p->drawText(r, Qt::AlignCenter, fm.elidedText(text, Qt::ElideRight, int(w) - 4));
        x -= (w + 2.0);
    };
    if (!prepared.isEmpty())
        badge(QStringLiteral("<%1>").arg(prepared), QColor(0x2B, 0x5F, 0xC4));   // 准备值蓝
    if (forced)
        badge(QStringLiteral("F"), QColor(0xD1, 0x34, 0x38));                     // 强制红
    p->restore();
}

// 标记只在名字行内画（不越 boundingRect），所以不需要 prepareGeometryChange ——
// 与 setLive 不同，图元尺寸不变，连线端点也不动。
void FbdVarItem::setForceMark(bool forced, const QString& prepared)
{
    if (m_forced == forced && m_prepared == prepared) return;
    m_forced = forced;
    m_prepared = prepared;
    update();
}

// 芯片的增删会让节点变高/变矮：先通知场景（它要重算连线端点），再重画。
// 高度变了必须 prepareGeometryChange：自定义 boundingRect 的图元在改尺寸前
// 不通知，场景索引里的旧包围盒就留着，连线端点与命中检测都会偏。
// QGraphicsItem 没有 updateGeometry（那是 QWidget 的），别照抄 QWidget 的写法。
bool FbdVarItem::setLive(const QString& text)
{
    if (m_live == text) return false;
    prepareGeometryChange();
    m_live = text;
    update();
    return true;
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
    DrawBreakpointPlate(p);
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
    DrawForceBadges(p, nameRow, m_forced, m_prepared);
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
    DrawBreakpointPlate(p);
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
    return ApplyConstText(s, parent);
}

// 解析并落地一个字面量。对话框与就地提交（FbdScene::CommitInlineText 的 ConstValue 格）
// 共用这一份判据：两条路各写一遍就会"双击能改、就地改不了"或反之，而两边都会把同一个
// 文本写进同一个节点。
bool FbdConstItem::ApplyConstText(const QString& raw, QWidget* parent)
{
    const QString t = raw.trimmed();
    // 去掉 IEC 的数字分隔符（1_000_000）再解析
    QString plain = t;
    plain.remove(QLatin1Char('_'));
    if (plain.isEmpty()) {
        QMessageBox::warning(parent, tr("常量"), tr("“%1” 不是合法数值。").arg(t));
        return false;
    }
    const bool oldWasLit = !m_litText.isEmpty();
    QString newLit;
    long long newValue = 0;
    double newRealValue = 0.0;
    bool newIsReal = false;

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
        newLit = plain;
        newValue = ms;
    } else {
        bool numOk = false;
        const qlonglong v = plain.toLongLong(&numOk, 0);   // base 0：认 0x / 0b / 0 前缀
        if (numOk) {
            newValue = v;
        } else {
            bool dOk = false;
            const double d = plain.toDouble(&dOk);
            if (!dOk) {
                QMessageBox::warning(parent, tr("常量"),
                                     tr("“%1” 不是合法数值（整数或 REAL 字面量）。").arg(t));
                return false;
            }
            newRealValue = d;
            newIsReal = true;
        }
    }

    if (m_litText == newLit && m_isReal == newIsReal &&
        (newIsReal ? (m_realValue == newRealValue) : (m_value == newValue))) {
        return false;
    }
    const bool widthChanged = (oldWasLit != !newLit.isEmpty());
    if (widthChanged) prepareGeometryChange();
    m_litText = newLit;
    m_value = newValue;
    m_realValue = newRealValue;
    m_isReal = newIsReal;
    update();
    if (widthChanged && m_scene != nullptr) m_scene->RebuildEdges();
    return true;
}

bool FbdOutItem::setLive(const QString& text)
{
    if (m_live == text) return false;
    prepareGeometryChange();   // 见 FbdVarItem::setLive 的说明
    m_live = text;
    update();
    return true;
}

// 见 FbdVarItem::setForceMark：标记只落在名字行内，尺寸不变，无需几何通知
void FbdOutItem::setForceMark(bool forced, const QString& prepared)
{
    if (m_forced == forced && m_prepared == prepared) return;
    m_forced = forced;
    m_prepared = prepared;
    update();
}

qreal FbdOutItem::Height() const { return NodeHeight(!m_live.isEmpty()); }
QRectF FbdOutItem::boundingRect() const { return QRectF(0, 0, NodeWidthFor(m_live), Height()); }

void FbdOutItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    const QRectF r = boundingRect();
    DrawBreakpointPlate(p);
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
    DrawForceBadges(p, nameRow, m_forced, m_prepared);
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

// ---- Edge path: cubic bezier (default) vs ortho polyline (H-V-H) ----
// Shared by the committed path (UpdatePath) and the drag preview: previewing a
// different shape than what lands would replay the "connects on screen, snaps
// elsewhere on release" bug (same lesson as the LD side).
static QPainterPath BuildFbdEdgePath(const QPointF& p1, const QPointF& p2, bool ortho)
{
    QPainterPath path(p1);
    if (!ortho) {
        const qreal dx = qMax<qreal>(40, qAbs(p2.x() - p1.x()) / 2);
        path.cubicTo(p1 + QPointF(dx, 0), p2 - QPointF(dx, 0), p2);
        return path;
    }
    constexpr qreal kStub = 20.0;
    if (p2.x() < p1.x() + kStub) {
        // 反向边：5 段绕行（右出桩 -> 绕到中间/上方通道 -> 水平回拉 -> 对齐目标行 -> 入桩）
        const qreal outX = p1.x() + kStub;
        const qreal inX = p2.x() - kStub;
        const qreal midY = qAbs(p2.y() - p1.y()) >= 48.0
                               ? (p1.y() + p2.y()) / 2.0
                               : qMin(p1.y(), p2.y()) - 48.0;
        path.lineTo(outX, p1.y());
        path.lineTo(outX, midY);
        path.lineTo(inX, midY);
        path.lineTo(inX, p2.y());
        path.lineTo(p2);
        return path;
    }
    // H-V-H: run to mid x, change row vertically, run into the pin (CODESYS-style routing)
    const qreal midX = (p1.x() + p2.x()) / 2;
    path.lineTo(midX, p1.y());
    path.lineTo(midX, p2.y());
    path.lineTo(p2);
    return path;
}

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
    setPath(BuildFbdEdgePath(p1, p2, scene->OrthoRouting()));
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
        const QSize tilePx(qMax(1, qRound(step * dpr)), qMax(1, qRound(step * dpr)));
        m_gridTile = QImage(tilePx, QImage::Format_ARGB32_Premultiplied);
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

// This POU's declaration table (lowercase name -> type text). The edge context
// menu disables modifier entries that clash with the compiler's semantics based
// on it -- the test is shared (FbdIsRealTypeText), so the two never disagree.
void FbdScene::setDeclTypes(const std::map<std::string, std::string>& lower)
{
    m_declTypes = lower;
}

// Is name declared as a scalar real? Unknown = false (same "never guess" rule as the compiler).
bool FbdScene::IsRealDecl(const QString& name) const
{
    const auto it = m_declTypes.find(name.toLower().toStdString());
    return it != m_declTypes.end() && ladderapp::FbdIsRealTypeText(it->second);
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

// F9 tri-state: none -> breakpoint -> disabled breakpoint -> none (disabled = mark kept, debugger skips).
// Only block/out qualify: var/const are pure sources emitting no op, so a breakpoint on them
// would never stop (same rule as FbdNodeSpan's "nodes that emit no op are not in the table").
// If the selection mixes in pure-source nodes, reject the whole batch instead of applying to
// some -- half applied plus a half error is harder to explain than doing nothing.
bool FbdScene::ToggleBreakpointOnSelected(QString* why)
{
    QList<FbdBaseItem*> hits;
    for (QGraphicsItem* it : selectedItems()) {
        FbdBaseItem* base = qgraphicsitem_cast<FbdBaseItem*>(it);
        if (base != nullptr) hits.append(base);
    }
    if (hits.isEmpty()) {
        if (why) *why = tr("先在画布上选中功能块或输出节点");
        return false;
    }
    for (FbdBaseItem* it : hits) {
        const QString k = it->kind();
        if (k != QLatin1String("block") && k != QLatin1String("out")) {
            if (why) *why = tr("“%1” 不产生指令，断了也不会停 —— 断点只能打在"
                               "功能块或输出节点上").arg(it->id());
            return false;
        }
    }
    for (FbdBaseItem* it : hits) {
        if (!it->hasBreakpoint()) it->setBreakpoint(true, false);
        else if (!it->breakpointOff()) it->setBreakpoint(true, true);
        else it->setBreakpoint(false, false);
    }
    return true;
}

// "Clear all": used by the debug panel's button, which promises to clear every POU's breakpoints --
// canvas marks included. Without this exit the marks would survive the clear and (now that element
// breakpoints reach the device) keep stopping it while the summary table says there is nothing left.
bool FbdScene::ClearBreakpoints()
{
    bool changed = false;
    for (FbdBaseItem* it : m_items) {
        if (!it->hasBreakpoint() && !it->breakpointOff()) continue;
        it->setBreakpoint(false, false);
        changed = true;
    }
    return changed;
}

// Write/force target: the canvas only hands over "variable name + value text + freeze?"; the actual
// dispatch (local-sim force table / local runtime / device ForceVars) is the host's single
// writeOrForceVar.
bool FbdScene::writeOperandValue(FbdBaseItem* item, const QString& text, bool force,
                                 QString* why)
{
    const QString name = item != nullptr ? item->operandName() : QString();
    if (name.isEmpty()) {
        if (why) *why = tr("这一枚图元上不是一个可写的工程变量");
        return false;
    }
    if (!m_valueWrite) {
        if (why) *why = tr("宿主没有给写值出口");
        return false;
    }
    return m_valueWrite(name, text, force, why);
}

// 释放强制：与写值同一个立场 —— 画布只交出"变量名"，撤哪条通路上的强制由宿主的
// releaseOneForce 判（本机仿真强制表 / 本机运行时 / 设备 LA1 三处它都认得）。
bool FbdScene::IsOperandForced(const QString& name) const
{
    if (name.isEmpty()) return false;
    return m_forced.count(name.toLower().toStdString()) > 0;
}

bool FbdScene::releaseOperandValue(FbdBaseItem* item, QString* why)
{
    const QString name = item != nullptr ? item->operandName() : QString();
    if (name.isEmpty()) {
        if (why) *why = tr("这一枚图元上不是一个工程变量，没有可释放的强制");
        return false;
    }
    if (!m_valueRelease) {
        if (why) *why = tr("宿主没有给释放强制的出口");
        return false;
    }
    return m_valueRelease(name, why);
}

// Collect the value -> dispatch -> pop the reason on failure. Collection lives here rather than in
// the host because only the canvas knows the chip's current text, and writes usually just tweak it
// (REAL decimals, T# durations, quoted STRINGs -- typing from scratch is where formats go wrong).
void FbdScene::AskAndWriteValue(FbdBaseItem* hit, bool force)
{
    const QString name = hit != nullptr ? hit->operandName() : QString();
    if (name.isEmpty()) return;
    const auto it = m_live.constFind(name.toLower());
    bool ok = false;
    const QString text = QInputDialog::getText(
        views().isEmpty() ? nullptr : views().first(),
        force ? tr("强制值") : tr("写入值"),
        tr("%1 的新值").arg(name), QLineEdit::Normal,
        it != m_live.constEnd() ? it.value() : QString(),
        &ok);
    if (!ok) return;
    QString why;
    if (!writeOperandValue(hit, text, force, &why)) {
        QWidget* parent = views().isEmpty() ? nullptr : views().first();
        QMessageBox::warning(parent, force ? tr("强制值") : tr("写入值"),
                             why.isEmpty() ? tr("没能下发（原因未知）") : why);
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
// 旧入口（自检/兼容）：自己把 std::map 小写化后交给共享表那条路。
void FbdScene::setLiveValues(const std::map<std::string, std::string>& lowerText)
{
    QMap<QString, QString> live;
    for (const auto& kv : lowerText)
        live.insert(QString::fromStdString(kv.first).toLower(),
                    QString::fromStdString(kv.second));
    setLiveValuesLowered(live);
}

// 共享帧表的入口（宿主一帧只建一张小写表，见 EditorWindow::BuildLiveQ）：
// 同值重推是稳态的绝对多数 —— 判等成立就整轮不跑，图元缓存与连线一笔不掏。
// 返回 true = 表变了、真的摊过一次。
bool FbdScene::setLiveValuesLowered(const QMap<QString, QString>& live)
{
    if (m_live == live) return false;
    m_live = live;
    ApplyLiveValues();
    return true;
}

// 把 m_live 摊到 var/out 图元。
// 文本变了的图元必须作废离屏缓存 —— 芯片每拍都在变，缓存住就是"值不更新"。
// 节点高度随芯片增删而变（多一行/少一行），所以要重算连线端点。
// LoadGraph 之后也要调（同 applyForceMarks 的理由：切页/撤销回放会重建整张图）。
void FbdScene::ApplyLiveValues()
{
    // 在线监视 30ms 一拍：真值多半不变。以前每个 var/out 都无条件丢一次缓存
    // （NoCache↔DeviceCoordinateCache），块图元也跟着掉，再加一趟全图重算连线 ——
    // 值不变时这一整轮在像素上什么都不会改。现在只让"文本真变了"的图元掏钱。
    bool geomChanged = false;
    for (FbdBaseItem* it : m_items) {
        // 表的键是 QString（小写名），图元上的名字保留用户原样 —— 查表必须
        // 先小写（与 applyForceMarks 同口径）。不转的话 "LV" 查不到 "lv"，
        // 取回空文本 ⇒ 每一拍都算"变了"，缓存白丢一轮（判据：同值推送不重置缓存）。
        const auto apply = [&](const QString& name, FbdBaseItem* item) {
            const auto i2 = m_live.constFind(name.toLower());
            const QString text = i2 == m_live.constEnd() ? QString() : i2.value();
            const QSizeF oldSize = item->boundingRect().size();
            bool changed = false;
            if (auto* v = dynamic_cast<FbdVarItem*>(item)) changed = v->setLive(text);
            else if (auto* o = dynamic_cast<FbdOutItem*>(item)) changed = o->setLive(text);
            if (!changed) return;
            if (item->boundingRect().size() != oldSize) geomChanged = true;
            // NoCache -> DeviceCoordinateCache 的来回切换强制丢弃旧位图
            // （芯片每拍都在变，缓存住就是"值不更新"）
            item->setCacheMode(QGraphicsItem::NoCache);
            item->setCacheMode(QGraphicsItem::DeviceCoordinateCache);
        };
        if (auto* v = dynamic_cast<FbdVarItem*>(it)) apply(v->name(), it);
        else if (auto* o = dynamic_cast<FbdOutItem*>(it)) apply(o->name(), it);
    }
    if (geomChanged)
        updateEdgePaths(/*updatePins=*/false);   // 节点尺寸变了（芯片增删或宽度变化），连线端点跟着动
}

// 把强制/准备表摊到 var/out 图元。表按小写建键（与 m_live 同口径），名字取自图元。
// 只有 var/out 有"一个可写的操作数"：块引脚是形参槽、常量不可写，两者在写值入口就被
// 挡掉（见 writeOperandValue），这里自然也不给它们挂标记。
void FbdScene::applyForceMarks()
{
    for (FbdBaseItem* it : m_items) {
        QString name;
        if (auto* v = dynamic_cast<FbdVarItem*>(it)) name = v->name();
        else if (auto* o = dynamic_cast<FbdOutItem*>(it)) name = o->name();
        else continue;
        const std::string k = name.toLower().toStdString();
        const auto fi = m_forced.find(k);
        const auto pi = m_prepared.find(k);
        const bool forced = fi != m_forced.end();
        const QString prep =
            pi != m_prepared.end() ? QString::fromStdString(pi->second) : QString();
        if (auto* v = dynamic_cast<FbdVarItem*>(it)) v->setForceMark(forced, prep);
        else if (auto* o = dynamic_cast<FbdOutItem*>(it)) o->setForceMark(forced, prep);
    }
}

// 强制 / 准备值标记下发（与 setLiveValues 平行的第二条纯显示通道）：键统一小写，
// 存起来供 LoadGraph 重放，再摊到现有图元。不影响求值，也不动 ops/连线。
void FbdScene::setForceMarks(const std::map<std::string, std::string>& forced,
                             const std::map<std::string, std::string>& prepared)
{
    const auto lower = [](const std::map<std::string, std::string>& in) {
        std::map<std::string, std::string> out;
        for (const auto& kv : in) {
            std::string k = kv.first;
            for (auto& c : k) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
            out[k] = kv.second;
        }
        return out;
    };
    m_forced = lower(forced);
    m_prepared = lower(prepared);
    applyForceMarks();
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
    // 锁定时把可能正在进行的连线拖拽收掉（临时橡皮筋留在图上会一直误导人）；
    // 若正在改接既有连线，先恢复其可见性，避免该连线永久隐身。
    if (m_dragLine != nullptr) {
        removeItem(m_dragLine);
        delete m_dragLine;
        m_dragLine = nullptr;
    }
    if (m_dragEdge != nullptr)
        m_dragEdge->setVisible(true);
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
    // The only exception is "write value / force value": those only start to make sense after login, so
    // they are offered only in this state, and only to var/out items whose name is a project variable.
    if (m_locked) {
        const QPointF spv = event->scenePos();
        FbdBaseItem* hitv = nullptr;
        for (QGraphicsItem* gi : items(spv)) {
            if (auto* fb = qgraphicsitem_cast<FbdBaseItem*>(gi)) {
                hitv = fb;
                break;
            }
        }
        if (hitv != nullptr) {
            QMenu menu;
            QAction* wAct = nullptr;
            QAction* fAct = nullptr;
            QAction* rAct = nullptr;
            if (!hitv->operandName().isEmpty() && m_valueWrite) {
                wAct = menu.addAction(tr("写入值…"));
                wAct->setToolTip(tr("改这一格一次：下一拍被程序或输入覆盖，不带 F 标记"));
                fAct = menu.addAction(tr("强制值…"));
                fAct->setToolTip(tr("冻结这一格：程序与输入都写不进去，直到释放"));
                // 第三条：就地释放这一格的强制。原来只有监视表右键与调试菜单「释放值」
                //（全量）两条路，画布上看得到 F 角标却要在别处找那一格。
                rAct = menu.addAction(tr("释放强制"));
                rAct->setToolTip(tr("撤销这一格的冻结，让它回到被程序回写"));
                rAct->setEnabled(m_valueRelease &&
                                 IsOperandForced(hitv->operandName()));
            }
            // 单步到此（一次性断点 + 继续，CODESYS 的 Step to this element）：右键落点那枚的
            // id 交宿主，落点校验（纯数据源/展开后不独占指令）也在宿主那边做，被拒时它给
            // 状态栏一句原因。宿主没注入钩子 = 调试通路没开，菜单里干脆不出现。
            QAction* stepAct = nullptr;
            if (m_elementStep) {
                if (wAct != nullptr || fAct != nullptr || rAct != nullptr)
                    menu.addSeparator();
                stepAct = menu.addAction(tr("单步到此"));
                stepAct->setStatusTip(tr("继续运行，停在这一枚（一次性；命中即撤，"
                                         "不进断点表）"));
            }
            QAction* chosen = menu.exec(event->screenPos());
            if (chosen == wAct || chosen == fAct)
                AskAndWriteValue(hitv, chosen == fAct);
            else if (chosen == rAct) {
                QString why;
                if (!releaseOperandValue(hitv, &why)) {
                    QWidget* parent = views().isEmpty() ? nullptr : views().first();
                    QMessageBox::warning(parent, tr("释放强制"),
                                         why.isEmpty() ? tr("没能释放（原因未知）") : why);
                }
            } else if (stepAct != nullptr && chosen == stepAct) {
                m_elementStep(hitv->id());
            }
        }
        event->accept();
        return;
    }
    const QPointF sp = event->scenePos();
    // ---- Edge: disconnect / pin modifier (Del after selecting is the other exit) ----
    for (FbdEdgeItem* ei : m_edges) {
        if (!ei->shape().contains(ei->mapFromScene(sp)))
            continue;
        const FbdEdge& ed = ei->edge();
        FbdBaseItem* dst = itemById(QString::fromStdString(ed.to));
        // Modifier menu enable-state mirrors FbdCompiler's validation: anything
        // clickable here compiles without an error later -- single source of
        // truth, both sides call FbdComputeRealness (FbdModel). Block outputs
        // count as sources too (a REAL-typed chain from ADD/MOVE or a POU
        // return), which is what the compiler checks as well.
        const bool outTarget = dst != nullptr && dst->kind() == QLatin1String("out");
        bool srcReal = false;
        {
            const ladderapp::FbdGraph g = Graph();
            const auto declIsReal = [this](const std::string& nm) {
                return IsRealDecl(QString::fromStdString(nm));
            };
            const ladderapp::FbdRealness rn =
                ladderapp::FbdComputeRealness(g, declIsReal, &CatalogPouOutIsReal);
            for (const auto& n : g.nodes) {
                if (n.id != ed.from) continue;
                srcReal = ladderapp::FbdSourceIsReal(n, ed.fromPin, rn, declIsReal);
                break;
            }
        }
        bool dstReal = false;
        if (auto* o = qobject_cast<FbdOutItem*>(dst)) dstReal = IsRealDecl(o->name());

        QMenu menu;
        QAction* del = menu.addAction(AppIcons::Get(QStringLiteral("tb_delete")),
                                      tr("断开连线（删除）"));
        QMenu* modMenu = menu.addMenu(tr("引脚修饰"));
        const QString cur = QString::fromStdString(ed.mod).toUpper();
        QAction* aNone = modMenu->addAction(tr("无修饰"));
        modMenu->addSeparator();
        QAction* aN = modMenu->addAction(tr("N — 取反"));
        QAction* aS = modMenu->addAction(tr("S — 置位（条件置位）"));
        QAction* aR = modMenu->addAction(tr("R — 复位（条件复位）"));
        QAction* aP = modMenu->addAction(tr("P — 上升沿"));
        QAction* aF = modMenu->addAction(tr("F — 下降沿"));
        const std::pair<QAction*, QString> mods[] = {
            {aNone, QString()},        {aN, QStringLiteral("N")},
            {aS, QStringLiteral("S")}, {aR, QStringLiteral("R")},
            {aP, QStringLiteral("P")}, {aF, QStringLiteral("F")}};
        QHash<QAction*, QString> modAct;
        for (const auto& [act, val] : mods) {
            act->setCheckable(true);
            act->setChecked(cur == val);
            modAct.insert(act, val);
        }
        // S/R is a conditional write of the target: out targets only, reals
        // rejected on either side -- the target declaration AND the condition
        // value both mirror FbdCompiler's two S/R refusals. Disabled entries
        // explain why.
        const bool srOk = outTarget && !dstReal && !srcReal;
        aS->setEnabled(srOk);
        aR->setEnabled(srOk);
        if (!srOk) {
            const QString why = !outTarget
                                    ? tr("S/R 只能作用于输出赋值节点（把值写回"
                                         "目标变量的连线）")
                                    : dstReal
                                          ? tr("目标声明为实型：置位/复位是位语义")
                                          : tr("条件值来自实型：置位/复位是位语义");
            aS->setToolTip(why);
            aR->setToolTip(why);
        }
        // N/P/F are bit semantics: rejected on real sources.
        aN->setEnabled(!srcReal);
        aP->setEnabled(!srcReal);
        aF->setEnabled(!srcReal);
        if (srcReal) {
            const QString why = tr("实型值不能取反 / 做边沿检测");
            aN->setToolTip(why);
            aP->setToolTip(why);
            aF->setToolTip(why);
        }
        menu.setToolTipsVisible(true);

        QAction* chosen = menu.exec(event->screenPos());
        if (chosen == del) {
            removeItem(ei);
            m_edges.removeOne(ei);
            delete ei;
            updateEdgePaths(/*updatePins=*/true);
            emitChanged();
        } else if (modAct.contains(chosen)) {
            ei->SetMod(modAct.value(chosen));
            emitChanged();   // the modifier enters the model: save + undo, same road as disconnect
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
        QAction* addInAct = nullptr;
        QAction* delInAct = nullptr;
        QAction* enAct = nullptr;
        FbdEdgeItem* outInEdge = nullptr;
        QAction* outNegAct = nullptr;
        QAction* outSetAct = nullptr;
        QAction* outResetAct = nullptr;
        QAction* outNormAct = nullptr;
        if (auto* outItem = qobject_cast<FbdOutItem*>(hit)) {
            for (FbdEdgeItem* ei : m_edges) {
                if (ei != nullptr && ei->edge().to == outItem->id().toStdString()) {
                    outInEdge = ei;
                    break;
                }
            }
        }
        if (pouBlock != nullptr) {
            if (pouBlock->IsPouBlock()) {
                srcAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_window")),
                                        tr("编辑源码（到下一层）"));
            }
            propAct = menu.addAction(tr("属性…"));
            menu.addSeparator();
            if (pouBlock->IsPouBlock()) {
                refreshAct = menu.addAction(tr("更新参数"));
                refreshAct->setStatusTip(tr("被调 POU 的接口改过之后，按可调用目录重画引脚"));
            }
            hideAct = menu.addAction(tr("隐藏未使用参数"));
            hideAct->setCheckable(true);
            hideAct->setChecked(pouBlock->IsHideUnused());
            hideAct->setEnabled(pouBlock->PinsOk());
            // Built-in only: extra input pins / EN-ENO (POU pins come from the
            // signature and cannot be added or removed). Enable states mirror the
            // compiler's checks: whatever is clickable here compiles cleanly.
            if (!pouBlock->IsPouBlock()) {
                QMenu* pinMenu = menu.addMenu(tr("引脚布局"));
                if (pouBlock->CanExtend()) {
                    addInAct = pinMenu->addAction(tr("增加输入引脚"));
                    addInAct->setEnabled(pouBlock->ExtraInputs() <
                                         FbdBlockItem::MaxExtraInputs());
                    delInAct = pinMenu->addAction(tr("减少输入引脚"));
                    delInAct->setEnabled(pouBlock->ExtraInputs() > 0);
                    if (pouBlock->ExtraInputs() > 0 && !pouBlock->CanRemoveExtraInput())
                        delInAct->setToolTip(tr("末端扩展输入引脚上挂着连线，先断开再减少"));
                    pinMenu->addSeparator();
                }
                enAct = pinMenu->addAction(tr("装载 EN/ENO"));
                enAct->setCheckable(true);
                enAct->setChecked(pouBlock->HasEn());
                if (pouBlock->HasEn() && BlockEnWired(pouBlock)) {
                    enAct->setEnabled(false);
                    enAct->setToolTip(tr("EN/ENO 引脚上挂着连线：先断开连线再卸载"));
                } else if (!pouBlock->HasEn()) {
                    enAct->setToolTip(tr("加载 EN（使能）输入脚与 ENO 输出脚；\n"
                                         "EN 未连线时编译报错（与 LD 的 EN 口径一致）"));
                }
            }
            menu.addSeparator();
        } else {
            propAct = menu.addAction(tr("属性…"));
            if (outInEdge != nullptr) {
                QMenu* outModMenu = menu.addMenu(tr("输出修饰（输入连线）"));
                const QString curMod = QString::fromStdString(outInEdge->edge().mod).toUpper();
                outNormAct = outModMenu->addAction(tr("普通赋值 (:=)"));
                outNegAct = outModMenu->addAction(tr("取反 (N)"));
                outSetAct = outModMenu->addAction(tr("置位 (S)"));
                outResetAct = outModMenu->addAction(tr("复位 (R)"));
                outNormAct->setCheckable(true); outNormAct->setChecked(curMod.isEmpty());
                outNegAct->setCheckable(true);  outNegAct->setChecked(curMod == QLatin1String("N"));
                outSetAct->setCheckable(true);  outSetAct->setChecked(curMod == QLatin1String("S"));
                outResetAct->setCheckable(true); outResetAct->setChecked(curMod == QLatin1String("R"));
            }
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

        menu.setToolTipsVisible(true);   // disabled entries explain why (same as the modifier menu)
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
            } else if (chosen == addInAct && pouBlock != nullptr) {
                AddBlockExtraInput(pouBlock);
            } else if (chosen == delInAct && pouBlock != nullptr) {
                RemoveBlockExtraInput(pouBlock);
            } else if (chosen == enAct && pouBlock != nullptr) {
                ToggleBlockEn(pouBlock);
            } else if (outInEdge != nullptr &&
                       (chosen == outNormAct || chosen == outNegAct ||
                        chosen == outSetAct || chosen == outResetAct)) {
                const QString nextMod = (chosen == outNegAct)     ? QStringLiteral("N")
                                        : (chosen == outSetAct)   ? QStringLiteral("S")
                                        : (chosen == outResetAct) ? QStringLiteral("R")
                                                                  : QString();
                outInEdge->SetMod(nextMod);
                emitChanged();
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

    // ---- 空白处：快速插入 / 定位 / 参数更新 / 网格吸附 / 全选 / 粘贴 ----
    QMenu menu;
    QMenu* insMenu = menu.addMenu(tr("插入"));
    QHash<QAction*, QString> insMap;
    auto addIns = [&](const QString& label, const QString& what) {
        insMap.insert(insMenu->addAction(label), what);
    };
    addIns(tr("输入变量 (var)"), QStringLiteral("var"));
    addIns(tr("常量 (const)"), QStringLiteral("const"));
    addIns(tr("输出赋值 (out)"), QStringLiteral("out"));
    insMenu->addSeparator();
    addIns(tr("AND（与）"), QStringLiteral("AND"));
    addIns(tr("OR（或）"), QStringLiteral("OR"));
    addIns(tr("XOR（异或）"), QStringLiteral("XOR"));
    addIns(tr("NOT（非）"), QStringLiteral("NOT"));
    insMenu->addSeparator();
    addIns(tr("ADD（加）"), QStringLiteral("ADD"));
    addIns(tr("MUL（乘）"), QStringLiteral("MUL"));
    addIns(tr("EQ（相等）"), QStringLiteral("EQ"));
    addIns(tr("GT（大于）"), QStringLiteral("GT"));
    insMenu->addSeparator();
    addIns(tr("TON（接通延时定时器）"), QStringLiteral("TON"));
    addIns(tr("SR（置位优先触发器）"), QStringLiteral("SR"));
    menu.addSeparator();
    QAction* gotoAct = menu.addAction(tr("定位到元素…"));
    QAction* refreshAllAct = menu.addAction(tr("更新全部 POU 块参数"));
    QAction* layoutAct = menu.addAction(tr("自动整理布局"));
    QAction* snapAct = menu.addAction(tr("吸附网格"));
    snapAct->setCheckable(true);
    snapAct->setChecked(m_snap);
    menu.addSeparator();
    QAction* pasteAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_paste")), tr("粘贴"));
    QAction* selAllAct = menu.addAction(AppIcons::Get(QStringLiteral("tb_select_all")),
                                        tr("全选"));
    QAction* chosen = menu.exec(event->screenPos());
    if (insMap.contains(chosen))
        InsertAt(sp, insMap.value(chosen), false);
    else if (chosen == gotoAct)
        GoToElementInteractive(views().isEmpty() ? nullptr : views().first());
    else if (chosen == refreshAllAct)
        RefreshPouBlockPinsAll();
    else if (chosen == layoutAct)
        AutoLayout();
    else if (chosen == snapAct)
        setSnap(snapAct->isChecked());
    else if (chosen == pasteAct)
        emit pasteRequested(sp);
    else if (chosen == selAllAct)
        SelectAll();
    event->accept();
    QGraphicsScene::contextMenuEvent(event);
}

bool FbdScene::GoToElementInteractive(QWidget* parent)
{
    if (m_items.isEmpty()) return false;
    QStringList labels;
    QHash<QString, QString> labelToId;
    for (FbdBaseItem* it : m_items) {
        if (it == nullptr) continue;
        QString desc;
        if (auto* b = qobject_cast<FbdBlockItem*>(it)) {
            desc = b->label().isEmpty()
                       ? QStringLiteral("[块] %1  (%2)").arg(b->blockType(), it->id())
                       : QStringLiteral("[块] %1 : %2  (%3)").arg(b->label(), b->blockType(), it->id());
        } else if (auto* v = qobject_cast<FbdVarItem*>(it)) {
            desc = QStringLiteral("[输入] %1  (%2)").arg(v->name(), it->id());
        } else if (auto* o = qobject_cast<FbdOutItem*>(it)) {
            desc = QStringLiteral("[输出] %1  (%2)").arg(o->name(), it->id());
        } else if (auto* c = qobject_cast<FbdConstItem*>(it)) {
            desc = QStringLiteral("[常量] %1  (%2)").arg(c->value()).arg(it->id());
        } else {
            desc = it->id();
        }
        labels << desc;
        labelToId.insert(desc, it->id());
    }
    labels.sort(Qt::CaseInsensitive);
    bool ok = false;
    const QString picked = QInputDialog::getItem(
        parent, tr("定位到元素（Go To）"), tr("选择或输入变量/块名："),
        labels, 0, true, &ok).trimmed();
    if (!ok || picked.isEmpty()) return false;
    if (labelToId.contains(picked)) {
        HighlightElement(labelToId.value(picked));
        return true;
    }
    // Fallback: case-insensitive substring match
    for (const QString& lbl : labels) {
        if (lbl.contains(picked, Qt::CaseInsensitive)) {
            HighlightElement(labelToId.value(lbl));
            return true;
        }
    }
    return false;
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
void FbdScene::PruneStaleBlockEdges(FbdBlockItem* item, bool emitChange)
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
    if (pruned && emitChange) emitChanged();
}

// 目录注入/变更后的全量重解析：页签装载时目录往往还没编出来（refreshStSupport
// 是防抖异步的），块的引脚会落在"2 进 1 出按序号画"的兜底形态 —— 目录一到位
// 就把所有 POU 块拉回真签名，用户不用逐块手动"更新参数"。
void FbdScene::RefreshPouBlockPinsAll()
{
    const unsigned long long gen = EditorServices::StCallCatalogGen();
    if (m_hasCatalogGen && gen == m_lastCatalogGen) return;
    m_lastCatalogGen = gen;
    m_hasCatalogGen = true;
    for (FbdBaseItem* it : m_items) {
        if (auto* b = qobject_cast<FbdBlockItem*>(it); b != nullptr && b->IsPouBlock()) {
            if (b->ReloadPins()) PruneStaleBlockEdges(b);
        }
    }
}

// ---- Scene-level extra-input / EN-ENO ops (built-in blocks; B-5/B-6) ----
//
// Layout = [lib pins][extra pins][EN], so adding/removing an extra pin shifts the
// EN row by one: the layout change and the EN edge remap must happen in the *same*
// step, followed by a single edge rebuild. emitChanged makes the editor record an
// undo snapshot (extraInputs/hasEn are FbdNode fields, so they ride Graph()).
void FbdScene::AddBlockExtraInput(FbdBlockItem* item)
{
    if (m_locked || item == nullptr) return;
    const int oldEn = item->EnPinIndex();
    if (!item->SetExtraInputs(item->ExtraInputs() + 1)) return;
    RemapBlockPinEdges(item->id(), oldEn, item->EnPinIndex());
    updateEdgePaths();
    emitChanged();
}

void FbdScene::RemoveBlockExtraInput(FbdBlockItem* item)
{
    if (m_locked || item == nullptr) return;
    if (item->ExtraInputs() <= 0) return;
    if (!item->CanRemoveExtraInput()) {
        // A wire hangs on the doomed row: dropping the pin would leave it out of
        // range (unpaintable, compile error), so refuse and explain. The menu item
        // is disabled for this case; this branch catches the title-band hotspot.
        QWidget* parent = views().isEmpty() ? nullptr : views().first();
        QMessageBox::warning(
            parent, tr("减少输入引脚"),
            tr("末端扩展输入引脚（%1）上还挂着连线：先断开这条连线再减少引脚。")
                .arg(item->PinName(false, item->BaseInputs() + item->ExtraInputs() - 1)));
        return;
    }
    const int oldEn = item->EnPinIndex();
    if (!item->SetExtraInputs(item->ExtraInputs() - 1)) return;
    RemapBlockPinEdges(item->id(), oldEn, item->EnPinIndex());
    updateEdgePaths();
    emitChanged();
}

void FbdScene::ToggleBlockEn(FbdBlockItem* item)
{
    if (m_locked || item == nullptr) return;
    if (item->IsPouBlock()) return;   // built-ins only (same rule as the compiler)
    if (item->HasEn()) {
        if (BlockEnWired(item)) {
            QWidget* parent = views().isEmpty() ? nullptr : views().first();
            QMessageBox::warning(parent, tr("EN/ENO"),
                                 tr("EN/ENO 引脚上还挂着连线：先断开这些连线再卸载"
                                    "（拆掉引脚会把线留成悬空目标）。"));
            return;
        }
        if (!item->SetEn(false)) return;
    } else if (!item->SetEn(true)) {
        return;
    }
    updateEdgePaths();
    emitChanged();
}

// Is anything wired to EN/ENO? Unloading is blocked while yes: dropping the pins
// strands wires.
bool FbdScene::BlockEnWired(const FbdBlockItem* item) const
{
    if (item == nullptr || !item->HasEn()) return false;
    const std::string id = item->id().toStdString();
    const int en = item->EnPinIndex();
    const int eno = item->EnoPinIndex();
    for (const FbdEdgeItem* ei : m_edges) {
        if (ei->edge().to == id && ei->edge().toPin == en) return true;
        if (ei->edge().from == id && ei->edge().fromPin == eno) return true;
    }
    return false;
}

// Move edges attached to an input pin (fromPin) over to toPin. Only EN ever
// shifts (it follows the extra pins; ENO lives on the output side, where the
// indexes never move), so handling the input side is enough.
void FbdScene::RemapBlockPinEdges(const QString& blockId, int fromPin, int toPin)
{
    if (fromPin < 0 || fromPin == toPin) return;
    const std::string id = blockId.toStdString();
    for (FbdEdgeItem* ei : m_edges) {
        if (ei->edge().to == id && ei->edge().toPin == fromPin)
            ei->SetTarget(blockId, toPin);
    }
}

// Ortho routing switch (view-only): every wire reshapes immediately. The drag
// preview shares BuildFbdEdgePath, so preview and committed shape never diverge.
void FbdScene::SetOrthoRouting(bool on)
{
    if (m_ortho == on) return;
    m_ortho = on;
    updateEdgePaths();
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
    m_hasCatalogGen = false;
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
        it->setFlag(QGraphicsItem::ItemIsMovable, !m_locked);
        it->setBreakpoint(n.breakpoint, n.breakpointOff);
        m_items.append(it);
        addItem(it);
    }
    for (const auto& e : g.edges)
        addEdgeItem(e);
    updateEdgePaths();
    // 强制/准备标记与运行值芯片随图元重放（同 m_undeclared/m_errorIds 的理由：切页/
    // 撤销回放会重建整张图，不重放就把 F 角标与值芯片弄丢了 —— 芯片尤其不能等下一帧：
    // 同值帧会在 setLiveValuesLowered 的判等处分早退，永远补不上）。
    applyForceMarks();
    ApplyLiveValues();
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
        n.breakpoint = it->hasBreakpoint();
        n.breakpointOff = it->breakpointOff();
        if (auto* b = qobject_cast<FbdBlockItem*>(it)) {
            n.blockType = b->blockType().toStdString();
            n.label = b->label().toStdString();
            n.hideUnused = b->IsHideUnused();
            n.extraInputs = b->ExtraInputs();   // pin layout is persisted (Graph feeds every snapshot)
            n.hasEn = b->HasEn();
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

// Hit area = a 9px stroke of the path: a 1.6px wire is nearly impossible to
// click. A modified edge joins its marker area into the hit shape too -- clicking
// the marker counts as clicking the wire (needed to change the modifier).
QPainterPath FbdEdgeItem::shape() const
{
    QPainterPathStroker st;
    st.setWidth(9.0);
    QPainterPath s = st.createStroke(path());
    if (!m_edge.mod.empty() && path().length() > 0.0) {
        QPainterPath circ;
        circ.addEllipse(ModifierCenter(), 11.0, 11.0);
        s = s.united(circ);
    }
    return s;
}

// The selection highlight is a thick line, so the bounding rect keeps a margin
// (a constant: it must stay stable). A modifier marker sticks out ~8px and must
// be included too, or the viewport would clip it by the bounds.
QRectF FbdEdgeItem::boundingRect() const
{
    const qreal m = m_edge.mod.empty() ? 4.0 : 12.0;
    return QGraphicsPathItem::boundingRect().adjusted(-m, -m, m, m);
}

// Marker anchor: 16px back along the path from the target end. The curve runs
// horizontal near the endpoint, so the marker rides the straight run before the
// target pin; very short paths (ends nearly touching) fall back to the midpoint
// so the marker never drifts off the wire.
QPointF FbdEdgeItem::ModifierCenter() const
{
    const QPainterPath pth = path();
    const qreal len = pth.length();
    if (len <= 0.0) return QPointF();
    const qreal at = qMax<qreal>(len - 16.0, len * 0.5);
    return pth.pointAtPercent(pth.percentAtLength(qBound<qreal>(0.0, at, len)));
}

// Pin modifier markers (same shapes as CODESYS' NWL connector cells): N = small
// circle, S/R = filled square with the letter, P = right triangle, F = left
// triangle. Filled with the canvas colour to cut the wire so the marker reads,
// stroked with the edge colour, letter in the text colour -- all fetched per
// paint, so theme changes need no re-setting.
static void DrawEdgeModifier(QPainter* p, const QPointF& c, const std::string& mod)
{
    const QColor line = FbdCanvasColor(Canvas::FbdEdge);
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    if (mod == "N") {
        p->setPen(QPen(line, 1.4));
        p->setBrush(CanvasBgColor());
        p->drawEllipse(c, 5.5, 5.5);
    } else if (mod == "S" || mod == "R") {
        const QRectF box(c.x() - 7.0, c.y() - 7.0, 14.0, 14.0);
        p->setPen(QPen(line, 1.4));
        p->setBrush(CanvasBgColor());
        p->drawRect(box);
        QFont f = p->font();
        f.setPointSizeF(qMax(6.0, f.pointSizeF() - 3.0));
        f.setBold(true);
        p->setFont(f);
        p->setPen(NodeTextColor());
        p->drawText(box, Qt::AlignCenter, QString::fromStdString(mod));
    } else {   // P / F
        QPolygonF tri;
        if (mod == "P")
            tri << QPointF(c.x() - 6, c.y() - 6) << QPointF(c.x() - 6, c.y() + 6)
                << QPointF(c.x() + 6, c.y());
        else
            tri << QPointF(c.x() + 6, c.y() - 6) << QPointF(c.x() + 6, c.y() + 6)
                << QPointF(c.x() - 6, c.y());
        p->setBrush(CanvasBgColor());
        p->setPen(QPen(line, 1.4));
        p->drawPolygon(tri);
    }
    p->restore();
}

void FbdEdgeItem::paint(QPainter* p, const QStyleOptionGraphicsItem* opt, QWidget* w)
{
    if (!isSelected()) {
        QGraphicsPathItem::paint(p, opt, w);
    } else {
        // Selected: fat orange wire + white core -- "this wire is selected, Del disconnects"
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(QPen(QColor(0xff, 0x9b, 0x2c), 4.0, Qt::SolidLine, Qt::RoundCap));
        p->drawPath(path());
        p->setPen(QPen(QColor(0xff, 0xff, 0xff), 1.6, Qt::SolidLine, Qt::RoundCap));
        p->drawPath(path());
    }
    if (!m_edge.mod.empty() && path().length() > 0.0)
        DrawEdgeModifier(p, ModifierCenter(), m_edge.mod);
}

void FbdEdgeItem::SetMod(const QString& mod)
{
    const std::string m = mod.trimmed().toUpper().toStdString();
    if (m_edge.mod == m) return;
    prepareGeometryChange();   // the marker enters/leaves bounds and hit shape
    m_edge.mod = m;
    update();
}

void FbdEdgeItem::SetTarget(const QString& to, int toPin)
{
    m_edge.to = to.toStdString();
    m_edge.toPin = toPin;
}

void FbdScene::RebuildEdges(bool pinsChanged)
{
    ScheduleRebuildEdges(pinsChanged);
}

void FbdScene::ScheduleRebuildEdges(bool pinsChanged)
{
    m_edgesDirty = true;
    if (pinsChanged) m_pinsDirty = true;
    if (m_edgesFlushScheduled) return;
    m_edgesFlushScheduled = true;
    QTimer::singleShot(0, this, [this]() { flushEdgeRebuild(); });
}

void FbdScene::flushEdgeRebuild()
{
    m_edgesFlushScheduled = false;
    if (!m_edgesDirty) return;
    const bool updatePins = m_pinsDirty;
    m_edgesDirty = false;
    m_pinsDirty = false;
    updateEdgePaths(updatePins);
}

void FbdScene::updateEdgePaths(bool updatePins)
{
    m_edgesDirty = false;
    if (updatePins) {
        m_pinsDirty = false;
        // "隐藏未使用参数"需要每个 POU 块的连线掩码：仅拓扑变化时重算，纯位移跳过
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
            if (b->label().compare(label, Qt::CaseInsensitive) == 0) return false;
    }
    item->setLabel(label);
    emitChanged();
    return true;
}

QString FbdScene::MakeUniqueInstanceName(const QString& base) const
{
    bool baseTaken = false;
    for (const FbdBaseItem* it : m_items) {
        if (const auto* b = qobject_cast<const FbdBlockItem*>(it)) {
            if (b->label().compare(base, Qt::CaseInsensitive) == 0) {
                baseTaken = true;
                break;
            }
        }
    }
    if (!baseTaken) return base;
    for (int k = 1; k < 10000; ++k) {
        const QString cand = base + QString::number(k);
        bool taken = false;
        for (const FbdBaseItem* it : m_items) {
            if (const auto* b = qobject_cast<const FbdBlockItem*>(it))
                if (b->label().compare(cand, Qt::CaseInsensitive) == 0) { taken = true; break; }
        }
        if (!taken) return cand;
    }
    return base;
}

void FbdScene::InsertAt(const QPointF& scenePos, const QString& what, bool stagger)
{
    if (m_locked) return;
    // "pou:<名>" = 插一个 POU 块（工具箱扩展指令的落地形式，与框内"插入功能块/
    // 函数"按钮走同一条路径）。其余按 24 个内建块 / var / const / out 处理。
    if (what.startsWith(QLatin1String("pou:"))) {
        InsertPouBlock(scenePos, what.mid(4), QString(), stagger);
        return;
    }
    FbdNode n;
    QPointF targetPos = scenePos;
    if (stagger && !m_items.isEmpty()) {
        const int k = m_items.count();
        targetPos += QPointF((k % 4) * 28, (k / 4) * 28);
    }
    const QPointF at = SnapPos(targetPos);   // 吸附关时原样返回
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
                InsertPouBlock(scenePos, what, QString(), stagger);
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
    m_items.append(it);
    addItem(it);
    it->setSelected(true);
    emitChanged();
}

// POU 块插入：blockType = 目录里的 POU 名。FB 必须有实例名（状态按
// <实例>_<成员> 持有），这里自动补一个唯一名；FUNCTION 无状态，留空即可
// （编译器会给它自动名）。
FbdBlockItem* FbdScene::InsertPouBlock(const QPointF& scenePos, const QString& pouName,
                                       const QString& instanceName, bool stagger)
{
    if (m_locked) return nullptr;
    const FbdBlockPins pins = FbdResolveBlockPins(pouName.toStdString());
    if (!pins.isPou) return nullptr;
    FbdNode n;
    n.kind = "block";
    n.blockType = pouName.toStdString();
    long long maxN = 0;
    for (const FbdBaseItem* it : m_items) {
        const QString idn = it->id().mid(1);
        bool ok = false;
        const long long v = idn.toLongLong(&ok);
        if (ok) maxN = qMax(maxN, v);
    }
    n.id = "n" + std::to_string(maxN + 1);
    QPointF targetPos = scenePos;
    if (stagger && !m_items.isEmpty()) {
        const int k = m_items.count();
        targetPos += QPointF((k % 4) * 28, (k / 4) * 28);
    }
    const QPointF at = SnapPos(targetPos);   // 吸附关时原样返回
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
        if (it == m_dragItem) {
            if (m_dragLine != nullptr) {
                removeItem(m_dragLine);
                delete m_dragLine;
                m_dragLine = nullptr;
            }
            if (m_dragEdge != nullptr)
                m_dragEdge->setVisible(true);
            m_dragItem = nullptr;
            m_dragPin = -1;
            m_dragOut = false;
            m_dragEdge = nullptr;
        }
        removeItem(it);
        m_items.removeAt(i);
        delete it;
        changed = true;
    }
    if (changed) {
        updateEdgePaths(/*updatePins=*/true);
        emitChanged();
    }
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
            // Extend-button hotspot (+/− at top right): checked before pin hits --
            // the buttons sit on the block body and mean "change layout", not
            // "start a wire", so they must win.
            if (auto* b = qobject_cast<FbdBlockItem*>(fb)) {
                const int h = b->HitExtendButton(sp);
                if (h == 1) {
                    AddBlockExtraInput(b);
                    event->accept();
                    return;
                }
                if (h == 2) {
                    RemoveBlockExtraInput(b);
                    event->accept();
                    return;
                }
            }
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
        m_draggingNodes = true;
        m_dragNodesMoved = false;
    }
    QGraphicsScene::mousePressEvent(event);
}

void FbdScene::mouseMoveEvent(QGraphicsSceneMouseEvent* event)
{
    if (m_dragLine != nullptr && m_dragItem != nullptr) {
        // Preview matches the committed shape: routing follows the ortho switch (one exit)
        const QPointF from = m_dragItem->mapToScene(m_dragItem->PinPos(true, m_dragPin));
        m_dragLine->setPath(BuildFbdEdgePath(from, event->scenePos(), m_ortho));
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
            FbdEdgeItem* existingEdge = nullptr;
            for (FbdEdgeItem* ei : m_edges) {
                if (ei == dragging) continue;
                if (ei->edge().to == target->id().toStdString() &&
                    ei->edge().toPin == pin) {
                    existingEdge = ei;
                    break;
                }
            }
            if (existingEdge != nullptr) {
                // 批DJ：产品口径拍板对齐 CFC —— 拖线落到已占用输入引脚时自动断开旧线并重接到新源。
                removeItem(existingEdge);
                m_edges.removeOne(existingEdge);
                delete existingEdge;
                changed = true;
            }
            if (dragging != nullptr) {
                if (moved) {   // 抓住端点拖到别的输入引脚：改接
                    dragging->SetTarget(target->id(), pin);
                    if (target->kind() != QLatin1String("out")) {
                        const std::string cm = ladderapp::FbdCanonMod(dragging->edge().mod);
                        if (cm == "S" || cm == "R")
                            dragging->SetMod(QString());
                    }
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
        if (changed) {
            updateEdgePaths(/*updatePins=*/true);
            emitChanged();
        }
        m_dragItem = nullptr;
        m_dragPin = -1;
        m_dragEdge = nullptr;
        event->accept();
        return;
    }
    QGraphicsScene::mouseReleaseEvent(event);
    if (m_draggingNodes) {
        const bool moved = m_dragNodesMoved;
        m_draggingNodes = false;
        m_dragNodesMoved = false;
        if (moved)
            emitChanged();
    }
}

// 编辑一个图元的属性（双击 / 右键"属性…"共用）。var/out 节点提交后**立刻**查
// 符号表（宿主注入的闸门；判据与编译期同一张表）：未声明就提示 + 就地"添加变量"。
// 用户选"回去改名"就再弹一次属性框，而不是把拼错的名字画在图上等主窗口的防抖红线。
// 循环退出时只要有过一次编辑就要发变化信号 —— 最后一轮取消也得算改过，否则
// 节点上的名字与图数据不同步（脏标记也丢了）。返回 true = 内容有变化。
//-----------------------------------------------------------------------------
// Inline text cell (CODESYS NWLTextCell equivalent): rects must always follow the same formula as
// the corresponding paint path; keeping two copies would drift into "clicked the editor but it
// opened somewhere else" (same family of rules on the LD canvas, see ldmicro.h's BoxTextField/BoxTextCellEditable).
// BoxTextField / BoxTextCellEditable）。
//-----------------------------------------------------------------------------
bool FbdBaseItem::InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
                                 FbdInlineCell* kind) const
{
    Q_UNUSED(scenePos);
    Q_UNUSED(rect);
    Q_UNUSED(text);
    Q_UNUSED(kind);
    return false;   // not inline-editable by default
}

// 一个方块上有两格：标题带的**类型名**与底行的**实例名**（有状态块才有后者）。
// 按落点判是哪一格 —— 只问"这个块可不可编"就会在用户点类型名时开出实例名面板。
bool FbdBlockItem::InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
                                  FbdInlineCell* kind) const
{
    const QPointF local = mapFromScene(scenePos);
    const QRectF r = boundingRect();
    if (m_hasState) {
        const QRectF inst(r.left() + 6, r.bottom() - kLabelH - 1, r.width() - 12, kLabelH);
        if (inst.contains(local)) {
            if (rect) *rect = inst;
            if (text) *text = m_label;
            if (kind) *kind = FbdInlineCell::Instance;
            return true;
        }
    }
    const QRectF typeR = TitleTextRect();
    if (typeR.contains(local)) {
        if (rect) *rect = typeR;
        if (text) *text = m_type;
        if (kind) *kind = FbdInlineCell::BlockType;
        return true;
    }
    return false;
}

bool FbdVarItem::InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
                                FbdInlineCell* kind) const
{
    const QRectF r = boundingRect();
    const QRectF nameRow(0, 0, r.width(), hasLive() ? kNodeH : r.height());
    if (!nameRow.contains(mapFromScene(scenePos))) return false;
    if (rect) *rect = nameRow.adjusted(8, 0, -14, 0);
    if (text) *text = m_name;
    if (kind) *kind = FbdInlineCell::Name;
    return true;
}

bool FbdOutItem::InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
                                FbdInlineCell* kind) const
{
    const QRectF r = boundingRect();
    const QRectF nameRow(0, 0, r.width(), hasLive() ? kNodeH : r.height());
    if (!nameRow.contains(mapFromScene(scenePos))) return false;
    if (rect) *rect = nameRow.adjusted(14, 0, -8, 0);
    if (text) *text = m_name;
    if (kind) *kind = FbdInlineCell::Name;
    return true;
}

// 常量值格：整框就是一行值（画布按 litText 或数值文本居中画），命中即开编。
bool FbdConstItem::InlineCellRect(const QPointF& scenePos, QRectF* rect, QString* text,
                                  FbdInlineCell* kind) const
{
    const QRectF r = boundingRect();
    if (!r.contains(mapFromScene(scenePos))) return false;
    if (rect) *rect = r.adjusted(4, 2, -4, -2);
    if (text) *text = ConstText(m_value, m_isReal, m_realValue, m_litText);
    if (kind) *kind = FbdInlineCell::ConstValue;
    return true;
}

// 改块类型：重导引脚（ApplyType）+ 清掉越界连线。内建块之间、内建块与 POU 块之间
// 都能换 —— 换之前选错被调 POU 只能删了重插，是无状态块唯一的"改不了类型"缺口。
bool FbdScene::ChangeBlockType(FbdBlockItem* item, const QString& type)
{
    if (item == nullptr || m_locked) return false;
    const QString t = type.trimmed();
    if (t.isEmpty() || !kIdent.match(t).hasMatch()) return false;
    if (!t.compare(item->blockType(), Qt::CaseInsensitive)) return false;
    // ApplyType 只读这几个字段：把当前画布状态连同新类型拼成一个节点再重导，
    // 免得"改类型"与"新建块"两条路对引脚的理解不一致。
    const FbdBlockInfo* newBi = FbdFindBlock(t.toStdString());
    ladderapp::FbdNode n;
    n.id = item->id().toStdString();
    n.blockType = newBi != nullptr ? newBi->type : t.toStdString();
    n.label = item->label().toStdString();
    n.hideUnused = item->IsHideUnused();
    if (newBi != nullptr) {
        n.hasEn = item->HasEn();
        n.extraInputs = ladderapp::FbdBlockExtensible(newBi->type) ? item->ExtraInputs() : 0;
    }
    item->ApplyType(n);
    if (item->HasState() && item->label().isEmpty()) {
        item->setLabel(MakeUniqueInstanceName(item->blockType()));
    }
    PruneStaleBlockEdges(item, /*emitChange=*/false);
    item->update();
    updateEdgePaths(/*updatePins=*/true);
    emitChanged();
    return true;
}

// Inline-edit commit entry point. The rules are item-for-item the same as the dialog path
// (EditItemProperties' kIdent + m_nameGate + emitChanged): LD just closed the "inline edit bypasses
// the symbol gate" hole today, so FBD must not reopen it -- validate the charset, then ask the gate;
// if it blocks, not a single character changes.
bool FbdScene::CommitInlineText(FbdBaseItem* item, const QString& raw, FbdInlineCell kind,
                                bool* blockedBySymbol)
{
    if (blockedBySymbol) *blockedBySymbol = false;
    if (m_locked || item == nullptr) return false;
    const QString t = raw.trimmed();
    QWidget* parent = views().isEmpty() ? nullptr : static_cast<QWidget*>(views().first());

    // 先按"是哪一格"分流，再按图元分流：一个方块上有两格（类型名 / 实例名），
    // 只看图元类型就会在用户改类型名时去改实例名，或反过来把字面量拿去过标识符闸门。
    if (kind == FbdInlineCell::BlockType) {
        auto* b = qobject_cast<FbdBlockItem*>(item);
        if (b == nullptr) return false;
        return ChangeBlockType(b, t);
    }
    if (kind == FbdInlineCell::ConstValue) {
        auto* c = qobject_cast<FbdConstItem*>(item);
        if (c == nullptr) return false;
        if (!c->ApplyConstText(t, parent)) return false;
        emitChanged();
        return true;
    }

    if (auto* b = qobject_cast<FbdBlockItem*>(item)) {
        // instance names skip the gate (not project variables), but uniqueness guards the rename: duplicates are refused
        if (kind != FbdInlineCell::Instance) return false;
        if (!kIdent.match(t).hasMatch() || t == b->label()) return false;
        return RenameInstance(b, t);
    }
    if (!kIdent.match(t).hasMatch()) return false;
    if (m_nameGate && !m_nameGate(t, parent)) {
        if (blockedBySymbol) *blockedBySymbol = true;
        return false;
    }
    if (auto* v = qobject_cast<FbdVarItem*>(item)) {
        if (v->name() == t) return false;
        v->setName(t);
    } else if (auto* o = qobject_cast<FbdOutItem*>(item)) {
        if (o->name() == t) return false;
        o->setName(t);
    } else {
        return false;
    }
    emitChanged();
    return true;
}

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
        // 落点先问"是不是某一格"：方块上有类型名格与实例名格两格，POU 块的"双击开源码"
        // 要让位给点在文字格上的就地编辑（对侧 NWLTextCell 双击=BeginEdit 就是这个优先级），
        // 双击在别处仍然开源码。
        QRectF cell;
        QString cur;
        FbdInlineCell kind = FbdInlineCell::None;
        if (hit->InlineCellRect(event->scenePos(), &cell, &cur, &kind)) {
            emit inlineEditRequested(hit, event->scenePos());
            event->accept();
            return;
        }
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
// N6：进程内跨 POU 共享剪贴板（所有 FBD 页签共用，支持 POU A 复制 -> POU B 粘贴）
static FbdGraph& SharedFbdClipboard()
{
    static FbdGraph clip;
    return clip;
}
static QPointF& SharedFbdClipMinPos()
{
    static QPointF pt;
    return pt;
}

void FbdEditor::CopySelection()
{
    QPointF minPos;
    FbdGraph& clip = SharedFbdClipboard();
    clip.nodes.clear();
    clip.edges.clear();
    if (m_scene->CollectSelection(&clip, &minPos))
        SharedFbdClipMinPos() = minPos;
    m_clipboard = clip;
    m_clipMinPos = SharedFbdClipMinPos();
    emit clipboardChanged();
}

void FbdEditor::CutSelection()
{
    if (m_editLocked) return;   // 剪切=复制+删除，在线态只留复制
    QPointF minPos;
    FbdGraph& clip = SharedFbdClipboard();
    clip.nodes.clear();
    clip.edges.clear();
    if (m_scene->CollectSelection(&clip, &minPos)) {
        SharedFbdClipMinPos() = minPos;
        // 连线随之级联删除（DeleteSelected 内部处理），节点也一并删掉
        m_scene->DeleteSelected();
    }
    m_clipboard = clip;
    m_clipMinPos = SharedFbdClipMinPos();
    emit clipboardChanged();
}

void FbdEditor::PasteSelection()
{
    if (m_editLocked) return;
    const FbdGraph& clip = SharedFbdClipboard();
    if (clip.nodes.empty()) return;
    // 落点：视图中心。粘贴出来的内容全部选中（PasteSubGraph 内部做），
    // 可以接着拖动或再复制一次。
    QPointF dropAt = SharedFbdClipMinPos();
    if (m_view != nullptr)
        dropAt = m_view->mapToScene(m_view->viewport()->rect().center());
    m_scene->PasteSubGraph(clip, dropAt);
}

void FbdEditor::PasteSelectionAt(const QPointF& scenePos)
{
    if (m_editLocked) return;
    const FbdGraph& clip = SharedFbdClipboard();
    if (clip.nodes.empty()) return;
    m_scene->PasteSubGraph(clip, scenePos);
}

bool FbdEditor::HasClipboard() const { return !SharedFbdClipboard().nodes.empty(); }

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
    SfcEditor* sfc = activeSfcEditor();
    CfcEditor* cfc = activeCfcEditor();
    if (fbd == nullptr && ld == nullptr && sfc == nullptr && cfc == nullptr)
        return QObject::eventFilter(watched, event);
    if (IsTextEditingWidget(QApplication::focusWidget()))
        return QObject::eventFilter(watched, event);

    const bool editable = !runtimeActive();
    // 当前菜单里对应项是禁用的就别吞（与用户看到的菜单状态一致）
    const bool canUndo = fbd != nullptr ? fbd->CanUndo()
                       : ld != nullptr  ? ld->CanUndo()
                       : sfc != nullptr ? sfc->CanUndo()
                                        : cfc->CanUndo();
    const bool canRedo = fbd != nullptr ? fbd->CanRedo()
                       : ld != nullptr  ? ld->CanRedo()
                       : sfc != nullptr ? sfc->CanRedo()
                                        : cfc->CanRedo();

    if (ctrl && !shift && key == Qt::Key_Z) {
        if (!editable || !canUndo) return QObject::eventFilter(watched, event);
        editUndo();
        return true;
    }
    if (ctrl && (key == Qt::Key_Y || (shift && key == Qt::Key_Z))) {
        if (!editable || !canRedo) return QObject::eventFilter(watched, event);
        editRedo();
        return true;
    }
    if (ctrl && !shift && key == Qt::Key_X) {
        if (!editable || (fbd == nullptr && ld == nullptr && sfc == nullptr && cfc == nullptr))
            return QObject::eventFilter(watched, event);
        editCut();
        event->accept();
        return true;
    }
    if (ctrl && !shift && key == Qt::Key_C) {
        if (fbd == nullptr && ld == nullptr && sfc == nullptr && cfc == nullptr)
            return QObject::eventFilter(watched, event);
        editCopy();
        event->accept();
        return true;
    }
    if (ctrl && !shift && key == Qt::Key_V) {
        const bool ldCanPaste = (ld != nullptr) &&
            (ld->HasClipboard() || ldClipboardAvailable());
        if (!editable ||
            ((fbd == nullptr || !fbd->HasClipboard()) &&
             !ldCanPaste &&
             (sfc == nullptr || !sfc->HasClipboard()) &&
             (cfc == nullptr || !cfc->HasClipboard())))
            return QObject::eventFilter(watched, event);
        editPaste();
        event->accept();
        return true;
    }
    // 嵌入模式下 MainControl 隐藏了 QMenuBar，其子菜单上的 Del / Shift+Del /
    // Ctrl+Shift+↑↓ 快捷键随之失效；宿主在此补齐，同时保留画布对导线/扩展行 Del 的优先权。
    if (ld != nullptr && !ctrl && !shift && key == Qt::Key_Delete) {
        if (!editable || ld->WantsDeleteKey())
            return QObject::eventFilter(watched, event);
        editDelete();
        event->accept();
        return true;
    }
    if (ld != nullptr && !ctrl && shift && key == Qt::Key_Delete) {
        if (!editable) return QObject::eventFilter(watched, event);
        ld->ProcessMenu(MNU_DELETE_RUNG);
        event->accept();
        return true;
    }
    if (ld != nullptr && ctrl && shift &&
        (key == Qt::Key_Up || key == Qt::Key_Down)) {
        if (!editable) return QObject::eventFilter(watched, event);
        ld->ProcessMenu(key == Qt::Key_Up ? MNU_PUSH_RUNG_UP : MNU_PUSH_RUNG_DOWN);
        event->accept();
        return true;
    }
    return QObject::eventFilter(watched, event);
}

//-----------------------------------------------------------------------------
// Inline text cell editing (CODESYS NWLTextCell: double-click the cell -> overlay QLineEdit + "…" assistant)
//
// Why the overlay hangs on the editor (view) side: input widgets are real QWidgets and cannot be
// embedded into a QGraphicsItem; and the rules for "which cell edits and where edits go" all live
// on the scene/item side -- the same split as the LD canvas (DrawWidget's edit panel +
// MainControl::BoxEditTextAt for the write-back).
//
// The focus pitfall follows the LD findings: the "…" button must be NoFocus with its focus proxy
// pointing at the edit field -- otherwise a click makes Qt hunt for a ClickFocus host from the
// click point, finds the canvas -> the field "commits on focus-out" -> the panel is torn down
// before the button's release, and clicked never fires (user-observed: "clicked, nothing
// happened"; see the 10-10 notes). Commit order matters too: close the edit state first
// (EndInlineEdit), then ask the gate -- the gate may open a modal, and by then the edit field
// must be gone, otherwise the modal's focus transfer commits again inside a nested event loop.
//-----------------------------------------------------------------------------
// Expected type for the input assistant's type filter (preselect; see FbdInlineTypeHint).
QString FbdInlineTypeHint(const FbdBaseItem* item)
{
    const auto* blk = qobject_cast<const FbdBlockItem*>(item);
    if (blk == nullptr || !blk->HasState()) return QString();
    return blk->blockType();
}

void FbdEditor::BeginInlineEdit(FbdBaseItem* item, const QPointF& scenePos)
{
    if (m_editLocked || m_scene == nullptr || m_view == nullptr || item == nullptr)
        return;
    if (!m_scene->items().contains(item)) return;   // item already deleted (undo replay etc.): don't open an orphan editor
    QRectF cell;
    QString cur;
    FbdInlineCell kind = FbdInlineCell::None;
    if (!item->InlineCellRect(scenePos, &cell, &cur, &kind)) return;
    if (InlineEditing()) CommitInlineEdit();          // switching cells commits the previous one first (CODESYS BeginEdit order)
    if (InlineEditing()) return;                      // the previous cell is still awaiting a rename: don't steal its editor

    m_inlineCell = kind;
    m_inlinePos = scenePos;
    // Expected type for the input assistant's type filter (preselect). Only the block
    // instance-name cell can supply one: it edits an FB instance, so the block's own type is
    // the natural narrowing. Variable/out cells are project variables whose pin type is not
    // available on the canvas (POU block pins store names only), so they get no preselect.
    m_inlineTypeHint = (kind == FbdInlineCell::Instance) ? FbdInlineTypeHint(item) : QString();

    if (m_inline == nullptr) {
        m_inline = new QLineEdit(m_view->viewport());
        m_inline->setObjectName(QStringLiteral("fbdInlineEdit"));
        m_inline->installEventFilter(this);
        m_inline->setFrame(true);
    }
    if (m_inlineBtn == nullptr) {
        m_inlineBtn = new QToolButton(m_view->viewport());
        m_inlineBtn->setObjectName(QStringLiteral("fbdInlineBtn"));
        m_inlineBtn->setText(QStringLiteral("..."));   // CODESYS ST_BUTTONTEXT
        m_inlineBtn->setAutoRaise(false);
        m_inlineBtn->setFocusPolicy(Qt::NoFocus);      // keep focus on the edit field
        m_inlineBtn->setFocusProxy(m_inline);          // don't get the direction wrong: reversed, and typing is dead
        QObject::connect(m_inlineBtn, &QToolButton::clicked, this, [this] {
            if (m_inline == nullptr) return;
            // 模态助手会抢走编辑框焦点：期间抑制 FocusOut 提前关闭面板（同 LD 的 m_textAsstBusy）
            struct BusyGuard {
                bool* flag;
                explicit BusyGuard(bool* f) : flag(f) { *flag = true; }
                ~BusyGuard() { *flag = false; }
            } busy(&m_inlineAsstBusy);
            // 按"是哪一格"选助手（与 LD 画布的 InvokeTextCellAssistant 同一分派）：类型格要
            // 的是**可插入的 POU/块目录**，操作数格要的才是符号表词表。常量格没有助手可言
            //（值是字面量、不是符号），那一格在下面不摆按钮。
            if (m_inlineCell == FbdInlineCell::BlockType) {
                StCallPouInfo pickedPou;
                if (!EditorServices::ShowInsertAssistant(EditorServices::GetStCallCatalog(),
                                                         &pickedPou, m_view)) {
                    if (InlineEditing()) m_inline->setFocus();
                    return;
                }
                m_inline->setText(pickedPou.name);
                m_inline->setFocus();
                m_inline->selectAll();
                return;
            }
            QString picked;
            // Type filter (see BeginInlineEdit): the cell that knows its expected type preselects
            // the assistant's type combo. Empty hint = no preselect (combo starts at "all types").
            LdOperandFilter filter;
            filter.type = m_inlineTypeHint;
            if (!EditorServices::ShowOperandAssistant(
                    EditorServices::OperandEntries(), tr("输入助手"),
                    m_inline->text(), &picked, m_view, filter)) {
                if (InlineEditing()) m_inline->setFocus();
                return;
            }
            if (picked.isEmpty()) {
                if (InlineEditing()) m_inline->setFocus();
                return;
            }
            m_inline->setText(picked);
            m_inline->setFocus();
            m_inline->selectAll();
        });
    }

    // scene cell rect -> viewport coords (zoom included: mapFromScene applies the view's current transform)
    const QRectF vr = m_view->mapFromScene(item->mapToScene(cell)).boundingRect();
    const QFontMetrics fm(m_view->font());
    const int btnW = fm.horizontalAdvance(QStringLiteral("...")) + 8;
    const int w = qMax(70, int(vr.width()) + 18);
    const int h = qMax(20, int(vr.height()) + 3);
    m_inline->setGeometry(vr.left(), vr.top(), w, h);
    m_inlineBtn->setGeometry(vr.left() + w, vr.top(), btnW, h);
    m_inline->setFont(m_view->font());
    m_inline->setText(cur);
    m_inlineItem = item;
    m_inlineOrig = cur;
    m_inline->show();
    // 常量格不摆"…"：它的值是字面量，符号表词表与 POU 目录都帮不上忙
    if (m_inlineBtn != nullptr) {
        if (kind == FbdInlineCell::ConstValue) m_inlineBtn->hide();
        else m_inlineBtn->show();
    }
    m_inline->raise();
    m_inlineBtn->raise();
    m_inline->setFocus();
    m_inline->selectAll();
}

void FbdEditor::EndInlineEdit()
{
    m_inlineItem = nullptr;
    m_inlineOrig.clear();
    m_inlineCell = FbdInlineCell::None;
    m_inlineTypeHint.clear();
    if (m_inline != nullptr) m_inline->hide();
    if (m_inlineBtn != nullptr) m_inlineBtn->hide();
    // hand focus back to the canvas: otherwise later keys (Del/arrows) are eaten by the hidden editor
    if (m_view != nullptr) m_view->setFocus();
}

void FbdEditor::AbortInlineEdit()
{
    if (!InlineEditing()) return;
    EndInlineEdit();
}

void FbdEditor::CommitInlineEdit()
{
    if (!InlineEditing()) return;
    FbdBaseItem* item = m_inlineItem;
    const QString text = m_inline->text();
    const QString orig = m_inlineOrig;
    const FbdInlineCell kind = m_inlineCell;      // EndInlineEdit 会清掉它，先取
    const QPointF pos = m_inlinePos;              // 闸门拦下改名要回到同一格
    EndInlineEdit();
    if (text.trimmed() == orig.trimmed()) return;   // unchanged: don't push an undo step
    bool blocked = false;
    if (m_scene->CommitInlineText(item, text, kind, &blocked)) return;
    if (blocked) {
        // The gate blocked an undeclared name (cancel / "go back and rename"): keep the text and pull the
        // panel back to the same cell with the typed string intact for further edits -- the CODESYS edit
        // box stays open awaiting the rename anyway.
        BeginInlineEdit(item, pos);
        if (m_inline != nullptr) {
            m_inline->setText(text);
            m_inline->selectAll();
            m_inline->setFocus();
        }
    }
}

// ---- 在线监视/调试态的编辑锁 ----
// 整块画布转只读：改图的命令（右键菜单、双击改属性、拖引脚连线、拖图元）全部停摆，
// 取值/缩放/吸附/诊断标红/值芯片照常。宿主在 applyMonitorStateToTabs 里下发，
// 与 LD 的 MainControl::SetMonitorMode、ST/IL 正文的 setReadOnly 同一口径。
void FbdEditor::SetEditLocked(bool on)
{
    m_editLocked = on;
    if (on) AbortInlineEdit();
    if (m_scene != nullptr) m_scene->SetLocked(on);
}

// ---- 在线运行值芯片 ----
// 一帧快照 -> 一张小写表由宿主统一建（EditorWindow::BuildLiveQ），这里只转交场景；
// 场景判等后整轮早退，同值帧不再逐图元查表/丢缓存。
void FbdEditor::SetLiveValues(const QMap<QString, QString>& liveQ)
{
    m_scene->setLiveValuesLowered(liveQ);
}

// 强制/准备值标记：与 LD 画布同一条路（宿主每帧推），大小写归一交给场景（与 setLiveValues 同）。
void FbdEditor::SetForceMarks(const std::map<std::string, std::string>& forced,
                              const std::map<std::string, std::string>& prepared)
{
    m_scene->setForceMarks(forced, prepared);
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

// Ortho routing is a view switch of the whole editor (snapshots and files never
// carry it), so the state lives here and the scene only re-routes the wires.
void FbdEditor::SetOrthoRouting(bool on)
{
    if (m_ortho == on) return;
    m_ortho = on;
    m_scene->SetOrthoRouting(on);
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

// F9: breakpoint marks only touch items' display state, not the graph or wires, so no graphChanged
// is emitted (that is the "graph edited" exit which dirties the project and drops diagnostic
// boxes); instead breakpointsChanged is emitted and the host re-pushes the breakpoint table.
bool FbdEditor::ToggleBreakpoint(QString* why)
{
    if (!m_scene->ToggleBreakpointOnSelected(why)) return false;
    emit breakpointsChanged();
    return true;
}

bool FbdEditor::ClearBreakpoints()
{
    if (!m_scene->ClearBreakpoints()) return false;
    emit breakpointsChanged();
    return true;
}

void FbdEditor::SetNodeErrors(const QStringList& elementIds)
{
    m_errorIds = elementIds;
    m_scene->setNodeErrors(elementIds);
}

void FbdEditor::SetDeclTypes(const std::map<std::string, std::string>& declTypes)
{
    // Pass-through only: lowercase and hand to the scene; the editor keeps no copy (nobody would read
    // it -- value chips get their text from the host, formatted per declared type and delivered via
    // SetLiveValues; the canvas only consumes the realness rule shared by menu/compiler, see
    // FbdScene::IsRealDecl).
    std::map<std::string, std::string> lower;
    for (const auto& kv : declTypes) {
        std::string k = kv.first;
        for (auto& c : k) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        lower[k] = kv.second;
    }
    // Hand it to the scene: the edge context menu disables modifier entries that
    // clash with the compiler based on it (this table used to be stored but never
    // read -- now it is the single source for the menu's enable state).
    if (m_scene != nullptr) m_scene->setDeclTypes(lower);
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
    // Ortho routing: view-only (never saved, never in undo); toggling re-routes all wires
    auto* btnOrtho = new QToolButton(bar);
    btnOrtho->setText(tr("正交走线"));
    btnOrtho->setCheckable(true);
    btnOrtho->setToolTip(tr("连线走 H-V-H 折线（CODESYS 风格）\n"
                            "默认关 = 平滑曲线；只影响显示，不改图数据"));
    bl->addWidget(btnOrtho);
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
    view->setAcceptDrops(true);
    view->viewport()->setAcceptDrops(true);
    view->installEventFilter(this);               // Del 键删除选中（不要装两遍）
    view->viewport()->installEventFilter(this);   // Ctrl+滚轮缩放 + 工具箱拖放
    m_view = view;
    if (view->horizontalScrollBar() != nullptr)
        connect(view->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] {
            if (InlineEditing() && !m_inlineAsstBusy) CommitInlineEdit();
        });
    if (view->verticalScrollBar() != nullptr)
        connect(view->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
            if (InlineEditing() && !m_inlineAsstBusy) CommitInlineEdit();
        });
    // When a double-click lands on an inline-editable cell the scene only sends a request (it is a
    // QGraphicsScene and cannot create input widgets); the editor mounts the overlay on the viewport.
    connect(m_scene, &FbdScene::inlineEditRequested, this,
            [this](FbdBaseItem* item, const QPointF& scenePos) {
                BeginInlineEdit(item, scenePos);
            });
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
        m_scene->InsertAt(center, m_insert->currentData().toString(), /*stagger=*/true);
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
    connect(btnOrtho, &QToolButton::clicked, this, [this, btnOrtho](bool on) {
        SetOrthoRouting(on);
        btnOrtho->setChecked(m_ortho);
    });
    connect(m_scene, &FbdScene::graphChanged, this, &FbdEditor::contentChanged);
    // 撤销快照：内容每次变化（插入/删除/连线/属性/拖动）先记录上一状态
    connect(m_scene, &FbdScene::graphChanged, this, [this] { RecordSnapshot(); });
    // Deleting through any path other than Del-on-canvas (toolbar "delete" button,
    // context menu, undo replay) can free the item an open inline editor points at:
    // drop the overlay the moment its item leaves the scene, or the next commit /
    // focus-out would dereference a dangling pointer. items() only compares pointer
    // values, so testing a stale m_inlineItem here is safe.
    connect(m_scene, &FbdScene::graphChanged, this, [this] {
        if (InlineEditing() && !m_scene->items().contains(m_inlineItem))
            AbortInlineEdit();
    });
    // 场景右键菜单的整图命令：剪贴板在编辑器上，场景只发请求
    connect(m_scene, &FbdScene::copyRequested, this, &FbdEditor::CopySelection);
    connect(m_scene, &FbdScene::cutRequested, this, &FbdEditor::CutSelection);
    connect(m_scene, &FbdScene::pasteRequested, this, &FbdEditor::PasteSelectionAt);
    // 连线手势没落地的原因 -> 宿主状态栏（与 SFC 的 hintMessage 同一出口）
    connect(m_scene, &FbdScene::noteMessage, this, &FbdEditor::hintMessage);
    // 双击/右键 POU 块 -> 宿主（EditorWindow 经 createPouPage 接线）开源码页
    connect(m_scene, &FbdScene::pouSourceRequested, this, &FbdEditor::pouSourceRequested);
    m_undoStack.Reset(Snapshot());
}

void FbdEditor::LoadFrom(const ladderapp::FbdGraph& g)
{
    // Whole-graph reload (page switch, undo/redo replay, external refresh) destroys
    // every item first: an open inline editor would point at freed memory. Close it
    // without committing -- after the reload there is no target to commit to.
    AbortInlineEdit();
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
        m_undoStack.Reset(Snapshot());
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
    m_undoStack.Record(Snapshot());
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
    nlohmann::json snap;
    if (!m_undoStack.Undo(snap)) return;
    ApplySnapshot(snap);
}

void FbdEditor::Redo()
{
    if (m_editLocked) return;
    nlohmann::json snap;
    if (!m_undoStack.Redo(snap)) return;
    ApplySnapshot(snap);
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
    if (InlineEditing()) CommitInlineEdit();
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
    // 工具箱拖放 fbd:<TYPE> / pou:<NAME> 到 FBD 画布（与 SFC/CFC 同一 MIME 协议）
    if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove ||
        event->type() == QEvent::Drop) {
        auto* de = static_cast<QDropEvent*>(event);
        const QString role = [&] {
            if (de->mimeData() == nullptr ||
                !de->mimeData()->hasFormat(QLatin1String(ToolboxWidget::DragMime())))
                return QString();
            return QString::fromUtf8(
                de->mimeData()->data(QLatin1String(ToolboxWidget::DragMime())));
        }();
        const bool okPrefix = role.startsWith(QStringLiteral("fbd:")) ||
                              role.startsWith(QStringLiteral("pou:"));
        if (m_editLocked || !okPrefix)
            return QWidget::eventFilter(watched, event);
        if (event->type() != QEvent::Drop) {
            de->acceptProposedAction();
            return true;
        }
        de->acceptProposedAction();
        QPoint vpPos = de->position().toPoint();
        if (m_view != nullptr && watched == m_view && m_view->viewport() != nullptr)
            vpPos = m_view->viewport()->mapFrom(m_view, vpPos);
        const QPointF at = m_view != nullptr
            ? m_view->mapToScene(vpPos)
            : QPointF();
        if (role.startsWith(QStringLiteral("fbd:"))) {
            m_scene->InsertAt(at, role.mid(4));
        } else {
            const QString nm = role.mid(4);
            if (ladderapp::FbdFindBlock(nm.toStdString()) != nullptr) {
                m_scene->InsertAt(at, nm);
            } else if (m_scene->InsertPouBlock(at, nm) == nullptr) {
                emit hintMessage(
                    tr("“%1” 不在可调用目录里，无法作为 FBD 块插入。").arg(nm));
            }
        }
        return true;
    }
    // The inline-edit overlay: Enter/focus-out commits, Esc abandons. Commit-on-focus-out is CODESYS
    // NWLTextCell behavior (clicking elsewhere means "this cell is done") -- same rule as the LD canvas.
    if (m_inline != nullptr && watched == m_inline) {
        if (event->type() == QEvent::KeyPress) {
            auto* ke = static_cast<QKeyEvent*>(event);
            if (ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                CommitInlineEdit();
                return true;
            }
            if (ke->key() == Qt::Key_Escape) {
                AbortInlineEdit();
                return true;
            }
        }
        if (event->type() == QEvent::FocusOut) {
            if (m_inlineAsstBusy) return false;
            CommitInlineEdit();
            return false;   // don't swallow the event: let Qt finish its focus handling
        }
    }
    // While the inline cell editor is open the keys belong to its QLineEdit: Delete
    // must delete characters, not the node underneath (the double-click left that
    // node selected, and deleting it would leave m_inlineItem dangling -- the next
    // commit would dereference freed memory). F9 is left to the cell as well: the
    // ShortcutOverride branch below still swallows the window shortcut, so neither
    // the breakpoint nor "connect/run" fires mid-edit.
    if (event->type() == QEvent::KeyPress && !InlineEditing()) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Delete) {
            DeleteSelected();   // 走编辑器这一层，在线锁才拦得住（不直连 scene）
            return true;
        }
        // F9 belongs to the canvas breakpoint: the toolbar's "connect & run" grabbed it as a window-level
        // shortcut, and ShortcutOverride runs before QAction -- claim it here so the KeyPress branch below
        // gets its turn (the LD canvas claims F9/F10/F11 the same way). Don't claim it when focus is not on the
        // diagram page; connect/disconnect keeps working.
        if (ke->key() == Qt::Key_F9 && !ke->modifiers()) {
            QString why;
            // No modal box: a refused toggle must not block editing. The host shows the reason
            // as a transient status-bar hint (same exit as the SFC canvas).
            if (!ToggleBreakpoint(&why) && !why.isEmpty())
                emit hintMessage(why);
            return true;
        }
    }
    if (event->type() == QEvent::ShortcutOverride) {
        auto* ko = static_cast<QKeyEvent*>(event);
        if (ko->key() == Qt::Key_F9 && !ko->modifiers()) {
            event->accept();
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

//-----------------------------------------------------------------------------
// Whole-canvas render for export/print. Bounds = the items bounding rect (the
// drawing itself, not the 4000x4000 scene rect whose margin would dwarf it),
// padded so the grid frame around the content stays visible. Rendered at 2x:
// print/PDF output lands near 300 dpi and a screen-resolution bitmap upscaled
// to page width would be mush. Very large graphs fall back to 1x so the pixel
// allocation stays sane. Empty graph -> null pixmap (caller reports it).
//-----------------------------------------------------------------------------
QPixmap FbdEditor::RenderFullCanvas(QVector<QRect>* keepOut) const
{
    if (m_scene == nullptr)
        return QPixmap();
    QRectF src = m_scene->itemsBoundingRect();
    if (src.isEmpty())
        return QPixmap();
    src.adjust(-24, -24, 24, 24);
    constexpr double kMaxEdge = 8192.0;   // guard against huge allocations
    const double scale =
        (src.width() > kMaxEdge / 2 || src.height() > kMaxEdge / 2) ? 1.0 : 2.0;
    if (keepOut != nullptr)
        *keepOut = ladderapp::SceneKeepOutRects(m_scene, src, scale);
    QImage img((src.size() * scale).toSize(), QImage::Format_ARGB32_Premultiplied);
    if (img.isNull())
        return QPixmap();
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    // Target is src*scale and the image was sized as src*scale - same aspect,
    // so IgnoreAspectRatio maps exactly (no letterboxing maths needed).
    m_scene->render(&p, QRectF(img.rect()), src, Qt::IgnoreAspectRatio);
    p.end();
    return QPixmap::fromImage(img);
}

void FbdEditor::InsertAtViewCenter(const QString& what)
{
    if (m_editLocked) return;
    if (m_scene == nullptr || m_scene->views().isEmpty()) return;
    auto* v = m_scene->views().first();
    const QPointF center =
        v->mapToScene(v->viewport()->rect().center());
    m_scene->InsertAt(center, what, /*stagger=*/true);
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

// Catalog entries insertable as POU blocks; the criterion lives in this one function (canvas and
// --selftest share it):
//   - callable -- insertCmd==0 (inherently an ST call box) or a name that really exists in a
//     built-in library. The static catalog computes this at its source (StandardLibrary.cpp),
//     so RS (LD insert command, but a real library FB) is in while MOVE/CONV/RE/FE are out --
//     those would fail to link at compile time if inserted.
// Still excluded: TON/TOF/CTU/CTD/R_TRIG/F_TRIG -- FBD already has built-in forms, and a second
// entry would only confuse which one is inserted.
QList<StCallPouInfo> FbdPouCallables(const QList<StCallPouInfo>& cat)
{
    QList<StCallPouInfo> out;
    for (const auto& e : cat) {
        // 有内建块形态的名字一律不进这张表：工具栏下拉已经能插它们，再列一遍＝
        // 同一个块两个入口；而且从这条路进来的是"POU 块"语义（块标签当接收者），
        // 编译器却按内建块处理，标签会被静默忽略。TON/CTU/R_TRIG… 早就靠下面那个
        // 判断排除了，但标准库把 MIN/MAX 登记成 insertCmd==0 的函数（"无专属梯形图
        // 元件 → 以 ST 调用盒落地"），它们现在也是内建块 —— 判据提上来一起盖住。
        if (ladderapp::FbdFindBlock(e.name.toStdString()) != nullptr) continue;
        if (e.callable) out.push_back(e);
    }
    return out;
}

// 弹"输入助手"挑一个 FB/FUNCTION 落到视图中心。
void FbdEditor::InsertPouBlockInteractive()
{
    if (m_editLocked) return;
    const QList<StCallPouInfo> pou = FbdPouCallables(EditorServices::GetStCallCatalog());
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
    return m_scene->InsertPouBlock(center, pouName, QString(), /*stagger=*/true);
}
