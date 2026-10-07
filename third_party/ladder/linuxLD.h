#ifndef __LINUX_LD__
#define __LINUX_LD__
#include "linuxUI.h"
#include <ctype.h>
#include <vector>
#include <math.h>
#include <algorithm>
#include <QAction>
#include <QToolBar>
#include <QTreeWidget>
#include <QSplitter>
#include <Qt>
#include <iostream>
/// common windows referances for linux
/// definitions
constexpr int MAX_PATH = 256;/// CALLBACK or __stdcall os defined empty
#define CALLBACK
#define CONST const

/// Meamory flags
constexpr int HEAP_ZERO_MEMORY = 0x00000008;/// Image loading flags
constexpr int IMAGE_ICON = 1;
constexpr const char* LDMICRO_ICON = ":/ldmicro.ico";
#define LDLANG_EN
/// Typedefs
//typedef int64_t __int64;
#ifndef _MSC_VER
using BOOL = bool;
using BYTE = unsigned char;
using WORD = unsigned short;
using DWORD = unsigned int;
using UINT = unsigned int;
using LONG = long;
using WCHAR = wchar_t;
using CHAR = char;
using LPCWSTR = CONST WCHAR *;
typedef CONST CHAR *LPCSTR; /// should be __nullterminated
using ATOM = WORD;
#undef UNICODE
#ifdef UNICODE
 typedef LPCWSTR LPCTSTR; 
#else
 typedef LPCSTR LPCTSTR;
#endif

using LPWSTR = WCHAR *;
using LPSTR = CHAR *;
#ifdef UNICODE
 typedef LPWSTR LPTSTR;
#else
 typedef LPSTR LPTSTR;
#endif
 /// Check if system is x64 or x86
#if defined(__UNIX64)
 typedef uint64_t UINT_PTR;
#else
 typedef unsigned int UINT_PTR;
#endif

 typedef UINT_PTR WPARAM;

#if defined(__UNIX64)
 typedef __int64_t LONG_PTR;
#else
 typedef long LONG_PTR;
#endif

 typedef LONG_PTR LPARAM;
 typedef LONG_PTR LRESULT;
#else
#include <Windows.h>
#endif
using SIZE_T = size_t;
using PVOID = void *;
using LPVOID = void *;
using HANDLE = PVOID;
using TreeLists = QList<QTreeWidgetItem *>;
using MenuPtr = QMenu*;
using PainterPtr = QPainter*;
/// Classes
class ColorReferanceQ : public QColor {
    public:
    ColorReferanceQ()
    {
        this->setRgb(0,0,0);
    }

    ColorReferanceQ(int r, int g, int b)
    {
        this->setRgb(r,g,b);
    }

    // ---- 从 QColor 取值 ----
    // 本类继承 QColor，但一旦在类内声明了任何赋值运算符，编译器就不再为它
    // 生成"从基类赋值"的路径；而隐式生成的拷贝赋值还会隐藏 QColor::operator=。
    // 结果就是 `ref = someQColor;`（编辑器把配色表推给画布时到处都是）编不过，
    // 调用方只能手工拆 RGB。这里显式补上构造与赋值，语义与 QColor 一致（含
    // alpha），既有代码不受影响。
    ColorReferanceQ(const QColor& c) : QColor(c) {}
    ColorReferanceQ& operator=(const QColor& c)
    {
        QColor::operator=(c);
        return *this;
    }

    bool operator== (ColorReferanceQ& arg1)
    {
        if( (arg1.red() == this->red()) &&
            (arg1.green() == this->green()) &&
            (arg1.blue() == this->blue()) )
            return true;
        else
            return false;
    }

};
using ColorPtr = ColorReferanceQ*;

/// Structures
struct HeapRecordChunck {
    PVOID Chunck;
    SIZE_T dwSize;
};

struct HeapRecord {
    PVOID hHeap;
    DWORD HeapID;
    std::vector<HeapRecordChunck> Element;
    SIZE_T dwMaximumSize;
    SIZE_T dwSize;
    SIZE_T dwAllocatedSizeOffset;
};
struct SCROLLINFOQ {
    UINT cbSize;
    UINT fMask;
    int  nMin;
    int  nMax;
    UINT nPage;
    int  nPos;
    int  nTrackPos;
};
using LPCSCROLLINFOQ = SCROLLINFOQ*;

struct LVITEMQ {
    UINT   mask;
    int    iItem;
    int    iSubItem;
    const char* pszText;
};
using LPLVITEMQ = LVITEMQ*;
struct NMHDRQ {
    QTreeWidget*    TreeFrom;
    TreeLists  TreeIter;
    UINT     code;
    LVITEMQ item;
};
struct FontReferance {
    int     nHeight;
    int     nWidth;
    int     nOrientation;
    int     fnWeight;
    DWORD   fdwItalic;
    char* lpszFace;
};
using FontPtr = FontReferance*;

struct BrushLog {
  UINT      lbStyle;
  ColorReferanceQ  lbColor;
};
using BrushLogPtr = BrushLog*;
#ifndef _MSC_VER
struct RECT {
  LONG left;
  LONG top;
  LONG right;
  LONG bottom;
};
using PRECT = RECT*;
#endif
struct SimpleDialogData {
    UINT uflag;
    int boxes;
    char **dests;
    char *str1;
    char *str2;
    char *str3;
    int *num1;
    int *num2;
};

// 堆/调试输出/计时等平台函数已收编入 UiPort（见 linuxUI.h）
#endif
