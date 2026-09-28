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
#define MAX_PATH 256
/// CALLBACK or __stdcall os defined empty
#define CALLBACK
#define CONST const

/// Meamory flags
#define HEAP_ZERO_MEMORY 0x00000008

/// Image loading flags
#define IMAGE_ICON      1
#define LDMICRO_ICON    ":/ldmicro.ico"
#define LDLANG_EN
/// Typedefs
//typedef int64_t __int64;
#ifndef _MSC_VER
typedef bool BOOL;
typedef unsigned char BYTE;
typedef unsigned short WORD;
typedef unsigned int DWORD;
typedef unsigned int UINT;
typedef long LONG;
typedef wchar_t WCHAR;
typedef char CHAR;

typedef CONST WCHAR *LPCWSTR;
typedef CONST CHAR *LPCSTR; /// should be __nullterminated
typedef WORD ATOM;
#undef UNICODE
#ifdef UNICODE
 typedef LPCWSTR LPCTSTR; 
#else
 typedef LPCSTR LPCTSTR;
#endif

typedef WCHAR *LPWSTR;
typedef CHAR *LPSTR;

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
typedef size_t SIZE_T;
typedef void *PVOID;
typedef void *LPVOID;
typedef PVOID HANDLE;
typedef QList<QTreeWidgetItem *>  TreeLists;
typedef QMenu*      MenuPtr;
typedef QPainter*   PainterPtr;

/// Classes
typedef class tagColor: public QColor{
    public:
    tagColor()
    {
        this->setRgb(0,0,0);
    }

    tagColor(int r, int g, int b)
    {
        this->setRgb(r,g,b);
    }

    bool operator== (tagColor& arg1)
    {
        if( (arg1.red() == this->red()) &&
            (arg1.green() == this->green()) &&
            (arg1.blue() == this->blue()) )
            return true;
        else
            return false;
    }

} ColorReferanceQ, *ColorPtr;

/// Structures
typedef struct HeapRecordChunckTag{
    PVOID Chunck;
    SIZE_T dwSize;
} HeapRecordChunck;

typedef struct HeapRecordTag{
    PVOID hHeap;
    DWORD HeapID;
    std::vector<HeapRecordChunck> Element;
    SIZE_T dwMaximumSize;
    SIZE_T dwSize;
    SIZE_T dwAllocatedSizeOffset;
} HeapRecord;
typedef struct tagSCROLLINFOQ {
    UINT cbSize;
    UINT fMask;
    int  nMin;
    int  nMax;
    UINT nPage;
    int  nPos;
    int  nTrackPos;
} SCROLLINFOQ, *LPCSCROLLINFOQ;

typedef struct {
    UINT   mask;
    int    iItem;
    int    iSubItem;
    const char* pszText;
} LVITEMQ, *LPLVITEMQ;
typedef struct tagNMHDRQ {
    QTreeWidget*    TreeFrom;
    TreeLists  TreeIter;
    UINT     code;
    LVITEMQ item;
} NMHDRQ;
typedef struct FontTag {
    int     nHeight;
    int     nWidth;
    int     nOrientation;
    int     fnWeight;
    DWORD   fdwItalic;
    char* lpszFace;
} FontReferance,*FontPtr;

typedef struct tagBrushLog {
  UINT      lbStyle;
  ColorReferanceQ  lbColor;
} BrushLog, *BrushLogPtr;
#ifndef _MSC_VER
typedef struct _RECT {
  LONG left;
  LONG top;
  LONG right;
  LONG bottom;
} RECT, *PRECT;
#endif
typedef struct SimpleDialogDataTag {
    UINT uflag;
    int boxes;
    char **dests;
    char *str1;
    char *str2;
    char *str3;
    int *num1;
    int *num2;
} SimpleDialogData;

/// Variables
extern std::vector<HeapRecord> HeapRecorder;
using namespace std;
/// Functions
HANDLE HeapCreateQ(
    DWORD  flOptions,
    SIZE_T dwInitialSize,
    SIZE_T dwMaximumSize);

LPVOID HeapAllocQ(
    HANDLE hHeap,
    DWORD  dwFlags,
    SIZE_T dwBytes);

BOOL HeapFreeQ(
    HANDLE hHeap,
    DWORD  dwFlags,
    LPVOID lpMem);

/// functions to be ported
void OutputDebugStringQ(char*);
double GetTickCountLD(void);
#endif
