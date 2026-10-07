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
// Dialog to enter the text of a comment; make it long and skinny to
// encourage people to write it the way it will look on the diagram.
// Jonathan Westhues, Jun 2005
//-----------------------------------------------------------------------------
#include <linuxUI.h>
#include <stdio.h>
//#include <commctrl.h>

#include "ldmicro.h"
#include "maincontrols.h"

static QDialog* CommentDialog;

static QLineEdit* CommentTextbox;

static QGridLayout* CommentGrid;

static void MakeControls(void)
{
    UiPort::NiceFont(CommentDialog);
    QDialogButtonBox *ButtonBox = UiPort::MakeDialogButtons(CommentDialog);
    CommentTextbox = new QLineEdit();
    CommentTextbox->setMinimumWidth(260);
    CommentGrid->addWidget(CommentTextbox, 0, 0);
    CommentGrid->addWidget(ButtonBox, 0, 1);
    QObject::connect(ButtonBox,
        SIGNAL(accepted()),
        CommentDialog,
        SLOT(accept()));
    QObject::connect(ButtonBox,
        SIGNAL(rejected()),
        CommentDialog,
        SLOT(reject()));
    UiPort::FixedFont(CommentTextbox);
}

static inline void DestroyWindow(){
    delete CommentTextbox;
    delete CommentGrid;
    delete CommentDialog;
    EditorServices::ProgramChanged();
}

void Dialogs::ShowCommentDialog(char *comment)
{    
    CommentDialog = UiPort::CreateWindowClient(QObject::tr("Comment"),
        100, 100, 359, 115, nullptr);
    CommentGrid = new QGridLayout(CommentDialog);
    MakeControls();
    CommentTextbox->setText(comment);
    CommentTextbox->setFocus();
    UiPort::FitDialog(CommentDialog, 420);
    int ret = Dialogs::Exec(CommentDialog);
    switch(ret)
    {
        case QDialog::Accepted:
        {
            strncpy(comment,
                CommentTextbox->text().toStdString().c_str(),
                MAX_COMMENT_LEN -1);
            // strncpy 在源串不短于上限时不写终止符：此前全靠 ElemLeaf 初始清零才
            // 勉强安全，一旦该字段从别的路径（长粘贴/手改工程）带进无终止串，
            // 后续 strcpy/strlen 就是越界读。显式收尾，与其它字段同口径。
            comment[MAX_COMMENT_LEN - 1] = '\0';
        }
        break;
        case QDialog::Rejected:
        break;
    }
    DestroyWindow();
}
