// 串口实现，见 SerialPort.h。COMMTIMEOUTS 的时间语义：
//   ReadIntervalTimeout = 两次字节到达之间视为"帧结束"的静默时长
//   ReadTotalTimeoutMultiplier/Constant = 整个读操作的上限
// 非 overlapped 阻塞读，线程价（每串口一条线程）与 TCP 传输件一致。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include "SerialPort.h"

#include <cstring>

namespace ladderapp {
namespace rt {
namespace serialport {

std::string WinErr(const char* what) {
    const DWORD e = ::GetLastError();
    char buf[256] = {0};
    ::FormatMessageA(FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                     nullptr, e, 0, buf, sizeof(buf) - 1, nullptr);
    std::string msg = what;
    msg += " 失败（错误 ";
    msg += std::to_string(e);
    if (buf[0] != '\0') {
        msg += "：";
        // FormatMessage 自带结尾换行，去掉
        std::string detail(buf);
        while (!detail.empty() && (detail.back() == '\n' || detail.back() == '\r'))
            detail.pop_back();
        msg += detail;
    }
    msg += "）";
    return msg;
}

HANDLE Open(const std::string& id, int baud, int parity, int dataBits, int stopBits,
            std::string& err) {
    // CreateFile 需要 "\\.\COMn" 形式，否则 COM10 以上会解析成 COM1
    const std::string path = "\\\\.\\" + id;
    const HANDLE h = ::CreateFileA(path.c_str(), GENERIC_READ | GENERIC_WRITE, 0,
                                    nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) {
        err = WinErr(("打开串口 " + id).c_str());
        return INVALID_HANDLE_VALUE;
    }
    DCB dcb{};
    dcb.DCBlength = sizeof(dcb);
    if (!::GetCommState(h, &dcb)) {
        err = WinErr("GetCommState");
        ::CloseHandle(h);
        return INVALID_HANDLE_VALUE;
    }
    dcb.BaudRate = static_cast<DWORD>(baud > 0 ? baud : 115200);
    dcb.ByteSize = static_cast<BYTE>(dataBits == 7 ? 7 : 8);
    dcb.StopBits = stopBits == 2 ? TWOSTOPBITS : ONESTOPBIT;
    dcb.Parity = parity == 1 ? ODDPARITY : (parity == 2 ? NOPARITY : EVENPARITY);
    dcb.fBinary = TRUE;
    dcb.fParity = dcb.Parity != NOPARITY;
    dcb.fOutxCtsFlow = FALSE;   // 现场硬件多数不用 RTS/CTS 流控，开了反而锁死
    dcb.fOutxDsrFlow = FALSE;
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;
    dcb.fErrorChar = FALSE;
    dcb.fNull = FALSE;
    dcb.fAbortOnError = FALSE;
    if (!::SetCommState(h, &dcb)) {
        err = WinErr("SetCommState");
        ::CloseHandle(h);
        return INVALID_HANDLE_VALUE;
    }
    ::PurgeComm(h, PURGE_RXCLEAR | PURGE_TXCLEAR);
    err.clear();
    return h;
}

void Close(HANDLE h) {
    if (h != nullptr && h != INVALID_HANDLE_VALUE) ::CloseHandle(h);
}

static void SetTimeouts(HANDLE h, int intervalMs, int totalMs) {
    COMMTIMEOUTS to{};
    to.ReadIntervalTimeout = static_cast<DWORD>(intervalMs < 0 ? 0 : intervalMs);
    to.ReadTotalTimeoutMultiplier = 0;
    to.ReadTotalTimeoutConstant = static_cast<DWORD>(totalMs < 0 ? 0 : totalMs);
    to.WriteTotalTimeoutMultiplier = 0;
    to.WriteTotalTimeoutConstant = 1000;
    ::SetCommTimeouts(h, &to);
}

bool Write(HANDLE h, const void* data, std::size_t n) {
    if (h == nullptr || h == INVALID_HANDLE_VALUE || n == 0) return false;
    SetTimeouts(h, 0, 100);
    const char* p = static_cast<const char*>(data);
    std::size_t done = 0;
    while (done < n) {
        DWORD wrote = 0;
        const BOOL ok = ::WriteFile(h, p + done, static_cast<DWORD>(n - done), &wrote,
                                    nullptr);
        if (!ok || wrote == 0) return false;
        done += wrote;
    }
    return true;
}

bool ReadFrame(HANDLE h, std::string& out, int gapMs, int totalTimeoutMs) {
    if (h == nullptr || h == INVALID_HANDLE_VALUE) return false;
    SetTimeouts(h, gapMs, totalTimeoutMs);
    char buf[512];
    DWORD got = 0;
    const BOOL ok = ::ReadFile(h, buf, sizeof(buf), &got, nullptr);
    if (ok && got > 0) {
        out.append(buf, got);
        return true;
    }
    return false;
}

bool ReadN(HANDLE h, std::size_t n, std::string& out, int timeoutMs) {
    if (h == nullptr || h == INVALID_HANDLE_VALUE || n == 0) return false;
    out.clear();
    SetTimeouts(h, 20, timeoutMs);
    while (out.size() < n) {
        char buf[512];
        DWORD got = 0;
        const BOOL ok = ::ReadFile(h, buf, sizeof(buf), &got, nullptr);
        if (!ok || got == 0) return false;
        out.append(buf, got);
    }
    return true;
}

void FlushInput(HANDLE h) {
    if (h != nullptr && h != INVALID_HANDLE_VALUE)
        ::PurgeComm(h, PURGE_RXCLEAR | PURGE_TXABORT | PURGE_RXABORT);
}

}  // namespace serialport
}  // namespace rt
}  // namespace ladderapp
