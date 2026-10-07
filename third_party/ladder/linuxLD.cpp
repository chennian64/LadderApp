#include "linuxUI.h"
#include <iostream>
#ifdef _MSC_VER
#include <windows.h>
#else
#include <time.h>
#endif
static std::vector<HeapRecord> HeapRecords;

HANDLE UiPort::HeapCreateQ(DWORD  flOptions, SIZE_T dwInitialSize, SIZE_T dwMaximumSize)
{
    HANDLE hHeap = nullptr;
    HeapRecord hHeapRecord;
    hHeapRecord.dwMaximumSize = dwMaximumSize;
    // hHeap = malloc(dwInitialSize);

    if (hHeap == nullptr)
        return nullptr;
    
    hHeapRecord.dwSize = dwInitialSize;
    hHeapRecord.hHeap = hHeap;
    hHeapRecord.dwAllocatedSizeOffset = 0;
    hHeapRecord.HeapID = HeapRecords.size()+1;
    HeapRecords.push_back(hHeapRecord);

    return hHeap;
}

LPVOID UiPort::HeapAllocQ(HANDLE hHeap, DWORD  dwFlags, SIZE_T dwBytes)
{
        LPVOID p = malloc(dwBytes);
        // 对齐 Win32 HeapAlloc 语义：miscutil.cpp 的 CheckMalloc 契约依赖
        // HEAP_ZERO_MEMORY 归零。曾经直接忽略这个标志，新建程序段的
        // name/comment 缓冲因此带着堆垃圾，画出来的页眉是一行乱码。
        if(p != nullptr && (dwFlags & HEAP_ZERO_MEMORY))
                memset(p, 0, dwBytes);
        return p;
}

BOOL UiPort::HeapFreeQ(HANDLE hHeap, DWORD  dwFlags, LPVOID lpMem)
{
        free(lpMem);
        return TRUEQ;
}

void UiPort::OutputDebugStringQ(char* str)
{

}

double UiPort::GetTickCountLD(void)
{
#ifdef _MSC_VER
    // Windows 实现
    static LARGE_INTEGER freq = {0};
    LARGE_INTEGER counter;

    // 首次调用时获取频率
    if (freq.QuadPart == 0) {
        QueryPerformanceFrequency(&freq);
        if (freq.QuadPart == 0) return 0; // 硬件不支持
    }

    // 获取当前计数器值
    if (!QueryPerformanceCounter(&counter)) {
        return 0;
    }

    // 转换为毫秒 (计数器值 / 频率 * 1000)
    return static_cast<double>(counter.QuadPart) * 1000.0 / freq.QuadPart;
#else
    // Linux/macOS 实现保持不变
    timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now))
        return 0;
    return now.tv_sec * 1000.0 + now.tv_nsec / 1000000.0;
#endif

}
