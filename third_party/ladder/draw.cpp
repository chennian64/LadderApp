//-----------------------------------------------------------------------------
// Copyright 2007 Jonathan Westhues
//
// This file is part of LDmicro.
// 
// LDmicro is free software: you can redistribute it and/or modify
// it under the terms of the GNU General Public License as published by
// the Free Software Foundation, either version 3 of the License, or
// (at your option) any later version.
// 
// LDmicro is distributed in the hope that it will be useful,
// but WITHOUT ANY WARRANTY; without even the implied warranty of
// MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
// GNU General Public License for more details.
// 
// You should have received a copy of the GNU General Public License
// along with LDmicro.  If not, see <http://www.gnu.org/licenses/>.
//------
//
// Routines for drawing the ladder diagram as a schematic on screen. This
// includes the stuff to figure out where we should draw each leaf (coil,
// contact, timer, ...) element on screen and how we should connect them up
// with wires.
// Jonathan Westhues, Oct 2004
//-----------------------------------------------------------------------------
#include "ldmicro.h"
#include "drawwindow.h"
#include "circuit.h"
#include "maincontrols.h"   // LadderMenuIcon：网络右键菜单图标
#include "simulate.h"
#include <algorithm>
#include <cstdio>          // sprintf（CTC 计数器/移位寄存器等绘制文本）
#include <QPainterPath>
#include <QToolTip>
#include <QMenu>
#include <QLineEdit>
#include <QKeyEvent>
#include <QScrollArea>
#include <QScrollBar>      // 缩放锚定：滚动区滚动条的读写
#include <QPointer>        // 锚定补偿延迟到下一拍，滚动条用 QPointer 持有
#include <QTimer>
#include <QDragEnterEvent> // 工具箱 → 画布的拖放插入
#include <QDropEvent>
#include <QMimeData>
#include <QtMath>
#define TOO_LONG Lang::Tr("!!!too long!!!")

// 网络表头文字的起笔 x：让开左母线（母线在 X_PADDING-FONT_WIDTH 起宽 4），
// 否则 "Program" 的头几个字要压在灰条上糊成一片
constexpr int RUNG_HDR_X = X_PADDING + 4;

// 显示矩阵（命中表/光标表）的越界判据。以前越界走 oops() = exit(1)：一条宽度超过
// DISPLAY_MATRIX_X_SIZE 的梯级就能把整个 IDE 带走，而且装载后撤销栈是空的
// （Circuit 装载会 UndoFlush），CheckBoundsUndoIfFails 那条"回退一步"的兜底根本不成立。
// 现在报一条诊断并跳过这一格：显示矩阵本就只描述前 32 格，超出的单元不进表而已。
#define DM_OUT_OF_BOUNDS(gx, gy) \
    ((gx) >= DISPLAY_MATRIX_X_SIZE || (gx) < 0 || \
     (gy) >= DISPLAY_MATRIX_Y_SIZE || (gy) < 0)

// 重绘是逐格、逐帧跑的，同一条过宽梯级会撞成千次越界；每次重建显示矩阵只点名
// 第一次，免得诊断表（上限 256 条）被刷满而把真正的编译错误挤掉。
void DrawWidget::ReportRungTooWideOnce(int gx, int gy)
{
    if(m_rungTooWideReported) return;
    m_rungTooWideReported = true;
    LdUtil::Error(Lang::Tr("Rung is too wide for the %d-column canvas; cell (%d,%d) "
                           "and everything right of it cannot be selected. "
                           "Split the rung or delete elements."),
                  DISPLAY_MATRIX_X_SIZE, gx, gy);
}
void DrawWidget::SetTimer(QWidget* hWid, UINT  nIDEvent, UINT uElapse)
{
    switch(nIDEvent)
    {
    case TIMER_SIMULATEQ:
    {
        SimulateTimer = hWid->startTimer(uElapse);
    }
        break;
    }
}

BOOL DrawWidget::KillTimer(QWidget* hWid, UINT uIDEvent)
{
    switch(uIDEvent)
    {
    case TIMER_SIMULATEQ:
        hWid->killTimer(SimulateTimer);
        SimulateTimer = 0;
        break;
    }

    return TRUEQ;
}
void DrawWidget::keyReleaseEvent(QKeyEvent *event)
{
    auto shift=(event->modifiers() & Qt::ShiftModifier)!=0;
    _control->SetShiftDown(shift);
}
void DrawWidget::keyPressEvent(QKeyEvent* event)
{
    int wParam = event->key();

    if(_control->IsSimulate())
    {
        switch(wParam)
        {
        case VK_DOWNQ:
        case VK_UPQ:
        case VK_LEFTQ:
        case VK_RIGHTQ:
            repaint();
            break;
        case VK_RETURNQ:
        case VK_ESCAPEQ:
            if(!_control->IsMonitor())
                _control->ToggleSimulationMode();
            break;
        }
    }
    auto shift=(event->modifiers() & Qt::ShiftModifier)!=0;
    _control->SetShiftDown(shift);

    switch(wParam)
    {
    case VK_UPQ:
        if(shift)
        {
            if(!_control->IsMonitor())
                _control->ProcessMenu(MNU_PUSH_RUNG_UP);
        }
        else
        {
            _control->MoveCursorKeyboard(wParam);
        }

        repaint();
        break;

    case VK_DOWNQ:
        if(shift)
        {
            if(!_control->IsMonitor())
                _control->ProcessMenu(MNU_PUSH_RUNG_DOWN);
        }
        else
        {
            _control->MoveCursorKeyboard(wParam);
        }

        repaint();
        break;

    case VK_RIGHTQ:
    case VK_LEFTQ:
        _control->MoveCursorKeyboard(wParam);
        repaint();
        break;

    case VK_TABQ:
    case Qt::Key_Backtab:
        // CODESYS 的走格键：Tab 沿梯级往右一格、Shift+Tab 往左一格（Qt 把 Shift+Tab
        // 报成 Key_Backtab）。方向键也能走，但 Tab 是手不用离开主键盘的那条路；
        // LDmicro 原版没有它，Tab 会掉进 Qt 的焦点切换、把焦点从画布上丢掉。
        _control->MoveCursorKeyboard(wParam == VK_TABQ ? VK_RIGHTQ : VK_LEFTQ);
        event->accept();
        repaint();
        break;

    case VK_RETURNQ:
        if(!_control->IsMonitor())
            _control->EditSelectedElement();
        repaint();
        break;

    case VK_ESCAPEQ:
        // Esc：先退框选多选，再退走线高亮（主选中/光标保留——它是插入锚点）
        if(_control->GetCircuit()->HasMultiSelection()) {
            _control->GetCircuit()->ClearMultiSelection();
            repaint();
        } else if(HasWireSelection()) {
            ClearWireSelection();
            repaint();
        }
        break;

    case VK_DELETEQ:
        // 导线选中 + Del = 删除该导线所属的并联支路（CODESYS 式拆支路）。
        // 串联导线是结构隐式的，不可删：DeleteBranchOfLeaf 内部拒绝，无副作用。
        // 竖直复接段没有归属叶（owner 为空）→ 同样无操作。
        if(HasWireSelection()) {
            ElemLeaf *owner = WireSpanOwnerAt(m_wireSelPos);
            ClearWireSelection();
            if(owner != nullptr)
                _control->DeleteBranchOfLeaf(owner);
            repaint();
        }
        break;

    case Qt::Key_K:
        // 选中"指令盒位输入的引脚引线"后按 Ctrl+K（= 插入触点）：该 BOOL 形参
        // 变成一条挂触点的喂养支路（CODESYS：BOOL 参数变连线 / 选中引脚上的线
        // 再加 Contact）。普通走线上的插入触点仍走 QAction 的原有路径，这里只
        // 接管引脚引线这一种——ShortcutOverride 里已经把这个组合键抢过来了。
        if((event->modifiers() & Qt::ControlModifier) && HasPinSelection() &&
           !_control->IsMonitor())
        {
            ElemLeaf *box = m_pinSelBox;
            const int row = m_pinSelRow;
            ClearPinSelection();
            ClearWireSelection();
            _control->AddBoxInputBranch(box, row);
            repaint();
            event->accept();
        }
        break;

    case Qt::Key_Home:
        // 回到图纸左上角第一个元件（与"光标回左上"同一个入口）。
        // 没有网络起点这个概念时这是最可预期的定位：整图的开头。
        if(!_control->IsMonitor()) {
            _control->GetCircuit()->MoveCursorTopLeft();
            repaint();
            event->accept();   // 吞掉：别让它在滚动区上再走一遍
        }
        break;

    case Qt::Key_PageUp:
    case Qt::Key_PageDown: {
        // 翻页 = 视口整页滚动（不动选中/光标）。LD 的"页"是视口高度而不是网络
        // 边界，所以这里只滚视口；要按网络走请用 Home / 转到网络。
        QScrollArea* sa = _control->GetScrollArea();
        if(sa != nullptr && sa->verticalScrollBar() != nullptr) {
            QScrollBar* v = sa->verticalScrollBar();
            const int step = qMax(FONT_HEIGHT * 4, sa->viewport()->height() - FONT_HEIGHT * 2);
            v->setValue(v->value() + (event->key() == Qt::Key_PageUp ? -step : step));
            event->accept();
        }
        break;
    }

    case Qt::Key_F2:
        // F2 = 编辑选中元件的属性框（与 Return 同一条路；CODESYS 里的习惯键）
        if(!_control->IsMonitor()) {
            _control->EditSelectedElement();
            repaint();
            event->accept();
        }
        break;

    default:
        break;
    }

    return;
}

//-----------------------------------------------------------------------------
// 拉线连接（CODESYS 式）：按下元件并拖动到另一元件，释放后重构为并联支路。
// 按下时只记录位置；移动超过阈值且按在元件上才进入拉线状态并绘制橡皮筋预览；
// 普通单击（未越阈值）保持原有的选中/定位行为。
//-----------------------------------------------------------------------------
void DrawWidget::PosToGrid(const QPoint &p, int *gx, int *gy) const
{
    int x = p.x();
    int y = p.y() + FONT_HEIGHT/2;
    *gx = (x - X_PADDING)/(POS_WIDTH*FONT_WIDTH);
    *gy = (y - Y_PADDING)/(POS_HEIGHT*FONT_HEIGHT);
}

void DrawWidget::ResetWireDrag()
{
    m_wireDragging = false;
    m_wireValid = false;
    m_wireWireMode = false;
    m_wireSrcIsWire = false;
    m_wireSrc = nullptr;
    m_wireRungLeaf = nullptr;
    m_wireSrcGx = m_wireSrcGy = -1;
    m_wireCurGx = m_wireCurGy = -1;
    m_wireAnchor = QPointF();
    m_wireSrcRung = -1;
    m_wireDstPt = QPointF();
    m_wireDstSnap = false;
    m_rubberActive = false;
    ClearSpot();   // 插入点标记/⛔ 与拖动同生命周期
}

// 拉线落点吸附半径（像素）：光标离源梯级的控制点这么近就吸过去。吸附只在
// 源梯级里找，所以拉线的控制点交互天然"网格之间互不影响"（不跨梯级）。
static const qreal kWireSnapDist = FONT_HEIGHT * 0.6;

// 光标离能量线超过这么多像素才算"指到本体的上/下半区"（而不是指在那条线上）：
// 触点竖杆高 22、中央那枚 △▽ 菱形上下各 11 —— 取 6 让菱形看得见的半个面就能
// 点亮，同时又给串联方位留出线两侧各 6px 的窄带（◇/▢ 就画在这条线上）。
constexpr qreal kParallelSpotZone = 6.0;
// 目标类型没有符号本体框（功能块/占位符，判定带退回格子中心 ±14px）时的阈值：
// 一格行高 48、能量线只比格子中心高 4px，取 14 才等价于"指到行带的上/下三分之一"。
constexpr qreal kParallelSpotZoneWide = 14.0;

//-----------------------------------------------------------------------------
// CODESYS 式插入点探测（元件本体拖动落地用）：命中元件与方位（◇插前/▢插后/
// △▽并联）由 Circuit 的几何探测给出，能不能插由闸门（CanInsertAtSpot）回答。
// 悬停源元件自己时按"没有插入点"处理（不能插到自己身上），退回落格预览。
//-----------------------------------------------------------------------------
void DrawWidget::ProbeSpot(const QPoint &contentPos, bool copy)
{
    m_spotTarget = nullptr;
    m_spotState = SELECTED_NONE;
    m_spotAnchorGx = m_spotAnchorGy = -1;
    m_spotValid = false;
    m_cursorBad = false;
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    if(cir == nullptr) return;
    if(contentPos.x() < 0 || contentPos.y() < 0) return;
    if(RungHeaderAt(contentPos, nullptr) >= 0) return;   // 表头不属于网络体
    int gx = 0, gy = 0;
    PosToGrid(contentPos, &gx, &gy);
    if(gx < 0 || gy < 0) return;
    ElemLeaf *target = nullptr;
    int state = SELECTED_NONE;
    int agx = -1, agy = -1;
    if(!cir->ProbeInsertSpot(gx, gy, contentPos.x(), &target, &state, &agx, &agy)) return;
    if(target == nullptr || target == m_moveLeaf) return;
    // 注释/占位符不是"能指给人看的元件"（与 ConnectableLeafAt 同口径）：不当插入点
    if(cir->ConnectableLeafAt(agx, agy) != target) return;
    m_spotTarget = target;
    m_spotAnchorGx = agx;
    m_spotAnchorGy = agy;
    m_spotState = state;
    // CODESYS 式"指着本体＝给并联方位"：光标压在本体上（横向落在 ParallelZoneRect
    // 内 = 画出来的那枚菱形所在的那一带）时，按它在能量线上/下改成上/下并联方位。
    // 不这么改的话，光标那一点落在**目标自己的格里**，ProbeInsertSpot 只会给
    // LEFT/RIGHT —— 中央那对 △▽ 指哪都不亮（用户："也不变绿色"）。贴在本体左右
    // 两侧的窄带仍是串联方位，正好对应画在那里的 ◇/▢。
    if(m_spotState == SELECTED_LEFT || m_spotState == SELECTED_RIGHT) {
        const QRectF symR = SymbolRectOf(target);
        const QRectF bodyR = symR.isNull() ? ParallelZoneRect(target) : symR;
        const QRectF cellR = LeafPixelRect(target);
        if(!bodyR.isNull() && !cellR.isNull() &&
           contentPos.x() >= bodyR.left() && contentPos.x() <= bodyR.right())
        {
            // 能量线＝目标首行那条线（与 DrawInsertMarkers 同式）
            const qreal lineY = cellR.top() + (POS_HEIGHT/2)*FONT_HEIGHT
                                - FONT_HEIGHT/4;
            // 有符号本体（触点竖杆/线圈弧）：中央那枚菱形上下各 11px，离 6px 就
            // 算指到了上半/下半边；没有符号本体（功能块/占位符）时带子退回格子
            // 中心窄带，要求**明显**偏上/偏下（14px）才认并联 —— 格子中心离
            // 能量线只有 4px，阈值给小了会把"落在格子中央"的串联插入判成并联
            //（--shot 的拖放探针就是照格子中心落的）。
            const qreal vZone = symR.isNull() ? kParallelSpotZoneWide
                                              : kParallelSpotZone;
            const qreal dy = contentPos.y() - lineY;
            if(dy <= -vZone) m_spotState = SELECTED_ABOVE;
            else if(dy >= vZone) m_spotState = SELECTED_BELOW;
        }
    }
    // 闸门给的是"将要插进去的类型"：元件本体拖动＝源元件的类型（m_moveWhich），
    // 工具箱/变量表拖放＝幽灵叶的类型（m_ghostWhich）
    const int which = m_moveLeaf != nullptr ? m_moveWhich : m_ghostWhich;
    if(m_moveLeaf != nullptr && (m_spotState == SELECTED_ABOVE ||
                                 m_spotState == SELECTED_BELOW)) {
        // 元件拖动落到上/下并联腿：落地走 DragMoveToParallel，约束比闸门更具体
        // （WireConnectProbe：不与源同处一条显示行、且搬完源梯级不能空），
        // 按它判才与落地一致。元件本体拖动是允许跨梯级的（把一个元件从别的网络
        // 拖到目标上/下方当并联支路），故 allowCrossRung=TRUEQ；Ctrl 复制不动源，
        // keepSrc 跟着 copy 走。
        m_spotValid = cir->WireConnectProbe(m_moveLeaf, target, TRUEQ,
            copy ? TRUEQ : FALSEQ) == Circuit::WIRE_OK;
    } else {
        m_spotValid = cir->CanInsertAtSpot(target, m_spotState, which) == TRUEQ;
    }
    m_cursorBad = !m_spotValid;
}

void DrawWidget::ClearSpot()
{
    m_spotTarget = nullptr;
    m_spotState = SELECTED_NONE;
    m_spotAnchorGx = m_spotAnchorGy = -1;
    m_spotValid = false;
    m_cursorBad = false;
}

//-----------------------------------------------------------------------------
// 某元件的像素外接框（显示矩阵里它占的所有格的外包，内容坐标）。插入点标记
// 与拖动引导线都按它定位；元件没登记（折叠网络/幽灵/越界）时返回空矩形。
//-----------------------------------------------------------------------------
QRectF DrawWidget::LeafPixelRect(ElemLeaf *leaf) const
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    if(leaf == nullptr || cir == nullptr) return QRectF();
    auto &dm = cir->GetDisplayMatrix();
    int minGx = -1, minGy = -1, maxGx = -1, maxGy = -1;
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
            if(dm[i][j] != leaf) continue;
            if(minGx < 0) { minGx = maxGx = i; minGy = maxGy = j; }
            else {
                minGx = qMin(minGx, i); maxGx = qMax(maxGx, i);
                minGy = qMin(minGy, j); maxGy = qMax(maxGy, j);
            }
        }
    }
    if(minGx < 0) return QRectF();
    const qreal cellW = POS_WIDTH*FONT_WIDTH, cellH = POS_HEIGHT*FONT_HEIGHT;
    QRectF r(X_PADDING + minGx*cellW, Y_PADDING + minGy*cellH,
             (maxGx - minGx + 1)*cellW, (maxGy - minGy + 1)*cellH);
    // 指令盒按内容收宽后，登记格外接框（InsnBoxCols×POS_WIDTH，含框外
    // 实参/值方块与后继避让的预留）比画出来的框宽 —— 插入标记/拖动引导线
    // 要贴**画出来的**框缘，不能浮在预留让出的空当里。盒宽算式与
    // DrawInsnBox 同源共用（InsnBoxContentC）；框外映射/值方块再让
    // 0.55 列走线 + 26px 方块宽（长名方块略越界，标记差几像素可感但不
    // 误导）。左缘沿用登记左缘（实参通道让位是渲染滚存，此处取未让位
    // 的画缘，偏差几像素）。
    auto *self = const_cast<DrawWidget *>(this);   // 规格查询是纯读
    int which = 0;
    auto &dmw = cir->GetDisplayMatrixWhich();
    for(int i = minGx; i <= maxGx && which == 0; i++)
        for(int j = minGy; j <= maxGy; j++)
            if(dmw[i][j] != 0) { which = dmw[i][j]; break; }
    if(which != 0 && self->InsnBoxCols(which, leaf) > 0) {
        QString type, instance;
        QList<QPair<QString, QString>> ins, outs;
        if(self->InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) {
            qreal rightC = minGx*POS_WIDTH + 1.0
                         + self->InsnBoxContentC(which, leaf) + 1.0;
            for(int k = 0; k < outs.size(); k++)
                if(!outs[k].second.isEmpty()) {
                    rightC += 0.55 + 26.0/FONT_WIDTH;   // 框外映射/值方块
                    break;
                }
            r.setRight(X_PADDING + rightC*FONT_WIDTH + FONT_WIDTH/2);
        }
    }
    return r;
}

// 落点吸附格：◇=目标格本身（新元件顶替它的位置、目标右移）、▢=目标右缘右侧
// 那一格、△▽=目标锚格的上/下邻格（并联腿的位置）
QRect DrawWidget::SpotCellRect() const
{
    if(m_spotTarget == nullptr || m_spotState == SELECTED_NONE) return QRect();
    const qreal cellW = POS_WIDTH*FONT_WIDTH, cellH = POS_HEIGHT*FONT_HEIGHT;
    qreal x = X_PADDING + m_spotAnchorGx*cellW;
    qreal y = Y_PADDING + m_spotAnchorGy*cellH;
    const QRectF r = LeafPixelRect(m_spotTarget);
    if(!r.isNull()) {
        switch(m_spotState) {
        case SELECTED_RIGHT: x = r.right(); break;
        case SELECTED_ABOVE: y = r.top() - cellH; break;
        case SELECTED_BELOW: y = r.bottom(); break;
        default: break;   // ◇：目标格本身
        }
    }
    return QRect(qRound(x), qRound(y), qRound(cellW), qRound(cellH));
}

//-----------------------------------------------------------------------------
// 视口边缘自动滚动（CODESYS 式）：拖放/拖动把指针停在滚动区边缘 40px 带内
// 就按深入程度持续滚屏，出带即停。事件坐标存 widget 像素（m_autoScrollPos）；
// 框选/拉线手势的锚点存的是内容坐标，滚动不会扰动它们。
//-----------------------------------------------------------------------------
void DrawWidget::EnsureAutoScroll(bool on)
{
    if(on) {
        if(m_autoScrollTimer == nullptr) {
            m_autoScrollTimer = new QTimer(this);
            m_autoScrollTimer->setInterval(25);
            connect(m_autoScrollTimer, &QTimer::timeout,
                    this, &DrawWidget::AutoscrollTick);
        }
        if(!m_autoScrollTimer->isActive()) m_autoScrollTimer->start();
    } else if(m_autoScrollTimer != nullptr) {
        m_autoScrollTimer->stop();
    }
}

void DrawWidget::AutoscrollTick()
{
    QScrollArea *sa = _control ? _control->GetScrollArea() : nullptr;
    if(sa == nullptr) return;
    const QRect vis = visibleRegion().boundingRect();
    if(vis.isEmpty()) return;
    const int band = 40, maxStep = 22;   // 带 40px；每 tick(25ms) 最多 22px
    int dx = 0, dy = 0;
    if(m_autoScrollPos.x() < vis.left() + band)
        dx = -qRound(maxStep * qMin<qreal>(1.0,
            qreal(vis.left() + band - m_autoScrollPos.x()) / band));
    else if(m_autoScrollPos.x() > vis.right() - band)
        dx = qRound(maxStep * qMin<qreal>(1.0,
            qreal(m_autoScrollPos.x() - (vis.right() - band)) / band));
    if(m_autoScrollPos.y() < vis.top() + band)
        dy = -qRound(maxStep * qMin<qreal>(1.0,
            qreal(vis.top() + band - m_autoScrollPos.y()) / band));
    else if(m_autoScrollPos.y() > vis.bottom() - band)
        dy = qRound(maxStep * qMin<qreal>(1.0,
            qreal(m_autoScrollPos.y() - (vis.bottom() - band)) / band));
    if(dx != 0)
        sa->horizontalScrollBar()->setValue(
            sa->horizontalScrollBar()->value() + dx);
    if(dy != 0)
        sa->verticalScrollBar()->setValue(
            sa->verticalScrollBar()->value() + dy);
}

void DrawWidget::mousePressEvent(QMouseEvent* event)
{
    if(event->button() == Qt::LeftButton && !_control->IsSimulate()) {
        const QPoint p = ToContent(event->pos());   // 缩放换算：事件是视口像素
        // 表头那一格不属于任何网络体：按在它上面不该起拉线
        m_wirePressPos = (RungHeaderAt(p, nullptr) >= 0) ? QPoint(-1, -1) : p;
        m_wireCurPx = p;
        ResetWireDrag();
        // 按住元件本体：控制点立刻出现（CODESYS 参考图"按住元件才会出现控制点"，
        // 不必等拖动阈值）。按在导线上（含穿过元件格的线！）也不置位——线/元件
        // 互斥；手势定型或松手时清除（mouseMoveEvent / mouseReleaseEvent）
        m_pressOnElem = false;
        if(m_wirePressPos.x() >= X_PADDING && !_control->IsMonitor()) {
            int gx = -1, gy = -1;
            PosToGrid(m_wirePressPos, &gx, &gy);
            Circuit *cir = _control->GetCircuit();
            if(cir != nullptr && gx >= 0 && gy >= 0
               && cir->ConnectableLeafAt(gx, gy) != nullptr
               && !WirePressHitAt(gx, gy, QPointF(m_wirePressPos))) {
                m_pressOnElem = true;
                UpdateHoverState(m_wirePressPos, true);   // 梯级/命中状态随之刷新
            }
        }
    }
}

void DrawWidget::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint evPos = ToContent(event->pos());   // 缩放换算：事件是视口像素
    if(!(event->buttons() & Qt::LeftButton)) {
        // 无按键移动＝悬浮：光标处的连接点菱形随之刷新（最近一枚变绿）；
        // 命中被省略号截断的文本就弹出完整内容
        UpdateHoverState(evPos, true);
        QString tip;
        if(TipAt(evPos, &tip))
            QToolTip::showText(event->globalPosition().toPoint(), tip, this);
        else
            QToolTip::hideText();
        return;
    }
    if(_control->IsSimulate()) return;

    // 按住拖动（框选/拉线/移动元件手势）：记录指针位置供边缘自动滚动
    m_autoScrollPos = event->pos();
    EnsureAutoScroll(true);

    if(m_rubberActive) {
        m_rubberCur = evPos;
        // 框选矩形属于"易变覆盖层"：内容没变，直接重绘窗口即可
        QWidget::repaint();
        return;
    }

    if(!m_wireDragging && !m_moveDrag) {
        if((evPos - m_wirePressPos).manhattanLength() < 12) return;
        // ---- 按下起点决定手势（CODESYS 式）：按在元件本体上＝移动/复制该元件；
        // 按在导线/连接点上＝拉线；其余（含 Shift）＝框选。判据用按下处的位置，
        // 拖动中模型不变，所以这时候再判与按下时等价。
        // 表头/网格外（按下的那一刻已记成 -1）不起手势，Shift 仍可起框选。
        if(m_wirePressPos.x() < 0 && !(event->modifiers() & Qt::ShiftModifier))
            return;
        int sgx = -1, sgy = -1;
        if(!(event->modifiers() & Qt::ShiftModifier)) {
            PosToGrid(m_wirePressPos, &sgx, &sgy);
            // 像素级互斥：按在画出来的走线上（触点/线圈符号本体除外）＝拉线，
            // 按在元件本体上＝移动/复制；两者同时命中时线优先——线是用户直接拖的
            // 东西，而元件格里的线此前根本点不中（本轮修复）。
            const bool pressOnWire = (sgx >= 0 && sgy >= 0)
                && WirePressHitAt(sgx, sgy, QPointF(m_wirePressPos));
            ElemLeaf *press = (sgx >= 0 && sgy >= 0)
                ? _control->GetCircuit()->ConnectableLeafAt(sgx, sgy) : nullptr;
            if(press != nullptr && !pressOnWire) {
                // 元件本体拖动：移动/复制（落点由插入点探测定位；Ctrl=复制）
                m_moveDrag = true;
                m_moveLeaf = press;   // 只借用：源元件仍在程序里
                m_moveWhich = _control->GetCircuit()->GetDisplayMatrixWhich()[sgx][sgy];
                m_moveSrcGx = sgx;
                m_moveSrcGy = sgy;
                ProbeSpot(m_wirePressPos, (event->modifiers() & Qt::ControlModifier) != 0);
            } else if(pressOnWire) {
                // 从导线/连接点起拖：拉线只能这么起手（元件那条入口已并入本体拖动）。
                // 起点＝被选中走线段的中点（"从线的中心点拉出"，CODESYS 观感；与按在
                // 段上哪个像素无关，不再从任意按点起手）。源梯级由按点定，控制点只
                // 显示/吸附这一梯级 → 网格之间互不影响、不跨梯级。
                QRectF span;
                m_wireAnchor = WireSpanAt(m_wirePressPos, &span)
                    ? span.center() : QPointF(m_wirePressPos);
                m_wireSrcRung = RungAtPoint(m_wirePressPos);
                PosToGrid(m_wireAnchor.toPoint(), &m_wireSrcGx, &m_wireSrcGy);
                if(m_wireSrcGx < 0 || m_wireSrcGy < 0) {
                    m_wireSrcGx = sgx;
                    m_wireSrcGy = sgy;
                }
                m_wireWireMode = true;
                m_wireSrcIsWire = true;
                m_wireSrc = nullptr;
                m_wireRungLeaf =
                    _control->GetCircuit()->NearestLeafInRow(m_wireSrcGx, m_wireSrcGy);
                if(m_wireRungLeaf) {
                    m_wireDragging = true;
                    // 起手拉线后撤掉线选中高亮（蓝带）：一次只留一条"当前操作"
                    // 的视觉——拉线预览自己是主角，底下的走线再亮蓝会和预览线
                    // 糊在一起（用户："拉线不应该和线平行，看不清"）。
                    ClearWireSelection();
                }
            }
        }
        // 手势定型：按住元件标志交回给具体手势（拖动中控制点由 m_moveDrag 管，
        // 拉线/框选不再需要"按住即出"的那种控制点）
        m_pressOnElem = false;
        if(!m_moveDrag && !m_wireDragging) {
            // 其余落点（Shift / 空白格 / 梯级间空隙）：框选。Shift 判定排在"网格外"
            // 守卫之前的理由与从前一致：按在表头上也该能起框选。
            m_rubberActive = true;
            m_rubberOrigin = m_wirePressPos;
            m_rubberCur = evPos;
            ClearWireSelection();
            QWidget::repaint();
            return;
        }
    }

    if(m_moveDrag) {
        // 元件拖动：探测插入点（◇插前/▢插后/△▽并到上/下支路），有效＝标记实心
        // 绿、无效＝光标处 ⛔；没命中元件才退回"落格"预览（虚线格 + 原件幽灵）
        m_wireCurPx = evPos;
        int gx, gy;
        PosToGrid(evPos, &gx, &gy);
        m_wireCurGx = gx;
        m_wireCurGy = gy;
        // 左侧栏（x < X_PADDING）：不是"落格"，而是"新建网络"落点（CODESYS 参考
        // 图）——在离光标最近的网络分界处画一对 ⇩⇧，松手就在那里插入新网络。
        // 网格区的 gx=0 与 PosToGrid 的截断结果重叠，判定必须显式用 x < X_PADDING
        if(evPos.x() >= 0 && evPos.x() < X_PADDING) {
            ClearSpot();
            m_dropCell = QRect();
            m_netDropActive = true;
            m_netBeforeRung = NetBoundaryForPoint(evPos);
            UpdateHoverState(evPos, true);
            QWidget::repaint();
            return;
        }
        m_netDropActive = false;
        m_netBeforeRung = -1;
        ProbeSpot(evPos, (event->modifiers() & Qt::ControlModifier) != 0);
        m_dropCell = (m_spotTarget == nullptr && gx >= 0 && gy >= 0)
            ? QRect(gx*POS_WIDTH*FONT_WIDTH + X_PADDING,
                    gy*POS_HEIGHT*FONT_HEIGHT + Y_PADDING,
                    POS_WIDTH*FONT_WIDTH, POS_HEIGHT*FONT_HEIGHT)
            : QRect();
        UpdateHoverState(evPos, true);   // 连接点菱形在元件拖动中照画（截图 4）
        // 移动预览属"易变覆盖层"：内容没变，直接重绘窗口即可
        QWidget::repaint();
        return;
    }

    m_wireCurPx = evPos;
    // 落点吸附：光标靠近源梯级的控制点就吸到那枚控制点（画实心绿）。控制点只从
    // 源梯级采集 → 不跨梯级；有效性与落地都以吸附后的落点为准，视觉/落地一致。
    QPointF cp;
    m_wireDstSnap = (m_wireSrcRung >= 0) &&
        SnapToConnectionPoint(m_wireSrcRung, QPointF(evPos), kWireSnapDist, &cp);
    m_wireDstPt = m_wireDstSnap ? cp : QPointF(evPos);
    // 拉线拖动中不再画控制点（吸附仍生效，只是不点亮菱形）：控制点属于"按住/
    // 拖动元件"的手势反馈，拉线有自己的折线预览，两者互斥免得抢画面。
    int gx, gy;
    PosToGrid(m_wireDstPt.toPoint(), &gx, &gy);
    m_wireCurGx = gx;
    m_wireCurGy = gy;
    ElemLeaf *probeSrc = m_wireWireMode ? m_wireRungLeaf : m_wireSrc;
    ElemLeaf *dst = _control->GetCircuit()->ConnectableLeafAt(gx, gy);
    if(dst) {
        // 预览判据与落地同口径：线起手用宽口径（同排/复接点落点＝在该元件旁
        // 拉出并联触点支路），元件起手仍是窄口径（同排拒绝）
        m_wireValid = _control->GetCircuit()->WireConnectProbe(probeSrc, dst,
                            FALSEQ, FALSEQ,
                            m_wireWireMode ? TRUEQ : FALSEQ) == Circuit::WIRE_OK;
    } else {
        // 空白格：同列有锚点（或整列空白）且同梯级即可拖出新支路
        ElemLeaf *anchor = nullptr;
        BOOL above = FALSEQ;
        m_wireValid = _control->GetCircuit()->WireAnchorForCell(
            probeSrc, gx, gy, &anchor, &above) == Circuit::WIRE_OK;
        }
        // 拉线预览属于"易变覆盖层"：内容没变，直接重绘窗口即可（缓冲仍然有效），
        // 拖动时不必按程序规模重画内容
        QWidget::repaint();
        }

//-----------------------------------------------------------------------------
// 拖动引导折线（CODESYS 式）：竖直出发 → 横段中转 → 竖直抵达（V-H-V）。
// 起点/终点都落在走线上，若先横后竖（H-V-H），起手那一段会与源走线**同线
// 重叠**——拖着看着就是"预览线和原线平行/重合，分不出哪条是新拉的"。V-H-V
// 从线上垂直离开、横段走在两条走线之间的空白带里，拐向一眼可辨。
// 同排拖动（sy≈ty，横段无处可去）时把横段下折半格，画成 U 形绕开。
// 线体两层：浅色宽衬 + 深色芯线，与既有走线交叉/贴近时也有对比描边。
//-----------------------------------------------------------------------------
static void DrawOrthoLeader(PainterPtr Hcr, qreal sx, qreal sy, qreal tx, qreal ty)
{
    const qreal midY = (qAbs(sy - ty) < 1.0)
        ? sy + (POS_HEIGHT*FONT_HEIGHT)/2.0      // 同排：下折半格再回来
        : (sy + ty)*0.5;
    const QLineF seg1(QPointF(sx, sy), QPointF(sx, midY));
    const QLineF seg2(QPointF(sx, midY), QPointF(tx, midY));
    const QLineF seg3(QPointF(tx, midY), QPointF(tx, ty));
    Hcr->save();
    Hcr->setBrush(Qt::NoBrush);
    QPen casing(QColor(246, 246, 250, 230), 4.5);
    casing.setCapStyle(Qt::RoundCap);
    Hcr->setPen(casing);
    Hcr->drawLine(seg1);
    Hcr->drawLine(seg2);
    Hcr->drawLine(seg3);
    QPen core(QColor(90, 90, 110), 1.5);
    core.setCapStyle(Qt::RoundCap);
    Hcr->setPen(core);
    Hcr->drawLine(seg1);
    Hcr->drawLine(seg2);
    Hcr->drawLine(seg3);
    Hcr->restore();
}

// 无效落点标记（CODESYS 的 ⛔）：光标处红圈 + 斜杠。拉线/元件拖动/工具箱拖放
// 三处共用同一个画法。
static void DrawNoDropMark(PainterPtr Hcr, const QPointF &c)
{
    const qreal R = 8.0;
    Hcr->setBrush(Qt::NoBrush);
    Hcr->setPen(QPen(QColor(214, 45, 45), 2.0));
    Hcr->drawEllipse(c, R, R);
    const qreal d = R*0.72;
    Hcr->drawLine(QPointF(c.x() - d, c.y() - d), QPointF(c.x() + d, c.y() + d));
}

void DrawWidget::DrawWirePreview(PainterPtr Hcr)
{
    if(!m_wireDragging) return;
    if(!m_wireWireMode && !m_wireSrc) return;
    // CODESYS 的拉线预览：深灰实线折线。起点＝被选中走线段的中点（起手小方块
    // 就画在这里，不随按点在段上的位置漂移）；终点在源梯级控制点附近时吸附到
    // 那枚控制点。落点无效由光标处的 ⛔ 表达（不再按有效/无效分绿红）。
    const QPointF s = m_wireAnchor;
    const QPointF t = m_wireDstSnap ? m_wireDstPt : QPointF(m_wireCurPx);
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    DrawOrthoLeader(Hcr, s.x(), s.y(), t.x(), t.y());
    Hcr->setPen(Qt::NoPen);
    Hcr->setBrush(QColor(90, 90, 110));
    Hcr->drawRect(QRectF(s.x() - 3.0, s.y() - 3.0, 6.0, 6.0));
    if(!m_wireValid)
        DrawNoDropMark(Hcr, t);
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 橡皮筋框选：矩形（内容坐标，已规范化）与虚线预览。预览属于易变覆盖层，
// 不进离屏缓冲，与拉线预览同层绘制。
//-----------------------------------------------------------------------------
QRect DrawWidget::RubberBandRect() const
{
    return QRect(m_rubberOrigin, m_rubberCur).normalized();
}

void DrawWidget::DrawRubberBand(PainterPtr Hcr)
{
    if(!m_rubberActive) return;
    const QRect r = RubberBandRect();
    if(r.isEmpty()) return;
    QColor col(HighlightColours.selected);
    QColor fill = col;
    fill.setAlpha(40);
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    Hcr->setPen(QPen(col, 1, Qt::DashLine));
    Hcr->setBrush(fill);
    Hcr->drawRect(r);
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 框选落地：扫描显示矩阵，取与矩形相交的登记格所属叶元素（去重，按左→右、
// 上→下顺序），交给 Circuit 成为"主选中 + 多选集"。空白占位格不参与。
// 仿真态与**监视态**都不落地：CODESYS 的在线监视是只读的，而框选产出的多选集
// 会被后续 Del/拖动复用 —— 监视态下若放行，框选就能把元件变成"可被删除的目标"。
// 判据要与同文件其余入口（drop/dragMove/键控等）一致，成对判 IsSimulate+IsMonitor。
//-----------------------------------------------------------------------------
void DrawWidget::CommitRubberBand()
{
    m_rubberActive = false;

    const QRect band = RubberBandRect();
    Circuit *circ = _control->GetCircuit();
    std::vector<Circuit::BoxSelItem> hits;
    if(!band.isEmpty() && !_control->IsSimulate() && !_control->IsMonitor()) {
        auto &matrix = circ->GetDisplayMatrix();
        auto &matrixWhich = circ->GetDisplayMatrixWhich();
        ElemLeaf *filler = circ->GetDisplayMatrixFiller();
        for(int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; gx++) {
            for(int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; gy++) {
                ElemLeaf *leaf = matrix[gx][gy];
                if(!leaf || leaf == filler) continue;
                const int which = matrixWhich[gx][gy];
                if(which == ELEM_PLACEHOLDER) continue;  // 空白格不参与框选
                const QRect cell(X_PADDING + gx*POS_WIDTH*FONT_WIDTH,
                                 Y_PADDING + gy*POS_HEIGHT*FONT_HEIGHT,
                                 POS_WIDTH*FONT_WIDTH, POS_HEIGHT*FONT_HEIGHT);
                if(!band.intersects(cell)) continue;
                bool dup = false;
                for(const auto &h : hits)
                    if(h.leaf == leaf) { dup = true; break; }
                if(dup) continue;
                hits.push_back({leaf, which, gx, gy});
            }
        }
    }
    circ->SetBoxSelection(hits);
    repaint();
}

//-----------------------------------------------------------------------------
// 登记一条画出来的水平走线（DrawLine/DrawLineF 的横线分支调用）
//-----------------------------------------------------------------------------
void DrawWidget::NoteWireSpan(qreal yPx, qreal x0, qreal x1)
{
    if(m_ghostDraw) return;   // 幽灵的走线不许进命中表（只在整幅重建时清空）
    if(x1 - x0 < 1.0) return;
    m_wireSpans.push_back({yPx, qMin(x0, x1), qMax(x0, x1), m_spanOwner, nullptr, -1});
}

// 指令盒位输入的引脚引线：同一张走线命中表（点选/高亮走同一条通路），但记下
// 归属盒与引脚行 —— "选中引线 → 插入触点"据此把该 BOOL 形参变成喂养支路。
// owner 留空：Del 落在引线上不该删元件，也不该被当成"可删的支路导线"。
void DrawWidget::NotePinWire(qreal yPx, qreal x0, qreal x1, ElemLeaf *box, int row)
{
    if(m_ghostDraw || box == nullptr || row < 0) return;
    if(qAbs(x1 - x0) < 1.0) return;
    m_wireSpans.push_back({yPx, qMin(x0, x1), qMax(x0, x1), nullptr, box, row});
}

BOOL DrawWidget::PinWireAt(const QPointF &p, ElemLeaf **box, int *row) const
{
    const qreal tol = FONT_HEIGHT/2.0;
    for(const auto &s : m_wireSpans) {
        if(s.pinRow < 0) continue;
        if(qAbs(s.y - p.y()) > tol) continue;
        if(p.x() < s.x0 - 1.0 || p.x() > s.x1 + 1.0) continue;
        if(box != nullptr) *box = s.pinBox;
        if(row != nullptr) *row = s.pinRow;
        return TRUEQ;
    }
    return FALSEQ;
}

// 点功能块的实参方块（X1/X2 那个小方块）= 点它那根引脚引线：CODESYS 里就是
// "选中引脚上的线，再加触点"。取引线中点做取样点，交给同一套走线高亮。
void DrawWidget::SelectPinWireByBox(ElemLeaf *box, int row)
{
    if(box == nullptr || row < 0) return;
    for(const auto &s : m_wireSpans) {
        if(s.pinRow != row || s.pinBox != box) continue;
        m_wireSelPos = QPointF((s.x0 + s.x1)/2.0, s.y);
        m_wireSelActive = true;
        m_pinSelBox = box;
        m_pinSelRow = row;
        // 插入锚点（光标）跟到引脚引线上：点实参方块/引线＝"在这个 BOOL
        // 形参处做插入"，光标三角不能还停在旧位置
        CursorFollowSample(m_wireSelPos);
        return;
    }
}

BOOL DrawWidget::PinArgBoxAt(const QPointF &p, ElemLeaf **box, int *row) const
{
    for(auto it = m_pinArgBoxes.rbegin(); it != m_pinArgBoxes.rend(); ++it) {
        if(!it->rect.contains(p)) continue;
        if(box != nullptr) *box = it->box;
        if(row != nullptr) *row = it->row;
        return TRUEQ;
    }
    return FALSEQ;
}

// 竖直走线（并联复接/喂养线的竖段）：同一套登记，只是轴互换
void DrawWidget::NoteWireSpanV(qreal xPx, qreal y0, qreal y1)
{
    if(m_ghostDraw) return;
    if(qAbs(y1 - y0) < 1.0) return;
    m_wireSpansV.push_back({xPx, qMin(y0, y1), qMax(y0, y1), m_spanOwner});
}

//-----------------------------------------------------------------------------
// 走线段命中测试：先找离 p 最近的那条能量线（半字符容差内），再把与该点相接
// 的线段沿轴向合并成整段（相接判定留 2px 余量，元件符号处 20+px 的空档自然
// 断开）。横线上没接上再看竖线（并联复接的竖段）；返回合并后的像素矩形。
//-----------------------------------------------------------------------------
BOOL DrawWidget::WireSpanAt(const QPointF &p, QRectF *out, bool *outVertical) const
{
    if(outVertical != nullptr) *outVertical = false;
    const qreal tol = FONT_HEIGHT/2.0;
    qreal lineY = 0;
    BOOL have = FALSEQ;
    for(const auto &s : m_wireSpans) {
        if(qAbs(s.y - p.y()) > tol) continue;
        if(!have || qAbs(s.y - p.y()) < qAbs(lineY - p.y())) {
            lineY = s.y;
            have = TRUEQ;
        }
    }
    if(have) {
        qreal x0 = p.x(), x1 = p.x();
        BOOL hit = FALSEQ;
        for(int pass = 0; pass < 8; pass++) {
            BOOL grew = FALSEQ;
            for(const auto &s : m_wireSpans) {
                if(qAbs(s.y - lineY) > 0.6) continue;
                if(s.x1 < x0 - 2 || s.x0 > x1 + 2) continue;
                if(s.x0 < x0) { x0 = s.x0; grew = TRUEQ; }
                if(s.x1 > x1) { x1 = s.x1; grew = TRUEQ; }
                hit = TRUEQ;
            }
            if(!grew) break;
        }
        if(hit) {
            // T 接点把连通线切成若干"可选段"：线段选择只覆盖光标所在的那一段
            // —— CODESYS 点哪段选哪段（用户："CodeSys 是两个选线，我们是一个"）。
            // 段界＝竖线穿过本行的位置；竖段本身不参与合并，所以这里是纯几何判断。
            std::vector<qreal> cuts;
            for(const auto &v : m_wireSpansV)
                if(v.x > x0 + 1.0 && v.x < x1 - 1.0 &&
                   v.y0 - 1.0 <= lineY && lineY <= v.y1 + 1.0)
                    cuts.push_back(v.x);
            if(!cuts.empty()) {
                std::sort(cuts.begin(), cuts.end());
                qreal a = x0, b = x1;
                for(const qreal c : cuts) {
                    if(c <= p.x()) a = qMax(a, c);
                    else { b = qMin(b, c); break; }
                }
                x0 = qMin(a, p.x());
                x1 = qMax(b, p.x());
            }
            if(out) *out = QRectF(x0, lineY - FONT_HEIGHT/2.0, x1 - x0, FONT_HEIGHT);
            return TRUEQ;
        }
    }

    qreal lineX = 0;
    have = FALSEQ;
    for(const auto &s : m_wireSpansV) {
        if(qAbs(s.x - p.x()) > tol) continue;
        if(!have || qAbs(s.x - p.x()) < qAbs(lineX - p.x())) {
            lineX = s.x;
            have = TRUEQ;
        }
    }
    if(!have) return FALSEQ;
    qreal y0 = p.y(), y1 = p.y();
    BOOL hit = FALSEQ;
    for(int pass = 0; pass < 8; pass++) {
        BOOL grew = FALSEQ;
        for(const auto &s : m_wireSpansV) {
            if(qAbs(s.x - lineX) > 0.6) continue;
            if(s.y1 < y0 - 2 || s.y0 > y1 + 2) continue;
            if(s.y0 < y0) { y0 = s.y0; grew = TRUEQ; }
            if(s.y1 > y1) { y1 = s.y1; grew = TRUEQ; }
            hit = TRUEQ;
        }
        if(!grew) break;
    }
    if(!hit) return FALSEQ;
    // 竖段不分段：并联复接的竖线本身就是一段，没有"被横线穿过"的 T 接点可切。
    // （用户报的"要分两段"说的是横线在并联竖线交汇处那一刀，见上面横线分支。）
    if(out) *out = QRectF(lineX - FONT_HEIGHT/2.0, y0, FONT_HEIGHT, y1 - y0);
    if(outVertical != nullptr) *outVertical = true;
    return TRUEQ;
}

// 点击处那段（未合并前的单条登记段）的归属叶：导线删除按它定位支路
ElemLeaf *DrawWidget::WireSpanOwnerAt(const QPointF &p) const
{
    const qreal tol = FONT_HEIGHT/2.0;
    qreal lineY = 0;
    BOOL have = FALSEQ;
    for(const auto &s : m_wireSpans) {
        if(qAbs(s.y - p.y()) > tol) continue;
        if(!have || qAbs(s.y - p.y()) < qAbs(lineY - p.y())) {
            lineY = s.y;
            have = TRUEQ;
        }
    }
    if(!have) return nullptr;
    for(const auto &s : m_wireSpans) {
        if(qAbs(s.y - lineY) > 0.6) continue;
        if(s.x0 - 2 <= p.x() && p.x() <= s.x1 + 2)
            return s.owner;
    }
    return nullptr;
}

void DrawWidget::SelectWireAt(const QPointF &p)
{
    QRectF r;
    if(WireSpanAt(p, &r)) {
        m_wireSelPos = p;
        m_wireSelActive = true;
        // 这条线是"指令盒位输入的引脚引线"吗？是就记住归属盒/引脚行，供
        // "插入触点"把该 BOOL 形参变成喂养支路（见 event() 的 Ctrl+K 拦截）
        ClearPinSelection();
        PinWireAt(p, &m_pinSelBox, &m_pinSelRow);
        // 插入锚点（光标）跟到选中线上：选线＝"我要在这段线上做插入"，
        // 光标三角还停在旧位置会误导（用户："选择线的时候，插入点还是
        // 原来的位置，这个是不对的"）
        CursorFollowSample(p);
    } else {
        m_wireSelActive = false;
        ClearPinSelection();
    }
}

// 把光标（＝插入锚点，元件选中态）挪到取样点所在格附近。走 MoveCursorNear：
// 取样点落在线上/线中段的走线填充格时，它按显示矩阵就近锚到最近的元件
//（左线头给 RIGHT、右线头给 LEFT）—— 光标三角于是画在选中段的端头元件上，
// 后续"插入触点"等按光标定位的操作就作用在这段线上。选线期间元件高亮照旧
// 让位（DrawLeaf/DrawElement/DrawInsnBox 的 HasWireSelection 门控），数据挪
// 过去只影响 DrawInsertCursor 的三角位置；线选中随后被内容作废解除时，光标
// 停在最后选中的线上＝"插入点跟随最后一次交互位置"，不做旧位置恢复。
void DrawWidget::CursorFollowSample(const QPointF &p)
{
    if(_control == nullptr) return;
    int gx = -1, gy = -1;
    PosToGrid(p.toPoint(), &gx, &gy);
    if(gx >= 0 && gy >= 0)
        _control->MoveCursorNear(gx, gy);
}

//-----------------------------------------------------------------------------
// 走线选中：CODESYS 式按"段"着色（半透明填充 + 描边），整条连通线一段一段
// 画，段界（元件引脚、T 接点）各自收边。每次绘制按取样点重算线段，结构变化
// 导致该点不再落在走线上时自动取消高亮。
//-----------------------------------------------------------------------------
void DrawWidget::DrawSelectedWire(PainterPtr Hcr)
{
    if(!m_wireSelActive || _control->IsSimulate()) return;
    QRectF r;
    bool vert = false;
    if(!WireSpanAt(m_wireSelPos, &r, &vert)) {
        m_wireSelActive = false;
        return;
    }

    // 贴线细带（CODESYS 把选中的网络线加粗着色）：只包住线本身，不再整行铺满
    // 一个 FONT_HEIGHT —— 否则会盖住线所在格里的元件符号，看着像"元件也被选了"。
    // 竖段换轴向：带宽落在 x 上，长度沿 y。
    //
    // CODESYS 参考图里选中的是一条连通线、但按"段"分别着色（用户："CodeSys
    // 选择线是6段"）：每段一条带、段与段在交界处各自收边露出接缝。所以这里
    // 按登记走线段分段——元件引脚处自然断开（各段端点不同），T 型接点处再
    // 补一刀（竖线穿过的地方断开），而不是把并出来的一整段画成一条连通带
    //（用户："我们的是连在一起的"）。
    const qreal h = 10.0;
    std::vector<qreal> cuts;
    const qreal lo = vert ? r.top() : r.left();
    const qreal hi = vert ? r.bottom() : r.right();
    if(vert) {
        const qreal lineX = r.center().x();
        for(const auto &s : m_wireSpans)
            if(s.y > lo + 1.0 && s.y < hi - 1.0 &&
               s.x0 - 1.0 <= lineX && lineX <= s.x1 + 1.0)
                cuts.push_back(s.y);
    } else {
        const qreal lineY = r.center().y();
        for(const auto &s : m_wireSpansV)
            if(s.x > lo + 1.0 && s.x < hi - 1.0 &&
               s.y0 - 1.0 <= lineY && lineY <= s.y1 + 1.0)
                cuts.push_back(s.x);
    }
    std::sort(cuts.begin(), cuts.end());
    auto bands = [&](qreal a, qreal b) {
        if(b - a < 1.0) return;
        if(vert)
            DrawSelectedBand(Hcr, QRectF(r.center().x() - h/2.0, a, h, b - a));
        else
            DrawSelectedBand(Hcr, QRectF(a, r.center().y() - h/2.0, b - a, h));
    };
    if(vert) {
        for(const auto &s : m_wireSpansV) {
            if(qAbs(s.x - r.center().x()) > 0.6) continue;
            const qreal a = qMax(s.y0, r.top());
            const qreal b = qMin(s.y1, r.bottom());
            qreal cur = a;
            for(const qreal c : cuts) {
                if(c <= cur + 1.0) continue;
                if(c >= b - 1.0) break;
                bands(cur, c);
                cur = c;
            }
            bands(cur, b);
        }
    } else {
        for(const auto &s : m_wireSpans) {
            if(qAbs(s.y - r.center().y()) > 0.6) continue;
            const qreal a = qMax(s.x0, r.left());
            const qreal b = qMin(s.x1, r.right());
            qreal cur = a;
            for(const qreal c : cuts) {
                if(c <= cur + 1.0) continue;
                if(c >= b - 1.0) break;
                bands(cur, c);
                cur = c;
            }
            bands(cur, b);
        }
    }
}

//-----------------------------------------------------------------------------
// 登记一处被省略号截断的文本：hover 到该矩形时弹出完整内容
//-----------------------------------------------------------------------------
void DrawWidget::NoteTip(const QRectF &r, const QString &full)
{
    if(full.isEmpty() || r.isEmpty()) return;
    m_toolTips.push_back(std::make_pair(r, full));
}

BOOL DrawWidget::TipAt(const QPoint &p, QString *out) const
{
    for(const auto &kv : m_toolTips) {
        if(kv.first.contains(QPointF(p))) {
            if(out) *out = kv.second;
            return TRUEQ;
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// 命中框外实参方块（PT/PV、输出值/变量方块），返回它所属的叶元素。
// 登记表按绘制顺序，后画的压在先画的上面，从后往前找。
//-----------------------------------------------------------------------------
ElemLeaf *DrawWidget::ArgBoxAt(const QPointF &p) const
{
    for(auto it = m_argBoxes.rbegin(); it != m_argBoxes.rend(); ++it)
        if(it->first.contains(p)) return it->second;
    return nullptr;
}

//-----------------------------------------------------------------------------
// 选中态统一口径：走线选中（DrawSelectedWire）和元件选中（触点/线圈/指令方块）
// 都是同一层 selected 色 1px 描边 + 同色 alpha 55 半透明底。
// 单独成函数就是为了两处不会各自漂移。
//-----------------------------------------------------------------------------
void DrawWidget::DrawSelectedBand(QPainter *Hcr, const QRectF &r)
{
    if(r.isEmpty()) return;
    if(m_cullActive && !m_cullRect.intersects(r.toAlignedRect()))
        return;   // 视口裁剪：选中底在区外不落笔（覆盖层阶段 m_cullActive 已关）
    QColor col(HighlightColours.selected);
    QColor fill = col;
    fill.setAlpha(55);
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    Hcr->setPen(QPen(col, 1));
    Hcr->setBrush(fill);
    Hcr->drawRect(r);
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// Draw the live value chips collected during element drawing (simulation or
// online-monitor). Drawn last so chips sit above successor wires.
//-----------------------------------------------------------------------------
void DrawWidget::DrawValueChips(PainterPtr Hcr)
{
    if(m_valueChips.empty()) return;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
    Simulate* simo = _control->GetSimulate();
    for(const auto& chip : m_valueChips) {
        if(m_cullActive && !m_cullRect.intersects(chip.rect.toAlignedRect()))
            continue;   // 视口裁剪：区外芯片不落笔
        Hcr->setPen(Qt::NoPen);
        Hcr->setBrush(QColor(HighlightColours.chipBg));
        Hcr->drawRoundedRect(chip.rect, 3, 3);
        // 芯片文字用实线笔直接设色（SetTextColorQ 会沿用 NoPen 样式导致不绘制）
        Hcr->setPen(QPen(QColor(HighlightColours.chipText)));
        Hcr->drawText(chip.rect, Qt::AlignCenter, chip.text);
        // 强制值带 F 徽标，准备值带 <值> 蓝徽（CODESYS 口径）：贴在芯片右缘外侧，
        // 两者可并存（已强制的变量再切一次准备值，两边都要看得见）。
        // 名字为空（芯片无归属变量）时不画，别给"字面量 TRUE"也挂个标记。
        if(simo != nullptr && !chip.name.isEmpty()) {
            qreal bx = chip.rect.right() + 2;
            if(simo->IsForcedName(chip.name)) {
                DrawForceBadge(Hcr, bx, chip.rect.top() + 2, QStringLiteral("F"));
                bx += 15;   // F 徽标 13px + 2px 间距
            }
            const QString prep = simo->PreparedText(chip.name);
            if(!prep.isEmpty())
                DrawPreparedBadge(Hcr, bx, chip.rect.top() + 2, prep);
        }
    }
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 强制/准备值标记：CODESYS 式的红色小方块 + 反白字（F = 强制，p = 准备值）。
// 自带 save/restore —— 调用点在芯片绘制循环里，不能污染那里的画笔/画刷/字体。
//-----------------------------------------------------------------------------
void DrawWidget::DrawForceBadge(PainterPtr Hcr, qreal x, qreal y, const QString &text)
{
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    const QRectF r(x, y, 13, 14);
    Hcr->setPen(Qt::NoPen);
    Hcr->setBrush(QColor(0xD1, 0x34, 0x38));   // CODESYS 的强制红
    Hcr->drawRect(r);
    UiPort::SelectObjectQ(Hcr, FixedWidthFontBold);
    Hcr->setPen(QPen(QColor(0xFF, 0xFF, 0xFF)));
    QFontMetrics fm(Hcr->font());
    Hcr->drawText(r, Qt::AlignCenter,
                  fm.elidedText(text, Qt::ElideRight, static_cast<int>(r.width()) - 2));
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 准备值徽标（CODESYS 式）：蓝底反白 <值>（如 <TRUE>），宽度随文本。与红色 F
// 徽标同族：自带 save/restore，返回绘宽供调用点并排续排。
//-----------------------------------------------------------------------------
qreal DrawWidget::DrawPreparedBadge(PainterPtr Hcr, qreal x, qreal y, const QString &text)
{
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    UiPort::SelectObjectQ(Hcr, FixedWidthFontBold);
    QFontMetrics fm(Hcr->font());
    const QString t = QStringLiteral("<%1>").arg(text);
    const qreal w = fm.horizontalAdvance(t) + 8;
    const QRectF r(x, y, w, 14);
    Hcr->setPen(Qt::NoPen);
    Hcr->setBrush(QColor(0x2B, 0x5F, 0xC4));   // CODESYS 的准备值蓝
    Hcr->drawRect(r);
    Hcr->setPen(QPen(QColor(0xFF, 0xFF, 0xFF)));
    Hcr->drawText(r, Qt::AlignCenter,
                  fm.elidedText(t, Qt::ElideRight, static_cast<int>(r.width()) - 2));
    Hcr->restore();
    return w;
}

//-----------------------------------------------------------------------------
// 在线监视态的"双击落点 -> 变量名"反查。倒序查（后登记的在上层：指令盒的值
// 芯片盖在触点格之上，点芯片该命中芯片的那些名字）。
//-----------------------------------------------------------------------------
QString DrawWidget::MonitorNameAt(const QPointF &p) const
{
    for(auto it = m_monitorValues.rbegin(); it != m_monitorValues.rend(); ++it)
        if(it->first.contains(p) && !it->second.isEmpty())
            return it->second;
    return QString();
}

// 触点/线圈的监视登记：整格矩形 -> 操作数名。名字带 \x01.. 这类格式控制字节，
// 按 FormattedStrlen 的口径剥掉再看是否为空（纯格式字符不登记）。
void DrawWidget::NoteMonitorValue(int cx, int cy, const char *name)
{
    if(name == nullptr || name[0] == '\0') return;
    if(!_control->IsMonitor()) return;
    QString n = QString::fromUtf8(name);
    if(n.trimmed().isEmpty()) return;
    // 名字可能带格式前缀（如 "[\x01...]"）：双击下发时用剥掉控制字节的裸名
    n.remove(QChar(0x01)).remove(QChar(0x02)).remove(QChar(0x03));
    const QRectF cell(cx*FONT_WIDTH + X_PADDING, cy*FONT_HEIGHT + Y_PADDING,
                      POS_WIDTH*FONT_WIDTH, POS_HEIGHT*FONT_HEIGHT);
    m_monitorValues.push_back(std::make_pair(cell, n));
}

// 名字右侧的强制/准备值标记。名字由 CenterWithSpaces 居中绘制，这里按同一套
// 字符→像素映射（DrawChars：x = col*FONT_WIDTH + X_PADDING，名字行高 -6px）
// 算出名字右端，标记贴在它右侧。
void DrawWidget::DrawMonitorMark(PainterPtr Hcr, int cx, int cy, const char *name)
{
    if(!_control->IsMonitor() || name == nullptr || name[0] == '\0') return;
    Simulate* simo = _control->GetSimulate();
    if(simo == nullptr) return;
    QString n = QString::fromUtf8(name);
    n.remove(QChar(0x01)).remove(QChar(0x02)).remove(QChar(0x03));
    const bool forced = simo->IsForcedName(n);
    const QString prep = simo->PreparedText(n);
    if(!forced && prep.isEmpty()) return;

    // 名字的字符格数：剥掉控制字节后的长度（FormattedStrlen 的口径；名字基本是
    // ASCII 标识符，这里用 QString 长度即可，不必再引那个文件作用域函数）。
    const int len = n.length();
    const int extra = POS_WIDTH - len;
    qreal nameX = (cx + extra/2.0)*FONT_WIDTH + X_PADDING;
    qreal nameY = (cy + POS_HEIGHT/2 - 1)*FONT_HEIGHT + Y_PADDING - 6;
    // 右侧标记：F 徽标与 <值> 蓝徽可并存 —— 已强制的变量再切一次准备值，
    // 两边都要看得见（与值芯片那侧同一口径）
    qreal mx = nameX + len*FONT_WIDTH + 2;
    if(forced) {
        DrawForceBadge(Hcr, mx, nameY + 2, QStringLiteral("F"));
        mx += 15;   // F 徽标 13px + 2px 间距
    }
    if(!prep.isEmpty()) DrawPreparedBadge(Hcr, mx, nameY + 2, prep);
}

void DrawWidget:: mouseReleaseEvent(QMouseEvent* event)
{
    EnsureAutoScroll(false);   // 拖动手势结束（框选/拉线/移动元件共用此出口）
    m_pressOnElem = false;     // 松手：按住即出的控制点收工
    if(m_rubberActive) {
        m_rubberCur = ToContent(event->pos());
        CommitRubberBand();
        return;
    }
    QPoint wy = ToContent(event->pos());
    if((wy.x() <= 0) || (wy.y() <= 0)) {
        m_moveDrag = false;
        m_moveLeaf = nullptr;
        m_dropCell = QRect();
        ResetWireDrag();
        return;
    }
    if(m_moveDrag) {
        // 移动/复制落地（CODESYS 式插入点）：命中目标元件时按方位落地（◇插它前/
        // ▢插它后/△▽并成上/下支路），未命中就按光标所在格锚定搬家；预览无效
        // （光标处 ⛔）不落地，元件留在原处；落回原处＝取消。Ctrl 按住＝复制。
        // 落在左侧栏＝"新建网络"落点（DropElementAsNewRung）：在最近分界处插一个
        // 新网络并把元件放进去。两条落地路径都以 Circuit 的选中项为源（本体拖动
        // 期间模型里并没有选中它），先按按下处的格把源选中再交给 MainControl。
        Circuit *cir = _control->GetCircuit();
        const bool copy = (event->modifiers() & Qt::ControlModifier) ? TRUEQ : FALSEQ;
        ElemLeaf *target = m_spotTarget;
        const int spot = m_spotState;
        const int gx = m_wireCurGx, gy = m_wireCurGy;
        const bool netDrop = m_netDropActive && m_netBeforeRung >= 0;
        const int netBefore = m_netBeforeRung;
        const bool movedAway = netDrop || (gx != m_moveSrcGx) || (gy != m_moveSrcGy);
        m_moveDrag = false;
        m_netDropActive = false;
        m_netBeforeRung = -1;
        m_dropCell = QRect();
        if(cir != nullptr && m_moveLeaf != nullptr && movedAway &&
           !_control->IsSimulate() && !_control->IsMonitor())
        {
            if(netDrop) {
                if(NetDropAllowed()) {
                    cir->SelectElement(m_moveSrcGx, m_moveSrcGy, SELECTED_LEFT);
                    if(cir->GetSelected() == m_moveLeaf)
                        _control->DropElementAsNewRung(netBefore, copy);
                }
            } else if(target != nullptr ? m_spotValid : (gx >= 0 && gy >= 0)) {
                cir->SelectElement(m_moveSrcGx, m_moveSrcGy, SELECTED_LEFT);
                if(cir->GetSelected() == m_moveLeaf)
                    _control->DropElementAtSpot(gx, gy, target, spot, copy);
            }
        }
        m_moveLeaf = nullptr;
        ClearSpot();
        UpdateHoverState(wy, true);
        repaint();
        return;
    }
    if(m_wireDragging) {
        // 落点以"吸附后的点"为准（与预览一致）；松手前若最后一格没触发 move，
        // 就地重算一次吸附，避免视觉与落地不一致。
        QPointF cp;
        const bool snap = (m_wireSrcRung >= 0) &&
            SnapToConnectionPoint(m_wireSrcRung, QPointF(wy), kWireSnapDist, &cp);
        const QPointF dstPt = snap ? cp : QPointF(wy);
        int gx, gy;
        PosToGrid(dstPt.toPoint(), &gx, &gy);
        if(gx >= 0 && gy >= 0) {
            // 落点判据：格里有元件（含线端像素与符号/走线重合的元件格）＝按元件
            // 落点连——在它旁边拉出新触点支路；只有"空网格里的纯走线"才算线→线
            // 的短接连线。此前只看 WireSpanAt：松手在元件格里的线头上会被判成
            // 线→线，拉出来的是一条纯短接线，而不是该有的 Contact。
            const bool dstHasLeaf =
                _control->GetCircuit()->ConnectableLeafAt(gx, gy) != nullptr;
            bool dstIsWire = !dstHasLeaf && WireSpanAt(dstPt, nullptr);
            _control->WireConnect(m_wireSrcGx, m_wireSrcGy, gx, gy,
                                  m_wireSrcIsWire, dstIsWire);
        }
        ResetWireDrag();
        ClearWireSelection();
        repaint();
        return;
    }
    //No need to identify if mouse is outside the scope since
    //the function is not called
    switch(event->button()){
    case Qt::LeftButton:
        if(!_control->IsSimulate() && !_control->IsMonitor() &&
           RungHeaderAt(wy, nullptr) < 0) {
            // CODESYS 式点选：一次单击只选中**一个**目标，不再"线和元件一起蓝"。
            // 判据与 mouseMoveEvent 的手势判据同源（像素级）：点在画出来的走线上
            // ＝选线（含穿过元件格的线），点在线圈/触点符号本体上＝选元件（线端
            // 与符号像素重合，按符号排除，见 OnLeafGlyphAt）。
            // 选线会把插入锚点（光标）跟到选中线上（见 CursorFollowSample）；
            // 元件选中高亮选线期间照旧让位（DrawLeaf / DrawElement / DrawInsnBox /
            // 支路色带处的 HasWireSelection 门控）；线选中本身则被任何一次内容
            // 作废自动解除（见 MarkContentDirty），于是键盘走格、菜单插入、撤销
            // 这些改了锚点的路径不会把它压住。
            int gx = -1, gy = -1;
            PosToGrid(wy, &gx, &gy);
            const bool onWire = WirePressHitAt(gx, gy, QPointF(wy));
            ElemLeaf *pinBoxA = nullptr;
            int pinRowA = -1;
            const bool onPinArg = !onWire &&
                PinArgBoxAt(QPointF(wy), &pinBoxA, &pinRowA);
            if(onPinArg) {
                // 点可喂养位输入的实参方块 = 点它那根引脚引线（CODESYS：选中引脚
                // 上的线再加触点）。与点线同一套口径：先作废内容再置选中再重画。
                // 插入锚点（光标）由 SelectPinWireByBox 跟到引线上。
                MarkContentDirty();
                SelectPinWireByBox(pinBoxA, pinRowA);
                QWidget::repaint();
            } else if(onWire) {
                // 先作废整幅内容（元件选中态在选线期间让位），再置线选中，最后
                // 同步重画 —— 顺序不能反，否则会被 MarkContentDirty 顺手清掉。
                MarkContentDirty();
                SelectWireAt(wy);
                QWidget::repaint();
            } else {
                ClearWireSelection();   // 点元件/空白：先撤线高亮，免得两带叠加
                _control->MoveCursorMouseClick(wy.x(), wy.y());
                repaint();
            }
        }
        break;
    }
}
void DrawWidget:: mouseDoubleClickEvent(QMouseEvent* event)
{
    QPoint wy = ToContent(event->pos());
    if((wy.x() <= 0) || (wy.y() <= 0))
        return;
    switch (event->button())
    {
    case Qt::LeftButton: {
        // 在线监视态：双击一个值 = 为下一次写值/强制准备新值（CODESYS 口径）。
        // 监视态下元件不可选中、也没有编辑入口，这里把双击处的变量名交回宿主
        //（触点/线圈按格、指令盒按值芯片/实参方块，都登记在 m_monitorValues）。
        if(_control->IsMonitor()) {
            const QString name = MonitorNameAt(QPointF(wy));
            if(!name.isEmpty()) {
                EditorServices::MonitorValueDoubleClicked(name);
                repaint();
                return;
            }
        }
        // 双击表头：原地改程序段名称 / 网络注释（CODESYS 式）
        BOOL onComment = FALSEQ;
        int rung = RungHeaderAt(wy, &onComment);
        if(rung >= 0) {
            StartRungTextEdit(rung, onComment);
        } else if(ElemLeaf *argLeaf = ArgBoxAt(QPointF(wy))) {
            // 框外实参方块（TON 的 PT、输出值/变量方块）：不在显示矩阵登记格
            // 范围内，按登记表命中后选中该元件并进入编辑
            _control->EditElementLeaf(argLeaf);
        } else {
            _control->EditElementMouseDoubleclick(wy.x(), wy.y());
        }
        repaint();
        break;
    }

    }
}

//-----------------------------------------------------------------------------
// The display code is the only part of the program that knows how wide a
// rung will be when it's displayed; so this is the only convenient place to
// warn the user and undo their changes if they created something too wide.
// This is not very clean.
//-----------------------------------------------------------------------------
BOOL DrawWidget::CheckBoundsUndoIfFails(int gx, int gy)
{
    if(gx >= DISPLAY_MATRIX_X_SIZE || gx < 0 ||
            gy >= DISPLAY_MATRIX_Y_SIZE || gy < 0)
    {
        if(_control->CanUndo()) {
            _control->Undo();
            LdUtil::Error(Lang::Tr("Too many elements in subcircuit!"));
            return TRUEQ;
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// 喂养模式（CODESYS 多引脚功能块样式）辅助：并联的最后一个成员是带"喂养形参"
// 的指令盒时，并联分支不再复接成右母线，而是各自接到方块的一个输入引脚
// （行 0 = 梯级能量行，直连驱动）。支路 k ↔ 第 k 个喂养形参。
// 判定 IsParallelFeedMode 与顺序源 BoxFedInputs 都在 ldmicro.h —— 与改结构
// （circuit.cpp 的通用插入拦截）、产码共用，勿在此再写副本。
//-----------------------------------------------------------------------------

// 第 k 个喂养形参落在方块引脚表的哪一行（0 = 能量行；按形参名反查，找不到
// 时退化为 k+1 —— 形参名与 InsnBoxSpec 的引脚标签必须逐字一致，见 ldmicro.h）
static int FedPinRow(const QList<QPair<QString, QString>> &ins,
                     const BoxFedInput *fed, int fedN, int k)
{
    if(k >= 0 && k < fedN) {
        const QString f = QString::fromUtf8(fed[k].formal);
        for(int i = 1; i < ins.size(); i++)
            if(ins[i].first == f) return i;
    }
    return k + 1;
}

//-----------------------------------------------------------------------------
// Determine the width, in leaf element units, of a particular subcircuit.
// The width of a leaf is 1, the width of a series circuit is the sum of
// of the widths of its members, and the width of a parallel circuit is
// the maximum of the widths of its members.
//-----------------------------------------------------------------------------
int DrawWidget::CountWidthOfElement(int which, void *elem, int soFar)
{
    switch(which) {
    case ELEM_PLACEHOLDER:
    case ELEM_OPEN:
    case ELEM_SHORT:
    case ELEM_CONTACTS:
    case ELEM_COIL:          // 线圈紧凑绘制（名称在上，弧形符号），不再拉伸到梯级末尾
    case ELEM_JMP:           // 跳转/标签/返回：紧凑线圈形态，1 格宽
    case ELEM_LBL:
    case ELEM_RET:
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
        return 1;

    // CODESYS 风格方块：定时器/计数器/比较/运算/传送及各类功能指令，
    // 连同 RANGE、FORMATTED_STRING、ST_CALL，宽度由 InsnBoxCols 决定
    // （2 列框体；有行 0 以外的值输出引脚时加 1 列预留输出值/变量方块）
    case ELEM_TON:
    case ELEM_TOF:
    case ELEM_RTO:
    case ELEM_CTU:
    case ELEM_CTD:
    case ELEM_CTC:
    case ELEM_RES:
    case ELEM_EQU:
    case ELEM_NEQ:
    case ELEM_GRT:
    case ELEM_GEQ:
    case ELEM_LES:
    case ELEM_LEQ:
    case ELEM_ADD:
    case ELEM_SUB:
    case ELEM_MUL:
    case ELEM_DIV:
    case ELEM_MOD:
    case ELEM_SHL:
    case ELEM_SHR:
    case ELEM_ROL:
    case ELEM_ROR:
    case ELEM_AND:
    case ELEM_OR:
    case ELEM_XOR:
    case ELEM_NOT:
    case ELEM_NEG:
    case ELEM_MOVE:
    case ELEM_RS:
    case ELEM_SHIFT_REGISTER:
    case ELEM_LOOK_UP_TABLE:
    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP:
    case ELEM_RANGE:
    case ELEM_ST_CALL:
        return InsnBoxCols(which, static_cast<ElemLeaf *>(elem));

    case ELEM_COMMENT: {
        if(soFar != 0) oops();

        ElemLeaf *l = static_cast<ElemLeaf *>(elem);
        char tbuf[MAX_COMMENT_LEN];

        strcpy(tbuf, l->d.comment.str);
        char *b = strchr(tbuf, '\n');

        int len;
        if(b) {
            *b = '\0';
            len = max(strlen(tbuf)-1, strlen(b+1));
        } else {
            len = strlen(tbuf);
        }
        // round up, and allow space for lead-in
        len = (len + 7 + (POS_WIDTH-1)) / POS_WIDTH;
        return max(ColsAvailable, len);
    }
    case ELEM_SERIES_SUBCKT: {
        // total of the width of the members
        int total = 0;
        int i;
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        for(i = 0; i < s->count; i++) {
            total += CountWidthOfElement(s->contents[i].which,
                                         s->contents[i].d.any, total+soFar);
        }
        return total;
    }

    case ELEM_PARALLEL_SUBCKT: {
        // 喂养模式：各分支在左、指令盒在右，总宽 = 分支最大宽 + 方块宽
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        ElemSubcktParallel *pf = static_cast<ElemSubcktParallel *>(elem);
        if(IsParallelFeedMode(pf, &feedBox, &feedWhich)) {
            int maxBranchW = 0;
            for(int i = 0; i < pf->count-1; i++) {
                int w = CountWidthOfElement(pf->contents[i].which,
                                            pf->contents[i].d.any, soFar);
                if(w > maxBranchW) {
                    maxBranchW = w;
                }
            }
            if(maxBranchW < 1) maxBranchW = 1;
            return maxBranchW + InsnBoxCols(feedWhich, feedBox);
        }
        // greatest of the width of the members
        int max = 0;
        int i;
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
        for(int i = 0; i < p->count; i++) {
            int w = CountWidthOfElement(p->contents[i].which,
                                        p->contents[i].d.any, soFar);
            if(w > max) {
                max = w;
            }
        }
        return max;
    }

    default:
        oops();
    }
}

//-----------------------------------------------------------------------------
// Determine the height, in leaf element units, of a particular subcircuit.
// The height of a leaf is 1, the height of a parallel circuit is the sum of
// of the heights of its members, and the height of a series circuit is the
// maximum of the heights of its members. (This is the dual of the width
// case.)
//-----------------------------------------------------------------------------
int DrawWidget::CountHeightOfElement(int which, void *elem)
{
    int insnRows = InsnBoxRows(which, static_cast<ElemLeaf *>(elem));
    if(insnRows > 0) {
        // CODESYS 风格方块（ST_CALL 与各类指令）：行数随引脚表变化。
        // 不能用 case：ELEM_* 都在 CASE_LEAF 内，其它 switch 也依赖该宏
        return insnRows;
    }

    switch(which) {
    CASE_LEAF
            return 1;

    case ELEM_PARALLEL_SUBCKT: {
        // 喂养模式：方块占满整个高度（分支对齐到其输入引脚行），不再按
        // 成员高度累加（方块与分支在垂直方向是重叠布局）
        ElemSubcktParallel *sf = static_cast<ElemSubcktParallel *>(elem);
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(sf, &feedBox, &feedWhich)) {
            int boxRows = InsnBoxRows(feedWhich, feedBox);
            if(boxRows < 1) boxRows = 1;
            BoxFedInput fed[16];
            const int fedN = BoxFedInputs(feedWhich, feedBox, fed, 16);
            QList<QPair<QString, QString>> ins, outs;
            QString type, instance;
            InsnBoxSpec(feedWhich, feedBox, &type, &instance, ins, outs);
            int maxRow = 0;
            for(int k = 0; k < sf->count-1; k++) {
                int r = FedPinRow(ins, fed, fedN, k);
                if(r > maxRow) maxRow = r;
            }
            if(maxRow + 1 > boxRows) boxRows = maxRow + 1;
            return boxRows;
        }
        // total of the height of the members
        int total = 0;
        int i;
        ElemSubcktParallel *s = static_cast<ElemSubcktParallel *>(elem);
        for(i = 0; i < s->count; i++) {
            total += CountHeightOfElement(s->contents[i].which,
                                          s->contents[i].d.any);
        }
        return total;
    }

    case ELEM_SERIES_SUBCKT: {
        // greatest of the height of the members
        int max = 0;
        int i;
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        for(int i = 0; i < s->count; i++) {
            int w = CountHeightOfElement(s->contents[i].which,
                                         s->contents[i].d.any);
            if(w > max) {
                max = w;
            }
        }
        return max;
    }

    default:
        oops();
    }
}

//-----------------------------------------------------------------------------
// Determine the width, in leaf element units, of the widest row of the PLC
// program (i.e. loop over all the rungs and find the widest).
//-----------------------------------------------------------------------------
int DrawWidget::ProgCountWidestRow(void)
{
    int i;
    int max = 0;
    int colsTemp = ColsAvailable;
    auto plc=_control->GetProg();
    ColsAvailable = 0;
    for(int i = 0; i < plc->numRungs; i++) {
        int w = CountWidthOfElement(ELEM_SERIES_SUBCKT, plc->rungs[i], 0);
        if(w > max) {
            max = w;
        }
    }
    ColsAvailable = colsTemp;
    return max;
}

//-----------------------------------------------------------------------------
// Draw a vertical wire one leaf element unit high up from (cx, cy), where cx
// and cy are in charcter units.
//-----------------------------------------------------------------------------
void DrawWidget::VerticalWire(PainterPtr Hcr, int cx, int cy)
{
    DrawLine(Hcr,cx,cy + (POS_HEIGHT/2),cx,cy + (POS_HEIGHT/2 - POS_HEIGHT));
}

//-----------------------------------------------------------------------------
// 触点/线圈符号的一套配色。ldmicro.h 里那个 extern HighlightColours 从来没有
// 定义（真正的配色表是 DrawWidget 成员），静态辅助函数拿不到，只能由调用方
// 按当前主题打包传进来。
//-----------------------------------------------------------------------------
struct SymbolColours {
    QColor outline;   // 符号描边：不随得电变色（CODESYS 始终用深色描边）
    QColor fill;      // 竖杆/弧带填充
    QColor on;        // 仿真得电状态方块
    QColor off;       // 仿真失电状态方块
};

//-----------------------------------------------------------------------------
// CODESYS 风格触点竖杆：两根"浅色填充 + 深色描边"的细杆，描边不随得电变色
// （CODESYS 只用导线颜色和中间的状态方块表达能量，符号本身始终是深色）。
// 仿真态在两杆正中画一块独立的状态方块：得电填蓝、失电填白，均带深色描边；
// 方块不贴杆，两侧各留空隙，否则整个触点会被蓝块糊满。非仿真态不画方块。
// 返回状态方块矩形（非仿真态为空矩形），供调用方在其上定位标记。
//-----------------------------------------------------------------------------
// 触点竖杆的像素几何：宽 3、高 22，杆中心落在给定字符列上。
// 单独抽出来是因为选中底要按两杆的外接框铺，得和实际画出来的位置同源，
// 否则改了杆宽之后底会歪。
constexpr qreal CONTACT_BAR_W = 3.0, CONTACT_BAR_H = 22.0;

static qreal ContactBarLeftPx(qreal charCol)
{
    return charCol*FONT_WIDTH + X_PADDING + FONT_WIDTH/2 - CONTACT_BAR_W/2;
}

// 两根竖杆（含杆间空隙）的像素外接框
static QRectF ContactBarsRect(qreal x1c, qreal x2c, qreal barMidPx)
{
    const qreal bx1 = ContactBarLeftPx(x1c);
    const qreal bx2 = ContactBarLeftPx(x2c);
    return QRectF(bx1, barMidPx - CONTACT_BAR_H/2,
                  bx2 + CONTACT_BAR_W - bx1, CONTACT_BAR_H);
}

// 线圈弧的像素外接框（左右各 12、上下各 13，两段 ArcBand 的并集）：
// 选中底与命中排除共用同一份
static QRectF CoilGlyphRect(qreal centerPx, qreal cyPx)
{
    return QRectF(centerPx - 12, cyPx - 13, 24, 26);
}

//-----------------------------------------------------------------------------
// p 是否落在触点类元件（普通/边沿触点、线圈）的符号本体上——与"选中底"用
// 同一份外接框（含 2px 余量）。这些元件的走线**终止于符号**，线端像素与
// 竖杆/弧重合，走线命中的 2px 相接余量会把点在符号上的点击也算成点在线上；
// 按符号本体排除后：点符号＝选元件、点线＝选线（含穿过元件格的线）。
//-----------------------------------------------------------------------------
BOOL DrawWidget::OnLeafGlyphAt(int gx, int gy, const QPointF &p) const
{
    if(_control == nullptr) return FALSEQ;
    Circuit *cir = _control->GetCircuit();
    if(cir == nullptr || gx < 0 || gy < 0 ||
       gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE)
        return FALSEQ;
    const int which = cir->GetDisplayMatrixWhich()[gx][gy];
    if(which != ELEM_CONTACTS && which != ELEM_ONE_SHOT_RISING &&
       which != ELEM_ONE_SHOT_FALLING && which != ELEM_COIL)
        return FALSEQ;
    // 与绘制路径同式（那里是 *cy + POS_HEIGHT/2 的整型除法 → +1 行）：杆带/
    // 弧带中线就是能量线。写成 /2.0 会让外接框整体下移 8px，与画出来的符号
    // 错位——点杆带上半段会被误判成"点线"。
    const qreal mid = gy*POS_HEIGHT + POS_HEIGHT/2;
    const qreal midPx = mid*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4.0;
    if(which == ELEM_COIL) {
        const qreal centerPx = (gx*POS_WIDTH + POS_WIDTH/2.0)*FONT_WIDTH
                               + X_PADDING + FONT_WIDTH/2.0;
        return CoilGlyphRect(centerPx, midPx)
                   .adjusted(-2.0, -2.0, 2.0, 2.0).contains(p) ? TRUEQ : FALSEQ;
    }
    return ContactBarsRect(gx*POS_WIDTH + 7.0, gx*POS_WIDTH + 10.0, midPx)
               .adjusted(-2.0, -2.0, 2.0, 2.0).contains(p) ? TRUEQ : FALSEQ;
}

//-----------------------------------------------------------------------------
// 元件"符号本体"的像素外接框（触点竖杆/线圈弧），与 OnLeafGlyphAt 用同一组
// 几何式（那里还要 2px 余量做命中，这里给标记定位，不带余量）。插入点标记的
// 左右两枚按它贴边画、上下两枚按它定位到本体中央；不是触点/线圈类（或格子里
// 没登记到）返回空矩形，调用方退回格子框。
//-----------------------------------------------------------------------------
QRectF DrawWidget::SymbolRectOf(ElemLeaf *leaf) const
{
    if(leaf == nullptr || _control == nullptr) return QRectF();
    Circuit *cir = _control->GetCircuit();
    if(cir == nullptr) return QRectF();
    auto &dm = cir->GetDisplayMatrix();
    auto &dmw = cir->GetDisplayMatrixWhich();
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
            if(dm[i][j] != leaf) continue;
            const int which = dmw[i][j];
            // 整型除法对齐绘制路径（见 OnLeafGlyphAt 的说明）：杆带/弧带中线
            // 就是能量线，写成 /2.0 会让外接框整体下移 8px
            const qreal midPx = (j*POS_HEIGHT + POS_HEIGHT/2)*FONT_HEIGHT
                                + Y_PADDING - FONT_HEIGHT/4.0;
            if(which == ELEM_COIL) {
                const qreal centerPx = (i*POS_WIDTH + POS_WIDTH/2.0)*FONT_WIDTH
                                       + X_PADDING + FONT_WIDTH/2.0;
                return CoilGlyphRect(centerPx, midPx);
            }
            if(which == ELEM_CONTACTS || which == ELEM_ONE_SHOT_RISING ||
               which == ELEM_ONE_SHOT_FALLING) {
                return ContactBarsRect(i*POS_WIDTH + 7.0, i*POS_WIDTH + 10.0, midPx);
            }
            return QRectF();   // 其他类型（功能块/占位符等）：交给调用方按格子处理
        }
    }
    return QRectF();
}

//-----------------------------------------------------------------------------
// "并联方位判定带"：光标横向落在这一带里时，按它在能量线上/下给上/下并联方位
// （SELECTED_ABOVE/BELOW），带外仍是串联方位（◇插前 / ▢插后）。与画出来的标记
// 一一对应：带就是本体本身，△▽ 就画在带的正中央。
// 触点/线圈本体框拿得到就用它（宽 27/24px）；其他类型（功能块、占位符、比较
// 块…）符号框拿不到，退回**格子中心 ±14px 的一条窄带** —— 不能用整格：一格宽
// 136px，一格之内几乎到处都算"压在本体上"，串联方位就没地方点了。
//-----------------------------------------------------------------------------
QRectF DrawWidget::ParallelZoneRect(ElemLeaf *leaf) const
{
    const QRectF sym = SymbolRectOf(leaf);
    if(!sym.isNull()) return sym;
    const QRectF cell = LeafPixelRect(leaf);
    if(cell.isNull()) return QRectF();
    constexpr qreal kHalfZoneW = 14.0;
    const qreal cx = cell.center().x();
    return QRectF(cx - kHalfZoneW, cell.top(), kHalfZoneW*2, cell.height());
}

//-----------------------------------------------------------------------------
// 点选/起手拉线的判据（按下与单击两处共用）：p 命中画出来的走线（水平或
// 竖直），且不在触点/线圈符号本体上。线与元件的手势互斥就靠它。
//-----------------------------------------------------------------------------
BOOL DrawWidget::WirePressHitAt(int gx, int gy, const QPointF &p) const
{
    if(!WireSpanAt(p, nullptr)) return FALSEQ;
    return OnLeafGlyphAt(gx, gy, p) ? FALSEQ : TRUEQ;
}

static QRectF DrawContactBars(QPainter *Hcr, qreal x1c, qreal x2c, qreal barMidPx,
                              const SymbolColours &sc, BOOL sim, BOOL pw)
{
    const qreal boxW = 13.0, boxH = 20.0;
    const qreal bx1 = ContactBarLeftPx(x1c);
    const qreal bx2 = ContactBarLeftPx(x2c);
    const qreal midX = (bx1 + bx2)/2.0 + CONTACT_BAR_W/2.0;

    Hcr->setRenderHint(QPainter::Antialiasing, false);
    Hcr->setPen(QPen(sc.outline));
    QRectF box;
    if(sim) {
        box = QRectF(midX - boxW/2.0, barMidPx - boxH/2.0, boxW, boxH);
        Hcr->setBrush(pw ? sc.on : sc.off);
        Hcr->drawRect(box);
    }
    Hcr->setBrush(sc.fill);
    Hcr->drawRect(QRectF(bx1, barMidPx - CONTACT_BAR_H/2, CONTACT_BAR_W, CONTACT_BAR_H));
    Hcr->drawRect(QRectF(bx2, barMidPx - CONTACT_BAR_H/2, CONTACT_BAR_W, CONTACT_BAR_H));
    Hcr->setBrush(Qt::NoBrush);
    return box;
}

//-----------------------------------------------------------------------------
// 状态方块内的文字标记（P/N、S/R）：水平居中于方块，蓝底上反白。
//-----------------------------------------------------------------------------
static void DrawBoxMark(QPainter *Hcr, FontPtr font, qreal centerPx, qreal midRow,
                        const char *text, const QColor &clr)
{
    UiPort::SelectObjectQ(Hcr, font);
    Hcr->setPen(QPen(clr));
    QString t = QString::fromUtf8(text);
    Hcr->drawText(QPointF(centerPx - QFontMetrics(Hcr->font()).horizontalAdvance(t)/2.0,
                          midRow*FONT_HEIGHT + Y_PADDING), t);
}

//-----------------------------------------------------------------------------
// 把一段圆弧中心线描成带宽（填充 + 描边用的闭合路径），与触点竖杆同宽，
// 避免用粗画笔直接描弧时出现的锯齿。
//-----------------------------------------------------------------------------
static QPainterPath ArcBand(const QRectF &ellipse, qreal startDeg, qreal sweepDeg,
                            qreal bandW)
{
    QPainterPath arc;
    arc.arcMoveTo(ellipse, startDeg);
    arc.arcTo(ellipse, startDeg, sweepDeg);
    QPainterPathStroker sk;
    sk.setWidth(bandW);
    return sk.createStroke(arc);
}

//-----------------------------------------------------------------------------
// Convenience functions for making the text colors pretty, for DrawElement.
//-----------------------------------------------------------------------------
BOOL DrawWidget::LiveView() const
{
    if(_control->IsSimulate()) return TRUEQ;
    Simulate *s = _control->GetSimulate();
    return (s != nullptr && s->HasMonitorValues()) ? TRUEQ : FALSEQ;
}

//-----------------------------------------------------------------------------
// 工具箱 → 画布的拖放插入。载荷与工具箱（ToolboxWidget 的 ToolboxTree）约定：
// MIME 类型见下，内容是工具箱条目的 id（"ld:<MNU 十六进制>"，与双击插入同源）。
// 落点换算成内容坐标后定位光标，再执行同一个 ProcessMenu 命令 —— 两套入口共用
// 一条插入语义，不会各自漂移。
//-----------------------------------------------------------------------------
static const char *kToolboxLdMime = "application/x-LadderApp-ld-insn";

static bool DecodeToolboxLdDrop(const QMimeData *mime, int *outCode)
{
    if(mime == nullptr || outCode == nullptr) return false;
    if(!mime->hasFormat(kToolboxLdMime)) return false;
    QByteArray payload = mime->data(kToolboxLdMime).trimmed();
    // 兼容两种载荷：带前缀的条目 id（"ld:21"）与裸十六进制（"21"）
    if(payload.startsWith("ld:")) payload = payload.mid(3);
    bool ok = false;
    const int code = payload.toInt(&ok, 16);
    if(!ok || code <= 0) return false;
    *outCode = code;
    return true;
}

// 画布受理的两类拖放载荷：工具箱的"插什么元件"（菜单码）与变量表/交叉引用的
// "用哪个变量"（操作数名）。后者落点插常开触点（末端落线圈），名字一次写进去 ——
// 见 Circuit::AddOperandAtCursor。
struct LdDropPayload {
    bool insn{false};     // true = 工具箱指令码；false = 操作数名
    int code{0};          // insn 时的 MNU 码
    QString operand;      // !insn 时的变量名
};

static bool DecodeLdDrop(const QMimeData *mime, LdDropPayload *out)
{
    if(mime == nullptr || out == nullptr) return false;
    if(DecodeToolboxLdDrop(mime, &out->code)) {
        out->insn = true;
        return true;
    }
    if(mime->hasFormat(QLatin1String(kLdOperandMime))) {
        const QString name =
            QString::fromUtf8(mime->data(QLatin1String(kLdOperandMime))).trimmed();
        if(name.isEmpty()) return false;   // 空名不插元件（空操作数没有意义）
        out->insn = false;
        out->operand = name;
        return true;
    }
    return false;
}

void DrawWidget::dragEnterEvent(QDragEnterEvent* event)
{
    LdDropPayload payload;
    // 仿真/监视态不受理编辑（与鼠标手势同一套门控）：拖进去也插不进去
    if(_control != nullptr && _control->GetCircuit() != nullptr &&
       !_control->IsSimulate() && !_control->IsMonitor() &&
       DecodeLdDrop(event->mimeData(), &payload)) {
        event->acceptProposedAction();
        return;
    }
    event->ignore();
}

void DrawWidget::dragMoveEvent(QDragMoveEvent* event)
{
    LdDropPayload payload;
    // 格式不对 / 仿真监视态：撤掉预览并拒绝
    if(_control == nullptr || _control->IsSimulate() || _control->IsMonitor() ||
       !DecodeLdDrop(event->mimeData(), &payload)) {
        if(!m_dropCell.isEmpty()) {
            m_dropCell = QRect();
            QWidget::repaint();
        }
        ClearGhost();
        ClearSpot();
        event->ignore();
        return;
    }
    // 落点预览：插入点优先（与元件本体拖动同一条探测）—— 命中元件＝在它的
    // ◇▢△▽ 上高亮（DrawInsertMarkers），没有命中才退回"指令会插进去的那一格"。
    // 表头（不属于任何网络体）与网格外一律不给预览 —— 与 dropEvent 的受理判据
    // 同一套，看到标记/落格就知道松手能插进去。
    const QPoint p = ToContent(event->position().toPoint());
    const bool onCanvas = (p.x() >= 0 && p.y() >= 0 &&
                           RungHeaderAt(p, nullptr) < 0);
    m_wireCurPx = p;
    if(onCanvas) {
        // 幽灵先备好：插入点探测要拿它的类型（m_ghostWhich）问闸门
        if(payload.insn) PrepareGhost(payload.code);
        else PrepareGhostOperand(payload.operand);
        ProbeSpot(p);
    } else {
        ClearSpot();
    }
    QRect cell;
    if(onCanvas) {
        if(m_spotTarget != nullptr) {
            cell = SpotCellRect();   // 新元件会落进的那一格
        } else {
            int gx = 0, gy = 0;
            PosToGrid(p, &gx, &gy);
            if(gx >= 0 && gy >= 0) {
                cell = QRect(gx * POS_WIDTH * FONT_WIDTH + X_PADDING,
                             gy * POS_HEIGHT * FONT_HEIGHT + Y_PADDING,
                             POS_WIDTH * FONT_WIDTH, POS_HEIGHT * FONT_HEIGHT);
            }
        }
    }
    if(cell != m_dropCell) {
        m_dropCell = cell;
        QWidget::repaint();   // 覆盖层：内容没变，不必作废离屏缓冲
    } else if(onCanvas) {
        QWidget::repaint();   // 标记的命中方位/有效性随光标变，同格也要刷新
    }
    // 拖到滚动区边缘就自动滚屏（拖放期间指针不动也会被定时器推进）
    m_autoScrollPos = event->position().toPoint();
    EnsureAutoScroll(true);
    event->acceptProposedAction();
}

void DrawWidget::dragLeaveEvent(QDragLeaveEvent* event)
{
    EnsureAutoScroll(false);
    if(!m_dropCell.isEmpty()) {
        m_dropCell = QRect();
        QWidget::repaint();
    }
    ClearGhost();
    ClearSpot();
    m_wireCurPx = QPoint(-1, -1);
    event->accept();
}

//-----------------------------------------------------------------------------
// 拖放幽灵的默认叶：字段填充与对应的 Circuit::AddXxx 一字不差（新增插入类型
// 时两处同步）。返回 ELEM_*；梯级级菜单码（网络/注释/分支、弹对话框的空
// 运算块）没有可画的单叶，返回 0，落点只画虚线格框。
//-----------------------------------------------------------------------------
static int GhostFillLeaf(int mnu, ElemLeaf *g)
{
    memset(g, 0, sizeof(ElemLeaf));
    const int noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    switch(mnu) {
    case MNU_INSERT_CONTACTS:   strcpy(g->d.contacts.name, "X1"); return ELEM_CONTACTS;
    case MNU_INSERT_CONTACTS_N: strcpy(g->d.contacts.name, "X1");
        g->d.contacts.negated = TRUEQ; return ELEM_CONTACTS;
    case MNU_INSERT_CONTACTS_R: strcpy(g->d.contacts.name, "X1");
        g->d.contacts.rising = TRUEQ; return ELEM_CONTACTS;
    case MNU_INSERT_CONTACTS_F: strcpy(g->d.contacts.name, "X1");
        g->d.contacts.falling = TRUEQ; return ELEM_CONTACTS;
    case MNU_INSERT_COIL:        strcpy(g->d.coil.name, "Y1"); return ELEM_COIL;
    case MNU_INSERT_COIL_N:      strcpy(g->d.coil.name, "Y1");
        g->d.coil.negated = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_COIL_S:      strcpy(g->d.coil.name, "Y1");
        g->d.coil.setOnly = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_COIL_R:      strcpy(g->d.coil.name, "Y1");
        g->d.coil.resetOnly = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_COIL_RISING: strcpy(g->d.coil.name, "Y1");
        g->d.coil.rising = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_COIL_FALLING: strcpy(g->d.coil.name, "Y1");
        g->d.coil.falling = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_JMP: strcpy(g->d.jmp.name, "L1"); return ELEM_JMP;
    case MNU_INSERT_LBL: strcpy(g->d.jmp.name, "L1"); return ELEM_LBL;
    case MNU_INSERT_RET: return ELEM_RET;
    case MNU_INSERT_RES: strcpy(g->d.reset.name, "T1");
        g->d.reset.noEN = noEN; return ELEM_RES;
    case MNU_INSERT_RS:
        strcpy(g->d.rs.set, "X1"); strcpy(g->d.rs.reset, "X2");
        strcpy(g->d.rs.q, "Y1"); g->d.rs.noEN = noEN; return ELEM_RS;
    case MNU_INSERT_OSR: return ELEM_ONE_SHOT_RISING;
    case MNU_INSERT_OSF: return ELEM_ONE_SHOT_FALLING;
    case MNU_INSERT_TON:
    case MNU_INSERT_TOF:
    case MNU_INSERT_RTO:
        strcpy(g->d.timer.name, "T1"); strcpy(g->d.timer.delay, "T#100ms");
        return mnu == MNU_INSERT_TON ? ELEM_TON
             : mnu == MNU_INSERT_TOF ? ELEM_TOF : ELEM_RTO;
    case MNU_INSERT_CTU:
    case MNU_INSERT_CTD:
    case MNU_INSERT_CTC:
        strcpy(g->d.counter.name, "C1"); strcpy(g->d.counter.max, "100");
        return mnu == MNU_INSERT_CTU ? ELEM_CTU
             : mnu == MNU_INSERT_CTD ? ELEM_CTD : ELEM_CTC;
    case MNU_INSERT_SHIFT_REG:
        strcpy(g->d.shiftRegister.name, "reg");
        g->d.shiftRegister.stages = 16;
        return ELEM_SHIFT_REGISTER;
    case MNU_INSERT_LUT:
        strcpy(g->d.lookUpTable.dest, "dest");
        strcpy(g->d.lookUpTable.index, "index");
        g->d.lookUpTable.noEN = noEN;
        return ELEM_LOOK_UP_TABLE;
    case MNU_INSERT_MOV:
        strcpy(g->d.move.dest, "dest"); strcpy(g->d.move.src, "src");
        g->d.move.noEN = noEN; return ELEM_MOVE;
    case MNU_INSERT_RANGE:
        strcpy(g->d.range.max, "1"); strcpy(g->d.range.min, "-1");
        strcpy(g->d.range.base, "0"); strcpy(g->d.range.op, "var");
        g->d.range.noEN = noEN; return ELEM_RANGE;
    case MNU_INSERT_ST_CALL: return ELEM_ST_CALL;
    case MNU_INSERT_SERVO_MOVE: case MNU_INSERT_SERVO_HOME:
    case MNU_INSERT_SERVO_ENABLE: case MNU_INSERT_SERVO_JOG:
    case MNU_INSERT_SERVO_STOP:
        strcpy(g->d.servo.axis, "0"); strcpy(g->d.servo.abs, "1");
        strcpy(g->d.servo.position, "1000"); strcpy(g->d.servo.speed, "1000");
        strcpy(g->d.servo.acc, "100"); strcpy(g->d.servo.dec, "100");
        return mnu == MNU_INSERT_SERVO_MOVE ? ELEM_SERVO_MOVE
             : mnu == MNU_INSERT_SERVO_HOME ? ELEM_SERVO_HOME
             : mnu == MNU_INSERT_SERVO_ENABLE ? ELEM_SERVO_ENABLE
             : mnu == MNU_INSERT_SERVO_JOG ? ELEM_SERVO_JOG : ELEM_SERVO_STOP;
    default: {
        // 数学/字逻辑/移位一族（AddMath）与比较一族（AddCmp）：
        // ProcessMenu 里就是"MNU → ELEM 常量 + 统一默认值"两段
        int elem = 0;
        switch(mnu) {
        case MNU_INSERT_ADD: elem = ELEM_ADD; break;
        case MNU_INSERT_SUB: elem = ELEM_SUB; break;
        case MNU_INSERT_MUL: elem = ELEM_MUL; break;
        case MNU_INSERT_DIV: elem = ELEM_DIV; break;
        case MNU_INSERT_MOD: elem = ELEM_MOD; break;
        case MNU_INSERT_AND: elem = ELEM_AND; break;
        case MNU_INSERT_OR:  elem = ELEM_OR;  break;
        case MNU_INSERT_XOR: elem = ELEM_XOR; break;
        case MNU_INSERT_NOT: elem = ELEM_NOT; break;
        case MNU_INSERT_NEG: elem = ELEM_NEG; break;
        case MNU_INSERT_SHL: elem = ELEM_SHL; break;
        case MNU_INSERT_SHR: elem = ELEM_SHR; break;
        case MNU_INSERT_ROL: elem = ELEM_ROL; break;
        case MNU_INSERT_ROR: elem = ELEM_ROR; break;
        default:
            switch(mnu) {
            case MNU_INSERT_EQU: elem = ELEM_EQU; break;
            case MNU_INSERT_NEQ: elem = ELEM_NEQ; break;
            case MNU_INSERT_GRT: elem = ELEM_GRT; break;
            case MNU_INSERT_GEQ: elem = ELEM_GEQ; break;
            case MNU_INSERT_LES: elem = ELEM_LES; break;
            case MNU_INSERT_LEQ: elem = ELEM_LEQ; break;
            default: return 0;
            }
            strcpy(g->d.cmp.op1, "var"); strcpy(g->d.cmp.op2, "1");
            g->d.cmp.noEN = noEN;
            return elem;
        }
        strcpy(g->d.math.dest, "dest"); strcpy(g->d.math.op1, "src");
        strcpy(g->d.math.op2, "1"); g->d.math.noEN = noEN;
        return elem;
    }
    }
}

ElemLeaf *DrawWidget::GhostLeaf()
{
    if(m_ghostLeaf == nullptr)
        m_ghostLeaf = static_cast<ElemLeaf*>(malloc(sizeof(ElemLeaf)));
    return m_ghostLeaf;
}

void DrawWidget::PrepareGhost(int mnu)
{
    if(m_ghostMnu == mnu) return;   // 拖动中菜单码不变：草稿叶复用，不重填
    m_ghostMnu = mnu;
    m_ghostWhich = GhostFillLeaf(mnu, GhostLeaf());
}

// 操作数幽灵用的伪菜单码：真实菜单码都是正数，-2 不会撞上
static constexpr int kGhostOperandMnu = -2;

void DrawWidget::PrepareGhostOperand(const QString &name)
{
    if(m_ghostMnu == kGhostOperandMnu && m_ghostOperand == name) return;
    m_ghostMnu = kGhostOperandMnu;
    m_ghostOperand = name;
    ElemLeaf *g = GhostLeaf();
    memset(g, 0, sizeof(ElemLeaf));
    const QByteArray u = name.toUtf8();
    strncpy(g->d.contacts.name, u.constData(), sizeof(g->d.contacts.name) - 1);
    g->d.contacts.negated = FALSEQ;
    g->d.contacts.rising = FALSEQ;
    g->d.contacts.falling = FALSEQ;
    m_ghostWhich = ELEM_CONTACTS;
}

void DrawWidget::ClearGhost()
{
    m_ghostWhich = 0;
    m_ghostMnu = -1;   // 下次拖动重填（草稿叶保留复用）
    m_ghostOperand.clear();
}

void DrawWidget::DrawDropHighlight(PainterPtr Hcr)
{
    if(m_dropCell.isEmpty()) return;
    const QColor col(HighlightColours.selected);
    QColor fill = col;
    fill.setAlpha(40);
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    Hcr->setPen(QPen(col, 1.5, Qt::DashLine));
    Hcr->setBrush(fill);
    Hcr->drawRect(m_dropCell);
    Hcr->restore();

    // 幽灵元件：半透明画出将要插入/移动的符号。移动手势画被拖的真实叶
    // （只借用，源元件仍在程序里）；工具箱拖放画 MNU 默认叶。向量类登记表
    // 保存尺寸回滚；显示矩阵与走线表由 m_ghostDraw 守卫（那些表只在整幅
    // 重建时清空）
    ElemLeaf *gl = nullptr;
    int gwhich = 0;
    if(m_moveDrag) {
        // 元件拖动命中插入点时由 DrawInsertMarkers 画目标与标记，落格预览让位
        if(m_spotTarget != nullptr) return;
        gl = m_moveLeaf;
        gwhich = m_moveWhich;
    } else if(m_ghostWhich > 0 && m_ghostLeaf != nullptr) {
        gl = m_ghostLeaf;
        gwhich = m_ghostWhich;
    }
    if(gl != nullptr) {
        const size_t argN = m_argBoxes.size();
        const size_t pinArgN = m_pinArgBoxes.size();
        const size_t tipN = m_toolTips.size();
        const size_t chipN = m_valueChips.size();
        const size_t monN = m_monitorValues.size();
        int cx = (m_dropCell.x() - X_PADDING)/FONT_WIDTH;
        int cy = (m_dropCell.y() - Y_PADDING)/FONT_HEIGHT;
        Hcr->save();
        Hcr->setOpacity(0.45);
        ThisHighlighted = FALSEQ;   // 别继承上次内容趟的高亮态
        m_ghostDraw = true;
        DrawLeaf(Hcr, gwhich, gl, &cx, &cy, FALSEQ);
        m_ghostDraw = false;
        Hcr->restore();
        m_argBoxes.resize(argN);
        m_pinArgBoxes.resize(pinArgN);
        m_toolTips.resize(tipN);
        m_valueChips.resize(chipN);
        m_monitorValues.resize(monN);
    }
}

//-----------------------------------------------------------------------------
// CODESYS 式插入点标记：四个候选方位 —— ◇元件左缘（插到它前面）、▢元件右缘
//（插到它后面）、△本体上半 / ▽本体下半（上/下并联腿，两枚共底边叠在本体正中
// 那枚菱形上）。灰色的提示"这里有插入点"，光标命中的那个按闸门结论上色（有效＝
// 实心绿，无效＝保持灰）。无效落点再在光标处画红圈斜杠 ⛔（与拉线预览同记号）。
// 四个方位与探测同源：横向落在本体（ParallelZoneRect）外＝◇/▢，落在本体上则按
// 它在能量线上/下给 △/▽ —— 位置与判定一一对应，指着哪一枚亮哪一枚。
//-----------------------------------------------------------------------------
void DrawWidget::DrawInsertMarkers(PainterPtr Hcr)
{
    if(m_spotTarget == nullptr || m_spotState == SELECTED_NONE) return;
    const QRectF r = LeafPixelRect(m_spotTarget);
    if(r.isNull()) return;
    // 目标元件首行的能量线：左右插入点画在这条线上（与走线同一高度）
    const qreal lineY = r.top() + (POS_HEIGHT/2)*FONT_HEIGHT - FONT_HEIGHT/4;
    // ◇/▢ 贴在**符号本体**两侧，不贴格子外缘：一格的宽是 POS_WIDTH*FONT_WIDTH
    // (136px)，而触点只占格子中间三个字符 —— 按格子边缘定位时，元件落在首格
    // 就把 ◇ 推到左母线上、▢ 推到格子右缘（并联块里那正是复接竖线所在的列），
    // 看着像两枚凭空多出来的菱形（"这里怎么会有菱形？"）。符号本体拿到就用它，
    // 拿不到（功能块等）退回格子框（它的中心就是格心）。
    QRectF symR = SymbolRectOf(m_spotTarget);
    if(symR.isNull()) symR = r;
    constexpr qreal kSideGap = 7.0;   // 标记与符号本体之间留出的空隙
    const qreal leftX = qMax(symR.left() - kSideGap, qreal(X_PADDING) + 2.0);
    const qreal rightX = symR.right() + kSideGap;
    // △▽ 画在**本体内部**（贴合 CODESYS 参考图：触点两根竖杆之间那枚实心菱形）：
    // 两枚三角**共底边** —— 底边就是元件自己那条能量线，一枚尖朝上、一枚尖朝下，
    // 合看＝一枚上下各 CONTACT_BAR_H/2 的菱形，正好嵌在两杆之间、横跨能量线。
    // 早先画在元件的上/下相邻行里，读起来像"漂在半空的一枚标记"，不属于这个元件
    //（用户："应该放到 Contact 的内部，而不是外面"）；挪进本体后方位判定也跟着
    // 走 ParallelZoneRect（压在本体上半＝并联到上方、下半＝并联到下方），指着
    // 哪半边亮哪一枚。
    const qreal bodyCx = symR.center().x();
    const qreal dHalf = CONTACT_BAR_H/2.0;   // 菱形半高/半宽＝触点竖杆半高
    struct SpotMark { qreal x, y; int state; bool vertical; };
    const SpotMark marks[4] = {
        { leftX,  lineY, SELECTED_LEFT,  false },
        { rightX, lineY, SELECTED_RIGHT, false },
        { bodyCx, lineY, SELECTED_ABOVE, true  },
        { bodyCx, lineY, SELECTED_BELOW, true  },
    };
    const QColor grey(120, 120, 120);
    const QColor green(30, 190, 90);
    const QColor greyFill(198, 198, 198);   // △▽ 未命中时的浅灰实心（见下）
    // 四枚标记**同一尺寸**（命中只换颜色，不再放大 1.44 倍）：原来只有命中的
    // 那枚被放大（s=6.5 vs 4.5），其余三枚一直停在非命中小号上，衬得它们"太小"
    // ——CODESYS 里标记尺寸恒定，状态由颜色给。
    constexpr qreal kMarkSize = 6.0;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    for(const SpotMark &m : marks) {
        const bool hitSpot = (m.state == m_spotState);
        const bool lit = hitSpot && m_spotValid;
        const QColor col = lit ? green : grey;
        Hcr->setPen(QPen(col, hitSpot ? 1.8 : 1.2));
        if(lit) Hcr->setBrush(QBrush(col));
        else if(m.vertical) Hcr->setBrush(QBrush(greyFill));
        else Hcr->setBrush(Qt::NoBrush);
        if(!m.vertical) {
            const qreal s = kMarkSize;
            QPolygonF d;
            d << QPointF(m.x, m.y-s) << QPointF(m.x+s, m.y)
              << QPointF(m.x, m.y+s) << QPointF(m.x-s, m.y);
            Hcr->drawPolygon(d);
        } else {
            // △▽：上/下并联方位。底边贴在能量线上、尖朝插入侧（上＝尖朝上、
            // 下＝尖朝下）；两枚共底边上下对称，合看＝本体中央那枚菱形。没命中
            // 的一枚填浅灰（压在黑色竖杆上，空心轮廓只剩两根黑杆、看不清 ——
            // CODESYS 参考图里这枚也是实心的）
            const bool up = (m.state == SELECTED_ABOVE);
            QPolygonF t;
            t << QPointF(m.x-dHalf, m.y)
              << QPointF(m.x+dHalf, m.y)
              << QPointF(m.x, m.y + (up ? -dHalf : dHalf));
            Hcr->drawPolygon(t);
        }
    }
    Hcr->restore();
    if(m_cursorBad && m_wireCurPx.x() >= 0)
        DrawNoDropMark(Hcr, QPointF(m_wireCurPx.x(), m_wireCurPx.y()));
}

//-----------------------------------------------------------------------------
// 元件拖动观感（CODESYS 式）：源元件画粉色半透明底 + 虚线框（它还在原地，
// 松手才真的搬走）。不再牵灰色引导折线 —— 元件拉与线拉互斥，折线预览只属于
// 拉线手势（DrawWirePreview）；元件拖动时由插入点标记（◇▢△▽）指路。
//-----------------------------------------------------------------------------
void DrawWidget::DrawDragLeader(PainterPtr Hcr)
{
    if(!m_moveDrag || m_moveLeaf == nullptr) return;
    const QRectF r = LeafPixelRect(m_moveLeaf);
    if(r.isNull()) return;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    Hcr->setPen(QPen(QColor(206, 105, 158), 1.0, Qt::DashLine));
    Hcr->setBrush(QColor(232, 130, 180, 56));
    Hcr->drawRect(r);
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 左侧栏"新网络"落点（CODESYS 参考图）：拖元件到左侧栏时，在离光标最近的网络
// 分界处画一对 ⇩⇧（尖相对、夹住分界线）——"在上面或者下面新生成一个网格，把
// 当前的元件插入进去"。样式照参考图：浅灰填充 + 深色描边；网络数已达上限时
// 加画光标处 ⛔。
//-----------------------------------------------------------------------------
bool DrawWidget::NetDropAllowed() const
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    return cir != nullptr && cir->RungCount() < (MAX_RUNGS - 1);
}

qreal DrawWidget::NetBoundaryY(int beforeRung) const
{
    const int n = (int)m_rungHeaders.size();
    if(n <= 0) return Y_PADDING;
    const int b = qBound(0, beforeRung, n);
    if(b < n) {
        // 梯级 b 表头标题行上方那一行（表头之间的行距格）的中点＝它上方的分界
        return m_rungHeaders[b].nameRect.top() - FONT_HEIGHT/2 + 2;
    }
    // 末尾分界：最后一个网络体的底边再往下半行（[END] 前的呼吸格）
    return m_rungHeaders[n-1].endY + FONT_HEIGHT/2;
}

int DrawWidget::NetBoundaryForPoint(const QPoint &p) const
{
    const int n = (int)m_rungHeaders.size();
    if(n <= 0) return 0;
    int best = 0;
    qreal bestD = -1;
    for(int b = 0; b <= n; b++) {
        const qreal d = qAbs(NetBoundaryY(b) - qreal(p.y()));
        if(bestD < 0 || d < bestD) { bestD = d; best = b; }
    }
    return best;
}

void DrawWidget::DrawNetDropArrows(PainterPtr Hcr)
{
    if(!m_moveDrag || !m_netDropActive || m_netBeforeRung < 0) return;
    const qreal y = NetBoundaryY(m_netBeforeRung);
    const qreal x = X_PADDING - FONT_WIDTH - 8;   // 左侧栏中缝（母线左边）
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    // CODESYS 参考图（图片2 左侧栏网络分界）：浅灰填充 + 深色描边的"胖箭头"
    // —— 头是宽出柄一大截的带翼三角、柄是矩形，两枚尖相对夹住分界线，颜色
    // 不随状态变（对照参考图像素量得：填充 #D3D3D3、描边 #232323）。不能落
    // 是另一件事：光标处画 ⛔（见末尾）。
    Hcr->setPen(QPen(QColor(35, 35, 35), 1.6));
    Hcr->setBrush(QColor(211, 211, 211));
    // 上枚尖朝下（头在下、柄在上），下枚镜像 —— 即"在上面/下面新建网络"。
    const qreal hw = 13.5;  // 三角头半宽（约柄宽两倍，参考图比例）
    const qreal hh = 9.5;   // 三角头高
    const qreal bw = 6.8;   // 柄半宽
    const qreal bh = 8.5;   // 柄高
    const qreal gap = 7.0;  // 尖到分界线的空隙
    QPolygonF down, up;
    down << QPointF(x - bw, y - gap - hh - bh) << QPointF(x + bw, y - gap - hh - bh)
         << QPointF(x + bw, y - gap - hh)      << QPointF(x + hw, y - gap - hh)
         << QPointF(x, y - gap)
         << QPointF(x - hw, y - gap - hh)      << QPointF(x - bw, y - gap - hh);
    up   << QPointF(x - bw, y + gap + hh + bh) << QPointF(x + bw, y + gap + hh + bh)
         << QPointF(x + bw, y + gap + hh)      << QPointF(x + hw, y + gap + hh)
         << QPointF(x, y + gap)
         << QPointF(x - hw, y + gap + hh)      << QPointF(x - bw, y + gap + hh);
    Hcr->drawPolygon(down);
    Hcr->drawPolygon(up);
    Hcr->restore();
    if(!NetDropAllowed() && m_wireCurPx.x() >= 0)
        DrawNoDropMark(Hcr, QPointF(m_wireCurPx.x(), m_wireCurPx.y()));
}

//-----------------------------------------------------------------------------
// 连接点（CODESYS 式）：某一梯级里所有走线段"中点"的坐标集合 —— 走线登记表里
// 每条线段各出一枚，去重后即"可以起手拉线/落点的地方"，也是拖动元件时画菱形的
// 地方（CODESYS 把菱形画在两枚元件之间的走线中点，不是段端点）。
// 左母线一列除外：并联块贴母线时，它在母线处的复接竖线整条藏在母线里，中点会
// 凭空多出一枚菱形（"这里怎么有菱形"），而母线本身也不是"两枚元件之间的线"。
// 只取该梯级的行带（本梯级表头 top → 下一个已渲染表头 top）：元件拖动传悬停
// 梯级，拉线传源梯级 —— 控制点因此天然不跨梯级。
//-----------------------------------------------------------------------------
void DrawWidget::CollectConnectionPointsForRung(int rung, std::vector<QPointF> *out) const
{
    if(out == nullptr || rung < 0) return;
    int top = -1, bot = 1 << 30;
    for(size_t i = 0; i < m_rungHeaders.size(); i++) {
        if(m_rungHeaders[i].rung != rung) continue;
        top = m_rungHeaders[i].nameRect.top();
        if(i + 1 < m_rungHeaders.size())
            bot = m_rungHeaders[i+1].nameRect.top();
        break;
    }
    if(top < 0) return;

    // 单个候选入列。同一节点只留一枚（去重半径 12px：几何上差一字符的收尾差、
    // 半边接头也算同一处；行距 48px，纵向 12px 不会把相邻行并进来）。
    auto push = [&](qreal x, qreal y) {
        // 左母线上不出控制点：母线是通高实心条，压在上面的菱形既不指向任何一段
        // 可选的走线（并联块在母线处的复接竖线整条藏在母线里，它的中点会凭空
        // 多出一枚菱形），也不是"两枚元件之间那段线的中心"。
        if(x <= qreal(X_PADDING)) return;
        // 落在符号本体上的点不收集：触点竖杆/线圈弧与走线像素重合时按在那里
        // 起手，走的是"选元件"手势（WirePressHitAt 排除符号），菱形画了也永远
        // 点不中 ——用户说的"这里永远点不到"。剩下的才是真能起手的接点。
        int cgx = -1, cgy = -1;
        PosToGrid(QPoint(int(x), int(y)), &cgx, &cgy);
        if(cgx >= 0 && cgy >= 0 && OnLeafGlyphAt(cgx, cgy, QPointF(x, y))) return;
        for(const QPointF &p : *out)
            if(qAbs(p.x() - x) < 12.0 && qAbs(p.y() - y) < 12.0) return;
        out->push_back(QPointF(x, y));
    };

    // 连接点取"走线段的中心"，而不是段的两个端点。CODESYS 参考图里那枚菱形就
    // 画在两枚元件之间的走线中点上（左母线→首元件的引线上也有一枚）：端点落在
    // 元件引脚与单元格边界上，画在那里既挤在元件旁边，也不是"用户眼里那条线的
    // 中心"。段界（元件引脚、T 接点）把连通线切成若干可选段（见 WireSpanAt 的
    // 分段规则），于是每一段各自得一枚中心菱形 —— 与 CODESYS"一段一枚"一致。
    for(const auto &s : m_wireSpans) {
        if(s.y < top || s.y >= bot) continue;
        push((s.x0 + s.x1)/2.0, s.y);
    }
    for(const auto &v : m_wireSpansV) {
        const qreal midY = (v.y0 + v.y1)/2.0;
        if(midY < top || midY >= bot) continue;
        push(v.x, midY);
    }
}

void DrawWidget::CollectConnectionPoints(std::vector<QPointF> *out) const
{
    CollectConnectionPointsForRung(m_hoverRung, out);
}

//-----------------------------------------------------------------------------
// 落点吸附：p 附近（maxDist 像素内）最近的一枚控制点。只在本梯级里找 → 拉线
// 的控制点吸附天然"不跨梯级"，与模型层 WireConnectProbe 的 WIRE_CROSS_RUNG 一致。
//-----------------------------------------------------------------------------
bool DrawWidget::SnapToConnectionPoint(int rung, const QPointF &p, qreal maxDist,
                                       QPointF *out) const
{
    std::vector<QPointF> pts;
    CollectConnectionPointsForRung(rung, &pts);
    qreal best = maxDist;
    bool found = false;
    for(const QPointF &q : pts) {
        const qreal d = QLineF(q, p).length();
        if(d < best) { best = d; found = true; if(out != nullptr) *out = q; }
    }
    return found;
}

void DrawWidget::DrawConnectionPoints(PainterPtr Hcr)
{
    // 控制点在"按住/拖动元件"时出现（CODESYS 参考图"按住元件才会出现控制点"）：
    // 按住元件本体（m_pressOnElem）/元件拖动中，画悬停梯级的控制点。拉线拖动
    // 中**不画** —— 起手拉线后控制点就该收工，画面留给折线预览与落点反馈；
    // 空手悬停一律不画，仿真/监视不画。
    if(_control->IsSimulate() || _control->IsMonitor()) return;
    if(!m_moveDrag && !m_pressOnElem) return;
    const int rung = m_hoverRung;
    if(rung < 0) return;
    std::vector<QPointF> pts;
    CollectConnectionPointsForRung(rung, &pts);
    if(pts.empty()) return;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    for(const QPointF &p : pts) {
        const bool hit = m_connHover &&
            qAbs(p.x() - m_connHitPt.x()) < 0.5 && qAbs(p.y() - m_connHitPt.y()) < 0.5;
        const qreal s = hit ? 7.5 : 6.0;
        // CODESYS 参考图（图片2）：菱形是"浅灰填充 + 深色描边"的一枚实心块，
        // 精确压在线的中心；命中（落点吸附到它）那枚保持绿色实心，作吸附反馈。
        if(hit) {
            Hcr->setPen(QPen(QColor(30, 190, 90), 1.5));
            Hcr->setBrush(QColor(30, 190, 90));
        } else {
            Hcr->setPen(QPen(QColor(35, 35, 35), 1.4));
            Hcr->setBrush(QColor(211, 211, 211));
        }
        QPolygonF d;
        d << QPointF(p.x(), p.y()-s) << QPointF(p.x()+s, p.y())
          << QPointF(p.x(), p.y()+s) << QPointF(p.x()-s, p.y());
        Hcr->drawPolygon(d);
    }
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 光标状态：光标所在梯级（控制点菱形只画它的）+ 6px 内最近的一枚连接点
//（元件拖动中那枚画实心绿）。控制点只随拖动出现，空手悬停不点亮任何点；
// 状态没变就不重绘。
//-----------------------------------------------------------------------------
void DrawWidget::UpdateHoverState(const QPoint &contentPos, bool onCanvas)
{
    const bool on = onCanvas && contentPos.x() >= 0 && contentPos.y() >= 0;
    const QPoint newPx = on ? contentPos : QPoint(-1, -1);
    const int newRung = on ? RungAtPoint(contentPos) : -1;
    bool newHover = false;
    QPointF newPt;
    if(on && (m_moveDrag || m_pressOnElem)) {
        m_hoverRung = newRung;   // 先落到成员上：采集按它过滤行带
        std::vector<QPointF> pts;
        CollectConnectionPoints(&pts);
        qreal best = 6.0;
        for(const QPointF &p : pts) {
            const qreal d = QLineF(p, QPointF(contentPos)).length();
            if(d < best) { best = d; newHover = true; newPt = p; }
        }
    }
    if(newPx == m_hoverPx && newRung == m_hoverRung &&
       newHover == m_connHover && newPt == m_connHitPt)
        return;
    m_hoverPx = newPx;
    m_hoverRung = newRung;
    m_connHover = newHover;
    m_connHitPt = newPt;
    QWidget::repaint();   // 覆盖层：内容没变，离屏缓冲不作废
}

// 光标离开画布：连接点菱形与悬浮提示一起收工
void DrawWidget::leaveEvent(QEvent* event)
{
    if(m_hoverPx.x() >= 0 || m_connHover) {
        m_hoverPx = QPoint(-1, -1);
        m_hoverRung = -1;
        m_connHover = false;
        m_connHitPt = QPointF();
        QWidget::repaint();
    }
    QToolTip::hideText();
    QWidget::leaveEvent(event);
}

//-----------------------------------------------------------------------------
// 插入点刻线（CODESYS 风格）：选中元件的左/右缘导线上画一枚静态标记，
// 提示下一个插入命令（菜单/快捷键/拖放落地）将作用于此。位置直接取
// SelectedPxRect（内容行走时登记的选中像素框），不引入额外状态；
// 经典风格、仿真/监视、框选拉线手势进行中都不画。
//-----------------------------------------------------------------------------
void DrawWidget::DrawInsertCursor(PainterPtr Hcr)
{
    if(!EditorServices::IsLdCursorStyle() || LiveView()) return;
    if(m_rubberActive || m_wireWireMode || m_moveDrag) return;
    if(SelectedPxRect.isNull()) return;
    const ElemLeaf *sel = _control->GetCircuit()->GetSelected();
    if(sel == nullptr) return;
    const bool atLeft = sel->selectedState == SELECTED_LEFT;
    if(!atLeft && sel->selectedState != SELECTED_RIGHT) return;

    const QColor col(HighlightColours.selected);
    const qreal x = atLeft ? SelectedPxRect.left() : SelectedPxRect.right();
    const qreal midY = SelectedPxRect.top() + (POS_HEIGHT/2)*FONT_HEIGHT
                       - FONT_HEIGHT/4;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    Hcr->setPen(Qt::NoPen);
    Hcr->setBrush(col);
    // 竖刻线立在插入边界上，小三角指向插入点那一侧
    Hcr->fillRect(QRectF(x - 1.0, midY - 9.0, 2.0, 18.0), col);
    QPolygonF tri;
    tri << QPointF(x + (atLeft ? 2.0 : -2.0), midY - 5.0)
        << QPointF(x + (atLeft ? 2.0 : -2.0), midY + 5.0)
        << QPointF(x + (atLeft ? 7.0 : -7.0), midY);
    Hcr->drawPolygon(tri);
    Hcr->restore();
}

void DrawWidget::dropEvent(QDropEvent* event)
{
    EnsureAutoScroll(false);   // 拖放结束（受理与否都停）
    LdDropPayload payload;
    if(_control == nullptr || _control->IsSimulate() || _control->IsMonitor() ||
       !DecodeLdDrop(event->mimeData(), &payload)) {
        event->ignore();
        return;
    }
    const QPoint p = ToContent(event->position().toPoint());
    // 表头那一格不属于任何网络体（与 mousePressEvent 同一判据）：拒绝，免得
    // 把指令插到别处去
    if(p.x() < 0 || p.y() < 0 || RungHeaderAt(p, nullptr) >= 0) {
        event->ignore();
        return;
    }
    // 插入点优先（与拖动中的 ◇▢△▽ 预览同一套）：无效落点（⛔）不落地；
    // △▽（上/下并联腿）把幽灵叶直接挂成目标的并联支路 —— 与触发落地的
    // MainControl::DropLeafAsParallel 对得上；◇▢ 与没命中元件的情形仍走光标
    // 插入，MoveCursorMouseClick 的锚定几何就是 ProbeInsertSpot 复刻的那一套，
    // 预览说落哪就落哪。
    if(m_spotTarget != nullptr && !m_spotValid) {
        event->ignore();
        return;
    }
    if(m_spotTarget != nullptr && m_ghostLeaf != nullptr && m_ghostWhich > 0 &&
       (m_spotState == SELECTED_ABOVE || m_spotState == SELECTED_BELOW)) {
        _control->DropLeafAsParallel(m_spotTarget,
            m_spotState == SELECTED_ABOVE, m_ghostWhich, m_ghostLeaf);
        m_ghostLeaf = nullptr;   // 所有权已交给 MainControl（失败时它负责释放）
        m_ghostWhich = 0;
        m_ghostMnu = -1;         // 下次拖动重新填一枚草稿叶
        m_ghostOperand.clear();
        m_dropCell = QRect();
        ClearSpot();
        event->acceptProposedAction();
        QWidget::repaint();
        return;
    }
    // ◇▢（插到元件前/后）：预览选的元件与方位就是落地方位，直接按它设光标
    // 选中，不再走 MoveCursorMouseClick 的几何反推——同格点击在那边的
    // decideX/decideY 还会掺上下加权（近上下缘的点击会算成 ABOVE/BELOW 并联
    // 方位），与预览画出来的 ◇▢ 对不上。没命中插入点的情形才回落老路径。
    if(m_spotTarget != nullptr && m_spotValid && m_spotAnchorGx >= 0 &&
       (m_spotState == SELECTED_LEFT || m_spotState == SELECTED_RIGHT)) {
        _control->GetCircuit()->SelectElement(m_spotAnchorGx, m_spotAnchorGy,
            m_spotState);
    } else {
        _control->MoveCursorMouseClick(p.x(), p.y());
    }
    if(payload.insn) {
        _control->ProcessMenu(payload.code);
    } else {
        // 变量表拖进来的操作数：落点插常开触点（末端落线圈），名字一次写进去
        const QByteArray operand = payload.operand.toUtf8();
        _control->DropOperandAtCursor(operand.constData());
    }
    if(!m_dropCell.isEmpty())
        m_dropCell = QRect();   // 落点预览收工（下面的 repaint 一并刷掉）
    ClearGhost();
    ClearSpot();
    event->acceptProposedAction();
    QWidget::repaint();
}

void DrawWidget::NormText(PainterPtr Hcr)
{
    UiPort::SetTextColorQ(Hcr, /*_control->IsSimulate() ? HighlightColours.simOff :*/
                                               HighlightColours.def);
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
}

void DrawWidget::EmphText(PainterPtr Hcr)
{
    UiPort::SetTextColorQ(Hcr, LiveView() ? HighlightColours.simOn :
                                            HighlightColours.selected);
    UiPort::SelectObjectQ(Hcr, FixedWidthFontBold);
}

void DrawWidget::NameText(PainterPtr Hcr,bool powered)
{
    if(!ThisHighlighted) {
        if(LiveView()){
            if(!powered)
                UiPort::SetTextColorQ(Hcr, HighlightColours.name);
        }else{
            UiPort::SetTextColorQ(Hcr, HighlightColours.name);
        }
    }
}
void DrawWidget::BodyText(PainterPtr Hcr,bool powered)
{
    if(!ThisHighlighted) {
        if(LiveView()){
            if(!powered)
                UiPort::SetTextColorQ(Hcr, HighlightColours.def);
        }else{
            UiPort::SetTextColorQ(Hcr, HighlightColours.def);
        }
    }
}

void DrawWidget::PoweredText(PainterPtr Hcr, BOOL powered)
{
    if(LiveView()) {
        if(powered)
            EmphText(Hcr);
        else
            NormText(Hcr);
    }
}

//-----------------------------------------------------------------------------
// Count the length of a string, in characters. Nonstandard because the
// string may contain special characters to indicate formatting (syntax
// highlighting).
//-----------------------------------------------------------------------------
static int FormattedStrlen(const char *str)
{
    int l = 0;
    while(*str) {
        if(*str > 10) {
            if ((*str & 0xc0) != 0x80)
                l++;
        }
        str++;
    }
    return l;
}
static int GetUtf8LetterNumber(const char *s)
{
    int i = 0, j = 0;
    while (s[i]){
        if ((s[i] & 0xc0) != 0x80) j++;
        i++;
    }
    return j;
}
void DrawWidget::DrawComments(PainterPtr Hcr, int cx, int cy, char *str, BOOL powered,
                              int nameYOffset)
{
    PoweredText(Hcr, powered);
    auto s=_control->GetSimulate();
    if(s!=nullptr){
        auto disp=s->GetName(str);
        std::string comm;
        comm+='\x03';
        comm+=disp;
        int extra = POS_WIDTH - GetUtf8LetterNumber(disp);
        DrawChars(Hcr, cx + (extra/2), cy + (POS_HEIGHT) - 1, comm.c_str(), powered,
                  nameYOffset);
    }
}
//-----------------------------------------------------------------------------
// Draw a string, centred in the space of a single position, with spaces on
// the left and right. Draws on the upper line of the position.
//-----------------------------------------------------------------------------
void DrawWidget::CenterWithSpaces(PainterPtr Hcr, int cx, int cy, char *str, BOOL powered,
                                  BOOL isName, int nameYOffset)
{
    int extra = POS_WIDTH - FormattedStrlen(str);
    PoweredText(Hcr, powered);
    if(isName)
        NameText(Hcr,powered);
    DrawChars(Hcr, cx + (extra/2), cy + (POS_HEIGHT/2) - 1, str, powered,
              isName ? nameYOffset : 0);
    if(isName){
        DrawComments(Hcr,cx,cy,str,powered, nameYOffset);
    }
    if(isName)
        BodyText(Hcr,powered);
    // 未声明变量：名字底下画一道红色波浪线（画在文字之后，免得被后继元件的
    // 导线压住）。str 里可能带 \x01..\x03 这类格式控制字节，宽度与判定都按
    // FormattedStrlen 的口径（跳过控制字节、UTF-8 按字符计）。
    if(isName)
        DrawUndeclaredUnderline(Hcr, cx + (extra/2), cy + (POS_HEIGHT/2) - 1, str,
                                nameYOffset);
}

// 操作数名底下那道红色波浪线。画布是自绘的字符栅格，没有 QTextCharFormat
// 可用，只能按字符宽度把名字的像素矩形算出来再手绘正弦。
void DrawWidget::DrawUndeclaredUnderline(PainterPtr Hcr, int cx, int cy, const char *str,
                                         int yPxOffset)
{
    if(m_undeclared.isEmpty() || str == nullptr) return;
    if(!IsUndeclaredName(str)) return;

    const int cells = FormattedStrlen(str);
    if(cells <= 0) return;
    // 名字只画在本元件这一格里；比一格宽时按本格裁掉（超宽名字的其余部分
    // 由调用处的截断绘制负责）
    const int shown = qMin(cells, POS_WIDTH);
    const qreal x0 = cx*FONT_WIDTH + X_PADDING;
    const qreal x1 = (cx + shown)*FONT_WIDTH + X_PADDING;
    // 名字画在 (POS_HEIGHT/2 - 1) 那一行，波浪线压在该行底沿之下
    const qreal y = (cy + 1)*FONT_HEIGHT + Y_PADDING - 1.0 + yPxOffset;
    const qreal w = x1 - x0;
    if(w <= 0) return;

    Hcr->setRenderHint(QPainter::Antialiasing, true);
    // 波浪线颜色走配色表（编辑器"未声明变量"角色可覆盖；独立使用时由
    // SetSyntaxHighlightingColours 填内置兜底值）
    Hcr->setPen(QPen(QColor(HighlightColours.errText), 1.4));
    QPainterPath path;
    const qreal amp = 1.0, period = 4.0;   // 4px 一个波，读得清又不像省略号
    for(int px = 0; px <= int(w); ++px) {
        const qreal py = y + qSin(qreal(px) * 2.0 * M_PI / period) * amp;
        if(px == 0) path.moveTo(x0, py);
        else path.lineTo(x0 + px, py);
    }
    Hcr->drawPath(path);
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    Hcr->setPen(QPen(HighlightColours.def));   // 交回走线笔
}

bool DrawWidget::IsUndeclaredName(const char *name) const
{
    if(m_undeclared.isEmpty() || name == nullptr || name[0] == '\0') return false;
    return m_undeclared.contains(QString::fromLatin1(name).toLower());
}

void DrawWidget::SetUndeclaredNames(const QSet<QString> &lowerNames)
{
    if(m_undeclared == lowerNames) return;   // 名单没变就别作废整幅缓冲
    m_undeclared = lowerNames;
    MarkContentDirty();
}

bool DrawWidget::IsDarkCanvas() const
{
    return QColor(HighlightColours.bg).lightness() < 128;
}

//-----------------------------------------------------------------------------
// Like CenterWithWires, but for an arbitrary width position (e.g. for ADD
// and SUB, which are double-width).
//-----------------------------------------------------------------------------
void DrawWidget::CenterWithWiresWidth(PainterPtr Hcr, int cx, int cy,const char *str,
                                      BOOL before, BOOL after, int totalWidth,
                                      qreal offset)
{
    int extra = totalWidth - FormattedStrlen(str);

    PoweredText(Hcr, after);
    DrawChars(Hcr, cx + (extra/2), cy + (POS_HEIGHT/2), str, after);

    PoweredText(Hcr, before);

    int i=extra/2;
    DrawLineF(Hcr,cx-1,cy + (POS_HEIGHT/2),cx+i-offset,cy + (POS_HEIGHT/2));

    PoweredText(Hcr, after);

    int f=FormattedStrlen(str)+(extra/2);
    int l=totalWidth;

    DrawLineF(Hcr,cx+f-1+offset,cy + (POS_HEIGHT/2),cx+l-1,cy + (POS_HEIGHT/2));
}

//-----------------------------------------------------------------------------
// Draw a string, centred in the space of a single position, with en dashes on
// the left and right coloured according to the powered state. Draws on the
// middle line.
//-----------------------------------------------------------------------------
void DrawWidget::CenterWithWires(PainterPtr Hcr, int cx, int cy, const char *str,
                                 BOOL before, BOOL after, qreal offset)
{
    CenterWithWiresWidth(Hcr, cx, cy, str, before, after, POS_WIDTH, offset);
}

//-----------------------------------------------------------------------------
// Draw an end of line element (coil, RES, MOV, etc.). Special things about
// an end of line element: we must right-justify it.
//-----------------------------------------------------------------------------
BOOL DrawWidget::DrawEndOfLine(PainterPtr Hcr, int which, ElemLeaf *leaf,
                               int *cx, int *cy, BOOL poweredBefore)
{
    int cx0 = *cx, cy0 = *cy;

    BOOL poweredAfter = leaf->poweredAfter;
    BOOL sim=_control->IsSimulate();
    auto c=_control->GetCircuit();
    auto DisplayMatrix=c->GetDisplayMatrix();
    auto DisplayMatrixWhich=c->GetDisplayMatrixWhich();
    int thisWidth;
    switch(which) {
    case ELEM_ADD:
    case ELEM_SUB:
    case ELEM_MUL:
    case ELEM_DIV:
    case ELEM_SHL:
    case ELEM_SHR:
    case ELEM_ROL:
    case ELEM_ROR:
    case ELEM_AND:
    case ELEM_OR:
    case ELEM_XOR:
    case ELEM_NOT:
    case ELEM_NEG:
    case ELEM_MOD:
        thisWidth = 2;
        break;

    default:
        thisWidth = 1;
        break;
    }

    NormText(Hcr);
    PoweredText(Hcr, poweredBefore);
    while(*cx < (ColsAvailable-thisWidth)*POS_WIDTH) {
        int gx = *cx/POS_WIDTH;
        int gy = *cy/POS_HEIGHT;

        if(CheckBoundsUndoIfFails(gx, gy))
            return FALSEQ;

        if(DM_OUT_OF_BOUNDS(gx, gy)) {
            ReportRungTooWideOnce(gx, gy);
            return FALSEQ;
        }
        DisplayMatrix[gx][gy] = c->GetDisplayMatrixFiller();
        DisplayMatrixWhich[gx][gy] = ELEM_PADDING;

        //        int i;
        //        for(i = 0; i < POS_WIDTH; i++) {
        //            DrawChars(Hcr, *cx + i, *cy + (POS_HEIGHT/2), "-");
        //        }
        // 填充格走线：右端收到本格末字符（*cx+POS_WIDTH-1）。此前画到
        // *cx+POS_WIDTH（越出 1 字符）：与后继元件左引线起点（c-1 = 本格末字符）
        // 差 8px 不重合，连接点去重不拢，节点菱形成对出现（"这里有两个"）。
        DrawLine(Hcr,*cx-1,*cy + (POS_HEIGHT/2),*cx+POS_WIDTH-1,*cy + (POS_HEIGHT/2));
        *cx += POS_WIDTH;
        cx0 += POS_WIDTH;
    }

    // 选线期间元件选中态整体让位：一次只留一条高亮（走线）。插入锚点（光标）
    // 已被 CursorFollowSample 跟到选中线上，只是元件高亮照旧不画 —— 见
    // DrawWidget::mouseReleaseEvent 的导线点选分支。
    if(!sim && !HasWireSelection() &&
       (leaf == c->GetSelected() || c->IsMultiSelected(leaf))) {
        EmphText(Hcr);
        ThisHighlighted = TRUEQ;
    } else {
        ThisHighlighted = FALSEQ;
    }
    auto simulate=_control->GetSimulate();
    switch(which) {
    case ELEM_CTC: {
        char buf[256];
        ElemCounter *c = &leaf->d.counter;
        SWORD max=0;
        if(IntUtil::IsNumber(c->max)){
            max=IntUtil::CheckMakeNumber(c->max);
        }else{
            max=simulate->GetSimulationVariable(c->name);
        }
        sprintf(buf, "{\x01""CTC\x02 0:%d}", max);

        CenterWithSpaces(Hcr, *cx, *cy, c->name, poweredAfter, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, buf, poweredBefore, poweredAfter);
        break;
    }
    case ELEM_RES: {
        ElemReset *r = &leaf->d.reset;
        CenterWithSpaces(Hcr, *cx, *cy, r->name, poweredAfter, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, "{RES}", poweredBefore, poweredAfter);
        break;
    }
    case ELEM_MOVE: {
        char top[256];
        char bot[256];
        ElemMove *m = &leaf->d.move;
        const char* src = m->src;
        if(strlen(m->dest) > (POS_WIDTH - 9))
        {
            CenterWithWires(Hcr, *cx, *cy, TOO_LONG, poweredBefore,
                            poweredAfter);
            break;
        }
        else if(strlen(m->src) > (POS_WIDTH - 9))
        {
            src="*";
        }

        strcpy(top, "{            }");
        memcpy(top+1, m->dest, strlen(m->dest));
        top[strlen(m->dest) + 3] = ':';
        top[strlen(m->dest) + 4] = '=';

        strcpy(bot, "{         \x01MOV\x02}");
        memcpy(bot+2, src, strlen(src));

        CenterWithSpaces(Hcr, *cx, *cy, top, poweredAfter, FALSEQ);
        CenterWithWires(Hcr, *cx, *cy, bot, poweredBefore, poweredAfter);
        DrawComments(Hcr,*cx,*cy,m->dest,poweredAfter);
        break;
    }
    case ELEM_SHIFT_REGISTER: {
        char bot[MAX_NAME_LEN+20];
        memset(bot, ' ', sizeof(bot));
        bot[0] = '{';
        sprintf(bot+2, "%s0..%d", leaf->d.shiftRegister.name,
                leaf->d.shiftRegister.stages-1);
        bot[strlen(bot)] = ' ';
        bot[13] = '}';
        bot[14] = '\0';
        CenterWithSpaces(Hcr, *cx, *cy, Lang::Tr("{\x01SHIFT REG\x02   }"),
                         poweredAfter, FALSEQ);
        CenterWithWires(Hcr, *cx, *cy, bot, poweredBefore, poweredAfter);
        break;
    }
    case ELEM_LOOK_UP_TABLE: {
        char top[MAX_NAME_LEN+20], bot[MAX_NAME_LEN+20];
        char *dest, *index, *str;
        dest = leaf->d.lookUpTable.dest;
        index = leaf->d.lookUpTable.index;
        str = Lang::Tr("LUT");
        memset(top, ' ', sizeof(top));
        top[0] = '{';
        sprintf(top+2, "%s :=", dest);
        top[strlen(top)] = ' ';
        top[13] = '}';
        top[14] = '\0';
        CenterWithSpaces(Hcr, *cx, *cy, top, poweredAfter, FALSEQ);
        memset(bot, ' ', sizeof(bot));
        bot[0] = '{';
        sprintf(bot+2, " %s[%s]", str, index);
        bot[strlen(bot)] = ' ';
        bot[13] = '}';
        bot[14] = '\0';
        CenterWithWires(Hcr, *cx, *cy, bot, poweredBefore, poweredAfter);
        break;
    }
    case ELEM_COIL: {
        char buf[4];
        ElemCoil *c = &leaf->d.coil;
        BOOL pw = leaf->poweredAfter;
        buf[0] = '(';
        if(c->negated) {
            buf[1] = '/';
        } else if(c->setOnly) {
            buf[1] = 'S';
        } else if(c->resetOnly) {
            buf[1] = 'R';
        } else if(c->rising) {
            buf[1] = 'P';   // IEC 61131-3 §9 的 -(P)-
        } else if(c->falling) {
            buf[1] = 'N';   // -(N)-
        } else {
            buf[1] = ' ';
        }
        buf[2] = ')';
        buf[3] = '\0';

        CenterWithSpaces(Hcr, *cx, *cy, c->name, pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, buf, pw, pw);
        break;
    }
    case ELEM_JMP: {
        // 跳转线圈：名称在上，符号 ">>"（信捷的 JMP 样式）
        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, leaf->d.jmp.name, pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, "(>>)", pw, pw);
        break;
    }
    case ELEM_LBL: {
        // 标签：名称在上，"LBL" 标记在下（不画线圈弧，只占位登记）
        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, leaf->d.jmp.name, pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, "--o--", pw, pw);
        break;
    }
    case ELEM_RET: {
        // 返回线圈：符号 "RET"
        BOOL pw = leaf->poweredAfter;
        CenterWithWires(Hcr, *cx, *cy, "(RET)", pw, pw);
        break;
    }
    case ELEM_ADD:
    case ELEM_SUB:
    case ELEM_MUL:
    case ELEM_DIV:
    case ELEM_AND:
    case ELEM_OR:
    case ELEM_XOR:
    case ELEM_NOT:
    case ELEM_SHL:
    case ELEM_SHR:
    case ELEM_ROR:
    case ELEM_ROL:
    case ELEM_MOD:
    case ELEM_NEG: {
        char top[POS_WIDTH*2-3+2];
        char bot[POS_WIDTH*2-3];

        memset(top, ' ', sizeof(top)-1);
        top[0] = '{';

        memset(bot, ' ', sizeof(bot)-1);
        bot[0] = '{';

        int lt = 1;
        if(which == ELEM_ADD) {
            memcpy(top+lt, "\x01""ADD\x02", 5);
        } else if(which == ELEM_SUB) {
            memcpy(top+lt, "\x01SUB\x02", 5);
        } else if(which == ELEM_MUL) {
            memcpy(top+lt, "\x01MUL\x02", 5);
        } else if(which == ELEM_DIV) {
            memcpy(top+lt, "\x01""DIV\x02", 5);
        } else if(which == ELEM_AND) {
            memcpy(top+lt, "\x01""AND\x02", 5);
        } else if(which == ELEM_OR) {
            memcpy(top+lt, "\x01""OR \x02", 5);
        } else if(which == ELEM_XOR) {
            memcpy(top+lt, "\x01""XOR\x02", 5);
        } else if(which == ELEM_NOT) {
            memcpy(top+lt, "\x01""NOT\x02", 5);
        } else if(which == ELEM_NEG) {
            memcpy(top+lt, "\x01""NEG\x02", 5);
        } else if(which == ELEM_MOD) {
            memcpy(top+lt, "\x01""MOD\x02", 5);
        } else if(which == ELEM_SHL) {
            memcpy(top+lt, "\x01""SHL\x02", 5);
        } else if(which == ELEM_SHR) {
            memcpy(top+lt, "\x01""SHR\x02", 5);
        } else if(which == ELEM_ROL) {
            memcpy(top+lt, "\x01""ROL\x02", 5);
        } else if(which == ELEM_ROR) {
            memcpy(top+lt, "\x01""ROR\x02", 5);
        } else oops();

        lt += 7;
        memcpy(top+lt, leaf->d.math.dest, strlen(leaf->d.math.dest));
        lt += strlen(leaf->d.math.dest) + 2;
        top[lt++] = ':';
        top[lt++] = '=';

        int lb = 2;
        memcpy(bot+lb, leaf->d.math.op1, strlen(leaf->d.math.op1));
        lb += strlen(leaf->d.math.op1) + 1;
        if(which == ELEM_ADD) {
            bot[lb++] = '+';
        } else if(which == ELEM_SUB) {
            bot[lb++] = '-';
        } else if(which == ELEM_MUL) {
            bot[lb++] = '*';
        } else if(which == ELEM_DIV) {
            bot[lb++] = '/';
        } else if(which == ELEM_AND) {
            bot[lb++] = '&';
        } else if(which == ELEM_OR) {
            bot[lb++] = '|';
        } else if(which == ELEM_XOR) {
            bot[lb++] = '^';
        }else if(which == ELEM_MOD) {
            bot[lb++] = '%';
        }else if(which == ELEM_NOT) {
            bot[lb++] = '!';
        }else if(which == ELEM_NEG) {
            bot[lb++] = '~';
        }else if(which == ELEM_SHL) {
            bot[lb++] = '<';
            bot[lb++] = '<';
        }else if(which == ELEM_SHR) {
            bot[lb++] = '>';
            bot[lb++] = '>';
        }else if(which == ELEM_ROL) {
            bot[lb++] = '<';
            bot[lb++] = '<';
            bot[lb++] = '<';
        }else if(which == ELEM_ROR) {
            bot[lb++] = '>';
            bot[lb++] = '>';
            bot[lb++] = '>';
        }else oops();
        lb++;
        memcpy(bot+lb, leaf->d.math.op2, strlen(leaf->d.math.op2));
        lb += strlen(leaf->d.math.op2);

        int l = max(lb, lt - 2);
        top[l+2] = '}'; top[l+3] = '\0';
        bot[l] = '}'; bot[l+1] = '\0';

        int extra = 2*POS_WIDTH - FormattedStrlen(top);
        PoweredText(Hcr, poweredAfter);
        DrawChars(Hcr, *cx + (extra/2), *cy + (POS_HEIGHT/2) - 1, top, poweredAfter);
        CenterWithWiresWidth(Hcr, *cx, *cy, bot, poweredBefore,
                             poweredAfter, 2*POS_WIDTH);
        DrawComments(Hcr,*cx + (extra/2),*cy,leaf->d.math.dest,poweredAfter);
        *cx += POS_WIDTH;

        break;
    }
    default:
        oops();
        break;
    }

    *cx += POS_WIDTH;

    return poweredAfter;
}

//-----------------------------------------------------------------------------
// "隐藏默认参数"的显示层过滤：剔除实参为空的形参行（$wf_ 喂养线对算有实参），
// 留空走缺省的形参不占行。只在 hideUnused 开着时生效；StCallPins 的所有消费方
// （InsnBoxRows/Cols、DrawInsnBox、喂养对齐）都从它取表，行对齐又按形参名查
//（StCallWfPinRow），所以过滤后行号变化是自洽的。代码生成读 mapping，不受影响。
//-----------------------------------------------------------------------------
static void FilterStCallPins(const ElemStCall *v,
    QList<QPair<QString, QString>> &ins, QList<QPair<QString, QString>> &outs)
{
    if(!v->hideUnused) return;
    ins.erase(std::remove_if(ins.begin(), ins.end(),
        [](const QPair<QString, QString> &p) { return p.second.isEmpty(); }), ins.end());
    outs.erase(std::remove_if(outs.begin(), outs.end(),
        [](const QPair<QString, QString> &p) { return p.second.isEmpty(); }), outs.end());
}

//-----------------------------------------------------------------------------
// ST_CALL（CODESYS 风格方块）的引脚表：形参名 + 映射实参。形参表取自
// EditorServices 注入的 ST 目录；目录缺失时退化为 mapping 里的映射对
//（全部视为输入引脚）。
//-----------------------------------------------------------------------------
void DrawWidget::StCallPins(ElemLeaf *leaf,
    QList<QPair<QString, QString>> &ins, QList<QPair<QString, QString>> &outs)
{
    ElemStCall *v = &leaf->d.stCall;

    QList<QPair<QString, QString>> acts;
    QString mapping = QString::fromUtf8(v->mapping);
    for(const QString &pair : mapping.split(',')) {
        int eq = pair.indexOf('=');
        if(eq > 0) {
            acts.append({pair.left(eq).trimmed(), pair.mid(eq + 1).trimmed()});
        }
    }
    auto findAct = [&acts](const QString &name) {
        for(const auto &a : acts)
            if(a.first == name) return a.second;
        return QString();
    };

    QString pou = QString::fromUtf8(v->pou);
    const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
    for(const StCallPouInfo &info : cat) {
        if(info.name != pou) continue;
        for(const QString &p : info.inputs)
            ins.append({p, findAct(p)});
        for(const QString &p : info.outputs)
            outs.append({p, findAct(p)});
        // 目录项的引脚表为空（老编辑器只填了 params）而元件上有映射：退回按
        // mapping 画，别把方块画成"一个引脚都没有"——那样行 0 的能量进线也
        // 不画，走线看着就是断的。
        if(ins.isEmpty() && outs.isEmpty() && info.inOuts.isEmpty() && !acts.isEmpty())
            break;
        // VAR_IN_OUT：追加为左右同名行（CODESYS 双侧引脚），不破坏
        // 行 0 能量引脚的既有对齐
        const int base = (std::max)(ins.size(), outs.size());
        for(int k = 0; k < info.inOuts.count(); k++) {
            const QString &p = info.inOuts[k];
            const QPair<QString,QString> pin{p, findAct(p)};
            while(ins.size() < base + k) ins.append(QPair<QString,QString>{"", ""});
            while(outs.size() < base + k) outs.append(QPair<QString,QString>{"", ""});
            ins.append(pin);
            outs.append(pin);
        }
        FilterStCallPins(v, ins, outs);
        return;
    }

    for(const auto &a : acts)
        ins.append({a.first, a.second});
    FilterStCallPins(v, ins, outs);
}

//-----------------------------------------------------------------------------
// 方块指令的规格：类型名 / 实例名 / 引脚表（形参 + 实参）。实参为空时引脚行
// 只显示形参。定时器/计数器/ST_CALL 为功能块样式：实例名显示在框上方，能量
// 引脚为 IN/CU/CD 与 Q；比较/运算/传送等为函数样式：无实例名，能量引脚为
// EN/ENO，参数引脚 IN1/IN2/OUT。非方块元素返回 false。
//-----------------------------------------------------------------------------
bool DrawWidget::InsnBoxSpec(int which, ElemLeaf *leaf, QString *type, QString *instance,
    QList<QPair<QString, QString>> &ins, QList<QPair<QString, QString>> &outs)
{
    *instance = QString();
    switch(which) {
    case ELEM_ST_CALL:
        *type = QString::fromUtf8(leaf->d.stCall.pou);
        *instance = QString::fromUtf8(leaf->d.stCall.instance);
        StCallPins(leaf, ins, outs);
        return true;

    case ELEM_TON:
    case ELEM_TOF:
    case ELEM_RTO: {
        ElemTimer *t = &leaf->d.timer;
        *type = (which == ELEM_TON) ? "TON" : (which == ELEM_TOF) ? "TOF" : "RTO";
        *instance = QString::fromUtf8(t->name);
        // PT 按**标准时间格式**画：字面量与变量名原样，旧式裸数字（微秒）换算成
        // T#… 再画。原来把裸数字当毫秒、>=1000 就画成 "%.3f s"（存的是微秒，
        // 4000µs 画成 "4.000 s"）—— 既差 1000 倍，写法也与 CODESYS 不一致。
        QString pt;
        {
            long long ptUs = 0;
            const LdTime::Kind ptk = LdTime::Resolve(t->delay, &ptUs, nullptr);
            if(ptk == LdTime::Kind::BareNumber)
                pt = QString::fromStdString(LdTime::Text(ptUs));
            else
                pt = QString::fromUtf8(t->delay);   // 字面量 / 变量名 / 写错的文本
        }
        ins.append({ "IN", QString() });
        ins.append({ "PT", pt });
        outs.append({ "Q", QString() });
        outs.append({ "ET", QString() });
        return true;
    }

    case ELEM_CTU:
    case ELEM_CTD:
    case ELEM_CTC: {
        ElemCounter *c = &leaf->d.counter;
        *type = (which == ELEM_CTU) ? "CTU" : (which == ELEM_CTD) ? "CTD" : "CTC";
        *instance = QString::fromUtf8(c->name);
        QString pv = IntUtil::IsNumber(c->max)
            ? QString::number(IntUtil::CheckMakeNumber(c->max))
            : QString::fromUtf8(c->max);
        ins.append({ (which == ELEM_CTD) ? "CD" : "CU", QString() });
        ins.append({ "PV", pv });
        outs.append({ "Q", QString() });
        outs.append({ "CV", QString() });
        return true;
    }

    case ELEM_EQU:
    case ELEM_NEQ:
    case ELEM_GRT:
    case ELEM_GEQ:
    case ELEM_LES:
    case ELEM_LEQ: {
        *type = (which == ELEM_EQU) ? "EQU" : (which == ELEM_NEQ) ? "NEQ"
              : (which == ELEM_GRT) ? "GRT" : (which == ELEM_GEQ) ? "GEQ"
              : (which == ELEM_LES) ? "LES" : "LEQ";
        ins.append({ leaf->d.cmp.noEN ? "" : "EN", QString() });
        ins.append({ "IN1", QString::fromUtf8(leaf->d.cmp.op1) });
        ins.append({ "IN2", QString::fromUtf8(leaf->d.cmp.op2) });
        // ENO 引脚保留但**不带实参小方块**：ENO 就是本框的能量出线（$rung_top），
        // 没有独立的可落地存储位（见 ldmicro.h 的 ElemMove 上方说明）。
        outs.append({ leaf->d.cmp.noEN ? "" : "ENO", QString() });
        return true;
    }

    case ELEM_ADD:
    case ELEM_SUB:
    case ELEM_MUL:
    case ELEM_DIV:
    case ELEM_MOD:
    case ELEM_SHL:
    case ELEM_SHR:
    case ELEM_ROL:
    case ELEM_ROR:
    case ELEM_AND:
    case ELEM_OR:
    case ELEM_XOR:
    case ELEM_NOT:
    case ELEM_NEG: {
        *type = (which == ELEM_ADD) ? "ADD" : (which == ELEM_SUB) ? "SUB"
              : (which == ELEM_MUL) ? "MUL" : (which == ELEM_DIV) ? "DIV"
              : (which == ELEM_MOD) ? "MOD" : (which == ELEM_SHL) ? "SHL"
              : (which == ELEM_SHR) ? "SHR" : (which == ELEM_ROL) ? "ROL"
              : (which == ELEM_ROR) ? "ROR" : (which == ELEM_AND) ? "AND"
              : (which == ELEM_OR)  ? "OR"  : (which == ELEM_XOR) ? "XOR"
              : (which == ELEM_NOT) ? "NOT" : "NEG";
        ins.append({ leaf->d.math.noEN ? "" : "EN", QString() });
        ins.append({ "IN1", QString::fromUtf8(leaf->d.math.op1) });
        ins.append({ "IN2", QString::fromUtf8(leaf->d.math.op2) });
        outs.append({ leaf->d.math.noEN ? "" : "ENO", QString() });
        outs.append({ "OUT", QString::fromUtf8(leaf->d.math.dest) });
        return true;
    }

    case ELEM_RS:
        // RS 复位优先触发器。EN/ENO 是 CODESYS 式的可选修饰符，两种摆法：
        //  · 带 EN/ENO：行 0 = EN 入 / ENO 出，SET、RESET 在下面两行；
        //  · 不带（noEN）：EN/ENO 那一行整个消失，第一个 BOOL 输入 SET 顶到
        //    行 0 = 梯级线上（梯级线直接接进 SET，SET 不再有自己的实参方块），
        //    Q 落在同一行、把梯级线带向右方，类型名改画到框体上方。
        //    产码同源：此时 SET 就是入线能量（见 intcode.cpp 的 ELEM_RS）。
        *type = "RS";
        if(!leaf->d.rs.noEN)
            ins.append({ "EN", QString() });
        ins.append({ "SET", QString::fromUtf8(leaf->d.rs.set) });
        ins.append({ "RESET", QString::fromUtf8(leaf->d.rs.reset) });
        if(!leaf->d.rs.noEN)
            outs.append({ "ENO", QString() });
        outs.append({ "Q", QString::fromUtf8(leaf->d.rs.q) });
        return true;

    case ELEM_MOVE:
        *type = "MOVE";
        ins.append({ leaf->d.move.noEN ? "" : "EN", QString() });
        ins.append({ "IN", QString::fromUtf8(leaf->d.move.src) });
        outs.append({ leaf->d.move.noEN ? "" : "ENO", QString() });
        outs.append({ "OUT", QString::fromUtf8(leaf->d.move.dest) });
        return true;

    case ELEM_RES:
        *type = "RES";
        ins.append({ leaf->d.reset.noEN ? "" : "EN", QString() });
        ins.append({ "VAR", QString::fromUtf8(leaf->d.reset.name) });
        outs.append({ leaf->d.reset.noEN ? "" : "ENO", QString() });
        return true;

    case ELEM_SHIFT_REGISTER: {
        ElemShiftRegister *sr = &leaf->d.shiftRegister;
        *type = "SHIFT";
        ins.append({ "EN", QString() });
        ins.append({ "REG", QString("%1[0..%2]").arg(QString::fromUtf8(sr->name))
                                                     .arg(sr->stages - 1) });
        outs.append({ "ENO", QString() });
        return true;
    }

    case ELEM_LOOK_UP_TABLE:
        *type = "LUT";
        ins.append({ leaf->d.lookUpTable.noEN ? "" : "EN", QString() });
        ins.append({ "IDX", QString::fromUtf8(leaf->d.lookUpTable.index) });
        outs.append({ leaf->d.lookUpTable.noEN ? "" : "ENO", QString() });
        outs.append({ "OUT", QString::fromUtf8(leaf->d.lookUpTable.dest) });
        return true;

    case ELEM_RANGE: {
        ElemRange *r = &leaf->d.range;
        QString in = QString::fromUtf8(r->op);
        QString base = QString::fromUtf8(r->base);
        if(!base.isEmpty() && base != "0") in += " - " + base;
        *type = "RANGE";
        ins.append({ r->noEN ? "" : "EN", QString() });
        ins.append({ "IN", in });
        ins.append({ "RNG", QString("%1~%2").arg(QString::fromUtf8(r->min))
                                            .arg(QString::fromUtf8(r->max)) });
        outs.append({ r->noEN ? "" : "ENO", QString() });
        return true;
    }

    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP: {
        *type = (which == ELEM_SERVO_MOVE)  ? "SERVO_MOVE"
              : (which == ELEM_SERVO_HOME)  ? "SERVO_HOME"
              : (which == ELEM_SERVO_ENABLE)? "SERVO_ENABLE"
              : (which == ELEM_SERVO_JOG)   ? "SERVO_JOG" : "SERVO_STOP";
        ElemServo *v = &leaf->d.servo;
        ins.append({ "EN", QString() });
        ins.append({ "AX", QString::fromUtf8(v->axis) });
        if(which == ELEM_SERVO_MOVE) {
            ins.append({ "P", QString::fromUtf8(v->position) });
            ins.append({ "V", QString::fromUtf8(v->speed) });
            ins.append({ "A", QString::fromUtf8(v->acc) });
            ins.append({ "D", QString::fromUtf8(v->dec) });
            ins.append({ "ABS", QString::fromUtf8(v->abs) });
        } else if(which == ELEM_SERVO_JOG) {
            ins.append({ "V", QString::fromUtf8(v->speed) });
            ins.append({ "A", QString::fromUtf8(v->acc) });
            ins.append({ "D", QString::fromUtf8(v->dec) });
        } else if(which == ELEM_SERVO_ENABLE) {
            ins.append({ "STATE", QString::fromUtf8(v->abs) });
        }
        outs.append({ "ENO", QString() });
        return true;
    }

    default:
        return false;
    }
}

//-----------------------------------------------------------------------------
// 方块占用的梯级行数 = 实例行(有实例名时) + max(入,出) 引脚行；非方块为 0
//-----------------------------------------------------------------------------
int DrawWidget::InsnBoxRows(int which, ElemLeaf *leaf)
{
    QString type, instance;
    QList<QPair<QString, QString>> ins, outs;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) return 0;
    int pinRows = static_cast<int>((std::max)(ins.size(), outs.size()));
    if(pinRows < 1) pinRows = 1;
    return pinRows;
}

// 方块列数：2 列框体；行 0 以外还有值输出引脚（ET/CV/OUT 等，需在框外
// 预留显示值/放变量的小方块位置）时加宽 1 列
int DrawWidget::InsnBoxCols(int which, ElemLeaf *leaf)
{
    QString type, instance;
    QList<QPair<QString, QString>> ins, outs;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) return 0;
    // 梯级行摆法（RS 无 EN/ENO）：行数虽少一行（框体 2 列宽不变），列数仍按 3
    // 列登记 —— 末列是出线通道，"最后一个登记格"的几何与带 EN/ENO 时一致，插入
    // 点刻线才会正好落在框右缘而不是框体中间。
    if(BoxFirstPinOnRung(which, leaf)) return 3;
    return (outs.size() > 1) ? 3 : 2;
}

// 指令盒"内容宽"（字符列）：DrawInsnBox 画出来的框宽算式 —— 插入标记/
// 插入刻线/拖动引导线要贴**画出来的**框缘（盒按内容收宽后，登记宽
// InsnBoxCols×POS_WIDTH 的右缘浮在预留让出的空当里）。行 0 的输出映射
// 变量画框外小方块（与行 >0 输出、输入实参方块同款），不占框内宽。
int DrawWidget::InsnBoxContentC(int which, ElemLeaf *leaf)
{
    QString type, instance;
    QList<QPair<QString, QString>> ins, outs;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) return 0;
    int pinRows = qMax(ins.size(), outs.size());
    if(pinRows < 1) pinRows = 1;
    int lblRowC = 0;
    for(int i = 0; i < pinRows; i++) {
        const int lw = (i < ins.size()) ? ins[i].first.size() : 0;
        const int rw = (i < outs.size()) ? outs[i].first.size() : 0;
        lblRowC = qMax(lblRowC, lw + ((lw > 0 && rw > 0) ? 4 : 0) + rw);
    }
    return qBound(8, qMax(type.size() + 6, lblRowC + 2), 2*POS_WIDTH - 4);
}

// 在拓扑中查 seek 之后是否还有串联后继（用于决定方块出线是否需要跳线）。
// 返回 -1=未找到；0=找到且无后继；1=有后继。
static int StCallFindSuccessor(int which, void *elem, ElemLeaf *seek)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        for(int i = 0; i < s->count; i++) {
            int r = StCallFindSuccessor(s->contents[i].which, s->contents[i].d.any, seek);
            if(r >= 0) {
                if(r == 1) return 1;
                return (i + 1 < s->count) ? 1 : 0;
            }
        }
        return -1;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
        for(int i = 0; i < p->count; i++) {
            int r = StCallFindSuccessor(p->contents[i].which, p->contents[i].d.any, seek);
            if(r >= 0) return r;
        }
        return -1;
    }
    return (static_cast<ElemLeaf *>(elem) == seek) ? 0 : -1;
}

//-----------------------------------------------------------------------------
// 以 CODESYS 风格绘制指令方块：框内首行为加粗的类型名并与首个输入/输出引脚
// 同行，实例名（若有）显示在框正上方的梯级间隙内；左缘输入引脚、右缘输出引脚
// （每引脚一行）。首引脚行与梯级贯穿线同行，能量线直连进框/出框，无跳线。
// 可输入的输入实参（定时值/计数值/比较常数等）按 CODESYS 画在框外左侧、
// 右对齐贴框缘；行 0 因带能量入线，映射型实参（ST_CALL）以 "形参 := 实参"
// 留在框内；行 >0 的输出实参（存入变量）显示在框外预留小方块右侧。
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 运行值芯片的文本链：在线快照的格式化文本优先（按声明类型，BOOL 出
// TRUE/FALSE、REAL 带小数、STRING 带引号），没有才回落 DescribeForIoList
// （T→ms/s、R/X/Y→TRUE/FALSE、位名→位测试、其余→十进制）。
//-----------------------------------------------------------------------------
QString DrawWidget::MonitorValueText(const QString& name) const
{
    if(name.isEmpty()) return QString();
    Simulate* simo = _control->GetSimulate();
    const bool sim = _control->IsSimulate();
    if(!sim && simo != nullptr) {
        const QString mon = simo->MonitorText(name);
        if(!mon.isEmpty()) return mon;
    }
    QByteArray nb = name.toLocal8Bit();
    return simo->DescribeForIoList(nb.data(), nb.contains('.'));
}

// FB 实例成员引脚（ST_CALL 方块）：运行期为每个实例登记 <实例>_<成员> 槽
// （装载期 registerFbInstances，类型随 FB 声明进 VarTypes），在线快照文本表按
// 同一名字带出（BOOL 出 TRUE/FALSE）。成员槽总是存在，映射变量只在映射了才
// 有 —— 引脚自己的值优先，未命中（本地仿真/运行期未登记的成员）再走映射变量。
QString DrawWidget::MonitorPinText(int which, const QString& instance,
                                   const QString& pin, const QString& mapped) const
{
    if(which == ELEM_ST_CALL && !instance.isEmpty() && !pin.isEmpty()) {
        Simulate* simo = _control->GetSimulate();
        if(!_control->IsSimulate() && simo != nullptr) {
            const QString mon = simo->MonitorText(instance + "_" + pin);
            if(!mon.isEmpty()) return mon;
        }
    }
    return MonitorValueText(mapped);
}

//-----------------------------------------------------------------------------
// 输入实参是不是"变量"。只有变量才在监控态另配值芯片；常量字面量（6、'x'、
// 2#1010、T#1s）与表达式（"30 - 0"、移位寄存器的 "arr[0..3]"）显示的就是它
// 自己写出来的样子，不再另配芯片。
// 判据刻意不按"首字符是数字即常量"：本工程的设备变量名以数字开头
// （1dIn6、1dQ8），那样判会把变量全漏掉。改为按**字符集**判——
// 只由字母/数字/下划线/点组成、且至少含一个字母，才算裸标识符；
// 出现引号、#、方括号、运算符即字面量或表达式。
//-----------------------------------------------------------------------------
static bool LdIsVariableOperand(const QString& s)
{
    if(s.isEmpty()) return FALSEQ;
    if(s.compare(QLatin1String("TRUE"), Qt::CaseInsensitive) == 0) return FALSEQ;
    if(s.compare(QLatin1String("FALSE"), Qt::CaseInsensitive) == 0) return FALSEQ;
    bool sawLetter = false;
    for(const QChar c : s) {
        if(c.isDigit() || c == QLatin1Char('.')) continue;
        if(c.isLetter() || c == QLatin1Char('_')) { sawLetter = true; continue; }
        return FALSEQ;
    }
    return sawLetter ? TRUEQ : FALSEQ;   // 纯数字是常量字面量
}

// 输入实参值芯片：与实参方块之间的间隙、以及宽度上限（px）。芯片落在框外左侧
// 通道里，不设上限的话一个长字符串值会把整个框体一路推右。
static const qreal INSN_ARG_CHIP_GAP = 4;
static const qreal INSN_ARG_CHIP_MAX_W = 72;

// 指令盒输出侧引线长度（字符）：值方块之前的那一段、以及无后继时输出连接的
// 出线都用它。**必须比参数侧引线长**（参数侧是 leftC-0.6 的短引出线，框外实参
// 方块前的可见间隙约 0.75 字符）：CODESYS 里输出引脚的可见线明显长于参数引脚
//（参考图：功能块右侧 Q 的出线约两字符，左侧参数只有一字符），此前输出侧按
// 0.55 画，比参数侧还短，看着"输出线没出来"。
static const qreal INSN_OUT_LEAD = 1.2;

//-----------------------------------------------------------------------------
// 装饰性短接头：只落笔、不登记走线段——登记了就会在连接点表里多出端点，
// 与相邻引线的端点相距几像素而去重不拢（"节点菱形成对出现"）。像素映射
// 与 DrawLineF 相同（+FONT_WIDTH/2、-FONT_HEIGHT/4），端点仍与框缘精确相接。
//-----------------------------------------------------------------------------
static void DrawLineNoSpan(PainterPtr Hcr, qreal sx, qreal sy, qreal dx, qreal dy)
{
    const qreal x0 = sx * FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
    const qreal y0 = sy * FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
    const qreal x1 = dx * FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
    const qreal y1 = dy * FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
    Hcr->drawLine(QLineF(x0, y0, x1, y1));
}

//-----------------------------------------------------------------------------
// 指令盒框左缘（字符列）：cx+1 起步（列内留 1 字符走线）；有未喂养的输入实参
// 时，实参方块画在框左缘外，需要一条"左侧障碍 → 框缘"的通道，框左缘按需要
// 右移让位。喂养模式的分支收线（DrawElement 喂养并联分支）必须与 DrawInsnBox
// 共用这条算式：收线若止于移位前的老框缘，支路看起来就是"差一截没进框"
//（boxCx 只含分支宽度，不含这段移位；trace 实测过 5 字符的错位）。
// m_lastInsnBoxRight 是滚动状态：调用方须与 DrawInsnBox 处于同一渲染时序
// （先分支后方块，中间不夹别的指令盒绘制），两边取值才一致。
// argWallOut 回传通道右壁（DrawInsnBox 放置框外实参方块要用同一个数，
// "预留"与"放置"两侧不一致会把短操作数误判成放不下而挤进框内）。
// 量宽走画笔切定宽字体；调用方如需保持环境字体请自行保存/恢复。
//-----------------------------------------------------------------------------
qreal DrawWidget::InsnBoxLeftEdgeC(PainterPtr Hcr, int which, ElemLeaf *leaf,
    int cx, qreal *argWallOut)
{
    qreal leftC = cx + 1.0;
    QList<QPair<QString, QString>> ins, outs;
    QString type, instance;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs))
        return leftC;
    const qreal chanMaxW = 64;
    const qreal argSqMinW = 26;
    qreal argWall = X_PADDING - FONT_WIDTH + 9;          // 母线右缘留 5px 间隙
    if(m_lastInsnBoxRight > 0 && m_lastInsnBoxRight + 4 > argWall)
        argWall = m_lastInsnBoxRight + 4;                // 前一方块的引出方块
    if(argWallOut) *argWallOut = argWall;
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
    const QFontMetrics fmw(Hcr->font());
    // 监控态下变量型输入实参旁边还要多一格实时值芯片（与输出侧同款），左侧
    // 通道按"实参方块 + 间隙 + 芯片"整体让位 —— 不然芯片会压到框左缘上。
    Simulate* simo = _control->GetSimulate();
    const bool vals = (simo != nullptr) &&
                      (_control->IsSimulate() || simo->HasMonitorValues());
    qreal widest = 0;
    for(int k = 1; k < ins.size(); k++) {
        if(ins[k].second.isEmpty() || ins[k].second.startsWith("$wf_"))
            continue;
        qreal argW = qBound<qreal>(argSqMinW,
                                   fmw.horizontalAdvance(ins[k].second) + 10,
                                   chanMaxW);
        if(vals && LdIsVariableOperand(ins[k].second)) {
            const QString v = MonitorPinText(which, instance, ins[k].first,
                                             ins[k].second);
            if(!v.isEmpty())
                argW += INSN_ARG_CHIP_GAP +
                        qMin<qreal>(INSN_ARG_CHIP_MAX_W,
                                    fmw.horizontalAdvance(v) + 10);
        }
        widest = qMax(widest, argW);
    }
    if(widest > 0) {
        qreal leftPx = leftC*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
        qreal needPx = argWall + 6 + widest;
        if(needPx > leftPx)
            leftC += ceil((needPx - leftPx) / FONT_WIDTH);
    }
    return leftC;
}

//-----------------------------------------------------------------------------
// 指令盒引脚行距（字符行）：CODESYS 紧凑模式。引脚不再占满整个梯级单位
// （POS_HEIGHT=3 行/引脚），改为 2 行/引脚；行 0 仍是梯级能量行（wireRow =
// textRow+1 的约定保证首行走线与相邻元件导线同一像素面），盒底贴住末引脚。
// 只收绘制高度：预留布局单位（InsnBoxRows/CountHeightOfElement/显示矩阵
// 登记）不变，命中/插入/喂养预留仍按整单位走。喂养支路的行算式与它同源
// （ELEM_PARALLEL_SUBCKT 喂充分支处的 *cy/汇流竖线/收线），两处必须一起改。
//-----------------------------------------------------------------------------
static const int INSN_PIN_PITCH = 2;

void DrawWidget::DrawInsnBox(PainterPtr Hcr, int cx, int cy, int which, ElemLeaf *leaf,
    BOOL poweredBefore, BOOL poweredAfter)
{
    (void)poweredAfter;
    // 「去掉 EN/ENO 后首个 BOOL 引脚顶上梯级行」的方块（RS 无 EN/ENO，见
    // ldmicro.h 的 BoxFirstPinOnRung）：行 0 就是 SET/Q 那一行，类型名改画到
    // 框体上方。
    const bool rungRow = (BoxFirstPinOnRung(which, leaf) != FALSEQ);
    // 视口裁剪：方块本体连同框外实参通道都在落笔范围外就整块跳过（引脚表/实参
    // 文本的拼装也不做）。仍按同一坐标登记"上一方块右缘"，否则同一梯级后继
    // 元件的实参避让会跑偏。
    if(m_cullActive) {
        const qreal boxRight = (cx + 2*POS_WIDTH - 1.0)*FONT_WIDTH
                               + X_PADDING + FONT_WIDTH/2;
        const int rows = InsnBoxRows(which, leaf);
        // 判定矩形必须罩住方块的**真实**占位：框体高 rows*POS_HEIGHT 个字符行，
        // 上方留出实例名、行 0 文字，下方留出行尾的输出/实参方块。旧写法按
        // (rows+2) 个字符行算，行数一多下半截就落在判定之外 —— 分幅重绘（滚动、
        // 局部暴露）只压到那半截时方块被整块跳过，该带只剩背景色，看起来就是
        // "方块只画了一半"。
        const qreal topPx = cy*FONT_HEIGHT + Y_PADDING - 2*FONT_HEIGHT;
        const qreal botPx = (cy + rows*POS_HEIGHT + 1.0)*FONT_HEIGHT + Y_PADDING;
        const QRectF guess(cx*FONT_WIDTH + X_PADDING - 260.0, topPx,
                           boxRight - (cx*FONT_WIDTH + X_PADDING - 260.0) + 160.0,
                           botPx - topPx);
        if(!m_cullRect.intersects(guess.toAlignedRect())) {
            m_lastInsnBoxRight = boxRight;
            return;
        }
    }
    QString type, instance;
    QList<QPair<QString, QString>> ins, outs;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) {
        oops();
        return;
    }

    int pinRows = static_cast<int>((std::max)(ins.size(), outs.size()));
    if(pinRows < 1) pinRows = 1;
    int instRows = instance.isEmpty() ? 0 : 1;   // 仅决定是否画实例名
    int boxCols = InsnBoxCols(which, leaf);  // 3 列时末列为输出值/变量方块位

    BOOL sim = _control->IsSimulate();
    // 选线期间方块的选中带也让位（与触点/线圈/走线同一口径）
    BOOL selected = !sim && !HasWireSelection() &&
                    (leaf == _control->GetCircuit()->GetSelected() ||
                     _control->GetCircuit()->IsMultiSelected(leaf));

    // 运行值芯片（仿真或在线监控推送快照时显示）：在线监控优先用快照随帧带来的
    // **格式化文本**（按声明类型，REAL 带小数、STRING 带引号）—— 数值通道落在
    // SWORD 仿真存储上，实数会被截成整数；本地仿真没有文本，才走
    // DescribeForIoList（T→ms/s、R/X/Y→TRUE/FALSE、位名→位测试、其余→十进制）。
    // 芯片本体延后到 paintEvent 末尾绘制
    Simulate* simo = _control->GetSimulate();
    const bool vals = (simo != nullptr) && (sim || simo->HasMonitorValues());
    // name = 该芯片归属的变量名（可为空）：强制/准备值 F 标记按它判定，监视态
    // 双击也按它反查要下发准备值的变量。字面量芯片（EN 通断的 TRUE/FALSE）留空。
    const bool monitorReg = _control->IsMonitor();
    auto pushChip = [this, monitorReg](const QRectF& r, const QString& t,
                                       const QString& name = QString()) {
        m_valueChips.push_back(ValueChip{r, t, name});
        if(monitorReg && !name.isEmpty())
            m_monitorValues.push_back(std::make_pair(r, name));
    };
    // 无 EN/ENO 的"空能量行"版本（比较/数学/传送/RANGE/LUT）：首行只剩类型名 +
    // 能量贯穿线，没有 ENO 引脚，不画能量值芯片。梯级行摆法（RS 无 EN/ENO）的
    // 行 0 是真正的 SET/Q 引脚，不算 bareRow0，出线芯片照画（值 = Q）。
    const bool bareRow0 = !ins.isEmpty() && ins[0].first.isEmpty() &&
                          !outs.isEmpty() && outs[0].first.isEmpty();

    qreal leftC = cx + 1.0;                     // 框左缘（列内留 1 字符走线）
    qreal rightC = cx + 2*POS_WIDTH - 1.0;      // 框右缘

    // ---- 输入操作数方块的进线通道 ----
    // 框左缘让位算式在 InsnBoxLeftEdgeC（喂养模式的分支收线同源共用）。
    // argSqMinW/argWall 后段放置实参方块还要用：argSqMinW 保持同值常量，
    // argWall 由 helper 回传（与预留通道用同一个数）。
    const qreal argSqMinW = 26;
    qreal argWall = X_PADDING - FONT_WIDTH + 9;
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);   // 原路径字体状态：保持
    leftC = InsnBoxLeftEdgeC(Hcr, which, leaf, cx, &argWall);

    // 盒宽按内容收（CODESYS 紧凑式）：算式抽在 InsnBoxContentC（插入标记/
    // 拖动引导线贴**画出来的**框缘时同源共用）。行 0 的输出映射变量画框外
    // 小方块，不占框内宽；登记宽（InsnBoxCols×POS_WIDTH，含框外实参/值方
    // 块与后继避让的预留）不变 —— 收窄让出的部分由出线/后继走线补上，梯级
    // 占位、命中登记与插入刻线照旧。
    const int contentC = InsnBoxContentC(which, leaf);
    rightC = leftC + contentC + 1.0;            // 框右缘收到内容宽（登记宽不变）

    qreal topC = cy + 0.2;   // 框顶略高于首行文字（伸入上方梯级间隙，CODESYS 式）
    // 盒底贴住末引脚：末引脚文字行 + 1 行走线 + 0.8 行余量（余量与旧版相同，
    // 行距从 POS_HEIGHT 收到 INSN_PIN_PITCH，盒体随之变矮 —— CODESYS 式紧凑）
    qreal botC = cy + (pinRows - 1)*INSN_PIN_PITCH + 1.8;
    // 框缘用与 DrawLineF 相同的字符→像素映射（+FONT_WIDTH/2、-FONT_HEIGHT/4），
    // 保证引脚走线端点与框缘精确相接，不穿过边框
    QRectF box(leftC*FONT_WIDTH + X_PADDING + FONT_WIDTH/2,
               topC*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4,
               (rightC - leftC)*FONT_WIDTH, (botC - topC)*FONT_HEIGHT);
    // 框外输出/变量方块的右缘（含在 m_lastInsnBoxRight 里，供后继元件的输入
    // 实参通道避让，免得两个方块叠在一起）
    qreal outRightMax = box.right();

    QColor fill(HighlightColours.boxFill);      // 方块体填充（随主题）
    QColor border(HighlightColours.boxBorder);
    ColorReferanceQ wireCol = HighlightColours.def;
    // 注意这里用 LiveView 而不是本函数的 sim：sim 同时是"不画选中态/EN 芯片
    // 取 TRUE|FALSE 字面量"的门控，而方块的能量线在本地仿真与在线监视下都该
    // 按得电着色（监视态的字面量走快照文本，见上面 vals 的判据）。
    if(LiveView()) {
        wireCol = poweredBefore ? HighlightColours.simOn : HighlightColours.simOff;
    }

    Hcr->fillRect(box, fill);
    QPen pen(border);
    pen.setWidthF(1.2);
    Hcr->setPen(pen);
    Hcr->setBrush(Qt::NoBrush);
    Hcr->drawRect(box);
    // 选中：叠一层和走线选中完全相同的半透明底 + selected 色 1px 描边，
    // 不再单独换底色/描边色，免得方块和触点两套选中长相
    if(selected)
        DrawSelectedBand(Hcr, box);

    auto textOut = [&](int charRow, const QString &s, const ColorReferanceQ &col, bool bold,
                       Qt::AlignmentFlag align, qreal maxW, int dy = 0,
                       qreal leftXOff = 0) {
        if(s.isEmpty() || maxW < 8) return;
        UiPort::SelectObjectQ(Hcr, bold ? FixedWidthFontBold : FixedWidthFont);
        UiPort::SetTextColorQ(Hcr, col);
        QFontMetrics fm(Hcr->font());
        QString t = fm.elidedText(s, Qt::ElideRight, static_cast<int>(maxW));
        int w = fm.horizontalAdvance(t);
        qreal x;
        if(align == Qt::AlignLeft) x = box.left() + 4 + leftXOff;
        else if(align == Qt::AlignRight) x = box.right() - 4 - w;
        else x = box.center().x() - w/2.0;
        // 基线取行走线上方 5px：引脚文字在自身走线的竖直居中位置（CODESYS 式）
        qreal baseY = charRow*FONT_HEIGHT + Y_PADDING + FONT_HEIGHT + 1 + dy;
        Hcr->drawText(QPointF(x, baseY), t);
        if(t != s)   // 被省略号截断 → 登记悬浮提示，hover 可看完整值
            NoteTip(QRectF(x, baseY - fm.ascent(), w, fm.height()), s);
    };

    if(instRows) {
        // 实例名显示在框正上方（CODESYS 功能块样式，位于梯级间隙内）
        textOut(cy - 1, instance, HighlightColours.rungNum, false, Qt::AlignCenter,
                box.width() - 8, -8);
    }
    // 类型名加粗居中，与首行输入/输出引脚同行；梯级行摆法的方块行 0 已经是
    // SET/Q 本体，类型名改画到框体正上方（与功能块实例名同款位置）
    if(rungRow)
        textOut(cy - 1, type, HighlightColours.def, true, Qt::AlignCenter,
                box.width() - 8, -8);
    else
        textOut(cy, type, HighlightColours.def, true, Qt::AlignCenter,
                box.width() - 16);

    // 本方块的可喂养位输入（CODESYS：BOOL 参数能选中引脚上的线再加触点变成
    // 支路）。这些引脚的引线画成"登记在册的走线"（可点选、可高亮），并在鼠标
    // 松开时把"点实参方块"也当"点那根线"。判定与产码同源，见 ldmicro.h。
    BoxBitPin bitPins[8];
    const int bitPinN = BoxBitInputPins(which, leaf, bitPins, 8);
    auto bitPinFeedable = [&](int pinRow) {
        for(int k = 0; k < bitPinN; k++)
            if(bitPins[k].row == pinRow) return true;
        return false;
    };

    // 输出连接引脚行（CODESYS: Set Output Connection / Ctrl+W）：这一行的输出
    // 引脚就是本框交给后级的能量 —— 默认（outPin 空）= 第一个输出引脚 = 行 0。
    // 行号按同一张引脚表算（ldmicro.h 的 StCallOutConnRow，与产码共用判据）；
    // 非 ST_CALL 的方块只有一个输出连接概念（行 0），恒取 0。
    const int outConnRow = (which == ELEM_ST_CALL)
        ? StCallOutConnRow(leaf->d.stCall, outs) : 0;

    for(int i = 0; i < pinRows; i++) {
        // 首引脚行与梯级贯穿线同行（cy+1），能量线直连进框，无需跳线；
        // 引脚行距 INSN_PIN_PITCH（紧凑盒），wireRow = textRow+1 使行走线
        // 始终落在文字行下方 1 行 —— 行 0 仍是 cy+1，与相邻元件导线同面
        int textRow = cy + i*INSN_PIN_PITCH;
        int wireRow = textRow + 1;
        BOOL first = (i == 0);

        QString inText, outText;
        QRectF inArgBox;          // 输入操作数方块（与输出侧预留方块对称）
        qreal inNameXOff = 0;     // 框内方块占位后，引脚名让到方块右侧的偏移
        if(i < ins.size()) {
            inText = ins[i].first;
            // 喂养模式的内部走线实参（$wf_ 前缀）：接线已画成进框的分支线，
            // 引脚行只显示形参名，不再画输入方块
            bool wfFeed = ins[i].second.startsWith("$wf_");
            // 行 0 带能量入线（ST_CALL 映射行），实参留在框内；其余行的实参
            // 一律画进输入方块（与输出侧小方块左右对称），且方块始终排在引脚名
            // 前面——它就是从进线侧接进来的值。优先放框左缘外，放不下（贴左
            // 母线/被前一方块挡死）才改放框内；两处都放不下才回退纯文本
            const qreal sqMinW = argSqMinW, sqMaxW = 120, sqH = 26;
            const qreal sqTop = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 - sqH/2;
            if(!ins[i].second.isEmpty() && !wfFeed && i > 0) {
                UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                QFontMetrics fm(Hcr->font());
                // 注意：want 是"想给方块多宽"，最小也要 sqMinW，否则 "1"、
                // "C1" 这类短操作数会被误判成放不下而挤进框内
                qreal want = fm.horizontalAdvance(ins[i].second) + 10;
                want = qBound(sqMinW, want, sqMaxW);
                qreal outW = qMin(want, box.left() - 6 - argWall);
                if(outW >= sqMinW) {
                    inArgBox = QRectF(box.left() - 6 - outW, sqTop, outW, sqH);
                } else {
                    qreal room = box.width()/2 - 16;      // 左半格文字区
                    qreal nameW = fm.horizontalAdvance(ins[i].first);
                    qreal inW = qMin(want, room - nameW - 6);
                    if(inW >= sqMinW) {
                        inArgBox = QRectF(box.left() + 8, sqTop, inW, sqH);
                        inNameXOff = 8 + inW + 6 - 4;
                    } else {
                        inText += " := " + ins[i].second;
                    }
                }
            }
        }
        if(i < outs.size()) {
            outText = outs[i].first;
            // 行 0 的映射输出（RS 的 Q → Y1 等）不再画成框内 "Y1 := Q"：
            // 与行 >0 的输出实参一样移到框外右侧小方块（见下方行 0 能量出线
            // 段），框内只留引脚名 —— CODESYS 式
        }
        // 行内左右文本互让：收宽后盒内只剩实际文本，各侧可用宽 = 盒内宽 −
        // 对侧文本宽（等宽字体 8px/字符）。仍按"盒宽一半"截会在收窄后过早
        // 截断单侧长文本（行 0 的 "值 := ENO" 映射、长形参名）
        const int inPx = inText.size()*FONT_WIDTH;
        const int outPx = outText.size()*FONT_WIDTH;
        textOut(textRow, inText, HighlightColours.def, false, Qt::AlignLeft,
                box.width() - 12 - outPx - inNameXOff, 0, inNameXOff);
        textOut(textRow, outText, HighlightColours.def, false, Qt::AlignRight,
                box.width() - 12 - inPx);

        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        if(i < ins.size() && !first) {
            if(bitPinFeedable(i)) {
                // 可喂养的位输入：这条引线是"能选中、能加触点"的线（CODESYS 的
                // BOOL 参数引脚），所以画成登记在册的走线而不是纯装饰短线。
                // 已经喂养过的行不登记——那时进线是左侧支路拉进来的实线。
                const bool fed = (i < ins.size()) &&
                                 ins[i].second.startsWith("$wf_");
                const qreal yPx = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
                const qreal xEdge = leftC*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
                // 引线起点：实参方块的右缘（方块在框内时退回框缘左侧一点）
                qreal xStart = (inArgBox.width() > 0) ? inArgBox.right()
                                                      : (xEdge - 22.0);
                if(xEdge - xStart < 3.0) xStart = xEdge - 3.0;
                Hcr->drawLine(QLineF(xStart, yPx, xEdge, yPx));
                if(!fed)
                    NotePinWire(yPx, xStart, xEdge, leaf, i);
            } else {
                // 参数行：短引出线（引脚在框缘上，外侧不再接线）——纯装饰，不登记
                DrawLineNoSpan(Hcr, leftC - 0.6, wireRow, leftC, wireRow);
            }
        } else if(first) {
            // 能量入线：与相邻元件的贯穿线同行，直连进框。**一个输入引脚都没有
            // 的方块也要画**：否则前一元件的走线止于框缘之前，看着就是"线断了"
            DrawLineF(Hcr, cx - 1.0, wireRow, leftC, wireRow);
        }
        if(inArgBox.width() > 0) {
            // 输入操作数方块：先涂一层底色把身后的导线/汇流竖线遮住（否则前
            // 一元件的出线和支路汇流竖线会从方块中间穿过，看着就是重叠），
            // 再描边 + 值右对齐；过长在方块内省略并挂悬浮提示
            QPen sqPen(border);
            sqPen.setWidthF(selected ? 1.6 : 1.0);
            Hcr->setPen(sqPen);
            Hcr->setBrush(box.contains(inArgBox.center()) ? QBrush(fill)
                                 : QBrush(_control->IsSimulate() ? HighlightColours.simBg
                                                                 : HighlightColours.bg));
            Hcr->drawRect(inArgBox);
            Hcr->setBrush(Qt::NoBrush);
            UiPort::SelectObjectQ(Hcr, FixedWidthFont);
            QFontMetrics fm(Hcr->font());
            Hcr->setPen(QPen(HighlightColours.def));
            QString full = ins[i].second;
            QString t = fm.elidedText(full, Qt::ElideRight,
                                      static_cast<int>(inArgBox.width() - 8));
            qreal tx = inArgBox.right() - 4 - fm.horizontalAdvance(t);
            qreal baseY = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 + 5;
            Hcr->drawText(QPointF(tx, baseY), t);
            if(t != full)
                NoteTip(QRectF(tx, baseY - fm.ascent(),
                               fm.horizontalAdvance(t), fm.height()), full);
            // 登记双击命中表：这些实参方块画在显示矩阵登记格之外
            m_argBoxes.push_back(std::make_pair(inArgBox, leaf));
            // 可喂养位输入的实参方块同时进"引脚引线"命中表：点它＝点它那根线
            //（双击进编辑仍走上面的 ArgBoxAt，两者在鼠标事件里分开处理）
            if(i > 0 && bitPinFeedable(i) &&
               !ins[i].second.startsWith("$wf_"))
                m_pinArgBoxes.push_back(PinArgBox{inArgBox, leaf, i});
            // 监视态：变量型输入实参也进"可下发准备值"命中表（双击弹准备值框）。
            // 判据与值芯片同源（LdIsVariableOperand）—— 常量字面量运行期没有那个
            // 槽可写，不登记。旧写法按"首字符是数字即常量"判，把 1dIn6 这类以
            // 数字开头的设备变量名一起挡在了门外。
            if(monitorReg && LdIsVariableOperand(full))
                m_monitorValues.push_back(std::make_pair(inArgBox, full));
            // 监控态：变量型输入实参再配一格实时值芯片（与输出侧同款、走同一条
            // 取值链 MonitorPinText），摆在实参方块**外侧**（左）—— 框外通道的
            // 排布顺序与输出侧一致：先值、后变量名。常量字面量（6、'x'、2#1010）
            // 不配芯片，它自己写出来的样子就是值。
            // 只在实参方块落在框外时画：方块被挤进框内（左侧通道全被堵死）时
            // 芯片无处可放，变量名仍显示在框内方块里，不硬塞。
            if(vals && LdIsVariableOperand(full) && inArgBox.left() < box.left()) {
                const QString vtext = MonitorPinText(which, instance,
                                                     ins[i].first, full);
                if(!vtext.isEmpty()) {
                    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                    QFontMetrics fmq(Hcr->font());
                    // 通道已由 InsnBoxLeftEdgeC 预留；此处再按 argWall 兜一次底，
                    // 极端窄的梯级里宁可截断芯片也不压到左边的前一元件的方块上
                    qreal chipW = qMin<qreal>(INSN_ARG_CHIP_MAX_W,
                                              fmq.horizontalAdvance(vtext) + 10);
                    chipW = qMin(chipW, inArgBox.left() - INSN_ARG_CHIP_GAP
                                        - argWall);
                    if(chipW >= 18) {
                        const qreal midY = wireRow*FONT_HEIGHT + Y_PADDING
                                         - FONT_HEIGHT/4;
                        const QRectF chipBox(inArgBox.left() - INSN_ARG_CHIP_GAP
                                             - chipW, midY - 10, chipW, 20);
                        const QString ct = fmq.elidedText(vtext, Qt::ElideRight,
                                                          static_cast<int>(chipW)
                                                          - 8);
                        pushChip(chipBox, ct, sim ? QString() : full);
                        if(ct != vtext) NoteTip(chipBox, vtext);
                    }
                }
            }
        }
        if(i == outConnRow) {
            // 输出连接那一行的能量出线：**无论有没有输出引脚都要画**（有输出引脚的
            // 方块画完接着画值芯片）。没有输出引脚的方块以前止于框缘，后继元件看
            // 着就是没接上。行号默认是 0（第一个输出引脚），CODESYS 的 Set Output
            // Connection 可以把它挪到别的输出引脚上（见 ldmicro.h StCallOutConnRow）
            BOOL hasSuccessor = FALSEQ;
            auto plc = _control->GetProg();
            for(int ri = 0; ri < plc->numRungs && !hasSuccessor; ri++)
                hasSuccessor = (StCallFindSuccessor(ELEM_SERIES_SUBCKT,
                    plc->rungs[ri], leaf) == 1);
            // 输出连接那一行的映射输出变量：框外右侧小方块（CODESYS 式，与行 >0
            // 输出方块、输入实参方块同款）—— 此前画成框内 "Y1 := Q" 占框内宽。
            // 先算几何与监视值供出线短头引用：无后继时能量线止于方块右缘。
            bool outSq = false;
            qreal sqL = 0, sqTop = 0, sqW = 0;
            QString outSqName, outSqVal;
            if(i < outs.size() && !bareRow0 && !outs[i].second.isEmpty()) {
                UiPort::SetTextColorQ(Hcr, wireCol);
                UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                QFontMetrics fm(Hcr->font());
                outSq = true;
                sqL = (rightC + INSN_OUT_LEAD)*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
                sqTop = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 - 13;
                outSqName = outs[i].second;
                if(vals)
                    outSqVal = MonitorPinText(which, instance, outs[i].first,
                                              outs[i].second);
                if(!outSqVal.isEmpty()) {
                    sqW = qMax(26.0, fm.horizontalAdvance(outSqVal) + 10.0);
                } else if(!outSqName.isEmpty()) {
                    // 变量名画进方块内：宽度按文本量算，但不越过本元件占用
                    // 的列尾（免得压住后继元件的引脚区）
                    const qreal room = (cx + boxCols*POS_WIDTH)*FONT_WIDTH
                                     + X_PADDING - sqL - 2;
                    sqW = qBound(26.0, fm.horizontalAdvance(outSqName) + 10.0,
                                 qMin(120.0, qMax(26.0, room)));
                }
            }
            // 能量出线：直连到后继元件左引线起点（元件格右缘末字符，
            // cx + boxCols*POS_WIDTH - 1）；此前画到 cx + boxCols*POS_WIDTH
            // 越位 1 字符，与后继引线起点差 8px 不重合，连接点菱形成对。
            // 无后继（梯级末尾）时止于短引出线——有框外方块止于方块右缘，
            // 没有则止于 INSN_OUT_LEAD+0.4 字符的出头（比参数侧引线长，
            // 纯装饰，不登记端点）。
            const qreal endC = hasSuccessor ? (cx + boxCols*POS_WIDTH - 1.0)
                              : (outSq ? (rightC + INSN_OUT_LEAD + sqW/FONT_WIDTH)
                                       : (rightC + INSN_OUT_LEAD + 0.4));
            if(hasSuccessor)
                DrawLineF(Hcr, rightC, wireRow, endC, wireRow);
            else
                DrawLineNoSpan(Hcr, rightC, wireRow, endC, wireRow);
            // 输出连接挪到别的引脚行（Set Output Connection）时，线在该行出框，
            // 到元件格末字符处竖跳回梯级行，与后继元件的引线相接 —— 后继元件
            // 恒画在行 0，不跳这一下两段线就错开一行。跳线不登记（与出线同款）
            if(hasSuccessor && i != 0)
                DrawLineF(Hcr, endC, wireRow, endC, cy + 1);
            if(outSq) {
                // 方块画在能量线之后：底色把身后的走线遮住。监视/仿真态与
                // 行 >0 输出方块同款 —— 方块内显示实时值，变量名并列右侧
                //（此时能量线值芯片让位，不再重复显示同一 ENO 值）
                UiPort::SetTextColorQ(Hcr, wireCol);
                UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                QFontMetrics fm(Hcr->font());
                if(!outSqVal.isEmpty()) {
                    pushChip(QRectF(sqL, sqTop, sqW, 26), outSqVal,
                             sim ? QString() : outSqName);
                    if(!outSqName.isEmpty()) {
                        UiPort::SetTextColorQ(Hcr, HighlightColours.def);
                        Hcr->drawText(
                            QPointF(sqL + sqW + 4,
                                    wireRow*FONT_HEIGHT + Y_PADDING
                                        - FONT_HEIGHT/4 + 5),
                            outSqName);
                    }
                } else {
                    QPen sqPen(border);
                    sqPen.setWidthF(selected ? 1.6 : 1.0);
                    Hcr->setPen(sqPen);
                    Hcr->setBrush(_control->IsSimulate() ? HighlightColours.simBg
                                                         : HighlightColours.bg);
                    Hcr->drawRect(QRectF(sqL, sqTop, sqW, 26));
                    Hcr->setBrush(Qt::NoBrush);
                    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                    const QString t = fm.elidedText(outSqName, Qt::ElideRight,
                                                    static_cast<int>(sqW - 8));
                    const qreal tx = sqL + sqW - 4 - fm.horizontalAdvance(t);
                    const qreal baseY = wireRow*FONT_HEIGHT + Y_PADDING
                                      - FONT_HEIGHT/4 + 5;
                    Hcr->setPen(QPen(HighlightColours.def));
                    Hcr->drawText(QPointF(tx, baseY), t);
                    if(t != outSqName)
                        NoteTip(QRectF(tx, baseY - fm.ascent(),
                                       fm.horizontalAdvance(t), fm.height()),
                                outSqName);
                }
                if(outRightMax < sqL + sqW) outRightMax = sqL + sqW;
                // 登记双击命中表：与行 >0 输出方块同表
                m_argBoxes.push_back(std::make_pair(QRectF(sqL, sqTop, sqW, 26), leaf));
            }
            // 能量出线值芯片：本地仿真显示 ENO 通断；在线监控优先取 FB 实例
            // 成员槽（<实例>_ENO，真实 ENO 值），未命中再显示映射变量值
            // （ST_CALL 的 "实例.Q := Y1_0" 行），无映射数据则不显示；
            // 无 EN/ENO 版本的首行没有 ENO，跳过；行 0 已有框外映射方块时
            // 方块就是值位，不再重复挂芯片
            if(i < outs.size() && vals && !bareRow0 && !outSq) {
                QString vtext;
                // ENO 芯片归属名：ST_CALL 的 ENO 是实例成员槽 <实例>_ENO；其余
                // 元件按映射变量名（缺映射时为空 —— 那就没有可强制的名字）。
                // 只为行 0 取 ENO：输出连接挪到别的引脚行后，那一行是真正的
                // 输出值引脚，该显示它自己的值，不是 ENO。
                const QString enoName =
                    (which == ELEM_ST_CALL && i == 0 && !instance.isEmpty())
                        ? (instance + QStringLiteral("_ENO"))
                        : outs[i].second;
                if(sim) vtext = poweredAfter ? "TRUE" : "FALSE";
                else vtext = MonitorPinText(which, instance, outs[i].first,
                                            outs[i].second);
                if(!vtext.isEmpty()) {
                    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                    QFontMetrics fm(Hcr->font());
                    qreal midY = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
                    pushChip(QRectF(endC*FONT_WIDTH + X_PADDING + FONT_WIDTH/2 + 4,
                                    midY - 10, fm.horizontalAdvance(vtext) + 10, 20),
                             vtext, sim ? QString() : enoName);
                }
            }
        } else if(i < outs.size()) {
            // 值输出引脚：短横线连到预留小方块（显示值/放变量处，CODESYS
            // 式）。已设变量名时名字画在方块**里面**（与输入实参方块同款：
            // 涂底色遮导线 + 描边 + 省略号截断 + 悬浮提示）；运行时方块变为
            // 实时值芯片（定时器/计数器按元素名取 ET/CV，其余按映射变量名取值）
            UiPort::SetTextColorQ(Hcr, wireCol);
            UiPort::SelectObjectQ(Hcr, FixedWidthFont);
            // 值输出引脚的短横线：纯装饰（连到预留小方块），不登记端点——
            // 登记会在框缘多出孤立端点兼菱形
            DrawLineNoSpan(Hcr, rightC, wireRow, rightC + INSN_OUT_LEAD, wireRow);
            qreal sqL = (rightC + INSN_OUT_LEAD)*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
            qreal sqTop = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 - 13;
            QString vtext;
            // 值芯片/方块的归属名：定时器/计数器按元素名（ET/CV 就是那个实例的
            // 显示值），其余按映射变量名。监视态双击/强制标记都用它。
            QString valName = outs[i].second;
            if(vals) {
                if(which == ELEM_TON || which == ELEM_TOF || which == ELEM_RTO) {
                    valName = QString::fromUtf8(leaf->d.timer.name);
                    vtext = MonitorValueText(valName);
                } else if(which == ELEM_CTU || which == ELEM_CTD ||
                        which == ELEM_CTC) {
                    valName = QString::fromUtf8(leaf->d.counter.name);
                    vtext = MonitorValueText(valName);
                } else {
                    vtext = MonitorPinText(which, instance, outs[i].first,
                                           outs[i].second);
                }
            }
            UiPort::SelectObjectQ(Hcr, FixedWidthFont);
            QFontMetrics fm(Hcr->font());
            const QString full = outs[i].second;
            qreal sqW = 26;
            if(!vtext.isEmpty()) {
                sqW = qMax(26.0, fm.horizontalAdvance(vtext) + 10.0);
                pushChip(QRectF(sqL, sqTop, sqW, 26), vtext,
                         sim ? QString() : valName);
                // 有实时值芯片时变量名并列在芯片右侧（值与名同屏）
                if(!full.isEmpty()) {
                    UiPort::SetTextColorQ(Hcr, HighlightColours.def);
                    Hcr->drawText(
                        QPointF(sqL + sqW + 4,
                                wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 + 5),
                        full);
                }
            } else {
                // 无值可显示：变量名画进方块内；宽度按文本量算，但不越过本
                // 元件占用的列尾（免得压住后继元件的引脚区）
                if(!full.isEmpty()) {
                    const qreal room = (cx + boxCols*POS_WIDTH)*FONT_WIDTH
                                     + X_PADDING - sqL - 2;
                    sqW = qBound(26.0, fm.horizontalAdvance(full) + 10.0,
                                 qMin(120.0, qMax(26.0, room)));
                }
                QPen sqPen(border);
                sqPen.setWidthF(selected ? 1.6 : 1.0);
                Hcr->setPen(sqPen);
                Hcr->setBrush(_control->IsSimulate() ? HighlightColours.simBg
                                                     : HighlightColours.bg);
                Hcr->drawRect(QRectF(sqL, sqTop, sqW, 26));
                Hcr->setBrush(Qt::NoBrush);
                if(!full.isEmpty()) {
                    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                    QString t = fm.elidedText(full, Qt::ElideRight,
                                              static_cast<int>(sqW - 8));
                    qreal tx = sqL + sqW - 4 - fm.horizontalAdvance(t);
                    qreal baseY = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 + 5;
                    Hcr->setPen(QPen(HighlightColours.def));
                    Hcr->drawText(QPointF(tx, baseY), t);
                    if(t != full)
                        NoteTip(QRectF(tx, baseY - fm.ascent(),
                                       fm.horizontalAdvance(t), fm.height()), full);
                }
            }
            if(outRightMax < sqL + sqW) outRightMax = sqL + sqW;
            // 登记双击命中表：输出方块同样在显示矩阵登记格之外
            m_argBoxes.push_back(std::make_pair(QRectF(sqL, sqTop, sqW, 26), leaf));
        }
    }
    // 避让基准取"框右缘或框外输出方块的右缘"中更靠右的那个：后者挑出框外，
    // 后继元件的输入实参通道要跳过它才算真的没遮挡
    m_lastInsnBoxRight = qMax(box.right(), outRightMax);
    NormText(Hcr);
}

//-----------------------------------------------------------------------------
// Draw a leaf element. Special things about a leaf: no need to recurse
// further, and we must put it into the display matrix.
//-----------------------------------------------------------------------------
// DrawLeaf 的包装：本叶画出的走线段归本叶（m_spanOwner 供导线删除定位支路；
// 并联结构自身在 DrawElement 层画的线在包装之外，owner 为空）。进出配对
// 恢复，兼容 DrawElement → DrawLeaf 的递归。
BOOL DrawWidget::DrawLeaf(PainterPtr Hcr, int which, ElemLeaf *leaf, int *cx, int *cy,
                          BOOL poweredBefore)
{
    ElemLeaf *savedOwner = m_spanOwner;
    m_spanOwner = leaf;
    BOOL r = DrawLeafBody(Hcr, which, leaf, cx, cy, poweredBefore);
    m_spanOwner = savedOwner;
    return r;
}

BOOL DrawWidget::DrawLeafBody(PainterPtr Hcr, int which, ElemLeaf *leaf, int *cx, int *cy,
                              BOOL poweredBefore)
{
    int cx0 = *cx, cy0 = *cy;
    BOOL poweredAfter = leaf->poweredAfter;

    // 触点/线圈的操作数名画在元件符号**上方**。名字默认落笔行是 cy*16+24
    // （物理行约 93..107），而符号本体像素外接框从 cy*16+23 起（物理 106 起）
    // ——名字底沿正好压在符号顶边线上。上抬 LADDER_NAME_RAISE_PX 让名字底沿
    // 停在符号顶边之上；表头“程序段 N :”在物理 79 行以上，14px 的空隙足够，
    // 小上抬不会碰到表头。
    constexpr int LADDER_NAME_RAISE_PX = 6;

    switch(which) {
    case ELEM_COMMENT: {
        char tbuf[MAX_COMMENT_LEN];
        char tlbuf[MAX_COMMENT_LEN+8];

        strcpy(tbuf, leaf->d.comment.str);
        char *b = strchr(tbuf, '\n');

        if(b) {
            if(b[-1] == '\r') b[-1] = '\0';
            *b = '\0';
            sprintf(tlbuf, "\x03 ; %s\x02", tbuf);
            DrawChars(Hcr, *cx, *cy + (POS_HEIGHT/2) - 1, tlbuf, poweredAfter);
            sprintf(tlbuf, "\x03 ; %s\x02", b+1);
            DrawChars(Hcr, *cx, *cy + (POS_HEIGHT/2), tlbuf, poweredAfter);
        } else {
            sprintf(tlbuf, "\x03 ; %s\x02", tbuf);
            DrawChars(Hcr, *cx, *cy + (POS_HEIGHT/2) - 1, tlbuf, poweredAfter);
        }

        *cx += ColsAvailable*POS_WIDTH;
        break;
    }
    case ELEM_PLACEHOLDER: {
        // 空梯级占位叶（新建程序段/删空退化都落在这里，插入时被新元件原位替换）。
        // CODESYS 风格画成贯通导线 —— 空段与"还没插元件的网络"同观感；经典风格
        // 维持 "--"。两风格都补选中带：点空段要有"已选中"的反馈（此前没有）。
        if(EditorServices::IsLdCursorStyle()) {
            BOOL sim = LiveView();
            if(!ThisHighlighted) {
                UiPort::SetTextColorQ(Hcr, sim ? (poweredBefore ? HighlightColours.simOn
                                                                : HighlightColours.simOff)
                                               : HighlightColours.def);
            }
            qreal mid = *cy + (POS_HEIGHT/2);
            DrawLineF(Hcr, *cx - 1.0, mid, *cx + POS_WIDTH - 1.0, mid);
        } else {
            NormText(Hcr);
            CenterWithWiresWidth(Hcr, *cx, *cy, "--", FALSEQ, FALSEQ, 2);
        }
        if(ThisHighlighted) {
            DrawSelectedBand(Hcr, QRectF(
                X_PADDING + cx0*FONT_WIDTH,
                Y_PADDING + cy0*FONT_HEIGHT,
                POS_WIDTH*FONT_WIDTH, POS_HEIGHT*FONT_HEIGHT));
        }
        *cx += POS_WIDTH;
        break;
    }
    case ELEM_CONTACTS: {
        ElemContacts *c = &leaf->d.contacts;
        BOOL pw = leaf->poweredAfter;
        if(c->negated) pw = !pw;
        poweredAfter = pw;
        BOOL sim = LiveView();   // 本地仿真或在线监视：都要画得电/失电外观
        ColorReferanceQ wireCol = sim ? (pw ? HighlightColours.simOn : HighlightColours.simOff)
                                      : HighlightColours.def;

        // 名称（及仿真变量注释）显示在触点上方
        CenterWithSpaces(Hcr, *cx, *cy, c->name, pw, TRUEQ, -LADDER_NAME_RAISE_PX);
        // 在线监视：登记双击命中 + 给被强制/有准备值的触点挂标记（CODESYS 式）
        NoteMonitorValue(*cx, *cy, c->name);
        DrawMonitorMark(Hcr, *cx, *cy, c->name);

        // 矢量触点符号：导线 + 两根竖杆；NC 触点加斜线，边沿触点标 P/N
        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        QColor wireClr = Hcr->pen().color();
        qreal mid = *cy + (POS_HEIGHT/2);
        qreal barMidPx = mid*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
        qreal x1 = *cx + 7.0, x2 = *cx + 10.0;
        if(ThisHighlighted)
            DrawSelectedBand(Hcr, ContactBarsRect(x1, x2, barMidPx)
                                 .adjusted(-2.0, -2.0, 2.0, 2.0));
        DrawLineF(Hcr, *cx - 1.0, mid, x1, mid);
        // 输出线止于本格末字符-1：与并联汇流竖线/后继元件输入线精确相接
        // （否则比汇流竖线长 1 字符，支路复接处出现豁口）
        DrawLineF(Hcr, x2, mid, *cx + POS_WIDTH - 1.0, mid);
        // 视口裁剪：符号本体（两杆/状态方块/标记）在落笔范围外就整块跳过
        const bool hit = CullHitCells(*cx - 1, *cy - 1,
                                      POS_WIDTH + 2, POS_HEIGHT + 2);
        const SymbolColours sc{HighlightColours.def, HighlightColours.boxFill,
                               HighlightColours.simOn, HighlightColours.slotFill};
        QRectF box;
        if(hit)
            box = DrawContactBars(Hcr, x1, x2, barMidPx, sc, sim, pw);
        // 标记：仿真得电的蓝底上反白（反白色取画布底色，两套主题都成立）；
        // 有状态方块时收在方块内，无方块时跨两杆
        QColor markClr = (sim && pw) ? QColor(HighlightColours.simBg) : wireClr;
        qreal barCxPx = (x1 + x2)/2.0*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
        if(c->negated) {
            if(!sim) {
                DrawLineF(Hcr, x1, mid + 0.75, x2, mid - 0.75);   // 内部自带裁剪
            } else if(hit) {
                Hcr->setRenderHint(QPainter::Antialiasing, true);
                Hcr->setPen(QPen(markClr));
                Hcr->drawLine(QLineF(box.left(), box.bottom(), box.right(), box.top()));
                Hcr->setRenderHint(QPainter::Antialiasing, false);
            }
        } else if(hit && (c->rising || c->falling)) {
            DrawBoxMark(Hcr, FixedWidthFont, barCxPx, mid,
                        c->rising ? "P" : "N", markClr);
        }

        *cx += POS_WIDTH;
        break;
    }
    case ELEM_OPEN: {
        // 断开：左右两个线头中间留缺口（LDmicro 原为 "+      +" 文字，
        // 与 CODESYS 风格的矢量符号不搭，改为直接画线）
        BOOL sim = LiveView();
        if(!ThisHighlighted) {
            UiPort::SetTextColorQ(Hcr, sim ? (poweredBefore ? HighlightColours.simOn
                                                           : HighlightColours.simOff)
                                          : HighlightColours.def);
        }
        qreal mid = *cy + (POS_HEIGHT/2);
        qreal cxm = *cx + POS_WIDTH/2.0;
        DrawLineF(Hcr, *cx - 1.0, mid, cxm - 2.5, mid);
        DrawLineF(Hcr, cxm + 2.5, mid, *cx + POS_WIDTH - 1.0, mid);
        *cx += POS_WIDTH;
        break;
    }

    case ELEM_SHORT: {
        // 短接：就是一根贯通的导线（线→线拉出来的连线即此元件）；
        // 选中时保留高亮色，否则按能量状态着色
        BOOL sim = LiveView();
        if(!ThisHighlighted) {
            UiPort::SetTextColorQ(Hcr, sim ? (poweredBefore ? HighlightColours.simOn
                                                           : HighlightColours.simOff)
                                          : HighlightColours.def);
        }
        qreal mid = *cy + (POS_HEIGHT/2);
        DrawLineF(Hcr, *cx - 1.0, mid, *cx + POS_WIDTH - 1.0, mid);
        *cx += POS_WIDTH;
        break;
    }

    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING: {
        // 矢量边沿触点：导线 + 竖杆，P/N 标识（无操作数）
        BOOL pw = leaf->poweredAfter;
        BOOL sim = LiveView();
        ColorReferanceQ wireCol = sim ? (pw ? HighlightColours.simOn : HighlightColours.simOff)
                                      : HighlightColours.def;
        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        QColor wireClr = Hcr->pen().color();
        qreal mid = *cy + (POS_HEIGHT/2);
        qreal barMidPx = mid*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
        qreal x1 = *cx + 7.0, x2 = *cx + 10.0;
        if(ThisHighlighted)
            DrawSelectedBand(Hcr, ContactBarsRect(x1, x2, barMidPx)
                                 .adjusted(-2.0, -2.0, 2.0, 2.0));
        DrawLineF(Hcr, *cx - 1.0, mid, x1, mid);
        DrawLineF(Hcr, x2, mid, *cx + POS_WIDTH - 1.0, mid);
        // 与触点一致的 CODESYS 风格竖杆 + 状态方块，P/N 标记居中反白
        if(CullHitCells(*cx - 1, *cy - 1, POS_WIDTH + 2, POS_HEIGHT + 2)) {
            const SymbolColours sc{HighlightColours.def, HighlightColours.boxFill,
                                   HighlightColours.simOn, HighlightColours.slotFill};
            DrawContactBars(Hcr, x1, x2, barMidPx, sc, sim, pw);
            DrawBoxMark(Hcr, FixedWidthFont,
                        (x1 + x2)/2.0*FONT_WIDTH + X_PADDING + FONT_WIDTH/2, mid,
                        (which == ELEM_ONE_SHOT_RISING) ? "P" : "N",
                        (sim && pw) ? QColor(HighlightColours.simBg) : wireClr);
        }

        *cx += POS_WIDTH;
        break;
    }
    case ELEM_COIL: {
        // 矢量线圈：名称（及变量注释）在上，左右圆弧构成线圈符号；
        // 取反线圈加斜线，S/R 线圈在弧内标注
        ElemCoil *c = &leaf->d.coil;
        BOOL pw = leaf->poweredAfter;
        BOOL sim = LiveView();
        ColorReferanceQ wireCol = sim ? (pw ? HighlightColours.simOn : HighlightColours.simOff)
                                      : HighlightColours.def;
        CenterWithSpaces(Hcr, *cx, *cy, c->name, pw, TRUEQ, -LADDER_NAME_RAISE_PX);
        // 在线监视：登记双击命中 + 强制/准备值标记（与触点同一口径）
        NoteMonitorValue(*cx, *cy, c->name);
        DrawMonitorMark(Hcr, *cx, *cy, c->name);

        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        QColor wireClr = Hcr->pen().color();
        qreal mid = *cy + (POS_HEIGHT/2);
        qreal cyPx = mid*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
        qreal cxm = *cx + POS_WIDTH/2.0;
        qreal centerPx = cxm*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
        // 线圈弧的像素外接框（与下面两处 ArcBand 的取点一致，也是命中排除用的
        // 符号本体，见 OnLeafGlyphAt）
        const QRectF coilGlyph = CoilGlyphRect(centerPx, cyPx);
        if(ThisHighlighted)
            DrawSelectedBand(Hcr, coilGlyph.adjusted(-2.0, -2.0, 2.0, 2.0));
        // 线圈右半段的引出线只在后面确实还有串联后继时才画：线圈是梯级的输出
        // 终点，CODESYS 参考图里"（ ）"右侧就是空的（弧的右缘＝走线末端）。无条
        // 件画出来会有两个副作用：① 线圈看着"没放到最后"（弧后面永远拖一截）；
        // ② 那截线登记成走线段后，段端点会凭空多出一枚连接点菱形。
        BOOL coilHasSuccessor = FALSEQ;
        {
            auto plc = _control->GetProg();
            for(int ri = 0; ri < plc->numRungs && !coilHasSuccessor; ri++)
                coilHasSuccessor = (StCallFindSuccessor(ELEM_SERIES_SUBCKT,
                                            plc->rungs[ri], leaf) == 1);
        }
        DrawLineF(Hcr, *cx - 1.0, mid, cxm - 1.5, mid);
        if(coilHasSuccessor)
            DrawLineF(Hcr, cxm + 1.5, mid, *cx + POS_WIDTH - 1.0, mid);
        // 线圈符号 "( )"：与触点竖杆同宽的填充弧带（浅色填充 + 深色描边，
        // 描边不随得电变色），弧带是斜线轮廓必须开抗锯齿；仿真态两弧之间
        // 画独立状态方块（得电蓝 / 失电白），非仿真态不画。
        const qreal bandW = 3.0, coilBoxW = 13.0, coilBoxH = 22.0;
        QRectF coilBox(centerPx - coilBoxW/2.0, cyPx - coilBoxH/2.0,
                       coilBoxW, coilBoxH);
        // 视口裁剪：线圈符号（状态方块 + 两条弧带 + 标记）在落笔范围外就整块跳过
        const bool hit = CullHitCells(*cx - 1, *cy - 1, POS_WIDTH + 2, POS_HEIGHT + 2);
        Hcr->setPen(QPen(HighlightColours.def));
        Hcr->setRenderHint(QPainter::Antialiasing, false);
        if(sim && hit) {
            Hcr->setBrush(pw ? QColor(HighlightColours.simOn)
                             : QColor(HighlightColours.slotFill));
            Hcr->drawRect(coilBox);
        }
        if(hit) {
            QPainterPath arcs;
            arcs.addPath(ArcBand(QRectF(centerPx - 12, cyPx - 13, 14, 26), 90, 180, bandW));
            arcs.addPath(ArcBand(QRectF(centerPx - 2, cyPx - 13, 14, 26), 270, 180, bandW));
            Hcr->setRenderHint(QPainter::Antialiasing, true);
            Hcr->setBrush(QColor(HighlightColours.boxFill));
            Hcr->drawPath(arcs);
            Hcr->setBrush(Qt::NoBrush);
        }
        // 标记：仿真得电的蓝底上反白（反白色取画布底色，两套主题都成立）
        QColor markClr = (sim && pw) ? QColor(HighlightColours.simBg) : wireClr;
        if(c->negated) {
            if(!sim) {
                DrawLineF(Hcr, cxm - 0.6, mid + 0.8, cxm + 0.6, mid - 0.8);  // 自带裁剪
            } else if(hit) {
                Hcr->setPen(QPen(markClr));
                Hcr->drawLine(QLineF(coilBox.left(), coilBox.bottom(),
                                     coilBox.right(), coilBox.top()));
            }
        } else if(hit && (c->setOnly || c->resetOnly || c->rising || c->falling)) {
            // S/R 与 IEC 的边沿线圈 P/N 共用一个弧内标记位（五种形态互斥）
            DrawBoxMark(Hcr, FixedWidthFont, centerPx, mid,
                        c->setOnly ? "S"
                                   : c->resetOnly ? "R" : (c->rising ? "P" : "N"),
                        markClr);
        }
        // 标记画完恢复走线笔，右母线引出段仍按能量着色
        Hcr->setPen(QPen(wireClr));
        Hcr->setRenderHint(QPainter::Antialiasing, false);
        // 线圈是梯级的输出终点：CODESYS 里线圈之后不再画线（参考图里 Coil 后面是空的，
        // 所以线圈永远是走线上最后一个元件）。
        //
        // 旧代码无条件画到 ColsAvailable*POS_WIDTH，而 ColsAvailable 是
        // max(内容宽度, ScreenColsAvailable()) —— 被屏幕宽度撑大，于是线圈哪怕是
        // 最后一个元件，也永远拖一条横贯到右母线的空线，看着就是"线圈没放到最后"。
        // 只有线圈后面确实还有串联后继（中间态）时才补这一段，把后继接上。
        if(coilHasSuccessor && *cx + POS_WIDTH < ColsAvailable*POS_WIDTH) {
            DrawLineF(Hcr, *cx + POS_WIDTH - 1.0, mid,
                      ColsAvailable*POS_WIDTH - 0.7, mid);
        }

        *cx += POS_WIDTH;
        break;
    }
    // 各类指令方块：定时器/计数器/比较/运算/传送/功能指令/格式化字符串/
    // ST 功能块与函数调用，统一按 CODESYS 风格绘制（详见 DrawInsnBox）；
    // 双击编辑行为不变。
    case ELEM_TON:
    case ELEM_TOF:
    case ELEM_RTO:
    case ELEM_CTU:
    case ELEM_CTD:
    case ELEM_CTC:
    case ELEM_EQU:
    case ELEM_NEQ:
    case ELEM_GRT:
    case ELEM_GEQ:
    case ELEM_LES:
    case ELEM_LEQ:
    case ELEM_ADD:
    case ELEM_SUB:
    case ELEM_MUL:
    case ELEM_DIV:
    case ELEM_MOD:
    case ELEM_SHL:
    case ELEM_SHR:
    case ELEM_ROL:
    case ELEM_ROR:
    case ELEM_AND:
    case ELEM_OR:
    case ELEM_XOR:
    case ELEM_NOT:
    case ELEM_NEG:
    case ELEM_MOVE:
    case ELEM_RS:
    case ELEM_RES:
    case ELEM_SHIFT_REGISTER:
    case ELEM_LOOK_UP_TABLE:
    case ELEM_RANGE:
    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP:
    case ELEM_ST_CALL:
        DrawInsnBox(Hcr, *cx, *cy, which, leaf, poweredBefore, poweredAfter);
        *cx += InsnBoxCols(which, leaf)*POS_WIDTH;
        break;

    default:
        poweredAfter = DrawEndOfLine(Hcr, which, leaf,
                                     cx, cy, poweredBefore);
        break;
    }

    // 记下本元件画完后的右缘（px，方块自己在 DrawInsnBox 末尾登记）：后继指令
    // 方块的"框外操作数方块"要按它避让，否则那方块会压在前一个元件的走线上
    // （贴在一起的观感就是这么来的；避不开时方块会改到框内画）
    if(!m_ghostDraw && InsnBoxRows(which, leaf) == 0 && *cx > cx0)
        m_lastInsnBoxRight = (*cx - 1)*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;

    // And now we can enter the element into the display matrix so that the
    // UI routines know what element is at position (gx, gy) when the user
    // clicks there, and so that we know where to put the cursor if this
    // element is selected.

    // Don't use original cx0, as an end of line element might be further
    // along than that.
    cx0 = *cx - POS_WIDTH;

    // 幽灵绘制只出像素：显示矩阵是命中/光标的真值表且只在整幅重建时清空，
    // 被幽灵占格会让后续点击选中一个已销毁的草稿叶
    int gx = cx0/POS_WIDTH;
    int gy = cy0/POS_HEIGHT;
    int xadj = 0;
    int boxRows = InsnBoxRows(which, leaf);
    if(m_ghostDraw) return poweredAfter;

    if(CheckBoundsUndoIfFails(gx, gy)) return FALSEQ;
    if(DM_OUT_OF_BOUNDS(gx, gy)) {
        ReportRungTooWideOnce(gx, gy);
        return FALSEQ;
    }
    auto& DisplayMatrix=_control->GetCircuit()->GetDisplayMatrix();
    auto& DisplayMatrixWhich=_control->GetCircuit()->GetDisplayMatrixWhich();
    DisplayMatrix[gx][gy] = leaf;
    DisplayMatrixWhich[gx][gy] = which;

    if(boxRows > 0) {
        // 指令方块占 InsnBoxCols 列（2 或 3）× boxRows 行：覆盖到的显示矩阵
        // 单元全部登记，供点选/光标/并联连线判断
        int boxCols = InsnBoxCols(which, leaf);
        int gxBox = *cx/POS_WIDTH - boxCols;
        int gyBox = cy0/POS_HEIGHT;
        for(int r = 0; r < boxRows; r++) {
            for(int cc = 0; cc < boxCols; cc++) {
                int gxx = gxBox + cc;
                int gyy = gyBox + r;
                if(gxx >= 0 && gxx < DISPLAY_MATRIX_X_SIZE &&
                   gyy >= 0 && gyy < DISPLAY_MATRIX_Y_SIZE) {
                    DisplayMatrix[gxx][gyy] = leaf;
                    DisplayMatrixWhich[gxx][gyy] = which;
                }
            }
        }
        xadj = (boxCols - 1)*POS_WIDTH*FONT_WIDTH;
    }

    if(which == ELEM_COMMENT) {
        // 注释横铺整行是**画法**，显示矩阵却只有 32 列：登记只能到表宽为止。
        // ColsAvailable 是布局宽度（取"最宽一行"与"屏幕还放得下几列"的较大者），
        // 缩小视图时能远超 32 —— 原来这个循环照它跑，是直接踩数组越界。
        const int regCols = ColsAvailable < DISPLAY_MATRIX_X_SIZE
                                ? ColsAvailable : DISPLAY_MATRIX_X_SIZE;
        for(int i = 0; i < regCols; i++) {
            DisplayMatrix[i][gy] = leaf;
            DisplayMatrixWhich[i][gy] = ELEM_COMMENT;
        }
        xadj = (ColsAvailable-1)*POS_WIDTH*FONT_WIDTH;
    }

    int x0 = X_PADDING + cx0*FONT_WIDTH;
    int y0 = Y_PADDING + cy0*FONT_HEIGHT;

    if(leaf->selectedState != SELECTED_NONE && leaf == _control->GetCircuit()->GetSelected()) {
        SelectionActive = TRUEQ;
        // 选中元件的像素外接框，只用来把选中滚进视口（见 ScrollSelectedIntoView）。
        // 这里以前还顺手算出插入点矩形给闪烁光标用，CODESYS 没有那个东西，已删。
        SelectedPxRect = QRect(x0, y0, (POS_WIDTH + xadj)*FONT_WIDTH,
                               (boxRows > 0 ? boxRows : 1)*FONT_HEIGHT);
    }

    return poweredAfter;
}
//-----------------------------------------------------------------------------
// Draw a particular subcircuit with its top left corner at *cx and *cy (in
// characters). If it is a leaf element then just print it and return; else
// loop over the elements of the subcircuit and call ourselves recursively.
// At the end updates *cx and *cy.
//
// In simulation mode, returns TRUE the circuit is energized after the given
// element, else FALSE. This is needed to colour all the wires correctly,
// since the colouring indicates whether a wire is energized.
//-----------------------------------------------------------------------------
BOOL DrawWidget::DrawElement(PainterPtr Hcr, int which, void *elem,
                             int *cx, int *cy, BOOL poweredBefore)
{
    BOOL poweredAfter;

    int cx0 = *cx, cy0 = *cy;
    ElemLeaf *leaf = static_cast<ElemLeaf *>(elem);
    UiPort::SetBkColorQ(this,Hcr, _control->IsSimulate() ? HighlightColours.simBg :
                                                  HighlightColours.bg);
    NormText(Hcr);

    // 同上：选线期间元件高亮让位（同一口径，两处不能各自漂移）
    if(!_control->IsSimulate() && !HasWireSelection() &&
        (elem == _control->GetCircuit()->GetSelected() ||
         _control->GetCircuit()->IsMultiSelected(leaf)))
    {
        EmphText(Hcr);
        ThisHighlighted = TRUEQ;
    } else {
        ThisHighlighted = FALSEQ;
    }

    switch(which) {
    case ELEM_SERIES_SUBCKT: {
        int i;
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        poweredAfter = poweredBefore;
        for(i = 0; i < s->count; i++) {
            poweredAfter = DrawElement(Hcr, s->contents[i].which,
                                       s->contents[i].d.any, cx, cy, poweredAfter);
        }
        break;
    }
    case ELEM_PARALLEL_SUBCKT: {
        int i;
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);

        // 喂养模式（CODESYS 多引脚功能块样式）：分支画在左、方块画在右，
        // 分支 k 从末端水平直拉到方块第 k 个输入引脚的行（无跳线）；
        // 行 0 = 梯级能量行，从左母线直连进方块。不做右母线复接。
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(p, &feedBox, &feedWhich)) {
            int maxBranchW = 0;
            for(i = 0; i < p->count-1; i++) {
                int w = CountWidthOfElement(p->contents[i].which,
                                            p->contents[i].d.any, cx0/POS_WIDTH);
                if(w > maxBranchW) maxBranchW = w;
            }
            if(maxBranchW < 1) maxBranchW = 1;
            int boxCols = InsnBoxCols(feedWhich, feedBox);
            int boxCx = cx0 + maxBranchW*POS_WIDTH;

            BoxFedInput fed[16];
            const int fedN = BoxFedInputs(feedWhich, feedBox, fed, 16);
            QList<QPair<QString, QString>> ins, outs;
            QString type, instance;
            InsnBoxSpec(feedWhich, feedBox, &type, &instance, ins, outs);
            // 能量行：左母线直连到方块入线（框内自画 cx-1 → 左缘的入线段）
            PoweredText(Hcr, poweredBefore);
            DrawLineF(Hcr, cx0 - 1.0, cy0 + (POS_HEIGHT/2),
                      boxCx - 1.0, cy0 + (POS_HEIGHT/2));

            // 左侧汇流竖线：从梯级能量面通到最深分支的行（引脚行对齐，无分支的
            // 行由竖线直接穿过）。一次画到底，两端都精确落在走线面上：以前按
            // VerticalWire（画 3 行长 = POS_HEIGHT 的行距）逐行叠画，而喂养模式
            // 的行距是 INSN_PIN_PITCH(2)，叠加后上端比能量面高出一整行 —— 竖线
            // 戳到 EN 那一行上面去（用户："会连接到 EN 上面去"）。逐段画还让
            // 每段端点各登记一次，连接点菱形成串。
            int maxRow = 0;
            for(int k = 0; k < p->count-1; k++) {
                int r = FedPinRow(ins, fed, fedN, k);
                if(r > maxRow) maxRow = r;
            }
            // 竖线落在左母线那一列（并联块就贴在母线之后）时不画：母线是通高实心
            // 条，本来就把各条腿连好了，画出来只是把它登记成一段可命中的竖线
            //（与普通并联的复接竖线同一口径，见下方 "cx0 - 1 >= 0" 那条）
            if(cx0 - 1 >= 0 && maxRow >= 1) {
                PoweredText(Hcr, poweredBefore);
                DrawLine(Hcr, cx0 - 1, cy0 + (POS_HEIGHT/2),
                         cx0 - 1, cy0 + maxRow*INSN_PIN_PITCH + 1);
            }

            // 各分支：画在自己的引脚行上（行号取自喂养形参 → 引脚表，行距
            // INSN_PIN_PITCH 与盒内引脚一致），末端直拉到方块左缘的引脚行。
            // 收线留到分支画完之后统一落笔（终点要用分支画完后的避让基准，
            // 见下），先把每条腿的起笔列/行号/能量态记下来。
            qreal legEndC[16];
            int legRow[16];
            BOOL legPowered[16];
            // 与 BoxFedInput 的容量同源：超出这个数的腿喂不进形参，FedPinRow
            // 只会退化成 k+1 的假行号，不再记收线数据（元件本体照旧画）
            const int legMax = 16;
            for(i = 0; i < p->count-1; i++) {
                int row = FedPinRow(ins, fed, fedN, i);
                *cx = cx0;
                *cy = cy0 + row*INSN_PIN_PITCH;
                BOOL poweredThis = DrawElement(Hcr, p->contents[i].which,
                                               p->contents[i].d.any, cx, cy,
                                               poweredBefore);
                if(i < legMax) {
                    legEndC[i] = *cx - 1.0;
                    legRow[i] = row;
                    legPowered[i] = poweredThis;
                }
                if(row >= 1) PoweredText(Hcr, poweredThis);
            }

            // 方块真实框缘：有未喂养输入实参时，框外实参方块会把框缘右移让位
            // （InsnBoxLeftEdgeC 与 DrawInsnBox 同一条算式）。必须在**分支全部
            // 画完之后**取：分支里的元件（走线叶、指令盒）都会把
            // m_lastInsnBoxRight 推到自己右缘，方块左缘据此右移 —— 在分支之前
            // 取，量到的是移位前的旧框缘，收线止在框缘左侧，支路看起来就是
            // "差一截没进框"。取完立刻画方块，中间不夹别的指令盒绘制，两处
            // 取值才一致。helper 量宽会切画笔字体，用完恢复。
            const QFont fontSaved = Hcr->font();
            const qreal boxEdgeC = InsnBoxLeftEdgeC(Hcr, feedWhich, feedBox,
                                                    boxCx);
            Hcr->setFont(fontSaved);

            // 收线：起笔在分支末列-1（分支内元件的出线止于自己的末列-1，字符
            // 栅格右移 1 字符收线，从末列起画会留下 1 字符豁口），收笔在真实
            // 框缘 boxEdgeC，与引脚引线/框边相接。行走线 = 文字行+1（与盒内
            // wireRow 同式），正好接住分支元件自身画在 *cy+1 的导线与方块的
            // 第 row 号引脚线
            for(i = 0; i < legMax; i++) {
                if(legRow[i] < 1) continue;
                PoweredText(Hcr, legPowered[i]);
                DrawLineF(Hcr, legEndC[i], cy0 + legRow[i]*INSN_PIN_PITCH + 1,
                          boxEdgeC, cy0 + legRow[i]*INSN_PIN_PITCH + 1);
            }

            // 方块本体：行 0 与梯级同行，画在分支右侧
            *cx = boxCx;
            *cy = cy0;
            poweredAfter = DrawElement(Hcr, feedWhich, feedBox, cx, cy,
                                       poweredBefore);

            *cx = cx0 + (maxBranchW + boxCols)*POS_WIDTH;
            *cy = cy0;
            break;
        }

        int widthMax = CountWidthOfElement(which, elem, (*cx)/POS_WIDTH);
        int heightMax = CountHeightOfElement(which, elem);

        poweredAfter = FALSEQ;

        int lowestPowered = -1;
        int downBy = 0;
        auto& DisplayMatrix=_control->GetCircuit()->GetDisplayMatrix();
        auto& DisplayMatrixWhich=_control->GetCircuit()->GetDisplayMatrixWhich();
        for(int i = 0; i < p->count; i++) {
            BOOL poweredThis;
            // 这里**不再**给"选中元件所在的那条并联腿"垫整条腿的色带。那种色带
            // 的宽度取的是分支全宽（从左侧汇流竖线一直画到右侧汇流竖线），于是
            // 元件左右两段走线都被圈进了同一个方框里，看着就是"线也被一起选中
            // 了"（用户："为什么我点选并行的时候会一起选择两边的线？"）。
            // 选中项由元件自己的选中带指明即可（DrawElement 里按符号本体画，
            // 触点＝两根竖杆的框、线圈＝那段弧），腿的归属靠上下移动分支来体现。
            poweredThis = DrawElement(Hcr, p->contents[i].which,
                                      p->contents[i].d.any, cx, cy, poweredBefore);

            if(_control->IsSimulate()) {
                if(poweredThis) poweredAfter = TRUEQ;
                PoweredText(Hcr, poweredThis);
            }

            while((*cx - cx0) < widthMax*POS_WIDTH) {
                int gx = *cx/POS_WIDTH;
                int gy = *cy/POS_HEIGHT;

                if(CheckBoundsUndoIfFails(gx, gy)) return FALSEQ;

                if(DM_OUT_OF_BOUNDS(gx, gy)) {
                    ReportRungTooWideOnce(gx, gy);
                    return FALSEQ;
                }
                DisplayMatrix[gx][gy] = _control->GetCircuit()->GetDisplayMatrixFiller();
                DisplayMatrixWhich[gx][gy] = ELEM_PADDING;

                //                    char buf[256];
                //                    int j;
                //                    for(j = 0; j < POS_WIDTH; j++) {
                //                        buf[j] = '-';
                //                    }
                //                    buf[j] = '\0';
                //DrawChars(Hcr, *cx, *cy + (POS_HEIGHT/2), buf);
                DrawLine(Hcr,*cx-1,*cy + (POS_HEIGHT/2),*cx+POS_WIDTH-1,*cy + (POS_HEIGHT/2));
                *cx += POS_WIDTH;
            }

            *cx = cx0;
            int justDrewHeight = CountHeightOfElement(p->contents[i].which,
                                                      p->contents[i].d.any);
            *cy += POS_HEIGHT*justDrewHeight;

            downBy += justDrewHeight;
            if(poweredThis) {
                lowestPowered = downBy - 1;
            }
        }
        *cx = cx0 + POS_WIDTH*widthMax;
        *cy = cy0;

        int j;
        BOOL needWire;

        if(*cx/POS_WIDTH != ColsAvailable) {
            needWire = FALSEQ;
            for(j = heightMax - 1; j >= 1; j--) {
                if(j <= lowestPowered) PoweredText(Hcr, poweredAfter);
                if(DisplayMatrix[*cx/POS_WIDTH - 1][*cy/POS_HEIGHT + j]) {
                    needWire = TRUEQ;
                }
                if(needWire) VerticalWire(Hcr, *cx - 1, *cy + j*POS_HEIGHT);
            }
            // stupid special case
            if(lowestPowered == 0 && _control->IsSimulate()) {
                EmphText(Hcr);
                DrawChars(Hcr, *cx - 1, *cy + (POS_HEIGHT/2), "+", poweredAfter);
            }
        }

        PoweredText(Hcr, poweredBefore);
        needWire = FALSEQ;
        for(j = heightMax - 1; j >= 1; j--) {
            if(DisplayMatrix[cx0/POS_WIDTH][*cy/POS_HEIGHT + j]) {
                needWire = TRUEQ;
            }
            // 并联块贴左母线时（cx0 == 0）这条复接竖线落在母线那一列（字符列
            // -1），整条被通高的母线实心条盖住：画出来只是把母线加宽 1px，却把
            // 它登记成一条"能不能选中的走线" —— 于是母线上凭空多出一段可命中的
            // 竖线（点母线会选中一大截竖线、控制点里也多一枚压在母线上的菱形）。
            // 母线本身就把两条腿连好了，这里直接不画。
            if(needWire && cx0 - 1 >= 0)
                VerticalWire(Hcr, cx0 - 1, *cy + j*POS_HEIGHT);
        }

        break;
    }
    default:
        poweredAfter = DrawLeaf(Hcr, which, leaf, cx, cy, poweredBefore);
        break;
    }

    NormText(Hcr);
    return poweredAfter;
}

//-----------------------------------------------------------------------------
// Draw the rung that signals the end of the program. Kind of useless but
// do it anyways, for convention.
//-----------------------------------------------------------------------------
void DrawWidget::DrawEndRung(PainterPtr Hcr, int cx, int cy)
{
    int i;
    char *str = Lang::Tr("[END]");
    int lead = (POS_WIDTH - strlen(str))/2;
    ThisHighlighted = TRUEQ;
    if(m_cullActive) {
        // 视口裁剪：[END] 标记（横线 + 文字画在 cy+POS_HEIGHT/2 那一行）整块
        // 都在落笔范围外就跳过。判定带要罩住文字的下缘（基线 + 下伸部），
        // 否则分幅重绘压到文字下半截时标记被跳过、该带只剩背景色。
        const QRectF band(0, cy*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT,
                          ColsAvailable*POS_WIDTH*FONT_WIDTH + X_PADDING,
                          5*FONT_HEIGHT);
        if(!m_cullRect.intersects(band.toAlignedRect()))
            return;
    }
    qreal offset=0.2;
    DrawLineF(Hcr,cx-1,cy + (POS_HEIGHT/2),cx+lead-offset,cy + (POS_HEIGHT/2));
    DrawChars(Hcr, cx + lead, cy + (POS_HEIGHT/2), str,false);
    i=lead+strlen(str);
    DrawLineF(Hcr,cx+i-1+offset,cy + (POS_HEIGHT/2),cx+ColsAvailable*POS_WIDTH-1,cy + (POS_HEIGHT/2));

}

constexpr int X_RIGHT_PADDING = 30;//-----------------------------------------------------------------------------
// 把选中的元件滚进视口。只在选中位置变了的时候动滚动条——绘制末尾调到这里，
// 滚动又会触发一次重绘，不加这道闸会自己和自己转。
//-----------------------------------------------------------------------------
void DrawWidget::ScrollSelectedIntoView()
{
    if(qEnvironmentVariableIsSet("LD_NO_SCROLLSEL")) return;   // 排障用
    if(SelectedPxRect.isNull()) {
        LastScrolledRect = QRect();
        return;
    }
    if(SelectedPxRect == LastScrolledRect)
        return;
    LastScrolledRect = SelectedPxRect;

    // ensureVisible 吃的是视口像素：内容坐标 × 缩放
    const QRect wr = ToWidget(SelectedPxRect);
    _control->GetScrollArea()->ensureVisible(wr.center().x(), wr.center().y(),
                                             wr.width(), wr.height());
}
void DrawWidget::DrawLine(PainterPtr Hcr, int sx, int sy, int dx, int dy)
{
    int x0 = sx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    int y0 = sy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    int x1 = dx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    int y1 = dy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    if(m_cullActive) {
        // 落笔范围之外：连走线登记一起跳过——区外的线点不到也用不上
        const QRectF box(QPointF(qMin(x0, x1) - 2.0, qMin(y0, y1) - 2.0),
                         QPointF(qMax(x0, x1) + 2.0, qMax(y0, y1) + 2.0));
        if(!m_cullRect.intersects(box.toAlignedRect()))
            return;
    }
    Hcr->drawLine(x0,y0,x1,y1);
    if(y0 == y1) NoteWireSpan(y0, x0, x1);
    else if(x0 == x1) NoteWireSpanV(x0, y0, y1);
}
void DrawWidget::DrawLineF(PainterPtr Hcr, qreal sx, qreal sy, qreal dx,qreal dy)
{
    qreal x0 = sx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    qreal y0 = sy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    qreal x1 = dx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    qreal y1 = dy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    QLineF line(x0,y0,x1,y1);
    if(m_cullActive) {
        const QRectF box(QPointF(qMin(x0, x1) - 2.0, qMin(y0, y1) - 2.0),
                         QPointF(qMax(x0, x1) + 2.0, qMax(y0, y1) + 2.0));
        if(!m_cullRect.intersects(box.toAlignedRect()))
            return;
    }
    Hcr->drawLine(line);
    if(y0 == y1) NoteWireSpan(y0, x0, x1);
    else if(x0 == x1) NoteWireSpanV(x0, y0, y1);
}
//-----------------------------------------------------------------------------
// Output a string to the screen at a particular location, in character-
// sized units.
//-----------------------------------------------------------------------------
void DrawWidget::DrawChars(PainterPtr Hcr, int cx, int cy, const char *str, bool powered,
                           int yPxOffset)
{
    if(cy < -2) return;
    // 视口裁剪：整串都在本帧落笔范围之外就直接返回。逐字符 TextOut 是整幅
    // 绘制里最贵的一笔，大程序滚动卡顿主要就压在这里。
    if(m_cullActive) {
        const int len = (int)strlen(str);
        if(len > 0) {
            const QRectF box(cx*FONT_WIDTH + X_PADDING - FONT_WIDTH,
                             cy*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT + yPxOffset,
                             (len + 2)*FONT_WIDTH, 3*FONT_HEIGHT);
            if(!m_cullRect.intersects(box.toAlignedRect()))
                return;
        }
    }

    ColorReferanceQ prev;
    BOOL firstTime = TRUEQ;
    BOOL inNumber = FALSEQ;
    BOOL inComment = FALSEQ;
    int inBrace = 0;
    for(; *str; str++, cx++) {
        int x = cx * FONT_WIDTH + X_PADDING;
        int y = cy * FONT_HEIGHT + Y_PADDING + yPxOffset;

        BOOL hiOk = !((_control->IsSimulate()&&(powered))|| ThisHighlighted);
       if(strchr("{}[]", *str) && hiOk && !inComment)  {
           if(*str == '{' || *str == '[') inBrace++;
           if(inBrace == 1) {
               prev=UiPort::GetTextColorQ(Hcr);
               UiPort::SetTextColorQ(Hcr, HighlightColours.punct);
               UiPort::TextOutQ(this, Hcr, x, y, str, 1);
               UiPort::SetTextColorQ(Hcr, prev);
           } else {
               UiPort::TextOutQ(this, Hcr, x, y, str, 1);
           }
           if(*str == ']' || *str == '}') inBrace--;
        } else if((
                      (isdigit(*str) && (firstTime || isspace(str[-1])
                                         || str[-1] == ':' || str[-1] == '[')) ||
                      (*str == '-' && isdigit(str[1]))) && hiOk && !inComment)
        {
            prev = UiPort::GetTextColorQ(Hcr);
            UiPort::SetTextColorQ(Hcr, HighlightColours.lit);
            UiPort::TextOutQ(this, Hcr, x, y, str, 1);
            UiPort::SetTextColorQ(Hcr, prev);
            inNumber = TRUEQ;
        } else if(*str == '\x01') {
            cx--;
            if(hiOk) {
                prev = UiPort::GetTextColorQ(Hcr);
                UiPort::SetTextColorQ(Hcr, HighlightColours.op);
            }
        } else if(*str == '\x02') {
            cx--;
            if(hiOk) {
                UiPort::SetTextColorQ(Hcr, prev);
                inComment = FALSEQ;
            }
        } else if(*str == '\x03') {
            cx--;
            if(hiOk) {
                prev = UiPort::GetTextColorQ(Hcr);
                UiPort::SetTextColorQ(Hcr, HighlightColours.comment);
                inComment = TRUEQ;
            }
            QByteArray arr=str;
            auto bytes=arr.split('\x02');
            if(!bytes.empty()){
                auto s=bytes[0].mid(1);
                Hcr->drawText(x, y, QString::fromUtf8(s));
                str+=s.size();
                cx+=s.size();
            }
            if(hiOk){
                UiPort::SetTextColorQ(Hcr, prev);
                inComment = FALSEQ;
            }
        } else if(inNumber) {
            if(isdigit(*str) || *str == '.') {
                prev = UiPort::GetTextColorQ(Hcr);
                UiPort::SetTextColorQ(Hcr, HighlightColours.lit);
                UiPort::TextOutQ(this, Hcr, x, y, str, 1);
                UiPort::SetTextColorQ(Hcr, prev);
            } else {
                UiPort::TextOutQ(this, Hcr, x, y, str, 1);
                inNumber = FALSEQ;
            }
        } else {
            UiPort::TextOutQ(this, Hcr, x, y, str, 1);
        }

        firstTime = FALSEQ;
    }
}

//-----------------------------------------------------------------------------
// Total number of columns that we can display in the given amount of
// window area. Need to leave some slop on the right for the scrollbar, of
// course.
//-----------------------------------------------------------------------------
int DrawWidget::ScreenColsAvailable(void)
{
    // 换算成内容像素：widget 尺寸是"内容尺寸×缩放"，不除回来会算出错误的列数
    int rw = qRound(width() / m_zoom);

    return (rw - (X_PADDING + X_RIGHT_PADDING)) / (POS_WIDTH*FONT_WIDTH);
}

//-----------------------------------------------------------------------------
// Total number of columns that we can display in the given amount of
// window area. Need to leave some slop on the right for the scrollbar, of
// course, and extra slop at the bottom for the horiz scrollbar if it is
// shown.
//-----------------------------------------------------------------------------
int DrawWidget::ScreenRowsAvailable(void)
{
    int adj;
    /*if(ScrollXOffsetMax == 0) {
        adj = 0;
    } else {*/
    adj = 18;
    // }
    // GetIOListTop 是父布局给的视口像素：除回缩放才是内容像素
    return (qRound(_control->GetIOListTop() / m_zoom) - Y_PADDING - adj)
           / (POS_HEIGHT*FONT_HEIGHT);
}

void DrawWidget::timerEvent(QTimerEvent *event)
{

    if(event->timerId() == _control->GetSimulateTimer())
    {
        _control->GetSimulate()->PlcCycleTimer(FALSEQ);
    }
}
void DrawWidget::SelectedAfterNextPaint(int x,int y)
{
    SelectedGxAfterNextPaint=x;
    SelectedGyAfterNextPaint=y;
}
//-----------------------------------------------------------------------------
// Paint the ladder logic program to the screen. While drawing we note the
// pixel rect of the selected element so the tail of this function can scroll
// it into view. Not allowed to draw deeper than IoListTop, as we would run
// in to the I/O listbox.
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 视口裁剪 + 多缓冲渲染的实际实现，见 drawwindow.h 里的成员说明。
//-----------------------------------------------------------------------------
// 内容版本：编辑/仿真刷新（update()/repaint()/UpdateRequest）一次 +1，
// 任何绘制结果一旦和这个版本绑定，版本变了就必须重画
void DrawWidget::MarkContentDirty(void)
{
    ++m_contentVersion;
    if(m_contentVersion == 0) m_contentVersion = 1;
    m_matrixValid = false;   // 显示矩阵要按新内容整幅重建
    // 内容一变，走线段的几何就可能变；而且改内容的那些路径（键盘走格、菜单插入、
    // 撤销/重做、删元件）多半同时动了插入锚点。线选中一律自动解除 —— 否则它会
    // 一直把元件选中态压着不画，看起来像"元件选不中了"。
    // 注意：点选走线的入口要先 MarkContentDirty 再 SelectWireAt，不能反。
    m_wireSelActive = false;
    // 引脚引线的选中同样作废：m_pinSelBox 也是 ElemLeaf*，模型一重建就是悬垂
    ClearPinSelection();
    // 插入点目标同样要跟着作废：m_spotTarget 是模型里的 ElemLeaf*，撤销/重做/
    // 装载会整棵重建模型把旧叶释放掉，而 DrawInsertMarkers 每帧都要拿它算
    // LeafPixelRect —— 留着就是悬垂指针，下一次重绘直接读已释放内存（⑩(c) 那个
    // 间歇段错误：日志总是停在 spot_yellow 一连串 mc->Undo() 之后）。清掉是安全
    // 的一侧：拖动中每次 mouseMoveEvent 都会重跑 ProbeSpot 把标记补回来。
    ClearSpot();
}

void DrawWidget::update() { MarkContentDirty(); QWidget::update(); }
void DrawWidget::update(const QRect &r) { MarkContentDirty(); QWidget::update(r); }
void DrawWidget::update(const QRegion &r) { MarkContentDirty(); QWidget::update(r); }
void DrawWidget::update(int x, int y, int w, int h)
{
    MarkContentDirty();
    QWidget::update(x, y, w, h);
}
void DrawWidget::repaint() { MarkContentDirty(); QWidget::repaint(); }
void DrawWidget::repaint(const QRect &r) { MarkContentDirty(); QWidget::repaint(r); }
void DrawWidget::repaint(const QRegion &r) { MarkContentDirty(); QWidget::repaint(r); }
void DrawWidget::repaint(int x, int y, int w, int h)
{
    MarkContentDirty();
    QWidget::repaint(x, y, w, h);
}

bool DrawWidget::event(QEvent *event)
{
    // QWidget::update() 不是虚函数，经 QWidget* 调用的那条路径靠这里兜住：
    // 更新请求意味着"离屏缓冲可能旧了"，作废缓冲并按新内容重画一次。
    // 注意只作废到"缓冲 + 显示矩阵"这一层，**不走 MarkContentDirty** ——
    // 更新请求不代表模型动了，走线/引脚选中与插入点还指向活着的叶，跟着
    // 作废是过度反应：用户点完引脚引线，一条迟到的 UpdateRequest 就会把
    // 选中清掉，紧接着的 Ctrl+K（插入触点）就此落空。
    if(event->type() == QEvent::UpdateRequest) {
        ++m_contentVersion;
        if(m_contentVersion == 0) m_contentVersion = 1;
        m_matrixValid = false;
    }
    // 导线选中时把 Del 从"删除元件"的 QAction 快捷键那里抢过来
    //（ShortcutOverride 先于 QAction 快捷键触发），改走导线删除语义
    if(event->type() == QEvent::ShortcutOverride && HasWireSelection() &&
       !_control->IsSimulate() && !_control->IsMonitor()) {
        QKeyEvent *ke = static_cast<QKeyEvent *>(event);
        if(ke->key() == Qt::Key_Delete && !ke->modifiers()) {
            event->accept();
            return true;
        }
        // 选中的是"位输入引脚引线"时，Ctrl+K（插入触点）也不再走 QAction：
        // 改成"把这个 BOOL 形参变成挂触点的喂养支路"（见 keyPressEvent）
        if(HasPinSelection() && ke->key() == Qt::Key_K &&
           (ke->modifiers() & Qt::ControlModifier) &&
           !(ke->modifiers() & ~Qt::ControlModifier)) {
            event->accept();
            return true;
        }
    }
    return QWidget::event(event);
}

void DrawWidget::changeEvent(QEvent *event)
{
    switch(event->type()) {
    case QEvent::FontChange:
    case QEvent::ApplicationFontChange:
    case QEvent::PaletteChange:
    case QEvent::ApplicationPaletteChange:
    case QEvent::StyleChange:
    case QEvent::ThemeChange:
        MarkContentDirty();   // 字体/配色变了：旧位图不可用
        break;
    default:
        break;
    }
    QWidget::changeEvent(event);
}

//-----------------------------------------------------------------------------
// 本 widget 内可见的视口矩形（widget 坐标）。滚动容器把子控件滚出视口，
// visibleRegion() 给出的正是真正能画到的部分；离屏整幅抓图时它是整幅。
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 视图缩放：内容坐标 ↔ 视口像素。绘制原语、命中测试登记表统一用内容坐标，
// 只有"鼠标事件入参"与"贴图目标"两端需要按 m_zoom 换算。
//-----------------------------------------------------------------------------
QPoint DrawWidget::ToContent(const QPoint &viewportPx) const
{
    if(qFuzzyCompare(m_zoom, 1.0)) return viewportPx;
    return QPoint(qRound(viewportPx.x() / m_zoom), qRound(viewportPx.y() / m_zoom));
}

QRect DrawWidget::ToContent(const QRect &viewportRect) const
{
    if(qFuzzyCompare(m_zoom, 1.0) || viewportRect.isNull()) return viewportRect;
    const qreal z = m_zoom;
    const int x0 = qFloor(viewportRect.left() / z);
    const int y0 = qFloor(viewportRect.top() / z);
    const int x1 = qCeil((viewportRect.right() + 1) / z);
    const int y1 = qCeil((viewportRect.bottom() + 1) / z);
    return QRect(x0, y0, qMax(1, x1 - x0), qMax(1, y1 - y0));
}

QRect DrawWidget::ToWidget(const QRect &contentRect) const
{
    if(qFuzzyCompare(m_zoom, 1.0) || contentRect.isNull()) return contentRect;
    const QRectF r(QPointF(contentRect.topLeft()) * m_zoom,
                   QSizeF(contentRect.size()) * m_zoom);
    return QRect(qFloor(r.left()), qFloor(r.top()),
                 qCeil(r.right()) - qFloor(r.left()),
                 qCeil(r.bottom()) - qFloor(r.top()));
}

QRegion DrawWidget::ToWidgetRegion(const QRegion &contentRegion) const
{
    if(qFuzzyCompare(m_zoom, 1.0)) return contentRegion;
    QRegion out;
    for(const QRect &r : contentRegion)
        out += ToWidget(r);
    return out;
}

void DrawWidget::SetZoom(double z)
{
    z = qBound(kZoomMin, z, kZoomMax);
    if(qFuzzyCompare(z, m_zoom)) return;
    // 内容尺寸不随缩放变（"widget 尺寸 = 内容尺寸 × zoom"是绘制维持的不变式），
    // 所以这里能立刻按新 zoom 换算尺寸 —— 立刻 resize 是为了让滚动区开始更新
    // 滚动范围，wheelEvent 的锚定补偿才有的可钳（只等下一次绘制的话，补偿值
    // 会先被旧范围钳掉，光标下的图元照旧跳走）。
    if(m_zoom > 0.0) {
        const QSize content(qRound(width() / m_zoom), qRound(height() / m_zoom));
        m_zoom = z;
        resize(qRound(content.width() * z), qRound(content.height() * z));
    } else {
        m_zoom = z;
    }
    m_forceResize = true;      // 让下一次绘制把窗口尺寸改成内容尺寸×缩放
    MarkContentDirty();        // 缓冲像素尺寸随缩放变化：整体作废
    update();
    emit zoomChanged(m_zoom);
}

void DrawWidget::wheelEvent(QWheelEvent *event)
{
    if(event->modifiers() & Qt::ControlModifier) {
        const int dy = event->angleDelta().y();
        if(dy != 0) {
            // ---- 缩放锚定：光标下的内容点在视口里的位置保持不变 ----
            // 事件坐标是 widget 坐标（= 内容坐标 × zoom）；滚动区把 widget 滚过
            // (h,v) 像素，故"视口内位置" = widgetPos - scrollValue。同一内容点
            // 缩放后的新 widget 位置是 content × newZoom，把滚动值补成
            // "新位置 - 原视口内位置"即可。
            QScrollArea *sa = _control ? _control->GetScrollArea() : nullptr;
            QScrollBar *hb = sa ? sa->horizontalScrollBar() : nullptr;
            QScrollBar *vb = sa ? sa->verticalScrollBar() : nullptr;
            const QPointF vp = event->position();
            const double oldZoom = m_zoom;
            const QPointF content(vp.x() / oldZoom, vp.y() / oldZoom);
            const QPointF inViewport(vp.x() - (hb ? hb->value() : 0),
                                     vp.y() - (vb ? vb->value() : 0));

            SetZoom(m_zoom * (dy > 0 ? 1.1 : 1.0 / 1.1));

            // 滚动范围要等滚动区处理完 widget 的尺寸变化才是新的（同一拍里
            // setValue 会被旧 range 钳掉），所以补偿放到下一拍；滚动条用
            // QPointer 持有，免得期间被销毁。
            const int hTarget = qRound(content.x() * m_zoom - inViewport.x());
            const int vTarget = qRound(content.y() * m_zoom - inViewport.y());
            if(hb != nullptr || vb != nullptr) {
                QPointer<QScrollBar> hbp(hb), vbp(vb);
                QTimer::singleShot(0, this, [hbp, vbp, hTarget, vTarget] {
                    if(hbp) hbp->setValue(hTarget);
                    if(vbp) vbp->setValue(vTarget);
                });
            }
        }
        event->accept();
        return;
    }
    event->ignore();           // 交给滚动区滚动
}

QRect DrawWidget::VisibleViewportRect(void) const
{
    const QRect r = rect();
    const QRegion vr = visibleRegion();
    if(vr.isEmpty()) return r;
    const QRect b = vr.boundingRect().intersected(r);
    return b.isEmpty() ? r : b;
}

//-----------------------------------------------------------------------------
// 内容指纹：把影响画面的东西折成一个 64 位哈希，用来发现"没经 update()/repaint()
// 的内容变化"（例如外部直接改模型）。逐项都是常数级读取，与大程序无关的部分
// 只取梯级级状态。
//-----------------------------------------------------------------------------
static inline quint64 MixHash(quint64 h, quint64 v)
{
    h ^= v;
    h *= 1099511628211ULL;
    return h;
}
static inline quint64 MixHashStr(quint64 h, const char *s, int n)
{
    for(int i = 0; i < n && s[i] != '\0'; i++)
        h = MixHash(h, (unsigned char)s[i]);
    return MixHash(h, 0x9e3779b97f4a7c15ULL);
}

quint64 DrawWidget::ContentFingerprint(void) const
{
    PlcProgram *plc = _control->GetProg();
    if(plc == nullptr) return 0;
    quint64 h = 1469598103934665603ULL;
    h = MixHash(h, (quint64)(unsigned)plc->numRungs);
    for(int i = 0; i < plc->numRungs && i < MAX_RUNGS; i++) {
        const ElemSubcktSeries *rg = plc->rungs[i];
        h = MixHash(h, (quint64)(quintptr)rg);
        h = MixHash(h, plc->rungPowered[i] ? 0x11u : 0u);
        if(rg == nullptr) continue;
        h = MixHash(h, (quint64)(unsigned)rg->count);
        h = MixHash(h, rg->collapsed ? 0x22u : 0u);
        h = MixHash(h, rg->commentShown ? 0x44u : 0u);
        // 禁用标记也要进哈希：不进的话，右键切开关后画布不重绘（表头前缀与
        // 灰化都不会变），看起来像"点了没反应"
        h = MixHash(h, rg->disabled ? 0x55u : 0u);
        h = MixHashStr(h, rg->name, MAX_NAME_LEN);
        h = MixHashStr(h, rg->comment, MAX_COMMENT_LEN);
    }
    h = MixHash(h, (quint64)(quintptr)_control->GetCircuit()->GetSelected());
    h = MixHash(h, _control->IsSimulate() ? 0x88u : 0u);
    h = MixHash(h, (quint64)(unsigned)(m_rungEditIdx + 1));
    h = MixHash(h, m_rungEditIsComment ? 0x100u : 0u);
    h = MixHash(h, (quint64)(unsigned)width());
    h = MixHash(h, (quint64)(unsigned)height());
    return h;
}

//-----------------------------------------------------------------------------
// 后备缓冲：几何（尺寸/位置/像素比）或内容版本不符就重建；能搬的旧内容按
// 平移拷过去，只有真正没画过的像素才需要重绘。
//-----------------------------------------------------------------------------
bool DrawWidget::EnsureBackBuffer(const QRect &want)
{
    if(want.isEmpty()) return false;
    // 缓冲像素 = 内容坐标 × 缩放 × 屏幕像素比（保证任何缩放下都 1:1 清晰）
    const qreal k = m_zoom * devicePixelRatioF();
    if(!m_backBuf.isNull() && m_bufRect == want) return true;   // 几何一致：直接用

    // 注意：缓冲 QImage **不设** devicePixelRatio，像素尺寸即设备尺寸：
    //   绘制侧显式 scale(k) 后再按内容坐标落笔；贴图侧把源矩形显式乘 k。
    //   原因是带 dpr 的 QImage 在 drawImage(…, sourceRect) 里源矩形按图像
    //   像素(设备)解释，传逻辑坐标会被读错行 → 视口出现空白带。
    QImage nb((QSizeF(want.size()) * k).toSize(), QImage::Format_ARGB32_Premultiplied);
    if(nb.isNull()) {
        m_backBuf = QImage();
        m_bufRect = QRect();
        m_bufValid = QRegion();
        return false;
    }
    nb.fill(QColor(_control->IsSimulate() ? HighlightColours.simBg : HighlightColours.bg));

    QRegion keep;
    if(!m_backBuf.isNull()) {
        // 旧内容按 widget 绝对坐标平移搬过来：新缓冲里同一点仍是同一像素。
        // 只在大幅跳转（重叠很少）时才值得搬，否则直接铺底重画更便宜。
        const QRect ov = m_bufRect.intersected(want);
        const bool worth = (qint64)ov.width() * ov.height()
                           > (qint64)want.width() * want.height() / 4;
        if(worth) {
            // 两张缓冲都是"像素=设备像素"的 1:1 位图，偏移量也乘 k 即可
            const QPoint d = (QPointF(m_bufRect.topLeft() - want.topLeft()) * k).toPoint();
            QPainter p(&nb);
            p.setCompositionMode(QPainter::CompositionMode_Source);
            p.drawImage(d, m_backBuf);
            p.end();
            keep = m_bufValid & QRegion(m_bufRect) & QRegion(want);
        }
    }
    m_backBuf = nb;
    m_bufRect = want;
    m_bufValid = keep;
    return true;
}

//-----------------------------------------------------------------------------
// 一趟绘制。cull＝本次允许落笔的像素区：所有绘制原语落在区外直接返回，但
// 显示矩阵/走线/表头等登记表仍按 fullWalk 维护，交互语义与原实现一致。
//-----------------------------------------------------------------------------
void DrawWidget::RenderLadder(PainterPtr Hcr, const QRect &cull, bool fullWalk)
{
    m_cullRect = cull;
    m_cullActive = m_cullEnabled;

    /// now figure out how we should draw the ladder logic
    ColsAvailable = ProgCountWidestRow();
    if(ColsAvailable < ScreenColsAvailable()) {
        ColsAvailable = ScreenColsAvailable();
    }
    auto plc = _control->GetProg();
    if(plc == nullptr) {
        Hcr->fillRect(cull, _control->IsSimulate() ? HighlightColours.simBg
                                                   : HighlightColours.bg);
        m_cullActive = false;
        return;
    }

    bool walkAll = fullWalk || (int)m_rungHeaders.size() != plc->numRungs;
    if(walkAll) {
        auto& DisplayMatrix = _control->GetCircuit()->GetDisplayMatrix();
        memset(DisplayMatrix, 0, sizeof(DisplayMatrix));
        m_rungTooWideReported = false;   // 整幅重建 = 新一轮点名窗口
        SelectionActive = FALSEQ;
        SelectedPxRect = QRect();
        m_valueChips.clear();  // 运行值芯片收集表重建
        m_monitorValues.clear();  // 监视态"双击下发准备值"命中表重建
        m_wireSpans.clear();   // 走线段登记表重建（走线命中测试用）
        m_wireSpansV.clear();  // 竖走线段同上
        m_spanOwner = nullptr; // 段归属在内容趟里由 DrawLeaf 逐叶标注
        m_toolTips.clear();    // 截断文本的悬浮提示登记表重建
        m_argBoxes.clear();    // 框外实参方块命中表重建（双击编辑用）
        m_pinArgBoxes.clear(); // 可喂养位输入的实参方块命中表（点它＝点引脚引线）
        // 表头登记表按梯级下标对齐（滚动分幅重绘时就地更新，不用整表重建）
        m_rungHeaders.assign((size_t)plc->numRungs, RungHeader());
    }

    // 背景只铺本次落笔范围：范围之外的像素要么已经在缓冲里，要么不可见
    Hcr->fillRect(cull, _control->IsSimulate() ? HighlightColours.simBg
                                               : HighlightColours.bg);

    int cy = 0;
    int cx = 0;
    // 表头/梯级横向范围都用"内容像素"：widget 宽度是内容×缩放
    const int contentWidthPx = qRound(width() / m_zoom);
    for(int i = 0; i < plc->numRungs; i++) {
        ElemSubcktSeries *rg = plc->rungs[i];
        const BOOL collapsed = rg->collapsed ? TRUEQ : FALSEQ;
        // 注释行：有内容且没被隐藏就占一格；正在输入注释时先占位，好让
        // 编辑框有个落脚的地方
        const BOOL showComment = !collapsed && (rg->commentShown ||
            (m_rungEditIdx == i && m_rungEditIsComment));
        const int hdrCells = showComment ? 2 : 1;
        const int hdrTop = cy;   // 表头格同时充当与上一梯级之间的行距，整格
                                 // 对齐才不破坏 DisplayMatrix 的 gy=cy/POS_HEIGHT

        RungHeader &rh = m_rungHeaders[i];
        rh.rung = i;
        rh.bodyTopRow = -1;
        rh.nameRect = QRect(0, Y_PADDING + (hdrTop + 1)*FONT_HEIGHT - 2,
                            contentWidthPx, FONT_HEIGHT + 3);
        rh.commentRect = showComment
            ? QRect(0, Y_PADDING + (hdrTop + 1 + POS_HEIGHT)*FONT_HEIGHT - 2,
                    contentWidthPx, FONT_HEIGHT + 3)
            : QRect();

        cy += hdrCells*POS_HEIGHT;
        if(collapsed) {
            // 折叠：只留表头，网络体不画，高度塌成一行
            rh.endY = Y_PADDING + (cy + 1)*FONT_HEIGHT;
            continue;
        }

        int thisHeight = POS_HEIGHT*CountHeightOfElement(ELEM_SERIES_SUBCKT, rg);
        m_lastInsnBoxRight = -1.0;  // 每个梯级重新起始避让基准

        rh.bodyTopRow = cy;
        cx = 0;

        // 视口裁剪：整梯级（表头 + 网络体）都在落笔范围外就跳过绘制。显示矩阵
        // 只在整幅重建那一趟（walkAll）要求完整，此时一律走绘制流程，由各绘制
        // 原语自行跳过落笔；分幅重绘时矩阵本来就是完整的，跳过即可。
        const int rungTopPx = Y_PADDING + (hdrTop - 1)*FONT_HEIGHT;
        const int rungBotPx = Y_PADDING + (cy + thisHeight + 1)*FONT_HEIGHT;
        bool drawRung = walkAll || !m_cullEnabled
            || cull.intersects(QRect(0, rungTopPx, contentWidthPx, rungBotPx - rungTopPx));
        if(drawRung) {
            DrawElement(Hcr, ELEM_SERIES_SUBCKT, plc->rungs[i], &cx, &cy,
                        plc->rungPowered[i]);
        } else {
            // 没绘制也要算出同一宽度：末尾的 resize() 依赖它决定横向滚动范围
            cx = CountWidthOfElement(ELEM_SERIES_SUBCKT, rg, 0);
        }
        cy += thisHeight;
        rh.endY = Y_PADDING + (cy + 1)*FONT_HEIGHT;   // 网络体底边（分界定位用）
    }
    cy += POS_HEIGHT;   // 末尾再留一格，[END] 标记画在这里
    // 尺寸一律在"内容像素"里算（缩放只影响最终 resize 的换算）。窗口尺寸
    // 沿用旧行为的只增不减；缩放刚变过时强制改成内容尺寸，否则缩小后收不回来。
    QSize DWSize = (qFuzzyCompare(m_zoom, 1.0))
                       ? this->size()
                       : QSize(qRound(width() / m_zoom), qRound(height() / m_zoom));
    int newHeight = ((cy + (POS_HEIGHT/2)) * FONT_HEIGHT + Y_PADDING + 50);
    int newWidth = ((cx + (POS_WIDTH/2)) * FONT_WIDTH + X_PADDING);
    if(m_forceResize) {
        DWSize = QSize(newWidth, newHeight);
        m_forceResize = false;
    } else {
        if(DWSize.height() + POS_HEIGHT < newHeight)
        {
            DWSize.setHeight(newHeight);
        }
        if(DWSize.width() + POS_WIDTH < newWidth)
        {
            DWSize.setWidth(newWidth);
        }
    }
    resize(ZoomedSize(DWSize));

    cy -= 2;
    DrawEndRung(Hcr, 0, cy);
    auto select=_control->GetCircuit()->GetSelected();
    if(SelectedGxAfterNextPaint >= 0) {
        _control->MoveCursorNear(SelectedGxAfterNextPaint, SelectedGyAfterNextPaint);
        // InvalidateRect(DrawWindow, nullptr, FALSE);
        SelectedGxAfterNextPaint = -1;
        SelectedGyAfterNextPaint = -1;
    } else if(ScrollSelectedIntoViewAfterNextPaint && select) {
        _control->SelectElement(-1, -1, select->selectedState);
        ScrollSelectedIntoViewAfterNextPaint = FALSEQ;
        // InvalidateRect(DrawWindow, nullptr, FALSE);
    } else {
        if(!SelectionActive) {
            if(plc->numRungs > 0) {
                if(_control->MoveCursorTopLeft()) {
                    // InvalidateRect(DrawWindow, nullptr, FALSE);
                }
            }
        }
    }

    /// draw the `buses' at either side of the screen
    QRect r;
    r.setLeft(X_PADDING - FONT_WIDTH);
    r.setTop(0);
    r.setRight(r.left() + 4);
    r.setBottom(this->height());
    UiPort::FillRectQ(Hcr, &r, _control->IsSimulate() ? BusLeftBrush : BusBrush);
    r.setLeft(POS_WIDTH*FONT_WIDTH*ColsAvailable + 32);
    r.setRight(POS_WIDTH*FONT_WIDTH*ColsAvailable + 32);
    UiPort::FillRectQ(Hcr, &r, _control->IsSimulate() ? BusRightBus : BusBrush);
    // 网络表头（程序段名称 + 网络注释）画在母线之上：母线是通高实心条，
    // 表头文字从左侧槽口一路延伸过来，先画就会被母线盖掉一截
    DrawRungHeaders(Hcr);

    m_cullActive = false;
}

//-----------------------------------------------------------------------------
// 易变覆盖层：走线选中高亮 + 拉线橡皮筋预览。不写进离屏缓冲，逐帧画在内容
// 之上——鼠标一动就重画这两笔，代价与程序规模无关。
//-----------------------------------------------------------------------------
void DrawWidget::PresentOverlays(PainterPtr Hcr, const QRect &clip)
{
    if(clip.isEmpty()) return;
    Hcr->save();
    Hcr->setClipRect(clip);
    // 走线选中段高亮（画在母线之上、橡皮筋预览之下）
    DrawSelectedWire(Hcr);
    // 插入点刻线（CODESYS 风格；随选中元件的插入方位走）
    DrawInsertCursor(Hcr);
    // 元件拖动中的源元件粉底 + 灰色引导线（在插入点标记之下）
    DrawDragLeader(Hcr);
    // 拉线连接橡皮筋预览（画在母线之上）
    DrawWirePreview(Hcr);
    // 框选橡皮筋预览（与拉线预览同层，芯片之下）
    DrawRubberBand(Hcr);
    // 连接点菱形（悬停梯级里的走线端点；最近一枚实心绿）
    DrawConnectionPoints(Hcr);
    // 拖放落点预览（同层；只有拖动进行中才有内容）
    DrawDropHighlight(Hcr);
    // 插入点标记（◇▢△▽ 与无效落点的 ⛔；元件拖动/工具箱拖放共用）
    DrawInsertMarkers(Hcr);
    // 左侧栏"新网络"落点提示（⇩⇧；元件拖进左侧栏时出现）
    DrawNetDropArrows(Hcr);
    // 运行值芯片：画在一切导线/母线之上（与改动前的层序一致），且因为是逐帧
    // 覆盖层，不进缓冲、不会和内容重复绘制
    DrawValueChips(Hcr);
    Hcr->restore();
}

void DrawWidget::paintEvent(QPaintEvent *event)
{
    const QRect exposedW = event->rect().intersected(rect());
    if(exposedW.isEmpty()) return;
    // 缩放下：视口像素 → 内容坐标。缓冲区、裁剪、覆盖层一律用内容坐标，
    // 只有最后贴到窗口那一步换算回视口像素。
    const QRect exposed = ToContent(exposedW);

    // ---- 内容版本 / 指纹：任一变化都让离屏缓冲与整幅矩阵作废 ----
    const quint64 verAtStart = m_contentVersion;
    const quint64 ver = verAtStart ^ ContentFingerprint();
    if(ver != m_bufVersion) {
        m_bufValid = QRegion();
        m_bufVersion = ver;
    }
    const bool fullWalk = !m_matrixValid;

    QPainter painter(this);
    painter.setClipping(true);
    painter.setRenderHint(QPainter::TextAntialiasing);

    // ---- 缓冲覆盖区＝可见视口 + 余量。几何按固定网格向外吸附：小幅滚动时
    //      几何不变，缓冲内容可以直接复用（不必每帧重建/搬移位图）。本次重绘
    //      区域越出该范围（离屏整幅抓图、整幅暴露）就退回直画。 ----
    const QRect vis = ToContent(VisibleViewportRect());
    constexpr int kBufGrid = 256;   // 吸附网格（像素）
    auto snapDown = [](int v) {
        return (v >= 0) ? (v / kBufGrid) * kBufGrid
                        : -(((-v) + kBufGrid - 1) / kBufGrid) * kBufGrid;
    };
    auto snapUp = [](int v) {   // 边界的"外扩"侧：闭区间端点 → 网格上取大
        return (v >= 0) ? ((v + kBufGrid - 1) / kBufGrid) * kBufGrid
                        : -(((-v)) / kBufGrid) * kBufGrid;
    };
    auto snapRect = [&](const QRect &r) {
        const int x0 = snapDown(r.left()), y0 = snapDown(r.top());
        return QRect(x0, y0, snapUp(r.right() + 1) - x0, snapUp(r.bottom() + 1) - y0);
    };
    // 锚点尽量粘住：视口还留在缓冲里、且四周仍有余量（半余量）就沿用旧几何，
    // 一次位块搬移都不做；只有快贴边时才按网格重定位
    QRect want = m_bufRect;
    const bool sticky = !m_backBuf.isNull() && !m_bufRect.isEmpty()
        && m_bufRect.contains(vis.adjusted(-kBufMarginX/2, -kBufMarginY/2,
                                           kBufMarginX/2, kBufMarginY/2))
        && BufFits(m_bufRect)
        // 缩放/像素比变了也得重建：缓冲像素尺寸必须与当前 k 一致
        && QSizeF(m_bufRect.size()) * (m_zoom * devicePixelRatioF())
               == QSizeF(m_backBuf.size());
    if(!sticky) {
        for(int mx = kBufMarginX, my = kBufMarginY;; mx /= 2, my /= 2) {
            want = snapRect(vis.adjusted(-mx, -my, mx, my));
            if(BufFits(want)) break;
            if(mx == 0 && my == 0) break;   // 余量退光还是不划算：交给直画
        }
    }
    bool buffered = m_bufEnabled && m_cullEnabled
        && want.contains(exposed) && BufFits(want);
    if(buffered && !sticky)
        buffered = EnsureBackBuffer(want);

    if(buffered) {
        QRegion need = (QRegion(exposed) & QRegion(m_bufRect)) - m_bufValid;
        // 有待处理的光标动作时不能只贴旧图：必须走完整绘制流程
        if(SelectedGxAfterNextPaint >= 0 || ScrollSelectedIntoViewAfterNextPaint)
            need |= QRegion(m_bufRect);
        if(!need.isEmpty()) {
            // 只多画一小圈：之后的滚动/悬停落在这一圈里就能直接命中缓冲。余量取
            // 小值很关键——按整个缓冲余量预渲染等于每次内容变化都整幅重画。
            constexpr int kAheadX = 128, kAheadY = 160;
            const QRect rr = need.boundingRect()
                .adjusted(-kAheadX, -kAheadY, kAheadX, kAheadY)
                .intersected(m_bufRect);
            QPainter bufPainter(&m_backBuf);
            bufPainter.setClipping(true);
            bufPainter.setRenderHint(QPainter::TextAntialiasing);
            // 缓冲是"内容坐标 × 缩放 × 像素比"的设备像素位图：先把坐标系统
            // 拉到内容坐标，之后所有落笔与直画路径完全一致
            const qreal k = m_zoom * devicePixelRatioF();
            bufPainter.scale(k, k);
            bufPainter.translate(-m_bufRect.topLeft());
            bufPainter.setClipRect(rr);
            RenderLadder(&bufPainter, rr, fullWalk);
            bufPainter.end();
            m_bufValid |= QRegion(rr);
            if(fullWalk) m_matrixValid = true;
        }
        // 呈现：只贴"已经画过"的部分，然后叠易变覆盖层。
        // 源矩形必须按缓冲的**设备像素**给出（缓冲未设 dpr，drawImage 的源
        // 矩形就是它的像素坐标），目标矩形用视口像素。
        const QRect blit = exposed.intersected(m_bufRect);
        if(!blit.isEmpty()) {
            const qreal k = m_zoom * devicePixelRatioF();
            const QRectF srcF(QPointF(blit.topLeft() - m_bufRect.topLeft()) * k,
                              QSizeF(blit.size()) * k);
            const QRect src(srcF.x(), srcF.y(), srcF.width(), srcF.height());
            painter.setClipRegion(QRegion(exposedW) & ToWidgetRegion(m_bufValid));
            painter.drawImage(ToWidget(blit), m_backBuf, src);
        }
        painter.scale(m_zoom, m_zoom);       // 之后按内容坐标落笔
        painter.setClipRect(exposed);
        PresentOverlays(&painter, exposed);
    } else {
        // 直画：落笔范围就是本次重绘区域（离屏抓图时段=整幅）
        painter.scale(m_zoom, m_zoom);       // 之后按内容坐标落笔
        RenderLadder(&painter, exposed, fullWalk);
        if(fullWalk) m_matrixValid = true;
        PresentOverlays(&painter, exposed);
    }

    ScrollSelectedIntoView();

    // 挂起的定位请求（交叉引用/诊断双击跳过来的）在这里落地：布局已经算完，
    // 显示矩阵不再是空的，按 (梯级, 容器下标链) 就能选中/滚到那个元件。
    // 放在绘制末尾而不是入口，是因为入口那会儿矩阵还是上一帧的；选中会发
    // "下一帧滚到可见"，所以紧接着还会再绘一帧把它带进视口。
    _control->GetCircuit()->ApplyPendingSelection();

    // 绘制期间内容又变了（例如 CheckBoundsUndoIfFails 触发撤销）：整幅作废，
    // 下一帧按新内容重来
    if(m_contentVersion != verAtStart) {
        m_bufValid = QRegion();
        m_bufVersion = 0;
        m_matrixValid = false;
    }
}

//-----------------------------------------------------------------------------
// 网络表头：CODESYS 式的 "程序段 N : 名称" 一行，下面可再跟一行网络注释。
// 单独一趟绘制而不是在梯级循环里画，是因为左右母线是通高的实心条、画在梯级
// 之后——表头排在母线之上才不会被那条灰竖条压掉半个字。
//-----------------------------------------------------------------------------
void DrawWidget::DrawRungHeaders(PainterPtr Hcr)
{
    auto plc = _control->GetProg();
    if(m_rungHeaders.empty() || plc->numRungs <= 0) return;

    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
    m_rungHdrFont = Hcr->font();
    const QFontMetrics fm(Hcr->font());
    const int LEFT = RUNG_HDR_X;

    for(const RungHeader &rh : m_rungHeaders) {
        if(rh.rung >= plc->numRungs || !plc->rungs[rh.rung]) continue;
        // 视口裁剪：整条表头都在落笔范围外就跳过（命中登记已在绘制那一趟做过）
        if(m_cullActive && !m_cullRect.intersects(rh.nameRect)
           && (rh.commentRect.isNull() || !m_cullRect.intersects(rh.commentRect)))
            continue;
        ElemSubcktSeries *rg = plc->rungs[rh.rung];

        // ---- 标题行 ----
        if(!rh.nameRect.isEmpty()) {
            QString title = QString::fromLatin1("%1 %2 :")
                .arg(QObject::tr("Program section")).arg(rh.rung + 1);
            if(rg->collapsed) title.prepend(QStringLiteral("[+] "));
            // 禁用的网络：表头前缀 + 整条灰化（CODESYS 的 Disable Network 观感）。
            // 图形照旧可编辑，只是不再参与编译 —— 不带标记的话用户会以为程序
            // "少了这一段"是别的原因。
            if(rg->disabled) title.prepend(QStringLiteral("[-] "));

            QRect r = rh.nameRect.adjusted(LEFT, 0, -4, 0);
            Hcr->setPen(rg->disabled ? QColor(HighlightColours.rungNum).lighter(160)
                                     : QColor(HighlightColours.rungNum));
            Hcr->drawText(r, Qt::AlignLeft | Qt::AlignVCenter, title);

            QString nm = QString::fromUtf8(rg->name);
            if(!nm.isEmpty() && !(m_rungEditIdx == rh.rung && !m_rungEditIsComment)) {
                int tw = fm.horizontalAdvance(title) + FONT_WIDTH/2;
                QRect nr(r.left() + tw, r.top(), qMax(0, r.width() - tw), r.height());
                QString shown = fm.elidedText(nm, Qt::ElideRight, nr.width());
                Hcr->setPen(QColor(HighlightColours.name));
                Hcr->drawText(nr, Qt::AlignLeft | Qt::AlignVCenter, shown);
                if(shown != nm) NoteTip(nr, nm);
            }
        }

        // ---- 网络注释行 ----
        if(!rh.commentRect.isEmpty()) {
            QString cm = QString::fromUtf8(rg->comment);
            QRect r = rh.commentRect.adjusted(LEFT, 0, -4, 0);
            if(cm.isEmpty()) {
                // 只有正在输入时才有空的注释行：给个 CODESYS 式的占位标签
                Hcr->setPen(QColor(HighlightColours.rungNum));
                Hcr->drawText(r, Qt::AlignLeft | Qt::AlignVCenter,
                              QStringLiteral("%1 :").arg(QObject::tr("Network comment")));
            } else if(!(m_rungEditIdx == rh.rung && m_rungEditIsComment)) {
                QString shown = fm.elidedText(cm, Qt::ElideRight, r.width());
                Hcr->setPen(QColor(HighlightColours.comment));
                Hcr->drawText(r, Qt::AlignLeft | Qt::AlignVCenter, shown);
                if(shown != cm) NoteTip(r, cm);
            }
        }
    }
    NormText(Hcr);
}

int DrawWidget::RungHeaderAt(const QPoint &p, BOOL *onComment) const
{
    if(onComment) *onComment = FALSEQ;
    for(const RungHeader &rh : m_rungHeaders) {
        if(!rh.commentRect.isNull() && rh.commentRect.contains(p)) {
            if(onComment) *onComment = TRUEQ;
            return rh.rung;
        }
        if(!rh.nameRect.isNull() && rh.nameRect.contains(p)) return rh.rung;
    }
    return -1;
}

// 点在梯级体内的任意位置：按表头的纵向排布归属到最近的上一张表头
int DrawWidget::RungAtPoint(const QPoint &p) const
{
    int rung = -1;
    for(const RungHeader &rh : m_rungHeaders) {
        if(p.y() >= rh.nameRect.top()) rung = rh.rung;
        else break;
    }
    if(rung < 0 && !m_rungHeaders.empty()) rung = m_rungHeaders.front().rung;
    return rung;
}

//-----------------------------------------------------------------------------
// "转到…"：问一个网络号，滚动到它的表头并把光标移进网络体（折叠着的网络没有
// 登记格，只滚动不动光标）。
//-----------------------------------------------------------------------------
void DrawWidget::AskGoToRung(int hintRung)
{
    auto plc = _control->GetProg();
    if(plc->numRungs <= 0) return;
    if(hintRung < 0 || hintRung >= plc->numRungs) hintRung = 0;

    char text[16] = "";
    char *dests[1] = { text };
    sprintf(text, "%d", hintRung + 1);
    QStringList labels;
    labels << QObject::tr("Network number");
    if(!Dialogs::ShowSimpleDialog(QObject::tr("Go To..."), 1, labels,
                                  0x1, 0x0, 0x1, dests))
        return;
    const int want = atoi(text) - 1;
    if(want < 0 || want >= plc->numRungs) return;
    for(const RungHeader &rh : m_rungHeaders) {
        if(rh.rung != want) continue;
        QScrollArea *sa = _control->GetScrollArea();
        if(sa && sa->verticalScrollBar())
            sa->verticalScrollBar()->setValue(
                qMax(0, rh.nameRect.top() - FONT_HEIGHT));
        if(rh.bodyTopRow >= 0)
            _control->GetCircuit()->MoveCursorNear(0, rh.bodyTopRow/POS_HEIGHT);
        update();
        break;
    }
}

void DrawWidget::CommitRungTextEdit()
{
    if(!m_rungEdit || m_rungEditIdx < 0) return;
    int rung = m_rungEditIdx;
    BOOL forComment = m_rungEditIsComment;
    QString text = m_rungEdit->text();
    m_rungEditIdx = -1;
    m_rungEdit->hide();
    _control->CommitRungText(rung, forComment, text.toUtf8().constData());
    repaint();
}

void DrawWidget::AbortRungTextEdit()
{
    if(!m_rungEdit || m_rungEditIdx < 0) return;
    m_rungEditIdx = -1;
    m_rungEdit->hide();
    repaint();
}

//-----------------------------------------------------------------------------
// 原地编辑表头文字：在表头那一格里支一个 QLineEdit，和 CODESYS 一样点谁改谁。
// 先同步重画一趟，确保注释行刚刚占上的那一格已经算进登记表里。
//-----------------------------------------------------------------------------
void DrawWidget::StartRungTextEdit(int rung, BOOL forComment)
{
    if(rung < 0 || !_control->GetCircuit()) return;
    if(_control->IsSimulate() || _control->IsMonitor()) return;
    if(m_rungEditIdx >= 0) CommitRungTextEdit();

    auto plc = _control->GetProg();
    if(rung >= plc->numRungs) return;
    // 折叠着的梯级没有注释格，改注释前先把它展开
    if(forComment && plc->rungs[rung]->collapsed)
        _control->GetCircuit()->ToggleRungCollapsed(rung);

    m_rungEditIdx = rung;
    m_rungEditIsComment = forComment;
    repaint();

    const RungHeader *hit = nullptr;
    for(const RungHeader &rh : m_rungHeaders)
        if(rh.rung == rung) hit = &rh;
    if(!hit) { AbortRungTextEdit(); return; }
    QRect box = ToWidget(forComment ? hit->commentRect : hit->nameRect);
    if(box.isNull()) { AbortRungTextEdit(); return; }

    if(!m_rungEdit) {
        m_rungEdit = new QLineEdit(this);
        m_rungEdit->installEventFilter(this);
    }
    // 编辑框是子控件（视口像素），字号与坐标都要跟着缩放走
    QFont editFont = m_rungHdrFont;
    if(!qFuzzyCompare(m_zoom, 1.0)) {
        if(editFont.pixelSize() > 0)
            editFont.setPixelSize(qMax(6, qRound(editFont.pixelSize() * m_zoom)));
        else
            editFont.setPointSizeF(qMax(4.0, editFont.pointSizeF() * m_zoom));
    }
    m_rungEdit->setFont(editFont);
    // 名称跟在 "程序段 N : " 之后起编，注释则整格可编
    qreal xOff = RUNG_HDR_X;   // 内容像素
    if(!forComment) {
        QString title = QString::fromLatin1("%1 %2 :")
            .arg(QObject::tr("Program section")).arg(rung + 1);
        xOff += QFontMetrics(m_rungHdrFont).horizontalAdvance(title) + FONT_WIDTH/2;
    }
    xOff *= m_zoom;            // → 视口像素
    m_rungEdit->setGeometry(qRound(xOff), box.top() - 1,
                            qMax(60, qRound(box.width() - xOff - 4)),
                            box.height() + 2);
    m_rungEdit->setText(QString::fromUtf8(forComment
        ? plc->rungs[rung]->comment : plc->rungs[rung]->name));
    m_rungEdit->show();
    m_rungEdit->raise();
    m_rungEdit->setFocus();
    m_rungEdit->selectAll();
}

bool DrawWidget::eventFilter(QObject *watched, QEvent *event)
{
    if(watched == m_rungEdit && m_rungEditIdx >= 0) {
        if(event->type() == QEvent::KeyPress) {
            QKeyEvent *ke = static_cast<QKeyEvent *>(event);
            if(ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                CommitRungTextEdit();
                return true;
            }
            if(ke->key() == Qt::Key_Escape) {
                AbortRungTextEdit();
                return true;
            }
        }
        if(event->type() == QEvent::FocusOut) {
            CommitRungTextEdit();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

//-----------------------------------------------------------------------------
// 网络（梯级）右键菜单，对齐 CODESYS：复制/粘贴/剪切/删除/折叠/插入/注释。
// 命令一律作用在"点到的那个梯级"上，不走光标选中——折叠起来的梯级在显示
// 矩阵里没有登记格，光标定位不过去。
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 元件级右键菜单共用件：动作一律带 data(MNU 码) 由 exec 处读取分发；
// kCtxMenuEditElement(-1) 表示"就地编辑"（走 EditSelectedElement）。
// 不设快捷键——顶部 Edit/LD 菜单里已有同名命令的全局快捷键，避免双触发。
//-----------------------------------------------------------------------------
static const int kCtxMenuEditElement = -1;

static QAction *AddCtxAction(QMenu &menu, const QString &icon,
                             const QString &text, int code)
{
    QAction *a = menu.addAction(LadderMenuIcon(icon), text);
    a->setData(code);
    return a;
}

// "插入运算块"子菜单（带/不带 EN/ENO）：元件右键菜单与网络右键菜单共用
static QMenu *AddInsertBoxSubmenu(QMenu &parent)
{
    QMenu *m = parent.addMenu(LadderMenuIcon(QStringLiteral("m_ins_box")),
                              QObject::tr("Insert Box Operation"));
    AddCtxAction(*m, QStringLiteral("m_ins_box_en"),
                 QObject::tr("with EN/ENO..."), MNU_INSERT_BOX);
    AddCtxAction(*m, QStringLiteral("m_ins_box_e"),
                 QObject::tr("without EN/ENO..."), MNU_INSERT_EMPTY_BOX);
    return m;
}

static void AddCopyMoveDelete(QMenu &menu)
{
    AddCtxAction(menu, QStringLiteral("m_copy"),
                 QObject::tr("&Copy Element"), MNU_COPY_ELEMENT);
    AddCtxAction(menu, QStringLiteral("m_move"),
                 QObject::tr("&Move Element"), MNU_MOVE_ELEMENT);
    AddCtxAction(menu, QStringLiteral("m_del_el"),
                 QObject::tr("&Delete Selected Element"), MNU_DELETE_ELEMENT);
}

// 元件级右键菜单（CODESYS 式）：按元件类型给转换命令——触点给取反/边沿/
// 并联插入，线圈给置位/复位/普通；全部元件给编辑与复制/移动/删除。
// 调用方需已把光标/选中挪到该元件上，命令直接作用于它。
void DrawWidget::BuildElementContextMenu(ElemLeaf *leaf, int which, QMenu &menu)
{
    Q_UNUSED(leaf);
    AddCtxAction(menu, QStringLiteral("m_goto"), QObject::tr("编辑…"),
                 kCtxMenuEditElement);
    if(which == ELEM_CONTACTS) {
        AddCtxAction(menu, QStringLiteral("m_contact_n"), QObject::tr("Negate"),
                     MNU_NEGATE);
        QMenu *m = menu.addMenu(LadderMenuIcon(QStringLiteral("m_osr")),
                                QObject::tr("Edge Detection"));
        AddCtxAction(*m, QStringLiteral("m_edge_up"), QObject::tr("Rising Edge"),
                     MNU_MAKE_RISING);
        AddCtxAction(*m, QStringLiteral("m_edge_dn"), QObject::tr("Falling Edge"),
                     MNU_MAKE_FALLING);
        AddCtxAction(*m, QStringLiteral("m_contact"), QObject::tr("No Edge Detection"),
                     MNU_MAKE_NORMAL);
        menu.addSeparator();
        AddCtxAction(menu, QStringLiteral("m_par_above"),
                     QObject::tr("Insert Parallel Contact Above"),
                     MNU_INSERT_PARALLEL_CONTACT_UP);
        AddCtxAction(menu, QStringLiteral("m_par_below"),
                     QObject::tr("Insert Parallel Contact Below"),
                     MNU_INSERT_PARALLEL_CONTACT_DOWN);
    } else if(which == ELEM_COIL) {
        AddCtxAction(menu, QStringLiteral("m_contact_n"), QObject::tr("Negate"),
                     MNU_NEGATE);
        AddCtxAction(menu, QStringLiteral("m_coil_s"), QObject::tr("Set Only"),
                     MNU_MAKE_SET_ONLY);
        AddCtxAction(menu, QStringLiteral("m_coil_r"), QObject::tr("Reset Only"),
                     MNU_MAKE_RESET_ONLY);
        AddCtxAction(menu, QStringLiteral("m_coil"), QObject::tr("Normal"),
                     MNU_MAKE_NORMAL);
    } else if(which == ELEM_ST_CALL) {
        // CODESYS 的 Set Output Connection（调用盒右键，与 LD/FBD 菜单同一条命令、
        // 同一个 Ctrl+W）：方块有多个 BOOL 输出引脚时，本级梯级的能量线取哪一个。
        // 不在这里预判"有没有可选项"—— 命令自己查目录，不可选时给明确提示不落地；
        // 多摆一层判据，两边迟早判得不一样。
        AddCtxAction(menu, QStringLiteral("m_box_in"),
                     QObject::tr("Set Output Connection"), MNU_SET_OUTPUT_CONN);
    }
    // EN/ENO 修饰符（CODESYS 的 Ladder > EN/ENO 菜单）：勾 = 该框为"不带 EN/ENO"
    // （首行仅类型名、能量线穿框）。只对画 EN/ENO 行的方块给出 —— 定时器/计数器/
    // 移位寄存器/伺服/FB 调用的能量引脚是 IN/CLK 一类，去掉就没有输入信号了，
    // 摆一条点了必然无效的项比不摆更糟。
    {
        const int noEn = Circuit::NoEnStateOf(which, leaf);
        if(noEn >= 0) {
            QAction *a = AddCtxAction(menu, QStringLiteral("m_ins_box_e"),
                                      QObject::tr("不带 EN/ENO"),
                                      MNU_BOX_TOGGLE_EN_ENO);
            a->setCheckable(true);
            a->setChecked(noEn != 0);
        }
    }
    menu.addSeparator();
    AddCopyMoveDelete(menu);
    // 支路（并联腿）级结构命令：模型的选中粒度是元件，这几条以"选中元件所在的那条
    // 支路"为锚。不把"支路"做成可选中对象是刻意的——那会多出一套与元件选中并行的
    // 状态，用户也说不清当前选的是哪一个。不在支路里就置灰：摆一条点了必报错的项
    // 比灰掉更差。
    {
        Circuit *cir = _control != nullptr ? _control->GetCircuit() : nullptr;
        const BOOL inLeg = (cir != nullptr && leaf != nullptr)
                               ? cir->IsInParallelLeg(leaf)
                               : FALSEQ;
        QAction *del = AddCtxAction(menu, QStringLiteral("m_del_branch"),
                                    QObject::tr("删除整条并联支路"),
                                    MNU_DELETE_BRANCH);
        del->setEnabled(inLeg);
        QAction *up = AddCtxAction(menu, QStringLiteral("m_branch_up"),
                                   QObject::tr("支路上移"), MNU_BRANCH_MOVE_UP);
        up->setEnabled(inLeg && cir->CanMoveBranchWithinParallel(leaf, TRUEQ));
        QAction *down = AddCtxAction(menu, QStringLiteral("m_branch_down"),
                                     QObject::tr("支路下移"), MNU_BRANCH_MOVE_DOWN);
        down->setEnabled(inLeg && cir->CanMoveBranchWithinParallel(leaf, FALSEQ));
    }
    if(which != ELEM_SHORT) {   // 短接线没有可编辑的参数
        menu.addSeparator();
        AddInsertBoxSubmenu(menu);
    }
}

void DrawWidget::contextMenuEvent(QContextMenuEvent *event)
{
    QPoint p = ToContent(event->pos());
    const int headerRung = RungHeaderAt(p, nullptr);
    int rung = headerRung >= 0 ? headerRung : RungAtPoint(p);
    if(rung < 0) return;
    const bool headerClick = headerRung >= 0;   // 点在梯级标题上：不动光标

    auto circuit = _control->GetCircuit();
    auto plc = _control->GetProg();
    const BOOL editable = !_control->IsSimulate() && !_control->IsMonitor();
    const BOOL collapsed = plc->rungs[rung] && plc->rungs[rung]->collapsed;
    const BOOL hasComment = plc->rungs[rung] && plc->rungs[rung]->comment[0] != '\0';

    // ---- 元件命中（先于一切菜单）：CODESYS 语义是"右键=先选中该对象"----
    // 命中元件→光标/选中挪到它；命中导线/空白格→MoveCursorMouseClick 锚到
    // 最近元件的正确插入侧。网络菜单里 Insert Box 的插入点因此自然落在点击
    // 处；标题点击/折叠梯级（无登记格）保持不动，走"梯级最左上"兜底。
    const int gx = (p.x() - X_PADDING)/(POS_WIDTH*FONT_WIDTH);
    const int gy = (p.y() + FONT_HEIGHT/2 - Y_PADDING)/(POS_HEIGHT*FONT_HEIGHT);
    ElemLeaf *hitLeaf = circuit->ConnectableLeafAt(gx, gy);
    const int hitWhich = (hitLeaf != nullptr)
        ? circuit->GetDisplayMatrixWhich()[gx][gy] : 0;
    if(!headerClick && (hitLeaf != nullptr || editable)) {
        _control->MoveCursorMouseClick(p.x(), p.y());
        repaint();
    }

    // ---- ST_CALL 指令盒上的元件级菜单（用户自定义 FB/函数的主操作入口）----
    // 命中即把光标/选中挪过去再发命令，与"先点中再操作"的既有命令链路一致。
    {
        if(hitLeaf != nullptr && hitWhich == ELEM_ST_CALL) {
            ElemLeaf *const hitBox = hitLeaf;
            repaint();

            const QString pou = QString::fromUtf8(hitBox->d.stCall.pou);
            QMenu menu(this);
            QAction *srcA = menu.addAction(LadderMenuIcon(QStringLiteral("m_goto")),
                                           QObject::tr("编辑源码（到下一层）"));
            QAction *mapA = menu.addAction(LadderMenuIcon(QStringLiteral("m_stcall")),
                                           QObject::tr("参数映射…"));
            menu.addSeparator();
            QAction *updA = menu.addAction(LadderMenuIcon(QStringLiteral("m_upd_par")),
                                           QObject::tr("更新参数"));
            QAction *prnA = menu.addAction(LadderMenuIcon(QStringLiteral("m_del_el")),
                                           QObject::tr("删除未使用的FB调用参数"));
            QAction *hideA = menu.addAction(LadderMenuIcon(QStringLiteral("m_tgl_comment")),
                                            QObject::tr("隐藏默认参数"));
            hideA->setCheckable(true);
            hideA->setChecked(hitBox->d.stCall.hideUnused != FALSEQ);
            menu.addSeparator();
            QAction *delA = menu.addAction(LadderMenuIcon(QStringLiteral("m_del_el")),
                                           QObject::tr("删除指令盒"));
            srcA->setEnabled(editable && !pou.isEmpty());
            mapA->setEnabled(editable);
            updA->setEnabled(editable && !pou.isEmpty());
            prnA->setEnabled(editable);
            hideA->setEnabled(editable);
            delA->setEnabled(editable);

            UiPort::SetMenuBackgroundBlur(&menu);
            QAction *got = menu.exec(event->globalPos());
            if(got && editable) {
                if(got == srcA)          _control->ProcessMenu(MNU_ST_CALL_OPEN_SOURCE);
                else if(got == mapA)     _control->ProcessMenu(MNU_ST_CALL_EDIT_PARAMS);
                else if(got == updA)     _control->ProcessMenu(MNU_UPDATE_STCALL_PARAMS);
                else if(got == prnA)     _control->ProcessMenu(MNU_PRUNE_STCALL_PARAMS);
                else if(got == hideA)    _control->ProcessMenu(MNU_ST_CALL_TOGGLE_HIDE);
                else if(got == delA)     _control->ProcessMenu(MNU_DELETE_ELEMENT);
                update();
            }
            event->accept();
            return;
        }
    }

    // ---- 普通元件上的元件级菜单（CODESYS 的元件右键菜单）----
    // 光标已由上面的"右键先选中"挪到命中元件上，转换/复制/删除等命令直接
    // 作用于它。动作带 data(MNU 码)，kCtxMenuEditElement(-1) 表示就地编辑；
    // 仿真/监视态不出元件菜单（维持网络菜单的只读禁用观感）。梯级标题上的
    // 点击即使换算进本体格也走网络菜单（标题是网络级操作区）。
    if(hitLeaf != nullptr && editable && !headerClick) {
        QMenu menu(this);
        BuildElementContextMenu(hitLeaf, hitWhich, menu);
        UiPort::SetMenuBackgroundBlur(&menu);
        QAction *got = menu.exec(event->globalPos());
        if(got != nullptr) {
            const int code = got->data().toInt();
            if(code == kCtxMenuEditElement)
                _control->EditSelectedElement();
            else if(code != 0)
                _control->ProcessMenu(code);
            update();
        }
        event->accept();
        return;
    }

    QMenu menu(this);
    QAction *copyA   = menu.addAction(LadderMenuIcon(QStringLiteral("m_copy")),
                                      QObject::tr("Copy Network"));
    QAction *pasteA  = menu.addAction(LadderMenuIcon(QStringLiteral("m_paste")),
                                      QObject::tr("Paste Network"));
    QAction *cutA    = menu.addAction(LadderMenuIcon(QStringLiteral("m_move")),
                                      QObject::tr("Cut Network"));
    QAction *delA    = menu.addAction(LadderMenuIcon(QStringLiteral("m_del_rung")),
                                      QObject::tr("Delete Network"));
    menu.addSeparator();
    QAction *foldAllA  = menu.addAction(LadderMenuIcon(QStringLiteral("m_fold")),
                                        QObject::tr("Fold All Networks"));
    QAction *unfoldAllA= menu.addAction(LadderMenuIcon(QStringLiteral("m_unfold")),
                                        QObject::tr("Unfold All Networks"));
    QAction *foldA   = menu.addAction(LadderMenuIcon(
                            QString::fromLatin1(collapsed ? "m_unfold" : "m_fold")),
                            collapsed
                            ? QObject::tr("Unfold Network")
                            : QObject::tr("Fold Network"));
    menu.addSeparator();
    QAction *insBeforeA = menu.addAction(LadderMenuIcon(QStringLiteral("m_ins_net")),
                                         QObject::tr("Insert Network"));
    QAction *insAfterA  = menu.addAction(LadderMenuIcon(QStringLiteral("m_ins_net_b")),
                                         QObject::tr("Insert Network Below"));
    // 网络上下移：此前只有快捷键（Shift+↑/↓）与顶部菜单，右键菜单里没有 ——
    // 而"这条网络挪到上面那条前面"正是右键最自然的位置。
    QAction *rungUpA   = menu.addAction(LadderMenuIcon(QStringLiteral("m_rung_up")),
                                        QObject::tr("Move Network Up"));
    QAction *rungDownA = menu.addAction(LadderMenuIcon(QStringLiteral("m_rung_down")),
                                        QObject::tr("Move Network Down"));
    menu.addSeparator();
    QAction *nameA = menu.addAction(LadderMenuIcon(QStringLiteral("m_rename")),
                                    QObject::tr("Rename Section..."));
    QAction *cmtA = menu.addAction(LadderMenuIcon(QStringLiteral("m_ed_comment")),
                                   QObject::tr("Edit Network Comment..."));
    QAction *togA  = menu.addAction(LadderMenuIcon(QStringLiteral("m_tgl_comment")),
                            hasComment
                            ? (plc->rungs[rung]->commentShown
                                   ? QObject::tr("Hide Network Comment")
                                   : QObject::tr("Show Network Comment"))
                            : QObject::tr("Toggle Network Comment"));
    // 禁用网络（CODESYS 的 Disable Network）：图形保留、能继续编辑，但不参与编译。
    // 与"删除/整级注释"的分工：那两条是把手头这段改掉，这条只是临时停用它。
    const bool rungDisabled = plc->rungs[rung]->disabled;
    QAction *disableA = menu.addAction(rungDisabled
                                           ? QObject::tr("Enable Network")
                                           : QObject::tr("Disable Network"));
    menu.addSeparator();
    // 插入运算块：带 / 不带 EN/ENO（CODESYS 的 Insert Box / Insert Empty Box）。
    // 落地走输入助手（与工具箱、顶部 LD/FBD 菜单同一条命令）
    QMenu *insBoxMenu = AddInsertBoxSubmenu(menu);
    menu.addSeparator();
    QAction *gotoA = menu.addAction(LadderMenuIcon(QStringLiteral("m_goto")),
                                    QObject::tr("&Go To..."));

    copyA->setEnabled(editable);
    cutA->setEnabled(editable);
    delA->setEnabled(editable && plc->numRungs > 1);
    pasteA->setEnabled(editable && plc->numRungs < MAX_RUNGS - 1);
    insBeforeA->setEnabled(editable && plc->numRungs < MAX_RUNGS - 1);
    insAfterA->setEnabled(editable && plc->numRungs < MAX_RUNGS - 1);
    rungUpA->setEnabled(editable && rung > 0);
    rungDownA->setEnabled(editable && rung + 1 < plc->numRungs);
    nameA->setEnabled(editable);
    cmtA->setEnabled(editable);
    foldA->setEnabled(editable);
    disableA->setEnabled(editable);
    insBoxMenu->setEnabled(editable);

    UiPort::SetMenuBackgroundBlur(&menu);
    QAction *got = menu.exec(event->globalPos());
    if(!got || !editable) return;

    if(got == nameA) {
        StartRungTextEdit(rung, FALSEQ);
    } else if(got == cmtA) {
        StartRungTextEdit(rung, TRUEQ);
    } else if(got == foldA) {
        _control->ProcessRungMenu(MNU_RUNG_TOGGLE_COLLAPSE, rung);
    } else if(got == foldAllA) {
        _control->ProcessRungMenu(MNU_RUNG_COLLAPSE_ALL, rung);
    } else if(got == unfoldAllA) {
        _control->ProcessRungMenu(MNU_RUNG_EXPAND_ALL, rung);
    } else if(got == togA) {
        _control->ProcessRungMenu(MNU_RUNG_TOGGLE_COMMENT, rung);
    } else if(got == disableA) {
        _control->ProcessRungMenu(MNU_RUNG_TOGGLE_DISABLE, rung);
    } else if(got == gotoA) {
        AskGoToRung(rung);
    } else if(got->data().toInt() == int(MNU_INSERT_BOX) ||
              got->data().toInt() == int(MNU_INSERT_EMPTY_BOX)) {
        // 插入位置取光标/选中：右键已把光标锚到点击处（元件/导线/空白格都有
        // 登记格）；标题点击/折叠梯级没有登记格，回退到"梯级最左上"。
        if(hitLeaf == nullptr) {
            for(const RungHeader &rh : m_rungHeaders) {
                if(rh.rung != rung || rh.bodyTopRow < 0) continue;
                _control->GetCircuit()->MoveCursorNear(0, rh.bodyTopRow/POS_HEIGHT);
                break;
            }
        }
        _control->ProcessMenu(got->data().toInt());
        update();
    } else {
        int code = 0;
        if(got == copyA) code = MNU_COPY_RUNG;
        else if(got == pasteA) code = MNU_PASTE_RUNG;
        else if(got == cutA) code = MNU_MOVE_RUNG;
        else if(got == delA) code = MNU_DELETE_RUNG;
        else if(got == insBeforeA) code = MNU_INSERT_RUNG_BEFORE;
        else if(got == insAfterA) code = MNU_INSERT_RUNG_AFTER;
        else if(got == rungUpA) code = MNU_PUSH_RUNG_UP;
        else if(got == rungDownA) code = MNU_PUSH_RUNG_DOWN;
        if(code) _control->ProcessRungMenu(code, rung);
    }
    update();
}

//-----------------------------------------------------------------------------
// Set up the syntax highlighting colours, according to the currently selected
// scheme.
//-----------------------------------------------------------------------------
// 编辑器（ladderEditor）经 SetDefaultSyntaxColours 塞进来的"当前应用方案"：
// 深浅主题各一套由编辑器维护，这里只管照搬；未设置时用下面两套内置兜底
//（ladder 库独立使用、没接编辑器设置时的情形）。
static SyntaxHighlightingColours g_defaultSyntaxColours;
static bool g_defaultSyntaxColoursSet = false;

void DrawWidget::SetDefaultSyntaxColours(const SyntaxHighlightingColours &c)
{
    g_defaultSyntaxColours = c;
    g_defaultSyntaxColoursSet = true;
}

void DrawWidget::SetSyntaxHighlightingColours(void)
{
    static const SyntaxHighlightingColours Schemes[] = {
        {   // 亮色（原 LDmicro/CODESYS 浅色风格）
            UiPort::RGBQ(255, 255, 255),           // bg
            UiPort::RGBQ(0, 0, 0),     // def
            UiPort::RGBQ(0, 120, 212),      // selected
            UiPort::RGBQ(255, 150, 90),      // op
            UiPort::RGBQ(0, 0, 0),     // punct
            UiPort::RGBQ(255, 160, 160),     // lit
            UiPort::RGBQ(189, 90, 197),     // name
            UiPort::RGBQ(130, 130, 130),     // rungNum
            UiPort::RGBQ(0, 128, 128),     // comment

            UiPort::RGBQ(0, 0, 0),     // bus

            UiPort::RGBQ(255, 255, 255),           // simBg
            UiPort::RGBQ(130, 130, 130),     // simRungNum
            UiPort::RGBQ(50, 50, 50),     // simOff
            UiPort::RGBQ(0, 0, 255),     // simOn

            UiPort::RGBQ(0, 0, 255),     // simBusLeft
            UiPort::RGBQ(150, 150, 255),     // simBusRight

            UiPort::RGBQ(0xe9, 0xef, 0xf8),  // boxFill
            UiPort::RGBQ(0x60, 0x76, 0x95),  // boxBorder
            UiPort::RGBQ(255, 255, 255),     // slotFill
            UiPort::RGBQ(0x20, 0x20, 0x20),  // chipBg
            UiPort::RGBQ(255, 255, 255),     // chipText
        },
        {   // 暗色（高对比：画布跟编辑器底色，走线/文字提亮，
            // 得电蓝从纯蓝改成亮天蓝——纯蓝在黑底上几乎看不清）
            UiPort::RGBQ(24, 24, 24),      // bg
            UiPort::RGBQ(236, 236, 236),   // def
            UiPort::RGBQ(90, 180, 250),    // selected
            UiPort::RGBQ(255, 166, 90),    // op
            UiPort::RGBQ(190, 190, 190),   // punct
            UiPort::RGBQ(255, 140, 140),   // lit
            UiPort::RGBQ(222, 140, 230),   // name
            UiPort::RGBQ(150, 150, 150),   // rungNum
            UiPort::RGBQ(80, 200, 200),    // comment

            UiPort::RGBQ(200, 200, 200),   // bus

            UiPort::RGBQ(24, 24, 24),      // simBg
            UiPort::RGBQ(150, 150, 150),   // simRungNum
            UiPort::RGBQ(110, 110, 110),   // simOff
            UiPort::RGBQ(86, 156, 255),    // simOn

            UiPort::RGBQ(86, 156, 255),    // simBusLeft
            UiPort::RGBQ(160, 200, 255),   // simBusRight

            UiPort::RGBQ(43, 52, 68),      // boxFill
            UiPort::RGBQ(122, 142, 172),   // boxBorder
            UiPort::RGBQ(24, 24, 24),      // slotFill
            UiPort::RGBQ(236, 236, 236),   // chipBg
            UiPort::RGBQ(24, 24, 24),      // chipText
        },
    };

    // 跟随应用调色板：窗口底色偏暗就用暗色方案，无需额外开关
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    if (g_defaultSyntaxColoursSet) {
        // 编辑器接管的情形：默认方案已按当前主题/用户设置填好，照搬即可
        memcpy(&HighlightColours, &g_defaultSyntaxColours, sizeof(Schemes[0]));
    } else {
        memcpy(&HighlightColours, &Schemes[dark ? 1 : 0], sizeof(Schemes[0]));
        // 未声明变量波浪线（独立使用时的内置兜底；与编辑器 ST/IL 同一套红）。
        // 注意必须用 UiPort::RGBQ 造 ColorReferanceQ：该类型继承 QColor 但隐式
        // 生成的拷贝赋值隐藏了基类的 operator=，直接赋 QColor 编不过（本文件
        // 其它配色表项也都走 RGBQ）。
        HighlightColours.errText = dark ? UiPort::RGBQ(0xff, 0x6b, 0x6b)
                                        : UiPort::RGBQ(0xc0, 0x20, 0x20);
    }
    // 配色变了：离屏缓冲里的旧位图不可用
    MarkContentDirty();
}

//-----------------------------------------------------------------------------
// Set up the stuff we'll need to draw our schematic diagram. Fonts, brushes,
// pens, etc.
//-----------------------------------------------------------------------------
void DrawWidget::InitForDrawing(void)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);   // 截断文本的悬浮提示需要无按键的 MouseMove
    SetSyntaxHighlightingColours();

    FixedWidthFont = UiPort::CreateFontQ(
                FONT_HEIGHT, FONT_WIDTH,
                0,
                FW_REGULARQ,
                FALSEQ,
                "Lucida Console");

    FixedWidthFontBold = UiPort::CreateFontQ(
                FONT_HEIGHT, FONT_WIDTH,
                0,
                FW_BOLDQ, // the bold text renders funny under Vista
                FALSEQ,
                "Lucida Console");

    RebuildHighlightBrushes();
}

//-----------------------------------------------------------------------------
// 由 HighlightColours 重建母线/背景缓存画刷。InitForDrawing 首建，
// ApplyHighlightColours 热更新时也走这里（先删旧的，画刷是 new 出来的）。
//-----------------------------------------------------------------------------
void DrawWidget::RebuildHighlightBrushes(void)
{
    if(BusRightBus){ delete BusRightBus; BusRightBus=nullptr; }
    if(BusLeftBrush){ delete BusLeftBrush; BusLeftBrush=nullptr; }
    if(BusBrush){ delete BusBrush; BusBrush=nullptr; }
    if(BgBrush){ delete BgBrush; BgBrush=nullptr; }
    if(SimBgBrush){ delete SimBgBrush; SimBgBrush=nullptr; }

    BrushLog lb;
    lb.lbStyle = BS_SOLIDQ;
    lb.lbColor = HighlightColours.simBusRight;
    BusRightBus = UiPort::CreateBrushIndirectQ(&lb);

    lb.lbColor = HighlightColours.simBusLeft;
    BusLeftBrush = UiPort::CreateBrushIndirectQ(&lb);

    lb.lbColor = HighlightColours.bus;
    BusBrush = UiPort::CreateBrushIndirectQ(&lb);

    lb.lbColor = HighlightColours.bg;
    BgBrush = UiPort::CreateBrushIndirectQ(&lb);

    lb.lbColor = HighlightColours.simBg;
    SimBgBrush = UiPort::CreateBrushIndirectQ(&lb);
}

//-----------------------------------------------------------------------------
// 编辑器推送的配色热更新（选项→编辑器页改了梯形图配色 / 主题切换）：
// 方案落到成员 + 重建缓存画刷 + 作废离屏缓冲。
//-----------------------------------------------------------------------------
void DrawWidget::ApplyHighlightColours(const SyntaxHighlightingColours &c)
{
    memcpy(&HighlightColours, &c, sizeof(HighlightColours));
    RebuildHighlightBrushes();
    MarkContentDirty();
}
DrawWidget::~DrawWidget()
{
    free(m_ghostLeaf);   // 拖放幽灵草稿叶（malloc 的 POD，见 GhostLeaf）
    m_ghostLeaf = nullptr;
    if(FixedWidthFont!=nullptr){
        delete [] FixedWidthFont->lpszFace;
        delete  FixedWidthFont;
        FixedWidthFont=nullptr;
    }
    if(FixedWidthFontBold!=nullptr){
        delete [] FixedWidthFontBold->lpszFace;
        delete  FixedWidthFontBold;
        FixedWidthFontBold=nullptr;
    }
    if(BusRightBus){
        delete  BusRightBus;
        BusRightBus=nullptr;
    }
    if(BusLeftBrush){
        delete  BusLeftBrush;
        BusLeftBrush=nullptr;
    }
    if(BusBrush){
        delete  BusBrush;
        BusBrush=nullptr;
    }
    if(BgBrush){
        delete  BgBrush;
        BgBrush=nullptr;
    }
    if(SimBgBrush){
        delete  SimBgBrush;
        SimBgBrush=nullptr;
    }
}
