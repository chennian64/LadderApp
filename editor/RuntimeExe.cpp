// RuntimeLauncher 的实现。刻意放 .cpp：<windows.h> 会定义 MAX_PATH/CALLBACK/
// IMAGE_ICON 等宏，与 third_party/ladder 下 linuxLD.h 的同名重定义冲突（C2059/
// C4005）。RuntimeExe.h 被 main.cpp 在 windows.h 之前包含，头文件里绝不能拉进
// windows.h —— 所以 Win32 细节全部收在这里。
#include "RuntimeExe.h"

#ifdef Q_OS_WIN
#include <windows.h>
#include <vector>

RuntimeLauncher::RuntimeLauncher()
    : m_proc(nullptr), m_stdinWr(nullptr), m_pid(0),
      m_state(NotRunning), m_error(UnknownError), m_exitCode(0)
{
}

RuntimeLauncher::~RuntimeLauncher()
{
    // 析构不杀进程：调用点负责 kill/terminate（早期崩溃路径留下的孤儿进程问题
    // 由调用点的显式 Stop 兜底，见各门结尾）。这里只回收句柄。
    CloseHandles();
}

void RuntimeLauncher::start(const QString& program, const QStringList& args,
                            const QString& logFile)
{
    CloseHandles();
    m_error = UnknownError;
    m_errorString.clear();

    // ---- 命令行（CreateProcessA 要可写缓冲）----
    std::string cmd;
    cmd += '"';
    cmd += program.toLocal8Bit().constData();
    cmd += '"';
    for (const QString& a : args) {
        cmd += " \"";
        cmd += a.toLocal8Bit().constData();
        cmd += '"';
    }

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;

    // stdout/stderr -> 日志文件（若给了）；否则沿用父进程的 stdout。
    HANDLE out = INVALID_HANDLE_VALUE;
    if (!logFile.isEmpty()) {
        out = ::CreateFileA(logFile.toLocal8Bit().constData(), GENERIC_WRITE,
                            FILE_SHARE_READ | FILE_SHARE_WRITE, &sa,
                            CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    }
    // stdin：一个我们攥着写端的管道，子进程读到的永远是"无按键"。
    HANDLE stdinRd = nullptr, stdinWr = nullptr;
    if (!::CreatePipe(&stdinRd, &stdinWr, &sa, 4096)) {
        if (out != INVALID_HANDLE_VALUE) ::CloseHandle(out);
        m_error = FailedToStart;
        m_errorString = QStringLiteral("CreatePipe 失败：%1").arg(::GetLastError());
        return;
    }
    ::SetHandleInformation(stdinWr, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdInput = stdinRd;
    si.hStdOutput = (out != INVALID_HANDLE_VALUE) ? out : ::GetStdHandle(STD_OUTPUT_HANDLE);
    si.hStdError = si.hStdOutput;

    // 只继承三个标准句柄：bInheritHandles=TRUE 但不给清单时，会把进程里
    // **所有**可继承句柄（例如 ctest 捕获本进程输出用的管道）一并传给
    // runtime —— 本进程退出后 runtime 仍攥着那些写端，ctest 读子进程输出
    // 等不到 EOF，会一直挂到超时。用 STARTUPINFOEX 的句柄清单把继承范围
    // 收窄为清单内的三个标准句柄（清单优先于"全部可继承句柄"）。
    std::vector<HANDLE> inheritList;
    const auto addInherit = [&inheritList](HANDLE h) {
        if (h == nullptr || h == INVALID_HANDLE_VALUE) return;
        for (HANDLE e : inheritList)
            if (e == h) return;
        inheritList.push_back(h);
    };
    addInherit(si.hStdInput);
    addInherit(si.hStdOutput);
    addInherit(si.hStdError);
    // 句柄清单里的每个句柄必须带可继承标记，否则 CreateProcess 直接报
    // ERROR_INVALID_PARAMETER(87)：父进程的 stdout 是 ctest 给的管道句柄，
    // 它的继承标记未必保留。我们是该句柄在本进程内的持有者，补标记不影响 ctest。
    for (HANDLE h : inheritList)
        ::SetHandleInformation(h, HANDLE_FLAG_INHERIT, HANDLE_FLAG_INHERIT);

    STARTUPINFOEXA siex{};
    siex.StartupInfo = si;
    SIZE_T attrBytes = 0;
    ::InitializeProcThreadAttributeList(nullptr, 1, 0, &attrBytes);
    std::vector<char> attrStorage(attrBytes);
    siex.lpAttributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(
        attrStorage.data());
    BOOL attrOk = ::InitializeProcThreadAttributeList(siex.lpAttributeList, 1, 0,
                                                       &attrBytes);
    if (attrOk)
        attrOk = ::UpdateProcThreadAttribute(
            siex.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST,
            inheritList.data(),
            static_cast<DWORD>(inheritList.size() * sizeof(HANDLE)), nullptr,
            nullptr);

    PROCESS_INFORMATION pi{};
    std::vector<char> buf(cmd.begin(), cmd.end());
    buf.push_back('\0');
    const BOOL ok = attrOk && ::CreateProcessA(
        nullptr, buf.data(), nullptr, nullptr, TRUE,
        CREATE_NO_WINDOW | EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr,
        &siex.StartupInfo, &pi);
    if (siex.lpAttributeList != nullptr)
        ::DeleteProcThreadAttributeList(siex.lpAttributeList);
    ::CloseHandle(stdinRd);
    if (out != INVALID_HANDLE_VALUE) ::CloseHandle(out);
    if (!ok) {
        ::CloseHandle(stdinWr);
        m_error = FailedToStart;
        m_errorString = QStringLiteral("CreateProcess 失败：%1").arg(::GetLastError());
        return;
    }
    m_proc = pi.hProcess;
    ::CloseHandle(pi.hThread);
    m_pid = static_cast<qint64>(pi.dwProcessId);
    m_stdinWr = stdinWr;   // 攥着不放：一关，子进程若在读 stdin 就会收到 EOF
    m_state = Running;
    m_error = UnknownError;
}

bool RuntimeLauncher::waitForStarted(int /*ms*/)
{
    return m_state == Running;
}

RuntimeLauncher::State RuntimeLauncher::state() const { return m_state; }
qint64 RuntimeLauncher::processId() const { return m_pid; }
RuntimeLauncher::ProcessError RuntimeLauncher::error() const { return m_error; }
QString RuntimeLauncher::errorString() const { return m_errorString; }
int RuntimeLauncher::exitCode() const { return m_exitCode; }

void RuntimeLauncher::terminate()
{
    if (m_proc != nullptr && m_state == Running) {
        ::TerminateProcess(static_cast<HANDLE>(m_proc), 0);
    }
}

void RuntimeLauncher::kill() { terminate(); }

bool RuntimeLauncher::waitForFinished(int ms)
{
    if (m_proc == nullptr) return true;
    const DWORD r = ::WaitForSingleObject(static_cast<HANDLE>(m_proc),
                                          static_cast<DWORD>(ms));
    if (r == WAIT_OBJECT_0) {
        DWORD code = 0;
        ::GetExitCodeProcess(static_cast<HANDLE>(m_proc), &code);
        m_exitCode = static_cast<int>(code);
        CloseHandles();
        m_state = NotRunning;
        return true;
    }
    return false;
}

void RuntimeLauncher::CloseHandles()
{
    if (m_proc != nullptr) { ::CloseHandle(static_cast<HANDLE>(m_proc)); m_proc = nullptr; }
    if (m_stdinWr != nullptr) { ::CloseHandle(static_cast<HANDLE>(m_stdinWr)); m_stdinWr = nullptr; }
    m_pid = 0;
    m_state = NotRunning;
}

#else
// 非 Windows：本仓只在 Windows 构建，这里给个空壳避免链接错误。
RuntimeLauncher::RuntimeLauncher()
    : m_proc(nullptr), m_stdinWr(nullptr), m_pid(0),
      m_state(NotRunning), m_error(UnknownError), m_exitCode(0) {}
RuntimeLauncher::~RuntimeLauncher() {}
void RuntimeLauncher::start(const QString&, const QStringList&, const QString&) {}
bool RuntimeLauncher::waitForStarted(int) { return false; }
RuntimeLauncher::State RuntimeLauncher::state() const { return m_state; }
qint64 RuntimeLauncher::processId() const { return m_pid; }
RuntimeLauncher::ProcessError RuntimeLauncher::error() const { return m_error; }
QString RuntimeLauncher::errorString() const { return m_errorString; }
int RuntimeLauncher::exitCode() const { return m_exitCode; }
void RuntimeLauncher::terminate() {}
void RuntimeLauncher::kill() {}
bool RuntimeLauncher::waitForFinished(int) { return true; }
void RuntimeLauncher::CloseHandles() {}
#endif
