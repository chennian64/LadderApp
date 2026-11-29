#ifndef BACKGROUNDCOMMANDMANAGER_H
#define BACKGROUNDCOMMANDMANAGER_H

#include <QString>
#include <QMap>
#include <QMutex>
#include <QJsonArray>
#include <QJsonObject>
#include <QAtomicInt>
#include "mddefines.h"

/// 后台长程命令条目：记录 id、日志文件、命令、pid、启动时间。
struct BackgroundCommandEntry {
    QString id;
    QString logPath;
    QString command;
    qint64 pid{0};
    qint64 startMsec{0};
};

/// 长程 bash 命令管理器（OpenHands/Claude Code 风格）。
///
/// 关键点：命令以 QProcess::startDetached 完全脱离父进程在后台运行，输出重定向到
/// 会话级临时目录下的日志文件，脚本结束时在日志末尾追加 sentinel 行 "<<<BG_DONE>>> exit=N"
/// 作为完成标记。这样：
///   - 不持有 QProcess 对象，无线程亲和性问题（detached 进程与调用线程无关）；
///   - 完成检测只依赖日志文件里的 sentinel 行是否存在，无需对 pid 做存活探测；
///   - 工具调用可立即返回，AI 稍后通过 __bg_status <id> 轮询同一日志文件取结果。
///
/// 平台策略（与 executeShell 的短程分支保持一致）：
///   - Windows 且探测到 Git Bash: 命令原文写入内层 <id>.cmd.sh，外层固定语法的 <id>.sh
///     用 `bash <外层>` 启动子 bash 执行内层脚本；kill 用 Job Object 一次收整棵树。
///   - Windows 无 Git Bash（回退档）: 内外两层 .ps1，powershell.exe -File 启动。
///   - macOS/Linux (Q_OS_UNIX): 同样内外两层 .sh，用 `sh <外层>` 启动；
///     kill 用 kill(-pid) 连进程组杀（组的建立见 ProcessJob.h）。
///
/// 内外两层是完成检测可靠性的关键：用户命令若含解析错误（如回退档 PS5.1 不支持 &&）
/// 或 exit 语句，只会中断内层脚本；外层模板语法固定并追加 sentinel 行，
/// 保证"进程结束 ⇒ 日志必有 sentinel"，前端状态才不会永久卡在 running。
///
/// 进程树：命令以 startDetached 启动，不持有 QProcess，所以 kill 不能靠 QProcess::kill
/// （那只终结一个进程），也不能靠 taskkill /T（实测对 Git Bash fork 出来的进程完全无效
/// —— 见 ProcessJob.h）。Windows 改为启动后立刻放进独立 Job Object，kill 时
/// TerminateJobObject 连 fork 出的孙进程一起清；Unix 侧靠进程组，且组 id 必须用
/// getpgid() 查 —— Qt 把 setsid() 放在 double-fork 的中间层，目标的 pgid 并不等于它
/// 自己的 pid（见 ProcessJob::attach 的注释与实测数据）。
///
/// ponytail ceiling: 每个命令是独立分离进程，不共享会话状态（无 cd 持久化），
/// 与 executeShell 的短程行为一致。升级路径固化为常驻 shell session +
/// 管道（Claude Code 的做法），代价是线程亲和与超时管理。
class MDLIB_EXPORT BackgroundCommandManager {
public:
    BackgroundCommandManager();
    ~BackgroundCommandManager();

    /// 启动一个后台命令，输出写入 <sessionDir>/<id>.log。返回 id，失败返回空串并置 errorOut。
    QString start(const QString& sessionDir, const QString& command,
                  const QString& workdir, QString& errorOut);

    /// 同 start，但额外把 secretEnv（键 `SECRET_<NAME>`）注入**子进程环境**。
    /// 单独开重载而不是给 start 加默认参数：本类跨 DLL 导出，改既有签名会改掉
    /// 导出符号的名字，消费方得全量重编。值为敏感凭据，只能存在于子进程环境中，
    /// 绝不能写进落盘的脚本/日志（脚本里写明文等于泄露）。
    QString start(const QString& sessionDir, const QString& command,
                  const QString& workdir, QString& errorOut,
                  const QMap<QString, QString>& secretEnv);

    /// 查询后台命令状态：未完成返回 "STILL RUNNING" + 日志尾部；完成返回完整输出 + exit code。
    QString report(const QString& id) const;

    /// 阻塞等待后台命令结束：任务一结束立刻返回其完整报告（同 report()）；
    /// 等到 timeoutMs 仍未结束，则返回"仍在运行 + 当前日志尾部"。id 不存在立即返回 not found。
    ///
    /// 存在的理由：提示词一直写着"完成会自动唤醒，不要轮询"，但模型不放心，于是写出
    /// `sleep 90; __bg_status <id>` —— 90 秒里白占一个 shell，且拼在 `;` 后面的伪命令
    /// 落到真实 shell 只会拿到 127。这里给它一个"能等"的正规口子：宿主线程按 250ms
    /// 粒度查完成态，编译 6 秒就 6 秒返回，不用猜时长、不起进程。
    /// cancelFlag 非空时每轮检查一次，用户点停止能立刻退出（sleep 做不到）。
    QString waitFor(const QString& id, int timeoutMs, QAtomicInt* cancelFlag) const;

    /// 强制终止后台命令并返回其日志报告。
    QString kill(const QString& id);

    /// 移除所有已完成（非 running）的任务，并删除其日志/脚本文件。返回移除数量。
    int removeFinished();

    /// 终止所有后台命令（FileToolEngine 析构时调用）。
    void stopAll();

    /// 当前追踪的后台命令数（自检/调试用）。
    int count() const;

    /// 返回所有后台任务的结构化列表（供 UI/桥使用）。
    /// 每项：{id, command, logPath, pid, startMsec, running, exitCode}，includeTail 时再加
    /// tail。tail 只给完成通知拼回执正文（BackgroundTaskWatcher）；概览卡片不显示输出，
    /// 轮询传 false —— 日志每写一行 tail 就变一次，前端会跟着整页重渲染。
    QJsonArray tasksJson(bool includeTail = true) const;

    static const char* kDoneSentinel;

private:
    QString logPathFor(const QString& sessionDir, const QString& id) const;
    QString scriptPathFor(const QString& sessionDir, const QString& id) const;
    QString innerScriptPathFor(const QString& sessionDir, const QString& id) const;

    /// 直接向日志末尾追加 sentinel 行，作为完成状态的兜底写入（kill/stopAll 用）。
    void appendDoneSentinel(const QString& logPath, int exitCode, const QString& tag);

    /// 判定任务是否已完成：日志含 sentinel，或底层进程已不存在（pid 已退出）。
    /// 后者用于修复进程异常退出但未及写入完成标记时（外部强杀/系统关机/外层脚本崩溃），
    /// 任务在前端永久显示"运行中"且"清除已完成"也删不掉的残留问题。
    bool isTaskFinished(const BackgroundCommandEntry& e) const;

    mutable QMutex _mutex;  // _entries 会在多个 worker 线程并发读写
    QMap<QString, BackgroundCommandEntry> _entries;
};

#endif