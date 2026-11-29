#ifndef GITMANAGER_H
#define GITMANAGER_H
#include <QObject>
#include <QString>
#include <QStringList>
#include <QJsonObject>
#include <QJsonArray>
#include <QMutex>
#include <QFuture>
#include <atomic>
#include <functional>
#include <memory>
#include "MVAIChat_global.h"

// 集中执行 git 命令并通过 JSON 暴露给前端（assistant-ui-build）。
// 复用现有 terminal 桥接模式：AIChatRender 持有本类指针并转发调用。
// 写操作与慢查询一律异步（专属线程池 + QFuture）：QWebChannel 对 QFuture 返回值
// 自动延迟响应，前端回调在操作真正结束时才触发，期间 GUI 线程零阻塞
// （原实现在 GUI 线程同步 QProcess 等待，push/pull 等网络操作全程卡死界面）。
class MVAICHAT_EXPORT GitManager : public QObject {
    Q_OBJECT
public:
    explicit GitManager(QObject* parent = nullptr);
    ~GitManager() override;   // 置存活标志，防止后台 status 刷新线程访问已销毁对象

    // 设置 git 命令的工作目录（= 项目目录）。切换项目时同步刷新。
    void setWorkDir(const QString& dir);
    QString workDir() const { return m_workDir; }

    // ── 只读查询（返回 JSON，前端直接消费）──
    // 当前分支 / ahead-behind / 文件变更 / 分支 / 提交历史的聚合视图。
    // 非 git 仓库时返回 { "error": "..." }。
    Q_INVOKABLE QJsonObject status() const;
    // 立即作废状态缓存并排一次后台重建，用于「这个仓库刚被外部进程改写」的场景
    // （工作区面板监视 .git/HEAD 与 index）。不能用 status() 代替：TTL 内它直接返回旧
    // 对象且不排重建，调用方会以为新状态马上就绪，实际要等到下一次轮询。
    // GUI 线程调用；本函数不做任何 git 子进程，立即返回。重建完成仍走 gitChanged()。
    void refreshStatusAsync() const;
    // 分支列表（同步）——只在后台 statusSync 里用，绝不能暴露给 WebChannel：
    // 前端调 Q_INVOKABLE 会在 GUI 线程跑 for-each-ref 子进程（切工程/刷新即卡顿）。
    // 前端的分支菜单走 branchesForUi()（QFuture 异步）。
    QJsonArray branches() const;
    // 提交历史。status() 固定只要 50 条（热路径，每次刷新都跑），GitView 的
    // 「加载更多」另调本方法加深窗口：图谱的分叉点常常远在 50 条之外，窗口不够
    // 就只看到一条直道。limit 夹在 [1, 5000]，<=0 视作 50。
    // 异步：QWebChannel 对 QFuture 延迟响应（Qt 6 原生），git log 子进程跑在
    // 专属线程池上，GUI 线程零阻塞。statusSync 内部热路径直接调 logSync()。
    Q_INVOKABLE QFuture<QJsonArray> log(int limit = 50) const;

    // 返回当前仓库中被 .gitignore 忽略的文件/目录列表（仅顶层，不递归展开）。
    // 缓存语义：命中缓存时零子进程、零阻塞；未命中时**立即返回旧值并在后台重读**，
    // 读完 emit gitChanged() —— 调用方按既有「收到 gitChanged 再刷」的节奏即可拿到新值。
    // 因此首次调用（或切换工作目录后）返回的可能是空列表，不要在启动路径上依赖它做一次性初始化。
    Q_INVOKABLE QStringList ignoredPaths() const;

    // 读取当前仓库的 user.name / user.email config（未设置时返回空字符串）
    Q_INVOKABLE QFuture<QJsonObject> getGitConfig() const;

    // 读取当前仓库的 remote origin URL（未设置时返回空字符串）
    Q_INVOKABLE QFuture<QString> getGitRemote() const;

    // ── 写操作（异步，成功返回 true）──
    // 返回的 QFuture 在 git 命令结束后携带成功标志；QWebChannel 会等到 future
    // 完成才响应前端，因此前端 await 到的仍是操作结果。
    // 初始化 git 仓库：git init + 设置 user config + 创建默认 .gitignore + 初始 commit
    Q_INVOKABLE QFuture<bool> initRepo(const QString& name, const QString& email);
    // Clone gitUrl into targetDir. The caller passes the **full target path**: its parent
    // must already exist as a directory and targetDir itself must not exist yet (both
    // checked up front, so an invalid request fails without spawning git). Returns true
    // once the clone finished, false otherwise; the reason then sits in lastError().
    // Runs on the git pool, never on the GUI thread — a network clone is tens of seconds
    // to minutes. Deliberately NOT runWriteAsync: a clone only writes to a *different*
    // directory on disk, so invalidating this repo's status cache and emitting
    // gitChanged() would just make the Git panel re-fetch for nothing.
    // While the returned future is pending, cloneProgress() reports the current step.
    Q_INVOKABLE QFuture<bool> cloneRepo(const QString& gitUrl, const QString& targetDir);
    // 设置仓库级 git config（user.name / user.email）
    Q_INVOKABLE QFuture<bool> setGitConfig(const QString& name, const QString& email);
    // 设置 remote origin URL（添加或更新）
    Q_INVOKABLE QFuture<bool> setGitRemote(const QString& url);
    Q_INVOKABLE QFuture<bool> stage(const QString& file);
    Q_INVOKABLE QFuture<bool> unstage(const QString& file);
    Q_INVOKABLE QFuture<bool> stageAll();
    // 所有暂存文件移出暂存区：git reset HEAD --
    Q_INVOKABLE QFuture<bool> unstageAll();
    // 放弃单个文件的工作区更改：git checkout -- <file>（不可恢复，前端需确认）
    Q_INVOKABLE QFuture<bool> discardFile(const QString& file);
    Q_INVOKABLE QFuture<bool> commit(const QString& message);
    Q_INVOKABLE QFuture<bool> push();
    Q_INVOKABLE QFuture<bool> pull();
    Q_INVOKABLE QFuture<bool> fetch();
    // 储藏当前更改 / 恢复最近一次储藏
    Q_INVOKABLE QFuture<bool> stashPush();
    Q_INVOKABLE QFuture<bool> stashPop();
    // 拣选指定提交到当前分支
    Q_INVOKABLE QFuture<bool> cherryPick(const QString& hash);
    // 把当前分支变基到指定分支：git rebase <branch>
    Q_INVOKABLE QFuture<bool> rebase(const QString& branch);
    Q_INVOKABLE QFuture<bool> checkoutBranch(const QString& name);
    Q_INVOKABLE QFuture<bool> createBranch(const QString& name, bool checkout);
    // 删除本地分支：默认 -d 安全删除（未合并的分支会被 git 拒绝），
    // force=true 用 -D 强制删除（可能丢失未合并提交，需前端二次确认）
    Q_INVOKABLE QFuture<bool> deleteBranch(const QString& name, bool force);
    // 删除远程分支：name 形如 "origin/xxx"，执行为 git push <remote> --delete <branch>
    Q_INVOKABLE QFuture<bool> deleteRemoteBranch(const QString& name);
    // 发布分支：git push --set-upstream origin <name>（本地分支尚未设置上游时）
    Q_INVOKABLE QFuture<bool> publishBranch(const QString& name);

    // ── 在远端创建仓库（GitHub / Gitee / GitLab）──
    // 本类其余接口都只跑本地 git；"远端还没有这个仓库"只能靠托管平台的 REST API 解决。
    // provider ∈ {"github","gitee","gitlab"}（大小写不敏感）。token 是对应平台的 PAT：
    // GitHub 需 repo scope、Gitee 需 projects、GitLab 需 api。
    // 成功：{ok:true, provider, fullName, webUrl, cloneUrl}
    // 失败：{ok:false, reason, status, message}
    //   reason ∈ no_token | unsupported | unauthorized | forbidden | rate_limited |
    //            conflict | invalid | network | http
    // message 是平台返回的原文（仅用于诊断，界面按 reason 翻译）。
    // 线程：QNetworkAccessManager 在 GUI 线程异步跑，QWebChannel 对 QFuture 延迟响应，
    // 前端 await 到的是"真正建完"，期间界面不阻塞。刻意不写 m_lastError —— 失败原因
    // 已经结构化回传，且这条路径与"上一次 git 命令失败"无关，不该污染面板错误横幅。
    Q_INVOKABLE QFuture<QJsonObject> createRemoteRepo(const QString& provider,
                                                      const QString& name,
                                                      bool isPrivate,
                                                      const QString& token);

    // ── 会话上下文栏：分支菜单 / 安全切分支 / 拉取 ──
    // 分支菜单数据：一次 for-each-ref + 一次 worktree list --porcelain。刻意不复用
    // status()（后者要跑 4~5 个子进程），这里只要分支与工作树占用关系。返回：
    //   { isRepo, current, detached, worktreePath,
    //     branches:  [{name,isCurrent,isRemote,upstream,worktreePath,inUse,inUseBySelf}],
    //     worktrees: [{path,head,branch,detached}] }
    // inUse 语义：该本地分支已被某个工作树 checkout（同一分支不能同时被两个工作树占用，
    // UI 据此标灰 —— 否则用户看到的是 git 原始报错）。
    Q_INVOKABLE QFuture<QJsonObject> branchesForUi() const;

    // 安全切分支。stashFirst=false 且工作区有已跟踪文件改动 → {ok:false,reason:"dirty"}
    // （前端再问是否储藏并切换）；目标分支被别的工作树占用 → {ok:false,reason:"branch_in_use"}。
    // 绝不 force：脏工作区丢改动是真实损失，宁可让用户多确认一次。
    Q_INVOKABLE QFuture<QJsonObject> switchBranch(const QString& name, bool stashFirst);

    // 拉取远程分支列表：git fetch --all --prune。工作区零改动，只更新 remote-tracking
    // refs（成功后会 emit gitChanged，前端分支菜单随之刷新）。
    Q_INVOKABLE QFuture<QJsonObject> fetchAll();

    // 拉取并更新当前分支：git pull --ff-only。强制 ff-only —— 避免在 AI 会话里带出
    // merge commit 或冲突把仓库丢进 MERGING 中间态（那比"拉不下来"昂贵得多）。
    Q_INVOKABLE QFuture<QJsonObject> pullCurrent();

    // ── Worktree（新对话的独立工作区）──
    // 列工作树：git worktree list --porcelain。返回
    //   { ok, worktrees: [{path, head, branch, detached, isCurrent, isMain}] }
    // isMain = 登记表第一行（git 的约定：主工作树永远排第一），它的 path 就是仓库根，
    // 也就是"改动合并回哪里"的落点；isCurrent = 发起查询的这个目录本身。
    // 这里刻意不存任何元数据：git 自己就是唯一真源，重启/换面板都不会漂。
    Q_INVOKABLE QFuture<QJsonObject> listWorktrees() const;

    // 建工作树。baseRef 留空 = 当前 HEAD；newBranch 留空 = 后端生成 mvai/wt-<MMdd-HHmmss>。
    // 目录固定落在仓库的**兄弟目录** <repoParent>/.mvai-worktrees/<repo>/<slug>：放仓库内部
    // 会让 git status 多出一整棵未跟踪目录。前置校验（不通过返回 {ok:false, reason, message}）：
    // 是仓库 / 不在 rebase·merge·cherry-pick 中间态 / 目标目录不存在或为空 / 分支不重名 /
    // baseRef 可解析。绝不 force。
    Q_INVOKABLE QFuture<QJsonObject> createWorktree(const QString& baseRef, const QString& newBranch);

    // 移除工作树。force=false 时 git 自己拦"有未提交改动"（前端据此再问一次）。
    // 从**主工作树**执行删除：本对象的工作目录正是要被删的那棵，而 Windows 上删不掉
    // 自己进程的 cwd。**不删分支** —— 工作树没了分支还在，合并回路仍然成立。
    Q_INVOKABLE QFuture<QJsonObject> removeWorktree(const QString& path, bool force);

    // 返回单个文件相对基准（暂存区 or HEAD）的 diff 信息，供前端在编辑器
    // 中展示变更视图。结构：
    //   { original, modified, added, removed, staged, language, fileName }
    // - staged=false (工作区改动)：基准 = 暂存区内容
    // - staged=true  (已暂存改动)：基准 = HEAD 内容
    // - 未跟踪文件：original="" , modified=文件全部内容, added=行数
    Q_INVOKABLE QFuture<QJsonObject> fileDiff(const QString& file) const;

    // 最近一次写操作的错误信息（前端可读取显示）。
    // 锁只覆盖 QString 拷贝——runGit 已改为微秒级短临界区持锁，主线程不会再
    // 排队等后台刷新线程的 git 子进程（原 ~946ms 停顿根因）
    Q_INVOKABLE QString lastError() const { QMutexLocker lock(&m_gitMutex); return m_lastError; }

    // Last progress line git clone printed, e.g. "Receiving objects:  45% (1234/2743)".
    // Empty when no clone is in flight (and cleared as soon as one ends, success or
    // failure). The frontend polls this while the clone future is pending — git's own
    // wording is shown verbatim, no translation, so it stays correct across git versions.
    Q_INVOKABLE QString cloneProgress() const { QMutexLocker lock(&m_gitMutex); return m_cloneProgress; }

Q_SIGNALS:
    // 写操作完成后触发，AIChatRender 转发为 gitUpdated() 信号推前端刷新
    void gitChanged();

private:
    QString m_workDir;
    mutable QString m_lastError;
    // 克隆进度（git clone --progress 的 stderr 最后一行）；只在克隆期间非空
    mutable QString m_cloneProgress;

    // ── status 缓存（消除 UI 主线程同步 git 子进程阻塞）──
    // status() 聚合 status/diff/branches/log 等多个 git 子进程，大仓库一次可达数百 ms。
    // 策略：缓存命中（2s TTL 内）直接返回；写操作经 runGit 写命令分类立即失效 →
    // 下次同步重建（保持写操作后立即拿到新状态的既有行为）；被动刷新路径（fileSaved、
    // gitUpdated 等）TTL 过期时返回旧值 + 后台线程重建，完成后回主线程更新缓存并
    // emit gitChanged 让前端重拉新值。缓存成员只在主线程读写（后台结果经
    // QueuedConnection 投递回来）；git 命令本身经 m_gitMutex 串行化（跨线程安全）。
    static constexpr qint64 kStatusCacheTtlMs = 2000;
    mutable QJsonObject m_statusCache;
    mutable qint64 m_statusCacheMs{0};
    mutable bool m_statusValid{false};
    mutable int m_statusGeneration{0};     // 代际计数：写操作/同步重建/启动后台刷新时递增（仅主线程）
    // 在途重建的「世代令牌」（-1 = 没有重建在跑）。刻意不用 bool：某一轮刷新被更新的
    // 一代顶掉时，它无权清除这个标记 —— 清了 status() 就会以为没有刷新在跑，既可能重复
    // 启动，也可能在被顶掉的那轮之后再没人重建（状态停在旧值，直到 30s 兜底轮询）。
    mutable int m_statusRefreshGen{-1};
    // statusSync() 最近一次构建的读命令是否全部成功（在 statusSync 内写，紧随其后的
    // 调用方读）。瞬时 git 失败（index.lock 冲突、启动超时）会产出空文件列表、
    // "HEAD detached" 假象等降级结果——发布出去前端就是一次可见的刷新闪烁，
    // 故失败时丢弃本次结果、保留上一次的值（下次轮询自动重试）。
    mutable bool m_statusBuildOk{true};
    std::shared_ptr<std::atomic_bool> m_alive{std::make_shared<std::atomic_bool>(true)};
    mutable QRecursiveMutex m_gitMutex;    // 串行化 runGit/statusSync（主线程与后台刷新线程共用）

    // ── 忽略路径列表缓存 ──
    // ignoredPaths() 要跑 `git ls-files --others --ignored`，在本仓库实测 ~330ms
    // （含 isRepo() 的 rev-parse，而本机 spawn 一个 git 子进程的地板价就有 ~124ms）。
    // 该列表只会因「.gitignore/info-exclude 规则变化」「受跟踪文件集合变化」「新建出被忽略的
    // 目录」而改变，与刷新频率无关，所以读一次缓存住即可，绝不放在每次刷新的路径上。
    // 失效时机：setWorkDir / 写命令成功 / 规则文件 mtime&size 变化 / 兜底 TTL。
    static constexpr qint64 kIgnoredCacheTtlMs = 20000;
    mutable QStringList m_ignoredCache;
    mutable QString m_ignoredSig;          // 规则文件签名，变化即需重读
    mutable qint64 m_ignoredCacheMs{0};
    mutable bool m_ignoredValid{false};
    mutable bool m_ignoredInFlight{false};

    /// 完整重建 status（原 status() 实现）：多个同步 git 子进程，可能耗时。
    QJsonObject statusSync() const;

    /// 同步读提交历史（log 的实现体）：一个 git 子进程，可能耗时。
    /// 只允许在后台线程调用：statusSync（后台）与 dispatchAsync 的 worker（后台）。
    QJsonArray logSync(int limit) const;

    /// 排一次后台 status 重建（自增世代号并记下在途令牌，见成员注释）。
    /// status() 缓存过期时与 refreshStatusAsync() 共用；只在主线程调用。
    void startStatusRebuild() const;

    /// 同步读取忽略路径列表（原 ignoredPaths() 实现）：一个 git 子进程，可能耗时。
    /// 只在后台刷新线程调用，绝不在 GUI 线程调用。
    QStringList ignoredPathsSync() const;

    /// 规则文件（.gitignore / .git/info/exclude）的 mtime&size 签名，用于判断是否需要重读。
    QString ignoredRulesSignature() const;

    /// 使忽略缓存失效，下次 ignoredPaths() 触发一次后台重读。
    void invalidateIgnored() const;

    /// 后台重读忽略列表（sig = 发起时的规则签名），完成后回主线程提交缓存并 emit gitChanged。
    void refreshIgnoredAsync(const QString& sig) const;

    // ── 异步执行（所有写操作与慢查询都走这里）──
    // work 在专属线程池上执行：只允许使用 runGit 与局部变量，不得触碰仅在主线程
    // 读写的缓存成员。返回的 QFuture 完成时携带 work 的返回值——WebChannel 会
    // 把它变成「延迟响应」，前端回调在操作真正结束时才触发。
    template <typename T>
    QFuture<T> dispatchAsync(std::function<T()> work) const;

    /// 写操作包装：work 成功后回主线程失效 status/ignored 缓存并 emit gitChanged()。
    QFuture<bool> runWriteAsync(std::function<bool()> work) const;

    /// runWriteAsync 的 JSON 变体：work 返回 {ok:bool, ...}，ok=true 时同样失效缓存并
    /// emit gitChanged()。用于需要把失败原因（dirty/branch_in_use/...）结构化回传前端的
    /// 操作 —— 单纯的 bool 无法区分"没做事"与"做失败了"。
    QFuture<QJsonObject> runWriteJsonAsync(std::function<QJsonObject()> work) const;

    /// 参数非法等本地失败：必须返回「已完成」的 future——未启动的 QFuture 永远
    /// 不会触发 WebChannel 响应，前端回调会一直悬挂。
    static QFuture<bool> failedFuture() { return QtFuture::makeReadyValueFuture(false); }

    /// 带锁写 m_lastError（校验分支在主线程、runGit 在工作线程，两边都会写）
    void setLastError(const QString& error) const;

    /// 带锁写 m_cloneProgress（克隆线程写、前端轮询读，跨线程）
    void setCloneProgress(const QString& text) const;

    // 同步执行 git 命令，返回退出码；stdout/stderr 通过出参返回。
    // 自动设置 working directory = m_workDir（拷贝快照）。
    // 锁只覆盖 m_workDir 拷贝与 m_lastError 写入，git 子进程等待在锁外——
    // 否则后台 status 刷新持锁跑完所有子进程期间，主线程抢锁全部卡死。
    // 写命令一定会经 runWriteAsync 调用（缓存失效与 gitChanged 由它收发）。
    // 本函数可从工作线程调用：不得读写仅在主线程维护的成员。
    // probe = true 表示「探测性」调用（--quiet 的 verify/symbolic-ref 等）：
    // 非 0 退出是其正常语义，不写入 m_lastError，避免污染 Git 面板的错误横幅。
    int runGit(const QStringList& args, QString& outStdout, QString& outStderr, bool probe = false) const;

    // 便捷重载：只关心 stdout
    bool runGitText(const QStringList& args, QString& outStdout) const;

    // runGit 的「流式 + 指定工作目录」变体，给 git clone 用：runGit 固定把 cwd 设成
    // m_workDir，而克隆必须跑在**目标目录的父目录**下（克隆产物不在当前仓库里）。
    // 为什么要轮询读取：工作线程没有事件循环，QProcess 的 readyRead 永远不投递，
    // stderr 管道写满 64KB 后 git 自己会阻塞在写上面（表现为克隆卡死不动）。
    // 因此用 waitForFinished(200) 的超时间隙主动把缓冲读走，并把 stderr 的滚动尾部
    // 交给 onStderrChunk（克隆用它解析进度；不传则只是防止管道积压）。
    // 超时/启动失败与 runGit 同样写 m_lastError 并返回 -1。
    int runGitStreaming(const QString& workDir, const QStringList& args,
                        QString& outStdout, QString& outStderr, int timeoutMs,
                        const std::function<void(const QByteArray&)>& onStderrChunk = {}) const;

    bool isRepo() const;

    // 把 git status 的两字母状态码 (XY) 解析为前端友好的 status 字符串
    static QString parseFileStatus(const QString& xyCode);
};

#endif // GITMANAGER_H
