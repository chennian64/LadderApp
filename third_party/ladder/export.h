#ifndef EXPORT_H
#define EXPORT_H
#include <QtCore/qglobal.h>
#if defined(LD_LIBRARY)
#  define LD_EXPORT Q_DECL_EXPORT
#else
#  define LD_EXPORT Q_DECL_IMPORT
#endif
using LD_HANDLE = void*;
typedef int (*ShowCallback)(void* ptr,void* menu);
typedef void (*SaveCallback)(const char* json);
typedef void (*MenuBackgroudCallback)(void* menu);
typedef int (*MessageBoxCallback)(char* message, char* title, unsigned int mFlags, unsigned int iFlags);
// 对话框外观钩子：参数为 QDialog*。编辑器注册后，库内所有经 Dialogs::Exec 弹出
// 的模态对话框在 exec 前统一装上与主窗口一致的自绘标题栏（MDialog 同款外观）。
typedef void (*DialogChromeCallback)(void* dlg);
extern "C"{
    LD_EXPORT LD_HANDLE InitRunLadder(const char* ladder);
    LD_EXPORT void ExitRunLadder(LD_HANDLE handle);
    LD_EXPORT void RunLadder(LD_HANDLE handle);
    LD_EXPORT void DetachShow(LD_HANDLE handle);
    LD_EXPORT void AttachShow(LD_HANDLE handle,ShowCallback callback);
    LD_EXPORT char* ShowEditor(const char* ladder,int& size,ShowCallback callback);
    LD_EXPORT char* SaveToBuffer(LD_HANDLE handle,int& size);
    LD_EXPORT long long GetVariable(LD_HANDLE handle,const char* name);
    LD_EXPORT bool GetBit(LD_HANDLE handle,const char* name);
    LD_EXPORT void SetVariable(LD_HANDLE handle,const char* name,long long v);
    LD_EXPORT void SetBit(LD_HANDLE handle,const char* name,bool v);
    LD_EXPORT void SetDisplay(LD_HANDLE handle,const char* name,const char* display);
    LD_EXPORT void SetMessageboxCallback(MessageBoxCallback mb);
    LD_EXPORT void SetDialogChromeCallback(DialogChromeCallback cb);
    LD_EXPORT void SetMenuBackgroundCallback(MenuBackgroudCallback callback);
    LD_EXPORT void SetSaveCallback(SaveCallback saveCallback);
    // 把梯形图源程序 JSON 编译为 IR JSON（ops + 符号表），供 Runtime（无 Qt）解释执行。
    // cycleUs 为扫描周期（微秒），<=0 时使用 JSON 内的 Cycle 值，仍无效则取 1000。
    // 返回 new[] 分配的 UTF-8 JSON 文本，用 FreeString 释放；失败返回 nullptr。
    LD_EXPORT char* CompileLadderToIR(const char* ladderJson,int cycleUs);
    LD_EXPORT void FreeString(char* p);
}
#endif // EXPORT_H
