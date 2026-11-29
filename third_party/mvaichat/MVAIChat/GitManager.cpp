#include "GitManager.h"
#include <QProcess>
#include <QDir>
#include <QFileInfo>
#include <QFile>
#include <QHash>
#include <QDateTime>
#include <QMutexLocker>
#include <QPromise>
#include <QRunnable>
#include <QThreadPool>
#include <QRegularExpression>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSharedPointer>
#include <QUrlQuery>

// ──────────────────────────────────────────────────────────────────────
//  GitManager — 封装 git CLI 调用，供 assistant-ui-build 的 Git 视图使用。
//  写操作与慢查询全部异步：git 子进程跑在专属线程池上，GUI 线程零阻塞，
//  返回的 QFuture 由 QWebChannel 转成「延迟响应」——前端回调在操作真正结束
//  时才触发（原实现在 GUI 线程同步等待，push/pull 全程卡死界面）。
//  status() 仍走 2s TTL 缓存 + 后台线程刷新：被动刷新路径（fileSaved/
//  gitUpdated 等）不阻塞 UI，见头文件注释。
// ──────────────────────────────────────────────────────────────────────

GitManager::GitManager(QObject* parent)
    : QObject(parent)
{
}

GitManager::~GitManager()
{
    m_alive->store(false);
}

void GitManager::setWorkDir(const QString& dir)
{
    {
        QMutexLocker lock(&m_gitMutex);
        // 目录没变：缓存与在途重建仍对应这个目录，别作废（否则每次 syncGitWorkDir
        // 都把 Git 面板打回 loading 再重建）。
        if (m_workDir == dir) return;
        m_workDir = dir;
        // 工作目录变了，旧 status 不再有效
        m_statusValid = false;
        m_statusCacheMs = 0;
        // 换目录必须连在途重建一起作废（与写操作失效 runWriteAsync 同款，那边
        // ++m_statusGeneration，setWorkDir 之前漏了）：切目录瞬间在途的后台重建
        // 算的是旧目录，代际检查照样通过，会把上一个仓库的 status 当新值发布并
        // 盖上新时间戳 —— 前端 Git 面板就"停在切换前的仓库"，点刷新也拉不回来。
        ++m_statusGeneration;
        // 在途的那轮已被代际判死，令牌一并作废：否则 status() 会以为还有重建在跑、
        // 只返回 loading 不排新任务，而被判死的那轮完成后又不 emit，面板卡在
        // loading 直到下一次别的触发。作废后下一次 status()（点 Git 栏）就会开新轮。
        m_statusRefreshGen = -1;
        // 缓存内容也清掉：status() 在重建期间优先回旧缓存，不清就把上一个仓库的
        // 数据原样端给换目录后的第一次拉取。
        m_statusCache = QJsonObject();
        // 忽略规则与"哪些是 others"都随仓库变：缓存整体作废并清空内容，
        // 否则后台重读回来之前会短暂显示上一个仓库的忽略项。
        invalidateIgnored();
        m_ignoredCache.clear();
    }
    // 刻意不在此处 startStatusRebuild：切工程不跑 git 子进程（用户明确要求把 git
    // 刷新推迟到点 Git 栏时）。缓存已清空，第一次 status() 调用自然会排新重建，
    // 完成后照常 gitChanged → gitUpdated 推前端。
}

// 同步执行 git 命令。返回退出码；0 = 成功。
// working directory = m_workDir（若为空或不存在，退化为当前目录）。
// 经 m_gitMutex（递归）串行化：后台 status 刷新线程与主线程共用，
// 避免并发 QProcess 与 m_lastError/m_workDir 的跨线程竞争。
// 注意：本函数在工作线程（专属线程池）执行，只做进程与锁操作，
// 不碰任何仅在主线程维护的缓存成员。
int GitManager::runGit(const QStringList& args, QString& outStdout, QString& outStderr, bool probe) const
{
    outStdout.clear();
    outStderr.clear();
    QString workDir;
    {
        QMutexLocker lock(&m_gitMutex);
        workDir = m_workDir;
    }
    QProcess proc;
    proc.setProgram(QStringLiteral("git"));
    proc.setArguments(args);
    // GIT_OPTIONAL_LOCKS=0：只读命令（status/diff/log/rev-parse）默认会顺手刷新并写回
    // index（optional lock）；与后台写操作（add/commit/checkout…）的 index.lock 撞车时
    // 整条命令直接失败 → 后台重建拿到空文件列表/空分支，前端 Git 面板就"变空再回来"地闪。
    // 关掉可选锁后这些读取不再写索引（git 给编辑器/后台轮询的推荐设置）。
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("GIT_OPTIONAL_LOCKS"), QStringLiteral("0"));
    proc.setProcessEnvironment(env);
    if (!workDir.isEmpty() && QDir(workDir).exists())
        proc.setWorkingDirectory(workDir);
    proc.setProcessChannelMode(QProcess::SeparateChannels);
    proc.start(QIODevice::ReadOnly);
    if (!proc.waitForStarted(3000)) {
        QMutexLocker lock(&m_gitMutex);
        m_lastError = QStringLiteral("Failed to start git: ") + proc.errorString();
        return -1;
    }
    // 最长等待 120 秒（大仓库 push/pull/fetch 可能较慢）
    if (!proc.waitForFinished(120000)) {
        proc.kill();
        proc.waitForFinished(2000);
        QMutexLocker lock(&m_gitMutex);
        m_lastError = QStringLiteral("git command timed out");
        return -1;
    }
    outStdout = QString::fromUtf8(proc.readAllStandardOutput());
    outStderr = QString::fromUtf8(proc.readAllStandardError());
    int code = proc.exitCode();
    if (code != 0 && !probe) {
        QMutexLocker lock(&m_gitMutex);
        m_lastError = outStderr.trimmed().isEmpty()
            ? QStringLiteral("git exited with code %1").arg(code)
            : outStderr.trimmed();
    }
    return code;
}

bool GitManager::runGitText(const QStringList& args, QString& outStdout) const
{
    QString err;
    return runGit(args, outStdout, err) == 0;
}

int GitManager::runGitStreaming(const QString& workDir, const QStringList& args,
                               QString& outStdout, QString& outStderr, int timeoutMs,
                               const std::function<void(const QByteArray&)>& onStderrChunk) const
{
    outStdout.clear();
    outStderr.clear();
    QProcess proc;
    proc.setProgram(QStringLiteral("git"));
    proc.setArguments(args);
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    env.insert(QStringLiteral("GIT_OPTIONAL_LOCKS"), QStringLiteral("0"));
    proc.setProcessEnvironment(env);
    if (!workDir.isEmpty() && QDir(workDir).exists())
        proc.setWorkingDirectory(workDir);
    proc.setProcessChannelMode(QProcess::SeparateChannels);
    proc.start(QIODevice::ReadOnly);
    if (!proc.waitForStarted(3000)) {
        setLastError(QStringLiteral("Failed to start git: ") + proc.errorString());
        return -1;
    }
    QByteArray outBuf, errBuf, errTail;
    const qint64 deadline = QDateTime::currentMSecsSinceEpoch() + timeoutMs;
    auto drain = [&]() {
        outBuf += proc.readAllStandardOutput();
        const QByteArray chunk = proc.readAllStandardError();
        if (chunk.isEmpty()) return;
        errBuf += chunk;
        // Rolling tail: progress parsing only needs the last line, so the whole clone
        // log must not stay resident (a big clone prints thousands of progress lines).
        errTail += chunk;
        if (errTail.size() > 4096) errTail = errTail.right(4096);
        if (onStderrChunk) onStderrChunk(errTail);
    };
    // Poll every 200ms: keeps the pipe drained without spinning the worker thread.
    while (!proc.waitForFinished(200)) {
        drain();
        if (QDateTime::currentMSecsSinceEpoch() > deadline) {
            proc.kill();
            proc.waitForFinished(2000);
            setLastError(QStringLiteral("git command timed out"));
            return -1;
        }
    }
    drain();
    outStdout = QString::fromUtf8(outBuf);
    outStderr = QString::fromUtf8(errBuf);
    const int code = proc.exitCode();
    if (code != 0) {
        // Report the bounded tail, not the whole log (m_lastError is shown in the UI).
        QString msg = QString::fromUtf8(errTail).trimmed();
        if (msg.isEmpty()) msg = QStringLiteral("git exited with code %1").arg(code);
        setLastError(msg);
    }
    return code;
}

bool GitManager::isRepo() const
{
    if (m_workDir.isEmpty() || !QDir(m_workDir).exists()) return false;
    QString out, err;
    // rev-parse --git-dir 在 git 仓库内返回 .git 路径（exit 0），否则 exit 128
    int code = runGit({ QStringLiteral("rev-parse"), QStringLiteral("--git-dir") }, out, err);
    // code < 0 = git 启动失败/超时，不是"不在仓库里"。当作非仓库会让前端整个 Git 面板
    // 切到"不是 Git 仓库"画面再切回来——肉眼就是一次闪烁，故保持"是仓库"的既有判断。
    if (code < 0) return true;
    return code == 0;
}

// 把 git porcelain 的两字母状态码 XY 映射为前端 status 字符串。
// X = 暂存区状态，Y = 工作区状态。这里取语义最明确的那个。
QString GitManager::parseFileStatus(const QString& xyCode)
{
    if (xyCode.length() < 2) return QStringLiteral("modified");
    QChar x = xyCode.at(0);
    QChar y = xyCode.at(1);
    // 未跟踪文件 '??'
    if (x == QLatin1Char('?') && y == QLatin1Char('?')) return QStringLiteral("untracked");
    // 忽略 '!!'
    if (x == QLatin1Char('!') && y == QLatin1Char('!')) return QStringLiteral("ignored");
    // 重命名/复制 R/C
    if (x == QLatin1Char('R') || y == QLatin1Char('R')) return QStringLiteral("renamed");
    if (x == QLatin1Char('C') || y == QLatin1Char('C')) return QStringLiteral("renamed");
    // 删除 D
    if (x == QLatin1Char('D') || y == QLatin1Char('D')) return QStringLiteral("deleted");
    // 新增 A
    if (x == QLatin1Char('A') || y == QLatin1Char('A')) return QStringLiteral("added");
    // 修改 M
    return QStringLiteral("modified");
}

// Well-formed "loading" status for the window before the first background
// rebuild lands. The frontend GitView reads files/branches/commits arrays
// unconditionally, so returning a bare QJsonObject{} there crashes its render
// ({} is truthy in JS). Must NOT carry "error": that field means "not a repo".
static QJsonObject loadingStatus(const QString& workDir)
{
    return QJsonObject{
        { QStringLiteral("currentBranch"), QString() },
        { QStringLiteral("ahead"), 0 },
        { QStringLiteral("behind"), 0 },
        { QStringLiteral("files"), QJsonArray() },
        { QStringLiteral("branches"), QJsonArray() },
        { QStringLiteral("commits"), QJsonArray() },
        { QStringLiteral("workDir"), workDir }
    };
}

QJsonObject GitManager::status() const
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    // workDir 快照（微秒级短临界区，同 statusSync 的做法），
    // 供下方"缓存为空时返回 loading 占位对象"填充 workDir 字段。
    QString workDir;
    {
        QMutexLocker lock(&m_gitMutex);
        workDir = m_workDir;
    }
    // TTL 内直接命中缓存：fileSaved/gitUpdated 等被动刷新在 AI 工具循环里高频发生，
    // 命中路径完全零 git 子进程、零主线程阻塞
    if (m_statusValid && !m_statusCache.isEmpty() && (now - m_statusCacheMs) < kStatusCacheTtlMs)
        return m_statusCache;
    if (m_statusRefreshGen >= 0)
        return m_statusCache.isEmpty() ? loadingStatus(workDir) : m_statusCache;   // 后台重建中，先返回旧值（重建完成后 gitChanged 会让前端重拉）
    // TTL 过期 / 写操作失效 / 首次拉取：一律后台重建，主线程零 git 子进程。
    // （原"写后失效同步重建"在 AI 每写一个文件后就触发，是聊天过程中规律的
    // 500-700ms 停顿元凶；改为后台重建后 UI 延迟约 1s 拿到新状态，由 gitChanged
    // 事件驱动前端重拉。代际计数保证期间发生的写操作不会被旧结果覆盖。）
    startStatusRebuild();
    return m_statusCache.isEmpty() ? loadingStatus(workDir) : m_statusCache;
}

void GitManager::startStatusRebuild() const
{
    const int gen = ++m_statusGeneration;
    // 在途令牌记的是「哪一代」。旧的一轮被顶掉时无权清它（见成员注释），
    // 所以清除动作在下面回调里做，且只在令牌仍指向自己这一代时才做。
    m_statusRefreshGen = gen;
    GitManager* self = const_cast<GitManager*>(this);
    auto alive = m_alive;
    QRunnable* task = QRunnable::create([self, alive, gen]() {
        if (!alive->load()) return;
        QJsonObject result = self->statusSync();
        // 构建期间有读命令失败（index.lock 冲突/启动超时）→ 结果不可信，不发布
        const bool buildOk = self->m_statusBuildOk;
        if (!alive->load()) return;
        QMetaObject::invokeMethod(self, [self, alive, gen, result, buildOk]() {
            if (!alive->load()) return;
            if (self->m_statusRefreshGen == gen)
                self->m_statusRefreshGen = -1;
            if (gen != self->m_statusGeneration) return;   // 期间已同步重建/写操作失效，丢弃旧结果
            // 降级结果（空文件列表 / 空分支 / 缺行数统计）绝不发布：前端 Git 面板
            // 会"内容变空再回来"地闪一次。保留旧值，TTL 到期后自动重试。
            if (!buildOk) return;
            self->m_statusCache = result;
            self->m_statusCacheMs = QDateTime::currentMSecsSinceEpoch();
            self->m_statusValid = true;
            Q_EMIT self->gitChanged();
        }, Qt::QueuedConnection);
    });
    QThreadPool::globalInstance()->start(task);
}

void GitManager::refreshStatusAsync() const
{
    // Called on the GUI thread by the workspace panel's repository watcher, which has just
    // seen HEAD or index rewritten by another process: the cache is definitely stale. A
    // plain status() cannot express that -- inside its 2s TTL it returns the cached object
    // *and* skips scheduling a rebuild, so "refresh immediately" would degrade to "at least
    // 2s late, then whenever the 30s fallback poll fires".
    //
    // Bumping the generation is load-bearing: a rebuild already in flight computed its
    // result *before* the write we are reacting to, so publishing it is precisely the stale
    // answer this call exists to prevent. And because a discarded rebuild emits nothing,
    // invalidating alone would leave nobody fetching the new state -- hence the rebuild
    // started here rather than relying on the next status() call.
    m_statusValid = false;
    m_statusCacheMs = 0;
    startStatusRebuild();
}

QJsonObject GitManager::statusSync() const
{
    // 本次构建的读命令是否全部成功（失败时调用方丢弃结果，见 m_statusBuildOk 注释）
    m_statusBuildOk = true;
    // 不再整段持锁：后台刷新持锁跑完所有 git 子进程期间，主线程抢锁全部卡死
    // （原 946ms 停顿根因）。runGit 内部已是微秒级短临界区。
    // m_workDir 开头快照，规避与主线程 setWorkDir 的写竞争。
    // 后台刷新不清 m_lastError（那是主线程写操作的状态）。
    QString workDir;
    {
        QMutexLocker lock(&m_gitMutex);
        workDir = m_workDir;
    }
    if (!isRepo()) {
        // 明确的"不是仓库"是有效状态，照常发布
        m_statusBuildOk = true;
        return QJsonObject{
            { QStringLiteral("error"), QStringLiteral("not a git repo") },
            { QStringLiteral("workDir"), workDir }
        };
    }

    // 1) 当前分支 + ahead/behind：git status -b --porcelain=v1 的首行
    //    形如 "## master...origin/master [ahead 2, behind 1]"
    QString currentBranch;
    int ahead = 0;
    int behind = 0;
    {
        QString out, err;
        if (runGit({ QStringLiteral("status"), QStringLiteral("-b"), QStringLiteral("--porcelain=v1") }, out, err) != 0)
            m_statusBuildOk = false;   // 瞬时失败：空分支名会退化成"HEAD detached"假象
        const QStringList lines = out.split(QLatin1Char('\n'));
        if (!lines.isEmpty()) {
            const QString& header = lines.first();
            if (header.startsWith(QStringLiteral("## "))) {
                QString rest = header.mid(3).trimmed();
                // 去掉 "...origin/xxx [ahead X]" 后缀
                int branchEnd = rest.indexOf(QStringLiteral("..."));
                if (branchEnd > 0)
                    currentBranch = rest.left(branchEnd).trimmed();
                else
                    currentBranch = rest.section(QLatin1Char(' '), 0, 0).trimmed();
                QRegularExpression aheadRe(QStringLiteral("\\[ahead (\\d+)"));
                QRegularExpression behindRe(QStringLiteral("\\[.*behind (\\d+)"));
                auto am = aheadRe.match(rest);
                auto bm = behindRe.match(rest);
                if (am.hasMatch()) ahead = am.captured(1).toInt();
                if (bm.hasMatch()) behind = bm.captured(1).toInt();
            }
        }
    }
    // detached HEAD 时 currentBranch 为空，用 rev-parse 取短 sha
    if (currentBranch.isEmpty() || currentBranch.startsWith(QStringLiteral("(HEAD detached"))) {
        QString sha, err;
        if (runGit({ QStringLiteral("rev-parse"), QStringLiteral("--short"), QStringLiteral("HEAD") }, sha, err) == 0) {
            currentBranch = QStringLiteral("HEAD detached at ") + sha.trimmed();
        } else {
            currentBranch = QStringLiteral("(detached)");
        }
    }

    // 2) 文件变更列表（从 porcelain 输出解析）+ 行数增减（numstat）
    //    numstat 格式: "added\tdeleted\tpath"（二进制文件显示 -\t-）
    QJsonArray files;
    {
        QString out, err;
        if (runGit({ QStringLiteral("status"), QStringLiteral("--porcelain=v1") }, out, err) != 0)
            m_statusBuildOk = false;   // 瞬时失败：文件列表会变空，前端整块变更区闪一下
        // 同步拉取 numstat：相对 HEAD 的完整改动（含暂存 + 工作区）
        // 对每个文件取累计的 added/deleted 即可满足 UI "+n -m" 显示。
        QString numOut, numErr;
        if (runGit({ QStringLiteral("diff"), QStringLiteral("--numstat"), QStringLiteral("HEAD") }, numOut, numErr) != 0)
            m_statusBuildOk = false;   // 同上：行数统计缺失会让所有 "+n -m" 一起闪
        QHash<QString, QPair<int, int>> numstat; // path -> (added, removed)
        const QStringList numLines = numOut.split(QLatin1Char('\n'));
        for (const QString& nl : numLines) {
            const QStringList parts = nl.split(QLatin1Char('\t'));
            if (parts.size() < 3) continue;
            const QString& a = parts.at(0);
            const QString& d = parts.at(1);
            QString p = parts.at(2);
            // 重命名: "old => new" 或 "path/{old => new}"
            int arrow = p.indexOf(QStringLiteral(" => "));
            if (arrow >= 0) p = p.mid(arrow + 4);
            bool aOk = false, dOk = false;
            int added = a == QStringLiteral("-") ? -1 : a.toInt(&aOk);
            int removed = d == QStringLiteral("-") ? -1 : d.toInt(&dOk);
            if (aOk || dOk || a == QStringLiteral("-")) numstat.insert(p, { added, removed });
        }
        const QStringList lines = out.split(QLatin1Char('\n'));
        for (const QString& line : lines) {
            if (line.length() < 3) continue;
            // "XY path" 或 "XY orig -> renamed"
            const QString xy = line.left(2);
            if (xy.startsWith(QLatin1Char('#'))) continue; // 跳过 "##" 分支行
            const QString status = parseFileStatus(xy);
            QString path = line.mid(3);
            // 重命名: "old -> new"
            QString renamedFrom;
            int arrow = path.indexOf(QStringLiteral(" -> "));
            if (arrow >= 0) {
                renamedFrom = path.left(arrow);
                path = path.mid(arrow + 4);
            }
            // 路径中的引号转义（git 对含特殊字符的路径会加引号）
            if (path.startsWith(QLatin1Char('"')) && path.endsWith(QLatin1Char('"')) && path.length() >= 2) {
                path = path.mid(1, path.length() - 2);
                path.replace(QStringLiteral("\\\""), QStringLiteral("\""));
            }
            bool staged = xy.at(0) != QLatin1Char(' ') && xy.at(0) != QLatin1Char('?');
            // 未跟踪文件：numstat 不会有，行数=文件总行数（全部算作 added）
            int added = 0, removed = 0;
            if (status == QStringLiteral("untracked")) {
                QFile fptr(QDir(workDir).absoluteFilePath(path));
                if (fptr.open(QIODevice::ReadOnly | QIODevice::Text)) {
                    added = QString::fromUtf8(fptr.readAll()).count(QLatin1Char('\n'));
                    fptr.close();
                }
            } else {
                auto it = numstat.constFind(path);
                if (it != numstat.constEnd()) {
                    added = it.value().first;
                    removed = it.value().second;
                }
            }
            QJsonObject f{
                { QStringLiteral("path"), path },
                { QStringLiteral("status"), status },
                // staged = X 非 ' ' 且非 '?'
                { QStringLiteral("staged"), staged },
                { QStringLiteral("added"), added },
                { QStringLiteral("removed"), removed }
            };
            if (!renamedFrom.isEmpty()) f[QStringLiteral("renamedFrom")] = renamedFrom;
            files.append(f);
        }
    }

    // 3) 分支 + 提交历史一并聚合，避免前端多次往返
    QJsonArray branchArr = branches();
    QJsonArray commitArr = logSync(50);

    return QJsonObject{
        { QStringLiteral("currentBranch"), currentBranch },
        { QStringLiteral("ahead"), ahead },
        { QStringLiteral("behind"), behind },
        { QStringLiteral("files"), files },
        { QStringLiteral("branches"), branchArr },
        { QStringLiteral("commits"), commitArr },
        { QStringLiteral("workDir"), workDir }
    };
}

// 规则文件（仓根 .gitignore + .git/info/exclude）的 mtime&size 签名。
// 只做两次 stat，微秒级，可以放心在每次 ignoredPaths() 里做。
// 嵌套子目录的 .gitignore 不在此签名内，由 kIgnoredCacheTtlMs 兜底覆盖。
QString GitManager::ignoredRulesSignature() const
{
    QString workDir;
    {
        QMutexLocker lock(&m_gitMutex);
        workDir = m_workDir;
    }
    if (workDir.isEmpty())
        return QString();
    const QDir root(workDir);
    QString sig;
    for (const QLatin1String rel : { QLatin1String(".gitignore"),
                                     QLatin1String(".git/info/exclude") }) {
        const QFileInfo fi(root.absoluteFilePath(rel));
        const bool exists = fi.exists();
        // 缺失也进签名：文件被创建/删除本身就是状态变化
        sig += QStringLiteral("%1:%2:%3|")
                   .arg(rel)
                   .arg(exists ? fi.lastModified().toMSecsSinceEpoch() : -1)
                   .arg(exists ? fi.size() : -1);
    }
    return sig;
}

void GitManager::invalidateIgnored() const
{
    m_ignoredValid = false;
    m_ignoredCacheMs = 0;
    // 清签名，保证 ignoredPaths() 的签名比较一定判定为失效
    m_ignoredSig.clear();
}

// 忽略列表的缓存门面：命中即零子进程返回；失效则返回旧值并在后台重读。
// 读完 emit gitChanged()，调用方按既有「收到 gitChanged 再刷」的节奏拿到新值。
QStringList GitManager::ignoredPaths() const
{
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    const QString sig = ignoredRulesSignature();
    const bool stale = !m_ignoredValid
                       || sig != m_ignoredSig
                       || (now - m_ignoredCacheMs) > kIgnoredCacheTtlMs;
    if (stale)
        refreshIgnoredAsync(sig);
    return m_ignoredCache;
}

void GitManager::refreshIgnoredAsync(const QString& sig) const
{
    if (m_ignoredInFlight)
        return;
    m_ignoredInFlight = true;
    GitManager* self = const_cast<GitManager*>(this);
    auto alive = m_alive;
    QRunnable* task = QRunnable::create([self, alive, sig]() {
        if (!alive->load()) return;
        QStringList result = self->ignoredPathsSync();
        if (!alive->load()) return;
        QMetaObject::invokeMethod(self, [self, alive, sig, result]() {
            if (!alive->load()) return;
            self->m_ignoredInFlight = false;
            // 期间换过目录或规则变了：结果属于旧仓库/旧规则，丢弃不发布
            // （否则把上一个仓库的忽略项盖进新工程的缓存，还多 emit 一次 gitChanged）。
            // inFlight 已复位，下一次 ignoredPaths() 的签名比较会自然排新一轮。
            if (self->ignoredRulesSignature() != sig) return;
            self->m_ignoredCache = result;
            self->m_ignoredSig = sig;
            self->m_ignoredCacheMs = QDateTime::currentMSecsSinceEpoch();
            self->m_ignoredValid = true;
            Q_EMIT self->gitChanged();
        }, Qt::QueuedConnection);
    });
    QThreadPool::globalInstance()->start(task);
}

QStringList GitManager::ignoredPathsSync() const
{
    if (!isRepo()) return {};
    QString out, err;
    // 列出被忽略的未跟踪目录/文件：--directory 让被忽略的目录仅显示目录名（不递归展开内部文件），
    // 这样就保留了 MV/build/ 等子目录，而不会被折叠到 MV/。
    runGit({ QStringLiteral("ls-files"), QStringLiteral("--others"),
             QStringLiteral("--ignored"), QStringLiteral("--exclude-standard"),
             QStringLiteral("--directory") }, out, err);
    if (out.isEmpty()) return {};
    QStringList rawLines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    QStringList result;
    for (const QString& line : rawLines) {
        QString p = line;
        // git 对含中文/特殊字符的路径会做 C 风格转义："path\with\345\256\211.exe"
        // 需要反转义成真实路径
        if (p.startsWith(QLatin1Char('"'))) {
            p = p.mid(1);  // 去掉开头的 "
            if (p.endsWith(QLatin1Char('"')))
                p.chop(1);  // 去掉结尾的 "
            // 解码八进制转义 \ooo（UTF-8 字节序列）
            QByteArray utf8;
            for (int i = 0; i < p.size(); ++i) {
                if (p[i] == QLatin1Char('\\') && i + 3 < p.size()) {
                    bool ok = false;
                    int octal = p.mid(i + 1, 3).toInt(&ok, 8);
                    if (ok && octal > 0) {
                        utf8.append(static_cast<char>(octal));
                        i += 3;
                        continue;
                    }
                }
                // 处理 " 和 反斜杠
                if (p[i] == QLatin1Char('\\') && i + 1 < p.size()) {
                    QChar next = p[i + 1];
                    if (next == QLatin1Char('"') || next == QLatin1Char('\\')) {
                        utf8.append(static_cast<char>(next.toLatin1()));
                        i += 1;
                        continue;
                    }
                }
                // 普通字符（ASCII）直接追加
                utf8.append(p[i].toLatin1());
            }
            p = QString::fromUtf8(utf8);
        }
        result.append(p);
    }
    return result;
}

QJsonArray GitManager::branches() const
{
    QJsonArray arr;
    if (!isRepo()) return arr;
    // 使用 for-each-ref + 自定义格式避免解析分支名前缀
    // 转义规则与 git log 相反，二者都需注意：
    //   for-each-ref 支持 %1f (US 字节)，记录之间是换行 \n
    //   git log 支持 %x1f (十六进制字节)，不支持 %1f
    // 字段用 0x1f 分隔，安全避开分支名中的特殊字符
    //
    // 注意：判断远程/本地分支不能用名字里是否含 '/'（本地分支名也可含 '/',
    // 如 feature/xxx），必须用完整 refname（refs/heads/* vs refs/remotes/*）。
    QString out, err;
    runGit({
        QStringLiteral("for-each-ref"),
        QStringLiteral("--format=%(HEAD)%1f%(refname)%1f%(refname:short)%1f%(upstream:short)"),
        QStringLiteral("refs/heads"), QStringLiteral("refs/remotes")
    }, out, err);

    const QChar fieldSep = QChar(0x1f);
    // 记录之间是换行（git 默认），用 \n 切分
    const QStringList records = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& rec : records) {
        const QStringList fields = rec.split(fieldSep);
        if (fields.size() < 3) continue;
        const QString head = fields.at(0).trimmed();        // "*" = 当前，" " = 其他
        const QString refname = fields.at(1);               // refs/heads/master 或 refs/remotes/origin/master
        const QString name = fields.at(2);                  // master 或 origin/master（短名）
        const QString upstream = fields.size() >= 4 ? fields.at(3) : QString();
        const bool isRemote = refname.startsWith(QStringLiteral("refs/remotes"));
        arr.append(QJsonObject{
            { QStringLiteral("name"), name },
            { QStringLiteral("isCurrent"), head == QLatin1String("*") },
            { QStringLiteral("isRemote"), isRemote },
            { QStringLiteral("upstream"), upstream }
        });
    }
    return arr;
}

// %D（--decorate=full）→ [{name,type}]，供前端画分支胶囊。
// full 模式下名字是 refs/heads/x 这类全名，比 short 模式可靠：short 模式下
// 本地分支叫 feature/x、远程分支叫 origin/x，二者只差一个前缀，无法区分。
static QJsonArray parseDecorations(const QString& decorations)
{
    QJsonArray refs;
    const QStringList items = decorations.split(QStringLiteral(", "), Qt::SkipEmptyParts);
    for (const QString& raw : items) {
        QString name = raw;
        if (name.startsWith(QStringLiteral("HEAD -> "))) {
            // 分离头指针时就是裸 HEAD（下面的分支判断自然跳过），正常时再补一条分支胶囊
            refs.append(QJsonObject{ { QStringLiteral("name"), QStringLiteral("HEAD") },
                                     { QStringLiteral("type"), QStringLiteral("head") } });
            name = name.mid(8);
        }
        QString type = QStringLiteral("branch");
        if (name.startsWith(QStringLiteral("refs/heads/"))) name = name.mid(11);
        else if (name.startsWith(QStringLiteral("refs/remotes/"))) { name = name.mid(13); type = QStringLiteral("remote"); }
        else if (name.startsWith(QStringLiteral("refs/tags/"))) { name = name.mid(10); type = QStringLiteral("tag"); }
        else if (name == QLatin1String("HEAD")) type = QStringLiteral("head");
        else if (name.startsWith(QStringLiteral("refs/"))) continue;   // notes/replace 等：图谱里不显示
        refs.append(QJsonObject{ { QStringLiteral("name"), name }, { QStringLiteral("type"), type } });
    }
    return refs;
}

QJsonArray GitManager::logSync(int limit) const
{
    QJsonArray arr;
    if (!isRepo()) return arr;
    // 窗口上限：GitView 的「加载更多」按 50 → 500 → 5000 逐级加深到这里为止。
    // 超限不能回落到 50 —— 那会让前端"点加载更多反而变短"，只能夹到上限。
    if (limit <= 0) limit = 50;
    if (limit > 5000) limit = 5000;
    // 字段间用 0x1f (US) 分隔：fullHash / shortHash / author / date / parents / refs / subject
    // 注意：git log 的 --format 用 %xNN 表示十六进制字节（不是 %NN），
    // 早期写成 %1f 会被原样输出，导致 split(0x1f) 拿不到字段 → 提交历史为空。
    // 收 refs 范围用 --branches/--tags/--remotes 而不是 --all：--all 会把 refs/stash
    // 也拉进来，储藏提交混在提交历史里既看不出归属、又挤掉真正的提交。
    // 图谱要画分支，所以不能再只看 HEAD 一条线；%P 给分道算法用，%D 给胶囊用。
    QString out, err;
    runGit({
        QStringLiteral("log"),
        QStringLiteral("--branches"), QStringLiteral("--tags"), QStringLiteral("--remotes"),
        QStringLiteral("-n"), QString::number(limit),
        QStringLiteral("--decorate=full"),
        QStringLiteral("--format=%H%x1f%h%x1f%an%x1f%ad%x1f%P%x1f%D%x1f%s"),
        QStringLiteral("--date=format:%m/%d %H:%M")
    }, out, err);

    const QChar fieldSep = QChar(0x1f);
    const QStringList lines = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    for (const QString& line : lines) {
        const QStringList f = line.split(fieldSep);
        if (f.size() < 7) continue;
        arr.append(QJsonObject{
            { QStringLiteral("hash"), f.at(0) },
            { QStringLiteral("shortHash"), f.at(1) },
            { QStringLiteral("author"), f.at(2) },
            { QStringLiteral("date"), f.at(3) },
            { QStringLiteral("parents"), QJsonArray::fromStringList(f.at(4).split(QLatin1Char(' '), Qt::SkipEmptyParts)) },
            { QStringLiteral("refs"), parseDecorations(f.at(5)) },
            { QStringLiteral("message"), f.at(6) }
        });
    }
    return arr;
}

// ──────────────────────────────────────────────────────────────────────
//  异步执行基础设施：所有写操作与慢查询都通过 dispatchAsync 派发。
//  git 子进程在工作线程等待，GUI 线程全程只做派发与回收。
// ──────────────────────────────────────────────────────────────────────

// git 操作专属线程池：不复用全局池，避免与 AI 工具调用的长任务相互排队
// （push/pull 是用户点击触发的交互操作，不应被别的任务拖住）。
// 进程级生命周期、故意不析构：DLL 卸载时序下静态析构不安全。
static QThreadPool* gitOpPool()
{
    static QThreadPool* pool = [] {
        auto* p = new QThreadPool;
        p->setMaxThreadCount(2);   // git 操作由用户操作天然串行化，2 条足够
        return p;
    }();
    return pool;
}

template <typename T>
QFuture<T> GitManager::dispatchAsync(std::function<T()> work) const
{
    auto promise = std::make_shared<QPromise<T>>();
    promise->start();
    QFuture<T> future = promise->future();
    auto alive = m_alive;
    gitOpPool()->start(QRunnable::create([alive, promise, work = std::move(work)]() {
        // 对象已销毁则不再跑 git；无论走哪条路都要完成 future，
        // 否则 QWebChannel 的延迟响应永不触发，前端回调悬挂。
        T result = alive->load() ? work() : T{};
        promise->addResult(std::move(result));
        promise->finish();
    }));
    return future;
}

// 提交历史的异步门面（QWebChannel 走这里）：git log 子进程跑在 gitOpPool 上。
// statusSync 的热路径在后台直接调 logSync()，不经这里（避免给自己排任务再等）。
QFuture<QJsonArray> GitManager::log(int limit) const
{
    return dispatchAsync<QJsonArray>([this, limit]() { return logSync(limit); });
}

// 单实例化点在本文件：dispatchAsync 只被本文件的写操作/慢查询调用，
// 无需显式实例化（模板定义可见即隐式实例化）。

QFuture<bool> GitManager::runWriteAsync(std::function<bool()> work) const
{
    return dispatchAsync<bool>([this, work = std::move(work)]() {
        if (!work())
            return false;
        // 成功后失效 status/ignored 缓存并 emit gitChanged()。缓存成员只在主线程
        // 读写 → 投递回主线程执行；投递发生在 future 完成之前，保证前端收到响应
        // 后立刻拉 status 时缓存已失效（与原先同步重建的时序一致）。
        GitManager* self = const_cast<GitManager*>(this);
        auto alive = m_alive;
        QMetaObject::invokeMethod(self, [self, alive]() {
            if (!alive->load())
                return;
            self->m_statusValid = false;
            self->m_statusCacheMs = 0;
            ++self->m_statusGeneration;   // 作废在途的后台刷新旧结果
            // 写操作同时改变"哪些文件是 others"（stage/commit/checkout 等），
            // 忽略列表要重读；只置失效不清空：仍是同一仓库，旧值更接近真相。
            self->invalidateIgnored();
            Q_EMIT self->gitChanged();
        }, Qt::QueuedConnection);
        return true;
    });
}

void GitManager::setLastError(const QString& error) const
{
    QMutexLocker lock(&m_gitMutex);
    m_lastError = error;
}

void GitManager::setCloneProgress(const QString& text) const
{
    QMutexLocker lock(&m_gitMutex);
    m_cloneProgress = text;
}

QFuture<QJsonObject> GitManager::runWriteJsonAsync(std::function<QJsonObject()> work) const
{
    return dispatchAsync<QJsonObject>([this, work = std::move(work)]() {
        QJsonObject result = work();
        if (!result.value(QStringLiteral("ok")).toBool())
            return result;
        GitManager* self = const_cast<GitManager*>(this);
        auto alive = m_alive;
        QMetaObject::invokeMethod(self, [self, alive]() {
            if (!alive->load())
                return;
            self->m_statusValid = false;
            self->m_statusCacheMs = 0;
            ++self->m_statusGeneration;
            self->invalidateIgnored();
            Q_EMIT self->gitChanged();
        }, Qt::QueuedConnection);
        return result;
    });
}

// ── 写操作：成功由 runWriteAsync 统一失效缓存并推 gitChanged 给前端 ──

// 通用 .gitignore 规则：覆盖多语言常见编译产物、IDE 配置、依赖目录和 OS 文件。
// 不针对特定项目结构，适合大多数软件开发项目。
static const char* kDefaultGitignore = R"(# --- Operating System ---
.DS_Store
Thumbs.db
desktop.ini
*.swp
*.swo
*~

# --- IDE / Editor ---
.vs/
.vscode/
.idea/
*.user
*.suo
*.sln.docstates
*.project
*.classpath
.settings/
.ropeproject/

# --- Build outputs ---
build/
dist/
out/
target/
bin/
obj/
*.o
*.obj
*.exe
*.dll
*.lib
*.a
*.so
*.dylib
*.class
*.jar
*.war

# --- Dependencies / Package directories ---
node_modules/
vendor/
packages/
.gradle/
jspm_packages/
bower_components/

# --- Python ---
__pycache__/
*.pyc
*.pyo
*.egg-info/
.venv/
venv/
env/
.mypy_cache/
.pytest_cache/

# --- Java / Kotlin ---
*.class
*.jar
*.war
target/
*.gradle/
build/

# --- C / C++ ---
*.o
*.obj
*.exe
*.dll
*.lib
*.a
*.so
*.dylib
moc_*.cpp
ui_*.h
qrc_*.cpp

# --- C# / .NET ---
*.exe
*.dll
*.pdb
*.suo
bin/
obj/
*.csproj.user
*.cache
*.log
packages/
*.nupkg
.vs/

# --- Node / JavaScript / TypeScript ---
node_modules/
dist/
build/
*.tsbuildinfo

# --- Rust ---
target/
Cargo.lock

# --- Go ---
vendor/

# --- Environment / Config files with secrets ---
.env
.env.local
.env.*.local
*.pem
*.key

# --- Logs & Databases ---
*.log
*.sqlite
*.sqlite3
*.db

# --- Temporary files ---
tmp/
temp/
uploads/
media/
)";

QFuture<bool> GitManager::initRepo(const QString& name, const QString& email)
{
    QString workDir;
    {
        QMutexLocker lock(&m_gitMutex);
        m_lastError.clear();
        workDir = m_workDir;   // 快照：工作线程不再直接读 m_workDir
    }
    if (workDir.isEmpty() || !QDir(workDir).exists()) {
        setLastError(QStringLiteral("work directory does not exist"));
        return failedFuture();
    }
    if (name.trimmed().isEmpty() || email.trimmed().isEmpty()) {
        setLastError(QStringLiteral("user name and email are required"));
        return failedFuture();
    }
    return runWriteAsync([this, workDir, name, email]() -> bool {
        if (isRepo()) {
            setLastError(QStringLiteral("already a git repository"));
            return false;
        }
        // 1) git init
        QString out, err;
        if (runGit({ QStringLiteral("init") }, out, err) != 0)
            return false;

        // 2) 设置 local git config（仅当前仓库生效）
        runGit({ QStringLiteral("config"), QStringLiteral("user.name"), name.trimmed() }, out, err);
        runGit({ QStringLiteral("config"), QStringLiteral("user.email"), email.trimmed() }, out, err);

        // 3) 写入 .gitignore（不覆盖已有文件）
        const QString gitignorePath = QDir(workDir).absoluteFilePath(QStringLiteral(".gitignore"));
        if (!QFile::exists(gitignorePath)) {
            QFile f(gitignorePath);
            if (f.open(QIODevice::WriteOnly | QIODevice::Text)) {
                f.write(QByteArray::fromRawData(kDefaultGitignore, qstrlen(kDefaultGitignore)));
                f.close();
            }
        }

        // 4) 暂存 .gitignore 并完成初始 commit
        runGit({ QStringLiteral("add"), QStringLiteral(".gitignore") }, out, err);
        runGit({ QStringLiteral("commit"), QStringLiteral("-m"), QStringLiteral("Initial commit") }, out, err);
        return true;
    });
}

// Clone budget: a big repo on a slow link is a real scenario, and runGit's 120s cap is
// far too short for a network clone (it exists for push/pull/fetch on an open repo).
static constexpr int kCloneTimeoutMs = 30 * 60 * 1000;

QFuture<bool> GitManager::cloneRepo(const QString& gitUrl, const QString& targetDir)
{
    const QString url = gitUrl.trimmed();
    const QString target = QDir::cleanPath(QDir::fromNativeSeparators(targetDir.trimmed()));
    {
        QMutexLocker lock(&m_gitMutex);
        m_lastError.clear();
        m_cloneProgress.clear();
    }
    // Both preconditions are checked here (main thread) so a bad request never spawns
    // git. Note the future must be a *ready* one: an unstarted QFuture never triggers
    // the QWebChannel response and the frontend callback would hang forever.
    if (url.isEmpty()) {
        setLastError(QStringLiteral("repository URL is empty"));
        return failedFuture();
    }
    if (target.isEmpty() || !QDir::isAbsolutePath(target)) {
        setLastError(QStringLiteral("target directory must be an absolute path"));
        return failedFuture();
    }
    const QFileInfo targetInfo(target);
    if (targetInfo.exists()) {
        setLastError(QStringLiteral("target directory already exists: ") + target);
        return failedFuture();
    }
    const QString parent = targetInfo.absolutePath();
    if (!QFileInfo(parent).isDir()) {
        setLastError(QStringLiteral("parent directory does not exist: ") + parent);
        return failedFuture();
    }
    return dispatchAsync<bool>([this, url, target, parent]() -> bool {
        // git clone --progress writes one percentage line per step to stderr (separated
        // by \r, not \n) — only the last match matters, that is the current step.
        static const QRegularExpression re(QStringLiteral(
            "(Receiving objects|Resolving deltas|Compressing objects|Checking out files|Updating files)"
            "\\s*:\\s*\\d+%"));
        QString out, err;
        const int code = runGitStreaming(parent,
            { QStringLiteral("clone"), QStringLiteral("--progress"), QStringLiteral("--"), url, target },
            out, err, kCloneTimeoutMs,
            [this](const QByteArray& tail) {
                const QString text = QString::fromUtf8(tail);
                QString last;
                auto it = re.globalMatch(text);
                while (it.hasNext()) last = it.next().captured(0);
                if (!last.isEmpty()) setCloneProgress(last.simplified());
            });
        setCloneProgress(QString());
        if (code != 0) {
            // An interrupted clone leaves a half-written target directory behind. The
            // directory is something *we* just created (it was verified absent above)
            // and a .git inside proves it came from this very clone, so removing it is
            // safe — otherwise the user's retry is blocked by "target already exists"
            // and they have to delete that stump by hand.
            if (QFileInfo(QDir(target).absoluteFilePath(QStringLiteral(".git"))).exists())
                QDir(target).removeRecursively();
            return false;
        }
        return true;
    });
}

QFuture<QJsonObject> GitManager::getGitConfig() const
{
    return dispatchAsync<QJsonObject>([this] {
        QJsonObject cfg;
        if (!isRepo()) return cfg;
        QString out, err;
        // 读取 user.name（未设置时 stdout 为空字符串）
        if (runGit({ QStringLiteral("config"), QStringLiteral("user.name") }, out, err) == 0)
            cfg[QStringLiteral("name")] = out.trimmed();
        if (runGit({ QStringLiteral("config"), QStringLiteral("user.email") }, out, err) == 0)
            cfg[QStringLiteral("email")] = out.trimmed();
        return cfg;
    });
}

QFuture<bool> GitManager::setGitConfig(const QString& name, const QString& email)
{
    if (name.trimmed().isEmpty() && email.trimmed().isEmpty()) {
        setLastError(QStringLiteral("nothing to set"));
        return failedFuture();
    }
    return runWriteAsync([this, name, email] {
        QString out, err;
        if (!name.trimmed().isEmpty()
            && runGit({ QStringLiteral("config"), QStringLiteral("user.name"), name.trimmed() }, out, err) != 0)
            return false;
        if (!email.trimmed().isEmpty()
            && runGit({ QStringLiteral("config"), QStringLiteral("user.email"), email.trimmed() }, out, err) != 0)
            return false;
        return true;
    });
}

QFuture<QString> GitManager::getGitRemote() const
{
    return dispatchAsync<QString>([this] {
        if (!isRepo()) return QString();
        QString out, err;
        if (runGit({ QStringLiteral("remote"), QStringLiteral("get-url"), QStringLiteral("origin") }, out, err) == 0)
            return QString(out.trimmed());
        return QString();
    });
}

QFuture<bool> GitManager::setGitRemote(const QString& url)
{
    if (url.trimmed().isEmpty()) {
        setLastError(QStringLiteral("remote URL is empty"));
        return failedFuture();
    }
    return runWriteAsync([this, url] {
        QString out, err;
        // 先检查 origin 是否已存在
        if (runGit({ QStringLiteral("remote"), QStringLiteral("get-url"), QStringLiteral("origin") }, out, err) == 0) {
            // 已存在 → set-url 更新
            if (runGit({ QStringLiteral("remote"), QStringLiteral("set-url"), QStringLiteral("origin"), url.trimmed() }, out, err) != 0)
                return false;
        } else {
            // 不存在 → add
            if (runGit({ QStringLiteral("remote"), QStringLiteral("add"), QStringLiteral("origin"), url.trimmed() }, out, err) != 0)
                return false;
        }
        return true;
    });
}

QFuture<bool> GitManager::stage(const QString& file)
{
    return runWriteAsync([this, file] {
        QString out, err;
        return runGit({ QStringLiteral("add"), QStringLiteral("--"), file }, out, err) == 0;
    });
}

QFuture<bool> GitManager::unstage(const QString& file)
{
    return runWriteAsync([this, file] {
        QString out, err;
        // reset HEAD -- <file> 把文件移出暂存区（保留工作区改动）
        return runGit({ QStringLiteral("reset"), QStringLiteral("HEAD"), QStringLiteral("--"), file }, out, err) == 0;
    });
}

QFuture<bool> GitManager::stageAll()
{
    return runWriteAsync([this] {
        QString out, err;
        return runGit({ QStringLiteral("add"), QStringLiteral("-A") }, out, err) == 0;
    });
}

QFuture<bool> GitManager::unstageAll()
{
    return runWriteAsync([this] {
        QString out, err;
        // reset HEAD -- 把所有文件移出暂存区（保留工作区改动）
        return runGit({ QStringLiteral("reset"), QStringLiteral("HEAD"), QStringLiteral("--") }, out, err) == 0;
    });
}

QFuture<bool> GitManager::discardFile(const QString& file)
{
    if (file.trimmed().isEmpty()) {
        setLastError(QStringLiteral("empty file path"));
        return failedFuture();
    }
    return runWriteAsync([this, file] {
        QString out, err;
        // checkout -- <file> 用暂存区内容覆盖工作区（工作区更改不可恢复）
        return runGit({ QStringLiteral("checkout"), QStringLiteral("--"), file }, out, err) == 0;
    });
}

QFuture<bool> GitManager::commit(const QString& message)
{
    if (message.trimmed().isEmpty()) {
        setLastError(QStringLiteral("empty commit message"));
        return failedFuture();
    }
    return runWriteAsync([this, message] {
        QString out, err;
        return runGit({ QStringLiteral("commit"), QStringLiteral("-m"), message }, out, err) == 0;
    });
}

QFuture<bool> GitManager::push()
{
    return runWriteAsync([this] {
        QString out, err;
        return runGit({ QStringLiteral("push") }, out, err) == 0;
    });
}

QFuture<bool> GitManager::pull()
{
    return runWriteAsync([this] {
        QString out, err;
        return runGit({ QStringLiteral("pull") }, out, err) == 0;
    });
}

QFuture<bool> GitManager::fetch()
{
    return runWriteAsync([this] {
        QString out, err;
        return runGit({ QStringLiteral("fetch"), QStringLiteral("--all") }, out, err) == 0;
    });
}

QFuture<bool> GitManager::stashPush()
{
    return runWriteAsync([this] {
        QString out, err;
        // 不带 message，未跟踪文件默认不包含（git 默认行为）
        return runGit({ QStringLiteral("stash"), QStringLiteral("push") }, out, err) == 0;
    });
}

QFuture<bool> GitManager::stashPop()
{
    return runWriteAsync([this] {
        QString out, err;
        // 无 stash 时 git 报错 "No stash entries found"，错误进 m_lastError 给前端
        return runGit({ QStringLiteral("stash"), QStringLiteral("pop") }, out, err) == 0;
    });
}

QFuture<bool> GitManager::cherryPick(const QString& hash)
{
    if (hash.trimmed().isEmpty()) {
        setLastError(QStringLiteral("empty commit hash"));
        return failedFuture();
    }
    return runWriteAsync([this, hash] {
        QString out, err;
        return runGit({ QStringLiteral("cherry-pick"), hash }, out, err) == 0;
    });
}

QFuture<bool> GitManager::rebase(const QString& branch)
{
    if (branch.trimmed().isEmpty()) {
        setLastError(QStringLiteral("empty branch name"));
        return failedFuture();
    }
    return runWriteAsync([this, branch] {
        QString out, err;
        // 冲突时 git 进入 rebase 中间态并报错，前端提示后用终端处理（--continue/--abort）
        return runGit({ QStringLiteral("rebase"), branch }, out, err) == 0;
    });
}

QFuture<bool> GitManager::checkoutBranch(const QString& name)
{
    return runWriteAsync([this, name] {
        QString out, err;
        return runGit({ QStringLiteral("checkout"), name }, out, err) == 0;
    });
}

QFuture<bool> GitManager::createBranch(const QString& name, bool checkout)
{
    if (name.trimmed().isEmpty()) {
        setLastError(QStringLiteral("empty branch name"));
        return failedFuture();
    }
    return runWriteAsync([this, name, checkout] {
        QString out, err;
        if (checkout) {
            // checkout -b 一步创建并切换
            return runGit({ QStringLiteral("checkout"), QStringLiteral("-b"), name }, out, err) == 0;
        }
        return runGit({ QStringLiteral("branch"), name }, out, err) == 0;
    });
}

QFuture<bool> GitManager::deleteBranch(const QString& name, bool force)
{
    if (name.trimmed().isEmpty()) {
        setLastError(QStringLiteral("empty branch name"));
        return failedFuture();
    }
    return runWriteAsync([this, name, force] {
        QString out, err;
        // -d 安全删除：当前分支/未合并分支会被 git 自己拒绝（错误信息进 m_lastError）
        // -D 强制删除：跳过未合并检查
        const QString flag = force ? QStringLiteral("-D") : QStringLiteral("-d");
        return runGit({ QStringLiteral("branch"), flag, name }, out, err) == 0;
    });
}

QFuture<bool> GitManager::deleteRemoteBranch(const QString& name)
{
    // name 形如 "origin/feature-x"：第一段是 remote，其余是分支名
    const int slash = name.indexOf(QLatin1Char('/'));
    if (slash <= 0 || slash == name.length() - 1) {
        setLastError(QStringLiteral("invalid remote branch name: ") + name);
        return failedFuture();
    }
    const QString remote = name.left(slash);
    const QString branch = name.mid(slash + 1);
    return runWriteAsync([this, remote, branch] {
        QString out, err;
        return runGit({ QStringLiteral("push"), remote, QStringLiteral("--delete"), branch }, out, err) == 0;
    });
}

QFuture<bool> GitManager::publishBranch(const QString& name)
{
    if (name.trimmed().isEmpty()) {
        setLastError(QStringLiteral("empty branch name"));
        return failedFuture();
    }
    return runWriteAsync([this, name] {
        QString out, err;
        // 等价于命令行提示的 git push --set-upstream origin <branch>
        return runGit({ QStringLiteral("push"), QStringLiteral("--set-upstream"), QStringLiteral("origin"), name }, out, err) == 0;
    });
}

// ── 远程建库：GitHub / Gitee / GitLab ──
// 三个平台只在三处不同：endpoint、token 的走法、失败响应里 message 的形状。
// 把它们收进两个本地函数，主流程只剩"发请求 + 归因"。
namespace {

// 平台 → (URL, 鉴权方式, 请求体)。回来 false 表示 provider 不认识。
bool buildCreateRepoRequest(const QString& provider, const QString& name, bool isPrivate,
                            const QString& token, QNetworkRequest& req, QByteArray& body)
{
    const QString p = provider.trimmed().toLower();
    // GitHub 缺 User-Agent 直接 403；另外两家忽略它，统一带上。
    req.setHeader(QNetworkRequest::UserAgentHeader, QStringLiteral("MVision-AIChat"));

    if (p == QLatin1String("github")) {
        req.setUrl(QUrl(QStringLiteral("https://api.github.com/user/repos")));
        req.setRawHeader("Authorization", "token " + token.toUtf8());
        req.setRawHeader("Accept", "application/vnd.github+json");
        req.setRawHeader("X-GitHub-Api-Version", "2022-11-28");
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        QJsonObject o;
        o.insert(QStringLiteral("name"), name);
        o.insert(QStringLiteral("private"), isPrivate);
        o.insert(QStringLiteral("auto_init"), false);   // 空仓库：否则首推会撞 non-fast-forward
        body = QJsonDocument(o).toJson(QJsonDocument::Compact);
        return true;
    }

    if (p == QLatin1String("gitee")) {
        // Gitee v5 只认 access_token 参数，不认 Authorization 头
        QUrl u(QStringLiteral("https://gitee.com/api/v5/user/repos"));
        QUrlQuery q;
        q.addQueryItem(QStringLiteral("access_token"), token);
        u.setQuery(q);
        req.setUrl(u);
        req.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
        QJsonObject o;
        o.insert(QStringLiteral("name"), name);
        o.insert(QStringLiteral("private"), isPrivate);
        o.insert(QStringLiteral("auto_init"), false);
        body = QJsonDocument(o).toJson(QJsonDocument::Compact);
        return true;
    }

    if (p == QLatin1String("gitlab")) {
        req.setUrl(QUrl(QStringLiteral("https://gitlab.com/api/v4/projects")));
        req.setRawHeader("PRIVATE-TOKEN", token.toUtf8());
        req.setRawHeader("Accept", "application/json");
        // GitLab 的 REST 只吃 form-urlencoded（JSON body 会被 400 掉）
        req.setHeader(QNetworkRequest::ContentTypeHeader,
                      QStringLiteral("application/x-www-form-urlencoded"));
        QUrlQuery form;
        form.addQueryItem(QStringLiteral("name"), name);
        form.addQueryItem(QStringLiteral("visibility"),
                          isPrivate ? QStringLiteral("private") : QStringLiteral("public"));
        body = form.query(QUrl::FullyEncoded).toUtf8();
        return true;
    }

    return false;
}

// 失败响应里的可读信息。三家的形状各不相同：
//   GitHub {"message":"...","errors":[{"message":"..."}]}
//   Gitee  {"message":"..."} 或 {"error":"..."}
//   GitLab {"message":{"name":["is too short"]}}
QString remoteRepoFirstMessage(const QJsonObject& obj)
{
    const QJsonValue msg = obj.value(QStringLiteral("message"));
    if (msg.isString()) return msg.toString();
    if (msg.isObject()) {
        const QJsonObject m = msg.toObject();
        for (auto it = m.constBegin(); it != m.constEnd(); ++it) {
            const QJsonArray arr = it.value().toArray();
            if (!arr.isEmpty()) return arr.at(0).toString();
            if (it.value().isString()) return it.value().toString();
        }
    }
    if (msg.isArray() && !msg.toArray().isEmpty()) return msg.toArray().at(0).toString();

    const QJsonValue err = obj.value(QStringLiteral("error"));
    if (err.isString()) return err.toString();
    if (err.isObject()) return err.toObject().value(QStringLiteral("message")).toString();

    const QJsonValue errors = obj.value(QStringLiteral("errors"));
    if (errors.isArray() && !errors.toArray().isEmpty()) {
        const QJsonValue first = errors.toArray().at(0);
        if (first.isObject()) return first.toObject().value(QStringLiteral("message")).toString();
        if (first.isString()) return first.toString();
    }
    return QString();
}

QString remoteRepoReasonForStatus(int status)
{
    switch (status) {
    case 401: return QStringLiteral("unauthorized");
    // GitHub 对"token 缺 scope"和"仓库不存在"都回 403/404，无法区分，统一按权限提示，
    // 平台原文会一起带回前端（用户能看出是 scope 问题还是 not found）。
    case 403: return QStringLiteral("forbidden");
    case 404: return QStringLiteral("forbidden");
    case 409: return QStringLiteral("conflict");
    case 422: return QStringLiteral("conflict");
    case 400: return QStringLiteral("invalid");
    default:  return QStringLiteral("http");
    }
}

} // namespace

QFuture<QJsonObject> GitManager::createRemoteRepo(const QString& provider, const QString& name,
                                                  bool isPrivate, const QString& token)
{
    const QString prov = provider.trimmed().toLower();
    const QString repoName = name.trimmed();
    const QString pat = token.trimmed();

    auto failure = [](const QString& reason, const QString& message) {
        QJsonObject o;
        o.insert(QStringLiteral("ok"), false);
        o.insert(QStringLiteral("reason"), reason);
        o.insert(QStringLiteral("status"), 0);
        o.insert(QStringLiteral("message"), message);
        return o;
    };

    if (pat.isEmpty())
        return QtFuture::makeReadyValueFuture(failure(QStringLiteral("no_token"),
                                                       QStringLiteral("access token is empty")));
    if (repoName.isEmpty())
        return QtFuture::makeReadyValueFuture(failure(QStringLiteral("invalid"),
                                                       QStringLiteral("repository name is empty")));
    if (prov != QLatin1String("github") && prov != QLatin1String("gitee")
        && prov != QLatin1String("gitlab"))
        return QtFuture::makeReadyValueFuture(failure(QStringLiteral("unsupported"),
                                                       QStringLiteral("unsupported provider: ") + prov));

    QNetworkRequest req;
    QByteArray body;
    if (!buildCreateRepoRequest(prov, repoName, isPrivate, pat, req, body))
        return QtFuture::makeReadyValueFuture(failure(QStringLiteral("unsupported"), prov));

    QSharedPointer<QPromise<QJsonObject>> promise(new QPromise<QJsonObject>());
    promise->start();
    QFuture<QJsonObject> future = promise->future();

    // 每次请求自建 NAM（无 parent）：GitManager 按工程挂载、切工程即析构，而建库要几秒。
    // 做成成员会让"对象先死、回复后到"变成悬空回调；这里的 lambda 只捕获值，不碰 this，
    // reply 自己 deleteLater 收尾，所以桥先死也不会崩（前端拿到的 promise 仍会完成）。
    auto* nam = new QNetworkAccessManager();
    nam->setTransferTimeout(30000);   // 卡住 30s 就回 network 失败，不让前端无限等待
    QNetworkReply* reply = nam->post(req, body);
    QObject::connect(reply, &QNetworkReply::finished, reply,
                     [reply, nam, promise, prov]() {
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QByteArray payload = reply->readAll();
        QJsonObject result;
        if (status == 0) {
            // 连状态码都没有 = 没走到 HTTP（DNS / TLS / 代理 / 超时）
            result.insert(QStringLiteral("ok"), false);
            result.insert(QStringLiteral("reason"), QStringLiteral("network"));
            result.insert(QStringLiteral("status"), 0);
            result.insert(QStringLiteral("message"), reply->errorString());
        } else if (status >= 200 && status < 300) {
            const QJsonObject obj = QJsonDocument::fromJson(payload).object();
            QString fullName, webUrl, cloneUrl;
            if (prov == QLatin1String("gitlab")) {
                fullName = obj.value(QStringLiteral("path_with_namespace")).toString();
                webUrl = obj.value(QStringLiteral("web_url")).toString();
                cloneUrl = obj.value(QStringLiteral("http_url_to_repo")).toString();
            } else {
                fullName = obj.value(QStringLiteral("full_name")).toString();
                webUrl = obj.value(QStringLiteral("html_url")).toString();
                cloneUrl = obj.value(QStringLiteral("clone_url")).toString();
                // Gitee 的仓库对象不带 clone_url：https 克隆地址就是 web 地址 + .git
                if (cloneUrl.isEmpty() && !webUrl.isEmpty())
                    cloneUrl = webUrl + QStringLiteral(".git");
            }
            result.insert(QStringLiteral("ok"), true);
            result.insert(QStringLiteral("provider"), prov);
            result.insert(QStringLiteral("fullName"), fullName);
            result.insert(QStringLiteral("webUrl"), webUrl);
            result.insert(QStringLiteral("cloneUrl"), cloneUrl);
        } else {
            const QJsonObject obj = QJsonDocument::fromJson(payload).object();
            QString msg = remoteRepoFirstMessage(obj);
            if (msg.isEmpty()) msg = QString::fromUtf8(payload).left(300).trimmed();
            QString reason = remoteRepoReasonForStatus(status);
            // 403 也可能是限流：GitHub 用 X-RateLimit-Remaining: 0 区分，
            // 这种场景提示"稍后再试"比"权限不足"准确。
            if (status == 403
                && reply->rawHeader("X-RateLimit-Remaining") == QByteArrayLiteral("0")) {
                reason = QStringLiteral("rate_limited");
            }
            result.insert(QStringLiteral("ok"), false);
            result.insert(QStringLiteral("reason"), reason);
            result.insert(QStringLiteral("status"), status);
            result.insert(QStringLiteral("message"), msg);
        }
        promise->addResult(result);
        promise->finish();
        reply->deleteLater();
        nam->deleteLater();
    });
    return future;
}

// ── `git worktree list --porcelain` 解析（branchesForUi / switchBranch 共用）──
// porcelain 输出形如（条目之间以空行分隔）：
//   worktree D:/Src/NewApp8
//   HEAD 4f2a9c1...
//   branch refs/heads/master        ← detached 时这一行改为 "detached"
// branch 统一剥掉 refs/heads/ 前缀，detached 时留空。
struct GitWorktreeEntry
{
    QString path;
    QString head;
    QString branch;
    bool detached{false};
};

static QList<GitWorktreeEntry> parseWorktreeListPorcelain(const QString& out)
{
    QList<GitWorktreeEntry> list;
    GitWorktreeEntry cur;
    bool hasCur = false;
    auto flush = [&]() {
        if (!hasCur) return;
        cur.path = QDir::cleanPath(cur.path);
        list.append(cur);
        cur = GitWorktreeEntry();
        hasCur = false;
    };
    const QStringList lines = out.split(QLatin1Char('\n'));
    for (const QString& line : lines) {
        const QString t = line.trimmed();
        if (t.isEmpty()) { flush(); continue; }
        if (t.startsWith(QLatin1String("worktree "))) {
            cur.path = t.mid(9).trimmed();
            hasCur = true;
        } else if (t.startsWith(QLatin1String("HEAD "))) {
            cur.head = t.mid(5).trimmed();
        } else if (t.startsWith(QLatin1String("branch "))) {
            QString ref = t.mid(7).trimmed();
            if (ref.startsWith(QLatin1String("refs/heads/"))) ref = ref.mid(11);
            cur.branch = ref;
        } else if (t == QLatin1String("detached")) {
            cur.detached = true;
        }
    }
    flush();
    return list;
}

QFuture<QJsonObject> GitManager::branchesForUi() const
{
    return dispatchAsync<QJsonObject>([this]() -> QJsonObject {
        if (!isRepo()) {
            return QJsonObject{
                { QStringLiteral("isRepo"), false },
                { QStringLiteral("error"), QStringLiteral("not a git repository") }
            };
        }

        // ① 工作树占用表：分支短名 → 工作树路径
        QHash<QString, QString> branchOwner;
        QJsonArray worktreesJson;
        {
            QString out, err;
            if (runGit({ QStringLiteral("worktree"), QStringLiteral("list"), QStringLiteral("--porcelain") }, out, err) == 0) {
                const auto entries = parseWorktreeListPorcelain(out);
                for (const auto& wt : entries) {
                    worktreesJson.append(QJsonObject{
                        { QStringLiteral("path"), wt.path },
                        { QStringLiteral("head"), wt.head },
                        { QStringLiteral("branch"), wt.branch },
                        { QStringLiteral("detached"), wt.detached }
                    });
                    if (!wt.branch.isEmpty() && !branchOwner.contains(wt.branch))
                        branchOwner.insert(wt.branch, wt.path);
                }
            }
        }

        // ② 本工作树路径：用于区分"被自己占用"（当前分支就是它）与"被别人占用"
        QString selfPath;
        {
            QString out, err;
            if (runGit({ QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel") }, out, err) == 0)
                selfPath = QDir::cleanPath(out.trimmed());
        }

        // ③ 分支列表（与 branches() 同一命令与格式，判定远程/本地必须用完整 refname）
        QString out, err;
        runGit({
            QStringLiteral("for-each-ref"),
            QStringLiteral("--format=%(HEAD)%1f%(refname)%1f%(refname:short)%1f%(upstream:short)"),
            QStringLiteral("refs/heads"), QStringLiteral("refs/remotes")
        }, out, err);

        QJsonArray branchesJson;
        QString current;
        const QChar fieldSep = QChar(0x1f);
        const QStringList records = out.split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        for (const QString& rec : records) {
            const QStringList f = rec.split(fieldSep);
            if (f.size() < 3) continue;
            const QString headMark = f.at(0).trimmed();
            const QString refname = f.at(1);
            const QString name = f.at(2);
            const QString upstream = f.size() >= 4 ? f.at(3) : QString();
            // origin/HEAD 这类符号引用对用户没有意义，菜单里不展示
            if (refname.endsWith(QLatin1String("/HEAD"))) continue;
            const bool isRemote = refname.startsWith(QLatin1String("refs/remotes"));
            const bool isCurrent = headMark == QLatin1String("*");
            if (isCurrent) current = name;
            const QString owner = isRemote ? QString() : branchOwner.value(name);
            branchesJson.append(QJsonObject{
                { QStringLiteral("name"), name },
                { QStringLiteral("isCurrent"), isCurrent },
                { QStringLiteral("isRemote"), isRemote },
                { QStringLiteral("upstream"), upstream },
                { QStringLiteral("worktreePath"), owner },
                { QStringLiteral("inUse"), !owner.isEmpty() },
                { QStringLiteral("inUseBySelf"), !owner.isEmpty() && owner == selfPath }
            });
        }

        return QJsonObject{
            { QStringLiteral("isRepo"), true },
            { QStringLiteral("current"), current },
            { QStringLiteral("detached"), current.isEmpty() },
            { QStringLiteral("worktreePath"), selfPath },
            { QStringLiteral("branches"), branchesJson },
            { QStringLiteral("worktrees"), worktreesJson }
        };
    });
}

QFuture<QJsonObject> GitManager::switchBranch(const QString& name, bool stashFirst)
{
    if (name.trimmed().isEmpty()) {
        const QString msg = QStringLiteral("empty branch name");
        setLastError(msg);
        return QtFuture::makeReadyValueFuture(QJsonObject{
            { QStringLiteral("ok"), false },
            { QStringLiteral("reason"), QStringLiteral("invalid") },
            { QStringLiteral("error"), msg }
        });
    }
    return runWriteJsonAsync([this, name, stashFirst]() -> QJsonObject {
        // ① 当前分支（detached HEAD 时 symbolic-ref 以非 0 退出）
        QString curOut, curErr;
        const bool detached = runGit({ QStringLiteral("symbolic-ref"), QStringLiteral("-q"),
                                       QStringLiteral("--short"), QStringLiteral("HEAD") }, curOut, curErr, true) != 0;
        if (!detached && curOut.trimmed() == name)
            return QJsonObject{ { QStringLiteral("ok"), true }, { QStringLiteral("noop"), true } };

        // ② 目标分支被别的工作树占用：提前给出可读原因，否则用户看到的是
        //    git 原始报错 "fatal: 'x' is already checked out at ..."。
        QString wtOut, wtErr;
        if (runGit({ QStringLiteral("worktree"), QStringLiteral("list"), QStringLiteral("--porcelain") }, wtOut, wtErr) == 0) {
            for (const auto& wt : parseWorktreeListPorcelain(wtOut)) {
                if (wt.branch != name) continue;
                return QJsonObject{
                    { QStringLiteral("ok"), false },
                    { QStringLiteral("reason"), QStringLiteral("branch_in_use") },
                    { QStringLiteral("worktreePath"), wt.path },
                    { QStringLiteral("error"), QStringLiteral("branch is already checked out at ") + wt.path }
                };
            }
        }

        // ③ 脏工作区守卫：只看已跟踪文件的改动 —— 未跟踪文件通常不阻塞 checkout，
        //    真会冲突时 git 自己会拒绝并给出明确错误，不必在这里扩大拦截面。
        QString stOut, stErr;
        runGit({ QStringLiteral("status"), QStringLiteral("--porcelain"),
                 QStringLiteral("--untracked-files=no") }, stOut, stErr);
        const bool dirty = !stOut.trimmed().isEmpty();
        if (dirty) {
            if (!stashFirst) {
                return QJsonObject{
                    { QStringLiteral("ok"), false },
                    { QStringLiteral("reason"), QStringLiteral("dirty") }
                };
            }
            QString sOut, sErr;
            if (runGit({ QStringLiteral("stash"), QStringLiteral("push") }, sOut, sErr) != 0) {
                return QJsonObject{
                    { QStringLiteral("ok"), false },
                    { QStringLiteral("reason"), QStringLiteral("stash_failed") },
                    { QStringLiteral("error"), sErr.trimmed().isEmpty() ? lastError() : sErr.trimmed() }
                };
            }
        }

        // ④ 切分支
        QString out, err;
        if (runGit({ QStringLiteral("checkout"), name }, out, err) != 0) {
            return QJsonObject{
                { QStringLiteral("ok"), false },
                { QStringLiteral("reason"), QStringLiteral("checkout_failed") },
                { QStringLiteral("error"), err.trimmed().isEmpty() ? lastError() : err.trimmed() }
            };
        }
        return QJsonObject{
            { QStringLiteral("ok"), true },
            { QStringLiteral("stashed"), dirty }
        };
    });
}

QFuture<QJsonObject> GitManager::fetchAll()
{
    return runWriteJsonAsync([this]() -> QJsonObject {
        QString out, err;
        // --prune：清掉上游已删除的 remote-tracking 分支（不动工作区、不动本地分支）
        if (runGit({ QStringLiteral("fetch"), QStringLiteral("--all"), QStringLiteral("--prune") }, out, err) != 0) {
            return QJsonObject{
                { QStringLiteral("ok"), false },
                { QStringLiteral("error"), err.trimmed().isEmpty() ? lastError() : err.trimmed() }
            };
        }
        return QJsonObject{
            { QStringLiteral("ok"), true },
            { QStringLiteral("output"), out.trimmed() }
        };
    });
}

QFuture<QJsonObject> GitManager::pullCurrent()
{
    return runWriteJsonAsync([this]() -> QJsonObject {
        QString out, err;
        // 强制 ff-only：分叉时直接失败并回传原因，绝不生成 merge commit、绝不进入冲突态
        if (runGit({ QStringLiteral("pull"), QStringLiteral("--ff-only") }, out, err) != 0) {
            return QJsonObject{
                { QStringLiteral("ok"), false },
                { QStringLiteral("error"), err.trimmed().isEmpty() ? lastError() : err.trimmed() }
            };
        }
        return QJsonObject{
            { QStringLiteral("ok"), true },
            { QStringLiteral("output"), out.trimmed() }
        };
    });
}

// ──────────────────────────────────────────────────────────────────────
//  Worktree：新对话跑在独立工作区里的支撑。
//  三条 git 现实（错误提示里也照这个口径写，避免用户以为是我们 bug）：
//   ① 同一个分支不能在两个工作树里同时 checkout；
//   ② 工作树目录里 .git 是一个文件（指向主仓库的 .git/worktrees/<name>），不是目录；
//   ③ worktree add 不建多级父目录、也不接受非空目录作目标。
// ──────────────────────────────────────────────────────────────────────

// 路径比较：Windows 盘符/目录名大小写不敏感，逐字节比会把同一目录判成两个
static bool samePath(const QString& a, const QString& b)
{
    if (a.isEmpty() || b.isEmpty()) return false;
#ifdef Q_OS_WIN
    return QDir::cleanPath(a).compare(QDir::cleanPath(b), Qt::CaseInsensitive) == 0;
#else
    return QDir::cleanPath(a) == QDir::cleanPath(b);
#endif
}

QFuture<QJsonObject> GitManager::listWorktrees() const
{
    return dispatchAsync<QJsonObject>([this]() -> QJsonObject {
        auto failW = [](const QString& msg) {
            QJsonObject o;
            o[QStringLiteral("ok")] = false;
            o[QStringLiteral("message")] = msg;
            o[QStringLiteral("error")] = msg;
            return o;
        };
        if (!isRepo())
            return failW(QStringLiteral("当前工程不是 git 仓库"));

        QString out, err;
        if (runGit({ QStringLiteral("worktree"), QStringLiteral("list"), QStringLiteral("--porcelain") }, out, err) != 0)
            return failW(err.trimmed().isEmpty() ? lastError() : err.trimmed());

        const auto entries = parseWorktreeListPorcelain(out);

        // 本目录：优先用 rev-parse（它就是"当前工作树根"的定义）；失败再退回 m_workDir
        QString selfPath;
        {
            QString o, e;
            if (runGit({ QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel") }, o, e) == 0)
                selfPath = QDir::cleanPath(o.trimmed());
            if (selfPath.isEmpty()) {
                QMutexLocker lock(&m_gitMutex);
                selfPath = QDir::cleanPath(m_workDir);
            }
        }

        QJsonArray arr;
        for (int i = 0; i < entries.size(); ++i) {
            const GitWorktreeEntry& wt = entries.at(i);
            QJsonObject o;
            o[QStringLiteral("path")] = wt.path;
            o[QStringLiteral("head")] = wt.head;
            o[QStringLiteral("branch")] = wt.branch;
            o[QStringLiteral("detached")] = wt.detached;
            o[QStringLiteral("isCurrent")] = samePath(wt.path, selfPath);
            o[QStringLiteral("isMain")] = (i == 0);
            arr.append(o);
        }
        QJsonObject root;
        root[QStringLiteral("ok")] = true;
        root[QStringLiteral("worktrees")] = arr;
        return root;
    });
}

QFuture<QJsonObject> GitManager::createWorktree(const QString& baseRef, const QString& newBranch)
{
    return runWriteJsonAsync([this, baseRef, newBranch]() -> QJsonObject {
        auto failW = [](const QString& msg, const QString& reason) {
            QJsonObject o;
            o[QStringLiteral("ok")] = false;
            o[QStringLiteral("reason")] = reason;
            o[QStringLiteral("message")] = msg;
            o[QStringLiteral("error")] = msg;
            return o;
        };
        if (!isRepo())
            return failW(QStringLiteral("当前工程不是 git 仓库，无法创建工作树"), QStringLiteral("not_a_repo"));

        // 仓库根：worktree add 的落点、以及"兄弟目录"的计算都基于它
        QString rootOut, rootErr;
        if (runGit({ QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel") }, rootOut, rootErr) != 0
            || rootOut.trimmed().isEmpty()) {
            return failW(QStringLiteral("取仓库根目录失败：%1").arg(rootErr.trimmed()),
                         QStringLiteral("not_a_repo"));
        }
        const QString repoRoot = QDir::cleanPath(rootOut.trimmed());

        // rebase / merge / cherry-pick 中间态里建工作树，等于把半个未完成状态复制出去
        {
            QString o, e;
            if (runGit({ QStringLiteral("rev-parse"), QStringLiteral("--absolute-git-dir") }, o, e) == 0) {
                const QString gitDir = o.trimmed();
                if (!gitDir.isEmpty()
                    && (QFile::exists(gitDir + QStringLiteral("/rebase-merge"))
                        || QFile::exists(gitDir + QStringLiteral("/rebase-apply"))
                        || QFile::exists(gitDir + QStringLiteral("/MERGE_HEAD"))
                        || QFile::exists(gitDir + QStringLiteral("/CHERRY_PICK_HEAD")))) {
                    return failW(QStringLiteral("仓库正处于 rebase / merge / cherry-pick 中间态，先结束它再创建工作树"),
                                 QStringLiteral("in_progress"));
                }
            }
        }

        // 分支名：调用方不给就生成。前缀固定 mvai/ —— 用户一眼能认出"这是 AI 建的工作树分支"
        QString branchName = newBranch.trimmed();
        if (branchName.isEmpty())
            branchName = QStringLiteral("mvai/wt-%1")
                             .arg(QDateTime::currentDateTime().toString(QStringLiteral("MMdd-HHmmss")));
        // 目录名：'/' 必须换掉（Windows 上 '/' 是分隔符，留着会建出子目录）
        QString slug = branchName;
        if (slug.startsWith(QLatin1String("mvai/"))) slug = slug.mid(5);
        slug.replace(QLatin1Char('/'), QLatin1Char('-'));

        const QString wtPath = QDir::cleanPath(
            QFileInfo(repoRoot).absolutePath() + QStringLiteral("/.mvai-worktrees/")
            + QFileInfo(repoRoot).fileName() + QStringLiteral("/") + slug);

        // 目标目录：必须不存在或是空目录（worktree add 自己也会拒，但这里能给中文原因）
        QDir target(wtPath);
        if (target.exists()
            && !target.entryList(QDir::NoDotAndDotDot | QDir::AllEntries).isEmpty()) {
            return failW(QStringLiteral("目录已存在且非空：%1").arg(wtPath), QStringLiteral("path_exists"));
        }
        // 分支重名：worktree add -b 会直接失败，先给出能改的原因
        {
            QString o, e;
            if (runGit({ QStringLiteral("rev-parse"), QStringLiteral("--verify"), QStringLiteral("--quiet"),
                         QStringLiteral("refs/heads/") + branchName }, o, e, true) == 0) {
                return failW(QStringLiteral("分支 %1 已存在，请换一个名字").arg(branchName),
                             QStringLiteral("branch_exists"));
            }
        }
        // 基准 ref：默认当前 HEAD（= 用户此刻看到的那条分支）
        QString base = baseRef.trimmed();
        if (base.isEmpty()) base = QStringLiteral("HEAD");
        {
            QString o, e;
            if (runGit({ QStringLiteral("rev-parse"), QStringLiteral("--verify"), QStringLiteral("--quiet"),
                         base + QStringLiteral("^{commit}") }, o, e, true) != 0) {
                return failW(QStringLiteral("基准分支不存在：%1").arg(base), QStringLiteral("bad_base"));
            }
        }
        // worktree add 不建多级父目录
        QDir().mkpath(QFileInfo(wtPath).absolutePath());

        QString out, err;
        if (runGit({ QStringLiteral("worktree"), QStringLiteral("add"), QStringLiteral("-b"), branchName,
                     wtPath, base }, out, err) != 0) {
            // git 把进度写 stderr、错误也写 stderr：原样回传给用户（"already exists"、
            // "is already checked out at" 这些信息量最大）
            const QString msg = err.trimmed().isEmpty() ? out.trimmed() : err.trimmed();
            return failW(msg.isEmpty() ? QStringLiteral("git worktree add 失败") : msg,
                         QStringLiteral("add_failed"));
        }
        QJsonObject o;
        o[QStringLiteral("ok")] = true;
        o[QStringLiteral("path")] = wtPath;
        o[QStringLiteral("branch")] = branchName;
        o[QStringLiteral("baseRef")] = base;
        o[QStringLiteral("output")] = out.trimmed();
        return o;
    });
}

QFuture<QJsonObject> GitManager::removeWorktree(const QString& path, bool force)
{
    return runWriteJsonAsync([this, path, force]() -> QJsonObject {
        auto failW = [](const QString& msg, const QString& reason) {
            QJsonObject o;
            o[QStringLiteral("ok")] = false;
            o[QStringLiteral("reason")] = reason;
            o[QStringLiteral("message")] = msg;
            o[QStringLiteral("error")] = msg;
            return o;
        };
        if (!isRepo())
            return failW(QStringLiteral("当前工程不是 git 仓库"), QStringLiteral("not_a_repo"));
        if (path.trimmed().isEmpty())
            return failW(QStringLiteral("工作树路径为空"), QStringLiteral("bad_path"));

        QString out, err;
        if (runGit({ QStringLiteral("worktree"), QStringLiteral("list"), QStringLiteral("--porcelain") }, out, err) != 0)
            return failW(err.trimmed().isEmpty() ? lastError() : err.trimmed(), QStringLiteral("list_failed"));

        // 目标必须真的是本仓库登记的工作树：不靠 git 兜底拒绝任意目录
        const auto entries = parseWorktreeListPorcelain(out);
        int idx = -1;
        for (int i = 0; i < entries.size(); ++i) {
            if (samePath(entries.at(i).path, path)) { idx = i; break; }
        }
        if (idx < 0)
            return failW(QStringLiteral("该目录不在本仓库的工作树登记表里：%1").arg(path),
                         QStringLiteral("not_a_worktree"));
        if (idx == 0)
            return failW(QStringLiteral("主工作树（仓库本身）不能移除"), QStringLiteral("is_main"));

        // 从主工作树执行：本对象的工作目录正是要被删掉的那棵，而 Windows 上删不掉
        // 自己进程的 cwd。git 允许 -C 串联，给绝对路径时以后者为准。
        const QString mainPath = entries.at(0).path;
        QStringList args{ QStringLiteral("-C"), mainPath, QStringLiteral("worktree"), QStringLiteral("remove") };
        if (force) args << QStringLiteral("--force");
        args << entries.at(idx).path;

        QString out2, err2;
        if (runGit(args, out2, err2) != 0) {
            const QString msg = err2.trimmed().isEmpty() ? out2.trimmed() : err2.trimmed();
            return failW(msg.isEmpty() ? QStringLiteral("git worktree remove 失败") : msg,
                         force ? QStringLiteral("remove_failed") : QStringLiteral("dirty_or_locked"));
        }
        QJsonObject o;
        o[QStringLiteral("ok")] = true;
        o[QStringLiteral("path")] = entries.at(idx).path;
        // 分支保留（不删）：工作树没了分支还在，用户仍可把它合并回去；
        // 真要删分支，Git 面板的分支列表里删更符合直觉。
        o[QStringLiteral("branch")] = entries.at(idx).branch;
        o[QStringLiteral("output")] = out2.trimmed();
        return o;
    });
}

// 根据文件扩展名推断 Monaco 语言 id（前端 diff 编辑器需要）
static QString languageForFile(const QString& filePath)
{
    static const QHash<QString, QString> map = {
        { QStringLiteral("cpp"), QStringLiteral("cpp") }, { QStringLiteral("cc"), QStringLiteral("cpp") },
        { QStringLiteral("cxx"), QStringLiteral("cpp") }, { QStringLiteral("h"), QStringLiteral("cpp") },
        { QStringLiteral("hpp"), QStringLiteral("cpp") }, { QStringLiteral("c"), QStringLiteral("c") },
        { QStringLiteral("cs"), QStringLiteral("csharp") }, { QStringLiteral("py"), QStringLiteral("python") },
        { QStringLiteral("js"), QStringLiteral("javascript") }, { QStringLiteral("jsx"), QStringLiteral("javascript") },
        { QStringLiteral("ts"), QStringLiteral("typescript") }, { QStringLiteral("tsx"), QStringLiteral("typescript") },
        { QStringLiteral("json"), QStringLiteral("json") }, { QStringLiteral("xml"), QStringLiteral("xml") },
        { QStringLiteral("html"), QStringLiteral("html") }, { QStringLiteral("css"), QStringLiteral("css") },
        { QStringLiteral("pro"), QStringLiteral("ini") }, { QStringLiteral("pri"), QStringLiteral("ini") },
        { QStringLiteral("ini"), QStringLiteral("ini") }, { QStringLiteral("md"), QStringLiteral("markdown") },
        { QStringLiteral("sh"), QStringLiteral("shell") }, { QStringLiteral("bat"), QStringLiteral("bat") },
        { QStringLiteral("java"), QStringLiteral("java") }, { QStringLiteral("go"), QStringLiteral("go") },
        { QStringLiteral("rs"), QStringLiteral("rust") }, { QStringLiteral("rb"), QStringLiteral("ruby") },
        { QStringLiteral("php"), QStringLiteral("php") }, { QStringLiteral("sql"), QStringLiteral("sql") },
        { QStringLiteral("yaml"), QStringLiteral("yaml") }, { QStringLiteral("yml"), QStringLiteral("yaml") },
        { QStringLiteral("txt"), QStringLiteral("plaintext") }
    };
    int dot = filePath.lastIndexOf(QLatin1Char('.'));
    if (dot < 0) return QStringLiteral("plaintext");
    return map.value(filePath.mid(dot + 1).toLower(), QStringLiteral("plaintext"));
}

QFuture<QJsonObject> GitManager::fileDiff(const QString& file) const
{
    QString workDir;
    {
        QMutexLocker lock(&m_gitMutex);
        m_lastError.clear();
        workDir = m_workDir;   // 快照：工作线程不再直接读 m_workDir
    }
    return dispatchAsync<QJsonObject>([this, file, workDir] {
        QString absPath = QDir(workDir).absoluteFilePath(file);
        QString fileName = QFileInfo(file).fileName();

        // 读取工作区当前内容（modified）
        QFile wf(absPath);
        if (!wf.open(QIODevice::ReadOnly)) {
            // 工作区文件可能已被删除（status 'D'）
            QString orig, oerr;
            // 删除场景：HEAD 版本作为 original，modified 为空
            if (runGit({ QStringLiteral("show"), QStringLiteral("HEAD:") + file }, orig, oerr) == 0) {
                int added = 0, removed = orig.count(QLatin1Char('\n'));
                return QJsonObject{
                    { QStringLiteral("original"), orig },
                    { QStringLiteral("modified"), QString() },
                    { QStringLiteral("added"), 0 },
                    { QStringLiteral("removed"), removed },
                    { QStringLiteral("fileName"), fileName },
                    { QStringLiteral("language"), languageForFile(file) }
                };
            }
            const QString errMsg = QStringLiteral("cannot read file: ") + file;
            setLastError(errMsg);
            return QJsonObject{ { QStringLiteral("error"), errMsg } };
        }
        QString modified = QString::fromUtf8(wf.readAll());
        wf.close();

        // 判断该文件是已暂存还是工作区改动（决定基准版本）
        // porcelain: X=暂存区状态，Y=工作区状态
        QString pOut, pErr;
        runGit({ QStringLiteral("status"), QStringLiteral("--porcelain=v1"), QStringLiteral("--"), file }, pOut, pErr);
        QString xy;
        for (const QString& ln : pOut.split(QLatin1Char('\n'))) {
            if (ln.length() >= 2 && !ln.startsWith(QLatin1Char('#'))) { xy = ln.left(2); break; }
        }
        bool staged = !xy.isEmpty() && xy.at(0) != QLatin1Char(' ') && xy.at(0) != QLatin1Char('?');
        bool untracked = xy == QStringLiteral("??");

        QString original;
        if (untracked) {
            // 未跟踪：没有基准版本，diff 视作新增整个文件
            original = QString();
        } else {
            // staged → 基准 = HEAD；unstaged → 基准 = 暂存区（index）版本
            QString ref = staged ? (QStringLiteral("HEAD:") + file) : (QStringLiteral(":") + file);
            QString oerr;
            if (runGit({ QStringLiteral("show"), ref }, original, oerr) != 0) {
                // 基准版本不存在（如新加入暂存但 HEAD 没有的文件）→ 当作新增
                original = QString();
            }
        }

        // 行数增减：用 numstat 相对基准
        int added = 0, removed = 0;
        {
            QString numOut, numErr;
            QStringList numArgs = { QStringLiteral("diff"), QStringLiteral("--numstat") };
            if (staged) numArgs << QStringLiteral("--cached") << QStringLiteral("--") << file;
            else if (!untracked) numArgs << QStringLiteral("--") << file;
            if (untracked) {
                added = modified.count(QLatin1Char('\n'));
            } else {
                runGit(numArgs, numOut, numErr);
                const QStringList parts = numOut.trimmed().split(QLatin1Char('\t'));
                if (parts.size() >= 2) {
                    bool aOk = false, dOk = false;
                    int a = parts.at(0) == QStringLiteral("-") ? 0 : parts.at(0).toInt(&aOk);
                    int d = parts.at(1) == QStringLiteral("-") ? 0 : parts.at(1).toInt(&dOk);
                    if (aOk) added = a;
                    if (dOk) removed = d;
                }
            }
        }

        return QJsonObject{
            { QStringLiteral("original"), original },
            { QStringLiteral("modified"), modified },
            { QStringLiteral("added"), added },
            { QStringLiteral("removed"), removed },
            { QStringLiteral("staged"), staged },
            { QStringLiteral("fileName"), fileName },
            { QStringLiteral("language"), languageForFile(file) }
        };
    });
}
