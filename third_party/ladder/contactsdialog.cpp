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
static QLineEdit*    NameTextbox;
static QLineEdit*    DescTextbox;
static QGridLayout* ContactsGrid;

// CODESYS 式属性框：不再有 R(内部)/X(输入)/Y(输出)/T(定时器)/C(计数器) 的
// "来源"单选 —— 操作数就是**一个名字**：
//   · 工程变量（声明表里可绑定 AT %IX0.0 / %QX0.0 / %MX0.0 等地址）；
//   · 或直接地址（%IX0.0 输入位、%QX0.0 输出位、%MX0.0 内部位，%MW/%MD 等）。
// 输入/输出/内/外的方向由地址（或变量绑定的地址）决定，对话框不拼前缀、
// 不改写名字，文本框里写什么就往元件里存什么。
// 目标字段是 MAX_NAME_LEN 宽的（ElemLeaf::d.contact.name），超长由
// LdUtil::CopyBack 报可见诊断，不静默截断。
static void CopyNameInto(char *name2)
{
    const QByteArray u = NameTextbox->text().trimmed().toUtf8();
    LdUtil::CopyBack(name2, static_cast<size_t>(MAX_NAME_LEN), u.constData());
}

static void NameChanged(){
    char name2[MAX_NAME_LEN];
    CopyNameInto(name2);
    DescTextbox->setText(EditorServices::GetDescription(name2));
}
static void MakeControls(void)
{
    QGroupBox* grouperType = new QGroupBox(QObject::tr("Type"));
    QGroupBox* nameGrouper = new QGroupBox(QObject::tr("Name"));
    QGridLayout *TypeGrid = new QGridLayout();
    QGridLayout *NameGrid = new QGridLayout();
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(ContactsDialog);
    UiPort::NiceFont(ContactsDialog);

    ContactsGrid->setSpacing(3);
    TypeGrid->setSpacing(3);
    NameGrid->setSpacing(3);

    QLabel* textLabel = new QLabel(QObject::tr("Name:"));
    QLabel* descLabel = new QLabel(QObject::tr("Description:"));
    NameTextbox = new QLineEdit();
    DescTextbox = new QLineEdit();
    UiPort::FixedFont(NameTextbox);
    NameTextbox->setMinimumWidth(220);   // 放下 %QX0.0 这类直接地址不显挤
    // 操作数自动补全（候选词由编辑器经钩子给，见 EditorServices::OperandWords）
    EditorServices::AttachOperandCompleter(NameTextbox);
    NameGrid->addWidget(textLabel,0,0);
    NameGrid->addWidget(NameTextbox,0,1,1,5);
    // 地址即方向的提示（CODESYS 直接地址语法）：让用户知道不用再选"输入/输出"
    QLabel* addrHint = new QLabel(QObject::tr(
        "Variable or direct address (%IX0.0 input / %QX0.0 output / %MX0.0 internal)"));
    // 用调色板里的"禁用文本"灰（深/浅主题都自适应），不要硬编码 gray
    addrHint->setStyleSheet(QStringLiteral("color: ")
        + QApplication::palette().color(QPalette::Disabled, QPalette::WindowText).name()
        + QStringLiteral(";"));
    addrHint->setWordWrap(false);
    NameGrid->addWidget(addrHint,1,0,1,6);
    UiPort::FixedFont(DescTextbox);
    DescTextbox->setMinimumWidth(220);
    NameGrid->addWidget(descLabel,2,0);
    NameGrid->addWidget(DescTextbox,2,1,1,5);
    NegatedCheckbox = new QRadioButton(QObject::tr("|/| Negated"), ContactsDialog);
    RisingCheckbox = new QRadioButton(QObject::tr("|P| Rising"), ContactsDialog);
    FallingCheckbox = new QRadioButton(QObject::tr("|N| Falling"), ContactsDialog);
    NormalCheckbox = new QRadioButton(QObject::tr("| | Normal"), ContactsDialog);
    TypeGrid->addWidget(NormalCheckbox, 0,0);
    TypeGrid->addWidget(NegatedCheckbox, 0,1);
    TypeGrid->addWidget(RisingCheckbox, 1,0);
    TypeGrid->addWidget(FallingCheckbox, 1,1);
    grouperType->setLayout(TypeGrid);
    nameGrouper->setLayout(NameGrid);
    ContactsGrid->addWidget(nameGrouper,0,0);
    ContactsGrid->addWidget(grouperType,1,0);
    ContactsGrid->addWidget(ButtonBox,0,1,2,1,Qt::AlignTop);
    QObject::connect(ButtonBox,
        SIGNAL(rejected()),
        ContactsDialog,
        SLOT(reject()));
    // 提交前的符号校验（跨 DLL 钩子见 simpledialog.cpp 文件头）：拼错的名字过去
    // 被静默收下，红线要等编辑器的 IR 防抖才出，也没有就地声明的入口。
    // 拦住时不关窗，光标回到名字框让用户改名。
    QObject::connect(ButtonBox, &QDialogButtonBox::accepted, ContactsDialog, [=] {
        char name2[MAX_NAME_LEN] = {};
        CopyNameInto(name2);
        if(name2[0] == '\0') {
            // 空名提交后 codegen 只会发"画布上显示 ???、双击补名"的致命错，
            // 就地拦住更直接
            NameTextbox->setFocus();
            return;
        }
        // 本 POU 的定时器/计数器元件实例名由 codegen 直接识别（读其 $name_bit
        // 状态位），它不进工程变量符号表 —— 与旧版 "Timer/Counter pin" 单选
        // 同一口径放行，不弹"未声明变量"。
        if(!EditorServices::IsTimerCounterOperand(name2) &&
           !EditorServices::CheckOperandNames(
               { QString::fromUtf8(name2) }, LD_OPER_HINT_BOOL)) {
            NameTextbox->setFocus();
            NameTextbox->selectAll();
            return;
        }
        ContactsDialog->accept();
    });
    QObject::connect(NameTextbox, &QLineEdit::textChanged, ContactsDialog, [&](const QString& text){
        Q_UNUSED(text)
        NameChanged();
    });
}

static inline void DestroyWindow (){
    delete NegatedCheckbox;
    delete RisingCheckbox;
    delete FallingCheckbox;
    delete NameTextbox;
    delete DescTextbox;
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
    // 名字原样回显、原样写回：旧工程的 R0/X1/Y2/Tx/Cx 前缀名也整串显示，
    // 用户可保留或改成 CODESYS 式名字/地址，对话框不再剥前缀也不再补前缀。
    NameTextbox->setText(name);
    NameTextbox->setFocus();
    NameTextbox->selectAll();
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
    UiPort::FitDialog(ContactsDialog, 420);
    int ret = Dialogs::Exec(ContactsDialog);
    switch(ret)
    {
        case QDialog::Accepted:
        {
            CopyNameInto(name);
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
