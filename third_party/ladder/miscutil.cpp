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
#include <cstring>
#include <iostream>
#include <string>
#include <vector>
#include "ldmicro.h"
#include "ladderapp/common/TimeText.hpp"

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
    vsnprintf(buf, sizeof(buf), str, f);
    va_end(f);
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
//
// 节点代际号：中间码里的 INT_SIMULATE_* Op 携带**指向 ElemLeaf::poweredAfter 的
// 裸指针**。而工程重载（LoadProjectFromBuffer -> FreeEntireProgram）、撤销重做
// （PopProgramStack 整程序 memcpy 换入另一批 rungs）、增删改元件，都会释放并重建
// 节点 —— 旧中间码的指针随即悬空，重放时写的是已释放内存，画布涂色于是随机错乱
//（典型症状：常闭触点被取反画成"导通"，下游线圈反而暗着）。
// 这里在**分配/释放的唯一入口**自增一个进程级计数：Simulate 重放前比对
// GenerateIntermediateCode 时记下的值，一变就重编中间码，不去猜"到底有没有重载过"。
//
// 刻意做成进程级而不是挂在 PlcProgram / IntCodeBuilder 上：撤销栈的
// PushProgramStack/PopProgramStack 对 PlcProgram 是整体 memcpy，挂在里面的计数会被
// 一起回滚（换回一个"看起来没变"的旧代号），反而给出假的"仍然有效"判据。
// 挂在 IntCodeBuilder 上同理 —— 它与被指的那批节点同生共死。
// 进程级的粒度偏粗（改 A 页会让 B 页重编一次），但重编是纯函数、代价是每次一帧，
// 换来的正确性值得；真要收紧可退到按节点地址集合做指纹比对。
//-----------------------------------------------------------------------------
static unsigned long long g_nodeEpoch = 1;
unsigned long long UiPort::NodeEpoch()
{
    return g_nodeEpoch;
}
void UiPort::BumpNodeEpoch()
{
    g_nodeEpoch++;
}
void *UiPort::CheckMalloc(size_t n)
{
    BumpNodeEpoch();
    void *p = UiPort::HeapAllocQ(MainHeap, HEAP_ZERO_MEMORY, n);
    return p;
}
void UiPort::CheckFree(void *p)
{
    BumpNodeEpoch();
    UiPort::HeapFreeQ(MainHeap, 0, p);
}

//-----------------------------------------------------------------------------
// For error messages to the user; printf-like, to a message box.
//
// 诊断同时进 stderr 和一份可交接的采集表：WIN32 子系统里没人看 stderr，而
// 编辑器需要知道"这次编译到底报了什么"。Error 只采集，Fatal 额外置失败标志
// （见 ldmicro.h 里 LdUtil 的注释：判据是"继续产码是不是错程序"）。
//-----------------------------------------------------------------------------
namespace {
// 一条诊断 = 文本 + **坐标**。文本是给人看的，坐标是给上位机跳转用的：
// "这条错在第几级"只有产码期知道（见 LdUtil::SetDiagRung 的登记点），事后从
// 消息文本里反推名字/位置既不可靠也会随措辞变。rung = 0 表示与具体某一级无关
//（装载期/全局检查）。
struct DiagEntry {
    bool fatal{false};
    int rung{0};
    std::string text;
};
std::vector<DiagEntry>& DiagStore()
{
    static std::vector<DiagEntry> store;
    return store;
}
int& DiagRungCurrent()
{
    static int rung = 0;
    return rung;
}
bool& DiagFatal()
{
    static bool flag = false;
    return flag;
}
// 一个病态程序（例如按级数线性展开的移位寄存器）能造出海量诊断，按上限截断，
// 免得诊断表本身把内存吃掉。
constexpr size_t MAX_DIAGNOSTICS = 256;

void DiagAdd(bool fatal, const std::string& text)
{
    if(fatal) DiagFatal() = true;
    if(DiagStore().size() >= MAX_DIAGNOSTICS)
        return;
    DiagEntry e;
    e.fatal = fatal;
    e.rung = DiagRungCurrent();
    e.text = text;
    DiagStore().push_back(e);
    fprintf(stderr, "LdUtil::%s: %s\n", fatal ? "Fatal" : "Error", text.c_str());
}

// vsprintf 进定长栈缓冲是本类自己的溢出源（消息里带用户输入的名字），改 vsnprintf。
std::string DiagFormat(const char* str, va_list f)
{
    char buf[1024];
    vsnprintf(buf, sizeof(buf), str, f);
    return buf;
}
}

void LdUtil::Error(char *str, ...)
{
    va_list f;
    va_start(f, str);
    std::string text = DiagFormat(str, f);
    va_end(f);
    DiagAdd(false, text);
}
void LdUtil::Error(const char *str, ...)
{
    va_list f;
    va_start(f, str);
    std::string text = DiagFormat(str, f);
    va_end(f);
    DiagAdd(false, text);
}
// QString overload: takes tr()'s product directly, converts to UTF-8 and shares the char* path. The
// temporary QByteArray lives for the whole full expression (DiagFormat runs inside it); constData is safe.
void LdUtil::Error(QString str, ...)
{
    va_list f;
    va_start(f, str);
    std::string text = DiagFormat(str.toUtf8().constData(), f);
    va_end(f);
    DiagAdd(false, text);
}
void LdUtil::Fatal(const char *str, ...)
{
    va_list f;
    va_start(f, str);
    std::string text = DiagFormat(str, f);
    va_end(f);
    DiagAdd(true, text);
}
void LdUtil::Fatal(QString str, ...)
{
    va_list f;
    va_start(f, str);
    std::string text = DiagFormat(str.toUtf8().constData(), f);
    va_end(f);
    DiagAdd(true, text);
}
void LdUtil::SetDiagRung(int rung)
{
    DiagRungCurrent() = rung;
}
void LdUtil::CopyBack(char *dst, size_t cap, const char *src)
{
    if(dst == nullptr || cap == 0)
        return;
    if(src == nullptr) {
        dst[0] = '\0';
        return;
    }
    size_t n = strlen(src);
    if(n > cap - 1) {
        LdUtil::Error(Lang::Tr("Text too long (%d characters max), truncated: <%s>."),
                      static_cast<int>(cap - 1), src);
        n = cap - 1;
    }
    memcpy(dst, src, n);
    dst[n] = '\0';
}
void LdUtil::ResetDiagnostics()
{
    DiagStore().clear();
    DiagFatal() = false;
    DiagRungCurrent() = 0;
}
bool LdUtil::HasFatal()
{
    return DiagFatal();
}
const char *LdUtil::Diagnostics()
{
    static std::string text;
    text.clear();
    for(const auto& d : DiagStore()) {
        if(!text.empty()) text += '\n';
        if(d.fatal) text += "致命: ";
        text += d.text;
    }
    return text.c_str();
}
// 带坐标的诊断：每行 "rung\t致命\t文本"（rung 1 基，0 = 与某一级无关）。
// 与 Diagnostics() 同一份采集表，只是多带一列 —— 纯文本的那个接口保持原样，
// 别处（自检、老日志）还在按它解析。
const char *LdUtil::DiagnosticsEx()
{
    static std::string text;
    text.clear();
    for(const auto& d : DiagStore()) {
        if(!text.empty()) text += '\n';
        text += std::to_string(d.rung);
        text += '\t';
        text += d.fatal ? "1" : "0";
        text += '\t';
        text += d.text;
    }
    return text.c_str();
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
        UiPort::MyNiceFont = nullptr;
    }
    if(UiPort::MyFixedFont!=nullptr){
        delete [] UiPort::MyFixedFont->lpszFace;
        delete UiPort::MyFixedFont;
        UiPort::MyFixedFont = nullptr;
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

//-----------------------------------------------------------------------------
// 定时器整定值（PT）文本 → 微秒：标准时间格式 T#2s / T#200ms 的判据只留这一份
// （声明与三分支的口径见 intcode.h 的 LdTime）。单位上要紧的两点：
//   · 字面量走 common/TimeText 的**纳秒**入口再 /1000 —— 毫秒档会把 T#500us 截成 0，
//     而 0 微秒的定时器是"当拍即通"，静默错；
//   · 裸数字的口径由调用方给：元件字段里的是旧版本对话框写出的微秒值（"%f" 遗留），
//     属性对话框里新输入的按毫秒。前者既不按毫秒重算也不静默接受 —— 代码生成时报
//     一条诊断请用户改写成 T#… 形式，对话框一确认即自动升级成字面量。
//-----------------------------------------------------------------------------
namespace LdTime {
Kind Resolve(char *text, long long *us, std::string *err, bool bareIsMs)
{
    auto bad = [err](const std::string &why) {
        if(err != nullptr) *err = why;
        return Kind::Bad;
    };
    if(text == nullptr || text[0] == '\0')
        return bad(Lang::Tr("整定值为空：双击元件填延时（标准写法 T#2s / T#200ms）"));
    if(std::strchr(text, '#') != nullptr) {
        // 含 '#' 就一定是时长字面量（IEC 标识符里不可能有 '#'）：写错了当场点名，
        // 不退回"按变量名处理"—— 那只会换来一条无关的"未声明变量"。
        long long ns = 0;
        std::string why;
        if(!ladderapp::ParseTimeTextNs(text, &ns, &why))
            return bad(why + Lang::Tr("；标准写法如 T#2s / T#200ms / T#1.5s"));
        *us = ns / 1000;
        if(*us == 0)
            return bad(Lang::Tr("整定值小于 1 微秒：定时器按微秒整定，写不出这么短的时间"));
        return Kind::Literal;
    }
    if(!IntUtil::IsNumber(text)) return Kind::Name;
    if(IntUtil::IsRealNumber(text))
        return bad(Lang::Tr("实数常量不是合法整定值：小数请写成时长字面量（如 T#1.5s）"));
    *us = IntUtil::CheckMakeNumber(text);
    if(bareIsMs) *us *= 1000;   // 对话框输入按毫秒；元件字段里的旧值按微秒
    return Kind::BareNumber;
}

std::string Text(long long us)
{
    if(us % 1000 == 0)
        return "T#" + ladderapp::FormatTimeBody(ladderapp::TimeKind::Time, us / 1000);
    return "T#" + std::to_string(us) + "us";   // 亚毫秒：只有 us 档能无损写出来
}
} // namespace LdTime
