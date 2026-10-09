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
#include "ldmetrics.h"      // 搴﹂噺鏃忓崟鍑哄锛圥1锛夛細FEED_LEG_COL / INSN_PIN_PITCH 瀹氫箟鍦ㄨ繖閲?
#include "ldcell.h"         // cell 妯″瀷锛圥2锛?
#include "ldlayout.h"       // 姊骇甯冨眬浜х墿锛圥2/P3锛?
#include "drawwindow.h"
#include "circuit.h"
#include "maincontrols.h"   // LadderMenuIcon锛氱綉缁滃彸閿彍鍗曞浘鏍?
#include "simulate.h"
#include <algorithm>
#include <cstdio>          // sprintf锛圕TC 璁℃暟鍣?绉讳綅瀵勫瓨鍣ㄧ瓑缁樺埗鏂囨湰锛?
#include <QPainterPath>
#include <QToolTip>
#include <QMenu>
#include <QLineEdit>
#include <QKeyEvent>
#include <QScrollArea>
#include <functional>
#include <QScrollBar>      // 缂╂斁閿氬畾锛氭粴鍔ㄥ尯婊氬姩鏉＄殑璇诲啓
#include <QPointer>        // 閿氬畾琛ュ伩寤惰繜鍒颁笅涓€鎷嶏紝婊氬姩鏉＄敤 QPointer 鎸佹湁
#include <QTimer>
#include <QDragEnterEvent> // 宸ュ叿绠?鈫?鐢诲竷鐨勬嫋鏀炬彃鍏?
#include <QDropEvent>
#include <QMimeData>
#include <QInputDialog>    // F2: edit an extensible input argument in place
#include <QJsonArray>      // F7 online diff (base/current Program arrays)
#include <QtMath>
#define TOO_LONG Lang::Tr("!!!too long!!!")

// 缃戠粶琛ㄥご鏂囧瓧鐨勮捣绗?x锛氳寮€宸︽瘝绾匡紙姣嶇嚎鍦?LdmXPadding()-LdmFontWidth() 璧峰 4锛夛紝
// 鍚﹀垯 "Program" 鐨勫ご鍑犱釜瀛楄鍘嬪湪鐏版潯涓婄硦鎴愪竴鐗?constexpr int RUNG_HDR_X = X_PADDING + 4;

// 鍠傚吇骞惰仈锛圕ODESYS 澶氬紩鑴氬姛鑳藉潡鏍峰紡锛夐噷鍒嗘敮/鑵胯捣绗旂殑**閫昏緫鍒?*锛氭绾у乏绔紙鍒?0锛?
// 涓庢绾ч涓厓浠跺悓鍒楋級銆傛敮璺槸姣嶇嚎涓婄殑鐙珛淇″彿鏀矾锛堜骇鐮佽捣鎵嬪氨鏄?INT_SET_BIT
// parThis锛夛紝鍓嶇疆鍏冧欢鍗犱簡鍑犲垪閮戒笌瀹冩棤鍏?鈥斺€?鍚屼竴涓绾ч噷**鎵€鏈?*鍠傚吇鍧楃殑鏀矾閮借创杩?
// 涓€鍒楋紙鐢ㄦ埛锛?R1 搴旇鍜?X1 瀵归綈"銆?鏂扮殑鍏冧欢鐨?Ctrl+K 涔熼渶瑕佸榻?锛夛紱鍒楀彲浠ュ叡鐢細
// 鍓嶇疆鍏冧欢鍦ㄨ兘閲忚涓婏紝鏀矾鍦ㄥ紩鑴氳涓娿€?*璁╁紑鐨勬槸鏂瑰潡**锛氭柟鍧楁帓鍦ㄦ敮璺渶澶у搴︿箣鍚?
//锛堣涓嬮潰涓夊鐨?boxCol 绠楀紡锛夛紝鎵€浠?鏂瑰潡鍘嬪湪鑷繁鐨勬敮璺笂"閭ｄ竴绫婚敊浣嶏紙鐢ㄦ埛锛?
// "鐪嬩笉鍒颁簡"锛夐潬 boxCol 淇紝涓嶈鍙嶈繃鏉ユ妸鏀矾鏁存潯寰€鍙虫帹銆?
// 涓夊鐗堥潰蹇呴』鍚屾簮锛屾敼涓€澶勫繀椤诲悓鏃舵敼鍙︿袱澶勶細
//   CountWidthOfElement锛堝潡鍗犲锛? MeasureElementCols锛堝垪瀹借〃锛? DrawElement锛堣惤绗旓級锛?
//   涓夎€呴兘鐢?CountWidthOfElement 杩斿洖鍒?鐨勫彛寰勶紝鍒啀鎸?LdmPosWidth() 鎶樼畻銆?
// 瀹氫箟宸查殢搴﹂噺鏃忎笂绉诲埌 ldmetrics.h锛圥1锛屾暟鍊间笉鍙橈級锛涗笂闈㈣繖娈电増闈㈠绾︿粛鏄湰鏂囦欢瑙勭煩銆?
// 鐩掑唴寮曡剼琛岃窛锛堝瓧绗﹁锛夛細瀹氫箟宸蹭笂绉?ldmetrics.h锛圥1锛屾暟鍊间笉鍙橈級锛涘師鍏?鎸埌鏂囦欢澶?
// 鐨勯偅娈佃鏄庤窡鐫€瀹氫箟璧帮紝娑堣垂鐐癸紙鎸囦护鐩掔粯鍒舵 / 杞﹂亾琛屽垎閰嶏級涓嶅彉銆?
// 鏄剧ず鐭╅樀锛堝懡涓〃/鍏夋爣琛級鐨勮秺鐣屽垽鎹€備互鍓嶈秺鐣岃蛋 oops() = exit(1)锛氫竴鏉″搴﹁秴杩?
// DISPLAY_MATRIX_X_SIZE 鐨勬绾у氨鑳芥妸鏁翠釜 IDE 甯﹁蛋锛岃€屼笖瑁呰浇鍚庢挙閿€鏍堟槸绌虹殑
// 锛圕ircuit 瑁呰浇浼?UndoFlush锛夛紝CheckBoundsUndoIfFails 閭ｆ潯"鍥為€€涓€姝?鐨勫厹搴曟牴鏈笉鎴愮珛銆?
// 鐜板湪鎶ヤ竴鏉¤瘖鏂苟璺宠繃杩欎竴鏍硷細鏄剧ず鐭╅樀鏈氨鍙弿杩板墠 32 鏍硷紝瓒呭嚭鐨勫崟鍏冧笉杩涜〃鑰屽凡銆?
#define DM_OUT_OF_BOUNDS(gx, gy) \
    ((gx) >= DISPLAY_MATRIX_X_SIZE || (gx) < 0 || \
     (gy) >= DISPLAY_MATRIX_Y_SIZE || (gy) < 0)

// 閲嶇粯鏄€愭牸銆侀€愬抚璺戠殑锛屽悓涓€鏉¤繃瀹芥绾т細鎾炴垚鍗冩瓒婄晫锛涙瘡娆￠噸寤烘樉绀虹煩闃靛彧鐐瑰悕
// 绗竴娆★紝鍏嶅緱璇婃柇琛紙涓婇檺 256 鏉★級琚埛婊¤€屾妸鐪熸鐨勭紪璇戦敊璇尋鎺夈€?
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
        // CODESYS 鐨勮蛋鏍奸敭锛歍ab 娌挎绾у線鍙充竴鏍笺€丼hift+Tab 寰€宸︿竴鏍硷紙Qt 鎶?Shift+Tab
        // 鎶ユ垚 Key_Backtab锛夈€傛柟鍚戦敭涔熻兘璧帮紝浣?Tab 鏄墜涓嶇敤绂诲紑涓婚敭鐩樼殑閭ｆ潯璺紱
        // LDmicro 鍘熺増娌℃湁瀹冿紝Tab 浼氭帀杩?
        // Qt 鐨勭劍鐐瑰垏鎹€佹妸鐒︾偣浠庣敾甯冧笂涓㈡帀銆?
        _control->MoveCursorKeyboard(wParam == VK_TABQ ? VK_RIGHTQ : VK_LEFTQ);
        event->accept();
        repaint();
        break;

    case VK_RETURNQ:
        // 姊骇鏂偣鏆傚仠涓細鍥炶溅 = 缁х画锛圕ODESYS Debug > Run锛?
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
        // Esc锛氬厛閫€妗嗛€夊閫夛紝鍐嶉€€璧扮嚎楂樹寒锛堜富閫変腑/鍏夋爣淇濈暀鈥斺€斿畠鏄彃鍏ラ敋鐐癸級
        if(_control->GetCircuit()->HasMultiSelection()) {
            _control->GetCircuit()->ClearMultiSelection();
            repaint();
        } else if(HasWireSelection()) {
            ClearWireSelection();
            repaint();
        }
        // G7: Escape clears the armed branch start (CODESYS _startPointSel);
        // also drop the selected extra-input row highlight
        m_branchArm = false;
        m_extraSelBox = nullptr;
        m_extraSelIdx = -1;
        break;

    case VK_DELETEQ:
        // F2: Del on a selected extra-input row removes it (CODESYS rule:
        // inputs are deletable only above MinInputPinCount -- the two fixed
        // ones always stay, so only extras can go)
        if(m_extraSelBox != nullptr && !_control->IsSimulate() &&
           !_control->IsMonitor()) {
            ElemLeaf *bx = m_extraSelBox;
            const int idx = m_extraSelIdx;
            m_extraSelBox = nullptr;
            m_extraSelIdx = -1;
            if(idx >= 0) _control->BoxRemoveExtraInputAt(bx, idx);
            repaint();
            break;
        }
        // 瀵肩嚎閫変腑 + Del = 鍒犻櫎璇ュ绾挎墍灞炵殑骞惰仈鏀矾锛圕ODESYS 寮忔媶鏀矾锛夈€?
        // 涓茶仈瀵肩嚎鏄粨鏋勯殣寮忕殑锛屼笉鍙垹锛欴eleteBranchOfLeaf 鍐呴儴鎷掔粷锛屾棤鍓綔鐢ㄣ€?
        // 绔栫洿澶嶆帴娈垫病鏈夊綊灞炲彾锛坥wner 涓虹┖锛夆啋 鍚屾牱鏃犳搷浣溿€?
        if(HasWireSelection()) {
            ElemLeaf *owner = WireSpanOwnerAt(m_wireSelPos);
            ClearWireSelection();
            if(owner != nullptr)
                _control->DeleteBranchOfLeaf(owner);
            repaint();
        }
        break;

    case Qt::Key_K:
        // 閫変腑"鎸囦护鐩掍綅杈撳叆鐨勫紩鑴氬紩绾?鍚庢寜 Ctrl+K锛? 鎻掑叆瑙︾偣锛夛細璇?
        // 
        // 鍙樻垚涓€鏉℃寕瑙︾偣鐨勫杺鍏绘敮璺紙CODESYS锛欱OOL 鍙傛暟鍙樿繛绾?/ 閫変腑寮曡剼涓婄殑绾?
        // 鍐嶅姞 Contact锛夈€傛櫘閫氳蛋绾夸笂鐨勬彃鍏ヨЕ鐐逛粛璧?
        // 鐨勫師鏈夎矾寰勶紝杩欓噷鍙?
        // 鎺ョ寮曡剼寮曠嚎杩欎竴绉嶁€斺€擲hortcutOverride 閲屽凡缁忔妸杩欎釜缁勫悎閿姠杩囨潵浜嗐€?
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

    case Qt::Key_A:
        // Ctrl+A锛圕ODESYS ISupportsMultiSelection锛夛細鍏ㄩ€夊綋鍓?POU 鐨勫叏閮ㄥ厓浠?
        if((event->modifiers() & Qt::ControlModifier) && !_control->IsMonitor()) {
            _control->GetCircuit()->SelectAllElements();
            repaint();
            event->accept();
        }
        break;

    case Qt::Key_End:
        // Ctrl+End锛圕ODESYS EndOfDocument锛夛細閫変腑鍏ㄥ浘鏈€鍚庝竴涓厓浠跺苟婊氬埌鍙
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
        // 鏂偣锛圕ODESYS Debug 鑿滃崟锛欶9 鍦ㄥ綋鍓嶆绾у垏鎹㈡柇鐐癸級
        if(!_control->IsSimulate() && !_control->IsMonitor()) {
            _control->ToggleBreakpointAtRung();
            repaint();
        }
        event->accept();
        break;

    case Qt::Key_B:
        // G7 涓ゆ寮忓垎鏀紙CODESYS SetBranchPoint锛夛細閫変腑璧扮嚎 + B = 姝﹁璧风偣锛?
        // 姝﹁涓啀鎸?B = 瑙ｉ櫎锛圗sc 鍚屾晥锛夈€傝惤鐐圭敱绗簩鍑伙紙榧犳爣锛夊畬鎴愩€?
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

    case Qt::Key_M:
        // 鏀惧ぇ闀滐紙loupe锛夛細Ctrl+Alt+M 寮€鍏筹紝鍏夋爣鏃佹诞灞傛樉绀烘斁澶у尯鍩?
        if((event->modifiers() & Qt::ControlModifier) &&
           (event->modifiers() & Qt::AltModifier)) {
            m_magnifier = !m_magnifier;
            QWidget::repaint();
            event->accept();
        }
        break;

    case Qt::Key_Home:
        // 鍥炲埌鍥剧焊宸︿笂瑙掔涓€涓厓浠讹紙涓?鍏夋爣鍥炲乏涓?鍚屼竴涓叆鍙ｏ級銆?
        // 娌℃湁缃戠粶璧风偣杩欎釜姒傚康鏃惰繖鏄渶鍙鏈熺殑瀹氫綅锛氭暣鍥剧殑寮€澶淬€?
        if(!_control->IsMonitor()) {
            _control->GetCircuit()->MoveCursorTopLeft();
            repaint();
            event->accept();   // 鍚炴帀锛氬埆璁╁畠鍦ㄦ粴鍔ㄥ尯涓婂啀璧颁竴閬?
        }
        break;

    case Qt::Key_PageUp:
    case Qt::Key_PageDown: {
        // 缈婚〉 = 瑙嗗彛鏁撮〉婊氬姩锛堜笉鍔ㄩ€変腑/鍏夋爣锛夈€侺D 鐨?椤?鏄鍙ｉ珮搴﹁€屼笉鏄綉缁?
        // 杈圭晫锛屾墍浠ヨ繖閲屽彧婊氳鍙ｏ紱瑕佹寜缃戠粶璧拌鐢?Home / 杞埌缃戠粶銆?
        QScrollArea* sa = _control->GetScrollArea();
        if(sa != nullptr && sa->verticalScrollBar() != nullptr) {
            QScrollBar* v = sa->verticalScrollBar();
            const int step = qMax(LdmFontHeight() * 4, sa->viewport()->height() - LdmFontHeight() * 2);
            v->setValue(v->value() + (event->key() == Qt::Key_PageUp ? -step : step));
            event->accept();
        }
        break;
    }

    case Qt::Key_F2:
        // 瑁?F2 = 缂栬緫閫変腑鍏冧欢鐨勫睘鎬ф锛堜笌 Return 鍚屼竴鏉¤矾锛屾棦鏈夐敭浣嶄笉鍔級锛?
        // 涔︾鍊熺敤淇グ閿紙CODESYS 鐨?F2 绯伙級锛欳trl+F2 鍒囨崲褰撳墠姊骇涔︾銆?
        // Shift+F2 璺充笂涓€涓€丄lt+F2 璺充笅涓€涓紙瑁?F2 璁╃粰缂栬緫灞炴€э級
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
// 鎷夌嚎杩炴帴锛圕ODESYS 寮忥級锛氭寜涓嬪厓浠跺苟鎷栧姩鍒板彟涓€鍏冧欢锛岄噴鏀惧悗閲嶆瀯涓哄苟鑱旀敮璺€?
// 鎸変笅鏃跺彧璁板綍浣嶇疆锛涚Щ鍔ㄨ秴杩囬槇鍊间笖鎸夊湪鍏冧欢涓婃墠杩涘叆鎷夌嚎鐘舵€佸苟缁樺埗姗＄毊绛嬮瑙堬紱
// 鏅€氬崟鍑伙紙鏈秺闃堝€硷級淇濇寔鍘熸湁鐨勯€変腑/瀹氫綅琛屼负銆?
//-----------------------------------------------------------------------------
void DrawWidget::PosToGrid(const QPoint &p, int *gx, int *gy) const
{
    int x = p.x();
    int y = p.y() + LdmFontHeight()/2;
    *gy = (y - LdmYPadding())/(LdmPosHeight()*LdmFontHeight());
    // 鍙彉鍒楀锛氬儚绱?鈫?閫昏緫鍒楄繃璇ヨ鎵€鍦ㄦ绾х殑鍒楄〃锛堟棤 Circuit 鏃堕€€鍥炴亽绛夛級
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    *gx = cir ? cir->GxAtPx(x, *gy)
              : (x - LdmXPadding())/(LdmPosWidth()*LdmFontWidth());
}

//-----------------------------------------------------------------------------
// 鍙彉鍒楀锛氬垪琛ㄨ闂?/ 姊骇閲忓 / 鎻愪氦銆?
// 妯″瀷瑙?drawwindow.h锛氶€昏緫鍒楋紙鏄剧ず鐭╅樀 gx锛岀櫥璁板 POS_WIDTH锛夆啋 鐗╃悊瀛楃璧风偣
// m_curCols銆傜敾姊骇鍓嶅厛 MeasureRungCols 濉〃锛涚敾鐨勬椂鍊?cx 鎭掕惤鍦ㄦ煇鍒楄捣鐐逛笂銆?
//-----------------------------------------------------------------------------
int DrawWidget::ColStart(int g) const
{
    constexpr int N = DISPLAY_MATRIX_X_SIZE;
    if(!m_useColTable || g <= 0) return g*LdmPosWidth();
    if(g > N) return m_curCols[N] + (g - N)*LdmPosWidth();
    return m_curCols[g];
}

int DrawWidget::LogicalColAt(int cx) const
{
    constexpr int N = DISPLAY_MATRIX_X_SIZE;
    if(!m_useColTable || cx < 0) return cx/LdmPosWidth();
    if(cx >= m_curCols[N]) return N + (cx - m_curCols[N])/LdmPosWidth();
    int lo = 0, hi = N;   // 鏈€澶х殑 g 浣?m_curCols[g] <= cx锛堣〃鍗曡皟閫掑锛?
    while(lo < hi) {
        const int mid = (lo + hi + 1)/2;
        if(m_curCols[mid] <= cx) lo = mid; else hi = mid - 1;
    }
    return lo;
}

// 閫掑綊閲忎竴涓厓绱狅紙鎸?DrawElement 鐨勭増闈細涓茶仈椤烘帓銆佸苟鑱斿悇鏀矾鍚岃捣鍒楋級銆傞潪鏂瑰潡鍏冪礌
// 鐨勫垪鏍囨垚"瀹氬"锛涙柟鍧楄涓?{璧峰垪, 鐧昏鍒楁暟, 鍐呭鎵€闇€鐗╃悊瀹藉害}銆傚杺鍏诲苟鑱斿潡鏁村潡鎸?
// 瀹氬澶勭悊锛堝潡鍐呭垎鏀笌鏂瑰潡鐨勬敹绾垮嚑浣曚緷璧栨暣鏍兼帓甯冿級銆?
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
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(p, &feedBox, &feedWhich)) {
            // 鍠傚吇骞惰仈锛氭敮璺捣绗斿垪鎭掍负 FEED_LEG_COL锛圕ODESYS 褰細姣忔潯杞﹂亾閮戒粠姣嶇嚎
            // 璧风瑪锛屽悇鍠傚吇鍧楄嚜鐒跺榻愶紱閬尅鐢辫溅閬撹鐨勫瀭鐩村垎閰嶈В鍐筹紝瑙?DrawElement
            // 鐨勮溅閬撹鍒嗛厤锛夈€傛柟鍧楄惤鍦ㄥ垎鏀渶澶у搴?*涔嬪悗**锛堟柟鍧楃粰鏀矾璁╁紑锛夈€傚垎鏀?
            // 閲岀殑鍏冧欢鐓у父閲忥紱鏂瑰潡浣滀负鏅€氭柟鍧楀弬涓庢敹绐?鈥斺€?鍒嗘敮鏈鍒版柟鍧楀乏缂樼殑鏀剁嚎
            // 鍙緷璧栫墿鐞嗗潗鏍囷紝涓嶄緷璧栨暣鏍兼帓甯冦€?
            const int legCol = FEED_LEG_COL;
            int maxBranchW = 0;
            for(int i = 0; i < p->count - 1; i++) {
                const int w = CountWidthOfElement(p->contents[i].which,
                                                  p->contents[i].d.any, legCol);
                if(w > maxBranchW) maxBranchW = w;
            }
            if(maxBranchW < 1) maxBranchW = 1;
            // maxBranchW 涓?col 鍚屼负**鍒?*鍙ｅ緞锛圕ountWidthOfElement 杩斿洖鍒楋級锛?
            // 鐩存帴鐩稿姞锛屼笉瑕佸啀鎸?LdmPosWidth() 鎶樼畻
            const int legCols = maxBranchW;
            for(int i = 0; i < p->count - 1; i++)
                MeasureElementCols(Hcr, p->contents[i].which, p->contents[i].d.any,
                                   legCol, boxes, fixed);
            MeasureElementCols(Hcr, feedWhich, feedBox,
                               qMax(col, legCol + legCols), boxes, fixed);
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

// 閲忔暣涓绾у苟濉?m_curCols銆傝鏂瑰潡瑕嗙洊銆佷笖娌℃湁浠讳綍闈炴柟鍧楀厓绱犲崰鐫€鐨勫垪锛岃捣姝ョ缉鍒?
// 1 瀛楃锛堝彧鐣欎竴涓瓧绗︽斁骞惰仈绔栫嚎/瀵肩嚎鎺ュご锛夛紝鍐嶆寜鍚勬柟鍧楃殑闇€瑕佸搴︿粠鍏堕鍒楄捣琛ュ埌
// 澶熶负姝紙姣忓垪鑷冲琛ュ洖鏁存牸锛夛紱鍏朵綑鍒椾繚鎸佹暣鏍笺€傛墍鏈夎鍏辩敤杩欏紶琛紝鎵€浠ュ苟鑱旀敮璺噷
// 鐨勬柟鍧椾篃鑳芥敹绐勶紝鍒楃収鏍峰榻愩€?
void DrawWidget::MeasureRungCols(PainterPtr Hcr, ElemSubcktSeries *rung)
{
    constexpr int N = DISPLAY_MATRIX_X_SIZE;
    std::vector<BoxReq> boxes;
    std::vector<char> fixed(N, 0), covered(N, 0);
    const QFont fontSaved = Hcr->font();   // 閲忓浼氬垏鐢荤瑪瀛椾綋
    MeasureElementCols(Hcr, ELEM_SERIES_SUBCKT, rung, 0, boxes, fixed);
    Hcr->setFont(fontSaved);
    int w[N];
    for(const BoxReq &b : boxes)
        for(int c = b.col; c < b.col + b.cells; c++)
            if(c >= 0 && c < N) covered[c] = 1;
    for(int c = 0; c < N; c++)
        w[c] = (covered[c] && !fixed[c]) ? 1 : LdmPosWidth();
    for(const BoxReq &b : boxes) {
        int sum = 0;
        for(int c = b.col; c < b.col + b.cells; c++)
            sum += (c >= 0 && c < N) ? w[c] : LdmPosWidth();
        int deficit = b.w - sum;
        for(int c = b.col; deficit > 0 && c < b.col + b.cells; c++) {
            if(c < 0 || c >= N) continue;
            const int add = qMin(deficit, LdmPosWidth() - w[c]);
            w[c] += add;
            deficit -= add;
        }
    }
    m_curCols[0] = 0;
    for(int g = 0; g < N; g++) m_curCols[g + 1] = m_curCols[g] + w[g];
}

// 鎻愪氦褰撳墠姊骇鐨勫垪琛紙鍚粯鍒舵湡琛屽熬鍚告敹绾垮瀹冪殑淇锛夌粰 Circuit锛氭樉绀鸿
// [gyBegin, gyEnd) 鍏辩敤锛堝懡涓?閫変腑/鎻掑叆鐨?鏍?鈫?鍍忕礌"鎹㈢畻閮借瀹冿級
void DrawWidget::CommitRungColMap(int gyBegin, int gyEnd)
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    if(cir == nullptr) return;
    cir->SetColPhysRows(gyBegin, gyEnd, m_curCols);
}

//=============================================================================
// P2 甯冨眬/钀界瑪鍒嗙锛?026-10-08锛岃 docs/LadderApp缁樺埗绠＄嚎鏀归€犺鍒掞級
//
// 甯冨眬鍗婄▼锛欱uildRungLayout 璧版煡姊骇锛圠ayoutWalkElement锛夛紝姣忎釜鍙跺瓙浜у嚭涓€涓?
// LdCell锛堣惤鐐?+ 鍒楀嚑浣?+ 鍛戒腑鍙ｅ緞锛夛紝浜у嚭鎸夋绾х紦瀛橈紙P3锛岀邯鍏冨け閰嶅嵆閲嶅缓锛夈€?
// 钀界瑪鍗婄▼锛歅aintRungLayout 鎸夊眰閬嶅巻 cells锛孭aintCell 鎶婄粯鍒?*濮旀墭**缁欐棦鏈?
// 缁樺埗鍑芥暟锛圖rawLeaf 鈫?DrawLeafBody / DrawInsnBox 涓€璺級鈥斺€斿悓涓€涓嚱鏁般€佸悓涓€缁?
// 鍏ュ弬锛屼笌鏃ц矾寰勫儚绱犱竴鑷达紱钀界瑪鏈熶笉鍐嶅仛鍑犱綍搴﹂噺銆?
//
// 杩佺Щ鎵规锛圠D_LAYOUT 妗ｄ綅锛屾暣绾у垽瀹氥€佺骇鍐呬笉娣风敤锛夛細
//   1锛氬崰浣嶇 / 瑙︾偣 / 绾垮湀
//   2锛? 鐭帴 / 鏂紑 / 娉ㄩ噴 / 杈规部瑙︾偣锛圤NE_SHOT锛?
//   3锛? 鎸囦护鐩掓棌锛圱ON鈥T_CALL锛孌rawLeafBody 鐨?box case 琛級
// JMP/LBL/RET 鏃忎笉杩涙壒锛氬畠浠殑琛屽熬鍙冲榻愬竷灞€甯?瓒婄晫鍗充腑鏂?璺緞锛圖rawEndOfLine
// 鐨勫～鍏呮牸寰幆锛夛紝杩佺Щ瑕佹媶鍒板～鍏呮牸绮掑害锛岀暀寰呭悗缁壒娆°€傚苟鑱斿瓙鐢佃矾鏁寸骇璧版棫璺緞
// 锛圥5 鏀剁紪鍖呭洿鐩掓椂涓€骞惰繘 cell锛夈€?
//=============================================================================

// 鎸囦护鐩掓棌锛堜笌 DrawLeafBody 鐨?box case 琛?5282-5318 閫愪竴瀵瑰簲锛涙敼涓€澶勫繀椤绘敼涓ゅ锛?
static bool LdIsBoxLeafKind(int which)
{
    switch(which) {
    case ELEM_TON: case ELEM_TOF: case ELEM_RTO: case ELEM_CTU: case ELEM_CTD:
    case ELEM_CTC: case ELEM_EQU: case ELEM_NEQ: case ELEM_GRT: case ELEM_GEQ:
    case ELEM_LES: case ELEM_LEQ: case ELEM_ADD: case ELEM_SUB: case ELEM_MUL:
    case ELEM_DIV: case ELEM_MOD: case ELEM_SHL: case ELEM_SHR: case ELEM_ROL:
    case ELEM_ROR: case ELEM_AND: case ELEM_OR: case ELEM_XOR: case ELEM_NOT:
    case ELEM_NEG: case ELEM_MOVE: case ELEM_RS: case ELEM_RES:
    case ELEM_SHIFT_REGISTER: case ELEM_LOOK_UP_TABLE: case ELEM_RANGE:
    case ELEM_SERVO_MOVE: case ELEM_SERVO_HOME: case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG: case ELEM_SERVO_STOP: case ELEM_ST_CALL:
        return true;
    default:
        return false;
    }
}

// 璇ュ彾鍦ㄥ綋鍓嶆。浣嶄笅鏄惁宸茶縼绉?
static bool LdLeafMigratedLevel(int which, int level)
{
    switch(which) {
    case ELEM_PLACEHOLDER:
    case ELEM_CONTACTS:
    case ELEM_COIL:
        return level >= 1;
    case ELEM_OPEN:
    case ELEM_SHORT:
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
    case ELEM_COMMENT:
        return level >= 2;
    case ELEM_PARALLEL_SUBCKT:
        // P5锛氬苟鑱斿鍣?鈥斺€?鍑犱綍鐢?LdBuildBounds 鎺ㄥ嚭锛岃惤绗旀暣鍧楀鎵?DrawElement
        return level >= 4;
    default:
        return LdIsBoxLeafKind(which) ? (level >= 3) : false;
    }
}

// 鏁寸骇鎵弿锛氫覆鑱?骞惰仈閮介€掑綊锛堝苟鑱旀敮璺噷鍑虹幇鏈縼绉诲彾鏃惰绾у洖閫€鏃ц矾寰勶紝
// 绾у唴涓嶆贩鐢級銆傛湭杩佺Щ鍙?鈫?false銆?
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

// 鍙跺瓙鐢诲畬鍚庢父鏍囨帹杩涚殑鐗╃悊瀛楃鏁帮紙涓?DrawLeafBody 鐨勬帹杩涢€愪竴瀵瑰簲锛?
// 娉ㄩ噴妯摵琛屽銆佹寚浠ょ洅鍙栧垪瀹借〃鐗╃悊瀹姐€佸叾浣欐亽涓€鏍?POS_WIDTH锛?
int DrawWidget::LeafAdvanceChars(int which, ElemLeaf *leaf, int cx)
{
    if(which == ELEM_COMMENT) return ColsAvailable*LdmPosWidth();
    if(LdIsBoxLeafKind(which)) {
        const int cols = InsnBoxCols(which, leaf);
        const int gFirst = LogicalColAt(cx);
        return m_useColTable ? ColStart(gFirst + cols) - ColStart(gFirst)
                             : cols*LdmPosWidth();
    }
    return LdmPosWidth();
}

int DrawWidget::LdLayoutLevel()
{
    if(m_ldLayoutLevel < 0) m_ldLayoutLevel = LdEnvLayoutLevel();
    return m_ldLayoutLevel;
}

//---- P3 澧為噺閲嶅缓锛?026-10-09锛?-------------------------------------------------
// 甯冨眬绾厓 = **鍙繚鐣?鐪熺殑涓庡叿浣撴绾ф棤鍏?鐨勫叏灞€閲?*锛氬厜鏍?浠跨湡/缂栬緫鎬?灏哄/鍒楀/
// 鍏夋爣椋庢牸銆傚唴瀹圭増鏈彿 m_contentVersion 涓嶅啀杩涙潵 鈥斺€?瀹冧細璁╀换浣曚竴娆＄紪杈戣鎵€鏈?
// 姊骇鐨勭紦瀛樹竴璧峰け閰嶏紱姊骇鑷韩鍐呭鐢遍€愭绾ф繁搴︽寚绾瑰垽瀹氾紙RungFingerprint锛?
// 瑙佷笅鏂癸級銆傜紦鍐茬増鏈粛鐢?m_contentVersion ^ m_frameFingerprint锛堥偅蹇呴』鏁村箙浣滃簾锛?
// 缂撳啿鏄崟寮犲ぇ鍥撅級銆?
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
    mix(_control->IsSimulate() ? 0x77u : 0u);
    mix((quint64)(quintptr)_control->GetCircuit()->GetSelected());
    return h ? h : 1;
}

// 甯冨眬璧版煡锛氶暅鍍忔棫 DrawElement 鐨勪覆鑱?骞惰仈/鍙跺瓙鎺у埗娴侊紝鍙帹杩涙父鏍囥€佷骇鍑?cell锛?
// 涓嶈惤绗斻€俢y 涓?*缁濆**瀛楃琛岋紙鍚〃澶翠綅绉伙級锛屼笌钀界瑪璧风偣鍚屼竴鍙ｅ緞 鈥斺€?钀界瑪濮旀墭
// 缁樺埗鏃?cell 鐨?(cx, cy) 灏辨槸鏃ц蛋鏌ュ湪璇ュ彾澶勭殑娓告爣鍊笺€?
// 涓茶仈寰幆閲岀殑 m_feedLaneBase/tallChar 绨胯涓?DrawElement/CountHeightOfElement
// 鐨勪覆鑱斿惊鐜€愬彞鍚屾簮锛氬苟鑱旓紙鍠傚吇锛夎縼绉诲悗 laneBase 鐨勫簭鍒楀喅瀹氳溅閬撳彲鍗犲尯锛屼笉澶嶅埢
// 浼氱敾閿欒銆?
void DrawWidget::LayoutWalkElement(int which, void *elem, int *cx, int *cy, LdRungLayout &L)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        int tallChar = 0;
        for(int i = 0; i < s->count; i++) {
            // 杞﹂亾鍒嗛厤鍩虹嚎锛堜笌 DrawElement 鐨勪覆鑱斿惊鐜悓婧愶級锛氬墠缂€鍏勫紵鍗犳帀鐨勫瓧绗?
            // 琛屼箣涓嬫墠鏄笅涓€涓杺鍏诲苟鑱旇溅閬撶殑鍙崰鍖?
            m_feedLaneBase = qMax(0, tallChar - (LdmPosHeight() - INSN_PIN_PITCH));
            LayoutWalkElement(s->contents[i].which, s->contents[i].d.any, cx, cy, L);
            if(L.bailed) return;
            m_feedLaneBase = qMax(0, tallChar - (LdmPosHeight() - INSN_PIN_PITCH));
            const int childH = CountHeightOfElement(s->contents[i].which,
                                                    s->contents[i].d.any);
            if(childH*LdmPosHeight() > tallChar) tallChar = childH*LdmPosHeight();
        }
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT && LdLayoutLevel() >= 4) {
        // P5锛氬苟鑱斿鍣?cell 鈥斺€?鍑犱綍鐢?LdBuildBounds 鎺ㄥ嚭锛堝敮涓€鍑哄锛夛紝钀界瑪鏁村潡
        // 濮旀墭 DrawElement锛堝悓涓€鍑芥暟鍚屼竴鍏ュ弬锛屽儚绱犻浂鍥炲綊锛夈€傛敮璺彾涓嶈繘 cell锛?
        // 鍛戒腑/鑳介噺鐧昏浠嶇敱钀界瑪鍘熸牱瀹屾垚銆?
        const int gStart = LogicalColAt(*cx);
        // 杞﹂亾鍒嗛厤鍩虹嚎锛氳蛋鏌ュ埌姝ゅ鐨?m_feedLaneBase 涓庢棫钀界瑪璺緞鍚屾簮锛堜覆鑱斿惊鐜?
        // 姝ヨ繘锛岃涓婇潰鐨?tallChar 绨胯锛夛紱璁拌繘 cell 渚涜惤绗旀湡鎭㈠ 鈥斺€?DrawElement
        // 鐨勫杺鍏诲垎鏀瀹冿紝鑰岃惤绗旀湡娌℃湁涓茶仈寰幆鏇垮畠姝ヨ繘銆?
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
        cell.gx = -1;      // 瀹瑰櫒涓嶈繘鏄剧ず鐭╅樀锛堟敮璺彾鐨勭櫥璁扮敱钀界瑪瀹屾垚锛?
        cell.gy = -1;
        cell.bounds = QRectF(LdmXPadding() + (*cx)*LdmFontWidth(),
                             LdmYPadding() + (*cy)*LdmFontHeight(),
                             cell.advC*LdmFontWidth(),
                             b.hRows*LdmPosHeight()*LdmFontHeight());
        L.cells.push_back(cell);
        ++LdDiagCellsEmitted;
        *cx = ColStart(gStart + b.wCols);
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT || !LdLeafMigratedLevel(which, LdLayoutLevel())) {
        // 鏁寸骇鎵弿锛圧ungFullyMigrated锛夌悊搴斿厛鎶婅繖绫绘尅浣忥紱璧板埌杩欓噷璇存槑涓ゅ鍒ゅ畾
        // 婕傜Щ浜?鈥斺€?淇濆畧鍥為€€鏃ц矾寰勶紝鏈抚涓嶅啀浣跨敤杩欎唤甯冨眬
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
            : cell.boxCols*LdmPosWidth();
        cell.boxRows = InsnBoxRows(which, leaf);
        cell.advC = cell.boxPhysW;
    } else {
        cell.advC = LeafAdvanceChars(which, leaf, *cx);
    }
    *cx += cell.advC;

    // 鍛戒腑/鐭╅樀鍙ｅ緞锛氫笌鏃?DrawLeafBody 灏鹃儴鍚屼竴绠楀紡锛堟寚浠ょ洅鍙栨湯鏍间负閿氾級
    const int cxAfter = *cx;
    cell.gx = (cell.boxRows > 0) ? (cell.boxGxFirst + cell.boxCols - 1)
                                 : LogicalColAt(cxAfter - 1);
    cell.gy = cell.cy/LdmPosHeight();
    if(cell.boxRows > 0) {
        cell.bounds = QRectF(LdmXPadding() + cell.boxStartCx*LdmFontWidth(),
                             LdmYPadding() + cell.cy*LdmFontHeight(),
                             cell.boxPhysW*LdmFontWidth(), cell.boxRows*LdmFontHeight());
    } else {
        cell.bounds = QRectF(LdmXPadding() + (cxAfter - LdmPosWidth())*LdmFontWidth(),
                             LdmYPadding() + cell.cy*LdmFontHeight(),
                             LdmPosWidth()*LdmFontWidth(), LdmFontHeight());
    }
    L.cells.push_back(cell);
    ++LdDiagCellsEmitted;
}

// P3锛氫竴涓绾у湪"褰撳墠杩欎竴鍒?鐨勫竷灞€绾厓 = 閫愭绾ф繁搴︽寚绾?鈯?鍏ㄥ眬閲忥紙LayoutEpoch锛夈€?
// 甯冨眬鍗婄▼锛圔uildRungLayout 鍐欏叆锛変笌鍒ゅ畾锛圧ungLayoutUsable 姣旇緝锛夊叡鐢ㄨ繖涓€涓紡瀛愶細
// 涓€寮忎袱澶勶紝鍐欐灏辨槸"鏀逛簡涓嶉噸寤?锛堥敊鐢ㄦ棫甯冨眬锛夋垨"姘歌繙閲嶅缓"锛堝閲忔敹鐩婂綊闆讹級銆?
static inline quint64 RungEpochOf(quint64 rungFP, quint64 globalEpoch)
{
    return rungFP ^ globalEpoch;
}

// 閲嶅缓涓€绾э細閲忓垪瀹?鈫?甯冨眬璧版煡 鈫?姹囨€伙紙楂樺害/缁堝垪/鍖呭洿鐩掞級銆傝蛋鏌ヨ嚜甯?bailed
// 鍑哄彛锛氭挒瑙佹湭杩佺Щ缁撴瀯鏃舵湰绾у洖閫€鏃ц矾寰勶紙bailed 琚浣忥紝涓嶅啀閲嶅閲嶅缓锛夈€?
void DrawWidget::BuildRungLayout(PainterPtr Hcr, int rungIndex, ElemSubcktSeries *rung,
                                 int topRow)
{
    if((int)m_rungLayouts.size() <= rungIndex)
        m_rungLayouts.resize((size_t)rungIndex + 1);
    LdRungLayout &L = m_rungLayouts[rungIndex];
    L.reset();
    L.rungIndex = rungIndex;
    L.key = rung;
    // P3锛氬竷灞€绾厓 = 鏈绾ф繁搴︽寚绾?鈯?鍏ㄥ眬閲忋€傛敼浜嗘湰姊骇鎵嶉噸寤烘湰姊骇銆?
    EnsureRungFingerprints();
    L.epoch = RungEpochOf(
        (rungIndex >= 0 && rungIndex < (int)m_rungFP.size())
            ? m_rungFP[(size_t)rungIndex] : 0ULL,
        LayoutEpoch());

    // 閲忓锛氬～ m_curCols锛堜笌鏃ц矾寰勫悓涓€鍑芥暟銆佸悓涓€鍓嶇疆鐘舵€?鈥斺€?姝ゅ埢 m_useColTable
    // 浠嶆槸 false锛屼笌鏃ф祦绋?MeasureRungCols 鐨勮皟鐢ㄧ偣涓€鑷达級
    MeasureRungCols(Hcr, rung);
    memcpy(L.curCols, m_curCols, sizeof(L.curCols));

    const bool useSaved = m_useColTable;
    m_useColTable = true;
    int cx = 0;
    int cy = topRow;
    LayoutWalkElement(ELEM_SERIES_SUBCKT, rung, &cx, &cy, L);
    m_useColTable = useSaved;

    L.endCx = cx;
    L.heightRows = CountHeightOfElement(ELEM_SERIES_SUBCKT, rung);

    // ---- P5 绉嶅瓙锛氬寘鍥寸洅琛紙鍐呭鐩?+ 杩?鍑虹偣锛?---
    // 骞惰仈/鍠傚吇鐨勫鍣ㄧ洅涓?in/out 鐐癸紙澶ф嫭鍙烽暱搴?= 棣栨湯鏀?Y 涔嬪樊锛屼笌 CODESYS
    // BoxTreePainter 鍚屼竴鍘熺悊锛夋槸 P5 鐨勬寮忕洰鏍囷紱鏈疆鍏堟妸鏁版嵁妯″瀷涓庨€愮骇姹囨€?
    // 璺戦€氾紝鎹㈣鏃舵秷璐规柟涓嶅姩銆?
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

// 鍒ゅ畾锛氬竷灞€浜х墿杩樿兘涓嶈兘鐢ㄣ€侾3 璧锋寜**閫愭绾?*鍒?鈥斺€?鎸囬拡 + 鏈绾ф繁搴︽寚绾?+
// 鍏ㄥ眬閲忥紝涓夎€呬换涓€鍙樺寲鎵嶉噸寤鸿繖涓€绾э紱鍒殑姊骇缂撳瓨缁х画鍛戒腑銆?
bool DrawWidget::RungLayoutUsable(const LdRungLayout &L, const ElemSubcktSeries *rung,
                                  int rungIndex) const
{
    if(!L.valid || L.key != static_cast<const void *>(rung)) return false;
    const quint64 fp = (rungIndex >= 0 && rungIndex < (int)m_rungFP.size())
                           ? m_rungFP[(size_t)rungIndex] : 0ULL;
    return L.epoch == RungEpochOf(fp, LayoutEpoch());
}

// 鍙跺瓙鐢诲畬鍚庣殑鑳介噺杩斿洖鍊硷紙涓?DrawLeafBody 閫愪竴瀵瑰簲锛氳Е鐐瑰彇鍙嶏紝鍏朵綑鍙栧彾鑷韩锛夈€?
// 钀界瑪鍓嶆寜浜у嚭椤哄簭棰勬帹涓€閬嶏紝鍒嗗眰钀界瑪鏃舵寜 cell 鍙栫敤 鈥斺€?灞傚簭鏀瑰彉鐨勬槸钀界瑪娆″簭锛?
// 涓嶆槸鑳介噺浼犳挱娆″簭銆?
static BOOL LdLeafPowAfter(int which, ElemLeaf *leaf)
{
    if(leaf == nullptr) return FALSEQ;
    if(which == ELEM_CONTACTS) {
        BOOL pw = leaf->poweredAfter;
        if(leaf->d.contacts.negated) pw = !pw;
        return pw;
    }
    return leaf->poweredAfter;
}

// 骞惰仈瀹瑰櫒鐨勮兘閲忚繑鍥炲€硷細浠?*妯″瀷**閫掑綊鎺紙甯冨眬/钀界瑪閮戒笉鍙備笌锛岀函璇绘ā鍨嬫€侊級銆?
// 涓?DrawElement 鐨勫苟鑱斿垎鏀€愪竴瀵瑰簲锛氭櫘閫氬苟鑱?= 浠讳竴鍒嗘敮鏈夌數鍒欒緭鍑烘湁鐢?
//锛堟敮璺嚭鍙?= 涓茶仈鏈垚鍛橈級鈥斺€旀敞鎰忔棫浠ｇ爜鎶婅繖涓?OR 鍖呭湪 `if(IsSimulate())` 閲?
//锛堥潪浠跨湡妯″紡鎭?FALSEQ锛夛紝杩欓噷蹇呴』鍚屽彛寰勶紝鍚﹀垯闈炰豢鐪熶笅瀵规媿鏁寸墖绾紱鍠傚吇 =
// 鏂瑰潡鑷韩鐨勮繑鍥炲€硷紙鏃犱豢鐪熷垽鏂級銆傛ā鍨嬫暟鎹紙poweredAfter锛夌敱浠跨湡/鍒锋柊鍐欏叆锛?
// 棰勬帹鍙仛鎷撴墤鑱氬悎銆傜┖涓茶仈闃插尽鎬ц繑鍥?FALSEQ锛堟棫浠ｇ爜浼氫紶 poweredBefore 鍒濆€硷紝
// 浣嗙┖涓茶仈鍦ㄧ紪杈戝櫒閲屼笉鍙揪锛夈€?
static BOOL LdElemPowAfter(int which, void *elem, bool simulate)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        if(s == nullptr || s->count == 0) return FALSEQ;
        return LdElemPowAfter(s->contents[s->count-1].which,
                              s->contents[s->count-1].d.any, simulate);
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
        if(p == nullptr) return FALSEQ;
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(p, &feedBox, &feedWhich))
            return LdLeafPowAfter(feedWhich, feedBox);
        BOOL any = FALSEQ;
        if(simulate) {
            for(int i = 0; i < p->count; i++)
                if(LdElemPowAfter(p->contents[i].which, p->contents[i].d.any, simulate))
                    any = TRUEQ;
        }
        return any;
    }
    return LdLeafPowAfter(which, static_cast<ElemLeaf *>(elem));
}

static BOOL LdPowAfterCell(const LdCell &cell, bool simulate)
{
    if(cell.which == ELEM_PARALLEL_SUBCKT)
        return LdElemPowAfter(cell.which, cell.parallel, simulate);
    return LdLeafPowAfter(cell.which, cell.leaf);
}

void DrawWidget::PaintRungLayout(PainterPtr Hcr, int rungIndex)
{
    LdRungLayout &L = m_rungLayouts[rungIndex];
    // 钀界瑪鍓嶆仮澶嶆湰姊骇鍒楀琛紙钀界瑪鏈?DrawLeafBody 鐨勬柟鍧楀垎鏀粛璇?ColStart锛?
    memcpy(m_curCols, L.curCols, sizeof(m_curCols));
    const bool useSaved = m_useColTable;
    const bool paintSaved = m_paintingFromLayout;
    m_useColTable = true;
    m_paintingFromLayout = true;   // P6a锛氱櫥璁板凡鐢?CommitRungMatrix 鎻愪氦锛屾湰瓒熶笉鍐欑煩闃?
    auto plc = _control->GetProg();
    const size_t n = L.cells.size();
    m_pwScratch.resize(n);
    const bool simNow = _control->IsSimulate();
    BOOL pw = plc->rungPowered[rungIndex];
    for(size_t i = 0; i < n; i++) {
        m_pwScratch[i] = pw;
        pw = LdPowAfterCell(L.cells[i], simNow);
    }
    // 涓夐亶鍒嗗眰锛圥4锛夛細Below 鈫?Cell 鈫?Above銆傚綋鍓嶆壒娆″叏鍦?Cell 灞傦紝涓庢棫钀界瑪
    // 娆″簭绛変环锛汸5 鏀剁紪骞惰仈鍚庡鎺ョ珫绾胯惤 Below銆佽楗?閿氱偣钀?Above銆?
    for(int layer = 0; layer < LD_LAYER_COUNT; layer++) {
        for(size_t i = 0; i < n; i++) {
            const LdCell &cell = L.cells[i];
            if((int)cell.layer != layer) continue;
            PaintCell(Hcr, cell, m_pwScratch[i]);
        }
    }
    // F6: parallel eval chips ride the Above pass of this rung only when
    // online - they are pure overlay, absent from layout and registries.
    if(simNow || _control->IsMonitor())
        DrawParallelEvalChips(Hcr, L, m_pwScratch);
    m_useColTable = useSaved;
    m_paintingFromLayout = paintSaved;
}

// 鍗?cell 钀界瑪锛氭棫 DrawElement 鍙跺瓙鍒嗘敮鐨勫師鏍峰鍒伙紙搴曡壊/甯告€佺瑪 鈫?閫変腑楂樹寒鍒ゅ畾
// 鈫?DrawLeaf锛夈€傜粯鍒舵湰浣撳叏閮ㄥ鎵樻棦鏈夊嚱鏁?鈥斺€?杩欐槸"闆跺洖褰?鐨勫簳姘旓細鍚屼竴涓嚱鏁般€?
// 鍚屼竴缁勫叆鍙傘€侾6a 璧锋樉绀虹煩闃典笉鍐嶇敱钀界瑪浜у嚭锛堢櫥璁拌蛋 CommitRungMatrix锛夛紝璧扮嚎/
// 鑺墖/琛ㄥご绛夌櫥璁拌〃浠嶉殢钀界瑪浜у嚭锛圥6c 鏀剁紪锛夈€?
void DrawWidget::PaintCell(PainterPtr Hcr, const LdCell &cell, BOOL poweredBefore,
                           bool diag)
{
    if(cell.which == ELEM_PARALLEL_SUBCKT) {
        // P5锛氬苟鑱斿鍣ㄨ惤绗?鈥斺€?鏁村潡濮旀墭 DrawElement锛堝叆鍙ｇ殑搴曡壊/楂樹寒鍒ゅ畾鐢卞畠
        // 鑷繁鍋氾紝涓庢棫璺緞鍚屼竴鍑芥暟锛涙敮璺彾鐨勭櫥璁?鍛戒腑闅忎箣鐓ф棫锛夈€?
        // P6a锛氬鍣?*鍐?*鐨勫彾涓嶆槸 cell锛堝竷灞€鍙负瀹瑰櫒浜т竴鏋?gx=-1 鐨?cell锛?
        // CommitRungMatrix 瑕嗙洊涓嶅埌锛夛紝瀹冧滑鐨勭櫥璁颁粛鐢辫繖娆″鎵樿惤绗旇礋璐?鈥斺€?涓存椂
        // 鍏虫帀"钀界瑪涓嶇櫥璁?鏍囪锛岀敾瀹屾仮澶嶃€?
        const bool paintSaved = m_paintingFromLayout;
        m_paintingFromLayout = false;
        // 鍠傚吇杞﹂亾鍩虹嚎锛氳惤绗旀湡娌℃湁涓茶仈寰幆鏇?DrawElement 姝ヨ繘 m_feedLaneBase锛?
        // 鐢ㄥ竷灞€鏈熻涓嬬殑鍊兼仮澶嶏紙鏅€氬苟鑱斾笉璇诲畠锛屽悓鏍疯缃繚鎸佽涔変竴鑷达級銆?
        m_feedLaneBase = cell.par.laneBase;
        int cx = cell.cx;
        int cy = cell.cy;
        const BOOL after = DrawElement(Hcr, cell.which, cell.parallel, &cx, &cy,
                                       poweredBefore);
        NormText(Hcr);
        if(diag) {
            if(cx - cell.cx != cell.advC)
                LdReportAdvanceMismatch(cell.which, cell.advC, cx - cell.cx);
            if(after != LdPowAfterCell(cell, _control->IsSimulate()))
                LdReportPowMismatch(cell.which);
        }
        m_paintingFromLayout = paintSaved;
        return;
    }
    ElemLeaf *leaf = cell.leaf;
    if(leaf == nullptr) return;
    UiPort::SetBkColorQ(this, Hcr, _control->IsSimulate() ? HighlightColours.simBg
                                                          : HighlightColours.bg);
    NormText(Hcr);
    // 骞界伒棰勮涓嶅弬涓庨珮浜細45% 閫忔槑鐨勮崏绋垮彾涓嶈鐢绘垚"閫変腑"鐨勬牱瀛愶紙鏃ц矾鐩存帴璋?
    // DrawLeaf锛屽ぉ鐒舵病鏈夎繖涓€姝ワ紱鏀硅蛋 PaintCell 鍚庤鏄惧紡璁╀綅锛岃鎰熸墠涓嶅彉锛?
    if(!m_ghostDraw && !_control->IsSimulate() && !HasWireSelection() &&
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
    // 瀵规媿璇婃柇锛氱粯鍒跺嚱鏁拌嚜韬殑鎺ㄨ繘/鑳介噺杩斿洖鍊煎繀椤讳笌甯冨眬鏈熷彛寰勪竴鑷淬€傛紓绉讳簡璇存槑
    // 涓よ竟鏈変竴渚ф敼浜嗘病鏀瑰彟涓€渚?鈥斺€?杩欐鏄?澶氬鐗堥潰蹇呴』鍚屾簮"瑕侀槻鐨勩€?
    if(diag) {
        if(cx - cell.cx != cell.advC)
            LdReportAdvanceMismatch(cell.which, cell.advC, cx - cell.cx);
        if(after != LdPowAfterCell(cell, _control->IsSimulate()))
            LdReportPowMismatch(cell.which);
    }
}

// 瀵规媿澶遍厤鐐瑰悕锛氭瘡绫绘姤涓€娆?stderr锛屽苟璁℃暟锛?-shot 鎺㈤拡 ld_layout_active 璇伙級
void DrawWidget::LdReportAdvanceMismatch(int which, int expect, int actual)
{
    ++LdDiagAdvanceMismatch;
    static bool seen[128] = {false};
    if(which > 0 && which < 128 && !seen[which]) {
        seen[which] = true;
        fprintf(stderr, "ld_layout advance mismatch: which=0x%02x expect=%d actual=%d\n",
                which, expect, actual);
    }
}

void DrawWidget::LdReportPowMismatch(int which)
{
    ++LdDiagPowMismatch;
    static bool seen[128] = {false};
    if(which > 0 && which < 128 && !seen[which]) {
        seen[which] = true;
        fprintf(stderr, "ld_layout powered mismatch: which=0x%02x\n", which);
    }
}

// P6 绉嶅瓙鑷锛氬竷灞€浜у嚭鐨勭櫥璁版牸锛坈ell.gx/gy锛変笌鏄剧ず鐭╅樀蹇呴』鎸囧悜鍚屼竴涓ā鍨嬪彾銆?
// 鎹㈣鍓嶅畠鏄?涓よ竟閮藉湪鍐欍€佺粨璁哄繀椤讳竴鑷?鐨勫鎷嶉挬瀛愶紱P6a 璧疯惤绗斾笉鍐嶅啓鐭╅樀锛堝彧鍓?
// CommitRungMatrix 涓€澶勪骇锛夛紝瀹冮€€鍖栨垚鍥炲綊鍝細鐭╅樀琚埆鐨勮矾寰勬薄鏌撱€佹彁浜ゆ紡鏍兼垨鍐欓敊
// 鏍奸兘浼氬け閰嶃€傛敞閲婅婊￠摵鏁磋锛堥敋鏍煎彟鏈夊彛寰勶級涓嶈繘姝ら」銆?
// P6 鍥炲綊锛?鐐圭嚎闂€€"鐨勭梾鏍癸級锛氭樉绀虹煩闃甸噷涓嶅緱鏈?which 鍦ㄣ€乴eaf 绌?锛堟垨鍙嶈繃鏉ワ級
// 鐨勬畫鏍?鈥斺€?甯冨眬鏀剁缉鍚庝笉鍐嶈鐧昏鐨勬棫鏍煎鏋滄紡娓咃紝鐐瑰嚮璺緞浼氭嬁瀹冨綋鐪熷厓浠堕€変腑銆?
// 杩斿洖娈嬫牸鏁帮紙0 = 骞插噣锛夛紱*cellsOut = 闈炵┖鏍兼€绘暟锛? = 杩樻病鐢昏繃锛屾帰閽堝垽 SKIP锛夈€?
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

// P6c 鍥炲綊锛氱櫥璁拌〃鏉＄洰鎬绘暟锛? 寮犺〃涓€璧锋暟锛夈€傛暣骞呴噸寤哄仛鍑犻亶閮藉繀椤昏惤鍦ㄥ悓涓€涓暟涓?
// 锛堟竻绌?+ 閲嶅缓骞傜瓑锛夛紱鍒嗗箙閲嶇粯鏇翠笉璁歌瀹冨彉闀匡紙閭ｈ稛鍙噸鐢昏鍓尯锛岀櫥璁伴」鏃╅綈浜嗭級銆?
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
            if(cell.which == ELEM_COMMENT) continue;   // 婊￠摵鐧昏锛岄敋鏍煎彟鏈夊彛寰?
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
// P5 鍖呭洿鐩掞紙2026-10-08锛岃 docs/LadderApp缁樺埗绠＄嚎鏀归€犺鍒?鐨?P5 鑺傦級
//
// 瀹瑰櫒鍑犱綍鐢卞瓙鏍戞帹鍑猴紙CODESYS Formation/BoxTreePainter 鍚屽師鐞嗭級锛氬苟鑱斿潡瀹介珮銆?
// 鍠傚吇杞﹂亾琛屽垎閰嶅湪 LdBuildBounds 涓€瓒熼€掑綊绠楀畾銆傚畠鏄?涓夊鐗堥潰蹇呴』鍚屾簮"锛堟湰鏂囦欢
// 澶撮儴鑷敞锛夎惤鍦颁负鍗曚竴鍑哄鐨勮浇浣擄細
//   鈶?瀵规媿锛欳ountWidthOfElement / CountHeightOfElement 鐨勫苟鑱斿叆鍙ｆ嬁瀹冪殑缁撹
//      涓庢棫绠楀紡瀵圭収锛圠D_BOUNDS=1 榛樿寮€锛涘け閰?鈫?璁℃暟 + 姣忕被涓€娆?stderr锛夛紱
//   鈶?钀界瑪鍙ｅ緞锛氬苟鑱?cell锛堝竷灞€璧版煡浜х墿锛夋惡甯﹀畠鐨勭粨璁猴紝钀界瑪鏈熶笉鍐嶉噸绠椼€?
// 杞﹂亾琛屽垎閰嶏紙鍘?DrawElement 钀界瑪寰幆涓?CountHeightOfElement 鍚勪竴浠姐€佹敞閲婅姹?
// "涓よ竟绠楁硶蹇呴』涓€鑷?锛夋彁鐐间负 LdAllocFeedLanes 鈥斺€?鍞竴鍑哄銆?
//=============================================================================

// FedPinRow 鐨勬浣撳湪涓嬮潰锛堝钩琛屼簬 CountWidthOfElement 涔嬪墠锛夛紱鏈潡鍏堝０鏄庯細
static int FedPinRow(const QList<QPair<QString, QString>> &ins,
                     const ElemFeedPin *pins, int pinsN, int k);

// 瀵规媿閲嶅叆鎶戝埗锛歀dBuildBounds 鍐呴儴浼氳蛋 CountHeightOfElement锛堣吙鍐呭楂樺害锛夛紝
// 鍚庤€呭張鎸傜潃瀵规媿閽╁瓙 鈥斺€?鎶戝埗鍚庡彧鍦ㄦ渶澶栧眰瀵规媿涓€娆★紙缁撹瑕嗙洊鏁存５瀛愭爲锛夈€?
static int s_boundsCheckDepth = 0;

// 鍠傚吇杞﹂亾琛屽垎閰嶏紙鍞竴鍑哄锛孭5 鎻愮偧锛夛細
//   杈撳叆锛氬苟鑱?p锛堟敮璺?= contents[0..count-2]锛屾湯鎴愬憳 = 鍠傚吇鏂瑰潡锛夈€佸杺鍏诲紩鑴氳〃
//         锛坧ins/pinsN = 妯″瀷缁撴瀯锛屼笌 ins 寮曡剼琛岃〃锛夈€佹柟鍧楄鏁帮紙InsnBoxRows
//         缁撴灉锛?1 瑙嗕负 1锛夈€佽溅閬撳熀绾?laneBase銆?
//   杈撳嚭锛氭瘡鑵胯溅閬撹 laneRow[16]锛堝紩鑴氳 <1 鐨勮吙淇濈暀寮曡剼琛屽€笺€佷笉鍗犺溅閬?鈥斺€?
//         钀界瑪鎸?<1 璺宠繃鏀剁嚎锛夈€佸紩鑴氳 pinRow[16]銆佸弬涓庡垎閰嶇殑鑵挎暟銆佸甫楂?charH
//         锛堝惈鏂瑰潡琛岋紝瀛楃琛屽彛寰勶紱count 瓒?16 鐨勮吙涓嶅崰甯︼紝涓庢棫浠ｇ爜鍚岋級銆?
//   m_feedLaneBase 濂戠害涓庢棫浠ｇ爜鐩稿悓锛氳吙鍐呭鑷垚涓€涓绌洪棿锛堥噺鍐呭楂樺害鍓嶇疆 0銆?
//   閲忓畬鎭㈠ laneBase锛夈€?
void DrawWidget::LdAllocFeedLanes(ElemSubcktParallel *p, const ElemFeedPin *pins, int pinsN,
                                  const QList<QPair<QString, QString>> &ins,
                                  int boxRows, int laneBase, int laneRow[16],
                                  int pinRow[16], int *laneCountOut, int *charHOut)
{
    int maxRow = 0;
    for(int k = 0; k < p->count - 1; k++) {
        const int r = FedPinRow(ins, pins, pinsN, k);
        if(r > maxRow) maxRow = r;
    }
    if(boxRows < 1) boxRows = 1;
    if(maxRow + 1 > boxRows) boxRows = maxRow + 1;

    int bandNextC = qMax(laneBase, 0);
    int charH = boxRows*LdmPosHeight();
    int count = 0;
    for(int k = 0; k < 16; k++) { laneRow[k] = -1; pinRow[k] = -1; }
    for(int k = 0; k < p->count - 1 && k < 16; k++) {
        const int pr = FedPinRow(ins, pins, pinsN, k);
        pinRow[k] = pr;
        laneRow[k] = pr;    // 寮曡剼琛?<1锛堣兘閲忚鍠傜殑锛変繚鐣欏紩鑴氳鍊硷紝鏀剁嚎寰幆鎸?<1 璺宠繃
        count = k + 1;
        if(pr < 1) continue;
        const int lane = qMax(pr, (bandNextC + INSN_PIN_PITCH - 1) / INSN_PIN_PITCH);
        laneRow[k] = lane;
        m_feedLaneBase = 0;   // 鑵垮唴瀹硅嚜鎴愪竴涓绌洪棿锛堝甫椤讹紳瀹冪殑鑳介噺琛岋級
        const int contentH = CountHeightOfElement(p->contents[k].which,
                                                  p->contents[k].d.any);
        m_feedLaneBase = laneBase;
        const int bandEnd = lane*INSN_PIN_PITCH + contentH*LdmPosHeight();
        if(bandEnd > charH) charH = bandEnd;
        bandNextC = bandEnd - (LdmPosHeight() - INSN_PIN_PITCH);
    }
    if(laneCountOut) *laneCountOut = count;
    if(charHOut) *charHOut = charH;
}

// P5 鐙珛绗簩绠楋細涓€瓒熼€掑綊鍚屾椂浜у嚭瀹斤紙鍒楀彛寰勶級/楂橈紙POS_HEIGHT 琛屽彛寰勶級/甯﹂珮
// 锛堝瓧绗﹁鍙ｅ緞锛変笌鍠傚吇杞﹂亾缁撹銆傚埢鎰忎笉澶嶇敤 CountWidth/CountHeight 鐨勫苟鑱斿垎鏀?
// 锛堝鎷嶈姹備袱绠楃嫭绔嬶紱澶嶇敤浼氶噸鍏ワ級锛涘彾瀛愬搴﹁蛋 CountWidthOfElement 鐨勫彾瀛愬垎鏀?
// 锛堟棤瀵规媿閽╁瓙锛屽畨鍏級銆?
// 鍓綔鐢細涓?CountHeightOfElement 鐩稿悓 鈥斺€?涓茶仈寰幆鎺ㄨ繘 m_feedLaneBase锛堝杺鍏?
// 杞﹂亾鍩虹嚎锛夈€傚鎷嶈皟鐢ㄦ柟鎸夊悇鑷绾︿繚瀛?鎭㈠锛圕ountWidth 渚ф仮澶嶈繘鍏ュ€硷紝
// CountHeight 渚ф仮澶嶆棫绠楁硶缁堝€硷紝浠ユ棫璺緞琛屼负涓哄噯锛夈€?LdBounds DrawWidget::LdBuildBounds(int which, void *elem, int soFar)
{
    LdBounds b;
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        int total = 0, maxH = 0, tallChar = 0;
        for(int i = 0; i < s->count; i++) {
            // 杞﹂亾鍒嗛厤鍩虹嚎锛堜笌 CountHeightOfElement 鐨勪覆鑱斿惊鐜悓婧愶級
            m_feedLaneBase = qMax(0, tallChar - (LdmPosHeight() - INSN_PIN_PITCH));
            const LdBounds kb = LdBuildBounds(s->contents[i].which,
                                              s->contents[i].d.any, total + soFar);
            total += kb.wCols;
            if(kb.hRows > maxH) maxH = kb.hRows;
            if(kb.hRows*LdmPosHeight() > tallChar) tallChar = kb.hRows*LdmPosHeight();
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
            // ---- 鍠傚吇锛氬 = 鏂瑰潡鍙崇紭 - soFar锛涢珮 = 杞﹂亾甯︼紙鍚柟鍧楄锛?---
            const int legCol = FEED_LEG_COL;
            int maxBranchW = 0;
            b.branchN = qMin(p->count - 1, 16);
            for(int i = 0; i < p->count - 1; i++) {
                const int w = CountWidthOfElement(p->contents[i].which,
                                                  p->contents[i].d.any, legCol);
                if(i < 16) b.branchW[i] = w;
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
            b.hRows = (b.hChar + LdmPosHeight() - 1) / LdmPosHeight();
            return b;
        }
        // ---- 鏅€氬苟鑱旓細瀹?= max(鏀矾)锛涢珮 = sum(鏀矾)锛堜竴瓒熼€掑綊鍚屾椂寰楋紝
        //      鍓綔鐢ㄥ簭鍒椾笌 CountHeightOfElement 鐨勫苟鑱斿垎鏀竴鑷达級----
        int max = 0, total = 0;
        for(int i = 0; i < p->count; i++) {
            const LdBounds kb = LdBuildBounds(p->contents[i].which,
                                              p->contents[i].d.any, soFar);
            if(kb.wCols > max) max = kb.wCols;
            total += kb.hRows;
        }
        b.wCols = max;
        b.hRows = total;
        b.hChar = total*LdmPosHeight();
        return b;
    }
    // 鍙跺瓙锛堝惈鎸囦护鐩掞級
    b.wCols = CountWidthOfElement(which, elem, soFar);
    const int rows = InsnBoxRows(which, static_cast<ElemLeaf *>(elem));
    b.hRows = (rows > 0) ? rows : 1;
    b.hChar = b.hRows*LdmPosHeight();
    return b;
}

// P5 鍙岀畻瀵规媿澶遍厤鐐瑰悕锛氳鏁?+ 姣忕被鍨嬩竴娆?stderr锛?-shot 鎺㈤拡 ld_layout_active 璇伙級
void DrawWidget::LdReportBoundsMismatch(int which, const char *what, int expect, int actual)
{
    ++LdDiagBoundsMismatch;
    static unsigned seenMask = 0;
    const unsigned bit = ((unsigned)which < 32u) ? (1u << (unsigned)which) : 0u;
    if(bit != 0u && (seenMask & bit) == 0u) {
        seenMask |= bit;
        fprintf(stderr, "ld_bounds mismatch: which=0x%02x %s old=%d bounds=%d\n",
                which, what, expect, actual);
    }
}


// 閫昏緫鍒?鈫?鍐呭鍍忕礌鏍肩煩褰紙琛岄珮鍥哄畾 LdmPosHeight() 涓瓧绗﹁锛?
QRect DrawWidget::CellRectPx(int gx, int gy) const
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    const int left = cir ? cir->CellLeftPx(gx, gy)
                         : LdmXPadding() + gx*LdmPosWidth()*LdmFontWidth();
    const int w = cir ? cir->CellWidthPx(gx, gy) : LdmPosWidth()*LdmFontWidth();
    return QRect(left, LdmYPadding() + gy*LdmPosHeight()*LdmFontHeight(),
                 w, LdmPosHeight()*LdmFontHeight());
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
    ClearSpot();   // 鎻掑叆鐐规爣璁?鉀?涓庢嫋鍔ㄥ悓鐢熷懡鍛ㄦ湡
    // G1: the wire drag is the only gesture that leaves the cross cursor --
    // every path back to "no gesture" funnels through here
    m_gestureCursor = 0;
    ApplyGestureCursor();
}

// 鎷夌嚎钀界偣鍚搁檮鍗婂緞锛堝儚绱狅級锛氬厜鏍囩婧愭绾х殑鎺у埗鐐硅繖涔堣繎灏卞惛杩囧幓銆傚惛闄勫彧鍦?
// 婧愭绾ч噷鎵撅紝鎵€浠ユ媺绾跨殑鎺у埗鐐逛氦浜掑ぉ鐒?缃戞牸涔嬮棿浜掍笉褰卞搷"锛堜笉璺ㄦ绾э級銆?
static const qreal kWireSnapDist = LdmFontHeight() * 0.6;

// 鍏夋爣绂昏兘閲忕嚎瓒呰繃杩欎箞澶氬儚绱犳墠绠?鎸囧埌鏈綋鐨勪笂/涓嬪崐鍖?锛堣€屼笉鏄寚鍦ㄩ偅鏉＄嚎涓婏級锛?
// 鐣欎綔鏃犵鍙锋湰浣擄紙鍔熻兘鍧?鍗犱綅绗︼級澶栫殑閫氱敤绐勫甫闃堝€硷紱鏈夌鍙锋湰浣撶殑 鈻斥柦 鍛戒腑鍖?
// 鐜板湪鐩存帴璐村悎鐢诲嚭鏉ョ殑鑿卞舰锛堣 ProbeSpot锛夛紝涓嶅啀璧拌繖涓窛绂婚槇鍊笺€?constexpr qreal kParallelSpotZoneWide = 14.0;
// 瑙︾偣绔栨潌鐨勫/楂橈紙鍍忕礌锛夛細22 楂?= 涓ぎ閭ｆ灇 鈻斥柦 鑿卞舰鍚堢湅鐨勫崐楂?11 脳2銆?
// ProbeSpot 鐨?鎸囩潃鏈綋"鍒ゅ畾涓?DrawInsertMarkers 鐨勮彵褰㈢粯鍒跺叡鐢ㄨ繖涓€浠藉嚑浣曪紝
// 涓嶅厑璁镐袱澶勫悇鍐欎竴涓暟 鈥斺€?鐢诲湪鍝氨蹇呴』鍛戒腑鍦ㄥ摢銆?constexpr qreal CONTACT_BAR_W = 3.0, CONTACT_BAR_H = 22.0;

//-----------------------------------------------------------------------------
// 鐐规寚浠ょ洅锛氬乏/鍙冲崐鎸?*鐢诲嚭鏉ョ殑妗?*鍒ゅ畾锛屼笉鎸夌櫥璁版牸銆?
// 妗嗗乏缂樹负浜嗙粰妗嗗瀹炲弬鏂瑰潡锛圧S 鐨?X2 涔嬬被锛夎浣嶄細鍙崇Щ鍑犲瓧绗︼紝鐧昏鏍间粛浠庢柟鍧楄捣鐐?
// 璧风畻 鈥斺€?鎸夋牸涓績鍒囷紝妗嗙殑涓€澶у崐閮借惤鍦?鍏跺悗"閭ｄ竴渚э細鐐规宸︽部锛屾彃鍏ュ嵈钀藉埌妗嗗悗闈?
//锛堢敤鎴凤細"鎴戦€夎繖閲岋紝鎻掑叆涓轰粈涔堝湪鍚庨潰"锛夈€傝Е鐐?绾垮湀鐨勭鍙锋濂藉湪鏍间腑澶紝鎸夋牸鍒ゅ氨
// 澶燂紝鎵€浠ュ彧瀵规柟鍧楄蛋杩欐潯銆?
// 杩斿洖 SELECTED_NONE = 涓嶉€傜敤锛堥潪鏂瑰潡 / 妗嗙煩褰㈠彇涓嶅埌锛岃皟鐢ㄦ柟淇濇寔鍘熺姸鎬侊級銆?
//-----------------------------------------------------------------------------
int DrawWidget::BoxClickSide(ElemLeaf *leaf, int which, qreal x)
{
    if(leaf == nullptr || InsnBoxRows(which, leaf) <= 0) return SELECTED_NONE;
    const QRectF f = LeafPixelRect(leaf);
    if(f.isNull() || f.width() <= 0) return SELECTED_NONE;
    return (x < f.center().x()) ? SELECTED_LEFT : SELECTED_RIGHT;
}

// 鐐瑰嚮钀界偣褰掍竴锛氶€変腑椤规槸鎸囦护鐩掓椂锛岀敤妗嗕腑绾块噸绠楁彃鍏ヤ晶锛堝彧鏀瑰乏鍙筹紝骞惰仈鏂逛綅閭ｆ潯璺?
// 鐢?ProbeInsertSpot + ParallelZoneRect 璐熻矗锛夈€傞敋鏍肩敤鐐瑰嚮鎵€鍦ㄦ牸鍗冲彲锛歋electElement
// 涔嬪悗 WhatCanWeDo鈥?AddLeafWorker 鍙寜 Selected + selectedState 鍒ゃ€?
//-----------------------------------------------------------------------------
void DrawWidget::NormalizeBoxClickSide(const QPoint &at)
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    if(cir == nullptr) return;
    int gx = -1, gy = -1;
    PosToGrid(at, &gx, &gy);
    if(gx < 0 || gy < 0) return;
    ElemLeaf *sel = cir->GetSelected();
    if(sel == nullptr) return;
    const int side = BoxClickSide(sel, cir->GetDisplayMatrixWhich()[gx][gy], at.x());
    if(side == SELECTED_LEFT || side == SELECTED_RIGHT)
        cir->SelectElement(gx, gy, side);
}

//-----------------------------------------------------------------------------
// CODESYS 寮忔彃鍏ョ偣鎺㈡祴锛堝厓浠舵湰浣撴嫋鍔ㄨ惤鍦扮敤锛夛細鍛戒腑鍏冧欢涓庢柟浣嶏紙鈼囨彃鍓?鈻㈡彃鍚?
// 鈻斥柦骞惰仈锛夌敱 Circuit 鐨勫嚑浣曟帰娴嬬粰鍑猴紝鑳戒笉鑳芥彃鐢遍椄闂紙CanInsertAtSpot锛夊洖绛斻€?
// 鎮仠婧愬厓浠惰嚜宸辨椂鎸?娌℃湁鎻掑叆鐐?澶勭悊锛堜笉鑳芥彃鍒拌嚜宸辫韩涓婏級锛岄€€鍥炶惤鏍奸瑙堛€?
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
    if(RungHeaderAt(contentPos, nullptr) >= 0) return;   // 琛ㄥご涓嶅睘浜庣綉缁滀綋
    int gx = 0, gy = 0;
    PosToGrid(contentPos, &gx, &gy);
    if(gx < 0 || gy < 0) return;
    ElemLeaf *target = nullptr;
    int state = SELECTED_NONE;
    int agx = -1, agy = -1;
    if(!cir->ProbeInsertSpot(gx, gy, contentPos.x(), &target, &state, &agx, &agy)) return;
    if(target == nullptr || target == m_moveLeaf) return;
    // 娉ㄩ噴/鍗犱綅绗︿笉鏄?鑳芥寚缁欎汉鐪嬬殑鍏冧欢"锛堜笌 ConnectableLeafAt 鍚屽彛寰勶級锛氫笉褰撴彃鍏ョ偣
    if(cir->ConnectableLeafAt(agx, agy) != target) return;
    // 鍠傚吇鏀矾鐨勫彾"鐢诲湪寮曡剼琛屻€佺櫥璁板湪 rung 琛?锛堣 FeedLeg 璇存槑锛夛紝鎸夌櫥璁版牸鍙嶆煡鐨?
    // 閭ｅ鎺㈡祴鍦?*鑵垮熬**锛堟渶鍚庝竴涓彾鍒版柟鍧椾箣闂撮偅娈电┖褰擄級浠€涔堥兘鍛戒腑涓嶄簡锛屽彧鑳介€€鍒?
    // 鏂瑰潡鏈韩涓婄粰 LEFT 鈥斺€?鑰?鎻掑埌鏂瑰潡鍓嶉潰"钀藉湴鏃舵棤澶勫彲鏀撅紙鐢ㄦ埛锛?鎴戝湪杩欓噷鎻掑叆涓€涓?
    // RS 鍗翠笉琛岋紝浣嗘槸 CodeSys 鏄彲浠ョ殑"锛夈€侰ODESYS 閲岄偅涓€涓嬪氨鏄?*鎻掑埌杩欐潯寮曡剼鏀矾
    // 涓?*锛氭寜鐢诲嚭鏉ョ殑鑵匡紙m_feedLegs锛夋敼閿氬埌杩欐潯鑵跨殑鍙讹紝鏂逛綅鐓у厜鏍囧湪瀹冨乏/鍙筹紱
    // 钀藉湴璧扮殑鏄悓涓€鏉￠€氳矾锛堚棁鈻?钀藉湴锛漇electElement(m_spotAnchorGx鈥? m_spotState)
    // 鍐?ProcessMenu锛夛紝棰勮涓庤惤鍦板ぉ鐒朵竴鑷淬€?
    if(state == SELECTED_NONE ||
       (state == SELECTED_LEFT && target != nullptr &&
        InsnBoxRows(cir->GetDisplayMatrixWhich()[agx][agy], target) > 0))
    {
        // 涓庣偣閫夐偅鏉¤矾鍚屼竴涓?helper锛團eedLegAt锛夛細鍛戒腑鏍煎凡鍚?鑵垮熬鈫掓缂?閭ｆ鏀剁嚎锛?
        // 鏂逛綅鎸?*绗﹀彿鏈綋**涓績鍒ゅ乏鍙筹紙涓?CursorFollowSample 鍚屽紡锛夆€斺€?棰勮涓庤惤鍦般€?
        // 鐐归€変笌鎷栨斁浜庢槸鍚屼竴濂楀嚑浣曪紝涓嶅啀鍚勭畻涓€浠姐€?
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
            // 鏀归敋鍚庢寜閫変腑閿氱偣閲嶉獙涓€娆★紙钀藉湴灏辨槸鐓?m_spotAnchorGx/Gy 閫変腑鐨勶級
            if(cir->ConnectableLeafAt(agx, agy) != target) return;
        }
    }
    m_spotTarget = target;
    m_spotAnchorGx = agx;
    m_spotAnchorGy = agy;
    m_spotState = state;
    // CODESYS 寮?鎸囩潃鏈綋锛濈粰骞惰仈鏂逛綅"锛氬厜鏍囧帇鍦ㄦ湰浣撲笂锛堟í鍚戣惤鍦?ParallelZoneRect
    // 鍐?= 鐢诲嚭鏉ョ殑閭ｆ灇鑿卞舰鎵€鍦ㄧ殑閭ｄ竴甯︼級鏃讹紝鎸夊畠鍦ㄨ兘閲忕嚎涓?涓嬫敼鎴愪笂/涓嬪苟鑱旀柟浣嶃€?
    // 涓嶈繖涔堟敼鐨勮瘽锛屽厜鏍囬偅涓€鐐硅惤鍦?*鐩爣鑷繁鐨勬牸閲?*锛孭robeInsertSpot 鍙細缁?
    // LEFT/RIGHT 鈥斺€?涓ぎ閭ｅ 鈻斥柦 鎸囧摢閮戒笉浜紙鐢ㄦ埛锛?涔熶笉鍙樼豢鑹?锛夈€傝创鍦ㄦ湰浣撳乏鍙?
    // 涓や晶鐨勭獎甯︿粛鏄覆鑱旀柟浣嶏紝姝ｅソ瀵瑰簲鐢诲湪閭ｉ噷鐨?鈼?鈻€?
    if(m_spotState == SELECTED_LEFT || m_spotState == SELECTED_RIGHT) {
        // 鏂瑰潡鎸夋涓嚎绾犳宸﹀彸渚э紙鎸夋牸鍒や細鎶婃鐨勫ぇ鍗婂垝鍒?鍏跺悗"锛岃 BoxClickSide锛?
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
            // 鑳介噺绾匡紳鐩爣棣栬閭ｆ潯绾匡紙涓?DrawInsertMarkers 鍚屽紡锛?
            const qreal lineY = cellR.top() + (LdmPosHeight()/2)*LdmFontHeight()
                                - LdmFontHeight()/4;
            const qreal dy = contentPos.y() - lineY;
            if(symR.isNull()) {
                // 鏃犵鍙锋湰浣擄紙鍔熻兘鍧?鍗犱綅绗︼級锛氬甫瀛愰€€鍥炴牸瀛愪腑蹇冪獎甯︼紝瑕佹眰
                // **鏄庢樉**鍋忎笂/鍋忎笅锛?4px锛夋墠璁ゅ苟鑱?鈥斺€?鏍煎瓙涓績绂昏兘閲忕嚎鍙湁
                // 12px锛岄槇鍊肩粰灏忎簡浼氭妸"钀藉湪鏍煎瓙涓ぎ"鐨勪覆鑱旀彃鍏ュ垽鎴愬苟鑱?                //锛?-shot 鐨勬嫋鏀炬帰閽堝氨鏄収鏍煎瓙涓績钀界殑锛夈€?
                if(dy <= -kParallelSpotZoneWide) m_spotState = SELECTED_ABOVE;
                else if(dy >= kParallelSpotZoneWide) m_spotState = SELECTED_BELOW;
            } else {
                // 鏈夌鍙锋湰浣擄紙瑙︾偣绔栨潌/绾垮湀寮э級锛氣柍鈻?鐨勫懡涓尯灏辨槸鐢诲嚭鏉ョ殑閭ｆ灇
                // 涓ぎ鑿卞舰鏈韩锛圖rawInsertMarkers锛氫袱鏉′笁瑙掑叡搴曡竟锛屽崐楂?鍗婂锛?                // 绔栨潌鍗婇珮锛夆€斺€?"鐢诲湪鍝懡涓湪鍝?锛屼笌 CODESYS 鐨?U/D 鏂瑰潡鍚屼竴鍙?                // 寰勩€傝彵褰箣澶栫殑鏈綋涓ぎ鐣欑粰 G5 鐨?Inside锛堟浛鎹級鍒ゅ畾锛涜繖閲屼笉
                // 鍐嶇敤涓€涓?绂昏兘閲忕嚎 6px 灏辩炕闈?鐨勭獎甯﹀幓鎶紝鍚﹀垯"鏍煎瓙涓績"
                //锛堣兘閲忕嚎涓嬫柟 12px锛変細琚鍒ゆ垚 鈻斤紝鍚屾帓骞惰仈涓€琚嫆灏辨妸钀藉湪鍏冧欢
                // 韬笂鐨勫厓浠舵嫋鍔ㄦ墦鎴?绂佽惤"锛?-shot 鐨?g1/g5 鎺㈤拡鐜板満锛夈€?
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
    // the band where neither 鈻?(above) nor 鈻?(below) claims the cursor --
    // the L->R->U->D->Inside priority leaves Inside for exactly this spot.
    // Our cell is 136px wide (CODESYS's is about square), so the square only
    // takes the middle third: 鈼団枹 keep the sides, 鈻斥柦 the vertical zones.
    // Element drags only: a toolbox/variable-list ghost keeps its established
    // "insert a new element here" reading (a variable dropped on a contact
    // must not silently eat that contact's operand).
    if((m_spotState == SELECTED_LEFT || m_spotState == SELECTED_RIGHT) &&
       m_moveLeaf != nullptr && target != nullptr && m_moveWhich > 0 &&
       SameReplaceFamily(m_moveWhich, cir->GetDisplayMatrixWhich()[agx][agy]))
    {
        const QRectF symR = SymbolRectOf(target);
        const QRectF bodyR = symR.isNull() ? ParallelZoneRect(target) : symR;
        const QRectF cellR = LeafPixelRect(target);
        if(!bodyR.isNull() && !cellR.isNull() &&
           contentPos.x() >= bodyR.left() && contentPos.x() <= bodyR.right()) {
            const qreal lineY = cellR.top() + (LdmPosHeight()/2)*LdmFontHeight()
                                - LdmFontHeight()/4;
            const qreal half = LdmPosHeight()*LdmFontHeight()/2.0 - 1.0;   // inflate -1
            // Same square as CODESYS's Pos.Inside on both axes. The 鈻斥柦 diamond
            // (|dy| <= 11 around the wire) is claimed first, so the ring
            // 11 < |dy| <= 23 is what Inside actually receives -- a drop on
            // the cell centre (12px below the wire) lands exactly there.
            if(qAbs(contentPos.x() - cellR.center().x()) <= half &&
               qAbs(contentPos.y() - lineY) <= half)
                m_spotState = SELECTED_INSIDE;
        }
    }
    // 闂搁棬缁欑殑鏄?灏嗚鎻掕繘鍘荤殑绫诲瀷"锛氬厓浠舵湰浣撴嫋鍔紳婧愬厓浠剁殑绫诲瀷锛坢_moveWhich锛夛紝
    // 宸ュ叿绠?鍙橀噺琛ㄦ嫋鏀撅紳骞界伒鍙剁殑绫诲瀷锛坢_ghostWhich锛?
    const int which = m_moveLeaf != nullptr ? m_moveWhich : m_ghostWhich;
    if(m_moveLeaf != nullptr && (m_spotState == SELECTED_ABOVE ||
                                 m_spotState == SELECTED_BELOW)) {
        // 鍏冧欢鎷栧姩钀藉埌涓?涓嬪苟鑱旇吙锛氳惤鍦拌蛋 DragMoveToParallel锛岀害鏉熸瘮闂搁棬鏇村叿浣?
        // 锛圵ireConnectProbe锛氫笉涓庢簮鍚屽涓€鏉℃樉绀鸿銆佷笖鎼畬婧愭绾т笉鑳界┖锛夛紝
        // 鎸夊畠鍒ゆ墠涓庤惤鍦颁竴鑷淬€傚厓浠舵湰浣撴嫋鍔ㄦ槸鍏佽璺ㄦ绾х殑锛堟妸涓€涓厓浠朵粠鍒殑缃戠粶
        // 鎷栧埌鐩爣涓?涓嬫柟褰撳苟鑱旀敮璺級锛屾晠 allowCrossRung=TRUEQ锛汣trl 澶嶅埗涓嶅姩婧愶紝
        // keepSrc 璺熺潃 copy 璧般€?
        m_spotValid = cir->WireConnectProbe(m_moveLeaf, target, TRUEQ,
            copy ? TRUEQ : FALSEQ) == Circuit::WIRE_OK;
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
// 鏌愬厓浠剁殑鍍忕礌澶栨帴妗嗭紙鏄剧ず鐭╅樀閲屽畠鍗犵殑鎵€鏈夋牸鐨勫鍖咃紝鍐呭鍧愭爣锛夈€傛彃鍏ョ偣鏍囪
// 涓庢嫋鍔ㄥ紩瀵肩嚎閮芥寜瀹冨畾浣嶏紱鍏冧欢娌＄櫥璁帮紙鎶樺彔缃戠粶/骞界伒/瓒婄晫锛夋椂杩斿洖绌虹煩褰€?
//-----------------------------------------------------------------------------
QRectF DrawWidget::LeafPixelRect(ElemLeaf *leaf) const
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    if(leaf == nullptr || cir == nullptr) return QRectF();
    // 鍠傚吇鑵跨殑鍙讹細鐧昏鏍煎彧鏄?*鎶婃墜**锛堟挒涓婁富绾垮厓浠舵椂钀藉湪琛屽熬绌虹櫧閲岋紝瑙?FeedLeg锛夛紝
    // 鐢诲嚭鏉ョ殑浣嶇疆鍦ㄥ紩鑴氳涓?鈥斺€?鎻掑叆鏍囪/钀芥牸棰勮鎸夌敾鍑烘潵鐨勭鍙疯蛋锛屼笌鍛戒腑
    //锛團eedLegAt锛夊悓婧愩€?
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
    const qreal cellH = LdmPosHeight()*LdmFontHeight();
    // 鍙彉鍒楀锛氭牸宸?鍙崇紭鎸夋绾х殑鍒楄〃鎹㈢畻锛堥《灞傛柟鍧楁敹绐勫悗鍚庣户鍏冧欢鐗╃悊宸︾Щ锛?
    const qreal leftPx = cir->CellLeftPx(minGx, minGy);
    const qreal spanPx = cir->CellLeftPx(maxGx + 1, minGy) - leftPx;
    QRectF r(leftPx, LdmYPadding() + minGy*cellH, spanPx, (maxGy - minGy + 1)*cellH);
    // 鎸囦护鐩掓寜鍐呭鏀跺鍚庯紝鐧昏鏍煎鎺ユ锛圛nsnBoxCols脳POS_WIDTH锛屽惈妗嗗
    // 瀹炲弬/鍊兼柟鍧椾笌鍚庣户閬胯鐨勯鐣欙級姣旂敾鍑烘潵鐨勬瀹?鈥斺€?鎻掑叆鏍囪/鎷栧姩寮曞绾?
    // 瑕佽创**鐢诲嚭鏉ョ殑**妗嗙紭锛屼笉鑳芥诞鍦ㄩ鐣欒鍑虹殑绌哄綋閲屻€傜洅瀹界畻寮忎笌
    // DrawInsnBox 鍚屾簮鍏辩敤锛圛nsnBoxContentC锛夛紱妗嗗鏄犲皠/鍊兼柟鍧楀啀璁?
    // 0.55 鍒楄蛋绾?+ 26px 鏂瑰潡瀹斤紙闀垮悕鏂瑰潡鐣ヨ秺鐣岋紝鏍囪宸嚑鍍忕礌鍙劅浣嗕笉
    // 璇锛夈€傚乏缂樻部鐢ㄧ櫥璁板乏缂橈紙瀹炲弬閫氶亾璁╀綅鏄覆鏌撴粴瀛橈紝姝ゅ鍙栨湭璁╀綅
    // 鐨勭敾缂橈紝鍋忓樊鍑犲儚绱狅級銆?
    auto *self = const_cast<DrawWidget *>(this);   // 瑙勬牸鏌ヨ鏄函璇?
    int which = 0;
    auto &dmw = cir->GetDisplayMatrixWhich();
    for(int i = minGx; i <= maxGx && which == 0; i++)
        for(int j = minGy; j <= maxGy; j++)
            if(dmw[i][j] != 0) { which = dmw[i][j]; break; }
    // 椤跺眰鏂瑰潡宸叉寜鍐呭鏀剁獎锛堢墿鐞嗗 < 鐧昏瀹斤級鏃剁櫥璁版牸鏈韩灏辨槸鐢诲嚭鏉ョ殑妗嗗锛?
    // 涓嶅啀鏀讹細涓嬮潰鐨勭畻寮忎笉鍚宸︾紭璁╀綅锛屾敹鍑烘潵浼氭瘮鐪熷疄妗嗙紭鏇撮潬宸︺€?
    const int regCols = self->InsnBoxCols(which, leaf);
    const bool compacted = regCols > 0 &&
        spanPx < regCols*LdmPosWidth()*LdmFontWidth() - 0.5;
    if(which != 0 && regCols > 0 && !compacted) {
        QString type, instance;
        QList<QPair<QString, QString>> ins, outs;
        if(self->InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) {
            qreal rightC = cir->ColPhysChar(minGx, minGy) + 1.0
                         + self->InsnBoxContentC(which, leaf) + 1.0;
            for(int k = 0; k < outs.size(); k++)
                if(!outs[k].second.isEmpty()) {
                    rightC += 0.55 + 26.0/LdmFontWidth();   // 妗嗗鏄犲皠/鍊兼柟鍧?
                    break;
                }
            r.setRight(LdmXPadding() + rightC*LdmFontWidth() + LdmFontWidth()/2);
        }
    }
    return r;
}

// 钀界偣鍚搁檮鏍硷細鈼?鐩爣鏍兼湰韬紙鏂板厓浠堕《鏇垮畠鐨勪綅缃€佺洰鏍囧彸绉伙級銆佲枹=鐩爣鍙崇紭鍙充晶
// 閭ｄ竴鏍笺€佲柍鈻?鐩爣閿氭牸鐨勪笂/涓嬮偦鏍硷紙骞惰仈鑵跨殑浣嶇疆锛?
QRect DrawWidget::SpotCellRect() const
{
    if(m_spotTarget == nullptr || m_spotState == SELECTED_NONE) return QRect();
    // 棰勮鏍兼亽涓烘爣鍑嗕竴鏍煎锛堟柊鍏冧欢钀借繘鐨勯偅涓€鏍硷級锛屽乏缂樻寜鍙彉鍒楀琛ㄦ崲绠?
    const QRect anchorCell = CellRectPx(m_spotAnchorGx, m_spotAnchorGy);
    const qreal cellW = LdmPosWidth()*LdmFontWidth(), cellH = LdmPosHeight()*LdmFontHeight();
    qreal x = anchorCell.left();
    qreal y = LdmYPadding() + m_spotAnchorGy*cellH;
    const QRectF r = LeafPixelRect(m_spotTarget);
    if(!r.isNull()) {
        // 鍠傚吇鑵跨殑鍙剁敾鍦ㄥ紩鑴氳涓娿€佺櫥璁版牸鍙兘鍙槸琛屽熬鐨勬妸鎵嬶紙瑙?FeedLeg锛夛細鏁存牸
        // 棰勮/骞界伒鎸?*鐢诲嚭鏉ョ殑**浣嶇疆鎽嗭紝鍚﹀垯浼氬亸鍒颁笂闈㈤偅鏉?rung 琛屽幓
        const bool leg = (FeedLegOf(m_spotTarget) != nullptr);
        if(leg) y = r.center().y() - cellH/2;
        switch(m_spotState) {
        case SELECTED_RIGHT: x = r.right(); break;
        case SELECTED_ABOVE: y = r.top() - cellH; break;
        case SELECTED_BELOW: y = r.bottom(); break;
        case SELECTED_LEFT: if(leg) x = r.left() - cellW; break;
        default: break;   // 鈼囷細鐩爣鏍兼湰韬?
        }
    }
    return QRect(qRound(x), qRound(y), qRound(cellW), qRound(cellH));
}

//-----------------------------------------------------------------------------
// 瑙嗗彛杈圭紭鑷姩婊氬姩锛圕ODESYS 寮忥級锛氭嫋鏀?鎷栧姩鎶婃寚閽堝仠鍦ㄦ粴鍔ㄥ尯杈圭紭 40px 甯﹀唴
// 灏辨寜娣卞叆绋嬪害鎸佺画婊氬睆锛屽嚭甯﹀嵆鍋溿€備簨浠跺潗鏍囧瓨 widget 鍍忕礌锛坢_autoScrollPos锛夛紱
// 妗嗛€?鎷夌嚎鎵嬪娍鐨勯敋鐐瑰瓨鐨勬槸鍐呭鍧愭爣锛屾粴鍔ㄤ笉浼氭壈鍔ㄥ畠浠€?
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
    const int band = 40, maxStep = 22;   // 甯?40px锛涙瘡 tick(25ms) 鏈€澶?22px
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
    // ---- 涓敭锛氬钩绉荤敾甯冿紙CODESYS 涓敭鎷栧姩婊氬姩锛?---
    if(event->button() == Qt::MiddleButton) {
        m_panning = true;
        m_panLast = event->pos();
        setCursor(Qt::ClosedHandCursor);
        event->accept();
        return;
    }
    if(event->button() == Qt::LeftButton && !_control->IsSimulate() &&
       !_control->IsMonitor()) {
        const QPoint p0 = ToContent(event->pos());
        // ---- F2/F3: extensible-input UI (add "+" / fold / row select) ----
        for(const ExtraUiHit &h : m_extraUi) {
            if(!h.r.contains(QPointF(p0))) continue;
            if(h.kind == 1) {
                m_extraSelBox = nullptr; m_extraSelIdx = -1;
                _control->BoxAddExtraInputAt(h.box);
                repaint();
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
            const int r = RungAtPoint(p0);
            if(r == m_branchRung) {
                int sgx = -1, sgy = -1, dgx = -1, dgy = -1;
                PosToGrid(m_branchAnchor.toPoint(), &sgx, &sgy);
                PosToGrid(p0, &dgx, &dgy);
                m_branchArm = false;
                ClearWireSelection();
                if(sgx >= 0 && dgx >= 0)
                    _control->WireConnect(sgx, sgy, dgx, dgy, true, false);
                repaint();
                event->accept();
                return;
            }
        }
    }
    if(event->button() == Qt::LeftButton && !_control->IsSimulate()) {
        const QPoint p = ToContent(event->pos());   // 缂╂斁鎹㈢畻锛氫簨浠舵槸瑙嗗彛鍍忕礌
        // 姣忔鎸変笅閮芥槸涓€杞柊鎵嬪娍锛氫笂涓€杞殑鍊欓€?杩涜涓姸鎬佸叏閮ㄦ敹宸?
        m_feedPinPress = false;
        m_rungPressRung = -1;
        ResetWireDrag();
        ApplyGestureCursor();
        m_wireCurPx = p;
        // 琛ㄥご閭ｄ竴鏍间笉灞炰簬浠讳綍缃戠粶浣擄細鎸夊湪瀹冧笂闈笉璇ヨ捣鎷夌嚎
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
        } else if(p.x() >= 0 && p.x() < LdmXPadding() && !_control->IsMonitor()) {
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
        if(m_wirePressPos.x() >= LdmXPadding() && !_control->IsMonitor() &&
           GrabFeedPinPiece(QPointF(m_wirePressPos)))
            m_wirePressPos = QPoint(-1, -1);
        // 鎸変綇鍏冧欢鏈綋锛氭帶鍒剁偣绔嬪埢鍑虹幇锛圕ODESYS 鍙傝€冨浘"鎸変綇鍏冧欢鎵嶄細鍑虹幇鎺у埗鐐?锛?
        // 涓嶅繀绛夋嫋鍔ㄩ槇鍊硷級銆傛寜鍦ㄥ绾夸笂锛堝惈绌胯繃鍏冧欢鏍肩殑绾匡紒锛変篃涓嶇疆浣嶁€斺€旂嚎/鍏冧欢
        // 浜掓枼锛涙墜鍔垮畾鍨嬫垨鏉炬墜鏃舵竻闄わ紙mouseMoveEvent / mouseReleaseEvent锛?
        m_pressOnElem = false;
        if(m_wirePressPos.x() >= LdmXPadding() && !_control->IsMonitor()) {
            int gx = -1, gy = -1;
            PosToGrid(m_wirePressPos, &gx, &gy);
            Circuit *cir = _control->GetCircuit();
            if(cir != nullptr && gx >= 0 && gy >= 0 &&
               !WirePressHitAt(gx, gy, QPointF(m_wirePressPos))) {
                // 鍠傚吇鏀矾鐨勫彾鐢诲湪寮曡剼琛屼笂锛堢櫥璁拌鍦ㄥ畠涓婃柟锛夛細鎸夊畠**鐢诲嚭鏉ョ殑**
                // 绗﹀彿鏈綋涔熺畻鎸変綇鍏冧欢锛屼笌鎸夌櫥璁版牸鐨勮矾寰勫悓涓€鍙ｅ緞锛堣 m_feedLegs锛?
                BOOL onLegGlyph = FALSEQ;
                ElemLeaf *legLeaf = nullptr;
                const bool onLeg = FeedLegAt(QPointF(m_wirePressPos), &legLeaf,
                                             nullptr, nullptr, &onLegGlyph) &&
                                   onLegGlyph;
                if(cir->ConnectableLeafAt(gx, gy) != nullptr || onLeg) {
                    m_pressOnElem = true;
                    UpdateHoverState(m_wirePressPos, true);   // 姊骇/鍛戒腑鐘舵€侀殢涔嬪埛鏂?
                }
            }
        }
    }
}

void DrawWidget::mouseMoveEvent(QMouseEvent* event)
{
    const QPoint evPos = ToContent(event->pos());   // 缂╂斁鎹㈢畻锛氫簨浠舵槸瑙嗗彛鍍忕礌
    // ---- 涓敭骞崇Щ杩涜涓細婊氬姩鏉″弽鍚戣窡闅忥紙鍐呭闅忔墜璧帮級----
    if(m_panning && (event->buttons() & Qt::MiddleButton)) {
        QScrollArea* sa = _control->GetScrollArea();
        if(sa != nullptr) {
            const QPoint d = event->pos() - m_panLast;
            m_panLast = event->pos();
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
        // 鏃犳寜閿Щ鍔紳鎮诞锛氬厜鏍囧鐨勮繛鎺ョ偣鑿卞舰闅忎箣鍒锋柊锛堟渶杩戜竴鏋氬彉缁匡級锛?
        // 鍛戒腑琚渷鐣ュ彿鎴柇鐨勬枃鏈氨寮瑰嚭瀹屾暣鍐呭
        UpdateHoverState(evPos, true);
        QString tip;
        if(TipAt(evPos, &tip))
            QToolTip::showText(event->globalPosition().toPoint(), tip, this);
        else
            QToolTip::hideText();
        // 鏀惧ぇ闀滃紑鐫€锛氶暅澶磋窡闅忓厜鏍囷紙绾鐩栧眰锛屽唴瀹规病鍙橈級
        if(m_magnifier)
            QWidget::repaint();
        return;
    }
    if(_control->IsSimulate()) return;

    // 鎸変綇鎷栧姩锛堟閫?鎷夌嚎/绉诲姩鍏冧欢鎵嬪娍锛夛細璁板綍鎸囬拡浣嶇疆渚涜竟缂樿嚜鍔ㄦ粴鍔?
    m_autoScrollPos = event->pos();
    EnsureAutoScroll(true);

    if(m_rubberActive) {
        m_rubberCur = evPos;
        // G1: rubber band = no gesture cursor (CODESYS keeps the arrow while
        // marquee-selecting)
        m_gestureCursor = 0;
        ApplyGestureCursor();
        // 妗嗛€夌煩褰㈠睘浜?鏄撳彉瑕嗙洊灞?锛氬唴瀹规病鍙橈紝鐩存帴閲嶇粯绐楀彛鍗冲彲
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
        // 鍊欓€夊紩鑴?鎷栧奖灞炴槗鍙樿鐩栧眰锛氬唴瀹规病鍙橈紝鐩存帴閲嶇粯绐楀彛鍗冲彲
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
        if((evPos - m_wirePressPos).manhattanLength() < 12) return;
        // ---- 鎸変笅璧风偣鍐冲畾鎵嬪娍锛圕ODESYS 寮忥級锛氭寜鍦ㄥ厓浠舵湰浣撲笂锛濈Щ鍔?澶嶅埗璇ュ厓浠讹紱
        // 鎸夊湪瀵肩嚎/杩炴帴鐐逛笂锛濇媺绾匡紱鍏朵綑锛堝惈 Shift锛夛紳妗嗛€夈€傚垽鎹敤鎸変笅澶勭殑浣嶇疆锛?
        // 鎷栧姩涓ā鍨嬩笉鍙橈紝鎵€浠ヨ繖鏃跺€欏啀鍒や笌鎸変笅鏃剁瓑浠枫€?
        // 琛ㄥご/缃戞牸澶栵紙鎸変笅鐨勯偅涓€鍒诲凡璁版垚 -1锛変笉璧锋墜鍔匡紝Shift 浠嶅彲璧锋閫夈€?
        if(m_wirePressPos.x() < 0 && !(event->modifiers() & Qt::ShiftModifier))
            return;
        int sgx = -1, sgy = -1;
        if(!(event->modifiers() & Qt::ShiftModifier)) {
            PosToGrid(m_wirePressPos, &sgx, &sgy);
            // 鍍忕礌绾т簰鏂ワ細鎸夊湪鐢诲嚭鏉ョ殑璧扮嚎涓婏紙瑙︾偣/绾垮湀绗﹀彿鏈綋闄ゅ锛夛紳鎷夌嚎锛?
            // 鎸夊湪鍏冧欢鏈綋涓婏紳绉诲姩/澶嶅埗锛涗袱鑰呭悓鏃跺懡涓椂绾夸紭鍏堚€斺€旂嚎鏄敤鎴风洿鎺ユ嫋鐨?
            // 涓滆タ锛岃€屽厓浠舵牸閲岀殑绾挎鍓嶆牴鏈偣涓嶄腑锛堟湰杞慨澶嶏級銆?
            const bool pressOnWire = (sgx >= 0 && sgy >= 0)
                && WirePressHitAt(sgx, sgy, QPointF(m_wirePressPos));
            ElemLeaf *press = (sgx >= 0 && sgy >= 0)
                ? _control->GetCircuit()->ConnectableLeafAt(sgx, sgy) : nullptr;
            if(press == nullptr) {
                // 鍠傚吇鏀矾鐨勫彾鐢诲湪寮曡剼琛屼笂锛堢櫥璁拌鍦ㄥ畠涓婃柟锛夛細鎸変綇瀹?*鐢诲嚭鏉ョ殑**
                // 绗﹀彿鏈綋锛濇寜浣忓厓浠讹紝閿氭牸鏀圭敤瀹冪殑鐧昏鏍?鈥斺€?鏀矾閲岀殑鍏冧欢涓嶈鎼
                // 锛堜笅闈㈢殑 AnchorInFeedParallel 灏卞湴鎸囪矾锛夛紝鑵垮唴涓茶仈鐨勫彾鎵嶈蛋鎷栧姩锛?                // 閭ｆ椂婧愭牸蹇呴』鏄櫥璁版牸锛屼笉鑳芥槸鍍忕礌鍙嶆煡鍑烘潵鐨勯偦琛屻€?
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
                // 鍠傚吇骞惰仈鐨勬垚鍛樹篃鍏佽鎼锛圕ODESYS 鍚屾锛氭敮璺Е鐐规寜浣忓氨鑳芥嫋璧帮紝
                // 鐢ㄦ埛锛?CodeSys 鏄彲浠ユ嫋鍔ㄧ殑"锛夈€傝惤鍦拌蛋鐨勬槸"鍒犻櫎 + 鎻掑叆"锛岃€屽垹闄?                // 閭ｄ竴姝ヤ細鎶婅寮曡剼鐨?$wf 杩樺師鎴愬疄鍙傘€佹妸鍙墿涓€鏉¤吙鐨勫苟鑱斿鍥炰覆鑱?                //锛堣 DeleteOneSelected 鈫?UnfeedPinForRemovedLeg锛夛紝鎵€浠ユ嫋璧颁笉浼?                // 鐣欎笅鎮┖鐨勫杺鍏讳綅銆傛嫋鍥炲師澶勶紳涓嶅姩锛圖ragMoveSelectedElementAt 鐨?                // "鎷栧洖鑷韩"锛夛紱鎷栧埌鍠傚吇骞惰仈鐨勬垚鍛樿韩涓婏紳棰勮 鉀?涓嶈惤鍦帮紙鎻掑叆闂搁棬
                // 宸插湪 WhatCanWeDoFromCursorAndTopology 閲屽榻?AddLeaf 鐨勬嫤鎴級銆?                // 鍏冧欢鏈綋鎷栧姩锛氱Щ鍔?澶嶅埗锛堣惤鐐圭敱鎻掑叆鐐规帰娴嬪畾浣嶏紱Ctrl=澶嶅埗锛?
                m_moveDrag = true;
                m_moveLeaf = press;   // 鍙€熺敤锛氭簮鍏冧欢浠嶅湪绋嬪簭閲?
                m_moveWhich = _control->GetCircuit()->GetDisplayMatrixWhich()[sgx][sgy];
                m_moveSrcGx = sgx;
                m_moveSrcGy = sgy;
                ProbeSpot(m_wirePressPos, (event->modifiers() & Qt::ControlModifier) != 0);
                m_gestureCursor = m_cursorBad ? 3 : 2;   // G1: SizeAll / forbidden
                ApplyGestureCursor();
                UpdateGestureTip(event->globalPosition().toPoint());
            } else if(pressOnWire) {
                // 浠庡绾?杩炴帴鐐硅捣鎷栵細鎷夌嚎鍙兘杩欎箞璧锋墜锛堝厓浠堕偅鏉″叆鍙ｅ凡骞跺叆鏈綋鎷栧姩锛夈€?                // 璧风偣锛濊閫変腑璧扮嚎娈电殑涓偣锛?浠庣嚎鐨勪腑蹇冪偣鎷夊嚭"锛孋ODESYS 瑙傛劅锛涗笌鎸夊湪
                // 娈典笂鍝釜鍍忕礌鏃犲叧锛屼笉鍐嶄粠浠绘剰鎸夌偣璧锋墜锛夈€傛簮姊骇鐢辨寜鐐瑰畾锛屾帶鍒剁偣鍙?                // 鏄剧ず/鍚搁檮杩欎竴姊骇 鈫?缃戞牸涔嬮棿浜掍笉褰卞搷銆佷笉璺ㄦ绾с€?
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
                    // 璧锋墜鎷夌嚎鍚庢挙鎺夌嚎閫変腑楂樹寒锛堣摑甯︼級锛氫竴娆″彧鐣欎竴鏉?褰撳墠鎿嶄綔"
                    // 鐨勮瑙夆€斺€旀媺绾块瑙堣嚜宸辨槸涓昏锛屽簳涓嬬殑璧扮嚎鍐嶄寒钃濅細鍜岄瑙堢嚎
                    // 绯婂湪涓€璧凤紙鐢ㄦ埛锛?鎷夌嚎涓嶅簲璇ュ拰绾垮钩琛岋紝鐪嬩笉娓?锛夈€?
                    ClearWireSelection();
                    m_gestureCursor = 1;   // G1: pulling a wire = cross
                    ApplyGestureCursor();
                    UpdateGestureTip(event->globalPosition().toPoint());
                }
            }
        }
        // 鎵嬪娍瀹氬瀷锛氭寜浣忓厓浠舵爣蹇椾氦鍥炵粰鍏蜂綋鎵嬪娍锛堟嫋鍔ㄤ腑鎺у埗鐐圭敱 m_moveDrag 绠★紝
        // 鎷夌嚎/妗嗛€変笉鍐嶉渶瑕?鎸変綇鍗冲嚭"鐨勯偅绉嶆帶鍒剁偣锛?
        m_pressOnElem = false;
        if(!m_moveDrag && !m_wireDragging) {
            // 鍏朵綑钀界偣锛圫hift / 绌虹櫧鏍?/ 姊骇闂寸┖闅欙級锛氭閫夈€係hift 鍒ゅ畾鎺掑湪"缃戞牸澶?
            // 瀹堝崼涔嬪墠鐨勭悊鐢变笌浠庡墠涓€鑷达細鎸夊湪琛ㄥご涓婁篃璇ヨ兘璧锋閫夈€?
            m_rubberActive = true;
            m_rubberOrigin = m_wirePressPos;
            m_rubberCur = evPos;
            ClearWireSelection();
            QWidget::repaint();
            return;
        }
    }

    if(m_moveDrag) {
        // 鍏冧欢鎷栧姩锛氭帰娴嬫彃鍏ョ偣锛堚棁鎻掑墠/鈻㈡彃鍚?鈻斥柦骞跺埌涓?涓嬫敮璺級锛屾湁鏁堬紳鏍囪瀹炲績
        // 缁裤€佹棤鏁堬紳鍏夋爣澶?鉀旓紱娌″懡涓厓浠舵墠閫€鍥?钀芥牸"棰勮锛堣櫄绾挎牸 + 鍘熶欢骞界伒锛?
        m_wireCurPx = evPos;
        int gx, gy;
        PosToGrid(evPos, &gx, &gy);
        m_wireCurGx = gx;
        m_wireCurGy = gy;
        // 宸︿晶鏍忥紙x < X_PADDING锛夛細涓嶆槸"钀芥牸"锛岃€屾槸"鏂板缓缃戠粶"钀界偣锛圕ODESYS 鍙傝€?
        // 鍥撅級鈥斺€斿湪绂诲厜鏍囨渶杩戠殑缃戠粶鍒嗙晫澶勭敾涓€瀵?鈬┾嚙锛屾澗鎵嬪氨鍦ㄩ偅閲屾彃鍏ユ柊缃戠粶銆?
        // 缃戞牸鍖虹殑 gx=0 涓?PosToGrid 鐨勬埅鏂粨鏋滈噸鍙狅紝鍒ゅ畾蹇呴』鏄惧紡鐢?x < LdmXPadding()
        if(evPos.x() >= 0 && evPos.x() < LdmXPadding()) {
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
        UpdateHoverState(evPos, true);   // 杩炴帴鐐硅彵褰㈠湪鍏冧欢鎷栧姩涓収鐢伙紙鎴浘 4锛?
        // G1/G9: SizeAll while dragging; forbidden when the probed target
        // refused the drop (ProbeSpot leaves m_cursorBad set for exactly that)
        m_gestureCursor = m_cursorBad ? 3 : 2;
        ApplyGestureCursor();
        UpdateGestureTip(event->globalPosition().toPoint());
        // 绉诲姩棰勮灞?鏄撳彉瑕嗙洊灞?锛氬唴瀹规病鍙橈紝鐩存帴閲嶇粯绐楀彛鍗冲彲
        QWidget::repaint();
        return;
    }

    m_wireCurPx = evPos;
    // 钀界偣鍚搁檮锛氬厜鏍囬潬杩戞簮姊骇鐨勬帶鍒剁偣灏卞惛鍒伴偅鏋氭帶鍒剁偣锛堢敾瀹炲績缁匡級銆傛帶鍒剁偣鍙粠
    // 婧愭绾ч噰闆?鈫?涓嶈法姊骇锛涙湁鏁堟€т笌钀藉湴閮戒互鍚搁檮鍚庣殑钀界偣涓哄噯锛岃瑙?钀藉湴涓€鑷淬€?
    QPointF cp;
    m_wireDstSnap = (m_wireSrcRung >= 0) &&
        SnapToConnectionPoint(m_wireSrcRung, QPointF(evPos), kWireSnapDist, &cp);
    m_wireDstPt = m_wireDstSnap ? cp : QPointF(evPos);
    // 鎷夌嚎鎷栧姩涓笉鍐嶇敾鎺у埗鐐癸紙鍚搁檮浠嶇敓鏁堬紝鍙槸涓嶇偣浜彵褰級锛氭帶鍒剁偣灞炰簬"鎸変綇/
    // 鎷栧姩鍏冧欢"鐨勬墜鍔垮弽棣堬紝鎷夌嚎鏈夎嚜宸辩殑鎶樼嚎棰勮锛屼袱鑰呬簰鏂ュ厤寰楁姠鐢婚潰銆?
    int gx, gy;
    PosToGrid(m_wireDstPt.toPoint(), &gx, &gy);
    m_wireCurGx = gx;
    m_wireCurGy = gy;
    ElemLeaf *probeSrc = m_wireWireMode ? m_wireRungLeaf : m_wireSrc;
    ElemLeaf *dst = _control->GetCircuit()->ConnectableLeafAt(gx, gy);
    if(dst) {
        // 棰勮鍒ゆ嵁涓庤惤鍦板悓鍙ｅ緞锛氱嚎璧锋墜鐢ㄥ鍙ｅ緞锛堝悓鎺?澶嶆帴鐐硅惤鐐癸紳鍦ㄨ鍏冧欢鏃?
        // 鎷夊嚭骞惰仈瑙︾偣鏀矾锛夛紝鍏冧欢璧锋墜浠嶆槸绐勫彛寰勶紙鍚屾帓鎷掔粷锛?
        m_wireValid = _control->GetCircuit()->WireConnectProbe(probeSrc, dst,
                            FALSEQ, FALSEQ,
                            m_wireWireMode ? TRUEQ : FALSEQ) == Circuit::WIRE_OK;
    } else {
        // 绌虹櫧鏍硷細鍚屽垪鏈夐敋鐐癸紙鎴栨暣鍒楃┖鐧斤級涓斿悓姊骇鍗冲彲鎷栧嚭鏂版敮璺?
        ElemLeaf *anchor = nullptr;
        BOOL above = FALSEQ;
        m_wireValid = _control->GetCircuit()->WireAnchorForCell(
            probeSrc, gx, gy, &anchor, &above) == Circuit::WIRE_OK;
    }
    // G1/G9: pulling a wire = cross cursor; a landing the model would refuse
    // = forbidden (the 鉀?that DrawWirePreview paints stays as the in-canvas
    // mark; the cursor is the system-level echo of the same verdict).
    m_wireCurBad = !m_wireValid;
    m_gestureCursor = m_wireCurBad ? 3 : 1;
    ApplyGestureCursor();
    UpdateGestureTip(event->globalPosition().toPoint());
    // 鎷夌嚎棰勮灞炰簬"鏄撳彉瑕嗙洊灞?锛氬唴瀹规病鍙橈紝鐩存帴閲嶇粯绐楀彛鍗冲彲锛堢紦鍐蹭粛鐒舵湁鏁堬級锛?
    // 鎷栧姩鏃朵笉蹇呮寜绋嬪簭瑙勬ā閲嶇敾鍐呭
    QWidget::repaint();
}

//-----------------------------------------------------------------------------
// 鎷栧姩寮曞鎶樼嚎锛圕ODESYS 寮忥級锛氱珫鐩村嚭鍙?鈫?妯涓浆 鈫?绔栫洿鎶佃揪锛圴-H-V锛夈€?
// 璧风偣/缁堢偣閮借惤鍦ㄨ蛋绾夸笂锛岃嫢鍏堟í鍚庣珫锛圚-V-H锛夛紝璧锋墜閭ｄ竴娈典細涓庢簮璧扮嚎**鍚岀嚎
// 閲嶅彔**鈥斺€旀嫋鐫€鐪嬬潃灏辨槸"棰勮绾垮拰鍘熺嚎骞宠/閲嶅悎锛屽垎涓嶅嚭鍝潯鏄柊鎷夌殑"銆俈-H-V
// 浠庣嚎涓婂瀭鐩寸寮€銆佹í娈佃蛋鍦ㄤ袱鏉¤蛋绾夸箣闂寸殑绌虹櫧甯﹂噷锛屾嫄鍚戜竴鐪煎彲杈ㄣ€?
// 鍚屾帓鎷栧姩锛坰y鈮坱y锛屾í娈垫棤澶勫彲鍘伙級鏃舵妸妯涓嬫姌鍗婃牸锛岀敾鎴?U 褰㈢粫寮€銆?
// 绾夸綋涓ゅ眰锛氭祬鑹插琛?+ 娣辫壊鑺嚎锛屼笌鏃㈡湁璧扮嚎浜ゅ弶/璐磋繎鏃朵篃鏈夊姣旀弿杈广€?
//-----------------------------------------------------------------------------
static void DrawOrthoLeader(PainterPtr Hcr, qreal sx, qreal sy, qreal tx, qreal ty)
{
    const qreal midY = (qAbs(sy - ty) < 1.0)
        ? sy + (LdmPosHeight()*LdmFontHeight())/2.0      // 鍚屾帓锛氫笅鎶樺崐鏍煎啀鍥炴潵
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

// 鏃犳晥钀界偣鏍囪锛圕ODESYS 鐨?鉀旓級锛氬厜鏍囧绾㈠湀 + 鏂滄潬銆傛媺绾?鍏冧欢鎷栧姩/宸ュ叿绠辨嫋鏀?
// 涓夊鍏辩敤鍚屼竴涓敾娉曘€?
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
    // CODESYS 鐨勬媺绾块瑙堬細娣辩伆瀹炵嚎鎶樼嚎銆傝捣鐐癸紳琚€変腑璧扮嚎娈电殑涓偣锛堣捣鎵嬪皬鏂瑰潡
    // 灏辩敾鍦ㄨ繖閲岋紝涓嶉殢鎸夌偣鍦ㄦ涓婄殑浣嶇疆婕傜Щ锛夛紱缁堢偣鍦ㄦ簮姊骇鎺у埗鐐归檮杩戞椂鍚搁檮鍒?
    // 閭ｆ灇鎺у埗鐐广€傝惤鐐规棤鏁堢敱鍏夋爣澶勭殑 鉀?琛ㄨ揪锛堜笉鍐嶆寜鏈夋晥/鏃犳晥鍒嗙豢绾級銆?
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
// 姗＄毊绛嬫閫夛細鐭╁舰锛堝唴瀹瑰潗鏍囷紝宸茶鑼冨寲锛変笌铏氱嚎棰勮銆傞瑙堝睘浜庢槗鍙樿鐩栧眰锛?
// 涓嶈繘绂诲睆缂撳啿锛屼笌鎷夌嚎棰勮鍚屽眰缁樺埗銆?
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
// 妗嗛€夎惤鍦帮細鎵弿鏄剧ず鐭╅樀锛屽彇涓庣煩褰㈢浉浜ょ殑鐧昏鏍兼墍灞炲彾鍏冪礌锛堝幓閲嶏紝鎸夊乏鈫掑彸銆?
// 涓娾啋涓嬮『搴忥級锛屼氦缁?Circuit 鎴愪负"涓婚€変腑 + 澶氶€夐泦"銆傜┖鐧藉崰浣嶆牸涓嶅弬涓庛€?
// 浠跨湡鎬佷笌**鐩戣鎬?*閮戒笉钀藉湴锛欳ODESYS 鐨勫湪绾跨洃瑙嗘槸鍙鐨勶紝鑰屾閫変骇鍑虹殑澶氶€夐泦
// 浼氳鍚庣画 Del/鎷栧姩澶嶇敤 鈥斺€?鐩戣鎬佷笅鑻ユ斁琛岋紝妗嗛€夊氨鑳芥妸鍏冧欢鍙樻垚"鍙鍒犻櫎鐨勭洰鏍?銆?
// 鍒ゆ嵁瑕佷笌鍚屾枃浠跺叾浣欏叆鍙ｏ紙drop/dragMove/閿帶绛夛級涓€鑷达紝鎴愬鍒?IsSimulate+IsMonitor銆?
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
                if(which == ELEM_PLACEHOLDER) continue;  // 绌虹櫧鏍间笉鍙備笌妗嗛€?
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
// 鐧昏涓€鏉＄敾鍑烘潵鐨勬按骞宠蛋绾匡紙DrawLine/DrawLineF 鐨勬í绾垮垎鏀皟鐢級
//-----------------------------------------------------------------------------
void DrawWidget::NoteWireSpan(qreal yPx, qreal x0, qreal x1)
{
    if(x1 - x0 < 1.0) return;
    m_wireSpans.push_back({yPx, qMin(x0, x1), qMax(x0, x1), m_spanOwner, nullptr, -1});
}

// 鎸囦护鐩掍綅杈撳叆鐨勫紩鑴氬紩绾匡細鍚屼竴寮犺蛋绾垮懡涓〃锛堢偣閫?楂樹寒璧板悓涓€鏉￠€氳矾锛夛紝浣嗚涓?
// 褰掑睘鐩掍笌寮曡剼琛?鈥斺€?"閫変腑寮曠嚎 鈫?鎻掑叆瑙︾偣"鎹鎶婅 BOOL 褰㈠弬鍙樻垚鍠傚吇鏀矾銆?
// owner 鐣欑┖锛欴el 钀藉湪寮曠嚎涓婁笉璇ュ垹鍏冧欢锛屼篃涓嶈琚綋鎴?鍙垹鐨勬敮璺绾?銆?
void DrawWidget::NotePinWire(qreal yPx, qreal x0, qreal x1, ElemLeaf *box, int row)
{
    if(box == nullptr || row < 0) return;
    if(qAbs(x1 - x0) < 1.0) return;
    m_wireSpans.push_back({yPx, qMin(x0, x1), qMax(x0, x1), nullptr, box, row});
}

BOOL DrawWidget::PinWireAt(const QPointF &p, ElemLeaf **box, int *row) const
{
    const qreal tol = LdmFontHeight()/2.0;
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

// 鐐瑰姛鑳藉潡鐨勫疄鍙傛柟鍧楋紙X1/X2 閭ｄ釜灏忔柟鍧楋級= 鐐瑰畠閭ｆ牴寮曡剼寮曠嚎锛欳ODESYS 閲屽氨鏄?
// "閫変腑寮曡剼涓婄殑绾匡紝鍐嶅姞瑙︾偣"銆傚彇寮曠嚎涓偣鍋氬彇鏍风偣锛屼氦缁欏悓涓€濂楄蛋绾块珮浜€?
void DrawWidget::SelectPinWireByBox(ElemLeaf *box, int row)
{
    if(box == nullptr || row < 0) return;
    for(const auto &s : m_wireSpans) {
        if(s.pinRow != row || s.pinBox != box) continue;
        m_wireSelPos = QPointF((s.x0 + s.x1)/2.0, s.y);
        m_wireSelActive = true;
        m_pinSelBox = box;
        m_pinSelRow = row;
        // 鎻掑叆閿氱偣锛堝厜鏍囷級璺熷埌寮曡剼寮曠嚎涓婏細鐐瑰疄鍙傛柟鍧?寮曠嚎锛?鍦ㄨ繖涓?
BOOL
        // 褰㈠弬澶勫仛鎻掑叆"锛屽厜鏍囦笁瑙掍笉鑳借繕鍋滃湪鏃т綅缃?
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

// 绔栫洿璧扮嚎锛堝苟鑱斿鎺?鍠傚吇绾跨殑绔栨锛夛細鍚屼竴濂楃櫥璁帮紝鍙槸杞翠簰鎹?
void DrawWidget::NoteWireSpanV(qreal xPx, qreal y0, qreal y1)
{
    if(qAbs(y1 - y0) < 1.0) return;
    m_wireSpansV.push_back({xPx, qMin(y0, y1), qMax(y0, y1), m_spanOwner});
}

//-----------------------------------------------------------------------------
// 璧扮嚎娈靛懡涓祴璇曪細鍏堟壘绂?p 鏈€杩戠殑閭ｆ潯鑳介噺绾匡紙鍗婂瓧绗﹀宸唴锛夛紝鍐嶆妸涓庤鐐圭浉鎺?
// 鐨勭嚎娈垫部杞村悜鍚堝苟鎴愭暣娈碉紙鐩告帴鍒ゅ畾鐣?2px 浣欓噺锛屽厓浠剁鍙峰 20+px 鐨勭┖妗ｈ嚜鐒?
// 鏂紑锛夈€傛í绾夸笂娌℃帴涓婂啀鐪嬬珫绾匡紙骞惰仈澶嶆帴鐨勭珫娈碉級锛涜繑鍥炲悎骞跺悗鐨勫儚绱犵煩褰€?
//-----------------------------------------------------------------------------
BOOL DrawWidget::WireSpanAt(const QPointF &p, QRectF *out, bool *outVertical) const
{
    if(outVertical != nullptr) *outVertical = false;
    const qreal tol = LdmFontHeight()/2.0;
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
            // T 鎺ョ偣鎶婅繛閫氱嚎鍒囨垚鑻ュ共"鍙€夋"锛氱嚎娈甸€夋嫨鍙鐩栧厜鏍囨墍鍦ㄧ殑閭ｄ竴娈?
            // 鈥斺€?CODESYS 鐐瑰摢娈甸€夊摢娈碉紙鐢ㄦ埛锛?CodeSys 鏄袱涓€夌嚎锛屾垜浠槸涓€涓?锛夈€?
            // 娈电晫锛濈珫绾跨┛杩囨湰琛岀殑浣嶇疆锛涚珫娈垫湰韬笉鍙備笌鍚堝苟锛屾墍浠ヨ繖閲屾槸绾嚑浣曞垽鏂€?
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
            if(out) *out = QRectF(x0, lineY - LdmFontHeight()/2.0, x1 - x0, LdmFontHeight());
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
    // 绔栨涓嶅垎娈碉細骞惰仈澶嶆帴鐨勭珫绾挎湰韬氨鏄竴娈碉紝娌℃湁"琚í绾跨┛杩?鐨?T 鎺ョ偣鍙垏銆?
    // 锛堢敤鎴锋姤鐨?瑕佸垎涓ゆ"璇寸殑鏄í绾垮湪骞惰仈绔栫嚎浜ゆ眹澶勯偅涓€鍒€锛岃涓婇潰妯嚎鍒嗘敮銆傦級
    if(out) *out = QRectF(lineX - LdmFontHeight()/2.0, y0, LdmFontHeight(), y1 - y0);
    if(outVertical != nullptr) *outVertical = true;
    return TRUEQ;
}

// 鐐瑰嚮澶勯偅娈碉紙鏈悎骞跺墠鐨勫崟鏉＄櫥璁版锛夌殑褰掑睘鍙讹細瀵肩嚎鍒犻櫎鎸夊畠瀹氫綅鏀矾
ElemLeaf *DrawWidget::WireSpanOwnerAt(const QPointF &p) const
{
    const qreal tol = LdmFontHeight()/2.0;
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
        // 杩欐潯绾挎槸"鎸囦护鐩掍綅杈撳叆鐨勫紩鑴氬紩绾?鍚楋紵鏄氨璁颁綇褰掑睘鐩?寮曡剼琛岋紝渚?
        // "鎻掑叆瑙︾偣"鎶婅 BOOL 褰㈠弬鍙樻垚鍠傚吇鏀矾锛堣 event() 鐨?Ctrl+K 鎷︽埅锛?
        ClearPinSelection();
        PinWireAt(p, &m_pinSelBox, &m_pinSelRow);
        // 鎻掑叆閿氱偣锛堝厜鏍囷級璺熷埌閫変腑绾夸笂锛氶€夌嚎锛?鎴戣鍦ㄨ繖娈电嚎涓婂仛鎻掑叆"锛?
        // 鍏夋爣涓夎杩樺仠鍦ㄦ棫浣嶇疆浼氳瀵硷紙鐢ㄦ埛锛?閫夋嫨绾跨殑鏃跺€欙紝鎻掑叆鐐硅繕鏄?
        // 鍘熸潵鐨勪綅缃紝杩欎釜鏄笉瀵圭殑"锛?
        CursorFollowSample(p);
    } else {
        m_wireSelActive = false;
        ClearPinSelection();
    }
}

// 鎶婂厜鏍囷紙锛濇彃鍏ラ敋鐐癸紝鍏冧欢閫変腑鎬侊級鎸埌鍙栨牱鐐规墍鍦ㄦ牸闄勮繎銆傚彇鏍风偣钀藉湪**鍏冧欢
// 鑷繁鐨勬牸**閲屾椂锛堣Е鐐圭殑寮曠嚎銆佹寚浠ょ洅鐨勫紩鑴氬紩绾块兘鐢诲湪鍏冧欢鏍煎唴锛夛紝鎸夌偣鍑诲儚绱?
// 鐩稿鐢诲嚭鏉ョ殑绗﹀彿/妗嗕腑蹇冨畾宸﹀彸渚э細鐐瑰湪宸﹁竟鐨勫紩绾夸笂锛濇彃鍏ョ偣鍦ㄥ厓浠跺墠銆備笉鑳?
// 浜ょ粰 MoveCursorNear 鈥斺€?瀹冨悓鏍兼亽缁?RIGHT锛堝惊鐜厛鏌ュ乏閭绘牸锛夛紝鐐瑰厓浠跺乏寮曠嚎
// 鐨勬彃鍏ラ敋鐐逛細璺冲埌鍏冧欢鍚庨潰锛堢敤鎴凤細"鎴戠偣鍑荤嚎鍚庢彃鍏ョ偣涔熷簲璇ュ湪鍓嶉潰锛屼负浠€涔堣繕
// 鏄湪鏈€鍚?锛夈€傚彇鏍风偣钀藉湪绌虹綉鏍肩殑璧扮嚎濉厖鏍兼椂锛屾墠浜ょ粰 MoveCursorNear 鎸夋樉
// 绀虹煩闃靛氨杩戦敋鍒版渶杩戠殑鍏冧欢锛堝乏绾垮ご缁?RIGHT銆佸彸绾垮ご缁?LEFT锛夆€斺€?鍏夋爣涓夎浜庢槸
// 鐢诲湪閫変腑娈电殑绔ご鍏冧欢涓婏紝鍚庣画"鎻掑叆瑙︾偣"绛夋寜鍏夋爣瀹氫綅鐨勬搷浣滃氨浣滅敤鍦ㄨ繖娈电嚎
// 涓娿€傞€夌嚎鏈熼棿鍏冧欢楂樹寒鐓ф棫璁╀綅锛圖rawLeaf/DrawElement/DrawInsnBox 鐨?
// HasWireSelection 闂ㄦ帶锛夛紝鏁版嵁鎸繃鍘诲彧褰卞搷 DrawInsertCursor 鐨勪笁瑙掍綅缃紱
// 绾块€変腑闅忓悗琚唴瀹逛綔搴熻В闄ゆ椂锛屽厜鏍囧仠鍦ㄦ渶鍚庨€変腑鐨勭嚎涓婏紳"鎻掑叆鐐硅窡闅忔渶鍚庝竴娆?
// 浜や簰浣嶇疆"锛屼笉鍋氭棫浣嶇疆鎭㈠銆?
void DrawWidget::CursorFollowSample(const QPointF &p)
{
    if(_control == nullptr) return;
    int gx = -1, gy = -1;
    PosToGrid(p.toPoint(), &gx, &gy);
    if(gx < 0 || gy < 0) return;
    Circuit *cir = _control->GetCircuit();
    if(cir == nullptr) return;
    // 鍠傚吇鏀矾锛氬厛鎸?*鐢诲嚭鏉ョ殑**琛屽甫閿氥€傛寜鏍煎弽鏌ュ湪杩欓噷蹇呯劧閿欐媿 鈥斺€?鏀矾鐨勫彾鐧昏鍦?
    // 寮曡剼琛屼笂鏂?1~2 琛岋紙瑙?m_feedLegs 鐨勮鏄庯級锛岄敋鍒扮殑浼氭槸涓婇潰閭ｆ潯鑵挎垨鏂瑰潡锛屾彃鍏?
    // 鐐逛簬鏄暀鍦ㄤ笂闈紙鐢ㄦ埛锛?鐐归€夌嚎鍚庯紝鎻掑叆鐐逛笉浼氬拰绾夸竴璧?锛夈€?
    {
        ElemLeaf *legLeaf = nullptr;
        int legGx = -1, legGy = -1;
        QRectF legGlyph;
        if(FeedLegAt(QPointF(p), &legLeaf, &legGx, &legGy, nullptr, &legGlyph) &&
            legGx >= 0 && legGy >= 0 &&
            // 鎶婃墜鏍煎緱杩樻寚鐫€瀹冩湰浜猴紙鍙兘琚悗闈㈢櫥璁扮殑鍏冧欢椤舵帀锛岃 FeedLeg锛?
            cir->ConnectableLeafAt(legGx, legGy) == legLeaf) {
            cir->SelectElement(legGx, legGy,
                p.x() < legGlyph.center().x() ? SELECTED_LEFT : SELECTED_RIGHT);
            return;
        }
    }
    ElemLeaf *leaf = cir->ConnectableLeafAt(gx, gy);
    // 鍠傚吇骞惰仈鐨勭洿鎺ユ垚鍛樹笉鑳藉綋閿氾細鐧昏鏍奸偅涓€鐐逛笂娌℃湁瀹冪殑鍍忕礌锛堣吙鐢诲湪寮曡剼琛屼笂锛?
    // 瑙?FeedLegPhantomCellAt锛夛紝鏂瑰潡鏈綋铏界劧鐢诲湪杩欎竴琛屼笂銆佹彃鍏ヤ篃琚?AddLeaf 鎷?
    //锛堣 AnchorInFeedParallel锛夈€傜偣涓殑鏄蛋绾匡紝閿氱偣瑕佽惤鍦?杩欐潯绾夸笂鑳芥彃鍏ョ殑
    // 鍏冧欢"涓?鈥斺€?涓婂ご閭ｆ潯 X1 鎵嶆槸銆傚綋娌″懡涓紝浜ょ粰涓嬮潰鐨勬部娈垫壂鎻忋€?
    // 鎶婃墜鏍煎悓鐞嗭細瀹冪櫥璁扮潃鏌愭潯鑵跨殑鍙讹紝浣嗛偅涓€鏍间笂涔熸病鏈夊畠鐨勫儚绱狅紙鑵跨殑閿欐媿鏍煎凡缁?
    // 涓嶇櫥璁颁簡锛岃 DrawLeaf 鐨?legCellAligned锛夛紝涓嶈兘褰撻敋銆?
    if(leaf != nullptr &&
       (cir->AnchorInFeedParallel(leaf) || FeedLegPhantomCellAt(gx, gy)))
        leaf = nullptr;
    if(leaf == nullptr) {
        // 鍙栨牱鐐规槸璧扮嚎锛氶敋鐐瑰彧鐢?**杩欐潯绾胯嚜宸遍偅涓€琛?* + 鐐瑰湪鍝竴鍒?鍐冲畾銆?
        //  - 琛屽彇鍛戒腑绾挎鑷繁鐨?y锛屼笉鍙栫偣鍑诲儚绱犵殑 y锛氶€変腑鑹插甫涓婁笅鍚勬湁鍗佸嚑涓儚绱狅紝
        //    鐐瑰湪鑹插甫涓?涓嬫部鏃?gy 浼氱畻鍒扮浉閭昏锛岄敋鐐瑰氨寰€涓嬭窇锛堢敤鎴凤細"鐐瑰嚮涓績鐨勭嚎锛?
        //    鎻掑叆鐐规案杩滃湪涓嬮潰锛岃€屼笉鏄笂闈?锛夈€?
        //  - 鍒楁壂鎻?*鏁磋**锛屼笉闄愪簬鐐逛腑閭ｄ竴娈碉細鍚屼竴鏉＄嚎甯歌鍑犳鐢诲嚭鏉ワ紙姊骇涓茶仈娈点€?
        //    鍠傚吇骞惰仈閲岀殑鑳介噺鍏ョ嚎娈点€佹鍓嶇殑寮曠嚎娈碉級锛屾寜娈垫壂灏变細"鐐逛笉鍚屼綅缃敋鍒颁笉鍚?
        //    鍦版柟"锛堢敤鎴凤細"杩欐槸涓€涓嚎锛屼负浠€涔堝垎3娈碉紵鐐瑰嚮涓嶅悓鐨勪綅缃彃鍏ョ偣涓嶄竴鏍?锛夈€?
        //  - 鍊欓€夊彧璁?*鐢诲湪杩欎竴琛屼笂鏈夊儚绱?*鐨勫厓浠讹紙鐧昏骞界伒鏍?琛屽熬鎶婃墜鏍间笉绠楋紝瑙?
        //    FeedLegPhantomCellAt锛夛紝鏂逛綅鎸夊畠鐩稿鐐瑰嚮澶勫彇宸?鍙?鈥斺€?鎻掑叆姘歌繙钀藉湪杩欐潯
        //    绾夸笂銆?
        bool vertical = false;
        QRectF span;
        if(WireSpanAt(p, &span, &vertical)) {
            // DrawLine/DrawLineF 鎶婂瓧绗﹁ sy 鐢诲湪 sy*LdmFontHeight() + LdmYPadding()
            // - LdmFontHeight()/4锛屽弽瑙ｅ嚭杩欐潯绾挎墍鍦ㄧ殑琛岋紝鍐嶅綊鍒版樉绀虹煩闃佃锛堜笌
            // PosToGrid 鍚屼竴鍙ｅ緞锛夈€傜珫娈碉紙姣嶇嚎/澶嶆帴绔栫嚎锛夋病鏈?鑷繁鐨勮"锛屾寜
            // 鐐瑰嚮澶勯偅涓€琛岄敋銆?
            const int lineRow = qMax(0, int((span.center().y() - LdmYPadding()
                                             + LdmFontHeight()/4.0) / LdmFontHeight()));
            const int rowGy = vertical
                ? gy
                : qBound(0, lineRow / LdmPosHeight(), DISPLAY_MATRIX_Y_SIZE - 1);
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
                // 鏈€杩戜紭鍏堬紱涓€鏍疯繎鏃跺彇宸﹁竟閭ｄ釜锛堟彃鍒板畠涔嬪悗锛濆悓鏍疯惤鍦ㄨ繖鏉＄嚎涓婏級銆?                // 鍠傚吇骞惰仈鐨勭洿鎺ユ垚鍛橈紙鍚敾鍦ㄨ繖涓€琛屼笂鐨勬柟鍧楁湰浣擄級鐓ф棫褰撳€欓€夛細鐐?                // 鑳介噺琛岄偅鏉＄嚎鏃讹紝鏂瑰潡鏈綋灏辨槸"鎻掑埌鏁翠釜鍠傚吇鍧楀墠闈?鐨勯敋
                //锛堣 AddLeaf 鐨?InsertBesideFeedBlock锛夈€?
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
        // 瑙︾偣/绾垮湀鍙栫鍙峰鎺ユ锛屾柟鍧楃瓑娌℃湁绗﹀彿妗嗙殑閫€鍥炲厓浠剁殑鍍忕礌妗嗏€斺€旈兘鏄?
        // "鐢诲嚭鏉ョ殑"鍑犱綍锛屼笌 BoxClickSide 鍚屼竴鍙ｅ緞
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
// 璧扮嚎閫変腑锛欳ODESYS 寮忔寜"娈?鐫€鑹诧紙鍗婇€忔槑濉厖 + 鎻忚竟锛夛紝鏁存潯杩為€氱嚎涓€娈典竴娈?
// 鐢伙紝娈电晫锛堝厓浠跺紩鑴氥€乀 鎺ョ偣锛夊悇鑷敹杈广€傛瘡娆＄粯鍒舵寜鍙栨牱鐐归噸绠楃嚎娈碉紝缁撴瀯鍙樺寲
// 瀵艰嚧璇ョ偣涓嶅啀钀藉湪璧扮嚎涓婃椂鑷姩鍙栨秷楂樹寒銆?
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

    // 璐寸嚎缁嗗甫锛圕ODESYS 鎶婇€変腑鐨勭綉缁滅嚎鍔犵矖鐫€鑹诧級锛氬彧鍖呬綇绾挎湰韬紝涓嶅啀鏁磋閾烘弧
    // 涓€涓?LdmFontHeight() 鈥斺€?鍚﹀垯浼氱洊浣忕嚎鎵€鍦ㄦ牸閲岀殑鍏冧欢绗﹀彿锛岀湅鐫€鍍?鍏冧欢涔熻閫変簡"銆?
    // 绔栨鎹㈣酱鍚戯細甯﹀钀藉湪 x 涓婏紝闀垮害娌?y銆?
    //
    // CODESYS 鍙傝€冨浘閲岄€変腑鐨勬槸涓€鏉¤繛閫氱嚎銆佷絾鎸?娈?鍒嗗埆鐫€鑹诧紙鐢ㄦ埛锛?CodeSys
    // 閫夋嫨绾挎槸6娈?锛夛細姣忔涓€鏉″甫銆佹涓庢鍦ㄤ氦鐣屽鍚勮嚜鏀惰竟闇插嚭鎺ョ紳銆傛墍浠ヨ繖閲?
    // 鎸夌櫥璁拌蛋绾挎鍒嗘鈥斺€斿厓浠跺紩鑴氬鑷劧鏂紑锛堝悇娈电鐐逛笉鍚岋級锛孴 鍨嬫帴鐐瑰鍐?
    // 琛ヤ竴鍒€锛堢珫绾跨┛杩囩殑鍦版柟鏂紑锛夛紝鑰屼笉鏄妸骞跺嚭鏉ョ殑涓€鏁存鐢绘垚涓€鏉¤繛閫氬甫
    //锛堢敤鎴凤細"鎴戜滑鐨勬槸杩炲湪涓€璧风殑"锛夈€?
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
// 鐧昏涓€澶勮鐪佺暐鍙锋埅鏂殑鏂囨湰锛歨over 鍒拌鐭╁舰鏃跺脊鍑哄畬鏁村唴瀹?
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
// 鍛戒腑妗嗗瀹炲弬鏂瑰潡锛圥T/PV銆佽緭鍑哄€?鍙橀噺鏂瑰潡锛夛紝杩斿洖瀹冩墍灞炵殑鍙跺厓绱犮€?
// 鐧昏琛ㄦ寜缁樺埗椤哄簭锛屽悗鐢荤殑鍘嬪湪鍏堢敾鐨勪笂闈紝浠庡悗寰€鍓嶆壘銆?
//-----------------------------------------------------------------------------
ElemLeaf *DrawWidget::ArgBoxAt(const QPointF &p) const
{
    for(auto it = m_argBoxes.rbegin(); it != m_argBoxes.rend(); ++it)
        if(it->first.contains(p)) return it->second;
    return nullptr;
}

//-----------------------------------------------------------------------------
// 閫変腑鎬佺粺涓€鍙ｅ緞锛氳蛋绾块€変腑锛圖rawSelectedWire锛夊拰鍏冧欢閫変腑锛堣Е鐐?绾垮湀/鎸囦护鏂瑰潡锛?
// 閮芥槸鍚屼竴灞?selected 鑹?1px 鎻忚竟 + 鍚岃壊 alpha 55 鍗婇€忔槑搴曘€?
// 鍗曠嫭鎴愬嚱鏁板氨鏄负浜嗕袱澶勪笉浼氬悇鑷紓绉汇€?
//-----------------------------------------------------------------------------
void DrawWidget::DrawSelectedBand(QPainter *Hcr, const QRectF &r)
{
    if(r.isEmpty()) return;
    if(m_cullActive && !m_cullRect.intersects(r.toAlignedRect()))
        return;   // 瑙嗗彛瑁佸壀锛氶€変腑搴曞湪鍖哄涓嶈惤绗旓紙瑕嗙洊灞傞樁娈?m_cullActive 宸插叧锛?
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
            continue;   // 瑙嗗彛瑁佸壀锛氬尯澶栬姱鐗囦笉钀界瑪
        Hcr->setPen(Qt::NoPen);
        Hcr->setBrush(QColor(HighlightColours.chipBg));
        Hcr->drawRoundedRect(chip.rect, 3, 3);
        // 鑺墖鏂囧瓧鐢ㄥ疄绾跨瑪鐩存帴璁捐壊锛圫etTextColorQ 浼氭部鐢?NoPen 鏍峰紡瀵艰嚧涓嶇粯鍒讹級
        Hcr->setPen(QPen(QColor(HighlightColours.chipText)));
        Hcr->drawText(chip.rect, Qt::AlignCenter, chip.text);
        // 寮哄埗鍊煎甫 F 寰芥爣锛屽噯澶囧€煎甫 <鍊? 钃濆窘锛圕ODESYS 鍙ｅ緞锛夛細璐村湪鑺墖鍙崇紭澶栦晶锛?
        // 涓よ€呭彲骞跺瓨锛堝凡寮哄埗鐨勫彉閲忓啀鍒囦竴娆″噯澶囧€硷紝涓よ竟閮借鐪嬪緱瑙侊級銆?
        // 鍚嶅瓧涓虹┖锛堣姱鐗囨棤褰掑睘鍙橀噺锛夋椂涓嶇敾锛屽埆缁?瀛楅潰閲?TRUE"涔熸寕涓爣璁般€?
        if(simo != nullptr && !chip.name.isEmpty()) {
            qreal bx = chip.rect.right() + 2;
            if(simo->IsForcedName(chip.name)) {
                DrawForceBadge(Hcr, bx, chip.rect.top() + 2, QStringLiteral("F"));
                bx += 15;   // F 寰芥爣 13px + 2px 闂磋窛
            }
            const QString prep = simo->PreparedText(chip.name);
            if(!prep.isEmpty())
                DrawPreparedBadge(Hcr, bx, chip.rect.top() + 2, prep);
        }
    }
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// F6 (CODESYS BoxTreePainter OnlineValuesTable / __P_IN,__P_OUT): boolean
// aggregate chips beside a parallel bracket's junctions. Online only - in
// edit mode there is nothing to evaluate. Values come from the same model
// read the power-flow preview uses (poweredBefore / LdPowAfterCell), so no
// new evaluation path and no new state. Pure overlay: not measured, not
// registered in any hit table, drawn above cells - layout stays identical.
//-----------------------------------------------------------------------------
void DrawWidget::DrawParallelEvalChips(PainterPtr Hcr, const LdRungLayout &L,
                                       const std::vector<BOOL> &pw)
{
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
    QFontMetrics fm(Hcr->font());
    const bool simNow = _control->IsSimulate();
    for(size_t i = 0; i < L.cells.size(); i++) {
        const LdCell &cell = L.cells[i];
        if(cell.which != ELEM_PARALLEL_SUBCKT || cell.parallel == nullptr)
            continue;
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(static_cast<const ElemSubcktParallel *>(cell.parallel),
                              &feedBox, &feedWhich))
            continue;   // feed-style: the box's own value chips already show state
        const QRectF b = cell.bounds;
        const qreal midY = (b.top() + b.bottom())/2.0;
        struct Chip { const char *label; BOOL val; qreal x; };
        const Chip chips[2] = {
            { "__P_IN",  pw[i], b.left() + 4.0 },
            { "__P_OUT", LdPowAfterCell(cell, simNow), b.right() - 4.0 },
        };
        for(const Chip &c : chips) {
            const QString t = QString::fromLatin1(c.label);
            const qreal w = fm.horizontalAdvance(t) + 8;
            QRectF r(0, midY - 8, w, 16);
            r.moveLeft(c.x - w/2.0);
            if(m_cullActive && !m_cullRect.intersects(r.toAlignedRect()))
                continue;   // viewport culling, same rule as value chips
            Hcr->setPen(Qt::NoPen);
            // true = green, false = grey (CODESYS shows the value text; the
            // chip colour carries the same bit so it reads at a glance)
            if(c.val)
                Hcr->setBrush(QColor(0x1F, 0x9D, 0x55));
            else
                Hcr->setBrush(QColor(0x9A, 0x9A, 0x9A));
            Hcr->drawRoundedRect(r, 3, 3);
            Hcr->setPen(QPen(QColor(0xFF, 0xFF, 0xFF)));
            Hcr->drawText(r, Qt::AlignCenter, t);
        }
    }
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 寮哄埗/鍑嗗鍊兼爣璁帮細CODESYS 寮忕殑绾㈣壊灏忔柟鍧?+ 鍙嶇櫧瀛楋紙F = 寮哄埗锛宲 = 鍑嗗鍊硷級銆?
// 鑷甫 save/restore 鈥斺€?璋冪敤鐐瑰湪鑺墖缁樺埗寰幆閲岋紝涓嶈兘姹℃煋閭ｉ噷鐨勭敾绗?鐢诲埛/瀛椾綋銆?
//-----------------------------------------------------------------------------
void DrawWidget::DrawForceBadge(PainterPtr Hcr, qreal x, qreal y, const QString &text)
{
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    const QRectF r(x, y, 13, 14);
    Hcr->setPen(Qt::NoPen);
    Hcr->setBrush(QColor(0xD1, 0x34, 0x38));   // CODESYS 鐨勫己鍒剁孩
    Hcr->drawRect(r);
    UiPort::SelectObjectQ(Hcr, FixedWidthFontBold);
    Hcr->setPen(QPen(QColor(0xFF, 0xFF, 0xFF)));
    QFontMetrics fm(Hcr->font());
    Hcr->drawText(r, Qt::AlignCenter,
                  fm.elidedText(text, Qt::ElideRight, static_cast<int>(r.width()) - 2));
    Hcr->restore();
}

//-----------------------------------------------------------------------------
// 鍑嗗鍊煎窘鏍囷紙CODESYS 寮忥級锛氳摑搴曞弽鐧?<鍊?锛堝 <TRUE>锛夛紝瀹藉害闅忔枃鏈€備笌绾㈣壊 F
// 寰芥爣鍚屾棌锛氳嚜甯?save/restore锛岃繑鍥炵粯瀹戒緵璋冪敤鐐瑰苟鎺掔画鎺掋€?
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
    Hcr->setBrush(QColor(0x2B, 0x5F, 0xC4));   // CODESYS 鐨勫噯澶囧€艰摑
    Hcr->drawRect(r);
    Hcr->setPen(QPen(QColor(0xFF, 0xFF, 0xFF)));
    Hcr->drawText(r, Qt::AlignCenter,
                  fm.elidedText(t, Qt::ElideRight, static_cast<int>(r.width()) - 2));
    Hcr->restore();
    return w;
}

//-----------------------------------------------------------------------------
// 鍦ㄧ嚎鐩戣鎬佺殑"鍙屽嚮钀界偣 -> 鍙橀噺鍚?鍙嶆煡銆傚€掑簭鏌ワ紙鍚庣櫥璁扮殑鍦ㄤ笂灞傦細鎸囦护鐩掔殑鍊?
// 鑺墖鐩栧湪瑙︾偣鏍间箣涓婏紝鐐硅姱鐗囪鍛戒腑鑺墖鐨勯偅浜涘悕瀛楋級銆?
//-----------------------------------------------------------------------------
QString DrawWidget::MonitorNameAt(const QPointF &p) const
{
    for(auto it = m_monitorValues.rbegin(); it != m_monitorValues.rend(); ++it)
        if(it->first.contains(p) && !it->second.isEmpty())
            return it->second;
    return QString();
}

// 瑙︾偣/绾垮湀鐨勭洃瑙嗙櫥璁帮細鏁存牸鐭╁舰 -> 鎿嶄綔鏁板悕銆傚悕瀛楀甫 \x01.. 杩欑被鏍煎紡鎺у埗瀛楄妭锛?
// 鎸?FormattedStrlen 鐨勫彛寰勫墺鎺夊啀鐪嬫槸鍚︿负绌猴紙绾牸寮忓瓧绗︿笉鐧昏锛夈€?
void DrawWidget::NoteMonitorValue(int cx, int cy, const char *name)
{
    if(name == nullptr || name[0] == '\0') return;
    if(!_control->IsMonitor()) return;
    QString n = QString::fromUtf8(name);
    if(n.trimmed().isEmpty()) return;
    // 鍚嶅瓧鍙兘甯︽牸寮忓墠缂€锛堝 "[\x01...]"锛夛細鍙屽嚮涓嬪彂鏃剁敤鍓ユ帀鎺у埗瀛楄妭鐨勮８鍚?
    n.remove(QChar(0x01)).remove(QChar(0x02)).remove(QChar(0x03));
    const QRectF cell(cx*LdmFontWidth() + LdmXPadding(), cy*LdmFontHeight() + LdmYPadding(),
                      LdmPosWidth()*LdmFontWidth(), LdmPosHeight()*LdmFontHeight());
    m_monitorValues.push_back(std::make_pair(cell, n));
}

// 鍚嶅瓧鍙充晶鐨勫己鍒?鍑嗗鍊兼爣璁般€傚悕瀛楃敱 CenterWithSpaces 灞呬腑缁樺埗锛岃繖閲屾寜鍚屼竴濂?
// 瀛楃鈫掑儚绱犳槧灏勶紙DrawChars锛歺 = col*LdmFontWidth() + X_PADDING锛屽悕瀛楄楂?-6px锛?
// 绠楀嚭鍚嶅瓧鍙崇锛屾爣璁拌创鍦ㄥ畠鍙充晶銆?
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

    // 鍚嶅瓧鐨勫瓧绗︽牸鏁帮細鍓ユ帀鎺у埗瀛楄妭鍚庣殑闀垮害锛團ormattedStrlen 鐨勫彛寰勶紱鍚嶅瓧鍩烘湰鏄?
    // ASCII 鏍囪瘑绗︼紝杩欓噷鐢?
    // ing 闀垮害鍗冲彲锛屼笉蹇呭啀寮曢偅涓枃浠朵綔鐢ㄥ煙鍑芥暟锛夈€?
    const int len = n.length();
    const int extra = LdmPosWidth() - len;
    qreal nameX = (cx + extra/2.0)*LdmFontWidth() + LdmXPadding();
    qreal nameY = (cy + LdmPosHeight()/2 - 1)*LdmFontHeight() + LdmYPadding() - 6;
    // 鍙充晶鏍囪锛欶 寰芥爣涓?<鍊? 钃濆窘鍙苟瀛?鈥斺€?宸插己鍒剁殑鍙橀噺鍐嶅垏涓€娆″噯澶囧€硷紝
    // 涓よ竟閮借鐪嬪緱瑙侊紙涓庡€艰姱鐗囬偅渚у悓涓€鍙ｅ緞锛?
    qreal mx = nameX + len*LdmFontWidth() + 2;
    if(forced) {
        DrawForceBadge(Hcr, mx, nameY + 2, QStringLiteral("F"));
        mx += 15;   // F 寰芥爣 13px + 2px 闂磋窛
    }
    if(!prep.isEmpty()) DrawPreparedBadge(Hcr, mx, nameY + 2, prep);
}

void DrawWidget:: mouseReleaseEvent(QMouseEvent* event)
{
    // ---- 涓敭骞崇Щ鏀舵墜锛氳繕鍘熷厜鏍囷紙缁曡繃 ApplyGestureCursor 鐨勫悓鍊肩煭璺級----
    if(event->button() == Qt::MiddleButton && m_panning) {
        m_panning = false;
        m_gestureCursor = 0;
        m_gestureCursorApplied = -1;
        ApplyGestureCursor();
        event->accept();
        return;
    }
    EnsureAutoScroll(false);   // 鎷栧姩鎵嬪娍缁撴潫锛堟閫?鎷夌嚎/绉诲姩鍏冧欢鍏辩敤姝ゅ嚭鍙ｏ級
    m_pressOnElem = false;     // 鏉炬墜锛氭寜浣忓嵆鍑虹殑鎺у埗鐐规敹宸?
    // G2: an Esc-cancelled gesture swallows the release as well -- no click,
    // no landing (CODESYS consumes the gesture; mouse-up is a no-op).
    if(m_gestureEaten) {
        m_gestureEaten = false;
        m_feedPinPress = m_feedPinDrag = false;
        m_feedPinBox = nullptr;
        m_feedPinFromRow = m_feedPinToRow = -1;
        m_rungPressRung = -1;
        m_rungDrag = false;
        m_netDropActive = false;
        m_netBeforeRung = -1;
        m_moveDrag = false;
        m_moveLeaf = nullptr;
        ResetWireDrag();       // clears rubber/spot + restores the G1 cursor
        QToolTip::hideText();
        m_gestureTipText.clear();
        QWidget::repaint();
        return;
    }
    m_feedPinPress = false;
    // G6: the pin-piece drag landed. A valid non-self row re-pins the feed
    // (source pin emptied, target pin takes the content -- strictly CODESYS,
    // see Circuit::MoveBoxInputFeed); anything else is a silent no-op, the
    // preview already told the story.
    if(m_feedPinDrag) {
        Circuit *cir = _control->GetCircuit();
        const bool land = m_feedPinValid && !m_feedPinSelfHit &&
                          m_feedPinBox != nullptr && m_feedPinFromRow >= 0 &&
                          m_feedPinToRow >= 0 && cir != nullptr &&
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
    // G3: the rung drag landed on a boundary (the 鈬┾嚙 arrows shown during the
    // drag are exactly this preview). Dropping back onto one of the rung's own
    // two boundaries is a no-op inside DropRungAt.
    if(m_rungDrag) {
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
        QToolTip::hideText();
        m_gestureTipText.clear();
        return;
    }
    if(m_moveDrag) {
        // 绉诲姩/澶嶅埗钀藉湴锛圕ODESYS 寮忔彃鍏ョ偣锛夛細鍛戒腑鐩爣鍏冧欢鏃舵寜鏂逛綅钀藉湴锛堚棁鎻掑畠鍓?
        // 鈻㈡彃瀹冨悗/鈻斥柦骞舵垚涓?涓嬫敮璺級锛屾湭鍛戒腑灏辨寜鍏夋爣鎵€鍦ㄦ牸閿氬畾鎼锛涢瑙堟棤鏁?
        // 锛堝厜鏍囧 鉀旓級涓嶈惤鍦帮紝鍏冧欢鐣欏湪鍘熷锛涜惤鍥炲師澶勶紳鍙栨秷銆侰trl 鎸変綇锛濆鍒躲€?
        // 钀藉湪宸︿晶鏍忥紳"鏂板缓缃戠粶"钀界偣锛圖ropElementAsNewRung锛夛細鍦ㄦ渶杩戝垎鐣屽鎻掍竴涓?
        // 鏂扮綉缁滃苟鎶婂厓浠舵斁杩涘幓銆備袱鏉¤惤鍦拌矾寰勯兘浠?Circuit 鐨勯€変腑椤逛负婧愶紙鏈綋鎷栧姩
        // 鏈熼棿妯″瀷閲屽苟娌℃湁閫変腑瀹冿級锛屽厛鎸夋寜涓嬪鐨勬牸鎶婃簮閫変腑鍐嶄氦缁?MainControl銆?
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
        // G1/G9: the element drag is over -- back to the arrow, hint gone
        m_gestureCursor = 0;
        ApplyGestureCursor();
        QToolTip::hideText();
        m_gestureTipText.clear();
        UpdateHoverState(wy, true);
        repaint();
        return;
    }
    if(m_wireDragging) {
        // 钀界偣浠?鍚搁檮鍚庣殑鐐?涓哄噯锛堜笌棰勮涓€鑷达級锛涙澗鎵嬪墠鑻ユ渶鍚庝竴鏍兼病瑙﹀彂 move锛?
        // 灏卞湴閲嶇畻涓€娆″惛闄勶紝閬垮厤瑙嗚涓庤惤鍦颁笉涓€鑷淬€?
        QPointF cp;
        const bool snap = (m_wireSrcRung >= 0) &&
            SnapToConnectionPoint(m_wireSrcRung, QPointF(wy), kWireSnapDist, &cp);
        const QPointF dstPt = snap ? cp : QPointF(wy);
        int gx, gy;
        PosToGrid(dstPt.toPoint(), &gx, &gy);
        if(gx >= 0 && gy >= 0) {
            // 钀界偣鍒ゆ嵁锛氭牸閲屾湁鍏冧欢锛堝惈绾跨鍍忕礌涓庣鍙?璧扮嚎閲嶅悎鐨勫厓浠舵牸锛夛紳鎸夊厓浠?
            // 钀界偣杩炩€斺€斿湪瀹冩梺杈规媺鍑烘柊瑙︾偣鏀矾锛涘彧鏈?绌虹綉鏍奸噷鐨勭函璧扮嚎"鎵嶇畻绾库啋绾?
            // 鐨勭煭鎺ヨ繛绾裤€傛鍓嶅彧鐪?WireSpanAt锛氭澗鎵嬪湪鍏冧欢鏍奸噷鐨勭嚎澶翠笂浼氳鍒ゆ垚
            // 绾库啋绾匡紝鎷夊嚭鏉ョ殑鏄竴鏉＄函鐭帴绾匡紝鑰屼笉鏄鏈夌殑 Contact銆?
            const bool dstHasLeaf =
                _control->GetCircuit()->ConnectableLeafAt(gx, gy) != nullptr;
            bool dstIsWire = !dstHasLeaf && WireSpanAt(dstPt, nullptr);
            _control->WireConnect(m_wireSrcGx, m_wireSrcGy, gx, gy,
                                  m_wireSrcIsWire, dstIsWire);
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
        if(!_control->IsSimulate() && !_control->IsMonitor() &&
           RungHeaderAt(wy, nullptr) < 0) {
            // CODESYS 寮忕偣閫夛細涓€娆″崟鍑诲彧閫変腑**涓€涓?*鐩爣锛屼笉鍐?绾垮拰鍏冧欢涓€璧疯摑"銆?
            // 鍒ゆ嵁涓?mouseMoveEvent 鐨勬墜鍔垮垽鎹悓婧愶紙鍍忕礌绾э級锛氱偣鍦ㄧ敾鍑烘潵鐨勮蛋绾夸笂
            // 锛濋€夌嚎锛堝惈绌胯繃鍏冧欢鏍肩殑绾匡級锛岀偣鍦ㄧ嚎鍦?瑙︾偣绗﹀彿鏈綋涓婏紳閫夊厓浠讹紙绾跨
            // 涓庣鍙峰儚绱犻噸鍚堬紝鎸夌鍙锋帓闄わ紝瑙?OnLeafGlyphAt锛夈€?
            // 閫夌嚎浼氭妸鎻掑叆閿氱偣锛堝厜鏍囷級璺熷埌閫変腑绾夸笂锛堣 CursorFollowSample锛夛紱
            // 鍏冧欢閫変腑楂樹寒閫夌嚎鏈熼棿鐓ф棫璁╀綅锛圖rawLeaf / DrawElement / DrawInsnBox /
            // 鏀矾鑹插甫澶勭殑 HasWireSelection 闂ㄦ帶锛夛紱绾块€変腑鏈韩鍒欒浠讳綍涓€娆″唴瀹?
            // 浣滃簾鑷姩瑙ｉ櫎锛堣 MarkContentDirty锛夛紝浜庢槸閿洏璧版牸銆佽彍鍗曟彃鍏ャ€佹挙閿€
            // 杩欎簺鏀逛簡閿氱偣鐨勮矾寰勪笉浼氭妸瀹冨帇浣忋€?
            int gx = -1, gy = -1;
            PosToGrid(wy, &gx, &gy);
            const bool onWire = WirePressHitAt(gx, gy, QPointF(wy));
            ElemLeaf *pinBoxA = nullptr;
            int pinRowA = -1;
            const bool onPinArg = !onWire &&
                PinArgBoxAt(QPointF(wy), &pinBoxA, &pinRowA);
            // 鍠傚吇鏀矾鐨勫彾锛氱敾鍦ㄥ紩鑴氳涓娿€佺櫥璁板湪 rung 琛?鈥斺€?鐐?*鐢诲嚭鏉ョ殑**绗﹀彿
            // 鏈綋閫夊畠鏈汉锛堟寜鐧昏鏍煎弽鏌ヤ細钀藉埌鐩搁偦閭ｆ潯鑵挎垨鏂瑰潡涓婏紝瑙?m_feedLegs
            // 鐨勮鏄庯級銆傛湰浣撳鐨勫紩绾夸粛璧颁笅闈㈢殑閫夌嚎鍒嗘敮锛氱嚎涓庡厓浠剁殑鎵嬪娍浜掓枼涓嶅彉銆?
            BOOL legOnGlyph = FALSEQ;
            ElemLeaf *legLeaf = nullptr;
            int legGx = -1, legGy = -1;
            QRectF legGlyph;
            const bool onLegBody = FeedLegAt(QPointF(wy), &legLeaf, &legGx, &legGy,
                                             &legOnGlyph, &legGlyph) &&
                                   legOnGlyph && legGx >= 0 && legGy >= 0 &&
                                   // 鎶婃墜鏍煎緱杩樻寚鐫€瀹冩湰浜猴紙琛ユ牸鍙兘琚悗闈㈢櫥璁颁笂鏉ョ殑
                                   // 鍏冧欢椤舵帀锛岃 FeedLeg 鐨勮鏄庯級
                                   _control->GetCircuit()->ConnectableLeafAt(legGx, legGy)
                                       == legLeaf;
            if(onLegBody) {
                // 涓庣偣寮曡剼寮曠嚎/鐐规柟鍧楀悓涓€鏉″彛寰勶細鍏堜綔搴熷唴瀹瑰啀鎾ょ嚎楂樹寒鍐嶇疆閫変腑鍐嶉噸鐢?                //锛堢偣鍏冧欢涓嶇暀绾块珮浜紝鍏嶅緱绾垮拰鍏冧欢涓ゅ甫鍙犲姞锛岃涓嬮潰鐨?else 鍒嗘敮锛?
                MarkContentDirty();
                ClearWireSelection();
                _control->GetCircuit()->SelectElement(legGx, legGy,
                    wy.x() < legGlyph.center().x() ? SELECTED_LEFT
                                                   : SELECTED_RIGHT);
                QWidget::repaint();
            } else if(onPinArg) {
                // 鐐瑰彲鍠傚吇浣嶈緭鍏ョ殑瀹炲弬鏂瑰潡 = 鐐瑰畠閭ｆ牴寮曡剼寮曠嚎锛圕ODESYS锛氶€変腑寮曡剼
                // 涓婄殑绾垮啀鍔犺Е鐐癸級銆備笌鐐圭嚎鍚屼竴濂楀彛寰勶細鍏堜綔搴熷唴瀹瑰啀缃€変腑鍐嶉噸鐢汇€?                // 鎻掑叆閿氱偣锛堝厜鏍囷級鐢?SelectPinWireByBox 璺熷埌寮曠嚎涓娿€?
                MarkContentDirty();
                SelectPinWireByBox(pinBoxA, pinRowA);
                QWidget::repaint();
            } else if(onWire) {
                // 鍏堜綔搴熸暣骞呭唴瀹癸紙鍏冧欢閫変腑鎬佸湪閫夌嚎鏈熼棿璁╀綅锛夛紝鍐嶇疆绾块€変腑锛屾渶鍚?                // 鍚屾閲嶇敾 鈥斺€?椤哄簭涓嶈兘鍙嶏紝鍚﹀垯浼氳 MarkContentDirty 椤烘墜娓呮帀銆?
                MarkContentDirty();
                SelectWireAt(wy);
                QWidget::repaint();
            } else {
                ClearWireSelection();   // 鐐瑰厓浠?绌虹櫧锛氬厛鎾ょ嚎楂樹寒锛屽厤寰椾袱甯﹀彔鍔?                // 鍠傚吇鑵跨殑鍛戒腑鏍硷紙鍚?鑵垮熬鈫掓缂?閭ｆ鏀剁嚎锛夊厛閿氬埌杩欐潯鑵挎湰浜恒€?                // MoveCursorMouseClick 鍙鏄剧ず鐭╅樀锛岃€岃吙閲岀殑鍙剁櫥璁板湪 rung 琛屻€?                // 鐢诲湪寮曡剼琛?鈥斺€?鎸夋牸鍙嶆煡鍙細钀藉埌璧扮嚎濉厖鏍?鐧昏骞界伒鏍间笂锛屾彃鍏ョ偣
                // 涓嶈窡杩欐潯绾匡紙鐢ㄦ埛锛?Set 鑾峰彇涓嶅埌鎻掑叆鐐?锛夈€傛湰浣撲笂鐨勭偣鍑诲湪涓婇潰
                // 鐨?onLegBody 鍒嗘敮灏辨秷鍖栨帀浜嗭紝璧板埌杩欓噷鐨勯兘鍙槸瀹冪殑寮曠嚎/鏀剁嚎銆?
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
                } else {
                    _control->MoveCursorMouseClick(wy.x(), wy.y());
                }
                repaint();
            }
            // 閫変腑鐨勬槸鎸囦护鐩掓椂锛屾彃鍏ヤ晶鎸夌敾鍑烘潵鐨勬涓嚎閲嶇畻锛堣 BoxClickSide锛夈€?
            // 涓夋潯钀藉湴璺緞閮借杩囷細鈶犵偣鏂瑰潡鏈綋 鈶＄偣鏂瑰潡鑷繁鐢荤殑閭ｅ嚑娈靛紩鑴氬紩绾?
            //锛堟宸︿晶杩涚嚎/鍙充晶鍑虹嚎锛岃惤鐐逛粛鍦ㄨ繖涓洅涓婏級鈶㈢┖鐧藉閿氬埌鏂瑰潡閭ｆ潯璺€?
            // 涓嶉噸绠楃殑璇濓紝鐐规宸︽部浼氭彃鍒版鍚庨潰 鈥斺€?妗嗗乏缂樹负妗嗗瀹炲弬鏂瑰潡璁╀綅鍚庡彸绉讳簡
            // 鍑犲瓧绗︼紝鎸夌櫥璁版牸鍒ゅ乏鍙虫椂妗嗙殑澶у崐閮界畻"鍏跺悗"锛堢敤鎴凤細"鎴戦€夎繖閲岋紝鎻掑叆
            // 涓轰粈涔堝湪鍚庨潰"锛夈€?
            NormalizeBoxClickSide(wy);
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
        // 鍦ㄧ嚎鐩戣鎬侊細鍙屽嚮涓€涓€?= 涓轰笅涓€娆″啓鍊?寮哄埗鍑嗗鏂板€硷紙CODESYS 鍙ｅ緞锛夈€?
        // 鐩戣鎬佷笅鍏冧欢涓嶅彲閫変腑銆佷篃娌℃湁缂栬緫鍏ュ彛锛岃繖閲屾妸鍙屽嚮澶勭殑鍙橀噺鍚嶄氦鍥炲涓?
        //锛堣Е鐐?绾垮湀鎸夋牸銆佹寚浠ょ洅鎸夊€艰姱鐗?瀹炲弬鏂瑰潡锛岄兘鐧昏鍦?m_monitorValues锛夈€?
        if(_control->IsMonitor()) {
            const QString name = MonitorNameAt(QPointF(wy));
            if(!name.isEmpty()) {
                EditorServices::MonitorValueDoubleClicked(name);
                repaint();
                return;
            }
        }
        // 鍙屽嚮琛ㄥご锛氬師鍦版敼绋嬪簭娈靛悕绉?/ 缃戠粶娉ㄩ噴锛圕ODESYS 寮忥級
        // F2锛氬弻鍑绘墿灞曞疄鍙傝 = 鍘熷湴缂栬緫璇ュ疄鍙傦紙CODESYS 鐐瑰紩鑴氬嵆缂栬緫锛夈€?
        // 鏀惧湪琛ㄥご鍒ゅ畾涔嬪墠锛氭墿灞曡鍛戒腑鐭╁舰涓庤〃澶?鏅€氭牸浜掍笉閲嶅彔銆?
        if(!_control->IsMonitor() && !_control->IsSimulate()) {
            const QPointF wd(wy);
            for(const ExtraUiHit &h : m_extraUi) {
                if(h.kind != 0 || h.idx < 0 || !h.r.contains(wd)) continue;
                const QString cur = QString::fromUtf8(h.box->d.math.extraIn[h.idx]);
                bool ok = false;
                const QString txt = QInputDialog::getText(
                    this, tr("Input argument"),
                    tr("Argument for IN%1:").arg(h.idx + 3),
                    QLineEdit::Normal, cur, &ok);
                if(ok)
                    _control->BoxEditExtraInputAt(h.box, h.idx, txt);
                repaint();
                return;
            }
        }
        BOOL onComment = FALSEQ;
        int rung = RungHeaderAt(wy, &onComment);
        if(rung >= 0) {
            StartRungTextEdit(rung, onComment);
        } else if(ElemLeaf *argLeaf = ArgBoxAt(QPointF(wy))) {
            // 妗嗗瀹炲弬鏂瑰潡锛圱ON 鐨?PT銆佽緭鍑哄€?鍙橀噺鏂瑰潡锛夛細涓嶅湪鏄剧ず鐭╅樀鐧昏鏍?
            // 鑼冨洿鍐咃紝鎸夌櫥璁拌〃鍛戒腑鍚庨€変腑璇ュ厓浠跺苟杩涘叆缂栬緫
            _control->EditElementLeaf(argLeaf);
        } else {
            // 鍠傚吇鑵跨殑鍙讹細鍙屽嚮瀹?*鐢诲嚭鏉ョ殑**绗﹀彿鏈綋鍚屾牱瑕佽兘缂栬緫 鈥斺€?閿欐媿鐨勮吙涓嶅湪
            // 鏄剧ず鐭╅樀閲岋紙瑙?DrawLeaf 鐨?legCellAligned锛夛紝鎸夋牸鎵句笉鐫€瀹冦€?
            ElemLeaf *legLeaf = nullptr;
            int lgx = -1, lgy = -1;
            BOOL legOnGlyph = FALSEQ;
            if(FeedLegAt(QPointF(wy), &legLeaf, &lgx, &lgy, &legOnGlyph) &&
               legLeaf != nullptr && legOnGlyph) {
                if(lgx >= 0 && lgy >= 0)
                    _control->GetCircuit()->SelectElement(lgx, lgy, SELECTED_RIGHT);
                _control->EditElementLeaf(legLeaf);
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
// 鍠傚吇妯″紡锛圕ODESYS 澶氬紩鑴氬姛鑳藉潡鏍峰紡锛夎緟鍔╋細骞惰仈鐨勬渶鍚庝竴涓垚鍛樻槸甯?鍠傚吇褰㈠弬"
// 鐨勬寚浠ょ洅鏃讹紝骞惰仈鍒嗘敮涓嶅啀澶嶆帴鎴愬彸姣嶇嚎锛岃€屾槸鍚勮嚜鎺ュ埌鏂瑰潡鐨勪竴涓緭鍏ュ紩鑴?
// 锛堣 0 = 姊骇鑳介噺琛岋紝鐩磋繛椹卞姩锛夈€傛敮璺?k 鈫?绗?k 涓杺鍏诲舰鍙傘€?
// 鍒ゅ畾 IsParallelFeedMode 涓庨『搴忔簮 LdFeedPinsOf 閮藉湪 ldmicro.h 鈥斺€?涓庢敼缁撴瀯
// 锛坈ircuit.cpp 鐨勯€氱敤鎻掑叆鎷︽埅锛夈€佷骇鐮佸叡鐢紝鍕垮湪姝ゅ啀鍐欏壇鏈€?
//-----------------------------------------------------------------------------

// 绗?k 鏉″杺鍏昏吙钀藉湪鏂瑰潡寮曡剼琛ㄧ殑鍝竴琛岋紙0 = 鑳介噺琛岋級锛氭ā鍨嬬粨鏋勭洿鎺ョ粰琛屽彿锛堝師鐢?
// 鍧楋級锛岃鍙?-1锛圫T_CALL锛岃鍙疯 ST 鐩綍鎵嶆崲绠楋級鎴栧涓嶄笂鏃舵寜褰㈠弬鍚嶅弽鏌ュ紩鑴氳〃锛?
// 浠嶆壘涓嶅埌閫€鍖栦负 k+1 鈥斺€?褰㈠弬鍚嶄笌 InsnBoxSpec 鐨勫紩鑴氭爣绛惧繀椤婚€愬瓧涓€鑷达紝瑙?
// ldmicro.h銆傚杺娌″杺涓€寰嬬湅缁撴瀯锛屼笉鐪嬪疄鍙傚悕鏄笉鏄?$wf_ 寮€澶淬€?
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
    case ELEM_COIL:          // 绾垮湀绱у噾缁樺埗锛堝悕绉板湪涓婏紝寮у舰绗﹀彿锛夛紝涓嶅啀鎷変几鍒版绾ф湯灏?
    case ELEM_JMP:           // 璺宠浆/鏍囩/杩斿洖锛氱揣鍑戠嚎鍦堝舰鎬侊紝1 鏍煎
    case ELEM_LBL:
    case ELEM_RET:
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
        return 1;

    // CODESYS 椋庢牸鏂瑰潡锛氬畾鏃跺櫒/璁℃暟鍣?姣旇緝/杩愮畻/浼犻€佸強鍚勭被鍔熻兘鎸囦护锛?
    // 杩炲悓 RANGE銆丗ORMATTED_STRING銆丼T_CALL锛屽搴︾敱 InsnBoxCols 鍐冲畾
    // 锛? 鍒楁浣擄紱鏈夎 0 浠ュ鐨勫€艰緭鍑哄紩鑴氭椂鍔?1 鍒楅鐣欒緭鍑哄€?鍙橀噺鏂瑰潡锛?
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
        len = (len + 7 + (LdmPosWidth()-1)) / LdmPosWidth();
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
        int widthRet;
        // 鍠傚吇妯″紡锛氬悇鍒嗘敮鍦ㄥ乏銆佹寚浠ょ洅鍦ㄥ彸銆傚潡鑷韩浠?soFar 鍒楄捣鍗犲 = 鏂瑰潡鍙崇紭 - soFar
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        ElemSubcktParallel *pf = static_cast<ElemSubcktParallel *>(elem);
        if(IsParallelFeedMode(pf, &feedBox, &feedWhich)) {
            // 鏀矾璧风瑪鍒楁亽涓?FEED_LEG_COL锛圕ODESYS 褰細姣忔潯杞﹂亾閮戒粠姣嶇嚎璧风瑪锛屽悇
            // 鍠傚吇鍧楄嚜鐒跺榻愶紱閬尅鐢辫溅閬撹鐨勫瀭鐩村垎閰嶈В鍐?鈥斺€?鏀矾涓庡墠缃厓浠跺叡鍒?
            // 涓嶅悓琛岋紝浜掍笉閬尅锛岃 DrawElement 鐨勮溅閬撹鍒嗛厤锛夈€傛柟鍧楄惤鍦ㄦ敮璺?*涔嬪悗**
            //锛堟柟鍧楃粰鏀矾璁╁紑锛夛細鏀矾璐存瘝绾挎椂涓嶉澶栧崰瀹斤紙涓庡墠缃厓浠跺叡鍒椼€佷笉鍚岃锛夈€?
            const int legCol = FEED_LEG_COL;
            int maxBranchW = 0;
            for(int i = 0; i < pf->count-1; i++) {
                int w = CountWidthOfElement(pf->contents[i].which,
                                            pf->contents[i].d.any, legCol);
                if(w > maxBranchW) {
                    maxBranchW = w;
                }
            }
            if(maxBranchW < 1) maxBranchW = 1;
            // maxBranchW 涓?soFar 鍚屼负**鍒?*鍙ｅ緞锛堟湰鍑芥暟杩斿洖鍒楋級锛岀洿鎺ョ浉鍔狅紝
            // 涓嶈鍐嶆寜 LdmPosWidth() 鎶樼畻锛氭姌绠椾竴娆℃柟鍧椾細琚媺鍥炲幓鍘嬪湪鑷繁鐨勬敮璺笂
            const int legCols = maxBranchW;
            const int boxCol = qMax(soFar, legCol + legCols);
            widthRet = boxCol + InsnBoxCols(feedWhich, feedBox) - soFar;
        } else {
            // greatest of the width of the members
            int max = 0;
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
            for(int i = 0; i < p->count; i++) {
                int w = CountWidthOfElement(p->contents[i].which,
                                            p->contents[i].d.any, soFar);
                if(w > max) {
                    max = w;
                }
            }
            widthRet = max;
        }
        // P5 鍙岀畻瀵规媿锛氫笌 LdBuildBounds 鐨勭嫭绔嬬浜岀畻閫愪綅涓€鑷淬€傚搴﹂€掑綊鏈棤鍩虹嚎
        // 鍓綔鐢紝鑰?LdBuildBounds 鏈夛紙鍠傚吇杞﹂亾甯︼級鈥斺€?瀵规媿鍚庢仮澶嶈繘鍏ュ€硷紝淇濅綇
        // 鏈嚱鏁?瀹藉害涓嶆敼鍩虹嚎"鐨勬棦鏈夊绾︺€傚祵濂楀鎷嶇敱 s_boundsCheckDepth 鎶戝埗銆?
        if(LdEnvBoundsDiag() && s_boundsCheckDepth == 0) {
            s_boundsCheckDepth++;
            const int base0 = m_feedLaneBase;
            const LdBounds b = LdBuildBounds(which, elem, soFar);
            m_feedLaneBase = base0;
            s_boundsCheckDepth--;
            if(b.wCols != widthRet)
                LdReportBoundsMismatch(which, "width", widthRet, b.wCols);
        }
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
        // CODESYS 椋庢牸鏂瑰潡锛圫T_CALL 涓庡悇绫绘寚浠わ級锛氳鏁伴殢寮曡剼琛ㄥ彉鍖栥€?
        // 涓嶈兘鐢?case锛欵LEM_* 閮藉湪 CASE_LEAF 鍐咃紝鍏跺畠 switch 涔熶緷璧栬瀹?
        return insnRows;
    }

    switch(which) {
    CASE_LEAF
            return 1;

    case ELEM_PARALLEL_SUBCKT: {
        int heightRet;
        // 鍠傚吇妯″紡锛氭柟鍧楀崰婊℃暣涓珮搴︼紙鍒嗘敮瀵归綈鍒板叾杈撳叆寮曡剼琛岋級锛屼笉鍐嶆寜
        // 鎴愬憳楂樺害绱姞锛堟柟鍧椾笌鍒嗘敮鍦ㄥ瀭鐩存柟鍚戞槸閲嶅彔甯冨眬锛?
        ElemSubcktParallel *sf = static_cast<ElemSubcktParallel *>(elem);
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(sf, &feedBox, &feedWhich)) {
            ElemFeedPin fed[LD_FEED_MAX_LEGS];
            const int fedN = LdFeedPinsOf(sf, fed, LD_FEED_MAX_LEGS);
            QList<QPair<QString, QString>> ins, outs;
            QString type, instance;
            InsnBoxSpec(feedWhich, feedBox, &type, &instance, ins, outs);
            // 杞﹂亾琛屽垎閰嶏紙P5 璧峰敮涓€鍑哄 LdAllocFeedLanes锛夛細杞﹂亾琛?鈮?寮曡剼琛屼笖
            // 鈮?鍒嗛厤鍩虹嚎 m_feedLaneBase锛堝墠缂€鍏勫紵鍗犳帀鐨勫瓧绗﹁涔嬩笅锛屼覆鑱斿惊鐜帹杩涳級锛?
            // 閫愯吙鍒嗗甫锛屽甫楂橈紳鑵垮唴瀹归珮搴︼紙宓屽鍠傚吇骞惰仈鐨勫甫鐢卞畠鑷繁鐨勮溅閬撴拺楂橈紝鑵垮唴瀹?
            // 鑷垚涓€涓绌洪棿锛氶噺鍐呭楂樺害鍓嶆妸鍩虹嚎娓?0锛夈€傛€婚珮蹇呴』鍖呭埌鏈€娣变竴鏉″甫鐨?
            // 涓嬬紭锛屼笉鐒惰溅閬撲細鐢昏繘涓嬩竴涓绾э紙"鑷姩缁樺埗楂樺害锛屽拰骞惰仈寰堝儚"锛夈€?
            const int laneBaseSaved = m_feedLaneBase;
            int laneRow[16], pinRow[16], laneCount = 0, charH = 0;
            LdAllocFeedLanes(sf, fed, fedN, ins, InsnBoxRows(feedWhich, feedBox),
                             laneBaseSaved, laneRow, pinRow, &laneCount, &charH);
            heightRet = (charH + LdmPosHeight() - 1) / LdmPosHeight();
        } else {
            // total of the height of the members
            int total = 0;
            ElemSubcktParallel *s = static_cast<ElemSubcktParallel *>(elem);
            for(int i = 0; i < s->count; i++) {
                total += CountHeightOfElement(s->contents[i].which,
                                              s->contents[i].d.any);
            }
            heightRet = total;
        }
        // P5 鍙岀畻瀵规媿锛堝悓 CountWidthOfElement 鐨勫苟鑱斿叆鍙ｏ級锛氶珮搴︿笌鍠傚吇杞﹂亾鍩虹嚎
        // 鐨勭粓鍊奸兘瑕佷笌 LdBuildBounds 鐨勭嫭绔嬬浜岀畻涓€鑷达紱瀵规媿鍚庢仮澶嶆棫绠楁硶鐨勭粓鍊?
        // 琛屼负浠ユ棫璺緞涓哄噯锛圠dBuildBounds 鐨勬帹杩涘彧鏄鎷嶇敤鐨勫奖瀛愶級銆?
        if(LdEnvBoundsDiag() && s_boundsCheckDepth == 0) {
            s_boundsCheckDepth++;
            const int oldEnd = m_feedLaneBase;
            const LdBounds b = LdBuildBounds(which, elem, 0);
            const int newEnd = m_feedLaneBase;
            m_feedLaneBase = oldEnd;
            s_boundsCheckDepth--;
            if(b.hRows != heightRet)
                LdReportBoundsMismatch(which, "height", heightRet, b.hRows);
            if(newEnd != oldEnd)
                LdReportBoundsMismatch(which, "feedLaneBase", oldEnd, newEnd);
        }
        return heightRet;
    }

    case ELEM_SERIES_SUBCKT: {
        // greatest of the height of the members
        int max = 0;
        int i;
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        int tallChar = 0;
        for(i = 0; i < s->count; i++) {
            // 杞﹂亾鍒嗛厤鍩虹嚎锛堜笌 DrawElement 鍚屾簮锛夛細鍓嶇紑鍏勫紵鍗犳帀鐨勫瓧绗﹁涔嬩笅鎵嶆槸
            // 涓嬩竴涓杺鍏诲苟鑱旇溅閬撶殑鍙崰鍖猴紱浣?1 瀛楃璁╀袱甯﹀叡浜灚搴曠┖琛?鈥斺€?瑙︾偣
            // 鍓嶇紑涓庤吙绱ф尐鐨勬棦鏈夌敾闈笉鍙?
            m_feedLaneBase = qMax(0, tallChar - (LdmPosHeight() - INSN_PIN_PITCH));
            const int w = CountHeightOfElement(s->contents[i].which,
                                               s->contents[i].d.any);
            if(w > max) {
                max = w;
            }
            if(w*LdmPosHeight() > tallChar) tallChar = w*LdmPosHeight();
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
    DrawLine(Hcr,cx,cy + (LdmPosHeight()/2),cx,cy + (LdmPosHeight()/2 - LdmPosHeight()));
}

//-----------------------------------------------------------------------------
// 瑙︾偣/绾垮湀绗﹀彿鐨勪竴濂楅厤鑹层€俵dmicro.h 閲岄偅涓?extern HighlightColours 浠庢潵娌℃湁
// 瀹氫箟锛堢湡姝ｇ殑閰嶈壊琛ㄦ槸 DrawWidget 鎴愬憳锛夛紝闈欐€佽緟鍔╁嚱鏁版嬁涓嶅埌锛屽彧鑳界敱璋冪敤鏂?
// 鎸夊綋鍓嶄富棰樻墦鍖呬紶杩涙潵銆?
//-----------------------------------------------------------------------------
struct SymbolColours {
    QColor outline;   // 绗﹀彿鎻忚竟锛氫笉闅忓緱鐢靛彉鑹诧紙CODESYS 濮嬬粓鐢ㄦ繁鑹叉弿杈癸級
    QColor fill;      // 绔栨潌/寮у甫濉厖
    QColor on;        // 浠跨湡寰楃數鐘舵€佹柟鍧?
    QColor off;       // 浠跨湡澶辩數鐘舵€佹柟鍧?
};

//-----------------------------------------------------------------------------
// CODESYS 椋庢牸瑙︾偣绔栨潌锛氫袱鏍?娴呰壊濉厖 + 娣辫壊鎻忚竟"鐨勭粏鏉嗭紝鎻忚竟涓嶉殢寰楃數鍙樿壊
// 锛圕ODESYS 鍙敤瀵肩嚎棰滆壊鍜屼腑闂寸殑鐘舵€佹柟鍧楄〃杈捐兘閲忥紝绗﹀彿鏈韩濮嬬粓鏄繁鑹诧級銆?
// 浠跨湡鎬佸湪涓ゆ潌姝ｄ腑鐢讳竴鍧楃嫭绔嬬殑鐘舵€佹柟鍧楋細寰楃數濉摑銆佸け鐢靛～鐧斤紝鍧囧甫娣辫壊鎻忚竟锛?
// 鏂瑰潡涓嶈创鏉嗭紝涓や晶鍚勭暀绌洪殭锛屽惁鍒欐暣涓Е鐐逛細琚摑鍧楃硦婊°€傞潪浠跨湡鎬佷笉鐢绘柟鍧椼€?
// 杩斿洖鐘舵€佹柟鍧楃煩褰紙闈炰豢鐪熸€佷负绌虹煩褰級锛屼緵璋冪敤鏂瑰湪鍏朵笂瀹氫綅鏍囪銆?
//-----------------------------------------------------------------------------
// 瑙︾偣绔栨潌鐨勫儚绱犲嚑浣曪細瀹?3銆侀珮 22锛圕ONTACT_BAR_W/H 瀹氫箟鍦ㄦ枃浠跺父閲忓尯锛?
// 涓?ProbeSpot 鐨勫懡涓垽瀹氬叡鐢ㄤ竴浠斤紝涓嶅厑璁镐袱澶勫悇鍐欎竴涓暟锛夈€?
static qreal ContactBarLeftPx(qreal charCol)
{
    return charCol*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2 - CONTACT_BAR_W/2;
}

// 涓ゆ牴绔栨潌锛堝惈鏉嗛棿绌洪殭锛夌殑鍍忕礌澶栨帴妗?
static QRectF ContactBarsRect(qreal x1c, qreal x2c, qreal barMidPx)
{
    const qreal bx1 = ContactBarLeftPx(x1c);
    const qreal bx2 = ContactBarLeftPx(x2c);
    return QRectF(bx1, barMidPx - CONTACT_BAR_H/2,
                  bx2 + CONTACT_BAR_W - bx1, CONTACT_BAR_H);
}

// 绾垮湀寮х殑鍍忕礌澶栨帴妗嗭紙宸﹀彸鍚?12銆佷笂涓嬪悇 13锛屼袱娈?ArcBand 鐨勫苟闆嗭級锛?
// 閫変腑搴曚笌鍛戒腑鎺掗櫎鍏辩敤鍚屼竴浠?
static QRectF CoilGlyphRect(qreal centerPx, qreal cyPx)
{
    return QRectF(centerPx - 12, cyPx - 13, 24, 26);
}

//-----------------------------------------------------------------------------
// p 鏄惁钀藉湪瑙︾偣绫诲厓浠讹紙鏅€?杈规部瑙︾偣銆佺嚎鍦堬級鐨勭鍙锋湰浣撲笂鈥斺€斾笌"閫変腑搴?鐢?
// 鍚屼竴浠藉鎺ユ锛堝惈 2px 浣欓噺锛夈€傝繖浜涘厓浠剁殑璧扮嚎**缁堟浜庣鍙?*锛岀嚎绔儚绱犱笌
// 绔栨潌/寮ч噸鍚堬紝璧扮嚎鍛戒腑鐨?2px 鐩告帴浣欓噺浼氭妸鐐瑰湪绗﹀彿涓婄殑鐐瑰嚮涔熺畻鎴愮偣鍦ㄧ嚎涓婏紱
// 鎸夌鍙锋湰浣撴帓闄ゅ悗锛氱偣绗﹀彿锛濋€夊厓浠躲€佺偣绾匡紳閫夌嚎锛堝惈绌胯繃鍏冧欢鏍肩殑绾匡級銆?
//-----------------------------------------------------------------------------
BOOL DrawWidget::OnLeafGlyphAt(int gx, int gy, const QPointF &p) const
{
    if(_control == nullptr) return FALSEQ;
    // 鍠傚吇鏀矾鐨勫彾锛氱敾鍦ㄥ紩鑴氳涓娿€佺櫥璁板湪 rung 琛?鈥斺€?鐐?*鐢诲嚭鏉ョ殑**绗﹀彿鏈綋灏辨槸
    // 鐐瑰厓浠舵湰浜猴紝涓嶈兘璁╄蛋绾垮懡涓妸杩欎竴涓嬫姠璧帮紙鍚﹀垯鐐硅Е鐐瑰彉鎴愰€夌嚎锛涜 m_feedLegs
    // 鐨勮鏄庯級銆傚弽杩囨潵璇达紝鐧昏鏍奸偅涓€甯︽病鏈夊畠鐨勫儚绱狅紝涓€寰嬫斁琛岀粰璧扮嚎
    //锛堣涓嬮潰鐨?FeedLegPhantomCellAt锛夈€?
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
    // 鍠傚吇鑵跨殑鐧昏骞界伒鏍硷紙瑙?FeedLegPhantomCellAt锛夛細杩欎竴鏍间笂娌℃湁瀹冪殑鍍忕礌锛岃€?
    // rung 琛岄偅鏉¤蛋绾挎濂戒粠瀹冧腑闂寸┛杩?鈥斺€?绔嬪埢鏀捐缁欒蛋绾垮懡涓紝鍚﹀垯 X1 鍒版柟鍧?
    // 涔嬮棿閭ｆ绾挎案杩滅偣涓嶄腑锛堢敤鎴凤細"杩欓噷鐨勭嚎閫夋嫨涓嶅埌"锛夈€傚畠鏈汉鍙鐢诲嚭鏉ョ殑
    // 浣嶇疆锛堜笂闈?FeedLegAt 鐨勭鍙锋湰浣擄級锛岀櫥璁版牸杩欎竴甯︿竴寰嬩笉褰撴湰浣撱€?
    if(FeedLegPhantomCellAt(gx, gy)) return FALSEQ;
    if(which != ELEM_CONTACTS && which != ELEM_ONE_SHOT_RISING &&
       which != ELEM_ONE_SHOT_FALLING && which != ELEM_COIL)
        return FALSEQ;
    // 涓庣粯鍒惰矾寰勫悓寮忥紙閭ｉ噷鏄?*cy + LdmPosHeight()/2 鐨勬暣鍨嬮櫎娉?鈫?+1 琛岋級锛氭潌甯?
    // 寮у甫涓嚎灏辨槸鑳介噺绾裤€傚啓鎴?/2.0 浼氳澶栨帴妗嗘暣浣撲笅绉?8px锛屼笌鐢诲嚭鏉ョ殑绗﹀彿
    // 閿欎綅鈥斺€旂偣鏉嗗甫涓婂崐娈典細琚鍒ゆ垚"鐐圭嚎"銆?
    const qreal mid = gy*LdmPosHeight() + LdmPosHeight()/2;
    const qreal midPx = mid*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4.0;
    // 鍙彉鍒楀锛氱鍙疯惤鍦ㄦ湰鏍肩墿鐞嗚捣鐐逛箣鍚庯紙瑙︾偣/绾垮湀鏍兼亽涓烘爣鍑嗕竴鏍煎锛?
    const qreal colC = cir->ColPhysChar(gx, gy);
    if(which == ELEM_COIL) {
        const qreal centerPx = (colC + LdmPosWidth()/2.0)*LdmFontWidth()
                               + LdmXPadding() + LdmFontWidth()/2.0;
        return CoilGlyphRect(centerPx, midPx)
                   .adjusted(-2.0, -2.0, 2.0, 2.0).contains(p) ? TRUEQ : FALSEQ;
    }
    return ContactBarsRect(colC + 7.0, colC + 10.0, midPx)
               .adjusted(-2.0, -2.0, 2.0, 2.0).contains(p) ? TRUEQ : FALSEQ;
}

//-----------------------------------------------------------------------------
// 鍏冧欢"绗﹀彿鏈綋"鐨勫儚绱犲鎺ユ锛堣Е鐐圭珫鏉?绾垮湀寮э級锛屼笌 OnLeafGlyphAt 鐢ㄥ悓涓€缁?
// 鍑犱綍寮忥紙閭ｉ噷杩樿 2px 浣欓噺鍋氬懡涓紝杩欓噷缁欐爣璁板畾浣嶏紝涓嶅甫浣欓噺锛夈€傛彃鍏ョ偣鏍囪鐨?
// 宸﹀彸涓ゆ灇鎸夊畠璐磋竟鐢汇€佷笂涓嬩袱鏋氭寜瀹冨畾浣嶅埌鏈綋涓ぎ锛涗笉鏄Е鐐?绾垮湀绫伙紙鎴栨牸瀛愰噷
// 娌＄櫥璁板埌锛夎繑鍥炵┖鐭╁舰锛岃皟鐢ㄦ柟閫€鍥炴牸瀛愭銆?
//-----------------------------------------------------------------------------
QRectF DrawWidget::SymbolRectOf(ElemLeaf *leaf) const
{
    if(leaf == nullptr || _control == nullptr) return QRectF();
    Circuit *cir = _control->GetCircuit();
    if(cir == nullptr) return QRectF();
    // 鍠傚吇鑵跨殑鍙讹細鏈綋浣嶇疆鎸?*鐢诲嚭鏉ョ殑**锛堣吙鐢诲湪寮曡剼琛屼笂锛岀櫥璁版牸鍙兘鍙槸琛屽熬
    // 鐨勬妸鎵嬶紝瑙?FeedLeg锛夆€斺€?鏍囪/鏂逛綅鍒ゅ畾/鍛戒腑渚у叏鏄繖涓€濂楀嚑浣?
    if(const FeedLeg *fl = FeedLegOf(leaf)) return fl->glyph;
    auto &dm = cir->GetDisplayMatrix();
    auto &dmw = cir->GetDisplayMatrixWhich();
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
            if(dm[i][j] != leaf) continue;
            const int which = dmw[i][j];
            // 鏁村瀷闄ゆ硶瀵归綈缁樺埗璺緞锛堣 OnLeafGlyphAt 鐨勮鏄庯級锛氭潌甯?寮у甫涓嚎
            // 灏辨槸鑳介噺绾匡紝鍐欐垚 /2.0 浼氳澶栨帴妗嗘暣浣撲笅绉?8px
            const qreal midPx = (j*LdmPosHeight() + LdmPosHeight()/2)*LdmFontHeight()
                                + LdmYPadding() - LdmFontHeight()/4.0;
            const qreal colC = cir->ColPhysChar(i, j);   // 鍙彉鍒楀锛氱墿鐞嗚捣鐐?
            if(which == ELEM_COIL) {
                const qreal centerPx = (colC + LdmPosWidth()/2.0)*LdmFontWidth()
                                       + LdmXPadding() + LdmFontWidth()/2.0;
                return CoilGlyphRect(centerPx, midPx);
            }
            if(which == ELEM_CONTACTS || which == ELEM_ONE_SHOT_RISING ||
               which == ELEM_ONE_SHOT_FALLING) {
                return ContactBarsRect(colC + 7.0, colC + 10.0, midPx);
            }
            return QRectF();   // 鍏朵粬绫诲瀷锛堝姛鑳藉潡/鍗犱綅绗︾瓑锛夛細浜ょ粰璋冪敤鏂规寜鏍煎瓙澶勭悊
        }
    }
    return QRectF();
}

//-----------------------------------------------------------------------------
// "骞惰仈鏂逛綅鍒ゅ畾甯?锛氬厜鏍囨í鍚戣惤鍦ㄨ繖涓€甯﹂噷鏃讹紝鎸夊畠鍦ㄨ兘閲忕嚎涓?涓嬬粰涓?涓嬪苟鑱旀柟浣?
// 锛圫ELECTED_ABOVE/BELOW锛夛紝甯﹀浠嶆槸涓茶仈鏂逛綅锛堚棁鎻掑墠 / 鈻㈡彃鍚庯級銆備笌鐢诲嚭鏉ョ殑鏍囪
// 涓€涓€瀵瑰簲锛氬甫灏辨槸鏈綋鏈韩锛屸柍鈻?灏辩敾鍦ㄥ甫鐨勬涓ぎ銆?
// 瑙︾偣/绾垮湀鏈綋妗嗘嬁寰楀埌灏辩敤瀹冿紙瀹?27/24px锛夛紱鍏朵粬绫诲瀷锛堝姛鑳藉潡銆佸崰浣嶇銆佹瘮杈?
// 鍧椻€︼級绗﹀彿妗嗘嬁涓嶅埌锛岄€€鍥?*鏍煎瓙涓績 卤14px 鐨勪竴鏉＄獎甯?* 鈥斺€?涓嶈兘鐢ㄦ暣鏍硷細涓€鏍煎
// 136px锛屼竴鏍间箣鍐呭嚑涔庡埌澶勯兘绠?鍘嬪湪鏈綋涓?锛屼覆鑱旀柟浣嶅氨娌″湴鏂圭偣浜嗐€?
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
// 鍠傚吇鏀矾鐨勮甯﹀崐楂橈細glyph 涓婁笅鍚勭暀杩欎箞澶氬儚绱犵畻"杩欐潯鑵?銆傝吙鐨勮璺濇槸 2 涓瓧绗﹁
// = 32px锛?4px 涓嶄細涓插埌鐩搁偦鑵夸笂锛涚偣寮曠嚎/鏀剁嚎閮借繕钀藉湪鏈吙涓娿€?
//-----------------------------------------------------------------------------
constexpr qreal kFeedLegBandDy = 14.0;

// 鍠傚吇鏀矾鍙剁殑"鐢诲嚭鏉ョ殑"绗﹀彿澶栨帴妗嗭細鍑犱綍寮忎笌閫変腑搴曞悓婧愶紙瑙︾偣锛濆弻鏉嗘銆佺嚎鍦堬紳寮ф锛?
// 瑙?DrawLeafBody/DrawEndOfLine锛夛紝鍏朵粬绫诲瀷閫€鍥炴暣鏍煎甫銆俽owC 鏄湰鑵?*鐢诲湪**鐨勫瓧绗﹁
// 锛堝紩鑴氳锛夛紱midPx 涓?DrawLineF 鐨勫绾?y 鏄悓涓€涓紡瀛?鈥斺€?鏉嗗甫/寮у甫鐨勪腑绾垮氨鏄繖鏉?
// 鑵跨殑瀵肩嚎锛堟墍浠ュ畠鍚屾椂鏄彃鍏ラ敋瀹氱殑琛屽弬鐓э級銆?
static QRectF FeedLegGlyphRect(int which, qreal xStartC, int rowC, qreal xEndC)
{
    const qreal midPx = (rowC + LdmPosHeight()/2)*LdmFontHeight() + LdmYPadding()
                        - LdmFontHeight()/4;
    if(which == ELEM_CONTACTS || which == ELEM_ONE_SHOT_RISING ||
       which == ELEM_ONE_SHOT_FALLING)
        return ContactBarsRect(xStartC + 7.0, xStartC + 10.0, midPx)
                   .adjusted(-2.0, -2.0, 2.0, 2.0);
    if(which == ELEM_COIL) {
        const qreal centerPx = (xStartC + LdmPosWidth()/2.0)*LdmFontWidth()
                               + LdmXPadding() + LdmFontWidth()/2.0;
        return CoilGlyphRect(centerPx, midPx);
    }
    return QRectF(LdmXPadding() + xStartC*LdmFontWidth(), rowC*LdmFontHeight() + LdmYPadding(),
                  (xEndC - xStartC)*LdmFontWidth(), LdmPosHeight()*LdmFontHeight());
}

//-----------------------------------------------------------------------------
// 鐧昏涓€鏋?鐢诲湪鍠傚吇鑵夸笂鐨勫彾"銆倄StartC/xEndC 鏄鍙剁敾鍑烘潵鐨勮捣姝㈠瓧绗﹀垪锛宺owC 鏄畠
// 鐢诲湪鐨勫瓧绗﹁锛堝紩鑴氳锛夛紝(gx,gy) 鏄畠鍦ㄦ樉绀虹煩闃甸噷鐨勭櫥璁版牸 鈥斺€?涓よ€呬笉鍚屾媿锛屽懡涓?
// 閿氬畾鎸夊墠鑰呫€丼electElement 鐢ㄥ悗鑰呫€傝 drawwindow.h 鐨?FeedLeg銆?
//-----------------------------------------------------------------------------
void DrawWidget::NoteFeedLeg(ElemLeaf *leaf, int which, int gx, int gy,
                             qreal xStartC, int rowC, qreal xEndC)
{
    if(leaf == nullptr) return;
    FeedLeg e;
    e.glyph = FeedLegGlyphRect(which, xStartC, rowC, xEndC);
    if(e.glyph.isNull() || e.glyph.width() <= 0) return;
    e.rowY = (rowC + LdmPosHeight()/2)*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4;
    // 鏁存牸 = 鐢诲嚭鏉ョ殑鍒楄寖鍥?脳 鏈吙瀵肩嚎琛屼笂涓?kFeedLegBandDy銆傚乏缂樺啀鏀?1 瀛楃锛?
    // 鍏ョ嚎锛堝乏姹囨祦绔栫嚎閭ｄ竴鍒楋級涔熷湪鏈吙涓婏紝鐐瑰畠鍚屾牱璇ラ敋鍒拌繖鏉¤吙锛岃€?y 甯﹀凡缁忔妸
    // 鐩搁偦鑵挎护鎺変簡銆傚乏缂樹笉灏忎簬鐢诲竷璧风偣锛屽厤寰楁妸姊骇宸﹁竟鐨勭┖鐧戒篃绠楁垚鑵裤€?
    e.cell = QRectF(qMax(qreal(LdmXPadding()),
                         (xStartC - 2.0)*LdmFontWidth() + LdmXPadding()),
                    e.rowY - kFeedLegBandDy,
                    (xEndC - xStartC + 2.0)*LdmFontWidth(), 2.0*kFeedLegBandDy);
    e.leaf = leaf;
    e.which = which;
    e.gx = gx;
    e.gy = gy;
    m_feedLegs.push_back(e);
}

//-----------------------------------------------------------------------------
// p 澶勫杺鍏绘敮璺敾鍑烘潵鐨勫彾銆傛湰浣撲紭鍏堬紙鍚屼竴琛屼笂澶氬彾涓茶仈锛濆杺鍏昏吙閲岀殑涓茶仈鏀矾鏃舵寜 x
// 灏辫繎锛夛紝鏈綋澶栨寜"杩欐潯鑵跨殑瀵肩嚎琛?灏辫繎鍙栦竴鏉¤吙 鈥斺€?鐐瑰紩绾?鐐硅妭鐐圭殑鎻掑叆閿氱偣鍥犳钀?
// 鍦ㄧ偣涓殑閭ｆ潯鑵夸笂锛岃€屼笉鏄畠涓婇潰閭ｄ釜鏂瑰潡鐨勮涓婏紙鐢ㄦ埛锛?鐐归€夌嚎鍚庯紝鎻掑叆鐐逛笉浼氬拰
// 绾夸竴璧?锛夈€?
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
// (gx,gy) 鏄笉鏄煇鏉″杺鍏昏吙"鐧昏浜嗐€佸儚绱犲嵈涓嶅湪杩欎竴鏍?鐨勬牸锛堢幇鐘跺彧鏈夎ˉ鍑烘潵鐨勮灏?
// 鎶婃墜鏍硷級銆傝吙鐨勫彾鐢诲湪寮曡剼琛屼笂銆佺煩闃垫牸鍗存槸鎸?rung 琛岀畻鐨勶紙瑙?FeedLeg锛夛細杩欎竴鏍?
// 涓婃病鏈夊畠鐨勪换浣曞儚绱狅紝鑰屽埆鐨勮蛋绾挎濂戒粠杩欎竴鏍肩┛杩?鈥斺€?鎸夋牸鍒ゅ懡涓?閿氬畾浼氭妸閭ｆ潯绾?
// 涓€璧峰悶鎺夛紙鐢ㄦ埛锛?杩欓噷鐨勭嚎閫夋嫨涓嶅埌"锛夈€傝璁ゅ畠鏈汉锛屽彧璁ょ敾鍑烘潵鐨勪綅缃紙FeedLegAt锛夈€?
//-----------------------------------------------------------------------------
BOOL DrawWidget::FeedLegPhantomCellAt(int gx, int gy) const
{
    for(const auto &e : m_feedLegs) {
        if(e.gx != gx || e.gy != gy) continue;
        // 绗﹀彿妗嗕腑蹇冭惤鍦ㄦ湰鏍煎儚绱犵煩褰㈤噷锛濊繖涓€鏍间笂鐨勫儚绱犲氨鏄畠锛屽彲浠ュ綋閿?褰撳懡涓紱
        // 钀藉湪澶栭潰鐨勶紙琛屽熬鎶婃墜鏍硷級涓嶆槸銆?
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
        if(p.x() < e.cell.right() - 2.0*LdmFontWidth()) continue;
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
    m_feedPinCy0 = qRound((br.top() - LdmYPadding())
                          / (LdmPosHeight()*LdmFontHeight()))*LdmPosHeight();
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
       (p.x() < m_feedPinEdgePx - 5.0*LdmFontWidth() ||
        p.x() > br.right() + LdmFontWidth()))
        return;
    const qreal tol = (INSN_PIN_PITCH*LdmFontHeight())/2.0;   // half a pin pitch
    for(int i = 0; i < m_feedPinRowN; i++) {
        const int row = m_feedPinRows[i];
        if(qAbs(p.y() - FeedPinRowY(row)) > tol) continue;
        m_feedPinToRow = row;
        if(row == m_feedPinFromRow) m_feedPinSelfHit = true;
        else m_feedPinValid = true;
        break;
    }
}

//-----------------------------------------------------------------------------
// Pin row (index into BoxBitInputPins) -> content-space y. Same formula as the
// pin wires DrawInsnBox lays down ((cy + row*INSN_PIN_PITCH + 1) chars, wire
// offset -LdmFontHeight()/4), so the preview diamonds sit exactly on the wires.
//-----------------------------------------------------------------------------
qreal DrawWidget::FeedPinRowY(int row) const
{
    return (m_feedPinCy0 + row*INSN_PIN_PITCH + 1)*LdmFontHeight()
           + LdmYPadding() - LdmFontHeight()/4;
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
    const qreal x = m_feedPinEdgePx - 1.5*LdmFontWidth();
    const QColor greyFill(150, 150, 154, 185);
    const QColor greyDim(185, 185, 188, 150);
    const QColor green(30, 190, 90);
    for(int i = 0; i < m_feedPinRowN; i++) {
        const int row = m_feedPinRows[i];
        const qreal y = FeedPinRowY(row);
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
// 鐐归€?璧锋墜鎷夌嚎鐨勫垽鎹紙鎸変笅涓庡崟鍑讳袱澶勫叡鐢級锛歱 鍛戒腑鐢诲嚭鏉ョ殑璧扮嚎锛堟按骞虫垨
// 绔栫洿锛夛紝涓斾笉鍦ㄨЕ鐐?绾垮湀绗﹀彿鏈綋涓娿€傜嚎涓庡厓浠剁殑鎵嬪娍浜掓枼灏遍潬瀹冦€?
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
// 鐘舵€佹柟鍧楀唴鐨勬枃瀛楁爣璁帮紙P/N銆丼/R锛夛細姘村钩灞呬腑浜庢柟鍧楋紝钃濆簳涓婂弽鐧姐€?
//-----------------------------------------------------------------------------
static void DrawBoxMark(QPainter *Hcr, FontPtr font, qreal centerPx, qreal midRow,
                        const char *text, const QColor &clr)
{
    UiPort::SelectObjectQ(Hcr, font);
    Hcr->setPen(QPen(clr));
    QString t = QString::fromUtf8(text);
    Hcr->drawText(QPointF(centerPx - QFontMetrics(Hcr->font()).horizontalAdvance(t)/2.0,
                          midRow*LdmFontHeight() + LdmYPadding()), t);
}

//-----------------------------------------------------------------------------
// 鎶婁竴娈靛渾寮т腑蹇冪嚎鎻忔垚甯﹀锛堝～鍏?+ 鎻忚竟鐢ㄧ殑闂悎璺緞锛夛紝涓庤Е鐐圭珫鏉嗗悓瀹斤紝
// 閬垮厤鐢ㄧ矖鐢荤瑪鐩存帴鎻忓姬鏃跺嚭鐜扮殑閿娇銆?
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
// 宸ュ叿绠?鈫?鐢诲竷鐨勬嫋鏀炬彃鍏ャ€傝浇鑽蜂笌宸ュ叿绠憋紙ToolboxWidget 鐨?ToolboxTree锛夌害瀹氾細
// MIME 绫诲瀷瑙佷笅锛屽唴瀹规槸宸ュ叿绠辨潯鐩殑 id锛?ld:<MNU 鍗佸叚杩涘埗>"锛屼笌鍙屽嚮鎻掑叆鍚屾簮锛夈€?
// 钀界偣鎹㈢畻鎴愬唴瀹瑰潗鏍囧悗瀹氫綅鍏夋爣锛屽啀鎵ц鍚屼竴涓?ProcessMenu 鍛戒护 鈥斺€?涓ゅ鍏ュ彛鍏辩敤
// 涓€鏉℃彃鍏ヨ涔夛紝涓嶄細鍚勮嚜婕傜Щ銆?
//-----------------------------------------------------------------------------
static const char *kToolboxLdMime = "application/x-LadderApp-ld-insn";

static bool DecodeToolboxLdDrop(const QMimeData *mime, int *outCode)
{
    if(mime == nullptr || outCode == nullptr) return false;
    if(!mime->hasFormat(kToolboxLdMime)) return false;
    QByteArray payload = mime->data(kToolboxLdMime).trimmed();
    // 鍏煎涓ょ杞借嵎锛氬甫鍓嶇紑鐨勬潯鐩?id锛?ld:21"锛変笌瑁稿崄鍏繘鍒讹紙"21"锛?
    if(payload.startsWith("ld:")) payload = payload.mid(3);
    bool ok = false;
    const int code = payload.toInt(&ok, 16);
    if(!ok || code <= 0) return false;
    *outCode = code;
    return true;
}

// 鐢诲竷鍙楃悊鐨勪袱绫绘嫋鏀捐浇鑽凤細宸ュ叿绠辩殑"鎻掍粈涔堝厓浠?锛堣彍鍗曠爜锛変笌鍙橀噺琛?浜ゅ弶寮曠敤鐨?
// "鐢ㄥ摢涓彉閲?锛堟搷浣滄暟鍚嶏級銆傚悗鑰呰惤鐐规彃甯稿紑瑙︾偣锛堟湯绔惤绾垮湀锛夛紝鍚嶅瓧涓€娆″啓杩涘幓 鈥斺€?
// 瑙?Circuit::AddOperandAtCursor銆?struct LdDropPayload {
    bool insn{false};     // true = 宸ュ叿绠辨寚浠ょ爜锛沠alse = 鎿嶄綔鏁板悕
    int code{0};          // insn 鏃剁殑 MNU 鐮?
    QString operand;      // !insn 鏃剁殑鍙橀噺鍚?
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
        if(name.isEmpty()) return false;   // 绌哄悕涓嶆彃鍏冧欢锛堢┖鎿嶄綔鏁版病鏈夋剰涔夛級
        out->insn = false;
        out->operand = name;
        return true;
    }
    return false;
}

void DrawWidget::dragEnterEvent(QDragEnterEvent* event)
{
    LdDropPayload payload;
    // 浠跨湡/鐩戣鎬佷笉鍙楃悊缂栬緫锛堜笌榧犳爣鎵嬪娍鍚屼竴濂楅棬鎺э級锛氭嫋杩涘幓涔熸彃涓嶈繘鍘?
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
    // 鏍煎紡涓嶅 / 浠跨湡鐩戣鎬侊細鎾ゆ帀棰勮骞舵嫆缁?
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
    // 钀界偣棰勮锛氭彃鍏ョ偣浼樺厛锛堜笌鍏冧欢鏈綋鎷栧姩鍚屼竴鏉℃帰娴嬶級鈥斺€?鍛戒腑鍏冧欢锛濆湪瀹冪殑
    // 鈼団枹鈻斥柦 涓婇珮浜紙DrawInsertMarkers锛夛紝娌℃湁鍛戒腑鎵嶉€€鍥?鎸囦护浼氭彃杩涘幓鐨勯偅涓€鏍?銆?
    // 琛ㄥご锛堜笉灞炰簬浠讳綍缃戠粶浣擄級涓庣綉鏍煎涓€寰嬩笉缁欓瑙?鈥斺€?涓?dropEvent 鐨勫彈鐞嗗垽鎹?
    // 鍚屼竴濂楋紝鐪嬪埌鏍囪/钀芥牸灏辩煡閬撴澗鎵嬭兘鎻掕繘鍘汇€?
    const QPoint p = ToContent(event->position().toPoint());
    const bool onCanvas = (p.x() >= 0 && p.y() >= 0 &&
                           RungHeaderAt(p, nullptr) < 0);
    m_wireCurPx = p;
    if(onCanvas) {
        // 骞界伒鍏堝濂斤細鎻掑叆鐐规帰娴嬭鎷垮畠鐨勭被鍨嬶紙m_ghostWhich锛夐棶闂搁棬
        if(payload.insn) PrepareGhost(payload.code);
        else PrepareGhostOperand(payload.operand);
        ProbeSpot(p);
    } else {
        ClearSpot();
    }
    QRect cell;
    if(onCanvas) {
        if(m_spotTarget != nullptr) {
            cell = SpotCellRect();   // 鏂板厓浠朵細钀借繘鐨勯偅涓€鏍?
        } else {
            int gx = 0, gy = 0;
            PosToGrid(p, &gx, &gy);
            if(gx >= 0 && gy >= 0) {
                cell = CellRectPx(gx, gy);
            }
        }
    }
    if(cell != m_dropCell) {
        m_dropCell = cell;
        QWidget::repaint();   // 瑕嗙洊灞傦細鍐呭娌″彉锛屼笉蹇呬綔搴熺灞忕紦鍐?
    } else if(onCanvas) {
        QWidget::repaint();   // 鏍囪鐨勫懡涓柟浣?鏈夋晥鎬ч殢鍏夋爣鍙橈紝鍚屾牸涔熻鍒锋柊
    }
    // 鎷栧埌婊氬姩鍖鸿竟缂樺氨鑷姩婊氬睆锛堟嫋鏀炬湡闂存寚閽堜笉鍔ㄤ篃浼氳瀹氭椂鍣ㄦ帹杩涳級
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
// 鎷栨斁骞界伒鐨勯粯璁ゅ彾锛氬瓧娈靛～鍏呬笌瀵瑰簲鐨?Circuit::AddXxx 涓€瀛椾笉宸紙鏂板鎻掑叆绫诲瀷
// 鏃朵袱澶勫悓姝ワ級銆傝繑鍥?ELEM_*锛涙绾х骇鑿滃崟鐮侊紙缃戠粶/娉ㄩ噴/鍒嗘敮銆佸脊瀵硅瘽妗嗙殑绌?
// 杩愮畻鍧楋級娌℃湁鍙敾鐨勫崟鍙讹紝杩斿洖 0锛岃惤鐐瑰彧鐢昏櫄绾挎牸妗嗐€?
//-----------------------------------------------------------------------------
static int GhostFillLeaf(int mnu, ElemLeaf *g)
{
    memset(g, 0, sizeof(ElemLeaf));
    const int noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    switch(mnu) {
    // 瑙︾偣/绾垮湀鐨勬搷浣滄暟涓€寰嬬暀绌猴紙memset 宸叉竻闆讹級锛氭湭鍛藉悕 = 鐢诲竷鐢???? 鍗犱綅锛?
    // 鍙屽嚮寮圭獥琛ュ悕锛涚紪璇戞湡绌哄悕鎶ラ敊锛堣 intcode.cpp 鐨?ELEM_CONTACTS/ELEM_COIL锛?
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
        // 鏁板/瀛楅€昏緫/绉讳綅涓€鏃忥紙AddMath锛変笌姣旇緝涓€鏃忥紙AddCmp锛夛細
        // ProcessMenu 閲屽氨鏄?MNU 鈫?ELEM 甯搁噺 + 缁熶竴榛樿鍊?涓ゆ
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
        // memset already cleared these; explicit for safety if that memset
        // ever moves (extraCount drives layout, garbage = crash)
        g->d.math.extraCount = 0; g->d.math.extraFold = 0;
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
    if(m_ghostMnu == mnu) return;   // 鎷栧姩涓彍鍗曠爜涓嶅彉锛氳崏绋垮彾澶嶇敤锛屼笉閲嶅～
    m_ghostMnu = mnu;
    m_ghostWhich = GhostFillLeaf(mnu, GhostLeaf());
}

// 鎿嶄綔鏁板菇鐏电敤鐨勪吉鑿滃崟鐮侊細鐪熷疄鑿滃崟鐮侀兘鏄鏁帮紝-2 涓嶄細鎾炰笂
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
    m_ghostMnu = -1;   // 涓嬫鎷栧姩閲嶅～锛堣崏绋垮彾淇濈暀澶嶇敤锛?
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

    // 骞界伒鍏冧欢锛氬崐閫忔槑鐢诲嚭灏嗚鎻掑叆/绉诲姩鐨勭鍙枫€傜Щ鍔ㄦ墜鍔跨敾琚嫋鐨勭湡瀹炲彾
    // 锛堝彧鍊熺敤锛屾簮鍏冧欢浠嶅湪绋嬪簭閲岋級锛涘伐鍏风鎷栨斁鐢?MNU 榛樿鍙躲€?
    // P6b锛氬菇鐏?= 涓€娆℃€у竷灞€鐗囨 鈥斺€?閫犱竴鏋氫复鏃?LdCell锛岃蛋涓庡唴瀹瑰悓涓€鏉¤惤绗旈€氳矾
    // 锛圥aintCell锛夈€傜櫥璁拌〃鍦ㄧ粯鍒舵湡浠嶆槸 append-only锛屾墍浠ョ敾鍓嶈灏哄銆佺敾瀹屾埅鏂?
    // 鍗冲彲锛屼笉蹇呭啀閫愪釜鐧昏鐐瑰姞瀹堝崼锛堟柊澧炰竴寮犺〃蹇樹簡瀹堝崼灏辨槸涓€涓柊鐨勬偓鍨傚懡涓」锛夈€?
    // 鏄剧ず鐭╅樀涓嶈惤琛ㄥ湪 DrawLeafBody 鐨?m_ghostDraw 鏃╅€€閲岋紙瀹冨悓鏃舵尅浣忛€変腑妗?
    // 婊氬姩鐩爣琚菇鐏垫敼鍐欙級锛涘垪瀹借〃缃亽绛夛紝椤哄甫鍏虫帀琛屽熬鍚告敹绾垮琛ㄧ殑灏卞湴鏀瑰啓銆?
    ElemLeaf *gl = nullptr;
    int gwhich = 0;
    if(m_moveDrag) {
        // 鍏冧欢鎷栧姩鍛戒腑鎻掑叆鐐规椂鐢?DrawInsertMarkers 鐢荤洰鏍囦笌鏍囪锛岃惤鏍奸瑙堣浣?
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
        int cx = (m_dropCell.x() - LdmXPadding())/LdmFontWidth();
        int cy = (m_dropCell.y() - LdmYPadding())/LdmFontHeight();
        Hcr->save();
        Hcr->setOpacity(0.45);
        ThisHighlighted = FALSEQ;   // 鍒户鎵夸笂娆″唴瀹硅稛鐨勯珮浜€?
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
// CODESYS 寮忔彃鍏ョ偣鏍囪锛氬洓涓€欓€夋柟浣?鈥斺€?鈼囧厓浠跺乏缂橈紙鎻掑埌瀹冨墠闈級銆佲枹鍏冧欢鍙崇紭
//锛堟彃鍒板畠鍚庨潰锛夈€佲柍鏈綋涓婂崐 / 鈻芥湰浣撲笅鍗婏紙涓?涓嬪苟鑱旇吙锛屼袱鏋氬叡搴曡竟鍙犲湪鏈綋姝ｄ腑
// 閭ｆ灇鑿卞舰涓婏級銆傜伆鑹茬殑鎻愮ず"杩欓噷鏈夋彃鍏ョ偣"锛屽厜鏍囧懡涓殑閭ｄ釜鎸夐椄闂ㄧ粨璁轰笂鑹诧紙鏈夋晥锛?
// 瀹炲績缁匡紝鏃犳晥锛濅繚鎸佺伆锛夈€傛棤鏁堣惤鐐瑰啀鍦ㄥ厜鏍囧鐢荤孩鍦堟枩鏉?鉀旓紙涓庢媺绾块瑙堝悓璁板彿锛夈€?
// 鍥涗釜鏂逛綅涓庢帰娴嬪悓婧愶細妯悜钀藉湪鏈綋锛圥arallelZoneRect锛夊锛濃棁/鈻紝钀藉湪鏈綋涓婂垯鎸?
// 瀹冨湪鑳介噺绾夸笂/涓嬬粰 鈻?鈻?鈥斺€?浣嶇疆涓庡垽瀹氫竴涓€瀵瑰簲锛屾寚鐫€鍝竴鏋氫寒鍝竴鏋氥€?
// 鍚屾棌鍏冧欢锛堟湰杞細瑙︾偣鈫旇Е鐐癸級鍐嶅姞涓€鏋氬眳涓殑 "R" 鏂瑰潡 = Inside 鏁存灇鏇挎崲锛圙5锛夛紝
// 鍙湪鍏夋爣鍘嬪埌姝讳腑蹇冿紙ProbeSpot 鐨?INSIDE 甯︼級涓旈椄闂ㄦ斁琛屾椂浜豢銆?
//-----------------------------------------------------------------------------
void DrawWidget::DrawInsertMarkers(PainterPtr Hcr)
{
    if(m_spotTarget == nullptr || m_spotState == SELECTED_NONE) return;
    const QRectF r = LeafPixelRect(m_spotTarget);
    if(r.isNull()) return;
    // 鐩爣鍏冧欢棣栬鐨勮兘閲忕嚎锛氬乏鍙虫彃鍏ョ偣鐢诲湪杩欐潯绾夸笂锛堜笌璧扮嚎鍚屼竴楂樺害锛?
    const qreal lineY = r.top() + (LdmPosHeight()/2)*LdmFontHeight() - LdmFontHeight()/4;
    // 鈼?鈻?璐村湪**绗﹀彿鏈綋**涓や晶锛屼笉璐存牸瀛愬缂橈細涓€鏍肩殑瀹芥槸 LdmPosWidth()*LdmFontWidth()
    // (136px)锛岃€岃Е鐐瑰彧鍗犳牸瀛愪腑闂翠笁涓瓧绗?鈥斺€?鎸夋牸瀛愯竟缂樺畾浣嶆椂锛屽厓浠惰惤鍦ㄩ鏍?
    // 灏辨妸 鈼?鎺ㄥ埌宸︽瘝绾夸笂銆佲枹 鎺ㄥ埌鏍煎瓙鍙崇紭锛堝苟鑱斿潡閲岄偅姝ｆ槸澶嶆帴绔栫嚎鎵€鍦ㄧ殑鍒楋級锛?
    // 鐪嬬潃鍍忎袱鏋氬嚟绌哄鍑烘潵鐨勮彵褰紙"杩欓噷鎬庝箞浼氭湁鑿卞舰锛?锛夈€傜鍙锋湰浣撴嬁鍒板氨鐢ㄥ畠锛?
    // 鎷夸笉鍒帮紙鍔熻兘鍧楃瓑锛夐€€鍥炴牸瀛愭锛堝畠鐨勪腑蹇冨氨鏄牸蹇冿級銆?
    QRectF symR = SymbolRectOf(m_spotTarget);
    if(symR.isNull()) symR = r;
    constexpr qreal kSideGap = 7.0;   // 鏍囪涓庣鍙锋湰浣撲箣闂寸暀鍑虹殑绌洪殭
    const qreal leftX = qMax(symR.left() - kSideGap, qreal(LdmXPadding()) + 2.0);
    const qreal rightX = symR.right() + kSideGap;
    // 鈻斥柦 鐢诲湪**鏈綋鍐呴儴**锛堣创鍚?CODESYS 鍙傝€冨浘锛氳Е鐐逛袱鏍圭珫鏉嗕箣闂撮偅鏋氬疄蹇冭彵褰級锛?
    // 涓ゆ灇涓夎**鍏卞簳杈?* 鈥斺€?搴曡竟灏辨槸鍏冧欢鑷繁閭ｆ潯鑳介噺绾匡紝涓€鏋氬皷鏈濅笂銆佷竴鏋氬皷鏈濅笅锛?
    // 鍚堢湅锛濅竴鏋氫笂涓嬪悇 CONTACT_BAR_H/2 鐨勮彵褰紝姝ｅソ宓屽湪涓ゆ潌涔嬮棿銆佹í璺ㄨ兘閲忕嚎銆?
    // 鏃╁厛鐢诲湪鍏冧欢鐨勪笂/涓嬬浉閭昏閲岋紝璇昏捣鏉ュ儚"婕傚湪鍗婄┖鐨勪竴鏋氭爣璁?锛屼笉灞炰簬杩欎釜鍏冧欢
    //锛堢敤鎴凤細"搴旇鏀惧埌 Contact 鐨勫唴閮紝鑰屼笉鏄闈?锛夛紱鎸繘鏈綋鍚庢柟浣嶅垽瀹氫篃璺熺潃
    // 璧?ParallelZoneRect锛堝帇鍦ㄦ湰浣撲笂鍗婏紳骞惰仈鍒颁笂鏂广€佷笅鍗婏紳骞惰仈鍒颁笅鏂癸級锛屾寚鐫€
    // 鍝崐杈逛寒鍝竴鏋氥€?
    const qreal bodyCx = symR.center().x();
    const qreal dHalf = CONTACT_BAR_H/2.0;   // 鑿卞舰鍗婇珮/鍗婂锛濊Е鐐圭珫鏉嗗崐楂?
    struct SpotMark { qreal x, y; int state; bool vertical; };
    const SpotMark marks[4] = {
        { leftX,  lineY, SELECTED_LEFT,  false },
        { rightX, lineY, SELECTED_RIGHT, false },
        { bodyCx, lineY, SELECTED_ABOVE, true  },
        { bodyCx, lineY, SELECTED_BELOW, true  },
    };
    const QColor grey(120, 120, 120);
    const QColor green(30, 190, 90);
    const QColor greyFill(198, 198, 198);   // 鈻斥柦 鏈懡涓椂鐨勬祬鐏板疄蹇冿紙瑙佷笅锛?
    // 鍥涙灇鏍囪**鍚屼竴灏哄**锛堝懡涓彧鎹㈤鑹诧紝涓嶅啀鏀惧ぇ 1.44 鍊嶏級锛氬師鏉ュ彧鏈夊懡涓殑
    // 閭ｆ灇琚斁澶э紙s=6.5 vs 4.5锛夛紝鍏朵綑涓夋灇涓€鐩村仠鍦ㄩ潪鍛戒腑灏忓彿涓婏紝琛緱瀹冧滑"澶皬"
    // 鈥斺€擟ODESYS 閲屾爣璁板昂瀵告亽瀹氾紝鐘舵€佺敱棰滆壊缁欍€?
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
            // 鈻斥柦锛氫笂/涓嬪苟鑱旀柟浣嶃€傚簳杈硅创鍦ㄨ兘閲忕嚎涓娿€佸皷鏈濇彃鍏ヤ晶锛堜笂锛濆皷鏈濅笂銆?
            // 涓嬶紳灏栨湞涓嬶級锛涗袱鏋氬叡搴曡竟涓婁笅瀵圭О锛屽悎鐪嬶紳鏈綋涓ぎ閭ｆ灇鑿卞舰銆傛病鍛戒腑
            // 鐨勪竴鏋氬～娴呯伆锛堝帇鍦ㄩ粦鑹茬珫鏉嗕笂锛岀┖蹇冭疆寤撳彧鍓╀袱鏍归粦鏉嗐€佺湅涓嶆竻 鈥斺€?
            // CODESYS 鍙傝€冨浘閲岃繖鏋氫篃鏄疄蹇冪殑锛?
            const bool up = (m.state == SELECTED_ABOVE);
            QPolygonF t;
            t << QPointF(m.x-dHalf, m.y)
              << QPointF(m.x+dHalf, m.y)
              << QPointF(m.x, m.y + (up ? -dHalf : dHalf));
            Hcr->drawPolygon(t);
        }
    }
    // G5: Inside replacement marker -- a small "R" tag (20x15) centred under
    // the 鈻斥柦 diamond. CODESYS paints the Inside drop as a replace glyph in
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
        if(m_moveLeaf != nullptr && m_moveWhich > 0 &&
           SameReplaceFamily(m_moveWhich, tgtWhichM)) {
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
// 鍏冧欢鎷栧姩瑙傛劅锛圕ODESYS 寮忥級锛氭簮鍏冧欢鐢荤矇鑹插崐閫忔槑搴?+ 铏氱嚎妗嗭紙瀹冭繕鍦ㄥ師鍦帮紝
// 鏉炬墜鎵嶇湡鐨勬惉璧帮級銆備笉鍐嶇壍鐏拌壊寮曞鎶樼嚎 鈥斺€?鍏冧欢鎷変笌绾挎媺浜掓枼锛屾姌绾块瑙堝彧灞炰簬
// 鎷夌嚎鎵嬪娍锛圖rawWirePreview锛夛紱鍏冧欢鎷栧姩鏃剁敱鎻掑叆鐐规爣璁帮紙鈼団枹鈻斥柦锛夋寚璺€?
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
// 宸︿晶鏍?鏂扮綉缁?钀界偣锛圕ODESYS 鍙傝€冨浘锛夛細鎷栧厓浠跺埌宸︿晶鏍忔椂锛屽湪绂诲厜鏍囨渶杩戠殑缃戠粶
// 鍒嗙晫澶勭敾涓€瀵?鈬┾嚙锛堝皷鐩稿銆佸す浣忓垎鐣岀嚎锛夆€斺€?鍦ㄤ笂闈㈡垨鑰呬笅闈㈡柊鐢熸垚涓€涓綉鏍硷紝鎶?
// 褰撳墠鐨勫厓浠舵彃鍏ヨ繘鍘?銆傛牱寮忕収鍙傝€冨浘锛氭祬鐏板～鍏?+ 娣辫壊鎻忚竟锛涚綉缁滄暟宸茶揪涓婇檺鏃?
// 鍔犵敾鍏夋爣澶?鉀斻€?
//-----------------------------------------------------------------------------
bool DrawWidget::NetDropAllowed() const
{
    Circuit *cir = _control ? _control->GetCircuit() : nullptr;
    return cir != nullptr && cir->RungCount() < (MAX_RUNGS - 1);
}

qreal DrawWidget::NetBoundaryY(int beforeRung) const
{
    const int n = (int)m_rungHeaders.size();
    if(n <= 0) return LdmYPadding();
    const int b = qBound(0, beforeRung, n);
    if(b < n) {
        // 姊骇 b 琛ㄥご鏍囬琛屼笂鏂归偅涓€琛岋紙琛ㄥご涔嬮棿鐨勮璺濇牸锛夌殑涓偣锛濆畠涓婃柟鐨勫垎鐣?
        return m_rungHeaders[b].nameRect.top() - LdmFontHeight()/2 + 2;
    }
    // 鏈熬鍒嗙晫锛氭渶鍚庝竴涓綉缁滀綋鐨勫簳杈瑰啀寰€涓嬪崐琛岋紙[END] 鍓嶇殑鍛煎惛鏍硷級
    return m_rungHeaders[n-1].endY + LdmFontHeight()/2;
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
    const qreal x = LdmXPadding() - LdmFontWidth() - 8;   // 宸︿晶鏍忎腑缂濓紙姣嶇嚎宸﹁竟锛?
    Hcr->save();
    Hcr->setRenderHint(QPainter::Antialiasing, true);
    // CODESYS 鍙傝€冨浘锛堝浘鐗? 宸︿晶鏍忕綉缁滃垎鐣岋級锛氭祬鐏板～鍏?+ 娣辫壊鎻忚竟鐨?鑳栫澶?
    // 鈥斺€?澶存槸瀹藉嚭鏌勪竴澶ф埅鐨勫甫缈间笁瑙掋€佹焺鏄煩褰紝涓ゆ灇灏栫浉瀵瑰す浣忓垎鐣岀嚎锛岄鑹?
    // 涓嶉殢鐘舵€佸彉锛堝鐓у弬鑰冨浘鍍忕礌閲忓緱锛氬～鍏?
    // 3D3銆佹弿杈?
    // 323锛夈€備笉鑳借惤
    // 鏄彟涓€浠朵簨锛氬厜鏍囧鐢?鉀旓紙瑙佹湯灏撅級銆?
    Hcr->setPen(QPen(QColor(35, 35, 35), 1.6));
    Hcr->setBrush(QColor(211, 211, 211));
    // 涓婃灇灏栨湞涓嬶紙澶村湪涓嬨€佹焺鍦ㄤ笂锛夛紝涓嬫灇闀滃儚 鈥斺€?鍗?鍦ㄤ笂闈?涓嬮潰鏂板缓缃戠粶"銆?
    const qreal hw = 13.5;  // 涓夎澶村崐瀹斤紙绾︽焺瀹戒袱鍊嶏紝鍙傝€冨浘姣斾緥锛?
    const qreal hh = 9.5;   // 涓夎澶撮珮
    const qreal bw = 6.8;   // 鏌勫崐瀹?
    const qreal bh = 8.5;   // 鏌勯珮
    const qreal gap = 7.0;  // 灏栧埌鍒嗙晫绾跨殑绌洪殭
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
// 杩炴帴鐐癸紙CODESYS 寮忥級锛氭煇涓€姊骇閲屾墍鏈夎蛋绾挎"涓偣"鐨勫潗鏍囬泦鍚?鈥斺€?璧扮嚎鐧昏琛ㄩ噷
// 姣忔潯绾挎鍚勫嚭涓€鏋氾紝鍘婚噸鍚庡嵆"鍙互璧锋墜鎷夌嚎/钀界偣鐨勫湴鏂?锛屼篃鏄嫋鍔ㄥ厓浠舵椂鐢昏彵褰㈢殑
// 鍦版柟锛圕ODESYS 鎶婅彵褰㈢敾鍦ㄤ袱鏋氬厓浠朵箣闂寸殑璧扮嚎涓偣锛屼笉鏄绔偣锛夈€?
// 宸︽瘝绾夸竴鍒楅櫎澶栵細骞惰仈鍧楄创姣嶇嚎鏃讹紝瀹冨湪姣嶇嚎澶勭殑澶嶆帴绔栫嚎鏁存潯钘忓湪姣嶇嚎閲岋紝涓偣浼?
// 鍑┖澶氬嚭涓€鏋氳彵褰紙"杩欓噷鎬庝箞鏈夎彵褰?锛夛紝鑰屾瘝绾挎湰韬篃涓嶆槸"涓ゆ灇鍏冧欢涔嬮棿鐨勭嚎"銆?
// 鍙彇璇ユ绾х殑琛屽甫锛堟湰姊骇琛ㄥご top 鈫?涓嬩竴涓凡娓叉煋琛ㄥご top锛夛細鍏冧欢鎷栧姩浼犳偓鍋?
// 姊骇锛屾媺绾夸紶婧愭绾?鈥斺€?鎺у埗鐐瑰洜姝ゅぉ鐒朵笉璺ㄦ绾с€?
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

    // 鍗曚釜鍊欓€夊叆鍒椼€傚悓涓€鑺傜偣鍙暀涓€鏋氾紙鍘婚噸鍗婂緞 12px锛氬嚑浣曚笂宸竴瀛楃鐨勬敹灏惧樊銆?
    // 鍗婅竟鎺ュご涔熺畻鍚屼竴澶勶紱琛岃窛 48px锛岀旱鍚?12px 涓嶄細鎶婄浉閭昏骞惰繘鏉ワ級銆?
    auto push = [&](qreal x, qreal y) {
        // 宸︽瘝绾夸笂涓嶅嚭鎺у埗鐐癸細姣嶇嚎鏄€氶珮瀹炲績鏉★紝鍘嬪湪涓婇潰鐨勮彵褰㈡棦涓嶆寚鍚戜换浣曚竴娈?
        // 鍙€夌殑璧扮嚎锛堝苟鑱斿潡鍦ㄦ瘝绾垮鐨勫鎺ョ珫绾挎暣鏉¤棌鍦ㄦ瘝绾块噷锛屽畠鐨勪腑鐐逛細鍑┖
        // 澶氬嚭涓€鏋氳彵褰級锛屼篃涓嶆槸"涓ゆ灇鍏冧欢涔嬮棿閭ｆ绾跨殑涓績"銆?
        if(x <= qreal(LdmXPadding())) return;
        // 钀藉湪绗﹀彿鏈綋涓婄殑鐐逛笉鏀堕泦锛氳Е鐐圭珫鏉?绾垮湀寮т笌璧扮嚎鍍忕礌閲嶅悎鏃舵寜鍦ㄩ偅閲?
        // 璧锋墜锛岃蛋鐨勬槸"閫夊厓浠?鎵嬪娍锛圵irePressHitAt 鎺掗櫎绗﹀彿锛夛紝鑿卞舰鐢讳簡涔熸案杩?
        // 鐐逛笉涓?鈥斺€旂敤鎴疯鐨?杩欓噷姘歌繙鐐逛笉鍒?銆傚墿涓嬬殑鎵嶆槸鐪熻兘璧锋墜鐨勬帴鐐广€?
        int cgx = -1, cgy = -1;
        PosToGrid(QPoint(int(x), int(y)), &cgx, &cgy);
        if(cgx >= 0 && cgy >= 0 && OnLeafGlyphAt(cgx, cgy, QPointF(x, y))) return;
        for(const QPointF &p : *out)
            if(qAbs(p.x() - x) < 12.0 && qAbs(p.y() - y) < 12.0) return;
        out->push_back(QPointF(x, y));
    };

    // 杩炴帴鐐瑰彇"璧扮嚎娈电殑涓績"锛岃€屼笉鏄鐨勪袱涓鐐广€侰ODESYS 鍙傝€冨浘閲岄偅鏋氳彵褰㈠氨
    // 鐢诲湪涓ゆ灇鍏冧欢涔嬮棿鐨勮蛋绾夸腑鐐逛笂锛堝乏姣嶇嚎鈫掗鍏冧欢鐨勫紩绾夸笂涔熸湁涓€鏋氾級锛氱鐐硅惤鍦?
    // 鍏冧欢寮曡剼涓庡崟鍏冩牸杈圭晫涓婏紝鐢诲湪閭ｉ噷鏃㈡尋鍦ㄥ厓浠舵梺杈癸紝涔熶笉鏄?鐢ㄦ埛鐪奸噷閭ｆ潯绾跨殑
    // 涓績"銆傛鐣岋紙鍏冧欢寮曡剼銆乀 鎺ョ偣锛夋妸杩為€氱嚎鍒囨垚鑻ュ共鍙€夋锛堣 WireSpanAt 鐨?
    // 鍒嗘瑙勫垯锛夛紝浜庢槸姣忎竴娈靛悇鑷緱涓€鏋氫腑蹇冭彵褰?鈥斺€?涓?CODESYS"涓€娈典竴鏋?涓€鑷淬€?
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
// 钀界偣鍚搁檮锛歱 闄勮繎锛坢axDist 鍍忕礌鍐咃級鏈€杩戠殑涓€鏋氭帶鍒剁偣銆傚彧鍦ㄦ湰姊骇閲屾壘 鈫?鎷夌嚎
// 鐨勬帶鍒剁偣鍚搁檮澶╃劧"涓嶈法姊骇"锛屼笌妯″瀷灞?WireConnectProbe 鐨?WIRE_CROSS_RUNG 涓€鑷淬€?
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
    // 鎺у埗鐐瑰湪"鎸変綇/鎷栧姩鍏冧欢"鏃跺嚭鐜帮紙CODESYS 鍙傝€冨浘"鎸変綇鍏冧欢鎵嶄細鍑虹幇鎺у埗鐐?锛夛細
    // 鎸変綇鍏冧欢鏈綋锛坢_pressOnElem锛?鍏冧欢鎷栧姩涓紝鐢绘偓鍋滄绾х殑鎺у埗鐐癸紙鍛戒腑閭ｆ灇
    // 瀹炲績缁匡級銆傛媺绾挎嫋鍔ㄤ腑鏀逛负**鍊欓€夋€?*锛圙4锛夛細婧愭绾х殑鍏ㄩ儴杩炴帴鐐逛互鏇村皬銆佹洿鐏般€?
    // 鏃犳弿杈圭殑灏忚彵褰㈡贰鍑猴紙CODESYS 鎷栫嚎鏃跺叏琛屽€欓€夌粓鐐规祬鑹茬偣浜級锛屽惛闄勫懡涓殑閭ｆ灇
    // 浠嶇敾鐜板湪鐨勭豢鑹插疄蹇?鈥斺€?鏍峰紡浠庤交锛屽厤寰楁妸鎶樼嚎棰勮鍜屽簳涓嬬殑璧扮嚎绯婃垚涓€鐗囥€?
    // 绌烘墜鎮仠涓€寰嬩笉鐢伙紝浠跨湡/鐩戣涓嶇敾銆?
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
        // 鎷夌嚎涓?鍛戒腑"锛濆惛闄勫埌鐨勯偅涓€鏋氾紙涓庨瑙?钀藉湴鍚屾簮锛歮_wireDstSnap锛夛紱
        // 鍏朵綑鎵嬪娍涓嬪懡涓潵鑷偓鍋滈噰闆嗭紙m_connHover/m_connHitPt锛夈€?
        const bool hit = wireMode
            ? (m_wireDstSnap &&
               qAbs(p.x() - m_wireDstPt.x()) < 0.5 &&
               qAbs(p.y() - m_wireDstPt.y()) < 0.5)
            : (m_connHover &&
               qAbs(p.x() - m_connHitPt.x()) < 0.5 &&
               qAbs(p.y() - m_connHitPt.y()) < 0.5);
        if(hit) {
            const qreal s = 7.5;
            // CODESYS 鍙傝€冨浘锛堝浘鐗?锛夛細鑿卞舰鏄?娴呯伆濉厖 + 娣辫壊鎻忚竟"鐨勪竴鏋氬疄蹇冨潡锛?
            // 绮剧‘鍘嬪湪绾跨殑涓績锛涘懡涓紙钀界偣鍚搁檮鍒板畠锛夐偅鏋氫繚鎸佺豢鑹插疄蹇冿紝浣滃惛闄勫弽棣堛€?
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
// 鍏夋爣鐘舵€侊細鍏夋爣鎵€鍦ㄦ绾э紙鎺у埗鐐硅彵褰㈠彧鐢诲畠鐨勶級+ 6px 鍐呮渶杩戠殑涓€鏋氳繛鎺ョ偣
//锛堝厓浠舵嫋鍔ㄤ腑閭ｆ灇鐢诲疄蹇冪豢锛夈€傛帶鍒剁偣鍙殢鎷栧姩鍑虹幇锛岀┖鎵嬫偓鍋滀笉鐐逛寒浠讳綍鐐癸紱
// 鐘舵€佹病鍙樺氨涓嶉噸缁樸€?
//-----------------------------------------------------------------------------
void DrawWidget::UpdateHoverState(const QPoint &contentPos, bool onCanvas)
{
    const bool on = onCanvas && contentPos.x() >= 0 && contentPos.y() >= 0;
    const QPoint newPx = on ? contentPos : QPoint(-1, -1);
    const int newRung = on ? RungAtPoint(contentPos) : -1;
    bool newHover = false;
    QPointF newPt;
    if(on && (m_moveDrag || m_pressOnElem)) {
        m_hoverRung = newRung;   // 鍏堣惤鍒版垚鍛樹笂锛氶噰闆嗘寜瀹冭繃婊よ甯?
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
    QWidget::repaint();   // 瑕嗙洊灞傦細鍐呭娌″彉锛岀灞忕紦鍐蹭笉浣滃簾
}

// 鍏夋爣绂诲紑鐢诲竷锛氳繛鎺ョ偣鑿卞舰涓庢偓娴彁绀轰竴璧锋敹宸?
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
    m_gestureTipText.clear();
    // G1: never carry the gesture cursor off the canvas -- a per-widget
    // override outlives the pointer, and the gesture itself dies with the
    // release that follows outside anyway.
    m_gestureCursor = 0;
    ApplyGestureCursor();
    QWidget::leaveEvent(event);
}

//-----------------------------------------------------------------------------
// G1: gesture cursor. The canvas keeps one "gesture cursor" state -- 0 =
// default arrow, 1 = cross (wire pull), 2 = SizeAll (element / rung / pin
// drag), 3 = forbidden (the current landing would be refused). Callers set it
// freely on every move; the shape only reaches the widget on STATE
// TRANSITIONS, which is exactly what CODESYS does (and what the doc asks:
// 鍙湪鐘舵€佽縼绉绘椂 setCursor).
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
       !m_moveDrag && !m_wireDragging && !m_rubberActive && !m_pressOnElem)
        return false;
    m_gestureEaten = true;
    m_feedPinPress = m_feedPinDrag = false;
    m_feedPinBox = nullptr;
    m_feedPinFromRow = m_feedPinToRow = -1;
    m_feedPinValid = false;
    m_feedPinSelfHit = false;
    m_rungPressRung = -1;
    m_rungDrag = false;
    m_netDropActive = false;
    m_netBeforeRung = -1;
    m_moveDrag = false;
    m_moveLeaf = nullptr;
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
            ? Lang::Tr("鏉炬墜锛氭妸绾胯繛鍒拌繖閲岋紙Esc 鍙栨秷锛?)
            : Lang::Tr("杩欎釜钀界偣鎺ヤ笉涓婏紝鎹釜鍦版柟锛圗sc 鍙栨秷锛?);
    } else if(m_moveDrag) {
        if(m_netDropActive)
            tip = Lang::Tr("鏉炬墜锛氬湪杩欓噷鏂板缓涓€涓綉缁滐紙Esc 鍙栨秷锛?);
        else if(m_spotTarget != nullptr) {
            if(!m_spotValid)
                tip = Lang::Tr("杩欓噷鏀句笉涓嬭繖涓厓浠讹紙Esc 鍙栨秷锛?);
            else if(m_spotState == SELECTED_LEFT)
                tip = Lang::Tr("鏉炬墜锛氭彃鍒板畠鍓嶉潰");
            else if(m_spotState == SELECTED_RIGHT)
                tip = Lang::Tr("鏉炬墜锛氭彃鍒板畠鍚庨潰");
            else if(m_spotState == SELECTED_ABOVE)
                tip = Lang::Tr("鏉炬墜锛氬苟鎴愪笂鏂圭殑鏀矾");
            else if(m_spotState == SELECTED_BELOW)
                tip = Lang::Tr("鏉炬墜锛氬苟鎴愪笅鏂圭殑鏀矾");
            else if(m_spotState == SELECTED_INSIDE)
                tip = Lang::Tr("鏉炬墜锛氭浛鎹㈣繖涓厓浠?);
        }
    } else if(m_rungDrag) {
        tip = Lang::Tr("鏉炬墜锛氭妸鏈绾хЩ鍒拌繖涓垎鐣岋紙Esc 鍙栨秷锛?);
    } else if(m_feedPinDrag) {
        if(m_feedPinSelfHit)
            tip = Lang::Tr("杩欐槸鍘熸潵鐨勫紩鑴氾細鎷栧埌鍚屼竴鏂瑰潡鐨勫叾瀹冨紩鑴氫笂");
        else if(m_feedPinValid)
            tip = Lang::Tr("鏉炬墜锛氭妸鍠傚吇寮曠嚎鎺ュ埌杩欎釜寮曡剼锛堝師寮曡剼娓呯┖锛?);
        else
            tip = Lang::Tr("鎷栧埌鍚屼竴鏂瑰潡鐨勫彟涓€涓紩鑴氫笂锛圗sc 鍙栨秷锛?);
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
                                       : headers[i].endY + LdmFontHeight();
        return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
// G8 (CODESYS "all drop points lit", pilot round): while an element drag
// hovers a rung, every element of that rung shows a miniature grey 鈼団枹鈻斥柦 --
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
            const qreal lineY = r.top() + (LdmPosHeight()/2)*LdmFontHeight()
                                - LdmFontHeight()/4;
            constexpr qreal kGap = 6.0, kS = 3.2;
            const qreal leftX = qMax(symR.left() - kGap, qreal(LdmXPadding()) + 2.0);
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
// 鎻掑叆鐐瑰埢绾匡紙CODESYS 椋庢牸锛夛細閫変腑鍏冧欢鐨勫乏/鍙崇紭瀵肩嚎涓婄敾涓€鏋氶潤鎬佹爣璁帮紝
// 鎻愮ず涓嬩竴涓彃鍏ュ懡浠わ紙鑿滃崟/蹇嵎閿?鎷栨斁钀藉湴锛夊皢浣滅敤浜庢銆備綅缃洿鎺ュ彇
// SelectedPxRect锛堝唴瀹硅璧版椂鐧昏鐨勯€変腑鍍忕礌妗嗭級锛屼笉寮曞叆棰濆鐘舵€侊紱
// 缁忓吀椋庢牸銆佷豢鐪?鐩戣銆佹閫夋媺绾挎墜鍔胯繘琛屼腑閮戒笉鐢汇€?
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
    qreal midY = SelectedPxRect.top() + (LdmPosHeight()/2)*LdmFontHeight()
                 - LdmFontHeight()/4;
    // 閫変腑鎬侀敋鐐规槸"鏌愪綅杈撳叆鐨勫疄鍙傛柟鍧?锛圚asPinSelection 鐨勭洅锛夋椂锛屽埢绾跨敾鍦?
    // **閭ｄ釜寮曡剼琛?*涓婏紝涓嶇敾鍦ㄦ柟鍧楅《琛岋細RS 澶氳鏂瑰潡涓嶇劧姘歌繙鐢诲湪琛?0锛岀敤鎴风偣
    // RESET 鐪嬪埌鍒荤嚎鍦?SET 琛岋紝浼氱収鐫€"涓婇潰"鍘绘彃 鈥斺€?瑙︾偣钀借繘 SET 閫氳矾锛堢敤鎴凤細
    // "鐐瑰嚮Reset鐨勬椂鍊欐彃鍏ョ偣杩樺湪涓婇潰锛屽鑷存坊鍔犵殑Contact杩炲埌SET浜?锛夈€?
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
    // 绔栧埢绾跨珛鍦ㄦ彃鍏ヨ竟鐣屼笂锛屽皬涓夎鎸囧悜鎻掑叆鐐归偅涓€渚?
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
    EnsureAutoScroll(false);   // 鎷栨斁缁撴潫锛堝彈鐞嗕笌鍚﹂兘鍋滐級
    LdDropPayload payload;
    if(_control == nullptr || _control->IsSimulate() || _control->IsMonitor() ||
       !DecodeLdDrop(event->mimeData(), &payload)) {
        event->ignore();
        return;
    }
    const QPoint p = ToContent(event->position().toPoint());
    // 琛ㄥご閭ｄ竴鏍间笉灞炰簬浠讳綍缃戠粶浣擄紙涓?mousePressEvent 鍚屼竴鍒ゆ嵁锛夛細鎷掔粷锛屽厤寰?
    // 鎶婃寚浠ゆ彃鍒板埆澶勫幓
    if(p.x() < 0 || p.y() < 0 || RungHeaderAt(p, nullptr) >= 0) {
        event->ignore();
        return;
    }
    // 鎻掑叆鐐逛紭鍏堬紙涓庢嫋鍔ㄤ腑鐨?鈼団枹鈻斥柦 棰勮鍚屼竴濂楋級锛氭棤鏁堣惤鐐癸紙鉀旓級涓嶈惤鍦帮紱
    // 鈻斥柦锛堜笂/涓嬪苟鑱旇吙锛夋妸骞界伒鍙剁洿鎺ユ寕鎴愮洰鏍囩殑骞惰仈鏀矾 鈥斺€?涓庤Е鍙戣惤鍦扮殑
    // MainControl::DropLeafAsParallel 瀵瑰緱涓婏紱鈼団枹 涓庢病鍛戒腑鍏冧欢鐨勬儏褰粛璧板厜鏍?
    // 鎻掑叆锛孧oveCursorMouseClick 鐨勯敋瀹氬嚑浣曞氨鏄?ProbeInsertSpot 澶嶅埢鐨勯偅涓€濂楋紝
    // 棰勮璇磋惤鍝氨钀藉摢銆?
    if(m_spotTarget != nullptr && !m_spotValid) {
        event->ignore();
        return;
    }
    if(m_spotTarget != nullptr && m_ghostLeaf != nullptr && m_ghostWhich > 0 &&
       (m_spotState == SELECTED_ABOVE || m_spotState == SELECTED_BELOW)) {
        _control->DropLeafAsParallel(m_spotTarget,
            m_spotState == SELECTED_ABOVE, m_ghostWhich, m_ghostLeaf);
        m_ghostLeaf = nullptr;   // 鎵€鏈夋潈宸蹭氦缁?MainControl锛堝け璐ユ椂瀹冭礋璐ｉ噴鏀撅級
        m_ghostWhich = 0;
        m_ghostMnu = -1;         // 涓嬫鎷栧姩閲嶆柊濉竴鏋氳崏绋垮彾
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
    // 鈼団枹锛堟彃鍒板厓浠跺墠/鍚庯級锛氶瑙堥€夌殑鍏冧欢涓庢柟浣嶅氨鏄惤鍦版柟浣嶏紝鐩存帴鎸夊畠璁惧厜鏍?
    // 閫変腑锛屼笉鍐嶈蛋 MoveCursorMouseClick 鐨勫嚑浣曞弽鎺ㄢ€斺€斿悓鏍肩偣鍑诲湪閭ｈ竟鐨?
    // decideX/decideY 杩樹細鎺轰笂涓嬪姞鏉冿紙杩戜笂涓嬬紭鐨勭偣鍑讳細绠楁垚 ABOVE/BELOW 骞惰仈
    // 鏂逛綅锛夛紝涓庨瑙堢敾鍑烘潵鐨?鈼団枹 瀵逛笉涓娿€傛病鍛戒腑鎻掑叆鐐圭殑鎯呭舰鎵嶅洖钀借€佽矾寰勩€?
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
        // 鍙橀噺琛ㄦ嫋杩涙潵鐨勬搷浣滄暟锛氳惤鐐规彃甯稿紑瑙︾偣锛堟湯绔惤绾垮湀锛夛紝鍚嶅瓧涓€娆″啓杩涘幓
        const QByteArray operand = payload.operand.toUtf8();
        _control->DropOperandAtCursor(operand.constData());
    }
    if(!m_dropCell.isEmpty())
        m_dropCell = QRect();   // 钀界偣棰勮鏀跺伐锛堜笅闈㈢殑 repaint 涓€骞跺埛鎺夛級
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
void DrawWidget::DrawComments(PainterPtr Hcr, int cx, int cy, const char *str,
                              BOOL powered, int nameYOffset)
{
    PoweredText(Hcr, powered);
    auto s=_control->GetSimulate();
    if(s!=nullptr){
        auto disp=s->GetName(const_cast<char*>(str));
        std::string comm;
        comm+='\x03';
        comm+=disp;
        int extra = LdmPosWidth() - GetUtf8LetterNumber(disp);
        DrawChars(Hcr, cx + (extra/2), cy + (LdmPosHeight()) - 1, comm.c_str(), powered,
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
    int extra = LdmPosWidth() - FormattedStrlen(str);
    PoweredText(Hcr, powered);
    if(isName)
        NameText(Hcr,powered);
    DrawChars(Hcr, cx + (extra/2), cy + (LdmPosHeight()/2) - 1, str, powered,
              isName ? nameYOffset : 0);
    if(isName){
        DrawComments(Hcr,cx,cy,str,powered, nameYOffset);
    }
    if(isName)
        BodyText(Hcr,powered);
    // 鏈０鏄庡彉閲忥細鍚嶅瓧搴曚笅鐢讳竴閬撶孩鑹叉尝娴嚎锛堢敾鍦ㄦ枃瀛椾箣鍚庯紝鍏嶅緱琚悗缁у厓浠剁殑
    // 瀵肩嚎鍘嬩綇锛夈€俿tr 閲屽彲鑳藉甫 \x01..\x03 杩欑被鏍煎紡鎺у埗瀛楄妭锛屽搴︿笌鍒ゅ畾閮芥寜
    // FormattedStrlen 鐨勫彛寰勶紙璺宠繃鎺у埗瀛楄妭銆乁TF-8 鎸夊瓧绗﹁锛夈€?
    if(isName)
        DrawUndeclaredUnderline(Hcr, cx + (extra/2), cy + (LdmPosHeight()/2) - 1, str,
                                nameYOffset);
}

// 鎿嶄綔鏁板悕搴曚笅閭ｉ亾绾㈣壊娉㈡氮绾裤€傜敾甯冩槸鑷粯鐨勫瓧绗︽爡鏍硷紝娌℃湁 QTextCharFormat
// 鍙敤锛屽彧鑳芥寜瀛楃瀹藉害鎶婂悕瀛楃殑鍍忕礌鐭╁舰绠楀嚭鏉ュ啀鎵嬬粯姝ｅ鸡銆?
void DrawWidget::DrawUndeclaredUnderline(PainterPtr Hcr, int cx, int cy, const char *str,
                                         int yPxOffset)
{
    if(m_undeclared.isEmpty() || str == nullptr) return;
    if(!IsUndeclaredName(str)) return;

    const int cells = FormattedStrlen(str);
    if(cells <= 0) return;
    // 鍚嶅瓧鍙敾鍦ㄦ湰鍏冧欢杩欎竴鏍奸噷锛涙瘮涓€鏍煎鏃舵寜鏈牸瑁佹帀锛堣秴瀹藉悕瀛楃殑鍏朵綑閮ㄥ垎
    // 鐢辫皟鐢ㄥ鐨勬埅鏂粯鍒惰礋璐ｏ級
    const int shown = qMin(cells, LdmPosWidth());
    const qreal x0 = cx*LdmFontWidth() + LdmXPadding();
    const qreal x1 = (cx + shown)*LdmFontWidth() + LdmXPadding();
    // 鍚嶅瓧鐢诲湪 (LdmPosHeight()/2 - 1) 閭ｄ竴琛岋紝娉㈡氮绾垮帇鍦ㄨ琛屽簳娌夸箣涓?
    const qreal y = (cy + 1)*LdmFontHeight() + LdmYPadding() - 1.0 + yPxOffset;
    const qreal w = x1 - x0;
    if(w <= 0) return;

    Hcr->setRenderHint(QPainter::Antialiasing, true);
    // 娉㈡氮绾块鑹茶蛋閰嶈壊琛紙缂栬緫鍣?鏈０鏄庡彉閲?瑙掕壊鍙鐩栵紱鐙珛浣跨敤鏃剁敱
    // SetSyntaxHighlightingColours 濉唴缃厹搴曞€硷級
    Hcr->setPen(QPen(QColor(HighlightColours.errText), 1.4));
    QPainterPath path;
    const qreal amp = 1.0, period = 4.0;   // 4px 涓€涓尝锛岃寰楁竻鍙堜笉鍍忕渷鐣ュ彿
    for(int px = 0; px <= int(w); ++px) {
        const qreal py = y + qSin(qreal(px) * 2.0 * M_PI / period) * amp;
        if(px == 0) path.moveTo(x0, py);
        else path.lineTo(x0 + px, py);
    }
    Hcr->drawPath(path);
    Hcr->setRenderHint(QPainter::Antialiasing, false);
    Hcr->setPen(QPen(HighlightColours.def));   // 浜ゅ洖璧扮嚎绗?
}

bool DrawWidget::IsUndeclaredName(const char *name) const
{
    if(m_undeclared.isEmpty() || name == nullptr || name[0] == '\0') return false;
    return m_undeclared.contains(QString::fromLatin1(name).toLower());
}

// 鏈懡鍚嶆搷浣滄暟鐨勫崰浣嶆枃鏈紙CODESYS 寮?"???"锛夛細鍙奖鍝嶇粯鍒跺眰锛屾ā鍨?搴忓垪鍖?缂栬瘧鍏?
// 涓嶆劅鐭?鈥斺€?鍏冧欢閲岀殑鍚嶅瓧浠嶆槸绌轰覆锛岀敱鍙屽嚮寮圭獥琛ュ悕锛堣 contactsdialog/coildialog锛夛紝
// 缂栬瘧鏈熺┖鍚嶆姤閿欙紙瑙?intcode.cpp锛夈€備箣鎵€浠ヤ笉鐩存帴鎶?"???" 鍐欒繘妯″瀷锛氬畠鏄?LT_TEXT
// 涓€绫荤殑缁樺埗鏍囪瀛楃锛岃繘搴忓垪鍖栦細姹℃煋宸ョ▼鏂囦欢涓?IR 绗﹀彿琛ㄣ€?
const char *UnnamedOperandText(const char *name)
{
    return (name != nullptr && name[0] != '\0') ? name : "???";
}

void DrawWidget::SetUndeclaredNames(const QSet<QString> &lowerNames)
{
    if(m_undeclared == lowerNames) return;   // 鍚嶅崟娌″彉灏卞埆浣滃簾鏁村箙缂撳啿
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
    DrawChars(Hcr, cx + (extra/2), cy + (LdmPosHeight()/2), str, after);

    PoweredText(Hcr, before);

    int i=extra/2;
    DrawLineF(Hcr,cx-1,cy + (LdmPosHeight()/2),cx+i-offset,cy + (LdmPosHeight()/2));

    PoweredText(Hcr, after);

    int f=FormattedStrlen(str)+(extra/2);
    int l=totalWidth;

    DrawLineF(Hcr,cx+f-1+offset,cy + (LdmPosHeight()/2),cx+l-1,cy + (LdmPosHeight()/2));
}

//-----------------------------------------------------------------------------
// Draw a string, centred in the space of a single position, with en dashes on
// the left and right coloured according to the powered state. Draws on the
// middle line.
//-----------------------------------------------------------------------------
void DrawWidget::CenterWithWires(PainterPtr Hcr, int cx, int cy, const char *str,
                                 BOOL before, BOOL after, qreal offset)
{
    CenterWithWiresWidth(Hcr, cx, cy, str, before, after, LdmPosWidth(), offset);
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
    // 鍙彉鍒楀锛氭寜**閫昏緫鍒?*璧板埌琛屽熬鍏冧欢鐨勫垪锛堝～鍏呮牸鏁颁笉闅忔敹绐勮€屽彉锛夛紱姣忎釜濉厖鏍?
    // 鐨勭墿鐞嗗搴﹀彇鍒楄〃锛堝畠浠病琚换浣曟柟鍧楄鐩栵紝鎭掍负鏁存牸锛夈€傛敹绐勭渷涓嬬殑鐗╃悊瀹藉害鍦?
    // 寰幆鍚庤ˉ涓€娈?鍚告敹绾?锛岃灏惧厓浠朵粛钀藉湪鎭掔瓑浣嶇疆锛堜笌鍏朵粬姊骇鐨勮灏惧厓浠跺榻愶級銆?
    const int gTarget = ColsAvailable - thisWidth;
    for(int gx = LogicalColAt(*cx); gx < gTarget; gx++) {
        int gy = *cy/LdmPosHeight();

        if(CheckBoundsUndoIfFails(gx, gy))
            return FALSEQ;

        if(DM_OUT_OF_BOUNDS(gx, gy)) {
            ReportRungTooWideOnce(gx, gy);
            return FALSEQ;
        }
        DisplayMatrix[gx][gy] = c->GetDisplayMatrixFiller();
        DisplayMatrixWhich[gx][gy] = ELEM_PADDING;

        // 濉厖鏍艰蛋绾匡細鍙崇鏀跺埌鏈牸鏈瓧绗︼紙*cx+瀹?1锛夈€傛鍓嶇敾鍒?
        // *cx+瀹斤紙瓒婂嚭 1 瀛楃锛夛細涓庡悗缁у厓浠跺乏寮曠嚎璧风偣锛坈-1 = 鏈牸鏈瓧绗︼級
        // 宸?8px 涓嶉噸鍚堬紝杩炴帴鐐瑰幓閲嶄笉鎷紝鑺傜偣鑿卞舰鎴愬鍑虹幇锛?杩欓噷鏈変袱涓?锛夈€?
        const int wcell = ColStart(gx + 1) - ColStart(gx);
        DrawLine(Hcr,*cx-1,*cy + (LdmPosHeight()/2),*cx+wcell-1,*cy + (LdmPosHeight()/2));
        *cx += wcell;
        cx0 += wcell;
    }
    if(m_useColTable) {
        // 鍚告敹绾匡細琛屽熬鍏冧欢鐨勫垪璧风偣 ColStart(gTarget) 姣旀亽绛変綅缃?gTarget*LdmPosWidth()
        // 闈犲乏澶氬皯锛屽氨琛ヤ竴娈电函姘村钩瀵肩嚎澶氬皯锛屽苟鎶婅〃閲岃繖涓€鍒楀強涔嬪悗鏁翠綋鍙崇Щ鍚屾牱鐨勯噺銆?
        const int ext = gTarget*LdmPosWidth() - ColStart(gTarget);
        if(ext > 0 && LogicalColAt(*cx) == gTarget) {
            DrawLine(Hcr, *cx - 1, *cy + (LdmPosHeight()/2),
                     *cx + ext - 1, *cy + (LdmPosHeight()/2));
            *cx += ext;
            cx0 += ext;
            for(int g = gTarget; g <= DISPLAY_MATRIX_X_SIZE; g++)
                if(g >= 0) m_curCols[g] += ext;
        }
    }

    // 閫夌嚎鏈熼棿鍏冧欢閫変腑鎬佹暣浣撹浣嶏細涓€娆″彧鐣欎竴鏉￠珮浜紙璧扮嚎锛夈€傛彃鍏ラ敋鐐癸紙鍏夋爣锛?
    // 宸茶 CursorFollowSample 璺熷埌閫変腑绾夸笂锛屽彧鏄厓浠堕珮浜収鏃т笉鐢?鈥斺€?瑙?
    // DrawWidget::mouseReleaseEvent 鐨勫绾跨偣閫夊垎鏀€?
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
        if(strlen(m->dest) > (LdmPosWidth() - 9))
        {
            CenterWithWires(Hcr, *cx, *cy, TOO_LONG, poweredBefore,
                            poweredAfter);
            break;
        }
        else if(strlen(m->src) > (LdmPosWidth() - 9))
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
            buf[1] = 'P';   // IEC 61131-3 搂9 鐨?-(P)-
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
        // 璺宠浆绾垮湀锛氬悕绉板湪涓婏紝绗﹀彿 ">>"锛堜俊鎹风殑 JMP 鏍峰紡锛?
        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, leaf->d.jmp.name, pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, "(>>)", pw, pw);
        break;
    }
    case ELEM_LBL: {
        // 鏍囩锛氬悕绉板湪涓婏紝"LBL" 鏍囪鍦ㄤ笅锛堜笉鐢荤嚎鍦堝姬锛屽彧鍗犱綅鐧昏锛?
        BOOL pw = leaf->poweredAfter;
        CenterWithSpaces(Hcr, *cx, *cy, leaf->d.jmp.name, pw, TRUEQ);
        CenterWithWires(Hcr, *cx, *cy, "--o--", pw, pw);
        break;
    }
    case ELEM_RET: {
        // 杩斿洖绾垮湀锛氱鍙?"RET"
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
        char top[LdmPosWidth()*2-3+2];
        char bot[LdmPosWidth()*2-3];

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

        int extra = 2*LdmPosWidth() - FormattedStrlen(top);
        PoweredText(Hcr, poweredAfter);
        DrawChars(Hcr, *cx + (extra/2), *cy + (LdmPosHeight()/2) - 1, top, poweredAfter);
        CenterWithWiresWidth(Hcr, *cx, *cy, bot, poweredBefore,
                             poweredAfter, 2*LdmPosWidth());
        DrawComments(Hcr,*cx + (extra/2),*cy,leaf->d.math.dest,poweredAfter);
        *cx += LdmPosWidth();

        break;
    }
    default:
        oops();
        break;
    }

    *cx += LdmPosWidth();

    return poweredAfter;
}

//-----------------------------------------------------------------------------
// "闅愯棌榛樿鍙傛暟"鐨勬樉绀哄眰杩囨护锛氬墧闄ゅ疄鍙備负绌虹殑褰㈠弬琛岋紙$wf_ 鍠傚吇绾垮绠楁湁瀹炲弬锛夛紝
// 鐣欑┖璧扮己鐪佺殑褰㈠弬涓嶅崰琛屻€傚彧鍦?hideUnused 寮€鐫€鏃剁敓鏁堬紱StCallPins 鐨勬墍鏈夋秷璐规柟
// 锛圛nsnBoxRows/Cols銆丏rawInsnBox銆佸杺鍏诲榻愶級閮戒粠瀹冨彇琛紝琛屽榻愬張鎸夊舰鍙傚悕鏌?
//锛圫tCallWfPinRow锛夛紝鎵€浠ヨ繃婊ゅ悗琛屽彿鍙樺寲鏄嚜娲界殑銆備唬鐮佺敓鎴愯 mapping锛屼笉鍙楀奖鍝嶃€?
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
// ST_CALL锛圕ODESYS 椋庢牸鏂瑰潡锛夌殑寮曡剼琛細褰㈠弬鍚?+ 鏄犲皠瀹炲弬銆傚舰鍙傝〃鍙栬嚜
// EditorServices 娉ㄥ叆鐨?ST 鐩綍锛涚洰褰曠己澶辨椂閫€鍖栦负 mapping 閲岀殑鏄犲皠瀵?
//锛堝叏閮ㄨ涓鸿緭鍏ュ紩鑴氾級銆?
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
        // 鐩綍椤圭殑寮曡剼琛ㄤ负绌猴紙鑰佺紪杈戝櫒鍙～浜?params锛夎€屽厓浠朵笂鏈夋槧灏勶細閫€鍥炴寜
        // mapping 鐢伙紝鍒妸鏂瑰潡鐢绘垚"涓€涓紩鑴氶兘娌℃湁"鈥斺€旈偅鏍疯 0 鐨勮兘閲忚繘绾夸篃
        // 涓嶇敾锛岃蛋绾跨湅鐫€灏辨槸鏂殑銆?
        if(ins.isEmpty() && outs.isEmpty() && info.inOuts.isEmpty() && !acts.isEmpty())
            break;
        // VAR_IN_OUT锛氳拷鍔犱负宸﹀彸鍚屽悕琛岋紙CODESYS 鍙屼晶寮曡剼锛夛紝涓嶇牬鍧?
        // 琛?0 鑳介噺寮曡剼鐨勬棦鏈夊榻?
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
// 鏂瑰潡鎸囦护鐨勮鏍硷細绫诲瀷鍚?/ 瀹炰緥鍚?/ 寮曡剼琛紙褰㈠弬 + 瀹炲弬锛夈€傚疄鍙備负绌烘椂寮曡剼琛?
// 鍙樉绀哄舰鍙傘€傚畾鏃跺櫒/璁℃暟鍣?ST_CALL 涓哄姛鑳藉潡鏍峰紡锛氬疄渚嬪悕鏄剧ず鍦ㄦ涓婃柟锛岃兘閲?
// 寮曡剼涓?IN/CU/CD 涓?Q锛涙瘮杈?杩愮畻/浼犻€佺瓑涓哄嚱鏁版牱寮忥細鏃犲疄渚嬪悕锛岃兘閲忓紩鑴氫负
// EN/ENO锛屽弬鏁板紩鑴?IN1/IN2/OUT銆傞潪鏂瑰潡鍏冪礌杩斿洖 false銆?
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
        // PT 鎸?*鏍囧噯鏃堕棿鏍煎紡**鐢伙細瀛楅潰閲忎笌鍙橀噺鍚嶅師鏍凤紝鏃у紡瑁告暟瀛楋紙寰锛夋崲绠楁垚
        // T#鈥?鍐嶇敾銆傚師鏉ユ妸瑁告暟瀛楀綋姣銆?=1000 灏辩敾鎴?"%.3f s"锛堝瓨鐨勬槸寰锛?
        // 4000碌s 鐢绘垚 "4.000 s"锛夆€斺€?鏃㈠樊 1000 鍊嶏紝鍐欐硶涔熶笌 CODESYS 涓嶄竴鑷淬€?
        QString pt;
        {
            long long ptUs = 0;
            const LdTime::Kind ptk = LdTime::Resolve(t->delay, &ptUs, nullptr);
            if(ptk == LdTime::Kind::BareNumber)
                pt = QString::fromStdString(LdTime::Text(ptUs));
            else
                pt = QString::fromUtf8(t->delay);   // 瀛楅潰閲?/ 鍙橀噺鍚?/ 鍐欓敊鐨勬枃鏈?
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
        // ENO 寮曡剼淇濈暀浣?*涓嶅甫瀹炲弬灏忔柟鍧?*锛欵NO 灏辨槸鏈鐨勮兘閲忓嚭绾匡紙$rung_top锛夛紝
        // 娌℃湁鐙珛鐨勫彲钀藉湴瀛樺偍浣嶏紙瑙?ldmicro.h 鐨?
        //  涓婃柟璇存槑锛夈€?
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
        // RS 澶嶄綅浼樺厛瑙﹀彂鍣ㄣ€侲N/ENO 鏄?CODESYS 寮忕殑鍙€変慨楗扮锛屼袱绉嶆憜娉曪細
        //  路 甯?EN/ENO锛氳 0 = EN 鍏?/ ENO 鍑猴紝SET銆丷ESET 鍦ㄤ笅闈袱琛岋紱
        //  路 涓嶅甫锛坣oEN锛夛細EN/ENO 閭ｄ竴琛屾暣涓秷澶憋紝绗竴涓?
        //  SET 椤跺埌
        //    琛?0 = 姊骇绾夸笂锛堟绾х嚎鐩存帴鎺ヨ繘 SET锛孲ET 涓嶅啀鏈夎嚜宸辩殑瀹炲弬鏂瑰潡锛夛紝
        //    Q 钀藉湪鍚屼竴琛屻€佹妸姊骇绾垮甫鍚戝彸鏂癸紝绫诲瀷鍚嶆敼鐢诲埌妗嗕綋涓婃柟銆?
        //    浜х爜鍚屾簮锛氭鏃?SET 灏辨槸鍏ョ嚎鑳介噺锛堣 intcode.cpp 鐨?ELEM_RS锛夈€?        *type = "RS";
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
// 鏂瑰潡鍗犵敤鐨勬绾ц鏁?= 瀹炰緥琛?鏈夊疄渚嬪悕鏃? + max(鍏?鍑? 寮曡剼琛岋紱闈炴柟鍧椾负 0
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

// 鏂瑰潡鍒楁暟锛? 鍒楁浣擄紱琛?0 浠ュ杩樻湁鍊艰緭鍑哄紩鑴氾紙ET/CV/OUT 绛夛紝闇€鍦ㄦ澶?
// 棰勭暀鏄剧ず鍊?鏀惧彉閲忕殑灏忔柟鍧椾綅缃級鏃跺姞瀹?1 鍒?
int DrawWidget::InsnBoxCols(int which, ElemLeaf *leaf)
{
    QString type, instance;
    QList<QPair<QString, QString>> ins, outs;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) return 0;
    // 姊骇琛屾憜娉曪紙RS 鏃?EN/ENO锛夊彧鍓╀竴涓?
    //  杈撳嚭 Q锛堢敾鎴愪竴娈电函瀵肩嚎锛屾病鏈夋澶?
    // 灏忔柟鍧楋級锛屼笉闇€瑕佺 3 鍒楋細鎸?2 鍒楃櫥璁帮紝涓庡叾瀹冨崟杈撳嚭鏂瑰潡涓€鑷淬€備互鍓嶅己鍒?3 鍒?
    // 浼氳妗嗗悗鍒板悗缁у厓浠朵箣闂寸┖鍑虹害 40 瀛楃鐨勫绾匡紙妗嗕綋鍙湁 ~10 瀛楃瀹斤級銆?
    // 鎻掑叆鍒荤嚎璐寸敾鍑烘潵鐨勬缂橈紙InsnBoxContentC锛夛紝涓庣櫥璁板垪鏁版棤鍏炽€?
    return (outs.size() > 1) ? 3 : 2;
}

// 鎸囦护鐩?鍐呭瀹?锛堝瓧绗﹀垪锛夛細DrawInsnBox 鐢诲嚭鏉ョ殑妗嗗绠楀紡 鈥斺€?鎻掑叆鏍囪/
// 鎻掑叆鍒荤嚎/鎷栧姩寮曞绾胯璐?*鐢诲嚭鏉ョ殑**妗嗙紭锛堢洅鎸夊唴瀹规敹瀹藉悗锛岀櫥璁板
// InsnBoxCols脳POS_WIDTH 鐨勫彸缂樻诞鍦ㄩ鐣欒鍑虹殑绌哄綋閲岋級銆傝 0 鐨勮緭鍑烘槧灏?
// 鍙橀噺鐢绘澶栧皬鏂瑰潡锛堜笌琛?>0 杈撳嚭銆佽緭鍏ュ疄鍙傛柟鍧楀悓娆撅級锛屼笉鍗犳鍐呭銆?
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
    return qBound(8, qMax(type.size() + 6, lblRowC + 2), 2*LdmPosWidth() - 4);
}

// 鍦ㄦ嫇鎵戜腑鏌?seek 涔嬪悗鏄惁杩樻湁涓茶仈鍚庣户锛堢敤浜庡喅瀹氭柟鍧楀嚭绾挎槸鍚﹂渶瑕佽烦绾裤€佸嚭绾跨敾鍒?
// 鍚庣户寮曠嚎璧风偣杩樻槸鍙暀涓€娈佃楗扮煭绾匡級銆?
// 杩斿洖 -1=鏈壘鍒帮紱0=鎵惧埌涓旀棤鍚庣户锛?=鏈夊悗缁с€?
// hasTail = "鏈妭鐐规墍鍦ㄥ鍣ㄤ箣澶栬繕鏈夊悗缁厓浠?銆傚繀椤婚€愬眰浼犱笅鍘诲苟璁″叆鍒ゅ畾锛?
// 骞惰仈鍒嗘敮鐨勪笉鏄?鏌ュ畬灏辫蛋"锛屽杺鍏诲苟鑱旂殑鏂瑰潡姝ｆ槸骞惰仈鐨?*鏈€鍚庝竴鍚嶆垚鍛?* 鈥斺€?瀹冨湪
// 骞惰仈鍐呯‘瀹炴病鏈夊悗缁э紝浣嗗苟鑱旀湰韬湪姊骇閲岃繕鎺ョ潃鍒殑鍏冧欢銆傛紡鎺?hasTail锛屾柟鍧楃殑
// 鍑虹嚎灏遍€€鍖栨垚 1.6 瀛楃鐨勮楗扮煭绾匡紙DrawLineNoSpan锛屼笉鐧昏璧扮嚎锛夛紝鍚庣户鍏冧欢鐪嬬潃
// 鏄柇鐨勶紙鐢ㄦ埛锛?杩欎釜 Q 杩炰笉鍒扮嚎 / 鎴戞坊鍔犱竴涓寚浠わ紝杩欓噷鏄柇寮€鐨?锛夈€?
static int StCallFindSuccessor(int which, void *elem, ElemLeaf *seek, bool hasTail)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
        for(int i = 0; i < s->count; i++) {
            // 鏈垚鍛樹箣鍚庤繕鏈夊厔寮燂紙i+1<count锛夋垨鏈眰涔嬪杩樻湁灏撅紙hasTail锛夛紝
            // 瀵规洿娣辩殑鏌ユ壘鑰岃█閮芥槸"瀹瑰櫒涔嬪杩樻湁鍚庣画"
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
        for(int i = 0; i < p->count; i++) {
            // 骞惰仈鎴愬憳涔嬮棿鏄?鎴?鍏崇郴锛屼絾鑳介噺娴佹槸缁忚繃鏈潡缁х画寰€鍚庤蛋鐨勶細鎴愬憳鍙充晶
            // 鐨勫厔寮燂紙鍠傚吇骞惰仈閲屾柟鍧楀氨鎺掑湪鑵夸箣鍚庯級涓庢湰灞備箣澶栫殑鍚庣户閮界畻鍚庣户
            const bool tail = hasTail || (i + 1 < p->count);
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
// 浠?CODESYS 椋庢牸缁樺埗鎸囦护鏂瑰潡锛氭鍐呴琛屼负鍔犵矖鐨勭被鍨嬪悕骞朵笌棣栦釜杈撳叆/杈撳嚭寮曡剼
// 鍚岃锛屽疄渚嬪悕锛堣嫢鏈夛級鏄剧ず鍦ㄦ姝ｄ笂鏂圭殑姊骇闂撮殭鍐咃紱宸︾紭杈撳叆寮曡剼銆佸彸缂樿緭鍑哄紩鑴?
// 锛堟瘡寮曡剼涓€琛岋級銆傞寮曡剼琛屼笌姊骇璐┛绾垮悓琛岋紝鑳介噺绾跨洿杩炶繘妗?鍑烘锛屾棤璺崇嚎銆?
// 鍙緭鍏ョ殑杈撳叆瀹炲弬锛堝畾鏃跺€?璁℃暟鍊?姣旇緝甯告暟绛夛級鎸?CODESYS 鐢诲湪妗嗗宸︿晶銆?
// 鍙冲榻愯创妗嗙紭锛涜 0 鍥犲甫鑳介噺鍏ョ嚎锛屾槧灏勫瀷瀹炲弬锛圫T_CALL锛変互 "褰㈠弬 := 瀹炲弬"
// 鐣欏湪妗嗗唴锛涜 >0 鐨勮緭鍑哄疄鍙傦紙瀛樺叆鍙橀噺锛夋樉绀哄湪妗嗗棰勭暀灏忔柟鍧楀彸渚с€?
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 杩愯鍊艰姱鐗囩殑鏂囨湰閾撅細鍦ㄧ嚎蹇収鐨勬牸寮忓寲鏂囨湰浼樺厛锛堟寜澹版槑绫诲瀷锛孊OOL 鍑?
// TRUE/FALSE銆丷EAL 甯﹀皬鏁般€丼TRING 甯﹀紩鍙凤級锛屾病鏈夋墠鍥炶惤 DescribeForIoList
// 锛圱鈫抦s/s銆丷/X/Y鈫扵RUE/FALSE銆佷綅鍚嶁啋浣嶆祴璇曘€佸叾浣欌啋鍗佽繘鍒讹級銆?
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

// FB 瀹炰緥鎴愬憳寮曡剼锛圫T_CALL 鏂瑰潡锛夛細杩愯鏈熶负姣忎釜瀹炰緥鐧昏 <瀹炰緥>_<鎴愬憳> 妲?
// 锛堣杞芥湡 registerFbInstances锛岀被鍨嬮殢 FB 澹版槑杩?VarTypes锛夛紝鍦ㄧ嚎蹇収鏂囨湰琛ㄦ寜
// 鍚屼竴鍚嶅瓧甯﹀嚭锛圔OOL 鍑?TRUE/FALSE锛夈€傛垚鍛樻Ы鎬绘槸瀛樺湪锛屾槧灏勫彉閲忓彧鍦ㄦ槧灏勪簡鎵?
// 鏈?鈥斺€?寮曡剼鑷繁鐨勫€间紭鍏堬紝鏈懡涓紙鏈湴浠跨湡/杩愯鏈熸湭鐧昏鐨勬垚鍛橈級鍐嶈蛋鏄犲皠鍙橀噺銆?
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
// 杈撳叆瀹炲弬鏄笉鏄?鍙橀噺"銆傚彧鏈夊彉閲忔墠鍦ㄧ洃鎺ф€佸彟閰嶅€艰姱鐗囷紱甯搁噺瀛楅潰閲忥紙6銆?x'銆?
// 2#1010銆乀#1s锛変笌琛ㄨ揪寮忥紙"30 - 0"銆佺Щ浣嶅瘎瀛樺櫒鐨?"arr[0..3]"锛夋樉绀虹殑灏辨槸瀹?
// 鑷繁鍐欏嚭鏉ョ殑鏍峰瓙锛屼笉鍐嶅彟閰嶈姱鐗囥€?
// 鍒ゆ嵁鍒绘剰涓嶆寜"棣栧瓧绗︽槸鏁板瓧鍗冲父閲?锛氭湰宸ョ▼鐨勮澶囧彉閲忓悕浠ユ暟瀛楀紑澶?
// 锛?dIn6銆?dQ8锛夛紝閭ｆ牱鍒や細鎶婂彉閲忓叏婕忔帀銆傛敼涓烘寜**瀛楃闆?*鍒も€斺€?
// 鍙敱瀛楁瘝/鏁板瓧/涓嬪垝绾?鐐圭粍鎴愩€佷笖鑷冲皯鍚竴涓瓧姣嶏紝鎵嶇畻瑁告爣璇嗙锛?
// 鍑虹幇寮曞彿銆?銆佹柟鎷彿銆佽繍绠楃鍗冲瓧闈㈤噺鎴栬〃杈惧紡銆?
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
    return sawLetter ? TRUEQ : FALSEQ;   // 绾暟瀛楁槸甯搁噺瀛楅潰閲?
}

// 杈撳叆瀹炲弬鍊艰姱鐗囷細涓庡疄鍙傛柟鍧椾箣闂寸殑闂撮殭銆佷互鍙婂搴︿笂闄愶紙px锛夈€傝姱鐗囪惤鍦ㄦ澶栧乏渚?
// 閫氶亾閲岋紝涓嶈涓婇檺鐨勮瘽涓€涓暱瀛楃涓插€间細鎶婃暣涓浣撲竴璺帹鍙炽€?
static const qreal INSN_ARG_CHIP_GAP = 4;
static const qreal INSN_ARG_CHIP_MAX_W = 72;

// 鎸囦护鐩掕緭鍑轰晶寮曠嚎闀垮害锛堝瓧绗︼級锛氬€兼柟鍧椾箣鍓嶇殑閭ｄ竴娈点€佷互鍙婃棤鍚庣户鏃惰緭鍑鸿繛鎺ョ殑
// 鍑虹嚎閮界敤瀹冦€?*蹇呴』姣斿弬鏁颁晶寮曠嚎闀?*锛堝弬鏁颁晶鏄?leftC-0.6 鐨勭煭寮曞嚭绾匡紝妗嗗瀹炲弬
// 鏂瑰潡鍓嶇殑鍙闂撮殭绾?0.75 瀛楃锛夛細CODESYS 閲岃緭鍑哄紩鑴氱殑鍙绾挎槑鏄鹃暱浜庡弬鏁板紩鑴?
//锛堝弬鑰冨浘锛氬姛鑳藉潡鍙充晶 Q 鐨勫嚭绾跨害涓ゅ瓧绗︼紝宸︿晶鍙傛暟鍙湁涓€瀛楃锛夛紝姝ゅ墠杈撳嚭渚ф寜
// 0.55 鐢伙紝姣斿弬鏁颁晶杩樼煭锛岀湅鐫€"杈撳嚭绾挎病鍑烘潵"銆?
static const qreal INSN_OUT_LEAD = 1.2;

//-----------------------------------------------------------------------------
// 瑁呴グ鎬х煭鎺ュご锛氬彧钀界瑪銆佷笉鐧昏璧扮嚎娈碘€斺€旂櫥璁颁簡灏变細鍦ㄨ繛鎺ョ偣琛ㄩ噷澶氬嚭绔偣锛?
// 涓庣浉閭诲紩绾跨殑绔偣鐩歌窛鍑犲儚绱犺€屽幓閲嶄笉鎷紙"鑺傜偣鑿卞舰鎴愬鍑虹幇"锛夈€傚儚绱犳槧灏?
// 涓?DrawLineF 鐩稿悓锛?LdmFontWidth()/2銆?LdmFontHeight()/4锛夛紝绔偣浠嶄笌妗嗙紭绮剧‘鐩告帴銆?
//-----------------------------------------------------------------------------
static void DrawLineNoSpan(PainterPtr Hcr, qreal sx, qreal sy, qreal dx, qreal dy)
{
    const qreal x0 = sx * LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2;
    const qreal y0 = sy * LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4;
    const qreal x1 = dx * LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2;
    const qreal y1 = dy * LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4;
    Hcr->drawLine(QLineF(x0, y0, x1, y1));
}

//-----------------------------------------------------------------------------
// 鎸囦护鐩掓宸︾紭锛堝瓧绗﹀垪锛夛細cx+1 璧锋锛堝垪鍐呯暀 1 瀛楃璧扮嚎锛夛紱鏈夋湭鍠傚吇鐨勮緭鍏ュ疄鍙?
// 鏃讹紝瀹炲弬鏂瑰潡鐢诲湪妗嗗乏缂樺锛岄渶瑕佷竴鏉?宸︿晶闅滅 鈫?妗嗙紭"鐨勯€氶亾锛屾宸︾紭鎸夐渶瑕?
// 鍙崇Щ璁╀綅銆傚杺鍏绘ā寮忕殑鍒嗘敮鏀剁嚎锛圖rawElement 鍠傚吇骞惰仈鍒嗘敮锛夊繀椤讳笌 DrawInsnBox
// 鍏辩敤杩欐潯绠楀紡锛氭敹绾胯嫢姝簬绉讳綅鍓嶇殑鑰佹缂橈紝鏀矾鐪嬭捣鏉ュ氨鏄?宸竴鎴病杩涙"
//锛坆oxCx 鍙惈鍒嗘敮瀹藉害锛屼笉鍚繖娈电Щ浣嶏紱trace 瀹炴祴杩?5 瀛楃鐨勯敊浣嶏級銆?
// m_lastInsnBoxRight 鏄粴鍔ㄧ姸鎬侊細璋冪敤鏂归』涓?DrawInsnBox 澶勪簬鍚屼竴娓叉煋鏃跺簭
// 锛堝厛鍒嗘敮鍚庢柟鍧楋紝涓棿涓嶅す鍒殑鎸囦护鐩掔粯鍒讹級锛屼袱杈瑰彇鍊兼墠涓€鑷淬€?
// argWallOut 鍥炰紶閫氶亾鍙冲锛圖rawInsnBox 鏀剧疆妗嗗瀹炲弬鏂瑰潡瑕佺敤鍚屼竴涓暟锛?
// "棰勭暀"涓?鏀剧疆"涓や晶涓嶄竴鑷翠細鎶婄煭鎿嶄綔鏁拌鍒ゆ垚鏀句笉涓嬭€屾尋杩涙鍐咃級銆?
// 閲忓璧扮敾绗斿垏瀹氬瀛椾綋锛涜皟鐢ㄦ柟濡傞渶淇濇寔鐜瀛椾綋璇疯嚜琛屼繚瀛?鎭㈠銆?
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
    // 閫氶亾宸﹀ = 鏈垪璧风偣涔嬪墠鐨勯偅涓瓧绗﹀锛堝墠涓€鍏冪礌鐨勫垪鏈瓧绗?+ 4px锛夈€備互鍓嶅彇
    // "涓婁竴涓柟鍧楃殑鍙崇紭"杩欎釜缁樺埗鏃舵粴鍔ㄧ殑鐘舵€侊紝缁撴灉闅忕粯鍒堕『搴?瑁佸壀鑰屽彉锛涘彲鍙樺垪瀹?
    // 涓嬫柟鍧楀搴︾敱姊骇閲忓闃舵鍐冲畾銆佺敾鐨勬椂鍊欏繀椤诲緱鍒板悓涓€涓€硷紝鎵€浠ユ敼鎴愬彧鍙栧喅浜?
    // 鏈柟鍧楄嚜宸辩殑璧风偣锛堝墠涓€鍏冪礌鎬绘槸姝簬 cx-1 瀛楃锛屼袱鑰呯瓑浠凤級銆?
    qreal argWall = (cx + 1.0)*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2
                    - (2*LdmFontWidth() - 4);
    if(argWallOut) *argWallOut = argWall;
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
    const QFontMetrics fmw(Hcr->font());
    // 鐩戞帶鎬佷笅鍙橀噺鍨嬭緭鍏ュ疄鍙傛梺杈硅繕瑕佸涓€鏍煎疄鏃跺€艰姱鐗囷紙涓庤緭鍑轰晶鍚屾锛夛紝宸︿晶
    // 閫氶亾鎸?瀹炲弬鏂瑰潡 + 闂撮殭 + 鑺墖"鏁翠綋璁╀綅 鈥斺€?涓嶇劧鑺墖浼氬帇鍒版宸︾紭涓娿€?
    Simulate* simo = _control->GetSimulate();
    const bool vals = (simo != nullptr) &&
                      (_control->IsSimulate() || simo->HasMonitorValues());
    qreal widest = 0;
    for(int k = 1; k < ins.size(); k++) {
        // 鏀矾鍠傜潃鐨勫紩鑴氫笉鐢昏嚜宸辩殑瀹炲弬鏂瑰潡锛堟帴绾垮凡鐢绘垚杩涙鐨勫垎鏀嚎锛夛紝瀹藉害涔?
        // 涓嶄负瀹冭浣?鈥斺€?鍠傛病鍠傜湅妯″瀷缁撴瀯锛屼笉鐪嬪疄鍙傚悕鏄笉鏄?$wf_ 寮€澶?
        if(ins[k].second.isEmpty() ||
           _control->GetCircuit()->BoxPinIsFed(leaf, k, ins[k].first) != FALSEQ)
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
        qreal leftPx = leftC*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2;
        qreal needPx = argWall + 6 + widest;
        if(needPx > leftPx)
            leftC += ceil((needPx - leftPx) / LdmFontWidth());
    }
    return leftC;
}

//-----------------------------------------------------------------------------
// 鎸囦护鐩掑紩鑴氳璺濓紙瀛楃琛岋級锛欳ODESYS 绱у噾妯″紡銆傚紩鑴氫笉鍐嶅崰婊℃暣涓绾у崟浣?
// 锛圥OS_HEIGHT=3 琛?寮曡剼锛夛紝鏀逛负 2 琛?寮曡剼锛涜 0 浠嶆槸姊骇鑳介噺琛岋紙wireRow =
// textRow+1 鐨勭害瀹氫繚璇侀琛岃蛋绾夸笌鐩搁偦鍏冧欢瀵肩嚎鍚屼竴鍍忕礌闈級锛岀洅搴曡创浣忔湯寮曡剼銆?
// 鍙敹缁樺埗楂樺害锛氶鐣欏竷灞€鍗曚綅锛圛nsnBoxRows/CountHeightOfElement/鏄剧ず鐭╅樀
// 鐧昏锛変笉鍙橈紝鍛戒腑/鎻掑叆/鍠傚吇棰勭暀浠嶆寜鏁村崟浣嶈蛋銆傚杺鍏绘敮璺殑琛岀畻寮忎笌瀹冨悓婧?
// 锛圗LEM_PARALLEL_SUBCKT 鍠傚厖鍒嗘敮澶勭殑 *cy/姹囨祦绔栫嚎/鏀剁嚎锛夛紝涓ゅ蹇呴』涓€璧锋敼銆?
//-----------------------------------------------------------------------------
// 琛岃窛甯搁噺 INSN_PIN_PITCH 宸插墠绉诲埌鏂囦欢澶达紙FEED_LEG_COL 鏃侊級锛孋ountHeightOfElement
// 鐨勮溅閬撹鍒嗛厤涔熻鐢ㄥ畠銆?
//-----------------------------------------------------------------------------
// 椤跺眰鎸囦护鐩掔殑鐗╃悊瀹藉害锛堝瓧绗︼級銆傜櫥璁板 InsnBoxCols*LdmPosWidth() 鏄寜"鏈€鍧忔儏鍐?
// 鐣欑殑锛堟澶栧疄鍙傞€氶亾 + 妗?+ 鍑虹嚎 + 妗嗗鍊兼柟鍧楋級锛屾鎸夊唴瀹规敹绐勫悗杩欎簺绌哄綋鍦ㄧ敾闈笂
// 灏辨槸涓€澶ф埅瀵肩嚎銆傞《灞傛柟鍧楋紙姊骇涓茶仈閾句笂鐨勶級鏀规寜瀹冨疄闄呰鐨勫搴︽帹杩?cx锛?
//   妗嗗乏缂樿浣嶏紙InsnBoxLeftEdgeC锛屽惈妗嗗瀹炲弬鏂瑰潡锛?
// + 妗嗗唴瀹瑰锛圛nsnBoxContentC锛? 1
// + 鍑虹嚎澶达紙INSN_OUT_LEAD+0.4锛屼粎鏈?
// BOOL 杈撳嚭鏃讹級鎴栨澶栧€兼柟鍧楋紙鍙栧ぇ鑰咃級
// + 1 瀛楃瀵肩嚎鎺ュ悗缁с€?
// 澶瑰埌 [LdmPosWidth()+1, 鐧昏瀹絔锛氫笉浼氭瘮鐧昏瀹芥洿瀹斤紝涔熶笉鑷充簬绐勮繃涓€鏍笺€?
// 鐧昏鐨勯€昏緫鍒楁暟锛堟樉绀虹煩闃甸噷鍗犲嚑鏍硷級涓嶅彉锛屽懡涓?鎻掑叆/骞惰仈瀵归綈鐨勯€昏緫鐓ф棫锛屽彧鏄?
// 鏍?鈫?鍍忕礌鎹㈢畻杩囨绾х殑鍙彉鍒楀琛紙Circuit::ColPhys锛夈€?
// 鍊兼柟鍧楀搴︽寜鏂囨湰闈欐€佷及绠楋紙涓嶅惈鐩戣鍊硷級锛岄伩鍏嶅竷灞€闅忕洃瑙嗘€佽烦鍔紱鐩戣鎬佺殑鍊艰姱鐗?
// 姣斾及绠楀鏃惰惤杩涘悗缁у厓浠跺墠闈㈢殑瀵肩嚎鍖猴紙鈮? 瀛楃 + 鏂瑰潡鑷甫鐨勭┖闅欙級銆?
// 涓庢槸鍚﹁瑙嗗彛瑁佸壀鏃犲叧锛堝喅瀹氬悗缁у厓浠剁殑浣嶇疆锛夈€?
//-----------------------------------------------------------------------------
int DrawWidget::InsnBoxPhysWidth(PainterPtr Hcr, int which, ElemLeaf *leaf,
                                 int cx, int cols)
{
    const int regW = cols*LdmPosWidth();
    QString type, instance;
    QList<QPair<QString, QString>> ins, outs;
    if(!InsnBoxSpec(which, leaf, &type, &instance, ins, outs)) return regW;

    const qreal leftC = InsnBoxLeftEdgeC(Hcr, which, leaf, cx);
    const int contentC = InsnBoxContentC(which, leaf);
    const qreal boxRightRel = (leftC - cx) + contentC + 1.0;   // 妗嗗彸缂樼浉瀵?cx

    const bool hasRungOut = (BoxHasBoolOutput(which, leaf) != FALSEQ);
    const int outConnRow = (which == ELEM_ST_CALL)
        ? StCallOutConnRow(leaf->d.stCall, outs) : 0;
    qreal trail = hasRungOut ? (INSN_OUT_LEAD + 0.4) : 0.5;
    for(int i = 0; i < outs.size(); i++) {
        if(i == outConnRow && hasRungOut) continue;   // 杩炴帴琛屽彧鐢讳竴娈靛绾?
        if(i == 0 && !hasRungOut) continue;           // 鍘?ENO 鍚庣殑绌鸿涓嶇敾
        const qreal nameW = outs[i].second.size()*LdmFontWidth();
        // 缂栬緫鎬侊細鏂瑰潡瀹?= 鏂囨湰 + 10锛?6..120锛夛紱鐩戣鎬侊細鍊艰姱鐗?鈮?6) + 鍚嶅瓧骞跺垪
        const qreal px = qMax(qBound<qreal>(26.0, nameW + 10.0, 120.0), 50.0 + nameW);
        trail = qMax(trail, INSN_OUT_LEAD + px/LdmFontWidth() + 0.5);
    }
    const int w = static_cast<int>(std::ceil(boxRightRel + trail + 1.0));
    return qBound(LdmPosWidth() + 1, w, regW);
}

// F5 (CODESYS BoxTreePainter.cs:946-954): worst-case monitor text length per
// variable type -- the chip reserves this width instead of re-flowing as the
// value changes online. Type comes from the IO/variable declaration table.
static int LdWorstChipChars(Circuit *cir, const QString &name)
{
    if(cir == nullptr || cir->Plc() == nullptr) return 6;
    PlcProgram *plc = cir->Plc();
    for(int i = 0; i < plc->io.count; i++) {
        if(name.compare(QString::fromUtf8(plc->io.assignment[i].name),
                        Qt::CaseInsensitive) == 0) {
            switch(plc->io.assignment[i].type) {
                case IO_TYPE_DIG_INPUT: case IO_TYPE_DIG_OUTPUT:
                case IO_TYPE_PENDING: case IO_TYPE_INTERNAL_RELAY:
                case IO_TYPE_VARIABLE_BIT:
                    return 1;    // BOOL: "0"/"1"
                case IO_TYPE_TON: case IO_TYPE_TOF: case IO_TYPE_RTO:
                    return 14;   // "T#12d23h59m59s" worst case
                case IO_TYPE_COUNTER:
                    return 6;    // 16-bit count
                default:
                    return 6;    // INT16 "-32768"
            }
        }
    }
    return 6;
}

void DrawWidget::DrawInsnBox(PainterPtr Hcr, int cx, int cy, int which, ElemLeaf *leaf,
    BOOL poweredBefore, BOOL poweredAfter, int physW)
{
    (void)poweredAfter;
    // 鏈柟鍧楀崰浣嶇殑鐗╃悊鍙崇紭锛堟牸鏈瓧绗︼紝px锛夈€傛棦鏄鍙ｈ鍓殑鍒ゅ畾杈癸紝涔熸槸"涓婁竴鏂瑰潡
    // 鍙崇紭"鐨勭櫥璁板€硷細椤跺眰鏂瑰潡鐨勭墿鐞嗗搴﹀喅瀹氬悗缁у厓浠剁殑浣嶇疆锛屽悗缁ф柟鍧楃殑瀹炲弬閫氶亾
    // 璁╀綅鍙堝彇鍐充簬杩欎釜鍊?鈥斺€?鎵€浠ュ畠蹇呴』涓庢槸鍚﹁瑁佸壀鏃犲叧锛堜袱鏉¤矾寰勫悓涓€绠楀紡锛夈€?
    const qreal cellEndPx = (cx + physW - 1.0)*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2;
    // 銆屽幓鎺?EN/ENO 鍚庨涓?
    //  寮曡剼椤朵笂姊骇琛屻€嶇殑鏂瑰潡锛圧S 鏃?EN/ENO锛岃
    // ldmicro.h 鐨?BoxFirstPinOnRung锛夛細琛?0 灏辨槸 SET/Q 閭ｄ竴琛岋紝绫诲瀷鍚嶆敼鐢诲埌
    // 妗嗕綋涓婃柟銆?
    const bool rungRow = (BoxFirstPinOnRung(which, leaf) != FALSEQ);
    // 瑙嗗彛瑁佸壀锛氭柟鍧楁湰浣撹繛鍚屾澶栧疄鍙傞€氶亾閮藉湪钀界瑪鑼冨洿澶栧氨鏁村潡璺宠繃锛堝紩鑴氳〃/瀹炲弬
    // 鏂囨湰鐨勬嫾瑁呬篃涓嶅仛锛夈€備粛鎸夊悓涓€鍧愭爣鐧昏"涓婁竴鏂瑰潡鍙崇紭"锛屽惁鍒欏悓涓€姊骇鍚庣户
    // 鍏冧欢鐨勫疄鍙傞伩璁╀細璺戝亸銆?
    if(m_cullActive) {
        const qreal boxRight = cellEndPx;
        const int rows = InsnBoxRows(which, leaf);
        // 鍒ゅ畾鐭╁舰蹇呴』缃╀綇鏂瑰潡鐨?*鐪熷疄**鍗犱綅锛氭浣撻珮 rows*LdmPosHeight() 涓瓧绗﹁锛?
        // 涓婃柟鐣欏嚭瀹炰緥鍚嶃€佽 0 鏂囧瓧锛屼笅鏂圭暀鍑鸿灏剧殑杈撳嚭/瀹炲弬鏂瑰潡銆傛棫鍐欐硶鎸?
        // (rows+2) 涓瓧绗﹁绠楋紝琛屾暟涓€澶氫笅鍗婃埅灏辫惤鍦ㄥ垽瀹氫箣澶?鈥斺€?鍒嗗箙閲嶇粯锛堟粴鍔ㄣ€?
        // 灞€閮ㄦ毚闇诧級鍙帇鍒伴偅鍗婃埅鏃舵柟鍧楄鏁村潡璺宠繃锛岃甯﹀彧鍓╄儗鏅壊锛岀湅璧锋潵灏辨槸
        // "鏂瑰潡鍙敾浜嗕竴鍗?銆?
        const qreal topPx = cy*LdmFontHeight() + LdmYPadding() - 2*LdmFontHeight();
        const qreal botPx = (cy + rows*LdmPosHeight() + 1.0)*LdmFontHeight() + LdmYPadding();
        const QRectF guess(cx*LdmFontWidth() + LdmXPadding() - 260.0, topPx,
                           boxRight - (cx*LdmFontWidth() + LdmXPadding() - 260.0) + 160.0,
                           botPx - topPx);
        if(!m_cullRect.intersects(guess.toAlignedRect())) {
            m_lastInsnBoxRight = boxRight;
            m_boxInsRightPx = -1.0;   // 瑙嗗彛澶栨暣鍧楄烦杩囷細娌℃湁鐢诲嚭鏉ョ殑鍑虹嚎绔彲璐?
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
    int instRows = instance.isEmpty() ? 0 : 1;   // 浠呭喅瀹氭槸鍚︾敾瀹炰緥鍚?
    BOOL sim = _control->IsSimulate();
    // 閫夌嚎鏈熼棿鏂瑰潡鐨勯€変腑甯︿篃璁╀綅锛堜笌瑙︾偣/绾垮湀/璧扮嚎鍚屼竴鍙ｅ緞锛?
    BOOL selected = !sim && !HasWireSelection() &&
                    (leaf == _control->GetCircuit()->GetSelected() ||
                     _control->GetCircuit()->IsMultiSelected(leaf));

    // 杩愯鍊艰姱鐗囷紙浠跨湡鎴栧湪绾跨洃鎺ф帹閫佸揩鐓ф椂鏄剧ず锛夛細鍦ㄧ嚎鐩戞帶浼樺厛鐢ㄥ揩鐓ч殢甯у甫鏉ョ殑
    // **鏍煎紡鍖栨枃鏈?*锛堟寜澹版槑绫诲瀷锛孯EAL 甯﹀皬鏁般€丼TRING 甯﹀紩鍙凤級鈥斺€?鏁板€奸€氶亾钀藉湪
    // SWORD 浠跨湡瀛樺偍涓婏紝瀹炴暟浼氳鎴垚鏁存暟锛涙湰鍦颁豢鐪熸病鏈夋枃鏈紝鎵嶈蛋
    // DescribeForIoList锛圱鈫抦s/s銆丷/X/Y鈫扵RUE/FALSE銆佷綅鍚嶁啋浣嶆祴璇曘€佸叾浣欌啋鍗佽繘鍒讹級銆?
    // 鑺墖鏈綋寤跺悗鍒?paintEvent 鏈熬缁樺埗
    Simulate* simo = _control->GetSimulate();
    const bool vals = (simo != nullptr) && (sim || simo->HasMonitorValues());
    // name = 璇ヨ姱鐗囧綊灞炵殑鍙橀噺鍚嶏紙鍙负绌猴級锛氬己鍒?鍑嗗鍊?F 鏍囪鎸夊畠鍒ゅ畾锛岀洃瑙嗘€?
    // 鍙屽嚮涔熸寜瀹冨弽鏌ヨ涓嬪彂鍑嗗鍊肩殑鍙橀噺銆傚瓧闈㈤噺鑺墖锛圗N 閫氭柇鐨?TRUE/FALSE锛夌暀绌恒€?
    const bool monitorReg = _control->IsMonitor();
    auto pushChip = [this, monitorReg](const QRectF& r, const QString& t,
                                       const QString& name = QString()) {
        m_valueChips.push_back(ValueChip{r, t, name});
        if(monitorReg && !name.isEmpty())
            m_monitorValues.push_back(std::make_pair(r, name));
    };
    // 鏃?EN/ENO 鐨?绌鸿兘閲忚"鐗堟湰锛堟瘮杈?鏁板/浼犻€?RANGE/LUT锛夛細棣栬鍙墿绫诲瀷鍚?+
    // 鑳介噺璐┛绾匡紝娌℃湁 ENO 寮曡剼锛屼笉鐢昏兘閲忓€艰姱鐗囥€傛绾ц鎽嗘硶锛圧S 鏃?EN/ENO锛夌殑
    // 琛?0 鏄湡姝ｇ殑 SET/Q 寮曡剼锛屼笉绠?bareRow0锛屽嚭绾胯姱鐗囩収鐢伙紙鍊?= Q锛夈€?
    const bool bareRow0 = !ins.isEmpty() && ins[0].first.isEmpty() &&
                          !outs.isEmpty() && outs[0].first.isEmpty();

    qreal leftC = cx + 1.0;                     // 妗嗗乏缂橈紙鍒楀唴鐣?1 瀛楃璧扮嚎锛?
    qreal rightC = cx + physW - 1.0;            // 妗嗗彸缂橈紙闅忓悗鎸夊唴瀹规敹绐勶級

    // ---- 杈撳叆鎿嶄綔鏁版柟鍧楃殑杩涚嚎閫氶亾 ----
    // 妗嗗乏缂樿浣嶇畻寮忓湪 InsnBoxLeftEdgeC锛堝杺鍏绘ā寮忕殑鍒嗘敮鏀剁嚎鍚屾簮鍏辩敤锛夈€?
    // argSqMinW/argWall 鍚庢鏀剧疆瀹炲弬鏂瑰潡杩樿鐢細argSqMinW 淇濇寔鍚屽€煎父閲忥紝
    // argWall 鐢?helper 鍥炰紶锛堜笌棰勭暀閫氶亾鐢ㄥ悓涓€涓暟锛夈€?
    const qreal argSqMinW = 26;
    qreal argWall = LdmXPadding() - LdmFontWidth() + 9;
    UiPort::SelectObjectQ(Hcr, FixedWidthFont);   // 鍘熻矾寰勫瓧浣撶姸鎬侊細淇濇寔
    leftC = InsnBoxLeftEdgeC(Hcr, which, leaf, cx, &argWall);

    // 鐩掑鎸夊唴瀹规敹锛圕ODESYS 绱у噾寮忥級锛氱畻寮忔娊鍦?InsnBoxContentC锛堟彃鍏ユ爣璁?
    // 鎷栧姩寮曞绾胯创**鐢诲嚭鏉ョ殑**妗嗙紭鏃跺悓婧愬叡鐢級銆傝 0 鐨勮緭鍑烘槧灏勫彉閲忕敾妗嗗
    // 灏忔柟鍧楋紝涓嶅崰妗嗗唴瀹斤紱鐧昏瀹斤紙InsnBoxCols脳POS_WIDTH锛屽惈妗嗗瀹炲弬/鍊兼柟
    // 鍧椾笌鍚庣户閬胯鐨勯鐣欙級涓嶅彉 鈥斺€?鏀剁獎璁╁嚭鐨勯儴鍒嗙敱鍑虹嚎/鍚庣户璧扮嚎琛ヤ笂锛屾绾?
    // 鍗犱綅銆佸懡涓櫥璁颁笌鎻掑叆鍒荤嚎鐓ф棫銆?
    const int contentC = InsnBoxContentC(which, leaf);
    rightC = leftC + contentC + 1.0;            // 妗嗗彸缂樻敹鍒板唴瀹瑰锛堢櫥璁板涓嶅彉锛?
    qreal topC = cy + 0.2;   // 妗嗛《鐣ラ珮浜庨琛屾枃瀛楋紙浼稿叆涓婃柟姊骇闂撮殭锛孋ODESYS 寮忥級
    // 鐩掑簳璐翠綇鏈紩鑴氾細鏈紩鑴氭枃瀛楄 + 1 琛岃蛋绾?+ 0.8 琛屼綑閲忥紙浣欓噺涓庢棫鐗堢浉鍚岋紝
    // 琛岃窛浠?LdmPosHeight() 鏀跺埌 INSN_PIN_PITCH锛岀洅浣撻殢涔嬪彉鐭?鈥斺€?CODESYS 寮忕揣鍑戯級
    qreal botC = cy + (pinRows - 1)*INSN_PIN_PITCH + 1.8;
    // 妗嗙紭鐢ㄤ笌 DrawLineF 鐩稿悓鐨勫瓧绗︹啋鍍忕礌鏄犲皠锛?LdmFontWidth()/2銆?LdmFontHeight()/4锛夛紝
    // 淇濊瘉寮曡剼璧扮嚎绔偣涓庢缂樼簿纭浉鎺ワ紝涓嶇┛杩囪竟妗?
    QRectF box(leftC*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2,
               topC*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4,
               (rightC - leftC)*LdmFontWidth(), (botC - topC)*LdmFontHeight());
    // 妗嗗杈撳嚭/鍙橀噺鏂瑰潡鐨勫彸缂橈紙鍚湪 m_lastInsnBoxRight 閲岋紝渚涘悗缁у厓浠剁殑杈撳叆
    // 瀹炲弬閫氶亾閬胯锛屽厤寰椾袱涓柟鍧楀彔鍦ㄤ竴璧凤級
    qreal outRightMax = box.right();

    QColor fill(HighlightColours.boxFill);      // 鏂瑰潡浣撳～鍏咃紙闅忎富棰橈級
    QColor border(HighlightColours.boxBorder);
    ColorReferanceQ wireCol = HighlightColours.def;
    // 娉ㄦ剰杩欓噷鐢?LiveView 鑰屼笉鏄湰鍑芥暟鐨?sim锛歴im 鍚屾椂鏄?涓嶇敾閫変腑鎬?EN 鑺墖
    // 鍙?TRUE|FALSE 瀛楅潰閲?鐨勯棬鎺э紝鑰屾柟鍧楃殑鑳介噺绾垮湪鏈湴浠跨湡涓庡湪绾跨洃瑙嗕笅閮借
    // 鎸夊緱鐢电潃鑹诧紙鐩戣鎬佺殑瀛楅潰閲忚蛋蹇収鏂囨湰锛岃涓婇潰 vals 鐨勫垽鎹級銆?
    if(LiveView()) {
        wireCol = poweredBefore ? HighlightColours.simOn : HighlightColours.simOff;
    }
    // F1锛圕ODESYS NWLEditor.cs:13201-13218锛夛細EN 寮曡剼涓哄亣鐨勬柟鍧楀浜?鏈娇鑳?鎬侊紝
    // 鐩掑唴寮曡剼鍚?瀹炲弬鏂囨湰鏀圭敤澶辨椿鐏?鈥斺€?涓庤兘閲忕嚎鍚岄棬鎺э紙LiveView锛氭湰鍦颁豢鐪熶笌鍦ㄧ嚎
    // 鐩戣閮界畻锛夛紱琛?0锛圗N/ENO锛変繚鎸佸父鎬佽壊锛孋ODESYS 閲?EN/ENO 涔熶笉鐏般€?
    const bool enInactive = (LiveView() && !poweredBefore
                             && BoxEnPinIsGate(which, leaf) != FALSEQ);

    Hcr->fillRect(box, fill);
    QPen pen(border);
    pen.setWidthF(1.2);
    Hcr->setPen(pen);
    Hcr->setBrush(Qt::NoBrush);
    Hcr->drawRect(box);
    // 閫変腑锛氬彔涓€灞傚拰璧扮嚎閫変腑瀹屽叏鐩稿悓鐨勫崐閫忔槑搴?+ selected 鑹?1px 鎻忚竟锛?
    // 涓嶅啀鍗曠嫭鎹㈠簳鑹?鎻忚竟鑹诧紝鍏嶅緱鏂瑰潡鍜岃Е鐐逛袱濂楅€変腑闀跨浉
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
        // 鍩虹嚎鍙栬璧扮嚎涓婃柟 5px锛氬紩鑴氭枃瀛楀湪鑷韩璧扮嚎鐨勭珫鐩村眳涓綅缃紙CODESYS 寮忥級
        qreal baseY = charRow*LdmFontHeight() + LdmYPadding() + LdmFontHeight() + 1 + dy;
        Hcr->drawText(QPointF(x, baseY), t);
        if(t != s)   // 琚渷鐣ュ彿鎴柇 鈫?鐧昏鎮诞鎻愮ず锛宧over 鍙湅瀹屾暣鍊?
            NoteTip(QRectF(x, baseY - fm.ascent(), w, fm.height()), s);
    };

    if(instRows) {
        // 瀹炰緥鍚嶆樉绀哄湪妗嗘涓婃柟锛圕ODESYS 鍔熻兘鍧楁牱寮忥紝浣嶄簬姊骇闂撮殭鍐咃級
        textOut(cy - 1, instance, HighlightColours.rungNum, false, Qt::AlignCenter,
                box.width() - 8, -8);
    }
    // 绫诲瀷鍚嶅姞绮楀眳涓紝涓庨琛岃緭鍏?杈撳嚭寮曡剼鍚岃锛涙绾ц鎽嗘硶鐨勬柟鍧楄 0 宸茬粡鏄?
    // SET/Q 鏈綋锛岀被鍨嬪悕鏀圭敾鍒版浣撴涓婃柟锛堜笌鍔熻兘鍧楀疄渚嬪悕鍚屾浣嶇疆锛?
    if(rungRow)
        textOut(cy - 1, type, HighlightColours.def, true, Qt::AlignCenter,
                box.width() - 8, -8);
    else
        textOut(cy, type, HighlightColours.def, true, Qt::AlignCenter,
                box.width() - 16);

    // 鏈柟鍧楃殑鍙杺鍏讳綅杈撳叆锛圕ODESYS锛欱OOL 鍙傛暟鑳介€変腑寮曡剼涓婄殑绾垮啀鍔犺Е鐐瑰彉鎴?
    // 鏀矾锛夈€傝繖浜涘紩鑴氱殑寮曠嚎鐢绘垚"鐧昏鍦ㄥ唽鐨勮蛋绾?锛堝彲鐐归€夈€佸彲楂樹寒锛夛紝骞跺湪榧犳爣
    // 鏉惧紑鏃舵妸"鐐瑰疄鍙傛柟鍧?涔熷綋"鐐归偅鏍圭嚎"銆傚垽瀹氫笌浜х爜鍚屾簮锛岃 ldmicro.h銆?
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
        // 棣栧紩鑴氳涓庢绾ц疮绌跨嚎鍚岃锛坈y+1锛夛紝鑳介噺绾跨洿杩炶繘妗嗭紝鏃犻渶璺崇嚎锛?
        // 寮曡剼琛岃窛 INSN_PIN_PITCH锛堢揣鍑戠洅锛夛紝wireRow = textRow+1 浣胯璧扮嚎
        // 濮嬬粓钀藉湪鏂囧瓧琛屼笅鏂?1 琛?鈥斺€?琛?0 浠嶆槸 cy+1锛屼笌鐩搁偦鍏冧欢瀵肩嚎鍚岄潰
        int textRow = cy + i*INSN_PIN_PITCH;
        int wireRow = textRow + 1;
        BOOL first = (i == 0);

        QString inText, outText;
        QRectF inArgBox;          // 杈撳叆鎿嶄綔鏁版柟鍧楋紙涓庤緭鍑轰晶棰勭暀鏂瑰潡瀵圭О锛?
        qreal inNameXOff = 0;     // 妗嗗唴鏂瑰潡鍗犱綅鍚庯紝寮曡剼鍚嶈鍒版柟鍧楀彸渚х殑鍋忕Щ
        if(i < ins.size()) {
            inText = ins[i].first;
            // 鏀矾鍠傜潃鐨勫紩鑴氾紙妯″瀷缁撴瀯璇翠簡绠楋級锛氭帴绾垮凡鐢绘垚杩涙鐨勫垎鏀嚎锛屽紩鑴氳
            // 鍙樉绀哄舰鍙傚悕锛屼笉鍐嶇敾杈撳叆鏂瑰潡 鈥斺€?鍒ゆ嵁涓嶇湅瀹炲弬鍚嶆槸涓嶆槸 $wf_ 寮€澶?
            bool wfFeed =
                _control->GetCircuit()->BoxPinIsFed(leaf, i, ins[i].first)
                != FALSEQ;
            // 琛?0 甯﹁兘閲忓叆绾匡紙ST_CALL 鏄犲皠琛岋級锛屽疄鍙傜暀鍦ㄦ鍐咃紱鍏朵綑琛岀殑瀹炲弬
            // 涓€寰嬬敾杩涜緭鍏ユ柟鍧楋紙涓庤緭鍑轰晶灏忔柟鍧楀乏鍙冲绉帮級锛屼笖鏂瑰潡濮嬬粓鎺掑湪寮曡剼鍚?
            // 鍓嶉潰鈥斺€斿畠灏辨槸浠庤繘绾夸晶鎺ヨ繘鏉ョ殑鍊笺€備紭鍏堟斁妗嗗乏缂樺锛屾斁涓嶄笅锛堣创宸?
            // 姣嶇嚎/琚墠涓€鏂瑰潡鎸℃锛夋墠鏀规斁妗嗗唴锛涗袱澶勯兘鏀句笉涓嬫墠鍥為€€绾枃鏈?
            const qreal sqMinW = argSqMinW, sqMaxW = 120, sqH = 26;
            const qreal sqTop = wireRow*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4 - sqH/2;
            if(!ins[i].second.isEmpty() && !wfFeed && i > 0) {
                UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                QFontMetrics fm(Hcr->font());
                // 娉ㄦ剰锛歸ant 鏄?鎯崇粰鏂瑰潡澶氬"锛屾渶灏忎篃瑕?sqMinW锛屽惁鍒?"1"銆?                // "C1" 杩欑被鐭搷浣滄暟浼氳璇垽鎴愭斁涓嶄笅鑰屾尋杩涙鍐?
                qreal want = fm.horizontalAdvance(ins[i].second) + 10;
                want = qBound(sqMinW, want, sqMaxW);
                qreal outW = qMin(want, box.left() - 6 - argWall);
                if(outW >= sqMinW) {
                    inArgBox = QRectF(box.left() - 6 - outW, sqTop, outW, sqH);
                } else {
                    qreal room = box.width()/2 - 16;      // 宸﹀崐鏍兼枃瀛楀尯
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
            // The mapped output on row 0 (RS's Q -> Y1 etc.) is no longer drawn
            // inside the box as "Y1 := Q": the output-connection row draws a plain
            // wire outside the frame and keeps only the pin name inside the box --
            // CODESYS style (see the row-0 power-wire block below).
        }
        // 琛屽唴宸﹀彸鏂囨湰浜掕锛氭敹瀹藉悗鐩掑唴鍙墿瀹為檯鏂囨湰锛屽悇渚у彲鐢ㄥ = 鐩掑唴瀹?鈭?
        // 瀵逛晶鏂囨湰瀹斤紙绛夊瀛椾綋 8px/瀛楃锛夈€備粛鎸?鐩掑涓€鍗?鎴細鍦ㄦ敹绐勫悗杩囨棭
        // 鎴柇鍗曚晶闀挎枃鏈紙琛?0 鐨?"鍊?:= ENO" 鏄犲皠銆侀暱褰㈠弬鍚嶏級
        // F1锛欵N 鏈娇鑳芥椂闈炶兘閲忚鐨勫紩鑴氬悕/瀹炲弬鏂囨湰鐢ㄥけ娲荤伆锛堣 0 = EN/ENO 涓嶇伆锛?
        const ColorReferanceQ pinTextCol = (enInactive && !first)
            ? HighlightColours.simOff : HighlightColours.def;
        const int inPx = inText.size()*LdmFontWidth();
        const int outPx = outText.size()*LdmFontWidth();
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
                // 鍙杺鍏荤殑浣嶈緭鍏ワ細杩欐潯寮曠嚎鏄?鑳介€変腑銆佽兘鍔犺Е鐐?鐨勭嚎锛圕ODESYS 鐨?                // BOOL 鍙傛暟寮曡剼锛夛紝鎵€浠ョ敾鎴愮櫥璁板湪鍐岀殑璧扮嚎鑰屼笉鏄函瑁呴グ鐭嚎銆?                // 宸茬粡鍠傚吇杩囩殑琛屼笉鐧昏鈥斺€旈偅鏃惰繘绾挎槸宸︿晶鏀矾鎷夎繘鏉ョ殑瀹炵嚎銆?                const bool fed = (i < ins.size()) &&
                                 _control->GetCircuit()->BoxPinIsFed(
                                     leaf, i, ins[i].first) != FALSEQ;
                const qreal yPx = wireRow*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4;
                const qreal xEdge = leftC*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2;
                // 寮曠嚎璧风偣锛氬疄鍙傛柟鍧楃殑鍙崇紭锛堟柟鍧楀湪妗嗗唴鏃堕€€鍥炴缂樺乏渚т竴鐐癸級
                qreal xStart = (inArgBox.width() > 0) ? inArgBox.right()
                                                      : (xEdge - 22.0);
                if(xEdge - xStart < 3.0) xStart = xEdge - 3.0;
                Hcr->drawLine(QLineF(xStart, yPx, xEdge, yPx));
                if(!fed)
                    NotePinWire(yPx, xStart, xEdge, leaf, i);
            } else {
                // 鍙傛暟琛岋細鐭紩鍑虹嚎锛堝紩鑴氬湪妗嗙紭涓婏紝澶栦晶涓嶅啀鎺ョ嚎锛夆€斺€旂函瑁呴グ锛屼笉鐧昏
                DrawLineNoSpan(Hcr, leftC - 0.6, wireRow, leftC, wireRow);
            }
        } else if(first) {
            // 鑳介噺鍏ョ嚎锛氫笌鐩搁偦鍏冧欢鐨勮疮绌跨嚎鍚岃锛岀洿杩炶繘妗嗐€?*涓€涓緭鍏ュ紩鑴氶兘娌℃湁
            // 鐨勬柟鍧椾篃瑕佺敾**锛氬惁鍒欏墠涓€鍏冧欢鐨勮蛋绾挎浜庢缂樹箣鍓嶏紝鐪嬬潃灏辨槸"绾挎柇浜?
            DrawLineF(Hcr, cx - 1.0, wireRow, leftC, wireRow);
        }
        if(inArgBox.width() > 0) {
            // 杈撳叆鎿嶄綔鏁版柟鍧楋細鍏堟秱涓€灞傚簳鑹叉妸韬悗鐨勫绾?姹囨祦绔栫嚎閬綇锛堝惁鍒欏墠
            // 涓€鍏冧欢鐨勫嚭绾垮拰鏀矾姹囨祦绔栫嚎浼氫粠鏂瑰潡涓棿绌胯繃锛岀湅鐫€灏辨槸閲嶅彔锛夛紝
            // 鍐嶆弿杈?+ 鍊煎彸瀵归綈锛涜繃闀垮湪鏂瑰潡鍐呯渷鐣ュ苟鎸傛偓娴彁绀?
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
            Hcr->setPen(QPen(pinTextCol));
            QString full = ins[i].second;
            QString t = fm.elidedText(full, Qt::ElideRight,
                                      static_cast<int>(inArgBox.width() - 8));
            qreal tx = inArgBox.right() - 4 - fm.horizontalAdvance(t);
            qreal baseY = wireRow*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4 + 5;
            Hcr->drawText(QPointF(tx, baseY), t);
            if(t != full)
                NoteTip(QRectF(tx, baseY - fm.ascent(),
                               fm.horizontalAdvance(t), fm.height()), full);
            // 鐧昏鍙屽嚮鍛戒腑琛細杩欎簺瀹炲弬鏂瑰潡鐢诲湪鏄剧ず鐭╅樀鐧昏鏍间箣澶?
            m_argBoxes.push_back(std::make_pair(inArgBox, leaf));
            // 鍙杺鍏讳綅杈撳叆鐨勫疄鍙傛柟鍧楀悓鏃惰繘"寮曡剼寮曠嚎"鍛戒腑琛細鐐瑰畠锛濈偣瀹冮偅鏍圭嚎
            //锛堝弻鍑昏繘缂栬緫浠嶈蛋涓婇潰鐨?ArgBoxAt锛屼袱鑰呭湪榧犳爣浜嬩欢閲屽垎寮€澶勭悊锛?
            if(i > 0 && bitPinFeedable(i) &&
               _control->GetCircuit()->BoxPinIsFed(leaf, i, ins[i].first)
                   == FALSEQ)
                 m_pinArgBoxes.push_back(PinArgBox{inArgBox, leaf, i});
            // 鐩戣鎬侊細鍙橀噺鍨嬭緭鍏ュ疄鍙備篃杩?鍙笅鍙戝噯澶囧€?鍛戒腑琛紙鍙屽嚮寮瑰噯澶囧€兼锛夈€?
            // 鍒ゆ嵁涓庡€艰姱鐗囧悓婧愶紙LdIsVariableOperand锛夆€斺€?甯搁噺瀛楅潰閲忚繍琛屾湡娌℃湁閭ｄ釜
            // 妲藉彲鍐欙紝涓嶇櫥璁般€傛棫鍐欐硶鎸?棣栧瓧绗︽槸鏁板瓧鍗冲父閲?鍒わ紝鎶?1dIn6 杩欑被浠?
            // 鏁板瓧寮€澶寸殑璁惧鍙橀噺鍚嶄竴璧锋尅鍦ㄤ簡闂ㄥ銆?
            if(monitorReg && LdIsVariableOperand(full))
                m_monitorValues.push_back(std::make_pair(inArgBox, full));
            // 鐩戞帶鎬侊細鍙橀噺鍨嬭緭鍏ュ疄鍙傚啀閰嶄竴鏍煎疄鏃跺€艰姱鐗囷紙涓庤緭鍑轰晶鍚屾銆佽蛋鍚屼竴鏉?
            // 鍙栧€奸摼 MonitorPinText锛夛紝鎽嗗湪瀹炲弬鏂瑰潡**澶栦晶**锛堝乏锛夆€斺€?妗嗗閫氶亾鐨?
            // 鎺掑竷椤哄簭涓庤緭鍑轰晶涓€鑷达細鍏堝€笺€佸悗鍙橀噺鍚嶃€傚父閲忓瓧闈㈤噺锛?銆?x'銆?
            // 
            // 涓嶉厤鑺墖锛屽畠鑷繁鍐欏嚭鏉ョ殑鏍峰瓙灏辨槸鍊笺€?
            // 鍙湪瀹炲弬鏂瑰潡钀藉湪妗嗗鏃剁敾锛氭柟鍧楄鎸よ繘妗嗗唴锛堝乏渚ч€氶亾鍏ㄨ鍫垫锛夋椂
            // 鑺墖鏃犲鍙斁锛屽彉閲忓悕浠嶆樉绀哄湪妗嗗唴鏂瑰潡閲岋紝涓嶇‖濉炪€?
            if(vals && LdIsVariableOperand(full) && inArgBox.left() < box.left()) {
                const QString vtext = MonitorPinText(which, instance,
                                                     ins[i].first, full);
                if(!vtext.isEmpty()) {
                    UiPort::SelectObjectQ(Hcr, FixedWidthFont);
                    QFontMetrics fmq(Hcr->font());
                    // 閫氶亾宸茬敱 InsnBoxLeftEdgeC 棰勭暀锛涙澶勫啀鎸?argWall 鍏滀竴娆″簳锛?                    // 鏋佺绐勭殑姊骇閲屽畞鍙埅鏂姱鐗囦篃涓嶅帇鍒板乏杈圭殑鍓嶄竴鍏冧欢鐨勬柟鍧椾笂
                    qreal chipW = qMin<qreal>(INSN_ARG_CHIP_MAX_W,
                                              fmq.horizontalAdvance(vtext) + 10);
                    // F5 (CODESYS BoxTreePainter.cs:946-954): reserve the
                    // worst-case digit count for the variable's type so the
                    // chip stops re-flowing as values change online (BOOL=1,
                    // timers "T#..", words "-32768"). The cap still wins.
                    {
                        const int worstChars =
                            LdWorstChipChars(_control->GetCircuit(), full);
                        chipW = qMin<qreal>(INSN_ARG_CHIP_MAX_W,
                            qMax<qreal>(chipW, worstChars*LdmFontWidth() + 10));
                    }
                    chipW = qMin(chipW, inArgBox.left() - INSN_ARG_CHIP_GAP
                                        - argWall);
                    if(chipW >= 18) {
                        const qreal midY = wireRow*LdmFontHeight() + LdmYPadding()
                                         - LdmFontHeight()/4;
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
            // start (last char of the element cell, cx + boxCols*LdmPosWidth() - 1);
            // it used to be drawn to cx + boxCols*LdmPosWidth(), overshooting by one
            // char so it fell 8px short of the successor lead, pairing up the
            // junction diamonds.
            // With no successor (rung end) stop at a short stub of INSN_OUT_LEAD+0.4
            // chars (longer than the argument-side lead; pure decoration, no
            // registered endpoint).
            const qreal endC = hasSuccessor ? (cx + physW - 1.0)
                                            : (rightC + INSN_OUT_LEAD + 0.4);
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
            // 鑳介噺鍑虹嚎杩欎竴琛屼笉鐢荤洃瑙嗗€艰姱鐗囷細杩欐潯绾垮彧鏄妸鑳介噺閫掔粰涓嬩竴绾э紙鍚庣户
            // 鍏冧欢/绾垮湀锛夛紝寮曡剼涓婂啀鎸備竴鏋?TRUE/FALSE 鏄噸澶嶆樉绀?鈥斺€?鐢ㄦ埛鍙ｅ緞
            // "杈撳嚭绾垮氨涓嶈缁樺埗"銆備笌杈撳嚭鍙傛暟鍒嗗紑锛氬彸渚ч偅浜涘甫瀹炲弬鐨勫紩鑴?
            // 锛圫T_CALL 鐨?Run=Y0_1銆佸畾鏃跺櫒鐨?ET銆佽鏁板櫒鐨?CV锛夌収鏃х敾鏂瑰潡/鑺墖锛?
            // 璧颁笅闈?else if 閭ｄ竴鏀€?
        } else if(i < outs.size() && !(i == 0 && !hasRungOut)) {
            // Data output pins (numeric outputs, plus any output other than the ENO
            // when EN is present). For a box with no BOOL output (hasRungOut false)
            // row 0 is just the empty row left after ENO was removed, and drawing it
            // would add a stray empty box -- skip the whole row; numeric outputs on
            // rows > 0 are drawn as before.
            // 鍊艰緭鍑哄紩鑴氾細鐭í绾胯繛鍒伴鐣欏皬鏂瑰潡锛堟樉绀哄€?鏀惧彉閲忓锛孋ODESYS
            // 寮忥級銆傚凡璁惧彉閲忓悕鏃跺悕瀛楃敾鍦ㄦ柟鍧?*閲岄潰**锛堜笌杈撳叆瀹炲弬鏂瑰潡鍚屾锛?
            // 娑傚簳鑹查伄瀵肩嚎 + 鎻忚竟 + 鐪佺暐鍙锋埅鏂?+ 鎮诞鎻愮ず锛夛紱杩愯鏃舵柟鍧楀彉涓?
            // 瀹炴椂鍊艰姱鐗囷紙瀹氭椂鍣?璁℃暟鍣ㄦ寜鍏冪礌鍚嶅彇 ET/CV锛屽叾浣欐寜鏄犲皠鍙橀噺鍚嶅彇鍊硷級
            UiPort::SetTextColorQ(Hcr, wireCol);
            UiPort::SelectObjectQ(Hcr, FixedWidthFont);
            // 鍊艰緭鍑哄紩鑴氱殑鐭í绾匡細绾楗帮紙杩炲埌棰勭暀灏忔柟鍧楋級锛屼笉鐧昏绔偣鈥斺€?
            // 鐧昏浼氬湪妗嗙紭澶氬嚭瀛ょ珛绔偣鍏艰彵褰?
            DrawLineNoSpan(Hcr, rightC, wireRow, rightC + INSN_OUT_LEAD, wireRow);
            qreal sqL = (rightC + INSN_OUT_LEAD)*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2;
            qreal sqTop = wireRow*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4 - 13;
            QString vtext;
            // 鍊艰姱鐗?鏂瑰潡鐨勫綊灞炲悕锛氬畾鏃跺櫒/璁℃暟鍣ㄦ寜鍏冪礌鍚嶏紙ET/CV 灏辨槸閭ｄ釜瀹炰緥鐨?
            // 鏄剧ず鍊硷級锛屽叾浣欐寜鏄犲皠鍙橀噺鍚嶃€傜洃瑙嗘€佸弻鍑?寮哄埗鏍囪閮界敤瀹冦€?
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
                // F5 (BoxTreePainter.cs:946-954): worst-case width by the
                // chip's variable type, same reserve as the input-side chip --
                // the square must not re-flow as the online value changes
                // (timer ET / counter CV ticking etc.). valName is the chip's
                // owning name (timer/counter instance or the mapped variable).
                {
                    const int worstChars =
                        LdWorstChipChars(_control->GetCircuit(), valName);
                    sqW = qMax(sqW, worstChars*LdmFontWidth() + 10.0);
                }
                pushChip(QRectF(sqL, sqTop, sqW, 26), vtext,
                         sim ? QString() : valName);
                // 鏈夊疄鏃跺€艰姱鐗囨椂鍙橀噺鍚嶅苟鍒楀湪鑺墖鍙充晶锛堝€间笌鍚嶅悓灞忥級
                if(!full.isEmpty()) {
                    UiPort::SetTextColorQ(Hcr, HighlightColours.def);
                    Hcr->drawText(
                        QPointF(sqL + sqW + 4,
                                wireRow*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4 + 5),
                        full);
                }
            } else {
                // 鏃犲€煎彲鏄剧ず锛氬彉閲忓悕鐢昏繘鏂瑰潡鍐咃紱瀹藉害鎸夋枃鏈噺绠楋紝浣嗕笉瓒婅繃鏈?                // 鍏冧欢鍗犵敤鐨勫垪灏撅紙鍏嶅緱鍘嬩綇鍚庣户鍏冧欢鐨勫紩鑴氬尯锛?
                if(!full.isEmpty()) {
                    const qreal room = (cx + physW)*LdmFontWidth()
                                     + LdmXPadding() - sqL - 2;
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
                    qreal baseY = wireRow*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4 + 5;
                    Hcr->setPen(QPen(HighlightColours.def));
                    Hcr->drawText(QPointF(tx, baseY), t);
                    if(t != full)
                        NoteTip(QRectF(tx, baseY - fm.ascent(),
                                       fm.horizontalAdvance(t), fm.height()), full);
                }
            }
            if(outRightMax < sqL + sqW) outRightMax = sqL + sqW;
            // 鐧昏鍙屽嚮鍛戒腑琛細杈撳嚭鏂瑰潡鍚屾牱鍦ㄦ樉绀虹煩闃电櫥璁版牸涔嬪
            m_argBoxes.push_back(std::make_pair(QRectF(sqL, sqTop, sqW, 26), leaf));
        }
    }
    // 閬胯鍩哄噯鍙?妗嗗彸缂樻垨妗嗗杈撳嚭鏂瑰潡鐨勫彸缂?涓洿闈犲彸鐨勯偅涓細鍚庤€呮寫鍑烘澶栵紝
    // 鍚庣户鍏冧欢鐨勮緭鍏ュ疄鍙傞€氶亾瑕佽烦杩囧畠鎵嶇畻鐪熺殑娌￠伄鎸?
    // 娉ㄦ剰锛氳繖閲屼笉鍐嶅彇"妗嗗彸缂?妗嗗鏂瑰潡鍙崇紭"鐨勫疄闄呭€硷紙瀹冮殢鐩戣鍊肩瓑鍙樺姩銆佽瑁佸壀鏃?
    // 鍙堢畻涓嶅嚭鏉ワ級锛屾敼鐢ㄤ笌瑁佸壀璺緞涓€鑷寸殑鐗╃悊鍗犱綅鍙崇紭 鈥斺€?椤跺眰鏂瑰潡鐨勭墿鐞嗗搴︾敱
    // 鍐呭鍐冲畾銆佸悗缁т綅缃緷璧栧畠锛屽竷灞€涓嶈兘闅忓彲瑙佸尯鍩?鐩戣鎬佽€屽彉銆?
    m_lastInsnBoxRight = cellEndPx;
    // 鎻掑叆鐐瑰埢绾匡紙鍙筹級瑕佽创**鐢诲嚭鏉ョ殑**鍑虹嚎绔紝鑰屼笉鏄櫥璁版牸鐨勫彸缂橈細妗嗘寜鍐呭鏀剁獎鍚庯紝
    // 鐧昏鏍煎彸缂樼妗嗚繕鏈変竴澶ф埅绌哄綋锛屽埢绾跨敾鍦ㄩ偅閲屽氨鏄?鎮┖"銆?
    m_boxInsRightPx = qMax(outRightMax,
        hasRungOut ? box.right() + (INSN_OUT_LEAD + 0.4)*LdmFontWidth() : box.right());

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
            return textRow*LdmFontHeight() + LdmYPadding() + LdmFontHeight() + 1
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
                    m_extraUi.push_back(hit);
                }
                // fold toggle at the right margin of the FIRST extra row
                const qreal fy = rowMid(cy + firstExIdx*INSN_PIN_PITCH);
                QRectF fb(box.right() - 30.0, fy - 7.0, 14.0, 14.0);
                Hcr->setPen(QPen(HighlightColours.def, 1.0));
                Hcr->drawRect(fb);
                Hcr->drawText(fb, Qt::AlignCenter,
                              leaf->d.math.extraFold ? QStringLiteral("+")
                                                     : QStringLiteral("-"));
                ExtraUiHit hitF;
                hitF.r = fb; hitF.box = leaf; hitF.kind = 2; hitF.idx = -1;
                m_extraUi.push_back(hitF);
                // "+" add hot zone at the right margin of the LAST extra row
                const qreal py = rowMid(lastRow);
                QRectF pb(box.right() - 16.0, py - 7.0, 14.0, 14.0);
                Hcr->setPen(QPen(HighlightColours.rungNum, 1.2));
                Hcr->drawRect(pb);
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
            Hcr->setPen(QPen(HighlightColours.rungNum, 1.2));
            Hcr->setBrush(Qt::NoBrush);
            Hcr->drawRect(pb2);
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
// DrawLeaf 鐨勫寘瑁咃細鏈彾鐢诲嚭鐨勮蛋绾挎褰掓湰鍙讹紙m_spanOwner 渚涘绾垮垹闄ゅ畾浣嶆敮璺紱
// 骞惰仈缁撴瀯鑷韩鍦?DrawElement 灞傜敾鐨勭嚎鍦ㄥ寘瑁呬箣澶栵紝owner 涓虹┖锛夈€傝繘鍑洪厤瀵?
// 鎭㈠锛屽吋瀹?DrawElement 鈫?DrawLeaf 鐨勯€掑綊銆?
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
// P6a锛氭樉绀虹煩闃电櫥璁扮殑鍞竴瀹炵幇 鈥斺€?鍘?DrawLeafBody 灏鹃儴鐨勭櫥璁板潡鏁存鎼埌杩欓噷锛?
// 涓€瀛楁湭鏀癸紙瓒婄晫/瓒呭妫€鏌ャ€佸彾閿氭牸銆佹寚浠ょ洅瑕嗙洊鏍笺€佹敞閲婃弧琛屻€佸杺鍏昏吙璁╂牸锛夈€?
//
// 涓ゅ璋冪敤锛氬竷灞€璺緞锛圕ommitRungMatrix锛岃惤绗斿墠鎸夊竷灞€浜х墿鎻愪氦锛変笌鏃ц矾寰?
// 锛圖rawLeafBody锛屾湭杩佺Щ姊骇/骞界伒棰勮锛夈€傜煩闃垫槸鍛戒腑/鍏夋爣/鎻掑叆/骞惰仈鍒ゆ柇鐨勭湡鍊艰〃锛?
// "澶氬鍚勫啓鍚勭殑"姝ｆ槸 P6 瑕佹敹鐨勮处 鈥斺€?鐜板湪鍙湁涓€涓骇鍑虹偣銆?
//-----------------------------------------------------------------------------
BOOL DrawWidget::RegisterLeafMatrix(int which, ElemLeaf *leaf, int gx, int gy, int cy0,
                                    int boxRows, int boxCols, int boxGxFirst,
                                    bool *legCellTakenOut)
{
    if(legCellTakenOut) *legCellTakenOut = false;
    if(CheckBoundsUndoIfFails(gx, gy)) return FALSEQ;
    if(DM_OUT_OF_BOUNDS(gx, gy)) {
        ReportRungTooWideOnce(gx, gy);
        return FALSEQ;
    }
    auto& DisplayMatrix=_control->GetCircuit()->GetDisplayMatrix();
    auto& DisplayMatrixWhich=_control->GetCircuit()->GetDisplayMatrixWhich();

    // 鍠傚吇鑵跨殑鍙?*鍙湪鍍忕礌鏁存牸钀藉湪杩欎竴鏍兼椂**鎵嶇櫥璁拌繘鏄剧ず鐭╅樀锛?
    //  - 寮曡剼琛岃窛(2) 姣旂煩闃靛厓绱犺璺?3) 缁嗭紝涓€鏉?rung 琛屼笂鑵跨殑鍏冧欢涓庝富绾胯嚜宸辩殑鍏冧欢
    //    鍏辨牸銆傜櫥璁颁笂鍘伙紝鐐硅繖鏉?rung 璧扮嚎鏃跺弽鏌ュ洖鏉ョ殑灏辨槸涓嬪ご閭ｆ潯鑵跨殑鍏冧欢 鈥斺€?鎻掑叆
    //    鍒荤嚎鎸夊畠鐢诲湪鐨勪綅缃敾锛屼簬鏄窇鍒颁笅闈㈤偅鏉¤吙涓婏紙鐢ㄦ埛锛?鐐瑰嚮 Set 鐨勭嚎锛屾彃鍏ョ偣
    //    鏈夊彲鑳借繕鍦ㄤ笅闈?锛夛紝鎻掑叆鐩爣涔熷彉鎴愰偅鏉¤吙锛?Set 涓嶈兘鎻掑叆 RS"锛夈€?
    //  - 鎵€浠ワ細閿欐媿锛坈y0 涓嶆槸鏁存牸璧风偣锛夊氨鏁存牸涓嶅啓锛岃繖涓€鏍肩暀缁欏畠鐪熸鐨勪富浜猴紙涓荤嚎
    //    鍏冧欢 / 璧扮嚎濉厖鏍硷級锛涙挒涓婂凡鏈夌櫥璁颁篃鐓ф牱涓嶅啓锛堝埆鎶?X1 椤舵帀锛夈€?
    // 鑵胯嚜宸辩殑鍛戒腑銆侀€変腑銆侀敋瀹氥€佸弻鍑荤紪杈戜竴姒傛寜 m_feedLegs 閲岀敾鍑烘潵鐨勫嚑浣曡蛋锛涚櫥璁?
    // 鏍煎彧鍦ㄤ笅闈?琛ユ牸"閲岀粰瀹冧竴涓灏剧┖浣嶅綋鎶婃墜锛圫electElement/FindSelected 鐢級銆?
    const bool legLeaf = (m_feedLegRow >= 0);
    const bool legCellAligned = (cy0 % LdmPosHeight()) == 0;
    const bool legCellTaken = legLeaf &&
        (!legCellAligned || DisplayMatrix[gx][gy] != nullptr);
    if(legCellTakenOut) *legCellTakenOut = legCellTaken;

    if(!legCellTaken) {
        DisplayMatrix[gx][gy] = leaf;
        DisplayMatrixWhich[gx][gy] = which;
    }

    if(boxRows > 0) {
        // 鎸囦护鏂瑰潡鍗?InsnBoxCols 鍒楋紙2 鎴?3锛壝?boxRows 琛岋細瑕嗙洊鍒扮殑鏄剧ず鐭╅樀
        // 鍗曞厓鍏ㄩ儴鐧昏锛屼緵鐐归€?鍏夋爣/骞惰仈杩炵嚎鍒ゆ柇
        int gxBox = boxGxFirst;
        int gyBox = gy;
        for(int r = 0; r < boxRows; r++) {
            for(int cc = 0; cc < boxCols; cc++) {
                int gxx = gxBox + cc;
                int gyy = gyBox + r;
                if(gxx >= 0 && gxx < DISPLAY_MATRIX_X_SIZE &&
                   gyy >= 0 && gyy < DISPLAY_MATRIX_Y_SIZE) {
                    // 鑵块噷鐨勬柟鍧楋紙鍠傚吇鏀矾涓婂啀鎸備竴涓寚浠ょ洅锛夊悓涓€鏉¤鐭╋細閿欐媿涓嶇櫥璁般€?                    // 涔熶笉璁搁《鎺変富绾垮厓浠讹紙瑙佷笂闈?legCellAligned 鐨勮鏄庯級
                    if(legLeaf && (!legCellAligned ||
                                   DisplayMatrix[gxx][gyy] != nullptr)) continue;
                    DisplayMatrix[gxx][gyy] = leaf;
                    DisplayMatrixWhich[gxx][gyy] = which;
                }
            }
        }
    }

    if(which == ELEM_COMMENT) {
        // 娉ㄩ噴妯摵鏁磋鏄?*鐢绘硶**锛屾樉绀虹煩闃靛嵈鍙湁 32 鍒楋細鐧昏鍙兘鍒拌〃瀹戒负姝€?
        // ColsAvailable 鏄竷灞€瀹藉害锛堝彇"鏈€瀹戒竴琛?涓?灞忓箷杩樻斁寰椾笅鍑犲垪"鐨勮緝澶ц€咃級锛?
        // 缂╁皬瑙嗗浘鏃惰兘杩滆秴 32 鈥斺€?鍘熸潵杩欎釜寰幆鐓у畠璺戯紝鏄洿鎺ヨ俯鏁扮粍瓒婄晫銆?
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
// P6a锛氬竷灞€璺緞鐨勭櫥璁版彁浜ゃ€傛瘡甯ф瘡姊骇涓€閬嶏紙鐭╅樀姣忓抚鏁村箙閲嶅缓锛岀紦瀛樺懡涓篃寰楁彁浜わ級锛?
// 涓庤惤绗旀棤鍏堝悗渚濊禆銆傛湁涓€鏍艰Е鍙戣秺鐣?瓒呭灏辨暣绾ф爣 bailed 璁╃粰鏃ц矾寰勶細閭ｆ璋冪敤浼氭挙閿€
// 缂栬緫锛岀煩闃典笉鑳戒竴鍗婃潵鑷竷灞€銆佷竴鍗婃潵鑷惤绗斻€?
//-----------------------------------------------------------------------------
bool DrawWidget::CommitRungMatrix(int rungIndex)
{
    if(rungIndex < 0 || rungIndex >= (int)m_rungLayouts.size()) return false;
    LdRungLayout &L = m_rungLayouts[rungIndex];
    if(L.bailed) return false;
    for(size_t k = 0; k < L.cells.size(); k++) {
        const LdCell &c = L.cells[k];
        if(c.gx < 0 || c.gy < 0) continue;   // 瀹瑰櫒锛堝苟鑱?涓茶仈缃戯級涓嶈繘鐭╅樀
        if(!RegisterLeafMatrix(c.which, c.leaf, c.gx, c.gy, c.cy,
                               c.boxRows, c.boxCols, c.boxGxFirst, nullptr)) {
            L.bailed = true;
            return false;
        }
    }
    return true;
}

//-----------------------------------------------------------------------------
// P6b锛氬菇鐏甸瑙堢殑鐧昏琛ㄥ揩鐓э紙鍏ㄩ儴 9 寮?+ 閬胯鍩哄噯鏍囬噺锛夈€傝繖浜涜〃鍦ㄧ粯鍒舵湡閮芥槸
// append-only锛岀敾瀹屾妸闀垮害鎴洖鍘熸牱灏辩瓑浜?骞界伒娌＄敾杩? 鈥斺€?姣旈€愪釜鐧昏鐐瑰姞瀹堝崼鍙潬锛?
// 浠ュ悗鏂板涓€寮犺〃锛岃繖閲岃嚜鍔ㄨ鐩栵紝涓嶄細鍥犱负蹇樺姞瀹堝崼鑰岀暀涓嬩竴涓偓鍨傚懡涓」銆?
// 锛坢_rungHeaders 鐢辨暣骞呴噸寤?assign()銆佸菇鐏典笉纰帮紝璁颁笅鏉ュ彧鏄繚鎸佸彛寰勪竴鑷淬€傦級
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
    s.lastInsnBoxRight = m_lastInsnBoxRight;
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
    m_valueChips.resize(s.valueChips);
    m_monitorValues.resize(s.monitorValues);
    m_rungHeaders.resize(s.rungHeaders);
    m_toolTips.resize(s.toolTips);
    m_lastInsnBoxRight = s.lastInsnBoxRight;
}

//-----------------------------------------------------------------------------
// P6c锛? 寮犵櫥璁拌〃鐨勫敮涓€娓呯┖鐐癸紙鍙湪鏁村箙閲嶅缓瓒熻皟鐢級銆傛竻鍗曚笌 SaveRegSizes 涓€涓€
// 瀵瑰簲锛氫互鍚庢柊澧炰竴寮犵櫥璁拌〃锛屼袱澶勪竴璧峰姞銆傛紡娓呬竴寮犲氨鏄?which 鍦ㄣ€乴eaf 绌?閭ｇ被娈嬫牸
// 锛堢敤鎴峰疄娴嬭繃锛氬杺鍏绘敮璺敓鎴愬悗鐐圭嚎闂€€锛夛紱婕忎簡璋冪敤鏂圭殑鎴柇锛岃〃浼氫竴杞疆鍙橀暱銆?
//-----------------------------------------------------------------------------
void DrawWidget::ClearRegistries(int numRungs)
{
    m_valueChips.clear();      // 杩愯鍊艰姱鐗囨敹闆嗚〃
    m_monitorValues.clear();   // 鐩戣鎬?鍙屽嚮涓嬪彂鍑嗗鍊?鍛戒腑琛?
    m_wireSpans.clear();       // 璧扮嚎娈电櫥璁拌〃锛堣蛋绾垮懡涓祴璇曠敤锛?
    m_wireSpansV.clear();      // 绔栬蛋绾挎鍚屼笂
    m_spanOwner = nullptr;     // 娈靛綊灞炲湪鍐呭瓒熼噷鐢?DrawLeaf 閫愬彾鏍囨敞
    m_toolTips.clear();        // 鎴柇鏂囨湰鐨勬偓娴彁绀虹櫥璁拌〃
    m_argBoxes.clear();        // 妗嗗瀹炲弬鏂瑰潡鍛戒腑琛紙鍙屽嚮缂栬緫鐢級
    m_pinArgBoxes.clear();     // 鍙杺鍏讳綅杈撳叆鐨勫疄鍙傛柟鍧楀懡涓〃锛堢偣瀹冿紳鐐瑰紩鑴氬紩绾匡級
    m_feedLegs.clear();        // 鍠傚吇鏀矾"鐢诲嚭鏉ョ殑"鍛戒腑琛紙鐐归€?鎻掑叆閿氬畾鐢級
    m_feedLegRow = -1;
    m_extraUi.clear();         // F2/F3锛氭墿灞曞疄鍙傚懡涓〃锛堝姞鍙?鎶樺彔/琛岀偣閫夛級
    // 琛ㄥご鐧昏琛ㄦ寜姊骇涓嬫爣瀵归綈锛堟粴鍔ㄥ垎骞呴噸缁樻椂灏卞湴鏇存柊锛屼笉鐢ㄦ暣琛ㄩ噸寤猴級
    m_rungHeaders.assign((size_t)numRungs, RungHeader());
}

BOOL DrawWidget::DrawLeafBody(PainterPtr Hcr, int which, ElemLeaf *leaf, int *cx, int *cy,
                              BOOL poweredBefore)
{
    int cx0 = *cx, cy0 = *cy;
    // 鏈彾**鐢诲嚭鏉?*鐨勮捣濮嬪瓧绗﹀垪锛坈x0 涓嬮潰浼氳鏀瑰啓鎴?鐧昏鏍肩殑璧风偣"锛夛細鍠傚吇鏀矾鐨?
    // 鍛戒腑鍑犱綍鎸夊畠鐧昏锛岃 NoteFeedLeg 鐨勮皟鐢ㄧ偣
    const int cxDrawn0 = cx0;
    BOOL poweredAfter = leaf->poweredAfter;
    // 鎸囦护鐩掔殑鍒楀嚑浣曪紙鍙彉鍒楀锛夛細鐧昏鍒楁暟 / 鐗╃悊瀹藉害 / 鐗╃悊璧风偣 / 棣栧垪閫昏緫鍙?
    int boxCols = 0, boxPhysW = 0, boxStartCx = cx0, boxGxFirst = 0;

    // 瑙︾偣/绾垮湀鐨勬搷浣滄暟鍚嶇敾鍦ㄥ厓浠剁鍙?*涓婃柟**銆傚悕瀛楅粯璁よ惤绗旇鏄?cy*16+24
    // 锛堢墿鐞嗚绾?93..107锛夛紝鑰岀鍙锋湰浣撳儚绱犲鎺ユ浠?cy*16+23 璧凤紙鐗╃悊 106 璧凤級
    // 鈥斺€斿悕瀛楀簳娌挎濂藉帇鍦ㄧ鍙烽《杈圭嚎涓娿€備笂鎶?LADDER_NAME_RAISE_PX 璁╁悕瀛楀簳娌?
    // 鍋滃湪绗﹀彿椤惰竟涔嬩笂锛涜〃澶粹€滅▼搴忔 N :鈥濆湪鐗╃悊 79 琛屼互涓婏紝14px 鐨勭┖闅欒冻澶燂紝
    // 灏忎笂鎶笉浼氱鍒拌〃澶淬€?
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
            DrawChars(Hcr, *cx, *cy + (LdmPosHeight()/2) - 1, tlbuf, poweredAfter);
            sprintf(tlbuf, "\x03 ; %s\x02", b+1);
            DrawChars(Hcr, *cx, *cy + (LdmPosHeight()/2), tlbuf, poweredAfter);
        } else {
            sprintf(tlbuf, "\x03 ; %s\x02", tbuf);
            DrawChars(Hcr, *cx, *cy + (LdmPosHeight()/2) - 1, tlbuf, poweredAfter);
        }

        *cx += ColsAvailable*LdmPosWidth();
        break;
    }
    case ELEM_PLACEHOLDER: {
        // 绌烘绾у崰浣嶅彾锛堟柊寤虹▼搴忔/鍒犵┖閫€鍖栭兘钀藉湪杩欓噷锛屾彃鍏ユ椂琚柊鍏冧欢鍘熶綅鏇挎崲锛夈€?
        // CODESYS 椋庢牸鐢绘垚璐€氬绾?鈥斺€?绌烘涓?杩樻病鎻掑厓浠剁殑缃戠粶"鍚岃鎰燂紱缁忓吀椋庢牸
        // 缁存寔 "--"銆備袱椋庢牸閮借ˉ閫変腑甯︼細鐐圭┖娈佃鏈?宸查€変腑"鐨勫弽棣堬紙姝ゅ墠娌℃湁锛夈€?
        if(EditorServices::IsLdCursorStyle()) {
            BOOL sim = LiveView();
            if(!ThisHighlighted) {
                UiPort::SetTextColorQ(Hcr, sim ? (poweredBefore ? HighlightColours.simOn
                                                                : HighlightColours.simOff)
                                               : HighlightColours.def);
            }
            qreal mid = *cy + (LdmPosHeight()/2);
            DrawLineF(Hcr, *cx - 1.0, mid, *cx + LdmPosWidth() - 1.0, mid);
        } else {
            NormText(Hcr);
            CenterWithWiresWidth(Hcr, *cx, *cy, "--", FALSEQ, FALSEQ, 2);
        }
        if(ThisHighlighted) {
            DrawSelectedBand(Hcr, QRectF(
                LdmXPadding() + cx0*LdmFontWidth(),
                LdmYPadding() + cy0*LdmFontHeight(),
                LdmPosWidth()*LdmFontWidth(), LdmPosHeight()*LdmFontHeight()));
        }
        *cx += LdmPosWidth();
        break;
    }
    case ELEM_CONTACTS: {
        ElemContacts *c = &leaf->d.contacts;
        BOOL pw = leaf->poweredAfter;
        if(c->negated) pw = !pw;
        poweredAfter = pw;
        BOOL sim = LiveView();   // 鏈湴浠跨湡鎴栧湪绾跨洃瑙嗭細閮借鐢诲緱鐢?澶辩數澶栬
        ColorReferanceQ wireCol = sim ? (pw ? HighlightColours.simOn : HighlightColours.simOff)
                                      : HighlightColours.def;

        // 鍚嶇О锛堝強浠跨湡鍙橀噺娉ㄩ噴锛夋樉绀哄湪瑙︾偣涓婃柟銆傜┖鍚?= ??? 鍗犱綅锛堣
        // UnnamedOperandText锛夛紝鎻愮ず鐢ㄦ埛鍙屽嚮琛ュ悕
        CenterWithSpaces(Hcr, *cx, *cy, UnnamedOperandText(c->name), pw, TRUEQ,
                         -LADDER_NAME_RAISE_PX);
        // 鍦ㄧ嚎鐩戣锛氱櫥璁板弻鍑诲懡涓?+ 缁欒寮哄埗/鏈夊噯澶囧€肩殑瑙︾偣鎸傛爣璁帮紙CODESYS 寮忥級
        NoteMonitorValue(*cx, *cy, c->name);
        DrawMonitorMark(Hcr, *cx, *cy, c->name);

        // 鐭㈤噺瑙︾偣绗﹀彿锛氬绾?+ 涓ゆ牴绔栨潌锛汵C 瑙︾偣鍔犳枩绾匡紝杈规部瑙︾偣鏍?P/N
        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        QColor wireClr = Hcr->pen().color();
        qreal mid = *cy + (LdmPosHeight()/2);
        qreal barMidPx = mid*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4;
        qreal x1 = *cx + 7.0, x2 = *cx + 10.0;
        if(ThisHighlighted)
            DrawSelectedBand(Hcr, ContactBarsRect(x1, x2, barMidPx)
                                 .adjusted(-2.0, -2.0, 2.0, 2.0));
        DrawLineF(Hcr, *cx - 1.0, mid, x1, mid);
        // 杈撳嚭绾挎浜庢湰鏍兼湯瀛楃-1锛氫笌骞惰仈姹囨祦绔栫嚎/鍚庣户鍏冧欢杈撳叆绾跨簿纭浉鎺?
        // 锛堝惁鍒欐瘮姹囨祦绔栫嚎闀?1 瀛楃锛屾敮璺鎺ュ鍑虹幇璞佸彛锛?
        DrawLineF(Hcr, x2, mid, *cx + LdmPosWidth() - 1.0, mid);
        // 瑙嗗彛瑁佸壀锛氱鍙锋湰浣擄紙涓ゆ潌/鐘舵€佹柟鍧?鏍囪锛夊湪钀界瑪鑼冨洿澶栧氨鏁村潡璺宠繃
        const bool hit = CullHitCells(*cx - 1, *cy - 1,
                                      LdmPosWidth() + 2, LdmPosHeight() + 2);
        const SymbolColours sc{HighlightColours.def, HighlightColours.boxFill,
                               HighlightColours.simOn, HighlightColours.slotFill};
        QRectF box;
        if(hit)
            box = DrawContactBars(Hcr, x1, x2, barMidPx, sc, sim, pw);
        // 鏍囪锛氫豢鐪熷緱鐢电殑钃濆簳涓婂弽鐧斤紙鍙嶇櫧鑹插彇鐢诲竷搴曡壊锛屼袱濂椾富棰橀兘鎴愮珛锛夛紱
        // 鏈夌姸鎬佹柟鍧楁椂鏀跺湪鏂瑰潡鍐咃紝鏃犳柟鍧楁椂璺ㄤ袱鏉?
        QColor markClr = (sim && pw) ?
 QColor(HighlightColours.simBg) : wireClr;
        qreal barCxPx = (x1 + x2)/2.0*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2;
        if(c->negated) {
            if(LdEnvContactChar()) {
                // P7-2锛圠D_CONTACT_CHAR=1锛夛細CODESYS NWLContactCell 淇グ绗︽槸
                // 鍗曞瓧绗?DrawString锛圢egation2鈫?/'锛屽眳涓棤妗嗭級锛岄潪浠跨湡/浠跨湡鎬?                // 閮借蛋 P/N 鍚屼竴鏉?DrawBoxMark 璺緞
                if(hit) DrawBoxMark(Hcr, FixedWidthFont, barCxPx, mid, "/", markClr);
            } else if(!sim) {
                DrawLineF(Hcr, x1, mid + 0.75, x2, mid - 0.75);   // 鍐呴儴鑷甫瑁佸壀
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

        *cx += LdmPosWidth();
        break;
    }
    case ELEM_OPEN: {
        // 鏂紑锛氬乏鍙充袱涓嚎澶翠腑闂寸暀缂哄彛锛圠Dmicro 鍘熶负 "+      +" 鏂囧瓧锛?
        // 涓?CODESYS 椋庢牸鐨勭煝閲忕鍙蜂笉鎼紝鏀逛负鐩存帴鐢荤嚎锛?
        BOOL sim = LiveView();
        if(!ThisHighlighted) {
            UiPort::SetTextColorQ(Hcr, sim ? (poweredBefore ? HighlightColours.simOn
                                                           : HighlightColours.simOff)
                                          : HighlightColours.def);
        }
        qreal mid = *cy + (LdmPosHeight()/2);
        qreal cxm = *cx + LdmPosWidth()/2.0;
        DrawLineF(Hcr, *cx - 1.0, mid, cxm - 2.5, mid);
        DrawLineF(Hcr, cxm + 2.5, mid, *cx + LdmPosWidth() - 1.0, mid);
        *cx += LdmPosWidth();
        break;
    }

    case ELEM_SHORT: {
        // 鐭帴锛氬氨鏄竴鏍硅疮閫氱殑瀵肩嚎锛堢嚎鈫掔嚎鎷夊嚭鏉ョ殑杩炵嚎鍗虫鍏冧欢锛夛紱
        // 閫変腑鏃朵繚鐣欓珮浜壊锛屽惁鍒欐寜鑳介噺鐘舵€佺潃鑹?
        BOOL sim = LiveView();
        if(!ThisHighlighted) {
            UiPort::SetTextColorQ(Hcr, sim ? (poweredBefore ? HighlightColours.simOn
                                                           : HighlightColours.simOff)
                                          : HighlightColours.def);
        }
        qreal mid = *cy + (LdmPosHeight()/2);
        DrawLineF(Hcr, *cx - 1.0, mid, *cx + LdmPosWidth() - 1.0, mid);
        *cx += LdmPosWidth();
        break;
    }

    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING: {
        // 鐭㈤噺杈规部瑙︾偣锛氬绾?+ 绔栨潌锛孭/N 鏍囪瘑锛堟棤鎿嶄綔鏁帮級
        BOOL pw = leaf->poweredAfter;
        BOOL sim = LiveView();
        ColorReferanceQ wireCol = sim ? (pw ? HighlightColours.simOn : HighlightColours.simOff)
                                      : HighlightColours.def;
        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        QColor wireClr = Hcr->pen().color();
        qreal mid = *cy + (LdmPosHeight()/2);
        qreal barMidPx = mid*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4;
        qreal x1 = *cx + 7.0, x2 = *cx + 10.0;
        if(ThisHighlighted)
            DrawSelectedBand(Hcr, ContactBarsRect(x1, x2, barMidPx)
                                 .adjusted(-2.0, -2.0, 2.0, 2.0));
        DrawLineF(Hcr, *cx - 1.0, mid, x1, mid);
        DrawLineF(Hcr, x2, mid, *cx + LdmPosWidth() - 1.0, mid);
        // 涓庤Е鐐逛竴鑷寸殑 CODESYS 椋庢牸绔栨潌 + 鐘舵€佹柟鍧楋紝P/N 鏍囪灞呬腑鍙嶇櫧
        if(CullHitCells(*cx - 1, *cy - 1, LdmPosWidth() + 2, LdmPosHeight() + 2)) {
            const SymbolColours sc{HighlightColours.def, HighlightColours.boxFill,
                                   HighlightColours.simOn, HighlightColours.slotFill};
            DrawContactBars(Hcr, x1, x2, barMidPx, sc, sim, pw);
            DrawBoxMark(Hcr, FixedWidthFont,
                        (x1 + x2)/2.0*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2, mid,
                        (which == ELEM_ONE_SHOT_RISING) ? "P" : "N",
                        (sim && pw) ? QColor(HighlightColours.simBg) : wireClr);
        }

        *cx += LdmPosWidth();
        break;
    }
    case ELEM_COIL: {
        // 鐭㈤噺绾垮湀锛氬悕绉帮紙鍙婂彉閲忔敞閲婏級鍦ㄤ笂锛屽乏鍙冲渾寮ф瀯鎴愮嚎鍦堢鍙凤紱
        // 鍙栧弽绾垮湀鍔犳枩绾匡紝S/R 绾垮湀鍦ㄥ姬鍐呮爣娉?
        ElemCoil *c = &leaf->d.coil;
        BOOL pw = leaf->poweredAfter;
        BOOL sim = LiveView();
        ColorReferanceQ wireCol = sim ? (pw ? HighlightColours.simOn : HighlightColours.simOff)
                                      : HighlightColours.def;
        CenterWithSpaces(Hcr, *cx, *cy, UnnamedOperandText(c->name), pw, TRUEQ,
                         -LADDER_NAME_RAISE_PX);
        // 鍦ㄧ嚎鐩戣锛氱櫥璁板弻鍑诲懡涓?+ 寮哄埗/鍑嗗鍊兼爣璁帮紙涓庤Е鐐瑰悓涓€鍙ｅ緞锛?
        NoteMonitorValue(*cx, *cy, c->name);
        DrawMonitorMark(Hcr, *cx, *cy, c->name);

        UiPort::SetTextColorQ(Hcr, wireCol);
        UiPort::SelectObjectQ(Hcr, FixedWidthFont);
        QColor wireClr = Hcr->pen().color();
        qreal mid = *cy + (LdmPosHeight()/2);
        qreal cyPx = mid*LdmFontHeight() + LdmYPadding() - LdmFontHeight()/4;
        qreal cxm = *cx + LdmPosWidth()/2.0;
        qreal centerPx = cxm*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2;
        // 绾垮湀寮х殑鍍忕礌澶栨帴妗嗭紙涓庝笅闈袱澶?ArcBand 鐨勫彇鐐逛竴鑷达紝涔熸槸鍛戒腑鎺掗櫎鐢ㄧ殑
        // 绗﹀彿鏈綋锛岃 OnLeafGlyphAt锛?
        const QRectF coilGlyph = CoilGlyphRect(centerPx, cyPx);
        if(ThisHighlighted)
            DrawSelectedBand(Hcr, coilGlyph.adjusted(-2.0, -2.0, 2.0, 2.0));
        // 绾垮湀鍙冲崐娈电殑寮曞嚭绾垮彧鍦ㄥ悗闈㈢‘瀹炶繕鏈変覆鑱斿悗缁ф椂鎵嶇敾锛氱嚎鍦堟槸姊骇鐨勮緭鍑?
        // 缁堢偣锛孋ODESYS 鍙傝€冨浘閲?锛?锛?鍙充晶灏辨槸绌虹殑锛堝姬鐨勫彸缂橈紳璧扮嚎鏈锛夈€傛棤鏉?
        // 浠剁敾鍑烘潵浼氭湁涓や釜鍓綔鐢細鈶?绾垮湀鐪嬬潃"娌℃斁鍒版渶鍚?锛堝姬鍚庨潰姘歌繙鎷栦竴鎴級锛?
        // 鈶?閭ｆ埅绾跨櫥璁版垚璧扮嚎娈靛悗锛屾绔偣浼氬嚟绌哄鍑轰竴鏋氳繛鎺ョ偣鑿卞舰銆?
        BOOL coilHasSuccessor = FALSEQ;
        {
            auto plc = _control->GetProg();
            for(int ri = 0; ri < plc->numRungs && !coilHasSuccessor; ri++)
                coilHasSuccessor = (StCallFindSuccessor(ELEM_SERIES_SUBCKT,
                                            plc->rungs[ri], leaf, false) == 1);
        }
        DrawLineF(Hcr, *cx - 1.0, mid, cxm - 1.5, mid);
        if(coilHasSuccessor)
            DrawLineF(Hcr, cxm + 1.5, mid, *cx + LdmPosWidth() - 1.0, mid);
        // 绾垮湀绗﹀彿 "( )"锛氫笌瑙︾偣绔栨潌鍚屽鐨勫～鍏呭姬甯︼紙娴呰壊濉厖 + 娣辫壊鎻忚竟锛?
        // 鎻忚竟涓嶉殢寰楃數鍙樿壊锛夛紝寮у甫鏄枩绾胯疆寤撳繀椤诲紑鎶楅敮榻匡紱浠跨湡鎬佷袱寮т箣闂?
        // 鐢荤嫭绔嬬姸鎬佹柟鍧楋紙寰楃數钃?/ 澶辩數鐧斤級锛岄潪浠跨湡鎬佷笉鐢汇€?
        const qreal bandW = 3.0, coilBoxW = 13.0, coilBoxH = 22.0;
        QRectF coilBox(centerPx - coilBoxW/2.0, cyPx - coilBoxH/2.0,
                       coilBoxW, coilBoxH);
        // 瑙嗗彛瑁佸壀锛氱嚎鍦堢鍙凤紙鐘舵€佹柟鍧?+ 涓ゆ潯寮у甫 + 鏍囪锛夊湪钀界瑪鑼冨洿澶栧氨鏁村潡璺宠繃
        const bool hit = CullHitCells(*cx - 1, *cy - 1, LdmPosWidth() + 2, LdmPosHeight() + 2);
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
        // 鏍囪锛氫豢鐪熷緱鐢电殑钃濆簳涓婂弽鐧斤紙鍙嶇櫧鑹插彇鐢诲竷搴曡壊锛屼袱濂椾富棰橀兘鎴愮珛锛?
        QColor markClr = (sim && pw) ?
 QColor(HighlightColours.simBg) : wireClr;
        if(c->negated) {
            if(!sim) {
                DrawLineF(Hcr, cxm - 0.6, mid + 0.8, cxm + 0.6, mid - 0.8);  // 鑷甫瑁佸壀
            } else if(hit) {
                Hcr->setPen(QPen(markClr));
                Hcr->drawLine(QLineF(coilBox.left(), coilBox.bottom(),
                                     coilBox.right(), coilBox.top()));
            }
        } else if(hit && (c->setOnly || c->resetOnly || c->rising || c->falling)) {
            // S/R 涓?IEC 鐨勮竟娌跨嚎鍦?P/N 鍏辩敤涓€涓姬鍐呮爣璁颁綅锛堜簲绉嶅舰鎬佷簰鏂ワ級
            DrawBoxMark(Hcr, FixedWidthFont, centerPx, mid,
                        c->setOnly ? "S"
                                   : c->resetOnly ? "R" : (c->rising ? "P" : "N"),
                        markClr);
        }
        // 鏍囪鐢诲畬鎭㈠璧扮嚎绗旓紝鍙虫瘝绾垮紩鍑烘浠嶆寜鑳介噺鐫€鑹?
        Hcr->setPen(QPen(wireClr));
        Hcr->setRenderHint(QPainter::Antialiasing, false);
        // 绾垮湀鏄绾х殑杈撳嚭缁堢偣锛欳ODESYS 閲岀嚎鍦堜箣鍚庝笉鍐嶇敾绾匡紙鍙傝€冨浘閲?Coil 鍚庨潰鏄┖鐨勶紝
        // 鎵€浠ョ嚎鍦堟案杩滄槸璧扮嚎涓婃渶鍚庝竴涓厓浠讹級銆?
        //
        // 鏃т唬鐮佹棤鏉′欢鐢诲埌 ColsAvailable*POS_WIDTH锛岃€?ColsAvailable 鏄?
        // max(鍐呭瀹藉害, ScreenColsAvailable()) 鈥斺€?琚睆骞曞搴︽拺澶э紝浜庢槸绾垮湀鍝€曟槸
        // 鏈€鍚庝竴涓厓浠讹紝涔熸案杩滄嫋涓€鏉℃í璐埌鍙虫瘝绾跨殑绌虹嚎锛岀湅鐫€灏辨槸"绾垮湀娌℃斁鍒版渶鍚?銆?
        // 鍙湁绾垮湀鍚庨潰纭疄杩樻湁涓茶仈鍚庣户锛堜腑闂存€侊級鏃舵墠琛ヨ繖涓€娈碉紝鎶婂悗缁ф帴涓娿€?
        if(coilHasSuccessor && *cx + LdmPosWidth() < ColsAvailable*LdmPosWidth()) {
            DrawLineF(Hcr, *cx + LdmPosWidth() - 1.0, mid,
                      ColsAvailable*LdmPosWidth() - 0.7, mid);
        }

        *cx += LdmPosWidth();
        break;
    }
    // 鍚勭被鎸囦护鏂瑰潡锛氬畾鏃跺櫒/璁℃暟鍣?姣旇緝/杩愮畻/浼犻€?鍔熻兘鎸囦护/鏍煎紡鍖栧瓧绗︿覆/
    // ST 鍔熻兘鍧椾笌鍑芥暟璋冪敤锛岀粺涓€鎸?CODESYS 椋庢牸缁樺埗锛堣瑙?DrawInsnBox锛夛紱
    // 鍙屽嚮缂栬緫琛屼负涓嶅彉銆?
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
    case ELEM_ST_CALL: {
        // 鍙彉鍒楀锛氭柟鍧楀崰 boxCols 涓€昏緫鍒楋紝鐗╃悊瀹藉害 = 杩欏嚑鍒楀湪姊骇鍒楄〃閲岀殑瀹藉害
        // 涔嬪拰锛堟绾ч噺瀹介樁娈靛凡鎸夊唴瀹规敹绐勶紝涓斾繚璇佷笉灏忎簬妗嗗疄闄呴渶瑕佺殑瀹藉害锛夈€傛病鏈?
        // 鏈鍒楄〃鏃讹紙骞界伒棰勮 / 闈炴绾х粯鍒讹級鍙栫櫥璁板銆?
        boxCols = InsnBoxCols(which, leaf);
        boxStartCx = *cx;
        boxGxFirst = LogicalColAt(boxStartCx);
        boxPhysW = m_useColTable
            ? ColStart(boxGxFirst + boxCols) - ColStart(boxGxFirst)
            : boxCols*LdmPosWidth();
        DrawInsnBox(Hcr, *cx, *cy, which, leaf, poweredBefore, poweredAfter, boxPhysW);
        *cx += boxPhysW;
        break;
    }

    default:
        poweredAfter = DrawEndOfLine(Hcr, which, leaf,
                                     cx, cy, poweredBefore);
        break;
    }

    // 璁颁笅鏈厓浠剁敾瀹屽悗鐨勫彸缂橈紙px锛屾柟鍧楄嚜宸卞湪 DrawInsnBox 鏈熬鐧昏锛夛細鍚庣户鎸囦护
    // 鏂瑰潡鐨?妗嗗鎿嶄綔鏁版柟鍧?瑕佹寜瀹冮伩璁╋紝鍚﹀垯閭ｆ柟鍧椾細鍘嬪湪鍓嶄竴涓厓浠剁殑璧扮嚎涓?
    // 锛堣创鍦ㄤ竴璧风殑瑙傛劅灏辨槸杩欎箞鏉ョ殑锛涢伩涓嶅紑鏃舵柟鍧椾細鏀瑰埌妗嗗唴鐢伙級
    if(InsnBoxRows(which, leaf) == 0 && *cx > cx0)
        m_lastInsnBoxRight = (*cx - 1)*LdmFontWidth() + LdmXPadding() + LdmFontWidth()/2;

    // And now we can enter the element into the display matrix so that the
    // UI routines know what element is at position (gx, gy) when the user
    // clicks there, and so that we know where to put the cursor if this
    // element is selected.

    // Don't use original cx0, as an end of line element might be further
    // along than that.
    cx0 = *cx - LdmPosWidth();

    // 骞界伒缁樺埗鍙嚭鍍忕礌锛氭樉绀虹煩闃垫槸鍛戒腑/鍏夋爣鐨勭湡鍊艰〃涓斿彧鍦ㄦ暣骞呴噸寤烘椂娓呯┖锛岃骞界伒
    // 鍗犳牸浼氳鍚庣画鐐瑰嚮閫変腑涓€涓凡閿€姣佺殑鑽夌鍙讹紱杩欓噷鐨勬棭閫€鍚屾椂鎸′綇 SelectedPxRect
    // 琚菇鐏垫敼鍐欙紙鐧昏琛ㄧ殑娓呯悊鐢辫皟鐢ㄦ柟蹇収鎴柇锛岃 SaveRegSizes锛夈€?
    // 閫昏緫鍒楄繃姊骇鐨勫垪琛紱鎸囦护鐩掍互鏈牸涓洪敋锛堜笌鏃㈡湁鍙ｅ緞涓€鑷达級
    int boxRows = InsnBoxRows(which, leaf);
    int gx = (boxRows > 0) ? (boxGxFirst + boxCols - 1)
                           : LogicalColAt(*cx - 1);
    int gy = cy0/LdmPosHeight();
    int xadj = (boxRows > 0) ? (boxCols - 1)*LdmPosWidth()*LdmFontWidth() : 0;
    if(m_ghostDraw) return poweredAfter;

    // P6a锛氱櫥璁板彧鏈?RegisterLeafMatrix 涓€涓骇鍑虹偣銆傝縼绉昏繃鐨勬绾у湪钀界瑪鍓嶇敱甯冨眬鎻愪氦
    // 锛圕ommitRungMatrix锛夛紝鏈稛鍙嚭鍍忕礌锛涙棫璺緞锛堟湭杩佺Щ姊骇/骞界伒锛変粛鍦ㄨ繖閲岀櫥璁般€?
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
        xadj = (ColsAvailable-1)*LdmPosWidth()*LdmFontWidth();

    int x0 = LdmXPadding() + cx0*LdmFontWidth();
    int y0 = LdmYPadding() + cy0*LdmFontHeight();

    if(leaf->selectedState != SELECTED_NONE && leaf == _control->GetCircuit()->GetSelected()) {
        SelectionActive = TRUEQ;
        // 閫変腑鍏冧欢鐨勫儚绱犲鎺ユ锛屽彧鐢ㄦ潵鎶婇€変腑婊氳繘瑙嗗彛锛堣 ScrollSelectedIntoView锛夈€?
        // 杩欓噷浠ュ墠杩橀『鎵嬬畻鍑烘彃鍏ョ偣鐭╁舰缁欓棯鐑佸厜鏍囩敤锛孋ODESYS 娌℃湁閭ｄ釜涓滆タ锛屽凡鍒犮€?
        if(boxRows > 0) {
            // 鎸囦护鐩掓í璺?boxCols 涓櫥璁版牸锛寈0 鏄?*鏈牸**璧风偣锛坈x0 = *cx - POS_WIDTH锛夈€?
            // 閫変腑妗嗕笌鍒荤嚎瑕佷粠**棣栨牸**璧风畻锛氬惁鍒欏乏鍒荤嚎鐢诲湪鏈牸璧风偣锛堟偓鍦ㄧ┖褰撻噷锛夛紝
            // 鍙冲埢绾?(LdmPosWidth() + xadj)*LdmFontWidth() 閲?xadj 宸叉槸鍍忕礌鍙堜箻涓€娆″瓧瀹斤紝璺戝嚭鐢诲竷銆?
            // 鍙彉鍒楀锛氭鐨勭墿鐞嗚捣鐐?瀹藉害鍙栫粯鍒舵椂鐨勫疄闄呭€硷紙boxStartCx / boxPhysW锛夈€?
            SelectedPxRect = QRect(LdmXPadding() + boxStartCx*LdmFontWidth(), y0,
                                   boxPhysW*LdmFontWidth(), boxRows*LdmFontHeight());
            m_selInsRightPx = m_boxInsRightPx;
        } else {
            SelectedPxRect = QRect(x0, y0, (LdmPosWidth() + xadj)*LdmFontWidth(),
                                   LdmFontHeight());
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
    UiPort::SetBkColorQ(this,Hcr, _control->IsSimulate() ? HighlightColours.simBg :
                                                  HighlightColours.bg);
    NormText(Hcr);

    // 鍚屼笂锛氶€夌嚎鏈熼棿鍏冧欢楂樹寒璁╀綅锛堝悓涓€鍙ｅ緞锛屼袱澶勪笉鑳藉悇鑷紓绉伙級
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
        int tallChar = 0;
        for(i = 0; i < s->count; i++) {
            // 杞﹂亾鍒嗛厤鍩虹嚎锛堜笌 CountHeightOfElement 鍚屾簮锛夛細鍓嶇紑鍏勫紵鍗犳帀鐨勫瓧绗﹁
            // 涔嬩笅鎵嶆槸涓嬩竴涓杺鍏诲苟鑱旇溅閬撶殑鍙崰鍖猴紱鐢诲畬閲嶈鍐嶉噺楂橈紙閫掑綊浼氭敼鍐欏畠锛夈€?
            m_feedLaneBase = qMax(0, tallChar - (LdmPosHeight() - INSN_PIN_PITCH));
            poweredAfter = DrawElement(Hcr, s->contents[i].which,
                                       s->contents[i].d.any, cx, cy, poweredAfter);
            m_feedLaneBase = qMax(0, tallChar - (LdmPosHeight() - INSN_PIN_PITCH));
            const int childH = CountHeightOfElement(s->contents[i].which,
                                                    s->contents[i].d.any);
            if(childH*LdmPosHeight() > tallChar) tallChar = childH*LdmPosHeight();
        }
        break;
    }
    case ELEM_PARALLEL_SUBCKT: {
        int i;
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
        // 鍙彉鍒楀锛氭湰骞惰仈鍧楄捣濮嬬殑閫昏緫鍒楋紙鍚勬敮璺兘浠庤繖涓€鍒楄捣鐢伙級
        const int gStart = LogicalColAt(cx0);

        // 鍠傚吇妯″紡锛圕ODESYS 澶氬紩鑴氬姛鑳藉潡鏍峰紡锛夛細鍒嗘敮鐢诲湪宸︺€佹柟鍧楃敾鍦ㄥ彸锛?
        // 鍒嗘敮 k 浠庢湯绔按骞崇洿鎷夊埌鏂瑰潡绗?k 涓緭鍏ュ紩鑴氱殑琛岋紙鏃犺烦绾匡級锛?
        // 琛?0 = 姊骇鑳介噺琛岋紝浠庡乏姣嶇嚎鐩磋繛杩涙柟鍧椼€備笉鍋氬彸姣嶇嚎澶嶆帴銆?
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(p, &feedBox, &feedWhich)) {
            // 鏀矾璧风瑪鍒楁亽涓烘绾у乏绔?FEED_LEG_COL锛圕ODESYS 褰細姣忔潯杞﹂亾閮戒粠姣嶇嚎
            // 璧风瑪锛屽悇鍠傚吇鍧楄嚜鐒跺榻愶級銆傞伄鎸′笉鍐嶇敤姘村钩璁╁紑瑙ｅ喅 鈥斺€?杞﹂亾琛岀敱鍒嗛厤鍣?
            // 鍨傜洿寰€涓嬪彔锛堣涓嬮潰鐨勮溅閬撹鍒嗛厤锛夛紝鏀矾鍦ㄥ瀭鐩存柟鍚戦伩寮€鍓嶇疆鏂瑰潡銆?
            // 涓夊鐗堥潰鍚屾簮锛氳繖閲?+ MeasureElementCols + CountWidthOfElement銆?
            const int legCol = FEED_LEG_COL;
            int maxBranchW = 0;
            for(i = 0; i < p->count-1; i++) {
                int w = CountWidthOfElement(p->contents[i].which,
                                            p->contents[i].d.any, legCol);
                if(w > maxBranchW) maxBranchW = w;
            }
            if(maxBranchW < 1) maxBranchW = 1;
            int boxCols = InsnBoxCols(feedWhich, feedBox);
            // 鏂瑰潡璺熷湪鏀矾涔嬪悗锛屼絾涓嶆棭浜庢湰骞惰仈鍧楄嚜宸辩殑璧峰鍒椼€?
            // 鍒嗘敮瀹斤紙maxBranchW锛変笌 boxCol 鍚屼负**鍒?*鍙ｅ緞锛岀洿鎺ョ浉鍔犮€?
            const int legX0 = ColStart(legCol);
            const int legCols = maxBranchW;
            const int boxCol = qMax(gStart, legCol + legCols);
            int boxCx = ColStart(boxCol);

            ElemFeedPin fed[LD_FEED_MAX_LEGS];
            const int fedN = LdFeedPinsOf(p, fed, LD_FEED_MAX_LEGS);
            QList<QPair<QString, QString>> ins, outs;
            QString type, instance;
            InsnBoxSpec(feedWhich, feedBox, &type, &instance, ins, outs);
            // 鑳介噺琛岋細宸︽瘝绾跨洿杩炲埌鏂瑰潡鍏ョ嚎锛堟鍐呰嚜鐢?cx-1 鈫?宸︾紭鐨勫叆绾挎锛?
            PoweredText(Hcr, poweredBefore);
            DrawLineF(Hcr, cx0 - 1.0, cy0 + (LdmPosHeight()/2),
                      boxCx - 1.0, cy0 + (LdmPosHeight()/2));

            // 宸︿晶姹囨祦绔栫嚎锛氫粠姊骇鑳介噺闈㈤€氬埌鏈€娣卞垎鏀殑琛岋紙寮曡剼琛屽榻愶紝鏃犲垎鏀殑
            // 鍙栫數鐐癸紳**宸︽瘝绾?*锛欳ODESYS 閲?
            // 垮悗锛岄偅鏉＄嚎鏄嫭绔嬫敮璺紝
            // 浠庡乏姣嶇嚎鍙栫數锛屼笉浠庢绾ц兘閲忚鍒嗘帴銆傚師鍏堣繖閲岀敾涓€娈?宸︿晶姹囨祦绔栫嚎"鎶婂悇
            // 寮曡剼琛屾帴鍒拌兘閲忚涓婏紝鐢婚潰灏辨垚浜?鏀矾鎺ュ湪琚杺鏂瑰潡鍓嶉潰閭ｆ绾匡紙锛濆杺 SET
            // 鐨勯偅鏉★級涓?锛堢敤鎴锋寚鐫€瀹冮棶锛?涓轰粈涔?Reset 鐨勬寜浣?Ctrl+K 鍚庤繛鎺ュ埌浜?
            // Set锛熸垜闇€瑕佺殑鏄繛鎺ュ埌姣嶇嚎鎵嶅"锛夛紱鑰屼骇鐮佷竴鐩存槸鎸夋瘝绾垮彇鐢碉紙瑙?
            // intcode.cpp 閲屽垎鏀捣鎵嬬殑 INT_SET_BIT锛夆€斺€?鐢婚潰涓庝豢鐪熶笉绗︺€?
            // 杩涚嚎鍥犳鎸埌涓嬮潰鏀剁嚎閭ｄ竴瓒熼噷閫愯吙鐢伙細宸︽瘝绾?鈫?鏈吙璧风瑪鍒楋紝涓嶇鑳介噺琛屻€?
            // 鍚勫垎鏀細鐢诲湪鍒嗛厤鍒扮殑杞﹂亾琛屼笂锛堣溅閬撹 鈮?寮曡剼琛岋紝琛岃窛 INSN_PIN_PITCH
            // 涓庣洅鍐呭紩鑴氫竴鑷达級锛屾湯绔部杞﹂亾琛岀洿鎷夊埌鏂瑰潡宸︾紭锛涜溅閬撹 鈮?寮曡剼琛屾椂鍦?
            // 妗嗙紭钀界珫鐩存杩涘紩鑴氾紙瑙佷笅闈㈡敹绾匡級銆?
            // 鏀剁嚎鐣欏埌鍒嗘敮鐢诲畬涔嬪悗缁熶竴钀界瑪锛堢粓鐐硅鐢ㄥ垎鏀敾瀹屽悗鐨勯伩璁╁熀鍑嗭紝
            // 瑙佷笅锛夛紝鍏堟妸姣忔潯鑵跨殑璧风瑪鍒?琛屽彿/鑳介噺鎬佽涓嬫潵銆?
            // 蹇呴』鍒濆鍖栵細涓嬮潰鐨勬敹绾垮惊鐜寜 legMax 鎵弧 16 鏍硷紝鍒嗘敮鏁颁笉瓒?16 鏃?
            // 娌″啓杩囩殑鏍煎瓙璇诲埌鏍堜笂鐨勯殢鏈哄€硷紙legRow>=1 灏变細鍦ㄩ殢鏈鸿鐢讳竴鏉℃潅绾匡紝
            // 鍧愭爣绂昏氨鏃惰繕浼氭妸鐧昏琛?鐢荤瑪甯﹀穿 鈥斺€?澶瑰叿閲屽伓鍙戠殑宕╂簝涓?鏂瑰潡涓嬮潰澶氬嚭
            // 鐨勫绔嬫í绾?閮芥槸瀹冿級銆?
            qreal legEndC[16] = {};
            int legRow[16], legPinRow[16];
            for(int k = 0; k < 16; k++) { legRow[k] = -1; legPinRow[k] = -1; }
            BOOL legPowered[16] = {};
            // 涓?BoxFedInput 鐨勫閲忓悓婧愶細瓒呭嚭杩欎釜鏁扮殑鑵垮杺涓嶈繘褰㈠弬锛孎edPinRow
            // 鍙細閫€鍖栨垚 k+1 鐨勫亣琛屽彿锛屼笉鍐嶈鏀剁嚎鏁版嵁锛堝厓浠舵湰浣撶収鏃х敾锛?
            const int legMax = 16;
            // 鏈鐧昏杩?m_feedLegs 鐨勮捣鐐癸細鏀剁嚎鐢诲畬鍚庢寜瀹冪粰杩欐壒鑵胯ˉ鍛戒腑鏍煎彸缂?
            //锛堣吙灏鹃偅娈垫敹绾夸篃灞炰簬杩欐潯鑵匡紝瑙佷笅闈㈢殑琛ユ牸锛?
            const size_t legFirstIdx = m_feedLegs.size();
            // 鍚勮吙鐨勫彾鐢诲湪寮曡剼琛屼笂锛氱櫥璁?鐢诲嚭鏉ョ殑"鍛戒腑鍑犱綍瑕佺敤鍒拌鍙凤紙宓屽鍠傚吇
            // 骞惰仈鏃堕€愬眰杩樺師锛岃 m_feedLegRow锛?
            const int feedRowSaved = m_feedLegRow;
            // 杞﹂亾琛屽垎閰嶏紙P5 璧峰敮涓€鍑哄 LdAllocFeedLanes 鈥斺€?CODESYS 褰級锛氭瘡鏉¤鍠?
            // 寮曡剼涓€鏉＄嫭绔嬭溅閬擄紝杞﹂亾浠庢瘝绾胯捣绗旓紱杞﹂亾琛?鈮?寮曡剼琛岋紝涓?鈮?鍒嗛厤鍩虹嚎
            // m_feedLaneBase锛堟湰涓茶仈閲屽墠闈㈠厔寮熷崰鎺夌殑瀛楃琛屼箣涓嬶紝涓茶仈寰幆鎺ㄨ繘锛夆€斺€?
            // 鍓嶇紑鏄琛屾柟鍧楁椂杞﹂亾琚《鍒板紩鑴氳涔嬩笅锛屾敹绾垮湪妗嗙紭钀界珫鐩存杩涘紩鑴氾紝
            // 鏀矾涓嶅啀妯┛鍓嶇疆妗嗭紙鍨傜洿璁╁紑鍙栦唬鏃╁厛鐨勬按骞宠寮€ + SET 绾跨珫绾匡級銆?
            // 閫愯吙鍒嗗甫锛氬甫楂橈紳鑵垮唴瀹归珮搴︼紙宓屽鍠傚吇骞惰仈鐨勫甫鐢卞畠鑷繁鐨勮溅閬撴拺楂橈紝
            // "鏃犻檺宓屽鍠傚吇"锛夛紝涓嬩竴甯︿粠涓婁竴甯︿笅缂橈紙鐣?1 瀛楃鍏变韩鍨簳绌鸿锛夎捣銆?
            const int laneBaseSaved = m_feedLaneBase;
            int laneRow[16], pinRows[16], laneCount = 0, charHUnused = 0;
            LdAllocFeedLanes(p, fed, fedN, ins, InsnBoxRows(feedWhich, feedBox),
                             laneBaseSaved, laneRow, pinRows, &laneCount, &charHUnused);
            (void)charHUnused;   // 钀界瑪涓嶆秷璐瑰甫楂橈紙瀹冨湪 CountHeight/LdBuildBounds 閲岀敤锛?
            for(i = 0; i < p->count-1; i++) {
                const int pinRow = (i < 16) ? pinRows[i] : FedPinRow(ins, fed, fedN, i);
                const int row = (i < legMax && laneRow[i] >= 0) ? laneRow[i] : pinRow;
                *cx = legX0;
                *cy = cy0 + row*INSN_PIN_PITCH;
                m_feedLegRow = row;
                // 杩涙€佹亽涓?姣嶇嚎涓婃湁鑳介噺"锛氫骇鐮侀噷鍒嗘敮璧锋墜灏辨槸 INT_SET_BIT parThis
                //锛堣 intcode.cpp 鐨勫杺鍏诲垎鏀級锛屼豢鐪熼厤鑹插繀椤诲悓鍙ｅ緞 鈥斺€?鎷挎绾х殑
                // poweredBefore 褰撲笂娓革紝鑵夸笂鐨勮Е鐐逛細琚敾鎴?涓婃父娌＄數"锛屼笌瀹冨乏渚?                // 閭ｆ鐓?TRUEQ 鐢荤殑杩涚嚎銆佸彸渚х敱 legPowered 鐢荤殑鏀剁嚎鑷浉鐭涚浘銆?
                m_feedLaneBase = 0;   // 鑵垮唴瀹硅嚜鎴愪竴涓绌洪棿锛堣杞﹂亾琛屽垎閰嶏級
                BOOL poweredThis = DrawElement(Hcr, p->contents[i].which,
                                               p->contents[i].d.any, cx, cy,
                                               TRUEQ);
                m_feedLaneBase = laneBaseSaved;
                m_feedLegRow = feedRowSaved;
                if(i < legMax) {
                    legEndC[i] = *cx - 1.0;
                    legRow[i] = row;
                    legPinRow[i] = pinRow;
                    legPowered[i] = poweredThis;
                }
                if(row >= 1) PoweredText(Hcr, poweredThis);
            }

            // 鏂瑰潡鐪熷疄妗嗙紭锛氭湁鏈杺鍏昏緭鍏ュ疄鍙傛椂锛屾澶栧疄鍙傛柟鍧椾細鎶婃缂樺彸绉昏浣?
            // 锛圛nsnBoxLeftEdgeC 涓?DrawInsnBox 鍚屼竴鏉＄畻寮忥級銆傚繀椤诲湪**鍒嗘敮鍏ㄩ儴
            // 鐢诲畬涔嬪悗**鍙栵細鍒嗘敮閲岀殑鍏冧欢锛堣蛋绾垮彾銆佹寚浠ょ洅锛夐兘浼氭妸
            // m_lastInsnBoxRight 鎺ㄥ埌鑷繁鍙崇紭锛屾柟鍧楀乏缂樻嵁姝ゅ彸绉?鈥斺€?鍦ㄥ垎鏀箣鍓?
            // 鍙栵紝閲忓埌鐨勬槸绉讳綅鍓嶇殑鏃ф缂橈紝鏀剁嚎姝㈠湪妗嗙紭宸︿晶锛屾敮璺湅璧锋潵灏辨槸
            // "宸竴鎴病杩涙"銆傚彇瀹岀珛鍒荤敾鏂瑰潡锛屼腑闂翠笉澶瑰埆鐨勬寚浠ょ洅缁樺埗锛屼袱澶?
            // 鍙栧€兼墠涓€鑷淬€俬elper 閲忓浼氬垏鐢荤瑪瀛椾綋锛岀敤瀹屾仮澶嶃€?
            const QFont fontSaved = Hcr->font();
            const qreal boxEdgeC = InsnBoxLeftEdgeC(Hcr, feedWhich, feedBox,
                                                    boxCx);
            Hcr->setFont(fontSaved);

            // 鑵垮熬鈫掓缂橀偅娈垫敹绾夸篃灞炰簬杩欐潯鑵匡細鎶婅繖鎵硅吙鐨勫懡涓牸鍙崇紭琛ュ埌妗嗙紭銆?
            // 涓嶈ˉ鐨勮瘽锛岀偣鍦?SET 閭ｆ潯绾?鐨勪腑娈典粈涔堥兘鍛戒笉涓?鈥斺€?鑵块噷鐨勫彾鐧昏鍦?rung
            // 琛屻€佺敾鍦ㄥ紩鑴氳锛屾部鏍兼壂杩囧幓鍙細纰板埌瀹冭嚜宸辩殑鐧昏骞界伒鏍硷紙瑕佹帓闄わ紝鍚﹀垯
            // rung 璧扮嚎姘歌繙鐐逛笉鍒帮級鍜屾柟鍧楁湰浣擄紙鍠傚吇骞惰仈鐩存帴鎴愬憳锛屼篃瑕佹帓闄わ級锛屾渶鍚?
            // 钀藉埌 MoveCursorNear 鐨勫厹搴曚笂锛氶偅涓€甯︽槸璧扮嚎濉厖鏍硷紝閫変腑鐨勬槸濉厖鍣紝
            // 鎻掑叆鐐逛笉璺熻繖鏉＄嚎锛堢敤鎴凤細"Set 鑾峰彇涓嶅埌鎻掑叆鐐?锛夈€傚彸缂樻濂芥鍦ㄦ缂橈紝
            // 妗嗘湰浣撲粛褰掓柟鍧楋紝鐐规柟鍧楃収鏃ч€夋柟鍧椼€?
            {
                const qreal boxEdgePx = LdmXPadding() + boxEdgeC*LdmFontWidth();
                for(size_t j = legFirstIdx; j < m_feedLegs.size(); j++)
                    if(m_feedLegs[j].cell.right() < boxEdgePx)
                        m_feedLegs[j].cell.setRight(boxEdgePx);
            }

            // 琛ユ牸锛堟妸鎵嬶級锛氭挒涓婁富绾垮厓浠躲€佹病鑳界櫥璁颁笂鐨勮吙锛堣 DrawLeaf 鐨?legCellTaken锛?
            // 鍦ㄨ繖閲岃ˉ涓€涓┖浣?鈥斺€?鎵弿椤哄簭**浠庤灏惧線宸?*锛岃惤鐐硅嚜鐒跺湪姊骇鐢诲嚭鏉ョ殑鍐呭
            // 涔嬪锛屼笉浼氳鍚庨潰鐧昏鐨勭嚎鍦堥《鎺夛紱鍚屼竴鎵硅吙閫愭潯寰€鍚庨敊寮€锛堝啓杩涘幓鐨勬牸涓嶅啀鏄?
            // 绌虹殑锛夈€傛妸鎵嬪彧缁?SelectElement/FindSelected 鐢紱鐐归€?鎷栧姩/鏍囪涓€寰嬫寜
            // m_feedLegs 閲岀敾鍑烘潵鐨勫嚑浣曡蛋锛圠eafPixelRect/SymbolRectOf 涔熺収姝よ浣嶏級銆?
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

            // 鏀剁嚎锛氭按骞虫璧板湪**杞﹂亾琛?*涓婏紙璧风瑪鍦ㄥ垎鏀湯鍒?1锛氬垎鏀唴鍏冧欢鐨勫嚭绾?
            // 姝簬鑷繁鐨勬湯鍒?1锛屽瓧绗︽爡鏍煎彸绉?1 瀛楃鏀剁嚎锛屼粠鏈垪璧风敾浼氱暀涓?1 瀛楃
            // 璞佸彛锛夛紝鏀剁瑪鍦ㄧ湡瀹炴缂?boxEdgeC锛屼笌寮曡剼寮曠嚎/妗嗚竟鐩告帴銆傝溅閬撹锛濆紩鑴氳
            // 鏃讹紙甯告€侊細鏂瑰潡鍦ㄦ绾у紑澶淬€佹垨鍓嶇紑鍏ㄦ槸鍗曡鍏冧欢锛変笌鏃х敾闈竴鑷达紱杞﹂亾琚?
            // 鍓嶇紑澶氳鏂瑰潡椤跺埌涓嬮潰鏃讹紝鍦ㄦ缂樿惤绔栫洿娈典笂鍒板紩鑴氳銆佹帴寮曡剼寮曠嚎
            //锛圕ODESYS 鐨勮繘绾垮舰锛夈€傜珫鐩存涓嶇櫥璁帮紙涓庡乏姣嶇嚎鍚屽彛寰勶細涓嶆槸鍙懡涓殑
            // 璧扮嚎娈碉級銆傝璧扮嚎 = 鏂囧瓧琛?1锛堜笌鐩掑唴 wireRow 鍚屽紡锛夛紝姝ｅソ鎺ヤ綇鍒嗘敮
            // 鍏冧欢鑷韩鐢诲湪 *cy+1 鐨勫绾裤€?
            for(i = 0; i < legMax; i++) {
                if(legRow[i] < 1) continue;
                const qreal laneY = cy0 + legRow[i]*INSN_PIN_PITCH + 1;
                PoweredText(Hcr, legPowered[i]);
                DrawLineF(Hcr, legEndC[i], laneY, boxEdgeC, laneY);
                if(legRow[i] != legPinRow[i] && legPinRow[i] >= 0) {
                    const qreal pinY = cy0 + legPinRow[i]*INSN_PIN_PITCH + 1;
                    DrawLineNoSpan(Hcr, boxEdgeC, laneY, boxEdgeC, pinY);
                }
            }

            // 鏂瑰潡鏈綋锛氳 0 涓庢绾у悓琛岋紝鐢诲湪鍒嗘敮鍙充晶銆傚畠涓嶅睘浜庝换浣曚竴鏉¤吙 鈥斺€?
            // 鐧昏鍛戒腑鍑犱綍鐨勮吙琛屾爣蹇楀湪杩欓噷娓呮帀锛堝祵濂楀杺鍏诲苟鑱旀椂瀹冭繕鐣欑潃澶栧眰鑵跨殑
            // 琛屽彿锛屼細鎶婃柟鍧楁寜閭ｆ潯鑵跨殑琛岀櫥璁版垚"鑵夸笂鐨勫彾"锛?
            m_feedLegRow = -1;
            *cx = boxCx;
            *cy = cy0;
            poweredAfter = DrawElement(Hcr, feedWhich, feedBox, cx, cy,
                                       poweredBefore);

            *cx = ColStart(boxCol + boxCols);
            *cy = cy0;
            break;
        }

        int widthMax = CountWidthOfElement(which, elem, gStart);
        int heightMax = CountHeightOfElement(which, elem);

        poweredAfter = FALSEQ;

        int lowestPowered = -1;
        int downBy = 0;
        // F6锛圕ODESYS Visit(IBoxTreeParallel)锛孊oxTreePainter.cs:3288-3506锛夛細
        // 姣忔潯鏀矾鐨勮緭鍑鸿繛鎺ユ鎸?*璇ユ敮璺殑杈撳嚭鍊?*鐫€鑹诧紙杩炴帴浠?Online = 鏀矾
        // 缁撴灉锛?3346锛夛紝鎷彿鏈綋鎵嶆槸 OR 姹囧悎鍊硷紙P_OUT锛?3505锛夈€傚鎺ョ珫绾垮吋浠?
        // "鏀矾杈撳嚭娈?+ 姹囧悎"锛岄€愯鎸夎甯﹀綊灞炴敮璺殑杈撳嚭鍊煎彇鑹诧紱鏃у疄鐜板彧鎸?
        // lowestPowered 鎶?鏈€鍚庡甫鐢垫敮璺?浠ヤ笅鐨勮鏁存鐐逛寒锛屽鏀矾浜ら敊甯︾數鏃?
        // 鐫€鑹蹭笉绮剧‘銆備骇鐮佷晶姹囧悎浣嶏紙GenSymParThis/GenSymParOut锛変笌閲嶆斁宸插湪锛?
        // 杩欓噷绾樉绀哄彛寰勩€?
        std::vector<BOOL> branchPow;
        std::vector<int> bandLo, bandHi;   // 姣忔敮璺殑琛屽甫 [lo,hi)锛圥OS_HEIGHT 琛屽亸绉伙級
        auto& DisplayMatrix=_control->GetCircuit()->GetDisplayMatrix();
        auto& DisplayMatrixWhich=_control->GetCircuit()->GetDisplayMatrixWhich();
        for(int i = 0; i < p->count; i++) {
            BOOL poweredThis;
            // 杩欓噷**涓嶅啀**缁?閫変腑鍏冧欢鎵€鍦ㄧ殑閭ｆ潯骞惰仈鑵?鍨暣鏉¤吙鐨勮壊甯︺€傞偅绉嶈壊甯?
            // 鐨勫搴﹀彇鐨勬槸鍒嗘敮鍏ㄥ锛堜粠宸︿晶姹囨祦绔栫嚎涓€鐩寸敾鍒板彸渚ф眹娴佺珫绾匡級锛屼簬鏄?
            // 鍏冧欢宸﹀彸涓ゆ璧扮嚎閮借鍦堣繘浜嗗悓涓€涓柟妗嗛噷锛岀湅鐫€灏辨槸"绾夸篃琚竴璧烽€変腑
            // 浜?锛堢敤鎴凤細"涓轰粈涔堟垜鐐归€夊苟琛岀殑鏃跺€欎細涓€璧烽€夋嫨涓よ竟鐨勭嚎锛?锛夈€?
            // 閫変腑椤圭敱鍏冧欢鑷繁鐨勯€変腑甯︽寚鏄庡嵆鍙紙DrawElement 閲屾寜绗﹀彿鏈綋鐢伙紝
            // 瑙︾偣锛濅袱鏍圭珫鏉嗙殑妗嗐€佺嚎鍦堬紳閭ｆ寮э級锛岃吙鐨勫綊灞為潬涓婁笅绉诲姩鍒嗘敮鏉ヤ綋鐜般€?
            poweredThis = DrawElement(Hcr, p->contents[i].which,
                                      p->contents[i].d.any, cx, cy, poweredBefore);

            if(_control->IsSimulate()) {
                if(poweredThis) poweredAfter = TRUEQ;
                PoweredText(Hcr, poweredThis);
            }

            // 鐭敮璺ˉ濉厖鏍肩洿鍒版湰骞惰仈鍧楃殑閫昏緫鍒楀锛涙瘡鏍肩墿鐞嗗搴﹀彇鍒楄〃
            // 锛堝彲鑳借鍒殑琛岀殑鏂瑰潡鏀剁獎杩囷級
            while(LogicalColAt(*cx) < gStart + widthMax) {
                int gx = LogicalColAt(*cx);
                int gy = *cy/LdmPosHeight();

                if(CheckBoundsUndoIfFails(gx, gy)) return FALSEQ;

                if(DM_OUT_OF_BOUNDS(gx, gy)) {
                    ReportRungTooWideOnce(gx, gy);
                    return FALSEQ;
                }
                DisplayMatrix[gx][gy] = _control->GetCircuit()->GetDisplayMatrixFiller();
                DisplayMatrixWhich[gx][gy] = ELEM_PADDING;

                //                    char buf[256];
                //                    int j;
                //                    for(j = 0; j < LdmPosWidth(); j++) {
                //                        buf[j] = '-';
                //                    }
                //                    buf[j] = '\0';
                //DrawChars(Hcr, *cx, *cy + (LdmPosHeight()/2), buf);
                const int wcell = ColStart(gx + 1) - ColStart(gx);
                DrawLine(Hcr,*cx-1,*cy + (LdmPosHeight()/2),*cx+wcell-1,*cy + (LdmPosHeight()/2));
                *cx += wcell;
            }

            *cx = cx0;
            int justDrewHeight = CountHeightOfElement(p->contents[i].which,
                                                      p->contents[i].d.any);
            *cy += LdmPosHeight()*justDrewHeight;

            downBy += justDrewHeight;
            branchPow.push_back(poweredThis);
            bandLo.push_back(downBy - justDrewHeight);
            bandHi.push_back(downBy);
            if(poweredThis) {
                lowestPowered = downBy - 1;
            }
        }
        *cx = ColStart(gStart + widthMax);
        *cy = cy0;

        int j;
        BOOL needWire;

        // P7-1锛圠D_BRACE=1锛夛細骞惰仈澶ф嫭鍙枫€侰ODESYS Visit(IBoxTreeParallel) 宸﹀彸
        // 鍚勪竴鏋?NWLBraceConnectorCell锛堝 2px銆丏oubled=UseParallelLines 鍙岀嚎
        // 妗ｏ級銆備富绾挎部鐢ㄦ棦鏈夊鎺ョ珫绾匡紙璺ㄥ害锛濋琛屼腑绾库啋鏈涓嚎锛屽嵆缁勯珮锛夛紝鍓嚎
        // 宸︾Щ 2px锛岄《/搴曟í杈瑰湪棣栨湯琛屼腑绾挎敹鍙ｆ垚"["锛涘壇绾块殢涓荤嚎鐨勮杩涜壊閫愯鐢汇€?
        // 涓?VerticalWire 鍚屽彛寰勭殑绾敾绾匡紝涓嶇櫥璁板懡涓€傞粯璁ゅ叧锛氬儚绱犻浂鍥炲綊銆?
        const int ldBrace = LdEnvParallelBrace();
        const qreal ldBraceGap = 2.0/LdmFontWidth();

        if(LogicalColAt(*cx) != ColsAvailable) {
            needWire = FALSEQ;
            for(j = heightMax - 1; j >= 1; j--) {
                // F6锛氭湰琛岃惤鍦ㄥ摢鏉℃敮璺殑琛屽甫閲岋紝灏辨寜閭ｆ潯鏀矾鐨勮緭鍑哄€煎彇鑹?                //锛堟敮璺緭鍑鸿繛鎺ユ璇箟锛涙湭褰掑睘鐨勮鎸夋柇鐢电伆锛?
                BOOL segPow = FALSEQ;
                for(size_t b = 0; b < branchPow.size(); b++) {
                    if(j >= bandLo[b] && j < bandHi[b]) {
                        segPow = branchPow[b];
                        break;
                    }
                }
                PoweredText(Hcr, segPow);
                if(DisplayMatrix[LogicalColAt(*cx) - 1][*cy/LdmPosHeight() + j]) {
                    needWire = TRUEQ;
                }
                if(needWire) {
                    VerticalWire(Hcr, *cx - 1, *cy + j*LdmPosHeight());
                    if(ldBrace)
                        DrawLineF(Hcr, (qreal)(*cx - 1) - ldBraceGap,
                                       *cy + (j-1)*LdmPosHeight() + LdmPosHeight()/2,
                                       (qreal)(*cx - 1) - ldBraceGap,
                                       *cy + j*LdmPosHeight() + LdmPosHeight()/2);
                }
            }
            if(needWire && ldBrace) {
                const qreal xMain = (qreal)(*cx - 1);
                const qreal yTop = *cy + LdmPosHeight()/2;
                const qreal yBot = *cy + (heightMax-1)*LdmPosHeight() + LdmPosHeight()/2;
                DrawLineF(Hcr, xMain - ldBraceGap, yTop, xMain, yTop);
                DrawLineF(Hcr, xMain - ldBraceGap, yBot, xMain, yBot);
            }
            // stupid special case
            if(lowestPowered == 0 && _control->IsSimulate()) {
                EmphText(Hcr);
                DrawChars(Hcr, *cx - 1, *cy + (LdmPosHeight()/2), "+", poweredAfter);
            }
        }

        PoweredText(Hcr, poweredBefore);
        needWire = FALSEQ;
        for(j = heightMax - 1; j >= 1; j--) {
            if(DisplayMatrix[gStart][*cy/LdmPosHeight() + j]) {
                needWire = TRUEQ;
            }
            // 骞惰仈鍧楄创宸︽瘝绾挎椂锛坈x0 == 0锛夎繖鏉″鎺ョ珫绾胯惤鍦ㄦ瘝绾块偅涓€鍒楋紙瀛楃鍒?
            // -1锛夛紝鏁存潯琚€氶珮鐨勬瘝绾垮疄蹇冩潯鐩栦綇锛氱敾鍑烘潵鍙槸鎶婃瘝绾垮姞瀹?1px锛屽嵈鎶?
            // 瀹冪櫥璁版垚涓€鏉?鑳戒笉鑳介€変腑鐨勮蛋绾? 鈥斺€?浜庢槸姣嶇嚎涓婂嚟绌哄鍑轰竴娈靛彲鍛戒腑鐨?
            // 绔栫嚎锛堢偣姣嶇嚎浼氶€変腑涓€澶ф埅绔栫嚎銆佹帶鍒剁偣閲屼篃澶氫竴鏋氬帇鍦ㄦ瘝绾夸笂鐨勮彵褰級銆?
            // 姣嶇嚎鏈韩灏辨妸涓ゆ潯鑵胯繛濂戒簡锛岃繖閲岀洿鎺ヤ笉鐢汇€?
            if(needWire && cx0 - 1 >= 0) {
                VerticalWire(Hcr, cx0 - 1, *cy + j*LdmPosHeight());
                if(ldBrace)
                    DrawLineF(Hcr, (qreal)(cx0 - 1) - ldBraceGap,
                                   *cy + (j-1)*LdmPosHeight() + LdmPosHeight()/2,
                                   (qreal)(cx0 - 1) - ldBraceGap,
                                   *cy + j*LdmPosHeight() + LdmPosHeight()/2);
            }
        }
        if(needWire && ldBrace && cx0 - 1 >= 0) {
            const qreal xMain = (qreal)(cx0 - 1);
            const qreal yTop = *cy + LdmPosHeight()/2;
            const qreal yBot = *cy + (heightMax-1)*LdmPosHeight() + LdmPosHeight()/2;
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
    int lead = (LdmPosWidth() - strlen(str))/2;
    ThisHighlighted = TRUEQ;
    if(m_cullActive) {
        // 瑙嗗彛瑁佸壀锛歔END] 鏍囪锛堟í绾?+ 鏂囧瓧鐢诲湪 cy+LdmPosHeight()/2 閭ｄ竴琛岋級鏁村潡
        // 閮藉湪钀界瑪鑼冨洿澶栧氨璺宠繃銆傚垽瀹氬甫瑕佺僵浣忔枃瀛楃殑涓嬬紭锛堝熀绾?+ 涓嬩几閮級锛?
        // 鍚﹀垯鍒嗗箙閲嶇粯鍘嬪埌鏂囧瓧涓嬪崐鎴椂鏍囪琚烦杩囥€佽甯﹀彧鍓╄儗鏅壊銆?
        const QRectF band(0, cy*LdmFontHeight() + LdmYPadding() - LdmFontHeight(),
                          ColsAvailable*LdmPosWidth()*LdmFontWidth() + LdmXPadding(),
                          5*LdmFontHeight());
        if(!m_cullRect.intersects(band.toAlignedRect()))
            return;
    }
    qreal offset=0.2;
    DrawLineF(Hcr,cx-1,cy + (LdmPosHeight()/2),cx+lead-offset,cy + (LdmPosHeight()/2));
    DrawChars(Hcr, cx + lead, cy + (LdmPosHeight()/2), str,false);
    i=lead+strlen(str);
    DrawLineF(Hcr,cx+i-1+offset,cy + (LdmPosHeight()/2),cx+ColsAvailable*LdmPosWidth()-1,cy + (LdmPosHeight()/2));

}

constexpr int X_RIGHT_PADDING = 30;//-----------------------------------------------------------------------------
// 鎶婇€変腑鐨勫厓浠舵粴杩涜鍙ｃ€傚彧鍦ㄩ€変腑浣嶇疆鍙樹簡鐨勬椂鍊欏姩婊氬姩鏉♀€斺€旂粯鍒舵湯灏捐皟鍒拌繖閲岋紝
// 婊氬姩鍙堜細瑙﹀彂涓€娆￠噸缁橈紝涓嶅姞杩欓亾闂镐細鑷繁鍜岃嚜宸辫浆銆?
//-----------------------------------------------------------------------------
void DrawWidget::ScrollSelectedIntoView()
{
    if(qEnvironmentVariableIsSet("LD_NO_SCROLLSEL")) return;   // 鎺掗殰鐢?
    if(SelectedPxRect.isNull()) {
        LastScrolledRect = QRect();
        return;
    }
    if(SelectedPxRect == LastScrolledRect)
        return;
    LastScrolledRect = SelectedPxRect;

    // ensureVisible 鍚冪殑鏄鍙ｅ儚绱狅細鍐呭鍧愭爣 脳 缂╂斁
    const QRect wr = ToWidget(SelectedPxRect);
    _control->GetScrollArea()->ensureVisible(wr.center().x(), wr.center().y(),
                                             wr.width(), wr.height());
}
void DrawWidget::DrawLine(PainterPtr Hcr, int sx, int sy, int dx, int dy)
{
    int x0 = sx * LdmFontWidth() + LdmXPadding()+LdmFontWidth()/2;
    int y0 = sy * LdmFontHeight() + LdmYPadding()-LdmFontHeight()/4;
    int x1 = dx * LdmFontWidth() + LdmXPadding()+LdmFontWidth()/2;
    int y1 = dy * LdmFontHeight() + LdmYPadding()-LdmFontHeight()/4;
    if(m_cullActive) {
        // 钀界瑪鑼冨洿涔嬪锛氳繛璧扮嚎鐧昏涓€璧疯烦杩団€斺€斿尯澶栫殑绾跨偣涓嶅埌涔熺敤涓嶄笂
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
    qreal x0 = sx * LdmFontWidth() + LdmXPadding()+LdmFontWidth()/2;
    qreal y0 = sy * LdmFontHeight() + LdmYPadding()-LdmFontHeight()/4;
    qreal x1 = dx * LdmFontWidth() + LdmXPadding()+LdmFontWidth()/2;
    qreal y1 = dy * LdmFontHeight() + LdmYPadding()-LdmFontHeight()/4;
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
    // 瑙嗗彛瑁佸壀锛氭暣涓查兘鍦ㄦ湰甯ц惤绗旇寖鍥翠箣澶栧氨鐩存帴杩斿洖銆傞€愬瓧绗?TextOut 鏄暣骞?
    // 缁樺埗閲屾渶璐电殑涓€绗旓紝澶х▼搴忔粴鍔ㄥ崱椤夸富瑕佸氨鍘嬪湪杩欓噷銆?
    if(m_cullActive) {
        const int len = (int)strlen(str);
        if(len > 0) {
            const QRectF box(cx*LdmFontWidth() + LdmXPadding() - LdmFontWidth(),
                             cy*LdmFontHeight() + LdmYPadding() - LdmFontHeight() + yPxOffset,
                             (len + 2)*LdmFontWidth(), 3*LdmFontHeight());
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
        int x = cx * LdmFontWidth() + LdmXPadding();
        int y = cy * LdmFontHeight() + LdmYPadding() + yPxOffset;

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
    // 鎹㈢畻鎴愬唴瀹瑰儚绱狅細widget 灏哄鏄?鍐呭灏哄脳缂╂斁"锛屼笉闄ゅ洖鏉ヤ細绠楀嚭閿欒鐨勫垪鏁?
    int rw = qRound(width() / m_zoom);

    return (rw - (LdmXPadding() + X_RIGHT_PADDING)) / (LdmPosWidth()*LdmFontWidth());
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
    // GetIOListTop 鏄埗甯冨眬缁欑殑瑙嗗彛鍍忕礌锛氶櫎鍥炵缉鏀炬墠鏄唴瀹瑰儚绱?
    return (qRound(_control->GetIOListTop() / m_zoom) - LdmYPadding() - adj)
           / (LdmPosHeight()*LdmFontHeight());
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
// 瑙嗗彛瑁佸壀 + 澶氱紦鍐叉覆鏌撶殑瀹為檯瀹炵幇锛岃 drawwindow.h 閲岀殑鎴愬憳璇存槑銆?
//-----------------------------------------------------------------------------
// 鍐呭鐗堟湰锛氱紪杈?浠跨湡鍒锋柊锛坲pdate()/repaint()/UpdateRequest锛変竴娆?+1锛?
// 浠讳綍缁樺埗缁撴灉涓€鏃﹀拰杩欎釜鐗堟湰缁戝畾锛岀増鏈彉浜嗗氨蹇呴』閲嶇敾
void DrawWidget::MarkContentDirty(void)
{
    ++m_contentVersion;
    if(m_contentVersion == 0) m_contentVersion = 1;
    // P3锛氶€愭绾ф繁搴︽寚绾逛綔搴?鈥斺€?涓嬩竴娆＄粯鍒舵寜鏂板唴瀹归噸绠楋紙鍙畻涓€娆★紝涔嬪悗
    // 婊氬姩/鎮仠/瑕嗙洊灞傚埛鏂板鐢ㄥ悓涓€鎵规寚绾癸級銆?*涓嶈**鍦ㄨ繖閲岀洿鎺ラ噸寤猴細閭ｄ細璁?
    // 姣忔缂栬緫閮界珛鍒讳粯涓€閬?O(妯″瀷) 鍝堝笇锛岃€屽鏁扮紪杈戝悗鍙噸缁樹竴涓ゆ銆?
    m_rungFPValid = false;
    m_matrixValid = false;   // 鏄剧ず鐭╅樀瑕佹寜鏂板唴瀹规暣骞呴噸寤?
    // 鍐呭涓€鍙橈紝璧扮嚎娈电殑鍑犱綍灏卞彲鑳藉彉锛涜€屼笖鏀瑰唴瀹圭殑閭ｄ簺璺緞锛堥敭鐩樿蛋鏍笺€佽彍鍗曟彃鍏ャ€?
    // 鎾ら攢/閲嶅仛銆佸垹鍏冧欢锛夊鍗婂悓鏃跺姩浜嗘彃鍏ラ敋鐐广€傜嚎閫変腑涓€寰嬭嚜鍔ㄨВ闄?鈥斺€?鍚﹀垯瀹冧細
    // 涓€鐩存妸鍏冧欢閫変腑鎬佸帇鐫€涓嶇敾锛岀湅璧锋潵鍍?鍏冧欢閫変笉涓簡"銆?
    // 娉ㄦ剰锛氱偣閫夎蛋绾跨殑鍏ュ彛瑕佸厛 MarkContentDirty 鍐?SelectWireAt锛屼笉鑳藉弽銆?
    m_wireSelActive = false;
    // 寮曡剼寮曠嚎鐨勯€変腑鍚屾牱浣滃簾锛歮_pinSelBox 涔熸槸 ElemLeaf*锛屾ā鍨嬩竴閲嶅缓灏辨槸鎮瀭
    ClearPinSelection();
    // 鎻掑叆鐐圭洰鏍囧悓鏍疯璺熺潃浣滃簾锛歮_spotTarget 鏄ā鍨嬮噷鐨?
    // Leaf*锛屾挙閿€/閲嶅仛/
    // 瑁呰浇浼氭暣妫甸噸寤烘ā鍨嬫妸鏃у彾閲婃斁鎺夛紝鑰?DrawInsertMarkers 姣忓抚閮借鎷垮畠绠?
    // LeafPixelRect 鈥斺€?鐣欑潃灏辨槸鎮瀭鎸囬拡锛屼笅涓€娆￠噸缁樼洿鎺ヨ宸查噴鏀惧唴瀛橈紙鈶?c) 閭ｄ釜
    // 闂存瓏娈甸敊璇細鏃ュ織鎬绘槸鍋滃湪 spot_yellow 涓€杩炰覆 mc->Undo() 涔嬪悗锛夈€傛竻鎺夋槸瀹夊叏
    // 鐨勪竴渚э細鎷栧姩涓瘡娆?mouseMoveEvent 閮戒細閲嶈窇 ProbeSpot 鎶婃爣璁拌ˉ鍥炴潵銆?
    ClearSpot();
}

// G11 鐪熉峰眬閮ㄥけ鏁堬紙澹版槑澶勬湁瀹屾暣娉ㄩ噴锛夈€傝剰妲戒綅鎸囬拡鏉ヨ嚜 Simulate 鐨勫樊鍒嗗彴璐?
void DrawWidget::MonitorRepaint(const std::set<BOOL *> &powDirty, bool varDirty)
{
    if(varDirty || powDirty.empty() || !m_bufEnabled || !m_cullEnabled
       || m_bufRect.isEmpty()) {
        m_bufValid = QRegion();   // 瀹氫綅涓嶄簡锛氬彲瑙佸尯鏁翠綋閲嶇敾锛堢紦鍐插唴锛?
    } else {
        Circuit *cir = _control ? _control->GetCircuit() : nullptr;
        QRectF dirty;
        if(cir != nullptr) {
            auto &dm = cir->GetDisplayMatrix();
            for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
                for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
                    ElemLeaf *m = dm[i][j];
                    if(m == nullptr || powDirty.count(&m->poweredAfter) == 0)
                        continue;
                    const QRect r = CellRectPx(i, j);
                    dirty = dirty.isNull() ? QRectF(r) : dirty.united(QRectF(r));
                }
            }
        }
        if(dirty.isNull()) {
            // 妲戒綅瀵逛笉涓婁换浣曠櫥璁板彾锛堢┖姊骇闂ㄦ帶缈昏浆銆佹姌鍙犵綉缁滅瓑锛夛細淇濆畧鏁村箙
            m_bufValid = QRegion();
        } else {
            // 璺ㄦ牸绾挎銆佹瘝绾垮紩鍏ユ銆佹澶栧疄鍙?鍊兼柟鍧楋細妯珫鍚勮鍑轰竴娈?
            dirty.adjust(-1.5*LdmPosWidth()*LdmFontWidth(), -(qreal)LdmFontHeight(),
                         1.5*LdmPosWidth()*LdmFontWidth(), (qreal)LdmFontHeight());
            m_bufValid -= QRegion(dirty.toAlignedRect());
        }
    }
    QWidget::repaint();   // 鍚屾鐩寸粯锛氱粫寮€ UpdateRequest 鍏滃簳锛堥偅鏉¤矾 bump 鍐呭鐗堟湰锛?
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
    // QWidget::update() 涓嶆槸铏氬嚱鏁帮紝缁?
    // get* 璋冪敤鐨勯偅鏉¤矾寰勯潬杩欓噷鍏滀綇锛?
    // 鏇存柊璇锋眰鎰忓懗鐫€"绂诲睆缂撳啿鍙兘鏃т簡"锛屼綔搴熺紦鍐插苟鎸夋柊鍐呭閲嶇敾涓€娆°€?
    // 娉ㄦ剰鍙綔搴熷埌"缂撳啿 + 鏄剧ず鐭╅樀"杩欎竴灞傦紝**涓嶈蛋 MarkContentDirty** 鈥斺€?
    // 鏇存柊璇锋眰涓嶄唬琛ㄦā鍨嬪姩浜嗭紝璧扮嚎/寮曡剼閫変腑涓庢彃鍏ョ偣杩樻寚鍚戞椿鐫€鐨勫彾锛岃窡鐫€
    // 浣滃簾鏄繃搴﹀弽搴旓細鐢ㄦ埛鐐瑰畬寮曡剼寮曠嚎锛屼竴鏉¤繜鍒扮殑 UpdateRequest 灏变細鎶?
    // 閫変腑娓呮帀锛岀揣鎺ョ潃鐨?Ctrl+K锛堟彃鍏ヨЕ鐐癸級灏辨钀界┖銆?
    if(event->type() == QEvent::UpdateRequest) {
        ++m_contentVersion;
        if(m_contentVersion == 0) m_contentVersion = 1;
        m_matrixValid = false;
    }
    // 瀵肩嚎閫変腑鏃舵妸 Del 浠?鍒犻櫎鍏冧欢"鐨?
    // ion 蹇嵎閿偅閲屾姠杩囨潵
    //锛圫hortcutOverride 鍏堜簬 QAction 蹇嵎閿Е鍙戯級锛屾敼璧板绾垮垹闄よ涔?
    if(event->type() == QEvent::ShortcutOverride && HasWireSelection() &&
       !_control->IsSimulate() && !_control->IsMonitor()) {
        QKeyEvent *ke = static_cast<QKeyEvent *>(event);
        if(ke->key() == Qt::Key_Delete && !ke->modifiers()) {
            event->accept();
            return true;
        }
        // 閫変腑鐨勬槸"浣嶈緭鍏ュ紩鑴氬紩绾?鏃讹紝Ctrl+K锛堟彃鍏ヨЕ鐐癸級涔熶笉鍐嶈蛋 QAction锛?
        // 鏀规垚"鎶婅繖涓?
BOOL 褰㈠弬鍙樻垚鎸傝Е鐐圭殑鍠傚吇鏀矾"锛堣 keyPressEvent锛?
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
        MarkContentDirty();   // 瀛椾綋/閰嶈壊鍙樹簡锛氭棫浣嶅浘涓嶅彲鐢?
        break;
    default:
        break;
    }
    QWidget::changeEvent(event);
}

//-----------------------------------------------------------------------------
// 鏈?widget 鍐呭彲瑙佺殑瑙嗗彛鐭╁舰锛坵idget 鍧愭爣锛夈€傛粴鍔ㄥ鍣ㄦ妸瀛愭帶浠舵粴鍑鸿鍙ｏ紝
// visibleRegion() 缁欏嚭鐨勬鏄湡姝ｈ兘鐢诲埌鐨勯儴鍒嗭紱绂诲睆鏁村箙鎶撳浘鏃跺畠鏄暣骞呫€?
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 瑙嗗浘缂╂斁锛氬唴瀹瑰潗鏍?鈫?瑙嗗彛鍍忕礌銆傜粯鍒跺師璇€佸懡涓祴璇曠櫥璁拌〃缁熶竴鐢ㄥ唴瀹瑰潗鏍囷紝
// 鍙湁"榧犳爣浜嬩欢鍏ュ弬"涓?璐村浘鐩爣"涓ょ闇€瑕佹寜 m_zoom 鎹㈢畻銆?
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
    // 鍐呭灏哄涓嶉殢缂╂斁鍙橈紙"widget 灏哄 = 鍐呭灏哄 脳 zoom"鏄粯鍒剁淮鎸佺殑涓嶅彉寮忥級锛?
    // 鎵€浠ヨ繖閲岃兘绔嬪埢鎸夋柊 zoom 鎹㈢畻灏哄 鈥斺€?绔嬪埢 resize 鏄负浜嗚婊氬姩鍖哄紑濮嬫洿鏂?
    // 婊氬姩鑼冨洿锛寃heelEvent 鐨勯敋瀹氳ˉ鍋挎墠鏈夌殑鍙挸锛堝彧绛変笅涓€娆＄粯鍒剁殑璇濓紝琛ュ伩鍊?
    // 浼氬厛琚棫鑼冨洿閽虫帀锛屽厜鏍囦笅鐨勫浘鍏冪収鏃ц烦璧帮級銆?
    if(m_zoom > 0.0) {
        const QSize content(qRound(width() / m_zoom), qRound(height() / m_zoom));
        m_zoom = z;
        resize(qRound(content.width() * z), qRound(content.height() * z));
    } else {
        m_zoom = z;
    }
    m_forceResize = true;      // 璁╀笅涓€娆＄粯鍒舵妸绐楀彛灏哄鏀规垚鍐呭灏哄脳缂╂斁
    MarkContentDirty();        // 缂撳啿鍍忕礌灏哄闅忕缉鏀惧彉鍖栵細鏁翠綋浣滃簾
    update();
    emit zoomChanged(m_zoom);
}

void DrawWidget::wheelEvent(QWheelEvent *event)
{
    if(event->modifiers() & Qt::ControlModifier) {
        const int dy = event->angleDelta().y();
        if(dy != 0) {
            // ---- 缂╂斁閿氬畾锛氬厜鏍囦笅鐨勫唴瀹圭偣鍦ㄨ鍙ｉ噷鐨勪綅缃繚鎸佷笉鍙?----
            // 浜嬩欢鍧愭爣鏄?widget 鍧愭爣锛? 鍐呭鍧愭爣 脳 zoom锛夛紱婊氬姩鍖烘妸 widget 婊氳繃
            // (h,v) 鍍忕礌锛屾晠"瑙嗗彛鍐呬綅缃? = widgetPos - scrollValue銆傚悓涓€鍐呭鐐?
            // 缂╂斁鍚庣殑鏂?widget 浣嶇疆鏄?content 脳 newZoom锛屾妸婊氬姩鍊艰ˉ鎴?
            // "鏂颁綅缃?- 鍘熻鍙ｅ唴浣嶇疆"鍗冲彲銆?
            QScrollArea *sa = _control ? _control->GetScrollArea() : nullptr;
            QScrollBar *hb = sa ? sa->horizontalScrollBar() : nullptr;
            QScrollBar *vb = sa ? sa->verticalScrollBar() : nullptr;
            const QPointF vp = event->position();
            const double oldZoom = m_zoom;
            const QPointF content(vp.x() / oldZoom, vp.y() / oldZoom);
            const QPointF inViewport(vp.x() - (hb ? hb->value() : 0),
                                     vp.y() - (vb ? vb->value() : 0));

            SetZoom(m_zoom * (dy > 0 ? 1.1 : 1.0 / 1.1));

            // 婊氬姩鑼冨洿瑕佺瓑婊氬姩鍖哄鐞嗗畬 widget 鐨勫昂瀵稿彉鍖栨墠鏄柊鐨勶紙鍚屼竴鎷嶉噷
            // setValue 浼氳鏃?range 閽虫帀锛夛紝鎵€浠ヨˉ鍋挎斁鍒颁笅涓€鎷嶏紱婊氬姩鏉＄敤
            // QPointer 鎸佹湁锛屽厤寰楁湡闂磋閿€姣併€?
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
    event->ignore();           // 浜ょ粰婊氬姩鍖烘粴鍔?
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
// 鍐呭鎸囩汗锛氭妸褰卞搷鐢婚潰鐨勪笢瑗挎姌鎴愪竴涓?64 浣嶅搱甯岋紝鐢ㄦ潵鍙戠幇"娌＄粡 update()/repaint()
// 鐨勫唴瀹瑰彉鍖?锛堜緥濡傚閮ㄧ洿鎺ユ敼妯″瀷锛夈€傞€愰」閮芥槸甯告暟绾ц鍙栵紝涓庡ぇ绋嬪簭鏃犲叧鐨勯儴鍒?
// 鍙彇姊骇绾х姸鎬併€?
//---- P3 澧為噺閲嶅缓锛?026-10-09锛夛細閫愭绾ф繁搴︽寚绾?---------------------------------
// 甯冨眬缂撳瓨鐨勫け鏁堢矑搴︿粠"鍏ㄥ眬鍐呭鐗堟湰"鏀规垚"閫愭绾ф繁搴︽寚绾?銆傚叏灞€鐗堟湰鍙蜂竴璧风紪杈?
// 璁╂墍鏈夋绾уけ閰嶏紙鏀逛竴涓Е鐐逛篃鏁村箙閲嶆帓锛夛紝鑰岀缉鏀?鎮仠/浠跨湡鍒锋柊杩欎簺"鍑犱綍鍏ㄥ眬閲?
// 鎵嶇湡鐨勪笌鍏蜂綋姊骇鏃犲叧銆傝繖閲屾妸涓よ€呭垎寮€锛?
//   路 鍏ㄥ眬椤癸紙LayoutEpoch锛夛細鍏夋爣/浠跨湡/缂栬緫鎬?灏哄/鍒楀/鍏夋爣椋庢牸/缂╂斁锛?
//   路 閫愭绾ч」锛坢_rungFP锛夛細璇ョ骇鏁存５瀛愭爲鐨?*杞借嵎**鈥斺€旈€掑綊鍒版瘡涓彾锛屽彾鎸夌被鍨嬬殑
//     鍚嶅瓧涓庢爣蹇楀叏杩涘搱甯屻€?
// 涓轰粈涔堜笉鑳芥祬锛?026-10-08 璁拌繃"娴呮寚绾瑰彧鍝堝笇 count/name/鏍囧織浣嶏紝閫笉浣?AddLeafWorker
// 鐨勫崰浣嶇鍘熷湴鏇挎崲锛堟寚閽堜笌 count 閮戒笉鍙橈級"锛岀紦瀛樺懡涓棫甯冨眬 鈫?妯″瀷宸插彉鐢婚潰涓嶅姩
// 锛坙d_operand_drop 瀹炴祴锛夈€傛墍浠ュ彾鐨勮浇鑽峰繀椤婚€愬瓧娈佃繘鍝堝笇锛屼笖**鏂板姞鐨勫彾瀛楁浼?
// 鑷姩杩涘搱甯?*锛堟寜绫诲瀷閫愬瓧娈靛啓姝荤殑閭ｄ唤锛夆€斺€旇繖涓€鐐瑰啓娴嬭瘯鏃跺埆缁曡繃銆?
// 鎸囩汗鍙湪"鍐呭鍙兘鍙樿繃"鏃堕噸绠楋紙MarkContentDirty 缃剰 + 姊骇鏁?鎸囬拡鍙樺寲锛夛紝
// 婊氬姩/鎮仠/瑕嗙洊灞傚埛鏂颁竴娆￠兘涓嶇畻锛氳繖姝ｆ槸澧為噺鏀剁泭鐨勬潵婧愩€?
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

// 鍙剁殑杞借嵎鎸囩汗锛氭寜绫诲瀷閫愬瓧娈点€傛柊澧炲彾瀛楁鏃跺湪杩欓噷琛ヤ竴椤?鈥斺€?婕忎簡灏辨槸"鏀逛簡涓嶉噸鎺?銆?
// 鍙鐩?*鐗堥潰鐩稿叧**鐨勫瓧娈碉細鍚嶅瓧/鐩爣/瀹炲弬/寮曡剼琛?鍚勭被鏍囧織浣嶃€傝鍥炬€?
// 锛坰electedState/poweredAfter锛変笉杩涙寚绾癸細瀹冧滑鐢辩粯鍒跺眰姣忓抚浠庢ā鍨嬭锛屼笉鏀瑰彉鍑犱綍锛?
// 涓旈€変腑鎬佹瘡甯ч兘鍙橈紝杩涗簡浼氳姣忔鐐归€夐兘瑙﹀彂鏁村箙閲嶆帓銆?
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
    case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV:
    case ELEM_SHL: case ELEM_SHR: case ELEM_ROL: case ELEM_ROR:
    case ELEM_AND: case ELEM_OR: case ELEM_XOR: case ELEM_NOT:
    case ELEM_NEG: case ELEM_MOD:
        h = MixHashStr(h, leaf->d.math.op1, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.math.op2, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.math.dest, MAX_NAME_LEN);
        h = MixHash(h, (unsigned)leaf->d.math.noEN);
        // F2/F3锛堝彲鎵╁睍杈撳叆锛歟xtraCount/extraFold/extraIn[][]锛変篃杩涙寚绾?鈥斺€?
        // 鍔犲噺涓€涓緭鍏ャ€佹姌鍙犲紑鍏抽兘瑕佹敼鍙樼増闈€?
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
        h = MixHashStr(h, leaf->d.servo.axis, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.abs, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.position, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.speed, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.acc, MAX_NAME_LEN);
        h = MixHashStr(h, leaf->d.servo.dec, MAX_NAME_LEN);
        break;
    case ELEM_JMP: case ELEM_LBL: case ELEM_RET:
        h = MixHashStr(h, leaf->d.jmp.name, MAX_NAME_LEN);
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
        // rungPowered 涓嶈繘鎸囩汗锛氬甫鐢电炕杞敱 Simulate 宸垎椹卞姩 MonitorRepaint
        // 锛堟寲缂撳啿鏈夋晥鍖猴級鎺ョ锛涙斁杩涙潵浼氳甯冨眬绾厓闅忓甫鐢电炕杞悈鍔?鈥斺€?甯冨眬
        // 锛堝嚑浣曪級涓嶄緷璧栧甫鐢垫€侊紝姣忔缈昏浆閲嶅缓鍏ㄩ儴姊骇甯冨眬鏄函娴垂銆?
        if(rg == nullptr) continue;
        h = MixHash(h, (quint64)(unsigned)rg->count);
        h = MixHash(h, rg->collapsed ? 0x22u : 0u);
        h = MixHash(h, rg->commentShown ? 0x44u : 0u);
        // 绂佺敤鏍囪涔熻杩涘搱甯岋細涓嶈繘鐨勮瘽锛屽彸閿垏寮€鍏冲悗鐢诲竷涓嶉噸缁橈紙琛ㄥご鍓嶇紑涓?
        // 鐏板寲閮戒笉浼氬彉锛夛紝鐪嬭捣鏉ュ儚"鐐逛簡娌″弽搴?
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

// 鍏冪礌鏍戦€掑綊鍝堝笇锛氫覆鑱?/ 骞惰仈 / 鍙朵笁绫汇€備笌 MixHashLeaf 鍚堣捣鏉ュ氨鏄?鍗曟绾х殑
// 鏁存５瀛愭爲杞借嵎"鈥斺€旂増闈㈢浉鍏崇殑浠讳綍涓€澶勬敼鍔ㄩ兘浼氭敼鍙樺畠銆?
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
        // P5b锛氬杺鍏昏吙鈫斿紩鑴氱殑鏄犲皠鍐冲畾鐗堥潰锛堟敮璺帴鍝竴琛岋級锛屽繀椤昏繘鎸囩汗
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

// 鍗曟绾х殑娣卞害鎸囩汗锛氭绾ф寚閽?+ 姊骇绾ф爣蹇楋紙鎶樺彔/娉ㄩ噴鏄鹃殣/绂佺敤/鏍囬/娉ㄩ噴锛?
// + 鏁存５瀛愭爲鐨勮浇鑽凤紙瑙?MixHashElem锛夈€?*涓嶅惈**瑙嗗浘鎬侊紙閫変腑/鑳介噺锛夈€?quint64 DrawWidget::RungFingerprint(const ElemSubcktSeries *rg) const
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
    // 涓夐噸瑙﹀彂锛氬唴瀹硅剰锛圡arkContentDirty锛? 姊骇鏁板彉 / **娴呮寚绾瑰彉杩?*銆?
    // 绗笁鏉℃槸淇濈暀 2026-10-08 閭ｆ潯鍏滃簳锛氬閮ㄥ叆鍙ｇ洿鏀规ā鍨嬶紙涓嶈蛋 update/repaint锛?
    // 鏃?m_contentVersion 涓嶅彉锛岄偅涓€杞氨鏄潬娴呮寚绾瑰彂鐜?鏈変笢瑗垮彉浜?銆傛祬鎸囩汗鍙湅寰?
    // 瑙佹绾х骇瀛楁锛岀湅涓嶈鍙跺唴鏀瑰姩锛涘彾鍐呮敼鍔ㄧ敱娣卞害鎸囩汗璐熻矗 鈥斺€?浣嗘繁搴︽寚绾瑰彧鍦?
    // 杩欓噷閲嶇畻锛屾墍浠ヤ袱鏉″繀椤诲悓鏃跺厹浣忥紝缂轰竴鏉″氨鏄?妯″瀷宸插彉銆佺敾闈笉鍔?銆?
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
// 鍚庡缂撳啿锛氬嚑浣曪紙灏哄/浣嶇疆/鍍忕礌姣旓級鎴栧唴瀹圭増鏈笉绗﹀氨閲嶅缓锛涜兘鎼殑鏃у唴瀹规寜
// 骞崇Щ鎷疯繃鍘伙紝鍙湁鐪熸娌＄敾杩囩殑鍍忕礌鎵嶉渶瑕侀噸缁樸€?
//-----------------------------------------------------------------------------
bool DrawWidget::EnsureBackBuffer(const QRect &want)
{
    if(want.isEmpty()) return false;
    // 缂撳啿鍍忕礌 = 鍐呭鍧愭爣 脳 缂╂斁 脳 灞忓箷鍍忕礌姣旓紙淇濊瘉浠讳綍缂╂斁涓嬮兘 1:1 娓呮櫚锛?
    const qreal k = m_zoom * devicePixelRatioF();
    if(!m_backBuf.isNull() && m_bufRect == want) return true;   // 鍑犱綍涓€鑷达細鐩存帴鐢?
    // 娉ㄦ剰锛氱紦鍐?
    // ge **涓嶈** devicePixelRatio锛屽儚绱犲昂瀵稿嵆璁惧灏哄锛?
    //   缁樺埗渚ф樉寮?scale(k) 鍚庡啀鎸夊唴瀹瑰潗鏍囪惤绗旓紱璐村浘渚ф妸婧愮煩褰㈡樉寮忎箻 k銆?
    //   鍘熷洜鏄甫 dpr 鐨?
    // ge 鍦?drawImage(鈥? sourceRect) 閲屾簮鐭╁舰鎸夊浘鍍?
    //   鍍忕礌(璁惧)瑙ｉ噴锛屼紶閫昏緫鍧愭爣浼氳璇婚敊琛?鈫?瑙嗗彛鍑虹幇绌虹櫧甯︺€?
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
        // 鏃у唴瀹规寜 widget 缁濆鍧愭爣骞崇Щ鎼繃鏉ワ細鏂扮紦鍐查噷鍚屼竴鐐逛粛鏄悓涓€鍍忕礌銆?
        // 鍙湪澶у箙璺宠浆锛堥噸鍙犲緢灏戯級鏃舵墠鍊煎緱鎼紝鍚﹀垯鐩存帴閾哄簳閲嶇敾鏇翠究瀹溿€?
        const QRect ov = m_bufRect.intersected(want);
        const bool worth = (qint64)ov.width() * ov.height()
                           > (qint64)want.width() * want.height() / 4;
        if(worth) {
            // 涓ゅ紶缂撳啿閮芥槸"鍍忕礌=璁惧鍍忕礌"鐨?1:1 浣嶅浘锛屽亸绉婚噺涔熶箻 k 鍗冲彲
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
// 涓€瓒熺粯鍒躲€俢ull锛濇湰娆″厑璁歌惤绗旂殑鍍忕礌鍖猴細鎵€鏈夌粯鍒跺師璇惤鍦ㄥ尯澶栫洿鎺ヨ繑鍥烇紝浣?
// 鏄剧ず鐭╅樀/璧扮嚎/琛ㄥご绛夌櫥璁拌〃浠嶆寜 fullWalk 缁存姢锛屼氦浜掕涔変笌鍘熷疄鐜颁竴鑷淬€?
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
        // 绫诲瀷鐧昏琛ㄤ笌鐭╅樀蹇呴』涓€璧锋竻锛氬彧娓呯煩闃典細鐣欎笅"which 鍦ㄣ€乴eaf 绌?鐨?
        // 娈嬫牸锛堝竷灞€鏀剁缉鍚庝笉鍐嶈鐧昏鐨勬棫鏍硷級锛岀偣鍑昏矾寰勬嬁瀹冨綋鐪熷厓浠堕€変腑灏辨槸
        // 绌烘寚閽堬紙鐢ㄦ埛瀹炴祴锛氬杺鍏绘敮璺敓鎴愬悗鐐圭嚎闂€€锛?
        auto& DisplayMatrixWhich =
            _control->GetCircuit()->GetDisplayMatrixWhich();
        memset(DisplayMatrixWhich, 0, sizeof(DisplayMatrixWhich));
        _control->GetCircuit()->ResetColPhys();   // 鍙彉鍒楀琛ㄩ殢鐭╅樀涓€璧烽噸寤?
        m_rungTooWideReported = false;   // 鏁村箙閲嶅缓 = 鏂颁竴杞偣鍚嶇獥鍙?
        SelectionActive = FALSEQ;
        SelectedPxRect = QRect();
        ClearRegistries(plc->numRungs);   // 9 寮犵櫥璁拌〃锛氬敮涓€娓呯┖鐐?
    }

    // P6c锛氬垎骞呴噸缁橈紙!walkAll锛変笉閲嶅缓鐧昏琛?鈥斺€?鏈稛鍙槸鎶婅鍓尯鍐呯殑姊骇閲嶇敾涓€閬嶏紝
    // 杩欎簺姊骇鐨勭櫥璁伴」鍦ㄤ笂涓€娆℃暣骞呴噸寤洪噷宸茬粡榻愪簡锛坵alkAll 閭ｈ稛寮哄埗鐢诲叏鎵€鏈夋绾э級锛?
    // 閲嶅 append 鍙細璁╄〃涓€杞疆鍙橀暱銆傜敾鍓嶈灏哄銆佺敾瀹屾埅鏂細鐧昏浜у嚭涓ユ牸璺熼殢鏁村箙
    // 閲嶅缓杩欎竴瓒?鈥斺€?涓庢樉绀虹煩闃点€佸竷灞€缂撳瓨鍚屼竴娆¤Е鍙戯紙鍐呭鐗堟湰鍙樹簡鎵嶆暣骞咃級銆?
    const LdRegSizes regSizes = SaveRegSizes();

    // 鑳屾櫙鍙摵鏈钀界瑪鑼冨洿锛氳寖鍥翠箣澶栫殑鍍忕礌瑕佷箞宸茬粡鍦ㄧ紦鍐查噷锛岃涔堜笉鍙
    Hcr->fillRect(cull, _control->IsSimulate() ? HighlightColours.simBg
                                               : HighlightColours.bg);

    int cy = 0;
    int cx = 0;
    // 琛ㄥご/姊骇妯悜鑼冨洿閮界敤"鍐呭鍍忕礌"锛歸idget 瀹藉害鏄唴瀹姑楃缉鏀?
    const int contentWidthPx = qRound(width() / m_zoom);
    for(int i = 0; i < plc->numRungs; i++) {
        ElemSubcktSeries *rg = plc->rungs[i];
        const BOOL collapsed = rg->collapsed ? TRUEQ : FALSEQ;
        // 娉ㄩ噴琛岋細鏈夊唴瀹逛笖娌¤闅愯棌灏卞崰涓€鏍硷紱姝ｅ湪杈撳叆娉ㄩ噴鏃跺厛鍗犱綅锛屽ソ璁?
        // 缂栬緫妗嗘湁涓惤鑴氱殑鍦版柟
        const BOOL showComment = !collapsed && (rg->commentShown ||
            (m_rungEditIdx == i && m_rungEditIsComment));
        const int hdrCells = showComment ? 2 : 1;
        const int hdrTop = cy;   // 琛ㄥご鏍煎悓鏃跺厖褰撲笌涓婁竴姊骇涔嬮棿鐨勮璺濓紝鏁存牸
                                 // 瀵归綈鎵嶄笉鐮村潖 DisplayMatrix 鐨?gy=cy/LdmPosHeight()

        RungHeader &rh = m_rungHeaders[i];
        rh.rung = i;
        rh.bodyTopRow = -1;
        rh.nameRect = QRect(0, LdmYPadding() + (hdrTop + 1)*LdmFontHeight() - 2,
                            contentWidthPx, LdmFontHeight() + 3);
        rh.commentRect = showComment
            ? QRect(0, LdmYPadding() + (hdrTop + 1 + LdmPosHeight())*LdmFontHeight() - 2,
                    contentWidthPx, LdmFontHeight() + 3)
            : QRect();

        cy += hdrCells*LdmPosHeight();
        if(collapsed) {
            // 鎶樺彔锛氬彧鐣欒〃澶达紝缃戠粶浣撲笉鐢伙紝楂樺害濉屾垚涓€琛?
            rh.endY = LdmYPadding() + (cy + 1)*LdmFontHeight();
            continue;
        }

        int thisHeight = LdmPosHeight()*CountHeightOfElement(ELEM_SERIES_SUBCKT, rg);
        m_lastInsnBoxRight = -1.0;  // 姣忎釜姊骇閲嶆柊璧峰閬胯鍩哄噯

        rh.bodyTopRow = cy;
        cx = 0;

        // 瑙嗗彛瑁佸壀锛氭暣姊骇锛堣〃澶?+ 缃戠粶浣擄級閮藉湪钀界瑪鑼冨洿澶栧氨璺宠繃缁樺埗銆傛樉绀虹煩闃?
        // 鍙湪鏁村箙閲嶅缓閭ｄ竴瓒燂紙walkAll锛夎姹傚畬鏁达紝姝ゆ椂涓€寰嬭蛋缁樺埗娴佺▼锛岀敱鍚勭粯鍒?
        // 鍘熻鑷璺宠繃钀界瑪锛涘垎骞呴噸缁樻椂鐭╅樀鏈潵灏辨槸瀹屾暣鐨勶紝璺宠繃鍗冲彲銆?
        const int rungTopPx = LdmYPadding() + (hdrTop - 1)*LdmFontHeight();
        const int rungBotPx = LdmYPadding() + (cy + thisHeight + 1)*LdmFontHeight();
        bool drawRung = walkAll || !m_cullEnabled
            || cull.intersects(QRect(0, rungTopPx, contentWidthPx, rungBotPx - rungTopPx));
        if(drawRung) {
            // 鍙彉鍒楀锛氭瘡涓绾у厛閲忓锛堣鏂瑰潡瑕嗙洊涓旀病鏈夐潪鏂瑰潡鍏冪礌鍗犵潃鐨勫垪鎸夊唴瀹规敹绐勶級锛?
            // 鐢诲畬鎶婂垪琛ㄦ彁浜ゆ垚璇ユ绾у悇琛屽叡鐢ㄧ殑"閫昏緫鍒?鈫?鐗╃悊瀛楃璧风偣"琛ㄣ€?
            // P2 璧锋湁涓よ矾锛堟暣绾у垽瀹氥€佺骇鍐呬笉娣风敤锛夛細
            //   鏂拌矾寰勶細甯冨眬浜х墿锛堟寜绾х紦瀛橈級鈫?鍒嗗眰钀界瑪锛圥aintRungLayout锛夛紱
            //   鏃ц矾寰勶細鍘熸祦绋嬩笉鍔紱LD_LAYOUT=0 鍙己鍒跺叏鏃э紙鏂版棫瀵规媿鐢級銆?
            // 涓よ矾鍍忕礌鍙ｅ緞涓€鑷?鈥斺€?钀界瑪濮旀墭鍚屼竴鎵圭粯鍒跺嚱鏁般€佸悓涓€缁勫叆鍙傘€?
            bool laidOut = false;
            if(LdLayoutLevel() > 0 && RungFullyMigrated(rg)) {
                if((int)m_rungLayouts.size() != plc->numRungs)
                    m_rungLayouts.assign((size_t)plc->numRungs, LdRungLayout());
                if(!RungLayoutUsable(m_rungLayouts[i], rg, i))
                    BuildRungLayout(Hcr, i, rg, rh.bodyTopRow);
                // P6a锛氱櫥璁颁笌鍒楀琛ㄩ兘鐢卞竷灞€浜х墿鎻愪氦锛岃惤绗旇稛鍙嚭鍍忕礌锛圥aintRungLayout
                // 閲?m_paintingFromLayout 涓€绔嬶紝DrawLeafBody 灏变笉鍐嶅啓鐭╅樀锛夈€?                // 鎻愪氦鏈熻秺鐣屼細鎶婅绾ф爣 bailed锛岃繖涓€甯ф暣绾ц缁欐棫璺緞銆?
                if(!m_rungLayouts[i].bailed && CommitRungMatrix(i)) {
                    // 鍒楀琛ㄥ彇甯冨眬鏈熷揩鐓х殑 L.curCols锛氭柊璺緞璧颁笉鍒?DrawEndOfLine 鐨?                    // "琛屽熬鍚告敹绾?淇锛屼笌鏃у彛寰勶紙CommitRungColMap锛夐€愰」绛変环銆?
                    _control->GetCircuit()->SetColPhysRows(
                        rh.bodyTopRow/LdmPosHeight(),
                        (cy + thisHeight + LdmPosHeight() - 1)/LdmPosHeight(),
                        m_rungLayouts[i].curCols);
                    PaintRungLayout(Hcr, i);
                    cx = m_rungLayouts[i].endCx;
                    laidOut = true;
                }
            }
            if(!laidOut) {
                MeasureRungCols(Hcr, plc->rungs[i]);
                m_useColTable = true;
                DrawElement(Hcr, ELEM_SERIES_SUBCKT, plc->rungs[i], &cx, &cy,
                            plc->rungPowered[i]);
                CommitRungColMap(rh.bodyTopRow/LdmPosHeight(),
                                 (cy + thisHeight + LdmPosHeight() - 1)/LdmPosHeight());
                m_useColTable = false;
            }
        } else {
            // 娌＄粯鍒朵篃瑕佺畻鍑哄悓涓€瀹藉害锛氭湯灏剧殑 resize() 渚濊禆瀹冨喅瀹氭í鍚戞粴鍔ㄨ寖鍥?
            cx = CountWidthOfElement(ELEM_SERIES_SUBCKT, rg, 0);
        }
        cy += thisHeight;
        rh.endY = LdmYPadding() + (cy + 1)*LdmFontHeight();   // 缃戠粶浣撳簳杈癸紙鍒嗙晫瀹氫綅鐢級
    }
    if(!walkAll) RestoreRegSizes(regSizes);
    cy += LdmPosHeight();   // 鏈熬鍐嶇暀涓€鏍硷紝[END] 鏍囪鐢诲湪杩欓噷
    // 灏哄涓€寰嬪湪"鍐呭鍍忕礌"閲岀畻锛堢缉鏀惧彧褰卞搷鏈€缁?resize 鐨勬崲绠楋級銆傜獥鍙ｅ昂瀵?
    // 娌跨敤鏃ц涓虹殑鍙涓嶅噺锛涚缉鏀惧垰鍙樿繃鏃跺己鍒舵敼鎴愬唴瀹瑰昂瀵革紝鍚﹀垯缂╁皬鍚庢敹涓嶅洖鏉ャ€?
    QSize DWSize = (qFuzzyCompare(m_zoom, 1.0))
                       ? this->size()
                       : QSize(qRound(width() / m_zoom), qRound(height() / m_zoom));
    int newHeight = ((cy + (LdmPosHeight()/2)) * LdmFontHeight() + LdmYPadding() + 50);
    int newWidth = ((cx + (LdmPosWidth()/2)) * LdmFontWidth() + LdmXPadding());
    if(m_forceResize) {
        DWSize = QSize(newWidth, newHeight);
        m_forceResize = false;
    } else {
        if(DWSize.height() + LdmPosHeight() < newHeight)
        {
            DWSize.setHeight(newHeight);
        }
        if(DWSize.width() + LdmPosWidth() < newWidth)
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
    r.setLeft(LdmXPadding() - LdmFontWidth());
    r.setTop(0);
    r.setRight(r.left() + 4);
    r.setBottom(this->height());
    UiPort::FillRectQ(Hcr, &r, _control->IsSimulate() ? BusLeftBrush : BusBrush);
    r.setLeft(LdmPosWidth()*LdmFontWidth()*ColsAvailable + 32);
    r.setRight(LdmPosWidth()*LdmFontWidth()*ColsAvailable + 32);
    UiPort::FillRectQ(Hcr, &r, _control->IsSimulate() ? BusRightBus : BusBrush);
    // 缃戠粶琛ㄥご锛堢▼搴忔鍚嶇О + 缃戠粶娉ㄩ噴锛夌敾鍦ㄦ瘝绾夸箣涓婏細姣嶇嚎鏄€氶珮瀹炲績鏉★紝
    // 琛ㄥご鏂囧瓧浠庡乏渚фЫ鍙ｄ竴璺欢浼歌繃鏉ワ紝鍏堢敾灏变細琚瘝绾跨洊鎺変竴鎴?
    DrawRungHeaders(Hcr);

    m_cullActive = false;
}

//-----------------------------------------------------------------------------
// 鏄撳彉瑕嗙洊灞傦細璧扮嚎閫変腑楂樹寒 + 鎷夌嚎姗＄毊绛嬮瑙堛€備笉鍐欒繘绂诲睆缂撳啿锛岄€愬抚鐢诲湪鍐呭
// 涔嬩笂鈥斺€旈紶鏍囦竴鍔ㄥ氨閲嶇敾杩欎袱绗旓紝浠ｄ环涓庣▼搴忚妯℃棤鍏炽€?
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// F7: 鍦ㄧ嚎鏇存敼澶栧湀锛圕ODESYS NWLBoxCell.cs:176-199 鐨?Added/Deleted/Changed/
// Accepted 閰嶈壊锛夈€傚熀绾?= 杩涘叆鐩戣鎬佺涓€甯х殑 SaveJson锛涚▼搴忎竴鍙樺氨鎸?
// Program[i].Leafs[j] 鐨?DFS 搴忛厤瀵归噸绠?diff锛涚粯鍒跺眰鎸夐」鐢?2px 澶栧湀銆?
//-----------------------------------------------------------------------------
void DrawWidget::RefreshOnlineDiff()
{
    const unsigned long long ep = LayoutEpoch();
    if(m_onlineDiffEpoch == ep && m_onlineBaseValid) return;
    m_onlineDiffEpoch = ep;
    if(!_control->IsMonitor()) {
        m_onlineBaseValid = false;
        m_onlineDiff.clear();
        return;
    }
    if(!m_onlineBaseValid) {
        m_onlineBase = _control->SaveJson();   // 杩涘叆鍦ㄧ嚎锛氭媿鍩虹嚎
        m_onlineBaseValid = true;
        m_onlineDiff.clear();
        return;
    }
    m_onlineDiff.clear();
    const QJsonArray baseProg = m_onlineBase["Program"].toArray();
    const QJsonArray nowProg =
        _control->SaveJson()["Program"].toArray();
    const int nR = qMax(baseProg.size(), nowProg.size());
    Circuit *cir = _control->GetCircuit();
    for(int i = 0; i < nR && i < MAX_RUNGS; i++) {
        const QJsonArray baseL = (i < baseProg.size())
            ? baseProg.at(i).toObject()["Leafs"].toArray() : QJsonArray();
        const QJsonArray nowL = (i < nowProg.size())
            ? nowProg.at(i).toObject()["Leafs"].toArray() : QJsonArray();
        // 褰撳墠鏍戠殑鍚屽簭 DFS 璧版煡锛氭妸 Leafs[j] 鐨?j 鏄犲皠鍥炴椿鍙舵寚閽?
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

void DrawWidget::DrawOnlineDiffRings(PainterPtr Hcr)
{
    if(!_control->IsMonitor() || m_onlineDiff.empty()) return;
    for(const OnlineDiffItem &it : m_onlineDiff) {
        QColor col;
        if(it.state == 1) col = QColor(80, 200, 90);        // Added: green
        else if(it.state == 2) col = QColor(230, 80, 80);   // Deleted: red
        else col = QColor(240, 170, 40);                    // Changed: orange
        QRectF r;
        if(it.leaf != nullptr)
            r = LeafPixelRect(it.leaf);
        else if(it.rung >= 0 && it.rung < (int)m_rungHeaders.size())
            r = QRectF(m_rungHeaders[it.rung].nameRect);   // deleted: header
        if(!r.isNull()) {
            r.adjust(-1.5, -1.5, 1.5, 1.5);
            Hcr->setPen(QPen(col, 2.0));
            Hcr->setBrush(Qt::NoBrush);
            Hcr->drawRect(r);
        }
    }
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
// 涔︾/鏂偣鐨勮〃澶翠晶鏍忔爣璁帮紙CODESYS锛氱紪鍙蜂功绛剧墝 / 鏂偣鍦嗙偣锛夈€傛柇鐐规殏鍋滄椂鍛戒腑
// 姊骇鐨勮〃澶村姞涓€鍦堥珮浜€?
//-----------------------------------------------------------------------------
void DrawWidget::DrawRungMarks(PainterPtr Hcr, int rung, const QRectF &headerRect)
{
    if(rung < 0 || rung >= (int)m_rungHeaders.size()) return;
    Circuit *cir = _control->GetCircuit();
    if(cir == nullptr || cir->Plc() == nullptr) return;
    if(rung >= cir->Plc()->numRungs || cir->Plc()->rungs[rung] == nullptr)
        return;
    ElemSubcktSeries *s = cir->Plc()->rungs[rung];
    const bool bpPaused = (_control->GetSimulate() != nullptr &&
                           _control->GetSimulate()->BreakpointPaused() &&
                           _control->GetSimulate()->BreakpointHitRung() == rung);
    if(!s->breakpoint && !bpPaused && s->bookmark <= 0 && !bpPaused) return;
    // 鏍囪浠庤〃澶村彸缂樺線宸︽帓锛堝乏渚ц "绋嬪簭娈?N :" 鍗犵敤锛?
    qreal xr = headerRect.right() - 6.0;
    const qreal cyM = headerRect.center().y();
    // 鏂偣锛氱孩妫曞疄蹇冨渾锛圕ODESYS 鏂偣绗﹀彿锛夛紱鏆傚仠涓姞杩愯姗欐弿杈?
    if(s->breakpoint || bpPaused) {
        xr -= 12.0;
        Hcr->setPen(QPen(bpPaused ? QColor(255, 120, 60) : QColor(190, 40, 40),
                         bpPaused ? 2.2 : 1.2));
        Hcr->setBrush(QBrush(QColor(190, 40, 40)));
        Hcr->drawEllipse(QPointF(xr + 6.0, cyM), 6.0, 6.0);
        Hcr->setBrush(Qt::NoBrush);
    }
    // 涔︾锛氳摑鑹茬紪鍙风墝锛圕ODESYS BookmarkMgr 鐨勭紪鍙蜂功绛撅級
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
    // 鏂偣鏆傚仠锛氭暣鏉¤〃澶存弿涓€鍦堣繍琛屾锛屾彁绀?绋嬪簭鍋滃湪杩欓噷"
    if(bpPaused) {
        Hcr->setPen(QPen(QColor(255, 120, 60), 2.0));
        Hcr->setBrush(Qt::NoBrush);
        Hcr->drawRect(headerRect.adjusted(0, 0, -1, -1));
    }
}

//-----------------------------------------------------------------------------
// 鏀惧ぇ闀滐紙CODESYS loupe锛夛細鍏夋爣鏃佺殑娴眰鏀惧ぇ闀滐紝鍐呭鍙栬嚜绂诲睆鍚庡缂撳啿銆?
// 绾鐩栧眰 鈥斺€?涓嶅姩妯″瀷銆佷笉浣滃簾鍐呭锛圖rawMagnifier 鍙 m_backBuf锛夈€?
//-----------------------------------------------------------------------------
void DrawWidget::DrawMagnifier(PainterPtr Hcr)
{
    if(!m_magnifier || m_backBuf.isNull()) return;
    const QPointF cur(m_hoverPx);
    if(cur.x() < 0) return;
    constexpr qreal kLensW = 220.0, kLensH = 150.0, kZoom = 2.5;
    qreal lx = cur.x() + 24.0, ly = cur.y() + 24.0;
    QScrollArea* sa = _control->GetScrollArea();
    const qreal viewW = sa ? sa->viewport()->width() : width();
    const qreal viewH = sa ? sa->viewport()->height() : height();
    if(lx + kLensW > viewW - 4) lx = cur.x() - 24.0 - kLensW;
    if(ly + kLensH > viewH - 4) ly = cur.y() - 24.0 - kLensH;
    // 婧愬尯鍩燂紙鍐呭鍍忕礌锛夛細闀滃ご涓績瀵瑰噯鍏夋爣
    const QRectF src(cur.x() - kLensW/(2.0*kZoom),
                     cur.y() - kLensH/(2.0*kZoom), kLensW/kZoom, kLensH/kZoom);
    const QRectF dst(lx, ly, kLensW, kLensH);
    Hcr->save();
    Hcr->setPen(QPen(HighlightColours.rungNum, 2.0));
    Hcr->setBrush(QBrush(Qt::black));
    Hcr->drawRect(dst.adjusted(-2, -2, 2, 2));
    Hcr->drawImage(dst, m_backBuf, src);
    Hcr->setPen(QPen(QColor(255, 255, 255, 120), 1.0));
    Hcr->drawRect(dst);
    Hcr->restore();
}

void DrawWidget::PresentOverlays(PainterPtr Hcr, const QRect &clip)
{
    if(clip.isEmpty()) return;
    Hcr->save();
    Hcr->setClipRect(clip);
    // 璧扮嚎閫変腑娈甸珮浜紙鐢诲湪姣嶇嚎涔嬩笂銆佹鐨瓔棰勮涔嬩笅锛?
    DrawSelectedWire(Hcr);
    // 鎻掑叆鐐瑰埢绾匡紙CODESYS 椋庢牸锛涢殢閫変腑鍏冧欢鐨勬彃鍏ユ柟浣嶈蛋锛?
    DrawInsertCursor(Hcr);
    // 鍏冧欢鎷栧姩涓殑婧愬厓浠剁矇搴?+ 鐏拌壊寮曞绾匡紙鍦ㄦ彃鍏ョ偣鏍囪涔嬩笅锛?
    DrawDragLeader(Hcr);
    // 鎷夌嚎杩炴帴姗＄毊绛嬮瑙堬紙鐢诲湪姣嶇嚎涔嬩笂锛?
    DrawWirePreview(Hcr);
    // 妗嗛€夋鐨瓔棰勮锛堜笌鎷夌嚎棰勮鍚屽眰锛岃姱鐗囦箣涓嬶級
    DrawRubberBand(Hcr);
    // 杩炴帴鐐硅彵褰紙鎮仠姊骇閲岀殑璧扮嚎绔偣锛涙渶杩戜竴鏋氬疄蹇冪豢锛?
    DrawConnectionPoints(Hcr);
    // 鎷栨斁钀界偣棰勮锛堝悓灞傦紱鍙湁鎷栧姩杩涜涓墠鏈夊唴瀹癸級
    DrawDropHighlight(Hcr);
    // G8锛氭嫋鍔ㄤ腑鐨勫綋鍓嶆绾э紝姣忎釜鍙惤鍏冧欢鐢讳竴鏋氬皬鍙风伆 鈼団枹鈻斥柦锛堟彁绀哄眰锛?
    // 鍘嬪湪涓嬮潰鐨勫叏灏哄鏍囪涔嬩笅锛?
    DrawRungSpotHints(Hcr);
    // G6锛氬紩鑴氶噸鎺ユ嫋鍔ㄧ殑鍊欓€夊紩鑴氳彵褰?鎷栧奖锛堝悓灞傦級
    DrawFeedPinDrag(Hcr);
    // 鎻掑叆鐐规爣璁帮紙鈼団枹鈻斥柦 涓庢棤鏁堣惤鐐圭殑 鉀旓紱鍏冧欢鎷栧姩/宸ュ叿绠辨嫋鏀惧叡鐢級
    DrawInsertMarkers(Hcr);
    // 宸︿晶鏍?鏂扮綉缁?钀界偣鎻愮ず锛堚嚛鈬э紱鍏冧欢鎷栬繘宸︿晶鏍忔椂鍑虹幇锛?
    DrawNetDropArrows(Hcr);
    // G7锛氫袱娈靛紡鍒嗘敮姝﹁楂樹寒锛堣捣鐐?Salmon + 鍏ㄨ鍊欓€夋祬钃濓級
    DrawBranchArm(Hcr);
    // F7锛氬湪绾挎洿鏀瑰鍦堬紙Added/Deleted/Changed锛涜繘鍏ュ湪绾挎媿鍩虹嚎锛岄殢鍐呭浠ｉ檯閲嶇畻锛?
    RefreshOnlineDiff();
    DrawOnlineDiffRings(Hcr);
    // 杩愯鍊艰姱鐗囷細鐢诲湪涓€鍒囧绾?姣嶇嚎涔嬩笂锛堜笌鏀瑰姩鍓嶇殑灞傚簭涓€鑷达級锛屼笖鍥犱负鏄€愬抚
    // 瑕嗙洊灞傦紝涓嶈繘缂撳啿銆佷笉浼氬拰鍐呭閲嶅缁樺埗
    DrawValueChips(Hcr);
    // 鏀惧ぇ闀滈暅澶达細姘歌繙鏈€涓婂眰
    DrawMagnifier(Hcr);
    Hcr->restore();
}

void DrawWidget::paintEvent(QPaintEvent *event)
{
    const QRect exposedW = event->rect().intersected(rect());
    if(exposedW.isEmpty()) return;
    // 缂╂斁涓嬶細瑙嗗彛鍍忕礌 鈫?鍐呭鍧愭爣銆傜紦鍐插尯銆佽鍓€佽鐩栧眰涓€寰嬬敤鍐呭鍧愭爣锛?
    // 鍙湁鏈€鍚庤创鍒扮獥鍙ｉ偅涓€姝ユ崲绠楀洖瑙嗗彛鍍忕礌銆?
    const QRect exposed = ToContent(exposedW);

    // ---- 鍐呭鐗堟湰 / 鎸囩汗锛氫换涓€鍙樺寲閮借绂诲睆缂撳啿涓庢暣骞呯煩闃典綔搴?----
    // 鎸囩汗姣忓抚绠椾竴娆″苟璁拌繘鎴愬憳锛氬竷灞€缂撳瓨绾厓锛圠ayoutEpoch锛変篃瑕佽瀹?鈥斺€?妯″瀷琚?
    // "娌¤蛋 update()/repaint() 鐨勮矾寰?鏀瑰姩鏃讹紙鎷栨斁钀界偣 DropElementAtSpot 杩欑被
    // 鐩存敼妯″瀷鐨勫閮ㄥ叆鍙ｏ級锛宮_contentVersion 涓嶅彉浣嗘寚绾逛細鍙橈紱绾厓涓嶅惈鎸囩汗灏变細
    // 鍛戒腑鏃у竷灞€缂撳瓨锛岀敾闈笂"妯″瀷宸插彉銆佺敾闈笉鍔?锛?-shot 鐨?ld_operand_drop
    // 鍦烘櫙瀹炴祴锛氭帰閽?PASS銆佸浘鍋滃湪琚€変腑绌烘涓婏級銆?
    const quint64 verAtStart = m_contentVersion;
    m_frameFingerprint = ContentFingerprint();
    const quint64 ver = verAtStart ^ m_frameFingerprint;
    if(ver != m_bufVersion) {
        m_bufValid = QRegion();
        m_bufVersion = ver;
    }
    // P3锛氬唴瀹瑰彲鑳藉彉杩囷紙MarkContentDirty 缃殑鑴忥級灏遍噸绠楅€愭绾ф繁搴︽寚绾广€傛斁鍦?
    // RenderLadder 涔嬪墠 鈥斺€?甯冨眬鍒ゅ畾锛圧ungLayoutUsable锛夎璇诲畠銆?
    EnsureRungFingerprints();
    const bool fullWalk = !m_matrixValid;

    QPainter painter(this);
    painter.setClipping(true);
    painter.setRenderHint(QPainter::TextAntialiasing);

    // ---- 缂撳啿瑕嗙洊鍖猴紳鍙瑙嗗彛 + 浣欓噺銆傚嚑浣曟寜鍥哄畾缃戞牸鍚戝鍚搁檮锛氬皬骞呮粴鍔ㄦ椂
    //      鍑犱綍涓嶅彉锛岀紦鍐插唴瀹瑰彲浠ョ洿鎺ュ鐢紙涓嶅繀姣忓抚閲嶅缓/鎼Щ浣嶅浘锛夈€傛湰娆￠噸缁?
    //      鍖哄煙瓒婂嚭璇ヨ寖鍥达紙绂诲睆鏁村箙鎶撳浘銆佹暣骞呮毚闇诧級灏遍€€鍥炵洿鐢汇€?----
    const QRect vis = ToContent(VisibleViewportRect());
    constexpr int kBufGrid = 256;   // 鍚搁檮缃戞牸锛堝儚绱狅級
    auto snapDown = [](int v) {
        return (v >= 0) ? (v / kBufGrid) * kBufGrid
                        : -(((-v) + kBufGrid - 1) / kBufGrid) * kBufGrid;
    };
    auto snapUp = [](int v) {   // 杈圭晫鐨?澶栨墿"渚э細闂尯闂寸鐐?鈫?缃戞牸涓婂彇澶?
        return (v >= 0) ? ((v + kBufGrid - 1) / kBufGrid) * kBufGrid
                        : -(((-v)) / kBufGrid) * kBufGrid;
    };
    auto snapRect = [&](const QRect &r) {
        const int x0 = snapDown(r.left()), y0 = snapDown(r.top());
        return QRect(x0, y0, snapUp(r.right() + 1) - x0, snapUp(r.bottom() + 1) - y0);
    };
    // 閿氱偣灏介噺绮樹綇锛氳鍙ｈ繕鐣欏湪缂撳啿閲屻€佷笖鍥涘懆浠嶆湁浣欓噺锛堝崐浣欓噺锛夊氨娌跨敤鏃у嚑浣曪紝
    // 涓€娆′綅鍧楁惉绉婚兘涓嶅仛锛涘彧鏈夊揩璐磋竟鏃舵墠鎸夌綉鏍奸噸瀹氫綅
    QRect want = m_bufRect;
    const bool sticky = !m_backBuf.isNull() && !m_bufRect.isEmpty()
        && m_bufRect.contains(vis.adjusted(-kBufMarginX/2, -kBufMarginY/2,
                                           kBufMarginX/2, kBufMarginY/2))
        && BufFits(m_bufRect)
        // 缂╂斁/鍍忕礌姣斿彉浜嗕篃寰楅噸寤猴細缂撳啿鍍忕礌灏哄蹇呴』涓庡綋鍓?k 涓€鑷?        && QSizeF(m_bufRect.size()) * (m_zoom * devicePixelRatioF())
               == QSizeF(m_backBuf.size());
    if(!sticky) {
        for(int mx = kBufMarginX, my = kBufMarginY;; mx /= 2, my /= 2) {
            want = snapRect(vis.adjusted(-mx, -my, mx, my));
            if(BufFits(want)) break;
            if(mx == 0 && my == 0) break;   // 浣欓噺閫€鍏夎繕鏄笉鍒掔畻锛氫氦缁欑洿鐢?
        }
    }
    bool buffered = m_bufEnabled && m_cullEnabled
        && want.contains(exposed) && BufFits(want);
    if(buffered && !sticky)
        buffered = EnsureBackBuffer(want);

    if(buffered) {
        QRegion need = (QRegion(exposed) & QRegion(m_bufRect)) - m_bufValid;
        // 鏈夊緟澶勭悊鐨勫厜鏍囧姩浣滄椂涓嶈兘鍙创鏃у浘锛氬繀椤昏蛋瀹屾暣缁樺埗娴佺▼
        if(SelectedGxAfterNextPaint >= 0 || ScrollSelectedIntoViewAfterNextPaint)
            need |= QRegion(m_bufRect);
        if(!need.isEmpty()) {
            // 鍙鐢讳竴灏忓湀锛氫箣鍚庣殑婊氬姩/鎮仠钀藉湪杩欎竴鍦堥噷灏辫兘鐩存帴鍛戒腑缂撳啿銆備綑閲忓彇
            // 灏忓€煎緢鍏抽敭鈥斺€旀寜鏁翠釜缂撳啿浣欓噺棰勬覆鏌撶瓑浜庢瘡娆″唴瀹瑰彉鍖栭兘鏁村箙閲嶇敾銆?
            constexpr int kAheadX = 128, kAheadY = 160;
            const QRect rr = need.boundingRect()
                .adjusted(-kAheadX, -kAheadY, kAheadX, kAheadY)
                .intersected(m_bufRect);
            QPainter bufPainter(&m_backBuf);
            bufPainter.setClipping(true);
            bufPainter.setRenderHint(QPainter::TextAntialiasing);
            // 缂撳啿鏄?鍐呭鍧愭爣 脳 缂╂斁 脳 鍍忕礌姣?鐨勮澶囧儚绱犱綅鍥撅細鍏堟妸鍧愭爣绯荤粺
            // 鎷夊埌鍐呭鍧愭爣锛屼箣鍚庢墍鏈夎惤绗斾笌鐩寸敾璺緞瀹屽叏涓€鑷?
            const qreal k = m_zoom * devicePixelRatioF();
            bufPainter.scale(k, k);
            bufPainter.translate(-m_bufRect.topLeft());
            bufPainter.setClipRect(rr);
            RenderLadder(&bufPainter, rr, fullWalk);
            bufPainter.end();
            m_bufValid |= QRegion(rr);
            if(fullWalk) m_matrixValid = true;
        }
        // 鍛堢幇锛氬彧璐?宸茬粡鐢昏繃"鐨勯儴鍒嗭紝鐒跺悗鍙犳槗鍙樿鐩栧眰銆?
        // 婧愮煩褰㈠繀椤绘寜缂撳啿鐨?*璁惧鍍忕礌**缁欏嚭锛堢紦鍐叉湭璁?dpr锛宒rawImage 鐨勬簮
        // 鐭╁舰灏辨槸瀹冪殑鍍忕礌鍧愭爣锛夛紝鐩爣鐭╁舰鐢ㄨ鍙ｅ儚绱犮€?
        const QRect blit = exposed.intersected(m_bufRect);
        if(!blit.isEmpty()) {
            const qreal k = m_zoom * devicePixelRatioF();
            const QRectF srcF(QPointF(blit.topLeft() - m_bufRect.topLeft()) * k,
                              QSizeF(blit.size()) * k);
            const QRect src(srcF.x(), srcF.y(), srcF.width(), srcF.height());
            painter.setClipRegion(QRegion(exposedW) & ToWidgetRegion(m_bufValid));
            painter.drawImage(ToWidget(blit), m_backBuf, src);
        }
        painter.scale(m_zoom, m_zoom);       // 涔嬪悗鎸夊唴瀹瑰潗鏍囪惤绗?
        painter.setClipRect(exposed);
        PresentOverlays(&painter, exposed);
    } else {
        // 鐩寸敾锛氳惤绗旇寖鍥村氨鏄湰娆￠噸缁樺尯鍩燂紙绂诲睆鎶撳浘鏃舵=鏁村箙锛?
        painter.scale(m_zoom, m_zoom);       // 涔嬪悗鎸夊唴瀹瑰潗鏍囪惤绗?
        RenderLadder(&painter, exposed, fullWalk);
        if(fullWalk) m_matrixValid = true;
        PresentOverlays(&painter, exposed);
    }

    ScrollSelectedIntoView();

    // 鎸傝捣鐨勫畾浣嶈姹傦紙浜ゅ弶寮曠敤/璇婃柇鍙屽嚮璺宠繃鏉ョ殑锛夊湪杩欓噷钀藉湴锛氬竷灞€宸茬粡绠楀畬锛?
    // 鏄剧ず鐭╅樀涓嶅啀鏄┖鐨勶紝鎸?(姊骇, 瀹瑰櫒涓嬫爣閾? 灏辫兘閫変腑/婊氬埌閭ｄ釜鍏冧欢銆?
    // 鏀惧湪缁樺埗鏈熬鑰屼笉鏄叆鍙ｏ紝鏄洜涓哄叆鍙ｉ偅浼氬効鐭╅樀杩樻槸涓婁竴甯х殑锛涢€変腑浼氬彂
    // "涓嬩竴甯ф粴鍒板彲瑙?锛屾墍浠ョ揣鎺ョ潃杩樹細鍐嶇粯涓€甯ф妸瀹冨甫杩涜鍙ｃ€?
    _control->GetCircuit()->ApplyPendingSelection();

    // 缁樺埗鏈熼棿鍐呭鍙堝彉浜嗭紙渚嬪 CheckBoundsUndoIfFails 瑙﹀彂鎾ら攢锛夛細鏁村箙浣滃簾锛?
    // 涓嬩竴甯ф寜鏂板唴瀹归噸鏉?
    if(m_contentVersion != verAtStart) {
        m_bufValid = QRegion();
        m_bufVersion = 0;
        m_matrixValid = false;
    }
}

//-----------------------------------------------------------------------------
// 缃戠粶琛ㄥご锛欳ODESYS 寮忕殑 "绋嬪簭娈?N : 鍚嶇О" 涓€琛岋紝涓嬮潰鍙啀璺熶竴琛岀綉缁滄敞閲娿€?
// 鍗曠嫭涓€瓒熺粯鍒惰€屼笉鏄湪姊骇寰幆閲岀敾锛屾槸鍥犱负宸﹀彸姣嶇嚎鏄€氶珮鐨勫疄蹇冩潯銆佺敾鍦ㄦ绾?
// 涔嬪悗鈥斺€旇〃澶存帓鍦ㄦ瘝绾夸箣涓婃墠涓嶄細琚偅鏉＄伆绔栨潯鍘嬫帀鍗婁釜瀛椼€?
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
        // 瑙嗗彛瑁佸壀锛氭暣鏉¤〃澶撮兘鍦ㄨ惤绗旇寖鍥村灏辫烦杩囷紙鍛戒腑鐧昏宸插湪缁樺埗閭ｄ竴瓒熷仛杩囷級
        if(m_cullActive && !m_cullRect.intersects(rh.nameRect)
           && (rh.commentRect.isNull() || !m_cullRect.intersects(rh.commentRect)))
            continue;
        ElemSubcktSeries *rg = plc->rungs[rh.rung];

        // ---- 鏍囬琛?----
        if(!rh.nameRect.isEmpty()) {
            QString title = QString::fromLatin1("%1 %2 :")
                .arg(QObject::tr("Program section")).arg(rh.rung + 1);
            if(rg->collapsed) title.prepend(QStringLiteral("[+] "));
            // 绂佺敤鐨勭綉缁滐細琛ㄥご鍓嶇紑 + 鏁存潯鐏板寲锛圕ODESYS 鐨?Disable Network 瑙傛劅锛夈€?
            // 鍥惧舰鐓ф棫鍙紪杈戯紝鍙槸涓嶅啀鍙備笌缂栬瘧 鈥斺€?涓嶅甫鏍囪鐨勮瘽鐢ㄦ埛浼氫互涓虹▼搴?
            // "灏戜簡杩欎竴娈?鏄埆鐨勫師鍥犮€?
            if(rg->disabled) title.prepend(QStringLiteral("[-] "));

            QRect r = rh.nameRect.adjusted(LEFT, 0, -4, 0);
            Hcr->setPen(rg->disabled ? QColor(HighlightColours.rungNum).lighter(160)
                                     : QColor(HighlightColours.rungNum));
            Hcr->drawText(r, Qt::AlignLeft | Qt::AlignVCenter, title);

            QString nm = QString::fromUtf8(rg->name);
            if(!nm.isEmpty() && !(m_rungEditIdx == rh.rung && !m_rungEditIsComment)) {
                int tw = fm.horizontalAdvance(title) + LdmFontWidth()/2;
                QRect nr(r.left() + tw, r.top(), qMax(0, r.width() - tw), r.height());
                QString shown = fm.elidedText(nm, Qt::ElideRight, nr.width());
                Hcr->setPen(QColor(HighlightColours.name));
                Hcr->drawText(nr, Qt::AlignLeft | Qt::AlignVCenter, shown);
                if(shown != nm) NoteTip(nr, nm);
            }
            // 涔︾/鏂偣鏍囪锛堢紪鍙风墝 / 鏂偣鍦嗙偣 / 鏆傚仠楂樹寒锛夛紝鐢诲湪琛ㄥご鍙崇紭
            DrawRungMarks(Hcr, rh.rung, QRectF(rh.nameRect));
        }

        // ---- 缃戠粶娉ㄩ噴琛?----
        if(!rh.commentRect.isEmpty()) {
            QString cm = QString::fromUtf8(rg->comment);
            QRect r = rh.commentRect.adjusted(LEFT, 0, -4, 0);
            if(cm.isEmpty()) {
                // 鍙湁姝ｅ湪杈撳叆鏃舵墠鏈夌┖鐨勬敞閲婅锛氱粰涓?CODESYS 寮忕殑鍗犱綅鏍囩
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

// 鐐瑰湪姊骇浣撳唴鐨勪换鎰忎綅缃細鎸夎〃澶寸殑绾靛悜鎺掑竷褰掑睘鍒版渶杩戠殑涓婁竴寮犺〃澶?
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
// "杞埌鈥?锛氶棶涓€涓綉缁滃彿锛屾粴鍔ㄥ埌瀹冪殑琛ㄥご骞舵妸鍏夋爣绉昏繘缃戠粶浣擄紙鎶樺彔鐫€鐨勭綉缁滄病鏈?
// 鐧昏鏍硷紝鍙粴鍔ㄤ笉鍔ㄥ厜鏍囷級銆?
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
                qMax(0, rh.nameRect.top() - LdmFontHeight()));
        if(rh.bodyTopRow >= 0)
            _control->GetCircuit()->MoveCursorNear(0, rh.bodyTopRow/LdmPosHeight());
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
// 鍘熷湴缂栬緫琛ㄥご鏂囧瓧锛氬湪琛ㄥご閭ｄ竴鏍奸噷鏀竴涓?QLineEdit锛屽拰 CODESYS 涓€鏍风偣璋佹敼璋併€?
// 鍏堝悓姝ラ噸鐢讳竴瓒燂紝纭繚娉ㄩ噴琛屽垰鍒氬崰涓婄殑閭ｄ竴鏍煎凡缁忕畻杩涚櫥璁拌〃閲屻€?
//-----------------------------------------------------------------------------
void DrawWidget::StartRungTextEdit(int rung, BOOL forComment)
{
    if(rung < 0 || !_control->GetCircuit()) return;
    if(_control->IsSimulate() || _control->IsMonitor()) return;
    if(m_rungEditIdx >= 0) CommitRungTextEdit();

    auto plc = _control->GetProg();
    if(rung >= plc->numRungs) return;
    // 鎶樺彔鐫€鐨勬绾ф病鏈夋敞閲婃牸锛屾敼娉ㄩ噴鍓嶅厛鎶婂畠灞曞紑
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
    // 缂栬緫妗嗘槸瀛愭帶浠讹紙瑙嗗彛鍍忕礌锛夛紝瀛楀彿涓庡潗鏍囬兘瑕佽窡鐫€缂╂斁璧?
    QFont editFont = m_rungHdrFont;
    if(!qFuzzyCompare(m_zoom, 1.0)) {
        if(editFont.pixelSize() > 0)
            editFont.setPixelSize(qMax(6, qRound(editFont.pixelSize() * m_zoom)));
        else
            editFont.setPointSizeF(qMax(4.0, editFont.pointSizeF() * m_zoom));
    }
    m_rungEdit->setFont(editFont);
    // 鍚嶇О璺熷湪 "绋嬪簭娈?N : " 涔嬪悗璧风紪锛屾敞閲婂垯鏁存牸鍙紪
    qreal xOff = RUNG_HDR_X;   // 鍐呭鍍忕礌
    if(!forComment) {
        QString title = QString::fromLatin1("%1 %2 :")
            .arg(QObject::tr("Program section")).arg(rung + 1);
        xOff += QFontMetrics(m_rungHdrFont).horizontalAdvance(title) + LdmFontWidth()/2;
    }
    xOff *= m_zoom;            // 鈫?瑙嗗彛鍍忕礌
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
// 缃戠粶锛堟绾э級鍙抽敭鑿滃崟锛屽榻?CODESYS锛氬鍒?绮樿创/鍓垏/鍒犻櫎/鎶樺彔/鎻掑叆/娉ㄩ噴銆?
// 鍛戒护涓€寰嬩綔鐢ㄥ湪"鐐瑰埌鐨勯偅涓绾?涓婏紝涓嶈蛋鍏夋爣閫変腑鈥斺€旀姌鍙犺捣鏉ョ殑姊骇鍦ㄦ樉绀?
// 鐭╅樀閲屾病鏈夌櫥璁版牸锛屽厜鏍囧畾浣嶄笉杩囧幓銆?
//-----------------------------------------------------------------------------
//-----------------------------------------------------------------------------
// 鍏冧欢绾у彸閿彍鍗曞叡鐢ㄤ欢锛氬姩浣滀竴寰嬪甫 data(MNU 鐮? 鐢?exec 澶勮鍙栧垎鍙戯紱
// kCtxMenuEditElement(-1) 琛ㄧず"灏卞湴缂栬緫"锛堣蛋 EditSelectedElement锛夈€?
// 涓嶈蹇嵎閿€斺€旈《閮?Edit/LD 鑿滃崟閲屽凡鏈夊悓鍚嶅懡浠ょ殑鍏ㄥ眬蹇嵎閿紝閬垮厤鍙岃Е鍙戙€?
//-----------------------------------------------------------------------------
static const int kCtxMenuEditElement = -1;

static QAction *AddCtxAction(QMenu &menu, const QString &icon,
                             const QString &text, int code)
{
    QAction *a = menu.addAction(LadderMenuIcon(icon), text);
    a->setData(code);
    return a;
}

// "鎻掑叆杩愮畻鍧?瀛愯彍鍗曪紙甯?涓嶅甫 EN/ENO锛夛細鍏冧欢鍙抽敭鑿滃崟涓庣綉缁滃彸閿彍鍗曞叡鐢?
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

// 鍏冧欢绾у彸閿彍鍗曪紙CODESYS 寮忥級锛氭寜鍏冧欢绫诲瀷缁欒浆鎹㈠懡浠も€斺€旇Е鐐圭粰鍙栧弽/杈规部/
// 骞惰仈鎻掑叆锛岀嚎鍦堢粰缃綅/澶嶄綅/鏅€氾紱鍏ㄩ儴鍏冧欢缁欑紪杈戜笌澶嶅埗/绉诲姩/鍒犻櫎銆?
// 璋冪敤鏂归渶宸叉妸鍏夋爣/閫変腑鎸埌璇ュ厓浠朵笂锛屽懡浠ょ洿鎺ヤ綔鐢ㄤ簬瀹冦€?
void DrawWidget::BuildElementContextMenu(ElemLeaf *leaf, int which, QMenu &menu)
{
    Q_UNUSED(leaf);
    AddCtxAction(menu, QStringLiteral("m_goto"), QObject::tr("缂栬緫鈥?),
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
        // CODESYS 鐨?Set Output Connection锛堣皟鐢ㄧ洅鍙抽敭锛屼笌 LD/FBD 鑿滃崟鍚屼竴鏉″懡浠ゃ€?
        // 鍚屼竴涓?Ctrl+W锛夛細鏂瑰潡鏈夊涓?
        // 寮曡剼鏃讹紝鏈骇姊骇鐨勮兘閲忕嚎鍙栧摢涓€涓€?
        // 涓嶅湪杩欓噷棰勫垽"鏈夋病鏈夊彲閫夐」"鈥斺€?鍛戒护鑷繁鏌ョ洰褰曪紝涓嶅彲閫夋椂缁欐槑纭彁绀轰笉钀藉湴锛?
        // 澶氭憜涓€灞傚垽鎹紝涓よ竟杩熸棭鍒ゅ緱涓嶄竴鏍枫€?
        AddCtxAction(menu, QStringLiteral("m_box_in"),
                     QObject::tr("Set Output Connection"), MNU_SET_OUTPUT_CONN);
    }
    // EN/ENO 淇グ绗︼紙CODESYS 鐨?Ladder > EN/ENO 鑿滃崟锛夛細鍕?= 璇ユ涓?涓嶅甫 EN/ENO"
    // 锛堥琛屼粎绫诲瀷鍚嶃€佽兘閲忕嚎绌挎锛夈€傚彧瀵圭敾 EN/ENO 琛岀殑鏂瑰潡缁欏嚭 鈥斺€?瀹氭椂鍣?璁℃暟鍣?
    // 绉讳綅瀵勫瓨鍣?浼烘湇/FB 璋冪敤鐨勮兘閲忓紩鑴氭槸 IN/CLK 涓€绫伙紝鍘绘帀灏辨病鏈夎緭鍏ヤ俊鍙蜂簡锛?
    // 鎽嗕竴鏉＄偣浜嗗繀鐒舵棤鏁堢殑椤规瘮涓嶆憜鏇寸碂銆?
    {
        const int noEn = Circuit::NoEnStateOf(which, leaf);
        if(noEn >= 0) {
            QAction *a = AddCtxAction(menu, QStringLiteral("m_ins_box_e"),
                                      QObject::tr("涓嶅甫 EN/ENO"),
                                      MNU_BOX_TOGGLE_EN_ENO);
            a->setCheckable(true);
            a->setChecked(noEn != 0);
        }
    }
    menu.addSeparator();
    AddCopyMoveDelete(menu);
    // 鏀矾锛堝苟鑱旇吙锛夌骇缁撴瀯鍛戒护锛氭ā鍨嬬殑閫変腑绮掑害鏄厓浠讹紝杩欏嚑鏉′互"閫変腑鍏冧欢鎵€鍦ㄧ殑閭ｆ潯
    // 鏀矾"涓洪敋銆備笉鎶?鏀矾"鍋氭垚鍙€変腑瀵硅薄鏄埢鎰忕殑鈥斺€旈偅浼氬鍑轰竴濂椾笌鍏冧欢閫変腑骞惰鐨?
    // 鐘舵€侊紝鐢ㄦ埛涔熻涓嶆竻褰撳墠閫夌殑鏄摢涓€涓€備笉鍦ㄦ敮璺噷灏辩疆鐏帮細鎽嗕竴鏉＄偣浜嗗繀鎶ラ敊鐨勯」
    // 姣旂伆鎺夋洿宸€?
    {
        Circuit *cir = _control != nullptr ? _control->GetCircuit() : nullptr;
        const BOOL inLeg = (cir != nullptr && leaf != nullptr)
                               ? cir->IsInParallelLeg(leaf)
                               : FALSEQ;
        QAction *del = AddCtxAction(menu, QStringLiteral("m_del_branch"),
                                    QObject::tr("鍒犻櫎鏁存潯骞惰仈鏀矾"),
                                    MNU_DELETE_BRANCH);
        del->setEnabled(inLeg);
        QAction *up = AddCtxAction(menu, QStringLiteral("m_branch_up"),
                                   QObject::tr("鏀矾涓婄Щ"), MNU_BRANCH_MOVE_UP);
        up->setEnabled(inLeg && cir->CanMoveBranchWithinParallel(leaf, TRUEQ));
        QAction *down = AddCtxAction(menu, QStringLiteral("m_branch_down"),
                                     QObject::tr("鏀矾涓嬬Щ"), MNU_BRANCH_MOVE_DOWN);
        down->setEnabled(inLeg && cir->CanMoveBranchWithinParallel(leaf, FALSEQ));
    }
    if(which != ELEM_SHORT) {   // 鐭帴绾挎病鏈夊彲缂栬緫鐨勫弬鏁?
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
    const bool headerClick = headerRung >= 0;   // 鐐瑰湪姊骇鏍囬涓婏細涓嶅姩鍏夋爣

    auto circuit = _control->GetCircuit();
    auto plc = _control->GetProg();
    const BOOL editable = !_control->IsSimulate() && !_control->IsMonitor();
    const BOOL collapsed = plc->rungs[rung] && plc->rungs[rung]->collapsed;
    const BOOL hasComment = plc->rungs[rung] && plc->rungs[rung]->comment[0] != '\0';

    // ---- 鍏冧欢鍛戒腑锛堝厛浜庝竴鍒囪彍鍗曪級锛欳ODESYS 璇箟鏄?鍙抽敭=鍏堥€変腑璇ュ璞?----
    // 鍛戒腑鍏冧欢鈫掑厜鏍?閫変腑鎸埌瀹冿紱鍛戒腑瀵肩嚎/绌虹櫧鏍尖啋MoveCursorMouseClick 閿氬埌
    // 鏈€杩戝厓浠剁殑姝ｇ‘鎻掑叆渚с€傜綉缁滆彍鍗曢噷 Insert Box 鐨勬彃鍏ョ偣鍥犳鑷劧钀藉湪鐐瑰嚮
    // 澶勶紱鏍囬鐐瑰嚮/鎶樺彔姊骇锛堟棤鐧昏鏍硷級淇濇寔涓嶅姩锛岃蛋"姊骇鏈€宸︿笂"鍏滃簳銆?
    const int gy = (p.y() + LdmFontHeight()/2 - LdmYPadding())/(LdmPosHeight()*LdmFontHeight());
    const int gx = circuit->GxAtPx(p.x(), gy);   // 鍙彉鍒楀锛氳繃姊骇鐨勫垪琛?
    ElemLeaf *hitLeaf = circuit->ConnectableLeafAt(gx, gy);
    const int hitWhich = (hitLeaf != nullptr)
        ? circuit->GetDisplayMatrixWhich()[gx][gy] : 0;
    if(!headerClick && (hitLeaf != nullptr || editable)) {
        _control->MoveCursorMouseClick(p.x(), p.y());
        repaint();
    }

    // ---- ST_CALL 鎸囦护鐩掍笂鐨勫厓浠剁骇鑿滃崟锛堢敤鎴疯嚜瀹氫箟 FB/鍑芥暟鐨勪富鎿嶄綔鍏ュ彛锛?---
    // 鍛戒腑鍗虫妸鍏夋爣/閫変腑鎸繃鍘诲啀鍙戝懡浠わ紝涓?鍏堢偣涓啀鎿嶄綔"鐨勬棦鏈夊懡浠ら摼璺竴鑷淬€?
    {
        if(hitLeaf != nullptr && hitWhich == ELEM_ST_CALL) {
            ElemLeaf *const hitBox = hitLeaf;
            repaint();

            const QString pou = QString::fromUtf8(hitBox->d.stCall.pou);
            QMenu menu(this);
            QAction *srcA = menu.addAction(LadderMenuIcon(QStringLiteral("m_goto")),
                                           QObject::tr("缂栬緫婧愮爜锛堝埌涓嬩竴灞傦級"));
            QAction *mapA = menu.addAction(LadderMenuIcon(QStringLiteral("m_stcall")),
                                           QObject::tr("鍙傛暟鏄犲皠鈥?"));
            menu.addSeparator();
            QAction *updA = menu.addAction(LadderMenuIcon(QStringLiteral("m_upd_par")),
                                           QObject::tr("鏇存柊鍙傛暟"));
            QAction *prnA = menu.addAction(LadderMenuIcon(QStringLiteral("m_del_el")),
                                           QObject::tr("鍒犻櫎鏈娇鐢ㄧ殑FB璋冪敤鍙傛暟"));
            QAction *hideA = menu.addAction(LadderMenuIcon(QStringLiteral("m_tgl_comment")),
                                            QObject::tr("闅愯棌榛樿鍙傛暟"));
            hideA->setCheckable(true);
            hideA->setChecked(hitBox->d.stCall.hideUnused != FALSEQ);
            menu.addSeparator();
            QAction *delA = menu.addAction(LadderMenuIcon(QStringLiteral("m_del_el")),
                                           QObject::tr("鍒犻櫎鎸囦护鐩?"));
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

    // ---- 鏅€氬厓浠朵笂鐨勫厓浠剁骇鑿滃崟锛圕ODESYS 鐨勫厓浠跺彸閿彍鍗曪級----
    // 鍏夋爣宸茬敱涓婇潰鐨?鍙抽敭鍏堥€変腑"鎸埌鍛戒腑鍏冧欢涓婏紝杞崲/澶嶅埗/鍒犻櫎绛夊懡浠ょ洿鎺?
    // 浣滅敤浜庡畠銆傚姩浣滃甫 data(MNU 鐮?锛宬CtxMenuEditElement(-1) 琛ㄧず灏卞湴缂栬緫锛?
    // 浠跨湡/鐩戣鎬佷笉鍑哄厓浠惰彍鍗曪紙缁存寔缃戠粶鑿滃崟鐨勫彧璇荤鐢ㄨ鎰燂級銆傛绾ф爣棰樹笂鐨?
    // 鐐瑰嚮鍗充娇鎹㈢畻杩涙湰浣撴牸涔熻蛋缃戠粶鑿滃崟锛堟爣棰樻槸缃戠粶绾ф搷浣滃尯锛夈€?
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
    // 缃戠粶涓婁笅绉伙細姝ゅ墠鍙湁蹇嵎閿紙Shift+鈫?鈫擄級涓庨《閮ㄨ彍鍗曪紝鍙抽敭鑿滃崟閲屾病鏈?鈥斺€?
    // 鑰?杩欐潯缃戠粶鎸埌涓婇潰閭ｆ潯鍓嶉潰"姝ｆ槸鍙抽敭鏈€鑷劧鐨勪綅缃€?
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
    // 绂佺敤缃戠粶锛圕ODESYS 鐨?Disable Network锛夛細鍥惧舰淇濈暀銆佽兘缁х画缂栬緫锛屼絾涓嶅弬涓庣紪璇戙€?
    // 涓?鍒犻櫎/鏁寸骇娉ㄩ噴"鐨勫垎宸ワ細閭ｄ袱鏉℃槸鎶婃墜澶磋繖娈垫敼鎺夛紝杩欐潯鍙槸涓存椂鍋滅敤瀹冦€?
    const bool rungDisabled = plc->rungs[rung]->disabled;
    QAction *disableA = menu.addAction(rungDisabled
                                           ? QObject::tr("Enable Network")
                                           : QObject::tr("Disable Network"));
    menu.addSeparator();
    // 鎻掑叆杩愮畻鍧楋細甯?/ 涓嶅甫 EN/ENO锛圕ODESYS 鐨?Insert Box / Insert Empty Box锛夈€?
    // 钀藉湴璧拌緭鍏ュ姪鎵嬶紙涓庡伐鍏风銆侀《閮?LD/FBD 鑿滃崟鍚屼竴鏉″懡浠わ級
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
        // 鎻掑叆浣嶇疆鍙栧厜鏍?閫変腑锛氬彸閿凡鎶婂厜鏍囬敋鍒扮偣鍑诲锛堝厓浠?瀵肩嚎/绌虹櫧鏍奸兘鏈?
        // 鐧昏鏍硷級锛涙爣棰樼偣鍑?鎶樺彔姊骇娌℃湁鐧昏鏍硷紝鍥為€€鍒?姊骇鏈€宸︿笂"銆?
        if(hitLeaf == nullptr) {
            for(const RungHeader &rh : m_rungHeaders) {
                if(rh.rung != rung || rh.bodyTopRow < 0) continue;
                _control->GetCircuit()->MoveCursorNear(0, rh.bodyTopRow/LdmPosHeight());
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
// 缂栬緫鍣紙ladderEditor锛夌粡 SetDefaultSyntaxColours 濉炶繘鏉ョ殑"褰撳墠搴旂敤鏂规"锛?
// 娣辨祬涓婚鍚勪竴濂楃敱缂栬緫鍣ㄧ淮鎶わ紝杩欓噷鍙鐓ф惉锛涙湭璁剧疆鏃剁敤涓嬮潰涓ゅ鍐呯疆鍏滃簳
//锛坙adder 搴撶嫭绔嬩娇鐢ㄣ€佹病鎺ョ紪杈戝櫒璁剧疆鏃剁殑鎯呭舰锛夈€?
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
        {   // 浜壊锛堝師 LDmicro/CODESYS 娴呰壊椋庢牸锛?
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
        {   // 鏆楄壊锛堥珮瀵规瘮锛氱敾甯冭窡缂栬緫鍣ㄥ簳鑹诧紝璧扮嚎/鏂囧瓧鎻愪寒锛?
            // 寰楃數钃濅粠绾摑鏀规垚浜ぉ钃濃€斺€旂函钃濆湪榛戝簳涓婂嚑涔庣湅涓嶆竻锛?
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

    // 璺熼殢搴旂敤璋冭壊鏉匡細绐楀彛搴曡壊鍋忔殫灏辩敤鏆楄壊鏂规锛屾棤闇€棰濆寮€鍏?
    const bool dark = palette().color(QPalette::Window).lightness() < 128;
    if (g_defaultSyntaxColoursSet) {
        // 缂栬緫鍣ㄦ帴绠＄殑鎯呭舰锛氶粯璁ゆ柟妗堝凡鎸夊綋鍓嶄富棰?鐢ㄦ埛璁剧疆濉ソ锛岀収鎼嵆鍙?
        memcpy(&HighlightColours, &g_defaultSyntaxColours, sizeof(Schemes[0]));
    } else {
        memcpy(&HighlightColours, &Schemes[dark ? 1 : 0], sizeof(Schemes[0]));
        // 鏈０鏄庡彉閲忔尝娴嚎锛堢嫭绔嬩娇鐢ㄦ椂鐨勫唴缃厹搴曪紱涓庣紪杈戝櫒 ST/IL 鍚屼竴濂楃孩锛夈€?
        // 娉ㄦ剰蹇呴』鐢?UiPort::RGBQ 閫?ColorReferanceQ锛氳绫诲瀷缁ф壙 QColor 浣嗛殣寮?
        // 鐢熸垚鐨勬嫹璐濊祴鍊奸殣钘忎簡鍩虹被鐨?operator=锛岀洿鎺ヨ祴 QColor 缂栦笉杩囷紙鏈枃浠?
        // 鍏跺畠閰嶈壊琛ㄩ」涔熼兘璧?RGBQ锛夈€?
        HighlightColours.errText = dark ? UiPort::RGBQ(0xff, 0x6b, 0x6b)
                                        : UiPort::RGBQ(0xc0, 0x20, 0x20);
    }
    // 閰嶈壊鍙樹簡锛氱灞忕紦鍐查噷鐨勬棫浣嶅浘涓嶅彲鐢?
    MarkContentDirty();
}

//-----------------------------------------------------------------------------
// Set up the stuff we'll need to draw our schematic diagram. Fonts, brushes,
// pens, etc.
//-----------------------------------------------------------------------------
void DrawWidget::InitForDrawing(void)
{
    setFocusPolicy(Qt::StrongFocus);
    setMouseTracking(true);   // 鎴柇鏂囨湰鐨勬偓娴彁绀洪渶瑕佹棤鎸夐敭鐨?MouseMove
    SetSyntaxHighlightingColours();

    FixedWidthFont = UiPort::CreateFontQ(
                LdmFontHeight(), LdmFontWidth(),
                0,
                FW_REGULARQ,
                FALSEQ,
                "Lucida Console");

    FixedWidthFontBold = UiPort::CreateFontQ(
                LdmFontHeight(), LdmFontWidth(),
                0,
                FW_BOLDQ, // the bold text renders funny under Vista
                FALSEQ,
                "Lucida Console");

    // P1 搴﹂噺闆嗕腑锛氬疄娴嬩竴娆?缁樺埗鐪熸鐢ㄧ殑瀛椾綋"锛堝彧鎶ヤ笉鏀规锛岃 ldmetrics.h锛夈€?
    // 鍙栨牱蹇呴』璧?SelectObjectQ 杩欐潯涓庣粯鍒剁浉鍚岀殑瀛椾綋鍙樻崲璺緞 鈥斺€?鍙﹁澶嶅埢涓€浠?
    // "family + pixelSize"绠楀紡鍋氭帰閽堬紝杩熸棭鍙樻垚"鎺㈤拡鐪嬪鐨勩€佺敾甯冪敾閿欑殑"銆?
    {
        QImage probeDev(8, 8, QImage::Format_ARGB32);
        QPainter probeHcr(&probeDev);
        UiPort::SelectObjectQ(&probeHcr, FixedWidthFont);
        LdMetricsReportFontOnce(probeHcr.font());
        // P1 鏀跺畼锛歀D_FONT_METRICS=1 鏃舵寜瀹炴祴瀛椾綋鎺ョ鐢熸晥搴﹂噺銆?
        // 鍙栨牱浠嶈蛋 SelectObjectQ 杩欐潯涓庣粯鍒剁浉鍚岀殑瀛椾綋鍙樻崲璺緞锛堟崲鎴愯嚜鎷肩畻寮?
        // 杩熸棭鍙樻垚"搴﹂噺鐪嬪鐨勩€佺敾甯冪敾閿欑殑"锛夈€傞粯璁ゅ叧 = 涓嬮潰涓€鍙ヤ笉鎵ц锛?
        // 鍏ㄩ儴璋冪敤鐐圭户缁敤缂栬瘧鏈熷父閲?鈥斺€?鍍忕礌闆跺彉鍖栥€?
        if(LdEnvFontMetrics())
            LdMetricsApplyFont(probeHcr.font());
        // 鎺ョ鍚庢満鍨嬪瓧鍙疯璺熺潃鐢熸晥鍊艰蛋锛屽惁鍒?搴﹂噺璇?13銆佸瓧浠嶆寜 16 鎺?銆?
        if(LdmFontHeight() != LdmFontHeight() || LdmFontWidth() != LdmFontWidth()) {
            MarkContentDirty();   // 鐗堥潰鍏ㄥ彉锛氱紦鍐?甯冨眬缂撳瓨涓€寰嬩綔搴?
        }
    }

    RebuildHighlightBrushes();
}

//-----------------------------------------------------------------------------
// 鐢?HighlightColours 閲嶅缓姣嶇嚎/鑳屾櫙缂撳瓨鐢诲埛銆侷nitForDrawing 棣栧缓锛?
// ApplyHighlightColours 鐑洿鏂版椂涔熻蛋杩欓噷锛堝厛鍒犳棫鐨勶紝鐢诲埛鏄?
// new 鍑烘潵鐨勶級銆?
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
// 缂栬緫鍣ㄦ帹閫佺殑閰嶈壊鐑洿鏂帮紙閫夐」鈫掔紪杈戝櫒椤垫敼浜嗘褰㈠浘閰嶈壊 / 涓婚鍒囨崲锛夛細
// 鏂规钀藉埌鎴愬憳 + 閲嶅缓缂撳瓨鐢诲埛 + 浣滃簾绂诲睆缂撳啿銆?
//-----------------------------------------------------------------------------
void DrawWidget::ApplyHighlightColours(const SyntaxHighlightingColours &c)
{
    memcpy(&HighlightColours, &c, sizeof(HighlightColours));
    RebuildHighlightBrushes();
    MarkContentDirty();
}
DrawWidget::~DrawWidget()
{
    free(m_ghostLeaf);   // 鎷栨斁骞界伒鑽夌鍙讹紙malloc 鐨?POD锛岃 GhostLeaf锛?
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
