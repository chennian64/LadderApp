// CFC 画布编辑器实现。结构与观感的对齐依据见 CfcEditor.h 头注释。
#include "CfcEditor.h"

#include <QApplication>
#include <QColorDialog>
#include <QComboBox>
#include <QContextMenuEvent>
#include <QCursor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDropEvent>        // 工具箱拖放（DragEnter/DragMove/Drop 的公共基类）
#include <QFormLayout>
#include <QGraphicsSceneMouseEvent>
#include <QGraphicsView>
#include <QHBoxLayout>
#include <QLabel>         // 参数对话框的说明行
#include <QKeyEvent>
#include <QInputDialog>
#include <QLineEdit>
#include <QLineF>          // 自动连线：引脚间距用 QLineF::length
#include <QMenu>
#include <QMessageBox>     // 置前/置后改发射序的确认框
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QScrollBar>
#include <QSet>
#include <QSpinBox>
#include <QStyleOptionGraphicsItem>
#include <QTableWidget>
#include <QToolButton>
#include <QToolTip>
#include <QTransform>
#include <QVBoxLayout>
#include <QWheelEvent>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <map>           // 参数对话框：行身份 -> 参数对象（Qt6 的 const QHash 迭代只给键，别踩）

#include "ladderapp/iec/CfcCompiler.hpp"

#include "EditorSettings.h"   // 共享画布配色角色表（与 FBD/SFC 同一份用户配置）
#include "SceneKeepOut.h"     // 打印分幅的保留区矩形（RenderFullCanvas）
#include "ToolboxWidget.h"    // ToolboxWidget::DragMime（拖放载荷类型，全树一处定义）

namespace Canvas = ladderapp::EditorSettings::Canvas;   // 表在 ladderapp::EditorSettings 里

using ladderapp::cfc::Kind;
using ladderapp::CfcConnection;
using ladderapp::CfcRoutingPath;
namespace cfc = ladderapp::cfc;   // 元件种类在本文件里两种写法都用（Kind::X 与 cfc::X），
                                  // 别名为后者成立，免得把同一份判定抄两遍

namespace {

// 图元字体可能被子类覆写，但尺寸算法必须与 paint 用的是同一份 —— 两处各取一遍
// 就会长出"框按 A 字号算、字按 B 字号画"的溢出。统一走字体应用默认值。
QFont CanvasFont() { return QApplication::font(); }

// ---- 几何：按 2026-10-14 实机参考图量出来的逻辑像素定 ----
// artifacts/shots/codesys-cfc-reference-2026-10-14.png（2067×1341，Windows 150% ⇒ 逻辑px = 图上px ÷ 1.5）
//   输入/输出元件 62×14、FB 实例盒 124×44（含顶行）、引脚行 ≈15、线厚 ≈1.3
constexpr double kPinLen = 8.0;    // 引脚桩长
constexpr double kLineH = 15.0;    // 一行引脚的高度（实机 ≈15）
constexpr double kTitleH = 15.0;   // 盒内顶行：类型名（实机 RS 那一行）
constexpr double kPad = 2.0;       // 边框内边距
constexpr double kIoH = 14.0;      // 输入/输出元件的高度
constexpr double kPinR = 4.0;      // 引脚命中半径
constexpr double kInstH = 14.0;    // 实例名画在框外上方，占这么多高度
constexpr double kBadgeW = 16.0;   // 执行次序徽标（实机 ≈17×16）
constexpr double kBadgeH = 14.0;

// ---- 配色：共享角色走 Canvas 表（与 FBD 同一份用户配置），只有 CFC 专属的几个
// 语义色是量出来的，且深浅主题各一份 —— 把 CODESYS 浅色主题的 RGB 硬搬进深色主题
// 会糊成一片，所以每个都配一个暗色变体。
bool DarkCanvas()
{
    return QGuiApplication::palette().color(QPalette::Window).lightness() < 128;
}

QColor IoBodyColor()        // 输入/输出元件：实机 #E2EAF7
{
    return DarkCanvas() ? QColor(0x2A, 0x33, 0x45) : QColor(0xE2, 0xEA, 0xF7);
}
QColor InstanceBodyColor()  // FB 实例盒：实机 #F7E2EA（与普通运算块区分）
{
    return DarkCanvas() ? QColor(0x3A, 0x28, 0x31) : QColor(0xF7, 0xE2, 0xEA);
}
QColor InstanceBorderColor()  // 实机 #7B2244
{
    return DarkCanvas() ? QColor(0xC8, 0x6A, 0x86) : QColor(0x7B, 0x22, 0x44);
}
QColor OrderBadgeBody()     // 徽标底：实机 #EAF7E2
{
    return DarkCanvas() ? QColor(0x27, 0x3A, 0x27) : QColor(0xEA, 0xF7, 0xE2);
}
QColor OrderBadgeInk()      // 徽标字与框：实机 #2B7E2B
{
    return DarkCanvas() ? QColor(0x8F, 0xD0, 0x8F) : QColor(0x2B, 0x7E, 0x2B);
}

// 连线按数据类型着色的调色板（P8）。深浅主题各一份 —— 把浅色主题的 RGB 硬搬进深色
// 主题会糊成一片（与 IoBodyColor 同一理由）。档位见 ladderapp::CfcColorSlot；
// 返回无效 QColor = "不着色"（默认档）。
QColor WireSlotColor(int slot)
{
    const bool dark = DarkCanvas();
    switch (slot) {
    case ladderapp::CfcColorBool:        return dark ? QColor(0xD8, 0xD8, 0xD8) : QColor(0x2B, 0x2B, 0x2B);
    case ladderapp::CfcColorBitStr:      return dark ? QColor(0xC0, 0x8A, 0xD8) : QColor(0x7A, 0x3F, 0xA0);
    case ladderapp::CfcColorIntSigned:   return dark ? QColor(0x6F, 0xA8, 0xE0) : QColor(0x1F, 0x5F, 0xA8);
    case ladderapp::CfcColorIntUnsigned: return dark ? QColor(0x5F, 0xC8, 0xC8) : QColor(0x0F, 0x7A, 0x7A);
    case ladderapp::CfcColorReal:        return dark ? QColor(0xE0, 0x80, 0x80) : QColor(0xC0, 0x39, 0x2B);
    case ladderapp::CfcColorString:      return dark ? QColor(0x7F, 0xC8, 0x8A) : QColor(0x2E, 0x7D, 0x32);
    case ladderapp::CfcColorTime:        return dark ? QColor(0xD8, 0xB8, 0x6A) : QColor(0x8D, 0x6E, 0x24);
    case ladderapp::CfcColorOther:       return dark ? QColor(0xA0, 0xA0, 0xA0) : QColor(0x6A, 0x6A, 0x6A);
    default:                             return QColor();   // 默认档：不换色
    }
}

// 块名所在的文本槽（下标约定见 CfcModel.hpp：[输入标签][输出标签][块名][实例名]）
size_t NameSlotOf(const CfcElement& e) { return e.inputs.size() + e.outputs.size(); }

double Snap(double v)
{
    return std::round(v / CfcScene::Step()) * CfcScene::Step();
}

// 元件尺寸：由内容与字体决定，**渲染与连线端点共用这一份算法**。
// 两处各算一遍就会长出"线连在框中间、字画在框外面"的错位。
QSizeF ElementSize(const CfcElement& e, const QFontMetricsF& fm)
{
    const int rows = static_cast<int>(std::max<size_t>(1, std::max(e.inputs.size(),
                                                                   e.outputs.size())));
    // 左右两侧的标签各占一半宽度（实机 RS 盒：左边 SET/RESET1、右边 Q1，
    // 中间还要留出边框与桩的余量），所以宽度按"两侧最宽之和"算而不是取最大
    double left = 0.0, right = 0.0;
    auto widen = [&](double& slot, const QString& s) {
        if (s.isEmpty()) return;
        slot = std::max(slot, static_cast<double>(fm.horizontalAdvance(s)));
    };
    switch (e.kind) {
    case Kind::Box:
        widen(left, QString::fromStdString(e.name()));
        widen(right, QString::fromStdString(e.instance()));
        for (size_t i = 0; i < e.inputs.size(); ++i)
            widen(left, QString::fromStdString(e.inputText(i)));
        for (size_t j = 0; j < e.outputs.size(); ++j)
            widen(right, QString::fromStdString(e.outputText(j)));
        return QSizeF(std::max(62.0, left + right + 40.0),
                      kTitleH + rows * kLineH + 2 * kPad);
    case Kind::Input:
    case Kind::Output:
        widen(left, QString::fromStdString(e.name()));
        return QSizeF(std::max(62.0, left + 16.0), kIoH);
    case Kind::SourceMark:
    case Kind::SinkMark: {
        const QString nm = e.texts.empty() ? QString() : QString::fromStdString(e.texts[0].text);
        return QSizeF(std::max(56.0, fm.horizontalAdvance(nm) + 22.0), 24.0);
    }
    case Kind::Comment: {
        const QString t = e.texts.empty() ? QString() : QString::fromStdString(e.texts[0].text);
        return QSizeF(std::max(120.0, fm.horizontalAdvance(t) + 12.0),
                      std::max(28.0, fm.lineSpacing() + 12.0));
    }
    case Kind::Page:
        // **页的幅面是存档值，不由内容派生**：对侧也是这个口径
        // （[CO]CFCImplementationObject.cs:15-28 的 AutoSizeCanvas/CanvasWidth/CanvasHeight，
        // 以及 [CE]EditPageSizeDialog / EditWorkingSheetDialog 的"自动更新 vs 显式幅面"）。
        // 按内容派生的话，用户把页缩小的那一刻就会被重算回去，越界永远判不出来。
        return (e.w > 0 && e.h > 0) ? QSizeF(e.w, e.h) : QSizeF(360.0, 240.0);
    default: {
        // 选择器/构造器/跳转/标签/返回按盒画：宽度至少容得下它自己的名字
        widen(left, QString::fromStdString(e.name()));
        return QSizeF(std::max(62.0, left + right + 40.0),
                      kTitleH + rows * kLineH + 2 * kPad);
    }
    }
}

// 新建元件并分配全部 id（元件/引脚/文本），保证"引脚与文本都有全局唯一 id"
// 这条不变式 —— 连线按引脚 id 存、引用按文本 id 定位，缺一个 id 就都指不到。
CfcElement NewElement(CfcGraph& g, Kind k, int ins, int outs, const QString& name)
{
    CfcElement e;
    e.kind = k;
    e.kindStr = ladderapp::cfc::KindName(k);
    e.id = g.AllocId();
    for (int i = 0; i < ins; ++i) e.AppendInput();
    for (int i = 0; i < outs; ++i) e.AppendOutput();
    for (auto& p : e.inputs) p.id = g.AllocId();
    for (auto& p : e.outputs) p.id = g.AllocId();
    e.EnsureTextSlots();        // 先补齐名/实例两槽，再统一发号（否则没引脚的元件发不到号）
    for (auto& t : e.texts) if (t.id < 0) t.id = g.AllocId();
    if (!name.isEmpty()) {
        // 连接标号的名字就落在它唯一的那个引脚标签槽上（texts[0]，与对侧
        // [CO]CFCSinkConnectionMark.cs:94-104 的 Name = Text.Text 同一位置）；
        // 其余元件（含没有引脚的注释/页/标签）都写"块名"槽。
        if ((k == Kind::SourceMark || k == Kind::SinkMark) && !e.texts.empty())
            e.texts[0].text = name.toStdString();
        else
            e.setName(name.toStdString());
    }
    return e;
}

} // namespace

// ============================ CfcElementItem ============================

CfcElementItem::CfcElementItem(CfcScene* scene, long elementId)
    : m_scene(scene), m_id(elementId)
{
    setFlag(ItemIsSelectable, true);
    setFlag(ItemIsMovable, scene == nullptr || !scene->Locked());
    setFlag(ItemSendsGeometryChanges, true);
    if (scene) {
        if (const CfcElement* e = scene->element(elementId)) {
            setPos(e->x, e->y);
            if (e->kind == Kind::Page) setZValue(-10);   // 页框永远在元件下面
        }
    }
}

QSizeF CfcElementItem::contentSize() const
{
    const CfcElement* e = m_scene ? m_scene->element(m_id) : nullptr;
    if (e == nullptr) return QSizeF(60, 30);
    return ElementSize(*e, QFontMetricsF(CanvasFont()));
}

void CfcElementItem::RefreshGeometry()
{
    prepareGeometryChange();
    update();
}

// ---- 在线监视角标（纯显示）----
// 角标画在边框外，所以几何要跟着"有没有角标"变：否则会被裁掉或点不到。
void CfcElementItem::setLive(const QString& text)
{
    if (m_live == text) return;
    prepareGeometryChange();
    m_live = text;
    update();
}

void CfcElementItem::setForceMark(bool forced, const QString& prepared)
{
    if (m_forced == forced && m_prepared == prepared) return;
    prepareGeometryChange();
    m_forced = forced;
    m_prepared = prepared;
    update();
}

void CfcElementItem::setBreakpointState(int state)
{
    if (m_bp == state) return;
    prepareGeometryChange();
    m_bp = state;
    update();
}

QRectF CfcElementItem::boundingRect() const
{
    const QSizeF s = contentSize();
    const CfcElement* e = m_scene ? m_scene->element(m_id) : nullptr;
    // 上方要留实例名（画在框外）与徽标（压在右上角外侧）的位置，
    // 少留一点就会出现"字画得出来、点不到/被裁掉"的怪事
    const bool hasInst = e && !e->instance().empty();
    const double top = 4.0 + (hasInst ? kInstH + 2.0 : 0.0) + kBadgeH * 0.5 +
                       ((m_forced || m_bp != 0) ? 14.0 : 0.0);   // F 角标/断点点画在框外上方
    const double side = kPinLen + 6.0;
    // 在线角标也要留位：值芯片在右侧（宽度随文本变），F 角标在左上
    double chip = 0.0;
    if (!m_live.isEmpty() || !m_prepared.isEmpty()) {
        const QFontMetricsF fm(CanvasFont());
        chip = 8.0;
        if (!m_live.isEmpty()) chip += fm.horizontalAdvance(m_live) + 8.0;
        if (!m_prepared.isEmpty())
            chip += fm.horizontalAdvance(QStringLiteral("<%1>").arg(m_prepared)) + 10.0;
    }
    const double left = side + (m_forced ? 14.0 : 0.0);
    return QRectF(-left, -top, s.width() + left + side + chip + kBadgeW * 0.5,
                  s.height() + top + 4.0);
}

QPainterPath CfcElementItem::shape() const
{
    QPainterPath p;
    p.addRect(boundingRect());
    return p;
}

// 盒状元件（有类型名顶行）的引脚行起点：实机 RS 盒就是"顶行 + 每脚一行"
bool HasTitleRow(const CfcElement& e)
{
    switch (e.kind) {
    case Kind::Box: case Kind::Selector: case Kind::Composer:
    case Kind::Jump: case Kind::Return: case Kind::Label:
        return true;
    default:
        return false;
    }
}

QPointF CfcElementItem::inputPinPos(int i) const
{
    const CfcElement* e = m_scene ? m_scene->element(m_id) : nullptr;
    const QSizeF s = contentSize();
    if (e == nullptr || !HasTitleRow(*e)) return QPointF(0, s.height() / 2.0);
    return QPointF(0, kPad + kTitleH + (i + 0.5) * kLineH);
}

QPointF CfcElementItem::outputPinPos(int j) const
{
    const CfcElement* e = m_scene ? m_scene->element(m_id) : nullptr;
    const QSizeF s = contentSize();
    if (e == nullptr || !HasTitleRow(*e)) return QPointF(s.width(), s.height() / 2.0);
    return QPointF(s.width(), kPad + kTitleH + (j + 0.5) * kLineH);
}

int CfcElementItem::inputPinAt(const QPointF& local) const
{
    const CfcElement* e = m_scene ? m_scene->element(m_id) : nullptr;
    if (e == nullptr) return -1;
    for (size_t i = 0; i < e->inputs.size(); ++i) {
        const QPointF p = inputPinPos(static_cast<int>(i));
        if (std::abs(local.x() - p.x()) <= kPinR + 2 && std::abs(local.y() - p.y()) <= kLineH / 2)
            return static_cast<int>(i);
    }
    return -1;
}

int CfcElementItem::outputPinAt(const QPointF& local) const
{
    const CfcElement* e = m_scene ? m_scene->element(m_id) : nullptr;
    if (e == nullptr) return -1;
    for (size_t j = 0; j < e->outputs.size(); ++j) {
        const QPointF p = outputPinPos(static_cast<int>(j));
        if (std::abs(local.x() - p.x()) <= kPinR + 2 && std::abs(local.y() - p.y()) <= kLineH / 2)
            return static_cast<int>(j);
    }
    return -1;
}

int CfcElementItem::textSlotAt(const QPointF& local) const
{
    const CfcElement* e = m_scene ? m_scene->element(m_id) : nullptr;
    if (e == nullptr) return -1;
    const QRectF r = QRectF(QPointF(0, 0), contentSize());
    if (e->kind == Kind::Page) {
        // 页有两个文本：页名在上边带、说明在下一行（paint 用的是同一套 y 值），
        // 命中判定跟着画的位置走，否则点说明却改到页名
        return local.y() < 20.0 ? 0 : 1;
    }
    if (e->kind == Kind::Comment ||
        e->kind == Kind::SourceMark || e->kind == Kind::SinkMark)
        return 0;                                   // 只有一个可编辑文本
    if (e->kind == Kind::Input || e->kind == Kind::Output)
        return r.contains(local) ? static_cast<int>(NameSlotOf(*e)) : -1;
    // Box 顶部框外的实例名格（y < 0）：在 r.contains 检查之前判，否则点不到实例名
    if (e->kind == Kind::Box &&
        (!e->instance().empty() || e->kindOfCall == ladderapp::cfc::KocInstance ||
         e->kindOfCall == ladderapp::cfc::KocQualifiedInstance)) {
        const QRectF instR(-16, -kInstH - 1, r.width() + 32, kInstH);
        if (instR.contains(local))
            return static_cast<int>(NameSlotOf(*e) + 1);
    }
    if (!r.contains(local)) return -1;
    for (size_t i = 0; i < e->inputs.size(); ++i) {
        const QPointF p = inputPinPos(static_cast<int>(i));
        if (std::abs(local.y() - p.y()) <= kLineH / 2 && local.x() < contentSize().width() / 2.0)
            return static_cast<int>(i);
    }
    for (size_t j = 0; j < e->outputs.size(); ++j) {
        const QPointF p = outputPinPos(static_cast<int>(j));
        if (std::abs(local.y() - p.y()) <= kLineH / 2 && local.x() >= contentSize().width() / 2.0)
            return static_cast<int>(e->inputs.size() + j);
    }
    if (e->kind == Kind::Box) {
        const QRectF titleR(2, kPad, r.width() - 4, kTitleH);
        return titleR.contains(local) ? static_cast<int>(NameSlotOf(*e)) : -1;
    }
    return static_cast<int>(NameSlotOf(*e));
}

QRectF CfcElementItem::textSlotRect(int slot) const
{
    const CfcElement* e = m_scene ? m_scene->element(m_id) : nullptr;
    if (e == nullptr) return QRectF();
    const QSizeF s = contentSize();
    if (slot < static_cast<int>(e->inputs.size())) {
        const QPointF p = inputPinPos(slot);
        return QRectF(p.x() + 3, p.y() - kLineH / 2, s.width() / 2.0, kLineH);
    }
    if (slot < static_cast<int>(e->inputs.size() + e->outputs.size())) {
        const int j = slot - static_cast<int>(e->inputs.size());
        const QPointF p = outputPinPos(j);
        return QRectF(p.x() - s.width() / 2.0 - 3, p.y() - kLineH / 2, s.width() / 2.0, kLineH);
    }
    if (e->kind == Kind::Page) {
        // 与 textSlotAt 用同一套分带，两个文本各有自己的编辑框位置
        const double y = slot == 0 ? 2.0 : 18.0;
        return QRectF(4, y, s.width() - 8, 16);
    }
    if (e->kind == Kind::Comment ||
        e->kind == Kind::SourceMark || e->kind == Kind::SinkMark)
        return QRectF(QPointF(0, 0), s);
    if (e->kind == Kind::Box) {
        if (slot == static_cast<int>(NameSlotOf(*e) + 1))
            return QRectF(-16, -kInstH - 1, s.width() + 32, kInstH);
        return QRectF(2, kPad, s.width() - 4, kTitleH);
    }
    return QRectF(4, s.height() / 2.0 - kLineH / 2, s.width() - 8, kLineH);
}

void CfcElementItem::paint(QPainter* p, const QStyleOptionGraphicsItem* opt, QWidget*)
{
    const CfcElement* e = m_scene ? m_scene->element(m_id) : nullptr;
    if (e == nullptr) return;
    const QSizeF s = contentSize();
    const bool sel = opt->state & QStyle::State_Selected;
    p->setRenderHint(QPainter::Antialiasing, true);

    // 边框/文字走共享角色表（用户在选项里改一次，三张画布一起变），
    // 只有选中色是交互态、不属配色表
    QColor pen = Canvas::Color(Canvas::Fbd, Canvas::FbdText);
    if (sel) pen = QColor(0x50, 0xAA, 0xFF);
    p->setPen(QPen(pen, 1.0));
    p->setBrush(Qt::NoBrush);

    switch (e->kind) {
    case Kind::Page: {
        // 越界页画红框：判据在模型侧（CfcElementsOutsidePage），这里只投影。
        // 对侧把这条拦在"编辑工作表"对话框的保存动作上（[CE]EditWorkingSheetDialog.cs:91-194），
        // 画布先画出来，用户才看得懂对话框为什么不让存。
        QColor pagePen = pen;
        if (m_scene && m_scene->pageHasOutOfBounds(m_id)) pagePen = QColor(220, 90, 90);
        p->setPen(QPen(pagePen, 1.0, Qt::DashLine));
        p->drawRect(QRectF(QPointF(0, 0), s));
        p->drawText(QRectF(6, 4, s.width() - 12, 16), Qt::AlignLeft | Qt::AlignVCenter,
                    QString::fromStdString(e->texts.empty() ? std::string() : e->texts[0].text));
        if (e->texts.size() > 1)
            p->drawText(QRectF(6, 20, s.width() - 12, 16), Qt::AlignLeft | Qt::AlignVCenter,
                        QString::fromStdString(e->texts[1].text));
        return;
    }
    case Kind::Comment: {
        const bool dark = DarkCanvas();
        p->setBrush(dark ? QColor(40, 40, 46) : QColor(248, 246, 224));
        p->drawRect(QRectF(QPointF(0, 0), s));
        p->drawText(QRectF(QPointF(0, 0), s).adjusted(4, 2, -4, -2),
                    Qt::TextWordWrap | Qt::AlignLeft | Qt::AlignTop,
                    e->texts.empty() ? QString() : QString::fromStdString(e->texts[0].text));
        return;
    }
    case Kind::SourceMark:
    case Kind::SinkMark: {
        // 虚线多边形（对侧是虚线七边形 + 填充：[CE]CFCSourceConnectionMarkCell.cs:82-99）
        QPolygonF poly;
        const double w = s.width(), h = s.height();
        poly << QPointF(0, h / 2) << QPointF(w * 0.18, 0) << QPointF(w * 0.82, 0)
             << QPointF(w, h / 2) << QPointF(w * 0.82, h) << QPointF(w * 0.18, h)
             << QPointF(0, h / 2);
        const bool dark = DarkCanvas();
        p->setPen(QPen(pen, 1.0, Qt::DashLine));
        p->setBrush(dark ? QColor(36, 44, 56) : QColor(232, 240, 252));
        p->drawPolygon(poly);
        p->setPen(pen);
        p->drawText(QRectF(QPointF(0, 0), s), Qt::AlignCenter,
                    e->texts.empty() ? QStringLiteral("?")
                                     : QString::fromStdString(e->texts[0].text));
        // 源标号画箭头朝内、汇标号朝外，一眼分得清（对侧靠形状，这里靠记号）
        p->drawText(QRectF(w - 14, 0, 14, h), Qt::AlignCenter,
                    e->kind == Kind::SourceMark ? QStringLiteral(">") : QStringLiteral("<"));
        p->setPen(QPen(pen, 1.0));
        p->setBrush(Qt::NoBrush);
        break;
    }
    case Kind::Input: {
        p->setBrush(IoBodyColor());
        p->drawRect(QRectF(QPointF(0, 0), s));
        p->drawText(QRectF(QPointF(0, 0), s).adjusted(4, 0, -4, 0),
                    Qt::AlignLeft | Qt::AlignVCenter, QString::fromStdString(e->name()));
        break;
    }
    case Kind::Output: {
        p->setBrush(IoBodyColor());
        p->drawRect(QRectF(QPointF(0, 0), s));
        p->drawText(QRectF(QPointF(0, 0), s).adjusted(4, 0, -4, 0),
                    Qt::AlignRight | Qt::AlignVCenter, QString::fromStdString(e->name()));
        break;
    }
    default: {   // Box（含 selector/composer/jump 等：按盒画）
        // 实机 FB 实例盒是"粉底 + 深红粗框"，与运算块区分（参考图 #F7E2EA / #7B2244）
        const bool instance = !e->instance().empty();
        p->setPen(QPen(instance ? InstanceBorderColor() : pen, instance ? 2.0 : 1.0));
        p->setBrush(instance ? InstanceBodyColor()
                             : Canvas::Color(Canvas::Fbd, Canvas::FbdBody));
        p->drawRect(QRectF(QPointF(0, 0), s));
        const QString nm = QString::fromStdString(e->name());
        const QString inst = QString::fromStdString(e->instance());
        // 类型名：顶行**粗体**居中（实机 RS 那一行）
        QFont bold = p->font();
        bold.setBold(true);
        p->setFont(bold);
        p->setPen(Canvas::Color(Canvas::Fbd, Canvas::FbdText));
        p->drawText(QRectF(2, kPad, s.width() - 4, kTitleH),
                    Qt::AlignHCenter | Qt::AlignVCenter, nm);
        QFont plain = p->font();
        plain.setBold(false);
        p->setFont(plain);
        // 实例名：画在**框外上方居中**（实机 RS1 就在框顶上，不占框内行）
        if (!inst.isEmpty())
            p->drawText(QRectF(-16, -kInstH - 1, s.width() + 32, kInstH),
                        Qt::AlignHCenter | Qt::AlignVCenter, inst);
        if (e->enEno) {
            p->setPen(QPen(pen, 1.0, Qt::DotLine));
            p->drawLine(QPointF(0, kPad + kTitleH), QPointF(s.width(), kPad + kTitleH));
        }
        break;
    }
    }

    // 引脚桩与标签
    for (size_t i = 0; i < e->inputs.size(); ++i) {
        const QPointF c = inputPinPos(static_cast<int>(i));
        p->drawLine(c, c + QPointF(-kPinLen, 0));
        // IN_OUT 脚画成方头桩：它只占输入侧一脚（对侧 CFCInOutPin 就是这个形状语义），
        // 但视觉上必须与"只读"的输入脚分得清，否则用户不知道这根线会回写变量
        if (e->inputs[i].inOut) {
            p->setBrush(Canvas::Color(Canvas::Fbd, Canvas::FbdText));
            p->drawRect(QRectF(c + QPointF(-kPinLen - 4, -3), QSizeF(6, 6)));
            p->setBrush(Qt::NoBrush);
        }
        if (e->inputs[i].negated) {
            p->setBrush(QColor(210, 210, 210));
            p->drawEllipse(c + QPointF(-kPinLen - 5, 0), 3.5, 3.5);
            p->setBrush(Qt::NoBrush);
        }
        // Output 赋值修饰方标：S / R / REF
        if (e->kind == Kind::Output && e->inputs[i].setReset != ladderapp::cfc::SrrAssign) {
            const QString tag =
                e->inputs[i].setReset == ladderapp::cfc::SrrSet     ? QStringLiteral("S")
                : e->inputs[i].setReset == ladderapp::cfc::SrrReset ? QStringLiteral("R")
                                                                    : QStringLiteral("REF");
            const double bw = tag.size() > 1 ? 24.0 : 13.0;
            const double bh = 13.0;
            const double bx = c.x() - kPinLen - (e->inputs[i].negated ? 10.0 : 1.0) - bw;
            const QRectF box(bx, c.y() - bh / 2.0, bw, bh);
            p->save();
            p->setBrush(Canvas::Color(Canvas::Fbd, Canvas::FbdBg));
            p->setPen(QPen(pen, 1.1));
            p->drawRect(box);
            QFont bf = p->font();
            bf.setPointSizeF(std::max(6.0, bf.pointSizeF() - 2.0));
            bf.setBold(true);
            p->setFont(bf);
            p->drawText(box, Qt::AlignCenter, tag);
            p->restore();
        }
        if (e->kind != Kind::SourceMark && e->kind != Kind::SinkMark) {
            const QString lbl = QString::fromStdString(e->inputText(i));
            if (!lbl.isEmpty())
                p->drawText(QRectF(c.x() + 3, c.y() - kLineH / 2, s.width() / 2.0, kLineH),
                            Qt::AlignLeft | Qt::AlignVCenter, lbl);
        }
    }
    for (size_t j = 0; j < e->outputs.size(); ++j) {
        const QPointF c = outputPinPos(static_cast<int>(j));
        p->drawLine(c, c + QPointF(kPinLen, 0));
        if (e->outputs[j].negated) {
            p->setBrush(QColor(210, 210, 210));
            p->drawEllipse(c + QPointF(kPinLen + 5, 0), 3.5, 3.5);
            p->setBrush(Qt::NoBrush);
        }
        if (e->kind != Kind::SourceMark && e->kind != Kind::SinkMark) {
            const QString lbl = QString::fromStdString(e->outputText(j));
            if (!lbl.isEmpty())
                p->drawText(QRectF(c.x() - s.width() / 2.0 - 3, c.y() - kLineH / 2,
                                   s.width() / 2.0, kLineH),
                            Qt::AlignRight | Qt::AlignVCenter, lbl);
        }
    }
    // 反馈输入脚画个小延迟记号：CFC 必须让用户看得见"这条线读的是上一拍"
    if (e->kind != Kind::Input && m_scene) {
        for (size_t i = 0; i < e->inputs.size(); ++i) {
            if (!m_scene->isFeedbackInput(m_id, static_cast<int>(i))) continue;
            const QPointF c = inputPinPos(static_cast<int>(i));
            p->setPen(QPen(QColor(240, 170, 60), 1.0));
            p->drawLine(c + QPointF(6, -5), c + QPointF(11, 0));
            p->drawLine(c + QPointF(11, 0), c + QPointF(6, 5));
            p->setPen(QPen(pen, 1.0));
        }
    }
    // 执行次序徽标：实机是压在元件右上角外侧的淡绿小方块 + 序号（参考图里 RS=0、qq=1）。
    // 编号来自"产出语句的元件在 items 里的次序"，也就是编译器的发射序 —— 用户看得见的
    // 就是这个数，画布与生成文本必须同源，否则徽标说 1、生成文本里排第 3。
    const int badge = m_scene ? m_scene->orderBadge(m_id) : -1;
    if (badge >= 0) {
        const QRectF br(s.width() - kBadgeW * 0.5, -kBadgeH * 0.75, kBadgeW, kBadgeH);
        p->setPen(QPen(OrderBadgeInk(), 1.0));
        p->setBrush(OrderBadgeBody());
        p->drawRect(br);
        p->drawText(br, Qt::AlignCenter, QString::number(badge));
        p->setBrush(Qt::NoBrush);
    }

    // ---- 在线角标（纯显示）：值芯片 + 准备值 + 强制 F ----
    // 与 LD/FBD 同一套记号：绿字=当前值、蓝 <值>=准备值、红底白 F=已强制。
    if (!m_live.isEmpty() || !m_prepared.isEmpty() || m_forced) {
        const QFontMetricsF fm(p->font());
        const double cy = s.height() / 2.0;
        double x = s.width() + kPinLen + 4.0;
        if (!m_live.isEmpty()) {
            const QRectF r(x, cy - 8.0, fm.horizontalAdvance(m_live) + 8.0, 16.0);
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(26, 32, 30));
            p->drawRect(r);
            p->setPen(QColor(140, 220, 160));
            p->drawText(r, Qt::AlignCenter, m_live);
            x = r.right() + 4.0;
        }
        if (!m_prepared.isEmpty()) {
            const QString t = QStringLiteral("<%1>").arg(m_prepared);
            const QRectF r(x, cy - 8.0, fm.horizontalAdvance(t) + 8.0, 16.0);
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(28, 38, 54));
            p->drawRect(r);
            p->setPen(QColor(120, 180, 255));
            p->drawText(r, Qt::AlignCenter, t);
        }
        if (m_forced) {
            const QRectF r(-kPinLen - 13.0, -kBadgeH * 0.75 - 12.0, 12.0, 12.0);
            p->setPen(Qt::NoPen);
            p->setBrush(QColor(200, 44, 44));
            p->drawRect(r);
            p->setPen(QColor(255, 255, 255));
            p->drawText(r, Qt::AlignCenter, QStringLiteral("F"));
        }
    }
    // 断点角标：左上角圆点（启用实心红 / 禁用空心），与 LD/FBD 同记号
    if (m_bp != 0) {
        p->setPen(QPen(QColor(220, 60, 60), 1.4));
        p->setBrush(m_bp == 1 ? QBrush(QColor(220, 60, 60)) : QBrush(Qt::NoBrush));
        p->drawEllipse(QPointF(-kPinLen - 6.0, -kBadgeH * 0.75 - 4.0), 3.6, 3.6);
        p->setBrush(Qt::NoBrush);
    }
}

QVariant CfcElementItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    if (change == ItemPositionChange && m_scene && m_scene->MoveTracking() &&
        m_scene->SnapToGrid() && !m_scene->GroupDragGuard() && !m_scene->Locked()) {
        const QPointF p = value.toPointF();
        return QPointF(Snap(p.x()), Snap(p.y()));
    }
    if (change == ItemPositionHasChanged && m_scene) {
        CfcElement* e = m_scene->elementMut(m_id);
        if (e) {
            const QPointF old(e->x, e->y);
            const QPointF now = pos();
            e->x = now.x();
            e->y = now.y();
            // 拖一个动整组：先算出本次位移，再让组内兄弟跟着走（闸门在场景侧防递归）。
            // 只在"拖动跟踪"开着时做 —— LoadGraph/RebuildAll 摆位置不该牵动整组。
            if (!m_scene->GroupDragGuard()) m_scene->ShiftGroupSiblings(m_id, now - old);
        }
        m_scene->SyncWiresFor(m_id);
        m_scene->NoteElementMoved(m_id);   // 自动连线记账（只在鼠标按下到松手之间有效）
    }
    return QGraphicsObject::itemChange(change, value);
}

void CfcElementItem::mousePressEvent(QGraphicsSceneMouseEvent* ev)
{
    if (ev->button() == Qt::LeftButton && m_scene && !m_scene->Locked()) {
        const QPointF lp = ev->pos();
        const int out = outputPinAt(lp);
        if (out >= 0) {
            const CfcElement* e = m_scene->element(m_id);
            if (e && static_cast<size_t>(out) < e->outputs.size())
                m_scene->BeginPinDrag(e->outputs[out].id);
            ev->accept();
            return;
        }
        const int in = inputPinAt(lp);
        if (in >= 0 && m_scene->dragSourcePin() >= 0) {
            // 从别的元件拖过来的线，落在输入桩上就接
            ev->accept();
            return;
        }
    }
    QGraphicsObject::mousePressEvent(ev);
}

void CfcElementItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent* ev)
{
    if (ev->button() == Qt::LeftButton && m_scene) {
        const CfcElement* me = m_scene->element(m_id);
        // Ctrl+双击网标 = 跳到对端所在的页（对侧 GetNeighborCell 的动作，双击本身在
        // 我方是"就地编辑文本"，所以另加一个修饰键区分，不抢编辑入口）
        if ((ev->modifiers() & Qt::ControlModifier) && me != nullptr &&
            (me->kind == Kind::SourceMark || me->kind == Kind::SinkMark)) {
            std::string why;
            m_scene->JumpToMarkNeighbor(m_id, why);
            ev->accept();
            return;
        }
        // 优先让文字格（实例名 / 块名 / 引脚标签 / 输入输出名等）走就地编辑；
        // 双击 POU 盒的非文字空白区时再请求打开源码，避免抢占就地编辑入口。
        const int slot = textSlotAt(ev->pos());
        if (slot >= 0) {
            emit m_scene->inlineEditRequested(this, slot);
            ev->accept();
            return;
        }
        const CfcElement* e = m_scene->element(m_id);
        if (e && e->kind == Kind::Box) {
            const int out = outputPinAt(ev->pos());
            const int in = inputPinAt(ev->pos());
            if (out < 0 && in < 0 && !e->name().empty()) {
                // 双击盒身空白处：被调 POU 不是运算符时请求打开它的源码
                const bool operatorBox =
                    ladderapp::CfcFindOperator(e->name()) != nullptr ||
                    [&] { std::string t; return ladderapp::CfcIsConversionName(e->name(), t); }();
                if (!operatorBox) {
                    emit m_scene->pouSourceRequested(QString::fromStdString(e->name()));
                    ev->accept();
                    return;
                }
            }
        }
    }
    QGraphicsObject::mouseDoubleClickEvent(ev);
}

// ============================ CfcWireItem ============================

CfcWireItem::CfcWireItem(CfcScene* scene, long connectionId, bool rebuildNow)
    : m_scene(scene), m_id(connectionId)
{
    setFlag(ItemIsSelectable, true);
    if (rebuildNow) Rebuild();
}

void CfcWireItem::Rebuild()
{
    prepareGeometryChange();
    m_path = QPainterPath();
    if (!m_scene) return;
    const ladderapp::CfcConnection* c = m_scene->connection(m_id);
    if (c == nullptr) return;

    const QPointF a = m_scene->pinAbsPos(c->sourcePinId);
    const QPointF b = m_scene->pinAbsPos(c->destPinId);
    if (a.isNull() && b.isNull()) return;

    // 几何统一走场景的 RouteFor：存过控制点的用存盘折线，否则按模型侧
    // CfcRouteOrthogonal 现算（正向 H-V-H、竖段避障，反向绕上/下自由通道）。
    const std::vector<ladderapp::CfcPoint> pts = m_scene->RouteFor(m_id);
    if (pts.size() < 2) return;
    m_path.moveTo(QPointF(pts.front().x, pts.front().y));
    for (size_t i = 1; i < pts.size(); ++i)
        m_path.lineTo(QPointF(pts[i].x, pts[i].y));
    setZValue(-5);
}

QRectF CfcWireItem::boundingRect() const
{
    return m_path.boundingRect().adjusted(-6, -6, 6, 6);
}

void CfcWireItem::paint(QPainter* p, const QStyleOptionGraphicsItem* opt, QWidget*)
{
    const bool sel = opt->state & QStyle::State_Selected;
    // 实机普通连线是黑灰（参考图 #2B2B2B）不是绿色：走共享角色表，与 FBD 同一份配置
    QColor col = sel ? QColor(0x50, 0xAA, 0xFF) : Canvas::Color(Canvas::Fbd, Canvas::FbdEdge);
    // 按数据类型着色（P8）：只在开关打开且源操作数类型已知时生效。它是"底色"——
    // 下面的在线流量色/反馈橙/冲突红都是更实时或更紧急的信息，会把它盖掉。
    if (!sel && m_scene != nullptr) {
        const QColor tc = m_scene->ResolveWireSlotColor(m_scene->WireColorSlot(m_id));
        if (tc.isValid()) col = tc;
    }
    // 在线监视：源操作数有值时按流量着色（绿=通电/非零，灰=断电/零）。值未知时
    // 落回中性色 —— 猜一个颜色比不画更误导。着色优先于反馈橙（反馈只是"读上一拍"）。
    bool hot = false;
    const bool known = m_scene != nullptr && m_scene->WireLiveHot(m_id, hot);
    if (!sel && known) col = hot ? QColor(0x2F, 0x9A, 0x4A) : QColor(0x8A, 0x8A, 0x8A);
    // 反馈线（读上一拍）单独上色：这是 CFC 与 FBD 观感上最实质的差别
    if (!sel && !known && m_scene && m_scene->isFeedbackWire(m_id)) col = QColor(0xF0, 0xAA, 0x3C);
    // 绕行失败（碰撞提示，对侧 unroutableConnections 口径）：这条线是回退候选撑着的。
    // 不藏线（藏了就是"静默没反应"），改成警示橙红 + 虚线 —— 用户一眼看见
    // "这里自动绕不开"，再去拖线段/下控制点手动收拾。
    const bool conflict = !sel && m_scene != nullptr && m_scene->RouteConflict(m_id);
    if (conflict) col = QColor(0xD9, 0x53, 0x4F);
    p->setRenderHint(QPainter::Antialiasing, true);
    if (conflict) {
        QPen wp(col, 1.6, Qt::DashLine);
        p->setPen(wp);
    } else {
        p->setPen(QPen(col, sel ? 2.0 : (known && hot ? 1.8 : 1.3)));   // 线厚按实机 ≈1.3 逻辑px
    }
    p->setBrush(Qt::NoBrush);
    p->drawPath(m_path);
    // 箭头落在目的引脚上，沿末段实际方向对齐（避免绕线从上/下/右接入时箭头倒插）
    if (m_path.elementCount() >= 2) {
        const QPointF tip = m_path.currentPosition();
        QPointF prev = tip + QPointF(-1.0, 0.0);
        for (int i = m_path.elementCount() - 2; i >= 0; --i) {
            const auto el = m_path.elementAt(i);
            const QPointF pt(el.x, el.y);
            if (QLineF(pt, tip).length() > 0.5) { prev = pt; break; }
        }
        const QPointF d = tip - prev;
        const double len = std::hypot(d.x(), d.y());
        const QPointF u = len > 1e-6 ? QPointF(d.x() / len, d.y() / len) : QPointF(1.0, 0.0);
        const QPointF n(-u.y(), u.x());
        QPolygonF head;
        head << tip
             << (tip - u * 7.0 + n * 3.5)
             << (tip - u * 7.0 - n * 3.5);
        p->setBrush(col);
        p->drawPolygon(head);
        p->setBrush(Qt::NoBrush);
    }
    // 控制点（用户路由锚点）：画成小方块；锁定路由的连线上再叠一圈虚线提示
    if (m_scene != nullptr) {
        const std::vector<ladderapp::CfcPoint> pts = m_scene->RouteFor(m_id);
        for (const auto& pt : pts) {
            if (!pt.controlPoint) continue;
            p->setBrush(QColor(0xFF, 0xFF, 0xFF));
            p->setPen(QPen(col, 1.4));
            p->drawRect(QRectF(pt.x - 3.0, pt.y - 3.0, 6.0, 6.0));
        }
        p->setBrush(Qt::NoBrush);
    }
    // 干线结点（关节）：深色主题下用浅色点，浅色主题下用黑点，保证清晰可见
    if (!m_joints.empty()) {
        const bool dark = DarkCanvas();
        p->setPen(Qt::NoPen);
        p->setBrush(dark ? QColor(0xE0, 0xE0, 0xE0) : QColor(0x00, 0x00, 0x00));
        for (const auto& j : m_joints)
            p->drawEllipse(QRectF(j.x - 2.0, j.y - 2.0, 4.0, 4.0));
        p->setBrush(Qt::NoBrush);
    }
}

// ============================ CfcScene ============================

CfcScene::CfcScene(QObject* parent) : QGraphicsScene(parent)
{
    setSceneRect(-40, -40, 1200, 800);
}

void CfcScene::InvalidateGraphIndex()
{
    m_graphIndexDirty = true;
}

void CfcScene::EnsureGraphIndex() const
{
    if (!m_graphIndexDirty) return;
    m_graphIndexDirty = false;
    m_elemIndex.clear();
    m_pinIndex.clear();
    m_connIndex.clear();
    m_elemIndex.reserve(static_cast<int>(m_graph.items.size()));
    for (size_t i = 0; i < m_graph.items.size(); ++i) {
        const auto& e = m_graph.items[i];
        m_elemIndex.insert(e.id, i);
        for (int p = 0; p < static_cast<int>(e.inputs.size()); ++p)
            m_pinIndex.insert(e.inputs[static_cast<size_t>(p)].id, PinIndexEntry{e.id, p, true});
        for (int p = 0; p < static_cast<int>(e.outputs.size()); ++p)
            m_pinIndex.insert(e.outputs[static_cast<size_t>(p)].id, PinIndexEntry{e.id, p, false});
    }
    m_connIndex.reserve(static_cast<int>(m_graph.connections.size()));
    for (size_t i = 0; i < m_graph.connections.size(); ++i)
        m_connIndex.insert(m_graph.connections[i].id, i);
}

const ladderapp::CfcConnection* CfcScene::connection(long id) const
{
    EnsureGraphIndex();
    const auto it = m_connIndex.constFind(id);
    if (it == m_connIndex.constEnd() || it.value() >= m_graph.connections.size()) return nullptr;
    return &m_graph.connections[it.value()];
}

const CfcElement* CfcScene::element(long id) const
{
    EnsureGraphIndex();
    const auto it = m_elemIndex.constFind(id);
    if (it == m_elemIndex.constEnd() || it.value() >= m_graph.items.size()) return nullptr;
    return &m_graph.items[it.value()];
}

CfcElement* CfcScene::elementMut(long id)
{
    EnsureGraphIndex();
    const auto it = m_elemIndex.constFind(id);
    if (it == m_elemIndex.constEnd() || it.value() >= m_graph.items.size()) return nullptr;
    return &m_graph.items[it.value()];
}

CfcElementItem* CfcScene::itemFor(long elementId) const
{
    auto it = m_items.find(elementId);
    return it == m_items.end() ? nullptr : it->second;
}

long CfcScene::pinOwnerElement(long pinId) const
{
    EnsureGraphIndex();
    const auto it = m_pinIndex.constFind(pinId);
    return it == m_pinIndex.constEnd() ? -1 : it.value().elementId;
}

QPointF CfcScene::pinAbsPos(long pinId) const
{
    EnsureGraphIndex();
    const auto it = m_pinIndex.constFind(pinId);
    if (it == m_pinIndex.constEnd()) return QPointF();
    CfcElementItem* item = itemFor(it.value().elementId);
    if (item == nullptr) return QPointF();
    const QPointF local = it.value().input ? item->inputPinPos(it.value().pinIndex)
                                           : item->outputPinPos(it.value().pinIndex);
    return item->mapToScene(local);
}

bool CfcScene::isFeedbackWire(long connectionId) const
{
    return m_feedbackWires.count(connectionId) > 0;
}

bool CfcScene::isFeedbackInput(long elementId, int inputIndex) const
{
    return m_feedbackInputs.count({elementId, inputIndex}) > 0;
}

// ---- 绕径路由与控制点（P5）----
std::vector<ladderapp::CfcRect> CfcScene::ObstacleRects(long excludeA, long excludeB) const
{
    std::vector<ladderapp::CfcRect> out;
    out.reserve(m_items.size());
    for (const auto& kv : m_items) {
        if (kv.first == excludeA || kv.first == excludeB) continue;
        CfcElementItem* it = kv.second;
        if (it == nullptr || !it->isVisible()) continue;
        // 页是**工作幅面**不是块：它的 bodyRect 就是整张框，当成障碍会让框内所有连线
        // 都绕不出去（波面直接失败、回退候选）。页只该在"越界判据"里出现。
        const CfcElement* ge = element(kv.first);
        if (ge != nullptr && ge->kind == cfc::Page) continue;
        const QRectF r = it->mapToScene(it->bodyRect()).boundingRect();
        out.push_back({r.x(), r.y(), r.width(), r.height()});
    }
    return out;
}

std::vector<ladderapp::CfcRect> CfcScene::RouteObstaclesFor(
    const ladderapp::CfcConnection& c) const
{
    const long ownerA = pinOwnerElement(c.sourcePinId);
    const long ownerB = pinOwnerElement(c.destPinId);
    std::vector<ladderapp::CfcRect> obs = ObstacleRects(ownerA, ownerB);
    // 两端宿主也要当障碍：反向连线（目标在源左侧）时最短解会沿着源引脚那一列回折，
    // 从块体上压过去。路由器对自己的短桩有豁免（模型侧 carveStub），所以加进来不会
    // 把每条线都判脏 —— 只是不让它抄近路压块。
    for (long owner : {ownerA, ownerB}) {
        CfcElementItem* it = owner >= 0 ? itemFor(owner) : nullptr;
        if (it == nullptr || !it->isVisible()) continue;
        const QRectF r = it->mapToScene(it->bodyRect()).boundingRect();
        if (r.width() > 0 && r.height() > 0) obs.push_back({r.x(), r.y(), r.width(), r.height()});
    }
    return obs;
}

std::vector<ladderapp::CfcPoint> CfcScene::RouteSingle(
    long connectionId, ladderapp::CfcRouteReport* report) const
{
    const ladderapp::CfcConnection* c = connection(connectionId);
    if (c == nullptr) return {};
    const QPointF a = pinAbsPos(c->sourcePinId);
    const QPointF b = pinAbsPos(c->destPinId);
    if (a.isNull() && b.isNull()) return {};
    const std::vector<ladderapp::CfcRect> obs = RouteObstaclesFor(*c);
    ladderapp::CfcRouteReport rep;
    const std::vector<ladderapp::CfcPoint> pts =
        ladderapp::CfcRouteOrthogonal(a.x(), a.y(), b.x(), b.y(), obs, 12.0, 12.0, &rep);
    if (report != nullptr) *report = rep;
    return pts;
}

void CfcScene::InvalidateRouteCache()
{
    m_routeCacheDirty = true;
    m_routeCache.clear();
}

// 共享起点的整组路由（对侧 RouteAllConnections / PerformJoint）：同一输出引脚
// 扇出的多条线放进一次分组路由，短线在不增长总长的前提下并入长线干路，形成 T。
// 存盘/锁定路径作为固定干路参与（自身不重算）。没有同起点兄弟的线仍走 RouteSingle。
void CfcScene::EnsureRouteCache() const
{
    if (!m_routeCacheDirty) return;
    m_routeCacheDirty = false;
    m_routeCache.clear();
    std::map<long, std::vector<const ladderapp::CfcConnection*>> groups;
    for (const auto& c : m_graph.connections) groups[c.sourcePinId].push_back(&c);
    for (const auto& kv : groups) {
        if (kv.second.size() < 2) continue;
        const QPointF sp = pinAbsPos(kv.first);
        if (sp.isNull()) continue;
        ladderapp::CfcPoint start;
        start.x = static_cast<int>(std::lround(sp.x()));
        start.y = static_cast<int>(std::lround(sp.y()));
        std::vector<ladderapp::CfcGroupRouteRequest> reqs;
        bool ok = true;
        for (const ladderapp::CfcConnection* c : kv.second) {
            const QPointF dp = pinAbsPos(c->destPinId);
            if (dp.isNull()) { ok = false; break; }
            ladderapp::CfcGroupRouteRequest r;
            r.dest.x = static_cast<int>(std::lround(dp.x()));
            r.dest.y = static_cast<int>(std::lround(dp.y()));
            r.obstacles = RouteObstaclesFor(*c);
            for (const auto& p : m_graph.paths)
                if (p.connectionId == c->id && p.points.size() >= 2) {
                    r.fixed = p.points;
                    break;
                }
            reqs.push_back(std::move(r));
        }
        if (!ok) continue;
        const auto res = ladderapp::CfcRouteSharedStart(start, reqs);
        for (size_t i = 0; i < kv.second.size(); ++i) {
            m_routeCache[kv.second[i]->id] = res[i].points;
            m_routeReport[kv.second[i]->id] = res[i].report;
        }
    }
}

std::vector<ladderapp::CfcPoint> CfcScene::RouteFor(long connectionId) const
{
    const ladderapp::CfcConnection* c = connection(connectionId);
    if (c == nullptr) return {};
    // 存过路径（含控制点或锁定）就用存盘几何：用户摆好的样子不该被自动重算冲掉。
    // 存盘路径没有"绕行失败"一说（那是自动路由的事）—— 报告清零。
    for (const auto& p : m_graph.paths)
        if (p.connectionId == connectionId && p.points.size() >= 2) {
            m_routeReport[connectionId] = ladderapp::CfcRouteReport{};
            return p.points;
        }
    // 共享起点的一组一次算完（干路共享 + T 形并入）；几何/图变化时缓存置脏。
    EnsureRouteCache();
    if (auto it = m_routeCache.find(connectionId); it != m_routeCache.end())
        return it->second;
    // 没有同起点兄弟：单条路由同样写入 m_routeCache，避免 paint()/WireAt() 每次重跑 A*。
    ladderapp::CfcRouteReport rep;
    const std::vector<ladderapp::CfcPoint> pts = RouteSingle(connectionId, &rep);
    m_routeReport[connectionId] = rep;
    m_routeCache[connectionId] = pts;
    return pts;
}

bool CfcScene::RouteConflict(long connectionId) const
{
    auto it = m_routeReport.find(connectionId);
    return it != m_routeReport.end() && it->second.fellBack;
}

int CfcScene::RouteConflictCount() const
{
    int n = 0;
    for (const auto& kv : m_routeReport)
        if (kv.second.fellBack) ++n;
    return n;
}

int CfcScene::AddControlPointOn(long connectionId, const QPointF& at, QString* why)
{
    // 干线结点处不下控制点：joint 是共享干路的分叉点（对侧 GfxEdAdapter 双击连线
    // 的判据 connectionIds>0 && !IsJoint），在那里下锚会把别人的干路一起掰弯。
    if (IsJointPoint(at, 6.0)) {
        if (why != nullptr) *why = tr("干线结点处不能添加控制点（该段被多条连线共享）。");
        return -1;
    }
    const std::vector<ladderapp::CfcPoint> base = RouteFor(connectionId);
    if (base.size() < 2) return -1;
    const int idx = ladderapp::CfcAddControlPoint(m_graph, connectionId, base,
                                                  static_cast<int>(std::lround(at.x())),
                                                  static_cast<int>(std::lround(at.y())));
    if (idx < 0) return -1;
    if (auto it = m_wires.find(connectionId); it != m_wires.end()) it->second->Rebuild();
    RefreshJoints();
    emit graphChanged();
    return idx;
}

bool CfcScene::MoveControlPointOn(long connectionId, int index, const QPointF& at)
{
    if (!ladderapp::CfcMoveControlPoint(m_graph, connectionId, index,
                                        static_cast<int>(std::lround(at.x())),
                                        static_cast<int>(std::lround(at.y()))))
        return false;
    if (auto it = m_wires.find(connectionId); it != m_wires.end()) it->second->Rebuild();
    RefreshJoints();
    emit graphChanged();
    return true;
}

bool CfcScene::RemoveControlPointOn(long connectionId, int index)
{
    if (!ladderapp::CfcRemoveControlPoint(m_graph, connectionId, index)) return false;
    if (auto it = m_wires.find(connectionId); it != m_wires.end()) it->second->Rebuild();
    RefreshJoints();
    emit graphChanged();
    return true;
}

void CfcScene::ClearRoutingOn(long connectionId)
{
    ladderapp::CfcClearRoutingPath(m_graph, connectionId);
    if (auto it = m_wires.find(connectionId); it != m_wires.end()) it->second->Rebuild();
    RefreshJoints();
    emit graphChanged();
}

void CfcScene::SetRoutingLocked(long connectionId, bool locked)
{
    ladderapp::CfcSetPathLocked(m_graph, connectionId, locked);
    if (auto it = m_wires.find(connectionId); it != m_wires.end()) it->second->Rebuild();
    RefreshJoints();
    emit graphChanged();
}

bool CfcScene::RoutingLocked(long connectionId) const
{
    for (const auto& p : m_graph.paths)
        if (p.connectionId == connectionId) return p.locked;
    return false;
}

int CfcScene::ControlPointAt(long connectionId, const QPointF& scenePt, double tol) const
{
    for (const auto& p : m_graph.paths) {
        if (p.connectionId != connectionId) continue;
        int best = -1;
        double bestD = tol;
        for (size_t i = 0; i < p.points.size(); ++i) {
            if (!p.points[i].controlPoint) continue;
            const double dx = p.points[i].x - scenePt.x();
            const double dy = p.points[i].y - scenePt.y();
            const double d = std::sqrt(dx * dx + dy * dy);
            if (d <= bestD) { bestD = d; best = static_cast<int>(i); }
        }
        return best;
    }
    return -1;
}

long CfcScene::WireAt(const QPointF& scenePt, double tol) const
{
    long best = -1;
    double bestD = tol;
    for (const auto& kv : m_wires) {
        const std::vector<ladderapp::CfcPoint> pts = RouteFor(kv.first);
        for (size_t i = 0; i + 1 < pts.size(); ++i) {
            const QPointF a(pts[i].x, pts[i].y);
            const QPointF b(pts[i + 1].x, pts[i + 1].y);
            // 点到轴对齐线段的距离
            double d;
            if (a.y() == b.y()) {
                const double cx = std::min(a.x(), b.x()), dx = std::max(a.x(), b.x());
                const double ex = scenePt.x() < cx ? cx - scenePt.x()
                                  : (scenePt.x() > dx ? scenePt.x() - dx : 0.0);
                d = std::hypot(ex, scenePt.y() - a.y());
            } else {
                const double cy = std::min(a.y(), b.y()), dy = std::max(a.y(), b.y());
                const double ey = scenePt.y() < cy ? cy - scenePt.y()
                                  : (scenePt.y() > dy ? scenePt.y() - dy : 0.0);
                d = std::hypot(ey, scenePt.x() - a.x());
            }
            if (d <= bestD) { bestD = d; best = kv.first; }
        }
    }
    return best;
}

// ---- 干线结点（关节）：按 sourcePinId 分网重算 + 按线分发 ----
// 不同网（不同 sourcePinId）的线在画布上正交交叉不是电气连接，不应画黑焊点。
void CfcScene::RefreshJoints(bool invalidateCache)
{
    if (invalidateCache) InvalidateRouteCache();
    std::vector<std::vector<ladderapp::CfcPoint>> all;
    std::vector<long> ids;
    all.reserve(m_wires.size());
    ids.reserve(m_wires.size());
    std::map<long, std::vector<size_t>> byNet;
    for (const auto& kv : m_wires) {
        const size_t idx = ids.size();
        ids.push_back(kv.first);
        all.push_back(RouteFor(kv.first));
        const ladderapp::CfcConnection* c = connection(kv.first);
        if (c != nullptr) byNet[c->sourcePinId].push_back(idx);
    }
    m_jointPoints.clear();
    std::set<std::pair<int, int>> seenGlobal;
    for (const auto& net : byNet) {
        std::vector<std::vector<ladderapp::CfcPoint>> netPaths;
        netPaths.reserve(net.second.size());
        for (size_t k : net.second) netPaths.push_back(all[k]);
        const std::vector<ladderapp::CfcPoint> netJoints =
            ladderapp::CfcMarkJoints(netPaths);
        for (const auto& j : netJoints) {
            if (seenGlobal.insert({j.x, j.y}).second) m_jointPoints.push_back(j);
        }
        // 按线分发：只把本网内落在自己折线上的 joint 点给该线
        for (size_t k : net.second) {
            std::vector<ladderapp::CfcPoint> onPath;
            for (const auto& j : netJoints) {
                for (size_t i = 0; i + 1 < all[k].size(); ++i) {
                    const ladderapp::CfcPoint& a = all[k][i];
                    const ladderapp::CfcPoint& b = all[k][i + 1];
                    const bool on = (a.y == b.y && j.y == a.y &&
                                     j.x >= std::min(a.x, b.x) && j.x <= std::max(a.x, b.x)) ||
                                    (a.x == b.x && j.x == a.x &&
                                     j.y >= std::min(a.y, b.y) && j.y <= std::max(a.y, b.y));
                    if (on) { onPath.push_back(j); break; }
                }
            }
            if (auto it = m_wires.find(ids[k]); it != m_wires.end())
                it->second->SetJoints(onPath);
        }
    }
}

bool CfcScene::IsJointPoint(const QPointF& scenePt, double tol) const
{
    for (const auto& j : m_jointPoints) {
        const double dx = j.x - scenePt.x(), dy = j.y - scenePt.y();
        if (dx * dx + dy * dy <= tol * tol) return true;
    }
    return false;
}

QGraphicsItem* CfcScene::itemForWire(long connectionId) const
{
    auto it = m_wires.find(connectionId);
    return it == m_wires.end() ? nullptr : it->second;
}

int CfcScene::SegmentAt(long connectionId, const QPointF& scenePt, double tol) const
{
    const std::vector<ladderapp::CfcPoint> pts = RouteFor(connectionId);
    if (pts.size() < 2) return -1;
    int best = -1;
    double bestD = tol;
    for (size_t i = 0; i + 1 < pts.size(); ++i) {
        const QPointF a(pts[i].x, pts[i].y);
        const QPointF b(pts[i + 1].x, pts[i + 1].y);
        double d;
        if (a.y() == b.y()) {
            const double cx = std::min(a.x(), b.x()), dx = std::max(a.x(), b.x());
            const double ex = scenePt.x() < cx ? cx - scenePt.x()
                              : (scenePt.x() > dx ? scenePt.x() - dx : 0.0);
            d = std::hypot(ex, scenePt.y() - a.y());
        } else {
            const double cy = std::min(a.y(), b.y()), dy = std::max(a.y(), b.y());
            const double ey = scenePt.y() < cy ? cy - scenePt.y()
                              : (scenePt.y() > dy ? scenePt.y() - dy : 0.0);
            d = std::hypot(ey, scenePt.x() - a.x());
        }
        if (d < bestD) { bestD = d; best = static_cast<int>(i); }
    }
    return best;
}

bool CfcScene::CanDragSegment(long connectionId, int segIndex) const
{
    const std::vector<ladderapp::CfcPoint> pts = RouteFor(connectionId);
    if (segIndex < 0 || segIndex + 1 >= static_cast<int>(pts.size())) return false;
    // 不碰首尾引脚点：拖动会连块一起挪（那是挪元件，不是调线）
    if (segIndex == 0 || segIndex + 2 == static_cast<int>(pts.size())) return false;
    // 任一端点是干线结点 → 不可拖：共享干路掰不动（对侧 MoveConnectionLineAction
    // 把 joint 端点的段全判不可拖；这里对称收紧到"任一端"）
    for (const auto& j : m_jointPoints) {
        const auto near = [&](const ladderapp::CfcPoint& p) {
            return std::abs(j.x - p.x) <= 1 && std::abs(j.y - p.y) <= 1;
        };
        if (near(pts[static_cast<size_t>(segIndex)]) ||
            near(pts[static_cast<size_t>(segIndex) + 1]))
            return false;
    }
    return true;
}

bool CfcScene::MoveSegmentOn(long connectionId, int segIndex, int delta)
{
    // 自动路由的线还没有存盘路径，CfcMoveSegment 会找不到 path —— 先按当前折线落一条
    // （与 AddControlPointOn 同一口径：拖动即定型）
    bool has = false;
    for (const auto& p : m_graph.paths)
        if (p.connectionId == connectionId) { has = true; break; }
    if (!has) {
        const std::vector<ladderapp::CfcPoint> base = RouteFor(connectionId);
        if (base.size() < 2) return false;
        ladderapp::CfcRoutingPath np;
        np.connectionId = connectionId;
        np.points = base;
        m_graph.paths.push_back(std::move(np));
    }
    if (!ladderapp::CfcMoveSegment(m_graph, connectionId, segIndex, delta)) return false;
    if (auto it = m_wires.find(connectionId); it != m_wires.end()) it->second->Rebuild();
    RefreshJoints();
    emit graphChanged();
    return true;
}

// ============================ 分组 / 叠放 / 自动连线 / 类型着色 ============================

// 选中集里的元件 id（文档序无关；页排除在外 —— 页是容器，不参与分组/叠放/自动连）。
QVector<long> CfcScene::SelectedElementIds(bool excludePages) const
{
    QVector<long> ids;
    for (QGraphicsItem* it : selectedItems()) {
        auto* el = dynamic_cast<CfcElementItem*>(it);
        if (el == nullptr) continue;
        if (excludePages) {
            const CfcElement* e = element(el->elementId());
            if (e != nullptr && e->kind == cfc::Page) continue;
        }
        ids.push_back(el->elementId());
    }
    return ids;
}

std::vector<std::pair<long, std::vector<long>>> CfcScene::Groups() const
{
    std::map<long, std::vector<long>> byGid;
    for (const auto& e : m_graph.items)
        if (e.groupId != 0) byGid[e.groupId].push_back(e.id);
    std::vector<std::pair<long, std::vector<long>>> out;
    out.reserve(byGid.size());
    for (auto& kv : byGid) out.emplace_back(kv.first, std::move(kv.second));  // std::map 已升序
    return out;
}

long CfcScene::GroupSelection()
{
    const QVector<long> ids = SelectedElementIds(/*excludePages=*/true);
    if (ids.empty()) return 0;
    m_graph = Graph();   // 分组要落盘：先把图元位置回灌模型
    const std::vector<long> v(ids.begin(), ids.end());
    const long gid = ladderapp::CfcGroupElements(m_graph, v);
    if (gid == 0) return 0;
    RebuildAll();
    for (long id : ids) if (auto* it = itemFor(id)) it->setSelected(true);
    emit graphChanged();
    return gid;
}

int CfcScene::UngroupSelection()
{
    // 选中元件可能跨多个组：收集它们各自的组号，逐个**整组**取消（对侧 Ungroup 也是整组口径）
    std::set<long> gids;
    for (long id : SelectedElementIds(/*excludePages=*/true)) {
        const CfcElement* e = element(id);
        if (e != nullptr && e->groupId != 0) gids.insert(e->groupId);
    }
    if (gids.empty()) return 0;
    int n = 0;
    for (long gid : gids) n += ladderapp::CfcUngroupElements(m_graph, gid);
    if (n == 0) return 0;
    RebuildAll();
    emit graphChanged();
    return n;
}

bool CfcScene::SelectionHasGroup() const
{
    for (long id : SelectedElementIds(/*excludePages=*/true)) {
        const CfcElement* e = element(id);
        if (e != nullptr && e->groupId != 0) return true;
    }
    return false;
}

// 选中域整理：只挪选中的元件（对侧 OrderByTopologyCommand 的 requiresSelection:true），
// 未选中元件的位置一格不动。
bool CfcScene::OrderTopologySelection()
{
    const QVector<long> ids = SelectedElementIds(/*excludePages=*/true);
    if (ids.empty()) return false;
    m_graph = Graph();
    const std::vector<long> v(ids.begin(), ids.end());
    std::vector<long> before;
    for (const auto& e : m_graph.items) before.push_back(e.id);
    ladderapp::CfcOrderByTopologySelected(m_graph, v);
    std::vector<long> after;
    for (const auto& e : m_graph.items) after.push_back(e.id);
    if (after == before) return false;   // 次序没变（或 ids 不在图上）-> 不留空撤销步
    RebuildAll();
    for (long id : ids) if (auto* it = itemFor(id)) it->setSelected(true);
    emit graphChanged();
    return true;
}

bool CfcScene::SetPinnedOrder(long id, int ordinal)
{
    m_graph = Graph();
    if (!ladderapp::CfcSetExecutionOrder(m_graph, id, ordinal)) return false;
    RebuildAll();
    if (auto* it = itemFor(id)) it->setSelected(true);
    emit graphChanged();
    return true;
}

int CfcScene::OrdinalOf(long id) const
{
    return ladderapp::CfcExecutionOrdinal(m_graph, id);
}

int CfcScene::EmitterCount() const
{
    return ladderapp::CfcEmitterCount(m_graph);
}

bool CfcScene::StepExecutionOrder(long id, int delta)
{
    const int cur = OrdinalOf(id);
    const int total = EmitterCount();
    if (cur < 1 || total <= 1 || delta == 0) return false;
    const int target = std::clamp(cur + delta, 1, total);
    if (target == cur) return false;
    return SetPinnedOrder(id, target);
}

int CfcScene::SelectConnectedElements(const QVector<long>& seedIds)
{
    if (seedIds.isEmpty()) return 0;
    QSet<long> seeds(seedIds.begin(), seedIds.end());
    QSet<long> toSelect = seeds;
    QVector<long> wiresToSelect;
    for (const auto& c : m_graph.connections) {
        const long srcEl = pinOwnerElement(c.sourcePinId);
        const long dstEl = pinOwnerElement(c.destPinId);
        if (seeds.contains(srcEl) || seeds.contains(dstEl)) {
            if (srcEl >= 0) toSelect.insert(srcEl);
            if (dstEl >= 0) toSelect.insert(dstEl);
            wiresToSelect.push_back(c.id);
        }
    }
    int added = 0;
    for (long eid : toSelect) {
        if (auto* it = itemFor(eid)) {
            if (!it->isSelected()) ++added;
            it->setSelected(true);
        }
    }
    for (long wid : wiresToSelect) {
        if (auto* w = itemForWire(wid)) w->setSelected(true);
    }
    return added;
}

int CfcScene::ConnectSelectedElements()
{
    QVector<long> ids = SelectedElementIds(/*excludePages=*/true);
    if (ids.size() < 2) return 0;
    // Sort left-to-right, then top-to-bottom
    std::sort(ids.begin(), ids.end(), [this](long a, long b) {
        const CfcElement* ea = element(a);
        const CfcElement* eb = element(b);
        if (!ea || !eb) return a < b;
        if (std::abs(ea->x - eb->x) > 1.0) return ea->x < eb->x;
        return ea->y < eb->y;
    });
    // Track already-connected input pins so we only connect free inputs
    QSet<long> busyInputs;
    for (const auto& c : m_graph.connections) busyInputs.insert(c.destPinId);
    int created = 0;
    for (int i = 0; i + 1 < ids.size(); ++i) {
        const CfcElement* src = element(ids[i]);
        const CfcElement* dst = element(ids[i + 1]);
        if (!src || !dst) continue;
        size_t oIdx = 0;
        size_t iIdx = 0;
        while (oIdx < src->outputs.size() && iIdx < dst->inputs.size()) {
            const long dstPin = dst->inputs[iIdx].id;
            if (busyInputs.contains(dstPin)) {
                ++iIdx;
                continue;
            }
            const long srcPin = src->outputs[oIdx].id;
            if (Connect(srcPin, dstPin)) {
                busyInputs.insert(dstPin);
                ++created;
                ++oIdx;
                ++iIdx;
            } else {
                // 该对引脚无法连接时仅跳过目标引脚，保留当前源引脚继续尝试下一空闲输入脚
                ++iIdx;
            }
        }
    }
    if (created > 0) emit graphChanged();
    return created;
}

int CfcScene::ResetPins(long elementId)
{
    m_graph = Graph();
    CfcElement* target = nullptr;
    for (auto& e : m_graph.items) {
        if (e.id == elementId) { target = &e; break; }
    }
    if (target == nullptr) return 0;
    int changes = 0;
    for (auto& p : target->inputs) {
        if (p.negated || p.setReset != ladderapp::cfc::SrrAssign) {
            p.negated = false;
            p.setReset = ladderapp::cfc::SrrAssign;
            ++changes;
        }
    }
    for (auto& p : target->outputs) {
        if (p.negated || p.setReset != ladderapp::cfc::SrrAssign) {
            p.negated = false;
            p.setReset = ladderapp::cfc::SrrAssign;
            ++changes;
        }
    }
    // Remove unconnected extra extensible pins for standard operators
    if (CanExtendInputs(*target) && target->inputs.size() > 2) {
        QSet<long> used;
        for (const auto& c : m_graph.connections) used.insert(c.destPinId);
        for (size_t i = target->inputs.size(); i > 2; --i) {
            const size_t idx = i - 1;
            if (!used.contains(target->inputs[idx].id)) {
                target->inputs.erase(target->inputs.begin() + static_cast<ptrdiff_t>(idx));
                if (idx < target->texts.size())
                    target->texts.erase(target->texts.begin() + static_cast<ptrdiff_t>(idx));
                ++changes;
            }
        }
    }
    if (changes > 0) {
        RebuildAll();
        if (auto* it = itemFor(elementId)) it->setSelected(true);
        emit graphChanged();
    }
    return changes;
}

int CfcScene::RerouteAllConnections()
{
    m_graph = Graph();
    int cleared = 0;
    std::vector<ladderapp::CfcRoutingPath> kept;
    kept.reserve(m_graph.paths.size());
    for (auto& p : m_graph.paths) {
        if (p.locked) {
            kept.push_back(std::move(p));
        } else {
            ++cleared;
        }
    }
    m_graph.paths = std::move(kept);
    InvalidateRouteCache();
    SyncWires();
    if (cleared > 0) emit graphChanged();
    return cleared;
}

bool CfcScene::ConvertWireToMarks(long connectionId, QString* markNameOut)
{
    m_graph = Graph();
    const ladderapp::CfcConnection* conn = nullptr;
    for (const auto& c : m_graph.connections) {
        if (c.id == connectionId) { conn = &c; break; }
    }
    if (conn == nullptr) return false;
    const long srcPinId = conn->sourcePinId;
    const long dstPinId = conn->destPinId;
    const long srcElId = pinOwnerElement(srcPinId);
    const long dstElId = pinOwnerElement(dstPinId);
    const CfcElement* srcEl = element(srcElId);
    const CfcElement* dstEl = element(dstElId);
    if (!srcEl || !dstEl) return false;

    const QPointF srcPos = pinAbsPos(srcPinId);
    const QPointF dstPos = pinAbsPos(dstPinId);
    const long srcPage = srcEl->pageId;
    const long dstPage = dstEl->pageId;

    // Pick a unique connection mark name M1, M2, ...
    auto markNameOf = [](const CfcElement& el) -> QString {
        if (!el.texts.empty() && !el.texts[0].text.empty())
            return QString::fromStdString(el.texts[0].text).trimmed();
        return QString::fromStdString(el.name()).trimmed();
    };
    QString markName;
    for (int i = 1;; ++i) {
        markName = QStringLiteral("M%1").arg(i);
        bool exists = false;
        for (const auto& it : m_graph.items) {
            if ((it.kind == cfc::SourceMark || it.kind == cfc::SinkMark) &&
                markNameOf(it).compare(markName, Qt::CaseInsensitive) == 0) {
                exists = true;
                break;
            }
        }
        if (!exists) break;
    }

    // Remove the direct connection and its routing path
    RemoveConnections({connectionId});

    // Insert SourceMark near source pin & SinkMark near destination pin
    const long srcMarkId = InsertElement(cfc::SourceMark, srcPos + QPointF(36.0, -12.0), markName);
    const long dstMarkId = InsertElement(cfc::SinkMark, dstPos + QPointF(-96.0, -12.0), markName);
    if (CfcElement* sm = elementMut(srcMarkId)) sm->pageId = srcPage;
    if (CfcElement* dm = elementMut(dstMarkId)) dm->pageId = dstPage;

    const CfcElement* sm = element(srcMarkId);
    const CfcElement* dm = element(dstMarkId);
    if (sm && !sm->inputs.empty()) Connect(srcPinId, sm->inputs[0].id);
    if (dm && !dm->outputs.empty()) Connect(dm->outputs[0].id, dstPinId);
    if (markNameOut) *markNameOut = markName;
    RebuildAll();
    emit graphChanged();
    return true;
}

bool CfcScene::ConvertMarksToWire(long markElementId)
{
    m_graph = Graph();
    const CfcElement* clicked = element(markElementId);
    if (!clicked || (clicked->kind != cfc::SourceMark && clicked->kind != cfc::SinkMark))
        return false;
    auto markNameOf = [](const CfcElement& el) -> QString {
        if (!el.texts.empty() && !el.texts[0].text.empty())
            return QString::fromStdString(el.texts[0].text).trimmed();
        return QString::fromStdString(el.name()).trimmed();
    };
    const QString markName = markNameOf(*clicked);
    if (markName.isEmpty()) return false;

    // Find matching SourceMark and all matching SinkMarks
    long srcMarkId = -1;
    QVector<long> sinkMarkIds;
    for (const auto& it : m_graph.items) {
        if (markNameOf(it).compare(markName, Qt::CaseInsensitive) != 0)
            continue;
        if (it.kind == cfc::SourceMark && srcMarkId < 0) srcMarkId = it.id;
        else if (it.kind == cfc::SinkMark) sinkMarkIds.push_back(it.id);
    }
    if (srcMarkId < 0 || sinkMarkIds.isEmpty()) return false;

    const CfcElement* sm = element(srcMarkId);
    if (!sm || sm->inputs.empty()) return false;
    const long smInPin = sm->inputs[0].id;

    // Find upstream pin feeding SourceMark
    long upstreamPin = -1;
    for (const auto& c : m_graph.connections) {
        if (c.destPinId == smInPin) {
            upstreamPin = c.sourcePinId;
            break;
        }
    }
    if (upstreamPin < 0) return false;

    // Collect downstream pins fed by the target SinkMark (or all matching SinkMarks if clicked SourceMark)
    QVector<long> targetSinks = (clicked->kind == cfc::SinkMark)
                                    ? QVector<long>{clicked->id}
                                    : sinkMarkIds;
    QVector<long> downstreamPins;
    for (long skId : targetSinks) {
        const CfcElement* sk = element(skId);
        if (!sk || sk->outputs.empty()) continue;
        const long skOutPin = sk->outputs[0].id;
        for (const auto& c : m_graph.connections) {
            if (c.sourcePinId == skOutPin) downstreamPins.push_back(c.destPinId);
        }
    }
    if (downstreamPins.isEmpty()) return false;

    // Remove target SinkMarks (and SourceMark if no other SinkMark remains)
    QVector<long> toRemove = targetSinks;
    if (targetSinks.size() >= sinkMarkIds.size()) toRemove.push_back(srcMarkId);
    RemoveElements(toRemove);

    for (long dstPin : downstreamPins) Connect(upstreamPin, dstPin);
    RebuildAll();
    emit graphChanged();
    return true;
}

bool CfcScene::SendSelectionToFront()
{
    const QVector<long> ids = SelectedElementIds(/*excludePages=*/true);
    if (ids.empty()) return false;
    m_graph = Graph();
    const std::vector<long> v(ids.begin(), ids.end());
    if (!ladderapp::CfcSendToFront(m_graph, v)) return false;   // 序没变 -> 不留空撤销步
    RebuildAll();
    for (long id : ids) if (auto* it = itemFor(id)) it->setSelected(true);
    emit graphChanged();
    return true;
}

bool CfcScene::SendSelectionToBack()
{
    const QVector<long> ids = SelectedElementIds(/*excludePages=*/true);
    if (ids.empty()) return false;
    m_graph = Graph();
    const std::vector<long> v(ids.begin(), ids.end());
    if (!ladderapp::CfcSendToBack(m_graph, v)) return false;
    RebuildAll();
    for (long id : ids) if (auto* it = itemFor(id)) it->setSelected(true);
    emit graphChanged();
    return true;
}

void CfcScene::BeginMoveTracking()
{
    m_moved.clear();
    m_trackMoves = true;
}

void CfcScene::NoteElementMoved(long elementId)
{
    if (m_trackMoves) m_moved.insert(elementId);
}

QVector<long> CfcScene::TakeMovedIds()
{
    m_trackMoves = false;
    QVector<long> v(m_moved.begin(), m_moved.end());
    m_moved.clear();
    return v;
}

bool CfcScene::GroupDragGuard() const { return m_groupDragGuard; }

void CfcScene::ShiftGroupSiblings(long movedId, const QPointF& delta)
{
    // 只在"真拖动"期间整组平移：RebuildAll/LoadGraph 摆位置也会触发 itemChange，
    // 那时跟着平移会把整组越搬越偏（tracking 只在鼠标按下到松手之间开）。
    if (!m_trackMoves || delta.isNull() || m_groupDragGuard) return;
    const CfcElement* e = element(movedId);
    if (e == nullptr || e->groupId == 0) return;
    const long gid = e->groupId;
    m_groupDragGuard = true;   // 兄弟位移又会触发各自的 itemChange，靠这个闸止递归
    for (auto& kv : m_items) {
        if (kv.first == movedId) continue;
        const CfcElement* s = element(kv.first);
        if (s == nullptr || s->groupId != gid) continue;
        kv.second->setPos(kv.second->pos() + delta);
    }
    m_groupDragGuard = false;
}

int CfcScene::AutoConnectOnDrop(const QVector<long>& movedIds, double snapRadius)
{
    if (movedIds.isEmpty() || snapRadius <= 0) return 0;
    m_graph = Graph();   // 命中判据要用当前位置
    std::map<long, CfcGraph::PinRef> pins;
    std::map<long, const CfcConnection*> bySrc, byDst;
    m_graph.BuildIndex(pins, bySrc, byDst);

    // 找离 from 最近的"可接"引脚：wantInput=true 找空闲输入脚（未被占），
    // 否则找输出脚（输出可扇出，不排除已连的）。只认别的元件上的脚。
    QSet<long> used;   // 本次自动连已经占掉的输入脚（byDst 是拖动前的快照，管不到新线）
    auto nearest = [&](const QPointF& from, long selfOwner, bool wantInput) -> long {
        long best = -1;
        double bestD = snapRadius;
        for (const auto& e : m_graph.items) {
            if (e.id == selfOwner || e.kind == cfc::Page) continue;
            const auto& v = wantInput ? e.inputs : e.outputs;
            for (const auto& pin : v) {
                if (wantInput) {
                    if (used.contains(pin.id) || byDst.count(pin.id)) continue;   // 一入一脚只一条
                }
                const QPointF p = pinAbsPos(pin.id);
                if (p.isNull()) continue;
                const double d = QLineF(from, p).length();
                if (d <= bestD) { bestD = d; best = pin.id; }
            }
        }
        return best;
    };

    int made = 0;
    for (long mid : movedIds) {
        const CfcElement* me = element(mid);
        if (me == nullptr || me->kind == cfc::Page) continue;
        // ① 本元件的空闲输入脚 <- 附近空闲输出脚
        for (const auto& pin : me->inputs) {
            if (byDst.count(pin.id) || used.contains(pin.id)) continue;
            const long opin = nearest(pinAbsPos(pin.id), mid, /*wantInput=*/false);
            if (opin >= 0 && Connect(opin, pin.id)) { used.insert(pin.id); ++made; }
        }
        // ② 本元件的输出脚 -> 附近空闲输入脚
        for (const auto& pin : me->outputs) {
            const long ipin = nearest(pinAbsPos(pin.id), mid, /*wantInput=*/true);
            if (ipin >= 0 && Connect(pin.id, ipin)) { used.insert(ipin); ++made; }
        }
    }
    return made;
}

void CfcScene::SetWireTypeMap(std::map<std::string, std::string> lowerNameToType)
{
    m_typeMap = std::move(lowerNameToType);
    if (m_wireColor) update();
}

void CfcScene::SetWireColorEnabled(bool on)
{
    if (m_wireColor == on) return;
    m_wireColor = on;
    update();
}

int CfcScene::WireColorSlot(long connectionId) const
{
    if (!m_wireColor || m_typeMap.empty()) return ladderapp::CfcColorDefault;
    const CfcConnection* c = nullptr;
    for (const auto& cc : m_graph.connections)
        if (cc.id == connectionId) { c = &cc; break; }
    if (c == nullptr) return ladderapp::CfcColorDefault;
    const CfcElement* src = element(pinOwnerElement(c->sourcePinId));
    if (src == nullptr) return ladderapp::CfcColorDefault;
    const QString nm = OperandNameOf(*src);   // 非简单标识符（表达式/空）返回空串
    if (nm.isEmpty()) return ladderapp::CfcColorDefault;
    const auto it = m_typeMap.find(nm.toLower().toStdString());
    if (it == m_typeMap.end()) return ladderapp::CfcColorDefault;
    return ladderapp::CfcTypeColorSlot(it->second);
}

QColor CfcScene::ResolveWireSlotColor(int slot) const
{
    if (slot == ladderapp::CfcColorDefault) return QColor();
    const auto it = m_customWireColors.find(slot);
    if (it != m_customWireColors.end() && it->second.isValid()) return it->second;
    return WireSlotColor(slot);
}

void CfcScene::SetCustomWireColors(const std::map<int, QColor>& colors)
{
    m_customWireColors = colors;
    update();
}

void CfcScene::RefreshFeedback()
{
    // 反馈判据由模型给（CfcAnalyzeOrder），画布只把它显示出来：
    // "元件 id + 输入脚下标" -> 该输入读上一拍
    m_feedbackInputs.clear();
    m_feedbackWires.clear();
    const ladderapp::CfcOrderInfo info = ladderapp::CfcAnalyzeOrder(m_graph);
    if (info.feedback.empty()) return;
    std::map<long, CfcGraph::PinRef> pins;
    std::map<long, const CfcConnection*> a, b;
    m_graph.BuildIndex(pins, a, b);
    for (const auto& kv : info.feedback) {
        m_feedbackInputs.insert(kv.first);
        const CfcElement* e = element(kv.first.first);
        if (e == nullptr || static_cast<size_t>(kv.first.second) >= e->inputs.size()) continue;
        auto cit = b.find(e->inputs[kv.first.second].id);
        if (cit != b.end()) m_feedbackWires.insert(cit->second->id);
    }
}

void CfcScene::LoadGraph(const CfcGraph& g)
{
    m_graph = g;
    RebuildAll();
}

CfcGraph CfcScene::Graph() const
{
    CfcGraph g = m_graph;
    // 位置以图元为准（拖动过就变过），尺寸由内容派生后回写，方便打印与存档复现
    for (auto& e : g.items) {
        auto it = m_items.find(e.id);
        if (it == m_items.end()) continue;
        e.x = it->second->pos().x();
        e.y = it->second->pos().y();
        const QSizeF s = it->second->contentSize();
        if (e.kind == cfc::Page) continue;   // 页幅面是存档值：只回写位置，不回写尺寸
        e.w = s.width();
        e.h = s.height();
    }
    return g;
}

void CfcScene::SetLocked(bool on)
{
    if (m_locked == on) return;
    m_locked = on;
    for (auto& kv : m_items)
        if (kv.second != nullptr)
            kv.second->setFlag(QGraphicsItem::ItemIsMovable, !on);
    if (on) {
        EndPinDrag();
        m_trackMoves = false;
        m_moved.clear();
    }
    update();
}

void CfcScene::RebuildAll()
{
    emit aboutToRebuild();
    m_dragPin = -1;
    m_dragDeferredFlush = false;
    InvalidateGraphIndex();
    InvalidateRouteCache();
    clear();
    m_items.clear();
    m_wires.clear();
    m_wireLiveState.clear();
    for (const auto& e : m_graph.items) {
        auto* it = new CfcElementItem(this, e.id);
        addItem(it);
        m_items[e.id] = it;
    }
    for (const auto& c : m_graph.connections) {
        auto* w = new CfcWireItem(this, c.id, /*rebuildNow=*/false);
        addItem(w);
        m_wires[c.id] = w;
    }
    RefreshFeedback();
    for (auto& kv : m_wires) kv.second->Rebuild();
    RefreshJoints(/*invalidateCache=*/false);   // 复用刚填充好的路由缓存，避免重复全图路由
    RefreshPages();       // 可见性与越界标记随图重建
    ApplyOnlineMarks();   // 在线角标随图重建（同 m_undeclared 的重放理由）
}

void CfcScene::SyncWires()
{
    InvalidateGraphIndex();
    InvalidateRouteCache();
    RefreshFeedback();
    for (auto& kv : m_wires) kv.second->Rebuild();
    RefreshJoints(/*invalidateCache=*/false);
    update();
    emit graphChanged();
}

void CfcScene::SyncWiresFor(long elementId)
{
    InvalidateRouteCache();
    // 只重算与该元件相连的线：全选重算在元件多起来后会变成拖动卡顿的主因
    const CfcElement* e = element(elementId);
    if (e == nullptr) { SyncWires(); return; }
    std::set<long> pins;
    for (const auto& p : e->inputs) pins.insert(p.id);
    for (const auto& p : e->outputs) pins.insert(p.id);
    for (const auto& c : m_graph.connections) {
        if (!pins.count(c.sourcePinId) && !pins.count(c.destPinId)) continue;
        auto it = m_wires.find(c.id);
        if (it != m_wires.end()) it->second->Rebuild();
    }
    if (m_trackMoves) {
        // 拖动期间延迟 RefreshJoints 与 graphChanged，松手时一次性合并执行
        m_dragDeferredFlush = true;
        return;
    }
    RefreshJoints();      // 动的线可能正好压在别人的干路上，joint 集跟着变
    emit graphChanged();
}

void CfcScene::FinishMoveDrag()
{
    if (!m_dragDeferredFlush) return;
    m_dragDeferredFlush = false;
    RefreshJoints();
    update();
    emit graphChanged();
}

long CfcScene::InsertElement(Kind kind, const QPointF& at, const QString& initialName)
{
    int ins = 1, outs = 1;
    switch (kind) {
    case Kind::Input: ins = 0; outs = 1; break;
    case Kind::Output: ins = 1; outs = 0; break;
    case Kind::SourceMark: ins = 1; outs = 0; break;
    case Kind::SinkMark: ins = 0; outs = 1; break;
    case Kind::Comment: ins = 0; outs = 0; break;
    case Kind::Page: ins = 0; outs = 0; break;
    case Kind::Selector: ins = 1; outs = 1; break;   // 对侧：入边恒 1，输出脚随便加
    case Kind::Composer: ins = 2; outs = 1; break;   // 逐成员写，起步给两个成员
    case Kind::Jump: ins = 1; outs = 0; break;
    case Kind::Return: ins = 1; outs = 0; break;
    case Kind::Label: ins = 0; outs = 0; break;
    default: break;
    }
    CfcElement e = NewElement(m_graph, kind, ins, outs, initialName);
    e.x = m_snapToGrid ? Snap(at.x()) : at.x();
    e.y = m_snapToGrid ? Snap(at.y()) : at.y();
    // 落在当前页上（对侧同形：页语境之外的旧图 pageId 恒 0，不拦任何判据）
    if (kind != cfc::Page && m_currentPage > 0) e.pageId = m_currentPage;
    // 页一落地就带**真实幅面**：幅面是存档值（见 ElementSize 的 Page 分支），
    // 留 0 的话越界判据会被整体跳过，等于新页永远不出问题
    if (kind == cfc::Page) { e.w = 360.0; e.h = 240.0; }
    // 插入即维持拓扑：对侧也是 TopologicalInsert（[CO]RefactoringAddVariableVisitor.cs 的
    // DoActionFinal），因为**发射序就是 items 序**，插错位置就等于编出错顺序
    const long id = e.id;
    ladderapp::CfcTopologicalInsert(m_graph, e);
    RebuildAll();
    if (auto* it = itemFor(id)) {
        clearSelection();
        it->setSelected(true);
    }
    emit graphChanged();
    return id;
}

long CfcScene::InsertPouBox(const QPointF& at, const QString& pouName,
                            const QStringList& inputNames, const QStringList& outputNames,
                            bool isFunction)
{
    const int ins = std::max(1, static_cast<int>(inputNames.size()));
    const int outs = std::max(1, static_cast<int>(outputNames.size()));
    CfcElement e = NewElement(m_graph, cfc::Box, ins, outs, pouName);
    e.kindOfCall = isFunction ? 1 : 0;
    for (int i = 0; i < inputNames.size() && static_cast<size_t>(i) < e.inputs.size(); ++i)
        e.texts[static_cast<size_t>(i)].text = inputNames[i].toStdString();
    for (int j = 0; j < outputNames.size() && static_cast<size_t>(j) < e.outputs.size(); ++j)
        e.texts[e.inputs.size() + static_cast<size_t>(j)].text = outputNames[j].toStdString();
    e.x = m_snapToGrid ? Snap(at.x()) : at.x();
    e.y = m_snapToGrid ? Snap(at.y()) : at.y();
    if (m_currentPage > 0) e.pageId = m_currentPage;
    const long id = e.id;
    ladderapp::CfcTopologicalInsert(m_graph, e);
    RebuildAll();
    if (auto* it = itemFor(id)) {
        clearSelection();
        it->setSelected(true);
    }
    emit graphChanged();
    return id;
}

bool CfcScene::SetPageGeometry(long pageId, double w, double h,
                               const QString& name, const QString& desc)
{
    if (w < 160.0 || h < 120.0) return false;
    for (auto& e : m_graph.items) {
        if (e.kind != cfc::Page || e.id != pageId) continue;
        e.w = w;
        e.h = h;
        if (!name.isEmpty()) {
            if (e.texts.empty()) e.texts.push_back({m_graph.AllocId(), name.toStdString(), true});
            else e.texts[0].text = name.toStdString();
        }
        if (!desc.isEmpty() || e.texts.size() > 1) {
            while (e.texts.size() < 2) e.texts.push_back({m_graph.AllocId(), {}, true});
            e.texts[1].text = desc.toStdString();
        }
        RebuildAll();
        emit graphChanged();
        return true;
    }
    return false;
}

void CfcScene::RemoveElements(const QVector<long>& ids)
{
    QSet<long> drop(ids.begin(), ids.end());
    if (drop.isEmpty()) return;
    std::set<long> pins;
    for (long id : drop) {
        const CfcElement* e = element(id);
        if (e == nullptr) continue;
        for (const auto& p : e->inputs) pins.insert(p.id);
        for (const auto& p : e->outputs) pins.insert(p.id);
    }
    std::vector<ladderapp::CfcConnection> keep;
    QSet<long> deadWires;
    for (const auto& c : m_graph.connections) {
        if (drop.contains(pinOwnerElement(c.sourcePinId)) || drop.contains(pinOwnerElement(c.destPinId)) ||
            pins.count(c.sourcePinId) || pins.count(c.destPinId)) {
            deadWires.insert(c.id);
            continue;
        }
        keep.push_back(c);
    }
    m_graph.connections = keep;
    std::vector<ladderapp::CfcRoutingPath> kp;
    for (const auto& pt : m_graph.paths)
        if (!deadWires.contains(pt.connectionId)) kp.push_back(pt);
    m_graph.paths = kp;
    std::vector<CfcElement> ki;
    for (const auto& e : m_graph.items)
        if (!drop.contains(e.id)) ki.push_back(e);
    m_graph.items = ki;
    RebuildAll();
    emit graphChanged();
}

bool CfcScene::Connect(long sourcePinId, long destPinId)
{
    if (sourcePinId < 0 || destPinId < 0) return false;
    const long se = pinOwnerElement(sourcePinId);
    const long de = pinOwnerElement(destPinId);
    if (se < 0 || de < 0) return false;
    if (se == de) return false;                 // 自环没有语义（对侧同样不接受）
    // 方向：源必须是输出脚、目标必须是输入脚。画布拖线只从输出起手，但粘贴/脚本/
    // 直连场景接口的路径不保证；反接的线既不会画出颜色也编不出语义，静默丢比
    // "存了一条永远不算的线"好查。
    {
        const auto si = m_pinIndex.constFind(sourcePinId);
        const auto di = m_pinIndex.constFind(destPinId);
        if (si == m_pinIndex.constEnd() || di == m_pinIndex.constEnd()) return false;
        if (si.value().input || !di.value().input) return false;
    }
    // 一个输入脚只允许一条线：fan-in 在 CFC 里由构造不成（[CO]AbstractCFCElement.cs:202-294
    // 的 GetInputConnection 取第一条），这里直接改成"重接"而不是留两条让编译挑。
    // 重接不是"再加一条"：旧连接要连同它的派生状态一起退场 —— 线图元、存盘折线、
    // 在线流量标记。只 erase connections 会留下查不到模型的空线图元（Rebuild 把
    // path 清空 ⇒ 不可见但永久留在 m_wires 里），每重接一次多一个。
    for (auto it = m_graph.connections.begin(); it != m_graph.connections.end(); ++it) {
        if (it->destPinId != destPinId) continue;
        const long oldId = it->id;
        m_graph.connections.erase(it);
        if (auto wit = m_wires.find(oldId); wit != m_wires.end()) {
            removeItem(wit->second);
            delete wit->second;
            m_wires.erase(wit);
        }
        m_graph.paths.erase(
            std::remove_if(m_graph.paths.begin(), m_graph.paths.end(),
                           [oldId](const ladderapp::CfcRoutingPath& p) {
                               return p.connectionId == oldId;
                           }),
            m_graph.paths.end());
        m_wireLiveState.remove(oldId);
        break;
    }
    ladderapp::CfcConnection c;
    c.id = m_graph.AllocId();
    c.sourcePinId = sourcePinId;
    c.destPinId = destPinId;
    m_graph.connections.push_back(c);
    auto* w = new CfcWireItem(this, c.id);
    addItem(w);
    m_wires[c.id] = w;
    SyncWires();
    return true;
}

void CfcScene::RemoveConnections(const QVector<long>& ids)
{
    if (ids.isEmpty()) return;
    QSet<long> drop(ids.begin(), ids.end());
    std::vector<ladderapp::CfcConnection> keep;
    for (const auto& c : m_graph.connections)
        if (!drop.contains(c.id)) keep.push_back(c);
    m_graph.connections = keep;
    std::vector<ladderapp::CfcRoutingPath> kp;
    for (const auto& p : m_graph.paths)
        if (!drop.contains(p.connectionId)) kp.push_back(p);
    m_graph.paths = kp;
    RebuildAll();
    emit graphChanged();
}

// 粘贴子图：所有 id（元件/引脚/文本）重新发号，位置按 offset 平移，内部连接照搬。
// **分两遍做**：先把每个旧 id 映射到一个新号，再落图 —— 一遍做的话，连接可能指到
// 还没换号的那一端（画布看着对、存档里连错元件）。跨选区的线不带过来：半截线
// 只会指向一个不存在的元件，粘出来就是坏图。
QVector<long> CfcScene::PasteSubGraph(const CfcGraph& sub, const QPointF& offset)
{
    QVector<long> newIds;
    if (sub.items.empty()) return newIds;
    std::map<long, long> idMap, pinMap, textMap, groupMap;
    long maxGid = 0;
    std::set<std::string> takenInst;
    auto lowerStr = [](const std::string& s) {
        std::string r = s;
        for (char& ch : r)
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        return r;
    };
    for (const auto& ex : m_graph.items) {
        if (ex.groupId > maxGid) maxGid = ex.groupId;
        if (ex.kind == cfc::Box && !ex.instance().empty())
            takenInst.insert(lowerStr(ex.instance()));
    }
    for (const auto& e : sub.items) {
        idMap[e.id] = m_graph.AllocId();
        if (e.groupId > 0 && groupMap.find(e.groupId) == groupMap.end())
            groupMap[e.groupId] = ++maxGid;
        for (const auto& p : e.inputs) pinMap[p.id] = m_graph.AllocId();
        for (const auto& p : e.outputs) pinMap[p.id] = m_graph.AllocId();
        for (const auto& t : e.texts) textMap[t.id] = m_graph.AllocId();
    }
    for (const auto& src : sub.items) {
        CfcElement e = src;
        e.id = idMap[src.id];
        e.x += offset.x();
        e.y += offset.y();
        if (e.groupId > 0) {
            auto gi = groupMap.find(e.groupId);
            if (gi != groupMap.end()) e.groupId = gi->second;
        }
        // 粘出来的元件落在当前页（页元件自身例外：它自己就是页）
        if (e.kind != cfc::Page && m_currentPage > 0) e.pageId = m_currentPage;
        for (auto& p : e.inputs) { auto i = pinMap.find(p.id); if (i != pinMap.end()) p.id = i->second; }
        for (auto& p : e.outputs) { auto i = pinMap.find(p.id); if (i != pinMap.end()) p.id = i->second; }
        for (auto& t : e.texts) { auto i = textMap.find(t.id); if (i != textMap.end()) t.id = i->second; }
        // 参数与准备参数重分配唯一 ID，避免与源盒碰撞
        for (auto& pp : e.parameters) pp.id = m_graph.AllocId();
        for (auto& pp : e.preparedParameters) pp.id = m_graph.AllocId();
        // 实例盒唯一化实例名（大小写不敏感去重）
        if (e.kind == cfc::Box && !e.instance().empty()) {
            const std::string base = e.instance();
            std::string cand = base;
            int suffix = 1;
            while (takenInst.count(lowerStr(cand)) != 0 && suffix < 10000) {
                cand = base + std::to_string(suffix++);
            }
            if (cand != base) e.setInstance(cand);
            takenInst.insert(lowerStr(cand));
        }
        m_graph.items.push_back(e);
        newIds.push_back(e.id);
    }
    for (const auto& c : sub.connections) {
        const auto si = pinMap.find(c.sourcePinId);
        const auto di = pinMap.find(c.destPinId);
        if (si == pinMap.end() || di == pinMap.end()) continue;
        CfcConnection nc;
        nc.id = m_graph.AllocId();
        nc.sourcePinId = si->second;
        nc.destPinId = di->second;
        m_graph.connections.push_back(nc);
    }
    RebuildAll();
    clearSelection();
    for (long id : newIds)
        if (auto* it = itemFor(id)) it->setSelected(true);
    emit graphChanged();
    return newIds;
}

void CfcScene::SetText(long elementId, int slot, const QString& text)
{
    CfcElement* e = elementMut(elementId);
    if (e == nullptr || slot < 0) return;
    e->EnsureTextSlots();
    for (auto& t : e->texts) if (t.id < 0) t.id = m_graph.AllocId();
    if (static_cast<size_t>(slot) >= e->texts.size()) return;
    e->texts[slot].text = text.toStdString();
    // 提交后按新内容重算尺寸与连线（块名变长会把框撑宽，端点跟着走）
    if (auto* it = itemFor(elementId)) it->RefreshGeometry();
    // 名字闸门问在 CfcEditor::CommitInlineEdit 里、落图之前那一次；这里不重复把关，
    // 否则宿主的"就地声明"对话框会弹两遍（与 FBD 的分工一致）
    InvalidateRouteCache();
    RefreshFeedback();
    for (auto& kv : m_wires) kv.second->Rebuild();
    RefreshJoints(/*invalidateCache=*/false);
    for (auto& kv : m_items) kv.second->update();
    emit graphChanged();
}

bool CfcScene::CanAddPin(const CfcElement& e)
{
    // "复杂元件"：引脚数可变的盒 / 选择器 / 合成器（对侧
    // AddInputPinToComplexElementCommand 的目标就是这一类）。输入/输出/网标/
    // 跳转/标签/返回/注释/页都是定脚（或零脚）元件，加脚没有语义。
    return e.kind == cfc::Box || e.kind == cfc::Selector || e.kind == cfc::Composer;
}

void CfcScene::AddPin(long elementId, bool input)
{
    CfcElement* e = elementMut(elementId);
    if (e == nullptr) return;
    const long pid = m_graph.AllocId();
    if (input) e->AppendInput(); else e->AppendOutput();
    (input ? e->inputs.back() : e->outputs.back()).id = pid;
    for (auto& t : e->texts) if (t.id < 0) t.id = m_graph.AllocId();
    RebuildAll();
    emit graphChanged();
}

void CfcScene::RemovePin(long elementId, bool input, int index)
{
    CfcElement* e = elementMut(elementId);
    if (e == nullptr || index < 0) return;
    const std::vector<ladderapp::CfcPin>& v = input ? e->inputs : e->outputs;
    if (static_cast<size_t>(index) >= v.size()) return;
    if (input) e->RemoveInput(static_cast<size_t>(index));
    else e->RemoveOutput(static_cast<size_t>(index));
    // 同步剪除悬空连线与对应 routing paths
    ladderapp::CfcPruneConnections(m_graph);
    RebuildAll();
    emit graphChanged();
}

void CfcScene::ToggleNegate(long elementId, bool input, int index)
{
    CfcElement* e = elementMut(elementId);
    if (e == nullptr || index < 0) return;
    std::vector<ladderapp::CfcPin>& v = input ? e->inputs : e->outputs;
    if (static_cast<size_t>(index) >= v.size()) return;
    v[index].negated = !v[index].negated;
    if (auto* it = itemFor(elementId)) it->update();
    emit graphChanged();
}

bool CfcScene::SetPinSetReset(long elementId, bool input, int index, int setReset)
{
    CfcElement* e = elementMut(elementId);
    if (e == nullptr || index < 0) return false;
    std::vector<ladderapp::CfcPin>& v = input ? e->inputs : e->outputs;
    if (static_cast<size_t>(index) >= v.size()) return false;
    if (setReset < ladderapp::cfc::SrrAssign || setReset > ladderapp::cfc::SrrRef)
        return false;
    // S=/R=/REF= 是**赋值目标**上的修饰，我方编译只读输出元件那个输入脚的
    // `inputs[0].setReset`（CfcCompiler 里只有一处读它）—— 与 LD 的 S/R 线圈、FBD 的
    // out 节点同一条口径。所以这一组只对"输出元件的输入脚"开放，别的脚点了不生效的
    // 事一律不给摆出来。
    if (setReset != ladderapp::cfc::SrrAssign) {
        if (!input || index != 0) return false;
        if (const CfcElement* t = element(elementId);
            t == nullptr || t->kind != ladderapp::cfc::Output)
            return false;
    }
    if (v[index].setReset == setReset) return false;
    v[index].setReset = setReset;
    if (auto* it = itemFor(elementId)) it->update();
    emit graphChanged();
    return true;
}

bool CfcScene::SetKindOfCall(long elementId, int kind)
{
    CfcElement* e = elementMut(elementId);
    if (e == nullptr || e->kind != ladderapp::cfc::Box) return false;
    // 只放已实现的四形；2/5/6/8/9 是存档兼容位（编译期按"未支持"点名），菜单不摆
    if (kind != ladderapp::cfc::KocOperator && kind != ladderapp::cfc::KocFunction &&
        kind != ladderapp::cfc::KocInstance && kind != ladderapp::cfc::KocSideEffectOnly)
        return false;
    if (e->kindOfCall == kind) return false;
    e->kindOfCall = kind;
    if (auto* it = itemFor(elementId)) { it->RefreshGeometry(); it->update(); }
    emit graphChanged();
    return true;
}

// 可扩展输入：对侧按盒类型给白名单（BoxTreePainter.CanInsertInput 把 AND/OR/XOR/
// ADD/MUL/MIN/MAX 与转换/字符串族同列），我方这个判据就在模型字段上。
bool CfcScene::CanExtendInputs(const CfcElement& e) const
{
    return e.kind == ladderapp::cfc::Box && e.containsExtensibleInputs;
}

bool CfcScene::AddExtensibleInput(long elementId)
{
    const CfcElement* e = element(elementId);
    if (e == nullptr || !CanExtendInputs(*e)) return false;
    AddPin(elementId, true);
    return true;
}

bool CfcScene::RemoveExtensibleInput(long elementId)
{
    const CfcElement* e = element(elementId);
    if (e == nullptr || !CanExtendInputs(*e)) return false;
    if (e->inputs.size() < 2) return false;
    // 从最后一个往后摘：可扩展输入是接在正式形参后面的连续一段
    const int last = static_cast<int>(e->inputs.size()) - 1;
    RemovePin(elementId, true, last);
    return true;
}

// EN/ENO 门（对侧 SingleEnEnoAction）：开 = 0 号位插一枚 EN 输入脚 + 一枚 ENO 输出脚，
// 关 = 摘掉这两枚。规则在模型（CfcSetEnEno）—— 编译器按 inputs[0]/outputs[0] 认 EN/ENO，
// 只翻 enEno 标志会让原来的 0 号脚被重新解释成 EN，语义整体错位。
// 运算符盒没有调用体（编译期点名"EN/ENO 门只对有调用体的盒有意义"），这里就不给开。
bool CfcScene::SetEnEno(long elementId, bool on, QString* why)
{
    CfcElement* e = elementMut(elementId);
    if (e == nullptr || e->kind != ladderapp::cfc::Box) {
        if (why != nullptr) *why = tr("只有功能块盒能开 EN/ENO");
        return false;
    }
    std::string convProbe;
    if (ladderapp::CfcFindOperator(e->name()) != nullptr ||
        ladderapp::CfcIsConversionName(e->name(), convProbe)) {
        if (why != nullptr)
            *why = tr("运算符盒没有调用体，开不了 EN/ENO（对侧同一条报错）");
        return false;
    }
    std::string mwhy;
    if (!ladderapp::CfcSetEnEno(m_graph, elementId, on, &mwhy)) {
        if (why != nullptr) *why = QString::fromStdString(mwhy);
        return false;
    }
    RebuildAll();
    emit graphChanged();
    return true;
}

int CfcScene::RemoveUnusedPins(long elementId)
{
    CfcElement* e = elementMut(elementId);
    if (e == nullptr || !CanExtendInputs(*e)) return 0;
    // 镂空：中间的空脚也摘（连线按引脚 id 存，摘脚不挪任何连线的挂点；规则与判据在
    // CfcRemoveUnusedInputPins）。逆序摘到"还剩 2 个输入脚"为止（AND/OR 最少两元；
    // 可扩展段就是第 3 脚往后）。摘到了才重画/广播 —— 一个都没摘不置脏。
    const int removed = ladderapp::CfcRemoveUnusedInputPins(m_graph, elementId, 2);
    if (removed <= 0) return 0;
    RebuildAll();
    emit graphChanged();
    return removed;
}

bool CfcScene::ApproveName(const QString& text, QWidget* parent)
{
    if (!m_nameGate) return true;
    return m_nameGate(text, parent);
}

// ---- 在线监视 / 调试（P6）----

// 元件上能显示值芯片的"操作数名"：只有文本本身是**简单标识符**的元件才有单个
// 可监视的操作数（输入元件的文本就是表达式，`x + 1` 这种没有单个值可显示）。
QString CfcScene::OperandNameOf(const CfcElement& e)
{
    QString t;
    switch (e.kind) {
    case cfc::Input:
    case cfc::Output:
        t = QString::fromStdString(e.name());
        break;
    case cfc::SourceMark:
    case cfc::SinkMark:
        t = e.texts.empty() ? QString() : QString::fromStdString(e.texts[0].text);
        break;
    default:
        return QString();
    }
    t = t.trimmed();
    if (t.isEmpty()) return QString();
    const QChar c0 = t.at(0);
    if (!(c0.isLetter() || c0 == QLatin1Char('_'))) return QString();   // 简单标识符判据
    for (int i = 1; i < t.size(); ++i) {
        const QChar c = t.at(i);
        if (!(c.isLetterOrNumber() || c == QLatin1Char('_'))) return QString();
    }
    return t;
}

static std::map<std::string, std::string> LoweredKeys(
    const std::map<std::string, std::string>& in)
{
    std::map<std::string, std::string> out;
    for (const auto& kv : in) {
        std::string k = kv.first;
        for (auto& c : k) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        out[k] = kv.second;
    }
    return out;
}

// 旧入口（自检/兼容）的 std::map -> 共享表形态；宿主每帧直接给 Lowered 版本。
static QMap<QString, QString> LoweredQMap(const std::map<std::string, std::string>& in)
{
    QMap<QString, QString> out;
    for (const auto& kv : in)
        out.insert(QString::fromStdString(kv.first).toLower(),
                   QString::fromStdString(kv.second));
    return out;
}

// 把三张在线表摊到图元（LoadGraph / RebuildAll 之后也要调 —— 同 m_undeclared 的理由：
// 切页/撤销回放不该把角标弄丢）
void CfcScene::ApplyOnlineMarks()
{
    for (auto& kv : m_items) {
        CfcElementItem* it = kv.second;
        const CfcElement* e = element(kv.first);
        if (it == nullptr || e == nullptr) continue;
        const QString k = OperandNameOf(*e).toLower();
        const auto li = m_liveText.constFind(k);
        it->setLive(k.isEmpty() || li == m_liveText.constEnd() ? QString() : li.value());
        const std::string ks = k.toStdString();   // 强制/准备两张表仍是 std::map 口径
        const auto pi = m_prepared.find(ks);
        it->setForceMark(!ks.empty() && m_forced.count(ks) > 0,
                         pi != m_prepared.end() ? QString::fromStdString(pi->second)
                                                : QString());
        const auto bi = m_breakpoints.find(kv.first);
        it->setBreakpointState(bi == m_breakpoints.end() ? 0 : bi->second);
    }
}

void CfcScene::SetLiveValues(const std::map<std::string, std::string>& lowerText)
{
    SetLiveValuesLowered(LoweredQMap(lowerText));
}

// 共享帧表的入口（宿主一帧只建一张小写表，见 EditorWindow::BuildLiveQ）。
// 先判等再摊：同值重推是稳态的绝对多数，以前整表重建 LoweredKeys 的代价就这么白付了。
// 返回 true = 表变了、图元与连线已重算。
bool CfcScene::SetLiveValuesLowered(const QMap<QString, QString>& live)
{
    if (m_liveText == live) return false;
    m_liveText = live;
    for (auto& kv : m_items) {
        CfcElementItem* it = kv.second;
        const CfcElement* e = element(kv.first);
        if (it == nullptr || e == nullptr) continue;
        const QString k = OperandNameOf(*e).toLower();
        const auto li = m_liveText.constFind(k);
        // CfcElementItem::setLive 内部已判等，仅值变化的元件才触发 update()
        it->setLive(k.isEmpty() || li == m_liveText.constEnd() ? QString() : li.value());
    }
    for (auto& kv : m_wires) {
        bool hot = false;
        const int state = WireLiveHot(kv.first, hot) ? (hot ? 1 : 0) : -1;
        const auto prev = m_wireLiveState.constFind(kv.first);
        if (prev == m_wireLiveState.constEnd() || prev.value() != state) {
            m_wireLiveState.insert(kv.first, state);
            kv.second->update();   // 仅流量状态发生变化的导线才重绘
        }
    }
    return true;
}

void CfcScene::SetForceMarks(const std::map<std::string, std::string>& forced,
                             const std::map<std::string, std::string>& prepared)
{
    m_forced = LoweredKeys(forced);
    m_prepared = LoweredKeys(prepared);
    ApplyOnlineMarks();
}

bool CfcScene::IsForced(const QString& name) const
{
    if (name.isEmpty()) return false;
    return m_forced.count(name.toLower().toStdString()) > 0;
}

QString CfcScene::LiveTextOf(const QString& name) const
{
    if (name.isEmpty()) return QString();
    const auto it = m_liveText.constFind(name.toLower());
    return it == m_liveText.constEnd() ? QString() : it.value();
}

void CfcScene::SetBreakpoints(const std::map<long, int>& states)
{
    m_breakpoints = states;
    ApplyOnlineMarks();
}

// F9 三态：无 -> 启用 -> 禁用 -> 无（与 FBD 同口径）。整批选中按**第一个**选中元件的
// 当前态决定下一个态，一次点击把整批推到同一个态。
bool CfcScene::ToggleBreakpointOnSelected(QString* why)
{
    QVector<long> sel;
    for (auto* it : selectedItems())
        if (auto* e = dynamic_cast<CfcElementItem*>(it)) sel.push_back(e->elementId());
    if (sel.isEmpty()) {
        if (why != nullptr) *why = QObject::tr("先在画布上选中元件");
        return false;
    }
    for (long id : sel) {
        const CfcElement* e = element(id);
        if (e == nullptr) continue;
        // 注释 / 页 / 连接标号纯属非执行装饰或别名，不产生指令，不允许下断点
        if (e->kind == cfc::Page || e->kind == cfc::Comment ||
            e->kind == cfc::SourceMark || e->kind == cfc::SinkMark) {
            if (why != nullptr) *why = QObject::tr("注释、页或连接标号不产生指令，无法设置断点");
            return false;
        }
    }
    const auto it0 = m_breakpoints.find(sel.front());
    const int cur = it0 == m_breakpoints.end() ? 0 : it0->second;
    const int next = cur == 0 ? 1 : (cur == 1 ? 2 : 0);
    for (long id : sel) {
        if (next == 0) m_breakpoints.erase(id);
        else m_breakpoints[id] = next;
    }
    ApplyOnlineMarks();
    return true;
}

void CfcScene::ClearBreakpoints()
{
    if (m_breakpoints.empty()) return;
    m_breakpoints.clear();
    ApplyOnlineMarks();
}

// 连线按流量着色（近似）：这条线的值 = 源元件输出的值。只有"源元件文本是简单操作数
// 且其值已知"时才知道（盒的输出是形参槽，运行时快照里没有单脚值）—— 未知就返回 false
// 让画布落回中性色，不猜。
bool CfcScene::WireLiveHot(long connectionId, bool& hot) const
{
    const CfcConnection* c = connection(connectionId);
    if (c == nullptr) return false;
    const CfcElement* src = element(pinOwnerElement(c->sourcePinId));
    if (src == nullptr) return false;
    const std::string nm = OperandNameOf(*src).toLower().toStdString();
    if (nm.empty()) return false;
    const auto li = m_liveText.constFind(QString::fromStdString(nm));
    if (li == m_liveText.constEnd()) return false;
    const QString v = li.value().trimmed().toUpper();
    hot = !(v.isEmpty() || v == QLatin1String("FALSE") || v == QLatin1String("0"));
    return true;
}

void CfcScene::drawForeground(QPainter* p, const QRectF& rect)
{
    QGraphicsScene::drawForeground(p, rect);
    // 分组框：每个组的成员包围盒外扩 6px 画一个虚线圆角框（纯显示，不改模型）。
    // 画在 drawForeground 而不是做成图元 —— 组框是派生显示物，不该进 items（进去就
    // 改发射序了，与 §6.3 的取舍同一条理由）。
    for (const auto& grp : Groups()) {
        QRectF box;
        bool any = false;
        for (long id : grp.second) {
            auto it = m_items.find(id);
            if (it == m_items.end() || !it->second->isVisible()) continue;
            const QRectF r = it->second->sceneBoundingRect();
            box = any ? box.united(r) : r;
            any = true;
        }
        if (!any) continue;
        p->setPen(QPen(DarkCanvas() ? QColor(0x8A, 0x9A, 0xB8) : QColor(0x5A, 0x6A, 0x88),
                       1.0, Qt::DashLine));
        p->setBrush(Qt::NoBrush);
        p->drawRoundedRect(box.adjusted(-6, -6, 6, 6), 4, 4);
    }
    // 影子图元（P9 合并 diff）：另一侧独有的元件画成灰色虚线幽灵，
    // 让差量在**原位**可见（对侧 CFCShadowElementCell 同旨）。
    for (const auto& sh : m_shadows) {
        const QRectF box(sh.x - 6, sh.y - 6,
                         (sh.w > 0 ? sh.w : 60) + 12, (sh.h > 0 ? sh.h : 40) + 12);
        p->setPen(QPen(QColor(0x9A, 0x9A, 0x9A), 1.2, Qt::DashLine));
        p->setBrush(QColor(0x9A, 0x9A, 0x9A, 0x18));
        p->drawRect(box);
        p->setBrush(Qt::NoBrush);
        const QString label = QString::fromStdString(sh.label);
        if (!label.isEmpty()) {
            p->setPen(QColor(0x8A, 0x8A, 0x8A));
            p->drawText(box.adjusted(4, 2, -4, -2), Qt::AlignTop | Qt::AlignHCenter, label);
        }
    }
    if (m_dragPin < 0) return;
    const QPointF from = pinAbsPos(m_dragPin);
    if (from.isNull()) return;
    p->setPen(QPen(QColor(80, 170, 255), 1.2, Qt::DashLine));
    p->drawLine(from, m_dragTo);
    Q_UNUSED(rect);
}

void CfcScene::SetShadows(std::vector<ladderapp::CfcShadow> shadows)
{
    m_shadows = std::move(shadows);
    update();
}

void CfcScene::ClearShadows()
{
    if (m_shadows.empty()) return;
    m_shadows.clear();
    update();
}

// ---- 页：可见性、归属、页序、越界 ----
// 模型里页就是 items 中的一个元件，元素靠 pageId 归属；"当前页"只是投影选择，
// 不改模型内容（除显式改归属/页序），所以切页不进撤销栈、也不会让存档字节变化。
namespace {

bool ElementOnShownPage(const CfcElement& e, long currentPage) {
    if (currentPage < 0) return true;                       // 全部页
    if (e.kind == cfc::Page) return e.id == currentPage;    // 只留当前页那一格页框
    return e.pageId == currentPage;
}

} // namespace

std::vector<long> CfcScene::pageIds() const {
    return ladderapp::CfcPageIds(m_graph);
}

QVector<long> CfcScene::elementsOutsidePage(long pageId) const {
    QVector<long> out;
    for (long id : ladderapp::CfcElementsOutsidePage(m_graph, pageId)) out.push_back(id);
    return out;
}

void CfcScene::RefreshDerived() {
    // 编号集合与对侧 FillExecutionOrderTableVisitor 一致：只有"产出语句"的元件占号
    // （输入元件/网标/注释/页/选择器不占），所以画布上的徽标就是发射序本身
    m_orderBadge.clear();
    int n = 0;
    for (const auto& e : m_graph.items) {
        switch (e.kind) {
        case cfc::Box: case cfc::Composer: case cfc::Jump:
        case cfc::Label: case cfc::Output: case cfc::Return:
            m_orderBadge[e.id] = n++;
            break;
        default:
            break;
        }
    }
}

void CfcScene::RefreshPages() {
    // 先把图元算出来的尺寸/位置回灌模型：越界判据要看页的幅面和元件的包围盒，
    // 而尺寸是由内容派生的（只有 Graph() 会把它们写进模型）。不同步就会拿着
    // w=h=0 去判，等于每个新画的图都"没有越界"。
    m_graph = Graph();
    m_outsidePages.clear();
    for (long pid : ladderapp::CfcPageIds(m_graph))
        if (!ladderapp::CfcElementsOutsidePage(m_graph, pid).empty())
            m_outsidePages.insert(pid);
    RefreshDerived();
    ApplyPageVisibility();
}

void CfcScene::ApplyPageVisibility() {
    for (auto& kv : m_items) {
        const CfcElement* e = element(kv.first);
        if (e == nullptr) continue;
        kv.second->setVisible(ElementOnShownPage(*e, m_currentPage));
    }
    std::map<long, CfcGraph::PinRef> pins;
    std::map<long, const CfcConnection*> a, b;
    m_graph.BuildIndex(pins, a, b);
    for (auto& kv : m_wires) {
        const CfcConnection* c = nullptr;
        for (const auto& cc : m_graph.connections)
            if (cc.id == kv.first) { c = &cc; break; }
        if (c == nullptr) { kv.second->setVisible(false); continue; }
        bool vis = true;
        for (long pinId : {c->sourcePinId, c->destPinId}) {
            auto pit = pins.find(pinId);
            if (pit == pins.end() || pit->second.elementIndex < 0 ||
                static_cast<size_t>(pit->second.elementIndex) >= m_graph.items.size()) {
                vis = false;
                break;
            }
            if (!ElementOnShownPage(m_graph.items[pit->second.elementIndex], m_currentPage))
                vis = false;
        }
        kv.second->setVisible(vis);
    }
    update();
}

void CfcScene::SetCurrentPage(long pageId) {
    m_currentPage = pageId;
    ApplyPageVisibility();
}

bool CfcScene::MovePage(long pageId, int delta) {
    CfcGraph g = m_graph;
    if (!ladderapp::CfcMovePage(g, pageId, delta)) return false;
    m_graph = g;
    RebuildAll();
    emit graphChanged();
    return true;
}

bool CfcScene::SetElementPage(long elementId, long pageId) {
    CfcElement* e = elementMut(elementId);
    if (e == nullptr || e->kind == cfc::Page || e->pageId == pageId) return false;
    e->pageId = pageId;
    RefreshPages();
    emit graphChanged();
    return true;
}

bool CfcScene::MoveSelectedToPage(long pageId) {
    QVector<long> ids;
    for (auto* it : selectedItems())
        if (auto* e = dynamic_cast<CfcElementItem*>(it)) ids.push_back(e->elementId());
    bool changed = false;
    for (long id : ids)
        if (SetElementPage(id, pageId)) changed = true;
    return changed;
}

bool CfcScene::JumpToMarkNeighbor(long elementId, std::string& why) {
    const CfcElement* e = element(elementId);
    if (e == nullptr) { why = "元件不存在"; return false; }
    const long page = ladderapp::CfcMarkNeighborPage(m_graph, *e, why);
    if (page < 0) {
        // 跳不动也要说清楚为什么（"找不到同名的源连接标号"这类话只有画布上看得见，
        // 塞进消息面板用户不知道是哪个元件说的）
        QToolTip::showText(QCursor::pos(), QString::fromStdString(why));
        return false;
    }
    emit pageJumpRequested(page);
    return true;
}

// ============================ CfcView ============================

class CfcView : public QGraphicsView
{
public:
    CfcView(CfcScene* scene, CfcEditor* ed, QWidget* parent = nullptr)
        : QGraphicsView(parent), m_scene(scene), m_editor(ed)
    {
        setScene(scene);
        setFrameShape(QFrame::NoFrame);
        setRenderHint(QPainter::Antialiasing, true);
        setDragMode(QGraphicsView::RubberBandDrag);
        setTransformationAnchor(AnchorUnderMouse);
        setBackgroundBrush(Canvas::Color(Canvas::Fbd, Canvas::FbdBg));
        setCacheMode(QGraphicsView::CacheBackground);
        setViewportUpdateMode(QGraphicsView::SmartViewportUpdate);
        setAcceptDrops(true);   // 工具箱拖放落点（cfc: 载荷）
    }

protected:
    void changeEvent(QEvent* ev) override
    {
        QGraphicsView::changeEvent(ev);
        if (ev->type() == QEvent::PaletteChange ||
            ev->type() == QEvent::ApplicationPaletteChange) {
            setBackgroundBrush(Canvas::Color(Canvas::Fbd, Canvas::FbdBg));
            if (scene() != nullptr) scene()->update();
            viewport()->update();
        }
    }
    void wheelEvent(QWheelEvent* ev) override
    {
        // 与 FBD/SFC 统一：Ctrl+滚轮缩放并限制在 [0.25, 4.0]，普通滚轮正常滚动画布
        if ((ev->modifiers() & Qt::ControlModifier) != 0) {
            if (m_editor != nullptr && m_editor->InlineEditing())
                m_editor->CommitInlineEdit();
            const double cur = transform().m11();
            const double f = ev->angleDelta().y() > 0 ? 1.15 : 1.0 / 1.15;
            const double next = cur * f;
            if (next >= 0.25 && next <= 4.0) scale(f, f);
            ev->accept();
            return;
        }
        QGraphicsView::wheelEvent(ev);
    }
    void mousePressEvent(QMouseEvent* ev) override
    {
        const bool locked = (m_editor != nullptr && m_editor->EditLocked()) ||
                            (m_scene != nullptr && m_scene->Locked());
        // 控制点拖动：左键落在某条连线的控制点上就抓住它（先压一次撤销快照，
        // 拖动过程只改几何、不再压栈 —— 一次拖动 = 一步撤销）。
        if (!locked && ev->button() == Qt::LeftButton && m_scene != nullptr) {
            const QPointF sp = mapToScene(ev->pos());
            const long w = m_scene->WireAt(sp, 8.0);
            if (w >= 0) {
                const int cp = m_scene->ControlPointAt(w, sp, 8.0);
                if (cp >= 0) {
                    // 等鼠标真正移动后再压撤销快照，避免单击控制点留下空撤销步
                    m_cpConn = w;
                    m_cpIndex = cp;
                    m_cpMoved = false;
                    ev->accept();
                    return;
                }
                // 线段拖动：落在**可拖段**（两端不是干线结点、不碰引脚）上就抓住它。
                // 不可拖的段不接 —— 交还基类，保持点击选中/框选的原语义。
                const int seg = m_scene->SegmentAt(w, sp, 8.0);
                if (seg >= 0 && m_scene->CanDragSegment(w, seg)) {
                    m_segConn = w;
                    m_segIndex = seg;
                    m_segStart = sp;
                    m_segApplied = 0;
                    m_segMoved = false;
                    ev->accept();
                    return;
                }
            }
        }
        // 鼠标工具（输入/输出引脚）：左键落在可加脚的元件上就加一脚。
        // 命中才消费事件 —— 落空时照旧走基类（框选/点选），不让工具"吞掉"画布操作。
        if (!locked && ev->button() == Qt::LeftButton && m_editor != nullptr &&
            m_scene != nullptr && m_scene->Tool() != CfcTool::Select) {
            const bool input = (m_scene->Tool() == CfcTool::AddInputPin);
            if (m_editor->AddPinAt(mapToScene(ev->pos()), input)) {
                ev->accept();
                return;
            }
        }
        // 拖动记账起点：只在真正交由基类拖动图元时开启，避免早退分支泄漏跟踪状态
        if (!locked && ev->button() == Qt::LeftButton && m_scene != nullptr) {
            m_scene->BeginMoveTracking();
            if (m_editor != nullptr) m_editor->CacheMoveSnapshot();
        }
        QGraphicsView::mousePressEvent(ev);
    }
    void mouseMoveEvent(QMouseEvent* ev) override
    {
        if (m_cpConn >= 0 && m_scene != nullptr) {
            if (!m_cpMoved) {
                if (m_editor != nullptr) m_editor->PushUndoSnapshot();
                m_cpMoved = true;
            }
            m_scene->MoveControlPointOn(m_cpConn, m_cpIndex, mapToScene(ev->pos()));
            ev->accept();
            return;
        }
        if (m_segConn >= 0 && m_scene != nullptr) {
            const QPointF sp = mapToScene(ev->pos());
            // 超过阈值才算拖动：一次"按下-松手"仍是点击（选中），不是误拖
            if (!m_segMoved && (sp - m_segStart).manhattanLength() > 4.0) {
                if (m_editor != nullptr) m_editor->PushUndoSnapshot();   // 一次拖动 = 一步撤销
                m_segMoved = true;
            }
            if (m_segMoved) {
                // 增量位移：模型侧 CfcMoveSegment 是 ±delta，传全量会累积
                const std::vector<ladderapp::CfcPoint> pts = m_scene->RouteFor(m_segConn);
                if (m_segIndex + 1 < static_cast<int>(pts.size())) {
                    const bool horiz = pts[static_cast<size_t>(m_segIndex)].y ==
                                       pts[static_cast<size_t>(m_segIndex) + 1].y;
                    const int want = horiz
                        ? static_cast<int>(std::lround(sp.y())) - static_cast<int>(std::lround(m_segStart.y()))
                        : static_cast<int>(std::lround(sp.x())) - static_cast<int>(std::lround(m_segStart.x()));
                    const int d = want - m_segApplied;
                    if (d != 0 && m_scene->MoveSegmentOn(m_segConn, m_segIndex, d))
                        m_segApplied += d;
                }
            }
            ev->accept();
            return;
        }
        if (m_scene && m_scene->dragSourcePin() >= 0)
            m_scene->SetDragCursor(mapToScene(ev->pos()));
        QGraphicsView::mouseMoveEvent(ev);
    }
    void mouseReleaseEvent(QMouseEvent* ev) override
    {
        if (m_cpConn >= 0) {
            m_cpConn = -1;
            m_cpIndex = -1;
            m_cpMoved = false;
            ev->accept();
            return;
        }
        if (m_segConn >= 0) {
            if (!m_segMoved && m_scene != nullptr) {
                // 没拖过的按下 = 点击选中这条线（与基类点选元件的语义对齐）
                if (QGraphicsItem* w = m_scene->itemForWire(m_segConn)) w->setSelected(true);
            }
            m_segConn = -1;
            m_segIndex = -1;
            m_segMoved = false;
            ev->accept();
            return;
        }
        if (ev->button() == Qt::LeftButton && m_scene && m_scene->dragSourcePin() >= 0) {
            const QPointF sp = mapToScene(ev->pos());
            // 遍历叠放的全部图元：防止既有连线/注释压在目标输入引脚上方导致 itemAt 失败
            for (QGraphicsItem* gi : m_scene->items(sp)) {
                auto* it = dynamic_cast<CfcElementItem*>(gi);
                if (it == nullptr) continue;
                const int in = it->inputPinAt(it->mapFromScene(sp));
                const CfcElement* e = m_scene->element(it->elementId());
                if (in >= 0 && e != nullptr && static_cast<size_t>(in) < e->inputs.size()) {
                    // 走编辑器入口（不是 scene->Connect）：连线要进撤销栈。挂到
                    // 已占用输入脚 = 重接，同样算一步改图。
                    if (m_editor != nullptr)
                        m_editor->ConnectPins(m_scene->dragSourcePin(), e->inputs[in].id);
                    else
                        m_scene->Connect(m_scene->dragSourcePin(), e->inputs[in].id);
                    break;
                }
            }
            m_scene->EndPinDrag();
        }
        QGraphicsView::mouseReleaseEvent(ev);
        // 松手收尾：合并拖动期间延迟的 RefreshJoints/graphChanged，确实移动时压撤销栈并按"贴合引脚自动连"补线。
        if (ev->button() == Qt::LeftButton && m_scene != nullptr && m_editor != nullptr) {
            const QVector<long> moved = m_scene->TakeMovedIds();
            m_scene->FinishMoveDrag();
            if (!moved.isEmpty()) {
                m_editor->CommitMoveUndoSnapshot();
                m_editor->AutoConnectAfterDrag(moved);
            } else {
                m_editor->ClearMoveSnapshot();
            }
        }
    }
    // 双击连线 = 在那一点插一个控制点（CODESYS 的路由控制点就是双击连线加的）。
    // 落在元件上时不抢 —— 元件的双击有自己的语义（打开源码/就地编辑）。
    void mouseDoubleClickEvent(QMouseEvent* ev) override
    {
        const bool locked = (m_editor != nullptr && m_editor->EditLocked()) ||
                            (m_scene != nullptr && m_scene->Locked());
        if (!locked && ev->button() == Qt::LeftButton && m_scene != nullptr &&
            dynamic_cast<CfcElementItem*>(itemAt(ev->pos())) == nullptr) {
            const QPointF sp = mapToScene(ev->pos());
            const long w = m_scene->WireAt(sp, 6.0);
            if (w >= 0 && m_scene->ControlPointAt(w, sp, 8.0) < 0) {
                // 干线结点处不下控制点（对侧 GfxEdAdapter 口径）：joint 是共享干路的
                // 分叉点，在那里下锚会把别人的干路一起掰弯。先判后压快照 ——
                // 拒绝了就不该在撤销栈里留一步空的。
                if (m_scene->IsJointPoint(sp, 6.0)) {
                    if (m_editor != nullptr)
                        emit m_editor->hintMessage(
                            tr("干线结点处不能添加控制点（该段被多条连线共享）。"));
                    ev->accept();
                    return;
                }
                if (m_editor != nullptr) m_editor->PushUndoSnapshot();
                m_scene->AddControlPointOn(w, sp);
                ev->accept();
                return;
            }
        }
        QGraphicsView::mouseDoubleClickEvent(ev);
    }
    void contextMenuEvent(QContextMenuEvent* ev) override
    {
        if (m_editor) m_editor->showContextMenu(ev->pos());
    }
    // F9 抢键用合成 ShortcutOverride 直判：窗口级的"连接运行"也吃 F9，不先声明
    // 就会被它抢走（与 FBD/SFC/LD 三画布同一条铁律）。
    bool event(QEvent* ev) override
    {
        if (ev->type() == QEvent::ShortcutOverride) {
            auto* ke = static_cast<QKeyEvent*>(ev);
            if (ke->key() == Qt::Key_F9 && ke->modifiers() == Qt::NoModifier) {
                ev->accept();
                return true;
            }
        }
        return QGraphicsView::event(ev);
    }
    void keyPressEvent(QKeyEvent* ev) override
    {
        if (m_editor != nullptr) {
            if (ev->key() == Qt::Key_Delete) {
                m_editor->DeleteSelected();
                ev->accept();
                return;
            }
            if (ev->key() == Qt::Key_F9 && ev->modifiers() == Qt::NoModifier) {
                // 无选中 -> 状态栏提示（不弹模态框），与 FBD/SFC 同一出口
                m_editor->ToggleBreakpoint();
                ev->accept();
                return;
            }
        }
        QGraphicsView::keyPressEvent(ev);
    }
    // ---- 工具箱拖放（cfc: 载荷；非 cfc: 一律拒绝，别给"能放"的假光标）----
    // 与 SFC 的 eventFilter 同一口径：DragEnter/DragMove/Drop 在 Qt6 都走 QDropEvent 基类。
    void dragEnterEvent(QDragEnterEvent* ev) override { ClaimDrag(ev, false); }
    void dragMoveEvent(QDragMoveEvent* ev) override { ClaimDrag(ev, false); }
    void dropEvent(QDropEvent* ev) override { ClaimDrag(ev, true); }

private:
    void ClaimDrag(QDropEvent* ev, bool drop)
    {
        if (m_editor != nullptr && m_editor->EditLocked()) return;
        const QString role = [&] {
            if (!ev->mimeData()->hasFormat(QLatin1String(ToolboxWidget::DragMime())))
                return QString();
            return QString::fromUtf8(
                ev->mimeData()->data(QLatin1String(ToolboxWidget::DragMime())));
        }();
        if (!role.startsWith(QStringLiteral("cfc:"))) return;   // 让基类拒掉
        ev->acceptProposedAction();
        if (!drop || m_editor == nullptr) return;
        const QPointF at = mapToScene(ev->position().toPoint());
        const QString what = role.mid(4);
        if (what == QLatin1String("tool.inpin")) { m_editor->AddPinAt(at, true); return; }
        if (what == QLatin1String("tool.outpin")) { m_editor->AddPinAt(at, false); return; }
        if (what == QLatin1String("tool.select")) return;      // 指针工具拖放无意义
        m_editor->InsertAt(at, what);
    }

    CfcScene* m_scene;
    CfcEditor* m_editor;
    long m_cpConn = -1;    // 正在拖的控制点所属连线（-1 = 没在拖）
    int m_cpIndex = -1;
    bool m_cpMoved = false;
    // 线段拖动（对侧 MoveConnectionLineAction）：按下落在可拖段上即抓住该段，
    // 位移超阈值才算"拖过"（否则松手时按点击处理 = 选中这条线）。
    long m_segConn = -1;
    int m_segIndex = -1;
    QPointF m_segStart;     // 按下点（scene 坐标）
    int m_segApplied = 0;   // 已应用的位移（增量式，避免累积）
    bool m_segMoved = false;
};

// ============================ CfcEditor ============================

CfcEditor::CfcEditor(QWidget* parent) : QWidget(parent)
{
    m_scene = new CfcScene(this);
    m_view = new CfcView(m_scene, this);
    m_inline = new QLineEdit(m_view->viewport());
    m_inline->setObjectName(QStringLiteral("cfcInlineEdit"));
    m_inline->installEventFilter(this);
    m_inline->hide();
    m_inlineBtn = new QToolButton(m_view->viewport());
    m_inlineBtn->setObjectName(QStringLiteral("cfcInlineAssistBtn"));
    m_inlineBtn->setText(QStringLiteral("…"));
    m_inlineBtn->setToolTip(tr("输入助手（F2 / Ctrl+Space）"));
    m_inlineBtn->setFocusPolicy(Qt::NoFocus);
    m_inlineBtn->hide();
    connect(m_inlineBtn, &QToolButton::clicked, this, [this] {
        if (!InlineEditing() || !m_inlineAssist) return;
        const CfcElement* e = m_scene->element(m_inlineItem->elementId());
        const bool isBoxType = (e != nullptr && e->kind == cfc::Box &&
                                static_cast<size_t>(m_inlineSlot) == e->inputs.size() + e->outputs.size());
        m_inlineAsstBusy = true;
        QString picked;
        const bool ok = m_inlineAssist(m_inline->text(), isBoxType, &picked, m_view);
        m_inlineAsstBusy = false;
        if (ok && !picked.isEmpty() && InlineEditing()) {
            m_inline->setText(picked);
            m_inline->selectAll();
        }
        if (InlineEditing()) m_inline->setFocus();
    });
    connect(m_inline, &QLineEdit::returnPressed, this, &CfcEditor::onInlineCommitted);
    connect(m_inline, &QLineEdit::editingFinished, this, [this] {
        if (m_inlineAsstBusy) return;
        if (m_inlineItem != nullptr) CommitInlineEdit();
    });
    connect(m_scene, &CfcScene::aboutToRebuild, this, &CfcEditor::AbortInlineEdit);
    if (m_view->horizontalScrollBar() != nullptr)
        connect(m_view->horizontalScrollBar(), &QScrollBar::valueChanged, this, [this] {
            if (InlineEditing()) CommitInlineEdit();
        });
    if (m_view->verticalScrollBar() != nullptr)
        connect(m_view->verticalScrollBar(), &QScrollBar::valueChanged, this, [this] {
            if (InlineEditing()) CommitInlineEdit();
        });
    connect(m_scene, &CfcScene::inlineEditRequested, this, &CfcEditor::BeginInlineEdit);
    connect(m_scene, &CfcScene::pouSourceRequested, this, &CfcEditor::pouSourceRequested);
    // 跳页是**视图选择**而不是改图：不进撤销栈、不动存档字节
    connect(m_scene, &CfcScene::pageJumpRequested, this, [this](long pageId) {
        m_scene->SetCurrentPage(pageId);
    });
    connect(m_scene, &CfcScene::graphChanged, this, [this] {
        // 编辑锁：在线态不许改图（与 FBD 的 SetEditLocked 同一道闸）；
        // 同时把"图变了"转给宿主 —— 不转的话 CFC 改动不会让工程置脏（关闭时静默丢改动）
        if (!m_editLocked) emit contentChanged();
        // 绕行失败的线（对侧记 _unroutableConnections）：条数变了才提示一次。
        // 静默回退候选是最难归因的"没反应"，这里至少让人看见"哪里绕不开"。
        const int bad = m_scene->RouteConflictCount();
        if (bad > 0 && bad != m_lastRouteConflicts) {
            emit hintMessage(tr("自动绕行失败：%1 条连线被障碍阻挡，已用简化折线"
                                "（右键连线→锁定/拖段可手动调整）").arg(bad));
        }
        m_lastRouteConflicts = bad;
    });

    auto* lay = new QVBoxLayout(this);
    lay->setContentsMargins(0, 0, 0, 0);
    lay->addWidget(m_view);
    setFocusPolicy(Qt::StrongFocus);
}

CfcEditor::~CfcEditor() = default;

void CfcEditor::LoadFrom(const CfcGraph& g)
{
    AbortInlineEdit();
    m_scene->LoadGraph(g);
    m_undoStack.Clear();
}

CfcGraph CfcEditor::Graph() const
{
    return m_scene->Graph();
}

QPixmap CfcEditor::RenderFullCanvas(QVector<QRect>* keepOut) const
{
    const QRectF r = m_scene->itemsBoundingRect().adjusted(-12, -12, 12, 12);
    if (r.isEmpty()) return QPixmap();
    if (keepOut != nullptr)
        *keepOut = ladderapp::SceneKeepOutRects(m_scene, r, 1.0);   // CFC 不超采样
    QPixmap pm((int)std::ceil(r.width()), (int)std::ceil(r.height()));
    pm.fill(Qt::white);
    QPainter p(&pm);
    m_scene->render(&p, QRectF(QPointF(0, 0), r.size()), r);
    p.end();
    return pm;
}

std::vector<long> CfcEditor::PageIds() const
{
    return m_scene->pageIds();
}

QPixmap CfcEditor::RenderPage(long pageId)
{
    // 页内可见元件的包围盒（渲染前先切到该页，好让 ApplyPageVisibility 把别页藏掉）
    const long saved = m_scene->currentPage();
    m_scene->SetCurrentPage(pageId);
    QRectF r;
    const CfcGraph g = m_scene->Graph();
    for (const auto& e : g.items) {
        if (e.pageId != pageId && e.id != pageId) continue;
        CfcElementItem* it = m_scene->itemFor(e.id);
        if (it == nullptr || !it->isVisible()) continue;
        const QRectF b = it->sceneBoundingRect();
        r = r.isNull() ? b : r.united(b);
    }
    if (r.isEmpty()) { m_scene->SetCurrentPage(saved); return QPixmap(); }

    // 顶部留一条标题栏（页名）
    const double header = 30.0;
    const QRectF src = r.adjusted(-14, -14, 14, 14);
    const QRectF target(0, 0, src.width(), src.height() + header);
    QPixmap pm(static_cast<int>(std::ceil(target.width())),
               static_cast<int>(std::ceil(target.height())));
    pm.fill(Qt::white);
    QPainter p(&pm);
    // 先画正文（把源矩形映射到标题栏之下的区域）
    m_scene->render(&p, QRectF(0, header, src.width(), src.height()), src);
    m_scene->SetCurrentPage(saved);

    // 标题：页名（无页名时用"页 <id>"）
    QString title;
    if (const CfcElement* pe = m_scene->element(pageId))
        title = QString::fromStdString(ladderapp::CfcPageName(*pe));
    if (title.isEmpty()) title = tr("页 %1").arg(pageId);
    p.setPen(QColor(0x22, 0x22, 0x22));
    p.setFont(QFont(QStringLiteral("Microsoft YaHei"), 10, QFont::DemiBold));
    p.drawText(QRectF(8, 2, target.width() - 16, header - 4),
               Qt::AlignVCenter | Qt::AlignLeft, title);
    p.setPen(QColor(0xC0, 0xC0, 0xC0));
    p.drawLine(QPointF(0, header - 1), QPointF(target.width(), header - 1));

    // 跨页续接标记：本页的源/汇网标若对端在别页，在标记旁写"→ 页 <名>"
    p.setFont(QFont(QStringLiteral("Microsoft YaHei"), 8));
    const auto sceneToPm = [&](const QPointF& sp) {
        return QPointF(sp.x() - src.x(), sp.y() - src.y() + header);
    };
    for (const auto& e : g.items) {
        if (e.pageId != pageId) continue;
        if (e.kind != ladderapp::cfc::SourceMark && e.kind != ladderapp::cfc::SinkMark) continue;
        std::string why;
        const long nb = ladderapp::CfcMarkNeighborPage(g, e, why);
        if (nb < 0 || nb == pageId) continue;
        CfcElementItem* it = m_scene->itemFor(e.id);
        if (it == nullptr) continue;
        QString nbName;
        if (const CfcElement* pe = m_scene->element(nb))
            nbName = QString::fromStdString(ladderapp::CfcPageName(*pe));
        if (nbName.isEmpty()) nbName = tr("页 %1").arg(nb);
        const QPointF at = sceneToPm(it->sceneBoundingRect().topRight());
        const QString label = QStringLiteral("→ %1").arg(nbName);
        p.setPen(QColor(0x1F, 0x6F, 0xB0));
        p.drawText(QRectF(at.x() + 4, at.y() - 6, 160, 16),
                   Qt::AlignVCenter | Qt::AlignLeft, label);
    }
    p.end();
    return pm;
}

void CfcEditor::SetEditLocked(bool on)
{
    m_editLocked = on;
    if (on) AbortInlineEdit();
    if (m_scene != nullptr) m_scene->SetLocked(on);
}

void CfcEditor::SetWireTypeMap(std::map<std::string, std::string> lowerNameToType)
{
    m_scene->SetWireTypeMap(std::move(lowerNameToType));
}

void CfcEditor::HighlightElement(const QString& elementId)
{
    // 诊断/断点带的键就是元件 id（十进制文本）。非数字键（旧诊断/别的语言混入）静默忽略。
    bool ok = false;
    const long id = elementId.toLong(&ok);
    if (!ok) return;
    if (CfcElementItem* it = m_scene->itemFor(id)) {
        m_scene->clearSelection();
        it->setSelected(true);
        m_view->ensureVisible(it, 60, 60);   // 与 FBD/SFC 的"选中 + 滚到可见"同一出口
    }
}

// ---- 工艺参数编辑框（P7）----
// 列集合/校验/准备值提升的规则都在 ieccore（CfcParamColumns / CfcParamValidate /
// CfcAcceptPreparedParameters）—— 模态框没法无人值守驱动，所以判据打在模型层，
// 这里只负责把那份规则摆成表。与对侧 [CE]EditParametersDialog + ParameterModel 的差别：
// 它只有"值"列可编（其余列来自被调 FB 的接口元数据），我方没有那份元数据来源
// （StPouSignature 只带形参名与类型），所以除"准备值"显示列外都放开可编。
namespace {
// 数值列按数值比、其余按文本比（对侧 ParameterListComparer 同一立场：16#10 不该
// 排在 9 后面）。两个格都能读成数值才走数值档，否则退回文本，避免混类型时乱序。
class CfcParamItem : public QTableWidgetItem
{
public:
    using QTableWidgetItem::QTableWidgetItem;
    bool operator<(const QTableWidgetItem& other) const override
    {
        auto num = [](const QString& s, double& out) {
            const QString t = s.trimmed();
            if (t.isEmpty()) return false;
            bool ok = false;
            out = t.toDouble(&ok);
            return ok;
        };
        double a = 0.0, b = 0.0;
        if (num(text(), a) && num(other.text(), b)) {
            if (a != b) return a < b;
            return text().compare(other.text(), Qt::CaseInsensitive) < 0;
        }
        return text().compare(other.text(), Qt::CaseInsensitive) < 0;
    }
};

// 一行背后的参数对象：id/origin 这些"不是单元格"的字段靠它跨排序、跨增删存活
// （旧版把整张表重组成新的 CfcParameter，发过号的 id 与 origin 全被抹成默认值）。
struct CfcParamProto {
    ladderapp::CfcParameter p;
};

class CfcParamDialog : public QDialog
{
public:
    explicit CfcParamDialog(const CfcElement& e, QWidget* parent = nullptr)
        : QDialog(parent), m_name(QString::fromStdString(e.name()))
    {
        setWindowTitle(tr("工艺参数 — %1").arg(m_name));
        setObjectName("cfcParamDialog");
        auto* lay = new QVBoxLayout(this);
        m_hint = new QLabel(this);
        m_hint->setObjectName("cfcParamHint");
        m_hint->setText(tr("参数在复位期写入 <实例>.<形参>（FUNCTION 体每拍写入）；"
                           "值留空 = 这条不发射。"));
        m_hint->setWordWrap(true);
        lay->addWidget(m_hint);

        m_table = new QTableWidget(0, static_cast<int>(ladderapp::CfcParamColumns().size()), this);
        m_table->setObjectName("cfcParamTable");
        QStringList titles;
        for (const std::string& key : ladderapp::CfcParamColumns()) titles << titleOf(key);
        m_table->setHorizontalHeaderLabels(titles);
        m_preparedCol = ladderapp::CfcParamColumnIndex("prepared");
        // 填充期间不开排序：insertProto 返回的是"刚插入的那一行"的视觉行号，开着排序
        // 它可能已经被挪走，紧接着的 setCellOf 就会写到别的行上。填完再开。
        m_table->setSortingEnabled(false);
        lay->addWidget(m_table);

        for (const auto& p : e.parameters) {
            CfcParamProto proto;
            proto.p = p;
            insertProto(proto);
        }
        for (const auto& p : e.preparedParameters) {
            const int prepCol = m_preparedCol;
            if (prepCol < 0) continue;
            // 参数表里已有同名形参 → 只把准备值填进那一行的"准备值"列（准备值与值并存
            // 才是对侧那张表的样子：值列是当前生效值，准备值列是等着被接受的下一版）
            bool dup = false;
            for (int r = 0; r < m_table->rowCount(); ++r) {
                const QString nm = text(r, "name");
                if (nm.isEmpty()) continue;
                if (nm.compare(QString::fromStdString(p.identifier), Qt::CaseInsensitive) == 0) {
                    setCellOf(r, prepCol, QString::fromStdString(p.value));
                    dup = true;
                }
            }
            if (dup) continue;
            // 只有准备值、没有同名形参：也要看得见，否则"接受准备值"就成了盲操作
            CfcParamProto proto;
            proto.p.identifier = p.identifier;
            proto.p.type = p.type;
            proto.p.origin = p.origin;
            const int row = insertProto(proto);
            setCellOf(row, prepCol, QString::fromStdString(p.value));
        }
        m_table->setSortingEnabled(true);

        auto* btns = new QHBoxLayout();
        auto* add = new QPushButton(tr("添加"), this);
        add->setObjectName("cfcParamAdd");
        auto* del = new QPushButton(tr("删除选中"), this);
        del->setObjectName("cfcParamDel");
        m_accept = new QPushButton(tr("接受准备值"), this);
        m_accept->setObjectName("cfcParamAccept");
        m_accept->setEnabled(e.preparedParameters.size() > 0);
        m_protoPrepared = e.preparedParameters;
        connect(add, &QPushButton::clicked, this, [this] {
            CfcParamProto proto;
            insertProto(proto);
        });
        connect(del, &QPushButton::clicked, this, [this] {
            // 逆序删：删掉一行会把后面的视觉行号往上挪，正序删会跳行、还会错删没选中的行
            const std::vector<int> rows = visualRowsSelected();
            for (auto it = rows.rbegin(); it != rows.rend(); ++it) removeRowAt(*it);
        });
        connect(m_accept, &QPushButton::clicked, this, [this] { acceptPrepared(); });
        btns->addWidget(add);
        btns->addWidget(del);
        btns->addWidget(m_accept);
        btns->addStretch(1);
        lay->addLayout(btns);

        auto* bb = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        connect(bb, &QDialogButtonBox::accepted, this, [this] {
            // 校验不过就不关：对侧 EditParametersDialog 也是拦在提交这一步
            const QString bad = firstError();
            if (!bad.isEmpty()) {
                QMessageBox::warning(this, tr("工艺参数"), bad);
                return;
            }
            accept();
        });
        connect(bb, &QDialogButtonBox::rejected, this, &QDialog::reject);
        lay->addWidget(bb);
        setMinimumSize(720, 340);
    }

    // 取回的参数表（形参名为空的行丢掉：合成时按形参名定位）
    std::vector<ladderapp::CfcParameter> Parameters() const
    {
        std::vector<ladderapp::CfcParameter> out;
        for (int r = 0; r < m_table->rowCount(); ++r) {
            const qint64 rid = rowIdAt(r);
            auto it = m_rows.find(rid);
            if (it == m_rows.end()) continue;
            ladderapp::CfcParameter p = it->second.p;   // id/origin 从 proto 拿，不从格子重造
            p.identifier = text(r, "name").toStdString();
            if (p.identifier.empty()) continue;
            p.type = text(r, "type").toStdString();
            p.value = text(r, "value").toStdString();
            p.initialValue = text(r, "initial").toStdString();
            p.min = text(r, "min").toStdString();
            p.max = text(r, "max").toStdString();
            p.unit = text(r, "unit").toStdString();
            p.description = text(r, "description").toStdString();
            out.push_back(std::move(p));
        }
        return out;
    }

    // 剩下的准备值（"接受准备值"按对侧语义是移走，不是复制）
    std::vector<ladderapp::CfcParameter> Prepared() const { return m_protoPrepared; }

private:
    static QString titleOf(const std::string& key)
    {
        if (key == "name") return QObject::tr("形参名");
        if (key == "type") return QObject::tr("类型");
        if (key == "value") return QObject::tr("值");
        if (key == "prepared") return QObject::tr("准备值");
        if (key == "initial") return QObject::tr("初值");
        if (key == "min") return QObject::tr("最小");
        if (key == "max") return QObject::tr("最大");
        if (key == "unit") return QObject::tr("单位");
        return QObject::tr("说明");
    }
    int col(const std::string& key) const { return ladderapp::CfcParamColumnIndex(key); }
    QString text(int r, const std::string& key) const
    {
        const int c = ladderapp::CfcParamColumnIndex(key);
        if (c < 0) return QString();
        const QTableWidgetItem* it = m_table->item(r, c);
        return it != nullptr ? it->text().trimmed() : QString();
    }
    void setCellOf(int r, int c, const QString& v)
    {
        if (c < 0 || c >= m_table->columnCount()) return;
        auto* it = new CfcParamItem(v);
        if (c == m_preparedCol) it->setFlags(it->flags() & ~Qt::ItemIsEditable);
        m_table->setItem(r, c, it);
    }
    qint64 rowIdAt(int visualRow) const
    {
        const int c = col("name");
        if (c < 0) return -1;
        const QTableWidgetItem* it = m_table->item(visualRow, c);
        return it != nullptr ? it->data(Qt::UserRole).toLongLong() : -1;
    }
    // 新开一行并登记 proto；返回**视觉行号**（排序开启时新行落在末尾，但索引只用于
    // 立刻填格，填完就靠 rowId 反查，不再依赖它）
    int insertProto(const CfcParamProto& proto)
    {
        const qint64 rid = m_nextRowId++;
        m_rows[rid] = proto;
        const int r = m_table->rowCount();
        m_table->insertRow(r);
        for (int c = 0; c < m_table->columnCount(); ++c) {
            auto* it = new CfcParamItem;
            if (c == m_preparedCol) it->setFlags(it->flags() & ~Qt::ItemIsEditable);
            m_table->setItem(r, c, it);
        }
        fillRow(r, proto.p);
        // rowId 挂在"形参名"那个格上，且必须在 fillRow **之后**（fillRow 会换掉这一格的
        // item，先设就被冲掉；冲掉的后果是这一行从此删不掉、也读不回来）
        const int nc = col("name");
        if (nc >= 0 && m_table->item(r, nc) != nullptr)
            m_table->item(r, nc)->setData(Qt::UserRole, rid);
        return r;
    }
    void fillRow(int r, const ladderapp::CfcParameter& p)
    {
        setCellOf(r, col("name"), QString::fromStdString(p.identifier));
        setCellOf(r, col("type"), QString::fromStdString(p.type));
        setCellOf(r, col("value"), QString::fromStdString(p.value));
        setCellOf(r, col("initial"), QString::fromStdString(p.initialValue));
        setCellOf(r, col("min"), QString::fromStdString(p.min));
        setCellOf(r, col("max"), QString::fromStdString(p.max));
        setCellOf(r, col("unit"), QString::fromStdString(p.unit));
        setCellOf(r, col("description"), QString::fromStdString(p.description));
    }
    void removeRowAt(int visualRow)
    {
        const qint64 rid = rowIdAt(visualRow);
        m_rows.erase(rid);
        m_table->removeRow(visualRow);
    }
    std::vector<int> visualRowsSelected() const
    {
        std::vector<int> rows;
        for (const QTableWidgetItem* it : m_table->selectedItems()) rows.push_back(it->row());
        std::sort(rows.begin(), rows.end());
        rows.erase(std::unique(rows.begin(), rows.end()), rows.end());
        return rows;   // 升序，调用方逐行删（每删一行重取 rowId，排序不受影响）
    }
    // 第一处不合格：点名到形参名，并把那一行标红（拦在提交，不静默收下）
    QString firstError() const
    {
        for (int r = 0; r < m_table->rowCount(); ++r) {
            const qint64 rid = rowIdAt(r);
            auto it = m_rows.find(rid);
            if (it == m_rows.end()) continue;
            ladderapp::CfcParameter p = it->second.p;
            p.identifier = text(r, "name").toStdString();
            if (p.identifier.empty()) continue;
            p.value = text(r, "value").toStdString();
            p.min = text(r, "min").toStdString();
            p.max = text(r, "max").toStdString();
            const std::string why = ladderapp::CfcParamValidate(p);
            if (why.empty()) continue;
            for (int c = 0; c < m_table->columnCount(); ++c) {
                if (QTableWidgetItem* cell = m_table->item(r, c))
                    cell->setBackground(QColor(255, 170, 170));
            }
            return tr("第 %1 行（%2）：%3")
                .arg(r + 1).arg(QString::fromStdString(p.identifier),
                                QString::fromStdString(why));
        }
        return QString();
    }
    // 接受准备值：先就地写进 proto 表并刷新表格（提交仍在 OK 那一步，
    // 于是一个"改参数"动作只留一步撤销）
    void acceptPrepared()
    {
        CfcElement tmp;
        for (auto& kv : m_rows) tmp.parameters.push_back(kv.second.p);
        tmp.preparedParameters = m_protoPrepared;
        const size_t moved = ladderapp::CfcAcceptPreparedParameters(tmp);
        if (moved == 0) {
            m_accept->setEnabled(false);
            return;
        }
        // 重建表格：按提升后的参数表填，准备值列清空
        m_table->setSortingEnabled(false);
        m_table->setRowCount(0);
        m_rows.clear();
        m_nextRowId = 0;
        for (const auto& p : tmp.parameters) {
            CfcParamProto proto;
            proto.p = p;
            insertProto(proto);
        }
        m_protoPrepared.clear();
        m_accept->setEnabled(false);
        m_table->setSortingEnabled(true);
    }

    QString m_name;
    QTableWidget* m_table = nullptr;
    QLabel* m_hint = nullptr;
    QPushButton* m_accept = nullptr;
    int m_preparedCol = -1;
    qint64 m_nextRowId = 0;
    std::map<qint64, CfcParamProto> m_rows;
    std::vector<ladderapp::CfcParameter> m_protoPrepared;
};
} // namespace

bool CfcEditor::EditParameters()
{
    if (m_editLocked) return false;
    // 作用对象 = 选中的那个盒（对侧参数就挂在 Item 上；多选时提示"编辑一个"）。
    // 只记 **id**：CfcScene::Graph() 返回的是值，把元素引用绑在那份临时拷贝上，
    // 等 exec() 回来早就悬垂了（10-15 在同一条路上踩过一次）。
    long targetId = -1;
    int boxes = 0;
    for (const auto& e : m_scene->Graph().items) {
        const CfcElementItem* it = m_scene->itemFor(e.id);
        if (it == nullptr || !it->isSelected()) continue;
        if (e.kind != ladderapp::cfc::Box) continue;
        targetId = e.id;
        ++boxes;
    }
    if (boxes == 0 || targetId < 0) {
        emit hintMessage(tr("先选中一个功能块盒 —— 参数挂在盒上。"));
        return false;
    }
    if (boxes > 1) {
        emit hintMessage(tr("一次只编辑一个盒的参数（选中的有 %1 个）。").arg(boxes));
        return false;
    }
    CfcElement before;
    {
        const CfcGraph g = m_scene->Graph();
        bool found = false;
        for (const auto& e : g.items)
            if (e.id == targetId) { before = e; found = true; }
        if (!found) return false;
    }
    CfcParamDialog dlg(before, this);
    const bool accepted = dlg.exec() == QDialog::Accepted;
    CfcElement* e = m_scene->elementMut(targetId);
    if (e == nullptr) return false;
    if (!accepted) {
        // 接受准备值是在对话框的副本上做的（一次参数编辑 = 一步撤销），取消就得整份还原。
        // 只回 parameters 而放着 prepared 不管，用户"取消"一下反而丢了一批准备值。
        e->parameters = before.parameters;
        e->preparedParameters = before.preparedParameters;
        return false;
    }
    PushUndoSnapshot();
    e->parameters = dlg.Parameters();
    e->preparedParameters = dlg.Prepared();
    if (CfcElementItem* it = m_scene->itemFor(e->id)) it->RefreshGeometry();
    emit contentChanged();
    return true;
}

void CfcEditor::SetInterfaceVars(std::vector<std::string> names)
{
    m_ifaceOrder = std::move(names);
}

void CfcEditor::SetValueHooks(ValueHook w, ReleaseHook r)
{
    m_valueWrite = std::move(w);
    m_valueRelease = std::move(r);
}

// 只有"单个标识符"才指得着一个工程变量：`a + b` / `T#5s` / `rec.in` / `arr[3]` 这些
// 是表达式或成员访问，画布上那一格没有"这一格的变量"可写（对侧也是按变量引用的格
// 才给写值/强制）。规则收在这一处，菜单与判据共用。
QString CfcEditor::WritableOperandName(const QString& raw)
{
    const QString t = raw.trimmed();
    if (t.isEmpty()) return QString();
    QChar c0 = t.at(0);
    if (!(c0.isLetter() || c0 == QLatin1Char('_'))) return QString();
    for (QChar c : t)
        if (!(c.isLetterOrNumber() || c == QLatin1Char('_'))) return QString();
    return t;
}

// 写值 / 强制：画布只交出"变量名 + 值文本 + 要不要冻结"，四条通路（本机仿真强制表 /
// 本机运行时 / 设备 LA1 / 本地调试）由宿主那一份 writeOrForceVar 判。没注入出口时
// 诚实回绝，不静默当成写成功（与 FBD/SFC 同口径）。
void CfcEditor::AskAndWriteCfcValue(const QString& operand, bool force)
{
    if (operand.isEmpty()) return;
    if (!m_valueWrite) {
        emit hintMessage(tr("宿主没有给写值出口"));
        return;
    }
    const QString cur = m_scene->LiveTextOf(operand);
    bool ok = false;
    const QString text = QInputDialog::getText(
        this, force ? tr("强制值") : tr("写入值"),
        tr("%1 的新值").arg(operand), QLineEdit::Normal, cur, &ok);
    if (!ok) return;
    QString why;
    if (m_valueWrite(operand, text, force, &why)) {
        emit hintMessage(tr("已%1 %2 = %3")
                             .arg(force ? tr("强制") : tr("写入"), operand, text));
        return;
    }
    QMessageBox::warning(this, force ? tr("强制值") : tr("写入值"),
                         why.isEmpty() ? tr("没能下发（原因未知）") : why);
}

void CfcEditor::DropVariableByName(const QString& name)
{
    if (m_editLocked || name.trimmed().isEmpty()) return;
    const std::string nm = name.trimmed().toStdString();
    CfcGraph g = m_scene->Graph();
    PushUndoSnapshot();
    const int n = ladderapp::CfcDropVariable(g, nm);
    if (n == 0) {
        m_undoStack.DiscardLastPush();   // 没删到东西 -> 不留空撤销步
        emit hintMessage(tr("没有找到名为 %1 的输入/输出元件。").arg(name.trimmed()));
        return;
    }
    m_scene->LoadGraph(g);
    emit contentChanged();   // 真改动：宿主据此置脏
    emit hintMessage(tr("已删除 %1 个「%2」变量元件（连带引用）。").arg(n).arg(name.trimmed()));
}

void CfcEditor::ReorderPinsByInterface(long elementId)
{
    if (m_editLocked || m_ifaceOrder.empty()) return;
    CfcGraph g = m_scene->Graph();
    CfcElement* target = nullptr;
    for (auto& it : g.items)
        if (it.id == elementId) { target = &it; break; }
    if (target == nullptr) return;
    PushUndoSnapshot();
    // 接口次序对输入/输出两侧都当"标签名序"用（CfcReorderPins 按标签名大小写不敏感匹配；
    // 未列名的脚按原相对序补末尾）。标签与次序无交集 -> 返回 0，回退这次快照。
    const int moved = ladderapp::CfcReorderPins(*target, m_ifaceOrder, m_ifaceOrder);
    if (moved == 0) {
        m_undoStack.DiscardLastPush();
        emit hintMessage(tr("该元件的引脚标签与接口次序没有交集，未重排。"));
        return;
    }
    m_scene->LoadGraph(g);
    emit contentChanged();   // 真改动：宿主据此置脏
}

// 选中域整理（对侧 OrderByTopologyCommand：requiresSelection:true）。与整图那条一样
// 是**改发射序 = 改程序语义**，所以带确认；区别是它只挪选中的元件，没选的一格不动。
void CfcEditor::OrderTopologySelectionInteractive()
{
    if (m_editLocked) return;
    const QVector<long> sel = m_scene->SelectedElementIds(/*excludePages=*/true);
    if (sel.isEmpty()) {
        emit hintMessage(tr("先选中要整理的元件（选中域整理只挪选中的那几个）。"));
        return;
    }
    const auto btn = QMessageBox::warning(
        this, tr("选中域整理会改变发射序"),
        tr("CFC 的元件次序就是语句发射次序。这一步只把选中的 %1 枚元件按数据流重排，"
           "未选中的元件位置不动。\n\n仍要继续吗？")
            .arg(sel.size()),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) return;
    PushUndoSnapshot();
    if (!m_scene->OrderTopologySelection()) m_undoStack.DiscardLastPush();   // 序没变 -> 不留空撤销步
}

// 按数据流整理（对侧 OrderByDataFlowCommand：连通网络连续化 + 同页归位 + 拓扑排齐）。
void CfcEditor::OrderByDataFlow()
{
    if (m_editLocked) return;
    const auto btn = QMessageBox::warning(
        this, tr("按数据流整理会改变发射序"),
        tr("CFC 的元件次序就是语句发射次序。按数据流整理会把每个连通网络收成连续块、"
           "按页归位并按数据流重排。\n\n仍要继续吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) return;
    CfcGraph g = m_scene->Graph();
    std::vector<long> before;
    before.reserve(g.items.size());
    for (const auto& e : g.items) before.push_back(e.id);
    ladderapp::CfcOrderByDataFlow(g);
    std::vector<long> after;
    after.reserve(g.items.size());
    for (const auto& e : g.items) after.push_back(e.id);
    if (before == after) {
        emit hintMessage(tr("当前发射序已满足数据流次序，无需调整。"));
        return;
    }
    PushUndoSnapshot();
    m_scene->LoadGraph(g);
    emit contentChanged();
    emit hintMessage(tr("已按数据流重排发射序。"));
}

// 整图按拓扑整理（与 OrderByDataFlow 并列，保留经典拓扑排序入口）。
void CfcEditor::OrderByTopology()
{
    if (m_editLocked) return;
    const auto btn = QMessageBox::warning(
        this, tr("按拓扑整理会改变发射序"),
        tr("CFC 的元件次序就是语句发射次序。整图按拓扑整理会重新排列所有元件。\n\n仍要继续吗？"),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) return;
    CfcGraph g = m_scene->Graph();
    std::vector<long> before;
    before.reserve(g.items.size());
    for (const auto& e : g.items) before.push_back(e.id);
    ladderapp::CfcOrderByTopology(g);
    std::vector<long> after;
    after.reserve(g.items.size());
    for (const auto& e : g.items) after.push_back(e.id);
    if (before == after) {
        emit hintMessage(tr("当前发射序已满足拓扑次序，无需调整。"));
        return;
    }
    PushUndoSnapshot();
    m_scene->LoadGraph(g);
    emit contentChanged();
    emit hintMessage(tr("已按拓扑重排发射序。"));
}

// 编辑工作表 / 页幅面（对侧 EditWorkingSheetDialog / EditPageSizeCommand）。
bool CfcEditor::EditPageSizeInteractive(long pageId)
{
    if (m_editLocked) return false;
    std::vector<long> pids = m_scene->pageIds();
    if (pids.empty()) {
        const auto ans = QMessageBox::question(
            this, tr("编辑工作表 / 页幅面"),
            tr("当前 CFC 图尚未建立任何页（Page）。是否先插入一个默认页再调整幅面？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::Yes);
        if (ans != QMessageBox::Yes) return false;
        InsertAtViewCenter(QStringLiteral("page"));
        pids = m_scene->pageIds();
        if (pids.empty()) return false;
    }

    QDialog dlg(this);
    dlg.setWindowTitle(tr("编辑工作表 / 页幅面"));
    auto* form = new QFormLayout(&dlg);
    auto* pageCombo = new QComboBox(&dlg);
    int initialIdx = 0;
    for (std::size_t i = 0; i < pids.size(); ++i) {
        const CfcElement* pe = m_scene->element(pids[i]);
        const QString title = (pe && !pe->name().empty())
            ? QString::fromStdString(pe->name())
            : tr("页 #%1").arg(pids[i]);
        pageCombo->addItem(title, QVariant::fromValue<qlonglong>(pids[i]));
        if ((pageId > 0 && pids[i] == pageId) ||
            (pageId <= 0 && m_scene->currentPage() > 0 && pids[i] == m_scene->currentPage())) {
            initialIdx = static_cast<int>(i);
        }
    }
    auto* nameEdit = new QLineEdit(&dlg);
    auto* descEdit = new QLineEdit(&dlg);
    auto* wSpin = new QSpinBox(&dlg);
    wSpin->setRange(160, 4000);
    wSpin->setSingleStep(40);
    wSpin->setSuffix(QStringLiteral(" px"));
    auto* hSpin = new QSpinBox(&dlg);
    hSpin->setRange(120, 4000);
    hSpin->setSingleStep(40);
    hSpin->setSuffix(QStringLiteral(" px"));
    auto* warnLbl = new QLabel(&dlg);
    warnLbl->setStyleSheet(QStringLiteral("color: #b45309;"));

    auto syncFields = [&](int idx) {
        if (idx < 0 || idx >= pageCombo->count()) return;
        const long pid = static_cast<long>(pageCombo->itemData(idx).toLongLong());
        const CfcElement* pe = m_scene->element(pid);
        if (!pe) return;
        nameEdit->setText(QString::fromStdString(pe->name()));
        descEdit->setText(pe->texts.size() > 1 ? QString::fromStdString(pe->texts[1].text) : QString());
        wSpin->setValue(qRound(pe->w > 0 ? pe->w : 360.0));
        hSpin->setValue(qRound(pe->h > 0 ? pe->h : 240.0));
        const QVector<long> out = m_scene->elementsOutsidePage(pid);
        warnLbl->setText(out.isEmpty()
            ? tr("当前页内无越界元件。")
            : tr("注意：当前有 %1 个归属此页的元件超出页幅面，调大宽高可消除越界。").arg(out.size()));
    };
    connect(pageCombo, QOverload<int>::of(&QComboBox::currentIndexChanged), &dlg, syncFields);
    pageCombo->setCurrentIndex(initialIdx);
    syncFields(initialIdx);

    form->addRow(tr("目标页："), pageCombo);
    form->addRow(tr("页名称："), nameEdit);
    form->addRow(tr("页说明："), descEdit);
    form->addRow(tr("宽度："), wSpin);
    form->addRow(tr("高度："), hSpin);
    form->addRow(warnLbl);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    form->addRow(buttons);

    if (dlg.exec() != QDialog::Accepted) return false;
    const long targetId = static_cast<long>(pageCombo->currentData().toLongLong());
    PushUndoSnapshot();
    if (!m_scene->SetPageGeometry(targetId, wSpin->value(), hSpin->value(),
                                  nameEdit->text().trimmed(), descEdit->text().trimmed())) {
        m_undoStack.DiscardLastPush();
        return false;
    }
    emit hintMessage(tr("已更新页幅面为 %1 × %2。").arg(wSpin->value()).arg(hSpin->value()));
    return true;
}

void CfcEditor::InsertPouBlockInteractive()
{
    if (m_editLocked) return;
    if (!m_pouPicker) {
        InsertAtViewCenter(QStringLiteral("box"));
        return;
    }
    PouBlockSpec spec;
    if (!m_pouPicker(&spec, this)) return;
    if (spec.name.trimmed().isEmpty()) return;
    InsertPouBlockAtViewCenter(spec);
}

long CfcEditor::InsertPouBlockAtViewCenter(const PouBlockSpec& spec)
{
    if (m_editLocked || spec.name.trimmed().isEmpty()) return -1;
    const QPointF center = m_view->mapToScene(m_view->viewport()->rect().center());
    PushUndoSnapshot();
    const long id = m_scene->InsertPouBox(center, spec.name.trimmed(),
                                          spec.inputs, spec.outputs, spec.isFunction);
    if (id < 0) {
        m_undoStack.DiscardLastPush();
        return -1;
    }
    emit hintMessage(tr("已插入功能块/函数 %1。").arg(spec.name.trimmed()));
    return id;
}

// 手动钉第 N 位（对侧 SetExecutionOrderCommand + SetExecutionOrderDialog：单选一枚元件、
// 输入名次、插到"执行序==N"的那枚前面）。这条也是对侧 executionOrder 字段的**写入方**
// —— 之前那字段只读不写，用户想精确控制语句次序只能手改存档。
void CfcEditor::PinExecutionOrderInteractive()
{
    if (m_editLocked) return;
    const QVector<long> sel = m_scene->SelectedElementIds(/*excludePages=*/true);
    if (sel.size() != 1) {
        emit hintMessage(tr("钉位次请一次只选**一枚**元件（当前选了 %1 枚）。").arg(sel.size()));
        return;
    }
    const long id = sel.first();
    const int cur = m_scene->OrdinalOf(id);
    if (cur < 0) {
        emit hintMessage(tr("这枚元件不产出语句（输入元件/网标/注释/页），没有位次可钉。"));
        return;
    }
    const int total = m_scene->EmitterCount();
    bool ok = false;
    const int n = QInputDialog::getInt(this, tr("钉到第 N 位"),
                                       tr("它现在在第 %1 位（共 %2 位）。钉到第几位？")
                                           .arg(cur).arg(total),
                                       cur, 1, qMax(1, total), 1, &ok);
    if (!ok) return;
    const auto btn = QMessageBox::warning(
        this, tr("钉位次会改变发射序"),
        tr("把该元件钉到第 %1 位：它从此是**锚点**，「按拓扑整理」不会再把它的元件搬走"
           "（它自己在环上时除外）。\n\n仍要继续吗？").arg(n),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) return;
    PushUndoSnapshot();
    if (!m_scene->SetPinnedOrder(id, n)) m_undoStack.DiscardLastPush();
}

void CfcEditor::StepExecutionOrderInteractive(int delta)
{
    if (m_editLocked || delta == 0) return;
    const QVector<long> sel = m_scene->SelectedElementIds(/*excludePages=*/true);
    if (sel.size() != 1) {
        emit hintMessage(tr("调整执行次序请选中单个元件。"));
        return;
    }
    PushUndoSnapshot();
    if (!m_scene->StepExecutionOrder(sel.first(), delta)) {
        m_undoStack.DiscardLastPush();
        emit hintMessage(tr("已在执行次序边界或该元件不产出语句。"));
        return;
    }
    emit hintMessage(delta < 0 ? tr("已将执行次序前移一位。") : tr("已将执行次序后移一位。"));
}

void CfcEditor::EditLineColorsInteractive()
{
    QDialog dlg(this);
    dlg.setWindowTitle(tr("编辑连线类型颜色"));
    dlg.setMinimumWidth(380);
    auto* lay = new QVBoxLayout(&dlg);
    auto* hint = new QLabel(
        tr("配置各 IEC 数据类型对应的连线颜色（开启「连线按类型着色」后生效）："), &dlg);
    hint->setWordWrap(true);
    lay->addWidget(hint);

    struct SlotInfo { int slot; QString label; };
    const std::vector<SlotInfo> slotsList = {
        {ladderapp::CfcColorBool, tr("BOOL（布尔）")},
        {ladderapp::CfcColorBitStr, tr("位串（BYTE / WORD / DWORD / LWORD）")},
        {ladderapp::CfcColorIntSigned, tr("有符号整数（SINT / INT / DINT / LINT）")},
        {ladderapp::CfcColorIntUnsigned, tr("无符号整数（USINT / UINT / UDINT / ULINT）")},
        {ladderapp::CfcColorReal, tr("浮点（REAL / LREAL）")},
        {ladderapp::CfcColorString, tr("字符串（STRING / WSTRING）")},
        {ladderapp::CfcColorTime, tr("时间日期（TIME / DATE / DT / TOD）")},
        {ladderapp::CfcColorOther, tr("其它类型（结构 / 数组 / 枚举）")},
    };

    std::map<int, QColor> working = m_scene->CustomWireColors();
    auto* form = new QFormLayout;
    std::vector<std::pair<int, QPushButton*>> swatchBtns;
    auto updateBtn = [&working, this](int slot, QPushButton* btn) {
        const auto it = working.find(slot);
        const QColor c = (it != working.end() && it->second.isValid())
                             ? it->second
                             : m_scene->ResolveWireSlotColor(slot);
        btn->setText(c.isValid() ? c.name().toUpper() : tr("默认"));
        if (c.isValid()) {
            const QString fg = (c.lightness() < 128) ? QStringLiteral("#FFFFFF")
                                                     : QStringLiteral("#000000");
            btn->setStyleSheet(
                QStringLiteral("background-color:%1; color:%2; padding:3px 10px;")
                    .arg(c.name(), fg));
        } else {
            btn->setStyleSheet(QString());
        }
    };

    for (const auto& info : slotsList) {
        auto* btn = new QPushButton(&dlg);
        updateBtn(info.slot, btn);
        const int slot = info.slot;
        connect(btn, &QPushButton::clicked, &dlg, [&, slot, btn] {
            const QColor init = working.count(slot) ? working[slot]
                                                    : m_scene->ResolveWireSlotColor(slot);
            const QColor picked = QColorDialog::getColor(
                init.isValid() ? init : Qt::black, &dlg, tr("选择连线颜色"));
            if (!picked.isValid()) return;
            working[slot] = picked;
            updateBtn(slot, btn);
        });
        swatchBtns.push_back({slot, btn});
        form->addRow(info.label + QStringLiteral("："), btn);
    }
    lay->addLayout(form);

    auto* row = new QHBoxLayout;
    auto* resetBtn = new QPushButton(tr("恢复默认配色"), &dlg);
    connect(resetBtn, &QPushButton::clicked, &dlg, [&] {
        working.clear();
        for (const auto& kv : swatchBtns) updateBtn(kv.first, kv.second);
    });
    auto* btns = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dlg);
    connect(btns, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    connect(btns, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    row->addWidget(resetBtn);
    row->addStretch(1);
    row->addWidget(btns);
    lay->addLayout(row);

    if (dlg.exec() != QDialog::Accepted) return;
    m_scene->SetCustomWireColors(working);
    if (!m_scene->WireColorEnabled()) m_scene->SetWireColorEnabled(true);
    emit hintMessage(tr("已更新连线类型配色。"));
}

void CfcEditor::ZOrderSelection(bool front)
{
    if (m_editLocked) return;
    if (m_scene->SelectedElementIds().isEmpty()) return;
    // **改发射序 = 改程序语义**：对侧同一个 List 既管画也管执行，点一下"置后"程序行为
    // 就变了 —— 这条不能静默（见文档 §6.3）。先向用户说清，再动手。
    const auto btn = QMessageBox::warning(
        this, tr("置前/置后会改变发射序"),
        tr("CFC 的元件次序就是语句发射次序。置%1会把选中的元件移到发射序的%2，"
           "可能改变程序语义。\n\n建议改用「按拓扑整理」保持数据流正确。\n\n仍要继续吗？")
            .arg(front ? tr("前") : tr("后"), front ? tr("末尾") : tr("开头")),
        QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
    if (btn != QMessageBox::Yes) return;
    PushUndoSnapshot();
    const bool ok = front ? m_scene->SendSelectionToFront() : m_scene->SendSelectionToBack();
    if (!ok) m_undoStack.DiscardLastPush();   // 已经在目标位置 -> 不留空撤销步
}

void CfcEditor::SetNameGate(std::function<bool(const QString&, QWidget*)> gate)
{
    m_scene->SetNameGate(std::move(gate));
}

void CfcEditor::PushUndoSnapshot()
{
    if (m_editLocked) return;
    QByteArray ba;
    const auto j = ladderapp::CfcToJson(m_scene->Graph());
    const std::string s = j.dump();
    ba.assign(s.begin(), s.end());
    m_undoStack.PushBeforeEdit(std::move(ba));
}

static CfcGraph SnapshotToGraph(const QByteArray& ba)
{
    CfcGraph g;
    try {
        nlohmann::json j = nlohmann::json::parse(ba.constData());
        std::string err;
        ladderapp::CfcFromJson(j, g, err);
    } catch (...) {
        // 坏快照就当没发生：编辑器的撤销栈不该因为一次解析失败把整张图带走
    }
    return g;
}

void CfcEditor::CacheMoveSnapshot()
{
    if (m_scene == nullptr) return;
    const std::string s = ladderapp::CfcToJson(m_scene->Graph()).dump();
    m_preMoveSnap.assign(s.begin(), s.end());
}

void CfcEditor::CommitMoveUndoSnapshot()
{
    if (m_preMoveSnap.isEmpty()) return;
    m_undoStack.PushBeforeEdit(m_preMoveSnap);
    m_preMoveSnap.clear();
}

void CfcEditor::ClearMoveSnapshot()
{
    m_preMoveSnap.clear();
}

void CfcEditor::Undo()
{
    if (m_editLocked || !m_undoStack.CanUndo()) return;
    AbortInlineEdit();
    QByteArray cur;
    const std::string s = ladderapp::CfcToJson(m_scene->Graph()).dump();
    cur.assign(s.begin(), s.end());
    QByteArray prev;
    if (!m_undoStack.UndoWithCurrent(std::move(cur), prev)) return;
    m_scene->LoadGraph(SnapshotToGraph(prev));
    emit contentChanged();
}

void CfcEditor::Redo()
{
    if (m_editLocked || !m_undoStack.CanRedo()) return;
    AbortInlineEdit();
    QByteArray cur;
    const std::string s = ladderapp::CfcToJson(m_scene->Graph()).dump();
    cur.assign(s.begin(), s.end());
    QByteArray next;
    if (!m_undoStack.RedoWithCurrent(std::move(cur), next)) return;
    m_scene->LoadGraph(SnapshotToGraph(next));
    emit contentChanged();
}

void CfcEditor::DeleteSelected()
{
    if (m_editLocked) return;
    AbortInlineEdit();
    QVector<long> els, wires;
    for (auto* it : m_scene->selectedItems()) {
        if (auto* e = dynamic_cast<CfcElementItem*>(it)) els.push_back(e->elementId());
        else if (auto* w = dynamic_cast<CfcWireItem*>(it)) wires.push_back(w->connectionId());
    }
    if (els.isEmpty() && wires.isEmpty()) return;
    PushUndoSnapshot();
    if (!wires.isEmpty()) m_scene->RemoveConnections(wires);
    if (!els.isEmpty()) m_scene->RemoveElements(els);
}

void CfcEditor::SelectAll()
{
    for (auto* it : m_scene->items()) it->setSelected(true);
}

int CfcEditor::AutoConnectAfterDrag(const QVector<long>& movedIds)
{
    if (m_editLocked || movedIds.isEmpty() || !m_scene->AutoConnectEnabled()) return 0;
    // 先算能不能连上，再决定要不要留撤销步：PushUndoSnapshot 会把"当前"状态压栈，
    // 而这里要先改图 —— 所以用一个"先试后落"的顺序：算出的线为 0 就整体回退。
    const CfcGraph before = m_scene->Graph();
    const int n = m_scene->AutoConnectOnDrop(movedIds);
    if (n <= 0) return 0;
    // 真连上了：把 before 压进撤销栈，让 Ctrl+Z 能回到"拖完还没连线"的状态。
    QByteArray ba;
    const std::string s = ladderapp::CfcToJson(before).dump();
    ba.assign(s.begin(), s.end());
    m_undoStack.PushBeforeEdit(std::move(ba));
    return n;
}

// 画布拖线松手：与 AutoConnectAfterDrag 同一顺序（先试后落，失败不留空撤销步）。
// 这条路径原来绕过 CfcEditor 直接调 CfcScene::Connect，于是拖出来的线一次都撤不掉。
bool CfcEditor::ConnectPins(long sourcePinId, long destPinId)
{
    if (m_editLocked) return false;
    const CfcGraph before = m_scene->Graph();
    if (!m_scene->Connect(sourcePinId, destPinId)) return false;
    QByteArray ba;
    const std::string s = ladderapp::CfcToJson(before).dump();
    ba.assign(s.begin(), s.end());
    m_undoStack.PushBeforeEdit(std::move(ba));
    return true;
}

// N6：进程内跨 POU 共享剪贴板（所有 CFC 页签共用，支持 POU A 复制 -> POU B 粘贴）
static CfcGraph& SharedCfcClipboard()
{
    static CfcGraph clip;
    return clip;
}

bool CfcEditor::HasClipboard() const
{
    return !SharedCfcClipboard().items.empty();
}

void CfcEditor::CopySelection()
{
    CfcGraph& clip = SharedCfcClipboard();
    clip = CfcGraph();
    std::set<long> sel;
    for (auto* it : m_scene->selectedItems())
        if (auto* e = dynamic_cast<CfcElementItem*>(it)) sel.insert(e->elementId());
    if (sel.empty()) { m_clipboard = clip; emit clipboardChanged(); return; }   // 无选中 = 复制空内容
    const CfcGraph full = m_scene->Graph();
    double minX = 1e18, minY = 1e18;
    for (const auto& e : full.items) {
        if (!sel.count(e.id)) continue;
        clip.items.push_back(e);
        minX = std::min(minX, e.x);
        minY = std::min(minY, e.y);
    }
    // 归一化到最小角（粘贴落点才可预期；与 FBD/SFC 同法）
    for (auto& e : clip.items) { e.x -= minX; e.y -= minY; }
    std::set<long> pins;
    for (const auto& e : clip.items) {
        for (const auto& p : e.inputs) pins.insert(p.id);
        for (const auto& p : e.outputs) pins.insert(p.id);
    }
    for (const auto& c : full.connections)
        if (pins.count(c.sourcePinId) && pins.count(c.destPinId))
            clip.connections.push_back(c);
    m_clipboard = clip;
    emit clipboardChanged();
}

void CfcEditor::CutSelection()
{
    if (m_editLocked) return;
    CopySelection();
    DeleteSelected();   // 自己压一次快照（剪切 = 复制 + 删，一步撤销）
}

void CfcEditor::PasteSelection()
{
    const CfcGraph& clip = SharedCfcClipboard();
    if (m_editLocked || clip.items.empty()) return;
    // 落到视图中心：子图已归一化到最小角，把它的包围盒中心对齐到视口中心
    QRectF bb;
    for (const auto& e : clip.items) {
        const QRectF r(e.x, e.y, std::max(0.0, e.w), std::max(0.0, e.h));
        bb = bb.isNull() ? r : bb.united(r);
    }
    const QPointF c = m_view->mapToScene(m_view->viewport()->rect().center());
    PasteSelectionAt(c - bb.center());
}

void CfcEditor::PasteSelectionAt(const QPointF& scenePos)
{
    const CfcGraph& clip = SharedCfcClipboard();
    if (m_editLocked || clip.items.empty()) return;
    PushUndoSnapshot();
    m_scene->PasteSubGraph(clip, scenePos);
}

// 工具箱/右键菜单 id 后缀 -> 元件种类。后缀与 EditorWindow::insertFromToolbox 的
// "cfc:" 前缀配对，与 ToolboxWidget 的 kCfcItems 表同源。
// **引脚数不在这里定** —— CfcScene::InsertElement 按种类给 arity（选择器 1 入 /
// 构造器 2 入 / 跳转·返回 1 入 / 标记源 1 入…）。
static bool CfcKindFromId(const QString& what, Kind& k)
{
    k = Kind::Box;
    if (what == "input") k = Kind::Input;
    else if (what == "output") k = Kind::Output;
    else if (what == "sourceMark") k = Kind::SourceMark;
    else if (what == "sinkMark") k = Kind::SinkMark;
    else if (what == "comment") k = Kind::Comment;
    else if (what == "page") k = Kind::Page;
    else if (what == "jump") k = Kind::Jump;
    else if (what == "label") k = Kind::Label;
    else if (what == "return") k = Kind::Return;
    else if (what == "selector") k = Kind::Selector;
    else if (what == "composer") k = Kind::Composer;
    else if (what != "box") return false;   // 未知条目：宁可不插，也不落一个空盒
    return true;
}

static QString CfcInitialText(Kind k)
{
    if (k == Kind::Comment) return QObject::tr("注释");
    if (k == Kind::SourceMark || k == Kind::SinkMark) return QObject::tr("NET");
    if (k == Kind::Label) return QObject::tr("LBL");
    return QString();
}

void CfcEditor::InsertAt(const QPointF& scenePos, const QString& what)
{
    if (m_editLocked) return;
    Kind k = Kind::Box;
    if (!CfcKindFromId(what, k)) return;
    PushUndoSnapshot();
    m_scene->InsertElement(k, scenePos, CfcInitialText(k));
}

void CfcEditor::InsertAtViewCenter(const QString& what)
{
    if (m_editLocked) return;
    // 工具箱/右键菜单共用的插入入口：落点 = 当前 CFC 页视图中心
    InsertAt(m_view->mapToScene(m_view->viewport()->rect().center()), what);
}

void CfcEditor::SetTool(CfcTool t)
{
    m_scene->SetTool(t);
    // 工具态给个十字光标，让"下一次点击会加脚"看得见（对侧工具箱选中项同理）
    m_view->viewport()->setCursor(t == CfcTool::Select ? Qt::ArrowCursor : Qt::CrossCursor);
}

bool CfcEditor::AddPinAt(const QPointF& scenePos, bool input)
{
    if (m_editLocked) return false;
    auto* it = dynamic_cast<CfcElementItem*>(m_scene->itemAt(scenePos, QTransform()));
    if (it == nullptr) return false;
    const CfcElement* e = m_scene->element(it->elementId());
    if (e == nullptr || !CfcScene::CanAddPin(*e)) return false;
    PushUndoSnapshot();
    m_scene->AddPin(it->elementId(), input);
    return true;
}

// ---- 在线监视 / 调试（P6）----
void CfcEditor::SetLiveValues(const std::map<std::string, std::string>& lowerText)
{
    m_scene->SetLiveValues(lowerText);
}

bool CfcEditor::SetLiveValuesLowered(const QMap<QString, QString>& live)
{
    return m_scene->SetLiveValuesLowered(live);
}

void CfcEditor::SetForceMarks(const std::map<std::string, std::string>& forced,
                              const std::map<std::string, std::string>& prepared)
{
    m_scene->SetForceMarks(forced, prepared);
}

bool CfcEditor::ToggleBreakpoint(QString* why)
{
    QString w;
    const std::map<long, int> before = m_scene->Breakpoints();
    if (!m_scene->ToggleBreakpointOnSelected(&w)) {
        if (why != nullptr) *why = w;
        if (!w.isEmpty()) emit hintMessage(w);   // 无选中/无元件：状态栏提示，不弹框
        return false;
    }
    if (m_scene->Breakpoints() != before) emit breakpointsChanged();
    return true;
}

bool CfcEditor::ClearBreakpoints()
{
    if (m_scene->Breakpoints().empty()) return false;
    m_scene->ClearBreakpoints();
    emit breakpointsChanged();
    return true;
}

void CfcEditor::BeginInlineEdit(CfcElementItem* item, int slot)
{
    if (m_editLocked || item == nullptr || slot < 0) return;
    if (InlineEditing()) CommitInlineEdit();   // 换格前先提交上一格（CODESYS BeginEdit 顺序）
    if (m_scene == nullptr || !m_scene->items().contains(item)) return;
    const CfcElement* e = m_scene->element(item->elementId());
    if (e == nullptr || static_cast<size_t>(slot) >= e->texts.size()) return;
    if (!e->texts[slot].modifiable) return;
    m_inlineItem = item;
    m_inlineSlot = slot;
    const QRectF r = item->textSlotRect(slot);
    // 槽矩形完整映射至视口坐标（含视图缩放），避免缩放后编辑框尺寸失配
    const QRectF vr = m_view->mapFromScene(item->mapToScene(r)).boundingRect();
    const int w = std::max(120, static_cast<int>(std::lround(vr.width())) + 6);
    const int h = std::max(22, static_cast<int>(std::lround(vr.height())) + 4);
    const int lx = static_cast<int>(std::lround(vr.left())) - 2;
    const int ty = static_cast<int>(std::lround(vr.top())) - 2;
    m_inline->setGeometry(lx, ty, w, h);
    m_inline->setText(QString::fromStdString(e->texts[slot].text));
    m_inline->raise();
    m_inline->show();
    if (m_inlineBtn != nullptr && m_inlineAssist) {
        const int btnW = 24;
        m_inlineBtn->setGeometry(lx + w, ty, btnW, h);
        m_inlineBtn->raise();
        m_inlineBtn->show();
    } else if (m_inlineBtn != nullptr) {
        m_inlineBtn->hide();
    }
    m_inline->setFocus();
    m_inline->selectAll();
}

bool CfcEditor::eventFilter(QObject* watched, QEvent* event)
{
    if (watched == m_inline && m_inlineItem != nullptr &&
        event->type() == QEvent::KeyPress) {
        auto* ke = static_cast<QKeyEvent*>(event);
        if (ke->key() == Qt::Key_Escape) {
            AbortInlineEdit();
            return true;
        }
        if ((ke->key() == Qt::Key_F2 && !ke->modifiers()) ||
            (ke->key() == Qt::Key_Space && (ke->modifiers() & Qt::ControlModifier))) {
            if (m_inlineBtn != nullptr && m_inlineAssist) {
                m_inlineBtn->click();
                return true;
            }
        }
    }
    return QWidget::eventFilter(watched, event);
}

void CfcEditor::CommitInlineEdit()
{
    if (m_inlineItem == nullptr) return;
    const long id = m_inlineItem->elementId();
    const int slot = m_inlineSlot;
    const QString text = m_inline->text();
    m_inlineItem = nullptr;
    m_inlineSlot = -1;
    m_inline->hide();
    if (m_inlineBtn != nullptr) m_inlineBtn->hide();
    const CfcElement* e = m_scene->element(id);
    if (e != nullptr && slot >= 0 && static_cast<size_t>(slot) < e->texts.size() &&
        QString::fromStdString(e->texts[slot].text) == text)
        return;
    // 符号闸门只对 Input/Output 的名称槽且输入为简单标识符（非字面量/复合表达式）时触发
    const QString trimmed = text.trimmed();
    const bool needGate =
        e != nullptr &&
        (e->kind == ladderapp::cfc::Input || e->kind == ladderapp::cfc::Output) &&
        slot == static_cast<int>(NameSlotOf(*e)) &&
        !WritableOperandName(trimmed).isEmpty() &&
        trimmed.compare(QLatin1String("TRUE"), Qt::CaseInsensitive) != 0 &&
        trimmed.compare(QLatin1String("FALSE"), Qt::CaseInsensitive) != 0;
    if (needGate && !m_scene->ApproveName(trimmed, this)) return;   // 宿主闸门不收就不落图
    PushUndoSnapshot();
    m_scene->SetText(id, slot, text);
}

void CfcEditor::AbortInlineEdit()
{
    m_inlineItem = nullptr;
    m_inlineSlot = -1;
    m_inline->hide();
    if (m_inlineBtn != nullptr) m_inlineBtn->hide();
}

bool CfcEditor::InlineEditing() const
{
    return m_inlineItem != nullptr && m_inline != nullptr && m_inline->isVisible();
}

void CfcEditor::onInlineCommitted()
{
    CommitInlineEdit();
}

void CfcEditor::showContextMenu(const QPoint& viewportPos)
{
    QMenu menu(this);
    // 右键落在某条连线上 → 先给"连线（路由）"菜单：控制点增删 / 锁定 / 恢复自动（P5）
    {
        const QPointF sp = m_view->mapToScene(viewportPos);
        const long wireId = m_scene->WireAt(sp, 6.0);
        if (wireId >= 0) {
            QMenu* wm = menu.addMenu(tr("连线"));
            QAction* acp = wm->addAction(tr("在此添加控制点"));
            connect(acp, &QAction::triggered, this, [this, wireId, sp] {
                if (m_editLocked) return;
                if (m_scene->IsJointPoint(sp)) {   // 共享干路的分叉点不下锚（与双击同一判据）
                    emit hintMessage(tr("干线结点处不能添加控制点（该段被多条连线共享）。"));
                    return;
                }
                PushUndoSnapshot();
                m_scene->AddControlPointOn(wireId, sp);
            });
            acp->setEnabled(!m_editLocked && !m_scene->IsJointPoint(sp));
            const int cpIdx = m_scene->ControlPointAt(wireId, sp, 8.0);
            QAction* rcp = wm->addAction(tr("删除最近控制点"));
            connect(rcp, &QAction::triggered, this, [this, wireId, cpIdx] {
                if (m_editLocked || cpIdx < 0) return;
                PushUndoSnapshot();
                m_scene->RemoveControlPointOn(wireId, cpIdx);
            });
            rcp->setEnabled(cpIdx >= 0 && !m_editLocked);
            const bool locked = m_scene->RoutingLocked(wireId);
            QAction* lk = wm->addAction(locked ? tr("解锁路由") : tr("锁定路由"));
            connect(lk, &QAction::triggered, this, [this, wireId, locked] {
                if (m_editLocked) return;
                PushUndoSnapshot();
                m_scene->SetRoutingLocked(wireId, !locked);
            });
            lk->setEnabled(!m_editLocked);
            QAction* cl = wm->addAction(tr("恢复自动路由"));
            connect(cl, &QAction::triggered, this, [this, wireId] {
                if (m_editLocked) return;
                PushUndoSnapshot();
                m_scene->ClearRoutingOn(wireId);
            });
            cl->setEnabled(!m_editLocked);
            QAction* toMark = wm->addAction(tr("转为连接标号（Source / Sink）"));
            connect(toMark, &QAction::triggered, this, [this, wireId] {
                if (m_editLocked) return;
                PushUndoSnapshot();
                QString mk;
                if (!m_scene->ConvertWireToMarks(wireId, &mk)) {
                    m_undoStack.DiscardLastPush();
                    return;
                }
                emit hintMessage(tr("已转为连接标号「%1」。").arg(mk));
            });
            toMark->setEnabled(!m_editLocked);
            wm->addSeparator();
            QAction* rerouteAll = wm->addAction(tr("重布所有未锁定连线"));
            connect(rerouteAll, &QAction::triggered, this, [this] {
                if (m_editLocked) return;
                PushUndoSnapshot();
                const int n = m_scene->RerouteAllConnections();
                if (n == 0) m_undoStack.DiscardLastPush();
                emit hintMessage(tr("已重布 %1 条连线（锁定路由保持不变）。").arg(n));
            });
            rerouteAll->setEnabled(!m_editLocked);
            menu.addSeparator();
        }
    }
    auto addIns = [&](const char* key, const QString& label) {
        QAction* a = menu.addAction(label);
        connect(a, &QAction::triggered, this, [this, key] { InsertAtViewCenter(QString::fromLatin1(key)); });
        a->setEnabled(!m_editLocked);
    };
    addIns("box", tr("插入功能块/运算符盒"));
    addIns("input", tr("插入输入元件（取值）"));
    addIns("output", tr("插入输出元件（赋值）"));
    addIns("sourceMark", tr("插入源连接标号"));
    addIns("sinkMark", tr("插入汇连接标号"));
    addIns("comment", tr("插入注释"));
    addIns("page", tr("插入页"));
    menu.addSeparator();
    // 页菜单：切页是视图选择（不进撤销栈），改页序与改归属是**改图**（先压快照）
    QMenu* pageMenu = menu.addMenu(tr("页"));
    {
        QAction* all = pageMenu->addAction(tr("显示全部页"));
        connect(all, &QAction::triggered, this, [this] { m_scene->SetCurrentPage(-1); });
        const std::vector<long> ids = m_scene->pageIds();
        for (long pid : ids) {
            const CfcElement* pe = m_scene->element(pid);
            QString nm = pe ? QString::fromStdString(ladderapp::CfcPageName(*pe))
                            : QString::number(pid);
            if (nm.isEmpty()) nm = tr("(未命名)");
            QAction* a = pageMenu->addAction(tr("切到页 %1").arg(nm));
            connect(a, &QAction::triggered, this, [this, pid] { m_scene->SetCurrentPage(pid); });
            QAction* up = pageMenu->addAction(tr("页 %1 前移").arg(nm));
            up->setEnabled(!m_editLocked);
            connect(up, &QAction::triggered, this, [this, pid] {
                if (m_editLocked) return;
                PushUndoSnapshot();
                if (!m_scene->MovePage(pid, -1)) m_undoStack.DiscardLastPush();
            });
            QAction* dn = pageMenu->addAction(tr("页 %1 后移").arg(nm));
            dn->setEnabled(!m_editLocked);
            connect(dn, &QAction::triggered, this, [this, pid] {
                if (m_editLocked) return;
                PushUndoSnapshot();
                if (!m_scene->MovePage(pid, 1)) m_undoStack.DiscardLastPush();
            });
            QAction* mv = pageMenu->addAction(tr("选中的元件归入页 %1").arg(nm));
            mv->setEnabled(!m_editLocked);
            connect(mv, &QAction::triggered, this, [this, pid] {
                if (m_editLocked) return;
                PushUndoSnapshot();
                if (!m_scene->MoveSelectedToPage(pid)) m_undoStack.DiscardLastPush();
            });
        }
    }
    menu.addSeparator();
    QAction* ordDf = menu.addAction(tr("按数据流整理（改发射序）"));
    ordDf->setEnabled(!m_editLocked);
    connect(ordDf, &QAction::triggered, this, &CfcEditor::OrderByDataFlow);
    QAction* ord = menu.addAction(tr("按拓扑整理（改发射序）"));
    ord->setEnabled(!m_editLocked);
    connect(ord, &QAction::triggered, this, &CfcEditor::OrderByTopology);
    QAction* editPg = menu.addAction(tr("编辑工作表 / 页幅面…"));
    editPg->setEnabled(!m_editLocked);
    connect(editPg, &QAction::triggered, this, [this] { EditPageSizeInteractive(-1); });
    // 执行次序三命令的另两条（对侧 OrderByTopologyCommand 是选中域整理、
    // SetExecutionOrderCommand 是手动钉第 N 位；上面那条整图重排顶的是 OrderByDataFlow
    // 的位置 —— 名字沿用我方既有的「按拓扑整理」）。
    const int selCount = m_scene->SelectedElementIds(/*excludePages=*/true).size();
    QAction* ordSel = menu.addAction(tr("按拓扑整理选中元件（改发射序）"));
    ordSel->setEnabled(!m_editLocked && selCount > 0);
    if (selCount == 0)
        ordSel->setToolTip(tr("先选中要整理的元件（这条只挪选中的那几个）"));
    connect(ordSel, &QAction::triggered, this,
            &CfcEditor::OrderTopologySelectionInteractive);
    QAction* pin = menu.addAction(tr("钉到第 N 位（改发射序）…"));
    pin->setEnabled(!m_editLocked && selCount == 1);
    if (selCount != 1)
        pin->setToolTip(tr("这条一次只作用于一枚选中的元件"));
    connect(pin, &QAction::triggered, this, &CfcEditor::PinExecutionOrderInteractive);
    QAction* stepUp = menu.addAction(tr("执行次序前移一位"));
    stepUp->setEnabled(!m_editLocked && selCount == 1);
    connect(stepUp, &QAction::triggered, this, [this] { StepExecutionOrderInteractive(-1); });
    QAction* stepDn = menu.addAction(tr("执行次序后移一位"));
    stepDn->setEnabled(!m_editLocked && selCount == 1);
    connect(stepDn, &QAction::triggered, this, [this] { StepExecutionOrderInteractive(1); });
    menu.addSeparator();
    // 连接操作（SelectConnectedPins / ConnectSelectedPins / RerouteAll）
    {
        const QVector<long> sel = m_scene->SelectedElementIds();
        const bool hasSel = !sel.isEmpty();
        QAction* selConn = menu.addAction(tr("选中相连元件"));
        selConn->setEnabled(hasSel);
        connect(selConn, &QAction::triggered, this, [this, sel] {
            const int n = m_scene->SelectConnectedElements(sel);
            emit hintMessage(tr("已扩展选中 %1 个相连元件。").arg(n));
        });
        QAction* connSel = menu.addAction(tr("自动连接选中元件"));
        connSel->setEnabled(!m_editLocked && sel.size() >= 2);
        connect(connSel, &QAction::triggered, this, [this] {
            if (m_editLocked) return;
            PushUndoSnapshot();
            const int n = m_scene->ConnectSelectedElements();
            if (n == 0) {
                m_undoStack.DiscardLastPush();
                emit hintMessage(tr("选中元件间没有可对接的空闲输出/输入脚。"));
                return;
            }
            emit hintMessage(tr("已自动创建 %1 条连线。").arg(n));
        });
        QAction* reroute = menu.addAction(tr("重布所有连线"));
        reroute->setEnabled(!m_editLocked);
        connect(reroute, &QAction::triggered, this, [this] {
            if (m_editLocked) return;
            PushUndoSnapshot();
            const int n = m_scene->RerouteAllConnections();
            if (n == 0) m_undoStack.DiscardLastPush();
            emit hintMessage(tr("已重布 %1 条未锁定连线。").arg(n));
        });
        menu.addSeparator();
        QAction* grp = menu.addAction(tr("分组"));
        grp->setEnabled(!m_editLocked && hasSel);
        connect(grp, &QAction::triggered, this, [this] {
            if (m_editLocked) return;
            PushUndoSnapshot();
            if (m_scene->GroupSelection() == 0) m_undoStack.DiscardLastPush();   // 没成组就不留空撤销步
        });
        QAction* ugr = menu.addAction(tr("取消分组"));
        ugr->setEnabled(!m_editLocked && m_scene->SelectionHasGroup());
        connect(ugr, &QAction::triggered, this, [this] {
            if (m_editLocked) return;
            PushUndoSnapshot();
            if (m_scene->UngroupSelection() == 0) m_undoStack.DiscardLastPush();
        });
        QAction* tf = menu.addAction(tr("置前（改发射序）"));
        tf->setEnabled(!m_editLocked && hasSel);
        connect(tf, &QAction::triggered, this, [this] { ZOrderSelection(true); });
        QAction* tb = menu.addAction(tr("置后（改发射序）"));
        tb->setEnabled(!m_editLocked && hasSel);
        connect(tb, &QAction::triggered, this, [this] { ZOrderSelection(false); });
        QAction* snap = menu.addAction(tr("吸附网格"));
        snap->setCheckable(true);
        snap->setChecked(m_scene->SnapToGrid());
        connect(snap, &QAction::toggled, this, [this](bool on) { m_scene->SetSnapToGrid(on); });
        QAction* ac = menu.addAction(tr("拖动贴合自动连线"));
        ac->setCheckable(true);
        ac->setChecked(m_scene->AutoConnectEnabled());
        connect(ac, &QAction::toggled, this, [this](bool on) { m_scene->SetAutoConnectEnabled(on); });
        QAction* wc = menu.addAction(tr("连线按类型着色"));
        wc->setCheckable(true);
        wc->setChecked(m_scene->WireColorEnabled());
        connect(wc, &QAction::toggled, this, [this](bool on) { m_scene->SetWireColorEnabled(on); });
        QAction* ec = menu.addAction(tr("编辑连线类型颜色…"));
        connect(ec, &QAction::triggered, this, &CfcEditor::EditLineColorsInteractive);
    }
    // 重构两操作的画布入口（P8）：删变量 / 按接口次序重排引脚。只对**右键落点那个元件**生效。
    {
        const QPointF sp = m_view->mapToScene(viewportPos);
        long hitId = -1;
        if (auto* it = dynamic_cast<CfcElementItem*>(m_scene->itemAt(sp, QTransform())))
            hitId = it->elementId();
        const CfcElement* he = (hitId >= 0) ? m_scene->element(hitId) : nullptr;
        if (he != nullptr && (he->kind == cfc::Input || he->kind == cfc::Output)) {
            const QString nm = QString::fromStdString(he->name()).trimmed();
            QAction* dv = menu.addAction(tr("删除变量 %1（连带引用元件）").arg(nm));
            dv->setEnabled(!m_editLocked && !nm.isEmpty());
            connect(dv, &QAction::triggered, this, [this, nm] { DropVariableByName(nm); });
            // 在线/调试态：写值 / 强制 / 释放强制。此前 CFC 只有角标显示（F 标记画得出来，
            // 但没有任何下发入口），撤强制还得去监视表找那一格。
            if (m_editLocked && HasValueHooks()) {
                const QString operand = WritableOperandName(nm);
                menu.addSeparator();
                QAction* wAct = menu.addAction(tr("写入值…"));
                wAct->setToolTip(tr("改这一格一次：下一拍被程序覆盖，不带 F 标记"));
                QAction* fAct = menu.addAction(tr("强制值…"));
                fAct->setToolTip(tr("冻结这一格：程序写不进去，直到释放"));
                QAction* rAct = menu.addAction(tr("释放强制"));
                rAct->setEnabled(!operand.isEmpty() && m_scene->IsForced(operand));
                const bool writable = !operand.isEmpty();
                wAct->setEnabled(writable);
                fAct->setEnabled(writable);
                connect(wAct, &QAction::triggered, this, [this, operand] {
                    AskAndWriteCfcValue(operand, false);
                });
                connect(fAct, &QAction::triggered, this, [this, operand] {
                    AskAndWriteCfcValue(operand, true);
                });
                connect(rAct, &QAction::triggered, this, [this, operand] {
                    QString why;
                    if (!m_valueRelease(operand, &why)) {
                        QMessageBox::warning(this, tr("释放强制"),
                                             why.isEmpty() ? tr("没能释放（原因未知）") : why);
                        return;
                    }
                    emit hintMessage(tr("已释放 %1 的强制").arg(operand));
                });
            }
        }
        if (he != nullptr && CfcScene::CanAddPin(*he)) {   // 盒/选择器/合成器才有引脚可排
            QAction* rp = menu.addAction(tr("按接口次序重排引脚"));
            rp->setEnabled(!m_editLocked && !m_ifaceOrder.empty());
            connect(rp, &QAction::triggered, this, [this, hitId] { ReorderPinsByInterface(hitId); });
            QAction* rst = menu.addAction(tr("重置引脚（清除修饰与多余未连脚）"));
            rst->setEnabled(!m_editLocked);
            connect(rst, &QAction::triggered, this, [this, hitId] {
                if (m_editLocked) return;
                PushUndoSnapshot();
                const int n = m_scene->ResetPins(hitId);
                if (n == 0) {
                    m_undoStack.DiscardLastPush();
                    emit hintMessage(tr("该元件引脚已是默认状态，无需重置。"));
                    return;
                }
                emit hintMessage(tr("已重置 %1 项引脚设置。").arg(n));
            });
        }
        if (he != nullptr && (he->kind == cfc::SourceMark || he->kind == cfc::SinkMark)) {
            QAction* toWire = menu.addAction(tr("转为直接连线"));
            toWire->setEnabled(!m_editLocked);
            connect(toWire, &QAction::triggered, this, [this, hitId] {
                if (m_editLocked) return;
                PushUndoSnapshot();
                if (!m_scene->ConvertMarksToWire(hitId)) {
                    m_undoStack.DiscardLastPush();
                    emit hintMessage(tr("未找到匹配的源/汇连接标号或缺少连线，无法转换。"));
                    return;
                }
                emit hintMessage(tr("已将连接标号合并为直接连线。"));
            });
        }
        // 单步到此（一次性断点 + 继续）：登录态才成立，与写值/强制同一组判据。
        // 元件 id 交宿主查落点（注释/输入这类纯数据源会被拒，宿主给状态栏一句原因）。
        if (he != nullptr && m_editLocked && HasElementStepHook()) {
            menu.addSeparator();
            QAction* st = menu.addAction(tr("单步到此"));
            st->setStatusTip(tr("继续运行，停在这一枚（一次性；命中即撤，不进断点表）"));
            const long hid = hitId;
            connect(st, &QAction::triggered, this, [this, hid] {
                m_elementStep(QString::number(hid));
            });
        }
        // ---- 引脚修饰 / 调用形态 / 可扩展输入（模型与编译早就认了，缺的是入口）----
        if (he != nullptr && !m_editLocked) {
            auto* hitItem = dynamic_cast<CfcElementItem*>(
                m_scene->itemAt(m_view->mapToScene(viewportPos), QTransform()));
            const QPointF local = hitItem != nullptr
                                      ? hitItem->mapFromScene(m_view->mapToScene(viewportPos))
                                      : QPointF();
            const int inIdx = hitItem != nullptr ? hitItem->inputPinAt(local) : -1;
            const int outIdx = hitItem != nullptr ? hitItem->outputPinAt(local) : -1;
            const long hid = hitId;
            // 取反泡：落在哪个脚上就翻哪个脚（对侧 NegateCommand 的单元格级语义）
            if (inIdx >= 0 || outIdx >= 0) {
                QAction* neg = menu.addAction(
                    tr("取反这一脚（%1）")
                        .arg(inIdx >= 0 ? tr("输入脚 %1").arg(inIdx + 1)
                                        : tr("输出脚 %1").arg(outIdx + 1)));
                connect(neg, &QAction::triggered, this, [this, hid, inIdx, outIdx] {
                    PushUndoSnapshot();
                    if (inIdx >= 0) m_scene->ToggleNegate(hid, true, inIdx);
                    else m_scene->ToggleNegate(hid, false, outIdx);
                });
            }
            // S= / R= / REF=：赋值目标侧修饰（输出元件的输入脚）
            if (he->kind == ladderapp::cfc::Output && inIdx >= 0) {
                QMenu* mod = menu.addMenu(tr("赋值修饰"));
                struct { const char* label; int v; } kMods[] = {
                    {"：=", ladderapp::cfc::SrrAssign},
                    {"S=", ladderapp::cfc::SrrSet},
                    {"R=", ladderapp::cfc::SrrReset},
                    {"REF=", ladderapp::cfc::SrrRef},
                };
                const int cur = static_cast<size_t>(inIdx) < he->inputs.size()
                                    ? he->inputs[static_cast<size_t>(inIdx)].setReset
                                    : ladderapp::cfc::SrrAssign;
                for (const auto& m : kMods) {
                    QAction* a = mod->addAction(QString::fromUtf8(m.label));
                    a->setCheckable(true);
                    a->setChecked(cur == m.v);
                    const int v = m.v;
                    connect(a, &QAction::triggered, this, [this, hid, inIdx, v] {
                        PushUndoSnapshot();
                        if (!m_scene->SetPinSetReset(hid, true, inIdx, v))
                            m_undoStack.DiscardLastPush();
                        if (v == ladderapp::cfc::SrrRef)
                            emit hintMessage(tr("REF= 已标上：本运行时不支持，编译会点名报错"
                                                 "（与旧版 CODESYS 同一条报错）。"));
                    });
                }
            }
            // 调用种类（对侧 SetKindOfCallCommand）：画不出 FB 实例调用/函数调用就是这条没入口
            if (he->kind == ladderapp::cfc::Box) {
                QAction* renInst = menu.addAction(tr("重命名实例…"));
                connect(renInst, &QAction::triggered, this, [this, hid] {
                    if (m_editLocked) return;
                    const CfcElement* curE = m_scene->element(hid);
                    if (curE == nullptr) return;
                    bool ok = false;
                    const QString curInst = QString::fromStdString(curE->instance());
                    const QString nextInst = QInputDialog::getText(
                        this, tr("重命名实例"), tr("实例名："), QLineEdit::Normal, curInst, &ok);
                    if (!ok) return;
                    const QString trimmedInst = nextInst.trimmed();
                    if (trimmedInst == curInst) return;
                    PushUndoSnapshot();
                    m_scene->SetText(hid, static_cast<int>(NameSlotOf(*curE) + 1), trimmedInst);
                });
                QMenu* call = menu.addMenu(tr("调用种类"));
                struct { const char* label; int v; } kCalls[] = {
                    {"运算符/函数式", ladderapp::cfc::KocOperator},
                    {"函数调用（结果写隐式变量）", ladderapp::cfc::KocFunction},
                    {"功能块实例调用", ladderapp::cfc::KocInstance},
                    {"只调用不取值", ladderapp::cfc::KocSideEffectOnly},
                };
                for (const auto& c : kCalls) {
                    QAction* a = call->addAction(QString::fromUtf8(c.label));
                    a->setCheckable(true);
                    a->setChecked(he->kindOfCall == c.v);
                    const int v = c.v;
                    connect(a, &QAction::triggered, this, [this, hid, v] {
                        PushUndoSnapshot();
                        if (!m_scene->SetKindOfCall(hid, v)) m_undoStack.DiscardLastPush();
                    });
                }
                if (m_scene->CanExtendInputs(*he)) {
                    QAction* plus = menu.addAction(tr("增加一个可扩展输入脚"));
                    connect(plus, &QAction::triggered, this, [this, hid] {
                        PushUndoSnapshot();
                        if (!m_scene->AddExtensibleInput(hid)) m_undoStack.DiscardLastPush();
                    });
                    QAction* minus = menu.addAction(tr("删掉最后一个可扩展输入脚"));
                    connect(minus, &QAction::triggered, this, [this, hid] {
                        PushUndoSnapshot();
                        if (!m_scene->RemoveExtensibleInput(hid)) m_undoStack.DiscardLastPush();
                    });
                    QAction* clean = menu.addAction(tr("删除未用的输入脚"));
                    connect(clean, &QAction::triggered, this, [this, hid] {
                        PushUndoSnapshot();
                        const int n = m_scene->RemoveUnusedPins(hid);
                        if (n == 0) m_undoStack.DiscardLastPush();
                        else emit hintMessage(tr("删掉了 %1 个没连线的输入脚。").arg(n));
                    });
                }
                // EN/ENO 门：开 = 0 号位插一枚 EN 输入脚 + 一枚 ENO 输出脚（固定标签，
                // 画布不给改）；关 = 摘掉这两枚。引脚表与标志一起动，规则在模型里。
                // 运算符盒没有调用体（开了编译期也点名），摆出来但说清为什么点不了。
                if (he->kind == ladderapp::cfc::Box) {
                    std::string convProbe;
                    const bool opBox =
                        ladderapp::CfcFindOperator(he->name()) != nullptr ||
                        ladderapp::CfcIsConversionName(he->name(), convProbe);
                    QAction* eneno = menu.addAction(tr("EN/ENO 门"));
                    eneno->setCheckable(true);
                    eneno->setChecked(he->enEno);
                    eneno->setToolTip(tr("在 0 号位插入 EN 输入脚与 ENO 输出脚"
                                         "（调用被 EN 门控，ENO 透传 EN）"));
                    if (opBox) {
                        eneno->setEnabled(false);
                        eneno->setToolTip(tr("运算符盒没有调用体，开不了 EN/ENO"
                                             "（对侧同一条报错）"));
                    }
                    connect(eneno, &QAction::triggered, this, [this, hid](bool on) {
                        PushUndoSnapshot();
                        QString why;
                        if (!m_scene->SetEnEno(hid, on, &why)) {
                            m_undoStack.DiscardLastPush();
                            QMessageBox::warning(this, tr("EN/ENO 门"),
                                                 why.isEmpty() ? tr("没能切换（原因未知）")
                                                               : why);
                            return;
                        }
                        emit hintMessage(on ? tr("已开 EN/ENO：0 号位插入 EN/ENO 两枚脚")
                                            : tr("已关 EN/ENO：摘掉 EN/ENO 两枚脚"));
                    });
                }
            }
        }
    }
    menu.addSeparator();
    // 工艺参数（P7）：改选中盒的参数表，编译期合成 __InitializeParameters_<POU>
    QAction* par = menu.addAction(tr("编辑工艺参数…"));
    connect(par, &QAction::triggered, this, &CfcEditor::EditParameters);
    par->setEnabled(!m_editLocked);
    menu.addSeparator();
    // 剪贴板（进程内，与 FBD/SFC 同一套菜单词；粘贴落点 = 右键处，即子图最小角）
    QAction* cut = menu.addAction(tr("剪切"));
    connect(cut, &QAction::triggered, this, &CfcEditor::CutSelection);
    cut->setEnabled(!m_editLocked);
    QAction* copy = menu.addAction(tr("复制"));
    connect(copy, &QAction::triggered, this, &CfcEditor::CopySelection);
    QAction* paste = menu.addAction(tr("粘贴"));
    connect(paste, &QAction::triggered, this, [this, viewportPos] {
        PasteSelectionAt(m_view->mapToScene(viewportPos));
    });
    paste->setEnabled(!m_editLocked && HasClipboard());
    QAction* del = menu.addAction(tr("删除"));
    connect(del, &QAction::triggered, this, &CfcEditor::DeleteSelected);
    menu.addSeparator();
    QAction* un = menu.addAction(tr("撤销"));
    connect(un, &QAction::triggered, this, &CfcEditor::Undo);
    un->setEnabled(CanUndo());
    QAction* rd = menu.addAction(tr("重做"));
    connect(rd, &QAction::triggered, this, &CfcEditor::Redo);
    rd->setEnabled(CanRedo());
    menu.exec(m_view->mapToGlobal(viewportPos));
}
