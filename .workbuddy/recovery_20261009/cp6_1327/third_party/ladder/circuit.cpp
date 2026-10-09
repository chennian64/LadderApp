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
// Routines for modifying the circuit: add a particular element at a
// particular point, delete the selected element, etc. 
// Jonathan Westhues, Oct 2004
//-----------------------------------------------------------------------------
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include <cctype>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "circuit.h"
#include <QJsonDocument>   // 鍓创鏉胯浇鑽凤紙JSON 鏂囨湰锛夊簭鍒楀寲
#include <QRegularExpression>   // LD 鏌ユ壘鐨勬鍒欏尮閰?#include "iolist.h"
#include "maincontrols.h"
#include <QJsonObject>
#include <QJsonArray>
// 杩涚▼绾у壀璐存澘锛堣 circuit.h 鐨勬敞閲婏級锛氭墍鏈?LD 椤靛叡鐢?QJsonObject Circuit::_rungBuffer;
QJsonObject Circuit::_selectBuffer;
//-----------------------------------------------------------------------------
// Convenience routines for allocating frequently-used data structures.
//-----------------------------------------------------------------------------
ElemLeaf * Circuit::AllocLeaf(void)
{
    return static_cast<ElemLeaf *>(UiPort::CheckMalloc(sizeof(ElemLeaf)));
}
ElemSubcktSeries * Circuit::AllocSubcktSeries(void)
{
    return static_cast<ElemSubcktSeries *>(UiPort::CheckMalloc(sizeof(ElemSubcktSeries)));
}
ElemSubcktParallel * Circuit::AllocSubcktParallel(void)
{
    // P5b B1锛歮alloc 涓嶈窇绫诲唴鍒濆鍖栧櫒锛堝悓 AllocLeaf 鐨勫潙锛夆€斺€攆eedLegs/feedPin
    // 蹇呴』鏄惧紡娓呴浂锛屽惁鍒?LdFeedPinsOf 浼氭妸鍫嗗瀮鍦惧綋缁撴瀯璇汇€?    ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(
        UiPort::CheckMalloc(sizeof(ElemSubcktParallel)));
    if(p != nullptr) memset(p, 0, sizeof(*p));
    return p;
}
static void ManageLineEnding(char* line)
{
    int charlen = strlen(line) - 2;
        if(line[charlen] == '\r')
        {
            line[charlen++] = '\n';
            line[charlen] = '\0';
        }
}
//-----------------------------------------------------------------------------
// Routine that does the actual work of adding a leaf element to the left/
// right of or above/below the selected element. If we are adding left/right
// in a series circuit then it's easy; just increase length of that
// subcircuit and stick it in. Same goes for above/below in a parallel
// subcircuit. If we are adding above/below in a series circuit or left/right
// in a parallel circuit then we must create a new parallel (for series) or
// series (for parallel) subcircuit with 2 elements, one for the previously
// selected element and one for the new element. Calls itself recursively on
// all subcircuits. Returns TRUE if it or a child made the addition.
//-----------------------------------------------------------------------------
BOOL Circuit::AddLeafWorker(int which, void *any, int pwitch,void* pany,int pindex,int newWhich, ElemLeaf *newElem)
{
    int i;
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            for(i = 0; i < s->count; i++) {
                if(s->contents[i].d.any == Selected) {
                    break;
                }
                if(s->contents[i].which == ELEM_PARALLEL_SUBCKT) {
                    if(AddLeafWorker(ELEM_PARALLEL_SUBCKT, s->contents[i].d.any,ELEM_SERIES_SUBCKT,s,i,
                        newWhich, newElem))
                    {
                        return TRUEQ;
                    }
                }
            }
            if(i == s->count)
                break;
            if(s->contents[i].which == ELEM_PLACEHOLDER) {
                // Special case--placeholders are replaced. They only appear
                // in the empty series subcircuit that I generate for them,
                // so there is no need to consider them anywhere but here.
                // If we copy instead of replacing then the DisplayMatrix
                // tables don't get all messed up.
                memcpy(s->contents[i].d.leaf, newElem, sizeof(ElemLeaf));
                s->contents[i].d.leaf->selectedState = SELECTED_LEFT;
                _lastAddedLeaf = s->contents[i].d.leaf;   // newElem 闅忓悗灏遍噴鏀撅紝涓嶈兘璁板畠
                UiPort::CheckFree(newElem);
                s->contents[i].which = newWhich;
                SelectedWhich = newWhich;
                return TRUEQ;
            }
            if(s->count >= (MAX_ELEMENTS_IN_SUBCKT-1)) {
                LdUtil::Error(Lang::Tr("Too many elements in subcircuit!"));
                return FALSEQ;
            }
            switch(Selected->selectedState) {
                case SELECTED_LEFT:{
                        memmove(&s->contents[i+1], &s->contents[i],
                            (s->count - i)*sizeof(s->contents[0]));
                        s->contents[i].d.leaf = newElem;
                        s->contents[i].which = newWhich;
                        (s->count)++;
                    }
                    break;

                case SELECTED_RIGHT:{
                        memmove(&s->contents[i+2], &s->contents[i+1],
                            (s->count - i - 1)*sizeof(s->contents[0]));
                        s->contents[i+1].d.leaf = newElem;
                        s->contents[i+1].which = newWhich;
                        (s->count)++;
                    }
                    break;

                case SELECTED_BELOW:
                case SELECTED_ABOVE: {
                    if(_isShift&&pany!=nullptr){
                        ElemSubcktParallel* p= static_cast<ElemSubcktParallel *>(pany);
                        if(Selected->selectedState == SELECTED_ABOVE){
                            memmove(&p->contents[pindex+1], &p->contents[pindex],
                                (p->count - pindex)*sizeof(p->contents[0]));
                            p->contents[pindex].d.leaf = newElem;
                            p->contents[pindex].which = newWhich;
                            (p->count)++;
                        }else{
                            memmove(&p->contents[pindex+2], &p->contents[pindex+1],
                                (p->count - pindex - 1)*sizeof(p->contents[0]));
                            p->contents[pindex+1].d.leaf = newElem;
                            p->contents[pindex+1].which = newWhich;
                            (p->count)++;
                        }
                    }else{
                        ElemSubcktParallel *p = AllocSubcktParallel();
                        p->count = 2;

                        int t;
                        t = (Selected->selectedState == SELECTED_ABOVE) ? 0 : 1;
                        p->contents[t].which = newWhich;
                        p->contents[t].d.leaf = newElem;
                        t = (Selected->selectedState == SELECTED_ABOVE) ? 1 : 0;
                        p->contents[t].which = s->contents[i].which;
                        p->contents[t].d.any = s->contents[i].d.any;

                        s->contents[i].which = ELEM_PARALLEL_SUBCKT;
                        s->contents[i].d.parallel = p;
                    }
                    break;
                }
                default:
                    oops();
                    break;
            }
            return TRUEQ;
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            for(i = 0; i < p->count; i++) {
                if(p->contents[i].d.any == Selected) {
                    break;
                }
                if(p->contents[i].which == ELEM_SERIES_SUBCKT) {
                    if(AddLeafWorker(ELEM_SERIES_SUBCKT, p->contents[i].d.any,ELEM_PARALLEL_SUBCKT,p,i,
                        newWhich, newElem))
                    {
                        return TRUEQ;
                    }
                }
            }
            if(i == p->count)
                break;
            if(p->count >= (MAX_ELEMENTS_IN_SUBCKT-1)) {
                LdUtil::Error(Lang::Tr("Too many elements in subcircuit!"));
                return FALSEQ;
            }
            switch(Selected->selectedState) {
                case SELECTED_ABOVE:{
                    memmove(&p->contents[i+1], &p->contents[i],
                        (p->count - i)*sizeof(p->contents[0]));
                    p->contents[i].d.leaf = newElem;
                    p->contents[i].which = newWhich;
                    (p->count)++;
                }
                    break;

                case SELECTED_BELOW:{
                    memmove(&p->contents[i+2], &p->contents[i+1],
                        (p->count - i - 1)*sizeof(p->contents[0]));
                    p->contents[i+1].d.leaf = newElem;
                    p->contents[i+1].which = newWhich;
                    (p->count)++;
                }
                    break;

                case SELECTED_LEFT:
                case SELECTED_RIGHT: {
                    if(_isShift&&pany!=nullptr&&pwitch==ELEM_SERIES_SUBCKT){
                        ElemSubcktSeries* s= static_cast<ElemSubcktSeries *>(pany);
                        if(Selected->selectedState==SELECTED_LEFT){
                            memmove(&s->contents[pindex+1], &s->contents[pindex],
                                (s->count - pindex)*sizeof(s->contents[0]));
                            s->contents[pindex].d.leaf = newElem;
                            s->contents[pindex].which = newWhich;
                            (s->count)++;
                        }else{
                            memmove(&s->contents[pindex+2], &s->contents[pindex+1],
                                (s->count - pindex - 1)*sizeof(s->contents[0]));
                            s->contents[pindex+1].d.leaf = newElem;
                            s->contents[pindex+1].which = newWhich;
                            (s->count)++;
                        }
                    }else{
                        ElemSubcktSeries *s = AllocSubcktSeries();
                        s->count = 2;

                        int t;
                        t = (Selected->selectedState == SELECTED_LEFT) ? 0 : 1;
                        s->contents[t].which = newWhich;
                        s->contents[t].d.leaf = newElem;
                        t = (Selected->selectedState == SELECTED_LEFT) ? 1 : 0;
                        s->contents[t].which = p->contents[i].which;
                        s->contents[t].d.any = p->contents[i].d.any;

                        p->contents[i].which = ELEM_SERIES_SUBCKT;
                        p->contents[i].d.series = s;
                    }
                }
                 break;
                default:
                    oops();
                    break;
            }
            return TRUEQ;
            break;
        }
    }

    return FALSEQ;
}

BOOL Circuit::AnchorInFeedParallel(ElemLeaf *anchor)
{
    if(anchor == nullptr) return FALSEQ;
    // LocateLeaf 鐨勫叏閮ㄥ嚭鍙傞兘鏄繀濉紙pRung 寮€澶村氨琚В寮曠敤锛夛紝钀芥湰鍦版Ы
    int prung = -1, pwhich = 0, pindex = -1, pleafWhich = 0;
    void *pparent = nullptr;
    if(!LocateLeaf(anchor, &prung, &pwhich, &pparent, &pindex, &pleafWhich))
        return FALSEQ;
    if(pwhich != ELEM_PARALLEL_SUBCKT) return FALSEQ;
    ElemLeaf *feedBox = nullptr;
    int feedWhich = 0;
    return IsParallelFeedMode(static_cast<ElemSubcktParallel *>(pparent),
                              &feedBox, &feedWhich);
}

BOOL Circuit::IsBareFeedLegElem(ElemLeaf *anchor)
{
    if(anchor == nullptr) return FALSEQ;
    int prung = -1, pwhich = 0, pindex = -1, pleafWhich = 0;
    void *pparent = nullptr;
    if(!LocateLeaf(anchor, &prung, &pwhich, &pparent, &pindex, &pleafWhich))
        return FALSEQ;
    if(pwhich != ELEM_PARALLEL_SUBCKT) return FALSEQ;
    ElemSubcktParallel *par = static_cast<ElemSubcktParallel *>(pparent);
    ElemLeaf *feedBox = nullptr;
    int feedWhich = 0;
    if(!IsParallelFeedMode(par, &feedBox, &feedWhich)) return FALSEQ;
    // 鍠傚吇骞惰仈鐨勬垚鍛樺竷灞€鏄?[鑵?0]鈥鑵?n-1][鏂瑰潡鏈綋]锛屾湯浣嶆墠鏄柟鍧?    return (pindex >= 0 && pindex < par->count - 1) ? TRUEQ : FALSEQ;
}

//-----------------------------------------------------------------------------
// 姊骇缁堢粨绗︼細钀藉湪姊骇鏈€鍙崇鐨勫厓浠讹紙绾垮湀 / 澶嶄綅 / 璺宠浆 / 鏍囩 / 杩斿洖 / 璁℃暟绾垮湀锛夈€?// 瀹冧滑鍙充晶涓嶅厑璁稿啀鍑虹幇浠讳綍鍏冧欢 鈥斺€?LD 鐨勭‖鎬х粨鏋勭害鏉燂紝涔熸槸鏈伐绋?涓€鏉℃绾ф渶澶?// 涓€涓粓缁撶"杩欐潯涓嶅彉閲忕殑鍓嶆彁銆傝繖浠藉悕鍗曞繀椤讳笌 WhatCanWeDoFromCursorAndTopology
// 閲?鎵撳紑钀界偣闂搁棬"鐨勫悕鍗曚簰鏂ワ細鍚嶅崟閲岀殑闈炵粓缁撶锛堟柟鍧楁棌 / RS锛夊彲浠ョ画鎺ャ€?//-----------------------------------------------------------------------------
static bool IsRungTerminator(int which)
{
    return which == ELEM_COIL || which == ELEM_RES || which == ELEM_JMP ||
           which == ELEM_LBL || which == ELEM_RET || which == ELEM_CTC;
}

// 瀹瑰櫒鍦ㄧ埗涓茶仈閲岀殑浣嶇疆锛堝疄鐜板湪鏂囦欢涓嬫柟锛岃 FindContainerSlot锛涜繖閲屽墠缃０鏄庯級銆?static BOOL FindContainerSlot(int which, void *any, void *seek,
    ElemSubcktSeries **ps, int *pindex);

//-----------------------------------------------------------------------------
// 鍦ㄥ杺鍏诲潡鐨?*鍓?鍚?*鎻掑叆涓€涓柊鍏冧欢锛氳惤鍒版柟鍧楁墍鍦ㄧ殑骞惰仈鍦?*鐖朵覆鑱?*閲岀殑涓嬫爣涓娿€?// 鐐?SET 閭ｆ潯绾匡紙姊骇涓茶仈锛夋湰鏉ュ氨璇ヨ兘鎻掕Е鐐?鎸囦护锛堢敤鎴凤細"Set 杩欎釜绾夸笉鑳芥彃鍏ユ寚浠?銆?// "鎻掑叆杩樻槸鍦?Reset"锛夆€斺€?浠ュ墠鏂瑰潡鏈綋鐨勫乏鍙虫彃涓€寰嬭鎷掞紝鎻掑叆灏辨帀鍒颁笂涓€娆￠€変腑鐨?// RESET 鏀矾閲屽幓浜嗐€傝蛋 AddLeafWorker 鐨勯敋瀹氳涔変笉琛岋細鏂瑰潡鐨勭洿鎺ョ埗瀹瑰櫒鏄苟鑱旓紝
// "鎻掑埌鏂瑰潡宸﹁竟"浼氳褰撴垚寰€骞惰仈閲屽姞鎴愬憳锛堬紳澶氫竴鏉℃病鏈夊杺鍏诲紩鑴氱殑鑵匡紝鐢讳笉鍑烘潵锛夈€?//-----------------------------------------------------------------------------
BOOL Circuit::InsertBesideFeedBlock(ElemLeaf *box, int state,
    int newWhich, ElemLeaf *newElem)
{
    int rung = -1, pwhich = 0, pindex = -1, leafWhich = 0;
    void *pparent = nullptr;
    if(!LocateLeaf(box, &rung, &pwhich, &pparent, &pindex, &leafWhich)) return FALSEQ;
    if(pwhich != ELEM_PARALLEL_SUBCKT || rung < 0 || rung >= _plc->numRungs)
        return FALSEQ;
    ElemSubcktSeries *ps = nullptr;
    int pidx = -1;
    if(!FindContainerSlot(ELEM_SERIES_SUBCKT, _plc->rungs[rung], pparent, &ps, &pidx))
        return FALSEQ;
    if(ps == nullptr || pidx < 0) return FALSEQ;
    if(ps->count >= (MAX_ELEMENTS_IN_SUBCKT-1)) {
        LdUtil::Error(Lang::Tr("Too many elements in subcircuit!"));
        return FALSEQ;
    }
    const int at = (state == SELECTED_LEFT) ? pidx : pidx + 1;
    memmove(&ps->contents[at+1], &ps->contents[at],
            (ps->count - at)*sizeof(ps->contents[0]));
    ps->contents[at].d.leaf = newElem;
    ps->contents[at].which = newWhich;
    (ps->count)++;
    _lastAddedLeaf = newElem;
    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

// Add the specified leaf node in the position indicated by the cursor. We
// will search through the entire program using AddLeafWorker to find the
// insertion point, and AddLeafWorker will stick it in at the requested
// location and return TRUE. We return TRUE if it worked, else FALSEQ.
//-----------------------------------------------------------------------------
BOOL Circuit::AddLeaf(int newWhich, ElemLeaf *newElem)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) return FALSEQ;

    // 纭笉鍙橀噺锛?绾垮湀鍚庨潰鏄笉鑳芥帴浠讳綍涓滆タ鐨?銆傝彍鍗曟彃鍏ャ€佹嫋鏀俱€佺矘璐翠笁鏉¤矾鍚勮嚜
    // 鏌ヨ繃 CanInsertEnd / CanInsertOther锛岃繖閲屽啀鍏滀竴娆″簳 鈥斺€?AddLeaf 鏄墍鏈夋彃鍏?    // 璺緞鐨勫敮涓€蹇呯粡鐐癸紙鍚?AddLeafWorker 鐨?SELECTED_RIGHT 鏃犳潯浠舵彃鍒?i+1 杩欎釜
    // 鍗遍櫓鍔ㄤ綔锛夛紝缁曡繃闂搁棬鐨勮皟鐢ㄤ篃杩涗笉鏉ャ€?    if(Selected->selectedState == SELECTED_RIGHT && IsRungTerminator(SelectedWhich))
        return FALSEQ;

    // 鍠傚吇骞惰仈鐨勬彃鍏ラ椄闂紙鍙ｅ緞涓?InsertBesideFeedBlock / AddLeafWorker 鐨勫苟鑱斿垎鏀?    // 瀹屽叏涓€鑷达級锛?    //   鑵夸笂鐨勫厓浠?+ 宸?鍙筹細AddLeafWorker 鐨勫苟鑱斿垎鏀細灏卞湴鎶婅繖鏉¤吙鍖呮垚 series锛?    //     鏀矾搴忓彿涓庡紩鑴氬鍙烽兘涓嶅彉锛堢敤鎴凤細"杩欎釜鍒嗘敮鍜屼富绾夸竴鏍蜂粈涔堥兘鍙互娣诲姞"锛夈€?    //   鏂瑰潡鏈綋   + 宸?鍙筹細鎻掑埌鏁翠釜鍠傚吇鍧楃殑**鍓?鍚?*锛堣惤鍒扮埗涓茶仈閲岋紝瑙?    //     InsertBesideFeedBlock锛夆€斺€?鐐?SET 閭ｆ潯绾胯鑳芥彃涓滆タ銆?    //   鍏朵綑锛堜换浣曟垚鍛樼殑涓?涓嬫彃锛夛細澶氬嚭涓€鏉℃病鏈夊搴斿杺鍏诲紩鑴氱殑鑵匡紝缁樺埗灞傚彧鑳界敾鎴?    //     鎮┖琛岋紙鐢ㄦ埛瑙嗚锛?骞惰仈鍙宠竟娌℃湁绾?锛夛紝鎷︿笅銆?    if(AnchorInFeedParallel(Selected)) {
        const BOOL leftRight = (Selected->selectedState == SELECTED_LEFT ||
                                Selected->selectedState == SELECTED_RIGHT);
        if(!leftRight) {
            LdUtil::Error(Lang::Tr(
                "鍠傚吇骞惰仈閲屽彧鑳藉乏鍙虫彃鍏冧欢锛氳閫変腑鏀矾涓婄殑鍏冧欢鎴栨柟鍧楁湰浣擄紝"
                "鍦ㄥ畠鐨勫乏杈规垨鍙宠竟鎻掑叆锛堟敮璺殑涓?涓嬫柟涓嶈锛夈€?));
            return FALSEQ;
        }
        if(!IsBareFeedLegElem(Selected))
            return InsertBesideFeedBlock(Selected, Selected->selectedState,
                                         newWhich, newElem);
    }


    _lastAddedLeaf = nullptr;
    int i;
    for(int i = 0; i < _plc->numRungs; i++) {
        if(AddLeafWorker(ELEM_SERIES_SUBCKT, _plc->rungs[i],ELEM_SERIES_SUBCKT,nullptr,-1, newWhich, newElem))
        {
            // memmove 閭ｅ嚑鏉″垎鏀惤杩涘幓鐨勫氨鏄?newElem 鏈韩锛涘崰浣嶇鏇挎崲鍒嗘敮宸插湪
            // AddLeafWorker 閲岃濂斤紙閭ｆ newElem 褰撳満閲婃斁锛岃繖閲屼笉鑳藉啀鍏滃簳璁板畠锛?            if(_lastAddedLeaf == nullptr) _lastAddedLeaf = newElem;
            WhatCanWeDoFromCursorAndTopology();
            return TRUEQ;
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// Routines to allocate memory for a new circuit element (contact, coil, etc.)
// and insert it into the current program with AddLeaf. Fill in some default
// parameters, name etc. when we create the leaf; user can change them later.
//-----------------------------------------------------------------------------
void Circuit::AddComment(char *str)
{
    if(!CanInsertComment) return;

    ElemLeaf *c = AllocLeaf();
    strcpy(c->d.comment.str, str);

    if(!AddLeaf(ELEM_COMMENT, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddContact(void)
{
    if(!CanInsertOther) return;

    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = FALSEQ;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;
    if(!AddLeaf(ELEM_CONTACTS, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddContactNeg(void)
{
    if(!CanInsertOther) return;

    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = TRUEQ;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;
    if(!AddLeaf(ELEM_CONTACTS, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddContactRising(void)
{
    if(!CanInsertOther) return;
    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = FALSEQ;
    c->d.contacts.rising = TRUEQ;
    c->d.contacts.falling = FALSEQ;
    if(!AddLeaf(ELEM_CONTACTS, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddContactFalling(void)
{
    if(!CanInsertOther) return;
    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = FALSEQ;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = TRUEQ;
    if(!AddLeaf(ELEM_CONTACTS, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddCoil(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    c->d.coil.name[0] = '\0';
    c->d.coil.negated = FALSEQ;
    c->d.coil.setOnly = FALSEQ;
    c->d.coil.resetOnly = FALSEQ;
    c->d.coil.rising = FALSEQ;
    c->d.coil.falling = FALSEQ;
    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddCoilNeg(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    c->d.coil.name[0] = '\0';
    c->d.coil.negated = TRUEQ;
    c->d.coil.setOnly = FALSEQ;
    c->d.coil.resetOnly = FALSEQ;
    c->d.coil.rising = FALSEQ;
    c->d.coil.falling = FALSEQ;

    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddCoilSet(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    c->d.coil.name[0] = '\0';
    c->d.coil.negated = FALSEQ;
    c->d.coil.setOnly = TRUEQ;
    c->d.coil.resetOnly = FALSEQ;
    c->d.coil.rising = FALSEQ;
    c->d.coil.falling = FALSEQ;

    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddCoilRes(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    c->d.coil.name[0] = '\0';
    c->d.coil.negated = FALSEQ;
    c->d.coil.setOnly = FALSEQ;
    c->d.coil.resetOnly = TRUEQ;
    c->d.coil.rising = FALSEQ;
    c->d.coil.falling = FALSEQ;

    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
// 杈规部妫€娴嬬嚎鍦?-(P)-锛氬彧鍦ㄨ姊骇鑳介噺 0->1 鐨勯偅涓€鎷嶈緭鍑轰竴涓懆鏈?void Circuit::AddCoilRising(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    c->d.coil.name[0] = '\0';
    c->d.coil.negated = FALSEQ;
    c->d.coil.setOnly = FALSEQ;
    c->d.coil.resetOnly = FALSEQ;
    c->d.coil.rising = TRUEQ;
    c->d.coil.falling = FALSEQ;

    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
// 杈规部妫€娴嬬嚎鍦?-(N)-锛氬彧鍦ㄨ姊骇鑳介噺 1->0 鐨勯偅涓€鎷嶈緭鍑轰竴涓懆鏈?void Circuit::AddCoilFalling(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    c->d.coil.name[0] = '\0';
    c->d.coil.negated = FALSEQ;
    c->d.coil.setOnly = FALSEQ;
    c->d.coil.resetOnly = FALSEQ;
    c->d.coil.rising = FALSEQ;
    c->d.coil.falling = TRUEQ;

    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddJmp(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    strcpy(c->d.jmp.name, "L1");
    if(!AddLeaf(ELEM_JMP, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddLbl(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    strcpy(c->d.jmp.name, "L1");
    if(!AddLeaf(ELEM_LBL, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddRet(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    c->d.jmp.name[0] = '\0';
    if(!AddLeaf(ELEM_RET, c)){
        UiPort::CheckFree(c);
    }
}
// "鏃?EN/ENO 鐗堟湰"鏄?CODESYS 缁?*鏂瑰潡**鐨勪竴涓慨楗扮锛圠adder > EN/ENO 鑿滃崟鍙鍒狅級锛?// 浠讳綍鏂瑰潡鍘熷垯涓婇兘鑳藉幓鎺夊畠銆備絾鍦ㄦ湰寮曟搸閲岋紝瀹氭椂鍣?璁℃暟鍣?绉讳綅瀵勫瓨鍣?浼烘湇/FB 璋冪敤
// 鐨勮Е鍙戞簮**灏辨槸**姊骇鑳芥祦鏈韩锛堟病鏈?EN 寮曡剼灏辨病鏈?IN/CLK 鍙帴锛夛紝鍘绘帀閭ｉ寮曡剼
// 绛変簬鍒犳帀瀹冧滑鐨勮緭鍏ヤ俊鍙凤紝鎵€浠ヨ繖鍑犵被蹇呴』淇濇寔甯?EN/ENO 骞剁偣鍚嶅憡璇夌敤鎴枫€?// 宸ュ叿绠变笂閭ｄ釜寮€鍏虫槸鍏ㄥ眬鐨勶紝鎵€浠ュ涓嶉€傜敤鐨勫厓浠剁粷涓嶈兘榛橀粯鎸?甯?EN"鎻掕繘鍘?鈥斺€?// 鐢ㄦ埛鐪嬪埌鐨勬槸"鎴戞槑鏄庨€変簡鏃?EN/ENO锛岀敾鍑烘潵鍗村甫寮曡剼"銆?static void NoteNoEnNotApplicable(void)
{
    if(EditorServices::IsInsertWithoutEn() && EditorServices::TakeNoEnNotice()) {
        LdUtil::Error(Lang::Tr("This element always has EN/ENO; the \"without EN/ENO\" "
                               "insert option does not apply to it."));
    }
}
void Circuit::AddTimer(int which)
{
    if(!CanInsertOther) return;
    NoteNoEnNotApplicable();

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.timer.name, "T1");
    // 鏂板厓浠剁殑榛樿鏁村畾鍊肩敤鏍囧噯鏍煎紡锛堜笌灞炴€у璇濇鍚屼竴鍙ｅ緞锛夛細鏃ч粯璁?"100" 鏄?    // 寰锛?100渭s锛屾瘮浠讳綍鎵弿鍛ㄦ湡閮界煭锛屾彃杩涙潵灏?鏃跺熀闈炴硶"鎶ヨ嚧鍛斤級
    strcpy(t->d.timer.delay, "T#100ms");
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddEmpty(int which)
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddReset(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.reset.name, "T1");
    // AllocLeaf is malloc: class initializers never run, so every new field
    // must be written explicitly here (and at every other allocation site).
    t->d.reset.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_RES, t)){
        UiPort::CheckFree(t);
    }
}
// RS 澶嶄綅浼樺厛瑙﹀彂鍣紙Set/Reset 鍚堜竴锛夛細榛樿 SET=X1銆丷ESET=X2銆丵=Y1锛?// 鍙屽嚮鎸囦护鐩掑彲鏀广€?void Circuit::AddRs(void)
{
    // 鎸囦护鐩掍笉鏄绾х粓缁撶锛堢粓缁撶鍙湁绾垮湀/RES/JMP/LBL/RET/CTC锛岃 IsRungTerminator锛夛細
    // 鎻掑湪涓茶仈涓棿鍙槸鎶婂悗闈㈢殑鍏冧欢鍙崇Щ锛屾绾т緷鏃у悎娉曘€傚師鏉ヨ繖閲岄棶 CanInsertEnd锛岃€?    // 閭ｄ釜闂搁棬鍙湪"閫変腑椤规槸鏈绾ф渶鍚庝竴涓厓浠?鏃舵墠寮€ 鈥斺€?浜庢槸鐐?SET 閭ｆ潯绾匡紙閿氱偣
    // 鏄?X1 涔嬪悗銆佸杺鍏绘柟鍧椾箣鍓嶏級鎻?RS 姘歌繙琚涓€琛屾尅鎺夛紙鐢ㄦ埛锛?涓轰粈涔堣繖涓湴鏂规彃鍏?    // 涓嶄簡 RS 鎸囦护"锛夈€傛寜"闈炵粓缁撶钀界偣"鐪?CanInsertOther锛屼笌 AddCounter 閲?CTC 涓?    // 鍏跺畠妗嗗垎寮€鍒ょ殑鍙ｅ緞涓€鑷淬€?    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.rs.set, "X1");
    strcpy(t->d.rs.reset, "X2");
    strcpy(t->d.rs.q, "Y1");
    t->d.rs.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_RS, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddShiftRegister(void)
{
    if(!CanInsertOther) return;   // 鍚?AddRs锛氭鎸夎惤鐐归椄闂ㄥ垽锛屼笉鏄粓缁撶闂搁棬
    // The rung power flow doubles as the shift clock here (the codegen body is
    // a one-shot on $rung_top), so this one cannot lose its EN/ENO row.
    NoteNoEnNotApplicable();

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.shiftRegister.name, "reg");
    t->d.shiftRegister.stages = 16;

    if(!AddLeaf(ELEM_SHIFT_REGISTER, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddLookUpTable(void)
{
    if(!CanInsertOther) return;   // 鍚?AddRs锛氭鎸夎惤鐐归椄闂ㄥ垽锛屼笉鏄粓缁撶闂搁棬

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.lookUpTable.dest, "dest");
    strcpy(t->d.lookUpTable.index, "index");
    t->d.lookUpTable.count = 0;
    t->d.lookUpTable.editAsString = 0;
    t->d.lookUpTable.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_LOOK_UP_TABLE, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddMove(void)
{
    if(!CanInsertOther) return;   // 鍚?AddRs锛氭鎸夎惤鐐归椄闂ㄥ垽锛屼笉鏄粓缁撶闂搁棬

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.move.dest, "dest");
    strcpy(t->d.move.src, "src");
    t->d.move.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_MOVE, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddMath(int which)
{
    if(!CanInsertOther) return;   // 鍚?AddRs锛氭鎸夎惤鐐归椄闂ㄥ垽锛屼笉鏄粓缁撶闂搁棬

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.math.dest, "dest");
    strcpy(t->d.math.op1, "src");
    strcpy(t->d.math.op2, "1");
    t->d.math.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    // F2: AllocLeaf does not zero (malloc) -- extensible-input state must be
    // initialized here or the box would read heap garbage as extra operands.
    t->d.math.extraCount = 0;
    t->d.math.extraFold = 0;
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddCmp(int which)
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.cmp.op1, "var");
    strcpy(t->d.cmp.op2, "1");
    t->d.cmp.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddRange()
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.range.max, "1");
    strcpy(t->d.range.min, "-1");
    strcpy(t->d.range.base, "0");
    strcpy(t->d.range.op, "var");
    t->d.range.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_RANGE, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddCounter(int which)
{
    NoteNoEnNotApplicable();
    if(which == ELEM_CTC) {
        if(!CanInsertEnd) return;
    } else {
        if(!CanInsertOther) return;
    }

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.counter.name, "C1");
    strcpy(t->d.counter.max, "100");
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddServo(int which)
{
    if(!CanInsertOther) return;
    NoteNoEnNotApplicable();

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.servo.axis, "0");
    strcpy(t->d.servo.abs, "1");
    strcpy(t->d.servo.position, "1000");
    strcpy(t->d.servo.speed, "1000");
    strcpy(t->d.servo.acc, "100");
    strcpy(t->d.servo.dec, "100");
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
// ST 璋冪敤鍏冧欢锛氬唴瀹瑰叏閮ㄤ负绌猴紝蹇呴』鍙屽嚮鎵撳紑 ShowStCallDialog 閫夋嫨 POU 骞舵槧灏?// 褰㈠弬鍚庢墠鏈夋剰涔夛紙缂栬瘧鏃剁┖ POU 鐨勫厓浠惰璺宠繃锛夈€?void Circuit::AddStCall(void)
{
    if(!CanInsertOther) return;
    NoteNoEnNotApplicable();

    ElemLeaf *t = AllocLeaf();
    t->d.stCall.pou[0] = '\0';
    t->d.stCall.instance[0] = '\0';
    t->d.stCall.mapping[0] = '\0';
    t->d.stCall.outPin[0] = '\0';      // AllocLeaf 鏄?malloc锛屾柊瀛楁蹇呴』鏄惧紡娓呴浂
    t->d.stCall.hideUnused = FALSEQ;   // AllocLeaf 鏄?malloc锛岃 AddStCallFromInfo
    if(!AddLeaf(ELEM_ST_CALL, t)){
        UiPort::CheckFree(t);
    }
}

//-----------------------------------------------------------------------------
// 杈撳叆鍔╂墜閫夊畾涓€涓?POU 鍚庣殑钀藉湴锛氭妸 pou/instance/mapping 涓€娆″～濂藉啀鍏ュ浘銆?// 鎵€鏈夊疄鍙傞粯璁?*鐣欑┖**锛堜笉濉粯璁ゅ€硷級锛氱┖ = 鏈繛鎺ワ紙IEC 璇箟 鈥斺€?FB 杈撳嚭淇濇寔
// 瀹炰緥鍘熷€笺€佸嚱鏁拌繑鍥炲€间笉缁欙紱鏈繍琛屾椂璇?0锛夈€傞粯璁ゅ€肩敱 POU 鐨勫舰鍙傚０鏄庣粰鍑猴紝
// 鍙屽嚮鎸囦护鐩掞紙ShowStCallDialog锛夐€愯濉疄鍙傘€?//-----------------------------------------------------------------------------
BOOL Circuit::AddStCallFromInfo(const StCallPouInfo &info)
{
    if(!CanInsertOther) return FALSEQ;

    ElemLeaf *t = AllocLeaf();
    // AllocLeaf 鏄?malloc锛岀被鍐呭垵濮嬪寲鍣ㄤ笉浼氳窇锛氭柊瀛楁蹇呴』鏄惧紡娓呴浂
    t->d.stCall.hideUnused = FALSEQ;
    t->d.stCall.outPin[0] = '\0';   // 杈撳嚭杩炴帴锛氶粯璁ょ涓€涓緭鍑哄紩鑴?    const QString pou = info.name;
    QString inst;
    if(info.isFunctionBlock)
        inst = pou.toLower() + QStringLiteral("_1");

    QList<StCallParamInfo> params = info.params;
    if(params.isEmpty()) {
        // 鐩綍鍙粰浜嗗舰鍙傚悕锛堣€佹敞鍏ヨ矾寰勶級锛氭寜鍚嶅瓧+鏂瑰悜琛ュ嚭鎺ュ彛
        for(const QString &f : info.inputs)
            params << StCallParamInfo{f, QStringLiteral("BOOL"),
                                      QStringLiteral("VAR_INPUT"), QString()};
        for(const QString &f : info.inOuts)
            params << StCallParamInfo{f, QStringLiteral("BOOL"),
                                      QStringLiteral("VAR_IN_OUT"), QString()};
        for(const QString &f : info.outputs)
            params << StCallParamInfo{f, QStringLiteral("BOOL"),
                                      QStringLiteral("VAR_OUTPUT"), QString()};
    }

    QStringList parts;
    for(const StCallParamInfo &q : params) {
        if(q.dir == QLatin1String("VAR_OUTPUT")) continue;
        // 杈撳叆/IN_OUT 涓€寰嬬┖瀹炲弬锛堜笉棰勫～锛夛細杩炴帴鍏崇郴鍙湪鐢ㄦ埛鏄惧紡濉€煎悗瀛樺湪銆?        parts << (q.name + QLatin1Char('='));
    }
    const QByteArray map = parts.join(QLatin1Char(',')).toUtf8();

    snprintf(t->d.stCall.pou, sizeof(t->d.stCall.pou), "%s",
             pou.toUtf8().constData());
    snprintf(t->d.stCall.instance, sizeof(t->d.stCall.instance), "%s",
             inst.toUtf8().constData());
    snprintf(t->d.stCall.mapping, sizeof(t->d.stCall.mapping), "%.*s",
             (int)sizeof(t->d.stCall.mapping) - 1, map.constData());

    if(!AddLeaf(ELEM_ST_CALL, t)) {
        UiPort::CheckFree(t);
        return FALSEQ;
    }
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 鍦ㄧ數璺爲涓煡鎵惧彾 seek 鎵€鍦ㄧ殑鐩存帴鐖朵覆鑱旂數璺強鍏朵笅鏍囥€?//-----------------------------------------------------------------------------
BOOL Circuit::FindParentSeriesOf(int which, void *any, ElemLeaf *seek,
    ElemSubcktSeries **ps, int *pindex)
{
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            for(int i = 0; i < s->count; i++) {
                if(s->contents[i].d.any == seek) {
                    *ps = s;
                    *pindex = i;
                    return TRUEQ;
                }
                if(s->contents[i].which == ELEM_SERIES_SUBCKT ||
                    s->contents[i].which == ELEM_PARALLEL_SUBCKT)
                {
                    if(FindParentSeriesOf(s->contents[i].which,
                        s->contents[i].d.any, seek, ps, pindex))
                    {
                        return TRUEQ;
                    }
                }
            }
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            for(int i = 0; i < p->count; i++) {
                if(FindParentSeriesOf(p->contents[i].which,
                    p->contents[i].d.any, seek, ps, pindex))
                {
                    return TRUEQ;
                }
            }
            break;
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// 瀹瑰櫒鍦ㄧ埗涓茶仈閲岀殑浣嶇疆锛團indParentSeriesOf 鐨勫鍣ㄧ増锛氶偅閲岀殑 seek 鏄彾锛岃繖閲屾壘鐨勬槸
// 瀹瑰櫒鏈韩锛夈€傚杺鍏诲潡鐨?鎻掑埌鏂瑰潡鍓?鍚?瑕佽惤鍒版柟鍧楁墍鍦ㄧ殑**骞惰仈**鍦ㄧ埗涓茶仈閲岀殑涓嬫爣涓娿€?//-----------------------------------------------------------------------------
static BOOL FindContainerSlot(int which, void *any, void *seek,
    ElemSubcktSeries **ps, int *pindex)
{
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            for(int i = 0; i < s->count; i++) {
                if(s->contents[i].d.any == seek) {
                    *ps = s;
                    *pindex = i;
                    return TRUEQ;
                }
                if(s->contents[i].which == ELEM_SERIES_SUBCKT ||
                   s->contents[i].which == ELEM_PARALLEL_SUBCKT)
                {
                    if(FindContainerSlot(s->contents[i].which,
                        s->contents[i].d.any, seek, ps, pindex))
                    {
                        return TRUEQ;
                    }
                }
            }
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            for(int i = 0; i < p->count; i++) {
                if(FindContainerSlot(p->contents[i].which,
                    p->contents[i].d.any, seek, ps, pindex))
                {
                    return TRUEQ;
                }
            }
            break;
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// 缁欓€変腑鐨?ST_CALL 鎸囦护鐩掓坊鍔犱竴涓緭鍏ヨЕ鐐瑰垎鏀紙CODESYS 澶氬紩鑴氬杺鍏绘牱寮忥級锛?// 鐩掓墍鍦ㄧ殑涓茶仈浣嶇疆鍙樹负鈥滃苟鑱擺鏂拌Е鐐? 鈥﹀凡鏈夊垎鏀? 鐩抅鈥濓紝姣忎釜鍒嗘敮鎺ュ埌鏂瑰潡鐨?// 涓€涓緭鍏ュ舰鍙傦紝鏄犲皠璁颁负 褰㈠弬=$wf_<瀹炰緥>_<褰㈠弬>锛堜唬鐮佺敓鎴愭椂鎶婂垎鏀粨鏋滄嫹鍏?// 璇ヤ复鏃朵綅锛屾覆鏌撴椂鎸夎瀵规妸鍒嗘敮鎷夌嚎鍒板搴斿紩鑴氳锛夈€傝 0 涓鸿兘閲忚锛岀敱鏈骇
// 姊骇鐩存帴渚涚數锛屼笉浣滀负鍒嗘敮鐩爣锛涗粎 FUNCTION_BLOCK锛堟湁瀹炰緥鍚嶏級鏀寔銆?//-----------------------------------------------------------------------------
BOOL Circuit::AddStCallInputBranch(void)
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL ||
        Selected->selectedState == SELECTED_NONE)
    {
        LdUtil::Error(Lang::Tr("璇峰厛閫変腑涓€涓?ST_CALL 鎸囦护鐩掞紝鍐嶄负鍏舵坊鍔犺緭鍏ヨЕ鐐广€?));
        return FALSEQ;
    }
    ElemLeaf *box = Selected;

    QString pou = QString::fromUtf8(box->d.stCall.pou);
    QString inst = QString::fromUtf8(box->d.stCall.instance);
    if(pou.isEmpty()) {
        LdUtil::Error(Lang::Tr("璇?ST_CALL 灏氭湭閰嶇疆 POU锛岃鍏堝弻鍑绘寚浠ょ洅瀹屾垚閰嶇疆銆?));
        return FALSEQ;
    }
    if(inst.isEmpty()) {
        LdUtil::Error(Lang::Tr("鍙湁鍔熻兘鍧楋紙FB锛夎皟鐢ㄦ敮鎸佽緭鍏ヨЕ鐐瑰垎鏀紱鍑芥暟璋冪敤璇风洿鎺ユ槧灏勫舰鍙傘€?));
        return FALSEQ;
    }

    // 褰㈠弬琛ㄥ彇鑷?ST 鐩綍锛堢紪杈戝櫒鍦?ST 婧愬姞杞藉悗娉ㄥ叆锛?    const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
    const StCallPouInfo *info = nullptr;
    for(int i = 0; i < cat.count(); i++) {
        if(cat[i].name == pou) { info = &cat[i]; break; }
    }
    if(!info) {
        LdUtil::Error(Lang::Tr("ST 鐩綍涓壘涓嶅埌璇?POU锛屾棤娉曠‘瀹氬叾杈撳叆褰㈠弬銆?));
        return FALSEQ;
    }

    // 宸叉湁鏄犲皠锛堝舰鍙?鈫?瀹炲弬锛?    QString mapping = QString::fromUtf8(box->d.stCall.mapping);
    QMap<QString, QString> existing;
    for(const QString &pair : mapping.split(',', Qt::SkipEmptyParts)) {
        int eq = pair.indexOf('=');
        if(eq > 0)
            existing.insert(pair.left(eq).trimmed(), pair.mid(eq + 1).trimmed());
    }

    // 鐩掔殑鐩存帴鐖跺鍣細鏈杺鍏绘椂鎸傚湪涓茶仈鐢佃矾閲岋紝鍠傝繃涓€鏉″悗鎸傚湪鍠傚吇骞惰仈閲屻€?    // FindParentSeriesOf 鐨?PARALLEL 鍒嗘敮鍙悜涓嬮€掑綊銆佷笉鐩存帴鍖归厤锛岀洅涓€杩涘苟鑱?    // 灏卞啀涔熷畾浣嶄笉鍒帮紙"宸叉槸鍠傚吇骞惰仈"閭ｄ釜鍒嗘敮姝ゅ墠鏄浠ｇ爜锛岀浜屾 Add Input
    // 蹇呮姤"鏃犳硶瀹氫綅"锛夆€斺€?鐩存帴鐢?LocateLeaf 鐨勭埗瀹瑰櫒鍒嗘祦銆傛寫鐩爣褰㈠弬瑕佺湅
    // 缁撴瀯閲岀殑鍠傚吇璁板綍锛屾墍浠ュ厛瀹氫綅鍐嶆寫銆?    int boxRung = -1, parentWhich = 0, pidx = -1, boxWhich = 0;
    void *parentAny = nullptr;
    if(!LocateLeaf(box, &boxRung, &parentWhich, &parentAny, &pidx, &boxWhich)) {
        LdUtil::Error(Lang::Tr("鏃犳硶瀹氫綅鎸囦护鐩掓墍鍦ㄧ殑涓茶仈鐢佃矾銆?));
        return FALSEQ;
    }
    ElemSubcktSeries *ps = nullptr;
    ElemSubcktParallel *pp = nullptr;
    int bidx = -1;
    if(parentWhich == ELEM_SERIES_SUBCKT) {
        ps = static_cast<ElemSubcktSeries *>(parentAny);
        bidx = pidx;
        if(ps == nullptr || bidx < 0 || bidx >= ps->count ||
           ps->contents[bidx].d.any != box) {
            LdUtil::Error(Lang::Tr("鏃犳硶瀹氫綅鎸囦护鐩掓墍鍦ㄧ殑涓茶仈鐢佃矾銆?));
            return FALSEQ;
        }
    } else if(parentWhich == ELEM_PARALLEL_SUBCKT) {
        pp = static_cast<ElemSubcktParallel *>(parentAny);
        if(pp == nullptr || pidx < 0 || pidx >= pp->count ||
           pp->contents[pidx].d.any != box) {
            LdUtil::Error(Lang::Tr("鏃犳硶瀹氫綅鎸囦护鐩掓墍鍦ㄧ殑骞惰仈鐢佃矾銆?));
            return FALSEQ;
        }
    } else {
        LdUtil::Error(Lang::Tr("鏃犳硶瀹氫綅鎸囦护鐩掓墍鍦ㄧ殑涓茶仈鐢佃矾銆?));
        return FALSEQ;
    }

    // 宸插杺鍏荤殑鐩掞細鐖跺苟鑱斿氨鏄偅鏉″杺鍏诲苟鑱旓紙鍠傚吇璁板綍鍦ㄩ噷闈紝璁ら鍒ゅ畾瑕佺敤锛?    const ElemSubcktParallel *parNow = nullptr;
    {
        ElemLeaf *fb = nullptr;
        int fw = 0;
        if(pp != nullptr && IsParallelFeedMode(pp, &fb, &fw) && fb == box)
            parNow = pp;
    }

    // 涓嬩竴涓┖闂茶緭鍏ュ舰鍙傦紙璺宠繃绗?0 涓兘閲忚緭鍏ワ級銆?宸叉湁" = 鏄犲皠鎸囧悜闈炵┖瀹炲弬锛?    // **鎴?*鍠傚吇缁撴瀯閲屾湁瀹冿紙B3 璧锋敮璺繘寮曡剼涓嶅啀寰€ mapping 鍐?$wf_ 瀵癸紝鍠傚吇
    // 鍏崇郴鍙湅缁撴瀯锛夛紱AddStCallFromInfo 鐜板湪涓€寰嬭惤绌哄疄鍙傚锛堟湭杩炴帴锛夛紝閭ｇ
    // 涓嶇畻璁ら 鈥斺€?鍚﹀垯鎵€鏈夎緭鍏ラ兘鏄剧ず"宸叉槧灏?锛屽啀涔熸帴涓嶄笂鏀矾銆?    QString target;
    for(int i = 1; i < info->inputs.count(); i++) {
        if(existing.value(info->inputs[i]).isEmpty() &&
           !LdFeedPinIsFedIn(parNow, -1, info->inputs[i])) {
            target = info->inputs[i];
            break;
        }
    }
    if(target.isEmpty()) {
        LdUtil::Error(Lang::Tr("璇?POU 鐨勮緭鍏ュ舰鍙傚凡鍏ㄩ儴鏄犲皠锛屾棤娉曞啀娣诲姞杈撳叆鍒嗘敮銆?));
        return FALSEQ;
    }

    // 鏂拌Е鐐癸紙甯稿紑锛?    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = FALSEQ;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;

    if(pp != nullptr) {
        // 宸叉槸鍠傚吇骞惰仈锛氱洅蹇呴』浠嶆槸鏈€鍚庝竴涓垚鍛橈紱鏂板垎鏀彃鍒版柟鍧椾箣鍓?        if(pp->count < 2 || pp->contents[pp->count-1].d.any != box ||
           pp->count >= (MAX_ELEMENTS_IN_SUBCKT-1))
        {
            UiPort::CheckFree(c);
            LdUtil::Error(Lang::Tr("鎸囦护鐩掔粨鏋勫紓甯革紝鏃犳硶娣诲姞杈撳叆鍒嗘敮銆?));
            return FALSEQ;
        }
        ElemSubcktParallel *p = pp;
        int ins = p->count - 1;
        memmove(&p->contents[ins+1], &p->contents[ins],
            sizeof(p->contents[0]));
        p->contents[ins].which = ELEM_CONTACTS;
        p->contents[ins].d.leaf = c;
        p->count++;
    } else if(ps->contents[bidx].which == ELEM_ST_CALL) {
        // 鐩掔洿鎺ユ寕鍦ㄤ覆鑱旂數璺噷锛氭浛鎹负骞惰仈[鏂拌Е鐐? 鐩抅
        ElemSubcktParallel *p = AllocSubcktParallel();
        p->count = 2;
        p->contents[0].which = ELEM_CONTACTS;
        p->contents[0].d.leaf = c;
        p->contents[1].which = ELEM_ST_CALL;
        p->contents[1].d.leaf = box;
        ps->contents[bidx].which = ELEM_PARALLEL_SUBCKT;
        ps->contents[bidx].d.parallel = p;
    } else {
        UiPort::CheckFree(c);
        LdUtil::Error(Lang::Tr("鎸囦护鐩掔粨鏋勫紓甯革紝鏃犳硶娣诲姞杈撳叆鍒嗘敮銆?));
        return FALSEQ;
    }

    // 缁撴瀯锛氭柊鑵?鈫?褰㈠弬璁板綍锛圫T_CALL 璁板綍褰㈠弬鍚嶏紱琛屽彿瑕?ST 鐩綍鎵嶆崲绠?鈫?-1锛夈€?    // 鏀矾椤哄簭 = 璁板綍椤哄簭锛氭柊璁板綍杩藉姞鍦ㄦ湯灏俱€傜粨鏋勮繕绌虹潃鐨勮€佹。鍏堟妸瀛楁娲剧敓鎶?    // 杩涙潵锛屽厤寰楁尋鎺夊凡鍠傜殑褰㈠弬銆俶apping 涓嶅啀鍔細杩欐潯鑵跨殑瀹炲弬鐢变骇鐮佹湡鍚堟垚鐨?    // 鍐呴儴浣嶅悕鍠傝繘鍘伙紙瑙?intcode.cpp 鐨勫杺鍏讳笂涓嬫枃锛夛紝褰㈠弬鏈韩淇濇寔"鏈繛鎺?銆?    {
        ElemSubcktParallel *hp = (pp != nullptr)
            ? pp
            : static_cast<ElemSubcktParallel *>(ps->contents[bidx].d.parallel);
        if(hp != nullptr) {
            if(hp->feedLegs <= 0) LdFeedPinsSync(ELEM_PARALLEL_SUBCKT, hp);
            if(hp->feedLegs < LD_FEED_MAX_LEGS) {
                hp->feedPin[hp->feedLegs].row = -1;
                snprintf(hp->feedPin[hp->feedLegs].formal, MAX_NAME_LEN, "%s",
                         target.toUtf8().constData());
                hp->feedLegs++;
            }
        }
    }

    // 閫変腑鏂拌Е鐐癸紝渚夸簬缁х画鏀瑰悕
    Selected = c;
    SelectedWhich = ELEM_CONTACTS;
    c->selectedState = SELECTED_LEFT;

    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 鎶婃寚浠ょ洅鐨勪竴涓?浣嶈緭鍏?鍙樻垚鍠傚吇鏀矾锛圕ODESYS锛欱OOL 鍙傛暟鍙樿繛绾匡級锛?// 鐩掓墍鍦ㄧ殑涓茶仈浣嶇疆鍙樹负 骞惰仈[鏀矾鈥? 鐩抅锛屾敮璺?k 鎺ュ埌璇ョ洅鐨勭 k 涓綅杈撳叆寮曡剼
// 锛堝紩鑴氳鍙峰崌搴?= 鍠傚吇缁撴瀯鐨勯『搴忥級锛屽舰鍙傚瓧娈垫竻绌猴紝浜х爜鏃剁粰杩欐潯鑵垮悎鎴愪竴涓?// 鍐呴儴涓存椂浣嶃€佹妸鏀矾缁撴灉鍐欒繘鍘伙紝鍔熻兘鍧楄鍚屼竴涓悕瀛楋紙瑙?intcode.cpp锛夈€?//
// 鍘熸潵鐨勬搷浣滄暟涓嶄細涓細鏂版敮璺殑绗竴鏋氳Е鐐圭洿鎺ユ部鐢ㄦ棫鍊硷紙SET=X1 鈫?鏀矾涓婂氨鏄?// 涓€鏋?X1 瑙︾偣锛夛紝鎵€浠?鍙樿繛绾?鍙敼鐢绘硶涓庝緵鐢垫柟寮忥紝閫昏緫绛変环銆?//
// box = nullptr锛氱敤褰撳墠閫変腑椤癸紱
// row < 0锛氳嚜鍔ㄥ彇绗竴涓皻鏈杺鍏荤殑浣嶈緭鍏ワ紙鑿滃崟鍛戒护鐢級锛?// row >= 0锛氭寚瀹氬紩鑴氳锛堝湪寮曡剼寮曠嚎涓婃寜"鎻掑叆瑙︾偣"璧拌繖鏉★級銆?// ST_CALL 浠嶈蛋 AddStCallInputBranch 閭ｆ潯鏃㈡湁璺緞锛堝杺鍏荤粨鏋勯噷鐨勫舰鍙傝褰曪級銆?//-----------------------------------------------------------------------------
BOOL Circuit::AddBoxInputBranch(ElemLeaf *box, int row,
    BOOL negated, BOOL rising, BOOL falling)
{
    if(box == nullptr) box = Selected;
    if(box == nullptr) {
        LdUtil::Error(Lang::Tr("璇峰厛閫変腑涓€涓寚浠ょ洅锛屽啀涓哄畠鐨勮緭鍏ユ坊鍔犺Е鐐广€?));
        return FALSEQ;
    }
    // 鐩掑瓙鐨勭被鍨嬬爜锛氬悗闈㈡墍鏈夊紩鑴氳〃/褰㈠弬瀛楁閮芥寜瀹冨彇銆?    // LocateLeaf 鐨勫叏閮ㄥ嚭鍙傞兘鏄繀濉紙pRung 鍦ㄥ嚱鏁颁綋寮€澶村氨琚В寮曠敤锛夛紝
    // 涓嶈兘鎷?nullptr 鍗犱綅 鈥斺€?鍏堣惤鏈湴妲藉啀鍙栭渶瑕佺殑閭ｄ釜銆?    int bwhich = 0, boxRung = -1, boxParentWhich = 0, boxIndex = -1;
    void *boxParent = nullptr;
    if(!LocateLeaf(box, &boxRung, &boxParentWhich, &boxParent, &boxIndex,
                   &bwhich)) {
        LdUtil::Error(Lang::Tr("鏃犳硶瀹氫綅璇ユ寚浠ょ洅銆?));
        return FALSEQ;
    }
    // 涓ゆ潯璺緞閮戒互閫変腑椤逛负婧愶紙RungContainingSelected / FindParentSeriesOf锛?    Selected = box;
    SelectedWhich = bwhich;
    box->selectedState = SELECTED_LEFT;

    if(bwhich == ELEM_ST_CALL)
        return AddStCallInputBranch();

    BoxBitPin pins[8];
    const int pn = BoxBitInputPins(bwhich, box, pins, 8);
    if(pn == 0) {
        LdUtil::Error(Lang::Tr("璇ユ寚浠ょ洅娌℃湁鍙互鍙樻垚杩炵嚎鐨勪綅杈撳叆銆?));
        return FALSEQ;
    }
    // 鐩掑凡缁忓杺鍏昏繃鐨勮瘽锛屽畠鐨勭洿鎺ョ埗瀹瑰櫒灏辨槸閭ｄ釜鍠傚吇骞惰仈锛堢粨鏋勯噷甯︾潃宸插杺寮曡剼锛夈€?    // "杩欐潯杈撳叆鏄笉鏄凡缁忓彉鎴愯繛绾夸簡"涓€寰嬬湅缁撴瀯锛圠dFeedPinIsFedIn锛夛紝涓嶅啀鐪?    // 瀛楁鏂囨湰鏄笉鏄?$wf_ 寮€澶淬€?    // 鍙湁"杩欎釜鐩掑瓙灏辨槸璇ュ苟鑱旂殑鍠傚吇鐩爣"鏃讹紝閭ｄ釜骞惰仈鐨勫杺鍏昏褰曟墠鍦ㄨ杩欐潯杈撳叆銆?    // 鏅€氬苟鑱旓紙鐩掑彧鏄煇涓€鑵裤€佹垨骞惰仈閲屾牴鏈笉鏄杺鍏绘憜娉曪級涓嶈鎷胯嚜宸辩殑璁板綍鍐掑厖锛?    // 鍒ゅ畾涓?BoxPinIsFed 鍚屾簮锛圛sParallelFeedMode锛夛紝鍏嶅緱涓€杈硅娌″杺銆佷竴杈硅杩囥€?    const ElemSubcktParallel *parNow = nullptr;
    if(boxParentWhich == ELEM_PARALLEL_SUBCKT) {
        const ElemSubcktParallel *par0 =
            static_cast<const ElemSubcktParallel *>(boxParent);
        ElemLeaf *feedBox = nullptr;
        if(IsParallelFeedMode(par0, &feedBox) && feedBox == box) parNow = par0;
    }

    int target = -1;
    char oldVal[MAX_NAME_LEN];
    oldVal[0] = '\0';
    if(row >= 0) {
        for(int i = 0; i < pn; i++)
            if(pins[i].row == row) { target = row; break; }
        if(target < 0) {
            LdUtil::Error(Lang::Tr("璇ュ紩鑴氫笉鏄彲浠ュ彉鎴愯繛绾跨殑浣嶈緭鍏ャ€?));
            return FALSEQ;
        }
        const char *f = BoxBitInputField(bwhich, box, row);
        if(f == nullptr) return FALSEQ;
        if(LdFeedPinIsFedIn(parNow, row, QString())) {
            LdUtil::Error(Lang::Tr(
                "璇ヨ緭鍏ュ凡缁忔槸杩炵嚎浜嗭細瑕佸湪杩欐潯鏀矾涓婂啀涓插厓浠讹紝璇风偣閫夋敮璺笂鐨?
                "鍏冧欢鍚庣敤鎻掑叆鑿滃崟/宸ュ叿绠憋紙鍙乏鍙虫彃锛夈€?));
            return FALSEQ;
        }
        snprintf(oldVal, sizeof(oldVal), "%s", f);
    } else {
        for(int i = 0; i < pn; i++) {
            const char *f = BoxBitInputField(bwhich, box, pins[i].row);
            if(f == nullptr || LdFeedPinIsFedIn(parNow, pins[i].row, QString()))
                continue;
            target = pins[i].row;
            snprintf(oldVal, sizeof(oldVal), "%s", f);
            break;
        }
        if(target < 0) {
            LdUtil::Error(Lang::Tr("璇ユ寚浠ょ洅鐨勪綅杈撳叆閮藉凡缁忓彉鎴愯繛绾夸簡銆?));
            return FALSEQ;
        }
    }

    const char *formal = nullptr;
    for(int i = 0; i < pn; i++)
        if(pins[i].row == target) formal = pins[i].formal;

    // 鐩掔殑鐩存帴鐖跺鍣紙LocateLeaf 宸茬粡缁欏嚭锛夛細鏈杺鍏绘椂鐩掔洿鎺ユ寕鍦ㄦ煇涓覆鑱旂數璺?    // 閲岋紝鍠傝繃鑷冲皯涓€鏉″悗鐩掓寕鍦ㄥ杺鍏诲苟鑱旈噷銆侳indParentSeriesOf 鍙鍓嶄竴绉?    //锛圥ARALLEL 鍒嗘敮鍙悜涓嬮€掑綊銆佷笉鍋氱洿鎺ュ尮閰嶏級锛岀洅涓€杩涘苟鑱斿氨鍐嶄篃瀹氫綅涓嶅埌 鈥斺€?    // 绗簩娆℃坊鍔犱細璇姤"缁撴瀯寮傚父"銆傛墍浠ヨ繖閲屼笉缁曚覆鑱旀煡鎵撅紝鐩存帴鎸夌埗瀹瑰櫒鍒嗘祦銆?    ElemSubcktSeries *ps = nullptr;
    ElemSubcktParallel *pp = nullptr;
    int bidx = -1;
    if(boxParentWhich == ELEM_SERIES_SUBCKT) {
        ps = static_cast<ElemSubcktSeries *>(boxParent);
        bidx = boxIndex;
        if(ps == nullptr || bidx < 0 || bidx >= ps->count ||
           ps->contents[bidx].d.any != box) {
            LdUtil::Error(Lang::Tr("鏃犳硶瀹氫綅鎸囦护鐩掓墍鍦ㄧ殑涓茶仈鐢佃矾銆?));
            return FALSEQ;
        }
    } else if(boxParentWhich == ELEM_PARALLEL_SUBCKT) {
        pp = static_cast<ElemSubcktParallel *>(boxParent);
        if(pp == nullptr || boxIndex < 0 || boxIndex >= pp->count ||
           pp->contents[boxIndex].d.any != box) {
            LdUtil::Error(Lang::Tr("鏃犳硶瀹氫綅鎸囦护鐩掓墍鍦ㄧ殑骞惰仈鐢佃矾銆?));
            return FALSEQ;
        }
    } else {
        LdUtil::Error(Lang::Tr("鏃犳硶瀹氫綅鎸囦护鐩掓墍鍦ㄧ殑涓茶仈鐢佃矾銆?));
        return FALSEQ;
    }

    // 鏂版敮璺細瑙︾偣锛堝舰鎬佹寜璋冪敤鏂圭粰锛岄粯璁ゅ父寮€锛夛紝娌跨敤鍘熸湰鐨勪綅鎿嶄綔鏁帮紙绌哄悕 =
    // ??? 鍗犱綅锛屼氦缁欏脊绐楄ˉ锛夈€傝彍鍗曠殑甯搁棴/杈规部鏉＄洰鍦ㄥ紩鑴氬紩绾块€変腑鏃朵篃璧拌繖閲岋紝
    // 棣栬Е鐐瑰嵆璇ュ舰鎬?鈥斺€?涓庢櫘閫氬厜鏍囨彃鍏ョ殑鍥涚瑙︾偣鍏ュ彛涓€涓€瀵瑰簲銆?    ElemLeaf *c = AllocLeaf();
    if(oldVal[0] != '\0' && oldVal[0] != '$')
        snprintf(c->d.contacts.name, sizeof(c->d.contacts.name), "%s", oldVal);
    else
        c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = negated;
    c->d.contacts.rising = rising;
    c->d.contacts.falling = falling;

    // 鏀矾椤哄簭 = 鍠傚吇缁撴瀯鐨勯『搴忥紙鍘熺敓鍧楋紳寮曡剼琛屽崌搴忥級锛屾墍浠ユ柊鏀矾鎻掑湪"琛屽彿姣斿畠
    // 灏忕殑宸插杺鍏昏緭鍏?鏉℃暟澶勶紝鑰屼笉鏄竴寰嬭拷鍔犲埌鏈熬 鈥斺€?鍏堢粰 RESET 鍔犮€佸啀缁?SET
    // 鍔犳椂锛孲ET 鐨勬敮璺繀椤昏惤鍒版渶鍓嶏紝鍚﹀垯涓ゆ潯鏀矾浼氬杺閿欏紩鑴氥€?    int pos = 0;
    {
        ElemFeedPin fp[LD_FEED_MAX_LEGS];
        const int fn = LdFeedPinsOf(parNow, fp, LD_FEED_MAX_LEGS);
        for(int i = 0; i < fn; i++)
            if(fp[i].row >= 0 && fp[i].row < target) pos++;
    }

    if(pp != nullptr) {
        // 宸叉槸鍠傚吇骞惰仈锛氱洅蹇呴』浠嶆槸鏈€鍚庝竴涓垚鍛橈紱鏂版敮璺彃鍒?pos 澶?        if(pp->count < 2 || pp->contents[pp->count-1].d.any != box ||
           pp->count >= (MAX_ELEMENTS_IN_SUBCKT-1))
        {
            UiPort::CheckFree(c);
            LdUtil::Error(Lang::Tr("鎸囦护鐩掔粨鏋勫紓甯革紝鏃犳硶娣诲姞杈撳叆鍒嗘敮銆?));
            return FALSEQ;
        }
        if(pos > pp->count - 1) pos = pp->count - 1;
        memmove(&pp->contents[pos+1], &pp->contents[pos],
            (pp->count - pos)*sizeof(pp->contents[0]));
        pp->contents[pos].which = ELEM_CONTACTS;
        pp->contents[pos].d.leaf = c;
        pp->count++;
    } else if(ps->contents[bidx].which == bwhich &&
              ps->contents[bidx].d.any == box) {
        // 鐩掔洿鎺ユ寕鍦ㄤ覆鑱旂數璺噷锛氭浛鎹负 骞惰仈[鏂拌Е鐐? 鐩抅
        ElemSubcktParallel *p = AllocSubcktParallel();
        p->count = 2;
        p->contents[0].which = ELEM_CONTACTS;
        p->contents[0].d.leaf = c;
        p->contents[1].which = bwhich;
        p->contents[1].d.leaf = box;
        ps->contents[bidx].which = ELEM_PARALLEL_SUBCKT;
        ps->contents[bidx].d.parallel = p;
    } else {
        UiPort::CheckFree(c);
        LdUtil::Error(Lang::Tr("鎸囦护鐩掔粨鏋勫紓甯革紝鏃犳硶娣诲姞杈撳叆鍒嗘敮銆?));
        return FALSEQ;
    }

    // 缁撴瀯锛氭柊鑵?鈫?寮曡剼璁板綍锛堜笌鑵垮悓搴忥紱鍘熺敓鍧楄褰曡鍙凤紝琛屽彿鍗囧簭鍗虫敮璺『搴忥級銆?    // 缁撴瀯杩樼┖鐫€锛堣€佹。绗竴娆″湪鏈細璇濋噷鍔犳敮璺級灏卞厛鎶婂瓧娈垫淳鐢熸姌杩涙潵锛屽啀鎻掓柊
    // 璁板綍 鈥斺€?鍚﹀垯宸插杺鐨勫紩鑴氫細琚柊璁板綍鎸ゆ帀銆?    {
        ElemSubcktParallel *hp = (pp != nullptr)
            ? pp
            : static_cast<ElemSubcktParallel *>(ps->contents[bidx].d.parallel);
        if(hp != nullptr) {
            if(hp->feedLegs <= 0) LdFeedPinsSync(ELEM_PARALLEL_SUBCKT, hp);
            if(hp->feedLegs < LD_FEED_MAX_LEGS) {
                int at = (pos < 0) ? 0 : pos;
                if(at > hp->feedLegs) at = hp->feedLegs;
                for(int i = hp->feedLegs; i > at; i--)
                    hp->feedPin[i] = hp->feedPin[i-1];
                hp->feedPin[at].row = target;
                snprintf(hp->feedPin[at].formal, MAX_NAME_LEN, "%s",
                         (formal != nullptr) ? formal : "");
                hp->feedLegs++;
            }
        }
    }

    // 寮曡剼鏈潵鐨勫疄鍙傚凡缁忔惉杩涙敮璺瑙︾偣锛屽瓧娈垫竻绌?鈥斺€?杩欎釜寮曡剼浠庢"琚繛绾垮杺
    // 鐫€"锛堝杺鍏诲叧绯荤湅缁撴瀯锛夛紝鍐呴儴涓存椂浣嶅悕鐢变骇鐮佹湡鍚堟垚锛坕ntcode.cpp 鐨勫杺鍏?    // 涓婁笅鏂囷級锛屽瓧娈甸噷涓嶅啀鍐?$wf_銆?    {
        char *fld = BoxBitInputField(bwhich, box, target);
        if(fld != nullptr) fld[0] = '\0';
    }

    // 閫変腑鏂拌Е鐐癸紝渚夸簬缁х画鏀瑰悕
    Selected = c;
    SelectedWhich = ELEM_CONTACTS;
    c->selectedState = SELECTED_LEFT;

    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}
//-----------------------------------------------------------------------------
// Any subcircuit containing only one element should be collapsed into its
// parent. Call ourselves recursively to do this on every child of the passed
// subcircuit. The passed subcircuit will not be collapsed itself, so that
// the rung subcircuit may contain only one element as a special case. Returns
// TRUE if it or a child made any changes, and for completeness must be
// called iteratively on the root till it doesn't do anything.
//-----------------------------------------------------------------------------
BOOL Circuit::CollapseUnnecessarySubckts(int which, void *any)
{
    BOOL modified = FALSEQ;
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            int i;
            for(i = 0; i < s->count; i++) {
                if(s->contents[i].which == ELEM_PARALLEL_SUBCKT) {
                    ElemSubcktParallel *p = s->contents[i].d.parallel;
                    if(p->count == 1) {
                        if(p->contents[0].which == ELEM_SERIES_SUBCKT) {
                            // merge the two series subcircuits
                            ElemSubcktSeries *s2 = p->contents[0].d.series;
                            int makeSpaces = s2->count - 1;
                            memmove(&s->contents[i+makeSpaces+1],
                                &s->contents[i+1],
                                (s->count - i - 1)*sizeof(s->contents[0]));
                            memcpy(&s->contents[i], &s2->contents[0],
                                (s2->count)*sizeof(s->contents[0]));
                            s->count += makeSpaces;
                            UiPort::CheckFree(s2);
                        } else {
                            s->contents[i].which = p->contents[0].which;
                            s->contents[i].d.any = p->contents[0].d.any;
                        }
                        UiPort::CheckFree(p);
                        modified = TRUEQ;
                    } else {
                        if(CollapseUnnecessarySubckts(ELEM_PARALLEL_SUBCKT,
                            s->contents[i].d.parallel))
                        {
                            modified = TRUEQ;
                        }
                    }
                }
                // else a leaf, not a problem
            }
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(int i = 0; i < p->count; i++) {
                if(p->contents[i].which == ELEM_SERIES_SUBCKT) {
                    ElemSubcktSeries *s = p->contents[i].d.series;
                    if(s->count == 1) {
                        if(s->contents[0].which == ELEM_PARALLEL_SUBCKT) {
                            // merge the two parallel subcircuits
                            ElemSubcktParallel *p2 = s->contents[0].d.parallel;
                            int makeSpaces = p2->count - 1;
                            memmove(&p->contents[i+makeSpaces+1],
                                &p->contents[i+1],
                                (p->count - i - 1)*sizeof(p->contents[0]));
                            memcpy(&p->contents[i], &p2->contents[0],
                                (p2->count)*sizeof(p->contents[0]));
                            p->count += makeSpaces;
                            UiPort::CheckFree(p2);
                        } else {
                            p->contents[i].which = s->contents[0].which;
                            p->contents[i].d.any = s->contents[0].d.any;
                        }
                        UiPort::CheckFree(s);
                        modified = TRUEQ;
                    } else {
                        if(CollapseUnnecessarySubckts(ELEM_SERIES_SUBCKT,
                            p->contents[i].d.series))
                        {
                            modified = TRUEQ;
                        }
                    }
                }
                // else a leaf, not a problem
            }
            break;
        }
        
        default:
            oops();
            break;
    }
    return modified;
}

//-----------------------------------------------------------------------------
// Delete the selected leaf element from the circuit. Just pull it out of the
// subcircuit that it was in before, and don't worry about creating
// subcircuits with only one element; we will clean that up later in a second
// pass. Returns TRUE if it or a child (calls self recursively) found and
// removed the element.
//-----------------------------------------------------------------------------
BOOL Circuit::DeleteSelectedFromSubckt(int which, void *any)
{   
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            int i;
            for(i = 0; i < s->count; i++) {
                if(s->contents[i].d.any == Selected) {
                    ForgetFromGrid(s->contents[i].d.any);
                    UiPort::CheckFree(s->contents[i].d.any);
                    memmove(&s->contents[i], &s->contents[i+1],
                        (s->count - i - 1)*sizeof(s->contents[0]));
                    (s->count)--;
                    return TRUEQ;
                }
                if(s->contents[i].which == ELEM_PARALLEL_SUBCKT) {
                    if(DeleteSelectedFromSubckt(ELEM_PARALLEL_SUBCKT,
                        s->contents[i].d.any))
                    {
                        return TRUEQ;
                    }
                }
            }
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(int i = 0; i < p->count; i++) {
                if(p->contents[i].d.any == Selected) {
                    ForgetFromGrid(p->contents[i].d.any);
                    UiPort::CheckFree(p->contents[i].d.any);
                    memmove(&p->contents[i], &p->contents[i+1],
                        (p->count - i - 1)*sizeof(p->contents[0]));
                    (p->count)--;
                    return TRUEQ;
                }
                if(p->contents[i].which == ELEM_SERIES_SUBCKT) {
                    if(DeleteSelectedFromSubckt(ELEM_SERIES_SUBCKT,
                        p->contents[i].d.any))
                    {
                        return TRUEQ;
                    }
                }
            }
            break;
        }
        default:
            oops();
            break;
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// Delete the selected item from the program. Just call
// DeleteSelectedFromSubckt on every rung till we find it.
//-----------------------------------------------------------------------------
void Circuit::DeleteSelectedFromProgram(void)
{
    if(MultiSel.empty()) {
        DeleteOneSelected();
        return;
    }

    // 妗嗛€夊鍒狅細victim 蹇収锛濅富閫変腑 + 澶氶€夐泦锛堝垹闄や細鎶婃潯鐩粠 MultiSel 閲?    // 鎿︽帀銆佽繕鍙兘鎶?Selected 缃┖锛屾墍浠ュ厛蹇収锛夛紱閫愪釜鎻愪负 Selected 璧板崟鍒?    // 璺緞鈥斺€旀瘡涓?victim 鐨勭姸鎬佸厛缃洖 SELECTED_LEFT锛屽鐢ㄩ偅鏉¤矾寰勭殑閫変腑鎬佸畧鍗€?    std::vector<std::pair<ElemLeaf *, int>> victims;
    if(Selected && Selected->selectedState != SELECTED_NONE)
        victims.push_back(std::make_pair(Selected, SelectedWhich));
    for(const auto &kv : MultiSel) victims.push_back(kv);
    MultiSel.clear();

    int gx0 = 0, gy0 = 0;
    FindSelected(&gx0, &gy0);

    for(const auto &v : victims) {
        if(!v.first) continue;
        Selected = v.first;
        SelectedWhich = v.second;
        Selected->selectedState = SELECTED_LEFT;
        DeleteOneSelected();
    }
    // 鏈€鍚庝竴涓?victim 宸查噴鏀?绡℃敼锛屼笉鑳藉啀鐣欐偓绌烘寚閽堬紱鍏夋爣鍥炲埌鍘熷闄勮繎
    Selected = nullptr;
    SelectedWhich = 0;
    MoveCursorNear(gx0, gy0);
    WhatCanWeDoFromCursorAndTopology();
}

//-----------------------------------------------------------------------------
// 鍠傚吇鏀矾鐨?杩樺師瀹炲弬"锛圕trl+K 鐨勯€嗭紝鎽橀櫎鎴愬憳涔嬪墠璋冪敤锛夛細鎶婂杺鍏诲苟鑱?par 绗?k
// 鏉¤吙瀵瑰簲鐨勫紩鑴氫粠 $wf_<閿?_<褰㈠弬> 鏀瑰洖璇ヨ吙棣栬Е鐐圭殑鎿嶄綔鏁帮紝骞舵妸杩欐潯鍠傚吇璁板綍浠?// 缁撴瀯閲屾憳鎺夈€備笉杩樺師灏辨憳鑵匡紝骞惰仈濉屽洖涓茶仈鍚庡紩鑴氱殑 $wf 鎸囧悜涓€涓病浜哄啓鐨勪复鏃朵綅
// 鈥斺€?澶嶄綅绛夎緭鍏ヤ粠姝ゆ案杩滆涓嶅埌銆傝吙閲屾病鏈夎Е鐐癸紙缃曡锛夋椂杩樺師鎴愮┖鍚嶏紝鐣欑粰鐢ㄦ埛濉€?//-----------------------------------------------------------------------------
// 绗?k 鏉¤吙瀵圭潃鐨勫紩鑴氳锛屽敮涓€鍑哄鏄杺鍏荤粨鏋勶紙LdFeedPinsOf锛夈€係T_CALL 鐨勮褰?// 琛屽彿鏄?-1锛堣鍙疯 ST 鐩綍鎵嶈兘鎹㈢畻锛屾ā鍨嬪眰鎺ㄤ笉鍑猴級鈫?杩斿洖 -1锛岃皟鐢ㄦ柟鎸?涓嶆槸
// 鍘熺敓寮曡剼"澶勭悊锛堟憳鑵夸笉鍔?mapping锛屼笌鏀归€犲墠鍚屽彛寰勶級銆?static int FedPinRowAt(const ElemSubcktParallel *par, int k)
{
    ElemFeedPin pins[LD_FEED_MAX_LEGS];
    const int n = LdFeedPinsOf(par, pins, LD_FEED_MAX_LEGS);
    if(k < 0 || k >= n) return -1;
    return pins[k].row;
}

// First contact operand of leg k (feeding legs start with a contact); empty
// when there is none, and '$' names are dropped (the contact is itself fed
// by something else -- an operand pointing at a temp bit nobody writes is
// worse than an empty "???" the user can fill in). ONE rule, shared by leg
// removal and by feed re-pinning.
static void LegFirstContactName(const ElemSubcktParallel *par, int k,
                                char *out, size_t outSize)
{
    out[0] = '\0';
    if(par == nullptr || k < 0 || k >= par->count) return;
    const auto &leg = par->contents[k];
    if(leg.which == ELEM_CONTACTS && leg.d.leaf != nullptr) {
        snprintf(out, outSize, "%s", leg.d.leaf->d.contacts.name);
    } else if(leg.which == ELEM_SERIES_SUBCKT && leg.d.series != nullptr) {
        for(int i = 0; i < leg.d.series->count; i++)
            if(leg.d.series->contents[i].which == ELEM_CONTACTS
               && leg.d.series->contents[i].d.leaf != nullptr) {
                snprintf(out, outSize, "%s",
                         leg.d.series->contents[i].d.leaf->d.contacts.name);
                break;
            }
    }
    if(out[0] == '$') out[0] = '\0';
}

static void UnfeedPinForRemovedLeg(ElemSubcktParallel *par, int k)
{
    ElemLeaf *box = nullptr;
    int boxWhich = 0;
    if(!IsParallelFeedMode(par, &box, &boxWhich)) return;
    ElemFeedPin pins[LD_FEED_MAX_LEGS];
    const int n = LdFeedPinsOf(par, pins, LD_FEED_MAX_LEGS);
    const int row = (k >= 0 && k < n) ? pins[k].row : -1;
    char nm[MAX_NAME_LEN];
    LegFirstContactName(par, k, nm, sizeof(nm));
    // 鍘熺敓鍧楋細寮曡剼鐨勫疄鍙傛敼鍥炶繖鏉¤吙鐨勯瑙︾偣鎿嶄綔鏁帮紙鑰佹。鐨?$wf_ 鍚嶅氨姝ら€€鎺夛級銆?    // ST_CALL 璁板綍娌℃湁琛屽彿锛歮apping 閲岀殑瀹炲弬涓嶅姩 鈥斺€?鑰佹。閭ｆ潯 $wf_ 瀵圭暀鐫€涔?    // 鍙槸鎶婃浣嶄紶杩涜皟鐢紙涓庢敼閫犲墠鍚屽彛寰勶級锛岃褰曚竴鎽樿繖涓紩鑴氬氨涓嶅啀绠楄鍠傘€?    if(row >= 0) {
        char *fld = BoxBitInputField(boxWhich, box, row);
        if(fld != nullptr) snprintf(fld, MAX_NAME_LEN, "%s", nm);
    }
    // 缁撴瀯锛氳繖鏉¤吙甯︾潃鐨勫紩鑴氳褰曚竴骞舵憳鎺夛紙鏀矾 k 鈫?绗?k 鏉¤褰曪級銆傜粨鏋勪负绌?    // 锛堣€佹。娌℃姌杩囷級鏃舵棤浜嬪彲鍋氥€?    for(int i = k; i + 1 < par->feedLegs; i++)
        par->feedPin[i] = par->feedPin[i+1];
    if(par->feedLegs > 0) par->feedLegs--;
}

// 杩欐灇鍙舵墍鍦ㄧ殑鑵胯鎽橀櫎鍚庝細涓嶄細绌猴細瑁歌吙锛堣吙锛濆彾鏈韩锛夋亽浼氾紱涓茶仈鑵垮彧鍦ㄥ彧鍓╄繖
// 涓€鏋氭椂绠?鈥斺€?杩樻湁鍒殑鎴愬憳锛濇敮璺収鏃э紝寮曡剼涓嶅姩銆?static BOOL LegEmptiesWithout(const ElemSubcktParallel *par, int k,
                              const ElemLeaf *leaf)
{
    if(par == nullptr || k < 0 || k >= par->count) return FALSEQ;
    const auto &leg = par->contents[k];
    if(leg.which == ELEM_SERIES_SUBCKT) {
        const ElemSubcktSeries *s = leg.d.series;
        return (s != nullptr && s->count == 1 && s->contents[0].d.leaf == leaf)
                   ? TRUEQ : FALSEQ;
    }
    return leg.d.leaf == leaf ? TRUEQ : FALSEQ;
}

static BOOL FindInnermostParallelLeg(ElemSubcktSeries *ss,
                                     const ElemLeaf *target,
                                     ElemSubcktParallel **outPar, int *outLeg);
static void FreeSeriesDeep(Circuit *cir, ElemSubcktSeries *ss);

//-----------------------------------------------------------------------------
// Feed-wire re-pinning (G6). See circuit.h for the contract. CODESYS treats
// the drop as a REPLACE, not a swap (NWLEditor.cs:3571-3580): the dragged
// pin gets an empty operand and the target pin receives the dragged content
// -- the target's old content is destroyed. Same here:
//   . source pin field <- "" (the empty operand; the "???" the user fills
//     in, the fallback LegFirstContactName already documents);
//   . the source branch leg re-lands on the slot matching the target row.
//     Branches feed pins positionally -- m-th branch -> m-th fed row (rows
//     ascending); that is exactly what intcode's INT_COPY_BIT_TO_BIT loop
//     and the canvas feed lines derive -- so the leg moves, everything else
//     keeps its row;
//   . target pin was fed too -> its old leg is the replaced content: freed,
//     the member list compacts.
//-----------------------------------------------------------------------------
BOOL Circuit::MoveBoxInputFeed(ElemLeaf *box, int fromRow, int toRow)
{
    if(box == nullptr || fromRow == toRow) return FALSEQ;
    // Native boxes only: their feed names live in the pin fields. ST_CALL
    // keeps the pairs inside the mapping string and never reaches here
    // (FeedLegPinOf reports no row for it, so the gesture cannot start).
    int bRung = -1, bParentWhich = 0, bIndex = -1, bwhich = 0;
    void *bParent = nullptr;
    if(!LocateLeaf(box, &bRung, &bParentWhich, &bParent, &bIndex, &bwhich))
        return FALSEQ;
    if(bParentWhich != ELEM_PARALLEL_SUBCKT) return FALSEQ;
    ElemSubcktParallel *par = static_cast<ElemSubcktParallel *>(bParent);
    ElemLeaf *feedBox = nullptr;
    int feedWhich = 0;
    if(!IsParallelFeedMode(par, &feedBox, &feedWhich) || feedBox != box)
        return FALSEQ;

    BoxBitPin pins[8];
    const int pn = BoxBitInputPins(bwhich, box, pins, 8);
    if(pn <= 0) return FALSEQ;
    char *fromFld = BoxBitInputField(bwhich, box, fromRow);
    char *toFld = BoxBitInputField(bwhich, box, toRow);
    if(fromFld == nullptr || toFld == nullptr) return FALSEQ;

    // 鍠傚吇鍏崇郴鐪嬬粨鏋勶紙鍘熺敓鍧楄褰曞甫琛屽彿锛汼T_CALL 鐨勮褰曟病鏈夎鍙?鈫?涓嶅弬涓庨噸鎺ワ紝
    // 璇﹁鏈嚱鏁板ご锛夈€侳ed rows ascending <-> branch slots (slot m = contents[m]).
    const int branchN = par->count - 1;   // members before the box
    int fedRow[8];
    int fn = 0, fromIdx = -1, toIdx = -1;
    ElemFeedPin feedPins[LD_FEED_MAX_LEGS];
    const int feedN = LdFeedPinsOf(par, feedPins, LD_FEED_MAX_LEGS);
    for(int i = 0; i < feedN; i++) {
        if(feedPins[i].row < 0) continue;
        if(fn < 8) fedRow[fn] = feedPins[i].row;
        if(feedPins[i].row == fromRow) fromIdx = fn;
        if(feedPins[i].row == toRow) toIdx = fn;
        fn++;
    }
    if(fn < 1 || fn > branchN) return FALSEQ;   // dangling members: don't touch
    if(fromIdx < 0 || fromIdx >= fn) return FALSEQ;   // source pin is not fed

    // The moved content is the branch itself; neither pin keeps an operand
    // (B3: no $wf_ name is written into the fields any more -- intcode's feed
    // context hands each leg its internal temp name at compile time, see
    // circuit.h). Only the target pin's formal is needed, for the record.
    const char *toFormal = "";
    for(int i = 0; i < pn; i++)
        if(pins[i].row == toRow) toFormal = pins[i].formal;

    // Landing slot: after every remaining fed row still above toRow (slot
    // order mirrors row order; toRow itself never counts -- toRow < toRow).
    int p = 0;
    for(int i = 0; i < fn; i++)
        if(i != fromIdx && fedRow[i] < toRow) p++;

    if(toIdx >= 0) {
        // Target was fed: its old branch is the content CODESYS replaces --
        // destroy it, compact, then the source leg relocates in what is left.
        const auto victim = par->contents[toIdx];
        if(victim.which == ELEM_SERIES_SUBCKT)
            FreeSeriesDeep(this, victim.d.series);
        else {
            ForgetFromGrid(victim.d.leaf);
            UiPort::CheckFree(victim.d.leaf);
        }
        for(int j = toIdx + 1; j < par->count; j++)
            par->contents[j - 1] = par->contents[j];
        par->count--;
        if(fromIdx > toIdx) fromIdx--;
    }
    {
        const auto moved = par->contents[fromIdx];
        if(p > fromIdx)
            for(int i = fromIdx; i < p; i++)
                par->contents[i] = par->contents[i+1];
        else if(p < fromIdx)
            for(int i = fromIdx; i > p; i--)
                par->contents[i] = par->contents[i-1];
        par->contents[p] = moved;
    }

    // Source pin <- empty operand, target pin <- the moved content (CODESYS
    // ReplaceBoxInput(.., a fresh operand tree) destroys the target's old
    // operand, so both fields end up empty).
    fromFld[0] = '\0';
    toFld[0] = '\0';

    // 缁撴瀯锛氳褰曞簭 = 鑵垮簭锛岃窡鐫€鑵挎惉 鈥斺€?鐩爣琛屽師鏈殑鑵胯閿€姣侊紝瀹冪殑璁板綍涓€骞?    // 鎽樻帀锛涙惉鍔ㄧ殑璁板綍鏀规垚鐩爣寮曡剼鐨勮/褰㈠弬銆傝褰曟暟涓庤吙鏁板涓嶄笂锛堣€佹。娌℃姌杩?    // 鎴栨。琚敼鍧忥級鏃朵笉纰扮粨鏋勶細瀛楁宸叉竻锛屼骇鐮佹寜鑵跨殑浣嶇疆鍙戝唴閮ㄤ綅鍚嶃€?    if(par->feedLegs > 0 && fn == static_cast<int>(par->feedLegs)) {
        int aN = (par->feedLegs < LD_FEED_MAX_LEGS) ? par->feedLegs
                                                    : LD_FEED_MAX_LEGS;
        if(toIdx >= 0 && toIdx < aN) {
            for(int i = toIdx; i + 1 < aN; i++)
                par->feedPin[i] = par->feedPin[i+1];
            aN--;
            if(fromIdx > toIdx) fromIdx--;
        }
        if(fromIdx >= 0 && fromIdx < aN) {
            const ElemFeedPin moved = par->feedPin[fromIdx];
            int at = (p < 0) ? 0 : p;
            if(at > aN - 1) at = aN - 1;
            if(at > fromIdx)
                for(int i = fromIdx; i < at; i++) par->feedPin[i] = par->feedPin[i+1];
            else if(at < fromIdx)
                for(int i = fromIdx; i > at; i--) par->feedPin[i] = par->feedPin[i-1];
            par->feedPin[at] = moved;
            par->feedPin[at].row = toRow;
            snprintf(par->feedPin[at].formal, MAX_NAME_LEN, "%s", toFormal);
        }
        par->feedLegs = aN;
    }

    LdFeedPinsSync(ELEM_PARALLEL_SUBCKT, par);
    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// See circuit.h. Used by the canvas: gripping a leg member whose leg feeds a
// box pin = the "drag the feed wire" gesture (G6).
//-----------------------------------------------------------------------------
BOOL Circuit::FeedLegPinOf(ElemLeaf *legLeaf, ElemLeaf **boxOut, int *fromRowOut,
                           int *boxWhichOut)
{
    if(legLeaf == nullptr) return FALSEQ;
    for(int r = 0; r < _plc->numRungs; r++) {
        ElemSubcktParallel *par = nullptr;
        int leg = -1;
        if(!FindInnermostParallelLeg(_plc->rungs[r], legLeaf, &par, &leg))
            continue;
        if(par == nullptr || leg < 0 || leg >= par->count - 1)
            return FALSEQ;   // the box itself is the last member, not a leg
        ElemLeaf *box = nullptr;
        int boxWhich = 0;
        if(!IsParallelFeedMode(par, &box, &boxWhich)) return FALSEQ;
        const int row = FedPinRowAt(par, leg);
        if(row < 0) return FALSEQ;   // native fed pins only (ST_CALL: no rows)
        if(boxOut) *boxOut = box;
        if(fromRowOut) *fromRowOut = row;
        if(boxWhichOut) *boxWhichOut = boxWhich;
        return TRUEQ;
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// See circuit.h. 瑙嗗浘鐢細杩欎釜鏂瑰潡鐨勮繖鏉″紩鑴氳鏄笉鏄敱鏀矾鍠傜潃銆?//-----------------------------------------------------------------------------
BOOL Circuit::BoxPinIsFed(ElemLeaf *box, int row, const QString &formal)
{
    if(box == nullptr) return FALSEQ;
    int rung = -1, pWhich = 0, idx = -1, bwhich = 0;
    void *pAny = nullptr;
    if(!LocateLeaf(box, &rung, &pWhich, &pAny, &idx, &bwhich)) return FALSEQ;
    if(pWhich != ELEM_PARALLEL_SUBCKT) return FALSEQ;
    ElemSubcktParallel *par = static_cast<ElemSubcktParallel *>(pAny);
    ElemLeaf *feedBox = nullptr;
    if(!IsParallelFeedMode(par, &feedBox) || feedBox != box) return FALSEQ;
    return LdFeedPinIsFedIn(par, row, formal);
}

//-----------------------------------------------------------------------------
// 鍒犻櫎褰撳墠 Selected 涓€涓厓绱犮€傚師鏉ユ槸 DeleteSelectedFromProgram 鐨勫叏閮ㄥ唴瀹癸紝
// 妗嗛€夊鍒犺寰幆澶嶇敤锛屽師鏍锋娊鎴愯繖涓嚱鏁般€?//-----------------------------------------------------------------------------
void Circuit::DeleteOneSelected(void)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) return;
    int i = RungContainingSelected();
    if(i < 0) return;

    // 鍠傚吇鏀矾鐨勮Е鐐硅鍒狅紳璇ュ紩鑴氳繕鍘熸垚瀹炲弬锛圕trl+K 鐨勯€嗭級锛氭寕鍦ㄥ垹闄ゅ叆鍙ｄ竴澶勶紝
    // Del/鍓垏/鎷栧姩鎼锛堝叏閮界粡 DeleteSelectedFromProgram锛夐兘鑷姩璧板埌銆?    if(SelectedWhich == ELEM_CONTACTS) {
        ElemSubcktParallel *par = nullptr;
        int leg = -1;
        if(FindInnermostParallelLeg(_plc->rungs[i], Selected, &par, &leg)
           && LegEmptiesWithout(par, leg, Selected))
            UnfeedPinForRemovedLeg(par, leg);
    }

    if(_plc->rungs[i]->count == 1 &&
        _plc->rungs[i]->contents[0].which != ELEM_PARALLEL_SUBCKT)
    {
        _plc->rungs[i]->contents[0].which = ELEM_PLACEHOLDER;
        SelectedWhich = ELEM_PLACEHOLDER;
        Selected->selectedState = SELECTED_LEFT;
        WhatCanWeDoFromCursorAndTopology();
        return;
    }

    int gx, gy;
    if(!FindSelected(&gx, &gy)) {
        gx = 0;
        gy = 0;
    }

    if(DeleteSelectedFromSubckt(ELEM_SERIES_SUBCKT, _plc->rungs[i])) {
        while(CollapseUnnecessarySubckts(ELEM_SERIES_SUBCKT, _plc->rungs[i]))
            ;
        WhatCanWeDoFromCursorAndTopology();
        MoveCursorNear(gx, gy);
        return;
    }
}
//-----------------------------------------------------------------------------
// Free a circuit and all of its subcircuits. Calls self recursively to do
// so.
//-----------------------------------------------------------------------------
void Circuit::FreeCircuit(int which, void *any)
{
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            int i;
            for(i = 0; i < s->count; i++) {
                FreeCircuit(s->contents[i].which, s->contents[i].d.any);
            }
            UiPort::CheckFree(s);
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(int i = 0; i < p->count; i++) {
                FreeCircuit(p->contents[i].which, p->contents[i].d.any);
            }
            UiPort::CheckFree(p);
            break;
        }
        CASE_LEAF
            ForgetFromGrid(any);
            UiPort::CheckFree(any);
            break;

        default:
            oops();
            break;
    }
}

//-----------------------------------------------------------------------------
// Free the entire program.
//-----------------------------------------------------------------------------
void Circuit::FreeEntireProgram(void)
{
    ForgetEverything();   //Uncommented code

    int i;
    for(int i = 0; i < _plc->numRungs; i++) {
        FreeCircuit(ELEM_SERIES_SUBCKT, _plc->rungs[i]);
    }
    _plc->numRungs = 0;
    _plc->cycleTime = 10;
    _plc->mcuClock = 4000000;
    _plc->baudRate = 2400;
    _plc->io.count = 0;
    _plc->mcu = nullptr;
}
//-----------------------------------------------------------------------------
// Returns true if the given subcircuit contains the given leaf.
//-----------------------------------------------------------------------------
BOOL Circuit::ContainsElem(int which, void *any, ElemLeaf *seek)
{
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            int i;
            for(i = 0; i < s->count; i++) {
                if(ContainsElem(s->contents[i].which, s->contents[i].d.any,
                    seek))
                {
                    return TRUEQ;
                }
            }
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(int i = 0; i < p->count; i++) {
                if(ContainsElem(p->contents[i].which, p->contents[i].d.any, 
                    seek))
                {
                    return TRUEQ;
                }
            }
            break;
        }
        CASE_LEAF
            if(any == seek)
                return TRUEQ;
            break;

        default:
            oops();
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// Use ContainsElem to find the rung containing the cursor.
//-----------------------------------------------------------------------------
int Circuit::RungContainingSelected(void)
{
    int i;
    for(int i = 0; i < _plc->numRungs; i++) {
        if(ContainsElem(ELEM_SERIES_SUBCKT, _plc->rungs[i], Selected)) {
            return i;
        }
    }

    return -1;
}

//-----------------------------------------------------------------------------
// Delete the rung that contains the cursor (atRung<0) or the given rung.
//-----------------------------------------------------------------------------
void Circuit::DeleteSelectedRung(int atRung)
{
    if(_plc->numRungs == 1) {
        LdUtil::Error(Lang::Tr("Cannot delete rung; program must have at least one rung."));
        return;
    }

    int gx, gy;
    BOOL foundCursor;
    foundCursor = FindSelected(&gx, &gy);

    int i = atRung >= 0 ? atRung : RungContainingSelected();
    if(i < 0 || i >= _plc->numRungs) return;

    FreeCircuit(ELEM_SERIES_SUBCKT, _plc->rungs[i]);
    _plc->numRungs--;
    memmove(&_plc->rungs[i], &_plc->rungs[i+1],
        (_plc->numRungs - i)*sizeof(_plc->rungs[0]));

    // 鎸夋樉寮忎笅鏍囧垹闄ゆ椂涓嶅姩鍏夋爣锛氶偅涓?(gx,gy) 灞炰簬鏃х殑鏄剧ず鐭╅樀蹇収锛岃惤鐐逛細鍜?    // 鍒犻櫎鍚庣殑姊骇閿欎綅锛涗氦缁欎笅涓€娆＄粯鍒堕噸鏂板畾浣嶅厜鏍囧嵆鍙€?    if(atRung < 0 && foundCursor) MoveCursorNear(gx, gy);

    WhatCanWeDoFromCursorAndTopology();
}

//-----------------------------------------------------------------------------
// Allocate a new `empty' rung, with only a single relay coil at the end. All
// the UI code assumes that rungs always have a coil in them, so it would
// add a lot of nasty special cases to create rungs totally empty.
//-----------------------------------------------------------------------------
ElemSubcktSeries* Circuit::AllocEmptyRung(void)
{
    ElemSubcktSeries *s = AllocSubcktSeries();
    s->count = 1;
    s->contents[0].which = ELEM_PLACEHOLDER;
    ElemLeaf *l = AllocLeaf();
    s->contents[0].d.leaf = l;

    return s;
}

//-----------------------------------------------------------------------------
// Rung-level metadata: the section name shown in the rung header and the
// network comment line below it. Both live in the rung's series subcircuit,
// so inserting/deleting/moving/pasting a rung carries them along for free.
//-----------------------------------------------------------------------------
// 瀹氶暱缂撳啿鐨?UTF-8 钀藉簱锛歴trncpy 鍦ㄨ秴闀挎椂涓嶈ˉ '\0'锛岃繖閲岃嚜宸辨埅鏂?static void CopyMetaText(char *dst, size_t cap, const QString &src)
{
    QByteArray u = src.toUtf8();
    if(u.size() > static_cast<long long>(cap - 1)) {
        // 鎴柇鍦ㄨ繖閲屼粠鏉ヤ笉鏄?鐢ㄦ埛鍐欏お闀胯瀵硅瘽妗嗘尅浣?锛堝璇濇渚ф寜鍚屼竴涓婇檺闄愰暱锛夛紝
        // 鍙彲鑳芥槸鎵嬫敼/澶栭儴鐢熸垚鐨勫伐绋嬫枃浠躲€傝€屽悕瀛楀瓧娈佃鎴瓑浜庢倓鎮勬崲浜嗕竴涓彉閲忥紝
        // 鎵€浠ュ垽鑷村懡锛岃鏁存潯缂栬瘧澶辫触骞剁偣鍚嶏紝涓嶈鐣欎笅鐪嬩笉瑙佺殑宸紓銆?        LdUtil::Fatal("宸ョ▼鏂囦欢瀛楁杩囬暱锛堟渶澶?%d 瀛楄妭锛夛紝宸叉埅鏂細'%s'",
                      static_cast<int>(cap - 1), u.constData());
    }
    size_t n = qMin<size_t>(static_cast<size_t>(u.size()), cap - 1);
    memcpy(dst, u.constData(), n);
    dst[n] = '\0';
}

// 鏃х増 UiPort::HeapAllocQ 涓嶇悊 HEAP_ZERO_MEMORY锛屾柊寤虹▼搴忔鐨?name/comment
// 甯﹀爢鍨冨溇锛圖ebug 鍫嗗～ 0xCD锛夛紝淇濆瓨鏃剁粡 QString::fromUtf8 鍏ㄥ彉鎴?U+FFFD 鍐欒繘浜?// 宸ョ▼鏂囦欢銆傛暣涓叉浛鎹㈢鍙彲鑳芥槸杩欑鎹熷潖锛屽姞杞芥椂娓呮帀锛涚湡鍚嶅瓧閲屽伓澶逛竴涓?// U+FFFD 鐨勬鐜囧彲浠ュ拷鐣ワ紝涓嶅姩瀹冦€?static void SanitizeCorruptMetaText(char *s)
{
    if(s[0] == '\0') return;
    QString t = QString::fromUtf8(s);
    for(const QChar c : t) {
        if(c.unicode() != QChar::ReplacementCharacter) return;
    }
    s[0] = '\0';
}

const char *Circuit::RungMeta(int i, bool name) const
{
    static const char EMPTY[] = "";
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return EMPTY;
    return name ? _plc->rungs[i]->name : _plc->rungs[i]->comment;
}

bool Circuit::IsRungCollapsed(int i) const
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return false;
    return _plc->rungs[i]->collapsed;
}

bool Circuit::IsRungCommentShown(int i) const
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return false;
    return _plc->rungs[i]->commentShown;
}

void Circuit::SetRungName(int i, const char *text)
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return;
    strncpy(_plc->rungs[i]->name, text ? text : "", MAX_NAME_LEN - 1);
    _plc->rungs[i]->name[MAX_NAME_LEN - 1] = '\0';
}

void Circuit::SetRungComment(int i, const char *text)
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return;
    ElemSubcktSeries *s = _plc->rungs[i];
    strncpy(s->comment, text ? text : "", MAX_COMMENT_LEN - 1);
    s->comment[MAX_COMMENT_LEN - 1] = '\0';
    // 涓€鏃﹀啓浜嗗唴瀹瑰氨鑷姩闇插嚭娉ㄩ噴琛岋紱娓呯┖鍒欐敹鍥?    s->commentShown = s->comment[0] != '\0';
}

void Circuit::ToggleRungCollapsed(int i)
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return;
    _plc->rungs[i]->collapsed = !_plc->rungs[i]->collapsed;
}

void Circuit::SetAllRungsCollapsed(bool yes)
{
    for(int i = 0; i < _plc->numRungs; i++) {
        if(_plc->rungs[i]) _plc->rungs[i]->collapsed = yes;
    }
}

void Circuit::ToggleRungCommentShown(int i)
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return;
    ElemSubcktSeries *s = _plc->rungs[i];
    if(!s->commentShown && !s->comment[0]) {
        // 杩樻病鏈夋敞閲婏細杩欎竴鍑荤浉褰撲簬"寮€濮嬪啓娉ㄩ噴"锛屽厛鍗犱綇鏄剧ず浣嶈缁樺埗灞傝捣缂栬緫妗?        s->commentShown = true;
        return;
    }
    s->commentShown = !s->commentShown;
}

bool Circuit::IsRungDisabled(int i) const
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return false;
    return _plc->rungs[i]->disabled;
}

void Circuit::ToggleRungDisabled(int i)
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return;
    _plc->rungs[i]->disabled = !_plc->rungs[i]->disabled;
}

//-----------------------------------------------------------------------------
// Insert a rung after the given rung (or the one holding the cursor).
//-----------------------------------------------------------------------------
void Circuit::InsertRung(BOOL afterCursor, int atRung)
{
    if(_plc->numRungs >= (MAX_RUNGS - 1)) {
        // 甯︿笂"褰撳墠/涓婇檺"涓や釜鏁板瓧锛氬彧璇?"Too many rungs!" 鐢ㄦ埛涓嶇煡閬撹繕宸嚑绾ф墠鑳?        // 鍒板簳锛屼篃涓嶇煡閬撴槸涓嶆槸鏂囦欢鍧忎簡銆備笂闄愭槸缁撴瀯涓婇檺锛坮ungs[] 鐨勫閲忥級銆?        LdUtil::Error(Lang::Tr("缃戠粶鏁板凡杈句笂闄愶紙褰撳墠 %d锛屼笂闄?%d锛夛紝鏃犳硶鍐嶆彃鍏ャ€?),
                      _plc->numRungs, MAX_RUNGS - 1);
        return;
    }

    int i = atRung >= 0 ? atRung : RungContainingSelected();
    if(i < 0) return;

    if(afterCursor) i++;
    memmove(&_plc->rungs[i+1], &_plc->rungs[i],
        (_plc->numRungs - i)*sizeof(_plc->rungs[0]));
    _plc->rungs[i] = AllocEmptyRung();
    (_plc->numRungs)++;

    WhatCanWeDoFromCursorAndTopology();
}

//-----------------------------------------------------------------------------
// 宸︿晶鏍?鏂扮綉缁?钀界偣锛圕ODESYS 寮忥級锛氬湪 beforeRung 鍒嗙晫澶勬彃鍏ヤ竴涓柊缃戠粶锛屽苟鎶?// 褰撳墠閫変腑鍏冧欢鎼紙copy=FALSEQ锛?澶嶅埗锛坈opy=TRUEQ锛夎繘鍘汇€備笉璧?MoveCursorNear/
// PasteElement 鈥斺€?閭ｄ袱浠堕兘缁忔樉绀虹煩闃靛畾浣嶏紝鑰岀煩闃垫槸缁樺埗鏈熼噸寤虹殑锛孖nsertRung 涔嬪悗
// 鏂扮綉缁滅殑鏍煎瓙杩樻病鐧昏锛岃惤鏍间細閿欍€傜洿鎺ラ《鏇?AllocEmptyRung 鐨勫崰浣嶇鍗冲彲锛涜浇鑽?// 浠嶈蛋搴忓垪鍖栤啋鍙嶅簭鍒楀寲锛堜笌鏃㈡湁绉诲姩/澶嶅埗鍚屼竴鏉¤矾锛岄噸鍚嶉伩璁╁澶嶅埗鐢熸晥锛夈€?//-----------------------------------------------------------------------------
BOOL Circuit::MoveSelectedLeafToNewRung(int beforeRung, BOOL copy)
{
    if(Selected == nullptr || Selected->selectedState == SELECTED_NONE) return FALSEQ;
    if(beforeRung < 0 || beforeRung > _plc->numRungs) return FALSEQ;
    if(_plc->numRungs >= (MAX_RUNGS - 1)) return FALSEQ;   // 涓?InsertRung 鍚屽彛寰?
    // 鍏堟妸杞借嵎澶囧ソ锛堝弽搴忓垪鍖栧け璐ュ氨褰撴病鍔ㄨ繃锛涘厛鍒犳簮鍐嶅け璐ュ氨娌℃硶鑷剤浜嗭級
    SaveElemToBuffer(_selectBuffer, SelectedWhich, Selected, 0);
    void *any = nullptr;
    if(!LoadLeafFromBuffer(_selectBuffer, &any) || any == nullptr) return FALSEQ;
    ElemLeaf *leaf = static_cast<ElemLeaf *>(any);
    const int watch = _selectBuffer["Type"].toInt();
    RenameConflictingNames(watch, leaf);   // 澶嶅埗鏃朵笌鐩爣绋嬪簭閲嶅悕灏辨敼鍙?
    if(copy == FALSEQ) DeleteSelectedFromProgram();

    InsertRung(FALSEQ, beforeRung);        // atRung=beforeRung锛氭柊缃戠粶钀藉湪璇ュ垎鐣屽
    ElemSubcktSeries *nr = _plc->rungs[beforeRung];
    // 鏂扮綉缁滃氨鏄?AllocEmptyRung()锛漿count=1, contents[0]=鍗犱綅绗锛氬氨鍦伴《鏇垮畠
    ElemLeaf *ph = nr->contents[0].d.leaf;
    if(ph != nullptr) {
        ForgetFromGrid(ph);
        UiPort::CheckFree(ph);
    }
    nr->contents[0].which = watch;
    nr->contents[0].d.any = leaf;
    Selected = leaf;
    SelectedWhich = watch;
    leaf->selectedState = SELECTED_LEFT;
    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// Swap the row containing the selected element with the one under it, or do
// nothing if the rung is the last in the program.
//-----------------------------------------------------------------------------
void Circuit::PushRungDown(void)
{
    int i = RungContainingSelected();
    // i<0 = 褰撳墠娌℃湁閫変腑鍏冪礌锛圧ungContainingSelected 鏃犲懡涓繑鍥?-1锛夛細鏃у疄鐜板彧
    // 鎸?宸叉槸鏈€鍚庝竴涓?锛宨<0 鏃剁収鏍峰啓 _plc->rungs[-1]锛屽爢瓒婄晫銆?    if(i < 0 || i == (_plc->numRungs-1)) return;

    ElemSubcktSeries *temp = _plc->rungs[i];
    _plc->rungs[i] = _plc->rungs[i+1];
    _plc->rungs[i+1] = temp;

    WhatCanWeDoFromCursorAndTopology();
    ScrollSelectedIntoViewAfterNext();
}

//-----------------------------------------------------------------------------
// Swap the row containing the selected element with the one above it, or do
// nothing if the rung is the last in the program.
//-----------------------------------------------------------------------------
void Circuit::PushRungUp(void)
{
    int i = RungContainingSelected();
    // i<0锛堟棤閫変腑锛変笌 i==0锛堝凡鍦ㄦ渶鍓嶏級閮戒笉寰楀啀寰€涓婃崲 鈥斺€?鏃у疄鐜板彧鎸″悗鑰咃紝
    // 鏃犻€変腑鏃朵細璇?鍐?rungs[-1]銆乺ungs[-2]銆?    if(i <= 0) return;

    ElemSubcktSeries *temp = _plc->rungs[i];
    _plc->rungs[i] = _plc->rungs[i-1];
    _plc->rungs[i-1] = temp;

    WhatCanWeDoFromCursorAndTopology();
    ScrollSelectedIntoViewAfterNext();
}

//-----------------------------------------------------------------------------
// Drag-rung reorder (G3): move rung `from` to the boundary `before`
// (0..numRungs). Boundary semantics: `before` is the m-th gap of the
// ORIGINAL list, so dropping on either of the rung's own boundaries
// (before == from or from+1) is a no-op. Rungs are just pointers in the
// program array -- Selected (a leaf somewhere inside them) stays valid.
//-----------------------------------------------------------------------------
BOOL Circuit::MoveRungTo(int from, int before)
{
    if(_plc == nullptr) return FALSEQ;
    if(from < 0 || from >= _plc->numRungs) return FALSEQ;
    if(before < 0 || before > _plc->numRungs) return FALSEQ;
    if(before == from || before == from + 1) return FALSEQ;

    ElemSubcktSeries *moving = _plc->rungs[from];
    if(before > from) {
        // Moving down: rungs (from+1 .. before-1) shift up by one, the moved
        // rung lands at before-1 (boundaries past the source lose one slot).
        for(int i = from; i < before - 1; i++)
            _plc->rungs[i] = _plc->rungs[i+1];
        _plc->rungs[before - 1] = moving;
    } else {
        // Moving up: rungs (before .. from-1) shift down by one.
        for(int i = from; i > before; i--)
            _plc->rungs[i] = _plc->rungs[i-1];
        _plc->rungs[before] = moving;
    }

    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// Start a new project. Give them one rung, with a coil (that they can
// never delete) and nothing else.
//-----------------------------------------------------------------------------
void Circuit::NewProgram(void)
{
    UndoFlush();
    FreeEntireProgram();
    _comments = QJsonObject();   // 鏂板缓 = 绌烘弿杩拌〃锛屽埆鎶婁笂涓€浠藉伐绋嬬殑甯﹁繃鏉?    
    _plc->numRungs = 1;
    _plc->rungs[0] = AllocEmptyRung();
}

//-----------------------------------------------------------------------------
// Worker for ItemIsLastInCircuit. Basically we look for seek in the given
// circuit, trying to see whether it occupies the last position in a series
// subcircuit (which may be in a parallel subcircuit that is in the last
// position of a series subcircuit that may be in a parallel subcircuit that
// etc.)
//-----------------------------------------------------------------------------
void Circuit::LastInCircuit(int which, void *any, ElemLeaf *seek,
    BOOL *found, BOOL *andItemAfter)
{
    switch(which) {
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(int i = 0; i < p->count; i++) {
                LastInCircuit(p->contents[i].which, p->contents[i].d.any, seek,
                    found, andItemAfter);
                if(*found) return;
            }
            break;
        }
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            LastInCircuit(s->contents[s->count-1].which,
                s->contents[s->count-1].d.any, seek, found, andItemAfter);
            break;
        }
        default:
            if(*found) *andItemAfter = TRUEQ;
            if(any == seek) *found = TRUEQ;
            break;
    }
}

//-----------------------------------------------------------------------------
// Is an item the last one in the circuit (i.e. does one of its terminals go
// to the rightmost bus bar)? We need to know this because that is the only
// circumstance in which it is okay to insert a coil, RES, etc. after
// something
//-----------------------------------------------------------------------------
BOOL Circuit::ItemIsLastInCircuit(ElemLeaf *item)
{
    int i = RungContainingSelected();
    if(i < 0) return FALSEQ;

    BOOL found = FALSEQ;
    BOOL andItemAfter = FALSEQ;

    LastInCircuit(ELEM_SERIES_SUBCKT, _plc->rungs[i], item, &found,
        &andItemAfter);

    if(found) return !andItemAfter;
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// Returns TRUEQ if the subcircuit contains any of the given instruction
// types (ELEM_....), else FALSEQ.
//-----------------------------------------------------------------------------
BOOL Circuit::ContainsWhich(int which, void *any, int seek1, int seek2, int seek3)
{
    switch(which) {
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(i = 0; i < p->count; i++) {
                if(ContainsWhich(p->contents[i].which, p->contents[i].d.any,
                    seek1, seek2, seek3))
                {
                    return TRUEQ;
                }
            }
            break;
        }
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            int i;
            for(int i = 0; i < s->count; i++) {
                if(ContainsWhich(s->contents[i].which, s->contents[i].d.any,
                    seek1, seek2, seek3))
                {
                    return TRUEQ;
                }
            }
            break;
        }
        default:
            if(which == seek1 || which == seek2 || which == seek3) {
                return TRUEQ;
            }
            break;
    }
    return FALSEQ;
}
void * Circuit::DeepCopy(int which, void *any)
{
    switch(which) {
        CASE_LEAF {
            ElemLeaf *l = AllocLeaf();
            memcpy(l, any, sizeof(*l));
            l->selectedState = SELECTED_NONE;
            return l;
        }
        case ELEM_SERIES_SUBCKT: {
            int i;
            ElemSubcktSeries *n = AllocSubcktSeries();
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            n->count = s->count;
            // 姊骇鍏冩暟鎹紙绋嬪簭娈靛悕绉?缃戠粶娉ㄩ噴/鎶樺彔鎬侊級涔熻璺熺潃璧帮紝鍚﹀垯 undo
            // 涓€娆℃敼鍚嶅氨鎶婂悕瀛椾涪浜?            memcpy(n->name, s->name, sizeof(n->name));
            memcpy(n->comment, s->comment, sizeof(n->comment));
            n->collapsed = s->collapsed;
            n->commentShown = s->commentShown;
            // 绂佺敤鎬佸繀椤讳竴璧峰揩鐓с€侫llocSubcktSeries -> CheckMalloc ->
            // HeapAllocQ(HEAP_ZERO_MEMORY) 浼?memset 褰掗浂锛堣 linuxLD.cpp锛夛紝
            // 婕忔嫹杩欎竴椤?鈫?蹇収閲?disabled 鎭掍负 false 鈫?鐢ㄦ埛銆岀鐢ㄦ煇缃戠粶 鈫?            // 鏀瑰埆澶?鈫?Ctrl+Z銆嶅悗琚殧绂荤殑缃戠粶闈欓粯澶嶆椿骞堕噸鏂板弬涓庣紪璇?            // 锛圙enerateIntermediateCode 鐨?disabled 璺宠繃闅忎箣澶辨晥锛夈€?            n->disabled = s->disabled;
            // 涔︾/鏂偣鍚屼笂锛氬揩鐓ч噷涓簡鐨勮瘽锛寀ndo 涓€娆′功绛?鏂偣灏遍潤榛樻秷澶?            n->bookmark = s->bookmark;
            n->breakpoint = s->breakpoint;
            for(i = 0; i < s->count; i++) {
                n->contents[i].which = s->contents[i].which;
                n->contents[i].d.any = DeepCopy(s->contents[i].which,
                    s->contents[i].d.any);
            }
            return n;
        }
        case ELEM_PARALLEL_SUBCKT: {
            int i;
            ElemSubcktParallel *n = AllocSubcktParallel();
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            n->count = p->count;
            // P5b B1锛氬杺鍏荤粨鏋勮窡鐫€鍓湰璧帮紙鎾ら攢/澶嶅埗绮樿创鐨勫揩鐓ц鑷唇锛?            n->feedLegs = p->feedLegs;
            for(int i = 0; i < p->feedLegs && i < LD_FEED_MAX_LEGS; i++)
                n->feedPin[i] = p->feedPin[i];
            for(int i = 0; i < p->count; i++) {
                n->contents[i].which = p->contents[i].which;
                n->contents[i].d.any = DeepCopy(p->contents[i].which,
                    p->contents[i].d.any);
            }
            return n;
        }
        default:
            oops();
            break;
    }
}
void Circuit::EmptyProgramStack(ProgramStack *ps)
{
    while(ps->count > 0) {
        int a = (ps->write - 1);
        if(a < 0) a += MAX_LEVELS_UNDO;
        ps->write = a;
        (ps->count)--;

        int i;
        for(int i = 0; i < ps->prog[ps->write].numRungs; i++) {
            FreeCircuit(ELEM_SERIES_SUBCKT, ps->prog[ps->write].rungs[i]);
        }
    }
}
void Circuit::PushProgramStack(ProgramStack *ps, BOOL deepCopy)
{
    if(ps->count == MAX_LEVELS_UNDO) {
        int i;
        for(i = 0; i < ps->prog[ps->write].numRungs; i++) {
            FreeCircuit(ELEM_SERIES_SUBCKT,
                ps->prog[ps->write].rungs[i]);
        }
    } else {
        (ps->count)++;
    }

    memcpy(&(ps->prog[ps->write]), _plc , sizeof(*_plc));
    if(deepCopy) {
        int i;
        for(int i = 0; i < _plc->numRungs; i++) {
            ps->prog[ps->write].rungs[i] =
                static_cast<ElemSubcktSeries *>(DeepCopy(ELEM_SERIES_SUBCKT, _plc->rungs[i]));
        }
    }

    int gx, gy;
    if(FindSelected(&gx, &gy)) {
        ps->cursor[ps->write].gx = gx;
        ps->cursor[ps->write].gy = gy;
    } else {
        ps->cursor[ps->write].gx = -1;
        ps->cursor[ps->write].gy = -1;
    }

    int a = (ps->write + 1);
    if(a >= MAX_LEVELS_UNDO) a -= MAX_LEVELS_UNDO;
    ps->write = a;
}
void Circuit::PopProgramStack(ProgramStack *ps)
{
    int a = (ps->write - 1);
    if(a < 0) a += MAX_LEVELS_UNDO;
    ps->write = a;
    (ps->count)--;

    memcpy(_plc, &ps->prog[ps->write], sizeof(*_plc));

    SelectedGxAfterNext(ps->cursor[ps->write].gx,ps->cursor[ps->write].gy);
}
//-----------------------------------------------------------------------------
// Push a copy of the PLC program onto the undo history, replacing (and
// freeing) the oldest one if necessary.
//-----------------------------------------------------------------------------
void Circuit::UndoRemember(void)
{
    // can't redo after modifying the program
    EmptyProgramStack(&(_undo.redo));
    PushProgramStack(&(_undo.undo), TRUEQ);
    UndoEnabled(TRUEQ, FALSEQ,FALSEQ);
}

//-----------------------------------------------------------------------------
// Pop the undo history one level, or do nothing if we're out of levels of
// undo. This means that we push the current program on the redo stack, and
// pop the undo stack onto the current program.
//-----------------------------------------------------------------------------
void Circuit::UndoUndo(void)
{
    if(_undo.undo.count <= 0) return;

    ForgetEverything();

    PushProgramStack(&(_undo.redo), FALSEQ);
    PopProgramStack(&(_undo.undo));
    if(CanUndo() > 0) {
        UndoEnabled(TRUEQ, TRUEQ, TRUEQ);
    } else {
        UndoEnabled(FALSEQ, TRUEQ,TRUEQ);
    }
}

//-----------------------------------------------------------------------------
// Redo an undone operation. Push the current program onto the undo stack,
// and pop the redo stack into the current program.
//-----------------------------------------------------------------------------
void Circuit::UndoRedo(void)
{
    if(_undo.redo.count <= 0) return;

    ForgetEverything();

    PushProgramStack(&(_undo.undo), FALSEQ);
    PopProgramStack(&(_undo.redo));
    if(CanRedo() > 0) {
        UndoEnabled(TRUEQ, TRUEQ ,TRUEQ);
    } else {
        UndoEnabled(TRUEQ, FALSEQ,TRUEQ);
    }
}

//-----------------------------------------------------------------------------
// Empty out our undo history entirely, as when loading a new file.
//-----------------------------------------------------------------------------
void Circuit::UndoFlush(void)
{
    EmptyProgramStack(&(_undo.undo));
    EmptyProgramStack(&(_undo.redo));
    UndoEnabled(FALSEQ, FALSEQ ,FALSEQ);
}

//-----------------------------------------------------------------------------
// Is it possible to undo some operation? The display code needs to do that,
// due to an ugly hack for handling too-long lines; the only thing that
// notices that easily is the display code, which will respond by undoing
// the last operation, presumably the one that added the long line.
//-----------------------------------------------------------------------------
BOOL Circuit::CanUndo(void)
{
    return (_undo.undo.count > 0);
}
BOOL Circuit::CanRedo(void)
{
    return (_undo.redo.count > 0);
}
Circuit::Circuit(PlcProgram* plc):
    _plc(plc)
{
    ResetColPhys();
}

//-----------------------------------------------------------------------------
// 鍙彉鍒楀锛氶€昏緫鍒?鈫?鐗╃悊瀛楃璧风偣锛堣 circuit.h ColPhys 鐨勮鏄庯級
//-----------------------------------------------------------------------------
void Circuit::ResetColPhys()
{
    for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++)
        for(int i = 0; i <= DISPLAY_MATRIX_X_SIZE; i++)
            ColPhys[j][i] = i*LdmPosWidth();
}

void Circuit::SetColPhysRows(int gyBegin, int gyEnd, const int *cols)
{
    if(cols == nullptr) return;
    if(gyBegin < 0) gyBegin = 0;
    if(gyEnd > DISPLAY_MATRIX_Y_SIZE) gyEnd = DISPLAY_MATRIX_Y_SIZE;
    for(int j = gyBegin; j < gyEnd; j++)
        for(int i = 0; i <= DISPLAY_MATRIX_X_SIZE; i++)
            ColPhys[j][i] = cols[i];
}

int Circuit::ColPhysChar(int gx, int gy) const
{
    if(gy < 0 || gy >= DISPLAY_MATRIX_Y_SIZE) return gx*LdmPosWidth();
    if(gx < 0) return gx*LdmPosWidth();
    if(gx > DISPLAY_MATRIX_X_SIZE)   // 琛ㄥ锛氭部鐢ㄦ湯椤圭殑鍋忕Щ缁х画鎸夋暣鏍煎鎺?        return ColPhys[gy][DISPLAY_MATRIX_X_SIZE]
               + (gx - DISPLAY_MATRIX_X_SIZE)*LdmPosWidth();
    return ColPhys[gy][gx];
}

int Circuit::CellLeftPx(int gx, int gy) const
{
    return LdmXPadding() + ColPhysChar(gx, gy)*LdmFontWidth();
}

int Circuit::CellWidthPx(int gx, int gy) const
{
    return (ColPhysChar(gx + 1, gy) - ColPhysChar(gx, gy))*LdmFontWidth();
}

int Circuit::GxAtPx(int x, int gy) const
{
    const int d = x - LdmXPadding();
    // 宸﹁竟璺濆唴娌跨敤鍘熷厛鐨?鍚戦浂鎴柇"锛?x-LdmXPadding())/(LdmPosWidth()*LdmFontWidth())锛夛細
    // 姣嶇嚎涓庣綉鏍间箣闂撮偅涓€灏忔浠嶇畻 gx=0锛岃皟鐢ㄦ柟锛堣惤鐐瑰垽瀹氾級渚濊禆杩欎釜鍙ｅ緞
    if(d < 0) return d/(LdmPosWidth()*LdmFontWidth());
    const int c = d/LdmFontWidth();
    if(gy < 0 || gy >= DISPLAY_MATRIX_Y_SIZE) return c/LdmPosWidth();
    // 鏈€澶х殑 g 浣?ColPhys[g] <= c锛堣〃鍐呯嚎鎬ф壘锛?3 椤癸級
    int g = 0;
    while(g < DISPLAY_MATRIX_X_SIZE && ColPhys[gy][g + 1] <= c) g++;
    if(g == DISPLAY_MATRIX_X_SIZE) {
        // 瓒婅繃琛ㄥ熬锛氭部鏈」鍋忕Щ鎸夋暣鏍煎鎺?        g += (c - ColPhys[gy][DISPLAY_MATRIX_X_SIZE])/LdmPosWidth();
    }
    return g;
}
//-----------------------------------------------------------------------------
// Find the address in the DisplayMatrix of the selected leaf element. Set
// *gx and *gy if we succeed and return TRUE, else return FALSEQ.
//-----------------------------------------------------------------------------
BOOL Circuit::FindSelected(int *gx, int *gy)
{
    if(!Selected) return FALSEQ;

    int i, j;
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
            if(DisplayMatrix[i][j] == Selected) {
                // i+1 蹇呴』澶瑰湪琛ㄥ鍐咃細鍘熸潵鐩存帴璇伙紝閫変腑鍏冧欢姝ｅソ钀藉湪鏈€鍚庝竴鍒楁椂浼?                // 璇诲埌琛ㄥ锛岃€岃〃澶栭偅涓?0/閭绘帴鎴愬憳"鑻ユ伆濂界瓑浜?Selected锛宨 杩樹細涓€璺?                // 鍔犱笅鍘?鈥斺€?瓒婄晫璇昏秺娣便€?                while(i + 1 < DISPLAY_MATRIX_X_SIZE &&
                      DisplayMatrix[i+1][j] == Selected) {
                    i++;
                }
                *gx = i;
                *gy = j;
                return TRUEQ;
            }
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// Select the item in DisplayMatrix at (gx, gy), and then update everything
// to reflect that. In particular change the enabled state of the menus so
// that those items that do not apply are grayed, and scroll the element in
// to view.
//-----------------------------------------------------------------------------
void Circuit::SelectElement(int gx, int gy, int state)
{
    if(gx < 0 || gy < 0) {
        if(!FindSelected(&gx, &gy)) {
            return;
        }
    }
    // 钀藉湪鏄剧ず琛ㄤ箣澶栵紙瀹芥绾?缂╁皬瑙嗗浘鏃剁偣鍦?32 鍒楀彸杈癸級锛氶偅閲屾病鏈夊厓浠讹紝
    // 鐩存帴璇?DisplayMatrix[gx][gy] 浼氭妸琛ㄥ鍐呭瓨褰?ElemLeaf 鎸囬拡浣裤€?    if(gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE) return;

    // 娈嬫牸闃插穿锛氬叏閲忛噸寤?ForgetFromGrid 鏇剧暀涓?which 宸茬櫥璁般€乴eaf 宸茬┖"鐨勬牸
    // 锛堝竷灞€鏀剁缉鍚庢棫鏍间笉鍐嶈鐧昏锛夈€傛妸 Selected 鎹㈡垚 nullptr 浼氬湪涓嬮潰绗竴琛?    // 灏辫В寮曠敤宕╂簝 鈥斺€?杩欑鏍煎瓙褰撲綔"娌℃湁鍏冧欢"锛岄€変腑鍘熷湴淇濈暀銆傦紙濉厖鍣ㄦ牸涓嶆尅锛?    // 鐐圭┖鐧介€変腑 DisplayMatrixFiller 鏄棦鏈夎涔夛紝瑙?MoveCursorMouseClick銆傦級
    if(DisplayMatrix[gx][gy] == nullptr) return;

    // 鍗曢€夎惤鍦帮細涓婁竴娆＄殑妗嗛€夋暣浣撹浣嶏紙victim 鐘舵€佽繕鍘燂紱鏃т富閫変腑涓嬮潰涔熸崲鎺夛級
    if(!MultiSel.empty()) ClearMultiSelection();

    if(Selected) Selected->selectedState = SELECTED_NONE;

    Selected = DisplayMatrix[gx][gy];
    SelectedWhich = DisplayMatrixWhich[gx][gy];

    if(SelectedWhich == ELEM_PLACEHOLDER) {
        state = SELECTED_LEFT;
    }

    Selected->selectedState = state;

    WhatCanWeDoFromCursorAndTopology();
}

//-----------------------------------------------------------------------------
// 妗嗛€夊閫夛細hits 鎸夋樉绀虹煩闃垫壂鎻忛『搴忥紙宸︹啋鍙炽€佷笂鈫掍笅锛夛紝绗竴涓垚涓轰富閫変腑锛?// 鍏朵綑骞跺叆 MultiSel銆傜┖琛紳绌烘钀藉湴锛氬彧娓呭閫夛紝涓婚€変腑/鍏夋爣鍘熷湴淇濈暀銆?//-----------------------------------------------------------------------------
void Circuit::SetBoxSelection(const std::vector<BoxSelItem> &hits)
{
    if(hits.empty()) {
        if(!MultiSel.empty()) ClearMultiSelection();
        return;
    }

    SelectElement(hits[0].gx, hits[0].gy, SELECTED_LEFT);

    MultiSel.clear();
    for(size_t k = 1; k < hits.size(); k++) {
        if(!hits[k].leaf || hits[k].leaf == Selected) continue;
        MultiSel[hits[k].leaf] = hits[k].which;
        hits[k].leaf->selectedState = SELECTED_LEFT;
    }
}

BOOL Circuit::IsMultiSelected(const ElemLeaf *leaf) const
{
    return (leaf && MultiSel.find(const_cast<ElemLeaf *>(leaf)) != MultiSel.end())
               ? TRUEQ : FALSEQ;
}

//-----------------------------------------------------------------------------
// 娓呯┖澶氶€夐泦锛屽苟鎶?victim 鐨勯€変腑鐘舵€佽繕鍘燂紙涓婚€変腑涓嶅姩鈥斺€斿畠鏈夎嚜宸辩殑鐘舵€侊級銆?// 鍙湪鍙跺瓙浠嶇劧瀛樻椿鏃惰皟鐢紙鐭╅樀鏈夋晥鏈熷唴锛夛紱閲婃斁璺緞璧?ForgetFromGrid 鐨勫崟鏉℃摝闄ゃ€?//-----------------------------------------------------------------------------
void Circuit::ClearMultiSelection(void)
{
    for(const auto &kv : MultiSel) {
        if(kv.first && kv.first != Selected &&
            kv.first->selectedState == SELECTED_LEFT)
        {
            kv.first->selectedState = SELECTED_NONE;
        }
    }
    MultiSel.clear();
}

//-----------------------------------------------------------------------------
// Must be called every time the cursor moves or the cursor stays the same
// but the circuit topology changes under it. Determines what we are allowed
// to do: where coils can be added, etc.
//-----------------------------------------------------------------------------
void Circuit::WhatCanWeDoFromCursorAndTopology(void)
{
    BOOL canNegate = FALSEQ, canNormal = FALSEQ;
    BOOL canRising = FALSEQ, canFalling = FALSEQ;
    BOOL canResetOnly = FALSEQ, canSetOnly = FALSEQ;
    BOOL canPushUp = TRUEQ, canPushDown = TRUEQ;

    BOOL canDelete = TRUEQ;

    int i = RungContainingSelected();
    if(i >= 0) {
        if(i == 0) canPushUp = FALSEQ;
        if(i == (_plc->numRungs-1)) canPushDown = FALSEQ;

        if(_plc->rungs[i]->count == 1 &&
            _plc->rungs[i]->contents[0].which == ELEM_PLACEHOLDER)
        {
            canDelete = FALSEQ;
        }
    } else {
        // 鏃犻€変腑锛氫笂/涓嬬Щ娌℃湁鐩爣銆傛棫瀹炵幇璁╀袱涓爣蹇椾繚鎸?TRUEQ锛堣彍鍗曞彲鐢ㄣ€?        // Shift+鈫?鈫?鍙Е鍙戯級锛岀偣涓嬪幓灏辨槸 rungs[-1] 瓒婄晫鍐?鈥斺€?杩欓噷鏄惧紡缃亣锛?        // 涓?PushRungUp/Down 閲岀殑 i<0 瀹堝崼涓€骞舵妸杩欐潯璺皝姝汇€?        canPushUp = FALSEQ;
        canPushDown = FALSEQ;
    }

    CanInsertEnd = FALSEQ;
    CanInsertOther = TRUEQ;

    if(Selected &&
        (SelectedWhich == ELEM_COIL ||
         SelectedWhich == ELEM_RES ||
         SelectedWhich == ELEM_RS ||
         SelectedWhich == ELEM_JMP ||
         SelectedWhich == ELEM_LBL ||
         SelectedWhich == ELEM_RET ||
         SelectedWhich == ELEM_ADD ||
         SelectedWhich == ELEM_SUB ||
         SelectedWhich == ELEM_MUL ||
         SelectedWhich == ELEM_DIV ||
         SelectedWhich == ELEM_AND ||
         SelectedWhich == ELEM_OR ||
         SelectedWhich == ELEM_XOR ||
         SelectedWhich == ELEM_NOT ||
         SelectedWhich == ELEM_SHL ||
         SelectedWhich == ELEM_ROL ||
         SelectedWhich == ELEM_ROR ||
         SelectedWhich == ELEM_SHR ||
         SelectedWhich == ELEM_MOD ||
         SelectedWhich == ELEM_NEG ||
         SelectedWhich == ELEM_CTC ||
         SelectedWhich == ELEM_SHIFT_REGISTER ||
         SelectedWhich == ELEM_LOOK_UP_TABLE ||
         SelectedWhich == ELEM_MOVE))
    {
        if(SelectedWhich == ELEM_COIL) {
            canNegate = TRUEQ;
            canNormal = TRUEQ;
            canResetOnly = TRUEQ;
            canSetOnly = TRUEQ;
        }

        if(Selected->selectedState == SELECTED_ABOVE ||
           Selected->selectedState == SELECTED_BELOW)
        {
            CanInsertEnd = TRUEQ;
            CanInsertOther = FALSEQ;
        } else if(Selected->selectedState == SELECTED_RIGHT) {
            // CODESYS 寮忓姛鑳藉潡**涓叉帴**锛氬甫 EN 杈撳叆 + ENO 杈撳嚭鐨勬柟鍧楀湪妗嗗悗杩樿兘鍐嶆帴
            // 涓€涓厓浠?鈥斺€?"澶氭涓叉垚涓€鏉￠摼"銆備互鍓嶈繖涓€鏁寸粍锛堝惈绾垮湀/JMP/LBL/RET锛夐兘琚?            // 褰撴垚姊骇鏈锛氶€変腑鍚庡彸鍚戣惤鐐逛袱涓椄闂ㄥ叏鍏筹紝妗嗗悗鍐嶆彃涓嶈繘鍏冧欢锛屼竴鏉℃绾?            // 鍙兘鏈変竴涓姛鑳藉潡锛圠Dmicro 鍘熺敓闄愬埗锛屼笉鏄洖褰掞級銆?            //
            // 鏈垎鏀彧瑕嗙洊涓婇潰鍒楀嚭鐨勭被鍨嬶紱姣旇緝鏃?RANGE/ST_CALL/瀹氭椂鍣?璁℃暟鍣?浼烘湇
            // 璧颁笉鍒拌繖閲岋紝瀹冧滑榛樿 CanInsertOther = TRUEQ銆?*鏈潵灏辫兘涓叉帴**銆?            // 鍙斁寮€**妗嗕綋鎶婅兘閲忎紶涓嬪幓鐨勬柟鍧?*鈥斺€旀湁 ENO 寮曡剼鐨勬暟瀛?浼犻€?閫昏緫鏃忥紝
            // 浠ュ強 Q 甯﹀嚭鑳介噺鐨?RS锛堣涓嬮潰鐨?boxWithEno / boxCarriesPower锛夛紱
            // 涓嶅姩鐪熸鐨?鏈鍏冧欢"锛?            //   路 ELEM_COIL锛氱嚎鍦堟槸浼犵粺姊骇缁堢粨绗︼紙涓€绾т竴涓緭鍑烘槸 LD 鎯緥锛夛紝缁存寔锛?            //   路 ELEM_JMP/ELEM_LBL/ELEM_RET锛氬叾鍚庢彃鍏冧欢鏄浠ｇ爜锛岀淮鎸併€?            // 鎷撴墤灞傜殑鎻掑叆鏈哄埗鏈氨鏀寔"寰€绯诲垪瀛愮數璺殑 i+1 鎻?锛堣 AddLeafWorker 鐨?            // SELECTED_RIGHT 鍒嗘敮锛夛紝鎵€浠ヨ繖閲屽彧鏀归椄闂ㄣ€佷笉鍔犳柊鍏冧欢绫诲瀷銆?            //
            // **鍙垪鐪熸鏈?ENO 璇箟鐨勫洓鏃?*锛歊S/CTC/SHIFT_REG/LOOK_UP_TABLE 鍘熷厛
            // 涔熷湪杩欎唤鍚嶅崟閲岋紝浣嗗畠浠殑鏁版嵁缁撴瀯鍘嬫牴娌℃湁 eno 瀛楁锛堣 ldmicro.h 鐨?            // ElemCounter/ElemShiftRegister/ElemLookUpTable锛夛紝draw.cpp 鐢荤殑 ENO 閿€
            // 鏄疄鍙傛亽绌虹殑绾楗?鈥斺€?鏁呮憳鎺夈€?            const bool boxWithEno =
                SelectedWhich == ELEM_ADD || SelectedWhich == ELEM_SUB ||
                SelectedWhich == ELEM_MUL || SelectedWhich == ELEM_DIV ||
                SelectedWhich == ELEM_AND || SelectedWhich == ELEM_OR ||
                SelectedWhich == ELEM_XOR || SelectedWhich == ELEM_NOT ||
                SelectedWhich == ELEM_SHL || SelectedWhich == ELEM_ROL ||
                SelectedWhich == ELEM_ROR || SelectedWhich == ELEM_SHR ||
                SelectedWhich == ELEM_MOD || SelectedWhich == ELEM_NEG ||
                SelectedWhich == ELEM_MOVE;
            // 浣?娌℃湁 ENO 寮曡剼"涓嶇瓑浜?妗嗗悗鎺ヤ笉涓?锛歊S 鏃?EN/ENO 鏃?Q 鍧愬湪姊骇琛?0
            // 涓婏紝浜х爜鎶婂悗绾ц兘閲忔帴鍒?Q锛坕ntcode.cpp 鐨?ELEM_RS锛歴tateInOut :=
            // rs.q锛汣ODESYS 閲?RS 鐨?Q 涔熸槸鐩存帴涓插悗缁у厓浠剁殑锛夛紝鎵€浠ュ畠鍦ㄤ笅闈㈠崟鐙?            // 鏀捐銆傚師鍏堝畠涓庣嚎鍦?JMP/LBL/RET锛堢湡姝ｇ殑姊骇缁堢粨绗︼級鍚屽垪锛屽彸鍚戣惤鐐?            // 涓や釜闂搁棬鍏ㄥ叧 鈥斺€?鐢ㄦ埛鎶ョ殑"RS 鍚庨潰鎺ヤ笉浜嗙嚎鍦?瑙︾偣"灏辨槸杩欐潯锛氱偣瀹冨彸缂?            // 鏃舵彃浠€涔堥兘琚尅鎺夈€?            const bool boxCarriesPower =
                boxWithEno || SelectedWhich == ELEM_RS;
            // 浣?妗嗗悗鑳界画鍏冧欢"涓?妗嗗悗鑳借惤缁堢粨绗?鏄?*涓や欢浜?*锛?            //   路 CanInsertOther锛堢画瑙︾偣/姣旇緝/鏂瑰潡鈥︼級锛氭彃鍒?i+1銆佸師鏈夊悗缁ч『鍔垮彸绉伙紝
            //     姊骇渚濇棫鍚堟硶锛堜覆鑱旇〃鏈潵灏辨槸杩欎箞闀跨殑锛夛紝鍙妗嗗湪鍚嶅崟閲屽氨鏀捐锛?            //   路 CanInsertEnd锛堣惤绾垮湀/RES/JMP/LBL/RET/CTC锛夛細缁堢粨绗﹀彧鑳藉緟鍦ㄦ渶鍙崇锛?            //     妗嗗繀椤?*鏈韩灏辨槸鏈绾ф渶鍚庝竴涓厓浠?*銆傚惁鍒欐柊绾垮湀琚彃鍒颁腑闂淬€佸悗闈?            //     杩樻寕鐫€鏃у厓浠?鈥斺€?灏辨槸"绾垮湀鍚庨潰杩樻帴浜嗕釜瑙︾偣"杩欐潯闈炴硶姊骇锛堢敤鎴峰彛寰勶細
            //     "绾垮湀鍚庨潰鏄笉鑳芥帴浠讳綍涓滆タ鐨勶紝杩欎釜鏄‖鎬х殑"锛夈€?            // ItemIsLastInCircuit 鐨勬敞閲婂啓鐨勫氨鏄繖浠朵簨锛?that is the only
            // circumstance in which it is okay to insert a coil, RES, etc. after
            // something"锛夛紝闈炵粓缁撶閭ｄ竴鏀紙涓嬮潰鐨?else if锛変竴鐩村湪鐢ㄥ畠锛屾湰鍒嗘敮姝ゅ墠
            // 婕忎簡锛氶€変腑涓棿鐨勬柟鍧楀啀鎻掔嚎鍦堬紝绾垮湀灏辫惤鍒颁簡涓棿銆?            CanInsertEnd = (boxCarriesPower && ItemIsLastInCircuit(Selected))
                               ? TRUEQ : FALSEQ;
            CanInsertOther = boxCarriesPower ? TRUEQ : FALSEQ;
            // CanInsertEnd 涔熻璺熺潃鏀惧紑锛屽惁鍒?妗嗗悗闈㈠啀鎺ヤ竴涓/绾垮湀"杩欐潯璺粛鐒惰蛋涓嶉€氾細
            // AddMove/AddMath/AddRs/AddShiftRegister/AddLookUpTable/AddCoil/AddCounter(CTC)
            // 杩欎簺鍏ュ彛涓€寰嬪厛闂?CanInsertEnd銆備笂涓€杞彧寮€浜?CanInsertOther锛屼簬鏄彧鏈夎Е鐐?
            // 姣旇緝/瀹氭椂鍣ㄨ兘缁笂锛屾柟鍧楅摼涓?閾惧熬钀界嚎鍦?鐓ф牱鎻掍笉杩涘幓銆?            // 涓嶅彉閲忥紙"涓€鏉℃绾ф渶澶氫竴涓粓缁撶銆佷笖缁堢粨绗﹀彧鑳藉湪鏈€鍙崇"锛夌敱涓ゅ崐鍏卞悓缁存寔锛?            //   路 缁堢粨绗﹁嚜韬閫変腑 鈫?涓や釜闂搁棬鍏ㄥ叧锛堝畠浠湪涓婇潰閭ｆ潯鍚嶅崟閲屻€佷絾涓嶅湪
            //     boxCarriesPower 鐨勫垽鎹噷锛夛紝鍙崇紭鎻掍笉杩涗换浣曚笢瑗匡紱
            //   路 鍒殑鍏冧欢琚€変腑 鈫?钀界粓缁撶涓€寰嬮棶 ItemIsLastInCircuit锛堟湰鍒嗘敮涓庝笅闈㈢殑
            //     else if 鍚屼竴鍙ｅ緞锛夛紝鍙湁閫変腑椤规槸鏈绾ф渶鍚庝竴涓椂鎵嶆斁琛屻€?        }
    } else if(Selected) {
        if(Selected->selectedState == SELECTED_RIGHT ||
            SelectedWhich == ELEM_PLACEHOLDER)
        {
            CanInsertEnd = ItemIsLastInCircuit(Selected);
        }
    }
    if(SelectedWhich == ELEM_CONTACTS) {
        canNegate = TRUEQ;
        canNormal = TRUEQ;
        canRising = TRUEQ;
        canFalling = TRUEQ;
    }
    if(SelectedWhich == ELEM_PLACEHOLDER) {
        // a comment must be the only element in its rung, and it will fill
        // the rung entirely
        CanInsertComment = TRUEQ;
    } else {
        CanInsertComment = FALSEQ;
    }
    if(SelectedWhich == ELEM_COMMENT) {
        // if there's a comment there already then don't let anything else
        // into the rung
        CanInsertEnd = FALSEQ;
        CanInsertOther = FALSEQ;
    }
    // 鍠傚吇骞惰仈鐨勬彃鍏ラ椄闂紙鍙ｅ緞涓?AddLeaf / InsertBesideFeedBlock 瀹屽叏涓€鑷达級锛?    // 鍙湁**涓?涓嬫彃**鎷︿笅锛堜細澶氬嚭涓€鏉℃病鏈夊搴斿杺鍏诲紩鑴氱殑鑵匡級锛涘乏鍙虫彃涓€寰嬫斁琛?鈥斺€?    // 鑵夸笂鐨勫厓浠舵槸鎶婅繖鏉¤吙鎵╂垚涓茶仈锛屾柟鍧楁湰浣撴槸鎻掑埌鏁翠釜鍠傚吇鍧楃殑鍓?鍚庛€備袱鑰呬笉涓€鑷?    // 鏃剁殑鍚庢灉鏄?棰勮璇寸豢銆佹澗鎵嬪厛鍒犳簮鍐嶈 AddLeaf 鎷?锛屾簮鍏冧欢灏辨病浜?    //锛圖ragMoveSelectedElementAt 鍙湪闂搁棬鎷掓敹鏃惰嚜鎰堬紝AddLeaf 鐨勬嫆缁濅笉鍦ㄥ畠妫€鏌ヨ寖鍥撮噷锛夈€?    if(Selected != nullptr && AnchorInFeedParallel(Selected) &&
       Selected->selectedState != SELECTED_LEFT &&
       Selected->selectedState != SELECTED_RIGHT)
    {
        CanInsertEnd = FALSEQ;
        CanInsertOther = FALSEQ;
    }
    EnabledMenu(canNegate, canNormal,canRising,canFalling,canResetOnly, canSetOnly, canDelete,
        CanInsertEnd, CanInsertOther, canPushDown, canPushUp, CanInsertComment);
}

//-----------------------------------------------------------------------------
// Rub out freed element from the DisplayMatrix, just so we don't confuse
// ourselves too much (or access freed memory)...
//-----------------------------------------------------------------------------
void Circuit::ForgetFromGrid(void *p)
{
    int i, j;
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
            if(DisplayMatrix[i][j] == p) {
                DisplayMatrix[i][j] = nullptr;
                // 绫诲瀷鐧昏璺熺潃鍙惰蛋锛氱暀涓?which 灏辨槸"which 鍦ㄣ€乴eaf 绌?鐨勬畫鏍硷紝
                // 鐐瑰嚮璺緞锛圢ormalizeBoxClickSide 鈫?SelectElement锛変細鎷垮畠褰?                // 鐪熷厓浠堕€変腑锛岀洿鎺ヨ俯绌烘寚閽?                DisplayMatrixWhich[i][j] = 0;
            }
        }
    }
    if(Selected == p) {
        Selected = nullptr;
    }
    MultiSel.erase(static_cast<ElemLeaf *>(p));
}
//-----------------------------------------------------------------------------
// Rub out everything from DisplayMatrix. If we don't do that before freeing
// the program (e.g. when loading a new file) then there is a race condition
// when we repaint.
//-----------------------------------------------------------------------------
void Circuit::ForgetEverything(void)
{
    memset(DisplayMatrix, 0, sizeof(DisplayMatrix));
    memset(DisplayMatrixWhich, 0, sizeof(DisplayMatrixWhich));
    Selected = nullptr;
    SelectedWhich = 0;
    // 鍙竻琛ㄤ笉瑙ｅ紩鐢細鏈嚱鏁板父鍏堜簬 FreeCircuit 璋冪敤锛寁ictim 鍙兘宸茬粡/鍗冲皢閲婃斁
    MultiSel.clear();
}
#define PADDING_IN_DISPLAY_MATRIX (&DisplayMatrixFiller)
#define VALID_LEAF(x) ((x) != nullptr && (x) != PADDING_IN_DISPLAY_MATRIX)
//-----------------------------------------------------------------------------
// Select the top left element of the program. Returns TRUE if it was able
// to do so, FALSEQ if not. The latter occurs given a completely empty
// program.
//-----------------------------------------------------------------------------
BOOL Circuit::MoveCursorTopLeft(void)
{
    int i, j;
    // Let us first try to place it somewhere on-screen, so start at the
    // vertical scroll offset, not the very top (to avoid placing the
    // cursor in a position that would force us to scroll to put it in to
    // view.)
    for(i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
        for(j = 0;
            j < DISPLAY_MATRIX_Y_SIZE /*&& j < (ScrollYOffset+16)*/; j++)
        {
            if(VALID_LEAF(DisplayMatrix[i][j])) {
                SelectElement(i, j, SELECTED_LEFT);
                return TRUEQ;
            }
        }
    }

    // If that didn't work, then try anywhere on the diagram before giving
    // up entirely.
    for(i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
        for(j = 0; j < 16; j++) {
            if(VALID_LEAF(DisplayMatrix[i][j])) {
                SelectElement(i, j, SELECTED_LEFT);
                return TRUEQ;
            }
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// F2/F3 (CODESYS NWLBoxCell.cs:203-243 / NWLPinGroupCell.cs): extensible
// inputs on the associative operator families, plus the extra-input group
// fold. The mutation entry points assume the caller wraps them in one
// CHANGING_PROGRAM transaction (undo in a single step), exactly like the
// other box-editing paths.
//-----------------------------------------------------------------------------
int Circuit::LeafWhichOf(const ElemLeaf *leaf) const
{
    if(leaf == nullptr) return 0;
    auto &mw = GetDisplayMatrixWhich();
    for(int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; gy++)
        for(int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; gx++)
            if(mw[gx][gy] != 0 && GetDisplayMatrix()[gx][gy] == leaf)
                return mw[gx][gy];
    return 0;
}

BOOL Circuit::BoxCanAddExtraInput(int which, const ElemLeaf *leaf) const
{
    const int cap = BoxExtraInputCap(which);
    if(cap <= 0 || leaf == nullptr) return FALSEQ;
    return (leaf->d.math.extraCount < cap) ? TRUEQ : FALSEQ;
}

BOOL Circuit::BoxAddExtraInput(ElemLeaf *box)
{
    if(box == nullptr) return FALSEQ;
    const int which = LeafWhichOf(box);
    if(BoxCanAddExtraInput(which, box) == FALSEQ) return FALSEQ;
    box->d.math.extraIn[box->d.math.extraCount][0] = '\0';
    box->d.math.extraCount++;
    return TRUEQ;
}

BOOL Circuit::BoxRemoveExtraInput(ElemLeaf *box, int idx)
{
    if(box == nullptr) return FALSEQ;
    const int which = LeafWhichOf(box);
    if(BoxExtraInputCap(which) <= 0) return FALSEQ;
    // CODESYS MinInputPinCount rule: the two fixed inputs always stay, so
    // extras are the only deletable ones (Del on a selected extra row).
    if(idx < 0 || idx >= box->d.math.extraCount) return FALSEQ;
    for(int i = idx; i < box->d.math.extraCount - 1; i++)
        memcpy(box->d.math.extraIn[i], box->d.math.extraIn[i + 1],
               sizeof(box->d.math.extraIn[i]));
    box->d.math.extraCount--;
    return TRUEQ;
}

void Circuit::ToggleBoxExtraFold(ElemLeaf *box)
{
    if(box == nullptr) return;
    box->d.math.extraFold = box->d.math.extraFold ? 0 : 1;
}

int Circuit::BoxExtraFoldState(int which, const ElemLeaf *leaf) const
{
    if(BoxExtraInputCap(which) <= 0 || leaf == nullptr) return -1;
    return leaf->d.math.extraFold ? 1 : 0;
}

//-----------------------------------------------------------------------------
// 涔︾/鏂偣锛圕ODESYS BookmarkMgr / IHasModifiableBreakpoints锛屾绾х矑搴︼級銆?// 鍒绘剰涓嶈蛋鎾ら攢鏍堬細CODESYS 閲屼功绛?鏂偣鍦?undo 浣撶郴涔嬪锛孌eepCopy 蹇収浼氬師鏍?// 甯︾潃璧帮紝鎵€浠?undo 涓€鏉＄紪杈戜笉浼氫涪涔︾锛涘弽杩囨潵缁欎功绛炬湰韬仛 undo 涔熸病鏈夋剰涔夈€?//-----------------------------------------------------------------------------
int Circuit::ToggleRungBookmark(int atRung)
{
    if(atRung < 0) atRung = RungContainingSelected();
    if(atRung < 0 || atRung >= _plc->numRungs || _plc->rungs[atRung] == nullptr)
        return 0;
    ElemSubcktSeries *s = _plc->rungs[atRung];
    if(s->bookmark) {
        s->bookmark = 0;
        // 閲嶆帓鍓╀綑涔︾缂栧彿 1..N锛堟寜姊骇椤哄簭绱у噾鍖栵紝鍒犻櫎/绉诲姩鍚庝笉鐣欑┖娲烇級
        int next = 1;
        for(int i = 0; i < _plc->numRungs; i++)
            if(_plc->rungs[i] && _plc->rungs[i]->bookmark)
                _plc->rungs[i]->bookmark = next++;
        return 0;
    }
    int mx = 0;
    for(int i = 0; i < _plc->numRungs; i++)
        if(_plc->rungs[i]) mx = qMax(mx, _plc->rungs[i]->bookmark);
    s->bookmark = mx + 1;
    return s->bookmark;
}

int Circuit::GotoNeighbourRungBookmark(int fromRung, BOOL backward)
{
    if(_plc->numRungs <= 0) return -1;
    if(fromRung < 0 || fromRung >= _plc->numRungs) fromRung = 0;
    for(int step = 1; step < _plc->numRungs; step++) {
        int i = backward ? fromRung - step : fromRung + step;
        i = ((i % _plc->numRungs) + _plc->numRungs) % _plc->numRungs;
        if(i == fromRung) continue;
        if(_plc->rungs[i] && _plc->rungs[i]->bookmark) return i;
    }
    return -1;
}

void Circuit::ClearAllRungBookmarks(void)
{
    for(int i = 0; i < _plc->numRungs; i++)
        if(_plc->rungs[i]) _plc->rungs[i]->bookmark = 0;
}

void Circuit::ToggleRungBreakpoint(int atRung)
{
    if(atRung < 0) atRung = RungContainingSelected();
    if(atRung < 0 || atRung >= _plc->numRungs || _plc->rungs[atRung] == nullptr)
        return;
    ElemSubcktSeries *s = _plc->rungs[atRung];
    s->breakpoint = s->breakpoint ? FALSEQ : TRUEQ;
}

void Circuit::ClearAllRungBreakpoints(void)
{
    for(int i = 0; i < _plc->numRungs; i++)
        if(_plc->rungs[i]) _plc->rungs[i]->breakpoint = FALSEQ;
}

std::vector<int> Circuit::BreakpointRungs(void) const
{
    std::vector<int> out;
    for(int i = 0; i < _plc->numRungs; i++)
        if(_plc->rungs[i] && _plc->rungs[i]->breakpoint) out.push_back(i);
    return out;
}

//-----------------------------------------------------------------------------
// Ctrl+A锛圕ODESYS ISupportsMultiSelection锛氬叏閫夊綋鍓?POU 鐨勫叏閮ㄥ厓浠讹級銆傚鐢ㄦ閫?// 鐨勮惤鍦拌矾寰?SetBoxSelection锛氶椤癸紙鎵弿搴忔渶鍓嶏級鎴愪富閫変腑锛屽叾浣欒繘澶氶€夐泦銆?//-----------------------------------------------------------------------------
void Circuit::SelectAllElements(void)
{
    std::vector<BoxSelItem> hits;
    std::set<const void *> seen;
    auto &dm = GetDisplayMatrix();
    auto &mw = GetDisplayMatrixWhich();
    for(int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; gy++) {
        for(int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; gx++) {
            if(!VALID_LEAF(dm[gx][gy])) continue;
            if(!seen.insert(dm[gx][gy]).second) continue;
            hits.push_back(BoxSelItem{dm[gx][gy], mw[gx][gy], gx, gy});
        }
    }
    SetBoxSelection(hits);
}

// Ctrl+End锛圕ODESYS EndOfDocument锛夛細閫変腑鍏ㄥ浘鏈€鍚庝竴涓厓浠讹紙鏄剧ず鐭╅樀鎸夋壂鎻忓簭
// 鐨勬渶鍚庝竴涓級锛屼笌 Home锛圡oveCursorTopLeft锛夊悓涓€濂楀彛寰勩€佸弽鍚戞壂鎻忋€?BOOL Circuit::MoveCursorBottomRight(void)
{
    auto &dm = GetDisplayMatrix();
    for(int gy = DISPLAY_MATRIX_Y_SIZE - 1; gy >= 0; gy--) {
        for(int gx = DISPLAY_MATRIX_X_SIZE - 1; gx >= 0; gx--) {
            if(VALID_LEAF(dm[gx][gy])) {
                SelectElement(gx, gy, SELECTED_LEFT);
                return TRUEQ;
            }
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// LD 鏌ユ壘/鏇挎崲锛圕ODESYS IEditorBasedFindReplace 鐨勫浘褰㈤〉褰㈡€侊細LD 娌℃湁鏂囨湰
// 缂撳啿锛屾悳绱㈠璞℃槸鍏冧欢瀹炲弬鏂囨湰锛夈€傚尮閰嶈涔変笌 FindReplaceDialog 涓€鑷达細瀛愪覆 /
// 鍏ㄥ瓧 / 姝ｅ垯 脳 鍖哄垎澶у皬鍐欍€?//-----------------------------------------------------------------------------
static bool LdOperandMatches(const QString &text, const QString &term,
                             bool cs, bool regex, bool whole)
{
    if(text.isEmpty()) return false;
    if(regex) {
        QRegularExpression re(term,
            cs ? QRegularExpression::NoPatternOption
               : QRegularExpression::CaseInsensitiveOption);
        if(!re.isValid()) return false;
        return re.match(text).hasMatch();
    }
    if(whole)
        return cs ? (text == term)
                  : text.compare(term, Qt::CaseInsensitive) == 0;
    return text.contains(term, cs ? Qt::CaseSensitive : Qt::CaseInsensitive);
}

// 涓€涓彾鍏冪礌鐨勫叏閮ㄥ彲鎼滅储瀹炲弬鏂囨湰锛堥『搴?= 缁樺埗椤哄簭杩戜技锛涘惈 F2 鎵╁睍瀹炲弬锛?static void LdCollectLeafOperands(int which, ElemLeaf *l,
                                  std::vector<char *> &out)
{
    if(l == nullptr) return;
    switch(which) {
        case ELEM_CONTACTS: out.push_back(l->d.contacts.name); break;
        case ELEM_COIL:     out.push_back(l->d.coil.name); break;
        case ELEM_RES:      out.push_back(l->d.reset.name); break;
        case ELEM_JMP: case ELEM_LBL:
                            out.push_back(l->d.jmp.name); break;
        case ELEM_TON: case ELEM_TOF: case ELEM_RTO:
                            out.push_back(l->d.timer.name);
                            out.push_back(l->d.timer.delay); break;
        case ELEM_CTC: case ELEM_CTU: case ELEM_CTD:
                            out.push_back(l->d.counter.name);
                            out.push_back(l->d.counter.max); break;
        case ELEM_MOVE:     out.push_back(l->d.move.src);
                            out.push_back(l->d.move.dest); break;
        case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV:
        case ELEM_MOD: case ELEM_SHL: case ELEM_SHR: case ELEM_ROL:
        case ELEM_ROR: case ELEM_AND: case ELEM_OR: case ELEM_XOR:
        case ELEM_NOT: case ELEM_NEG:
                            out.push_back(l->d.math.op1);
                            out.push_back(l->d.math.op2);
                            out.push_back(l->d.math.dest);
                            for(int i = 0; i < l->d.math.extraCount
                                       && i < MAX_BOX_EXTRA_INS; i++)
                                out.push_back(l->d.math.extraIn[i]);
                            break;
        case ELEM_EQU: case ELEM_NEQ: case ELEM_GRT: case ELEM_GEQ:
        case ELEM_LES: case ELEM_LEQ:
                            out.push_back(l->d.cmp.op1);
                            out.push_back(l->d.cmp.op2); break;
        case ELEM_RANGE:    out.push_back(l->d.range.max);
                            out.push_back(l->d.range.min);
                            out.push_back(l->d.range.base);
                            out.push_back(l->d.range.op); break;
        case ELEM_LOOK_UP_TABLE:
                            out.push_back(l->d.lookUpTable.dest);
                            out.push_back(l->d.lookUpTable.index); break;
        default: break;   // ST_CALL 鐨?mapping 鏄?褰㈠弬=瀹炲弬"澶嶅悎鏂囨湰锛屾浛鎹?                          // 鏈夎俯鍒板舰鍙傚悕鐨勯闄╋紝绗竴鐗堜笉杩涙悳绱㈣寖鍥?    }
}

static bool LdLeafGridAnchor(Circuit *cir, const ElemLeaf *leaf,
                             int *gx, int *gy)
{
    auto &dm = cir->GetDisplayMatrix();
    for(int y = 0; y < DISPLAY_MATRIX_Y_SIZE; y++)
        for(int x = 0; x < DISPLAY_MATRIX_X_SIZE; x++)
            if(dm[x][y] == leaf) {
                *gx = x; *gy = y;
                return true;
            }
    return false;
}

// 娣卞害浼樺厛鏀堕泦涓€涓紙瀛愶級鐢佃矾閲岀殑鍏ㄩ儴鍙跺厓绱狅紝椤哄簭 = 鏂囨。椤哄簭銆?static void LdWalkLeaves(int which, void *any, int rung,
                         const std::function<void(int, ElemLeaf *, int)> &fn)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        for(int i = 0; i < s->count; i++)
            LdWalkLeaves(s->contents[i].which, s->contents[i].d.any, rung, fn);
    } else if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        for(int i = 0; i < p->count; i++)
            LdWalkLeaves(p->contents[i].which, p->contents[i].d.any, rung, fn);
    } else {
        fn(which, static_cast<ElemLeaf *>(any), rung);
    }
}

bool Circuit::FindOperandFrom(const QString &term, bool cs, bool regex,
                              bool whole, int startRung, bool forward,
                              int *outRung, int *outGx, int *outGy)
{
    if(term.isEmpty() || _plc->numRungs <= 0) return false;
    // 鎹簡璇?閫夐」/鏂瑰悜锛氶噸缃帹杩涙父鏍?    if(term != m_findTerm || cs != m_findCs || regex != m_findRegex
       || whole != m_findWhole || forward != m_findForward) {
        m_findTerm = term; m_findCs = cs; m_findRegex = regex;
        m_findWhole = whole; m_findForward = forward;
        m_findLeaf = nullptr; m_findRung = -1; m_findField = -1;
    }
    // 娓告爣鎸囧悜鐨勫厓浠跺彲鑳藉凡琚挙閿€/鍒犻櫎锛氶獙璇佷笉鍒板氨閲嶇疆
    if(m_findLeaf != nullptr
       && (m_findRung < 0 || m_findRung >= _plc->numRungs)) {
        m_findLeaf = nullptr; m_findRung = -1; m_findField = -1;
    }
    if(m_findLeaf != nullptr) {
        bool still = false;
        ElemSubcktSeries *s = _plc->rungs[m_findRung];
        LdWalkLeaves(ELEM_SERIES_SUBCKT, s, m_findRung,
            [&](int, ElemLeaf *l, int) { if(l == m_findLeaf) still = true; });
        if(!still) { m_findLeaf = nullptr; m_findRung = -1; m_findField = -1; }
    }

    bool passedCursor = (m_findLeaf == nullptr);
    for(int step = 0; step < _plc->numRungs; step++) {
        int r = forward ? startRung + step : startRung - step;
        r = ((r % _plc->numRungs) + _plc->numRungs) % _plc->numRungs;
        ElemSubcktSeries *s = _plc->rungs[r];
        if(s == nullptr) continue;
        bool rungHit = false;
        ElemLeaf *hitLeaf = nullptr;
        int hitField = -1;
        LdWalkLeaves(ELEM_SERIES_SUBCKT, s, r,
            [&](int which, ElemLeaf *l, int) {
                if(rungHit) return;
                if(m_findLeaf != nullptr && r == m_findRung) {
                    if(!passedCursor) {
                        // 杩樻病瓒婅繃涓婃鐨勫懡涓厓浠讹細涓€寰嬭烦杩囷紙姝ｅ弽鍚戝悓搴忚蛋鏌ワ紝
                        // 鍙嶅悜鍙槸姊骇椤哄簭鍙嶈繃鏉ワ紝姊骇鍐呯殑瓒婅繃鍒ゆ嵁涓嶅彉锛?                        if(l == m_findLeaf) passedCursor = true;
                        return;
                    }
                    if(!forward && l == m_findLeaf) return;
                }
                std::vector<char *> ops;
                LdCollectLeafOperands(which, l, ops);
                for(size_t oi = 0; oi < ops.size(); oi++) {
                    if(ops[oi] != nullptr && LdOperandMatches(
                           QString::fromUtf8(ops[oi]), term, cs, regex, whole)) {
                        rungHit = true; hitLeaf = l; hitField = (int)oi;
                        break;
                    }
                }
            });
        if(rungHit && hitLeaf != nullptr && passedCursor) {
            int gx = -1, gy = -1;
            if(!LdLeafGridAnchor(this, hitLeaf, &gx, &gy)) {
                // 鎶樺彔/婊氬嚭鏄剧ず鐭╅樀锛氱櫥璁颁笉杩涙潵涔熺畻鍛戒腑锛岄敋鏍肩粰 -1
            }
            m_findLeaf = hitLeaf; m_findRung = r; m_findField = hitField;
            if(outRung) *outRung = r;
            if(outGx) *outGx = gx;
            if(outGy) *outGy = gy;
            return true;
        }
    }
    return false;
}

static int LdReplaceInField(char *field, size_t cap, const QString &from,
                            const QString &to, bool cs, bool whole)
{
    if(field == nullptr || from.isEmpty()) return 0;
    const QString s = QString::fromUtf8(field);
    QString r;
    if(whole) {
        const bool eq = cs ? (s == from)
                           : (s.compare(from, Qt::CaseInsensitive) == 0);
        if(!eq) return 0;
        r = to;
    } else {
        if(!s.contains(from, cs ? Qt::CaseSensitive : Qt::CaseInsensitive))
            return 0;
        r = s;
        r.replace(from, to, cs ? Qt::CaseSensitive : Qt::CaseInsensitive);
    }
    CopyMetaText(field, (int)cap, r);
    return 1;
}

int Circuit::ReplaceOperandEverywhere(const QString &from, const QString &to,
                                      bool cs, bool whole)
{
    if(from.isEmpty()) return 0;
    int count = 0;
    for(int r = 0; r < _plc->numRungs; r++) {
        ElemSubcktSeries *s = _plc->rungs[r];
        if(s == nullptr) continue;
        LdWalkLeaves(ELEM_SERIES_SUBCKT, s, r,
            [&](int which, ElemLeaf *l, int) {
                std::vector<char *> ops;
                LdCollectLeafOperands(which, l, ops);
                for(char *op : ops)
                    count += LdReplaceInField(op, MAX_NAME_LEN, from, to,
                                              cs, whole);
            });
    }
    return count;
}

// "鏇挎崲褰撳墠鍛戒腑椤?锛氭父鏍囷紙m_findLeaf + m_findField锛夋寚鍚?FindOperandFrom 鍋?// 涓嬬殑閭ｄ釜瀛楁銆傞噸鏂版敹闆嗕竴娆″瓧娈佃〃鎷?char*锛堟父鏍囬獙璇佷繚璇佸彾杩樻椿鐫€锛夛紝鎶婄
// m_findField 涓瓧娈垫暣浣撴敼鍐欍€傛敞鎰忚繖閲屼笉鍋氬尮閰嶆鏌?鈥斺€?鍖归厤鏄煡鎵剧殑浜嬶紝鏇挎崲
// 鍙礋璐ｅ啓鍥烇紱涔熸病鏇挎崲鏌ヨ璇嶏紙闃叉鏀硅瘝鍚庢棫娓告爣閿欐潃锛夛紝璋冪敤鏂瑰厛 Find 鍐嶆崲銆?int Circuit::ReplaceCurrentHit(const QString &to)
{
    if(m_findLeaf == nullptr || m_findField < 0
       || m_findRung < 0 || m_findRung >= _plc->numRungs)
        return 0;
    const int which = LeafWhichOf(m_findLeaf);
    std::vector<char *> ops;
    LdCollectLeafOperands(which, m_findLeaf, ops);
    if(m_findField >= (int)ops.size() || ops[m_findField] == nullptr)
        return 0;
    CopyMetaText(ops[m_findField], (int)MAX_NAME_LEN, to);
    return 1;
}

//-----------------------------------------------------------------------------
// 鏂瑰悜閿崲閫変腑鐨勫厓浠躲€備互鍓嶅畠鍚屾椂鍏肩潃"鎸彃鍏ョ偣"锛氬厛鍦ㄥ綋鍓嶅厓浠朵笂浠庡乏/鍙筹紙鎴?// 涓?涓嬶級缈诲埌鍙︿竴渚э紝缈诲埌澶存墠璺冲埌閭诲眳锛屾墍浠ヨ涓や笅鎵嶅姩涓€涓厓浠躲€傜幇鍦ㄦ彃鍏ョ偣
// 鍙敱榧犳爣鐐逛腑鐨勪綅缃喅瀹氾紙瑙?MoveCursorMouseClick锛夛紝閿洏閫変腑涓€寰嬭惤鍦?// SELECTED_LEFT 鈥斺€?涓?MoveCursorTopLeft銆佹彃鍏ユ柊鍏冧欢涔嬪悗鐨勯粯璁ゅ€煎悓涓€涓彛寰勩€?//-----------------------------------------------------------------------------
void Circuit::MoveCursorKeyboard(int keyCode)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) {
        MoveCursorTopLeft();
        return;
    }

    int i, j;
    if(!FindSelected(&i, &j)) {
        return;
    }

    switch(keyCode) {
        case VK_LEFTQ:
        case VK_RIGHTQ: {
            // 娉ㄩ噴妯疮鏁磋锛屾病鏈夊乏鍙抽偦灞呭彲瑷€
            if(SelectedWhich == ELEM_COMMENT) break;
            const int step = (keyCode == VK_LEFTQ) ? -1 : 1;
            // 澶氬垪鍏冧欢锛堟寚浠ゆ柟鍧椼€佹敞閲婁互澶栫殑瀹藉厓浠讹級鍦ㄦ樉绀虹煩闃甸噷鍗犲ソ鍑犳牸锛?            // 璺宠繃鍚屽睘 Selected 鐨勬牸瀛愶紝鍚﹀垯浼氬湪鑷繁韬笂鎵撹浆
            for(i += step; i >= 0 && i < DISPLAY_MATRIX_X_SIZE; i += step) {
                if(VALID_LEAF(DisplayMatrix[i][j]) && DisplayMatrix[i][j] != Selected)
                    break;
            }
            if(i >= 0 && i < DISPLAY_MATRIX_X_SIZE) {
                SelectElement(i, j, SELECTED_LEFT);
            }
            break;
        }
        case VK_UPQ:
        case VK_DOWNQ: {
            const int step = (keyCode == VK_UPQ) ? -1 : 1;
            // 澶氳鏂瑰潡鍚岀悊锛氳法琛岀殑鍏冧欢瑕佹暣鍧楄烦杩囧幓
            for(j += step; j >= 0 && j < DISPLAY_MATRIX_Y_SIZE; j += step) {
                if(VALID_LEAF(DisplayMatrix[i][j]) && DisplayMatrix[i][j] != Selected)
                    break;
            }
            if(j >= 0 && j < DISPLAY_MATRIX_Y_SIZE) {
                SelectElement(i, j, SELECTED_LEFT);
            }
            break;
        }
    }
}

//-----------------------------------------------------------------------------
// CODESYS 寮忓睘鎬ф锛氳Е鐐?绾垮湀鍚嶆槸涓€涓疄渚嬪悕鏃讹紙瀹氭椂鍣?璁℃暟鍣ㄥ厓浠讹級锛宑odegen
// 鐩存帴璇诲畠鐨?$name_bit 瀹屾垚浣嶏紙瑙?intcode.cpp CollectTimerCounterNames锛夛紝
// 璇ュ悕瀛椾笉杩涘伐绋嬪彉閲忕鍙疯〃銆傚睘鎬ф鎻愪氦鍓嶆嵁姝よ烦杩?鏈０鏄庡彉閲?鏍￠獙鈥斺€?// 涓庢棫鐗?"Timer pin/Counter pin" 鏉ユ簮鍗曢€夊悓涓€鍙ｅ緞銆?//-----------------------------------------------------------------------------
static bool LeafTreeHasTcName(int which, void *any, const char *name)
{
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            for(int i = 0; i < s->count; i++) {
                if(LeafTreeHasTcName(s->contents[i].which,
                                     s->contents[i].d.any, name))
                    return true;
            }
            return false;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            for(int i = 0; i < p->count; i++) {
                if(LeafTreeHasTcName(p->contents[i].which,
                                     p->contents[i].d.any, name))
                    return true;
            }
            return false;
        }
        case ELEM_TON:
        case ELEM_TOF:
        case ELEM_RTO: {
            ElemLeaf *l = static_cast<ElemLeaf *>(any);
            return QString::compare(QString::fromUtf8(l->d.timer.name),
                                    QString::fromUtf8(name),
                                    Qt::CaseInsensitive) == 0;
        }
        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC: {
            ElemLeaf *l = static_cast<ElemLeaf *>(any);
            return QString::compare(QString::fromUtf8(l->d.counter.name),
                                    QString::fromUtf8(name),
                                    Qt::CaseInsensitive) == 0;
        }
        default:
            return false;
    }
}

bool Circuit::IsTimerCounterName(const char *name) const
{
    if(name == nullptr || name[0] == '\0' || _plc == nullptr) return false;
    for(int i = 0; i < _plc->numRungs; i++) {
        if(LeafTreeHasTcName(ELEM_SERIES_SUBCKT, _plc->rungs[i], name))
            return true;
    }
    return false;
}

//-----------------------------------------------------------------------------
// Edit the selected element. Pop up the appropriate modal dialog box to do
// this.
//-----------------------------------------------------------------------------

void Circuit::EditSelectedElement(void)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) return;

    switch(SelectedWhich) {
        case ELEM_COMMENT:
            Dialogs::ShowCommentDialog(Selected->d.comment.str);
            break;

        case ELEM_CONTACTS:
            Dialogs::ShowContactsDialog(&(Selected->d.contacts.negated),
                &(Selected->d.contacts.rising), &(Selected->d.contacts.falling),
                Selected->d.contacts.name);
            break;

        case ELEM_COIL:
            Dialogs::ShowCoilDialog(&(Selected->d.coil.negated),
                &(Selected->d.coil.setOnly), &(Selected->d.coil.resetOnly),
                &(Selected->d.coil.rising), &(Selected->d.coil.falling),
                Selected->d.coil.name);
            break;

        case ELEM_TON:
        case ELEM_TOF:
        case ELEM_RTO:
            Dialogs::ShowTimerDialog(SelectedWhich, Selected->d.timer.delay,
                Selected->d.timer.name);
            break;

        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC:
            Dialogs::ShowCounterDialog(SelectedWhich, Selected->d.counter.max,
                Selected->d.counter.name);
            break;

        case ELEM_SERVO_MOVE:
        case ELEM_SERVO_HOME:
        case ELEM_SERVO_ENABLE:
        case ELEM_SERVO_JOG:
        case ELEM_SERVO_STOP:
            Dialogs::ShowServoDialog(&SelectedWhich, Selected);
            break;

        case ELEM_ST_CALL:
            Dialogs::ShowStCallDialog(Selected);
            break;

        case ELEM_RS:
            Dialogs::ShowRsDialog(Selected->d.rs.set, Selected->d.rs.reset,
                Selected->d.rs.q, Selected->d.rs.noEN ? TRUEQ : FALSEQ);
            break;

        case ELEM_JMP:
        case ELEM_LBL: {
            // 璺宠浆绾垮湀/鏍囩锛氬崟琛屽悕瀛楀璇濇锛堟爣绛惧悕锛屽 L1锛?            char *name = Selected->d.jmp.name;
            char *dests[1] = { name };
            Dialogs::ShowSimpleDialog(
                Lang::Tr(SelectedWhich == ELEM_JMP ? "Jump" : "Label"),
                1, { Lang::Tr("Name") }, 0, 0xFFFFFFFFu, 0xFFFFFFFFu, dests);
            break;
        }

        case ELEM_EQU:
        case ELEM_NEQ:
        case ELEM_GRT:
        case ELEM_GEQ:
        case ELEM_LES:
        case ELEM_LEQ:
            Dialogs::ShowCmpDialog(SelectedWhich, Selected->d.cmp.op1,
                Selected->d.cmp.op2);
            break;
        case ELEM_RANGE:
            Dialogs::ShowRangeDialog(Selected->d.range.max,Selected->d.range.min,
                Selected->d.range.base,Selected->d.range.op);
            break;
        case ELEM_ADD:
        case ELEM_SUB:
        case ELEM_MUL:
        case ELEM_DIV:
        case ELEM_MOD:
        case ELEM_NEG:
        case ELEM_AND:
        case ELEM_OR:
        case ELEM_XOR:
        case ELEM_NOT:
        case ELEM_SHL:
        case ELEM_SHR:
        case ELEM_ROL:
        case ELEM_ROR:
            Dialogs::ShowMathDialog(SelectedWhich, Selected->d.math.dest,
                Selected->d.math.op1, Selected->d.math.op2);
            break;

        case ELEM_RES:
            Dialogs::ShowResetDialog(Selected->d.reset.name);
            break;

        case ELEM_MOVE:
            Dialogs::ShowMoveDialog(Selected->d.move.dest, Selected->d.move.src);
            break;


        case ELEM_SHIFT_REGISTER:
            Dialogs::ShowShiftRegisterDialog(Selected->d.shiftRegister.name,
                &(Selected->d.shiftRegister.stages));
            break;

        case ELEM_LOOK_UP_TABLE:
            Dialogs::ShowLookUpTableDialog(Selected);
            break;
    }
}

//-----------------------------------------------------------------------------
// Edit the element under the mouse cursor. This will typically be the
// selected element, since the first click would have selected it. If there
// is no element under the mouser cursor then do nothing; do not edit the
// selected element (which is elsewhere on screen), as that would be
// confusing.
//-----------------------------------------------------------------------------
void Circuit::EditElementMouseDoubleclick(int x, int y,Simulate* sim)
{
    /*x += ScrollXOffset;*/

    y += LdmFontHeight()/2;

    int gy = (y - LdmYPadding())/(LdmPosHeight()*LdmFontHeight());
    int gx = GxAtPx(x, gy);   // 鍙彉鍒楀锛氬儚绱?鈫?閫昏緫鍒楄繃姊骇鐨勫垪琛?
    // 鏄剧ず琛ㄤ箣澶栫殑鍍忕礌锛氶偅閲屾病鏈夌櫥璁拌繃浠讳綍鍗曞厓锛岃琛ㄥ氨鏄妸琛ㄥ鍐呭瓨褰?ElemLeaf 鎸囬拡銆?    if(gx < 0 || gy < 0 || gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE)
        return;

    // gy += ScrollYOffset;

    if(sim->IsInSimulateMode()) {
        ElemLeaf *l = DisplayMatrix[gx][gy];
        if(l && DisplayMatrixWhich[gx][gy] == ELEM_CONTACTS) {
            char *name = l->d.contacts.name;
            if(name[0] == 'X') {
                sim->SimulationToggleContact(name);
            }
        }
    } else {
        if(DisplayMatrix[gx][gy] == Selected) {
            // 鐢ㄦ埛鑷畾涔?FB/鍑芥暟锛堝伐绋嬫垨婧愮爜绾у簱閲岀殑 POU锛夛細鍙屽嚮杩涘叆瀹冪殑婧愮爜
            // 缂栬緫椤碉紙瀹夸富缁?OpenPouSource 閽╁瓙鍒ゅ畾锛涘唴寤烘爣鍑?鎵╁睍搴?POU 鎵撲笉
            // 寮€锛岄€€鍥炲弬鏁版槧灏勫璇濇锛夈€傚彸閿彍鍗?缂栬緫婧愮爜锛堝埌涓嬩竴灞傦級"涓?            // "鍙傛暟鏄犲皠鈥?鍒嗗埆璧?MNU_ST_CALL_OPEN_SOURCE / MNU_ST_CALL_EDIT_PARAMS銆?            if(DisplayMatrixWhich[gx][gy] == ELEM_ST_CALL &&
               DisplayMatrix[gx][gy]->d.stCall.pou[0] != '\0' &&
               EditorServices::OpenPouSource(
                   QString::fromUtf8(DisplayMatrix[gx][gy]->d.stCall.pou)))
            {
                return;
            }
            EditSelectedElement();
        }
    }
}

//-----------------------------------------------------------------------------
// 妗嗗瀹炲弬鏂瑰潡锛圱ON 鐨?PT銆佽繍绠楀潡鐨勮緭鍑哄彉閲忔柟鍧楃瓑锛夊弻鍑荤殑钀界偣锛氳繖浜涙柟鍧楃敱
// DrawInsnBox 鐢诲湪鏄剧ず鐭╅樀鐧昏鏍间箣澶栵紝鎸夋牸鍛戒腑涓嶄簡锛涜皟鐢ㄦ柟锛圖rawWidget锛変粠
// 缁樺埗鏈熺櫥璁扮殑鍛戒腑琛ㄦ嬁鍒板厓浠舵寚閽堬紝杩欓噷鍙嶆煡閿氭牸銆侀€変腑瀹冿紝鍐嶈蛋鏃㈡湁鐨?// EditSelectedElement 瀵硅瘽妗嗛摼璺€?//-----------------------------------------------------------------------------
void Circuit::EditLeafElement(ElemLeaf *leaf)
{
    int gx, gy;
    if(!leaf || !FindLeafAnchor(leaf, &gx, &gy)) return;
    SelectElement(gx, gy, SELECTED_LEFT);
    EditSelectedElement();
}

//-----------------------------------------------------------------------------
// Move the cursor in response to a mouse click. If they clicked in a leaf
// element box then figure out which edge they're closest too (with appropriate
// fudge factors to make all edges equally easy to click on) and put the
// cursor there.
//-----------------------------------------------------------------------------
void Circuit::MoveCursorMouseClick(int x, int y,int ColsAvailable)
{
    /*x += ScrollXOffset;*/

    y += LdmFontHeight()/2;

    int gy0 = (y - LdmYPadding())/(LdmPosHeight()*LdmFontHeight());
    int gx0 = GxAtPx(x, gy0);   // 鍙彉鍒楀锛氬儚绱?鈫?閫昏緫鍒楄繃姊骇鐨勫垪琛?
    int gx = gx0;
    int gy = gy0 /*+ ScrollYOffset*/;

    // 鍚屼笂锛氳惤鍦ㄦ樉绀鸿〃涔嬪锛堝姊骇琚埅鍒?32 鍒楀悗锛屽彸杈归偅娈靛儚绱狅級涓嶉€変换浣曚笢瑗裤€?    if(gx < 0 || gy < 0 || gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE)
        return;

    if(VALID_LEAF(DisplayMatrix[gx][gy])) {
        int i, j;
        for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
            for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
                if(DisplayMatrix[i][j])
                    DisplayMatrix[i][j]->selectedState = SELECTED_NONE;
            }
        }
        int dx = x - CellLeftPx(gx0, gy0);
        int dy = y - (gy0*LdmPosHeight()*LdmFontHeight() + LdmYPadding());

        int dtop = dy;
        int dbottom = LdmPosHeight()*LdmFontHeight() - dy;
        int dleft = dx;
        int dright = CellWidthPx(gx0, gy0) - dx;

        int extra = 1;
        if(DisplayMatrixWhich[gx][gy] == ELEM_COMMENT) {
            dleft += gx*LdmPosWidth()*LdmFontWidth();
            dright += (ColsAvailable - gx - 1)*LdmPosWidth()*LdmFontWidth();
            extra = ColsAvailable;
        } else {
            if((gx > 0) && (DisplayMatrix[gx-1][gy] == DisplayMatrix[gx][gy])) {
                dleft += CellWidthPx(gx-1, gy);
                extra = 2;
            }
            if((gx < (DISPLAY_MATRIX_X_SIZE-1)) &&
                (DisplayMatrix[gx+1][gy] == DisplayMatrix[gx][gy]))
            {
                dright += CellWidthPx(gx+1, gy);
                extra = 2;
            }
        }

        int decideX = (dright - dleft);
        int decideY = (dtop - dbottom);

        decideY = decideY*3*extra;

        int state;
        if(abs(decideY) > abs(decideX)) {
            if(decideY > 0) {
                state = SELECTED_BELOW;
            } else {
                state = SELECTED_ABOVE;
            }
        } else {
            if(decideX > 0) {
                state = SELECTED_LEFT;
            } else {
                state = SELECTED_RIGHT;
            }
        }
        SelectElement(gx, gy, state);
    } else {
        // 鐐瑰嚮鍦ㄨ蛋绾?绌虹櫧鏍硷細鎶婂厜鏍囧畾浣嶅埌鍚屼竴琛屾渶杩戠殑鍏冧欢涓婏紙宸︿晶鈫?        // SELECTED_RIGHT锛屽彸渚р啋SELECTED_LEFT锛夛紝鍗充互鐐瑰嚮澶勪负鎻掑叆鐐癸紝
        // 涔嬪悗鐢ㄥ伐鍏锋爮/鑿滃崟鐨勬彃鍏ヨЕ鐐广€佹寚浠ょ瓑鍛戒护鍦ㄨ鐐规彃鍏ャ€?        //锛堣蛋绾胯嚜韬殑楂樹寒閫変腑鍦?DrawWidget 閲屾寜鍍忕礌璧扮嚎娈靛仛锛岃 DrawSelectedWire锛?        MoveCursorNear(gx, gy);
    }
}

//-----------------------------------------------------------------------------
// Place the cursor as near to the given point on the grid as possible. Used
// after deleting an element, for example.
//-----------------------------------------------------------------------------
void Circuit::MoveCursorNear(int gx, int gy)
{
    int out = 0;

    for(out = 0; out < 8; out++) {
        if(gx - out >= 0) {
            if(VALID_LEAF(DisplayMatrix[gx-out][gy])) {
                SelectElement(gx-out, gy, SELECTED_RIGHT);
                return;
            }
        }
        if(gx + out < DISPLAY_MATRIX_X_SIZE) {
            if(VALID_LEAF(DisplayMatrix[gx+out][gy])) {
                SelectElement(gx+out, gy, SELECTED_LEFT);
                return;
            }
        }
        if(gy - out >= 0) {
            if(VALID_LEAF(DisplayMatrix[gx][gy-out])) {
                SelectElement(gx, gy-out, SELECTED_BELOW);
                return;
            }
        }
        if(gy + out < DISPLAY_MATRIX_Y_SIZE) {
            if(VALID_LEAF(DisplayMatrix[gx][gy+out])) {
                SelectElement(gx, gy+out, SELECTED_ABOVE);
                return;
            }
        }

        if(out == 1) {
            // Now see if we have a straight shot to the right; might be far
            // if we have to go up to a coil or other end of line element.
            int across;
            for(int across = 1; gx+across < DISPLAY_MATRIX_X_SIZE; across++) {
                if(VALID_LEAF(DisplayMatrix[gx+across][gy])) {
                    SelectElement(gx+across, gy, SELECTED_LEFT);
                    return;
                }
                if(!DisplayMatrix[gx+across][gy]) break;
            }
        }
    }

    MoveCursorTopLeft();
}

//-----------------------------------------------------------------------------
// 鎷夌嚎杩炴帴锛圕ODESYS 寮忥級锛氭樉绀虹煩闃?(gx,gy) 澶勫彲鍙備笌杩炴帴鐨勫彾鍏冪礌銆?// 鎺掗櫎绌虹櫧鏍笺€佽蛋绾垮～鍏呮牸銆佹敞閲婁笌鍗犱綅绗︺€?//-----------------------------------------------------------------------------
ElemLeaf *Circuit::ConnectableLeafAt(int gx, int gy)
{
    if(gx < 0 || gy < 0 ||
        gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE)
    {
        return nullptr;
    }
    ElemLeaf *leaf = DisplayMatrix[gx][gy];
    if(!VALID_LEAF(leaf) || leaf == &DisplayMatrixFiller) return nullptr;
    int which = DisplayMatrixWhich[gx][gy];
    if(which == ELEM_COMMENT || which == ELEM_PLACEHOLDER) return nullptr;
    return leaf;
}

ElemLeaf *Circuit::NearestLeafInRow(int gx, int gy)
{
    if(gy < 0 || gy >= DISPLAY_MATRIX_Y_SIZE) return nullptr;
    for(int out = 0; out < DISPLAY_MATRIX_X_SIZE; out++) {
        if(gx - out >= 0 && ConnectableLeafAt(gx - out, gy))
            return DisplayMatrix[gx - out][gy];
        if(gx + out < DISPLAY_MATRIX_X_SIZE && ConnectableLeafAt(gx + out, gy))
            return DisplayMatrix[gx + out][gy];
    }
    return nullptr;
}

//-----------------------------------------------------------------------------
// 鍦ㄧ數璺爲涓€掑綊瀹氫綅鍙?seek 鐨勭洿鎺ョ埗瀹瑰櫒涓庝笅鏍囥€?//-----------------------------------------------------------------------------
BOOL Circuit::LocateLeafIn(int which, void *any, ElemLeaf *seek,
    int *pParentWhich, void **pParent, int *pIndex, int *pWhich)
{
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            for(int i = 0; i < s->count; i++) {
                if(s->contents[i].d.any == seek) {
                    *pParentWhich = which;
                    *pParent = s;
                    *pIndex = i;
                    *pWhich = s->contents[i].which;
                    return TRUEQ;
                }
                if(s->contents[i].which == ELEM_SERIES_SUBCKT ||
                    s->contents[i].which == ELEM_PARALLEL_SUBCKT)
                {
                    if(LocateLeafIn(s->contents[i].which, s->contents[i].d.any,
                        seek, pParentWhich, pParent, pIndex, pWhich))
                    {
                        return TRUEQ;
                    }
                }
            }
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            for(int i = 0; i < p->count; i++) {
                if(p->contents[i].d.any == seek) {
                    *pParentWhich = which;
                    *pParent = p;
                    *pIndex = i;
                    *pWhich = p->contents[i].which;
                    return TRUEQ;
                }
                if(p->contents[i].which == ELEM_SERIES_SUBCKT ||
                    p->contents[i].which == ELEM_PARALLEL_SUBCKT)
                {
                    if(LocateLeafIn(p->contents[i].which, p->contents[i].d.any,
                        seek, pParentWhich, pParent, pIndex, pWhich))
                    {
                        return TRUEQ;
                    }
                }
            }
            break;
        }
    }
    return FALSEQ;
}

BOOL Circuit::LocateLeaf(ElemLeaf *seek, int *pRung, int *pParentWhich,
    void **pParent, int *pIndex, int *pWhich)
{
    *pRung = -1;
    for(int i = 0; i < _plc->numRungs; i++) {
        if(LocateLeafIn(ELEM_SERIES_SUBCKT, _plc->rungs[i], seek,
            pParentWhich, pParent, pIndex, pWhich))
        {
            *pRung = i;
            return TRUEQ;
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// 鍙跺厓绱犲湪鏄剧ず鐭╅樀涓殑閿氱偣锛氭寜琛屼紭鍏堟壂鎻忥紝鍙栨渶涓娿€佹渶宸︾殑鐧昏鏍?// 锛堟寚浠ゆ柟鍧楀崰澶氳澶氬垪锛屾敞閲婂崰鏁磋锛夈€?//-----------------------------------------------------------------------------
BOOL Circuit::FindLeafAnchor(ElemLeaf *seek, int *gx, int *gy)
{
    for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
        for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
            if(DisplayMatrix[i][j] == seek) {
                *gx = i;
                *gy = j;
                return TRUEQ;
            }
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// 瀹氫綅锛氬鍣ㄤ笅鏍囬摼 -> 鍙跺厓绱狅紙浜ゅ弶寮曠敤 / 缂栬瘧璇婃柇鐨?璺冲埌閭ｄ釜鍏冧欢"锛夈€?// 涓嬫爣璇箟涓庢褰㈠浘 JSON 鐨?Leafs[j] 瀹屽叏涓€鑷?鈥斺€?SaveElemToBuffer 灏辨槸鎸?// contents[] 椤哄簭鍐?Leafs[] 鐨勶紝浜ゅ弶寮曠敤绱㈠紩涔熸槸鎸夊悓涓€濂椾笅鏍囬亶鍘?JSON 鐨勶紝
// 鎵€浠ヤ袱杈逛笉闇€瑕佸悇鑷淮鎶や竴濂?绗嚑涓厓浠?鐨勭害瀹氥€?// 鍗犱綅/濉厖/娉ㄩ噴涓嶆槸"鑳芥寚缁欎汉鐪嬬殑鍏冧欢"锛屼竴寰嬭烦杩囷紙涓?VALID_LEAF 鍚屽彛寰勶級銆?//-----------------------------------------------------------------------------
static BOOL IsRealLeafKind(int which)
{
    return which != ELEM_PLACEHOLDER && which != ELEM_PADDING &&
           which != ELEM_COMMENT;
}

static ElemLeaf *FirstRealLeafIn(int which, void *any)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        for(int i = 0; i < s->count; i++) {
            ElemLeaf *l = FirstRealLeafIn(s->contents[i].which, s->contents[i].d.any);
            if(l != nullptr) return l;
        }
    } else if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        for(int i = 0; i < p->count; i++) {
            ElemLeaf *l = FirstRealLeafIn(p->contents[i].which, p->contents[i].d.any);
            if(l != nullptr) return l;
        }
    } else if(IsRealLeafKind(which)) {
        return static_cast<ElemLeaf *>(any);
    }
    return nullptr;
}

static ElemLeaf *LeafByPathIn(int which, void *any, const int *steps, int n)
{
    if(n <= 0) return FirstRealLeafIn(which, any);
    int childWhich = 0;
    void *child = nullptr;
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        if(steps[0] < 0 || steps[0] >= s->count) return nullptr;
        childWhich = s->contents[steps[0]].which;
        child = s->contents[steps[0]].d.any;
    } else if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        if(steps[0] < 0 || steps[0] >= p->count) return nullptr;
        childWhich = p->contents[steps[0]].which;
        child = p->contents[steps[0]].d.any;
    } else {
        return nullptr;   // 鍙跺厓绱犳病鏈夊瓙瀹瑰櫒
    }
    if(n == 1) return FirstRealLeafIn(childWhich, child);
    return LeafByPathIn(childWhich, child, steps + 1, n - 1);
}

// 鍏冧欢鍚嶅啓鍏ワ細鎴柇鍒板鍣ㄩ暱搴?1锛屼笌 CopyMetaText 鍚屽彛寰勶紙绌哄悕涓嶅啓锛屼繚鐣欓粯璁わ級
static void SetLeafOperandName(char *dst, size_t n, const char *name)
{
    if(name == nullptr || name[0] == '\0') return;
    strncpy(dst, name, n - 1);
    dst[n - 1] = '\0';
}

BOOL Circuit::AddOperandAtCursor(const char *name)
{
    if(name == nullptr || name[0] == '\0') return FALSEQ;
    // 涓や釜闂搁棬閮藉紑锛堟渶甯歌鐨?鍦ㄧ嚎鍦堝墠闈㈠姞涓€涓Е鐐?锛夋椂浼樺厛瑙︾偣锛氭嫋鍙橀噺杩涙潵鍗佹湁
    // 鍏節鏄兂鍔犱竴涓潯浠讹紝鑰屼笉鏄敼杈撳嚭銆傚彧鏈夎Е鐐规彃涓嶈繘锛堝厜鏍囧湪姊骇鏈锛夋墠鎻掔嚎鍦堛€?    const bool asCoil = !CanInsertOther && CanInsertEnd;
    if(!CanInsertOther && !CanInsertEnd) {
        LdUtil::Error(Lang::Tr("杩欎釜浣嶇疆鏀句笉涓嬪厓浠讹細鍏堢偣涓€涓嬫绾ч噷鐨勭┖浣嶏紝鎴栨崲涓惤鐐瑰啀鎷栥€?));
        return FALSEQ;
    }
    // 鍥涗釜瀛楁閮借鏄惧紡缁欙細AllocLeaf 鏄８ malloc锛屾紡涓€涓氨鏄殢鏈哄€?    //锛坙oad 璺緞閭ｈ竟涓撻棬涓?娈嬬暀鐨勬部鏍囧織"鍐欒繃涓€鏉℃敞閲婏紝鏄悓涓€涓潙锛?    ElemLeaf *c = AllocLeaf();
    if(asCoil) {
        SetLeafOperandName(c->d.coil.name, sizeof(c->d.coil.name), name);
        c->d.coil.negated = FALSEQ;
        c->d.coil.setOnly = FALSEQ;
        c->d.coil.resetOnly = FALSEQ;
        c->d.coil.rising = FALSEQ;
        c->d.coil.falling = FALSEQ;
    } else {
        SetLeafOperandName(c->d.contacts.name, sizeof(c->d.contacts.name), name);
        c->d.contacts.negated = FALSEQ;
        c->d.contacts.rising = FALSEQ;
        c->d.contacts.falling = FALSEQ;
    }
    if(!AddLeaf(asCoil ? ELEM_COIL : ELEM_CONTACTS, c)) {
        UiPort::CheckFree(c);
        // 闂搁棬璇?鑳芥彃"銆佽惤鍒?AddLeaf 鍗村け璐ワ細鍏夋爣鍏跺疄涓嶅湪鍙彃鍏ョ殑鏍间笂锛堟病鏈夌敾甯?        // 甯冨眬鏃跺氨鏄繖绉嶆儏褰級銆?*涓嶈兘闈欓粯杩斿洖鍋?* 鈥斺€?鎷栦簡涓€涓嬩粈涔堥兘娌″彂鐢燂紝
        // 鐢ㄦ埛鍙兘鐚溿€傜粰涓€鍙ヨ兘鐓у仛鐨勬彁绀恒€?        LdUtil::Error(Lang::Tr("杩欎釜浣嶇疆鏀句笉涓嬪厓浠讹細鍏堢偣涓€涓嬫绾ч噷鐨勭┖浣嶏紝鎴栨崲涓惤鐐瑰啀鎷栥€?));
        return FALSEQ;
    }
    return TRUEQ;
}

void Circuit::RequestSelectByPath(int rung, const char *path)
{
    if(SelectElementByPath(rung, path)) {
        _pendSelRung = -1;
        _pendSelPath.clear();
        return;
    }
    // 鍛戒笉涓鍗婃槸"甯冨眬杩樻病绠?锛堟樉绀虹煩闃电┖鐫€锛夛紝鑰屼笉鏄矾寰勯潪娉曪細鎸傝捣鏉ワ紝
    // 涓嬩竴甯у竷灞€瀹屾垚鍚?ApplyPendingSelection 鍐嶈瘯涓€娆°€傝矾寰勭湡閿欐椂瀹冧細鍐嶅け璐?    // 涓€娆★紝浠ｄ环鍙槸鐧借瘯涓€杞?鈥斺€?姣?绗竴娆＄偣涓嶅姩銆佽鍐嶇偣涓€娆?濂姐€?    _pendSelRung = rung;
    _pendSelPath = path ? path : "";
}

void Circuit::ApplyPendingSelection(void)
{
    if(_pendSelRung < 0) return;
    const int rung = _pendSelRung;
    const std::string path = _pendSelPath;
    _pendSelRung = -1;
    _pendSelPath.clear();
    SelectElementByPath(rung, path.c_str());
}

BOOL Circuit::SelectElementByPath(int rung, const char *path)
{
    if(rung < 0 || rung >= _plc->numRungs || !_plc->rungs[rung]) return FALSEQ;
    int steps[16];
    int n = 0;
    for(const char *p = path; p != nullptr && *p != '\0' && n < 16;) {
        if(*p == '.' || *p == ' ') { p++; continue; }
        if(*p < '0' || *p > '9') return FALSEQ;   // 鍙涓嬫爣閾撅紝鍒殑閮芥槸鍧忚緭鍏?        int v = 0;
        while(*p >= '0' && *p <= '9') {
            v = v * 10 + (*p - '0');
            p++;
        }
        steps[n++] = v;
    }
    ElemLeaf *leaf = LeafByPathIn(ELEM_SERIES_SUBCKT, _plc->rungs[rung], steps, n);
    if(leaf == nullptr) return FALSEQ;
    int gx = 0;
    int gy = 0;
    if(!FindLeafAnchor(leaf, &gx, &gy)) return FALSEQ;
    // SelectElement 鑷甫"婊氬埌鍙"锛堝彂 ScrollSelectedIntoViewAfterNext锛?    SelectElement(gx, gy, SELECTED_LEFT);
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 鎷夌嚎杩炴帴鏍￠獙锛氫笉淇敼缁撴瀯锛屽彧杩斿洖 WIRE_* 浠ｇ爜銆?//-----------------------------------------------------------------------------
// 涓€涓瓙鐢佃矾閲岃繕鍓╁嚑涓湡瀹炲厓浠讹紙涓茶仈/骞惰仈閫掑綊锛涗换浣曠湡瀹炲彾璁?1锛夈€傝法姊骇鎼苟鑱?// 鏀矾鍓嶇敤瀹冨厹搴曪細鎼畬涓嶈兘鍓╅浂涓厓浠讹紝鍚﹀垯绋嬪簭閲屼細澶氬嚭涓€涓┖缃戠粶銆?static int CountLeavesIn(void *any, int which)
{
    if(any == nullptr) return 0;
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        int n = 0;
        for(int i = 0; i < s->count; i++)
            n += CountLeavesIn(s->contents[i].d.any, s->contents[i].which);
        return n;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        int n = 0;
        for(int i = 0; i < p->count; i++)
            n += CountLeavesIn(p->contents[i].d.any, p->contents[i].which);
        return n;
    }
    return 1;
}

int Circuit::WireConnectProbe(ElemLeaf *src, ElemLeaf *dst, BOOL allowCrossRung,
    BOOL keepSrc, BOOL wireStart)
{
    if(!src || !dst) return WIRE_INVALID;
    // 绾胯捣鎵嬫椂 src 鍙槸"璧锋墜鏍煎氨杩戣В鏋愬嚭鐨勫厓浠?锛岃惤鐐硅В鏋愬嚭鍚屼竴涓厓浠跺畬鍏ㄥ彲鑳?    //锛堟瘮濡傝惤鍦ㄥ苟鑱斿鎺ョ偣銆佽鍏冧欢鑷繁鐨勭嚎绔牸涓婏級鈥斺€旇繖姝ｆ槸"鍦ㄨ鍏冧欢鏃佹媺鍑烘柊
    // 鏀矾"鐨勬墜鍔匡紝涓嶈兘褰?鑷繁骞惰嚜宸?鎷掓帀銆傚厓浠惰捣鎵嬫槸绉诲姩璇箟锛宻rc==dst 鏃犳剰涔夈€?    if(!wireStart && src == dst) return WIRE_INVALID;

    int sr, dr, spw, dpw, si, di, sw, dw;
    void *sp = nullptr, *dp = nullptr;
    if(!LocateLeaf(src, &sr, &spw, &sp, &si, &sw)) return WIRE_INVALID;
    if(!LocateLeaf(dst, &dr, &dpw, &dp, &di, &dw)) return WIRE_INVALID;
    if(sw == ELEM_COMMENT || dw == ELEM_COMMENT ||
        sw == ELEM_PLACEHOLDER || dw == ELEM_PLACEHOLDER)
    {
        return WIRE_INVALID;
    }
    if(sr != dr) {
        // 璺ㄦ绾э細鎷夌嚎鎵嬪娍涓€寰嬩笉璁革紙閭ｆ槸"鍦ㄥ悓涓€涓綉缁滈噷鎺ョ嚎"锛屾帶鍒剁偣鍚搁檮鏈韩
        // 涔熷彧璁ゆ簮姊骇锛夛紱鍏冧欢鏈綋鎷栧姩鍏佽 鈥斺€?CODESYS 璇箟閲屾妸涓€涓厓浠朵粠鍒殑
        // 缃戠粶鎷栧埌鐩爣鍏冧欢涓?涓嬫柟锛屽氨鏄湪鐩爣缃戠粶閲岄暱鍑轰竴鏉″苟鑱旀敮璺€傚敮涓€鐨?        // 鍏滃簳锛氬埆鎶婃簮姊骇鎼┖锛堟惉瀹岄浂涓厓浠朵細鐣欎笅涓€涓┖缃戠粶锛夈€?        if(allowCrossRung == FALSEQ) return WIRE_CROSS_RUNG;
        if(keepSrc == FALSEQ &&
           CountLeavesIn(_plc->rungs[sr], ELEM_SERIES_SUBCKT) <= 1)
            return WIRE_CROSS_RUNG;
        // 鏄剧ず琛屾槸姊骇鍐呯殑缂栧彿锛岃法姊骇璋堜笉涓?鍚屼竴鑳介噺琛?锛岃烦杩囦笅闈㈢殑鍚屾帓鍒ゆ柇
    } else {
        // 閿氱偣鍚屼竴鏄剧ず琛岋細鍏冧欢璧锋墜锛濆凡鍦ㄤ竴鏉¤兘閲忕嚎涓婏紙闅愬紡涓茶仈锛夛紝鏃犻渶鎷夌嚎锛?        // 绾胯捣鎵嬶紳"鍦ㄨ鍏冧欢鏃佹柊寤哄苟鑱旇Е鐐规敮璺?鐨勬甯告墜鍔匡紝鏀捐锛堟柟浣嶇敱钀藉湴鎸?        // 鍑犱綍缁欙紝鍚屾帓钀界偣鎸備笅鏂癸級
        int sgx, sgy, dgx, dgy;
        if(!wireStart && FindLeafAnchor(src, &sgx, &sgy) &&
            FindLeafAnchor(dst, &dgx, &dgy) && sgy == dgy)
        {
            return WIRE_SAME_ROW;
        }
    }
    if(dpw == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(dp);
        if(p->count >= (MAX_ELEMENTS_IN_SUBCKT-1)) return WIRE_INVALID;
    }
    // 鍠傚吇骞惰仈涓嶆帴鍙楁柊鎴愬憳锛堝悓 AddLeaf / AddContactBranchAt 鐨勬嫤鎴紝鐞嗙敱瑙?    // AnchorInFeedParallel锛夛細鏀矾涓庢柟鍧楄緭鍏ュ紩鑴氫竴涓€瀵瑰簲锛屽鎸備竴鏉¤吙娌℃湁寮曡剼鍙帴锛?    // 鍙兘鐢绘垚鎮┖琛屻€傚垽鍦ㄨ繖閲岋紳棰勮锛堝厓浠舵嫋鍔?/ 鎷夌嚎鐨勮惤鐐瑰垽鎹級涓庤惤鍦?    //锛圛nsertAsParallelTo锛夊悓涓€鍙ｅ緞锛屼笉浼?棰勮璇寸豢銆佽惤鍦版病鍙嶅簲"銆?    if(AnchorInFeedParallel(dst)) return WIRE_INVALID;
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 鎷夌嚎杩炴帴锛氭妸 src 鎽樹笅骞舵彃涓?dst 鐨勫苟鑱旀敮璺紙above=TRUE 钀藉湪 dst 涓婃柟锛夈€?// 缁撴瀯閲嶆瀯鍏ㄩ儴澶嶇敤鏃㈡湁鍘熻锛堟憳闄?+ CollapseUnnecessarySubckts + 骞惰仈鍖呰９锛夛紝
// src 鍏冪礌鎸囬拡鐩存帴鎼Щ锛堟繁鎷疯礉涓嶉渶瑕侊紝鍘熷厓绱犱笉閲婃斁锛夈€?//-----------------------------------------------------------------------------
int Circuit::ConnectLeavesInParallel(ElemLeaf *src, ElemLeaf *dst, BOOL above,
    BOOL allowCrossRung, BOOL keepSrc)
{
    int rc = WireConnectProbe(src, dst, allowCrossRung, keepSrc);
    if(rc != WIRE_OK) return rc;

    int srcRung, srcParentWhich, srcIndex, srcWhich;
    void *srcParent = nullptr;
    if(!LocateLeaf(src, &srcRung, &srcParentWhich, &srcParent, &srcIndex, &srcWhich))
        return WIRE_INVALID;

    // 鎾ら攢鐐圭敱鍛戒护灞傝礋璐ｏ紙maincontrols 鐨勬嫋绾胯矾寰勫湪璋冪敤鍓?UndoRemember锛?
    // 1) 浠庡師鐖跺鍣ㄦ憳闄?src锛堜繚鐣欏厓绱犳湰浣擄紝涓嶉噴鏀撅級
    ForgetFromGrid(src);
    if(srcParentWhich == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(srcParent);
        memmove(&s->contents[srcIndex], &s->contents[srcIndex+1],
            (s->count - srcIndex - 1)*sizeof(s->contents[0]));
        (s->count)--;
    } else {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(srcParent);
        // 鎽樻帀鐨勮嫢鏄杺鍏绘敮璺殑鑵裤€佷笖杩欐潯鑵垮氨姝ょ┖鎺夛細鍏堟妸璇ュ紩鑴氱殑 $wf_ 杩樺師鎴愬疄鍙?        //锛圕trl+K 鐨勯€嗭級锛屼笌鍒犻櫎璺緞锛圖eleteOneSelected锛夊悓涓€鍒ゆ嵁銆備笉杩樺師锛屽苟鑱斿鍥?        // 涓茶仈鍚庨偅涓杺鍏讳綅鍐嶆病浜哄啓 鈥斺€?澶嶄綅绛夎緭鍏ヤ粠姝ゆ案杩滆涓嶅埌銆?        if(LegEmptiesWithout(p, srcIndex, src)) UnfeedPinForRemovedLeg(p, srcIndex);
        memmove(&p->contents[srcIndex], &p->contents[srcIndex+1],
            (p->count - srcIndex - 1)*sizeof(p->contents[0]));
        (p->count)--;
    }
    // 2) 鏀舵嫝鎽橀櫎鍚庡嚭鐜扮殑鍗曟垚鍛樺瓙鐢佃矾锛堝绌哄嚭鐨勫垎鏀級
    while(CollapseUnnecessarySubckts(ELEM_SERIES_SUBCKT, _plc->rungs[srcRung]))
        ;

    // 3)+4)+5) 鎻掍负 dst 鐨勫苟鑱旀敮璺苟閫変腑
    return InsertAsParallelTo(src, srcWhich, dst, above) ? WIRE_OK : WIRE_INVALID;
}

//-----------------------------------------------------------------------------
// 鎶?newLeaf 鎻掍负 dst 鐨勫苟鑱旀敮璺紙above=TRUE 钀藉湪 dst 涓婃柟锛夊苟閫変腑 newLeaf銆?// dst 鐖堕摼鍙兘鍒氱粡鍘嗚繃鏀舵嫝锛屾晠閲嶆柊瀹氫綅鍚庡啀鎻掑叆銆?//-----------------------------------------------------------------------------
BOOL Circuit::InsertAsParallelTo(ElemLeaf *newLeaf, int newWhich, ElemLeaf *dst,
    BOOL above)
{
    // 鍠傚吇骞惰仈涓嶆帴鍙楁柊鎴愬憳锛堢悊鐢辫 AnchorInFeedParallel锛夈€傚敮涓€鐨勮惤鐐瑰氨鏄厓浠舵嫋鍔?/
    // 宸ュ叿绠辨嫋鏀剧殑骞惰仈鏂逛綅锛岄瑙堝凡鍦?WireConnectProbe / CanInsertAtSpot 閲屽悓姝ユ嫆鏀躲€?    if(AnchorInFeedParallel(dst)) return FALSEQ;
    int dstRung, dstParentWhich, dstIndex, dstWhich;
    void *dstParent = nullptr;
    if(!LocateLeaf(dst, &dstRung, &dstParentWhich, &dstParent, &dstIndex, &dstWhich))
        return FALSEQ;

    if(dstParentWhich == ELEM_SERIES_SUBCKT) {
        // dst 鍦ㄤ覆鑱旂數璺腑锛氬師鍦板寘涓€灞傚苟鑱?[newLeaf, dst]
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(dstParent);
        ElemSubcktParallel *p = AllocSubcktParallel();
        p->count = 2;
        int t = above ? 0 : 1;
        p->contents[t].which = newWhich;
        p->contents[t].d.leaf = newLeaf;
        p->contents[1-t].which = s->contents[dstIndex].which;
        p->contents[1-t].d.any = s->contents[dstIndex].d.any;
        s->contents[dstIndex].which = ELEM_PARALLEL_SUBCKT;
        s->contents[dstIndex].d.parallel = p;
    } else {
        // dst 鐩存帴鏄苟鑱旀垚鍛橈細newLeaf 浣滀负鐩搁偦鍒嗘敮鎻掑叆
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(dstParent);
        int j = dstIndex + (above ? 0 : 1);
        memmove(&p->contents[j+1], &p->contents[j],
            (p->count - j)*sizeof(p->contents[0]));
        p->contents[j].which = newWhich;
        p->contents[j].d.leaf = newLeaf;
        (p->count)++;
    }

    // 鍏夋爣璺熼殢鏂板厓浠讹紝鍒锋柊鑿滃崟鍙敤鎬?    Selected = newLeaf;
    SelectedWhich = newWhich;
    newLeaf->selectedState = SELECTED_LEFT;
    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 绌虹櫧鏍艰惤鐐圭殑骞惰仈閿氱偣锛氬悓鍒椾笂涓嬫壂鎻忔渶杩戠殑鍏冧欢锛堝彇鏇磋繎鑰咃紝绛夎窛鍙栦笅鏂癸級锛?// 椤讳笌 src 鍚屾绾с€傛柊鏀矾鏂逛綅鐢辫惤鐐圭浉瀵归敋鐐圭殑鍑犱綍浣嶇疆鍐冲畾銆?//-----------------------------------------------------------------------------
int Circuit::WireAnchorForCell(ElemLeaf *src, int gx, int gy,
    ElemLeaf **pAnchor, BOOL *pAbove)
{
    *pAnchor = nullptr;
    *pAbove = FALSEQ;
    if(!src || gx < 0 || gy < 0 ||
        gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE)
    {
        return WIRE_INVALID;
    }

    // 鍚屽垪涓婁笅鎵弿鏈€杩戠殑鍙繛鎺ュ厓浠讹細cands[0]=涓嬫柟銆乧ands[1]=涓婃柟
    ElemLeaf *cands[2] = { nullptr, nullptr };
    int dist[2] = { 0, 0 };
    for(int j = gy + 1; j < DISPLAY_MATRIX_Y_SIZE; j++) {
        ElemLeaf *c = ConnectableLeafAt(gx, j);
        if(c) { cands[0] = c; dist[0] = j - gy; break; }
    }
    for(int j = gy - 1; j >= 0; j--) {
        ElemLeaf *c = ConnectableLeafAt(gx, j);
        if(c) { cands[1] = c; dist[1] = gy - j; break; }
    }
    if(!cands[0] && !cands[1]) {
        // 钀界偣鏁村垪閮芥病鏈夊厓浠讹紙濡傛嫋鍒版绾у彸渚х┖鐧?鍙虫瘝绾块檮杩戯級锛?        // 浠?src 鑷韩涓洪敋鐐癸紝鍦ㄥ叾澶栦晶鎷栧嚭鏂版敮璺?        int sgx2 = 0, sgy2 = 0;
        if(FindLeafAnchor(src, &sgx2, &sgy2))
            *pAbove = (gy < sgy2) ? TRUEQ : FALSEQ;
        *pAnchor = src;
        return WIRE_OK;
    }

    int srcRung, spw, si, sw;
    void *sp = nullptr;
    if(!LocateLeaf(src, &srcRung, &spw, &sp, &si, &sw)) return WIRE_INVALID;

    // 閫夐敋鐐癸細浼樺厛涓?src 鍚屾绾х殑鍊欓€夛紙涓嬫柟浼樺厛锛夛紱娌℃湁鍚屾绾у€欓€?鈫?璺ㄦ绾?    int ar, apw, ai, aw;
    void *ap = nullptr;
    ElemLeaf *pick = nullptr;
    for(int k = 0; k < 2; k++) {
        if(!cands[k]) continue;
        if(LocateLeaf(cands[k], &ar, &apw, &ap, &ai, &aw) && ar == srcRung) {
            pick = cands[k];
            break;
        }
    }
    if(!pick) {
        // 娌℃湁鍚屾绾у€欓€夛細璺ㄦ绾ф媺绾匡紝鏄庣‘鎶ラ敊锛堣嫢涓や釜鍊欓€夊垎灞炰笉鍚屾绾э紝
        // 鍙栨洿杩戣€呮姤閿欐洿璐磋繎鐢ㄦ埛棰勬湡锛?        if(cands[0] && cands[1] && dist[1] < dist[0])
            return LocateLeaf(cands[1], &ar, &apw, &ap, &ai, &aw)
                ? WIRE_CROSS_RUNG : WIRE_INVALID;
        return WIRE_CROSS_RUNG;
    }

    // 鏂版敮璺柟浣嶇敱钀界偣鐩稿閿氱偣鐨勫嚑浣曚綅缃喅瀹氾紙钀界偣鍦ㄩ敋鐐逛笅鏂?鈫?鎸備笅渚э級
    int agx = 0, agy = 0;
    if(FindLeafAnchor(pick, &agx, &agy))
        *pAbove = (gy < agy) ? TRUEQ : FALSEQ;
    else
        *pAbove = FALSEQ;
    *pAnchor = pick;
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 鍦ㄩ敋鐐瑰厓浠舵梺鎸備竴鏉℃柊瑙︾偣鏀矾锛堝父寮€瑙︾偣锛岄粯璁ゅ悕鐣欑┖鍗???? 鍗犱綅锛屼笌宸ュ叿绠辨彃鍏?// 涓€鑷达級銆傝繖鏄墎骞虫绾т笂鍒涘缓绗竴鏉″苟鑱旀敮璺殑鈥滄媺绾垮埌绌虹櫧澶勨€濇墜鍔裤€?//-----------------------------------------------------------------------------
int Circuit::AddContactBranchAt(ElemLeaf *anchor, BOOL above)
{
    if(!anchor) return WIRE_INVALID;
    // 鍠傚吇骞惰仈涓嶆帴鍙楁柊鎴愬憳锛堝悓 AddLeaf 鐨勬嫤鎴紝鐞嗙敱瑙?AnchorInFeedParallel锛?    if(AnchorInFeedParallel(anchor)) {
        LdUtil::Error(Lang::Tr(
            "杩欓噷涓嶈兘鍔犲苟鑱旀敮璺細杩欐槸鍠傚吇骞惰仈锛圔OOL 鍙傛暟鍙樿繛绾匡級锛屾敮璺繀椤?
            "涓庢柟鍧楄緭鍏ュ紩鑴氫竴涓€瀵瑰簲銆傝鐐归€夊紩鑴氫笂鐨勭嚎鎸?Ctrl+K 鎻掑叆瑙︾偣銆?));
        return WIRE_INVALID;
    }

    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = FALSEQ;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;

    // 鎾ら攢鐐圭敱鍛戒护灞傝礋璐ｏ紙maincontrols 鐨勬嫋绾胯矾寰勫厛 UndoRemember锛岃彍鍗曡矾寰勮蛋
    // CHANGING_PROGRAM锛夆€斺€?杩欓噷鍐嶅帇涓€娆′細璁╀竴娆℃彃鍏ュ帇涓や釜蹇収锛岀敤鎴锋寜涓€娆?    // Ctrl+Z 鐪嬬潃"娌″弽搴?锛岃鎸変袱娆℃墠鑳介€€鍥炰笂涓€姝ャ€?    if(!InsertAsParallelTo(c, ELEM_CONTACTS, anchor, above)) {
        UiPort::CheckFree(c);
        return WIRE_INVALID;
    }
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 鍦ㄩ敋鐐瑰厓浠舵梺鎸備竴鏉＄函鐭帴鏀矾锛欵LEM_SHORT 鍦ㄧ紪璇戞湡灏辨槸"鐩撮€?锛坕ntcode 閲?// 涓嶅彂浠讳綍 Op锛夛紝鎵€浠ヨ繖鏉℃敮璺瓑浠蜂簬 CODESYS 閲屼粠缃戠粶绾挎媺鍒扮綉缁滅嚎鐨勯偅鏍硅繛绾裤€?//-----------------------------------------------------------------------------
int Circuit::AddShortBranchAt(ElemLeaf *anchor, BOOL above)
{
    if(!anchor) return WIRE_INVALID;
    // 鍠傚吇骞惰仈涓嶆帴鍙楁柊鎴愬憳锛堝悓 AddLeaf 鐨勬嫤鎴紝鐞嗙敱瑙?AnchorInFeedParallel锛?    if(AnchorInFeedParallel(anchor)) {
        LdUtil::Error(Lang::Tr(
            "杩欓噷涓嶈兘鍔犲苟鑱旀敮璺細杩欐槸鍠傚吇骞惰仈锛圔OOL 鍙傛暟鍙樿繛绾匡級锛屾敮璺繀椤?
            "涓庢柟鍧楄緭鍏ュ紩鑴氫竴涓€瀵瑰簲銆傝鐐归€夊紩鑴氫笂鐨勭嚎鎸?Ctrl+K 鎻掑叆瑙︾偣銆?));
        return WIRE_INVALID;
    }

    // 鎾ら攢鐐圭敱鍛戒护灞傝礋璐ｏ紙鍚?AddContactBranchAt锛?    ElemLeaf *s = AllocLeaf();
    if(!InsertAsParallelTo(s, ELEM_SHORT, anchor, above)) {
        UiPort::CheckFree(s);
        return WIRE_INVALID;
    }
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 缃戠粶鑿滃崟锛氫互鍏夋爣閫変腑鐨勫厓浠朵负閿氱偣鎻掍竴鏉″苟鑱旇Е鐐规敮璺紙CODESYS 鐨?鎻掑叆鍒嗘敮/
// 鍦ㄤ笂闈㈡彃鍏ュ垎鏀?鎻掑叆骞惰仈涓婁笅瑙︾偣"锛岃繃鍘诲彧鏈夐紶鏍囨媺绾夸竴涓叆鍙ｏ級銆?//-----------------------------------------------------------------------------
int Circuit::InsertBranchHere(BOOL above, BOOL negated)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) {
        LdUtil::Error(Lang::Tr("璇峰厛閫変腑涓€涓厓浠讹紝鍐嶅湪鍏朵笂/涓嬫彃鍏ュ苟鑱旀敮璺€?));
        return WIRE_INVALID;
    }
    int gx, gy;
    if(!FindSelected(&gx, &gy)) {
        LdUtil::Error(Lang::Tr("鏃犳硶瀹氫綅閫変腑鍏冧欢銆?));
        return WIRE_INVALID;
    }
    ElemLeaf *anchor = ConnectableLeafAt(gx, gy);
    if(!anchor) anchor = Selected;
    // 鍠傚吇骞惰仈涓嶆帴鍙楁柊鎴愬憳锛堝悓 AddLeaf 鐨勬嫤鎴紝鐞嗙敱瑙?AnchorInFeedParallel锛?    if(AnchorInFeedParallel(anchor)) {
        LdUtil::Error(Lang::Tr(
            "杩欓噷涓嶈兘鍔犲苟鑱旀敮璺細杩欐槸鍠傚吇骞惰仈锛圔OOL 鍙傛暟鍙樿繛绾匡級锛屾敮璺繀椤?
            "涓庢柟鍧楄緭鍏ュ紩鑴氫竴涓€瀵瑰簲銆傝鐐归€夊紩鑴氫笂鐨勭嚎鎸?Ctrl+K 鎻掑叆瑙︾偣銆?));
        return WIRE_INVALID;
    }

    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = negated;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;

    // 鎾ら攢鐐圭敱鍛戒护灞傝礋璐ｏ紙鍚?AddContactBranchAt锛氫袱涓彍鍗曞叆鍙ｉ兘璧?CHANGING_PROGRAM锛?    if(!InsertAsParallelTo(c, ELEM_CONTACTS, anchor, above)) {
        UiPort::CheckFree(c);
        return WIRE_INVALID;
    }
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// CODESYS 寮忔彃鍏ョ偣锛堝厓浠舵湰浣撴嫋鍔?/ 宸ュ叿绠甭峰彉閲忚〃鎷栨斁鐨勮惤鐐癸級锛氬彧璇绘帰娴嬨€?// 鍑犱綍涓?MoveCursorNear 閫愭潯瀵瑰簲 鈥斺€?鐢辫繎鍒拌繙鐪?宸?鍙?涓?涓嬶紝out==1 鏃跺啀鐪嬪彸渚?// 鐩撮€?鈥斺€?杩欐牱"棰勮璇寸豢 鈬?鏉炬墜鐪熻惤鍦ㄩ偅閲?涓よ竟澶╃劧涓€鑷达細LEFT/RIGHT 鐨勮惤鍦板氨鏄?// DragMoveSelectedElement 鍐呴儴鍐嶈蛋涓€閬?MoveCursorNear 鐨勫悓涓€濂楅敋瀹氥€?//-----------------------------------------------------------------------------
BOOL Circuit::ProbeInsertSpot(int gx, int gy, int cursorX, ElemLeaf **pTarget, int *pState,
    int *pAnchorGx, int *pAnchorGy)
{
    if(pTarget) *pTarget = nullptr;
    if(pState) *pState = SELECTED_NONE;
    if(pAnchorGx) *pAnchorGx = -1;
    if(pAnchorGy) *pAnchorGy = -1;
    if(gx < 0 || gy < 0 ||
        gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE)
    {
        return FALSEQ;
    }
    // 鍛戒腑鍥炶皟锛氱洰鏍囨牸 (hx,hy) + 鎻掑叆鏂逛綅锛堟柊鍏冧欢钀藉湪鐩爣鍏冧欢鐨勫摢涓€渚э級
    auto hit = [&](int hx, int hy, int state) -> BOOL {
        if(pTarget) *pTarget = DisplayMatrix[hx][hy];
        if(pState) *pState = state;
        if(pAnchorGx) *pAnchorGx = hx;
        if(pAnchorGy) *pAnchorGy = hy;
        return TRUEQ;
    };
    // 涓?MoveCursorMouseClick 鍚屾锛氶紶鏍囨钀藉湪鐩爣鍏冧欢鏍煎唴鏃舵寜鏍煎唴宸?鍙冲崐鍖?    // 鍐冲畾鎻掑埌涔嬪墠杩樻槸涔嬪悗锛堝厓浠跺彸渚ф帴绾垮尯鐐瑰嚮 鈫?LEFT锛屽乏渚?鈫?RIGHT 澶弽鐩磋锛?    // 鏁呬笌鐐瑰嚮閫夊厓浠跺悓涓€鍙ｅ緞锛氬亸宸﹀崐 鈫?LEFT銆佸亸鍙冲崐 鈫?RIGHT锛夈€傛病鏈夐紶鏍?    // 妯潗鏍囷紙cursorX<0锛屽鍙橀噺琛ㄩ敭鐩樿矾寰勶級鏃堕€€鍥?SELECTED_RIGHT銆?    if(VALID_LEAF(DisplayMatrix[gx][gy])) {
        int state = SELECTED_RIGHT;
        if(cursorX >= 0) {
            const int cellL = CellLeftPx(gx, gy);
            if(int(cursorX) - cellL < CellWidthPx(gx, gy)/2)
                state = SELECTED_LEFT;
        }
        return hit(gx, gy, state);
    }
    for(int out = 0; out < 8; out++) {
        if(gx - out >= 0 && VALID_LEAF(DisplayMatrix[gx-out][gy]))
            return hit(gx-out, gy, SELECTED_RIGHT);
        if(gx + out < DISPLAY_MATRIX_X_SIZE && VALID_LEAF(DisplayMatrix[gx+out][gy]))
            return hit(gx+out, gy, SELECTED_LEFT);
        if(gy - out >= 0 && VALID_LEAF(DisplayMatrix[gx][gy-out]))
            return hit(gx, gy-out, SELECTED_BELOW);
        if(gy + out < DISPLAY_MATRIX_Y_SIZE && VALID_LEAF(DisplayMatrix[gx][gy+out]))
            return hit(gx, gy+out, SELECTED_ABOVE);
        if(out == 1) {
            // 涓?MoveCursorNear 鍚屾锛氬彸渚у彲鑳介殧寰堣繙鎵嶆湁鏀跺熬鍏冧欢锛堢嚎鍦堢瓑锛?            for(int across = 1; gx+across < DISPLAY_MATRIX_X_SIZE; across++) {
                if(VALID_LEAF(DisplayMatrix[gx+across][gy]))
                    return hit(gx+across, gy, SELECTED_LEFT);
                if(!DisplayMatrix[gx+across][gy]) break;
            }
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// 璇ョ被鍨嬭蛋鍝釜鎻掑叆闂搁棬锛氶€愪釜瀵圭収鍚?AddXxx 鍏ュ彛鐨勫畧鍗紙涓婇潰閭ｄ竴涓?// if(!CanInsertOther/End) return 鈥斺€?鏂板鎻掑叆绫诲瀷鏃朵袱澶勫悓姝ワ級銆?//-----------------------------------------------------------------------------
static BOOL NeedsInsertEndGate(int which)
{
    switch(which) {
    case ELEM_COIL: case ELEM_RES: case ELEM_RS:
    case ELEM_JMP: case ELEM_LBL: case ELEM_RET:
    case ELEM_SHIFT_REGISTER: case ELEM_LOOK_UP_TABLE: case ELEM_MOVE:
    case ELEM_CTC:
    case ELEM_ADD: case ELEM_SUB: case ELEM_MUL: case ELEM_DIV: case ELEM_MOD:
    case ELEM_NEG: case ELEM_AND: case ELEM_OR: case ELEM_XOR: case ELEM_NOT:
    case ELEM_SHL: case ELEM_SHR: case ELEM_ROL: case ELEM_ROR:
        return TRUEQ;
    default:
        // 鍏朵綑锛堣Е鐐?瀹氭椂鍣?姣旇緝/璁℃暟鍣?CTU路CTD/浼烘湇/ST_CALL鈥︼級璧?CanInsertOther
        return FALSEQ;
    }
}

BOOL Circuit::CanInsertAtSpot(ElemLeaf *target, int state, int which)
{
    if(target == nullptr) return FALSEQ;
    if(state != SELECTED_LEFT && state != SELECTED_RIGHT &&
        state != SELECTED_ABOVE && state != SELECTED_BELOW)
    {
        return FALSEQ;
    }
    if(which <= 0 || which == ELEM_PLACEHOLDER || which == ELEM_PADDING ||
        which == ELEM_COMMENT)
    {
        return FALSEQ;
    }
    int agx = 0, agy = 0;
    if(!FindLeafAnchor(target, &agx, &agy)) return FALSEQ;

    if(state == SELECTED_ABOVE || state == SELECTED_BELOW) {
        // 骞惰仈鏂逛綅涓嶇湅 END/OTHER 闂搁棬锛氫袱鏉¤惤鍦拌矾寰勯兘涓庡畠鏃犲叧 鈥斺€?鍏冧欢鎷栧姩璧?        // DragMoveToParallel锛堢害鏉熷湪 WireConnectProbe锛氬悓姊骇銆佷笉鍚屾樉绀鸿锛?        // 鐢?DrawWidget 渚ф寜鎷栧姩婧愯ˉ鍏咃級锛屽伐鍏风/鍙橀噺琛ㄨ蛋 InsertLeafAsParallelTo
        //锛堜换浣曠湡瀹炲彾閮借兘鎸傦級銆傜収闂搁棬鍒や細鎶?鐪熻兘鎻?鐨勫苟鑱旇惤鐐规爣鎴?鉀斻€?        // 渚嬪锛氬杺鍏诲苟鑱旂殑鎴愬憳杩?骞惰仈鑵?涔熸寕涓嶄笂锛圛nsertAsParallelTo 浼氭嫆锛夛紝
        // 棰勮瑕佺収钀藉湴鍙ｅ緞缁?鉀旓紝涓嶈兘鏀捐涔嬪悗浠€涔堥兘涓嶅彂鐢熴€?        if(AnchorInFeedParallel(target)) return FALSEQ;
        return TRUEQ;
    }

    // 涓存椂鎶婇€変腑鎸囧悜杩欎釜鎻掑叆鐐归棶涓€娆￠椄闂紙WhatCanWeDoFromCursorAndTopology 鍙湅
    // Selected / SelectedWhich / selectedState 涓夎€咃級锛岄殢鍚庢妸鐜板満瀹屾暣鎭㈠ 鈥斺€?    // 棰勮闃舵涓嶈浜х敓"绉诲姩鍏夋爣/鏀归€変腑"鐨勫壇浣滅敤銆傛湯灏炬寜鎭㈠鍚庣殑鐜板満鍐嶇畻涓€娆★紝
    // 鑿滃崟浣胯兘涓嶄細鍋滃湪璇曟帰鎬佷笂銆?    ElemLeaf *savedSel = Selected;
    const int savedWhich = SelectedWhich;
    const BOOL savedEnd = CanInsertEnd;
    const BOOL savedOther = CanInsertOther;
    const BOOL savedComment = CanInsertComment;
    const int savedState = target->selectedState;

    Selected = target;
    SelectedWhich = DisplayMatrixWhich[agx][agy];
    target->selectedState = state;
    WhatCanWeDoFromCursorAndTopology();
    const BOOL ok = NeedsInsertEndGate(which) ? CanInsertEnd : CanInsertOther;

    Selected = savedSel;
    SelectedWhich = savedWhich;
    CanInsertEnd = savedEnd;
    CanInsertOther = savedOther;
    CanInsertComment = savedComment;
    target->selectedState = savedState;
    WhatCanWeDoFromCursorAndTopology();
    return ok;
}

BOOL Circuit::SelectInsertSpotAt(int gx, int gy)
{
    ElemLeaf *target = nullptr;
    int state = SELECTED_NONE;
    int agx = -1, agy = -1;
    if(!ProbeInsertSpot(gx, gy, -1, &target, &state, &agx, &agy)) return FALSEQ;
    if(target == nullptr) return FALSEQ;
    SelectElement(agx, agy, state);
    return TRUEQ;
}

BOOL Circuit::DragMoveToParallel(ElemLeaf *src, ElemLeaf *dst, BOOL above, BOOL copy)
{
    if(!src || !dst || src == dst) return FALSEQ;
    // 鍏冧欢鏈綋鎷栧姩鏄厑璁歌法姊骇鐨勶紙鎶婂埆澶勭殑鍏冧欢鎷栧埌鐩爣涓?涓嬫柟褰撳苟鑱旀敮璺級锛?    // 澶嶅埗涓嶅姩婧愬厓浠讹紝keepSrc=copy 鈥斺€?璺ㄦ绾у鍒朵笉浼氭妸婧愭绾ф惉绌恒€?    if(WireConnectProbe(src, dst, TRUEQ, copy) != WIRE_OK) return FALSEQ;

    if(copy == FALSEQ)
        return ConnectLeavesInParallel(src, dst, above, TRUEQ, FALSEQ) == WIRE_OK;

    // 澶嶅埗锛氬厠闅嗕竴浠藉啀鎸備笂鍘伙紙婧愪繚鎸佷笉鍔級銆傚簭鍒楀寲鈫掑弽搴忓垪鍖栨部鐢ㄥ壀璐存澘杞借嵎锛?    // 涓?PasteElement 鍚屼竴鏉¤矾锛涢噸鍚嶉伩璁╁鍏嬮殕浠跺悓鏍风敓鏁堛€?    int agx = 0, agy = 0;
    int srcWhich = 0;
    if(FindLeafAnchor(src, &agx, &agy)) srcWhich = DisplayMatrixWhich[agx][agy];
    SaveElemToBuffer(_selectBuffer, srcWhich, src, 0);
    void *any = nullptr;
    if(!LoadLeafFromBuffer(_selectBuffer, &any) || any == nullptr) return FALSEQ;
    ElemLeaf *clone = static_cast<ElemLeaf *>(any);
    const int watch = _selectBuffer["Type"].toInt();
    RenameConflictingNames(watch, clone);
    if(!InsertAsParallelTo(clone, watch, dst, above)) {
        UiPort::CheckFree(clone);
        return FALSEQ;
    }
    return TRUEQ;
}

BOOL Circuit::InsertLeafAsParallelTo(ElemLeaf *target, BOOL above, int which, ElemLeaf *leaf)
{
    if(target == nullptr || leaf == nullptr) return FALSEQ;
    if(which <= 0 || which == ELEM_PLACEHOLDER || which == ELEM_PADDING ||
        which == ELEM_COMMENT)
    {
        UiPort::CheckFree(leaf);
        return FALSEQ;
    }
    // 鎺ョ leaf 鐨勬墍鏈夋潈锛堝け璐ユ椂鍦ㄨ繖閲岄噴鏀撅紝璋冪敤鏂逛笉鍐嶆寔鏈夛級
    if(!InsertAsParallelTo(leaf, which, target, above)) {
        UiPort::CheckFree(leaf);
        return FALSEQ;
    }
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 閫変腑 ST_CALL 鎸囦护鐩掔殑鏄犲皠缁存姢锛?//   UpdateStCallParams 鈥斺€?鎸?ST 鐩綍閲屽綋鍓嶇殑褰㈠弬琛ㄥ墧闄ゅ凡涓嶅瓨鍦ㄧ殑褰㈠弬锛涙柊褰㈠弬
//     **涓嶉濉?*瀹炲弬锛堢┖ = 鏈繛鎺ワ紝杩炴帴鍏崇郴鍙湪鐢ㄦ埛鏄惧紡濉€煎悗瀛樺湪锛夛紱
//   PruneStCallParams 鈥斺€?鍙墧闄ゅ疄鍙備负绌虹殑鏄犲皠椤广€?// 涓よ€呴兘鍙姩 mapping 瀛楃涓诧紝涓嶆敼鐢佃矾鎷撴墤銆傝繑鍥炴敼鍔ㄦ潯鏁帮紝-1 琛ㄧず涓嶉€傜敤銆?//-----------------------------------------------------------------------------
static QMap<QString, QString> SplitStCallMapping(const char *mapping)
{
    QMap<QString, QString> out;
    for(const QString &pair :
        QString::fromUtf8(mapping).split(',', Qt::SkipEmptyParts)) {
        const int eq = pair.indexOf('=');
        if(eq > 0)
            out.insert(pair.left(eq).trimmed(), pair.mid(eq + 1).trimmed());
    }
    return out;
}

static QString JoinStCallMapping(const QMap<QString, QString> &m)
{
    QStringList parts;
    for(auto it = m.constBegin(); it != m.constEnd(); ++it)
        parts << (it.key() + QLatin1Char('=') + it.value());
    return parts.join(QLatin1Char(','));
}

int Circuit::UpdateStCallParams()
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL ||
        Selected->selectedState == SELECTED_NONE)
    {
        LdUtil::Error(Lang::Tr("璇峰厛閫変腑涓€涓?ST 鎸囦护鐩掋€?));
        return -1;
    }
    ElemLeaf *box = Selected;
    const QString pou = QString::fromUtf8(box->d.stCall.pou);
    if(pou.isEmpty()) {
        LdUtil::Error(Lang::Tr("璇ユ寚浠ょ洅灏氭湭閰嶇疆 POU锛岃鍏堝弻鍑诲畬鎴愰厤缃€?));
        return -1;
    }
    const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
    const StCallPouInfo *info = nullptr;
    for(int i = 0; i < cat.count(); i++) {
        if(cat[i].name == pou) { info = &cat[i]; break; }
    }
    if(!info) {
        LdUtil::Error(Lang::Tr("ST 鐩綍涓壘涓嶅埌璇?POU锛屾棤娉曟洿鏂板舰鍙傘€?));
        return -1;
    }

    QMap<QString, QString> m = SplitStCallMapping(box->d.stCall.mapping);
    QSet<QString> formals;
    int changed = 0;
    // 鏂板舰鍙備竴寰?*涓嶉濉疄鍙?*锛堢┖ = 鏈繛鎺ワ紝IEC 璇箟锛涢粯璁ゅ€肩敱 POU 鐨勫舰鍙傚０鏄?    // 缁欏嚭锛夈€傚巻鍙蹭笂鍔熻兘鍧楄緭鍏ヤ細棰勫～ "$wf_<瀹炰緥>_<褰㈠弬>" 杩欎釜鍠傚吇涓存椂鐨?鈥斺€?娌′汉
    // 鍠傚吇鏃跺畠鎭?0锛岀瓑浜庢妸"榛樿鍊?闈欓粯鎹㈡垚 0銆傚杺鍏荤収鏍疯兘鍔狅細閭ｄ釜浣嶇敱
    // AddStCallInputBranch 鐜板彇鐜板～銆?    const auto addFormals = [&](const QStringList &list) {
        for(const QString &f : list) formals.insert(f);
    };
    addFormals(info->inputs);
    addFormals(info->inOuts);
    addFormals(info->outputs);
    for(auto it = m.constBegin(); it != m.constEnd(); ++it)
        if(!formals.contains(it.key())) ++changed;
    for(const QString &f : m.keys())
        if(!formals.contains(f)) m.remove(f);

    if(changed == 0) return 0;
    const QString next = JoinStCallMapping(m);
    if(next.size() >= ST_CALL_MAPPING_LEN) {
        LdUtil::Error(Lang::Tr("ST_CALL 鏄犲皠鎬婚暱瓒呴檺锛屾洿鏂版湭搴旂敤銆?));
        return -1;
    }
    UndoRemember();
    strncpy(box->d.stCall.mapping, next.toUtf8().constData(),
            ST_CALL_MAPPING_LEN - 1);
    box->d.stCall.mapping[ST_CALL_MAPPING_LEN - 1] = '\0';
    return changed;
}

int Circuit::PruneStCallParams()
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL ||
        Selected->selectedState == SELECTED_NONE)
    {
        LdUtil::Error(Lang::Tr("璇峰厛閫変腑涓€涓?ST 鎸囦护鐩掋€?));
        return -1;
    }
    ElemLeaf *box = Selected;
    QMap<QString, QString> m = SplitStCallMapping(box->d.stCall.mapping);
    int removed = 0;
    for(const QString &f : m.keys()) {
        if(m.value(f).isEmpty()) { m.remove(f); ++removed; }
    }
    if(removed == 0) return 0;
    UndoRemember();
    const QString next = JoinStCallMapping(m);
    strncpy(box->d.stCall.mapping, next.toUtf8().constData(),
            ST_CALL_MAPPING_LEN - 1);
    box->d.stCall.mapping[ST_CALL_MAPPING_LEN - 1] = '\0';
    return removed;
}

// 閫変腑鐨?ST_CALL 鐨勮璋?POU 鍚嶏細鍙抽敭"缂栬緫婧愮爜锛堝埌涓嬩竴灞傦級"鍙栭挬瀛愬弬鏁扮敤銆?// 鏃犻€変腑銆侀€変腑鐨勪笉鏄?ST_CALL 鎴栫洅瀛愯繕娌￠厤缃繃 POU 閮借繑鍥炵┖涓层€?QString Circuit::SelectedStCallPou(void) const
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL) return QString();
    return QString::fromUtf8(Selected->d.stCall.pou);
}

// 鍒囨崲閫変腑 ST_CALL 鐨?闅愯棌榛樿鍙傛暟"鏄剧ず寮€鍏筹紙鏂瑰潡鍙敾甯﹀疄鍙傜殑褰㈠弬琛岋級銆?// 绾樉绀哄睘鎬э紝浣嗛殢鍏冧欢钀界洏/鍙挙閿€ 鈥斺€?鎵€浠ョ収鏀圭▼搴忕殑瑙勭煩璧?UndoRemember銆?int Circuit::ToggleStCallHideDefault(void)
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL ||
        Selected->selectedState == SELECTED_NONE)
    {
        LdUtil::Error(Lang::Tr("璇峰厛閫変腑涓€涓?ST 鎸囦护鐩掋€?));
        return -1;
    }
    UndoRemember();
    ElemLeaf *box = Selected;
    box->d.stCall.hideUnused = box->d.stCall.hideUnused ? FALSEQ : TRUEQ;
    return box->d.stCall.hideUnused ? 1 : 0;
}

// 璁剧疆杈撳嚭杩炴帴锛圕ODESYS: Set Output Connection / Ctrl+W锛夛細閫夎皟鐢ㄧ洅鐨勫摢涓?// BOOL 杈撳嚭寮曡剼褰撲綔鏈骇姊骇鐨勮兘閲忓幓鍚戙€傚彲閫夐」鍙湁 BOOL 杈撳嚭寮曡剼 鈥斺€?杈撳嚭杩炴帴
// 灏辨槸鏈骇鑳介噺锛岄潪 BOOL 寮曡剼鍦ㄨ繖閲屾病鏈変綅璇箟锛堥€変簡浜х爜涔熷彧鑳介敊鐨勶級銆?// 鍒楄〃绗?0 椤规槸"榛樿"锛堟竻绌?outPin锛夈€傝繑鍥?1 = 鏈夋敼鍔紝0 = 娌℃敼锛?1 = 涓嶅彈鐞嗐€?int Circuit::SetStCallOutputConn(void)
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL ||
        Selected->selectedState == SELECTED_NONE)
    {
        LdUtil::Error(Lang::Tr("璇峰厛閫変腑涓€涓?ST 鎸囦护鐩掞紙杈撳嚭杩炴帴鍙璋冪敤鐩掓湁鎰忎箟锛夈€?));
        return -1;
    }
    ElemLeaf *box = Selected;
    const QString pou = QString::fromUtf8(box->d.stCall.pou);
    if(pou.isEmpty()) {
        LdUtil::Error(Lang::Tr("杩欎釜璋冪敤鐩掕繕娌￠€夎璋?POU锛屽厛鍦╘"鍙傛暟鏄犲皠鈥"閲岄€変竴涓€?));
        return -1;
    }

    // 鐩綍閲屾壘璇?POU 鐨?BOOL 杈撳嚭寮曡剼锛堥『搴?= 寮曡剼琛ㄩ『搴忥紝涓?InsnBoxSpec 鍚屾簮锛?    QStringList pins;
    for(const StCallPouInfo &info : EditorServices::GetStCallCatalog()) {
        if(info.name != pou) continue;
        for(const QString &o : info.outputs) {
            QString type = QStringLiteral("BOOL");
            bool typed = false;
            for(const StCallParamInfo &q : info.params) {
                if(q.name == o && q.dir == QLatin1String("VAR_OUTPUT")) {
                    type = q.type;
                    typed = true;
                    break;
                }
            }
            // 鐩綍娌″甫绫诲瀷淇℃伅鏃舵寜 BOOL 鏀捐锛堣€佹敞鍏ヨ矾寰勫彧濉簡鍚嶅瓧锛?            if(typed && type.trimmed().compare(QLatin1String("BOOL"),
                                               Qt::CaseInsensitive) != 0)
                continue;
            pins << o;
        }
        break;
    }
    if(pins.isEmpty()) {
        LdUtil::Error(Lang::Tr("琚皟 POU \"%s\" 娌℃湁 BOOL 杈撳嚭寮曡剼锛屾棤娉曟寚瀹氳緭鍑鸿繛鎺ャ€?),
                      pou.toUtf8().constData());
        return -1;
    }

    // 鍒楄〃锛氱 0 椤归粯璁?+ 鍚勫紩鑴氾紙甯﹀凡鏈夋槧灏勶紝鏂逛究璁ゅ嚭"杩欐牴绾挎帴鍒拌皝"锛?    QStringList choices;
    choices << QString::fromUtf8(Lang::Tr("锛堥粯璁わ級鑳介噺鍘熸牱浼犵粰鍚庣骇"));
    const QString cur = QString::fromUtf8(box->d.stCall.outPin);
    int curIdx = 0;
    for(const QString &p : pins) {
        const QString act = StCallMappingActual(box->d.stCall, p);
        choices << (act.isEmpty() ? p
                                  : QStringLiteral("%1 鈫?%2").arg(p, act));
        if(p == cur) curIdx = choices.size() - 1;
    }

    int pick = curIdx;
    if(!Dialogs::ShowStCallOutPinDialog(choices, curIdx, &pick)) return 0;
    const QString next = (pick <= 0) ? QString() : pins[pick - 1];
    if(next == cur) return 0;

    UndoRemember();
    snprintf(box->d.stCall.outPin, sizeof(box->d.stCall.outPin), "%s",
             next.toUtf8().constData());
    return 1;
}

//-----------------------------------------------------------------------------
// 鍏夋爣閫変腑鍏冧欢鐨勬搷浣滄暟鍚嶏紙"缂栬緫鎿嶄綔鏁版敞閲?鐢ㄥ畠鍘绘煡/鍐?IO 鎻忚堪琛級銆?//-----------------------------------------------------------------------------
BOOL Circuit::SelectedOperandName(char *out, size_t cap)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) return FALSEQ;
    const char *src = nullptr;
    switch(SelectedWhich) {
        case ELEM_CONTACTS: src = Selected->d.contacts.name; break;
        case ELEM_COIL:     src = Selected->d.coil.name; break;
        case ELEM_TON:
        case ELEM_TOF:
        case ELEM_RTO:      src = Selected->d.timer.name; break;
        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC:      src = Selected->d.counter.name; break;
        case ELEM_RES:      src = Selected->d.reset.name; break;
        default:            return FALSEQ;
    }
    if(!src || !*src) return FALSEQ;
    snprintf(out, cap, "%s", src);
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// Negate the selected item, if this is meaningful.
//-----------------------------------------------------------------------------
void Circuit::NegateSelected(void)
{
    switch(SelectedWhich) {
        case ELEM_CONTACTS:
            Selected->d.contacts.negated = TRUEQ;
            break;

        case ELEM_COIL: {
            ElemCoil *c = &Selected->d.coil;
            c->negated = TRUEQ;
            c->resetOnly = FALSEQ;
            c->setOnly = FALSEQ;
            break;
        }
        default:
            break;
    }
}
void Circuit::MakeRisingSelected(void)
{
    if(SelectedWhich != ELEM_CONTACTS) return;

    ElemContacts *c = &Selected->d.contacts;
    c->negated = FALSEQ;
    c->rising = TRUEQ;
    c->falling = FALSEQ;
}

void Circuit::MakeFallingSelected(void)
{
    if(SelectedWhich != ELEM_CONTACTS) return;

    ElemContacts *c = &Selected->d.contacts;
    c->negated = FALSEQ;
    c->rising = FALSEQ;
    c->falling = TRUEQ;
}

//-----------------------------------------------------------------------------
// Make the item selected normal: not negated, not set/reset only.
//-----------------------------------------------------------------------------
void Circuit::MakeNormalSelected(void)
{
    switch(SelectedWhich) {
    case ELEM_CONTACTS:{
        ElemContacts *c = &Selected->d.contacts;
        c->negated = FALSEQ;
        c->rising = FALSEQ;
        c->falling = FALSEQ;
        break;
    }
    case ELEM_COIL: {
        ElemCoil *c = &Selected->d.coil;
        c->negated = FALSEQ;
        c->setOnly = FALSEQ;
        c->resetOnly = FALSEQ;
        break;
    }
    default:
        break;
    }
}

//-----------------------------------------------------------------------------
// Make the selected item set-only, if it is a coil.
//-----------------------------------------------------------------------------
void Circuit::MakeSetOnlySelected(void)
{
    if(SelectedWhich != ELEM_COIL) return;

    ElemCoil *c = &Selected->d.coil;
    c->setOnly = TRUEQ;
    c->resetOnly = FALSEQ;
    c->negated = FALSEQ;
}

//-----------------------------------------------------------------------------
// Make the selected item reset-only, if it is a coil.
//-----------------------------------------------------------------------------
void Circuit::MakeResetOnlySelected(void)
{
    if(SelectedWhich != ELEM_COIL) return;

    ElemCoil *c = &Selected->d.coil;
    c->resetOnly = TRUEQ;
    c->setOnly = FALSEQ;
    c->negated = FALSEQ;
}

//-----------------------------------------------------------------------------
// EN/ENO 淇グ绗︼紙CODESYS 鐨?Ladder > EN/ENO 鑿滃崟锛夈€侰ODESYS 閲?EN/ENO 鏄?鏂瑰潡"
// 鐨勪慨楗扮锛氫换浣曠敾 EN/ENO 琛岀殑鏂瑰潡閮借兘鍔?鍘诲畠銆傚畾鏃跺櫒/璁℃暟鍣?绉讳綅瀵勫瓨鍣?浼烘湇/
// FB 璋冪敤涓嶅湪杩欎釜闆嗗悎閲?鈥斺€?瀹冧滑鐨勮兘閲忓紩鑴氭湰韬氨鏄緭鍏ヤ俊鍙凤紙IN/CLK/鍚姩娌匡級锛?// 鍘绘帀寮曡剼绛変簬鏂帀杈撳叆锛屾墍浠ヤ笉閫傜敤锛堟彃鍏ユ椂浼氱敱 NoteNoEnNotApplicable 鐐瑰悕锛夈€?//-----------------------------------------------------------------------------
static int *NoEnFieldOf(int which, ElemLeaf *leaf)
{
    if(leaf == nullptr) return nullptr;
    switch(which) {
    case ELEM_MOVE:          return &leaf->d.move.noEN;
    case ELEM_RANGE:         return &leaf->d.range.noEN;
    case ELEM_RES:           return &leaf->d.reset.noEN;
    case ELEM_RS:            return &leaf->d.rs.noEN;
    case ELEM_LOOK_UP_TABLE: return &leaf->d.lookUpTable.noEN;
    case ELEM_EQU:
    case ELEM_NEQ:
    case ELEM_GRT:
    case ELEM_GEQ:
    case ELEM_LES:
    case ELEM_LEQ:           return &leaf->d.cmp.noEN;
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
    case ELEM_NEG:           return &leaf->d.math.noEN;
    default:                 return nullptr;
    }
}

int Circuit::NoEnStateOf(int which, ElemLeaf *leaf)
{
    const int *p = NoEnFieldOf(which, leaf);
    return (p != nullptr) ? *p : -1;
}

int Circuit::ToggleSelectedNoEn(void)
{
    int *p = NoEnFieldOf(SelectedWhich, Selected);
    if(p == nullptr) return -1;
    *p = (*p) ? 0 : 1;
    return *p;
}

//-----------------------------------------------------------------------------
// Check a line of text from a saved project file to determine whether it
// contains a leaf element (coil, contacts, etc.). If so, create an element
// for and save that in *any and *which, and return TRUE, else return FALSEQ.
//-----------------------------------------------------------------------------
BOOL Circuit::LoadLeafFromFile(char *line, void **any, int *which)
{
    ElemLeaf *l = AllocLeaf();
    // AllocLeaf is malloc: every branch below fills only the fields the legacy
    // text line carries, so anything else (noEN, edge flags, ...) would be
    // whatever the heap handed back. Zero the leaf up front instead of
    // remembering to reset each new field in each branch.
    memset(l, 0, sizeof(*l));
    int x;

    if(memcmp(line, "COMMENT", 7)==0) {
        char *s = line + 8;
        int i = 0;
        while(*s && *s != '\n') {
            if(*s == '\\') {
                if(s[1] == 'n') {
                    l->d.comment.str[i++] = '\n';
                    s++;
                } else if(s[1] == 'r') {
                    l->d.comment.str[i++] = '\r';
                    s++;
                } else if(s[1] == '\\') {
                    l->d.comment.str[i++] = '\\';
                    s++;
                } else {
                    // that is odd
                }
            } else {
                l->d.comment.str[i++] = *s;
            }
            s++;
        }
        l->d.comment.str[i++] = '\0';
        *which = ELEM_COMMENT;
    } else if(sscanf(line, "CONTACTS %s %d %d %d",
        l->d.contacts.name, &l->d.contacts.negated,
        &l->d.contacts.rising,&l->d.contacts.falling)==4)
    {
        *which = ELEM_CONTACTS;
    } else if(sscanf(line, "COIL %s %d %d %d %d %d",
        l->d.coil.name, &l->d.coil.negated, &l->d.coil.setOnly,
        &l->d.coil.resetOnly, &l->d.coil.rising, &l->d.coil.falling)==6)
    {
        // 甯﹁竟娌挎爣蹇楃殑鏂板啓娉曪紙鍙湁 -P- / -N- 绾垮湀鎵嶈繖涔堝啓锛岃瀵煎嚭渚э級
        *which = ELEM_COIL;
    } else if(sscanf(line, "COIL %s %d %d %d",
        l->d.coil.name, &l->d.coil.negated, &l->d.coil.setOnly,
        &l->d.coil.resetOnly)==4)
    {
        // 鑰佹牸寮忥紙鏃犺竟娌挎爣蹇楋級锛氬繀椤绘樉寮忔竻闆讹紝鍚﹀垯杩欎袱涓瓧娈电暀鐫€涓婁竴涓?        // 鍏冧欢鐨勬畫鐣欏€硷紝鏅€氱嚎鍦堜細鍙樻垚"涓婁竴娆¤竟鐨勬部绾垮湀"銆?        l->d.coil.rising = FALSEQ;
        l->d.coil.falling = FALSEQ;
        *which = ELEM_COIL;
    } else if(memcmp(line, "PLACEHOLDER", 11)==0) {
        *which = ELEM_PLACEHOLDER;
    } else if(memcmp(line, "SHORT", 5)==0) {
        *which = ELEM_SHORT;
    } else if(memcmp(line, "OPEN", 4)==0) {
        *which = ELEM_OPEN;
    } else if(sscanf(line, "SHIFT_REGISTER %s %d",
        l->d.shiftRegister.name, &(l->d.shiftRegister.stages))==2)
    {
        *which = ELEM_SHIFT_REGISTER;
    } else if(memcmp(line, "OSR", 3)==0) {
        *which = ELEM_ONE_SHOT_RISING;
    } else if(memcmp(line, "OSF", 3)==0) {
        *which = ELEM_ONE_SHOT_FALLING;
    } else if(sscanf(line, "JMP %s", l->d.jmp.name)==1) {
        *which = ELEM_JMP;
    } else if(sscanf(line, "LBL %s", l->d.jmp.name)==1) {
        *which = ELEM_LBL;
    } else if(memcmp(line, "RET", 3)==0) {
        *which = ELEM_RET;
    } else if((sscanf(line, "TON %s %s",
        l->d.timer.name, l->d.timer.delay)==2))
    {
        *which = ELEM_TON;
    } else if((sscanf(line, "TOF %s %s",
        l->d.timer.name, l->d.timer.delay)==2))
    {
        *which = ELEM_TOF;
    } else if((sscanf(line, "RTO %s %s", l->d.timer.name,
        l->d.timer.delay)==2))
    {
        *which = ELEM_RTO;
    } else if((sscanf(line, "CTD %s %s", l->d.counter.name,
        l->d.counter.max)==2))
    {
        *which = ELEM_CTD;
    } else if((sscanf(line, "CTU %s %s", l->d.counter.name,
        l->d.counter.max)==2))
    {
        *which = ELEM_CTU;
    } else if((sscanf(line, "CTC %s %s", l->d.counter.name,
        l->d.counter.max)==2))
    {
        *which = ELEM_CTC;
    } else if(sscanf(line, "RES %s", l->d.reset.name)==1) {
        *which = ELEM_RES;
    } else if(sscanf(line, "MOVE %s %s", l->d.move.dest, l->d.move.src)==2) {
        *which = ELEM_MOVE;
    } else if(sscanf(line, "ADD %s %s %s", l->d.math.dest,
        l->d.math.op1, l->d.math.op2)==3)
    {
        *which = ELEM_ADD;
    } else if(sscanf(line, "SUB %s %s %s", l->d.math.dest,
        l->d.math.op1, l->d.math.op2)==3)
    {
        *which = ELEM_SUB;
    } else if(sscanf(line, "MUL %s %s %s", l->d.math.dest,
        l->d.math.op1, l->d.math.op2)==3)
    {
        *which = ELEM_MUL;
    }else if(sscanf(line, "DIV %s %s %s", l->d.math.dest,
        l->d.math.op1, l->d.math.op2)==3)
    {
        *which = ELEM_DIV;
    } else if(sscanf(line, "SHL %s %s %s", l->d.math.dest,l->d.math.op1, l->d.math.op2)==3) {
        *which = ELEM_SHL;
    } else if(sscanf(line, "MOD %s %s %s", l->d.math.dest,l->d.math.op1, l->d.math.op2)==3) {
        *which = ELEM_MOD;
    } else if(sscanf(line, "SHR %s %s %s", l->d.math.dest,l->d.math.op1, l->d.math.op2)==3) {
        *which = ELEM_SHR;
    }else if(sscanf(line, " ROL %s %s %s", l->d.math.dest,l->d.math.op1, l->d.math.op2)==3) {
        *which = ELEM_ROL;
    } else if(sscanf(line, "ROR %s %s %s", l->d.math.dest,l->d.math.op1, l->d.math.op2)==3) {
        *which = ELEM_ROR;
    } else if(sscanf(line, "AND %s %s %s", l->d.math.dest, l->d.math.op1, l->d.math.op2) == 3) {
        *which = ELEM_AND;
    } else if(sscanf(line, "OR %s %s %s", l->d.math.dest, l->d.math.op1, l->d.math.op2) == 3) {
        *which = ELEM_OR;
    } else if(sscanf(line, "XOR %s %s %s", l->d.math.dest, l->d.math.op1, l->d.math.op2) == 3) {
        *which = ELEM_XOR;
    } else if(sscanf(line, "NOT %s %s", l->d.math.dest, l->d.math.op1) == 2) {
        *which = ELEM_NOT;
    } else if(sscanf(line, "NEG %s %s", l->d.math.dest, l->d.math.op1) == 2) {
        *which = ELEM_NEG;
    } else if(sscanf(line, "EQU %s %s", l->d.cmp.op1, l->d.cmp.op2)==2) {
        *which = ELEM_EQU;
    } else if(sscanf(line, "NEQ %s %s", l->d.cmp.op1, l->d.cmp.op2)==2) {
        *which = ELEM_NEQ;
    } else if(sscanf(line, "GRT %s %s", l->d.cmp.op1, l->d.cmp.op2)==2) {
        *which = ELEM_GRT;
    } else if(sscanf(line, "GEQ %s %s", l->d.cmp.op1, l->d.cmp.op2)==2) {
        *which = ELEM_GEQ;
    } else if(sscanf(line, "LEQ %s %s", l->d.cmp.op1, l->d.cmp.op2)==2) {
        *which = ELEM_LEQ;
    } else if(sscanf(line, "LES %s %s", l->d.cmp.op1, l->d.cmp.op2)==2) {
        *which = ELEM_LES;
    } else if(sscanf(line, "RANGE %s %s %s %s", l->d.range.max, l->d.range.min,l->d.range.base,l->d.range.op)==4) {
        *which = ELEM_RANGE;
    } else if(sscanf(line, "LOOK_UP_TABLE %s %s %d %d", l->d.lookUpTable.dest,
        l->d.lookUpTable.index, &(l->d.lookUpTable.count),
        &(l->d.lookUpTable.editAsString))==4)
    {
        char *p = line;
        int i;
        // First skip over the parts that we already sscanf'd.
        for(i = 0; i < 5; i++) {
            while((!isspace(*p)) && *p)
                p++;
            while(isspace(*p) && *p)
                p++;
        }
        // Then copy over the look-up table entries.
        for(i = 0; i < l->d.lookUpTable.count; i++) {
            l->d.lookUpTable.vals[i] = atoi(p);
            while((!isspace(*p)) && *p)
                p++;
            while(isspace(*p) && *p)
                p++;
        }
        *which = ELEM_LOOK_UP_TABLE;
    } else {
        // that's odd; nothing matched
        UiPort::CheckFree(l);
        return FALSEQ;
    }
    *any = l;

    return TRUEQ;
}

//-----------------------------------------------------------------------------
// Load a parallel subcircuit from a file. We look for leaf nodes using
// LoadLeafFromFile, which we can put directly into the parallel circuit
// that we're building up, or series subcircuits that we can pass to
// LoadSeriesFromFile. Returns the parallel subcircuit built up, or nullptr if
// something goes wrong.
//-----------------------------------------------------------------------------
ElemSubcktParallel * Circuit::LoadParallelFromFile(FILE *f)
{
    char line[512];
    void *any;
    int which;

    ElemSubcktParallel *ret = AllocSubcktParallel();
    int cnt = 0;

    for(;;) {
        if(!fgets(line, sizeof(line), f)) return nullptr;
        ManageLineEnding(line);
        char *s = line;
        while(isspace(*s)) s++;

        if(strcmp(s, "SERIES\n")==0) {
            which = ELEM_SERIES_SUBCKT;
            any = LoadSeriesFromFile(f);
            if(!any) return nullptr;

        } else if(LoadLeafFromFile(s, &any, &which)) {
            // got it
        } else if(strcmp(s, "END\n")==0) {
            ret->count = cnt;
            return ret;
        } else {
            return nullptr;
        }
        ret->contents[cnt].which = which;
        ret->contents[cnt].d.any = any;
        cnt++;
        if(cnt >= MAX_ELEMENTS_IN_SUBCKT) return nullptr;
    }
}

//-----------------------------------------------------------------------------
// Same as LoadParallelFromFile, but for a series subcircuit. Thus builds
// a series circuit out of parallel circuits and leaf elements.
//-----------------------------------------------------------------------------
ElemSubcktSeries * Circuit::LoadSeriesFromFile(FILE *f)
{
    char line[512];
    void *any;
    int which;

    ElemSubcktSeries *ret = AllocSubcktSeries();

    int cnt = 0;

    for(;;) {

        if(!fgets(line, sizeof(line), f)) return nullptr;
        ManageLineEnding(line);

        char *s = line;


        while(isspace(*s)) s++;

        if(strcmp(s, "PARALLEL\n")==0) {

            which = ELEM_PARALLEL_SUBCKT;
            any = LoadParallelFromFile(f);

            if(!any) return nullptr;

        } else if(LoadLeafFromFile(s, &any, &which)) {
            // got it
        } else if(strcmp(s, "END\n")==0) {
            ret->count = cnt;
            return ret;
        } else {
            return nullptr;
        }

        ret->contents[cnt].which = which;
        ret->contents[cnt].d.any = any;
        cnt++;

        if(cnt >= MAX_ELEMENTS_IN_SUBCKT) return nullptr;
    }
}
ElemSubcktParallel* Circuit::LoadParallelFromBuffer(const QJsonObject& o)
{
    void *any;
    int which;
    ElemSubcktParallel *ret = AllocSubcktParallel();
    auto arr=o["Leafs"].toArray();
    int cnt=0;
    for(auto l : arr){
        auto leaf=l.toObject();
        which=leaf["Type"].toInt();
        if(which==ELEM_SERIES_SUBCKT){
            any=LoadSeriesFromBuffer(leaf);
            if(!any) return nullptr;
        }else if(LoadLeafFromBuffer(leaf, &any)) {
            // got it
        } else {
            return nullptr;
        }
        ret->contents[cnt].which = which;
        ret->contents[cnt].d.any = any;
        cnt++;
        if(cnt >= MAX_ELEMENTS_IN_SUBCKT) return nullptr;
    }
     ret->count = cnt;
    // P5b B1锛氭敮璺繘寮曡剼缁撴瀯锛堢█鐤忛敭锛涜€佹。缂洪敭 鈫?feedLegs=0锛岃杞藉嚭鍙ｅ啀鐢?    // $wf_ 鎶樿繘锛夈€傝鍙?-1 = 寰呰鍥句晶琛ワ紙ST_CALL锛夈€?    const QJsonArray feed = o["Feed"].toArray();
    for(const auto &v : feed) {
        if(ret->feedLegs >= LD_FEED_MAX_LEGS) break;
        const QJsonObject f = v.toObject();
        ElemFeedPin &e = ret->feedPin[ret->feedLegs];
        e.row = f.contains("Row") ? f["Row"].toInt() : -1;
        if(e.row < 0) e.row = -1;
        CopyMetaText(e.formal, sizeof(e.formal), f["Pin"].toString());
        ret->feedLegs++;
    }
    return ret;
}
BOOL Circuit::LoadLeafFromBuffer(const QJsonObject& obj, void **any)
{
    ElemLeaf *l = AllocLeaf();
    auto type=obj["Type"].toInt();
    switch (type) {
    case ELEM_COMMENT:{
         auto comment=obj["Comment"].toObject();
        CopyMetaText(l->d.comment.str, sizeof(l->d.comment.str), comment["Str"].toString());
        break;
    }
    case ELEM_CONTACTS:{
        auto contact=obj["Contacts"].toObject();
        CopyMetaText(l->d.contacts.name, sizeof(l->d.contacts.name), contact["Name"].toString());
        l->d.contacts.rising=contact["Rising"].toInt();
        l->d.contacts.falling=contact["Falling"].toInt();
        l->d.contacts.negated=contact["Negated"].toInt();
        break;
      }
    case ELEM_COIL:{
        auto coil=obj["Coil"].toObject();
        CopyMetaText(l->d.coil.name, sizeof(l->d.coil.name), coil["Name"].toString());
        l->d.coil.setOnly=coil["SetOnly"].toInt();
        l->d.coil.resetOnly=coil["ResetOnly"].toInt();
        l->d.coil.negated=coil["Negated"].toInt();
        // 杈规部绾垮湀锛?(P)- / -(N)-锛夛細鑰佸伐绋嬫病鏈夎繖涓や釜閿紝缂虹渷 0 = 鏅€氱嚎鍦堬紝
        // 鍥犳鏍煎紡鐗堟湰涓嶇敤鍔紙鍚戝悗鍏煎锛夈€?        l->d.coil.rising=coil["Rising"].toInt();
        l->d.coil.falling=coil["Falling"].toInt();
        // 鍥涚褰㈡€佹槸鍗曢€夛細鏂囦欢琚墜鏀规垚"鍙栧弽 + 涓婂崌娌?杩欑被鐭涚浘鐨勭粍鍚堟椂锛?        // 浠ヨ竟娌夸负鍑嗭紙娓呮帀鍙﹀涓や釜锛夛紝鍚﹀垯 codegen 閲屽厛鍛戒腑鐨勫垎鏀細璧紝
        // 鑰岀敾甯冩樉绀虹殑鏄彟涓€鍥炰簨銆?        if(l->d.coil.rising || l->d.coil.falling) {
            l->d.coil.negated = FALSEQ;
            l->d.coil.setOnly = FALSEQ;
            l->d.coil.resetOnly = FALSEQ;
        }
        break;
      }
    case ELEM_SHIFT_REGISTER:{
        auto shiftRegister=obj["ShiftRegister"].toObject();
        CopyMetaText(l->d.shiftRegister.name, sizeof(l->d.shiftRegister.name), shiftRegister["Name"].toString());
        l->d.shiftRegister.stages=shiftRegister["Stages"].toInt();
        // 绾ф暟鍙湁瀵硅瘽妗嗕晶澶瑰埌 1..199锛坰impledialog.cpp锛夛紝鏂囦欢渚у師鏈笉澶广€?        // codegen 鎸?stages 閫愮骇灞曞紑鎴?stages-1 鏉?Op锛坕ntcode.cpp ELEM_SHIFT_REGISTER锛夛紝
        // 鑰?IntCodeBuilder::Op 瀵?MAX_INT_OPS 娌℃湁瓒婄晫妫€鏌?鈥斺€?鎵嬫敼宸ョ▼鏂囦欢鍐欎釜
        // 澶?Stages 灏辫兘鎶?_intCode 鐨勫爢缂撳啿鍐欑┛銆傝窡涓婇潰 LUT count 鍚屼竴鍙ｅ緞澶逛竴娆°€?        if(l->d.shiftRegister.stages < 1) l->d.shiftRegister.stages = 1;
        if(l->d.shiftRegister.stages > 200) l->d.shiftRegister.stages = 200;
        break;
      }
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
        break;
    case ELEM_TON:
    case ELEM_TOF:
    case ELEM_RTO:{
        auto timer=obj["Timer"].toObject();
        CopyMetaText(l->d.timer.name, sizeof(l->d.timer.name), timer["Name"].toString());
        CopyMetaText(l->d.timer.delay, sizeof(l->d.timer.delay), timer["Delay"].toString());
        break;
      }
    case ELEM_CTD:
    case ELEM_CTU:
    case ELEM_CTC:{
        auto counter=obj["Counter"].toObject();
        CopyMetaText(l->d.counter.name, sizeof(l->d.counter.name), counter["Name"].toString());
        CopyMetaText(l->d.counter.max, sizeof(l->d.counter.max), counter["Max"].toString());
        break;
      }
    case ELEM_RES:{
        auto reset=obj["Reset"].toObject();
        CopyMetaText(l->d.reset.name, sizeof(l->d.reset.name), reset["Name"].toString());
        l->d.reset.noEN = reset["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_MOVE:{
        auto move=obj["Move"].toObject();
        CopyMetaText(l->d.move.dest, sizeof(l->d.move.dest), move["Dest"].toString());
        CopyMetaText(l->d.move.src, sizeof(l->d.move.src), move["Src"].toString());
        // 鏃у伐绋嬪彲鑳藉甫 "ENO" 閿紙ENO 杈撳嚭瀹炲弬鏈哄埗宸蹭笅绾匡級鈥斺€斿拷鐣ュ嵆鍙紝
        // QJsonObject 鍙栦笉鍒伴敭杩斿洖绌哄€硷紝澶╃劧瀹归敊锛屼笉鎶ラ敊涔熶笉涓㈠叾浣欏瓧娈点€?        l->d.move.noEN = move["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_ADD:
    case ELEM_SUB:
    case ELEM_MUL:
    case ELEM_DIV:
    case ELEM_SHL:
    case ELEM_MOD:
    case ELEM_SHR:
    case ELEM_ROL:
    case ELEM_ROR:
    case ELEM_AND:
    case ELEM_OR:
    case ELEM_XOR:
    case ELEM_NOT:
    case ELEM_NEG:{
        auto math=obj["Math"].toObject();
        CopyMetaText(l->d.math.dest, sizeof(l->d.math.dest), math["Dest"].toString());
        CopyMetaText(l->d.math.op1, sizeof(l->d.math.op1), math["Op1"].toString());
        CopyMetaText(l->d.math.op2, sizeof(l->d.math.op2), math["Op2"].toString());
        // 鏃у伐绋嬬殑 "ENO" 閿凡蹇界暐锛圗NO 杈撳嚭瀹炲弬鏈哄埗涓嬬嚎锛夛紝瑙?ELEM_MOVE 鍒嗘敮銆?        l->d.math.noEN = math["NoEN"].toInt() != 0;
        // F2/F3锛氭墿灞曞疄鍙?+ 鎶樺彔鎬侊紙绋€鐤忛敭锛岃€佸伐绋嬬己閿?= 鏃犳墿灞曞疄鍙傘€佷笉鎶樺彔锛夈€?        // 鏃犺鏈夋病鏈夐敭閮藉厛娓呴浂锛氳繖鏉¤杞借矾寰勫鍙跺厓绱犱笉淇濊瘉 memset銆?        l->d.math.extraCount = 0;
        l->d.math.extraFold = 0;
        {
            const QJsonArray extras = math["ExtraIns"].toArray();
            const int n = qMin<qsizetype>(extras.size(), MAX_BOX_EXTRA_INS);
            for(int i = 0; i < n; i++)
                CopyMetaText(l->d.math.extraIn[i],
                             sizeof(l->d.math.extraIn[i]),
                             extras.at(i).toString());
            l->d.math.extraCount = n;
        }
        if(math.contains("FoldExtra"))
            l->d.math.extraFold = math["FoldExtra"].toInt() != 0;
        break;
      }
    case ELEM_EQU:
    case ELEM_NEQ:
    case ELEM_GRT:
    case ELEM_GEQ:
    case ELEM_LEQ:
    case ELEM_LES:{
        auto cmp=obj["Cmp"].toObject();
        CopyMetaText(l->d.cmp.op1, sizeof(l->d.cmp.op1), cmp["Op1"].toString());
        CopyMetaText(l->d.cmp.op2, sizeof(l->d.cmp.op2), cmp["Op2"].toString());
        // 鏃у伐绋嬬殑 "ENO" 閿凡蹇界暐锛圗NO 杈撳嚭瀹炲弬鏈哄埗涓嬬嚎锛夛紝瑙?ELEM_MOVE 鍒嗘敮銆?        l->d.cmp.noEN = cmp["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_RANGE:{
        auto range=obj["Range"].toObject();
        CopyMetaText(l->d.range.max, sizeof(l->d.range.max), range["Max"].toString());
        CopyMetaText(l->d.range.min, sizeof(l->d.range.min), range["Min"].toString());
        CopyMetaText(l->d.range.base, sizeof(l->d.range.base), range["Base"].toString());
        CopyMetaText(l->d.range.op, sizeof(l->d.range.op), range["Op"].toString());
        // 鏃у伐绋嬬殑 "ENO" 閿凡蹇界暐锛圗NO 杈撳嚭瀹炲弬鏈哄埗涓嬬嚎锛夛紝瑙?ELEM_MOVE 鍒嗘敮銆?        l->d.range.noEN = range["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP:{
        auto servo=obj["Servo"].toObject();
        CopyMetaText(l->d.servo.axis, sizeof(l->d.servo.axis), servo["Axis"].toString());
        CopyMetaText(l->d.servo.abs, sizeof(l->d.servo.abs), servo["Abs"].toString());
        CopyMetaText(l->d.servo.position, sizeof(l->d.servo.position), servo["Position"].toString());
        CopyMetaText(l->d.servo.speed, sizeof(l->d.servo.speed), servo["Speed"].toString());
        CopyMetaText(l->d.servo.acc, sizeof(l->d.servo.acc), servo["Acc"].toString());
        CopyMetaText(l->d.servo.dec, sizeof(l->d.servo.dec), servo["Dec"].toString());
        break;
      }
    case ELEM_ST_CALL:{
        auto stCall=obj["StCall"].toObject();
        CopyMetaText(l->d.stCall.pou, sizeof(l->d.stCall.pou), stCall["Pou"].toString());
        CopyMetaText(l->d.stCall.instance, sizeof(l->d.stCall.instance), stCall["Instance"].toString());
        CopyMetaText(l->d.stCall.mapping, sizeof(l->d.stCall.mapping), stCall["Mapping"].toString());
        // 杈撳嚭杩炴帴寮曡剼锛堝彲閫夛紝缂洪敭 = 榛樿绗竴涓緭鍑哄紩鑴氾級
        CopyMetaText(l->d.stCall.outPin, sizeof(l->d.stCall.outPin), stCall["OutPin"].toString());
        // 鑰佸伐绋嬫病鏈夎閿細malloc 鍑烘潵鐨勫彾瀛愬繀椤绘樉寮忕粰榛樿鍊?        l->d.stCall.hideUnused = stCall.contains("HideUnused")
            ? (stCall["HideUnused"].toInt() != 0 ? TRUEQ : FALSEQ) : FALSEQ;
        break;
      }
    case ELEM_RS:{
        auto rs=obj["Rs"].toObject();
        CopyMetaText(l->d.rs.set, sizeof(l->d.rs.set), rs["Set"].toString());
        CopyMetaText(l->d.rs.reset, sizeof(l->d.rs.reset), rs["Reset"].toString());
        CopyMetaText(l->d.rs.q, sizeof(l->d.rs.q), rs["Q"].toString());
        l->d.rs.noEN = rs["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_JMP:
    case ELEM_LBL:{
        auto jmp=obj["Jmp"].toObject();
        CopyMetaText(l->d.jmp.name, sizeof(l->d.jmp.name), jmp["Name"].toString());
        break;
      }
    case ELEM_RET:
        // 鏃犳搷浣滄暟鍏冧欢锛屽彧鏈?Type 瀛楁
        break;
    case ELEM_LOOK_UP_TABLE:{
        auto lookUpTable=obj["LookUpTable"].toObject();
        CopyMetaText(l->d.lookUpTable.dest, sizeof(l->d.lookUpTable.dest), lookUpTable["Dest"].toString());
        CopyMetaText(l->d.lookUpTable.index, sizeof(l->d.lookUpTable.index), lookUpTable["Index"].toString());
        // 鏉＄洰鏁板彧鏈?Count 杩欎竴涓潵婧愶細姝ゅ墠璇荤殑鏄?Index锛岃€?Index 瀛樼殑鏄储寮?*鍙橀噺鍚?*锛?        // toString().toInt() 鎭掍负 0 鈥斺€?瀛樿繘鍘荤殑琛ㄩ」涓€寰嬭璇绘垚绌鸿〃锛屾煡琛ㄥ厓浠剁紪璇戝嚭
        // 0 鏉?Op锛堜繚瀛?閲嶆柊鎵撳紑灏遍潤榛樺け鏁堬級銆侰ount 缂哄け鏃舵墠閫€鍥?0銆?        l->d.lookUpTable.count=lookUpTable["Count"].toInt();
        l->d.lookUpTable.editAsString=lookUpTable["EditAsString"].toBool();
        auto vals=lookUpTable["Vals"].toArray();
        // 鎵嬫敼鐨勫伐绋嬫枃浠惰兘鎶婅繖涓や釜鏁板啓寰楁瘮鏁扮粍瀹归噺澶э紝鑰?codegen 鎸?count 閫愰」璇?        // vals 鈥斺€?涓嶅す灏辨槸瓒婄晫鍐?璇汇€備笂闄愬彧鏈?MAX_LOOK_UP_TABLE_LEN 杩欎竴浠姐€?        if(l->d.lookUpTable.count < 0) l->d.lookUpTable.count = 0;
        if(l->d.lookUpTable.count > MAX_LOOK_UP_TABLE_LEN)
            l->d.lookUpTable.count = MAX_LOOK_UP_TABLE_LEN;
        int idx=0;
        for(auto val : vals){
            if(idx >= MAX_LOOK_UP_TABLE_LEN) break;
            l->d.lookUpTable.vals[idx]=val.toInt();
            idx++;
        }
        if(l->d.lookUpTable.count > idx) l->d.lookUpTable.count = idx;
        l->d.lookUpTable.noEN = lookUpTable["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_OPEN:
    case ELEM_SHORT:
    case ELEM_PLACEHOLDER:
        // 鏃犳搷浣滄暟鍏冧欢锛屽彧鏈?Type 瀛楁銆侾LACEHOLDER 蹇呴』鍦ㄨ繖鍎胯涓€涓嬶細
        // 鍐欏叆绔紙SaveElemToBuffer锛夋湰鏉ュ氨鎶婂畠瀛樻垚 {"Type":1}锛岃鍙栫婕忔帀
        // 灏辫惤鍒?default 鎶?Unrecognized ladder element type 0x01"锛屼簬鏄?        // 鐢诲竷閲屼竴鏃︾暀杩囩┖鏍硷紙鎻掑垎鏀?鍒犲厓浠跺悗鐨勭┖妲斤級锛屾暣涓伐绋嬪啀涔熷瓨涓嶅姩銆?        break;
    // ---- 宸插垹闄ょ殑闈炴爣鍑嗗厓浠讹紙LDmicro 鐨?MCU 涓撶敤浠讹紝瑙?ldmicro.h 鐨勭紪鍙风暀绌烘敞閲婏級----
    // 鏃у伐绋嬮噷鍙兘杩樻湁杩欎簺 Type銆傝繖閲?*蹇呴』鏄惧紡鎷掔粷**鑰屼笉鏄惤鍒?default锛?    // 瀹冧滑鐨勬暟鍊硷紙0x28..0x2c / 0x2f..0x31锛夌暀绌烘湭澶嶇敤锛屼絾涓€鏃﹀皢鏉ユ湁浜鸿ˉ涓?    // 鍚屽彿鍏冧欢锛屾斁琛屽氨浼氭妸鏃у伐绋嬬殑 PERSIST 闈欓粯璇绘垚鏂板厓浠剁殑鍗婃埅鏁版嵁銆?    // 鎶ラ敊鐐瑰悕鍏冧欢锛岀敤鎴锋墠鐭ラ亾璇ュ垹鍝釜锛岃€屼笉鏄湅鍒颁竴鍙?鍔犺浇澶辫触"銆?    case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c:   // ADC/PWM/UART/MASTER_RELAY
    case 0x2f: case 0x30: case 0x31:                         // FORMAT/PERSIST/PWL
    {
        UiPort::CheckFree(l);
        // 娑堟伅瑕佹椿鍒?Error 杩斿洖锛歀ang::Tr 杩斿洖 char*銆乼oUtf8() 杩斿洖涓存椂
        // QByteArray锛岀洿鎺ヤ覆鎴愬疄鍙備細鎮瀭锛屾墍浠ラ€愪釜钀藉埌鍏峰悕灞€閮ㄩ噷銆?        const QString msg = QString::fromUtf8(Lang::Tr(
            "This project uses a ladder element (type 0x%1) that LadderApp does "
            "not implement: READ_ADC / SET_PWM / UART_SEND / UART_RECV / "
            "MASTER_RELAY / FORMATTED_STRING / PERSIST / PIECEWISE_LINEAR.\n\n"
            "These are LDmicro's MCU-specific extensions and have been removed. "
            "Please delete these elements and save again."))
            .arg(type, 2, 16, QChar('0'));
        const QByteArray utf8 = msg.toUtf8();
        LdUtil::Error(utf8.constData());
        return FALSEQ;
    }
    default:
    {
        UiPort::CheckFree(l);
        const QString msg = QString::fromUtf8(Lang::Tr(
            "Unrecognized ladder element type 0x%1."))
            .arg(type, 2, 16, QChar('0'));
        const QByteArray utf8 = msg.toUtf8();
        LdUtil::Error(utf8.constData());
        return FALSEQ;
    }
    }
    *any = l;
    return TRUEQ;
}
void Circuit::MoveElement()
{
    _selectBuffer=QJsonObject();
    SaveElemToBuffer(_selectBuffer,SelectedWhich,Selected,0);
    DeleteSelectedFromProgram();
}
//-----------------------------------------------------------------------------
// 钀界偣淇濈暀锛圕ODESYS 寮?鍏冧欢鍋滃湪鏀句笅鐨勯偅涓€鏍?锛夛細妯″瀷鏄『搴忎覆鑱旇〃銆佹病鏈?绌烘牸"锛?// 鍏冧欢璐村埌鍝氨鍘嬪疄鍦ㄥ摢 鈥斺€?鐢ㄦ埛鎶婄嚎鍦堟嫋鍒扮┖浣嶇殑鍚庨潰锛屾澗鎵嬪嵈鍙堣创鍥炲苟鑱斿潡杈逛笂锛?// 灏辨槸杩欐潯鍘嬪疄銆?鍚庨潰"瑕侀潬鏄惧紡鐨勫厓绱犵珯浣忥細鍦ㄥ垰璐翠笅鐨勫厓浠跺墠鎻?cells 涓?// ELEM_SHORT锛堢紪璇戞湡鐩撮€氥€佺粯鍒朵负璐€氱嚎锛岀瓑浠?CODESYS 鐨勭┖鏍奸噷閭ｆ埅缃戠粶绾匡級銆?// 鍙湪涓茶仈灞傚灚锛堝苟鑱旇吙閲屾í鍚戠浉閭绘槸鍙︿竴濂楃粨鏋勶紝鍨笉浜嗗氨缁存寔鏃ц涓猴級銆?//-----------------------------------------------------------------------------
void Circuit::PadPastedToColumn(ElemLeaf *anchor, int anchorState,
    ElemLeaf *pasted, int cells)
{
    if(anchor == nullptr || pasted == nullptr || cells <= 0) return;

    int rung = -1, pParentWhich = 0, idx = -1, which = 0;
    void *parent = nullptr;
    if(!LocateLeaf(anchor, &rung, &pParentWhich, &parent, &idx, &which)) return;
    if(pParentWhich != ELEM_SERIES_SUBCKT) return;
    ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(parent);

    // 鍒氳创涓嬬殑鍏冧欢灏卞湪閿氱偣鐨勬彃鍏ヤ晶锛涘灚鍦ㄥ畠鍓嶉潰锛堟妸绌烘。鐣欏湪閿氱偣涓庡畠涔嬮棿锛?    const int insAt = idx + (anchorState == SELECTED_RIGHT ? 1 : 0);
    if(insAt < 0 || insAt >= s->count) return;
    if(s->contents[insAt].d.any != static_cast<void *>(pasted)) return;   // 钀界偣涓嶆槸瀹冿細涓嶅姩

    if(s->count + cells > (MAX_ELEMENTS_IN_SUBCKT-1))
        cells = (MAX_ELEMENTS_IN_SUBCKT-1) - s->count;
    if(cells <= 0) return;
    memmove(&s->contents[insAt+cells], &s->contents[insAt],
        (s->count - insAt)*sizeof(s->contents[0]));
    for(int k = 0; k < cells; k++) {
        ElemLeaf *f = AllocLeaf();
        s->contents[insAt+k].which = ELEM_SHORT;
        s->contents[insAt+k].d.leaf = f;
    }
    s->count += cells;
}
//-----------------------------------------------------------------------------
// 鎷栨嫿绉诲姩/澶嶅埗锛圕ODESYS 寮忎富浣撴嫋鍔級鐨勮惤鍦般€傞€氳矾鍏ㄩ儴澶嶇敤鏃㈡湁鏈哄埗锛?// 搴忓垪鍖栬繘杩涚▼绾у壀璐存澘 鈫掞紙绉诲姩鍏?DeleteSelectedFromProgram 鎽樹笅锛岀粨鏋勮嚜鍔?// 鎺ョ画锛夆啋 MoveCursorNear 鎸夌洰鏍囨牸閿氬畾鎻掑叆渚?鈫?PasteElement 钀藉湴锛堥噸鍚嶉伩璁?// 瀵?澶嶅埗"鐢熸晥锛氬壇鏈嚜鍔ㄦ敼鍙凤紱瀵?绉诲姩"涓嶇敓鏁堬細婧愬凡鎽橀櫎锛屽悕瀛楀師鏍蜂繚鐣欙級銆?// 鐩爣鎻掍笉杩涘幓锛堢綍瑙侊細鏈€杩戦敋鐐规槸娉ㄩ噴绛夛級鏃舵妸婧愯创鍥炲師浣嶈嚜鎰堬紝绛変簬娌″姩銆?// 娉ㄦ剰椤哄簭锛歁oveCursorNear 浼氭敼鍐?Selected锛屾墍浠ョЩ鍔ㄥ繀椤诲厛鍒犳簮鍐嶉敋瀹氥€?//-----------------------------------------------------------------------------
BOOL Circuit::DragMoveSelectedElement(int gx, int gy, BOOL copy)
{
    if(Selected == nullptr) return FALSEQ;
    // 鍠傚吇骞惰仈鐨勭洿鎺ユ垚鍛橈紙鏀矾瑙︾偣 / 鏂瑰潡鏈綋锛変笉璧拌繖鏉?灏辫繎閿氬畾"鍏滃簳锛氶敋鐐规槸鍒犳帀
    // 婧愪箣鍚庢墠鎸夋牸鍙嶆煡鐨勶紝鍙嶆煡钀藉埌鍠傚吇骞惰仈涓婂氨鎻掍笉鍥炲幓锛堥椄闂ㄦ嫆鏀讹級锛屾簮鍏冧欢鐧戒涪銆?    // 瀹佸彲涓嶅姩 鈥斺€?钀界偣鏈夊厓浠舵椂璧扮殑鏄樉寮忔柟浣嶇殑 DragMoveSelectedElementAt銆?    if(AnchorInFeedParallel(Selected)) return FALSEQ;

    // 婧愮殑鐧昏鏍硷紙鑷剤鍥為€€鐢級锛氭壂鐭╅樀鎵惧埌瀹冭嚜宸?    int srcGx = -1, srcGy = -1;
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE && srcGx < 0; i++)
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++)
            if(DisplayMatrix[i][j] == Selected) { srcGx = i; srcGy = j; break; }

    SaveElemToBuffer(_selectBuffer,SelectedWhich,Selected,0);

    if(copy == FALSEQ) {
        DeleteSelectedFromProgram();   // 绉诲姩锛氬厛鎽樹笅鏉ワ紙姝ゅ埢 Selected 浠嶆槸婧愶級
    }
    MoveCursorNear(gx, gy);
    if(Selected == nullptr) {
        if(copy == FALSEQ && srcGx >= 0) {   // 閿氬畾澶辫触锛氳创鍥炲師浣?            MoveCursorNear(srcGx, srcGy);
            WhatCanWeDoFromCursorAndTopology();
            if(CanInsertOther || CanInsertEnd) PasteElement();
        }
        return FALSEQ;
    }
    WhatCanWeDoFromCursorAndTopology();
    if(!CanInsertOther && !CanInsertEnd) {
        if(copy == FALSEQ && srcGx >= 0) {   // 鐩爣鎷掓敹锛氳创鍥炲師浣?            MoveCursorNear(srcGx, srcGy);
            WhatCanWeDoFromCursorAndTopology();
            if(CanInsertOther || CanInsertEnd) PasteElement();
        }
        return FALSEQ;
    }
    // 钀界偣淇濈暀锛氳创涔嬪墠璁颁笅閿氱偣涓庢柟浣嶏紝璐村畬鎶婂厓浠跺灚鍒扮敤鎴锋斁涓嬬殑閭ｄ竴鏍?    //锛圕ODESYS 寮忥紝涓嶇劧鑷姩鍘嬪疄浼氭妸瀹冩帹鍥為敋鐐硅竟涓婏級
    ElemLeaf *anchor = Selected;
    const int anchorState = anchor->selectedState;
    int anchorGx = -1, anchorGy = -1;
    FindSelected(&anchorGx, &anchorGy);
    ElemLeaf *pasted = PasteElement();
    // 鍙灚"鍚屼竴琛屻€佽惤鍦ㄥ彸杈?鐨勭┖妗ｏ細閿氱偣璺冲埌鍒殑琛岋紙MoveCursorNear 鍏滃簳璧?    // MoveCursorTopLeft锛夋椂涓嶅姩鎵嬶紝缁存寔鏃ц涓?    if(pasted != nullptr && anchorGx >= 0 && anchorGy == gy) {
        const int landedGx = anchorGx + (anchorState == SELECTED_RIGHT ? 1 : -1);
        PadPastedToColumn(anchor, anchorState, pasted, gx - landedGx);
    }
    return TRUEQ;
}
//-----------------------------------------------------------------------------
// 鏄惧紡鏂逛綅钀藉湴锛堝厓浠舵嫋鍔?LEFT/RIGHT锛夛細涓?DragMoveSelectedElement 鍚屼竴鏉?// 閫氳矾锛屽彧鏄彃鍏ョ偣涓嶉潬 MoveCursorNear 鎸夋牸鍑犱綍鍙嶆帹鈥斺€旇皟鐢ㄦ柟锛堟嫋鏀鹃瑙?// ProbeInsertSpot锛夊凡缁忕畻瀹氫簡鐩爣鍏冧欢涓庢柟浣嶏紙SELECTED_LEFT=鎻掑埌瀹冧箣鍓嶃€?// SELECTED_RIGHT=涔嬪悗锛屼笌鑿滃崟鎻掑叆鍚屼竴濂?selectedState 璇箟锛夈€傞瑙堜笌钀藉湴
// 鍏辩敤鍚屼竴浠芥柟浣嶏紝涓嶄細鍑虹幇"棰勮璇村乏銆佽惤鍦扮畻鎴愬彸"銆?//-----------------------------------------------------------------------------
BOOL Circuit::DragMoveSelectedElementAt(ElemLeaf *target, int state, BOOL copy)
{
    if(Selected == nullptr || target == nullptr) return FALSEQ;
    if(state != SELECTED_LEFT && state != SELECTED_RIGHT) return FALSEQ;
    if(target == Selected) return FALSEQ;    // 鎷栧洖鑷韩锛氫笉鍔紙鎾ら攢鐐逛篃涓嶈寮€锛?    // 鐩爣灏卞湪鍠傚吇骞惰仈閲岋細鑵夸笂鐨勫厓浠跺乏鍙宠惤锛濇妸杩欐潯鑵挎墿鎴愪覆鑱旓紱鏂瑰潡鏈綋宸﹀彸钀斤紳
    // 鎻掑埌鏁翠釜鍠傚吇鍧楃殑鍓?鍚庯紙AddLeaf 閲岀殑 InsertBesideFeedBlock锛夈€傝繖閲?*鍏?*鍒?    // 鈥斺€?涓嬮潰鐨勯『搴忔槸"鍏堝垹婧愬啀鎻?锛屽垹瀹屾墠鍙戠幇鎻掍笉鍥炲幓锛屾簮鍏冧欢灏辨病浜嗭紙璐村洖鍘熶綅
    // 鍙槸鑷剤锛屽悓涓€澶勪篃涓嶆敹鏃跺悓鏍风櫧涓級銆備笂/涓嬶紙骞惰仈鑵匡級瀵瑰杺鍏诲苟鑱斾竴寰嬩笉鏀躲€?    // 鏂逛綅闂搁棬鍦ㄥ嚱鏁板紑澶村凡鏀剁獎鎴?LEFT/RIGHT锛岃繖閲屼笉鍐嶅彟鍒ゃ€?    int agx = -1, agy = -1;
    if(!FindLeafAnchor(target, &agx, &agy)) return FALSEQ;

    // 婧愮殑鐧昏鏍硷紙鑷剤鍥為€€鐢級锛氭壂鐭╅樀鎵惧埌瀹冭嚜宸?    int srcGx = -1, srcGy = -1;
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE && srcGx < 0; i++)
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++)
            if(DisplayMatrix[i][j] == Selected) { srcGx = i; srcGy = j; break; }

    SaveElemToBuffer(_selectBuffer,SelectedWhich,Selected,0);

    if(copy == FALSEQ) {
        DeleteSelectedFromProgram();   // 绉诲姩锛氬厛鎽樹笅鏉ワ紙姝ゅ埢 Selected 浠嶆槸婧愶級
    }
    SelectElement(agx, agy, state);
    WhatCanWeDoFromCursorAndTopology();
    if(!CanInsertOther && !CanInsertEnd) {
        if(copy == FALSEQ && srcGx >= 0) {   // 鐩爣鎷掓敹锛氳创鍥炲師浣?            MoveCursorNear(srcGx, srcGy);
            WhatCanWeDoFromCursorAndTopology();
            if(CanInsertOther || CanInsertEnd) PasteElement();
        }
        return FALSEQ;
    }
    PasteElement();
    return TRUEQ;
}
//-----------------------------------------------------------------------------
// Inside replacement (G5, CODESYS Pos.Inside "drop dead-centre to replace"):
// the dragged element lands ON an existing same-family element and takes its
// slot, surroundings untouched. Contacts over contacts only this round.
//-----------------------------------------------------------------------------
BOOL Circuit::InsertLeafAsReplacementOf(ElemLeaf *target, int which, ElemLeaf *leaf)
{
    if(target == nullptr || leaf == nullptr) return FALSEQ;
    if(which <= 0 || which == ELEM_PLACEHOLDER || which == ELEM_PADDING ||
        which == ELEM_COMMENT)
    {
        UiPort::CheckFree(leaf);
        return FALSEQ;
    }
    int tRung = -1, tParentWhich = 0, tIndex = -1, tWhich = 0;
    void *tParent = nullptr;
    if(!LocateLeaf(target, &tRung, &tParentWhich, &tParent, &tIndex, &tWhich)) {
        UiPort::CheckFree(leaf);
        return FALSEQ;
    }
    if(!SameReplaceFamily(which, tWhich)) {
        UiPort::CheckFree(leaf);
        return FALSEQ;
    }
    // Take the target out and drop the new element into its very slot: the
    // container entry keeps its position, so series order / parallel leg
    // number (and thereby any feed association) are untouched.
    const int state = target->selectedState;
    ForgetFromGrid(target);
    UiPort::CheckFree(target);
    if(tParentWhich == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(tParent);
        s->contents[tIndex].which = which;
        s->contents[tIndex].d.any = leaf;
    } else if(tParentWhich == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(tParent);
        p->contents[tIndex].which = which;
        p->contents[tIndex].d.any = leaf;
    } else {
        UiPort::CheckFree(leaf);   // unreachable: LocateLeaf yields the above two
        return FALSEQ;
    }
    Selected = leaf;
    SelectedWhich = which;
    leaf->selectedState = (state != SELECTED_NONE) ? state : SELECTED_LEFT;
    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

BOOL Circuit::ReplaceSelectedElementAt(ElemLeaf *target, BOOL copy)
{
    if(Selected == nullptr || target == nullptr) return FALSEQ;
    if(target == Selected) return FALSEQ;   // dropped onto itself: no-op
    int tRung = -1, tParentWhich = 0, tIndex = -1, tWhich = 0;
    void *tParent = nullptr;
    if(!LocateLeaf(target, &tRung, &tParentWhich, &tParent, &tIndex, &tWhich))
        return FALSEQ;
    if(!SameReplaceFamily(SelectedWhich, tWhich)) return FALSEQ;

    // Payload: the dragged element itself through the clipboard buffer (the
    // same serialisation route as move/copy). Renaming never fires for
    // contacts (they define no names) but keeps copy semantics uniform.
    SaveElemToBuffer(_selectBuffer, SelectedWhich, Selected, 0);
    void *any = nullptr;
    if(!LoadLeafFromBuffer(_selectBuffer, &any) || any == nullptr) return FALSEQ;
    ElemLeaf *leaf = static_cast<ElemLeaf *>(any);
    const int watch = _selectBuffer["Type"].toInt();
    RenameConflictingNames(watch, leaf);

    if(copy == TRUEQ)
        return InsertLeafAsReplacementOf(target, watch, leaf);

    // Move: swap the payload in FIRST (no failure path after this point),
    // then delete the source -- a drag landing is copy + delete-source,
    // exactly the CODESYS combination.
    ElemLeaf *src = Selected;
    const int srcWhich = SelectedWhich;
    if(!InsertLeafAsReplacementOf(target, watch, leaf)) return FALSEQ;

    Selected = src;
    SelectedWhich = srcWhich;
    DeleteSelectedFromProgram();

    // Selection lands on the replacement (the drag's cargo), not on wherever
    // the source deletion parked the caret.
    Selected = leaf;
    SelectedWhich = watch;
    leaf->selectedState = SELECTED_LEFT;
    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}
//-----------------------------------------------------------------------------
// 瀵肩嚎鍒犻櫎锛圕ODESYS 寮?閫変腑瀵肩嚎鎸?Del 鎷嗘敮璺?锛夌殑妯″瀷灞傘€傚绾垮湪缁撴瀯涓婃槸
// 闅愬紡鐨勶紙涓茶仈鍏冧欢闂村ぉ鐒惰繛鎺ワ紝妯″瀷閲屾病鏈?鏂紑"琛ㄧず锛夛紝鍙垹鐨勫彧鏈夊苟鑱旀敮璺細
// 鍛戒腑鏀矾閲屼换浣曞厓浠?鈫?鍒犻櫎鏁存潯鏀矾锛堣吙锛夛紱骞惰仈鍥犳鍙墿涓€鏉¤吙鏃舵妸鑵垮唴瀹?// 鎽婂钩鍥炵埗涓茶仈锛坈ontents 鏄粨鏋勪綋鍐呭畾闀挎暟缁勶紝鎼Щ鍗冲彲锛屾棤 realloc锛夈€?//-----------------------------------------------------------------------------
static BOOL ParallelContainsLeaf(const ElemSubcktParallel *par, const ElemLeaf *target);

static BOOL SeriesContainsLeaf(const ElemSubcktSeries *ss, const ElemLeaf *target)
{
    for(int i = 0; i < ss->count; i++) {
        if(ss->contents[i].d.any == static_cast<const void *>(target)) return TRUEQ;
        if(ss->contents[i].which == ELEM_PARALLEL_SUBCKT &&
           ParallelContainsLeaf(
               static_cast<ElemSubcktParallel *>(ss->contents[i].d.any), target))
            return TRUEQ;
    }
    return FALSEQ;
}

static BOOL ParallelContainsLeaf(const ElemSubcktParallel *par, const ElemLeaf *target)
{
    for(int i = 0; i < par->count; i++) {
        if(par->contents[i].d.any == static_cast<const void *>(target) ||
           SeriesContainsLeaf(par->contents[i].d.series, target))
            return TRUEQ;
    }
    return FALSEQ;
}

// 閫掑綊閲婃斁鏁存潯鑵?瀛愭爲锛氬彾鍏堜粠鏄剧ず鐭╅樀/閫変腑/澶氶€夐噷鎽樻帀鍐嶉噴鏀撅紝宓屽骞惰仈鍚岀悊
static void FreeSeriesDeep(Circuit *cir, ElemSubcktSeries *ss)
{
    for(int i = 0; i < ss->count; i++) {
        if(ss->contents[i].which == ELEM_PARALLEL_SUBCKT) {
            ElemSubcktParallel *par = ss->contents[i].d.parallel;
            // Legs are a series subckt or a bare leaf (see DeleteLegInSeries):
            // telling them apart keeps the leaf out of the series reader.
            for(int k = 0; k < par->count; k++) {
                if(par->contents[k].which == ELEM_SERIES_SUBCKT) {
                    FreeSeriesDeep(cir, par->contents[k].d.series);
                } else {
                    ElemLeaf *leaf = par->contents[k].d.leaf;
                    cir->ForgetFromGrid(leaf);
                    UiPort::CheckFree(leaf);
                }
            }
            UiPort::CheckFree(par);
        } else {
            ElemLeaf *leaf = ss->contents[i].d.leaf;
            cir->ForgetFromGrid(leaf);
            UiPort::CheckFree(leaf);
        }
    }
    UiPort::CheckFree(ss);
}

// 骞惰仈 par锛堝湪鐖朵覆鑱?ss[i] 澶勶級鍙墿涓€鏉¤吙锛氳吙鍐呭鎽婂钩杩?ss銆?// 鑵挎湁涓ょ褰㈡€侊細涓€娈典覆鑱旓紝鎴栬€呬竴鏋氬彾锛圛nsertAsParallelTo 鐩存帴鎶婂彾褰撹吙鎻掕繘鍘伙紝
// 鏄渶甯歌鐨勫舰鎬侊級鈥斺€?鍚庤€呮妸鍙舵暣浣撴惉鍥炵埗涓茶仈鍗冲彲锛屼笉蹇呯 contents 鏁扮粍銆?// 涓嶅垎杈ㄥ氨浼氭妸鍙跺綋涓茶仈璇?count/contents锛堣秺鐣岃锛夈€?static BOOL CollapseSingleLegParallel(ElemSubcktSeries *ss, int i)
{
    ElemSubcktParallel *par = ss->contents[i].d.parallel;
    if(par->contents[0].which != ELEM_SERIES_SUBCKT) {
        ss->contents[i].which = par->contents[0].which;
        ss->contents[i].d.any = par->contents[0].d.any;
        UiPort::CheckFree(par);
        return TRUEQ;
    }
    ElemSubcktSeries *leg = par->contents[0].d.series;
    const int extra = leg->count - 1;
    if(ss->count + extra > MAX_ELEMENTS_IN_SUBCKT) return FALSEQ;
    for(int j = ss->count - 1; j > i; j--)
        ss->contents[j + extra] = ss->contents[j];
    for(int k = 0; k < leg->count; k++)
        ss->contents[i + k] = leg->contents[k];
    ss->count += extra;
    UiPort::CheckFree(par);
    UiPort::CheckFree(leg);
    return TRUEQ;
}

// 鍦ㄤ覆鑱斿瓙鏍戦噷鎵惧寘鍚?target 鐨勫苟鑱斿苟鍒犲叾鑵匡紱宓屽鏃舵洿娣卞眰浼樺厛
static BOOL DeleteLegInSeries(Circuit *cir, ElemSubcktSeries *ss, ElemLeaf *target)
{
    for(int i = 0; i < ss->count; i++) {
        if(ss->contents[i].which != ELEM_PARALLEL_SUBCKT) continue;
        ElemSubcktParallel *par = ss->contents[i].d.parallel;
        for(int k = 0; k < par->count; k++) {
            if(par->contents[k].which != ELEM_SERIES_SUBCKT) continue;
            if(DeleteLegInSeries(cir, par->contents[k].d.series, target))
                return TRUEQ;
        }
        for(int k = 0; k < par->count; k++) {
            // 鑵垮彲鑳芥槸涓€娈典覆鑱旓紝涔熷彲鑳芥槸涓€鏋氬彾锛堣 CollapseSingleLegParallel锛夛細
            // 鎸?which 鍒嗚鲸锛屽埆鎶婂彾褰撲覆鑱旈€掕繘 SeriesContainsLeaf銆?            const BOOL bare = par->contents[k].which != ELEM_SERIES_SUBCKT;
            const BOOL hit =
                bare ? (par->contents[k].d.any == static_cast<const void *>(target))
                     : SeriesContainsLeaf(par->contents[k].d.series, target);
            if(!hit) continue;
            // 鎽樻帀鐨勬槸鍠傚吇鏀矾鐨勮吙锛氬厛鎶婅寮曡剼杩樺師鎴愬疄鍙傦紙涓嶇劧 $wf 鎮┖锛?            UnfeedPinForRemovedLeg(par, k);
            if(bare) {
                cir->ForgetFromGrid(par->contents[k].d.leaf);
                UiPort::CheckFree(par->contents[k].d.leaf);
            } else {
                FreeSeriesDeep(cir, par->contents[k].d.series);
            }
            for(int j = k + 1; j < par->count; j++)
                par->contents[j - 1] = par->contents[j];
            par->count--;
            if(par->count == 1)
                CollapseSingleLegParallel(ss, i);
            return TRUEQ;
        }
    }
    return FALSEQ;
}

BOOL Circuit::DeleteBranchContaining(ElemLeaf *target)
{
    if(target == nullptr) return FALSEQ;
    for(int r = 0; r < _plc->numRungs; r++) {
        if(DeleteLegInSeries(this, _plc->rungs[r], target)) {
            WhatCanWeDoFromCursorAndTopology();
            return TRUEQ;
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// 鏀矾锛堝苟鑱旇吙锛夊畾浣嶏細鎵惧埌"鍖呭惈 target 鐨勯偅涓苟鑱斿潡"涓?target 鎵€鍦ㄧ殑鑵夸笅鏍囥€?// 宓屽鏃跺彇鏈€鍐呭眰锛堜笌 DeleteLegInSeries 鍚屼竴鍙栬垗锛夈€傝吙鏃㈠彲鑳芥槸涓€鏋氬彾锛屼篃鍙兘鏄?// 涓€娈典覆鑱旓紝涓ょ閮借璁ゃ€?//-----------------------------------------------------------------------------
static BOOL FindInnermostParallelLeg(ElemSubcktSeries *ss, const ElemLeaf *target,
                                     ElemSubcktParallel **outPar, int *outLeg)
{
    for(int i = 0; i < ss->count; i++) {
        if(ss->contents[i].which != ELEM_PARALLEL_SUBCKT) continue;
        ElemSubcktParallel *par =
            static_cast<ElemSubcktParallel *>(ss->contents[i].d.any);
        for(int k = 0; k < par->count; k++) {
            if(par->contents[k].which != ELEM_SERIES_SUBCKT) continue;
            if(FindInnermostParallelLeg(par->contents[k].d.series, target,
                                        outPar, outLeg))
                return TRUEQ;
        }
        for(int k = 0; k < par->count; k++) {
            const BOOL bare = par->contents[k].which != ELEM_SERIES_SUBCKT;
            const BOOL hit =
                bare ? (par->contents[k].d.any == static_cast<const void *>(target))
                     : SeriesContainsLeaf(par->contents[k].d.series, target);
            if(!hit) continue;
            if(outPar) *outPar = par;
            if(outLeg) *outLeg = k;
            return TRUEQ;
        }
    }
    return FALSEQ;
}

BOOL Circuit::IsInParallelLeg(const ElemLeaf *target) const
{
    if(target == nullptr) return FALSEQ;
    for(int r = 0; r < _plc->numRungs; r++) {
        if(FindInnermostParallelLeg(_plc->rungs[r], target, nullptr, nullptr))
            return TRUEQ;
    }
    return FALSEQ;
}

BOOL Circuit::CanMoveBranchWithinParallel(const ElemLeaf *target, BOOL up) const
{
    if(target == nullptr) return FALSEQ;
    for(int r = 0; r < _plc->numRungs; r++) {
        ElemSubcktParallel *par = nullptr;
        int leg = -1;
        if(!FindInnermostParallelLeg(_plc->rungs[r], target, &par, &leg)) continue;
        return up ? ((leg > 0) ? TRUEQ : FALSEQ)
                  : ((leg + 1 < par->count) ? TRUEQ : FALSEQ);
    }
    return FALSEQ;
}

BOOL Circuit::LegContainsSelected(int which, void *any) const
{
    if(Selected == nullptr || any == nullptr) return FALSEQ;
    if(which != ELEM_SERIES_SUBCKT)
        return (static_cast<ElemLeaf *>(any) == Selected) ? TRUEQ : FALSEQ;
    return SeriesContainsLeaf(static_cast<ElemSubcktSeries *>(any), Selected);
}

BOOL Circuit::MoveBranchWithinParallel(ElemLeaf *target, BOOL up)
{
    if(target == nullptr) return FALSEQ;
    for(int r = 0; r < _plc->numRungs; r++) {
        ElemSubcktParallel *par = nullptr;
        int leg = -1;
        if(!FindInnermostParallelLeg(_plc->rungs[r], target, &par, &leg)) continue;
        const int dst = up ? leg - 1 : leg + 1;
        if(dst < 0 || dst >= par->count) return FALSEQ;
        // 鍙崲涓ゆ潯鑵跨殑娆″簭锛氭暣涓?contents 椤瑰璋冿紝鍏冧欢鏈韩涓嶅姩锛堥€変腑涔熶笉涓級
        const auto tmp = par->contents[leg];
        par->contents[leg] = par->contents[dst];
        par->contents[dst] = tmp;
        WhatCanWeDoFromCursorAndTopology();
        return TRUEQ;
    }
    return FALSEQ;
}
void Circuit::CopyElement()
{
    _selectBuffer=QJsonObject();
    SaveElemToBuffer(_selectBuffer,SelectedWhich,Selected,0);
}
//-----------------------------------------------------------------------------
// 绮樿创閲嶅悕鏀瑰彿锛?2锛夛細琚矘璐寸墖娈甸噷鐨?*瀹氫箟鍨嬪悕瀛?*鈥斺€旂嚎鍦堛€佸畾鏃跺櫒/璁℃暟鍣ㄣ€?// RS 鐨?Q銆佺Щ浣嶅瘎瀛樺櫒鍩哄悕锛堝惈娲剧敓绾у悕锛夈€丼T_CALL 瀹炰緥鍚嶁€斺€斾笌鐩爣绋嬪簭閲屼换浣?// 宸插嚭鐜扮殑鍚嶅瓧锛堝畾涔夋垨寮曠敤閮界畻锛夋挒鍚嶆椂锛屾崲涓嬩竴涓┖闂插熬鍙凤紙T0鈫扵1銆乫oo_1鈫抐oo_2锛?// 鏃犲熬鍙疯ˉ _1銆乢2鈥︼級锛屽苟鎶婄墖娈靛唴閮ㄥ瀹冪殑寮曠敤鍚屾鏀癸紝鐗囨澶栫殑寮曠敤涓嶅姩銆?// 杩欐牱鍚屼竴娈甸€昏緫鍙嶅绮樿创寰楀埌鐨勬槸浜掔浉鐙珛鐨勫壇鏈紝鑰屼笉鏄笌鏃㈡湁鍏冧欢鎮勬倓鍏辩敤
// 鐘舵€佹Ы锛堢紪璇戞湡鐨?CheckVariableNames 鍙嫤"璺ㄧ被鍐茬獊"锛屽悓绫婚噸鍚嶅畠鏀捐锛夈€?//-----------------------------------------------------------------------------
namespace {

struct LdPasteDef {
    std::string name;
    int stages = 0;   // 绉讳綅瀵勫瓨鍣細娲剧敓绾у悕 name1..name(stages-1) 涓庢湰鍚嶅悓杩涢€€
};

using LdNameSink = std::function<void(char *, size_t)>;

// 鍗曚釜"鍙橀噺鍚嶆枃鏈瓧娈?閫愬瓧娈佃闂細f 鎷垮埌缂撳啿涓庡閲忥紝璇?鍐欓兘鍦ㄩ噷闈㈠仛銆?// 鏍囩锛圝MP/LBL锛変笌 POU 鍚嶏紙stCall.pou锛変笉鍦ㄥ彉閲忓懡鍚嶇┖闂撮噷锛屽埢鎰忎笉鏀讹紱
// ST_CALL 鐨?mapping 鍚爣鐐癸紝鐢卞崟鐙殑 mapping sink 鎸?token 澶勭悊銆?void VisitLdLeafFields(int which, ElemLeaf *l, const LdNameSink &name,
                       const LdNameSink &mapping)
{
    switch(which) {
        case ELEM_CONTACTS:
            name(l->d.contacts.name, sizeof(l->d.contacts.name));
            break;
        case ELEM_COIL:
            name(l->d.coil.name, sizeof(l->d.coil.name));
            break;
        case ELEM_TON:
        case ELEM_TOF:
        case ELEM_RTO:
            name(l->d.timer.name, sizeof(l->d.timer.name));
            name(l->d.timer.delay, sizeof(l->d.timer.delay));
            break;
        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC:
            name(l->d.counter.name, sizeof(l->d.counter.name));
            name(l->d.counter.max, sizeof(l->d.counter.max));
            break;
        case ELEM_RES:
            name(l->d.reset.name, sizeof(l->d.reset.name));
            break;
        case ELEM_MOVE:
            name(l->d.move.src, sizeof(l->d.move.src));
            name(l->d.move.dest, sizeof(l->d.move.dest));
            break;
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
            name(l->d.math.op1, sizeof(l->d.math.op1));
            name(l->d.math.op2, sizeof(l->d.math.op2));
            name(l->d.math.dest, sizeof(l->d.math.dest));
            break;
        case ELEM_EQU:
        case ELEM_NEQ:
        case ELEM_GRT:
        case ELEM_GEQ:
        case ELEM_LES:
        case ELEM_LEQ:
            name(l->d.cmp.op1, sizeof(l->d.cmp.op1));
            name(l->d.cmp.op2, sizeof(l->d.cmp.op2));
            break;
        case ELEM_RANGE:
            name(l->d.range.max, sizeof(l->d.range.max));
            name(l->d.range.min, sizeof(l->d.range.min));
            name(l->d.range.base, sizeof(l->d.range.base));
            name(l->d.range.op, sizeof(l->d.range.op));
            break;
        case ELEM_SHIFT_REGISTER:
            name(l->d.shiftRegister.name, sizeof(l->d.shiftRegister.name));
            break;
        case ELEM_LOOK_UP_TABLE:
            name(l->d.lookUpTable.dest, sizeof(l->d.lookUpTable.dest));
            name(l->d.lookUpTable.index, sizeof(l->d.lookUpTable.index));
            break;
        case ELEM_SERVO_MOVE:
        case ELEM_SERVO_HOME:
        case ELEM_SERVO_ENABLE:
        case ELEM_SERVO_JOG:
        case ELEM_SERVO_STOP:
            name(l->d.servo.axis, sizeof(l->d.servo.axis));
            name(l->d.servo.abs, sizeof(l->d.servo.abs));
            name(l->d.servo.position, sizeof(l->d.servo.position));
            name(l->d.servo.speed, sizeof(l->d.servo.speed));
            name(l->d.servo.acc, sizeof(l->d.servo.acc));
            name(l->d.servo.dec, sizeof(l->d.servo.dec));
            break;
        case ELEM_RS:
            name(l->d.rs.set, sizeof(l->d.rs.set));
            name(l->d.rs.reset, sizeof(l->d.rs.reset));
            name(l->d.rs.q, sizeof(l->d.rs.q));
            break;
        case ELEM_ST_CALL:
            name(l->d.stCall.instance, sizeof(l->d.stCall.instance));
            mapping(l->d.stCall.mapping, sizeof(l->d.stCall.mapping));
            break;
        default:
            // 娉ㄩ噴/鏍囩/鍗犱綅/鐭帴/寮€鏂?鍗曡Е鍙戠瓑娌℃湁鍙橀噺鍚嶅瓧娈?            break;
    }
}

void VisitLdCircuitFields(int which, void *any, const LdNameSink &name,
                          const LdNameSink &mapping)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        for(int i = 0; i < s->count; i++)
            VisitLdCircuitFields(s->contents[i].which, s->contents[i].d.any,
                                 name, mapping);
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        for(int i = 0; i < p->count; i++)
            VisitLdCircuitFields(p->contents[i].which, p->contents[i].d.any,
                                 name, mapping);
        return;
    }
    VisitLdLeafFields(which, static_cast<ElemLeaf *>(any), name, mapping);
}

// "褰㈠弬=瀹炲弬,褰㈠弬=瀹炲弬" 鐨勫疄鍙備晶閫愪釜鍙栧嚭锛堝幓涓ょ绌虹櫧锛?void ForEachLdMappingActual(const char *mapping,
                            const std::function<void(const std::string &)> &f)
{
    if(mapping == nullptr || mapping[0] == '\0') return;
    const std::string m(mapping);
    size_t start = 0;
    for(;;) {
        const size_t comma = m.find(',', start);
        const size_t end = comma == std::string::npos ? m.size() : comma;
        const size_t eq = m.find('=', start);
        if(eq != std::string::npos && eq < end) {
            size_t b = eq + 1;
            while(b < end && (m[b] == ' ' || m[b] == '\t')) b++;
            size_t e = end;
            while(e > b && (m[e - 1] == ' ' || m[e - 1] == '\t')) e--;
            if(e > b) f(m.substr(b, e - b));
        }
        if(comma == std::string::npos) break;
        start = comma + 1;
    }
}

// 鏄犲皠涓茬殑瀹炲弬渚ф寜鏀瑰悕琛ㄩ噸鍐欙細瀹炲弬鏂囨湰鍛戒腑灏辨暣浣撴崲锛?$wf_<瀹炰緥>_<褰㈠弬>" 杩欑
// 鍠傚吇涓存椂鐨勫墠缂€闅忓疄渚嬪悕璧帮紝涓?AddStCallInputBranch 鍚屼竴鍛藉悕绾﹀畾
std::string RewriteLdMapping(const std::string &m,
                             const std::map<std::string, std::string> &ren)
{
    std::vector<std::string> segs;
    size_t start = 0;
    for(;;) {
        const size_t comma = m.find(',', start);
        segs.push_back(m.substr(start, comma == std::string::npos
                                           ? std::string::npos : comma - start));
        if(comma == std::string::npos) break;
        start = comma + 1;
    }
    std::string out;
    for(size_t si = 0; si < segs.size(); si++) {
        if(si != 0) out += ',';
        const std::string &seg = segs[si];
        const size_t eq = seg.find('=');
        if(eq == std::string::npos) { out += seg; continue; }
        size_t b = eq + 1;
        while(b < seg.size() && (seg[b] == ' ' || seg[b] == '\t')) b++;
        size_t e = seg.size();
        while(e > b && (seg[e - 1] == ' ' || seg[e - 1] == '\t')) e--;
        const std::string tok = seg.substr(b, e - b);
        std::string rep = tok;
        const auto it = ren.find(tok);
        if(it != ren.end()) {
            rep = it->second;
        } else {
            for(const auto &kv : ren) {
                const std::string wf = "$wf_" + kv.first + "_";
                if(tok.rfind(wf, 0) == 0) {
                    rep = "$wf_" + kv.second + "_" + tok.substr(wf.size());
                    break;
                }
            }
        }
        out += seg.substr(0, b) + rep + seg.substr(e);
    }
    return out;
}

// 涓€娈电數璺噷鎵€鏈夊嚭鐜拌繃鐨勫悕瀛楋紙瀹氫箟瀛楁 + 鎿嶄綔鏁?+ 鏄犲皠瀹炲弬锛夛紝钀藉埌 names
void CollectLdNames(int which, void *any, std::set<std::string> *names)
{
    VisitLdCircuitFields(which, any,
        [names](char *buf, size_t) {
            if(buf != nullptr && buf[0] != '\0') names->insert(buf);
        },
        [names](char *buf, size_t) {
            ForEachLdMappingActual(buf, [names](const std::string &a) { names->insert(a); });
        });
}

// 鐗囨閲岀殑瀹氫箟鍨嬪悕瀛楋紙鍙敼鍙风殑閭ｄ簺锛?void CollectLdDefinedNames(int which, void *any, std::vector<LdPasteDef> *defs)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        for(int i = 0; i < s->count; i++)
            CollectLdDefinedNames(s->contents[i].which, s->contents[i].d.any, defs);
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        for(int i = 0; i < p->count; i++)
            CollectLdDefinedNames(p->contents[i].which, p->contents[i].d.any, defs);
        return;
    }
    ElemLeaf *l = static_cast<ElemLeaf *>(any);
    const char *src = nullptr;
    int stages = 0;
    switch(which) {
        case ELEM_COIL:      src = l->d.coil.name; break;
        case ELEM_TON:
        case ELEM_TOF:
        case ELEM_RTO:       src = l->d.timer.name; break;
        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC:       src = l->d.counter.name; break;
        case ELEM_RS:        src = l->d.rs.q; break;
        case ELEM_SHIFT_REGISTER:
            src = l->d.shiftRegister.name;
            stages = l->d.shiftRegister.stages;
            break;
        case ELEM_ST_CALL:   src = l->d.stCall.instance; break;
        default:             return;
    }
    if(src != nullptr && src[0] != '\0') defs->push_back({src, stages});
}

// 涓嬩竴涓┖闂插熬鍙凤細鏈夊熬鏁板瓧鎸夊師浣嶆暟閫掑锛圱0鈫扵1銆乀09鈫扵10锛夛紝鏃犲熬鍙疯ˉ _1銆乢2鈥?std::string NextFreeLdName(const std::string &base, const std::set<std::string> &taken)
{
    size_t p = base.size();
    while(p > 0 && isdigit(static_cast<unsigned char>(base[p - 1]))) p--;
    const std::string prefix = base.substr(0, p);
    const std::string digits = base.substr(p);
    if(!digits.empty()) {
        unsigned long long v = strtoull(digits.c_str(), nullptr, 10);
        for(;;) {
            std::string suf = std::to_string(++v);
            if(suf.size() < digits.size())
                suf.insert(0, digits.size() - suf.size(), '0');
            const std::string cand = prefix + suf;
            if(!taken.count(cand)) return cand;
        }
    }
    for(unsigned long long i = 1;; i++) {
        const std::string cand = base + "_" + std::to_string(i);
        if(!taken.count(cand)) return cand;
    }
}

void ApplyLdRenames(int which, void *any, const std::map<std::string, std::string> &ren)
{
    VisitLdCircuitFields(which, any,
        [&ren](char *buf, size_t cap) {
            if(buf == nullptr || buf[0] == '\0') return;
            const auto it = ren.find(buf);
            if(it == ren.end()) return;
            snprintf(buf, cap, "%s", it->second.c_str());
        },
        [&ren](char *buf, size_t cap) {
            if(buf == nullptr || buf[0] == '\0') return;
            snprintf(buf, cap, "%s", RewriteLdMapping(buf, ren).c_str());
        });
}

} // namespace

void Circuit::RenameConflictingNames(int which, void *any)
{
    if(_plc == nullptr || any == nullptr) return;

    std::vector<LdPasteDef> defs;
    CollectLdDefinedNames(which, any, &defs);
    if(defs.empty()) return;   // 瑙︾偣/杩愮畻鍧楄繖绫诲彧寮曠敤涓嶅畾涔夛細娌℃湁瑕侀伩璁╃殑鍚嶅瓧

    // 鍐茬獊 = 鍚嶅瓧鍦ㄧ洰鏍囩▼搴忛噷鍑虹幇杩囷紙褰撳畾涔夋垨褰撳紩鐢ㄩ兘绠楋級銆傜墖娈佃嚜韬殑鍚嶅瓧涓嶅弬涓?    // 鍐茬獊鍒ゅ畾锛屼絾鍙備笌"绌洪棽"鍒ゅ畾鈥斺€斿埆鎶婄墖娈甸噷鐨?T0 鏀规垚鐗囨閲屽彟涓€涓紩鐢ㄧ潃鐨?T1銆?    std::set<std::string> destNames;
    for(int i = 0; i < _plc->numRungs; i++)
        if(_plc->rungs[i] != nullptr)
            CollectLdNames(ELEM_SERIES_SUBCKT, _plc->rungs[i], &destNames);
    std::set<std::string> taken = destNames;
    CollectLdNames(which, any, &taken);

    std::map<std::string, std::string> ren;
    for(const LdPasteDef &d : defs) {
        if(ren.count(d.name)) continue;
        char stage[MAX_NAME_LEN];
        auto groupClash = [&](const std::string &base) {
            if(destNames.count(base)) return true;
            for(int i = 1; i < d.stages; i++) {
                snprintf(stage, sizeof(stage), "%s%d", base.c_str(), i);
                if(destNames.count(stage)) return true;
            }
            return false;
        };
        if(!groupClash(d.name)) continue;

        // 鍩哄悕涓庡叏閮ㄦ淳鐢熺骇鍚嶉兘绌洪棽鎵嶇畻涓€涓€欓€夛紱琚嫆灏辨寜鍊欓€夌户缁姞鍙烽噸璇?        std::string cand = d.name;
        for(;;) {
            cand = NextFreeLdName(cand, taken);
            bool whole = true;
            for(int i = 1; whole && i < d.stages; i++) {
                snprintf(stage, sizeof(stage), "%s%d", cand.c_str(), i);
                whole = taken.count(stage) == 0;
            }
            if(whole) break;
        }
        taken.insert(cand);
        ren[d.name] = cand;
        char stageNew[MAX_NAME_LEN];
        for(int i = 1; i < d.stages; i++) {
            snprintf(stage, sizeof(stage), "%s%d", d.name.c_str(), i);
            snprintf(stageNew, sizeof(stageNew), "%s%d", cand.c_str(), i);
            taken.insert(stageNew);
            ren[stage] = stageNew;
        }
    }
    if(ren.empty()) return;
    ApplyLdRenames(which, any, ren);
}

ElemLeaf *Circuit::PasteElement()
{
    void* any=nullptr;
    LoadLeafFromBuffer(_selectBuffer,&any);
    int watch=_selectBuffer["Type"].toInt();
    auto em=reinterpret_cast<ElemLeaf*>(any);
    // 娉ㄩ噴蹇呴』鐙崰涓€涓绾э紙杩欐槸鏈伐绋嬬殑涓嶅彉閲忥細GenerateIntermediateCode 鍙烦杩?    // count==1 鐨勬敞閲婃绾э紝codegen 鐨?ELEM_COMMENT 鍒嗘敮涔熷彧鎸?鏁存绾ц烦杩?澶勭悊锛夈€?    // 鍏跺畠鍏冧欢閮藉厛鏌?CanInsertComment/CanInsertEnd 鍐?AddLeaf锛屽敮鐙繖閲岀洿鎺?AddLeaf锛?    // 浜庢槸"澶嶅埗娉ㄩ噴 鈫?閫変腑涓€涓Е鐐?鈫?绮樿创"浼氶€犲嚭 count>=2 鐨勬敞閲婃绾с€?    if(watch == ELEM_COMMENT && !CanInsertComment) {
        LdUtil::Error(Lang::Tr(
            "Cannot paste a comment here: a comment must be the only element in "
            "its rung. Click an empty row (---) first, or paste into a new rung."));
        UiPort::CheckFree(any);
        return nullptr;
    }
    // 涓?MoveElement锛堟嫋鏀捐矾寰勶級鍚屾鐨勬彃鍏ラ椄闂ㄣ€傛鍓?PasteElement 鍙煡浜?    // CanInsertComment 灏辩洿鎺?AddLeaf锛岃€?AddLeafWorker 鐨?SELECTED_RIGHT 鍒嗘敮
    // 鏃犳潯浠舵妸鏂板厓浠舵彃鍒?i+1 鈥斺€?浜庢槸銆岀嚎鍦堜笂鏀惧厜鏍?鈫?澶嶅埗涓€涓嚎鍦?鈫?Ctrl+V銆?    // 鑳介€犲嚭鍚屼竴姊骇涓や釜绾垮湀锛岃繚鍙?WhatCanWeDoFromCursorAndTopology 閲?    // "涓€鏉℃绾ф渶澶氫竴涓粓缁撶" 鐨勪笉鍙橀噺锛圝MP/LBL/RET/RES 鍚岀悊锛夈€?    // 鎷栨斁璺緞鏈夐椄闂ㄣ€佺矘璐磋矾寰勬病鏈夛紝鏄笂涓€杞ˉ涓叉帴闂搁棬鏃舵紡鎺夌殑涓€鏃佽矾銆?    if(!CanInsertOther && !CanInsertEnd) {
        UiPort::CheckFree(any);
        return nullptr;
    }
    // 缁堢粨绗︾被瑕佸崟鐙棶 CanInsertEnd锛氬甫 ENO 鐨勬柟鍧椾袱涓椄闂ㄩ兘寮€锛堝彲涓叉帴锛夛紝
    // 浣嗙嚎鍦堜箣鍚庝粛鍙兘鏀跺熬锛屼笉鑳藉啀鎻掍竴涓嚎鍦堛€?    const bool terminal =
        watch == ELEM_COIL || watch == ELEM_JMP || watch == ELEM_LBL ||
        watch == ELEM_RET  || watch == ELEM_RES;
    if(terminal && !CanInsertEnd) {
        UiPort::CheckFree(any);
        return nullptr;
    }
    // 钀藉湴鍓嶅厛閬胯閲嶅悕锛氬畾涔夊瀷鍚嶅瓧涓庣洰鏍囩▼搴忔挒浜嗗氨鏀瑰彿锛堣 RenameConflictingNames锛?    RenameConflictingNames(watch, em);
    if(!AddLeaf(watch,em)) {
        // AddLeaf 澶辫触鏃朵笉浼氭帴绠?any锛屽師鍏堣繖閲岀洿鎺ユ硠婕忥紱椤烘墜鍥炴敹銆?        UiPort::CheckFree(any);
        return nullptr;
    }
    return _lastAddedLeaf;
}
void Circuit::CopyRung(int atRung)
{
    _rungBuffer=QJsonObject();
    auto i=atRung >= 0 ? atRung : RungContainingSelected();
    if(i>=0)
        SaveElemToBuffer(_rungBuffer,ELEM_SERIES_SUBCKT,_plc->rungs[i],0);
}
void Circuit::MoveRung(int atRung)
{
    _rungBuffer=QJsonObject();
    auto i=atRung >= 0 ? atRung : RungContainingSelected();
    if(i>=0)
        SaveElemToBuffer(_rungBuffer,ELEM_SERIES_SUBCKT,_plc->rungs[i],0);
    DeleteSelectedRung(atRung);
}
void Circuit::PasteRung(int atRung)
{
    if(_plc->numRungs >= (MAX_RUNGS - 1)) {
        LdUtil::Error(Lang::Tr("缃戠粶鏁板凡杈句笂闄愶紙褰撳墠 %d锛屼笂闄?%d锛夛紝鏃犳硶鍐嶇矘璐淬€?),
                      _plc->numRungs, MAX_RUNGS - 1);
        return;
    }

    int i = atRung >= 0 ? atRung : RungContainingSelected();
    if(i < 0) return;
    i++;
    memmove(&_plc->rungs[i+1], &_plc->rungs[i],
        (_plc->numRungs - i)*sizeof(_plc->rungs[0]));
    ElemSubcktSeries *rung = LoadSeriesFromBuffer(_rungBuffer);
    // 钀藉湴鍓嶅厛閬胯閲嶅悕锛氭暣娈垫绾х殑瀹氫箟鍨嬪悕瀛椾笌绋嬪簭閲屽凡鏈夊悕瀛楁挒浜嗗氨鏀瑰彿
    // 锛堣 RenameConflictingNames锛?    RenameConflictingNames(ELEM_SERIES_SUBCKT, rung);
    _plc->rungs[i] = rung;
    (_plc->numRungs)++;
    WhatCanWeDoFromCursorAndTopology();
}
//-----------------------------------------------------------------------------
// 鍓创鏉胯浇鑽凤細鎶婂唴閮ㄥ垎绂荤殑涓や釜 JSON 缂撳啿锛堝厓绱?/ 鏁寸骇锛夋墦鍖呮垚涓€娈?UTF-8 鏂囨湰銆?// 涓轰粈涔堟槸鏂囨湰锛氳繖浠借浇鑽疯杩囦袱閲嶈竟鐣?鈥斺€?绯荤粺鍓创鏉匡紙MIME锛変笌 ladder DLL
//锛圕++ 瀵硅薄涓嶈兘璺?DLL 浼狅級锛屾枃鏈槸涓よ竟閮借鐨勫敮涓€褰㈡€併€傝惤鍥炴潵鏃朵粛璧版棦鏈夌殑
// PasteElement/PasteRung锛屼簬鏄噸鍚嶉伩璁┿€佹敞閲婃姢鏍忚繖浜涙棦鏈夎涔変竴鏉′笉钀姐€?// 鍏冪礌涓庢暣绾у悇鍗犱竴涓敭锛堜笉鏄簩閫変竴锛夛細妯″瀷閲屾湰鏉ュ氨鏄袱涓嫭绔嬬紦鍐诧紝绮樺摢涓€涓?// 鐢辩敤鎴峰彂鐨勬槸鍝潯绮樿创鍛戒护鍐冲畾锛岃浇鑽峰彧鏄妸瀹冧滑鐓у師鏍锋惉鍑哄幓銆佹惉鍥炴潵銆?//-----------------------------------------------------------------------------
std::string Circuit::ClipboardPayload() const
{
    QJsonObject o;
    o["app"] = QStringLiteral("ladderapp-ld");
    o["version"] = 1;
    if(!_selectBuffer.isEmpty()) o["elem"] = _selectBuffer;
    if(!_rungBuffer.isEmpty()) o["rung"] = _rungBuffer;
    if(o.size() <= 2) return std::string();   // 鍙湁 app/version锛氭病鏈夊彲鎼殑涓滆タ
    return QJsonDocument(o).toJson(QJsonDocument::Compact).toStdString();
}

BOOL Circuit::SetClipboardPayload(const std::string &text)
{
    if(text.empty()) return FALSEQ;
    const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(text));
    if(!doc.isObject()) return FALSEQ;
    const QJsonObject o = doc.object();
    // 璁ゆ潵婧愶細鍓创鏉夸笂鍙兘鏄埆浜虹殑鏂囨湰锛堜粠鍒澶嶅埗鐨勪竴娈靛瓧锛夛紝涓嶅綋鎴愭垜浠殑杞借嵎
    if(o.value("app").toString() != QStringLiteral("ladderapp-ld")) return FALSEQ;
    const QJsonObject elem = o.value("elem").toObject();
    const QJsonObject rung = o.value("rung").toObject();
    if(elem.isEmpty() && rung.isEmpty()) return FALSEQ;
    if(!elem.isEmpty()) _selectBuffer = elem;
    if(!rung.isEmpty()) _rungBuffer = rung;
    return TRUEQ;
}

bool Circuit::HasClipboard() const
{
    return !_selectBuffer.isEmpty() || !_rungBuffer.isEmpty();
}

ElemSubcktSeries* Circuit::LoadSeriesFromBuffer(const QJsonObject& o)
{
    void *any;
    int which;
    ElemSubcktSeries *ret = AllocSubcktSeries();
    CopyMetaText(ret->name, MAX_NAME_LEN, o["RungName"].toString());
    CopyMetaText(ret->comment, MAX_COMMENT_LEN, o["RungComment"].toString());
    SanitizeCorruptMetaText(ret->name);
    SanitizeCorruptMetaText(ret->comment);
    ret->collapsed = o["RungCollapsed"].toInt() != 0;
    // 涔︾/鏂偣锛堢█鐤忛敭锛涚己閿?= 鏃狅級
    ret->bookmark = o["RungBookmark"].toInt();
    ret->breakpoint = o["RungBreakpoint"].toInt() != 0;
    // 鑰佸伐绋嬫病鏈?RungCommentShown 瀛楁锛氬彧瑕佸瓨杩囨敞閲婂唴瀹瑰氨榛樿闇插嚭娉ㄩ噴琛?    ret->commentShown = o.contains("RungCommentShown")
        ? o["RungCommentShown"].toInt() != 0 : ret->comment[0] != '\0';
    // 鑴忔敞閲婅涓婇潰娓呯┖鍚庡埆鍐嶆拺鍑轰竴鏉＄┖娉ㄩ噴琛岋紙姝ｅ父娴佺▼娓呮敞閲婁細鍚屾椂鏀跺洖
    // commentShown锛屽彧鏈夋崯鍧忔暟鎹細钀藉埌杩欎釜缁勫悎锛?    if(ret->commentShown && ret->comment[0] == '\0') ret->commentShown = false;
    // 鑰佸伐绋嬫病鏈?RungDisabled 瀛楁锛氱己鐪?= 鍙備笌缂栬瘧锛堜笌鍘嗗彶琛屼负涓€鑷达級
    ret->disabled = o["RungDisabled"].toInt() != 0;
    auto arr=o["Leafs"].toArray();
    int cnt=0;
    for(auto l : arr){
        auto leaf=l.toObject();
        which=leaf["Type"].toInt();
        if(which==ELEM_PARALLEL_SUBCKT){
            any=LoadParallelFromBuffer(leaf);
            if(!any) return nullptr;
        }else if(LoadLeafFromBuffer(leaf, &any)) {
            // got it
        } else {
            return nullptr;
        }
        ret->contents[cnt].which = which;
        ret->contents[cnt].d.any = any;
        cnt++;
        if(cnt >= MAX_ELEMENTS_IN_SUBCKT) return nullptr;
    }
    ret->count = cnt;
    return ret;
}
BOOL Circuit::LoadProjectFromBuffer(const QJsonObject& proj)
{
    FreeEntireProgram();
    _plc->mcuClock=proj["Crystal"].toInt();
    _plc->cycleTime=proj["Cycle"].toInt();
    _plc->baudRate=proj["Baud"].toInt();
    auto prog=proj["Program"].toArray();
    auto rung=0;
    for(auto r: prog){
        // 鎻掑叆/绮樿创璺緞閮芥煡杩囦笂闄愶紙AddRung 涓?PasteRung 鍒?MAX_RUNGS-1锛屽彸閿彍鍗?        // 涔熸寜瀹?disable锛夛紝鍞嫭璇绘枃浠惰繖鏉¤矾鐩存帴 _plc->rungs[rung++] 涓嶅垽鐣岋細
        // 鈮?9 涓綉缁滅殑宸ョ▼浼氭妸 rungs[] 涔嬪悗鐨?rungPowered[]/numRungs 鍐叉帀銆?        if(rung >= MAX_RUNGS) {
            LdUtil::Fatal("宸ョ▼鏂囦欢鐨勭綉缁滄暟锛?d锛夎秴杩囦笂闄?%d銆?,
                          static_cast<int>(prog.size()), MAX_RUNGS);
            goto failed;
        }
        _plc->rungs[rung]=LoadSeriesFromBuffer(r.toObject());
        if(!_plc->rungs[rung])
            goto failed;
        rung++;
    }
    _plc->numRungs = rung;
    // P5b B1锛氳杞藉嚭鍙ｆ妸 $wf_ 鍠傚吇瀵规姌杩涚粨鏋勶紙骞傜瓑锛涜€佸伐绋嬫墦寮€鍗虫淳鐢燂紝鏂版。鐢?    // "Feed" 璇诲洖鐨勫€艰嚜璇侊級銆侭1 涓嶆崲娑堣垂鐐癸紝鍠傚吇鏃ц矾寰勪粛鏉冨▉銆?    for(int i = 0; i < _plc->numRungs; i++)
        LdFeedPinsSync(ELEM_SERIES_SUBCKT, _plc->rungs[i]);
    if(rung==0)
        goto failed;
    // 鎻忚堪琛ㄦ暣寮犺窡鐫€宸ョ▼璧帮細閿己澶?= "杩欎唤宸ョ▼娌℃湁鎻忚堪"锛屽繀椤绘竻鎴愮┖琛ㄣ€?    // 鍘熸潵鍙湪閿瓨鍦ㄦ椂瑕嗙洊锛屼簬鏄笂涓€浠藉伐绋嬬殑鎻忚堪浼氱暀鍦?Circuit 閲屻€佽涓嬩竴娆?    // 淇濆瓨鍐欒繘鏂板伐绋嬶紙瑁呰浇澶辫触璧?NewProgram() 鏃朵篃鏄悓涓€涓畫鐣欙級銆?    _comments = proj.contains("Comments") ? proj["Comments"].toObject()
                                          : QJsonObject();
    return TRUEQ;
failed:
    NewProgram();
    LdUtil::Error(Lang::Tr("File format error; perhaps this program is for a newer version "
            "of LDDiagram?"));
    return FALSEQ;
}
BOOL Circuit::SaveProjectToBuffer(QJsonObject& proj)
{
    proj["Crystal"]=_plc->mcuClock;
    proj["Cycle"]=_plc->cycleTime;
    proj["Baud"]=_plc->baudRate;
    proj["Version"]="1.0";
    proj["Comments"]=_comments;
    QJsonArray rungs;
    for(int i = 0; i < _plc->numRungs; i++) {
        QJsonObject leaf;
        SaveElemToBuffer(leaf, ELEM_SERIES_SUBCKT, _plc->rungs[i], 0);
        rungs.append(leaf);
    }
    proj["Program"]=rungs;
    return TRUEQ;
}
//-----------------------------------------------------------------------------
// Load a project from a saved project description files. This describes the
// program, the target processor, plus certain configuration settings (cycle
// time, processor clock, etc.). Return TRUE for success, FALSEQ if anything
// went wrong.
//-----------------------------------------------------------------------------
BOOL Circuit::LoadProjectFromFile(char *filename,IOList* ioList)
{
    FreeEntireProgram();

    FILE *f = fopen(filename, "r");
    if(!f) return FALSEQ;

    char line[512];
    int crystal, cycle, baud;

    while(fgets(line, sizeof(line), f)) {
        ManageLineEnding(line);
        if(strcmp(line, "IO LIST\n")==0) {
            if(ioList!=nullptr){
                if(!ioList->LoadIoListFromFile(f)) {
                    fclose(f);
                    return FALSEQ;
                }
            }
        } else if(sscanf(line, "CRYSTAL=%d", &crystal)) {
            _plc->mcuClock = crystal;
        } else if(sscanf(line, "CYCLE=%d", &cycle)) {
            _plc->cycleTime = cycle;
        } else if(sscanf(line, "BAUD=%d", &baud)) {
            _plc->baudRate = baud;
        } else if(memcmp(line, "COMPILED=", 9)==0) {
        } else if(memcmp(line, "MICRO=", 6)==0) {
        } else if(strcmp(line, "PROGRAM\n")==0) {
            break;
        }
    }
    if(strcmp(line, "PROGRAM\n") != 0) goto failed;

    int rung;
    for(rung = 0;;) {
        if(!fgets(line, sizeof(line), f)) break;
        ManageLineEnding(line);

        if(strcmp(line, "RUNG\n")!=0) goto failed;

        _plc->rungs[rung] = LoadSeriesFromFile(f);

        if(!_plc->rungs[rung])
            goto failed;

        rung++;
    }
    _plc->numRungs = rung;

    fclose(f);
    return TRUEQ;

failed:
    fclose(f);
    NewProgram();
    LdUtil::Error(Lang::Tr("File format error; perhaps this program is for a newer version "
            "of LDmicro?"));
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// Helper routine for outputting hierarchical representation of the ladder
// logic: indent on file f, by depth*4 spaces.
//-----------------------------------------------------------------------------
static void Indent(FILE *f, int depth)
{
    int i;
    for(int i = 0; i < depth; i++) {
        fprintf(f, "    ");
    }
}

//-----------------------------------------------------------------------------
// Save an element to a file. If it is a leaf, then output a single line
// describing it and return. If it is a subcircuit, call ourselves
// recursively (with depth+1, so that the indentation is right) to handle
// the members of the subcircuit. Special case for depth=0: we do not
// output the SERIES/END delimiters. This is because the root is delimited
// by RUNG/END markers output elsewhere.
//-----------------------------------------------------------------------------
void Circuit::SaveElemToBuffer(QJsonObject& obj,int which, void *any,int depth)
{
    ElemLeaf *l = static_cast<ElemLeaf *>(any);
    obj["Type"]=which;
    switch(which) {
        case ELEM_COMMENT:{
                QJsonObject comment;
                comment["Str"]=l->d.comment.str;
                obj["Comment"]=comment;
                break;
            }
        case ELEM_SHIFT_REGISTER:{
                QJsonObject shiftRegister;
                shiftRegister["Name"]=l->d.shiftRegister.name;
                shiftRegister["Stages"]=l->d.shiftRegister.stages;
                obj["ShiftRegister"]=shiftRegister;
                break;
            }
        case ELEM_CONTACTS:{
                QJsonObject contacts;
                contacts["Name"]=l->d.contacts.name;
                contacts["Negated"]=l->d.contacts.negated;
                contacts["Rising"]=l->d.contacts.rising;
                contacts["Falling"]=l->d.contacts.falling;
                obj["Contacts"]=contacts;
                break;
            }
        case ELEM_COIL:{
                QJsonObject coil;
                coil["Name"]=l->d.coil.name;
                coil["Negated"]=l->d.coil.negated;
                coil["SetOnly"]=l->d.coil.setOnly;
                coil["ResetOnly"]=l->d.coil.resetOnly;
                // 杈规部绾垮湀锛氬彧鍦ㄧ湡涓?1 鏃舵墠鍐欓敭锛屼繚鎸?鏅€氱嚎鍦?鐨勫伐绋嬫枃浠?                // 涓庢敼鍔ㄥ墠閫愬瓧鑺備竴鑷达紙鑰佺増鏈鏂版枃浠朵篃涓嶄細鍥犱负澶氫簡涓や釜 0 鑰屽洶鎵帮級銆?                if(l->d.coil.rising) coil["Rising"]=TRUEQ;
                if(l->d.coil.falling) coil["Falling"]=TRUEQ;
                obj["Coil"]=coil;
                break;
            }
        case ELEM_TON:
        case ELEM_TOF:
        case ELEM_RTO:{
                QJsonObject timer;
                timer["Name"]=l->d.timer.name;
                timer["Delay"]=l->d.timer.delay;
                obj["Timer"]=timer;
                break;
            }
        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC:{
            QJsonObject counter;
            // 璁℃暟鍣ㄥ垎鏀彇 union 鐨?counter 鎴愬憳锛氬啓 timer.name 鍙湪"涓や釜缁撴瀯浣撶殑
            // name 鍚屽亸绉?杩欎竴宸у悎涓嬬瓑浠凤紙璇诲彇绔彇鐨勬槸 counter["Name"]锛夛紝瀛楁涓€鏃?            // 閲嶆帓灏辨槸闈欓粯搴忓垪鍖栭敊鍊笺€?            counter["Name"]=l->d.counter.name;
            counter["Max"]=l->d.counter.max;
            obj["Counter"]=counter;
            break;
        }
        case ELEM_RES:{
                QJsonObject reset;
                reset["Name"]=l->d.reset.name;
                // Sparse write: only when 1, so projects saved before the
                // noEN field existed stay byte-identical.
                if(l->d.reset.noEN) reset["NoEN"]=1;
                obj["Reset"]=reset;
                break;
            }

        case ELEM_MOVE:{
                QJsonObject move;
                move["Dest"]=l->d.move.dest;
                move["Src"]=l->d.move.src;
                if(l->d.move.noEN) move["NoEN"]=1;
                obj["Move"]=move;
                break;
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
            QJsonObject math;
            math["Dest"]=l->d.math.dest;
            math["Op1"]=l->d.math.op1;
            math["Op2"]=l->d.math.op2;
            if(l->d.math.noEN) math["NoEN"]=1;
            // F2/F3锛氭墿灞曞疄鍙傦紙绋€鐤忓啓鈥斺€旀病鏈夋墿灞曞疄鍙傜殑鏂瑰潡涓嶅啓閿紝鑰佸伐绋?            // 閫愬瓧鑺備笉鍙橈級
            if(l->d.math.extraCount > 0) {
                QJsonArray extras;
                const int n = qMin(l->d.math.extraCount, MAX_BOX_EXTRA_INS);
                for(int i = 0; i < n; i++)
                    extras.append(QString::fromUtf8(l->d.math.extraIn[i]));
                math["ExtraIns"]=extras;
            }
            if(l->d.math.extraFold) math["FoldExtra"]=1;
            obj["Math"]=math;
            break;
        }
        case ELEM_EQU:
        case ELEM_NEQ:
        case ELEM_GRT:
        case ELEM_GEQ:
        case ELEM_LES:
        case ELEM_LEQ: {
                QJsonObject cmp;
                cmp["Op1"]=l->d.cmp.op1;
                cmp["Op2"]=l->d.cmp.op2;
                if(l->d.cmp.noEN) cmp["NoEN"]=1;
                obj["Cmp"]=cmp;
                break;
            }
        case ELEM_RANGE: {
            QJsonObject range;
            range["Max"]=l->d.range.max;
            range["Min"]=l->d.range.min;
            range["Base"]=l->d.range.base;
            range["Op"]=l->d.range.op;
            if(l->d.range.noEN) range["NoEN"]=1;
            obj["Range"]=range;
            break;
        }
        case ELEM_SERVO_MOVE:
        case ELEM_SERVO_HOME:
        case ELEM_SERVO_ENABLE:
        case ELEM_SERVO_JOG:
        case ELEM_SERVO_STOP: {
            QJsonObject servo;
            servo["Axis"]=l->d.servo.axis;
            servo["Abs"]=l->d.servo.abs;
            servo["Position"]=l->d.servo.position;
            servo["Speed"]=l->d.servo.speed;
            servo["Acc"]=l->d.servo.acc;
            servo["Dec"]=l->d.servo.dec;
            obj["Servo"]=servo;
            break;
        }
        case ELEM_ST_CALL: {
            QJsonObject stCall;
            stCall["Pou"]=l->d.stCall.pou;
            stCall["Instance"]=l->d.stCall.instance;
            stCall["Mapping"]=l->d.stCall.mapping;
            // 鍙湪鐪熼€変簡寮曡剼鏃舵墠鍐欓敭锛氳€佸伐绋嬫枃浠朵笌鏀瑰姩鍓嶉€愬瓧鑺備竴鑷?            if(l->d.stCall.outPin[0]) stCall["OutPin"]=l->d.stCall.outPin;
            // 鍙湪鐪熶负 1 鏃舵墠鍐欓敭锛氳€佸伐绋嬫枃浠朵笌鏀瑰姩鍓嶉€愬瓧鑺備竴鑷?            if(l->d.stCall.hideUnused) stCall["HideUnused"]=TRUEQ;
            obj["StCall"]=stCall;
            break;
        }
        case ELEM_RS: {
            QJsonObject rs;
            rs["Set"]=l->d.rs.set;
            rs["Reset"]=l->d.rs.reset;
            rs["Q"]=l->d.rs.q;
            if(l->d.rs.noEN) rs["NoEN"]=1;
            obj["Rs"]=rs;
            break;
        }
        case ELEM_JMP:
        case ELEM_LBL: {
            QJsonObject jmp;
            jmp["Name"]=l->d.jmp.name;
            obj["Jmp"]=jmp;
            break;
        }
        case ELEM_RET:
            // 鏃犳搷浣滄暟鍏冧欢锛屽彧鏈?Type 瀛楁
            break;
        case ELEM_LOOK_UP_TABLE: {
                QJsonObject lookUpTable;
                lookUpTable["Dest"]=l->d.lookUpTable.dest;
                lookUpTable["Index"]=l->d.lookUpTable.index;
                lookUpTable["Count"]=l->d.lookUpTable.count;
                // 璇讳晶锛圠oadLeafFromBuffer锛変細鍙?EditAsString锛屽啓渚т互鍓嶄笉鍐?鈥斺€?                // 浜庢槸"鎸夊瓧绗︿覆缂栬緫鏌ヨ〃"杩欎釜鍕鹃€夊瓨鐩樺嵆涓紝閲嶅紑灏卞彉鍥炴暟鍊兼ā寮忋€?                // false 鏄己鐪佸€硷紝绋€鐤忓啓鍑哄嵆鍙€?                if(l->d.lookUpTable.editAsString)
                    lookUpTable["EditAsString"]=true;

                QJsonArray arr;
                for(int i = 0; i < l->d.lookUpTable.count; i++) {
                    arr.append(l->d.lookUpTable.vals[i]);
                }
                lookUpTable["Vals"]=arr;
                if(l->d.lookUpTable.noEN) lookUpTable["NoEN"]=1;
                obj["LookUpTable"]=lookUpTable;
                break;
        }
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            QJsonArray leafs;
            for(int i = 0; i < s->count; i++) {
                QJsonObject leaf;
                SaveElemToBuffer(leaf, s->contents[i].which, s->contents[i].d.any,
                    depth+1);
                leafs.append(leaf);
            }
            obj["Leafs"]=leafs;
            // 姊骇鍏冩暟鎹細鍙啓闈為粯璁ゅ€硷紝鑰佸伐绋嬪拰涓嶅甫娉ㄩ噴鐨勬柊宸ョ▼淇濇寔绮剧畝
            if(s->name[0]) obj["RungName"]=QString::fromUtf8(s->name);
            if(s->comment[0]) obj["RungComment"]=QString::fromUtf8(s->comment);
            if(s->collapsed) obj["RungCollapsed"]=1;
            if(s->commentShown) obj["RungCommentShown"]=1;
            if(s->disabled) obj["RungDisabled"]=1;
            // 涔︾/鏂偣锛堢█鐤忓啓锛涙棤涔︾/鏃犳柇鐐圭殑姊骇涓嶅啓閿級
            if(s->bookmark) obj["RungBookmark"]=s->bookmark;
            if(s->breakpoint) obj["RungBreakpoint"]=1;
            break;
        }

        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *s = static_cast<ElemSubcktParallel *>(any);
            QJsonArray leafs;
            for(int i = 0; i < s->count; i++) {
                QJsonObject leaf;
                SaveElemToBuffer(leaf, s->contents[i].which, s->contents[i].d.any,
                    depth+1);
                leafs.append(leaf);
            }
            obj["Leafs"]=leafs;
            // P5b B1锛氭敮璺繘寮曡剼缁撴瀯锛堢█鐤忓啓锛涙棤鍠傚吇/鑰佸伐绋嬩笉鍐欓敭锛岄€愬瓧鑺備笉鍙橈級
            ElemFeedPin feedPins[LD_FEED_MAX_LEGS];
            const int feedN = LdFeedPinsOf(s, feedPins, LD_FEED_MAX_LEGS);
            if(feedN > 0) {
                QJsonArray feed;
                for(int i = 0; i < feedN && i < LD_FEED_MAX_LEGS; i++) {
                    QJsonObject pin;
                    pin["Pin"]=feedPins[i].formal;
                    if(feedPins[i].row >= 0) pin["Row"]=feedPins[i].row;
                    feed.append(pin);
                }
                obj["Feed"]=feed;
            }
            break;
        }
        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING:
            break;
        case ELEM_OPEN:
        case ELEM_SHORT:
            // 鏃犳搷浣滄暟锛氬彧鏈?Type 瀛楁锛堢嚎鈫掔嚎鎷夊嚭鏉ョ殑鐭帴鏀矾璧拌繖閲岋級
            break;
        case ELEM_PLACEHOLDER:
            break;
        default:
            oops();
            break;
    }
}
void Circuit::SaveElemToFile(FILE *f, int which, void *any, int depth)
{
    ElemLeaf *l = static_cast<ElemLeaf *>(any);
    char *s;

    Indent(f, depth);

    switch(which) {
        case ELEM_PLACEHOLDER:
            fprintf(f, "PLACEHOLDER\n");
            break;

        case ELEM_COMMENT: {
            fprintf(f, "COMMENT ");
            char *s = l->d.comment.str;
            for(; *s; s++) {
                if(*s == '\\') {
                    fprintf(f, "\\\\");
                } else if(*s == '\n') {
                    fprintf(f, "\\n");
                } else if(*s == '\r') {
                    fprintf(f, "\\r");
                } else {
                    fprintf(f, "%c", *s);
                }
            }
            fprintf(f, "\n");
            break;
        }
        case ELEM_OPEN:
            fprintf(f, "OPEN\n");
            break;

        case ELEM_SHORT:
            fprintf(f, "SHORT\n");
            break;

        case ELEM_SHIFT_REGISTER:
            fprintf(f, "SHIFT_REGISTER %s %d\n", l->d.shiftRegister.name,
                l->d.shiftRegister.stages);
            break;

        case ELEM_CONTACTS:
            fprintf(f, "CONTACTS %s %d %d %d\n", l->d.contacts.name,
                l->d.contacts.negated,l->d.contacts.rising,l->d.contacts.falling);
            break;

        case ELEM_COIL:
            // 鏅€氱嚎鍦堢殑鏂囨湰鏍煎紡**閫愬瓧鑺備笉鍙?*锛堣€佺増鏈兘鐓ц锛夛紱鍙湁杈规部绾垮湀
            // 鎵嶅啓澶氬嚭鏉ョ殑涓や釜瀛楁锛岃€佺増鏈鍒版椂鎸?4 瀛楁鍖归厤銆侀€€鍖栨垚鏅€氱嚎鍦堬紝
            // 涓嶄細瑙ｆ瀽澶辫触銆?            if(l->d.coil.rising || l->d.coil.falling)
                fprintf(f, "COIL %s %d %d %d %d %d\n", l->d.coil.name,
                    l->d.coil.negated, l->d.coil.setOnly, l->d.coil.resetOnly,
                    l->d.coil.rising, l->d.coil.falling);
            else
                fprintf(f, "COIL %s %d %d %d\n", l->d.coil.name, l->d.coil.negated,
                    l->d.coil.setOnly, l->d.coil.resetOnly);
            break;

        case ELEM_TON:
            s = Lang::Tr("TON"); goto timer;
        case ELEM_TOF:
            s = Lang::Tr("TOF"); goto timer;
        case ELEM_RTO:
            s = Lang::Tr("RTO"); goto timer;

timer:
            fprintf(f, "%s %s %s\n", s, l->d.timer.name, l->d.timer.delay);
            break;

        case ELEM_CTU:
            s = Lang::Tr("CTU"); goto counter;
        case ELEM_CTD:
            s = Lang::Tr("CTD"); goto counter;
        case ELEM_CTC:
            s = Lang::Tr("CTC"); goto counter;

counter:
            fprintf(f, "%s %s %s\n", s, l->d.counter.name, l->d.counter.max);
            break;

        case ELEM_RES:
            fprintf(f, "RES %s\n", l->d.reset.name);
            break;

        case ELEM_MOVE:
            fprintf(f, "MOVE %s %s\n", l->d.move.dest, l->d.move.src);
            break;

        case ELEM_ADD: s = Lang::Tr("ADD"); goto math;
        case ELEM_SUB: s = Lang::Tr("SUB"); goto math;
        case ELEM_MUL: s = Lang::Tr("MUL"); goto math;
        case ELEM_DIV: s = Lang::Tr("DIV"); goto math;
        case ELEM_MOD: s = Lang::Tr("MOD"); goto math;
        case ELEM_SHL: s = Lang::Tr("SHL"); goto math;
        case ELEM_SHR: s = Lang::Tr("SHR"); goto math;
        case ELEM_ROL: s = Lang::Tr("ROL"); goto math;
        case ELEM_ROR: s = Lang::Tr("ROR"); goto math;
        case ELEM_AND: s = Lang::Tr("AND"); goto math;
        case ELEM_OR:  s = Lang::Tr("OR"); goto math;
        case ELEM_XOR: s = Lang::Tr("XOR"); goto math;
        case ELEM_NOT: s = Lang::Tr("NOT"); goto math;
        case ELEM_NEG: s = Lang::Tr("NEG"); goto math;
math:
            fprintf(f, "%s %s %s %s\n", s, l->d.math.dest, l->d.math.op1,
                l->d.math.op2);
            break;

        case ELEM_EQU: s = Lang::Tr("EQU"); goto cmp;
        case ELEM_NEQ: s = Lang::Tr("NEQ"); goto cmp;
        case ELEM_GRT: s = Lang::Tr("GRT"); goto cmp;
        case ELEM_GEQ: s = Lang::Tr("GEQ"); goto cmp;
        case ELEM_LES: s = Lang::Tr("LES"); goto cmp;
        case ELEM_LEQ: s = Lang::Tr("LEQ"); goto cmp;
cmp:
            fprintf(f, "%s %s %s\n", s, l->d.cmp.op1, l->d.cmp.op2);
            break;
        case ELEM_RANGE:
            fprintf(f, "%s %s %s %s %s\n", "RANGE", l->d.range.max,
                    l->d.range.min,l->d.range.base, l->d.range.op);
            break;
        case ELEM_ONE_SHOT_RISING:
            fprintf(f, "OSR\n");
            break;

        case ELEM_ONE_SHOT_FALLING:
            fprintf(f, "OSF\n");
            break;

        case ELEM_JMP:
            fprintf(f, "JMP %s\n", l->d.jmp.name);
            break;

        case ELEM_LBL:
            fprintf(f, "LBL %s\n", l->d.jmp.name);
            break;

        case ELEM_RET:
            fprintf(f, "RET\n");
            break;

        case ELEM_LOOK_UP_TABLE: {
            int i;
            fprintf(f, "LOOK_UP_TABLE %s %s %d %d", l->d.lookUpTable.dest,
                l->d.lookUpTable.index, l->d.lookUpTable.count,
                l->d.lookUpTable.editAsString);
            for(i = 0; i < l->d.lookUpTable.count; i++) {
                fprintf(f, " %d", l->d.lookUpTable.vals[i]);
            }
            fprintf(f, "\n");
            break;
        }
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            int i;
            if(depth == 0) {
                fprintf(f, "RUNG\n");
            } else {
                fprintf(f, "SERIES\n");
            }
            for(i = 0; i < s->count; i++) {
                SaveElemToFile(f, s->contents[i].which, s->contents[i].d.any,
                    depth+1);
            }
            Indent(f, depth);
            fprintf(f, "END\n");
            break;
        }

        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *s = static_cast<ElemSubcktParallel *>(any);
            int i;
            fprintf(f, "PARALLEL\n");
            for(int i = 0; i < s->count; i++) {
                SaveElemToFile(f, s->contents[i].which, s->contents[i].d.any,
                    depth+1);
            }
            Indent(f, depth);
            fprintf(f, "END\n");
            break;
        }

        default:
            oops();
            break;
    }
}

//-----------------------------------------------------------------------------
// Save the program in memory to the given file. Returns TRUE for success,
// FALSEQ otherwise.
//-----------------------------------------------------------------------------
BOOL Circuit::SaveProjectToFile(char *filename,IOList* ioList)
{
    FILE *f = fopen(filename, "w");
    if(!f) return FALSEQ;

    fprintf(f, "LDmicro0.1\n");
    if(_plc->mcu) {
        fprintf(f, "MICRO=%s\n",_plc->mcu->mcuName);
    }
    fprintf(f, "CYCLE=%d\n", _plc->cycleTime);
    fprintf(f, "CRYSTAL=%d\n", _plc->mcuClock);
    fprintf(f, "BAUD=%d\n", _plc->baudRate);
    fprintf(f, "\n");
    // list extracted from schematic, but the pin assignments are not
    fprintf(f, "IO LIST\n", _plc->mcuClock);
    if(ioList!=nullptr)
        ioList->SaveIoListToFile(f);
    fprintf(f, "END\n", _plc->mcuClock);
    fprintf(f, "\n", _plc->mcuClock);
    fprintf(f, "PROGRAM\n", _plc->mcuClock);

    int i;
    for(int i = 0; i < _plc->numRungs; i++) {
        SaveElemToFile(f, ELEM_SERIES_SUBCKT, _plc->rungs[i], 0);
    }

    fclose(f);
    return TRUEQ;
}
