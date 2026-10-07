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

/// Font flags
#define FW_REGULARQ   0x00000001L
#define FW_BOLDQ      0x00000002L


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
/// Win32→Qt 移植层：平台相关的函数与状态全部收口于此（原全局函数/全局变量）。
/// 保留原 Q 后缀函数名以避开 Windows.h 的同名宏。
class UiPort {
public:
    UiPort() = delete;
    /// 画刷 / 菜单项标志 / 当前文字颜色（原全局变量）
    static const ColorReferanceQ BLACK_BR;
    static const ColorReferanceQ WHITE_BR;
    static const ColorReferanceQ GRAY_BR;
    static const ColorReferanceQ LTGRAY_BR;
    static const ColorReferanceQ DKGRAY_BR;
    static const UINT MF_ENABLEDQ;
    static const UINT MF_GRAYEDQ;
    static const UINT MF_CHECKEDQ;
    static const UINT MF_UNCHECKEDQ;
    static ColorReferanceQ HdcCurrentTextColor;
    static FontPtr MyNiceFont;
    static FontPtr MyFixedFont;
    /// 窗口 / 焦点 / 消息框 / 文件对话框
    static BOOL GetFocusQ(QWidget* window);
    static int MessageBoxQ(QString message, QString title, UINT mFlags, UINT iFlags);
    static BOOL GetSaveFileNameQ(OPENFILENAMEQ *ofn);
    static BOOL GetOpenFileNameQ(OPENFILENAMEQ *ofn);
    /// 菜单
    static void EnableMenuItemQ(MenuPtr MenuName, QAction* MenuItem, UINT CheckEnabledItem);
    static void EnableMenuItemQ(MenuPtr MenuName, MenuPtr MenuItem, UINT CheckEnabledItem);
    static void CheckMenuItemQ(MenuPtr MenuName, QAction* MenuItem, UINT Check);
    static void SetMenuBackgroundBlur(QMenu* menu);
    /// 绘图 / 字体
    static ColorReferanceQ RGBQ(int red, int green, int blue);
    static HANDLE GetStockObjectQ(int fnObject);
    static void SelectObjectQ(PainterPtr hcr, FontPtr hfont);
    static ColorPtr CreateBrushIndirectQ(BrushLogPtr plb);
    static FontPtr CreateFontQ(int nHeight, int nWidth, int nOrientation,
        int fnWeight, DWORD fdwItalic, const char* lpszFace);
    static void SetBkColorQ(QWidget* widget, PainterPtr hcr, ColorReferanceQ bkCol);
    static void SetTextColorQ(PainterPtr hcr, ColorReferanceQ color);
    static void TextOutQ(QWidget* hwnd, PainterPtr hcr, int nXStart, int nYStart,
        const char* lpString, int cchString);
    static ColorReferanceQ GetTextColorQ(PainterPtr Hdc);
    static int FillRectQ(PainterPtr hDC, const QRect *lprc, ColorPtr hbr);
    static void NiceFont(QWidget* h);
    static void FixedFont(QWidget* h);
    static void MakeDialogBoxClass(void);
    static void ReleaseFont(void);
    /// 带客户区尺寸的对话框窗口创建
    static QDialog* CreateWindowClient(QString windowName,
        int x, int y, int width, int height, QWidget* parent);
    /// 对话框标准按钮：横排「确定 / 取消」（按钮挤成一条、英文文案的根源在此）
    static QDialogButtonBox* MakeDialogButtons(QWidget* parent);
    /// 对话框收尾：按布局算出的内容尺寸自适应（控件建完、Exec 之前调用），
    /// minWidth 给长标签留底线；内容高于屏幕时按屏幕高度收
    static void FitDialog(QDialog* dlg, int minWidth);
    /// 堆（校验分配器，实现见 miscutil.cpp）
    static HANDLE HeapCreateQ(DWORD flOptions, SIZE_T dwInitialSize, SIZE_T dwMaximumSize);
    static LPVOID HeapAllocQ(HANDLE hHeap, DWORD dwFlags, SIZE_T dwBytes);
    static BOOL HeapFreeQ(HANDLE hHeap, DWORD dwFlags, LPVOID lpMem);
    static void CheckHeap(char *file, int line);
    static void *CheckMalloc(size_t n);
    static void CheckFree(void *p);
    /// 梯形图节点代际号（进程级单调计数，见 miscutil.cpp 的实现与用途）
    static unsigned long long NodeEpoch();
    /// 节点代际号自增：每次 CheckMalloc / CheckFree 都会调，勿另找地方记
    static void BumpNodeEpoch();
    /// 其它平台服务
    static void OutputDebugStringQ(char* str);
    static double GetTickCountLD(void);
};
using SWORD = signed long long;
constexpr int MAX_NAME_LEN = 128;
constexpr int MAX_COMMENT_LEN = 384;
constexpr int MAX_LOOK_UP_TABLE_LEN = 60;
#endif
