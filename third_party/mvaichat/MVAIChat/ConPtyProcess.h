#ifndef CONPTYPROCESS_H
#define CONPTYPROCESS_H

#include <QObject>
#include <QString>
#include <QByteArray>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
#include "MVAIChat_global.h"

// 跨平台交互式伪终端封装。
//
// 为什么需要它：原来用 QProcess 管道运行 shell，管道不是真正的控制台，
// 所以 shell 不会回显输入、不处理 TAB 补全、不响应 ↑↓ 历史键、ANSI 序列也会错位。
// 用伪终端后，shell 运行其中时认为自己在真实终端里，从而原生支持上述所有交互
// （回显、补全、历史、颜色、光标控制），前端只需原样转发输入输出。
//
// 平台实现：
//   - Windows：ConPTY（CreatePseudoConsole），需要 Win10 1809+
//   - Linux/macOS：forkpty()（POSIX 伪终端，由 libc/util 提供）
// 两者对外接口完全一致，AIChatDialog 无需感知平台差异。
//
// 接口刻意模仿 QProcess 的子集，便于平滑替换：
//   start(shell, workDir) / write(data) / kill() / 数据通过 readyRead 信号
class MVAICHAT_EXPORT ConPtyProcess : public QObject {
    Q_OBJECT
public:
    explicit ConPtyProcess(QObject* parent = nullptr);
    ~ConPtyProcess() override;

    // 启动 shell 进程，工作目录为 workDir（空则用当前目录）。
    // shell 在 Windows 默认 "cmd.exe"，Unix 默认取 $SHELL 或 "bash"。
    // 成功返回 true。失败时 lastError() 含原因。
    bool start(const QString& shell, const QString& workDir);

    // 向伪终端写入用户输入（原样转发，不做任何本地处理）。
    // 返回实际写入字节数；0 表示写失败或进程已退出。
    qint64 write(const QByteArray& data);

    // 通知伪终端窗口尺寸变化（cols 列 × rows 行）。
    // 必须在前端 xterm 调整大小后调用，否则 shell 仍按旧列宽换行，
    // 输出会出现错位 / 互相覆盖。Windows 用 ResizePseudoConsole，
    // POSIX 用 ioctl(TIOCSWINSZ)。失败时返回 false。
    bool resize(int cols, int rows);

    // 终止进程并释放伪终端资源。
    void kill();

    // 进程是否仍在运行。
    bool isRunning() const { return _running; }

    // 取走并清空输出缓冲（readyRead 信号后调用）。
    QByteArray readAll();

    QString lastError() const { return _lastError; }

Q_SIGNALS:
    // 伪终端输出端有数据可读时发射。用 readAll() 取走缓冲。
    void readyRead();

private Q_SLOTS:
    void pollOutput();

private:
#ifdef Q_OS_WIN
    HPCON _hPC{nullptr};              // ConPTY 句柄
    HANDLE _hPipeIn{nullptr};         // ConPTY → 主程序（读输出）
    HANDLE _hPipeOut{nullptr};        // 主程序 → ConPTY（写输入）
    HANDLE _hProcess{nullptr};        // 子进程句柄
    HANDLE _hThread{nullptr};         // 子进程主线程句柄
#else
    int _masterFd{-1};                // PTY 主端 fd（读输出 + 写输入）
    int _childPid{-1};                // 子进程 PID
#endif
    QByteArray _readBuffer;           // 输出缓冲（poll 时填充）
    bool _running{false};
    QString _lastError;
    class QTimer* _pollTimer{nullptr};

    void cleanup();
};

#endif // CONPTYPROCESS_H

