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
#include <QDialog>
#include <QScreen>
#include <stdio.h>
#include <stdlib.h>
#include <iostream>
#include "ldmicro.h"

// Allocate memory on a local heap
static HANDLE MainHeap = nullptr;


FontPtr UiPort::MyNiceFont;
FontPtr UiPort::MyFixedFont;

//-----------------------------------------------------------------------------
// printf-like debug function, to the Windows debug log.
//-----------------------------------------------------------------------------
void LdUtil::dbp(char *str, ...)
{
    va_list f;
    char buf[1024];
    va_start(f, str);
    vsprintf(buf, str, f);
    UiPort::OutputDebugStringQ(buf);
    UiPort::OutputDebugStringQ(Lang::Tr("\n"));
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
void UiPort::CheckHeap(char *file, int line)
{
    static unsigned int SkippedCalls;
    static SDWORD LastCallTime;
    SDWORD now = UiPort::GetTickCountLD();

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
void *UiPort::CheckMalloc(size_t n)
{
    void *p = UiPort::HeapAllocQ(MainHeap, HEAP_ZERO_MEMORY, n);
    return p;
}
void UiPort::CheckFree(void *p)
{
    UiPort::HeapFreeQ(MainHeap, 0, p);
}

//-----------------------------------------------------------------------------
// For error messages to the user; printf-like, to a message box.
//-----------------------------------------------------------------------------
void LdUtil::Error(char *str, ...)
{
    va_list f;
    char buf[1024];
    va_start(f, str);
    vsprintf(buf, str, f);
    va_end(f);
    // 原移植版把消息丢弃了，导致 oops() 静默退出；这里补上 stderr 输出
    fprintf(stderr, "LdUtil::Error: %s", buf);
}
void LdUtil::Error(const char *str, ...)
{
    va_list f;
    char buf[1024];
    va_start(f, str);
    vsprintf(buf, str, f);
    va_end(f);
    fprintf(stderr, "LdUtil::Error: %s", buf);
}

//-----------------------------------------------------------------------------
// Create a window with a given client area.
//-----------------------------------------------------------------------------
QDialog* UiPort::CreateWindowClient(QString windowName,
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


QDialogButtonBox* UiPort::MakeDialogButtons(QWidget* parent)
{
    auto* box = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                     Qt::Horizontal, parent);
    box->button(QDialogButtonBox::Ok)->setText(QObject::tr("OK"));
    box->button(QDialogButtonBox::Cancel)->setText(QObject::tr("Cancel"));
    box->button(QDialogButtonBox::Ok)->setDefault(true);
    return box;
}

void UiPort::FitDialog(QDialog* dlg, int minWidth)
{
    if(dlg == nullptr)
        return;
    if(minWidth > 0)
        dlg->setMinimumWidth(minWidth);
    dlg->adjustSize();
    // 内容比屏幕还高（ST_CALL 形参多的 POU）时按可用高度收，别顶出屏幕
    const QScreen* sc = dlg->screen();
    if(sc == nullptr)
        return;
    const QRect avail = sc->availableGeometry();
    if(dlg->height() > avail.height() - 80)
        dlg->resize(dlg->width(), qMax(200, avail.height() - 80));
}

//-----------------------------------------------------------------------------
// Set the font of a control to a pretty proportional font (typ. Tahoma).
//-----------------------------------------------------------------------------
void UiPort::NiceFont(QWidget* h)
{
    QFont qtfont = h->font();
    qtfont.setPixelSize(UiPort::MyNiceFont->nHeight - 3);
    qtfont.setFixedPitch(TRUEQ);
    qtfont.setStyle(
        UiPort::MyNiceFont->fdwItalic ? QFont::StyleItalic : QFont::StyleNormal);
    qtfont.setWeight(
        UiPort::MyNiceFont->fnWeight == FW_BOLDQ ? QFont::Bold : QFont::Normal);
    h->setFont(qtfont);
}

//-----------------------------------------------------------------------------
// Set the font of a control to a pretty fixed-width font (typ. Lucida
// Console).
//-----------------------------------------------------------------------------
void UiPort::FixedFont(QWidget* h)
{
    QFont qtfont = h->font();
    qtfont.setPixelSize(UiPort::MyFixedFont->nHeight - 3);
    qtfont.setFixedPitch(TRUEQ);
    qtfont.setStyle(
        UiPort::MyFixedFont->fdwItalic ? QFont::StyleItalic : QFont::StyleNormal);
    qtfont.setWeight(
        UiPort::MyFixedFont->fnWeight == FW_BOLDQ ? QFont::Bold : QFont::Normal);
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
void UiPort::MakeDialogBoxClass(void)
{
    if(UiPort::MyNiceFont!=nullptr)
        return;  // 全局字体进程内只建一次（多实例 MainControl 共享）

    UiPort::MyNiceFont = UiPort::CreateFontQ(16, 0, 0, FW_REGULARQ, FALSEQ, "Tahoma");

    UiPort::MyFixedFont = UiPort::CreateFontQ(14, 0, 0, FW_REGULARQ, FALSEQ, "Lucida Console");
}

void UiPort::ReleaseFont(void)
{
    if(UiPort::MyNiceFont!=nullptr){
        delete [] UiPort::MyNiceFont->lpszFace;
        delete UiPort::MyNiceFont;
    }
    if(UiPort::MyFixedFont!=nullptr){
        delete [] UiPort::MyFixedFont->lpszFace;
        delete UiPort::MyFixedFont;
    }
}

//-----------------------------------------------------------------------------
// Map an I/O type to a string describing it. Used both in the on-screen
// list and when we write a text file to describe it.
//-----------------------------------------------------------------------------
char *LdUtil::IoTypeToString(int ioType)
{
    switch(ioType) {
        case IO_TYPE_DIG_INPUT:         return Lang::Tr("digital in"); 
        case IO_TYPE_DIG_OUTPUT:        return Lang::Tr("digital out"); 
        case IO_TYPE_INTERNAL_RELAY:    return Lang::Tr("int. relay"); 
        case IO_TYPE_TON:               return Lang::Tr("turn-on delay"); 
        case IO_TYPE_TOF:               return Lang::Tr("turn-off delay"); 
        case IO_TYPE_RTO:               return Lang::Tr("retentive timer"); 
        case IO_TYPE_COUNTER:           return Lang::Tr("counter"); 
        case IO_TYPE_GENERAL:           return Lang::Tr("general var"); 
        case IO_TYPE_VARIABLE_BIT:      return Lang::Tr("general var bit");
        default:                        return Lang::Tr("<corrupt!>");
    }
}
