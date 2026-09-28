#ifndef __LINUX_UI__
#define __LINUX_UI__

/// includes
#include <QApplication>
#include <QWidget>
#include <QMenu>
#include <QMenuBar>
#include <QVBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QGroupBox>
#include <QSignalMapper>
#include <QKeyEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QMessageBox>
#include <QFileDialog>
#include <QStandardPaths>
#include <QPlainTextEdit>
#include <QRadioButton>
#include <QButtonGroup>
#include <QLineEdit>
#include <QPushButton>
#include <QDialogButtonBox>
#include <QRegularExpressionValidator>
#include <QCheckBox>
#include <QSlider>
#include <QDoubleSpinBox>
// #include <QtGui>
// #include <QSize>
// #include "freezeLD.h"
// #include "linuxLD.h"
#include <stdio.h>
#include <inttypes.h>
#include <string.h>
#include <stdlib.h>
#include "linuxLD.h"
// #include "ldmicroVC.h"

// 4000 ICON "ldmicro.ico"

constexpr bool TRUEQ = true;
constexpr bool FALSEQ = false;// Timer IDs associated with the main window.
constexpr int TIMER_BLINK_CURSORQ = 1;
constexpr int TIMER_SIMULATEQ = 2;/// Flags
/// message box
#define MB_OKQ              QMessageBox::Ok
#define MB_OKCANCELQ        QMessageBox::Ok | QMessageBox::Cancel
#define MB_YESNOQ           QMessageBox::Yes | QMessageBox::No
#define MB_YESNOCANCELQ     QMessageBox::Yes | QMessageBox::No | QMessageBox::Cancel

#define IDOKQ      QMessageBox::Ok
#define IDCANCELQ  QMessageBox::Cancel
#define IDYESQ     QMessageBox::Yes
#define IDNOQ      QMessageBox::No

#define MB_ICONERRORQ        QMessageBox::Critical
#define MB_ICONQUESTIONQ     QMessageBox::Question
#define MB_ICONWARNINGQ      QMessageBox::Warning
#define MB_ICONINFORMATIONQ  QMessageBox::Information

/// Scroll
constexpr int SB_LINEUPQ = 0x00000001;
constexpr int SB_PAGEUPQ = 0x00000002;
constexpr int SB_LINEDOWNQ = 0x00000004;
constexpr int SB_PAGEDOWNQ = 0x00000008;
constexpr int SB_TOPQ = 0x00000010;
constexpr int SB_BOTTOMQ = 0x00000020;
constexpr int SB_THUMBTRACKQ = 0x00000040;
constexpr int SB_THUMBPOSITIONQ = 0x00000080;/// UART terminal flags
constexpr int WM_GETTEXTQ = 0x00000001;
constexpr int WM_SETTEXTQ = 0x00000002;
constexpr int WM_SETTEXT_ENDQ = 0x00000004;/// List view flags
constexpr int LVN_ITEMACTIVATEQ = 0x00000001;
constexpr int LVN_GETDISPINFOQ = 0x00000002;/// Open/save file
#define OFN_PATHMUSTEXISTQ     0x00000001L
#define OFN_HIDEREADONLYQ      0x00000002L
#define OFN_OVERWRITEPROMPTQ   0x00000004L

/// PatBlt paint flags
#define PATINVERTQ 0x00000100L

/// Key masks
#define VK_TABQ Qt::Key_Tab

#define VK_DOWNQ  Qt::Key_Down
#define VK_UPQ    Qt::Key_Up
#define VK_LEFTQ  Qt::Key_Left
#define VK_RIGHTQ Qt::Key_Right

#define VK_NP_DOWNQ  Qt::Key_Down
#define VK_NP_UPQ    Qt::Key_Up
#define VK_NP_LEFTQ  Qt::Key_Left
#define VK_NP_RIGHTQ Qt::Key_Right

#define VK_RETURNQ  Qt::Key_Return
#define VK_ESCAPEQ  Qt::Key_Escape
#define VK_F5Q Qt::Key_F5
#define VK_F1Q Qt::Key_F1

#define VK_OEM_PLUSQ Qt::Key_Plus
#define VK_OEM_MINUSQ Qt::Key_Minus
#define VK_OEM_PERIODQ Qt::Key_Period
#define VK_OEM_COMMAQ Qt::Key_Comma

#define VK_DELETEQ Qt::Key_Delete
#define VK_NP_DELETEQ Qt::Key_Delete

#define VK_OEM_1Q Qt::Key_Colon     // GDK_KEY_semicolon
#define VK_OEM_2Q Qt::Key_Question  // GDK_KEY_slash
#define VK_OEM_5Q Qt::Key_Backslash // GDK_KEY_bar

/// Window brushes
#define BS_SOLIDQ       0x00000001L
#define BS_HOLLOWQ      0x00000002L
#define BLACK_BRUSHQ    0x00000004L
#define WHITE_BRUSHQ    0x00000008L
#define GRAY_BRUSHQ    0x00000010L
#define LTGRAY_BRUSHQ   0x00000020L
#define DKGRAY_BRUSHQ   0x00000040L

extern const ColorReferanceQ BLACK_BR;
extern const ColorReferanceQ WHITE_BR;
extern const ColorReferanceQ GRAY_BR;
extern const ColorReferanceQ LTGRAY_BR;
extern const ColorReferanceQ DKGRAY_BR;

/// Font flags
#define FW_REGULARQ   0x00000001L
#define FW_BOLDQ      0x00000002L

/// EnableMenuItem variables
extern const UINT MF_ENABLEDQ;
extern const UINT MF_GRAYEDQ;
extern const UINT MF_CHECKEDQ;
extern const UINT MF_UNCHECKEDQ;

/// Accelerators (keyboard shortcuts)
extern QGroupBox*       CursorObject;

/// ListStore
extern QWidget* view;


/// Structures
struct OPENFILENAMEQ {
    DWORD         lStructSize;
    QWidget*          parentWindow;
    char*       lpstrFile;
    const char*        lpstrFilter;
    DWORD         nMaxFile;
    const char*       lpstrTitle;
    DWORD         Flags;
    const char*        lpstrDefExt;
};

struct TimerRecordQ {
    BOOL (*pfun)(BOOL);
    UINT  ufID;
    UINT  utID;
};

/******************************************************************
Class to create slots for signals

*******************************************************************/
/// Variables
extern ColorReferanceQ HdcCurrentTextColor;
extern std::vector<TimerRecordQ> timerRecords;
/// functions
BOOL GetFocusQ(QWidget* window);

ColorReferanceQ RGBQ(
    int red, 
    int green, 
    int blue);

int MessageBoxQ(
    QString message,
    QString title,
    UINT  mFlags,
    UINT  iFlags);

BOOL GetSaveFileNameQ(OPENFILENAMEQ *ofn);

BOOL GetOpenFileNameQ(OPENFILENAMEQ *ofn);

void EnableMenuItemQ(
    MenuPtr MenuName,
    QAction* MenuItem, 
    UINT  CheckEnabledItem);

void EnableMenuItemQ(
    MenuPtr MenuName,
    MenuPtr MenuItem,
    UINT  CheckEnabledItem);

void CheckMenuItemQ(
    MenuPtr MenuName,
    QAction* MenuItem, 
    UINT  Check);

HANDLE GetStockObjectQ(int fnObject);

void SelectObjectQ(
    PainterPtr hcr,
    FontPtr hfont);

ColorPtr CreateBrushIndirectQ(BrushLogPtr plb);

FontPtr CreateFontQ(
    int     nHeight,
    int     nWidth,
    int     nOrientation,
    int     fnWeight,
    DWORD   fdwItalic,
    const char* lpszFace);

void SetBkColorQ(
    QWidget*     widget,
    PainterPtr    hcr,
    ColorReferanceQ bkCol);

void SetTextColorQ(
    PainterPtr    hcr,
    ColorReferanceQ color);

void TextOutQ(
    QWidget*    hwnd,
    PainterPtr   hcr,
    int     nXStart,
    int     nYStart,
    const char* lpString,
    int     cchString);

ColorReferanceQ GetTextColorQ(PainterPtr Hdc);


int FillRectQ(
    PainterPtr        hDC,
    const QRect   *lprc,
    ColorPtr       hbr);
using SWORD = signed long long;
constexpr int MAX_NAME_LEN = 128;
constexpr int MAX_COMMENT_LEN = 384;
constexpr int MAX_LOOK_UP_TABLE_LEN = 60;
#endif
