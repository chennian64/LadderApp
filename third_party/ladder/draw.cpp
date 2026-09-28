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
#include "simulate.h"
#include <QPainterPath>
#include <QToolTip>
#include <QMenu>
#include <QLineEdit>
#include <QKeyEvent>
#include <QScrollArea>
#define TOO_LONG Lang::Tr("!!!too long!!!")

// 网络表头文字的起笔 x：让开左母线（母线在 X_PADDING-FONT_WIDTH 起宽 4），
// 否则 "Program" 的头几个字要压在灰条上糊成一片
constexpr int RUNG_HDR_X = X_PADDING + 4;

#define DM_BOUNDS(gx, gy) { \
    if((gx) >= DISPLAY_MATRIX_X_SIZE || (gx) < 0) oops(); \
    if((gy) >= DISPLAY_MATRIX_Y_SIZE || (gy) < 0) oops(); \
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

    case VK_RETURNQ:
        if(!_control->IsMonitor())
            _control->EditSelectedElement();
        repaint();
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
}

void DrawWidget::mousePressEvent(QMouseEvent* event)
{
    if(event->button() == Qt::LeftButton && !_control->IsSimulate()) {
        // 表头那一格不属于任何网络体：按在它上面不该起拉线
        m_wirePressPos = (RungHeaderAt(event->pos(), nullptr) >= 0)
                       ? QPoint(-1, -1) : event->pos();
        m_wireCurPx = event->pos();
        ResetWireDrag();
    }
}

void DrawWidget::mouseMoveEvent(QMouseEvent* event)
{
    if(!(event->buttons() & Qt::LeftButton)) {
        // 无按键移动＝悬浮：命中被省略号截断的文本就弹出完整内容
        QString tip;
        if(TipAt(event->pos(), &tip))
            QToolTip::showText(event->globalPosition().toPoint(), tip, this);
        else
            QToolTip::hideText();
        return;
    }
    if(_control->IsSimulate()) return;

    if(!m_wireDragging) {
        if((event->pos() - m_wirePressPos).manhattanLength() < 12) return;
        int gx, gy;
        PosToGrid(m_wirePressPos, &gx, &gy);
        if(gx < 0 || gy < 0) return;
        m_wireSrcGx = gx;
        m_wireSrcGy = gy;
        // 按下处命中画出来的走线＝从节点拉线（元件符号处不画线，天然排除，
        // 所以按在符号上仍是原来的"拖动元件"语义）
        m_wireSrcIsWire = WireSpanAt(m_wirePressPos, nullptr) ? true : false;
        m_wireSrc = m_wireSrcIsWire ? nullptr
                                    : _control->GetCircuit()->ConnectableLeafAt(gx, gy);
        if(m_wireSrc) {
            m_wireWireMode = false;  // 按在元件上：可移动并联/拖出新支路
        } else {
            // 按在导线/空白上：只能拉出新支路，节点属于本行最近元件所在梯级
            m_wireWireMode = true;
            m_wireRungLeaf = _control->GetCircuit()->NearestLeafInRow(gx, gy);
            if(!m_wireRungLeaf) return;  // 梯级间空隙，不进入拉线
        }
        m_wireDragging = true;
    }

    m_wireCurPx = event->pos();
    int gx, gy;
    PosToGrid(event->pos(), &gx, &gy);
    m_wireCurGx = gx;
    m_wireCurGy = gy;
    ElemLeaf *probeSrc = m_wireWireMode ? m_wireRungLeaf : m_wireSrc;
    ElemLeaf *dst = _control->GetCircuit()->ConnectableLeafAt(gx, gy);
    if(dst) {
        m_wireValid = _control->GetCircuit()->WireConnectProbe(probeSrc, dst)
                          == Circuit::WIRE_OK;
    } else {
        // 空白格：同列有锚点（或整列空白）且同梯级即可拖出新支路
        ElemLeaf *anchor = nullptr;
        BOOL above = FALSEQ;
        m_wireValid = _control->GetCircuit()->WireAnchorForCell(
            probeSrc, gx, gy, &anchor, &above) == Circuit::WIRE_OK;
    }
    repaint();
}

void DrawWidget::DrawWirePreview(PainterPtr Hcr)
{
    if(!m_wireDragging) return;
    if(!m_wireWireMode && !m_wireSrc) return;
    const qreal cellW = POS_WIDTH*FONT_WIDTH;
    // 预览两端跟随真实鼠标位置：起点＝按下处，终点＝当前光标处，
    // 中间转折列吸附到最近的列中心（钳制在两端之间避免迂回）
    const qreal sx = m_wirePressPos.x();
    const qreal sy = m_wirePressPos.y();
    const qreal tx = m_wireCurPx.x();
    const qreal ty = m_wireCurPx.y();
    qreal mx = X_PADDING + (qRound((sx + tx)*0.5/cellW - 0.5) + 0.5)*cellW;
    mx = qBound(qMin(sx, tx), mx, qMax(sx, tx));

    const QColor col = m_wireValid ? QColor(30, 190, 90) : QColor(210, 90, 90);
    Hcr->save();
    Hcr->setPen(QPen(col, 2, Qt::DashLine));
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    Hcr->drawLine(QPointF(sx, sy), QPointF(mx, sy));
    Hcr->drawLine(QPointF(mx, sy), QPointF(mx, ty));
    Hcr->drawLine(QPointF(mx, ty), QPointF(tx, ty));
    Hcr->setPen(Qt::NoPen);
    Hcr->setBrush(QBrush(col));
    Hcr->drawEllipse(QPointF(sx, sy), 4, 4);
    Hcr->drawEllipse(QPointF(tx, ty), 4, 4);
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 登记一条画出来的水平走线（DrawLine/DrawLineF 的横线分支调用）
//-----------------------------------------------------------------------------
void DrawWidget::NoteWireSpan(qreal yPx, qreal x0, qreal x1)
{
    if(x1 - x0 < 1.0) return;
    m_wireSpans.push_back({yPx, qMin(x0, x1), qMax(x0, x1)});
}

//-----------------------------------------------------------------------------
// 走线段命中测试：先找离 p 最近的那条能量线（半字符行容差内），再把与该点
// 相接的线段向左右合并成整段（相接判定留 2px 余量，元件符号处 20+px 的空档
// 自然断开）。返回合并后的像素矩形。
//-----------------------------------------------------------------------------
BOOL DrawWidget::WireSpanAt(const QPointF &p, QRectF *out) const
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
    if(!have) return FALSEQ;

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
    if(!hit) return FALSEQ;
    if(out) *out = QRectF(x0, lineY - FONT_HEIGHT/2.0, x1 - x0, FONT_HEIGHT);
    return TRUEQ;
}

void DrawWidget::SelectWireAt(const QPointF &p)
{
    QRectF r;
    if(WireSpanAt(p, &r)) {
        m_wireSelPos = p;
        m_wireSelActive = true;
    } else {
        m_wireSelActive = false;
    }
}

//-----------------------------------------------------------------------------
// 走线选中段：CODESYS 式整段网络线着色（半透明填充 + 描边）。每次绘制按
// 取样点重算线段，结构变化导致该点不再落在走线上时自动取消高亮。
//-----------------------------------------------------------------------------
void DrawWidget::DrawSelectedWire(PainterPtr Hcr)
{
    if(!m_wireSelActive || _control->IsSimulate()) return;
    QRectF r;
    if(!WireSpanAt(m_wireSelPos, &r)) {
        m_wireSelActive = false;
        return;
    }

    DrawSelectedBand(Hcr, r);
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
// 选中态统一口径：走线选中（DrawSelectedWire）和元件选中（触点/线圈/指令方块）
// 都是同一层 selected 色 1px 描边 + 同色 alpha 55 半透明底。
// 单独成函数就是为了两处不会各自漂移。
//-----------------------------------------------------------------------------
void DrawWidget::DrawSelectedBand(QPainter *Hcr, const QRectF &r)
{
    if(r.isEmpty()) return;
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
    for(const auto& kv : m_valueChips) {
        Hcr->setPen(Qt::NoPen);
        Hcr->setBrush(QColor(HighlightColours.chipBg));
        Hcr->drawRoundedRect(kv.first, 3, 3);
        // 芯片文字用实线笔直接设色（SetTextColorQ 会沿用 NoPen 样式导致不绘制）
        Hcr->setPen(QPen(QColor(HighlightColours.chipText)));
        Hcr->drawText(kv.first, Qt::AlignCenter, kv.second);
    }
    Hcr->restore();
}

void DrawWidget:: mouseReleaseEvent(QMouseEvent* event)
{
    QPoint wy = event->pos();
    if((wy.x() <= 0) || (wy.y() <= 0)) {
        ResetWireDrag();
        return;
    }
    if(m_wireDragging) {
        int gx, gy;
        PosToGrid(wy, &gx, &gy);
        if(gx >= 0 && gy >= 0) {
            bool dstIsWire = WireSpanAt(wy, nullptr) ? true : false;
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
        if(!_control->IsSimulate() && RungHeaderAt(wy, nullptr) < 0) {
            _control->MoveCursorMouseClick(wy.x(), wy.y());
            // 点击处若落在画出来的走线上，把整段网络线标成选中态（CODESYS 式）；
            // 上面的插入锚点语义保持不变，选中段只作高亮与拉线起点
            SelectWireAt(wy);
        }
        repaint();
        break;
    }
}
void DrawWidget:: mouseDoubleClickEvent(QMouseEvent* event)
{
    QPoint wy = event->pos();
    if((wy.x() <= 0) || (wy.y() <= 0))
        return;
    switch (event->button())
    {
    case Qt::LeftButton: {
        // 双击表头：原地改程序段名称 / 网络注释（CODESYS 式）
        BOOL onComment = FALSEQ;
        int rung = RungHeaderAt(wy, &onComment);
        if(rung >= 0) {
            StartRungTextEdit(rung, onComment);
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
// ST_CALL 喂养模式（CODESYS 多引脚功能块样式）辅助：并联的最后一个成员是
// ST_CALL 方块、且映射里带 形参=$wf_<实例>_<形参> 内部走线对时，并联分支
// 不再复接成右母线，而是各自接到方块的一个输入引脚（行 0 = 梯级能量行，
// 直连驱动）。$wf_ 对的顺序 = 分支顺序，由“盒加输入触点”命令生成。
//-----------------------------------------------------------------------------
static BOOL IsParallelFeedMode(const ElemSubcktParallel *p, ElemLeaf **box = nullptr)
{
    if(p->count < 2 || p->contents[p->count-1].which != ELEM_ST_CALL)
        return FALSEQ;
    ElemLeaf *l = static_cast<ElemLeaf *>(p->contents[p->count-1].d.any);
    if(!l || !strstr(l->d.stCall.mapping, "$wf_"))
        return FALSEQ;
    if(box) *box = l;
    return TRUEQ;
}

// 映射里的 $wf_ 形参（顺序 = 分支顺序）
static QStringList StCallWfFormals(const ElemLeaf *box)
{
    QStringList formals;
    QString mapping = QString::fromUtf8(box->d.stCall.mapping);
    for(const QString &pair : mapping.split(',')) {
        int eq = pair.indexOf('=');
        if(eq > 0 && pair.mid(eq + 1).trimmed().startsWith("$wf_"))
            formals.append(pair.left(eq).trimmed());
    }
    return formals;
}

// 第 k 个 $wf_ 形参在方块引脚表中的行号（0 = 能量行；找不到时退化为 k+1）
static int StCallWfPinRow(const QList<QPair<QString, QString>> &ins,
    const QStringList &wf, int k)
{
    if(k >= 0 && k < wf.size()) {
        for(int i = 1; i < ins.size(); i++)
            if(ins[i].first == wf[k]) return i;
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
    case ELEM_READ_ADC:
    case ELEM_SET_PWM:
    case ELEM_UART_RECV:
    case ELEM_UART_SEND:
    case ELEM_MASTER_RELAY:
    case ELEM_SHIFT_REGISTER:
    case ELEM_LOOK_UP_TABLE:
    case ELEM_PIECEWISE_LINEAR:
    case ELEM_PERSIST:
    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP:
    case ELEM_RANGE:
    case ELEM_FORMATTED_STRING:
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
        // 喂养模式：各分支在左、ST_CALL 方块在右，总宽 = 分支最大宽 + 方块宽
        ElemLeaf *feedBox = nullptr;
        ElemSubcktParallel *pf = static_cast<ElemSubcktParallel *>(elem);
        if(IsParallelFeedMode(pf, &feedBox)) {
            int maxBranchW = 0;
            for(int i = 0; i < pf->count-1; i++) {
                int w = CountWidthOfElement(pf->contents[i].which,
                                            pf->contents[i].d.any, soFar);
                if(w > maxBranchW) {
                    maxBranchW = w;
                }
            }
            if(maxBranchW < 1) maxBranchW = 1;
            return maxBranchW + InsnBoxCols(ELEM_ST_CALL, feedBox);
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
        if(IsParallelFeedMode(sf, &feedBox)) {
            int boxRows = InsnBoxRows(ELEM_ST_CALL, feedBox);
            if(boxRows < 1) boxRows = 1;
            QStringList wf = StCallWfFormals(feedBox);
            QList<QPair<QString, QString>> ins, outs;
            QString type, instance;
            InsnBoxSpec(ELEM_ST_CALL, feedBox, &type, &instance, ins, outs);
            int maxRow = 0;
            for(int k = 0; k < sf->count-1; k++) {
                int r = StCallWfPinRow(ins, wf, k);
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
void DrawWidget::NormText(PainterPtr Hcr)
{
    UiPort::SetTextColorQ(Hcr, /*_control->IsSimulate() ? HighlightColours.simOff :*/
                                               HighlightColours.def);
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
}

void DrawWidget::EmphText(PainterPtr Hcr)
{
    UiPort::SetTextColorQ(Hcr, _control->IsSimulate() ? HighlightColours.simOn :
                                               HighlightColours.selected);
    UiPort::SelectObjectQ(Hcr, FixedWidthFontBold);
}

void DrawWidget::NameText(PainterPtr Hcr,bool powered)
{
    if(!ThisHighlighted) {
        if(_control->IsSimulate()){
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
        if(_control->IsSimulate()){
            if(!powered)
                UiPort::SetTextColorQ(Hcr, HighlightColours.def);
        }else{
            UiPort::SetTextColorQ(Hcr, HighlightColours.def);
        }
    }
}

void DrawWidget::PoweredText(PainterPtr Hcr, BOOL powered)
{
    if(_control->IsSimulate()) {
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
void DrawWidget::DrawComments(PainterPtr Hcr, int cx, int cy, char *str, BOOL powered)
{
    PoweredText(Hcr, powered);
    auto s=_control->GetSimulate();
    if(s!=nullptr){
        auto disp=s->GetName(str);
        std::string comm;
        comm+='\x03';
        comm+=disp;
        int extra = POS_WIDTH - GetUtf8LetterNumber(disp);
        DrawChars(Hcr, cx + (extra/2), cy + (POS_HEIGHT) - 1, comm.c_str(), powered);
    }
}
//-----------------------------------------------------------------------------
// Draw a string, centred in the space of a single position, with spaces on
// the left and right. Draws on the upper line of the position.
//-----------------------------------------------------------------------------
void DrawWidget::CenterWithSpaces(PainterPtr Hcr, int cx, int cy, char *str, BOOL powered,
                                  BOOL isName)
{
    int extra = POS_WIDTH - FormattedStrlen(str);
    PoweredText(Hcr, powered);
    if(isName)
        NameText(Hcr,powered);
    DrawChars(Hcr, cx + (extra/2), cy + (POS_HEIGHT/2) - 1, str, powered);
    if(isName){
        DrawComments(Hcr,cx,cy,str,powered);
    }
    if(isName)
        BodyText(Hcr,powered);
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

        if(gx >= DISPLAY_MATRIX_X_SIZE) oops();
        DM_BOUNDS(gx, gy);
        DisplayMatrix[gx][gy] = c->GetDisplayMatrixFiller();
        DisplayMatrixWhich[gx][gy] = ELEM_PADDING;

        //        int i;
        //        for(i = 0; i < POS_WIDTH; i++) {
        //            DrawChars(Hcr, *cx + i, *cy + (POS_HEIGHT/2), "-");
        //        }
        DrawLine(Hcr,*cx-1,*cy + (POS_HEIGHT/2),*cx+POS_WIDTH,*cy + (POS_HEIGHT/2));
        *cx += POS_WIDTH;
        cx0 += POS_WIDTH;
    }

    if(leaf == c->GetSelected() && !sim) {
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
    case ELEM_READ_ADC: {
        ElemReadAdc *r = &leaf->d.readAdc;
        CenterWithSpaces(Hcr, *cx, *cy, r->name, poweredAfter, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, "{READ ADC}", poweredBefore,
                        poweredAfter);
        break;
    }
    case ELEM_SET_PWM: {
        ElemSetPwm *s = &leaf->d.setPwm;
        CenterWithSpaces(Hcr, *cx, *cy, s->name, poweredAfter, TRUEQ);
        char l[50];
        if(s->targetFreq >= 100000) {
            sprintf(l, "{PWM %d kHz}", (s->targetFreq+500)/1000);
        } else if(s->targetFreq >= 10000) {
            sprintf(l, "{PWM %.1f kHz}", s->targetFreq/1000.0);
        } else if(s->targetFreq >= 1000) {
            sprintf(l, "{PWM %.2f kHz}", s->targetFreq/1000.0);
        } else {
            sprintf(l, "{PWM %d Hz}", s->targetFreq);
        }
        CenterWithWires(Hcr, *cx, *cy, l, poweredBefore,
                        poweredAfter);
        break;
    }
    case ELEM_PERSIST:
        CenterWithSpaces(Hcr, *cx, *cy, leaf->d.persist.var,
                         poweredAfter, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, "{PERSIST}", poweredBefore,
                        poweredAfter);
        break;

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
    case ELEM_MASTER_RELAY:
        CenterWithWires(Hcr, *cx, *cy, "{MASTER RLY}", poweredBefore,
                        poweredAfter);
        break;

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
    case ELEM_PIECEWISE_LINEAR:
    case ELEM_LOOK_UP_TABLE: {
        char top[MAX_NAME_LEN+20], bot[MAX_NAME_LEN+20];
        char *dest, *index, *str;
        if(which == ELEM_PIECEWISE_LINEAR) {
            dest = leaf->d.piecewiseLinear.dest;
            index = leaf->d.piecewiseLinear.index;
            str = Lang::Tr("PWL");
        } else {
            dest = leaf->d.lookUpTable.dest;
            index = leaf->d.lookUpTable.index;
            str = Lang::Tr("LUT");
        }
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
        } else {
            buf[1] = ' ';
        }
        buf[2] = ')';
        buf[3] = '\0';

        CenterWithSpaces(Hcr, *cx, *cy, c->name, pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, buf, pw, pw);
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
        return;
    }

    for(const auto &a : acts)
        ins.append({a.first, a.second});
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
        QString pt;
        if(IntUtil::IsNumber(t->delay)) {
            SWORD d = IntUtil::CheckMakeNumber(t->delay);
            if(d >= 1000) pt = QString::asprintf("%.3f s", d/1000.0);
            else if(d >= 100) pt = QString::asprintf("%.1f ms", d*1.0);
            else pt = QString::asprintf("%.2f ms", d*1.00);
        } else {
            pt = QString::fromUtf8(t->delay);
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
        // RS 复位优先触发器（函数样式：EN/ENO 能量行 + SET/RESET 参数行 +
        // Q 值输出行带预留方块）
        *type = "RS";
        ins.append({ "EN", QString() });
        ins.append({ "SET", QString::fromUtf8(leaf->d.rs.set) });
        ins.append({ "RESET", QString::fromUtf8(leaf->d.rs.reset) });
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
        ins.append({ "EN", QString() });
        ins.append({ "VAR", QString::fromUtf8(leaf->d.reset.name) });
        outs.append({ "ENO", QString() });
        return true;

    case ELEM_READ_ADC:
        *type = "READ_ADC";
        ins.append({ "EN", QString() });
        outs.append({ "ENO", QString() });
        outs.append({ "OUT", QString::fromUtf8(leaf->d.readAdc.name) });
        return true;

    case ELEM_SET_PWM: {
        ElemSetPwm *s = &leaf->d.setPwm;
        QString f;
        if(s->targetFreq >= 100000) f = QString::asprintf("%d kHz", (s->targetFreq+500)/1000);
        else if(s->targetFreq >= 10000) f = QString::asprintf("%.1f kHz", s->targetFreq/1000.0);
        else if(s->targetFreq >= 1000) f = QString::asprintf("%.2f kHz", s->targetFreq/1000.0);
        else f = QString::asprintf("%d Hz", s->targetFreq);
        *type = "SET_PWM";
        ins.append({ "EN", QString() });
        ins.append({ "FREQ", f });
        outs.append({ "ENO", QString() });
        return true;
    }

    case ELEM_PERSIST:
        *type = "PERSIST";
        ins.append({ "EN", QString() });
        ins.append({ "VAR", QString::fromUtf8(leaf->d.persist.var) });
        outs.append({ "ENO", QString() });
        return true;

    case ELEM_MASTER_RELAY:
        *type = "MASTER";
        ins.append({ "EN", QString() });
        outs.append({ "ENO", QString() });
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
    case ELEM_PIECEWISE_LINEAR:
        *type = (which == ELEM_LOOK_UP_TABLE) ? "LUT" : "PWL";
        ins.append({ "EN", QString() });
        ins.append({ "IDX", QString::fromUtf8((which == ELEM_LOOK_UP_TABLE)
            ? leaf->d.lookUpTable.index : leaf->d.piecewiseLinear.index) });
        outs.append({ "ENO", QString() });
        outs.append({ "OUT", QString::fromUtf8((which == ELEM_LOOK_UP_TABLE)
            ? leaf->d.lookUpTable.dest : leaf->d.piecewiseLinear.dest) });
        return true;

    case ELEM_UART_SEND:
        *type = "UART_SEND";
        ins.append({ "EN", QString() });
        ins.append({ "IN", QString::fromUtf8(leaf->d.uart.name) });
        outs.append({ "ENO", QString() });
        return true;

    case ELEM_UART_RECV:
        *type = "UART_RECV";
        ins.append({ "EN", QString() });
        outs.append({ "ENO", QString() });
        outs.append({ "OUT", QString::fromUtf8(leaf->d.uart.name) });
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

    case ELEM_FORMATTED_STRING: {
        ElemFormattedString *fs = &leaf->d.fmtdStr;
        *type = "FORMAT";
        ins.append({ "EN", QString() });
        ins.append({ "TXT", QString("\"%1\"").arg(QString::fromUtf8(fs->string)) });
        ins.append({ "VAR", QString::fromUtf8(fs->var) });
        outs.append({ "ENO", QString() });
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
    return (outs.size() > 1) ? 3 : 2;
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
void DrawWidget::DrawInsnBox(PainterPtr Hcr, int cx, int cy, int which, ElemLeaf *leaf,
    BOOL poweredBefore, BOOL poweredAfter)
{
    (void)poweredAfter;
    QString type, instance;
    QList<QPair<QString, QString>> ins, outs;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) {
        oops();
        return;
    }

    int pinRows = static_cast<int>((std::max)(ins.size(), outs.size()));
    if(pinRows < 1) pinRows = 1;
    int instRows = instance.isEmpty() ? 0 : 1;   // 仅决定是否画实例名
    int rows = pinRows;                          // 实例名不占布局行
    int boxCols = (outs.size() > 1) ? 3 : 2;  // 3 列时末列为输出值/变量方块位

    BOOL sim = _control->IsSimulate();
    BOOL selected = (leaf == _control->GetCircuit()->GetSelected()) && !sim;

    // 运行值芯片（仿真或在线监控推送快照时显示）：取值统一走
    // DescribeForIoList（T→ms/s、R/X/Y→True/False、位名→位测试、其余→十进制），
    // 与 IO 表/引脚配置的格式一致；芯片本体延后到 paintEvent 末尾绘制
    Simulate* simo = _control->GetSimulate();
    const bool vals = (simo != nullptr) && (sim || simo->HasMonitorValues());
    auto valueTextFor = [simo](const QString& name) -> QString {
        if(name.isEmpty()) return QString();
        QByteArray nb = name.toLocal8Bit();
        return simo->DescribeForIoList(nb.data(), nb.contains('.'));
    };
    auto pushChip = [this](const QRectF& r, const QString& t) {
        m_valueChips.push_back(std::make_pair(r, t));
    };
    // 无 EN/ENO 版本（比较/数学/传送）：首行仅类型名 + 能量贯穿线，
    // 没有 ENO 引脚，不画能量值芯片
    const bool bareRow0 = !ins.isEmpty() && ins[0].first.isEmpty() &&
                          !outs.isEmpty() && outs[0].first.isEmpty();

    qreal leftC = cx + 1.0;                     // 框左缘（列内留 1 字符走线）
    qreal rightC = cx + 2*POS_WIDTH - 1.0;      // 框右缘

    // ---- 输入操作数方块的进线通道 ----
    // 方块画在框左缘外，需要一条"左侧障碍 → 框缘"的通道。元件贴左母线时
    // 框左缘几乎压在母线上（通道算出来是负数），方块只能被挤进框内；这里
    // 把框左缘按需要右移让出通道（框右缘与占用的列数都不动，只压框体宽度）。
    const qreal chanMaxW = 64;
    qreal argWall = X_PADDING - FONT_WIDTH + 9;          // 母线右缘留 5px 间隙
    if(m_lastInsnBoxRight > 0 && m_lastInsnBoxRight + 4 > argWall)
        argWall = m_lastInsnBoxRight + 4;                // 前一方块的引出方块
    {
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        const QFontMetrics fmw(Hcr->font());
        qreal widest = 0;
        for(int k = 1; k < ins.size(); k++) {
            if(ins[k].second.isEmpty() || ins[k].second.startsWith("$wf_"))
                continue;
            widest = qMax(widest, qMin<qreal>(fmw.horizontalAdvance(ins[k].second) + 10,
                                              chanMaxW));
        }
        if(widest > 0) {
            qreal leftPx = leftC*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
            qreal needPx = argWall + 6 + widest;
            if(needPx > leftPx)
                leftC += ceil((needPx - leftPx) / FONT_WIDTH);
        }
    }

    qreal topC = cy + 0.2;   // 框顶略高于首行文字（伸入上方梯级间隙，CODESYS 式）
    qreal botC = cy + rows*POS_HEIGHT - 0.2;
    // 框缘用与 DrawLineF 相同的字符→像素映射（+FONT_WIDTH/2、-FONT_HEIGHT/4），
    // 保证引脚走线端点与框缘精确相接，不穿过边框
    QRectF box(leftC*FONT_WIDTH + X_PADDING + FONT_WIDTH/2,
               topC*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4,
               (rightC - leftC)*FONT_WIDTH, (botC - topC)*FONT_HEIGHT);

    QColor fill(HighlightColours.boxFill);      // 方块体填充（随主题）
    QColor border(HighlightColours.boxBorder);
    ColorReferanceQ wireCol = HighlightColours.def;
    if(sim) {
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
    // 类型名加粗居中，与首行输入/输出引脚同行
    textOut(cy, type, HighlightColours.def, true, Qt::AlignCenter, box.width() - 16);

    for(int i = 0; i < pinRows; i++) {
        // 首引脚行与梯级贯穿线同行（cy+1），能量线直连进框，无需跳线
        int textRow = cy + i*POS_HEIGHT;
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
            const qreal sqMinW = 26, sqMaxW = 120, sqH = 30;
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
            // 行 0 带能量出线：映射型实参（ST_CALL）保留框内；行 >0 的输出
            // 实参（存入变量）移到框外预留小方块之后显示
            if(i == 0 && !outs[i].second.isEmpty())
                outText = outs[i].second + " := " + outs[i].first;
        }
        qreal halfW = box.width()/2 - 8;
        textOut(textRow, inText, HighlightColours.def, false, Qt::AlignLeft,
                halfW - inNameXOff, 0, inNameXOff);
        textOut(textRow, outText, HighlightColours.def, false, Qt::AlignRight, halfW);

        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        if(i < ins.size()) {
            if(first) {
                // 能量入线：与相邻元件的贯穿线同行，直连进框
                DrawLineF(Hcr, cx - 1.0, wireRow, leftC, wireRow);
            } else {
                DrawLineF(Hcr, leftC - 0.6, wireRow, leftC, wireRow);
            }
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
        }
        if(i < outs.size()) {
            if(first) {
                BOOL hasSuccessor = FALSEQ;
                auto plc = _control->GetProg();
                for(int ri = 0; ri < plc->numRungs && !hasSuccessor; ri++)
                    hasSuccessor = (StCallFindSuccessor(ELEM_SERIES_SUBCKT,
                        plc->rungs[ri], leaf) == 1);
                // 能量出线：直连到元件格右缘；无后继（梯级末尾）时止于短引出线
                qreal endC = hasSuccessor ? (cx + boxCols*POS_WIDTH)
                                          : (cx + boxCols*POS_WIDTH - 0.3);
                DrawLineF(Hcr, rightC, wireRow, endC, wireRow);
                // 能量出线值芯片：本地仿真显示 ENO 通断；在线监控显示映射变量
                // 值（ST_CALL 的 "实例.Q := Y1_0" 行），无映射数据则不显示；
                // 无 EN/ENO 版本的首行没有 ENO，跳过
                if(vals && !bareRow0) {
                    QString vtext;
                    if(sim) vtext = poweredAfter ? "TRUE" : "FALSE";
                    else vtext = valueTextFor(outs[i].second);
                    if(!vtext.isEmpty()) {
                        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                        QFontMetrics fm(Hcr->font());
                        qreal midY = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
                        pushChip(QRectF(endC*FONT_WIDTH + X_PADDING + FONT_WIDTH/2 + 4,
                                        midY - 10, fm.horizontalAdvance(vtext) + 10, 20),
                                 vtext);
                    }
                }
            } else {
                // 值输出引脚：短横线连到预留小方块（显示值/放变量处，CODESYS
                // 式），已设变量名时显示在方块右侧；运行时方块变为实时值芯片
                // （定时器/计数器按元素名取 ET/CV，其余按映射变量名取值）
                UiPort::SetTextColorQ(Hcr, wireCol);
                UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                DrawLineF(Hcr, rightC, wireRow, rightC + 0.55, wireRow);
                qreal sqL = (rightC + 0.55)*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
                qreal sqTop = wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 - 15;
                QString vtext;
                if(vals) {
                    if(which == ELEM_TON || which == ELEM_TOF || which == ELEM_RTO)
                        vtext = valueTextFor(QString::fromUtf8(leaf->d.timer.name));
                    else if(which == ELEM_CTU || which == ELEM_CTD ||
                            which == ELEM_CTC)
                        vtext = valueTextFor(QString::fromUtf8(leaf->d.counter.name));
                    else
                        vtext = valueTextFor(outs[i].second);
                }
                UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                QFontMetrics fm(Hcr->font());
                qreal sqW = 26;
                if(!vtext.isEmpty()) sqW = qMax(26.0, fm.horizontalAdvance(vtext) + 10.0);
                if(!vtext.isEmpty()) {
                    pushChip(QRectF(sqL, sqTop, sqW, 30), vtext);
                } else {
                    QPen sqPen(border);
                    sqPen.setWidthF(selected ? 1.6 : 1.0);
                    Hcr->setPen(sqPen);
                    Hcr->setBrush(Qt::NoBrush);
                    Hcr->drawRect(QRectF(sqL, sqTop, 26, 30));
                }
                if(!outs[i].second.isEmpty()) {
                    UiPort::SetTextColorQ(Hcr, HighlightColours.def);
                    Hcr->drawText(
                        QPointF(sqL + sqW + 4,
                                wireRow*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4 + 5),
                        outs[i].second);
                }
            }
        }
    }
    m_lastInsnBoxRight = box.right();
    NormText(Hcr);
}

//-----------------------------------------------------------------------------
// Draw a leaf element. Special things about a leaf: no need to recurse
// further, and we must put it into the display matrix.
//-----------------------------------------------------------------------------
BOOL DrawWidget::DrawLeaf(PainterPtr Hcr, int which, ElemLeaf *leaf, int *cx, int *cy,
                          BOOL poweredBefore)
{
    // 非方块元素不再有"前邻方块右缘"可供避让（方块在 DrawInsnBox 末尾记录）
    if(InsnBoxRows(which, leaf) == 0) m_lastInsnBoxRight = -1.0;

    int cx0 = *cx, cy0 = *cy;
    BOOL poweredAfter = leaf->poweredAfter;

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
        NormText(Hcr);
        CenterWithWiresWidth(Hcr, *cx, *cy, "--", FALSEQ, FALSEQ, 2);
        *cx += POS_WIDTH;
        break;
    }
    case ELEM_CONTACTS: {
        ElemContacts *c = &leaf->d.contacts;
        BOOL pw = leaf->poweredAfter;
        if(c->negated) pw = !pw;
        poweredAfter = pw;
        BOOL sim = _control->IsSimulate();
        ColorReferanceQ wireCol = sim ? (pw ? HighlightColours.simOn : HighlightColours.simOff)
                                      : HighlightColours.def;

        // 名称（及仿真变量注释）显示在触点上方
        CenterWithSpaces(Hcr, *cx, *cy, c->name, pw, TRUEQ);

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
        const SymbolColours sc{HighlightColours.def, HighlightColours.boxFill,
                               HighlightColours.simOn, HighlightColours.slotFill};
        QRectF box = DrawContactBars(Hcr, x1, x2, barMidPx, sc, sim, pw);
        // 标记：仿真得电的蓝底上反白（反白色取画布底色，两套主题都成立）；
        // 有状态方块时收在方块内，无方块时跨两杆
        QColor markClr = (sim && pw) ? QColor(HighlightColours.simBg) : wireClr;
        qreal barCxPx = (x1 + x2)/2.0*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
        if(c->negated) {
            Hcr->setRenderHint(QPainter::Antialiasing, true);
            Hcr->setPen(QPen(markClr));
            if(sim)
                Hcr->drawLine(QLineF(box.left(), box.bottom(), box.right(), box.top()));
            else
                DrawLineF(Hcr, x1, mid + 0.75, x2, mid - 0.75);
            Hcr->setRenderHint(QPainter::Antialiasing, false);
        } else if(c->rising || c->falling) {
            DrawBoxMark(Hcr, FixedWidthFont, barCxPx, mid,
                        c->rising ? "P" : "N", markClr);
        }

        *cx += POS_WIDTH;
        break;
    }
    case ELEM_OPEN: {
        // 断开：左右两个线头中间留缺口（LDmicro 原为 "+      +" 文字，
        // 与 CODESYS 风格的矢量符号不搭，改为直接画线）
        BOOL sim = _control->IsSimulate();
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
        BOOL sim = _control->IsSimulate();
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
        BOOL sim = _control->IsSimulate();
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
        const SymbolColours sc{HighlightColours.def, HighlightColours.boxFill,
                               HighlightColours.simOn, HighlightColours.slotFill};
        DrawContactBars(Hcr, x1, x2, barMidPx, sc, sim, pw);
        DrawBoxMark(Hcr, FixedWidthFont,
                    (x1 + x2)/2.0*FONT_WIDTH + X_PADDING + FONT_WIDTH/2, mid,
                    (which == ELEM_ONE_SHOT_RISING) ? "P" : "N",
                    (sim && pw) ? QColor(HighlightColours.simBg) : wireClr);

        *cx += POS_WIDTH;
        break;
    }
    case ELEM_COIL: {
        // 矢量线圈：名称（及变量注释）在上，左右圆弧构成线圈符号；
        // 取反线圈加斜线，S/R 线圈在弧内标注
        ElemCoil *c = &leaf->d.coil;
        BOOL pw = leaf->poweredAfter;
        BOOL sim = _control->IsSimulate();
        ColorReferanceQ wireCol = sim ? (pw ? HighlightColours.simOn : HighlightColours.simOff)
                                      : HighlightColours.def;
        CenterWithSpaces(Hcr, *cx, *cy, c->name, pw, TRUEQ);

        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        QColor wireClr = Hcr->pen().color();
        qreal mid = *cy + (POS_HEIGHT/2);
        qreal cyPx = mid*FONT_HEIGHT + Y_PADDING - FONT_HEIGHT/4;
        qreal cxm = *cx + POS_WIDTH/2.0;
        qreal centerPx = cxm*FONT_WIDTH + X_PADDING + FONT_WIDTH/2;
        // 线圈弧的像素外接框，与下面两处 ArcBand 的取点一致（左右各 12、上下各 13）
        const QRectF coilGlyph(centerPx - 12, cyPx - 13, 24, 26);
        if(ThisHighlighted)
            DrawSelectedBand(Hcr, coilGlyph.adjusted(-2.0, -2.0, 2.0, 2.0));
        DrawLineF(Hcr, *cx - 1.0, mid, cxm - 1.5, mid);
        DrawLineF(Hcr, cxm + 1.5, mid, *cx + POS_WIDTH - 1.0, mid);
        // 线圈符号 "( )"：与触点竖杆同宽的填充弧带（浅色填充 + 深色描边，
        // 描边不随得电变色），弧带是斜线轮廓必须开抗锯齿；仿真态两弧之间
        // 画独立状态方块（得电蓝 / 失电白），非仿真态不画。
        const qreal bandW = 3.0, coilBoxW = 13.0, coilBoxH = 22.0;
        QRectF coilBox(centerPx - coilBoxW/2.0, cyPx - coilBoxH/2.0,
                       coilBoxW, coilBoxH);
        Hcr->setPen(QPen(HighlightColours.def));
        Hcr->setRenderHint(QPainter::Antialiasing, false);
        if(sim) {
            Hcr->setBrush(pw ? QColor(HighlightColours.simOn)
                             : QColor(HighlightColours.slotFill));
            Hcr->drawRect(coilBox);
        }
        QPainterPath arcs;
        arcs.addPath(ArcBand(QRectF(centerPx - 12, cyPx - 13, 14, 26), 90, 180, bandW));
        arcs.addPath(ArcBand(QRectF(centerPx - 2, cyPx - 13, 14, 26), 270, 180, bandW));
        Hcr->setRenderHint(QPainter::Antialiasing, true);
        Hcr->setBrush(QColor(HighlightColours.boxFill));
        Hcr->drawPath(arcs);
        Hcr->setBrush(Qt::NoBrush);
        // 标记：仿真得电的蓝底上反白（反白色取画布底色，两套主题都成立）
        QColor markClr = (sim && pw) ? QColor(HighlightColours.simBg) : wireClr;
        if(c->negated) {
            Hcr->setPen(QPen(markClr));
            if(sim)
                Hcr->drawLine(QLineF(coilBox.left(), coilBox.bottom(),
                                     coilBox.right(), coilBox.top()));
            else
                DrawLineF(Hcr, cxm - 0.6, mid + 0.8, cxm + 0.6, mid - 0.8);
        } else if(c->setOnly || c->resetOnly) {
            DrawBoxMark(Hcr, FixedWidthFont, centerPx, mid,
                        c->setOnly ? "S" : "R", markClr);
        }
        // 标记画完恢复走线笔，右母线引出段仍按能量着色
        Hcr->setPen(QPen(wireClr));
        Hcr->setRenderHint(QPainter::Antialiasing, false);
        // 线圈是梯级输出终点：右缘连到右母线（沿用原拉伸布局的母线连接）
        if(*cx + POS_WIDTH < ColsAvailable*POS_WIDTH) {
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
    case ELEM_READ_ADC:
    case ELEM_SET_PWM:
    case ELEM_PERSIST:
    case ELEM_MASTER_RELAY:
    case ELEM_SHIFT_REGISTER:
    case ELEM_LOOK_UP_TABLE:
    case ELEM_PIECEWISE_LINEAR:
    case ELEM_UART_RECV:
    case ELEM_UART_SEND:
    case ELEM_RANGE:
    case ELEM_FORMATTED_STRING:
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

    // And now we can enter the element into the display matrix so that the
    // UI routines know what element is at position (gx, gy) when the user
    // clicks there, and so that we know where to put the cursor if this
    // element is selected.

    // Don't use original cx0, as an end of line element might be further
    // along than that.
    cx0 = *cx - POS_WIDTH;

    int gx = cx0/POS_WIDTH;
    int gy = cy0/POS_HEIGHT;
    if(CheckBoundsUndoIfFails(gx, gy)) return FALSEQ;
    DM_BOUNDS(gx, gy);
    auto& DisplayMatrix=_control->GetCircuit()->GetDisplayMatrix();
    auto& DisplayMatrixWhich=_control->GetCircuit()->GetDisplayMatrixWhich();
    DisplayMatrix[gx][gy] = leaf;
    DisplayMatrixWhich[gx][gy] = which;

    int xadj = 0;
    int boxRows = InsnBoxRows(which, leaf);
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
        int i;
        for(int i = 0; i < ColsAvailable; i++) {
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

    if(elem == _control->GetCircuit()->GetSelected() && !_control->IsSimulate()) {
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
        if(IsParallelFeedMode(p, &feedBox)) {
            int maxBranchW = 0;
            for(i = 0; i < p->count-1; i++) {
                int w = CountWidthOfElement(p->contents[i].which,
                                            p->contents[i].d.any, cx0/POS_WIDTH);
                if(w > maxBranchW) maxBranchW = w;
            }
            if(maxBranchW < 1) maxBranchW = 1;
            int boxCols = InsnBoxCols(ELEM_ST_CALL, feedBox);
            int boxCx = cx0 + maxBranchW*POS_WIDTH;

            QStringList wf = StCallWfFormals(feedBox);
            QList<QPair<QString, QString>> ins, outs;
            QString type, instance;
            InsnBoxSpec(ELEM_ST_CALL, feedBox, &type, &instance, ins, outs);

            // 能量行：左母线直连到方块入线（框内自画 cx-1 → 左缘的入线段）
            PoweredText(Hcr, poweredBefore);
            DrawLineF(Hcr, cx0 - 1.0, cy0 + (POS_HEIGHT/2),
                      boxCx - 1.0, cy0 + (POS_HEIGHT/2));

            // 左侧汇流竖线：从梯级行连到最深分支（引脚行对齐，无分支的行
            // 由竖线直接穿过）
            int maxRow = 0;
            for(int k = 0; k < p->count-1; k++) {
                int r = StCallWfPinRow(ins, wf, k);
                if(r > maxRow) maxRow = r;
            }
            for(int j = maxRow; j >= 1; j--) {
                PoweredText(Hcr, poweredBefore);
                VerticalWire(Hcr, cx0 - 1, cy0 + j*POS_HEIGHT);
            }

            // 各分支：画在自己的引脚行上（行号取自 $wf_ 形参 → 引脚表），
            // 末端直拉到方块左缘的引脚行
            for(i = 0; i < p->count-1; i++) {
                int row = StCallWfPinRow(ins, wf, i);
                *cx = cx0;
                *cy = cy0 + row*POS_HEIGHT;
                BOOL poweredThis = DrawElement(Hcr, p->contents[i].which,
                                               p->contents[i].d.any, cx, cy,
                                               poweredBefore);
                if(row >= 1) {
                    PoweredText(Hcr, poweredThis);
                    // 起笔在 *cx-1：分支内元件的出线止于 *cx-1（字符栅格右移
                    // 1 字符收线），从 *cx 起画会留下 1 字符豁口
                    DrawLineF(Hcr, *cx - 1.0, cy0 + row*POS_HEIGHT + (POS_HEIGHT/2),
                              boxCx + 0.4, cy0 + row*POS_HEIGHT + (POS_HEIGHT/2));
                }
            }

            // 方块本体：行 0 与梯级同行，画在分支右侧
            *cx = boxCx;
            *cy = cy0;
            poweredAfter = DrawElement(Hcr, ELEM_ST_CALL, feedBox, cx, cy,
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

                DM_BOUNDS(gx, gy);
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
            if(needWire) VerticalWire(Hcr, cx0 - 1, *cy + j*POS_HEIGHT);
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
    if(SelectedPxRect.isNull()) {
        LastScrolledRect = QRect();
        return;
    }
    if(SelectedPxRect == LastScrolledRect)
        return;
    LastScrolledRect = SelectedPxRect;

    _control->GetScrollArea()->ensureVisible(SelectedPxRect.center().x(),
                                             SelectedPxRect.center().y(),
                                             SelectedPxRect.width(),
                                             SelectedPxRect.height());
}
void DrawWidget::DrawLine(PainterPtr Hcr, int sx, int sy, int dx, int dy)
{
    int x0 = sx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    int y0 = sy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    int x1 = dx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    int y1 = dy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    Hcr->drawLine(x0,y0,x1,y1);
    if(y0 == y1) NoteWireSpan(y0, x0, x1);
}
void DrawWidget::DrawLineF(PainterPtr Hcr, qreal sx, qreal sy, qreal dx,qreal dy)
{
    qreal x0 = sx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    qreal y0 = sy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    qreal x1 = dx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    qreal y1 = dy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    QLineF line(x0,y0,x1,y1);
    Hcr->drawLine(line);
    if(y0 == y1) NoteWireSpan(y0, x0, x1);
}
//-----------------------------------------------------------------------------
// Output a string to the screen at a particular location, in character-
// sized units.
//-----------------------------------------------------------------------------
void DrawWidget::DrawChars(PainterPtr Hcr, int cx, int cy, const char *str, bool powered)
{
    if(cy < -2) return;

    ColorReferanceQ prev;
    BOOL firstTime = TRUEQ;
    BOOL inNumber = FALSEQ;
    BOOL inComment = FALSEQ;
    int inBrace = 0;
    for(; *str; str++, cx++) {
        int x = cx * FONT_WIDTH + X_PADDING;
        int y = cy * FONT_HEIGHT + Y_PADDING;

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
    int rw = width();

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
    return (_control->GetIOListTop() - Y_PADDING - adj) / (POS_HEIGHT*FONT_HEIGHT);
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
void DrawWidget::paintEvent(QPaintEvent *event)
{
    QPainter painter(this);
    painter.setClipping(true);
    painter.setRenderHint(QPainter::TextAntialiasing);
    PainterPtr Hcr = &painter;

    int bw = this->width();// = r.right;
    int bh = this->height();

    /// now figure out how we should draw the ladder logic
    ColsAvailable = ProgCountWidestRow();
    if(ColsAvailable < ScreenColsAvailable()) {
        ColsAvailable = ScreenColsAvailable();
    }
    auto& DisplayMatrix=_control->GetCircuit()->GetDisplayMatrix();
    memset(DisplayMatrix, 0, sizeof(DisplayMatrix));
    SelectionActive = FALSEQ;
    SelectedPxRect = QRect();
    int i;
    int cy = 0;
    int cx = 0;
    auto plc=_control->GetProg();
    if(_control->IsSimulate())
        painter.fillRect(rect(),HighlightColours.simBg);
    else
        painter.fillRect(rect(),HighlightColours.bg);

    m_valueChips.clear();  // 运行值芯片收集表每帧重建
    m_wireSpans.clear();   // 走线段登记表每帧重建（走线命中测试用）
    m_toolTips.clear();    // 截断文本的悬浮提示登记表每帧重建
    m_rungHeaders.clear(); // 网络表头登记表每帧重建（命中测试 + 原地编辑定位）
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

        RungHeader rh;
        rh.rung = i;
        rh.bodyTopRow = -1;
        rh.nameRect = QRect(0, Y_PADDING + (hdrTop + 1)*FONT_HEIGHT - 2,
                            width(), FONT_HEIGHT + 3);
        rh.commentRect = showComment
            ? QRect(0, Y_PADDING + (hdrTop + 1 + POS_HEIGHT)*FONT_HEIGHT - 2,
                    width(), FONT_HEIGHT + 3)
            : QRect();
        m_rungHeaders.push_back(rh);

        cy += hdrCells*POS_HEIGHT;
        if(collapsed) continue;   // 折叠：只留表头，网络体不画，高度塌成一行

        int thisHeight = POS_HEIGHT*CountHeightOfElement(ELEM_SERIES_SUBCKT, rg);
        m_lastInsnBoxRight = -1.0;  // 每个梯级重新起始避让基准

        m_rungHeaders.back().bodyTopRow = cy;
        cx = 0;
        DrawElement(Hcr, ELEM_SERIES_SUBCKT, plc->rungs[i], &cx, &cy,
                    plc->rungPowered[i]);
        cy += thisHeight;
    }
    cy += POS_HEIGHT;   // 末尾再留一格，[END] 标记画在这里
    QSize DWSize = this->size();
    int newHeight = ((cy + (POS_HEIGHT/2)) * FONT_HEIGHT + Y_PADDING + 50);
    if(DWSize.height() + POS_HEIGHT < newHeight)
    {
        DWSize.setHeight(newHeight);
    }
    int newWidth = ((cx + (POS_WIDTH/2)) * FONT_WIDTH + X_PADDING);
    if(DWSize.width() + POS_WIDTH < newWidth)
    {
        DWSize.setWidth(newWidth);
    }
    resize(DWSize);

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
    // 走线选中段高亮（画在母线之上、橡皮筋预览之下）
    DrawSelectedWire(Hcr);
    // 拉线连接橡皮筋预览（画在母线之上）
    DrawWirePreview(Hcr);
    // 运行值芯片（画在一切导线/母线之上，最后绘制保证不被后继元件盖住）
    DrawValueChips(Hcr);
    ScrollSelectedIntoView();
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
        ElemSubcktSeries *rg = plc->rungs[rh.rung];

        // ---- 标题行 ----
        if(!rh.nameRect.isEmpty()) {
            QString title = QString::fromLatin1("%1 %2 :")
                .arg(QObject::tr("Program section")).arg(rh.rung + 1);
            if(rg->collapsed) title.prepend(QStringLiteral("[+] "));

            QRect r = rh.nameRect.adjusted(LEFT, 0, -4, 0);
            Hcr->setPen(QColor(HighlightColours.rungNum));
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
    QRect box = forComment ? hit->commentRect : hit->nameRect;
    if(box.isNull()) { AbortRungTextEdit(); return; }

    if(!m_rungEdit) {
        m_rungEdit = new QLineEdit(this);
        m_rungEdit->installEventFilter(this);
    }
    m_rungEdit->setFont(m_rungHdrFont);
    // 名称跟在 "程序段 N : " 之后起编，注释则整格可编
    int xOff = RUNG_HDR_X;
    if(!forComment) {
        QString title = QString::fromLatin1("%1 %2 :")
            .arg(QObject::tr("Program section")).arg(rung + 1);
        xOff += QFontMetrics(m_rungHdrFont).horizontalAdvance(title) + FONT_WIDTH/2;
    }
    m_rungEdit->setGeometry(xOff, box.top() - 1, qMax(60, box.width() - xOff - 4),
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
void DrawWidget::contextMenuEvent(QContextMenuEvent *event)
{
    QPoint p = event->pos();
    int rung = RungHeaderAt(p, nullptr);
    if(rung < 0) rung = RungAtPoint(p);
    if(rung < 0) return;

    auto circuit = _control->GetCircuit();
    auto plc = _control->GetProg();
    const BOOL editable = !_control->IsSimulate() && !_control->IsMonitor();
    const BOOL collapsed = plc->rungs[rung] && plc->rungs[rung]->collapsed;
    const BOOL hasComment = plc->rungs[rung] && plc->rungs[rung]->comment[0] != '\0';

    QMenu menu(this);
    QAction *copyA   = menu.addAction(QObject::tr("Copy Network"));
    QAction *pasteA  = menu.addAction(QObject::tr("Paste Network"));
    QAction *cutA    = menu.addAction(QObject::tr("Cut Network"));
    QAction *delA    = menu.addAction(QObject::tr("Delete Network"));
    menu.addSeparator();
    QAction *foldAllA  = menu.addAction(QObject::tr("Fold All Networks"));
    QAction *unfoldAllA= menu.addAction(QObject::tr("Unfold All Networks"));
    QAction *foldA   = menu.addAction(collapsed
                            ? QObject::tr("Unfold Network")
                            : QObject::tr("Fold Network"));
    menu.addSeparator();
    QAction *insBeforeA = menu.addAction(QObject::tr("Insert Network"));
    QAction *insAfterA  = menu.addAction(QObject::tr("Insert Network Below"));
    menu.addSeparator();
    QAction *nameA = menu.addAction(QObject::tr("Rename Section..."));
    QAction *cmtA  = menu.addAction(QObject::tr("Edit Network Comment..."));
    QAction *togA  = menu.addAction(hasComment
                            ? (plc->rungs[rung]->commentShown
                                   ? QObject::tr("Hide Network Comment")
                                   : QObject::tr("Show Network Comment"))
                            : QObject::tr("Toggle Network Comment"));
    menu.addSeparator();
    QAction *gotoA = menu.addAction(QObject::tr("&Go To..."));

    copyA->setEnabled(editable);
    cutA->setEnabled(editable);
    delA->setEnabled(editable && plc->numRungs > 1);
    pasteA->setEnabled(editable && plc->numRungs < MAX_RUNGS - 1);
    insBeforeA->setEnabled(editable && plc->numRungs < MAX_RUNGS - 1);
    insAfterA->setEnabled(editable && plc->numRungs < MAX_RUNGS - 1);
    nameA->setEnabled(editable);
    cmtA->setEnabled(editable);
    foldA->setEnabled(editable);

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
    } else if(got == gotoA) {
        AskGoToRung(rung);
    } else {
        int code = 0;
        if(got == copyA) code = MNU_COPY_RUNG;
        else if(got == pasteA) code = MNU_PASTE_RUNG;
        else if(got == cutA) code = MNU_MOVE_RUNG;
        else if(got == delA) code = MNU_DELETE_RUNG;
        else if(got == insBeforeA) code = MNU_INSERT_RUNG_BEFORE;
        else if(got == insAfterA) code = MNU_INSERT_RUNG_AFTER;
        if(code) _control->ProcessRungMenu(code, rung);
    }
    update();
}

//-----------------------------------------------------------------------------
// Set up the syntax highlighting colours, according to the currently selected
// scheme.
//-----------------------------------------------------------------------------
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
    memcpy(&HighlightColours, &Schemes[dark ? 1 : 0], sizeof(Schemes[0]));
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
DrawWidget::~DrawWidget()
{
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
