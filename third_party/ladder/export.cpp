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
// 追加一个 Op 到 ops 数组，并按 Op 语义登记符号（type: "bool"|"int"）。
// 模拟专用 Op（INT_SIMULATE_*）不导出。同一名字既作位又作变量时以 int 为准
// （运行期统一 int64 存储：IrOp::literal 与 IrInterpreter::vars_ 均为 long long；
// 变量值不可被按位截断）。
static void AppendIrOp(QJsonArray& ops,QJsonObject& syms,const IntOp& o)
{
    if(o.op==INT_SIMULATE_NODE_STATE||o.op==INT_SIMULATE_LEAF_STATE)
        return;
    auto addSym=[&](const char* name,const char* type){
        if(name==nullptr||name[0]=='\0')
            return;
        if(!syms.contains(name)||syms[name].toString().startsWith("bool"))
            syms[name]=type;
    };
    switch(o.op){
        // 纯位操作数
        case INT_SET_BIT:
        case INT_CLEAR_BIT:
        case INT_IF_BIT_SET:
        case INT_IF_BIT_CLEAR:
        case INT_EEPROM_BUSY_CHECK:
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
        case INT_UART_SEND:
        case INT_UART_RECV:
            addSym(o.name1,"int");
            addSym(o.name2,"bool");
            break;
        // 变量操作数
        case INT_SET_VARIABLE_TO_LITERAL:
        case INT_INCREMENT_VARIABLE:
        case INT_READ_ADC:
        case INT_SET_PWM:               // name2 是频率字面量文本，非符号
        case INT_EEPROM_READ:
        case INT_EEPROM_WRITE:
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
        // INT_ELSE/INT_END_IF/INT_COMMENT/INT_JMP/INT_SERVO_* 动作等无符号
        default:
            break;
    }
    QJsonObject jo;
    jo["op"]=o.op;
    jo["name1"]=o.name1;
    jo["name2"]=o.name2;
    jo["name3"]=o.name3;
    jo["literal"]=static_cast<qint64>(o.literal);
    ops.append(jo);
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
LD_EXPORT void SetVariable(LD_HANDLE handle,const char* name,long long v)
{
    if(handle==nullptr)
        return;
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
LD_EXPORT char* CompileLadderToIR(const char* ladderJson,int cycleUs)
{
    if(ladderJson==nullptr)
        return nullptr;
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
        builder->setGenRun();       // 不生成 INT_SIMULATE_*（编辑器显示专用 Op）
        BOOL ok=builder->GenerateIntermediateCode();
        builder->resetGenRun();
        /* 空梯级（空工程）也是合法程序：加载成功即导出（ops 可为空数组），
         * 供编辑器/运行时统一处理；仅加载或生成失败才返回 nullptr */
        if(ok){
            QJsonObject ir;
            ir["version"]=1;
            ir["cycleUs"]=plc->cycleTime;
            QJsonArray ops;
            QJsonObject syms;
            int i;
            for(int i = 0;i<builder->GetIntCodeLen();i++)
                AppendIrOp(ops,syms,builder->GetIntCode()[i]);
            QJsonArray symArr;
            for(auto it=syms.begin();it!=syms.end();++it){
                QJsonObject s;
                s["name"]=it.key();
                s["type"]=it.value().toString();
                symArr.append(s);
            }
            ir["symbols"]=symArr;
            ir["ops"]=ops;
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
