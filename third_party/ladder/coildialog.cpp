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
static void NameChanged(QRadioButton* SourceInternalRelayRadio,
                        QRadioButton* SourceMcuPinRadio,
                        QLineEdit* NameTextbox,
                        QLineEdit* DescTextbox){
    char name2[MAX_NAME_LEN];
    if(SourceInternalRelayRadio->isChecked()){
        name2[0] = 'R';
        strncpy(name2+1, NameTextbox->text().toStdString().c_str(),16);
    } else if(SourceMcuPinRadio->isChecked()){
        name2[0] = 'Y';
        strncpy(name2+1, NameTextbox->text().toStdString().c_str(),16);
    } else {
        strncpy(name2, NameTextbox->text().toStdString().c_str(),20);
    }
    DescTextbox->setText(EditorServices::GetDescription(name2));
}
void Dialogs::ShowCoilDialog(BOOL *negated, BOOL *setOnly, BOOL *resetOnly, char *name)
{
    QDialog* CoilDialog;
    QRadioButton* SourceInternalRelayRadio;
    QRadioButton* SourceMcuPinRadio;
    QRadioButton* SourceVariableBitRadio;
    QRadioButton* NegatedRadio;
    QRadioButton* NormalRadio;
    QRadioButton* SetOnlyRadio;
    QRadioButton* ResetOnlyRadio;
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
    QDialogButtonBox *ButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok
                                                       | QDialogButtonBox::Cancel, Qt::Vertical,
                                                       CoilDialog);
    NormalRadio = new QRadioButton(QObject::tr("( ) Normal"), CoilDialog);
    NegatedRadio = new QRadioButton(QObject::tr("(/) Negated"), CoilDialog);
    SetOnlyRadio = new QRadioButton(QObject::tr("(S) Set-Only"), CoilDialog);
    ResetOnlyRadio = new QRadioButton(QObject::tr("(R) Reset-Only"), CoilDialog);
    UiPort::NiceFont(CoilDialog);
    TypeGrid->addWidget(NormalRadio,0,0);
    TypeGrid->addWidget(NegatedRadio,0,1);
    TypeGrid->addWidget(SetOnlyRadio,1,0);
    TypeGrid->addWidget(ResetOnlyRadio,1,1);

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
    NameTextbox->setFixedWidth(155);
    DescTextbox = new QLineEdit();
    UiPort::FixedFont(DescTextbox);
    DescTextbox->setFixedWidth(155);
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
    QObject::connect(ButtonBox, SIGNAL(accepted()), CoilDialog, SLOT(accept()));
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
    NameTextbox->setValidator(
        new QRegularExpressionValidator(QRegularExpression("[a-zA-Z0-9_]+[.0-9]*")));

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
    } else {
        NormalRadio->setChecked(TRUEQ);
    }
    NameTextbox->setFocus();
    int ret = Dialogs::Exec(CoilDialog);
    switch(ret)
    {
    case QDialog::Accepted:
    {
        if(SourceInternalRelayRadio->isChecked())
        {
            name[0] = 'R';
            strncpy(name + 1, NameTextbox->text().toStdString().c_str(),16);
        } else if(SourceMcuPinRadio->isChecked()){
            name[0] = 'Y';
            strncpy(name + 1, NameTextbox->text().toStdString().c_str(),16);
        } else {
            strncpy(name, NameTextbox->text().toStdString().c_str(),20);
        }
        EditorServices::AddDescription(name,const_cast<char *>(DescTextbox->text().toStdString().c_str()));
        if(NormalRadio->isChecked()) {
            *negated = FALSEQ;
            *setOnly = FALSEQ;
            *resetOnly = FALSEQ;
        } else if(NegatedRadio->isChecked()) {
            *negated = TRUEQ;
            *setOnly = FALSEQ;
            *resetOnly = FALSEQ;
        } else if(SetOnlyRadio->isChecked()) {
            *negated = FALSEQ;
            *setOnly = TRUEQ;
            *resetOnly = FALSEQ;
        } else if(ResetOnlyRadio->isChecked())
        {
            *negated = FALSEQ;
            *setOnly = FALSEQ;
            *resetOnly = TRUEQ;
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
    delete NameTextbox;
    delete DescTextbox;
    delete CoilGrid;
    EditorServices::ProgramChanged();
}
