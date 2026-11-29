#include "export.h"
#include "ldmicro.h"
#include "circuit.h"
#include "intcode.h"
#include "simulate.h"
#include "maincontrols.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QThread>
//-----------------------------------------------------------------------------
// IR 导出（CompileLadderToIR）：把中间码序列化为通用 JSON，供无 Qt 的
// Runtime 解析执行。schema 与 common/ladderapp/common/IrModel.hpp 约定一致：
// { "version":1, "cycleUs":1000,
//   "symbols":[ {"name":"X0_0","type":"bool"} ],
//   "ops":[ {"op":1,"name1":"Y1","name2":"","name3":"","literal":0} ] }
//-----------------------------------------------------------------------------
// 追加一个 Op 到 ops 数组，并按 Op 语义登记符号（type: "bool"|"int"|"real"）。
// 模拟专用 Op（INT_SIMULATE_*）不导出。
//
// 同名多处的合并优先级：real > int > bool。
//   · int 覆盖 bool 是老规则，原样保留（一个名字既当位又当变量时，整型槽容得下
//     位语义，反过来不行 —— 变量值不能被按位截断）；
//   · real 覆盖 int 是新加的一条，理由是**错的方向不对称**：运行期的槽有"形态"
//     （IrValue::kind），整数 Op 写一个 REAL 变量会把形态从 Real 翻成 Int、值静默
//     截断（本仓出过的同类事故：DREF(p)+1.0 把 REAL 槽按整数截断），而宿主正是拿
//     IR 符号表的类型串建 varTypes_（RuntimeEngine 装载期 setType）来决定在线
//     显示/Modbus 映射的口径。登记成 int 就等于把这个事故重新请回来；登记成
//     real 时整数侧读它顶多是显示成小数。
//   · 声明表（types）优先于 Op 蕴含的视图：表里说不是实型的名，即使被浮点 Op
//     加宽读写也按声明登记（那是"整型实参喂给浮点运算"的正常形态，不是实型变量）。
//     表里查不到的名（编译器自己的暂存槽 $fscratch 等）按 Op 蕴含的视图登记。
static void AppendIrOp(QJsonArray& ops,QJsonObject& syms,const IntOp& o,
                       const LdVarTypeTable* types,
                       QJsonArray& owners,const char* owner)
{
    if(o.op==INT_SIMULATE_NODE_STATE||o.op==INT_SIMULATE_LEAF_STATE)
        return;
    auto typeRank=[](const QString& t)->int{
        if(t.startsWith("real")) return 2;
        if(t.startsWith("int")) return 1;
        return 0;   // bool / 其它
    };
    auto addSym=[&](const char* name,const char* type){
        if(name==nullptr||name[0]=='\0')
            return;
        const char* decl=IntUtil::FindDeclaredType(types,name);
        if(decl!=nullptr){
            // 声明表是唯一权威：是实型就登记 real，不是就不许被 Op 视图抬成 real
            if(IntUtil::IsRealType(decl)) type="real";
            else if(strcmp(type,"real")==0) type="int";
        }
        if(!syms.contains(name)||
           typeRank(syms[name].toString())<typeRank(QString::fromLatin1(type)))
            syms[name]=type;
    };
    switch(o.op){
        // 纯位操作数
        case INT_SET_BIT:
        case INT_CLEAR_BIT:
        case INT_IF_BIT_SET:
        case INT_IF_BIT_CLEAR:
        case INT_JMP_IF_BIT_CLEAR:
        case INT_JMP_IF_BIT_SET:
            addSym(o.name1,"bool");
            break;
        case INT_COPY_BIT_TO_BIT:
            addSym(o.name1,"bool");
            addSym(o.name2,"bool");
            break;
        case INT_COPY_VAR_BIT_TO_BIT:
            addSym(o.name1,"bool");
            addSym(o.name2,"int");
            break;
        case INT_COPY_BIT_TO_VAR_BIT:
            addSym(o.name1,"int");
            addSym(o.name2,"bool");
            break;
        // 变量操作数
        case INT_SET_VARIABLE_TO_LITERAL:
        case INT_INCREMENT_VARIABLE:
        case INT_SET_VARIABLE_BIT:
        case INT_CLEAR_VARIABLE_BIT:
        case INT_IF_VARIABLE_LES_LITERAL:
        case INT_IF_BIT_SET_IN_VAR:
        case INT_IF_BIT_CLEAR_IN_VAR:
        case INT_SERVO_PARAM:
            addSym(o.name1,"int");
            break;
        case INT_SET_VARIABLE_TO_VARIABLE:
        case INT_IF_VARIABLE_EQUALS_VARIABLE:
        case INT_IF_VARIABLE_GRT_VARIABLE:
        case INT_SET_VARIABLE_NOT:
        case INT_SET_VARIABLE_NEG:
        // 字逻辑按位取反：两个操作数都是整型槽（字宽由 literal 带，见 intcode.h）
        case INT_SET_VARIABLE_BIT_NOT:
            addSym(o.name1,"int");
            addSym(o.name2,"int");
            break;
        case INT_SET_VARIABLE_ADD:
        case INT_SET_VARIABLE_SUBTRACT:
        case INT_SET_VARIABLE_MULTIPLY:
        case INT_SET_VARIABLE_DIVIDE:
        case INT_SET_VARIABLE_SHL:
        case INT_SET_VARIABLE_SHR:
        case INT_SET_VARIABLE_ROL:
        case INT_SET_VARIABLE_ROR:
        case INT_SET_VARIABLE_AND:
        case INT_SET_VARIABLE_OR:
        case INT_SET_VARIABLE_XOR:
        case INT_SET_VARIABLE_MOD:
            addSym(o.name1,"int");
            addSym(o.name2,"int");
            addSym(o.name3,"int");
            break;
        // ---- REAL 变体（产码侧判到实型才发，见 intcode.cpp 的 ClassifyOperand）----
        // 这里把三个操作数都按 real 登记：name2/name3 有可能其实是整型槽
        // （浮点 Op 用 GetReal 加宽读它，值不会错），但上面 addSym 的"声明表优先"
        // 会把有名有姓的那几个按声明改回 int/bool，剩下的只有编译器自己的浮点暂存槽。
        case INT_SET_VARIABLE_TO_REAL:
            addSym(o.name1,"real");
            break;
        case INT_SET_VARIABLE_TO_FVAR:
            addSym(o.name1,"real");
            addSym(o.name2,"real");
            break;
        case INT_SET_VARIABLE_FADD:
        case INT_SET_VARIABLE_FSUB:
        case INT_SET_VARIABLE_FMUL:
        case INT_SET_VARIABLE_FDIV:
            addSym(o.name1,"real");
            addSym(o.name2,"real");
            addSym(o.name3,"real");
            break;
        case INT_IF_FVAR_LES_LITERAL:
            addSym(o.name1,"real");
            break;
        case INT_IF_FVAR_EQUALS_VARIABLE:
        case INT_IF_FVAR_GRT_VARIABLE:
            // 比较的结果是位（bitName 由元件自己的名字派生，不进符号表）；两个
            // 操作数按浮点视图读，登记规则同上。
            addSym(o.name1,"real");
            addSym(o.name2,"real");
            break;
        // 转换 Op（140/141）：漏登记的话"只被转换框写过"的变量不在 ir.symbols
        // 里 —— 运行期槽位靠首写自动创建、没有声明类型，监视/Modbus/OPC UA
        // 也都看不到它，且全程不报错。两条都按目标/源的固有形态登记。
        case INT_CONVERT_INT_TO_REAL:
            addSym(o.name1,"real");
            addSym(o.name2,"int");
            break;
        case INT_CONVERT_REAL_TO_INT:
            addSym(o.name1,"int");
            addSym(o.name2,"real");
            break;
        // INT_ELSE/INT_END_IF/INT_COMMENT/INT_JMP/INT_SERVO_* 动作等无符号
        default:
            break;
    }
    QJsonObject jo;
    jo["op"]=o.op;
    jo["name1"]=o.name1;
    jo["name2"]=o.name2;
    jo["name3"]=o.name3;
    if(o.literalIsReal){
        // IrModel.hpp 的 schema：浮点字面量 = double 值 + literalKind:"real"
        // （读侧 IrFromJson 据此建 IrValue::FromReal）。整数产物继续是 qint64，
        // 一个字节都不变 —— 老工程/老运行时的产物无需迁移。
        jo["literal"]=o.realLit;
        jo["literalKind"]="real";
    }else{
        jo["literal"]=static_cast<qint64>(o.literal);
    }
    ops.append(jo);
    // 批BO：opOwners 与 ops **同下标**（上面那条"仿真显示专用 Op 不进 IR"的早退
    // 之外，每追加一条 Op 就同步追加一个归属）。空串 = 这条 Op 不归属任何元件/梯级。
    // 它是**上位机专用**的一张表：IrModel 的 IrFromJson 不认这个键，IrToJson 也不
    // 写它，所以它既不会进工程文件、也不会随下载发给设备 —— 设备只吃 (seg,pc)。
    owners.append(QString::fromUtf8(owner != nullptr ? owner : ""));
}
extern "C"{
static MainControl* _main=nullptr;
static bool _needReleaseLadderHandle=false;
static ShowCallback _callback=nullptr;
static MessageBoxCallback _messageBoxCallback=nullptr;
static DialogChromeCallback _dialogChrome=nullptr;
static MenuBackgroudCallback _setMenuBackgroundCallback=nullptr;
static SaveCallback _saveCallback=nullptr;
LD_EXPORT LD_HANDLE InitRunLadder(const char* ladder)
{
    auto ld=new LadderData();
    ld->plc=new PlcProgram();
    auto circuit=new Circuit(ld->plc);
    ld->circuit=circuit;
    auto doc=QJsonDocument::fromJson(ladder);
    auto prog=doc.object();
    if(!circuit->LoadProjectFromBuffer(prog)){
        ExitRunLadder(ld);
        return nullptr;
    }
    ld->builder=new IntCodeBuilder(ld->plc);
    //ld->builder->setGenRun();
    ld->builder->GenerateIntermediateCode();
    //ld->builder->resetGenRun();
    ld->simulate=new Simulate(ld->plc,ld->builder,nullptr);
    ld->simulate->SetComments(circuit->GetComments());
    return ld;
}
static void ReleaseHandle(LD_HANDLE handle)
{
    if(handle==nullptr)
        return;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->simulate!=nullptr)
        delete code->simulate;
    if(code->circuit!=nullptr){
        code->circuit->FreeEntireProgram();
        delete code->circuit;
    }
    if(code->builder!=nullptr){
        code->builder->Release();
        delete code->builder;
    }
    if(code->plc!=nullptr)
        delete code->plc;
    delete code;
}
LD_EXPORT void ExitRunLadder(LD_HANDLE handle)
{
    if(_main!=nullptr){
        _needReleaseLadderHandle=true;
        return;
    }
    ReleaseHandle(handle);
}
LD_EXPORT long long GetVariable(LD_HANDLE handle,const char* name)
{
    if(handle==nullptr)
        return 0;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->simulate!=nullptr){
        return code->simulate->GetSimulationVariable(const_cast<char *>(name));
    }
    return 0;
}
LD_EXPORT bool GetBit(LD_HANDLE handle,const char* name)
{
    if(handle==nullptr)
        return 0;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->simulate!=nullptr){
        return code->simulate->SingleBitOn(const_cast<char *>(name));
    }
    return 0;
}
LD_EXPORT bool PushMonitorSnapshot(LD_HANDLE handle,
                                   const char* const* names,const long long* values,
                                   const char* const* texts,int count)
{
    if(handle==nullptr||names==nullptr||values==nullptr||count<=0)
        return false;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->simulate==nullptr)
        return false;
    std::map<std::string,long long> numeric;
    std::map<std::string,std::string> text;
    for(int i=0;i<count;i++){
        if(names[i]==nullptr)
            continue;
        // 数值与文本按**下标**配对，两张表都由调用方按同一顺序填。
        // texts 允许为 nullptr（只关心数值时省一张表）。
        const char* t=(texts!=nullptr)?texts[i]:nullptr;
        if(t==nullptr)
            text[names[i]]="";
        else
            text[names[i]]=t;
        numeric[names[i]]=values[i];
    }
    code->simulate->PushMonitorValues(numeric,text);
    return true;
}

LD_EXPORT const char* DumpLeafKinds(LD_HANDLE handle,int rung)
{
    static thread_local std::string buf;
    buf.clear();
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code==nullptr||code->plc==nullptr) return buf.c_str();
    if(rung<0||rung>=code->plc->numRungs) return buf.c_str();
    ElemSubcktSeries* sub=code->plc->rungs[rung];
    if(sub==nullptr) return buf.c_str();
    for(int i=0;i<sub->count;i++){
        char b[64];
        // 同 GetLeafPoweredAfter：contents[] 是联合体，判据只能看 which。
        const int which=sub->contents[i].which;
        const char* kind = (which==0x02) ? "series" :
            (which==0x03) ? "parallel" : "leaf";
        std::string nm="-";
        if(which==0x11 && sub->contents[i].d.leaf) nm=sub->contents[i].d.leaf->d.coil.name;
        else if(which==0x10 && sub->contents[i].d.leaf) nm=sub->contents[i].d.leaf->d.contacts.name;
        std::snprintf(b,sizeof(b),"[%d:0x%02x:%s:%s]", i, which, kind, nm.c_str());
        buf+=b;
    }
    return buf.c_str();
}

LD_EXPORT int GetLeafPoweredAfter(LD_HANDLE handle,int rung,int leafIndex)
{
    if(handle==nullptr)
        return -1;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->plc==nullptr)
        return -1;
    if(rung<0||rung>=code->plc->numRungs)
        return -1;
    ElemSubcktSeries* sub=code->plc->rungs[rung];
    if(sub==nullptr||leafIndex<0||leafIndex>=sub->count)
        return -1;
    // 判据必须是 **which**，不能是 d.leaf 是否为空：contents[] 是个联合体，
    // 子电路（ELEM_SERIES_SUBCKT=0x02 / ELEM_PARALLEL_SUBCKT=0x03）与叶子共用
    // 同一个指针位，并联节点上 d.leaf 照样非空。按指针判会把并联节点当成叶子
    // 读出一个毫无意义的 poweredAfter。
    const int which=sub->contents[leafIndex].which;
    if(which==0x02 || which==0x03)
        return -1;   // 子电路本身不着色，它下面每个叶子各自算
    if(sub->contents[leafIndex].d.leaf==nullptr)
        return -1;
    return sub->contents[leafIndex].d.leaf->poweredAfter?1:0;
}

LD_EXPORT void SetVariable(LD_HANDLE handle,const char* name,long long v)
{
    if(handle==nullptr)        return;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->simulate!=nullptr&&!code->isAttached){
        code->simulate->SetSimulationVariable(const_cast<char *>(name),v);
    }
}
LD_EXPORT void SetBit(LD_HANDLE handle,const char* name,bool v)
{
    if(handle==nullptr)
        return;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->simulate!=nullptr&&!code->isAttached){
        code->simulate->SetSingleBit(const_cast<char *>(name),v);
    }
}
LD_EXPORT void SetDisplay(LD_HANDLE handle,const char* name,const char* display)
{
    if(handle==nullptr)
        return;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->simulate!=nullptr){
        code->simulate->SetName(const_cast<char *>(name),const_cast<char *>(display));
    }
}
LD_EXPORT void RunLadder(LD_HANDLE handle)
{
    if(handle==nullptr)
        return;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->isAttached)
        return;
    auto now=UiPort::GetTickCountLD();
    if(now-code->lastTime<10000){
        code->plc->cycleTime=now-code->lastTime;
    }
    code->lastTime=now;
    if(code->simulate!=nullptr)
        code->simulate->SimulateOneCycle(false);
}
LD_EXPORT void DetachShow(LD_HANDLE handle)
{
    if(handle==nullptr){
        if(_main!=nullptr){
            _main->reject();
        }
        return;
    }
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(!code->isInEditor)
        return;
    if(_main!=nullptr){
        _main->accept();
    }
}
LD_EXPORT void AttachShow(LD_HANDLE handle,ShowCallback callback)
{
    if(handle==nullptr)
        return;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->isInEditor)
        return;
    code->isInEditor=true;
    code->isAttached=true;
    while(code->simulate->IsRuning()){
        QApplication::processEvents();
    }
    MainControl mc;
    _main=&mc;
    mc.Init(code);
    code->isAttached=false;
    if(callback!=nullptr){
        _callback=callback;
        callback(_main,mc.GetMenuBar());
    }else{
        mc.exec();
    }
    code->isAttached=true;
    while(code->simulate->IsRuning()){
        QApplication::processEvents();
    }
    mc.Release();
    code->isAttached=false;
    code->isInEditor=false;
    _main=nullptr;
    if(_needReleaseLadderHandle){
        ReleaseHandle(handle);
        _needReleaseLadderHandle=false;
    }
}
LD_EXPORT char* SaveToBuffer(LD_HANDLE handle,int& size)
{
    if(handle==nullptr)
        return nullptr;
    LadderData* code=reinterpret_cast<LadderData*>(handle);
    if(code->circuit==nullptr||code->simulate==nullptr)
        return nullptr;
    code->circuit->SetComments(code->simulate->GetComments());
    QJsonObject save;
    code->circuit->SaveProjectToBuffer(save);
    QJsonDocument doc2(save);
    auto json=doc2.toJson();
    size=json.size();
    char* mem=nullptr;
    if(size!=0){
        mem=new char[size+1]{};
        memcpy(mem,json,size);
    }
    return mem;
}
LD_EXPORT void SetMessageboxCallback(MessageBoxCallback mb)
{
    _messageBoxCallback=mb;
}
LD_EXPORT void SetDialogChromeCallback(DialogChromeCallback cb)
{
    _dialogChrome=cb;
}
LD_EXPORT void SetMenuBackgroundCallback(MenuBackgroudCallback callback){
    _setMenuBackgroundCallback=callback;
}
LD_EXPORT void SetSaveCallback(SaveCallback saveCallback)
{
    _saveCallback=saveCallback;
}
LD_EXPORT char* ShowEditor(const char* ladder,int& size,ShowCallback callback)
{
    if(_main!=nullptr)
        return nullptr;
    MainControl mc;
    _main=&mc;
    mc.Init();
    auto doc=QJsonDocument::fromJson(ladder);
    mc.LoadJson(doc.object());
    QObject::connect(_main,&MainControl::onSave,_main,[&](const char* json){
        if(_saveCallback!=nullptr){
            _saveCallback(json);
        }
    });
    if(callback!=nullptr){
        _callback=callback;
        callback(_main,mc.GetMenuBar());
        mc.CheckSaveUserCancels(true);
    }else
        mc.exec();
    char* mem=nullptr;
    if(mc.NeedSave()){
        auto save=mc.SaveJson();
        QJsonDocument doc2(save);
        auto json=doc2.toJson();
        size=json.size();
        if(size!=0){
            mem=new char[size+1]{};
            memcpy(mem,json,size);
        }
    }
    mc.Release();
    _main=nullptr;
    return mem;
}
// 签名跟着 export.h 走：第四参是宿主的声明类型表（nullptr = 空表 = 老行为）。
// 判据与产码分流都在 IntCodeBuilder 里（ClassifyOperand/FindDeclaredType），
// 这里只负责把表交给它 —— 类型口径只在 intcode 一处解释，不在导出层再猜一遍。
// 默认值只写在声明处，定义处重复会给 C2064 之类的新麻烦。
LD_EXPORT char* CompileLadderToIR(const char* ladderJson,int cycleUs,
                                  const char* symPrefix,
                                  const LdVarTypeTable* varTypes)
{
    if(ladderJson==nullptr)
        return nullptr;
    // 诊断按"一次编译"为单位采集：进来先清，出去时调用方用 TakeLadderDiagnostics 取
    LdUtil::ResetDiagnostics();
    auto doc=QJsonDocument::fromJson(ladderJson);
    if(!doc.isObject())
        return nullptr;
    /* 空对象 = 空工程（无任何梯级）：加载路径会拒绝，但作为程序它合法，
     * 直接产出空 IR（ops/symbols 为空数组），与空梯级编译结果一致 */
    if(doc.object().isEmpty()){
        QJsonObject ir;
        ir["version"]=1;
        ir["cycleUs"]=cycleUs>0?cycleUs:1000;
        ir["symbols"]=QJsonArray();
        ir["ops"]=QJsonArray();
        ir["opOwners"]=QJsonArray();   // 批BO：空程序的归属表同样给空数组，保持有键
        auto json=QJsonDocument(ir).toJson();
        const auto size=json.size();
        if(size==0)
            return nullptr;
        char* m=new char[size+1]{};
        memcpy(m,json.constData(),size);
        return m;
    }
    auto plc=new PlcProgram();
    auto circuit=new Circuit(plc);
    IntCodeBuilder* builder=nullptr;
    char* mem=nullptr;
    if(circuit->LoadProjectFromBuffer(doc.object())){
        if(cycleUs>0)
            plc->cycleTime=cycleUs;
        else if(plc->cycleTime<=0)
            plc->cycleTime=1000;    // TimerPeriod 依赖非零扫描周期
        builder=new IntCodeBuilder(plc);
        // 编译器派生名按 POU 名分命名空间（多 LD POU 共用一张全局槽表时会撞名）
        builder->SetSymPrefix(symPrefix);
        // 声明类型表交给产码侧：LD 元件只存操作数文本，纯名字看不出 INT/REAL，
        // 实型变体（OpFloat*）只在这张表查得到类型时才发（见 ClassifyOperand）
        builder->SetVarTypes(varTypes);
        builder->setGenRun();       // 不生成 INT_SIMULATE_*（编辑器显示专用 Op）
        BOOL ok=builder->GenerateIntermediateCode();
        builder->resetGenRun();
        /* 空梯级（空工程）也是合法程序：加载成功即导出（ops 可为空数组），
         * 供编辑器/运行时统一处理；仅加载或生成失败才返回 nullptr。
         * 追加一条：有**致命**诊断（被挡掉的 Op、位号回绕、常量溢出、定时器时基
         * 越界、ST_CALL 映射截断）时产出的 IR 已经是错的，同样算失败返回 nullptr，
         * 诊断文本由 TakeLadderDiagnostics 交接给调用方显示。 */
        if(ok && !LdUtil::HasFatal()){
            QJsonObject ir;
            ir["version"]=1;
            ir["cycleUs"]=plc->cycleTime;
            QJsonArray ops;
            QJsonArray opOwners;   // 批BO：与 ops 同下标的断点归属（上位机专用，见 AppendIrOp）
            QJsonObject syms;
            int i;
            for(int i = 0;i<builder->GetIntCodeLen();i++)
                // 符号登记与产码分流共用宿主那张声明表：不让 Op 视图把 INT 变量抬成 real
                AppendIrOp(ops,syms,builder->GetIntCode()[i],varTypes,
                           opOwners,builder->OpOwner(i));
            QJsonArray symArr;
            for(auto it=syms.begin();it!=syms.end();++it){
                QJsonObject s;
                s["name"]=it.key();
                s["type"]=it.value().toString();
                symArr.append(s);
            }
            ir["symbols"]=symArr;
            ir["ops"]=ops;
            ir["opOwners"]=opOwners;
            // 批BP：执行块的盒内 ST 文本走旁路表（4 KB 塞不进 IntOp 的 name 字段，
            // 而描述 Op 的 literal 只是它的序号）。与 opOwners 同一条**上位机专用**
            // 通道：IrFromJson 不认这个键、IrToJson 也不写它，所以它既不进工程文件、
            // 也不随下载发给设备 —— 设备看到的永远是宿主展开后的真实 Op。
            {
                QJsonArray snips;
                for(const auto& s : builder->execSnippets) {
                    QJsonObject one;
                    one["code"]=QString::fromUtf8(s.code.c_str());
                    if(s.gated) one["gated"]=1;
                    snips.append(one);
                }
                ir["execSnippets"]=snips;
            }
            auto json=QJsonDocument(ir).toJson();
            auto size=json.size();
            if(size!=0){
                mem=new char[size+1]{};
                memcpy(mem,json.constData(),size);
            }
        }
    }
    if(builder!=nullptr){
        builder->Release();
        delete builder;
    }
    circuit->FreeEntireProgram();
    delete circuit;
    delete plc;
    return mem;
}
LD_EXPORT char* TakeLadderDiagnosticsEx()
{
    // 带坐标版：每行 "rung\t致命\t文本"（rung 1 基，0 = 与该级无关）。上位机按它
    // 把诊断跳到具体某一级（双击错误定位到网络）。纯文本版保持不变。
    const char* text = LdUtil::DiagnosticsEx();
    if(text==nullptr)
        text="";
    size_t n=strlen(text);
    char* m=new char[n+1]{};
    memcpy(m,text,n);
    return m;
}
LD_EXPORT char* TakeLadderDiagnostics()
{
    // 交接上一次 CompileLadderToIR 采集到的诊断（每项一行，致命行带"致命: "前缀）。
    // 总返回一个 new[] 出来的 UTF-8 串（无诊断即空串，不是 nullptr），用 FreeString 释放。
    const char* text = LdUtil::Diagnostics();
    if(text==nullptr)
        text="";
    size_t n=strlen(text);
    char* m=new char[n+1]{};
    memcpy(m,text,n);
    return m;
}
LD_EXPORT void FreeString(char* p)
{
    delete[] p;
}
}
int UiPort::MessageBoxQ(QString message, QString title, UINT mFlags, UINT iFlags){
    if(_messageBoxCallback!=nullptr)
        return _messageBoxCallback(message.toUtf8().data(),title.toUtf8().data(),mFlags,iFlags);
    return 0;
}
int Dialogs::Exec(QDialog* dlg){
    // 先装外观（编辑器注册的 MDialog 同款标题栏），再走模态
    if(_dialogChrome!=nullptr && dlg!=nullptr)
        _dialogChrome(dlg);
    if(_callback!=nullptr){
        return _callback(dlg,nullptr);
    }
    return dlg->exec();
}
void UiPort::SetMenuBackgroundBlur(QMenu* menu)
{
    if(_setMenuBackgroundCallback!=nullptr){
        if(menu!=nullptr){
            _setMenuBackgroundCallback(menu);
        }
    }
}
