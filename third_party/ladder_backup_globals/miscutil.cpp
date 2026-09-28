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
// Miscellaneous utility functions that don't fit anywhere else. IHEX writing,
// verified memory allocator, other junk.
//-----------------------------------------------------------------------------
#include "linuxUI.h"
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include "ldmicro.h"

// Allocate memory on a local heap
HANDLE MainHeap;


FontPtr MyNiceFont;
FontPtr MyFixedFont;

//-----------------------------------------------------------------------------
// printf-like debug function, to the Windows debug log.
//-----------------------------------------------------------------------------
void dbp(char *str, ...)
{
    va_list f;
    char buf[1024];
    va_start(f, str);
    vsprintf(buf, str, f);
    OutputDebugStringQ(buf);
    OutputDebugStringQ(_("\n"));
}

//-----------------------------------------------------------------------------
// Wrapper for AttachConsole that does nothing running under <WinXP, so that
// we still run (except for the console stuff) in earlier versions.
//-----------------------------------------------------------------------------
#define ATTACH_PARENT_PROCESS (static_cast<DWORD>-1) // defined in WinCon.h, but only if
                                          // _WIN32_WINNT >= 0x500
//-----------------------------------------------------------------------------
// Check the consistency of the heap on which all the PLC program stuff is
// stored.
//-----------------------------------------------------------------------------
void CheckHeap(char *file, int line)
{
    static unsigned int SkippedCalls;
    static SDWORD LastCallTime;
    SDWORD now = GetTickCountLD();

    if(SkippedCalls < 70 && (now - LastCallTime) < 20) {
        SkippedCalls++;
        return;
    }

    SkippedCalls = 0;
    LastCallTime = now;

}

//-----------------------------------------------------------------------------
// Like malloc/free, but memsets memory allocated to all zeros. Also TODO some
// checking and something sensible if it fails.
//-----------------------------------------------------------------------------
void *CheckMalloc(size_t n)
{
    void *p = HeapAllocQ(MainHeap, HEAP_ZERO_MEMORY, n);
    return p;
}
void CheckFree(void *p)
{
    HeapFreeQ(MainHeap, 0, p);
}

//-----------------------------------------------------------------------------
// For error messages to the user; printf-like, to a message box.
//-----------------------------------------------------------------------------
void Error(char *str, ...)
{
    va_list f;
    char buf[1024];
    va_start(f, str);
    vsprintf(buf, str, f);
    va_end(f);
}
void Error(const char *str, ...)
{
    va_list f;
    char buf[1024];
    va_start(f, str);
    vsprintf(buf, str, f);
    va_end(f);
}

//-----------------------------------------------------------------------------
// Create a window with a given client area.
//-----------------------------------------------------------------------------
QDialog* CreateWindowClient(QString windowName,
    int x, int y, int width, int height, QWidget* parent)
{
    QDialog* h = new QDialog(parent);
    Qt::WindowFlags flags=Qt::Dialog;
    flags |=Qt::WindowCloseButtonHint;
    h->setWindowFlags(flags);
    h->resize(width, height);
    h->setWindowTitle(windowName);
    return h;
}


//-----------------------------------------------------------------------------
// Set the font of a control to a pretty proportional font (typ. Tahoma).
//-----------------------------------------------------------------------------
void NiceFont(QWidget* h)
{
    QFont qtfont = h->font();
    qtfont.setPixelSize(MyNiceFont->nHeight - 3);
    qtfont.setFixedPitch(TRUEQ);
    qtfont.setStyle(
        MyNiceFont->fdwItalic ? QFont::StyleItalic : QFont::StyleNormal);
    qtfont.setWeight(
        MyNiceFont->fnWeight == FW_BOLDQ ? QFont::Bold : QFont::Normal);
    h->setFont(qtfont);
}

//-----------------------------------------------------------------------------
// Set the font of a control to a pretty fixed-width font (typ. Lucida
// Console).
//-----------------------------------------------------------------------------
void FixedFont(QWidget* h)
{
    QFont qtfont = h->font();
    qtfont.setPixelSize(MyFixedFont->nHeight - 3);
    qtfont.setFixedPitch(TRUEQ);
    qtfont.setStyle(
        MyFixedFont->fdwItalic ? QFont::StyleItalic : QFont::StyleNormal);
    qtfont.setWeight(
        MyFixedFont->fnWeight == FW_BOLDQ ? QFont::Bold : QFont::Normal);
    h->setFont(qtfont);
}

//void SetFont(QWidget* h, FontPtr f)
//{
//    QFont qtfont = h->font();
//    qtfont.setFamily(f->lpszFace);
//    qtfont.setPixelSize(f->nHeight - 3);
//    qtfont.setFixedPitch(TRUE);
//    qtfont.setStyle(f->fdwItalic ? QFont::StyleItalic : QFont::StyleNormal);
//    qtfont.setWeight(f->fnWeight == FW_BOLD ? QFont::Bold : QFont::Normal);
//    h->setFont(qtfont);
//}

//-----------------------------------------------------------------------------
// Create our dialog box class, used for most of the popup dialogs.
//-----------------------------------------------------------------------------
void MakeDialogBoxClass(void)
{
    MyNiceFont = CreateFontQ(16, 0, 0, FW_REGULARQ, FALSEQ, "Tahoma");

    MyFixedFont = CreateFontQ(14, 0, 0, FW_REGULARQ, FALSEQ, "Lucida Console");
}

void ReleaseFont(void)
{
    if(MyNiceFont!=nullptr){
        delete [] MyNiceFont->lpszFace;
        delete MyNiceFont;
    }
    if(MyFixedFont!=nullptr){
        delete [] MyFixedFont->lpszFace;
        delete MyFixedFont;
    }
}

//-----------------------------------------------------------------------------
// Map an I/O type to a string describing it. Used both in the on-screen
// list and when we write a text file to describe it.
//-----------------------------------------------------------------------------
char *IoTypeToString(int ioType)
{
    switch(ioType) {
        case IO_TYPE_DIG_INPUT:         return _("digital in"); 
        case IO_TYPE_DIG_OUTPUT:        return _("digital out"); 
        case IO_TYPE_INTERNAL_RELAY:    return _("int. relay"); 
        case IO_TYPE_TON:               return _("turn-on delay"); 
        case IO_TYPE_TOF:               return _("turn-off delay"); 
        case IO_TYPE_RTO:               return _("retentive timer"); 
        case IO_TYPE_COUNTER:           return _("counter"); 
        case IO_TYPE_GENERAL:           return _("general var"); 
        case IO_TYPE_VARIABLE_BIT:      return _("general var bit");
        default:                        return _("<corrupt!>");
    }
}
