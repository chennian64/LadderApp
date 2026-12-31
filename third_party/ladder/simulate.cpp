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
#include <cmath>
#include <set>
#include "ldmicro.h"
#include "intcode.h"
#include "simulate.h"
#include <QJsonObject>

namespace {
// double → int64 的安全转换：超范围在 C++ 里是 UB（x86 上通常得到 INT64_MIN），
// 且必须与运行期 IrInterpreter 的 SafeDoubleToI64 同值 —— 否则同一个表达式在
// 画布仿真与下机运行会给出相反的边界值。
SWORD ClampDoubleToInt(double v)
{
    if(std::isnan(v)) return 0;
    if(v >= 9223372036854775808.0) return LLONG_MAX;
    if(v <= -9223372036854775808.0) return LLONG_MIN;
    return static_cast<SWORD>(std::trunc(v));
}
//-----------------------------------------------------------------------------
// REAL 槽的十进制显示文本：6 位小数去掉尾随零（3.140000 → 3.14、3.000000 → 3）。
// I/O 列表与值芯片的浮点显示共用。
//-----------------------------------------------------------------------------
QString RealDisplayText(double d)
{
    QString s = QString::number(d, 'f', 6);
    if(s.contains('.')) {
        while(s.endsWith('0')) s.chop(1);
        if(s.endsWith('.')) s.chop(1);
    }
    return s;
}
// 位掩码：原版到处是字面量左移未取模，bit 来自未校验的 name.N（可达 99）即 UB；
// 这里统一按 64 位存储宽度取模，与运行期 kShiftMask 一致。
long long BitMask(long long bit)
{
    return 1LL << (bit & 63);
}

// 移位/旋转/按位取反的声明位宽：与运行期 IrInterpreter::DeclaredWidth 同一判据
// （只认 IEC 的 1/2/4/8/16/32/64，其余一律回 64 位存储宽度），两边必须一致，
// 否则同一个工程在编辑器仿真与现场运行会给出不同结果。
int DeclaredWidth(SWORD literal)
{
    switch (literal) {
    case 1: case 2: case 4: case 8: case 16: case 32: case 64: return literal;
    default: return 64;
    }
}
unsigned long long WidthMask(int w)
{
    return w >= 64 ? ~0ULL : ((1ULL << w) - 1ULL);
}
}  // namespace

void Simulate::SetName(char* name,char* display)
{
    // empty names are not registered: empty inserts and unfilled operands (MOVE targets, math family,
    // servo params...) reach here, and an "" entry in the description table only adds an empty line to
    // the watch surface; GetName("") has nothing to return anyway (find misses -> "").
    if(name == nullptr || name[0] == '\0') return;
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

namespace {
thread_local bool sApplyingLocalForce = false;
struct ForceWriteScope {
    bool prev;
    ForceWriteScope() : prev(sApplyingLocalForce) { sApplyingLocalForce = true; }
    ~ForceWriteScope() { sApplyingLocalForce = prev; }
};
} // namespace

//-----------------------------------------------------------------------------
// Set the state of a single-bit item. Adds it to the list if it is not there
// already.
//-----------------------------------------------------------------------------
void Simulate::SetSingleBit(char *name, BOOL state)
{
    if(_simulating && !sApplyingLocalForce && !_localForced.empty() &&
       name != nullptr && _localForced.find(name) != _localForced.end())
        return;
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
    // empty names have no slot (see MarkUsedVariable's guard) and are given up directly -- otherwise
    // the SetSimulationVariable recursion below cannot create a slot either.
    if(name == nullptr || name[0] == '\0') return;
    if(_simulating && !sApplyingLocalForce && !_localForced.empty() &&
       _localForced.find(name) != _localForced.end())
        return;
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
    // empty names aren't written and can't create a slot (MarkUsedVariable skips them): the guard must
    // be here, or find misses -> register (no-op) -> recurse into itself -> stack overflow.
    if(name == nullptr || name[0] == '\0') return;
    if(_simulating && !sApplyingLocalForce && !_localForced.empty() &&
       _localForced.find(name) != _localForced.end())
        return;
    auto f=_variables.find(name);
    if(f!=_variables.end()){
        f->second.val=val;
        // 整数写把槽翻回 Int 形态（丢弃浮点视图），与运行期 IrValue 的 SetVar 一致。
        f->second.isReal=FALSEQ;
        return;
    }
    MarkUsedVariable(name, VAR_FLAG_OTHERWISE_FORGOTTEN);
    SetSimulationVariable(name, val);
}

//-----------------------------------------------------------------------------
// 浮点读：Real 形态取 fval，Int 形态按加宽读。与运行期 IrValue::AsReal 同口径
//（整数→实型的隐式加宽），所以混着整型实参的浮点元件也能算对。
//-----------------------------------------------------------------------------
double Simulate::GetSimulationReal(char *name)
{
    // empty names have no slot (see MarkUsedVariable's guard): return 0 directly; don't go through
    // "register then re-read" -- with empty-name registration skipped that path recurses forever.
    if(name == nullptr || name[0] == '\0') return 0.0;
    auto f=_variables.find(name);
    if(f!=_variables.end())
        return f->second.isReal ? f->second.fval : static_cast<double>(f->second.val);
    MarkUsedVariable(name, VAR_FLAG_OTHERWISE_FORGOTTEN);
    return GetSimulationReal(name);
}

//-----------------------------------------------------------------------------
// 浮点写：槽打成 Real 形态（fval 生效）＝ 运行期 SetReal。val 保留旧整数视图，
// 由 GetSimulationVariable 的截断读负责，不必清零。
//-----------------------------------------------------------------------------
void Simulate::SetSimulationReal(char *name, double val)
{
    // empty names have no slot (see MarkUsedVariable's guard): with registration skipped the find below
    // lands on end() and dereferencing is UB -- bail out here.
    if(name == nullptr || name[0] == '\0') return;
    if(_simulating && !sApplyingLocalForce && !_localForced.empty() &&
       _localForced.find(name) != _localForced.end())
        return;
    auto f=_variables.find(name);
    if(f==_variables.end()){
        MarkUsedVariable(name, VAR_FLAG_OTHERWISE_FORGOTTEN);
        f=_variables.find(name);
    }
    f->second.fval=val;
    f->second.isReal=TRUEQ;
}

bool Simulate::IsRealVariable(const char *name) const
{
    auto f=_variables.find(name);
    return f!=_variables.end() && f->second.isReal;
}

//-----------------------------------------------------------------------------
// 在线监控值通道：快照直写仿真存储。位名（X/Y/R 前缀，或中间码里按位使用的
// 名字 —— 见 CollectMonitorBitNames）写 _singleBitItems，使 SingleBitOn/
// DescribeForIoList 与带电重放直接可用；数值一律写 _variables（比较/运算的
// 重放、按位读字的元件从那里取字值）；不触碰 usedFlags/intcode，仅作显示数据源。
//-----------------------------------------------------------------------------
void Simulate::PushMonitorValues(const std::map<std::string,long long>& numeric,
                                 const std::map<std::string,std::string>& text)
{
    if(!_monitorActive) {
        // 首次进入在线监视：清掉本地仿真的残留运行值（两套通路共用同一批存储，
        // 不清会让上一次仿真的位/数值混进这一次监视的显示）。usedFlags 是
        // "变量用途登记"，与运行值无关，保留。
        _needRedraw = TRUEQ;
        _varDirty = true;   // 首进＝全体着色/芯片都可能变：保守全可见重画
        for(auto &kv : _singleBitItems) kv.second.powered = FALSEQ;
        for(auto &kv : _variables) {
            kv.second.val = 0;
            kv.second.fval = 0.0;
            kv.second.isReal = FALSEQ;
        }
        // 只为显示服务的页面可能从未跑过本地仿真 —— 中间码还没生成，下面的重放
        // 就整段空跑，poweredAfter 停在 0：常闭触点被取反成"导通"、线圈反而暗着
        //（ldIn1 常闭 → ldQ2 那一路的既定症状）。首次进入监视时把中间码补出来，
        // 并按中间码收齐位名清单，让快照浇灌走对存储。
        if(_intCodeBuilder != nullptr) {
            _intCodeBuilder->GenerateIntermediateCode();
            CollectMonitorBitNames();
        }
    }
    bool textChanged = false;
    if(_monitorUsedVars.empty()) {
        textChanged = (_monitorText != text);
    } else {
        auto keyChanged = [&](const std::string& k) -> bool {
            auto itOld = _monitorText.find(k);
            auto itNew = text.find(k);
            const bool hasOld = (itOld != _monitorText.end());
            const bool hasNew = (itNew != text.end());
            if(hasOld != hasNew) return true;
            if(hasOld && itOld->second != itNew->second) return true;
            return false;
        };
        for(const auto& k : _monitorUsedVars) {
            if(keyChanged(k)) { textChanged = true; break; }
        }
        if(!textChanged) {
            for(const auto& k : _monitorQueriedTexts) {
                if(keyChanged(k)) { textChanged = true; break; }
            }
        }
    }
    _monitorText = text;
    _monitorActive = true;
    ApplyMonitorNumeric(numeric);
    // ---- 用真实值重算一次"带电外观" ----
    // 触点/线圈/导线在画布上的得电着色读的是 leaf->poweredAfter，而它只由中间码
    // 里的 INT_SIMULATE_* Op 写入；这些 Op 带编译期指针，**不导出到运行期的 IR**
    //（见 export.cpp 的 AppendIrOp），所以现场不会送上来"哪条支路带电"。这里用
    // 编辑器自己那份带指针的中间码，按真实输入值跑一拍把它们算出来。
    // 跑完立刻把真实值重新灌回去，抵消这一拍的副作用（定时器/计数器推进、边沿
    // 记忆位翻转）。组合逻辑（触点通断、串并联支路、线圈）因此与现场一致；依赖
    // "上一拍"记忆量的时序元件属已知近似 —— 但它们的判定量（T1 拍数、CV）本身
    // 是真实值，到点/计数到位的显示仍准确。
    BOOL changed = FALSEQ;   // G11 门控判据：本拍有没有变化（块外 emit 用）
    if(_intCodeBuilder != nullptr) {   // 没有 builder（未 Init 过）的实例跑不了重放
        // 收编此前已置位的 _needRedraw（首次进入监视在上面置位），再清零让重放
        // 的逐 Op 差分落在干净的判据上（SimulateOneCycle 同款：1180 行）
        changed = _needRedraw;
        _needRedraw = FALSEQ;
        // 重放前必须确认这份中间码还有效：它里面的 INT_SIMULATE_* Op 带的是
        // **指向 ElemLeaf::poweredAfter 的裸指针**，只要节点被释放/重建（工程重载、
        // 撤销重做、增删改元件 —— 都走 CheckFree/CheckMalloc），这些指针就悬空了。
        // 悬空码跑下去写的是已释放内存：新叶子的 poweredAfter 压根没人写（停在 0），
        // 于是常闭触点被 draw.cpp 的取反画成"导通"、串联在它后面的线圈却暗着 ——
        // 正是"前面 On、后面必然 On 却没涂蓝"那条症状。
        // 判据用节点代际号（见 miscutil.cpp 的 NodeEpoch），不靠猜"有没有重载过"。
        if(_intCodeBuilder->IsCodeStale()) {
            _intCodeBuilder->GenerateIntermediateCode();
            // 位名清单按新码重收：元件改过名/加过删过时清单会变，不重收就会漏掉
            // 新名字（漏收的那个只落 _variables，位操作读 _singleBitItems 恒 0），
            // 而清单里已不存在的旧名字会让浇灌继续往废弃的存储写。
            _monitorBitNames.clear();
            CollectMonitorBitNames();
            ApplyMonitorNumeric(numeric);
            _needRedraw = TRUEQ;   // 中间码重建＝模型变过：本拍按"有变"处理
            _varDirty = true;      // 重建后槽位指针全换：脏台账对不上号，保守全画
        }
        _intPc = 0;
        _cycleSteps = 0;
        SimulateIntCode();
        ApplyMonitorNumeric(numeric);
        changed = changed || _needRedraw;
    }
    // 原实现这里无条件 emit Update()：经 DrawWidget::repaint()（＝MarkContentDirty
    // ＋同步全绘）把"内容指纹 + 布局缓存纪元失配重建 + 显示矩阵整幅重建 + 离屏
    // 缓冲整幅重画"打成 200ms×每页的常态，值没变也照付。只在真有变化时发：
    // 带电外观变了（重放差分）或芯片文本变了（快照文本），首次进入监视已在
    // 前面置位 _needRedraw。
    if(changed || textChanged)
        emit Update();
}

void Simulate::ApplyMonitorNumeric(const std::map<std::string,long long>& numeric)
{
    auto applyOne = [this](const std::string& name, long long val) {
        char buf[MAX_NAME_LEN+8];
        if(name.size() >= sizeof(buf)) return;
        strcpy(buf, name.c_str());
        // 位要进 _singleBitItems：重放中间码的位操作只从这里读（漏了触点/线圈
        // 的带电外观整段画反）。判据 = X/Y/R 前缀的 I/O ∪ 中间码实际按位用过的
        // 名字（CollectMonitorBitNames）。
        if(buf[0]=='X' || buf[0]=='Y' || buf[0]=='R' ||
           _monitorBitNames.count(name) > 0) {
            SetSingleBit(buf, val ? TRUEQ : FALSEQ);
        }
        // 字值一律也写 _variables：比较/运算重放取字值；按位读字的元件
        //（触点写成 X0.3 这类名字时读的是字 X0）同样落在这里。
        SetSimulationVariable(buf, (SWORD)val);
    };
    if(!_monitorUsedVars.empty()) {
        for(const auto& name : _monitorUsedVars) {
            auto it = numeric.find(name);
            if(it != numeric.end())
                applyOne(name, it->second);
        }
        return;
    }
    for(const auto& kv : numeric) {
        applyOne(kv.first, kv.second);
    }
}

//-----------------------------------------------------------------------------
// 收集中间码里**按位读写**的名字与**全部引用变量名**：触点操作数、线圈目标、
// 位拷贝的源/目标（含边沿元件的隐藏状态位），以及所有 name1/name2/name3 引用。
//-----------------------------------------------------------------------------
void Simulate::CollectMonitorBitNames()
{
    _monitorBitNames.clear();
    _monitorUsedVars.clear();
    _monitorQueriedTexts.clear();
    if(_intCodeBuilder == nullptr)
        return;
    auto ic = _intCodeBuilder->GetIntCode();
    const int icl = _intCodeBuilder->GetIntCodeLen();
    auto addBit = [this](const char *n) {
        if(n != nullptr && n[0] != '\0')
            _monitorBitNames.insert(n);
    };
    auto addUsed = [this](const char *n) {
        if(n == nullptr || n[0] == '\0') return;
        std::string s(n);
        _monitorUsedVars.insert(s);
        const auto dot = s.find('.');
        if(dot != std::string::npos && dot > 0)
            _monitorUsedVars.insert(s.substr(0, dot));
    };
    for(int i = 0; i < icl; i++) {
        addUsed(ic[i].name1);
        addUsed(ic[i].name2);
        addUsed(ic[i].name3);
        switch(ic[i].op) {
            case INT_SET_BIT:
            case INT_CLEAR_BIT:
            case INT_IF_BIT_SET:
            case INT_IF_BIT_CLEAR:
            case INT_JMP_IF_BIT_SET:
            case INT_JMP_IF_BIT_CLEAR:
                addBit(ic[i].name1);
                break;
            case INT_COPY_BIT_TO_BIT:
                addBit(ic[i].name1);
                addBit(ic[i].name2);
                break;
            case INT_COPY_BIT_TO_VAR_BIT:   // name1=字、name2=位
                addBit(ic[i].name2);
                break;
            case INT_COPY_VAR_BIT_TO_BIT:   // name1=位、name2=字
                addBit(ic[i].name1);
                break;
            default:
                break;
        }
    }
}

void Simulate::ClearMonitorValues()
{
    _monitorText.clear();
    _monitorQueriedTexts.clear();
    _monitorActive = false;
    _varDirty = true;   // 监视态全清：着色整体回退，保守全可见重画
    emit Update();
}

QString Simulate::MonitorText(const QString& name) const
{
    const std::string key = name.toStdString();
    _monitorQueriedTexts.insert(key);
    auto f = _monitorText.find(key);
    return f == _monitorText.end() ? QString() : QString::fromStdString(f->second);
}

//-----------------------------------------------------------------------------
// 强制/准备值标记（纯显示通道，见 simulate.h）。只存两份"名字 -> 文本"表并按帧
// 触发重绘：画布在值/名字旁画 F 标记与准备值标记，不参与任何求值。
//-----------------------------------------------------------------------------
void Simulate::SetForceMarks(const std::map<std::string,std::string>& forced,
                             const std::map<std::string,std::string>& prepared)
{
    if(_forceText == forced && _preparedText == prepared)
        return;   // 没变就不重绘（监视帧 200ms 一次，避免无谓刷新）
    _forceText = forced;
    _preparedText = prepared;
    _varDirty = true;   // F/准备值标记散布在各名字旁，定位不了：全可见重画
    emit Update();
}

bool Simulate::IsForcedName(const QString& name) const
{
    return _forceText.find(name.toStdString()) != _forceText.end();
}

QString Simulate::PreparedText(const QString& name) const
{
    auto f = _preparedText.find(name.toStdString());
    return f == _preparedText.end() ? QString() : QString::fromStdString(f->second);
}

//-----------------------------------------------------------------------------
// Read a variable's value.
//-----------------------------------------------------------------------------
SWORD Simulate::GetSimulationVariable(char *name)
{
    // empty names have no slot and can never create one (MarkUsedVariable skips them; see there):
    // return 0 directly, don't go through "register then re-read" -- skipped registration recurses forever.
    if(name == nullptr || name[0] == '\0') return 0;
    auto f=_variables.find(name);
    if(f!=_variables.end()){
        // Real 形态的槽按整数视图读 = 截断（与运行期 IrValue::AsInt 同口径）。
        if(f->second.isReal)
            return ClampDoubleToInt(f->second.fval);
        return f->second.val;
    }
    MarkUsedVariable(name, VAR_FLAG_OTHERWISE_FORGOTTEN);
    return GetSimulationVariable(name);
}

//-----------------------------------------------------------------------------
// Mark how a variable is used; a series of flags that we can OR together,
// then we can check to make sure that only valid combinations have been used
// (e.g. just a TON, an RTO with its reset, etc.). Returns nullptr for success,
// else an error string.
//-----------------------------------------------------------------------------
char * Simulate::MarkUsedVariable(char *name, DWORD flag)
{
    // empty names are not registered: empty inserts and unfilled operands reach here (at compile time
    // CheckVariableNamesCircuit MarkWithChecks MOVE targets / math family / lookup targets etc.; they
    // may be empty on the canvas) -- registering would add an "" line to the variable table and give
    // checks like RTO-without-RES a ghost variable. An empty name is never a legal operand either
    // (a separate fatal gate at compile time), so every "register then re-read on miss" path treats it
    // as "read 0 / drop writes" (see the individual guards).
    if(name == nullptr || name[0] == '\0') return nullptr;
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
            // 被支路喂着的引脚字段是空的（B3：实参已搬进支路首触点），空名
            // 不登记 —— 别往变量表里塞一个 ""
            if(l->d.reset.name[0] != '\0')
                MarkWithCheck(l->d.reset.name, VAR_FLAG_RES);
            break;

        case ELEM_MOVE:
            MarkWithCheck(l->d.move.dest, VAR_FLAG_ANY);
            break;

        case ELEM_CONV:
            if(l->d.conv.out[0] != '\0')
                MarkWithCheck(l->d.conv.out, VAR_FLAG_ANY);
            break;

        case ELEM_RS:
            // 无 EN/ENO 时 SET 就是入线能量（梯级线驱动），set 字段不参与产码，
            // 别把它登记成变量，免得 I/O 列表里多出一个用不到的位
            if(!l->d.rs.noEN && l->d.rs.set[0] != '\0')
                MarkWithCheck(l->d.rs.set, VAR_FLAG_ANY);
            if(l->d.rs.reset[0] != '\0')
                MarkWithCheck(l->d.rs.reset, VAR_FLAG_ANY);
            if(l->d.rs.q[0] != '\0')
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

        case ELEM_SHIFT_REGISTER: {
            // empty base name (unnamed): "%s%d" would spell "1".."N" ghost names; skip this element
            if(l->d.shiftRegister.name[0] == '\0') break;
            int i;
            for(int i = 1; i < l->d.shiftRegister.stages; i++) {
                char str[MAX_NAME_LEN+10];
                sprintf(str, "%s%d", l->d.shiftRegister.name, i);
                MarkWithCheck(str, VAR_FLAG_ANY);
            }
            break;
        }

        // 执行块：盒内是 ST 代码文本，不是操作数名 —— 名字校验不适用（代码里的
        // 符号由 stengine 在宿主侧编译时校验，见 intcode.cpp 的 ELEM_EXEC）。
        case ELEM_EXEC:
        case ELEM_PLACEHOLDER:
        case ELEM_COMMENT:
        case ELEM_OPEN:
        case ELEM_SHORT:
        case ELEM_COIL:
        case ELEM_CONTACTS:
        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING:
        case ELEM_JMP:
        case ELEM_LBL:
        case ELEM_RET:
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

void Simulate::ReportSkippedOp(int op)
{
    if(_reportedSkippedOps.insert(op).second) {
        LdUtil::Error(Lang::Tr("Simulation: instruction %d is not simulated; "
            "skipping the rest of this section."), op);
    }
}

void Simulate::ReportNestingError(int line)
{
    if(!_nestingErrorReported) {
        _nestingErrorReported = true;
        LdUtil::Error(Lang::Tr("Simulation: unbalanced IF/END_IF in generated "
            "code (line %d); aborting this section."), line);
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
    if(_intPc >= icl) return;
    // now PC is on the first statement of the IF body
    SimulateIntCode();
    if(_intPc >= icl) return;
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
    if(_intPc >= icl) return;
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

    if(_intPc >= icl) return;
    // now PC is on the ELSE or the END IF
    if(ic[_intPc].op == INT_ELSE) {
        _intPc++;
        if(_intPc >= icl) return;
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
        if(*(a->poweredAfter)!=SingleBitOn(a->name1)) {
            _needRedraw=TRUEQ;
            _powDirty.insert(a->poweredAfter);   // G11：脏槽位
        }
        *(a->poweredAfter)=SingleBitOn(a->name1);
    }else{
        auto get=GetSimulationVariable(valueName);
        auto pw=(get&(BitMask(bit)))!=0;
        if(*(a->poweredAfter) != pw) {
            _needRedraw = TRUEQ;
            _powDirty.insert(a->poweredAfter);   // G11：脏槽位
        }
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
    constexpr int kMaxCycleSteps = 1000000;
    auto ic=_intCodeBuilder->GetIntCode();
    auto icl=_intCodeBuilder->GetIntCodeLen();
    for(; _intPc < icl; _intPc++) {
        if(++_cycleSteps > kMaxCycleSteps) {
            if(!_loopLimitReported) {
                _loopLimitReported = true;
                LdUtil::Error(Lang::Tr("Simulation: cycle step limit exceeded "
                    "(possible infinite JMP loop); aborting this cycle."));
            }
            _intPc = icl;
            return;
        }
        // LD breakpoints (CODESYS IHasModifiableBreakpoints / BreakPointList):
        // rung-level and element-level entries share this table and fire on
        // the first op of the rung / element. The pcs are top-level sequential
        // positions, so a plain pc compare is exact and cheap. The cycle runs
        // to completion; SimulateOneCycle stops the timer afterwards.
        if(!_bpCycleHit) {
            bool hit = false;
            const bool stepping = (_stepPc >= 0);
            if(!_bpPcs.empty()) {
                for(const BpEntry &bp : _bpPcs) {
                    if(bp.pc != _intPc) continue;
                    // In a step cycle the stream re-runs from pc 0, so stops
                    // at or before the position we just left would freeze
                    // again before the marker ever moves. Stepping means
                    // "advance past the current hit": ignore those.
                    if(stepping && bp.pc <= _bpHitPc) continue;
                    _bpCycleHit = true;
                    _bpHitRung = bp.rung;
                    _bpHitLeaf = bp.leaf;   // B-4: nullptr = rung-level hit
                    _bpHitPc = _intPc;
                    hit = true;
                    break;
                }
            }
            // F11 step: freeze on the armed target pc. Checked after the
            // breakpoint table so a coinciding breakpoint keeps its leaf info.
            if(!hit && stepping && _intPc == _stepPc) {
                _bpCycleHit = true;
                _bpHitRung = _stepRung;
                _bpHitLeaf = nullptr;
                _bpHitPc = _intPc;
            }
            if(_bpCycleHit) {
                // any freeze consumes the one-shot step target
                _stepPc = -1;
                _stepRung = -1;
            }
        }
        IntOp *a = &ic[_intPc];
        switch(a->op) {
            case INT_SIMULATE_NODE_STATE:
                if(strcmp(a->name1,"$rung_top")==0){
                    if(*(a->poweredAfter) != SingleBitOn(a->name1)) {
                        _needRedraw = TRUEQ;
                        _powDirty.insert(a->poweredAfter);   // G11：脏槽位（含梯级门控）
                    }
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
                auto oldVal=GetSimulationVariable(a->name1);
                auto bit=a->literal;
                auto get=oldVal|BitMask(bit);
                if(get!=oldVal && a->name1[0]!='$'){
                    _needRedraw=TRUEQ;
                    _varDirty=true;
                }
                SetSimulationVariable(a->name1,get);
            }
                break;
            case INT_CLEAR_VARIABLE_BIT:{
                auto oldVal=GetSimulationVariable(a->name1);
                auto bit=a->literal;
                auto get=oldVal&~(BitMask(bit));
                if(get!=oldVal && a->name1[0]!='$'){
                    _needRedraw=TRUEQ;
                    _varDirty=true;
                }
                SetSimulationVariable(a->name1,get);
            }
                break;

            case INT_COPY_BIT_TO_BIT:
                SetSingleBit(a->name1, SingleBitOn(a->name2));
                break;

            case INT_COPY_BIT_TO_VAR_BIT:{
                auto oldVal=GetSimulationVariable(a->name1);
                auto bit=a->literal;
                auto get=oldVal;
                if(SingleBitOn(a->name2)){
                    get|=BitMask(bit);
                }else{
                    get&=~(BitMask(bit));
                }
                if(get!=oldVal && a->name1[0]!='$'){
                    _needRedraw=TRUEQ;
                    _varDirty=true;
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
                    _varDirty = true;   // G11：值变了但定位不到元件，退全可见重画
                }
                SetSimulationVariable(a->name1, a->literal);
                break;

            case INT_SET_VARIABLE_TO_VARIABLE:
                if(GetSimulationVariable(a->name1) != 
                    GetSimulationVariable(a->name2))
                {
                    _needRedraw = TRUEQ;
                    _varDirty = true;
                }
                SetSimulationVariable(a->name1,
                    GetSimulationVariable(a->name2));
                break;

            // ---- 浮点族（REAL 操作数）----
            // 梯形图编译器对带小数点/指数或声明为 REAL 的操作数会产出这些 Op；
            // 老仿真此前没有对应 case，撞 default → 本段其后全部静默停摆。语义与
            // 运行期 IrInterpreter 的 OP_SET_VAR_TO_REAL/OP_FADD… 逐条对齐。
            case INT_SET_VARIABLE_TO_REAL:
                if(GetSimulationReal(a->name1) != a->realLit &&
                    a->name1[0] != '$')
                {
                    _needRedraw = TRUEQ;
                    _varDirty = true;
                }
                SetSimulationReal(a->name1, a->realLit);
                break;

            case INT_SET_VARIABLE_TO_FVAR:
                if(GetSimulationReal(a->name1) != GetSimulationReal(a->name2))
                {
                    _needRedraw = TRUEQ;
                    _varDirty = true;
                }
                SetSimulationReal(a->name1, GetSimulationReal(a->name2));
                break;

            // ELEM_CONV 的两条转换 Op（140/141，编号与 irvm 的 OP_ITOR/OP_RTOI 一致）
            case INT_CONVERT_INT_TO_REAL:
                if(GetSimulationReal(a->name1) !=
                   static_cast<double>(GetSimulationVariable(a->name2)))
                {
                    _needRedraw = TRUEQ;
                    _varDirty = true;
                }
                SetSimulationReal(a->name1,
                    static_cast<double>(GetSimulationVariable(a->name2)));
                break;

            case INT_CONVERT_REAL_TO_INT: {
                const long long iv = ClampDoubleToInt(GetSimulationReal(a->name2));
                if(GetSimulationVariable(a->name1) != iv)
                {
                    _needRedraw = TRUEQ;
                    _varDirty = true;
                }
                SetSimulationVariable(a->name1, iv);
                break;
            }

            case INT_SET_VARIABLE_FADD:
            case INT_SET_VARIABLE_FSUB:
            case INT_SET_VARIABLE_FMUL:
            case INT_SET_VARIABLE_FDIV: {
                const double x = GetSimulationReal(a->name2);
                const double y = GetSimulationReal(a->name3);
                double r = 0.0;
                if(a->op == INT_SET_VARIABLE_FADD)
                    r = x + y;
                else if(a->op == INT_SET_VARIABLE_FSUB)
                    r = x - y;
                else if(a->op == INT_SET_VARIABLE_FMUL)
                    r = x * y;
                else {
                    if(y == 0.0) {
                        // 与运行期 OP_FDIV 同口径：IEEE 得 inf/NaN，但只报一次免刷屏
                        if(!_fDivZeroReported) {
                            _fDivZeroReported = true;
                            LdUtil::Error(Lang::Tr("Simulation: REAL division by zero; "
                                "the result is inf/NaN."));
                        }
                    }
                    r = x / y;
                }
                if(GetSimulationReal(a->name1) != r && a->name1[0] != '$')
                {
                    _needRedraw = TRUEQ;
                    _varDirty = true;
                }
                SetSimulationReal(a->name1, r);
                break;
            }

            case INT_INCREMENT_VARIABLE: {
                const SWORD before = GetSimulationVariable(a->name1);
                IncrementVariable(a->name1);
                if(GetSimulationVariable(a->name1) != before && a->name1[0] != '$') {
                    _needRedraw = TRUEQ;
                    _varDirty = true;   // G11: 定时器/计数器自增需触发画布与变量表刷新
                }
                break;
            }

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
                case INT_SET_VARIABLE_BIT_NOT: {
                    // 字逻辑 NOT：按位取反，限定在声明位宽内（IEC ANY_BIT 的 NOT）。
                    // 位宽走 literal（装载期按声明表补注），缺省 64 位。
                    const int w = DeclaredWidth(a->literal);
                    v = static_cast<SWORD>(
                        ~GetSimulationVariable(a->name2) & static_cast<long long>(WidthMask(w)));
                    goto math;
                }
                case INT_SET_VARIABLE_MOD: {
                    // IEC MOD：余数符号跟随被除数（与运行期 IrInterpreter OP_MOD 一致）
                    // 除零置 0（与除法同口径，且必须报一声：静默给 0 会被当成"算对了"）
                    const SWORD n = GetSimulationVariable(a->name2);
                    const SWORD d = GetSimulationVariable(a->name3);
                    if (d == 0) {
                        v = 0;
                        if(!_modZeroReported) {
                            _modZeroReported = true;
                            LdUtil::Error(Lang::Tr("Modulo by zero; result set to 0 "
                                                   "(simulation continues)."));
                        }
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
                case INT_SET_VARIABLE_SHL: {
                    // 负数左移是 UB，统一走无符号域再回补（与运行期 OP_SHL 一致）
                    const int w = DeclaredWidth(a->literal);
                    const unsigned long long mask = WidthMask(w);
                    const unsigned long long x = static_cast<unsigned long long>(
                        GetSimulationVariable(a->name2)) & mask;
                    // 移**后**还要再收一次：溢出到声明位宽之外的高位必须丢掉
                    // （IEC "结果类型 = 操作数类型"的回绕点）。运行期 OP_SHL 就是
                    // 前后各掩一次，这里原先只掩前一次，同一个 WORD 左移 8 位
                    // 在画布仿真里能涨到 2^24，下机才回绕 —— 两边必须同值。
                    v = static_cast<SWORD>((x << (GetSimulationVariable(a->name3) & 63)) & mask);
                    goto math;
                }
                case INT_SET_VARIABLE_SHR: {
                    const int w = DeclaredWidth(a->literal);
                    const unsigned long long x = static_cast<unsigned long long>(
                        GetSimulationVariable(a->name2)) & WidthMask(w);
                    v = static_cast<SWORD>(x >> (GetSimulationVariable(a->name3) & 63));
                    goto math;
                }
                case INT_SET_VARIABLE_ROL: {
                    // 真旋转：原版退化为 SHL。位宽取 Op 的 literal（装载期按声明表
                    // 补注），缺省回 64 位存储宽度 —— 与运行期 OP_ROL 同一口径。
                    const int w = DeclaredWidth(a->literal);
                    unsigned long long x = static_cast<unsigned long long>(
                        GetSimulationVariable(a->name2)) & WidthMask(w);
                    const int n = static_cast<int>(GetSimulationVariable(a->name3) & 63);
                    if (w >= 64) {
                        v = static_cast<SWORD>((x << n) | (x >> ((64 - n) & 63)));
                    } else {
                        const int k = n % w;
                        v = static_cast<SWORD>(((x << k) | (x >> (w - k))) & WidthMask(w));
                    }
                    goto math;
                }
                case INT_SET_VARIABLE_ROR: {
                    const int w = DeclaredWidth(a->literal);
                    unsigned long long x = static_cast<unsigned long long>(
                        GetSimulationVariable(a->name2)) & WidthMask(w);
                    const int n = static_cast<int>(GetSimulationVariable(a->name3) & 63);
                    if (w >= 64) {
                        v = static_cast<SWORD>((x >> n) | (x << ((64 - n) & 63)));
                    } else {
                        const int k = n % w;
                        v = static_cast<SWORD>(((x >> k) | (x << (w - k))) & WidthMask(w));
                    }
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
                        if(!_divZeroReported) {
                            _divZeroReported = true;
                            LdUtil::Error(Lang::Tr("Division by zero; result set to 0 "
                                                   "(simulation continues)."));
                        }
                    }
                    goto math;
                }
math:
                    if(GetSimulationVariable(a->name1) != v || IsRealVariable(a->name1)) {
                        _needRedraw = TRUEQ;
                        _varDirty = true;
                    }
                    SetSimulationVariable(a->name1, v);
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

            // ---- 浮点条件（REAL 比较/浮点路径的 IF）----
            // 与运行期 OP_IF_FVAR_* 同口径：精确比较，不引入 epsilon。
            case INT_IF_FVAR_LES_LITERAL:
                if(GetSimulationReal(a->name1) < a->realLit)
                    IF_BODY
                break;

            case INT_IF_FVAR_EQUALS_VARIABLE:
                if(GetSimulationReal(a->name1) == GetSimulationReal(a->name2))
                    IF_BODY
                break;

            case INT_IF_FVAR_GRT_VARIABLE:
                if(GetSimulationReal(a->name1) > GetSimulationReal(a->name2))
                    IF_BODY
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
            {
                // 不能静默：否则用户看到"仿真全绿、轴不动"。与 INT_EXEC_ST 同口径，
                // 按整个家族只报一次（每个扫描周期都弹一条会把诊断表灌满）。
                if(!_servoReported) {
                    _servoReported = true;
                    LdUtil::Error(Lang::Tr("Simulation: servo/motion instructions are not "
                        "executed by the built-in simulator; watch them online or with "
                        "the debugger."));
                }
            }
                break;

            // Jumps (only generated by the ST compiler; the ladder compiler
            // never emits them, and they do not participate in the IF/END_IF
            // nesting). The for-loop's _intPc++ makes literal-1 land on the
            // target op.
            case INT_JMP:
                if(a->literal < 0 || a->literal > icl) { _intPc = icl; return; }
                _intPc = static_cast<int>(a->literal) - 1;
                break;

            case INT_JMP_IF_BIT_CLEAR:
                if(!SingleBitOn(a->name1)) {
                    if(a->literal < 0 || a->literal > icl) { _intPc = icl; return; }
                    _intPc = static_cast<int>(a->literal) - 1;
                }
                break;

            case INT_JMP_IF_BIT_SET:
                if(SingleBitOn(a->name1)) {
                    if(a->literal < 0 || a->literal > icl) { _intPc = icl; return; }
                    _intPc = static_cast<int>(a->literal) - 1;
                }
                break;

            case INT_END_IF:
            case INT_ELSE:
                return;

            case INT_COMMENT:
                break;

            // ST_CALL 描述/续行 Op：编辑器仿真不展开被调 POU（FB/函数逻辑
            // 仅在运行时经 common/StLink::ExpandStCalls 链接后可用）。
            // 不能静默跳过：画布上"点动没反应"看起来像程序写错了，下机却会动。
            // 按 opcode 报一次（口径同 ReportSkippedOp），但不结束本段。
            case INT_ST_CALL:
            {
                if(!_stCallReported) {
                    _stCallReported = true;
                    LdUtil::Error(Lang::Tr("Simulation: function-block calls are not executed "
                        "by the built-in simulator; watch them online or with the debugger."));
                }
            }
                break;

            case INT_EXEC_ST:
            {
                if(!_execStReported) {
                    _execStReported = true;
                    LdUtil::Error(Lang::Tr("Simulation: EXEC ST blocks are not executed "
                        "by the built-in simulator; watch them online or with the debugger."));
                }
            }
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
    // 一个 tick 里的多拍合并成一次重绘（脏标记在 SimulateOneCycle 里累积）。
    const bool prevBatch = _batchUpdate;
    _batchUpdate = true;
    _batchRedraw = false;
    for(int i = 0; i < _cyclesPerTimerTick; i++) {
        SimulateOneCycle(FALSEQ);
    }
    _batchUpdate = prevBatch;
    if(!prevBatch) {
        if(_batchRedraw) Update();
        _batchRedraw = false;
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

    // 梯级断点暂停中：定时器已停，这里是防止残留的定时 tick/手动单周期
    // 把暂停状态悄悄冲掉
    if(_bpPaused)
        return;

    _simulating = TRUEQ;
    _needRedraw = FALSEQ;

    if(_simulateUartTxCountdown > 0) {
        _simulateUartTxCountdown--;
    } else {
        _simulateUartTxCountdown = 0;
    }

    _intPc = 0;
    _cycleSteps = 0;
    SimulateIntCode();
    // B-1：本地强制值盖回。放在周期尾 —— 程序本拍写进去的值在这里被盖掉，
    // 下一拍照常读到强制值（"谁都改不动"的本地口径）；显示取的是盖回后的
    // 存储，所以画面也稳定停在强制值上。
    ApplyLocalForces();
    // 本周期穿过了断点，或武装了单周期（F10）：执行完整个周期（保证画面
    // 状态自洽）后停摆
    if((_bpCycleHit || _stepAtCycleEnd) && !_bpPaused) {
        _bpPaused = true;
        _stepAtCycleEnd = false;
        if(_drawWindow != nullptr)
            _drawWindow->KillTimer(_drawWindow, TIMER_SIMULATEQ);
    }
    if(_drawWindow!=nullptr){
        const bool hasPowerChange = !_powDirty.empty();
        bool doEmit = forceRefresh || hasPowerChange || _simulateRedrawAfterNextCycle;
        if(!doEmit && (_needRedraw || _varDirty)) {
            // 纯数值变化（如 TON/TOF/RTO 定时器每周期自增）按 ~25Hz 节流刷新，
            // 既能平滑展示中间计时过程，又避免高频扫描拖慢 UI 线程。
            if(!_varUpdateTimer.isValid() || _varUpdateTimer.elapsed() >= 40)
                doEmit = true;
        }
        if(doEmit) {
            _varUpdateTimer.restart();
            // 批量 tick 中先攒着：调用方（PlcCycleTimer）跑完本 tick 的所有拍
            // 再发一次 Update，避免"每拍一次同步全绘"。
            if(_batchUpdate) _batchRedraw = true;
            else Update();
        }
        _simulateRedrawAfterNextCycle = FALSEQ;
        if(hasPowerChange) _simulateRedrawAfterNextCycle = TRUEQ;
    }
    _simulating = FALSEQ;
}

//-----------------------------------------------------------------------------
// Breakpoints: rebuild the hit table on simulate start / recompile. Rung-level
// pcs come from rungFirstOpPc (registered by the last generation run); B-4
// element-level entries come from IntCodeBuilder::elemBreakpointPcs, which the
// generator recorded as (pc, rung, leaf) for every breakpointed element.
//-----------------------------------------------------------------------------
void Simulate::ReloadBreakpoints(void)
{
    _bpPcs.clear();
    _bpCycleHit = false;
    _bpHitRung = -1;
    _bpHitLeaf = nullptr;
    _bpHitPc = -1;
    _stepPc = -1;
    _stepRung = -1;
    _stepAtCycleEnd = false;
    if(_intCodeBuilder == nullptr || _plc == nullptr) return;
    for(int i = 0; i < _plc->numRungs && i < MAX_RUNGS; i++) {
        if(_plc->rungs[i] == nullptr || !_plc->rungs[i]->breakpoint) continue;
        // CODESYS Enable/Disable Breakpoint：禁用的断点留在表里供显示，但不停
        if(_plc->rungs[i]->breakpointOff) continue;
        const int pc = _intCodeBuilder->rungFirstOpPc[i];
        if(pc >= 0) _bpPcs.push_back(BpEntry{pc, i, nullptr});
    }
    for(const IntCodeBuilder::ElemBpEntry &e : _intCodeBuilder->elemBreakpointPcs) {
        // 元素级同理：leaf 上的禁用标志在装载/编辑后都有效（指针由最后一次
        // 产码登记，重编会清表重建，不存在悬空）
        if(e.leaf != nullptr && e.leaf->breakpointOff) continue;
        _bpPcs.push_back(BpEntry{e.pc, e.rung, e.leaf});
    }
}

void Simulate::BreakpointContinue(void)
{
    _bpPaused = false;
    _bpCycleHit = false;
    _bpHitRung = -1;
    _bpHitLeaf = nullptr;
    _bpHitPc = -1;
    _stepPc = -1;
    _stepRung = -1;
    _stepAtCycleEnd = false;
    if(IsInSimulateMode()) StartSimulationTimer();
}

//-----------------------------------------------------------------------------
// F11 "step": pick the next stop after the last hit in execution order.
// Candidates are the breakpoint table (both levels) plus every rung
// boundary, so with no breakpoints in the way the marker walks rung by
// rung. Stops that follow the current pc win; otherwise the search wraps,
// exactly like the cyclic stream itself (e.g. only one rung -> its own
// boundary is all there is, and the step becomes a no-op).
//-----------------------------------------------------------------------------
bool Simulate::NextStopAfter(int afterPc, int *pc, int *rung, ElemLeaf **leaf) const
{
    // Candidates: every breakpoint entry plus every rung boundary. First
    // pass takes the nearest stop strictly after afterPc (in pc order, which
    // is the execution order); if that set is empty the second pass wraps
    // around the cycle and takes the nearest stop before afterPc.
    auto scan = [&](bool wrapped, bool *found) {
        auto step = [&](int cpc, int crung, ElemLeaf *cleaf) {
            if(cpc < 0) return;
            if(!wrapped && cpc <= afterPc) return;
            if(wrapped && cpc >= afterPc) return;
            if(!*found) {
                *pc = cpc; *rung = crung; *leaf = cleaf;
                *found = true;
                return;
            }
            if(cpc < *pc) { *pc = cpc; *rung = crung; *leaf = cleaf; }
            else if(cpc == *pc && cleaf != nullptr && *leaf == nullptr) {
                // same pc on both tables: the breakpoint entry is richer
                *rung = crung; *leaf = cleaf;
            }
        };
        for(const BpEntry &bp : _bpPcs) step(bp.pc, bp.rung, bp.leaf);
        if(_intCodeBuilder != nullptr && _plc != nullptr) {
            for(int i = 0; i < _plc->numRungs && i < MAX_RUNGS; i++) {
                if(_plc->rungs[i] == nullptr) continue;
                step(_intCodeBuilder->rungFirstOpPc[i], i, nullptr);
            }
        }
    };
    bool found = false;
    scan(false, &found);
    if(!found) scan(true, &found);
    return found;
}

void Simulate::BreakpointStep(void)
{
    if(!_bpPaused) return;
    if(_plc == nullptr) return;
    int pc = -1, rung = -1;
    ElemLeaf *leaf = nullptr;
    if(!NextStopAfter(_bpHitPc, &pc, &rung, &leaf)) return;   // no other stop
    _stepPc = pc;
    _stepRung = rung;
    _stepAtCycleEnd = false;
    _bpPaused = false;
    _bpCycleHit = false;
    if(IsInSimulateMode()) StartSimulationTimer();
}

void Simulate::BreakpointStepCycle(void)
{
    if(!_bpPaused) return;
    _stepAtCycleEnd = true;
    _bpPaused = false;
    _bpCycleHit = false;
    if(IsInSimulateMode()) StartSimulationTimer();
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
    // cycleTime 的存储口径是**微秒**（见 intcode.cpp 的 TimerPeriod 与 export.cpp
    // 的 cycleUs），而 QTimer 的间隔是**毫秒**。旧实现把 µs 值直接当 ms 用：
    // Cycle=1000（1 ms）变成 1 秒一跳，扫描与定时器相对墙钟慢 1000 倍。
    // 显示帧率按 ≤40 Hz 合并：一次 tick 里跑整数拍，保证平均扫描率仍是
    // 1/cycleTime；周期本身 ≥25 ms 时就按真实周期一跳。
    const int cycleUs = (_plc->cycleTime > 0) ? _plc->cycleTime : 1000;
    constexpr int kDisplayTickMs = 25;
    const int cycles = qMax(1, (kDisplayTickMs * 1000 + cycleUs - 1) / cycleUs);
    const int intervalMs = qMax(1, qRound(cycles * static_cast<double>(cycleUs) / 1000.0));
    _drawWindow->SetTimer(_drawWindow, TIMER_SIMULATEQ, intervalMs);
    _cyclesPerTimerTick = cycles;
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
    // B-1：退出仿真即释放全部本地强制（与运行期"停止/退出即解冻"同口径）
    _localForced.clear();
    _localForceText.clear();
}
//-----------------------------------------------------------------------------
// Clear out all the parameters relating to the previous simulation.
//-----------------------------------------------------------------------------
bool Simulate::ClearSimulationData(void)
{
    _variables.clear();
    _singleBitItems.clear();
    _queuedUartCharacter = -1;
    _simulateUartTxCountdown = 0;

    _cycleSteps = 0;
    _reportedSkippedOps.clear();
    _nestingErrorReported = false;
    _modZeroReported = false;
    _divZeroReported = false;
    _fDivZeroReported = false;
    _servoReported = false;
    _stCallReported = false;
    _execStReported = false;
    _loopLimitReported = false;

    // 在线快照的显示文本同属"上一次监视的残留"：它和 _variables/_singleBitItems
    // 是两套监视通路共用的落点，不清会让进入本地仿真后仍显示上一轮在线的值。
    _monitorText.clear();
    _monitorActive = false;

    // B-1：本地强制表与本次仿真会话同生命周期 —— 重新进入仿真（本函数由
    // ToggleSimulationMode 的进入分支调用）即清，避免上一轮的强制值借尸还魂。
    _localForced.clear();
    _localForceText.clear();

    CheckVariableNames();

    _simulateRedrawAfterNextCycle = TRUEQ;

    if(!_intCodeBuilder->GenerateIntermediateCode()) {
        return false;
    }

    // B-1：本地写值的位名判据与监视快照同源。此前这份清单只在首帧在线快照
    //（PushMonitorValues）时收集，本地仿真路径没有对应调用点 —— 不补的话
    // ldIn1 这类普通命名的位在 LocalWriteValue 里会被当成整数字来写。
    CollectMonitorBitNames();

    ReloadBreakpoints();   // 重编后断点 pc 表跟着刷新
    SimulateOneCycle(TRUEQ);
    return true;
}
//-----------------------------------------------------------------------------
// 定时器实例的显示换算。两条口径都要对：
//   · 判据 —— 只有本程序里**确有定时器元件**的名字才是定时器（旧实现按首字母
//     'T' 猜，Total/Temp1 这类普通变量也被乘上周期显示成时间）；
//   · 周期 —— 本工程的 cycleTime 是**微秒**（见 export.cpp 的 cycleUs 参数与
//     intcode.cpp 的 TimerPeriod：`pr / _plc->cycleTime`，pr 是 µs 的 PT），
//     乘完要 /1000 才是毫秒。旧实现把 µs 当 ms，定时器时间显示错 1000 倍
//     （4 拍 × 1ms 周期显示成 "4.000s"）。
//-----------------------------------------------------------------------------
bool Simulate::IsTimerInstanceName(char *name) const
{
    return _intCodeBuilder != nullptr && _intCodeBuilder->IsTimerInstance(name);
}
QString Simulate::TimerDisplayText(char *name)
{
    SWORD ticks = GetSimulationVariable(name);
    // TON/RTO 的 TimerPeriod 为 (PT/cycleTime)-1，完成时 $<name>_bit 置 1 且计数停在 period；
    // 显示 ET 时补回这 1 拍，避免 100ms 定时完成却显示 90.00ms（不影响触发节拍与 TOF）。
    char bitName[MAX_NAME_LEN];
    snprintf(bitName, sizeof(bitName), "$%s_bit", name);
    bool isTof = false;
    if(_plc != nullptr) {
        for(int i = 0; i < _plc->io.count; i++) {
            if(strcmp(_plc->io.assignment[i].name, name) == 0) {
                isTof = (_plc->io.assignment[i].type == IO_TYPE_TOF);
                break;
            }
        }
    }
    if(!isTof && SingleBitOn(bitName))
        ticks += 1;
    const double dtms = ticks * (static_cast<double>(_plc->cycleTime) / 1000.0);
    if(dtms < 1000)
        return QString("%1").arg(dtms,0,'f',2)+"ms";
    return QString("%1").arg(dtms /1000,0,'f',3)+"s";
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
            return "FALSE";
        SWORD v=GetSimulationVariable(valueName);
        return (v&(BitMask(bit)))!=0?"TRUE":"FALSE";
    }
    // 定时器实例先于首字母分派：只有真定时器才把拍数换算成时间
    if(IsTimerInstanceName(name))
        return TimerDisplayText(name);
    switch(name[0]) {
        case 'R':
        case 'X':
        case 'Y':
            return SingleBitOn(name)?"TRUE":"FALSE";
        default: {
            // REAL 槽按浮点显示：整数视图会把 3.14 截成 3，纯误导
            if(IsRealVariable(name))
                return RealDisplayText(GetSimulationReal(name));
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
            return "FALSE";
        SWORD v=GetSimulationVariable(valueName);
        return (v&(BitMask(bit)))!=0?"TRUE":"FALSE";
    }
    switch(name[0]) {
        case 'R':
        case 'X':
        case 'Y':
            return SingleBitOn(name)?"TRUE":"FALSE";
        default: {
            // 定时器：位模式没有意义，继续按时间显示（与十进制视图同口径，
            // 不再是切到十六进制就变空白）
            if(IsTimerInstanceName(name))
                return TimerDisplayText(name);
            // REAL 槽没有"十六进制视图"的自然语义：整数截断值（3.14 → 3）是纯
            // 误导，回落十进制浮点文本。
            if(IsRealVariable(name))
                return RealDisplayText(GetSimulationReal(name));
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
            return "FALSE";
        SWORD v=GetSimulationVariable(valueName);
        return (v&(BitMask(bit)))!=0?"TRUE":"FALSE";
    }
    switch(name[0]) {
    case 'R':
    case 'X':
    case 'Y':
        return SingleBitOn(name)?"TRUE":"FALSE";
    default: {
        // 同 Hex：定时器按时间显示、REAL 槽回落十进制浮点文本
        if(IsTimerInstanceName(name))
            return TimerDisplayText(name);
        if(IsRealVariable(name))
            return RealDisplayText(GetSimulationReal(name));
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

//-----------------------------------------------------------------------------
// 本地写值/强制/释放（B-1，语义详见 simulate.h 处的说明）。位名判据与监视
// 快照（ApplyMonitorNumeric）同源：X/Y/R 前缀的 I/O ∪ 中间码里按位用过的
// 名字（CollectMonitorBitNames）—— ldIn1 这类普通命名的位才不会被当字写。
//-----------------------------------------------------------------------------
// 位文本折值：TRUE/FALSE（大小写不限）与 1/0。折不动返回 false。
static bool LocalParseBitText(const QString& text, BOOL* out)
{
    const QString t = text.trimmed();
    if(t.compare(QStringLiteral("TRUE"), Qt::CaseInsensitive) == 0 ||
       t == QStringLiteral("1")) {
        *out = TRUEQ;
        return true;
    }
    if(t.compare(QStringLiteral("FALSE"), Qt::CaseInsensitive) == 0 ||
       t == QStringLiteral("0")) {
        *out = FALSEQ;
        return true;
    }
    return false;
}

bool Simulate::ApplyLocalSlot(char* name, const LocalForceSlot& slot)
{
    ForceWriteScope guard;
    switch(slot.kind) {
    case 0:
        if(SingleBitOn(name) != slot.bit) { SetSingleBit(name, slot.bit); return true; }
        return false;
    case 1:
        if(GetSimulationVariable(name) != slot.num) {
            SetSimulationVariable(name, slot.num);
            return true;
        }
        return false;
    default:
        if(GetSimulationReal(name) != slot.real) {
            SetSimulationReal(name, slot.real);
            return true;
        }
        return false;
    }
}

void Simulate::ApplyLocalForces(void)
{
    if(_localForced.empty())
        return;
    bool changed = false;
    for(const auto& kv : _localForced) {
        // 进表时已过 MAX_NAME_LEN 校验，这里只读名字
        char buf[MAX_NAME_LEN];
        strcpy(buf, kv.first.c_str());
        if(ApplyLocalSlot(buf, kv.second))
            changed = true;
    }
    if(changed) {
        // 值被盖回：定位不到具体元件，按 G11 口径退全可见重画
        _varDirty = true;
        _needRedraw = TRUEQ;
    }
}

bool Simulate::LocalWriteValue(const QString& name, const QString& text,
                               bool asForce, QString* why)
{
    const QString n = name.trimmed();
    if(n.isEmpty()) {
        if(why != nullptr) *why = QString::fromUtf8(Lang::Tr("变量名为空"));
        return false;
    }
    const QByteArray nb = n.toUtf8();
    if(nb.size() >= MAX_NAME_LEN) {
        if(why != nullptr) *why = QString::fromUtf8(Lang::Tr("变量名过长"));
        return false;
    }
    char buf[MAX_NAME_LEN];
    strcpy(buf, nb.constData());

    const bool isBit = buf[0]=='X' || buf[0]=='Y' || buf[0]=='R' ||
                       _monitorBitNames.count(buf) > 0;
    const QString t = text.trimmed();
    LocalForceSlot slot;
    if(isBit) {
        BOOL b = FALSEQ;
        if(!LocalParseBitText(t, &b)) {
            if(why != nullptr)
                *why = QString::fromUtf8(Lang::Tr("位变量需要 TRUE/FALSE（或 1/0）"));
            return false;
        }
        slot.kind = 0;
        slot.bit = b;
    } else {
        bool dOk = false;
        const double d = t.toDouble(&dOk);
        bool iOk = false;
        const long long i = t.toLongLong(&iOk);
        if(IsRealVariable(buf) || (dOk && !iOk)) {
            // REAL 槽按浮点吃；文本是浮点字面量（3.5 / 1e3）也按实数走
            if(!dOk) {
                if(why != nullptr)
                    *why = QString::fromUtf8(Lang::Tr("该变量是 REAL，需要浮点值"));
                return false;
            }
            slot.kind = 2;
            slot.real = d;
        } else if(iOk) {
            slot.kind = 1;
            slot.num = static_cast<SWORD>(i);
        } else {
            if(why != nullptr)
                *why = QString::fromUtf8(
                    Lang::Tr("需要十进制整数或浮点数（位变量用 TRUE/FALSE）"));
            return false;
        }
    }

    // 先写穿一次：写值＝这一次；强制＝立刻生效 + 登记（之后每拍重施）
    const bool changed = ApplyLocalSlot(buf, slot);
    if(asForce) {
        _localForced[buf] = slot;
        _localForceText[buf] = t.toStdString();
    }
    if(changed) {
        _varDirty = true;
        _needRedraw = TRUEQ;
        emit Update();
    }
    return true;
}

bool Simulate::LocalReleaseForce(const QString& name)
{
    const std::string key = name.toStdString();
    if(_localForced.erase(key) == 0)
        return false;
    _localForceText.erase(key);
    return true;
}

int Simulate::LocalReleaseAllForces(void)
{
    const int n = static_cast<int>(_localForced.size());
    _localForced.clear();
    _localForceText.clear();
    return n;
}

bool Simulate::IsLocalForced(const QString& name, QString* textOut) const
{
    const auto it = _localForceText.find(name.toStdString());
    if(it == _localForceText.end())
        return false;
    if(textOut != nullptr) *textOut = QString::fromStdString(it->second);
    return true;
}

std::map<std::string,std::string> Simulate::LocalForceTexts() const
{
    return _localForceText;
}

Simulate::Simulate(PlcProgram* plc,IntCodeBuilder* builder,DrawWidget* drawWindow):
    _plc(plc),_intCodeBuilder(builder),_drawWindow(drawWindow)
{
}
