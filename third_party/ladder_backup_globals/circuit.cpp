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
#include <QJsonObject>
#include <QJsonArray>
//-----------------------------------------------------------------------------
// Convenience routines for allocating frequently-used data structures.
//-----------------------------------------------------------------------------
ElemLeaf * Circuit::AllocLeaf(void)
{
    return static_cast<ElemLeaf *>(CheckMalloc(sizeof(ElemLeaf)));
}
ElemSubcktSeries * Circuit::AllocSubcktSeries(void)
{
    return static_cast<ElemSubcktSeries *>(CheckMalloc(sizeof(ElemSubcktSeries)));
}
ElemSubcktParallel * Circuit::AllocSubcktParallel(void)
{
    return static_cast<ElemSubcktParallel *>(CheckMalloc(sizeof(ElemSubcktParallel)));
}
void ManageLineEnding(char* line)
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
                CheckFree(newElem);
                s->contents[i].which = newWhich;
                SelectedWhich = newWhich;
                return TRUEQ;
            }
            if(s->count >= (MAX_ELEMENTS_IN_SUBCKT-1)) {
                Error(_("Too many elements in subcircuit!"));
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
                Error(_("Too many elements in subcircuit!"));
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
        CheckFree(c);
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
        CheckFree(c);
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
        CheckFree(c);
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
        CheckFree(c);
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
        CheckFree(c);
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
        CheckFree(c);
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
        CheckFree(c);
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
        CheckFree(c);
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
        CheckFree(c);
    }
}
void Circuit::AddTimer(int which)
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.timer.name, "T1");
    strcpy(t->d.timer.delay, "100");
    if(!AddLeaf(which, t)){
        CheckFree(t);
    }
}
void Circuit::AddEmpty(int which)
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    if(!AddLeaf(which, t)){
        CheckFree(t);
    }
}
void Circuit::AddReset(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.reset.name, "T1");
    if(!AddLeaf(ELEM_RES, t)){
        CheckFree(t);
    }
}
void Circuit::AddShiftRegister(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.shiftRegister.name, "reg");
    t->d.shiftRegister.stages = 16;

    if(!AddLeaf(ELEM_SHIFT_REGISTER, t)){
        CheckFree(t);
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
        CheckFree(t);
    }
}
void Circuit::AddMove(void)
{
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.move.dest, "dest");
    strcpy(t->d.move.src, "src");
    if(!AddLeaf(ELEM_MOVE, t)){
        CheckFree(t);
    }
}
void Circuit::AddMath(int which)
{
    if(!CanInsertEnd) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.math.dest, "dest");
    strcpy(t->d.math.op1, "src");
    strcpy(t->d.math.op2, "1");
    if(!AddLeaf(which, t)){
        CheckFree(t);
    }
}
void Circuit::AddCmp(int which)
{
    if(!CanInsertOther) return;

    ElemLeaf *t = AllocLeaf();
    strcpy(t->d.cmp.op1, "var");
    strcpy(t->d.cmp.op2, "1");
    if(!AddLeaf(which, t)){
        CheckFree(t);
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
    if(!AddLeaf(ELEM_RANGE, t)){
        CheckFree(t);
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
        CheckFree(t);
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
        CheckFree(t);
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
        CheckFree(t);
    }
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
                            CheckFree(s2);
                        } else {
                            s->contents[i].which = p->contents[0].which;
                            s->contents[i].d.any = p->contents[0].d.any;
                        }
                        CheckFree(p);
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
                            CheckFree(p2);
                        } else {
                            p->contents[i].which = s->contents[0].which;
                            p->contents[i].d.any = s->contents[0].d.any;
                        }
                        CheckFree(s);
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
                    CheckFree(s->contents[i].d.any);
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
                    CheckFree(p->contents[i].d.any);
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
            CheckFree(s);
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(int i = 0; i < p->count; i++) {
                FreeCircuit(p->contents[i].which, p->contents[i].d.any);
            }
            CheckFree(p);
            break;
        }
        CASE_LEAF
            ForgetFromGrid(any);
            CheckFree(any);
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
// Delete the rung that contains the cursor.
//-----------------------------------------------------------------------------
void Circuit::DeleteSelectedRung(void)
{
    if(_plc->numRungs == 1) {
        Error(_("Cannot delete rung; program must have at least one rung."));
        return;
    }

    int gx, gy;
    BOOL foundCursor;
    foundCursor = FindSelected(&gx, &gy);

    int i = RungContainingSelected();
    if(i < 0) return;

    FreeCircuit(ELEM_SERIES_SUBCKT, _plc->rungs[i]);
    _plc->numRungs--;
    memmove(&_plc->rungs[i], &_plc->rungs[i+1],
        (_plc->numRungs - i)*sizeof(_plc->rungs[0]));

    if(foundCursor) MoveCursorNear(gx, gy);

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
// Insert a rung either before or after the rung that contains the cursor.
//-----------------------------------------------------------------------------
void Circuit::InsertRung(BOOL afterCursor)
{
    if(_plc->numRungs >= (MAX_RUNGS - 1)) {
        Error(_("Too many rungs!"));
        return;
    }
    
    int i = RungContainingSelected();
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
// Move the cursor in response to a keyboard command (arrow keys). Basically
// we move the cursor within the currently selected element until we hit
// the edge (e.g. left edge for VK_LEFT), and then we see if we can select
// a new item that would let us keep going.
//-----------------------------------------------------------------------------
void Circuit::MoveCursorKeyboard(int keyCode)
{
    if(!Selected || Selected->selectedState == SELECTED_NONE) {
        MoveCursorTopLeft();
        return;
    }

    switch(keyCode) {
        case VK_LEFTQ: {
            if(!Selected || Selected->selectedState == SELECTED_NONE) {
                break;
            }
            if(Selected->selectedState != SELECTED_LEFT) {
                SelectElement(-1, -1, SELECTED_LEFT);
                break;
            }
            if(SelectedWhich == ELEM_COMMENT) break;
            int i, j;
            if(FindSelected(&i, &j)) {
                i--;
                while(i >= 0 && (!VALID_LEAF(DisplayMatrix[i][j]) ||
                    (DisplayMatrix[i][j] == Selected)))
                {
                    i--;
                }
                if(i >= 0) {
                    SelectElement(i, j, SELECTED_RIGHT);
                }
            }
            break;
        }
        case VK_RIGHTQ: {
            if(!Selected || Selected->selectedState == SELECTED_NONE) {
                break;
            }
            if(Selected->selectedState != SELECTED_RIGHT) {
                SelectElement(-1, -1, SELECTED_RIGHT);
                break;
            }
            if(SelectedWhich == ELEM_COMMENT) break;
            int i, j;
            if(FindSelected(&i, &j)) {
                i++;
                while(i < DISPLAY_MATRIX_X_SIZE &&
                    !VALID_LEAF(DisplayMatrix[i][j]))
                {
                    i++;
                }
                if(i != DISPLAY_MATRIX_X_SIZE) {
                    SelectElement(i, j, SELECTED_LEFT);
                }
            }
            break;
        }
        case VK_UPQ: {
            if(!Selected || Selected->selectedState == SELECTED_NONE) {
                break;
            }
            if(Selected->selectedState != SELECTED_ABOVE &&
                SelectedWhich != ELEM_PLACEHOLDER)
            {
                SelectElement(-1, -1, SELECTED_ABOVE);
                break;
            }
            int i, j;
            if(FindSelected(&i, &j)) {
                j--;
                while(j >= 0 && !VALID_LEAF(DisplayMatrix[i][j]))
                    j--;
                if(j >= 0) {
                    SelectElement(i, j, SELECTED_BELOW);
                }
            }
            break;
        }
        case VK_DOWNQ: {
            if(!Selected || Selected->selectedState == SELECTED_NONE) {
                break;
            }
            if(Selected->selectedState != SELECTED_BELOW &&
                SelectedWhich != ELEM_PLACEHOLDER)
            {
                SelectElement(-1, -1, SELECTED_BELOW);
                break;
            }
            int i, j;
            if(FindSelected(&i, &j)) {
                j++;
                while(j < DISPLAY_MATRIX_Y_SIZE &&
                    !VALID_LEAF(DisplayMatrix[i][j]))
                {
                    j++;
                }
                if(j != DISPLAY_MATRIX_Y_SIZE) {
                    SelectElement(i, j, SELECTED_ABOVE);
                } /*else if(ScrollYOffsetMax - ScrollYOffset < 3) {
                    // special case: scroll the end marker into view
                    ScrollYOffset = ScrollYOffsetMax;
                    RefreshScrollbars();
                }*/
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
            ShowCommentDialog(Selected->d.comment.str);
            break;

        case ELEM_CONTACTS:
            ShowContactsDialog(&(Selected->d.contacts.negated),
                &(Selected->d.contacts.rising), &(Selected->d.contacts.falling),
                Selected->d.contacts.name);
            break;

        case ELEM_COIL:
            ShowCoilDialog(&(Selected->d.coil.negated),
                &(Selected->d.coil.setOnly), &(Selected->d.coil.resetOnly),
                Selected->d.coil.name);
            break;

        case ELEM_TON:
        case ELEM_TOF:
        case ELEM_RTO:
            ShowTimerDialog(SelectedWhich, Selected->d.timer.delay,
                Selected->d.timer.name);
            break;

        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC:
            ShowCounterDialog(SelectedWhich, Selected->d.counter.max,
                Selected->d.counter.name);
            break;

        case ELEM_SERVO_MOVE:
        case ELEM_SERVO_HOME:
        case ELEM_SERVO_ENABLE:
        case ELEM_SERVO_JOG:
        case ELEM_SERVO_STOP:
            ShowServoDialog(&SelectedWhich, Selected);
            break;

        case ELEM_ST_CALL:
            ShowStCallDialog(Selected);
            break;

        case ELEM_EQU:
        case ELEM_NEQ:
        case ELEM_GRT:
        case ELEM_GEQ:
        case ELEM_LES:
        case ELEM_LEQ:
            ShowCmpDialog(SelectedWhich, Selected->d.cmp.op1,
                Selected->d.cmp.op2);
            break;
        case ELEM_RANGE:
            ShowRangeDialog(Selected->d.range.max,Selected->d.range.min,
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
            ShowMathDialog(SelectedWhich, Selected->d.math.dest,
                Selected->d.math.op1, Selected->d.math.op2);
            break;

        case ELEM_RES:
            ShowResetDialog(Selected->d.reset.name);
            break;

        case ELEM_MOVE:
            ShowMoveDialog(Selected->d.move.dest, Selected->d.move.src);
            break;


        case ELEM_SHIFT_REGISTER:
            ShowShiftRegisterDialog(Selected->d.shiftRegister.name,
                &(Selected->d.shiftRegister.stages));
            break;

        case ELEM_LOOK_UP_TABLE:
            ShowLookUpTableDialog(Selected);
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
        CheckFree(l);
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
        break;
      }
    case ELEM_RANGE:{
        auto range=obj["Range"].toObject();
        strcpy(l->d.range.max,range["Max"].toString().toUtf8());
        strcpy(l->d.range.min,range["Min"].toString().toUtf8());
        strcpy(l->d.range.base,range["Base"].toString().toUtf8());
        strcpy(l->d.range.op,range["Op"].toString().toUtf8());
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
    default:
        CheckFree(l);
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
void Circuit::CopyRung()
{
    _rungBuffer=QJsonObject();
    auto i=RungContainingSelected();
    if(i>=0)
        SaveElemToBuffer(_rungBuffer,ELEM_SERIES_SUBCKT,_plc->rungs[i],0);
}
void Circuit::MoveRung()
{
    _rungBuffer=QJsonObject();
    auto i=RungContainingSelected();
    if(i>=0)
        SaveElemToBuffer(_rungBuffer,ELEM_SERIES_SUBCKT,_plc->rungs[i],0);
    DeleteSelectedRung();
}
void Circuit::PasteRung()
{
    if(_plc->numRungs >= (MAX_RUNGS - 1)) {
        Error(_("Too many rungs!"));
        return;
    }

    int i = RungContainingSelected();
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
    Error(_("File format error; perhaps this program is for a newer version "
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
    Error(_("File format error; perhaps this program is for a newer version "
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
                obj["Cmp"]=cmp;
                break;
            }
        case ELEM_RANGE: {
            QJsonObject range;
            range["Max"]=l->d.range.max;
            range["Min"]=l->d.range.min;
            range["Base"]=l->d.range.base;
            range["Op"]=l->d.range.op;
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
            s = _("TON"); goto timer;
        case ELEM_TOF:
            s = _("TOF"); goto timer;
        case ELEM_RTO:
            s = _("RTO"); goto timer;

timer:
            fprintf(f, "%s %s %s\n", s, l->d.timer.name, l->d.timer.delay);
            break;

        case ELEM_CTU:
            s = _("CTU"); goto counter;
        case ELEM_CTD:
            s = _("CTD"); goto counter;
        case ELEM_CTC:
            s = _("CTC"); goto counter;

counter:
            fprintf(f, "%s %s %s\n", s, l->d.counter.name, l->d.counter.max);
            break;

        case ELEM_RES:
            fprintf(f, "RES %s\n", l->d.reset.name);
            break;

        case ELEM_MOVE:
            fprintf(f, "MOVE %s %s\n", l->d.move.dest, l->d.move.src);
            break;

        case ELEM_ADD: s = _("ADD"); goto math;
        case ELEM_SUB: s = _("SUB"); goto math;
        case ELEM_MUL: s = _("MUL"); goto math;
        case ELEM_DIV: s = _("DIV"); goto math;
        case ELEM_MOD: s = _("MOD"); goto math;
        case ELEM_SHL: s = _("SHL"); goto math;
        case ELEM_SHR: s = _("SHR"); goto math;
        case ELEM_ROL: s = _("ROL"); goto math;
        case ELEM_ROR: s = _("ROR"); goto math;
        case ELEM_AND: s = _("AND"); goto math;
        case ELEM_OR:  s = _("OR"); goto math;
        case ELEM_XOR: s = _("XOR"); goto math;
        case ELEM_NOT: s = _("NOT"); goto math;
        case ELEM_NEG: s = _("NEG"); goto math;
math:
            fprintf(f, "%s %s %s %s\n", s, l->d.math.dest, l->d.math.op1,
                l->d.math.op2);
            break;

        case ELEM_EQU: s = _("EQU"); goto cmp;
        case ELEM_NEQ: s = _("NEQ"); goto cmp;
        case ELEM_GRT: s = _("GRT"); goto cmp;
        case ELEM_GEQ: s = _("GEQ"); goto cmp;
        case ELEM_LES: s = _("LES"); goto cmp;
        case ELEM_LEQ: s = _("LEQ"); goto cmp;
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
