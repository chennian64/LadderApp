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
#include "ldmetrics.h"      // 度量族单出处（P1）：FEED_LEG_COL / INSN_PIN_PITCH 定义在这里
#include "ldcell.h"         // cell 模型（P2）
#include "ldlayout.h"       // 梯级布局产物（P2/P3）
#include "drawwindow.h"
#include "circuit.h"
#include "maincontrols.h"   // LadderMenuIcon：网络右键菜单图标
#include "simulate.h"
#include <algorithm>
#include <cstdio>          // sprintf（CTC 计数器/移位寄存器等绘制文本）
#include <QPainterPath>
#include <QDrag>
#include <QMimeData>
#include <QToolTip>
#include <QMenu>
#include <QLineEdit>
#include <QApplication>    // 失焦判据要靠 QApplication::focusWidget()
#include <QKeyEvent>
#include <QScrollArea>
#include <functional>
#include <QScrollBar>      // 缩放锚定：滚动区滚动条的读写
#include <QPointer>        // 锚定补偿延迟到下一拍，滚动条用 QPointer 持有
#include <QElapsedTimer>   // 临时：登记趟耗时/覆盖率追踪（LD_TRACE_REGS）
#include <QTimer>
#include <QDragEnterEvent> // 工具箱 → 画布的拖放插入
#include <QDropEvent>
#include <QMimeData>
#include <QAbstractItemView>
#include <QCompleter>
#include <QInputDialog>    // F2: edit an extensible input argument in place
#include <QStringListModel>
#include <QToolButton>     // CODESYS NWLTextCell 的 "..." 按钮（就地编辑面板）
#include <QJsonArray>      // F7 online diff (base/current Program arrays)
#include <QtMath>
#define TOO_LONG Lang::Tr("!!!too long!!!")
// 操作数格宽/格高走动态度量（与 circuit.cpp 的 LdmPosWidth/LdmPosHeight 同源），
// 避免"选项 → 操作数尺寸"改动后绘制与 Circuit 命中网格分裂。
#define POS_WIDTH  LdmPosWidth()
#define POS_HEIGHT LdmPosHeight()

// 网络表头文字的起笔 x：让开左母线（母线在 X_PADDING-FONT_WIDTH 起宽 4），
// 否则 "Program" 的头几个字要压在灰条上糊成一片
constexpr int RUNG_HDR_X = X_PADDING + 4;

// 表头标题（"程序段 N :"，折叠/禁用带前缀）。绘制与打印保留区的文字宽度共用
// 这一处，别让两边各拼一份 —— 差一个前缀就会量错宽度、切线压字。
static QString RungHeaderTitle(const ElemSubcktSeries *rg, int rung)
{
    QString title = QString::fromLatin1("%1 %2 :")
        .arg(QObject::tr("Program section")).arg(rung + 1);
    if(rg != nullptr && rg->collapsed) title.prepend(QStringLiteral("[+] "));
    if(rg != nullptr && rg->disabled) title.prepend(QStringLiteral("[-] "));
    return title;
}

// 喂养并联（CODESYS 多引脚功能块样式）里分支/腿起笔的**逻辑列**：梯级左端（列 0，
// 与梯级首个元件同列）。支路是母线上的独立信号支路（产码起手就是 INT_SET_BIT
// parThis），前置元件占了几列都与它无关 —— 同一个梯级里**所有**喂养块的支路都贴这
// 一列（用户："R1 应该和 X1 对齐"、"新的元件的 Ctrl+K 也需要对齐"）；列可以共用：
// 前置元件在能量行上，支路在引脚行上。**让开的是方块**：方块排在支路最大宽度之后
//（见下面三处的 boxCol 算式），所以"方块压在自己的支路上"那一类错位（用户：
// "看不到了"）靠 boxCol 修，不要反过来把支路整条往右推。
// 版面**唯一出处**（2026-10-09 并联通用树）：LdBuildBounds 规划器。原注释里的
// "三处（CountWidthOfElement / MeasureElementCols / DrawElement）必须同源"已经由
// 结构消灭 —— 那三处现在各自只调一次规划器，算式只有一份，改版面只改规划器。
// 三个调用点都用"CountWidthOfElement 返回列"的口径，别再按 POS_WIDTH 折算。
// 定义已随度量族上移到 ldmetrics.h（P1，数值不变）；上面这段版面契约仍是本文件规矩。

// 盒内引脚行距（字符行）：定义已上移 ldmetrics.h（P1，数值不变）；原先"挪到文件头"
// 的那段说明跟着定义走，消费点（指令盒绘制段 / 车道行分配）不变。

// 显示矩阵（命中表/光标表）的越界判据。以前越界走 oops() = exit(1)：一条宽度超过
// DISPLAY_MATRIX_X_SIZE 的梯级就能把整个 IDE 带走。现在报一条诊断并跳过这一格：
// 显示矩阵本就只描述前 32 格，超出的单元不进表而已。
//
// 批 BV：原先这里还有一条 CheckBoundsUndoIfFails（越界就 _control->Undo() 再报错）。
// 那条路**必须删掉** —— 它是在落笔/登记循环里改模型：一趟 paint 可能连撤多步，
// 撤销又不经 MarkContentDirty，矩阵里就会留下只归 redo 栈所有的叶指针（下一次编辑
// 释放它们后点选即踩悬垂）。何况装载后撤销栈是空的（Circuit 装载会 UndoFlush），
// 真正兜底的从来就是下面这条"跳过这一格 + 点名一次"。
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

    // G2 (CODESYS Esc): an in-flight gesture (wire drag / element drag / rung
    // drag / pin drag / rubber band / held control points) swallows Esc and
    // just cancels itself -- exit-simulation and the selection unwinding in
    // the switch below only act when nothing is in flight.
    if(wParam == VK_ESCAPEQ && CancelActiveGesture()) {
        event->accept();
        return;
    }

    // ---- CODESYS NWLTextCell：已选中的文字单元 ----
    // Esc = 取消选中（把焦点还给画布）；敲可打印字符 = 以该字符开编 ——
    // CODESYS 里选中单元后直接打字即进入编辑（首个字符成为编辑内容），
    // 不必再点第二下。放在手势取消之后、方向键/菜单之前：文字单元的选中
    // 只吃"可打印字符 + Esc"，其余按键照旧走原来的画布命令。
    if(!textCellEditing() && m_textSelBox != nullptr &&
       !_control->IsSimulate() && !_control->IsMonitor()) {
        if(wParam == VK_ESCAPEQ) {
            ClearTextCellSel();
            QWidget::repaint();   // 覆盖层刷新：内容没变（走 MarkContentDirty 会反清选中）
            event->accept();
            return;
        }
        const QString typed = event->text();
        if(!typed.isEmpty() && typed.at(0).isPrint() &&
           !(event->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier))) {
            if(const TextCellHit *cell = TextCellForSel()) {
                BeginTextCellEdit(*cell);
                if(m_textEdit != nullptr) {
                    m_textEdit->setText(typed);
                    m_textEdit->setCursorPosition(typed.size());
                }
                QWidget::repaint();
                event->accept();
                return;
            }
        }
    }

    if(_control->IsSimulate())
    {
        switch(wParam)
        {
        case VK_DOWNQ:
        case VK_UPQ:
        case VK_LEFTQ:
        case VK_RIGHTQ:
            _control->MoveCursorKeyboard(wParam);
            repaint();
            event->accept();
            return;
        case VK_RETURNQ:
            // 梯级断点暂停中：回车 = 继续，不退出仿真也不穿透到编辑弹窗
            if(_control->GetSimulate() != nullptr &&
               _control->GetSimulate()->BreakpointPaused()) {
                _control->GetSimulate()->BreakpointContinue();
                repaint();
                event->accept();
                return;
            }
            if(!_control->IsMonitor())
                _control->ToggleSimulationMode();
            repaint();
            event->accept();
            return;
        case VK_ESCAPEQ:
            if(!_control->IsMonitor())
                _control->ToggleSimulationMode();
            repaint();
            event->accept();
            return;
        }
    }
    auto shift=(event->modifiers() & Qt::ShiftModifier)!=0;
    _control->SetShiftDown(shift);

    switch(wParam)
    {
    case VK_UPQ:
    case VK_DOWNQ:
        // Shift+方向 = 扩展选择（CODESYS OnKeyDown 对方向键不看 Shift，由
        // MoveToCell 读 Control.ModifierKeys 决定是否扩展选区）。梯级上/下移
        // 因此改绑 Ctrl+Shift+↑/↓（见 MainControl 的 PushRung*Menu 快捷键）。
        _control->MoveCursorKeyboard(wParam);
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
        // 与 CODESYS 一致：Shift+Tab 同样落在扩展选择上（走 MoveCursorKeyboard，
        // 它读 SetShiftDown 下来的修饰键）。
        _control->MoveCursorKeyboard(wParam == VK_TABQ ? VK_RIGHTQ : VK_LEFTQ);
        event->accept();
        repaint();
        break;

    case VK_RETURNQ:
        // 梯级断点暂停中：回车 = 继续（CODESYS Debug > Run）
        if(_control->GetSimulate() != nullptr &&
           _control->GetSimulate()->BreakpointPaused()) {
            _control->GetSimulate()->BreakpointContinue();
            repaint();
            break;
        }
        if(!_control->IsMonitor())
            _control->EditSelectedElement();
        repaint();
        break;

    case VK_ESCAPEQ:
        // Esc：分层退回 —— 先解除武装支路，再退框选多选，再退走线/扩展行高亮
        //（主选中/光标保留——它是插入锚点）
        if(m_branchArm) {
            m_branchArm = false;
            QWidget::repaint();
            event->accept();
            break;
        }
        if(_control->GetCircuit()->HasMultiSelection()) {
            _control->GetCircuit()->ClearMultiSelection();
            repaint();
        } else if(HasWireSelection() || HasPinSelection()) {
            ClearWireSelection();
            repaint();
        }
        m_extraSelBox = nullptr;
        m_extraSelIdx = -1;
        break;

    case VK_DELETEQ:
        // F2: Del on a selected extra-input row removes it (CODESYS rule:
        // inputs are deletable only above MinInputPinCount -- the two fixed
        // ones always stay, so only extras can go)
        if(m_extraSelBox != nullptr && !_control->IsSimulate() &&
           !_control->IsMonitor()) {
            Circuit *cirDel = _control->GetCircuit();
            if(cirDel == nullptr || cirDel->StructGen() != m_extraSelStructGen ||
               !cirDel->ContainsLeaf(m_extraSelBox)) {
                m_extraSelBox = nullptr;
                m_extraSelIdx = -1;
            } else {
                ElemLeaf *bx = m_extraSelBox;
                const int idx = m_extraSelIdx;
                m_extraSelBox = nullptr;
                m_extraSelIdx = -1;
                if(idx >= 0) _control->BoxRemoveExtraInputAt(bx, idx);
                repaint();
                break;
            }
        }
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
            Circuit *cirPin = _control->GetCircuit();
            if(cirPin == nullptr || cirPin->StructGen() != m_pinSelStructGen ||
               !cirPin->ContainsLeaf(m_pinSelBox)) {
                ClearPinSelection();
                ClearWireSelection();
                break;
            }
            ElemLeaf *box = m_pinSelBox;
            const int row = m_pinSelRow;
            ClearPinSelection();
            ClearWireSelection();
            _control->AddBoxInputBranch(box, row);
            repaint();
            event->accept();
        }
        break;

    case Qt::Key_A:
        // Ctrl+A（CODESYS ISupportsMultiSelection）：全选当前 POU 的全部元件
        if((event->modifiers() & Qt::ControlModifier) && !_control->IsMonitor()) {
            _control->GetCircuit()->SelectAllElements();
            repaint();
            event->accept();
        }
        break;

    case Qt::Key_End:
        // 裸 End = 本网络最后一个元件（对侧 NWLEditor.cs:2350-2382 的 NavigationLastCell）；
        // 本级没有可导航元件时维持原状 —— 以前裸 End 本来也不做事，不新增副作用。
        // Ctrl+End 仍是 EndOfDocument（下面走原来的文档末尾路径）。
        if(!(event->modifiers() & Qt::ControlModifier) && !_control->IsMonitor()) {
            if(_control->GetCircuit()->MoveCursorToNetworkEdge(FALSEQ)) {
                repaint();
                event->accept();
            }
            break;
        }
        // Ctrl+End（CODESYS EndOfDocument）：选中全图最后一个元件并滚到可见
        if((event->modifiers() & Qt::ControlModifier) && !_control->IsMonitor()) {
            if(_control->GetCircuit()->MoveCursorBottomRight()) {
                QScrollArea* sa = _control->GetScrollArea();
                if(sa != nullptr && sa->verticalScrollBar() != nullptr)
                    sa->verticalScrollBar()->setValue(
                        sa->verticalScrollBar()->maximum());
                repaint();
            }
            event->accept();
        }
        break;

    case Qt::Key_F9:
        // Breakpoint (CODESYS Debug menu: F9 toggles at the cursor). B-4:
        // element level first (element rect) - the rung flag is the fallback
        // when nothing selectable sits under the cursor. This branch only
        // gets the key because event()'s ShortcutOverride clause claims F9
        // from the host window's connect & run shortcut while in edit state.
        // 批BR：在线监视态同样受理（与 FBD/SFC/CFC 一致；断点不落工程文件、不标脏）。
        if(!_control->IsSimulate()) {
            _control->ToggleBreakpointAtRung();
            repaint();
        }
        event->accept();
        break;

    case Qt::Key_F10:
    case Qt::Key_F11: {
        // LD single-stepping, same keys as the editor's debug actions:
        // F10 = one cycle, F11 = one step. Only meaningful while the LD
        // simulation is paused on a breakpoint; otherwise the key is left
        // alone (the event() ShortcutOverride only claims it in that state,
        // so the host window's own F10/F11 actions keep working elsewhere).
        Simulate *simStep = _control->GetSimulate();
        if(simStep != nullptr && simStep->BreakpointPaused()) {
            if(event->key() == Qt::Key_F10) simStep->BreakpointStepCycle();
            else simStep->BreakpointStep();
            repaint();
            event->accept();
        }
        break;
    }

    case Qt::Key_B:
        // G7 两段式分支（CODESYS SetBranchPoint）：选中走线 + B = 武装起点；
        // 武装中再按 B = 解除（Esc 同效）。落点由第二击（鼠标）完成。
        if(!_control->IsSimulate() && !_control->IsMonitor()) {
            if(m_branchArm) {
                m_branchArm = false;
            } else if(HasWireSelection()) {
                m_branchRung = RungAtPoint(m_wireSelPos.toPoint());
                if(m_branchRung >= 0) {
                    m_branchArm = true;
                    m_branchAnchor = m_wireSelPos;
                }
            }
            repaint();
            event->accept();
        }
        break;

    case Qt::Key_0:
        if((event->modifiers() & Qt::ControlModifier) &&
           !(event->modifiers() & Qt::AltModifier)) {
            SetZoom(1.0);
            event->accept();
        }
        break;

    case Qt::Key_Equal:
    case Qt::Key_Plus:
        if((event->modifiers() & Qt::ControlModifier) &&
           !(event->modifiers() & Qt::AltModifier)) {
            SetZoom(m_zoom * 1.15);
            event->accept();
        }
        break;

    case Qt::Key_Minus:
        if((event->modifiers() & Qt::ControlModifier) &&
           !(event->modifiers() & Qt::AltModifier)) {
            SetZoom(m_zoom / 1.15);
            event->accept();
        }
        break;

    case Qt::Key_M:
        // 放大镜（loupe）：Ctrl+Alt+M 开关，光标旁浮层显示放大区域
        if((event->modifiers() & Qt::ControlModifier) &&
           (event->modifiers() & Qt::AltModifier)) {
            m_magnifier = !m_magnifier;
            QWidget::repaint();
            event->accept();
        }
        break;

    case Qt::Key_Home:
        // 对侧 NWLEditor.cs:2350-2382：**裸 Home 回本网络的第一个元件**，Ctrl+Home 才回
        // 文档开头。本级没有可导航元件（禁用的网络等）时回退到文档开头 —— 总比什么都不做可预期。
        if(!_control->IsMonitor()) {
            if(event->modifiers() & Qt::ControlModifier)
                _control->GetCircuit()->MoveCursorTopLeft();   // Ctrl+Home = 文档开头
            else if(!_control->GetCircuit()->MoveCursorToNetworkEdge(TRUEQ))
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
        // 裸 F2 = 编辑选中元件的属性框（与 Return 同一条路，既有键位不动）；
        // 书签借用修饰键（CODESYS 的 F2 系）：Ctrl+F2 切换当前梯级书签、
        // Shift+F2 跳上一个、Alt+F2 跳下一个（裸 F2 让给编辑属性）
        if(event->modifiers() & Qt::ControlModifier) {
            if(!_control->IsSimulate() && !_control->IsMonitor()) {
                _control->ToggleBookmarkAtRung();
                repaint();
            }
            event->accept();
        } else if(event->modifiers() & Qt::ShiftModifier) {
            _control->GotoBookmark(TRUEQ);
            event->accept();
        } else if(event->modifiers() & Qt::AltModifier) {
            _control->GotoBookmark(FALSEQ);
            event->accept();
        } else if(!_control->IsMonitor()) {
            // 裸 F2：编辑态优先就地编辑选中元件的主名称格（触点/线圈操作数 > FB 实例名 > 盒类型名），
            // 无就地文字单元的元件（注释/EXEC/LUT 等）回退属性弹窗（Enter 仍固定走属性弹窗）。
            const TextCellHit *primary = nullptr;
            if(!_control->IsSimulate() && !textCellEditing()) {
                ElemLeaf *sel = _control->GetCircuit() ? _control->GetCircuit()->GetSelected() : nullptr;
                int bestRank = 99;
                for(const TextCellHit &h : m_textCells) {
                    if(h.box != sel) continue;
                    const int rank = (h.kind == 4) ? 0 : (h.kind == 1) ? 1 : (h.kind == 0) ? 2 : 99;
                    if(rank < bestRank) { bestRank = rank; primary = &h; }
                }
            }
            if(primary != nullptr) {
                BeginTextCellEdit(*primary);
                QWidget::repaint();
            } else {
                _control->EditSelectedElement();
                repaint();
            }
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
    *gy = (y - Y_PADDING)/(POS_HEIGHT*FONT_HEIGHT);
    // 可变列宽：像素 → 逻辑列过该行所在梯级的列表（无 Circuit 时退回恒等）
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    *gx = cir ? cir->GxAtPx(x, *gy)
              : (x - X_PADDING)/(POS_WIDTH*FONT_WIDTH);
}

//-----------------------------------------------------------------------------
// 可变列宽：列表访问 / 梯级量宽 / 提交。
// 模型见 drawwindow.h：逻辑列（显示矩阵 gx，登记宽 POS_WIDTH）→ 物理字符起点
// m_curCols。画梯级前先 MeasureRungCols 填表；画的时候 cx 恒落在某列起点上。
//-----------------------------------------------------------------------------
int DrawWidget::ColStart(int g) const
{
    constexpr int N = DISPLAY_MATRIX_X_SIZE;
    if(!m_useColTable || g <= 0) return g*POS_WIDTH;
    if(g > N) return m_curCols[N] + (g - N)*POS_WIDTH;
    return m_curCols[g];
}

int DrawWidget::LogicalColAt(int cx) const
{
    constexpr int N = DISPLAY_MATRIX_X_SIZE;
    if(!m_useColTable || cx < 0) return cx/POS_WIDTH;
    if(cx >= m_curCols[N]) return N + (cx - m_curCols[N])/POS_WIDTH;
    int lo = 0, hi = N;   // 最大的 g 使 m_curCols[g] <= cx（表单调递增）
    while(lo < hi) {
        const int mid = (lo + hi + 1)/2;
        if(m_curCols[mid] <= cx) lo = mid; else hi = mid - 1;
    }
    return lo;
}

// 递归量一个元素（按 DrawElement 的版面：串联顺排、并联各支路同起列）。非方块元素
// 的列标成"定宽"；方块记下 {起列, 登记列数, 内容所需物理宽度}。喂养并联块整块按
// 定宽处理（块内分支与方块的收线几何依赖整格排布）。
void DrawWidget::MeasureElementCols(PainterPtr Hcr, int which, void *elem, int col,
    std::vector<BoxReq> &boxes, std::vector<char> &fixed)
{
    constexpr int N = DISPLAY_MATRIX_X_SIZE;
    auto markFixed = [&](int c0, int n) {
        for(int c = c0; c < c0 + n; c++)
            if(c >= 0 && c < N) fixed[c] = 1;
    };
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        int c = col;
        for(int i = 0; i < s->count; i++) {
            MeasureElementCols(Hcr, s->contents[i].which, s->contents[i].d.any, c,
                               boxes, fixed);
            c += CountWidthOfElement(s->contents[i].which, s->contents[i].d.any, c);
        }
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
        // 并联通用树（2026-10-09）：列几何全部由规划器 LdBuildBounds 唯一给出
        // （支路起笔列 / 方块让开列 / 最大支路宽都在那儿算一次），本函数只把
        // 结论落成列宽表请求 —— 旧的内联算式已删，别再在这里重写一份。
        const int base0 = m_feedLaneBase;
        const LdBounds b = LdBuildBounds(which, elem, col);
        m_feedLaneBase = base0;   // 宽度递归不改车道基线（既有契约）
        if(b.boxCol >= 0) {
            // 喂养尾方块：支路起笔列 = 本并联块自己的起列（顶层并联在 col=0，
            // 与旧口径一致）。**不能**恒用 FEED_LEG_COL：嵌套喂养（一条腿里再
            // 喂一个方块）若也从 0 起笔，内层腿会压在外层腿上、内层方块落进
            // 外层方块里 —— 用户看到的"两个指令叠在一起"。
            // 方块落在支路最大宽度**之后**（方块给支路让开），不早于本块起始列 ——
            // 分支末端到方块左缘的收线只依赖物理坐标，不依赖整格排布。
            const int legCol = qMax(col, FEED_LEG_COL);
            for(int i = 0; i < p->count - 1; i++)
                MeasureElementCols(Hcr, p->contents[i].which, p->contents[i].d.any,
                                   legCol, boxes, fixed);
            ElemLeaf *feedBox = nullptr;
            int feedWhich = 0;
            IsParallelFeedMode(p, &feedBox, &feedWhich);
            // b.boxCol 与 col 同为**列**口径（规划器返回列），直接用，别再折算
            MeasureElementCols(Hcr, feedWhich, feedBox, b.boxCol, boxes, fixed);
            return;
        }
        for(int i = 0; i < p->count; i++)
            MeasureElementCols(Hcr, p->contents[i].which, p->contents[i].d.any, col,
                               boxes, fixed);
        return;
    }
    ElemLeaf *leaf = static_cast<ElemLeaf *>(elem);
    const int cells = InsnBoxCols(which, leaf);
    if(cells > 0) {
        boxes.push_back({ col, cells, InsnBoxPhysWidth(Hcr, which, leaf, 0, cells) });
        return;
    }
    markFixed(col, CountWidthOfElement(which, elem, col));
}

// 量整个梯级并填 m_curCols。被方块覆盖、且没有任何非方块元素占着的列，起步缩到
// 1 字符（只留一个字符放并联竖线/导线接头），再按各方块的需要宽度从其首列起补到
// 够为止（每列至多补回整格）；其余列保持整格。所有行共用这张表，所以并联支路里
// 的方块也能收窄，列照样对齐。
void DrawWidget::MeasureRungCols(PainterPtr Hcr, ElemSubcktSeries *rung)
{
    constexpr int N = DISPLAY_MATRIX_X_SIZE;
    std::vector<BoxReq> boxes;
    std::vector<char> fixed(N, 0), covered(N, 0);
    const QFont fontSaved = Hcr->font();   // 量宽会切画笔字体
    MeasureElementCols(Hcr, ELEM_SERIES_SUBCKT, rung, 0, boxes, fixed);
    Hcr->setFont(fontSaved);
    int w[N];
    for(const BoxReq &b : boxes)
        for(int c = b.col; c < b.col + b.cells; c++)
            if(c >= 0 && c < N) covered[c] = 1;
    for(int c = 0; c < N; c++)
        w[c] = (covered[c] && !fixed[c]) ? 1 : POS_WIDTH;
    for(const BoxReq &b : boxes) {
        int sum = 0;
        for(int c = b.col; c < b.col + b.cells; c++)
            sum += (c >= 0 && c < N) ? w[c] : POS_WIDTH;
        int deficit = b.w - sum;
        for(int c = b.col; deficit > 0 && c < b.col + b.cells; c++) {
            if(c < 0 || c >= N) continue;
            const int add = qMin(deficit, POS_WIDTH - w[c]);
            w[c] += add;
            deficit -= add;
        }
    }
    m_curCols[0] = 0;
    for(int g = 0; g < N; g++) m_curCols[g + 1] = m_curCols[g] + w[g];
}

// 提交当前梯级的列表（含绘制期行尾吸收线对它的修正）给 Circuit：显示行
// [gyBegin, gyEnd) 共用（命中/选中/插入的"格 ↔ 像素"换算都读它）
void DrawWidget::CommitRungColMap(int gyBegin, int gyEnd)
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    if(cir == nullptr) return;
    cir->SetColPhysRows(gyBegin, gyEnd, m_curCols);
}

//=============================================================================
// P2 布局/落笔分离（2026-10-08，见 docs/LadderApp绘制管线改造规划）
//
// 布局半程：BuildRungLayout 走查梯级（LayoutWalkElement），每个叶子产出一个
// LdCell（落点 + 列几何 + 命中口径），产出按梯级缓存（P3，纪元失配即重建）。
// 落笔半程：PaintRungLayout 按层遍历 cells，PaintCell 把绘制**委托**给既有
// 绘制函数（DrawLeaf → DrawLeafBody / DrawInsnBox 一路）——同一个函数、同一组
// 入参，与旧路径像素一致；落笔期不再做几何度量。
//
// 迁移批次（LD_LAYOUT 档位，整级判定、级内不混用）：
//   1：占位符 / 触点 / 线圈
//   2：+ 短接 / 断开 / 注释
//   3：+ 指令盒族（TON…ST_CALL、RS、R_TRIG/F_TRIG，DrawLeafBody 的 box case 表）
//      + 行尾族（JMP/LBL/RET，B-3：布局复刻 DrawEndOfLine 的补格/吸收线走法）
// 并联子电路整级走旧路径（P5 收编包围盒时一并进 cell）。
//=============================================================================

// 指令盒族（与 DrawLeafBody 的 box case 表 5282-5318 逐一对应；改一处必须改两处）
static bool LdIsBoxLeafKind(int which)
{
    switch(which) {
    case ELEM_TON: case ELEM_TOF: case ELEM_RTO: case ELEM_CTU: case ELEM_CTD:
    case ELEM_CTC: case ELEM_EQU: case ELEM_NEQ: case ELEM_GRT: case ELEM_GEQ:
    case ELEM_LES: case ELEM_LEQ: case ELEM_ADD: case ELEM_SUB: case ELEM_MUL:
    case ELEM_DIV: case ELEM_MOD: case ELEM_SHL: case ELEM_SHR: case ELEM_ROL:
    case ELEM_ROR: case ELEM_AND: case ELEM_OR: case ELEM_XOR: case ELEM_NOT:
    case ELEM_NEG: case ELEM_MOVE: case ELEM_CONV: case ELEM_EXEC:
    case ELEM_RS: case ELEM_RES:
    case ELEM_SHIFT_REGISTER: case ELEM_LOOK_UP_TABLE: case ELEM_RANGE:
    case ELEM_SERVO_MOVE: case ELEM_SERVO_HOME: case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG: case ELEM_SERVO_STOP: case ELEM_ST_CALL:
    // CODESYS 的 R_TRIG / F_TRIG：单触发从"触点形态"迁移成指令盒（CLK/Q +
    // 框体上方实例名），见 ldmicro.h 的 ElemOneShot
    case ELEM_ONE_SHOT_RISING: case ELEM_ONE_SHOT_FALLING:
        return true;
    default:
        return false;
    }
}

// 该叶在当前档位下是否已迁移
static bool LdLeafMigratedLevel(int which, int level)
{
    switch(which) {
    case ELEM_PLACEHOLDER:
    case ELEM_CONTACTS:
    case ELEM_COIL:
        return level >= 1;
    case ELEM_OPEN:
    case ELEM_SHORT:
    case ELEM_COMMENT:
        return level >= 2;
    case ELEM_PARALLEL_SUBCKT:
        // P5：并联容器 —— 几何由 LdBuildBounds 推出，落笔整块委托 DrawElement
        return level >= 4;
    case ELEM_JMP:
    case ELEM_LBL:
    case ELEM_RET:
        // B-3 end-of-line family: the layout replicates DrawEndOfLine's pad-fill
        // and absorb-line walk (padGx0/padGx1 feed the matrix commit), painting
        // still delegates to DrawEndOfLine.
        return level >= 3;
    default:
        return LdIsBoxLeafKind(which) ? (level >= 3) : false;
    }
}

// 整级扫描：串联/并联都递归（并联支路里出现未迁移叶时该级回退旧路径，
// 级内不混用）。未迁移叶 → false。
static bool LdScanFullyMigratedElem(int which, const void *elem, int level)
{
    if(which == ELEM_SERIES_SUBCKT) {
        const ElemSubcktSeries *s = static_cast<const ElemSubcktSeries *>(elem);
        if(s == nullptr) return false;
        for(int i = 0; i < s->count; i++) {
            if(!LdScanFullyMigratedElem(s->contents[i].which,
                                        s->contents[i].d.any, level))
                return false;
        }
        return true;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        if(level < 4) return false;
        const ElemSubcktParallel *p = static_cast<const ElemSubcktParallel *>(elem);
        if(p == nullptr) return false;
        for(int i = 0; i < p->count; i++) {
            if(!LdScanFullyMigratedElem(p->contents[i].which,
                                        p->contents[i].d.any, level))
                return false;
        }
        return true;
    }
    return LdLeafMigratedLevel(which, level);
}

bool DrawWidget::RungFullyMigrated(ElemSubcktSeries *rung) const
{
    return LdScanFullyMigratedElem(ELEM_SERIES_SUBCKT, rung, LdEnvLayoutLevel());
}

// 叶子画完后游标推进的物理字符数（与 DrawLeafBody 的推进逐一对应：
// 注释横铺行宽、指令盒取列宽表物理宽、其余恒一格 POS_WIDTH）
int DrawWidget::LeafAdvanceChars(int which, ElemLeaf *leaf, int cx)
{
    if(which == ELEM_COMMENT) return ColsAvailable*POS_WIDTH;
    if(LdIsBoxLeafKind(which)) {
        const int cols = InsnBoxCols(which, leaf);
        const int gFirst = LogicalColAt(cx);
        return m_useColTable ? ColStart(gFirst + cols) - ColStart(gFirst)
                             : cols*POS_WIDTH;
    }
    return POS_WIDTH;
}

int DrawWidget::LdLayoutLevel()
{
    if(m_ldLayoutLevel < 0) m_ldLayoutLevel = LdEnvLayoutLevel();
    return m_ldLayoutLevel;
}

//---- P3 增量重建（2026-10-09）--------------------------------------------------
// 布局纪元 = **只保留"真的与具体梯级无关"的全局量**：光标/仿真/编辑态/尺寸/列宽/
// 光标风格。内容版本号 m_contentVersion 不再进来 —— 它会让任何一次编辑让所有
// 梯级的缓存一起失配；梯级自身内容由逐梯级深度指纹判定（RungFingerprint，
// 见下方）。缓冲版本仍用 m_contentVersion ^ m_frameFingerprint（那必须整幅作废，
// 缓冲是单张大图）。
//-----------------------------------------------------------------------------
quint64 DrawWidget::LayoutEpoch() const
{
    quint64 h = 1469598103934665603ULL;
    auto mix = [&h](quint64 v) {
        h ^= v + 0x9E3779B97F4A7C15ULL + (h << 6) + (h >> 2);
    };
    mix((quint64)(unsigned)ColsAvailable);
    mix((quint64)(unsigned)const_cast<DrawWidget *>(this)->ScreenColsAvailable());
    mix((quint64)(unsigned)width());
    mix((quint64)(unsigned)height());
    mix((quint64)(unsigned)(m_rungEditIdx + 1));
    mix(m_rungEditIsComment ? 0x51u : 0u);
    mix(EditorServices::IsLdCursorStyle() ? 0x62u : 0u);
    mix(LiveView() ? 0x77u : 0u);
    // 结构世代（整程序重建/撤销换栈时 +1，见 Circuit::StructGen）：那些路径
    // 释放并重建全部节点，而分配器常把同尺寸块复用回同一地址 —— 只靠 rung
    // 指针 + 内容指纹，布局缓存会误命中并解引用悬垂的 cell.leaf/cell.parallel。
    mix((quint64)(unsigned)_control->GetCircuit()->StructGen());
    // ST 目录的引脚规格：InsnBoxRows/Cols 读它（ST_CALL 的列数/行数），目录由
    // 宿主异步注入 —— 不进来就会出现"布局按 2 列算、落笔按 3 列画"的分叉。
    mix((quint64)EditorServices::StCallCatalogGen());
    mix((quint64)(unsigned)LdmPosWidth());
    mix((quint64)(unsigned)LdmPosHeight());
    return h ? h : 1;
}

// 布局走查：镜像旧 DrawElement 的串联/并联/叶子控制流，只推进游标、产出 cell，
// 不落笔。cy 为**绝对**字符行（含表头位移），与落笔起点同一口径 —— 落笔委托
// 绘制时 cell 的 (cx, cy) 就是旧走查在该叶处的游标值。
// 串联循环里的 m_feedLaneBase/tallChar 簿记与 DrawElement/CountHeightOfElement
// 的串联循环逐句同源：并联（喂养）迁移后 laneBase 的序列决定车道可占区，不复刻
// 会画错行。
void DrawWidget::LayoutWalkElement(int which, void *elem, int *cx, int *cy, LdRungLayout &L)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        int tallChar = 0;
        for(int i = 0; i < s->count; i++) {
            // 车道分配基线（与 DrawElement 的串联循环同源）：前缀兄弟占掉的字符
            // 行之下才是下一个喂养并联车道的可占区
            m_feedLaneBase = qMax(0, tallChar);
            LayoutWalkElement(s->contents[i].which, s->contents[i].d.any, cx, cy, L);
            if(L.bailed) return;
            m_feedLaneBase = qMax(0, tallChar);
            const int childH = CountHeightOfElement(s->contents[i].which,
                                                    s->contents[i].d.any);
            if(childH*POS_HEIGHT > tallChar) tallChar = childH*POS_HEIGHT;
        }
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT && LdLayoutLevel() >= 4) {
        // P5：并联容器 cell —— 几何由 LdBuildBounds 推出（唯一出处），落笔整块
        // 委托 DrawElement（同一函数同一入参，像素零回归）。支路叶不进 cell：
        // 命中/能量登记仍由落笔原样完成。
        const int gStart = LogicalColAt(*cx);
        // 车道分配基线：走查到此处的 m_feedLaneBase 与旧落笔路径同源（串联循环
        // 步进，见上面的 tallChar 簿记）；记进 cell 供落笔期恢复 —— DrawElement
        // 的喂养分支读它，而落笔期没有串联循环替它步进。
        const int laneBaseHere = m_feedLaneBase;
        LdBounds b = LdBuildBounds(which, elem, gStart);
        b.laneBase = laneBaseHere;
        LdCell cell;
        cell.which = which;
        cell.leaf = nullptr;
        cell.parallel = elem;
        cell.par = b;
        cell.cx = *cx;
        cell.cy = *cy;
        cell.layer = LD_LAYER_CELL;
        cell.advC = ColStart(gStart + b.wCols) - *cx;
        cell.gx = -1;      // 容器不进显示矩阵（支路叶的登记由落笔完成）
        cell.gy = -1;
        cell.bounds = QRectF(X_PADDING + (*cx)*FONT_WIDTH,
                             Y_PADDING + (*cy)*FONT_HEIGHT,
                             cell.advC*FONT_WIDTH,
                             b.hRows*POS_HEIGHT*FONT_HEIGHT);
        L.cells.push_back(cell);
        ++LdDiagCellsEmitted;
        *cx = ColStart(gStart + b.wCols);
        return;
    }
    if(which == ELEM_JMP || which == ELEM_LBL || which == ELEM_RET) {
        // B-3 end-of-line family. The layout replicates DrawEndOfLine's two
        // steps: (1) pad-fill - advance the cursor over the padding logical
        // columns up to gTarget = ColsAvailable-1 (thisWidth == 1); (2) the
        // absorb line - shift the tail columns so the element lands on its
        // identity column. The m_curCols rewrite below is verbatim the old
        // paint-time mutation, which is why BuildRungLayout snapshots the
        // column table AFTER this walk. Painting still delegates to
        // DrawEndOfLine; the pad cells are registered by CommitRungMatrix
        // via padGx0/padGx1.
        ElemLeaf *leaf = static_cast<ElemLeaf *>(elem);
        LdCell cell;
        cell.which = which;
        cell.leaf = leaf;
        cell.cx = *cx;              // pad-fill start (paint re-runs the fill)
        cell.cy = *cy;
        cell.layer = LD_LAYER_CELL;
        cell.padGx0 = LogicalColAt(*cx);
        cell.padGx1 = ColsAvailable - 1;
        for(int gx = cell.padGx0; gx < cell.padGx1; gx++)
            *cx += ColStart(gx + 1) - ColStart(gx);
        if(m_useColTable) {
            const int ext = cell.padGx1*POS_WIDTH - ColStart(cell.padGx1);
            if(ext > 0 && LogicalColAt(*cx) == cell.padGx1) {
                *cx += ext;
                for(int g = cell.padGx1; g <= DISPLAY_MATRIX_X_SIZE; g++)
                    if(g >= 0) m_curCols[g] += ext;
            }
        }
        const int fillAdv = *cx - cell.cx;
        *cx += POS_WIDTH;
        cell.advC = fillAdv + POS_WIDTH;
        // 登记锚点：与旧 DrawLeafBody 尾部同一算式（此刻表已含吸收线位移）
        cell.gx = LogicalColAt(*cx - 1);
        cell.gy = *cy/POS_HEIGHT;
        cell.bounds = QRectF(X_PADDING + (*cx - POS_WIDTH)*FONT_WIDTH,
                             Y_PADDING + (*cy)*FONT_HEIGHT,
                             POS_WIDTH*FONT_WIDTH, FONT_HEIGHT);
        L.cells.push_back(cell);
        ++LdDiagCellsEmitted;
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT || !LdLeafMigratedLevel(which, LdLayoutLevel())) {
        // 整级扫描（RungFullyMigrated）理应先把这类挡住；走到这里说明两处判定
        // 漂移了 —— 保守回退旧路径，本帧不再使用这份布局
        L.bailed = true;
        return;
    }

    ElemLeaf *leaf = static_cast<ElemLeaf *>(elem);
    LdCell cell;
    cell.which = which;
    cell.leaf = leaf;
    cell.cx = *cx;
    cell.cy = *cy;
    cell.layer = LD_LAYER_CELL;
    if(LdIsBoxLeafKind(which)) {
        cell.boxCols = InsnBoxCols(which, leaf);
        cell.boxStartCx = *cx;
        cell.boxGxFirst = LogicalColAt(*cx);
        cell.boxPhysW = m_useColTable
            ? ColStart(cell.boxGxFirst + cell.boxCols) - ColStart(cell.boxGxFirst)
            : cell.boxCols*POS_WIDTH;
        cell.boxRows = InsnBoxRows(which, leaf);
        cell.advC = cell.boxPhysW;
    } else {
        cell.advC = LeafAdvanceChars(which, leaf, *cx);
    }
    *cx += cell.advC;

    // 命中/矩阵口径：与旧 DrawLeafBody 尾部同一算式（指令盒取末格为锚）
    const int cxAfter = *cx;
    cell.gx = (cell.boxRows > 0) ? (cell.boxGxFirst + cell.boxCols - 1)
                                 : LogicalColAt(cxAfter - 1);
    cell.gy = cell.cy/POS_HEIGHT;
    if(cell.boxRows > 0) {
        cell.bounds = QRectF(X_PADDING + cell.boxStartCx*FONT_WIDTH,
                             Y_PADDING + cell.cy*FONT_HEIGHT,
                             cell.boxPhysW*FONT_WIDTH, cell.boxRows*FONT_HEIGHT);
    } else {
        cell.bounds = QRectF(X_PADDING + (cxAfter - POS_WIDTH)*FONT_WIDTH,
                             Y_PADDING + cell.cy*FONT_HEIGHT,
                             POS_WIDTH*FONT_WIDTH, FONT_HEIGHT);
    }
    L.cells.push_back(cell);
    ++LdDiagCellsEmitted;
}

// P3：一个梯级在"当前这一刻"的布局纪元 = 逐梯级深度指纹 ⊕ 全局量（LayoutEpoch）。
// 布局半程（BuildRungLayout 写入）与判定（RungLayoutUsable 比较）共用这一个式子：
// 一式两处，写歪就是"改了不重建"（错用旧布局）或"永远重建"（增量收益归零）。
static inline quint64 RungEpochOf(quint64 rungFP, quint64 globalEpoch)
{
    return rungFP ^ globalEpoch;
}

// 重建一级：量列宽 → 布局走查 → 汇总（高度/终列/包围盒）。走查自带 bailed
// 出口：撞见未迁移结构时本级回退旧路径（bailed 被记住，不再重复重建）。
void DrawWidget::BuildRungLayout(PainterPtr Hcr, int rungIndex, ElemSubcktSeries *rung,
                                 int topRow)
{
    if((int)m_rungLayouts.size() <= rungIndex)
        m_rungLayouts.resize((size_t)rungIndex + 1);
    LdRungLayout &L = m_rungLayouts[rungIndex];
    L.reset();
    L.rungIndex = rungIndex;
    L.topRow = topRow;
    L.key = rung;
    // P3：布局纪元 = 本梯级深度指纹 ⊕ 全局量。改了本梯级才重建本梯级。
    EnsureRungFingerprints();
    L.epoch = RungEpochOf(
        (rungIndex >= 0 && rungIndex < (int)m_rungFP.size())
            ? m_rungFP[(size_t)rungIndex] : 0ULL,
        LayoutEpoch());

    // 量宽：填 m_curCols（与旧路径同一函数、同一前置状态 —— 此刻 m_useColTable
    // 仍是 false，与旧流程 MeasureRungCols 的调用点一致）
    MeasureRungCols(Hcr, rung);

    const bool useSaved = m_useColTable;
    m_useColTable = true;
    int cx = 0;
    int cy = topRow;
    LayoutWalkElement(ELEM_SERIES_SUBCKT, rung, &cx, &cy, L);
    m_useColTable = useSaved;
    // B-3：列宽表快照挪到走查**之后** —— 行尾族（JMP/LBL/RET）在走查里按旧落笔
    // 口径改写 m_curCols 的吸收线位移，快照必须带上（旧路径 CommitRungColMap 存
    // 的也是落笔后的表）。其余元素不改表，快照内容与走查前逐字节相同。
    memcpy(L.curCols, m_curCols, sizeof(L.curCols));

    L.endCx = cx;
    L.heightRows = CountHeightOfElement(ELEM_SERIES_SUBCKT, rung);

    // ---- P5 种子：包围盒表（内容盒 + 进/出点）----
    // 并联/喂养的容器盒与 in/out 点（大括号长度 = 首末支 Y 之差，与 CODESYS
    // BoxTreePainter 同一原理）是 P5 的正式目标；本轮先把数据模型与逐级汇总
    // 跑通，换血时消费方不动。
    if(!L.bailed && !L.cells.empty()) {
        QRectF box = L.cells[0].bounds;
        for(size_t i = 1; i < L.cells.size(); i++)
            box = box.united(L.cells[i].bounds);
        L.box = box;
        const qreal midY = (box.top() + box.bottom())/2.0;
        L.inPt = QPointF(box.left(), midY);
        L.outPt = QPointF(box.right(), midY);
        L.boundsNodes = (int)L.cells.size();
    }

    L.valid = true;
    ++LdDiagLayoutsBuilt;
}

// 判定：布局产物还能不能用。P3 起按**逐梯级**判 —— 指针 + 本梯级深度指纹 +
// 全局量，三者任一变化才重建这一级；别的梯级缓存继续命中。
bool DrawWidget::RungLayoutUsable(const LdRungLayout &L, const ElemSubcktSeries *rung,
                                  int rungIndex, int topRow) const
{
    if(!L.valid || L.key != static_cast<const void *>(rung)) return false;
    if(L.rungIndex != rungIndex || L.topRow != topRow) return false;
    const quint64 fp = (rungIndex >= 0 && rungIndex < (int)m_rungFP.size())
                           ? m_rungFP[(size_t)rungIndex] : 0ULL;
    return L.epoch == RungEpochOf(fp, LayoutEpoch());
}

// 叶子画完后的能量返回值（与 DrawLeafBody 逐一对应：触点取反，其余取叶自身）。
// 落笔前按产出顺序预推一遍，分层落笔时按 cell 取用 —— 层序改变的是落笔次序，
// 不是能量传播次序。
static BOOL LdLeafPowAfter(int which, ElemLeaf *leaf, BOOL poweredBefore)
{
    if(leaf == nullptr) return FALSEQ;
    if(which == ELEM_CONTACTS) {
        BOOL cond = leaf->poweredAfter;
        if(leaf->d.contacts.negated) cond = !cond;
        // 触点输出能流 = 入线能流 && 触点自身导通态（防止上游断开时下游出现假蓝线）
        return (poweredBefore && cond) ? TRUEQ : FALSEQ;
    }
    return leaf->poweredAfter;
}

// 并联容器的能量返回值：从**模型**递归推（布局/落笔都不参与，纯读模型态）。
// 与 DrawElement 的并联分支逐一对应：普通并联 = 任一分支有电则输出有电；
// 串联子电路逐级传递 poweredBefore；喂养 = 方块自身的返回值。
static BOOL LdElemPowAfter(int which, void *elem, BOOL poweredBefore, bool simulate)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        if(s == nullptr || s->count == 0) return FALSEQ;
        BOOL pw = poweredBefore;
        for(int i = 0; i < s->count; i++)
            pw = LdElemPowAfter(s->contents[i].which,
                                s->contents[i].d.any, pw, simulate);
        return pw;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
        if(p == nullptr) return FALSEQ;
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(p, &feedBox, &feedWhich))
            return LdLeafPowAfter(feedWhich, feedBox, poweredBefore);
        BOOL any = FALSEQ;
        for(int i = 0; i < p->count; i++)
            if(LdElemPowAfter(p->contents[i].which, p->contents[i].d.any,
                              poweredBefore, simulate))
                any = TRUEQ;
        // 与落笔侧同口径（DrawElement 的并联分支只在 LiveView 时汇合）：编辑态
        // 不汇合，否则模型里残留的上一轮在线能流会被预推当真，与落笔分叉。
        return simulate ? any : FALSEQ;
    }
    return LdLeafPowAfter(which, static_cast<ElemLeaf *>(elem), poweredBefore);
}

static BOOL LdPowAfterCell(const LdCell &cell, BOOL poweredBefore, bool simulate)
{
    if(cell.which == ELEM_PARALLEL_SUBCKT)
        return LdElemPowAfter(cell.which, cell.parallel, poweredBefore, simulate);
    return LdLeafPowAfter(cell.which, cell.leaf, poweredBefore);
}

void DrawWidget::PaintRungLayout(PainterPtr Hcr, int rungIndex)
{
    LdRungLayout &L = m_rungLayouts[rungIndex];
    // 落笔前恢复本梯级列宽表（落笔期 DrawLeafBody 的方块分支仍读 ColStart）
    memcpy(m_curCols, L.curCols, sizeof(m_curCols));
    const bool useSaved = m_useColTable;
    const bool paintSaved = m_paintingFromLayout;
    m_useColTable = true;
    m_paintingFromLayout = true;   // P6a：登记已由 CommitRungMatrix 提交，本趟不写矩阵

    auto plc = _control->GetProg();
    const size_t n = L.cells.size();
    m_pwScratch.resize(n);
    const bool liveNow = LiveView();
    BOOL pw = plc->rungPowered[rungIndex];
    for(size_t i = 0; i < n; i++) {
        m_pwScratch[i] = pw;
        pw = LdPowAfterCell(L.cells[i], pw, liveNow);
    }
    // 三遍分层（P4）：Below → Cell → Above。Below 遍自 B-4/B 起有实际内容 ——
    // 断点元素与"当前执行位置"的底色板。CODESYS 把它们画在 NWLNetworkCell
    // 自己的 Cell 遍里，而 GfxEdControl 是先父后子（父 Cell 遍 → 各子 cell
    // 三遍），所以它们物理上位于元素之下：正是我们的 Below 语义。
    for(int layer = 0; layer < LD_LAYER_COUNT; layer++) {
        if(layer == LD_LAYER_BELOW)
            DrawRungDebugUnderlays(Hcr, rungIndex, &L);
        for(size_t i = 0; i < n; i++) {
            const LdCell &cell = L.cells[i];
            if((int)cell.layer != layer) continue;
            PaintCell(Hcr, cell, m_pwScratch[i]);
        }
        // A-3: first real Above-layer content - the rung's riders (insert
        // cursor / online diff rings) ride the Above pass instead of the
        // viewport overlay tail. Inputs join AboveDecoFingerprint() so their
        // changes force a buffer rebuild.
        if(layer == LD_LAYER_ABOVE)
            DrawRungAboveDeco(Hcr, rungIndex);
    }
    m_useColTable = useSaved;
    m_paintingFromLayout = paintSaved;
}

// 单 cell 落笔：旧 DrawElement 叶子分支的原样复刻（底色/常态笔 → 选中高亮判定
// → DrawLeaf）。绘制本体全部委托既有函数 —— 这是"零回归"的底气：同一个函数、
// 同一组入参。P6a 起显示矩阵不再由落笔产出（登记走 CommitRungMatrix），走线/
// 芯片/表头等登记表仍随落笔产出（P6c 收编）。
void DrawWidget::PaintCell(PainterPtr Hcr, const LdCell &cell, BOOL poweredBefore,
                           bool diag)
{
    if(cell.which == ELEM_PARALLEL_SUBCKT) {
        // P5：并联容器落笔 —— 整块委托 DrawElement（入口的底色/高亮判定由它
        // 自己做，与旧路径同一函数；支路叶的登记/命中随之照旧）。
        // P6a：容器**内**的叶不是 cell（布局只为容器产一枚 gx=-1 的 cell，
        // CommitRungMatrix 覆盖不到），它们的登记仍由这次委托落笔负责 —— 临时
        // 关掉"落笔不登记"标记，画完恢复。
        const bool paintSaved = m_paintingFromLayout;
        m_paintingFromLayout = false;
        // 喂养车道基线：落笔期没有串联循环替 DrawElement 步进 m_feedLaneBase，
        // 用布局期记下的值恢复（普通并联不读它，同样设置保持语义一致）。
        m_feedLaneBase = cell.par.laneBase;
        int cx = cell.cx;
        int cy = cell.cy;
        const BOOL after = DrawElement(Hcr, cell.which, cell.parallel, &cx, &cy,
                                       poweredBefore);
        NormText(Hcr);
        if(diag) {
            if(cx - cell.cx != cell.advC)
                LdReportAdvanceMismatch(cell.which, cell.advC, cx - cell.cx,
                                        cell.gx, cell.gy);
            if(after != LdPowAfterCell(cell, poweredBefore, LiveView()))
                LdReportPowMismatch(cell.which,
                                    LdPowAfterCell(cell, poweredBefore, LiveView()),
                                    after);
        }
        m_paintingFromLayout = paintSaved;
        return;
    }
    ElemLeaf *leaf = cell.leaf;
    if(leaf == nullptr) return;
    UiPort::SetBkColorQ(this, Hcr, LiveView() ? HighlightColours.simBg
                                              : HighlightColours.bg);
    NormText(Hcr);
    // 幽灵预览与在线监控/仿真均不画编辑选中蓝框
    if(!m_ghostDraw && !LiveView() && !_control->IsMonitor() && !HasWireSelection() &&
       (leaf == _control->GetCircuit()->GetSelected() ||
        _control->GetCircuit()->IsMultiSelected(leaf))) {
        EmphText(Hcr);
        ThisHighlighted = TRUEQ;
    } else {
        ThisHighlighted = FALSEQ;
    }
    int cx = cell.cx;
    int cy = cell.cy;
    const BOOL after = DrawLeaf(Hcr, cell.which, leaf, &cx, &cy, poweredBefore);
    NormText(Hcr);
    // 对拍诊断：绘制函数自身的推进/能量返回值必须与布局期口径一致。漂移了说明
    // 两边有一侧改了没改另一侧 —— 这正是"多处版面必须同源"要防的。
    if(diag) {
        if(cx - cell.cx != cell.advC)
            LdReportAdvanceMismatch(cell.which, cell.advC, cx - cell.cx,
                                    cell.gx, cell.gy);
        if(after != LdPowAfterCell(cell, poweredBefore, LiveView()))
            LdReportPowMismatch(cell.which,
                                LdPowAfterCell(cell, poweredBefore, LiveView()),
                                after);
    }
}

// 对拍失配点名：每类报一次 stderr，并计数（--shot 探针 ld_layout_active 读）
void DrawWidget::LdReportAdvanceMismatch(int which, int expect, int actual,
                                        int gx, int gy)
{
    ++LdDiagAdvanceMismatch;
    static bool seen[128] = {false};
    if(which > 0 && which < 128 && !seen[which]) {
        seen[which] = true;
        fprintf(stderr, "ld_layout advance mismatch: which=0x%02x expect=%d actual=%d "
                "gx=%d gy=%d epoch=%llu\n",
                which, expect, actual, gx, gy,
                (unsigned long long)LayoutEpoch());
    }
}

void DrawWidget::LdReportPowMismatch(int which, BOOL expect, BOOL actual)
{
    ++LdDiagPowMismatch;
    static bool seen[128] = {false};
    if(which > 0 && which < 128 && !seen[which]) {
        seen[which] = true;
        fprintf(stderr, "ld_layout powered mismatch: which=0x%02x expect=%d "
                "actual=%d\n", which, (int)expect, (int)actual);
    }
}

// P6 种子自检：布局产出的登记格（cell.gx/gy）与显示矩阵必须指向同一个模型叶。
// 换血前它是"两边都在写、结论必须一致"的对拍钩子；P6a 起落笔不再写矩阵（只剩
// CommitRungMatrix 一处产），它退化成回归哨：矩阵被别的路径污染、提交漏格或写错
// 格都会失配。注释行满铺整行（锚格另有口径）不进此项。
// P6 回归（"点线闪退"的病根）：显示矩阵里不得有"which 在、leaf 空"（或反过来）
// 的残格 —— 布局收缩后不再被登记的旧格如果漏清，点击路径会拿它当真元件选中。
// 返回残格数（0 = 干净）；*cellsOut = 非空格总数（0 = 还没画过，探针判 SKIP）。
int DrawWidget::LdMatrixResidualCheck(int *cellsOut)
{
    int cells = 0, residual = 0;
    auto cir = _control ? _control->GetCircuit() : nullptr;
    if(cir != nullptr) {
        auto &dm = cir->GetDisplayMatrix();
        auto &mw = cir->GetDisplayMatrixWhich();
        for(int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; gx++) {
            for(int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; gy++) {
                if(dm[gx][gy] == nullptr && mw[gx][gy] == 0) continue;
                cells++;
                if(dm[gx][gy] == nullptr || mw[gx][gy] == 0) residual++;
            }
        }
    }
    if(cellsOut) *cellsOut = cells;
    return residual;
}

// P6c 回归：登记表条目总数（9 张表一起数）。整幅重建做几遍都必须落在同一个数上
// （清空 + 重建幂等）；分幅重绘更不许让它变长（那趟只重画裁剪区，登记项早齐了）。
int DrawWidget::LdRegEntryCount() const
{
    const LdRegSizes s = SaveRegSizes();
    return (int)(s.wireSpans + s.wireSpansV + s.feedLegs + s.pinArgBoxes
                 + s.argBoxes + s.valueChips + s.monitorValues + s.rungHeaders
                 + s.toolTips);
}

int DrawWidget::LdCellMatrixCheck(int *checkedCellsOut)
{
    int checked = 0, bad = 0;
    auto cir = _control ? _control->GetCircuit() : nullptr;
    if(cir == nullptr) {
        if(checkedCellsOut) *checkedCellsOut = 0;
        return 0;
    }
    auto &dm = cir->GetDisplayMatrix();
    auto &mw = cir->GetDisplayMatrixWhich();
    for(size_t r = 0; r < m_rungLayouts.size(); r++) {
        const LdRungLayout &L = m_rungLayouts[r];
        if(!L.valid || L.bailed) continue;
        for(size_t i = 0; i < L.cells.size(); i++) {
            const LdCell &cell = L.cells[i];
            if(cell.which == ELEM_COMMENT) continue;   // 满铺登记，锚格另有口径
            if(cell.gx < 0 || cell.gx >= DISPLAY_MATRIX_X_SIZE) continue;
            if(cell.gy < 0 || cell.gy >= DISPLAY_MATRIX_Y_SIZE) continue;
            ++checked;
            if(dm[cell.gx][cell.gy] != cell.leaf || mw[cell.gx][cell.gy] != cell.which) {
                ++bad;
                if(bad <= 5)
                    fprintf(stderr,
                        "ld_layout matrix mismatch: rung=%d which=0x%02x gx=%d gy=%d "
                        "matrix=%p cellLeaf=%p\n",
                        (int)r, cell.which, cell.gx, cell.gy,
                        (void *)dm[cell.gx][cell.gy], (void *)cell.leaf);
            }
        }
    }
    if(checkedCellsOut) *checkedCellsOut = checked;
    return bad;
}

//=============================================================================
// 并联通用树 · 版面规划器（P5 立，2026-10-09 通用树接管）
//
// CODESYS Visit(IBoxTreeParallel)（BoxTreePainter.cs:3250）把并联当作"支路列表 +
// 每条支路的去向"：逐支路递归 Visit、把每条支路的成品并进 FormationOR，块的进出口
// 行由首支路决定（:3434/:3508），复接竖线长度由末支路推出（:3361-3362）。本规划器
// 是同一口径的**唯一出处**：一趟递归同时给出
//   · 块占宽（列口径）与块占高（POS_HEIGHT 行 / 字符行双口径）；
//   · 逐成员的带位（喂养腿的车道行 = **字符行**，带 = [车道行, +内容高)，
//     下一条腿接带尾）与去向所需数据
//     （引脚行 pinRow、方块列 boxCol/boxCols）。
// 消费方（全部只调一次，各自不再写算式）：
//   ① CountWidthOfElement / CountHeightOfElement 的并联入口（块宽/块高）
//   ② MeasureElementCols 的并联分支（列宽表请求：支路起笔列 / 方块让开列）
//   ③ DrawElement 的并联落笔（带位与去向；旧的两条专用分支已收敛为一条）
//   ④ 布局走查的并联 cell（LdBounds 整个带进 cell，落笔期不再重算）
// 喂养车道行分配（原 DrawElement 落笔循环与 CountHeightOfElement 各一份、注释要求
// "两边算法必须一致"）是 LdAllocFeedLanes —— 只由本规划器调用。
//=============================================================================

// FedPinRow 的正体在下面（平行于 CountWidthOfElement 之前）；本块先声明：
static int FedPinRow(const QList<QPair<QString, QString>> &ins,
                     const ElemFeedPin *pins, int pinsN, int k);

// 喂养车道行分配（唯一出处，P5 提炼）：
//   输入：并联 p（支路 = contents[0..count-2]，末成员 = 喂养方块）、喂养引脚表
//         （pins/pinsN = 模型结构，与 ins 引脚行表）、方块行数（InsnBoxRows
//         结果，<1 视为 1）、车道基线 laneBase。
//   输出：每腿车道行 laneRow[LD_FEED_MAX_LEGS]（**字符行**；引脚行 <1 的腿
//         保留引脚行值、不占车道 —— 落笔按 <1 跳过收线）、引脚行
//         pinRow[LD_FEED_MAX_LEGS]（索引口径）、参与分配的腿数、带高 charH
//         （含方块行，字符行口径；count 超 LD_FEED_MAX_LEGS 的腿不占带）。
//   车道间距口径（CODESYS 形）：每条腿的带 = [车道行, 车道行 + 内容高)，
//   下一条腿从带尾起笔 —— 腿界不再"共享垫底行"，上腿的杆尾咬不进下腿的
//   名字行（被支路喂的引脚先让足垂直空间，见 BoxTreePainter :4764-4924）。
//   m_feedLaneBase 契约与旧代码相同：腿内容自成一个行空间（量内容高度前置 0、
//   量完恢复 laneBase）。
void DrawWidget::LdAllocFeedLanes(ElemSubcktParallel *p, const ElemFeedPin *pins, int pinsN,
                                  const QList<QPair<QString, QString>> &ins,
                                  int boxRows, int laneBase, int laneRow[LD_FEED_MAX_LEGS],
                                  int pinRow[LD_FEED_MAX_LEGS], int *laneCountOut,
                                  int *charHOut)
{
    int maxRow = 0;
    for(int k = 0; k < p->count - 1; k++) {
        const int r = FedPinRow(ins, pins, pinsN, k);
        if(r > maxRow) maxRow = r;
    }
    if(boxRows < 1) boxRows = 1;
    if(maxRow + 1 > boxRows) boxRows = maxRow + 1;

    int bandNextC = qMax(laneBase, 0);
    int charH = boxRows*POS_HEIGHT;
    int count = 0;
    for(int k = 0; k < LD_FEED_MAX_LEGS; k++) { laneRow[k] = -1; pinRow[k] = -1; }
    for(int k = 0; k < p->count - 1 && k < LD_FEED_MAX_LEGS; k++) {
        const int pr = FedPinRow(ins, pins, pinsN, k);
        pinRow[k] = pr;
        laneRow[k] = pr;    // 引脚行 <1（能量行喂的）保留引脚行值，收线循环按 <1 跳过
        count = k + 1;
        if(pr < 1) continue;
        // 车道行 = **字符行**（不再是引脚栅格索引）：下界取本引脚的名义行
        // （引脚索引 × 行距），再被"上一条腿的带尾"往下顶。带尾 = 车道行 +
        // 整块内容高（内容行 × POS_HEIGHT），下一条腿紧接带尾起笔 —— 腿距
        // 恰是整块内容（名字行 + 符号），与 CODESYS 同口径：被支路喂的引脚
        // 先让足垂直空间（BoxTreePainter.cs:4764-4924 的引脚推进，喂支路 =
        // 支路整块内容），上腿的杆尾再也不咬进下腿的名字行。
        const int lane = qMax(pr*INSN_PIN_PITCH, bandNextC);
        laneRow[k] = lane;
        m_feedLaneBase = 0;   // 腿内容自成一个行空间（带顶＝它的能量行）
        const int contentH = CountHeightOfElement(p->contents[k].which,
                                                  p->contents[k].d.any);
        m_feedLaneBase = laneBase;
        const int bandEnd = lane + contentH*POS_HEIGHT;
        if(bandEnd > charH) charH = bandEnd;
        bandNextC = bandEnd;
    }
    if(laneCountOut) *laneCountOut = count;
    if(charHOut) *charHOut = charH;
}

// 并联通用树的规划器：一趟递归同时产出宽（列口径）/高（POS_HEIGHT 行口径）/带高
// （字符行口径）与喂养车道结论、方块让开列。它是**唯一出处**：并联的四处消费点
// （CountWidth / CountHeight / MeasureElementCols / DrawElement）都只调它一次，
// 各自的旧内联算式与"双算对拍"随通用树接管一并退役（算式只剩这一份，对拍失去
// 第二算可比；推进/能量的对拍仍在 PaintCell 侧跑，见 LdReportAdvanceMismatch）。
// 副作用（契约）：与旧的并联量高路径相同 —— 串联循环推进 m_feedLaneBase（喂养
// 车道基线）。CountWidth 侧用完恢复进入值（宽度不改基线），CountHeight 侧不恢复。
LdBounds DrawWidget::LdBuildBounds(int which, void *elem, int soFar)
{
    LdBounds b;
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        int total = 0, maxH = 0, tallChar = 0;
        for(int i = 0; i < s->count; i++) {
            // 车道分配基线（与 CountHeightOfElement 的串联循环同源）
            m_feedLaneBase = qMax(0, tallChar);
            const LdBounds kb = LdBuildBounds(s->contents[i].which,
                                              s->contents[i].d.any, total + soFar);
            total += kb.wCols;
            if(kb.hRows > maxH) maxH = kb.hRows;
            if(kb.hRows*POS_HEIGHT > tallChar) tallChar = kb.hRows*POS_HEIGHT;
        }
        b.wCols = total;
        b.hRows = maxH;
        b.hChar = tallChar;
        return b;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(p, &feedBox, &feedWhich)) {
            // ---- 喂养：宽 = 方块右缘 - soFar；高 = 车道带（含方块行）----
            // 支路起笔列 = 本并联块自己的起列（顶层 = FEED_LEG_COL）。嵌套喂养
            // 必须跟着本块的起列走，否则内层腿/内层方块会叠到外层上（见
            // MeasureElementCols 同处注释）。
            const int legCol = qMax(soFar, FEED_LEG_COL);
            int maxBranchW = 0;
            b.branchN = qMin(p->count - 1, LD_FEED_MAX_LEGS);
            for(int i = 0; i < p->count - 1; i++) {
                const int w = CountWidthOfElement(p->contents[i].which,
                                                  p->contents[i].d.any, legCol);
                if(i < LD_FEED_MAX_LEGS) b.branchW[i] = w;
                if(w > maxBranchW) maxBranchW = w;
            }
            if(maxBranchW < 1) maxBranchW = 1;
            b.maxBranchW = maxBranchW;
            const int boxCol = qMax(soFar, legCol + maxBranchW);
            b.boxCol = boxCol;
            b.boxCols = InsnBoxCols(feedWhich, feedBox);
            b.wCols = boxCol + b.boxCols - soFar;

            ElemFeedPin fed[LD_FEED_MAX_LEGS];
            const int fedN = LdFeedPinsOf(p, fed, LD_FEED_MAX_LEGS);
            QList<QPair<QString, QString>> ins, outs;
            QString type, instance;
            InsnBoxSpec(feedWhich, feedBox, &type, &instance, ins, outs);
            const int boxRows = InsnBoxRows(feedWhich, feedBox);
            const int laneBaseSaved = m_feedLaneBase;
            LdAllocFeedLanes(p, fed, fedN, ins, boxRows, laneBaseSaved,
                             b.laneRow, b.pinRow, &b.laneCount, &b.hChar);
            b.hRows = (b.hChar + POS_HEIGHT - 1) / POS_HEIGHT;
            return b;
        }
        // ---- 普通并联：宽 = max(支路)；高 = sum(支路)（一趟递归同时得，
        //      副作用序列与 CountHeightOfElement 的并联分支一致）----
        int max = 0, total = 0;
        for(int i = 0; i < p->count; i++) {
            const LdBounds kb = LdBuildBounds(p->contents[i].which,
                                              p->contents[i].d.any, soFar);
            if(kb.wCols > max) max = kb.wCols;
            total += kb.hRows;
        }
        b.wCols = max;
        b.hRows = total;
        b.hChar = total*POS_HEIGHT;
        return b;
    }
    // 叶子（含指令盒）
    b.wCols = CountWidthOfElement(which, elem, soFar);
    const int rows = InsnBoxRows(which, static_cast<ElemLeaf *>(elem));
    b.hRows = (rows > 0) ? rows : 1;
    b.hChar = b.hRows*POS_HEIGHT;
    return b;
}


// 逻辑列 → 内容像素格矩形（行高固定 POS_HEIGHT 个字符行）
QRect DrawWidget::CellRectPx(int gx, int gy) const
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    const int left = cir ? cir->CellLeftPx(gx, gy)
                         : X_PADDING + gx*POS_WIDTH*FONT_WIDTH;
    const int w = cir ? cir->CellWidthPx(gx, gy) : POS_WIDTH*FONT_WIDTH;
    return QRect(left, Y_PADDING + gy*POS_HEIGHT*FONT_HEIGHT,
                 w, POS_HEIGHT*FONT_HEIGHT);
}

void DrawWidget::ResetWireDrag()
{
    m_wireDragging = false;
    m_wireValid = false;
    m_wireCurBad = false;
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
    // G1: the wire drag is the only gesture that leaves the cross cursor --
    // every path back to "no gesture" funnels through here
    m_gestureCursor = 0;
    ApplyGestureCursor();
}

// 拉线落点吸附半径（像素）：光标离源梯级的控制点这么近就吸过去。吸附只在
// 源梯级里找，所以拉线的控制点交互天然"网格之间互不影响"（不跨梯级）。
static const qreal kWireSnapDist = FONT_HEIGHT * 0.6;

// 光标离能量线超过这么多像素才算"指到本体的上/下半区"（而不是指在那条线上）：
// 留作无符号本体（功能块/占位符）外的通用窄带阈值；有符号本体的 △▽ 命中区
// 现在直接贴合画出来的菱形（见 ProbeSpot），不再走这个距离阈值。
constexpr qreal kParallelSpotZoneWide = 14.0;
// 触点竖杆的宽/高（像素）：22 高 = 中央那枚 △▽ 菱形合看的半高 11 ×2。
// ProbeSpot 的"指着本体"判定与 DrawInsertMarkers 的菱形绘制共用这一份几何，
// 不允许两处各写一个数 —— 画在哪就必须命中在哪。
constexpr qreal CONTACT_BAR_W = 3.0, CONTACT_BAR_H = 22.0;

//-----------------------------------------------------------------------------
// 点指令盒：左/右半按**画出来的框**判定，不按登记格。
// 框左缘为了给框外实参方块（RS 的 X2 之类）让位会右移几字符，登记格仍从方块起点
// 起算 —— 按格中心切，框的一大半都落在"其后"那一侧：点框左沿，插入却落到框后面
//（用户："我选这里，插入为什么在后面"）。触点/线圈的符号正好在格中央，按格判就
// 够，所以只对方块走这条。
// 返回 SELECTED_NONE = 不适用（非方块 / 框矩形取不到，调用方保持原状态）。
//-----------------------------------------------------------------------------
int DrawWidget::BoxClickSide(ElemLeaf *leaf, int which, qreal x)
{
    if(leaf == nullptr || InsnBoxRows(which, leaf) <= 0) return SELECTED_NONE;
    const QRectF f = LeafPixelRect(leaf);
    if(f.isNull() || f.width() <= 0) return SELECTED_NONE;
    return (x < f.center().x()) ? SELECTED_LEFT : SELECTED_RIGHT;
}

// 点击落点归一：选中项是指令盒时，用框中线重算插入侧（只改左右，并联方位那条路
// 由 ProbeInsertSpot + ParallelZoneRect 负责）。锚格用点击所在格即可：SelectElement
// 之后 WhatCanWeDo…/AddLeafWorker 只按 Selected + selectedState 判。
//-----------------------------------------------------------------------------
void DrawWidget::NormalizeBoxClickSide(const QPoint &at)
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    if(cir == nullptr) return;
    int gx = -1, gy = -1;
    PosToGrid(at, &gx, &gy);
    if(gx < 0 || gy < 0) return;
    // 落点可能落在矩阵外：GxAtPx 对表尾做线性外推（可 >= 32），PosToGrid 的 gy
    // 也没有上限。直接拿去查显示矩阵就是越界读 —— 点宽梯级右侧、或缩小视图后
    // 在 32 列右方按左键都会走到这里。
    if(gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE) return;
    ElemLeaf *sel = cir->GetSelected();
    if(sel == nullptr) return;
    const int side = BoxClickSide(sel, cir->GetDisplayMatrixWhich()[gx][gy], at.x());
    if(side == SELECTED_LEFT || side == SELECTED_RIGHT)
        cir->SelectElement(gx, gy, side);
}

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
    // 喂养支路的叶"画在引脚行、登记在 rung 行"（见 FeedLeg 说明），按登记格反查的
    // 那套探测在**腿尾**（最后一个叶到方块之间那段空当）什么都命中不了，只能退到
    // 方块本身上给 LEFT —— 而"插到方块前面"落地时无处可放（用户："我在这里插入一个
    // RS 却不行，但是 CodeSys 是可以的"）。CODESYS 里那一下就是**插到这条引脚支路
    // 上**：按画出来的腿（m_feedLegs）改锚到这条腿的叶，方位照光标在它左/右；
    // 落地走的是同一条通路（◇▢ 落地＝SelectElement(m_spotAnchorGx…, m_spotState)
    // 再 ProcessMenu），预览与落地天然一致。
    if(state == SELECTED_NONE ||
       (state == SELECTED_LEFT && target != nullptr &&
        InsnBoxRows(cir->GetDisplayMatrixWhich()[agx][agy], target) > 0))
    {
        // 与点选那条路同一个 helper（FeedLegAt）：命中格已含"腿尾→框缘"那段收线，
        // 方位按**符号本体**中心判左右（与 CursorFollowSample 同式）—— 预览与落地、
        // 点选与拖放于是同一套几何，不再各算一份。
        ElemLeaf *legLeaf = nullptr;
        int legGx = -1, legGy = -1;
        QRectF legGlyph;
        if(FeedLegAt(contentPos, &legLeaf, &legGx, &legGy, nullptr, &legGlyph) &&
           legLeaf != nullptr && legLeaf != m_moveLeaf &&
           legGx >= 0 && legGy >= 0)
        {
            target = legLeaf;
            state = (contentPos.x() < legGlyph.center().x()) ? SELECTED_LEFT
                                                             : SELECTED_RIGHT;
            agx = legGx;
            agy = legGy;
            // 改锚后按选中锚点重验一次（落地就是照 m_spotAnchorGx/Gy 选中的）
            if(cir->ConnectableLeafAt(agx, agy) != target) return;
        }
    }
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
        // 方块按框中线纠正左右侧（按格判会把框的大半划到"其后"，见 BoxClickSide）
        const int side = BoxClickSide(target, cir->GetDisplayMatrixWhich()[agx][agy],
                                      contentPos.x());
        if(side == SELECTED_LEFT || side == SELECTED_RIGHT)
            m_spotState = side;
        const QRectF symR = SymbolRectOf(target);
        const QRectF bodyR = symR.isNull() ? ParallelZoneRect(target) : symR;
        const QRectF cellR = LeafPixelRect(target);
        if(!bodyR.isNull() && !cellR.isNull() &&
           contentPos.x() >= bodyR.left() && contentPos.x() <= bodyR.right())
        {
            // 能量线＝目标首行那条线（与 DrawInsertMarkers 同式）
            const qreal lineY = cellR.top() + (POS_HEIGHT/2)*FONT_HEIGHT
                                - FONT_HEIGHT/4;
            const qreal dy = contentPos.y() - lineY;
            if(symR.isNull()) {
                // 无符号本体（功能块/占位符）：带子退回格子中心窄带，要求
                // **明显**偏上/偏下（14px）才认并联 —— 格子中心离能量线只有
                // 12px，阈值给小了会把"落在格子中央"的串联插入判成并联
                //（--shot 的拖放探针就是照格子中心落的）。
                if(dy <= -kParallelSpotZoneWide) m_spotState = SELECTED_ABOVE;
                else if(dy >= kParallelSpotZoneWide) m_spotState = SELECTED_BELOW;
            } else {
                // 有符号本体（触点竖杆/线圈弧）：△▽ 的命中区就是画出来的那枚
                // 中央菱形本身（DrawInsertMarkers：两条三角共底边，半高/半宽＝
                // 竖杆半高）—— "画在哪命中在哪"，与 CODESYS 的 U/D 方块同一口
                // 径。菱形之外的本体中央留给 G5 的 Inside（替换）判定；这里不
                // 再用一个"离能量线 6px 就翻面"的窄带去抢，否则"格子中心"
                //（能量线下方 12px）会被误判成 ▽，同排并联一被拒就把落在元件
                // 身上的元件拖动打成"禁落"（--shot 的 g1/g5 探针现场）。
                const qreal dHalf = CONTACT_BAR_H/2.0;
                if(qAbs(contentPos.x() - bodyR.center().x()) <= dHalf &&
                   qAbs(dy) <= dHalf) {
                    if(dy < 0) m_spotState = SELECTED_ABOVE;
                    else m_spotState = SELECTED_BELOW;
                }
            }
        }
    }
    // G5 (CODESYS Pos.Inside, NWLContactCell.cs:441-468): dropped dead-centre
    // on a same-family element = whole-element replacement. "Dead centre" =
    // on the symbol, inside the centred square (side H, inflate -1) and in
    // the band where neither △ (above) nor ▽ (below) claims the cursor --
    // the L->R->U->D->Inside priority leaves Inside for exactly this spot.
    // Our cell is 136px wide (CODESYS's is about square), so the square only
    // takes the middle third: ◇▢ keep the sides, △▽ the vertical zones.
    // Element drags AND operand drags (CODESYS NWLEditor.cs:3555-3565):
    // - Element drags: same replace family (contacts over contacts) replaces the element.
    // - Operand drags (!m_ghostOperand.isEmpty()): dropping onto a contact/coil Inside
    //   replaces only its operand name while keeping negated/edge/set-reset flags.
    {
        const int tgtWhich = (target != nullptr && agx >= 0 && agy >= 0)
            ? cir->GetDisplayMatrixWhich()[agx][agy] : 0;
        const bool elemReplace = (m_moveLeaf != nullptr && m_moveWhich > 0 &&
                                  SameReplaceFamily(m_moveWhich, tgtWhich));
        const bool toolboxReplace = (m_moveLeaf == nullptr && m_ghostMnu >= 0 &&
                                     m_ghostWhich > 0 &&
                                     SameReplaceFamily(m_ghostWhich, tgtWhich));
        const bool operReplace = (m_moveLeaf == nullptr && !m_ghostOperand.isEmpty() &&
                                  (tgtWhich == ELEM_CONTACTS || tgtWhich == ELEM_COIL));
        if((m_spotState == SELECTED_LEFT || m_spotState == SELECTED_RIGHT) &&
           target != nullptr && (elemReplace || toolboxReplace || operReplace))
        {
            const QRectF symR = SymbolRectOf(target);
            const QRectF bodyR = symR.isNull() ? ParallelZoneRect(target) : symR;
            const QRectF cellR = LeafPixelRect(target);
            if(!bodyR.isNull() && !cellR.isNull() &&
               contentPos.x() >= bodyR.left() && contentPos.x() <= bodyR.right()) {
                const qreal lineY = cellR.top() + (POS_HEIGHT/2)*FONT_HEIGHT
                                    - FONT_HEIGHT/4;
                const qreal half = POS_HEIGHT*FONT_HEIGHT/2.0 - 1.0;   // inflate -1
                if(qAbs(contentPos.x() - cellR.center().x()) <= half &&
                   qAbs(contentPos.y() - lineY) <= half)
                    m_spotState = SELECTED_INSIDE;
            }
        }
    }
    // 闸门给的是"将要插进去的类型"：元件本体拖动＝源元件的类型（m_moveWhich），
    // 工具箱/变量表拖放＝幽灵叶的类型（m_ghostWhich）
    const int which = m_moveLeaf != nullptr ? m_moveWhich : m_ghostWhich;
    if(m_moveLeaf != nullptr && (m_spotState == SELECTED_ABOVE ||
                                 m_spotState == SELECTED_BELOW)) {
        // 元件拖动落到上/下并联腿：落地走 DragMoveToParallel，约束比闸门更具体
        // （WireConnectProbe：搬完源梯级不能空），按它判才与落地一致。元件本体
        // 拖动是允许跨梯级的（把一个元件从别的网络拖到目标上/下方当并联支路），
        // 故 allowCrossRung=TRUEQ；Ctrl 复制不动源，keepSrc 跟着 copy 走。
        // parallelSpot=TRUEQ: same-row is allowed too -- detaching src from the chain into dst's parallel
        // leg re-flows it to another row anyway; same-row is no longer a veto. Same rule at landing (DragMoveToParallel).
        m_spotValid = cir->WireConnectProbe(m_moveLeaf, target, TRUEQ,
            copy ? TRUEQ : FALSEQ, FALSEQ, TRUEQ) == Circuit::WIRE_OK;
    } else if(target != nullptr && m_spotState == SELECTED_INSIDE) {
        // Replacement needs the family match only -- that gate already ran
        // during the INSIDE upgrade above, so a live INSIDE state is a valid
        // landing (the CanInsertAtSpot END/OTHER gate does not apply: the
        // slot's wiring is inherited, not rebuilt -- see SELECTED_INSIDE).
        m_spotValid = true;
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
    // 喂养腿的叶：登记格只是**把手**（撞上主线元件时落在行尾空白里，见 FeedLeg），
    // 画出来的位置在引脚行上 —— 插入标记/落格预览按画出来的符号走，与命中
    //（FeedLegAt）同源。
    if(const FeedLeg *fl = FeedLegOf(leaf)) return fl->glyph;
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
    const qreal cellH = POS_HEIGHT*FONT_HEIGHT;
    // 可变列宽：格左/右缘按梯级的列表换算（顶层方块收窄后后继元件物理左移）
    const qreal leftPx = cir->CellLeftPx(minGx, minGy);
    const qreal spanPx = cir->CellLeftPx(maxGx + 1, minGy) - leftPx;
    QRectF r(leftPx, Y_PADDING + minGy*cellH, spanPx, (maxGy - minGy + 1)*cellH);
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
    // 顶层方块已按内容收窄（物理宽 < 登记宽）时登记格本身就是画出来的框宽，
    // 不再收：下面的算式不含框左缘让位，收出来会比真实框缘更靠左。
    const int regCols = self->InsnBoxCols(which, leaf);
    const bool compacted = regCols > 0 &&
        spanPx < regCols*POS_WIDTH*FONT_WIDTH - 0.5;
    if(which != 0 && regCols > 0 && !compacted) {
        QString type, instance;
        QList<QPair<QString, QString>> ins, outs;
        if(self->InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) {
            qreal rightC = cir->ColPhysChar(minGx, minGy) + 1.0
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
    // 预览格恒为标准一格宽（新元件落进的那一格），左缘按可变列宽表换算
    const QRect anchorCell = CellRectPx(m_spotAnchorGx, m_spotAnchorGy);
    const qreal cellW = POS_WIDTH*FONT_WIDTH, cellH = POS_HEIGHT*FONT_HEIGHT;
    qreal x = anchorCell.left();
    qreal y = Y_PADDING + m_spotAnchorGy*cellH;
    const QRectF r = LeafPixelRect(m_spotTarget);
    if(!r.isNull()) {
        // 喂养腿的叶画在引脚行上、登记格可能只是行尾的把手（见 FeedLeg）：整格
        // 预览/幽灵按**画出来的**位置摆，否则会偏到上面那条 rung 行去
        const bool leg = (FeedLegOf(m_spotTarget) != nullptr);
        if(leg) y = r.center().y() - cellH/2;
        switch(m_spotState) {
        case SELECTED_RIGHT: x = r.right(); break;
        case SELECTED_ABOVE: y = r.top() - cellH; break;
        case SELECTED_BELOW: y = r.bottom(); break;
        case SELECTED_LEFT: if(leg) x = r.left() - cellW; break;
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
    int movedX = 0, movedY = 0;
    if(dx != 0 && sa->horizontalScrollBar() != nullptr) {
        QScrollBar *hb = sa->horizontalScrollBar();
        const int before = hb->value();
        hb->setValue(before + dx);
        movedX = hb->value() - before;
    }
    if(dy != 0 && sa->verticalScrollBar() != nullptr) {
        QScrollBar *vb = sa->verticalScrollBar();
        const int before = vb->value();
        vb->setValue(before + dy);
        movedY = vb->value() - before;
    }
    // 滚动条移动后静止指针在局部坐标系里相对偏移，同步修正使边缘自动滚动持续推进
    if(movedX != 0 || movedY != 0)
        m_autoScrollPos += QPoint(movedX, movedY);
}

void DrawWidget::mousePressEvent(QMouseEvent* event)
{
    m_gestureEaten = false;
    m_outDragPress = false;
    m_outDragText.clear();
    // ---- 中键：平移画布（CODESYS 中键拖动滚动）----
    if(event->button() == Qt::MiddleButton) {
        m_panning = true;
        // 存全局坐标：画布随滚动条反向移动时局部 event->pos() 会回跳造成振荡
        m_panLast = event->globalPosition().toPoint();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    // 在线/仿真态或离线按住 Alt：允许把文字单元/元件操作数拖出画布（如拖到监视表）
    if(event->button() == Qt::LeftButton &&
       (_control->IsSimulate() || _control->IsMonitor() ||
        (event->modifiers() & Qt::AltModifier))) {
        const QPoint p0 = ToContent(event->pos());
        const QString op = DragOutOperandAt(p0);
        if(!op.isEmpty()) {
            m_outDragPress = true;
            m_outDragPressPos = p0;
            m_outDragText = op;
            if(_control->IsSimulate() || _control->IsMonitor() ||
               (event->modifiers() & Qt::AltModifier)) {
                event->accept();
                return;
            }
        }
    }
    if(event->button() == Qt::LeftButton && !_control->IsSimulate() &&
       !_control->IsMonitor()) {
        const QPoint p0 = ToContent(event->pos());
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg press p0=(%d,%d)\n",
                         p0.x(), p0.y());
        m_textCellPress = false;   // 新手势：上一轮的"按在文字单元上"标记作废
        // ---- F2/F3: extensible-input UI (add "+" / fold / row select) ----
        // Hit regions stack: the row rects span the whole box width, so the
        // fold toggle and the "+" (both drawn ON a row's right margin) sit
        // INSIDE one of them. Walk the table backwards -- the buttons are
        // registered after the rows, so they win; otherwise the "+" would be
        // a dead spot exactly where it is drawn.
        for(size_t hi = m_extraUi.size(); hi-- > 0; ) {
            const ExtraUiHit &h = m_extraUi[hi];
            if(!h.r.contains(QPointF(p0))) continue;
            if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
                std::fprintf(stderr,
                    "click_dbg press consumed extraUi kind=%d box=%p idx=%d\n",
                    h.kind, (void*)h.box, h.idx);
            if(h.kind == 1) {
                // F2 drag-to-insert (CODESYS NWLBoxConnectorCell Up triangle):
                // hold the "+" and drag it onto a pin row to insert the new
                // empty input BEFORE that pin; a plain click still appends at
                // the tail -- the release below decides which. Nothing touches
                // the model here: a drag that lands nowhere must not leave an
                // input behind (and must not push an undo step either).
                m_extraSelBox = nullptr; m_extraSelIdx = -1;
                m_inputDragPress = true;
                m_inputDrag = false;
                m_inputDragPressPos = p0;
                m_inputDragBox = h.box;
                m_inputDragToIdx = -1;
                m_inputDragValid = false;
                m_inputDragMarkN = 0;
                m_inputDragMarkHit = -1;
                m_wirePressPos = QPoint(-1, -1);   // the "+" is not a wire
                event->accept();
                return;
            }
            if(h.kind == 2) {
                m_extraSelBox = nullptr; m_extraSelIdx = -1;
                _control->ToggleBoxExtraFoldAt(h.box);
                repaint();
                event->accept();
                return;
            }
            m_extraSelBox = h.box; m_extraSelIdx = h.idx;
            // 记下登记时的结构世代：paintEvent 按它判"模型是否已整棵重建"
            m_extraSelStructGen = _control->GetCircuit()->StructGen();
            repaint();
            event->accept();
            return;
        }
        m_extraSelBox = nullptr; m_extraSelIdx = -1;
        // ---- G7: second stage -- a click on a wire of the armed rung lands
        // the branch (CODESYS InsertParallelBranch) with a "???" empty leg
        // (AddContactBranchAt's unnamed contact shows as ??? and double-click
        // names it, same as a fresh contact) ----
        if(m_branchArm) {
            if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
                std::fprintf(stderr,
                    "click_dbg press branchArm hit r=%d armRung=%d\n",
                    RungAtPoint(p0), m_branchRung);
            const int r = RungAtPoint(p0);
            if(r == m_branchRung) {
                int sgx = -1, sgy = -1, dgx = -1, dgy = -1;
                PosToGrid(m_branchAnchor.toPoint(), &sgx, &sgy);
                PosToGrid(p0, &dgx, &dgy);
                m_branchArm = false;
                m_gestureEaten = true;   // 吞掉紧随其后的 mouseRelease，避免冲掉选中态
                ClearWireSelection();
                if(sgx >= 0 && dgx >= 0)
                    _control->WireConnect(sgx, sgy, dgx, dgy, true, false);
                repaint();
                event->accept();
                return;
            }
            // 点在其他梯级或空白处：解除武装并刷新覆盖层
            m_branchArm = false;
            QWidget::repaint();
        }
        // ---- CODESYS NWLTextCell：画布文字单元的点选 / 就地编辑 ----
        // NWLTextCell.OnClick：点一下 = 选中（Selected → 粉底），**已选中的再点
        // 一下 = BeginEdit**。排在扩展实参 UI 与武装支路之后：那两处是更具体的
        // 命中（扩展行的矩形含整框宽）。点空白 = 撤掉选中。
        if(const TextCellHit *cell = TextCellAt(QPointF(p0))) {
            if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
                std::fprintf(stderr,
                    "click_dbg press consumed textCell kind=%d idx=%d "
                    "box=%p r=(%.0f,%.0f %.0fx%.0f)\n",
                    cell->kind, cell->idx, (void*)cell->box,
                    cell->r.x(), cell->r.y(), cell->r.width(),
                    cell->r.height());
            m_textCellPress = true;   // 松手自收：这一枪不再落到选元件/选线上
            if(TextCellSame(*cell)) {
                BeginTextCellEdit(*cell);
            } else {
                // 换格点选：正在编的那格先提交（与 BeginEdit 开头的 EndEdit 同口径）
                if(textCellEditing()) CommitTextCellEdit();
                SelectTextCell(*cell);
                // 文本单元拖出（CODESYS NWLEditor.cs:4743-4759）：非类型名且非空时，
                // 按住拖过阈值即向画布外发起 QDrag（如拖到监视表/其它编辑器）
                if(cell->kind != 0 && !cell->text.trimmed().isEmpty()) {
                    m_outDragPress = true;
                    m_outDragPressPos = p0;
                    m_outDragText = cell->text.trimmed();
                }
            }
            QWidget::repaint();   // 只刷新选中底（覆盖层）：内容没变，
                                  // 走 DrawWidget::repaint() 会 MarkContentDirty
                                  // 把刚设上的选中态当场清掉
            event->accept();
            return;
        }
        if(m_textSelBox != nullptr && !textCellEditing()) {
            ClearTextCellSel();
            QWidget::repaint();
        }
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg press -> gesture block\n");
    }
    if(event->button() == Qt::LeftButton && !_control->IsSimulate() && !_control->IsMonitor()) {
        const QPoint p = ToContent(event->pos());   // 缩放换算：事件是视口像素
        // 每次按下都是一轮新手势：上一轮的候选/进行中状态全部收工
        m_feedPinPress = false;
        m_inputDragPress = m_inputDrag = false;
        m_inputDragBox = nullptr;
        m_inputDragToIdx = -1;
        m_inputDragValid = false;
        m_inputDragMarkN = 0;
        m_inputDragMarkHit = -1;
        m_rungPressRung = -1;
        m_rungPressPos = QPoint(-1, -1);
        ResetWireDrag();
        ApplyGestureCursor();
        m_wireCurPx = p;
        // 表头那一格不属于任何网络体：按在它上面不该起拉线
        m_wirePressPos = (RungHeaderAt(p, nullptr) >= 0) ? QPoint(-1, -1) : p;
        // G3: rung-drag candidates -- the header band (no network body) or the
        // left margin strip beside a rung body (CODESYS grabs the network by
        // its header). Recorded here; armed past the drag threshold in move.
        if(m_wirePressPos.x() < 0) {
            const int hr = RungHeaderAt(p, nullptr);
            if(hr >= 0 && !_control->IsMonitor()) {
                m_rungPressRung = hr;
                m_rungPressPos = p;
            }
        } else if(p.x() >= 0 && p.x() < X_PADDING && !_control->IsMonitor()) {
            const int mr = RungAtPoint(p);
            if(mr >= 0) {
                m_rungPressRung = mr;
                m_rungPressPos = p;
                m_wirePressPos = QPoint(-1, -1);   // that strip is not a wire
            }
        }
        // G6: pressing the pin piece (the sliver where a fed leg's wire meets
        // the box frame) starts the re-pin drag -- not a wire drag, not an
        // element drag (glyph presses keep the element gesture below).
        if(m_wirePressPos.x() >= X_PADDING && !_control->IsMonitor() &&
           GrabFeedPinPiece(QPointF(m_wirePressPos)))
            m_wirePressPos = QPoint(-1, -1);
        // 按住元件本体：控制点立刻出现（CODESYS 参考图"按住元件才会出现控制点"，
        // 不必等拖动阈值）。按在导线上（含穿过元件格的线！）也不置位——线/元件
        // 互斥；手势定型或松手时清除（mouseMoveEvent / mouseReleaseEvent）
        m_pressOnElem = false;
        if(m_wirePressPos.x() >= X_PADDING && !_control->IsMonitor()) {
            int gx = -1, gy = -1;
            PosToGrid(m_wirePressPos, &gx, &gy);
            Circuit *cir = _control->GetCircuit();
            if(cir != nullptr && gx >= 0 && gy >= 0 &&
               !WirePressHitAt(gx, gy, QPointF(m_wirePressPos))) {
                // 喂养支路的叶画在引脚行上（登记行在它上方）：按它**画出来的**
                // 符号本体也算按住元件，与按登记格的路径同一口径（见 m_feedLegs）
                BOOL onLegGlyph = FALSEQ;
                ElemLeaf *legLeaf = nullptr;
                const bool onLeg = FeedLegAt(QPointF(m_wirePressPos), &legLeaf,
                                             nullptr, nullptr, &onLegGlyph) &&
                                   onLegGlyph;
                if(cir->ConnectableLeafAt(gx, gy) != nullptr || onLeg) {
                    m_pressOnElem = true;
                    UpdateHoverState(m_wirePressPos, true);   // 梯级/命中状态随之刷新
                }
            }
        }
    }
}

void DrawWidget::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint evPos = ToContent(event->pos());   // 缩放换算：事件是视口像素
    // ---- 中键平移进行中：滚动条反向跟随（内容随手走）----
    if(m_panning && (event->buttons() & Qt::MiddleButton)) {
        QScrollArea* sa = _control->GetScrollArea();
        if(sa != nullptr) {
            const QPoint gpos = event->globalPosition().toPoint();
            const QPoint d = gpos - m_panLast;
            m_panLast = gpos;
            if(sa->horizontalScrollBar() != nullptr)
                sa->horizontalScrollBar()->setValue(
                    sa->horizontalScrollBar()->value() - d.x());
            if(sa->verticalScrollBar() != nullptr)
                sa->verticalScrollBar()->setValue(
                    sa->verticalScrollBar()->value() - d.y());
        }
        event->accept();
        return;
    }
    if(!(event->buttons() & Qt::LeftButton)) {
        // 无按键移动＝悬浮：光标处的连接点菱形随之刷新（最近一枚变绿）；
        // 命中被省略号截断的文本就弹出完整内容
        UpdateHoverState(evPos, true);
        // CODESYS NWLTextCell.OnPaintCellLayer：鼠标下的文字单元铺一层
        // LightGray 底（可编性的唯一提示；面板里的 "..." 要选中后才出现）
        // UpdateTextCellHover 内部会做 ToContent，这里传视口坐标避免缩放下双重除法
        UpdateTextCellHover(event->pos());
        QString tip;
        if(TipAt(evPos, &tip))
            QToolTip::showText(event->globalPosition().toPoint(), tip, this);
        else
            QToolTip::hideText();
        // 放大镜开着：镜头跟随光标（纯覆盖层，内容没变）
        if(m_magnifier)
            QWidget::repaint();
        return;
    }
    // 画布向外部拖出（离线文字单元 / Alt+元件，以及在线监视/仿真态均可用）
    if(m_outDragPress && !m_outDragText.isEmpty() &&
       (evPos - m_outDragPressPos).manhattanLength() >= 12) {
        const QString text = m_outDragText;
        m_outDragPress = false;
        m_outDragText.clear();
        m_textCellPress = false;
        m_pressOnElem = false;
        EnsureAutoScroll(false);

        auto *mime = new QMimeData;
        mime->setData(QLatin1String(kLdOperandMime), text.toUtf8());
        mime->setText(text);
        auto *drag = new QDrag(this);
        drag->setMimeData(mime);
        const QFontMetrics fm(font());
        QPixmap pm(fm.horizontalAdvance(text) + 14, fm.height() + 8);
        pm.fill(Qt::transparent);
        {
            QPainter p(&pm);
            p.setRenderHint(QPainter::Antialiasing, true);
            p.setPen(palette().color(QPalette::WindowText));
            p.setBrush(palette().color(QPalette::Base));
            p.drawRoundedRect(pm.rect().adjusted(0, 0, -1, -1), 4, 4);
            p.drawText(pm.rect(), Qt::AlignCenter, text);
        }
        drag->setPixmap(pm);
        drag->setHotSpot(QPoint(pm.width() / 2, pm.height() / 2));
        drag->exec(Qt::CopyAction);
        return;
    }
    if(_control->IsSimulate() || _control->IsMonitor()) return;

    // 按住拖动（框选/拉线/移动元件手势）：记录指针位置供边缘自动滚动
    m_autoScrollPos = event->pos();
    EnsureAutoScroll(true);

    if(m_rubberActive) {
        m_rubberCur = evPos;
        // G1: rubber band = no gesture cursor (CODESYS keeps the arrow while
        // marquee-selecting)
        m_gestureCursor = 0;
        ApplyGestureCursor();
        // 框选矩形属于"易变覆盖层"：内容没变，直接重绘窗口即可
        QWidget::repaint();
        return;
    }

    // ---- F2 drag-to-insert: the "+" button, armed past the usual threshold
    // (CODESYS: pressing and moving off a connector starts a drag) ----
    if(m_inputDragPress && !m_inputDrag) {
        if((evPos - m_inputDragPressPos).manhattanLength() < 12) return;
        m_inputDrag = true;
        m_pressOnElem = false;
        SnapshotInputDragMarks();
    }
    if(m_inputDrag) {
        m_wireCurPx = evPos;
        UpdateInputDrag(evPos);
        m_gestureCursor = 2;   // G1: dragging an object = SizeAll
        ApplyGestureCursor();
        UpdateGestureTip(event->globalPosition().toPoint());
        // 候选三角/拖影属易变覆盖层：内容没变，直接重绘窗口即可
        QWidget::repaint();
        return;
    }

    // ---- G6: pin-piece drag (armed past the usual threshold) ----
    if(m_feedPinPress && !m_feedPinDrag) {
        if((evPos - m_feedPinPressPos).manhattanLength() < 12) return;
        m_feedPinDrag = true;
        m_pressOnElem = false;
    }
    if(m_feedPinDrag) {
        m_wireCurPx = evPos;
        UpdateFeedPinDrag(evPos);
        m_gestureCursor = 2;   // G1: dragging an object = SizeAll
        ApplyGestureCursor();
        UpdateGestureTip(event->globalPosition().toPoint());
        // 候选引脚/拖影属易变覆盖层：内容没变，直接重绘窗口即可
        QWidget::repaint();
        return;
    }
    // ---- G3: rung drag (armed past the threshold; Shift keeps the old
    // rubber-band path that a header press used to fall back to) ----
    if(m_rungPressRung >= 0 && !m_rungDrag &&
       !(event->modifiers() & Qt::ShiftModifier) &&
       (evPos - m_rungPressPos).manhattanLength() >= 12) {
        m_rungDrag = true;
        m_pressOnElem = false;
        m_netDropActive = true;   // reuse the boundary-arrows preview
        m_netBeforeRung = NetBoundaryForPoint(evPos);
    }
    if(m_rungDrag) {
        m_wireCurPx = evPos;
        m_netBeforeRung = NetBoundaryForPoint(evPos);
        m_gestureCursor = 2;   // G1: dragging an object = SizeAll
        ApplyGestureCursor();
        UpdateGestureTip(event->globalPosition().toPoint());
        QWidget::repaint();
        return;
    }

    if(!m_wireDragging && !m_moveDrag) {
        const QPoint pressAnchor = (m_wirePressPos.x() >= 0) ? m_wirePressPos : m_rungPressPos;
        if(pressAnchor.x() < 0 || pressAnchor.y() < 0) return;
        if((evPos - pressAnchor).manhattanLength() < 12) return;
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
            if(press == nullptr) {
                // 喂养支路的叶画在引脚行上（登记行在它上方）：按住它**画出来的**
                // 符号本体＝按住元件，锚格改用它的登记格 —— 支路里的元件不许搬家
                // （下面的 AnchorInFeedParallel 就地指路），腿内串联的叶才走拖动，
                // 那时源格必须是登记格，不能是像素反查出来的邻行。
                BOOL onLegGlyph = FALSEQ;
                ElemLeaf *legLeaf = nullptr;
                int legGx = -1, legGy = -1;
                if(FeedLegAt(QPointF(m_wirePressPos), &legLeaf, &legGx, &legGy,
                             &onLegGlyph) && onLegGlyph) {
                    press = legLeaf;
                    if(legGx >= 0 && legGy >= 0) { sgx = legGx; sgy = legGy; }
                }
            }
            if(press != nullptr && !pressOnWire) {
                // 喂养并联的成员也允许搬家（CODESYS 同款：支路触点按住就能拖走，
                // 用户："CodeSys 是可以拖动的"）。落地走的是"删除 + 插入"，而删除
                // 那一步会把该引脚的 $wf 还原成实参、把只剩一条腿的并联塌回串联
                //（见 DeleteOneSelected → UnfeedPinForRemovedLeg），所以拖走不会
                // 留下悬空的喂养位。拖回原处＝不动（DragMoveSelectedElementAt 的
                // "拖回自身"）；拖到喂养并联的成员身上＝预览 ⛔ 不落地（插入闸门
                // 已在 WhatCanWeDoFromCursorAndTopology 里对齐 AddLeaf 的拦截）。
                // 元件本体拖动：移动/复制（落点由插入点探测定位；Ctrl=复制）
                Circuit *cirMove = _control->GetCircuit();
                m_moveDrag = true;
                m_moveMulti = cirMove != nullptr && cirMove->HasMultiSelection() &&
                    (press == cirMove->GetSelected() || cirMove->IsMultiSelected(press));
                m_moveLeaf = press;   // 只借用：源元件仍在程序里
                m_moveWhich = cirMove->GetDisplayMatrixWhich()[sgx][sgy];
                m_moveSrcGx = sgx;
                m_moveSrcGy = sgy;
                ProbeSpot(m_wirePressPos, (event->modifiers() & Qt::ControlModifier) != 0);
                m_gestureCursor = m_cursorBad ? 3 : 2;   // G1: SizeAll / forbidden
                ApplyGestureCursor();
                UpdateGestureTip(event->globalPosition().toPoint());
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
                    m_gestureCursor = 1;   // G1: pulling a wire = cross
                    ApplyGestureCursor();
                    UpdateGestureTip(event->globalPosition().toPoint());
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
            m_rubberOrigin = pressAnchor;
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
            // G1/G9: dragging an object = SizeAll; the left strip is a "new
            // network" drop, never rejected
            m_gestureCursor = 2;
            ApplyGestureCursor();
            UpdateGestureTip(event->globalPosition().toPoint());
            QWidget::repaint();
            return;
        }
        m_netDropActive = false;
        m_netBeforeRung = -1;
        ProbeSpot(evPos, (event->modifiers() & Qt::ControlModifier) != 0);
        m_dropCell = (m_spotTarget == nullptr && gx >= 0 && gy >= 0)
            ? CellRectPx(gx, gy)
            : QRect();
        UpdateHoverState(evPos, true);   // 连接点菱形在元件拖动中照画（截图 4）
        // G1/G9: SizeAll while dragging; forbidden when the probed target
        // refused the drop (ProbeSpot leaves m_cursorBad set for exactly that)
        m_gestureCursor = m_cursorBad ? 3 : 2;
        ApplyGestureCursor();
        UpdateGestureTip(event->globalPosition().toPoint());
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
    Circuit *cir = _control->GetCircuit();
    ElemLeaf *dst = cir->ConnectableLeafAt(gx, gy);
    // 落点解析到喂养并联的方块本体时，改锚到落点行上的那条喂养腿（CODESYS 语义：
    // 支路并进引脚支路，而不是挂在方块上）。腿成员的落地路径已支持（预览探针与
    // InsertAsParallelTo 的 wrap 分支），缺的只是锚点解析；落点不在任何腿的行带上
    // 时保持方块 → 探针照旧拒收。
    if(dst && cir->AnchorInFeedParallel(dst) && !cir->IsBareFeedLegElem(dst)) {
        ElemLeaf *leg = nullptr;
        FeedLegAt(m_wireDstPt, &leg, nullptr, nullptr, nullptr);
        if(leg != nullptr) dst = leg;
    }
    if(dst) {
        // 预览判据与落地同口径：线起手用宽口径（同排/复接点落点＝在该元件旁
        // 拉出并联触点支路），元件起手仍是窄口径（同排拒绝）
        m_wireValid = cir->WireConnectProbe(probeSrc, dst,
                            FALSEQ, FALSEQ,
                            m_wireWireMode ? TRUEQ : FALSEQ) == Circuit::WIRE_OK;
    } else if(m_wireWireMode && gy != m_wireSrcGy
              && WireSpanAt(m_wireDstPt, nullptr)) {
        // 跨行导线落点＝短接连线：目标行要有元件当锚（且不是喂养并联）
        ElemLeaf *a = cir->NearestLeafInRow(gx, gy);
        m_wireValid = a != nullptr && !cir->AnchorInFeedParallel(a);
    } else {
        // 空白格 / 同行导线：默认在按点行内最近元件（rungLeaf）旁插新腿——喂养并联
        // 的**方块本体**拒收；**腿成员**放行（落地原地包一层并联，腿序/引脚对号
        // 不变，见 InsertAsParallelTo），与落地同口径。
        // 落点压在某条喂养腿的行带上时按 CODESYS 语义并到那条腿上——同一解析，
        // 防止"预览说绿、松手被方块锚点拒掉"。
        ElemLeaf *leg = nullptr;
        FeedLegAt(m_wireDstPt, &leg, nullptr, nullptr, nullptr);
        if(leg != nullptr) {
            m_wireValid = cir->WireConnectProbe(probeSrc, leg,
                                FALSEQ, FALSEQ, TRUEQ) == Circuit::WIRE_OK;
        } else {
            m_wireValid = probeSrc != nullptr &&
                (!cir->AnchorInFeedParallel(probeSrc) ||
                 cir->IsBareFeedLegElem(probeSrc));
        }
    }
    // G1/G9: pulling a wire = cross cursor; a landing the model would refuse
    // = forbidden (the ⛔ that DrawWirePreview paints stays as the in-canvas
    // mark; the cursor is the system-level echo of the same verdict).
    m_wireCurBad = !m_wireValid;
    m_gestureCursor = m_wireCurBad ? 3 : 1;
    ApplyGestureCursor();
    UpdateGestureTip(event->globalPosition().toPoint());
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
static void DrawOrthoLeader(PainterPtr Hcr, qreal sx, qreal sy, qreal tx, qreal ty,
                            bool darkBg = false)
{
    const qreal midY = (qAbs(sy - ty) < 1.0)
        ? sy + (POS_HEIGHT*FONT_HEIGHT)/2.0      // 同排：下折半格再回来
        : (sy + ty)*0.5;
    const QLineF seg1(QPointF(sx, sy), QPointF(sx, midY));
    const QLineF seg2(QPointF(sx, midY), QPointF(tx, midY));
    const QLineF seg3(QPointF(tx, midY), QPointF(tx, ty));
    Hcr->save();
    Hcr->setBrush(Qt::NoBrush);
    const QColor casingCol = darkBg ? QColor(22, 24, 28, 225) : QColor(246, 246, 250, 230);
    const QColor coreCol   = darkBg ? QColor(148, 163, 184)   : QColor(90, 90, 110);
    QPen casing(casingCol, 4.5);
    casing.setCapStyle(Qt::RoundCap);
    Hcr->setPen(casing);
    Hcr->drawLine(seg1);
    Hcr->drawLine(seg2);
    Hcr->drawLine(seg3);
    QPen core(coreCol, 1.5);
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
    DrawOrthoLeader(Hcr, s.x(), s.y(), t.x(), t.y(),
                    QColor(HighlightColours.bg).lightness() < 128);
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
                const QRect cell = CellRectPx(gx, gy);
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
    if(x1 - x0 < 1.0) return;
    m_wireSpans.push_back({yPx, qMin(x0, x1), qMax(x0, x1), m_spanOwner, nullptr, -1});
}

// 指令盒位输入的引脚引线：同一张走线命中表（点选/高亮走同一条通路），但记下
// 归属盒与引脚行 —— "选中引线 → 插入触点"据此把该 BOOL 形参变成喂养支路。
// owner 留空：Del 落在引线上不该删元件，也不该被当成"可删的支路导线"。
void DrawWidget::NotePinWire(qreal yPx, qreal x0, qreal x1, ElemLeaf *box, int row)
{
    if(box == nullptr || row < 0) return;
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
        if(_control != nullptr && _control->GetCircuit() != nullptr)
            m_pinSelStructGen = _control->GetCircuit()->StructGen();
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
    QPointF sp = p;
    if(!WireSpanAt(p, &r) && !FeedLegWireSample(p, &sp)) {
        m_wireSelActive = false;
        ClearPinSelection();
        return;
    }
    m_wireSelPos = sp;
    m_wireSelActive = true;
    // 这条线是"指令盒位输入的引脚引线"吗？是就记住归属盒/引脚行，供
    // "插入触点"把该 BOOL 形参变成喂养支路（见 event() 的 Ctrl+K 拦截）
    ClearPinSelection();
    PinWireAt(sp, &m_pinSelBox, &m_pinSelRow);
    if(m_pinSelBox != nullptr && _control != nullptr && _control->GetCircuit() != nullptr)
        m_pinSelStructGen = _control->GetCircuit()->StructGen();
    // 插入锚点（光标）跟到选中线上：选线＝"我要在这段线上做插入"，
    // 光标三角还停在旧位置会误导（用户："选择线的时候，插入点还是
    // 原来的位置，这个是不对的"）
    CursorFollowSample(sp);
}

// 把光标（＝插入锚点，元件选中态）挪到取样点所在格附近。取样点落在**元件
// 自己的格**里时（触点的引线、指令盒的引脚引线都画在元件格内），按点击像素
// 相对画出来的符号/框中心定左右侧：点在左边的引线上＝插入点在元件前。不能
// 交给 MoveCursorNear —— 它同格恒给 RIGHT（循环先查左邻格），点元件左引线
// 的插入锚点会跳到元件后面（用户："我点击线后插入点也应该在前面，为什么还
// 是在最后"）。取样点落在空网格的走线填充格时，才交给 MoveCursorNear 按显
// 示矩阵就近锚到最近的元件（左线头给 RIGHT、右线头给 LEFT）—— 光标三角于是
// 画在选中段的端头元件上，后续"插入触点"等按光标定位的操作就作用在这段线
// 上。选线期间元件高亮照旧让位（DrawLeaf/DrawElement/DrawInsnBox 的
// HasWireSelection 门控），数据挪过去只影响 DrawInsertCursor 的三角位置；
// 线选中随后被内容作废解除时，光标停在最后选中的线上＝"插入点跟随最后一次
// 交互位置"，不做旧位置恢复。
void DrawWidget::CursorFollowSample(const QPointF &p)
{
    if(_control == nullptr) return;
    int gx = -1, gy = -1;
    PosToGrid(p.toPoint(), &gx, &gy);
    if(gx < 0 || gy < 0) return;
    Circuit *cir = _control->GetCircuit();
    if(cir == nullptr) return;
    // 喂养支路：先按**画出来的**行带锚。按格反查在这里必然错拍 —— 支路的叶登记在
    // 引脚行上方 1~2 行（见 m_feedLegs 的说明），锚到的会是上面那条腿或方块，插入
    // 点于是留在上面（用户："点选线后，插入点不会和线一起"）。
    {
        ElemLeaf *legLeaf = nullptr;
        int legGx = -1, legGy = -1;
        QRectF legGlyph;
        if(FeedLegAt(QPointF(p), &legLeaf, &legGx, &legGy, nullptr, &legGlyph) &&
            legGx >= 0 && legGy >= 0 &&
            // 把手格得还指着它本人（可能被后面登记的元件顶掉，见 FeedLeg）
            cir->ConnectableLeafAt(legGx, legGy) == legLeaf) {
            cir->SelectElement(legGx, legGy,
                p.x() < legGlyph.center().x() ? SELECTED_LEFT : SELECTED_RIGHT);
            return;
        }
    }
    ElemLeaf *leaf = cir->ConnectableLeafAt(gx, gy);
    // 喂养并联的直接成员不能当锚：登记格那一点上没有它的像素（腿画在引脚行上，
    // 见 FeedLegPhantomCellAt），方块本体虽然画在这一行上、插入也被 AddLeaf 拒
    //（见 AnchorInFeedParallel）。点中的是走线，锚点要落在"这条线上能插入的
    // 元件"上 —— 上头那条 X1 才是。当没命中，交给下面的沿段扫描。
    // 把手格同理：它登记着某条腿的叶，但那一格上也没有它的像素（腿的错拍格已经
    // 不登记了，见 DrawLeaf 的 legCellAligned），不能当锚。
    if(leaf != nullptr &&
       (cir->AnchorInFeedParallel(leaf) || FeedLegPhantomCellAt(gx, gy)))
        leaf = nullptr;
    if(leaf == nullptr) {
        // 取样点是走线：锚点只由"**这条线自己那一行** + 点在哪一列"决定。
        //  - 行取命中线段自己的 y，不取点击像素的 y：选中色带上下各有十几个像素，
        //    点在色带上/下沿时 gy 会算到相邻行，锚点就往下跑（用户："点击中心的线，
        //    插入点永远在下面，而不是上面"）。
        //  - 列扫描**整行**，不限于点中那一段：同一条线常被几段画出来（梯级串联段、
        //    喂养并联里的能量入线段、框前的引线段），按段扫就会"点不同位置锚到不同
        //    地方"（用户："这是一个线，为什么分3段？点击不同的位置插入点不一样"）。
        //  - 候选只认**画在这一行上有像素**的元件（登记幽灵格/行尾把手格不算，见
        //    FeedLegPhantomCellAt），方位按它相对点击处取左/右 —— 插入永远落在这条
        //    线上。
        bool vertical = false;
        QRectF span;
        if(WireSpanAt(p, &span, &vertical)) {
            // DrawLine/DrawLineF 把字符行 sy 画在 sy*FONT_HEIGHT + Y_PADDING
            // - FONT_HEIGHT/4，反解出这条线所在的行，再归到显示矩阵行（与
            // PosToGrid 同一口径）。竖段（母线/复接竖线）没有"自己的行"，按
            // 点击处那一行锚。
            const int lineRow = qMax(0, int((span.center().y() - Y_PADDING
                                             + FONT_HEIGHT/4.0) / FONT_HEIGHT));
            const int rowGy = vertical
                ? gy
                : qBound(0, lineRow / POS_HEIGHT, DISPLAY_MATRIX_Y_SIZE - 1);
            ElemLeaf *best = nullptr;
            int bestCol = -1;
            bool bestAtLeft = false;
            qreal bestD = 0;
            for(int c = 0; c < DISPLAY_MATRIX_X_SIZE; c++) {
                if(FeedLegPhantomCellAt(c, rowGy)) continue;
                ElemLeaf *m = cir->ConnectableLeafAt(c, rowGy);
                if(m == nullptr) continue;
                QRectF r = SymbolRectOf(m);
                if(r.isNull() || r.width() <= 0) r = LeafPixelRect(m);
                if(r.isNull() || r.width() <= 0) continue;
                const bool atLeft = (p.x() < r.center().x());
                const qreal d = atLeft ? (r.center().x() - p.x())
                                       : (p.x() - r.center().x());
                // 最近优先；一样近时取左边那个（插到它之后＝同样落在这条线上）。
                // 喂养并联的直接成员（含画在这一行上的方块本体）照旧当候选：点
                // 能量行那条线时，方块本体就是"插到整个喂养块前面"的锚
                //（见 AddLeaf 的 InsertBesideFeedBlock）。
                if(best == nullptr || d < bestD - 0.5 ||
                   (qAbs(d - bestD) <= 0.5 && atLeft && !bestAtLeft)) {
                    best = m;
                    bestCol = c;
                    bestAtLeft = atLeft;
                    bestD = d;
                }
            }
            if(best != nullptr) {
                cir->SelectElement(bestCol, rowGy,
                    bestAtLeft ? SELECTED_LEFT : SELECTED_RIGHT);
                return;
            }
        }
    }
    if(leaf != nullptr) {
        // 触点/线圈取符号外接框，方块等没有符号框的退回元件的像素框——都是
        // "画出来的"几何，与 BoxClickSide 同一口径
        QRectF r = SymbolRectOf(leaf);
        if(r.isNull() || r.width() <= 0) r = LeafPixelRect(leaf);
        if(!r.isNull() && r.width() > 0) {
            cir->SelectElement(gx, gy, p.x() < r.center().x() ? SELECTED_LEFT
                                                              : SELECTED_RIGHT);
            return;
        }
    }
    _control->MoveCursorNear(gx, gy);
}

//-----------------------------------------------------------------------------
// 走线选中：CODESYS 式按"段"着色（半透明填充 + 描边），整条连通线一段一段
// 画，段界（元件引脚、T 接点）各自收边。每次绘制按取样点重算线段，结构变化
// 导致该点不再落在走线上时自动取消高亮。
//-----------------------------------------------------------------------------
void DrawWidget::DrawSelectedWire(PainterPtr Hcr)
{
    if(!m_wireSelActive || _control->IsSimulate() || _control->IsMonitor()) return;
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
// 命中拉长的喂养方块框体（引脚被重排到车道行、盒底跟着拉长的那类方块）。
// 拉伸段落在显示矩阵登记行之外，按格反查命不中方块本人 —— 点框体选方块、
// 双击框体进编辑走这张像素命中表。同样从后往前找（后画的在上）。
//-----------------------------------------------------------------------------
const std::pair<QRectF, ElemLeaf *> *DrawWidget::FedBoxBodyAt(const QPointF &p) const
{
    for(auto it = m_fedBoxBody.rbegin(); it != m_fedBoxBody.rend(); ++it)
        if(it->first.contains(p)) return &(*it);
    return nullptr;
}

//-----------------------------------------------------------------------------
// 选中态统一口径：走线选中（DrawSelectedWire）和元件选中（触点/线圈/指令方块）
// 都是同一层 selected 色 1px 描边 + 同色 alpha 55 半透明底。
// 单独成函数就是为了两处不会各自漂移。
//-----------------------------------------------------------------------------
void DrawWidget::DrawSelectedBand(QPainter *Hcr, const QRectF &r, qreal radius)
{
    if(r.isEmpty()) return;
    if(m_cullActive && !m_cullRect.intersects(r.toAlignedRect()))
        return;   // 视口裁剪：选中底在区外不落笔（覆盖层阶段 m_cullActive 已关）
    QColor col(HighlightColours.selected);
    QColor fill = col;
    fill.setAlpha(55);
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, radius > 0.0);
    Hcr->setPen(QPen(col, 1));
    Hcr->setBrush(fill);
    if(radius > 0.0)
        Hcr->drawRoundedRect(r, radius, radius);
    else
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
        Hcr->drawRoundedRect(chip.rect, 4.0, 4.0);
        // 芯片文字用实线笔直接设色（SetTextColorQ 会沿用 NoPen 样式导致不绘制）
        Hcr->setPen(QPen(QColor(HighlightColours.chipText)));
        Hcr->drawText(chip.rect, Qt::AlignCenter, chip.text);
        // 强制值带 F 徽标，准备值带 <值> 蓝徽（CODESYS 口径）：贴在芯片右缘外侧，
        // 两者可并存（已强制的变量再切一次准备值，两边都要看得见）。
        // 名字为空（芯片无归属变量）时不画，别给"字面量 TRUE"也挂个标记。
        if(simo != nullptr && !chip.name.isEmpty()) {
            qreal bx = chip.rect.right() + 2;
            if(simo->IsForcedName(chip.name) || simo->IsLocalForced(chip.name)) {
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
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    const QRectF r(x, y, 13, 14);
    Hcr->setPen(Qt::NoPen);
    Hcr->setBrush(QColor(0xD1, 0x34, 0x38));   // CODESYS 的强制红
    Hcr->drawRoundedRect(r, 2.5, 2.5);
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
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    UiPort::SelectObjectQ(Hcr, FixedWidthFontBold);
    QFontMetrics fm(Hcr->font());
    const QString t = QStringLiteral("<%1>").arg(text);
    const qreal w = fm.horizontalAdvance(t) + 8;
    const QRectF r(x, y, w, 14);
    Hcr->setPen(Qt::NoPen);
    Hcr->setBrush(QColor(0x2B, 0x5F, 0xC4));   // CODESYS 的准备值蓝
    Hcr->drawRoundedRect(r, 2.5, 2.5);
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
    if(!LiveView() || name == nullptr || name[0] == '\0') return;
    Simulate* simo = _control->GetSimulate();
    if(simo == nullptr) return;
    QString n = QString::fromUtf8(name);
    n.remove(QChar(0x01)).remove(QChar(0x02)).remove(QChar(0x03));
    const bool forced = simo->IsForcedName(n) || simo->IsLocalForced(n);
    const QString prep = simo->PreparedText(n);
    if(!forced && prep.isEmpty()) return;

    // 名字的字符格数：剥掉控制字节后的长度（FormattedStrlen 的口径；名字基本是
    // ASCII 标识符，这里用 QString 长度即可，不必再引那个文件作用域函数）。
    const int len = n.length();
    const int extra = POS_WIDTH - len;
    qreal nameX = (cx + extra/2.0)*FONT_WIDTH + X_PADDING;
    qreal nameY = (cy + POS_HEIGHT/2 - 1)*FONT_HEIGHT + Y_PADDING - 6;
    // 右侧标记：F 徽标与 <值> 蓝徽可并存 —— 已强制的变量再切一次准备值，
    // 两边都要看得见（与值芯片那侧同一口径）。徽标落在**名字行**（与名字同
    // 行，底沿收在触点杆/线圈通电框顶 cy·16+9 之上）：此前画在 nameY+2，下半
    // 截压进杆/通电框的纵向范围，又先于符号落笔，被后画的竖杆和状态方块盖住
    //（"F 标记看不到"）。
    qreal mx = nameX + len*FONT_WIDTH + 2;
    const qreal markY = nameY - 11;   // 名字基线上方 11px ≈ 名字行顶（字高 16、上抬 6）
    if(forced) {
        DrawForceBadge(Hcr, mx, markY, QStringLiteral("F"));
        mx += 15;   // F 徽标 13px + 2px 间距
    }
    if(!prep.isEmpty()) DrawPreparedBadge(Hcr, mx, markY, prep);
}

void DrawWidget:: mouseReleaseEvent(QMouseEvent* event)
{
    m_outDragPress = false;
    m_outDragText.clear();
    if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
        std::fprintf(stderr, "click_dbg release btn=%d\n", (int)event->button());
    // ---- 中键平移收手：还原光标（绕过 ApplyGestureCursor 的同值短路）----
    if(event->button() == Qt::MiddleButton && m_panning) {
        m_panning = false;
        m_gestureCursor = 0;
        m_gestureCursorApplied = -1;
        ApplyGestureCursor();
        event->accept();
        return;
    }
    EnsureAutoScroll(false);   // 拖动手势结束（框选/拉线/移动元件共用此出口）
    m_pressOnElem = false;     // 松手：按住即出的控制点收工
    // G2: an Esc-cancelled gesture swallows the release as well -- no click,
    // no landing (CODESYS consumes the gesture; mouse-up is a no-op).
    if(m_gestureEaten) {
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg release consumed gestureEaten\n");
        m_gestureEaten = false;
        m_feedPinPress = m_feedPinDrag = false;
        m_feedPinBox = nullptr;
        m_feedPinFromRow = m_feedPinToRow = -1;
        m_inputDragPress = m_inputDrag = false;
        m_inputDragBox = nullptr;
        m_inputDragToIdx = -1;
        m_inputDragValid = false;
        m_inputDragMarkN = 0;
        m_inputDragMarkHit = -1;
        m_rungPressRung = -1;
        m_rungDrag = false;
        m_netDropActive = false;
        m_netBeforeRung = -1;
        m_moveDrag = false;
        m_moveMulti = false;
        m_moveLeaf = nullptr;
        ResetWireDrag();       // clears rubber/spot + restores the G1 cursor
        QToolTip::hideText();
        m_gestureTipText.clear();
        QWidget::repaint();
        return;
    }
    m_feedPinPress = false;
    // ---- F2 drag-to-insert: the "+" released. Never armed = plain click
    // (append at the tail, the old behaviour); armed over a row's top edge =
    // insert BEFORE that pin; armed over nothing = silent no-op, the preview
    // already told the story (CODESYS refusal semantics). ----
    if(m_inputDragPress) {
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg release consumed inputDragPress\n");
        ElemLeaf *box = m_inputDragBox;
        const int toIdx = m_inputDragToIdx;
        // box 是按下时抓的裸指针：拖动期间菜单/快捷键仍可撤销，撤销后它就只归
        // redo 栈所有（下一次编辑即释放）。落模型前必须验它还在程序里。
        Circuit *cirDrag = _control->GetCircuit();
        const bool stillThere = box != nullptr && cirDrag != nullptr &&
                                cirDrag->ContainsLeaf(box);
        const bool land = m_inputDrag && m_inputDragValid && stillThere;
        const bool click = !m_inputDrag;
        m_inputDragPress = m_inputDrag = false;
        m_inputDragBox = nullptr;
        m_inputDragToIdx = -1;
        m_inputDragValid = false;
        m_inputDragMarkN = 0;
        m_inputDragMarkHit = -1;
        m_gestureCursor = 0;
        ApplyGestureCursor();
        QToolTip::hideText();
        m_gestureTipText.clear();
        if(land)
            _control->BoxInsertExtraInputAt(box, toIdx);
        else if(click && box != nullptr)
            _control->BoxAddExtraInputAt(box);
        repaint();
        return;
    }
    // G6: the pin-piece drag landed. A valid non-self row re-pins the feed
    // (source pin emptied, target pin takes the content -- strictly CODESYS,
    // see Circuit::MoveBoxInputFeed); anything else is a silent no-op, the
    // preview already told the story.
    if(m_feedPinDrag) {
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg release consumed feedPinDrag\n");
        Circuit *cir = _control->GetCircuit();
        const bool land = m_feedPinValid && !m_feedPinSelfHit &&
                          m_feedPinBox != nullptr && m_feedPinFromRow >= 0 &&
                          m_feedPinToRow >= 0 && cir != nullptr &&
                          // 同扩展实参那条：裸指针先验"还在程序里"（拖动期间可撤销）
                          cir->ContainsLeaf(m_feedPinBox) &&
                          !_control->IsSimulate() && !_control->IsMonitor();
        ElemLeaf *box = m_feedPinBox;
        const int fromRow = m_feedPinFromRow, toRow = m_feedPinToRow;
        m_feedPinDrag = false;
        m_feedPinBox = nullptr;
        m_feedPinFromRow = m_feedPinToRow = -1;
        m_feedPinValid = false;
        m_feedPinSelfHit = false;
        m_gestureCursor = 0;
        ApplyGestureCursor();
        QToolTip::hideText();
        m_gestureTipText.clear();
        if(land)
            _control->DropFeedOnPin(box, fromRow, toRow);
        repaint();
        return;
    }
    // G3: the rung drag landed on a boundary (the ⇩⇧ arrows shown during the
    // drag are exactly this preview). Dropping back onto one of the rung's own
    // two boundaries is a no-op inside DropRungAt.
    if(m_rungDrag) {
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg release consumed rungDrag\n");
        const int from = m_rungPressRung;
        const int before = m_netBeforeRung;
        m_rungDrag = false;
        m_rungPressRung = -1;
        m_netDropActive = false;
        m_netBeforeRung = -1;
        m_gestureCursor = 0;
        ApplyGestureCursor();
        QToolTip::hideText();
        m_gestureTipText.clear();
        if(from >= 0 && before >= 0)
            _control->DropRungAt(from, before);
        repaint();
        return;
    }
    m_rungPressRung = -1;
    if(m_rubberActive) {
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg release consumed rubberActive\n");
        m_rubberCur = ToContent(event->pos());
        CommitRubberBand();
        return;
    }
    QPoint wy = ToContent(event->pos());
    if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
        std::fprintf(stderr, "click_dbg release wy=(%d,%d)\n",
                     wy.x(), wy.y());
    if((wy.x() <= 0) || (wy.y() <= 0)) {
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg release consumed wy<=0\n");
        m_moveDrag = false;
        m_moveMulti = false;
        m_moveLeaf = nullptr;
        m_netDropActive = false;
        m_netBeforeRung = -1;
        m_dropCell = QRect();
        ResetWireDrag();
        QToolTip::hideText();
        m_gestureTipText.clear();
        QWidget::repaint();
        return;
    }
    if(m_moveDrag) {
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg release consumed moveDrag\n");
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
        const bool moveMulti = m_moveMulti;
        m_moveDrag = false;
        m_moveMulti = false;
        m_netDropActive = false;
        m_netBeforeRung = -1;
        m_dropCell = QRect();
        if(cir != nullptr && m_moveLeaf != nullptr && movedAway &&
           !_control->IsSimulate() && !_control->IsMonitor())
        {
            if(moveMulti && !netDrop && cir->HasMultiSelection()) {
                if(target != nullptr ? m_spotValid : (gx >= 0 && gy >= 0))
                    _control->DropMultiSelectionAtSpot(gx, gy, target, spot, copy);
            } else if(netDrop) {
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
        // G1/G9: the element drag is over -- back to the arrow, hint gone
        m_gestureCursor = 0;
        ApplyGestureCursor();
        QToolTip::hideText();
        m_gestureTipText.clear();
        UpdateHoverState(wy, true);
        repaint();
        return;
    }
    // CODESYS NWLTextCell：按下时点在文字单元上的这一枪，由单元自己收口
    //（点选/进编辑在按下那一瞬就定了）。不放行到下面的"选元件/选线"：
    // 不然点一格实参会顺手把那条引脚线选中，点实例名会把整个盒选中。
    if(m_textCellPress && event->button() == Qt::LeftButton) {
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr,
                "click_dbg release consumed textCellPress wy=(%d,%d)\n",
                wy.x(), wy.y());
        m_textCellPress = false;
        UpdateHoverState(wy, true);
        // 覆盖层刷新，必须走 QWidget::repaint —— 成员版 repaint() 会
        // MarkContentDirty()，而那里会 ClearTextCellSel()：松手这一下就把
        // 按下刚点上的选中态抹掉，第二枪永远落成"重新选中"、开不了编辑
        //（压着三个探针轮次才现形：命中表全对、面板死活不开）。
        QWidget::repaint();
        return;
    }
    if(m_wireDragging) {
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr, "click_dbg release consumed wireDragging\n");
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
            // 喂养腿的锚定与预览同一解析：落点解析到喂养方块本体、或压在腿的
            // 行带上时，改锚到那条腿（CODESYS：支路并进引脚支路）。
            Circuit *cir = _control->GetCircuit();
            ElemLeaf *dst = cir->ConnectableLeafAt(gx, gy);
            if(dst && cir->AnchorInFeedParallel(dst) &&
               !cir->IsBareFeedLegElem(dst)) {
                ElemLeaf *leg = nullptr;
                FeedLegAt(dstPt, &leg, nullptr, nullptr, nullptr);
                if(leg != nullptr) dst = leg;
            }
            if(dst == nullptr)
                FeedLegAt(dstPt, &dst, nullptr, nullptr, nullptr);
            const bool dstHasLeaf = dst != nullptr;
            bool dstIsWire = !dstHasLeaf && WireSpanAt(dstPt, nullptr);
            _control->WireConnect(m_wireSrcGx, m_wireSrcGy, gx, gy,
                                  m_wireSrcIsWire, dstIsWire, dst);
        }
        ResetWireDrag();
        ClearWireSelection();
        QToolTip::hideText();
        m_gestureTipText.clear();
        repaint();
        return;
    }
    //No need to identify if mouse is outside the scope since
    //the function is not called
    switch(event->button()){
    case Qt::LeftButton:
        if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
            std::fprintf(stderr,
                "click_dbg release switch wy=(%d,%d) sim=%d mon=%d "
                "header=%d\n",
                wy.x(), wy.y(),
                _control->IsSimulate() ? 1 : 0,
                _control->IsMonitor() ? 1 : 0,
                RungHeaderAt(wy, nullptr));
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
            // 喂养支路的叶：画在引脚行上、登记在 rung 行 —— 点**画出来的**符号
            // 本体选它本人（按登记格反查会落到相邻那条腿或方块上，见 m_feedLegs
            // 的说明）。本体外的引线仍走下面的选线分支：线与元件的手势互斥不变。
            BOOL legOnGlyph = FALSEQ;
            ElemLeaf *legLeaf = nullptr;
            int legGx = -1, legGy = -1;
            QRectF legGlyph;
            const bool onLegBody = FeedLegAt(QPointF(wy), &legLeaf, &legGx, &legGy,
                                             &legOnGlyph, &legGlyph) &&
                                   legOnGlyph && legGx >= 0 && legGy >= 0 &&
                                   // 把手格得还指着它本人（补格可能被后面登记上来的
                                   // 元件顶掉，见 FeedLeg 的说明）
                                   _control->GetCircuit()->ConnectableLeafAt(legGx, legGy)
                                       == legLeaf;
            if(qEnvironmentVariableIsSet("LD_TRACE_CLICK")) {
                std::fprintf(stderr,
                    "click_dbg release preds g=(%d,%d) wire=%d pinarg=%d "
                    "legbody=%d\n",
                    gx, gy, onWire ? 1 : 0, onPinArg ? 1 : 0,
                    onLegBody ? 1 : 0);
                // 腿命中的四个子条件逐项打印（2026-10-10 feed_pin_ux 定位）
                ElemLeaf *lgL = nullptr;
                int lgX = -1, lgY = -1;
                BOOL lgG = FALSEQ;
                QRectF lgR;
                const BOOL raw = FeedLegAt(QPointF(wy), &lgL, &lgX, &lgY, &lgG,
                                           &lgR);
                const ElemLeaf *conn = (lgX >= 0 && lgY >= 0)
                    ? _control->GetCircuit()->ConnectableLeafAt(lgX, lgY)
                    : nullptr;
                std::fprintf(stderr,
                    "click_dbg release legraw hit=%d onGlyph=%d gx=%d gy=%d "
                    "leaf=%p conn=%p same=%d nLeg=%d p=(%d,%d)\n",
                    raw ? 1 : 0, lgG ? 1 : 0, lgX, lgY, (void *)lgL,
                    (void *)conn, (conn != nullptr && conn == lgL) ? 1 : 0,
                    (int)m_feedLegs.size(), wy.x(), wy.y());
                if(!raw) {
                    QString lg;
                    for(const FeedLeg &e2 : m_feedLegs) {
                        lg += QStringLiteral("[cell=%1,%2 %3x%4 rowY=%5] ")
                                  .arg(e2.cell.x()).arg(e2.cell.y())
                                  .arg(e2.cell.width()).arg(e2.cell.height())
                                  .arg(e2.rowY);
                        lg += QStringLiteral(
                                  "[glyph=%1,%2 %3x%4 gx=%5 gy=%6 leaf=%7] ")
                                  .arg(e2.glyph.x()).arg(e2.glyph.y())
                                  .arg(e2.glyph.width()).arg(e2.glyph.height())
                                  .arg(e2.gx).arg(e2.gy)
                                  .arg((quintptr)e2.leaf, 0, 16);
                    }
                    std::fprintf(stderr, "click_dbg legs: %s\n",
                                 lg.toUtf8().constData());
                }
            }
            const bool toggleMulti =
                (event->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier)) != 0;
            if(onLegBody) {
                // 与点引脚引线/点方块同一条口径：先作废内容再撤线高亮再置选中再重画
                //（点元件不留线高亮，免得线和元件两带叠加，见下面的 else 分支）
                MarkContentDirty();
                ClearWireSelection();
                if(toggleMulti) {
                    _control->GetCircuit()->ToggleSelectionAt(legGx, legGy);
                } else {
                    _control->GetCircuit()->SelectElement(legGx, legGy,
                        wy.x() < legGlyph.center().x() ? SELECTED_LEFT
                                                       : SELECTED_RIGHT);
                }
                QWidget::repaint();
            } else if(onPinArg) {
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
                if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
                    std::fprintf(stderr,
                        "click_dbg wirebranch after sel pinRow=%d box=%p\n",
                        m_pinSelRow, (void*)m_pinSelBox);
                QWidget::repaint();
                if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
                    std::fprintf(stderr,
                        "click_dbg wirebranch post-repaint pinRow=%d\n",
                        m_pinSelRow);
            } else {
                ClearWireSelection();   // 点元件/空白：先撤线高亮，免得两带叠加
                // 喂养腿的命中格（含"腿尾→框缘"那段收线）先锚到这条腿本人。
                // MoveCursorMouseClick 只认显示矩阵，而腿里的叶登记在 rung 行、
                // 画在引脚行 —— 按格反查只会落到走线填充格/登记幽灵格上，插入点
                // 不跟这条线（用户："Set 获取不到插入点"）。本体上的点击在上面
                // 的 onLegBody 分支就消化掉了，走到这里的都只是它的引线/收线。
                ElemLeaf *lgLeaf = nullptr;
                int lgx = -1, lgy = -1;
                QRectF lgGlyph;
                if(FeedLegAt(QPointF(wy), &lgLeaf, &lgx, &lgy, nullptr, &lgGlyph) &&
                   lgLeaf != nullptr && lgx >= 0 && lgy >= 0 &&
                   _control->GetCircuit()->ConnectableLeafAt(lgx, lgy) == lgLeaf)
                {
                    _control->GetCircuit()->SelectElement(lgx, lgy,
                        wy.x() < lgGlyph.center().x() ? SELECTED_LEFT
                                                      : SELECTED_RIGHT);
                } else if(const std::pair<QRectF, ElemLeaf *> *bb =
                              FedBoxBodyAt(QPointF(wy))) {
                    // 拉长的喂养方块：拉伸段（引脚行以下）落在显示矩阵登记行
                    // 之外，按像素命中表选中方块本人 —— 与点框体同口径。选中
                    // 锚格取它在显示矩阵里的登记格（首片）；左右由框体中线定，
                    // 后面的 NormalizeBoxClickSide 再按画出来的框中线校准。
                    ElemLeaf *bbLeaf = bb->second;
                    int bgx = -1, bgy = -1;
                    auto &dmS = _control->GetCircuit()->GetDisplayMatrix();
                    for(int i2 = 0; i2 < DISPLAY_MATRIX_X_SIZE && bgx < 0; i2++)
                        for(int j2 = 0; j2 < DISPLAY_MATRIX_Y_SIZE; j2++)
                            if(dmS[i2][j2] == bbLeaf) { bgx = i2; bgy = j2; break; }
                    if(bgx >= 0) {
                        if(toggleMulti) {
                            _control->GetCircuit()->ToggleSelectionAt(bgx, bgy);
                        } else {
                            _control->GetCircuit()->SelectElement(bgx, bgy,
                                wy.x() < bb->first.center().x() ? SELECTED_LEFT
                                                                : SELECTED_RIGHT);
                        }
                    }
                } else if(toggleMulti && gx >= 0 && gy >= 0 &&
                          _control->GetCircuit()->ConnectableLeafAt(gx, gy) != nullptr) {
                    _control->GetCircuit()->ToggleSelectionAt(gx, gy);
                } else {
                    _control->MoveCursorMouseClick(wy.x(), wy.y());
                }
                repaint();
            }
            // 选中的是指令盒时，插入侧按画出来的框中线重算（见 BoxClickSide）。
            // 三条落地路径都要过：①点方块本体 ②点方块自己画的那几段引脚引线
            //（框左侧进线/右侧出线，落点仍在这个盒上）③空白处锚到方块那条路。
            // 不重算的话，点框左沿会插到框后面 —— 框左缘为框外实参方块让位后右移了
            // 几字符，按登记格判左右时框的大半都算"其后"（用户："我选这里，插入
            // 为什么在后面"）。
            NormalizeBoxClickSide(wy);
            if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
                std::fprintf(stderr,
                    "click_dbg release tail pinRow=%d wireSel=%d\n",
                    m_pinSelRow, HasWireSelection() ? 1 : 0);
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
        // ---- CODESYS NWLTextCell：双击文字单元 = 直接开编 ----
        // CODESYS 里双击会触发两次 OnClick（先选中、再 BeginEdit），等价于
        // 双击即编。放在扩展实参行弹窗之前：可编的引脚实参（含 IN3.. 扩展行）
        // 现在走就地编辑面板，弹窗只剩"登记不到单元"的兜底（RANGE 的复合文本、
        // 折叠成 "[+n]" 的组）。
        if(!_control->IsMonitor() && !_control->IsSimulate()) {
            if(textCellEditing()) {
                // 面板开着时落在面板覆盖范围之外的双击：这一枪照旧归文字单元收口
                //（同下面那条，见松手分支对 m_textCellPress 的消费）
                m_textCellPress = true;
                return;
            }
            if(const TextCellHit *cell = TextCellAt(QPointF(wy))) {
                BeginTextCellEdit(*cell);
                // 双击的事件序列是「按 → 松 → 双击 → **松**」：最后那一下松手若走
                // 通用松手分支，末尾的 repaint() 会经 MarkContentDirty 调
                // EndTextCellEdit(false) + ClearTextCellSel() —— 面板刚开就被收掉，
                // 画面上只剩 "???"（用户："双击不能编辑又恢复窗口"）。按下那条路
                // 就是靠这个旗标认领整枪的，双击同样认领。
                m_textCellPress = true;
                QWidget::repaint();   // 覆盖层刷新（内容没变）
                return;
            }
        }
        // 双击表头：原地改程序段名称 / 网络注释（CODESYS 式）
        // F2：双击扩展实参行 = 原地编辑该实参（CODESYS 点引脚即编辑）。
        // 放在表头判定之前：扩展行命中矩形与表头/普通格互不重叠。
        if(!_control->IsMonitor() && !_control->IsSimulate()) {
            const QPointF wd(wy);
            for(const ExtraUiHit &h : m_extraUi) {
                if(h.kind != 0 || h.idx < 0 || !h.r.contains(wd)) continue;
                const QString cur = QString::fromUtf8(h.box->d.math.extraIn[h.idx]);
                // 模态框期间模型可能被改（宿主定时器/在线更改/另一个窗口的撤销）：
                // h.box 是命中表里的裸指针，回来必须先验它还在程序里，再动它。
                Circuit *cirModal = _control->GetCircuit();
                const int genAtOpen = cirModal != nullptr ? cirModal->StructGen() : -1;
                bool ok = false;
                const QString txt = QInputDialog::getText(
                    this, tr("Input argument"),
                    tr("Argument for IN%1:").arg(h.idx + 3),
                    QLineEdit::Normal, cur, &ok);
                if(ok && cirModal != nullptr && cirModal->StructGen() == genAtOpen &&
                   cirModal->ContainsLeaf(h.box))
                    _control->BoxEditExtraInputAt(h.box, h.idx, txt);
                else if(ok)
                    LdUtil::Error(Lang::Tr("这块指令盒在编辑期间已被改动，本次输入未写入。"));
                repaint();
                return;
            }
        }
        BOOL onComment = FALSEQ;
        int rung = RungHeaderAt(wy, &onComment);
        if(rung >= 0) {
            StartRungTextEdit(rung, onComment);
        } else if(ElemLeaf *argLeaf = ArgBoxAt(QPointF(wy))) {
            // 框外实参方块（TON 的 PT、输出值/变量方块）：不在显示矩阵登记格
            // 范围内，按登记表命中后选中该元件并进入编辑
            _control->EditElementLeaf(argLeaf);
        } else {
            // 喂养腿的叶：双击它**画出来的**符号本体同样要能编辑 —— 错拍的腿不在
            // 显示矩阵里（见 DrawLeaf 的 legCellAligned），按格找不着它。
            ElemLeaf *legLeaf = nullptr;
            int lgx = -1, lgy = -1;
            BOOL legOnGlyph = FALSEQ;
            if(FeedLegAt(QPointF(wy), &legLeaf, &lgx, &lgy, &legOnGlyph) &&
               legLeaf != nullptr && legOnGlyph) {
                if(lgx >= 0 && lgy >= 0)
                    _control->GetCircuit()->SelectElement(lgx, lgy, SELECTED_RIGHT);
                _control->EditElementLeaf(legLeaf);
            } else if(const std::pair<QRectF, ElemLeaf *> *bb =
                          FedBoxBodyAt(QPointF(wy))) {
                // 拉长的喂养方块：双击拉伸段 = 编辑方块本人（与双击框体同径；
                // 登记格覆盖不到的正是这一片）
                _control->EditElementLeaf(bb->second);
            } else {
                _control->EditElementMouseDoubleclick(wy.x(), wy.y());
            }
        }
        repaint();
        break;
    }

    }
}

//-----------------------------------------------------------------------------
// 喂养模式（CODESYS 多引脚功能块样式）辅助：并联的最后一个成员是带"喂养形参"
// 的指令盒时，并联分支不再复接成右母线，而是各自接到方块的一个输入引脚
// （行 0 = 梯级能量行，直连驱动）。支路 k ↔ 第 k 个喂养形参。
// 判定 IsParallelFeedMode 与顺序源 LdFeedPinsOf 都在 ldmicro.h —— 与改结构
// （circuit.cpp 的通用插入拦截）、产码共用，勿在此再写副本。
//-----------------------------------------------------------------------------

// 第 k 条喂养腿落在方块引脚表的哪一行（0 = 能量行）：模型结构直接给行号（原生
// 块），行号 -1（ST_CALL，行号要 ST 目录才换算）或对不上时按形参名反查引脚表，
// 仍找不到退化为 k+1 —— 形参名与 InsnBoxSpec 的引脚标签必须逐字一致，见
// ldmicro.h。喂没喂一律看结构，不看实参名是不是 $wf_ 开头。
static int FedPinRow(const QList<QPair<QString, QString>> &ins,
                     const ElemFeedPin *pins, int pinsN, int k)
{
    if(k >= 0 && k < pinsN) {
        if(pins[k].row >= 1) return pins[k].row;
        const QString f = QString::fromUtf8(pins[k].formal);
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
    case ELEM_CONV:
    case ELEM_EXEC:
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
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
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
        // 并联通用树（2026-10-09）：块占宽 = 规划器 LdBuildBounds 的 wCols ——
        // 喂养（支路最大宽 + 方块让开）与普通并联（取最宽支路）都是它的结论，
        // 这里不再各写一份算式（旧的内联拷贝 + 双算对拍随"唯一出处"退役）。
        // 契约不变：宽度递归不改车道基线（规划器会推进它做车道分配，这里恢复）。
        const int base0 = m_feedLaneBase;
        const int widthRet = LdBuildBounds(which, elem, soFar).wCols;
        m_feedLaneBase = base0;
        return widthRet;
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
        // 并联通用树（2026-10-09）：块占高 = 规划器 LdBuildBounds 的 hRows。
        // 喂养（车道带高，方块与支路在垂直方向重叠布局）/ 普通并联（成员高度和）
        // 都是它的结论，这里不再各写一份算式。副作用契约照旧：规划器推进
        // m_feedLaneBase（车道分配基线），本函数**不**恢复它 —— 与旧内联路径
        // 相同的净推进量（双算对拍当年就是把这两条路径逐位比出来的）。
        return LdBuildBounds(which, elem, 0).hRows;
    }

    case ELEM_SERIES_SUBCKT: {
        // greatest of the height of the members
        int max = 0;
        int i;
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        int tallChar = 0;
        for(i = 0; i < s->count; i++) {
            // 车道分配基线（与 DrawElement 同源）：前缀兄弟占掉的字符行之下才是
            // 下一个喂养并联车道的可占区 —— 取整高，腿界不许咬进名字行
            //（CODESYS：被支路喂的引脚先让足支路整块内容的垂直空间）
            m_feedLaneBase = qMax(0, tallChar);
            const int w = CountHeightOfElement(s->contents[i].which,
                                               s->contents[i].d.any);
            if(w > max) {
                max = w;
            }
            if(w*POS_HEIGHT > tallChar) tallChar = w*POS_HEIGHT;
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
    if(plc == nullptr) return 0;
    // 批 BW 试过按"内容版本⊕结构世代⊕梯级数"缓存这个宽度，随后撤掉：宽度是
    // 一个**必须**跟着模型走的量，而直接改模型的路径（探测脚本/宿主批量装填）
    // 不一定 bump 内容版本 —— 缓存一旦命中就是上一版的列数，落格与插入点几何
    // 整体错位（当时 --shot 的 spot_green / wire_pin_insert_before 就是这种
    // 偏差）。能安全复用的键本身得 O(整模型) 才算得出来，不划算：老实每次量。
    ColsAvailable = 0;
    for(i = 0; i < plc->numRungs; i++) {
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
// 并联括号双线档的"带电实心"（CODESYS NWLBraceConnectorCell.cs:111-121：
// 在线有效时 FillRectangle(AbsoluteBounds)，离线才是 DrawRectangle 轮廓）。
// 主线与副线之间的整条带按并联输出值取色填实，副线被盖住；逐行主线着色
// （F6）在填充之下仍先行画过，支路值不同的行会从填充里透出来。纯画线，
// 不登记命中；画笔状态用完即还。
//-----------------------------------------------------------------------------
static void LdBraceFillPowered(PainterPtr Hcr, qreal xMain, qreal yTop, qreal yBot,
                               qreal gap, const QColor &col)
{
    const QPen saved = Hcr->pen();
    Hcr->setPen(Qt::NoPen);
    Hcr->setBrush(QBrush(col));
    Hcr->drawRect(QRectF(xMain - gap, yTop, gap, yBot - yTop));
    Hcr->setBrush(Qt::NoBrush);
    Hcr->setPen(saved);
}

//-----------------------------------------------------------------------------
// 触点/线圈符号的一套配色。ldmicro.h 里那个 extern HighlightColours 从来没有
// 定义（真正的配色表是 DrawWidget 成员），静态辅助函数拿不到，只能由调用方
// 按当前主题打包传进来。
//-----------------------------------------------------------------------------
struct SymbolColours {
    QColor outline;   // 符号描边：不随得电变色（NWLContactCell.cs:219-222 杆
                      // 永远用 BackColor 系配色，得电不改符号本色）
    QColor fill;      // 竖杆填充
    QColor flowFill;  // 在线得电档"通电框"填充（= simOn，与走线/线圈/母线
                      // 同一份"通电蓝"；描边 2026-10-13 起与线圈/失电档同用
                      // outline，原"darker(200) 深一档"废弃）
    QColor offFill;   // online unpowered state-square fill (= slotFill, the same entry as the coil's unpowered
                      // entry; the stroke still uses outline)
};

//-----------------------------------------------------------------------------
// CODESYS 风格触点竖杆：两根"填充 + 描边"的细杆，描边不随得电变色。
// 在线（仿真/监视）态的能量表达——得电 = 两杆之间一枚"通电框"：simOn 蓝
// 填充 + 符号 outline 描边（2026-10-13 用户拍板"触点描边改成 def"与线圈
// 方块同规；原按实拍定的"深一档蓝边"废弃），与两杆之间各留 2~3px 底色缝
//（InoProShop 原档实拍 2026-10-10：杆 x203..208／框 x211..226／杆
// x230..235，缝 2~3px、填充纯蓝、满符号高——框浮在空档正中，不贴杆、
// 更不是把空档填死的实心条，用户拍板"不能填满"）；失电 = 同一位置一枚居中状态
// square: slotFill fill + symbol outline, same as the coil's unpowered row (user 2026-10-12:
// "the center square is needed too, just not blue -- see Coil" -- no powered dots on the
// unpowered gap/old row; the contact keeps a square like the coil and only turns blue when powered).
// Note: the 3S decompiled source
// NWLContactCell.cs:149-167 的 Inflate(4,4) 外扩色板在汇川实机上并不存在
// （原档截图杆外四周全是网络底色）——反编译源 ≠ 实机渲染，以原档截图为
// 准。历史教训：这块"闭合指示"最早是 13×20"状态方块"（失电档填
// slotFill＋浅色描边＝暗色下黑洞，用户投诉"白色的底黑色的条"）；后来先
// 改外扩框、再改贴杆满档实心条，都离实机差一步。2026-10-12 起失电档
// restore the square (slotFill follows the theme now; no more white-on-black hole in dark mode).
//-----------------------------------------------------------------------------
// 触点竖杆的像素几何：宽 3、高 22（CONTACT_BAR_W/H 定义在文件常量区，
// 与 ProbeSpot 的命中判定共用一份，不允许两处各写一个数）。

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
    // 喂养支路的叶：画在引脚行上、登记在 rung 行 —— 点**画出来的**符号本体就是
    // 点元件本人，不能让走线命中把这一下抢走（否则点触点变成选线；见 m_feedLegs
    // 的说明）。反过来说，登记格那一带没有它的像素，一律放行给走线
    //（见下面的 FeedLegPhantomCellAt）。
    {
        BOOL onGlyph = FALSEQ;
        ElemLeaf *legLeaf = nullptr;
        if(FeedLegAt(p, &legLeaf, nullptr, nullptr, &onGlyph) && onGlyph)
            return TRUEQ;
    }
    Circuit *cir = _control->GetCircuit();
    if(cir == nullptr || gx < 0 || gy < 0 ||
       gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE)
        return FALSEQ;
    const int which = cir->GetDisplayMatrixWhich()[gx][gy];
    // 喂养腿的登记幽灵格（见 FeedLegPhantomCellAt）：这一格上没有它的像素，而
    // rung 行那条走线正好从它中间穿过 —— 立刻放行给走线命中，否则 X1 到方块
    // 之间那段线永远点不中（用户："这里的线选择不到"）。它本人只认画出来的
    // 位置（上面 FeedLegAt 的符号本体），登记格这一带一律不当本体。
    if(FeedLegPhantomCellAt(gx, gy)) return FALSEQ;
    if(which != ELEM_CONTACTS && which != ELEM_COIL)
        return FALSEQ;
    // 与绘制路径同式（那里是 *cy + POS_HEIGHT/2 的整型除法 → +1 行）：杆带/
    // 弧带中线就是能量线。写成 /2.0 会让外接框整体下移 8px，与画出来的符号
    // 错位——点杆带上半段会被误判成"点线"。
    const qreal mid = gy*POS_HEIGHT + POS_HEIGHT/2;
    const qreal midPx = mid*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4.0;
    // 可变列宽：符号落在本格物理起点之后（触点/线圈格恒为标准一格宽）
    const qreal colC = cir->ColPhysChar(gx, gy);
    if(which == ELEM_COIL) {
        const qreal centerPx = (colC + POS_WIDTH/2.0)*FONT_WIDTH
                               + X_PADDING + FONT_WIDTH/2.0;
        return CoilGlyphRect(centerPx, midPx)
                   .adjusted(-2.0, -2.0, 2.0, 2.0).contains(p) ? TRUEQ : FALSEQ;
    }
    return ContactBarsRect(colC + (POS_WIDTH - 3.0)/2.0,
                           colC + (POS_WIDTH + 3.0)/2.0, midPx)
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
    // 喂养腿的叶：本体位置按**画出来的**（腿画在引脚行上，登记格可能只是行尾
    // 的把手，见 FeedLeg）—— 标记/方位判定/命中侧全是这一套几何
    if(const FeedLeg *fl = FeedLegOf(leaf)) return fl->glyph;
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
            const qreal colC = cir->ColPhysChar(i, j);   // 可变列宽：物理起点
            if(which == ELEM_COIL) {
                const qreal centerPx = (colC + POS_WIDTH/2.0)*FONT_WIDTH
                                       + X_PADDING + FONT_WIDTH/2.0;
                return CoilGlyphRect(centerPx, midPx);
            }
            if(which == ELEM_CONTACTS) {
                return ContactBarsRect(colC + (POS_WIDTH - 3.0)/2.0,
                                       colC + (POS_WIDTH + 3.0)/2.0, midPx);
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
// 扩展实参行的命中区（内容坐标）：命中表是内容落笔的副产物，所以只对"最近
// 一次落笔"有效。没有这一行（或被折叠）返回空矩形。
//-----------------------------------------------------------------------------
QRectF DrawWidget::ExtraRowPixelRect(ElemLeaf *box, int idx) const
{
    for(const ExtraUiHit &h : m_extraUi)
        if(h.kind == 0 && h.box == box && h.idx == idx) return h.r;
    return QRectF();
}

//-----------------------------------------------------------------------------
// 喂养支路的行带半高：glyph 上下各留这么多像素算"这条腿"。腿的行距是 2 个字符行
// = 32px，14px 不会串到相邻腿上；点引线/收线都还落在本腿上。
//-----------------------------------------------------------------------------
constexpr qreal kFeedLegBandDy = 14.0;

// 喂养支路叶的"画出来的"符号外接框：几何式与选中底同源（触点＝双杆框、线圈＝弧框，
// 见 DrawLeafBody/DrawEndOfLine），其他类型退回整格带。rowC 是本腿**画在**的字符行
// （引脚行）；midPx 与 DrawLineF 的导线 y 是同一个式子 —— 杆带/弧带的中线就是这条
// 腿的导线（所以它同时是插入锚定的行参照）。
static QRectF FeedLegGlyphRect(int which, qreal xStartC, int rowC, qreal xEndC)
{
    const qreal midPx = (rowC + POS_HEIGHT/2)*FONT_HEIGHT + Y_PADDING
                        - FONT_HEIGHT/4;
    if(which == ELEM_CONTACTS)
        return ContactBarsRect(xStartC + (POS_WIDTH - 3.0)/2.0,
                               xStartC + (POS_WIDTH + 3.0)/2.0, midPx)
                   .adjusted(-2.0, -2.0, 2.0, 2.0);
    if(which == ELEM_COIL) {
        const qreal centerPx = (xStartC + POS_WIDTH/2.0)*FONT_WIDTH
                               + X_PADDING + FONT_WIDTH/2.0;
        return CoilGlyphRect(centerPx, midPx);
    }
    return QRectF(X_PADDING + xStartC*FONT_WIDTH, rowC*FONT_HEIGHT + Y_PADDING,
                  (xEndC - xStartC)*FONT_WIDTH, POS_HEIGHT*FONT_HEIGHT);
}

//-----------------------------------------------------------------------------
// 登记一枚"画在喂养腿上的叶"。xStartC/xEndC 是该叶画出来的起止字符列，rowC 是它
// 画在的字符行（引脚行），(gx,gy) 是它在显示矩阵里的登记格 —— 两者不同拍，命中/
// 锚定按前者、SelectElement 用后者。见 drawwindow.h 的 FeedLeg。
//-----------------------------------------------------------------------------
void DrawWidget::NoteFeedLeg(ElemLeaf *leaf, int which, int gx, int gy,
                             qreal xStartC, int rowC, qreal xEndC)
{
    if(leaf == nullptr) return;
    FeedLeg e;
    e.glyph = FeedLegGlyphRect(which, xStartC, rowC, xEndC);
    if(e.glyph.isNull() || e.glyph.width() <= 0) return;
    e.rowY = (rowC + POS_HEIGHT/2)*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
    // 整格 = 画出来的列范围 × 本腿导线行上下 kFeedLegBandDy。左缘再放 1 字符：
    // 入线（左汇流竖线那一列）也在本腿上，点它同样该锚到这条腿，而 y 带已经把
    // 相邻腿滤掉了。左缘只夹到画布起点 —— 夹到 X_PADDING 会把母线与引线端头
    // （都画在 X_PADDING 左边半字符内）推出腿外：用户点那条线就落空
    //（feed_pin_ux_click[leftOf] 的回归点）。
    e.cell = QRectF(qMax(qreal(0),
                         (xStartC - 2.0)*FONT_WIDTH + X_PADDING),
                    e.rowY - kFeedLegBandDy,
                    (xEndC - xStartC + 2.0)*FONT_WIDTH, 2.0*kFeedLegBandDy);
    e.leaf = leaf;
    e.which = which;
    e.gx = gx;
    e.gy = gy;
    m_feedLegs.push_back(e);
}

//-----------------------------------------------------------------------------
// p 处喂养支路画出来的叶。本体优先（同一行上多叶串联＝喂养腿里的串联支路时按 x
// 就近），本体外按"这条腿的导线行"就近取一条腿 —— 点引线/点节点的插入锚点因此落
// 在点中的那条腿上，而不是它上面那个方块的行上（用户："点选线后，插入点不会和
// 线一起"）。
//-----------------------------------------------------------------------------
const DrawWidget::FeedLeg *DrawWidget::FeedLegOf(const ElemLeaf *leaf) const
{
    if(leaf == nullptr) return nullptr;
    for(const FeedLeg &e : m_feedLegs)
        if(e.leaf == leaf) return &e;
    return nullptr;
}

BOOL DrawWidget::FeedLegAt(const QPointF &p, ElemLeaf **leaf, int *gx, int *gy,
                           BOOL *onGlyph, QRectF *glyph) const
{
    if(leaf != nullptr) *leaf = nullptr;
    if(gx != nullptr) *gx = -1;
    if(gy != nullptr) *gy = -1;
    if(onGlyph != nullptr) *onGlyph = FALSEQ;
    if(glyph != nullptr) *glyph = QRectF();

    const FeedLeg *body = nullptr, *row = nullptr;
    qreal bodyDx = 0, rowDy = 0, rowDx = 0;
    for(const auto &e : m_feedLegs) {
        if(e.leaf == nullptr || !e.cell.contains(p)) continue;
        const qreal dy = qAbs(p.y() - e.rowY);
        const qreal dx = qAbs(p.x() - e.glyph.center().x());
        if(row == nullptr || dy < rowDy - 0.5 ||
           (dy <= rowDy + 0.5 && dx < rowDx)) {
            row = &e;
            rowDy = dy;
            rowDx = dx;
        }
        if(e.glyph.contains(p) && (body == nullptr || dx < bodyDx)) {
            body = &e;
            bodyDx = dx;
        }
    }
    const FeedLeg *hit = (body != nullptr) ? body : row;
    if(hit == nullptr) return FALSEQ;
    if(leaf != nullptr) *leaf = hit->leaf;
    if(gx != nullptr) *gx = hit->gx;
    if(gy != nullptr) *gy = hit->gy;
    if(onGlyph != nullptr) *onGlyph = hit->glyph.contains(p) ? TRUEQ : FALSEQ;
    if(glyph != nullptr) *glyph = hit->glyph;
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 腿带（符号本体以外）上的一点 → 这条腿的走线上的取样点。
// 腿的行带比走线像素宽（±kFeedLegBandDy）：点在引线端头外侧、腿带上下沿时
// WireSpanAt 够不着（端点只有 2px 相接余量），但用户点的就是这条腿的线。
// 取样点沿本腿导线行吸附到最近的一枚登记段上 —— 高亮、锚定与点中引线时一致。
//-----------------------------------------------------------------------------
BOOL DrawWidget::FeedLegWireSample(const QPointF &p, QPointF *out) const
{
    ElemLeaf *leg = nullptr;
    int gx = -1, gy = -1;
    BOOL onGlyph = FALSEQ;
    if(!FeedLegAt(p, &leg, &gx, &gy, &onGlyph) || onGlyph) return FALSEQ;
    const FeedLeg *fl = FeedLegOf(leg);
    if(fl == nullptr) return FALSEQ;
    BOOL have = FALSEQ;
    qreal bestX = 0, bestD = 0;
    for(const auto &s : m_wireSpans) {
        if(qAbs(s.y - fl->rowY) > 0.6) continue;
        const qreal x = qBound(s.x0 + 1.0, p.x(), s.x1 - 1.0);
        const qreal d = qAbs(x - p.x());
        if(!have || d < bestD) {
            bestX = x;
            bestD = d;
            have = TRUEQ;
        }
    }
    if(!have) return FALSEQ;
    if(out != nullptr) *out = QPointF(bestX, fl->rowY);
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// (gx,gy) 是不是某条喂养腿"登记了、像素却不在这一格"的格（现状只有补出来的行尾
// 把手格）。腿的叶画在引脚行上、矩阵格却是按 rung 行算的（见 FeedLeg）：这一格
// 上没有它的任何像素，而别的走线正好从这一格穿过 —— 按格判命中/锚定会把那条线
// 一起吞掉（用户："这里的线选择不到"）。要认它本人，只认画出来的位置（FeedLegAt）。
//-----------------------------------------------------------------------------
BOOL DrawWidget::FeedLegPhantomCellAt(int gx, int gy) const
{
    for(const auto &e : m_feedLegs) {
        if(e.gx != gx || e.gy != gy) continue;
        // 符号框中心落在本格像素矩形里＝这一格上的像素就是它，可以当锚/当命中；
        // 落在外面的（行尾把手格）不是。
        if(QRectF(CellRectPx(gx, gy)).contains(e.glyph.center())) continue;
        return TRUEQ;
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// G6: the pin piece -- the sliver where a fed leg's outbound wire meets the box
// frame (the right end of the leg cell, outside the glyph: glyph presses stay
// element drags, mid-line presses stay wire drags). Pressing it grabs the feed
// for a re-pin drag (CODESYS: NWLBoxConnectorCell is an INWLDragCell; dropping
// it on another pin of the same box re-pins that input). Fills the whole
// m_feedPin* state and returns TRUE while the press is consumed.
//-----------------------------------------------------------------------------
BOOL DrawWidget::GrabFeedPinPiece(const QPointF &p)
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    if(cir == nullptr) return FALSEQ;
    const FeedLeg *hit = nullptr;
    for(const FeedLeg &e : m_feedLegs) {
        if(e.leaf == nullptr || !e.cell.contains(p)) continue;
        // the piece lives at the frame end of the leg's outbound wire
        if(p.x() < e.cell.right() - 2.0*FONT_WIDTH) continue;
        if(hit == nullptr || e.cell.right() > hit->cell.right()) hit = &e;
    }
    if(hit == nullptr) return FALSEQ;
    ElemLeaf *box = nullptr;
    int fromRow = -1, boxWhich = 0;
    if(!cir->FeedLegPinOf(hit->leaf, &box, &fromRow, &boxWhich)) return FALSEQ;
    if(box == nullptr || fromRow < 0 || boxWhich <= 0) return FALSEQ;
    // Candidate rows = the box's feedable BOOL inputs (the same table
    // Circuit::MoveBoxInputFeed walks). Where a pin sits in pixels follows the
    // box's first matrix row -- see FeedPinRowY.
    const QRectF br = LeafPixelRect(box);
    if(br.isNull()) return FALSEQ;
    BoxBitPin pins[8];
    const int pn = BoxBitInputPins(boxWhich, box, pins, 8);
    if(pn <= 0) return FALSEQ;
    m_feedPinPress = true;
    m_feedPinDrag = false;
    m_feedPinPressPos = p.toPoint();
    m_feedPinBox = box;
    m_feedPinBoxWhich = boxWhich;
    m_feedPinFromRow = fromRow;
    m_feedPinToRow = -1;
    m_feedPinValid = false;
    m_feedPinSelfHit = false;
    m_feedPinEdgePx = hit->cell.right();
    m_feedPinCy0 = qRound((br.top() - Y_PADDING)
                          / (POS_HEIGHT*FONT_HEIGHT))*POS_HEIGHT;
    m_feedPinRowN = qMin(pn, 8);
    for(int i = 0; i < m_feedPinRowN; i++)
        m_feedPinRows[i] = pins[i].row;
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// G6 hover: which candidate row the cursor is on. Acceptance follows CODESYS
// (NWLBoxConnectorCell.AcceptDropAt: same item, same direction, different
// index): the candidates are this box's input pins by construction, so what is
// left is "a different row, cursor on the box". The source row itself is a
// self-hit -- a no-op drop, not a rejection.
//-----------------------------------------------------------------------------
void DrawWidget::UpdateFeedPinDrag(const QPoint &p)
{
    m_feedPinToRow = -1;
    m_feedPinValid = false;
    m_feedPinSelfHit = false;
    if(m_feedPinBox == nullptr || m_feedPinFromRow < 0) return;
    // Horizontal band: from a few characters left of the frame (the pin piece
    // itself and its outbound wire) to the right of the box.
    const QRectF br = LeafPixelRect(m_feedPinBox);
    if(!br.isNull() &&
       (p.x() < m_feedPinEdgePx - 5.0*FONT_WIDTH ||
        p.x() > br.right() + FONT_WIDTH))
        return;
    const qreal tol = (INSN_PIN_PITCH*FONT_HEIGHT)/2.0;   // half a pin pitch
    for(int i = 0; i < m_feedPinRowN; i++) {
        const int row = m_feedPinRows[i];
        if(qAbs(p.y() - FeedPinRowY(m_feedPinBox, row)) > tol) continue;
        m_feedPinToRow = row;
        if(row == m_feedPinFromRow) m_feedPinSelfHit = true;
        else m_feedPinValid = true;
        break;
    }
}

//-----------------------------------------------------------------------------
// Pin row (index into BoxBitInputPins) -> content-space y. Same formula as the
// pin wires DrawInsnBox lays down ((cy + dispRow + 1) chars, wire offset
// -FONT_HEIGHT/4), so the preview diamonds sit exactly on the wires.
// 拉长后的喂养方块引脚画在车道行上（不是标称行）：显示行先过
// FeedBoxDisplayRow（返回**字符行**，两条路径同口径）。
//-----------------------------------------------------------------------------
qreal DrawWidget::FeedPinRowY(const ElemLeaf *box, int row) const
{
    return (m_feedPinCy0 + FeedBoxDisplayRow(box, row) + 1)
               * FONT_HEIGHT
           + Y_PADDING - FONT_HEIGHT/4;
}

//-----------------------------------------------------------------------------
// 拉长方块的"引脚索引 → 显示行"反查（绘制期登记的映射，取最近一条）。
// 返回**字符行**（拉长登记的是车道字符行；没有记录 = 常规方块，按标称
// 引脚栅格换算 pinRow×行距）。G6 拖拽的候选菱形/命中带按它定位。
//-----------------------------------------------------------------------------
int DrawWidget::FeedBoxDisplayRow(const ElemLeaf *box, int pinRow) const
{
    for(auto it = m_feedBoxRows.rbegin(); it != m_feedBoxRows.rend(); ++it) {
        if(it->box != box) continue;
        for(int k = 0; k < it->n; k++)
            if(it->idx[k] == pinRow) return it->val[k];
        break;
    }
    return pinRow*INSN_PIN_PITCH;
}

//-----------------------------------------------------------------------------
// G6 preview (CODESYS PaintDropPositions): every candidate pin shows a small
// diamond near the frame edge -- light grey, the hovered one light green once
// the drop would be accepted; the source row keeps a muted mark (dropping
// there is a no-op). A thin dashed leader from the grabbed piece to the cursor
// keeps the eye on which pin the feed is travelling to.
//-----------------------------------------------------------------------------
void DrawWidget::DrawFeedPinDrag(PainterPtr Hcr)
{
    if(!m_feedPinDrag || m_feedPinBox == nullptr) return;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    const qreal x = m_feedPinEdgePx - 1.5*FONT_WIDTH;
    const QColor greyFill(150, 150, 154, 185);
    const QColor greyDim(185, 185, 188, 150);
    const QColor green(30, 190, 90);
    for(int i = 0; i < m_feedPinRowN; i++) {
        const int row = m_feedPinRows[i];
        const qreal y = FeedPinRowY(m_feedPinBox, row);
        if(row == m_feedPinToRow && m_feedPinValid) {
            const qreal s = 6.5;
            Hcr->setPen(QPen(green, 1.5));
            Hcr->setBrush(green);
            QPolygonF d;
            d << QPointF(x, y-s) << QPointF(x+s, y)
              << QPointF(x, y+s) << QPointF(x-s, y);
            Hcr->drawPolygon(d);
        } else {
            const qreal s = 4.6;
            Hcr->setPen(Qt::NoPen);
            Hcr->setBrush(row == m_feedPinFromRow ? greyDim : greyFill);
            QPolygonF d;
            d << QPointF(x, y-s) << QPointF(x+s, y)
              << QPointF(x, y+s) << QPointF(x-s, y);
            Hcr->drawPolygon(d);
        }
    }
    if(m_wireCurPx.x() >= 0) {
        Hcr->setPen(QPen(QColor(120, 120, 130, 170), 1.2, Qt::DashLine));
        Hcr->setBrush(Qt::NoBrush);
        Hcr->drawLine(QPointF(m_feedPinPressPos.x(), m_feedPinPressPos.y()),
                      QPointF(m_wireCurPx.x(), m_wireCurPx.y()));
    }
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// F2 drag-to-insert: snapshot the candidate "insert BEFORE this pin" marks
// when the "+" drag arms. The candidates come from the extra-row hit table
// the content pass left behind (m_extraUi, kind 0): every shown extra row is
// a drop target, and its triangle sits on the row's top edge (CODESYS
// NWLBoxConnectorCell.PaintDropPositions paints the Up triangle on the pin
// cell). Taken once here because the overlay repaints below never re-run the
// content pass -- a later read of the table would be reading a stale frame.
//-----------------------------------------------------------------------------
void DrawWidget::SnapshotInputDragMarks()
{
    m_inputDragMarkN = 0;
    m_inputDragMarkHit = -1;
    if(m_inputDragBox == nullptr) return;
    for(const ExtraUiHit &h : m_extraUi) {
        if(h.kind != 0 || h.box != m_inputDragBox) continue;
        if(h.idx < 0) continue;   // folded: the summary row has no slot to take
        if(m_inputDragMarkN >= MAX_BOX_EXTRA_INS) break;
        InputDragMark &mk = m_inputDragMarks[m_inputDragMarkN++];
        mk.extraIdx = h.idx;
        mk.hit = h.r;
        mk.cx = h.r.left() + 10.0;
        mk.baseY = h.r.top() + 2.0;
    }
}

//-----------------------------------------------------------------------------
// F2 drag-to-insert hover: which row's top edge the "+" is over. Landing
// before extra index k is exactly what the drop will do
// (Circuit::BoxInsertExtraInput shifts the tail), so the new pin is born
// where the user dropped it instead of only at the group's end.
//-----------------------------------------------------------------------------
void DrawWidget::UpdateInputDrag(const QPoint &p)
{
    m_inputDragMarkHit = -1;
    m_inputDragToIdx = -1;
    m_inputDragValid = false;
    for(int i = 0; i < m_inputDragMarkN; i++) {
        if(!m_inputDragMarks[i].hit.contains(QPointF(p))) continue;
        m_inputDragMarkHit = i;
        m_inputDragToIdx = m_inputDragMarks[i].extraIdx;
        m_inputDragValid = true;
        break;
    }
}

//-----------------------------------------------------------------------------
// F2 drag-to-insert preview (CODESYS NWLBoxConnectorCell.PaintDropPositions):
// one up-pointing triangle per candidate row's top edge -- Color.LightGray
// fill with a black outline, the hovered one Color.LightGreen and inflated by
// one pixel. A thin dashed leader from the grabbed "+" keeps the eye on it.
//-----------------------------------------------------------------------------
void DrawWidget::DrawInputDragMarkers(PainterPtr Hcr)
{
    if(!m_inputDrag) return;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    const QColor greyFill(211, 211, 211);   // Color.LightGray
    const QColor green(144, 238, 144);      // Color.LightGreen
    for(int i = 0; i < m_inputDragMarkN; i++) {
        const InputDragMark &mk = m_inputDragMarks[i];
        const bool on = (i == m_inputDragMarkHit);
        const qreal s = on ? 7.0 : 6.0;
        const qreal apexY = mk.baseY - (on ? 8.5 : 7.5);
        QPolygonF tri;
        tri << QPointF(mk.cx - s, mk.baseY) << QPointF(mk.cx + s, mk.baseY)
            << QPointF(mk.cx, apexY);
        Hcr->setPen(QPen(QColor(0, 0, 0), 1.0));
        Hcr->setBrush(on ? green : greyFill);
        Hcr->drawPolygon(tri);
    }
    if(m_wireCurPx.x() >= 0) {
        Hcr->setPen(QPen(QColor(120, 120, 130, 170), 1.2, Qt::DashLine));
        Hcr->setBrush(Qt::NoBrush);
        Hcr->drawLine(QPointF(m_inputDragPressPos.x(), m_inputDragPressPos.y()),
                      QPointF(m_wireCurPx.x(), m_wireCurPx.y()));
    }
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 点选/起手拉线的判据（按下与单击两处共用）：p 命中画出来的走线（水平或
// 竖直），且不在触点/线圈符号本体上。线与元件的手势互斥就靠它。
//-----------------------------------------------------------------------------
BOOL DrawWidget::WirePressHitAt(int gx, int gy, const QPointF &p) const
{
    if(!WireSpanAt(p, nullptr)) {
        // 腿带（符号本体以外）＝这条腿的线：引线端头外侧/腿带上下沿没有走线像素，
        // 但用户点的就是它（见 FeedLegWireSample）。手势与按在线上一致。
        QPointF snap;
        return FeedLegWireSample(p, &snap) ? TRUEQ : FALSEQ;
    }
    return OnLeafGlyphAt(gx, gy, p) ? FALSEQ : TRUEQ;
}

static void DrawContactBars(QPainter *Hcr, qreal x1c, qreal x2c, qreal barMidPx,
                            const SymbolColours &sc, BOOL sim, BOOL pw)
{
    const qreal bx1 = ContactBarLeftPx(x1c);
    const qreal bx2 = ContactBarLeftPx(x2c);

    Hcr->setRenderHint(QPainter::Antialiasing, false);
    if(sim) {
        // A centered "state square" between the two bars (same rule as the coil's always-on square, see the function header):
        // 得电 = "通电框"——不贴杆（缝按画笔中线 3px：杆/框的 1px 描边各吃掉
        // 半像素，可见缝 ~2px，对齐原档的 2~3px）、满符号高；描边与失电档/
        // 线圈同用符号 outline（= def，2026-10-13 用户拍板"触点描边改成 def"，
        // 原按实拍定的"深一档 darker(200) 蓝边"废弃——与线圈方块同规）；
        // unpowered = slotFill square in the same place + symbol outline (no blue). Pixel-for-pixel geometry
        // 照搬 InoProShop 原档：内档 21px＝缝 2~3＋框 16＋缝 2~3，我们的
        // -- our inner gap (bar distance 24 - bar width 3) is exactly 21px too. Wires stop outside the two bars (the caller's
        // DrawLineF 到 x1 / 自 x2 起），"闭合"由缝＋框＋导线颜色合表。
        const QRectF inner(bx1 + CONTACT_BAR_W, barMidPx - CONTACT_BAR_H/2.0,
                           bx2 - (bx1 + CONTACT_BAR_W), CONTACT_BAR_H);
        const QRectF flow = inner.adjusted(3.0, 0.0, -3.0, 0.0);
        if(flow.width() >= 3.0) {
            Hcr->save();
            Hcr->setRenderHint(QPainter::Antialiasing, true);
            Hcr->setPen(QPen(sc.outline));
            Hcr->setBrush(pw ? sc.flowFill : sc.offFill);
            Hcr->drawRoundedRect(flow, 3.0, 3.0);
            Hcr->restore();
        }
        Hcr->setBrush(Qt::NoBrush);
    }
    // 两根竖杆：状态无关的中性色，得电不改符号本色（能量由通电框 +
    // 导线颜色表达，见函数头注释）。
    Hcr->setPen(QPen(sc.outline));
    Hcr->setBrush(sc.fill);
    Hcr->drawRect(QRectF(bx1, barMidPx - CONTACT_BAR_H/2, CONTACT_BAR_W, CONTACT_BAR_H));
    Hcr->drawRect(QRectF(bx2, barMidPx - CONTACT_BAR_H/2, CONTACT_BAR_W, CONTACT_BAR_H));
    Hcr->setBrush(Qt::NoBrush);
}

//-----------------------------------------------------------------------------
// 符号标记文字（触点 P/N、取反斜线；线圈 S/R、P/N）：水平居中于符号中心，
// 直接写在色板/画布上（CODESYS 的修饰符就是一枚居中 DrawString，无底框）。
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
// 见 Circuit::AddOperandAtCursor。第三类是外部声明文本（ST 页/别处选中的
// "name : TYPE"），解出名字后与第二类同路，见 ParseDeclText。
struct LdDropPayload {
    bool insn{false};     // true = 工具箱指令码；false = 操作数名
    int code{0};          // insn 时的 MNU 码
    QString operand;      // !insn 时的变量名
};

// 解析拖进来的"声明文本"（CODESYS Common.GetVariableToDeclare，Common.cs:262）：
// "name : TYPE"（冒号两侧空格可有可无）或裸标识符。LD 里只有 BOOL 操作数落得下
// （触点/线圈），所以带非 BOOL 类型的文本在 DecodeLdDrop 直接拒 —— 与 CODESYS
// LD 上没有 cell 的 AcceptDropAt 收它同效，拖过去就是个"禁放"光标，不弹错误框。
// 多行文本只取第一行（从 ST 页选中的文本常带着后面的语句），名字里出现任何
// 非标识符字符（空格/运算符/括号）即判"这不是一条声明"，整个拒收。
static bool ParseDeclText(const QString& text, QString* name, QString* type)
{
    const QString line = text.trimmed().section('\n', 0, 0).trimmed();
    if(line.isEmpty()) return false;
    const int colon = line.indexOf(':');
    const QString namePart = (colon >= 0 ? line.left(colon) : line).trimmed();
    const QString typePart = (colon >= 0 ? line.mid(colon + 1) : QString()).trimmed();
    if(namePart.isEmpty()) return false;
    if(namePart.at(0).isDigit()) return false;
    for(const QChar& c : namePart) {
        if(!(c.isLetterOrNumber() || c == '_')) return false;
    }
    if(name != nullptr) *name = namePart;
    if(type != nullptr) *type = typePart;
    return true;
}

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
    // 外部声明文本：自家 MIME 都不中时才试 text/plain（变量表拖放同时带了
    // setText，但上面那一支先命中，不会走到这里）。未声明名由
    // MainControl::DropOperandAtCursor 过符号闸门时就地补声明（B-2 同一条钩子）。
    {
        QString name, type;
        if(ParseDeclText(mime->text(), &name, &type)) {
            if(!type.isEmpty() &&
               type.compare(QLatin1String("BOOL"), Qt::CaseInsensitive) != 0)
                return false;   // 非 BOOL：LD 没有接受它的落点
            out->insn = false;
            out->operand = name;
            return true;
        }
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
    if(!onCanvas) {
        // 表头/画布外：dropEvent 会 ignore，这里也必须 ignore —— 否则光标显示
        // "可放下"，松手却什么也没发生（Qt 的默认光标只看 accept/ignore）。
        ClearSpot();
        ClearGhost();
        if(!m_dropCell.isEmpty()) m_dropCell = QRect();
        QWidget::repaint();
        event->ignore();
        return;
    }
    // 幽灵先备好：插入点探测要拿它的类型（m_ghostWhich）问闸门
    if(payload.insn) PrepareGhost(payload.code);
    else PrepareGhostOperand(payload.operand);
    m_dropTextHit = false;
    // 批DN：拖操作数到盒体/指令的实例名或引脚实参文本格（kind 1/2/3）→ 直接替换该格
    if(!payload.insn && !payload.operand.isEmpty()) {
        if(const TextCellHit *tc = TextCellAt(QPointF(p))) {
            if(tc->box != nullptr && tc->kind >= 1 && tc->kind <= 3) {
                m_dropTextHit = true;
                m_dropTextCell = *tc;
                ClearSpot();
                m_dropCell = tc->r.toAlignedRect();
                QWidget::repaint();
                m_autoScrollPos = event->position().toPoint();
                EnsureAutoScroll(true);
                event->acceptProposedAction();
                return;
            }
        }
    }
    ProbeSpot(p);
    if(m_spotTarget != nullptr && !m_spotValid) {
        // ⛔ 落点：dropEvent 同样不落地。预览已经画了"不能"，光标别再答应。
        if(!m_dropCell.isEmpty()) m_dropCell = QRect();
        QWidget::repaint();
        event->ignore();
        return;
    }
    QRect cell;
    if(m_spotTarget != nullptr) {
        cell = SpotCellRect();   // 新元件会落进的那一格
    } else {
        int gx = 0, gy = 0;
        PosToGrid(p, &gx, &gy);
        if(gx >= 0 && gy >= 0) {
            cell = CellRectPx(gx, gy);
        }
    }
    if(cell != m_dropCell) {
        m_dropCell = cell;
        QWidget::repaint();   // 覆盖层：内容没变，不必作废离屏缓冲
    } else {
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
    m_dropTextHit = false;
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
    // 触点/线圈的操作数一律留空（memset 已清零）：未命名 = 画布画 ??? 占位，
    // 双击弹窗补名；编译期空名报错（见 intcode.cpp 的 ELEM_CONTACTS/ELEM_COIL）
    case MNU_INSERT_CONTACTS:   return ELEM_CONTACTS;
    case MNU_INSERT_CONTACTS_N:
        g->d.contacts.negated = TRUEQ; return ELEM_CONTACTS;
    case MNU_INSERT_CONTACTS_R:
        g->d.contacts.rising = TRUEQ; return ELEM_CONTACTS;
    case MNU_INSERT_CONTACTS_F:
        g->d.contacts.falling = TRUEQ; return ELEM_CONTACTS;
    case MNU_INSERT_COIL:        return ELEM_COIL;
    case MNU_INSERT_COIL_N:      g->d.coil.negated = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_COIL_S:      g->d.coil.setOnly = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_COIL_R:      g->d.coil.resetOnly = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_COIL_RISING: g->d.coil.rising = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_COIL_FALLING: g->d.coil.falling = TRUEQ; return ELEM_COIL;
    case MNU_INSERT_JMP: return ELEM_JMP;       // label name empty (user-filled)
    case MNU_INSERT_LBL: return ELEM_LBL;
    case MNU_INSERT_RET: return ELEM_RET;
    case MNU_INSERT_RES:
        // Target empty (see AddReset); preview keeps noEN only.
        g->d.reset.noEN = noEN; return ELEM_RES;
    case MNU_INSERT_RS:
        // Preview carries the instance name only -- SET/RESET/Q stay empty in
        // AddRs too (CODESYS-style, user-filled); memset above cleared them.
        strcpy(g->d.rs.name, "RS_1");
        g->d.rs.noEN = noEN; return ELEM_RS;
    case MNU_INSERT_OSR:
        strcpy(g->d.oneShot.name, "R_TRIG_1");   // 预览默认名（落地由 AddEmpty 编号）
        return ELEM_ONE_SHOT_RISING;
    case MNU_INSERT_OSF:
        strcpy(g->d.oneShot.name, "F_TRIG_1");
        return ELEM_ONE_SHOT_FALLING;
    case MNU_INSERT_TON:
    case MNU_INSERT_TOF:
    case MNU_INSERT_RTO:
        // Instance name only; PT stays empty in AddTimer too (user-filled).
        strcpy(g->d.timer.name, "T1");
        return mnu == MNU_INSERT_TON ? ELEM_TON
             : mnu == MNU_INSERT_TOF ? ELEM_TOF : ELEM_RTO;
    case MNU_INSERT_CTU:
    case MNU_INSERT_CTD:
    case MNU_INSERT_CTC:
        // Instance name only; PV stays empty in AddCounter too (user-filled).
        strcpy(g->d.counter.name, "C1");
        return mnu == MNU_INSERT_CTU ? ELEM_CTU
             : mnu == MNU_INSERT_CTD ? ELEM_CTD : ELEM_CTC;
    case MNU_INSERT_SHIFT_REG:
        // Base name empty in AddShiftRegister too (user-filled).
        g->d.shiftRegister.stages = 16;
        return ELEM_SHIFT_REGISTER;
    case MNU_INSERT_LUT:
        // Dest/index empty in AddLookUpTable too (user-filled).
        g->d.lookUpTable.noEN = noEN;
        return ELEM_LOOK_UP_TABLE;
    case MNU_INSERT_MOV:
        // Dest/source empty in AddMove too (user-filled).
        g->d.move.noEN = noEN; return ELEM_MOVE;
    case MNU_INSERT_CONV:
        // 与 AddConv 同款默认（BOOL_TO_INT），操作数留空由用户填
        strcpy(g->d.conv.src, "BOOL");
        strcpy(g->d.conv.dst, "INT");
        g->d.conv.noEN = noEN; return ELEM_CONV;
    case MNU_INSERT_EXEC_BOX:
        // 空代码（同 AddExecBox）：落地后双击写 ST
        g->d.exec.noEN = noEN; return ELEM_EXEC;
    case MNU_INSERT_RANGE:
        // All four operands empty in AddRange too (user-filled).
        g->d.range.noEN = noEN; return ELEM_RANGE;
    case MNU_INSERT_ST_CALL: return ELEM_ST_CALL;
    case MNU_INSERT_SERVO_MOVE: case MNU_INSERT_SERVO_HOME:
    case MNU_INSERT_SERVO_ENABLE: case MNU_INSERT_SERVO_JOG:
    case MNU_INSERT_SERVO_STOP: {
        // 实例名预览（落地由 AddServo 编号；与 RS/T1 幽灵同款只给默认名）
        const int elem = mnu == MNU_INSERT_SERVO_MOVE ? ELEM_SERVO_MOVE
             : mnu == MNU_INSERT_SERVO_HOME ? ELEM_SERVO_HOME
             : mnu == MNU_INSERT_SERVO_ENABLE ? ELEM_SERVO_ENABLE
             : mnu == MNU_INSERT_SERVO_JOG ? ELEM_SERVO_JOG : ELEM_SERVO_STOP;
        snprintf(g->d.servo.name, MAX_NAME_LEN, "%s_1",
                 elem == ELEM_SERVO_MOVE ? "SERVO_MOVE"
                 : elem == ELEM_SERVO_HOME ? "SERVO_HOME"
                 : elem == ELEM_SERVO_ENABLE ? "SERVO_ENABLE"
                 : elem == ELEM_SERVO_JOG ? "SERVO_JOG" : "SERVO_STOP");
        // Axis/abs are selector defaults (AddServo keeps them too); the four
        // motion parameters stay empty in AddServo (user-filled).
        strcpy(g->d.servo.axis, "0"); strcpy(g->d.servo.abs, "1");
        return elem;
    }
    default: {
        // 数学/字逻辑/移位一族（AddMath）与比较一族（AddCmp）：
        // ProcessMenu 里就是"MNU → ELEM 常量 + 统一默认值"两段
        int elem = 0;
        int extra = 0;   // 三输入条目：幽灵与落地同款预置一个额外输入行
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
        case MNU_INSERT_AND3: elem = ELEM_AND; extra = 1; break;
        case MNU_INSERT_OR3:  elem = ELEM_OR;  extra = 1; break;
        case MNU_INSERT_ADD3: elem = ELEM_ADD; extra = 1; break;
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
            // Both compared operands stay empty in AddCmp too (user-filled).
            g->d.cmp.noEN = noEN;
            return elem;
        }
        // Math operands stay empty in AddMath too (user-filled): preview shows
        // blank operand cells, exactly what lands on drop.
        g->d.math.noEN = noEN;
        // memset already cleared these; explicit for safety if that memset
        // ever moves (extraCount drives layout, garbage = crash)
        g->d.math.extraCount = (BoxExtraInputCap(elem) > 0) ? extra : 0;
        g->d.math.extraFold = 0;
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
    // （只借用，源元件仍在程序里）；工具箱拖放画 MNU 默认叶。
    // P6b：幽灵 = 一次性布局片段 —— 造一枚临时 LdCell，走与内容同一条落笔通路
    // （PaintCell）。登记表在绘制期仍是 append-only，所以画前记尺寸、画完截断
    // 即可，不必再逐个登记点加守卫（新增一张表忘了守卫就是一个新的悬垂命中项）。
    // 显示矩阵不落表在 DrawLeafBody 的 m_ghostDraw 早退里（它同时挡住选中框/
    // 滚动目标被幽灵改写）；列宽表置恒等，顺带关掉行尾吸收线对表的就地改写。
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
        const LdRegSizes regSizes = SaveRegSizes();
        const bool useColSaved = m_useColTable;
        int cx = (m_dropCell.x() - X_PADDING)/FONT_WIDTH;
        int cy = (m_dropCell.y() - Y_PADDING)/FONT_HEIGHT;
        Hcr->save();
        Hcr->setOpacity(0.45);
        ThisHighlighted = FALSEQ;   // 别继承上次内容趟的高亮态
        m_useColTable = false;
        m_ghostDraw = true;
        LdCell gcell;
        gcell.which = gwhich;
        gcell.leaf = gl;
        gcell.cx = cx;
        gcell.cy = cy;
        gcell.layer = LD_LAYER_CELL;
        PaintCell(Hcr, gcell, FALSEQ, false);
        m_ghostDraw = false;
        m_useColTable = useColSaved;
        Hcr->restore();
        RestoreRegSizes(regSizes);
    }
}

//-----------------------------------------------------------------------------
// CODESYS 式插入点标记：四个候选方位 —— ◇元件左缘（插到它前面）、▢元件右缘
//（插到它后面）、△本体上半 / ▽本体下半（上/下并联腿，两枚共底边叠在本体正中
// 那枚菱形上）。灰色的提示"这里有插入点"，光标命中的那个按闸门结论上色（有效＝
// 实心绿，无效＝保持灰）。无效落点再在光标处画红圈斜杠 ⛔（与拉线预览同记号）。
// 四个方位与探测同源：横向落在本体（ParallelZoneRect）外＝◇/▢，落在本体上则按
// 它在能量线上/下给 △/▽ —— 位置与判定一一对应，指着哪一枚亮哪一枚。
// 同族元件（本轮：触点↔触点）再加一枚居中的 "R" 方块 = Inside 整枚替换（G5），
// 只在光标压到死中心（ProbeSpot 的 INSIDE 带）且闸门放行时亮绿。
//-----------------------------------------------------------------------------
void DrawWidget::DrawInsertMarkers(PainterPtr Hcr)
{
    if(m_dropTextHit && !m_dropTextCell.r.isEmpty()) {
        Hcr->save();
        Hcr->setRenderHint(QPainter::Antialiasing, true);
        const QColor green(76, 175, 80);
        QColor fill = green;
        fill.setAlpha(60);
        Hcr->setBrush(fill);
        Hcr->setPen(QPen(green, 1.5));
        Hcr->drawRoundedRect(m_dropTextCell.r.adjusted(-1, -1, 1, 1), 3.0, 3.0);
        Hcr->restore();
        return;
    }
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
    // G5: Inside replacement marker -- a small "R" tag (20x15) centred under
    // the △▽ diamond. CODESYS paints the Inside drop as a replace glyph in
    // the middle of the element; our hit zone is the centred square (side H,
    // inflate -1) but drawing a square that big would promise far more than
    // it accepts, so the tag only *labels* the zone. Drawn only when the
    // dragged type is of the same replace family; lit green once the cursor
    // actually lands inside it.
    {
        Circuit *cirM = _control->GetCircuit();
        const int tgtWhichM = (cirM != nullptr && m_spotAnchorGx >= 0 &&
                               m_spotAnchorGy >= 0)
            ? cirM->GetDisplayMatrixWhich()[m_spotAnchorGx][m_spotAnchorGy] : 0;
        const bool elemRep = (m_moveLeaf != nullptr && m_moveWhich > 0 &&
                              SameReplaceFamily(m_moveWhich, tgtWhichM));
        const bool toolRep = (m_moveLeaf == nullptr && m_ghostMnu >= 0 &&
                              m_ghostWhich > 0 &&
                              SameReplaceFamily(m_ghostWhich, tgtWhichM));
        const bool operRep = (m_moveLeaf == nullptr && !m_ghostOperand.isEmpty() &&
                              (tgtWhichM == ELEM_CONTACTS || tgtWhichM == ELEM_COIL));
        if(elemRep || toolRep || operRep) {
            const bool hitSpot = (m_spotState == SELECTED_INSIDE);
            const bool lit = hitSpot && m_spotValid;
            const QColor col = lit ? green : grey;
            const QRectF rIn(bodyCx - 10.0, lineY + dHalf + 2.0, 20.0, 15.0);
            UiPort::SelectObjectQ(Hcr, FixedWidthFont);
            UiPort::SetTextColorQ(Hcr, col);
            Hcr->drawText(rIn, Qt::AlignCenter, QStringLiteral("R"));
        }
    }
    Hcr->restore();
    if(m_cursorBad && m_wireCurPx.x() >= 0)
        DrawNoDropMark(Hcr, QPointF(m_wireCurPx.x(), m_wireCurPx.y()));
}

//-----------------------------------------------------------------------------
// 元件拖动观感（CODESYS 式）：源元件画蓝色半透明底 + 虚线框（它还在原地，
// actually moves on release). Colors share DrawDropHighlight's landing-preview highlight set
// (HighlightColours.selected, per light/dark theme) -- user: "the source element being dragged should not be pink; use blue"
// 不要粉红底，用蓝色"。不再牵灰色引导折线 —— 元件拉与线拉互斥，折线预览
// 只属于拉线手势（DrawWirePreview）；元件拖动时由插入点标记（◇▢△▽）指路。
//-----------------------------------------------------------------------------
void DrawWidget::DrawDragLeader(PainterPtr Hcr)
{
    if(!m_moveDrag || m_moveLeaf == nullptr) return;
    const QRectF r = LeafPixelRect(m_moveLeaf);
    if(r.isNull()) return;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    const QColor col(HighlightColours.selected);
    QColor fill = col;
    fill.setAlpha(40);
    Hcr->setPen(QPen(col, 1.5, Qt::DashLine));
    Hcr->setBrush(fill);
    Hcr->drawRoundedRect(r, 5.0, 5.0);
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
    // 按住元件本体（m_pressOnElem）/元件拖动中，画悬停梯级的控制点（命中那枚
    // 实心绿）。拉线拖动中改为**候选态**（G4）：源梯级的全部连接点以更小、更灰、
    // 无描边的小菱形淡出（CODESYS 拖线时全行候选终点浅色点亮），吸附命中的那枚
    // 仍画现在的绿色实心 —— 样式从轻，免得把折线预览和底下的走线糊成一片。
    // 空手悬停一律不画，仿真/监视不画。
    if(_control->IsSimulate() || _control->IsMonitor()) return;
    m_diagWireCandidates = 0;   // probe-facing count of this frame's G4 set
    const bool wireMode = m_wireDragging;
    if(!m_moveDrag && !m_pressOnElem && !wireMode) return;
    const int rung = wireMode ? m_wireSrcRung : m_hoverRung;
    if(rung < 0) return;
    std::vector<QPointF> pts;
    CollectConnectionPointsForRung(rung, &pts);
    if(pts.empty()) return;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    for(const QPointF &p : pts) {
        // 拉线中"命中"＝吸附到的那一枚（与预览/落地同源：m_wireDstSnap）；
        // 其余手势下命中来自悬停采集（m_connHover/m_connHitPt）。
        const bool hit = wireMode
            ? (m_wireDstSnap &&
               qAbs(p.x() - m_wireDstPt.x()) < 0.5 &&
               qAbs(p.y() - m_wireDstPt.y()) < 0.5)
            : (m_connHover &&
               qAbs(p.x() - m_connHitPt.x()) < 0.5 &&
               qAbs(p.y() - m_connHitPt.y()) < 0.5);
        if(hit) {
            const qreal s = 7.5;
            // CODESYS 参考图（图片2）：菱形是"浅灰填充 + 深色描边"的一枚实心块，
            // 精确压在线的中心；命中（落点吸附到它）那枚保持绿色实心，作吸附反馈。
            Hcr->setPen(QPen(QColor(30, 190, 90), 1.5));
            Hcr->setBrush(QColor(30, 190, 90));
            QPolygonF d;
            d << QPointF(p.x(), p.y()-s) << QPointF(p.x()+s, p.y())
              << QPointF(p.x(), p.y()+s) << QPointF(p.x()-s, p.y());
            Hcr->drawPolygon(d);
        } else if(wireMode) {
            // G4 candidate: small, grey, no outline -- "this end can take the
            // wire", quieter than the hover/hit style above
            const qreal s = 4.0;
            Hcr->setPen(Qt::NoPen);
            Hcr->setBrush(QColor(168, 168, 172, 190));
            QPolygonF d;
            d << QPointF(p.x(), p.y()-s) << QPointF(p.x()+s, p.y())
              << QPointF(p.x(), p.y()+s) << QPointF(p.x()-s, p.y());
            Hcr->drawPolygon(d);
            ++m_diagWireCandidates;   // probe-facing count (see drawwindow.h)
        } else {
            const qreal s = 6.0;
            Hcr->setPen(QPen(QColor(35, 35, 35), 1.4));
            Hcr->setBrush(QColor(211, 211, 211));
            QPolygonF d;
            d << QPointF(p.x(), p.y()-s) << QPointF(p.x()+s, p.y())
              << QPointF(p.x(), p.y()+s) << QPointF(p.x()-s, p.y());
            Hcr->drawPolygon(d);
        }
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
    // CODESYS NWLTextCell：指针离开画布，悬停底收掉（纯覆盖层重绘）
    if(m_textHoverSet) {
        m_textHoverSet = false;
        m_textHoverBox = nullptr;
        m_textHoverKind = -1;
        m_textHoverIdx = -1;
        QWidget::repaint();
    }
    if(m_hoverPx.x() >= 0 || m_connHover) {
        m_hoverPx = QPoint(-1, -1);
        m_hoverRung = -1;
        m_connHover = false;
        m_connHitPt = QPointF();
        QWidget::repaint();
    }
    QToolTip::hideText();
    m_gestureTipText.clear();
    // G1: never carry the gesture cursor off the canvas -- a per-widget
    // override outlives the pointer, and the gesture itself dies with the
    // release that follows outside anyway.
    m_gestureCursor = 0;
    ApplyGestureCursor();
    QWidget::leaveEvent(event);
}

void DrawWidget::focusOutEvent(QFocusEvent* event)
{
    // 手势的自动滚动是 25ms 定时器，只靠 MouseRelease 停。焦点被抢走
    // （Alt+Tab、模态框、点别的控件）时收不到那一下，会一直滚屏。
    EnsureAutoScroll(false);
    // 同理：中键平移只在中键 release 时清，焦点一走就再也不会来 —— 光标会永远
    // 卡在 ClosedHand；拉线/拖元件/拖行/喂引脚的旗标也会带进下一次交互。
    if(m_panning) {
        m_panning = false;
        m_gestureCursor = 0;
        m_gestureCursorApplied = -1;
        ApplyGestureCursor();
    }
    CancelActiveGesture();
    m_gestureEaten = false;   // 焦点丢失不会收到配对 release，避免吞掉下次点击
    QWidget::focusOutEvent(event);
}

void DrawWidget::hideEvent(QHideEvent* event)
{
    EnsureAutoScroll(false);
    if(m_panning) {
        m_panning = false;
        m_gestureCursor = 0;
        m_gestureCursorApplied = -1;
        ApplyGestureCursor();
    }
    CancelActiveGesture();   // 切页签/收起面板：手势与旗标一并作废
    m_gestureEaten = false;  // 切页签不会收到配对 release，避免吞掉下次点击
    QWidget::hideEvent(event);
}

//-----------------------------------------------------------------------------
// G1: gesture cursor. The canvas keeps one "gesture cursor" state -- 0 =
// default arrow, 1 = cross (wire pull), 2 = SizeAll (element / rung / pin
// drag), 3 = forbidden (the current landing would be refused). Callers set it
// freely on every move; the shape only reaches the widget on STATE
// TRANSITIONS, which is exactly what CODESYS does (and what the doc asks:
// 只在状态迁移时 setCursor).
//-----------------------------------------------------------------------------
void DrawWidget::ApplyGestureCursor()
{
    if(m_gestureCursor == m_gestureCursorApplied) return;
    m_gestureCursorApplied = m_gestureCursor;
    switch(m_gestureCursor) {
    case 1:  setCursor(Qt::CrossCursor);     break;
    case 2:  setCursor(Qt::SizeAllCursor);   break;
    case 3:  setCursor(Qt::ForbiddenCursor); break;
    default: unsetCursor();                  break;
    }
}

//-----------------------------------------------------------------------------
// G2: Esc with a gesture in flight. Nothing has touched the model yet (all
// our previews are paint-time), so cancelling is pure state clearing -- and
// the press is marked eaten so the release that follows does not fall through
// to the click path either (CODESYS consumes the gesture; mouse-up is a
// no-op). Returns FALSE when there was nothing to cancel, so keyPressEvent
// lets Esc fall through to the old unwinding chain.
//-----------------------------------------------------------------------------
bool DrawWidget::CancelActiveGesture()
{
    if(!m_feedPinPress && !m_feedPinDrag && m_rungPressRung < 0 && !m_rungDrag &&
       !m_moveDrag && !m_wireDragging && !m_rubberActive && !m_pressOnElem &&
       !m_inputDragPress && !m_inputDrag)
        return false;
    m_gestureEaten = true;
    m_feedPinPress = m_feedPinDrag = false;
    m_feedPinBox = nullptr;
    m_feedPinFromRow = m_feedPinToRow = -1;
    m_feedPinValid = false;
    m_feedPinSelfHit = false;
    m_inputDragPress = m_inputDrag = false;
    m_inputDragBox = nullptr;
    m_inputDragToIdx = -1;
    m_inputDragValid = false;
    m_inputDragMarkN = 0;
    m_inputDragMarkHit = -1;
    m_rungPressRung = -1;
    m_rungPressPos = QPoint(-1, -1);
    m_rungDrag = false;
    m_netDropActive = false;
    m_netBeforeRung = -1;
    m_moveDrag = false;
    m_moveMulti = false;
    m_moveLeaf = nullptr;
    m_outDragPress = false;
    m_outDragText.clear();
    m_dropCell = QRect();
    m_pressOnElem = false;
    m_wirePressPos = QPoint(-1, -1);   // no re-arming until the button is up
    ResetWireDrag();                   // clears rubber/spot + restores G1 cursor
    ClearGhost();
    EnsureAutoScroll(false);
    UpdateHoverState(QPoint(-1, -1), false);
    QToolTip::hideText();
    m_gestureTipText.clear();
    QWidget::repaint();
    return true;
}

//-----------------------------------------------------------------------------
// G9: context hint while a gesture is in flight ("drop here to connect /
// insert / replace", "this landing is refused"). Reuses the TipAt channel --
// the same QToolTip popup -- and only re-shows when the text changes, so the
// popup does not flicker on every move. An empty text means "nothing worth
// saying": hide and let the canvas marks speak.
//-----------------------------------------------------------------------------
void DrawWidget::UpdateGestureTip(const QPoint &globalPos)
{
    QString tip;
    if(m_wireDragging) {
        tip = m_wireValid
            ? Lang::Tr("松手：把线连到这里（Esc 取消）")
            : Lang::Tr("这个落点接不上，换个地方（Esc 取消）");
    } else if(m_moveDrag) {
        if(m_netDropActive)
            tip = Lang::Tr("松手：在这里新建一个网络（Esc 取消）");
        else if(m_spotTarget != nullptr) {
            if(!m_spotValid)
                tip = Lang::Tr("这里放不下这个元件（Esc 取消）");
            else if(m_spotState == SELECTED_LEFT)
                tip = Lang::Tr("松手：插到它前面");
            else if(m_spotState == SELECTED_RIGHT)
                tip = Lang::Tr("松手：插到它后面");
            else if(m_spotState == SELECTED_ABOVE)
                tip = Lang::Tr("松手：并成上方的支路");
            else if(m_spotState == SELECTED_BELOW)
                tip = Lang::Tr("松手：并成下方的支路");
            else if(m_spotState == SELECTED_INSIDE)
                tip = (m_moveLeaf == nullptr && !m_ghostOperand.isEmpty())
                          ? Lang::Tr("松手：替换操作数")
                          : Lang::Tr("松手：替换这个元件");
        }
    } else if(m_rungDrag) {
        tip = Lang::Tr("松手：把本梯级移到这个分界（Esc 取消）");
    } else if(m_feedPinDrag) {
        if(m_feedPinSelfHit)
            tip = Lang::Tr("这是原来的引脚：拖到同一方块的其它引脚上");
        else if(m_feedPinValid)
            tip = Lang::Tr("松手：把喂养引线接到这个引脚（原引脚清空）");
        else
            tip = Lang::Tr("拖到同一方块的另一个引脚上（Esc 取消）");
    } else if(m_inputDrag) {
        if(m_inputDragValid)
            tip = Lang::Tr("松手：在这个引脚前插入一条空输入");
        else
            tip = Lang::Tr("拖到引脚行上：在那个引脚前插入（Esc 取消）");
    }
    if(tip.isEmpty()) {
        if(!m_gestureTipText.isEmpty()) {
            QToolTip::hideText();
            m_gestureTipText.clear();
        }
        return;
    }
    if(tip == m_gestureTipText) return;
    m_gestureTipText = tip;
    QToolTip::showText(globalPos, tip, this);
}

//-----------------------------------------------------------------------------
// A rung's top/bottom pixel rows (content space): from the rung's own header
// down to the next rendered header -- the same band CollectConnectionPoints
// uses. Shared by the G8 hint layer ("current rung only").
//-----------------------------------------------------------------------------
static bool RungBandPx(const std::vector<DrawWidget::RungHeader> &headers,
                       int rung, int *top, int *bot)
{
    for(size_t i = 0; i < headers.size(); i++) {
        if(headers[i].rung != rung) continue;
        *top = headers[i].nameRect.top();
        const size_t next = i + 1;
        *bot = (next < headers.size()) ? headers[next].nameRect.top()
                                       : headers[i].endY + FONT_HEIGHT;
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
// G8 (CODESYS "all drop points lit", pilot round): while an element drag
// hovers a rung, every element of that rung shows a miniature grey ◇▢△▽ --
// a map of where the drop could land. The element under the cursor keeps the
// full-size live marks (DrawInsertMarkers); the drag source and whatever the
// marker layer already paints are skipped. Style deliberately light: small,
// grey, thin -- an affordance, not a siren.
//-----------------------------------------------------------------------------
void DrawWidget::DrawRungSpotHints(PainterPtr Hcr)
{
    m_diagRungHintElems = 0;   // probe-facing count of this frame's hint set
    if(!m_moveDrag || _control->IsSimulate() || _control->IsMonitor()) return;
    Circuit *cir = _control->GetCircuit();
    if(cir == nullptr || m_wireCurPx.x() < 0) return;
    const int rung = RungAtPoint(m_wireCurPx);
    if(rung < 0) return;
    int top = 0, bot = 0;
    if(!RungBandPx(m_rungHeaders, rung, &top, &bot)) return;
    auto &dm = cir->GetDisplayMatrix();
    auto &dmw = cir->GetDisplayMatrixWhich();
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    const QColor hint(162, 162, 166, 200);
    std::vector<ElemLeaf *> seen;
    for(int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; gx++) {
        for(int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; gy++) {
            ElemLeaf *leaf = dm[gx][gy];
            if(leaf == nullptr) continue;
            const int which = dmw[gx][gy];
            if(which == ELEM_PLACEHOLDER || which == ELEM_COMMENT) continue;
            if(leaf == m_moveLeaf || leaf == m_spotTarget) continue;
            bool dup = false;
            for(const ElemLeaf *s : seen)
                if(s == leaf) { dup = true; break; }
            if(dup) continue;
            seen.push_back(leaf);
            const QRectF r = LeafPixelRect(leaf);
            if(r.isNull() || r.top() < top || r.top() >= bot) continue;
            QRectF symR = SymbolRectOf(leaf);
            if(symR.isNull()) symR = r;
            const qreal lineY = r.top() + (POS_HEIGHT/2)*FONT_HEIGHT
                                - FONT_HEIGHT/4;
            constexpr qreal kGap = 6.0, kS = 3.2;
            const qreal leftX = qMax(symR.left() - kGap, qreal(X_PADDING) + 2.0);
            const qreal rightX = symR.right() + kGap;
            const qreal cx = symR.center().x();
            Hcr->setPen(Qt::NoPen);
            Hcr->setBrush(hint);
            QPolygonF d;
            d << QPointF(leftX, lineY-kS) << QPointF(leftX+kS, lineY)
              << QPointF(leftX, lineY+kS) << QPointF(leftX-kS, lineY);
            Hcr->drawPolygon(d);
            d.clear();
            d << QPointF(rightX, lineY-kS) << QPointF(rightX+kS, lineY)
              << QPointF(rightX, lineY+kS) << QPointF(rightX-kS, lineY);
            Hcr->drawPolygon(d);
            QPolygonF up, dn;
            up << QPointF(cx-kS, lineY) << QPointF(cx+kS, lineY)
               << QPointF(cx, lineY-kS);
            dn << QPointF(cx-kS, lineY) << QPointF(cx+kS, lineY)
               << QPointF(cx, lineY+kS);
            Hcr->drawPolygon(up);
            Hcr->drawPolygon(dn);
            ++m_diagRungHintElems;   // probe-facing count (see drawwindow.h)
        }
    }
    Hcr->restore();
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
    const qreal x = atLeft ? SelectedPxRect.left()
                  : (m_selInsRightPx >= 0 ? m_selInsRightPx
                                          : SelectedPxRect.right());
    qreal midY = SelectedPxRect.top() + (POS_HEIGHT/2)*FONT_HEIGHT
                 - FONT_HEIGHT/4;
    // 选中态锚点是"某位输入的实参方块"（HasPinSelection 的盒）时，刻线画在
    // **那个引脚行**上，不画在方块顶行：RS 多行方块不然永远画在行 0，用户点
    // RESET 看到刻线在 SET 行，会照着"上面"去插 —— 触点落进 SET 通路（用户：
    // "点击Reset的时候插入点还在上面，导致添加的Contact连到SET了"）。
    if(HasPinSelection() && m_pinSelBox == sel) {
        for(const auto &pa : m_pinArgBoxes)
            if(pa.box == m_pinSelBox && pa.row == m_pinSelRow) {
                midY = pa.rect.center().y();
                break;
            }
    }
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
    auto clearDropOverlays = [&]() {
        m_dropTextHit = false;
        m_dropCell = QRect();
        ClearGhost();
        ClearSpot();
        m_wireCurPx = QPoint(-1, -1);
        QWidget::repaint();
    };
    LdDropPayload payload;
    if(_control == nullptr || _control->IsSimulate() || _control->IsMonitor() ||
       !DecodeLdDrop(event->mimeData(), &payload)) {
        clearDropOverlays();
        event->ignore();
        return;
    }
    const QPoint p = ToContent(event->position().toPoint());
    // 表头那一格不属于任何网络体（与 mousePressEvent 同一判据）：拒绝，免得
    // 把指令插到别处去
    if(p.x() < 0 || p.y() < 0 || RungHeaderAt(p, nullptr) >= 0) {
        clearDropOverlays();
        event->ignore();
        return;
    }
    // 批DN：拖操作数落到盒体/指令的实例名或引脚实参文本格（kind 1/2/3）→ 直接写入该引脚
    if(!payload.insn && !payload.operand.isEmpty()) {
        const TextCellHit *tc = m_dropTextHit ? &m_dropTextCell : TextCellAt(QPointF(p));
        if(tc != nullptr && tc->box != nullptr && tc->kind >= 1 && tc->kind <= 3) {
            ElemLeaf *targetBox = tc->box;
            const int kind = tc->kind;
            const int idx = tc->idx;
            const QString formal = tc->formal;
            clearDropOverlays();
            if(_control->BoxEditTextAt(targetBox, kind, idx, formal, payload.operand)) {
                event->acceptProposedAction();
                repaint();
                return;
            }
            event->ignore();
            return;
        }
    }
    m_dropTextHit = false;
    // 插入点优先（与拖动中的 ◇▢△▽ 预览同一套）：无效落点（⛔）不落地；
    // △▽（上/下并联腿）把幽灵叶直接挂成目标的并联支路 —— 与触发落地的
    // MainControl::DropLeafAsParallel 对得上；◇▢ 与没命中元件的情形仍走光标
    // 插入，MoveCursorMouseClick 的锚定几何就是 ProbeInsertSpot 复刻的那一套，
    // 预览说落哪就落哪。
    if(m_spotTarget != nullptr && !m_spotValid) {
        clearDropOverlays();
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
        // DrawWidget::repaint(), not QWidget::repaint(): the drop may have
        // changed the model, and the P2 layout cache keys off contentVersion --
        // the bare base-class call skips MarkContentDirty and the canvas keeps
        // serving the stale layout (same class of bug as ld_operand_drop).
        repaint();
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
        if(m_spotTarget != nullptr && m_spotValid && m_spotState == SELECTED_INSIDE) {
            // 批DN：工具箱拖同类元件到既有元件 Inside 替换（保留原操作数与参数）
            _control->ReplaceLeafFromMenu(m_spotTarget, payload.code);
        } else {
            _control->ProcessMenu(payload.code);
        }
    } else if(m_spotTarget != nullptr && m_spotValid &&
              m_spotState == SELECTED_INSIDE) {
        // 拖操作数到既有触点/线圈 Inside：仅替换操作数名，保留取反/边沿/置复位标志
        const QByteArray operand = payload.operand.toUtf8();
        _control->ReplaceLeafOperand(m_spotTarget, operand.constData());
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
    // DrawWidget::repaint(), not QWidget::repaint(): payload processing above
    // may have mutated the model (ProcessMenu / DropOperandAtCursor), and the
    // bare base-class call skips MarkContentDirty -- the layout cache would
    // keep the pre-drop layout (--shot ld_operand_drop showed exactly that).
    // repaint() invalidates the cache first, then draws synchronously as before.
    repaint();
}

void DrawWidget::NormText(PainterPtr Hcr)
{
    // 在线（仿真/监视）：未得电的导线/元件逐笔用 simOff（CODESYS 里在线态
    // 未得电 = 黑，离线色是编辑态的笔色）。离线色（def/白）残在在线画布上会与
    // simOff 段拼成"一根线两种色"（喂养收线/出线接缝），用户实测能看出来。
    UiPort::SetTextColorQ(Hcr, LiveView() ? HighlightColours.simOff
                                          : HighlightColours.def);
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
void DrawWidget::DrawComments(PainterPtr Hcr, int cx, int cy, const char *str,
                              BOOL powered, int nameYOffset)
{
    PoweredText(Hcr, powered);
    auto s=_control->GetSimulate();
    if(s!=nullptr){
        auto disp=s->GetName(const_cast<char*>(str));
        if(disp==nullptr || disp[0]=='\0')
            return;
        if(str!=nullptr && strcmp(disp, str)==0)
            return;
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
void DrawWidget::CenterWithSpaces(PainterPtr Hcr, int cx, int cy, const char *str,
                                  BOOL powered, BOOL isName, int nameYOffset)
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

// 未命名操作数的占位文本（CODESYS 式 "???"）：只影响绘制层，模型/序列化/编译全
// 不感知 —— 元件里的名字仍是空串，由双击弹窗补名（见 contactsdialog/coildialog），
// 编译期空名报错（见 intcode.cpp）。之所以不直接把 "???" 写进模型：它是 LT_TEXT
// 一类的绘制标记字符，进序列化会污染工程文件与 IR 符号表。
const char *UnnamedOperandText(const char *name)
{
    return (name != nullptr && name[0] != '\0') ? name : "???";
}

// QString version: the instruction box's pin argument table (InsnBoxSpec's ins/outs) is QString;
// the placeholder rule matches the const char* version -- the "???" literal may appear in exactly
// one place.
QString UnnamedOperandText(const QString &name)
{
    return name.isEmpty() ? QStringLiteral("???") : name;
}

//-----------------------------------------------------------------------------
// 未声明名单（编辑器推给画布的"操作数名画红线"名单）与模型结构无关：它只决定名字
// 画红线还是黑字，不动拓扑、不释放任何叶。因此**不能**走 MarkContentDirty —— 那会
// 顺手清掉走线/引脚选中与插入点，而名单刷新是编辑器后台推来的：用户刚点好一根引脚
// 引线（正准备 Ctrl+K 插入触点），一条迟到的名单刷新就把选中吃掉。
// 与 event() 的 UpdateRequest 分支同一口径（那里也是"迟到的 update() 吃掉选中"的
// 历史修复）：只作废到"缓冲 + 显示矩阵"这一层，选择态一概不动。
// 2026-10-10：--shot 的 box_bool_to_wire_pinwire 合成点击就是被这条推送吃掉的
//（LD_TRACE_CLICK 抓到的现行：release 尾部 pinRow=1 → 一次名单推送 → pinRow 清 0）。
//-----------------------------------------------------------------------------
void DrawWidget::SetUndeclaredNames(const QSet<QString> &lowerNames)
{
    if(m_undeclared == lowerNames) return;   // 名单没变就别作废整幅缓冲
    if(qEnvironmentVariableIsSet("LD_TRACE_CLICK"))
        std::fprintf(stderr, "click_dbg SetUndeclaredNames dirty %d->%d\n",
                     (int)m_undeclared.size(), (int)lowerNames.size());
    m_undeclared = lowerNames;
    ++m_contentVersion;
    if(m_contentVersion == 0) m_contentVersion = 1;
    m_matrixValid = false;   // 名字的红线/黑字要重画：整幅矩阵按新名单重建
    QWidget::update();       // 只请求重绘；不能走 DrawWidget::update()（那是脏化包装）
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
    // 可变列宽：按**逻辑列**走到行尾元件的列（填充格数不随收窄而变）；每个填充格
    // 的物理宽度取列表（它们没被任何方块覆盖，恒为整格）。收窄省下的物理宽度在
    // 循环后补一段"吸收线"，行尾元件仍落在恒等位置（与其他梯级的行尾元件对齐）。
    const int gTarget = ColsAvailable - thisWidth;
    for(int gx = LogicalColAt(*cx); gx < gTarget; gx++) {
        int gy = *cy/POS_HEIGHT;

        if(DM_OUT_OF_BOUNDS(gx, gy)) {
            ReportRungTooWideOnce(gx, gy);
            return FALSEQ;
        }
        DisplayMatrix[gx][gy] = c->GetDisplayMatrixFiller();
        DisplayMatrixWhich[gx][gy] = ELEM_PADDING;

        // 填充格走线：右端收到本格末字符（*cx+宽-1）。此前画到
        // *cx+宽（越出 1 字符）：与后继元件左引线起点（c-1 = 本格末字符）
        // 差 8px 不重合，连接点去重不拢，节点菱形成对出现（"这里有两个"）。
        const int wcell = ColStart(gx + 1) - ColStart(gx);
        DrawLine(Hcr,*cx-1,*cy + (POS_HEIGHT/2),*cx+wcell-1,*cy + (POS_HEIGHT/2));
        *cx += wcell;
        cx0 += wcell;
    }
    if(m_useColTable) {
        // 吸收线：行尾元件的列起点 ColStart(gTarget) 比恒等位置 gTarget*POS_WIDTH
        // 靠左多少，就补一段纯水平导线多少，并把表里这一列及之后整体右移同样的量。
        const int ext = gTarget*POS_WIDTH - ColStart(gTarget);
        if(ext > 0 && LogicalColAt(*cx) == gTarget) {
            DrawLine(Hcr, *cx - 1, *cy + (POS_HEIGHT/2),
                     *cx + ext - 1, *cy + (POS_HEIGHT/2));
            *cx += ext;
            cx0 += ext;
            for(int g = gTarget; g <= DISPLAY_MATRIX_X_SIZE; g++)
                if(g >= 0) m_curCols[g] += ext;
        }
    }

    // 选线期间元件选中态整体让位：一次只留一条高亮（走线）。插入锚点（光标）
    // 已被 CursorFollowSample 跟到选中线上，只是元件高亮照旧不画 —— 见
    // DrawWidget::mouseReleaseEvent 的导线点选分支。
    if(!LiveView() && !_control->IsMonitor() && !HasWireSelection() &&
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
        // Empty target = not filled in yet: same "???" placeholder as the
        // contacts/coils (see UnnamedOperandText).
        CenterWithSpaces(Hcr, *cx, *cy, UnnamedOperandText(r->name), poweredAfter,
                         TRUEQ);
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
        // Empty base name = not filled in yet: show the "???" placeholder
        // instead of a "0..15" range that looks like a real register.
        if(leaf->d.shiftRegister.name[0] != '\0')
            sprintf(bot+2, "%s0..%d", leaf->d.shiftRegister.name,
                    leaf->d.shiftRegister.stages-1);
        else
            sprintf(bot+2, "%s", UnnamedOperandText(leaf->d.shiftRegister.name));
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
        // Empty dest/index = not filled in yet: "???" placeholder (as elsewhere).
        sprintf(top+2, "%s :=", UnnamedOperandText(dest));
        top[strlen(top)] = ' ';
        top[13] = '}';
        top[14] = '\0';
        CenterWithSpaces(Hcr, *cx, *cy, top, poweredAfter, FALSEQ);
        memset(bot, ' ', sizeof(bot));
        bot[0] = '{';
        sprintf(bot+2, " %s[%s]", str, UnnamedOperandText(index));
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

        CenterWithSpaces(Hcr, *cx, *cy, UnnamedOperandText(c->name), pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, buf, pw, pw);
        break;
    }
    case ELEM_JMP: {
        // 跳转线圈：名称在上，符号 ">>"（信捷的 JMP 样式）
        BOOL pw = leaf->poweredAfter;
        // Empty label name = not filled in yet: "???" placeholder.
        CenterWithSpaces(Hcr, *cx, *cy, UnnamedOperandText(leaf->d.jmp.name), pw,
                         TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, "(>>)", pw, pw);
        break;
    }
    case ELEM_LBL: {
        // 标签：名称在上，"LBL" 标记在下（不画线圈弧，只占位登记）
        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, UnnamedOperandText(leaf->d.jmp.name), pw,
                         TRUEQ);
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
        char top[128];
        char bot[128];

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
        if(which != ELEM_NOT && which != ELEM_NEG)
            ins.append({ "IN2", QString::fromUtf8(leaf->d.math.op2) });
        // F2/F3 (CODESYS extensible inputs / pin-group fold): the associative
        // families append IN3..IN6 from the extra-operand list; when the group
        // is folded the rows collapse into one "[+n]" summary row. Every
        // consumer (rows/cols/draw/edit) reads this same table, so row-count
        // changes stay self-consistent.
        if(BoxExtraInputCap(which) > 0) {
            const int nEx = qMin(leaf->d.math.extraCount, MAX_BOX_EXTRA_INS);
            if(leaf->d.math.extraFold && nEx > 0) {
                ins.append({ QStringLiteral("[+%1]").arg(nEx), QString() });
            } else {
                for(int i = 0; i < nEx; i++)
                    ins.append({ QStringLiteral("IN%1").arg(i + 3),
                                 QString::fromUtf8(leaf->d.math.extraIn[i]) });
            }
        }
        outs.append({ leaf->d.math.noEN ? "" : "ENO", QString() });
        outs.append({ "OUT", QString::fromUtf8(leaf->d.math.dest) });
        return true;
    }

    case ELEM_RS:
        // RS 复位优先触发器（CODESYS 里是带实例存储的功能块：框体上方显示实例名
        // RS_1、框内顶行是加粗的 RS）。EN/ENO 是 CODESYS 式的可选修饰符，两种摆法：
        //  · 带 EN/ENO：行 0 = EN 入 / ENO 出，SET、RESET 在下面两行；
        //  · 不带（noEN）：EN/ENO 那一行整个消失，第一个 BOOL 输入 SET 顶到
        //    行 0 = 梯级线上（梯级线直接接进 SET，SET 不再有自己的实参方块），
        //    Q 落在同一行、把梯级线带向右方，实例名与类型名上移到框体上方。
        //    产码同源：此时 SET 就是入线能量（见 intcode.cpp 的 ELEM_RS）。
        *type = "RS";
        *instance = QString::fromUtf8(leaf->d.rs.name);
        if(!leaf->d.rs.noEN)
            ins.append({ "EN", QString() });
        ins.append({ "SET", QString::fromUtf8(leaf->d.rs.set) });
        ins.append({ "RESET", QString::fromUtf8(leaf->d.rs.reset) });
        if(!leaf->d.rs.noEN)
            outs.append({ "ENO", QString() });
        outs.append({ "Q", QString::fromUtf8(leaf->d.rs.q) });
        return true;

    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
        // CODESYS 的 R_TRIG / F_TRIG：CLK 入、Q 出，固定无 EN/ENO 那一行
        //（CLK 顶上梯级行，见 ldmicro.h 的 BoxFirstPinOnRung）。实例名显示在
        // 框体上方（与 RS 的梯级行摆法同款两行头）。
        *type = (which == ELEM_ONE_SHOT_RISING) ? "R_TRIG" : "F_TRIG";
        *instance = QString::fromUtf8(leaf->d.oneShot.name);
        ins.append({ "CLK", QString() });
        outs.append({ "Q", QString() });
        return true;

    case ELEM_MOVE:
        *type = "MOVE";
        ins.append({ leaf->d.move.noEN ? "" : "EN", QString() });
        ins.append({ "IN", QString::fromUtf8(leaf->d.move.src) });
        outs.append({ leaf->d.move.noEN ? "" : "ENO", QString() });
        outs.append({ "OUT", QString::fromUtf8(leaf->d.move.dest) });
        return true;

    case ELEM_CONV:
        // 框体标题 = CODESYS 的转换名 "<源>_TO_<目标>"。类型名本身不是可编单元
        // （双击开对话框选），引脚是 EN/IN 与 ENO/OUT，与 MOVE 同形。
        *type = QString::fromUtf8(leaf->d.conv.src) + QStringLiteral("_TO_")
              + QString::fromUtf8(leaf->d.conv.dst);
        ins.append({ leaf->d.conv.noEN ? "" : "EN", QString() });
        ins.append({ "IN", QString::fromUtf8(leaf->d.conv.in) });
        outs.append({ leaf->d.conv.noEN ? "" : "ENO", QString() });
        outs.append({ "OUT", QString::fromUtf8(leaf->d.conv.out) });
        return true;

    case ELEM_RES:
        *type = "RES";
        ins.append({ leaf->d.reset.noEN ? "" : "EN", QString() });
        ins.append({ "VAR", QString::fromUtf8(leaf->d.reset.name) });
        outs.append({ leaf->d.reset.noEN ? "" : "ENO", QString() });
        return true;

    case ELEM_EXEC:
        // CODESYS 的执行块（Execute Box）：没有实例名，盒内是一段自由 ST，
        // 引脚只有 EN/ENO 一对（noEN 时整行消失，与 MOVE 同口径 —— 行 0 只剩
        // 能量贯穿线，bareRow0 也不画能量芯片）。代码本体不是引脚实参，画在
        // 引脚行下方的预览区（见 LdExecPreviewLines），双击开对话框改全文。
        *type = "EXEC";
        ins.append({ leaf->d.exec.noEN ? "" : "EN", QString() });
        outs.append({ leaf->d.exec.noEN ? "" : "ENO", QString() });
        return true;

    case ELEM_SHIFT_REGISTER: {
        ElemShiftRegister *sr = &leaf->d.shiftRegister;
        *type = "SHIFT";
        ins.append({ "EN", QString() });
        // empty base name = not filled yet: leave the composite string empty so the argument square draws
        // the "???" placeholder (same decision as the old canvas' SHIFT branch) -- otherwise it would draw
        // "[0..15]", looking like a real register
        ins.append({ "REG", sr->name[0] == '\0'
                    ? QString()
                    : QString("%1[0..%2]").arg(QString::fromUtf8(sr->name))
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
        // 实例名显示在框体上方（SoftMotion 的 MC_* 是 FB 实例，与定时器同款）
        *instance = QString::fromUtf8(v->name);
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
// 执行块（ELEM_EXEC）盒内 ST 预览行。盒体的高度与宽度都按它算（InsnBoxRows /
// InsnBoxContentC / DrawInsnBox 三处同源），所以它必须是**纯读**的：不碰画笔、
// 不依赖视口（裁剪路径也要算得出来）。
//   · 空代码 = 一行 "???" 占位（UnnamedOperandText 同口径：提示双击写代码，
//     而不是留一个空盒子让人以为是渲染坏了）；
//   · 制表符按 4 空格展开（等宽格子里 tab 的宽度不可控，会与列宽换算对不上）；
//   · 空行不占盒内高度（ST 里空行只是排版）；
//   · 超过上限时在末尾**补**一行 "…"（最多 6 行代码 + 1 行省略号）：全文在
//     双击打开的对话框里，不在画布上截断成假代码。
//-----------------------------------------------------------------------------
constexpr int LD_EXEC_PREVIEW_LINES = 6;

static QStringList LdExecPreviewLines(ElemLeaf *leaf)
{
    QStringList out;
    if(leaf == nullptr) return out;
    QString code = QString::fromUtf8(leaf->d.exec.code);
    code.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
    code.replace(QLatin1Char('\r'), QLatin1Char('\n'));
    code.replace(QLatin1Char('\t'), QStringLiteral("    "));
    const QStringList all = code.split(QLatin1Char('\n'));
    for(const QString &ln : all) {
        if(ln.trimmed().isEmpty()) continue;
        if(out.size() >= LD_EXEC_PREVIEW_LINES) {
            out.append(QStringLiteral("…"));
            break;
        }
        out.append(ln);
    }
    if(out.isEmpty()) out.append(UnnamedOperandText(QString()));
    return out;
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
    // 执行块：盒内 ST 预览每行占一个字符行（引脚行距是 INSN_PIN_PITCH，预览
    // 行是自然行距 —— 代码块本来就是密排的）
    if(which == ELEM_EXEC) {
        // 预览行按**字符行**落笔（DrawInsnBox 的 botC），而本函数的返回值是
        // **布局行**（1 行 = POS_HEIGHT 字符行，见 CountHeightOfElement 的调用方
        // 与显示矩阵登记）：1:1 相加会把盒子撑高 3 倍，盒下留出一大片可点的空白。
        const int preview = LdExecPreviewLines(leaf).size();
        pinRows += (preview + POS_HEIGHT - 1) / POS_HEIGHT;
    }
    return pinRows;
}

// 方块列数：2 列框体；行 0 以外还有值输出引脚（ET/CV/OUT 等，需在框外
// 预留显示值/放变量的小方块位置）时加宽 1 列
int DrawWidget::InsnBoxCols(int which, ElemLeaf *leaf)
{
    QString type, instance;
    QList<QPair<QString, QString>> ins, outs;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) return 0;
    // 执行块：盒内是 ST 文本，2 列（40 字符）读不下几行代码 —— 按 3 列登记，
    // 让内容宽的上限跟着放到 3 列（见 InsnBoxContentC）。框仍按内容收窄，
    // 代码短时不多占地方。
    if(which == ELEM_EXEC) return 3;
    // 梯级行摆法（RS 无 EN/ENO）只剩一个 BOOL 输出 Q（画成一段纯导线，没有框外
    // 小方块），不需要第 3 列：按 2 列登记，与其它单输出方块一致。以前强制 3 列
    // 会让框后到后继元件之间空出约 40 字符的导线（框体只有 ~10 字符宽）。
    // 插入刻线贴画出来的框缘（InsnBoxContentC），与登记列数无关。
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
    // 执行块的盒内 ST 预览：最长一行决定框宽（预览区左右各留 2 字符）
    int bodyC = 0;
    int capC = 2*POS_WIDTH - 4;
    if(which == ELEM_EXEC) {
        for(const QString &ln : LdExecPreviewLines(leaf))
            bodyC = qMax(bodyC, ln.size());
        capC = 3*POS_WIDTH - 4;   // 3 列登记（见 InsnBoxCols）
    }
    return qBound(8, qMax(qMax(type.size() + 6, lblRowC + 2), bodyC + 4), capC);
}

// 在拓扑中查 seek 之后是否还有串联后继（用于决定方块出线是否需要跳线、出线画到
// 后继引线起点还是只留一段装饰短线）。
// 返回 -1=未找到；0=找到且无后继；1=有后继。
// hasTail = "本节点所在容器之外还有后续元件"。必须逐层传下去并计入判定：
// 并联分支的不是"查完就走"，喂养并联的方块正是并联的**最后一名成员** —— 它在
// 并联内确实没有后继，但并联本身在梯级里还接着别的元件。漏掉 hasTail，方块的
// 出线就退化成 1.6 字符的装饰短线（DrawLineNoSpan，不登记走线），后继元件看着
// 是断的（用户："这个 Q 连不到线 / 我添加一个指令，这里是断开的"）。
static int StCallFindSuccessor(int which, void *elem, ElemLeaf *seek, bool hasTail)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        for(int i = 0; i < s->count; i++) {
            // 本成员之后还有兄弟（i+1<count）或本层之外还有尾（hasTail），
            // 对更深的查找而言都是"容器之外还有后续"
            const bool tail = hasTail || (i + 1 < s->count);
            int r = StCallFindSuccessor(s->contents[i].which, s->contents[i].d.any,
                                        seek, tail);
            if(r >= 0) {
                if(r == 1) return 1;
                return tail ? 1 : 0;
            }
        }
        return -1;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
        const bool isFeed = (IsParallelFeedMode(p) != FALSEQ);
        for(int i = 0; i < p->count; i++) {
            // 喂养并联：腿成员(i < count-1)后面接末位方块，算有后继；
            // 普通并联：各成员是并行"或"支路，彼此并非前后串联，只继承本块之外的 hasTail。
            const bool tail = hasTail || (isFeed && i + 1 < p->count);
            int r = StCallFindSuccessor(p->contents[i].which, p->contents[i].d.any,
                                        seek, tail);
            if(r >= 0) {
                if(r == 1) return 1;
                return tail ? 1 : 0;
            }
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
    if(simo == nullptr) return QString();
    const bool sim = _control->IsSimulate();
    if(!sim) {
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

// F5 (CODESYS BoxTreePainter.cs:946-954): worst-case monitor text per variable
// type -- the chip and the out-of-box squares reserve *that* width instead of
// re-flowing as the value changes online. Type comes from the IO/variable
// declaration table; the reservation is measured with the **same** font metrics
// the chip uses (see LdChipReservePx for why chars*FONT_WIDTH was wrong).
// 前向声明：通道让位（InsnBoxLeftEdgeC）与落笔侧芯片预留都要用它，定义在
// InsnBoxPhysWidth 之后。
static QString LdWorstChipSample(Circuit *cir, const QString &name);
static qreal LdChipReservePx(const QFontMetrics &fm, Circuit *cir, const QString &name);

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
void DrawWidget::DrawLineNoSpan(PainterPtr Hcr, qreal sx, qreal sy, qreal dx, qreal dy)
{
    const qreal x0 = sx * FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
    const qreal y0 = sy * FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
    const qreal x1 = dx * FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
    const qreal y1 = dy * FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
    // A-2: the stub rides the same wire width tier as the registered strokes.
    StrokeWireLine(Hcr, QLineF(x0, y0, x1, y1));
}

//-----------------------------------------------------------------------------
// 指令盒框左缘（字符列）：cx+1 起步（列内留 1 字符走线）；有未喂养的输入实参
// 时，实参方块画在框左缘外，需要一条"左侧障碍 → 框缘"的通道，框左缘按需要
// 右移让位。喂养模式的分支收线（DrawElement 喂养并联分支）必须与 DrawInsnBox
// 共用这条算式：收线若止于移位前的老框缘，支路看起来就是"差一截没进框"
//（boxCx 只含分支宽度，不含这段移位；trace 实测过 5 字符的错位）。
// 框缘只取决于本方块自己的起始列与实参宽度，与绘制先后无关（批BT：以前这里
// 还挂着一条"必须与 DrawInsnBox 同一渲染时序"的滚动状态，已删）。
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
    // 通道左壁 = 本列起点之前的那个字符处（前一元素的列末字符 + 4px）。以前取
    // "上一个方块的右缘"这个绘制时滚动的状态，结果随绘制顺序/裁剪而变；可变列宽
    // 下方块宽度由梯级量宽阶段决定、画的时候必须得到同一个值，所以改成只取决于
    // 本方块自己的起点（前一元素总是止于 cx-1 字符，两者等价）。
    qreal argWall = (cx + 1.0)*FONT_WIDTH + X_PADDING + FONT_WIDTH/2
                    - (2*FONT_WIDTH - 4);
    if(argWallOut) *argWallOut = argWall;
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
    const QFontMetrics fmw(Hcr->font());
    qreal widest = 0;
    for(int k = 1; k < ins.size(); k++) {
        // 支路喂着的引脚不画自己的实参方块（接线已画成进框的分支线），宽度也
        // 不为它让位 —— 喂没喂看模型结构，不看实参名是不是 $wf_ 开头
        if(_control->GetCircuit()->BoxPinIsFed(leaf, k, ins[k].first) != FALSEQ)
            continue;
        // empty argument draws a "???" placeholder square (same rule as DrawInsnBox on the draw side):
        // reservation and placement must agree here, or placeholder squares are mis-measured as too wide
        // and squeezed into the box
        const QString argText = UnnamedOperandText(ins[k].second);
        qreal argW = qBound<qreal>(argSqMinW,
                                   fmw.horizontalAdvance(argText) + 10,
                                   chanMaxW);
        // 值芯片通道：不论当前是否在线（仿真/监视）都按**最坏值宽**预留 —— 与
        // 落笔侧（DrawInsnBox 的 F5 预留）**同一把尺**（同一个字体度量函数）。以前这里
        // 只在 vals 时加宽：编辑态通道窄、监控态通道宽，一进仿真整条梯级的方块右移
        //（用户实测："左边 RS 和非监控状态相比往右移动了，导致线都插入 Q 里面了"）。
        // 第二版仍用"字符数 × 格宽"当尺，比芯片实际需求小一半，所以三态宽度还是不同步
        //（判据实测一枚输出方块 36 → 58 → 75）；改成量最坏样本串的本宽。
        if(LdIsVariableOperand(ins[k].second)) {
            const qreal reservePx = LdChipReservePx(fmw, _control->GetCircuit(),
                                                    ins[k].second);
            argW += INSN_ARG_CHIP_GAP +
                    qMin<qreal>(INSN_ARG_CHIP_MAX_W,
                                qMax<qreal>(argSqMinW, reservePx));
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
// 行距常量 INSN_PIN_PITCH 已前移到文件头（FEED_LEG_COL 旁），CountHeightOfElement
// 的车道行分配也要用它。

//-----------------------------------------------------------------------------
// 顶层指令盒的物理宽度（字符）。登记宽 InsnBoxCols*POS_WIDTH 是按"最坏情况"
// 留的（框外实参通道 + 框 + 出线 + 框外值方块），框按内容收窄后这些空当在画面上
// 就是一大截导线。顶层方块（梯级串联链上的）改按它实际要的宽度推进 cx：
//   框左缘让位（InsnBoxLeftEdgeC，含框外实参方块）
// + 框内容宽（InsnBoxContentC）+ 1
// + 出线头（INSN_OUT_LEAD+0.4，仅有 BOOL 输出时）或框外值方块（取大者）
// + 1 字符导线接后继。
// 夹到 [POS_WIDTH+1, 登记宽]：不会比登记宽更宽，也不至于窄过一格。
// 登记的逻辑列数（显示矩阵里占几格）不变，命中/插入/并联对齐的逻辑照旧，只是
// 格 ↔ 像素换算过梯级的可变列宽表（Circuit::ColPhys）。
// 值方块宽度按文本静态估算（不含监视值），避免布局随监视态跳动；监视态的值芯片
// 比估算宽时落进后继元件前面的导线区（≥1 字符 + 方块自带的空隙）。
// 与是否被视口裁剪无关（决定后继元件的位置）。
//-----------------------------------------------------------------------------
int DrawWidget::InsnBoxPhysWidth(PainterPtr Hcr, int which, ElemLeaf *leaf,
                                 int cx, int cols)
{
    const int regW = cols*POS_WIDTH;
    QString type, instance;
    QList<QPair<QString, QString>> ins, outs;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) return regW;

    const qreal leftC = InsnBoxLeftEdgeC(Hcr, which, leaf, cx);
    const int contentC = InsnBoxContentC(which, leaf);
    const qreal boxRightRel = (leftC - cx) + contentC + 1.0;   // 框右缘相对 cx

    const bool hasRungOut = (BoxHasBoolOutput(which, leaf) != FALSEQ);
    const int outConnRow = (which == ELEM_ST_CALL)
        ? StCallOutConnRow(leaf->d.stCall, outs) : 0;
    qreal trail = hasRungOut ? (INSN_OUT_LEAD + 0.4) : 0.5;
    for(int i = 0; i < outs.size(); i++) {
        if(i == outConnRow && hasRungOut) continue;   // 连接行只画一段导线
        if(i == 0 && !hasRungOut) continue;           // 去 ENO 后的空行不画
        const qreal nameW = outs[i].second.size()*FONT_WIDTH;
        // 编辑态：方块宽 = 文本 + 10（26..120）；监视态：值芯片(≥26) + 名字并列
        const qreal px = qMax(qBound<qreal>(26.0, nameW + 10.0, 120.0), 50.0 + nameW);
        trail = qMax(trail, INSN_OUT_LEAD + px/FONT_WIDTH + 0.5);
    }
    const int w = static_cast<int>(std::ceil(boxRightRel + trail + 1.0));
    return qBound(POS_WIDTH + 1, w, regW);
}

// F5 (CODESYS BoxTreePainter.cs:946-954)：值芯片与框外方块按**该变量类型的最坏显示值**
// 预留宽度，在线值再怎么变都不重排。
// 关键在最坏值**怎么量**：以前是"字符数 × FONT_WIDTH"，而芯片落笔用的是
// `QFontMetrics::horizontalAdvance(当前值)` —— 两个尺子不是同一把（芯片字体一字符
// 实测 ~13px，FONT_WIDTH 是格宽 8px），预留永远小于实际需求，值一长就顶开方块：
// 判据实测同一枚输出方块 36 → 58 → 75（编辑 / "1" / "12345"），一进在线就回流。
// 现在两侧都用**同一把尺**量一个最坏样本串（`fm.horizontalAdvance(sample) + 10`），
// 需求不可能超过自己所属的最坏样本 ⇒ 三态同宽。
static QString LdWorstChipSample(Circuit *cir, const QString &name)
{
    if(cir == nullptr || cir->Plc() == nullptr) return "-32768";
    PlcProgram *plc = cir->Plc();
    for(int i = 0; i < plc->io.count; i++) {
        if(name.compare(QString::fromUtf8(plc->io.assignment[i].name),
                        Qt::CaseInsensitive) == 0) {
            switch(plc->io.assignment[i].type) {
                case IO_TYPE_DIG_INPUT: case IO_TYPE_DIG_OUTPUT:
                case IO_TYPE_PENDING: case IO_TYPE_INTERNAL_RELAY:
                case IO_TYPE_VARIABLE_BIT:
                    return "FALSE";  // 值芯片按 DescribeForIoList 出 TRUE/FALSE 文本，
                                     // 不是 0/1 —— 按 1 预留会让芯片宽出通道
                case IO_TYPE_TON: case IO_TYPE_TOF: case IO_TYPE_RTO:
                    return "T#12d23h59m59s";   // 时间族最坏形态
                case IO_TYPE_COUNTER:
                    return "65535";  // 16-bit count
                default:
                    return "-32768";  // INT16 最坏
            }
        }
    }
    return "-32768";
}

// 预留像素宽：与芯片/方块落笔同一字体、同一 "+10" 内边距
static qreal LdChipReservePx(const QFontMetrics &fm, Circuit *cir, const QString &name)
{
    return fm.horizontalAdvance(LdWorstChipSample(cir, name)) + 10;
}

void DrawWidget::DrawInsnBox(PainterPtr Hcr, int cx, int cy, int which, ElemLeaf *leaf,
    BOOL poweredBefore, BOOL poweredAfter, int physW)
{
    // 本方块占位的物理右缘（格末字符，px）。既是视口裁剪的判定边，也是"上一方块
    // 右缘"的登记值：顶层方块的物理宽度决定后继元件的位置，后继方块的实参通道
    // 让位又取决于这个值 —— 所以它必须与是否被裁剪无关（两条路径同一算式）。
    const qreal cellEndPx = (cx + physW - 1.0)*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
    // 「去掉 EN/ENO 后首个 BOOL 引脚顶上梯级行」的方块（RS 无 EN/ENO，见
    // ldmicro.h 的 BoxFirstPinOnRung）：行 0 就是 SET/Q 那一行，类型名改画到
    // 框体上方。
    const bool rungRow = (BoxFirstPinOnRung(which, leaf) != FALSEQ);
    // 拉长喂养方块（CODESYS 引脚贴来线行）：引脚显示行覆盖表由喂养并联落笔端
    // 写入，本函数与下面的三个消费点共用（裁剪判定 / 盒底 / 逐引脚行）。
    int pinRowMax = 0;
    for(int k = 0; k < m_feedStretchN; k++)
        if(m_feedStretchVal[k] > pinRowMax) pinRowMax = m_feedStretchVal[k];
    // 视口裁剪：方块本体连同框外实参通道都在落笔范围外就整块跳过（引脚表/实参
    // 文本的拼装也不做）。仍按同一坐标登记"上一方块右缘"，否则同一梯级后继
    // 元件的实参避让会跑偏。
    if(m_cullActive) {
        const qreal boxRight = cellEndPx;
        const int rows = InsnBoxRows(which, leaf);
        // 判定矩形必须罩住方块的**真实**占位：框体高 rows*POS_HEIGHT 个字符行，
        // 上方留出实例名、行 0 文字，下方留出行尾的输出/实参方块。旧写法按
        // (rows+2) 个字符行算，行数一多下半截就落在判定之外 —— 分幅重绘（滚动、
        // 局部暴露）只压到那半截时方块被整块跳过，该带只剩背景色，看起来就是
        // "方块只画了一半"。拉长的喂养方块还要罩住"最低引脚行"以下的拉伸段。
        // 梯级行摆法的 RS 实例名在 cy−2（比常态实例名再高一行），上缘按 3 行留。
        const qreal topPx = cy*FONT_HEIGHT + Y_PADDING -
                            (rungRow ? 3 : 2)*FONT_HEIGHT;
        qreal botChar = rows*POS_HEIGHT + 1.0;
        if(pinRowMax + 2.0 > botChar)   // pinRowMax 已是字符行（见 m_feedStretch*）
            botChar = pinRowMax + 2.0;
        const qreal botPx = (cy + botChar)*FONT_HEIGHT + Y_PADDING;
        const QRectF guess(cx*FONT_WIDTH + X_PADDING - 260.0, topPx,
                           boxRight - (cx*FONT_WIDTH + X_PADDING - 260.0) + 160.0,
                           botPx - topPx);
        if(!m_cullRect.intersects(guess.toAlignedRect())) {
            m_boxInsRightPx = -1.0;   // 视口外整块跳过：没有画出来的出线端可贴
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
    // 执行块：盒内 ST 预览（每行一个字符行，见 LdExecPreviewLines）。行数与
    // InsnBoxRows / InsnBoxContentC 同源 —— 框高、登记行高、插入标记不能各算一份。
    const QStringList execLines = (which == ELEM_EXEC) ? LdExecPreviewLines(leaf)
                                                       : QStringList();
    const int execRows = execLines.size();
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
    qreal rightC = cx + physW - 1.0;            // 框右缘（随后按内容收窄）

    // ---- 输入操作数方块的进线通道 ----
    // 框左缘让位算式在 InsnBoxLeftEdgeC（喂养模式的分支收线同源共用）。
    // argSqMinW/argWall 后段放置实参方块还要用：argSqMinW 保持同值常量，
    // argWall 由 helper 回传（与预留通道用同一个数）。
    const qreal argSqMinW = 26;
    qreal argWall = X_PADDING - FONT_WIDTH + 9;
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);   // 原路径字体状态：保持
    // 文字单元的就地编辑框要跟盒内文字同字体（子控件不在绘制路径上，抄一份）
    m_textCellFont = Hcr->font();
    leftC = InsnBoxLeftEdgeC(Hcr, which, leaf, cx, &argWall);

    // 盒宽按内容收（CODESYS 紧凑式）：算式抽在 InsnBoxContentC（插入标记/
    // 拖动引导线贴**画出来的**框缘时同源共用）。行 0 的输出映射变量画框外
    // 小方块，不占框内宽；登记宽（InsnBoxCols×POS_WIDTH，含框外实参/值方
    // 块与后继避让的预留）不变 —— 收窄让出的部分由出线/后继走线补上，梯级
    // 占位、命中登记与插入刻线照旧。
    const int contentC = InsnBoxContentC(which, leaf);
    rightC = leftC + contentC + 1.0;            // 框右缘收到内容宽（登记宽不变）

    qreal topC = cy + 0.2;   // 框顶略高于首行文字（伸入上方梯级间隙，CODESYS 式）
    // 梯级行摆法且有实例名（RS）：类型名行 cy−1 整行落在框内（CODESYS 参考图里
    // 框内顶行是加粗的 RS、SET/Q1 在其下），框顶再上抬一整行把它包进来
    if(rungRow && instRows) topC = cy - 0.8;
    // 盒底贴住最低引脚：常规方块 = 末引脚文字行 + 1 行走线 + 0.8 行余量（余量与
    // 旧版相同，行距从 POS_HEIGHT 收到 INSN_PIN_PITCH，盒体随之变矮 —— CODESYS
    // 式紧凑）；拉长的喂养方块 = 最低的**来线行**（引脚被重排到车道行，见
    // m_feedStretch*）—— CODESYS 的框高就是引脚组外接框高度（BoxTreePainter
    // :4267-4288），引脚被来线顶到哪儿、框就长到哪儿。
    const int botPinRowC = (pinRowMax > (pinRows - 1)*INSN_PIN_PITCH)
        ? pinRowMax : (pinRows - 1)*INSN_PIN_PITCH;
    qreal botC = cy + botPinRowC + 1.8;
    // 执行块：盒底再向下让出预览区（每行一个字符行，末行下留 0.8 行余量，
    // 与引脚区的余量同口径）
    if(execRows > 0) botC += execRows;
    // 框缘用与 DrawLineF 相同的字符→像素映射（+FONT_WIDTH/2、-FONT_HEIGHT/4），
    // 保证引脚走线端点与框缘精确相接，不穿过边框
    QRectF box(leftC*FONT_WIDTH + X_PADDING + FONT_WIDTH/2,
               topC*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4,
               (rightC - leftC)*FONT_WIDTH, (botC - topC)*FONT_HEIGHT);
    // 框外输出/变量方块的最右缘：插入点刻线（右）取它和框右缘中更靠右者，
    // 免得刻线落在框外的输出方块里
    qreal outRightMax = box.right();
    // 拉长的喂养方块：整框登记像素命中矩形 —— 拉伸段落在常规登记行之外，点
    // 框体要能选中/双击编辑方块本人（反查走 FedBoxBodyAt，两个调用点在
    // mousePressEvent 的空白兜底与 mouseDoubleClickEvent 的兜底里）。同一帧
    // 再抄一份引脚显示行映射（G6 拖拽在落笔之后的鼠标事件里要反查）。
    if(pinRowMax > (pinRows - 1)*INSN_PIN_PITCH) {
        m_fedBoxBody.push_back(std::make_pair(box, leaf));
        FeedBoxRows rows;
        rows.box = leaf;
        rows.n = qMin(m_feedStretchN, LD_FEED_MAX_LEGS);
        for(int k = 0; k < rows.n; k++) {
            rows.idx[k] = m_feedStretchIdx[k];
            rows.val[k] = m_feedStretchVal[k];
        }
        m_feedBoxRows.push_back(rows);
    }

    QColor fill(HighlightColours.boxFill);      // 方块体填充（随主题）
    QColor border(HighlightColours.boxBorder);
    ColorReferanceQ wireCol = HighlightColours.def;
    ColorReferanceQ wireColOut = HighlightColours.def;
    // 注意这里用 LiveView 而不是本函数的 sim：sim 同时是"不画选中态/EN 芯片
    // 取 TRUE|FALSE 字面量"的门控，而方块的能量线在本地仿真与在线监视下都该
    // 按得电着色（监视态的字面量走快照文本，见上面 vals 的判据）。
    if(LiveView()) {
        wireCol = poweredBefore ? HighlightColours.simOn : HighlightColours.simOff;
        // 出线（输出连接行）取方块**自己的输出值**：CODESYS 里方块输出连接段
        // 挂的是输出在线值（BoxTreePainter VisitBox 之后 _onlinePredecessor =
        // 输出值），不是入口能量。取入口会把"Q 递给下一级"的那段画成上游色 ——
        // 与喂养收线（按 legPow = 输出值着色）在两段接缝处对不上，用户看到的
        // 就是"左半截灰、右半截蓝"的断色线（"这里没有得电为什么是蓝色的"）。
        wireColOut = poweredAfter ? HighlightColours.simOn : HighlightColours.simOff;
    }
    // F1（CODESYS NWLEditor.cs:13201-13218）：EN 引脚为假的方块处于"未使能"态，
    // 盒内引脚名/实参文本改用失活灰 —— 与能量线同门控（LiveView：本地仿真与在线
    // 监视都算）；行 0（EN/ENO）保持常态色，CODESYS 里 EN/ENO 也不灰。
    const bool enInactive = (LiveView() && !poweredBefore
                             && BoxEnPinIsGate(which, leaf) != FALSEQ);

    constexpr qreal kBoxRadius = 6.0;
    constexpr qreal kArgRadius = 4.0;
    {
        QPainterPath boxPath;
        boxPath.addRoundedRect(box, kBoxRadius, kBoxRadius);
        Hcr->save();
        Hcr->setRenderHint(QPainter::Antialiasing, true);
        // 指令盒标题底带与 1px 分隔线：区分类型名标题区与下方引脚区（裁剪到圆角路径内，顶角贴合外框）
        const qreal hdrH = (rungRow && instRows) ? 19.0 : (!rungRow ? 23.0 : 0.0);
        if(hdrH > 0.0 && box.height() >= hdrH + 10.0) {
            const bool darkBox = fill.lightness() < 128;
            const QColor hdrBg = darkBox ? fill.lighter(122) : fill.darker(108);
            const qreal sepY = box.top() + hdrH + 0.6;
            Hcr->save();
            Hcr->setClipPath(boxPath);
            Hcr->fillRect(QRectF(box.left(), box.top(), box.width(), sepY - box.top()), hdrBg);
            Hcr->fillRect(QRectF(box.left(), sepY, box.width(), box.bottom() - sepY), fill);
            QColor sepCol(border);
            sepCol.setAlpha(120);
            Hcr->setPen(QPen(sepCol, 1.0));
            Hcr->drawLine(QPointF(box.left() + 0.6, sepY),
                          QPointF(box.right() - 0.6, sepY));
            Hcr->restore();
        } else {
            Hcr->fillPath(boxPath, fill);
        }
        QPen pen(border);
        pen.setWidthF(1.2);
        Hcr->setPen(pen);
        Hcr->setBrush(Qt::NoBrush);
        Hcr->drawPath(boxPath);
        Hcr->restore();
    }
    // 选中：叠一层和走线选中完全相同的半透明底 + selected 色 1px 描边，
    // 不再单独换底色/描边色，免得方块和触点两套选中长相
    if(selected)
        DrawSelectedBand(Hcr, box, kBoxRadius);

    auto textOut = [&](int charRow, const QString &s, const ColorReferanceQ &col, bool bold,
                       Qt::AlignmentFlag align, qreal maxW, int dy = 0,
                       qreal leftXOff = 0, QRectF *outRect = nullptr) {
        if(outRect) *outRect = QRectF();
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
        // 画出来的字面矩形（CODESYS NWLTextCell 的命中/编辑框定位都要它：
        // cell 的命中区就是"文字画在哪儿"，不是"登记格在哪儿"）
        if(outRect)
            *outRect = QRectF(x, baseY - fm.ascent(), w, fm.height());
        if(t != s)   // 被省略号截断 → 登记悬浮提示，hover 可看完整值
            NoteTip(QRectF(x, baseY - fm.ascent(), w, fm.height()), s);
    };

    // ---- CODESYS NWLTextCell：画布文字单元的登记 ----
    // 与绘制同源：单元命中区就是"文字画在哪儿"+ 它那格实参方块，登记在这里、
    // 提交走 MainControl::BoxEditTextAt → Circuit::EditBoxText，能不能编由
    // ldmicro.h 的 BoxTextCellEditable 一处说了算（登记/命中/写回同一份判据）。
    auto noteTextCell = [&](const QRectF &r, int kind, int idx,
                            const QString &formal, const QString &text,
                            const QRectF &hit = QRectF()) {
        if(r.isEmpty()) return;
        if(BoxTextCellEditable(which, leaf, kind, idx) != TRUEQ) return;
        m_textCells.push_back(TextCellHit{r, hit.isEmpty() ? r : hit,
                                          leaf, kind, idx, formal, text});
    };
    // 框体上方那行（实例名 / 梯级行摆法的类型名）的竖直带：字号外扩一点，
    // 免得只有贴着一行字才点得中
    auto aboveBand = [](const QRectF &textRect) {
        return QRectF(textRect.left() - 2, textRect.top() - 3,
                      textRect.width() + 4, textRect.height() + 6);
    };
    // 上方整行单元（框宽）：CODESYS 里实例名/类型名单元的宽 = 整个框宽
    // （BoxTreePainter :4269-4272），编辑面板因此从框右缘探出去 —— 命中区跟
    // 着按框宽给，别只给字面宽，否则那一行的左右两半点了没反应。
    // 贴身命中区另记字面本身（第三个参数 tr）：密集版面（并联腿、贴得很近的
    // 两级方块）下这条整框宽的名带会压到下一级方块的实参方块上，反查要先认
    // "点着的就是画着的那一个"（见 TextCellHit::h）
    auto aboveRowCell = [&](const QRectF &textRect) {
        return aboveBand(textRect).united(
            QRectF(box.left(), textRect.top() - 3, box.width(), textRect.height() + 6));
    };

    if(instRows) {
        // 实例名显示在框正上方（CODESYS 功能块样式，位于梯级间隙内）。
        // 梯级行摆法（RS 无 EN/ENO）时类型名也占着框体上方那行，实例名再上移
        // 一行（与用户给的 CODESYS 参考图逐格一致：实例名 → 框体上抬包住加粗
        // 的 RS → SET/Q1 …）。dy=-8 与常态实例名同款，字底与框缘留出间隙。
        QRectF tr;
        textOut(cy - (rungRow ? 2 : 1), instance, HighlightColours.rungNum, false,
                Qt::AlignCenter, box.width() - 8, -8, 0, &tr);
        if(!tr.isEmpty())
            noteTextCell(aboveRowCell(tr), 1, -1, QString(), instance, tr);
    }
    // 类型名加粗居中，与首行输入/输出引脚同行；梯级行摆法的方块行 0 已经是
    // SET/Q 本体，类型名画在框体正上方那行（有实例名时该行落进上抬的框体里，
    // 即 CODESYS 参考图里框内顶行的加粗 RS；此时文字不再上浮——上浮会顶出
    // 框缘——框内与 SET 行紧挨着堆叠）
    if(rungRow) {
        QRectF tr;
        textOut(cy - 1, type, HighlightColours.def, true, Qt::AlignCenter,
                box.width() - 8, instRows ? 0 : -8, 0, &tr);
        if(!tr.isEmpty())
            noteTextCell(aboveRowCell(tr), 0, -1, QString(), type, tr);
    } else {
        textOut(cy, type, HighlightColours.def, true, Qt::AlignCenter,
                box.width() - 16);
        // 类型名单元：行 0 整格（CODESYS BoxTreePainter :4148-4159 的 cellType
        // 宽 = 整框 −3，于是 "…" 落在框右上角）。行 0 的 EN/ENO 引脚名不是单元
        // （那行是梯级连接行），所以这一格没有争用
        const qreal wireY0 = cy*FONT_HEIGHT + Y_PADDING + FONT_HEIGHT - FONT_HEIGHT/4;
        noteTextCell(QRectF(box.left() + 2, wireY0 - 13,
                            qMax<qreal>(0, box.right() - 2 - box.left() - 2), 26),
                     0, -1, QString(), type);
    }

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

    // Output connection pin row (CODESYS: Set Output Connection / Ctrl+W): the
    // output pin on this row is the power this box hands to the next stage.
    // Default (empty outPin) = first output pin = row 0. The row is computed from
    // the same pin table (ldmicro.h StCallOutConnRow, shared with codegen); a
    // non-ST_CALL box has only one output-connection notion (row 0), always 0.
    const int outConnRow = (which == ELEM_ST_CALL)
        ? StCallOutConnRow(leaf->d.stCall, outs) : 0;
    // Does this box have any BOOL output pin -- i.e. should a power wire be drawn
    // out of it. A box with no BOOL output draws no outgoing wire: once EN/ENO is
    // removed the ENO row vanishes and math/compare/MOVE/RANGE/LUT/RES are left
    // with only numeric pins (ENO *was* their power wire). The predicate lives in
    // exactly one place: ldmicro.h BoxHasBoolOutput.
    const bool hasRungOut = (BoxHasBoolOutput(which, leaf) != FALSEQ);

    for(int i = 0; i < pinRows; i++) {
        // 首引脚行与梯级贯穿线同行（cy+1），能量线直连进框，无需跳线；
        // 引脚行距 INSN_PIN_PITCH（紧凑盒），wireRow = textRow+1 使行走线
        // 始终落在文字行下方 1 行 —— 行 0 仍是 cy+1，与相邻元件导线同面。
        // 拉长的喂养方块：被腿喂着的引脚行改画到它的**来线车道行**（引脚名/
        // 走线/实参方块/命中登记全部跟着走，见 m_feedStretch*），于是支路收线
        // 水平段与这条引线同 y 直插，框缘不再落竖直跳线段。
        int dispRow = i*INSN_PIN_PITCH;   // 显示行（字符行）：标称 = 索引 × 行距
        for(int k = 0; k < m_feedStretchN; k++)
            if(m_feedStretchIdx[k] == i) { dispRow = m_feedStretchVal[k]; break; }
        int textRow = cy + dispRow;
        int wireRow = textRow + 1;
        BOOL first = (i == 0);

        QString inText, outText;
        QRectF inArgBox;          // 输入操作数方块（与输出侧预留方块对称）
        QRectF outArgBox;         // 本行输出操作数方块（供 NWLTextCell 精确对齐）
        qreal inNameXOff = 0;     // 框内方块占位后，引脚名让到方块右侧的偏移
        qreal outSqRight = box.right() - 2;   // 本行输出方块右缘（无方块 = 框右缘）
        if(i < ins.size()) {
            inText = ins[i].first;
            // 支路喂着的引脚（模型结构说了算）：接线已画成进框的分支线，引脚行
            // 只显示形参名，不再画输入方块 —— 判据不看实参名是不是 $wf_ 开头
            bool wfFeed =
                _control->GetCircuit()->BoxPinIsFed(leaf, i, ins[i].first)
                != FALSEQ;
            // 行 0 带能量入线（ST_CALL 映射行），实参留在框内；其余行的实参
            // 一律画进输入方块（与输出侧小方块左右对称），且方块始终排在引脚名
            // 前面——它就是从进线侧接进来的值。优先放框左缘外，放不下（贴左
            // 母线/被前一方块挡死）才改放框内；两处都放不下才回退纯文本
            const qreal sqMinW = argSqMinW, sqMaxW = 120, sqH = 26;
            const qreal sqTop = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 - sqH/2;
            // Unfed input pins (row > 0) always draw the argument square: empty arguments draw the "???"
            // placeholder (same rule as contacts/coils/RES, see UnnamedOperandText) -- without the placeholder
            // the row would show only the pin name, and feedable bit inputs would additionally show a dangling
            // lead sticking out of the box, reading as "a pin whose wire was deleted" instead of "a parameter
            // waiting to be filled".
            if(!wfFeed && i > 0) {
                UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                QFontMetrics fm(Hcr->font());
                const QString argText = UnnamedOperandText(ins[i].second);
                // 注意：want 是"想给方块多宽"，最小也要 sqMinW，否则 "1"、
                // "C1" 这类短操作数会被误判成放不下而挤进框内
                qreal want = fm.horizontalAdvance(argText) + 10;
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
                        inText += " := " + argText;
                    }
                }
            }
        }
        if(i < outs.size()) {
            outText = outs[i].first;
            // The mapped output on row 0 (RS's Q -> Y1 etc.) is no longer drawn
            // inside the box as "Y1 := Q": the output-connection row draws a plain
            // wire outside the frame and keeps only the pin name inside the box --
            // CODESYS style (see the row-0 power-wire block below).
        }
        // 行内左右文本互让：收宽后盒内只剩实际文本，各侧可用宽 = 盒内宽 −
        // 对侧文本宽（等宽字体 8px/字符）。仍按"盒宽一半"截会在收窄后过早
        // 截断单侧长文本（行 0 的 "值 := ENO" 映射、长形参名）
        // F1：EN 未使能时非能量行的引脚名/实参文本用失活灰（行 0 = EN/ENO 不灰）
        const ColorReferanceQ pinTextCol = (enInactive && !first)
            ? HighlightColours.simOff : HighlightColours.def;
        const int inPx = inText.size()*FONT_WIDTH;
        const int outPx = outText.size()*FONT_WIDTH;
        textOut(textRow, inText, pinTextCol, false, Qt::AlignLeft,
                box.width() - 12 - outPx - inNameXOff, 0, inNameXOff);
        textOut(textRow, outText, pinTextCol, false, Qt::AlignRight,
                box.width() - 12 - inPx);
        if(enInactive && !first && (!inText.isEmpty() || !outText.isEmpty()))
            ++LdDiagEnInactive;

        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        if(i < ins.size() && !first) {
            if(bitPinFeedable(i)) {
                // 可喂养的位输入：这条引线是"能选中、能加触点"的线（CODESYS 的
                // BOOL 参数引脚），所以画成登记在册的走线而不是纯装饰短线。
                // 被支路喂养的行不画这条引线：喂养收线自己一直画到框缘（见
                // DrawElement 的收线循环），再叠 22px 引线只会用**盒通道能量**
                // （wireCol = poweredBefore = 上游梯级电能）盖掉收线的真实颜色
                // ——用户实测："没有得电却亮了"：喂养线明明灰着，框缘前那截
                // 却蓝。CODESYS 里这段就是来线本身，没有独立引线。
                const bool fed = (i < ins.size()) &&
                                 _control->GetCircuit()->BoxPinIsFed(
                                     leaf, i, ins[i].first) != FALSEQ;
                if(!fed) {
                    const qreal yPx = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
                    const qreal xEdge = leftC*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
                    // 引线起点：实参方块的右缘（方块在框内时退回框缘左侧一点）
                    qreal xStart = (inArgBox.width() > 0) ? inArgBox.right()
                                                          : (xEdge - 22.0);
                    if(xEdge - xStart < 3.0) xStart = xEdge - 3.0;
                    StrokeWireLine(Hcr, QLineF(xStart, yPx, xEdge, yPx));
                    NotePinWire(yPx, xStart, xEdge, leaf, i);
                }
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
            Hcr->save();
            Hcr->setRenderHint(QPainter::Antialiasing, true);
            QPen sqPen(border);
            sqPen.setWidthF(selected ? 1.6 : 1.0);
            Hcr->setPen(sqPen);
            Hcr->setBrush(box.contains(inArgBox.center()) ? QBrush(fill)
                                 : QBrush(LiveView() ? HighlightColours.simBg
                                                     : HighlightColours.bg));
            Hcr->drawRoundedRect(inArgBox, kArgRadius, kArgRadius);
            Hcr->restore();
            Hcr->setBrush(Qt::NoBrush);
            UiPort::SelectObjectQ(Hcr, FixedWidthFont);
            QFontMetrics fm(Hcr->font());
            Hcr->setPen(QPen(pinTextCol));
            QString full = ins[i].second;   // raw argument: the watch/chip criteria read this one
            // squares draw the placeholder rule (empty -> "???"); model and edit panel still hold the empty string
            const QString disp = UnnamedOperandText(full);
            QString t = fm.elidedText(disp, Qt::ElideRight,
                                      static_cast<int>(inArgBox.width() - 8));
            qreal tx = inArgBox.right() - 4 - fm.horizontalAdvance(t);
            qreal baseY = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 + 5;
            Hcr->drawText(QPointF(tx, baseY), t);
            if(t != disp)
                NoteTip(QRectF(tx, baseY - fm.ascent(),
                               fm.horizontalAdvance(t), fm.height()), disp);
            // 登记双击命中表：这些实参方块画在显示矩阵登记格之外
            m_argBoxes.push_back(std::make_pair(inArgBox, leaf));
            // 可喂养位输入的实参方块同时进"引脚引线"命中表：点它＝点它那根线
            //（双击进编辑仍走上面的 ArgBoxAt，两者在鼠标事件里分开处理）
            if(i > 0 && bitPinFeedable(i) &&
               _control->GetCircuit()->BoxPinIsFed(leaf, i, ins[i].first)
                   == FALSEQ)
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
                    // F5 (CODESYS BoxTreePainter.cs:946-954): reserve the type's
                    // worst-case monitor text so the chip stops re-flowing as the
                    // value changes online (BOOL "FALSE", timers "T#..", words
                    // "-32768"). Cap wins. 预留与实际值用**同一把尺**（同一个
                    // QFontMetrics），否则"最坏值"反而比当前值窄 —— 值一长就顶开方块。
                    {
                        const qreal reservePx =
                            LdChipReservePx(fmq, _control->GetCircuit(), full);
                        chipW = qMin<qreal>(INSN_ARG_CHIP_MAX_W,
                            qMax<qreal>(chipW, reservePx));
                    }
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
        if(i == outConnRow && hasRungOut) {
            // The power wire on the output-connection row (only drawn when this
            // box has a BOOL output at all: see hasRungOut above). The row defaults
            // to 0 (the first BOOL output; for any non-ST_CALL box the first BOOL
            // output is always on row 0); CODESYS' Set Output Connection can move
            // it to another output pin for ST_CALL (see ldmicro.h StCallOutConnRow).
            BOOL hasSuccessor = FALSEQ;
            auto plc = _control->GetProg();
            for(int ri = 0; ri < plc->numRungs && !hasSuccessor; ri++)
                hasSuccessor = (StCallFindSuccessor(ELEM_SERIES_SUBCKT,
                    plc->rungs[ri], leaf, false) == 1);
            // The output-connection pin draws only a wire segment, with no variable
            // name on the canvas: Q1 of the CODESYS RS box is just a plain wire (see
            // reference drawing, rung 4), and boxes with arguments belong only to
            // data output pins (LastSN / Count / PushDone and the like). This spot
            // used to draw the mapped output variable as a small box outside the
            // frame -- identical to the input argument boxes, so it read like "a
            // parameter", contradicting "this row is the wire this box hands to the
            // next stage".
            // The variable name is now set/viewed in the property dialog: RS =
            // "Output Q:", ST_CALL = parameter mapping...; in monitor mode a live
            // value chip is still hung on this row (value only, no name).
            // Power wire: connect straight to the successor element's left lead
            // start (last char of the element cell, cx + boxCols*POS_WIDTH - 1);
            // it used to be drawn to cx + boxCols*POS_WIDTH, overshooting by one
            // char so it fell 8px short of the successor lead, pairing up the
            // junction diamonds.
            // With no successor (rung end) stop at a short stub of INSN_OUT_LEAD+0.4
            // chars (longer than the argument-side lead; pure decoration, no
            // registered endpoint).
            const qreal endC = hasSuccessor ? (cx + physW - 1.0)
                                            : (rightC + INSN_OUT_LEAD + 0.4);
            UiPort::SetTextColorQ(Hcr, wireColOut);
            if(hasSuccessor)
                DrawLineF(Hcr, rightC, wireRow, endC, wireRow);
            else
                DrawLineNoSpan(Hcr, rightC, wireRow, endC, wireRow);
            // When the output connection is moved to another pin row (Set Output
            // Connection) the wire leaves the frame on that row, then jumps
            // vertically back to the rung row at the element cell's last char to
            // meet the successor's lead -- the successor is always drawn on row 0,
            // without this jump the two segments would be off by one row. The jump
            // is not registered (same as the outgoing wire).
            if(hasSuccessor && i != 0)
                DrawLineF(Hcr, endC, wireRow, endC, cy + 1);
            // 能量出线这一行不画监视值芯片：这条线只是把能量递给下一级（后继
            // 元件/线圈），引脚上再挂一枚 TRUE/FALSE 是重复显示 —— 用户口径
            // "输出线就不要绘制"。与输出参数分开：右侧那些带实参的引脚
            // （ST_CALL 的 Run=Y0_1、定时器的 ET、计数器的 CV）照旧画方块/芯片，
            // 走下面 else if 那一支。
        } else if(i < outs.size() && !(i == 0 && !hasRungOut)) {
            // Data output pins (numeric outputs, plus any output other than the ENO
            // when EN is present). For a box with no BOOL output (hasRungOut false)
            // row 0 is just the empty row left after ENO was removed, and drawing it
            // would add a stray empty box -- skip the whole row; numeric outputs on
            // rows > 0 are drawn as before.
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
            // empty target = not filled yet: editable output targets (RS' Q, MOVE/math/LUT's OUT) draw the
            // "???" placeholder, same rule as input arguments/contacts/coils (see UnnamedOperandText); value
            // slots (timer/counter ET/CV) are not fillable at all -- their empty square stays as before.
            const QString disp =
                BoxTextField(which, leaf, 3, i) != nullptr
                    ? UnnamedOperandText(full) : full;
            qreal sqW = 26;
            if(!vtext.isEmpty()) {
                sqW = qMax(26.0, fm.horizontalAdvance(vtext) + 10.0);
                // F5 补齐（对侧 BoxTreePainter.cs:946-954 按类型最坏值预留）：输入侧
                // 早就预留了，输出侧漏了这半边 —— 在线期间值从 1 位变 5 位（如 -32768）
                // 时芯片变宽，把并列在右侧的变量名一起推走。
                // 尺子也必须与需求同一把：以前按"字符数 × 格宽"，比本行实际用的字体
                // 度量窄一半，所以"补了预留"还是照变宽（判据实测 58 vs 75）。
                // 范围要说清：这只补了"**在线期间**不随值变宽"，离线/在线版面不同
                // （离线名字画进方块、在线是芯片+名字并列）是另一件事，没在这里改。
                if(!full.isEmpty())
                    sqW = qMax(sqW, LdChipReservePx(fm, _control->GetCircuit(), full));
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
                if(!disp.isEmpty()) {
                    const qreal room = (cx + physW)*FONT_WIDTH
                                     + X_PADDING - sqL - 2;
                    sqW = qBound(26.0, fm.horizontalAdvance(disp) + 10.0,
                                 qMin(120.0, qMax(26.0, room)));
                }
                Hcr->save();
                Hcr->setRenderHint(QPainter::Antialiasing, true);
                QPen sqPen(border);
                sqPen.setWidthF(selected ? 1.6 : 1.0);
                Hcr->setPen(sqPen);
                Hcr->setBrush(LiveView() ? HighlightColours.simBg
                                         : HighlightColours.bg);
                Hcr->drawRoundedRect(QRectF(sqL, sqTop, sqW, 26), kArgRadius, kArgRadius);
                Hcr->restore();
                Hcr->setBrush(Qt::NoBrush);
                if(!disp.isEmpty()) {
                    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                    QString t = fm.elidedText(disp, Qt::ElideRight,
                                              static_cast<int>(sqW - 8));
                    qreal tx = sqL + sqW - 4 - fm.horizontalAdvance(t);
                    qreal baseY = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 + 5;
                    Hcr->setPen(QPen(HighlightColours.def));
                    Hcr->drawText(QPointF(tx, baseY), t);
                    if(t != disp)
                        NoteTip(QRectF(tx, baseY - fm.ascent(),
                                       fm.horizontalAdvance(t), fm.height()), disp);
                }
            }
            if(outRightMax < sqL + sqW) outRightMax = sqL + sqW;
            outSqRight = qMax(outSqRight, sqL + sqW);
            outArgBox = QRectF(sqL, sqTop, sqW, 26);
            // 登记双击命中表：输出方块同样在显示矩阵登记格之外
            m_argBoxes.push_back(std::make_pair(outArgBox, leaf));
        }
        // ---- CODESYS NWLTextCell：本引脚行的可编单元 ----
        // 行 0 不登记（梯级连接行：EN/ENO、IN/CU 那些是引脚**名**，CODESYS 里
        // 也是只读的 NWLUnselectableTextCell）；被喂养（$wf_ 支路/并联腿）的
        // 引脚不登记 —— 那条实参由结构说了算，就地改它会把支路和 mapping 拆散。
        // 输入/输出实参单元严格对齐各自的实参小框（inArgBox / outArgBox），
        // 不覆盖方块内部的形参名（IN / OUT 等），保证选中框与双击编辑框定位准确。
        {
            const qreal wireY = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
            const qreal halfX = box.center().x();
            if(i > 0 && i < ins.size() && !ins[i].first.isEmpty()) {
                const bool fed = _control->GetCircuit()->BoxPinIsFed(
                                     leaf, i, ins[i].first) != FALSEQ;
                if(!fed) {
                    if(inArgBox.width() > 0) {
                        noteTextCell(inArgBox, 2, i, ins[i].first, ins[i].second);
                    } else {
                        const qreal x0 = box.left() + 4 + ins[i].first.size()*FONT_WIDTH;
                        const qreal x1 = qMin(halfX - 2,
                                              x0 + (4 + ins[i].second.size())*FONT_WIDTH);
                        if(x1 > x0)
                            noteTextCell(QRectF(x0, wireY - 13, x1 - x0, 26),
                                         2, i, ins[i].first, ins[i].second);
                    }
                }
            }
            const bool outDrawn = (i < outs.size()) &&
                                  !(i == 0 && !hasRungOut) && i != outConnRow;
            if(i > 0 && outDrawn && !outs[i].first.isEmpty() && !outArgBox.isEmpty()) {
                noteTextCell(outArgBox, 3, i, outs[i].first, outs[i].second);
            }
        }
    }
    // 执行块的盒内 ST 预览：引脚行下方逐行左对齐。行距 1 个字符行（与框高同源），
    // 过长的行由 textOut 省略并挂悬浮提示；完整文本双击在对话框里改。
    for(int i = 0; i < execRows; i++)
        textOut(cy + botPinRowC + 2 + i, execLines[i], HighlightColours.def,
                false, Qt::AlignLeft, box.width() - 12);
    // 插入点刻线（右）要贴**画出来的**出线端，而不是登记格的右缘：框按内容收窄后，
    // 登记格右缘离框还有一大截空当，刻线画在那里就是"悬空"。
    m_boxInsRightPx = qMax(outRightMax,
        hasRungOut ? box.right() + (INSN_OUT_LEAD + 0.4)*FONT_WIDTH : box.right());

    // ---- F2/F3 (CODESYS NWLBoxCell DrawExtensibleInputParenthesis): the
    // "(-" brace beside the extensible rows, the fold toggle on the first
    // extra row and the "+" hot zone. Extras occupy the trailing input rows
    // (the pin table appends IN3..IN6, or one "[+n]" summary row when
    // folded). Buttons live on the box's right margin: the left channel is
    // owned by the out-of-box argument squares.
    if(BoxExtraInputCap(which) > 0) {
        const int cap = BoxExtraInputCap(which);
        const int nEx = qMin(leaf->d.math.extraCount, cap);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        QFontMetrics fmb(Hcr->font());
        auto rowMid = [&](int textRow) {
            return textRow*FONT_HEIGHT + Y_PADDING + FONT_HEIGHT + 1
                   - fmb.ascent()/2.0;
        };
        if(nEx > 0) {
            const int shown = leaf->d.math.extraFold ? 1 : nEx;
            const int firstExIdx = ins.size() - shown;
            if(firstExIdx >= 0) {
                // "(-" brace: a thin vertical line spanning the extra rows,
                // hooked towards the box edge at both ends (CODESYS bracket)
                const qreal bx = box.left() + 3.5;
                const int lastRow = cy + (firstExIdx + shown - 1)*INSN_PIN_PITCH;
                const qreal yTop = rowMid(cy + firstExIdx*INSN_PIN_PITCH) - 4.0;
                const qreal yBot = rowMid(lastRow) + 4.0;
                Hcr->setPen(QPen(HighlightColours.def, 1.2));
                Hcr->setBrush(Qt::NoBrush);
                const QPointF pts[3] = { QPointF(bx + 3.0, yTop),
                                         QPointF(bx, (yTop + yBot)/2.0),
                                         QPointF(bx + 3.0, yBot) };
                Hcr->drawPolyline(pts, 3);
                // hit rects: one per shown extra row (click = select for Del,
                // double-click = edit); folded = the summary row
                for(int k = 0; k < shown; k++) {
                    const int row = cy + (firstExIdx + k)*INSN_PIN_PITCH;
                    ExtraUiHit hit;
                    hit.r = QRectF(box.left(), rowMid(row) - 9.0,
                                   box.width(), 18.0);
                    hit.box = leaf;
                    hit.kind = 0;
                    hit.idx = leaf->d.math.extraFold ? -1 : k;
                    // 选中行描边（Del = 删该实参）：只描边不填底，不压行上的文字
                    if(hit.idx >= 0 && hit.box == m_extraSelBox &&
                       hit.idx == m_extraSelIdx) {
                        Hcr->save();
                        Hcr->setRenderHint(QPainter::Antialiasing, true);
                        Hcr->setPen(QPen(HighlightColours.selected, 1.0,
                                         Qt::DashLine));
                        Hcr->setBrush(Qt::NoBrush);
                        Hcr->drawRoundedRect(hit.r.adjusted(0.5, 0.5, -0.5, -0.5), 3.0, 3.0);
                        Hcr->restore();
                    }
                    m_extraUi.push_back(hit);
                }
                // fold toggle at the right margin of the FIRST extra row
                const qreal fy = rowMid(cy + firstExIdx*INSN_PIN_PITCH);
                QRectF fb(box.right() - 30.0, fy - 7.0, 14.0, 14.0);
                Hcr->save();
                Hcr->setRenderHint(QPainter::Antialiasing, true);
                Hcr->setPen(QPen(HighlightColours.def, 1.0));
                Hcr->drawRoundedRect(fb, 3.0, 3.0);
                Hcr->restore();
                Hcr->setPen(QPen(HighlightColours.def, 1.0));
                Hcr->drawText(fb, Qt::AlignCenter,
                              leaf->d.math.extraFold ? QStringLiteral("+")
                                                     : QStringLiteral("-"));
                ExtraUiHit hitF;
                hitF.r = fb; hitF.box = leaf; hitF.kind = 2; hitF.idx = -1;
                m_extraUi.push_back(hitF);
                // "+" add hot zone at the right margin of the LAST extra row
                const qreal py = rowMid(lastRow);
                QRectF pb(box.right() - 16.0, py - 7.0, 14.0, 14.0);
                Hcr->save();
                Hcr->setRenderHint(QPainter::Antialiasing, true);
                Hcr->setPen(QPen(HighlightColours.rungNum, 1.2));
                Hcr->drawRoundedRect(pb, 3.0, 3.0);
                Hcr->restore();
                Hcr->setPen(QPen(HighlightColours.rungNum, 1.2));
                Hcr->drawText(pb, Qt::AlignCenter, QStringLiteral("+"));
                ExtraUiHit hitP;
                hitP.r = pb; hitP.box = leaf; hitP.kind = 1; hitP.idx = -1;
                m_extraUi.push_back(hitP);
            }
        } else {
            // No extras yet: a lone "+" on the last input row (IN2) invites
            // the first one (CODESYS: the box is born extensible)
            const int in2Row = cy + (ins.size() - 1)*INSN_PIN_PITCH;
            const qreal py2 = rowMid(in2Row);
            QRectF pb2(box.right() - 16.0, py2 - 7.0, 14.0, 14.0);
            Hcr->save();
            Hcr->setRenderHint(QPainter::Antialiasing, true);
            Hcr->setPen(QPen(HighlightColours.rungNum, 1.2));
            Hcr->setBrush(Qt::NoBrush);
            Hcr->drawRoundedRect(pb2, 3.0, 3.0);
            Hcr->restore();
            Hcr->setPen(QPen(HighlightColours.rungNum, 1.2));
            Hcr->drawText(pb2, Qt::AlignCenter, QStringLiteral("+"));
            ExtraUiHit hitP2;
            hitP2.r = pb2; hitP2.box = leaf; hitP2.kind = 1; hitP2.idx = -1;
            m_extraUi.push_back(hitP2);
        }
    }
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

//-----------------------------------------------------------------------------
// P6a：显示矩阵登记的唯一实现 —— 原 DrawLeafBody 尾部的登记块整段搬到这里，
// 一字未改（越界/超宽检查、叶锚格、指令盒覆盖格、注释满行、喂养腿让格）。
//
// 两处调用：布局路径（CommitRungMatrix，落笔前按布局产物提交）与旧路径
// （DrawLeafBody，未迁移梯级/幽灵预览）。矩阵是命中/光标/插入/并联判断的真值表，
// "多处各写各的"正是 P6 要收的账 —— 现在只有一个产出点。
//-----------------------------------------------------------------------------
BOOL DrawWidget::RegisterLeafMatrix(int which, ElemLeaf *leaf, int gx, int gy, int cy0,
                                    int boxRows, int boxCols, int boxGxFirst,
                                    bool *legCellTakenOut)
{
    if(legCellTakenOut) *legCellTakenOut = false;
    if(DM_OUT_OF_BOUNDS(gx, gy)) {
        ReportRungTooWideOnce(gx, gy);
        return FALSEQ;
    }
    auto& DisplayMatrix=_control->GetCircuit()->GetDisplayMatrix();
    auto& DisplayMatrixWhich=_control->GetCircuit()->GetDisplayMatrixWhich();

    // 喂养腿的叶**只在像素整格落在这一格时**才登记进显示矩阵：
    //  - 引脚行距(2) 比矩阵元素行距(3) 细，一条 rung 行上腿的元件与主线自己的元件
    //    共格。登记上去，点这条 rung 走线时反查回来的就是下头那条腿的元件 —— 插入
    //    刻线按它画在的位置画，于是跑到下面那条腿上（用户："点击 Set 的线，插入点
    //    有可能还在下面"），插入目标也变成那条腿（"Set 不能插入 RS"）。
    //  - 所以：错拍（cy0 不是整格起点）就整格不写，这一格留给它真正的主人（主线
    //    元件 / 走线填充格）；撞上已有登记也照样不写（别把 X1 顶掉）。
    // 腿自己的命中、选中、锚定、双击编辑一概按 m_feedLegs 里画出来的几何走；登记
    // 格只在下面"补格"里给它一个行尾空位当把手（SelectElement/FindSelected 用）。
    const bool legLeaf = (m_feedLegRow >= 0);
    const bool legCellAligned = (cy0 % POS_HEIGHT) == 0;
    const bool legCellTaken = legLeaf &&
        (!legCellAligned || DisplayMatrix[gx][gy] != nullptr);
    if(legCellTakenOut) *legCellTakenOut = legCellTaken;

    if(!legCellTaken) {
        DisplayMatrix[gx][gy] = leaf;
        DisplayMatrixWhich[gx][gy] = which;
    }

    if(boxRows > 0) {
        // 指令方块占 InsnBoxCols 列（2 或 3）× boxRows 行：覆盖到的显示矩阵
        // 单元全部登记，供点选/光标/并联连线判断
        int gxBox = boxGxFirst;
        int gyBox = gy;
        for(int r = 0; r < boxRows; r++) {
            for(int cc = 0; cc < boxCols; cc++) {
                int gxx = gxBox + cc;
                int gyy = gyBox + r;
                if(gxx >= 0 && gxx < DISPLAY_MATRIX_X_SIZE &&
                   gyy >= 0 && gyy < DISPLAY_MATRIX_Y_SIZE) {
                    // 腿里的方块（喂养支路上再挂一个指令盒）同一条规矩：错拍不登记、
                    // 也不许顶掉主线元件（见上面 legCellAligned 的说明）
                    if(legLeaf && (!legCellAligned ||
                                   DisplayMatrix[gxx][gyy] != nullptr)) continue;
                    DisplayMatrix[gxx][gyy] = leaf;
                    DisplayMatrixWhich[gxx][gyy] = which;
                }
            }
        }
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
    }
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// P6a：布局路径的登记提交。每帧每梯级一遍（矩阵每帧整幅重建，缓存命中也得提交），
// 与落笔无先后依赖。有一格触发越界/超宽就整级标 bailed 让给旧路径：那次调用会撤销
// 编辑，矩阵不能一半来自布局、一半来自落笔。
//-----------------------------------------------------------------------------
bool DrawWidget::CommitRungMatrix(int rungIndex)
{
    if(rungIndex < 0 || rungIndex >= (int)m_rungLayouts.size()) return false;
    LdRungLayout &L = m_rungLayouts[rungIndex];
    if(L.bailed) return false;
    for(size_t k = 0; k < L.cells.size(); k++) {
        const LdCell &c = L.cells[k];
        // B-3: end-of-line pad cells (old DrawEndOfLine's fill loop). Register
        // before the element itself, in the same order the old path wrote them.
        if(c.padGx0 >= 0 && c.padGx1 > c.padGx0) {
            auto& DisplayMatrix = _control->GetCircuit()->GetDisplayMatrix();
            auto& DisplayMatrixWhich = _control->GetCircuit()->GetDisplayMatrixWhich();
            const int gyPad = c.cy/POS_HEIGHT;
            for(int gx = c.padGx0; gx < c.padGx1; gx++) {
                if(DM_OUT_OF_BOUNDS(gx, gyPad)) {
                    ReportRungTooWideOnce(gx, gyPad);
                    L.bailed = true;
                    return false;
                }
                DisplayMatrix[gx][gyPad] = _control->GetCircuit()->GetDisplayMatrixFiller();
                DisplayMatrixWhich[gx][gyPad] = ELEM_PADDING;
            }
        }
        if(c.gx < 0 || c.gy < 0) continue;   // 容器（并联/串联网）不进矩阵
        if(!RegisterLeafMatrix(c.which, c.leaf, c.gx, c.gy, c.cy,
                               c.boxRows, c.boxCols, c.boxGxFirst, nullptr)) {
            L.bailed = true;
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------------
// P6b：幽灵预览的登记表快照（全部 9 张 + 避让基准标量）。这些表在绘制期都是
// append-only，画完把长度截回原样就等于"幽灵没画过" —— 比逐个登记点加守卫可靠：
// 以后新增一张表，这里自动覆盖，不会因为忘加守卫而留下一个悬垂命中项。
// （m_rungHeaders 由整幅重建 assign()、幽灵不碰，记下来只是保持口径一致。）
//-----------------------------------------------------------------------------
DrawWidget::LdRegSizes DrawWidget::SaveRegSizes() const
{
    LdRegSizes s;
    s.wireSpans = m_wireSpans.size();
    s.wireSpansV = m_wireSpansV.size();
    s.feedLegs = m_feedLegs.size();
    s.pinArgBoxes = m_pinArgBoxes.size();
    s.argBoxes = m_argBoxes.size();
    s.valueChips = m_valueChips.size();
    s.monitorValues = m_monitorValues.size();
    s.rungHeaders = m_rungHeaders.size();
    s.toolTips = m_toolTips.size();
    s.extraUi = m_extraUi.size();
    s.textCells = m_textCells.size();
    s.fedBoxBody = m_fedBoxBody.size();
    s.feedBoxRows = m_feedBoxRows.size();
    return s;
}

void DrawWidget::RestoreRegSizes(const LdRegSizes &s)
{
    m_wireSpans.resize(s.wireSpans);
    m_wireSpansV.resize(s.wireSpansV);
    m_feedLegs.resize(s.feedLegs);
    m_pinArgBoxes.resize(s.pinArgBoxes);
    m_argBoxes.resize(s.argBoxes);
    m_extraUi.resize(s.extraUi);
    m_textCells.resize(s.textCells);
    m_valueChips.resize(s.valueChips);
    m_monitorValues.resize(s.monitorValues);
    m_rungHeaders.resize(s.rungHeaders);
    m_toolTips.resize(s.toolTips);
    m_fedBoxBody.resize(s.fedBoxBody);
    m_feedBoxRows.resize(s.feedBoxRows);
}

//-----------------------------------------------------------------------------
// P6c：11 张登记表的唯一清空点（只在整幅重建趟调用）。清单与 SaveRegSizes 一一
// 对应：以后新增一张登记表，三处一起加。漏清一张就是"which 在、leaf 空"那类残格
// （用户实测过：喂养支路生成后点线闪退）；漏了调用方的截断，表会一轮轮变长。
//-----------------------------------------------------------------------------
void DrawWidget::ClearRegistries(int numRungs)
{
    m_valueChips.clear();      // 运行值芯片收集表
    m_monitorValues.clear();   // 监视态"双击下发准备值"命中表
    m_wireSpans.clear();       // 走线段登记表（走线命中测试用）
    m_wireSpansV.clear();      // 竖走线段同上
    m_spanOwner = nullptr;     // 段归属在内容趟里由 DrawLeaf 逐叶标注
    m_toolTips.clear();        // 截断文本的悬浮提示登记表
    m_argBoxes.clear();        // 框外实参方块命中表（双击编辑用）
    m_pinArgBoxes.clear();     // 可喂养位输入的实参方块命中表（点它＝点引脚引线）
    m_feedLegs.clear();        // 喂养支路"画出来的"命中表（点选/插入锚定用）
    m_fedBoxBody.clear();      // 拉长喂养方块的整框命中矩形（点框体选中/双击编辑）
    m_feedBoxRows.clear();     // 拉长喂养方块的引脚显示行映射（G6 拖拽反查用）
    m_feedLegRow = -1;
    m_feedStretchN = 0;
    m_extraUi.clear();         // F2/F3：扩展实参命中表（加号/折叠/行点选）
    // CODESYS NWLTextCell：文本单元命中表。选中态（box/kind/idx）不在这里清 ——
    // 它按结构地址存，跨帧有效；而登记表每帧重建，清表不影响选中
    m_textCells.clear();
    // 表头登记表按梯级下标对齐（滚动分幅重绘时就地更新，不用整表重建）
    m_rungHeaders.assign((size_t)numRungs, RungHeader());
}

BOOL DrawWidget::DrawLeafBody(PainterPtr Hcr, int which, ElemLeaf *leaf, int *cx, int *cy,
                              BOOL poweredBefore)
{
    int cx0 = *cx, cy0 = *cy;
    // 本叶**画出来**的起始字符列（cx0 下面会被改写成"登记格的起点"）：喂养支路的
    // 命中几何按它登记，见 NoteFeedLeg 的调用点
    const int cxDrawn0 = cx0;
    BOOL poweredAfter = leaf->poweredAfter;
    // 指令盒的列几何（可变列宽）：登记列数 / 物理宽度 / 物理起点 / 首列逻辑号
    int boxCols = 0, boxPhysW = 0, boxStartCx = cx0, boxGxFirst = 0;

    // 叠腿名字让位标志的消费点在本文件的触点 case（从上面取快照、立刻清掉）：
    // 只有"画触点名字"这一步才认识它 —— 填充格/短接/方块这类没有名字行的叶
    // 不认识它、也不该消费它（否则腿首的填充会先把标志吃掉，真正的触点就
    // 吃不到让位；这就是 rung2 曾漏让位的原因）。

    // 触点/线圈的操作数名画在元件符号**上方**。名字默认落笔行是 cy*16+24
    // （物理行约 93..107），而符号本体像素外接框从 cy*16+23 起（物理 106 起）
    // ——名字底沿正好压在符号顶边线上。上抬 LADDER_NAME_RAISE_PX 让名字底沿
    // 停在符号顶边之上；表头“程序段 N :”在物理 79 行以上，14px 的空隙足够，
    // 小上抬不会碰到表头。
    constexpr int LADDER_NAME_RAISE_PX = 6;

    // CODESYS 式：触点/线圈的操作数名本身是画布文字单元（名字格挂在
    // BoxTreePainter.CreateOperandCell 建的 NWLTextCell 上）：点一下选中、再点
    // 进就地编辑 —— 与方块那几行共用同一套面板与提交路径（kind 4，可编字段见
    // ldmicro.h 的 BoxTextField）。登记矩形与 CenterWithSpaces 同源：名字居中
    // （extra/2）、竖直偏移 = nameOffset、宽按字符格数；贴身区就是字面本身，
    // 外扩一圈作宽松命中带（与方块名带的 aboveBand 同一口径）。名字为空时画的
    // 是 "???" 占位：照样登记（点它开面板补名），但编辑框里给空串 —— "???" 是
    // 绘制层占位符，不能写回模型（见 UnnamedOperandText）。
    auto noteLeafNameCell = [&](int cx, int cy, const char *name, int nameOffset) {
        if(BoxTextCellEditable(which, leaf, 4, -1) != TRUEQ) return;
        m_textCellFont = Hcr->font();   // 面板字体取画布这一笔的字体（同方块路径）
        const int cells = qMax(1, FormattedStrlen(UnnamedOperandText(name)));
        const int extra = POS_WIDTH - cells;
        const qreal nx = (cx + extra/2)*FONT_WIDTH + X_PADDING;
        const qreal nBase = (cy + POS_HEIGHT/2 - 1)*FONT_HEIGHT + Y_PADDING
                            + nameOffset;
        const QRectF tr(nx, nBase - FONT_HEIGHT + 3, cells*FONT_WIDTH, FONT_HEIGHT);
        QString text = QString::fromUtf8(name != nullptr ? name : "");
        text.remove(QChar(0x01)).remove(QChar(0x02)).remove(QChar(0x03));
        m_textCells.push_back(TextCellHit{
            QRectF(tr.left() - 2, tr.top() - 3, tr.width() + 4, tr.height() + 6),
            tr, leaf, 4, -1, QString(), text});
    };

    switch(which) {
    case ELEM_COMMENT: {
        char tbuf[MAX_COMMENT_LEN];
        char tlbuf[MAX_COMMENT_LEN+8];

        strcpy(tbuf, leaf->d.comment.str);
        char *b = strchr(tbuf, '\n');

        if(b) {
            if(b > tbuf && b[-1] == '\r') b[-1] = '\0';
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
        const BOOL contactCond = c->negated ? !leaf->poweredAfter : leaf->poweredAfter;
        const BOOL outPw = (poweredBefore && contactCond) ? TRUEQ : FALSEQ;
        poweredAfter = outPw;
        BOOL sim = LiveView();   // 本地仿真或在线监视：都要画得电/失电外观
        ColorReferanceQ inWireCol = sim ? (poweredBefore ? HighlightColours.simOn : HighlightColours.simOff)
                                        : HighlightColours.def;
        ColorReferanceQ outWireCol = sim ? (outPw ? HighlightColours.simOn : HighlightColours.simOff)
                                         : HighlightColours.def;

        const int nameOffset = -LADDER_NAME_RAISE_PX;
        CenterWithSpaces(Hcr, *cx, *cy, UnnamedOperandText(c->name), contactCond, TRUEQ,
                         nameOffset);
        noteLeafNameCell(*cx, *cy, c->name, nameOffset);
        // 在线监视：登记双击命中 + 给被强制/有准备值的触点挂标记（CODESYS 式）
        NoteMonitorValue(*cx, *cy, c->name);
        DrawMonitorMark(Hcr, *cx, *cy, c->name);

        // 矢量触点符号：左入线按 poweredBefore、右出线按真实通过能流 outPw 着色
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        qreal mid = *cy + (POS_HEIGHT/2);
        qreal barMidPx = mid*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
        qreal x1 = *cx + (POS_WIDTH - 3.0)/2.0, x2 = *cx + (POS_WIDTH + 3.0)/2.0;
        if(ThisHighlighted)
            DrawSelectedBand(Hcr, ContactBarsRect(x1, x2, barMidPx)
                                 .adjusted(-2.0, -2.0, 2.0, 2.0));
        UiPort::SetTextColorQ(Hcr, inWireCol);
        DrawLineF(Hcr, *cx - 1.0, mid, x1, mid);
        UiPort::SetTextColorQ(Hcr, outWireCol);
        QColor wireClr = Hcr->pen().color();
        // 输出线止于本格末字符-1：与并联汇流竖线/后继元件输入线精确相接
        DrawLineF(Hcr, x2, mid, *cx + POS_WIDTH - 1.0, mid);
        // 视口裁剪：符号本体（两杆/状态方块/标记）在落笔范围外就整块跳过
        const bool hit = CullHitCells(*cx - 1, *cy - 1,
                                      POS_WIDTH + 2, POS_HEIGHT + 2);
        const SymbolColours sc{HighlightColours.def, HighlightColours.boxFill,
                               HighlightColours.simOn, HighlightColours.slotFill};
        if(hit)
            DrawContactBars(Hcr, x1, x2, barMidPx, sc, sim, contactCond);
        // 标记：得电时落在中间的实心蓝条上，用**按主题的标记墨色**（simMark）
        QColor markClr = sim ? (contactCond ? QColor(HighlightColours.simMark)
                                            : QColor(HighlightColours.def))
                             : wireClr;
        qreal barCxPx = (x1 + x2)/2.0*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
        if(c->negated) {
            if(LdEnvContactChar()) {
                if(hit) DrawBoxMark(Hcr, FixedWidthFont, barCxPx, mid, "/", markClr);
            } else if(!sim) {
                DrawLineF(Hcr, x1, mid + 0.75, x2, mid - 0.75);   // 内部自带裁剪
            } else if(hit) {
                // 在线态斜线必须换算为像素坐标（与 DrawLineF 同公式），避免落到画布左上角
                const qreal sxPx = x1 * FONT_WIDTH + X_PADDING + FONT_WIDTH/2.0;
                const qreal syPx = (mid + 0.75) * FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4.0;
                const qreal dxPx = x2 * FONT_WIDTH + X_PADDING + FONT_WIDTH/2.0;
                const qreal dyPx = (mid - 0.75) * FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4.0;
                Hcr->setRenderHint(QPainter::Antialiasing, true);
                Hcr->setPen(QPen(markClr, 1.8));
                Hcr->drawLine(QLineF(sxPx, syPx, dxPx, dyPx));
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

    case ELEM_COIL: {
        // 矢量线圈：名称（及变量注释）在上，左右圆弧构成线圈符号；
        // 取反线圈加斜线，S/R 线圈在弧内标注
        ElemCoil *c = &leaf->d.coil;
        BOOL pw = leaf->poweredAfter;
        BOOL sim = LiveView();
        ColorReferanceQ wireCol = sim ? (pw ? HighlightColours.simOn : HighlightColours.simOff)
                                      : HighlightColours.def;
        CenterWithSpaces(Hcr, *cx, *cy, UnnamedOperandText(c->name), pw, TRUEQ,
                         -LADDER_NAME_RAISE_PX);
        noteLeafNameCell(*cx, *cy, c->name, -LADDER_NAME_RAISE_PX);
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
                                            plc->rungs[ri], leaf, false) == 1);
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
            Hcr->save();
            Hcr->setRenderHint(QPainter::Antialiasing, true);
            Hcr->setBrush(pw ? QColor(HighlightColours.simOn)
                             : QColor(HighlightColours.slotFill));
            Hcr->drawRoundedRect(coilBox, 3.0, 3.0);
            Hcr->restore();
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
        // 标记：仿真得电的蓝底上反白。**两档都白**，不并入 simMark —— 亮色主题
        // 这儿的墨色一直是白（旧值取 simBg=画布底色，亮色恰好也是白），而触点那
        // 档亮色是黑墨；把线圈塞进 simMark 会顺手动掉没人抱怨过的亮色外观。暗色
        // 的 bug 出在 simBg=24,24,24，"反白"于是变成近黑、压在亮天蓝上读不出来。
        QColor markClr = (sim && pw) ? QColor(255, 255, 255) : wireClr;
        if(c->negated) {
            // 常闭标记走**触点那条路**：StrokeWireLine 就是 DrawLineF 内部那支
            // 走线笔，同一支笔、同样 1px（在线态 3px）、同样不额外开抗锯齿 ——
            // 只有"笔"和触点同源，两道斜线才是一套符号。
            //
            // 端点必须离开弧带（用户："两边留点白"）：弧带内缘半径 5.5、外缘 8.5，
            // 端点 (-r,+r) 到左弧中心 (-5,0) 的距离 d=√((5-r)²+r²) 决定它压不压线：
            //   r=8.5 → d=9.19 越过外缘 0.69px（线头戳出弧外，用户圈的就是这里）
            //   r=6.0 → d=6.08 仍侵入弧带 0.58px
            //   r=5.0 → d=5.00 恰好相切，0.5px 留白会被抗锯齿羽化吃掉
            //   r=4.5 → d=4.53 留白 1.0px（可见）
            // 45° 穿过圆括号时"线长"与"留白"不可兼得：想留白就只能这么短；要更长
            // 得降到 30° 以下（能到 16.5px），但那就和 45° 的触点不是一套符号了。
            //
            // 旧值 (cxm±0.6, mid±0.8) 是 9.6×25.6 的近 70° 细针：上下都戳出弧带，
            // 非抗锯齿下呈阶梯锯齿（用户："锯齿 + 太长，参考 Contact"）。
            if(hit) {
                Hcr->setPen(QPen(sim ? markClr : wireClr));
                Hcr->setRenderHint(QPainter::Antialiasing, false);
                const qreal r = 4.5;   // 留白 1px：再大端点就压到弧带上了
                StrokeWireLine(Hcr, QLineF(centerPx - r, cyPx + r,
                                           centerPx + r, cyPx - r));
                Hcr->setPen(QPen(wireClr));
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
    case ELEM_CONV:
    case ELEM_EXEC:
    case ELEM_RS:
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
    case ELEM_RES:
    case ELEM_SHIFT_REGISTER:
    case ELEM_LOOK_UP_TABLE:
    case ELEM_RANGE:
    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP:
    case ELEM_ST_CALL: {
        // 可变列宽：方块占 boxCols 个逻辑列，物理宽度 = 这几列在梯级列表里的宽度
        // 之和（梯级量宽阶段已按内容收窄，且保证不小于框实际需要的宽度）。没有
        // 本梯列表时（幽灵预览 / 非梯级绘制）取登记宽。
        boxCols = InsnBoxCols(which, leaf);
        boxStartCx = *cx;
        boxGxFirst = LogicalColAt(boxStartCx);
        boxPhysW = m_useColTable
            ? ColStart(boxGxFirst + boxCols) - ColStart(boxGxFirst)
            : boxCols*POS_WIDTH;
        DrawInsnBox(Hcr, *cx, *cy, which, leaf, poweredBefore, poweredAfter, boxPhysW);
        *cx += boxPhysW;
        break;
    }

    default:
        poweredAfter = DrawEndOfLine(Hcr, which, leaf,
                                     cx, cy, poweredBefore);
        break;
    }

    // 批BT：这里原来还登记一份"本元件画完后的右缘"滚动量（m_lastInsnBoxRight），
    // 供后继方块的框外操作数方块避让。避让早就改成按 cell 自己的物理占位算
    //（见 InsnBoxLeftEdgeC：通道右壁只取决于本方块起点），那份滚动量没有任何读者
    // 却留着"必须与 DrawInsnBox 同一渲染时序"的注释 —— 结构性根就在这类"看起来还
    // 依赖落笔次序"的错觉上，删状态也删说法。

    // And now we can enter the element into the display matrix so that the
    // UI routines know what element is at position (gx, gy) when the user
    // clicks there, and so that we know where to put the cursor if this
    // element is selected.

    // Don't use original cx0, as an end of line element might be further
    // along than that.
    cx0 = *cx - POS_WIDTH;

    // 幽灵绘制只出像素：显示矩阵是命中/光标的真值表且只在整幅重建时清空，被幽灵
    // 占格会让后续点击选中一个已销毁的草稿叶；这里的早退同时挡住 SelectedPxRect
    // 被幽灵改写（登记表的清理由调用方快照截断，见 SaveRegSizes）。
    // 逻辑列过梯级的列表；指令盒以末格为锚（与既有口径一致）
    int boxRows = InsnBoxRows(which, leaf);
    int gx = (boxRows > 0) ? (boxGxFirst + boxCols - 1)
                           : LogicalColAt(*cx - 1);
    int gy = cy0/POS_HEIGHT;
    int xadj = (boxRows > 0) ? (boxCols - 1)*POS_WIDTH*FONT_WIDTH : 0;
    if(m_ghostDraw) return poweredAfter;

    // P6a：登记只有 RegisterLeafMatrix 一个产出点。迁移过的梯级在落笔前由布局提交
    // （CommitRungMatrix），本趟只出像素；旧路径（未迁移梯级/幽灵）仍在这里登记。
    if(!m_paintingFromLayout) {
        bool legCellTaken = false;
        const BOOL reg = RegisterLeafMatrix(which, leaf, gx, gy, cy0,
                                            boxRows, boxCols, boxGxFirst,
                                            &legCellTaken);
        if(!reg) return FALSEQ;
        if(m_feedLegRow >= 0)
            NoteFeedLeg(leaf, which, legCellTaken ? -1 : gx, gy, cxDrawn0, cy0, *cx);
    }
    if(which == ELEM_COMMENT)
        xadj = (ColsAvailable-1)*POS_WIDTH*FONT_WIDTH;

    int x0 = X_PADDING + cx0*FONT_WIDTH;
    int y0 = Y_PADDING + cy0*FONT_HEIGHT;

    if(leaf->selectedState != SELECTED_NONE && leaf == _control->GetCircuit()->GetSelected()) {
        SelectionActive = TRUEQ;
        // 选中元件的像素外接框，只用来把选中滚进视口（见 ScrollSelectedIntoView）。
        // 这里以前还顺手算出插入点矩形给闪烁光标用，CODESYS 没有那个东西，已删。
        if(boxRows > 0) {
            // 指令盒横跨 boxCols 个登记格，x0 是**末格**起点（cx0 = *cx - POS_WIDTH）。
            // 选中框与刻线要从**首格**起算：否则左刻线画在末格起点（悬在空当里），
            // 右刻线 (POS_WIDTH + xadj)*FONT_WIDTH 里 xadj 已是像素又乘一次字宽，跑出画布。
            // 可变列宽：框的物理起点/宽度取绘制时的实际值（boxStartCx / boxPhysW）。
            SelectedPxRect = QRect(X_PADDING + boxStartCx*FONT_WIDTH, y0,
                                   boxPhysW*FONT_WIDTH, boxRows*FONT_HEIGHT);
            m_selInsRightPx = m_boxInsRightPx;
        } else {
            SelectedPxRect = QRect(x0, y0, (POS_WIDTH + xadj)*FONT_WIDTH,
                                   FONT_HEIGHT);
            m_selInsRightPx = -1.0;
        }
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
    UiPort::SetBkColorQ(this,Hcr, LiveView() ? HighlightColours.simBg :
                                              HighlightColours.bg);
    NormText(Hcr);

    // 同上：在线监控/仿真及选线期间元件编辑高亮让位
    if(!LiveView() && !_control->IsMonitor() && !HasWireSelection() &&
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
        int tallChar = 0;
        for(i = 0; i < s->count; i++) {
            // 车道分配基线（与 CountHeightOfElement 同源）：前缀兄弟占掉的字符行
            // 之下才是下一个喂养并联车道的可占区；画完重设再量高（递归会改写它）。
            // 基线取**整高**（不再减 1 字符共享垫底行）：喂养腿的间距按 CODESYS
            // 口径给足整块内容（名字行 + 符号），腿界不许再咬进名字行。
            m_feedLaneBase = qMax(0, tallChar);
            poweredAfter = DrawElement(Hcr, s->contents[i].which,
                                       s->contents[i].d.any, cx, cy, poweredAfter);
            m_feedLaneBase = qMax(0, tallChar);
            const int childH = CountHeightOfElement(s->contents[i].which,
                                                    s->contents[i].d.any);
            if(childH*POS_HEIGHT > tallChar) tallChar = childH*POS_HEIGHT;
        }
        break;
    }
    case ELEM_PARALLEL_SUBCKT: {
        int i;
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
        // 可变列宽：本并联块起始的逻辑列（各支路都从这一列起画）
        const int gStart = LogicalColAt(cx0);
        // =====================================================================
        // 并联通用树（2026-10-09）
        //
        // CODESYS Visit(IBoxTreeParallel)（BoxTreePainter.cs:3250）把并联当成
        // "支路列表 + 每条支路的去向"：逐支路递归 Visit、逐支路把成品并进
        // FormationOR，块的进出口行由首支路决定（:3434/:3508），复接竖线的长度由
        // 末支路推出（:3361-3362）。本段就是同一条口径的落笔端：
        //   · 版面（块宽/块高/每腿车道行/引脚行/方块让开列）唯一出处 = 规划器
        //     LdBuildBounds —— 量宽/量高/列宽表与这里都只调它一次；
        //   · 逐成员递归画在自己的带上，**去向**决定收尾：
        //       去向 RAIL（右复接竖线）：普通并联支路，块值 = 支路 OR（仅仿真态）；
        //       去向 PIN （方块引脚）  ：喂充分支，出线沿本带行拉到方块框缘，
        //                                车道行 ≠ 引脚行时在框缘落竖直段进引脚；
        //     尾巴那枚"行 0 的方块成员"（被喂方块）自己就是块值的来源。
        // 旧实现把这两种形态写成两条各自算版面的专用分支（连同量宽/量高/列宽表共
        // 四份拷贝），通用树接管后只剩这一条循环。
        // =====================================================================
        const LdBounds b = LdBuildBounds(which, elem, gStart);
        const bool fed = (b.boxCol >= 0);    // 规划器：喂养尾方块给列，普通并联 -1
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(fed) IsParallelFeedMode(p, &feedBox, &feedWhich);
        const int widthMax  = b.wCols;       // 块占宽（列口径）
        const int heightMax = b.hRows;       // 块占高（POS_HEIGHT 行口径）
        const int boxCol  = fed ? b.boxCol : 0;
        const int boxCols = fed ? b.boxCols : 0;
        const int boxCx   = ColStart(boxCol);
        const int legX0   = ColStart(qMax(gStart, FEED_LEG_COL));
        auto& DisplayMatrix=_control->GetCircuit()->GetDisplayMatrix();
        auto& DisplayMatrixWhich=_control->GetCircuit()->GetDisplayMatrixWhich();

        // 喂养腿的出线簿记（去向 PIN 用）：终点列 / 车道行 / 能量态。
        // 必须初始化：下面的收线循环按 LD_FEED_MAX_LEGS 扫满，分支数不足时没写过
        // 的格子读到栈上的随机值就会在随机行画一条杂线（夹具里偶发的崩溃与"方块
        // 下面多出的孤立横线"都是它）。行号一律换算成**字符行**（车道行 × 引脚行距）。
        qreal legEndC[LD_FEED_MAX_LEGS] = {};
        int legLane[LD_FEED_MAX_LEGS];
        for(int k = 0; k < LD_FEED_MAX_LEGS; k++) legLane[k] = -1;
        BOOL legPow[LD_FEED_MAX_LEGS] = {};
        // 本次登记进 m_feedLegs 的起点：收线画完后按它给这批腿补命中格右缘
        //（腿尾那段收线也属于这条腿，见下面的补格）
        const size_t legFirstIdx = m_feedLegs.size();
        // 各腿的叶画在引脚行上：登记"画出来的"命中几何要用到行号（嵌套喂养
        // 并联时逐层还原，见 m_feedLegRow）
        const int feedRowSaved = m_feedLegRow;
        const int laneBaseSaved = m_feedLaneBase;
        // 引脚表：与 BoxFedInput 的容量同源（LD_FEED_MAX_LEGS）——超出这个数的腿
        // 喂不进形参（规划器不给车道记录），出线按引脚表兜底对号（元件本体照旧画）
        QList<QPair<QString, QString>> ins, outs;
        QString type, instance;
        ElemFeedPin fedPins[LD_FEED_MAX_LEGS];
        int fedPinN = 0;
        if(fed) {
            fedPinN = LdFeedPinsOf(p, fedPins, LD_FEED_MAX_LEGS);
            InsnBoxSpec(feedWhich, feedBox, &type, &instance, ins, outs);
            // 能量行：左母线直连到方块入线（框内自画 cx-1 → 左缘的入线段）
            PoweredText(Hcr, poweredBefore);
            DrawLineF(Hcr, cx0 - 1.0, cy0 + (POS_HEIGHT/2),
                      boxCx - 1.0, cy0 + (POS_HEIGHT/2));
            // 左母线取电：各腿的进线是"母线 → 本腿起笔列"（叶子自画 cx-1 引线，
            // 起点就是母线那一列）。**不要**在能量行上分接：CODESYS 里 BOOL 形参
            // 变连线后那条线是独立支路，从左母线取电；产码也是按母线取电（intcode
            // 里分支起手的 INT_SET_BIT）—— 画成从能量行分接就会与仿真配色打架
            //（用户当年指着它问："为什么 Reset 的按住 Ctrl+K 后连接到了 Set？
            // 我需要的是连接到母线才对"）。
        }

        poweredAfter = FALSEQ;
        int downRows = 0;      // 普通并联：已堆叠的行数（POS_HEIGHT 行口径）
        int lastBranchRow = 0; // 普通并联：末条支路的起始行（复接竖线止于此行，避免多行盒向下悬空）

        // 递归取支路首个真实叶，供 m_spanOwner 登记（避免把容器 ElemSubcktSeries* 强转成 ElemLeaf*）
        std::function<ElemLeaf *(int, void *)> firstLeafOf = [&](int w, void *a) -> ElemLeaf * {
            if(a == nullptr) return nullptr;
            if(w == ELEM_SERIES_SUBCKT) {
                ElemSubcktSeries *ss = static_cast<ElemSubcktSeries *>(a);
                for(int idx = 0; idx < ss->count; idx++)
                    if(ElemLeaf *l = firstLeafOf(ss->contents[idx].which, ss->contents[idx].d.any))
                        return l;
                return nullptr;
            }
            if(w == ELEM_PARALLEL_SUBCKT) {
                ElemSubcktParallel *pp = static_cast<ElemSubcktParallel *>(a);
                for(int idx = 0; idx < pp->count; idx++)
                    if(ElemLeaf *l = firstLeafOf(pp->contents[idx].which, pp->contents[idx].d.any))
                        return l;
                return nullptr;
            }
            return static_cast<ElemLeaf *>(a);
        };

        // ---- 逐成员：递归画在自己的带上（CODESYS obj.Visit()）----
        // 喂养的尾成员（被喂方块）不在这条循环里画：它要先量框缘、再垫在收线
        // 之上，见下面"去向 PIN"的收尾。
        const int memberN = fed ? p->count - 1 : p->count;
        for(i = 0; i < memberN; i++) {
            int rowC;                  // 本成员带顶（相对 cy0 的字符行）
            if(fed) {
                // 车道行由规划器给，单位 = **字符行**（与盒内引脚显示行同一
                // 口径，FeedBoxDisplayRow 也吃这一份）；超界的腿没有车道记录，
                // 退化成引脚索引行（× 行距，与旧 FedPinRow 兜底同口径）
                const int pinRow = (i < LD_FEED_MAX_LEGS)
                    ? b.pinRow[i] : FedPinRow(ins, fedPins, fedPinN, i);
                const int laneC = (i < LD_FEED_MAX_LEGS && b.laneRow[i] >= 0)
                    ? b.laneRow[i] : pinRow*INSN_PIN_PITCH;
                rowC = laneC;
                *cx = legX0;
                m_feedLegRow = laneC;
                // 进态恒为"母线上有能量"：产码里分支起手就是 INT_SET_BIT parThis
                //（见 intcode.cpp 的喂养分支），仿真配色必须同口径 —— 拿梯级的
                // poweredBefore 当上游，腿上的触点会被画成"上游没电"，与它左侧
                // 那段照 TRUEQ 画的进线、右侧由 legPow 画的收线自相矛盾。
                m_feedLaneBase = 0;    // 腿内容自成一个行空间（见车道行分配）
            } else {
                rowC = downRows*POS_HEIGHT;
                lastBranchRow = downRows;
                *cx = cx0;
            }
            *cy = cy0 + rowC;

            // 母线 → 本腿起笔列：喂养支路是**独立子网络、从左母线取电**（产码起手
            // INT_SET_BIT parThis，见 intcode.cpp），CODESYS 对这种支路的落笔就是
            // 从电源轨一路拉到支路首元件（引脚引线止于元件左缘，见 BoxTreePainter
            // 的 atom.Input/Output）。反编译里那枚 3px「本地电源轨接头」
            //（NWLConnectionCell Tag="P0"，BoxTreePainter.cs:2036-2045）只给**不落在
            // 电源轨上**的子网络补：判据带 !inputPin3.ConnectedToBranch &&
            // !_bInParallelBranch（:4792）—— 挂在引脚上的并联支路不走那条路。所以
            // 这里不能只画短接头，必须拉到母线实心条右缘（字符列 -1），否则支路
            // 断在半空（用户 2026-10-22 指图："这个喂养分支是必须要连接母线的"）。
            // 行 0 的腿走能量行，能量线本身就是前面元件拉过来的，不用再补。嵌套在
            // 腿里的喂养并联（feedRowSaved >= 0）也不补：它取电自外层腿那条线，拉
            // 到画布母线会横穿整个支路。这一段也算本腿的走线（登记进 m_wireSpans）：
            // 点它选线、删线定位到这条腿。
            if(fed && rowC > 0 && feedRowSaved < 0) {
                const qreal laneY = cy0 + rowC + 1;
                PoweredText(Hcr, TRUEQ);
                ElemLeaf *ownerSaved = m_spanOwner;
                m_spanOwner = firstLeafOf(p->contents[i].which, p->contents[i].d.any);
                DrawLineF(Hcr, -1.0, laneY, legX0 - 1.0, laneY);
                m_spanOwner = ownerSaved;
            }

            const BOOL poweredThis = DrawElement(Hcr, p->contents[i].which,
                                                 p->contents[i].d.any, cx, cy,
                                                 fed ? TRUEQ : poweredBefore);
            if(fed) {
                m_feedLaneBase = laneBaseSaved;
                m_feedLegRow = feedRowSaved;
                if(i < LD_FEED_MAX_LEGS) {
                    legEndC[i] = *cx - 1.0;
                    legLane[i] = rowC;
                    legPow[i] = poweredThis;
                }
                // 行 0 的腿走的是能量行，收线并进能量线里（收线循环按 < 引脚行距跳过）
                if(rowC >= INSN_PIN_PITCH) PoweredText(Hcr, poweredThis);
                continue;
            }

            if(LiveView()) {
                // LiveView（本地仿真 + 在线监视）都要汇合：监视态叶子值由快照
                // 重放写进 poweredAfter，容器不汇合的话并联出口整段恒灰。
                if(poweredThis) poweredAfter = TRUEQ;
                PoweredText(Hcr, poweredThis);
            }

            // 短支路补填充格直到本并联块的逻辑列宽；每格物理宽度取列表
            // （可能被别的行的方块收窄过）
            while(LogicalColAt(*cx) < gStart + widthMax) {
                int gx = LogicalColAt(*cx);
                int gy = *cy/POS_HEIGHT;

                if(DM_OUT_OF_BOUNDS(gx, gy)) {
                    ReportRungTooWideOnce(gx, gy);
                    return FALSEQ;
                }
                DisplayMatrix[gx][gy] = _control->GetCircuit()->GetDisplayMatrixFiller();
                DisplayMatrixWhich[gx][gy] = ELEM_PADDING;

                const int wcell = ColStart(gx + 1) - ColStart(gx);
                DrawLine(Hcr,*cx-1,*cy + (POS_HEIGHT/2),*cx+wcell-1,*cy + (POS_HEIGHT/2));
                *cx += wcell;
            }

            *cx = cx0;
            const int justDrewHeight = CountHeightOfElement(p->contents[i].which,
                                                            p->contents[i].d.any);
            downRows += justDrewHeight;
        }

        if(fed) {
            // ---- 去向 PIN：支路 → 方块引脚，再把方块本体垫在最上层 ----
            // 方块真实框缘：有未喂养输入实参时，框外实参方块会把框缘右移让位
            // （InsnBoxLeftEdgeC 与 DrawInsnBox 同一条算式）。必须在**分支全部
            // 画完之后**取：分支里的元件（走线叶、指令盒）都会把
            // m_lastInsnBoxRight 推到自己右缘，方块左缘据此右移 —— 在分支之前
            // 取，量到的是移位前的旧框缘，收线止在框缘左侧，支路看起来就是
            // "差一截没进框"。取完立刻画方块，中间不夹别的指令盒绘制，两处
            // 取值才一致。helper 量宽会切画笔字体，用完恢复。
            const QFont fontSaved = Hcr->font();
            const qreal boxEdgeC = InsnBoxLeftEdgeC(Hcr, feedWhich, feedBox, boxCx);
            Hcr->setFont(fontSaved);

            // 腿尾→框缘那段收线也属于这条腿：把这批腿的命中格右缘补到框缘。
            // 不补的话，点在"SET 那条线"的中段什么都命不中 —— 腿里的叶登记在 rung
            // 行、画在引脚行，沿格扫过去只会碰到它自己的登记幽灵格（要排除，否则
            // rung 走线永远点不到）和方块本体（喂养并联直接成员，也要排除），最后
            // 落到 MoveCursorNear 的兜底上：那一带是走线填充格，选中的是填充器，
            // 插入点不跟这条线（用户："Set 获取不到插入点"）。右缘正好止在框缘，
            // 框本体仍归方块，点方块照旧选方块。
            {
                const qreal boxEdgePx = X_PADDING + boxEdgeC*FONT_WIDTH;
                for(size_t j = legFirstIdx; j < m_feedLegs.size(); j++)
                    if(m_feedLegs[j].cell.right() < boxEdgePx)
                        m_feedLegs[j].cell.setRight(boxEdgePx);
            }

            // 补格（把手）：撞上主线元件、没能登记上的腿（见 DrawLeaf 的 legCellTaken）
            // 在这里补一个空位 —— 扫描顺序**从行尾往左**，落点自然在梯级画出来的内容
            // 之外，不会被后面登记的线圈顶掉；同一批腿逐条往后错开（写进去的格不再是
            // 空的）。把手只给 SelectElement/FindSelected 用；点选/拖动/标记一律按
            // m_feedLegs 里画出来的几何走（LeafPixelRect/SymbolRectOf 也照此让位）。
            {
                auto &dmH = _control->GetCircuit()->GetDisplayMatrix();
                auto &mwH = _control->GetCircuit()->GetDisplayMatrixWhich();
                for(size_t j = legFirstIdx; j < m_feedLegs.size(); j++) {
                    FeedLeg &fl = m_feedLegs[j];
                    if(fl.leaf == nullptr || fl.gx >= 0) continue;
                    if(fl.gy < 0 || fl.gy >= DISPLAY_MATRIX_Y_SIZE) continue;
                    for(int c = DISPLAY_MATRIX_X_SIZE - 1; c >= 0; c--) {
                        if(dmH[c][fl.gy] != nullptr) continue;
                        dmH[c][fl.gy] = fl.leaf;
                        mwH[c][fl.gy] = fl.which;
                        fl.gx = c;
                        break;
                    }
                }
            }

            // 收线：水平段走在**车道行**上（起笔在分支末列-1：分支内元件的出线
            // 止于自己的末列-1，字符栅格右移 1 字符收线，从末列起画会留下 1 字符
            // 豁口），收笔在真实框缘 boxEdgeC，与引脚引线/框边相接。被喂引脚的
            // 显示行已被重排到这条车道行上（见下面 m_feedStretch* 的合成），引脚
            // 引线 y 与它同面 —— 直插，框缘不再落竖直跳线段（CODESYS 拉长方块，
            // 参考图 4；旧形是"车道被前缀多行方块顶到下面时在框缘落竖直段上到
            // 引脚行"）。行走线 = 文字行+1（与盒内 wireRow 同式），正好接住分支
            // 元件自身画在 *cy+1 的导线。
            for(i = 0; i < LD_FEED_MAX_LEGS; i++) {
                if(legLane[i] < INSN_PIN_PITCH) continue;   // 行 0 的腿在能量线上
                const qreal laneY = cy0 + legLane[i] + 1;
                PoweredText(Hcr, legPow[i]);
                DrawLineF(Hcr, legEndC[i], laneY, boxEdgeC, laneY);
            }

            // 引脚行重排（CODESYS 拉长方块 = 参考图 4）：每条腿喂的引脚改画在
            // **本腿的车道行**上（引脚名/走线/实参方块/命中登记全部跟着走），盒底
            // 随之拉长到最低引脚行 —— 支路收线水平段与引脚引线同 y 直插
            //（BoxTreePainter.cs:4895-4923：引脚名 Y = 来线子树版面 Y；
            // :4267-4288 盒高 = 引脚组外接框 + 表头）。行 0（能量行）的腿不动：
            // lane == 引脚行。表只作用于本方块这一笔，画完即清（腿内容里嵌套的
            // 喂养并联画自己的方块时各自合成，互不干扰）。
            m_feedStretchN = 0;
            for(int k = 0; k < memberN && k < LD_FEED_MAX_LEGS; k++) {
                const int pinIdx = (b.pinRow[k] >= 0)
                    ? b.pinRow[k] : FedPinRow(ins, fedPins, fedPinN, k);
                // 车道行（字符行）；无记录 = 引脚索引行 × 行距
                const int laneC = (b.laneRow[k] >= 0) ? b.laneRow[k]
                                                      : pinIdx*INSN_PIN_PITCH;
                if(pinIdx < 0 || laneC == pinIdx*INSN_PIN_PITCH) continue;
                m_feedStretchIdx[m_feedStretchN] = pinIdx;
                m_feedStretchVal[m_feedStretchN] = laneC;
                m_feedStretchN++;
            }

            // 方块本体：行 0 与梯级同行，画在支路右侧（CODESYS：块的进出口行 =
            // 首成员那一行 —— 这里首成员就是方块自己）。它不属于任何一条腿 ——
            // 登记命中几何的腿行标志在这里清掉（嵌套喂养并联时它还留着外层腿的
            // 行号，会把方块按那条腿的行登记成"腿上的叶"）
            m_feedLegRow = -1;
            *cx = boxCx;
            *cy = cy0;
            poweredAfter = DrawElement(Hcr, feedWhich, feedBox, cx, cy,
                                       poweredBefore);
            m_feedStretchN = 0;   // 引脚行重排只作用于这一笔（见上面的合成）
            m_feedLegRow = feedRowSaved;   // 嵌套喂养并联：恢复外层腿行标志，勿污染后续串联元件

            *cx = ColStart(boxCol + boxCols);
            *cy = cy0;
            break;
        }

        // ---- 去向 RAIL：左/右复接竖线（普通并联）----
        // CODESYS Visit(IBoxTreeParallel)（BoxTreePainter.cs:3288-3506）：右侧
        // 复接竖轨 = 一根 NWLBraceConnectorCell（bInput:false），在线值挂
        // __P_OUT = 各支路的 OR；着色整根一个色（NWLBraceConnectorCell.cs:69：
        // FlowNotReached→灰，否则 value!=0→蓝 / ==0→黑）。左侧竖轨（bInput:
        // true）挂 __P_IN = 上游能量（ibtp.Input != null 时 = _onlinePredecessor，
        // 否则 = 供电轨），同样整根一色。逐行按支路值分色是旧版自创的"强于对方"
        // 写法，用户实测与参考不符（只有下支路带电才变蓝："这里应该是蓝线啊"）。
        *cx = ColStart(gStart + widthMax);
        *cy = cy0;

        int j;
        BOOL needWire;

        // P7-1（LD_BRACE，默认 0＝单线档）：并联复接竖线，两档口径对齐 CODESYS
        // NWLBraceConnectorCell（OnPaintCellLayer，:109-130）。档位判据＝对方
        // UseParallelLines（BoxTreePainter.cs:3236-3248：!_bAlwaysSingleBranchLine
        // && Mode != 0）：触点/普通并联是 OR（Mode 0）画单线、box 并联是 SCE
        // （Mode != 0）才画双线。我方并联全为 OR 语义 ⇒ 默认单线（2026-10-10
        // 用户按实机截图裁决"垂直并行线是一条线"；A-1 的"默认 1"漏读了 Mode==0）。
        //   · 单线档（LD_BRACE=0，默认）= 对方 !_bDoubled：只在括号中心画竖线
        //     （离线 1px / 带电 3px —— 3px 由 A-2 的 StrokeWireLine 按导线色
        //     自动给出，即对方 num=3 档）；
        //   · 双线档（LD_BRACE=1，观察档）= 对方 _bDoubled：离线 DrawRectangle
        //     轮廓（主线 + 左移 2px 副线 + 顶/底收口），**带电 FillRectangle
        //     实心**（:113-117）—— 即下面两块填充；填充带取并联输出值
        //     （P_OUT）的色。留给未来 Mode != 0 的 SCE 形态并联。
        // 与 VerticalWire 同口径的纯画线，不登记命中。
        const int ldBrace = LdEnvParallelBrace();
        const qreal ldBraceGap = 2.0/FONT_WIDTH;
        // 复接竖线止于末条支路的起始行（lastBranchRow）：末支路为多行指令盒时，
        // 盒子的出/入能量线在盒顶行，下方盒体占位行不应再往下悬空拖竖线。
        const int braceEndRow = (lastBranchRow > 0 && lastBranchRow < heightMax)
            ? lastBranchRow : (heightMax - 1);

        if(LogicalColAt(*cx) != ColsAvailable) {
            PoweredText(Hcr, poweredAfter);   // 右竖轨整根 = 并联输出值（P_OUT）
            needWire = FALSEQ;
            const int rCol = LogicalColAt(*cx) - 1;
            for(j = braceEndRow; j >= 1; j--) {
                const int rRow = *cy/POS_HEIGHT + j;
                if(rCol >= 0 && rCol < DISPLAY_MATRIX_X_SIZE &&
                   rRow >= 0 && rRow < DISPLAY_MATRIX_Y_SIZE &&
                   DisplayMatrix[rCol][rRow]) {
                    needWire = TRUEQ;
                }
                if(needWire) {
                    VerticalWire(Hcr, *cx - 1, *cy + j*POS_HEIGHT);
                    if(ldBrace)
                        DrawLineF(Hcr, (qreal)(*cx - 1) - ldBraceGap,
                                       *cy + (j-1)*POS_HEIGHT + POS_HEIGHT/2,
                                       (qreal)(*cx - 1) - ldBraceGap,
                                       *cy + j*POS_HEIGHT + POS_HEIGHT/2);
                }
            }
            if(needWire && ldBrace) {
                const qreal xMain = (qreal)(*cx - 1);
                const qreal yTop = *cy + POS_HEIGHT/2;
                const qreal yBot = *cy + braceEndRow*POS_HEIGHT + POS_HEIGHT/2;
                // 双线档带电 = 实心填充（对方 FillRectangle 档）：仿真与在线
                // 监视同门控（监视态 poweredAfter 由快照重放写入）。
                if(LiveView())
                    LdBraceFillPowered(Hcr, xMain, yTop, yBot, ldBraceGap,
                        QColor(poweredAfter ? HighlightColours.simOn
                                            : HighlightColours.simOff));
                DrawLineF(Hcr, xMain - ldBraceGap, yTop, xMain, yTop);
                DrawLineF(Hcr, xMain - ldBraceGap, yBot, xMain, yBot);
            }
            // 原 LDmicro 的"stupid special case"（只在仿真态给最低一条带电支路点
            // 一个"+"号）已随通用树退役：CODESYS 画布没有这个图元，在线观感由括号
            // 与复接竖线的行进色承担。
        }

        PoweredText(Hcr, poweredBefore);   // 左竖轨整根 = 并联输入值（P_IN）
        needWire = FALSEQ;
        for(j = braceEndRow; j >= 1; j--) {
            const int lRow = *cy/POS_HEIGHT + j;
            if(gStart >= 0 && gStart < DISPLAY_MATRIX_X_SIZE &&
               lRow >= 0 && lRow < DISPLAY_MATRIX_Y_SIZE &&
               DisplayMatrix[gStart][lRow]) {
                needWire = TRUEQ;
            }
            // 并联块贴左母线时（cx0 == 0）这条复接竖线落在母线那一列（字符列
            // -1），整条被通高的母线实心条盖住：画出来只是把母线加宽 1px，却把
            // 它登记成一条"能不能选中的走线" —— 于是母线上凭空多出一段可命中的
            // 竖线（点母线会选中一大截竖线、控制点里也多一枚压在母线上的菱形）。
            // 母线本身就把两条腿连好了，这里直接不画。
            if(needWire && cx0 - 1 >= 0) {
                VerticalWire(Hcr, cx0 - 1, *cy + j*POS_HEIGHT);
                if(ldBrace)
                    DrawLineF(Hcr, (qreal)(cx0 - 1) - ldBraceGap,
                                   *cy + (j-1)*POS_HEIGHT + POS_HEIGHT/2,
                                   (qreal)(cx0 - 1) - ldBraceGap,
                                   *cy + j*POS_HEIGHT + POS_HEIGHT/2);
            }
        }
        if(needWire && ldBrace && cx0 - 1 >= 0) {
            const qreal xMain = (qreal)(cx0 - 1);
            const qreal yTop = *cy + POS_HEIGHT/2;
            const qreal yBot = *cy + braceEndRow*POS_HEIGHT + POS_HEIGHT/2;
            if(LiveView())
                LdBraceFillPowered(Hcr, xMain, yTop, yBot, ldBraceGap,
                    QColor(poweredBefore ? HighlightColours.simOn
                                         : HighlightColours.simOff));
            DrawLineF(Hcr, xMain - ldBraceGap, yTop, xMain, yTop);
            DrawLineF(Hcr, xMain - ldBraceGap, yBot, xMain, yBot);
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
//-----------------------------------------------------------------------------
// A-2: wire stroke width tiers, mirroring CODESYS PaintObjects.GetAnyPen +
// NWLConnectionCell.OnPaintCellLayer (offline wire 1px; online-monitored wire
// 3px, blue/black/gray by flow state). CODESYS' 2px "P"-tag tier is the power
// rail, which we paint as a solid 4px bus rect instead (see RenderLadder).
//-----------------------------------------------------------------------------
qreal DrawWidget::WireStrokeWidth(const QColor &c) const
{
    if(c == QColor(HighlightColours.simOn) || c == QColor(HighlightColours.simOff))
        return 3.0;
    return 1.0;
}

void DrawWidget::StrokeWireLine(PainterPtr Hcr, const QLineF &ln)
{
    const QPen saved = Hcr->pen();
    // 在线（仿真/监视）态：所有连接线统一 3px —— 参考图里在线态没有细线
    // （用户："CodeSYS 监控模式下都是粗线，但是我们的有细有粗的"）。颜色档仍由
    // 落笔处按流量状态给（simOn/simOff），这里只管宽度。判据放到 2px 档：方块
    // 框缘的 1.2px 笔会被随后的出线沿用（SetTextColorQ 只改色不改宽），按 1px
    // 判会漏加粗 —— 同一根线上"半截粗半截细"正是这条漏的。显式更宽的笔与虚线
    // （拉线预览、刻线、表头装饰）照旧不动。
    const bool live = LiveView();
    const qreal w = live ? 3.0 : WireStrokeWidth(saved.color());
    if(w > saved.widthF() && saved.style() == Qt::SolidLine &&
       saved.widthF() <= (live ? 2.01 : 1.01)) {
        QPen p(saved);
        p.setWidthF(w);
        Hcr->setPen(p);
        Hcr->drawLine(ln);
        Hcr->setPen(saved);
        return;
    }
    Hcr->drawLine(ln);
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
    StrokeWireLine(Hcr, QLineF(x0, y0, x1, y1));
    if(y0 == y1) NoteWireSpan(y0, x0, x1);
    else if(x0 == x1) NoteWireSpanV(x0, y0, y1);
}
void DrawWidget::DrawLineF(PainterPtr Hcr, qreal sx, qreal sy, qreal dx,qreal dy)
{
    qreal x0 = sx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    qreal y0 = sy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    qreal x1 = dx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    qreal y1 = dy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    if(m_cullActive) {
        const QRectF box(QPointF(qMin(x0, x1) - 2.0, qMin(y0, y1) - 2.0),
                         QPointF(qMax(x0, x1) + 2.0, qMax(y0, y1) + 2.0));
        if(!m_cullRect.intersects(box.toAlignedRect()))
            return;
    }
    StrokeWireLine(Hcr, QLineF(x0, y0, x1, y1));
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

        BOOL hiOk = !((LiveView() && (powered)) || ThisHighlighted);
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
    // P3：逐梯级深度指纹作废 —— 下一次绘制按新内容重算（只算一次，之后
    // 滚动/悬停/覆盖层刷新复用同一批指纹）。**不要**在这里直接重建：那会让
    // 每次编辑都立刻付一遍 O(模型) 哈希，而多数编辑后只重绘一两次。
    m_rungFPValid = false;
    m_matrixValid = false;   // 显示矩阵要按新内容整幅重建
    // 内容一变，走线段的几何就可能变；而且改内容的那些路径（键盘走格、菜单插入、
    // 撤销/重做、删元件）多半同时动了插入锚点。线选中一律自动解除 —— 否则它会
    // 一直把元件选中态压着不画，看起来像"元件选不中了"。
    // 注意：点选走线的入口要先 MarkContentDirty 再 SelectWireAt，不能反。
    m_wireSelActive = false;
    // F7 在线更改外圈的 diff 要跟着内容重算（它不能用 LayoutEpoch 判，见成员注释）
    m_onlineDiffEpoch = kOnlineDiffEpochStale;
    // 引脚引线的选中（m_pinSelBox）与扩展实参行（m_extraSelBox）同口径：**不在这里清**，
    // 否则 update()/repaint() 包装会把刚点中的引脚态当场抹掉；裸指针风险由 paintEvent 的
    // 结构世代守卫与使用前 ContainsLeaf 校验共同兜底，点击空白/元素时走 ClearWireSelection。
    // 扩展实参行的选中（m_extraSelBox）**不在这里清**：本函数被 update()/repaint()
    // 的包装每次都调，清了的话点选那一枪刚设上就没了（F2 点行永远选不中）。
    // 它的裸指针风险由结构世代兜：paintEvent 里看到 StructGen 变了才摘（撤销换栈/
    // 装载/删盒都会整棵重建，见下面 ClearStaleRawSelections 的注释）。
    // 插入点目标同样要跟着作废：m_spotTarget 是模型里的 ElemLeaf*，撤销/重做/
    // 装载会整棵重建模型把旧叶释放掉，而 DrawInsertMarkers 每帧都要拿它算
    // LeafPixelRect —— 留着就是悬垂指针，下一次重绘直接读已释放内存（⑩(c) 那个
    // 间歇段错误：日志总是停在 spot_yellow 一连串 mc->Undo() 之后）。清掉是安全
    // 的一侧：拖动中每次 mouseMoveEvent 都会重跑 ProbeSpot 把标记补回来。
    ClearSpot();
    // 结构世代已变时，活动拖拽手势里持有的裸叶指针可能悬垂，立即作废手势状态。
    if(Circuit *cirDirty = _control ? _control->GetCircuit() : nullptr) {
        if(cirDirty->StructGen() != m_extraSelStructGen) {
            m_feedPinPress = m_feedPinDrag = false;
            m_feedPinBox = nullptr;
            m_feedPinFromRow = m_feedPinToRow = -1;
            m_feedPinValid = false;
            m_feedPinSelfHit = false;
            m_inputDragPress = m_inputDrag = false;
            m_inputDragBox = nullptr;
            m_inputDragToIdx = -1;
            m_inputDragValid = false;
            m_inputDragMarkN = 0;
            m_inputDragMarkHit = -1;
            m_rungPressRung = -1;
            m_rungPressPos = QPoint(-1, -1);
            m_rungDrag = false;
            m_netDropActive = false;
            m_netBeforeRung = -1;
            m_moveDrag = false;
            m_moveMulti = false;
            m_moveLeaf = nullptr;
            m_dropCell = QRect();
            m_pressOnElem = false;
            m_wirePressPos = QPoint(-1, -1);
            ResetWireDrag();
            ClearGhost();
            EnsureAutoScroll(false);
        }
    }
    // CODESYS NWLTextCell：文字单元的选中态（m_textSelBox）与就地编辑面板
    // （m_textEditBox）同样是 ElemLeaf*，走上面同一条理由。分两种收法：
    //   · 选中态：直接清 —— 只影响一层高亮；
    //   · 编辑面板：**收掉但不写回**（EndTextCellEdit(false)）—— 内容既然作废，
    //     编辑目标可能已经不存在（撤销/装载/喂养重建），提交就是往悬垂叶上写。
    //     用户看到的等价于"Esc"，比写坏数据或崩掉温和。
    if(textCellEditing()) EndTextCellEdit(false);
    ClearTextCellSel();
    // 表头编辑框：只有"它编辑的那一级不在了 / 模型整棵换过"才收（避免停留在旧坐标）。
    // 普通内容脏化与外观更新**不许**收 —— 本函数被 update()/repaint() 包装每次都调，
    // 原来无条件 hide() 的后果是：主题热更新、光标风格/操作数尺寸变更都会把用户正在
    // 输入的程序段名/注释静默丢掉（不提交也不提示）。
    // StartRungTextEdit 自身首次 repaint() 时 m_rungEdit 尚未 show()，不受影响。
    if(m_rungEditIdx >= 0 && m_rungEdit != nullptr && m_rungEdit->isVisible()) {
        Circuit *cirNow = _control ? _control->GetCircuit() : nullptr;
        const bool gone = cirNow == nullptr
                          || m_rungEditIdx >= cirNow->Plc()->numRungs
                          || cirNow->StructGen() != m_rungEditStructGen;
        if(gone) {
            m_rungEditIdx = -1;
            m_rungEdit->hide();
        }
    }
}

//-----------------------------------------------------------------------------
// 纯外观脏化（批 BV）：配色/画刷换了，但几何、显示矩阵、逐梯级指纹都没变。
// 走 MarkContentDirty 会整幅作废矩阵（32×512）+ 12 张登记表并按程序规模重跑一遍
// 提交 —— 改一次主题的代价不该与程序大小成正比，更不该顺手把正在进行的就地编辑
// 收掉。这里只作废离屏缓冲。
//-----------------------------------------------------------------------------
void DrawWidget::MarkAppearanceDirty(void)
{
    m_bufValid = QRegion();
    m_bufVersion = 0;
    QWidget::update();
}

// G11 真·局部失效（声明处有完整注释）。脏槽位指针来自 Simulate 的差分台账
void DrawWidget::MonitorRepaint(const std::set<BOOL *> &powDirty, bool varDirty)
{
    if(varDirty || powDirty.empty() || !m_bufEnabled || !m_cullEnabled
       || m_bufRect.isEmpty()) {
        m_bufValid = QRegion();   // 定位不了：可见区整体重画（缓冲内）
    } else {
        Circuit *cir = _control ? _control->GetCircuit() : nullptr;
        // 逐格收区域，**不要**先 union 成一个大矩形：两个翻转叶隔着半屏时，union
        // 会把中间那一大片一起作废，一次翻转就挖掉大半个离屏缓冲（仿真跑起来后
        // 每 25ms 一次，代价直接体现为掉帧）。
        QRegion dirty;
        if(cir != nullptr) {
            // R2：仅在电路或内容版本变化时重建 poweredAfter -> (i,j) 倒排索引，
            // 25ms 仿真热路径按 O(|powDirty|) 直查，消除 32x512 全矩阵扫描。
            const quint64 editGen = static_cast<quint64>(cir->EditGen());
            if(m_powIndexCir != cir || m_powIndexEditGen != editGen ||
               m_powIndexContentVer != m_contentVersion) {
                m_powCellIndex.clear();
                auto &dm = cir->GetDisplayMatrix();
                for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
                    for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
                        ElemLeaf *m = dm[i][j];
                        if(m != nullptr)
                            m_powCellIndex[&m->poweredAfter].emplace_back(i, j);
                    }
                }
                m_powIndexCir = cir;
                m_powIndexEditGen = editGen;
                m_powIndexContentVer = m_contentVersion;
            }
            const int padX = qRound(1.5*POS_WIDTH*FONT_WIDTH);
            for(const BOOL *ptr : powDirty) {
                const auto it = m_powCellIndex.find(ptr);
                if(it == m_powCellIndex.end()) continue;
                for(const auto &ij : it->second) {
                    // 跨格线段、母线引入段、框外实参/值方块：横竖各让出一段
                    dirty += QRegion(CellRectPx(ij.first, ij.second).adjusted(
                        -padX, -FONT_HEIGHT, padX, FONT_HEIGHT));
                }
            }
        }
        if(dirty.isEmpty()) {
            // 槽位对不上任何登记叶（空梯级门控翻转、折叠网络等）：保守整幅
            m_bufValid = QRegion();
        } else {
            m_bufValid -= dirty;
        }
    }
    QWidget::repaint();   // 同步直绘：绕开 UpdateRequest 兜底（那条路 bump 内容版本）
}

void DrawWidget::update() { if(qEnvironmentVariableIsSet("LD_TRACE_CLICK")) std::fprintf(stderr, "click_dbg wrapper update()\n"); MarkContentDirty(); QWidget::update(); }
void DrawWidget::update(const QRect &r) { if(qEnvironmentVariableIsSet("LD_TRACE_CLICK")) std::fprintf(stderr, "click_dbg wrapper update(QRect)\n"); MarkContentDirty(); QWidget::update(r); }
void DrawWidget::update(const QRegion &r) { if(qEnvironmentVariableIsSet("LD_TRACE_CLICK")) std::fprintf(stderr, "click_dbg wrapper update(QRegion)\n"); MarkContentDirty(); QWidget::update(r); }
void DrawWidget::update(int x, int y, int w, int h)
{
    if(qEnvironmentVariableIsSet("LD_TRACE_CLICK")) std::fprintf(stderr, "click_dbg wrapper update(int)\n");
    MarkContentDirty();
    QWidget::update(x, y, w, h);
}
void DrawWidget::repaint() { if(qEnvironmentVariableIsSet("LD_TRACE_CLICK")) std::fprintf(stderr, "click_dbg wrapper repaint()\n"); MarkContentDirty(); QWidget::repaint(); }
void DrawWidget::repaint(const QRect &r) { if(qEnvironmentVariableIsSet("LD_TRACE_CLICK")) std::fprintf(stderr, "click_dbg wrapper repaint(QRect)\n"); MarkContentDirty(); QWidget::repaint(r); }
void DrawWidget::repaint(const QRegion &r) { if(qEnvironmentVariableIsSet("LD_TRACE_CLICK")) std::fprintf(stderr, "click_dbg wrapper repaint(QRegion)\n"); MarkContentDirty(); QWidget::repaint(r); }
void DrawWidget::repaint(int x, int y, int w, int h)
{
    if(qEnvironmentVariableIsSet("LD_TRACE_CLICK")) std::fprintf(stderr, "click_dbg wrapper repaint(int)\n");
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
    // LD 断点暂停中：F10/F11（单周期/单步）也要从宿主窗口的调试动作那里抢
    // 过来 —— 那两个动作作用在 ST/设备会话上，而画布暂停时按键意图是 LD
    // 画布自己的单周期/单步（见 keyPressEvent 的 F10/F11 分支）。
    if(event->type() == QEvent::ShortcutOverride) {
        Simulate *simOv = _control->GetSimulate();
        if(simOv != nullptr && simOv->BreakpointPaused()) {
            QKeyEvent *keF = static_cast<QKeyEvent *>(event);
            if((keF->key() == Qt::Key_F10 || keF->key() == Qt::Key_F11) &&
               !keF->modifiers()) {
                event->accept();
                return true;
            }
        }
    }
    // F9: the editor keeps "connect & run" on F9 as a window-level shortcut; on the canvas the key
    // means "toggle breakpoint" (keyPressEvent case F9, element first) -- the same steal the FBD/SFC
    // canvases do. 批BR：在线监视态**照样抢**（断点是那台在线应用的属性，CODESYS 的断点表
    // 就挂在 onlineApplication 上；工具条提示语也写着"画布上按 F9 是切换断点"）。
    // 只有本机仿真态不抢：那边另有一套画布内 F10/F11 步进，F9 归窗口。
    if(event->type() == QEvent::ShortcutOverride) {
        QKeyEvent *keF9 = static_cast<QKeyEvent *>(event);
        if(keF9->key() == Qt::Key_F9 && !keF9->modifiers() &&
           !_control->IsSimulate()) {
            event->accept();
            return true;
        }
    }
    if(event->type() == QEvent::ShortcutOverride) {
        QKeyEvent *keZ = static_cast<QKeyEvent *>(event);
        // 缩放与放大镜快捷键：避免被工具栏/菜单上的 +/- 运算指令快捷键抢走
        if((keZ->modifiers() & Qt::ControlModifier) &&
           !(keZ->modifiers() & Qt::AltModifier) &&
           (keZ->key() == Qt::Key_0 || keZ->key() == Qt::Key_Equal ||
            keZ->key() == Qt::Key_Plus || keZ->key() == Qt::Key_Minus)) {
            event->accept();
            return true;
        }
        if((keZ->modifiers() & (Qt::ControlModifier | Qt::AltModifier)) ==
               (Qt::ControlModifier | Qt::AltModifier) &&
           keZ->key() == Qt::Key_M) {
            event->accept();
            return true;
        }
    }
    // 导线选中或扩展实参行选中时把 Del 从"删除元件"的 QAction 快捷键那里抢过来
    //（ShortcutOverride 先于 QAction 快捷键触发），改走导线/扩展行删除语义
    if(event->type() == QEvent::ShortcutOverride &&
       !_control->IsSimulate() && !_control->IsMonitor()) {
        QKeyEvent *ke = static_cast<QKeyEvent *>(event);
        // TextCell 选中态（未展开输入框）：把直接键入的可打印字符与 Esc/Enter
        // 从单字母元件 QAction（C/L/O/F/M/N 等）抢回来，避免打字变插元件
        if(!textCellEditing() && m_textSelBox != nullptr) {
            const bool noCtrlAlt = !(ke->modifiers() & (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier));
            if(noCtrlAlt && (ke->key() == Qt::Key_Escape || ke->key() == Qt::Key_Return ||
                             ke->key() == Qt::Key_Enter ||
                             (!ke->text().isEmpty() && ke->text().at(0).isPrint()))) {
                event->accept();
                return true;
            }
        }
        const bool extraRowLive = (m_extraSelBox != nullptr &&
                                   _control->GetCircuit() != nullptr &&
                                   _control->GetCircuit()->StructGen() == m_extraSelStructGen);
        if((HasWireSelection() || extraRowLive) &&
           ke->key() == Qt::Key_Delete && !ke->modifiers()) {
            event->accept();
            return true;
        }
        // 选中的是"位输入引脚引线"时，Ctrl+K（插入触点）也不再走 QAction：
        // 改成"把这个 BOOL 形参变成挂触点的喂养支路"（见 keyPressEvent）
        const bool pinSelLive = (HasPinSelection() &&
                                 _control->GetCircuit() != nullptr &&
                                 _control->GetCircuit()->StructGen() == m_pinSelStructGen);
        if(pinSelLive && ke->key() == Qt::Key_K &&
           (ke->modifiers() & Qt::ControlModifier) &&
           !(ke->modifiers() & ~Qt::ControlModifier)) {
            event->accept();
            return true;
        }
        // 导线选中或两段式分支已武装时，抢占裸 B 键，避免被 StCallAddInputMenu 的全局 B 快捷键截走
        if((HasWireSelection() || m_branchArm) && ke->key() == Qt::Key_B &&
           !ke->modifiers()) {
            event->accept();
            return true;
        }
    }
    return QWidget::event(event);
}

bool DrawWidget::WantsDeleteKey() const
{
    if(_control == nullptr || _control->IsSimulate() || _control->IsMonitor())
        return false;
    const bool extraRowLive = (m_extraSelBox != nullptr &&
                               _control->GetCircuit() != nullptr &&
                               _control->GetCircuit()->StructGen() == m_extraSelStructGen);
    return HasWireSelection() || extraRowLive;
}

QString DrawWidget::DragOutOperandAt(const QPoint &contentPos) const
{
    if(const TextCellHit *cell = TextCellAt(QPointF(contentPos))) {
        if(cell->kind != 0 && !cell->text.trimmed().isEmpty())
            return cell->text.trimmed();
    }
    const QString mon = MonitorNameAt(QPointF(contentPos)).trimmed();
    if(!mon.isEmpty()) return mon;
    if(_control == nullptr || _control->GetCircuit() == nullptr) return QString();
    int gx = -1, gy = -1;
    const_cast<DrawWidget*>(this)->PosToGrid(contentPos, &gx, &gy);
    Circuit *cir = _control->GetCircuit();
    ElemLeaf *leaf = cir->ConnectableLeafAt(gx, gy);
    if(leaf == nullptr) return QString();
    const int which = cir->GetDisplayMatrixWhich()[gx][gy];
    const char *src = nullptr;
    switch(which) {
    case ELEM_CONTACTS: src = leaf->d.contacts.name; break;
    case ELEM_COIL:     src = leaf->d.coil.name; break;
    case ELEM_TON:
    case ELEM_TOF:
    case ELEM_RTO:      src = leaf->d.timer.name; break;
    case ELEM_CTU:
    case ELEM_CTD:
    case ELEM_CTC:      src = leaf->d.counter.name; break;
    case ELEM_RES:      src = leaf->d.reset.name; break;
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING: src = leaf->d.oneShot.name; break;
    case ELEM_ST_CALL:
        src = (leaf->d.stCall.instance[0] != '\0') ? leaf->d.stCall.instance
                                                   : leaf->d.stCall.pou;
        break;
    default: break;
    }
    return (src != nullptr && src[0] != '\0') ? QString::fromUtf8(src).trimmed() : QString();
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
    // 就地编辑框的字号/几何按开编时的缩放算死：缩放后要么错位，要么被下面的
    // MarkContentDirty 当作"模型已变"直接丢掉（用户刚敲的字会没）。先提交再
    // 缩放 —— 等同"点了别处"，内容不丢，也不留错位的面板。
    if(textCellEditing()) CommitTextCellEdit();
    if(m_rungEditIdx >= 0) CommitRungTextEdit();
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
        const int dy = (event->angleDelta().y() != 0) ? event->angleDelta().y()
                                                      : event->pixelDelta().y();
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

            // 按 angleDelta 比例连续缩放：标准鼠标一格(±120)精确保持 1.1x，
            // 精密触控板小幅增量(如 ±30)平滑微调，单次上限钳制在 ±240(±2 格)内防过冲。
            const double steps = qBound(-240, dy, 240) / 120.0;
            const double factor = std::pow(1.1, steps);
            SetZoom(m_zoom * factor);

            const int hTarget = qRound(content.x() * m_zoom - inViewport.x());
            const int vTarget = qRound(content.y() * m_zoom - inViewport.y());
            // 同步更新滚动条（可见态下 resize 已即时刷新滚动区范围，消除 1 帧锚点跳动）；
            // 若滚动范围尚未更新完（目标被旧 range 钳住），由下一拍 singleShot 兜底补齐。
            bool needDeferred = false;
            if(hb != nullptr) {
                hb->setValue(hTarget);
                if(hb->value() != qBound(hb->minimum(), hTarget, hb->maximum()) ||
                   (hTarget > hb->maximum() && m_zoom > oldZoom))
                    needDeferred = true;
            }
            if(vb != nullptr) {
                vb->setValue(vTarget);
                if(vb->value() != qBound(vb->minimum(), vTarget, vb->maximum()) ||
                   (vTarget > vb->maximum() && m_zoom > oldZoom))
                    needDeferred = true;
            }
            if(needDeferred) {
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
    if((event->modifiers() & Qt::ShiftModifier) &&
       !(event->modifiers() & Qt::ControlModifier)) {
        QScrollArea *sa = _control ? _control->GetScrollArea() : nullptr;
        QScrollBar *hb = sa ? sa->horizontalScrollBar() : nullptr;
        const int delta = event->angleDelta().y() != 0 ? event->angleDelta().y()
                                                       : event->angleDelta().x();
        if(hb != nullptr && delta != 0) {
            const int step = qMax(FONT_WIDTH * 6, hb->singleStep() * 3);
            hb->setValue(hb->value() + (delta > 0 ? -step : step));
            event->accept();
            return;
        }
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
//---- P3 增量重建（2026-10-09）：逐梯级深度指纹 ---------------------------------
// 布局缓存的失效粒度从"全局内容版本"改成"逐梯级深度指纹"。全局版本号一起编辑
// 让所有梯级失配（改一个触点也整幅重排），而缩放/悬停/仿真刷新这些"几何全局量"
// 才真的与具体梯级无关。这里把两者分开：
//   · 全局项（LayoutEpoch）：光标/仿真/编辑态/尺寸/列宽/光标风格/缩放；
//   · 逐梯级项（m_rungFP）：该级整棵子树的**载荷**——递归到每个叶，叶按类型的
//     名字与标志全进哈希。
// 为什么不能浅：2026-10-08 记过"浅指纹只哈希 count/name/标志位，逮不住 AddLeafWorker
// 的占位符原地替换（指针与 count 都不变）"，缓存命中旧布局 → 模型已变画面不动
// （ld_operand_drop 实测）。所以叶的载荷必须逐字段进哈希，且**新加的叶字段会
// 自动进哈希**（按类型逐字段写死的那份）——这一点写测试时别绕过。
// 指纹只在"内容可能变过"时重算（MarkContentDirty 置脏 + 梯级数/指针变化），
// 滚动/悬停/覆盖层刷新一次都不算：这正是增量收益的来源。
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

// 叶的载荷指纹：按类型逐字段。新增叶字段时在这里补一项 —— 漏了就是"改了不重排"。
// 只覆盖**版面相关**的字段：名字/目标/实参/引脚表/各类标志位。视图态
// （selectedState/poweredAfter）不进指纹：它们由绘制层每帧从模型读，不改变几何，
// 且选中态每帧都变，进了会让每次点选都触发整幅重排。
static void MixHashLeaf(quint64 &h, int which, ElemLeaf *leaf)
{
    if(leaf == nullptr) { h = MixHash(h, 0xdeadbeefULL); return; }
    h = MixHash(h, (unsigned)which);
    switch(which) {
    case ELEM_CONTACTS:
        h = MixHashStr(h, leaf->d.contacts.name, MAX_NAME_LEN);
        h = MixHash(h, leaf->d.contacts.negated ? 1u : 0u);
        h = MixHash(h, leaf->d.contacts.rising  ? 1u : 0u);
        h = MixHash(h, leaf->d.contacts.falling ? 1u : 0u);
        break;
    case ELEM_COIL:
        h = MixHashStr(h, leaf->d.coil.name, MAX_NAME_LEN);
        h = MixHash(h, leaf->d.coil.negated    ? 1u : 0u);
        h = MixHash(h, leaf->d.coil.setOnly    ? 1u : 0u);
        h = MixHash(h, leaf->d.coil.resetOnly  ? 1u : 0u);
        h = MixHash(h, leaf->d.coil.rising     ? 1u : 0u);
        h = MixHash(h, leaf->d.coil.falling    ? 1u : 0u);
        break;
    case ELEM_TON: case ELEM_TOF: case ELEM_RTO:
        h = MixHashStr(h, leaf->d.timer.name, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.timer.delay, MAX_NAME_LEN);
        break;
    case ELEM_RES:
        h = MixHashStr(h, leaf->d.reset.name, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.reset.noEN);
        break;
    case ELEM_RS:
        h = MixHashStr(h, leaf->d.rs.name, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.rs.set, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.rs.reset, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.rs.q, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.rs.noEN);
        break;
    case ELEM_MOVE:
        h = MixHashStr(h, leaf->d.move.src, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.move.dest, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.move.noEN);
        break;
    case ELEM_CONV:
        h = MixHashStr(h, leaf->d.conv.in, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.conv.out, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.conv.src, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.conv.dst, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.conv.noEN);
        break;
    case ELEM_EXEC:
        // 盒内 ST 代码直接决定框体高度（预览行数）与宽度，必须进指纹，
        // 否则改完代码画布不重排（框还是旧高度、插入标记还是旧位置）
        h = MixHashStr(h, leaf->d.exec.code, EXEC_CODE_LEN);
        h = MixHash(h, (unsigned)leaf->d.exec.noEN);
        break;
    case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV:
    case ELEM_SHL: case ELEM_SHR: case ELEM_ROL: case ELEM_ROR:
    case ELEM_AND: case ELEM_OR: case ELEM_XOR: case ELEM_NOT:
    case ELEM_NEG: case ELEM_MOD:
        h = MixHashStr(h, leaf->d.math.op1, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.math.op2, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.math.dest, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.math.noEN);
        // F2/F3（可扩展输入：extraCount/extraFold/extraIn[][]）也进指纹 ——
        // 加减一个输入、折叠开关都要改变版面。
        h = MixHash(h, (unsigned)leaf->d.math.extraCount);
        h = MixHash(h, (unsigned)leaf->d.math.extraFold);
        for(int i = 0; i < MAX_BOX_EXTRA_INS; i++)
            h = MixHashStr(h, leaf->d.math.extraIn[i], MAX_NAME_LEN);
        break;
    case ELEM_EQU: case ELEM_NEQ: case ELEM_GRT: case ELEM_GEQ:
    case ELEM_LES: case ELEM_LEQ:
        h = MixHashStr(h, leaf->d.cmp.op1, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.cmp.op2, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.cmp.noEN);
        break;
    case ELEM_CTU: case ELEM_CTD: case ELEM_CTC:
        h = MixHashStr(h, leaf->d.counter.name, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.counter.max, MAX_NAME_LEN);
        break;
    case ELEM_SHIFT_REGISTER:
        h = MixHashStr(h, leaf->d.shiftRegister.name, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.shiftRegister.stages);
        break;
    case ELEM_LOOK_UP_TABLE:
        h = MixHashStr(h, leaf->d.lookUpTable.dest, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.lookUpTable.index, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.lookUpTable.count);
        h = MixHash(h, leaf->d.lookUpTable.editAsString ? 1u : 0u);
        for(int i = 0; i < leaf->d.lookUpTable.count && i < MAX_LOOK_UP_TABLE_LEN; i++)
            h = MixHash(h, (quint64)(unsigned short)leaf->d.lookUpTable.vals[i]);
        h = MixHash(h, (unsigned)leaf->d.lookUpTable.noEN);
        break;
    case ELEM_RANGE:
        h = MixHashStr(h, leaf->d.range.min, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.range.max, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.range.base, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.range.op, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.range.noEN);
        break;
    case ELEM_ST_CALL:
        h = MixHashStr(h, leaf->d.stCall.pou, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.stCall.instance, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.stCall.mapping, ST_CALL_MAPPING_LEN);
        h = MixHashStr(h, leaf->d.stCall.outPin, MAX_NAME_LEN);
        h = MixHash(h, leaf->d.stCall.hideUnused ? 1u : 0u);
        break;
    case ELEM_SERVO_MOVE: case ELEM_SERVO_HOME: case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG: case ELEM_SERVO_STOP:
        h = MixHashStr(h, leaf->d.servo.name, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.axis, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.abs, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.position, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.speed, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.acc, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.dec, MAX_NAME_LEN);
        break;
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
        h = MixHashStr(h, leaf->d.oneShot.name, MAX_NAME_LEN);
        break;
    case ELEM_JMP: case ELEM_LBL: case ELEM_RET:
        h = MixHashStr(h, leaf->d.jmp.name, MAX_NAME_LEN);
        break;
    case ELEM_COMMENT:
        h = MixHashStr(h, leaf->d.comment.str, MAX_COMMENT_LEN);
        break;
    default:
        break;
    }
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
        // rungPowered 不进指纹：带电翻转由 Simulate 差分驱动 MonitorRepaint
        // （挖缓冲有效区）接管；放进来会让布局纪元随带电翻转搅动 —— 布局
        // （几何）不依赖带电态，每次翻转重建全部梯级布局是纯浪费。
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
    h = MixHash(h, LiveView() ? 0x88u : 0u);
    h = MixHash(h, (quint64)(unsigned)(m_rungEditIdx + 1));
    h = MixHash(h, m_rungEditIsComment ? 0x100u : 0u);
    h = MixHash(h, (quint64)(unsigned)width());
    h = MixHash(h, (quint64)(unsigned)height());
    h = MixHash(h, (quint64)(unsigned)LdmPosWidth());
    h = MixHash(h, (quint64)(unsigned)LdmPosHeight());
    return h;
}

//-----------------------------------------------------------------------------
// A-3: buffer-validity input for the Above-pass riders. The insert cursor and
// the online diff rings are buffer content now (DrawRungAboveDeco), so the
// states that only affect THEM must still invalidate the buffer: the three
// gesture flags flip without any model change (drag start / cancel), the
// cursor style and live-view state come from the editor, and a diff-set size
// change is cheap insurance. Selection / sim / edit state already ride
// ContentFingerprint; the diff contents are epoch-driven via RenderLadder.
//-----------------------------------------------------------------------------
quint64 DrawWidget::AboveDecoFingerprint(void) const
{
    quint64 h = 1469598103934665603ULL;
    h = MixHash(h, m_moveDrag ? 0x11u : 0u);
    h = MixHash(h, m_wireWireMode ? 0x22u : 0u);
    h = MixHash(h, m_rubberActive ? 0x33u : 0u);
    h = MixHash(h, EditorServices::IsLdCursorStyle() ? 0x44u : 0u);
    h = MixHash(h, LiveView() ? 0x55u : 0u);
    h = MixHash(h, (quint64)(unsigned)m_onlineDiff.size());
    return h;
}

// 元素树递归哈希：串联 / 并联 / 叶三类。与 MixHashLeaf 合起来就是"单梯级的
// 整棵子树载荷"——版面相关的任何一处改动都会改变它。
static void MixHashElem(quint64 &h, int which, void *any)
{
    h = MixHash(h, (quint64)(unsigned)which);
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        if(s == nullptr) { h = MixHash(h, 0x1111ULL); return; }
        h = MixHash(h, (quint64)(unsigned)s->count);
        for(int i = 0; i < s->count && i < MAX_ELEMENTS_IN_SUBCKT; i++)
            MixHashElem(h, s->contents[i].which, s->contents[i].d.any);
    } else if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        if(p == nullptr) { h = MixHash(h, 0x2222ULL); return; }
        h = MixHash(h, (quint64)(unsigned)p->count);
        // P5b：喂养腿↔引脚的映射决定版面（支路接哪一行），必须进指纹
        h = MixHash(h, (quint64)(unsigned)p->feedLegs);
        for(int k = 0; k < p->feedLegs && k < LD_FEED_MAX_LEGS; k++) {
            h = MixHash(h, (quint64)(unsigned)p->feedPin[k].row);
            h = MixHashStr(h, p->feedPin[k].formal, MAX_NAME_LEN);
        }
        for(int k = 0; k < p->count && k < MAX_ELEMENTS_IN_SUBCKT; k++)
            MixHashElem(h, p->contents[k].which, p->contents[k].d.any);
    } else if(which == ELEM_COMMENT) {
        ElemLeaf *l = static_cast<ElemLeaf *>(any);
        if(l != nullptr) h = MixHashStr(h, l->d.comment.str, MAX_COMMENT_LEN);
    } else {
        MixHashLeaf(h, which, static_cast<ElemLeaf *>(any));
    }
}

// 单梯级的深度指纹：梯级指针 + 梯级级标志（折叠/注释显隐/禁用/标题/注释）
// + 整棵子树的载荷（见 MixHashElem）。**不含**视图态（选中/能量）。
quint64 DrawWidget::RungFingerprint(const ElemSubcktSeries *rg) const
{
    quint64 h = 1469598103934665603ULL;
    h = MixHash(h, (quint64)(quintptr)rg);
    if(rg == nullptr) return h;
    h = MixHash(h, (quint64)(unsigned)rg->count);
    h = MixHash(h, rg->collapsed    ? 0x22u : 0u);
    h = MixHash(h, rg->commentShown ? 0x44u : 0u);
    h = MixHash(h, rg->disabled     ? 0x55u : 0u);
    h = MixHashStr(h, rg->name, MAX_NAME_LEN);
    h = MixHashStr(h, rg->comment, MAX_COMMENT_LEN);
    for(int i = 0; i < rg->count && i < MAX_ELEMENTS_IN_SUBCKT; i++)
        MixHashElem(h, rg->contents[i].which, rg->contents[i].d.any);
    return h;
}

void DrawWidget::EnsureRungFingerprints()
{
    PlcProgram *plc = _control ? _control->GetProg() : nullptr;
    const int n = (plc != nullptr) ? plc->numRungs : 0;
    // 三重触发：内容脏（MarkContentDirty）/ 梯级数变 / **浅指纹变过**。
    // 第三条是保留 2026-10-08 那条兜底：外部入口直改模型（不走 update/repaint）
    // 时 m_contentVersion 不变，那一轮就是靠浅指纹发现"有东西变了"。浅指纹只看得
    // 见梯级级字段，看不见叶内改动；叶内改动由深度指纹负责 —— 但深度指纹只在
    // 这里重算，所以两条必须同时兜住，缺一条就是"模型已变、画面不动"。
    if(m_rungFPValid && (int)m_rungFP.size() == n
       && m_frameFingerprint == m_fpAtRungRebuild)
        return;
    m_rungFP.assign((size_t)qMax(n, 0), 0ULL);
    for(int i = 0; i < n && i < MAX_RUNGS; i++)
        m_rungFP[(size_t)i] = RungFingerprint(plc->rungs[i]);
    m_rungFPValid = true;
    m_fpAtRungRebuild = m_frameFingerprint;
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
    nb.fill(QColor(LiveView() ? HighlightColours.simBg : HighlightColours.bg));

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
    QElapsedTimer _regTraceT;   // 临时追踪（LD_TRACE_REGS）
    _regTraceT.start();
    m_cullRect = cull;
    m_cullActive = m_cullEnabled;

    /// now figure out how we should draw the ladder logic
    // 最宽梯级单独留一份：cx 只是**最后一级**的终点，末尾 resize 用它定宽会把
    // 更宽的前几级和右母线裁在窗口外（画面右侧"没渲染"）。ColsAvailable 会被
    // 屏幕列数撑大，不能拿来当内容宽度。
    const int widestRowCols = ProgCountWidestRow();
    ColsAvailable = widestRowCols;
    if(ColsAvailable < ScreenColsAvailable()) {
        ColsAvailable = ScreenColsAvailable();
    }
    auto plc = _control->GetProg();
    if(plc == nullptr) {
        Hcr->fillRect(cull, LiveView() ? HighlightColours.simBg
                                       : HighlightColours.bg);
        m_cullActive = false;
        return;
    }

    bool walkAll = fullWalk || (int)m_rungHeaders.size() != plc->numRungs;
    if(walkAll) {
        auto& DisplayMatrix = _control->GetCircuit()->GetDisplayMatrix();
        memset(DisplayMatrix, 0, sizeof(DisplayMatrix));
        // 类型登记表与矩阵必须一起清：只清矩阵会留下"which 在、leaf 空"的
        // 残格（布局收缩后不再被登记的旧格），点击路径拿它当真元件选中就是
        // 空指针（用户实测：喂养支路生成后点线闪退）
        auto& DisplayMatrixWhich =
            _control->GetCircuit()->GetDisplayMatrixWhich();
        memset(DisplayMatrixWhich, 0, sizeof(DisplayMatrixWhich));
        _control->GetCircuit()->ResetColPhys();   // 可变列宽表随矩阵一起重建
        m_rungTooWideReported = false;   // 整幅重建 = 新一轮点名窗口
        SelectionActive = FALSEQ;
        SelectedPxRect = QRect();
        ClearRegistries(plc->numRungs);   // 9 张登记表：唯一清空点
        // 登记重建趟必须**整幅跑**：登记表描述"哪里可以点/拖"的几何，必须覆盖
        // 全文档 —— 局部帧（小暴露区、分幅重绘）里的早退会让区外的元件/走线
        // 根本进不了表，之后任何区外点击（合成探针或真实鼠标）都落空。历史上
        // `wire_select_vertical` / `box_bool_to_wire_pinwire` 的时红时绿就是
        // "某次局部帧把整表洗成一小片"：同模型同坐标，点得中与否取决于上一帧
        // 暴露了哪块区域。像素不会被多画 —— painter 在调用方已按 rr（缓冲路径）
        // 或 exposed（直画路径）设好裁剪，整幅 cull 只是不让原语在登记趟早退。
        m_cullRect = QRect(-100000, -100000, 2000000, 2000000);
    }

    // F7: 在线更改外圈的基线重算。外圈自 A-3 起是缓冲内容（随梯级的 Above 层
    // 落笔），重算因此必须在整幅落笔之前 —— 落笔趟里才能拿到新鲜的 diff；
    // 纪元未变的常规帧这里只花两次整数比较。
    RefreshOnlineDiff();

    // P6c：分幅重绘（!walkAll）不重建登记表 —— 本趟只是把裁剪区内的梯级重画一遍，
    // 这些梯级的登记项在上一次整幅重建里已经齐了（walkAll 那趟强制画全所有梯级），
    // 重复 append 只会让表一轮轮变长。画前记尺寸、画完截断：登记产出严格跟随整幅
    // 重建这一趟 —— 与显示矩阵、布局缓存同一次触发（内容版本变了才整幅）。
    const LdRegSizes regSizes = SaveRegSizes();

    // 背景只铺本次落笔范围：范围之外的像素要么已经在缓冲里，要么不可见
    Hcr->fillRect(cull, LiveView() ? HighlightColours.simBg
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
            // 可变列宽：每个梯级先量宽（被方块覆盖且没有非方块元素占着的列按内容收窄），
            // 画完把列表提交成该梯级各行共用的"逻辑列 → 物理字符起点"表。
            // P2 起有两路（整级判定、级内不混用）：
            //   新路径：布局产物（按级缓存）→ 分层落笔（PaintRungLayout）；
            //   旧路径：原流程不动；LD_LAYOUT=0 可强制全旧（新旧对拍用）。
            // 两路像素口径一致 —— 落笔委托同一批绘制函数、同一组入参。
            bool laidOut = false;
            if(LdLayoutLevel() > 0 && RungFullyMigrated(rg)) {
                if((int)m_rungLayouts.size() != plc->numRungs)
                    m_rungLayouts.assign((size_t)plc->numRungs, LdRungLayout());
                if(!RungLayoutUsable(m_rungLayouts[i], rg, i, rh.bodyTopRow))
                    BuildRungLayout(Hcr, i, rg, rh.bodyTopRow);
                // P6a：登记与列宽表都由布局产物提交，落笔趟只出像素（PaintRungLayout
                // 里 m_paintingFromLayout 一立，DrawLeafBody 就不再写矩阵）。
                // 提交期越界会把该级标 bailed，这一帧整级让给旧路径。
                if(!m_rungLayouts[i].bailed && CommitRungMatrix(i)) {
                    // 列宽表取布局期快照的 L.curCols：新路径走不到 DrawEndOfLine 的
                    // "行尾吸收线"修正，与旧口径（CommitRungColMap）逐项等价。
                    _control->GetCircuit()->SetColPhysRows(
                        rh.bodyTopRow/POS_HEIGHT,
                        (cy + thisHeight + POS_HEIGHT - 1)/POS_HEIGHT,
                        m_rungLayouts[i].curCols);
                    PaintRungLayout(Hcr, i);
                    cx = m_rungLayouts[i].endCx;
                    laidOut = true;
                }
            }
            if(!laidOut) {
                // B-4/B: debug underlays on the legacy path too, painted
                // before the rung's elements so they stay underneath (no
                // layout cells -> grid geometry via LeafPixelRect; the col
                // map then is last frame's, which settles after one repaint
                // and only matters when a rung bails out of the new path).
                DrawRungDebugUnderlays(Hcr, i, nullptr);
                MeasureRungCols(Hcr, plc->rungs[i]);
                m_useColTable = true;
                DrawElement(Hcr, ELEM_SERIES_SUBCKT, plc->rungs[i], &cx, &cy,
                            plc->rungPowered[i]);
                CommitRungColMap(rh.bodyTopRow/POS_HEIGHT,
                                 (cy + thisHeight + POS_HEIGHT - 1)/POS_HEIGHT);
                m_useColTable = false;
                // A-3: legacy-path rungs still get the Above riders (the
                // three-layer pass only exists on the migrated path).
                DrawRungAboveDeco(Hcr, i);
            }
        } else {
            // 没绘制也要算出同一字符宽度：末尾的 resize() 依赖它决定横向滚动范围
            cx = CountWidthOfElement(ELEM_SERIES_SUBCKT, rg, 0) * POS_WIDTH;
        }
        cy += thisHeight;
        rh.endY = Y_PADDING + (cy + 1)*FONT_HEIGHT;   // 网络体底边（分界定位用）
    }
    if(!walkAll) RestoreRegSizes(regSizes);
    if(qEnvironmentVariableIsSet("LD_TRACE_REGS")) {
        const QRect visR = VisibleViewportRect();
        std::fprintf(stderr,
            "regs: walkAll=%d fullWalk=%d ms=%lld cull=(%d,%d %dx%d) "
            "vis=(%d,%d %dx%d) buf=(%d,%d %dx%d) "
            "spans=%zu spansV=%zu pin=%zu arg=%zu txt=%zu chips=%zu\n",
            walkAll ? 1 : 0, fullWalk ? 1 : 0,
            (long long)_regTraceT.elapsed(),
            cull.x(), cull.y(), cull.width(), cull.height(),
            visR.x(), visR.y(), visR.width(), visR.height(),
            m_bufRect.x(), m_bufRect.y(), m_bufRect.width(), m_bufRect.height(),
            m_wireSpans.size(), m_wireSpansV.size(), m_pinArgBoxes.size(),
            m_argBoxes.size(), m_textCells.size(), m_valueChips.size());
    }
    cy += POS_HEIGHT;   // 末尾再留一格，[END] 标记画在这里
    // 尺寸一律在"内容像素"里算（缩放只影响最终 resize 的换算）。窗口尺寸
    // 沿用旧行为的只增不减；缩放刚变过时强制改成内容尺寸，否则缩小后收不回来。
    QSize DWSize = (qFuzzyCompare(m_zoom, 1.0))
                       ? this->size()
                       : QSize(qRound(width() / m_zoom), qRound(height() / m_zoom));
    int newHeight = ((cy + (POS_HEIGHT/2)) * FONT_HEIGHT + Y_PADDING + 50);
    // 宽度按**最宽梯级**算（cx 只是最后一级的终点）：否则末尾一级较短时，
    // 前面更宽的梯级和右母线会落在窗口外，右侧看起来就是"没渲染"。
    int newWidth = ((qMax(cx, widestRowCols*POS_WIDTH) + (POS_WIDTH/2))
                    * FONT_WIDTH + X_PADDING);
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
    // 画布不得小于视口：缩放后内容尺寸×zoom 往往比视口窄，窗口外的区域就露出
    // 滚动区的底色（用户看到的"右边没渲染"）。视口尺寸取父控件（滚动区 viewport），
    // 只有尺寸变了才 resize，避免每帧触发布局。
    if(QWidget *vp = parentWidget()) {
        const QSize need(qCeil(vp->width() / m_zoom), qCeil(vp->height() / m_zoom));
        if(DWSize.width() < need.width()) DWSize.setWidth(need.width());
        if(DWSize.height() < need.height()) DWSize.setHeight(need.height());
    }
    const QSize newSize = ZoomedSize(DWSize);
    if(newSize != size()) resize(newSize);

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
    // 统一走 LiveView()（兼容本地仿真与在线监控/调试），并按内容高度画满（防缩小缩放截断）
    const bool busLive = LiveView();
    const int busBottomPx = qCeil(height() / m_zoom);
    QRect r;
    r.setLeft(X_PADDING - FONT_WIDTH);
    r.setTop(0);
    r.setRight(r.left() + 4);
    r.setBottom(busBottomPx);
    UiPort::FillRectQ(Hcr, &r, busLive ? BusLeftBrush : BusBrush);
    r.setLeft(POS_WIDTH*FONT_WIDTH*ColsAvailable + 32);
    r.setRight(r.left() + 2);
    UiPort::FillRectQ(Hcr, &r, busLive ? BusRightBus : BusBrush);
    // 网络表头（程序段名称 + 网络注释）画在母线之上：母线是通高实心条，
    // 表头文字从左侧槽口一路延伸过来，先画就会被母线盖掉一截
    DrawRungHeaders(Hcr);

    m_cullActive = false;
}

//-----------------------------------------------------------------------------
// 易变覆盖层：走线选中高亮 + 拉线橡皮筋预览。不写进离屏缓冲，逐帧画在内容
// 之上——鼠标一动就重画这两笔，代价与程序规模无关。
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// F7: 在线更改外圈（CODESYS NWLBoxCell.cs:176-199 的 Added/Deleted/Changed/
// Accepted 配色）。基线 = 进入监视态第一帧的 SaveJson；程序一变就按
// Program[i].Leafs[j] 的 DFS 序配对重算 diff；绘制层按项画 2px 外圈。
//-----------------------------------------------------------------------------
void DrawWidget::RefreshOnlineDiff()
{
    Circuit *cir = _control->GetCircuit();
    unsigned long long ep = 1469598103934665603ULL;
    auto mix = [&ep](unsigned long long v) {
        ep ^= v + 0x9E3779B97F4A7C15ULL + (ep << 6) + (ep >> 2);
    };
    mix(m_contentVersion);
    mix(m_frameFingerprint);
    mix(cir ? static_cast<unsigned long long>(cir->StructGen()) : 0ULL);
    mix(_control->IsMonitor() ? 0x91ULL : 0ULL);
    if(ep == kOnlineDiffEpochStale) ep = 1;
    if(m_onlineDiffEpoch == ep && m_onlineBaseValid) return;
    m_onlineDiffEpoch = ep;
    if(!_control->IsMonitor()) {
        m_onlineBaseValid = false;
        m_onlineDiff.clear();
        return;
    }
    if(!m_onlineBaseValid) {
        m_onlineBase = _control->SaveJson();   // 进入在线：拍基线
        m_onlineBaseValid = true;
        m_onlineDiff.clear();
        return;
    }
    m_onlineDiff.clear();
    const QJsonArray baseProg = m_onlineBase["Program"].toArray();
    const QJsonArray nowProg =
        _control->SaveJson()["Program"].toArray();
    const int nR = qMax(baseProg.size(), nowProg.size());
    for(int i = 0; i < nR && i < MAX_RUNGS; i++) {
        const QJsonArray baseL = (i < baseProg.size())
            ? baseProg.at(i).toObject()["Leafs"].toArray() : QJsonArray();
        const QJsonArray nowL = (i < nowProg.size())
            ? nowProg.at(i).toObject()["Leafs"].toArray() : QJsonArray();
        // 当前树的同序 DFS 走查：把 Leafs[j] 的 j 映射回活叶指针
        std::vector<ElemLeaf *> anchors(nowL.size(), nullptr);
        if(i < (int)cir->Plc()->numRungs && cir->Plc()->rungs[i]) {
            int j = 0;
            std::function<void(int, void *)> walk =
                [&](int which, void *any) {
                    if(which == ELEM_SERIES_SUBCKT) {
                        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
                        for(int k = 0; k < s->count; k++)
                            walk(s->contents[k].which, s->contents[k].d.any);
                    } else if(which == ELEM_PARALLEL_SUBCKT) {
                        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
                        for(int k = 0; k < p->count; k++)
                            walk(p->contents[k].which, p->contents[k].d.any);
                    } else {
                        if(j < (int)anchors.size()) anchors[j] =
                            static_cast<ElemLeaf *>(any);
                        j++;
                    }
                };
            walk(ELEM_SERIES_SUBCKT, cir->Plc()->rungs[i]);
        }
        const int nE = qMax(baseL.size(), nowL.size());
        for(int j = 0; j < nE; j++) {
            int state = 0;   // 0 none, 1 added, 2 deleted, 3 changed
            if(j >= baseL.size()) state = 1;
            else if(j >= nowL.size()) state = 2;
            else if(baseL.at(j) != nowL.at(j)) state = 3;
            if(state == 0) continue;
            DrawWidget::OnlineDiffItem it;
            it.rung = i; it.idx = j; it.state = state;
            it.leaf = (state != 2 && j < (int)anchors.size())
                ? anchors[j] : nullptr;
            m_onlineDiff.push_back(it);
        }
    }
}

void DrawWidget::AcceptOnlineChanges()
{
    m_onlineBase = _control->SaveJson();
    m_onlineBaseValid = true;
    m_onlineDiff.clear();
    m_onlineDiffEpoch = LayoutEpoch();
    repaint();
}

// 反方向：把画布回退到进监视那一刻拍的基线。与 Accept 成对 —— 只有"接受"没有"回退"，
// 用户看完四色外圈就只能手工把元件改回去。装载走 MainControl::LoadJson 那一条既有的
// "从 JSON 缓冲装程序"出口（不自己拼 circuit 状态），基线随之重拍、外圈清空。
bool DrawWidget::RejectOnlineChanges()
{
    if(!m_onlineBaseValid || _control == nullptr) return false;
    const QJsonObject baseline = m_onlineBase;   // 先取副本：装载过程会重画并可能重算
    _control->LoadJson(baseline);
    m_onlineBase = baseline;
    m_onlineBaseValid = true;
    m_onlineDiff.clear();
    m_onlineDiffEpoch = LayoutEpoch();   // 基线已按回退后的内容重拍
    MarkContentDirty();
    repaint();
    return true;
}

void DrawWidget::DrawOnlineDiffRings(PainterPtr Hcr, int rungFilter)
{
    if(!_control->IsMonitor() || m_onlineDiff.empty()) return;
    for(const OnlineDiffItem &it : m_onlineDiff) {
        if(rungFilter >= 0 && it.rung != rungFilter) continue;
        // CODESYS 的 NWLOptions 三色（Inserted/Deleted/Changed）。对侧把红色留给
        // 报警，所以"删除"是蓝不是红。三色亮度都在中高段：浅色画布（白底）与暗色
        // 画布（#181818 底）上对比度都够，不需要按主题各备一套 —— 这一点与
        // IsDarkCanvas() 的其它配色不同，是刻意不分支。
        QColor col;
        if(it.state == 1) col = QColor(124, 252, 0);        // Inserted: LawnGreen
        else if(it.state == 2) col = QColor(100, 149, 237); // Deleted: CornflowerBlue
        else col = QColor(255, 99, 71);                     // Changed: Tomato
        QRectF r;
        if(it.leaf != nullptr)
            r = LeafPixelRect(it.leaf);
        else if(it.rung >= 0 && it.rung < (int)m_rungHeaders.size())
            r = QRectF(m_rungHeaders[it.rung].nameRect);   // deleted: header
        if(!r.isNull()) {
            r.adjust(-1.5, -1.5, 1.5, 1.5);
            Hcr->save();
            Hcr->setRenderHint(QPainter::Antialiasing, true);
            Hcr->setPen(QPen(col, 2.0));
            Hcr->setBrush(Qt::NoBrush);
            Hcr->drawRoundedRect(r, 6.0, 6.0);
            Hcr->restore();
        }
    }
}

//-----------------------------------------------------------------------------
// A-3: Above-pass riders for one rung. Drawn right after the cell layer of
// this rung (PaintRungLayout) - or after the legacy render for rungs that
// still go through DrawElement. Content: the insert cursor (follows the
// selected element's insertion side) and this rung's F7 online diff rings.
// Both used to be viewport overlays; as buffer content their inputs are part
// of AboveDecoFingerprint() so any change forces a buffer rebuild.
//-----------------------------------------------------------------------------
void DrawWidget::DrawRungAboveDeco(PainterPtr Hcr, int rungIndex)
{
    if(rungIndex < 0) return;
    if(!SelectedPxRect.isNull() && RungAtPoint(SelectedPxRect.center()) == rungIndex)
        DrawInsertCursor(Hcr);
    if(_control->IsMonitor())
        DrawOnlineDiffRings(Hcr, rungIndex);
}

//-----------------------------------------------------------------------------
// G7: two-stage branch visuals -- the armed start segment in Salmon and every
// reachable wire on that rung in light blue (CODESYS FindPossibleEndPoints).
//-----------------------------------------------------------------------------
void DrawWidget::DrawBranchArm(PainterPtr Hcr)
{
    if(!m_branchArm || m_branchRung < 0) return;
    int top = 0, bot = 0;
    std::vector<DrawWidget::RungHeader> hdrs(m_rungHeaders.begin(),
                                             m_rungHeaders.end());
    if(!RungBandPx(hdrs, m_branchRung, &top, &bot)) return;
    Hcr->setBrush(Qt::NoBrush);
    for(const WireSpan &ws : m_wireSpans) {
        if(ws.y < top || ws.y >= bot) continue;
        Hcr->setPen(QPen(QColor(200, 225, 255, 200), 3.0));   // light blue
        Hcr->drawLine(QPointF(ws.x0, ws.y), QPointF(ws.x1, ws.y));
    }
    // the armed start segment again in Salmon on top (CODESYS start colour)
    Hcr->setPen(QPen(QColor(250, 128, 114), 3.5));
    Hcr->drawLine(QPointF(m_branchAnchor.x() - 10, m_branchAnchor.y()),
                  QPointF(m_branchAnchor.x() + 10, m_branchAnchor.y()));
}

//-----------------------------------------------------------------------------
// 书签/断点的表头侧栏标记（CODESYS：编号书签牌 / 断点圆点）。断点暂停时命中
// 梯级的表头加一圈高亮。
//-----------------------------------------------------------------------------
bool DrawWidget::RungHasMarginMarks(int rung) const
{
    if(_control == nullptr || rung < 0 || rung >= (int)m_rungHeaders.size())
        return false;
    Circuit *cir = _control->GetCircuit();
    if(cir == nullptr || cir->Plc() == nullptr) return false;
    if(rung >= cir->Plc()->numRungs || cir->Plc()->rungs[rung] == nullptr)
        return false;
    ElemSubcktSeries *s = cir->Plc()->rungs[rung];
    const bool bpPaused = (_control->GetSimulate() != nullptr &&
                           _control->GetSimulate()->BreakpointPaused() &&
                           _control->GetSimulate()->BreakpointHitRung() == rung);
    // B-4: the margin dot aggregates both levels (CODESYS NWLNetworkCell.cs:
    // 308-332 draws the circle whenever the network's breakpoint list has an
    // entry); a pause hit keeps the dot even when its own flag was cleared.
    const bool elemBp = cir->RungHasElementBreakpoint(rung) != FALSEQ;
    return s->breakpoint || elemBp || bpPaused || s->bookmark > 0;
}

void DrawWidget::DrawRungMarks(PainterPtr Hcr, int rung, const QRectF &headerRect)
{
    if(!RungHasMarginMarks(rung)) return;
    Circuit *cir = _control->GetCircuit();
    ElemSubcktSeries *s = cir->Plc()->rungs[rung];
    const bool bpPaused = (_control->GetSimulate() != nullptr &&
                           _control->GetSimulate()->BreakpointPaused() &&
                           _control->GetSimulate()->BreakpointHitRung() == rung);
    // 禁用态（Enable/Disable）：标记全禁时画空心圆点 —— "还在，但不停"。
    const bool elemBp = cir->RungHasElementBreakpoint(rung) != FALSEQ;
    // 标记从表头右缘往左排（左侧被 "程序段 N :" 占用）
    qreal xr = headerRect.right() - 6.0;
    const qreal cyM = headerRect.center().y();
    // Breakpoint: filled dark-red dot (CODESYS Brushes.DarkRed, painted
    // whenever the network's breakpoint list has an entry; see
    // NWLNetworkCell.cs:308-332). The pause does not restyle the dot - the
    // current execution position has its own marker below.
    if(s->breakpoint || elemBp) {
        xr -= 12.0;
        const bool bpOff = (s->breakpoint && s->breakpointOff) ||
            (elemBp && cir->RungHasEnabledElementBreakpoint(rung) == FALSEQ);
        Hcr->setPen(QPen(QColor(139, 0, 0), 1.2));
        Hcr->setBrush(bpOff ? Qt::NoBrush : QBrush(QColor(139, 0, 0)));
        Hcr->drawEllipse(QPointF(xr + 6.0, cyM), 6.0, 6.0);
        Hcr->setBrush(Qt::NoBrush);
    }
    // 书签：蓝色编号牌（CODESYS BookmarkMgr 的编号书签）
    if(s->bookmark > 0) {
        xr -= 22.0;
        QRectF tag(xr, cyM - 8.0, 20.0, 16.0);
        Hcr->setPen(QPen(QColor(70, 120, 220), 1.0));
        Hcr->setBrush(QBrush(QColor(225, 236, 252)));
        Hcr->drawRoundedRect(tag, 3.0, 3.0);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        Hcr->setPen(QPen(QColor(40, 80, 180)));
        Hcr->drawText(tag, Qt::AlignCenter, QString::number(s->bookmark));
        Hcr->setBrush(Qt::NoBrush);
    }
    // 当前执行位置（断点/单步暂停）：黄色左箭头 —— CODESYS NWLNetworkCell.cs
    // :333-351 的 8 点 polygon，Yellow 填充 + 黑描边，画在网络表头的装饰带上。
    if(bpPaused) {
        xr -= 14.0;
        const qreal ax = xr, ay = cyM - 4.0;
        QPolygonF arw;
        arw << QPointF(ax,     ay + 2) << QPointF(ax + 4, ay + 2)
            << QPointF(ax + 4, ay)     << QPointF(ax + 8, ay + 4)
            << QPointF(ax + 4, ay + 8) << QPointF(ax + 4, ay + 6)
            << QPointF(ax,     ay + 6) << QPointF(ax,     ay + 2);
        Hcr->setPen(QPen(Qt::black, 1.0));
        Hcr->setBrush(QBrush(QColor(255, 255, 0)));
        Hcr->drawPolygon(arw);
        Hcr->setBrush(Qt::NoBrush);
    }
}

//-----------------------------------------------------------------------------
// B-4/B: debug underlays for one rung. A breakpointed element gets a flat
// LightCoral backplate (NWLNetworkCell.cs:369-384 FillRectangle(LightCoral));
// the element the simulation is paused on gets a flat Yellow one (the
// "current execution position", :385-390 FillRectangle(Brushes.Yellow),
// painted after the breakpoint loop so it wins when both apply). Both are
// painted UNDER the elements: NWLNetworkCell runs its own Cell pass before
// its child element cells (GfxEdControl.PaintCellCellLayer is parent-first),
// so the glyph ink lands on top of the highlight - hence the Below layer in
// PaintRungLayout. Read fresh from the model on every rebuild; the toggles
// force a full repaint through the widget's own repaint() so nothing here
// needs a fingerprint input.
//-----------------------------------------------------------------------------
void DrawWidget::DrawRungDebugUnderlays(PainterPtr Hcr, int rungIndex,
                                        const LdRungLayout *L)
{
    auto plc = _control->GetProg();
    if(plc == nullptr || rungIndex < 0 || rungIndex >= plc->numRungs) return;
    ElemSubcktSeries *rg = plc->rungs[rungIndex];
    if(rg == nullptr) return;
    Simulate *sim = _control->GetSimulate();
    ElemLeaf *hit = (sim != nullptr && sim->BreakpointPaused())
        ? sim->BreakpointHitElement() : nullptr;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    DrawElemBpWalk(Hcr, L, ELEM_SERIES_SUBCKT, rg, hit);
    Hcr->restore();
}

void DrawWidget::DrawElemBpWalk(PainterPtr Hcr, const LdRungLayout *L,
                                int which, void *any, ElemLeaf *hit)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        if(s == nullptr) return;
        for(int i = 0; i < s->count; i++)
            DrawElemBpWalk(Hcr, L, s->contents[i].which, s->contents[i].d.any,
                           hit);
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        if(p == nullptr) return;
        for(int i = 0; i < p->count; i++)
            DrawElemBpWalk(Hcr, L, p->contents[i].which, p->contents[i].d.any,
                           hit);
        return;
    }
    ElemLeaf *leaf = static_cast<ElemLeaf *>(any);
    if(leaf == nullptr) return;
    const bool isBp = leaf->breakpoint != FALSEQ;
    // 禁用态（CODESYS Enable/Disable Breakpoint）：标记保留但画空心轮廓 ——
    // 与"命中暂停"的黄底板互斥时黄底板仍然整块盖上去（暂停只可能发生在启用态）。
    const bool isBpOff = isBp && leaf->breakpointOff != FALSEQ;
    const bool isHit = (leaf == hit);
    if(!isBp && !isHit) return;
    // Rect: prefer the layout cell (exact drawn bounds). A non-box cell only
    // carries a one-char-row rect - the element itself lives in the full
    // POS_HEIGHT cell around the wire, so grow it to that. No cell at all
    // (parallel-branch / feed-leg leaves, legacy path) -> grid geometry from
    // LeafPixelRect, which the gesture overlays already use for the same
    // reason.
    QRectF r;
    const LdCell *cellOf = nullptr;
    if(L != nullptr) {
        for(size_t i = 0; i < L->cells.size(); i++)
            if(L->cells[i].leaf == leaf) { cellOf = &L->cells[i]; break; }
    }
    if(cellOf != nullptr) {
        r = cellOf->bounds;
        if(cellOf->boxRows == 0) {
            r.setTop(Y_PADDING + cellOf->cy*FONT_HEIGHT);
            r.setHeight((qreal)POS_HEIGHT*FONT_HEIGHT);
        }
    } else {
        r = LeafPixelRect(leaf);
    }
    if(r.isNull() || r.width() <= 0) return;
    if(m_cullActive && !m_cullRect.intersects(r.toAlignedRect())) return;
    const QRectF plate = r.adjusted(-1.0, -1.0, 1.0, 1.0);
    const bool darkBg = HighlightColours.bg.lightness() < 128;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    Hcr->setPen(Qt::NoPen);
    if(isBp && !isBpOff) {
        Hcr->setBrush(darkBg ? QColor(0xC8, 0x3E, 0x3E, 145)
                             : QColor(0xF0, 0x80, 0x80));   // 深色改半透明深珊瑚，保证浅字清晰
        Hcr->drawRoundedRect(plate, 6.0, 6.0);
    }
    if(isBpOff) {
        // 空心：只描珊瑚色轮廓，无填充 —— "标记还在，但不停"
        Hcr->setPen(QPen(QColor(0xF0, 0x80, 0x80), 1.2));
        Hcr->drawRoundedRect(plate, 6.0, 6.0);
        Hcr->setPen(Qt::NoPen);
    }
    if(isHit) {
        // 深色背景用半透明琥珀高亮，浅色背景沿用经典亮黄，保证浅/深字色都清晰可读
        Hcr->setBrush(darkBg ? QColor(0xFF, 0xC8, 0x00, 120) : QColor(0xFF, 0xFF, 0x00));
        Hcr->drawRoundedRect(plate, 6.0, 6.0);
    }
    Hcr->restore();
    Hcr->setBrush(Qt::NoBrush);
}

//-----------------------------------------------------------------------------
// 放大镜（CODESYS loupe）：光标旁的浮层放大镜，内容取自离屏后备缓冲。
// 纯覆盖层 —— 不动模型、不作废内容（DrawMagnifier 只读 m_backBuf）。
//-----------------------------------------------------------------------------
void DrawWidget::DrawMagnifier(PainterPtr Hcr)
{
    if(!m_magnifier || m_backBuf.isNull()) return;
    const QPointF cur(m_hoverPx);
    if(cur.x() < 0) return;
    constexpr qreal kLensW = 220.0, kLensH = 150.0, kZoom = 2.5;
    qreal lx = cur.x() + 24.0, ly = cur.y() + 24.0;
    QScrollArea* sa = _control->GetScrollArea();
    // 视口可见范围折回内容坐标，保证滚动后与缩放下放大镜始终留在可见区内
    const qreal visLeft = sa
        ? sa->horizontalScrollBar()->value() / m_zoom : 0.0;
    const qreal visTop = sa
        ? sa->verticalScrollBar()->value() / m_zoom : 0.0;
    const qreal visRight = sa
        ? (sa->horizontalScrollBar()->value() + sa->viewport()->width()) / m_zoom
        : width() / m_zoom;
    const qreal visBottom = sa
        ? (sa->verticalScrollBar()->value() + sa->viewport()->height()) / m_zoom
        : height() / m_zoom;
    if(lx + kLensW > visRight - 4) lx = cur.x() - 24.0 - kLensW;
    if(ly + kLensH > visBottom - 4) ly = cur.y() - 24.0 - kLensH;
    if(lx < visLeft + 4) lx = visLeft + 4;
    if(ly < visTop + 4)  ly = visTop + 4;
    // 源区域换算到 m_backBuf 设备像素坐标：(content - m_bufRect.topLeft()) * (m_zoom * dpr)
    const qreal k = m_zoom * devicePixelRatioF();
    const QPointF curBuf = (cur - QPointF(m_bufRect.topLeft())) * k;
    const qreal srcW = (kLensW / kZoom) * k;
    const qreal srcH = (kLensH / kZoom) * k;
    const QRectF src(curBuf.x() - srcW * 0.5, curBuf.y() - srcH * 0.5, srcW, srcH);
    const QRectF dst(lx, ly, kLensW, kLensH);
    Hcr->save();
    Hcr->setPen(QPen(HighlightColours.rungNum, 2.0));
    Hcr->setBrush(QBrush(HighlightColours.bg));
    Hcr->drawRect(dst.adjusted(-2, -2, 2, 2));
    Hcr->setRenderHint(QPainter::SmoothPixmapTransform, true);
    Hcr->drawImage(dst, m_backBuf, src);
    Hcr->setBrush(Qt::NoBrush);
    Hcr->setPen(QPen(QColor(255, 255, 255, 120), 1.0));
    Hcr->drawRect(dst);
    Hcr->restore();
}

void DrawWidget::PresentOverlays(PainterPtr Hcr, const QRect &clip)
{
    if(clip.isEmpty()) return;
    Hcr->save();
    Hcr->setClipRect(clip);
    // 走线选中段高亮（画在母线之上、橡皮筋预览之下）
    DrawSelectedWire(Hcr);
    // 插入点刻线：A-3 起随 Above 层落进缓冲（DrawRungAboveDeco），不再走覆盖层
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
    // G8：拖动中的当前梯级，每个可落元件画一枚小号灰 ◇▢△▽（提示层，
    // 压在下面的全尺寸标记之下）
    DrawRungSpotHints(Hcr);
    // G6：引脚重接拖动的候选引脚菱形/拖影（同层）
    DrawFeedPinDrag(Hcr);
    // F2：扩展实参 "+" 拖动中的"在此引脚前插入"候选三角（同层）
    DrawInputDragMarkers(Hcr);
    // 插入点标记（◇▢△▽ 与无效落点的 ⛔；元件拖动/工具箱拖放共用）
    DrawInsertMarkers(Hcr);
    // 左侧栏"新网络"落点提示（⇩⇧；元件拖进左侧栏时出现）
    DrawNetDropArrows(Hcr);
    // G7：两段式分支武装高亮（起点 Salmon + 全行候选浅蓝）
    DrawBranchArm(Hcr);
    // F7 在线更改外圈（Added/Deleted/Changed）：A-3 起随 Above 层落进缓冲
    // （DrawRungAboveDeco）；基线重算 RefreshOnlineDiff 挪到 RenderLadder 入口。
    // 运行值芯片：画在一切导线/母线之上（与改动前的层序一致），且因为是逐帧
    // 覆盖层，不进缓冲、不会和内容重复绘制
    DrawValueChips(Hcr);
    // CODESYS NWLTextCell：文字单元的选中底/悬停底。注意本引擎的三段式落笔里
    // 盒子内容在**缓冲**里、这里已经是覆盖层 —— 底一定压在文字之上，所以用
    // 半透明染色（CODESYS 的 247,226,234 是不透明底，但它画在 Cell 层、文字
    // 在更上一层；照搬不透明会把字盖没）。字形保持可读，选中/悬停照样一眼可辨。
    DrawTextCellSelection(Hcr);
    // 放大镜镜头：永远最上层
    DrawMagnifier(Hcr);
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
    // 指纹每帧算一次并记进成员：布局缓存纪元（LayoutEpoch）也要读它 —— 模型被
    // "没走 update()/repaint() 的路径"改动时（拖放落点 DropElementAtSpot 这类
    // 直改模型的外部入口），m_contentVersion 不变但指纹会变；纪元不含指纹就会
    // 命中旧布局缓存，画面上"模型已变、画面不动"（--shot 的 ld_operand_drop
    // 场景实测：探针 PASS、图停在被选中空段上）。
    const quint64 verAtStart = m_contentVersion;
    m_frameFingerprint = ContentFingerprint();
    // A-3: Above 层 riders 是缓冲内容 —— 手势旗标/光标风格/在线态等"只影响
    // 装饰"的状态变化也要作废缓冲，否则刻线会在拖动开始后滞留在画面上
    const quint64 ver = verAtStart ^ m_frameFingerprint ^ AboveDecoFingerprint();
    if(ver != m_bufVersion) {
        m_bufValid = QRegion();
        m_bufVersion = ver;
    }
    // P3：内容可能变过（MarkContentDirty 置的脏）就重算逐梯级深度指纹。放在
    // RenderLadder 之前 —— 布局判定（RungLayoutUsable）要读它。
    EnsureRungFingerprints();
    const bool fullWalk = !m_matrixValid;
    // 扩展实参行的选中是模型裸指针（Del 删该行）：整棵重建（撤销换栈/装载/删盒）
    // 会释放旧叶，结构世代一变就必须摘掉 —— 否则下一次 Del 拿它进
    // BoxRemoveExtraInputAt 读已释放内存。**不能**放进 MarkContentDirty：那条路
    // 被 update()/repaint() 包装每次都走，选中态刚设上就会被清掉。
    // 判空：页面切换/Release 期间也会走到 paintEvent（EnsureRungFingerprints 同口径）。
    Circuit *cirNow = _control ? _control->GetCircuit() : nullptr;
    if(cirNow != nullptr && cirNow->StructGen() != m_extraSelStructGen) {
        m_extraSelStructGen = cirNow->StructGen();
        m_extraSelBox = nullptr;
        m_extraSelIdx = -1;
        // 同步作废活动拖拽手势里持有的裸叶指针，防止撤销/重做/重载后悬垂解引用
        m_feedPinPress = m_feedPinDrag = false;
        m_feedPinBox = nullptr;
        m_feedPinFromRow = m_feedPinToRow = -1;
        m_feedPinValid = false;
        m_feedPinSelfHit = false;
        m_inputDragPress = m_inputDrag = false;
        m_inputDragBox = nullptr;
        m_inputDragToIdx = -1;
        m_inputDragValid = false;
        m_inputDragMarkN = 0;
        m_inputDragMarkHit = -1;
        m_rungPressRung = -1;
        m_rungPressPos = QPoint(-1, -1);
        m_rungDrag = false;
        m_netDropActive = false;
        m_netBeforeRung = -1;
        m_moveDrag = false;
        m_moveMulti = false;
        m_moveLeaf = nullptr;
        m_dropCell = QRect();
        m_pressOnElem = false;
        m_wirePressPos = QPoint(-1, -1);
        ResetWireDrag();
        ClearGhost();
        EnsureAutoScroll(false);
    }
    if(cirNow != nullptr && cirNow->StructGen() != m_pinSelStructGen) {
        m_pinSelStructGen = cirNow->StructGen();
        ClearPinSelection();
    }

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
    // 一次位块搬移都不做；只有快贴边时才按网格重定位。
    // 尺寸比对按整数取整（避免 125%/150% DPI 或小数缩放时浮点 == 整数恒为 false 致缓存彻底失效）
    const qreal curK = m_zoom * devicePixelRatioF();
    const QSize wantPx(qMax(1, qRound(m_bufRect.width() * curK)),
                       qMax(1, qRound(m_bufRect.height() * curK)));
    QRect want = m_bufRect;
    const bool sticky = !m_backBuf.isNull() && !m_bufRect.isEmpty()
        && m_bufRect.contains(vis.adjusted(-kBufMarginX/2, -kBufMarginY/2,
                                           kBufMarginX/2, kBufMarginY/2))
        && BufFits(m_bufRect)
        && std::abs(wantPx.width() - m_backBuf.width()) <= 1
        && std::abs(wantPx.height() - m_backBuf.height()) <= 1;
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
        // 源/目标矩形均保持浮点精度，避免 125%/150% DPI 与缩放下取整产生 1px 模糊接缝。
        const QRect blit = exposed.intersected(m_bufRect);
        if(!blit.isEmpty()) {
            const qreal k = m_zoom * devicePixelRatioF();
            const QRectF srcF(QPointF(blit.topLeft() - m_bufRect.topLeft()) * k,
                              QSizeF(blit.size()) * k);
            const QRectF dstF(QPointF(blit.topLeft()) * m_zoom,
                              QSizeF(blit.size()) * m_zoom);
            painter.setClipRegion(QRegion(exposedW) & ToWidgetRegion(m_bufValid));
            painter.drawImage(dstF, m_backBuf, srcF);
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

    // 绘制期间内容又变了（例如宿主在绘制回调里改了模型）：整幅作废，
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
            // 梯级表头视觉底带与 1px 淡分割线：从左母线右侧（X_PADDING）铺起，不压母线
            const bool darkBg = HighlightColours.bg.lightness() < 128;
            const QRect bandRect(X_PADDING, rh.nameRect.top(),
                                 qMax(0, rh.nameRect.right() - X_PADDING + 1),
                                 rh.nameRect.height());
            if(bandRect.width() > 0) {
                const QColor stripBg = darkBg ? QColor(255, 255, 255, 10)
                                              : QColor(0, 0, 0, 9);
                const QColor stripLine = darkBg ? QColor(255, 255, 255, 26)
                                                : QColor(0, 0, 0, 24);
                Hcr->fillRect(bandRect, stripBg);
                Hcr->setPen(QPen(stripLine, 1.0));
                Hcr->drawLine(bandRect.left(), bandRect.bottom(),
                              bandRect.right(), bandRect.bottom());
            }

            // 禁用的网络：表头前缀 + 整条灰化（CODESYS 的 Disable Network 观感）。
            // 图形照旧可编辑，只是不再参与编译 —— 不带标记的话用户会以为程序
            // "少了这一段"是别的原因。
            const QString title = RungHeaderTitle(rg, rh.rung);

            QRect r = rh.nameRect.adjusted(LEFT, 0, -4, 0);
            Hcr->setPen(rg->disabled
                            ? (darkBg ? QColor(HighlightColours.rungNum).darker(160)
                                      : QColor(HighlightColours.rungNum).lighter(160))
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
            // 书签/断点标记（编号牌 / 断点圆点 / 暂停高亮），画在表头右缘
            DrawRungMarks(Hcr, rh.rung, QRectF(rh.nameRect));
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

// 打印分幅的内容保留区（内容坐标）。三条来源与绘制同源：
//   ① 元件 = 显示矩阵里每个唯一叶的 LeafPixelRect（插入标记/命中用的同一框）；
//   ② 走线 = 绘制期登记的每一段水平/竖直线（m_wireSpans / m_wireSpansV）；
//   ③ 表头/注释 = 实际文字宽度（整行收进来会把每一列竖切线都挡死）。
// 只读当前登记表：调用方先 grab()（会走一趟绘制刷新登记）再取。
QVector<QRect> DrawWidget::ContentKeepOutRects() const
{
    QVector<QRect> out;
    if(_control == nullptr) return out;
    Circuit *cir = _control->GetCircuit();
    PlcProgram *plc = _control->GetProg();
    if(cir == nullptr || plc == nullptr) return out;

    auto &dm = cir->GetDisplayMatrix();
    ElemLeaf *filler = cir->GetDisplayMatrixFiller();
    std::set<ElemLeaf*> seen;
    for(int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; gx++) {
        for(int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; gy++) {
            ElemLeaf *leaf = dm[gx][gy];
            if(leaf == nullptr || leaf == filler) continue;
            if(!seen.insert(leaf).second) continue;
            const QRectF r = LeafPixelRect(leaf);
            if(r.isNull()) continue;
            out.append(r.toAlignedRect().adjusted(-1, -1, 1, 1));
        }
    }
    for(const WireSpan &w : m_wireSpans) {
        const qreal x0 = qMin(w.x0, w.x1);
        const qreal x1 = qMax(w.x0, w.x1);
        out.append(QRectF(x0, w.y - 1.0, x1 - x0, 3.0).toAlignedRect());
    }
    for(const WireSpanV &w : m_wireSpansV) {
        const qreal y0 = qMin(w.y0, w.y1);
        const qreal y1 = qMax(w.y0, w.y1);
        out.append(QRectF(w.x - 1.0, y0, 3.0, y1 - y0).toAlignedRect());
    }

    const QFontMetrics fm(m_rungHdrFont);
    for(const RungHeader &rh : m_rungHeaders) {
        if(rh.rung < 0 || rh.rung >= plc->numRungs || plc->rungs[rh.rung] == nullptr)
            continue;
        ElemSubcktSeries *rg = plc->rungs[rh.rung];
        if(!rh.nameRect.isEmpty()) {
            const QString title = RungHeaderTitle(rg, rh.rung);
            const int left = rh.nameRect.left() + RUNG_HDR_X;
            const int avail = qMax(0, rh.nameRect.right() - 4 - left + 1);
            int w = fm.horizontalAdvance(title);
            const QString nm = QString::fromUtf8(rg->name);
            if(!nm.isEmpty()) {
                w += FONT_WIDTH/2;
                w += qMin(fm.horizontalAdvance(nm), qMax(0, avail - w));
            }
            w = qMin(w, avail);
            if(w > 0)
                out.append(QRect(left, rh.nameRect.top(), w, rh.nameRect.height()));
            // 书签/断点/暂停标记在表头右缘（DrawRungMarks）；只有真画了才收。
            if(RungHasMarginMarks(rh.rung))
                out.append(QRect(rh.nameRect.right() - 40, rh.nameRect.top(), 40,
                                 rh.nameRect.height()));
        }
        if(!rh.commentRect.isEmpty() &&
           !(m_rungEditIdx == rh.rung && m_rungEditIsComment)) {
            const QString cm = QString::fromUtf8(rg->comment);
            if(!cm.isEmpty()) {
                const int left = rh.commentRect.left() + RUNG_HDR_X;
                const int avail = qMax(0, rh.commentRect.right() - 4 - left + 1);
                const QString shown = fm.elidedText(cm, Qt::ElideRight, avail);
                const int w = qMin(fm.horizontalAdvance(shown), avail);
                if(w > 0)
                    out.append(QRect(left, rh.commentRect.top(), w,
                                     rh.commentRect.height()));
            }
        }
    }
    return out;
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
                qMax(0, qRound((rh.nameRect.top() - FONT_HEIGHT) * m_zoom)));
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
    m_rungEditStructGen = _control->GetCircuit() ? _control->GetCircuit()->StructGen() : -1;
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
    // ---- CODESYS NWLTextCell：就地编辑面板的键处理 ----
    // OnInlineTextBoxKeyDown：Esc = 取消（EndEdit(bCancel:true)）、
    // ↑/↓ = 提交后上下移动（本编辑器里没有"上下移动光标"的对应动作，
    // 只提交）；Enter 在 CODESYS 走的是单行 IEC 文本编辑器的默认接受，
    // 这里显式提交。失焦 = 提交（点了画布别处而面板还开着时收口）
    if(watched == m_textEdit && textCellEditing()) {
        if(event->type() == QEvent::ShortcutOverride) {
            QKeyEvent *ke = static_cast<QKeyEvent *>(event);
            if(ke->key() == Qt::Key_Tab || ke->key() == Qt::Key_Backtab) {
                event->accept();
                return true;
            }
        }
        const bool popupOpen = m_textEdit->completer() != nullptr &&
                               m_textEdit->completer()->popup() != nullptr &&
                               m_textEdit->completer()->popup()->isVisible();
        if(event->type() == QEvent::KeyPress) {
            QKeyEvent *ke = static_cast<QKeyEvent *>(event);
            if(popupOpen) {
                switch(ke->key()) {
                case Qt::Key_Return:
                case Qt::Key_Enter:
                case Qt::Key_Escape:
                case Qt::Key_Up:
                case Qt::Key_Down:
                    return false;   // 交给 QCompleter 弹窗导航/选中/收起
                default:
                    break;
                }
            }
            if(ke->key() == Qt::Key_Return || ke->key() == Qt::Key_Enter) {
                CommitTextCellEdit();
                return true;
            }
            if(ke->key() == Qt::Key_Escape) {
                AbortTextCellEdit();
                return true;
            }
            if(ke->key() == Qt::Key_Down || ke->key() == Qt::Key_Up) {
                CommitTextCellEdit();
                return true;
            }
            // 批DN：就地编辑 Tab / Shift+Tab 顺序跳转到下一个/上一个可编辑文本格
            // （CODESYS 多引脚指令/FB 连续录入：实例名 -> 输入引脚 -> 输出引脚 -> 下一元件）
            if(ke->key() == Qt::Key_Tab || ke->key() == Qt::Key_Backtab) {
                const bool backward = (ke->key() == Qt::Key_Backtab) ||
                                      ((ke->modifiers() & Qt::ShiftModifier) != 0);
                ElemLeaf *curBox = m_textEditBox;
                const int curKind = m_textEditKind;
                const int curIdx  = m_textEditIdx;
                CommitTextCellEdit();
                // 若被符号闸门拦住（仍在编辑同一格），不跳走
                if(textCellEditing()) return true;
                repaint();   // 刷新 m_textCells
                std::vector<int> editableIdx;
                int curPos = -1;
                for(int i = 0; i < static_cast<int>(m_textCells.size()); ++i) {
                    const TextCellHit &h = m_textCells[i];
                    if(h.box == nullptr || h.kind == 0) continue;   // 跳过类型名
                    if(h.box == curBox && h.kind == curKind && h.idx == curIdx)
                        curPos = static_cast<int>(editableIdx.size());
                    editableIdx.push_back(i);
                }
                if(!editableIdx.empty() && curPos >= 0) {
                    const int n = static_cast<int>(editableIdx.size());
                    const int nextPos = (curPos + (backward ? -1 : 1) + n) % n;
                    BeginTextCellEdit(m_textCells[editableIdx[nextPos]]);
                    QWidget::repaint();
                }
                return true;
            }
        }
        if(event->type() == QEvent::FocusOut) {
            // 助手弹窗把焦点拿走不算"用户离开了这一格"：那一枪由助手自己收口
            if(m_textAsstBusy) return true;
            // 防御：焦点落到 "..." 按钮或自动补全弹窗上时暂不提交
            QWidget *now = QApplication::focusWidget();
            if(now != nullptr && now == m_textEditBtn) return true;
            if(now != nullptr && m_textEdit->completer() != nullptr &&
               now == m_textEdit->completer()->popup())
                return true;
            CommitTextCellEdit();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

//-----------------------------------------------------------------------------
// CODESYS NWLTextCell：画布文字单元（类型名 / 实例名 / 输入实参 / 输出目标）
// 的点选与就地编辑。参考反编译源：
//   · NWLTextCell.OnClick（:245）  —— 已选中再点一下 = BeginEdit
//   · NWLTextCell.BeginEdit（:385）—— 浮出面板：宽 = 单元宽 + 按钮宽 + 6*zoom，
//     右端一枚 "..." 按钮（FlatStyle.Standard，宽 = 测得的 "..." 字宽 + 10）
//   · NWLTextCell.OnButtonClick（:788）—— CreateInputAssistantService().Invoke(
//     _context.InputAssistantCategories) 结果写回编辑框
//   · OnPaintCellLayer（:264）—— 选中底 Color.FromArgb(247,226,234)，鼠标悬停
//     底 LightGray
// 与 CODESYS 的差别只有两处，都在文档里记着：① 类型名单元按整框宽（同 CODESYS）
// 但命中区只在那一行的高度带里；② 引脚行的**形参名**不是单元（不可编），
// 可编的是它对应的实参 —— CODESYS 里引脚名同样挂 NWLUnselectableTextCell。
//-----------------------------------------------------------------------------
const DrawWidget::TextCellHit *DrawWidget::TextCellAt(const QPointF &p) const
{
    // 后画的压在先画的上面：从后往前找（与 ArgBoxAt 同口径）。
    // 分两趟：① 先认"贴身命中"——文字/实参方块真的压在这个点上的那一格。密集版面
    // 下（并联腿、贴得很近的两级方块）上一级的实例名/类型名命中带是**整框宽**的，
    // 会盖住下一级方块的实参方块：不先认贴身命中，点着 T#5ms 的方块就会开出上一级
    // 那个名字格，写回还落到别人身上。② 再退到宽松命中带（旧口径，保证那一行
    // 左右两半"看着是空白"的地方也点得中）。
    // 实参单元撞上"引脚引线"命中表：那套是老交互，且在它那块矩形上是**唯一**
    // 入口（单击选引脚 → 喂养/拖出，全部建立在这上面），文字单元让位。
    // CODESYS 里没有这处冲突：它的实参文本画在框内，引脚喂养靠连接点拖拽，
    // 两者不共享矩形；我们这边实参方块在框外，恰好与引脚引线同一块地方。
    // 效果：可喂养的位输入引脚，其实参仍从老入口进（双击编辑/点选引脚）；
    // 其余引脚（TIME/INT 等非位输入、已喂养的）以及引脚名、输出目标照常可编。
    auto usable = [&](const TextCellHit &c) -> bool {
        if(c.kind == 2) {
            for(const PinArgBox &pa : m_pinArgBoxes)
                if(pa.box == c.box && pa.row == c.idx) return false;
        }
        return true;
    };
    for(int pass = 0; pass < 2; pass++) {
        for(auto it = m_textCells.rbegin(); it != m_textCells.rend(); ++it) {
            if(pass == 0 && it->h.isEmpty()) continue;   // 没有贴身区：让给第二趟
            if(!(pass == 0 ? it->h : it->r).contains(p)) continue;
            if(!usable(*it)) continue;
            return &*it;
        }
    }
    return nullptr;
}

bool DrawWidget::TextCellSame(const TextCellHit &h) const
{
    return m_textSelBox == h.box && m_textSelKind == h.kind && m_textSelIdx == h.idx;
}

const DrawWidget::TextCellHit *DrawWidget::TextCellForSel() const
{
    if(m_textSelBox == nullptr) return nullptr;
    for(const TextCellHit &h : m_textCells)
        if(TextCellSame(h)) return &h;
    return nullptr;
}

void DrawWidget::SelectTextCell(const TextCellHit &h)
{
    m_textSelBox = h.box;
    m_textSelKind = h.kind;
    m_textSelIdx = h.idx;
}

void DrawWidget::ClearTextCellSel()
{
    m_textSelBox = nullptr;
    m_textSelKind = -1;
    m_textSelIdx = -1;
}

void DrawWidget::BeginTextCellEdit(const TextCellHit &h)
{
    if(h.box == nullptr) return;
    if(_control->IsSimulate() || _control->IsMonitor()) return;
    // 先把登记项抄成本地量：下面任何一步都可能触发重绘（提交 → ProgramChanged
    // → update/repaint），一重绘登记表就重建，h 是表里的引用会当场失效
    const ElemLeaf *const wantBox = h.box;
    const int wantKind = h.kind;
    const int wantIdx = h.idx;
    const QString wantFormal = h.formal;
    const QString wantText = h.text;
    const TextCellHit cell = h;   // full copy: the registry is rebuilt on repaint; h is only a reference into it
    const QRect view = ToWidget(h.r.toAlignedRect());
    // 已在编同一格：别重开面板（双击的第二下会走到这儿）
    if(textCellEditing() && m_textEditBox == wantBox &&
       m_textEditKind == wantKind && m_textEditIdx == wantIdx)
        return;
    // CODESYS BeginEdit 开头就 EndEdit(bCancel:false)：换格编辑先把上一格提交
    Circuit *cir = _control->GetCircuit();
    const unsigned genBeforeCommit = cir ? cir->StructGen() : 0;
    if(textCellEditing()) CommitTextCellEdit();
    if(_control->IsSimulate() || _control->IsMonitor()) return;
    if(cir == nullptr || cir->StructGen() != genBeforeCommit || !cir->ContainsLeaf(wantBox))
        return;
    if(view.width() <= 0) return;

    SelectTextCell(cell);
    m_textEditBox = const_cast<ElemLeaf *>(wantBox);
    m_textEditKind = wantKind;
    m_textEditIdx = wantIdx;
    m_textEditFormal = wantFormal;
    m_textEditOrig = wantText;
    m_textEditCell = cell;   // copy: reused to reopen the same cell when the commit is blocked by the symbol gate

    if(m_textEdit == nullptr) {
        m_textEdit = new QLineEdit(this);
        m_textEdit->setObjectName(QStringLiteral("ldTextCellEdit"));
        m_textEdit->installEventFilter(this);
        m_textEdit->setFrame(true);
        m_textEdit->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    }
    // 复用单实例 QCompleter：kind 0（盒类型名）补全 POU 目录，其余补全已声明操作数词表
    {
        QStringList words;
        if(wantKind == 0) {
            for(const StCallPouInfo &info : EditorServices::GetStCallCatalog()) {
                if(!info.name.isEmpty()) words << info.name;
            }
        } else {
            words = EditorServices::OperandWords();
        }
        if(m_textCompleterModel == nullptr)
            m_textCompleterModel = new QStringListModel(m_textEdit);
        m_textCompleterModel->setStringList(words);
        if(m_textCompleter == nullptr) {
            m_textCompleter = new QCompleter(m_textCompleterModel, m_textEdit);
            m_textCompleter->setCaseSensitivity(Qt::CaseInsensitive);
            m_textCompleter->setFilterMode(Qt::MatchContains);
            m_textCompleter->setCompletionMode(QCompleter::PopupCompletion);
            m_textCompleter->setMaxVisibleItems(12);
            m_textEdit->setCompleter(m_textCompleter);
        }
    }
    if(m_textEditBtn == nullptr) {
        m_textEditBtn = new QToolButton(this);
        m_textEditBtn->setObjectName(QStringLiteral("ldTextCellBtn"));
        // CODESYS ST_BUTTONTEXT：唯一的一处 "..." 字面量（NWLTextCell.cs:220）
        m_textEditBtn->setText(QStringLiteral("..."));
        m_textEditBtn->setAutoRaise(false);
        m_textEditBtn->setFocusPolicy(Qt::NoFocus);   // 焦点留在编辑框上
        QObject::connect(m_textEditBtn, &QToolButton::clicked, this,
                         [this]() { InvokeTextCellAssistant(); });
    }
    // 焦点代理（按钮 → 编辑框）：点 "..." 时 Qt 按 ClickFocus 策略从落点向上找
    // 焦点宿主（QApplicationPrivate::giveFocusAccordingToFocusPolicy，只有自发
    // 鼠标事件才走这条），按钮自己 NoFocus 拦不住，走到画布（StrongFocus）就把
    // 焦点从编辑框抢走 —— 失焦即提交，面板在按钮 release 之前就被拆掉，按钮收
    // 不到 clicked（用户实测：点 "..." 面板直接消失、助手不弹）。挂上焦点代理
    // 后，那趟扫描走到按钮时看"按钮或它的代理已持焦点"就地打住（qapplication.cpp
    // :3714），画布拿不到焦点，点击照常走 clicked。
    m_textEditBtn->setFocusProxy(m_textEdit);

    // 面板尺寸：CODESYS 的算式逐项照搬 ——
    //   btnW = MeasureString("...", font) + (zoom < 1 ? 10*zoom : 10)
    //   面板宽 = 单元宽 + btnW + 6*zoom，高 = 单元高 + 1
    // 编辑框占 [0, 单元宽 + 6*zoom)，按钮贴面板右端
    QFont editFont = m_textCellFont;
    const bool hasFont = editFont.pixelSize() > 0 || editFont.pointSizeF() > 0;
    if(!hasFont) editFont = font();
    if(!qFuzzyCompare(m_zoom, 1.0)) {
        if(editFont.pixelSize() > 0)
            editFont.setPixelSize(qMax(6, qRound(editFont.pixelSize() * m_zoom)));
        else
            editFont.setPointSizeF(qMax(4.0, editFont.pointSizeF() * m_zoom));
    }
    m_textEdit->setFont(editFont);
    m_textEditBtn->setFont(editFont);
    const QFontMetrics fm(editFont);
    const int btnW = fm.horizontalAdvance(QStringLiteral("...")) +
                     (m_zoom < 1.0 ? qRound(10.0 * m_zoom) : 10);
    const int panelX = view.left();
    const int panelY = view.top();
    const int panelH = view.height() + 1;
    const int fieldW = qMax(24, view.width() + qRound(6.0 * m_zoom));
    m_textEdit->setGeometry(panelX, panelY, fieldW, panelH);
    m_textEditBtn->setGeometry(panelX + fieldW, panelY, qMax(18, btnW), panelH);
    m_textEdit->setText(wantText);
    m_textEdit->show();
    m_textEditBtn->show();
    m_textEdit->raise();
    m_textEditBtn->raise();
    m_textEdit->setFocus();
    m_textEdit->selectAll();
}

void DrawWidget::CommitTextCellEdit()
{
    if(!textCellEditing()) return;
    ElemLeaf *box = m_textEditBox;
    const int kind = m_textEditKind;
    const int idx = m_textEditIdx;
    const QString formal = m_textEditFormal;
    const QString txt = m_textEdit->text();
    const QString orig = m_textEditOrig;
    const TextCellHit cell = m_textEditCell;
    EndTextCellEdit(true);
    if(box == nullptr) return;
    if(txt.trimmed() == orig.trimmed()) return;   // 没改：不留撤销步
    // 写回走 MainControl → Circuit（符号闸门 + UndoRemember + ProgramChanged +
    // red-line recompute). When the gate blocks (user cancels in "add variable" / chooses "go back
    // and rename"), nothing is written back; the panel is pulled back to the same cell, keeping the
    // just-typed string for further edits -- the CODESYS edit box stays open awaiting the rename anyway;
    // the user should not have to click the cell again.
    bool blockedBySymbol = false;
    Circuit *cir = _control->GetCircuit();
    const unsigned genBeforeCommit = cir ? cir->StructGen() : 0;
    if(!_control->BoxEditTextAt(box, kind, idx, formal, txt, &blockedBySymbol)) {
        if(blockedBySymbol) {
            if(_control->IsSimulate() || _control->IsMonitor() ||
               cir == nullptr || cir->StructGen() != genBeforeCommit ||
               !cir->ContainsLeaf(box)) {
                ClearTextCellSel();
                return;
            }
            TextCellHit back = cell;
            back.box = box;
            BeginTextCellEdit(back);
            if(m_textEdit != nullptr) {
                m_textEdit->setText(txt);
                m_textEdit->selectAll();
                m_textEdit->setFocus();
            }
            QWidget::update();   // selection underlay/hover are overlays; reopening this cell needs one repaint
            return;
        }
        // 其它写回被拒（仿真/监视态、超长映射、字段不可编）：把选中态收掉，别让
        // 画面上留着一个"看起来能编却没编成"的高亮格
        ClearTextCellSel();
    }
    MarkContentDirty();
    QWidget::update();
}

void DrawWidget::AbortTextCellEdit()
{
    if(!textCellEditing()) return;
    EndTextCellEdit(false);
    QWidget::update();   // 只是把面板收起来：内容没变，缓冲照旧有效
}

void DrawWidget::EndTextCellEdit(bool commit)
{
    Q_UNUSED(commit);
    m_textEditBox = nullptr;
    m_textEditKind = -1;
    m_textEditIdx = -1;
    m_textEditFormal.clear();
    m_textEditOrig.clear();
    if(m_textEdit != nullptr) m_textEdit->hide();
    if(m_textEditBtn != nullptr) m_textEditBtn->hide();
    // 焦点还给画布：否则后续键盘（Del/Esc/方向键）全被隐藏的编辑框吃掉
    setFocus();
}

//-----------------------------------------------------------------------------
// "..." 按钮：发起输入助手（CODESYS NWLTextCell.OnButtonClick →
// CreateInputAssistantService().Invoke(_context.InputAssistantCategories)）。
// 分类按单元类型走（TextContextFactory 的 7 种上下文里与画布文本单元相关的几种）：
//   kind 0 类型名   → BoxType：结构化 POU 目录（功能块/函数）→ 换被调 POU
//   kind 1 实例名   → BoxInstance：实例调用 → 选一个实例名
//   kind 2/3 实参   → Variable/ILOperand：变量与常量 → 选一个操作数
//   kind 4 触点/线圈名 → 同上（操作数列表；CODESYS 里触点名字挂的也是变量上下文）
// 选中结果写进编辑框（与 CODESYS 一致：只填文本，回车才提交），随后立刻提交，
// 省掉"选了还要再按一次回车"这一下 —— CODESYS 在这个回调里也是直接赋给编辑框
// 文本，只是它的编辑框默认行为把焦点变化当提交。
//-----------------------------------------------------------------------------
void DrawWidget::InvokeTextCellAssistant()
{
    if(!textCellEditing()) return;
    // 助手是模态：它一起来焦点就离开编辑框（失焦→提交那条路必须临时封住），
    // 选完把值填进编辑框再提交 —— 与 CODESYS OnButtonClick 的顺序一致
    struct BusyGuard {
        bool *flag;
        explicit BusyGuard(bool *f) : flag(f) { *f = true; }
        ~BusyGuard() { *flag = false; }
    } busy(&m_textAsstBusy);
    const int kind = m_textEditKind;
    ElemLeaf *const editBox = m_textEditBox;
    Circuit *cir = _control->GetCircuit();
    const unsigned genBeforeAsst = cir ? cir->StructGen() : 0;
    QString pickedText;
    if(kind == 0) {
        // 与"插入 ST 调用盒"同一个助手（同一份目录：EditorServices::GetStCallCatalog）
        StCallPouInfo picked;
        if(!EditorServices::ShowInsertAssistant(EditorServices::GetStCallCatalog(),
                                               &picked, this))
            return;
        if(picked.name.isEmpty()) return;
        pickedText = picked.name;
    } else {
        // 操作数助手：候选词表由宿主注入（与 ST 补全、LD 属性框补全同一份）
        QString out;
        const QString title = (kind == 1) ? tr("Instance")
                              : (kind == 2) ? tr("Input argument")
                              : (kind == 3) ? tr("Output argument")
                                            : tr("Operand");   // kind 4：触点/线圈名
        if(!Dialogs::ShowOperandAssistant(EditorServices::OperandEntries(), title,
                                         m_textEdit->text(), &out, this))
            return;
        pickedText = out;
    }
    if(!textCellEditing() || m_textEditBox != editBox ||
       _control->IsSimulate() || _control->IsMonitor() ||
       cir == nullptr || cir->StructGen() != genBeforeAsst ||
       !cir->ContainsLeaf(editBox)) {
        EndTextCellEdit(false);
        ClearTextCellSel();
        return;
    }
    m_textEdit->setText(pickedText);
    // 助手选定即定稿（等价于用户填完按回车）
    CommitTextCellEdit();
}

//-----------------------------------------------------------------------------
// 文字单元的选中/悬停底（CODESYS NWLTextCell.OnPaintCellLayer）：选中 =
// Color.FromArgb(247,226,234) 实底，鼠标悬停 = LightGray 实底。绘制期登记表
// 已经建好，这里只是按登记项补一层底色 —— 覆盖层阶段（裁剪已关）调用。
//-----------------------------------------------------------------------------
void DrawWidget::DrawTextCellSelection(PainterPtr Hcr)
{    if(m_textCells.empty()) return;
    if(_control->IsSimulate() || _control->IsMonitor()) return;
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    Hcr->setBrush(Qt::NoBrush);
    for(const TextCellHit &h : m_textCells) {
        const bool selected = (h.box == m_textSelBox && h.kind == m_textSelKind &&
                               h.idx == m_textSelIdx);
        const bool hovered = m_textHoverSet && h.box == m_textHoverBox &&
                             h.kind == m_textHoverKind && h.idx == m_textHoverIdx;
        if(!selected && !hovered) continue;
        // 正在编辑的那一格不再画底：面板（子控件）已经盖在上面
        if(textCellEditing() && selected && h.box == m_textEditBox &&
           h.kind == m_textEditKind && h.idx == m_textEditIdx)
            continue;
        Hcr->setPen(Qt::NoPen);
        const bool darkBg = HighlightColours.bg.lightness() < 128;
        if(selected) {
            // 与 DrawSelectedBand 统一主题选中色（selected 半透明底 + 1px 描边）
            QColor band(HighlightColours.selected);
            band.setAlpha(darkBg ? 72 : 55);
            Hcr->setBrush(band);
            Hcr->drawRoundedRect(h.r, 4.0, 4.0);
            Hcr->setBrush(Qt::NoBrush);
            QColor edge(HighlightColours.selected);
            Hcr->setPen(QPen(edge, 1));
            Hcr->drawRoundedRect(h.r.adjusted(0.5, 0.5, -0.5, -0.5), 4.0, 4.0);
        } else {
            QColor band = darkBg ? QColor(255, 255, 255, 36)
                                 : QColor(211, 211, 211, 110);
            Hcr->setBrush(band);
            Hcr->drawRoundedRect(h.r, 4.0, 4.0);
        }
    }
    Hcr->restore();
}

// 悬停单元变了才重绘（纯覆盖层：内容没变，走 QWidget::repaint）。
// 监视/仿真态不认（那两态下单元不可编，给个灰色的"可编"提示会误导）。
void DrawWidget::UpdateTextCellHover(const QPoint &viewportPt)
{
    if(_control->IsSimulate() || _control->IsMonitor() || textCellEditing()) {
        if(m_textHoverSet) {
            m_textHoverSet = false;
            m_textHoverBox = nullptr;
            m_textHoverKind = -1;
            m_textHoverIdx = -1;
            QWidget::repaint();
        }
        return;
    }
    const QPointF cp = ToContent(viewportPt);
    const TextCellHit *cell = TextCellAt(cp);
    const bool changed = m_textHoverSet != (cell != nullptr) ||
        (cell != nullptr && (cell->box != m_textHoverBox ||
                             cell->kind != m_textHoverKind ||
                             cell->idx != m_textHoverIdx));
    if(!changed) return;
    m_textHoverSet = (cell != nullptr);
    m_textHoverBox = cell ? cell->box : nullptr;
    m_textHoverKind = cell ? cell->kind : -1;
    m_textHoverIdx = cell ? cell->idx : -1;
    QWidget::repaint();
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
static const int kCtxMenuSymGotoDef  = -101;
static const int kCtxMenuSymCrossRef = -102;
static const int kCtxMenuSymRename   = -103;
static const int kCtxMenuSymWatch    = -104;

static QString PrimarySymbolNameOf(const ElemLeaf *leaf, int which)
{
    if(leaf == nullptr) return QString();
    const char *src = nullptr;
    switch(which) {
    case ELEM_CONTACTS: src = leaf->d.contacts.name; break;
    case ELEM_COIL:     src = leaf->d.coil.name; break;
    case ELEM_TON:
    case ELEM_TOF:
    case ELEM_RTO:      src = leaf->d.timer.name; break;
    case ELEM_CTU:
    case ELEM_CTD:
    case ELEM_CTC:      src = leaf->d.counter.name; break;
    case ELEM_RES:      src = leaf->d.reset.name; break;
    case ELEM_RS:       src = leaf->d.rs.name; break;
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING: src = leaf->d.oneShot.name; break;
    case ELEM_MOVE:     src = leaf->d.move.dest; break;
    case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV: case ELEM_MOD:
        src = leaf->d.math.dest; break;
    case ELEM_ST_CALL:
        src = (leaf->d.stCall.instance[0] != '\0') ? leaf->d.stCall.instance
                                                   : leaf->d.stCall.pou;
        break;
    default: break;
    }
    if(src == nullptr) return QString();
    const QString s = QString::fromUtf8(src).trimmed();
    if(s.isEmpty() || s == QLatin1String("???")) return QString();
    return s;
}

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
        const bool hasPou = (leaf != nullptr && leaf->d.stCall.pou[0] != '\0');
        QAction *srcA = AddCtxAction(menu, QStringLiteral("m_goto"),
                                     QObject::tr("编辑源码（到下一层）"),
                                     MNU_ST_CALL_OPEN_SOURCE);
        srcA->setEnabled(hasPou);
        AddCtxAction(menu, QStringLiteral("m_stcall"),
                     QObject::tr("参数映射…"), MNU_ST_CALL_EDIT_PARAMS);
        menu.addSeparator();
        QAction *updA = AddCtxAction(menu, QStringLiteral("m_upd_par"),
                                     QObject::tr("更新参数"),
                                     MNU_UPDATE_STCALL_PARAMS);
        updA->setEnabled(hasPou);
        AddCtxAction(menu, QStringLiteral("m_del_el"),
                     QObject::tr("删除未使用的FB调用参数"),
                     MNU_PRUNE_STCALL_PARAMS);
        QAction *hideA = AddCtxAction(menu, QStringLiteral("m_tgl_comment"),
                                      QObject::tr("隐藏默认参数"),
                                      MNU_ST_CALL_TOGGLE_HIDE);
        hideA->setCheckable(true);
        hideA->setChecked(leaf != nullptr && leaf->d.stCall.hideUnused != FALSEQ);
        // CODESYS 的 Set Output Connection（调用盒右键，与 LD/FBD 菜单同一条命令、
        // 同一个 Ctrl+W）：方块有多个 BOOL 输出引脚时，本级梯级的能量线取哪一个。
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
    // ---- 断点（CODESYS Debug 菜单的右键入口：F9 切换 + Enable/Disable）----
    // 元素级优先；注释元件与 F9 一样落到梯级级，勾选态按实际落点读模型。
    // "禁用/启用"只对已打上断点的情形开放 —— 没有断点时禁用一个不存在的断点
    // 没有意义（Circuit 侧同样拒绝）。
    {
        Circuit *cir = _control != nullptr ? _control->GetCircuit() : nullptr;
        bool hasBp = false, bpOff = false;
        if(leaf != nullptr && which != ELEM_COMMENT) {
            hasBp = leaf->breakpoint != FALSEQ;
            bpOff = hasBp && leaf->breakpointOff != FALSEQ;
        } else if(cir != nullptr) {
            const int rung = cir->RungContainingSelected();
            if(rung >= 0 && rung < cir->Plc()->numRungs &&
               cir->Plc()->rungs[rung] != nullptr) {
                hasBp = cir->Plc()->rungs[rung]->breakpoint != FALSEQ;
                bpOff = hasBp &&
                        cir->Plc()->rungs[rung]->breakpointOff != FALSEQ;
            }
        }
        QAction *bpA = AddCtxAction(menu, QStringLiteral("m_bp"),
                                    QObject::tr("切换断点"), MNU_BREAKPOINT_TOGGLE);
        bpA->setCheckable(true);
        bpA->setChecked(hasBp);
        QAction *offA = AddCtxAction(menu, QStringLiteral("m_bp_off"),
                                     QObject::tr("禁用/启用断点"),
                                     MNU_BREAKPOINT_DISABLE);
        offA->setEnabled(hasBp);
        offA->setCheckable(true);
        offA->setChecked(bpOff);
        menu.addSeparator();
    }
    menu.addSeparator();
    AddCopyMoveDelete(menu);
    // 方向性粘贴（CODESYS PasteAbove / PasteBelow / PasteRight；打通跨 POU 剪贴板）
    {
        Circuit *cirP = _control != nullptr ? _control->GetCircuit() : nullptr;
        const bool hasClip = (cirP != nullptr && cirP->HasClipboard()) ||
                             EditorServices::HasExternalClipboard();
        QAction *pAbove = AddCtxAction(menu, QStringLiteral("m_paste"),
                                       QObject::tr("粘贴到上方 (并联)"), MNU_PASTE_ABOVE);
        QAction *pBelow = AddCtxAction(menu, QStringLiteral("m_paste"),
                                       QObject::tr("粘贴到下方 (并联)"), MNU_PASTE_BELOW);
        QAction *pRight = AddCtxAction(menu, QStringLiteral("m_paste"),
                                       QObject::tr("粘贴到右侧 (串联)"), MNU_PASTE_RIGHT);
        pAbove->setEnabled(hasClip);
        pBelow->setEnabled(hasClip);
        pRight->setEnabled(hasClip);
    }
    // 批DN：符号级导航/重构/监视快捷入口（对齐 CODESYS 右键菜单）
    if(EditorServices::HasElementSymbolActionHook()) {
        const QString sym = PrimarySymbolNameOf(leaf, which);
        if(!sym.isEmpty()) {
            menu.addSeparator();
            AddCtxAction(menu, QStringLiteral("m_goto"),
                         QObject::tr("转到定义 (%1)").arg(sym), kCtxMenuSymGotoDef);
            AddCtxAction(menu, QStringLiteral("m_goto"),
                         QObject::tr("查找所有引用 (%1)").arg(sym), kCtxMenuSymCrossRef);
            AddCtxAction(menu, QStringLiteral("m_ed_comment"),
                         QObject::tr("重命名变量 (%1)…").arg(sym), kCtxMenuSymRename);
            AddCtxAction(menu, QStringLiteral("m_sim_mode"),
                         QObject::tr("添加到监视表 (%1)").arg(sym), kCtxMenuSymWatch);
        }
    }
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
    // 同步覆盖常规显示矩阵、喂养支路符号本体（FeedLegAt）与拉长方块下半身（FedBoxBodyAt）；
    // 若命中的元件已在当前多选集中，保留多选，不因右键而把框选清空。
    const int gy = (p.y() + FONT_HEIGHT/2 - Y_PADDING)/(POS_HEIGHT*FONT_HEIGHT);
    const int gx = circuit->GxAtPx(p.x(), gy);   // 可变列宽：过梯级的列表
    ElemLeaf *hitLeaf = circuit->ConnectableLeafAt(gx, gy);
    int hitWhich = (hitLeaf != nullptr) ? circuit->GetDisplayMatrixWhich()[gx][gy] : 0;
    int hitAnchorGx = gx, hitAnchorGy = gy;
    bool hitFromSpecial = false;
    if(!headerClick && hitLeaf == nullptr) {
        BOOL legOnGlyph = FALSEQ;
        ElemLeaf *legLeaf = nullptr;
        int legGx = -1, legGy = -1;
        if(FeedLegAt(QPointF(p), &legLeaf, &legGx, &legGy, &legOnGlyph) &&
           legOnGlyph && legLeaf != nullptr) {
            const int w = circuit->WhichOfLeaf(legLeaf);
            if(w != 0) {
                hitLeaf = legLeaf;
                hitWhich = w;
                hitAnchorGx = legGx;
                hitAnchorGy = legGy;
                hitFromSpecial = true;
            }
        } else if(const std::pair<QRectF, ElemLeaf *> *bb = FedBoxBodyAt(QPointF(p))) {
            const int w = circuit->WhichOfLeaf(bb->second);
            if(w != 0) {
                hitLeaf = bb->second;
                hitWhich = w;
                hitAnchorGx = -1;
                hitAnchorGy = -1;
                circuit->FindLeafAnchor(hitLeaf, &hitAnchorGx, &hitAnchorGy);
                hitFromSpecial = true;
            }
        }
    }

    // ---- 导线 / BOOL 引脚引线上的右键菜单（编辑态且未命中元件本体）----
    if(!headerClick && hitLeaf == nullptr && editable) {
        ElemLeaf *pinBox = nullptr;
        int pinRow = -1;
        const bool onWire = WirePressHitAt(gx, gy, QPointF(p));
        const bool onPinArg = !onWire && PinArgBoxAt(QPointF(p), &pinBox, &pinRow);
        if(onWire || onPinArg) {
            MarkContentDirty();
            if(onPinArg) SelectPinWireByBox(pinBox, pinRow);
            else         SelectWireAt(QPointF(p));
            QWidget::repaint();

            QMenu wireMenu(this);
            QAction *pinNoA = nullptr, *pinNcA = nullptr, *pinRA = nullptr, *pinFA = nullptr;
            if(HasPinSelection()) {
                pinNoA = wireMenu.addAction(LadderMenuIcon(QStringLiteral("m_contact")),
                                            QObject::tr("在引脚插入常开触点 (Ctrl+K)"));
                pinNcA = wireMenu.addAction(LadderMenuIcon(QStringLiteral("m_contact_n")),
                                            QObject::tr("在引脚插入常闭触点"));
                pinRA  = wireMenu.addAction(LadderMenuIcon(QStringLiteral("m_edge_up")),
                                            QObject::tr("在引脚插入上升沿触点"));
                pinFA  = wireMenu.addAction(LadderMenuIcon(QStringLiteral("m_edge_dn")),
                                            QObject::tr("在引脚插入下降沿触点"));
                wireMenu.addSeparator();
            }
            ElemLeaf *wireOwner = HasWireSelection() ? WireSpanOwnerAt(m_wireSelPos) : nullptr;
            QAction *delBrA = nullptr;
            if(wireOwner != nullptr && circuit->IsInParallelLeg(wireOwner)) {
                delBrA = wireMenu.addAction(LadderMenuIcon(QStringLiteral("m_del_branch")),
                                            QObject::tr("删除整条并联支路 (Del)"));
            }
            QAction *armBrA = wireMenu.addAction(LadderMenuIcon(QStringLiteral("m_par_below")),
                                                 m_branchArm
                                                     ? QObject::tr("取消分支起点 (B)")
                                                     : QObject::tr("设为分支起点 (B)"));
            wireMenu.addSeparator();
            AddInsertBoxSubmenu(wireMenu);
            UiPort::SetMenuBackgroundBlur(&wireMenu);
            const unsigned wireGen = circuit->StructGen();
            QAction *gotW = wireMenu.exec(event->globalPos());
            if(gotW != nullptr) {
                if(_control->IsSimulate() || _control->IsMonitor()) {
                    event->accept();
                    return;
                }
                if(gotW == pinNoA) {
                    if(circuit->StructGen() == wireGen)
                        _control->ContactOnPinSelection(FALSEQ, FALSEQ, FALSEQ);
                } else if(gotW == pinNcA) {
                    if(circuit->StructGen() == wireGen)
                        _control->ContactOnPinSelection(TRUEQ, FALSEQ, FALSEQ);
                } else if(gotW == pinRA) {
                    if(circuit->StructGen() == wireGen)
                        _control->ContactOnPinSelection(FALSEQ, TRUEQ, FALSEQ);
                } else if(gotW == pinFA) {
                    if(circuit->StructGen() == wireGen)
                        _control->ContactOnPinSelection(FALSEQ, FALSEQ, TRUEQ);
                } else if(gotW == delBrA) {
                    if(circuit->StructGen() == wireGen && circuit->ContainsLeaf(wireOwner)) {
                        ClearWireSelection();
                        _control->DeleteBranchOfLeaf(wireOwner);
                    }
                } else if(gotW == armBrA) {
                    if(m_branchArm) {
                        m_branchArm = false;
                    } else if(HasWireSelection()) {
                        m_branchRung = RungAtPoint(m_wireSelPos.toPoint());
                        if(m_branchRung >= 0) {
                            m_branchArm = true;
                            m_branchAnchor = m_wireSelPos;
                        }
                    }
                } else if(gotW->data().toInt() != 0) {
                    if(circuit->StructGen() == wireGen)
                        _control->ProcessMenu(gotW->data().toInt());
                }
                repaint();
            }
            event->accept();
            return;
        }
    }

    if(!headerClick && (hitLeaf != nullptr || editable)) {
        const bool keepMulti = (hitLeaf != nullptr && circuit->HasMultiSelection() &&
                                (hitLeaf == circuit->GetSelected() ||
                                 circuit->IsMultiSelected(hitLeaf)));
        if(!keepMulti) {
            if(hitFromSpecial && hitAnchorGx >= 0 && hitAnchorGy >= 0) {
                ClearWireSelection();
                circuit->SelectElement(hitAnchorGx, hitAnchorGy, SELECTED_RIGHT);
            } else {
                _control->MoveCursorMouseClick(p.x(), p.y());
            }
            repaint();
        }
    }

    // ---- 元件级菜单（含 ST_CALL / 触点 / 线圈 / 各类指令盒，统一入口）----
    // 光标已由上面的"右键先选中"挪到命中元件上（多选态下保留多选），转换/断点/
    // 复制/删除/支路命令统一由 BuildElementContextMenu 构建，避免 ST_CALL 缺项。
    if(hitLeaf != nullptr && editable && !headerClick) {
        QMenu menu(this);
        BuildElementContextMenu(hitLeaf, hitWhich, menu);
        UiPort::SetMenuBackgroundBlur(&menu);
        const unsigned elemGen = circuit->StructGen();
        QAction *got = menu.exec(event->globalPos());
        if(got != nullptr) {
            if(_control->IsSimulate() || _control->IsMonitor() ||
               circuit->StructGen() != elemGen || !circuit->ContainsLeaf(hitLeaf)) {
                event->accept();
                return;
            }
            const int code = got->data().toInt();
            if(code == kCtxMenuEditElement) {
                _control->EditSelectedElement();
            } else if(code == kCtxMenuSymGotoDef || code == kCtxMenuSymCrossRef ||
                      code == kCtxMenuSymRename  || code == kCtxMenuSymWatch) {
                const QString sym = PrimarySymbolNameOf(hitLeaf, hitWhich);
                if(!sym.isEmpty()) {
                    const int act = (code == kCtxMenuSymGotoDef)  ? 0
                                  : (code == kCtxMenuSymCrossRef) ? 1
                                  : (code == kCtxMenuSymRename)   ? 2 : 3;
                    EditorServices::RequestElementSymbolAction(sym, act);
                }
            } else if(code != 0) {
                _control->ProcessMenu(code);
            }
            update();
        }
        event->accept();
        return;
    }

    // ---- 批BO / 批DJ：在线（仿真/监视）态命中元件 -> 写值/强制/释放 + 单步到此/切换断点 ----
    if(hitLeaf != nullptr && !headerClick && !editable &&
       (EditorServices::HasElementStepToHook() || EditorServices::HasElementOnlineActionHook())) {
        const QString key = _control->BreakpointKeyOf(hitLeaf);
        QString varName = MonitorNameAt(QPointF(p));
        if(varName.isEmpty()) {
            switch(hitWhich) {
            case ELEM_CONTACTS: varName = QString::fromUtf8(hitLeaf->d.contacts.name); break;
            case ELEM_COIL:     varName = QString::fromUtf8(hitLeaf->d.coil.name); break;
            case ELEM_TON:
            case ELEM_TOF:
            case ELEM_RTO:      varName = QString::fromUtf8(hitLeaf->d.timer.name); break;
            case ELEM_CTU:
            case ELEM_CTD:
            case ELEM_CTC:      varName = QString::fromUtf8(hitLeaf->d.counter.name); break;
            case ELEM_MOVE:     varName = QString::fromUtf8(hitLeaf->d.move.dest); break;
            default: break;
            }
        }
        const bool canVal = !varName.isEmpty() && EditorServices::HasElementOnlineActionHook();
        const bool canStep = !key.isEmpty() && EditorServices::HasElementStepToHook();
        if(canVal || canStep) {
            QMenu stepMenu(this);
            QAction *writeA = nullptr;
            QAction *forceA = nullptr;
            QAction *releaseA = nullptr;
            if(canVal) {
                writeA = stepMenu.addAction(QObject::tr("写入值…"));
                writeA->setStatusTip(QObject::tr("改这一格一次：下一拍可被程序或输入覆盖"));
                forceA = stepMenu.addAction(QObject::tr("强制值…"));
                forceA->setStatusTip(QObject::tr("冻结这一格：程序与输入都写不进去，直到释放"));
                releaseA = stepMenu.addAction(QObject::tr("释放强制"));
                releaseA->setStatusTip(QObject::tr("撤销这一格的冻结，让它回到被程序回写"));
                if(canStep) stepMenu.addSeparator();
            }
            QAction *stepA = nullptr;
            QAction *bpA = nullptr;
            if(canStep) {
                stepA = stepMenu.addAction(
                    LadderMenuIcon(QStringLiteral("m_bp")), QObject::tr("单步到此"));
                stepA->setStatusTip(QObject::tr("继续运行，停在这一枚（一次性；"
                                               "命中即撤，不进断点表）"));
                bpA = stepMenu.addAction(
                    LadderMenuIcon(QStringLiteral("m_bp")), QObject::tr("切换断点"));
                bpA->setCheckable(true);
                bpA->setChecked(hitLeaf->breakpoint != FALSEQ);
                bpA->setStatusTip(QObject::tr("停在这一枚（进断点表，随下发到设备）"));
            }
            UiPort::SetMenuBackgroundBlur(&stepMenu);
            const unsigned stepGen = circuit->StructGen();
            QAction *gotBp = stepMenu.exec(event->globalPos());
            if(gotBp != nullptr && circuit->StructGen() == stepGen && circuit->ContainsLeaf(hitLeaf)) {
                if(gotBp == writeA) EditorServices::RequestElementOnlineAction(varName, 0);
                else if(gotBp == forceA) EditorServices::RequestElementOnlineAction(varName, 1);
                else if(gotBp == releaseA) EditorServices::RequestElementOnlineAction(varName, 2);
                else if(gotBp == stepA) EditorServices::RequestElementStepTo(key);
                else if(gotBp == bpA) _control->ToggleBreakpointForElement(hitLeaf);
            }
            event->accept();
            return;
        }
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
    const unsigned rungGen = circuit->StructGen();
    QAction *got = menu.exec(event->globalPos());
    if(!got) return;
    const bool viewAction = (got == gotoA || got == foldAllA || got == unfoldAllA || got == togA);
    const bool editableNow = !_control->IsSimulate() && !_control->IsMonitor();
    if(!editableNow && !viewAction) return;
    if(circuit->StructGen() != rungGen || rung < 0 || rung >= plc->numRungs) return;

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
        // 得电标记墨色：亮色主题压黑墨；暗色主题的得电蓝是亮天蓝，黑墨压在
        // 上面就是"一高亮字就变黑"，必须白墨（两套各一档，不拿 simBg 反推）。
        HighlightColours.simMark = dark ? UiPort::RGBQ(255, 255, 255)
                                        : UiPort::RGBQ(0, 0, 0);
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
    // 无障碍：画布是自绘控件，没有子控件可念 —— 屏幕阅读器至少要知道这是
    // 梯形图编辑器、以及格子怎么走（Tab/方向键）。角色交给 Qt 默认的
    // QWidget 即可，名称与说明是这里唯一能补的信息。
    setAccessibleName(QStringLiteral("Ladder diagram editor"));
    setAccessibleDescription(QStringLiteral(
        "Ladder logic canvas. Tab / Shift+Tab move the cell cursor right / left, "
        "arrow keys move it, Enter edits the selected element."));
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

    // P1 度量集中：实测一次"绘制真正用的字体"（只报不改正，见 ldmetrics.h）。
    // 取样必须走 SelectObjectQ 这条与绘制相同的字体变换路径 —— 另行复刻一份
    // "family + pixelSize"算式做探针，迟早变成"探针看对的、画布画错的"。
    {
        QImage probeDev(8, 8, QImage::Format_ARGB32);
        QPainter probeHcr(&probeDev);
        UiPort::SelectObjectQ(&probeHcr, FixedWidthFont);
        LdMetricsReportFontOnce(probeHcr.font());
    }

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
    MarkAppearanceDirty();   // 只换颜色：矩阵与指纹一个都不用动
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
