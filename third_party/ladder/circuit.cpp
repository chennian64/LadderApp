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
#include <QJsonDocument>   // 剪贴板载荷（JSON 文本）序列化
#include <QRegularExpression>   // LD find: regex matching
#include "iolist.h"
#include "ldmetrics.h"   // Ldm* metrics family (posWidth/xPadding/fontWidth)
#include "maincontrols.h"
#include <QJsonObject>
#include <QJsonArray>
// 进程级剪贴板（见 circuit.h 的注释）：所有 LD 页共用
QJsonObject Circuit::_rungBuffer;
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
    // P5b B1：malloc 不跑类内初始化器（同 AllocLeaf 的坑）——feedLegs/feedPin
    // 必须显式清零，否则 LdFeedPinsOf 会把堆垃圾当结构读。
    ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(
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
                _lastAddedLeaf = s->contents[i].d.leaf;   // newElem 随后就释放，不能记它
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
    // LocateLeaf 的全部出参都是必填（pRung 开头就被解引用），落本地槽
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
    // 喂养并联的成员布局是 [腿 0]…[腿 n-1][方块本体]，末位才是方块
    return (pindex >= 0 && pindex < par->count - 1) ? TRUEQ : FALSEQ;
}

//-----------------------------------------------------------------------------
// 梯级终结符：落在梯级最右端的元件（线圈 / 复位 / 跳转 / 标签 / 返回 / 计数线圈）。
// 它们右侧不允许再出现任何元件 —— LD 的硬性结构约束，也是本工程"一条梯级最多
// 一个终结符"这条不变量的前提。这份名单必须与 WhatCanWeDoFromCursorAndTopology
// 里"打开落点闸门"的名单互斥：名单里的非终结符（方块族 / RS）可以续接。
//-----------------------------------------------------------------------------
static bool IsRungTerminator(int which)
{
    return which == ELEM_COIL || which == ELEM_RES || which == ELEM_JMP ||
           which == ELEM_LBL || which == ELEM_RET || which == ELEM_CTC;
}

// 容器在父串联里的位置（实现在文件下方，见 FindContainerSlot；这里前置声明）。
static BOOL FindContainerSlot(int which, void *any, void *seek,
    ElemSubcktSeries **ps, int *pindex);

//-----------------------------------------------------------------------------
// 在喂养块的**前/后**插入一个新元件：落到方块所在的并联在**父串联**里的下标上。
// 点 SET 那条线（梯级串联）本来就该能插触点/指令（用户："Set 这个线不能插入指令"、
// "插入还是在 Reset"）—— 以前方块本体的左右插一律被拒，插入就掉到上一次选中的
// RESET 支路里去了。走 AddLeafWorker 的锚定语义不行：方块的直接父容器是并联，
// "插到方块左边"会被当成往并联里加成员（＝多一条没有喂养引脚的腿，画不出来）。
//-----------------------------------------------------------------------------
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

    // 硬不变量："线圈后面是不能接任何东西的"。菜单插入、拖放、粘贴三条路各自
    // 查过 CanInsertEnd / CanInsertOther，这里再兜一次底 —— AddLeaf 是所有插入
    // 路径的唯一必经点（含 AddLeafWorker 的 SELECTED_RIGHT 无条件插到 i+1 这个
    // 危险动作），绕过闸门的调用也进不来。
    if(Selected->selectedState == SELECTED_RIGHT && IsRungTerminator(SelectedWhich))
        return FALSEQ;

    // 喂养并联的插入闸门（口径与 InsertBesideFeedBlock / AddLeafWorker 的并联分支
    // 完全一致）：
    //   腿上的元件 + 左/右：AddLeafWorker 的并联分支会就地把这条腿包成 series，
    //     支路序号与引脚对号都不变（用户："这个分支和主线一样什么都可以添加"）。
    //   方块本体   + 左/右：插到整个喂养块的**前/后**（落到父串联里，见
    //     InsertBesideFeedBlock）—— 点 SET 那条线要能插东西。
    //   其余（任何成员的上/下插）：多出一条没有对应喂养引脚的腿，绘制层只能画成
    //     悬空行（用户视角："并联右边没有线"），拦下。
    if(AnchorInFeedParallel(Selected)) {
        const BOOL leftRight = (Selected->selectedState == SELECTED_LEFT ||
                                Selected->selectedState == SELECTED_RIGHT);
        if(!leftRight) {
            // 喂养腿上的元件：上/下插 = 在这条引脚支路上加一条并联分支 —— 与
            // 拉线 "???" 手势同口径（InsertAsParallelTo 把腿内容原地包成并联，
            // 腿序与引脚对号不变；CODESYS 在引脚支路网络上加并联分支的同构）。
            // 方块本体的上/下插仍无意义（会多出一条没有引脚可接的腿），拦下。
            if(IsBareFeedLegElem(Selected) &&
               (Selected->selectedState == SELECTED_ABOVE ||
                Selected->selectedState == SELECTED_BELOW))
            {
                if(InsertAsParallelTo(newElem, newWhich, Selected,
                       Selected->selectedState == SELECTED_ABOVE ? TRUEQ : FALSEQ))
                {
                    _lastAddedLeaf = newElem;
                    BumpEditGen();
                    return TRUEQ;
                }
                return FALSEQ;
            }
            LdUtil::Error(Lang::Tr(
                "喂养并联里只能左右插元件：请选中支路上的元件或方块本体，"
                "在它的左边或右边插入（支路的上/下方不行）。"));
            return FALSEQ;
        }
        if(!IsBareFeedLegElem(Selected)) {
            const BOOL ok = InsertBesideFeedBlock(Selected, Selected->selectedState,
                                                  newWhich, newElem);
            if(ok) BumpEditGen();
            return ok;
        }
    }


    _lastAddedLeaf = nullptr;
    int i;
    for(int i = 0; i < _plc->numRungs; i++) {
        if(AddLeafWorker(ELEM_SERIES_SUBCKT, _plc->rungs[i],ELEM_SERIES_SUBCKT,nullptr,-1, newWhich, newElem))
        {
            // memmove 那几条分支落进去的就是 newElem 本身；占位符替换分支已在
            // AddLeafWorker 里记好（那段 newElem 当场释放，这里不能再兜底记它）
            if(_lastAddedLeaf == nullptr) _lastAddedLeaf = newElem;
            // 插入后光标跟随新元件（CODESYS 同手感）。不跟的话"插入 → Delete /
            // 方向键"打在**上一次**选中的元件上：插完线圈按 Del 删掉的是前一个触点。
            // 离屏探针也踩过这条（dlg_layout：插入成功但选中仍是旧元件）。
            Selected = _lastAddedLeaf;
            SelectedWhich = newWhich;
            _lastAddedLeaf->selectedState = SELECTED_LEFT;
            WhatCanWeDoFromCursorAndTopology();
            BumpEditGen();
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
// 边沿检测线圈 -(P)-：只在该梯级能量 0->1 的那一拍输出一个周期
void Circuit::AddCoilRising(void)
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
// 边沿检测线圈 -(N)-：只在该梯级能量 1->0 的那一拍输出一个周期
void Circuit::AddCoilFalling(void)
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
    // Label name starts empty: the user types it (double-click the coil).
    // Empty is caught at compile time with an actionable message (intcode.cpp
    // ELEM_JMP/ELEM_LBL) instead of every fresh jump defaulting to the same
    // placeholder target.
    c->d.jmp.name[0] = '\0';
    if(!AddLeaf(ELEM_JMP, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddLbl(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    c->d.jmp.name[0] = '\0';   // same as AddJmp: user-filled label name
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
// "无 EN/ENO 版本"是 CODESYS 给**方块**的一个修饰符（Ladder > EN/ENO 菜单可增删），
// 任何方块原则上都能去掉它。但在本引擎里，定时器/计数器/移位寄存器/伺服/FB 调用
// 的触发源**就是**梯级能流本身（没有 EN 引脚就没有 IN/CLK 可接），去掉那颗引脚
// 等于删掉它们的输入信号，所以这几类必须保持带 EN/ENO 并点名告诉用户。
// 工具箱上那个开关是全局的，所以对不适用的元件绝不能默默按"带 EN"插进去 ——
// 用户看到的是"我明明选了无 EN/ENO，画出来却带引脚"。
static void NoteNoEnNotApplicable(void)
{
    if(EditorServices::IsInsertWithoutEn() && EditorServices::TakeNoEnNotice()) {
        LdUtil::Error(Lang::Tr("This element always has EN/ENO; the \"without EN/ENO\" "
                               "insert option does not apply to it."));
    }
}
// 全程序名字空间收集器定义在文件后段（RenameConflictingNames 一伙）。定时器/
// 计数器插入取号要按**全部操作数名**避让（它们的名字同时是一个工程变量），
// 这里前置声明 —— 同一个匿名命名空间，定义在下面第二处。
namespace {
using LdNameSink = std::function<void(char *, size_t)>;
void VisitLdCircuitFields(int which, void *any, const LdNameSink &name,
                          const LdNameSink &mapping);
void CollectLdNames(int which, void *any, std::set<std::string> *names);
}

//-----------------------------------------------------------------------------
// 实例名自动编号（CODESYS 的 FB 实例口径）：插入 RS/伺服/R_TRIG… 时自动取
// <类型>_<n>（RS_1、SERVO_MOVE_1、R_TRIG_1…，与 CODESYS 的 TON_1/R_TRIG_1
// 同款）。名字要么是产码内部状态的键（$rs_/$sv_/$trig_），要么就是实例身份，
// 重名即两元件悄悄共享状态，所以取号避开本程序里已用的实例名。
//-----------------------------------------------------------------------------
static const char *LdInstanceNamePrefix(int which)
{
    switch(which) {
        case ELEM_RS:               return "RS";
        case ELEM_SERVO_MOVE:       return "SERVO_MOVE";
        case ELEM_SERVO_HOME:       return "SERVO_HOME";
        case ELEM_SERVO_ENABLE:     return "SERVO_ENABLE";
        case ELEM_SERVO_JOG:        return "SERVO_JOG";
        case ELEM_SERVO_STOP:       return "SERVO_STOP";
        case ELEM_ONE_SHOT_RISING:  return "R_TRIG";
        case ELEM_ONE_SHOT_FALLING: return "F_TRIG";
        default:                    return nullptr;
    }
}
static char *LdInstanceNameField(int which, ElemLeaf *l)
{
    switch(which) {
        case ELEM_RS:               return l->d.rs.name;
        case ELEM_SERVO_MOVE: case ELEM_SERVO_HOME:
        case ELEM_SERVO_ENABLE: case ELEM_SERVO_JOG: case ELEM_SERVO_STOP:
            return l->d.servo.name;
        case ELEM_ONE_SHOT_RISING: case ELEM_ONE_SHOT_FALLING:
            return l->d.oneShot.name;
        default:                    return nullptr;
    }
}

// 树里所有"实例型"元件的名字；nameless 收下还没有名字的（装载出口补号用）
static void LdCollectInstanceNames(int which, void *any, std::set<std::string> *names,
                                   std::vector<std::pair<int, ElemLeaf *>> *nameless = nullptr)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        for(int i = 0; i < s->count; i++)
            LdCollectInstanceNames(s->contents[i].which, s->contents[i].d.any,
                                   names, nameless);
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        for(int i = 0; i < p->count; i++)
            LdCollectInstanceNames(p->contents[i].which, p->contents[i].d.any,
                                   names, nameless);
        return;
    }
    ElemLeaf *l = static_cast<ElemLeaf *>(any);
    char *f = LdInstanceNameField(which, l);
    if(f == nullptr) return;
    if(f[0] != '\0') names->insert(f);
    else if(nameless != nullptr) nameless->push_back(std::make_pair(which, l));
}

// 本程序里已用的实例名 + 下一个空闲名字（prefix + 最小空闲号，从 1 起）
static void LdAllInstanceNames(const PlcProgram *plc, std::set<std::string> *names)
{
    for(int i = 0; i < plc->numRungs; i++)
        if(plc->rungs[i] != nullptr)
            LdCollectInstanceNames(ELEM_SERIES_SUBCKT, plc->rungs[i], names);
}
static std::string LdNextInstanceName(const char *prefix, const std::set<std::string> &taken)
{
    for(int n = 1; ; n++) {
        const std::string cand = std::string(prefix) + "_" + std::to_string(n);
        if(!taken.count(cand)) return cand;
    }
}

// 定时器/计数器的默认名前缀：T1、C1（LDmicro 传统，也是对话框 'T'/'C' 前缀的
// 载体）。名字同时是工程变量（触点/指令能读写它），所以取号避开**全程序**里
// 出现过的任何名字 —— 撞上就是两个元件悄悄共享一个状态槽（用户口径：与
// CODESYS 的 FB 实例一样，新插入的实例必须是独立的）。
static std::string LdNextTcName(const PlcProgram *plc, const char *prefix)
{
    std::set<std::string> taken;
    for(int i = 0; i < plc->numRungs; i++)
        if(plc->rungs[i] != nullptr)
            CollectLdNames(ELEM_SERIES_SUBCKT, plc->rungs[i], &taken);
    for(int n = 1; ; n++) {
        const std::string cand = std::string(prefix) + std::to_string(n);
        if(!taken.count(cand)) return cand;
    }
}

void Circuit::AddTimer(int which)
{
    if(!CanInsertOther) return;
    NoteNoEnNotApplicable();

    ElemLeaf *t = AllocLeaf();
    snprintf(t->d.timer.name, MAX_NAME_LEN, "%s", LdNextTcName(_plc, "T").c_str());
    // PT (delay) starts empty: CODESYS-style user-filled (double-click the box,
    // standard form T#2s / T#200ms). An empty PT fails at compile time with an
    // actionable message (LdTime::Resolve -> TimerPreset, intcode.cpp), so no
    // preset here -- a pre-filled "T#100ms" looked like a chosen time and was
    // never the user's. (The older "100" default was worse: microseconds that
    // were shorter than any scan period, a fatal on first compile.)
    t->d.timer.delay[0] = '\0';
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddEmpty(int which)
{
    if(!CanInsertOther) return;

    // 目前只有 P/N 单触发走这里（CODESYS 的 R_TRIG/F_TRIG，画成带实例名的
    // 指令盒）：固定无 EN/ENO 那一行 —— CODESYS 里这两个 FB 插入时就没有，
    // 工具箱的"不带 EN/ENO"开关对它们没有可切换的东西，不提示。
    // AllocLeaf 是 malloc：实例名必须显式写（空名字会让同名盒共享边沿状态，
    // 见 intcode.cpp 的 $trig_ 键）。
    ElemLeaf *t = AllocLeaf();
    const char *prefix = LdInstanceNamePrefix(which);
    if(prefix != nullptr) {
        std::set<std::string> taken;
        LdAllInstanceNames(_plc, &taken);
        snprintf(LdInstanceNameField(which, t), MAX_NAME_LEN, "%s",
                 LdNextInstanceName(prefix, taken).c_str());
    }
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddReset(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    // Target starts empty (user-filled via the dialog's timer/counter picker;
    // a feed branch into the VAR pin also works). An empty target without a
    // feed branch fails at compile time (intcode.cpp ELEM_RES).
    t->d.reset.name[0] = '\0';
    // AllocLeaf is malloc: class initializers never run, so every new field
    // must be written explicitly here (and at every other allocation site).
    t->d.reset.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_RES, t)){
        UiPort::CheckFree(t);
    }
}
// RS reset-dominant flip-flop (combined Set/Reset). The SET/RESET/Q operands are
// deliberately NOT pre-filled: like CODESYS, the user adds them by hand (dialog
// or a feed branch). Only the instance name is auto-numbered to the smallest
// free "RS_n". An empty SET/RESET without a feed branch fails at compile time
// (see intcode.cpp ELEM_RS); an empty Q simply skips the output mapping.
void Circuit::AddRs(void)
{
    // 指令盒不是梯级终结符（终结符只有线圈/RES/JMP/LBL/RET/CTC，见 IsRungTerminator）：
    // 插在串联中间只是把后面的元件右移，梯级依旧合法。原来这里问 CanInsertEnd，而
    // 那个闸门只在"选中项是本梯级最后一个元件"时才开 —— 于是点 SET 那条线（锚点
    // 是 X1 之后、喂养方块之前）插 RS 永远被第一行挡掉（用户："为什么这个地方插入
    // 不了 RS 指令"）。按"非终结符落点"看 CanInsertOther，与 AddCounter 里 CTC 与
    // 其它框分开判的口径一致。
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    std::set<std::string> rsNames;
    LdAllInstanceNames(_plc, &rsNames);
    snprintf(t->d.rs.name, MAX_NAME_LEN, "%s",
             LdNextInstanceName("RS", rsNames).c_str());
    // Operands start empty (AllocLeaf is malloc: clear explicitly). The user
    // fills SET/RESET/Q via the dialog or a feed branch -- nothing pre-filled.
    t->d.rs.set[0] = '\0';
    t->d.rs.reset[0] = '\0';
    t->d.rs.q[0] = '\0';
    t->d.rs.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_RS, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddShiftRegister(void)
{
    if(!CanInsertOther) return;   // 同 AddRs：框按落点闸门判，不是终结符闸门
    // The rung power flow doubles as the shift clock here (the codegen body is
    // a one-shot on $rung_top), so this one cannot lose its EN/ENO row.
    NoteNoEnNotApplicable();

    ElemLeaf *t = AllocLeaf();
    // Base name starts empty: it is the register's bit-vector name (name0..
    // nameN) and is both the display text and a real variable namespace, so
    // the user picks it. An empty name fails at compile time (ELEM_SHIFT_REGISTER).
    t->d.shiftRegister.name[0] = '\0';
    t->d.shiftRegister.stages = 16;

    if(!AddLeaf(ELEM_SHIFT_REGISTER, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddLookUpTable(void)
{
    if(!CanInsertOther) return;   // 同 AddRs：框按落点闸门判，不是终结符闸门

    ElemLeaf *t = AllocLeaf();
    // Dest/index start empty (user-filled via the table dialog); both are
    // required operands and are checked at compile time (ELEM_LOOK_UP_TABLE).
    t->d.lookUpTable.dest[0] = '\0';
    t->d.lookUpTable.index[0] = '\0';
    t->d.lookUpTable.count = 0;
    t->d.lookUpTable.editAsString = 0;
    t->d.lookUpTable.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_LOOK_UP_TABLE, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddMove(void)
{
    if(!CanInsertOther) return;   // 同 AddRs：框按落点闸门判，不是终结符闸门

    ElemLeaf *t = AllocLeaf();
    // Dest/source start empty: CODESYS-style, the user fills both (dialog or
    // inline text cells). Empty operands fail at compile time (ELEM_MOVE).
    t->d.move.dest[0] = '\0';
    t->d.move.src[0] = '\0';
    t->d.move.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_MOVE, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddConv(void)
{
    if(!CanInsertOther) return;   // 同 AddMove：框按落点闸门判

    ElemLeaf *t = AllocLeaf();
    // 默认 BOOL_TO_INT（CODESYS 的 ConversionBox 插入参数就是这一对，见
    // Tools.cs 的 InsertBox 调用点）。in/out 留空：用户填，编译期空名报错。
    t->d.conv.in[0] = '\0';
    t->d.conv.out[0] = '\0';
    strcpy(t->d.conv.src, "BOOL");
    strcpy(t->d.conv.dst, "INT");
    t->d.conv.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_CONV, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddExecBox(void)
{
    if(!CanInsertOther) return;   // 同 AddMove：框按落点闸门判

    ElemLeaf *t = AllocLeaf();
    // CODESYS 的 InsertSTBox 参数里文本是空串、EN/ENO 默认有（"eneno"）：
    // 插入后是一个空代码框，双击写代码；空代码在编译期报错（同 MOVE 空操作数）。
    t->d.exec.code[0] = '\0';
    t->d.exec.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(ELEM_EXEC, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddMath(int which, int extraInputs)
{
    if(!CanInsertOther) return;   // 同 AddRs：框按落点闸门判，不是终结符闸门

    ElemLeaf *t = AllocLeaf();
    // Dest/operands start empty (CODESYS-style, user-filled; constants are
    // legal text). Empty required operands fail at compile time (math cases
    // in intcode.cpp). NOT/NEG have no op2.
    t->d.math.dest[0] = '\0';
    t->d.math.op1[0] = '\0';
    t->d.math.op2[0] = '\0';
    t->d.math.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    // F2: AllocLeaf does not zero (malloc) -- extensible-input state must be
    // initialized here or the box would read heap garbage as extra operands.
    // extraInputs > 0 只来自工具箱的"三输入"条目（AND/OR/ADD），与落地后点
    // 框边 [+] 加到同一处状态；其余情况仍是 0 个额外行。
    const int cap = BoxExtraInputCap(which);
    t->d.math.extraCount = (cap > 0) ? qBound(0, extraInputs, cap) : 0;
    t->d.math.extraFold = 0;
    for(int i = 0; i < MAX_BOX_EXTRA_INS; i++)
        t->d.math.extraIn[i][0] = '\0';
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddCmp(int which)
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    // Both compared operands start empty (user-filled); checked at compile
    // time (ELEM_EQU..ELEM_LEQ in intcode.cpp).
    t->d.cmp.op1[0] = '\0';
    t->d.cmp.op2[0] = '\0';
    t->d.cmp.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddRange()
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    // All four operands start empty (user-filled); each is checked at compile
    // time (ELEM_RANGE in intcode.cpp).
    t->d.range.max[0] = '\0';
    t->d.range.min[0] = '\0';
    t->d.range.base[0] = '\0';
    t->d.range.op[0] = '\0';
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
    snprintf(t->d.counter.name, MAX_NAME_LEN, "%s", LdNextTcName(_plc, "C").c_str());
    // PV (preset) starts empty: user-filled in the dialog (constant or a
    // variable name). An empty PV fails at compile time with an actionable
    // message (RequireTcParam, intcode.cpp) -- a pre-filled "100" looked like
    // a chosen preset and was never the user's.
    t->d.counter.max[0] = '\0';
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddServo(int which)
{
    if(!CanInsertOther) return;
    NoteNoEnNotApplicable();

    ElemLeaf *t = AllocLeaf();
    // 伺服指令 = SoftMotion 的 MC_* FB 实例：实例名自动编号（框体上方显示、
    // 双击可改），见 ldmicro.h 的 ElemServo
    {
        std::set<std::string> taken;
        LdAllInstanceNames(_plc, &taken);
        snprintf(t->d.servo.name, MAX_NAME_LEN, "%s",
                 LdNextInstanceName(LdInstanceNamePrefix(which), taken).c_str());
    }
    // Axis number and abs/rel are pickers, not operands: the dialog constrains
    // axis to 0-7 and abs is a checkbox (absolute = its checked state), so both
    // keep their well-defined selector defaults.
    strcpy(t->d.servo.axis, "0");
    strcpy(t->d.servo.abs, "1");
    // Motion parameters start empty (CODESYS-style user-filled; constants are
    // legal text). Empty fields fail at compile time with the field name
    // (servo cases in intcode.cpp). The old 1000/1000/100/100 presets looked
    // like chosen values and were never the user's.
    t->d.servo.position[0] = '\0';
    t->d.servo.speed[0] = '\0';
    t->d.servo.acc[0] = '\0';
    t->d.servo.dec[0] = '\0';
    if(!AddLeaf(which, t)){
        UiPort::CheckFree(t);
    }
}
// ST 调用元件：内容全部为空，必须双击打开 ShowStCallDialog 选择 POU 并映射
// 形参后才有意义（编译时空 POU 的元件被跳过）。
void Circuit::AddStCall(void)
{
    if(!CanInsertOther) return;
    NoteNoEnNotApplicable();

    ElemLeaf *t = AllocLeaf();
    t->d.stCall.pou[0] = '\0';
    t->d.stCall.instance[0] = '\0';
    t->d.stCall.mapping[0] = '\0';
    t->d.stCall.outPin[0] = '\0';      // AllocLeaf 是 malloc，新字段必须显式清零
    t->d.stCall.hideUnused = FALSEQ;   // AllocLeaf 是 malloc，见 AddStCallFromInfo
    if(!AddLeaf(ELEM_ST_CALL, t)){
        UiPort::CheckFree(t);
    }
}

//-----------------------------------------------------------------------------
// 输入助手选定一个 POU 后的落地：把 pou/instance/mapping 一次填好再入图。
// 所有实参默认**留空**（不填默认值）：空 = 未连接（IEC 语义 —— FB 输出保持
// 实例原值、函数返回值不给；本运行时读 0）。默认值由 POU 的形参声明给出，
// 双击指令盒（ShowStCallDialog）逐行填实参。
//-----------------------------------------------------------------------------
BOOL Circuit::AddStCallFromInfo(const StCallPouInfo &info)
{
    if(!CanInsertOther) return FALSEQ;
    NoteNoEnNotApplicable();

    ElemLeaf *t = AllocLeaf();
    // AllocLeaf 是 malloc，类内初始化器不会跑：新字段必须显式清零
    t->d.stCall.hideUnused = FALSEQ;
    t->d.stCall.outPin[0] = '\0';   // 输出连接：默认第一个输出引脚
    const QString pou = info.name;
    QString inst;
    if(info.isFunctionBlock)
        inst = pou.toLower() + QStringLiteral("_1");

    QList<StCallParamInfo> params = info.params;
    if(params.isEmpty()) {
        // 目录只给了形参名（老注入路径）：按名字+方向补出接口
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
        // 输入/IN_OUT 一律空实参（不预填）：连接关系只在用户显式填值后存在。
        parts << (q.name + QLatin1Char('='));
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
// 在电路树中查找叶 seek 所在的直接父串联电路及其下标。
//-----------------------------------------------------------------------------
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
// 容器在父串联里的位置（FindParentSeriesOf 的容器版：那里的 seek 是叶，这里找的是
// 容器本身）。喂养块的"插到方块前/后"要落到方块所在的**并联**在父串联里的下标上。
//-----------------------------------------------------------------------------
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
// 给选中的 ST_CALL 指令盒添加一个输入触点分支（CODESYS 多引脚喂养样式）：
// 盒所在的串联位置变为“并联[新触点, …已有分支, 盒]”，每个分支接到方块的
// 一个输入形参，映射记为 形参=$wf_<实例>_<形参>（代码生成时把分支结果拷入
// 该临时位，渲染时按该对把分支拉线到对应引脚行）。行 0 为能量行，由本级
// 梯级直接供电，不作为分支目标；仅 FUNCTION_BLOCK（有实例名）支持。
//-----------------------------------------------------------------------------
BOOL Circuit::AddStCallInputBranch(void)
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL ||
        Selected->selectedState == SELECTED_NONE)
    {
        LdUtil::Error(Lang::Tr("请先选中一个 ST_CALL 指令盒，再为其添加输入触点。"));
        return FALSEQ;
    }
    ElemLeaf *box = Selected;

    QString pou = QString::fromUtf8(box->d.stCall.pou);
    QString inst = QString::fromUtf8(box->d.stCall.instance);
    if(pou.isEmpty()) {
        LdUtil::Error(Lang::Tr("该 ST_CALL 尚未配置 POU，请先双击指令盒完成配置。"));
        return FALSEQ;
    }
    if(inst.isEmpty()) {
        LdUtil::Error(Lang::Tr("只有功能块（FB）调用支持输入触点分支；函数调用请直接映射形参。"));
        return FALSEQ;
    }

    // 形参表取自 ST 目录（编辑器在 ST 源加载后注入）
    const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
    const StCallPouInfo *info = nullptr;
    for(int i = 0; i < cat.count(); i++) {
        if(cat[i].name == pou) { info = &cat[i]; break; }
    }
    if(!info) {
        LdUtil::Error(Lang::Tr("ST 目录中找不到该 POU，无法确定其输入形参。"));
        return FALSEQ;
    }

    // 已有映射（形参 → 实参）
    QString mapping = QString::fromUtf8(box->d.stCall.mapping);
    QMap<QString, QString> existing;
    for(const QString &pair : mapping.split(',', Qt::SkipEmptyParts)) {
        int eq = pair.indexOf('=');
        if(eq > 0)
            existing.insert(pair.left(eq).trimmed(), pair.mid(eq + 1).trimmed());
    }

    // 盒的直接父容器：未喂养时挂在串联电路里，喂过一条后挂在喂养并联里。
    // FindParentSeriesOf 的 PARALLEL 分支只向下递归、不直接匹配，盒一进并联
    // 就再也定位不到（"已是喂养并联"那个分支此前是死代码，第二次 Add Input
    // 必报"无法定位"）—— 直接用 LocateLeaf 的父容器分流。挑目标形参要看
    // 结构里的喂养记录，所以先定位再挑。
    int boxRung = -1, parentWhich = 0, pidx = -1, boxWhich = 0;
    void *parentAny = nullptr;
    if(!LocateLeaf(box, &boxRung, &parentWhich, &parentAny, &pidx, &boxWhich)) {
        LdUtil::Error(Lang::Tr("无法定位指令盒所在的串联电路。"));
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
            LdUtil::Error(Lang::Tr("无法定位指令盒所在的串联电路。"));
            return FALSEQ;
        }
    } else if(parentWhich == ELEM_PARALLEL_SUBCKT) {
        pp = static_cast<ElemSubcktParallel *>(parentAny);
        if(pp == nullptr || pidx < 0 || pidx >= pp->count ||
           pp->contents[pidx].d.any != box) {
            LdUtil::Error(Lang::Tr("无法定位指令盒所在的并联电路。"));
            return FALSEQ;
        }
    } else {
        LdUtil::Error(Lang::Tr("无法定位指令盒所在的串联电路。"));
        return FALSEQ;
    }

    // 已喂养的盒：父并联就是那条喂养并联（喂养记录在里面，认领判定要用）
    const ElemSubcktParallel *parNow = nullptr;
    {
        ElemLeaf *fb = nullptr;
        int fw = 0;
        if(pp != nullptr && IsParallelFeedMode(pp, &fb, &fw) && fb == box)
            parNow = pp;
    }

    // 下一个空闲输入形参（跳过第 0 个能量输入）。"已有" = 映射指向非空实参，
    // **或**喂养结构里有它（B3 起支路进引脚不再往 mapping 写 $wf_ 对，喂养
    // 关系只看结构）；AddStCallFromInfo 现在一律落空实参对（未连接），那种
    // 不算认领 —— 否则所有输入都显示"已映射"，再也接不上支路。
    QString target;
    for(int i = 1; i < info->inputs.count(); i++) {
        if(existing.value(info->inputs[i]).isEmpty() &&
           !LdFeedPinIsFedIn(parNow, -1, info->inputs[i])) {
            target = info->inputs[i];
            break;
        }
    }
    if(target.isEmpty()) {
        LdUtil::Error(Lang::Tr("该 POU 的输入形参已全部映射，无法再添加输入分支。"));
        return FALSEQ;
    }

    // 新触点（常开）
    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = FALSEQ;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;

    if(pp != nullptr) {
        // 已是喂养并联：盒必须仍是最后一个成员；新分支插到方块之前
        if(pp->count < 2 || pp->contents[pp->count-1].d.any != box ||
           pp->count >= (MAX_ELEMENTS_IN_SUBCKT-1))
        {
            UiPort::CheckFree(c);
            LdUtil::Error(Lang::Tr("指令盒结构异常，无法添加输入分支。"));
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
        // 盒直接挂在串联电路里：替换为并联[新触点, 盒]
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
        LdUtil::Error(Lang::Tr("指令盒结构异常，无法添加输入分支。"));
        return FALSEQ;
    }

    // 结构：新腿 → 形参记录（ST_CALL 记录形参名；行号要 ST 目录才换算 → -1）。
    // 支路顺序 = 记录顺序：新记录追加在末尾。结构还空着的老档先把字段派生折
    // 进来，免得挤掉已喂的形参。mapping 不再动：这条腿的实参由产码期合成的
    // 内部位名喂进去（见 intcode.cpp 的喂养上下文），形参本身保持"未连接"。
    {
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

    // 选中新触点，便于继续改名
    Selected = c;
    SelectedWhich = ELEM_CONTACTS;
    c->selectedState = SELECTED_LEFT;

    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 把指令盒的一个"位输入"变成喂养支路（CODESYS：BOOL 参数变连线）：
// 盒所在的串联位置变为 并联[支路…, 盒]，支路 k 接到该盒的第 k 个位输入引脚
// （引脚行号升序 = 喂养结构的顺序），形参字段清空，产码时给这条腿合成一个
// 内部临时位、把支路结果写进去，功能块读同一个名字（见 intcode.cpp）。
//
// 原来的操作数不会丢：新支路的第一枚触点直接沿用旧值（SET=X1 → 支路上就是
// 一枚 X1 触点），所以"变连线"只改画法与供电方式，逻辑等价。
//
// box = nullptr：用当前选中项；
// row < 0：自动取第一个尚未喂养的位输入（菜单命令用）；
// row >= 0：指定引脚行（在引脚引线上按"插入触点"走这条）。
// ST_CALL 仍走 AddStCallInputBranch 那条既有路径（喂养结构里的形参记录）。
//-----------------------------------------------------------------------------
BOOL Circuit::AddBoxInputBranch(ElemLeaf *box, int row,
    BOOL negated, BOOL rising, BOOL falling)
{
    if(box == nullptr) box = Selected;
    if(box == nullptr) {
        LdUtil::Error(Lang::Tr("请先选中一个指令盒，再为它的输入添加触点。"));
        return FALSEQ;
    }
    // 盒子的类型码：后面所有引脚表/形参字段都按它取。
    // LocateLeaf 的全部出参都是必填（pRung 在函数体开头就被解引用），
    // 不能拿 nullptr 占位 —— 先落本地槽再取需要的那个。
    int bwhich = 0, boxRung = -1, boxParentWhich = 0, boxIndex = -1;
    void *boxParent = nullptr;
    if(!LocateLeaf(box, &boxRung, &boxParentWhich, &boxParent, &boxIndex,
                   &bwhich)) {
        LdUtil::Error(Lang::Tr("无法定位该指令盒。"));
        return FALSEQ;
    }
    // 两条路径都以选中项为源（RungContainingSelected / FindParentSeriesOf）
    Selected = box;
    SelectedWhich = bwhich;
    box->selectedState = SELECTED_LEFT;

    if(bwhich == ELEM_ST_CALL)
        return AddStCallInputBranch();

    BoxBitPin pins[8];
    const int pn = BoxBitInputPins(bwhich, box, pins, 8);
    if(pn == 0) {
        LdUtil::Error(Lang::Tr("该指令盒没有可以变成连线的位输入。"));
        return FALSEQ;
    }
    // 盒已经喂养过的话，它的直接父容器就是那个喂养并联（结构里带着已喂引脚）。
    // "这条输入是不是已经变成连线了"一律看结构（LdFeedPinIsFedIn），不再看
    // 字段文本是不是 $wf_ 开头。
    // 只有"这个盒子就是该并联的喂养目标"时，那个并联的喂养记录才在说这条输入。
    // 普通并联（盒只是某一腿、或并联里根本不是喂养摆法）不许拿自己的记录冒充：
    // 判定与 BoxPinIsFed 同源（IsParallelFeedMode），免得一边说没喂、一边说过。
    const ElemSubcktParallel *parNow = nullptr;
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
            LdUtil::Error(Lang::Tr("该引脚不是可以变成连线的位输入。"));
            return FALSEQ;
        }
        const char *f = BoxBitInputField(bwhich, box, row);
        if(f == nullptr) return FALSEQ;
        if(LdFeedPinIsFedIn(parNow, row, QString())) {
            LdUtil::Error(Lang::Tr(
                "该输入已经是连线了：要在这条支路上再串元件，请点选支路上的"
                "元件后用插入菜单/工具箱（可左右插）。"));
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
            LdUtil::Error(Lang::Tr("该指令盒的位输入都已经变成连线了。"));
            return FALSEQ;
        }
    }

    const char *formal = nullptr;
    for(int i = 0; i < pn; i++)
        if(pins[i].row == target) formal = pins[i].formal;

    // 盒的直接父容器（LocateLeaf 已经给出）：未喂养时盒直接挂在某个串联电路
    // 里，喂过至少一条后盒挂在喂养并联里。FindParentSeriesOf 只认前一种
    //（PARALLEL 分支只向下递归、不做直接匹配），盒一进并联就再也定位不到 ——
    // 第二次添加会误报"结构异常"。所以这里不绕串联查找，直接按父容器分流。
    ElemSubcktSeries *ps = nullptr;
    ElemSubcktParallel *pp = nullptr;
    int bidx = -1;
    if(boxParentWhich == ELEM_SERIES_SUBCKT) {
        ps = static_cast<ElemSubcktSeries *>(boxParent);
        bidx = boxIndex;
        if(ps == nullptr || bidx < 0 || bidx >= ps->count ||
           ps->contents[bidx].d.any != box) {
            LdUtil::Error(Lang::Tr("无法定位指令盒所在的串联电路。"));
            return FALSEQ;
        }
    } else if(boxParentWhich == ELEM_PARALLEL_SUBCKT) {
        pp = static_cast<ElemSubcktParallel *>(boxParent);
        if(pp == nullptr || boxIndex < 0 || boxIndex >= pp->count ||
           pp->contents[boxIndex].d.any != box) {
            LdUtil::Error(Lang::Tr("无法定位指令盒所在的并联电路。"));
            return FALSEQ;
        }
    } else {
        LdUtil::Error(Lang::Tr("无法定位指令盒所在的串联电路。"));
        return FALSEQ;
    }

    // 新支路：触点（形态按调用方给，默认常开），沿用原本的位操作数（空名 =
    // ??? 占位，交给弹窗补）。菜单的常闭/边沿条目在引脚引线选中时也走这里，
    // 首触点即该形态 —— 与普通光标插入的四种触点入口一一对应。
    ElemLeaf *c = AllocLeaf();
    if(oldVal[0] != '\0' && oldVal[0] != '$')
        snprintf(c->d.contacts.name, sizeof(c->d.contacts.name), "%s", oldVal);
    else
        c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = negated;
    c->d.contacts.rising = rising;
    c->d.contacts.falling = falling;

    // 支路顺序 = 喂养结构的顺序（原生块＝引脚行升序），所以新支路插在"行号比它
    // 小的已喂养输入"条数处，而不是一律追加到末尾 —— 先给 RESET 加、再给 SET
    // 加时，SET 的支路必须落到最前，否则两条支路会喂错引脚。
    int pos = 0;
    {
        ElemFeedPin fp[LD_FEED_MAX_LEGS];
        const int fn = LdFeedPinsOf(parNow, fp, LD_FEED_MAX_LEGS);
        for(int i = 0; i < fn; i++)
            if(fp[i].row >= 0 && fp[i].row < target) pos++;
    }

    if(pp != nullptr) {
        // 已是喂养并联：盒必须仍是最后一个成员；新支路插到 pos 处
        if(pp->count < 2 || pp->contents[pp->count-1].d.any != box ||
           pp->count >= (MAX_ELEMENTS_IN_SUBCKT-1))
        {
            UiPort::CheckFree(c);
            LdUtil::Error(Lang::Tr("指令盒结构异常，无法添加输入分支。"));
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
        // 盒直接挂在串联电路里：替换为 并联[新触点, 盒]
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
        LdUtil::Error(Lang::Tr("指令盒结构异常，无法添加输入分支。"));
        return FALSEQ;
    }

    // 结构：新腿 → 引脚记录（与腿同序；原生块记录行号，行号升序即支路顺序）。
    // 结构还空着（老档第一次在本会话里加支路）就先把字段派生折进来，再插新
    // 记录 —— 否则已喂的引脚会被新记录挤掉。
    {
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

    // 引脚本来的实参已经搬进支路首触点，字段清空 —— 这个引脚从此"被连线喂
    // 着"（喂养关系看结构），内部临时位名由产码期合成（intcode.cpp 的喂养
    // 上下文），字段里不再写 $wf_。
    {
        char *fld = BoxBitInputField(bwhich, box, target);
        if(fld != nullptr) fld[0] = '\0';
    }

    // 选中新触点，便于继续改名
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
                            // 喂养腿的包装层（拉线加并联分支的 SER[PAR…] 形状，
                            // 见 InsertAsParallelTo）不拆：把它并回成员位会多出
                            // 一条没有喂养引脚的腿，腿序/引脚对号全乱。只往下
                            // 递归收拢包装层内部。
                            ElemLeaf *cbBox = nullptr;
                            int cbWhich = 0;
                            if(i < p->count - 1 &&
                               IsParallelFeedMode(p, &cbBox, &cbWhich) != FALSEQ)
                            {
                                if(CollapseUnnecessarySubckts(ELEM_PARALLEL_SUBCKT,
                                    s->contents[0].d.parallel))
                                {
                                    modified = TRUEQ;
                                }
                                continue;
                            }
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

    // 框选多删：victim 快照＝主选中 + 多选集（删除会把条目从 MultiSel 里
    // 擦掉、还可能把 Selected 置空，所以先快照）；逐个提为 Selected 走单删
    // 路径——每个 victim 的状态先置回 SELECTED_LEFT，复用那条路径的选中态守卫。
    std::vector<std::pair<ElemLeaf *, int>> victims;
    if(Selected && Selected->selectedState != SELECTED_NONE)
        victims.push_back(std::make_pair(Selected, SelectedWhich));
    for(const auto &kv : MultiSel) victims.push_back(kv);
    MultiSel.clear();

    int gx0 = 0, gy0 = 0;
    FindSelected(&gx0, &gy0);

    for(const auto &v : victims) {
        if(!v.first || !ContainsLeaf(v.first)) continue;
        Selected = v.first;
        SelectedWhich = v.second;
        Selected->selectedState = SELECTED_LEFT;
        DeleteOneSelected();
    }
    // 最后一个 victim 已释放/篡改，不能再留悬空指针；光标回到原处附近
    Selected = nullptr;
    SelectedWhich = 0;
    MoveCursorNear(gx0, gy0);
    WhatCanWeDoFromCursorAndTopology();
}

//-----------------------------------------------------------------------------
// 喂养支路的"还原实参"（Ctrl+K 的逆，摘除成员之前调用）：把喂养并联 par 第 k
// 条腿对应的引脚从 $wf_<键>_<形参> 改回该腿首触点的操作数，并把这条喂养记录从
// 结构里摘掉。不还原就摘腿，并联塌回串联后引脚的 $wf 指向一个没人写的临时位
// —— 复位等输入从此永远读不到。腿里没有触点（罕见）时还原成空名，留给用户填。
//-----------------------------------------------------------------------------
// 第 k 条腿对着的引脚行，唯一出处是喂养结构（LdFeedPinsOf）。ST_CALL 的记录
// 行号是 -1（行号要 ST 目录才能换算，模型层推不出）→ 返回 -1，调用方按"不是
// 原生引脚"处理（摘腿不动 mapping，与改造前同口径）。
static int FedPinRowAt(const ElemSubcktParallel *par, int k)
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
    // 原生块：引脚的实参改回这条腿的首触点操作数（老档的 $wf_ 名就此退掉）。
    // ST_CALL 记录没有行号：mapping 里的实参不动 —— 老档那条 $wf_ 对留着也
    // 只是把死位传进调用（与改造前同口径），记录一摘这个引脚就不再算被喂。
    if(row >= 0) {
        char *fld = BoxBitInputField(boxWhich, box, row);
        if(fld != nullptr) snprintf(fld, MAX_NAME_LEN, "%s", nm);
    }
    // 结构：这条腿带着的引脚记录一并摘掉（支路 k ↔ 第 k 条记录）。结构为空
    // （老档没折过）时无事可做。
    for(int i = k; i + 1 < par->feedLegs; i++)
        par->feedPin[i] = par->feedPin[i+1];
    if(par->feedLegs > 0) par->feedLegs--;
}

// 这枚叶所在的腿被摘除后会不会空：裸腿（腿＝叶本身）恒会；串联腿只在只剩这
// 一枚时算 —— 还有别的成员＝支路照旧，引脚不动。
static BOOL LegEmptiesWithout(const ElemSubcktParallel *par, int k,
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
static BOOL FindInnermostFeedLeg(ElemSubcktSeries *ss, const ElemLeaf *target,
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

    // 喂养关系看结构（原生块记录带行号；ST_CALL 的记录没有行号 → 不参与重接，
    // 详见本函数头）。Fed rows ascending <-> branch slots (slot m = contents[m]).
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

    // 结构：记录序 = 腿序，跟着腿搬 —— 目标行原本的腿被销毁，它的记录一并
    // 摘掉；搬动的记录改成目标引脚的行/形参。记录数与腿数对不上（老档没折过
    // 或档被改坏）时不碰结构：字段已清，产码按腿的位置发内部位名。
    if(par->feedLegs > 0 && fn == static_cast<int>(par->feedLegs)) {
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
        // 认"最内层的**喂养**并联"：拉线在腿上加并联分支后，腿内容是包装层
        // SER[PAR…]，最内层并联已不是喂养并联 —— 要越过包装层认到外面那个
        // 真正喂着引脚的（见 FindInnermostFeedLeg）。
        if(!FindInnermostFeedLeg(_plc->rungs[r], legLeaf, &par, &leg))
            continue;
        if(par == nullptr || leg < 0 || leg >= par->count - 1)
            return FALSEQ;   // the box itself is the last member, not a leg
        ElemLeaf *box = nullptr;
        int boxWhich = 0;
        IsParallelFeedMode(par, &box, &boxWhich);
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
// See circuit.h. 视图用：这个方块的这条引脚行是不是由支路喂着。
//-----------------------------------------------------------------------------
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
// 删除当前 Selected 一个元素。原来是 DeleteSelectedFromProgram 的全部内容，
// 框选多删要循环复用，原样抽成这个函数。
//-----------------------------------------------------------------------------
void Circuit::DeleteOneSelected(void)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) return;
    int i = RungContainingSelected();
    if(i < 0) return;

    // 喂养支路的触点被删＝该引脚还原成实参（Ctrl+K 的逆）：挂在删除入口一处，
    // Del/剪切/拖动搬家（全都经 DeleteSelectedFromProgram）都自动走到。
    if(SelectedWhich == ELEM_CONTACTS) {
        ElemSubcktParallel *par = nullptr;
        int leg = -1;
        if(FindInnermostParallelLeg(_plc->rungs[i], Selected, &par, &leg)
           && LegEmptiesWithout(par, leg, Selected))
            UnfeedPinForRemovedLeg(par, leg);
    }

    if(_plc->rungs[i]->count == 1 &&
        _plc->rungs[i]->contents[0].which != ELEM_PARALLEL_SUBCKT)
    {
        ++_structGen;
        BumpEditGen();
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

    // 整批释放：布局缓存必须作废。分配器会把同尺寸的块复用回同一地址，
    // 只靠"rung 指针 + 内容指纹"判定的布局缓存会误命中，落笔期解引用悬垂的
    // cell.leaf / cell.parallel（见 circuit.h 成员区注释）。
    ++_structGen;
    BumpEditGen();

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

    // 按显式下标删除时不动光标：那个 (gx,gy) 属于旧的显示矩阵快照，落点会和
    // 删除后的梯级错位；交给下一次绘制重新定位光标即可。
    if(atRung < 0 && foundCursor) MoveCursorNear(gx, gy);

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
// 定长缓冲的 UTF-8 落库：strncpy 在超长时不补 '\0'，这里自己截断
static void CopyMetaText(char *dst, size_t cap, const QString &src)
{
    QByteArray u = src.toUtf8();
    if(u.size() > static_cast<long long>(cap - 1)) {
        // 截断在这里从来不是"用户写太长被对话框挡住"（对话框侧按同一上限限长），
        // 只可能是手改/外部生成的工程文件。而名字字段被截等于悄悄换了一个变量，
        // 所以判致命，让整条编译失败并点名，不要留下看不见的差异。
        LdUtil::Fatal(QObject::tr("工程文件字段过长（最多 %d 字节），已截断：'%s'"),
                      static_cast<int>(cap - 1), u.constData());
    }
    size_t n = qMin<size_t>(static_cast<size_t>(u.size()), cap - 1);
    memcpy(dst, u.constData(), n);
    dst[n] = '\0';
}

// 旧版 UiPort::HeapAllocQ 不理 HEAP_ZERO_MEMORY，新建程序段的 name/comment
// 带堆垃圾（Debug 堆填 0xCD），保存时经 QString::fromUtf8 全变成 U+FFFD 写进了
// 工程文件。整串替换符只可能是这种损坏，加载时清掉；真名字里偶夹一个
// U+FFFD 的概率可以忽略，不动它。
static void SanitizeCorruptMetaText(char *s)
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
    BumpEditGen();
}

void Circuit::SetRungComment(int i, const char *text)
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return;
    ElemSubcktSeries *s = _plc->rungs[i];
    strncpy(s->comment, text ? text : "", MAX_COMMENT_LEN - 1);
    s->comment[MAX_COMMENT_LEN - 1] = '\0';
    // 一旦写了内容就自动露出注释行；清空则收回
    s->commentShown = s->comment[0] != '\0';
    BumpEditGen();
}

void Circuit::ToggleRungCollapsed(int i)
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return;
    _plc->rungs[i]->collapsed = !_plc->rungs[i]->collapsed;
    BumpEditGen();
}

void Circuit::SetAllRungsCollapsed(bool yes)
{
    for(int i = 0; i < _plc->numRungs; i++) {
        if(_plc->rungs[i]) _plc->rungs[i]->collapsed = yes;
    }
    BumpEditGen();
}

void Circuit::ToggleRungCommentShown(int i)
{
    if(i < 0 || i >= _plc->numRungs || !_plc->rungs[i]) return;
    ElemSubcktSeries *s = _plc->rungs[i];
    if(!s->commentShown && !s->comment[0]) {
        // 还没有注释：这一击相当于"开始写注释"，先占住显示位让绘制层起编辑框
        s->commentShown = true;
        BumpEditGen();
        return;
    }
    s->commentShown = !s->commentShown;
    BumpEditGen();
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
    BumpEditGen();
}

//-----------------------------------------------------------------------------
// Insert a rung after the given rung (or the one holding the cursor).
//-----------------------------------------------------------------------------
void Circuit::InsertRung(BOOL afterCursor, int atRung)
{
    if(_plc->numRungs >= (MAX_RUNGS - 1)) {
        // 带上"当前/上限"两个数字：只说 "Too many rungs!" 用户不知道还差几级才能
        // 到底，也不知道是不是文件坏了。上限是结构上限（rungs[] 的容量）。
        LdUtil::Error(Lang::Tr("网络数已达上限（当前 %d，上限 %d），无法再插入。"),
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

    // 光标落到新网络的占位符上（CODESYS 同手感）。不跟的话紧接着按"插入线圈/
    // 触点"会把元件插进**上一次选中的那条**梯级 —— 用户以为新梯级没用上
    //（探针 dlg_layout 的 dlg_coil 长期红就是这条：新梯级已建，线圈却落到旧级）。
    if(_plc->rungs[i] != nullptr && _plc->rungs[i]->count > 0 &&
       _plc->rungs[i]->contents[0].d.leaf != nullptr)
    {
        Selected = _plc->rungs[i]->contents[0].d.leaf;
        SelectedWhich = _plc->rungs[i]->contents[0].which;   // ELEM_PLACEHOLDER
        Selected->selectedState = SELECTED_LEFT;
    }
    WhatCanWeDoFromCursorAndTopology();
}

//-----------------------------------------------------------------------------
// 左侧栏"新网络"落点（CODESYS 式）：在 beforeRung 分界处插入一个新网络，并把
// 当前选中元件搬（copy=FALSEQ）/复制（copy=TRUEQ）进去。不走 MoveCursorNear/
// PasteElement —— 那两件都经显示矩阵定位，而矩阵是绘制期重建的，InsertRung 之后
// 新网络的格子还没登记，落格会错。直接顶替 AllocEmptyRung 的占位符即可；载荷
// 仍走序列化→反序列化（与既有移动/复制同一条路，重名避让对复制生效）。
//-----------------------------------------------------------------------------
BOOL Circuit::MoveSelectedLeafToNewRung(int beforeRung, BOOL copy)
{
    if(Selected == nullptr || Selected->selectedState == SELECTED_NONE) return FALSEQ;
    if(beforeRung < 0 || beforeRung > _plc->numRungs) return FALSEQ;
    if(_plc->numRungs >= (MAX_RUNGS - 1)) return FALSEQ;   // 与 InsertRung 同口径

    // 先把载荷备好（反序列化失败就当没动过；先删源再失败就没法自愈了）
    SaveElemToBuffer(_selectBuffer, SelectedWhich, Selected, 0);
    void *any = nullptr;
    if(!LoadLeafFromBuffer(_selectBuffer, &any) || any == nullptr) return FALSEQ;
    ElemLeaf *leaf = static_cast<ElemLeaf *>(any);
    const int watch = _selectBuffer["Type"].toInt();
    RenameConflictingNames(watch, leaf);   // 复制时与目标程序重名就改号

    if(copy == FALSEQ) DeleteSelectedFromProgram();

    InsertRung(FALSEQ, beforeRung);        // atRung=beforeRung：新网络落在该分界处
    ElemSubcktSeries *nr = _plc->rungs[beforeRung];
    // 新网络就是 AllocEmptyRung()＝{count=1, contents[0]=占位符}：就地顶替它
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
    // i<0 = 当前没有选中元素（RungContainingSelected 无命中返回 -1）：旧实现只
    // 挡"已是最后一个"，i<0 时照样写 _plc->rungs[-1]，堆越界。
    if(i < 0 || i == (_plc->numRungs-1)) return;

    ElemSubcktSeries *temp = _plc->rungs[i];
    _plc->rungs[i] = _plc->rungs[i+1];
    _plc->rungs[i+1] = temp;

    WhatCanWeDoFromCursorAndTopology();
    ScrollSelectedIntoViewAfterNext();
    BumpEditGen();
}

//-----------------------------------------------------------------------------
// Swap the row containing the selected element with the one above it, or do
// nothing if the rung is the last in the program.
//-----------------------------------------------------------------------------
void Circuit::PushRungUp(void)
{
    int i = RungContainingSelected();
    // i<0（无选中）与 i==0（已在最前）都不得再往上换 —— 旧实现只挡后者，
    // 无选中时会读/写 rungs[-1]、rungs[-2]。
    if(i <= 0) return;

    ElemSubcktSeries *temp = _plc->rungs[i];
    _plc->rungs[i] = _plc->rungs[i-1];
    _plc->rungs[i-1] = temp;

    WhatCanWeDoFromCursorAndTopology();
    ScrollSelectedIntoViewAfterNext();
    BumpEditGen();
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
    _comments = QJsonObject();   // 新建 = 空描述表，别把上一份工程的带过来
    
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
            // 梯级元数据（程序段名称/网络注释/折叠态）也要跟着走，否则 undo
            // 一次改名就把名字丢了
            memcpy(n->name, s->name, sizeof(n->name));
            memcpy(n->comment, s->comment, sizeof(n->comment));
            n->collapsed = s->collapsed;
            n->commentShown = s->commentShown;
            // 禁用态必须一起快照。AllocSubcktSeries -> CheckMalloc ->
            // HeapAllocQ(HEAP_ZERO_MEMORY) 会 memset 归零（见 linuxLD.cpp），
            // 漏拷这一项 → 快照里 disabled 恒为 false → 用户「禁用某网络 →
            // 改别处 → Ctrl+Z」后被隔离的网络静默复活并重新参与编译
            // （GenerateIntermediateCode 的 disabled 跳过随之失效）。
            n->disabled = s->disabled;
            // 书签/断点同上：快照里丢了的话，undo 一次书签/断点就静默消失
            n->bookmark = s->bookmark;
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
            // P5b B1：喂养结构跟着副本走（撤销/复制粘贴的快照要自洽）
            n->feedLegs = p->feedLegs;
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
    // 撤销/重做换入的是撤销栈里另一批 rungs：指针与内容都可能"看起来没变"
    //（同地址复用），布局缓存同 FreeEntireProgram 口径一并作废。
    ++_structGen;
    BumpEditGen();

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
    BumpEditGen();
}

void Circuit::UndoStage(void)
{
    // 先压入操作前快照但不清空 redo 栈；若后续操作失败，调用 UndoDiscard 弹出，
    // 保留原有 redo 栈且不产生空撤销步。
    PushProgramStack(&(_undo.undo), TRUEQ);
}

void Circuit::UndoCommit(void)
{
    EmptyProgramStack(&(_undo.redo));
    UndoEnabled(TRUEQ, FALSEQ, FALSEQ);
    BumpEditGen();
}

void Circuit::UndoDiscard(void)
{
    if(_undo.undo.count <= 0) return;
    int a = (_undo.undo.write - 1);
    if(a < 0) a += MAX_LEVELS_UNDO;
    _undo.undo.write = a;
    (_undo.undo.count)--;
    for(int i = 0; i < _undo.undo.prog[_undo.undo.write].numRungs; i++) {
        FreeCircuit(ELEM_SERIES_SUBCKT, _undo.undo.prog[_undo.undo.write].rungs[i]);
    }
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
// 可变列宽：逻辑列 → 物理字符起点（见 circuit.h ColPhys 的说明）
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
    if(gx > DISPLAY_MATRIX_X_SIZE)   // 表外：沿用末项的偏移继续按整格外推
        return ColPhys[gy][DISPLAY_MATRIX_X_SIZE]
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
    // 左边距内沿用原先的"向零截断"（(x-X_PADDING)/(POS_WIDTH*FONT_WIDTH)）：
    // 母线与网格之间那一小段仍算 gx=0，调用方（落点判定）依赖这个口径
    if(d < 0) return d/(LdmPosWidth()*LdmFontWidth());
    const int c = d/LdmFontWidth();
    if(gy < 0 || gy >= DISPLAY_MATRIX_Y_SIZE) return c/LdmPosWidth();
    // 最大的 g 使 ColPhys[g] <= c（表内线性找，33 项）
    int g = 0;
    while(g < DISPLAY_MATRIX_X_SIZE && ColPhys[gy][g + 1] <= c) g++;
    if(g == DISPLAY_MATRIX_X_SIZE) {
        // 越过表尾：沿末项偏移按整格外推
        g += (c - ColPhys[gy][DISPLAY_MATRIX_X_SIZE])/LdmPosWidth();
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
                // i+1 必须夹在表宽内：原来直接读，选中元件正好落在最后一列时会
                // 读到表外，而表外那个"0/邻接成员"若恰好等于 Selected，i 还会一路
                // 加下去 —— 越界读越深。
                while(i + 1 < DISPLAY_MATRIX_X_SIZE &&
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
    // 落在显示表之外（宽梯级/缩小视图时点在 32 列右边）：那里没有元件，
    // 直接读 DisplayMatrix[gx][gy] 会把表外内存当 ElemLeaf 指针使。
    if(gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE) return;

    // 残格防崩：全量重建/ForgetFromGrid 曾留下"which 已登记、leaf 已空"的格
    // （布局收缩后旧格不再被登记）。把 Selected 换成 nullptr 会在下面第一行
    // 就解引用崩溃 —— 这种格子当作"没有元件"，选中原地保留。（填充器格不挡：
    // 点空白选中 DisplayMatrixFiller 是既有语义，见 MoveCursorMouseClick。）
    if(DisplayMatrix[gx][gy] == nullptr) return;

    // 单选落地：上一次的框选整体让位（victim 状态还原；旧主选中下面也换掉）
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
// 框选多选：hits 按显示矩阵扫描顺序（左→右、上→下），第一个成为主选中，
// 其余并入 MultiSel。空表＝空框落地：只清多选，主选中/光标原地保留。
//-----------------------------------------------------------------------------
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

void Circuit::ToggleSelectionAt(int gx, int gy)
{
    if(gx < 0 || gx >= DISPLAY_MATRIX_X_SIZE ||
       gy < 0 || gy >= DISPLAY_MATRIX_Y_SIZE)
        return;
    ElemLeaf *leaf = ConnectableLeafAt(gx, gy);
    if(leaf == nullptr) return;
    const int which = DisplayMatrixWhich[gx][gy];
    if(which <= 0) return;

    if(Selected == nullptr) {
        SelectElement(gx, gy, SELECTED_LEFT);
        return;
    }
    if(leaf == Selected) {
        if(MultiSel.empty()) return;   // 仅剩主选中：保持选中，避免空光标
        auto it = MultiSel.begin();
        ElemLeaf *nextPrimary = it->first;
        const int nextWhich = it->second;
        MultiSel.erase(it);
        leaf->selectedState = SELECTED_NONE;
        Selected = nextPrimary;
        SelectedWhich = nextWhich;
        if(Selected != nullptr)
            Selected->selectedState = SELECTED_LEFT;
        WhatCanWeDoFromCursorAndTopology();
        return;
    }
    auto it = MultiSel.find(leaf);
    if(it != MultiSel.end()) {
        leaf->selectedState = SELECTED_NONE;
        MultiSel.erase(it);
    } else {
        MultiSel[leaf] = which;
        leaf->selectedState = SELECTED_LEFT;
    }
    WhatCanWeDoFromCursorAndTopology();
}

BOOL Circuit::IsMultiSelected(const ElemLeaf *leaf) const
{
    return (leaf && MultiSel.find(const_cast<ElemLeaf *>(leaf)) != MultiSel.end())
               ? TRUEQ : FALSEQ;
}

//-----------------------------------------------------------------------------
// 清空多选集，并把 victim 的选中状态还原（主选中不动——它有自己的状态）。
// 只在叶子仍然存活时调用（矩阵有效期内）；释放路径走 ForgetFromGrid 的单条擦除。
//-----------------------------------------------------------------------------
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
        // 无选中：上/下移没有目标。旧实现让两个标志保持 TRUEQ（菜单可用、
        // Shift+↑/↓ 可触发），点下去就是 rungs[-1] 越界写 —— 这里显式置假，
        // 与 PushRungUp/Down 里的 i<0 守卫一并把这条路封死。
        canPushUp = FALSEQ;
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
          SelectedWhich == ELEM_MOVE ||
          SelectedWhich == ELEM_EXEC ||
          SelectedWhich == ELEM_CONV))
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
            // CODESYS 式功能块**串接**：带 EN 输入 + ENO 输出的方块在框后还能再接
            // 一个元件 —— "多框串成一条链"。以前这一整组（含线圈/JMP/LBL/RET）都被
            // 当成梯级末端：选中后右向落点两个闸门全关，框后再插不进元件，一条梯级
            // 只能有一个功能块（LDmicro 原生限制，不是回归）。
            //
            // 本分支只覆盖上面列出的类型；比较族/RANGE/ST_CALL/定时器/计数器/伺服
            // 走不到这里，它们默认 CanInsertOther = TRUEQ、**本来就能串接**。
            // 只放开**框体把能量传下去的方块**——有 ENO 引脚的数学/传送/逻辑族，
            // 以及 Q 带出能量的 RS（见下面的 boxWithEno / boxCarriesPower）；
            // 不动真正的"末端元件"：
            //   · ELEM_COIL：线圈是传统梯级终结符（一级一个输出是 LD 惯例），维持；
            //   · ELEM_JMP/ELEM_LBL/ELEM_RET：其后插元件是死代码，维持。
            // 拓扑层的插入机制本就支持"往系列子电路的 i+1 插"（见 AddLeafWorker 的
            // SELECTED_RIGHT 分支），所以这里只改闸门、不加新元件类型。
            //
            // **只列真正有 ENO 语义的四族**：RS/CTC/SHIFT_REG/LOOK_UP_TABLE 原先
            // 也在这份名单里，但它们的数据结构压根没有 eno 字段（见 ldmicro.h 的
            // ElemCounter/ElemShiftRegister/ElemLookUpTable），draw.cpp 画的 ENO 销
            // 是实参恒空的纯装饰 —— 故摘掉。
            const bool boxWithEno =
                SelectedWhich == ELEM_ADD || SelectedWhich == ELEM_SUB ||
                SelectedWhich == ELEM_MUL || SelectedWhich == ELEM_DIV ||
                SelectedWhich == ELEM_AND || SelectedWhich == ELEM_OR ||
                SelectedWhich == ELEM_XOR || SelectedWhich == ELEM_NOT ||
                SelectedWhich == ELEM_SHL || SelectedWhich == ELEM_ROL ||
                SelectedWhich == ELEM_ROR || SelectedWhich == ELEM_SHR ||
                SelectedWhich == ELEM_MOD || SelectedWhich == ELEM_NEG ||
                SelectedWhich == ELEM_MOVE || SelectedWhich == ELEM_CONV ||
                SelectedWhich == ELEM_EXEC;
            // 但"没有 ENO 引脚"不等于"框后接不上"：RS 无 EN/ENO 时 Q 坐在梯级行 0
            // 上，产码把后级能量接到 Q（intcode.cpp 的 ELEM_RS：stateInOut :=
            // rs.q；CODESYS 里 RS 的 Q 也是直接串后继元件的），所以它在下面单独
            // 放行。原先它与线圈/JMP/LBL/RET（真正的梯级终结符）同列，右向落点
            // 两个闸门全关 —— 用户报的"RS 后面接不了线圈/触点"就是这条：点它右缘
            // 时插什么都被挡掉。
            const bool boxCarriesPower =
                boxWithEno || SelectedWhich == ELEM_RS;
            // 但"框后能续元件"与"框后能落终结符"是**两件事**：
            //   · CanInsertOther（续触点/比较/方块…）：插到 i+1、原有后继顺势右移，
            //     梯级依旧合法（串联表本来就是这么长的），只要框在名单里就放行；
            //   · CanInsertEnd（落线圈/RES/JMP/LBL/RET/CTC）：终结符只能待在最右端，
            //     框必须**本身就是本梯级最后一个元件**。否则新线圈被插到中间、后面
            //     还挂着旧元件 —— 就是"线圈后面还接了个触点"这条非法梯级（用户口径：
            //     "线圈后面是不能接任何东西的，这个是硬性的"）。
            // ItemIsLastInCircuit 的注释写的就是这件事（"that is the only
            // circumstance in which it is okay to insert a coil, RES, etc. after
            // something"），非终结符那一支（下面的 else if）一直在用它，本分支此前
            // 漏了：选中中间的方块再插线圈，线圈就落到了中间。
            CanInsertEnd = (boxCarriesPower && ItemIsLastInCircuit(Selected))
                               ? TRUEQ : FALSEQ;
            CanInsertOther = boxCarriesPower ? TRUEQ : FALSEQ;
            // CanInsertEnd 也要跟着放开，否则"框后面再接一个框/线圈"这条路仍然走不通：
            // AddMove/AddMath/AddRs/AddShiftRegister/AddLookUpTable/AddCoil/AddCounter(CTC)
            // 这些入口一律先问 CanInsertEnd。上一轮只开了 CanInsertOther，于是只有触点/
            // 比较/定时器能续上，方块链与"链尾落线圈"照样插不进去。
            // 不变量（"一条梯级最多一个终结符、且终结符只能在最右端"）由两半共同维持：
            //   · 终结符自身被选中 → 两个闸门全关（它们在上面那条名单里、但不在
            //     boxCarriesPower 的判据里），右缘插不进任何东西；
            //   · 别的元件被选中 → 落终结符一律问 ItemIsLastInCircuit（本分支与下面的
            //     else if 同一口径），只有选中项是本梯级最后一个时才放行。
        }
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
    // 喂养并联的插入闸门（口径与 AddLeaf / InsertBesideFeedBlock 完全一致）：
    // 只有**上/下插**拦下（会多出一条没有对应喂养引脚的腿）；左右插一律放行 ——
    // 腿上的元件是把这条腿扩成串联，方块本体是插到整个喂养块的前/后。两者不一致
    // 时的后果是"预览说绿、松手先删源再被 AddLeaf 拒"，源元件就没了
    //（DragMoveSelectedElementAt 只在闸门拒收时自愈，AddLeaf 的拒绝不在它检查范围里）。
    if(Selected != nullptr && AnchorInFeedParallel(Selected) &&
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
    // 任意叶子节点即将被摘除/释放：递增结构世代，确保画布侧按裸指针持有的
    // 扩展行选中（m_extraSelBox）及布局缓存及时作废，杜绝释放后解引用。
    ++_structGen;
    BumpEditGen();
    int i, j;
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
            if(DisplayMatrix[i][j] == p) {
                DisplayMatrix[i][j] = nullptr;
                // 类型登记跟着叶走：留下 which 就是"which 在、leaf 空"的残格，
                // 点击路径（NormalizeBoxClickSide → SelectElement）会拿它当
                // 真元件选中，直接踩空指针
                DisplayMatrixWhich[i][j] = 0;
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
    // 只清表不解引用：本函数常先于 FreeCircuit 调用，victim 可能已经/即将释放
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

// F2 drag-insert (CODESYS NWLBoxConnectorCell Up triangle): an empty extra
// input lands BEFORE extra index idx, so a new pin can be born where the user
// dropped it instead of only at the group's tail. Same capacity gate as the
// append path (BoxCanAddExtraInput covers cap<=0 and the full group).
BOOL Circuit::BoxInsertExtraInput(ElemLeaf *box, int idx)
{
    if(box == nullptr) return FALSEQ;
    const int which = LeafWhichOf(box);
    if(BoxCanAddExtraInput(which, box) == FALSEQ) return FALSEQ;
    if(idx < 0) idx = 0;
    if(idx > box->d.math.extraCount) idx = box->d.math.extraCount;
    for(int i = box->d.math.extraCount; i > idx; i--)
        memcpy(box->d.math.extraIn[i], box->d.math.extraIn[i - 1],
               sizeof(box->d.math.extraIn[i]));
    box->d.math.extraIn[idx][0] = '\0';
    box->d.math.extraCount++;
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
// 书签/断点（CODESYS BookmarkMgr / IHasModifiableBreakpoints，梯级粒度）。
// 刻意不走撤销栈：CODESYS 里书签/断点在 undo 体系之外，DeepCopy 快照会原样
// 带着走，所以 undo 一条编辑不会丢书签；反过来给书签本身做 undo 也没有意义。
//-----------------------------------------------------------------------------
int Circuit::ToggleRungBookmark(int atRung)
{
    if(atRung < 0) atRung = RungContainingSelected();
    if(atRung < 0 || atRung >= _plc->numRungs || _plc->rungs[atRung] == nullptr)
        return 0;
    ElemSubcktSeries *s = _plc->rungs[atRung];
    if(s->bookmark) {
        s->bookmark = 0;
        // 重排剩余书签编号 1..N（按梯级顺序紧凑化，删除/移动后不留空洞）
        int next = 1;
        for(int i = 0; i < _plc->numRungs; i++)
            if(_plc->rungs[i] && _plc->rungs[i]->bookmark)
                _plc->rungs[i]->bookmark = next++;
        BumpEditGen();
        return 0;
    }
    int mx = 0;
    for(int i = 0; i < _plc->numRungs; i++)
        if(_plc->rungs[i]) mx = qMax(mx, _plc->rungs[i]->bookmark);
    s->bookmark = mx + 1;
    BumpEditGen();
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
    // 新打上的断点恒为启用态；清除时一并收回禁用标志（不留下"没断点但禁用"）
    s->breakpointOff = FALSEQ;
}

void Circuit::ToggleRungBreakpointOff(int atRung)
{
    if(atRung < 0) atRung = RungContainingSelected();
    if(atRung < 0 || atRung >= _plc->numRungs || _plc->rungs[atRung] == nullptr)
        return;
    ElemSubcktSeries *s = _plc->rungs[atRung];
    if(!s->breakpoint) return;   // 没打上断点：不动（禁用一个不存在的断点没有意义）
    s->breakpointOff = s->breakpointOff ? FALSEQ : TRUEQ;
}

void Circuit::ClearAllRungBreakpoints(void)
{
    for(int i = 0; i < _plc->numRungs; i++)
        if(_plc->rungs[i]) { _plc->rungs[i]->breakpoint = FALSEQ;
                             _plc->rungs[i]->breakpointOff = FALSEQ; }
}

std::vector<int> Circuit::BreakpointRungs(void) const
{
    std::vector<int> out;
    for(int i = 0; i < _plc->numRungs; i++)
        if(_plc->rungs[i] && _plc->rungs[i]->breakpoint) out.push_back(i);
    return out;
}

//-----------------------------------------------------------------------------
// B-4: element-level breakpoints (CODESYS BreakPointList keyed by the
// element). Recursive walkers over the series/parallel tree; leaves just
// read/clear their own flag.
//-----------------------------------------------------------------------------
static BOOL LdAnyLeafBreakpoint(int which, void *any)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        if(s == nullptr) return FALSEQ;
        for(int i = 0; i < s->count; i++)
            if(LdAnyLeafBreakpoint(s->contents[i].which, s->contents[i].d.any))
                return TRUEQ;
        return FALSEQ;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        if(p == nullptr) return FALSEQ;
        for(int i = 0; i < p->count; i++)
            if(LdAnyLeafBreakpoint(p->contents[i].which, p->contents[i].d.any))
                return TRUEQ;
        return FALSEQ;
    }
    ElemLeaf *l = static_cast<ElemLeaf *>(any);
    return (l != nullptr && l->breakpoint) ? TRUEQ : FALSEQ;
}

static void LdClearLeafBreakpoints(int which, void *any)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        if(s == nullptr) return;
        for(int i = 0; i < s->count; i++)
            LdClearLeafBreakpoints(s->contents[i].which, s->contents[i].d.any);
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        if(p == nullptr) return;
        for(int i = 0; i < p->count; i++)
            LdClearLeafBreakpoints(p->contents[i].which, p->contents[i].d.any);
        return;
    }
    ElemLeaf *l = static_cast<ElemLeaf *>(any);
    if(l != nullptr) { l->breakpoint = FALSEQ; l->breakpointOff = FALSEQ; }
}

static BOOL LdAnyLeafBreakpointEnabled(int which, void *any)
{
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        if(s == nullptr) return FALSEQ;
        for(int i = 0; i < s->count; i++)
            if(LdAnyLeafBreakpointEnabled(s->contents[i].which,
                                          s->contents[i].d.any))
                return TRUEQ;
        return FALSEQ;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        if(p == nullptr) return FALSEQ;
        for(int i = 0; i < p->count; i++)
            if(LdAnyLeafBreakpointEnabled(p->contents[i].which,
                                          p->contents[i].d.any))
                return TRUEQ;
        return FALSEQ;
    }
    ElemLeaf *l = static_cast<ElemLeaf *>(any);
    return (l != nullptr && l->breakpoint && !l->breakpointOff) ? TRUEQ : FALSEQ;
}

void Circuit::ToggleElementBreakpoint(ElemLeaf *leaf)
{
    if(leaf == nullptr) return;
    leaf->breakpoint = leaf->breakpoint ? FALSEQ : TRUEQ;
    leaf->breakpointOff = FALSEQ;   // 同梯级口径：切换即回启用态
}

void Circuit::ToggleElementBreakpointOff(ElemLeaf *leaf)
{
    if(leaf == nullptr || !leaf->breakpoint) return;
    leaf->breakpointOff = leaf->breakpointOff ? FALSEQ : TRUEQ;
}

void Circuit::ClearAllElementBreakpoints(void)
{
    for(int i = 0; i < _plc->numRungs; i++)
        if(_plc->rungs[i]) LdClearLeafBreakpoints(ELEM_SERIES_SUBCKT, _plc->rungs[i]);
}

BOOL Circuit::RungHasElementBreakpoint(int rung) const
{
    if(rung < 0 || rung >= _plc->numRungs || _plc->rungs[rung] == nullptr)
        return FALSEQ;
    return LdAnyLeafBreakpoint(ELEM_SERIES_SUBCKT, _plc->rungs[rung]);
}

BOOL Circuit::RungHasEnabledElementBreakpoint(int rung) const
{
    if(rung < 0 || rung >= _plc->numRungs || _plc->rungs[rung] == nullptr)
        return FALSEQ;
    return LdAnyLeafBreakpointEnabled(ELEM_SERIES_SUBCKT, _plc->rungs[rung]);
}

//-----------------------------------------------------------------------------
// Ctrl+A（CODESYS ISupportsMultiSelection：全选当前 POU 的全部元件）。复用框选
// 的落地路径 SetBoxSelection：首项（扫描序最前）成主选中，其余进多选集。
//-----------------------------------------------------------------------------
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

// Ctrl+End（CODESYS EndOfDocument）：选中全图最后一个元件（显示矩阵按扫描序
// 的最后一个），与 Home（MoveCursorTopLeft）同一套口径、反向扫描。
BOOL Circuit::MoveCursorBottomRight(void)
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
// LD 查找/替换（CODESYS IEditorBasedFindReplace 的图形页形态：LD 没有文本
// 缓冲，搜索对象是元件实参文本）。匹配语义与 FindReplaceDialog 一致：子串 /
// 全字 / 正则 × 区分大小写。
//-----------------------------------------------------------------------------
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

// 一个叶元素的全部可搜索实参文本（顺序 = 绘制顺序近似；含 F2 扩展实参）
static void LdCollectLeafOperands(int which, ElemLeaf *l,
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
        case ELEM_CONV:     out.push_back(l->d.conv.in);
                            out.push_back(l->d.conv.out); break;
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
        case ELEM_RS:       out.push_back(l->d.rs.name);
                            if(!l->d.rs.noEN) out.push_back(l->d.rs.set);
                            out.push_back(l->d.rs.reset);
                            out.push_back(l->d.rs.q); break;
        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING:
                            out.push_back(l->d.oneShot.name); break;
        case ELEM_SHIFT_REGISTER:
                            out.push_back(l->d.shiftRegister.name); break;
        default: break;   // ST_CALL 的 mapping 是"形参=实参"复合文本，替换
                          // 有踩到形参名的风险，第一版不进搜索范围
    }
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

// 深度优先收集一个（子）电路里的全部叶元素，顺序 = 文档顺序。
static void LdWalkLeaves(int which, void *any, int rung,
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

int Circuit::WhichOfLeaf(const ElemLeaf *target) const
{
    if(target == nullptr || _plc == nullptr) return 0;
    int foundWhich = 0;
    for(int r = 0; r < _plc->numRungs && foundWhich == 0; ++r) {
        if(_plc->rungs[r] == nullptr) continue;
        LdWalkLeaves(ELEM_SERIES_SUBCKT, _plc->rungs[r], r,
                     [&](int which, ElemLeaf *l, int) {
                         if(l == target) foundWhich = which;
                     });
    }
    return foundWhich;
}

BOOL Circuit::ContainsLeaf(const ElemLeaf *target) const
{
    return WhichOfLeaf(target) != 0 ? TRUEQ : FALSEQ;
}

bool Circuit::FindOperandFrom(const QString &term, bool cs, bool regex,
                              bool whole, int startRung, bool forward,
                              int *outRung, int *outGx, int *outGy)
{
    if(term.isEmpty() || _plc->numRungs <= 0) return false;
    // 换了词/选项/方向：重置推进游标
    if(term != m_findTerm || cs != m_findCs || regex != m_findRegex
       || whole != m_findWhole || forward != m_findForward) {
        m_findTerm = term; m_findCs = cs; m_findRegex = regex;
        m_findWhole = whole; m_findForward = forward;
        m_findLeaf = nullptr; m_findRung = -1; m_findField = -1;
    }
    // 游标指向的元件可能已被撤销/删除：验证不到就重置
    if(m_findLeaf != nullptr
       && (m_findRung < 0 || m_findRung >= _plc->numRungs)) {
        m_findLeaf = nullptr; m_findRung = -1; m_findField = -1;
    }
    // 命中表：按文档顺序（梯级升序 -> 梯级内走查顺序）一次收全。正向取游标的
    // 后继、反向取前驱，到端点回绕。逐梯级单遍扫描做不到这件事 —— 每个梯级只被
    // 走一次，游标所在梯级回到起点后再也回不去，"游标之前的命中"（正向回绕、
    // 反向同梯级都在这一类）就永远找不到。
    struct Hit { int rung; ElemLeaf *leaf; int field; };
    std::vector<Hit> hits;
    for(int r = 0; r < _plc->numRungs; r++) {
        ElemSubcktSeries *s = _plc->rungs[r];
        if(s == nullptr) continue;
        LdWalkLeaves(ELEM_SERIES_SUBCKT, s, r,
            [&](int which, ElemLeaf *l, int) {
                std::vector<char *> ops;
                LdCollectLeafOperands(which, l, ops);
                for(size_t oi = 0; oi < ops.size(); oi++) {
                    if(ops[oi] != nullptr && LdOperandMatches(
                           QString::fromUtf8(ops[oi]), term, cs, regex, whole))
                        hits.push_back(Hit{r, l, (int)oi});
                }
            });
    }
    const int n = (int)hits.size();
    if(n == 0) return false;

    // 游标：上一次停下的那个字段。元件被撤销/字段被改写后它就查不到了 ——
    // 直接当"没有游标"处理（从 startRung 那一端重新起头）。
    int cursor = -1;
    for(int i = 0; i < n; i++) {
        if(hits[i].leaf == m_findLeaf && hits[i].rung == m_findRung
           && hits[i].field == m_findField) { cursor = i; break; }
    }

    int pick = -1;
    if(cursor >= 0) {
        if(n < 2) return false;  // 唯一命中：再按一次"找不到其它"
        pick = forward ? (cursor + 1) % n : (cursor - 1 + n) % n;
    } else if(forward) {
        for(int i = 0; i < n; i++)
            if(hits[i].rung >= startRung) { pick = i; break; }
        if(pick < 0) pick = 0;   // startRung 之后没有命中：回绕到文档头
    } else {
        for(int i = n - 1; i >= 0; i--)
            if(hits[i].rung <= startRung) { pick = i; break; }
        if(pick < 0) pick = n - 1;   // startRung 之前没有命中：回绕到文档尾
    }

    const Hit &h = hits[(size_t)pick];
    int gx = -1, gy = -1;
    if(!LdLeafGridAnchor(this, h.leaf, &gx, &gy)) {
        // 折叠/滚出显示矩阵：登记不进来也算命中，锚格给 -1
    }
    m_findLeaf = h.leaf; m_findRung = h.rung; m_findField = h.field;
    if(outRung) *outRung = h.rung;
    if(outGx) *outGx = gx;
    if(outGy) *outGy = gy;
    return true;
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

// "替换当前命中项"：游标（m_findLeaf + m_findField）指向 FindOperandFrom 停
// 下的那个字段。重新收集一次字段表拿 char*（游标验证保证叶还活着），把第
// m_findField 个字段整体改写。注意这里不做匹配检查 —— 匹配是查找的事，替换
// 只负责写回；也没替换查询词（防止改词后旧游标错杀），调用方先 Find 再换。
int Circuit::ReplaceCurrentHit(const QString &to)
{
    if(m_findLeaf == nullptr || m_findField < 0
       || m_findRung < 0 || m_findRung >= _plc->numRungs)
        return 0;
    // which 必须从**模型**取（WhichOfLeaf 走 rungs 树）。以前用 LeafWhichOf，
    // 那是查显示矩阵的 —— 矩阵是绘制期产物：画布还没画过、或元件折叠/滚出矩阵
    // 时查不到，替换就静默返回 0（"找得到、替换键没反应"）。
    const int which = WhichOfLeaf(m_findLeaf);
    if(which == 0) return 0;
    std::vector<char *> ops;
    LdCollectLeafOperands(which, m_findLeaf, ops);
    if(m_findField >= (int)ops.size() || ops[m_findField] == nullptr)
        return 0;
    CopyMetaText(ops[m_findField], (int)MAX_NAME_LEN, to);
    return 1;
}

//-----------------------------------------------------------------------------
// 元素级邻居链（CODESYS GfxCellBoundsList 移植）。
//
// 显示矩阵是"格级"的：一个指令盒在矩阵里占好几格。导航要的是"元素级"邻居，
// 所以先把每个叶元素在矩阵里占据的格收成一个包围盒（一条 Item），再交给
// ldnb::BuildLinks 求四邻。矩阵很小（DISPLAY_MATRIX_X_SIZE × Y_SIZE），按需
// 重建比维护失效信号更稳：布局是绘制期产物，没有可靠的结构变更通知。
//-----------------------------------------------------------------------------
void Circuit::RebuildNeighborChain(void) const
{
    _nbItems.clear();
    _nbLeaf.clear();
    _nbIndex.clear();

    const auto &dm = GetDisplayMatrix();
    for(int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; gy++) {
        for(int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; gx++) {
            ElemLeaf *leaf = dm[gx][gy];
            if(!VALID_LEAF(leaf)) continue;
            auto it = _nbIndex.find(leaf);
            if(it == _nbIndex.end()) {
                ldnb::Item item;
                item.id = (int)_nbItems.size();
                item.rect.left = item.rect.right = gx;
                item.rect.top = item.rect.bottom = gy;
                _nbIndex[leaf] = item.id;
                _nbLeaf.push_back(leaf);
                _nbItems.push_back(item);
            } else {
                ldnb::Item &item = _nbItems[it->second];
                if(gx < item.rect.left)   item.rect.left = gx;
                if(gx > item.rect.right)  item.rect.right = gx;
                if(gy < item.rect.top)    item.rect.top = gy;
                if(gy > item.rect.bottom) item.rect.bottom = gy;
            }
        }
    }

    _nbLinks = ldnb::BuildLinks(_nbItems);
}

ElemLeaf *Circuit::NeighborOf(const ElemLeaf *leaf, int dir) const
{
    if(leaf == nullptr) return nullptr;
    if(dir < NB_LEFT || dir > NB_DOWN) return nullptr;

    RebuildNeighborChain();

    auto it = _nbIndex.find(leaf);
    if(it == _nbIndex.end()) return nullptr;
    const ldnb::Links &L = _nbLinks[it->second];

    int nb = -1;
    switch(dir) {
        case NB_LEFT:  nb = L.left;  break;
        case NB_RIGHT: nb = L.right; break;
        case NB_UP:    nb = L.up;    break;
        case NB_DOWN:  nb = L.down;  break;
    }
    if(nb < 0 || nb >= (int)_nbLeaf.size()) return nullptr;
    return _nbLeaf[nb];
}

//-----------------------------------------------------------------------------
// 方向键换选中的元件。以前它同时兼着"挪插入点"：先在当前元件上从左/右（或
// 上/下）翻到另一侧，翻到头才跳到邻居，所以要两下才动一个元件。现在插入点
// 只由鼠标点中的位置决定（见 MoveCursorMouseClick），键盘选中一律落在
// SELECTED_LEFT —— 与 MoveCursorTopLeft、插入新元件之后的默认值同一个口径。
//
// 邻居从"同排/同列扫描"改为元素级四邻查询（CODESYS GetSelectable*NeighborCell
// → GfxCellBoundsList）：重叠优先、间隙次之，所以并联支路上的元件也能按几何
// 邻接跳转，而不是只能在同一显示行里挪。边界没有邻居＝不动（CODESYS FindX(cell)
// 不环绕；只有 cell==null 才环绕，那是 MoveCursorTopLeft 那条路）。
//-----------------------------------------------------------------------------
void Circuit::MoveCursorKeyboard(int keyCode)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) {
        MoveCursorTopLeft();
        return;
    }

    int dir = -1;
    switch(keyCode) {
        case VK_LEFTQ:  dir = NB_LEFT;  break;
        case VK_RIGHTQ: dir = NB_RIGHT; break;
        case VK_UPQ:    dir = NB_UP;    break;
        case VK_DOWNQ:  dir = NB_DOWN;  break;
        default:        return;
    }

    // 注释横贯整行，没有左右邻居可言（沿用旧口径；几何上它左右总能捞到
    // 别的行的元件，那对用户是噪声）。
    if(SelectedWhich == ELEM_COMMENT && (dir == NB_LEFT || dir == NB_RIGHT))
        return;

    // Shift+方向 = 扩展选择（CODESYS MoveToCell 读 Control.ModifierKeys，
    // 把 bShift 交给 CellSelectionHandler）。
    if(_isShift) {
        ExtendSelectionDir(dir);
        return;
    }

    ElemLeaf *nb = NeighborOf(Selected, dir);
    if(nb == nullptr) return;

    int gx, gy;
    if(!FindLeafAnchor(nb, &gx, &gy)) return;
    SelectElement(gx, gy, SELECTED_LEFT);
}

//-----------------------------------------------------------------------------
// Shift+方向 = 扩展选择。与 CODESYS MoveToCell(bShift) 一致：焦点前移到邻居，
// 原选中项留在选区里（这里落在 MultiSel，渲染/删除都取"主选中 ∪ MultiSel"）。
// SelectElement 会清多选，所以先把旧选区收下来，落地后再并回去。
//-----------------------------------------------------------------------------
BOOL Circuit::ExtendSelectionDir(int dir)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) return FALSEQ;
    if(SelectedWhich == ELEM_COMMENT && (dir == NB_LEFT || dir == NB_RIGHT))
        return FALSEQ;

    ElemLeaf *nb = NeighborOf(Selected, dir);
    if(nb == nullptr) return FALSEQ;

    int gx, gy;
    if(!FindLeafAnchor(nb, &gx, &gy)) return FALSEQ;

    ElemLeaf *prev = Selected;
    const int prevWhich = SelectedWhich;

    // 旧多选先抄一份：SelectElement 内部 ClearMultiSelection 会把 victim 的
    // 选中态还原，落地后要按原样补回去。
    std::map<ElemLeaf *, int> keep = MultiSel;
    if(prev != nullptr) keep[prev] = prevWhich;

    SelectElement(gx, gy, SELECTED_LEFT);

    for(const auto &kv : keep) {
        if(kv.first == nullptr || kv.first == Selected) continue;
        MultiSel[kv.first] = kv.second;
        kv.first->selectedState = SELECTED_LEFT;
    }
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// CODESYS 式属性框：触点/线圈名是一个实例名时（定时器/计数器元件），codegen
// 直接读它的 $name_bit 完成位（见 intcode.cpp CollectTimerCounterNames），
// 该名字不进工程变量符号表。属性框提交前据此跳过"未声明变量"校验——
// 与旧版 "Timer pin/Counter pin" 来源单选同一口径。
//-----------------------------------------------------------------------------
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
                Selected->d.rs.q, Selected->d.rs.name,
                Selected->d.rs.noEN ? TRUEQ : FALSEQ);
            break;

        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING: {
            // CODESYS R_TRIG/F_TRIG：可配置的只有实例名（框体上方显示、产码
            // 状态键 $trig_ 按它命名）。与 JMP/LBL 同款单栏对话框。
            char *name = Selected->d.oneShot.name;
            char *dests[1] = { name };
            Dialogs::ShowSimpleDialog(
                Lang::Tr(SelectedWhich == ELEM_ONE_SHOT_RISING ? "R_TRIG" : "F_TRIG"),
                1, { Lang::Tr("实例名（框体上方显示）:") }, 0, 0xFFFFFFFFu,
                0xFFFFFFFFu, dests);
            break;
        }

        case ELEM_JMP:
        case ELEM_LBL: {
            // 跳转线圈/标签：单行名字对话框（标签名，如 L1）
            char *name = Selected->d.jmp.name;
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

        case ELEM_CONV:
            Dialogs::ShowConvDialog(Selected->d.conv.src, Selected->d.conv.dst,
                                    Selected->d.conv.in, Selected->d.conv.out);
            break;

        case ELEM_EXEC:
            Dialogs::ShowExecBoxDialog(Selected);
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
    int gx = GxAtPx(x, gy);   // 可变列宽：像素 → 逻辑列过梯级的列表

    // 显示表之外的像素：那里没有登记过任何单元，读表就是把表外内存当 ElemLeaf 指针。
    if(gx < 0 || gy < 0 || gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE)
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
            // 用户自定义 FB/函数（工程或源码级库里的 POU）：双击进入它的源码
            // 编辑页（宿主经 OpenPouSource 钩子判定；内建标准/扩展库 POU 打不
            // 开，退回参数映射对话框）。右键菜单"编辑源码（到下一层）"与
            // "参数映射…"分别走 MNU_ST_CALL_OPEN_SOURCE / MNU_ST_CALL_EDIT_PARAMS。
            if(DisplayMatrixWhich[gx][gy] == ELEM_ST_CALL &&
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
// 框外实参方块（TON 的 PT、运算块的输出变量方块等）双击的落点：这些方块由
// DrawInsnBox 画在显示矩阵登记格之外，按格命中不了；调用方（DrawWidget）从
// 绘制期登记的命中表拿到元件指针，这里反查锚格、选中它，再走既有的
// EditSelectedElement 对话框链路。
//-----------------------------------------------------------------------------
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
    int gx0 = GxAtPx(x, gy0);   // 可变列宽：像素 → 逻辑列过梯级的列表

    int gx = gx0;
    int gy = gy0 /*+ ScrollYOffset*/;

    // 同上：落在显示表之外（宽梯级被截到 32 列后，右边那段像素）不选任何东西。
    if(gx < 0 || gy < 0 || gx >= DISPLAY_MATRIX_X_SIZE || gy >= DISPLAY_MATRIX_Y_SIZE)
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
        // 点击在走线/空白格：把光标定位到同一行最近的元件上（左侧→
        // SELECTED_RIGHT，右侧→SELECTED_LEFT），即以点击处为插入点，
        // 之后用工具栏/菜单的插入触点、指令等命令在该点插入。
        //（走线自身的高亮选中在 DrawWidget 里按像素走线段做，见 DrawSelectedWire）
        MoveCursorNear(gx, gy);
    }
}

//-----------------------------------------------------------------------------
// Place the cursor as near to the given point on the grid as possible. Used
// after deleting an element, for example.
//-----------------------------------------------------------------------------
void Circuit::MoveCursorNear(int gx, int gy)
{
    int out = 0;

    // 第一遍只看本行：同行有元件就绝不跳到别的行走 —— 在下面那条线上点的
    // 光标被挪到上面一行的元件（CODESYS 从不这么干），之后的插入/编辑全跟着
    // 跑错行，是"明明在下面按、元件却挂到上边"的另一半来源。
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

    // 第二遍：本行彻底没有元件，才向上下找最近的（方位语义与从前一致）
    for(out = 0; out < 8; out++) {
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
    }

    MoveCursorTopLeft();
}

//-----------------------------------------------------------------------------
// 拉线连接（CODESYS 式）：显示矩阵 (gx,gy) 处可参与连接的叶元素。
// 排除空白格、走线填充格、注释与占位符。
//-----------------------------------------------------------------------------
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
// 在电路树中递归定位叶 seek 的直接父容器与下标。
//-----------------------------------------------------------------------------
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
// 叶元素在显示矩阵中的锚点：按行优先扫描，取最上、最左的登记格
// （指令方块占多行多列，注释占整行）。
//-----------------------------------------------------------------------------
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
// 定位：容器下标链 -> 叶元素（交叉引用 / 编译诊断的"跳到那个元件"）。
// 下标语义与梯形图 JSON 的 Leafs[j] 完全一致 —— SaveElemToBuffer 就是按
// contents[] 顺序写 Leafs[] 的，交叉引用索引也是按同一套下标遍历 JSON 的，
// 所以两边不需要各自维护一套"第几个元件"的约定。
// 占位/填充/注释不是"能指给人看的元件"，一律跳过（与 VALID_LEAF 同口径）。
//-----------------------------------------------------------------------------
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
        return nullptr;   // 叶元素没有子容器
    }
    if(n == 1) return FirstRealLeafIn(childWhich, child);
    return LeafByPathIn(childWhich, child, steps + 1, n - 1);
}

//-----------------------------------------------------------------------------
// 批BO：断点 key 的唯一拼法（**产**侧），与上面的读侧 LeafByPathIn /
// SelectElementByPath 同一套下标：每一层记 contents[] 的槽号，槽号把占位/注释
// 这些不产码的空位也数进去（读侧本来就是按槽号跳的），所以两边不必各自维护
// 一份"第几个元件"的约定。真实元件才发 key。
// 每级另发一条梯级级 key（"R<级>"），命中本级产码的第一条 Op —— 与
// IntCodeBuilder::rungFirstOpPc 用的是同一个作用域，仿真与设备因此停在同一条。
// **禁用的网络整级跳过**：它不产码（GenerateIntermediateCode 直接 continue），
// 没有任何 pc 可以归属；本地仿真那边也因 rungFirstOpPc=-1 而不停，两边同形。
//-----------------------------------------------------------------------------
static void CollectBpKeysIn(int which, void *any, const char *rungKey,
                            const std::string &chain, int rung,
                            std::vector<LdBpKey> *out)
{
    if(any == nullptr) return;
    if(which == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
        for(int i = 0; i < s->count; i++) {
            std::string next = chain.empty() ? std::to_string(i)
                                             : chain + "." + std::to_string(i);
            CollectBpKeysIn(s->contents[i].which, s->contents[i].d.any,
                            rungKey, next, rung, out);
        }
        return;
    }
    if(which == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
        for(int i = 0; i < p->count; i++) {
            std::string next = chain.empty() ? std::to_string(i)
                                             : chain + "." + std::to_string(i);
            CollectBpKeysIn(p->contents[i].which, p->contents[i].d.any,
                            rungKey, next, rung, out);
        }
        return;
    }
    if(!IsRealLeafKind(which)) return;
    out->push_back(LdBpKey{std::string(rungKey) + "/" + chain, rung,
                           static_cast<ElemLeaf *>(any)});
}

BOOL Circuit::MoveCursorToNetworkEdge(BOOL first)
{
    int rung = -1, parentWhich = 0, index = 0, which = 0;
    void *parent = nullptr;
    if(Selected == nullptr || Selected->selectedState == SELECTED_NONE) return FALSEQ;
    if(!LocateLeaf(Selected, &rung, &parentWhich, &parent, &index, &which)) return FALSEQ;

    std::vector<LdBpKey> keys;
    LdCollectBreakpointKeys(_plc, &keys);
    ElemLeaf *pick = nullptr;
    for(const LdBpKey &k : keys) {
        if(k.rung != rung || k.leaf == nullptr) continue;
        if(first) { pick = k.leaf; break; }   // DFS 序第一个
        pick = k.leaf;                        // DFS 序最后一个：一路覆盖到最后一条
    }
    if(pick == nullptr) return FALSEQ;
    int gx = 0, gy = 0;
    if(!FindLeafAnchor(pick, &gx, &gy)) return FALSEQ;
    // 精确入口（与 SelectElementByPath 同一处）：MoveCursorNear 是"按格就近解析"，
    // 落点不一定是这一枚，首尾定位靠它就会停到邻居身上。
    SelectElement(gx, gy, SELECTED_LEFT);
    ScrollSelectedIntoViewAfterNext();   // 网络可能整段在视口外（对侧 Home/End 会滚过去）
    return TRUEQ;
}

void LdCollectBreakpointKeys(PlcProgram *plc, std::vector<LdBpKey> *out)
{
    if(plc == nullptr || out == nullptr) return;
    out->clear();
    for(int i = 0; i < plc->numRungs && i < MAX_RUNGS; i++) {
        if(plc->rungs[i] == nullptr || plc->rungs[i]->disabled) continue;
        char rungKey[16];
        snprintf(rungKey, sizeof(rungKey), "R%d", i + 1);
        out->push_back(LdBpKey{std::string(rungKey), i, nullptr});
        CollectBpKeysIn(ELEM_SERIES_SUBCKT, plc->rungs[i], rungKey,
                        std::string(), i, out);
    }
}

// 元件名写入：截断到容器长度-1，与 CopyMetaText 同口径（空名不写，保留默认）
static void SetLeafOperandName(char *dst, size_t n, const char *name)
{
    if(name == nullptr || name[0] == '\0') return;
    strncpy(dst, name, n - 1);
    dst[n - 1] = '\0';
}

BOOL Circuit::AddOperandAtCursor(const char *name)
{
    if(name == nullptr || name[0] == '\0') return FALSEQ;
    // 两个闸门都开（最常见的"在线圈前面加一个触点"）时优先触点：拖变量进来十有
    // 八九是想加一个条件，而不是改输出。只有触点插不进（光标在梯级末端）才插线圈。
    const bool asCoil = !CanInsertOther && CanInsertEnd;
    if(!CanInsertOther && !CanInsertEnd) {
        LdUtil::Error(Lang::Tr("这个位置放不下元件：先点一下梯级里的空位，或换个落点再拖。"));
        return FALSEQ;
    }
    // 四个字段都要显式给：AllocLeaf 是裸 malloc，漏一个就是随机值
    //（load 路径那边专门为"残留的沿标志"写过一条注释，是同一个坑）
    ElemLeaf *c = AllocLeaf();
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
        // 闸门说"能插"、落到 AddLeaf 却失败：光标其实不在可插入的格上（没有画布
        // 布局时就是这种情形）。**不能静默返回假** —— 拖了一下什么都没发生，
        // 用户只能猜。给一句能照做的提示。
        LdUtil::Error(Lang::Tr("这个位置放不下元件：先点一下梯级里的空位，或换个落点再拖。"));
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
    // 命不中多半是"布局还没算"（显示矩阵空着），而不是路径非法：挂起来，
    // 下一帧布局完成后 ApplyPendingSelection 再试一次。路径真错时它会再失败
    // 一次，代价只是白试一轮 —— 比"第一次点不动、要再点一次"好。
    _pendSelRung = rung;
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
        if(*p < '0' || *p > '9') return FALSEQ;   // 只认下标链，别的都是坏输入
        int v = 0;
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
    // SelectElement 自带"滚到可见"（发 ScrollSelectedIntoViewAfterNext）
    SelectElement(gx, gy, SELECTED_LEFT);
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 拉线连接校验：不修改结构，只返回 WIRE_* 代码。
//-----------------------------------------------------------------------------
// 一个子电路里还剩几个真实元件（串联/并联递归；任何真实叶记 1）。跨梯级搬并联
// 支路前用它兜底：搬完不能剩零个元件，否则程序里会多出一个空网络。
static int CountLeavesIn(void *any, int which)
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
    BOOL keepSrc, BOOL wireStart, BOOL parallelSpot)
{
    if(!src || !dst) return WIRE_INVALID;
    // 线起手时 src 只是"起手格就近解析出的元件"，落点解析出同一个元件完全可能
    //（比如落在并联复接点、该元件自己的线端格上）——这正是"在该元件旁拉出新
    // 支路"的手势，不能当"自己并自己"拒掉。元件起手是移动语义，src==dst 无意义。
    if(!wireStart && src == dst) return WIRE_INVALID;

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
        // 跨梯级：拉线手势一律不许（那是"在同一个网络里接线"，控制点吸附本身
        // 也只认源梯级）；元件本体拖动允许 —— CODESYS 语义里把一个元件从别的
        // 网络拖到目标元件上/下方，就是在目标网络里长出一条并联支路。唯一的
        // 兜底：别把源梯级搬空（搬完零个元件会留下一个空网络）。
        if(allowCrossRung == FALSEQ) return WIRE_CROSS_RUNG;
        if(keepSrc == FALSEQ &&
           CountLeavesIn(_plc->rungs[sr], ELEM_SERIES_SUBCKT) <= 1)
            return WIRE_CROSS_RUNG;
        // 显示行是梯级内的编号，跨梯级谈不上"同一能量行"，跳过下面的同排判断
    } else {
        // 锚点同一显示行：元件起手＝已在一条能量线上（隐式串联），无需拉线；
        // 线起手＝"在该元件旁新建并联触点支路"的正常手势，放行（方位由落地按
        // 几何给，同排落点挂下方）。
        // parallelSpot (dragging an element body onto the △▽ parallel zone): allow same-row too -- landing
        // detaches src from the chain and wraps it as dst's parallel leg, after which src sits on another
        // display row; refusing same-row made element-to-element parallel drags within one row always
        // blocked (user-observed: "parallel select doesn't work"). The toolbox/variable-table drop path
        // (CanInsertAtSpot) already allowed △▽, so both drop entries now share one rule.
        int sgx, sgy, dgx, dgy;
        if(!wireStart && !parallelSpot && FindLeafAnchor(src, &sgx, &sgy) &&
            FindLeafAnchor(dst, &dgx, &dgy) && sgy == dgy)
        {
            return WIRE_SAME_ROW;
        }
    }
    if(dpw == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(dp);
        if(p->count >= (MAX_ELEMENTS_IN_SUBCKT-1)) return WIRE_INVALID;
    }
    // 喂养并联的收口：**腿成员**接受 —— 落地原地包一层并联（腿序/引脚对号不变，
    // 见 InsertAsParallelTo），就是 CODESYS 里在引脚支路网络上拉线绕过触点的手势；
    // **方块本体**不接受（多挂一条腿没有引脚可接，只能画成悬空行）。判在这里＝
    // 预览（元件拖动 / 拉线的落点判据）与落地（InsertAsParallelTo）同一口径，
    // 不会"预览说绿、落地没反应"。
    if(AnchorInFeedParallel(dst) && !IsBareFeedLegElem(dst)) return WIRE_INVALID;
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 拉线连接：把 src 摘下并插为 dst 的并联支路（above=TRUE 落在 dst 上方）。
// 结构重构全部复用既有原语（摘除 + CollapseUnnecessarySubckts + 并联包裹），
// src 元素指针直接搬移（深拷贝不需要，原元素不释放）。
//-----------------------------------------------------------------------------
int Circuit::ConnectLeavesInParallel(ElemLeaf *src, ElemLeaf *dst, BOOL above,
    BOOL allowCrossRung, BOOL keepSrc, BOOL parallelSpot)
{
    int rc = WireConnectProbe(src, dst, allowCrossRung, keepSrc,
                              FALSEQ, parallelSpot);
    if(rc != WIRE_OK) return rc;

    int srcRung, srcParentWhich, srcIndex, srcWhich;
    void *srcParent = nullptr;
    if(!LocateLeaf(src, &srcRung, &srcParentWhich, &srcParent, &srcIndex, &srcWhich))
        return WIRE_INVALID;

    // 撤销点由命令层负责（maincontrols 的拖线路径在调用前 UndoRemember）

    // 1) 从原父容器摘除 src（保留元素本体，不释放）
    ForgetFromGrid(src);
    if(srcParentWhich == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(srcParent);
        memmove(&s->contents[srcIndex], &s->contents[srcIndex+1],
            (s->count - srcIndex - 1)*sizeof(s->contents[0]));
        (s->count)--;
    } else {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(srcParent);
        // 摘掉的若是喂养支路的腿、且这条腿就此空掉：先把该引脚的 $wf_ 还原成实参
        //（Ctrl+K 的逆），与删除路径（DeleteOneSelected）同一判据。不还原，并联塌回
        // 串联后那个喂养位再没人写 —— 复位等输入从此永远读不到。
        if(LegEmptiesWithout(p, srcIndex, src)) UnfeedPinForRemovedLeg(p, srcIndex);
        memmove(&p->contents[srcIndex], &p->contents[srcIndex+1],
            (p->count - srcIndex - 1)*sizeof(p->contents[0]));
        (p->count)--;
    }
    // 2) 收拢摘除后出现的单成员子电路（如空出的分支）
    while(CollapseUnnecessarySubckts(ELEM_SERIES_SUBCKT, _plc->rungs[srcRung]))
        ;

    // 3)+4)+5) 插为 dst 的并联支路并选中
    return InsertAsParallelTo(src, srcWhich, dst, above) ? WIRE_OK : WIRE_INVALID;
}

//-----------------------------------------------------------------------------
// 把 newLeaf 插为 dst 的并联支路（above=TRUE 落在 dst 上方）并选中 newLeaf。
// dst 父链可能刚经历过收拢，故重新定位后再插入。
//-----------------------------------------------------------------------------
BOOL Circuit::InsertAsParallelTo(ElemLeaf *newLeaf, int newWhich, ElemLeaf *dst,
    BOOL above)
{
    // 喂养并联：**腿成员**可以挂（原地包一层并联，腿序与引脚对号不变，见下面的
    // wrap 分支）；**方块本体**（末位）仍拒绝 —— 在它旁边加成员会多出一条没有
    // 引脚可接的腿，绘制只能画成悬空行。预览已在 WireConnectProbe /
    // CanInsertAtSpot 里同步。
    if(AnchorInFeedParallel(dst) && !IsBareFeedLegElem(dst)) return FALSEQ;
    int dstRung, dstParentWhich, dstIndex, dstWhich;
    void *dstParent = nullptr;
    if(!LocateLeaf(dst, &dstRung, &dstParentWhich, &dstParent, &dstIndex, &dstWhich))
        return FALSEQ;

    if(dstParentWhich == ELEM_SERIES_SUBCKT) {
        // dst 在串联电路中：原地包一层并联 [newLeaf, dst]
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
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(dstParent);
        ElemLeaf *feedBox = nullptr;
        int feedWhich = 0;
        if(IsParallelFeedMode(p, &feedBox, &feedWhich) && dstIndex < p->count - 1) {
            // 喂养并联的腿成员：把这条腿的内容原地包一层并联 [newLeaf ∥ 腿内容]。
            // 直接当成员插（下面的 memmove 分支）会多出一条没有喂养引脚的腿
            //（绘制只能画成悬空行，正是原来拦下的账）；包一层则腿序、引脚对号、
            // 末位方块全不动 —— 这正是 CODESYS 在引脚支路网络上拉线绕过触点
            //（InsertParallelBranch 的 "???" 分支）的同构表达。并联成员位存不了
            // nested 并联（存读只认 series/leaf），所以外面再套一层单成员串联
            // ——与 FPAR 腿里本来就有的 SER[PAR…] 形状同款。
            ElemSubcktParallel *inner = AllocSubcktParallel();
            inner->count = 2;
            int t = above ? 0 : 1;
            inner->contents[t].which = newWhich;
            inner->contents[t].d.leaf = newLeaf;
            inner->contents[1-t] = p->contents[dstIndex];
            ElemSubcktSeries *wrap = AllocSubcktSeries();
            wrap->count = 1;
            wrap->contents[0].which = ELEM_PARALLEL_SUBCKT;
            wrap->contents[0].d.parallel = inner;
            p->contents[dstIndex].which = ELEM_SERIES_SUBCKT;
            p->contents[dstIndex].d.series = wrap;
        } else {
            // dst 直接是并联成员：newLeaf 作为相邻分支插入
            int j = dstIndex + (above ? 0 : 1);
            memmove(&p->contents[j+1], &p->contents[j],
                (p->count - j)*sizeof(p->contents[0]));
            p->contents[j].which = newWhich;
            p->contents[j].d.leaf = newLeaf;
            (p->count)++;
        }
    }

    // 光标跟随新元件，刷新菜单可用性
    Selected = newLeaf;
    SelectedWhich = newWhich;
    newLeaf->selectedState = SELECTED_LEFT;
    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 在锚点元件旁挂一条新触点支路（常开触点，默认名留空即 ??? 占位，与工具箱插入
// 一致）。这是扁平梯级上创建第一条并联支路的“拉线到空白处”手势。
//-----------------------------------------------------------------------------
int Circuit::AddContactBranchAt(ElemLeaf *anchor, BOOL above)
{
    if(!anchor) return WIRE_INVALID;
    // 喂养并联的收口：腿成员允许（落地原地包一层并联，腿序/引脚对号不变，见
    // InsertAsParallelTo —— CODESYS 里在引脚支路网络上加并联分支的同构表达）；
    // 方块本体照旧拒绝。
    if(AnchorInFeedParallel(anchor) && !IsBareFeedLegElem(anchor)) {
        LdUtil::Error(Lang::Tr(
            "这里不能加并联支路：这是喂养并联（BOOL 参数变连线），支路必须"
            "与方块输入引脚一一对应。请点选引脚上的线按 Ctrl+K 插入触点。"));
        return WIRE_INVALID;
    }

    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = FALSEQ;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;

    // 撤销点由命令层负责（maincontrols 的拖线路径先 UndoRemember，菜单路径走
    // CHANGING_PROGRAM）—— 这里再压一次会让一次插入压两个快照，用户按一次
    // Ctrl+Z 看着"没反应"，要按两次才能退回上一步。
    if(!InsertAsParallelTo(c, ELEM_CONTACTS, anchor, above)) {
        UiPort::CheckFree(c);
        return WIRE_INVALID;
    }
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 在锚点元件旁挂一条纯短接支路：ELEM_SHORT 在编译期就是"直通"（intcode 里
// 不发任何 Op），所以这条支路等价于 CODESYS 里从网络线拉到网络线的那根连线。
//-----------------------------------------------------------------------------
int Circuit::AddShortBranchAt(ElemLeaf *anchor, BOOL above)
{
    if(!anchor) return WIRE_INVALID;
    // 喂养并联不接受新成员（同 AddLeaf 的拦截，理由见 AnchorInFeedParallel）
    if(AnchorInFeedParallel(anchor)) {
        LdUtil::Error(Lang::Tr(
            "这里不能加并联支路：这是喂养并联（BOOL 参数变连线），支路必须"
            "与方块输入引脚一一对应。请点选引脚上的线按 Ctrl+K 插入触点。"));
        return WIRE_INVALID;
    }

    // 撤销点由命令层负责（同 AddContactBranchAt）
    ElemLeaf *s = AllocLeaf();
    if(!InsertAsParallelTo(s, ELEM_SHORT, anchor, above)) {
        UiPort::CheckFree(s);
        return WIRE_INVALID;
    }
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 网络菜单：以光标选中的元件为锚点插一条并联触点支路（CODESYS 的"插入分支/
// 在上面插入分支/插入并联上下触点"，过去只有鼠标拉线一个入口）。
//-----------------------------------------------------------------------------
int Circuit::InsertBranchHere(BOOL above, BOOL negated)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) {
        LdUtil::Error(Lang::Tr("请先选中一个元件，再在其上/下插入并联支路。"));
        return WIRE_INVALID;
    }
    int gx, gy;
    if(!FindSelected(&gx, &gy)) {
        LdUtil::Error(Lang::Tr("无法定位选中元件。"));
        return WIRE_INVALID;
    }
    ElemLeaf *anchor = ConnectableLeafAt(gx, gy);
    if(!anchor) anchor = Selected;
    // 喂养并联的收口：腿成员允许（原地包一层并联，见 InsertAsParallelTo）；
    // 方块本体照旧拒绝。
    if(AnchorInFeedParallel(anchor) && !IsBareFeedLegElem(anchor)) {
        LdUtil::Error(Lang::Tr(
            "这里不能加并联支路：这是喂养并联（BOOL 参数变连线），支路必须"
            "与方块输入引脚一一对应。请点选引脚上的线按 Ctrl+K 插入触点。"));
        return WIRE_INVALID;
    }

    ElemLeaf *c = AllocLeaf();
    c->d.contacts.name[0] = '\0';
    c->d.contacts.negated = negated;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;

    // 撤销点由命令层负责（同 AddContactBranchAt：两个菜单入口都走 CHANGING_PROGRAM）
    if(!InsertAsParallelTo(c, ELEM_CONTACTS, anchor, above)) {
        UiPort::CheckFree(c);
        return WIRE_INVALID;
    }
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// CODESYS 式插入点（元件本体拖动 / 工具箱·变量表拖放的落点）：只读探测。
// 几何与 MoveCursorNear 逐条对应 —— 由近到远看 左/右/上/下，out==1 时再看右侧
// 直通 —— 这样"预览说绿 ⇒ 松手真落在那里"两边天然一致：LEFT/RIGHT 的落地就是
// DragMoveSelectedElement 内部再走一遍 MoveCursorNear 的同一套锚定。
//-----------------------------------------------------------------------------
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
    // 命中回调：目标格 (hx,hy) + 插入方位（新元件落在目标元件的哪一侧）
    auto hit = [&](int hx, int hy, int state) -> BOOL {
        if(pTarget) *pTarget = DisplayMatrix[hx][hy];
        if(pState) *pState = state;
        if(pAnchorGx) *pAnchorGx = hx;
        if(pAnchorGy) *pAnchorGy = hy;
        return TRUEQ;
    };
    // 与 MoveCursorMouseClick 同款：鼠标正落在目标元件格内时按格内左/右半区
    // 决定插到之前还是之后（元件右侧接线区点击 → LEFT，左侧 → RIGHT 太反直觉，
    // 故与点击选元件同一口径：偏左半 → LEFT、偏右半 → RIGHT）。没有鼠标
    // 横坐标（cursorX<0，如变量表键盘路径）时退回 SELECTED_RIGHT。
    if(VALID_LEAF(DisplayMatrix[gx][gy])) {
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
            // 与 MoveCursorNear 同款：右侧可能隔很远才有收尾元件（线圈等）
            for(int across = 1; gx+across < DISPLAY_MATRIX_X_SIZE; across++) {
                if(VALID_LEAF(DisplayMatrix[gx+across][gy]))
                    return hit(gx+across, gy, SELECTED_LEFT);
                if(!DisplayMatrix[gx+across][gy]) break;
            }
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// 该类型走哪个插入闸门：逐个对照各 AddXxx 入口的守卫（上面那一串
// if(!CanInsertOther/End) return —— 新增插入类型时两处同步）。
//-----------------------------------------------------------------------------
static BOOL NeedsInsertEndGate(int which)
{
    // 与各 AddXxx 入口的 CanInsertEnd / CanInsertOther 守卫保持同源：
    // 只有真正的梯级终结符（线圈/RES/JMP/LBL/RET/CTC）要求 CanInsertEnd；
    // 运算/传送/RS/执行块等均已改为 CanInsertOther，允许插在串联中间。
    switch(which) {
    case ELEM_COIL:
    case ELEM_RES:
    case ELEM_JMP:
    case ELEM_LBL:
    case ELEM_RET:
    case ELEM_CTC:
        return TRUEQ;
    default:
        // 其余（触点/定时器/比较/运算/传送/RS/执行块/转换/伺服/ST_CALL…）走 CanInsertOther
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
        // 并联方位不看 END/OTHER 闸门：两条落地路径都与它无关 —— 元件拖动走
        // DragMoveToParallel（约束在 WireConnectProbe：同梯级、不同显示行，
        // 由 DrawWidget 侧按拖动源补充），工具箱/变量表走 InsertLeafAsParallelTo
        //（任何真实叶都能挂）。照闸门判会把"真能插"的并联落点标成 ⛔。
        // 例外：喂养并联的**方块本体**连"并联腿"也挂不上（InsertAsParallelTo
        // 会拒），预览要照落地口径给 ⛔，不能放行之后什么都不发生。腿成员可以
        // 挂（原地包一层并联，见 InsertAsParallelTo）。
        if(AnchorInFeedParallel(target) && !IsBareFeedLegElem(target)) return FALSEQ;
        return TRUEQ;
    }

    // 临时把选中指向这个插入点问一次闸门（WhatCanWeDoFromCursorAndTopology 只看
    // Selected / SelectedWhich / selectedState 三者），随后把现场完整恢复 ——
    // 预览阶段不该产生"移动光标/改选中"的副作用。末尾按恢复后的现场再算一次，
    // 菜单使能不会停在试探态上。
    ElemLeaf *savedSel = Selected;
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
    // 元件本体拖动是允许跨梯级的（把别处的元件拖到目标上/下方当并联支路）；
    // 复制不动源元件，keepSrc=copy —— 跨梯级复制不会把源梯级搬空。
    // parallelSpot=TRUEQ: same-row allowed too (src and dst on one display row) -- landing detaches src
    // from the chain and wraps it as dst's parallel leg, matching the preview (ProbeSpot's △▽ rule).
    if(WireConnectProbe(src, dst, TRUEQ, copy, FALSEQ, TRUEQ) != WIRE_OK)
        return FALSEQ;

    if(copy == FALSEQ)
        return ConnectLeavesInParallel(src, dst, above, TRUEQ, FALSEQ,
                                       TRUEQ) == WIRE_OK;

    // 复制：克隆一份再挂上去（源保持不动）。序列化→反序列化沿用剪贴板载荷，
    // 与 PasteElement 同一条路；重名避让对克隆件同样生效。
    int agx = 0, agy = 0;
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
    // 接管 leaf 的所有权（失败时在这里释放，调用方不再持有）
    if(!InsertAsParallelTo(leaf, which, target, above)) {
        UiPort::CheckFree(leaf);
        return FALSEQ;
    }
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 选中 ST_CALL 指令盒的映射维护：
//   UpdateStCallParams —— 按 ST 目录里当前的形参表剔除已不存在的形参；新形参
//     **不预填**实参（空 = 未连接，连接关系只在用户显式填值后存在）；
//   PruneStCallParams —— 只剔除实参为空的映射项。
// 两者都只动 mapping 字符串，不改电路拓扑。返回改动条数，-1 表示不适用。
//-----------------------------------------------------------------------------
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

// 定长字段的安全写入（就地编辑写回用）：字段是**字节**容量（MAX_NAME_LEN），
// 操作数名可以有中文（UTF-8 3 字节/字）—— 直接 QString::left(127) 再 toUtf8()
// 可能写出 381 字节，溢出缓冲区。这里按字节收敛，且只在字符边界上截（不许把
// 一个汉字切成半个，那会写出非法 UTF-8）。
static void LdWriteCapped(char *field, int capBytes, const QString &s)
{
    QString t = s;
    while(!t.isEmpty() && t.toUtf8().size() > capBytes - 1)
        t.chop(1);
    const QByteArray utf8 = t.toUtf8();
    memset(field, 0, static_cast<size_t>(capBytes));
    memcpy(field, utf8.constData(), static_cast<size_t>(utf8.size()));
}

int Circuit::UpdateStCallParams()
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL ||
        Selected->selectedState == SELECTED_NONE)
    {
        LdUtil::Error(Lang::Tr("请先选中一个 ST 指令盒。"));
        return -1;
    }
    ElemLeaf *box = Selected;
    const QString pou = QString::fromUtf8(box->d.stCall.pou);
    if(pou.isEmpty()) {
        LdUtil::Error(Lang::Tr("该指令盒尚未配置 POU，请先双击完成配置。"));
        return -1;
    }
    const QList<StCallPouInfo> cat = EditorServices::GetStCallCatalog();
    const StCallPouInfo *info = nullptr;
    for(int i = 0; i < cat.count(); i++) {
        if(cat[i].name == pou) { info = &cat[i]; break; }
    }
    if(!info) {
        LdUtil::Error(Lang::Tr("ST 目录中找不到该 POU，无法更新形参。"));
        return -1;
    }

    QMap<QString, QString> m = SplitStCallMapping(box->d.stCall.mapping);
    QSet<QString> formals;
    int changed = 0;
    // 新形参一律**不预填实参**（空 = 未连接，IEC 语义；默认值由 POU 的形参声明
    // 给出）。历史上功能块输入会预填 "$wf_<实例>_<形参>" 这个喂养临时的 —— 没人
    // 喂养时它恒 0，等于把"默认值"静默换成 0。喂养照样能加：那个位由
    // AddStCallInputBranch 现取现填。
    const auto addFormals = [&](const QStringList &list) {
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
        LdUtil::Error(Lang::Tr("ST_CALL 映射总长超限，更新未应用。"));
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
        LdUtil::Error(Lang::Tr("请先选中一个 ST 指令盒。"));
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

// 选中的 ST_CALL 的被调 POU 名：右键"编辑源码（到下一层）"取钩子参数用。
// 无选中、选中的不是 ST_CALL 或盒子还没配置过 POU 都返回空串。
QString Circuit::SelectedStCallPou(void) const
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL) return QString();
    return QString::fromUtf8(Selected->d.stCall.pou);
}

// 切换选中 ST_CALL 的"隐藏默认参数"显示开关（方块只画带实参的形参行）。
// 纯显示属性，但随元件落盘/可撤销 —— 所以照改程序的规矩走 UndoRemember。
int Circuit::ToggleStCallHideDefault(void)
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL ||
        Selected->selectedState == SELECTED_NONE)
    {
        LdUtil::Error(Lang::Tr("请先选中一个 ST 指令盒。"));
        return -1;
    }
    UndoRemember();
    ElemLeaf *box = Selected;
    box->d.stCall.hideUnused = box->d.stCall.hideUnused ? FALSEQ : TRUEQ;
    return box->d.stCall.hideUnused ? 1 : 0;
}

// 设置输出连接（CODESYS: Set Output Connection / Ctrl+W）：选调用盒的哪个
// BOOL 输出引脚当作本级梯级的能量去向。可选项只有 BOOL 输出引脚 —— 输出连接
// 就是本级能量，非 BOOL 引脚在这里没有位语义（选了产码也只能错的）。
// 列表第 0 项是"默认"（清空 outPin）。返回 1 = 有改动，0 = 没改，-1 = 不受理。
int Circuit::SetStCallOutputConn(void)
{
    if(!Selected || SelectedWhich != ELEM_ST_CALL ||
        Selected->selectedState == SELECTED_NONE)
    {
        LdUtil::Error(Lang::Tr("请先选中一个 ST 指令盒（输出连接只对调用盒有意义）。"));
        return -1;
    }
    ElemLeaf *box = Selected;
    const QString pou = QString::fromUtf8(box->d.stCall.pou);
    if(pou.isEmpty()) {
        LdUtil::Error(Lang::Tr("这个调用盒还没选被调 POU，先在\"参数映射…\"里选一个。"));
        return -1;
    }

    // 目录里找该 POU 的 BOOL 输出引脚（顺序 = 引脚表顺序，与 InsnBoxSpec 同源）
    QStringList pins;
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
            // 目录没带类型信息时按 BOOL 放行（老注入路径只填了名字）
            if(typed && type.trimmed().compare(QLatin1String("BOOL"),
                                               Qt::CaseInsensitive) != 0)
                continue;
            pins << o;
        }
        break;
    }
    if(pins.isEmpty()) {
        LdUtil::Error(Lang::Tr("被调 POU \"%s\" 没有 BOOL 输出引脚，无法指定输出连接。"),
                      pou.toUtf8().constData());
        return -1;
    }

    // 列表：第 0 项默认 + 各引脚（带已有映射，方便认出"这根线接到谁"）
    QStringList choices;
    choices << QString::fromUtf8(Lang::Tr("（默认）能量原样传给后级"));
    const QString cur = QString::fromUtf8(box->d.stCall.outPin);
    int curIdx = 0;
    for(const QString &p : pins) {
        const QString act = StCallMappingActual(box->d.stCall, p);
        choices << (act.isEmpty() ? p
                                  : QStringLiteral("%1 → %2").arg(p, act));
        if(p == cur) curIdx = choices.size() - 1;
    }

    int pick = curIdx;
    const unsigned gen = _structGen;
    if(!Dialogs::ShowStCallOutPinDialog(choices, curIdx, &pick)) return 0;
    if(_structGen != gen || !ContainsLeaf(box) || WhichOfLeaf(box) != ELEM_ST_CALL)
        return 0;
    const QString next = (pick <= 0) ? QString() : pins[pick - 1];
    if(next == cur) return 0;

    UndoRemember();
    snprintf(box->d.stCall.outPin, sizeof(box->d.stCall.outPin), "%s",
             next.toUtf8().constData());
    return 1;
}

//-----------------------------------------------------------------------------
// CODESYS NWLTextCell 就地编辑的写回（画布上点到哪一格就编哪一格，不需要先
// 选中元件）。四种单元：
//   kind 0 = 盒类型名   ST_CALL：换被调 POU（改名后按新 POU 的形参表收敛映射，
//                       与右键"更新形参"同口径 —— 旧形参的实参留着只会让产码
//                       报"未知形参"）
//   kind 1 = 盒实例名   ST_CALL.instance / 定时器与计数器的 name
//   kind 2 = 输入实参   ST_CALL 写 mapping；其余家族写 BoxTextField 定位的字段
//   kind 3 = 输出目标   同 kind 2
// 空文本 = "未连接"（ST_CALL 从 mapping 里删掉该形参，其余家族字段清空）。
// 长度上限一律 MAX_NAME_LEN-1，超长直接截断（与对话框路径同口径）。
// mapping 总长超 ST_CALL_MAPPING_LEN 时拒绝写入并报错，不留半截映射。
// 变更范围判定：文本与现值一样就返回 TRUEQ 但不记撤销（"点了编辑框直接回车"
// 不该在撤销栈里留一步空动作）。
//-----------------------------------------------------------------------------
BOOL Circuit::EditBoxText(ElemLeaf *box, int kind, int idx, const QString& formal,
                          const QString& text)
{
    if(box == nullptr) return FALSEQ;
    const int which = WhichOfLeaf(box);
    if(which == 0) return FALSEQ;
    const QString val = text.trimmed();

    // ---- ST_CALL：类型 / 实例 / 引脚实参（mapping 串）----
    if(which == ELEM_ST_CALL) {
        ElemStCall *v = &box->d.stCall;
        if(kind == 0) {
            if(QString::fromUtf8(v->pou) == val) return TRUEQ;
            UndoRemember();
            LdWriteCapped(v->pou, MAX_NAME_LEN, val);
            // 换 POU 后按新形参表收敛 mapping：不在新 POU 引脚表里的形参整条删掉
            if(!val.isEmpty()) {
                QSet<QString> formals;
                for(const StCallPouInfo &info : EditorServices::GetStCallCatalog()) {
                    if(info.name != val) continue;
                    for(const QString &f : info.inputs)  formals.insert(f);
                    for(const QString &f : info.outputs) formals.insert(f);
                    for(const QString &f : info.inOuts)  formals.insert(f);
                    break;
                }
                if(!formals.isEmpty()) {
                    QMap<QString, QString> m = SplitStCallMapping(v->mapping);
                    bool dropped = false;
                    for(const QString &f : m.keys())
                        if(!formals.contains(f)) { m.remove(f); dropped = true; }
                    if(dropped)
                        LdWriteCapped(v->mapping, ST_CALL_MAPPING_LEN,
                                      JoinStCallMapping(m));
                }
            }
            return TRUEQ;
        }
        if(kind == 1) {
            if(QString::fromUtf8(v->instance) == val) return TRUEQ;
            UndoRemember();
            LdWriteCapped(v->instance, MAX_NAME_LEN, val);
            return TRUEQ;
        }
        if(kind == 2 || kind == 3) {
            if(formal.isEmpty() || formal.size() >= MAX_NAME_LEN) return FALSEQ;
            QMap<QString, QString> m = SplitStCallMapping(v->mapping);
            const bool had = m.contains(formal);
            const QString old = had ? m.value(formal) : QString();
            if(had && old == val) return TRUEQ;
            if(!had && val.isEmpty()) return TRUEQ;
            if(val.isEmpty()) m.remove(formal);
            else m.insert(formal, val);
            const QString joined = JoinStCallMapping(m);
            if(joined.toUtf8().size() >= ST_CALL_MAPPING_LEN) {
                LdUtil::Error(Lang::Tr("ST_CALL 映射总长超限（%d 字节），本次编辑未应用。"),
                              ST_CALL_MAPPING_LEN - 1);
                return FALSEQ;
            }
            UndoRemember();
            LdWriteCapped(v->mapping, ST_CALL_MAPPING_LEN, joined);
            return TRUEQ;
        }
        return FALSEQ;
    }

    // ---- 其余家族：实例名 / 引脚实参（BoxTextField 定位字段）----
    if(kind == 0) return FALSEQ;      // 家族名不是独立字段（改它等于换元件）
    char *field = BoxTextField(which, box, kind, idx);
    if(field == nullptr) return FALSEQ;
    if(QString::fromUtf8(field) == val) return TRUEQ;
    UndoRemember();
    LdWriteCapped(field, MAX_NAME_LEN, val);
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 光标选中元件的操作数名（"编辑操作数注释"用它去查/写 IO 描述表）。
//-----------------------------------------------------------------------------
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
// EN/ENO 修饰符（CODESYS 的 Ladder > EN/ENO 菜单）。CODESYS 里 EN/ENO 是"方块"
// 的修饰符：任何画 EN/ENO 行的方块都能加/去它。定时器/计数器/移位寄存器/伺服/
// FB 调用不在这个集合里 —— 它们的能量引脚本身就是输入信号（IN/CLK/启动沿），
// 去掉引脚等于断掉输入，所以不适用（插入时会由 NoteNoEnNotApplicable 点名）。
// 适用名单只有一份：ldmicro.h 的 BoxNoEnField（画图侧的 BoxNoEn/BoxEnPinIsGate
// 也读它），这里不再另抄一遍 case 表。
//-----------------------------------------------------------------------------

int Circuit::NoEnStateOf(int which, ElemLeaf *leaf)
{
    const int *p = BoxNoEnField(which, leaf);
    return (p != nullptr) ? *p : -1;
}

int Circuit::ToggleSelectedNoEn(void)
{
    const int *cp = BoxNoEnField(SelectedWhich, Selected);
    if(cp == nullptr) return -1;
    int *p = const_cast<int *>(cp);
    *p = (*p) ? 0 : 1;
    return *p;
}

//-----------------------------------------------------------------------------
// Check a line of text from a saved project file to determine whether it
// contains a leaf element (coil, contacts, etc.). If so, create an element
// for and save that in *any and *which, and return TRUE, else return FALSEQ.
//-----------------------------------------------------------------------------
// 执行块文本行里的转义：代码可能多行，而 .ld 的元件行是单行。
// 只处理三个字符（\\、\n、\r），其余原样 —— 不引入引号/分号之类的语义。
static void ExecCodeEscape(const char *code, std::string &out)
{
    for(const char *p = code; p != nullptr && *p != '\0'; ++p) {
        switch(*p) {
            case '\\': out += "\\\\"; break;
            case '\n': out += "\\n";  break;
            case '\r': out += "\\r";  break;
            default:   out += *p;     break;
        }
    }
}

static void ExecCodeUnescape(const char *text, char *out, size_t cap)
{
    size_t n = 0;
    for(const char *p = text; p != nullptr && *p != '\0' && n + 1 < cap; ++p) {
        if(*p == '\\' && p[1] != '\0') {
            ++p;
            out[n++] = (*p == 'n') ? '\n' : (*p == 'r') ? '\r' : *p;
        } else {
            out[n++] = *p;
        }
    }
    out[n] = '\0';
}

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
        // 带边沿标志的新写法（只有 -P- / -N- 线圈才这么写，见导出侧）
        *which = ELEM_COIL;
    } else if(sscanf(line, "COIL %s %d %d %d",
        l->d.coil.name, &l->d.coil.negated, &l->d.coil.setOnly,
        &l->d.coil.resetOnly)==4)
    {
        // 老格式（无边沿标志）：必须显式清零，否则这两个字段留着上一个
        // 元件的残留值，普通线圈会变成"上一次边的沿线圈"。
        l->d.coil.rising = FALSEQ;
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
        // 实例名（只写 OSR 的老档解析不到：留空，产码退回序号键）
        sscanf(line, "OSR %127s", l->d.oneShot.name);
    } else if(memcmp(line, "OSF", 3)==0) {
        *which = ELEM_ONE_SHOT_FALLING;
        sscanf(line, "OSF %127s", l->d.oneShot.name);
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
    } else if(strncmp(line, "EXEC ", 5) == 0) {
        ExecCodeUnescape(line + 5, l->d.exec.code, sizeof(l->d.exec.code));
        *which = ELEM_EXEC;
    } else if(sscanf(line, "MOVE %s %s", l->d.move.dest, l->d.move.src)==2) {
        *which = ELEM_MOVE;
    } else if(sscanf(line, "CONV %127s %127s %127s %127s", l->d.conv.src,
                     l->d.conv.dst, l->d.conv.out, l->d.conv.in)==4) {
        // 宽度写成字面量：MAX_NAME_LEN 是 128，%s 无界会写穿定长缓冲
        *which = ELEM_CONV;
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
    // P5b B1：支路进引脚结构（稀疏键；老档缺键 → feedLegs=0，装载出口再由
    // $wf_ 折进）。行号 -1 = 待视图侧补（ST_CALL）。
    const QJsonArray feed = o["Feed"].toArray();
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
    // B-4: element-level breakpoint (sparse key; absent = false). Read
    // explicitly so the flag never depends on the allocator's zeroing.
    l->breakpoint = obj["Breakpoint"].toInt() != 0;
    l->breakpointOff = obj["BreakpointOff"].toInt() != 0;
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
        // 边沿线圈（-(P)- / -(N)-）：老工程没有这两个键，缺省 0 = 普通线圈，
        // 因此格式版本不用动（向后兼容）。
        l->d.coil.rising=coil["Rising"].toInt();
        l->d.coil.falling=coil["Falling"].toInt();
        // 四种形态是单选：文件被手改成"取反 + 上升沿"这类矛盾的组合时，
        // 以边沿为准（清掉另外两个），否则 codegen 里先命中的分支会赢，
        // 而画布显示的是另一回事。
        if(l->d.coil.rising || l->d.coil.falling) {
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
        // 级数只有对话框侧夹到 1..199（simpledialog.cpp），文件侧原本不夹。
        // codegen 按 stages 逐级展开成 stages-1 条 Op（intcode.cpp ELEM_SHIFT_REGISTER），
        // 而 IntCodeBuilder::Op 对 MAX_INT_OPS 没有越界检查 —— 手改工程文件写个
        // 大 Stages 就能把 _intCode 的堆缓冲写穿。跟上面 LUT count 同一口径夹一次。
        if(l->d.shiftRegister.stages < 1) l->d.shiftRegister.stages = 1;
        if(l->d.shiftRegister.stages > 200) l->d.shiftRegister.stages = 200;
        break;
      }
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:{
        // 实例名（CODESYS R_TRIG/F_TRIG 的实例）：老工程没有该键，
        // 装载出口统一补号（见 LoadProjectFromBuffer）
        auto oneShot=obj["OneShot"].toObject();
        CopyMetaText(l->d.oneShot.name, sizeof(l->d.oneShot.name),
                     oneShot["Name"].toString());
        break;
      }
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
        // 旧工程可能带 "ENO" 键（ENO 输出实参机制已下线）——忽略即可，
        // QJsonObject 取不到键返回空值，天然容错，不报错也不丢其余字段。
        l->d.move.noEN = move["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_CONV:{
        auto conv=obj["Conv"].toObject();
        CopyMetaText(l->d.conv.in, sizeof(l->d.conv.in), conv["In"].toString());
        CopyMetaText(l->d.conv.out, sizeof(l->d.conv.out), conv["Out"].toString());
        CopyMetaText(l->d.conv.src, sizeof(l->d.conv.src), conv["Src"].toString());
        CopyMetaText(l->d.conv.dst, sizeof(l->d.conv.dst), conv["Dst"].toString());
        l->d.conv.noEN = conv["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_EXEC:{
        auto exec=obj["Exec"].toObject();
        CopyMetaText(l->d.exec.code, sizeof(l->d.exec.code), exec["Code"].toString());
        l->d.exec.noEN = exec["NoEN"].toInt() != 0;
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
        // 旧工程的 "ENO" 键已忽略（ENO 输出实参机制下线），见 ELEM_MOVE 分支。
        l->d.math.noEN = math["NoEN"].toInt() != 0;
        // F2/F3：扩展实参 + 折叠态（稀疏键，老工程缺键 = 无扩展实参、不折叠）。
        // 无论有没有键都先清零：这条装载路径对叶元素不保证 memset。
        l->d.math.extraCount = 0;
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
        // 旧工程的 "ENO" 键已忽略（ENO 输出实参机制下线），见 ELEM_MOVE 分支。
        l->d.cmp.noEN = cmp["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_RANGE:{
        auto range=obj["Range"].toObject();
        CopyMetaText(l->d.range.max, sizeof(l->d.range.max), range["Max"].toString());
        CopyMetaText(l->d.range.min, sizeof(l->d.range.min), range["Min"].toString());
        CopyMetaText(l->d.range.base, sizeof(l->d.range.base), range["Base"].toString());
        CopyMetaText(l->d.range.op, sizeof(l->d.range.op), range["Op"].toString());
        // 旧工程的 "ENO" 键已忽略（ENO 输出实参机制下线），见 ELEM_MOVE 分支。
        l->d.range.noEN = range["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP:{
        auto servo=obj["Servo"].toObject();
        // 实例名：老工程没有该键，装载出口统一补号（见 LoadProjectFromBuffer）
        CopyMetaText(l->d.servo.name, sizeof(l->d.servo.name), servo["Name"].toString());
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
        // 输出连接引脚（可选，缺键 = 默认第一个输出引脚）
        CopyMetaText(l->d.stCall.outPin, sizeof(l->d.stCall.outPin), stCall["OutPin"].toString());
        // 老工程没有该键：malloc 出来的叶子必须显式给默认值
        l->d.stCall.hideUnused = stCall.contains("HideUnused")
            ? (stCall["HideUnused"].toInt() != 0 ? TRUEQ : FALSEQ) : FALSEQ;
        break;
      }
    case ELEM_RS:{
        auto rs=obj["Rs"].toObject();
        // 实例名：老工程（本次改动之前存的档）没有该键，装载出口统一补号
        //（见 LoadProjectFromBuffer）
        CopyMetaText(l->d.rs.name, sizeof(l->d.rs.name), rs["Name"].toString());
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
        // 无操作数元件，只有 Type 字段
        break;
    case ELEM_LOOK_UP_TABLE:{
        auto lookUpTable=obj["LookUpTable"].toObject();
        CopyMetaText(l->d.lookUpTable.dest, sizeof(l->d.lookUpTable.dest), lookUpTable["Dest"].toString());
        CopyMetaText(l->d.lookUpTable.index, sizeof(l->d.lookUpTable.index), lookUpTable["Index"].toString());
        // 条目数只有 Count 这一个来源：此前读的是 Index，而 Index 存的是索引**变量名**，
        // toString().toInt() 恒为 0 —— 存进去的表项一律被读成空表，查表元件编译出
        // 0 条 Op（保存/重新打开就静默失效）。Count 缺失时才退回 0。
        l->d.lookUpTable.count=lookUpTable["Count"].toInt();
        l->d.lookUpTable.editAsString=lookUpTable["EditAsString"].toBool();
        auto vals=lookUpTable["Vals"].toArray();
        // 手改的工程文件能把这两个数写得比数组容量大，而 codegen 按 count 逐项读
        // vals —— 不夹就是越界写/读。上限只有 MAX_LOOK_UP_TABLE_LEN 这一份。
        if(l->d.lookUpTable.count < 0) l->d.lookUpTable.count = 0;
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
        // 无操作数元件，只有 Type 字段。PLACEHOLDER 必须在这儿认一下：
        // 写入端（SaveElemToBuffer）本来就把它存成 {"Type":1}，读取端漏掉
        // 就落到 default 报"Unrecognized ladder element type 0x01"，于是
        // 画布里一旦留过空格（插分支/删元件后的空槽），整个工程再也存不动。
        break;
    // ---- 已删除的非标准元件（LDmicro 的 MCU 专用件，见 ldmicro.h 的编号留空注释）----
    // 旧工程里可能还有这些 Type。这里**必须显式拒绝**而不是落到 default：
    // 它们的数值（0x28..0x2c / 0x2f..0x31）留空未复用，但一旦将来有人补上
    // 同号元件，放行就会把旧工程的 PERSIST 静默读成新元件的半截数据。
    // 报错点名元件，用户才知道该删哪个，而不是看到一句"加载失败"。
    case 0x28: case 0x29: case 0x2a: case 0x2b: case 0x2c:   // ADC/PWM/UART/MASTER_RELAY
    case 0x2f: case 0x30: case 0x31:                         // FORMAT/PERSIST/PWL
    {
        UiPort::CheckFree(l);
        // 消息要活到 Error 返回：Lang::Tr 返回 char*、toUtf8() 返回临时
        // QByteArray，直接串成实参会悬垂，所以逐个落到具名局部里。
        const QString msg = QString::fromUtf8(Lang::Tr(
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
    // 先调用 CopyElement（支持多选打包），再删选中集——修复多选剪切只存 1 个却全删导致数据丢失
    CopyElement();
    DeleteSelectedFromProgram();
}
//-----------------------------------------------------------------------------
// 落点保留（CODESYS 式"元件停在放下的那一格"）：模型是顺序串联表、没有"空格"，
// 元件贴到哪就压实在哪 —— 用户把线圈拖到空位的后面，松手却又贴回并联块边上，
// 就是这条压实。"后面"要靠显式的元素站住：在刚贴下的元件前插 cells 个
// ELEM_SHORT（编译期直通、绘制为贯通线，等价 CODESYS 的空格里那截网络线）。
// 只在串联层垫（并联腿里横向相邻是另一套结构，垫不了就维持旧行为）。
//-----------------------------------------------------------------------------
void Circuit::PadPastedToColumn(ElemLeaf *anchor, int anchorState,
    ElemLeaf *pasted, int cells)
{
    if(anchor == nullptr || pasted == nullptr || cells <= 0) return;

    int rung = -1, pParentWhich = 0, idx = -1, which = 0;
    void *parent = nullptr;
    if(!LocateLeaf(anchor, &rung, &pParentWhich, &parent, &idx, &which)) return;
    if(pParentWhich != ELEM_SERIES_SUBCKT) return;
    ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(parent);

    // 刚贴下的元件就在锚点的插入侧；垫在它前面（把空档留在锚点与它之间）
    const int insAt = idx + (anchorState == SELECTED_RIGHT ? 1 : 0);
    if(insAt < 0 || insAt >= s->count) return;
    if(s->contents[insAt].d.any != static_cast<void *>(pasted)) return;   // 落点不是它：不动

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
// 拖拽移动/复制（CODESYS 式主体拖动）的落地。通路全部复用既有机制：
// 序列化进进程级剪贴板 →（移动先 DeleteSelectedFromProgram 摘下，结构自动
// 接续）→ MoveCursorNear 按目标格锚定插入侧 → PasteElement 落地（重名避让
// 对"复制"生效：副本自动改号；对"移动"不生效：源已摘除，名字原样保留）。
// 目标插不进去（罕见：最近锚点是注释等）时把源贴回原位自愈，等于没动。
// 注意顺序：MoveCursorNear 会改写 Selected，所以移动必须先删源再锚定。
//-----------------------------------------------------------------------------
BOOL Circuit::DragMoveSelectedElement(int gx, int gy, BOOL copy)
{
    if(Selected == nullptr) return FALSEQ;
    // 喂养并联的直接成员不走这条"就近锚定"兜底：锚点是删掉源之后才按格反查的，
    // 反查落到喂养并联上就插不回去（闸门拒收），源元件白丢。
    // 例外＝喂养**腿上的**元件（支路触点）：用户明确要求"这里 CodeSys 是可以拖动
    // 的"。删源本身就是 Ctrl+K 的逆（引脚还原实参、腿塌回串联），之后模型里没有
    // 这条腿了，按格锚定与普通串联成员完全一样。方块本体（并联尾成员）仍拒绝：
    // 删它连整块并联一起没了，贴回来的只是一枚光盒子。
    if(AnchorInFeedParallel(Selected)) {
        ElemLeaf *fedBox = nullptr;
        int fedRow = -1, fedWhich = 0;
        if(!FeedLegPinOf(Selected, &fedBox, &fedRow, &fedWhich))
            return FALSEQ;
    }

    // 源的登记格（自愈回退用）：扫矩阵找到它自己
    int srcGx = -1, srcGy = -1;
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE && srcGx < 0; i++)
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++)
            if(DisplayMatrix[i][j] == Selected) { srcGx = i; srcGy = j; break; }

    SaveElemToBuffer(_selectBuffer,SelectedWhich,Selected,0);

    if(copy == FALSEQ) {
        DeleteSelectedFromProgram();   // 移动：先摘下来（此刻 Selected 仍是源）
    }
    MoveCursorNear(gx, gy);
    if(Selected == nullptr) {
        if(copy == FALSEQ && srcGx >= 0) {   // 锚定失败：贴回原位
            MoveCursorNear(srcGx, srcGy);
            WhatCanWeDoFromCursorAndTopology();
            if(CanInsertOther || CanInsertEnd) PasteElement();
        }
        return FALSEQ;
    }
    WhatCanWeDoFromCursorAndTopology();
    if(!CanInsertOther && !CanInsertEnd) {
        if(copy == FALSEQ && srcGx >= 0) {   // 目标拒收：贴回原位
            MoveCursorNear(srcGx, srcGy);
            WhatCanWeDoFromCursorAndTopology();
            if(CanInsertOther || CanInsertEnd) PasteElement();
        }
        return FALSEQ;
    }
    // 落点保留：贴之前记下锚点与方位，贴完把元件垫到用户放下的那一格
    //（CODESYS 式，不然自动压实会把它推回锚点边上）
    ElemLeaf *anchor = Selected;
    const int anchorState = anchor->selectedState;
    int anchorGx = -1, anchorGy = -1;
    FindSelected(&anchorGx, &anchorGy);
    ElemLeaf *pasted = PasteElement();
    // 只垫"同一行、落在右边"的空档：锚点跳到别的行（MoveCursorNear 兜底走
    // MoveCursorTopLeft）时不动手，维持旧行为
    if(pasted != nullptr && anchorGx >= 0 && anchorGy == gy) {
        const int landedGx = anchorGx + (anchorState == SELECTED_RIGHT ? 1 : -1);
        PadPastedToColumn(anchor, anchorState, pasted, gx - landedGx);
    }
    return TRUEQ;
}
//-----------------------------------------------------------------------------
// 显式方位落地（元件拖动 LEFT/RIGHT）：与 DragMoveSelectedElement 同一条
// 通路，只是插入点不靠 MoveCursorNear 按格几何反推——调用方（拖放预览
// ProbeInsertSpot）已经算定了目标元件与方位（SELECTED_LEFT=插到它之前、
// SELECTED_RIGHT=之后，与菜单插入同一套 selectedState 语义）。预览与落地
// 共用同一份方位，不会出现"预览说左、落地算成右"。
//-----------------------------------------------------------------------------
BOOL Circuit::DragMoveSelectedElementAt(ElemLeaf *target, int state, BOOL copy)
{
    if(Selected == nullptr || target == nullptr) return FALSEQ;
    if(state != SELECTED_LEFT && state != SELECTED_RIGHT) return FALSEQ;
    if(target == Selected) return FALSEQ;    // 拖回自身：不动（撤销点也不该开）
    // 目标就在喂养并联里：腿上的元件左右落＝把这条腿扩成串联；方块本体左右落＝
    // 插到整个喂养块的前/后（AddLeaf 里的 InsertBesideFeedBlock）。这里**先**判
    // —— 下面的顺序是"先删源再插"，删完才发现插不回去，源元件就没了（贴回原位
    // 只是自愈，同一处也不收时同样白丢）。上/下（并联腿）对喂养并联一律不收。
    // 方位闸门在函数开头已收窄成 LEFT/RIGHT，这里不再另判。
    int agx = -1, agy = -1;
    if(!FindLeafAnchor(target, &agx, &agy)) return FALSEQ;

    // 源的登记格（自愈回退用）：扫矩阵找到它自己
    int srcGx = -1, srcGy = -1;
    for(int i = 0; i < DISPLAY_MATRIX_X_SIZE && srcGx < 0; i++)
        for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++)
            if(DisplayMatrix[i][j] == Selected) { srcGx = i; srcGy = j; break; }

    SaveElemToBuffer(_selectBuffer,SelectedWhich,Selected,0);

    if(copy == FALSEQ) {
        DeleteSelectedFromProgram();   // 移动：先摘下来（此刻 Selected 仍是源）
    }
    SelectElement(agx, agy, state);
    WhatCanWeDoFromCursorAndTopology();
    if(!CanInsertOther && !CanInsertEnd) {
        if(copy == FALSEQ && srcGx >= 0) {   // 目标拒收：贴回原位
            MoveCursorNear(srcGx, srcGy);
            WhatCanWeDoFromCursorAndTopology();
            if(CanInsertOther || CanInsertEnd) PasteElement();
        }
        return FALSEQ;
    }
    PasteElement();
    return TRUEQ;
}

BOOL Circuit::DragMoveMultiSelectionAt(ElemLeaf *target, int state, int gx, int gy, BOOL copy)
{
    if(Selected == nullptr || Selected->selectedState == SELECTED_NONE) return FALSEQ;
    if(MultiSel.empty()) {
        if(target != nullptr && (state == SELECTED_LEFT || state == SELECTED_RIGHT))
            return DragMoveSelectedElementAt(target, state, copy);
        return DragMoveSelectedElement(gx, gy, copy);
    }
    // 目标不能落在当前多选集内部（移动时会被删掉导致目标悬空）
    if(target != nullptr && (target == Selected || IsMultiSelected(target))) return FALSEQ;
    if(target != nullptr && (state == SELECTED_LEFT || state == SELECTED_RIGHT)) {
        int agx = -1, agy = -1;
        if(!FindLeafAnchor(target, &agx, &agy)) return FALSEQ;
    }

    const QJsonObject savedBuf = _selectBuffer;
    CopyElement();
    const QJsonObject multiBuf = _selectBuffer;
    if(multiBuf.isEmpty()) { _selectBuffer = savedBuf; return FALSEQ; }

    if(copy == FALSEQ) {
        DeleteSelectedFromProgram();
    } else {
        ClearMultiSelection();
    }

    if(target != nullptr && (state == SELECTED_LEFT || state == SELECTED_RIGHT)) {
        if(Selected) Selected->selectedState = SELECTED_NONE;
        Selected = target;
        const int tw = WhichOfLeaf(target);
        if(tw > 0) SelectedWhich = tw;
        Selected->selectedState = state;
        WhatCanWeDoFromCursorAndTopology();
    } else if(gx >= 0 && gy >= 0) {
        MoveCursorNear(gx, gy);
        WhatCanWeDoFromCursorAndTopology();
    }

    _selectBuffer = multiBuf;
    ElemLeaf *pasted = PasteElement();
    _selectBuffer = savedBuf;
    return pasted != nullptr ? TRUEQ : FALSEQ;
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
// 导线删除（CODESYS 式"选中导线按 Del 拆支路"）的模型层。导线在结构上是
// 隐式的（串联元件间天然连接，模型里没有"断开"表示），可删的只有并联支路：
// 命中支路里任何元件 → 删除整条支路（腿）；并联因此只剩一条腿时把腿内容
// 摊平回父串联（contents 是结构体内定长数组，搬移即可，无 realloc）。
//-----------------------------------------------------------------------------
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

// 递归释放整条腿/子树：叶先从显示矩阵/选中/多选里摘掉再释放，嵌套并联同理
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

// 并联 par（在父串联 ss[i] 处）只剩一条腿：腿内容摊平进 ss。
// 腿有两种形态：一段串联，或者一枚叶（InsertAsParallelTo 直接把叶当腿插进去，
// 是最常见的形态）—— 后者把叶整体搬回父串联即可，不必碰 contents 数组。
// 不分辨就会把叶当串联读 count/contents（越界读）。
static BOOL CollapseSingleLegParallel(ElemSubcktSeries *ss, int i)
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

// 在串联子树里找包含 target 的并联并删其腿；嵌套时更深层优先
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
            // 腿可能是一段串联，也可能是一枚叶（见 CollapseSingleLegParallel）：
            // 按 which 分辨，别把叶当串联递进 SeriesContainsLeaf。
            const BOOL bare = par->contents[k].which != ELEM_SERIES_SUBCKT;
            const BOOL hit =
                bare ? (par->contents[k].d.any == static_cast<const void *>(target))
                     : SeriesContainsLeaf(par->contents[k].d.series, target);
            if(!hit) continue;
            // 摘掉的是喂养支路的腿：先把该引脚还原成实参（不然 $wf 悬空）
            UnfeedPinForRemovedLeg(par, k);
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
// 支路（并联腿）定位：找到"包含 target 的那个并联块"与 target 所在的腿下标。
// 嵌套时取最内层（与 DeleteLegInSeries 同一取舍）。腿既可能是一枚叶，也可能是
// 一段串联，两种都要认。
//-----------------------------------------------------------------------------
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

//-----------------------------------------------------------------------------
// 与 FindInnermostParallelLeg 同构，但只认**喂养并联**：拉线在腿上加并联分支
// 后（InsertAsParallelTo 的包装层 SER[PAR…]），最内层并联不再是喂养并联 ——
// G6 引脚抓取要越过包装层，认到外面那个真正喂着引脚的并联与腿号。
//-----------------------------------------------------------------------------
static BOOL FindInnermostFeedLeg(ElemSubcktSeries *ss, const ElemLeaf *target,
                                 ElemSubcktParallel **outPar, int *outLeg)
{
    for(int i = 0; i < ss->count; i++) {
        if(ss->contents[i].which != ELEM_PARALLEL_SUBCKT) continue;
        ElemSubcktParallel *par =
            static_cast<ElemSubcktParallel *>(ss->contents[i].d.any);
        for(int k = 0; k < par->count; k++) {
            if(par->contents[k].which != ELEM_SERIES_SUBCKT) continue;
            if(FindInnermostFeedLeg(par->contents[k].d.series, target,
                                    outPar, outLeg))
                return TRUEQ;
        }
        ElemLeaf *fb = nullptr;
        int fw = 0;
        if(IsParallelFeedMode(par, &fb, &fw) == FALSEQ) continue;
        for(int k = 0; k < par->count - 1; k++) {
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
}BOOL Circuit::CanMoveBranchWithinParallel(const ElemLeaf *target, BOOL up) const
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
        // 只换两条腿的次序：整个 contents 项对调，元件本身不动（选中也不丢）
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
    if(Selected == nullptr) return;
    if(MultiSel.empty()) {
        SaveElemToBuffer(_selectBuffer,SelectedWhich,Selected,0);
        return;
    }
    // 多选复制/剪切：按显示矩阵行优先收集主选中 ∪ MultiSel（去重），保持相对顺序
    std::vector<std::pair<ElemLeaf *, int>> ordered;
    std::set<ElemLeaf *> seen;
    auto pushIfSelected = [&](ElemLeaf *leaf, int which) {
        if(leaf == nullptr || which <= 0 || seen.count(leaf)) return;
        if(leaf == Selected || MultiSel.find(leaf) != MultiSel.end()) {
            seen.insert(leaf);
            ordered.push_back(std::make_pair(leaf, which));
        }
    };
    for(int gy = 0; gy < DISPLAY_MATRIX_Y_SIZE; gy++) {
        for(int gx = 0; gx < DISPLAY_MATRIX_X_SIZE; gx++) {
            ElemLeaf *leaf = ConnectableLeafAt(gx, gy);
            if(leaf != nullptr)
                pushIfSelected(leaf, DisplayMatrixWhich[gx][gy]);
        }
    }
    // 兜底：若某个多选项未登记在显示矩阵中（如折叠/越界），仍不遗漏
    pushIfSelected(Selected, SelectedWhich);
    for(const auto &kv : MultiSel) pushIfSelected(kv.first, kv.second);

    if(ordered.size() <= 1) {
        SaveElemToBuffer(_selectBuffer,SelectedWhich,Selected,0);
        return;
    }
    QJsonArray items;
    for(const auto &it : ordered) {
        QJsonObject one;
        SaveElemToBuffer(one, it.second, it.first, 0);
        if(!one.isEmpty()) items.append(one);
    }
    if(items.size() <= 1) {
        if(!items.isEmpty()) _selectBuffer = items.first().toObject();
        return;
    }
    _selectBuffer["Multi"] = true;
    _selectBuffer["Items"] = items;
}
//-----------------------------------------------------------------------------
// 粘贴重名改号（#2）：被粘贴片段里的**定义型名字**——线圈、定时器/计数器、
// RS 的 Q、移位寄存器基名（含派生级名）、ST_CALL 实例名——与目标程序里任何
// 已出现的名字（定义或引用都算）撞名时，换下一个空闲尾号（T0→T1、foo_1→foo_2；
// 无尾号补 _1、_2…），并把片段内部对它的引用同步改，片段外的引用不动。
// 这样同一段逻辑反复粘贴得到的是互相独立的副本，而不是与既有元件悄悄共用
// 状态槽（编译期的 CheckVariableNames 只拦"跨类冲突"，同类重名它放行）。
//-----------------------------------------------------------------------------
namespace {

struct LdPasteDef {
    std::string name;
    int stages = 0;   // 移位寄存器：派生级名 name1..name(stages-1) 与本名同进退
};

using LdNameSink = std::function<void(char *, size_t)>;

// 单个"变量名文本字段"逐字段访问：f 拿到缓冲与容量，读/写都在里面做。
// 标签（JMP/LBL）与 POU 名（stCall.pou）不在变量命名空间里，刻意不收；
// ST_CALL 的 mapping 含标点，由单独的 mapping sink 按 token 处理。
void VisitLdLeafFields(int which, ElemLeaf *l, const LdNameSink &name,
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
        case ELEM_CONV:
            // src/dst 是类型名（不在变量命名空间里），只有两个引脚实参是变量
            name(l->d.conv.in, sizeof(l->d.conv.in));
            name(l->d.conv.out, sizeof(l->d.conv.out));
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
            name(l->d.servo.name, sizeof(l->d.servo.name));
            name(l->d.servo.axis, sizeof(l->d.servo.axis));
            name(l->d.servo.abs, sizeof(l->d.servo.abs));
            name(l->d.servo.position, sizeof(l->d.servo.position));
            name(l->d.servo.speed, sizeof(l->d.servo.speed));
            name(l->d.servo.acc, sizeof(l->d.servo.acc));
            name(l->d.servo.dec, sizeof(l->d.servo.dec));
            break;
        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING:
            name(l->d.oneShot.name, sizeof(l->d.oneShot.name));
            break;
        case ELEM_RS:
            name(l->d.rs.name, sizeof(l->d.rs.name));
            name(l->d.rs.set, sizeof(l->d.rs.set));
            name(l->d.rs.reset, sizeof(l->d.rs.reset));
            name(l->d.rs.q, sizeof(l->d.rs.q));
            break;
        case ELEM_ST_CALL:
            name(l->d.stCall.instance, sizeof(l->d.stCall.instance));
            mapping(l->d.stCall.mapping, sizeof(l->d.stCall.mapping));
            break;
        default:
            // 注释/标签/占位/短接/开断/单触发等没有变量名字段
            break;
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

// "形参=实参,形参=实参" 的实参侧逐个取出（去两端空白）
void ForEachLdMappingActual(const char *mapping,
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

// 映射串的实参侧按改名表重写：实参文本命中就整体换；"$wf_<实例>_<形参>" 这种
// 喂养临时的前缀随实例名走，与 AddStCallInputBranch 同一命名约定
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

// 一段电路里所有出现过的名字（定义字段 + 操作数 + 映射实参），落到 names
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

// 片段里的定义型名字（可改号的那些）
void CollectLdDefinedNames(int which, void *any, std::vector<LdPasteDef> *defs)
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
        case ELEM_SERVO_MOVE:
        case ELEM_SERVO_HOME:
        case ELEM_SERVO_ENABLE:
        case ELEM_SERVO_JOG:
        case ELEM_SERVO_STOP: src = l->d.servo.name; break;
        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING: src = l->d.oneShot.name; break;
        case ELEM_SHIFT_REGISTER:
            src = l->d.shiftRegister.name;
            stages = l->d.shiftRegister.stages;
            break;
        case ELEM_ST_CALL:   src = l->d.stCall.instance; break;
        default:             return;
    }
    if(src != nullptr && src[0] != '\0') defs->push_back({src, stages});
    // RS 的实例名也是定义型名字（产码锁存位的键，见 intcode.cpp 的 $rs_）：
    // 与 Q 目标各自独立避让重名（粘贴一遍逻辑得到互相独立的实例）
    if(which == ELEM_RS && l->d.rs.name[0] != '\0')
        defs->push_back({l->d.rs.name, 0});
}

// 下一个空闲尾号：有尾数字按原位数递增（T0→T1、T09→T10），无尾号补 _1、_2…
std::string NextFreeLdName(const std::string &base, const std::set<std::string> &taken)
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
    if(defs.empty()) return;   // 触点/运算块这类只引用不定义：没有要避让的名字

    // 冲突 = 名字在目标程序里出现过（当定义或当引用都算）。片段自身的名字不参与
    // 冲突判定，但参与"空闲"判定——别把片段里的 T0 改成片段里另一个引用着的 T1。
    std::set<std::string> destNames;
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

        // 基名与全部派生级名都空闲才算一个候选；被拒就按候选继续加号重试
        std::string cand = d.name;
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
    auto pasteOne = [this](const QJsonObject &buf) -> ElemLeaf * {
        const int watch = buf.value(QStringLiteral("Type")).toInt();
        if(buf.isEmpty() || watch <= 0) return nullptr;
        void* any=nullptr;
        LoadLeafFromBuffer(buf,&any);
        auto em=reinterpret_cast<ElemLeaf*>(any);
        if(em == nullptr) {
            UiPort::CheckFree(any);
            return nullptr;
        }
        // 注释必须独占一个梯级（这是本工程的不变量：GenerateIntermediateCode 只跳过
        // count==1 的注释梯级，codegen 的 ELEM_COMMENT 分支也只按"整梯级跳过"处理）。
        // 其它元件都先查 CanInsertComment/CanInsertEnd 再 AddLeaf，唯独这里直接 AddLeaf，
        // 于是"复制注释 → 选中一个触点 → 粘贴"会造出 count>=2 的注释梯级。
        if(watch == ELEM_COMMENT && !CanInsertComment) {
            LdUtil::Error(Lang::Tr(
                "Cannot paste a comment here: a comment must be the only element in "
                "its rung. Click an empty row (---) first, or paste into a new rung."));
            UiPort::CheckFree(any);
            return nullptr;
        }
        // 与 MoveElement（拖放路径）同款的插入闸门。此前 PasteElement 只查了
        // CanInsertComment 就直接 AddLeaf，而 AddLeafWorker 的 SELECTED_RIGHT 分支
        // 无条件把新元件插到 i+1 —— 于是「线圈上放光标 → 复制一个线圈 → Ctrl+V」
        // 能造出同一梯级两个线圈，违反 WhatCanWeDoFromCursorAndTopology 里
        // "一条梯级最多一个终结符" 的不变量（JMP/LBL/RET/RES 同理）。
        // 拖放路径有闸门、粘贴路径没有，是上一轮补串接闸门时漏掉的一旁路。
        if(!CanInsertOther && !CanInsertEnd) {
            UiPort::CheckFree(any);
            return nullptr;
        }
        // 终结符类要单独问 CanInsertEnd：带 ENO 的方块两个闸门都开（可串接），
        // 但线圈之后仍只能收尾，不能再插一个线圈。
        const bool terminal =
            watch == ELEM_COIL || watch == ELEM_JMP || watch == ELEM_LBL ||
            watch == ELEM_RET  || watch == ELEM_RES;
        if(terminal && !CanInsertEnd) {
            UiPort::CheckFree(any);
            return nullptr;
        }
        // 落地前先避让重名：定义型名字与目标程序撞了就改号（见 RenameConflictingNames）
        RenameConflictingNames(watch, em);
        if(!AddLeaf(watch,em)) {
            // AddLeaf 失败时不会接管 any，原先这里直接泄漏；顺手回收。
            UiPort::CheckFree(any);
            return nullptr;
        }
        return _lastAddedLeaf;
    };

    if(_selectBuffer.value(QStringLiteral("Multi")).toBool()) {
        const QJsonArray items = _selectBuffer.value(QStringLiteral("Items")).toArray();
        if(items.isEmpty()) return nullptr;
        ElemLeaf *lastOk = nullptr;
        for(int i = 0; i < items.size(); ++i) {
            const QJsonObject one = items.at(i).toObject();
            if(one.isEmpty()) continue;
            if(lastOk != nullptr) {
                Selected = lastOk;
                SelectedWhich = WhichOfLeaf(lastOk);
                Selected->selectedState = SELECTED_RIGHT;
                WhatCanWeDoFromCursorAndTopology();
            }
            if(ElemLeaf *added = pasteOne(one))
                lastOk = added;
        }
        return lastOk;
    }

    return pasteOne(_selectBuffer);
}

ElemLeaf *Circuit::PasteElementAt(int spotState)
{
    if(_selectBuffer.isEmpty() || Selected == nullptr) return nullptr;
    if(spotState != SELECTED_ABOVE && spotState != SELECTED_BELOW &&
       spotState != SELECTED_RIGHT && spotState != SELECTED_LEFT)
        return nullptr;
    const int savedState = Selected->selectedState;
    Selected->selectedState = spotState;
    WhatCanWeDoFromCursorAndTopology();
    ElemLeaf *res = PasteElement();
    if(res == nullptr && Selected != nullptr) {
        Selected->selectedState = savedState;
        WhatCanWeDoFromCursorAndTopology();
    }
    return res;
}

BOOL Circuit::SetLeafOperand(ElemLeaf *target, const char *name)
{
    if(target == nullptr || name == nullptr || name[0] == '\0') return FALSEQ;
    const int which = WhichOfLeaf(target);
    if(which == ELEM_CONTACTS) {
        std::strncpy(target->d.contacts.name, name, MAX_NAME_LEN - 1);
        target->d.contacts.name[MAX_NAME_LEN - 1] = '\0';
        BumpEditGen();
        return TRUEQ;
    }
    if(which == ELEM_COIL) {
        std::strncpy(target->d.coil.name, name, MAX_NAME_LEN - 1);
        target->d.coil.name[MAX_NAME_LEN - 1] = '\0';
        BumpEditGen();
        return TRUEQ;
    }
    return FALSEQ;
}

BOOL Circuit::ReplaceLeafFromMenu(ElemLeaf *target, int menuCode)
{
    if(target == nullptr) return FALSEQ;
    int tRung = -1, tParentWhich = 0, tIndex = -1, tWhich = 0;
    void *tParent = nullptr;
    if(!LocateLeaf(target, &tRung, &tParentWhich, &tParent, &tIndex, &tWhich))
        return FALSEQ;

    int newWhich = 0;
    switch(menuCode) {
        case MNU_INSERT_CONTACTS:
        case MNU_INSERT_CONTACTS_N:
        case MNU_INSERT_CONTACTS_R:
        case MNU_INSERT_CONTACTS_F: newWhich = ELEM_CONTACTS; break;
        case MNU_INSERT_COIL:
        case MNU_INSERT_COIL_N:
        case MNU_INSERT_COIL_S:
        case MNU_INSERT_COIL_R:
        case MNU_INSERT_COIL_RISING:
        case MNU_INSERT_COIL_FALLING: newWhich = ELEM_COIL; break;
        case MNU_INSERT_TON: newWhich = ELEM_TON; break;
        case MNU_INSERT_TOF: newWhich = ELEM_TOF; break;
        case MNU_INSERT_RTO: newWhich = ELEM_RTO; break;
        case MNU_INSERT_CTU: newWhich = ELEM_CTU; break;
        case MNU_INSERT_CTD: newWhich = ELEM_CTD; break;
        case MNU_INSERT_CTC: newWhich = ELEM_CTC; break;
        case MNU_INSERT_ADD: newWhich = ELEM_ADD; break;
        case MNU_INSERT_SUB: newWhich = ELEM_SUB; break;
        case MNU_INSERT_MUL: newWhich = ELEM_MUL; break;
        case MNU_INSERT_DIV: newWhich = ELEM_DIV; break;
        case MNU_INSERT_MOD: newWhich = ELEM_MOD; break;
        case MNU_INSERT_EQU: newWhich = ELEM_EQU; break;
        case MNU_INSERT_NEQ: newWhich = ELEM_NEQ; break;
        case MNU_INSERT_GRT: newWhich = ELEM_GRT; break;
        case MNU_INSERT_GEQ: newWhich = ELEM_GEQ; break;
        case MNU_INSERT_LES: newWhich = ELEM_LES; break;
        case MNU_INSERT_LEQ: newWhich = ELEM_LEQ; break;
        default: return FALSEQ;
    }
    if(!SameReplaceFamily(newWhich, tWhich)) return FALSEQ;

    ElemLeaf *leaf = AllocLeaf();
    if(leaf == nullptr) return FALSEQ;
    std::memcpy(leaf, target, sizeof(ElemLeaf));
    leaf->selectedState = SELECTED_NONE;
    if(newWhich == ELEM_CONTACTS) {
        leaf->d.contacts.negated = (menuCode == MNU_INSERT_CONTACTS_N) ? TRUEQ : FALSEQ;
        leaf->d.contacts.rising  = (menuCode == MNU_INSERT_CONTACTS_R) ? TRUEQ : FALSEQ;
        leaf->d.contacts.falling = (menuCode == MNU_INSERT_CONTACTS_F) ? TRUEQ : FALSEQ;
    } else if(newWhich == ELEM_COIL) {
        leaf->d.coil.negated   = (menuCode == MNU_INSERT_COIL_N) ? TRUEQ : FALSEQ;
        leaf->d.coil.setOnly   = (menuCode == MNU_INSERT_COIL_S) ? TRUEQ : FALSEQ;
        leaf->d.coil.resetOnly = (menuCode == MNU_INSERT_COIL_R) ? TRUEQ : FALSEQ;
        leaf->d.coil.rising    = (menuCode == MNU_INSERT_COIL_RISING) ? TRUEQ : FALSEQ;
        leaf->d.coil.falling   = (menuCode == MNU_INSERT_COIL_FALLING) ? TRUEQ : FALSEQ;
    } else if(ReplaceFamilyOf(newWhich) == 5) {
        // 算术互换（如 ADD -> SUB）：非可扩展算子自动收掉多余扩展输入
        const int cap = BoxExtraInputCap(newWhich);
        if(leaf->d.math.extraCount > cap) leaf->d.math.extraCount = cap;
        if(cap == 0) leaf->d.math.extraFold = 0;
    }
    if(!InsertLeafAsReplacementOf(target, newWhich, leaf))
        return FALSEQ;
    BumpEditGen();
    return TRUEQ;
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
        LdUtil::Error(Lang::Tr("网络数已达上限（当前 %d，上限 %d），无法再粘贴。"),
                      _plc->numRungs, MAX_RUNGS - 1);
        return;
    }

    int i = atRung >= 0 ? atRung : RungContainingSelected();
    if(i < 0) return;
    i++;
    memmove(&_plc->rungs[i+1], &_plc->rungs[i],
        (_plc->numRungs - i)*sizeof(_plc->rungs[0]));
    ElemSubcktSeries *rung = LoadSeriesFromBuffer(_rungBuffer);
    // 落地前先避让重名：整段梯级的定义型名字与程序里已有名字撞了就改号
    // （见 RenameConflictingNames）
    RenameConflictingNames(ELEM_SERIES_SUBCKT, rung);
    _plc->rungs[i] = rung;
    (_plc->numRungs)++;
    WhatCanWeDoFromCursorAndTopology();
}
//-----------------------------------------------------------------------------
// 剪贴板载荷：把内部分离的两个 JSON 缓冲（元素 / 整级）打包成一段 UTF-8 文本。
// 为什么是文本：这份载荷要过两重边界 —— 系统剪贴板（MIME）与 ladder DLL
//（C++ 对象不能跨 DLL 传），文本是两边都认的唯一形态。落回来时仍走既有的
// PasteElement/PasteRung，于是重名避让、注释护栏这些既有语义一条不落。
// 元素与整级各占一个键（不是二选一）：模型里本来就是两个独立缓冲，粘哪一个
// 由用户发的是哪条粘贴命令决定，载荷只是把它们照原样搬出去、搬回来。
//-----------------------------------------------------------------------------
std::string Circuit::ClipboardPayload() const
{
    QJsonObject o;
    o["app"] = QStringLiteral("ladderapp-ld");
    o["version"] = 1;
    if(!_selectBuffer.isEmpty()) o["elem"] = _selectBuffer;
    if(!_rungBuffer.isEmpty()) o["rung"] = _rungBuffer;
    if(o.size() <= 2) return std::string();   // 只有 app/version：没有可搬的东西
    return QJsonDocument(o).toJson(QJsonDocument::Compact).toStdString();
}

BOOL Circuit::SetClipboardPayload(const std::string &text)
{
    if(text.empty()) return FALSEQ;
    const QJsonDocument doc = QJsonDocument::fromJson(QByteArray::fromStdString(text));
    if(!doc.isObject()) return FALSEQ;
    const QJsonObject o = doc.object();
    // 认来源：剪贴板上可能是别人的文本（从别处复制的一段字），不当成我们的载荷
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
    // 书签/断点（稀疏键；缺键 = 无）
    ret->bookmark = o["RungBookmark"].toInt();
    ret->breakpoint = o["RungBreakpoint"].toInt() != 0;
    ret->breakpointOff = o["RungBreakpointOff"].toInt() != 0;
    // 老工程没有 RungCommentShown 字段：只要存过注释内容就默认露出注释行
    ret->commentShown = o.contains("RungCommentShown")
        ? o["RungCommentShown"].toInt() != 0 : ret->comment[0] != '\0';
    // 脏注释被上面清空后别再撑出一条空注释行（正常流程清注释会同时收回
    // commentShown，只有损坏数据会落到这个组合）
    if(ret->commentShown && ret->comment[0] == '\0') ret->commentShown = false;
    // 老工程没有 RungDisabled 字段：缺省 = 参与编译（与历史行为一致）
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
        // 插入/粘贴路径都查过上限（AddRung 与 PasteRung 判 MAX_RUNGS-1，右键菜单
        // 也按它 disable），唯独读文件这条路直接 _plc->rungs[rung++] 不判界：
        // ≥99 个网络的工程会把 rungs[] 之后的 rungPowered[]/numRungs 冲掉。
        if(rung >= MAX_RUNGS) {
            LdUtil::Fatal(QObject::tr("工程文件的网络数（%d）超过上限 %d。"),
                          static_cast<int>(prog.size()), MAX_RUNGS);
            goto failed;
        }
        _plc->rungs[rung]=LoadSeriesFromBuffer(r.toObject());
        if(!_plc->rungs[rung])
            goto failed;
        rung++;
    }
    _plc->numRungs = rung;
    // P5b B1：装载出口把 $wf_ 喂养对折进结构（幂等；老工程打开即派生，新档由
    // "Feed" 读回的值自证）。B1 不换消费点，喂养旧路径仍权威。
    for(int i = 0; i < _plc->numRungs; i++)
        LdFeedPinsSync(ELEM_SERIES_SUBCKT, _plc->rungs[i]);
    // 装载出口：实例名缺失（本次改动前的老工程没有 Name 键）的元件补一个空闲
    // 编号 —— RS/伺服/单触发的名字是产码状态位的键（见 AddRs），缺名会让同名
    // 元件共享状态、也让框上看不出哪个是哪个；补名让装载后的模型与新建一致
    //（保存端因此总是写出 Name 键）。
    {
        std::set<std::string> instNames;
        std::vector<std::pair<int, ElemLeaf *>> nameless;
        for(int i = 0; i < _plc->numRungs; i++)
            if(_plc->rungs[i] != nullptr)
                LdCollectInstanceNames(ELEM_SERIES_SUBCKT, _plc->rungs[i],
                                       &instNames, &nameless);
        for(size_t i = 0; i < nameless.size(); i++) {
            const int which = nameless[i].first;
            const char *prefix = LdInstanceNamePrefix(which);
            if(prefix == nullptr) continue;
            const std::string n = LdNextInstanceName(prefix, instNames);
            instNames.insert(n);
            snprintf(LdInstanceNameField(which, nameless[i].second), MAX_NAME_LEN,
                     "%s", n.c_str());
        }
    }
    if(rung==0)
        goto failed;
    // 描述表整张跟着工程走：键缺失 = "这份工程没有描述"，必须清成空表。
    // 原来只在键存在时覆盖，于是上一份工程的描述会留在 Circuit 里、被下一次
    // 保存写进新工程（装载失败走 NewProgram() 时也是同一个残留）。
    _comments = proj.contains("Comments") ? proj["Comments"].toObject()
                                          : QJsonObject();
    return TRUEQ;
failed:
    NewProgram();
    LdUtil::Error(Lang::Tr("File format error; perhaps this program is for a newer version "
            "of LDDiagram?"));
    return FALSEQ;
}
BOOL Circuit::SaveProjectToBuffer(QJsonObject& proj, BOOL withBreakpoints)
{
    proj["Crystal"]=_plc->mcuClock;
    proj["Cycle"]=_plc->cycleTime;
    proj["Baud"]=_plc->baudRate;
    proj["Version"]="1.0";
    proj["Comments"]=_comments;
    QJsonArray rungs;
    for(int i = 0; i < _plc->numRungs; i++) {
        QJsonObject leaf;
        SaveElemToBuffer(leaf, ELEM_SERIES_SUBCKT, _plc->rungs[i], 0, withBreakpoints);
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
void Circuit::SaveElemToBuffer(QJsonObject& obj,int which, void *any,int depth,
                               BOOL withBreakpoints)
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
                // 边沿线圈：只在真为 1 时才写键，保持"普通线圈"的工程文件
                // 与改动前逐字节一致（老版本读新文件也不会因为多了两个 0 而困扰）。
                if(l->d.coil.rising) coil["Rising"]=TRUEQ;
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
            // 计数器分支取 union 的 counter 成员：写 timer.name 只在"两个结构体的
            // name 同偏移"这一巧合下等价（读取端取的是 counter["Name"]），字段一旦
            // 重排就是静默序列化错值。
            counter["Name"]=l->d.counter.name;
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

        case ELEM_CONV:{
                QJsonObject conv;
                conv["In"]=l->d.conv.in;
                conv["Out"]=l->d.conv.out;
                conv["Src"]=l->d.conv.src;
                conv["Dst"]=l->d.conv.dst;
                if(l->d.conv.noEN) conv["NoEN"]=1;
                obj["Conv"]=conv;
                break;
            }

        case ELEM_EXEC:{
                QJsonObject exec;
                exec["Code"]=QString::fromUtf8(l->d.exec.code);
                if(l->d.exec.noEN) exec["NoEN"]=1;
                obj["Exec"]=exec;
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
            // F2/F3：扩展实参（稀疏写——没有扩展实参的方块不写键，老工程
            // 逐字节不变）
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
            servo["Name"]=l->d.servo.name;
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
            // 只在真选了引脚时才写键：老工程文件与改动前逐字节一致
            if(l->d.stCall.outPin[0]) stCall["OutPin"]=l->d.stCall.outPin;
            // 只在真为 1 时才写键：老工程文件与改动前逐字节一致
            if(l->d.stCall.hideUnused) stCall["HideUnused"]=TRUEQ;
            obj["StCall"]=stCall;
            break;
        }
        case ELEM_RS: {
            QJsonObject rs;
            rs["Name"]=l->d.rs.name;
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
            // 无操作数元件，只有 Type 字段
            break;
        case ELEM_LOOK_UP_TABLE: {
                QJsonObject lookUpTable;
                lookUpTable["Dest"]=l->d.lookUpTable.dest;
                lookUpTable["Index"]=l->d.lookUpTable.index;
                lookUpTable["Count"]=l->d.lookUpTable.count;
                // 读侧（LoadLeafFromBuffer）会取 EditAsString，写侧以前不写 ——
                // 于是"按字符串编辑查表"这个勾选存盘即丢，重开就变回数值模式。
                // false 是缺省值，稀疏写出即可。
                if(l->d.lookUpTable.editAsString)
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
                    depth+1, withBreakpoints);
                leafs.append(leaf);
            }
            obj["Leafs"]=leafs;
            // 梯级元数据：只写非默认值，老工程和不带注释的新工程保持精简
            if(s->name[0]) obj["RungName"]=QString::fromUtf8(s->name);
            if(s->comment[0]) obj["RungComment"]=QString::fromUtf8(s->comment);
            if(s->collapsed) obj["RungCollapsed"]=1;
            if(s->commentShown) obj["RungCommentShown"]=1;
            if(s->disabled) obj["RungDisabled"]=1;
            // 书签/断点（稀疏写；无书签/无断点的梯级不写键）
            if(s->bookmark) obj["RungBookmark"]=s->bookmark;
            if(withBreakpoints && s->breakpoint) {
                obj["RungBreakpoint"]=1;
                if(s->breakpointOff) obj["RungBreakpointOff"]=1;
            }
            break;
        }

        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *s = static_cast<ElemSubcktParallel *>(any);
            QJsonArray leafs;
            for(int i = 0; i < s->count; i++) {
                QJsonObject leaf;
                SaveElemToBuffer(leaf, s->contents[i].which, s->contents[i].d.any,
                    depth+1, withBreakpoints);
                leafs.append(leaf);
            }
            obj["Leafs"]=leafs;
            // P5b B1：支路进引脚结构（稀疏写；无喂养/老工程不写键，逐字节不变）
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
        case ELEM_ONE_SHOT_FALLING: {
            QJsonObject oneShot;
            oneShot["Name"]=l->d.oneShot.name;
            obj["OneShot"]=oneShot;
            break;
        }
        case ELEM_OPEN:
        case ELEM_SHORT:
            // 无操作数：只有 Type 字段（线→线拉出来的短接支路走这里）
            break;
        case ELEM_PLACEHOLDER:
            break;
        default:
            oops();
            break;
    }
    // B-4: element-level breakpoint (sparse key: written only when set, so
    // projects saved before the field existed stay byte-identical). Containers
    // are not elements - the rung-level flag has its own "RungBreakpoint" key.
    // breakpointOff rides along only while the breakpoint itself is set.
    if(which != ELEM_SERIES_SUBCKT && which != ELEM_PARALLEL_SUBCKT &&
       withBreakpoints && l->breakpoint) {
        obj["Breakpoint"]=1;
        if(l->breakpointOff) obj["BreakpointOff"]=1;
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
            // 普通线圈的文本格式**逐字节不变**（老版本能照读）；只有边沿线圈
            // 才写多出来的两个字段，老版本读到时按 4 字段匹配、退化成普通线圈，
            // 不会解析失败。
            if(l->d.coil.rising || l->d.coil.falling)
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

        case ELEM_CONV:
            fprintf(f, "CONV %s %s %s %s\n", l->d.conv.src, l->d.conv.dst,
                    l->d.conv.out, l->d.conv.in);
            break;

        case ELEM_EXEC: {
            std::string escaped;
            ExecCodeEscape(l->d.exec.code, escaped);
            fprintf(f, "EXEC %s\n", escaped.c_str());
            break;
        }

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
            fprintf(f, "OSR %s\n", l->d.oneShot.name);
            break;

        case ELEM_ONE_SHOT_FALLING:
            fprintf(f, "OSF %s\n", l->d.oneShot.name);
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
