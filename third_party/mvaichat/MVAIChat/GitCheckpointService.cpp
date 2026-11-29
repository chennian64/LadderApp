#include "GitCheckpointService.h"

#include <QProcess>
#include <QProcessEnvironment>
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QDateTime>
#include <QHash>
#include <QMutex>
#include <QUuid>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QSet>
#include <QDebug>

namespace {

struct GitRun {
    int exitCode{-1};
    QByteArray out;
    QByteArray err;
    QString failure;                 // 起不来 / 超时
    bool ok() const { return exitCode == 0 && failure.isEmpty(); }
    QString errorText() const
    {
        if (!failure.isEmpty()) return failure;
        QString e = QString::fromUtf8(err).trimmed();
        if (e.isEmpty()) e = QString::fromUtf8(out).trimmed();
        return e.isEmpty() ? QStringLiteral("git exit %1").arg(exitCode) : e;
    }
};

/// git 输出的是文件系统原始字节（-z 路径不做 quoting）。UTF-8 解不出来时回退本机编码，
/// 否则中文路径会被解成替换字符，随后 hash-object / restore 全部落空。
QString decodePath(const QByteArray& raw)
{
    QString s = QString::fromUtf8(raw);
    if (s.toUtf8() != raw)
        s = QString::fromLocal8Bit(raw);
    return s;
}

GitRun runGit(const QString& cwd, const QStringList& args,
              const QProcessEnvironment& env, int timeoutMs,
              const QByteArray& stdinData = QByteArray())
{
    GitRun r;
    const QString exe = GitCheckpointService::gitExecutable();
    if (exe.isEmpty()) { r.failure = QStringLiteral("git not found in PATH"); return r; }

    QProcess p;
    p.setProgram(exe);
    p.setArguments(args);
    p.setWorkingDirectory(cwd);
    p.setProcessEnvironment(env);
    p.setProcessChannelMode(QProcess::SeparateChannels);
    p.start();
    if (!p.waitForStarted(15000)) {
        r.failure = QStringLiteral("git failed to start: %1").arg(p.errorString());
        return r;
    }
    if (!stdinData.isNull()) {
        p.write(stdinData);
        p.waitForBytesWritten(30000);
    }
    // 没有输入的调用也关掉：git 误读 stdin 时直接拿到 EOF，不会挂住
    p.closeWriteChannel();
    if (!p.waitForFinished(timeoutMs)) {
        r.failure = QStringLiteral("git timed out after %1 ms: git %2")
                        .arg(timeoutMs).arg(args.join(QLatin1Char(' ')));
        p.kill();
        p.waitForFinished(3000);
        return r;
    }
    r.out = p.readAllStandardOutput();
    r.err = p.readAllStandardError();
    r.exitCode = (p.exitStatus() == QProcess::NormalExit) ? p.exitCode() : -1;
    return r;
}

QProcessEnvironment baseEnv()
{
    QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
    // 路径按字面量处理：工程里真出现 '*' 时不该被当成通配符展开。
    env.insert(QStringLiteral("GIT_LITERAL_PATHSPECS"), QStringLiteral("1"));
    return env;
}

QProcessEnvironment checkpointEnv(const QString& indexPath)
{
    QProcessEnvironment env = baseEnv();
    env.insert(QStringLiteral("GIT_INDEX_FILE"), QDir::toNativeSeparators(indexPath));
    env.insert(QStringLiteral("GIT_AUTHOR_NAME"), QStringLiteral("MVision Checkpoint"));
    env.insert(QStringLiteral("GIT_AUTHOR_EMAIL"), QStringLiteral("checkpoint@mvision.local"));
    env.insert(QStringLiteral("GIT_COMMITTER_NAME"), QStringLiteral("MVision Checkpoint"));
    env.insert(QStringLiteral("GIT_COMMITTER_EMAIL"), QStringLiteral("checkpoint@mvision.local"));
    return env;
}

QString absOf(const QString& root, const QString& rel)
{
    return QDir::cleanPath(root + QLatin1Char('/') + rel);
}

/// 路径比较口径（Windows 大小写不敏感）：冲突集合与文件清单是两路来源，必须同口径
QString normPath(const QString& p)
{
    const QString c = QDir::cleanPath(p);
#ifdef Q_OS_WIN
    return c.toLower();
#else
    return c;
#endif
}

bool pathInside(const QString& root, const QString& abs)
{
    const QString r = normPath(root);
    const QString a = normPath(abs);
    return a == r || a.startsWith(r + QLatin1Char('/'));
}

/// resolveWorkspace 的结果缓存。解析一次要起 3 个 git 子进程（每次 150~450ms），而
/// ensureCheckpointUsable() 是每轮收尾在 GUI 线程上同步调的 —— 每个会话的 AIChatManager
/// 各探一次，所以每开一个新对话，第一轮结束时都会冻一下（实测 447ms，2026-11-02 栈：
/// runGit <- resolveWorkspace <- ensureCheckpointUsable <- checkpointTurnEnd <- handleStreamFinished）。
/// 只缓存成功结果：工程里后补 git init 的情况仍能重新探到。
/// 故意泄漏：后台线程在静态析构期仍可能调用，析构顺序不可控。
struct ResolveCache {
    QMutex mutex;
    QHash<QString, GitCheckpoint> map;
};

ResolveCache& resolveCache()
{
    static ResolveCache* c = new ResolveCache;
    return *c;
}

QString wsHash(const QString& workspacePath)
{
    QString norm = QDir::cleanPath(workspacePath);
#ifdef Q_OS_WIN
    norm = norm.toLower();
#endif
    return QString::fromLatin1(
        QCryptographicHash::hash(norm.toUtf8(), QCryptographicHash::Sha1).toHex().left(12));
}

QString sanitizeId(const QString& id)
{
    QString out;
    out.reserve(id.size());
    for (const QChar c : id) {
        if ((c >= QLatin1Char('a') && c <= QLatin1Char('z'))
            || (c >= QLatin1Char('A') && c <= QLatin1Char('Z'))
            || (c >= QLatin1Char('0') && c <= QLatin1Char('9'))
            || c == QLatin1Char('.') || c == QLatin1Char('_') || c == QLatin1Char('-'))
            out.append(c);
        else
            out.append(QLatin1Char('-'));
    }
    return out.isEmpty() ? QStringLiteral("ckpt") : out;
}

QString normalizeKind(const QByteArray& status)
{
    if (status.isEmpty()) return QStringLiteral("modified");
    switch (status.at(0)) {
    case 'A': return QStringLiteral("added");
    case 'D': return QStringLiteral("deleted");
    case 'R': return QStringLiteral("renamed");
    case 'C': return QStringLiteral("renamed");   // copy 按「新路径要恢复」处理
    default:  return QStringLiteral("modified");
    }
}

QVector<QByteArray> splitZ(const QByteArray& raw)
{
    QVector<QByteArray> parts;
    int start = 0;
    for (int i = 0; i < raw.size(); ++i) {
        if (raw.at(i) == '\0') {
            parts.append(raw.mid(start, i - start));
            start = i + 1;
        }
    }
    if (start < raw.size()) parts.append(raw.mid(start));
    return parts;
}

/// 解析 `git diff --name-status -z`
bool parseNameStatus(const QByteArray& raw, const QString& repoRoot,
                     QVector<GitCheckpointFile>* out)
{
    const QVector<QByteArray> t = splitZ(raw);
    for (int i = 0; i < t.size(); ) {
        const QByteArray status = t.at(i);
        if (status.isEmpty()) { ++i; continue; }
        GitCheckpointFile f;
        f.kind = normalizeKind(status);
        if (f.kind == QLatin1String("renamed")) {
            if (i + 2 >= t.size()) break;
            f.originalPath = absOf(repoRoot, decodePath(t.at(i + 1)));
            f.repoRelativePath = decodePath(t.at(i + 2));
            f.path = absOf(repoRoot, f.repoRelativePath);
            i += 3;
        } else {
            if (i + 1 >= t.size()) break;
            f.repoRelativePath = decodePath(t.at(i + 1));
            f.path = absOf(repoRoot, f.repoRelativePath);
            i += 2;
        }
        out->append(f);
    }
    return true;
}

/// 解析 `git diff --numstat -z`：`add\trem\tpath\0`，重命名时 path 为空、后接 old/new 两个 NUL 段
void applyNumstat(const QByteArray& raw, QVector<GitCheckpointFile>* files)
{
    QHash<QString, QPair<int, int>> byRepoPath;
    const QVector<QByteArray> t = splitZ(raw);
    for (int i = 0; i < t.size(); ++i) {
        const QList<QByteArray> f = t.at(i).split('\t');
        if (f.size() < 3) continue;
        const int added = (f.at(0) == "-") ? 0 : f.at(0).toInt();
        const int removed = (f.at(1) == "-") ? 0 : f.at(1).toInt();
        QByteArray pathField = f.at(2);
        if (!pathField.isEmpty()) {
            byRepoPath.insert(decodePath(pathField), qMakePair(added, removed));
            continue;
        }
        if (i + 2 < t.size()) {
            const QString oldRel = decodePath(t.at(i + 1));
            const QString newRel = decodePath(t.at(i + 2));
            byRepoPath.insert(newRel, qMakePair(added, removed));
            if (!oldRel.isEmpty()) byRepoPath.insert(oldRel, qMakePair(added, removed));
            i += 2;
        }
    }
    for (auto& f : *files) {
        const auto it = byRepoPath.constFind(f.repoRelativePath);
        if (it != byRepoPath.constEnd()) { f.added = it->first; f.removed = it->second; }
    }
}

/// 去掉文件；目录递归删（git 只会把文件列进来，目录分支是给异常情况兜底）
bool removeWorktreePath(const QString& absPath)
{
    QFileInfo fi(absPath);
    if (!fi.exists() && !fi.isSymLink()) return true;
    if (fi.isDir() && !fi.isSymLink()) return QDir(absPath).removeRecursively();
    return QFile::remove(absPath);
}

bool collectConflicts(const GitCheckpoint& from, const QStringList& repoPaths,
                      QVector<GitCheckpointConflict>* conflicts, QString* error);

} // namespace

// ────────────────────────── GitCheckpoint ──────────────────────────

QJsonObject GitCheckpoint::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("checkpointId")] = checkpointId;
    o[QStringLiteral("workspacePath")] = workspacePath;
    o[QStringLiteral("repoRoot")] = repoRoot;
    o[QStringLiteral("workspaceInRepoPath")] = workspaceInRepoPath;
    o[QStringLiteral("refName")] = refName;
    o[QStringLiteral("commitOid")] = commitOid;
    o[QStringLiteral("createdAt")] = double(createdAt);
    return o;
}

GitCheckpoint GitCheckpoint::fromJson(const QJsonObject& obj)
{
    GitCheckpoint c;
    c.checkpointId = obj.value(QStringLiteral("checkpointId")).toString();
    c.workspacePath = obj.value(QStringLiteral("workspacePath")).toString();
    c.repoRoot = obj.value(QStringLiteral("repoRoot")).toString();
    c.workspaceInRepoPath = obj.value(QStringLiteral("workspaceInRepoPath")).toString();
    c.refName = obj.value(QStringLiteral("refName")).toString();
    c.commitOid = obj.value(QStringLiteral("commitOid")).toString();
    c.createdAt = qint64(obj.value(QStringLiteral("createdAt")).toDouble());
    return c;
}

QJsonObject GitCheckpointFile::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("path")] = path;
    o[QStringLiteral("repoRelativePath")] = repoRelativePath;
    if (!originalPath.isEmpty()) o[QStringLiteral("originalPath")] = originalPath;
    o[QStringLiteral("kind")] = kind;
    o[QStringLiteral("added")] = added;
    o[QStringLiteral("removed")] = removed;
    return o;
}

QJsonObject GitCheckpointConflict::toJson() const
{
    QJsonObject o;
    o[QStringLiteral("path")] = path;
    o[QStringLiteral("reason")] = reason;
    return o;
}

// ────────────────────────── Service ──────────────────────────

QString GitCheckpointService::gitExecutable()
{
    static const QString exe = [] {
        const QString found = QStandardPaths::findExecutable(QStringLiteral("git"));
        return found.isEmpty() ? QString() : QDir::toNativeSeparators(found);
    }();
    return exe;
}

bool GitCheckpointService::gitAvailable()
{
    return !gitExecutable().isEmpty();
}

bool GitCheckpointService::resolveWorkspace(const QString& workspacePath, GitCheckpoint* info,
                                            QString* error)
{
    auto fail = [error](const QString& msg) {
        if (error) *error = msg;
        return false;
    };
    if (!gitAvailable()) return fail(QStringLiteral("git is not available"));
    if (workspacePath.isEmpty()) return fail(QStringLiteral("workspace path is empty"));

    QFileInfo ws(workspacePath);
    if (!ws.exists() || !ws.isDir())
        return fail(QStringLiteral("workspace is not a directory: %1").arg(workspacePath));

    const QString cacheKey = normPath(ws.absoluteFilePath());
    {
        QMutexLocker locker(&resolveCache().mutex);
        const auto it = resolveCache().map.constFind(cacheKey);
        if (it != resolveCache().map.constEnd()) {
            if (info) *info = it.value();
            return true;
        }
    }

    GitRun inside = runGit(workspacePath, {QStringLiteral("rev-parse"), QStringLiteral("--is-inside-work-tree")},
                           baseEnv(), 15000);
    if (!inside.ok() || inside.out.trimmed() != "true")
        return fail(QStringLiteral("workspace is not inside a git repository"));

    GitRun top = runGit(workspacePath, {QStringLiteral("rev-parse"), QStringLiteral("--show-toplevel")},
                        baseEnv(), 15000);
    if (!top.ok())
        return fail(QStringLiteral("git rev-parse --show-toplevel failed: %1").arg(top.errorText()));
    const QString repoRoot = QDir::cleanPath(decodePath(top.out.trimmed()));

    GitRun prefix = runGit(workspacePath, {QStringLiteral("rev-parse"), QStringLiteral("--show-prefix")},
                           baseEnv(), 15000);
    QString inRepo = prefix.ok() ? decodePath(prefix.out.trimmed()) : QString();
    while (inRepo.endsWith(QLatin1Char('/'))) inRepo.chop(1);
    if (inRepo.isEmpty()) inRepo = QStringLiteral(".");

    GitCheckpoint resolved;
    resolved.workspacePath = QDir::cleanPath(ws.absoluteFilePath());
    resolved.repoRoot = repoRoot;
    resolved.workspaceInRepoPath = inRepo;
    {
        QMutexLocker locker(&resolveCache().mutex);
        resolveCache().map.insert(cacheKey, resolved);
    }
    if (info) *info = resolved;
    return true;
}

bool GitCheckpointService::create(const QString& workspacePath, const QString& checkpointId,
                                  GitCheckpoint* out, QString* error)
{
    auto fail = [error](const QString& msg) {
        if (error) *error = msg;
        return false;
    };

    GitCheckpoint ws;
    if (!resolveWorkspace(workspacePath, &ws, error)) return false;

    const QString id = sanitizeId(checkpointId);
    const QString refName = QStringLiteral("refs/mvision/checkpoints/%1/%2")
                                .arg(wsHash(ws.workspacePath), id);

    // 独立 index：复制用户真实 index 可以省掉一次全量 read-tree，也让 add -A 只
    // 重新 stat 真正动过的文件（ZCode 同款做法）。拿不到就退回 read-tree HEAD。
    const QString tmpDir = QDir::tempPath() + QStringLiteral("/mvision-ckpt-")
                           + id + QLatin1Char('-')
                           + QUuid::createUuid().toString(QUuid::WithoutBraces).left(8);
    if (!QDir().mkpath(tmpDir))
        return fail(QStringLiteral("cannot create temp dir: %1").arg(tmpDir));
    const QString indexPath = tmpDir + QStringLiteral("/index");
    const QProcessEnvironment env = checkpointEnv(indexPath);

    auto cleanup = [&tmpDir] { QDir(tmpDir).removeRecursively(); };

    bool indexReady = false;
    {
        GitRun gp = runGit(ws.repoRoot,
                           {QStringLiteral("rev-parse"), QStringLiteral("--git-path"), QStringLiteral("index")},
                           baseEnv(), 15000);
        if (gp.ok()) {
            QString p = decodePath(gp.out.trimmed());
            if (!p.isEmpty()) {
                QString abs = QFileInfo(p).isAbsolute() ? QDir::cleanPath(p)
                                                        : absOf(ws.repoRoot, p);
                if (QFileInfo::exists(abs) && QFile::copy(abs, indexPath)) indexReady = true;
            }
        }
    }
    if (!indexReady) {
        GitRun rt = runGit(ws.repoRoot,
                           {QStringLiteral("read-tree"), QStringLiteral("HEAD")}, env, 30000);
        indexReady = rt.ok();          // unborn HEAD：留空 index，add -A 会自己建
    }

    GitRun add = runGit(ws.repoRoot,
                        {QStringLiteral("add"), QStringLiteral("-A"), QStringLiteral("--"),
                         ws.workspaceInRepoPath}, env, 180000);
    if (!add.ok()) { cleanup(); return fail(QStringLiteral("git add failed: %1").arg(add.errorText())); }

    GitRun wt = runGit(ws.repoRoot, {QStringLiteral("write-tree")}, env, 60000);
    if (!wt.ok()) { cleanup(); return fail(QStringLiteral("git write-tree failed: %1").arg(wt.errorText())); }
    const QString tree = QString::fromUtf8(wt.out.trimmed());

    GitRun ct = runGit(ws.repoRoot,
                       {QStringLiteral("commit-tree"), tree, QStringLiteral("-m"),
                        QStringLiteral("mvision checkpoint %1").arg(id)}, env, 60000);
    if (!ct.ok()) { cleanup(); return fail(QStringLiteral("git commit-tree failed: %1").arg(ct.errorText())); }
    const QString commit = QString::fromUtf8(ct.out.trimmed());

    GitRun ur = runGit(ws.repoRoot,
                       {QStringLiteral("update-ref"), refName, commit}, baseEnv(), 30000);
    if (!ur.ok()) { cleanup(); return fail(QStringLiteral("git update-ref failed: %1").arg(ur.errorText())); }

    cleanup();

    if (out) {
        *out = ws;
        out->checkpointId = checkpointId;
        out->refName = refName;
        out->commitOid = commit;
        out->createdAt = qint64(QDateTime::currentMSecsSinceEpoch());
    }
    return true;
}

bool GitCheckpointService::diff(const GitCheckpoint& from, const GitCheckpoint& to,
                                QVector<GitCheckpointFile>* files, QString* error)
{
    auto fail = [error](const QString& msg) {
        if (error) *error = msg;
        return false;
    };
    if (!from.isValid() || !to.isValid())
        return fail(QStringLiteral("checkpoint is not valid"));
    if (from.repoRoot.compare(to.repoRoot, Qt::CaseInsensitive) != 0)
        return fail(QStringLiteral("checkpoints belong to different repositories"));

    const QString pathspec = to.workspaceInRepoPath.isEmpty() ? QStringLiteral(".")
                                                              : to.workspaceInRepoPath;
    GitRun ns = runGit(to.repoRoot,
                       {QStringLiteral("diff"), QStringLiteral("--name-status"),
                        QStringLiteral("--find-renames"), QStringLiteral("-z"),
                        from.commitOid, to.commitOid, QStringLiteral("--"), pathspec},
                       baseEnv(), 120000);
    if (!ns.ok()) return fail(QStringLiteral("git diff --name-status failed: %1").arg(ns.errorText()));

    QVector<GitCheckpointFile> parsed;
    parseNameStatus(ns.out, to.repoRoot, &parsed);

    GitRun num = runGit(to.repoRoot,
                        {QStringLiteral("diff"), QStringLiteral("--numstat"),
                         QStringLiteral("--find-renames"), QStringLiteral("-z"),
                         from.commitOid, to.commitOid, QStringLiteral("--"), pathspec},
                        baseEnv(), 120000);
    if (num.ok()) applyNumstat(num.out, &parsed);

    if (files) *files = parsed;
    return true;
}

bool GitCheckpointService::probeConflicts(const GitCheckpoint& from,
                                          const QVector<GitCheckpointFile>& files,
                                          QVector<GitCheckpointConflict>* conflicts,
                                          QString* error)
{
    QStringList repoPaths;
    QSet<QString> seen;
    for (const auto& f : files) {
        if (!f.repoRelativePath.isEmpty() && !seen.contains(f.repoRelativePath)) {
            seen.insert(f.repoRelativePath);
            repoPaths.append(f.repoRelativePath);
        }
        if (!f.originalPath.isEmpty()) {
            QString rel = QDir(from.repoRoot).relativeFilePath(f.originalPath);
            if (!rel.isEmpty() && !seen.contains(rel)) { seen.insert(rel); repoPaths.append(rel); }
        }
    }
    return collectConflicts(from, repoPaths, conflicts, error);
}

bool GitCheckpointService::restore(const GitCheckpoint& from, const GitCheckpoint& to, bool force,
                                   QStringList* restoredPaths,
                                   QVector<GitCheckpointConflict>* conflicts, QString* error)
{
    auto fail = [error](const QString& msg) {
        if (error) *error = msg;
        return false;
    };
    if (!from.isValid() || !to.isValid())
        return fail(QStringLiteral("checkpoint is not valid"));
    if (from.repoRoot.compare(to.repoRoot, Qt::CaseInsensitive) != 0)
        return fail(QStringLiteral("checkpoints belong to different repositories"));

    QVector<GitCheckpointFile> files;
    if (!diff(from, to, &files, error)) return false;

    QVector<GitCheckpointConflict> found;
    if (!probeConflicts(from, files, &found, error)) return false;

    if (conflicts) *conflicts = found;

    // force=false：任一文件不安全就整批不动（对齐 ZCode `canApply` 硬闸）。跳过冲突项
    // 继续恢复其余文件会留下「一半退了一半没退」的工作区；冲突已经在预览里单列，
    // 主按钮在这种情况下由前端禁用，要走只能显式点「连冲突一起恢复」（force=true）。
    if (!force && !found.isEmpty())
        return fail(QStringLiteral("%1 file(s) have conflicts; nothing was restored")
                        .arg(found.size()));
    const QVector<GitCheckpointFile>& work = files;

    // 补偿日志（对齐 ZCode file-rewind 的 journal）：批量 git restore 在 Windows 上
    // 可能因为某个文件被占用而中途失败，留下半回退工作区。与 from 逐字节相同的路径
    // 直接 `git restore --source=from` 就能还原；只有冲突项（force=true 才会写）与
    // from 不同，必须把写前内容备份在内存里。
    struct ConflictBackup {
        QString path;
        QByteArray content;
        bool existed{false};
        bool isDir{false};   // 目录占位（unexpected-file-in-worktree）：内容没法备份
    };
    QVector<ConflictBackup> conflictBackup;
    if (force) {
        for (const auto& c : found) {
            ConflictBackup b;
            b.path = c.path;
            const QFileInfo fi(c.path);
            b.isDir = fi.isDir() && !fi.isSymLink();
            QFile f(c.path);
            if (!b.isDir && fi.exists() && f.open(QIODevice::ReadOnly)) {
                b.existed = true;
                b.content = f.readAll();
            }
            conflictBackup.append(b);
        }
    }

    // 把本次打算动的路径整体还原到操作前（冲突项用备份，其余用 from）：
    // 「要么全退，要么不动」。返回 false 表示补偿本身没做干净（例如文件仍被占用）。
    auto compensate = [&]() -> bool {
        bool clean = true;
        for (int i = conflictBackup.size() - 1; i >= 0; --i) {
            const ConflictBackup& b = conflictBackup.at(i);
            if (!b.existed) {
                // 写前不存在（missing-in-worktree）：删掉我们刚恢复出来的那个文件
                if (b.isDir) { clean = false; continue; }   // 原来是目录，删不得
                if (!removeWorktreePath(b.path)) clean = false;
                continue;
            }
            QDir().mkpath(QFileInfo(b.path).absolutePath());
            QFile f(b.path);
            if (!f.open(QIODevice::WriteOnly | QIODevice::Truncate)
                || f.write(b.content) != b.content.size())
                clean = false;
        }
        QSet<QString> handled;
        for (const auto& b : conflictBackup) handled.insert(normPath(b.path));

        QStringList back;
        for (const auto& f : work) {
            if (handled.contains(normPath(f.path))) continue;
            if (f.kind == QLatin1String("added") || f.kind == QLatin1String("renamed")) {
                if (!removeWorktreePath(f.path)) clean = false;
            } else if (!f.repoRelativePath.isEmpty()) {
                back.append(f.repoRelativePath);
            }
            if (f.kind == QLatin1String("renamed") && !f.originalPath.isEmpty()) {
                const QString rel = QDir(to.repoRoot).relativeFilePath(f.originalPath);
                if (!rel.isEmpty() && !rel.startsWith(QLatin1String(".."))) back.append(rel);
            }
        }
        for (int i = 0; i < back.size(); i += 200) {
            QStringList args{QStringLiteral("restore"),
                             QStringLiteral("--source=%1").arg(from.commitOid),
                             QStringLiteral("--worktree"), QStringLiteral("--")};
            args += back.mid(i, 200);
            if (!runGit(to.repoRoot, args, baseEnv(), 180000).ok()) clean = false;
        }
        return clean;
    };

    auto failWithCompensation = [&](const QString& msg) {
        return fail(compensate()
                        ? msg
                        : msg + QStringLiteral("; compensation was incomplete — workspace may be "
                                               "partially rewound"));
    };

    // 1) 非删除项整份恢复成 to 的内容（重命名的 to 侧新路径也在这里）
    QStringList restorePaths;
    for (const auto& f : work)
        if (f.kind != QLatin1String("deleted") && !f.repoRelativePath.isEmpty())
            restorePaths.append(f.repoRelativePath);

    if (!restorePaths.isEmpty()) {
        // 命令行长度保护：一次 200 个路径分批
        for (int i = 0; i < restorePaths.size(); i += 200) {
            const QStringList batch = restorePaths.mid(i, 200);
            QStringList args{QStringLiteral("restore"),
                             QStringLiteral("--source=%1").arg(to.commitOid),
                             QStringLiteral("--worktree"), QStringLiteral("--")};
            args += batch;
            GitRun r = runGit(to.repoRoot, args, baseEnv(), 180000);
            if (!r.ok())
                return failWithCompensation(QStringLiteral("git restore failed: %1 (paths: %2)")
                                                .arg(r.errorText(), batch.join(QLatin1Char(','))));
        }
    }

    // 2) to 里不存在的路径（deleted / 重命名的旧名）从工作区移除
    QStringList removals;
    for (const auto& f : work) {
        if (f.kind == QLatin1String("deleted")) removals.append(f.path);
        else if (f.kind == QLatin1String("renamed") && !f.originalPath.isEmpty())
            removals.append(f.originalPath);
    }
    for (const QString& p : removals) {
        if (!removeWorktreePath(p))
            qWarning() << "[GitCheckpoint] 删除失败:" << p;
    }

    // 3) 复验：恢复后工作区必须和 to 完全一致，否则视为失败（ZCode 同款）
    QStringList verifyPaths;
    QSet<QString> seen;
    for (const auto& f : work) {
        if (!f.repoRelativePath.isEmpty() && !seen.contains(f.repoRelativePath)) {
            seen.insert(f.repoRelativePath);
            verifyPaths.append(f.repoRelativePath);
        }
        if (!f.originalPath.isEmpty()) {
            const QString rel = QDir(to.repoRoot).relativeFilePath(f.originalPath);
            if (!rel.isEmpty() && !seen.contains(rel)) { seen.insert(rel); verifyPaths.append(rel); }
        }
    }
    QVector<GitCheckpointConflict> after;
    if (!collectConflicts(to, verifyPaths, &after, error)) {
        compensate();
        return false;
    }
    if (!after.isEmpty()) {
        if (conflicts) *conflicts = after;
        return failWithCompensation(QStringLiteral("checkpoint restore verification failed (%1 file(s))")
                                        .arg(after.size()));
    }

    if (restoredPaths) {
        restoredPaths->clear();
        for (const auto& f : work) restoredPaths->append(f.path);
    }
    return true;
}

bool GitCheckpointService::removeRef(const GitCheckpoint& ckpt, QString* error)
{
    if (!ckpt.isValid() || ckpt.refName.isEmpty()) {
        if (error) *error = QStringLiteral("checkpoint has no ref");
        return false;
    }
    GitRun r = runGit(ckpt.repoRoot,
                      {QStringLiteral("update-ref"), QStringLiteral("-d"), ckpt.refName},
                      baseEnv(), 30000);
    // 已经不在了也算成功（幂等）
    if (!r.ok() && r.exitCode != 0) {
        if (error) *error = r.errorText();
        return false;
    }
    return true;
}

QStringList GitCheckpointService::ignoredPaths(const GitCheckpoint& ckpt,
                                               const QStringList& absPaths, QString* error)
{
    if (error) error->clear();
    if (!ckpt.isValid() || absPaths.isEmpty()) return {};

    // 仓库内的路径交给 check-ignore；仓库外的**直接算不可恢复** —— 它们同样不在任何
    // 快照里，且把仓库外路径喂给 check-ignore 会让整条命令失败。
    QStringList out;
    QByteArray input;
    for (const QString& p : absPaths) {
        if (!pathInside(ckpt.repoRoot, p)) {
            out.append(p);
            continue;
        }
        input += p.toUtf8();
        input += '\0';
    }
    if (input.isEmpty()) return out;

    GitRun r = runGit(ckpt.repoRoot,
                      {QStringLiteral("check-ignore"), QStringLiteral("-z"), QStringLiteral("--stdin")},
                      baseEnv(), 60000, input);
    if (!r.failure.isEmpty()) {
        if (error) *error = r.failure;
        return out;
    }
    // 一条都没命中时 git 返回 1：这是正常结果，不是错误
    if (r.exitCode != 0 && r.exitCode != 1) {
        if (error) *error = r.errorText();
        return out;
    }

    for (const QByteArray& part : splitZ(r.out)) {
        if (part.isEmpty()) continue;
        out.append(decodePath(part));
    }
    return out;
}

int GitCheckpointService::pruneRefs(const QString& workspacePath, const QSet<QString>& liveRefNames,
                                    int minAgeSeconds, QString* error)
{
    if (error) error->clear();
    GitCheckpoint ws;
    if (!resolveWorkspace(workspacePath, &ws, error)) return -1;

    const QString prefix =
        QStringLiteral("refs/mvision/checkpoints/%1/").arg(wsHash(ws.workspacePath));
    GitRun r = runGit(ws.repoRoot,
                      {QStringLiteral("for-each-ref"),
                       QStringLiteral("--format=%(refname)%09%(committerdate:unix)"), prefix},
                      baseEnv(), 60000);
    if (!r.ok()) {
        if (error) *error = QStringLiteral("git for-each-ref failed: %1").arg(r.errorText());
        return -1;
    }

    const qint64 cutoff = QDateTime::currentSecsSinceEpoch() - qMax(0, minAgeSeconds);
    int removed = 0;
    for (const QByteArray& line : r.out.split('\n')) {
        const QByteArray trimmed = line.trimmed();
        if (trimmed.isEmpty()) continue;
        const int tab = trimmed.indexOf('\t');
        const QString refName = decodePath(tab < 0 ? trimmed : trimmed.left(tab));
        bool okTs = false;
        const qint64 ts = (tab < 0) ? 0 : trimmed.mid(tab + 1).toLongLong(&okTs);
        // 读不出时间就当新快照：宁可留着，也不能误删正在用的快照
        if (!okTs || ts <= 0) continue;
        if (ts > cutoff) continue;
        if (liveRefNames.contains(refName)) continue;

        GitRun d = runGit(ws.repoRoot,
                          {QStringLiteral("update-ref"), QStringLiteral("-d"), refName},
                          baseEnv(), 30000);
        if (d.ok() || d.exitCode == 0) ++removed;
    }
    return removed;
}

namespace {

bool collectConflicts(const GitCheckpoint& from, const QStringList& repoPaths,
                       QVector<GitCheckpointConflict>* conflicts, QString* error)
{
    if (conflicts) conflicts->clear();
    if (repoPaths.isEmpty()) return true;

    QHash<QString, QString> treeObjects;   // repoPath → blob oid
    QHash<QString, QString> treeModes;
    for (int i = 0; i < repoPaths.size(); i += 200) {
        const QStringList batch = repoPaths.mid(i, 200);
        QStringList args{QStringLiteral("ls-tree"), QStringLiteral("-r"), QStringLiteral("-z"),
                         from.commitOid, QStringLiteral("--")};
        args += batch;
        GitRun r = runGit(from.repoRoot, args, baseEnv(), 60000);
        if (!r.ok()) {
            if (error) *error = QStringLiteral("git ls-tree failed: %1").arg(r.errorText());
            return false;
        }
        const QVector<QByteArray> entries = splitZ(r.out);
        for (const QByteArray& e : entries) {
            const int tab = e.indexOf('\t');
            if (tab < 0) continue;
            const QList<QByteArray> meta = e.left(tab).split(' ');
            if (meta.size() < 3) continue;
            const QString rel = decodePath(e.mid(tab + 1));
            treeModes.insert(rel, QString::fromLatin1(meta.at(0)));
            treeObjects.insert(rel, QString::fromLatin1(meta.at(2)));
        }
    }

    QVector<GitCheckpointConflict> out;
    // 第一遍只做「不依赖内容」的判定，把要比对内容的路径攒起来 ——
    // hash-object 走 --stdin-paths 批量跑：原来每个文件起一个 git 进程，
    // preview + restore 内部探测 + 事后复验一共三遍，几百个文件就是几分钟。
    QStringList hashRels;
    QStringList hashAbs;
    for (const QString& rel : repoPaths) {
        const QString abs = absOf(from.repoRoot, rel);
        const QFileInfo fi(abs);
        const bool inTree = treeObjects.contains(rel);

        if (!inTree) {
            // 快照里没有：工作区也不该有；还在就是「多出来的文件」
            if (!fi.exists() && !fi.isSymLink()) continue;
            out.append({abs, QStringLiteral("unexpected-file-in-worktree")});
            continue;
        }
        if (!fi.exists() && !fi.isSymLink()) {
            out.append({abs, QStringLiteral("missing-in-worktree")});
            continue;
        }
        const bool expectSymlink = treeModes.value(rel) == QLatin1String("120000");
        if (fi.isDir() || (expectSymlink && !fi.isSymLink())) {
            out.append({abs, QStringLiteral("type-mismatch")});
            continue;
        }
        hashRels.append(rel);
        hashAbs.append(abs);
    }

    // 第二遍：批量取工作区侧的 blob oid。用「过 filter」的 hash 而不是 ZCode 的
    // --no-filters：Windows 默认 core.autocrlf=true 时，add 存进 tree 的是 LF 规范化后
    // 的 blob，而 --no-filters 算的是工作区原始 CRLF 字节 —— 两者对不上会把**每个**文本
    // 文件都判成 content-mismatch，回退直接不可用。--stdin-paths 与位置参数同口径（同样
    // 按路径查 .gitattributes），已实测一致。
    for (int i = 0; i < hashRels.size(); i += 200) {
        const QStringList batchRel = hashRels.mid(i, 200);
        const QStringList batchAbs = hashAbs.mid(i, 200);
        QByteArray input;
        for (const QString& abs : batchAbs) {
            input += abs.toUtf8();
            input += '\n';
        }
        GitRun h = runGit(from.repoRoot,
                          {QStringLiteral("hash-object"), QStringLiteral("--stdin-paths")},
                          baseEnv(), 120000, input);
        if (!h.ok()) {
            if (error) *error = QStringLiteral("git hash-object failed: %1").arg(h.errorText());
            return false;
        }
        const QList<QByteArray> lines = h.out.split('\n');
        for (int k = 0; k < batchRel.size(); ++k) {
            const QByteArray oid = (k < lines.size()) ? lines.at(k).trimmed() : QByteArray();
            if (oid.isEmpty()) continue;            // 期间被删：不当冲突（restore 会重建它）
            if (QString::fromLatin1(oid) != treeObjects.value(batchRel.at(k)))
                out.append({batchAbs.at(k), QStringLiteral("content-mismatch")});
        }
    }

    if (conflicts) *conflicts = out;
    return true;
}

} // namespace
