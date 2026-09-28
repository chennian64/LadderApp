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
// Routines to simulate the logic interactively, for testing purposes. We can
// simulate in real time, triggering off a Windows timer, or we can 
// single-cycle it. The GUI acts differently in simulation mode, to show the
// status of all the signals graphically, show how much time is left on the
// timers, etc.
// Jonathan Westhues, Nov 2004
//-----------------------------------------------------------------------------
#include <stdio.h>
#include<iostream>
#include <stdlib.h>
#include <limits.h>
#include <set>
#include "ldmicro.h"
#include "intcode.h"
#include "simulate.h"
#include <QJsonObject>

namespace {
// 仿真器遇到"本就不该出现在解释序列里"的 Op 或失配的 IF 结构时，原版 oops()
// = 报错并 exit(1)，等于一个旧工程就能让编辑器进程消失。这里改为按 opcode
// 只报一次并结束当前段（与运行期 IrInterpreter 的降级行为一致）。
void ReportSkippedOp(int op)
{
    static std::set<int> reported;
    if(reported.insert(op).second) {
        LdUtil::Error(Lang::Tr("Simulation: instruction %d is not simulated; "
            "skipping the rest of this section."), op);
    }
}
void ReportNestingError(int line)
{
    static bool reported = false;
    if(!reported) {
        reported = true;
        LdUtil::Error(Lang::Tr("Simulation: unbalanced IF/END_IF in generated "
            "code (line %d); aborting this section."), line);
    }
}
// 位掩码：原版到处是字面量左移未取模，bit 来自未校验的 name.N（可达 99）即 UB；
// 这里统一按 64 位存储宽度取模，与运行期 kShiftMask 一致。
long long BitMask(long long bit)
{
    return 1LL << (bit & 63);
}
}  // namespace

void Simulate::SetName(char* name,char* display)
{
    auto f=_commments.find(name);
    if(f!=_commments.end()){
        f->second=display;
    }else{
        _commments.insert(std::make_pair(name,display));
    }
}
const char* Simulate::GetName(char* name)const
{
    auto f=_commments.find(name);
    if(f==_commments.end()){
        return "";
    }
    return f->second.c_str();
}
void Simulate::SetComments(const QJsonObject& comms)
{
    for(auto it=comms.begin();it!=comms.end();it++){
        auto name=it.key().toStdString();
        auto display=it.value().toString().toStdString();
        auto f=_commments.find(name);
        if(f!=_commments.end()){
            f->second=display;
        }else{
            _commments.insert(std::make_pair(name,display));
        }
    }
}
QJsonObject Simulate::GetComments()const
{
    QJsonObject o;
    for(auto it=_commments.begin();it!=_commments.end();it++){
        auto name=QString::fromStdString(it->first);
        auto display=QString::fromStdString(it->second);
        o[name]=display;
    }
    return o;
}
//-----------------------------------------------------------------------------
// Query the state of a single-bit element (relay, digital in, digital out).
// Looks in the SingleBitItems list; if an item is not present then it is
// FALSE by default.
//-----------------------------------------------------------------------------
BOOL Simulate::SingleBitOn(char *name)
{
    auto f=_singleBitItems.find(name);
    if(f!=_singleBitItems.end()){
        return f->second.powered;
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// Set the state of a single-bit item. Adds it to the list if it is not there
// already.
//-----------------------------------------------------------------------------
void Simulate::SetSingleBit(char *name, BOOL state)
{
    auto f=_singleBitItems.find(name);
    if(f!=_singleBitItems.end()){
        f->second.powered=state;
    }else{
        SingleBitItem item{state};
        _singleBitItems.insert(std::make_pair(std::string(name),item));
    }
}

//-----------------------------------------------------------------------------
// Count a timer up (i.e. increment its associated count by 1). Must already
// exist in the table.
//-----------------------------------------------------------------------------
void Simulate::IncrementVariable(char *name)
{
    auto f=_variables.find(name);
    if(f!=_variables.end()){
        f->second.val++;
        return;
    }
    // 与运行期一致（IrInterpreter 的 OP_INCREMENT 自动建 0 后 +1），
    // 原版在此 oops() 会 exit(1)。
    SetSimulationVariable(name, 1);
}

//-----------------------------------------------------------------------------
// Set a variable to a value.
//-----------------------------------------------------------------------------
void Simulate::SetSimulationVariable(char *name, SWORD val)
{
    auto f=_variables.find(name);
    if(f!=_variables.end()){
        f->second.val=val;
        return;
    }
    MarkUsedVariable(name, VAR_FLAG_OTHERWISE_FORGOTTEN);
    SetSimulationVariable(name, val);
}

//-----------------------------------------------------------------------------
// 在线监控值通道：快照直写仿真存储。位名（X/Y/R 前缀）写 _singleBitItems
// 使 SingleBitOn/DescribeForIoList 直接可用，其余（T/计数器/ST 变量）写
// _variables；不触碰 usedFlags/intcode，仅作方块值芯片的显示数据源。
//-----------------------------------------------------------------------------
void Simulate::PushMonitorValues(const std::map<std::string,long long>& values)
{
    _monitorValues = values;
    _monitorActive = true;
    for(const auto& kv : values) {
        const std::string& name = kv.first;
        char buf[MAX_NAME_LEN+8];
        if(name.size() >= sizeof(buf)) continue;
        strcpy(buf, name.c_str());
        if(buf[0]=='X' || buf[0]=='Y' || buf[0]=='R') {
            SetSingleBit(buf, kv.second ? TRUEQ : FALSEQ);
        } else {
            SetSimulationVariable(buf, (SWORD)kv.second);
        }
    }
    emit Update();
}

void Simulate::ClearMonitorValues()
{
    _monitorValues.clear();
    _monitorActive = false;
    emit Update();
}

//-----------------------------------------------------------------------------
// Read a variable's value.
//-----------------------------------------------------------------------------
SWORD Simulate::GetSimulationVariable(char *name)
{
    auto f=_variables.find(name);
    if(f!=_variables.end()){
        return f->second.val;
    }
    MarkUsedVariable(name, VAR_FLAG_OTHERWISE_FORGOTTEN);
    return GetSimulationVariable(name);
}

//-----------------------------------------------------------------------------
// Set the shadow copy of a variable associated with a READ ADC operation. This
// will get committed to the real copy when the rung-in condition to the
// READ ADC is true.
//-----------------------------------------------------------------------------
void Simulate::SetAdcShadow(char *name, SWORD val)
{
    auto f=_adcShadows.find(name);
    if(f!=_adcShadows.end()){
        f->second.val=val;
    }
    AdcShadow item{val};
    _adcShadows.insert(std::make_pair(std::string(name),item));
}

//-----------------------------------------------------------------------------
// Return the shadow value of a variable associated with a READ ADC. This is
// what gets copied into the real variable when an ADC read is simulated.
//-----------------------------------------------------------------------------
SWORD Simulate::GetAdcShadow(char *name)
{
    auto f=_adcShadows.find(name);
    if(f!=_adcShadows.end()){
        return f->second.val;
    }
    return 0;
}

//-----------------------------------------------------------------------------
// Mark how a variable is used; a series of flags that we can OR together,
// then we can check to make sure that only valid combinations have been used
// (e.g. just a TON, an RTO with its reset, etc.). Returns nullptr for success,
// else an error string.
//-----------------------------------------------------------------------------
char * Simulate::MarkUsedVariable(char *name, DWORD flag)
{
    auto f=_variables.find(name);
    if(f==_variables.end()){
        Variable v{0,flag};
        _variables.insert(std::make_pair(std::string(name),v));
        return nullptr;
    }
    // 已登记过：先查冲突，再累计标志（原实现两种情况都返回 nullptr，
    // 使 MarkWithCheck 的错误分支永不可达）。
    DWORD have = f->second.usedFlags;
    DWORD mine = flag & ~VAR_FLAG_OTHERWISE_FORGOTTEN;
    DWORD was  = have & ~VAR_FLAG_OTHERWISE_FORGOTTEN;
    f->second.usedFlags = have | flag;
    return ConflictText(was, mine);
}

//-----------------------------------------------------------------------------
// 同一变量名被两类互斥用途登记时的错误文案；nullptr = 合法组合。
// 规则：定时器(TON/TOF/RTO)、计数器(CTU/CTD/CTC)、复位(RES)、通用(ANY)四类
// 互斥，唯一例外是 RTO 允许配 RES；同类不互斥（如 RS 的三个操作数均记 ANY）。
//-----------------------------------------------------------------------------
char * Simulate::ConflictText(DWORD had, DWORD add)
{
    constexpr DWORD TIMER = VAR_FLAG_TON | VAR_FLAG_TOF | VAR_FLAG_RTO;
    constexpr DWORD COUNT = VAR_FLAG_CTU | VAR_FLAG_CTD | VAR_FLAG_CTC;
    auto kind = [](DWORD f) -> int {
        if(f & TIMER) return 1;
        if(f & COUNT) return 2;
        if(f & VAR_FLAG_RES) return 3;
        if(f & VAR_FLAG_ANY) return 4;
        return 0;
    };
    int a = kind(had), b = kind(add);
    if(a == 0 || b == 0 || a == b)
        return nullptr;
    if((a == 1 && b == 3) || (a == 3 && b == 1))  // RTO 与其 RES 同名是合法的
        return nullptr;
    if((had & TIMER) && (add & TIMER))            // TON 与 TOF 同名仍冲突
        return Lang::Tr("used as two timers");
    if((had & COUNT) && (add & COUNT))
        return Lang::Tr("used as two counters");
    return Lang::Tr("used as both a timer/counter and a general variable");
}

//-----------------------------------------------------------------------------
// Check for duplicate uses of a single variable. For example, there should
// not be two TONs with the same name. On the other hand, it would be okay
// to have an RTO with the same name as its reset; in fact, verify that
// there must be a reset for each RTO.
//-----------------------------------------------------------------------------
void Simulate::MarkWithCheck(char *name, int flag)
{
    char *s = MarkUsedVariable(name, flag);
    if(s) {
        LdUtil::Error(Lang::Tr("Variable for '%s' incorrectly assigned: %s."), name, s);
    }
}

void Simulate::CheckVariableNamesCircuit(int which, void *elem)
{
    ElemLeaf *l = static_cast<ElemLeaf *>(elem);
    DWORD flag;

    switch(which) {
        case ELEM_SERIES_SUBCKT: {
            int i;
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(elem);
            for(i = 0; i < s->count; i++) {
                CheckVariableNamesCircuit(s->contents[i].which,
                    s->contents[i].d.any);
            }
            break;
        }

        case ELEM_PARALLEL_SUBCKT: {
            int i;
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(elem);
            for(i = 0; i < p->count; i++) {
                CheckVariableNamesCircuit(p->contents[i].which,
                    p->contents[i].d.any);
            }
            break;
        }
        
        case ELEM_RTO:
        case ELEM_TOF:
        case ELEM_TON:
            if(which == ELEM_RTO)
                flag = VAR_FLAG_RTO;
            else if(which == ELEM_TOF)
                flag = VAR_FLAG_TOF;
            else if(which == ELEM_TON)
                flag = VAR_FLAG_TON;
            else {
                LdUtil::Error(Lang::Tr("Timer element type %d not handled."), which);
                return;
            }

            MarkWithCheck(l->d.timer.name, flag);

            break;

        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC:
            if(which == ELEM_CTU)
                flag = VAR_FLAG_CTU;
            else if(which == ELEM_CTD)
                flag = VAR_FLAG_CTD;
            else if(which == ELEM_CTC)
                flag = VAR_FLAG_CTC;
            else {
                LdUtil::Error(Lang::Tr("Counter element type %d not handled."), which);
                return;
            }

            MarkWithCheck(l->d.counter.name, flag);

            break;

        case ELEM_RES:
            MarkWithCheck(l->d.reset.name, VAR_FLAG_RES);
            break;

        case ELEM_MOVE:
            MarkWithCheck(l->d.move.dest, VAR_FLAG_ANY);
            break;

        case ELEM_RS:
            MarkWithCheck(l->d.rs.set, VAR_FLAG_ANY);
            MarkWithCheck(l->d.rs.reset, VAR_FLAG_ANY);
            MarkWithCheck(l->d.rs.q, VAR_FLAG_ANY);
            break;

        // Servo instructions: only the parameters given as variable names
        // need an entry in the simulation variable table (constants are
        // compiled to temporary variables that get created on demand).
        case ELEM_SERVO_MOVE:
            if(!IntUtil::IsNumber(l->d.servo.position))
                MarkWithCheck(l->d.servo.position, VAR_FLAG_ANY);
            if(!IntUtil::IsNumber(l->d.servo.speed))
                MarkWithCheck(l->d.servo.speed, VAR_FLAG_ANY);
            if(!IntUtil::IsNumber(l->d.servo.acc))
                MarkWithCheck(l->d.servo.acc, VAR_FLAG_ANY);
            if(!IntUtil::IsNumber(l->d.servo.dec))
                MarkWithCheck(l->d.servo.dec, VAR_FLAG_ANY);
            if(!IntUtil::IsNumber(l->d.servo.abs))
                MarkWithCheck(l->d.servo.abs, VAR_FLAG_ANY);
            break;

        case ELEM_SERVO_JOG:
            if(!IntUtil::IsNumber(l->d.servo.speed))
                MarkWithCheck(l->d.servo.speed, VAR_FLAG_ANY);
            if(!IntUtil::IsNumber(l->d.servo.acc))
                MarkWithCheck(l->d.servo.acc, VAR_FLAG_ANY);
            if(!IntUtil::IsNumber(l->d.servo.dec))
                MarkWithCheck(l->d.servo.dec, VAR_FLAG_ANY);
            break;

        case ELEM_SERVO_ENABLE:
            if(!IntUtil::IsNumber(l->d.servo.abs))
                MarkWithCheck(l->d.servo.abs, VAR_FLAG_ANY);
            break;

        case ELEM_SERVO_HOME:
        case ELEM_SERVO_STOP:
            break;

        // ST_CALL：实参由其主元件登记；FB/函数逻辑编辑器仿真不展开（运行时
        // 经 common/StLink 链接后执行）。
        case ELEM_ST_CALL:
            break;

        case ELEM_LOOK_UP_TABLE:
            MarkWithCheck(l->d.lookUpTable.dest, VAR_FLAG_ANY);
            break;

        case ELEM_PIECEWISE_LINEAR:
            MarkWithCheck(l->d.piecewiseLinear.dest, VAR_FLAG_ANY);
            break;

        case ELEM_READ_ADC:
            MarkWithCheck(l->d.readAdc.name, VAR_FLAG_ANY);
            break;

        case ELEM_ADD:
        case ELEM_SUB:
        case ELEM_MUL:
        case ELEM_DIV:
        case ELEM_AND:
        case ELEM_OR:
        case ELEM_XOR:
        case ELEM_NOT:
        case ELEM_NEG:
        case ELEM_SHL:
        case ELEM_SHR:
        case ELEM_ROL:
        case ELEM_ROR:
        case ELEM_MOD:
            MarkWithCheck(l->d.math.dest, VAR_FLAG_ANY);
            break;

        case ELEM_UART_RECV:
            MarkWithCheck(l->d.uart.name, VAR_FLAG_ANY);
            break;

        case ELEM_SHIFT_REGISTER: {
            int i;
            for(int i = 1; i < l->d.shiftRegister.stages; i++) {
                char str[MAX_NAME_LEN+10];
                sprintf(str, "%s%d", l->d.shiftRegister.name, i);
                MarkWithCheck(str, VAR_FLAG_ANY);
            }
            break;
        }

        case ELEM_PERSIST:
        case ELEM_FORMATTED_STRING:
        case ELEM_SET_PWM:
        case ELEM_MASTER_RELAY:
        case ELEM_UART_SEND:
        case ELEM_PLACEHOLDER:
        case ELEM_COMMENT:
        case ELEM_OPEN:
        case ELEM_SHORT:
        case ELEM_COIL:
        case ELEM_CONTACTS:
        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING:
        case ELEM_EQU:
        case ELEM_NEQ:
        case ELEM_GRT:
        case ELEM_GEQ:
        case ELEM_LES:
        case ELEM_LEQ:
        case ELEM_RANGE:
            break;

        default:
            LdUtil::Error(Lang::Tr("Variable name check: element type %d not "
                "handled; not validated."), which);
            break;
    }
}

void Simulate::CheckVariableNames(void)
{
    int i;
    for(int i = 0; i < _plc->numRungs; i++) {
        CheckVariableNamesCircuit(ELEM_SERIES_SUBCKT, _plc->rungs[i]);
    }
    // RTO 必须有配对的 RES，否则累积值永远不清零（_variables 刚被
    // ClearSimulationData 清空，此处只剩本次登记的标志位）。
    for(const auto& kv : _variables) {
        if((kv.second.usedFlags & VAR_FLAG_RTO) &&
           !(kv.second.usedFlags & VAR_FLAG_RES)) {
            LdUtil::Error(Lang::Tr("RTO '%s' has no matching RES reset."),
                const_cast<char*>(kv.first.c_str()));
        }
    }
}

//-----------------------------------------------------------------------------
// The IF condition is true. Execute the body, up until the ELSE or the
// END IF, and then skip the ELSE if it is present. Called with PC on the
// IF, returns with PC on the END IF.
//-----------------------------------------------------------------------------
void  Simulate::IfConditionTrue(void)
{
    _intPc++;
    auto ic=_intCodeBuilder->GetIntCode();
    auto icl=_intCodeBuilder->GetIntCodeLen();
    // now PC is on the first statement of the IF body
    SimulateIntCode();
    // now PC is on the ELSE or the END IF
    if(ic[_intPc].op == INT_ELSE) {
        int nesting = 1;
        for(; ; _intPc++) {
            if(_intPc >= icl) { ReportNestingError(__LINE__); return; }

            if(ic[_intPc].op == INT_END_IF) {
                nesting--;
            } else if(INT_IF_GROUP(ic[_intPc].op)) {
                nesting++;
            }
            if(nesting == 0) break;
        }
    } else if(ic[_intPc].op == INT_END_IF) {
        return;
    } else {
        ReportNestingError(__LINE__);
        return;
    }
}

//-----------------------------------------------------------------------------
// The IF condition is false. Skip the body, up until the ELSE or the END
// IF, and then execute the ELSE if it is present. Called with PC on the IF,
// returns with PC on the END IF.
//-----------------------------------------------------------------------------
void  Simulate::IfConditionFalse(void)
{
    int nesting = 0;
    auto ic=_intCodeBuilder->GetIntCode();
    auto icl=_intCodeBuilder->GetIntCodeLen();
    for(; ; _intPc++) {
        if(_intPc >= icl) { ReportNestingError(__LINE__); return; }

        if(ic[_intPc].op == INT_END_IF) {
            nesting--;
        } else if(INT_IF_GROUP(ic[_intPc].op)) {
            nesting++;
        } else if(ic[_intPc].op == INT_ELSE && nesting == 1) {
            break;
        }
        if(nesting == 0) break;
    }

    // now PC is on the ELSE or the END IF
    if(ic[_intPc].op == INT_ELSE) {
        _intPc++;
        SimulateIntCode();
    } else if(ic[_intPc].op == INT_END_IF) {
        return;
    } else {
        ReportNestingError(__LINE__);
        return;
    }
}
void Simulate::SetLeafState(IntOp* a)
{
    char valueName[MAX_NAME_LEN];
    int bit=0;
    if(!IntUtil::GetNameAndBit(a->name1,valueName,bit)){
        if(*(a->poweredAfter)!=SingleBitOn(a->name1))
            _needRedraw=TRUEQ;
        *(a->poweredAfter)=SingleBitOn(a->name1);
    }else{
        auto get=GetSimulationVariable(valueName);
        auto pw=(get&(BitMask(bit)))!=0;
        if(*(a->poweredAfter) != pw)
            _needRedraw = TRUEQ;
        *(a->poweredAfter) = pw;
    }
}
//-----------------------------------------------------------------------------
// Evaluate a circuit, calling ourselves recursively to evaluate if/else
// constructs. Updates the on/off state of all the leaf elements in our
// internal tables. Returns when it reaches an end if or an else construct,
// or at the end of the program.
//-----------------------------------------------------------------------------
void Simulate::SimulateIntCode()
{
    auto ic=_intCodeBuilder->GetIntCode();
    auto icl=_intCodeBuilder->GetIntCodeLen();
    for(; _intPc < icl; _intPc++) {
        IntOp *a = &ic[_intPc];
        switch(a->op) {
            case INT_SIMULATE_NODE_STATE:
                if(strcmp(a->name1,"$rung_top")==0){
                    if(*(a->poweredAfter) != SingleBitOn(a->name1))
                        _needRedraw = TRUEQ;
                    *(a->poweredAfter) = SingleBitOn(a->name1);
                }
                break;
            case INT_SIMULATE_LEAF_STATE:
                SetLeafState(a);
                break;
            case INT_SET_BIT:
                SetSingleBit(a->name1, TRUEQ);
                break;

            case INT_CLEAR_BIT:
                SetSingleBit(a->name1, FALSEQ);
                break;

            case INT_SET_VARIABLE_BIT:{
                auto get=GetSimulationVariable(a->name1);
                auto bit=a->literal;
                get|=BitMask(bit);
                SetSimulationVariable(a->name1,get);
            }
                break;
            case INT_CLEAR_VARIABLE_BIT:{
                auto get=GetSimulationVariable(a->name1);
                auto bit=a->literal;
                get&=~(BitMask(bit));
                SetSimulationVariable(a->name1,get);
            }
                break;

            case INT_COPY_BIT_TO_BIT:
                SetSingleBit(a->name1, SingleBitOn(a->name2));
                break;

            case INT_COPY_BIT_TO_VAR_BIT:{
                auto get=GetSimulationVariable(a->name1);
                auto bit=a->literal;
                if(SingleBitOn(a->name2)){
                    get|=BitMask(bit);
                }else{
                    get&=~(BitMask(bit));
                }
                SetSimulationVariable(a->name1,get);
            }
                break;
            case INT_COPY_VAR_BIT_TO_BIT:{
                auto get=GetSimulationVariable(a->name2);
                auto bit=a->literal;
                auto isOn=(get&(BitMask(bit)))!=0;
                SetSingleBit(a->name1,isOn);
            }
                break;
            case INT_SET_VARIABLE_TO_LITERAL:
                if(GetSimulationVariable(a->name1) !=
                    a->literal && a->name1[0] != '$')
                {
                    _needRedraw = TRUEQ;
                }
                SetSimulationVariable(a->name1, a->literal);
                break;

            case INT_SET_VARIABLE_TO_VARIABLE:
                if(GetSimulationVariable(a->name1) != 
                    GetSimulationVariable(a->name2))
                {
                    _needRedraw = TRUEQ;
                }
                SetSimulationVariable(a->name1,
                    GetSimulationVariable(a->name2));
                break;

            case INT_INCREMENT_VARIABLE:
                IncrementVariable(a->name1);
                break;

            {
                SWORD v;
                case INT_SET_VARIABLE_ADD:
                    v = GetSimulationVariable(a->name2) +
                        GetSimulationVariable(a->name3);
                    goto math;
                case INT_SET_VARIABLE_SUBTRACT:
                    v = GetSimulationVariable(a->name2) -
                        GetSimulationVariable(a->name3);
                    goto math;
                case INT_SET_VARIABLE_MULTIPLY:
                    v = GetSimulationVariable(a->name2) *
                        GetSimulationVariable(a->name3);
                    goto math;
                case INT_SET_VARIABLE_AND:
                    v = GetSimulationVariable(a->name2) &
                        GetSimulationVariable(a->name3);
                    goto math;
                case INT_SET_VARIABLE_OR:
                    v = GetSimulationVariable(a->name2) |
                        GetSimulationVariable(a->name3);
                    goto math;
                case INT_SET_VARIABLE_XOR:
                    v = GetSimulationVariable(a->name2) ^
                        GetSimulationVariable(a->name3);
                    goto math;
                case INT_SET_VARIABLE_NOT:
                    v = !GetSimulationVariable(a->name2);
                    goto math;
                case INT_SET_VARIABLE_MOD: {
                    // IEC MOD：余数符号跟随被除数（与运行期 IrInterpreter OP_MOD 一致）
                    // 除零置 0
                    const SWORD n = GetSimulationVariable(a->name2);
                    const SWORD d = GetSimulationVariable(a->name3);
                    if (d == 0) {
                        v = 0;
                    } else if (n == LLONG_MIN && d == -1) {
                        v = 0;
                    } else {
                        v = n % d;
                    }
                    goto math;
                }
                case INT_SET_VARIABLE_NEG:
                    // IEC NEG 是算术取负，与运行期 IrInterpreter OP_NEG 一致
                    //（原版为 ~x & 0xffff 的 16 位按位取反）
                    v = 0 - GetSimulationVariable(a->name2);
                    goto math;
                case INT_SET_VARIABLE_SHL:
                    // 负数左移是 UB，统一走无符号域再回补（与运行期 OP_SHL 一致）
                    v = static_cast<SWORD>(
                        static_cast<unsigned long long>(GetSimulationVariable(a->name2))
                        << (GetSimulationVariable(a->name3) & 63));
                    goto math;
                case INT_SET_VARIABLE_SHR:
                    v = GetSimulationVariable(a->name2) >>
                        (GetSimulationVariable(a->name3) & 63);
                    goto math;
                case INT_SET_VARIABLE_ROL:{
                    // 真旋转：原版退化为 SHL；宽度取存储宽度 int64，与运行期
                    // 一致，类型模型落地后应改取操作数声明宽度
                    unsigned long long x =
                        static_cast<unsigned long long>(GetSimulationVariable(a->name2));
                    int n = static_cast<int>(GetSimulationVariable(a->name3) & 63);
                    v = static_cast<SWORD>((x << n) | (x >> ((64 - n) & 63)));
                    goto math;
                }
                case INT_SET_VARIABLE_ROR:{
                    unsigned long long x =
                        static_cast<unsigned long long>(GetSimulationVariable(a->name2));
                    int n = static_cast<int>(GetSimulationVariable(a->name3) & 63);
                    v = static_cast<SWORD>((x >> n) | (x << ((64 - n) & 63)));
                    goto math;
                }
                case INT_SET_VARIABLE_DIVIDE: {
                    // IEC 整除：商向零截断（与运行期 IrInterpreter OP_DIV 一致）。除零置 0。
                    const SWORD n = GetSimulationVariable(a->name2);
                    const SWORD d = GetSimulationVariable(a->name3);
                    if(d != 0) {
                        if (n == LLONG_MIN && d == -1) {
                            v = LLONG_MIN;  // 真实商溢出，钳到最小值
                        } else {
                            v = n / d;
                        }
                    } else {
                        v = 0;
                        LdUtil::Error(Lang::Tr("Division by zero; halting simulation"));
                    }
                    goto math;
                }
math:
                    if(GetSimulationVariable(a->name1) != v) {
                        _needRedraw = TRUEQ;
                        SetSimulationVariable(a->name1, v);
                    }
                    break;
            }

#define IF_BODY \
    { \
        IfConditionTrue(); \
    } else { \
        IfConditionFalse(); \
    }
            case INT_IF_BIT_SET:
                if(SingleBitOn(a->name1))
                    IF_BODY
                break;

            case INT_IF_BIT_CLEAR:
                if(!SingleBitOn(a->name1))
                    IF_BODY
                break;
            case INT_IF_BIT_SET_IN_VAR:{
                auto get=GetSimulationVariable(a->name1);
                auto bit=a->literal;
                if((get&(BitMask(bit)))!=0)
                    IF_BODY
                break;
            }

            case INT_IF_BIT_CLEAR_IN_VAR:{
                auto get=GetSimulationVariable(a->name1);
                auto bit=a->literal;
                if((get&(BitMask(bit)))==0)
                    IF_BODY
                break;
            }
            case INT_IF_VARIABLE_LES_LITERAL:
                if(GetSimulationVariable(a->name1) < a->literal)
                    IF_BODY
                break;

            case INT_IF_VARIABLE_EQUALS_VARIABLE:
                if(GetSimulationVariable(a->name1) ==
                    GetSimulationVariable(a->name2))
                    IF_BODY
                break;

            case INT_IF_VARIABLE_GRT_VARIABLE:
                if(GetSimulationVariable(a->name1) >
                    GetSimulationVariable(a->name2))
                    IF_BODY
                break;

            case INT_SET_PWM:
                // Dummy call will cause a warning if no one ever assigned
                // to that variable.
                (void)GetSimulationVariable(a->name1);
                break;

            // READ_ADC / UART：工具箱已不再提供，仅为旧工程载入后保留可执行
            // 语义（原版走 default -> oops() = exit(1)）。ADC 用影子值，
            // UART 不仿真串口，按 no-op 处理而不是中断本段。
            case INT_READ_ADC:
                SetSimulationVariable(a->name1, GetAdcShadow(a->name1));
                break;

            case INT_UART_SEND:
            case INT_UART_RECV:
                (void)GetSimulationVariable(a->name1);
                break;

            // Servo (motion) instructions: no actual motion in the editor
            // simulator; just don't crash. The parameter staging op is a
            // no-op too (the runtime reads the slots from the variable
            // table, which is created on demand).
            case INT_SERVO_MOVE:
            case INT_SERVO_HOME:
            case INT_SERVO_ENABLE:
            case INT_SERVO_JOG:
            case INT_SERVO_STOP:
            case INT_SERVO_PARAM:
                break;

            // Jumps (only generated by the ST compiler; the ladder compiler
            // never emits them, and they do not participate in the IF/END_IF
            // nesting). The for-loop's _intPc++ makes literal-1 land on the
            // target op.
            case INT_JMP:
                _intPc = static_cast<int>(a->literal) - 1;
                break;

            case INT_JMP_IF_BIT_CLEAR:
                if(!SingleBitOn(a->name1))
                    _intPc = static_cast<int>(a->literal) - 1;
                break;

            case INT_JMP_IF_BIT_SET:
                if(SingleBitOn(a->name1))
                    _intPc = static_cast<int>(a->literal) - 1;
                break;

            case INT_EEPROM_BUSY_CHECK:
                SetSingleBit(a->name1, TRUEQ);
                break;

            // Don't try to simulate the EEPROM stuff: just hold the EEPROM
            // busy all the time, so that the program never does anything
            // with it. INT_EEPROM_READ/WRITE 只会在 busy 检查为假时才执行，
            // 仿真里恒忙 -> 到不了；仍保留分支以免旧工程载入即 exit(1)。
            case INT_EEPROM_READ:
            case INT_EEPROM_WRITE:
                LdUtil::Error(Lang::Tr("EEPROM access is not simulated; "
                    "instruction skipped."));
                break;

            case INT_END_IF:
            case INT_ELSE:
                return;

            case INT_COMMENT:
                break;

            // ST_CALL 描述/续行 Op：编辑器仿真不展开被调 POU（FB/函数逻辑
            // 仅在运行时经 common/StLink::ExpandStCalls 链接后可用）。
            case INT_ST_CALL:
                break;

            default:
                // 原版 oops() = exit(1)：READ_ADC/UART 等未仿真 Op 会让编辑器
                // 直接退出。这里报警一次并结束本段，与运行期降级行为一致。
                ReportSkippedOp(a->op);
                return;
        }
    }
}

//-----------------------------------------------------------------------------
// Called by the Windows timer that triggers cycles when we are running
// in real time.
//-----------------------------------------------------------------------------
BOOL Simulate::PlcCycleTimer(BOOL kill)
{
    for(int i = 0; i < _cyclesPerTimerTick; i++) {
        SimulateOneCycle(FALSEQ);
    }

    return !kill;
}

//-----------------------------------------------------------------------------
// Simulate one cycle of the PLC. Update everything, and keep track of whether
// any outputs have changed. If so, force a screen refresh. If requested do
// a screen refresh regardless.
//-----------------------------------------------------------------------------
void Simulate::SimulateOneCycle(BOOL forceRefresh)
{
    // When there is an error message up, the modal dialog makes its own
    // event loop, and there is risk that we would go recursive. So let
    // us fix that. (Note that there are no concurrency issues; we really
    // would get called recursively, not just reentrantly.)
    if(_simulating)
        return;

    _simulating = TRUEQ;
    _needRedraw = FALSEQ;

    if(_simulateUartTxCountdown > 0) {
        _simulateUartTxCountdown--;
    } else {
        _simulateUartTxCountdown = 0;
    }

    _intPc = 0;
    SimulateIntCode();
    if(_drawWindow!=nullptr){
        if(_needRedraw || _simulateRedrawAfterNextCycle || forceRefresh) {
            Update();
        }
        _simulateRedrawAfterNextCycle = FALSEQ;
        if(_needRedraw) _simulateRedrawAfterNextCycle = TRUEQ;
    }
    _simulating = FALSEQ;
}
void Simulate::SetAttached(bool attached)
{
    SetInSimulateMode(attached);
    _isAttached=attached;
}
//-----------------------------------------------------------------------------
// Start the timer that we use to trigger PLC cycles in approximately real
// time. Independently of the given cycle time, just go at 40 Hz, since that
// is about as fast as anyone could follow by eye. Faster timers will just
// go instantly.
//-----------------------------------------------------------------------------
void Simulate::StartSimulationTimer(void)
{
    int p = _plc->cycleTime;
    if(p < 5) {
        _drawWindow->SetTimer(_drawWindow, TIMER_SIMULATEQ, 10);
        _cyclesPerTimerTick = 10 / _plc->cycleTime;
    } else {
        _drawWindow->SetTimer(_drawWindow, TIMER_SIMULATEQ, p);
        _cyclesPerTimerTick = 1;
    }
}
bool Simulate::InitSimulation(void)
{
    SetAttached(true);
    _simulateRedrawAfterNextCycle = TRUEQ;
    return true;
}
void Simulate::ExitSimulation(void)
{
    SetAttached(false);
    _simulateRedrawAfterNextCycle = FALSEQ;
}
//-----------------------------------------------------------------------------
// Clear out all the parameters relating to the previous simulation.
//-----------------------------------------------------------------------------
bool Simulate::ClearSimulationData(void)
{
    _variables.clear();
    _singleBitItems.clear();
    _adcShadows.clear();
    _queuedUartCharacter = -1;
    _simulateUartTxCountdown = 0;

    CheckVariableNames();

    _simulateRedrawAfterNextCycle = TRUEQ;

    if(!_intCodeBuilder->GenerateIntermediateCode()) {
        return false;
    }

    SimulateOneCycle(TRUEQ);
    return true;
}
QString Simulate::DescribeForIoListDisplay(char *name)
{
    auto display=GetName(name);
    return QString::fromUtf8(display);
}
//-----------------------------------------------------------------------------
// Provide a description for an item (Xcontacts, Ycoil, Rrelay, Ttimer,
// or other) in the I/O list.
//-----------------------------------------------------------------------------
QString Simulate::DescribeForIoList(char *name,bool isVB)
{
    if(isVB){
        char valueName[MAX_NAME_LEN];
        int bit=0;
        if(!IntUtil::GetNameAndBit(name,valueName,bit))
            return "False";
        SWORD v=GetSimulationVariable(valueName);
        return (v&(BitMask(bit)))!=0?"True":"False";
    }
    switch(name[0]) {
        case 'R':
        case 'X':
        case 'Y':
            return SingleBitOn(name)?"True":"False";
        case 'T':{
            double dtms = GetSimulationVariable(name)*_plc->cycleTime;
            if(dtms < 1000) {
                return QString("%1").arg(dtms,0,'f',2)+"ms";
            } else {
                return QString("%1").arg(dtms /1000,0,'f',3)+"s";
            }
        }
        default: {
            SWORD v = GetSimulationVariable(name);
            return QString::number(v,10);
        }
    }
    return "";
}
QString Simulate::DescribeForIoListHex(char *name,bool isVB)
{
    if(isVB){
        char valueName[MAX_NAME_LEN];
        int bit=0;
        if(!IntUtil::GetNameAndBit(name,valueName,bit))
            return "False";
        SWORD v=GetSimulationVariable(valueName);
        return (v&(BitMask(bit)))!=0?"True":"False";
    }
    switch(name[0]) {
        case 'R':
        case 'X':
        case 'Y':
            return SingleBitOn(name)?"True":"False";
        case 'T':
            break;
        default: {
            SWORD v = GetSimulationVariable(name);
            return QString::number(v,16).rightJustified(16,'0');
        }
    }
    return "";
}
QString Simulate::DescribeForIoListBin(char *name,bool isVB)
{
    if(isVB){
        char valueName[MAX_NAME_LEN];
        int bit=0;
        if(!IntUtil::GetNameAndBit(name,valueName,bit))
            return "False";
        SWORD v=GetSimulationVariable(valueName);
        return (v&(BitMask(bit)))!=0?"True":"False";
    }
    switch(name[0]) {
    case 'R':
    case 'X':
    case 'Y':
        return SingleBitOn(name)?"True":"False";
    case 'T':
        break;
    default: {
        SWORD v = GetSimulationVariable(name);
        return QString::number(v,2);
    }
    }
    return "";
}
//-----------------------------------------------------------------------------
// Toggle the state of a contact input; for simulation purposes, so that we
// can set the input state of the program.
//-----------------------------------------------------------------------------
void Simulate::SimulationToggleContact(char *name)
{
    SetSingleBit(name, !SingleBitOn(name));
    UpdateSettings();
}
Simulate::Simulate(PlcProgram* plc,IntCodeBuilder* builder,DrawWidget* drawWindow):
    _plc(plc),_intCodeBuilder(builder),_drawWindow(drawWindow)
{
}
