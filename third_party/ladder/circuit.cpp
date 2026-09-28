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
#include "circuit.h"
#include "iolist.h"
#include "maincontrols.h"
#include <QJsonObject>
#include <QJsonArray>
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
    return static_cast<ElemSubcktParallel *>(UiPort::CheckMalloc(sizeof(ElemSubcktParallel)));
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

//-----------------------------------------------------------------------------
// Add the specified leaf node in the position indicated by the cursor. We
// will search through the entire program using AddLeafWorker to find the
// insertion point, and AddLeafWorker will stick it in at the requested
// location and return TRUE. We return TRUE if it worked, else FALSEQ.
//-----------------------------------------------------------------------------
BOOL Circuit::AddLeaf(int newWhich, ElemLeaf *newElem)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) return FALSEQ;

    int i;
    for(int i = 0; i < _plc->numRungs; i++) {
        if(AddLeafWorker(ELEM_SERIES_SUBCKT, _plc->rungs[i],ELEM_SERIES_SUBCKT,nullptr,-1, newWhich, newElem))
        {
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
    strcpy(c->d.contacts.name, "X1");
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
    strcpy(c->d.contacts.name, "X1");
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
    strcpy(c->d.contacts.name, "X1");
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
    strcpy(c->d.contacts.name, "X1");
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
    strcpy(c->d.coil.name, "Y1");
    c->d.coil.negated = FALSEQ;
    c->d.coil.setOnly = FALSEQ;
    c->d.coil.resetOnly = FALSEQ;
    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddCoilNeg(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    strcpy(c->d.coil.name, "Y1");
    c->d.coil.negated = TRUEQ;
    c->d.coil.setOnly = FALSEQ;
    c->d.coil.resetOnly = FALSEQ;

    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddCoilSet(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    strcpy(c->d.coil.name, "Y1");
    c->d.coil.negated = FALSEQ;
    c->d.coil.setOnly = TRUEQ;
    c->d.coil.resetOnly = FALSEQ;

    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddCoilRes(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *c = AllocLeaf();
    strcpy(c->d.coil.name, "Y1");
    c->d.coil.negated = FALSEQ;
    c->d.coil.setOnly = FALSEQ;
    c->d.coil.resetOnly = TRUEQ;

    if(!AddLeaf(ELEM_COIL, c)){
        UiPort::CheckFree(c);
    }
}
void Circuit::AddTimer(int which)
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.timer.name, "T1");
    strcpy(t->d.timer.delay, "100");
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
    if(!AddLeaf(ELEM_RES, t)){
        UiPort::CheckFree(t);
    }
}
// RS 复位优先触发器（Set/Reset 合一）：默认 SET=X1、RESET=X2、Q=Y1，
// 双击指令盒可改。
void Circuit::AddRs(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.rs.set, "X1");
    strcpy(t->d.rs.reset, "X2");
    strcpy(t->d.rs.q, "Y1");
    if(!AddLeaf(ELEM_RS, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddShiftRegister(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.shiftRegister.name, "reg");
    t->d.shiftRegister.stages = 16;

    if(!AddLeaf(ELEM_SHIFT_REGISTER, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddLookUpTable(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.lookUpTable.dest, "dest");
    strcpy(t->d.lookUpTable.index, "index");
    t->d.lookUpTable.count = 0;
    t->d.lookUpTable.editAsString = 0;
    if(!AddLeaf(ELEM_LOOK_UP_TABLE, t)){
        UiPort::CheckFree(t);
    }
}
void Circuit::AddMove(void)
{
    if(!CanInsertEnd) return;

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
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.math.dest, "dest");
    strcpy(t->d.math.op1, "src");
    strcpy(t->d.math.op2, "1");
    t->d.math.noEN = EditorServices::IsInsertWithoutEn() ? 1 : 0;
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
// ST 调用元件：内容全部为空，必须双击打开 ShowStCallDialog 选择 POU 并映射
// 形参后才有意义（编译时空 POU 的元件被跳过）。
void Circuit::AddStCall(void)
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    t->d.stCall.pou[0] = '\0';
    t->d.stCall.instance[0] = '\0';
    t->d.stCall.mapping[0] = '\0';
    if(!AddLeaf(ELEM_ST_CALL, t)){
        UiPort::CheckFree(t);
    }
}

//-----------------------------------------------------------------------------
// 输入助手选定一个 POU 后的落地：把 pou/instance/mapping 一次填好再入图。
// 功能块的输入形参按 $wf_<实例>_<形参> 喂养约定建映射（渲染与代码生成都按这
// 一对把分支拉线到对应引脚行）；函数与输出形参留空待用户填实参。
//-----------------------------------------------------------------------------
BOOL Circuit::AddStCallFromInfo(const StCallPouInfo &info)
{
    if(!CanInsertOther) return FALSEQ;

    ElemLeaf *t = AllocLeaf();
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
        const bool feed = info.isFunctionBlock &&
                          q.dir != QLatin1String("VAR_IN_OUT");
        parts << (q.name + QLatin1Char('=') +
                  (feed ? QStringLiteral("$wf_%1_%2").arg(inst, q.name)
                        : QString()));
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

    // 下一个空闲输入形参（跳过第 0 个能量输入）
    QString target;
    for(int i = 1; i < info->inputs.count(); i++) {
        if(!existing.contains(info->inputs[i])) {
            target = info->inputs[i];
            break;
        }
    }
    if(target.isEmpty()) {
        LdUtil::Error(Lang::Tr("该 POU 的输入形参已全部映射，无法再添加输入分支。"));
        return FALSEQ;
    }

    QString pair = target + "=$wf_" + inst + "_" + target;
    QString newMapping = mapping.isEmpty() ? pair : mapping + "," + pair;
    if(newMapping.size() >= ST_CALL_MAPPING_LEN) {
        LdUtil::Error(Lang::Tr("ST_CALL 映射总长超限，无法再添加输入分支。"));
        return FALSEQ;
    }

    // 盒所在父串联电路及下标
    int ri = RungContainingSelected();
    if(ri < 0) return FALSEQ;
    ElemSubcktSeries *ps = nullptr;
    int bidx = -1;
    if(!FindParentSeriesOf(ELEM_SERIES_SUBCKT, _plc->rungs[ri], box, &ps, &bidx)) {
        LdUtil::Error(Lang::Tr("无法定位指令盒所在的串联电路。"));
        return FALSEQ;
    }

    // 新触点（常开）
    ElemLeaf *c = AllocLeaf();
    strcpy(c->d.contacts.name, "X1");
    c->d.contacts.negated = FALSEQ;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;

    if(ps->contents[bidx].which == ELEM_PARALLEL_SUBCKT &&
        ps->contents[bidx].d.parallel->count >= 2 &&
        ps->contents[bidx].d.parallel->contents[
            ps->contents[bidx].d.parallel->count - 1].d.any == box &&
        ps->contents[bidx].d.parallel->count < (MAX_ELEMENTS_IN_SUBCKT-1))
    {
        // 已是喂养并联：新分支插到方块之前
        ElemSubcktParallel *p = ps->contents[bidx].d.parallel;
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

    strcpy(box->d.stCall.mapping, newMapping.toUtf8().constData());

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
    if(!Selected || Selected->selectedState == SELECTED_NONE) return;
    int i = RungContainingSelected();
    if(i < 0) return;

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
    size_t n = qMin<size_t>(static_cast<size_t>(u.size()), cap - 1);
    memcpy(dst, u.constData(), n);
    dst[n] = '\0';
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
    // 一旦写了内容就自动露出注释行；清空则收回
    s->commentShown = s->comment[0] != '\0';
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
        // 还没有注释：这一击相当于"开始写注释"，先占住显示位让绘制层起编辑框
        s->commentShown = true;
        return;
    }
    s->commentShown = !s->commentShown;
}

//-----------------------------------------------------------------------------
// Insert a rung after the given rung (or the one holding the cursor).
//-----------------------------------------------------------------------------
void Circuit::InsertRung(BOOL afterCursor, int atRung)
{
    if(_plc->numRungs >= (MAX_RUNGS - 1)) {
        LdUtil::Error(Lang::Tr("Too many rungs!"));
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
// Swap the row containing the selected element with the one under it, or do
// nothing if the rung is the last in the program.
//-----------------------------------------------------------------------------
void Circuit::PushRungDown(void)
{
    int i = RungContainingSelected();
    if(i == (_plc->numRungs-1)) return;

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
    if(i == 0) return;

    ElemSubcktSeries *temp = _plc->rungs[i];
    _plc->rungs[i] = _plc->rungs[i-1];
    _plc->rungs[i-1] = temp;

    WhatCanWeDoFromCursorAndTopology();
    ScrollSelectedIntoViewAfterNext();
}

//-----------------------------------------------------------------------------
// Start a new project. Give them one rung, with a coil (that they can
// never delete) and nothing else.
//-----------------------------------------------------------------------------
void Circuit::NewProgram(void)
{
    UndoFlush();
    FreeEntireProgram();
    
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
                while(DisplayMatrix[i+1][j] == Selected) {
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
    }

    CanInsertEnd = FALSEQ;
    CanInsertOther = TRUEQ;

    if(Selected &&
        (SelectedWhich == ELEM_COIL ||
         SelectedWhich == ELEM_RES ||
         SelectedWhich == ELEM_RS ||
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
         SelectedWhich == ELEM_READ_ADC ||
         SelectedWhich == ELEM_SET_PWM ||
         SelectedWhich == ELEM_MASTER_RELAY ||
         SelectedWhich == ELEM_SHIFT_REGISTER ||
         SelectedWhich == ELEM_LOOK_UP_TABLE ||
         SelectedWhich == ELEM_PIECEWISE_LINEAR ||
         SelectedWhich == ELEM_PERSIST ||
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
            CanInsertEnd = FALSEQ;
            CanInsertOther = FALSEQ;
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
            }
        }
    }
    if(Selected == p) {
        Selected = nullptr;
    }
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
// 方向键换选中的元件。以前它同时兼着"挪插入点"：先在当前元件上从左/右（或
// 上/下）翻到另一侧，翻到头才跳到邻居，所以要两下才动一个元件。现在插入点
// 只由鼠标点中的位置决定（见 MoveCursorMouseClick），键盘选中一律落在
// SELECTED_LEFT —— 与 MoveCursorTopLeft、插入新元件之后的默认值同一个口径。
//-----------------------------------------------------------------------------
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
            // 注释横贯整行，没有左右邻居可言
            if(SelectedWhich == ELEM_COMMENT) break;
            const int step = (keyCode == VK_LEFTQ) ? -1 : 1;
            // 多列元件（指令方块、注释以外的宽元件）在显示矩阵里占好几格，
            // 跳过同属 Selected 的格子，否则会在自己身上打转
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
            // 多行方块同理：跨行的元件要整块跳过去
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
                Selected->d.rs.q);
            break;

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

    y += FONT_HEIGHT/2;

    int gx = (x - X_PADDING)/(POS_WIDTH*FONT_WIDTH);
    int gy = (y - Y_PADDING)/(POS_HEIGHT*FONT_HEIGHT);

    // gy += ScrollYOffset;

    if(sim->IsInSimulateMode()) {
        ElemLeaf *l = DisplayMatrix[gx][gy];
        if(l && DisplayMatrixWhich[gx][gy] == ELEM_CONTACTS) {
            char *name = l->d.contacts.name;
            if(name[0] == 'X') {
                sim->SimulationToggleContact(name);
            }
        } else if(l && DisplayMatrixWhich[gx][gy] == ELEM_READ_ADC) {
            // ShowAnalogSliderPopup(l->d.readAdc.name);
        }
    } else {
        if(DisplayMatrix[gx][gy] == Selected) {
            EditSelectedElement();
        }
    }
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

    y += FONT_HEIGHT/2;

    int gx0 = (x - X_PADDING)/(POS_WIDTH*FONT_WIDTH);
    int gy0 = (y - Y_PADDING)/(POS_HEIGHT*FONT_HEIGHT);

    int gx = gx0;
    int gy = gy0 /*+ ScrollYOffset*/;

    if(VALID_LEAF(DisplayMatrix[gx][gy])) {
        int i, j;
        for(int i = 0; i < DISPLAY_MATRIX_X_SIZE; i++) {
            for(int j = 0; j < DISPLAY_MATRIX_Y_SIZE; j++) {
                if(DisplayMatrix[i][j])
                    DisplayMatrix[i][j]->selectedState = SELECTED_NONE;
            }
        }
        int dx = x - (gx0*POS_WIDTH*FONT_WIDTH + X_PADDING);
        int dy = y - (gy0*POS_HEIGHT*FONT_HEIGHT + Y_PADDING);

        int dtop = dy;
        int dbottom = POS_HEIGHT*FONT_HEIGHT - dy;
        int dleft = dx;
        int dright = POS_WIDTH*FONT_WIDTH - dx;

        int extra = 1;
        if(DisplayMatrixWhich[gx][gy] == ELEM_COMMENT) {
            dleft += gx*POS_WIDTH*FONT_WIDTH;
            dright += (ColsAvailable - gx - 1)*POS_WIDTH*FONT_WIDTH;
            extra = ColsAvailable;
        } else {
            if((gx > 0) && (DisplayMatrix[gx-1][gy] == DisplayMatrix[gx][gy])) {
                dleft += POS_WIDTH*FONT_WIDTH;
                extra = 2;
            }
            if((gx < (DISPLAY_MATRIX_X_SIZE-1)) &&
                (DisplayMatrix[gx+1][gy] == DisplayMatrix[gx][gy]))
            {
                dright += POS_WIDTH*FONT_WIDTH;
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
// 拉线连接校验：不修改结构，只返回 WIRE_* 代码。
//-----------------------------------------------------------------------------
int Circuit::WireConnectProbe(ElemLeaf *src, ElemLeaf *dst)
{
    if(!src || !dst || src == dst) return WIRE_INVALID;

    int sr, dr, spw, dpw, si, di, sw, dw;
    void *sp = nullptr, *dp = nullptr;
    if(!LocateLeaf(src, &sr, &spw, &sp, &si, &sw)) return WIRE_INVALID;
    if(!LocateLeaf(dst, &dr, &dpw, &dp, &di, &dw)) return WIRE_INVALID;
    if(sw == ELEM_COMMENT || dw == ELEM_COMMENT ||
        sw == ELEM_PLACEHOLDER || dw == ELEM_PLACEHOLDER)
    {
        return WIRE_INVALID;
    }
    if(sr != dr) return WIRE_CROSS_RUNG;

    // 锚点同一显示行＝已在一条能量线上（隐式串联），无需拉线
    int sgx, sgy, dgx, dgy;
    if(FindLeafAnchor(src, &sgx, &sgy) && FindLeafAnchor(dst, &dgx, &dgy) &&
        sgy == dgy)
    {
        return WIRE_SAME_ROW;
    }
    if(dpw == ELEM_PARALLEL_SUBCKT) {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(dp);
        if(p->count >= (MAX_ELEMENTS_IN_SUBCKT-1)) return WIRE_INVALID;
    }
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 拉线连接：把 src 摘下并插为 dst 的并联支路（above=TRUE 落在 dst 上方）。
// 结构重构全部复用既有原语（摘除 + CollapseUnnecessarySubckts + 并联包裹），
// src 元素指针直接搬移（深拷贝不需要，原元素不释放）。
//-----------------------------------------------------------------------------
int Circuit::ConnectLeavesInParallel(ElemLeaf *src, ElemLeaf *dst, BOOL above)
{
    int rc = WireConnectProbe(src, dst);
    if(rc != WIRE_OK) return rc;

    int srcRung, srcParentWhich, srcIndex, srcWhich;
    void *srcParent = nullptr;
    if(!LocateLeaf(src, &srcRung, &srcParentWhich, &srcParent, &srcIndex, &srcWhich))
        return WIRE_INVALID;

    UndoRemember();

    // 1) 从原父容器摘除 src（保留元素本体，不释放）
    ForgetFromGrid(src);
    if(srcParentWhich == ELEM_SERIES_SUBCKT) {
        ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(srcParent);
        memmove(&s->contents[srcIndex], &s->contents[srcIndex+1],
            (s->count - srcIndex - 1)*sizeof(s->contents[0]));
        (s->count)--;
    } else {
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(srcParent);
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
        // dst 直接是并联成员：newLeaf 作为相邻分支插入
        ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(dstParent);
        int j = dstIndex + (above ? 0 : 1);
        memmove(&p->contents[j+1], &p->contents[j],
            (p->count - j)*sizeof(p->contents[0]));
        p->contents[j].which = newWhich;
        p->contents[j].d.leaf = newLeaf;
        (p->count)++;
    }

    // 光标跟随新元件，刷新菜单可用性
    Selected = newLeaf;
    SelectedWhich = newWhich;
    newLeaf->selectedState = SELECTED_LEFT;
    WhatCanWeDoFromCursorAndTopology();
    return TRUEQ;
}

//-----------------------------------------------------------------------------
// 空白格落点的并联锚点：同列上下扫描最近的元件（取更近者，等距取下方），
// 须与 src 同梯级。新支路方位由落点相对锚点的几何位置决定。
//-----------------------------------------------------------------------------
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

    // 同列上下扫描最近的可连接元件：cands[0]=下方、cands[1]=上方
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
        // 落点整列都没有元件（如拖到梯级右侧空白/右母线附近）：
        // 以 src 自身为锚点，在其外侧拖出新支路
        int sgx2 = 0, sgy2 = 0;
        if(FindLeafAnchor(src, &sgx2, &sgy2))
            *pAbove = (gy < sgy2) ? TRUEQ : FALSEQ;
        *pAnchor = src;
        return WIRE_OK;
    }

    int srcRung, spw, si, sw;
    void *sp = nullptr;
    if(!LocateLeaf(src, &srcRung, &spw, &sp, &si, &sw)) return WIRE_INVALID;

    // 选锚点：优先与 src 同梯级的候选（下方优先）；没有同梯级候选 → 跨梯级
    int ar, apw, ai, aw;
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
        // 没有同梯级候选：跨梯级拉线，明确报错（若两个候选分属不同梯级，
        // 取更近者报错更贴近用户预期）
        if(cands[0] && cands[1] && dist[1] < dist[0])
            return LocateLeaf(cands[1], &ar, &apw, &ap, &ai, &aw)
                ? WIRE_CROSS_RUNG : WIRE_INVALID;
        return WIRE_CROSS_RUNG;
    }

    // 新支路方位由落点相对锚点的几何位置决定（落点在锚点下方 → 挂下侧）
    int agx = 0, agy = 0;
    if(FindLeafAnchor(pick, &agx, &agy))
        *pAbove = (gy < agy) ? TRUEQ : FALSEQ;
    else
        *pAbove = FALSEQ;
    *pAnchor = pick;
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 在锚点元件旁挂一条新触点支路（常开触点，默认名 X1，与工具箱插入一致）。
// 这是扁平梯级上创建第一条并联支路的“拉线到空白处”手势。
//-----------------------------------------------------------------------------
int Circuit::AddContactBranchAt(ElemLeaf *anchor, BOOL above)
{
    if(!anchor) return WIRE_INVALID;

    ElemLeaf *c = AllocLeaf();
    strcpy(c->d.contacts.name, "X1");
    c->d.contacts.negated = FALSEQ;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;

    UndoRemember();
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

    UndoRemember();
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

    ElemLeaf *c = AllocLeaf();
    strcpy(c->d.contacts.name, "X1");
    c->d.contacts.negated = negated;
    c->d.contacts.rising = FALSEQ;
    c->d.contacts.falling = FALSEQ;

    UndoRemember();
    if(!InsertAsParallelTo(c, ELEM_CONTACTS, anchor, above)) {
        UiPort::CheckFree(c);
        return WIRE_INVALID;
    }
    return WIRE_OK;
}

//-----------------------------------------------------------------------------
// 选中 ST_CALL 指令盒的映射维护：
//   UpdateStCallParams —— 按 ST 目录里当前的形参表补齐缺失的输入形参（喂养
//     模式下记为 形参=$wf_<实例>_<形参>）、剔除目录里已不存在的形参；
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
    const QString inst = QString::fromUtf8(box->d.stCall.instance);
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
    const auto addFormals = [&](const QStringList &list, bool feedWire) {
        for(const QString &f : list) {
            formals.insert(f);
            if(!m.contains(f)) {
                // 功能块在喂养模式下新形参接一条虚拟线位，其余留空待填
                m.insert(f, (feedWire && !inst.isEmpty())
                              ? QStringLiteral("$wf_%1_%2").arg(inst, f)
                              : QString());
                ++changed;
            }
        }
    };
    addFormals(info->inputs, true);
    addFormals(info->inOuts, true);
    addFormals(info->outputs, false);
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
// Check a line of text from a saved project file to determine whether it
// contains a leaf element (coil, contacts, etc.). If so, create an element
// for and save that in *any and *which, and return TRUE, else return FALSEQ.
//-----------------------------------------------------------------------------
BOOL Circuit::LoadLeafFromFile(char *line, void **any, int *which)
{
    ElemLeaf *l = AllocLeaf();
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
    } else if(sscanf(line, "COIL %s %d %d %d",
        l->d.coil.name, &l->d.coil.negated, &l->d.coil.setOnly,
        &l->d.coil.resetOnly)==4)
    {
        *which = ELEM_COIL;
    } else if(memcmp(line, "PLACEHOLDER", 11)==0) {
        *which = ELEM_PLACEHOLDER;
    } else if(memcmp(line, "SHORT", 5)==0) {
        *which = ELEM_SHORT;
    } else if(memcmp(line, "OPEN", 4)==0) {
        *which = ELEM_OPEN;
    } else if(memcmp(line, "MASTER_RELAY", 12)==0) {
        *which = ELEM_MASTER_RELAY;
    } else if(sscanf(line, "SHIFT_REGISTER %s %d",
        l->d.shiftRegister.name, &(l->d.shiftRegister.stages))==2)
    {
        *which = ELEM_SHIFT_REGISTER;
    } else if(memcmp(line, "OSR", 3)==0) {
        *which = ELEM_ONE_SHOT_RISING;
    } else if(memcmp(line, "OSF", 3)==0) {
        *which = ELEM_ONE_SHOT_FALLING;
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
    } else if(sscanf(line, "READ_ADC %s", l->d.readAdc.name)==1) {
        *which = ELEM_READ_ADC;
    } else if(sscanf(line, "SET_PWM %s %d", l->d.setPwm.name,
        &(l->d.setPwm.targetFreq))==2)
    {
        *which = ELEM_SET_PWM;
    } else if(sscanf(line, "UART_RECV %s", l->d.uart.name)==1) {
        *which = ELEM_UART_RECV;
    } else if(sscanf(line, "UART_SEND %s", l->d.uart.name)==1) {
        *which = ELEM_UART_SEND;
    } else if(sscanf(line, "PERSIST %s", l->d.persist.var)==1) {
        *which = ELEM_PERSIST;
    } else if(sscanf(line, "FORMATTED_STRING %s %d", l->d.fmtdStr.var, &x)==2)
    {
        if(strcmp(l->d.fmtdStr.var, "(none)")==0) {
            strcpy(l->d.fmtdStr.var, "");
        }

        char *p = line;
        int i;
        for(i = 0; i < 3; i++) {
            while(!isspace(*p)) p++;
            while( isspace(*p)) p++;
        }
        for(i = 0; i < x; i++) {
            l->d.fmtdStr.string[i] = atoi(p);
            if(l->d.fmtdStr.string[i] < 32) {
                l->d.fmtdStr.string[i] = 'X';
            }
            while(!isspace(*p) && *p) p++;
            while( isspace(*p) && *p) p++;
        }
        l->d.fmtdStr.string[i] = '\0';

        *which = ELEM_FORMATTED_STRING;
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
    } else if(sscanf(line, "PIECEWISE_LINEAR %s %s %d",
        l->d.piecewiseLinear.dest, l->d.piecewiseLinear.index,
        &(l->d.piecewiseLinear.count))==3)
    {
        char *p = line;
        int i;
        // First skip over the parts that we already sscanf'd.
        for(i = 0; i < 4; i++) {
            while((!isspace(*p)) && *p)
                p++;
            while(isspace(*p) && *p)
                p++;
        }
        // Then copy over the piecewise linear points.
        for(i = 0; i < l->d.piecewiseLinear.count*2; i++) {
            l->d.piecewiseLinear.vals[i] = atoi(p);
            while((!isspace(*p)) && *p)
                p++;
            while(isspace(*p) && *p)
                p++;
        }
        *which = ELEM_PIECEWISE_LINEAR;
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
    return ret;
}
BOOL Circuit::LoadLeafFromBuffer(const QJsonObject& obj, void **any)
{
    ElemLeaf *l = AllocLeaf();
    auto type=obj["Type"].toInt();
    switch (type) {
    case ELEM_COMMENT:{
         auto comment=obj["Comment"].toObject();
        strcpy(l->d.comment.str,comment["Str"].toString().toUtf8());
        break;
    }
    case ELEM_CONTACTS:{
        auto contact=obj["Contacts"].toObject();
        strcpy(l->d.contacts.name,contact["Name"].toString().toUtf8());
        l->d.contacts.rising=contact["Rising"].toInt();
        l->d.contacts.falling=contact["Falling"].toInt();
        l->d.contacts.negated=contact["Negated"].toInt();
        break;
      }
    case ELEM_COIL:{
        auto coil=obj["Coil"].toObject();
        strcpy(l->d.coil.name,coil["Name"].toString().toUtf8());
        l->d.coil.setOnly=coil["SetOnly"].toInt();
        l->d.coil.resetOnly=coil["ResetOnly"].toInt();
        l->d.coil.negated=coil["Negated"].toInt();
        break;
      }
    case ELEM_SHIFT_REGISTER:{
        auto shiftRegister=obj["ShiftRegister"].toObject();
        strcpy(l->d.shiftRegister.name,shiftRegister["Name"].toString().toUtf8());
        l->d.shiftRegister.stages=shiftRegister["Stages"].toInt();
        break;
      }
    case ELEM_ONE_SHOT_RISING:
    case ELEM_ONE_SHOT_FALLING:
        break;
    case ELEM_TON:
    case ELEM_TOF:
    case ELEM_RTO:{
        auto timer=obj["Timer"].toObject();
        strcpy(l->d.timer.name,timer["Name"].toString().toUtf8());
        strcpy(l->d.timer.delay,timer["Delay"].toString().toUtf8());
        break;
      }
    case ELEM_CTD:
    case ELEM_CTU:
    case ELEM_CTC:{
        auto counter=obj["Counter"].toObject();
        strcpy(l->d.counter.name,counter["Name"].toString().toUtf8());
        strcpy(l->d.counter.max,counter["Max"].toString().toUtf8());
        break;
      }
    case ELEM_RES:{
        auto reset=obj["Reset"].toObject();
        strcpy(l->d.reset.name,reset["Name"].toString().toUtf8());
        break;
      }
    case ELEM_MOVE:{
        auto move=obj["Move"].toObject();
        strcpy(l->d.move.dest,move["Dest"].toString().toUtf8());
        strcpy(l->d.move.src,move["Src"].toString().toUtf8());
        l->d.move.noEN = move["NoEN"].toInt() != 0;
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
        strcpy(l->d.math.dest,math["Dest"].toString().toUtf8());
        strcpy(l->d.math.op1,math["Op1"].toString().toUtf8());
        strcpy(l->d.math.op2,math["Op2"].toString().toUtf8());
        l->d.math.noEN = math["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_EQU:
    case ELEM_NEQ:
    case ELEM_GRT:
    case ELEM_GEQ:
    case ELEM_LEQ:
    case ELEM_LES:{
        auto cmp=obj["Cmp"].toObject();
        strcpy(l->d.cmp.op1,cmp["Op1"].toString().toUtf8());
        strcpy(l->d.cmp.op2,cmp["Op2"].toString().toUtf8());
        l->d.cmp.noEN = cmp["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_RANGE:{
        auto range=obj["Range"].toObject();
        strcpy(l->d.range.max,range["Max"].toString().toUtf8());
        strcpy(l->d.range.min,range["Min"].toString().toUtf8());
        strcpy(l->d.range.base,range["Base"].toString().toUtf8());
        strcpy(l->d.range.op,range["Op"].toString().toUtf8());
        l->d.range.noEN = range["NoEN"].toInt() != 0;
        break;
      }
    case ELEM_SERVO_MOVE:
    case ELEM_SERVO_HOME:
    case ELEM_SERVO_ENABLE:
    case ELEM_SERVO_JOG:
    case ELEM_SERVO_STOP:{
        auto servo=obj["Servo"].toObject();
        strcpy(l->d.servo.axis,servo["Axis"].toString().toUtf8());
        strcpy(l->d.servo.abs,servo["Abs"].toString().toUtf8());
        strcpy(l->d.servo.position,servo["Position"].toString().toUtf8());
        strcpy(l->d.servo.speed,servo["Speed"].toString().toUtf8());
        strcpy(l->d.servo.acc,servo["Acc"].toString().toUtf8());
        strcpy(l->d.servo.dec,servo["Dec"].toString().toUtf8());
        break;
      }
    case ELEM_ST_CALL:{
        auto stCall=obj["StCall"].toObject();
        strcpy(l->d.stCall.pou,stCall["Pou"].toString().toUtf8());
        strcpy(l->d.stCall.instance,stCall["Instance"].toString().toUtf8());
        strcpy(l->d.stCall.mapping,stCall["Mapping"].toString().toUtf8());
        break;
      }
    case ELEM_RS:{
        auto rs=obj["Rs"].toObject();
        strcpy(l->d.rs.set,rs["Set"].toString().toUtf8());
        strcpy(l->d.rs.reset,rs["Reset"].toString().toUtf8());
        strcpy(l->d.rs.q,rs["Q"].toString().toUtf8());
        break;
      }
    case ELEM_LOOK_UP_TABLE:{
        auto lookUpTable=obj["LookUpTable"].toObject();
        strcpy(l->d.lookUpTable.dest,lookUpTable["Dest"].toString().toUtf8());
        strcpy(l->d.lookUpTable.index,lookUpTable["Index"].toString().toUtf8());
        l->d.lookUpTable.count=lookUpTable["Index"].toInt();
        l->d.lookUpTable.editAsString=lookUpTable["EditAsString"].toBool();
        auto vals=lookUpTable["Vals"].toArray();
        int idx=0;
        for(auto val : vals){
            l->d.lookUpTable.vals[idx]=val.toInt();
            idx++;
        }
        break;
      }
    case ELEM_OPEN:
    case ELEM_SHORT:
        // 无操作数元件，只有 Type 字段
        break;
    default:
        UiPort::CheckFree(l);
        return FALSEQ;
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
void Circuit::CopyElement()
{
    _selectBuffer=QJsonObject();
    SaveElemToBuffer(_selectBuffer,SelectedWhich,Selected,0);
}
void Circuit::PasteElement()
{
    void* any=nullptr;
    LoadLeafFromBuffer(_selectBuffer,&any);
    int watch=_selectBuffer["Type"].toInt();
    auto em=reinterpret_cast<ElemLeaf*>(any);
    AddLeaf(watch,em);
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
        LdUtil::Error(Lang::Tr("Too many rungs!"));
        return;
    }

    int i = atRung >= 0 ? atRung : RungContainingSelected();
    if(i < 0) return;
    i++;
    memmove(&_plc->rungs[i+1], &_plc->rungs[i],
        (_plc->numRungs - i)*sizeof(_plc->rungs[0]));
    _plc->rungs[i] = LoadSeriesFromBuffer(_rungBuffer);
    (_plc->numRungs)++;
    WhatCanWeDoFromCursorAndTopology();
}
ElemSubcktSeries* Circuit::LoadSeriesFromBuffer(const QJsonObject& o)
{
    void *any;
    int which;
    ElemSubcktSeries *ret = AllocSubcktSeries();
    CopyMetaText(ret->name, MAX_NAME_LEN, o["RungName"].toString());
    CopyMetaText(ret->comment, MAX_COMMENT_LEN, o["RungComment"].toString());
    ret->collapsed = o["RungCollapsed"].toInt() != 0;
    // 老工程没有 RungCommentShown 字段：只要存过注释内容就默认露出注释行
    ret->commentShown = o.contains("RungCommentShown")
        ? o["RungCommentShown"].toInt() != 0 : ret->comment[0] != '\0';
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
        _plc->rungs[rung]=LoadSeriesFromBuffer(r.toObject());
        if(!_plc->rungs[rung])
            goto failed;
        rung++;
    }
    _plc->numRungs = rung;
    if(rung==0)
        goto failed;
    if(proj.contains("Comments")){
        _comments=proj["Comments"].toObject();
    }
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
            counter["Name"]=l->d.timer.name;
            counter["Max"]=l->d.counter.max;
            obj["Counter"]=counter;
            break;
        }
        case ELEM_RES:{
                QJsonObject reset;
                reset["Name"]=l->d.reset.name;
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
            obj["StCall"]=stCall;
            break;
        }
        case ELEM_RS: {
            QJsonObject rs;
            rs["Set"]=l->d.rs.set;
            rs["Reset"]=l->d.rs.reset;
            rs["Q"]=l->d.rs.q;
            obj["Rs"]=rs;
            break;
        }
        case ELEM_LOOK_UP_TABLE: {
                QJsonObject lookUpTable;
                lookUpTable["Dest"]=l->d.lookUpTable.dest;
                lookUpTable["Index"]=l->d.lookUpTable.index;
                lookUpTable["Count"]=l->d.lookUpTable.count;

                QJsonArray arr;
                for(int i = 0; i < l->d.lookUpTable.count; i++) {
                    arr.append(l->d.lookUpTable.vals[i]);
                }
                lookUpTable["Vals"]=arr;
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
            // 梯级元数据：只写非默认值，老工程和不带注释的新工程保持精简
            if(s->name[0]) obj["RungName"]=QString::fromUtf8(s->name);
            if(s->comment[0]) obj["RungComment"]=QString::fromUtf8(s->comment);
            if(s->collapsed) obj["RungCollapsed"]=1;
            if(s->commentShown) obj["RungCommentShown"]=1;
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
            break;
        }
        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING:
            break;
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

        case ELEM_MASTER_RELAY:
            fprintf(f, "MASTER_RELAY\n");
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

        case ELEM_READ_ADC:
            fprintf(f, "READ_ADC %s\n", l->d.readAdc.name);
            break;

        case ELEM_SET_PWM:
            fprintf(f, "SET_PWM %s %d\n", l->d.setPwm.name,
                l->d.setPwm.targetFreq);
            break;

        case ELEM_UART_RECV:
            fprintf(f, "UART_RECV %s\n", l->d.uart.name);
            break;

        case ELEM_UART_SEND:
            fprintf(f, "UART_SEND %s\n", l->d.uart.name);
            break;

        case ELEM_PERSIST:
            fprintf(f, "PERSIST %s\n", l->d.persist.var);
            break;

        case ELEM_FORMATTED_STRING: {
            int i;
            fprintf(f, "FORMATTED_STRING ");
            if(*(l->d.fmtdStr.var)) {
                fprintf(f, "%s", l->d.fmtdStr.var);
            } else {
                fprintf(f, "(none)");
            }
            fprintf(f, " %d", strlen(l->d.fmtdStr.string));
            for(i = 0; i < static_cast<int>(strlen(l->d.fmtdStr.string)); i++) {
                fprintf(f, " %d", l->d.fmtdStr.string[i]);
            }
            fprintf(f, "\n");
            break;
        }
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
        case ELEM_PIECEWISE_LINEAR: {
            int i;
            fprintf(f, "PIECEWISE_LINEAR %s %s %d", l->d.piecewiseLinear.dest,
                l->d.piecewiseLinear.index, l->d.piecewiseLinear.count);
            for(i = 0; i < l->d.piecewiseLinear.count*2; i++) {
                fprintf(f, " %d", l->d.piecewiseLinear.vals[i]);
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
