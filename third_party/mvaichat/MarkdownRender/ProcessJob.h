#ifndef PROCESSJOB_H
#define PROCESSJOB_H

// ── 一条命令的「进程树容器」（内部头，不导出、不进 DLL ABI）──
//
// 为什么需要它：QProcess::kill()（以及 startDetached 之后自己 kill(pid)）都只终结
// **一个**进程 —— Windows 上是 TerminateProcess 单个句柄，Unix 上是 SIGKILL 单个 PID，
// 命令里再 fork 出来的子进程一概不受影响。实测代价：一条 `du -sh MV` 超时后 bash 被杀了，
// du.exe 却继续跑满 17 分钟啃磁盘，会话侧看到的是"执行失败"、机器侧还在满负荷 I/O。
//
// Windows 上不能用 taskkill /T 兜底：Git Bash fork 出来的进程在 Windows 进程表里并不是
// bash 的子进程（实测：taskkill /PID <bash> /T /F 之后 sleep.exe 依然存活，而按 winpid
// 单独 /F 立刻能杀）。Job Object 不依赖父子关系 —— 进程创建时自动继承所属 job，所以只要
// 在目标进程起来后**立刻**把它放进去，它之后 fork 出来的一切都在组内，
// TerminateJobObject 一次全清（实测 job 内 3 个进程，终止后存活 0）。
//
// 顺序也不能反：父进程一旦先死，它那棵"树"就再没人认得出来（Windows 不像 Unix 那样把
// 孤儿重挂到 init），所以 attach 必须在 terminate 之前、且越早越好。
//
// Unix 侧有个和 Windows 完全不同的坑，见 attach() 里的注释：进程组 id 必须**查**出来，
// 不能拿 pid 顶替。Qt 的 startDetached 把 setsid() 放在 double-fork 的中间层，目标进程
// 只是继承了那个组，pgid 是中间层（已退出）的 pid。
//
// 不设 JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE：句柄关闭时不该连带杀进程，否则"命令结束后
// 故意留在后台的子进程"会被误伤，与改动前语义不符。

#include <QtGlobal>
#include <QString>
#include <QStringList>
#include <QProcess>

#ifdef Q_OS_WIN
#  include <windows.h>
#else
#  include <signal.h>
#  include <sys/types.h>
#endif

class ProcessJob
{
public:
    ProcessJob() = default;
    ~ProcessJob() { close(); }

    // 句柄是内核对象，但语义上跟着这条命令走：禁止拷贝，免得两个对象关同一个句柄。
    ProcessJob(const ProcessJob&) = delete;
    ProcessJob& operator=(const ProcessJob&) = delete;

    /// 把 pid 放进新 job（Windows）/ 记下它所属的进程组（Unix）。
    /// 必须在进程起来之后立刻调用：晚一步就会漏掉已经 fork 出去的子进程。
    /// 返回 false 表示没拿到容器，调用方应退回 legacyKillByPid() 的弱兜底。
    bool attach(qint64 pid)
    {
        close();
        _pid = pid;
        if (pid <= 0)
            return false;
#ifdef Q_OS_WIN
        _job = ::CreateJobObjectW(nullptr, nullptr);
        if (!_job)
            return false;
        HANDLE h = ::OpenProcess(PROCESS_SET_QUOTA | PROCESS_TERMINATE, FALSE,
                                 static_cast<DWORD>(pid));
        if (!h || !::AssignProcessToJobObject(_job, h)) {
            // 建组失败（宿主本身在不支持嵌套 job 的容器里等）：不留半成品句柄。
            if (h)
                ::CloseHandle(h);
            close();
            return false;
        }
        ::CloseHandle(h);
        return true;
#else
        const pid_t p = static_cast<pid_t>(pid);
        // 进程组 id 必须查，不能拿 pid 顶替。Qt 的 startDetached 是 double-fork：
        // setsid() 在**中间层**执行，真正跑命令的孙进程只是继承那个组，于是
        // pgid 是中间层（此时已退出）的 pid，不等于目标自己的 pid。
        // 实测（WSL2，三进程带 marker）：按 pid 组杀 kill(-pid) 返回 ESRCH、四个
        // 进程一个不掉；按 getpgid() 查到的那一个组杀，全清。
        const pid_t pg = ::getpgid(p);
        // 失败就清空，别留下一个"能杀主进程"的半成品：terminate() 返回 false 时
        // 调用方会走 legacyKillByPid()，那条路是显式的、也带着同样的 pid 复用风险，
        // 不该由这里偷偷替它做掉。
        if (pg <= 0) {
            close();
            return false;
        }
        // 和调用方同组时绝不连组杀 —— 那等于把宿主自己（MVAIChat）一起 SIGKILL。
        // 走到这里说明启动方没给子进程建新组（setChildProcessModifier 未生效、
        // 或调用方自己就是在这个组里 fork 的），只能退回单进程杀。
        if (pg == ::getpgrp()) {
            close();
            return false;
        }
        _pgid = pg;
        return true;
#endif
    }

    /// 终止整棵树。返回 false 表示没有可用容器（未 attach / 建组失败 / 目标已退出）。
    bool terminate()
    {
#ifdef Q_OS_WIN
        if (!_job)
            return false;
        const bool ok = ::TerminateJobObject(_job, 1) != FALSE;
        close();
        return ok;
#else
        const pid_t pg = _pgid;
        const pid_t p = static_cast<pid_t>(_pid);
        if (pg <= 0 && p <= 0)
            return false;
        close();   // 与 Windows 分支对齐：收过一次就不再声称持有，避免重复 kill 到复用的组
        // 负 id 即整个进程组；组不存在时返回 ESRCH，不会误伤别的组
        // （也正因为如此，attach 必须先确认它不是调用方自己的组）。
        //
        // 已知取舍：这里没有校验"pid 还在、且它的组没变"。加了反而会漏掉最该收的场景
        // —— bash 已退出、孙进程还活着（du 那种残留），此时 getpgid(pid) 是 -1。
        // 代价是极低概率下 pgid 被系统复用后误杀无关进程组；Windows 的 job 句柄
        // 绑的是进程对象，退出后变空 job，没有这个问题。
        if (pg > 0 && ::kill(-pg, SIGKILL) == 0)
            return true;
        return p > 0 && ::kill(p, SIGKILL) == 0;   // 组没建成时至少把主进程杀掉
#endif
    }

    /// 是否持有能一次性收全树的容器。
    bool holdsTree() const
    {
#ifdef Q_OS_WIN
        return _job != nullptr;
#else
        return _pgid > 0;
#endif
    }

    /// 只放句柄，不杀进程（正常结束 / 析构时用）。
    void close()
    {
#ifdef Q_OS_WIN
        if (_job) {
            ::CloseHandle(_job);
            _job = nullptr;
        }
#else
        _pgid = 0;
#endif
        _pid = 0;
    }

    /// taskkill /T 弱兜底：只对普通 exe 树有效，Git Bash fork 出来的进程照样漏。
    /// 留着它是因为 attach 失败时总比什么都不做好，但不要指望它。
    ///
    /// waitForFinish=false 用于**可能在 GUI 线程上调用**的路径（前端点"终止任务"）：
    /// taskkill 起不来时要等满 5s 才超时，同步等会把界面卡住；老的 startDetached
    /// 就是纯投递。短程 executeShell 在自己的工作线程里，需要它真的落地再读残留输出。
    ///
    /// Unix 侧这里只有单进程 SIGKILL（没有"父进程反查子树"这回事），
    /// 所以真正能收全树的只有 attach() 成功之后的 terminate()。
    static void legacyKillByPid(qint64 pid, bool waitForFinish = true)
    {
        if (pid <= 0)
            return;
#ifdef Q_OS_WIN
        const QStringList args{QStringLiteral("/PID"), QString::number(pid),
                               QStringLiteral("/T"), QStringLiteral("/F")};
        if (!waitForFinish) {
            QProcess::startDetached(QStringLiteral("taskkill"), args);
            return;
        }
        QProcess killer;
        killer.setProcessChannelMode(QProcess::MergedChannels);
        killer.start(QStringLiteral("taskkill"), args);
        if (!killer.waitForFinished(5000))
            killer.kill();
#else
        Q_UNUSED(waitForFinish);   // Unix 的 SIGKILL 本身就是即时投递，没有可等的东西
        ::kill(static_cast<pid_t>(pid), SIGKILL);
#endif
    }

private:
    qint64 _pid = 0;
#ifdef Q_OS_WIN
    HANDLE _job = nullptr;
#else
    pid_t _pgid = 0;   // 真实进程组 id，attach 时用 getpgid() 查出来的
#endif
};

#endif // PROCESSJOB_H
