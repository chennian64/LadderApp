#pragma once
// runtime 模块：串口传输（Win32 Comm API，RTU/自由协议的对面）。
// 只做"打开/配波特率/阻塞收发/读一整帧"，不含 Modbus 帧语义。
// RS485 半双工不额外控制 RTS：常见 USB-RS485 转换器由自身固件自动换向，
// 需要硬件握手的场景应在选型时用自动换向型适配器，而不是在这里猜方向。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
// windows.h 会把 min/max 定义成宏，RuntimeEngine.cpp 里的 std::min/std::max
// 会全部变成 "std::((" 而编译不过；WIN32_LEAN_AND_MEAN 同时挡掉 winsock.h v1
// （本工程一律用 winsock2，v1/v2 混用会报 struct 重定义）
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

#include <cstddef>
#include <string>

namespace ladderapp {
namespace rt {
namespace serialport {

// 打开并配置串口，返回句柄（INVALID_HANDLE_VALUE = 失败，err 说明原因）。
// parity: 0=偶 1=奇 2=无（与工程 SerialPortConfig 的取值一致）
HANDLE Open(const std::string& id, int baud, int parity, int dataBits, int stopBits,
            std::string& err);
void Close(HANDLE h);
// 从 Open 返回的句柄上操作：
bool Write(HANDLE h, const void* data, std::size_t n);
// 读"一帧"：读到第一个字节后继续读，直到 gapMs 内没有新数据（RTU 3.5 字符
// 停顿的工程近似）或 totalTimeoutMs 耗尽。out 追加读到的字节，返回是否至少
// 收到 1 字节。
bool ReadFrame(HANDLE h, std::string& out, int gapMs, int totalTimeoutMs);
// 精确读 n 字节（超时/断链返回 false）
bool ReadN(HANDLE h, std::size_t n, std::string& out, int timeoutMs);
void FlushInput(HANDLE h);
std::string WinErr(const char* what);

}  // namespace serialport
}  // namespace rt
}  // namespace ladderapp
