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
// Dialog for setting the properties of a set of contacts: negated or not,
// plus the name
// Jonathan Westhues, Oct 2004
//-----------------------------------------------------------------------------
#include <linuxUI.h>
#include <stdio.h>
//#include <commctrl.h>

#include "ldmicro.h"
#include "maincontrols.h"

static QDialog* ContactsDialog;

static QRadioButton* NegatedCheckbox;
static QRadioButton* RisingCheckbox;
static QRadioButton* FallingCheckbox;
static QRadioButton* NormalCheckbox;
static QRadioButton* SourceInternalRelayRadio;
static QRadioButton* SourceInputPinRadio;
static QRadioButton* SourceOutputPinRadio;
static QRadioButton* SourceVariableBitRadio;
static QRadioButton* SourceTimerPinRadio;
static QRadioButton* SourceCounterPinRadio;
static QLineEdit*    NameTextbox;
static QLineEdit*    DescTextbox;
static QGridLayout* ContactsGrid;
char* tmpname;
BOOL* tmpnegated;

// 按 Source 单选把文本框拼成**即将写回元件的完整操作数名**（与 accept 分支
// 里那段逐字一致：同一套前缀、同一套截断宽度）。描述回填和提交前的符号校验
// 都用它，两处判据不能各写一份。
static void ComposeInto(char *name2)
{
    // 目标字段是 MAX_NAME_LEN 宽的（ElemLeaf::d.contact.name），这里以前一律
    // strncpy(...,16)/(...,20)：比字段窄得多，于是"拖一个长名字变量进画布、再双击
    // 这个触点确认"就把触点悄悄重绑到另一个名字上。上限跟着字段走，超长由
    // LdUtil::CopyBack 报可见诊断，不再静默截断。
    const QByteArray u = NameTextbox->text().toUtf8();
    const char *src = u.constData();
    name2[0] = '\0';
    if(SourceInternalRelayRadio->isChecked() || SourceInputPinRadio->isChecked() ||
       SourceOutputPinRadio->isChecked() || SourceTimerPinRadio->isChecked() ||
       SourceCounterPinRadio->isChecked()) {
        name2[0] = SourceInternalRelayRadio->isChecked() ? 'R' :
                   SourceInputPinRadio->isChecked()     ? 'X' :
                   SourceOutputPinRadio->isChecked()    ? 'Y' :
                   SourceTimerPinRadio->isChecked()     ? 'T' : 'C';
        LdUtil::CopyBack(name2 + 1, static_cast<size_t>(MAX_NAME_LEN - 1), src);
    } else {
        LdUtil::CopyBack(name2, static_cast<size_t>(MAX_NAME_LEN), src);
    }
}

// 这一支落在工程变量空间吗？只有 "Variable bit" 是 —— R/X/Y/T/C 前缀那几支是
// 梯形图自己的位单元（输入/输出引脚、内部继电器、定时器/计数器位），codegen
// 直接当槽用、运行期"读即建 0"，工程符号表里永远不会有它们。按 §27.9 的口径
// 放行：判不了/不该判的别误报，误报比漏报烦人。
static bool IsProjectVariableSource()
{
    return !(SourceInternalRelayRadio->isChecked() ||
             SourceInputPinRadio->isChecked() ||
             SourceOutputPinRadio->isChecked() ||
             SourceTimerPinRadio->isChecked() ||
             SourceCounterPinRadio->isChecked());
}

static void NameChanged(){
    char name2[MAX_NAME_LEN];
    ComposeInto(name2);
    DescTextbox->setText(EditorServices::GetDescription(name2));
}
static void MakeControls(void)
{
    QGroupBox* grouper = new QGroupBox(QObject::tr("Source"));
    QGroupBox* grouperType = new QGroupBox(QObject::tr("Type"));
    QGroupBox* nameGrouper = new QGroupBox(QObject::tr("Name"));
    QGridLayout *SourceGrid = new QGridLayout();
    QGridLayout *TypeGrid = new QGridLayout();
    QGridLayout *NameGrid = new QGridLayout();
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(ContactsDialog);
    UiPort::NiceFont(ContactsDialog);

    ContactsGrid->setSpacing(3);
    SourceGrid->setSpacing(3);

    SourceInternalRelayRadio = new QRadioButton(QObject::tr("Internal Relay"),
        ContactsDialog);
    SourceInputPinRadio = new QRadioButton(QObject::tr("Input pin"),
        ContactsDialog);
    SourceOutputPinRadio = new QRadioButton(QObject::tr("Output pin"),
        ContactsDialog);
    SourceVariableBitRadio = new QRadioButton(QObject::tr("Variable bit"),
        ContactsDialog);
    SourceTimerPinRadio = new QRadioButton(QObject::tr("Timer pin"),
        ContactsDialog);
    SourceCounterPinRadio = new QRadioButton(QObject::tr("Counter pin"),
        ContactsDialog);
    SourceGrid->addWidget(SourceInternalRelayRadio,0,0);
    SourceGrid->addWidget(SourceInputPinRadio,1,0);
    SourceGrid->addWidget(SourceOutputPinRadio,2,0);
    SourceGrid->addWidget(SourceVariableBitRadio,0,1);
    SourceGrid->addWidget(SourceTimerPinRadio,1,1);
    SourceGrid->addWidget(SourceCounterPinRadio,2,1);
    /*SourceGrid->addItem(
        new QSpacerItem(SetOnlyRadio->width(),
            SetOnlyRadio->height()), 2, 0);*/
    QLabel* textLabel = new QLabel(QObject::tr("Name:"));
    QLabel* descLabel = new QLabel(QObject::tr("Description:"));
    NameTextbox = new QLineEdit();
    DescTextbox = new QLineEdit();
    NegatedCheckbox = new QRadioButton(QObject::tr("|/| Negated"), ContactsDialog);
    RisingCheckbox = new QRadioButton(QObject::tr("|P| Rising"), ContactsDialog);
    FallingCheckbox = new QRadioButton(QObject::tr("|N| Falling"), ContactsDialog);
    NormalCheckbox = new QRadioButton(QObject::tr("| | Normal"), ContactsDialog);
    UiPort::FixedFont(NameTextbox);
    NameTextbox->setMinimumWidth(160);   // 固定宽度会在窄对话框里被压成一条缝
    // 操作数自动补全（候选词由编辑器经钩子给，见 EditorServices::OperandWords）
    EditorServices::AttachOperandCompleter(NameTextbox);
    NameGrid->addWidget(textLabel,0,0);
    NameGrid->addWidget(NameTextbox,0,1,1,5);
    UiPort::FixedFont(DescTextbox);
    DescTextbox->setMinimumWidth(160);
    NameGrid->addWidget(descLabel,1,0);
    NameGrid->addWidget(DescTextbox,1,1,1,5);
    TypeGrid->addWidget(NormalCheckbox, 0,0);
    TypeGrid->addWidget(NegatedCheckbox, 0,1);
    TypeGrid->addWidget(RisingCheckbox, 1,0);
    TypeGrid->addWidget(FallingCheckbox, 1,1);
    grouperType->setLayout(TypeGrid);
    grouper->setLayout(SourceGrid);
    nameGrouper->setLayout(NameGrid);
    ContactsGrid->addWidget(grouper,0,0,4,1);
    ContactsGrid->addWidget(nameGrouper,0,1,1,1);
    ContactsGrid->addWidget(grouperType,1,1,3,1);
    ContactsGrid->addWidget(ButtonBox,0,2);
    QObject::connect(ButtonBox,
        SIGNAL(rejected()),
        ContactsDialog,
        SLOT(reject()));
    // 提交前的符号校验（跨 DLL 钩子见 simpledialog.cpp 文件头）：拼错的名字过去
    // 被静默收下，红线要等编辑器的 IR 防抖才出，也没有就地声明的入口。
    // 拦住时不关窗，光标回到名字框让用户改名。
    QObject::connect(ButtonBox, &QDialogButtonBox::accepted, ContactsDialog, [=] {
        if(IsProjectVariableSource()) {
            char name2[MAX_NAME_LEN] = {};
            ComposeInto(name2);
            if(!EditorServices::CheckOperandNames(
                   { QString::fromUtf8(name2) })) {
                NameTextbox->setFocus();
                NameTextbox->selectAll();
                return;
            }
        }
        ContactsDialog->accept();
    });
    QObject::connect(NameTextbox, &QLineEdit::textChanged, ContactsDialog, [&](const QString& text){
        Q_UNUSED(text)
        NameChanged();
    });
    QObject::connect(SourceInternalRelayRadio, &QRadioButton::clicked, ContactsDialog,[&](){
        NameChanged();
    });
    QObject::connect(SourceInputPinRadio, &QRadioButton::clicked, ContactsDialog,[&](){
        NameChanged();
    });
    QObject::connect(SourceOutputPinRadio, &QRadioButton::clicked, ContactsDialog,[&](){
        NameChanged();
    });
    QObject::connect(SourceVariableBitRadio, &QRadioButton::clicked, ContactsDialog,[&](){
        NameChanged();
    });
    QObject::connect(SourceTimerPinRadio, &QRadioButton::clicked, ContactsDialog,[&](){
        NameChanged();
    });
    QObject::connect(SourceCounterPinRadio, &QRadioButton::clicked, ContactsDialog,[&](){
        NameChanged();
    });
}

static inline void DestroyWindow (){
    delete NegatedCheckbox;
    delete RisingCheckbox;
    delete FallingCheckbox;
    delete SourceInternalRelayRadio;
    delete SourceInputPinRadio;
    delete SourceOutputPinRadio;
    delete NameTextbox;
    delete DescTextbox;
    delete SourceVariableBitRadio;
    delete ContactsDialog;
    ContactsDialog = nullptr;
    EditorServices::ProgramChanged();
    // 名字已写回元件：叫宿主**同步**重算一次未声明红线（编辑即判），不等 IR 防抖
    EditorServices::NotifyOperandsCommitted();
}

void Dialogs::ShowContactsDialog(BOOL *negated, BOOL *rising,BOOL *falling,char *name)
{
    ContactsDialog = UiPort::CreateWindowClient(QObject::tr("Contacts"),
        100, 100, 359, 115, nullptr);
    ContactsGrid = new QGridLayout(ContactsDialog);
    ContactsDialog->setWindowTitle(QObject::tr("Contacts"));
    // CoilDialog->setFixedSize(359,115);
    MakeControls();
    // 输入掩码允许 IEC 直接地址（%IX0.0/%MW8_000），与 CODESYS 一致；语义合法性
    // 仍由 codegen 的 CheckOperandText/GetNameAndBit 判定。旧的 [a-zA-Z0-9_]+[.0-9]*
    // 把 '%' 排除在外，用户根本打不进直接地址。
    NameTextbox->setValidator(
        new QRegularExpressionValidator(QRegularExpression(kOperandNamePattern)));
    NameTextbox->setFocus();

    if(name[0] == 'R') {
        SourceInternalRelayRadio->setChecked(TRUEQ);
        NameTextbox->setText(name + 1);
    } else if (name[0] == 'Y'){
        SourceOutputPinRadio->setChecked(TRUEQ);
        NameTextbox->setText(name + 1);
    }else if (name[0] == 'X'){
        SourceInputPinRadio->setChecked(TRUEQ);
        NameTextbox->setText(name + 1);
    } else if (name[0] == 'T'){
        SourceTimerPinRadio->setChecked(TRUEQ);
        NameTextbox->setText(name + 1);
    } else if (name[0] == 'C'){
        SourceCounterPinRadio->setChecked(TRUEQ);
        NameTextbox->setText(name + 1);
    }
    else
    {
        SourceVariableBitRadio->setChecked(TRUEQ);
        NameTextbox->setText(name);
    }
    DescTextbox->setText(EditorServices::GetDescription(name));
    if(*negated) {
        NegatedCheckbox->setChecked(TRUEQ);
    }
    else if(*rising) {
        RisingCheckbox->setChecked(TRUEQ);
    }else if(*falling) {
        FallingCheckbox->setChecked(TRUEQ);
    }
    else{
        // 常开（Normal）才是这一分支要选中的态；原版 setChecked(FALSEQ) 使
        // "Normal" 永远画不上选中圈，看起来像四个态都没选。
        NormalCheckbox->setChecked(TRUEQ);
    }
    UiPort::FitDialog(ContactsDialog, 480);
    int ret = Dialogs::Exec(ContactsDialog);
    switch(ret)
    {
        case QDialog::Accepted:
        {
            // 与校验那步共用 ComposeInto：拼法只有一份，不会出现"校验过了、
            // 写回时又拼成另一个名字"的分裂
            ComposeInto(name);
            EditorServices::AddDescription(name,const_cast<char *>(DescTextbox->text().toStdString().c_str()));
            if(NegatedCheckbox->isChecked()) {
                *negated = TRUEQ;
                *rising = FALSEQ;
                *falling = FALSEQ;
            }
            if(RisingCheckbox->isChecked()) {
                *negated = FALSEQ;
                *rising = TRUEQ;
                *falling = FALSEQ;
            }
            if(FallingCheckbox->isChecked()) {
                *negated = FALSEQ;
                *rising = FALSEQ;
                *falling = TRUEQ;
            }
            if(NormalCheckbox->isChecked()) {
                *negated = FALSEQ;
                *rising = FALSEQ;
                *falling = FALSEQ;
            }
        }
        break;
        case QDialog::Rejected:
        break;
    }
    DestroyWindow();
}
