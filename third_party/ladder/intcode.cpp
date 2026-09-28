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
// Generate intermediate code for the ladder logic. Basically generate code
// for a `virtual machine' with operations chosen to be easy to compile to
// AVR or PIC16 code.
// Jonathan Westhues, Nov 2004
//-----------------------------------------------------------------------------
#include "linuxUI.h"
#include <stdio.h>
#include <setjmp.h>
#include <stdlib.h>

#include "ldmicro.h"
#include "intcode.h"
//-----------------------------------------------------------------------------
// Pretty-print the intermediate code to a file, for debugging purposes.
//-----------------------------------------------------------------------------
void IntCodeBuilder::IntDumpListing(char *outFile)
{
    FILE *f = fopen(outFile, "w");
    if(!f) {
        LdUtil::Error(Lang::Tr("Couldn't dump intermediate code to '%s'."), outFile);
    }

    int i;
    int indent = 0;
    for(int i = 0; i < _intCodeLen; i++) {

        if(_intCode[i].op == INT_END_IF) indent--;
        if(_intCode[i].op == INT_ELSE) indent--;
    
        fprintf(f, "%3d:", i);
        int j;
        for(int j = 0; j < indent; j++) fprintf(f, "    ");

        switch(_intCode[i].op) {
            case INT_SET_BIT:
                fprintf(f, "set bit '%s'", _intCode[i].name1);
                break;

            case INT_CLEAR_BIT:
                fprintf(f, "clear bit '%s'", _intCode[i].name1);
                break;

            case INT_COPY_BIT_TO_BIT:
                fprintf(f, "let bit '%s' := '%s'", _intCode[i].name1,
                    _intCode[i].name2);
                break;

            case INT_SET_VARIABLE_TO_LITERAL:
                fprintf(f, "let var '%s' := %d", _intCode[i].name1,
                    _intCode[i].literal);
                break;

            case INT_SET_VARIABLE_TO_VARIABLE:
                fprintf(f, "let var '%s' := '%s'", _intCode[i].name1,
                    _intCode[i].name2);
                break;

            case INT_SET_VARIABLE_ADD:
                fprintf(f, "let var '%s' := '%s' + '%s'", _intCode[i].name1,
                    _intCode[i].name2, _intCode[i].name3);
                break;

            case INT_SET_VARIABLE_SUBTRACT:
                fprintf(f, "let var '%s' := '%s' - '%s'", _intCode[i].name1,
                    _intCode[i].name2, _intCode[i].name3);
                break;

            case INT_SET_VARIABLE_MULTIPLY:
                fprintf(f, "let var '%s' := '%s' * '%s'", _intCode[i].name1,
                    _intCode[i].name2, _intCode[i].name3);
                break;

            case INT_SET_VARIABLE_DIVIDE:
                fprintf(f, "let var '%s' := '%s' / '%s'", _intCode[i].name1,
                    _intCode[i].name2, _intCode[i].name3);
                break;

            case INT_INCREMENT_VARIABLE:
                fprintf(f, "increment '%s'", _intCode[i].name1);
                break;

            case INT_READ_ADC:
                fprintf(f, "read adc '%s'", _intCode[i].name1);
                break;

            case INT_SET_PWM:
                fprintf(f, "set pwm '%s' %s Hz", _intCode[i].name1,
                    _intCode[i].name2);
                break;

            case INT_EEPROM_BUSY_CHECK:
                fprintf(f, "set bit '%s' if EEPROM busy", _intCode[i].name1);
                break;
            
            case INT_EEPROM_READ:
                fprintf(f, "read EEPROM[%d,%d+1] into '%s'",
                    _intCode[i].literal, _intCode[i].literal, _intCode[i].name1);
                break;

            case INT_EEPROM_WRITE:
                fprintf(f, "write '%s' into EEPROM[%d,%d+1]",
                    _intCode[i].name1, _intCode[i].literal, _intCode[i].literal);
                break;

            case INT_UART_SEND:
                fprintf(f, "uart send from '%s', done? into '%s'",
                    _intCode[i].name1, _intCode[i].name2);
                break;

            case INT_UART_RECV:
                fprintf(f, "uart recv int '%s', have? into '%s'", 
                    _intCode[i].name1, _intCode[i].name2);
                break;

            case INT_IF_BIT_SET:
                fprintf(f, "if '%s' {", _intCode[i].name1); indent++;
                break;

            case INT_IF_BIT_CLEAR:
                fprintf(f, "if not '%s' {", _intCode[i].name1); indent++;
                break;

            case INT_IF_VARIABLE_LES_LITERAL:
                fprintf(f, "if '%s' < %d {", _intCode[i].name1,
                    _intCode[i].literal); indent++;
                break;

            case INT_IF_VARIABLE_EQUALS_VARIABLE:
                fprintf(f, "if '%s' == '%s' {", _intCode[i].name1,
                    _intCode[i].name2); indent++;
                break;

            case INT_IF_VARIABLE_GRT_VARIABLE:
                fprintf(f, "if '%s' > '%s' {", _intCode[i].name1,
                    _intCode[i].name2); indent++;
                break;

            case INT_END_IF:
                fprintf(f, "}");
                break;

            case INT_ELSE:
                fprintf(f, "} else {"); indent++;
                break;

            case INT_SIMULATE_NODE_STATE:
            case INT_SIMULATE_LEAF_STATE:
                // simulation-only; the real code generators don't care
                break;

            case INT_COMMENT:
                fprintf(f, "# %s", _intCode[i].name1);
                break;

            case INT_SERVO_MOVE:
            case INT_SERVO_HOME:
            case INT_SERVO_ENABLE:
            case INT_SERVO_JOG:
            case INT_SERVO_STOP:
                fprintf(f, "servo action %d, axis %d", _intCode[i].op,
                    static_cast<int>(_intCode[i].literal));
                break;

            case INT_SERVO_PARAM:
                fprintf(f, "servo param %d := '%s'", static_cast<int>(_intCode[i].literal),
                    _intCode[i].name1);
                break;

            case INT_JMP:
                fprintf(f, "jmp %d", static_cast<int>(_intCode[i].literal));
                break;

            case INT_JMP_IF_BIT_CLEAR:
                fprintf(f, "jmp if not '%s' %d", _intCode[i].name1,
                    static_cast<int>(_intCode[i].literal));
                break;

            case INT_JMP_IF_BIT_SET:
                fprintf(f, "jmp if '%s' %d", _intCode[i].name1,
                    static_cast<int>(_intCode[i].literal));
                break;

            default:
                oops();
        }
        fprintf(f, "\n");
        fflush(f);
    }
    fclose(f);
}

//-----------------------------------------------------------------------------
// Convert a hex digit (0-9a-fA-F) to its hex value, or return -1 if the
// character is not a hex digit.
//-----------------------------------------------------------------------------
static int HexDigit(int c)
{
    if((c >= '0') && (c <= '9')) {
        return c - '0';
    } else if((c >= 'a') && (c <= 'f')) {
        return 10 + (c - 'a');
    } else if((c >= 'A') && (c <= 'F')) {
        return 10 + (c - 'A');
    }
    return -1;
}

//-----------------------------------------------------------------------------
// Generate a unique symbol (unique with each call) having the given prefix
// guaranteed not to conflict with any user symbols.
//-----------------------------------------------------------------------------
void IntCodeBuilder::GenSymParThis(char *dest)
{
    sprintf(dest, "$parThis_%04x", _genSymCountParThis);
    _genSymCountParThis++;
}
void IntCodeBuilder::GenSymParOut(char *dest)
{
    sprintf(dest, "$parOut_%04x", _genSymCountParOut);
    _genSymCountParOut++;
}
void IntCodeBuilder::GenSymOneShot(char *dest)
{
    sprintf(dest, "$oneShot_%04x", _genSymCountOneShot);
    _genSymCountOneShot++;
}
void IntCodeBuilder::GenSymContacts(char *dest)
{
    sprintf(dest, "$contacts_%04x", _genSymCountContacts);
    _genSymCountContacts++;
}
void IntCodeBuilder::GenSymFormattedString(char *dest)
{
    sprintf(dest, "$formattedString_%04x", _genSymCountFormattedString);
    _genSymCountFormattedString++;
}

bool IntUtil::GetNameAndBit(char* name,char* variableName,int& bit)
{
    QString na(name);
    auto names=na.split('.',Qt::SkipEmptyParts);
    if(names.size()<2)
        return false;
    bool isOK=false;
    auto b=names[1].toInt(&isOK);
    if(!isOK)
        return false;
    // 位号必须是 [0,63]（运行期存储宽度 int64）：原版不校验，"M1.99" 一路走到
    // 仿真器/解释器后才按 &63 回绕成 bit 35，等于静默换一个位。
    if(b < 0 || b > 63) {
        LdUtil::Error(Lang::Tr("Bit index out of range (0..63) in '%s'."), name);
        return false;
    }
    strcpy(variableName,names[0].toStdString().c_str());
    bit=b;
    return true;
}
//-----------------------------------------------------------------------------
// Compile an instruction to the program.
//-----------------------------------------------------------------------------
void IntCodeBuilder::Op(int op, char *name1, char *name2, char *name3, SWORD lit)
{
    _intCode[_intCodeLen].op = op;
    if(name1) strcpy(_intCode[_intCodeLen].name1, name1);
    if(name2) strcpy(_intCode[_intCodeLen].name2, name2);
    if(name3) strcpy(_intCode[_intCodeLen].name3, name3);
    _intCode[_intCodeLen].literal = lit;
    _intCodeLen++;
}
void IntCodeBuilder::Op(int op, char *name1, char *name2, SWORD lit)
{
    Op(op, name1, name2, nullptr, lit);
}
void IntCodeBuilder::Op(int op, char *name1, SWORD lit)
{
    Op(op, name1, nullptr, nullptr, lit);
}
void IntCodeBuilder::Op(int op, char *name1, char *name2)
{
    Op(op, name1, name2, nullptr, 0);
}
void IntCodeBuilder::Op(int op, char *name1)
{
    Op(op, name1, nullptr, nullptr, 0);
}
void IntCodeBuilder::Op(int op)
{
    Op(op, nullptr, nullptr, nullptr, 0);
}
//-----------------------------------------------------------------------------
// Compile the instruction that the simulator uses to keep track of which
// nodes are energized (so that it can display which branches of the circuit
// are energized onscreen). The MCU code generators ignore this, of course.
//-----------------------------------------------------------------------------
void IntCodeBuilder::SimState(BOOL *b, char *name)
{
    if(_isGenRun)
        return;
    _intCode[_intCodeLen].op = INT_SIMULATE_NODE_STATE;
    strcpy(_intCode[_intCodeLen].name1, name);
    _intCode[_intCodeLen].poweredAfter = b;
    _intCodeLen++;
}
void IntCodeBuilder::SimLeafState(BOOL *b, char *name)
{
    if(_isGenRun)
        return;
    _intCode[_intCodeLen].op = INT_SIMULATE_LEAF_STATE;
    strcpy(_intCode[_intCodeLen].name1, name);
    _intCode[_intCodeLen].poweredAfter = b;
    _intCodeLen++;
}
//-----------------------------------------------------------------------------
// printf-like comment function
//-----------------------------------------------------------------------------
void IntCodeBuilder::Comment(char *str, ...)
{
    va_list f;
    char buf[MAX_NAME_LEN];
    va_start(f, str);
    vsprintf(buf, str, f);
    Op(INT_COMMENT, buf);
}

//-----------------------------------------------------------------------------
// Calculate the period in scan units from the period in microseconds, and
// raise an error if the given period is unachievable.
//-----------------------------------------------------------------------------
int IntCodeBuilder::TimerPeriod(int pr)
{
    int period = (pr / _plc->cycleTime) - 1;

    if(period < 1)  {
        LdUtil::Error(Lang::Tr("Timer period too short (needs faster cycle time)."));
    }
    if(period >= (1 << 15)) {
        LdUtil::Error(Lang::Tr("Timer period too long (max 32767 times cycle time); use a "
            "slower cycle time."));
    }

    return period;
}

//-----------------------------------------------------------------------------
// Is an expression that could be either a variable name or a number a number?
//-----------------------------------------------------------------------------
BOOL IntUtil::IsNumber(char *str)
{
    if(*str == '-' || isdigit(*str)) {
        return TRUEQ;
    } else if(*str == '\'') {
        // special case--literal single character
        return TRUEQ;
    } else {
        return FALSEQ;
    }
}

//-----------------------------------------------------------------------------
// Report an error if a constant doesn't fit the runtime value width.
// 原版写成 SWORD(int64) 比 int64 上下界，条件恒假 -> 死代码；而常量的真实
// 静默截断发生在 CheckMakeNumber 的 atoll 溢出（返回 LLONG_MIN/MAX 且不报错），
// 故这里按存储宽度显式校验，并把 int32 的历史说法改为实际的 int64。
//-----------------------------------------------------------------------------
void IntUtil::CheckConstantInRange(SWORD v)
{
    if(v == LLONG_MIN || v == LLONG_MAX) {
        // atoll 溢出专用哨兵：正常程序不会用到这两个边界值
        LdUtil::Error(Lang::Tr("Constant %lld is out of range (int64 storage)."), v);
    }
}

//-----------------------------------------------------------------------------
// Try to turn a string into a constant, and raise an error if
// something bad happens when we do so (e.g. out of range).
//-----------------------------------------------------------------------------
SWORD IntUtil::CheckMakeNumber(char *str)
{
    SWORD val;

    if(*str == '\'') {
        val = str[1];
    } else {
        errno = 0;
        val = std::atoll(str);
        if(errno == ERANGE) {
            // 溢出时 atoll 返回边界值：按原文报错，避免把用户输入的数值改写后
            // 再打印，看不出是哪一个字面量出的问题。
            LdUtil::Error(Lang::Tr("Constant '%s' is out of range (int64 storage)."), str);
            val = 0;
        }
    }

    IntUtil::CheckConstantInRange(val);

    return val;
}
//-----------------------------------------------------------------------------
// Return an integer power of ten.
//-----------------------------------------------------------------------------
static int TenToThe(int x)
{
    int i;
    int r = 1;
    for(int i = 0; i < x; i++) {
        r *= 10;
    }
    return r;
}

//-----------------------------------------------------------------------------
// Compile code to evaluate the given bit of ladder logic. The rung input
// state is in stateInOut before calling and will be in stateInOut after
// calling.
//-----------------------------------------------------------------------------
char * IntCodeBuilder::VarFromExpr(char *expr, char *tempName)
{
    if(IntUtil::IsNumber(expr)) {
        Op(INT_SET_VARIABLE_TO_LITERAL, tempName, IntUtil::CheckMakeNumber(expr));
        return tempName;
    } else {
        return expr;
    }
}
void IntCodeBuilder::IntCodeFromCircuit(int which, void *any, char *stateInOut)
{
    ElemLeaf *l = static_cast<ElemLeaf *>(any);
    BOOL setLeaf=false;
    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            int i;
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            
            Comment(Lang::Tr("start series ["));
            for(i = 0; i < s->count; i++) {
                IntCodeFromCircuit(s->contents[i].which, s->contents[i].d.any,
                    stateInOut);
            }
            Comment(Lang::Tr("] finish series"));
            break;
        }
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *pf = static_cast<ElemSubcktParallel *>(any);
            // 喂养模式（CODESYS 多引脚功能块样式）：最后一个成员是带
            // 形参=$wf_<实例>_<形参> 映射对的 ST_CALL 方块。分支 m 的结果
            // 拷入第 m 个 $wf_ 临时位（方块映射引用它作为该输入形参的实参），
            // 分支不复接、不影响本级梯级状态；方块本体最后执行，EN = 本级
            // 梯级供电（stateInOut，即行 0 能量行）。
            if(pf->count >= 2 && pf->contents[pf->count-1].which == ELEM_ST_CALL) {
                ElemLeaf *feedBox =
                    static_cast<ElemLeaf *>(pf->contents[pf->count-1].d.any);
                if(strstr(feedBox->d.stCall.mapping, "$wf_")) {
                    QStringList wfActs;
                    QString mapping = QString::fromUtf8(feedBox->d.stCall.mapping);
                    for(const QString &pair : mapping.split(',')) {
                        int eq = pair.indexOf('=');
                        if(eq > 0) {
                            QString act = pair.mid(eq + 1).trimmed();
                            if(act.startsWith("$wf_")) wfActs.append(act);
                        }
                    }

                    Comment(Lang::Tr("start parallel feed ["));
                    for(int m = 0; m < pf->count-1; m++) {
                        char parThis[MAX_NAME_LEN];
                        GenSymParThis(parThis);

                        // 分支是独立的信号支路，从能量母线取电（起始为 TRUE），
                        // 不继承本级梯级状态
                        Op(INT_SET_BIT, parThis);
                        IntCodeFromCircuit(pf->contents[m].which,
                            pf->contents[m].d.any, parThis);

                        if(m < wfActs.size()) {
                            char wfName[MAX_NAME_LEN];
                            strncpy(wfName, wfActs[m].toUtf8().constData(),
                                MAX_NAME_LEN - 1);
                            wfName[MAX_NAME_LEN - 1] = '\0';
                            Op(INT_COPY_BIT_TO_BIT, wfName, parThis);
                        }
                    }
                    IntCodeFromCircuit(ELEM_ST_CALL, feedBox, stateInOut);
                    Comment(Lang::Tr("] finish parallel feed"));
                    break;
                }
            }

            char parThis[MAX_NAME_LEN];
            GenSymParThis(parThis);

            char parOut[MAX_NAME_LEN];
            GenSymParOut(parOut);

            Comment(Lang::Tr("start parallel ["));

            Op(INT_CLEAR_BIT, parOut);

            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(i = 0; i < p->count; i++) {
                Op(INT_COPY_BIT_TO_BIT, parThis, stateInOut);

                IntCodeFromCircuit(p->contents[i].which, p->contents[i].d.any,
                    parThis);

                Op(INT_IF_BIT_SET, parThis);
                Op(INT_SET_BIT, parOut);
                Op(INT_END_IF);
            }
            Op(INT_COPY_BIT_TO_BIT, stateInOut, parOut);
            Comment(Lang::Tr("] finish parallel"));

            break;
        }
        case ELEM_CONTACTS: {
            char storeName[MAX_NAME_LEN];
            GenSymContacts(storeName);
            char varName[MAX_NAME_LEN];
            int bit=0;
            auto name=l->d.contacts.name;
            QString nameQ=name;
            if(IntUtil::GetNameAndBit(name,varName,bit)){
                if(!l->d.contacts.rising&&!l->d.contacts.falling){
                    if(l->d.contacts.negated) {
                        Op(INT_IF_BIT_SET_IN_VAR, varName,bit);
                    }else{
                        Op(INT_IF_BIT_CLEAR_IN_VAR, varName,bit);
                    }
                    Op(INT_CLEAR_BIT, stateInOut);
                    Op(INT_END_IF);
                }else{
                    if(l->d.contacts.rising) {
                       Op(INT_IF_BIT_SET_IN_VAR, varName,bit);
                            Op(INT_IF_BIT_CLEAR, storeName);
                                Op(INT_SET_BIT, stateInOut);
                            Op(INT_ELSE);
                                Op(INT_CLEAR_BIT, stateInOut);
                            Op(INT_END_IF);
                       Op(INT_ELSE);
                            Op(INT_CLEAR_BIT, stateInOut);
                       Op(INT_END_IF);
                    }else if(l->d.contacts.falling) {
                        Op(INT_IF_BIT_CLEAR_IN_VAR, varName,bit);
                             Op(INT_IF_BIT_SET, storeName);
                                 Op(INT_SET_BIT, stateInOut);
                             Op(INT_ELSE);
                                 Op(INT_CLEAR_BIT, stateInOut);
                             Op(INT_END_IF);
                        Op(INT_ELSE);
                             Op(INT_CLEAR_BIT, stateInOut);
                        Op(INT_END_IF);
                    }
                    Op(INT_COPY_VAR_BIT_TO_BIT, storeName, varName,bit);
                }
            }else{
                char ctName[MAX_NAME_LEN];
                if(name[0]=='T'||name[0]=='C'){
                    sprintf(ctName, "$%s_bit", name);
                    name=ctName;
                }
                if(nameQ.toLower()=="true"){
                    if(l->d.contacts.negated) {
                        Op(INT_CLEAR_BIT, name);
                    }else{
                        Op(INT_SET_BIT, name);
                    }
                }else if(nameQ.toLower()=="false"){
                    if(!l->d.contacts.negated) {
                        Op(INT_CLEAR_BIT, name);
                    }else{
                        Op(INT_SET_BIT, name);
                    }
                }
                if(!l->d.contacts.rising&&!l->d.contacts.falling){
                    if(l->d.contacts.negated) {
                        Op(INT_IF_BIT_SET, name);
                    }else{
                        Op(INT_IF_BIT_CLEAR, name);
                    }
                    Op(INT_CLEAR_BIT, stateInOut);
                    Op(INT_END_IF);
                }else{
                    if(l->d.contacts.rising) {
                       Op(INT_IF_BIT_SET, name);
                            Op(INT_IF_BIT_CLEAR, storeName);
                                Op(INT_SET_BIT, stateInOut);
                            Op(INT_ELSE);
                                Op(INT_CLEAR_BIT, stateInOut);
                            Op(INT_END_IF);
                       Op(INT_ELSE);
                            Op(INT_CLEAR_BIT, stateInOut);
                       Op(INT_END_IF);
                    }else if(l->d.contacts.falling) {
                        Op(INT_IF_BIT_CLEAR, name);
                             Op(INT_IF_BIT_SET, storeName);
                                 Op(INT_SET_BIT, stateInOut);
                             Op(INT_ELSE);
                                 Op(INT_CLEAR_BIT, stateInOut);
                             Op(INT_END_IF);
                        Op(INT_ELSE);
                             Op(INT_CLEAR_BIT, stateInOut);
                        Op(INT_END_IF);
                    }
                    Op(INT_COPY_BIT_TO_BIT, storeName, name);
                }
            }
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), name);
            break;
        }
        case ELEM_COIL: {
        char varName[MAX_NAME_LEN];
        int bit=0;
        if(IntUtil::GetNameAndBit(l->d.contacts.name,varName,bit)){
            if(l->d.coil.negated) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_CLEAR_VARIABLE_BIT, varName,bit);
                Op(INT_ELSE);
                Op(INT_SET_VARIABLE_BIT, varName,bit);
                Op(INT_END_IF);
            } else if(l->d.coil.setOnly) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_SET_VARIABLE_BIT, varName,bit);
                Op(INT_END_IF);
            } else if(l->d.coil.resetOnly) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_CLEAR_VARIABLE_BIT, varName,bit);
                Op(INT_END_IF);
            } else {
                Op(INT_COPY_BIT_TO_VAR_BIT, varName, stateInOut ,bit);
            }
        }else{
            if(l->d.coil.negated) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_CLEAR_BIT, l->d.coil.name);
                Op(INT_ELSE);
                Op(INT_SET_BIT, l->d.coil.name);
                Op(INT_END_IF);
            } else if(l->d.coil.setOnly) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_SET_BIT, l->d.coil.name);
                Op(INT_END_IF);
            } else if(l->d.coil.resetOnly) {
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_CLEAR_BIT, l->d.coil.name);
                Op(INT_END_IF);
            } else {
                Op(INT_COPY_BIT_TO_BIT, l->d.coil.name, stateInOut);
            }
        }
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), l->d.coil.name);
            break;
        }
        case ELEM_RTO: {
            SWORD period = 0;
            char bitName[MAX_NAME_LEN];
            sprintf(bitName, "$%s_bit", l->d.timer.name);
            if(IntUtil::IsNumber(l->d.timer.delay)) {
                period = IntUtil::CheckMakeNumber(l->d.timer.delay);
                period = TimerPeriod(period);
                Op(INT_IF_VARIABLE_LES_LITERAL, l->d.timer.name, period);
            } else {
                char ct[MAX_NAME_LEN];
                sprintf(ct, "$%s_ct", l->d.timer.name);
                char storeName[MAX_NAME_LEN];
                sprintf(storeName, "$%s_mult", l->d.timer.name);
                Op(INT_SET_VARIABLE_TO_LITERAL, ct ,_plc->cycleTime);
                Op(INT_SET_VARIABLE_DIVIDE,storeName,l->d.timer.delay,ct,0);
                Op(INT_IF_VARIABLE_GRT_VARIABLE, storeName, l->d.timer.name);
            }
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_INCREMENT_VARIABLE, l->d.timer.name);
                Op(INT_END_IF);
            Op(INT_CLEAR_BIT, stateInOut);
            Op(INT_CLEAR_BIT, bitName);
            Op(INT_ELSE);
            Op(INT_SET_BIT, stateInOut);
            Op(INT_SET_BIT, bitName);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_RES:
            Op(INT_IF_BIT_SET, stateInOut);
            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.reset.name);
            Op(INT_END_IF);
            break;

        // RS 复位优先触发器（Set/Reset 合一）：本级梯级供电（EN）时，
        // SET 置位 Q、RESET 复位 Q。SET 先评估、RESET 后评估 → 两者同时
        // 有效时复位优先。Q 为位变量，状态由其自身在扫描间保持。
        case ELEM_RS:
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_SET, l->d.rs.set);
                    Op(INT_SET_BIT, l->d.rs.q);
                Op(INT_END_IF);
                Op(INT_IF_BIT_SET, l->d.rs.reset);
                    Op(INT_CLEAR_BIT, l->d.rs.q);
                Op(INT_END_IF);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), l->d.rs.q);
            break;

        case ELEM_TON: {
            SWORD period = 0;
            char bitName[MAX_NAME_LEN];
            sprintf(bitName, "$%s_bit", l->d.timer.name);
            Op(INT_IF_BIT_SET, stateInOut);
            if(IntUtil::IsNumber(l->d.timer.delay)) {
                period = IntUtil::CheckMakeNumber(l->d.timer.delay);
                period = TimerPeriod(period);
                Op(INT_IF_VARIABLE_LES_LITERAL, l->d.timer.name, period);
            } else {
                char ct[MAX_NAME_LEN];
                sprintf(ct, "$%s_ct", l->d.timer.name);
                char storeName[MAX_NAME_LEN];
                sprintf(storeName, "$%s_mult", l->d.timer.name);
                Op(INT_SET_VARIABLE_TO_LITERAL, ct ,_plc->cycleTime);
                Op(INT_SET_VARIABLE_DIVIDE,storeName,l->d.timer.delay,ct,0);
                Op(INT_IF_VARIABLE_GRT_VARIABLE, storeName, l->d.timer.name);
            }
                Op(INT_INCREMENT_VARIABLE, l->d.timer.name);
                Op(INT_CLEAR_BIT, stateInOut);
                Op(INT_CLEAR_BIT,bitName);
                Op(INT_ELSE);
                Op(INT_SET_BIT,bitName);
                Op(INT_END_IF);
            Op(INT_ELSE);
            Op(INT_CLEAR_BIT,bitName);
            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.timer.name);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_TOF: {


            // All variables start at zero by default, so by default the
            // TOF timer would start out with its output forced HIGH, until
            // it finishes counting up. This does not seem to be what
            // people expect, so add a special case to fix that up.
            char bitName[MAX_NAME_LEN];
            sprintf(bitName, "$%s_bit", l->d.timer.name);
            char antiGlitchName[MAX_NAME_LEN];
            sprintf(antiGlitchName, "$%s_antiglitch", l->d.timer.name);
            Op(INT_IF_BIT_CLEAR, antiGlitchName);
                SWORD period = 0;
                if(IntUtil::IsNumber(l->d.timer.delay)) {
                    period = IntUtil::CheckMakeNumber(l->d.timer.delay);
                    period = TimerPeriod(period);
                    Op(INT_SET_VARIABLE_TO_LITERAL, l->d.timer.name, period);
                } else {
                    Op(INT_SET_VARIABLE_TO_VARIABLE, l->d.timer.name, l->d.timer.delay,
                        0);
                }

            Op(INT_END_IF);
            Op(INT_SET_BIT, antiGlitchName);
            
            Op(INT_IF_BIT_CLEAR, stateInOut);
            if(IntUtil::IsNumber(l->d.timer.delay)) {
                period = IntUtil::CheckMakeNumber(l->d.timer.delay);
                period = TimerPeriod(period);
                Op(INT_IF_VARIABLE_LES_LITERAL, l->d.timer.name, period);
            } else {
                char ct[MAX_NAME_LEN];
                sprintf(ct, "$%s_ct", l->d.timer.name);
                char storeName[MAX_NAME_LEN];
                sprintf(storeName, "$%s_mult", l->d.timer.name);
                Op(INT_SET_VARIABLE_TO_LITERAL, ct ,_plc->cycleTime);
                Op(INT_SET_VARIABLE_DIVIDE,storeName,l->d.timer.delay,ct,0);
                Op(INT_IF_VARIABLE_GRT_VARIABLE, storeName, l->d.timer.name);
            }
                Op(INT_INCREMENT_VARIABLE, l->d.timer.name);
                Op(INT_SET_BIT, stateInOut);
                Op(INT_CLEAR_BIT, bitName);
                Op(INT_END_IF);
            Op(INT_ELSE);
            Op(INT_SET_BIT, bitName);
            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.timer.name);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_CTU: {
            SWORD max=0;
            char bitName[MAX_NAME_LEN];
            sprintf(bitName, "$%s_bit", l->d.counter.name);
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    Op(INT_INCREMENT_VARIABLE, l->d.counter.name);
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);
            if(IntUtil::IsNumber(l->d.timer.delay)) {
                max = IntUtil::CheckMakeNumber(l->d.counter.max);
                IntUtil::CheckConstantInRange(max);
                Op(INT_IF_VARIABLE_LES_LITERAL, l->d.counter.name, max);
            } else {
                Op(INT_IF_VARIABLE_GRT_VARIABLE, l->d.counter.max, l->d.counter.name);
            }
                Op(INT_CLEAR_BIT, stateInOut);
                Op(INT_CLEAR_BIT, bitName);
            Op(INT_ELSE);
                Op(INT_SET_BIT, stateInOut);
                Op(INT_SET_BIT, bitName);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_CTD: {
            SWORD max=0;
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
            char bitName[MAX_NAME_LEN];
            sprintf(bitName, "$%s_bit", l->d.counter.name);
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"), 1);
                    Op(INT_SET_VARIABLE_SUBTRACT, l->d.counter.name,
                        l->d.counter.name, Lang::Tr("$scratch"), 0);
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);

            if(IntUtil::IsNumber(l->d.timer.delay)) {
                max = IntUtil::CheckMakeNumber(l->d.counter.max);
                IntUtil::CheckConstantInRange(max);
                Op(INT_IF_VARIABLE_LES_LITERAL, l->d.counter.name, max);
            } else {
                Op(INT_IF_VARIABLE_GRT_VARIABLE, l->d.counter.name, l->d.counter.max);
            }
                Op(INT_CLEAR_BIT, stateInOut);
                Op(INT_CLEAR_BIT, bitName);
            Op(INT_ELSE);
                Op(INT_SET_BIT, stateInOut);
                Op(INT_SET_BIT, bitName);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_CTC: {
            SWORD max=0;
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    Op(INT_INCREMENT_VARIABLE, l->d.counter.name);
                    if(IntUtil::IsNumber(l->d.counter.max)) {
                        max = IntUtil::CheckMakeNumber(l->d.counter.max);
                        IntUtil::CheckConstantInRange(max);
                        Op(INT_IF_VARIABLE_LES_LITERAL, l->d.counter.name,
                            max+1);
                        Op(INT_ELSE);
                            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.counter.name,
                                static_cast<SWORD>(0));
                        Op(INT_END_IF);
                    } else {
                        Op(INT_IF_VARIABLE_GRT_VARIABLE, l->d.counter.name, l->d.counter.max);
                            Op(INT_SET_VARIABLE_TO_LITERAL, l->d.counter.name,
                                static_cast<SWORD>(0));
                        Op(INT_END_IF);
                    }
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);

            break;
        }
        case ELEM_GRT:
        case ELEM_GEQ:
        case ELEM_LES:
        case ELEM_LEQ:
        case ELEM_NEQ:
        case ELEM_EQU: {
            char *op1 = VarFromExpr(l->d.cmp.op1, Lang::Tr("$scratch"));
            char *op2 = VarFromExpr(l->d.cmp.op2, Lang::Tr("$scratch2"));
            char bitName[MAX_NAME_LEN];
            sprintf(bitName, "$%s_%s_%d_bit", l->d.cmp.op1,l->d.cmp.op2,which);
            Op(INT_SET_BIT, bitName);
            if(which == ELEM_GRT) {
                Op(INT_IF_VARIABLE_GRT_VARIABLE, op1, op2);
                Op(INT_ELSE);
            } else if(which == ELEM_GEQ) {
                Op(INT_IF_VARIABLE_GRT_VARIABLE, op2, op1);
            } else if(which == ELEM_LES) {
                Op(INT_IF_VARIABLE_GRT_VARIABLE, op2, op1);
                Op(INT_ELSE);
            } else if(which == ELEM_LEQ) {
                Op(INT_IF_VARIABLE_GRT_VARIABLE, op1, op2);
            } else if(which == ELEM_EQU) {
                Op(INT_IF_VARIABLE_EQUALS_VARIABLE, op1, op2);
                Op(INT_ELSE);
            } else if(which == ELEM_NEQ) {
                Op(INT_IF_VARIABLE_EQUALS_VARIABLE, op1, op2);
            } else oops();

            Op(INT_CLEAR_BIT, stateInOut);
            Op(INT_CLEAR_BIT, bitName);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_RANGE:{
            char *op1 = VarFromExpr(l->d.range.max, Lang::Tr("$scratch1"));
            char *op2 = VarFromExpr(l->d.range.min, Lang::Tr("$scratch2"));
            char *op3 = VarFromExpr(l->d.range.base, Lang::Tr("$scratch3"));
            char *op = VarFromExpr(l->d.range.op, Lang::Tr("$scratch"));
            Op(INT_SET_VARIABLE_ADD,Lang::Tr("$max"),op1,op3,0);
            Op(INT_SET_VARIABLE_ADD,Lang::Tr("$min"),op2,op3,0);
            char bitName[MAX_NAME_LEN];
            sprintf(bitName, "$%s_%s_%s_%s_%d_bit", l->d.range.max,l->d.range.min,
                    l->d.range.base,l->d.range.op,which);
            Op(INT_SET_BIT, bitName);
            Op(INT_IF_VARIABLE_GRT_VARIABLE,op,Lang::Tr("$max"));
                Op(INT_CLEAR_BIT, stateInOut);
                Op(INT_CLEAR_BIT, bitName);
            Op(INT_ELSE);
                Op(INT_IF_VARIABLE_GRT_VARIABLE,Lang::Tr("$min"),op);
                    Op(INT_CLEAR_BIT, stateInOut);
                    Op(INT_CLEAR_BIT, bitName);
                Op(INT_END_IF);
            Op(INT_END_IF);
            setLeaf=true;
            SimLeafState(&(l->poweredAfter), bitName);
            break;
        }
        case ELEM_ONE_SHOT_RISING: {
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);

            Op(INT_COPY_BIT_TO_BIT, Lang::Tr("$scratch"), stateInOut);
            Op(INT_IF_BIT_SET, storeName);
            Op(INT_CLEAR_BIT, stateInOut);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, Lang::Tr("$scratch"));
            break;
        }
        case ELEM_ONE_SHOT_FALLING: {
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
        
            Op(INT_COPY_BIT_TO_BIT, Lang::Tr("$scratch"), stateInOut);

            Op(INT_IF_BIT_CLEAR, stateInOut);
            Op(INT_IF_BIT_SET, storeName);
            Op(INT_SET_BIT, stateInOut);
            Op(INT_END_IF);
            Op(INT_ELSE);
            Op(INT_CLEAR_BIT, stateInOut);
            Op(INT_END_IF);

            Op(INT_COPY_BIT_TO_BIT, storeName, Lang::Tr("$scratch"));
            break;
        }
        case ELEM_MOVE: {
            if(IntUtil::IsNumber(l->d.move.dest)) {
                LdUtil::Error(Lang::Tr("Move instruction: '%s' not a valid destination."),
                    l->d.move.dest);
            }
            Op(INT_IF_BIT_SET, stateInOut);
            if(IntUtil::IsNumber(l->d.move.src)) {
                Op(INT_SET_VARIABLE_TO_LITERAL, l->d.move.dest,
                    IntUtil::CheckMakeNumber(l->d.move.src));
            } else {
                Op(INT_SET_VARIABLE_TO_VARIABLE, l->d.move.dest, l->d.move.src,
                    0);
            }
            Op(INT_END_IF);
            break;
        }

        // Servo (motion) instructions: triggered once on a rising edge of the
        // rung-in power flow (built-in one-shot, cf. ELEM_CTU). The body
        // stages every used parameter into a variable (INT_SERVO_PARAM, so
        // that the runtime only has to read fixed slots), then emits the
        // action op with the axis number as its literal.
        case ELEM_SERVO_MOVE:
        case ELEM_SERVO_HOME:
        case ELEM_SERVO_ENABLE:
        case ELEM_SERVO_JOG:
        case ELEM_SERVO_STOP: {
            if(!IntUtil::IsNumber(l->d.servo.axis)) {
                LdUtil::Error(Lang::Tr("Servo instruction: axis '%s' must be a number (0-7)."),
                    l->d.servo.axis);
            }
            int axis = static_cast<int>(IntUtil::CheckMakeNumber(l->d.servo.axis));
            if(axis < 0 || axis > 7) {
                LdUtil::Error(Lang::Tr("Servo instruction: axis %d out of range (0-7)."), axis);
            }

            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    if(which == ELEM_SERVO_MOVE) {
                        char *pos = VarFromExpr(l->d.servo.position, Lang::Tr("$sv_p"));
                        Op(INT_SERVO_PARAM, pos, nullptr, nullptr, 0);
                        char *spd = VarFromExpr(l->d.servo.speed, Lang::Tr("$sv_v"));
                        Op(INT_SERVO_PARAM, spd, nullptr, nullptr, 1);
                        char *acc = VarFromExpr(l->d.servo.acc, Lang::Tr("$sv_a"));
                        Op(INT_SERVO_PARAM, acc, nullptr, nullptr, 2);
                        char *dec = VarFromExpr(l->d.servo.dec, Lang::Tr("$sv_d"));
                        Op(INT_SERVO_PARAM, dec, nullptr, nullptr, 3);
                        char *absv = VarFromExpr(l->d.servo.abs, Lang::Tr("$sv_b"));
                        Op(INT_SERVO_PARAM, absv, nullptr, nullptr, 4);
                    } else if(which == ELEM_SERVO_JOG) {
                        char *spd = VarFromExpr(l->d.servo.speed, Lang::Tr("$sv_v"));
                        Op(INT_SERVO_PARAM, spd, nullptr, nullptr, 1);
                        char *acc = VarFromExpr(l->d.servo.acc, Lang::Tr("$sv_a"));
                        Op(INT_SERVO_PARAM, acc, nullptr, nullptr, 2);
                        char *dec = VarFromExpr(l->d.servo.dec, Lang::Tr("$sv_d"));
                        Op(INT_SERVO_PARAM, dec, nullptr, nullptr, 3);
                    } else if(which == ELEM_SERVO_ENABLE) {
                        char *en = VarFromExpr(l->d.servo.abs, Lang::Tr("$sv_e"));
                        Op(INT_SERVO_PARAM, en, nullptr, nullptr, 5);
                    }
                    int servoOp;
                    if(which == ELEM_SERVO_MOVE) {
                        servoOp = INT_SERVO_MOVE;
                    } else if(which == ELEM_SERVO_HOME) {
                        servoOp = INT_SERVO_HOME;
                    } else if(which == ELEM_SERVO_ENABLE) {
                        servoOp = INT_SERVO_ENABLE;
                    } else if(which == ELEM_SERVO_JOG) {
                        servoOp = INT_SERVO_JOG;
                    } else {
                        servoOp = INT_SERVO_STOP;
                    }
                    Op(servoOp, nullptr, nullptr, nullptr, axis);
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);
            break;
        }

        // ST 功能块/函数调用：不生成被调逻辑，只产出描述 Op（name1=POU，
        // name2=FB 实例名，name3=映射块），由 common/StLink::ExpandStCalls 在
        // 加载期按实例前缀内联展开。运行条件 = 本级梯级供电（IF 包裹）。
        // 空 POU（未配置的元件）跳过。映射按完整对分块：IntOp.name3 容量
        // MAX_NAME_LEN，超长时以 INT_ST_CALL(literal=1) 续行（链接器合并）。
        case ELEM_ST_CALL: {
            if(l->d.stCall.pou[0] == '\0')
                break;
            Op(INT_IF_BIT_SET, stateInOut);
            const char *m = l->d.stCall.mapping;
            char part[MAX_NAME_LEN];
            size_t used = 0;
            bool haveDesc = false;
            while(*m) {
                const char *comma = strchr(m, ',');
                size_t len = comma ? static_cast<size_t>(comma - m) : strlen(m);
                if(len == 0) {
                    // 跳过空对（"a=b,,c=d" 容错）
                } else if(len > MAX_NAME_LEN - 1) {
                    LdUtil::Error(Lang::Tr("ST_CALL: 映射对过长（形参/实参名过长）。"));
                    break;
                } else {
                    size_t extra = used ? len + 1 : len;
                    if(used + extra > MAX_NAME_LEN - 1 && used > 0) {
                        part[used] = '\0';
                        if(haveDesc) Op(INT_ST_CALL, nullptr, nullptr, part, 1);
                        else { Op(INT_ST_CALL, l->d.stCall.pou, l->d.stCall.instance, part, 0); haveDesc = true; }
                        used = 0;
                    }
                    if(used) part[used++] = ',';
                    memcpy(part + used, m, len);
                    used += len;
                }
                m += len + (comma ? 1 : 0);
            }
            part[used] = '\0';
            if(haveDesc) Op(INT_ST_CALL, nullptr, nullptr, part, 1);
            else Op(INT_ST_CALL, l->d.stCall.pou, l->d.stCall.instance, part, 0);
            Op(INT_END_IF);
            break;
        }

        // These four are highly processor-dependent; the int code op does
        // most of the highly specific work
        {
            case ELEM_READ_ADC:
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_READ_ADC, l->d.readAdc.name);
                Op(INT_END_IF);
                break;

            case ELEM_SET_PWM: {
                Op(INT_IF_BIT_SET, stateInOut);
                char line[80];
                // ugh; need a >16 bit literal though, could be >64 kHz
                sprintf(line, "%d", l->d.setPwm.targetFreq);
                Op(INT_SET_PWM, l->d.readAdc.name, line);
                Op(INT_END_IF);
                break;
            }
            case ELEM_PERSIST: {
                Op(INT_IF_BIT_SET, stateInOut);

                // At startup, get the persistent variable from flash.
                char isInit[MAX_NAME_LEN];
                GenSymOneShot(isInit);
                Op(INT_IF_BIT_CLEAR, isInit);
                    Op(INT_CLEAR_BIT, Lang::Tr("$scratch"));
                    Op(INT_EEPROM_BUSY_CHECK, Lang::Tr("$scratch"));
                    Op(INT_IF_BIT_CLEAR, Lang::Tr("$scratch"));
                        Op(INT_SET_BIT, isInit);
                        Op(INT_EEPROM_READ, l->d.persist.var, _eepromAddrFree);
                    Op(INT_END_IF);
                Op(INT_END_IF);

                // While running, continuously compare the EEPROM copy of
                // the variable against the RAM one; if they are different,
                // write the RAM one to EEPROM. 
                Op(INT_CLEAR_BIT, Lang::Tr("$scratch"));
                Op(INT_EEPROM_BUSY_CHECK, Lang::Tr("$scratch"));
                Op(INT_IF_BIT_CLEAR, Lang::Tr("$scratch"));
                    Op(INT_EEPROM_READ, Lang::Tr("$scratch"), _eepromAddrFree);
                    Op(INT_IF_VARIABLE_EQUALS_VARIABLE, Lang::Tr("$scratch"),
                        l->d.persist.var);
                    Op(INT_ELSE);
                        Op(INT_EEPROM_WRITE, l->d.persist.var, _eepromAddrFree);
                    Op(INT_END_IF);
                Op(INT_END_IF);

                Op(INT_END_IF);

                _eepromAddrFree += 2;
                break;
            }
            case ELEM_UART_SEND:
                Op(INT_UART_SEND, l->d.uart.name, stateInOut);
                break;

            case ELEM_UART_RECV:
                Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_UART_RECV, l->d.uart.name, stateInOut);
                Op(INT_END_IF);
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
        case ELEM_NEG:
    {
            if(IntUtil::IsNumber(l->d.math.dest)) {
                LdUtil::Error(Lang::Tr("Math instruction: '%s' not a valid destination."),
                    l->d.math.dest);
            }
            Op(INT_IF_BIT_SET, stateInOut);

            char *op1 = VarFromExpr(l->d.math.op1, Lang::Tr("$scratch"));
            char *op2 = VarFromExpr(l->d.math.op2, Lang::Tr("$scratch2"));

            int intOp;
            if(which == ELEM_ADD) {
                intOp = INT_SET_VARIABLE_ADD;
            } else if(which == ELEM_SUB) {
                intOp = INT_SET_VARIABLE_SUBTRACT;
            } else if(which == ELEM_MUL) {
                intOp = INT_SET_VARIABLE_MULTIPLY;
            } else if(which == ELEM_DIV) {
                intOp = INT_SET_VARIABLE_DIVIDE;
            } else if(which == ELEM_AND) {
                intOp = INT_SET_VARIABLE_AND;
            } else if(which == ELEM_OR) {
                intOp = INT_SET_VARIABLE_OR;
            } else if(which == ELEM_XOR) {
                intOp = INT_SET_VARIABLE_XOR;
            } else if(which == ELEM_NOT) {
                intOp = INT_SET_VARIABLE_NOT;
            } else if(which == ELEM_NEG) {
                intOp = INT_SET_VARIABLE_NEG;
            } else if(which == ELEM_SHL) {
                intOp = INT_SET_VARIABLE_SHL;
            } else if(which == ELEM_SHR) {
                intOp = INT_SET_VARIABLE_SHR;
            } else if(which == ELEM_ROL) {
                intOp = INT_SET_VARIABLE_ROL;
            } else if(which == ELEM_ROR) {
                intOp = INT_SET_VARIABLE_ROR;
            } else if(which == ELEM_MOD) {
                intOp = INT_SET_VARIABLE_MOD;
            } else oops();

            Op(intOp, l->d.math.dest, op1, op2, 0);

            Op(INT_END_IF);
            break;
        }
        case ELEM_MASTER_RELAY:
            // Tricky: must set the master control relay if we reach this
            // instruction while the master control relay is cleared, because
            // otherwise there is no good way for it to ever become set
            // again.
            Op(INT_IF_BIT_CLEAR, Lang::Tr("$mcr"));
            Op(INT_SET_BIT, Lang::Tr("$mcr"));
            Op(INT_ELSE);
            Op(INT_COPY_BIT_TO_BIT, Lang::Tr("$mcr"), stateInOut);
            Op(INT_END_IF);
            break;

        case ELEM_SHIFT_REGISTER: {
            char storeName[MAX_NAME_LEN];
            GenSymOneShot(storeName);
            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, storeName);
                    int i;
                    for(i = (l->d.shiftRegister.stages-2); i >= 0; i--) {
                        char dest[MAX_NAME_LEN+10], src[MAX_NAME_LEN+10];
                        sprintf(src, "%s%d", l->d.shiftRegister.name, i);
                        sprintf(dest, "%s%d", l->d.shiftRegister.name, i+1);
                        Op(INT_SET_VARIABLE_TO_VARIABLE, dest, src);
                    }
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, storeName, stateInOut);
            break;
        }
        case ELEM_LOOK_UP_TABLE: {
            // God this is stupid; but it will have to do, at least until I
            // add new int code instructions for this.
            int i;
            Op(INT_IF_BIT_SET, stateInOut);
            ElemLookUpTable *t = &(l->d.lookUpTable);
            for(i = 0; i < t->count; i++) {
                Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"), i);
                Op(INT_IF_VARIABLE_EQUALS_VARIABLE, t->index, Lang::Tr("$scratch"));
                    Op(INT_SET_VARIABLE_TO_LITERAL, t->dest, t->vals[i]);
                Op(INT_END_IF);
            }
            Op(INT_END_IF);
            break;
        }
        case ELEM_PIECEWISE_LINEAR: {
            // This one is not so obvious; we have to decide how best to
            // perform the linear interpolation, using our 16-bit fixed
            // point math.
            ElemPiecewiseLinear *t = &(l->d.piecewiseLinear);
            if(t->count == 0) {
                LdUtil::Error(Lang::Tr("Piecewise linear lookup table with zero elements!"));
            }
            int i;
            int xThis = t->vals[0];
            for(i = 1; i < t->count; i++) {
                if(t->vals[i*2] <= xThis) {
                    LdUtil::Error(Lang::Tr("x values in piecewise linear table must be "
                        "strictly increasing."));
                }
                xThis = t->vals[i*2];
            }
            Op(INT_IF_BIT_SET, stateInOut);
            for(i = t->count - 1; i >= 1; i--) {
                int thisDx = t->vals[i*2] - t->vals[(i-1)*2];
                int thisDy = t->vals[i*2 + 1] - t->vals[(i-1)*2 + 1];
                // The output point is given by
                //    yout = y[i-1] + (xin - x[i-1])*dy/dx
                // and this is the best form in which to keep it, numerically
                // speaking, because you can always fix numerical problems
                // by moving the PWL points closer together.
               
                // Check for numerical problems, and fail if we have them.
                if((thisDx*thisDy) >= 32767 || (thisDx*thisDy) <= -32768) {
                    LdUtil::Error(Lang::Tr("Numerical problem with piecewise linear lookup "
                        "table. Either make the table entries smaller, "
                        "or space the points together more closely.\r\n\r\n"
                        "See the help file for details."));
                }

                // Hack to avoid AVR brge issue again, since long jumps break
                Op(INT_CLEAR_BIT, Lang::Tr("$scratch"));
                Op(INT_IF_VARIABLE_LES_LITERAL, t->index, t->vals[i*2]+1);
                    Op(INT_SET_BIT, Lang::Tr("$scratch"));
                Op(INT_END_IF);
                
                Op(INT_IF_BIT_SET, Lang::Tr("$scratch"));
                Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"), t->vals[(i-1)*2]);
                Op(INT_SET_VARIABLE_SUBTRACT, Lang::Tr("$scratch"), t->index,
                    Lang::Tr("$scratch"), 0);
                Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch2"), thisDx);
                Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch3"), thisDy);
                Op(INT_SET_VARIABLE_MULTIPLY, t->dest, Lang::Tr("$scratch"), Lang::Tr("$scratch3"),
                    0);
                Op(INT_SET_VARIABLE_DIVIDE, t->dest, t->dest, Lang::Tr("$scratch2"), 0);

                Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"),
                    t->vals[(i-1)*2 + 1]);
                Op(INT_SET_VARIABLE_ADD, t->dest, t->dest, Lang::Tr("$scratch"), 0);
                Op(INT_END_IF);
            }
            Op(INT_END_IF);
            break;
        }
        case ELEM_FORMATTED_STRING: {
            // Okay, this one is terrible and ineffcient, and it's a huge pain
            // to implement, but people want it a lot. The hard part is that
            // we have to let the PLC keep cycling, of course, and also that
            // we must do the integer to ASCII conversion sensisbly, with
            // only one divide per PLC cycle.

            // This variable is basically our sequencer: it is a counter that
            // increments every time we send a character.
            char seq[MAX_NAME_LEN];
            GenSymFormattedString(seq);

            // The variable whose value we might interpolate.
            char *var = l->d.fmtdStr.var;

            // This is the state variable for our integer-to-string conversion.
            // It contains the absolute value of var, possibly with some
            // of the higher powers of ten missing.
            char convertState[MAX_NAME_LEN];
            GenSymFormattedString(convertState);

            // We might need to suppress some leading zeros.
            char isLeadingZero[MAX_NAME_LEN];
            GenSymFormattedString(isLeadingZero);

            // This is a table of characters to transmit, as a function of the
            // sequencer position (though we might have a hole in the middle
            // for the variable output)
            char outputChars[MAX_LOOK_UP_TABLE_LEN];

            BOOL mustDoMinus = FALSEQ;

            // The total number of characters that we transmit, including
            // those from the interpolated variable.
            int steps;

            // The total number of digits to convert.
            int digits = -1;

            // So count that now, and build up our table of fixed things to
            // send.
            steps = 0;
            char *p = l->d.fmtdStr.string;
            while(*p) {
                if(*p == '\\' && (isdigit(p[1]) || p[1] == '-')) {
                    if(digits >= 0) {
                        LdUtil::Error(Lang::Tr("Multiple escapes (\\0-9) present in format "
                            "string, not allowed."));
                    }
                    p++;
                    if(*p == '-') {
                        mustDoMinus = TRUEQ;
                        outputChars[steps++] = 1;
                        p++;
                    }
                    if(!isdigit(*p) || (*p - '0') > 5 || *p == '0') {
                        LdUtil::Error(Lang::Tr("Bad escape sequence following \\; for a "
                            "literal backslash, use \\\\"));
                    }
                    digits = (*p - '0');
                    int i;
                    for(i = 0; i < digits; i++) {
                        outputChars[steps++] = 0;
                    }
                } else if(*p == '\\') {
                    p++;
                    switch(*p) {
                        case 'r': outputChars[steps++] = '\r'; break;
                        case 'n': outputChars[steps++] = '\n'; break;
                        case 'b': outputChars[steps++] = '\b'; break;
                        case 'f': outputChars[steps++] = '\f'; break;
                        case '\\': outputChars[steps++] = '\\'; break;
                        case 'x': {
                            int h, l;
                            p++;
                            h = HexDigit(*p);
                            if(h >= 0) {
                                p++;
                                l = HexDigit(*p);
                                if(l >= 0) {
                                    outputChars[steps++] = (h << 4) | l;
                                    break;
                                }
                            }
                            LdUtil::Error(Lang::Tr("Bad escape: correct form is \\xAB."));
                            break;
                        }
                        default:
                            LdUtil::Error(Lang::Tr("Bad escape '\\%c'"), *p);
                            break;
                    }
                } else {
                    outputChars[steps++] = *p;
                }
                if(*p) p++;
            }

            if(digits >= 0 && (strlen(var) == 0)) {
                LdUtil::Error(Lang::Tr("Variable is interpolated into formatted string, but "
                    "none is specified."));
            } else if(digits < 0 && (strlen(var) > 0)) {
                LdUtil::Error(Lang::Tr("No variable is interpolated into formatted string, "
                    "but a variable name is specified. Include a string like "
                    "'\\-3', or leave variable name blank."));
            }

            // We want to respond to rising edges, so yes we need a one shot.
            char oneShot[MAX_NAME_LEN];
            GenSymOneShot(oneShot);

            Op(INT_IF_BIT_SET, stateInOut);
                Op(INT_IF_BIT_CLEAR, oneShot);
                    Op(INT_SET_VARIABLE_TO_LITERAL, seq, static_cast<SWORD>(0));
                Op(INT_END_IF);
            Op(INT_END_IF);
            Op(INT_COPY_BIT_TO_BIT, oneShot, stateInOut);

            // Everything that involves seqScratch is a terrible hack to
            // avoid an if statement with a big body, which is the risk
            // factor for blowing up on PIC16 page boundaries.

            char *seqScratch = Lang::Tr("$scratch3");

            Op(INT_SET_VARIABLE_TO_VARIABLE, seqScratch, seq);

            // No point doing any math unless we'll get to transmit this
            // cycle, so check that first.

            Op(INT_IF_VARIABLE_LES_LITERAL, seq, steps);
            Op(INT_ELSE);
                Op(INT_SET_VARIABLE_TO_LITERAL, seqScratch, -1);
            Op(INT_END_IF);

            Op(INT_CLEAR_BIT, Lang::Tr("$scratch"));
            Op(INT_UART_SEND, Lang::Tr("$scratch"), Lang::Tr("$scratch"));
            Op(INT_IF_BIT_SET, Lang::Tr("$scratch"));
                Op(INT_SET_VARIABLE_TO_LITERAL, seqScratch, -1);
            Op(INT_END_IF);

            // So we transmit this cycle, so check out which character.
            int i;
            int digit = 0;
            for(int i = 0; i < steps; i++) {
                if(outputChars[i] == 0) {
                    // Note gross hack to work around limit of range for
                    // AVR brne op, which is +/- 64 instructions.
                    Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"), i);
                    Op(INT_CLEAR_BIT, Lang::Tr("$scratch"));
                    Op(INT_IF_VARIABLE_EQUALS_VARIABLE, Lang::Tr("$scratch"), seqScratch);
                        Op(INT_SET_BIT, Lang::Tr("$scratch"));
                    Op(INT_END_IF);

                    Op(INT_IF_BIT_SET, Lang::Tr("$scratch"));

                    // Start the integer-to-string

                    // If there's no minus, then we have to load up
                    // convertState ourselves the first time.
                    if(digit == 0 && !mustDoMinus) {
                        Op(INT_SET_VARIABLE_TO_VARIABLE, convertState, var);
                    }
                    if(digit == 0) {
                        Op(INT_SET_BIT, isLeadingZero);
                    }
                    
                    Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"),
                        TenToThe((digits-digit)-1));
                    Op(INT_SET_VARIABLE_DIVIDE, Lang::Tr("$scratch2"), convertState,
                        Lang::Tr("$scratch"), 0);
                    Op(INT_SET_VARIABLE_MULTIPLY, Lang::Tr("$scratch"), Lang::Tr("$scratch"),
                        Lang::Tr("$scratch2"), 0);
                    Op(INT_SET_VARIABLE_SUBTRACT, convertState,
                        convertState, Lang::Tr("$scratch"), 0);
                    Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"), '0');
                    Op(INT_SET_VARIABLE_ADD, Lang::Tr("$scratch2"), Lang::Tr("$scratch2"),
                        Lang::Tr("$scratch"), 0);

                    // Suppress all but the last leading zero.
                    if(digit != (digits - 1)) {
                        Op(INT_IF_VARIABLE_EQUALS_VARIABLE, Lang::Tr("$scratch"),
                            Lang::Tr("$scratch2"));
                            Op(INT_IF_BIT_SET, isLeadingZero);
                                Op(INT_SET_VARIABLE_TO_LITERAL,
                                    Lang::Tr("$scratch2"), ' ');
                            Op(INT_END_IF);
                        Op(INT_ELSE);
                            Op(INT_CLEAR_BIT, isLeadingZero);
                        Op(INT_END_IF);
                    }

                    Op(INT_END_IF);

                    digit++;
                } else if(outputChars[i] == 1) {
                    // do the minus; ugliness to get around the BRNE jump
                    // size limit, though
                    Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"), i);
                    Op(INT_CLEAR_BIT, Lang::Tr("$scratch"));
                    Op(INT_IF_VARIABLE_EQUALS_VARIABLE, Lang::Tr("$scratch"), seqScratch);
                        Op(INT_SET_BIT, Lang::Tr("$scratch"));
                    Op(INT_END_IF);
                    Op(INT_IF_BIT_SET, Lang::Tr("$scratch"));
                       
                        // Also do the `absolute value' calculation while
                        // we're at it.
                        Op(INT_SET_VARIABLE_TO_VARIABLE, convertState, var);
                        Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch2"), ' ');
                        Op(INT_IF_VARIABLE_LES_LITERAL, var, static_cast<SWORD>(0));
                            Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch2"), '-');
                            Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"),
                                static_cast<SWORD>(0));
                            Op(INT_SET_VARIABLE_SUBTRACT, convertState,
                                Lang::Tr("$scratch"), var, 0);
                        Op(INT_END_IF);

                    Op(INT_END_IF);
                } else {
                    // just another character
                    Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch"), i);
                    Op(INT_IF_VARIABLE_EQUALS_VARIABLE, Lang::Tr("$scratch"), seqScratch);
                        Op(INT_SET_VARIABLE_TO_LITERAL, Lang::Tr("$scratch2"),
                            outputChars[i]);
                    Op(INT_END_IF);
                }
            }

            Op(INT_IF_VARIABLE_LES_LITERAL, seqScratch, static_cast<SWORD>(0));
            Op(INT_ELSE);
                Op(INT_SET_BIT, Lang::Tr("$scratch"));
                Op(INT_UART_SEND, Lang::Tr("$scratch2"), Lang::Tr("$scratch"));
                Op(INT_INCREMENT_VARIABLE, seq);
            Op(INT_END_IF);
    
            // Rung-out state: true if we're still running, else false
            Op(INT_CLEAR_BIT, stateInOut);
            Op(INT_IF_VARIABLE_LES_LITERAL, seq, steps);
                Op(INT_SET_BIT, stateInOut);
            Op(INT_END_IF);
            break;
        }
        case ELEM_OPEN:
            Op(INT_CLEAR_BIT, stateInOut);
            break;

        case ELEM_SHORT:
            // goes straight through
            break;

        case ELEM_PLACEHOLDER:
            LdUtil::Error(
              Lang::Tr("Empty row; delete it or add instructions before compiling."));
            break;

        default:
            oops();
            break;
    }

    if(which != ELEM_SERIES_SUBCKT && which != ELEM_PARALLEL_SUBCKT&&!setLeaf) {
        // then it is a leaf; let the simulator know which leaf it
        // should be updating for display purposes
        SimState(&(l->poweredAfter), stateInOut);
    }
}
//-----------------------------------------------------------------------------
// Generate intermediate code for the entire program. Return TRUE if it worked,
// else FALSE.
//-----------------------------------------------------------------------------
BOOL IntCodeBuilder::GenerateIntermediateCode()
{
    _genSymCountParThis = 0;
    _genSymCountParOut = 0;
    _genSymCountOneShot = 0;
    _genSymCountContacts = 0;
    _genSymCountFormattedString = 0;

    // The EEPROM addresses for the `Make Persistent' op are assigned at
    // int code generation time.
    _eepromAddrFree = 0;
    
    _intCodeLen = 0;
    memset(_intCode, 0, sizeof(_intCode));

//    if(setjmp(CompileErrorBuf) != 0) {
//        return FALSE;
//    }

    Op(INT_SET_BIT, Lang::Tr("$mcr"));

    int i;
    for(int i = 0; i < _plc->numRungs; i++) {
        if(_plc->rungs[i]->count == 1 &&
            _plc->rungs[i]->contents[0].which == ELEM_COMMENT)
        {
            // nothing to do for this one
            continue;
        }
        Comment(Lang::Tr(""));
        Comment(Lang::Tr("start rung %d"), i+1);
        Op(INT_COPY_BIT_TO_BIT, Lang::Tr("$rung_top"), Lang::Tr("$mcr"));
        SimState(&(_plc->rungPowered[i]), Lang::Tr("$rung_top"));
        IntCodeFromCircuit(ELEM_SERIES_SUBCKT, _plc->rungs[i], Lang::Tr("$rung_top"));
    }

    return TRUEQ;
}
IntCodeBuilder::IntCodeBuilder(PlcProgram* plc):
    _plc(plc)
{
    _intCode=new IntOp[MAX_INT_OPS]{};
}
IntCodeBuilder::IntCodeBuilder(PlcProgram* plc,IntOp* opPtr,int len):
     _plc(plc),_intCode(opPtr),_intCodeLen(len),_isInitOut(true)
{
}
void IntCodeBuilder::Release()
{
    if(!_isInitOut){
        delete [] _intCode;
        _intCode=nullptr;
    }
}
