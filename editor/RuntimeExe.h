#pragma once
// ladderRuntime.exe 的定位与"借一个空闲回环端口"这两件小事，编辑器本体（指令测试
// 面板起的虚拟 PLC）与自动化夹具（--devdbg 的设备远程调试门）都要用。
//
// 写在一处而不是各抄一份：这两件事的判据都是"往哪几个目录找 / 怎么算空闲"，各抄
// 一份的下场是换个构建输出目录后一边找得到、一边找不到，而现象是"面板起得来、
// 门起不来"这种最难查的偏科。
#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QHostAddress>
#include <QString>
#include <QTcpServer>

// 从当前 exe 所在目录逐级向上找 ladderRuntime.exe。找不到返回空串（调用方给提示）。
inline QString LocateLadderRuntimeExe()
{
    // exe 在 build/runtime/<Config>/，编辑器在 build/editor/<Config>/：逐级往上找，
    // 免得把层级数写死后换个输出目录就起不了虚拟 PLC。
    QDir dir(QApplication::applicationDirPath());
    for (int i = 0; i < 6; ++i) {
        for (const QString& cfg : {QStringLiteral("Debug"), QStringLiteral("Release")}) {
            const QString p = dir.absoluteFilePath(
                QStringLiteral("runtime/%1/ladderRuntime.exe").arg(cfg));
            if (QFileInfo::exists(p)) return QFileInfo(p).absoluteFilePath();
        }
        const QString same = dir.filePath(QStringLiteral("ladderRuntime.exe"));
        if (QFileInfo::exists(same)) return QFileInfo(same).absoluteFilePath();
        if (!dir.cdUp()) break;
    }
    return QString();
}

// 取一个当前空闲的回环端口（listen 后立刻关掉：拿到号就放，起进程时再用）。
// 失败返回 0。
inline quint16 FreeLoopbackPort()
{
    QTcpServer probe;
    if (!probe.listen(QHostAddress::LocalHost, 0)) return 0;
    const quint16 p = probe.serverPort();
    probe.close();
    return p;
}

// ---------------------------------------------------------------------------
// RuntimeLauncher —— 用原始 Win32 CreateProcess 起虚拟 PLC 子进程。
//
// 为什么不用 QProcess：QProcess::start() 在 Windows 上会先 CreatePipe +
// CreateIoCompletionPort 再 CreateProcess。某些环境（无控制台的 GUI 父进程、
// 受限会话）下这一步会以 ERROR_INVALID_HANDLE(6) 失败，而 Qt 把错误码吞成
// UnknownError，表现为 waitForStarted() 返回 false 且 errorString() 是
// "pipe: 操作成功完成" —— 进程压根没起来，pid=0。同一环境里 QProcess::
// startDetached() 却正常（它不建管道），test/network/basic_instr_host_test.cpp
// 里的裸 CreateProcessA 也一直好使。所以这里改走那条已验证的通路：
//   stdout/stderr 直接重定向到日志文件，stdin 接一个我们握着的管道（虚拟 PLC
//   的控制台 _kbhit() 面对管道只会读到"无按键"，于是安静扫描、不卡在交互读）。
// 进程句柄留着，供 kill/terminate/waitForFinished 用。
//
// 接口刻意贴近 QProcess 的那几个成员，好让调用点改动最小。
//
// 实现放 .cpp：<windows.h> 会定义 MAX_PATH/CALLBACK/IMAGE_ICON 等宏，与
// third_party/ladder 下 linuxLD.h 的同名重定义冲突（C2059/C4005）。这一层
// 头文件被 main.cpp 在 windows.h 之前包含，所以绝不能在这里拉进 windows.h。
// ---------------------------------------------------------------------------
class RuntimeLauncher
{
public:
    enum State { NotRunning, Starting, Running };
    enum ProcessError { UnknownError, FailedToStart, Crashed, Timedout, WriteError, ReadError };

    RuntimeLauncher();
    RuntimeLauncher(const RuntimeLauncher&) = delete;
    RuntimeLauncher& operator=(const RuntimeLauncher&) = delete;
    ~RuntimeLauncher();

    // 语义与 QProcess::start(program, args) 对齐；logFile 为空则不重定向 stdout。
    void start(const QString& program, const QStringList& args, const QString& logFile = QString());

    bool waitForStarted(int ms);
    State state() const;
    qint64 processId() const;
    ProcessError error() const;
    QString errorString() const;
    int exitCode() const;

    void terminate();
    void kill();
    bool waitForFinished(int ms);

private:
    void CloseHandles();
    void* m_proc;      // HANDLE
    void* m_stdinWr;   // HANDLE
    qint64 m_pid;
    State m_state;
    ProcessError m_error;
    QString m_errorString;
    int m_exitCode;
};


