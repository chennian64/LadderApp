#include "BackgroundCommandManager.h"
#include "ShellResolver.h"   // 执行层方言：Git Bash / PowerShell 回退
// 进程树容器（Job Object / 进程组）。与 FileToolEngine 共用一份实现：taskkill /T 对
// Git Bash fork 出来的进程无效这条坑只该踩一次。header-only，不加编译单元。
#include "ProcessJob.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QHash>
#include <QRandomGenerator>
#include <QProcess>
#include <QProcessEnvironment>
#include <QTextStream>
#include <QThread>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
#ifdef Q_OS_UNIX
#include <signal.h>
#include <cerrno>
#endif

const char* BackgroundCommandManager::kDoneSentinel = "<<<BG_DONE>>>";

// tasksJson 状态扫描窗口：完成哨兵永远追加在日志末尾、展示尾部最多 2000 字符，
// 64KB 足够且结果与大窗口一致；轮询热路径上省掉每 2s 一次的 MB 级读取 + 转换。
static constexpr int kStatusScanChars = 64 * 1024;

// 前置声明：readLogTail 定义在文件后部，isTaskFinished 先使用它。
static QString readLogTail(const QString& path, int maxChars);

// ── 每个后台任务的进程树容器 ──
// 后台命令是 startDetached 起来的：我们既不持有 QProcess，也就没有 QProcess::kill
// 可用，早先 kill() 直接 taskkill /T —— 实测对 Git Bash 无效（杀掉 bash 之后它 fork
// 出的进程依然存活，正是 du.exe 超时后跑满 17 分钟那类残留）。Job Object 靠创建时
// 继承而不靠父子关系，attach 之后 fork 出来的一切都在组内，TerminateJobObject 一次全清。
//
// 键用任务 id 而不是 pid：pid 会被系统回收复用，复用时按 pid 查会拿到**别人的**进程树，
// 一次 kill 就误杀无关任务。
//
// registry 故意不析构（heap 单例）：DLL 卸载 / 静态析构顺序里再有 kill() 也不会碰到
// 已销毁的对象；漏掉的句柄由进程退出统一回收。
struct BgJobRegistry {
    QMutex mutex;
    QHash<QString, ProcessJob*> jobs;
};

static BgJobRegistry& bgJobRegistry()
{
    static BgJobRegistry* reg = new BgJobRegistry;   // 故意泄漏，见上
    return *reg;
}

static void storeBgJob(const QString& id, ProcessJob* job)
{
    BgJobRegistry& reg = bgJobRegistry();
    QMutexLocker lock(&reg.mutex);
    delete reg.jobs.take(id);       // 同 id 不可能有旧值；防御一次，避免句柄堆积
    if (job)
        reg.jobs.insert(id, job);
}

/// 取出并接管该任务持有的容器（调用方负责 terminate + delete）；没有则返回 nullptr。
static ProcessJob* takeBgJob(const QString& id)
{
    BgJobRegistry& reg = bgJobRegistry();
    QMutexLocker lock(&reg.mutex);
    return reg.jobs.take(id);
}

// 探测 pid 对应的进程是否仍然存活。命令以 startDetached 启动、不持有 QProcess，
// 故用系统 API 探测：Windows 用 OpenProcess+GetExitCodeProcess（STILL_ACTIVE），
// Unix 用 kill(pid, 0)（进程存在返回 0，或 EPERM 表示存在但无权限）。
static bool processAlive(qint64 pid)
{
    if (pid <= 0) return false;
#ifdef Q_OS_WIN
    HANDLE h = ::OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (!h) return false;
    DWORD code = 0;
    const BOOL ok = ::GetExitCodeProcess(h, &code);
    ::CloseHandle(h);
    if (!ok) return false;
    return code == STILL_ACTIVE;
#else
    return ::kill(static_cast<pid_t>(pid), 0) == 0 || errno == EPERM;
#endif
}

// 完成态判定：日志含 sentinel，或底层进程已不存在（pid 已退出）。
// 只依赖 sentinel 时，进程异常退出（外部强杀/系统关机/外层脚本崩溃）但未及写入
// 完成标记，任务会永久卡在"运行中"且无法清除。
bool BackgroundCommandManager::isTaskFinished(const BackgroundCommandEntry& e) const
{
    const QString content = readLogTail(e.logPath, 1 << 20);
    if (content.contains(QLatin1String(kDoneSentinel)))
        return true;
    return !processAlive(e.pid);
}

BackgroundCommandManager::BackgroundCommandManager() {}

BackgroundCommandManager::~BackgroundCommandManager()
{
    stopAll();
}

// ── helpers ─────────────────────────────────────────────────────────

QString BackgroundCommandManager::logPathFor(const QString& sessionDir, const QString& id) const
{
    return QDir::cleanPath(sessionDir + QLatin1Char('/') + id + QStringLiteral(".log"));
}

QString BackgroundCommandManager::scriptPathFor(const QString& sessionDir, const QString& id) const
{
#ifdef Q_OS_WIN
    // 脚本后缀跟着执行层走：Git Bash 用 .sh，回退档（PowerShell）用 .ps1。
    // 后缀写错时 bash 仍会照解析，但 .ps1 里的 PowerShell 语法会变成一堆语法错误，
    // 排查成本远高于在这里判一次方言。
    return QDir::cleanPath(sessionDir + QLatin1Char('/') + id
                           + (shellIsGitBash() ? QStringLiteral(".sh") : QStringLiteral(".ps1")));
#else
    return QDir::cleanPath(sessionDir + QLatin1Char('/') + id + QStringLiteral(".sh"));
#endif
}

// 内层脚本只承载用户命令原文；外层脚本（scriptPathFor）语法固定，负责追加 sentinel。
QString BackgroundCommandManager::innerScriptPathFor(const QString& sessionDir, const QString& id) const
{
#ifdef Q_OS_WIN
    return QDir::cleanPath(sessionDir + QLatin1Char('/') + id
                           + (shellIsGitBash() ? QStringLiteral(".cmd.sh") : QStringLiteral(".cmd.ps1")));
#else
    return QDir::cleanPath(sessionDir + QLatin1Char('/') + id + QStringLiteral(".cmd.sh"));
#endif
}

// 读日志尾部（从 maxChars 以内最近的换行开始），避免把 MB 级输出全量塞给 LLM。
// 只 seek 到文件尾部读所需窗口、绝不 readAll：日志可达上百 MB，全量读 + 整文件
// UTF-16 转换发生在 GUI 线程的 2s 轮询里（见 AIChatRender::perfLog 同类注释），
// 会把 QtWebEngine 帧调度卡停。
static QString readLogTail(const QString& path, int maxChars)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return QStringLiteral("(no output written to log yet)");
    // 多读 4KB：截断起点要跳到下一个换行做行首对齐，seek 落点还可能是半个 UTF-8
    // 字符——两者都在那之前，会被换行对齐顺带丢掉。
    const qint64 window = qint64(maxChars) + 4096;
    const qint64 size = f.size();
    if (size > window)
        f.seek(size - window);
    QByteArray raw = f.readAll();
    if (raw.size() > maxChars) {
        int start = raw.size() - maxChars;
        int nl = raw.indexOf('\n', start);
        if (nl > start) start = nl + 1;
        return QString::fromUtf8(raw.mid(start)) + QStringLiteral("\n...[truncated by BackgroundCommandManager]");
    }
    return QString::fromUtf8(raw);
}

// 一个任务日志的判定结果 + 产生它的文件状态。mtime/size 没变，日志就一个字都没变，
// 于是"有没有 sentinel""exitCode 多少""tail 是什么"三个结论全都不会变。
struct BgLogState {
    qint64 mtimeMs{-1};
    qint64 size{-1};
    bool finished{false};
    bool hasExitCode{false};
    int exitCode{-1};
    QString tail;
};

// 跨调用缓存，键是日志路径。上限只是兜底（一次会话的后台任务数是个位数）。
static QHash<QString, BgLogState> s_logStates;
static QMutex s_logStatesMutex;

// tasksJson 的每次判定都要读日志，而它是前端 2s 一次的轮询：实测 p50 18ms / p90 50ms /
// max 329ms（perf_probe.log 2026-10-30，1534 次调用），全部花在重复读同一段没变过的
// 日志上 —— 每任务每次扫最后 64KB，再为 tail 读一次 2KB。这里先用 stat 判"内容有没有
// 变"，没变就直接复用上次的结论，只剩两次 stat（微秒级）。
static BgLogState readLogState(const QString& path, qint64 pid)
{
    const QFileInfo fi(path);
    const qint64 mtimeMs = fi.exists() ? fi.lastModified().toMSecsSinceEpoch() : -1;
    const qint64 size = fi.exists() ? fi.size() : -1;

    {
        QMutexLocker lock(&s_logStatesMutex);
        auto it = s_logStates.constFind(path);
        if (it != s_logStates.constEnd() && it->mtimeMs == mtimeMs && it->size == size) {
            BgLogState cached = *it;
            // 日志没变，但进程可能在两次轮询之间退出了：结论要翻成"已完成"。
            // tail / exitCode 仍是缓存值 —— 日志没变，那两样也不会变。
            if (cached.finished || processAlive(pid))
                return cached;
            cached.finished = true;
            s_logStates.insert(path, cached);
            return cached;
        }
    }

    // 未命中（新任务 / 日志刚写过）：按原口径重算
    BgLogState st;
    st.mtimeMs = mtimeMs;
    st.size = size;
    const QString content = readLogTail(path, kStatusScanChars);
    const int donePos = content.lastIndexOf(QLatin1String(BackgroundCommandManager::kDoneSentinel));
    if (donePos >= 0) {
        st.finished = true;
        const QString body = content.left(donePos);
        st.tail = body.size() > 2000 ? body.right(2000) : body;
        const QString sentinel = content.mid(donePos);
        const int eq = sentinel.indexOf(QLatin1Char('='));
        if (eq >= 0) {
            st.hasExitCode = true;
            st.exitCode = sentinel.mid(eq + 1).trimmed().section(QLatin1Char(' '), 0, 0).toInt();
        }
    } else if (!processAlive(pid)) {
        // 进程退出但日志无完成标记：退出码未知
        st.finished = true;
        st.tail = readLogTail(path, 2000);
    } else {
        st.tail = readLogTail(path, 2000);
    }

    QMutexLocker lock(&s_logStatesMutex);
    if (s_logStates.size() >= 64)
        s_logStates.clear();
    s_logStates.insert(path, st);
    return st;
}

void BackgroundCommandManager::appendDoneSentinel(const QString& logPath, int exitCode, const QString& tag)
{
    QFile f(logPath);
    if (!f.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text))
        return;
    f.write(QStringLiteral("%1 exit=%2%3\n")
                .arg(QLatin1String(kDoneSentinel)).arg(exitCode)
                .arg(tag.isEmpty() ? QString() : QStringLiteral(" ") + tag)
                .toUtf8());
}

// ── public API ──────────────────────────────────────────────────────

QString BackgroundCommandManager::start(const QString& sessionDir, const QString& command,
                                        const QString& workdir, QString& errorOut)
{
    return start(sessionDir, command, workdir, errorOut, QMap<QString, QString>());
}

QString BackgroundCommandManager::start(const QString& sessionDir, const QString& command,
                                        const QString& workdir, QString& errorOut,
                                        const QMap<QString, QString>& secretEnv)
{
    const QString id = QStringLiteral("bg_%1_%2")
        .arg(QDateTime::currentMSecsSinceEpoch())
        .arg(QRandomGenerator::global()->generate() & 0xffff, 4, 16, QLatin1Char('0'));

    QDir dir(sessionDir);
    if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
        errorOut = QStringLiteral("Cannot create background temp dir: %1").arg(sessionDir);
        return {};
    }

    const QString logPath = logPathFor(sessionDir, id);
    const QString outerPath = scriptPathFor(sessionDir, id);
    const QString innerPath = innerScriptPathFor(sessionDir, id);

    // 内外两层脚本：内层承载用户命令原文（解析错误/exit 只中断内层），外层语法固定、
    // 负责执行内层并兜底追加 sentinel，保证"进程结束 ⇒ 日志必有完成标记"。
    // 否则命令含 PS5.1 不支持的 && 或 exit 语句时整个脚本中断，日志无 sentinel，
    // 前端任务状态会永久卡在"运行中"。
    QString inner = command;
    QString outer;
#ifdef Q_OS_WIN
    if (shellIsGitBash()) {
        // Git Bash：内层就是原始命令（POSIX 语义，&& / 管道 / exit 都按直觉工作）。
        // 外层再起一个 bash 跑内层，是为了让内层里的 exit 只结束自己，sentinel 仍会落盘。
        const QString bashMsys = toMsysPath(activeShell().program);
        const QString innerMsys = toMsysPath(innerPath);
        const QString logMsys = toMsysPath(logPath);
        outer = QStringLiteral(
            "export LANG=en_US.UTF-8\n"
            "'%4' '%2' > '%1' 2>&1\n"
            "echo \"%3 exit=$?\" >> '%1'\n")
            .arg(logMsys, innerMsys, QLatin1String(kDoneSentinel), bashMsys);
    } else {
        inner = QStringLiteral(
            "[Console]::OutputEncoding=[System.Text.Encoding]::UTF8\n"
            "$ErrorActionPreference='Continue'\n"
            "%1\n"
            "$global:__BG_EC=$LASTEXITCODE\n"
            "if($null -eq $global:__BG_EC){$global:__BG_EC=if($?){0}else{1}}\n"
            "exit $global:__BG_EC\n").arg(command);

        // 外层：2>&1 合并 stderr 后经 Out-File -Encoding utf8 显式写 UTF-8
        // （PS5.1 的 *> 重定向默认写 UTF-16LE，会乱码）；子 powershell 的退出码即任务退出码。
        outer = QStringLiteral(
            "[Console]::OutputEncoding=[System.Text.Encoding]::UTF8\n"
            "try {\n"
            "  & powershell.exe -NoProfile -NoLogo -ExecutionPolicy Bypass -File '%2' 2>&1 | Out-File '%1' -Encoding utf8\n"
            "} finally {\n"
            "  $ec=$LASTEXITCODE; if($null -eq $ec){$ec=1}\n"
            "  Write-Output ('%3 exit=' + $ec) | Out-File '%1' -Append -Encoding utf8\n"
            "}\n").arg(logPath, innerPath, QLatin1String(kDoneSentinel));
    }
#else
    // macOS / Linux: POSIX sh。LANG 强制 UTF-8 输出由外层 export 后被内层 sh 继承。
    outer = QStringLiteral(
        "export LANG=C.UTF-8 2>/dev/null || export LANG=en_US.UTF-8 2>/dev/null || true\n"
        "sh '%2' > '%1' 2>&1\n"
        "echo \"%3 exit=$?\" >> '%1'\n")
        .arg(logPath, innerPath, QLatin1String(kDoneSentinel));
#endif

    auto writeScript = [](const QString& path, const QString& content, QString* err) -> bool {
        QFile f(path);
        if (!f.open(QIODevice::WriteOnly)) {
            *err = QStringLiteral("Cannot write background script: %1").arg(path);
            return false;
        }
        f.write(content.toUtf8());
        return true;
    };
    if (!writeScript(innerPath, inner, &errorOut))
        return {};
    if (!writeScript(outerPath, outer, &errorOut))
        return {};

    qint64 pid = 0;
    QString program;
    QStringList args;
#ifdef Q_OS_WIN
    if (shellIsGitBash()) {
        // Git Bash: `bash <script>` 直接跑外层 .sh（Git Bash 自带，无需可执行位）。
        program = activeShell().program;
        args = { toMsysPath(outerPath) };
    } else {
        // 回退档：powershell.exe -File 运行外层 .ps1。-ExecutionPolicy Bypass 允许本机脚本。
        program = QStringLiteral("powershell.exe");
        args = { QStringLiteral("-NoProfile"), QStringLiteral("-NoLogo"),
                 QStringLiteral("-ExecutionPolicy"), QStringLiteral("Bypass"),
                 QStringLiteral("-File"), outerPath };
    }
#else
    // macOS / Linux: `sh <script>` 运行外层 .sh（POSIX sh 两平台自带，无需可执行位）。
    program = QStringLiteral("sh");
    args = { outerPath };
#endif
    QString wd = workdir;
    if (wd.isEmpty() || !QDir(wd).exists())
        wd = QDir::tempPath();
    // 无 secret 时保持原来的静态 startDetached（行为与历史版本逐字一致）；有 secret 时
    // 只有成员版能带环境（静态版没有环境参数，子进程只能继承父进程环境）。
    bool started = false;
    if (secretEnv.isEmpty()) {
        started = QProcess::startDetached(program, args, wd, &pid);
    } else {
        QProcess proc;
        proc.setProgram(program);
        proc.setArguments(args);
        proc.setWorkingDirectory(wd);
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        for (auto it = secretEnv.constBegin(); it != secretEnv.constEnd(); ++it)
            env.insert(it.key(), it.value());
        proc.setProcessEnvironment(env);
        started = proc.startDetached(&pid);
    }
    if (!started) {
        errorOut = QStringLiteral("Failed to start background command: %1").arg(program);
        return {};
    }

    // 进程刚起来就入组：bash 之后 fork 的一切都继承这个 job，kill 时才能一次收干净
    // （taskkill /T 对 Git Bash 的 fork 子进程无效）。入组失败只是降级到 taskkill
    // 兜底，不影响启动本身。
    auto* treeJob = new ProcessJob;
    if (treeJob->attach(pid))
        storeBgJob(id, treeJob);
    else
        delete treeJob;

    {
        QMutexLocker lock(&_mutex);
        _entries[id] = { id, logPath, command, pid, QDateTime::currentMSecsSinceEpoch() };
    }
    return id;
}

QString BackgroundCommandManager::report(const QString& id) const
{
    BackgroundCommandEntry e;
    {
        QMutexLocker lock(&_mutex);
        auto it = _entries.constFind(id);
        if (it == _entries.constEnd())
            return QStringLiteral("[Background command %1 not found]").arg(id);
        e = it.value();
    }

    const QString content = readLogTail(e.logPath, 1 << 20);  // 1MB 上限
    const int donePos = content.lastIndexOf(QLatin1String(kDoneSentinel));
    if (donePos >= 0) {
        const QString body = content.left(donePos);
        const QString sentinel = content.mid(donePos).trimmed();
        const QString head = body.size() > 6000
            ? QStringLiteral("...[truncated]") + body.right(6000)
            : body;
        return QStringLiteral("[Background command %1 FINISHED]\n%2\n%3")
            .arg(id, head, sentinel);
    }
    // 无 sentinel 但底层进程已退出：异常结束（外部强杀/系统关机/外层脚本崩溃），
    // 按已完成处理，避免 __bg_status 永久轮询卡死。
    if (!processAlive(e.pid))
        return QStringLiteral("[Background command %1 FINISHED (process exited without completion marker)]\n[output tail]\n%2")
            .arg(id, readLogTail(e.logPath, 2000));
    return QStringLiteral("[Background command %1 STILL RUNNING, started %2]\n[output tail]\n%3")
        .arg(id, QDateTime::fromMSecsSinceEpoch(e.startMsec).toString(Qt::ISODate),
             readLogTail(e.logPath, 2000));
}

QString BackgroundCommandManager::waitFor(const QString& id, int timeoutMs, QAtomicInt* cancelFlag) const
{
    BackgroundCommandEntry e;
    {
        QMutexLocker lock(&_mutex);
        auto it = _entries.constFind(id);
        if (it == _entries.constEnd())
            return QStringLiteral("[Background command %1 not found]").arg(id);
        e = it.value();
    }

    const qint64 startMsec = QDateTime::currentMSecsSinceEpoch();
    const qint64 deadline = startMsec + qMax(0, timeoutMs);
    for (;;) {
        // 用户中止优先：这条路径阻塞的是工具工作线程，必须能被打断。中止只放弃"这一轮
        // 的等待"，不杀进程 —— 后台任务照常跑完，完成回执仍会投递。
        if (cancelFlag && cancelFlag->loadAcquire())
            return QStringLiteral("CANCELLED");
        // 走 readLogState：stat 未变时只剩两次 stat，250ms 一次的轮询不会把日志
        // 反复读进内存（日志可达上百 MB）。完成判据与 report/tasksJson 同一口径。
        if (readLogState(e.logPath, e.pid).finished)
            return report(id);
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now >= deadline)
            break;
        QThread::msleep(static_cast<unsigned long>(qMin<qint64>(250, deadline - now)));
    }

    return report(id)
        + QStringLiteral("\n[still running %2s after the wait started — keep waiting with "
                         "`__bg_wait %1 <seconds>`, or end the turn: you are woken "
                         "automatically when it exits]")
              .arg(id)
              .arg((QDateTime::currentMSecsSinceEpoch() - startMsec) / 1000);
}

QString BackgroundCommandManager::kill(const QString& id)
{
    QString logPath;
    qint64 pid = 0;
    {
        QMutexLocker lock(&_mutex);
        auto it = _entries.find(id);
        if (it != _entries.end()) {
            logPath = it.value().logPath;
            pid = it.value().pid;
        }
    }
    if (pid > 0) {
        // 整棵树一起收：job（Windows）/ 进程组（Unix）。拿不到容器（start 时入组失败，
        // 或进程早已退出）才退回 taskkill /T —— 那条路只对普通 exe 树有效，Git Bash
        // fork 出来的进程照样漏，属于"总比什么都不做"的兜底。
        bool treeKilled = false;
        if (ProcessJob* job = takeBgJob(id)) {
            treeKilled = job->terminate();
            delete job;              // terminate 已关闭句柄，这里只释放对象
        }
        // 已 kill 过的任务条目还在表里（供 report 查最终状态），析构 stopAll / 用户再点
        // 一次终止时会走到这里：进程已经没了就不要再 spawn 一个 taskkill 去报"找不到进程"。
        if (!treeKilled && processAlive(pid))
            // 不等待：kill() 会被前端（AIChatRender::killBackgroundTask，GUI 线程）
            // 直接调用，同步等 taskkill 会把界面卡住。job 那条正常路径本来就是瞬时的。
            ProcessJob::legacyKillByPid(pid, /*waitForFinish=*/false);
    } else {
        delete takeBgJob(id);        // 进程已不在：只放句柄，不 terminate
    }
    // 被杀进程不会再走到外层脚本的 sentinel 追加，直接补写完成标记，
    // 否则任务在前端面板永久显示"运行中"，"清除已完成"也删不掉。
    if (!logPath.isEmpty())
        appendDoneSentinel(logPath, -9, QStringLiteral("[killed]"));
    return report(id) + QStringLiteral("\n[kill requested]");
}

int BackgroundCommandManager::removeFinished()
{
    QMutexLocker lock(&_mutex);
    int removed = 0;
    QStringList toDelete;
    QStringList releaseJobs;
    for (auto it = _entries.begin(); it != _entries.end();) {
        const BackgroundCommandEntry& e = it.value();
        // 完成态：日志含 sentinel，或底层进程已退出（isTaskFinished 判定）。
        // 只依赖 sentinel 时，进程异常退出（外部强杀等）会永久残留"运行中"，
        // "清除已完成"也删不掉。
        if (isTaskFinished(e)) {
            const QString dir = QFileInfo(e.logPath).absolutePath();
            toDelete << e.logPath
                     << scriptPathFor(dir, e.id)
                     << innerScriptPathFor(dir, e.id);
            releaseJobs << e.id;
            it = _entries.erase(it);
            ++removed;
        } else {
            ++it;
        }
    }
    lock.unlock();
    for (const QString& id : releaseJobs) {
        // 只放句柄、不 terminate：任务结束了，它故意留在后台的子进程不该因为
        // "清除已完成列表"被连带杀掉。
        delete takeBgJob(id);
    }
    for (const QString& f : toDelete)
        QFile::remove(f);
    return removed;
}

void BackgroundCommandManager::stopAll()
{
    QList<QString> ids;
    {
        QMutexLocker lock(&_mutex);
        ids = _entries.keys();
    }
    for (const QString& id : ids)
        kill(id);
    {
        QMutexLocker lock(&_mutex);
        _entries.clear();
    }
}

int BackgroundCommandManager::count() const
{
    QMutexLocker lock(&_mutex);
    return _entries.size();
}

QJsonArray BackgroundCommandManager::tasksJson(bool includeTail) const
{
    // 先拷条目、放锁，再读日志：读日志是文件 IO，持着 _mutex 做会让 start/kill/report
    // 全都排队等磁盘（后台命令写日志、换状态走的是同一把锁）。
    QList<BackgroundCommandEntry> entries;
    {
        QMutexLocker lock(&_mutex);
        entries.reserve(_entries.size());
        for (auto it = _entries.constBegin(); it != _entries.constEnd(); ++it)
            entries.append(it.value());
    }

    QJsonArray arr;
    for (const auto& e : entries) {
        QJsonObject o;
        o[QStringLiteral("id")] = e.id;
        o[QStringLiteral("command")] = e.command;
        o[QStringLiteral("logPath")] = e.logPath;
        o[QStringLiteral("pid")] = qint64(e.pid);
        o[QStringLiteral("startMsec")] = qint64(e.startMsec);

        // 完成状态：日志尾部含 sentinel，或底层进程已退出（与 report() 同口径）。
        // stat 缓存命中时这一步只剩两次 stat —— 原来每条目每 2s 重扫最后 64KB
        // 再读 2KB tail，实测 p50 18ms / max 329ms（见 readLogState）。
        const BgLogState st = readLogState(e.logPath, e.pid);
        o[QStringLiteral("running")] = !st.finished;
        o[QStringLiteral("exitCode")] = st.hasExitCode ? QJsonValue(st.exitCode)
                                                       : QJsonValue(QJsonValue::Null);
        if (includeTail)
            o[QStringLiteral("tail")] = st.tail;
        arr.append(o);
    }
    return arr;
}