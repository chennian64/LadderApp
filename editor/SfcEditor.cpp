// SFC 顺序功能图编辑器实现。画布/图元配色走 EditorSettings（选项→编辑器页可配，
// 默认=原硬编码值）：步为圆角框（初始步双框、绿色描边），动作块列于步下方，
// 转换为横向短线（橙色），连线为步底边 → 转换 → 下一顶边。双击步/转换弹出编辑对话框。
#include "SfcEditor.h"
#include "HintLabel.h"     // 可缩的提示行（长提示不该顶高本页最小宽度）
#include "ladderapp/iec/SfcFlags.hpp"   // 标志设置对话框：12 项 FlagDefinition 名单

using ladderapp::SfcFlag;
using ladderapp::SfcFlagName;
using ladderapp::SfcFlagType;
using ladderapp::SfcImplementedFlags;

#include "IlHighlighter.h"
#include "MDialog.h"
#include "SceneKeepOut.h"        // 打印分幅的保留区矩形（RenderFullCanvas）
#include "StHighlighter.h"
#include "maincontrols.h"  // EditorServices: cross-DLL input-assistant exports
#include "ToolboxWidget.h"  // ToolboxWidget::DragMime (the drag payload type; one definition)

#include <QBrush>
#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QCursor>
#include <QImage>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDropEvent>   // toolbox drag-drop (common parent of DragEnter/DragMove/Drop)
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFormLayout>
#include <QGraphicsSceneContextMenuEvent>
#include <QGraphicsSceneMouseEvent>
#include <QMimeData>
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
#include <QToolTip>   // 单插一根空杠之后：在鼠标处说清"下一步接哪"（不弹模态框）
#include <QMessageBox>
#include <QPainter>
#include <QPalette>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScrollArea>
#include <QSet>
#include <QSpinBox>
#include <QSyntaxHighlighter>
#include <QTimer>
#include <QToolButton>
#include <QTableWidget>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QtMath>
#include <algorithm>
#include <cmath>
#include <limits>
#include <map>
#include <set>

// maincontrols.h pulls in the ladder-library headers, which include <windows.h>
// without NOMINMAX; the min/max macros break the std::numeric_limits<...>::max()
// call sites further down (C2589/C2059). Nothing in this translation unit needs
// them - it is Qt-only from here on, so drop them.
#ifdef max
#undef max
#endif
#ifdef min
#undef min
#endif

namespace {

using namespace ladderapp::EditorSettings;   // Canvas::Color / Canvas 角色枚举

// 文件内简写：SFC 画布组按角色取当前主题色（匿名空间的函数在本文件所有
// 类外成员函数定义里都可见）
QColor SfcCanvasColor(int role)
{
    return ladderapp::EditorSettings::Canvas::Color(
        ladderapp::EditorSettings::Canvas::Sfc, role);
}

// 画布几何走「工具→选项→顺序功能图」那一组（缺省值 = 改造前这里硬编码的字面值，
// 未自定义时外观零变化）。单位是画布像素/场景单位，不是对侧的字符网格格数：
// 对侧那套 StepWidth=6/QualifierWidth=3 是网格档，照抄进来画布就没法看了。
inline qreal SfcStepW() { return ladderapp::EditorSettings::SfcStepWidth(); }
inline qreal SfcStepH() { return ladderapp::EditorSettings::SfcStepHeight(); }
inline qreal SfcActH() { return ladderapp::EditorSettings::SfcActionHeight(); }
inline qreal SfcTransW() { return ladderapp::EditorSettings::SfcTransWidth(); }
inline qreal SfcTransH() { return ladderapp::EditorSettings::SfcTransHeight(); }

// ---- 画布/图元配色：EditorSettings 画布组供值（深浅主题各一套）----
// paint 每次重绘取色；设置变更经 EditorSettings 监听器（ApplyCanvasSettings）
// 换装，主题切换经 PaletteChange 走同一条路
bool CanvasDark()
{
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}
QColor CanvasBgColor()    { return Canvas::Color(Canvas::Sfc, Canvas::SfcBg); }
QColor CanvasGridColor()  { return Canvas::Color(Canvas::Sfc, Canvas::SfcGrid); }
QColor StepBodyColor()    { return Canvas::Color(Canvas::Sfc, Canvas::SfcStepBody); }
QColor ActBodyColor()     { return Canvas::Color(Canvas::Sfc, Canvas::SfcActBody); }
QColor ActBorderColor()   { return Canvas::Color(Canvas::Sfc, Canvas::SfcActBorder); }
QColor NodeTextColor()    { return Canvas::Color(Canvas::Sfc, Canvas::SfcText); }
QColor NodeSubTextColor() { return Canvas::Color(Canvas::Sfc, Canvas::SfcSubText); }
QColor NodeSelColor()     { return Canvas::Color(Canvas::Sfc, Canvas::SfcSel); }
QColor LinkColor()        { return Canvas::Color(Canvas::Sfc, Canvas::SfcLink); }

// ---- 属性列（对侧 property text cell 的像素化）----
// 元素右缘留 PropertyCellsOffset 的间距后是属性列；列宽 = PropertyWidth（px），
// 每格文本按列宽换行，格间 2px。只有 Show.Value 为真的属性才产生文本
// （对侧同样只在 Value 为真时建 cell），Show.Name 只决定是否加 "属性名: "。
constexpr qreal kSfcPropGap = 8.0;
constexpr qreal kSfcPropLineGap = 2.0;

qreal SfcPropTextHeight(const QFontMetrics& fm, const QString& text, qreal width)
{
    if (text.isEmpty()) return 0.0;
    const QRect r = fm.boundingRect(QRect(0, 0, qMax(1, int(width)), 100000),
                                    Qt::TextWordWrap, text);
    return qMax<qreal>(fm.height(), r.height());
}

qreal SfcPropColumnHeight(const std::vector<QString>& texts, const QFontMetrics& fm,
                          qreal width)
{
    qreal h = 0.0;
    for (size_t i = 0; i < texts.size(); ++i) {
        h += SfcPropTextHeight(fm, texts[i], width);
        if (i + 1 < texts.size()) h += kSfcPropLineGap;
    }
    return h;
}

void DrawSfcPropertyColumn(QPainter* p, const std::vector<QString>& texts,
                           const QPointF& topLeft, qreal width)
{
    if (texts.empty() || width <= 0.0) return;
    const QFontMetrics fm(p->font());
    qreal y = topLeft.y();
    for (const QString& t : texts) {
        const qreal h = SfcPropTextHeight(fm, t, width);
        p->drawText(QRectF(topLeft.x(), y, width, h),
                    Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop, t);
        y += h + kSfcPropLineGap;
    }
}

// 渲染优化开关（排障：LD_NO_SFCBUF=1 关掉背景/图元离屏缓存，回到逐帧重画）
bool SfcRenderCacheEnabled()
{
    static const bool on = !qEnvironmentVariableIsSet("LD_NO_SFCBUF");
    return on;
}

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

//-----------------------------------------------------------------------------
// Category input assistant (CODESYS' invocation assistant is a tree organized by category: the
// transition-condition context carries symbol / jump label / keyword, see
// [SO]SFCJumpLabelsInputAssistantCategory etc.). The library's Dialogs::ShowOperandAssistant has
// only a flat list -- fine for LD's operand slots (one kind there), but SFC conditions need
// categories, so the tree is built editor-side with word lists supplied per category by callers.
// With all three empty (no host symbol hook, no steps yet) it degrades to a text input box:
// "…" must not become "clicked, nothing happened" -- same rule as the library's.
//-----------------------------------------------------------------------------
struct AssistGroup {
    QString title;
    QStringList words;
};

bool ShowGroupedAssistant(QWidget* parent, const QString& title, const QString& cur,
                          const QVector<AssistGroup>& groups, QString* out)
{
    if (out == nullptr) return false;
    bool any = false;
    for (const auto& g : groups)
        if (!g.words.isEmpty()) { any = true; break; }
    if (!any) {
        bool ok = false;
        const QString t = QInputDialog::getText(parent, title, title + ":",
                                                QLineEdit::Normal, cur, &ok);
        if (!ok) return false;
        *out = t;
        return true;
    }

    QDialog dlg(parent);
    dlg.setWindowTitle(title);
    auto* lay = new QVBoxLayout(&dlg);
    auto* search = new QLineEdit(&dlg);
    search->setPlaceholderText(QObject::tr("搜索…"));
    lay->addWidget(search);
    auto* tree = new QTreeWidget(&dlg);
    tree->setHeaderHidden(true);
    tree->setRootIsDecorated(true);
    lay->addWidget(tree, 1);
    auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                     &dlg);
    lay->addWidget(box);
    QObject::connect(box, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(box, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    const auto refill = [&](const QString& needle) {
        tree->clear();
        for (const auto& g : groups) {
            QStringList hits;
            for (const QString& w : g.words)
                if (needle.isEmpty() || w.contains(needle, Qt::CaseInsensitive))
                    hits << w;
            if (hits.isEmpty()) continue;
            auto* top = new QTreeWidgetItem(tree, QStringList{g.title});
            for (const QString& w : hits)
                top->addChild(new QTreeWidgetItem(top, QStringList{w}));
            top->setExpanded(true);
        }
        // select the current value when it is among the candidates (Enter then commits it as-is, picking nothing else)
        if (!cur.isEmpty()) {
            for (int i = 0; i < tree->topLevelItemCount(); ++i) {
                QTreeWidgetItem* t = tree->topLevelItem(i);
                for (int j = 0; j < t->childCount(); ++j) {
                    if (t->child(j)->text(0).compare(cur, Qt::CaseInsensitive) == 0) {
                        tree->setCurrentItem(t->child(j));
                        tree->scrollToItem(t->child(j));
                        return;
                    }
                }
            }
        }
        if (tree->topLevelItemCount() > 0 &&
            tree->topLevelItem(0)->childCount() > 0)
            tree->setCurrentItem(tree->topLevelItem(0)->child(0));
    };
    refill(QString());
    QObject::connect(search, &QLineEdit::textChanged, &dlg,
                     [&](const QString& t) { refill(t); });
    QObject::connect(tree, &QTreeWidget::itemDoubleClicked, &dlg,
                     [&](QTreeWidgetItem* item, int) {
        if (item != nullptr && item->parent() != nullptr) dlg.accept();
    });

    if (MDialog::Exec(&dlg) != QDialog::Accepted) return false;
    QTreeWidgetItem* sel = tree->currentItem();
    // selecting a category header does not count as picking a word (Enter on a category row must not stuff the category name into the condition)
    if (sel == nullptr || sel->parent() == nullptr) return false;
    *out = sel->text(0);
    return true;
}

} // namespace

// 步的工具提示：三种角色（普通/初始/终止）都点出来 —— 终止步与初始步画布上
// 都是双框，只靠颜色分不清；宏步/步超时也在此点名（画布上只有一个"宏"小标）
void SfcStepItem::RefreshToolTip()
{
    QString t = m_name;
    if (m_initial) t += tr("（初始步）");
    if (m_final) t += tr("（终止步）");
    if (isMacro()) t += tr("（宏步：含子图）");
    if (!m_timeout.trimmed().isEmpty())
        t += tr("（步超时：%1）").arg(m_timeout.trimmed());
    if (!m_minTime.trimmed().isEmpty())
        t += tr("（最短激活时间：%1）").arg(m_minTime.trimmed());
    if (!m_entryAction.isEmpty()) t += tr("（进入动作：%1）").arg(m_entryAction);
    if (!m_exitAction.isEmpty()) t += tr("（离开动作：%1）").arg(m_exitAction);
    if (m_marked) t += tr("（该步有诊断错误，详见消息面板）");
    // Element comment (CODESYS' "Comment" attribute): descriptive text, shown as a
    // second tooltip line. The compiler never reads it.
    if (!m_comment.trimmed().isEmpty()) t += QStringLiteral("\n") + m_comment.trimmed();
    setToolTip(t);
}

// ============================ 步图元 ============================

SfcStepItem::SfcStepItem(SfcScene* scene, const SfcStep& s)
    : m_scene(scene)
{
    m_id = QString::fromStdString(s.id);
    m_name = QString::fromStdString(s.name);
    m_initial = s.initial;
    m_final = s.final;
    m_actions = s.actions;
    m_timeout = QString::fromStdString(s.timeout);
    m_timeoutFlag = QString::fromStdString(s.timeoutFlag);
    m_minTime = QString::fromStdString(s.minTime);
    m_entryAction = QString::fromStdString(s.entryAction);
    m_exitAction = QString::fromStdString(s.exitAction);
    m_comment = QString::fromStdString(s.comment);
    m_breakpoint = s.breakpoint;
    m_breakpointOff = s.breakpoint && s.breakpointOff;
    m_subchart = s.subchart;
    setPos(s.x, s.y);
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    // 离屏位图缓存（多缓冲）：步的绘制结果（圆角框 + 双边框 + 动作块 + 文本
    // 度量）只在内容变化时重画，滚动/拖动/其它图元重绘都直接搬位图。
    // DeviceCoordinateCache 在"图元只平移"时不失效 —— 正合适拖动与滚动。
    if (SfcRenderCacheEnabled())
        setCacheMode(DeviceCoordinateCache);
    RefreshToolTip();
}

void SfcStepItem::setName(const QString& n)
{
    m_name = n;
    RefreshToolTip();
    update();
}

void SfcStepItem::setInitial(bool on)
{
    m_initial = on;
    RefreshToolTip();
    update();
}

void SfcStepItem::setFinal(bool on)
{
    m_final = on;
    RefreshToolTip();
    update();
}

qreal SfcStepItem::ItemHeight() const
{
    return SfcStepH() + qreal(m_actions.size()) * SfcActH();
}

std::vector<QString> SfcStepItem::propertyTexts() const
{
    std::vector<QString> out;
    const QString cls = QStringLiteral("Step");
    const auto add = [&out, &cls](const char* attr, const QString& value) {
        const QString a = QString::fromLatin1(attr);
        if (value.trimmed().isEmpty()) return;
        // 对侧 Show.Value 是主开关：Value 关时连 cell 都不建，Name 跟着无效。
        if (!ladderapp::EditorSettings::SfcShowPropertyValue(cls, a)) return;
        out.push_back(ladderapp::EditorSettings::SfcShowPropertyName(cls, a)
                          ? a + QStringLiteral(": ") + value
                          : value);
    };
    add("Comment", m_comment);
    add("MinTime", m_minTime);
    add("MaxTime", m_timeout);   // 对侧属性名是 MaxTime；我方的 timeout 就是它
    add("EntryAction", m_entryAction);
    add("ExitAction", m_exitAction);
    return out;
}

qreal SfcStepItem::propertyColumnHeight() const
{
    const std::vector<QString> texts = propertyTexts();
    if (texts.empty()) return 0.0;
    const QFont f = scene() != nullptr ? scene()->font() : QFont();
    return SfcPropColumnHeight(texts, QFontMetrics(f),
                               ladderapp::EditorSettings::SfcPropertyWidth());
}

void SfcStepItem::setActions(const std::vector<SfcActionAssoc>& a)
{
    m_actions = a;
    prepareGeometryChange();
    update();
}

void SfcStepItem::setSubchart(const SfcChart& c)
{
    m_subchart = c;
    RefreshToolTip();
    update();
}

void SfcStepItem::setTimeout(const QString& t, const QString& f)
{
    prepareGeometryChange();
    m_timeout = t;
    m_timeoutFlag = f;
    RefreshToolTip();
    update();
}

// MinTime and the entry/exit action cells: plain stored text, the step dialog
// validates them before the item is touched (same as setTimeout above).
void SfcStepItem::setMinTime(const QString& t)
{
    prepareGeometryChange();
    m_minTime = t;
    RefreshToolTip();
    update();
}

void SfcStepItem::setEdgeActions(const QString& entry, const QString& exit)
{
    m_entryAction = entry;
    m_exitAction = exit;
    RefreshToolTip();
    update();
}

// Element comment: descriptive text only (the compiler never reads it). Kept out of
// the item's geometry, so no prepareGeometryChange - only the tooltip changes.
void SfcStepItem::setComment(const QString& c)
{
    prepareGeometryChange();
    m_comment = c;
    RefreshToolTip();
    update();
}

// breakpoint marks skip chartChanged: they are not "the chart changed" (that is the exit that
// dirties the project and drops diagnostic boxes) -- F9's path emits breakpointsChanged instead.
// Disabled state only applies to an already-set breakpoint.
void SfcStepItem::setBreakpoint(bool on, bool off)
{
    const bool o = on && off;
    if (m_breakpoint == on && m_breakpointOff == o) return;
    m_breakpoint = on;
    m_breakpointOff = o;
    // the base plate lives in the offscreen cache: without invalidation, F9 looks like "pressed, canvas unchanged"
    if (cacheMode() != QGraphicsItem::NoCache) {
        const QGraphicsItem::CacheMode m = cacheMode();
        setCacheMode(QGraphicsItem::NoCache);
        setCacheMode(m);
    }
    update();
}

int SfcStepItem::actionIndexAt(const QPointF& localPos) const
{
    for (size_t i = 0; i < m_actions.size(); ++i) {
        const QRectF ab(4, SfcStepH() + 2 + i * SfcActH(), SfcStepW() - 8, SfcActH() - 3);
        if (ab.contains(localPos)) return int(i);
    }
    return -1;
}

bool SfcStepItem::toggleActionBreakpoint(int idx)
{
    if (idx < 0 || size_t(idx) >= m_actions.size()) return false;
    auto& a = m_actions[size_t(idx)];
    if (!a.breakpoint) {
        a.breakpoint = true;
        a.breakpointOff = false;
    } else if (!a.breakpointOff) {
        a.breakpointOff = true;
    } else {
        a.breakpoint = false;
        a.breakpointOff = false;
    }
    if (cacheMode() != QGraphicsItem::NoCache) {
        const QGraphicsItem::CacheMode m = cacheMode();
        setCacheMode(QGraphicsItem::NoCache);
        setCacheMode(m);
    }
    update();
    return true;
}

bool SfcStepItem::clearActionBreakpoints()
{
    bool changed = false;
    for (auto& a : m_actions) {
        if (a.breakpoint || a.breakpointOff) {
            a.breakpoint = false;
            a.breakpointOff = false;
            changed = true;
        }
    }
    if (changed) {
        if (cacheMode() != QGraphicsItem::NoCache) {
            const QGraphicsItem::CacheMode m = cacheMode();
            setCacheMode(QGraphicsItem::NoCache);
            setCacheMode(m);
        }
        update();
    }
    return changed;
}

void SfcStepItem::SyncFromChart(const SfcStep& s)
{
    m_id = QString::fromStdString(s.id);
    m_name = QString::fromStdString(s.name);
    m_initial = s.initial;
    m_final = s.final;
    m_actions = s.actions;
    m_timeout = QString::fromStdString(s.timeout);
    m_timeoutFlag = QString::fromStdString(s.timeoutFlag);
    m_minTime = QString::fromStdString(s.minTime);
    m_entryAction = QString::fromStdString(s.entryAction);
    m_exitAction = QString::fromStdString(s.exitAction);
    m_comment = QString::fromStdString(s.comment);
    m_breakpoint = s.breakpoint;
    m_breakpointOff = s.breakpoint && s.breakpointOff;
    m_subchart = s.subchart;
    RefreshToolTip();
    setPos(s.x, s.y);
    prepareGeometryChange();
}

// 外扩 6px：选中态要画一圈虚线框在步的外面（见 paint）。摆位/间距一律用
// ItemHeight()，别用这里返回的高度 —— 否则每挪一步间距就多 12px。
QRectF SfcStepItem::boundingRect() const
{
    // 属性列向右扩；列比步+动作高时，包围盒高度也按列算（BottomPoint 仍用
    // ItemHeight，连线不跟着属性文字跑）。
    const qreal propW = propertyTexts().empty()
                            ? 0.0
                            : qreal(ladderapp::EditorSettings::SfcPropertyWidth());
    const qreal extraW = propW > 0.0 ? kSfcPropGap + propW : 0.0;
    const qreal contentH = qMax(ItemHeight(), propertyColumnHeight());
    return QRectF(-6, -6, SfcStepW() + extraW + 12, contentH + 12);
}

QPointF SfcStepItem::BottomPoint() const
{
    // 含动作块：不含的话连线会从最后一行动作块中间穿出来
    return mapToScene(QPointF(SfcStepW() / 2, ItemHeight()));
}

QPointF SfcStepItem::TopPoint() const
{
    return mapToScene(QPointF(SfcStepW() / 2, 0));
}

void SfcStepItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    // Breakpoint base plate: drawn below the step box ink (following LD's Below layer); enabled =
    // LightCoral over the whole block, disabled = outline only ("still here, no stop"). The badges'
    // slots are all taken (macro/E/X top-right, diagnostic red dot bottom-right), so breakpoints use
    // a plate instead of a dot.
    if (m_breakpoint) {
        const QRectF plate = QRectF(-2, -2, SfcStepW() + 4, ItemHeight() + 4);
        p->save();
        p->setRenderHint(QPainter::Antialiasing, false);
        if (m_breakpointOff) {
            p->setPen(QPen(QColor(0xF0, 0x80, 0x80), 1.2));
            p->setBrush(Qt::NoBrush);
            p->drawRect(plate);
        } else {
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(0xF0, 0x80, 0x80));
            p->drawRect(plate);
        }
        p->restore();
    }
    p->setRenderHint(QPainter::Antialiasing);
    // 配色：初始步绿、终止步琥珀（IEC 语义色，内定不开放）、普通步蓝（可配）。
    // IEC 里初始步与终止步都是双框，只靠框形分不出来，颜色 + 工具提示负责点名。
    const QColor accent = m_initial ? QColor(0x2f, 0xb3, 0x7e)
                        : m_final   ? QColor(0xd9, 0x9a, 0x2b)
                                    : Canvas::Color(Canvas::Sfc, Canvas::SfcAccent);
    const QRectF box(0, 0, SfcStepW(), SfcStepH());

    QColor body = StepBodyColor();
    if (m_live) {   // 在线激活：底色向 accent 混一点，运行时一眼看出当前步
        const qreal t = 0.42;
        body = QColor(int(body.red() + (accent.red() - body.red()) * t),
                      int(body.green() + (accent.green() - body.green()) * t),
                      int(body.blue() + (accent.blue() - body.blue()) * t));
    }
    p->setBrush(body);
    p->setPen(QPen(isSelected() ? NodeSelColor() : accent,
                   m_live ? 2.4 : (isSelected() ? 2 : 1.4)));
    p->drawRoundedRect(box, 8, 8);
    if (m_initial || m_final)  // 初始步/终止步：双边框
        p->drawRoundedRect(box.adjusted(3, 3, -3, -3), 5, 5);
    if (isSelected()) {  // 选中：外圈虚线（粗细/颜色与"激活"态区分得开）
        p->setPen(QPen(NodeSelColor(), 1.2, Qt::DashLine));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(box.adjusted(-4, -4, 4, 4), 10, 10);
    }

    // 步名按框宽省略 —— 长名字原来会溢出边框压到连线上
    const QFontMetrics fm(p->font());
    p->setPen(NodeTextColor());
    p->drawText(box.adjusted(6, 0, -6, 0), Qt::AlignCenter,
                fm.elidedText(m_name, Qt::ElideRight, qMax(0, int(box.width()) - 12)));

    // 宏步标记：右上角"宏"小标 —— 子图内容不在本画布上，不点出来与普通步无异
    if (isMacro()) {
        const QFont baseFont = p->font();
        QFont badgeFont = baseFont;
        badgeFont.setPointSizeF(baseFont.pointSizeF() - 1.0);
        badgeFont.setBold(true);
        p->setFont(badgeFont);
        const QFontMetrics bfm(badgeFont);
        const QString badge = tr("宏");
        const qreal bw = bfm.horizontalAdvance(badge) + 8;
        const QRectF br(SfcStepW() - bw - 4, 4, bw, 14);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0x4f, 0x8c, 0xff, m_live ? 235 : 170));
        p->drawRoundedRect(br, 3, 3);
        p->setPen(Qt::white);
        p->drawText(br, Qt::AlignCenter, badge);
        p->setFont(baseFont);
    }

    // Online "置步/复位步" (CODESYS activate step): this step's compiled state slot
    // ($SFC_<pou>_X_<name>) is held in the runtime force table, so the step is stuck in the set
    // state. Red "F" badge, same colour/shape as the FBD canvas and LD's DrawForceBadge. It takes
    // the leftmost slot of the top badge row; the E/X badges shift right when it is up (the
    // top-right corner is the macro badge's, the bottom-right the diagnostic dot's).
    qreal forceBadgeRight = 4.0;
    if (m_forced) {
        const QFont baseFont = p->font();
        QFont bf = baseFont;
        bf.setPointSizeF(baseFont.pointSizeF() - 1.0);
        bf.setBold(true);
        p->setFont(bf);
        const QFontMetrics bfm(bf);
        const QString badge = QStringLiteral("F");
        const qreal bw = bfm.horizontalAdvance(badge) + 8;
        const QRectF br(4, 4, bw, 14);
        p->setPen(Qt::NoPen);
        p->setBrush(QColor(0xD1, 0x34, 0x38, m_live ? 235 : 200));   // 强制红（同 FBD/LD）
        p->drawRoundedRect(br, 3, 3);
        p->setPen(Qt::white);
        p->drawText(br, Qt::AlignCenter, badge);
        p->setFont(baseFont);
        forceBadgeRight = 4 + bw + 3;
    }

    // Entry/exit action cells (CODESYS E/X): top-left badges, drawn only when
    // the slot references an action - the step dialog is the editing entry
    // point, the badge is the "this step has one" marker (same convention as
    // the macro badge on the right).
    if (!m_entryAction.isEmpty() || !m_exitAction.isEmpty()) {
        const QFont baseFont = p->font();
        QFont badgeFont = baseFont;
        badgeFont.setPointSizeF(baseFont.pointSizeF() - 1.0);
        badgeFont.setBold(true);
        p->setFont(badgeFont);
        const QFontMetrics bfm(badgeFont);
        const QColor badgeBg(0x8a, 0x5c, 0xd6, m_live ? 235 : 170);
        qreal bx = forceBadgeRight;   // 被置步时给 "F" 角标让位（见上面的强制角标）
        auto drawBadge = [&](const QString& text) {
            const qreal bw = bfm.horizontalAdvance(text) + 8;
            const QRectF br(bx, 4, bw, 14);
            p->setPen(Qt::NoPen);
            p->setBrush(badgeBg);
            p->drawRoundedRect(br, 3, 3);
            p->setPen(Qt::white);
            p->drawText(br, Qt::AlignCenter, text);
            bx += bw + 3;
        };
        if (!m_entryAction.isEmpty()) drawBadge(QStringLiteral("E"));
        if (!m_exitAction.isEmpty()) drawBadge(QStringLiteral("X"));
        p->setFont(baseFont);
    }

    // Online cumulative active time: a small line at the step's lower-left (bottom-right holds the
    // diagnostic badge; they don't fight for space). The host reads it from the $SFC_<pou>_T_<step>
    // slot the compiler keeps per step (see SfcCompiler 1.6) -- logical clock, the same number as
    // .T/timeout/qualifiers; wall-clock math would disagree with L/D decisions in actions.
    if (!m_liveTime.isEmpty()) {
        const QFont baseFont = p->font();
        QFont tf = baseFont;
        tf.setPointSizeF(baseFont.pointSizeF() - 1.0);
        p->setFont(tf);
        p->setPen(NodeSubTextColor());
        p->drawText(QRectF(6, SfcStepH() - 16, SfcStepW() - 24, 13),
                    Qt::AlignLeft | Qt::AlignVCenter, m_liveTime);
        p->setFont(baseFont);
    }

    // Diagnostic attachment (CODESYS MessageIndication): a red dot at the step's lower-right = this
    // step carries a compile/link error. Bottom-right because macro and E/X badges own the top-right;
    // message badges must not be mixed into that row.
    if (m_marked) {
        p->setPen(Qt::NoPen);
        p->setBrush(SfcUndeclaredColor());
        p->drawEllipse(QPointF(SfcStepW() - 9.0, SfcStepH() - 9.0), 4.5, 4.5);
    }

    // 动作块（名称 + 限定符[+ 时间] + 独立断点底板）
    for (size_t i = 0; i < m_actions.size(); ++i) {
        const QRectF ab(4, SfcStepH() + 2 + i * SfcActH(), SfcStepW() - 8, SfcActH() - 3);
        if (m_actions[i].breakpoint) {
            const QRectF bp = ab.adjusted(-2, -1, 2, 1);
            if (m_actions[i].breakpointOff) {
                p->setBrush(Qt::NoBrush);
                p->setPen(QPen(QColor(0xD1, 0x34, 0x38), 1.6, Qt::DashLine));
            } else {
                p->setBrush(QColor(0xD1, 0x34, 0x38, 70));
                p->setPen(QPen(QColor(0xD1, 0x34, 0x38), 1.8));
            }
            p->drawRoundedRect(bp, 4, 4);
        }
        p->setPen(QPen(ActBorderColor(), 1));
        p->setBrush(ActBodyColor());
        p->drawRoundedRect(ab, 3, 3);
        if (m_actions[i].breakpoint) {
            p->setPen(m_actions[i].breakpointOff ? QPen(QColor(0xD1, 0x34, 0x38), 1.4) : Qt::NoPen);
            p->setBrush(m_actions[i].breakpointOff ? Qt::NoBrush : QBrush(QColor(0xD1, 0x34, 0x38)));
            p->drawEllipse(QPointF(ab.left() + 6.0, ab.center().y()), 3.5, 3.5);
        }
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
        const int qualW = qMax(qfm.horizontalAdvance(qual),
                               ladderapp::EditorSettings::SfcQualifierWidth());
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

    // 属性列（对侧 property text cell）：步右侧一列，Show.Value 全关时为空、不占位。
    const std::vector<QString> props = propertyTexts();
    if (!props.empty()) {
        p->setPen(NodeSubTextColor());
        DrawSfcPropertyColumn(p, props, QPointF(SfcStepW() + kSfcPropGap, 0.0),
                              ladderapp::EditorSettings::SfcPropertyWidth());
    }
}

QVariant SfcStepItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    // 拖动过程中只刷连线：逐像素压撤销快照会把历史一次性填满（50 步全被
    // 同一次拖动吃掉），快照本身也是整图 JSON 序列化，拖一次要几百次。
    // 真正的内容快照在 mouseReleaseEvent 里补一次。
    if (change == ItemPositionHasChanged && m_scene != nullptr) {
        m_dragMoved = true;   // 只有真挪过的松手才补 chartChanged（单击不标脏）
        emit m_scene->geometryChanged();
    }
    return QGraphicsObject::itemChange(change, value);
}

void SfcStepItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    // 在线监视/调试态：宏步双击打开只读实时子图监视窗口；普通步保持只读不弹编辑框
    if (m_scene != nullptr) {
        if (!m_scene->Locked()) {
            m_scene->EditStepDialog(this);
        } else if (isMacro()) {
            emit m_scene->liveMacroViewRequested(stepName(), subchart(),
                                                 m_scene->MacroSuffixFor(this));
        }
    }
    QGraphicsObject::mouseDoubleClickEvent(event);
}

void SfcStepItem::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    m_dragMoved = false;   // 这次按下先记"没挪"，挪了由 itemChange 翻过来
    if (m_scene != nullptr) m_scene->setDraggingItem(true);
    QGraphicsObject::mousePressEvent(event);
}

void SfcStepItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    QGraphicsObject::mouseReleaseEvent(event);
    if (m_scene != nullptr) m_scene->setDraggingItem(false);
    if (m_dragMoved && m_scene != nullptr)
        emit m_scene->chartChanged();   // 拖动结束：补快照 + 标脏
    m_dragMoved = false;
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
    m_comment = QString::fromStdString(t.comment);
    m_language = QString::fromStdString(t.language);
    m_priority = t.priority;
    m_jump = t.jump;
    m_breakpoint = t.breakpoint;
    m_breakpointOff = t.breakpoint && t.breakpointOff;
    setPos(pos);
    setFlags(ItemIsMovable | ItemIsSelectable | ItemSendsGeometryChanges);
    if (SfcRenderCacheEnabled())
        setCacheMode(DeviceCoordinateCache);   // 同上：转换横杠与条件文本走离屏缓存
    // z 序：连线(-1) < 步(0) < 转换(1)。条件标注落在步与横杠之间的缝隙里，
    // 步压在它上面时文本会被吞掉（步数多、间距小的图上很明显）
    setZValue(1);
    UpdateToolTip();
}

// 同源互斥的判定顺序（排序键 = 优先级, 图形顺序）在图元上"点名"：
// 用户不必去翻文档也知道两条同源转换同拍为真时是谁先胜出
void SfcTransitionItem::UpdateToolTip()
{
    const QString rule =
        m_priority != 0
            ? tr("同源转换同拍为真时按优先级判定：数字小者先胜出（当前 [P%1]）。")
                  .arg(m_priority)
            : tr("同源转换同拍为真时按图形顺序取第一条（未指定优先级；可在双击"
                 "打开的对话框里设置 (PRIORITY := n)）。");
    QString tip = tr("条件：%1\n%2").arg(m_condition, rule);
    if (m_jump && !m_to.isEmpty()) {
        QString target = m_to.first();
        if (m_scene != nullptr) {
            if (SfcStepItem* s = m_scene->stepById(target))
                target = s->stepName();
        }
        tip += tr("\n跳转（jump）：条件为真时跳到目标步 %1。").arg(target);
    }
    if (m_marked) tip += tr("\n该转换上有诊断错误（见消息面板对应行）。");
    if (m_live) tip += tr("\n● 当前条件为真");
    // Element comment (CODESYS' "Comment" attribute): descriptive text, tooltip only.
    if (!m_comment.trimmed().isEmpty()) tip += QStringLiteral("\n") + m_comment.trimmed();
    setToolTip(tip);
}

void SfcTransitionItem::setLive(bool on)
{
    if (m_live == on) return;
    m_live = on;
    UpdateToolTip();
    update();
}

void SfcTransitionItem::setJump(bool on)
{
    if (m_jump == on) return;
    prepareGeometryChange();   // jump 折线在横杠下方扩了包围盒
    m_jump = on;
    UpdateToolTip();
    update();
    // 链接条数随 jump 变化（jump 不画 to 侧链接），几何交给 updateLinks
    if (m_scene != nullptr) emit m_scene->chartChanged();
}

void SfcTransitionItem::setPriority(int p)
{
    prepareGeometryChange();   // 标注可能变成更长的 [Pn] 前缀
    m_priority = p;
    UpdateToolTip();
    update();
}

void SfcTransitionItem::SetEndpoints(const QStringList& froms, const QStringList& tos)
{
    m_from = froms;
    m_to = tos;
}

void SfcTransitionItem::setCondition(const QString& c)
{
    prepareGeometryChange();   // 文本变长要先扩 boundingRect，否则标注被裁一半
    m_condition = c;
    UpdateToolTip();
    update();
}

// Element comment: descriptive text only (the compiler never reads it). The bar's
// geometry does not depend on it, so no prepareGeometryChange - only the tooltip changes.
void SfcTransitionItem::setComment(const QString& c)
{
    prepareGeometryChange();
    m_comment = c;
    UpdateToolTip();
    update();
}

void SfcTransitionItem::SyncFromChart(const SfcTransition& t)
{
    prepareGeometryChange();
    m_id = QString::fromStdString(t.id);
    m_from.clear();
    for (const auto& f : t.from) m_from << QString::fromStdString(f);
    m_to.clear();
    for (const auto& tt : t.to) m_to << QString::fromStdString(tt);
    m_condition = QString::fromStdString(t.condition);
    m_comment = QString::fromStdString(t.comment);
    m_language = QString::fromStdString(t.language);
    m_priority = t.priority;
    m_jump = t.jump;
    m_breakpoint = t.breakpoint;
    m_breakpointOff = t.breakpoint && t.breakpointOff;
    UpdateToolTip();
}

// see SfcStepItem::setBreakpoint: a breakpoint is not "the chart changed"; only invalidating the cache draws the plate
void SfcTransitionItem::setBreakpoint(bool on, bool off)
{
    const bool o = on && off;
    if (m_breakpoint == on && m_breakpointOff == o) return;
    m_breakpoint = on;
    m_breakpointOff = o;
    if (cacheMode() != QGraphicsItem::NoCache) {
        const QGraphicsItem::CacheMode m = cacheMode();
        setCacheMode(QGraphicsItem::NoCache);
        setCacheMode(m);
    }
    update();
}

// 条件标注（含 [Pn] 前缀）—— boundingRect 量宽与 paint 用同一份，免得画的和
// 撞击检测的不是一回事
QString SfcTransitionItem::label() const
{
    if (m_priority == 0) return m_condition;
    return QStringLiteral("[P%1] ").arg(m_priority) + m_condition;
}

// 对侧判据是转换名 trim + 大小写不敏感地恰为 TRUE/FALSE（[E]SFCCellLayouter.cs:
// 499-503；SFCEditor.cs:3176 的编辑后重判同一条）。优先级前缀 [Pn] 不参与判定。
QColor SfcTransitionItem::conditionColor() const
{
    const QString t = m_condition.trimmed().toUpper();
    if (t == QStringLiteral("TRUE") || t == QStringLiteral("FALSE"))
        return ladderapp::EditorSettings::SfcBooleanColor();
    return NodeSubTextColor();
}

// 右侧条件区的几何常量（CODESYS：条件文本放在横杠**右侧**而不是压在上方）
namespace {
constexpr qreal kTransLabelGap = 6.0;    // 横杠右端到文本的间距
constexpr qreal kTransLabelMax = 260.0;  // 文本最长 260，超出省略
constexpr qreal kJumpNameMax = 160.0;    // jump 目标名最长 160
constexpr qreal kJumpDrop = 12.0;        // jump 折线向下折的高度
constexpr qreal kJumpTipX = 20.0;        // jump 箭头尖的 x
} // namespace

std::vector<QString> SfcTransitionItem::propertyTexts() const
{
    std::vector<QString> out;
    const QString cls = QStringLiteral("Transition");
    if (!m_comment.trimmed().isEmpty() &&
        ladderapp::EditorSettings::SfcShowPropertyValue(cls, QStringLiteral("Comment"))) {
        out.push_back(
            ladderapp::EditorSettings::SfcShowPropertyName(cls, QStringLiteral("Comment"))
                ? QStringLiteral("Comment: ") + m_comment
                : m_comment);
    }
    // CalcActiveTransOnly：对侧在线时挂 <转换>__ 监视格（源步都激活 = TRUE）。
    if (m_scene != nullptr && m_scene->calcActiveTransOnly() &&
        m_scene->onlineActive())
        out.push_back(activeNow() ? QStringLiteral("TRUE") : QStringLiteral("FALSE"));
    return out;
}

qreal SfcTransitionItem::propertyColumnHeight() const
{
    const std::vector<QString> texts = propertyTexts();
    if (texts.empty()) return 0.0;
    const QFont f = m_scene != nullptr ? m_scene->font() : qApp->font();
    return SfcPropColumnHeight(texts, QFontMetrics(f),
                               ladderapp::EditorSettings::SfcPropertyWidth());
}

bool SfcTransitionItem::activeNow() const
{
    if (m_scene == nullptr || !m_scene->onlineActive() || m_from.isEmpty()) return false;
    for (const QString& id : m_from) {
        const SfcStepItem* s = m_scene->stepById(id);
        if (s == nullptr || !s->isLive()) return false;
    }
    return true;
}

qreal SfcTransitionItem::labelTextWidth() const
{
    const QFont f = m_scene != nullptr ? m_scene->font() : qApp->font();
    const QFontMetricsF fm(f);
    return qMin(fm.horizontalAdvance(label()), kTransLabelMax);
}

// jump 目标步名（查不到步就显示 id）—— tooltip/宽度/paint 三处共用
static QString JumpTargetName(SfcScene* scene, const QStringList& to)
{
    if (to.isEmpty()) return QString();
    if (scene != nullptr) {
        if (SfcStepItem* s = scene->stepById(to.first()))
            return s->stepName();
    }
    return to.first();
}

qreal SfcTransitionItem::jumpNameWidth() const
{
    if (!m_jump) return 0.0;
    const QFont f = m_scene != nullptr ? m_scene->font() : qApp->font();
    const QFontMetricsF fm(f);
    return qMin(fm.horizontalAdvance(JumpTargetName(m_scene, m_to)), kJumpNameMax);
}

// 包围盒：横杠本体（28 命中宽）+ 右侧条件文本；jump 再向右下扩出箭头与目标名
QRectF SfcTransitionItem::boundingRect() const
{
    qreal left = -SfcTransW() / 2 - 2.0;
    // The diagnostic red dot is drawn OUTSIDE the bar's left end (the right side belongs to the
    // condition annotation); when present, extend the left bounding edge or clicks outside the rect
    // get clipped and stop landing.
    if (m_marked) left = -SfcTransW() / 2 - 15.0;
    qreal right = SfcTransW() / 2 + kTransLabelGap + labelTextWidth() + 8.0;
    qreal top = -13.0;
    qreal bottom = 13.0;
    if (m_jump) {
        right = qMax(right, kJumpTipX + 6.0 + jumpNameWidth() + 8.0);
        bottom = qMax(bottom, SfcTransH() / 2 + kJumpDrop + 13.0);
    }
    // 属性列接在条件标注右侧；列比标注高时向下扩包围盒。
    const qreal propW = propertyTexts().empty()
                            ? 0.0
                            : qreal(ladderapp::EditorSettings::SfcPropertyWidth());
    if (propW > 0.0) {
        const qreal propX = SfcTransW() / 2 + kTransLabelGap + labelTextWidth() +
                            kSfcPropGap;
        right = qMax(right, propX + propW + 2.0);
        bottom = qMax(bottom, -11.0 + propertyColumnHeight() + 2.0);
    }
    return QRectF(left, top, right - left, bottom - top);
}

void SfcTransitionItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    // breakpoint base plate (same drawing as SfcStepItem::paint): bar + condition annotation sit on the plate
    if (m_breakpoint) {
        const QRectF plate = boundingRect().adjusted(1.0, 1.0, -1.0, -1.0);
        p->save();
        p->setRenderHint(QPainter::Antialiasing, false);
        if (m_breakpointOff) {
            p->setPen(QPen(QColor(0xF0, 0x80, 0x80), 1.2));
            p->setBrush(Qt::NoBrush);
            p->drawRect(plate);
        } else {
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(0xF0, 0x80, 0x80));
            p->drawRect(plate);
        }
        p->restore();
    }
    p->setRenderHint(QPainter::Antialiasing);
    const QRectF bar(-SfcTransW() / 2, -SfcTransH() / 2, SfcTransW(), SfcTransH());
    p->setPen(Qt::NoPen);
    // 在线条件为真：横杠刷主题强调蓝（选中仍以选中橙为准）
    QColor barColor = Canvas::Color(Canvas::Sfc, Canvas::SfcTransition);
    if (m_live) barColor = Canvas::Color(Canvas::Sfc, Canvas::SfcAccent);
    p->setBrush(isSelected() ? NodeSelColor() : barColor);
    p->drawRect(bar);
    // Diagnostic attachment (CODESYS MessageIndication): a red dot at the bar's left end = this
    // transition carries a compile/link error. Distinct from the red wavy underline for "undeclared
    // variable in the condition": that one is a name lookup failure, this one is the compiler naming
    // the element. The dot shares the same red (same message: "error here").
    if (m_marked) {
        p->setPen(Qt::NoPen);
        p->setBrush(SfcUndeclaredColor());
        p->drawEllipse(QPointF(-SfcTransW() / 2 - 8.0, 0.0), 4.5, 4.5);
    }
    // 多源/多目标不再在横杠边画 48px 短双线 —— 满幅的并行/选择汇流排由
    // SfcBusItem 在 updateLinks/rebuildBuses 里统一画。

    // 条件标注：横杠**右侧**左对齐、纵向居中；带优先级时前缀 [Pn]（IEC 的
    // (PRIORITY := n)，0 = 未指定不显示）。长文本 elide 到 260。
    const QString text = p->fontMetrics().elidedText(
        label(), Qt::ElideRight, int(kTransLabelMax));
    const qreal labelW = p->fontMetrics().horizontalAdvance(text);
    const QRectF labelRect(SfcTransW() / 2 + kTransLabelGap, -11,
                           qMax(labelW, 1.0), 22);
    p->setPen(conditionColor());
    p->drawText(labelRect, Qt::AlignLeft | Qt::AlignVCenter, text);
    // 未声明变量：条件文本底下红色波浪线（跟随右侧文本）
    if (m_undeclared) {
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        p->setPen(QPen(SfcUndeclaredColor(), 1.4));
        const qreal tx = labelRect.left();
        const qreal ty = labelRect.bottom() - 1.0;
        QPainterPath path;
        for (int px = 0; px <= int(labelW); ++px) {
            const qreal py = ty + qSin(qreal(px) * 2.0 * M_PI / 4.0);
            if (px == 0) path.moveTo(tx, py);
            else path.lineTo(tx + px, py);
        }
        p->drawPath(path);
        p->restore();
    }

    // 属性列（对侧 property text cell）：条件标注右侧一列；Show.Value 全关时
    // 为空、不占位。CalcActiveTransOnly 的在线监视格也走这一列。
    const std::vector<QString> props = propertyTexts();
    if (!props.empty()) {
        p->setPen(NodeSubTextColor());
        const qreal propX = SfcTransW() / 2 + kTransLabelGap + labelTextWidth() +
                            kSfcPropGap;
        DrawSfcPropertyColumn(p, props, QPointF(propX, -11.0),
                              ladderapp::EditorSettings::SfcPropertyWidth());
    }

    // jump 跳转图元（CODESYS jump symbol）：横杠下沿 → 竖直下折 12 → 右向箭头，
    // 箭头后跟目标步名。to 侧不再画普通链接（见 updateLinks）
    if (m_jump) {
        const qreal y0 = SfcTransH() / 2;
        const qreal jy = y0 + kJumpDrop;
        p->save();
        p->setRenderHint(QPainter::Antialiasing, true);
        const QColor lc = LinkColor();
        p->setPen(QPen(lc, 1.6));
        p->setBrush(lc);
        QPainterPath line;
        line.moveTo(0, y0);
        line.lineTo(0, jy);
        line.lineTo(kJumpTipX - 9, jy);
        p->drawPath(line);
        QPainterPath tri;
        tri.moveTo(kJumpTipX, jy);
        tri.lineTo(kJumpTipX - 9, jy - 4.5);
        tri.lineTo(kJumpTipX - 9, jy + 4.5);
        tri.closeSubpath();
        p->drawPath(tri);
        const QString name = p->fontMetrics().elidedText(
            JumpTargetName(m_scene, m_to), Qt::ElideRight, int(kJumpNameMax));
        p->setPen(NodeSubTextColor());
        const QRectF nr(kJumpTipX + 6, jy - 11,
                        qMax<qreal>(p->fontMetrics().horizontalAdvance(name), 1.0), 22);
        p->drawText(nr, Qt::AlignLeft | Qt::AlignVCenter, name);
        p->restore();
    }
}

QVariant SfcTransitionItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    // 同 SfcStepItem::itemChange：拖动逐像素只刷连线，快照在 mouseReleaseEvent 补
    if (change == ItemPositionHasChanged && m_scene != nullptr)
        emit m_scene->geometryChanged();
    return QGraphicsObject::itemChange(change, value);
}

void SfcTransitionItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* event)
{
    // 同 SfcStepItem：只锁双击这个手势，不锁对话框函数（截图路径要能直开）
    if (m_scene != nullptr && !m_scene->Locked())
        m_scene->EditTransitionDialog(this);
    QGraphicsObject::mouseDoubleClickEvent(event);
}

void SfcTransitionItem::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    m_pressPos = pos();
    // 拖动期间先关掉自动吸附：否则 itemChange 发出的 geometryChanged 会让
    // updateLinks 每个像素都把它拽回端点中点，视觉上就是"按住拖不动"
    m_dragging = true;
    if (m_scene != nullptr) m_scene->setDraggingItem(true);
    QGraphicsObject::mousePressEvent(event);
}

void SfcTransitionItem::mouseReleaseEvent(QGraphicsSceneMouseEvent* event)
{
    QGraphicsObject::mouseReleaseEvent(event);
    m_dragging = false;
    if (m_scene != nullptr) m_scene->setDraggingItem(false);
    // 真挪了才停掉自动吸附（单纯点一下选中它不能把"跟随端点中点"关掉），
    // 也只有真挪了才补 chartChanged —— 单击不该把文件标脏
    if (pos() != m_pressPos) {
        m_follow = false;
        if (m_scene != nullptr) emit m_scene->chartChanged();
    }
}

// ============================ 连线（折线 + 箭头） ============================

void SfcLinkItem::paint(QPainter* p, const QStyleOptionGraphicsItem* option,
                        QWidget* widget)
{
    QGraphicsPathItem::paint(p, option, widget);
    drawArrowHead(p);
}

// 末端箭头：画在路径最后一段的终点，朝向就是那一段的方向。
// SFC 的边有方向，一根等宽直线看不出从哪到哪 —— 并行分叉（一进多出）时尤其要命
void SfcLinkItem::drawArrowHead(QPainter* p) const
{
    const QPainterPath path = this->path();
    const int n = path.elementCount();
    if (n < 2) return;
    const QPointF tip(path.elementAt(n - 1).x, path.elementAt(n - 1).y);
    const QPointF prev(path.elementAt(n - 2).x, path.elementAt(n - 2).y);
    QPointF dir = tip - prev;
    const qreal len = std::hypot(dir.x(), dir.y());
    if (len < 1e-6) return;
    dir /= len;
    const QPointF nrm(-dir.y(), dir.x());
    const qreal body = 9.0, half = 4.0;
    QPainterPath tri;
    tri.moveTo(tip);
    tri.lineTo(tip - dir * body + nrm * half);
    tri.lineTo(tip - dir * body - nrm * half);
    tri.closeSubpath();
    p->save();
    p->setRenderHint(QPainter::Antialiasing, true);
    p->setPen(Qt::NoPen);
    p->setBrush(pen().color());
    p->drawPath(tri);
    p->restore();
}

// ============================ 汇流排（选择单线 / 并行双线） ============================

void SfcBusItem::paint(QPainter* p, const QStyleOptionGraphicsItem*, QWidget*)
{
    // paint 时现取配色：主题切换随场景重绘自动换装，不必进 RetuneLinkPens
    const QColor c = LinkColor();
    p->setPen(Qt::NoPen);
    p->setBrush(c);
    if (m_parallel) {
        // 双横线：上下各 2px，中间留 1px 缝（rect 高 5：0..2 与 3..5）
        p->drawRect(QRectF(m_rect.left(), m_rect.top(), m_rect.width(), 2));
        p->drawRect(QRectF(m_rect.left(), m_rect.bottom() - 2, m_rect.width(), 2));
    } else {
        p->drawRect(m_rect);
    }
}

// ============================ 场景 ============================

// 动作挂接的插入位次（规则本体在头文件那段注释里，这里只落那条算术）
int SfcActionInsertIndex(int rowCount, int focusRow, bool after)
{
    if (rowCount < 0) rowCount = 0;
    if (focusRow < 0 || focusRow >= rowCount) return after ? rowCount : 0;
    return after ? focusRow + 1 : focusRow;
}

SfcScene::SfcScene(QObject* parent) : QGraphicsScene(parent)
{
    setSceneRect(-2000, -2000, 4000, 4000);
    setBackgroundBrush(CanvasBgColor());
    // 拖动中的逐像素经 0ms 合并刷连线（scheduleUpdateLinks），内容变化才走 chartChanged
    //（压撤销快照 + 刷脏标记 + 全量刷连线与汇流排）。
    connect(this, &SfcScene::chartChanged, this, &SfcScene::updateLinks);
    connect(this, &SfcScene::geometryChanged, this, &SfcScene::scheduleUpdateLinks);
    // 图变了就重判条件里的未声明红线：步改名/删除会让"曾被当步名滤掉"的标识符
    // 重新变成普通名字（反过来也一样）。只挂在 chartChanged 上 —— 它每次拖动只发
    // 一次，挂在逐像素的 geometryChanged 上就是每像素扫一遍全部条件
    connect(this, &SfcScene::chartChanged, this,
            [this] { setUndeclaredNames(m_undeclared); });
}

void SfcScene::drawBackground(QPainter* p, const QRectF& rect)
{
    QGraphicsScene::drawBackground(p, rect);
    // 网格：预生成一格瓦片后用纹理刷平铺（原来按视口逐条画线，滚动出缓存区时
    // 每次都要画上百条线）。瓦片随主题重建，见 InvalidateItemCaches()。
    constexpr int grid = 24;
    const qreal dpr = GridDpr();
    if (m_gridTile.isNull() || !qFuzzyCompare(m_gridTileDpr, dpr)) {
        const QSize tilePx(qMax(1, qRound(grid * dpr)), qMax(1, qRound(grid * dpr)));
        m_gridTile = QImage(tilePx, QImage::Format_ARGB32_Premultiplied);
        m_gridTile.setDevicePixelRatio(dpr);
        m_gridTile.fill(Qt::transparent);
        QPainter tp(&m_gridTile);
        tp.setRenderHint(QPainter::Antialiasing, false);
        tp.setPen(QPen(CanvasGridColor(), 1));
        // 落笔收在瓦片内（0.5 起）：半分格线被裁掉会让平铺后的网格线缺一半
        tp.drawLine(QPointF(0.5, 0), QPointF(0.5, grid));
        tp.drawLine(QPointF(0, 0.5), QPointF(grid, 0.5));
        m_gridTileDpr = dpr;
    }
    p->setPen(Qt::NoPen);
    p->fillRect(rect, QBrush(m_gridTile));
}

qreal SfcScene::GridDpr() const
{
    // 瓦片要按"一个场景单位 = 多少**设备**像素"来栅格化：视图缩放（transform.m11）
    // 也要算进去。原来只取 devicePixelRatioF，放大后网格线跟着糊成一团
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
void SfcScene::InvalidateItemCaches()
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

// 几何选项变了之后的一次完整换装：逐个图元先报"边界要变了"再重画。少了这一句，
// boundingRect 按新尺寸算出来但场景里还留着旧矩形 —— 命中区、选中框、连线端点
// 都会按老步宽走（看起来就是"改了选项没反应，点哪儿都不是那儿"）。
void SfcScene::RefreshGeometry()
{
    for (SfcStepItem* s : m_steps)
        if (s != nullptr) s->RefreshMetrics();
    for (SfcTransitionItem* t : m_transitions)
        if (t != nullptr) t->RefreshMetrics();
    updateLinks();
    updateSceneRect();
    update();
}

SfcStepItem* SfcScene::stepById(const QString& id) const
{
    return m_stepById.value(id, nullptr);
}

SfcTransitionItem* SfcScene::transById(const QString& id) const
{
    for (SfcTransitionItem* t : m_transitions)
        if (t->id() == id) return t;
    return nullptr;
}

QStringList SfcScene::stepNames() const
{
    QStringList out;
    for (const SfcStepItem* s : m_steps)
        if (s != nullptr) out << s->stepName();
    return out;
}

// 未声明变量标注：转换条件是 ST 表达式，扫出里面的未声明标识符后打标。
// 每次按当前条件重算（条件可能被双击改过），转换数量是几十级别，重算即可。
void SfcScene::setUndeclaredNames(const QSet<QString>& lowerNames)
{
    // m_undeclared 存**原名单**（宿主给的），步名过滤在每次使用时做 —— 存过滤后的
    // 结果会让被过滤掉的名字永远回不来（步改名后条件里的旧名就再也不会重新判定）。
    // lowerNames 可能就是 m_undeclared 自己（chartChanged 里的重判入口），先拷出来
    const QSet<QString> raw = lowerNames;
    const QSet<QString> names = filterStepNames(raw);
    m_undeclared = raw;
    for (SfcTransitionItem* t : m_transitions) {
        bool any = false;
        if (names.isEmpty() || t->condition().isEmpty()) {
            t->setUndeclared(false);
            continue;
        }
        // 条件是一行 ST 表达式：按标识符切出来逐个查名单
        const QString cond = t->condition();
        int i = 0;
        while (i < cond.size()) {
            const QChar c = cond[i];
            if (c.isLetter() || c == QChar('_')) {
                const int s0 = i;
                while (i < cond.size() &&
                       (cond[i].isLetterOrNumber() || cond[i] == QChar('_')))
                    ++i;
                // 成员访问（T1.PT / Step3.X）：点号后的名字是成员不是变量 ——
                // 与编译器的 <步>.X/.T 口径一致地跳过（基名照常查）
                if (s0 > 0 && cond[s0 - 1] == QLatin1Char('.')) continue;
                if (names.contains(cond.mid(s0, i - s0).toLower())) {
                    any = true;
                    break;
                }
                continue;
            }
            ++i;
        }
        t->setUndeclared(any);
    }
}

QSet<QString> SfcScene::filterStepNames(const QSet<QString>& lowerNames) const
{
    if (lowerNames.isEmpty()) return lowerNames;
    QSet<QString> out = lowerNames;
    for (SfcStepItem* s : m_steps) out.remove(s->stepName().toLower());
    // 祖先步名（子图窗口）：编译器里子图继承 parent->visible，同样要滤
    for (const QString& n : m_ancestorSteps) out.remove(n.toLower());
    return out;
}

// 祖先步名集合（宏步子图窗口灌入），见头文件。名单变了要重判一次当前标注 ——
// 灌入方（EditStepDialog 开子图窗口）的调用序在 LoadFrom/SetUndeclaredNames 之前，
// 本函数自己也重判一遍，两边都不依赖对方顺序
void SfcScene::setAncestorStepNames(const QStringList& names)
{
    m_ancestorSteps = names;
    if (!m_undeclared.isEmpty()) setUndeclaredNames(m_undeclared);
}

// 输入助手的符号作用域（见头文件）。纯数据，不触发任何重绘/标脏 —— 它只喂对话框。
void SfcScene::setScopedOperandWords(const QStringList& local, const QStringList& global)
{
    m_localWords = local;
    m_globalWords = global;
}

// 助手要展示的符号分组。宿主下发过任一份作用域就按局部/全局拆开（CODESYS 的 Variables
// 类别里这两项本来是两个独立开关）；两份都空 = 宿主没下发，退回单组平表 —— 拆分不该
// 让任何老调用点失去候选词。
QList<SfcAssistGroup> SfcScene::operandAssistantGroups() const
{
    QList<SfcAssistGroup> out;
    if (m_localWords.isEmpty() && m_globalWords.isEmpty()) {
        out.append({tr("符号"), EditorServices::OperandWords()});
    } else {
        out.append({tr("局部变量"), m_localWords});
        out.append({tr("全局变量"), m_globalWords});
    }
    return out;
}

// 整词替换成等长空格：长度不变，条件里其它名字的位置与拼法都不受影响，宿主那边
// 扫出来的就只有真正落在工程变量空间里的引用。步名之间互为前缀（S1 / S10）时
// 靠 (?<![A-Za-z0-9_]) / (?![A-Za-z0-9_]) 两侧夹住，不会把 S10 里的 S1 挖掉一半。
// 两遍：先挖成员引用整段（Step3.T / Step3.x）—— 只挖基名会把 ".T" 的尾巴留给
// 扫描器（那个 T 是成员不是变量，单独扫出来必然误报），再挖裸步名。
QString SfcScene::maskStepNames(const QString& text) const
{
    if (text.isEmpty()) return text;
    QStringList all;                      // 本图步名 + 祖先步名（子图窗口里两者都合法）
    for (SfcStepItem* s : m_steps) all << s->stepName();
    all += m_ancestorSteps;
    if (all.isEmpty()) return text;
    QString out = text;
    for (const QString& nm : all) {
        if (nm.isEmpty()) continue;
        const QRegularExpression mem(
            QStringLiteral("(?<![A-Za-z0-9_])") + QRegularExpression::escape(nm)
            + QStringLiteral("\\s*\\.\\s*[TtXx](?![A-Za-z0-9_])"),
            QRegularExpression::CaseInsensitiveOption);
        int pos = 0;
        for (;;) {
            const auto m = mem.match(out, pos);
            if (!m.hasMatch()) break;
            out.replace(m.capturedStart(), m.capturedLength(),
                        QString(m.capturedLength(), QLatin1Char(' ')));
            pos = m.capturedStart() + m.capturedLength();
        }
        const QRegularExpression re(
            QStringLiteral("(?<![A-Za-z0-9_])")
            + QRegularExpression::escape(nm) + QStringLiteral("(?![A-Za-z0-9_])"),
            QRegularExpression::CaseInsensitiveOption);
        out.replace(re, QString(nm.size(), QLatin1Char(' ')));
    }
    return out;
}

// 动作体/内联体的未声明扫描器（由主窗口灌入 VarScope 的扫描结果）。
// 场景自己不认 ST/IL 语法，编译期与编辑期必须同一口径，所以扫描交给宿主
void SfcScene::setBodyScanner(BodyScanner scan)
{
    m_bodyScan = std::move(scan);
}

QSet<QString> SfcScene::scanBody(const QString& text, bool isIl) const
{
    if (!m_bodyScan) return QSet<QString>();
    // maskStepNames 先行：Step3.T / Step3.X 这类成员引用整段挖掉，宿主扫描器
    // 就不会把成员名（T/X）当成孤立的未声明变量报出来
    return filterStepNames(m_bodyScan(maskStepNames(text), isIl));
}

// 在线监视：把当前激活的步点亮。按**步名**（不是 id）匹配，大小写不敏感 ——
// 运行期变量 $SFC_<pou>_X_<步名> 里就是步名
void SfcScene::setLiveSteps(const QSet<QString>& lowerStepNames)
{
    m_live = lowerStepNames;
    bool changed = false;
    for (SfcStepItem* s : m_steps)
        changed = s->setLive(lowerStepNames.contains(s->stepName().toLower())) || changed;
    // 转换的监视格（CalcActiveTransOnly）按**源步**的激活态画，转换自己不监听
    // 步的状态 —— 步有变化时必须整幅刷一次；没变化（30ms 一拍的同值重推）不刷。
    if (changed && m_calcActiveTransOnly && m_onlineActive) update();
}

void SfcScene::setLiveStepTimes(const QMap<QString, QString>& lowerNameToText)
{
    m_lastStepTimes = lowerNameToText;   // kept for a later SetShowStepTimes(true)
    for (SfcStepItem* s : m_steps) {
        const QString t = lowerNameToText.value(s->stepName().toLower());
        // Option off (ShowOnlineStepTime disabled): the host keeps pushing, the canvas stays clean.
        s->setLiveTime(m_showStepTimes ? t : QString());
    }
}

void SfcScene::SetShowStepTimes(bool on)
{
    if (m_showStepTimes == on) return;
    m_showStepTimes = on;
    // Replay the last push so a toggle-on is instant (the host's next refresh would also do it,
    // but that can be a while away -- and off must never leave stale text hanging).
    for (SfcStepItem* s : m_steps) {
        const QString t = m_lastStepTimes.value(s->stepName().toLower());
        s->setLiveTime(on ? t : QString());
    }
    update();
}

// 在线：按转换 id 把为真的条件点亮（空集合 = 全部取消）。id 由宿主从编译器// 生成的转换真值槽下标反查（见 EditorWindow 的监视频块）
void SfcScene::setLiveTransitions(const QSet<QString>& ids)
{
    for (SfcTransitionItem* t : m_transitions)
        t->setLive(ids.contains(t->id()));
}

// 在线监视态开关：CalcActiveTransOnly 的监视格是转换属性列的一行，出现/消失会改
// boundingRect（列宽是固定的，但高度会多一行），所以先让每个转换重报边界再重画。
void SfcScene::setOnlineActive(bool on)
{
    if (m_onlineActive == on) return;
    m_onlineActive = on;
    for (SfcTransitionItem* t : m_transitions)
        t->RefreshMetrics();
    update();
}

namespace {
// 对话框展示用的"当前生效值"：空表按全开补齐 12 项（与编译器的旧工程口径一致）。
std::map<std::string, SfcChart::FlagOption> EffectiveFlagOptions(
    const std::map<std::string, SfcChart::FlagOption>& raw)
{
    std::map<std::string, SfcChart::FlagOption> out = raw;
    for (SfcFlag f : SfcImplementedFlags())
        if (out.find(SfcFlagName(f)) == out.end())
            out[SfcFlagName(f)] = SfcChart::FlagOption{};
    return out;
}
} // namespace

void SfcScene::SetFlagOptions(const std::map<std::string, SfcChart::FlagOption>& f)
{
    SetPouOptions(f, m_calcActiveTransOnly);
}

QSet<QString> SfcScene::DisabledFlagNames() const
{
    QSet<QString> out;
    for (SfcFlag f : SfcImplementedFlags()) {
        const auto it = m_flags.find(SfcFlagName(f));
        if (it != m_flags.end() && !it->second.use)
            out.insert(QString::fromLatin1(SfcFlagName(f)).toLower());
    }
    return out;
}

void SfcScene::SetCalcActiveTransOnly(bool on)
{
    SetPouOptions(m_flags, on);
}

void SfcScene::SetPouOptions(const std::map<std::string, SfcChart::FlagOption>& f,
                             bool calcActive)
{
    m_flags = f;
    m_calcActiveTransOnly = calcActive;
    // 监视格是否出现取决于 calcActive：属性列高度可能变，让转换重报边界。
    for (SfcTransitionItem* t : m_transitions)
        if (t != nullptr) t->RefreshMetrics();
    emit chartChanged();   // 随图存盘 + 撤销快照（JSON 相同则 Snapshot 不收栈）
}

// Diagnostic attachment (CODESYS MessageIndication equivalent): project "this element has an
// error" onto items. Keys follow HighlightElement exactly (step id / step name / transition id,
// step names case-insensitive) -- the compiler emits exactly these three, and diverging rules
// would let double-click navigate while the badge fails to draw. Replayed in full every compile:
// anything off the list must be cleared, or a fixed diagram keeps showing a stale badge --
// reporting an error that no longer exists (FBD's SetNodeErrors does the same; see the compile
// exit in EditorWindow).
void SfcScene::setMarkedElements(const QSet<QString>& keys)
{
    for (SfcStepItem* s : m_steps) {
        const bool on = keys.contains(s->id()) ||
                        keys.contains(s->stepName()) ||
                        keys.contains(s->stepName().toLower());
        s->setMarked(on);
    }
    for (SfcTransitionItem* t : m_transitions)
        t->setMarked(keys.contains(t->id()));
}

// F9 tri-state: none -> breakpoint -> disabled -> none (the same rule as the FBD canvas).
bool SfcScene::ToggleBreakpointOnSelected()
{
    bool changed = false;
    for (QGraphicsItem* it : selectedItems()) {
        if (auto* s = qgraphicsitem_cast<SfcStepItem*>(it)) {
            if (!s->hasBreakpoint()) s->setBreakpoint(true, false);
            else if (!s->breakpointOff()) s->setBreakpoint(true, true);
            else s->setBreakpoint(false, false);
            changed = true;
        } else if (auto* t = qgraphicsitem_cast<SfcTransitionItem*>(it)) {
            if (!t->hasBreakpoint()) t->setBreakpoint(true, false);
            else if (!t->breakpointOff()) t->setBreakpoint(true, true);
            else t->setBreakpoint(false, false);
            changed = true;
        }
    }
    return changed;
}

// recursive helper for SfcScene::ClearBreakpoints: walk a chart model and drop every mark.
// Macro-step sub-charts nest one chart per step -- the same shape EditorWindow::elementBreakpoints
// walks when it folds keys into device positions.
static bool ClearChartBreakpoints(ladderapp::SfcChart* c)
{
    bool changed = false;
    for (auto& s : c->steps) {
        if (s.breakpoint || s.breakpointOff) {
            s.breakpoint = false;
            s.breakpointOff = false;
            changed = true;
        }
        for (auto& a : s.actions) {
            if (a.breakpoint || a.breakpointOff) {
                a.breakpoint = false;
                a.breakpointOff = false;
                changed = true;
            }
        }
        if (!s.subchart.steps.empty() && ClearChartBreakpoints(&s.subchart)) changed = true;
    }
    for (auto& t : c->transitions) {
        if (t.breakpoint || t.breakpointOff) {
            t.breakpoint = false;
            t.breakpointOff = false;
            changed = true;
        }
    }
    return changed;
}

// "Clear all": the debug panel button promises to clear every POU's breakpoints, canvas marks
// included. Sub-chart marks are cleared in the step's stored sub-chart model too: they carry a
// layer-chain key and would otherwise keep stopping the debugger invisibly.
bool SfcScene::ClearBreakpoints()
{
    bool changed = false;
    for (SfcStepItem* s : m_steps) {
        if (s->hasBreakpoint() || s->breakpointOff()) {
            s->setBreakpoint(false, false);
            changed = true;
        }
        if (s->clearActionBreakpoints()) changed = true;
        if (!s->subchart().steps.empty()) {
            SfcChart c = s->subchart();
            if (ClearChartBreakpoints(&c)) {
                s->setSubchart(c);
                changed = true;
            }
        }
    }
    for (SfcTransitionItem* t : m_transitions) {
        if (t->hasBreakpoint() || t->breakpointOff()) {
            t->setBreakpoint(false, false);
            changed = true;
        }
    }
    return changed;
}

// 在线"置步/复位步"（见头文件 SfcStepActivate）：画布只交出"步名 + 想要的状态"。
// 为什么不在画布这边拼 $SFC_<pou>_X_<步名>：画布不知道 POU 名（宏步子图窗口里更是
// 另一张图），而且"落哪条通路"是宿主 writeOrForceVar 的事 —— 画布复算第二套就会
// 与 FBD 的写值/强制漂开。所以这一跳只做参数转发与拒绝原因的产出。
bool SfcScene::activateStep(const QString& stepName, SfcStepActivate what, QString* why)
{
    if (stepName.trimmed().isEmpty()) {
        if (why) *why = tr("这一枚图元不是一个步");
        return false;
    }
    if (!m_stepActivate) {
        if (why) *why = tr("宿主没有给置步出口（需先登录在线或启动调试）");
        return false;
    }
    return m_stepActivate(stepName, what, why);
}

// 被强制压住的步名（小写）-> "F" 角标。空集合 = 全部撤净（停机/断开）。
// 名字按小写比对（与 m_live 同一口径；宿主侧拿到的强制表键是槽名，POU 名的大小写
// 不保证，所以统一折成小写再比）。
void SfcScene::setForcedSteps(const QSet<QString>& lowerStepNames)
{
    for (SfcStepItem* s : m_steps) {
        if (s == nullptr) continue;
        s->setForced(lowerStepNames.contains(s->stepName().toLower()));
    }
}

// F7 诊断双击定位：SFC 没有"源码行"，诊断带的是画布元素 id
//（步 id / 步名 / 转换 id）。选中 + 滚到视野中央，用户一眼看到出错的图元。
void SfcScene::HighlightElement(const QString& elementId)
{
    if (elementId.isEmpty()) return;
    QGraphicsItem* hit = stepById(elementId);
    if (hit == nullptr) {
        for (SfcStepItem* s : m_steps) {
            if (QString::compare(s->stepName(), elementId, Qt::CaseInsensitive) == 0) {
                hit = s;
                break;
            }
        }
    }
    if (hit == nullptr) {
        for (SfcTransitionItem* t : m_transitions) {
            if (t->id() == elementId) {
                hit = t;
                break;
            }
        }
    }
    if (hit == nullptr) return;
    clearSelection();
    hit->setSelected(true);
    if (!views().isEmpty()) {
        views().first()->centerOn(hit);
        views().first()->ensureVisible(hit, 80, 80);
    }
    update();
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
    m_stepById.clear();
    m_transitions.clear();
    m_links.clear();
    m_buses.clear();   // clear() 已销毁图元，这里只清悬空指针表
    m_actions = c.actions;
    m_flags = c.flags;
    m_calcActiveTransOnly = c.calcActiveTransOnly;

    for (const auto& s : c.steps) {
        auto* it = new SfcStepItem(this, s);
        it->setFlag(QGraphicsItem::ItemIsMovable, !m_locked);
        m_steps.append(it);
        m_stepById.insert(it->id(), it);
        addItem(it);
    }
    for (const auto& t : c.transitions) {
        auto* it = new SfcTransitionItem(this, t, MidpointOf(t));
        it->setFlag(QGraphicsItem::ItemIsMovable, !m_locked);
        m_transitions.append(it);
        addItem(it);
    }
    updateLinks();
}

// Load-time self-heal: promote the visually first (topmost-leftmost) step when
// the chart has steps but no initial one. Mirrors AddStepBelow ("first step
// becomes initial") and matches the compiler rule "exactly one initial step".
// Called from SfcEditor::LoadFrom on external loads only - undo/redo replay
// restores snapshots verbatim, since the user may be in the middle of moving
// the initial flag between steps.
bool SfcScene::EnsureInitialStep()
{
    if (m_steps.isEmpty()) return false;
    for (SfcStepItem* s : m_steps)
        if (s != nullptr && s->isInitial()) return false;
    // Promote the visual first step (topmost, then leftmost): the list order is
    // insertion order, which is arbitrary in old / hand-edited files, and the
    // flag used to land on whatever step happened to be created first.
    SfcStepItem* pick = nullptr;
    for (SfcStepItem* s : m_steps) {
        if (s == nullptr) continue;
        if (pick == nullptr) {
            pick = s;
            continue;
        }
        const QPointF ps = s->pos();
        const QPointF pp = pick->pos();
        if (ps.y() < pp.y() - 0.5) pick = s;
        else if (qAbs(ps.y() - pp.y()) <= 0.5 && ps.x() < pp.x()) pick = s;
    }
    if (pick == nullptr) return false;
    pick->setInitial(true);
    emit chartChanged();   // real content change: undo snapshot + host dirty flag
    return true;
}

SfcChart SfcScene::Chart() const
{
    SfcChart c;
    c.actions = m_actions;
    c.flags = m_flags;
    c.calcActiveTransOnly = m_calcActiveTransOnly;
    for (SfcStepItem* s : m_steps) {
        SfcStep st;
        st.id = s->id().toStdString();
        st.name = s->stepName().toStdString();
        st.initial = s->isInitial();
        st.final = s->isFinal();
        st.x = s->pos().x();
        st.y = s->pos().y();
        st.actions = s->actions();
        st.timeout = s->timeout().trimmed().toStdString();
        st.timeoutFlag = s->timeoutFlag().trimmed().toStdString();
        st.minTime = s->minTime().trimmed().toStdString();
        st.entryAction = s->entryAction().trimmed().toStdString();
        st.exitAction = s->exitAction().trimmed().toStdString();
        st.comment = s->comment().trimmed().toStdString();
        st.subchart = s->subchart();   // 宏步子图（空 = 普通步）
        st.breakpoint = s->hasBreakpoint();
        st.breakpointOff = s->breakpointOff();
        c.steps.push_back(std::move(st));
    }
    for (SfcTransitionItem* t : m_transitions) {
        SfcTransition tr;
        tr.id = t->id().toStdString();
        for (const QString& f : t->fromIds()) tr.from.push_back(f.toStdString());
        for (const QString& tt : t->toIds()) tr.to.push_back(tt.toStdString());
        tr.condition = t->condition().toStdString();
        // ST (and empty) is the model default: omit it so an ST chart keeps its
        // exact JSON shape on a load/save round-trip. Only a non-ST language is
        // carried explicitly (this is what keeps IL conditions from being
        // silently downgraded to ST by a save).
        const QString lang = t->conditionLanguage();
        if (!lang.isEmpty() && lang.compare(QStringLiteral("ST"), Qt::CaseInsensitive) != 0)
            tr.language = lang.toStdString();
        tr.priority = t->priority();
        tr.jump = t->isJump();
        tr.breakpoint = t->hasBreakpoint();
        tr.breakpointOff = t->breakpointOff();
        tr.comment = t->comment().trimmed().toStdString();
        c.transitions.push_back(std::move(tr));
    }
    return c;
}

// ==================== Sub-graph copy / paste ====================
//
// (NextSeq is defined further down; paste needs it for id re-numbering.)
static long long NextSeq(const QList<SfcStepItem*>& steps,
                         const QList<SfcTransitionItem*>& trans, char prefix);

// The clip is "selected steps + every transition between them" (same rule as
// FBD's CollectSelection: carrying only the nodes would paste dangling bars).
// A transition whose endpoints are only half selected stays on the original
// canvas - it still describes an edge to a step that is not part of the copy.
bool SfcScene::CollectSelection(SfcChart* out, QPointF* minPos) const
{
    out->actions.clear();   // the action table lives on the root chart
    out->steps.clear();
    out->transitions.clear();

    QSet<QString> picked;
    double x0 = 0, y0 = 0;
    bool first = true;
    for (SfcStepItem* s : m_steps) {
        if (s == nullptr || !s->isSelected()) continue;
        picked.insert(s->id());
        SfcStep st;
        st.id = s->id().toStdString();
        st.name = s->stepName().toStdString();
        st.initial = s->isInitial();
        st.final = s->isFinal();
        st.x = s->pos().x();
        st.y = s->pos().y();
        st.actions = s->actions();
        st.timeout = s->timeout().trimmed().toStdString();
        st.timeoutFlag = s->timeoutFlag().trimmed().toStdString();
        st.minTime = s->minTime().trimmed().toStdString();
        st.entryAction = s->entryAction().trimmed().toStdString();
        st.exitAction = s->exitAction().trimmed().toStdString();
        st.comment = s->comment().trimmed().toStdString();
        st.subchart = s->subchart();
        st.breakpoint = s->hasBreakpoint();
        st.breakpointOff = s->breakpointOff();
        out->steps.push_back(std::move(st));
        if (first) {
            x0 = s->pos().x();
            y0 = s->pos().y();
            first = false;
        } else {
            x0 = qMin(x0, s->pos().x());
            y0 = qMin(y0, s->pos().y());
        }
    }
    if (picked.isEmpty()) return false;

    for (SfcTransitionItem* t : m_transitions) {
        if (t == nullptr) continue;
        bool allIn = true;
        for (const QString& f : t->fromIds())
            if (!picked.contains(f)) { allIn = false; break; }
        for (const QString& tt : t->toIds())
            if (allIn && !picked.contains(tt)) { allIn = false; break; }
        if (!allIn) continue;
        SfcTransition tr;
        tr.id = t->id().toStdString();
        for (const QString& f : t->fromIds()) tr.from.push_back(f.toStdString());
        for (const QString& tt : t->toIds()) tr.to.push_back(tt.toStdString());
        tr.condition = t->condition().toStdString();
        const QString lang = t->conditionLanguage();
        if (!lang.isEmpty() && lang.compare(QStringLiteral("ST"), Qt::CaseInsensitive) != 0)
            tr.language = lang.toStdString();
        tr.priority = t->priority();
        tr.jump = t->isJump();
        tr.breakpoint = t->hasBreakpoint();
        tr.breakpointOff = t->breakpointOff();
        tr.comment = t->comment().trimmed().toStdString();
        out->transitions.push_back(std::move(tr));
    }
    *minPos = QPointF(x0, y0);
    return true;
}

// Name policy for pasted copies: try the original first, and when it clashes
// (with a step already on the canvas or with a name this batch handed out,
// case-insensitive - the same test as the compiler's "step names unique per
// layer") fall back to <name>_1/_2/...
static QString UniqueStepName(const QSet<QString>& used, const QString& want)
{
    if (!used.contains(want.toLower())) return want;
    for (int i = 1;; ++i) {
        const QString cand = want + QLatin1Char('_') + QString::number(i);
        if (!used.contains(cand.toLower())) return cand;
    }
}

void SfcScene::PasteSubGraph(const SfcChart& sub, const QPointF& dropAt)
{
    if (m_locked) return;                 // online monitor mode: canvas is read-only
    if (sub.steps.empty()) return;

    // Existing names (case-insensitive) seed the collision set; every renamed
    // or fresh copy is inserted so two copies inside one clip never clash.
    QSet<QString> usedNames;
    bool hasInitial = false;
    for (SfcStepItem* s : m_steps) {
        if (s == nullptr) continue;
        usedNames.insert(s->stepName().toLower());
        if (s->isInitial()) hasInitial = true;
    }

    double x0 = 0, y0 = 0;
    bool first = true;
    for (const auto& s : sub.steps) {
        if (first) { x0 = s.x; y0 = s.y; first = false; }
        else { x0 = qMin(x0, s.x); y0 = qMin(y0, s.y); }
    }

    clearSelection();
    QHash<QString, QString> idMap;   // old id -> new id
    long long stepN = NextSeq(m_steps, m_transitions, 's');
    for (const auto& s : sub.steps) {
        SfcStep c = s;
        c.id = "s" + std::to_string(stepN++);
        c.name = UniqueStepName(usedNames, QString::fromStdString(s.name)).toStdString();
        usedNames.insert(QString::fromStdString(c.name).toLower());
        // Exactly one initial step is a compile-time rule: a copy must not bring
        // a second one (cut+paste still keeps it - the source is gone by then).
        if (hasInitial) c.initial = false;
        if (c.initial) hasInitial = true;
        c.x = s.x - x0 + dropAt.x();
        c.y = s.y - y0 + dropAt.y();
        // Sub-chart (macro step) rides along verbatim: its layers have their own
        // id/name namespace and its initial flags are validated per layer.
        idMap.insert(QString::fromStdString(s.id), QString::fromStdString(c.id));

        auto* it = new SfcStepItem(this, c);
        m_steps.append(it);
        m_stepById.insert(it->id(), it);
        addItem(it);
        it->setSelected(true);
    }
    long long transN = NextSeq(m_steps, m_transitions, 't');
    for (const auto& t : sub.transitions) {
        SfcTransition tr = t;
        tr.id = "t" + std::to_string(transN++);
        bool ok = true;
        for (auto& f : tr.from) {
            const QString nid = idMap.value(QString::fromStdString(f));
            if (nid.isEmpty()) { ok = false; break; }
            f = nid.toStdString();
        }
        for (auto& tt : tr.to) {
            const QString nid = idMap.value(QString::fromStdString(tt));
            if (nid.isEmpty()) { ok = false; break; }
            tt = nid.toStdString();
        }
        if (!ok) continue;   // endpoint not in the clip: drop the transition
        auto* ti = new SfcTransitionItem(this, tr, MidpointOf(tr));
        m_transitions.append(ti);
        addItem(ti);
        ti->setSelected(true);
    }
    updateLinks();
    emit chartChanged();   // undo snapshot + dirty flag
}

void SfcScene::addLink(const QString& transId)
{
    auto* path = new SfcLinkItem;
    path->setZValue(-1);
    path->setPen(QPen(LinkColor(), 1.6));
    path->setData(1, transId);
    addItem(path);
    m_links[transId].append(path);
}

// 配色/主题变更后重设连线 pen。此前 pen 创建时设置一次、主题切换后留旧色
//（updateLinks 只增删不改 pen），这里顺带把那个既有问题修掉。
void SfcScene::RetuneLinkPens()
{
    const QPen pen(LinkColor(), 1.6);
    for (const auto& it : m_links)
        for (SfcLinkItem* path : it)
            path->setPen(pen);
}

// 两点之间的**折线**：先竖到中段、横过去、再竖到底（x 相同就是一条竖线）。
// 原来是一根斜直线，多条并行分叉从同一根横杠出发时全叠在一起，看不出谁到谁。
static QPainterPath RoutePath(const QPointF& a, const QPointF& b)
{
    QPainterPath p;
    p.moveTo(a);
    if (qAbs(a.x() - b.x()) < 0.75) {
        p.lineTo(b);
        return p;
    }
    const qreal my = (a.y() + b.y()) / 2.0;
    p.lineTo(a.x(), my);
    p.lineTo(b.x(), my);
    p.lineTo(b);
    return p;
}

// 中段高度**固定**的折线：汇流排要求整组分支的横线段落在同一条 y（排本身），
// 不能各走各的中点，否则排和线对不上。x 相同退化为一条竖线。
static QPainterPath RouteThrough(const QPointF& a, const QPointF& b, qreal midY)
{
    QPainterPath p;
    p.moveTo(a);
    if (qAbs(a.x() - b.x()) < 0.75) {
        p.lineTo(b);
        return p;
    }
    p.lineTo(a.x(), midY);
    p.lineTo(b.x(), midY);
    p.lineTo(b);
    return p;
}

// 选择分支的汇流排离横杠的间距（单横线）；并行为 10（双横线，见 updateLinks）
constexpr qreal kSelBusGap = 12.0;
constexpr qreal kParBusGap = 10.0;

void SfcScene::scheduleUpdateLinks()
{
    if (m_updatingLinks || m_linksFlushScheduled) return;
    m_linksFlushScheduled = true;
    QTimer::singleShot(0, this, [this] {
        m_linksFlushScheduled = false;
        updateLinks();
    });
}

void SfcScene::setDraggingItem(bool dragging)
{
    m_draggingItem = dragging;
    if (!dragging && m_busesDirty) {
        m_busesDirty = false;
        rebuildBuses();
        updateSceneRect();
    }
}

void SfcScene::updateLinks()
{
    if (m_updatingLinks) return;   // 自动吸附 setPos 会回抛 geometryChanged
    m_updatingLinks = true;

    // ---- 选择分支分组：单源单目标（非 jump）转换按共同端点聚类，≥2 条成组。
    // 并行（多源/多目标）是转换自己的属性，不进选择组。汇流排高度（场景坐标）：
    // 分叉组压在组内**最靠上**横杠之上 12；汇合组垫在**最靠下**横杠之下 12。
    QMap<QString, QList<SfcTransitionItem*>> divGroups;
    QMap<QString, QList<SfcTransitionItem*>> convGroups;
    for (SfcTransitionItem* t : m_transitions) {
        if (t->isJump()) continue;
        if (t->fromIds().size() == 1 && t->toIds().size() == 1) {
            divGroups[t->fromIds().first()] << t;
            convGroups[t->toIds().first()] << t;
        }
    }
    QHash<SfcTransitionItem*, qreal> divMid, convMid;
    for (const auto& g : divGroups) {
        if (g.size() < 2) continue;
        qreal y = std::numeric_limits<qreal>::max();
        for (SfcTransitionItem* t : g)
            y = qMin(y, t->pos().y() - SfcTransH() / 2 - kSelBusGap);
        for (SfcTransitionItem* t : g) divMid.insert(t, y);
    }
    for (const auto& g : convGroups) {
        if (g.size() < 2) continue;
        qreal y = -std::numeric_limits<qreal>::max();
        for (SfcTransitionItem* t : g)
            y = qMax(y, t->pos().y() + SfcTransH() / 2 + kSelBusGap);
        for (SfcTransitionItem* t : g) convMid.insert(t, y);
    }

    // 连线按转换分组：每条转换 = froms.size() + tos.size() 条线
    //   （源步底边 -> 转换横杠上沿；横杠下沿 -> 目标步顶边）
    // jump 转换不生成 to 侧链接 —— 横杠下方的右向箭头就是跳转的视觉
    QSet<QString> alive;
    for (SfcTransitionItem* t : m_transitions) {
        alive.insert(t->id());
        // 自动跟随：位置 = 端点中点。用户手动拖过（follow=false）的保持手摆位置；
        // 正被拖着的（isDragging）跳过 —— 拖动中的它以鼠标为准，别拽回中点
        if (t->follows() && !t->isDragging()) {
            SfcTransition tmp;
            for (const QString& f : t->fromIds()) tmp.from.push_back(f.toStdString());
            for (const QString& q : t->toIds()) tmp.to.push_back(q.toStdString());
            const QPointF target = MidpointOf(tmp);
            if (target != QPointF() && t->pos() != target) t->setPos(target);
        }
        QList<SfcLinkItem*>& paths = m_links[t->id()];
        const int toCount = t->isJump() ? 0 : t->toIds().size();
        const int need = t->fromIds().size() + toCount;
        while (paths.size() < need)
            addLink(t->id());
        while (paths.size() > need) {
            SfcLinkItem* p = paths.takeLast();
            removeItem(p);
            delete p;
        }
        int idx = 0;
        const QPointF barTop = t->pos() + QPointF(0, -SfcTransH() / 2);
        const QPointF barBot = t->pos() + QPointF(0, SfcTransH() / 2);
        // 并行汇合/分叉排的高度是这条转换自己的；选择组高度取上面的分组表
        const qreal joinY = t->fromIds().size() > 1
            ? barTop.y() - kParBusGap : qQNaN();
        const qreal forkY = (!t->isJump() && t->toIds().size() > 1)
            ? barBot.y() + kParBusGap : qQNaN();
        for (const QString& fid : t->fromIds()) {
            QPainterPath path;
            SfcStepItem* from = stepById(fid);
            if (from != nullptr) {
                if (t->fromIds().size() > 1)
                    path = RouteThrough(from->BottomPoint(), barTop, joinY);
                else if (divMid.contains(t))
                    path = RouteThrough(from->BottomPoint(), barTop, divMid.value(t));
                else
                    path = RoutePath(from->BottomPoint(), barTop);
            }
            paths[idx++]->setPath(path);
        }
        if (!t->isJump()) {
            for (const QString& tid : t->toIds()) {
                QPainterPath path;
                SfcStepItem* to = stepById(tid);
                if (to != nullptr) {
                    if (t->toIds().size() > 1)
                        path = RouteThrough(barBot, to->TopPoint(), forkY);
                    else if (convMid.contains(t))
                        path = RouteThrough(barBot, to->TopPoint(), convMid.value(t));
                    else
                        path = RoutePath(barBot, to->TopPoint());
                }
                paths[idx++]->setPath(path);
            }
        }
    }
    // 清理孤儿连线（转换已被删除）
    for (auto it = m_links.begin(); it != m_links.end();) {
        if (!alive.contains(it.key())) {
            for (SfcLinkItem* p : it.value()) {
                removeItem(p);
                delete p;
            }
            it = m_links.erase(it);
        } else {
            ++it;
        }
    }
    m_updatingLinks = false;
    if (m_draggingItem) {
        // 拖动期跳过每帧删建汇流排与 itemsBoundingRect（N1），松手由 setDraggingItem(false)/chartChanged 一次收口
        m_busesDirty = true;
        return;
    }
    m_busesDirty = false;
    rebuildBuses();
    updateSceneRect();
}

// 全量重建汇流排（每次 updateLinks 末调用；图数量为几十级，先删后建最省心）：
//   并行汇合/分叉：转换多源/多目标，双横线贴横杠 10px，区间=各端点步中心 x；
//   选择分叉/汇合：≥2 条单源/单目标转换同组，单横线贴横杠 12px，
//                  区间含各横杠中心与共享步中心（排要盖住竖轨的横移段）。
void SfcScene::rebuildBuses()
{
    for (auto it = m_buses.begin(); it != m_buses.end(); ++it) {
        removeItem(it.value());
        delete it.value();
    }
    m_buses.clear();
    auto makeBus = [&](const QString& key, qreal x1, qreal x2, qreal y, bool parallel) {
        auto* b = new SfcBusItem(x1, x2, y, parallel);
        addItem(b);
        m_buses.insert(key, b);
    };
    // 并行：转换自带多端
    for (SfcTransitionItem* t : m_transitions) {
        if (t->fromIds().size() > 1) {
            qreal x1 = std::numeric_limits<qreal>::max();
            qreal x2 = -std::numeric_limits<qreal>::max();
            for (const QString& fid : t->fromIds()) {
                if (SfcStepItem* s = stepById(fid)) {
                    const qreal x = s->BottomPoint().x();
                    x1 = qMin(x1, x);
                    x2 = qMax(x2, x);
                }
            }
            if (x1 <= x2)
                makeBus(QStringLiteral("pj:") + t->id(), x1, x2,
                        t->pos().y() - SfcTransH() / 2 - kParBusGap, true);
        }
        if (!t->isJump() && t->toIds().size() > 1) {
            qreal x1 = std::numeric_limits<qreal>::max();
            qreal x2 = -std::numeric_limits<qreal>::max();
            for (const QString& tid : t->toIds()) {
                if (SfcStepItem* s = stepById(tid)) {
                    const qreal x = s->TopPoint().x();
                    x1 = qMin(x1, x);
                    x2 = qMax(x2, x);
                }
            }
            if (x1 <= x2)
                makeBus(QStringLiteral("pf:") + t->id(), x1, x2,
                        t->pos().y() + SfcTransH() / 2 + kParBusGap, true);
        }
    }
    // 选择：与 updateLinks 相同的分组规则（小幅重算，避免两边共享状态）
    QMap<QString, QList<SfcTransitionItem*>> divGroups, convGroups;
    for (SfcTransitionItem* t : m_transitions) {
        if (t->isJump()) continue;
        if (t->fromIds().size() == 1 && t->toIds().size() == 1) {
            divGroups[t->fromIds().first()] << t;
            convGroups[t->toIds().first()] << t;
        }
    }
    for (auto it = divGroups.begin(); it != divGroups.end(); ++it) {
        const auto& g = it.value();
        if (g.size() < 2) continue;
        qreal y = std::numeric_limits<qreal>::max();
        qreal x1 = std::numeric_limits<qreal>::max();
        qreal x2 = -std::numeric_limits<qreal>::max();
        if (SfcStepItem* src = stepById(it.key())) {
            x1 = qMin(x1, src->BottomPoint().x());
            x2 = qMax(x2, src->BottomPoint().x());
        }
        for (SfcTransitionItem* t : g) {
            y = qMin(y, t->pos().y() - SfcTransH() / 2 - kSelBusGap);
            x1 = qMin(x1, t->pos().x());
            x2 = qMax(x2, t->pos().x());
        }
        makeBus(QStringLiteral("sd:") + it.key(), x1, x2, y, false);
    }
    for (auto it = convGroups.begin(); it != convGroups.end(); ++it) {
        const auto& g = it.value();
        if (g.size() < 2) continue;
        qreal y = -std::numeric_limits<qreal>::max();
        qreal x1 = std::numeric_limits<qreal>::max();
        qreal x2 = -std::numeric_limits<qreal>::max();
        if (SfcStepItem* dst = stepById(it.key())) {
            x1 = qMin(x1, dst->TopPoint().x());
            x2 = qMax(x2, dst->TopPoint().x());
        }
        for (SfcTransitionItem* t : g) {
            y = qMax(y, t->pos().y() + SfcTransH() / 2 + kSelBusGap);
            x1 = qMin(x1, t->pos().x());
            x2 = qMax(x2, t->pos().x());
        }
        makeBus(QStringLiteral("sc:") + it.key(), x1, x2, y, false);
    }
}

// 场景矩形跟着内容走：固定 4000×4000 的老矩形把"画布"限死在中间，新画的步
// 一旦挪出这个框就再也拖不回来（视口不再滚，鼠标也点不到它）
void SfcScene::updateSceneRect()
{
    if (items().isEmpty()) return;
    const QRectF want = itemsBoundingRect().adjusted(-320, -320, 320, 320);
    const QRectF cur = sceneRect();
    if (qAbs(cur.left() - want.left()) < 1.0 && qAbs(cur.top() - want.top()) < 1.0 &&
        qAbs(cur.right() - want.right()) < 1.0 &&
        qAbs(cur.bottom() - want.bottom()) < 1.0)
        return;
    setSceneRect(want);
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

void SfcScene::SetLocked(bool on)
{
    if (m_locked == on) return;
    m_locked = on;
    // 只动步/转换的拖动标志（连线图元本来就没有 ItemIsMovable，遍历 items() 会把
    // 它们"解锁成可拖"）。选中与激活步点亮不受影响。
    for (SfcStepItem* s : m_steps)
        if (s != nullptr) s->setFlag(QGraphicsItem::ItemIsMovable, !on);
    for (SfcTransitionItem* t : m_transitions)
        if (t != nullptr) t->setFlag(QGraphicsItem::ItemIsMovable, !on);
    update();
}

SfcStepItem* SfcScene::AddStepBelow(SfcStepItem* above)
{
    if (m_locked) return nullptr;   // 在线监视/调试态：改图命令一律不走
    SfcStep s;
    const long long n = NextSeq(m_steps, m_transitions, 's');
    s.id = "s" + std::to_string(n);
    s.name = "Step" + std::to_string(n);
    if (above != nullptr) {
        s.x = above->pos().x();
        // 用 ItemHeight 而不是 boundingRect().height()：后者含选中外扩边距，
        // 每加一步间距就多 12px，越排越开（样例工程按 70 同口径摆位）
        s.y = above->pos().y() + above->ItemHeight() + 70;
    } else if (!views().isEmpty()) {
        const QPointF center = views().first()->mapToScene(
            views().first()->viewport()->rect().center());
        s.x = center.x() - SfcStepW() / 2;
        s.y = center.y();
    }
    if (m_steps.isEmpty())  // 首个步默认初始步
        s.initial = true;

    auto* it = new SfcStepItem(this, s);
    m_steps.append(it);
    m_stepById.insert(it->id(), it);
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
    return it;
}

//-----------------------------------------------------------------------------
// Insert "transition + step" ABOVE the given step: split the existing incoming edge in two
// (source step -> new step -> this step). Vertical space is freed by shifting "this step and
// everything below" down one row -- transitions re-snap afterwards via updateLinks; user-placed
// transitions (follows()==false) keep their position, an insert must not override deliberate
// placement. Only valid when the step has exactly one incoming edge from a single source:
// multiple incoming edges are a merge, and inserting above one merge leg would silently rewrite
// the merge's meaning -- don't guess for the user.
//-----------------------------------------------------------------------------
bool SfcScene::MakeInitialStep(SfcStepItem* step)
{
    if (m_locked || step == nullptr || step->isInitial()) return false;
    for (SfcStepItem* s : m_steps)
        if (s != step) s->setInitial(false);
    step->setFinal(false);
    step->setInitial(true);
    emit chartChanged();
    return true;
}

bool SfcScene::ToggleFinalStep(SfcStepItem* step)
{
    if (m_locked || step == nullptr || step->isInitial()) return false;
    step->setFinal(!step->isFinal());
    emit chartChanged();
    return true;
}

bool SfcScene::EditStepEdgeAction(SfcStepItem* step, bool isExit)
{
    if (m_locked || step == nullptr) return false;
    QStringList items;
    items << QString();
    for (const auto& a : m_actions) items << QString::fromStdString(a.name);
    const QString cur = isExit ? step->exitAction() : step->entryAction();
    int curIdx = items.indexOf(cur);
    if (curIdx < 0 && !cur.isEmpty()) {
        items << cur;
        curIdx = items.size() - 1;
    }
    bool ok = false;
    const QString picked = QInputDialog::getItem(
        DialogParent(this),
        isExit ? tr("设置出口动作 (X) — %1").arg(step->stepName())
               : tr("设置入口动作 (E) — %1").arg(step->stepName()),
        tr("选择已有动作或输入新动作名（留空清除）："),
        items, std::max(0, curIdx), true, &ok).trimmed();
    if (!ok) return false;
    if (picked == cur) return false;
    if (!picked.isEmpty()) {
        bool exists = false;
        for (const auto& a : m_actions) {
            if (QString::fromStdString(a.name).compare(picked, Qt::CaseInsensitive) == 0) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            SfcAction na;
            na.name = picked.toStdString();
            na.language = "ST";
            m_actions.push_back(std::move(na));
        }
    }
    step->setEdgeActions(isExit ? step->entryAction() : picked,
                         isExit ? picked : step->exitAction());
    emit chartChanged();
    return true;
}

bool SfcScene::AddActionAssocQuick(SfcStepItem* step)
{
    if (m_locked || step == nullptr) return false;
    QDialog dlg(DialogParent(this));
    dlg.setWindowTitle(tr("关联动作 — %1").arg(step->stepName()));
    auto* form = new QFormLayout(&dlg);
    auto* qualBox = new QComboBox(&dlg);
    for (const auto& q : ladderapp::SfcSupportedQualifiers())
        qualBox->addItem(QString::fromStdString(q));
    auto* actBox = new QComboBox(&dlg);
    actBox->setEditable(true);
    for (const auto& a : m_actions) actBox->addItem(QString::fromStdString(a.name));
    auto* timeEdit = new QLineEdit(&dlg);
    timeEdit->setPlaceholderText(tr("如 T#500ms（仅定时限定符 L/D/SD/DS/SL）"));
    auto syncTime = [qualBox, timeEdit] {
        const bool timed = ladderapp::SfcIsTimedQualifier(qualBox->currentText().toStdString());
        timeEdit->setEnabled(timed);
    };
    QObject::connect(qualBox, &QComboBox::currentTextChanged, &dlg, [syncTime](const QString&) { syncTime(); });
    syncTime();

    form->addRow(tr("限定符："), qualBox);
    form->addRow(tr("动作名："), actBox);
    form->addRow(tr("时间："), timeEdit);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(bb);
    if (MDialog::Exec(&dlg) != QDialog::Accepted) return false;

    const QString actName = actBox->currentText().trimmed();
    if (actName.isEmpty()) return false;
    bool exists = false;
    for (const auto& a : m_actions) {
        if (QString::fromStdString(a.name).compare(actName, Qt::CaseInsensitive) == 0) {
            exists = true;
            break;
        }
    }
    if (!exists) {
        SfcAction na;
        na.name = actName.toStdString();
        na.language = "ST";
        m_actions.push_back(std::move(na));
    }
    SfcActionAssoc assoc;
    assoc.action = actName.toStdString();
    assoc.qualifier = qualBox->currentText().toStdString();
    if (ladderapp::SfcIsTimedQualifier(assoc.qualifier))
        assoc.time = timeEdit->text().trimmed().toStdString();
    auto list = step->actions();
    list.push_back(std::move(assoc));
    step->setActions(list);
    updateLinks();
    emit chartChanged();
    return true;
}

bool SfcScene::EditStepSubchart(SfcStepItem* step)
{
    if (m_locked || step == nullptr) return false;
    QDialog subDlg(DialogParent(this));
    subDlg.setWindowTitle(tr("编辑子图（宏步 %1）").arg(step->stepName()));
    subDlg.resize(960, 640);
    auto* sl = new QVBoxLayout(&subDlg);
    sl->setContentsMargins(0, 0, 0, 0);
    auto* subEd = new SfcEditor(&subDlg, true);
    sl->addWidget(subEd, 1);
    {
        QStringList anc = m_ancestorSteps;
        for (SfcStepItem* s : m_steps) anc << s->stepName();
        subEd->SetAncestorStepNames(anc);
    }
    auto* sbb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &subDlg);
    sl->addWidget(sbb);
    QObject::connect(sbb, &QDialogButtonBox::accepted, &subDlg, &QDialog::accept);
    QObject::connect(sbb, &QDialogButtonBox::rejected, &subDlg, &QDialog::reject);

    ladderapp::SfcChart seed = step->subchart();
    if (seed.steps.empty()) {
        SfcStep initSt;
        initSt.id = "s0";
        initSt.name = "Step0";
        initSt.initial = true;
        initSt.x = 180;
        initSt.y = 60;
        seed.steps.push_back(std::move(initSt));
    }
    seed.actions = m_actions;
    subEd->LoadFrom(seed);
    subEd->SetBodyScanner(m_bodyScan);
    subEd->SetNameGate(m_nameGate);
    {
        QStringList ul;
        for (const auto& n : m_undeclared) ul << n;
        subEd->SetUndeclaredNames(ul);
    }
    if (MDialog::Exec(&subDlg) != QDialog::Accepted) return false;
    ladderapp::SfcChart got = subEd->Chart();
    for (const auto& a : got.actions) {
        bool defined = false;
        for (const auto& r : m_actions) {
            if (QString::fromStdString(r.name).compare(QString::fromStdString(a.name),
                                                       Qt::CaseInsensitive) == 0) {
                defined = true;
                break;
            }
        }
        if (!defined) m_actions.push_back(a);
    }
    got.actions.clear();
    step->setSubchart(got);
    updateLinks();
    emit chartChanged();
    return true;
}

bool SfcScene::InsertMacroBelow(SfcStepItem* above)
{
    if (m_locked) return false;
    // 先在草稿子图上弹窗编辑：用户取消时画布无任何副作用
    ladderapp::SfcChart seed;
    SfcStep initSt;
    initSt.id = "s0";
    initSt.name = "Step0";
    initSt.initial = true;
    initSt.x = 180;
    initSt.y = 60;
    seed.steps.push_back(std::move(initSt));
    seed.actions = m_actions;

    QDialog subDlg(views().isEmpty() ? nullptr : views().first());
    subDlg.setWindowTitle(tr("新建宏步子图"));
    subDlg.resize(860, 560);
    auto* lay = new QVBoxLayout(&subDlg);
    auto* subEd = new SfcEditor(&subDlg);
    subEd->LoadFrom(seed);
    subEd->SetBodyScanner(m_bodyScan);
    subEd->SetNameGate(m_nameGate);
    {
        QStringList ul;
        for (const auto& n : m_undeclared) ul << n;
        subEd->SetUndeclaredNames(ul);
    }
    lay->addWidget(subEd, 1);
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &subDlg);
    connect(btns, &QDialogButtonBox::accepted, &subDlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &subDlg, &QDialog::reject);
    lay->addWidget(btns);
    if (MDialog::Exec(&subDlg) != QDialog::Accepted) return false;

    SfcStepItem* ns = AddStepBelow(above);
    if (ns == nullptr) return false;
    ladderapp::SfcChart got = subEd->Chart();
    for (const auto& a : got.actions) {
        bool defined = false;
        for (const auto& r : m_actions) {
            if (QString::fromStdString(r.name).compare(QString::fromStdString(a.name),
                                                       Qt::CaseInsensitive) == 0) {
                defined = true;
                break;
            }
        }
        if (!defined) m_actions.push_back(a);
    }
    got.actions.clear();
    ns->setSubchart(got);
    updateLinks();
    emit chartChanged();
    return true;
}

//-----------------------------------------------------------------------------
// 跳转（对侧 [CE]InsertJumpCommand / InsertJumpAfterCommand）。我方跳转不是一种
// 新图元，而是"恰好一个目标的转换 + jump 标记"：画布把到目标那侧的连线换成右向
// 箭头 + 目标步名，编译语义仍是一条转换。目标从弹出来的步名清单里挑 —— 对侧那一
// 格是完成列表，候选只有步与并行分支（[O]SFCLabelItemCollector.cs:19-46 不给转换/
// 动作/跳转名），我方按同口径只列步。
// "跳转只能在分支末端"不在这里拦：对侧也是报在编译期（[CO]SFCErrorCollector.cs:
// 228-237 Error.JumpOnlyAtEndOfBranch），画得出来、编不过，与 CFC 的 REF= 同一口径。
//-----------------------------------------------------------------------------
bool SfcScene::InsertJumpTo(SfcStepItem* from, SfcStepItem* target, QString* why)
{
    if (m_locked) {
        if (why) *why = tr("在线/调试态图是只读的");
        return false;
    }
    if (from == nullptr || target == nullptr) {
        if (why) *why = tr("跳转要有起点与目标两个步");
        return false;
    }
    if (from == target) {
        if (why) *why = tr("跳转不能跳回自己那一步");
        return false;
    }
    SfcTransition t;
    const long long tn = NextSeq(m_steps, m_transitions, 't');
    t.id = "t" + std::to_string(tn);
    t.from = { from->id().toStdString() };
    t.to = { target->id().toStdString() };
    // 跳转是无条件的：走到这里就跳。要"满足条件才跳"就该在它前面那条转换上写条件
    t.condition = "TRUE";
    t.jump = true;
    auto* ti = new SfcTransitionItem(
        this, t, (from->BottomPoint() + target->TopPoint()) / 2);
    m_transitions.append(ti);
    addItem(ti);
    ti->setSelected(true);
    updateLinks();
    emit chartChanged();
    return true;
}

bool SfcScene::InsertJumpStep(SfcStepItem* from, QString* why)
{
    if (m_locked) {
        if (why) *why = tr("在线/调试态图是只读的");
        return false;
    }
    if (from == nullptr) {
        if (why) *why = tr("要先选中一个步，跳转才有起点");
        return false;
    }
    QPointer<SfcStepItem> fromGuard(from);
    QMenu menu;
    QMap<QAction*, QPointer<SfcStepItem>> byAction;
    for (SfcStepItem* s : m_steps) {
        if (s == nullptr || s == from) continue;
        byAction.insert(menu.addAction(s->stepName()), QPointer<SfcStepItem>(s));
    }
    if (byAction.isEmpty()) {
        if (why) *why = tr("图里没有可以当跳转目标的第二个步（跳转不能跳回自己）");
        return false;
    }
    QAction* picked = menu.exec(QCursor::pos());
    if (picked == nullptr) return false;   // 用户取消：不给原因，也别报"失败"
    QPointer<SfcStepItem> targetGuard = byAction.value(picked);
    if (!fromGuard || !targetGuard) return false;
    return InsertJumpTo(fromGuard.data(), targetGuard.data(), why);
}

bool SfcScene::InsertJumpFrom(SfcTransitionItem* anchor, bool before, QString* why)
{
    if (anchor == nullptr) {
        if (why) *why = tr("要先选中一条转换");
        return false;
    }
    // 对侧的守卫（[CE]SFCEditor.cs:2066-2098）：菜单里"在后"要求焦点是转换或非并行
    // 分支，"在前"要求前一个 sibling 是其中之一。我方只有转换这一种锚点，多端的
    // 那条接的是并行排，起跳点说不清 —— 回绝并说清。
    if (anchor->fromIds().size() != 1 || anchor->toIds().size() != 1) {
        if (why) *why = tr("这条转换接的是并行排（多端），跳转要从单源单汇的那条边上起跳");
        return false;
    }
    return InsertJumpStep(stepById(before ? anchor->fromIds().first()
                                          : anchor->toIds().first()), why);
}

//-----------------------------------------------------------------------------
// 单插一根转换（对侧 [CE]InsertTransCommand / InsertTransAfterCommand）。对侧那条
// 命令**不挑焦点类型**（[CE]SFCEditor.cs:1793-1800 的启用判据与"插步"同一条），插
// 进来就是一根还没接线的横杠，端点由用户之后去接。我方模型里转换必须有源步才有
// 地方摆，所以：
//   * 在后 ⇒ 源步 = 焦点步，目标先空着；
//   * 在前 ⇒ 源步 = 焦点步的那唯一一条入边的源步（多条入边=汇合，说不清要插在哪
//     条前面 ⇒ 回绝）。
// 空目标在编译期会被"转换缺少源步或目标步"点名，这正是"能插但编不过"的如实形态。
//-----------------------------------------------------------------------------
bool SfcScene::InsertBareTransition(SfcStepItem* anchor, bool after, QString* why,
                                    QString* note)
{
    if (m_locked) {
        if (why) *why = tr("在线/调试态图是只读的");
        return false;
    }
    if (anchor == nullptr) {
        if (why) *why = tr("要先选中一个步");
        return false;
    }
    SfcStepItem* src = anchor;
    if (!after) {
        QList<SfcTransitionItem*> ins;
        for (SfcTransitionItem* t : m_transitions) {
            if (t == nullptr || t->isJump()) continue;
            if (t->toIds().contains(anchor->id())) ins.push_back(t);
        }
        if (ins.isEmpty()) {
            if (why) *why = tr("这一步还没有入边，插不出「在它前面」的转换；"
                               "改用「在它后面」。");
            return false;
        }
        if (ins.size() != 1) {
            if (why) *why = tr("这一步有 %1 条入边（汇合），要插在哪一条前面说不清"
                               "；先选中那一条转换再插。").arg(ins.size());
            return false;
        }
        if (ins.first()->fromIds().size() != 1) {
            if (why) *why = tr("那条入边接的是并行排（多源），先把它拆成选择分支再插");
            return false;
        }
        src = stepById(ins.first()->fromIds().first());
        if (src == nullptr) {
            if (why) *why = tr("那条入边的源步找不到了");
            return false;
        }
    }

    SfcTransition t;
    const long long tn = NextSeq(m_steps, m_transitions, 't');
    t.id = "t" + std::to_string(tn);
    t.from = { src->id().toStdString() };
    t.to = {};                       // 还没接线：目标由用户去接（编译期会点名）
    t.condition = "TRUE";
    auto* ti = new SfcTransitionItem(
        this, t, src->BottomPoint() + QPointF(0, SfcStepH() + 20));
    m_transitions.append(ti);
    addItem(ti);
    ti->setSelected(true);
    updateLinks();
    emit chartChanged();
    // 这根横杠还没接上目标步 —— 说清下一步做什么，别留一根"看着像画坏了"的杠
    if (note)
        *note = tr("已插一根还没接线的转换（源步 = %1）：双击它给它接上目标步")
                    .arg(src->stepName());
    return true;
}

//-----------------------------------------------------------------------------
// 插一对"转换 + 步"（对侧 [CE]InsertTransStepCommand 的守卫表，SFCEditor.cs:
// 1803-1910）：焦点是宏步/步/跳转/并行分叉 ⇒ 先转换后步；焦点是普通转换或非并行
// 分支 ⇒ 先步后转换；其余直接回绝。我方那两条腿就是现成的 AddStepBelow（源步下方
// 长"转换 + 步"）与 AddStepAbove（把自己这条边拆成"步 + 转换"），守卫与空间腾挪
// 都归它们管，这里只做分派 —— 不在两处各写一遍摆位。
//-----------------------------------------------------------------------------
bool SfcScene::InsertTransStepPair(QGraphicsItem* anchor, bool after, QString* why)
{
    if (m_locked) {
        if (why) *why = tr("在线/调试态图是只读的");
        return false;
    }
    auto* step = dynamic_cast<SfcStepItem*>(anchor);
    auto* trans = dynamic_cast<SfcTransitionItem*>(anchor);
    if (step == nullptr && trans == nullptr) {
        if (why) *why = tr("要先选中一个步或一条转换，才知道这一对往哪儿插");
        return false;
    }
    if (step != nullptr) {
        // 先转换后步：落在这一步的下方（"在后"），或上方那一步的下方（"在前"）
        SfcStepItem* src = step;
        if (after) {
            if (AddStepBelow(src) == nullptr) {
                if (why) *why = tr("没能插入「转换 + 步」（这一步摆不下）");
                return false;
            }
            return true;
        }
        // "在前"：拆掉这一步唯一的入边 —— 与"在上方插入步"是同一条路
        if (AddStepAbove(src) == nullptr) {
            if (why) *why = tr("这一步不是单源单入边的下游（多条入边=汇合，或还没有入边）；"
                               "改用「在下方插入步」。");
            return false;
        }
        return true;
    }
    // 焦点是转换 ⇒ 先步后转换：在这条转换的目标步上方插一步，等于
    // "源步 → 转换 → 新步 → 新转换 → 原目标步"
    if (trans->isJump()) {
        if (why) *why = tr("这是一条跳转，它后面不再接线；要插「步 + 转换」请选中跳转"
                           "起点那一步。");
        return false;
    }
    if (trans->toIds().size() != 1) {
        if (why) *why = tr("这条转换分叉到多个步（并行排），没有唯一的下游；"
                           "要插一对请选中那一个步。");
        return false;
    }
    SfcStepItem* tgt = stepById(trans->toIds().first());
    if (tgt == nullptr) {
        if (why) *why = tr("这条转换的目标步找不到了");
        return false;
    }
    if (AddStepAbove(tgt) == nullptr) {
        if (why) *why = tr("没能插入「步 + 转换」（这一步不是单源单入边的下游）");
        return false;
    }
    return true;
}

//-----------------------------------------------------------------------------
// 一键切选择 ↔ 并行（对侧 [CE]ToggleAlternativeCommand / ToggleSimultaneousCommand
// 翻的是 SFCBranch 的一个 Parallel 标志；我方没有分支元素，两侧图形不同形，见头文件）
//-----------------------------------------------------------------------------
bool SfcScene::ToggleBranchParallel(QGraphicsItem* anchor, bool toParallel, QString* why)
{
    if (m_locked) {
        if (why) *why = tr("在线/调试态图是只读的");
        return false;
    }
    auto* trans = dynamic_cast<SfcTransitionItem*>(anchor);
    if (trans == nullptr) {
        if (why) *why = tr("要选中分叉或汇合的那条转换来切（选中步没得切）");
        return false;
    }
    if (trans->isJump()) {
        if (why) *why = tr("跳转只有一条腿，不分叉也不汇合");
        return false;
    }
    const QStringList froms = trans->fromIds();
    const QStringList tos = trans->toIds();

    // 一组 (源, 汇) 端点对：拆腿时用，并腿时也用
    QList<QPair<QString, QString>> ends;
    QList<SfcTransitionItem*> takeOut;   // 拆完要摘掉的横杠

    if (!toParallel) {
        // ---- 并行 → 选择：多端那一条拆成 N 条单源单汇，条件逐条沿用同一份 ----
        if (froms.size() == 1 && tos.size() > 1) {
            for (const QString& t : tos) ends.append(qMakePair(froms.first(), t));
        } else if (froms.size() > 1 && tos.size() == 1) {
            for (const QString& f : froms) ends.append(qMakePair(f, tos.first()));
        } else {
            if (why) *why = tr("这条转换本来就是单源单汇（选择分支的一条腿），没什么可拆");
            return false;
        }
        takeOut.append(trans);
    } else {
        // ---- 选择 → 并行：把同侧那一组腿并成一条多端横杠 ----
        if (froms.size() != 1 || tos.size() != 1) {
            if (why) *why = tr("这条转换已经接在多端排上（本来就是并行）；"
                               "要改成选择分支就点「转为选择分支」。");
            return false;
        }
        QList<SfcTransitionItem*> div;   // 与焦点同源、但不同目标的那些腿
        QList<SfcTransitionItem*> conv;  // 与焦点同目标、但不同源的那些腿
        for (SfcTransitionItem* t : m_transitions) {
            if (t == nullptr || t == trans || t->isJump()) continue;
            if (t->fromIds().size() != 1 || t->toIds().size() != 1) continue;
            const QString f = t->fromIds().first();
            const QString g = t->toIds().first();
            if (f == froms.first() && g != tos.first()) div.append(t);
            if (g == tos.first() && f != froms.first()) conv.append(t);
        }
        // 分支的腿数 = 焦点自己 + 同侧其它腿，所以"至少两条"是 size()>=1，不是 >=2
        //（写成 >=2 会把一个正常的双腿分支判成"不成分支"）
        QList<SfcTransitionItem*> mates;
        if (!div.isEmpty()) mates = div;
        else if (!conv.isEmpty()) mates = conv;
        if (mates.isEmpty()) {
            if (why) *why = tr("这一步只有这一条出路，不成分支 —— "
                               "先「插入分支」添一条腿再切");
            return false;
        }
        // 收腿一律按**图形序**（m_transitions 的次序），不按"焦点先、其余后"随手拼：
        // 并起来的条件串是 A AND B 还是 B AND A，用户看到的就是这个次序，而图形序
        // 是他画图的次序 —— 与编译器对同源转换的排序口径也一致
        for (SfcTransitionItem* t : m_transitions)
            if (t == trans || mates.contains(t)) takeOut.append(t);
        for (SfcTransitionItem* t : takeOut)
            ends.append(qMakePair(t->fromIds().first(), t->toIds().first()));
    }
    if (ends.isEmpty()) {
        if (why) *why = tr("凑不出端点对（这条转换的端点已经不在图上了）");
        return false;
    }

    // 并起来的横杠只有一条：端点取上面算好的并集，条件按"全部满足才同时走"串
    QStringList inFroms, inTos;
    QStringList conds;
    int prio = 0;
    QString lang;
    for (const auto& e : ends) {
        if (!inFroms.contains(e.first)) inFroms << e.first;
        if (!inTos.contains(e.second)) inTos << e.second;
    }
    if (toParallel) {
        // 空条件与 TRUE 都是"无条件"，并进 AND 里只会给一行看不懂的 "TRUE AND TRUE"
        QStringList uniq;
        const auto note = [&](const QString& c) {
            const QString t = c.trimmed();
            if (t.isEmpty() || t.compare(QLatin1String("TRUE"), Qt::CaseInsensitive) == 0)
                return;
            if (!uniq.contains(t, Qt::CaseInsensitive)) uniq << t;
        };
        for (SfcTransitionItem* t : takeOut) note(t->condition());
        conds = uniq;
        prio = trans->priority();
        lang = trans->conditionLanguage();
    }

    auto mkTrans = [&](const QString& f, const QString& g, const QString& cond) {
        SfcTransition nt;
        nt.id = "t" + std::to_string(NextSeq(m_steps, m_transitions, 't'));
        nt.from = { f.toStdString() };
        nt.to = { g.toStdString() };
        nt.condition = cond.toStdString();
        nt.language = lang.toStdString();
        nt.priority = prio;
        SfcStepItem* src = stepById(f);
        SfcStepItem* dst = stepById(g);
        const QPointF at = (src != nullptr && dst != nullptr)
                               ? (src->BottomPoint() + dst->TopPoint()) / 2
                               : trans->pos();
        auto* ti = new SfcTransitionItem(this, nt, at);
        m_transitions.append(ti);
        addItem(ti);
        return ti;
    };

    QList<SfcTransitionItem*> created;
    if (toParallel) {
        const QString cond = conds.isEmpty() ? QStringLiteral("TRUE")
                                             : conds.join(QStringLiteral(" AND "));
        // 并行在**我方模型里就是一根多端横杠**（一个 SfcTransition 带多个源/多个汇），
        // 不是"每条腿一根单端杠" —— 后者正是选择分支的shape，那样并过去等于没并。
        SfcTransition nt;
        nt.id = "t" + std::to_string(NextSeq(m_steps, m_transitions, 't'));
        nt.from.reserve((int)inFroms.size());
        for (const QString& f : inFroms) nt.from.push_back(f.toStdString());
        nt.to.reserve((int)inTos.size());
        for (const QString& g : inTos) nt.to.push_back(g.toStdString());
        nt.condition = cond.toStdString();
        nt.language = lang.toStdString();
        nt.priority = prio;
        auto* ti = new SfcTransitionItem(this, nt, trans->pos());
        m_transitions.append(ti);
        addItem(ti);
        created.append(ti);
    } else {
        const QString cond = trans->condition();
        lang = trans->conditionLanguage();
        prio = trans->priority();
        for (const auto& e : ends) created.append(mkTrans(e.first, e.second, cond));
    }
    if (created.isEmpty()) {
        if (why) *why = tr("没造出新横杠（端点的步都不在图上了）");
        return false;
    }

    // 最后摘旧腿：先造后摘，中途失败还能整条撤销
    for (SfcTransitionItem* t : takeOut) {
        for (QGraphicsPathItem* p : m_links.value(t->id())) {
            removeItem(p);
            delete p;
        }
        m_links.remove(t->id());
        removeItem(t);
        m_transitions.removeOne(t);
        delete t;
    }
    for (SfcTransitionItem* t : created) t->setSelected(true);
    updateLinks();
    emit chartChanged();
    return true;
}

SfcStepItem* SfcScene::AddStepAbove(SfcStepItem* below)
{
    if (m_locked || below == nullptr) return nullptr;
    QList<SfcTransitionItem*> ins;
    for (SfcTransitionItem* t : m_transitions) {
        if (t->isJump()) continue;
        if (t->toIds().contains(below->id())) ins.push_back(t);
    }
    if (ins.size() != 1 || ins.first()->fromIds().size() != 1) return nullptr;
    SfcTransitionItem* tin = ins.first();
    SfcStepItem* src = stepById(tin->fromIds().first());
    if (src == nullptr) return nullptr;

    const qreal dy = below->ItemHeight() + 70;   // same row pitch as AddStepBelow
    for (SfcStepItem* s : m_steps) {
        if (s == nullptr || s->pos().y() < below->pos().y() - 1.0) continue;
        s->setPos(s->pos().x(), s->pos().y() + dy);
    }

    SfcStep ns;
    const long long n = NextSeq(m_steps, m_transitions, 's');
    ns.id = "s" + std::to_string(n);
    ns.name = "Step" + std::to_string(n);
    ns.x = below->pos().x();
    ns.y = below->pos().y() - dy;               // lands in the row just freed
    auto* it = new SfcStepItem(this, ns);
    m_steps.append(it);
    m_stepById.insert(it->id(), it);
    addItem(it);
    it->setSelected(true);

    // the original incoming edge now points at the new step; a transition is added between the new step and below
    tin->SetEndpoints(tin->fromIds(), QStringList{it->id()});
    SfcTransition nt;
    const long long tn = NextSeq(m_steps, m_transitions, 't');
    nt.id = "t" + std::to_string(tn);
    nt.from = {it->id().toStdString()};
    nt.to = {below->id().toStdString()};
    nt.condition = "FALSE";
    auto* ti = new SfcTransitionItem(
        this, nt, (it->BottomPoint() + below->TopPoint()) / 2);
    m_transitions.append(ti);
    addItem(ti);

    updateLinks();
    emit chartChanged();
    return it;
}

//-----------------------------------------------------------------------------
// One new leg of a choice branch: same source step as anchor, another "transition + step", with
// the new step level with the anchor's target and offset one column sideways. The bus lines need
// no manual drawing -- rebuildBuses groups "multiple single-target transitions out of one source
// step" and one updateLinks run produces the choice fork and merge bars (same result as CODESYS'
// Insert Branch Left/Right: it too just places the leg left or right). Only applies to plain
// transitions with one source and one sink: adding legs to a multi-end transition on a parallel
// bar would change the fork kind -- not guessed here.
//-----------------------------------------------------------------------------
bool SfcScene::AddBranchLeg(SfcTransitionItem* anchor, bool toRight)
{
    if (m_locked || anchor == nullptr) return false;
    if (anchor->isJump()) return false;
    if (anchor->fromIds().size() != 1 || anchor->toIds().size() != 1) return false;
    SfcStepItem* src = stepById(anchor->fromIds().first());
    SfcStepItem* tgt = stepById(anchor->toIds().first());
    if (src == nullptr || tgt == nullptr) return false;

    SfcStep ns;
    const long long n = NextSeq(m_steps, m_transitions, 's');
    ns.id = "s" + std::to_string(n);
    ns.name = "Step" + std::to_string(n);
    // one column = step width + 60px gap (same scale as choice-branch placement); the new step is level with anchor's target
    ns.x = tgt->pos().x() + (toRight ? 1.0 : -1.0) * (SfcStepW() + 60.0);
    ns.y = tgt->pos().y();
    auto* it = new SfcStepItem(this, ns);
    m_steps.append(it);
    m_stepById.insert(it->id(), it);
    addItem(it);
    it->setSelected(true);

    SfcTransition nt;
    const long long tn = NextSeq(m_steps, m_transitions, 't');
    nt.id = "t" + std::to_string(tn);
    nt.from = {src->id().toStdString()};
    nt.to = {it->id().toStdString()};
    nt.condition = "FALSE";
    auto* ti = new SfcTransitionItem(
        this, nt, (src->BottomPoint() + it->TopPoint()) / 2);
    m_transitions.append(ti);
    addItem(ti);

    updateLinks();
    emit chartChanged();
    return true;
}

// Toolbox drags "step" into the canvas (CODESYS' AbstractSFCToolBoxItem + AcceptDropAt):
//   1) the drop point lies on a transition -- splice the step into that chain (source step ->
//      new step -> original target), i.e. "insert step above" on the transition's target. If the
//      target is not unique (merge), do not fake a hit -- that would quietly turn the merge into
//      "one leg grew a step".
//   2) the drop point lies on a step -- insert below that step (same feel as the toolbar's
//      "insert rung").
//   3) blank space -- start an isolated step at the point; isolated steps are named by the
//      compiler, not silently waved through.
// macro=true opens the step's property dialog right after insertion: a macro step without a
// sub-diagram is half done; let the user draw it on the spot instead of leaving a block that
// "looks like a macro step but won't compile".
// ---- 拖放命中：CanDrop* 与 Drop* 的唯一几何来源（§69.5）----
// 命中永远取"最近的一枚"，不取第一个迭代到的：转换的 boundingRect 把右侧条件注解也
// 算进去（几百像素宽），密集页上会盖到邻居的横杠；先命中者会把步插错分支。
SfcTransitionItem* SfcScene::HitTransitionAt(const QPointF& at) const
{
    SfcTransitionItem* hit = nullptr;
    qreal best = 1e18;
    for (SfcTransitionItem* t : m_transitions) {
        if (t == nullptr) continue;
        if (!t->sceneBoundingRect().adjusted(-24, -24, 24, 24).contains(at)) continue;
        const qreal d = QLineF(at, t->pos()).length();
        if (d < best) { best = d; hit = t; }
    }
    return hit;
}

SfcStepItem* SfcScene::HitStepAt(const QPointF& at) const
{
    SfcStepItem* hit = nullptr;
    qreal best = 1e18;
    for (SfcStepItem* s : m_steps) {
        if (s == nullptr) continue;
        if (!s->sceneBoundingRect().adjusted(-16, -16, 16, 16).contains(at)) continue;
        const qreal d = QLineF(at, s->pos()).length();
        if (d < best) { best = d; hit = s; }
    }
    return hit;
}

bool SfcScene::CanSpliceAtTransition(const SfcTransitionItem* t) const
{
    // 对齐 AddStepAbove 前置条件：非跳转、单源单目标、且目标步恰有 1 条单目标非跳转入边
    // （既拦截选择汇合多入边，又兼容 SelfTest 5c1d 中分叉与单边共用目标步的测试夹具）。
    if (t == nullptr || t->isJump() ||
        t->fromIds().size() != 1 || t->toIds().size() != 1)
        return false;
    const QString targetId = t->toIds().first();
    if (stepById(targetId) == nullptr) return false;
    int inCount = 0;
    for (const SfcTransitionItem* cand : m_transitions) {
        if (cand == nullptr || cand->isJump() || cand->toIds().size() != 1) continue;
        if (cand->toIds().first() == targetId) ++inCount;
    }
    return inCount == 1;
}

bool SfcScene::CanDropStep(const QPointF& at) const
{
    if (m_locked) return false;
    if (SfcTransitionItem* t = HitTransitionAt(at))
        return CanSpliceAtTransition(t);
    return true;   // 命中步 = 插到它下面；空白 = 放一枚孤立步：两者都能落
}

bool SfcScene::CanDropBranch(const QPointF& at) const
{
    if (m_locked) return false;
    SfcStepItem* hit = HitStepAt(at);
    if (hit == nullptr) return false;
    for (SfcTransitionItem* t : m_transitions) {
        if (t == nullptr || t->isJump()) continue;
        if (t->fromIds().size() == 1 && t->fromIds().first() == hit->id() &&
            t->toIds().size() == 1)
            return true;
    }
    return false;
}

bool SfcScene::DropStep(const QPointF& at, bool macro)
{
    // 判据与 DragMove 预览共用（CanDropStep）；命中规则在 HitTransitionAt / HitStepAt。
    if (!CanDropStep(at)) return false;
    if (SfcTransitionItem* hitT = HitTransitionAt(at)) {
        SfcStepItem* to = stepById(hitT->toIds().first());   // CanDropStep 已保证存在
        SfcStepItem* ns = AddStepAbove(to);
        if (ns == nullptr) return false;
        if (macro) EditStepDialog(ns);
        return true;
    }
    if (SfcStepItem* hitS = HitStepAt(at)) {
        SfcStepItem* ns = AddStepBelow(hitS);
        if (ns != nullptr && macro) EditStepDialog(ns);
        return ns != nullptr;
    }
    SfcStep st;
    const long long n = NextSeq(m_steps, m_transitions, 's');
    st.id = "s" + std::to_string(n);
    st.name = "Step" + std::to_string(n);
    st.x = at.x() - SfcStepW() / 2;
    st.y = at.y() - SfcStepH() / 2;
    if (m_steps.isEmpty()) st.initial = true;   // same rule as AddStepBelow: the first step is the initial step
    auto* it = new SfcStepItem(this, st);
    m_steps.append(it);
    m_stepById.insert(it->id(), it);
    addItem(it);
    it->setSelected(true);
    updateLinks();
    emit chartChanged();
    if (macro) EditStepDialog(it);
    return true;
}

// Toolbox drags "transition" into the canvas = adds another branch leg to that step (a second
// transition from the same source). In this model two steps always already have a transition
// between them, so "insert another transition" really means adding a choice-branch leg -- the bus
// lines are drawn by rebuildBuses, no manual work. Left/right depends on which side of the step
// the drop point lies.
bool SfcScene::DropBranch(const QPointF& at)
{
    // 判据与 DragMove 预览共用（CanDropBranch）：有一个单入单出、非跳转的出边才能加腿。
    if (!CanDropBranch(at)) return false;
    SfcStepItem* hit = HitStepAt(at);
    if (hit == nullptr) return false;
    QList<SfcTransitionItem*> outs;
    for (SfcTransitionItem* t : m_transitions) {
        if (t == nullptr || t->isJump()) continue;
        if (t->fromIds().size() == 1 && t->fromIds().first() == hit->id() &&
            t->toIds().size() == 1)
            outs.push_back(t);
    }
    if (outs.isEmpty()) return false;
    return AddBranchLeg(outs.first(), at.x() >= hit->pos().x());
}

void SfcScene::ConnectTo(SfcStepItem* from)
{
    if (m_locked || from == nullptr) return;
    QPointer<SfcStepItem> fromGuard(from);
    QMenu menu;
    for (SfcStepItem* s : m_steps) {
        if (s == from) continue;
        QPointer<SfcStepItem> targetGuard(s);
        connect(menu.addAction(s->stepName()), &QAction::triggered, this,
                [this, fromGuard, targetGuard] {
                    if (!fromGuard || !targetGuard) return;
                    SfcTransition t;
                    const long long tn = NextSeq(m_steps, m_transitions, 't');
                    t.id = "t" + std::to_string(tn);
                    t.from = {fromGuard->id().toStdString()};
                    t.to = {targetGuard->id().toStdString()};
                    t.condition = "FALSE";
                    auto* ti = new SfcTransitionItem(
                        this, t, (fromGuard->BottomPoint() + targetGuard->TopPoint()) / 2);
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
    if (m_locked) return;   // 在线监视/调试态：删除是改图
    bool changed = false;
    // 选中的转换：**全部**删（原来删一条就 break，多选删除只删掉第一项）
    for (;;) {
        SfcTransitionItem* hit = nullptr;
        for (SfcTransitionItem* t : m_transitions)
            if (t->isSelected()) { hit = t; break; }
        if (hit == nullptr) break;
        for (QGraphicsPathItem* p : m_links.value(hit->id())) {
            removeItem(p);
            delete p;
        }
        m_links.remove(hit->id());
        removeItem(hit);
        m_transitions.removeOne(hit);
        delete hit;
        changed = true;
    }
    // 选中的步（级联删除其转换）：同样全删，且删一步后重扫 —— 迭代中删除会跳项
    for (;;) {
        SfcStepItem* hit = nullptr;
        for (SfcStepItem* s : m_steps)
            if (s->isSelected()) { hit = s; break; }
        if (hit == nullptr) break;
        const QString id = hit->id();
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
        removeItem(hit);
        m_steps.removeOne(hit);
        m_stepById.remove(id);
        delete hit;
        changed = true;
    }
    if (changed) {
        if (!m_steps.isEmpty()) EnsureInitialStep();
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

// Canvas context menu: the SFC canvas had none at all, so the clipboard had no
// entry point beyond the main edit menu. Requests are emitted (not executed) -
// the buffer lives in SfcEditor, one code path with menu/shortcuts/context menu.
// A right-click on blank canvas keeps the current selection (QGraphicsScene's
// base handler would clear it before the menu opens, turning "copy" into "copy
// nothing").
void SfcScene::contextMenuEvent(QGraphicsSceneContextMenuEvent* event)
{
    event->accept();
    QMenu menu;
    // The items under the drop point decide whether the "insert" group is offered (CODESYS' Insert
    // Trans/Step Before, Insert Branch Left/Right are likewise enabled per selected element). When
    // greyed out it must say why -- a user right-clicking a merge bar and not knowing why the buttons
    // are grey is worse than not having the feature.
    QGraphicsItem* hit = itemAt(event->scenePos(), QTransform());
    QPointer<SfcStepItem> hitStep(dynamic_cast<SfcStepItem*>(hit));
    QPointer<SfcTransitionItem> hitTrans(dynamic_cast<SfcTransitionItem*>(hit));
    const int hitActionIdx =
        hitStep != nullptr ? hitStep->actionIndexAt(hitStep->mapFromScene(event->scenePos())) : -1;
    QAction* actBpAct = hitActionIdx >= 0
        ? menu.addAction(tr("切换动作块断点")) : nullptr;
    QAction* aboveAct = hitStep != nullptr
        ? menu.addAction(tr("在上方插入步")) : nullptr;
    QAction* branchLAct = hitTrans != nullptr
        ? menu.addAction(tr("向左插入分支")) : nullptr;
    QAction* branchRAct = hitTrans != nullptr
        ? menu.addAction(tr("向右插入分支")) : nullptr;
    if (aboveAct != nullptr) {
        const bool ok = !m_locked &&
            [&] {
                int ins = 0;
                for (SfcTransitionItem* t : m_transitions) {
                    if (t->isJump()) continue;
                    if (t->toIds().contains(hitStep->id())) {
                        ++ins;
                        if (t->fromIds().size() != 1) return false;
                    }
                }
                return ins == 1;
            }();
        aboveAct->setEnabled(ok);
        if (!ok) aboveAct->setToolTip(tr("这一步不是"
            "单源单入边的下游（多条入边=汇合，或还没有入边）；"
            "在汇合点上方插单步会改变汇合语义。改用上方那一步的「在下方插入步」。"));
    }
    if (branchLAct != nullptr || branchRAct != nullptr) {
        const bool ok = !m_locked && !hitTrans->isJump() &&
                        hitTrans->fromIds().size() == 1 &&
                        hitTrans->toIds().size() == 1;
        const QString why = ok ? QString() : tr(
            hitTrans->isJump() ? "跳转转换只有一条腿，不分叉。"
                               : "这条转换接的是并行汇流排（多端），加腿会改变分叉类型；"
                                 "请选中普通（单源单汇）的转换再插分支。");
        if (branchLAct != nullptr) {
            branchLAct->setEnabled(ok);
            if (!ok) branchLAct->setToolTip(why);
        }
        if (branchRAct != nullptr) {
            branchRAct->setEnabled(ok);
            if (!ok) branchRAct->setToolTip(why);
        }
    }
    // ---- 插入类命令（对侧 InsertTrans(+After) / InsertTransStep / InsertJump(+After)）----
    // 焦点类型决定给哪一组、灰不灰，灰了必须说清为什么（与上面"在上方插入步"同规矩）。
    QAction* pairAct = (hitStep != nullptr || hitTrans != nullptr)
        ? menu.addAction(tr("插入一对（转换 + 步）")) : nullptr;
    QAction* pairAfterAct = (hitStep != nullptr || hitTrans != nullptr)
        ? menu.addAction(tr("在后插入一对（步 + 转换）")) : nullptr;
    QAction* bareAct = hitStep != nullptr
        ? menu.addAction(tr("插入转换（单根横杠，还没接线）")) : nullptr;
    QAction* bareAfterAct = hitStep != nullptr
        ? menu.addAction(tr("在后插入转换")) : nullptr;
    QAction* jumpAct = hitStep != nullptr
        ? menu.addAction(tr("插入跳转")) : nullptr;
    QAction* jumpBeforeAct = hitTrans != nullptr
        ? menu.addAction(tr("在前插入跳转")) : nullptr;
    QAction* jumpAfterAct = hitTrans != nullptr
        ? menu.addAction(tr("在后插入跳转")) : nullptr;
    // 一键切选择 ↔ 并行（对侧 ToggleAlternative / ToggleSimultaneous 两条命令，
    // 我方按焦点形态只给"此刻能成立"的那一条）
    QAction* toParAct = nullptr;
    QAction* toSelAct = nullptr;
    if (hitTrans != nullptr && !hitTrans->isJump()) {
        const bool multi = hitTrans->fromIds().size() > 1 || hitTrans->toIds().size() > 1;
        toParAct = multi ? nullptr
                        : menu.addAction(tr("转为并行分支（并起同组分支）"));
        toSelAct = multi ? menu.addAction(tr("转为选择分支（拆成各条腿）")) : nullptr;
    }
    for (QAction* a : {pairAct, pairAfterAct, bareAct, bareAfterAct, jumpAct,
                       jumpBeforeAct, jumpAfterAct, toParAct, toSelAct}) {
        if (a != nullptr) a->setEnabled(!m_locked);
    }
    if (bareAfterAct != nullptr || jumpAct != nullptr) menu.addSeparator();
    // ---- 设为初始步（对侧 [SE]SetInitStepCommand）----
    // 没有这条命令时，改初始步只能逐步开步对话框；而且"把初始步让给下一个"要两步才做
    // 得完（先给新的勾上、再旧的取消）。这条一步到位，并且天然带 Contains 护栏的语义
    // （置一个必清其余，图里永远不会被点成 0 个初始步）。
    QAction* initAct = nullptr;
    QAction* finalAct = nullptr;
    QAction* entryAct = nullptr;
    QAction* exitAct = nullptr;
    QAction* addAssocAct = nullptr;
    QAction* insMacroAct = nullptr;
    QAction* zoomMacroAct = nullptr;
    if (hitStep != nullptr) {
        if (aboveAct != nullptr || branchLAct != nullptr) menu.addSeparator();
        if (!hitStep->isInitial()) {
            initAct = menu.addAction(tr("设为初始步"));
            initAct->setEnabled(!m_locked);
            if (m_locked)
                initAct->setToolTip(tr("在线/调试态图是只读的"));
            finalAct = menu.addAction(hitStep->isFinal() ? tr("取消终止步") : tr("设为终止步"));
            finalAct->setEnabled(!m_locked);
        }
        entryAct = menu.addAction(tr("设置入口动作 (E)…"));
        exitAct = menu.addAction(tr("设置出口动作 (X)…"));
        addAssocAct = menu.addAction(tr("快速关联动作…"));
        insMacroAct = menu.addAction(tr("在下方插入宏步…"));
        if (!m_locked && hitStep->isMacro()) {
            zoomMacroAct = menu.addAction(tr("进入宏步子图（Zoom Into Macro）…"));
        }
        for (QAction* a : {entryAct, exitAct, addAssocAct, insMacroAct}) {
            if (a != nullptr) a->setEnabled(!m_locked);
        }
    }
    // ---- 在线"置步 / 复位步"（CODESYS 的 activate step）----
    // 只在在线/调试态（m_locked）出现 —— 恰恰只有登录之后才谈得上置步（与 FBD 画布的
    // 写值/强制同一条"早退分支的唯一例外"）。步是状态、转换是表达式，所以只有步有这一组。
    // 保持可点：宿主没给出口时由 activateStep 返回原因并弹出来，比灰着不解释更清楚。
    QAction* actStepAct = nullptr;
    QAction* deactStepAct = nullptr;
    QAction* relStepAct = nullptr;
    QAction* viewMacroAct = nullptr;
    QAction* stepToAct = nullptr;
    if (m_locked && hitStep != nullptr) {
        menu.addSeparator();
        if (hitStep->isMacro()) {
            viewMacroAct = menu.addAction(tr("查看宏步子图（在线监视）…"));
        }
        actStepAct = menu.addAction(tr("置步（激活）"));
        deactStepAct = menu.addAction(tr("复位步（失活）"));
        relStepAct = menu.addAction(tr("释放置步"));
    }
    // 单步到此（一次性断点 + 继续）：与"置步"同在登录态才成立。步与转换都能停
    // （转换有求值落点），所以两组都给；宿主按 key 查落点，纯数据源由它回原因。
    if (m_locked && m_elementStep != nullptr && (hitStep != nullptr || hitTrans != nullptr)) {
        if (actStepAct == nullptr) menu.addSeparator();
        stepToAct = menu.addAction(tr("单步到此"));
        stepToAct->setStatusTip(tr("继续运行，停在这一枚（一次性；命中即撤，不进断点表）"));
    }
    if (aboveAct != nullptr || branchLAct != nullptr) menu.addSeparator();
    QAction* copyAct = menu.addAction(tr("复制"));
    QAction* cutAct = menu.addAction(tr("剪切"));
    QAction* pasteAct = menu.addAction(tr("粘贴到此处"));
    QAction* pasteAfterAct = (hitStep != nullptr || hitTrans != nullptr)
        ? menu.addAction(tr("在后粘贴")) : nullptr;
    menu.addSeparator();
    QAction* delAct = menu.addAction(tr("删除（Del）"));
    QAction* selAllAct = menu.addAction(tr("全选"));
    const bool hasSel = !selectedItems().isEmpty();
    copyAct->setEnabled(hasSel);
    // Editing commands are disabled while the canvas is read-only (online
    // monitor/debug); copy stays live like in the edit menu.
    cutAct->setEnabled(hasSel && !m_locked);
    pasteAct->setEnabled(!m_locked);   // empty buffer silently no-ops
    if (pasteAfterAct != nullptr) pasteAfterAct->setEnabled(!m_locked);
    delAct->setEnabled(hasSel && !m_locked);
    QAction* chosen = menu.exec(event->screenPos());
    if (chosen == nullptr) return;
    if (chosen == copyAct) emit copyRequested();
    else if (viewMacroAct != nullptr && chosen == viewMacroAct && hitStep != nullptr) {
        emit liveMacroViewRequested(hitStep->stepName(), hitStep->subchart(),
                                    MacroSuffixFor(hitStep));
    }
    else if (chosen == cutAct) emit cutRequested();
    else if (chosen == pasteAct) emit pasteRequested(event->scenePos());
    else if (pasteAfterAct != nullptr && chosen == pasteAfterAct) {
        QPointF base = event->scenePos();
        if (hitStep != nullptr) base = QPointF(hitStep->pos().x(), hitStep->pos().y() + hitStep->ItemHeight() + 70.0);
        else if (hitTrans != nullptr) base = QPointF(hitTrans->pos().x(), hitTrans->pos().y() + 70.0);
        emit pasteRequested(base);
    }
    else if (chosen == delAct) DeleteSelected();
    else if (actBpAct != nullptr && chosen == actBpAct) {
        if (hitStep && hitStep->toggleActionBreakpoint(hitActionIdx))
            emit breakpointsChanged();
    }
    else if (aboveAct != nullptr && chosen == aboveAct) {
        if (hitStep) AddStepAbove(hitStep.data());
    }
    else if (initAct != nullptr && chosen == initAct) {
        if (hitStep) MakeInitialStep(hitStep.data());
    }
    else if (finalAct != nullptr && chosen == finalAct) {
        if (hitStep) ToggleFinalStep(hitStep.data());
    }
    else if (entryAct != nullptr && chosen == entryAct) {
        if (hitStep) EditStepEdgeAction(hitStep.data(), false);
    }
    else if (exitAct != nullptr && chosen == exitAct) {
        if (hitStep) EditStepEdgeAction(hitStep.data(), true);
    }
    else if (addAssocAct != nullptr && chosen == addAssocAct) {
        if (hitStep) AddActionAssocQuick(hitStep.data());
    }
    else if (insMacroAct != nullptr && chosen == insMacroAct) {
        if (hitStep) InsertMacroBelow(hitStep.data());
    }
    else if (zoomMacroAct != nullptr && chosen == zoomMacroAct) {
        if (hitStep) EditStepSubchart(hitStep.data());
    }
    else if (branchLAct != nullptr && chosen == branchLAct) {
        if (hitTrans) AddBranchLeg(hitTrans.data(), false);
    }
    else if (branchRAct != nullptr && chosen == branchRAct) {
        if (hitTrans) AddBranchLeg(hitTrans.data(), true);
    }
    else if ((pairAct != nullptr && chosen == pairAct) ||
             (pairAfterAct != nullptr && chosen == pairAfterAct)) {
        QGraphicsItem* safeHit = hitStep ? static_cast<QGraphicsItem*>(hitStep.data())
                                         : static_cast<QGraphicsItem*>(hitTrans.data());
        if (safeHit != nullptr) {
            QString why;
            if (!InsertTransStepPair(safeHit, chosen == pairAfterAct, &why) && !why.isEmpty())
                QMessageBox::warning(views().isEmpty() ? nullptr : views().first(),
                                     tr("插入一对"), why);
        }
    } else if ((bareAct != nullptr && chosen == bareAct) ||
               (bareAfterAct != nullptr && chosen == bareAfterAct)) {
        if (hitStep) {
            QString why;
            QString note;
            if (InsertBareTransition(hitStep.data(), chosen == bareAfterAct, &why, &note)) {
                QToolTip::showText(event->screenPos(), note,
                                   views().isEmpty() ? nullptr : views().first()->viewport());
            } else if (!why.isEmpty()) {
                QMessageBox::warning(views().isEmpty() ? nullptr : views().first(),
                                     tr("插入转换"), why);
            }
        }
    } else if ((jumpAct != nullptr && chosen == jumpAct) ||
               (jumpBeforeAct != nullptr && chosen == jumpBeforeAct) ||
               (jumpAfterAct != nullptr && chosen == jumpAfterAct)) {
        QString why;
        bool done = false;
        if (jumpAct != nullptr && chosen == jumpAct) {
            if (hitStep) done = InsertJumpStep(hitStep.data(), &why);
        } else {
            if (hitTrans) done = InsertJumpFrom(hitTrans.data(), chosen == jumpBeforeAct, &why);
        }
        if (!done && !why.isEmpty())
            QMessageBox::warning(views().isEmpty() ? nullptr : views().first(),
                                 tr("插入跳转"), why);
    } else if ((toParAct != nullptr && chosen == toParAct) ||
               (toSelAct != nullptr && chosen == toSelAct)) {
        if (hitTrans) {
            QString why;
            if (!ToggleBranchParallel(hitTrans.data(), toParAct != nullptr &&
                                                      chosen == toParAct, &why)) {
                QMessageBox::warning(views().isEmpty() ? nullptr : views().first(),
                                     tr("切换分支类型"), why);
            }
        }
    }
    else if (chosen == actStepAct || chosen == deactStepAct || chosen == relStepAct) {
        if (hitStep) {
            const SfcStepActivate what = chosen == actStepAct   ? SfcStepActivate::Activate
                                         : chosen == deactStepAct ? SfcStepActivate::Deactivate
                                                                  : SfcStepActivate::Release;
            QString why;
            if (!activateStep(hitStep->stepName(), what, &why)) {
                QWidget* parent = views().isEmpty() ? nullptr : views().first();
                QMessageBox::warning(parent, tr("置步"),
                                     why.isEmpty() ? tr("没能下发（原因未知）") : why);
            }
        }
    }
    else if (chosen == stepToAct) {
        if (hitStep) m_elementStep(hitStep->id());
        else if (hitTrans) m_elementStep(hitTrans->id());
    }
    else if (chosen == selAllAct) {
        for (SfcStepItem* s : m_steps)
            if (s != nullptr) s->setSelected(true);
        for (SfcTransitionItem* t : m_transitions)
            if (t != nullptr) t->setSelected(true);
    }
}

void SfcScene::Relayout()
{
    if (m_locked) return;   // 在线监视/调试态：整理会挪图元并置脏
    // 重排：把所有转换吸附回首源步/末目标步之间（步位置不动）。
    // 同时清掉"用户拖过"标记恢复自动跟随 —— 否则吸附一次，下一次拖步它又留在原地
    for (SfcTransitionItem* t : m_transitions) {
        const QStringList froms = t->fromIds();
        const QStringList tos = t->toIds();
        if (froms.isEmpty() || tos.isEmpty()) continue;
        SfcStepItem* from = stepById(froms.front());
        SfcStepItem* to = stepById(tos.back());
        if (from != nullptr && to != nullptr) {
            t->setFollow(true);
            t->setPos((from->BottomPoint() + to->TopPoint()) / 2);
        }
    }
    updateLinks();
    emit chartChanged();
}

// ---- 动作体文本编辑框：ST/IL 高亮 + 未声明实时波浪线 ----
// 单独抽出来是因为"编辑一段动作体"有两个入口（步对话框的内联体、动作定义对话框），
// 未声明标注那套（扫描器 + 防抖 + 按语言换高亮器）不想写两遍。
bool SfcScene::EditBodyText(const QString& title, QString* body, QString* lang)
{
    QDialog dlg(DialogParent(this));
    dlg.setWindowTitle(title);
    dlg.resize(520, 360);
    auto* lay = new QVBoxLayout(&dlg);

    auto* head = new QHBoxLayout;
    auto* langC = new QComboBox(&dlg);
    QStringList langItems;
    for (const auto& l : ladderapp::SfcSupportedActionLanguages())
        langItems << QString::fromStdString(l);
    langC->addItems(langItems);
    const QString cur = lang->trimmed();
    if (!cur.isEmpty()) langC->setCurrentText(cur);
    head->addWidget(new QLabel(tr("体语言："), &dlg));
    head->addWidget(langC);
    head->addStretch(1);
    lay->addLayout(head);

    auto* edit = new QPlainTextEdit(&dlg);
    edit->setPlainText(*body);
    edit->setPlaceholderText(tr("ST 语句序列（或 IL 指令），如：\nMotor := 1;"));
    lay->addWidget(edit, 1);

    auto* hint = new QLabel(
        tr("红色波浪线 = 这个名字在当前 POU 里没有声明（边打边标）。"), &dlg);
    hint->setWordWrap(true);
    lay->addWidget(hint);

    QSyntaxHighlighter* hl = nullptr;
    bool hlIsIl = false;   // hl 是哪种：两个高亮类没有共同的 SetUndeclared，按类型分派
    auto isIlOf = [langC] {
        return langC->currentText().compare(QLatin1String("IL"),
                                            Qt::CaseInsensitive) == 0;
    };
    auto refresh = [&edit, &hl, &hlIsIl, isIlOf, this] {
        if (hl == nullptr) return;
        const QSet<QString> names = scanBody(edit->toPlainText(), isIlOf());
        if (hlIsIl) static_cast<IlHighlighter*>(hl)->SetUndeclared(names);
        else static_cast<StHighlighter*>(hl)->SetUndeclared(names);
    };
    auto applyLang = [&edit, &hl, &hlIsIl, &refresh, isIlOf] {
        delete hl;   // 换语言 = 换高亮器（ST 与 IL 的关键字表不同，混着高亮全是误色）
        hlIsIl = isIlOf();
        hl = hlIsIl
                 ? static_cast<QSyntaxHighlighter*>(new IlHighlighter(edit->document()))
                 : static_cast<QSyntaxHighlighter*>(new StHighlighter(edit->document()));
        refresh();
    };
    applyLang();
    connect(langC, &QComboBox::currentTextChanged, &dlg, [applyLang] { applyLang(); });

    // 扫描防抖：VarScope 要跑一遍正则，逐字符触发会卡输入
    QTimer scanTimer;
    scanTimer.setSingleShot(true);
    scanTimer.setInterval(150);
    connect(&scanTimer, &QTimer::timeout, &dlg, refresh);
    connect(edit, &QPlainTextEdit::textChanged, &dlg, [&scanTimer] { scanTimer.start(); });

    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                    &dlg);
    lay->addWidget(bb);
    // 提交时查符号表（宿主注入的闸门）：动作体里未声明的名字过去只等防抖红线，
    // 现在拦住不放行，用户在框里改完名或就地补声明再点确定。
    // 这里是两处 accepted 连接之一（另一处在动作定义对话框），都走 gateNames。
    connect(bb, &QDialogButtonBox::accepted, &dlg, [&, edit] {
        if (!gateNames(edit->toPlainText(), &dlg, isIlOf())) return;
        dlg.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (MDialog::Exec(&dlg) != QDialog::Accepted) return false;
    *body = edit->toPlainText();
    *lang = langC->currentText();
    return true;
}

// ---- 双击步：名称 / 初始步 / 终止步 / 动作块（含内联体） ----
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
    auto* finCheck = new QCheckBox(tr("终止步（双框标记流程终点）"), &dlg);
    finCheck->setChecked(item->isFinal());
    // 起点与终点互斥：勾一个自动取消另一个（编译器也拦"既初始又终止"）
    connect(initCheck, &QCheckBox::toggled, &dlg, [finCheck](bool on) {
        if (on) finCheck->setChecked(false);
    });
    connect(finCheck, &QCheckBox::toggled, &dlg, [initCheck](bool on) {
        if (on) initCheck->setChecked(false);
    });
    form->addRow(tr("步名："), nameEdit);
    form->addRow(QString(), initCheck);
    form->addRow(QString(), finCheck);
    // 步超时（S7-GRAPH 风格扩展）：timeout + timeoutFlag 成对给出 —— 监视位是
    // 工程变量，步激活且累计激活时间 T >= 限值时写 1，其余写 0。只填一个会被
    // 编译器点名，这里同样当场拦住（校验在 accepted 里）。
    auto* timeoutEdit = new QLineEdit(item->timeout(), &dlg);
    timeoutEdit->setPlaceholderText(QObject::tr("T#5s 或变量名（留空 = 不监视）"));
    auto* tflagEdit = new QLineEdit(item->timeoutFlag(), &dlg);
    tflagEdit->setPlaceholderText(tr("监视位（已声明的 BOOL 变量）"));
    form->addRow(tr("步超时："), timeoutEdit);
    form->addRow(tr("超时监视位："), tflagEdit);
    // MinTime (CODESYS): the step must stay active this long before its outgoing
    // transitions are evaluated at all (see SfcModel.hpp). Value rules match the
    // step timeout: TIME literal or declared variable, empty = no limit.
    auto* minTimeEdit = new QLineEdit(item->minTime(), &dlg);
    minTimeEdit->setObjectName(QStringLiteral("sfcMinTime"));   // --shot probe hook
    minTimeEdit->setPlaceholderText(QObject::tr("T#2s 或变量名（留空 = 不限）"));
    minTimeEdit->setToolTip(tr("步激活不足该时间时，它的出边转换不判定（编译期校验取值）。"));
    form->addRow(tr("最短激活时间："), minTimeEdit);
    // Entry/exit action cells (CODESYS E/X): run once on the step's activation /
    // deactivation edge. Editable combos seeded with the defined action names;
    // typed names are checked against the action table on save (same gate as
    // association references).
    auto* entryCombo = new QComboBox(&dlg);
    auto* exitCombo = new QComboBox(&dlg);
    entryCombo->setObjectName(QStringLiteral("sfcEntryAction"));   // --shot probe hook
    exitCombo->setObjectName(QStringLiteral("sfcExitAction"));
    for (QComboBox* cbo : {entryCombo, exitCombo}) {
        cbo->setEditable(true);
        cbo->addItem(QString());   // empty = none
        for (const auto& a : m_actions) cbo->addItem(QString::fromStdString(a.name));
        cbo->setInsertPolicy(QComboBox::NoInsert);
    }
    entryCombo->setCurrentText(item->entryAction());
    exitCombo->setCurrentText(item->exitAction());
    entryCombo->setToolTip(tr("步激活沿执行一次的具名动作（可留空）。"));
    exitCombo->setToolTip(tr("步失活沿执行一次的具名动作（可留空）。"));
    form->addRow(tr("进入动作："), entryCombo);
    form->addRow(tr("离开动作："), exitCombo);
    // Element comment (CODESYS' per-element "Comment" attribute; multi-line there too):
    // descriptive only, never read by the compiler, shown in the element tooltip.
    auto* commentEdit = new QPlainTextEdit(item->comment(), &dlg);
    commentEdit->setObjectName(QStringLiteral("sfcComment"));   // --shot probe hook
    commentEdit->setPlaceholderText(
        tr("元素注释（可留空；只显示在提示里，不参与编译）"));
    commentEdit->setFixedHeight(60);
    form->addRow(tr("注释："), commentEdit);
    lay->addLayout(form);

    // 宏步（内嵌子图）：子图在宿主步激活期间运行、失活即整体复位（见 SfcModel.hpp）。
    // 子图用独立的编辑器窗口编辑（动作定义按根图一份，那边隐藏入口）。
    auto* macroCheck = new QCheckBox(tr("宏步（内嵌子图）"), &dlg);
    macroCheck->setChecked(item->isMacro());
    auto* subBtn = new QToolButton(&dlg);
    subBtn->setText(item->isMacro() ? tr("编辑子图…") : tr("创建子图…"));
    subBtn->setEnabled(macroCheck->isChecked());
    connect(macroCheck, &QCheckBox::toggled, subBtn,
            [subBtn](bool on) { subBtn->setEnabled(on); });
    auto* macroRow = new QHBoxLayout;
    macroRow->addWidget(macroCheck);
    macroRow->addWidget(subBtn);
    macroRow->addStretch(1);
    form->addRow(QString(), macroRow);

    // 子图本体与新增动作定义（缓冲在局部副本，仅 Accepted 后提交给 m_actions，避免取消泄漏脏动作）
    std::vector<SfcAction> pendingActions = m_actions;
    ladderapp::SfcChart pendingSub = item->subchart();
    bool subEdited = false;
    connect(subBtn, &QToolButton::clicked, &dlg, [&, this] {
        QDialog subDlg(&dlg);
        subDlg.setWindowTitle(
            tr("编辑子图（宏步 %1）").arg(nameEdit->text().trimmed()));
        subDlg.resize(960, 640);
        auto* sl = new QVBoxLayout(&subDlg);
        sl->setContentsMargins(0, 0, 0, 0);
        auto* subEd = new SfcEditor(&subDlg, true);
        sl->addWidget(subEd, 1);
        {
            // 子图里引用祖先步名合法（编译器：子图继承 parent->visible）——
            // 灌进去，画布过滤与提交闸门的挖空都算上，免得误报"未声明"
            QStringList anc = m_ancestorSteps;
            for (SfcStepItem* s : m_steps) anc << s->stepName();
            subEd->SetAncestorStepNames(anc);
        }
        auto* sbb = new QDialogButtonBox(QDialogButtonBox::Ok |
                                             QDialogButtonBox::Cancel,
                                         &subDlg);
        sl->addWidget(sbb);
        connect(sbb, &QDialogButtonBox::accepted, &subDlg, &QDialog::accept);
        connect(sbb, &QDialogButtonBox::rejected, &subDlg, &QDialog::reject);
        ladderapp::SfcChart seed = subEdited ? pendingSub : item->subchart();
        seed.actions = pendingActions;   // 可引用的动作定义从缓冲副本取
        subEd->LoadFrom(seed);
        // 校验/标注与根图画布同一口径（同一张符号表、同一个闸门）
        subEd->SetBodyScanner(m_bodyScan);
        subEd->SetNameGate(m_nameGate);
        {
            QStringList ul;
            for (const auto& n : m_undeclared) ul << n;
            subEd->SetUndeclaredNames(ul);
        }
        if (MDialog::Exec(&subDlg) != QDialog::Accepted) return;
        ladderapp::SfcChart got = subEd->Chart();
        for (const auto& a : got.actions) {
            bool defined = false;
            for (const auto& r : pendingActions) {
                if (QString::fromStdString(r.name)
                        .compare(QString::fromStdString(a.name),
                                 Qt::CaseInsensitive) == 0) {
                    defined = true;
                    break;
                }
            }
            if (!defined) pendingActions.push_back(a);
        }
        got.actions.clear();   // 动作定义只住在根图
        pendingSub = std::move(got);
        subEdited = true;
        macroCheck->setChecked(true);
        subBtn->setText(tr("编辑子图…"));
    });

    lay->addWidget(new QLabel(tr("动作块："), &dlg));
    QStringList qualItems;
    for (const auto& q : ladderapp::SfcSupportedQualifiers())
        qualItems << QString::fromStdString(q);
    auto* table = new QTableWidget(int(item->actions().size()), 6, &dlg);
    table->setHorizontalHeaderLabels({tr("动作"), tr("限定符"), tr("时间"),
                                      tr("互锁"), tr("指示器"), tr("内联体")});
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    table->verticalHeader()->setVisible(false);
    table->setMinimumHeight(150);
    // 指示器名单（逗号/分号/空白分隔）与显示串互转 —— 一个挂接可以有多个探针
    auto joinInds = [](const std::vector<std::string>& v) {
        QStringList l;
        for (const auto& s : v) l << QString::fromStdString(s);
        return l.join(QStringLiteral(", "));
    };
    auto splitInds = [](const QString& s) {
        std::vector<std::string> out;
        for (const QString& part :
             s.split(QRegularExpression(QStringLiteral("[,\\s;]+")), Qt::SkipEmptyParts))
            out.push_back(part.toStdString());
        return out;
    };
    // 一行 = 一个动作挂接。时间列只在定时限定符（L/D/SD/DS/SL）下可编辑 ——
    // 判据用 SfcIsTimedQualifier（与编译器同一事实源）。构造集中在这里，
    // 初始填充与"添加动作块"共用。
    // 内联体列 = IEC action_block 的第二种写法：体直接写在步旁、不引用动作定义；
    // 有内联体时"动作"列只是备注（编译期由 SfcCompiler 合成唯一动作名）。
    auto makeRow = [&](int r, const QString& act, const QString& qual,
                       const QString& time, const QString& interlock,
                       const QString& indicators, const QString& body,
                       const QString& lang) {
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

        // 互锁（S7-GRAPH 风格）：ST 布尔表达式，为假时本挂接的体不执行、
        // 指示器写 0；不影响 S/R 的存储置位（编译器口径）。
        auto* ilEdit = new QLineEdit(interlock, table);
        ilEdit->setPlaceholderText(tr("可选：为假则不执行体"));
        ilEdit->setToolTip(tr("互锁：ST 布尔表达式。为假时本挂接的动作体不执行、"
                              "指示器写 0；S/R 等存储置位不受影响。"));
        table->setCellWidget(r, 3, ilEdit);
        // 指示器（IEC Ed.3）：动作生效（含互锁）期间写真的已声明变量
        auto* indEdit = new QLineEdit(indicators, table);
        indEdit->setPlaceholderText(tr("ind1, ind2（逗号分隔）"));
        indEdit->setToolTip(tr("指示器：动作生效期间写 1、其余写 0 的已声明变量；"
                               "多个用逗号分隔，同一个变量只能挂一处。"));
        table->setCellWidget(r, 4, indEdit);

        auto* bodyBtn = new QToolButton(table);
        bodyBtn->setProperty("body", body);
        bodyBtn->setProperty("lang", lang.isEmpty() ? QStringLiteral("ST") : lang);
        auto refreshBtn = [bodyBtn] {
            const QString b = bodyBtn->property("body").toString();
            const bool has = !b.trimmed().isEmpty();
            bodyBtn->setText(has ? tr("已写 %1 行").arg(b.count(QLatin1Char('\n')) + 1)
                                 : tr("写…"));
            bodyBtn->setToolTip(has ? tr("内联体（点击编辑）：\n%1").arg(b)
                                   : tr("在这里直接写体：不引用动作定义，"
                                        "体属于本步的这条挂接（IEC 的内联动作）"));
        };
        refreshBtn();
        connect(bodyBtn, &QToolButton::clicked, this, [this, bodyBtn, refreshBtn] {
            QString b = bodyBtn->property("body").toString();
            QString l = bodyBtn->property("lang").toString();
            if (!EditBodyText(tr("内联动作体"), &b, &l)) return;
            bodyBtn->setProperty("body", b);
            bodyBtn->setProperty("lang", l);
            refreshBtn();
        });
        table->setCellWidget(r, 5, bodyBtn);
    };
    for (int r = 0; r < table->rowCount(); ++r) {
        const SfcActionAssoc& as = item->actions()[r];
        makeRow(r, QString::fromStdString(as.action),
                QString::fromStdString(as.qualifier),
                QString::fromStdString(as.time),
                QString::fromStdString(as.interlock),
                joinInds(as.indicators),
                QString::fromStdString(as.body),
                QString::fromStdString(as.language));
    }

    auto* rowBtns = new QHBoxLayout;
    auto* btnAdd = new QToolButton(&dlg);
    btnAdd->setText(tr("添加动作块"));
    // 贴着选中行插一行（对侧 InsertActionAssociation / InsertActionAssociationAfter
    // 的"之前/之后"）。为什么不是"上移/下移"：对侧根本没有重排命令 —— 动作挂接的
    // 存盘次序就是这个表的次序，要改次序只能删了重插；这里给到"插到选中行前后"
    // 就已经是它的全部能力，不做对侧没有的那条。
    auto* btnInsBefore = new QToolButton(&dlg);
    btnInsBefore->setText(tr("在选中行之前插入"));
    btnInsBefore->setObjectName(QStringLiteral("sfcActInsBefore"));
    auto* btnInsAfter = new QToolButton(&dlg);
    btnInsAfter->setText(tr("在选中行之后插入"));
    btnInsAfter->setObjectName(QStringLiteral("sfcActInsAfter"));
    auto* btnDel = new QToolButton(&dlg);
    btnDel->setText(tr("删除选中行"));
    rowBtns->addWidget(btnAdd);
    rowBtns->addWidget(btnInsBefore);
    rowBtns->addWidget(btnInsAfter);
    rowBtns->addWidget(btnDel);
    rowBtns->addStretch(1);
    lay->addLayout(rowBtns);
    lay->addWidget(table);

    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                    &dlg);
    lay->addWidget(bb);
    // 新行动作的插入方式（对侧 OptionsHelper.StepActionsDefaultInsertionMethod /
    // "ActionRefMethod"，[E]SFCEditor.cs:2884-2907）：0=链接已有动作、1=内嵌动作、
    // 2=每次询问（缺省，弹 AddStepActionChoiceControl 的两个单选 + "设为默认"）。
    auto chooseInsertMethod = [&dlg]() -> int {
        const int cfg = ladderapp::EditorSettings::SfcActionRefMethod();
        if (cfg != 2) return cfg;
        QMessageBox mb(&dlg);
        mb.setWindowTitle(tr("添加动作"));
        mb.setText(tr("选择动作的插入方式："));
        auto* linkBtn = mb.addButton(tr("链接已有动作"), QMessageBox::AcceptRole);
        auto* embedBtn = mb.addButton(tr("内嵌动作"), QMessageBox::AcceptRole);
        mb.addButton(QMessageBox::Cancel);
        auto* remember = new QCheckBox(tr("记住我的选择"), &mb);
        mb.setCheckBox(remember);
        mb.exec();
        int method = -1;
        if (mb.clickedButton() == linkBtn) method = 0;
        else if (mb.clickedButton() == embedBtn) method = 1;
        if (method >= 0 && remember->isChecked())
            ladderapp::EditorSettings::SetSfcActionRefMethod(method);
        return method;
    };
    auto addNewRow = [&](int r, int method) {
        if (method < 0) return;
        table->insertRow(r);
        // 新行默认限定符 N —— 与对侧一致（[CE]SFCEditor.cs:2183 写死 "N"）
        makeRow(r, QString(), QStringLiteral("N"), QString(), QString(), QString(),
                QString(), QStringLiteral("ST"));
        table->setCurrentCell(r, 0);
        if (method == 1) {
            // 内嵌：直接开体编辑器；取消且没写体就把这行撤掉（不留空动作行）
            if (auto* bodyBtn = qobject_cast<QToolButton*>(table->cellWidget(r, 5))) {
                bodyBtn->click();
                if (bodyBtn->property("body").toString().trimmed().isEmpty())
                    table->removeRow(r);
            }
        } else {
            // 链接：焦点放到动作名下拉并展开已有定义（对侧是对象选择框，这里用
            // 同一份动作表的下拉代替）
            if (auto* nameC = qobject_cast<QComboBox*>(table->cellWidget(r, 0))) {
                nameC->setFocus();
                nameC->showPopup();
            }
        }
    };
    connect(btnAdd, &QToolButton::clicked, &dlg, [&] {
        addNewRow(table->rowCount(), chooseInsertMethod());
    });
    // 之前/之后：位次那条算术交给 SfcActionInsertIndex（同一条规则要能被自检读）
    auto insertRel = [&](bool after) {
        const int method = chooseInsertMethod();
        if (method < 0) return;
        const int r = SfcActionInsertIndex(table->rowCount(), table->currentRow(),
                                           after);
        addNewRow(r, method);
        table->setCurrentCell(r, 0);
    };
    connect(btnInsBefore, &QToolButton::clicked, &dlg,
            [&insertRel] { insertRel(false); });
    connect(btnInsAfter, &QToolButton::clicked, &dlg,
            [&insertRel] { insertRel(true); });
    connect(btnDel, &QToolButton::clicked, &dlg, [table, &dlg] {
        const int r = table->currentRow();
        if (r >= 0)
            table->removeRow(r);
        else
            QMessageBox::information(&dlg, tr("删除"), tr("请先选中一行。"));
    });
    // 判断动作名是否已有定义（大小写不敏感，与 IEC 标识符一致）
    auto actionDefined = [&pendingActions](const QString& nm) {
        for (const auto& a : pendingActions)
            if (QString::fromStdString(a.name).compare(nm, Qt::CaseInsensitive) == 0)
                return true;
        return false;
    };
    // 校验通过才关闭对话框：原实现先关窗再校验，失败时用户输入全部丢失
    connect(bb, &QDialogButtonBox::accepted, &dlg, [&] {
        QString why;
        const QString newName = nameEdit->text().trimmed();
        if (newName.isEmpty()) {
            why = tr("步名不能为空。");
        } else {
            for (SfcStepItem* s : m_steps) {
                if (s != item && s->stepName().compare(newName, Qt::CaseInsensitive) == 0) {
                    why = tr("步名 '%1' 已被使用。").arg(newName);
                    break;
                }
            }
        }
        if (why.isEmpty()) {
            std::vector<std::string> seen;
            for (int r = 0; r < table->rowCount(); ++r) {
                auto* nameC = qobject_cast<QComboBox*>(table->cellWidget(r, 0));
                auto* bodyBtn = qobject_cast<QToolButton*>(table->cellWidget(r, 5));
                if (nameC == nullptr) continue;
                const QString an = nameC->currentText().trimmed();
                const QString body =
                    bodyBtn != nullptr
                        ? bodyBtn->property("body").toString().trimmed()
                        : QString();
                if (an.isEmpty() && body.isEmpty()) continue;   // 空行
                if (!body.isEmpty()) continue;  // 内联体行：名字只是备注，不参与引用校验
                if (!QRegularExpression(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"))
                         .match(an).hasMatch()) {
                    why = tr("动作名 '%1' 不是合法标识符。").arg(an);
                    break;
                }
                bool dup = false;
                for (const auto& s : seen) {
                    if (QString::fromStdString(s).compare(an, Qt::CaseInsensitive) == 0) {
                        dup = true;
                        break;
                    }
                }
                if (dup) {
                    why = tr("动作 '%1' 重复挂接。").arg(an);
                    break;
                }
                seen.push_back(an.toStdString());
                // 引用了还没定义的动作：原来要等 F7 才告诉你"引用未定义动作"，
                // 这里当场问一句 —— 创建空定义，或者改用内联体列
                if (!actionDefined(an)) {
                    const auto ret = QMessageBox::question(
                        &dlg, tr("编辑步"),
                        tr("动作 '%1' 还没有定义。创建一个空定义吗？\n"
                           "（不创建就无法保存这条挂接；也可以改用\"内联体\"列）")
                            .arg(an),
                        QMessageBox::Yes | QMessageBox::No);
                    if (ret == QMessageBox::Yes) {
                        pendingActions.push_back({an.toStdString(), std::string()});
                    } else {
                        why = tr("引用了未定义动作 '%1'。请先在\"动作定义\"里创建它，"
                                 "或改用内联体。")
                                  .arg(an);
                        break;
                    }
                }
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
        if (why.isEmpty()) {
            // 步超时与监视位成对给出（与编译期同判据）
            const QString tT = timeoutEdit->text().trimmed();
            const QString tF = tflagEdit->text().trimmed();
            if (tT.isEmpty() != tF.isEmpty())
                why = tr("步超时与超时监视位要成对给出（只填一个不算监视）。");
            else if (!tF.isEmpty() && !gateNames(tF, &dlg))
                return;   // 闸门拦住：不关窗，输入保留
        }
        if (why.isEmpty()) {
            // Entry/exit cells reference the action table - same rules as
            // association rows: the name must be an identifier and must exist
            // (an undefined name is offered for creation instead of being
            // silently blocked).
            for (QComboBox* cbo : {entryCombo, exitCombo}) {
                const QString nm = cbo->currentText().trimmed();
                if (nm.isEmpty()) continue;
                if (!QRegularExpression(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"))
                         .match(nm).hasMatch()) {
                    why = tr("动作名 '%1' 不是合法标识符。").arg(nm);
                    break;
                }
                if (actionDefined(nm)) continue;
                const auto ret = QMessageBox::question(
                    &dlg, tr("编辑步"),
                    tr("动作 '%1' 还没有定义。创建一个空定义吗？").arg(nm),
                    QMessageBox::Yes | QMessageBox::No);
                if (ret == QMessageBox::Yes) {
                    pendingActions.push_back({nm.toStdString(), std::string()});
                } else {
                    why = tr("进入/离开动作引用了未定义动作 '%1'。"
                             "请先在\"动作定义\"里创建它。")
                              .arg(nm);
                    break;
                }
            }
        }
        if (why.isEmpty()) {
            // 互锁是 ST 表达式；指示器是逐个变量名 —— 都过同一道就地校验闸门
            for (int r = 0; r < table->rowCount(); ++r) {
                auto* ilEdit = qobject_cast<QLineEdit*>(table->cellWidget(r, 3));
                auto* indEdit = qobject_cast<QLineEdit*>(table->cellWidget(r, 4));
                if (ilEdit != nullptr && !ilEdit->text().trimmed().isEmpty() &&
                    !gateNames(ilEdit->text(), &dlg))
                    return;
                if (indEdit != nullptr)
                    for (const QString& part :
                         indEdit->text().split(
                             QRegularExpression(QStringLiteral("[,\\s;]+")),
                             Qt::SkipEmptyParts))
                        if (!gateNames(part, &dlg)) return;
            }
        }
        if (why.isEmpty()) {
            // 宏步：勾了就必须有子图（子图的"恰一个初始步"由子图编辑器/编译器把关）；
            // 取消勾选 = 删除子图，先问一句（点"否"保持宏步，不关窗）
            const bool hasSub =
                subEdited ? !pendingSub.steps.empty() : item->isMacro();
            if (macroCheck->isChecked() && !hasSub)
                why = tr("勾选了宏步但还没有子图：点\"创建子图…\"画一张"
                         "（子图必须恰有一个初始步）。");
            else if (!macroCheck->isChecked() && hasSub) {
                const auto ret = QMessageBox::question(
                    &dlg, tr("编辑步"), tr("取消勾选宏步会删除它的子图。继续吗？"),
                    QMessageBox::Yes | QMessageBox::No);
                if (ret != QMessageBox::Yes) {
                    macroCheck->setChecked(true);   // 用户反悔：保持宏步
                    return;                          // 不关窗
                }
            }
        }
        if (!why.isEmpty()) {
            QMessageBox::warning(&dlg, tr("编辑步"), why);
            return;   // 不关窗，输入保留
        }
        // 取消"初始步"勾选的护栏（对侧 [SE]SFCInitStepHandler.cs:60-84 的 Contains 档：
        // 摘掉这一个之前先看还有没有别的初始步）。不拦的话用户能把图改成 0 个初始步，
        // 编译器随后整体报"必须恰有一个初始步" —— 现场表现是"我就点了个取消，整个 SFC
        // 编不过了"。勾上时那一条"清掉其他步的初始标记"是既有行为，不动。
        if (!initCheck->isChecked() && item->isInitial()) {
            bool another = false;
            for (SfcStepItem* s : m_steps)
                if (s != item && s->isInitial()) { another = true; break; }
            if (!another) {
                why = tr("这是图里唯一的初始步：先把另一个步设成初始步，再取消这一格的勾选。");
                QMessageBox::warning(&dlg, tr("编辑步"), why);
                return;   // 不关窗，勾选保持原样
            }
        }
        dlg.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;

    m_actions = std::move(pendingActions);
    const QString newName = nameEdit->text().trimmed();
    // 收集动作挂接（校验已在对话框内完成）
    std::vector<SfcActionAssoc> acts;
    for (int r = 0; r < table->rowCount(); ++r) {
        auto* nameC = qobject_cast<QComboBox*>(table->cellWidget(r, 0));
        auto* qualC = qobject_cast<QComboBox*>(table->cellWidget(r, 1));
        auto* timeEdit = qobject_cast<QLineEdit*>(table->cellWidget(r, 2));
        auto* ilEdit = qobject_cast<QLineEdit*>(table->cellWidget(r, 3));
        auto* indEdit = qobject_cast<QLineEdit*>(table->cellWidget(r, 4));
        auto* bodyBtn = qobject_cast<QToolButton*>(table->cellWidget(r, 5));
        if (nameC == nullptr) continue;
        const QString an = nameC->currentText().trimmed();
        const QString body =
            bodyBtn != nullptr ? bodyBtn->property("body").toString() : QString();
        // 既没名字也没体的行丢掉（与旧行为一致：空行不入库）
        if (an.isEmpty() && body.trimmed().isEmpty()) continue;
        SfcActionAssoc as;
        as.action = an.toStdString();
        as.qualifier = qualC != nullptr ? qualC->currentText().toStdString() : "N";
        // 非定时限定符的时间框是禁用态，其内容不随行保存（校验已拦定时缺时间）
        if (timeEdit != nullptr && ladderapp::SfcIsTimedQualifier(as.qualifier))
            as.time = timeEdit->text().trimmed().toStdString();
        if (ilEdit != nullptr)
            as.interlock = ilEdit->text().trimmed().toStdString();
        if (indEdit != nullptr) as.indicators = splitInds(indEdit->text());
        as.body = body.trimmed().isEmpty() ? std::string() : body.toStdString();
        if (bodyBtn != nullptr)
            as.language = bodyBtn->property("lang").toString().toStdString();
        acts.push_back(std::move(as));
    }

    item->setName(newName);
    if (initCheck->isChecked()) {  // 唯一初始步：清掉其他步的初始标记
        for (SfcStepItem* s : m_steps)
            if (s != item) s->setInitial(false);
    }
    item->setInitial(initCheck->isChecked());
    item->setFinal(finCheck->isChecked() && !initCheck->isChecked());
    item->setActions(acts);
    item->setTimeout(timeoutEdit->text().trimmed(), tflagEdit->text().trimmed());
    item->setMinTime(minTimeEdit->text().trimmed());
    item->setEdgeActions(entryCombo->currentText().trimmed(),
                         exitCombo->currentText().trimmed());
    item->setComment(commentEdit->toPlainText().trimmed());
    // 宏步子图：取消勾选 = 删除（accepted 里已问过）；勾着且编辑过才落回图元
    if (!macroCheck->isChecked()) item->setSubchart(SfcChart{});
    else if (subEdited) item->setSubchart(pendingSub);
    emit chartChanged();
}

// ---- 双击转换：条件 + 并行分支端点（多源汇合 / 多目标分叉） ----
// Drop the assistant's pick into an expression field: replace the identifier at
// the caret (or insert there when the caret is not on one). A transition
// condition is a whole expression - replacing the entire text would wipe its
// other terms out, and the assistant on an ST expression field is also a
// "replace the current word" action.
static void InsertIdentifierAtCursor(QLineEdit* edit, const QString& word)
{
    const QString text = edit->text();
    const auto isWordChar = [](QChar c) {
        return c.isLetterOrNumber() || c == QLatin1Char('_');
    };
    int b = edit->cursorPosition();
    int e = b;
    while (b > 0 && isWordChar(text.at(b - 1))) --b;
    while (e < text.size() && isWordChar(text.at(e))) ++e;
    edit->setText(text.left(b) + word + text.mid(e));
    edit->setCursorPosition(b + word.length());
}

void SfcScene::EditTransitionDialog(SfcTransitionItem* item)
{
    QDialog dlg(DialogParent(this));
    dlg.setWindowTitle(tr("编辑转换"));
    auto* lay = new QVBoxLayout(&dlg);

    auto* form = new QFormLayout;
    // Condition row = line edit + "..." assistant button. CODESYS puts its input
    // assistant on the right edge of a text cell (NWLTextCell.OnButtonClick ->
    // InputAssistant, Variables category); the word list is the same one the LD
    // property dialogs and ST completion use (EditorServices::OperandWords).
    auto* condEdit = new QLineEdit(item->condition(), &dlg);
    EditorServices::AttachOperandCompleter(condEdit);   // popup while typing
    auto* condRow = new QWidget(&dlg);
    auto* condLay = new QHBoxLayout(condRow);
    condLay->setContentsMargins(0, 0, 0, 0);
    condLay->setSpacing(4);
    condLay->addWidget(condEdit, 1);
    auto* condAsst = new QToolButton(condRow);
    condAsst->setText(QStringLiteral("…"));
    condAsst->setToolTip(tr("输入助手：从符号表里选一个变量插入到光标处"));
    condLay->addWidget(condAsst);
    form->addRow(tr("条件："), condRow);
    // Condition language (IEC 61131-3 6.5): ST expression or IL instruction
    // list (model field SfcTransition::language). The editor did not store this
    // field before, so opening a chart with an IL condition and saving it
    // silently downgraded the condition to ST - now it is selectable and kept.
    auto* langCombo = new QComboBox(&dlg);
    for (const auto& l : ladderapp::SfcSupportedActionLanguages())
        langCombo->addItem(QString::fromStdString(l));
    {
        QString cur = item->conditionLanguage();
        if (cur.isEmpty()) cur = QStringLiteral("ST");
        const int idx = langCombo->findText(cur, Qt::MatchFixedString);
        if (idx >= 0) langCombo->setCurrentIndex(idx);
    }
    langCombo->setToolTip(tr("条件语言：ST 表达式，或 IL 指令序列（IL 条件下编译器"
                             "会在指令之后再取一次累加器当判定值）。"));
    form->addRow(tr("条件语言："), langCombo);
    // Gate the condition with the scanner table its language calls for: IL
    // mnemonics are not ST keywords, so the wrong table flags all of them.
    auto langIsIl = [langCombo] {
        return langCombo->currentText().compare(QLatin1String("IL"),
                                               Qt::CaseInsensitive) == 0;
    };
    connect(condAsst, &QToolButton::clicked, &dlg, [this, condEdit, &dlg] {
        // The assistant is modal: focus leaves this dialog while it runs; put
        // the pick into the edit box and hand the focus back afterwards.
        // Categories follow CODESYS' transition-condition context: symbols (host word list), jump labels
        // (step names of this diagram -- a jump's target is a STEP NAME, and the symbol table entry is
        // the step state variable, so without listing them users could only copy from the canvas), plus
        // boolean literals and operators.
        QVector<AssistGroup> groups;
        // Symbols come scope-split from the host (local / global, CODESYS' Variables category) --
        // or as the single flat fallback when the host pushed nothing; see operandAssistantGroups().
        for (const SfcAssistGroup& g : operandAssistantGroups())
            groups.append({g.title, g.words});
        groups.append({tr("跳转标签（步名）"), stepNames()});
        groups.append({tr("布尔字面量与运算符"),
                       {QStringLiteral("TRUE"), QStringLiteral("FALSE"),
                        QStringLiteral("AND"), QStringLiteral("OR"),
                        QStringLiteral("XOR"), QStringLiteral("NOT")}});
        QString picked;
        if (!ShowGroupedAssistant(&dlg, tr("输入助手"), condEdit->text(), groups,
                                  &picked))
            return;
        if (picked.isEmpty()) return;
        InsertIdentifierAtCursor(condEdit, picked);
        condEdit->setFocus();
    });
    // IEC 61131-3 的 (PRIORITY := n)（跟随参考 matiec 的 transition_priority）。
    // 0 = 未指定：两条同源转换同拍为真时按图形顺序取第一条；写了数字则小的先胜出
    //（specialValueText 只在最小值生效、不是 0，所以"未指定"写在标签里而不是靠它）
    auto* prioSpin = new QSpinBox(&dlg);
    prioSpin->setRange(-9999, 9999);
    prioSpin->setValue(item->priority());
    prioSpin->setToolTip(tr("同一源步的多条转换同拍为真时，只有优先级最小的一条触发；"
                            "0 = 未指定（按图形顺序），排在正优先级之前、负优先级之后。"));
    form->addRow(tr("优先级（0 = 未指定）："), prioSpin);
    // Element comment (CODESYS' per-element "Comment" attribute): descriptive only,
    // never read by the compiler, shown in the element tooltip.
    auto* commentEdit = new QPlainTextEdit(item->comment(), &dlg);
    commentEdit->setObjectName(QStringLiteral("sfcComment"));   // --shot probe hook
    commentEdit->setPlaceholderText(
        tr("元素注释（可留空；只显示在提示里，不参与编译）"));
    commentEdit->setFixedHeight(60);
    form->addRow(tr("注释："), commentEdit);
    lay->addLayout(form);

    auto* cols = new QHBoxLayout;
    auto makeEndpointColumn = [&](const QString& title, QStringList ids,
                                  QListWidget** listOut, QToolButton** addOut,
                                  QToolButton** delOut) {
        auto* box = new QVBoxLayout;
        box->addWidget(new QLabel(title, &dlg));
        auto* lst = new QListWidget(&dlg);
        // 显示步名、data(UserRole) 存 id —— 与"添加…"菜单一致。此前直接
        // addItems(ids)：既显示裸 id，又让 UserRole 为空，按 OK 时读回的是空串，
        // 端点被静默清掉（对话框一开一关就把转换改坏了）
        for (const QString& id : ids) {
            SfcStepItem* st = stepById(id);
            auto* it = new QListWidgetItem(st != nullptr ? st->stepName() : id, lst);
            it->setData(Qt::UserRole, id);  // 悬空 id 原样留着，由编译期点名
        }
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

    // jump 跳转（CODESYS jump symbol）：纯视图标记 —— 语义同普通转换，
    // 画布在横杠下方画右向箭头 + 目标名、不画到目标步的连线。要求恰 1 个目标
    auto* jumpCheck = new QCheckBox(
        tr("跳转（jump）：横杠下画跳转箭头，不画到目标步的连线（需恰有 1 个目标步）"),
        &dlg);
    jumpCheck->setChecked(item->isJump());
    lay->addWidget(jumpCheck);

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
        else if (fromList->count() > 1 && toList->count() > 1)
            why = tr("一个转换不能同时有多个源步和多个目标步：IEC 61131-3 里并行"
                     "汇合与并行分叉各是一个转换，请拆成两条（先汇合到一个步，"
                     "再由它分叉）。");
        else if (jumpCheck->isChecked() && toList->count() != 1)
            why = tr("跳转（jump）必须恰有 1 个目标步（箭头指向的那一步）。");
        if (!why.isEmpty()) {
            QMessageBox::warning(&dlg, tr("编辑转换"), why);
            return;
        }
        // 结构判完再判符号：转换条件是画布内联提交（没有属性框可挂），未声明的名字
        // 过去只等主窗口的防抖红线。这里在"点确定"那一刻去查编译期那一张表，
        // 拦住则不关窗；放行时 gateGraphNames 已顺带排了一次同步重算。
        // 步名由 gateNames 统一挖掉，否则每个引用了步的条件都会误报。
        // The language combo decides which scanner table the host uses (IL
        // mnemonics are not ST keywords - the wrong table flags all of them).
        if (!gateNames(condEdit->text(), &dlg, langIsIl())) return;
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
    item->setConditionLanguage(langCombo->currentText());
    item->setPriority(prioSpin->value());
    item->setComment(commentEdit->toPlainText().trimmed());
    item->SetEndpoints(froms, tos);
    item->setJump(jumpCheck->isChecked());   // 变化时内部会补一次 updateLinks
    updateLinks();
    emit chartChanged();
}

// ---- 动作定义表 ----
void SfcScene::EditActionsDialog()
{
    if (m_locked) return;
    QDialog dlg(DialogParent(this));
    dlg.setWindowTitle(tr("动作定义"));
    dlg.resize(560, 420);
    auto* lay = new QVBoxLayout(&dlg);
    lay->addWidget(new QLabel(
        tr("动作名与动作体（挂接步激活时执行；S/R 由限定符决定存储行为）："), &dlg));

    // 体语言（IEC 61131-3 的动作体可以是 ST 也可以是 IL）。名单问
    // SfcSupportedActionLanguages()（编辑器/JSON/编译器同一处事实源），
    // 换语言时下面的高亮器跟着换表 —— ST 与 IL 的关键字不同，混着高亮全是误色。
    auto* langRow = new QHBoxLayout;
    auto* langC = new QComboBox(&dlg);
    QStringList langItems;
    for (const auto& l : ladderapp::SfcSupportedActionLanguages())
        langItems << QString::fromStdString(l);
    langC->addItems(langItems);
    langRow->addWidget(new QLabel(tr("体语言："), &dlg));
    langRow->addWidget(langC);
    langRow->addStretch(1);
    lay->addLayout(langRow);

    auto* body = new QHBoxLayout;
    auto* list = new QListWidget(&dlg);
    list->setFixedWidth(180);
    auto* edit = new QPlainTextEdit(&dlg);
    edit->setPlaceholderText(tr("// ST 语句序列，如：\nMotor := 1;"));
    body->addWidget(list);
    body->addWidget(edit, 1);
    lay->addLayout(body);

    // 挂接清单（选中动作 → 哪些步以什么限定符引用它）。动作只是"被步引用"才
    // 存在的东西：一个动作挂在多个步上时体只编译一份、各步按自己的限定符触发，
    // 此前这件事在界面上完全看不见 —— 改一个共享动作的体会同时改掉所有引用它的步
    auto* usage = new QLabel(&dlg);
    usage->setWordWrap(true);
    lay->addWidget(usage);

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

    // 在局部副本上编辑，确定后一次性提交（按小写 key 登记改名/删除并支持链式折叠）
    std::vector<SfcAction> tmp = m_actions;
    std::vector<bool> dirty(tmp.size(), false);
    std::map<std::string, std::string> renames;  // 小写旧名 → 当前新名
    std::set<std::string> removed;               // 小写已删名
    bool syncing = false;
    auto toLowerKey = [](const std::string& s) {
        return QString::fromStdString(s).toLower().toStdString();
    };

    auto Reload = [list, edit, &tmp, &syncing] {
        syncing = true;
        list->clear();
        for (const auto& a : tmp)
            list->addItem(QString::fromStdString(a.name));
        if (list->count() > 0)
            list->setCurrentRow(0);
        else
            edit->clear();
        syncing = false;
    };
    // 改名后各步的旧引用要在显示时映射到新名（提交时才真正改写挂接）
    auto currentNameOf = [&renames, &toLowerKey](const std::string& n) -> std::string {
        const auto it = renames.find(toLowerKey(n));
        return it != renames.end() ? it->second : n;
    };
    auto UpdateUsage = [this, list, usage, &tmp, &currentNameOf] {
        const int r = list->currentRow();
        if (r < 0 || r >= int(tmp.size())) {
            usage->clear();
            return;
        }
        const QString name = QString::fromStdString(tmp[size_t(r)].name);
        auto refOf = [](const QString& stepName, const SfcActionAssoc& as) {
            QString ref = stepName + QStringLiteral(" (") +
                          QString::fromStdString(as.qualifier);
            if (!as.time.empty())
                ref += QStringLiteral(", ") + QString::fromStdString(as.time);
            ref += QLatin1Char(')');
            return ref;
        };
        // Entry/exit cells reference the same table: count them as E / X so the
        // "no association would run this" hint stays truthful.
        auto refCell = [](const QString& stepName, QChar tag) {
            return stepName + QStringLiteral(" (") + tag + QLatin1Char(')');
        };
        QStringList refs;
        // 根步 + 宏步子图逐层扫：子图里挂的就是同一个定义，漏了会误报"不会执行"
        std::function<void(const SfcChart&, const QString&)> scanSub =
            [&](const SfcChart& ch, const QString& prefix) {
                for (const auto& s : ch.steps) {
                    for (const auto& as : s.actions) {
                        if (QString::fromStdString(currentNameOf(as.action))
                                .compare(name, Qt::CaseInsensitive) != 0)
                            continue;
                        refs << refOf(prefix + QString::fromStdString(s.name), as);
                    }
                    if (QString::fromStdString(currentNameOf(s.entryAction))
                            .compare(name, Qt::CaseInsensitive) == 0)
                        refs << refCell(prefix + QString::fromStdString(s.name),
                                        QLatin1Char('E'));
                    if (QString::fromStdString(currentNameOf(s.exitAction))
                            .compare(name, Qt::CaseInsensitive) == 0)
                        refs << refCell(prefix + QString::fromStdString(s.name),
                                        QLatin1Char('X'));
                    if (!s.subchart.steps.empty())
                        scanSub(s.subchart, prefix + QString::fromStdString(s.name) +
                                                QStringLiteral("/"));
                }
            };
        for (SfcStepItem* s : m_steps) {
            for (const auto& as : s->actions()) {
                if (QString::fromStdString(currentNameOf(as.action))
                        .compare(name, Qt::CaseInsensitive) != 0)
                    continue;
                refs << refOf(s->stepName(), as);
            }
            if (QString::fromStdString(currentNameOf(s->entryAction().toStdString()))
                    .compare(name, Qt::CaseInsensitive) == 0)
                refs << refCell(s->stepName(), QLatin1Char('E'));
            if (QString::fromStdString(currentNameOf(s->exitAction().toStdString()))
                    .compare(name, Qt::CaseInsensitive) == 0)
                refs << refCell(s->stepName(), QLatin1Char('X'));
            if (s->isMacro())
                scanSub(s->subchart(), s->stepName() + QStringLiteral("/"));
        }
        if (refs.isEmpty())
            usage->setText(tr("未被任何步挂接：定义不会执行（也不参与编译）。"));
        else if (refs.size() == 1)
            usage->setText(tr("被挂接：%1").arg(refs.join(QStringLiteral("、"))));
        else
            usage->setText(tr("被 %1 个步共享 —— 体只编译一份，各步按自己的限定符"
                              "触发：%2")
                               .arg(refs.size())
                               .arg(refs.join(QStringLiteral("、"))));
    };

    Reload();
    connect(list, &QListWidget::currentRowChanged, usage, [UpdateUsage] { UpdateUsage(); });
    UpdateUsage();
    connect(edit, &QPlainTextEdit::textChanged, list, [list, edit, &tmp, &dirty, &syncing] {
        if (syncing) return;
        const int r = list->currentRow();
        if (r < 0 || r >= int(tmp.size())) return;
        tmp[size_t(r)].body = edit->toPlainText().toStdString();
        if (size_t(r) < dirty.size()) dirty[size_t(r)] = true;
    });
    // ---- 未声明标注 + 体语言联动 ----
    // 扫描器由主窗口灌进场景（VarScope 的口径，与 ST 页同一份符号表），这里只负责
    // 调用；150ms 防抖是因为 ScanSt 要跑一遍正则，逐字符触发会卡输入
    QSyntaxHighlighter* hl = nullptr;
    bool hlIsIl = false;   // hl 是哪种：两个高亮类没有共同的 SetUndeclared，按类型分派
    auto refreshUndeclared = [this, edit, langC, &hl, &hlIsIl] {
        if (hl == nullptr) return;
        const bool isIl = langC->currentText().compare(QLatin1String("IL"),
                                                       Qt::CaseInsensitive) == 0;
        const QSet<QString> names = scanBody(edit->toPlainText(), isIl);
        if (hlIsIl) static_cast<IlHighlighter*>(hl)->SetUndeclared(names);
        else static_cast<StHighlighter*>(hl)->SetUndeclared(names);
    };
    auto applyLang = [edit, langC, &hl, &hlIsIl, &refreshUndeclared] {
        const bool isIl = langC->currentText().compare(QLatin1String("IL"),
                                                       Qt::CaseInsensitive) == 0;
        delete hl;
        hlIsIl = isIl;
        hl = isIl
                 ? static_cast<QSyntaxHighlighter*>(new IlHighlighter(edit->document()))
                 : static_cast<QSyntaxHighlighter*>(new StHighlighter(edit->document()));
        refreshUndeclared();
    };
    auto SyncRow = [list, edit, langC, &tmp, &applyLang, &syncing](int r) {
        syncing = true;
        const bool okRow = r >= 0 && r < int(tmp.size());
        if (okRow) edit->setPlainText(QString::fromStdString(tmp[size_t(r)].body));
        else edit->clear();
        QString l = okRow ? QString::fromStdString(tmp[size_t(r)].language) : QString();
        if (l.isEmpty()) l = QStringLiteral("ST");
        langC->blockSignals(true);
        langC->setCurrentText(l);
        langC->blockSignals(false);
        syncing = false;
        applyLang();
    };
    QTimer scanTimer;
    scanTimer.setSingleShot(true);
    scanTimer.setInterval(150);
    connect(&scanTimer, &QTimer::timeout, &dlg, refreshUndeclared);
    connect(edit, &QPlainTextEdit::textChanged, &dlg, [&scanTimer] { scanTimer.start(); });
    connect(list, &QListWidget::currentRowChanged, &dlg, SyncRow);
    connect(langC, &QComboBox::currentTextChanged, &dlg,
            [list, langC, &tmp, &dirty, &applyLang] {
                const int r = list->currentRow();
                if (r < 0 || r >= int(tmp.size())) return;
                tmp[size_t(r)].language = langC->currentText().toStdString();
                if (size_t(r) < dirty.size()) dirty[size_t(r)] = true;
                applyLang();
            });
    // Reload() 跑在这些 connect 之前，行 0 的正文/语言不会自己套上 —— 补一次
    SyncRow(list->currentRow());
    connect(btnAdd, &QToolButton::clicked, this, [&tmp, &dirty, Reload] {
        auto exists = [&tmp](const std::string& nm) {
            const QString qnm = QString::fromStdString(nm);
            for (const auto& a : tmp)
                if (QString::fromStdString(a.name).compare(qnm, Qt::CaseInsensitive) == 0)
                    return true;
            return false;
        };
        long long n = static_cast<long long>(tmp.size()) + 1;
        while (exists("Action" + std::to_string(n))) ++n;
        tmp.push_back({"Action" + std::to_string(n), ""});
        dirty.push_back(false);
        Reload();
    });
    connect(btnRen, &QToolButton::clicked, this,
            [this, list, &tmp, &renames, &removed, &toLowerKey, UpdateUsage] {
        const int r = list->currentRow();
        if (r < 0 || r >= int(tmp.size())) return;
        const std::string oldName = tmp[size_t(r)].name;
        bool ok = false;
        const QString s = QInputDialog::getText(
            DialogParent(this), tr("重命名动作"), tr("新动作名："), QLineEdit::Normal,
            QString::fromStdString(oldName), &ok);
        if (!ok) return;
        const QString trimmed = s.trimmed();
        const std::string newName = trimmed.toStdString();
        if (!QRegularExpression(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"))
                 .match(trimmed).hasMatch()) {
            QMessageBox::warning(DialogParent(this), tr("重命名动作"),
                                 tr("动作名必须是合法标识符。"));
            return;
        }
        for (size_t i = 0; i < tmp.size(); ++i) {
            if (int(i) == r) continue;
            if (QString::fromStdString(tmp[i].name).compare(trimmed, Qt::CaseInsensitive) == 0) {
                QMessageBox::warning(DialogParent(this), tr("重命名动作"),
                                     tr("动作名 '%1' 已被使用。").arg(trimmed));
                return;
            }
        }
        tmp[size_t(r)].name = newName;
        const std::string oldLow = toLowerKey(oldName);
        const std::string newLow = toLowerKey(newName);
        bool folded = false;
        for (auto& kv : renames) {
            if (toLowerKey(kv.second) == oldLow) {
                kv.second = newName;
                folded = true;
            }
        }
        if (!folded) renames[oldLow] = newName;
        removed.erase(newLow);
        list->item(r)->setText(QString::fromStdString(newName));
        UpdateUsage();   // 挂接清单按新名重新解析
    });
    connect(btnDel, &QToolButton::clicked, this,
            [list, &tmp, &dirty, &renames, &removed, &toLowerKey, Reload] {
        const int r = list->currentRow();
        if (r < 0 || r >= int(tmp.size())) return;
        const std::string delLow = toLowerKey(tmp[size_t(r)].name);
        for (auto it = renames.begin(); it != renames.end(); ) {
            if (toLowerKey(it->second) == delLow) {
                removed.insert(it->first);
                it = renames.erase(it);
            } else {
                ++it;
            }
        }
        removed.insert(delLow);
        tmp.erase(tmp.begin() + r);
        if (size_t(r) < dirty.size()) dirty.erase(dirty.begin() + r);
        Reload();
    });
    // 动作体的提交闸门：确定时遍历校验所有改动过的动作行（及当前行），按各自语言传 isIl
    connect(bb, &QDialogButtonBox::accepted, &dlg, [&, list] {
        const int cur = list->currentRow();
        for (size_t i = 0; i < tmp.size(); ++i) {
            const bool isDirty = (i < dirty.size() && dirty[i]) || int(i) == cur;
            if (!isDirty) continue;
            const bool rowIsIl = QString::fromStdString(tmp[i].language)
                                     .compare(QLatin1String("IL"), Qt::CaseInsensitive) == 0;
            if (!gateNames(QString::fromStdString(tmp[i].body), &dlg, rowIsIl)) {
                list->setCurrentRow(int(i));
                return;
            }
        }
        dlg.accept();
    });
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);

    if (MDialog::Exec(&dlg) != QDialog::Accepted) return;

    m_actions = tmp;
    // 同步各步挂接及进入/离开动作引用（改名/删除后），根步与递归子图步一并更新。
    auto fixAssocs = [&renames, &removed, &toLowerKey](std::vector<SfcActionAssoc>& acts) {
        bool touched = false;
        for (auto& a : acts) {
            const auto rn = renames.find(toLowerKey(a.action));
            if (rn != renames.end() && a.action != rn->second) {
                a.action = rn->second;
                touched = true;
            }
        }
        if (!removed.empty()) {
            std::vector<SfcActionAssoc> kept;
            for (const auto& a : acts) {
                if (removed.count(toLowerKey(a.action)) == 0) kept.push_back(a);
                else touched = true;
            }
            acts.swap(kept);
        }
        return touched;
    };
    auto fixEdgeName = [&renames, &removed, &toLowerKey](std::string& nm) {
        if (nm.empty()) return false;
        const std::string lk = toLowerKey(nm);
        if (removed.count(lk) != 0) {
            nm.clear();
            return true;
        }
        const auto rn = renames.find(lk);
        if (rn != renames.end() && nm != rn->second) {
            nm = rn->second;
            return true;
        }
        return false;
    };
    std::function<void(SfcChart&)> fixChart = [&](SfcChart& ch) {
        for (auto& st : ch.steps) {
            fixAssocs(st.actions);
            fixEdgeName(st.entryAction);
            fixEdgeName(st.exitAction);
            fixChart(st.subchart);   // 无子图 = 空表，直接空转返回
        }
    };
    for (SfcStepItem* s : m_steps) {
        auto acts = s->actions();
        if (fixAssocs(acts)) s->setActions(acts);
        std::string en = s->entryAction().toStdString();
        std::string ex = s->exitAction().toStdString();
        const bool enChanged = fixEdgeName(en);
        const bool exChanged = fixEdgeName(ex);
        if (enChanged || exChanged)
            s->setEdgeActions(QString::fromStdString(en), QString::fromStdString(ex));
        if (s->isMacro()) {
            SfcChart sub = s->subchart();
            fixChart(sub);
            s->setSubchart(sub);
        }
    }
    emit chartChanged();
}

// ============================ 编辑器控件 ============================

SfcEditor::SfcEditor(QWidget* parent, bool subchartMode)
    : QWidget(parent), m_subchartMode(subchartMode)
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

    auto* btnAdd = new QToolButton(bar);
    btnAdd->setText(tr("添加步"));
    btnAdd->setObjectName(QStringLiteral("accentButton"));
    bl->addWidget(btnAdd);
    auto* btnConn = new QToolButton(bar);
    btnConn->setText(tr("连接到…"));
    bl->addWidget(btnConn);
    auto* btnActs = new QToolButton(bar);
    btnActs->setText(tr("动作定义"));
    // 动作定义按根图一份：子图窗口里隐藏入口（子图内的动作在保存子图时并回根图）
    btnActs->setVisible(!subchartMode);
    bl->addWidget(btnActs);
    auto* btnFlags = new QToolButton(bar);
    btnFlags->setObjectName(QStringLiteral("sfcPouOptionsButton"));
    btnFlags->setText(tr("SFC 选项…"));
    btnFlags->setToolTip(tr("运行期标志（SFCInit/SFCReset/SFCError…）与"
                            "CalcActiveTransOnly 生成码选项；配置随本图存盘"));
    btnFlags->setVisible(!subchartMode);   // 标志/生成码选项属于被编译的 SFC POU，子图没有独立配置
    bl->addWidget(btnFlags);
    bl->addSpacing(12);
    auto* btnDel = new QToolButton(bar);
    btnDel->setText(tr("删除选中（Del）"));
    bl->addWidget(btnDel);
    auto* btnAlign = new QToolButton(bar);
    btnAlign->setText(tr("吸附转换"));
    bl->addWidget(btnAlign);
    // 视图缩放：−/100%/＋ 三个按钮 + Ctrl+滚轮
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
    // 提示行可缩 + 省略（不参与本页最小宽度），完整说明在 tooltip 里
    auto* hint = new HintLabel(
        tr("添加步自动带转换 · 连接可实现分支/跳转 · 双击步或转换编辑"), bar);
    bl->addStretch(1);
    bl->addWidget(hint, 1);

    // 工具栏整条进横向滚动区：按钮再多也不把这一页（进而主窗口）的最小宽度顶起来，
    // 窄窗口下按钮不会整排消失（宽度够时看不出区别，与 FBD 页同一做法）。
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

    auto* view = new QGraphicsView(new SfcScene(this), this);
    m_scene = qobject_cast<SfcScene*>(view->scene());
    // Apply the step-time display option at birth (the listener below re-applies it on change).
    if (m_scene != nullptr) {
        m_scene->SetShowStepTimes(ladderapp::EditorSettings::SfcStepTime());
        // SFC 文本字体独立于源码编辑器（对侧 [E]TextOptionsHelper）：场景字体
        // 是所有图元绘制时的 p->font() 来源，设一次全体生效。
        m_scene->setFont(ladderapp::EditorSettings::SfcTextFont());
    }
    view->setRenderHint(QPainter::Antialiasing);
    view->setDragMode(QGraphicsView::RubberBandDrag);
    view->setFrameShape(QFrame::NoFrame);
    // ---- 渲染/滚动性能 ----
    // 1) 背景（底色 + 网格）缓存成位图：滚动时按区域位块搬移，不重画网格；
    // 2) 图元重绘区域按"最小+合并"策略计算，避免拖一大堆线时整视口重绘；
    // 3) 图元自身用 DeviceCoordinateCache（见 SfcStepItem/SfcTransitionItem），
    //    绘制结果离屏缓存，只平移时不失效 —— 拖动/滚动都直接搬位图。
    if (SfcRenderCacheEnabled())
        view->setCacheMode(QGraphicsView::CacheBackground);
    view->setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
    view->installEventFilter(this);  // Del 键删除选中
    view->viewport()->installEventFilter(this);   // Ctrl+滚轮缩放
    // Toolbox drops (sfc:step / sfc:macro / sfc:trans) are handled by an event filter on the
    // viewport; acceptDrops must be enabled on the viewport for Qt to deliver them (by default drops
    // go only to the scene).
    view->setAcceptDrops(true);
    view->viewport()->setAcceptDrops(true);
    m_view = view;
    lay->addWidget(view, 1);

    connect(btnAdd, &QToolButton::clicked, this, &SfcEditor::AddStep);
    connect(btnConn, &QToolButton::clicked, this, &SfcEditor::ConnectSelected);
    connect(btnActs, &QToolButton::clicked, this, &SfcEditor::EditStepActions);
    connect(btnFlags, &QToolButton::clicked, this, &SfcEditor::EditPouOptions);
    connect(btnDel, &QToolButton::clicked, m_scene, &SfcScene::DeleteSelected);
    connect(btnAlign, &QToolButton::clicked, m_scene, &SfcScene::Relayout);
    connect(btnZoomIn, &QToolButton::clicked, this, [this] { ZoomBy(1.25); });
    connect(btnZoomOut, &QToolButton::clicked, this, [this] { ZoomBy(1.0 / 1.25); });
    connect(btnZoomReset, &QToolButton::clicked, this, [this] { SetZoom(1.0); });
    connect(this, &SfcEditor::zoomChanged, this, [btnZoomReset](double z) {
        btnZoomReset->setText(QString::number(qRound(z * 100)) + QStringLiteral("%"));
    });
    connect(m_scene, &SfcScene::chartChanged, this, &SfcEditor::contentChanged);
    // 撤销快照：内容每次变化先记录上一状态
    connect(m_scene, &SfcScene::chartChanged, this, [this] { RecordSnapshot(); });
    // Canvas context-menu clipboard commands (drop point = right-click pos)
    connect(m_scene, &SfcScene::copyRequested, this, &SfcEditor::CopySelection);
    connect(m_scene, &SfcScene::cutRequested, this, &SfcEditor::CutSelection);
    connect(m_scene, &SfcScene::pasteRequested, this, &SfcEditor::PasteSelectionAt);
    connect(m_scene, &SfcScene::liveMacroViewRequested, this,
            &SfcEditor::OpenLiveMacroSubchart);
    connect(m_scene, &SfcScene::breakpointsChanged, this,
            &SfcEditor::breakpointsChanged);
    m_undoStack.Reset(Snapshot());
}

void SfcEditor::SetEditLocked(bool on)
{
    m_editLocked = on;
    if (m_scene != nullptr) m_scene->SetLocked(on);
}

void SfcEditor::AddStep()
{
    if (m_editLocked) return;   // 在线监视/调试态：改图命令一律不走
    if (m_scene != nullptr) m_scene->AddStepBelow(m_scene->SelectedStep());
}

void SfcEditor::ConnectSelected()
{
    if (m_editLocked) return;
    if (m_scene == nullptr) return;
    SfcStepItem* sel = m_scene->SelectedStep();
    if (sel == nullptr) {
        QMessageBox::information(this, tr("连接"), tr("请先选中一个源步。"));
        return;
    }
    m_scene->ConnectTo(sel);
}

void SfcEditor::EditStepActions()
{
    if (m_editLocked) return;
    if (m_scene != nullptr) m_scene->EditActionsDialog();
}

void SfcEditor::AutoLayout()
{
    if (m_editLocked) return;
    if (m_scene != nullptr) m_scene->Relayout();
}

// ---- SFC POU 选项（CODESYS SFC 对象属性 → Flags 表 + CalcActiveTransOnly）----
// 每一行 = FlagDefinition 的一项，两列开关：
//   使用（FlagUse*）：关 = 编译器完全不发射该机制的读写（slot 也不建）；
//   声明（FlagDeclare*）：关 = 本图不建内部槽，要求 POU/工程同类名变量兜底。
// 本端没有生成式声明段，"本图声明"具体就是内部槽 $SFC_<pou>_F_<FLAG>（SfcFlags.hpp）。
// 另有一项生成码选项 CalcActiveTransOnly（对侧 SFCProperty 的同一字段）：
// 转换状态量只在源步激活的拍更新，并决定在线是否显示 <转换>__ 监视格。
// 不改其它 POU：全部配置随本图的 SfcChart 存盘（子图没有独立配置）。
void SfcEditor::EditPouOptions()
{
    if (m_editLocked || m_scene == nullptr) return;   // 在线只读：与改图同一条闸
    const auto effective = EffectiveFlagOptions(m_scene->FlagOptions());
    const std::vector<SfcFlag> flags = SfcImplementedFlags();

    QDialog dlg(this);
    dlg.setWindowTitle(tr("SFC 选项"));
    auto* lay = new QVBoxLayout(&dlg);
    auto* calcBox = new QCheckBox(
        tr("只在源步激活时更新转换状态（CalcActiveTransOnly）"), &dlg);
    calcBox->setObjectName(QStringLiteral("owSfcPouCalcActiveTransOnly"));
    calcBox->setChecked(m_scene->calcActiveTransOnly());
    calcBox->setToolTip(
        tr("CODESYS SFCProperty.CalcActiveTransOnly：开启后转换状态量只在源步"
           "全部激活的拍更新（否则为 0），在线时转换属性列显示源步激活态。"
           "这是生成码选项，随本图存盘。"));
    lay->addWidget(calcBox);
    auto* tip = new QLabel(
        tr("「使用」关掉后，编译产物完全不读写该标志；「声明」关掉后要求本 POU 或"
           "工程变量表里已有同名变量，否则编译报错。\n"
           "旧工程（未配置）按全部启用处理。"),
        &dlg);
    tip->setWordWrap(true);
    lay->addWidget(tip);

    auto* table = new QTableWidget(int(flags.size()), 3, &dlg);
    table->setHorizontalHeaderLabels({tr("标志（类型）"), tr("使用"), tr("声明")});
    table->verticalHeader()->setVisible(false);
    table->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    table->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    table->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    table->setSelectionMode(QAbstractItemView::NoSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    for (size_t i = 0; i < flags.size(); ++i) {
        const SfcFlag f = flags[i];
        const char* name = SfcFlagName(f);
        const char* type = SfcFlagType(f);
        auto* nameItem = new QTableWidgetItem(
            QString::fromLatin1(name) + QStringLiteral("  (") +
            QString::fromLatin1(type) + QLatin1Char(')'));
        nameItem->setToolTip(tr("CODESYS 标志名：%1").arg(QString::fromLatin1(name)));
        table->setItem(int(i), 0, nameItem);
        const auto it = effective.find(name);
        const bool use = it != effective.end() ? it->second.use : true;
        const bool declare = it != effective.end() ? it->second.declare : true;
        for (int col = 1; col <= 2; ++col) {
            auto* item = new QTableWidgetItem();
            item->setFlags(Qt::ItemIsUserCheckable | Qt::ItemIsEnabled |
                           Qt::ItemIsSelectable);
            item->setCheckState((col == 1 ? use : declare) ? Qt::Checked
                                                           : Qt::Unchecked);
            item->setTextAlignment(Qt::AlignCenter);
            table->setItem(int(i), col, item);
        }
    }
    lay->addWidget(table, 1);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                    &dlg);
    connect(bb, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(bb, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    lay->addWidget(bb);
    dlg.resize(420, 420);
    if (dlg.exec() != QDialog::Accepted) return;

    std::map<std::string, SfcChart::FlagOption> out;
    for (size_t i = 0; i < flags.size() && int(i) < table->rowCount(); ++i) {
        SfcChart::FlagOption opt;
        opt.use = table->item(int(i), 1) != nullptr &&
                  table->item(int(i), 1)->checkState() == Qt::Checked;
        opt.declare = table->item(int(i), 2) != nullptr &&
                      table->item(int(i), 2)->checkState() == Qt::Checked;
        out[SfcFlagName(flags[i])] = opt;
    }
    m_scene->SetPouOptions(out, calcBox->isChecked());
}

// A breakpoint is not "editing the chart": online-watch/debug states must still set them (paused
// on one step, the next breakpoint has to be placed right then), so m_editLocked is ignored; it
// also skips chartChanged -- that exit dirties the project and drops diagnostic badges, while a
// breakpoint is neither a semantic change nor a new diagnostic.
bool SfcEditor::ToggleBreakpoint()
{
    if (m_scene == nullptr) return false;
    if (!m_scene->ToggleBreakpointOnSelected()) return false;
    emit breakpointsChanged();
    return true;
}

bool SfcEditor::ClearBreakpoints()
{
    if (m_scene == nullptr) return false;
    if (!m_scene->ClearBreakpoints()) return false;
    emit breakpointsChanged();
    return true;
}

void SfcEditor::SetZoom(double z)
{
    z = qBound(kZoomMin, z, kZoomMax);
    if (qFuzzyCompare(z, m_zoom))
        return;
    m_zoom = z;
    if (m_view != nullptr) {
        // 以视口中心为锚点缩放：视觉上"原地放大/缩小"，不会跳走
        const QPointF center = m_view->mapToScene(m_view->viewport()->rect().center());
        m_view->setTransform(QTransform::fromScale(m_zoom, m_zoom));
        m_view->centerOn(center);
        // 网格瓦片按 zoom×dpr 重建（见 SfcScene::GridDpr），缓存的背景位图也作废
        m_view->resetCachedContent();
    }
    emit zoomChanged(m_zoom);
}

void SfcEditor::ZoomBy(double factor)
{
    SetZoom(m_zoom * factor);
}

bool SfcEditor::eventFilter(QObject* watched, QEvent* event)
{
    // ---- toolbox drags "step / macro step / transition" into the canvas (CODESYS' AcceptDropAt hanging drop) ----
    // drop events land on the viewport. Only sfc:-prefixed payloads are claimed; others (ld:/fbd:/…) are refused --
    // accepting without a landing spot turns the cursor into a false "can drop" signal, worse than refusing.
    if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove ||
        event->type() == QEvent::Drop) {
        // Qt6 exposes no QDragEvent layer: DragEnter inherits DragMove inherits Drop,
        // so taking payload/position via the common parent QDropEvent is enough (acceptProposedAction lives there too)
        auto* de = static_cast<QDropEvent*>(event);
        const QString role = [&] {
            if (!de->mimeData()->hasFormat(QLatin1String(ToolboxWidget::DragMime())))
                return QString();
            return QString::fromUtf8(de->mimeData()->data(
                QLatin1String(ToolboxWidget::DragMime())));
        }();
        if (m_editLocked || !role.startsWith(QStringLiteral("sfc:")))
            return QWidget::eventFilter(watched, event);
        if (event->type() != QEvent::Drop) {
            // 预览就要与落点同一判据（§69.5）：光标说"能放"、松手却什么都不发生，
            // 比直接显示禁止光标更难查。判据在 CanDrop*，与 Drop* 共用命中规则。
            const QPointF at = m_view != nullptr
                ? m_view->mapToScene(de->position().toPoint()) : QPointF();
            const bool can = m_scene != nullptr &&
                (role == QLatin1String("sfc:trans") ? m_scene->CanDropBranch(at)
                                                    : m_scene->CanDropStep(at));
            if (can) de->acceptProposedAction();
            else de->ignore();
            return true;
        }
        de->acceptProposedAction();
        const QPointF at = m_view != nullptr
            ? m_view->mapToScene(de->position().toPoint()) : QPointF();
        bool ok = false;
        if (role == QLatin1String("sfc:trans")) ok = m_scene->DropBranch(at);
        else ok = m_scene->DropStep(at, role == QLatin1String("sfc:macro"));
        if (!ok) {
            // The drop did not land (canvas read-only, on a non-spliceable transition, or the step has no
            // branchable outgoing edge): say why nothing happened; don't let users think dragging broke.
            // 走状态栏提示而不是模态框：拖放是高频手势，弹窗要再点一次"确定"才回到图上；
            // 与同文件的 F9/无选中提示（emit hintMessage）保持同一个出口。
            emit hintMessage(tr("落点上没有能接住它的元素（画布只读、转换是汇合/跳转、"
                                "或那枚步没有单条出边可分支）。可以改拖到空白处放一枚孤立步。"));
        }
        return true;
    }
    if (event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Delete) {
            m_scene->DeleteSelected();
            return true;
        }
        // subchartMode 独立子图窗口没有主窗口菜单栏：在 eventFilter 里接住常用快捷键
        if (m_subchartMode && (ke->modifiers() & Qt::ControlModifier)) {
            if (ke->key() == Qt::Key_Z) {
                if (ke->modifiers() & Qt::ShiftModifier) Redo();
                else Undo();
                return true;
            }
            if (ke->key() == Qt::Key_Y) { Redo(); return true; }
            if (ke->key() == Qt::Key_C) { CopySelection(); return true; }
            if (ke->key() == Qt::Key_X) { CutSelection(); return true; }
            if (ke->key() == Qt::Key_V) { PasteSelection(); return true; }
            if (ke->key() == Qt::Key_A && m_scene != nullptr) {
                for (QGraphicsItem* it : m_scene->items())
                    if (it->flags() & QGraphicsItem::ItemIsSelectable) it->setSelected(true);
                return true;
            }
        }
        // F9 = breakpoint tri-state. The toolbar's "connect & run" holds the same key as a window-level
        // shortcut; the ShortcutOverride branch below claims it first so this one gets its turn (same
        // trick as the FBD and LD canvases).
        if (ke->key() == Qt::Key_F9 && !ke->modifiers()) {
            // Nothing selected -> the toggle is a no-op; report it in the status bar instead of
            // eating the key silently (same exit as the FBD canvas).
            if (!ToggleBreakpoint())
                emit hintMessage(tr("先在画布上选中步或转换"));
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

// Toolbox DOUBLE-CLICK (no landing gesture): use the view center as the drop point, same rule as
// FBD's InsertAtViewCenter. When the center is blank it starts an isolated step -- an intentional
// choice: a double-click means "add an element here"; don't let it fail silently.
bool SfcEditor::InsertToolboxElement(const QString& role)
{
    if (m_scene == nullptr || m_view == nullptr) return false;
    const QPointF at = m_view->mapToScene(m_view->viewport()->rect().center());
    if (role == QLatin1String("sfc:trans")) return m_scene->DropBranch(at);
    return m_scene->DropStep(at, role == QLatin1String("sfc:macro"));
}

SfcEditor::~SfcEditor()
{
    if (m_envListenerId >= 0)
        ladderapp::EditorSettings::RemoveListener(m_envListenerId);
}

void SfcEditor::ApplyCanvasSettings()
{
    if (m_scene != nullptr) {
        m_scene->setBackgroundBrush(CanvasBgColor());
        m_scene->RetuneLinkPens();
        // Step-time display option (OptionsDialog editor page) rides the same broadcast.
        m_scene->SetShowStepTimes(ladderapp::EditorSettings::SfcStepTime());
        // SFC text font (CODESYS TextOptionsHelper): independent from the ST/IL
        // editor font. Set before RefreshGeometry - text metrics feed the
        // qualifier/badge widths, so the per-item bounds must be re-reported.
        m_scene->setFont(ladderapp::EditorSettings::SfcTextFont());
        // 底色/网格/图元配色都变了：离屏缓存全部作废
        m_scene->InvalidateItemCaches();
        // 几何那六个数也在这一组广播里（步宽/步高/动作行高/转换宽高/限定符留位）：
        // 缓存作废只重画像素，边界得逐个重报，否则命中区还按老尺寸走
        m_scene->RefreshGeometry();
        m_scene->update();
    }
    const auto vs = m_scene != nullptr ? m_scene->views() : QList<QGraphicsView*>();
    for (QGraphicsView* v : vs)
        v->resetCachedContent();       // 丢掉 CacheBackground 的背景位图
}

void SfcEditor::changeEvent(QEvent* ev)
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

// 未声明变量标注：转换条件文本底下画红色波浪下划线
void SfcEditor::SetMarkedElements(const QStringList& elementIds)
{
    QSet<QString> keys;
    for (const QString& n : elementIds) {
        const QString t = n.trimmed();
        if (!t.isEmpty()) keys.insert(t);
    }
    if (m_scene != nullptr) m_scene->setMarkedElements(keys);
}

void SfcEditor::SetUndeclaredNames(const QStringList& names)

{
    QSet<QString> lower;
    for (const QString& n : names) {
        const QString t = n.trimmed();
        if (!t.isEmpty()) lower.insert(t.toLower());
    }
    if (m_scene != nullptr) m_scene->setUndeclaredNames(lower);
}

void SfcEditor::SetAncestorStepNames(const QStringList& names)
{
    if (m_scene != nullptr) m_scene->setAncestorStepNames(names);
}

void SfcEditor::SetScopedOperandWords(const QStringList& local, const QStringList& global)
{
    if (m_scene != nullptr) m_scene->setScopedOperandWords(local, global);
}

// 动作体/内联体的未声明扫描：把主窗口的 VarScope 扫描器塞给场景，对话框里的
// 编辑框就能像 ST 页一样边打字边画红线（此前动作体完全没有标注，写错名要等 F7）
void SfcEditor::SetBodyScanner(SfcScene::BodyScanner scan)
{
    if (m_scene != nullptr) m_scene->setBodyScanner(std::move(scan));
}

// 属性提交的校验闸门转交给场景（判据在宿主那侧：与编译期同一张符号表）
void SfcEditor::SetNameGate(SfcScene::NameGate gate)
{
    if (m_scene != nullptr) m_scene->setNameGate(std::move(gate));
}

// 在线监视：当前激活步点亮
void SfcEditor::SetLiveSteps(const QSet<QString>& lowerStepNames)
{
    if (m_scene != nullptr) m_scene->setLiveSteps(lowerStepNames);
}

void SfcEditor::SetLiveStepTimes(const QMap<QString, QString>& lowerNameToText)
{
    if (m_scene != nullptr) m_scene->setLiveStepTimes(lowerNameToText);
}

void SfcEditor::SetLiveTransitions(const QSet<QString>& ids)
{
    if (m_scene != nullptr) m_scene->setLiveTransitions(ids);
}

void SfcEditor::SetOnlineActive(bool on)
{
    if (m_scene != nullptr) m_scene->setOnlineActive(on);
}

// F7 诊断定位到画布元素（SFC 没有行号，诊断带的是步/转换的元素 id）
void SfcEditor::HighlightElement(const QString& elementId)
{
    if (m_scene != nullptr) m_scene->HighlightElement(elementId);
}

void SfcEditor::LoadFrom(const ladderapp::SfcChart& c)
{
    m_scene->LoadChart(c);
    if (!m_loadingSnap) {
        // External load (tab opened / project switched): heal a chart that has
        // steps but no initial step - the compiler rejects it outright, and old
        // files or hand-edited JSON commonly miss the flag. Undo/redo replay
        // (m_loadingSnap) must restore snapshots verbatim instead.
        if (m_scene->EnsureInitialStep()) {
            // The heal changed the in-memory chart vs. the file: let the host dirty
            // the tab so the fix can be saved. Deferred, because the host attaches
            // its contentChanged listener only after this load call returns.
            QMetaObject::invokeMethod(this, [this] { emit contentChanged(); },
                                      Qt::QueuedConnection);
        }
    }
    // 初始视口对准内容（否则图元偏在画布一角需手动滚动）
    if (!m_scene->views().isEmpty() && !m_scene->itemsBoundingRect().isNull())
        m_scene->views().first()->centerOn(m_scene->itemsBoundingRect().center());
    if (!m_loadingSnap) {
        // 外部装载（打开页签/换工程）：重置撤销历史
        m_undoStack.Reset(Snapshot());
    }
}

ladderapp::SfcChart SfcEditor::Chart() const
{
    return m_scene->Chart();
}

// 在线点灯的轻量入口：只按图元顺序回转换 id，不构造 SfcChart。
// 30ms 一拍的监视帧如果走 Chart()，每个步要取 8 个字符串字段、每个转换要取
// 条件/前后继/语言/注释并全部 toStdString —— 图大一点就是每帧一次整图深拷贝，
// 而调用方真正要的只是"第 idx 个转换的 id"。
QStringList SfcEditor::TransitionIds() const
{
    return m_scene != nullptr ? m_scene->TransitionIds() : QStringList();
}

QStringList SfcScene::TransitionIds() const
{
    QStringList ids;
    ids.reserve(m_transitions.size());
    for (SfcTransitionItem* t : m_transitions) {
        if (t != nullptr) ids.append(t->id());
    }
    return ids;
}

// 一帧监控快照 -> 三张在线表（一次扫描）。槽名契约来自 SfcCompiler：
//   激活步   $sfc_<pou>_x_<步名>
//   步时间   $sfc_<pou>_t_<步名>
//   转换真值 sfc_<pou>_t<下标>（没有前导 $，与上两条不同，别手滑统一）
// 子图槽名形如 sfc_<pou>_M0_t0 / $sfc_<pou>_m0_x_<步>：转换要求前缀后面全是十进制
// 数字，步/时间锚在 pou 名后的 _x_/_t_ 上 —— 与旧 LiveSfcTransitions/LiveSfcStepTimes
// 同一个判据，只是合并成一遍。
QString SfcScene::MacroSuffixFor(const SfcStepItem* item) const
{
    if (item == nullptr || !item->isMacro()) return QString();
    int childSeq = 0;
    for (SfcStepItem* s : m_steps) {
        if (s == nullptr || !s->isMacro()) continue;
        if (s == item) return QStringLiteral("_M%1").arg(childSeq);
        ++childSeq;
    }
    return QString();
}

SfcEditor::LiveFrame SfcEditor::BuildLiveFrame(
    const QString& pouName, const std::map<std::string, long long>& values,
    const QStringList& transitionIds, const QString& macroSuffix)
{
    LiveFrame out;
    if (pouName.isEmpty() || values.empty()) return out;
    const QString unitPre = pouName.toLower() + macroSuffix.toLower();
    const QString base = QStringLiteral("$sfc_") + unitPre;
    const QString stepPrefix = base + QStringLiteral("_x_");
    const QString timePrefix = base + QStringLiteral("_t_");
    const QString transPrefix = QStringLiteral("sfc_") + unitPre +
                                QStringLiteral("_t");

    // 时间槽按名字排在 _x_ 之前（'t' < 'x'），一遍扫不完"先知道激活步"——
    // 先把候选收下，扫完再按激活步过滤（那次只走时间槽，不碰全量变量）。
    for (const auto& v : values) {
        const QString k = QString::fromStdString(v.first).toLower();
        if (k.startsWith(stepPrefix)) {
            if (v.second != 0) out.steps.insert(k.mid(stepPrefix.size()));
            continue;
        }
        if (k.startsWith(timePrefix)) {
            if (v.second > 0)
                out.stepTimes.insert(k.mid(timePrefix.size()),
                                     QStringLiteral("T#%1ms").arg(v.second));
            continue;
        }
        if (k.startsWith(transPrefix)) {
            if (v.second == 0) continue;
            const QString idxText = k.mid(transPrefix.size());
            if (idxText.isEmpty()) continue;
            bool allDigits = true;
            for (const QChar c : idxText) {
                if (c < QLatin1Char('0') || c > QLatin1Char('9')) { allDigits = false; break; }
            }
            if (!allDigits) continue;   // 其它子图/内部槽
            bool ok = false;
            const int idx = idxText.toInt(&ok);
            if (!ok || idx < 0 || idx >= transitionIds.size()) continue;
            out.transitions.insert(transitionIds.at(idx));
        }
    }
    for (auto it = out.stepTimes.begin(); it != out.stepTimes.end();) {
        if (!out.steps.contains(it.key())) it = out.stepTimes.erase(it);
        else ++it;
    }
    return out;
}

void SfcEditor::UpdateLiveValues(const QString& pouName,
                                 const std::map<std::string, long long>& values,
                                 bool onlineActive)
{
    m_lastLivePou = pouName;
    m_lastLiveValues = values;
    m_lastOnlineActive = onlineActive;
    LiveFrame frame;
    if (onlineActive && !values.empty())
        frame = BuildLiveFrame(pouName, values, TransitionIds(), m_macroPrefix);
    SetLiveSteps(frame.steps);
    SetOnlineActive(onlineActive);
    SetLiveStepTimes(frame.stepTimes);
    SetLiveTransitions(frame.transitions);
    if (m_liveSubEditor != nullptr)
        m_liveSubEditor->UpdateLiveValues(pouName, values, onlineActive);
}

void SfcEditor::OpenLiveMacroSubchart(const QString& stepName,
                                      const ladderapp::SfcChart& subchart,
                                      const QString& macroSuffix)
{
    if (subchart.steps.empty() || macroSuffix.isEmpty()) return;
    if (m_liveSubEditor != nullptr) {
        if (QWidget* w = m_liveSubEditor->window()) w->close();
        m_liveSubEditor = nullptr;
    }
    auto* dlg = new QDialog(this);
    dlg->setAttribute(Qt::WA_DeleteOnClose, true);
    dlg->setWindowTitle(tr("宏步「%1」子图（在线监视）").arg(stepName));
    dlg->resize(760, 520);
    auto* lay = new QVBoxLayout(dlg);
    auto* subEd = new SfcEditor(dlg, /*subchartMode=*/true);
    subEd->m_macroPrefix = m_macroPrefix + macroSuffix;
    subEd->LoadFrom(subchart);
    subEd->SetEditLocked(true);
    lay->addWidget(subEd, 1);
    auto* bb = new QDialogButtonBox(QDialogButtonBox::Close, dlg);
    connect(bb, &QDialogButtonBox::rejected, dlg, &QDialog::close);
    lay->addWidget(bb);
    m_liveSubEditor = subEd;
    m_liveSubSuffix = subEd->m_macroPrefix;
    if (m_lastOnlineActive && !m_lastLivePou.isEmpty())
        subEd->UpdateLiveValues(m_lastLivePou, m_lastLiveValues, m_lastOnlineActive);
    dlg->show();
}

//-----------------------------------------------------------------------------
// Whole-canvas render for export/print. Bounds = the items bounding rect (the
// drawing itself, not the 4000x4000 scene rect whose margin would dwarf it),
// padded so the grid frame around the content stays visible. Rendered at 2x:
// print/PDF output lands near 300 dpi and a screen-resolution bitmap upscaled
// to page width would be mush. Very large charts fall back to 1x so the pixel
// allocation stays sane. Empty chart -> null pixmap (caller reports it).
//-----------------------------------------------------------------------------
// ---- 打印/导出用的整幅渲染（宏步递归展开，见下面 RenderFullCanvas 的说明）----
namespace {

struct SfcPrintPage {
    QImage img;
    QRectF src;            // 场景坐标下这张图的取景矩形
    double scale = 1.0;
    QString title;         // 只有宏步子图那一页有（"宏步 Step1"，嵌套再带父链）
    QVector<QRect> keep;   // 这一页自己的保留区（位图坐标，compose 时按 y 偏移搬）
};

// 一张图表渲染成位图。顶层场景与临时子图场景共用这条路径：两处各写一遍映射就会
// 长出"子图的清晰度/取景跟根图不一样"的差。
SfcPrintPage RenderSfcScenePage(SfcScene* sc)
{
    SfcPrintPage pg;
    if (sc == nullptr) return pg;
    QRectF src = sc->itemsBoundingRect();
    if (src.isEmpty()) return pg;
    src.adjust(-24, -24, 24, 24);
    constexpr double kMaxEdge = 8192.0;   // guard against huge allocations
    const double scale =
        (src.width() > kMaxEdge / 2 || src.height() > kMaxEdge / 2) ? 1.0 : 2.0;
    QImage img((src.size() * scale).toSize(), QImage::Format_ARGB32_Premultiplied);
    if (img.isNull()) return pg;
    img.fill(Qt::transparent);
    QPainter p(&img);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::TextAntialiasing, true);
    // Target is src*scale and the image was sized as src*scale - same aspect,
    // so IgnoreAspectRatio maps exactly (no letterboxing maths needed).
    sc->render(&p, QRectF(img.rect()), src, Qt::IgnoreAspectRatio);
    p.end();
    pg.img = img;
    pg.src = src;
    pg.scale = scale;
    pg.keep = ladderapp::SceneKeepOutRects(sc, src, scale);
    return pg;
}

constexpr int kMacroTitleH = 28;      // 宏步标题行（位图像素，含在展开页里）
constexpr int kMacroGap = 16;
constexpr int kMacroDepthCap = 8;     // 子图嵌子图的兜底（画布上不该出现 8 层，防失控）

// 先本层、再逐个宏步把自己的子图接在下面（含递归）。对侧同款：[SE]SFCPrintPainter.cs:46-80
// 的 PrintMacros —— 宏步在打印稿上不能只是一个写着"宏"的框，读图的人要看得见里面。
void AppendSfcPagesWithMacros(SfcScene* sc, const QString& titleChain, int depth,
                              QVector<SfcPrintPage>* out)
{
    if (sc == nullptr || depth > kMacroDepthCap) return;
    SfcPrintPage self = RenderSfcScenePage(sc);
    if (self.img.isNull()) return;
    self.title = titleChain;
    out->push_back(self);
    const ladderapp::SfcChart c = sc->Chart();
    for (const auto& s : c.steps) {
        if (s.subchart.steps.empty()) continue;      // 没子图的普通步不展开
        SfcScene sub;                                // 栈上临时场景，不挂视图
        sub.LoadChart(s.subchart);
        const QString chain =
            titleChain.isEmpty()
                ? QObject::tr("宏步 %1").arg(QString::fromStdString(s.name.empty()
                                                                        ? s.id : s.name))
                : QObject::tr("%1 / 宏步 %2").arg(
                      titleChain, QString::fromStdString(s.name.empty() ? s.id : s.name));
        AppendSfcPagesWithMacros(&sub, chain, depth + 1, out);
    }
}

} // namespace

QPixmap SfcEditor::RenderFullCanvas(QVector<QRect>* keepOut) const
{
    if (m_scene == nullptr)
        return QPixmap();
    QVector<SfcPrintPage> pages;
    AppendSfcPagesWithMacros(m_scene, QString(), 0, &pages);
    if (pages.isEmpty())
        return QPixmap();
    if (keepOut != nullptr) keepOut->clear();   // 逐页追加，先清空调用方传进来的表
    if (pages.size() == 1) {
        // 没有宏步：走回既有那张图，尺寸与保留区与改动前逐字节一致
        const SfcPrintPage& only = pages.first();
        if (keepOut != nullptr) *keepOut = only.keep;
        return QPixmap::fromImage(only.img);
    }
    int w = 0, h = 0;
    for (const auto& p : pages) {
        w = qMax(w, p.img.width());
        h += p.img.height() + (p.title.isEmpty() ? 0 : kMacroTitleH + 4) + kMacroGap;
    }
    QImage big(w, qMax(1, h), QImage::Format_ARGB32_Premultiplied);
    big.fill(Qt::transparent);
    QPainter p(&big);
    QFont titleFont = p.font();
    titleFont.setBold(true);
    int y = 0;
    for (const auto& pg : pages) {
        if (!pg.title.isEmpty()) {
            p.setFont(titleFont);
            p.setPen(QColor(0x33, 0x33, 0x33));
            p.drawText(QRect(0, y, w, kMacroTitleH),
                       Qt::AlignLeft | Qt::AlignVCenter, pg.title);
            y += kMacroTitleH + 4;
        }
        p.drawImage(0, y, pg.img);
        if (keepOut != nullptr)
            for (const QRect& r : pg.keep) keepOut->append(r.translated(0, y));
        y += pg.img.height() + kMacroGap;
    }
    p.end();
    return QPixmap::fromImage(big);
}

nlohmann::json SfcEditor::Snapshot() const
{
    return ladderapp::SfcToJson(m_scene->Chart());
}

void SfcEditor::RecordSnapshot()
{
    if (m_loadingSnap)
        return;
    m_undoStack.Record(Snapshot());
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
    if (m_editLocked) return;   // 撤销/重做也是改图：在线态回退会把下载过的图改乱
    nlohmann::json snap;
    if (!m_undoStack.Undo(snap)) return;
    ApplySnapshot(snap);
}

void SfcEditor::Redo()
{
    if (m_editLocked) return;
    nlohmann::json snap;
    if (!m_undoStack.Redo(snap)) return;
    ApplySnapshot(snap);
}

void SfcEditor::DeleteSelected()
{
    if (m_editLocked) return;
    m_scene->DeleteSelected();
}

// ---- Canvas clipboard ----
//
// In-process buffer (same reasoning as FBD's: a sub-graph would need a MIME
// convention for QClipboard while in-project paste is the whole use case).
// N6：进程内跨 POU 共享剪贴板（同一语言族各 SFC 页签共用，支持 POU A 复制 -> POU B 粘贴）
static SfcChart& SharedSfcClipboard()
{
    static SfcChart clip;
    return clip;
}
static QPointF& SharedSfcClipMinPos()
{
    static QPointF pt;
    return pt;
}

void SfcEditor::CopySelection()
{
    QPointF minPos;
    SfcChart& clip = SharedSfcClipboard();
    clip = SfcChart();
    if (m_scene->CollectSelection(&clip, &minPos))
        SharedSfcClipMinPos() = minPos;
    m_clipboard = clip;
    m_clipMinPos = SharedSfcClipMinPos();
    emit clipboardChanged();
}

void SfcEditor::CutSelection()
{
    if (m_editLocked) return;   // cut = copy + delete: online keeps copy only
    QPointF minPos;
    SfcChart& clip = SharedSfcClipboard();
    clip = SfcChart();
    if (m_scene->CollectSelection(&clip, &minPos)) {
        SharedSfcClipMinPos() = minPos;
        m_scene->DeleteSelected();   // transitions ride along (cascade delete)
    }
    m_clipboard = clip;
    m_clipMinPos = SharedSfcClipMinPos();
    emit clipboardChanged();
}

void SfcEditor::PasteSelection()
{
    if (m_editLocked) return;
    const SfcChart& clip = SharedSfcClipboard();
    if (clip.steps.empty()) return;
    // Drop point: view centre (the clip lands aligned by its top-left corner,
    // same convention as FBD). Pasted items end up selected for follow-up work.
    QPointF dropAt = SharedSfcClipMinPos();
    if (m_view != nullptr)
        dropAt = m_view->mapToScene(m_view->viewport()->rect().center());
    m_scene->PasteSubGraph(clip, dropAt);
}

void SfcEditor::PasteSelectionAt(const QPointF& scenePos)
{
    if (m_editLocked) return;
    const SfcChart& clip = SharedSfcClipboard();
    if (clip.steps.empty()) return;
    m_scene->PasteSubGraph(clip, scenePos);
}

bool SfcEditor::HasClipboard() const { return !SharedSfcClipboard().steps.empty(); }
