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
// Dialog for setting the properties of a set of a RES reset element: name,
// which can be that of either a timer or a counter.
// Jonathan Westhues, Nov 2004
//-----------------------------------------------------------------------------
#include "linuxUI.h"
#include <stdio.h>
//#include <commctrl.h>
#include <iostream>
#include "ldmicro.h"
#include "maincontrols.h"

static QDialog* ResetDialog;

static QRadioButton* TypeTimerRadio;
static QRadioButton* TypeCounterRadio;
static QLineEdit*    NameTextbox;
static QDialogButtonBox* ButtonBox;

// static LONG_PTR PrevNameProc;
static QGridLayout* ResetGrid;
// static QWidget* ResetPackingBox;

static void MakeControls(void)
{
    QGroupBox* grouper = new QGroupBox(QObject::tr("Type"));
    QGridLayout *TypeGrid = new QGridLayout();
    QGridLayout *NameGrid = new QGridLayout();
    ButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok
        | QDialogButtonBox::Cancel, Qt::Vertical,
        ResetDialog);
    UiPort::NiceFont(ResetDialog);

    ResetGrid->setSpacing(3);
    TypeGrid->setSpacing(3);

    TypeTimerRadio = new QRadioButton(QObject::tr("Timer"), ResetDialog);
    TypeCounterRadio = new QRadioButton(QObject::tr("Counter"), ResetDialog);
    TypeGrid->addWidget(TypeTimerRadio,0,0);
    TypeGrid->addWidget(TypeCounterRadio,1,0);
    /*SourceGrid->addItem(
        new QSpacerItem(SetOnlyRadio->width(),
            SetOnlyRadio->height()), 2, 0);*/
    QLabel* textLabel = new QLabel(QObject::tr("Name:"));
    NameTextbox = new QLineEdit();
    UiPort::FixedFont(NameTextbox);
    NameTextbox->setFixedWidth(155);
    NameGrid->addWidget(textLabel,0,0);
    NameGrid->addWidget(NameTextbox,0,1);
    grouper->setLayout(TypeGrid);
    ResetGrid->addWidget(grouper,0,0);
    ResetGrid->addLayout(NameGrid,0,1);
    ResetGrid->addWidget(ButtonBox,0,2);
    QObject::connect(ButtonBox, SIGNAL(accepted()), ResetDialog, SLOT(accept()));
    QObject::connect(ButtonBox, SIGNAL(rejected()), ResetDialog, SLOT(reject()));
}

static inline void DestroyWindow (){
    delete TypeTimerRadio;
    delete TypeCounterRadio;
    delete NameTextbox;
    delete ButtonBox;
    delete ResetGrid;
    delete ResetDialog;
    EditorServices::ProgramChanged();
}

void Dialogs::ShowResetDialog(char *name)
{
    ResetDialog = UiPort::CreateWindowClient(QObject::tr("Reset"),
        100, 100, 359, 115, nullptr);
    ResetGrid = new QGridLayout(ResetDialog);
    ResetDialog->setWindowTitle(QObject::tr("Reset"));
    // CoilDialog->setFixedSize(359,115);
    MakeControls();
    NameTextbox->setValidator(
        new QRegularExpressionValidator(QRegularExpression("[a-zA-Z0-9_]+")));

    // The name is stored with a 'T'/'C' prefix (name+1 is the user-visible part). Empty fields (AddReset
    // inserts empty now) must display as an empty string -- reading name+1 directly would consume the
    // next malloc'd byte (AllocLeaf runs no in-class initializers); the old default "T1" used to cover
    // this up.
    if(name[0] == 'C') {
        TypeCounterRadio->setChecked(TRUEQ);
    } else {
        TypeTimerRadio->setChecked(TRUEQ);   // empty / 'T' / old value: default to timer
    }
    NameTextbox->setText(name[0] != '\0' ? name + 1 : "");
    NameTextbox->setFocus();

    int ret = Dialogs::Exec(ResetDialog);
    switch(ret)
    {
        case QDialog::Accepted:
        {
            // Leaving the name empty = clear back to "unnamed" (matching the insert default; intcode.cpp's
            // ELEM_RES stops it at compile time and prompts a double-click fill). Must not land as the bare
            // prefix "T"/"C" -- that is a nonexistent timer/counter name and would silently add a variable.
            const QByteArray u = NameTextbox->text().trimmed().toUtf8();
            if(u.isEmpty()) {
                name[0] = '\0';
            } else {
                name[0] = TypeTimerRadio->isChecked() ? 'T' : 'C';
                // 字段是 MAX_NAME_LEN 宽；以前写死 16，长名字被静默截成另一个复位
                // 目标，而且 strncpy 超长时不写终止符。收口到 LdUtil::CopyBack。
                LdUtil::CopyBack(name + 1, static_cast<size_t>(MAX_NAME_LEN - 1),
                                 u.constData());
            }
        }
        break;
        case QDialog::Rejected:
        break;
    }
    DestroyWindow();
}
