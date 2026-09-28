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
#define TOO_LONG _("!!!too long!!!")

#define DM_BOUNDS(gx, gy) { \
    if((gx) >= DISPLAY_MATRIX_X_SIZE || (gx) < 0) oops(); \
    if((gy) >= DISPLAY_MATRIX_Y_SIZE || (gy) < 0) oops(); \
    }
void DrawWidget::SetTimer(QWidget* hWid, UINT  nIDEvent, UINT uElapse)
{
    switch(nIDEvent)
    {
    case TIMER_BLINK_CURSORQ:
    {
        CursorTimer = hWid->startTimer(uElapse);
        CursorObject = new QWidget(hWid);
        CursorObject->setStyleSheet("background-color: black");
//        QPalette pal = CursorObject->palette();
//        pal.setColor(QPalette::Background, Qt::black);
//        CursorObject->setAutoFillBackground(true);
//        CursorObject->setPalette(pal);
        CursorObject->setGeometry(0,0,2,20);
    }
        break;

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
    case TIMER_BLINK_CURSORQ:
        hWid->killTimer(CursorTimer);
        CursorTimer = 0;
        CursorObject->setVisible(FALSEQ);
        break;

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

void DrawWidget:: mouseReleaseEvent(QMouseEvent* event)
{
    QPoint wy = event->pos();
    if((wy.x() <= 0) || (wy.y() <= 0))
        return;
    //No need to identify if mouse is outside the scope since
    //the function is not called
    switch(event->button()){
    case Qt::LeftButton:
        if(!_control->IsSimulate())
            _control->MoveCursorMouseClick(wy.x(), wy.y());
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
    case Qt::LeftButton:
        _control->EditElementMouseDoubleclick(wy.x(), wy.y());
        repaint();
        break;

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
            Error(_("Too many elements in subcircuit!"));
            return TRUEQ;
        }
    }
    return FALSEQ;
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
    case ELEM_TON:
    case ELEM_TOF:
    case ELEM_RTO:
    case ELEM_CTU:
    case ELEM_CTD:
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
    case ELEM_EQU:
    case ELEM_NEQ:
    case ELEM_GRT:
    case ELEM_GEQ:
    case ELEM_LES:
    case ELEM_LEQ:
    case ELEM_UART_RECV:
    case ELEM_UART_SEND:
    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP:
    case ELEM_ST_CALL:
        return 1;
    case ELEM_RANGE:
    case ELEM_FORMATTED_STRING:
        return 2;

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
    case ELEM_CTC:
    case ELEM_RES:
    case ELEM_COIL:
    case ELEM_MOVE:
    case ELEM_SHIFT_REGISTER:
    case ELEM_LOOK_UP_TABLE:
    case ELEM_PIECEWISE_LINEAR:
    case ELEM_MASTER_RELAY:
    case ELEM_READ_ADC:
    case ELEM_SET_PWM:
    case ELEM_PERSIST:
        if(ColsAvailable - soFar > 1) {
            return ColsAvailable - soFar;
        } else {
            return 1;
        }

    case ELEM_ADD:
    case ELEM_SUB:
    case ELEM_MUL:
    case ELEM_DIV:
    case ELEM_AND:
    case ELEM_OR:
    case ELEM_XOR:
    case ELEM_NOT:
    case ELEM_NEG:
    case ELEM_MOD:
    case ELEM_SHL:
    case ELEM_SHR:
    case ELEM_ROL:
    case ELEM_ROR:
        if(ColsAvailable - soFar > 2) {
            return ColsAvailable - soFar;
        } else {
            return 2;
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
    switch(which) {
    CASE_LEAF
            return 1;

    case ELEM_PARALLEL_SUBCKT: {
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
// Convenience functions for making the text colors pretty, for DrawElement.
//-----------------------------------------------------------------------------
void DrawWidget::NormText(PainterPtr Hcr)
{
    SetTextColorQ(Hcr, /*_control->IsSimulate() ? HighlightColours.simOff :*/
                                               HighlightColours.def);
    SelectObjectQ(Hcr, FixedWidthFont);
}

void DrawWidget::EmphText(PainterPtr Hcr)
{
    SetTextColorQ(Hcr, _control->IsSimulate() ? HighlightColours.simOn :
                                               HighlightColours.selected);
    SelectObjectQ(Hcr, FixedWidthFontBold);
}

void DrawWidget::NameText(PainterPtr Hcr,bool powered)
{
    if(!ThisHighlighted) {
        if(_control->IsSimulate()){
            if(!powered)
                SetTextColorQ(Hcr, HighlightColours.name);
        }else{
            SetTextColorQ(Hcr, HighlightColours.name);
        }
    }
}
void DrawWidget::BodyText(PainterPtr Hcr,bool powered)
{
    if(!ThisHighlighted) {
        if(_control->IsSimulate()){
            if(!powered)
                SetTextColorQ(Hcr, HighlightColours.def);
        }else{
            SetTextColorQ(Hcr, HighlightColours.def);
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
        if(IsNumber(c->max)){
            max=CheckMakeNumber(c->max);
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
        CenterWithSpaces(Hcr, *cx, *cy, _("{\x01SHIFT REG\x02   }"),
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
            str = _("PWL");
        } else {
            dest = leaf->d.lookUpTable.dest;
            index = leaf->d.lookUpTable.index;
            str = _("LUT");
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
// Draw a leaf element. Special things about a leaf: no need to recurse
// further, and we must put it into the display matrix.
//-----------------------------------------------------------------------------
BOOL DrawWidget::DrawLeaf(PainterPtr Hcr, int which, ElemLeaf *leaf, int *cx, int *cy,
                          BOOL poweredBefore)
{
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
        char buf[4];
        ElemContacts *c = &leaf->d.contacts;
        BOOL pw = leaf->poweredAfter;
        buf[0] = ']';
        if(c->negated){
            buf[1] ='/';
            pw=!pw;
            poweredAfter=pw;
        }
        else if(c->rising){
            buf[1] ='P';
        }else if(c->falling){
            buf[1] ='N';
        }else{
            buf[1] =' ';
        }
        buf[2] = '[';
        buf[3] = '\0';

        CenterWithSpaces(Hcr, *cx, *cy, c->name, pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, buf, pw, pw,0);

        *cx += POS_WIDTH;
        break;
    }
    {
        char *s;
    case ELEM_EQU:
            s = _("=="); goto cmp;
        case ELEM_NEQ:
            s = _("/="); goto cmp;
        case ELEM_GRT:
            s = _(">"); goto cmp;
        case ELEM_GEQ:
            s = _(">="); goto cmp;
        case ELEM_LES:
            s = _("<"); goto cmp;
        case ELEM_LEQ:
            s = _("<="); goto cmp;
cmp:
            char s1[POS_WIDTH+10], s2[POS_WIDTH+10];
            int l1, l2, lmax;

            l1 = 2 + 1 + strlen(s) + strlen(leaf->d.cmp.op1);
            l2 = 2 + 1 + strlen(leaf->d.cmp.op2);
            lmax = max(l1, l2);

            if(lmax < POS_WIDTH) {
                memset(s1, ' ', sizeof(s1));
                s1[0] = '[';
                s1[lmax-1] = ']';
                s1[lmax] = '\0';
                strcpy(s2, s1);
                memcpy(s1+1, leaf->d.cmp.op1, strlen(leaf->d.cmp.op1));
                memcpy(s1+strlen(leaf->d.cmp.op1)+2, s, strlen(s));
                memcpy(s2+2, leaf->d.cmp.op2, strlen(leaf->d.cmp.op2));
            } else {
                strcpy(s1, "");
                strcpy(s2, TOO_LONG);
            }
            BOOL pw = leaf->poweredAfter;
            CenterWithSpaces(Hcr, *cx, *cy, s1, pw, FALSEQ);
            CenterWithWires(Hcr, *cx, *cy, s2, pw, pw, 0.2);
            DrawComments(Hcr,*cx,*cy,leaf->d.cmp.op1,pw);
            *cx += POS_WIDTH;
            break;
        }
    case ELEM_RANGE:{
        char s1[POS_WIDTH+10], s2[POS_WIDTH+10];
        int l1, l2,lmax;

        l1 = 2 + 2 + strlen(leaf->d.range.min) + strlen("~") + strlen(leaf->d.range.max);
        l2 = 2 + 2 + strlen(leaf->d.range.op) + strlen("-") + strlen(leaf->d.range.base);
        lmax = max(l1, l2);

        if(lmax < POS_WIDTH) {
            memset(s1, ' ', sizeof(s1));
            s1[0] = '[';
            s1[lmax-1] = ']';
            s1[lmax] = '\0';
            strcpy(s2, s1);
            int offset=0;
            memcpy(s1 + 1, leaf->d.range.min, strlen(leaf->d.range.min));
            offset+=strlen(leaf->d.range.min);
            memcpy(s1 + offset + 2, "~", strlen("~"));
            offset+=strlen("~");
            memcpy(s1 + offset + 3, leaf->d.range.max, strlen(leaf->d.range.max));
            offset=0;
            memcpy(s2 + 1, leaf->d.range.op, strlen(leaf->d.range.op));
            offset+=strlen(leaf->d.range.op);
            memcpy(s2 + offset + 2, "-", strlen("-"));
            offset+=strlen("-");
            memcpy(s2 + offset + 3, leaf->d.range.base, strlen(leaf->d.range.base));
        } else {
            strcpy(s1, "");
            strcpy(s2, TOO_LONG);
        }
        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, s1, pw, FALSEQ);
        CenterWithWires(Hcr, *cx, *cy, s2, pw, pw, 0.2);
        DrawComments(Hcr,*cx,*cy,leaf->d.range.op,pw);
        *cx += POS_WIDTH;
        break;
        break;
    }
    case ELEM_OPEN:
        CenterWithWires(Hcr, *cx, *cy, "+      +", poweredBefore,
                        poweredAfter);
        *cx += POS_WIDTH;
        break;

    case ELEM_SHORT:
        CenterWithWires(Hcr, *cx, *cy, "+------+", poweredBefore,
                        poweredAfter);
        *cx += POS_WIDTH;
        break;

    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING: {
        char *s1, *s2;
        if(which == ELEM_ONE_SHOT_RISING) {
            s1 = _("      _ ");
            s2 = _("[P]");
        } else if(which == ELEM_ONE_SHOT_FALLING) {
            s1 = _("    _   ");
            s2 = _("[N]");
        } else oops();

        //CenterWithSpaces(Hcr, *cx, *cy, s1, poweredAfter, FALSE);
        CenterWithWires(Hcr, *cx, *cy, s2, poweredBefore, poweredAfter, 0.2);

        *cx += POS_WIDTH;
        break;
    }
    case ELEM_CTU:
    case ELEM_CTD: {
        char *s;
        if(which == ELEM_CTU)
            s = _("\x01""CTU\x02");
        else if(which == ELEM_CTD)
            s = _("\x01""CTD\x02");
        else oops();

        char buf[256];
        ElemCounter *c = &leaf->d.counter;
        SWORD max=0;
        if(IsNumber(c->max)){
            max=CheckMakeNumber(c->max);
        }else{
            max=_control->GetSimulate()->GetSimulationVariable(c->name);
        }
        sprintf(buf, "[%s >=%d]", s, max);
        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, c->name, pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, buf, pw, pw, 0.2);

        *cx += POS_WIDTH;
        break;
    }
    case ELEM_RTO:
    case ELEM_TON:
    case ELEM_TOF: {
        char *s;
        if(which == ELEM_TON)
            s = _("\x01TON\x02");
        else if(which == ELEM_TOF)
            s = _("\x01TOF\x02");
        else if(which == ELEM_RTO)
            s = _("\x01RTO\x02");
        else oops();

        char buf[256];
        ElemTimer *t = &leaf->d.timer;
        SWORD delay=0;
        if(IsNumber(t->delay)){
            delay=CheckMakeNumber(t->delay);
        }else{
            delay=_control->GetSimulate()->GetSimulationVariable(t->name)*_control->GetProg()->cycleTime;
        }
        if(delay >= 1000) {
            sprintf(buf, "[%s %.3f s]", s, delay/1000.0);
        } else if(delay >= 100) {
            sprintf(buf, "[%s %.1f ms]", s, delay*1.0);
        } else {
            sprintf(buf, "[%s %.2f ms]", s, delay*1.00);
        }
        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, t->name, pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, buf, pw, pw, 0.2);

        *cx += POS_WIDTH;
        break;
    }
    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP: {
        char *s;
        if(which == ELEM_SERVO_MOVE)
            s = _("\x01""SERVO_MOVE\x02");
        else if(which == ELEM_SERVO_HOME)
            s = _("\x01""SERVO_HOME\x02");
        else if(which == ELEM_SERVO_ENABLE)
            s = _("\x01""SERVO_EN\x02");
        else if(which == ELEM_SERVO_JOG)
            s = _("\x01""SERVO_JOG\x02");
        else
            s = _("\x01""SERVO_STOP\x02");

        ElemServo *v = &leaf->d.servo;
        char axBuf[32];
        sprintf(axBuf, "AX %.*s", static_cast<int>(sizeof(axBuf) - 4 - 1), v->axis);

        char parBuf[128];
        parBuf[0] = '\0';
        if(which == ELEM_SERVO_MOVE) {
            sprintf(parBuf, "P=%s V=%s A=%s D=%s ABS=%s",
                v->position, v->speed, v->acc, v->dec, v->abs);
        } else if(which == ELEM_SERVO_JOG) {
            sprintf(parBuf, "V=%s A=%s D=%s", v->speed, v->acc, v->dec);
        } else if(which == ELEM_SERVO_ENABLE) {
            sprintf(parBuf, "EN=%s", v->abs);
        }

        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, s, pw, FALSEQ);
        CenterWithWires(Hcr, *cx, *cy, axBuf, pw, pw, 0.2);
        if(parBuf[0]) {
            // keep the bottom parameter row inside the element box
            parBuf[POS_WIDTH - 1] = '\0';
            int extra = POS_WIDTH - FormattedStrlen(parBuf);
            PoweredText(Hcr, pw);
            DrawChars(Hcr, *cx + (extra/2), *cy + POS_HEIGHT - 1, parBuf, pw);
        }

        *cx += POS_WIDTH;
        break;
    }
    // ST 功能块/函数调用：标题 / POU 名 / 实例+映射摘要（超宽截断，完整内容
    // 见双击对话框）。
    case ELEM_ST_CALL: {
        ElemStCall *v = &leaf->d.stCall;

        char *s = _("\x01""ST_CALL\x02");

        char pouBuf[POS_WIDTH + 1];
        if(v->pou[0]) {
            snprintf(pouBuf, sizeof(pouBuf), "%.*s", static_cast<int>(POS_WIDTH) - 2, v->pou);
        } else {
            strcpy(pouBuf, _("(未配置)"));
        }

        char parBuf[ST_CALL_MAPPING_LEN + MAX_NAME_LEN + 4];
        parBuf[0] = '\0';
        if(v->instance[0]) {
            snprintf(parBuf, sizeof(parBuf), "%.*s %.*s",
                static_cast<int>(POS_WIDTH) - 2, v->instance, static_cast<int>(sizeof(parBuf)) - POS_WIDTH - 1,
                v->mapping);
        } else if(v->mapping[0]) {
            snprintf(parBuf, sizeof(parBuf), "%.*s",
                static_cast<int>(sizeof(parBuf)) - 1, v->mapping);
        }

        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, s, pw, FALSEQ);
        CenterWithWires(Hcr, *cx, *cy, pouBuf, pw, pw, 0.2);
        if(parBuf[0]) {
            parBuf[POS_WIDTH - 1] = '\0';
            int extra = POS_WIDTH - FormattedStrlen(parBuf);
            PoweredText(Hcr, pw);
            DrawChars(Hcr, *cx + (extra/2), *cy + POS_HEIGHT - 1, parBuf, pw);
        }

        *cx += POS_WIDTH;
        break;
    }
    case ELEM_FORMATTED_STRING: {
        // Careful, string could be longer than fits in our space.
        char str[POS_WIDTH*2];
        memset(str, 0, sizeof(str));
        char *srcStr = leaf->d.fmtdStr.string;
        memcpy(str, srcStr, std::min<size_t>(strlen(srcStr),
                                             static_cast<size_t>(POS_WIDTH*2 - 7) ));

        char bot[100];
        sprintf(bot, "{\"%s\"}", str);

        int extra = 2*POS_WIDTH - strlen(leaf->d.fmtdStr.var);
        PoweredText(Hcr, poweredAfter);
        NameText(Hcr,poweredAfter);
        DrawChars(Hcr, *cx + (extra/2), *cy + (POS_HEIGHT/2) - 1,
                  leaf->d.fmtdStr.var, poweredAfter);
        BodyText(Hcr,poweredAfter);

        CenterWithWiresWidth(Hcr, *cx, *cy, bot, poweredBefore,
                             poweredAfter, 2*POS_WIDTH);
        *cx += 2*POS_WIDTH;
        break;
    }
    case ELEM_UART_RECV:
    case ELEM_UART_SEND:
        CenterWithWires(Hcr, *cx, *cy,
                        (which == ELEM_UART_RECV) ? "{UART RECV}" : "{UART SEND}",
                        poweredBefore, poweredAfter);
        CenterWithSpaces(Hcr, *cx, *cy, leaf->d.uart.name,
                         poweredAfter, TRUEQ);
        *cx += POS_WIDTH;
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
    switch(which) {
    case ELEM_ADD:
    case ELEM_SUB:
    case ELEM_MUL:
    case ELEM_DIV:
    case ELEM_AND:
    case ELEM_OR:
    case ELEM_XOR:
    case ELEM_NOT:
    case ELEM_NEG:
    case ELEM_MOD:
    case ELEM_SHL:
    case ELEM_SHR:
    case ELEM_ROL:
    case ELEM_ROR:
    case ELEM_FORMATTED_STRING:
        DM_BOUNDS(gx-1, gy);
        DisplayMatrix[gx-1][gy] = leaf;
        DisplayMatrixWhich[gx-1][gy] = which;
        xadj = POS_WIDTH*FONT_WIDTH;
        break;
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
    }
    switch(leaf->selectedState) {
    case SELECTED_LEFT:
        Cursor.setLeft(x0 + FONT_WIDTH - 4 - xadj);
        Cursor.setTop(y0 - FONT_HEIGHT/2 - 10);
        Cursor.setWidth(2);
        Cursor.setHeight(POS_HEIGHT*FONT_HEIGHT);
        break;

    case SELECTED_RIGHT:
        Cursor.setLeft(x0 + (POS_WIDTH-1)*FONT_WIDTH - 5);
        Cursor.setTop(y0 - FONT_HEIGHT/2 - 10);
        Cursor.setWidth(2);
        Cursor.setHeight(POS_HEIGHT*FONT_HEIGHT);
        break;

    case SELECTED_ABOVE:
        Cursor.setLeft(x0 + FONT_WIDTH/2 - xadj);
        Cursor.setTop(y0 - 10);
        Cursor.setWidth((POS_WIDTH-2)*FONT_WIDTH + xadj);
        Cursor.setHeight(2);
        break;

    case SELECTED_BELOW:
        Cursor.setLeft(x0 + FONT_WIDTH/2 - xadj);
        Cursor.setTop(y0 + (POS_HEIGHT-1)*FONT_HEIGHT +
                      FONT_HEIGHT/2 - 10);
        Cursor.setWidth((POS_WIDTH-2)*(FONT_WIDTH) + xadj);
        Cursor.setHeight(2);
        break;

    default:
        break;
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
    SetBkColorQ(this,Hcr, _control->IsSimulate() ? HighlightColours.simBg :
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
    char *str = _("[END]");
    int lead = (POS_WIDTH - strlen(str))/2;
    ThisHighlighted = TRUEQ;
    qreal offset=0.2;
    DrawLineF(Hcr,cx-1,cy + (POS_HEIGHT/2),cx+lead-offset,cy + (POS_HEIGHT/2));
    DrawChars(Hcr, cx + lead, cy + (POS_HEIGHT/2), str,false);
    i=lead+strlen(str);
    DrawLineF(Hcr,cx+i-1+offset,cy + (POS_HEIGHT/2),cx+ColsAvailable*POS_WIDTH-1,cy + (POS_HEIGHT/2));

}

constexpr int X_RIGHT_PADDING = 30;//-----------------------------------------------------------------------------
// Blink the cursor on the schematic; called by a Windows timer. We XOR
// draw it so just draw the same rectangle every time to show/erase the
// cursor. Cursor may be in one of four places in the selected leaf (top,
// bottom, left, right) but we don't care; just go from the coordinates
// computed when we drew the schematic in the paint procedure.
//-----------------------------------------------------------------------------
BOOL DrawWidget::BlinkCursor(BOOL kill = FALSEQ)
{
    // if(GetFocus(MainWindow) != !CursorDrawn) return TRUE;

    if(Cursor.left() == 0)
    {
        CursorObject->setVisible(FALSEQ);
        return TRUEQ;
    }

    QRect c;
    c = Cursor;

    c.setTop(c.top() - POS_HEIGHT*FONT_HEIGHT);
    c.setLeft(c.left());

    static int PREV_x = c.left();
    static int PREV_y = c.top();
    static int PREV_w = c.width();
    static int PREV_h = c.height();

    if (PREV_x != c.left() || PREV_y != c.top() ||
            PREV_w != c.width() || PREV_h != c.height())
    {
        auto Scrollbar=_control->GetScrollArea();
        Scrollbar->setFrameRect(c);
        CursorObject->setGeometry(c);
        CursorObject->setVisible(TRUEQ);
        Scrollbar->ensureWidgetVisible(CursorObject);
        PREV_x = c.left();
        PREV_y = c.top();
        PREV_w = c.width();
        PREV_h = c.height();
    }
    CursorObject->setGeometry(Cursor);

    if (CursorObject->isVisible())
        CursorObject->setVisible(FALSEQ);
    else
        CursorObject->setVisible(TRUEQ);

    repaint();

    return !kill;
}
void DrawWidget::DrawLine(PainterPtr Hcr, int sx, int sy, int dx, int dy)
{
    int x0 = sx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    int y0 = sy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    int x1 = dx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    int y1 = dy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    Hcr->drawLine(x0,y0,x1,y1);
}
void DrawWidget::DrawLineF(PainterPtr Hcr, qreal sx, qreal sy, qreal dx,qreal dy)
{
    qreal x0 = sx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    qreal y0 = sy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    qreal x1 = dx * FONT_WIDTH + X_PADDING+FONT_WIDTH/2;
    qreal y1 = dy * FONT_HEIGHT + Y_PADDING-FONT_HEIGHT/4;
    QLineF line(x0,y0,x1,y1);
    Hcr->drawLine(line);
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
               prev=GetTextColorQ(Hcr);
               SetTextColorQ(Hcr, HighlightColours.punct);
               TextOutQ(this, Hcr, x, y, str, 1);
               SetTextColorQ(Hcr, prev);
           } else {
               TextOutQ(this, Hcr, x, y, str, 1);
           }
           if(*str == ']' || *str == '}') inBrace--;
        } else if((
                      (isdigit(*str) && (firstTime || isspace(str[-1])
                                         || str[-1] == ':' || str[-1] == '[')) ||
                      (*str == '-' && isdigit(str[1]))) && hiOk && !inComment)
        {
            prev = GetTextColorQ(Hcr);
            SetTextColorQ(Hcr, HighlightColours.lit);
            TextOutQ(this, Hcr, x, y, str, 1);
            SetTextColorQ(Hcr, prev);
            inNumber = TRUEQ;
        } else if(*str == '\x01') {
            cx--;
            if(hiOk) {
                prev = GetTextColorQ(Hcr);
                SetTextColorQ(Hcr, HighlightColours.op);
            }
        } else if(*str == '\x02') {
            cx--;
            if(hiOk) {
                SetTextColorQ(Hcr, prev);
                inComment = FALSEQ;
            }
        } else if(*str == '\x03') {
            cx--;
            if(hiOk) {
                prev = GetTextColorQ(Hcr);
                SetTextColorQ(Hcr, HighlightColours.comment);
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
                SetTextColorQ(Hcr, prev);
                inComment = FALSEQ;
            }
        } else if(inNumber) {
            if(isdigit(*str) || *str == '.') {
                prev = GetTextColorQ(Hcr);
                SetTextColorQ(Hcr, HighlightColours.lit);
                TextOutQ(this, Hcr, x, y, str, 1);
                SetTextColorQ(Hcr, prev);
            } else {
                TextOutQ(this, Hcr, x, y, str, 1);
                inNumber = FALSEQ;
            }
        } else {
            TextOutQ(this, Hcr, x, y, str, 1);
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

    if(event->timerId() == _control->GetCursorTimer())
    {
        BlinkCursor();
        // printf("CursorTimer\n");
    }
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
// Paint the ladder logic program to the screen. Also figure out where the
// cursor should go and fill in coordinates for BlinkCursor. Not allowed to
// draw deeper than IoListTop, as we would run in to the I/O listbox.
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
    memset(&Cursor, 0, sizeof(Cursor));
    int i;
    int cy = 0;
    int cx = 0;
    auto plc=_control->GetProg();
    if(_control->IsSimulate())
        painter.fillRect(rect(),HighlightColours.simBg);
    else
        painter.fillRect(rect(),HighlightColours.bg);

    for(int i = 0; i < plc->numRungs; i++) {
        int thisHeight = POS_HEIGHT*CountHeightOfElement(ELEM_SERIES_SUBCKT,
                                                         plc->rungs[i]);

        // For speed, there is no need to draw everything all the time, but
        // we still must draw a bit above and below so that the DisplayMatrix
        // is filled in enough to make it possible to reselect using the
        // cursor keys.
        /*if(((cy + thisHeight) >= (ScrollYOffset - 8)*POS_HEIGHT) &&
            (cy < (ScrollYOffset + rowsAvailable + 8)*POS_HEIGHT))*/
        {
            SetTextColorQ(Hcr, _control->IsSimulate() ? HighlightColours.simRungNum :
                                                       HighlightColours.rungNum);
            SelectObjectQ(Hcr, FixedWidthFont);
            int rung = i + 1;
            int y = Y_PADDING + FONT_HEIGHT*cy;
            int yp = y; /*+ FONT_HEIGHT*(POS_HEIGHT/2) -
                POS_HEIGHT*FONT_HEIGHT*ScrollYOffset;*/

            if(rung < 10) {
                int r0 = rung + '0';
                char r[1] = { static_cast<char>(r0) };
                TextOutQ(this, Hcr, 8 + FONT_WIDTH, yp, r, 1);
            } else {
                int r0 = (rung / 10) + '0';
                int r1 = (rung % 10) + '0';
                char r[2] = { static_cast<char>(r0),static_cast<char>(r1) };
                TextOutQ(this, Hcr, 8, yp, r, 2);
            }

            cx = 0;
            DrawElement(Hcr, ELEM_SERIES_SUBCKT, plc->rungs[i], &cx, &cy,
                        plc->rungPowered[i]);
        }

        cy += thisHeight;
        cy += POS_HEIGHT;
    }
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
    FillRectQ(Hcr, &r, _control->IsSimulate() ? BusLeftBrush : BusBrush);
    r.setLeft(POS_WIDTH*FONT_WIDTH*ColsAvailable + 32);
    r.setRight(POS_WIDTH*FONT_WIDTH*ColsAvailable + 32);
    FillRectQ(Hcr, &r, _control->IsSimulate() ? BusRightBus : BusBrush);
    // InvalidateRect(DrawWindow, nullptr, FALSE);

    CursorDrawn = FALSEQ;

}

//-----------------------------------------------------------------------------
// Set up the syntax highlighting colours, according to the currently selected
// scheme.
//-----------------------------------------------------------------------------
void DrawWidget::SetSyntaxHighlightingColours(void)
{
    static const SyntaxHighlightingColours Schemes[] = {
        {
            RGBQ(255, 255, 255),           // bg
            RGBQ(0, 0, 0),     // def
            RGBQ(0, 120, 212),      // selected
            RGBQ(255, 150, 90),      // op
            RGBQ(0, 0, 0),     // punct
            RGBQ(255, 160, 160),     // lit
            RGBQ(189, 90, 197),     // name
            RGBQ(130, 130, 130),     // rungNum
            RGBQ(0, 128, 128),     // comment

            RGBQ(0, 0, 0),     // bus

            RGBQ(255, 255, 255),           // simBg
            RGBQ(130, 130, 130),     // simRungNum
            RGBQ(50, 50, 50),     // simOff
            RGBQ(0, 0, 255),     // simOn

            RGBQ(0, 0, 255),     // simBusLeft
            RGBQ(150, 150, 255),     // simBusRight
        },
    };

    memcpy(&HighlightColours, &Schemes[0], sizeof(Schemes[0]));
}

//-----------------------------------------------------------------------------
// Set up the stuff we'll need to draw our schematic diagram. Fonts, brushes,
// pens, etc.
//-----------------------------------------------------------------------------
void DrawWidget::InitForDrawing(void)
{
    setFocusPolicy(Qt::StrongFocus);
    SetSyntaxHighlightingColours();

    FixedWidthFont = CreateFontQ(
                FONT_HEIGHT, FONT_WIDTH,
                0,
                FW_REGULARQ,
                FALSEQ,
                "Lucida Console");

    FixedWidthFontBold = CreateFontQ(
                FONT_HEIGHT, FONT_WIDTH,
                0,
                FW_BOLDQ, // the bold text renders funny under Vista
                FALSEQ,
                "Lucida Console");

    BrushLog lb;
    lb.lbStyle = BS_SOLIDQ;
    lb.lbColor = HighlightColours.simBusRight;
    BusRightBus = CreateBrushIndirectQ(&lb);

    lb.lbColor = HighlightColours.simBusLeft;
    BusLeftBrush = CreateBrushIndirectQ(&lb);

    lb.lbColor = HighlightColours.bus;
    BusBrush = CreateBrushIndirectQ(&lb);

    lb.lbColor = HighlightColours.bg;
    BgBrush = CreateBrushIndirectQ(&lb);

    lb.lbColor = HighlightColours.simBg;
    SimBgBrush = CreateBrushIndirectQ(&lb);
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
