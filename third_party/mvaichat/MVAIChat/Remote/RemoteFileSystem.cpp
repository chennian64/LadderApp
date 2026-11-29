#include "RemoteFileSystem.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QJsonArray>
#include <QJsonObject>
#include <QThread>
#include <atomic>

namespace {

// 违反"不得从 GUI 线程调用"只警告一次：真出错时日志里有一条足够定位，
// 每次调用都刷一遍会把日志刷爆（工具一轮就有几十次文件访问）。
std::atomic_bool g_guiThreadWarned;

QString parentOf(const QString& absPath)
{
    return absPath.section(QLatin1Char('/'), 0, -2);
}

// 远端 sh -c 的单引号转义。cwd 可能来自模型给的工程目录，不能裸拼进命令。
QString shQuote(const QString& in)
{
    QString out = in;
    out.replace(QStringLiteral("'"), QStringLiteral("'\\''"));
    return QStringLiteral("'") + out + QStringLiteral("'");
}

QString errText(const SshError& e, const QString& fallback)
{
    return e.message.isEmpty() ? fallback : e.message;
}

}  // namespace

RemoteFileSystem::RemoteFileSystem(const QSharedPointer<SshClient>& fs,
                                   const QSharedPointer<SshClient>& cmd)
    : _fs(fs), _cmd(cmd)
{
}

QString RemoteFileSystem::endpointId() const
{
    const SshClient* c = _fs ? _fs.data() : _cmd.data();
    return c ? QStringLiteral("ssh://%1").arg(c->endpointKey()) : QStringLiteral("ssh://unbound");
}

bool RemoteFileSystem::isAvailable() const
{
    // 只反映"此刻有没有活着的连接"，不负责把它连上（那是 ready() 的事）。
    // 供 UI 显示状态用；工具路径不做这道闸，否则会挡掉本可自愈的重连。
    return (_fs && _fs->isConnected()) || (_cmd && _cmd->isConnected());
}

bool RemoteFileSystem::reconnect(SshClient* client, QString* err) const
{
    if (!client) {
        if (err) *err = QStringLiteral("远程会话已释放");
        return false;
    }
    if (client->isConnected())
        return true;
    // 阻塞发生在**这条**工作线程上（SshClient 内部另有它自己的线程跑 libssh2）。
    const SshConnectResult r = client->connectTo().result();
    if (r.error) {
        // HostKeyUnknown / HostKeyMismatch 一律原样上报，绝不代用户记指纹。
        if (err) *err = errText(r.error, QStringLiteral("连接 %1 失败").arg(client->endpointKey()));
        return false;
    }
    return true;
}

bool RemoteFileSystem::ready(SshClient* client, QString* err) const
{
    if (QCoreApplication::instance()
        && QThread::currentThread() == QCoreApplication::instance()->thread()) {
        if (!g_guiThreadWarned.exchange(true)) {
            qWarning("RemoteFileSystem::%s 被 GUI 线程调用：远端 I/O 会冻结界面，"
                     "调用方应走 AsyncWorkerThread。", __func__);
        }
        if (err) *err = QStringLiteral("内部错误：远程文件操作不能在主线程执行");
        return false;
    }
    return reconnect(client, err);
}

bool RemoteFileSystem::ensureParentDirs(const QString& absFile, QString* error) const
{
    // 缓存键统一走 cleanPath：mkPath/remove/rename 侧都是 cleanPath 口径，
    // 这里若用原始串，带 "./"、双斜杠或尾部分隔符的路径会各存一份，失效时
    // 也清不到对应条目。（必须先判空再 cleanPath：cleanPath("") 会变成 "."。）
    const QString rawParent = parentOf(absFile);
    if (rawParent.isEmpty() || rawParent == QLatin1String("/"))
        return true;
    const QString parent = QDir::cleanPath(rawParent);
    {
        QMutexLocker lock(&_knownDirsMutex);
        if (_knownDirs.contains(parent))
            return true;
    }
    QString err;
    if (!ready(_fs.data(), &err)) {
        if (error) *error = err;
        return false;
    }
    const SshOpResult r = _fs->makeDirectory(parent, true).result();
    if (!r.ok) {
        if (error) *error = errText(r.error, QStringLiteral("创建目录 %1 失败").arg(parent));
        return false;
    }
    QMutexLocker lock(&_knownDirsMutex);
    _knownDirs.insert(parent);
    return true;
}

RemoteFileInfo RemoteFileSystem::stat(const QString& absPath) const
{
    RemoteFileInfo out;
    QString err;
    if (!ready(_fs.data(), &err)) {
        out.error = err;
        return out;
    }
    // lstat：与 listDir 同一套口径。跟着链接走的话，"proj/link-to-etc" 会被报成
    // 一个目录，前端就能把它当工程内子树展开、下面的 remove 也会当目录递归删 ——
    // 链接指向哪里就删到哪里。需要解析目标用 realPath()。
    const SshStatResult r = _fs->stat(absPath, false).result();
    if (r.error) {
        // "不存在"不是故障：上层用 exists() 分支，报成错误会把正常流程染成红字。
        if (r.error.kind != SshError::Kind::NotFound)
            out.error = errText(r.error, QStringLiteral("无法访问 %1").arg(absPath));
        return out;
    }
    const QJsonObject o = r.info;
    out.exists = true;
    out.isDir = o.value(QStringLiteral("isDir")).toBool();
    out.isSymLink = o.value(QStringLiteral("isSymlink")).toBool();
    out.size = qint64(o.value(QStringLiteral("size")).toDouble(-1.0));
    out.mtimeSecs = qint64(o.value(QStringLiteral("mtimeEpoch")).toDouble(-1.0));
    return out;
}

bool RemoteFileSystem::read(const QString& absPath, qint64 maxBytes,
                            QByteArray* data, bool* truncated, QString* error) const
{
    if (data) data->clear();
    if (truncated) *truncated = false;
    QString err;
    if (!ready(_fs.data(), &err)) {
        if (error) *error = err;
        return false;
    }
    const SshReadResult r = _fs->readFile(absPath, maxBytes).result();
    if (r.error) {
        if (error) *error = errText(r.error, QStringLiteral("读取 %1 失败").arg(absPath));
        return false;
    }
    if (data) *data = r.data;
    if (truncated) *truncated = r.truncated;
    return true;
}

bool RemoteFileSystem::write(const QString& absPath, const QByteArray& data, QString* error) const
{
    if (!ensureParentDirs(absPath, error))
        return false;
    QString err;
    if (!ready(_fs.data(), &err)) {
        if (error) *error = err;
        return false;
    }
    const SshOpResult r = _fs->writeFile(absPath, data, false).result();
    if (!r.ok) {
        // 父目录可能在对端被人删掉，缓存要作废，否则下一次写还是失败。
        {
            QMutexLocker lock(&_knownDirsMutex);
            _knownDirs.remove(QDir::cleanPath(parentOf(absPath)));
        }
        if (error) *error = errText(r.error, QStringLiteral("写入 %1 失败").arg(absPath));
        return false;
    }
    return true;
}

bool RemoteFileSystem::mkPath(const QString& absDir, QString* error) const
{
    {
        QMutexLocker lock(&_knownDirsMutex);
        if (_knownDirs.contains(QDir::cleanPath(absDir)))
            return true;
    }
    QString err;
    if (!ready(_fs.data(), &err)) {
        if (error) *error = err;
        return false;
    }
    const SshOpResult r = _fs->makeDirectory(absDir, true).result();
    if (!r.ok) {
        if (error) *error = errText(r.error, QStringLiteral("创建目录 %1 失败").arg(absDir));
        return false;
    }
    QMutexLocker lock(&_knownDirsMutex);
    _knownDirs.insert(QDir::cleanPath(absDir));
    return true;
}

bool RemoteFileSystem::remove(const QString& absPath, bool recursive, QString* error) const
{
    QString err;
    if (!ready(_fs.data(), &err)) {
        if (error) *error = err;
        return false;
    }
    // SFTP 删文件和删空目录是两个调用，必须先知道类型。
    // 这里也必须用 lstat：跟着链接 stat 的话，指向目录的符号链接会被认成目录，
    // recursive=true 就顺着链接把对端链接目标里的文件全删了 —— 越出工程目录。
    // lstat 下链接本身 permissions 是 LNK，isDir=false，delete 只摘掉链接。
    const SshStatResult st = _fs->stat(absPath, false).result();
    if (st.error) {
        // 只有 NotFound 才是"文件不存在"；断网/权限/协议错误必须透传真实原因，
        // 否则用户在"删除一个因掉线访问不到的文件"时只会看到误导性的"不存在"。
        if (st.error.kind == SshError::Kind::NotFound) {
            if (error) *error = QStringLiteral("文件不存在: %1").arg(absPath);
        } else {
            if (error) *error = errText(st.error,
                                        QStringLiteral("无法访问 %1").arg(absPath));
        }
        return false;
    }
    const bool isDir = st.info.value(QStringLiteral("isDir")).toBool();
    const bool isSymlink = st.info.value(QStringLiteral("isSymlink")).toBool();
    const SshOpResult r = _fs->removePath(absPath, isDir, isDir && recursive, isSymlink).result();
    if (!r.ok) {
        if (error) *error = errText(r.error, QStringLiteral("删除 %1 失败").arg(absPath));
        return false;
    }
    {
        QMutexLocker lock(&_knownDirsMutex);
        _knownDirs.remove(QDir::cleanPath(absPath));
        if (isDir) {
            const QString prefix = QDir::cleanPath(absPath) + QLatin1Char('/');
            for (auto it = _knownDirs.begin(); it != _knownDirs.end();)
                it = (it->startsWith(prefix)) ? _knownDirs.erase(it) : std::next(it);
        }
    }
    return true;
}

bool RemoteFileSystem::rename(const QString& absFrom, const QString& absTo, QString* error) const
{
    QString err;
    if (!ready(_fs.data(), &err)) {
        if (error) *error = err;
        return false;
    }
    const SshOpResult r = _fs->movePath(absFrom, absTo).result();
    if (!r.ok) {
        if (error) *error = errText(r.error, QStringLiteral("移动 %1 到 %2 失败").arg(absFrom, absTo));
        return false;
    }
    QMutexLocker lock(&_knownDirsMutex);
    _knownDirs.remove(QDir::cleanPath(absFrom));
    return true;
}

bool RemoteFileSystem::listDir(const QString& absDir, QVector<RemoteDirEntry>* entries, QString* error) const
{
    if (entries) entries->clear();
    QString err;
    if (!ready(_fs.data(), &err)) {
        if (error) *error = err;
        return false;
    }
    const SshListResult r = _fs->listDir(absDir).result();
    if (r.error) {
        if (error) *error = errText(r.error, QStringLiteral("无法列出目录 %1").arg(absDir));
        return false;
    }
    QVector<RemoteDirEntry> out;
    out.reserve(r.entries.size());
    for (const QJsonValue& v : r.entries) {
        const QJsonObject e = v.toObject();
        RemoteDirEntry de;
        de.name = e.value(QStringLiteral("name")).toString();
        de.path = e.value(QStringLiteral("path")).toString();
        de.isDir = e.value(QStringLiteral("isDir")).toBool();
        de.isSymLink = e.value(QStringLiteral("isSymlink")).toBool();
        de.size = qint64(e.value(QStringLiteral("size")).toDouble(0.0));
        de.mtimeSecs = qint64(e.value(QStringLiteral("mtimeEpoch")).toDouble(0.0));
        out.append(de);
    }
    if (entries) *entries = out;
    return true;
}

RemoteExecOutput RemoteFileSystem::exec(const QString& command, const QString& cwd, int timeoutMs) const
{
    RemoteExecOutput out;
    QString err;
    if (!ready(_cmd.data(), &err)) {
        out.error = err;
        return out;
    }
    // cwd 靠 `cd <dir> && ` 实现：exec 通道没有 setpgid/chdir 的第二参数，
    // 而 cd 失败会让整条命令不执行（退出码非 0），正是想要的语义。
    const QString full = cwd.isEmpty()
        ? command
        : QStringLiteral("cd %1 && ").arg(shQuote(cwd)) + command;
    const SshExecResult r = _cmd->execute(full, QByteArray(), timeoutMs).result();
    out.exitCode = r.exitCode;
    out.stdOut = r.stdoutData;
    out.stdErr = r.stderrData;
    out.timedOut = r.timedOut;
    out.transportOk = !r.error && !r.timedOut;
    if (r.error)
        out.error = errText(r.error, QStringLiteral("远端命令执行失败"));
    else if (r.timedOut)
        out.error = QStringLiteral("远端命令超时（%1 ms）").arg(timeoutMs);
    return out;
}
