// 跨平台动态库加载实现（Windows: LoadLibrary / POSIX: dlopen）。
// 路径统一按 UTF-8 进出：Windows 侧转宽字符走 LoadLibraryW，避免中文路径在
// ANSI 代码页下变成乱码而"文件明明存在却加载失败"。
#include "ladderapp/irnative/DynLib.h"

#include <utility>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif

namespace ladderapp {
namespace native {

#if defined(_WIN32)
// UTF-8 -> UTF-16（Windows 宽字符 API 需要）
static std::wstring Widen(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring w(static_cast<size_t>(n), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}
#endif

std::string DynLib::LastErrorText() {
#if defined(_WIN32)
    const DWORD code = ::GetLastError();
    if (code == 0) return "无错误";
    LPWSTR buf = nullptr;
    const DWORD n = ::FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr, code, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), reinterpret_cast<LPWSTR>(&buf), 0,
        nullptr);
    std::string out;
    if (n > 0 && buf != nullptr) {
        const int need = ::WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), nullptr, 0,
                                               nullptr, nullptr);
        if (need > 0) {
            out.resize(static_cast<size_t>(need));
            ::WideCharToMultiByte(CP_UTF8, 0, buf, static_cast<int>(n), out.data(), need, nullptr,
                                  nullptr);
        }
        ::LocalFree(buf);
    }
    // 去掉系统消息尾部的换行，免得日志里多出空行
    while (!out.empty() && (out.back() == '\r' || out.back() == '\n')) out.pop_back();
    return "错误码 " + std::to_string(code) + ": " + (out.empty() ? "无法解释" : out);
#else
    const char* e = ::dlerror();
    return e != nullptr ? std::string(e) : std::string("无错误");
#endif
}

bool DynLib::Open(const std::string& path, std::string& err) {
    Close();
#if defined(_WIN32)
    // 生成的 DLL 只依赖系统 DLL（Kernel32/CRT），不依赖本进程的模块，
    // 所以不需要 AddDllDirectory 之类的搜索路径调整。
    const HMODULE h = ::LoadLibraryW(Widen(path).c_str());
    if (h == nullptr) {
        err = "加载动态库失败: " + path + " —— " + LastErrorText();
        return false;
    }
    handle_ = reinterpret_cast<void*>(h);
#else
    void* h = ::dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
    if (h == nullptr) {
        err = "加载动态库失败: " + path + " —— " + LastErrorText();
        return false;
    }
    handle_ = h;
#endif
    path_ = path;
    return true;
}

void DynLib::Close() {
    if (handle_ == nullptr) return;
#if defined(_WIN32)
    ::FreeLibrary(reinterpret_cast<HMODULE>(handle_));
#else
    ::dlclose(handle_);
#endif
    handle_ = nullptr;
    path_.clear();
}

void* DynLib::Symbol(const std::string& name) const {
    if (handle_ == nullptr) return nullptr;
#if defined(_WIN32)
    return reinterpret_cast<void*>(
        ::GetProcAddress(reinterpret_cast<HMODULE>(handle_), name.c_str()));
#else
    return ::dlsym(handle_, name.c_str());
#endif
}

DynLib::~DynLib() { Close(); }

DynLib::DynLib(DynLib&& o) noexcept : handle_(o.handle_), path_(std::move(o.path_)) {
    o.handle_ = nullptr;
    o.path_.clear();
}

DynLib& DynLib::operator=(DynLib&& o) noexcept {
    if (this != &o) {
        Close();
        handle_ = o.handle_;
        path_ = std::move(o.path_);
        o.handle_ = nullptr;
        o.path_.clear();
    }
    return *this;
}

} // namespace native
} // namespace ladderapp
