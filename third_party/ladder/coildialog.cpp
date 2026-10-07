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
// Dialog for setting the properties of a relay coils: negated or not,
// plus the name, plus set-only or reset-only
// Jonathan Westhues, Oct 2004
//-----------------------------------------------------------------------------
#include <linuxUI.h>
#include <stdio.h>
#include "ldmicro.h"
#include "maincontrols.h"
// 按 Source 单选拼出**即将写回元件的完整操作数名**（与 accept 分支同一套前缀、
// 同一套截断宽度）：描述回填与提交前的符号校验共用一份拼法，不会两边不一致。
// 目标字段是 ElemLeaf::d.coil.name（MAX_NAME_LEN 宽），按调用处的 16/20 截断。
static void ComposeInto(QRadioButton* SourceInternalRelayRadio,
                        QRadioButton* SourceMcuPinRadio,
                        QLineEdit* NameTextbox, char *name2)
{
    // 同 contactsdialog：上限跟字段（MAX_NAME_LEN）走，超长报诊断，不静默截断。
    const QByteArray u = NameTextbox->text().toUtf8();
    const char *src = u.constData();
    name2[0] = '\0';
    if(SourceInternalRelayRadio->isChecked()){
        name2[0] = 'R';
        LdUtil::CopyBack(name2 + 1, static_cast<size_t>(MAX_NAME_LEN - 1), src);
    } else if(SourceMcuPinRadio->isChecked()){
        name2[0] = 'Y';
        LdUtil::CopyBack(name2 + 1, static_cast<size_t>(MAX_NAME_LEN - 1), src);
    } else {
        LdUtil::CopyBack(name2, static_cast<size_t>(MAX_NAME_LEN), src);
    }
}

// 只有 "Variable bit" 那一支落在工程变量空间；R（内部继电器）/Y（MCU 输出引脚）
// 是梯形图自己的位单元，工程符号表里永远没有它们 —— 按 §27.9 的口径放行。
static bool IsProjectVariableSource(QRadioButton* SourceInternalRelayRadio,
                                    QRadioButton* SourceMcuPinRadio)
{
    return !(SourceInternalRelayRadio->isChecked() ||
             SourceMcuPinRadio->isChecked());
}

static void NameChanged(QRadioButton* SourceInternalRelayRadio,
                        QRadioButton* SourceMcuPinRadio,
                        QLineEdit* NameTextbox,
                        QLineEdit* DescTextbox){
    char name2[MAX_NAME_LEN];
    ComposeInto(SourceInternalRelayRadio, SourceMcuPinRadio, NameTextbox, name2);
    DescTextbox->setText(EditorServices::GetDescription(name2));
}
void Dialogs::ShowCoilDialog(BOOL *negated, BOOL *setOnly, BOOL *resetOnly,
                             BOOL *rising, BOOL *falling, char *name)
{
    QDialog* CoilDialog;
    QRadioButton* SourceInternalRelayRadio;
    QRadioButton* SourceMcuPinRadio;
    QRadioButton* SourceVariableBitRadio;
    QRadioButton* NegatedRadio;
    QRadioButton* NormalRadio;
    QRadioButton* SetOnlyRadio;
    QRadioButton* ResetOnlyRadio;
    QRadioButton* RisingRadio;
    QRadioButton* FallingRadio;
    QLineEdit*    NameTextbox;
    QLineEdit*    DescTextbox;
    QGridLayout* CoilGrid;
    QGroupBox* grouper = new QGroupBox(QObject::tr("Type"));
    QGroupBox* grouper2 = new QGroupBox(QObject::tr("Source"));
    QGroupBox* grouperName = new QGroupBox(QObject::tr("Name"));
    QGridLayout *TypeGrid = new QGridLayout();
    QGridLayout *SourceGrid = new QGridLayout();
    QGridLayout *NameGrid = new QGridLayout();
    CoilDialog = UiPort::CreateWindowClient(QObject::tr("Coil"),
        100, 100, 450, 115, nullptr);
    CoilGrid = new QGridLayout(CoilDialog);
    CoilDialog->setWindowTitle(QObject::tr("Coil"));
    // CoilDialog->setFixedSize(359,115);
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(CoilDialog);
    NormalRadio = new QRadioButton(QObject::tr("( ) Normal"), CoilDialog);
    NegatedRadio = new QRadioButton(QObject::tr("(/) Negated"), CoilDialog);
    SetOnlyRadio = new QRadioButton(QObject::tr("(S) Set-Only"), CoilDialog);
    ResetOnlyRadio = new QRadioButton(QObject::tr("(R) Reset-Only"), CoilDialog);
    // 边沿检测线圈（IEC 61131-3 §9）：只在该梯级能量跳变的那一拍输出一个周期。
    // 与上面四项是同一组单选 —— 一个线圈只有一种形态。
    RisingRadio = new QRadioButton(QObject::tr("(P) Rising-Edge"), CoilDialog);
    FallingRadio = new QRadioButton(QObject::tr("(N) Falling-Edge"), CoilDialog);
    UiPort::NiceFont(CoilDialog);
    TypeGrid->addWidget(NormalRadio,0,0);
    TypeGrid->addWidget(NegatedRadio,0,1);
    TypeGrid->addWidget(SetOnlyRadio,1,0);
    TypeGrid->addWidget(ResetOnlyRadio,1,1);
    TypeGrid->addWidget(RisingRadio,2,0);
    TypeGrid->addWidget(FallingRadio,2,1);

    CoilGrid->setSpacing(3);
    TypeGrid->setSpacing(3);
    SourceGrid->setSpacing(3);

    SourceInternalRelayRadio = new QRadioButton(QObject::tr("Internal Relay"), CoilDialog);
    SourceMcuPinRadio = new QRadioButton(QObject::tr("Pin on MCU"), CoilDialog);
    SourceVariableBitRadio = new QRadioButton(QObject::tr("Variable bit"), CoilDialog);
    SourceGrid->addWidget(SourceInternalRelayRadio,0,0);
    SourceGrid->addWidget(SourceMcuPinRadio,1,0);
    SourceGrid->addWidget(SourceVariableBitRadio,2,0);
    SourceGrid->addItem(
                new QSpacerItem(SetOnlyRadio->width(),
                                SetOnlyRadio->height()), 2, 0);
    QLabel* textLabel = new QLabel(QObject::tr("Name:"));
    QLabel* descLabel = new QLabel(QObject::tr("Description:"));
    NameTextbox = new QLineEdit();
    UiPort::FixedFont(NameTextbox);
    NameTextbox->setMinimumWidth(160);   // 固定宽度会在窄对话框里被压成一条缝
    // 操作数自动补全（候选词由编辑器经钩子给，见 EditorServices::OperandWords）
    EditorServices::AttachOperandCompleter(NameTextbox);
    DescTextbox = new QLineEdit();
    UiPort::FixedFont(DescTextbox);
    DescTextbox->setMinimumWidth(160);
    NameGrid->addWidget(textLabel,0,0);
    NameGrid->addWidget(NameTextbox,0,1);
    NameGrid->addWidget(descLabel,1,0);
    NameGrid->addWidget(DescTextbox,1,1);
    grouper->setLayout(TypeGrid);
    grouper2->setLayout(SourceGrid);
    grouperName->setLayout(NameGrid);
    CoilGrid->addWidget(grouper2,0,0,4,1);
    CoilGrid->addWidget(grouperName,0,1,1,1);
    CoilGrid->addWidget(grouper,1,1,3,1);
    CoilGrid->addWidget(ButtonBox,0,2);
    // 提交前的符号校验（跨 DLL 钩子见 simpledialog.cpp 文件头）：拼错的名字过去
    // 被静默收下，红线要等编辑器的 IR 防抖才出，也没有就地声明的入口。
    // 拦住时不关窗，光标回到名字框让用户改名。
    QObject::connect(ButtonBox, &QDialogButtonBox::accepted, CoilDialog, [=] {
        if(IsProjectVariableSource(SourceInternalRelayRadio, SourceMcuPinRadio)) {
            char name2[MAX_NAME_LEN] = {};
            ComposeInto(SourceInternalRelayRadio, SourceMcuPinRadio,
                        NameTextbox, name2);
            if(!EditorServices::CheckOperandNames(
                   { QString::fromUtf8(name2) })) {
                NameTextbox->setFocus();
                NameTextbox->selectAll();
                return;
            }
        }
        CoilDialog->accept();
    });
    QObject::connect(ButtonBox, SIGNAL(rejected()), CoilDialog, SLOT(reject()));
    QObject::connect(NameTextbox, &QLineEdit::textChanged, CoilDialog, [&](const QString& text){
        Q_UNUSED(text)
        NameChanged(SourceInternalRelayRadio,SourceMcuPinRadio,NameTextbox,DescTextbox);
    });
    QObject::connect(SourceInternalRelayRadio, &QRadioButton::clicked, CoilDialog, [&](){
        NameChanged(SourceInternalRelayRadio,SourceMcuPinRadio,NameTextbox,DescTextbox);
    });
    QObject::connect(SourceMcuPinRadio, &QRadioButton::clicked, CoilDialog, [&](){
        NameChanged(SourceInternalRelayRadio,SourceMcuPinRadio,NameTextbox,DescTextbox);
    });
    QObject::connect(SourceVariableBitRadio, &QRadioButton::clicked, CoilDialog, [&](){
        NameChanged(SourceInternalRelayRadio,SourceMcuPinRadio,NameTextbox,DescTextbox);
    });
    // 同 ContactsDialog：掩码要放行 IEC 直接地址（%QX0.0/%MW8_000），语义校验仍在
    // codegen 一侧。
    NameTextbox->setValidator(
        new QRegularExpressionValidator(QRegularExpression(kOperandNamePattern)));

    if(name[0] == 'R') {
        SourceInternalRelayRadio->setChecked(TRUEQ);
        NameTextbox->setText(name + 1);
    } else if(name[0] == 'X'||name[0] == 'Y') {
        SourceMcuPinRadio->setChecked(TRUEQ);
        NameTextbox->setText(name + 1);
    } else {
        SourceVariableBitRadio->setChecked(TRUEQ);
        NameTextbox->setText(name);
    }
    DescTextbox->setText(EditorServices::GetDescription(name));
    if(*negated) {
        NegatedRadio->setChecked(TRUEQ);
    } else if(*setOnly) {
        SetOnlyRadio->setChecked(TRUEQ);
    } else if(*resetOnly) {
        ResetOnlyRadio->setChecked(TRUEQ);
    } else if(rising != nullptr && *rising) {
        RisingRadio->setChecked(TRUEQ);
    } else if(falling != nullptr && *falling) {
        FallingRadio->setChecked(TRUEQ);
    } else {
        NormalRadio->setChecked(TRUEQ);
    }
    NameTextbox->setFocus();
    UiPort::FitDialog(CoilDialog, 480);
    int ret = Dialogs::Exec(CoilDialog);
    switch(ret)
    {
    case QDialog::Accepted:
    {
        // 与校验那步共用 ComposeInto：拼法只有一份
        ComposeInto(SourceInternalRelayRadio, SourceMcuPinRadio, NameTextbox, name);
        EditorServices::AddDescription(name,const_cast<char *>(DescTextbox->text().toStdString().c_str()));
        // 五种形态互斥：每一项都要把**其余四项**显式清零。只置自己那一项的话，
        // 从"置位"改成"上升沿"会留下 setOnly，而 codegen 里先命中的分支会赢 ——
        // 画布显示上升沿、实际跑的是置位。
        if(NormalRadio->isChecked()) {
            *negated = FALSEQ;
            *setOnly = FALSEQ;
            *resetOnly = FALSEQ;
            *rising = FALSEQ;
            *falling = FALSEQ;
        } else if(NegatedRadio->isChecked()) {
            *negated = TRUEQ;
            *setOnly = FALSEQ;
            *resetOnly = FALSEQ;
            *rising = FALSEQ;
            *falling = FALSEQ;
        } else if(SetOnlyRadio->isChecked()) {
            *negated = FALSEQ;
            *setOnly = TRUEQ;
            *resetOnly = FALSEQ;
            *rising = FALSEQ;
            *falling = FALSEQ;
        } else if(ResetOnlyRadio->isChecked())
        {
            *negated = FALSEQ;
            *setOnly = FALSEQ;
            *resetOnly = TRUEQ;
            *rising = FALSEQ;
            *falling = FALSEQ;
        } else if(RisingRadio->isChecked())
        {
            *negated = FALSEQ;
            *setOnly = FALSEQ;
            *resetOnly = FALSEQ;
            *rising = TRUEQ;
            *falling = FALSEQ;
        } else if(FallingRadio->isChecked())
        {
            *negated = FALSEQ;
            *setOnly = FALSEQ;
            *resetOnly = FALSEQ;
            *rising = FALSEQ;
            *falling = TRUEQ;
        }
    }
        break;
        case QDialog::Rejected:
        break;
    }
    delete SourceInternalRelayRadio;
    delete SourceMcuPinRadio;
    delete SourceVariableBitRadio;
    delete NormalRadio;
    delete NegatedRadio;
    delete SetOnlyRadio;
    delete ResetOnlyRadio;
    delete RisingRadio;
    delete FallingRadio;
    delete NameTextbox;
    delete DescTextbox;
    delete CoilGrid;
    EditorServices::ProgramChanged();
    // 名字已写回元件：叫宿主**同步**重算一次未声明红线（编辑即判），不等 IR 防抖
    EditorServices::NotifyOperandsCommitted();
}
