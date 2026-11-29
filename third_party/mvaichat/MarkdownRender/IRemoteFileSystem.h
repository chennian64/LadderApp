#ifndef IREMOTEFILESYSTEM_H
#define IREMOTEFILESYSTEM_H

#include <QString>
#include <QByteArray>
#include <QVector>

// ──────────────────────────────────────────────────────────────────────
//  远端工程后端的抽象接口
//
//  为什么接口放在 MarkdownRender、实现放在 MVAIChat：
//  链接方向是 MVAIChat → MarkdownRender，FileToolEngine（MarkdownRender）不
//  能反过来依赖 SSH 封装。这里只声明纯虚接口和 POD，MarkdownRender 因此不需要
//  引入 libssh2 依赖；MVAIChat 侧的 RemoteFileSystem 由 SshClient 实现本接口，
//  在切换工程时注入。
//
//  路径约定：一律是**远端绝对路径**、'/' 分隔（如 /home/dev/app/src/main.cpp）。
//  不做本地规范化——QFileInfo/QDir 的 canonicalFilePath 会把 /home/... 当相对
//  路径拼上本地 cwd，得到一个指向本地不存在位置的垃圾。FileToolEngine 里对应
//  的分支见 normalizePath()。
//
//  线程约定：下列方法都可能从 QtConcurrent 工作线程调用，实现内部允许阻塞；
//  **不得从 GUI 线程调用**（实现里带守卫，违反时打警告，见 RemoteFileSystem.cpp）。
//  这是"打开 SSH 不卡 GUI"这条硬约束的落点：GUI 线程只做派发与回收。
//
//  错误约定：返回 false 时把人类可读原因写进 error，让上层沿用现有的
//  errorOut 通道；不要抛异常（调用方在 QtConcurrent 里，异常会穿透线程池）。
// ──────────────────────────────────────────────────────────────────────

struct RemoteFileInfo
{
    bool exists = false;
    bool isDir = false;
    bool isSymLink = false;
    qint64 size = -1;        // -1 = 服务端未给出
    qint64 mtimeSecs = -1;   // Unix 秒
    QString error;           // 非空 = stat 失败（与"不存在"区分：前者要报给用户）
};

struct RemoteDirEntry
{
    QString name;
    QString path;            // 远端绝对路径
    bool isDir = false;
    bool isSymLink = false;
    qint64 size = 0;
    qint64 mtimeSecs = 0;
};

// 远端命令执行结果。注意 exitCode 与 transportOk 是两回事：
// `git status` 在空仓库退出码 128 但完全正常，把它当失败会让远程工程一打开就报错。
struct RemoteExecOutput
{
    bool transportOk = false;   // 命令送达并跑完了（不代表退出码为 0）
    int exitCode = -1;          // -1 = 服务端未提供退出码
    QByteArray stdOut;
    QByteArray stdErr;
    bool timedOut = false;
    QString error;              // 传输层错误（未连接 / 主机密钥变化 …）
};

class IRemoteFileSystem
{
public:
    virtual ~IRemoteFileSystem() = default;

    // 端点标识，形如 ssh://user@host:port。日志、缓存键、沙箱判定都要用它：
    // 光有远端路径无法区分两台主机上的同名目录。
    virtual QString endpointId() const = 0;

    // 只做原子读：不触发重连、不阻塞。false 时上层应直接报错而不是尝试 I/O。
    virtual bool isAvailable() const = 0;

    virtual RemoteFileInfo stat(const QString& absPath) const = 0;
    bool exists(const QString& absPath) const { return stat(absPath).exists; }
    bool isDir(const QString& absPath) const { const auto i = stat(absPath); return i.exists && i.isDir; }

    // maxBytes <= 0 表示不设上限；超限则 truncated=true 且 data 只有前 maxBytes 字节。
    virtual bool read(const QString& absPath, qint64 maxBytes,
                      QByteArray* data, bool* truncated, QString* error) const = 0;
    // 覆盖写整文件。实现要负责建齐父目录，并尽量原子（写临时名再 rename），
    // 否则并发的另一次读会看到半截文件。
    virtual bool write(const QString& absPath, const QByteArray& data, QString* error) const = 0;

    virtual bool mkPath(const QString& absDir, QString* error) const = 0;
    // 已存在同名路径时 remove/recusive=false 都可失败；目录传 recursive=true。
    virtual bool remove(const QString& absPath, bool recursive, QString* error) const = 0;
    virtual bool rename(const QString& absFrom, const QString& absTo, QString* error) const = 0;

    virtual bool listDir(const QString& absDir, QVector<RemoteDirEntry>* entries, QString* error) const = 0;

    // cwd 为远端绝对路径（工程目录）。command 交给远端的 sh -c，与 `ssh host 'cmd'` 等价。
    virtual RemoteExecOutput exec(const QString& command, const QString& cwd, int timeoutMs) const = 0;
};

#endif  // IREMOTEFILESYSTEM_H
