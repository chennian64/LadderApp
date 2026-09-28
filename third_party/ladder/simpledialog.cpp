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
#include <vector>
#include "maincontrols.h"

static QDialog*     SimpleDialog;

constexpr int MAX_BOXES = 5;
static QLineEdit*   Textboxes[MAX_BOXES];
static QLabel*      Labels[MAX_BOXES];

static QGridLayout* SimpleGrid;

/*static LONG_PTR PrevAlnumOnlyProc[MAX_BOXES];
static LONG_PTR PrevNumOnlyProc[MAX_BOXES];*/

static BOOL NoCheckingOnBox[MAX_BOXES];

/*static BOOL SIMPLE_DIALOG_ACTIVE = FALSE;*/

/*static SimpleDialogData SDdata;*/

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
    EditorServices::ProgramChanged();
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
    QDialogButtonBox *ButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok
        | QDialogButtonBox::Cancel, Qt::Vertical,
        SimpleDialog);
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
        grid->addWidget(Textboxes[i],i,1);
    }
    SimpleGrid->addLayout(grid, 0,0);
    SimpleGrid->addWidget(ButtonBox, 0, 1);
    QObject::connect(ButtonBox, SIGNAL(accepted()),
        SimpleDialog, SLOT(accept()));
    QObject::connect(ButtonBox, SIGNAL(rejected()),
        SimpleDialog, SLOT(reject()));
}

BOOL Dialogs::ShowSimpleDialog(QString title, int boxes,QStringList labels,
                      DWORD numOnlyMask,DWORD alnumOnlyMask,
                      DWORD fixedFontMask, char **dests,
                      int nameIdx,int descIdx,char before,
                      int nameIdx2,int descIdx2,char before2)
{
    BOOL RetVal = FALSEQ;

    if(boxes > MAX_BOXES) oops();

    SimpleDialog = UiPort::CreateWindowClient(title, 100, 100,
        304, 15 + 30*(boxes < 2 ? 2 : boxes), nullptr);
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
            Textboxes[i]->setValidator(
                new QRegularExpressionValidator(
                    QRegularExpression("^16#[a-zA-Z0-9_'-]+|^2#[a-zA-Z0-9_'-]+|10#[a-zA-Z0-9_'-]+|[a-zA-Z0-9_'-]+")));
        }
    }
    Textboxes[0]->setFocus();
    if(nameIdx!=-1&&descIdx!=-1){
        QObject::connect(Textboxes[nameIdx],&QLineEdit::textChanged,SimpleDialog,[&](const QString& text)
        {
            char* nameBuf=const_cast<char *>(text.toStdString().c_str());
            char names[MAX_NAME_LEN];
            if(before != 0)
                names[0] = before;
            strcpy(names + 1, nameBuf);
            Textboxes[descIdx]->setText(EditorServices::GetDescription(names));
        });
    }
    if(nameIdx2!=-1&&descIdx2!=-1){
        QObject::connect(Textboxes[nameIdx2],&QLineEdit::textChanged,SimpleDialog,[&](const QString& text)
        {
            char* nameBuf=const_cast<char *>(text.toStdString().c_str());
            char names[MAX_NAME_LEN];
            if(before2 != 0)
                names[0] = before2;
            strcpy(names + 1, nameBuf);
            Textboxes[descIdx2]->setText(EditorServices::GetDescription(names));
        });
    }
    int ret = Dialogs::Exec(SimpleDialog);
    switch(ret)
    {
        case QDialog::Accepted:
        {
            for(i = 0; i < boxes; i++) {
                if(NoCheckingOnBox[i]) {
                    strncpy(dests[i],
                        Textboxes[i]->text().toStdString().c_str(),60);
                } else {
                    char get[128]={};
                    // SendMessage(Textboxes[i], WM_GETTEXT, 15, (LPARAM)get);
                    QString text=Textboxes[i]->text();
                    if(text.startsWith("16#")){
                        auto texts=text.mid(3);
                        auto value=texts.toLongLong(nullptr,16);
                        strcpy(dests[i], QString::number(value).toStdString().c_str());
                    }else if(text.startsWith("2#")){
                        auto texts=text.mid(2);
                        auto value=texts.toLongLong(nullptr,2);
                        strcpy(dests[i], QString::number(value).toStdString().c_str());
                    }else if(text.startsWith("10#")){
                        auto texts=text.mid(3);
                        auto value=texts.toLongLong(nullptr,10);
                        strcpy(dests[i], QString::number(value).toStdString().c_str());
                    }else{
                        auto text=Textboxes[i]->text().toStdString();
                        strncpy(get, text.c_str() ,text.size());

                        if( (!strchr(get, '\'')) ||
                            (get[0] == '\'' && get[2] == '\'' && strlen(get)==3) )
                        {
                            if(strlen(get) == 0) {
                                LdUtil::Error(Lang::Tr("Empty textbox; not permitted."));
                            } else {
                                strcpy(dests[i], get);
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
   
    QStringList labels = { QObject::tr("Name:"),QObject::tr("Description:"),QObject::tr("Delay (ms):") };

    char delBuf[16];
    char nameBuf[16];
    char descBuf[256];
    strcpy(nameBuf, name+1);
    strcpy(descBuf, EditorServices::GetDescription(name));
    if(IntUtil::IsNumber(delay)){
        SWORD d=IntUtil::CheckMakeNumber(delay);
        sprintf(delBuf, "%lld", d);
    }else
        strcpy(delBuf, delay);
    char *dests[] = { nameBuf, descBuf, delBuf };
    if(Dialogs::ShowSimpleDialog(s, 3, labels, 0x0, 0x5, (1 << 0), dests, 0, 1, 'T')) {
        name[0] = 'T';
        strcpy(name+1, nameBuf);
        EditorServices::AddDescription(name,descBuf);
        if(IntUtil::IsNumber(delBuf)){
            double del = atof(delBuf);
            if(del > 2140000) { // 2**31/1000, don't overflow signed int
                LdUtil::Error(Lang::Tr("Delay too long; maximum is 2**31 us."));
            } else if(del <= 0) {
                LdUtil::Error(Lang::Tr("Delay cannot be zero or negative."));
            } else {
                sprintf(delay, "%f", del);
            }
        }else{
            strcpy(delay, delBuf);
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
    char descBuf[256];
    strcpy(descBuf, EditorServices::GetDescription(name));
    char *dests[] = { name+1, descBuf, maxV };
    if(Dialogs::ShowSimpleDialog(title, 3, labels, 0x0, 0x5, 0x1, dests, 0, 1, 'C')){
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
    Dialogs::ShowSimpleDialog(title, 4, labels, 0x0, 0xf, 0xf, dests);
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
    Dialogs::ShowSimpleDialog(title, 2, labels, 0, 0x3, 0x3, dests);
}

void Dialogs::ShowMoveDialog(char *dest, char *src)
{
    QStringList labels = { QObject::tr("Destination:"),QObject::tr("Description:"),
                           QObject::tr("Source:"),QObject::tr("Description:") };
    char descDBuf[256];
    strcpy(descDBuf, EditorServices::GetDescription(dest));
    char descSBuf[256];
    strcpy(descSBuf, EditorServices::GetDescription(src));
    char *dests[] = { dest,descDBuf,src,descSBuf};
    if(Dialogs::ShowSimpleDialog(QObject::tr("Move"), 4, labels, 0, 0x5, 0x5, dests, 0, 1, 0, 2, 3)){
        if(!IntUtil::IsNumber(dest))
            EditorServices::AddDescription(dest,descDBuf);
        if(!IntUtil::IsNumber(src))
            EditorServices::AddDescription(src,descSBuf);
    }
}

// RS 复位优先触发器：SET/RESET 位输入实参 + Q 位输出变量
void Dialogs::ShowRsDialog(char *set, char *reset, char *q)
{
    QStringList labels = { QObject::tr("置位输入 SET:"),
                           QObject::tr("复位输入 RESET:"),
                           QObject::tr("输出 Q:") };
    char *dests[] = { set, reset, q };
    Dialogs::ShowSimpleDialog(QObject::tr("RS（复位优先触发器）"), 3, labels,
        0, 0x7, 0x7, dests);
}

void Dialogs::ShowReadAdcDialog(char *name)
{
    QStringList labels = { QObject::tr("Destination:") };
    char *dests[] = { name };
    Dialogs::ShowSimpleDialog(QObject::tr("Read A/D Converter"), 1, labels, 0, 0x1, 0x1, dests);
}

void Dialogs::ShowSetPwmDialog(char *name, int *targetFreq)
{
    char freq[100];
    sprintf(freq, "%d", *targetFreq);
    QStringList labels = { QObject::tr("Duty cycle var:"), QObject::tr("Frequency (Hz):") };
    char *dests[] = { name, freq };
    Dialogs::ShowSimpleDialog(QObject::tr("Set PWM Duty Cycle"), 2, labels, 0x2, 0x1, 0x1, dests);
    *targetFreq = atoi(freq);
}

void Dialogs::ShowUartDialog(int which, char *name)
{
    QStringList labels = { (which == ELEM_UART_RECV) ? QObject::tr("Destination:") :
        QObject::tr("Source:") };
    char *dests[] = { name };

    Dialogs::ShowSimpleDialog((which == ELEM_UART_RECV) ? QObject::tr("Receive from UART") :
        QObject::tr("Send to UART"), 1, labels, 0, 0x1, 0x1, dests);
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
        char descDBuf[256];
        strcpy(descDBuf, EditorServices::GetDescription(dest));
        char *dests[] = { dest, descDBuf, op1, op2 };
        if(Dialogs::ShowSimpleDialog(title, 4, labels, 0, 0xD, 0xD, dests, 0, 1)){
            if(!IntUtil::IsNumber(dest)){
                EditorServices::AddDescription(dest,descDBuf);
            }
        }
    }else{
        QStringList labels = { QObject::tr("Destination:"),QObject::tr("Description:"), l2 };
        char descDBuf[256];
        strcpy(descDBuf, EditorServices::GetDescription(dest));
        char *dests[] = { dest, descDBuf, op1 };
        if(Dialogs::ShowSimpleDialog(title, 3, labels, 0, 0x5, 0x5, dests, 0, 1)){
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

    Dialogs::ShowSimpleDialog(QObject::tr("Shift Register"), 2, labels, 0x2, 0x1, 0x1, dests);
    *stages = atoi(stagesStr);

    if(*stages <= 0 || *stages >= 200) {
        LdUtil::Error(Lang::Tr("Not a reasonable size for a shift register."));
        *stages = 1;
    }
}

void Dialogs::ShowFormattedStringDialog(char *var, char *string)
{
    QStringList labels = { QObject::tr("Variable:"), QObject::tr("String:") };
    char *dests[] = { var, string };
    NoCheckingOnBox[0] = TRUEQ;
    NoCheckingOnBox[1] = TRUEQ;
    Dialogs::ShowSimpleDialog(QObject::tr("Formatted String Over UART"), 2, labels, 0x0,
        0x1, 0x3, dests);
    NoCheckingOnBox[0] = FALSEQ;
    NoCheckingOnBox[1] = FALSEQ;
}

void Dialogs::ShowPersistDialog(char *var)
{
    QStringList labels = { QObject::tr("Variable:") };
    char *dests[] = { var };
    Dialogs::ShowSimpleDialog(QObject::tr("Make Persistent"), 1, labels, 0, 1, 1, dests);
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

    QDialog *dlg = UiPort::CreateWindowClient(title, 100, 100, 360,
        15 + 30*4, nullptr);
    dlg->setWindowTitle(title);
    QGridLayout *grid = new QGridLayout(dlg);
    QDialogButtonBox *ButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok
        | QDialogButtonBox::Cancel, Qt::Vertical, dlg);
    UiPort::NiceFont(dlg);

    QLabel *axisLabel = new QLabel(QObject::tr("Axis (0-7):"), dlg);
    QLineEdit *axisTextbox = new QLineEdit(dlg);
    UiPort::NiceFont(axisTextbox);
    axisTextbox->setValidator(
        new QRegularExpressionValidator(QRegularExpression("[0-7]")));

    grid->addWidget(axisLabel, 0, 0);
    grid->addWidget(axisTextbox, 0, 1);

    int row = 1;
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
    QObject::connect(ButtonBox, SIGNAL(accepted()), dlg, SLOT(accept()));
    QObject::connect(ButtonBox, SIGNAL(rejected()), dlg, SLOT(reject()));

    // load current values
    axisTextbox->setText(l->d.servo.axis);
    if(absCheckbox) absCheckbox->setChecked(strcmp(l->d.servo.abs, "0") != 0);
    if(posTextbox) posTextbox->setText(l->d.servo.position);
    if(spdTextbox) spdTextbox->setText(l->d.servo.speed);
    if(accTextbox) accTextbox->setText(l->d.servo.acc);
    if(decTextbox) decTextbox->setText(l->d.servo.dec);
    axisTextbox->setFocus();

    if(Dialogs::Exec(dlg) == QDialog::Accepted) {
        QByteArray axis = axisTextbox->text().toUtf8();
        if(!IntUtil::IsNumber(axis.data()) ||
            strcmp(axis.data(), "0") < 0 || strcmp(axis.data(), "7") > 0)
        {
            LdUtil::Error(Lang::Tr("Axis must be a number between 0 and 7."));
        } else {
            strcpy(l->d.servo.axis, axis.constData());
            if(absCheckbox) {
                strcpy(l->d.servo.abs, absCheckbox->isChecked() ? "1" : "0");
            }
            if(posTextbox) {
                strcpy(l->d.servo.position, posTextbox->text().toUtf8().constData());
            }
            if(spdTextbox) {
                strcpy(l->d.servo.speed, spdTextbox->text().toUtf8().constData());
            }
            if(accTextbox) {
                strcpy(l->d.servo.acc, accTextbox->text().toUtf8().constData());
            }
            if(decTextbox) {
                strcpy(l->d.servo.dec, decTextbox->text().toUtf8().constData());
            }
            RetVal = TRUEQ;
        }
    }

    delete grid;
    delete dlg;
    EditorServices::ProgramChanged();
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
    QList<StCallPouInfo> catalog = EditorServices::GetStCallCatalog();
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
        100, 100, 430, 200, nullptr);
    dlg->setWindowTitle(QObject::tr("ST_CALL（调用功能块/函数）"));
    QGridLayout *grid = new QGridLayout(dlg);
    QDialogButtonBox *ButtonBox = new QDialogButtonBox(QDialogButtonBox::Ok
        | QDialogButtonBox::Cancel, Qt::Vertical, dlg);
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
    int row = 2;

    // 选中 POU 变化 → 重建形参映射行（已填的映射按形参名带过去）
    auto rebuildRows = [&]() {
        for(QLabel* w : formalLabels) w->deleteLater();
        for(QLineEdit* w : actualBoxes) w->deleteLater();
        formalLabels.clear();
        actualBoxes.clear();
        formalNames.clear();

        const StCallPouInfo& pou = catalog[pouCombo->currentIndex()];
        row = 2;
        auto addRow = [&](const QString& formal, const QString& tag) {
            QLabel *lb = new QLabel(QObject::tr("%1 (%2):").arg(formal, tag), dlg);
            UiPort::NiceFont(lb);
            QLineEdit *tb = new QLineEdit(dlg);
            UiPort::NiceFont(tb);
            tb->setValidator(new QRegularExpressionValidator(
                QRegularExpression("[A-Za-z_][A-Za-z0-9_]*"), dlg));
            tb->setText(existing.value(formal));
            grid->addWidget(lb, row, 0);
            grid->addWidget(tb, row, 1);
            formalLabels.push_back(lb);
            actualBoxes.push_back(tb);
            formalNames.push_back(formal);
            row++;
        };
        if(pou.isFunctionBlock) {
            for(const QString& f : pou.inputs) addRow(f, "IN");
            for(const QString& f : pou.inOuts) addRow(f, "IN_OUT");
            for(const QString& f : pou.outputs) addRow(f, "OUT");
            instTextbox->setEnabled(true);
        } else {
            for(const QString& f : pou.inputs) addRow(f, "IN");
            addRow(pou.outputs.isEmpty() ? pou.name : pou.outputs.first(), "RET");
            instTextbox->setEnabled(false);
            instTextbox->setPlaceholderText(QObject::tr("(自动)"));
        }
        dlg->resize(430, 30 * (row + 1) + 25);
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
    grid->addWidget(ButtonBox, row, 0, 1, 2);
    grid->setSpacing(3);
    QObject::connect(ButtonBox, SIGNAL(accepted()), dlg, SLOT(accept()));
    QObject::connect(ButtonBox, SIGNAL(rejected()), dlg, SLOT(reject()));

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
    return RetVal;
}
