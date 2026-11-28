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
// All the simple dialogs that just require a row of text boxes: timer name
// and delay, counter name and count, move and arithmetic destination and
// operands. Try to reuse code a bit.
// Jonathan Westhues, Nov 2004
//-----------------------------------------------------------------------------
#include "linuxUI.h"
//#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>

#include "ldmicro.h"
#include <QComboBox>
#include <QCompleter>   // 操作数自动补全
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QCheckBox>
#include <vector>
#include "maincontrols.h"

static QDialog*     SimpleDialog;

constexpr int MAX_BOXES = 5;
static QLineEdit*   Textboxes[MAX_BOXES];
static QLabel*      Labels[MAX_BOXES];

static QGridLayout* SimpleGrid;
// 确定按钮由 ShowSimpleDialogImpl 挂"提交前查符号表"的那道闸（见文件头钩子说明），
// 所以这里要把按钮盒留给调用处，不能在这儿直接把 accepted 接到 accept() 上
static QDialogButtonBox* SimpleButtons = nullptr;

/*static LONG_PTR PrevAlnumOnlyProc[MAX_BOXES];
static LONG_PTR PrevNumOnlyProc[MAX_BOXES];*/

// （原先这里还有一张 NoCheckingOnBox[MAX_BOXES]：声明了、accept 分支也读它，但全树
//  没有任何一处赋值 —— 于是那条"可选槽"分支从未执行过。改由 ShowSimpleDialogImpl
//  的 optionalMask 参数点名，判据只留一份。）

/*static BOOL SIMPLE_DIALOG_ACTIVE = FALSE;*/

/*static SimpleDialogData SDdata;*/

//-----------------------------------------------------------------------------
// 操作数符号校验钩子（跨 DLL）。
//
// 为什么要有它：LD 的属性框过去只用 QRegularExpressionValidator 限字符集，
// 拼错的名字照收 —— 红线要等编辑器那侧的 IR 防抖重算才出，而且没有"就地声明"
// 入口。符号表（POU 变量 + VisibleVarDecls + 全局）在编辑器一侧，库一张表都没有，
// 所以判据只能回调过去问，而且必须与编译期同一张表（否则又会造出"编辑器能过、
// 装载期报错"那种不一致结论）。
//
// 存储与出口放在这个 TU：同批钩子（SetMessageboxCallback/SetDialogChromeCallback）
// 的实现在 export.cpp，而那份正被并行会话改（REAL 操作数打通）。导出符号定义在
// 哪个 TU 不影响链接，钩子的调用点反倒全在对话框这一侧，就近放更好读。
//-----------------------------------------------------------------------------
static OperandCheckCallback _operandCheck = nullptr;
static void* _operandCheckCtx = nullptr;

extern "C"{
LD_EXPORT void SetOperandCheckCallback(OperandCheckCallback cb, void* ctx)
{
    _operandCheck = cb;
    _operandCheckCtx = ctx;
}
}

bool EditorServices::CheckOperandNames(const QStringList& names, int typeHint)
{
    // 没注册钩子（独立跑 ldmicro、或编辑器侧还没建 LD 页）一律放行：
    // 库里没有符号表，判不了也不能瞎判
    if(_operandCheck == nullptr) return true;
    for(const QString& n : names) {
        if(n.trimmed().isEmpty()) continue;
        const QByteArray u = n.toUtf8();
        if(_operandCheck(LD_NAME_ASK, u.constData(), typeHint,
                         _operandCheckCtx) == 0)
            return false;   // 宿主拦住：对话框保持打开，让用户改名
    }
    return true;
}

void EditorServices::NotifyOperandsCommitted()
{
    if(_operandCheck == nullptr) return;
    // DONE 通知不带槽语义：名字已经写回元件，typeHint 无意义，凑齐签名即可
    _operandCheck(LD_NAME_DONE, "", LD_OPER_HINT_ANY, _operandCheckCtx);
}

//-----------------------------------------------------------------------------
// 操作数自动补全钩子（跨 DLL）：候选词的权威来源在编辑器（声明表 + 类型表 +
// 符号表 + POU 名），与 ST 编辑器那套补全用的是同一份词表（refreshStSupport）。
// 库这一侧只负责"问一次、装到输入框上"，不自己造词。
//-----------------------------------------------------------------------------
static OperandWordsCallback _operandWords = nullptr;
static void* _operandWordsCtx = nullptr;

extern "C"{
LD_EXPORT void SetOperandWordsCallback(OperandWordsCallback cb, void* ctx)
{
    _operandWords = cb;
    _operandWordsCtx = ctx;
}
}

QStringList EditorServices::OperandWords()
{
    // 没注册钩子（独立跑 ldmicro / 编辑器还没建 LD 页）就没有候选：给不出，
    // 也不拿别的东西凑（凑出来的名字写进去就是错的）
    if(_operandWords == nullptr) return QStringList();
    char* text = _operandWords(_operandWordsCtx);
    if(text == nullptr) return QStringList();
    const QString all = QString::fromUtf8(text);
    FreeString(text);   // 约定：钩子给的串由库侧释放
    QStringList out;
    const QStringList parts = all.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for(const QString& w : parts) {
        const QString t = w.trimmed();
        if(!t.isEmpty()) out << t;
    }
    return out;
}

// ---- 结构化候选表（SetOperandTableCallback 的库内出口）----
// 与 OperandWords 同一条跨 DLL 模式：宿主同步现算（栈上 vector），库侧
// 拷进 QVector 后即用完 —— 指针不越过本次调用。
static OperandTableCallback _operandTable = nullptr;
static void* _operandTableCtx = nullptr;

extern "C"{
LD_EXPORT void SetOperandTableCallback(OperandTableCallback cb, void* ctx)
{
    _operandTable = cb;
    _operandTableCtx = ctx;
}
}

QVector<LdOperandCandidate> EditorServices::OperandEntries()
{
    QVector<LdOperandCandidate> out;
    if(_operandTable != nullptr) {
        const LdOperandTable* t = _operandTable(_operandTableCtx);
        if(t != nullptr && t->entries != nullptr && t->count > 0) {
            out.reserve(t->count);
            for(int i = 0; i < t->count; i++) {
                const LdOperandEntry& e = t->entries[i];
                LdOperandCandidate o;
                o.name  = QString::fromUtf8(e.name ? e.name : "");
                o.type  = QString::fromUtf8(e.type ? e.type : "");
                o.addr  = QString::fromUtf8(e.addr ? e.addr : "");
                o.local = e.local;
                if(!o.name.isEmpty()) out.push_back(std::move(o));
            }
            return out;
        }
    }
    // 老宿主 / 未注册：纯名表转换（local=-1 未知，助手据此不分组、地址列空）
    const QStringList words = OperandWords();
    out.reserve(words.size());
    for(const QString& w : words) {
        LdOperandCandidate o;
        o.name = w;
        out.push_back(std::move(o));
    }
    return out;
}

void EditorServices::AttachOperandCompleter(QLineEdit* edit)
{
    if(edit == nullptr) return;
    const QStringList words = OperandWords();
    if(words.isEmpty()) return;
    // 包含匹配：打 "sp" 也能搜到 "speed"（CODESYS 的输入框就是这个行为）。
    // 大小写不敏感：LD 的操作数名大小写随用户写，搜索方不该被迫记准。
    QCompleter* c = new QCompleter(words, edit);
    c->setCaseSensitivity(Qt::CaseInsensitive);
    c->setFilterMode(Qt::MatchContains);
    c->setCompletionMode(QCompleter::PopupCompletion);
    c->setMaxVisibleItems(12);
    edit->setCompleter(c);
}

/// Simple dialog data flags
constexpr int SD_TIMER = 0x0000001;
constexpr int SD_COUNTER = 0x0000002;
constexpr int SD_CMP = 0x0000003;
constexpr int SD_MOVE = 0x0000004;
constexpr int SD_READ_ADC = 0x0000005;
constexpr int SD_SET_PWM = 0x0000006;
constexpr int SD_UART = 0x0000007;
constexpr int SD_MATH = 0x0000008;
constexpr int SD_SHIFT_REGISTER = 0x0000009;
constexpr int SD_FORMATTED_STRING = 0x0000010;
constexpr int SD_PERSIST = 0x0000011;
static inline void DestroyWindow (int boxes){
    for(int i = 0; i < boxes; i++) {
        delete Labels[i];
        delete Textboxes[i];
    }
    delete SimpleGrid;
    delete SimpleDialog;
    SimpleGrid = nullptr;
    SimpleDialog = nullptr;
    SimpleButtons = nullptr;   // 按钮盒是 SimpleDialog 的子对象，跟着一起没了
    EditorServices::ProgramChanged();
    // 值已经写回元件了：叫宿主**立刻**重算一次未声明红线（编辑即判），
    // 不再等 IR 防抖那一轮。放在这里而不是 accept 分支：拦住的提交什么都没改，
    // 而改名/取消也可能带下描述等副作用，重算一次是幂等的。
    EditorServices::NotifyOperandsCommitted();
}

static void MakeControls(int boxes, QStringList labels, DWORD fixedFontMask)
{
    int i;
    // HDC hdc = GetDC(SimpleDialog);
    // SelectObject(hdc, UiPort::MyNiceFont);

    // SIZE si;

    // int maxLen = 0;
    // for(i = 0; i < boxes; i++) {
    //     GetTextExtentPoint32(hdc, labels[i], strlen(labels[i]), &si);
    //     if(si.cx > maxLen) maxLen = si.cx;
    // }

    // int adj;
    // if(maxLen > 70) {
    //     adj = maxLen - 70;
    // } else {
    //     adj = 0;
    // }
    QGridLayout* grid = new QGridLayout();
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(SimpleDialog);
    UiPort::NiceFont(SimpleDialog);
    
    for(i = 0; i < boxes; i++) {
        // GetTextExtentPoint32(hdc, labels[i], strlen(labels[i]), &si);

        Labels[i] = new QLabel(labels[i]);
        UiPort::NiceFont(Labels[i]);
        grid->addWidget(Labels[i],i,0);

        Textboxes[i] = new QLineEdit();

        if(fixedFontMask & (1 << i)) {
            UiPort::FixedFont(Textboxes[i]);
        } else {
            UiPort::NiceFont(Textboxes[i]);
        }
        // 输入框给个下限：否则"标签 + 框 + 按钮"挤在一行时框被压成一条缝
        Textboxes[i]->setMinimumWidth(150);
        grid->addWidget(Textboxes[i],i,1);
    }
    SimpleGrid->addLayout(grid, 0,0);
    SimpleGrid->addWidget(ButtonBox, 0, 1);
    // accepted 不直接接 accept()：确定时要先拿操作数名去编辑器查符号表
    // （见 ShowSimpleDialogImpl 里那道闸），拦住就不关窗。按钮盒交给调用处挂闸。
    SimpleButtons = ButtonBox;
    QObject::connect(ButtonBox, SIGNAL(rejected()),
        SimpleDialog, SLOT(reject()));
}

//-----------------------------------------------------------------------------
// 对话框回写统一走这条：dests[] 指向叶子结构里的定长字段，而文本框在没有
// validator 的那几列（描述）可以放任意长的串，UTF-8 下 127 个汉字就是 381 字节
// —— 原版在这里裸 strcpy / 定长 strncpy（不收尾），前者写穿、后者留下没有终止符
// 的串。截断不当成功处理：报一条可见诊断。
//-----------------------------------------------------------------------------
// 收口到 LdUtil::CopyBack（见 ldmicro.h）：截断判据与诊断只留一份，属性对话框
// 不许各自再写一版 narrower 的 strncpy。
static void CopyBack(char *dst, size_t cap, const char *src)
{
    LdUtil::CopyBack(dst, cap, src);
}

// 实现体的前置声明：公开入口与各包装函数都要调它。默认值只在声明处给一次
// （与 Dialogs::ShowSimpleDialog 的表默认值一致），定义处不能重复。
static BOOL ShowSimpleDialogImpl(DWORD nameCheckMask, QString title, int boxes,
                                 QStringList labels,
                                 DWORD numOnlyMask, DWORD alnumOnlyMask,
                                 DWORD fixedFontMask, char **dests,
                                 int nameIdx = -1, int descIdx = -1, char before = 0,
                                 int nameIdx2 = -1, int descIdx2 = -1,
                                 char before2 = 0, DWORD optionalMask = 0,
                                 int typeHint = LD_OPER_HINT_ANY);

BOOL Dialogs::ShowSimpleDialog(QString title, int boxes,QStringList labels,
                      DWORD numOnlyMask,DWORD alnumOnlyMask,
                      DWORD fixedFontMask, char **dests,
                      int nameIdx,int descIdx,char before,
                      int nameIdx2,int descIdx2,char before2)
{
    // 对外签名一字不动（circuit.cpp 那批调用点不参与这次改动）：掩码 0 = 不查符号表。
    // 要查的框由各 Show*Dialog 包装函数点名着走 ShowSimpleDialogImpl。
    return ShowSimpleDialogImpl(0, title, boxes, labels, numOnlyMask, alnumOnlyMask,
                                fixedFontMask, dests, nameIdx, descIdx, before,
                                nameIdx2, descIdx2, before2);
}

//-----------------------------------------------------------------------------
// Number-prefix literal normalization: 16#FF / 2#1010 / 10#42 -> decimal text (the storage side
// parses decimal only). Required and optional slots share this -- making a slot "optional"
// (optionalMask) must not change how non-empty values are stored, or the same field would store
// two shapes depending on the mask spelling.
//-----------------------------------------------------------------------------
static QString NormalizeLdText(const QString &text)
{
    if(text.startsWith("16#"))
        return QString::number(text.mid(3).toLongLong(nullptr, 16));
    if(text.startsWith("2#"))
        return QString::number(text.mid(2).toLongLong(nullptr, 2));
    if(text.startsWith("10#"))
        return QString::number(text.mid(3).toLongLong(nullptr, 10));
    return text;
}

//-----------------------------------------------------------------------------
// nameCheckMask：哪些文本框的内容是"落在工程变量空间里的操作数名"，确定时要先去
// 编辑器查符号表。只能由调用方点名 —— "这一栏是变量、还是跳转标签、还是描述"
// 是语义知识，拿 alnumOnlyMask 之类的字符集掩码去猜会把跳转标签（LDmicro 自己的
// 标签命名空间）也一起误拦。判据与放行口径都在编辑器那侧（与编译期同一张表）。
//-----------------------------------------------------------------------------
static BOOL ShowSimpleDialogImpl(DWORD nameCheckMask, QString title, int boxes,
                                 QStringList labels,
                                 DWORD numOnlyMask, DWORD alnumOnlyMask,
                                 DWORD fixedFontMask, char **dests,
                                 int nameIdx, int descIdx, char before,
                                 int nameIdx2, int descIdx2, char before2,
                                 DWORD optionalMask, int typeHint)
{
    BOOL RetVal = FALSEQ;

    if(boxes > MAX_BOXES) oops();

    SimpleDialog = UiPort::CreateWindowClient(title, 100, 100, 380, 140, nullptr);
    SimpleGrid = new QGridLayout(SimpleDialog);
    SimpleDialog->setWindowTitle(title);
    MakeControls(boxes, labels, fixedFontMask);
    int i;
    for(i = 0; i < boxes; i++) {
        Textboxes[i]->setText(dests[i]);
        if(numOnlyMask & (1 << i)) {
            Textboxes[i]->setValidator(
        new QRegularExpressionValidator(QRegularExpression("^16#[0-9a-fA-F]+|^2#[0-1]+|^10#-?[0-9]+[.]?[0-9]+|-?[0-9]+[.]?[0-9]+")));
        }
        if(alnumOnlyMask & (1 << i)) {
            // 允许直接地址与位后缀（%IX0.0/%MW8_000）；基数字面量分支照旧。
            Textboxes[i]->setValidator(
                new QRegularExpressionValidator(
                    QRegularExpression("^16#[a-zA-Z0-9_'-]+|^2#[a-zA-Z0-9_'-]+|10#[a-zA-Z0-9_'-]+|" + QString(kOperandNamePattern))));
        }
        // 操作数框挂自动补全：与提交前那道闸同一批框（nameCheckMask），
        // 定时器/计数器实例名槽除外 —— 那几个框的前缀是对话框强加给用户的
        //（before='T'/'C'），补全给不出带前缀的名字，挂上去只会误导。
        if((nameCheckMask & (1u << i)) != 0 &&
            !((before != 0 && i == nameIdx) || (before2 != 0 && i == nameIdx2)))
        {
            EditorServices::AttachOperandCompleter(Textboxes[i]);
        }
    }
    Textboxes[0]->setFocus();
    // 提交前的那道闸（见文件头的跨 DLL 钩子说明）：未声明的名字过去会被静默收下，
    // 红线要等 IR 防抖才出，也没有就地声明的入口。拦住时不关窗，用户改完名再点确定。
    if(SimpleButtons != nullptr && nameCheckMask != 0) {
        QObject::connect(SimpleButtons, &QDialogButtonBox::accepted, SimpleDialog,
                         [=] {
            QStringList probe;
            for(int k = 0; k < boxes; k++) {
                if((nameCheckMask & (1u << k)) == 0) continue;
                // 定时器/计数器实例名带 before='T'/'C' 前缀，那是 LDmicro 自己的
                // 实例命名空间（codegen 把整个名字当变量/位槽，运行期"读即建 0"），
                // 工程符号表里永远没有它：拦下来只会误报，而且前缀是对话框强加的、
                // 用户去不掉。它旁边的延时/预设值框才是真变量槽，那边查。
                if(before != 0 && k == nameIdx) continue;
                if(before2 != 0 && k == nameIdx2) continue;
                probe << Textboxes[k]->text().trimmed();
            }
            if(!EditorServices::CheckOperandNames(probe, typeHint)) return;
            SimpleDialog->accept();
        });
    }
    if(nameIdx!=-1&&descIdx!=-1){
        QObject::connect(Textboxes[nameIdx],&QLineEdit::textChanged,SimpleDialog,[&](const QString& text)
        {
            // 原来 const_cast<char *>(text.toStdString().c_str()) 取的是临时 std::string
            // 的指针，语句一结束就悬垂；且 before==0 时 names[0] 没赋值就被读。
            const QByteArray u = text.toUtf8();
            char names[MAX_NAME_LEN] = {};
            char *slot = names;
            if(before != 0) {
                names[0] = before;
                slot = names + 1;
            }
            CopyBack(slot, static_cast<size_t>(names + MAX_NAME_LEN - slot),
                     u.constData());
            Textboxes[descIdx]->setText(EditorServices::GetDescription(names));
        });
    }
    if(nameIdx2!=-1&&descIdx2!=-1){
        QObject::connect(Textboxes[nameIdx2],&QLineEdit::textChanged,SimpleDialog,[&](const QString& text)
        {
            const QByteArray u = text.toUtf8();
            char names[MAX_NAME_LEN] = {};
            char *slot = names;
            if(before2 != 0) {
                names[0] = before2;
                slot = names + 1;
            }
            CopyBack(slot, static_cast<size_t>(names + MAX_NAME_LEN - slot),
                     u.constData());
            Textboxes[descIdx2]->setText(EditorServices::GetDescription(names));
        });
    }
    UiPort::FitDialog(SimpleDialog, 380);   // 按内容定尺寸：短对话框不再把行挤在一起
    int ret = Dialogs::Exec(SimpleDialog);
    switch(ret)
    {
        case QDialog::Accepted:
        {
            for(i = 0; i < boxes; i++) {
                if((optionalMask & (1u << i)) != 0) {
                    // 可选槽（操作数留空/描述）：空是**合法值**，必须原样写回。
                    // 以前它们和必填槽走同一条路，留空既报 "Empty textbox; not
                    // permitted" 又不写回，于是填过的值再也删不掉、注释清不干净
                    // （包装函数事后把临时缓冲拷回字段，带回的就是那个旧值）。
                    // Operand and required slots share the same numeric normalization (NormalizeLdText); the description
                    // box is free text and is not normalized.
                    const bool isDesc = (i == descIdx || i == descIdx2);
                    const size_t cap = isDesc
                                           ? static_cast<size_t>(MAX_COMMENT_LEN)
                                           : static_cast<size_t>(MAX_NAME_LEN);
                    const QString t = isDesc
                        ? Textboxes[i]->text()
                        : NormalizeLdText(Textboxes[i]->text());
                    CopyBack(dests[i], cap, t.toUtf8().constData());
                } else {
                    char get[MAX_NAME_LEN]={};
                    // SendMessage(Textboxes[i], WM_GETTEXT, 15, (LPARAM)get);
                    QString text=Textboxes[i]->text();
                    if(text.startsWith("16#") || text.startsWith("2#") ||
                       text.startsWith("10#")){
                        CopyBack(dests[i], MAX_NAME_LEN,
                                 NormalizeLdText(text).toUtf8().constData());
                    }else{
                        // 原来 strncpy(get, text.c_str(), text.size())：get 是 128 定长，
                        // 而 text.size() 是 UTF-8 字节数，一个长名字/中文串当场写穿栈
                        CopyBack(get, sizeof(get),
                                 Textboxes[i]->text().toUtf8().constData());

                        if( (!strchr(get, '\'')) ||
                            (get[0] == '\'' && get[2] == '\'' && strlen(get)==3) )
                        {
                            if(strlen(get) == 0) {
                                LdUtil::Error(Lang::Tr("Empty textbox; not permitted."));
                            } else {
                                // 各列的目的缓冲宽度不一（名字 128、描述 256），这里按
                                // 最小者保守夹住，超限报可见诊断而不是静默截断
                                CopyBack(dests[i], MAX_NAME_LEN, get);
                            }
                        } else {
                            LdUtil::Error(Lang::Tr("Bad use of quotes: <%s>"), get);
                        }
                    }
                }
            }
            RetVal = TRUEQ;
            break;
        }
        case  QDialog::Rejected:
        RetVal = FALSEQ;
        break;
    }
    DestroyWindow(boxes);
    return RetVal;
}

void Dialogs::ShowTimerDialog(int which, char *delay, char *name)
{
    QString s;
    switch(which) { 
        case ELEM_TON: s = QObject::tr("Turn-On Delay"); break;
        case ELEM_TOF: s = QObject::tr("Turn-Off Delay"); break;
        case ELEM_RTO: s = QObject::tr("Retentive Turn-On Delay"); break;
        default: oops(); break;
    }
   
    // 延时的写法与单位见 intcode.h 的 LdTime：显示与输入都是**标准时间格式**
    //（T#2s / T#200ms / T#1.5s，与 CODESYS 同形），输入裸数字按**毫秒**，填变量名
    // 则该变量的值按毫秒（与 ST/FBD 里 TIME 的口径一致）。
    // 顺带修掉一个致命的老问题：旧实现把数字写成 sprintf("%f")（"5000.000000"），
    // 而编译期 IsRealNumber 把带小数点的文本判成"实数常量"直接致命 —— 也就是说
    // **从本对话框填数字的定时器根本编不过**。现在存的是标准字面量，不经过那条路。
    QStringList labels = { QObject::tr("Name:"),QObject::tr("Description:"),
                           QObject::tr("Delay (T#2s / T#200ms / 变量名):") };

    // 原来是 delBuf[16]/nameBuf[16]：源分别是 delay 和 name+1 这两个 MAX_NAME_LEN
    // 宽度的字段，所以双击一个名字超过 15 字符的定时器就当场写穿栈缓冲。
    char delBuf[MAX_NAME_LEN];
    char nameBuf[MAX_NAME_LEN];
    // 描述的存储端是 std::string（SetName 直收），PouDeclPane 灌进来的变量注释
    // 可达 MAX_COMMENT_LEN——裸 strcpy 进 256 栈缓冲会被长注释写穿。
    char descBuf[MAX_COMMENT_LEN];
    strcpy(nameBuf, name+1);
    CopyBack(descBuf, sizeof(descBuf), EditorServices::GetDescription(name));
    // 预填：字面量与变量名原样；旧式裸数字（旧版本写的微秒值）换算成标准格式显示
    // —— 用户看到的就是真实整定值，确定一次即把元件升级成标准写法
    {
        long long us = 0;
        std::string why;
        const LdTime::Kind k = LdTime::Resolve(delay, &us, &why);
        if(k == LdTime::Kind::BareNumber)
            CopyBack(delBuf, sizeof(delBuf), LdTime::Text(us).c_str());
        else
            CopyBack(delBuf, sizeof(delBuf), delay);
    }
    char *dests[] = { nameBuf, descBuf, delBuf };
    // 掩码 0x5：Name 框（'T' 前缀实例名，Impl 里按 before 跳过）+ Delay 框
    //（延时写变量名时就是真操作数）。alnumOnlyMask 只留 Name 框：延时框的"操作数名"
    // 字符集 validator 连标准字面量的 'T' 都打不进去（"^...[A-Za-z_]..." 那个分支
    // 允许 T，但 '#' 不在集合里），改由确认时的 LdTime::Resolve 逐条判。
    // optionalMask=0x06: bit1 description box, bit2 setpoint box may be empty -- PT, like the element
    // body, is "filled in by the user later" (AddTimer no longer pre-fills; CODESYS rule); an empty PT
    // is written back as-is (a filled one can also be cleared), and TimerPreset stops it at compile
    // time with a double-click-to-fill prompt. Only the instance name stays required.
    if(ShowSimpleDialogImpl(0x5, s, 3, labels, 0x0, 0x1, (1 << 0), dests, 0, 1, 'T',
                            -1, -1, 0, 0x06, LD_OPER_HINT_NUM)) {
        name[0] = 'T';
        strcpy(name+1, nameBuf);
        EditorServices::AddDescription(name,descBuf);
        if(delBuf[0] == '\0') {
            // empty PT = not filled yet (matching the insert default): writing back as-is is what allows
            // clearing an old value; bad/empty values are gated at compile time (intcode.cpp's TimerPreset via
            // LdTime::Resolve reports a fatal).
            delay[0] = '\0';
        } else {
            long long us = 0;
            std::string why;
            const LdTime::Kind k = LdTime::Resolve(delBuf, &us, &why, /*bareIsMs=*/true);
            if(k == LdTime::Kind::Bad) {
                LdUtil::Error(Lang::Tr("延时 '%s' 不可用：%s"), delBuf, why.c_str());
            } else if(k == LdTime::Kind::Name) {
                CopyBack(delay, MAX_NAME_LEN, delBuf);   // 变量名：原样存
            } else if(us <= 0) {
                LdUtil::Error(Lang::Tr("Delay cannot be zero or negative."));
            } else if(us > 2147000000LL) {   // 上限 = 编译期 TimerPeriod 的 int 微秒
                LdUtil::Error(Lang::Tr("延时过长：最大 2147 秒。"));
            } else if(k == LdTime::Kind::Literal) {
                CopyBack(delay, MAX_NAME_LEN, delBuf);   // 标准字面量：原样存
            } else {
                // 裸数字按毫秒（新口径）→ 存成标准写法，元件从此不再有"裸数字是微秒还是
                // 毫秒"的二义
                CopyBack(delay, MAX_NAME_LEN, LdTime::Text(us).c_str());
            }
        }
    }
}

void Dialogs::ShowCounterDialog(int which, char *maxV, char *name)
{
    QString title;

    switch(which) {
        case ELEM_CTU:  title = QObject::tr("Count Up"); break;
        case ELEM_CTD:  title = QObject::tr("Count Down"); break;
        case ELEM_CTC:  title = QObject::tr("Circular Counter"); break;

        default: oops();
    }

    QStringList labels = { QObject::tr("Name:"),QObject::tr("Description:"), (which == ELEM_CTC ? QObject::tr("Max value:") :
        QObject::tr("True if >= :")) };
    // 同 ShowTimerDialog：存储端描述可达 MAX_COMMENT_LEN，裸 strcpy 会写穿
    char descBuf[MAX_COMMENT_LEN];
    CopyBack(descBuf, sizeof(descBuf), EditorServices::GetDescription(name));
    char *dests[] = { name+1, descBuf, maxV };
    // 掩码 0x5：实例名框（'C' 前缀，Impl 里跳过）+ 预设值框（可写变量名）
    // optionalMask=0x06：bit1 描述框、bit2 预设值框都可留空 —— PV 与插入默认一致
    // is "filled in by the user later": empty writes back as-is (clearable); RequireTcParam stops it at compile time.
    if(ShowSimpleDialogImpl(0x5, title, 3, labels, 0x0, 0x5, 0x1, dests, 0, 1, 'C',
                             -1, -1, 0, 0x06, LD_OPER_HINT_NUM)){
        EditorServices::AddDescription(name,descBuf);
    }
}
void Dialogs::ShowRangeDialog(char* max,char* min,char* base,char* op)
{
    QString title = QObject::tr("Compare Range");
    QStringList labels = { QObject::tr("Name:"),
                           QObject::tr("Max value:"),
                           QObject::tr("Min value:"),
                           QObject::tr("Base value:")
                         };
    char *dests[] = { op ,max, min, base};
    // 四栏全是被比较的操作数（无描述框、无前缀实例名），都是真变量槽。
    // 原先第 5 栏是 ENO 引出槽（掩码 0x1f/optionalMask 0x10），ENO 机制下线后删除。
    // optionalMask=0xF: all four operands may be empty (matching the insert default; user fills later) --
    // empty writes back as-is (clearable); intcode.cpp's ELEM_RANGE stops it at compile time.
    ShowSimpleDialogImpl(0xf, title, 4, labels, 0x0, 0xf, 0xf, dests,
                         -1, -1, 0, -1, -1, 0, 0xF, LD_OPER_HINT_NUM);
}
void Dialogs::ShowCmpDialog(int which, char *op1, char *op2)
{
    QString title;
    char *l2;
    switch(which) {
        case ELEM_EQU:
            title = QObject::tr("If Equals");
            l2 = Lang::Tr("= :");
            break;

        case ELEM_NEQ:
            title = QObject::tr("If Not Equals");
            l2 = Lang::Tr("/= :");
            break;

        case ELEM_GRT:
            title = QObject::tr("If Greater Than");
            l2 = Lang::Tr("> :");
            break;

        case ELEM_GEQ:
            title = QObject::tr("If Greater Than or Equal To");
            l2 = Lang::Tr(">= :");
            break;

        case ELEM_LES:
            title = QObject::tr("If Less Than");
            l2 = Lang::Tr("< :");
            break;

        case ELEM_LEQ:
            title = QObject::tr("If Less Than or Equal To");
            l2 = Lang::Tr("<= :");
            break;

        default:
            oops();
    }
    QStringList labels = { QObject::tr("'Closed' if:"), l2 };
    char *dests[] = { op1, op2 };
    // 掩码 0x3：两个被比较的操作数。
    // 原先第 3 栏是 ENO 引出槽（掩码 0x7/optionalMask 0x04），ENO 机制下线后删除。
    // optionalMask=0x3: both sides may be empty (matching the insert default; user fills later) -- empty
    // writes back as-is (clearable); intcode.cpp's ELEM_EQU..LEQ stops it at compile time.
    ShowSimpleDialogImpl(0x3, title, 2, labels, 0, 0x3, 0x3, dests,
                         -1, -1, 0, -1, -1, 0, 0x3, LD_OPER_HINT_NUM);
}

void Dialogs::ShowMoveDialog(char *dest, char *src)
{
    QStringList labels = { QObject::tr("Destination:"),QObject::tr("Description:"),
                           QObject::tr("Source:"),QObject::tr("Description:") };
    // 描述的存储端是 std::string，可达 MAX_COMMENT_LEN —— 裸 strcpy 进 256 栈
    // 缓冲会被长注释写穿（同 ShowTimerDialog/ShowCounterDialog 的坑）。
    char descDBuf[MAX_COMMENT_LEN];
    CopyBack(descDBuf, sizeof(descDBuf), EditorServices::GetDescription(dest));
    char descSBuf[MAX_COMMENT_LEN];
    CopyBack(descSBuf, sizeof(descSBuf), EditorServices::GetDescription(src));
    char *dests[] = { dest,descDBuf,src,descSBuf};
    // 掩码 0x5：dest(bit0) + src(bit2) 两个变量槽要查（bit1/bit3 是描述框，不查）。
    // optionalMask=0xF: all four slots may be empty -- dest/src match the insert default (user fills
    // later), empty writes back as-is (clearable); intcode.cpp's ELEM_MOVE stops it at compile time.
    // 原先 bit4 是 ENO 引出槽（掩码 0x15/optionalMask 含 0x10），ENO 机制下线后删除。
    // 注意实参个数：before2 位（第 14 个）必须补上那个 0 —— 之前漏了它，
    // 0xA 落进 before2、optionalMask 丢成默认 0：src 框既没有补全也不进
    // 符号校验，描述联动查的是 "\n<name>"，两个描述框还变成了必填。
    if(ShowSimpleDialogImpl(0x5, QObject::tr("Move"), 4, labels, 0, 0x5, 0x5, dests,
                            0, 1, 0, 2, 3, 0, 0xF, LD_OPER_HINT_NUM)){
        if(!IntUtil::IsNumber(dest))
            EditorServices::AddDescription(dest,descDBuf);
        if(!IntUtil::IsNumber(src))
            EditorServices::AddDescription(src,descSBuf);
    }
}

// 执行块（CODESYS Execute Box）：一段自由 ST 文本。对侧把 snippet 存在盒子自己的
// 实现对象里、用内嵌的 IEC 文本编辑器改（STSnippetEditor），没有形参表也没有
// 实例名；我方用同一个形态，只是编辑器换成 QPlainTextEdit。
BOOL Dialogs::ShowExecBoxDialog(ElemLeaf *l)
{
    if(l == nullptr) return FALSEQ;

    BOOL RetVal = FALSEQ;
    QDialog *dlg = UiPort::CreateWindowClient(QObject::tr("执行块（盒内 ST）"),
                                              100, 100, 560, 420, nullptr);
    dlg->setWindowTitle(QObject::tr("执行块（盒内 ST）"));
    QGridLayout *grid = new QGridLayout(dlg);
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(dlg);
    UiPort::NiceFont(dlg);

    QLabel *hint = new QLabel(
        QObject::tr("盒内 ST 在所在梯级供电时执行。可直接使用工程里的变量名，"
                    "无需声明；需要局部变量时可在开头写 VAR … END_VAR。"),
        dlg);
    hint->setWordWrap(true);
    UiPort::NiceFont(hint);

    QPlainTextEdit *code = new QPlainTextEdit(dlg);
    {
        QFont mono = code->font();
        mono.setFamily(QStringLiteral("Consolas"));
        mono.setStyleHint(QFont::Monospace);
        code->setFont(mono);
    }
    code->setLineWrapMode(QPlainTextEdit::NoWrap);
    code->setPlainText(QString::fromUtf8(l->d.exec.code));
    code->setMinimumHeight(240);

    QCheckBox *en = new QCheckBox(
        QObject::tr("带 EN/ENO 引脚（取消勾选 = CODESYS 的“无 EN/ENO”版本）"), dlg);
    en->setChecked(l->d.exec.noEN == 0);

    grid->addWidget(hint, 0, 0, 1, 2);
    grid->addWidget(code, 1, 0, 1, 2);
    grid->addWidget(en, 2, 0, 1, 2);
    grid->addWidget(ButtonBox, 3, 0, 1, 2);
    grid->setSpacing(4);

    QObject::connect(ButtonBox, &QDialogButtonBox::accepted, dlg, [&] {
        // 定长字段：超长一律拦住，不做静默截断（截断的 ST 可能语法仍合法，
        // 只是少执行了后半段 —— 比报错危险得多）
        if(code->toPlainText().toUtf8().size() >= EXEC_CODE_LEN) {
            UiPort::MessageBoxQ(
                QObject::tr("代码过长（上限 %1 字节）。请拆成多个执行块。")
                    .arg(EXEC_CODE_LEN - 1),
                QObject::tr("执行块"), MB_OKQ, MB_ICONWARNINGQ);
            code->setFocus();
            return;
        }
        dlg->accept();
    });
    QObject::connect(ButtonBox, SIGNAL(rejected()), dlg, SLOT(reject()));

    UiPort::FitDialog(dlg, 560);
    if(Dialogs::Exec(dlg) == QDialog::Accepted) {
        const QByteArray utf8 = code->toPlainText().toUtf8();
        CopyBack(l->d.exec.code, sizeof(l->d.exec.code), utf8.constData());
        l->d.exec.noEN = en->isChecked() ? 0 : 1;
        RetVal = TRUEQ;
    }

    delete dlg;
    EditorServices::ProgramChanged();
    EditorServices::NotifyOperandsCommitted();
    return RetVal;
}

// RS 复位优先触发器：实例名 + SET/RESET 位输入实参 + Q 位输出变量
void Dialogs::ShowRsDialog(char *set, char *reset, char *q, char *name, BOOL noEn)
{
    // 无 EN/ENO 时 SET 就是梯级线接进来的那一位（见 BoxFirstPinOnRung），
    // set 字段不参与产码 —— 标签上直接说清楚，免得用户改了没反应
    QStringList labels = { QObject::tr("实例名（框体上方显示）:"),
                           noEn ? QObject::tr("置位输入 SET（由梯级线驱动，本框无效）:")
                                : QObject::tr("置位输入 SET:"),
                           QObject::tr("复位输入 RESET:"),
                           QObject::tr("输出 Q:") };
    char *dests[] = { name, set, reset, q };
    // SET/RESET/Q（bit1/2/3）是位操作数：查符号表 + BOOL 类型提示；实例名
    //（bit0）不查 —— 它住在 RS 实例命名空间里（产码状态位的键，见 intcode.cpp
    // 的 $rs_），不是工程变量，符号表里永远没有它，拦下来只会误报（与定时器
    // 的 'T' 前缀实例名同理）。alnumOnlyMask 连实例名一起给：标识符字符集。
    // SET/RESET/Q are optional slots (optionalMask 0xE): empty is a legal
    // value and must be written back as-is -- AddRs now inserts the box with
    // all three operands empty (CODESYS-style, user-filled), and a filled
    // operand must stay clearable (e.g. to switch that pin to a feed branch;
    // feeding never relies on the field text). Empty SET/RESET without a feed
    // branch is caught at compile time (intcode.cpp ELEM_RS). The instance
    // name stays required.
    ShowSimpleDialogImpl(0xE, QObject::tr("RS（复位优先触发器）"), 4, labels,
        0, 0xF, 0xF, dests, -1, -1, 0, -1, -1, 0, 0xE, LD_OPER_HINT_BOOL);
}

void Dialogs::ShowMathDialog(int which, char *dest, char *op1, char *op2)
{
    QString title;
    char *l2;
    if(which == ELEM_ADD) {
        l2 = Lang::Tr("+ :");
        title = QObject::tr("Add");
    } else if(which == ELEM_SUB) {
        l2 = Lang::Tr("- :");
        title = QObject::tr("Subtract");
    } else if(which == ELEM_MUL) {
        l2 = Lang::Tr("* :");
        title = QObject::tr("Multiply");
    } else if(which == ELEM_DIV) {
        l2 = Lang::Tr("/ :");
        title = QObject::tr("Divide");
    } else if(which == ELEM_MOD) {
        l2 = Lang::Tr("% :");
        title = QObject::tr("Modulus");
    } else if(which == ELEM_AND) {
        l2 = Lang::Tr("& :");
        title = QObject::tr("And");
    } else if(which == ELEM_OR) {
        l2 = Lang::Tr("| :");
        title = QObject::tr("Or");
    } else if(which == ELEM_XOR) {
        l2 = Lang::Tr("^ :");
        title = QObject::tr("Xor");
    } else if(which == ELEM_NOT) {
        l2 = Lang::Tr("! :");
        title = QObject::tr("Not");
    } else if(which == ELEM_NEG) {
        l2 = Lang::Tr("~ :");
        title = QObject::tr("Neg");
    } else if(which == ELEM_SHL) {
        l2 = Lang::Tr("<< :");
        title = QObject::tr("SHL");
    } else if(which == ELEM_SHR) {
        l2 = Lang::Tr(">> :");
        title = QObject::tr("SHR");
    } else if(which == ELEM_ROL) {
        l2 = Lang::Tr("<<< :");
        title = QObject::tr("ROL");
    } else if(which == ELEM_ROR) {
        l2 = Lang::Tr(">>> :");
        title = QObject::tr("ROR");
    } else oops();
    if(which != ELEM_NOT && which !=ELEM_NEG){
        QStringList labels = { QObject::tr("Destination:"), QObject::tr("Description:"),
                               QObject::tr("is set := :"), l2 };
        char descDBuf[MAX_COMMENT_LEN];
        CopyBack(descDBuf, sizeof(descDBuf), EditorServices::GetDescription(dest));
        char *dests[] = { dest, descDBuf, op1, op2 };
        // 掩码 0xD：目标(bit0) + 两个源操作数(bit2/bit3) 要查（bit1 是描述框，不查）。
        // optionalMask=0xF：目标/两个操作数与描述框全部可留空 —— 操作数与插入默认
        // matching the default (user fills later), empty writes back as-is (clearable); empty operands are
        // stopped at compile time (intcode.cpp's math family).
        // 原先 bit4 是 ENO 引出槽（掩码 0x1D/optionalMask 含 0x10），ENO 机制下线后删除。
        if(ShowSimpleDialogImpl(0xD, title, 4, labels, 0, 0xD, 0xD, dests,
                                0, 1, 0, -1, -1, 0, 0xF, LD_OPER_HINT_NUM)){
            if(!IntUtil::IsNumber(dest)){
                EditorServices::AddDescription(dest,descDBuf);
            }
        }
    }else{
        QStringList labels = { QObject::tr("Destination:"),QObject::tr("Description:"), l2 };
        char descDBuf[MAX_COMMENT_LEN];
        CopyBack(descDBuf, sizeof(descDBuf), EditorServices::GetDescription(dest));
        char *dests[] = { dest, descDBuf, op1 };
        // 掩码 0x5：目标(bit0) + 唯一源操作数(bit2) 要查（bit1 是描述框）。
        // optionalMask=0x7：目标/唯一操作数/描述框全部可留空（与插入默认一致），
        // empty writes back as-is; empty operands are stopped at compile time.
        if(ShowSimpleDialogImpl(0x5, title, 3, labels, 0, 0x5, 0x5, dests,
                                0, 1, 0, -1, -1, 0, 0x7, LD_OPER_HINT_NUM)){
            if(!IntUtil::IsNumber(dest)){
                EditorServices::AddDescription(dest,descDBuf);
            }
        }
    }
}

void Dialogs::ShowShiftRegisterDialog(char *name, int *stages)
{
    char stagesStr[20];
    sprintf(stagesStr, "%d", *stages);

    QStringList labels = { QObject::tr("Name:"), QObject::tr("Stages:") };
    char *dests[] = { name, stagesStr };
    // 掩码 0x1：只有名字框是变量槽（位存储基名）；stages 是纯数字。
    // 类型提示 BOOL：基名的各级 name0..nameN 都是位（intcode.cpp ELEM_SHIFT_REGISTER
    // 按位拷贝），自动声明/对话框的默认类型都该落在位上。
    // optionalMask=0x1: the base name may be empty (AddShiftRegister no longer pre-fills; user fills
    // later) -- empty writes back as-is (clearable); intcode.cpp's ELEM_SHIFT_REGISTER stops it at compile time.
    ShowSimpleDialogImpl(0x1, QObject::tr("Shift Register"), 2, labels,
                         0x2, 0x1, 0x1, dests, -1, -1, 0, -1, -1, 0, 0x1,
                         LD_OPER_HINT_BOOL);
    *stages = atoi(stagesStr);

    if(*stages <= 0 || *stages >= 200) {
        LdUtil::Error(Lang::Tr("Not a reasonable size for a shift register."));
        *stages = 1;
    }
}

//-----------------------------------------------------------------------------
// Dialog for the servo (motion) instructions: one dialog for all five types;
// which determines the visible fields. All value fields accept either a
// variable name or a decimal number (constant), like the MOVE instruction.
//-----------------------------------------------------------------------------
BOOL Dialogs::ShowServoDialog(int *which, ElemLeaf *l)
{
    QString title;
    switch(*which) {
        case ELEM_SERVO_MOVE:   title = QObject::tr("Servo Move");   break;
        case ELEM_SERVO_HOME:   title = QObject::tr("Servo Home");   break;
        case ELEM_SERVO_ENABLE: title = QObject::tr("Servo Enable"); break;
        case ELEM_SERVO_JOG:    title = QObject::tr("Servo Jog");    break;
        case ELEM_SERVO_STOP:   title = QObject::tr("Servo Stop");   break;
        default: oops();
    }

    BOOL RetVal = FALSEQ;

    QDialog *dlg = UiPort::CreateWindowClient(title, 100, 100, 380, 200, nullptr);
    dlg->setWindowTitle(title);
    QGridLayout *grid = new QGridLayout(dlg);
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(dlg);
    UiPort::NiceFont(dlg);

    // 实例名（CODESYS SoftMotion 的 MC_* 是 FB 实例，名字显示在框体上方）。
    // 不查符号表：实例名住在实例命名空间（产码边沿状态位的键，见 intcode.cpp
    // 的 $sv_），不是工程变量。
    QLabel *nameLabel = new QLabel(QObject::tr("实例名（框体上方显示）:"), dlg);
    QLineEdit *nameTextbox = new QLineEdit(dlg);
    UiPort::NiceFont(nameTextbox);
    grid->addWidget(nameLabel, 0, 0);
    grid->addWidget(nameTextbox, 0, 1);

    QLabel *axisLabel = new QLabel(QObject::tr("Axis (0-7):"), dlg);
    QLineEdit *axisTextbox = new QLineEdit(dlg);
    UiPort::NiceFont(axisTextbox);
    axisTextbox->setValidator(
        new QRegularExpressionValidator(QRegularExpression("[0-7]")));

    grid->addWidget(axisLabel, 1, 0);
    grid->addWidget(axisTextbox, 1, 1);

    int row = 2;
    QCheckBox *absCheckbox = nullptr;
    QLabel *posLabel = nullptr, *spdLabel = nullptr, *accLabel = nullptr,
           *decLabel = nullptr;
    QLineEdit *posTextbox = nullptr, *spdTextbox = nullptr, *accTextbox = nullptr,
              *decTextbox = nullptr;

    if(*which == ELEM_SERVO_MOVE) {
        absCheckbox = new QCheckBox(QObject::tr("Absolute (uncheck = relative)"), dlg);
        UiPort::NiceFont(absCheckbox);
        grid->addWidget(absCheckbox, row, 1);
        row++;

        posLabel = new QLabel(QObject::tr("Position (var/number):"), dlg);
        posTextbox = new QLineEdit(dlg);
        UiPort::NiceFont(posTextbox);
        grid->addWidget(posLabel, row, 0);
        grid->addWidget(posTextbox, row, 1);
        row++;

        spdLabel = new QLabel(QObject::tr("Speed (var/number):"), dlg);
        spdTextbox = new QLineEdit(dlg);
        UiPort::NiceFont(spdTextbox);
        grid->addWidget(spdLabel, row, 0);
        grid->addWidget(spdTextbox, row, 1);
        row++;

        accLabel = new QLabel(QObject::tr("Acceleration (var/number):"), dlg);
        accTextbox = new QLineEdit(dlg);
        UiPort::NiceFont(accTextbox);
        grid->addWidget(accLabel, row, 0);
        grid->addWidget(accTextbox, row, 1);
        row++;

        decLabel = new QLabel(QObject::tr("Deceleration (var/number):"), dlg);
        decTextbox = new QLineEdit(dlg);
        UiPort::NiceFont(decTextbox);
        grid->addWidget(decLabel, row, 0);
        grid->addWidget(decTextbox, row, 1);
        row++;
    } else if(*which == ELEM_SERVO_JOG) {
        spdLabel = new QLabel(QObject::tr("Speed (+fwd/-rev):"), dlg);
        spdTextbox = new QLineEdit(dlg);
        UiPort::NiceFont(spdTextbox);
        grid->addWidget(spdLabel, row, 0);
        grid->addWidget(spdTextbox, row, 1);
        row++;

        accLabel = new QLabel(QObject::tr("Acceleration (var/number):"), dlg);
        accTextbox = new QLineEdit(dlg);
        UiPort::NiceFont(accTextbox);
        grid->addWidget(accLabel, row, 0);
        grid->addWidget(accTextbox, row, 1);
        row++;

        decLabel = new QLabel(QObject::tr("Deceleration (var/number):"), dlg);
        decTextbox = new QLineEdit(dlg);
        UiPort::NiceFont(decTextbox);
        grid->addWidget(decLabel, row, 0);
        grid->addWidget(decTextbox, row, 1);
        row++;
    } else if(*which == ELEM_SERVO_ENABLE) {
        absCheckbox = new QCheckBox(QObject::tr("Enable (uncheck = disable)"), dlg);
        UiPort::NiceFont(absCheckbox);
        grid->addWidget(absCheckbox, row, 1);
        row++;
    }

    grid->addWidget(ButtonBox, row, 0, 1, 2);
    grid->setSpacing(3);
    // 四个 (var/number) 框都是变量槽：确定时先去编辑器查符号表，未声明就拦住
    // 让用户改名或就地补声明（与 simple dialog 那批同一道闸、同一张表）。
    // 类型提示 NUM：位置/速度/加减速在产码里都是字变量槽。
    QObject::connect(ButtonBox, &QDialogButtonBox::accepted, dlg, [=] {
        QStringList probe;
        for(QLineEdit* tb : { posTextbox, spdTextbox, accTextbox, decTextbox })
            if(tb != nullptr) probe << tb->text().trimmed();
        if(!EditorServices::CheckOperandNames(probe, LD_OPER_HINT_NUM)) return;
        dlg->accept();
    });
    QObject::connect(ButtonBox, SIGNAL(rejected()), dlg, SLOT(reject()));

    // load current values
    nameTextbox->setText(l->d.servo.name);
    axisTextbox->setText(l->d.servo.axis);
    if(absCheckbox) absCheckbox->setChecked(strcmp(l->d.servo.abs, "0") != 0);
    if(posTextbox) posTextbox->setText(l->d.servo.position);
    if(spdTextbox) spdTextbox->setText(l->d.servo.speed);
    if(accTextbox) accTextbox->setText(l->d.servo.acc);
    if(decTextbox) decTextbox->setText(l->d.servo.dec);
    axisTextbox->setFocus();

    UiPort::FitDialog(dlg, 400);
    if(Dialogs::Exec(dlg) == QDialog::Accepted) {
        QByteArray axis = axisTextbox->text().toUtf8();
        if(!IntUtil::IsNumber(axis.data()) ||
            strcmp(axis.data(), "0") < 0 || strcmp(axis.data(), "7") > 0)
        {
            LdUtil::Error(Lang::Tr("Axis must be a number between 0 and 7."));
        } else {
            CopyBack(l->d.servo.name, sizeof(l->d.servo.name),
                     nameTextbox->text().toUtf8().constData());
            strcpy(l->d.servo.axis, axis.constData());
            if(absCheckbox) {
                strcpy(l->d.servo.abs, absCheckbox->isChecked() ? "1" : "0");
            }
            if(posTextbox) {
                CopyBack(l->d.servo.position, sizeof(l->d.servo.position),
                         posTextbox->text().toUtf8().constData());
            }
            if(spdTextbox) {
                CopyBack(l->d.servo.speed, sizeof(l->d.servo.speed),
                         spdTextbox->text().toUtf8().constData());
            }
            if(accTextbox) {
                CopyBack(l->d.servo.acc, sizeof(l->d.servo.acc),
                         accTextbox->text().toUtf8().constData());
            }
            if(decTextbox) {
                CopyBack(l->d.servo.dec, sizeof(l->d.servo.dec),
                         decTextbox->text().toUtf8().constData());
            }
            RetVal = TRUEQ;
        }
    }

    delete grid;
    delete dlg;
    EditorServices::ProgramChanged();
    EditorServices::NotifyOperandsCommitted();   // 值已写回：让宿主立刻重算一次红线
    return RetVal;
}

//-----------------------------------------------------------------------------
// ST_CALL 配置对话框：从编辑器注入的 POU 目录（GetStCallCatalog）中选择
// FUNCTION_BLOCK/FUNCTION，填 FB 实例名，并把形参映射到梯形图变量。
// 留空的映射不生成拷贝代码（FB 输出保持实例原值）。FUNCTION 的返回值形参
// 即 POU 名（标 RET），实例名固定自动前缀不可填。校验失败弹提示且不写回。
// 元件上记录的 POU 若已从 ST 源删除，则目录中找不到 → 默认选中第 0 项，
// 需重新映射形参。
//-----------------------------------------------------------------------------
BOOL Dialogs::ShowStCallDialog(ElemLeaf *l)
{
    // 只列**能作为 POU 调用**的条目：目录里还有"有专属梯形图元件、运行时没有
    // 同名 POU"的条目（ADD/MOVE/CONV/RE/FE…，callable == false）。它们进这个
    // 下拉只会让用户选到一个链接期"查无此 POU"的名字 —— 插入入口在工具箱，
    // 不该在这里再出现一次。
    QList<StCallPouInfo> catalog;
    for(const StCallPouInfo& e : EditorServices::GetStCallCatalog())
        if(e.callable) catalog << e;
    if(catalog.isEmpty()) {
        UiPort::MessageBoxQ(QObject::tr("无可调用的 POU：请先在 ST 编辑器中定义并保存 "
            "FUNCTION_BLOCK / FUNCTION，再配置 ST_CALL。"),
            QObject::tr("ST_CALL"), MB_OKQ, MB_ICONWARNINGQ);
        return FALSEQ;
    }

    // 解析已有映射 "f=a,f=a"
    QMap<QString, QString> existing;
    {
        QString m = QString::fromUtf8(l->d.stCall.mapping);
        for(const QString& pair : m.split(',', Qt::SkipEmptyParts)) {
            int eq = pair.indexOf('=');
            if(eq > 0)
                existing.insert(pair.left(eq).trimmed(), pair.mid(eq + 1).trimmed());
        }
    }

    BOOL RetVal = FALSEQ;

    QDialog *dlg = UiPort::CreateWindowClient(QObject::tr("ST_CALL（调用功能块/函数）"),
        100, 100, 460, 200, nullptr);
    dlg->setWindowTitle(QObject::tr("ST_CALL（调用功能块/函数）"));
    QGridLayout *grid = new QGridLayout(dlg);
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(dlg);
    UiPort::NiceFont(dlg);

    QLabel *pouLabel = new QLabel(QObject::tr("POU:"), dlg);
    QComboBox *pouCombo = new QComboBox(dlg);
    UiPort::NiceFont(pouCombo);
    for(int i = 0; i < catalog.count(); i++) {
        pouCombo->addItem(catalog[i].isFunctionBlock
            ? QObject::tr("[FB] %1").arg(catalog[i].name)
            : QObject::tr("[FN] %1").arg(catalog[i].name));
    }
    grid->addWidget(pouLabel, 0, 0);
    grid->addWidget(pouCombo, 0, 1);

    QLabel *instLabel = new QLabel(QObject::tr("实例名 (FB):"), dlg);
    QLineEdit *instTextbox = new QLineEdit(dlg);
    UiPort::NiceFont(instTextbox);
    instTextbox->setValidator(new QRegularExpressionValidator(
        QRegularExpression("[A-Za-z_][A-Za-z0-9_]*"), dlg));
    grid->addWidget(instLabel, 1, 0);
    grid->addWidget(instTextbox, 1, 1);

    std::vector<QLabel*> formalLabels;
    std::vector<QLineEdit*> actualBoxes;
    std::vector<QString> formalNames;
    // 哪些行是**必填**输入（函数的 VAR_INPUT）：做了接线但漏填实参会静默少传一个
    // 操作数（映射里没有这一对），输入缺省"Isolated"那种错误在订阅下面跑不起来还
    // 查不着原因。FB 的输入可以留空（未连接 = 实例原值/默认值，IEC 语义），
    // 输出留空 = 不写回目标。所以这里只对函数输入立闸。
    std::vector<bool> requiredInputs;
    int row = 2;

    // 选中 POU 变化 → 重建形参映射行（已填的映射按形参名带过去）
    auto rebuildRows = [&]() {
        for(QLabel* w : formalLabels) w->deleteLater();
        for(QLineEdit* w : actualBoxes) w->deleteLater();
        formalLabels.clear();
        actualBoxes.clear();
        formalNames.clear();
        requiredInputs.clear();

        const StCallPouInfo& pou = catalog[pouCombo->currentIndex()];
        row = 2;
        auto addRow = [&](const QString& formal, const QString& tag,
                          bool required) {
            QLabel *lb = new QLabel(QObject::tr("%1 (%2):").arg(formal, tag), dlg);
            UiPort::NiceFont(lb);
            QLineEdit *tb = new QLineEdit(dlg);
            UiPort::NiceFont(tb);
            tb->setValidator(new QRegularExpressionValidator(
                // 变量名，或**时长字面量**（T#2s / TIME#200ms）——后者由编译器物化
                // 进暂存槽再交给链接器（StLink 的实参必须是标识符，见 intcode.cpp
                // 的 StCallMapping）
                QRegularExpression("[A-Za-z_][A-Za-z0-9_]*|[Tt]([Ii][Mm][Ee])?#[-+0-9A-Za-z_.]*"),
                dlg));
            tb->setToolTip(QObject::tr("变量名，或时长字面量（如 T#2s / T#200ms）"));
            tb->setMinimumWidth(180);
            tb->setText(existing.value(formal));
            grid->addWidget(lb, row, 0);
            grid->addWidget(tb, row, 1);
            formalLabels.push_back(lb);
            actualBoxes.push_back(tb);
            formalNames.push_back(formal);
            requiredInputs.push_back(required);
            row++;
        };
        if(pou.isFunctionBlock) {
            for(const QString& f : pou.inputs) addRow(f, "IN", false);
            for(const QString& f : pou.inOuts) addRow(f, "IN_OUT", false);
            for(const QString& f : pou.outputs) addRow(f, "OUT", false);
            instTextbox->setEnabled(true);
        } else {
            // 函数：每个 VAR_INPUT 都是必填实参（函数没有"不喂"的线圈可用 ——
            // 未命名/漏填会让这次调用悄悄少传一个操作数）
            for(const QString& f : pou.inputs) addRow(f, "IN", true);
            addRow(pou.outputs.isEmpty() ? pou.name : pou.outputs.first(),
                   "RET", false);
            instTextbox->setEnabled(false);
            instTextbox->setPlaceholderText(QObject::tr("(自动)"));
        }
        // 按钮必须跟着形参行数往下走：原来只在首次建行时摆一次，换成形参更多的
        // POU 之后按钮就被形参行压住（看着像"按钮挤成一条"）
        grid->removeWidget(ButtonBox);
        grid->addWidget(ButtonBox, row, 0, 1, 2);
        row++;
        UiPort::FitDialog(dlg, 460);
    };

    // 初始选中元件已配置的 POU（找不到则第 0 项）
    int cur = 0;
    for(int i = 0; i < catalog.count(); i++) {
        if(catalog[i].name == QString::fromUtf8(l->d.stCall.pou)) { cur = i; break; }
    }
    pouCombo->setCurrentIndex(cur);
    instTextbox->setText(l->d.stCall.instance);
    rebuildRows();

    QObject::connect(pouCombo,
        static_cast<void(QComboBox::*)(int)>(&QComboBox::currentIndexChanged),
        dlg, [&](int) { rebuildRows(); });
    grid->setSpacing(3);
    // 实参映射的每个框都是梯形图侧的变量槽（preset=X0_4,done=Y0_3 那种）：
    // 提交前去编辑器查符号表。实例名不查 —— FB 实例存的是 LDmicro 自己的
    // <实例>_<成员> 槽（运行期"读即建 0"），工程符号表里从来不会有它，
    // 拦下来只会误报。
    QObject::connect(ButtonBox, &QDialogButtonBox::accepted, dlg, [&] {
        // 函数的必填输入（requiredInputs）留空一律拦住：漏一个实参的调用照样
        // 能编译过，只是被调函数收到 0/默认值 —— CODESYS 也是这个口径
        for(size_t i = 0; i < actualBoxes.size(); i++) {
            if(i >= requiredInputs.size() || !requiredInputs[i]) continue;
            if(actualBoxes[i]->text().trimmed().isEmpty()) {
                UiPort::MessageBoxQ(
                    QObject::tr("函数的输入形参 \"%1\" 必须填写实参（留空 = 未连接）。")
                        .arg(formalNames[i]),
                    QObject::tr("ST_CALL"), MB_OKQ, MB_ICONWARNINGQ);
                actualBoxes[i]->setFocus();
                return;
            }
        }
        QStringList probe;
        // 时长字面量（T#2s）不是标识符，宿主那道的 WorthChecking 本来就不查它
        // （与 FbdCompiler 严格模式的放行同口径）—— 这里不必另立判据。
        for(QLineEdit* tb : actualBoxes)
            if(tb != nullptr) probe << tb->text().trimmed();
        if(!EditorServices::CheckOperandNames(probe)) return;
        dlg->accept();
    });
    QObject::connect(ButtonBox, SIGNAL(rejected()), dlg, SLOT(reject()));

    UiPort::FitDialog(dlg, 460);
    if(Dialogs::Exec(dlg) == QDialog::Accepted) {
        const StCallPouInfo& pou = catalog[pouCombo->currentIndex()];
        QByteArray pouName = pou.name.toUtf8();
        QByteArray inst = instTextbox->text().trimmed().toUtf8();
        QString mapping;
        for(size_t i = 0; i < formalNames.size(); i++) {
            QString a = actualBoxes[i]->text().trimmed();
            if(a.isEmpty()) continue;
            if(!mapping.isEmpty()) mapping += ',';
            mapping += formalNames[i] + '=' + a;
        }
        if(pouName.size() >= MAX_NAME_LEN || inst.size() >= MAX_NAME_LEN ||
           mapping.size() >= ST_CALL_MAPPING_LEN) {
            UiPort::MessageBoxQ(QObject::tr("ST_CALL 配置过长（POU/实例名 < 128，映射总长 < 512 字节）。"),
                QObject::tr("ST_CALL"), MB_OKQ, MB_ICONWARNINGQ);
        } else if(pou.isFunctionBlock && inst.isEmpty()) {
            UiPort::MessageBoxQ(QObject::tr("FUNCTION_BLOCK 调用必须填写实例名（同一实例名 = 同一状态）。"),
                QObject::tr("ST_CALL"), MB_OKQ, MB_ICONWARNINGQ);
        } else {
            strcpy(l->d.stCall.pou, pouName.constData());
            strcpy(l->d.stCall.instance, inst.constData());
            strcpy(l->d.stCall.mapping, mapping.toUtf8().constData());
            RetVal = TRUEQ;
        }
    }

    delete grid;
    delete dlg;
    EditorServices::ProgramChanged();
    EditorServices::NotifyOperandsCommitted();   // 值已写回：让宿主立刻重算一次红线
    return RetVal;
}

//-----------------------------------------------------------------------------
// 输出连接引脚选择（CODESYS: Set Output Connection / Ctrl+W）：把调用盒的哪个
// BOOL 输出引脚当作本级梯级的能量去向。列表由调用方（Circuit::SetStCallOutputConn）
// 按 POU 目录的 BOOL 输出引脚生成，第 0 项固定是"默认"，所以回传的是列表下标。
// 判据（哪些引脚可选、选了之后产码怎么变）不在这里，见 ldmicro.h 的
// StCallOutConn* 与 intcode.cpp 的 ELEM_ST_CALL。
//-----------------------------------------------------------------------------
BOOL Dialogs::ShowStCallOutPinDialog(const QStringList &pins, int cur, int *out)
{
    if(pins.isEmpty() || out == nullptr) return FALSEQ;

    BOOL RetVal = FALSEQ;
    QDialog *dlg = UiPort::CreateWindowClient(
        QObject::tr("设置输出连接"), 100, 100, 420, 120, nullptr);
    dlg->setWindowTitle(QObject::tr("设置输出连接 (Ctrl+W)"));
    QGridLayout *grid = new QGridLayout(dlg);
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(dlg);
    UiPort::NiceFont(dlg);

    QLabel *lb = new QLabel(QObject::tr("输出连接引脚:"), dlg);
    QComboBox *combo = new QComboBox(dlg);
    UiPort::NiceFont(combo);
    for(const QString &p : pins)
        combo->addItem(p);
    combo->setCurrentIndex(qBound(0, cur, static_cast<int>(pins.size()) - 1));
    combo->setMinimumWidth(260);
    combo->setToolTip(QObject::tr("该引脚的值就是本级梯级交给后级的能量。"
                                  "只列 BOOL 输出引脚 —— 非 BOOL 引脚没有位语义。"));
    grid->addWidget(lb, 0, 0);
    grid->addWidget(combo, 0, 1);
    // 说明摆在下面：列表中第一项是"默认"，用户得知道选它等于恢复原行为
    QLabel *hint = new QLabel(
        QObject::tr("默认 = 能量原样传给后级（老行为）；选了引脚则本级输出取该引脚的值。"),
        dlg);
    UiPort::NiceFont(hint);
    hint->setWordWrap(true);
    grid->addWidget(hint, 1, 0, 1, 2);
    grid->addWidget(ButtonBox, 2, 0, 1, 2);

    QObject::connect(ButtonBox, &QDialogButtonBox::accepted, dlg, &QDialog::accept);
    QObject::connect(ButtonBox, &QDialogButtonBox::rejected, dlg, &QDialog::reject);

    UiPort::FitDialog(dlg, 420);
    if(Dialogs::Exec(dlg) == QDialog::Accepted) {
        *out = combo->currentIndex();
        RetVal = TRUEQ;
    }

    delete grid;
    delete dlg;
    return RetVal;
}

//-----------------------------------------------------------------------------
// 类型转换框（CODESYS 的 ConversionBox）：框体标题 <SRC>_TO_<DST> 由两个下拉定，
// 引脚 EN/IN 与 ENO/OUT 的操作数由下面两个输入框填。
// EN/ENO 的有无不在这里选 —— 插入时按 IsInsertWithoutEn 定死（与 MOVE 同口径）。
// 类型名写回一律用 LdConvTypes() 里的大写拼法；传进来的名字可能大小写不同，
// 先查表归一再选下拉项。组合是否真的能转（宽度/符号/字符串）不在这里判，
// 由编译期（intcode.cpp 的 ELEM_CONV）报错 —— 对话框只管把选择存下来。
//-----------------------------------------------------------------------------
void Dialogs::ShowConvDialog(char *src, char *dst, char *in, char *out)
{
    if(src == nullptr || dst == nullptr || in == nullptr || out == nullptr) return;

    BOOL RetVal = FALSEQ;
    QDialog *dlg = UiPort::CreateWindowClient(
        QObject::tr("类型转换"), 100, 100, 460, 170, nullptr);
    QGridLayout *grid = new QGridLayout(dlg);
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(dlg);
    UiPort::NiceFont(dlg);

    int typeCount = 0;
    const LdConvType *types = LdConvTypes(&typeCount);

    QComboBox *srcCombo = new QComboBox(dlg);
    QComboBox *dstCombo = new QComboBox(dlg);
    UiPort::NiceFont(srcCombo);
    UiPort::NiceFont(dstCombo);
    for(int i = 0; i < typeCount; i++) {
        srcCombo->addItem(types[i].name);
        dstCombo->addItem(types[i].name);
    }
    // 表内下标：查不到（空/手改坏的旧工程）时落回插入默认 BOOL_TO_INT
    auto typeIndex = [&](const char *name, int fallback) {
        const LdConvType *t = LdConvTypeOf(name);
        return t == nullptr ? fallback : int(t - types);
    };
    srcCombo->setCurrentIndex(typeIndex(src, 0));
    dstCombo->setCurrentIndex(typeIndex(dst, 2));

    QLineEdit *inTextbox = new QLineEdit(QString::fromUtf8(in), dlg);
    QLineEdit *outTextbox = new QLineEdit(QString::fromUtf8(out), dlg);
    UiPort::NiceFont(inTextbox);
    UiPort::NiceFont(outTextbox);
    EditorServices::AttachOperandCompleter(inTextbox);
    EditorServices::AttachOperandCompleter(outTextbox);

    grid->addWidget(new QLabel(QObject::tr("源类型:"), dlg), 0, 0);
    grid->addWidget(srcCombo, 0, 1);
    grid->addWidget(new QLabel(QObject::tr("目标类型:"), dlg), 1, 0);
    grid->addWidget(dstCombo, 1, 1);
    grid->addWidget(new QLabel(QObject::tr("输入 IN:"), dlg), 2, 0);
    grid->addWidget(inTextbox, 2, 1);
    grid->addWidget(new QLabel(QObject::tr("输出 OUT:"), dlg), 3, 0);
    grid->addWidget(outTextbox, 3, 1);
    QLabel *hint = new QLabel(
        QObject::tr("操作数可留空，编译时未填会报错。标题随类型自动变为 <源>_TO_<目标>。"),
        dlg);
    UiPort::NiceFont(hint);
    hint->setWordWrap(true);
    grid->addWidget(hint, 4, 0, 1, 2);
    grid->addWidget(ButtonBox, 5, 0, 1, 2);

    QObject::connect(ButtonBox, &QDialogButtonBox::accepted, dlg, &QDialog::accept);
    QObject::connect(ButtonBox, &QDialogButtonBox::rejected, dlg, &QDialog::reject);

    UiPort::FitDialog(dlg, 460);
    if(Dialogs::Exec(dlg) == QDialog::Accepted) {
        // 只写回类型与操作数；noEN 不归这里管
        CopyBack(src, MAX_NAME_LEN, types[srcCombo->currentIndex()].name);
        CopyBack(dst, MAX_NAME_LEN, types[dstCombo->currentIndex()].name);
        CopyBack(in, MAX_NAME_LEN, inTextbox->text().trimmed().toUtf8().constData());
        CopyBack(out, MAX_NAME_LEN, outTextbox->text().trimmed().toUtf8().constData());
        RetVal = TRUEQ;
    }

    delete grid;
    delete dlg;
    return;
}
