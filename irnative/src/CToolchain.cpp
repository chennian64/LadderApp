// 本机 C 编译器探测与驱动的实现。
// 平台差异全部收在这个文件里，上层（IrCWriter / IrNativeCompiler）只面对
// "填一个 CcRequest，拿一个 CcResult"。
#include "ladderapp/irnative/CToolchain.h"

#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <cstdio>
#include <sys/wait.h>
#endif

namespace fs = std::filesystem;

namespace ladderapp {
namespace native {

// ---- 环境变量读取（跨平台，空值一律归一为"未设置"）----
static std::string EnvVar(const char* name) {
    const char* v = std::getenv(name);
    return (v != nullptr && *v != '\0') ? std::string(v) : std::string();
}

#if defined(_WIN32)
// UTF-8 -> UTF-16
static std::wstring Widen(const std::string& s) {
    if (s.empty()) return std::wstring();
    const int n = ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return std::wstring();
    std::wstring w(static_cast<size_t>(n), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), w.data(), n);
    return w;
}
// UTF-16 -> UTF-8
static std::string Narrow(const std::wstring& w) {
    if (w.empty()) return std::string();
    const int n = ::WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0,
                                        nullptr, nullptr);
    if (n <= 0) return std::string();
    std::string s(static_cast<size_t>(n), '\0');
    ::WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), s.data(), n, nullptr,
                          nullptr);
    return s;
}
#else
static std::wstring Widen(const std::string& s) { return std::wstring(s.begin(), s.end()); }
static std::string Narrow(const std::wstring& w) { return std::string(w.begin(), w.end()); }
#endif

const char* CToolchain::SharedLibSuffix() {
#if defined(_WIN32)
    return ".dll";
#elif defined(__APPLE__)
    return ".dylib";
#else
    return ".so";
#endif
}

// ---- 命令行执行 ----
#if defined(_WIN32)
int RunCommandLine(const std::string& cmdline, std::string& output) {
    output.clear();
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = nullptr;

    HANDLE rd = nullptr, wr = nullptr;
    if (!::CreatePipe(&rd, &wr, &sa, 0)) return -1;
    // 读端不能被继承：否则子进程退出后管道读端仍被本进程持有，
    // ReadFile 永远等不到 EOF，编译调用就会挂死在这里。
    ::SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;  // 编辑器是 GUI 进程：不隐藏就会闪黑窗
    si.hStdOutput = wr;
    si.hStdError = wr;
    si.hStdInput = ::GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi{};
    std::wstring wcmd = Widen(cmdline);
    std::vector<wchar_t> buf(wcmd.begin(), wcmd.end());
    buf.push_back(L'\0');

    const BOOL created = ::CreateProcessW(nullptr, buf.data(), nullptr, nullptr, TRUE,
                                          CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    // 写端必须在本进程关闭，否则子进程结束后管道仍不 EOF
    ::CloseHandle(wr);
    if (!created) {
        ::CloseHandle(rd);
        output = "无法启动编译器进程（CreateProcess 失败）";
        return -1;
    }

    char chunk[4096];
    DWORD got = 0;
    for (;;) {
        const BOOL ok = ::ReadFile(rd, chunk, sizeof(chunk), &got, nullptr);
        if (!ok || got == 0) break;
        output.append(chunk, got);
    }
    ::CloseHandle(rd);

    ::WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = static_cast<DWORD>(-1);
    ::GetExitCodeProcess(pi.hProcess, &code);
    ::CloseHandle(pi.hProcess);
    ::CloseHandle(pi.hThread);
    return static_cast<int>(code);
}
#else
int RunCommandLine(const std::string& cmdline, std::string& output) {
    output.clear();
    FILE* p = ::popen((cmdline + " 2>&1").c_str(), "r");
    if (p == nullptr) {
        output = "无法启动编译器进程（popen 失败）";
        return -1;
    }
    char chunk[4096];
    size_t got = 0;
    while ((got = std::fread(chunk, 1, sizeof(chunk), p)) > 0) output.append(chunk, got);
    const int status = ::pclose(p);
    if (status == -1) return -1;
    return WIFEXITED(status) ? WEXITSTATUS(status) : -1;
}
#endif

// ---- 探测 ----

// 路径是否是"可执行文件"（Windows 上补 .exe 后缀再试一次）
static bool IsExecutableFile(const fs::path& p) {
    std::error_code ec;
    if (fs::is_regular_file(p, ec)) return true;
#if defined(_WIN32)
    if (p.extension().empty()) {
        fs::path withExe = p;
        withExe += ".exe";
        if (fs::is_regular_file(withExe, ec)) return true;
    }
#endif
    return false;
}

static fs::path ResolveExecutable(const fs::path& p) {
#if defined(_WIN32)
    std::error_code ec;
    if (p.extension().empty()) {
        fs::path withExe = p;
        withExe += ".exe";
        if (fs::is_regular_file(withExe, ec)) return withExe;
    }
#endif
    return p;
}

// 在 PATH 中按名查找可执行文件
static std::string FindInPath(const std::string& name) {
    std::string path = EnvVar("PATH");
#if defined(_WIN32)
    const char sep = ';';
#else
    const char sep = ':';
#endif
    size_t start = 0;
    while (start <= path.size()) {
        const size_t end = path.find(sep, start);
        const std::string dir = path.substr(start, end == std::string::npos ? std::string::npos
                                                                           : end - start);
        if (!dir.empty()) {
            const fs::path cand = fs::path(dir) / name;
            if (IsExecutableFile(cand)) return ResolveExecutable(cand).string();
        }
        if (end == std::string::npos) break;
        start = end + 1;
    }
    return std::string();
}

std::string CToolchain::ProbeGccInDir(const std::string& dir) {
    if (dir.empty()) return std::string();
    for (const char* name : {"gcc", "clang", "cc"}) {
        const fs::path cand = fs::path(dir) / name;
        if (IsExecutableFile(cand)) return ResolveExecutable(cand).string();
    }
    return std::string();
}

// Windows: 用 vswhere 定位 Visual Studio，再拼出 vcvars64.bat 的路径。
// 独立写成一个函数而不是塞进 Detect：MSVC 是"最后的兜底"，探测失败不算致命。
bool CToolchain::ProbeMsvc(std::string& exe, std::string& vcvars) const {
#if defined(_WIN32)
    const fs::path vswhere =
        fs::path("C:\\Program Files (x86)\\Microsoft Visual Studio\\Installer\\vswhere.exe");
    std::error_code ec;
    if (!fs::is_regular_file(vswhere, ec)) return false;
    std::string out;
    const std::string cmd = "\"" + vswhere.string() + "\" -latest -products * -requires "
                            "Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property "
                            "installationPath";
    if (RunCommandLine(cmd, out) != 0) return false;
    while (!out.empty() && (out.back() == '\r' || out.back() == '\n' || out.back() == ' '))
        out.pop_back();
    if (out.empty()) return false;
    const fs::path vc = fs::path(out) / "VC" / "Auxiliary" / "Build" / "vcvars64.bat";
    if (!fs::is_regular_file(vc, ec)) return false;
    vcvars = vc.string();
    // cl.exe 的真实路径不需要我们自己拼：vcvars64.bat 会把 PATH 建好，
    // 编译时走 `cmd /c "call vcvars64.bat && cl ..."` 即可。
    exe = "cl";
    return true;
#else
    (void)exe;
    (void)vcvars;
    return false;
#endif
}

bool CToolchain::Detect(std::string& err) {
    family_ = CcFamily::None;
    compiler_.clear();
    vcvars_.clear();

    std::vector<std::string> tried;

    // 1) 显式指定：LADDER_IRCC=完整路径 或 ="gcc -m32" 这类带参数的形态。
    //    带参数时只取第一个词当可执行文件 —— 参数由调用方通过 CcRequest 之外的
    //    环境变量（CFLAGS 风格）表达，避免在这里实现一套 shell 解析。
    const std::string explicitCc = EnvVar("LADDER_IRCC");
    if (!explicitCc.empty()) {
        std::string first = explicitCc;
        const size_t sp = first.find(' ');
        if (sp != std::string::npos) first = first.substr(0, sp);
        const fs::path p = fs::path(first);
        if (IsExecutableFile(p)) {
            compiler_ = ResolveExecutable(p).string();
            family_ = CcFamily::GccLike;
            return true;
        }
        tried.push_back("LADDER_IRCC=" + explicitCc + "（不是可执行文件）");
    }

    // 2) PATH 里的 gcc / clang / cc
    for (const char* name : {"gcc", "clang", "cc"}) {
        const std::string found = FindInPath(name);
        if (!found.empty()) {
            compiler_ = found;
            family_ = CcFamily::GccLike;
            return true;
        }
    }
    tried.push_back("PATH 中的 gcc / clang / cc");

#if defined(_WIN32)
    // 3) Qt 工具链自带的 MinGW。先看环境变量（Qt Creator / 构建脚本通常设了），
    //    再扫 Qt 的标准安装位置。Qt 是本项目的既有依赖，这条路径命中率高。
    std::vector<std::string> qtRoots;
    for (const char* var : {"QTDIR", "QT_ROOT", "Qt6_DIR", "QMAKE_DIR"}) {
        const std::string v = EnvVar(var);
        if (!v.empty()) {
            // QTDIR 常指向 <root>/6.9.1/msvc2022_64，往上退两层拿 <root>
            fs::path p(v);
            for (int up = 0; up < 4 && !p.empty(); ++up) {
                qtRoots.push_back(p.string());
                if (!p.has_parent_path()) break;
                p = p.parent_path();
            }
        }
    }
    qtRoots.push_back("C:\\Qt");
    for (const std::string& root : qtRoots) {
        const fs::path tools = fs::path(root) / "Tools";
        std::error_code ec;
        if (!fs::is_directory(tools, ec)) continue;
        std::vector<fs::path> mingwDirs;
        for (const auto& entry : fs::directory_iterator(tools, ec)) {
            if (ec) break;
            if (!entry.is_directory()) continue;
            const std::string name = entry.path().filename().string();
            if (name.rfind("mingw", 0) == 0) mingwDirs.push_back(entry.path());
        }
        // 版本号大的优先（同时装了 mingw1310 与 mingw810 时选新的）
        std::sort(mingwDirs.begin(), mingwDirs.end(),
                  [](const fs::path& a, const fs::path& b) { return a.string() > b.string(); });
        for (const fs::path& d : mingwDirs) {
            const std::string found = ProbeGccInDir((d / "bin").string());
            if (!found.empty()) {
                compiler_ = found;
                family_ = CcFamily::GccLike;
                return true;
            }
        }
    }
    tried.push_back("Qt Tools 下的 MinGW");

    // 4) MSVC（需要 vcvars 环境，命令行走 cmd /c call ... 包装）
    std::string msvcExe, msvcVcvars;
    if (ProbeMsvc(msvcExe, msvcVcvars)) {
        compiler_ = msvcExe;
        vcvars_ = msvcVcvars;
        family_ = CcFamily::Msvc;
        return true;
    }
    tried.push_back("Visual Studio 的 vcvars64.bat");
#endif

    err = "未找到可用的本机 C 编译器。已尝试: ";
    for (size_t i = 0; i < tried.size(); ++i) {
        if (i != 0) err += "；";
        err += tried[i];
    }
    err += "。请安装 GCC/Clang（Windows 上可装 MinGW-w64），"
           "或设置环境变量 LADDER_IRCC 指向编译器可执行文件。";
    return false;
}

void CToolchain::UseCompiler(const std::string& exe, CcFamily family) {
    compiler_ = exe;
    family_ = family;
    vcvars_.clear();
}

std::string CToolchain::Describe() const {
    switch (family_) {
    case CcFamily::GccLike: return "GCC 系编译器: " + compiler_;
    case CcFamily::Msvc:    return "MSVC cl.exe（vcvars: " + vcvars_ + "）";
    default:                return "（未探测）";
    }
}

// 给路径加引号并正确转义特殊字符（命令行里出现空格、引号或 shell 元字符时必须）
#if defined(_WIN32)
static std::string Quote(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('"');
    size_t backslashes = 0;
    for (char ch : s) {
        if (ch == '\\') {
            ++backslashes;
        } else if (ch == '"') {
            out.append(backslashes * 2 + 1, '\\');
            out.push_back('"');
            backslashes = 0;
        } else {
            if (backslashes > 0) {
                out.append(backslashes, '\\');
                backslashes = 0;
            }
            out.push_back(ch);
        }
    }
    if (backslashes > 0) out.append(backslashes * 2, '\\');
    out.push_back('"');
    return out;
}
#else
static std::string Quote(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    out.push_back('\'');
    for (char ch : s) {
        if (ch == '\'') out.append("'\\''");
        else out.push_back(ch);
    }
    out.push_back('\'');
    return out;
}
#endif

CcResult CToolchain::Compile(const CcRequest& req) const {
    CcResult r;
    if (family_ == CcFamily::None) {
        r.output = "未探测到 C 编译器";
        return r;
    }

    const std::string optFlag =
        std::string(family_ == CcFamily::Msvc ? "/O" : "-O") + std::to_string(req.optLevel);
    std::vector<std::string> parts;

    if (family_ == CcFamily::Msvc) {
        // cl 必须运行在 vcvars 建好的环境里，否则找不到 include/lib。
        // 组合成一个 cmd 命令串交给 cmd.exe。
        std::string inc;
        for (const std::string& d : req.includeDirs) inc += " /I" + Quote(d);
        std::string inner = "call " + Quote(vcvars_) + " >nul && " + Quote(compiler_) +
                            " /nologo /LD " + optFlag + inc + " /Fe:" + Quote(req.outputPath) + " " +
                            Quote(req.sourcePath) +
                            " /link /INCREMENTAL:NO /NOLOGO";
        parts.push_back("cmd.exe /c \"" + inner + "\"");
    } else {
        parts.push_back(Quote(compiler_));
#if !defined(_WIN32)
        parts.push_back("-fPIC");
#endif
        parts.push_back("-shared");
        parts.push_back("-std=c99");
        parts.push_back(optFlag);
        for (const std::string& d : req.includeDirs) parts.push_back("-I" + Quote(d));
#if defined(_WIN32)
        // 把 GCC 自己的运行库静态链进去：否则生成的 DLL 会在目标机上
        // 依赖 libgcc_s_seh-1.dll / libwinpthread-1.dll，而这两个文件
        // 通常只存在于 MinGW 目录里 —— 宿主一换机器加载就失败。
        parts.push_back("-static-libgcc");
#endif
        parts.push_back("-o");
        parts.push_back(Quote(req.outputPath));
        parts.push_back(Quote(req.sourcePath));
#if !defined(_WIN32)
        // 生成的代码用 sin/cos/pow/fmod 等：glibc 上这些在 libm 里，
        // 编辑器进程通常已经链了它，但生成的 .so 是自己独立链接的。
        parts.push_back("-lm");
#endif
    }

    std::string cmd;
    for (size_t i = 0; i < parts.size(); ++i) {
        if (i != 0) cmd += ' ';
        cmd += parts[i];
    }
    r.command = cmd;
    r.exitCode = RunCommandLine(cmd, r.output);
    r.ok = (r.exitCode == 0);
    if (!r.ok && r.output.empty()) r.output = "编译器返回非零退出码但无输出";
    return r;
}

} // namespace native
} // namespace ladderapp
