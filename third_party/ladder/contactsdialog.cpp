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
static void NameChanged(){
    char name2[MAX_NAME_LEN];
    if(SourceInternalRelayRadio->isChecked()){
        name2[0] = 'R';
        strncpy(name2+1, NameTextbox->text().toStdString().c_str(),16);
    } else if(SourceInputPinRadio->isChecked()){
        name2[0] = 'X';
        strncpy(name2+1, NameTextbox->text().toStdString().c_str(),16);
    } else if(SourceOutputPinRadio->isChecked()){
        name2[0] = 'Y';
        strncpy(name2+1, NameTextbox->text().toStdString().c_str(),16);
    } else if(SourceTimerPinRadio->isChecked()){
        name2[0] = 'T';
        strncpy(name2+1, NameTextbox->text().toStdString().c_str(),16);
    } else if(SourceCounterPinRadio->isChecked()){
        name2[0] = 'C';
        strncpy(name2+1, NameTextbox->text().toStdString().c_str(),16);
    } else {
        strncpy(name2, NameTextbox->text().toStdString().c_str(),20);
    }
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
    QDialogButtonBox *ButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok
        | QDialogButtonBox::Cancel, Qt::Vertical,
        ContactsDialog);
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
    NameTextbox->setFixedWidth(155);
    NameGrid->addWidget(textLabel,0,0);
    NameGrid->addWidget(NameTextbox,0,1,1,5);
    UiPort::FixedFont(DescTextbox);
    DescTextbox->setFixedWidth(155);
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
        SIGNAL(accepted()),
        ContactsDialog,
        SLOT(accept()));
    QObject::connect(ButtonBox,
        SIGNAL(rejected()),
        ContactsDialog,
        SLOT(reject()));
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
    EditorServices::ProgramChanged();
}

void Dialogs::ShowContactsDialog(BOOL *negated, BOOL *rising,BOOL *falling,char *name)
{
    ContactsDialog = UiPort::CreateWindowClient(QObject::tr("Contacts"),
        100, 100, 359, 115, nullptr);
    ContactsGrid = new QGridLayout(ContactsDialog);
    ContactsDialog->setWindowTitle(QObject::tr("Contacts"));
    // CoilDialog->setFixedSize(359,115);
    MakeControls();
    NameTextbox->setValidator(
        new QRegularExpressionValidator(
            QRegularExpression("[a-zA-Z0-9_]+[.0-9]*")));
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
    int ret = Dialogs::Exec(ContactsDialog);
    switch(ret)
    {
        case QDialog::Accepted:
        {
            if(SourceInternalRelayRadio->isChecked())
            {
                name[0] = 'R';
                strncpy(name +1, NameTextbox->text().toStdString().c_str(),16);
            } else if(SourceInputPinRadio->isChecked()){
                name[0] = 'X';
                strncpy(name +1, NameTextbox->text().toStdString().c_str(),16);
            } else if(SourceOutputPinRadio->isChecked()){
                name[0] = 'Y';
                strncpy(name +1, NameTextbox->text().toStdString().c_str(),16);
            } else if(SourceTimerPinRadio->isChecked()){
                name[0] = 'T';
                strncpy(name +1, NameTextbox->text().toStdString().c_str(),16);
            } else if(SourceCounterPinRadio->isChecked()){
                name[0] = 'C';
                strncpy(name +1, NameTextbox->text().toStdString().c_str(),16);
            }else{
                strncpy(name, NameTextbox->text().toStdString().c_str(),20);
            }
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
