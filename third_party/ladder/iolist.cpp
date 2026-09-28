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
// Routines to maintain the processor I/O list. Whenever the user changes the
// name of an element, rebuild the I/O list from the PLC program, so that new
// assigned names are automatically reflected in the I/O list. Also keep a 
// list of old I/Os that have been deleted, so that if the user deletes a
// a name and then recreates it the associated settings (e.g. pin number)
// will not be forgotten. Also the dialog box for assigning I/O pins.
// Jonathan Westhues, Oct 2004
//-----------------------------------------------------------------------------
#include "ldmicro.h"
#include "iolist.h"
#include <stdio.h>
#include <stdlib.h>
#include <functional>
void IOList::DestroyWindow()
{
    delete _pinList;
    delete _buttonBox;
    delete _ioDialog;
}
//-----------------------------------------------------------------------------
// Append an I/O to the I/O list if it is not in there already.
//-----------------------------------------------------------------------------
void IOList::AppendIo(char *name, int type)
{
    int i;
    for(i = 0; i < _plc->io.count; i++) {
        if(strcmp(_plc->io.assignment[i].name, name)==0) {
            if(type != IO_TYPE_GENERAL && _plc->io.assignment[i].type ==
                IO_TYPE_GENERAL)
            {
                _plc->io.assignment[i].type = type;
            }
            // already in there
            return;
        }
    }
    if(i < MAX_IO) {
        _plc->io.assignment[i].type = type;
        _plc->io.assignment[i].pin = NO_PIN_ASSIGNED;
        strcpy(_plc->io.assignment[i].name, name);
        (_plc->io.count)++;
    }
}

//-----------------------------------------------------------------------------
// Move an I/O pin into the `seen previously' list. This means that if the
// user creates input Xasd, assigns it a pin, deletes, and then recreates it,
// then it will come back with the correct pin assigned.
//-----------------------------------------------------------------------------
void IOList::AppendIoSeenPreviously(char *name, int type, int pin)
{
    if(strcmp(name+1, "new")==0) return;

    int i;
    for(i = 0; i < _ioSeenPreviouslyCount; i++) {
        if(strcmp(name, _ioSeenPreviously[i].name)==0 &&
            type == _ioSeenPreviously[i].type)
        {
            if(pin != NO_PIN_ASSIGNED) {
                _ioSeenPreviously[i].pin = pin;
            }
            return;
        }
    }
    if(_ioSeenPreviouslyCount >= MAX_IO_SEEN_PREVIOUSLY) {
        // maybe improve later; just throw away all our old information, and
        // the user might have to reenter the pin if they delete and recreate
        // things
        _ioSeenPreviouslyCount = 0;
    }

    i = _ioSeenPreviouslyCount;
    _ioSeenPreviously[i].type = type;
    _ioSeenPreviously[i].pin = pin;
    strcpy(_ioSeenPreviously[i].name, name);
    _ioSeenPreviouslyCount++;
}

//-----------------------------------------------------------------------------
// Walk a subcircuit, calling ourselves recursively and extracting all the
// I/O names out of it.
//-----------------------------------------------------------------------------
void IOList::ExtractNamesFromCircuit(int which, void *any)
{
    ElemLeaf *l = static_cast<ElemLeaf *>(any);

    switch(which) {
        case ELEM_PARALLEL_SUBCKT: {
            ElemSubcktParallel *p = static_cast<ElemSubcktParallel *>(any);
            int i;
            for(i = 0; i < p->count; i++) {
                ExtractNamesFromCircuit(p->contents[i].which,
                    p->contents[i].d.any);
            }
            break;
        }
        case ELEM_SERIES_SUBCKT: {
            ElemSubcktSeries *s = static_cast<ElemSubcktSeries *>(any);
            int i;
            for(i = 0; i < s->count; i++) {
                ExtractNamesFromCircuit(s->contents[i].which,
                    s->contents[i].d.any);
            }
            break;
        }
        case ELEM_CONTACTS:
            switch(l->d.contacts.name[0]) {
                case 'R':
                    AppendIo(l->d.contacts.name, IO_TYPE_INTERNAL_RELAY);
                    break;

                case 'Y':
                    AppendIo(l->d.contacts.name, IO_TYPE_DIG_OUTPUT);
                    break;

                case 'X':
                    AppendIo(l->d.contacts.name, IO_TYPE_DIG_INPUT);
                    break;
                default:{
                    char varName[MAX_NAME_LEN];
                    int bit=0;
                    if(IntUtil::GetNameAndBit(l->d.contacts.name,varName,bit))
                        AppendIo(l->d.contacts.name, IO_TYPE_VARIABLE_BIT);
                }
                    break;
            }
            break;

        case ELEM_COIL:
        switch(l->d.coil.name[0]) {
            case 'R':
                AppendIo(l->d.coil.name, IO_TYPE_INTERNAL_RELAY);
                break;

            case 'Y':
                AppendIo(l->d.coil.name, IO_TYPE_DIG_OUTPUT);
                break;

            case 'X':
                AppendIo(l->d.coil.name, IO_TYPE_DIG_OUTPUT);
                break;

            default:{
                char varName[MAX_NAME_LEN];
                int bit=0;
                if(IntUtil::GetNameAndBit(l->d.coil.name,varName,bit))
                    AppendIo(l->d.coil.name, IO_TYPE_VARIABLE_BIT);
            }
                break;
        }
        break;
        case ELEM_TON:
        case ELEM_TOF:
            AppendIo(l->d.timer.name, which == ELEM_TON ?  IO_TYPE_TON :
                IO_TYPE_TOF);
            break;

        case ELEM_RTO:
            AppendIo(l->d.timer.name, IO_TYPE_RTO);
            break;

        case ELEM_MOVE:
            AppendIo(l->d.move.dest, IO_TYPE_GENERAL);
            break;

        case ELEM_RS:
        {
            // 位输入/位输出按触点/线圈的首字母规则分类登记
            char *ioNames[3] = { l->d.rs.set, l->d.rs.reset, l->d.rs.q };
            for(int i = 0; i < 3; i++) {
                char *name = ioNames[i];
                BOOL isInput = (i < 2);
                switch(name[0]) {
                    case 'R':
                        AppendIo(name, IO_TYPE_INTERNAL_RELAY);
                        break;
                    case 'Y':
                        AppendIo(name, IO_TYPE_DIG_OUTPUT);
                        break;
                    case 'X':
                        AppendIo(name, isInput ? IO_TYPE_DIG_INPUT
                                               : IO_TYPE_DIG_OUTPUT);
                        break;
                    default: {
                        char varName[MAX_NAME_LEN];
                        int bit = 0;
                        if(IntUtil::GetNameAndBit(name, varName, bit))
                            AppendIo(name, IO_TYPE_VARIABLE_BIT);
                    }
                        break;
                }
            }
            break;
        }

        case ELEM_ADD:
        case ELEM_SUB:
        case ELEM_MUL:
        case ELEM_DIV:
        case ELEM_SHL:
        case ELEM_SHR:
        case ELEM_ROL:
        case ELEM_ROR:
        case ELEM_AND:
        case ELEM_OR:
        case ELEM_XOR:
        case ELEM_NOT:
        case ELEM_NEG:
        case ELEM_MOD:
            AppendIo(l->d.math.dest, IO_TYPE_GENERAL);
            break;

        case ELEM_FORMATTED_STRING:
            if(strlen(l->d.fmtdStr.var) > 0) {
                AppendIo(l->d.fmtdStr.var, IO_TYPE_UART_TX);
            }
            break;

        case ELEM_UART_SEND:
            AppendIo(l->d.uart.name, IO_TYPE_UART_TX);
            break;

        case ELEM_UART_RECV:
            AppendIo(l->d.uart.name, IO_TYPE_UART_RX);
            break;

        case ELEM_SET_PWM:
            AppendIo(l->d.setPwm.name, IO_TYPE_PWM_OUTPUT);
            break;

        case ELEM_CTU:
        case ELEM_CTD:
        case ELEM_CTC:
            AppendIo(l->d.counter.name, IO_TYPE_COUNTER);
            break;

        case ELEM_READ_ADC:
            AppendIo(l->d.readAdc.name, IO_TYPE_READ_ADC);
            break;

        case ELEM_SHIFT_REGISTER: {
            int i;
            for(int i = 0; i < l->d.shiftRegister.stages; i++) {
                char str[MAX_NAME_LEN+10];
                sprintf(str, "%s%d", l->d.shiftRegister.name, i);
                AppendIo(str, IO_TYPE_GENERAL);
            }
            break;
        }

        case ELEM_LOOK_UP_TABLE:
            AppendIo(l->d.lookUpTable.dest, IO_TYPE_GENERAL);
            break;

        case ELEM_PIECEWISE_LINEAR:
            AppendIo(l->d.piecewiseLinear.dest, IO_TYPE_GENERAL);
            break;

        case ELEM_PLACEHOLDER:
        case ELEM_COMMENT:
        case ELEM_SHORT:
        case ELEM_OPEN:
        case ELEM_MASTER_RELAY:
        case ELEM_ONE_SHOT_RISING:
        case ELEM_ONE_SHOT_FALLING:
        case ELEM_EQU:
        case ELEM_NEQ:
        case ELEM_GRT:
        case ELEM_GEQ:
        case ELEM_LES:
        case ELEM_LEQ:
        case ELEM_RES:
        case ELEM_PERSIST:
        case ELEM_RANGE:
        case ELEM_SERVO_MOVE:
        case ELEM_SERVO_HOME:
        case ELEM_SERVO_ENABLE:
        case ELEM_SERVO_JOG:
        case ELEM_SERVO_STOP:
        // ST_CALL：实参变量由其主元件登记；实例/内部变量由链接期展开产生，
        // 元件本身不产生 IO 表项。
        case ELEM_ST_CALL:
            break;

        default:
            oops();
    }
}

//-----------------------------------------------------------------------------
// Compare function to qsort() the I/O list. Group by type, then 
// alphabetically within each section.
//-----------------------------------------------------------------------------
static int CompareIo(const void *av, const void *bv)
{
    PlcProgramSingleIo *a = (PlcProgramSingleIo *)av;
    PlcProgramSingleIo *b = (PlcProgramSingleIo *)bv;

    if(a->type != b->type) {
        return a->type - b->type;
    }

    if(a->pin == NO_PIN_ASSIGNED && b->pin != NO_PIN_ASSIGNED) return  1;
    if(b->pin == NO_PIN_ASSIGNED && a->pin != NO_PIN_ASSIGNED) return -1;

    return strcmp(a->name, b->name);
}

//-----------------------------------------------------------------------------
// Wipe the I/O list and then re-extract it from the PLC program, taking
// care not to forget the pin assignments. Gets passed the selected item
// as an index into the list; modifies the list, so returns the new selected
// item as an index into the new list.
//-----------------------------------------------------------------------------
int IOList::GenerateIoList(int prevSel)
{
    int i, j;

    char selName[MAX_NAME_LEN];
    if(prevSel >= 0) {
        strcpy(selName, _plc->io.assignment[prevSel].name);
    }

    if(_ioSeenPreviouslyCount > MAX_IO_SEEN_PREVIOUSLY/2) {
        // flush it so there's lots of room, and we don't run out and
        // forget important things
        _ioSeenPreviouslyCount = 0;
    }
    
    // remember the pin assignments
    for(i = 0; i < _plc->io.count; i++) {
        AppendIoSeenPreviously(_plc->io.assignment[i].name,
            _plc->io.assignment[i].type, _plc->io.assignment[i].pin);
    }
    // wipe the list
    _plc->io.count = 0;
    // extract the new list so that it must be up to date
    for(i = 0; i < _plc->numRungs; i++) {
        ExtractNamesFromCircuit(ELEM_SERIES_SUBCKT, _plc->rungs[i]);
    }

    for(i = 0; i < _plc->io.count; i++) {
        if(_plc->io.assignment[i].type == IO_TYPE_DIG_INPUT ||
           _plc->io.assignment[i].type == IO_TYPE_DIG_OUTPUT ||
           _plc->io.assignment[i].type == IO_TYPE_READ_ADC)
        {
            for(int j = 0; j < _ioSeenPreviouslyCount; j++) {
                if(strcmp(_plc->io.assignment[i].name,
                    _ioSeenPreviously[j].name)==0)
                {
                    _plc->io.assignment[i].pin = _ioSeenPreviously[j].pin;
                    break;
                }
            }
        }
    }

    qsort(_plc->io.assignment, _plc->io.count, sizeof(PlcProgramSingleIo),
        CompareIo);

    if(prevSel >= 0) {
        for(i = 0; i < _plc->io.count; i++) {
            if(strcmp(_plc->io.assignment[i].name, selName)==0)
                break;
        }
        if(i < _plc->io.count)
            return i;
    }
    // no previous, or selected was deleted
    return -1;
}
static void ManageLineEndingIO(char* line)
{
    int charlen = strlen(line) - 2;
        if(line[charlen] == '\r')
        {
            line[charlen++] = '\n';
            line[charlen] = '\0';
        }
}
//-----------------------------------------------------------------------------
// Load the I/O list from a file. Since we are just loading pin assignments,
// put it into IoSeenPreviously so that it will get used on the next
// extraction.
//-----------------------------------------------------------------------------
BOOL IOList::LoadIoListFromFile(FILE *f)
{
    char line[80];
    char name[MAX_NAME_LEN];
    int pin;
    while(fgets(line, sizeof(line), f)) {
        ManageLineEndingIO(line);
        if(strcmp(line, "END\n")==0) {
            return TRUEQ;
        }
        // Don't internationalize this! It's the file format, not UI.
        if(sscanf(line, "    %s at %d", name, &pin)==2) {
            int type;
            switch(name[0]) {
                case 'X': type = IO_TYPE_DIG_INPUT; break;
                case 'Y': type = IO_TYPE_DIG_OUTPUT; break;
                case 'A': type = IO_TYPE_READ_ADC; break;
                default: oops();
            }
            AppendIoSeenPreviously(name, type, pin);
        }
    }
    return FALSEQ;
}

//-----------------------------------------------------------------------------
// Write the I/O list to a file. Since everything except the pin assignment
// can be extracted from the schematic, just write the Xs and Ys.
//-----------------------------------------------------------------------------
void IOList::SaveIoListToFile(FILE *f)
{
    int i;
    for(int i = 0; i < _plc->io.count; i++) {
        if(_plc->io.assignment[i].type == IO_TYPE_DIG_INPUT  ||
           _plc->io.assignment[i].type == IO_TYPE_DIG_OUTPUT ||
           _plc->io.assignment[i].type == IO_TYPE_READ_ADC)
        {
            // Don't internationalize this! It's the file format, not UI.
            fprintf(f, "    %s at %d\n", _plc->io.assignment[i].name,
                _plc->io.assignment[i].pin);
        }
    }
}
void IOList::ValueProc(double value, char* name)
{
    _simulate->SetSimulationVariable(name,value);
    _simulate->SimulateOneCycle(TRUEQ);
}
void IOList::ValueProcHex(const QString& vs, char* name)
{
    SWORD v=vs.toLongLong(nullptr,16);
    _simulate->SetSimulationVariable(name,v);
    _simulate->SimulateOneCycle(TRUEQ);
}
void IOList::ValueProcBin(const QString& vs, char* name)
{
    SWORD v=vs.toLongLong(nullptr,2);
    _simulate->SetSimulationVariable(name,v);
    _simulate->SimulateOneCycle(TRUEQ);
}
void IOList::ShowDisplayRenamePopup(char *name)
{
    auto display=_simulate->GetName(name);
    QDialog dialog;
    Qt::WindowFlags flags=Qt::Dialog;
    flags |=Qt::WindowCloseButtonHint;
    dialog.setWindowFlags(flags);
    dialog.setWindowTitle(tr("Rename"));
    auto layout=new QHBoxLayout(&dialog);
    QLabel* label=new QLabel(&dialog);
    label->setText(tr("Display"));
    QLineEdit* edit=new QLineEdit(&dialog);
    edit->setText(display);
    QObject::connect(edit,&QLineEdit::textChanged,
                     this,[&](const QString& value){
        _simulate->SetName(name,const_cast<char *>(value.toStdString().c_str()));
    });
    layout->addWidget(label);
    layout->addWidget(edit);
    dialog.setMaximumHeight(50);
    dialog.setMaximumWidth(300);
    Dialogs::Exec(&dialog);
}
void IOList::ShowValueSetPopup(char *name)
{
    SWORD currentVal = _simulate->GetSimulationVariable(name);
    QDialog dialog;
    Qt::WindowFlags flags=Qt::Dialog;
    flags |=Qt::WindowCloseButtonHint;
    dialog.setWindowFlags(flags);
    QHBoxLayout* layout=new QHBoxLayout(&dialog);
    QDoubleSpinBox* spin=new QDoubleSpinBox(&dialog);
    spin->setRange(-LLONG_MAX,LLONG_MAX);
    spin->setDecimals(0);
    QString na=name;
    na+=":";
    spin->setPrefix(na);
    spin->setValue(currentVal);
    QObject::connect(spin,static_cast<void(QDoubleSpinBox::*)(double)>(&QDoubleSpinBox::valueChanged),
                     this,[&](double value){
        ValueProc(value,name);
    });
    layout->addWidget(spin);
    Dialogs::Exec(&dialog);
}
void IOList::ShowValueSetPopupHex(char *name)
{
    SWORD currentVal = _simulate->GetSimulationVariable(name);
    QDialog dialog;
    Qt::WindowFlags flags=Qt::Dialog;
    flags |=Qt::WindowCloseButtonHint;
    dialog.setWindowFlags(flags);
    QHBoxLayout* layout=new QHBoxLayout(&dialog);
    QLineEdit* line=new QLineEdit(&dialog);
    line->setValidator(
new QRegularExpressionValidator(QRegularExpression("[0-9a-fA-F]+")));
    line->setText(QString::number(currentVal,16));
    QObject::connect(line,&QLineEdit::textChanged,
                     this,[&](const QString& value){
        ValueProcHex(value,name);
    });
    layout->addWidget(line);
    Dialogs::Exec(&dialog);
}
void IOList::ShowValueSetPopupBin(char *name)
{
    SWORD currentVal = _simulate->GetSimulationVariable(name);
    QDialog dialog;
    Qt::WindowFlags flags=Qt::Dialog;
    flags |=Qt::WindowCloseButtonHint;
    dialog.setWindowFlags(flags);
    QHBoxLayout* layout=new QHBoxLayout(&dialog);
    QLineEdit* line=new QLineEdit(&dialog);
    line->setValidator(
new QRegularExpressionValidator(QRegularExpression("[0-1]+")));
    line->setText(QString::number(currentVal,2));
    QObject::connect(line,&QLineEdit::textChanged,
                     this,[&](const QString& value){
        ValueProcBin(value,name);
    });
    layout->addWidget(line);
    Dialogs::Exec(&dialog);
}
//-----------------------------------------------------------------------------
// A little toolbar-style window that pops up to allow the user to set the
// simulated value of an ADC pin.
//-----------------------------------------------------------------------------
void IOList::ShowAnalogSliderPopup(char *name)
{
    SWORD currentVal = _simulate->GetAdcShadow(name);
    SWORD maxVal;
    if(_plc->mcu) {
        maxVal = _plc->mcu->adcMax;
    } else {
        maxVal = 1023;
    }
    if(maxVal == 0) {
        LdUtil::Error(Lang::Tr("No ADC or ADC not supported for selected micro."));
        return;
    }
    _analogSliderMain = UiPort::CreateWindowClient("I/O Pin",
        100, 100, 30, 100, _ioList);
    QVBoxLayout* AnalogSliderLayout = new QVBoxLayout(_analogSliderMain);
    _analogSliderMain->setWindowFlags(Qt::Popup);
    _analogSliderMain->setWindowTitle(Lang::Tr("I/O Pin"));
    
    _analogSliderTrackbar = new QSlider(_analogSliderMain);
    _analogSliderTrackbar->setMinimum(0);
    _analogSliderTrackbar->setMaximum(maxVal);
    _analogSliderTrackbar->setTickInterval((maxVal + 1)/8);
    _analogSliderTrackbar->setValue(currentVal);

    _analogSliderLabel = new QLabel(_analogSliderMain);
    char str[5];
    sprintf(str, "%d",currentVal);
    _analogSliderLabel->setText(str);
    AnalogSliderLayout->addWidget(_analogSliderTrackbar);
    AnalogSliderLayout->addWidget(_analogSliderLabel);
    QObject::connect(_analogSliderTrackbar,
        &QSlider::valueChanged,
                     this,[&](int value){
        AnalogSliderProc(value,name);
    }
        );
    Dialogs::Exec(_analogSliderMain);
    delete _analogSliderMain;
}
void IOList::ListView_RedrawItems(QTreeWidget* list, int min, int max)
{
    int IoListSelectionPoint;
    QTreeWidgetItem iter;
    QTreeWidgetItem* selection;
    selection = list->currentItem();
    IoListSelectionPoint =list->indexOfTopLevelItem(selection);
    NMHDRQ h;
    h.code = LVN_GETDISPINFOQ;
    h.TreeFrom = list;
    list->clear();
    h.TreeIter.clear();
    for(int i = 0; i < _plc->io.count; i++) {
        h.item.iItem = i;
        IoListProc(&h);
    }
    list->insertTopLevelItems(0, h.TreeIter);
    if(IoListSelectionPoint >= 0)
    {
        list->setCurrentItem(list->topLevelItem(IoListSelectionPoint));
    }

}
void IOList::AnalogSliderProc(int Value, char* name)
{
    char str[5];
    sprintf(str, "%d", Value);
    _analogSliderLabel->setText(str);
    SWORD v = _analogSliderTrackbar->value();
    _simulate->SetAdcShadow(name, v);
    _simulate->SimulateOneCycle(TRUEQ);
}

void IOList::MakeControls()
{
    QVBoxLayout* IoLayout = new QVBoxLayout(_ioDialog);
    UiPort::NiceFont(_ioDialog);
    
    _pinList = new QTreeWidget();
    _pinList->setHeaderLabel(Lang::Tr("Assign:"));
    UiPort::FixedFont(_pinList);
    _pinList->setFixedSize(125, 320);
    _buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok
        | QDialogButtonBox::Cancel, Qt::Vertical);

    IoLayout->addWidget(_pinList);
    IoLayout->addWidget(_buttonBox);
    QObject::connect(_pinList, &QTreeWidget::itemActivated,
                     _ioDialog, &QDialog::accept);
    QObject::connect(_buttonBox, SIGNAL(accepted()), _ioDialog, SLOT(accept()));
    QObject::connect(_buttonBox, SIGNAL(rejected()), _ioDialog, SLOT(reject()));
}
void IOList::ShowIoDialog(int item)
{
    if(!_plc->mcu) {
        UiPort::MessageBoxQ(
            Lang::Tr("No microcontroller has been selected. You must select a "
            "microcontroller before you can assign I/O pins.\r\n\r\n"
            "Select a microcontroller under the Settings menu and try "
            "again."), Lang::Tr("I/O Pin Assignment"), MB_OKQ, MB_ICONWARNINGQ);
        return;
    }

    if(_plc->mcu->whichIsa == ISA_ANSIC) {
        LdUtil::Error(Lang::Tr("Can't specify I/O assignment for ANSI C target; compile and "
            "see comments in generated source code."));
        return;
    }

    if(_plc->mcu->whichIsa == ISA_INTERPRETED) {
        LdUtil::Error(Lang::Tr("Can't specify I/O assignment for interpretable target; see "
            "comments in reference implementation of interpreter."));
        return;
    }

    if(_plc->io.assignment[item].name[0] != 'X' &&
       _plc->io.assignment[item].name[0] != 'Y' &&
       _plc->io.assignment[item].name[0] != 'A')
    {
        LdUtil::Error(Lang::Tr("Can only assign pin number to input/output pins (Xname or "
            "Yname or Aname)."));
        return;
    }

    if(_plc->io.assignment[item].name[0] == 'A' && _plc->mcu->adcCount == 0) {
        LdUtil::Error(Lang::Tr("No ADC or ADC not supported for this micro."));
        return;
    }

    if(strcmp(_plc->io.assignment[item].name+1, "new")==0) {
        LdUtil::Error(Lang::Tr("Rename I/O from default name ('%s') before assigning "
            "MCU pin."), _plc->io.assignment[item].name);
        return;
    }

    // We need the TOOLWINDOW style, or else the window will be forced to
    // a minimum width greater than our current width. And without the
    // APPWINDOW style, it becomes impossible to get the window back (by
    // Alt+Tab or taskbar).
    _ioDialog = UiPort::CreateWindowClient(Lang::Tr("I/O Pin"),
        100, 100, 107, 387, nullptr);
    
    MakeControls();
    QList<QTreeWidgetItem *> PinListItems;
    PinListItems.insert(0,new QTreeWidgetItem(
        QStringList(Lang::Tr("(no pin)"))));

    int i;
    for(i = 0; i < _plc->mcu->pinCount; i++) {
        int j;
        for(j = 0; j < _plc->io.count; j++) {
            if(j == item) continue;
            if(_plc->io.assignment[j].pin == _plc->mcu->pinInfo[i].pin) {
                goto cant_use_this_io;
            }
        }


        if(_plc->io.assignment[item].name[0] == 'A') {
            for(j = 0; j < _plc->mcu->adcCount; j++) {
                if(_plc->mcu->adcInfo[j].pin == _plc->mcu->pinInfo[i].pin) {
                    // okay; we know how to connect it up to the ADC
                    break;
                }
            }
            if(j == _plc->mcu->adcCount) {
                goto cant_use_this_io;
            }
        }

        char buf[40];
        if(_plc->mcu->pinCount <= 21) {
            sprintf(buf, "%3d   %c%c%d", _plc->mcu->pinInfo[i].pin,
                _plc->mcu->portPrefix, _plc->mcu->pinInfo[i].port,
                _plc->mcu->pinInfo[i].bit);
        } else {
            sprintf(buf, "%3d  %c%c%d", _plc->mcu->pinInfo[i].pin,
                _plc->mcu->portPrefix, _plc->mcu->pinInfo[i].port,
                _plc->mcu->pinInfo[i].bit);
        }
        PinListItems.append(new QTreeWidgetItem(
            QStringList(buf)));
        cant_use_this_io:;
    }
    _pinList->insertTopLevelItems(0, PinListItems);
    int ret = Dialogs::Exec(_ioDialog);
    switch(ret)
    {
        case QDialog::Accepted:
        {
            char pin[16];
            strncpy(pin,
                _pinList->currentItem()->text(0).toStdString().c_str(), 16);
            if(strcmp(pin, Lang::Tr("(no pin)"))==0) {
            int i;
            for(i = 0; i < _ioSeenPreviouslyCount; i++) {
                if(strcmp(_ioSeenPreviously[i].name,
                    _plc->io.assignment[item].name)==0)
                {
                    _ioSeenPreviously[i].pin = NO_PIN_ASSIGNED;
                }
            }
                _plc->io.assignment[item].pin = NO_PIN_ASSIGNED;
            } else {
                _plc->io.assignment[item].pin = atoi(pin);
                // Only one name can be bound to each pin; make sure that there's
                // not another entry for this pin in the IoSeenPreviously list,
                // that might get used if the user creates a new pin with that
                // name.
                int i;
                for(int i = 0; i < _ioSeenPreviouslyCount; i++) {
                    if(_ioSeenPreviously[i].pin == atoi(pin)) {
                        _ioSeenPreviously[i].pin = NO_PIN_ASSIGNED;
                    }
                }
            }
        }
        break;
        case  QDialog::Rejected:
        break;
    }
    DestroyWindow();
 
}
//-----------------------------------------------------------------------------
// Called in response to a notify for the listview. Handles click, text-edit
// operations etc., but also gets called to find out what text to display
// where (LPSTR_TEXTCALLBACK); that way we don't have two parallel copies of
// the I/O list to keep in sync.
//----------------------------------------------------------------  -------------
void IOList::IoListProc(NMHDRQ *h)
{
    QStringList StrL;
    int         item;
    switch(h->code) {
        case LVN_GETDISPINFOQ: {
            item = h->item.iItem;
            /// Don't confuse people by displaying bogus pin assignments
            /// for the C target.
            QString value;
            char *name = _plc->io.assignment[item].name;
            int type = _plc->io.assignment[item].type;
            /// case LV_IO_NAME:
            value = QString::fromStdString(name);
            StrL.insert(0,value);

            /// case LV_IO_DISPLAY:
            value=_simulate->DescribeForIoListDisplay(name);
            StrL.insert(1,value);

            /// case LV_IO_TYPE: 
            value = QString::fromStdString(
                LdUtil::IoTypeToString(_plc->io.assignment[item].type));
            StrL.insert(2,value);

            /// case LV_IO_STATE:
            value="";
            if(_simulate->IsInSimulateMode()) {
                value=_simulate->DescribeForIoList(name,type==IO_TYPE_VARIABLE_BIT);
            }
            StrL.insert(3,value);

            /// case LV_IO_PIN:
            value="";
            if(_simulate->IsInSimulateMode()) {
                value=_simulate->DescribeForIoListHex(name,type==IO_TYPE_VARIABLE_BIT);
            }
            StrL.insert(4,value);
            value="";
            if(_simulate->IsInSimulateMode()) {
                value=_simulate->DescribeForIoListBin(name,type==IO_TYPE_VARIABLE_BIT);
            }
            StrL.insert(5,value);
            h->TreeIter.insert(item,new QTreeWidgetItem(StrL));
            break;
        }
        case LVN_ITEMACTIVATEQ: {
            if(h->item.iSubItem==1){
                char *name = _plc->io.assignment[h->item.iItem].name;
                ShowDisplayRenamePopup(name);
                ListView_RedrawItems(h->TreeFrom,0,0);
            }else if(_simulate->IsInSimulateMode()&&!_simulate->IsAttached()) {
                char *name = _plc->io.assignment[h->item.iItem].name;
                int type = _plc->io.assignment[h->item.iItem].type;
                if(name[0] == 'X') {
                    _simulate->SimulationToggleContact(name);
                }else if(name[0] == 'A') {
                    ShowAnalogSliderPopup(name);
                }else if(type==IO_TYPE_GENERAL){
                    if(h->item.iSubItem<4){
                        ShowValueSetPopup(name);
                    }else if(h->item.iSubItem==4){
                        ShowValueSetPopupHex(name);
                    }else if(h->item.iSubItem==5){
                        ShowValueSetPopupBin(name);
                    }
                }
            }
            break;
        }
    }
}
IOList::IOList(PlcProgram* plc,Simulate* simulate,QTreeWidget* ioList):
    _plc(plc),_simulate(simulate),_ioList(ioList)
{
}

