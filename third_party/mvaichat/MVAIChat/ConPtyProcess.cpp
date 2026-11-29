#include "ConPtyProcess.h"
#include <QTimer>
#include <QDir>
#include <QFileInfo>

#ifdef Q_OS_WIN
#include <windows.h>
// ConPTY API 在 Windows 10 1809+ (SDK 17763) 可用。
// kernel32.dll 中函数指针动态加载，保证在旧系统上不直接链接失败。
// 函数原型：
// HRESULT WINAPI CreatePseudoConsole(COORD size, HANDLE hInput, HANDLE hOutput,
//                                    DWORD dwFlags, HPCON* phPC);
// void WINAPI ClosePseudoConsole(HPCON hPC);
typedef HRESULT (WINAPI *CreatePseudoConsole_t)(COORD, HANDLE, HANDLE, DWORD, HPCON*);
typedef VOID (WINAPI *ClosePseudoConsole_t)(HPCON);
typedef HRESULT (WINAPI *ResizePseudoConsole_t)(HPCON, COORD);

static CreatePseudoConsole_t pCreatePseudoConsole = nullptr;
static ClosePseudoConsole_t pClosePseudoConsole = nullptr;
static ResizePseudoConsole_t pResizePseudoConsole = nullptr;

static void loadConPtyApi()
{
    if (pCreatePseudoConsole) return;
    HMODULE h = GetModuleHandleW(L"kernel32.dll");
    if (!h) h = LoadLibraryW(L"kernel32.dll");
    if (!h) return;
    pCreatePseudoConsole = reinterpret_cast<CreatePseudoConsole_t>(
        GetProcAddress(h, "CreatePseudoConsole"));
    pClosePseudoConsole = reinterpret_cast<ClosePseudoConsole_t>(
        GetProcAddress(h, "ClosePseudoConsole"));
    pResizePseudoConsole = reinterpret_cast<ResizePseudoConsole_t>(
        GetProcAddress(h, "ResizePseudoConsole"));
}
#else
// POSIX：forkpty / openpty 在不同系统头文件位置不同
//   Linux glibc: <pty.h>      （需链接 -lutil）
//   macOS / *BSD: <util.h>     （libSystem 内置，无需额外链接）
//   部分 musl 系统 forkpty 在 <pty.h> 或 <unistd.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <sys/ioctl.h>
#include <cerrno>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#if defined(Q_OS_MACOS) || defined(Q_OS_FREEBSD) || defined(Q_OS_NETBSD) || defined(Q_OS_OPENBSD)
#include <util.h>
#else
#include <pty.h>
#endif
#endif

ConPtyProcess::ConPtyProcess(QObject* parent)
    : QObject(parent)
{
#ifdef Q_OS_WIN
    loadConPtyApi();
#endif
    // 轮询 ConPTY 输出端（ReadFile 是阻塞的，用短定时器 + 非阻塞 PeekNamedPipe 检测）。
    // 30ms 间隔兼顾流畅和 CPU 占用。
    _pollTimer = new QTimer(this);
    _pollTimer->setInterval(30);
    connect(_pollTimer, &QTimer::timeout, this, &ConPtyProcess::pollOutput);
}

ConPtyProcess::~ConPtyProcess()
{
    cleanup();
}

#ifdef Q_OS_WIN
void ConPtyProcess::cleanup()
{
    _pollTimer->stop();
    _running = false;
    if (_hPC && pClosePseudoConsole) {
        pClosePseudoConsole(_hPC);
        _hPC = nullptr;
    }
    // 关闭写输入端（_hPipeOut）会触发子进程 stdin EOF
    if (_hPipeOut) { CloseHandle(_hPipeOut); _hPipeOut = nullptr; }
    if (_hThread) { CloseHandle(_hThread); _hThread = nullptr; }
    if (_hProcess) {
        // 给进程一点时间退出，然后强制结束
        if (WaitForSingleObject(_hProcess, 1500) != WAIT_OBJECT_0) {
            TerminateProcess(_hProcess, 1);
        }
        CloseHandle(_hProcess);
        _hProcess = nullptr;
    }
    if (_hPipeIn) { CloseHandle(_hPipeIn); _hPipeIn = nullptr; }
}
#else
void ConPtyProcess::cleanup()
{
    _pollTimer->stop();
    _running = false;
    // POSIX：关闭 master fd 会向子进程发送 SIGHUP，
    // 再 waitpid 回收僵尸进程。必要时 SIGKILL 兜底。
    if (_childPid > 0) {
        // 先 SIGTERM 优雅退出，等 500ms
        ::kill(_childPid, SIGTERM);
        for (int i = 0; i < 50; ++i) {
            int status = 0;
            pid_t r = ::waitpid(_childPid, &status, WNOHANG);
            if (r == _childPid || r == -1) break;
            usleep(10 * 1000);  // 10ms
        }
        // 仍在运行 → SIGKILL 强制结束
        int status = 0;
        if (::waitpid(_childPid, &status, WNOHANG) == 0) {
            ::kill(_childPid, SIGKILL);
            ::waitpid(_childPid, &status, 0);
        }
        _childPid = -1;
    }
    if (_masterFd >= 0) { ::close(_masterFd); _masterFd = -1; }
}
#endif

bool ConPtyProcess::start(const QString& shell, const QString& workDir)
{
#ifdef Q_OS_WIN
    if (!pCreatePseudoConsole) {
        _lastError = QStringLiteral("ConPTY not available (needs Windows 10 1809+)");
        return false;
    }

    // 1) 创建一对匿名管道：_hPipeIn（ConPTY 输出→我们读）、_hPipeOut（我们写→ConPTY 输入）
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE readEnd = nullptr, writeEnd = nullptr;
    if (!CreatePipe(&readEnd, &writeEnd, &sa, 0)) {
        _lastError = QStringLiteral("CreatePipe failed");
        return false;
    }
    // readEnd 由本对象持有（用于读输出）；writeEnd 继承给 ConPTY
    _hPipeIn = readEnd;
    _hPipeOut = nullptr; // 下面创建第二对管道作为输入端

    HANDLE pipeInRead = nullptr, pipeInWrite = nullptr;
    if (!CreatePipe(&pipeInRead, &pipeInWrite, &sa, 0)) {
        _lastError = QStringLiteral("CreatePipe(input) failed");
        cleanup();
        return false;
    }
    _hPipeOut = pipeInWrite; // 我们写入端

    // 2) 创建 ConPTY（80x24 初始尺寸，前端 FitAddon 会驱动实际尺寸，
    //    ConPTY 本身对尺寸变化宽容，这里给个合理默认即可）
    COORD size{};
    size.X = 120;
    size.Y = 30;
    HRESULT hr = pCreatePseudoConsole(size, pipeInRead, writeEnd, 0, &_hPC);
    // ConPTY 创建后应关闭它继承的管道端副本（我们不再用）
    CloseHandle(pipeInRead);
    CloseHandle(writeEnd);
    if (FAILED(hr) || !_hPC) {
        _lastError = QStringLiteral("CreatePseudoConsole failed: 0x%1")
                         .arg((quint64)hr, 0, 16);
        cleanup();
        return false;
    }

    // 3) 用 PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE 启动子进程，让它附着到 ConPTY
    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES; // 占位，ConPTY 接管 IO
    SIZE_T attrListSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attrListSize);
    si.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(
        HeapAlloc(GetProcessHeap(), 0, attrListSize));
    if (!si.lpAttributeList) {
        _lastError = QStringLiteral("HeapAlloc(attr list) failed");
        cleanup();
        return false;
    }
    if (!InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &attrListSize)) {
        _lastError = QStringLiteral("InitializeProcThreadAttributeList failed");
        HeapFree(GetProcessHeap(), 0, si.lpAttributeList);
        cleanup();
        return false;
    }
    if (!UpdateProcThreadAttribute(si.lpAttributeList, 0,
            PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE, _hPC, sizeof(_hPC), nullptr, nullptr)) {
        _lastError = QStringLiteral("UpdateProcThreadAttribute(PSEUDOCONSOLE) failed");
        DeleteProcThreadAttributeList(si.lpAttributeList);
        HeapFree(GetProcessHeap(), 0, si.lpAttributeList);
        cleanup();
        return false;
    }

    // 构造启动命令行。
    // 关键：强制 UTF-8 代码页，让 cmd/PowerShell 的输入输出都用 UTF-8，
    // 这样前后端统一用 QString::fromUtf8 / toUtf8，彻底避免 GBK(936) 乱码。
    //   - cmd.exe:       cmd.exe /K chcp 65001 >nul
    //   - powershell*:   powershell.exe -NoExit -Command "chcp 65001 > $null;
    //                    [Console]::OutputEncoding=[Text.Encoding]::UTF8;
    //                    $OutputEncoding=[Text.Encoding]::UTF8"
    //   - 其它/未识别:    原样启动（由 shell 自身决定编码）
    QString cmd = shell.isEmpty() ? QStringLiteral("cmd.exe") : shell;
    // 可执行路径若含空格（如 "C:\Program Files\PowerShell\7\pwsh.exe"），
    // 需用双引号包裹，否则 CreateProcessW 会把空格后的部分当参数。
    QString exeArg = (cmd.contains(QLatin1Char(' ')) && !cmd.startsWith(QLatin1Char('"')))
        ? QStringLiteral("\"%1\"").arg(cmd) : cmd;
    QString cmdLine = exeArg;  // 完整命令行（含参数）
    QString baseName = QFileInfo(cmd).fileName().toLower();
    if (baseName == QStringLiteral("cmd.exe") || baseName == QStringLiteral("cmd")) {
        cmdLine = exeArg + QStringLiteral(" /K chcp 65001 >nul");
    } else if (baseName.startsWith(QStringLiteral("powershell")) || baseName == QStringLiteral("pwsh.exe") || baseName == QStringLiteral("pwsh")) {
        cmdLine = exeArg + QStringLiteral(" -NoExit -Command \"chcp 65001 > $null; "
            "[Console]::OutputEncoding=[Text.Encoding]::UTF8; "
            "$OutputEncoding=[Text.Encoding]::UTF8\"");
    }
    // 工作目录
    const WCHAR* cwdW = nullptr;
    QString workDirLocal = workDir;
    if (!workDirLocal.isEmpty() && QDir(workDirLocal).exists()) {
        workDirLocal.replace(QLatin1Char('/'), QLatin1Char('\\'));
    } else {
        workDirLocal.clear();
    }
    std::wstring cmdW = cmdLine.toStdWString();
    std::wstring cwdWStr = workDirLocal.toStdWString();
    if (!cwdWStr.empty()) cwdW = cwdWStr.c_str();

    PROCESS_INFORMATION pi{};
    // CREATE_UNICODE_ENVIRONMENT 让命令行按宽字符解析
    DWORD flags = EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT;
    BOOL ok = CreateProcessW(nullptr,
        const_cast<LPWSTR>(cmdW.c_str()),
        nullptr, nullptr, FALSE, flags, nullptr, cwdW,
        &si.StartupInfo, &pi);

    DeleteProcThreadAttributeList(si.lpAttributeList);
    HeapFree(GetProcessHeap(), 0, si.lpAttributeList);

    if (!ok) {
        _lastError = QStringLiteral("CreateProcessW failed (err %1)").arg((int)GetLastError());
        cleanup();
        return false;
    }
    _hProcess = pi.hProcess;
    _hThread = pi.hThread;
    _running = true;
    _pollTimer->start();
    return true;
#else
    // ── POSIX（Linux / macOS）：forkpty 启动 shell ──
    // forkpty() = openpty() + fork() + 子进程 dup2 到 PTY + execvp()
    // 它创建真正的伪终端，shell 运行其中认为自己在交互式终端，原生支持
    // 回显 / TAB 补全 / ↑↓ 历史 / ANSI 颜色 / 光标控制。
    // Qt 项目里需链接 util 库（Linux: -lutil；macOS 内置）。
    // 选 shell：优先用户传入，否则取 $SHELL，再回退 bash
    QByteArray sh = shell.toUtf8();
    if (sh.isEmpty()) {
        const char* envShell = std::getenv("SHELL");
        sh = envShell ? QByteArray(envShell) : QByteArrayLiteral("/bin/bash");
    }

    pid_t pid = forkpty(&_masterFd, nullptr, nullptr, nullptr);
    if (pid < 0) {
        _lastError = QStringLiteral("forkpty failed: %1").arg(QString::fromLocal8Bit(strerror(errno)));
        return false;
    }
    if (pid == 0) {
        // ── 子进程 ──
        // 设置工作目录
        if (!workDir.isEmpty()) {
            QByteArray wd = workDir.toLocal8Bit();
            ::chdir(wd.constData());
        }
        // 设置 TERM，让 shell 知道是彩色终端
        ::setenv("TERM", "xterm-256color", 1);
        // execvp 会在 PATH 里搜索 shell（如传入 "bash" 也能找到 /bin/bash）
        char* argv[] = { sh.data(), nullptr };
        ::execvp(sh.constData(), argv);
        // execvp 失败才走到这里
        const char* err = strerror(errno);
        fwrite(err, 1, strlen(err), stderr);
        fputc('\n', stderr);
        ::_exit(127);
    }
    // ── 父进程 ──
    _childPid = pid;
    // 设置 master fd 非阻塞，让轮询定时器里的 read() 不会卡住
    int fdFlags = ::fcntl(_masterFd, F_GETFL, 0);
    if (fdFlags >= 0) ::fcntl(_masterFd, F_SETFL, fdFlags | O_NONBLOCK);
    _running = true;
    _pollTimer->start();
    return true;
#endif
}

QByteArray ConPtyProcess::readAll()
{
    QByteArray out;
    out.swap(_readBuffer);
    return out;
}

void ConPtyProcess::pollOutput()
{
#ifdef Q_OS_WIN
    if (!_hPipeIn) return;
    // 先用 PeekNamedConsole 检查有无数据，避免 ReadFile 阻塞
    DWORD available = 0;
    if (!PeekNamedPipe(_hPipeIn, nullptr, 0, nullptr, &available, nullptr)) {
        // 管道已关闭 → 进程已退出
        _running = false;
        _pollTimer->stop();
        return;
    }
    if (available == 0) {
        // 没数据，顺便检查子进程是否已退出
        if (_hProcess && WaitForSingleObject(_hProcess, 0) == WAIT_OBJECT_0) {
            _running = false;
            _pollTimer->stop();
        }
        return;
    }
    // 有数据：读出来（分块，最多 16KB/次）
    char buf[16384];
    DWORD toRead = qMin<DWORD>(available, sizeof(buf));
    DWORD readed = 0;
    if (!ReadFile(_hPipeIn, buf, toRead, &readed, nullptr) || readed == 0) {
        _running = false;
        _pollTimer->stop();
        return;
    }
    _readBuffer.append(buf, static_cast<int>(readed));
    if (!_readBuffer.isEmpty()) {
        emit readyRead();
    }
#else
    // ── POSIX：非阻塞读 master fd ──
    if (_masterFd < 0) return;
    char buf[16384];
    ssize_t n = ::read(_masterFd, buf, sizeof(buf));
    if (n > 0) {
        _readBuffer.append(buf, static_cast<int>(n));
        emit readyRead();
    } else if (n == 0 || (n < 0 && errno != EAGAIN && errno != EINTR)) {
        // EOF 或致命错误 → 子进程已关闭 PTY
        _running = false;
        _pollTimer->stop();
    }
    // 顺便回收已退出的子进程（避免僵尸），但不影响 _running 判定
    if (_childPid > 0) {
        int status = 0;
        if (::waitpid(_childPid, &status, WNOHANG) == _childPid) {
            _running = false;
            _pollTimer->stop();
        }
    }
#endif
}

qint64 ConPtyProcess::write(const QByteArray& data)
{
#ifdef Q_OS_WIN
    if (!_hPipeOut || !_running) return 0;
    DWORD written = 0;
    if (!WriteFile(_hPipeOut, data.constData(), static_cast<DWORD>(data.size()), &written, nullptr)) {
        return 0;
    }
    return static_cast<qint64>(written);
#else
    if (_masterFd < 0 || !_running) return 0;
    ssize_t n = ::write(_masterFd, data.constData(), static_cast<size_t>(data.size()));
    return n < 0 ? 0 : static_cast<qint64>(n);
#endif
}

void ConPtyProcess::kill()
{
    cleanup();
}

bool ConPtyProcess::resize(int cols, int rows)
{
    if (!_running) return false;
    if (cols <= 0 || rows <= 0) return false;
    // 上限保护：xterm 极少超过几千列，给个保守上限避免传入异常值
    if (cols > 1000) cols = 1000;
    if (rows > 1000) rows = 1000;
#ifdef Q_OS_WIN
    if (!_hPC || !pResizePseudoConsole) return false;
    COORD size{ static_cast<SHORT>(cols), static_cast<SHORT>(rows) };
    return SUCCEEDED(pResizePseudoConsole(_hPC, size));
#else
    if (_masterFd < 0) return false;
    struct winsize ws{};
    ws.ws_col = static_cast<unsigned short>(cols);
    ws.ws_row = static_cast<unsigned short>(rows);
    ws.ws_xpixel = 0;
    ws.ws_ypixel = 0;
    return ::ioctl(_masterFd, TIOCSWINSZ, &ws) == 0;
#endif
}
