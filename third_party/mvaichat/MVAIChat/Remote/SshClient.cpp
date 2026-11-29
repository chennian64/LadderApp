#include "SshClient.h"
#include "SshKnownHosts.h"

#include <QPromise>
#include <QCoreApplication>   // qApp（destroyDeferred 里判当前线程是不是 GUI 线程）
#include <QThread>
#include <QMutex>
#include <QJsonDocument>
#include <QDebug>
#include <QFileInfo>
#include <QDeadlineTimer>

#include <libssh2.h>
#include <libssh2_sftp.h>

#include <cstring>
#include <cstdlib>
#include <iterator>

#ifdef Q_OS_WIN
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <poll.h>
#endif

// 空闲期（普通文件操作）的兜底超时。连接建立前用调用方传入的 timeoutMs，
// 建立后收紧到这个值：一次 SFTP open/read 卡住 15s 说明链路已经不对了。
static constexpr int kIdleTimeoutMs = 8000;

// ──────────────────────────────────────────────────────────────────────
//  平台 socket 薄封装
//
//  为什么不走 QTcpSocket：libssh2 需要一个**阻塞式**裸 fd 自己收发。用 Qt 的
//  socket 的话，Qt 的读缓冲可能已经吞掉 libssh2 尚未取走的字节（反之 libssh2
//  直接 recv 会绕过 Qt 的缓冲），两边对"流读到哪了"的认知会错开。
// ──────────────────────────────────────────────────────────────────────

namespace {

#ifdef Q_OS_WIN
using SshSocket = long long;
constexpr SshSocket kInvalidSocket = -1;

struct WinsockGuard {
    WinsockGuard()
    {
        WSADATA wsa;
        // QtNetwork 自己也会 WSAStartup；Windows 维护引用计数，多调一次只是 +1，
        // 所以这里显式初始化不与 Qt 冲突，好处是不依赖"恰好链接了 QtNetwork"。
        WSAStartup(MAKEWORD(2, 2), &wsa);
    }
};
WinsockGuard g_winsock;

void closeSocket(SshSocket s) { if (s != kInvalidSocket) ::closesocket(SOCKET(s)); }

// 等 socket 可读/可写（带时限）。非阻塞模式驱动 libssh2 双路读写时用它 park
// 当前线程，而不是傻轮询 EAGAIN 烧 CPU。返回 false = 超时或被信号打断。
bool waitSocketReady(SshSocket s, bool wantRead, bool wantWrite, int timeoutMs)
{
    if (s == kInvalidSocket || (!wantRead && !wantWrite) || timeoutMs <= 0)
        return false;
#ifdef Q_OS_WIN
    fd_set rf, wf, ef;
    FD_ZERO(&rf);
    FD_ZERO(&wf);
    FD_ZERO(&ef);
    FD_SET(SOCKET(s), &rf);
    FD_SET(SOCKET(s), &wf);
    FD_SET(SOCKET(s), &ef);
    timeval tv;
    tv.tv_sec = timeoutMs / 1000;
    tv.tv_usec = (timeoutMs % 1000) * 1000;
    return ::select(0, wantRead ? &rf : nullptr, wantWrite ? &wf : nullptr,
                    &ef, &tv) > 0;
#else
    pollfd pfd{};
    pfd.fd = int(s);
    pfd.events = short((wantRead ? POLLIN : 0) | (wantWrite ? POLLOUT : 0));
    return ::poll(&pfd, 1, timeoutMs) > 0;
#endif
}
#else
using SshSocket = int;
constexpr SshSocket kInvalidSocket = -1;
void closeSocket(SshSocket s) { if (s >= 0) ::close(s); }

bool waitSocketReady(SshSocket s, bool wantRead, bool wantWrite, int timeoutMs)
{
    if (s < 0 || (!wantRead && !wantWrite) || timeoutMs <= 0)
        return false;
    pollfd pfd{};
    pfd.fd = int(s);
    pfd.events = short((wantRead ? POLLIN : 0) | (wantWrite ? POLLOUT : 0));
    return ::poll(&pfd, 1, timeoutMs) > 0;
}
#endif

// 会话句柄的 RAII 容器。commit() 之前析构就把连接干净收掉，于是 connectTo 里
// 每条失败分支都能直接 return，不必用 goto 把清理串起来。
struct HandleBag {
    LIBSSH2_SESSION* session = nullptr;
    LIBSSH2_SFTP* sftp = nullptr;
    SshSocket sock = kInvalidSocket;
    bool committed = false;

    ~HandleBag() { if (!committed) release(); }

    void release()
    {
        if (sftp)
            libssh2_sftp_shutdown(sftp);
        if (session) {
            libssh2_session_disconnect(session, "closing");
            libssh2_session_free(session);
        }
        closeSocket(sock);
        session = nullptr;
        sftp = nullptr;
        sock = kInvalidSocket;
    }
};

SshError classifySessionError(int rc, const QString& text)
{
    SshError e;
    e.kind = SshError::Kind::Protocol;
    e.code = rc;
    e.message = text;
    switch (rc) {
    case LIBSSH2_ERROR_SOCKET_TIMEOUT:
    case LIBSSH2_ERROR_EAGAIN:
        e.kind = SshError::Kind::Timeout; break;
    case LIBSSH2_ERROR_AUTHENTICATION_FAILED:   // == PUBLICKEY_UNRECOGNIZED，同一值
    case LIBSSH2_ERROR_PUBLICKEY_UNVERIFIED:
    case LIBSSH2_ERROR_PUBLICKEY_PROTOCOL:
    case LIBSSH2_ERROR_METHOD_NOT_SUPPORTED:
        e.kind = SshError::Kind::Auth; break;
    case LIBSSH2_ERROR_FILE:
        e.kind = SshError::Kind::NotFound; break;
    case LIBSSH2_ERROR_SOCKET_NONE:
    case LIBSSH2_ERROR_SOCKET_SEND:
    case LIBSSH2_ERROR_SOCKET_RECV:
    case LIBSSH2_ERROR_BANNER_RECV:
    case LIBSSH2_ERROR_BANNER_SEND:
    case LIBSSH2_ERROR_KEX_FAILURE:
    case LIBSSH2_ERROR_KEY_EXCHANGE_FAILURE:
        e.kind = SshError::Kind::Network; break;
    default: break;
    }
    return e;
}

// want_buf=0 → 返回的是 session 内部缓冲，不要 free，且会被下一次调用覆盖，
// 所以立刻拷成 QString。
SshError sessionError(LIBSSH2_SESSION* session, const QString& context)
{
    char* msg = nullptr;
    int rc = 0;
    if (session)
        rc = libssh2_session_last_error(session, &msg, nullptr, 0);
    const QString text = (msg && *msg)
        ? QStringLiteral("%1: %2").arg(context, QString::fromUtf8(msg))
        : QStringLiteral("%1（libssh2 rc=%2）").arg(context).arg(rc);
    return classifySessionError(rc, text);
}

// SFTP 有两层错误：libssh2 自身的 rc，和服务器回传的真实 SFTP 状态码。只有
// rc == LIBSSH2_ERROR_SFTP_PROTOCOL 时后者才有意义——必须单独取出来，上层才能
// 区分"路径不存在"（提示用户）和"连接挂了"（触发重连）这两种完全不同的处置。
SshError sftpError(LIBSSH2_SFTP* sftp, int rc, const QString& context)
{
    if (rc == LIBSSH2_ERROR_SOCKET_TIMEOUT || rc == LIBSSH2_ERROR_EAGAIN) {
        SshError e;
        e.kind = SshError::Kind::Timeout;
        e.code = rc;
        e.message = QStringLiteral("%1：操作超时").arg(context);
        return e;
    }
    if (rc == LIBSSH2_ERROR_SFTP_PROTOCOL && sftp) {
        const unsigned long st = libssh2_sftp_last_error(sftp);
        SshError e;
        e.code = int(st);
        switch (st) {
        case LIBSSH2_FX_NO_SUCH_FILE:
        case LIBSSH2_FX_NO_SUCH_PATH:
        case LIBSSH2_FX_NOT_A_DIRECTORY:
            e.kind = SshError::Kind::NotFound; break;
        case LIBSSH2_FX_PERMISSION_DENIED:
        case LIBSSH2_FX_WRITE_PROTECT:
        case LIBSSH2_FX_NO_SPACE_ON_FILESYSTEM:
        case LIBSSH2_FX_QUOTA_EXCEEDED:
            e.kind = SshError::Kind::Permission; break;
        case LIBSSH2_FX_CONNECTION_LOST:
        case LIBSSH2_FX_NO_CONNECTION:
            e.kind = SshError::Kind::Network; break;
        default:
            e.kind = SshError::Kind::Protocol; break;
        }
        e.message = QStringLiteral("%1：SFTP 状态码 %2").arg(context).arg(st);
        return e;
    }
    return classifySessionError(rc, QStringLiteral("%1（sftp rc=%2）").arg(context).arg(rc));
}

QString joinRemote(const QString& dir, const QString& name)
{
    return dir == QLatin1String("/") ? QStringLiteral("/") + name
                                     : dir + QLatin1Char('/') + name;
}

// 远端路径统一成 '/' 分隔的绝对路径。不做反斜杠猜测——远端是 POSIX 语义，反斜杠
// 在 Linux 文件名里是合法字符，擅自替换会把路径改错到一个不存在的文件上。
QString normRemote(const QString& in)
{
    QString p = in.trimmed();
    if (p.isEmpty())
        return QStringLiteral("/");
    while (p.size() > 1 && p.endsWith(QLatin1Char('/')))
        p.chop(1);
    if (!p.startsWith(QLatin1Char('/')))
        p.prepend(QLatin1Char('/'));
    return p;
}

// keyboard-interactive：把每个提示都填成已保存的口令。
// responses[].text 必须 malloc 分配——libssh2 用 free() 释放它们，给栈地址或
// QByteArray::data() 会直接崩。口令指针经 session abstract 传进来
// （这个回调没有 context 参数）。
LIBSSH2_USERAUTH_KBDINT_RESPONSE_FUNC(answerWithSavedPassword)
{
    Q_UNUSED(name); Q_UNUSED(name_len);
    Q_UNUSED(instruction); Q_UNUSED(instruction_len);
    Q_UNUSED(prompts);
    auto* password = static_cast<QByteArray*>(abstract ? abstract[0] : nullptr);
    if (!password)
        return;
    for (int i = 0; i < num_prompts; ++i) {
        auto* copy = static_cast<char*>(malloc(size_t(password->size()) + 1));
        if (!copy)
            continue;
        memcpy(copy, password->constData(), size_t(password->size()));
        copy[password->size()] = '\0';
        responses[i].text = copy;
        responses[i].length = unsigned(password->size());
    }
}

// 非阻塞 connect + select/poll 实现带超时的 TCP 连接。
// 必须自己做：blocking connect 不受 SO_RCVTIMEO 约束，遇到不可达的 host:port 会
// 按操作系统的 SYN 重试超时干等（Windows 约 21 秒）。虽发生在工作线程，用户看到
// 的仍是"点了打开项目之后长时间没反应"。
QString gaiErrorMessage(int code)
{
#ifdef Q_OS_WIN
    // UNICODE 下 Windows SDK 把 gai_strerror 重映射成返回 WCHAR* 的 W 版本。
    return QString::fromWCharArray(::gai_strerror(code));
#else
    return QString::fromUtf8(::gai_strerror(code));
#endif
}

SshError connectSocket(const QString& host, int port, int timeoutMs, SshSocket* outSock)
{
    *outSock = kInvalidSocket;

    const QByteArray hostA = host.toLatin1();
    const QByteArray portA = QByteArray::number(port);

    addrinfo hints{};
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_protocol = IPPROTO_TCP;
    addrinfo* res = nullptr;
    const int gai = ::getaddrinfo(hostA.constData(), portA.constData(), &hints, &res);
    if (gai != 0 || !res) {
        SshError e;
        e.kind = SshError::Kind::Network;
        e.code = gai;
        e.message = QStringLiteral("无法解析主机 %1（%2）").arg(host, gaiErrorMessage(gai));
        return e;
    }

    SshError lastErr;
    lastErr.kind = SshError::Kind::Network;
    lastErr.message = QStringLiteral("无法连接 %1:%2").arg(host).arg(port);

    for (addrinfo* ai = res; ai; ai = ai->ai_next) {
        SshSocket fd = ::socket(ai->ai_family, ai->ai_socktype, ai->ai_protocol);
        if (fd == kInvalidSocket) {
            lastErr.message = QStringLiteral("创建套接字失败");
            continue;
        }
        bool failed = false;
#ifdef Q_OS_WIN
        u_long nonBlock = 1;
        ::ioctlsocket(SOCKET(fd), FIONBIO, &nonBlock);
        const int crc = ::connect(SOCKET(fd), ai->ai_addr, int(ai->ai_addrlen));
        if (crc != 0 && WSAGetLastError() != WSAEWOULDBLOCK) {
            failed = true;
        } else if (crc != 0) {
            fd_set wf;
            FD_ZERO(&wf);
            FD_SET(SOCKET(fd), &wf);
            timeval tv;
            tv.tv_sec = timeoutMs / 1000;
            tv.tv_usec = (timeoutMs % 1000) * 1000;
            if (::select(0, nullptr, &wf, nullptr, &tv) <= 0) {
                lastErr.kind = SshError::Kind::Timeout;
                lastErr.message = QStringLiteral("连接 %1:%2 超时（%3ms）")
                                      .arg(host).arg(port).arg(timeoutMs);
                failed = true;
            } else {
                int soErr = 0;
                int soLen = sizeof(soErr);
                ::getsockopt(SOCKET(fd), SOL_SOCKET, SO_ERROR, (char*)&soErr, &soLen);
                if (soErr != 0) {
                    lastErr.message = QStringLiteral("连接 %1:%2 失败（%3）")
                                          .arg(host).arg(port).arg(soErr);
                    failed = true;
                }
            }
        }
        if (!failed) {
            // 回到阻塞模式：libssh2 的阻塞式 API 要求如此。后续超时由
            // libssh2_session_set_timeout() 兜（它内部设 SO_RCVTIMEO/SO_SNDTIMEO）。
            nonBlock = 0;
            ::ioctlsocket(SOCKET(fd), FIONBIO, &nonBlock);
        }
#else
        const int savedFlags = ::fcntl(int(fd), F_GETFL, 0);
        ::fcntl(int(fd), F_SETFL, savedFlags | O_NONBLOCK);
        const int crc = ::connect(int(fd), ai->ai_addr, ai->ai_addrlen);
        if (crc != 0 && errno != EINPROGRESS) {
            failed = true;
        } else if (crc != 0) {
            struct pollfd pfd;
            pfd.fd = int(fd);
            pfd.events = POLLOUT;
            pfd.revents = 0;
            if (::poll(&pfd, 1, timeoutMs) <= 0) {
                lastErr.kind = SshError::Kind::Timeout;
                lastErr.message = QStringLiteral("连接 %1:%2 超时（%3ms）")
                                      .arg(host).arg(port).arg(timeoutMs);
                failed = true;
            } else {
                int soErr = 0;
                socklen_t soLen = sizeof(soErr);
                ::getsockopt(int(fd), SOL_SOCKET, SO_ERROR, &soErr, &soLen);
                if (soErr != 0) {
                    lastErr.message = QStringLiteral("连接 %1:%2 失败（%3）")
                                          .arg(host).arg(port).arg(soErr);
                    failed = true;
                }
            }
        }
        if (!failed)
            ::fcntl(int(fd), F_SETFL, savedFlags);
#endif
        if (failed) {
            closeSocket(fd);
            continue;
        }
        freeaddrinfo(res);
        *outSock = fd;
        return SshError::none();
    }
    freeaddrinfo(res);
    return lastErr;
}

QJsonObject attributesToJson(const LIBSSH2_SFTP_ATTRIBUTES& attr)
{
    QJsonObject o;
    if (attr.flags & LIBSSH2_SFTP_ATTR_SIZE)
        o[QStringLiteral("size")] = double(attr.filesize);
    if (attr.flags & LIBSSH2_SFTP_ATTR_PERMISSIONS)
        o[QStringLiteral("permissions")] =
            QString::number(attr.permissions & 07777, 8).rightJustified(4, QLatin1Char('0'));
    if (attr.flags & LIBSSH2_SFTP_ATTR_ACMODTIME) {
        o[QStringLiteral("mtime")] =
            QDateTime::fromSecsSinceEpoch(qint64(attr.mtime)).toString(Qt::ISODate);
        o[QStringLiteral("mtimeEpoch")] = double(attr.mtime);
    }
    if (attr.flags & LIBSSH2_SFTP_ATTR_UIDGID) {
        o[QStringLiteral("uid")] = double(attr.uid);
        o[QStringLiteral("gid")] = double(attr.gid);
    }
    return o;
}

// ── 真正干活的函数 ──
// 全部假定"当前就在那条专属工作线程上、session 归这条线程"。public 方法只负责
// 把它们塞进 dispatch 队列，自身绝不碰 libssh2。
// 它们之间是普通函数调用，**不要改成走 dispatch**：在单线程池里等待自己排队执行
// 的任务就是死锁（removePath 的递归依赖这一点）。

SshListResult doListDir(LIBSSH2_SESSION* session, LIBSSH2_SFTP* sftp, const QString& path)
{
    SshListResult r;
    const QString abs = normRemote(path);
    const QByteArray p = abs.toUtf8();
    LIBSSH2_SFTP_HANDLE* dir = libssh2_sftp_opendir(sftp, p.constData());
    if (!dir) {
        r.error = sftpError(sftp, libssh2_session_last_errno(session),
                            QStringLiteral("无法打开目录 %1").arg(abs));
        return r;
    }
    // 缓冲按需扩容：readdir_ex 对超长文件名返回 BUFFER_TOO_SMALL 且**不推进游标**，
    // 用更大缓冲重试同一条目即可。固定 2KB 在 NAME_MAX 之内够用，这里只兜底。
    QByteArray nameBuf(2048, Qt::Uninitialized);
    QByteArray longBuf(4096, Qt::Uninitialized);
    LIBSSH2_SFTP_ATTRIBUTES attr{};
    while (true) {
        const int n = libssh2_sftp_readdir_ex(dir, nameBuf.data(), nameBuf.size(),
                                              longBuf.data(), longBuf.size(), &attr);
        if (n == 0)
            break;   // 读完
        if (n < 0) {
            if (n == LIBSSH2_ERROR_BUFFER_TOO_SMALL && nameBuf.size() < 64 * 1024) {
                nameBuf.resize(nameBuf.size() * 4);
                longBuf.resize(longBuf.size() * 2);
                continue;
            }
            // 断网/超时/其他错误：必须带错误返回，否则调用方把"半截列表"当成
            // 完整结果（递归删除会漏项，UI/AI 会基于不完整列表决策）。
            r.error = sftpError(sftp, libssh2_session_last_errno(session),
                                QStringLiteral("读取目录 %1 失败").arg(abs));
            break;
        }
        const QString name = QString::fromUtf8(nameBuf.constData(), n);
        if (name == QLatin1String(".") || name == QLatin1String(".."))
            continue;
        const unsigned long perm = attr.permissions;
        const bool isDir = LIBSSH2_SFTP_S_ISDIR(perm) != 0;
        const bool isLink = LIBSSH2_SFTP_S_ISLNK(perm) != 0;
        const QString child = joinRemote(abs, name);

        QJsonObject e = attributesToJson(attr);
        e[QStringLiteral("name")] = name;
        e[QStringLiteral("path")] = child;
        e[QStringLiteral("isDir")] = isDir;
        e[QStringLiteral("isSymlink")] = isLink;
        e[QStringLiteral("isFile")] = !isDir && !isLink;
        if (isLink) {
            char target[4096];
            const QByteArray childBa = child.toUtf8();
            const int tl = libssh2_sftp_readlink(sftp, childBa.constData(), target, sizeof(target));
            if (tl > 0)
                e[QStringLiteral("target")] = QString::fromUtf8(target, tl);
        }
        r.entries.append(e);
    }
    libssh2_sftp_closedir(dir);
    return r;
}

SshStatResult doStat(LIBSSH2_SFTP* sftp, const QString& path, bool followLink)
{
    SshStatResult r;
    const QString abs = normRemote(path);
    const QByteArray p = abs.toUtf8();
    LIBSSH2_SFTP_ATTRIBUTES attr{};
    const int rc = libssh2_sftp_stat_ex(sftp, p.constData(), unsigned(p.size()),
                                         followLink ? LIBSSH2_SFTP_STAT : LIBSSH2_SFTP_LSTAT,
                                         &attr);
    if (rc != 0) {
        r.error = sftpError(sftp, rc, QStringLiteral("无法访问 %1").arg(abs));
        return r;
    }
    QJsonObject o = attributesToJson(attr);
    const bool isDir = LIBSSH2_SFTP_S_ISDIR(attr.permissions) != 0;
    const bool isLink = LIBSSH2_SFTP_S_ISLNK(attr.permissions) != 0;
    o[QStringLiteral("path")] = abs;
    o[QStringLiteral("isDir")] = isDir;
    o[QStringLiteral("isSymlink")] = isLink;
    o[QStringLiteral("isFile")] = !isDir && !isLink;
    r.info = o;
    return r;
}

SshOpResult doRemove(LIBSSH2_SESSION* session, LIBSSH2_SFTP* sftp,
                     const QString& path, bool isDir, bool recursive, bool isSymlink)
{
    SshOpResult r;
    const QString abs = normRemote(path);
    // 符号链接一律只删链接本身——哪怕它指向目录。递归 OPENDIR 一个目录链接会
    // 穿进目标目录，rmdir 失败后最糟情况下 unlink 删掉的是链接还好，但遍历时
    // 对其子项的删除会落在链接目标内部，造成链接外的数据丢失。
    if (recursive && isDir && !isSymlink) {
        // 先收集全部子孙再自底向上删：边遍历边删会让 readdir 游标失配而漏项。
        SshListResult lr = doListDir(session, sftp, abs);
        if (lr.error) {
            r.error = lr.error;
            return r;
        }
        for (const QJsonValue& v : lr.entries) {
            const QJsonObject e = v.toObject();
            // readdir 的属性是 lstat 语义：symlink 条目的 isDir=false，
            // isSymlink=true，这里双保险显式带上。
            SshOpResult sub = doRemove(session, sftp,
                                       e[QStringLiteral("path")].toString(),
                                       e[QStringLiteral("isDir")].toBool(), true,
                                       e[QStringLiteral("isSymlink")].toBool());
            if (sub.error) {
                r.error = sub.error;
                return r;
            }
        }
    }
    const QByteArray p = abs.toUtf8();
    const bool useRmdir = isDir && !isSymlink;
    const int rc = useRmdir
        ? libssh2_sftp_rmdir_ex(sftp, p.constData(), unsigned(p.size()))
        : libssh2_sftp_unlink_ex(sftp, p.constData(), unsigned(p.size()));
    if (rc != 0) {
        r.error = sftpError(sftp, rc, QStringLiteral("删除 %1 失败").arg(abs));
        return r;
    }
    r.ok = true;
    return r;
}

// 把 data 完整写进已打开的句柄；sftp_write 允许部分写，必须自行推进偏移。
bool drainWrite(LIBSSH2_SFTP* sftp, LIBSSH2_SFTP_HANDLE* h,
                const QByteArray& data, const QString& what, SshOpResult& r)
{
    int off = 0;
    while (off < data.size()) {
        const ssize_t n = libssh2_sftp_write(h, data.constData() + off,
                                             size_t(data.size() - off));
        if (n > 0) {
            off += int(n);
            continue;
        }
        if (n == LIBSSH2_ERROR_EAGAIN || n == LIBSSH2_ERROR_SOCKET_TIMEOUT)
            r.error = classifySessionError(int(n),
                                           QStringLiteral("写入 %1 超时").arg(what));
        else
            r.error = sftpError(sftp, int(n),
                                QStringLiteral("写入 %1 失败").arg(what));
        return false;
    }
    return true;
}

void discardRemoteFile(LIBSSH2_SFTP* sftp, const QString& path)
{
    const QByteArray b = path.toUtf8();
    libssh2_sftp_unlink_ex(sftp, b.constData(), unsigned(b.size()));
}

bool remoteRenamePlain(LIBSSH2_SFTP* sftp, const QString& from, const QString& to)
{
    const QByteArray a = from.toUtf8();
    const QByteArray b = to.toUtf8();
    return libssh2_sftp_rename_ex(sftp, a.constData(), unsigned(a.size()),
                                  b.constData(), unsigned(b.size()), 0) == 0;
}

// 覆盖写的原子实现：同目录临时文件 → close → rename 上位。任何中途失败都保证
// 目标路径要么是完整旧内容、要么是完整新内容，绝不留截断文件（IRemoteFileSystem
// 的写契约，且调用方写后会立刻解析它）。
SshOpResult doWriteFile(LIBSSH2_SESSION* session, LIBSSH2_SFTP* sftp,
                        const QString& path, const QByteArray& data, bool append)
{
    SshOpResult r;
    const QString abs = normRemote(path);

    if (append) {
        // 追加没有"原子替换"语义，原地 APPEND 打开即可。
        const QByteArray p = abs.toUtf8();
        LIBSSH2_SFTP_HANDLE* h = libssh2_sftp_open_ex(
            sftp, p.constData(), unsigned(p.size()),
            LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT | LIBSSH2_FXF_APPEND,
            0644, LIBSSH2_SFTP_OPENFILE);
        if (!h) {
            r.error = sftpError(sftp, libssh2_session_last_errno(session),
                                QStringLiteral("无法打开文件 %1（追加）").arg(abs));
            return r;
        }
        if (drainWrite(sftp, h, data, abs, r)) {
            const int crc = libssh2_sftp_close_handle(h);
            if (crc != 0)
                r.error = sftpError(sftp, crc,
                                    QStringLiteral("关闭文件 %1 失败").arg(abs));
            else
                r.ok = true;
        } else {
            libssh2_sftp_close_handle(h);
        }
        return r;
    }

    // 临时文件必须与目标同目录：SFTP rename 跨文件系统会失败。
    const int slash = abs.lastIndexOf(QLatin1Char('/'));
    const QString dir = slash <= 0 ? QStringLiteral("/") : abs.left(slash);
    const QString base = slash >= 0 ? abs.mid(slash + 1) : abs;
    static std::atomic<unsigned> seq{0};
    const qulonglong token = QDateTime::currentMSecsSinceEpoch() * 1000ULL
                             + seq.fetch_add(1);
    const QString prefix = dir == QLatin1String("/") ? QStringLiteral("/")
                                                      : dir + QLatin1Char('/');
    const QString tmp = prefix + QStringLiteral(".%1.mvtmp%2").arg(base).arg(token);

    const QByteArray tb = tmp.toUtf8();
    LIBSSH2_SFTP_HANDLE* h = libssh2_sftp_open_ex(
        sftp, tb.constData(), unsigned(tb.size()),
        LIBSSH2_FXF_WRITE | LIBSSH2_FXF_CREAT | LIBSSH2_FXF_TRUNC,
        // 与原地写保持同一权限位：rename 上位后新 inode 顶替旧文件，权限太严
        // （如 0600）会让组内可读的工程文件在同事账号/服务进程眼中突然消失。
        0644, LIBSSH2_SFTP_OPENFILE);
    if (!h) {
        r.error = sftpError(sftp, libssh2_session_last_errno(session),
                            QStringLiteral("无法创建临时文件 %1").arg(tmp));
        return r;
    }
    if (!drainWrite(sftp, h, data, tmp, r)) {
        libssh2_sftp_close_handle(h);
        discardRemoteFile(sftp, tmp);
        return r;
    }
    // close 是数据落盘的确认点：它失败时 rename 上去的可能是不完整文件，
    // 必须中止并清理。
    if (const int crc = libssh2_sftp_close_handle(h); crc != 0) {
        r.error = sftpError(sftp, crc,
                            QStringLiteral("关闭临时文件 %1 失败").arg(tmp));
        discardRemoteFile(sftp, tmp);
        return r;
    }

    const QByteArray db = abs.toUtf8();
    int rc = libssh2_sftp_rename_ex(sftp, tb.constData(), unsigned(tb.size()),
                                    db.constData(), unsigned(db.size()),
                                    LIBSSH2_SFTP_RENAME_OVERWRITE);
    if (rc == 0) {
        r.ok = true;
        return r;
    }

    // 老版本 sftp-server 不认 OVERWRITE 标志：退到"旧文件改备份名 → 临时文件
    // 上位 → 删备份"；上位失败则把备份改回来，目标不丢。
    const SshStatResult st = doStat(sftp, abs, false);
    if (st.error && st.error.kind != SshError::Kind::NotFound) {
        // stat 本身就网络/协议出错：别再做更多操作，清理临时文件后上报。
        discardRemoteFile(sftp, tmp);
        r.error = st.error;
        return r;
    }
    if (!st.error) {
        const QString bak = prefix + QStringLiteral(".%1.mvbak%2").arg(base).arg(token);
        if (!remoteRenamePlain(sftp, abs, bak)) {
            discardRemoteFile(sftp, tmp);
            r.error = sftpError(sftp, rc,
                QStringLiteral("替换 %1 失败：无法备份旧文件").arg(abs));
            return r;
        }
        if (!remoteRenamePlain(sftp, tmp, abs)) {
            // 上位失败：立刻回滚旧文件，宁可写入失败也不能让目标消失。
            remoteRenamePlain(sftp, bak, abs);
            discardRemoteFile(sftp, tmp);
            r.error = sftpError(sftp, rc,
                QStringLiteral("替换 %1 失败：临时文件上位失败，已回滚").arg(abs));
            return r;
        }
        discardRemoteFile(sftp, bak);
        r.ok = true;
        return r;
    }
    // 目标原本不存在：直接改名即可。
    if (!remoteRenamePlain(sftp, tmp, abs)) {
        discardRemoteFile(sftp, tmp);
        r.error = sftpError(sftp, rc,
                            QStringLiteral("写入 %1 失败：重命名临时文件失败").arg(abs));
        return r;
    }
    r.ok = true;
    return r;
}

SshExecResult doExec(LIBSSH2_SESSION* session, SshSocket sock,
                     const QString& command, const QByteArray& stdinData, int timeoutMs)
{
    SshExecResult r;
    // open/exec 是短促的会话内交互，保持阻塞模式完成它（非阻塞下要自己处理
    // EAGAIN 重试，收益为零）。
    LIBSSH2_CHANNEL* ch = libssh2_channel_open_session(session);
    if (!ch) {
        r.error = sessionError(session, QStringLiteral("打开通道失败"));
        return r;
    }
    const QByteArray cmdBa = command.toUtf8();
    if (libssh2_channel_exec(ch, cmdBa.constData()) != 0) {
        r.error = sessionError(session, QStringLiteral("exec 失败"));
        libssh2_channel_free(ch);
        return r;
    }

    // ── 读写阶段必须非阻塞 + 自己 poll ─────────────────────────────────────
    // 阻塞模式下"先把 stdout 读到 EOF 再读 stderr"会死锁：远端命令只写 stderr
    // （git clone/fetch、编译输出都走 stderr）写满通道接收窗口（2MB）后阻塞，
    // 本地却死等 stdout，直到整体超时把一条正常命令误杀掉。stdin 同理——先写完
    // stdin 再读输出，远端边消费 stdin 边吐输出时双向窗口都会卡死。
    libssh2_session_set_timeout(session, timeoutMs);
    libssh2_session_set_blocking(session, 0);
    const QDeadlineTimer deadline(timeoutMs);

    int inOff = 0;
    bool wantStdin = !stdinData.isEmpty();
    bool eofSent = false;
    bool outOpen = true;
    bool errOpen = true;
    constexpr size_t kChunk = 32768;
    char buf[kChunk];

    auto remainingMs = [&deadline]() -> int {
        const qint64 left = deadline.remainingTime();
        return left < 0 ? 0 : int(left);
    };
    // 超时同时置 timedOut 与 Timeout 错误：上层按 timedOut 给用户提示，
    // 错误 kind 让 handleFatalResult 知道这条会话已不可信，拆除并触发重连。
    auto markTimeout = [&r, timeoutMs]() {
        r.timedOut = true;
        r.error.kind = SshError::Kind::Timeout;
        r.error.message = QStringLiteral("远端命令执行超时（%1 ms）").arg(timeoutMs);
    };

    while (outOpen || errOpen || wantStdin || !eofSent) {
        if (deadline.hasExpired()) {
            markTimeout();
            break;
        }
        bool progressed = false;

        if (wantStdin) {
            const ssize_t w = libssh2_channel_write(ch, stdinData.constData() + inOff,
                                                    size_t(stdinData.size() - inOff));
            if (w > 0) {
                inOff += int(w);
                progressed = true;
                if (inOff >= stdinData.size())
                    wantStdin = false;
            } else if (w != LIBSSH2_ERROR_EAGAIN) {
                r.error = sessionError(session, QStringLiteral("写入 stdin 失败"));
                break;
            }
        }
        // stdin 数据写完（或本来就没有 stdin）后尽快发 EOF；非阻塞下 EAGAIN
        // 就下一轮再试。
        if (!wantStdin && !eofSent) {
            const int rc = libssh2_channel_send_eof(ch);
            if (rc == 0) {
                eofSent = true;
                progressed = true;
            } else if (rc != LIBSSH2_ERROR_EAGAIN) {
                r.error = sessionError(session, QStringLiteral("发送 stdin EOF 失败"));
                break;
            }
        }
        if (outOpen) {
            const ssize_t n = libssh2_channel_read(ch, buf, kChunk);
            if (n > 0) {
                r.stdoutData.append(buf, int(n));
                progressed = true;
            } else if (n == 0) {
                outOpen = false;   // stdout EOF
            } else if (n != LIBSSH2_ERROR_EAGAIN) {
                r.error = sessionError(session, QStringLiteral("读取 stdout 失败"));
                break;
            }
        }
        if (errOpen) {
            const ssize_t n = libssh2_channel_read_stderr(ch, buf, kChunk);
            if (n > 0) {
                r.stderrData.append(buf, int(n));
                progressed = true;
            } else if (n == 0) {
                errOpen = false;
            } else if (n != LIBSSH2_ERROR_EAGAIN) {
                r.error = sessionError(session, QStringLiteral("读取 stderr 失败"));
                break;
            }
        }
        if (r.error || r.timedOut)
            break;
        if (progressed)
            continue;   // 趁势再试一轮，把内核/libssh2 缓冲里剩余数据取净

        // 三个方向都 EAGAIN：park 到 socket 可读写或总时限到达。每秒醒一次
        // 复核 deadline（select 的 tv 最大精度足够）。
        const int waitMs = qMin(1000, remainingMs());
        if (waitMs <= 0) {
            markTimeout();
            break;
        }
        const bool needWrite = wantStdin || !eofSent;
        waitSocketReady(sock, outOpen || errOpen, needWrite, waitMs);
    }

    libssh2_session_set_blocking(session, 1);
    if (!r.error && !r.timedOut) {
        // 正常路径：非阻塞循环已读到两路 EOF，wait_eof 立即返回。
        // 非零退出不算错误：git status 在空仓库就是 128，调用方按 exitCode 分支。
        if (libssh2_channel_wait_eof(ch) == 0)
            r.exitCode = libssh2_channel_get_exit_status(ch);
        else
            r.error = sessionError(session, QStringLiteral("等待命令结束失败"));
    }

    if (r.error || r.timedOut) {
        // 坏/超时通道不在阻塞模式下 close+wait_closed——死链上那会再吃一个
        // timeoutMs，把后续排队操作全拖住。free 内部发 close；整条会话由上层
        // handleFatalResult 按致命错误拆除（下次操作走全新连接）。
        libssh2_channel_free(ch);
    } else {
        libssh2_channel_close(ch);
        libssh2_channel_wait_closed(ch);
        libssh2_channel_free(ch);
    }
    libssh2_session_set_timeout(session, kIdleTimeoutMs);
    return r;
}

}   // namespace

// ──────────────────────────────────────────────────────────────────────

QJsonObject SshError::toJson() const
{
    QJsonObject o;
    if (isNone()) {
        o[QStringLiteral("ok")] = true;
        return o;
    }
    o[QStringLiteral("ok")] = false;
    // 顺序必须与 SshError::Kind 逐一对应。
    static const char* kKindNames[] = {
        "none", "notConnected", "network", "timeout", "auth",
        "hostKeyUnknown", "hostKeyMismatch", "notFound", "permission",
        "protocol", "invalidState", "local"
    };
    o[QStringLiteral("kind")] = QString::fromLatin1(
        kKindNames[qBound(0, int(kind), int(std::size(kKindNames)) - 1)]);
    o[QStringLiteral("code")] = code;
    o[QStringLiteral("message")] = message;
    if (!hostKeyFingerprint.isEmpty()) {
        o[QStringLiteral("fingerprint")] = hostKeyFingerprint;
        o[QStringLiteral("keyType")] = hostKeyType;
    }
    return o;
}

// ──────────────────────────────────────────────────────────────────────

SshClient::SshClient(const SshProfile& profile, Role role, QObject* parent)
    : QObject(parent), _profile(profile), _role(role)
{
    // 单线程池 = 会话串行化，理由见类注释。故意不 parent 到 this：
    // 析构要按"先排空任务、再释放句柄、最后删池"的顺序走。
    _pool = new QThreadPool;
    _pool->setMaxThreadCount(1);
}

SshClient::~SshClient()
{
    // 本析构只允许在 destroyDeferred 投递的后台线程上运行（见其实现）。这里不再
    // 设超时：在途 exec 的总时限最长 600s，GUI 线程等不起，而后台清理线程的
    // 使命就是把它耐心收干净。句柄归属本池的工作线程，故 teardown 仍要排队执行。
    // 先立死牌子：在途任务里凡是要回到本对象的收尾动作都会因此跳过。
    _alive->store(false);
    // 不调 _pool->clear()：clear 会把未开始的任务直接丢掉，那些任务的 promise 就
    // 永远不 finish，前端 await 的 Promise 悬挂。让队列跑完即可。
    _pool->waitForDone();
    _pool->start([this]() { teardownLocked(); });
    _pool->waitForDone();
    delete _pool;
    _pool = nullptr;
}

namespace {
// 专用的单线程清理池：SshClient 的析构可能阻塞数分钟（等在途命令超时），所有
// 实例共享这一条后台线程串行回收即可——它绝不碰 GUI 线程。
QThreadPool* cleanupPool()
{
    static QThreadPool* pool = [] {
        auto* p = new QThreadPool;
        p->setMaxThreadCount(1);
        p->setObjectName(QStringLiteral("SshClientCleanup"));
        return p;
    }();
    return pool;
}
}   // namespace

void SshClient::destroyDeferred(SshClient* client)
{
    if (!client)
        return;
    if (QThread::currentThread() == qApp->thread()) {
        // GUI 线程释放最后一个引用：把 delete 丢到后台线程，避免析构里的
        // waitForDone / 句柄收尾卡住界面。
        cleanupPool()->start(QRunnable::create([client] { delete client; }));
    } else {
        delete client;
    }
}

template <typename T>
QFuture<T> SshClient::dispatch(std::function<T()> work) const
{
    auto promise = std::make_shared<QPromise<T>>();
    promise->start();
    QFuture<T> future = promise->future();
    auto alive = _alive;
    _pool->start(QRunnable::create([alive, promise, work = std::move(work)]() mutable {
        // 对象已销毁就不跑远程操作，但 future 一定要完成，否则 QWebChannel 的
        // 延迟响应永不触发。
        T result{};
        try {
            if (alive->load())
                result = work();
        } catch (...) {
            // 工作线程里任何异常都不允许逃出 QRunnable——那会直接 terminate 进程。
            // promise 照常 finish，调用方拿到默认（失败语义）结果。
        }
        promise->addResult(std::move(result));
        promise->finish();
    }));
    return future;
}

void SshClient::handleFatalResult(const SshError& error)
{
    if (!error || !_connected.load())
        return;
    if (error.kind != SshError::Kind::Network
        && error.kind != SshError::Kind::Timeout)
        return;
    // 网络中断 / 操作超时：session/socket 已不可用，立刻拆除死句柄并广播掉线，
    // RemoteFileSystem 据此走显式重连。不拆的话 _connected 永远为 true，之后
    // 每个操作都在死链上白等一次超时，且 UI 永远不知道连接已失。
    const QString key = _profile.endpointKey();
    const SshError copy = error;
    teardownLocked();
    Q_EMIT connectionLost(key, copy);
}

void SshClient::teardownLocked()
{
    HandleBag bag;
    bag.session = static_cast<LIBSSH2_SESSION*>(_session);
    bag.sftp = static_cast<LIBSSH2_SFTP*>(_sftp);
    bag.sock = static_cast<SshSocket>(_sock);
    _session = nullptr;
    _sftp = nullptr;
    _sock = -1;
    _connected.store(false);
    bag.release();
}

QFuture<SshConnectResult> SshClient::connectTo(int timeoutMs)
{
    const SshProfile prof = _profile;
    const Role role = _role;
    return dispatch<SshConnectResult>([this, prof, role, timeoutMs]() {
        SshConnectResult r;
        if (_connected.load() && _session)
            return r;   // 幂等：已连上直接成功（"打开项目"路径可无脑调用）
        if (_session)
            teardownLocked();
        {
            // 每次尝试从头决定"待确认密钥"：上次遗留的条目配这次的握手可能根本不是
            // 同一把，留着它等于允许把旧指纹的信任记到新密钥上。
            QMutexLocker lk(&_pendingHostKeyMutex);
            _pendingHostKey = PendingHostKey();
        }

        HandleBag bag;
        const int port = prof.port > 0 ? prof.port : 22;
        if (SshError cerr = connectSocket(prof.host, port, timeoutMs, &bag.sock); !cerr.isNone()) {
            r.error = cerr;
            return r;
        }
        bag.session = libssh2_session_init();
        if (!bag.session) {
            r.error.kind = SshError::Kind::Local;
            r.error.message = QStringLiteral("libssh2_session_init 失败");
            return r;
        }
        // 会话级超时：libssh2 据此设置 SO_RCVTIMEO/SO_SNDTIMEO，之后每个阻塞调用
        // 都有兜底，不会再无限等。
        libssh2_session_set_timeout(bag.session, timeoutMs);
        libssh2_session_set_blocking(bag.session, 1);

        if (libssh2_session_handshake(bag.session, libssh2_socket_t(bag.sock)) != 0) {
            r.error = sessionError(bag.session, QStringLiteral("SSH 握手失败"));
            return r;
        }
        if (const char* srv = libssh2_session_banner_get(bag.session))
            r.serverVersion = QString::fromUtf8(srv);

#ifdef MV_HAVE_LIBSSH2_BANNER
        // Purely cosmetic: the pre-auth banner text. libssh2_userauth_banner()
        // only exists from 1.11 on, so libssh2.pri probes the linked shared
        // object and defines MV_HAVE_LIBSSH2_BANNER only when it is really
        // there (Debian bookworm ships 1.10.0 and leaves it undefined).
        char* banner = nullptr;
        if (libssh2_userauth_banner(bag.session, &banner) == 0 && banner)
            r.banner = QString::fromUtf8(banner);
#endif

        // ── 主机密钥校验：必须早于任何认证请求发出 ──
        size_t hkLen = 0;
        const char* hk = libssh2_session_hostkey(bag.session, &hkLen, nullptr);
        if (!hk || hkLen == 0) {
            r.error.kind = SshError::Kind::HostKeyMismatch;
            r.error.message = QStringLiteral("服务器未提供主机密钥");
            return r;
        }
        const QByteArray keyBlob(hk, int(hkLen));
        // 算法名必须取自 blob 首字段（SshKnownHosts::verify 已解析），不能用
        // libssh2 的 hostkey type 枚举：rsa-sha2-256/512 证书在枚举里只有 RSA，
        // 映射成 "ssh-rsa" 后与表里的真实算法名永远对不上，每轮连接都报 Mismatch。
        QString keyAlg;
        const SshKnownHosts::Decision decision =
            SshKnownHosts::verify(prof.host, port, keyBlob, &keyAlg);
        if (decision != SshKnownHosts::Decision::Trusted) {
            r.error.kind = decision == SshKnownHosts::Decision::Unknown
                ? SshError::Kind::HostKeyUnknown : SshError::Kind::HostKeyMismatch;
            r.error.hostKeyFingerprint = SshKnownHosts::fingerprint(keyBlob);
            r.error.hostKeyType = keyAlg;
            r.error.message = decision == SshKnownHosts::Decision::Unknown
                ? QStringLiteral("首次连接该主机，请确认指纹")
                : QStringLiteral("主机密钥与已记录的不一致，已拒绝连接");
            // Unknown 与 Mismatch 都留一份"待确认"：服务器重装密钥是真实场景，
            // 只允许信任首次见到的话，那种主机永远连不上，用户只能去删文件。
            // 区分两者的责任在 UI（Mismatch 要用最强硬的措辞）。
            {
                QMutexLocker lk(&_pendingHostKeyMutex);
                _pendingHostKey.blob = keyBlob;
                _pendingHostKey.type = r.error.hostKeyType;
                _pendingHostKey.fingerprint = r.error.hostKeyFingerprint;
            }
            return r;   // 未认证就断开：凭据一个字节都不发出去
        }

        const QByteArray userBa = prof.user.toUtf8();
        const QByteArray secretBa = prof.secret.toUtf8();
        if (prof.auth == SshAuthKind::PublicKey) {
            QString pubPath;
            const QString& privPath = prof.privateKeyPath;
            if (QFileInfo::exists(privPath + QStringLiteral(".pub")))
                pubPath = privPath + QStringLiteral(".pub");
            const QByteArray pubBa = pubPath.toUtf8();
            const QByteArray privBa = privPath.toUtf8();
            const int arc = libssh2_userauth_publickey_fromfile_ex(
                bag.session, userBa.constData(), unsigned(userBa.size()),
                pubBa.isEmpty() ? nullptr : pubBa.constData(),
                privBa.isEmpty() ? nullptr : privBa.constData(),
                secretBa.isEmpty() ? nullptr : secretBa.constData());
            if (arc != 0) {
                r.error = sessionError(bag.session,
                                       QStringLiteral("公钥认证失败（%1）").arg(privPath));
                if (r.error.kind == SshError::Kind::Protocol)
                    r.error.kind = SshError::Kind::Auth;
                r.error.message += QStringLiteral(
                    "。带口令的 OpenSSH 新格式私钥在 WinCNG 后端下可能不受支持，"
                    "可改用 PEM 格式私钥，或改走密码认证。");
                return r;
            }
        } else {
            const bool byPassword = libssh2_userauth_password_ex(
                bag.session, userBa.constData(), unsigned(userBa.size()),
                secretBa.constData(), unsigned(secretBa.size()), nullptr) == 0;
            bool byKbdInteractive = false;
            if (!byPassword) {
                // 不少服务器只放开 keyboard-interactive（密码走挑战/应答通道），
                // 只试 "password" 方法会让这类正常配置连不上，故补一次。
                // 口令指针经 session abstract 交给回调（回调签名里没有 context 参数）。
                *libssh2_session_abstract(bag.session) = const_cast<QByteArray*>(&secretBa);
                byKbdInteractive = libssh2_userauth_keyboard_interactive_ex(
                    bag.session, userBa.constData(), unsigned(userBa.size()),
                    answerWithSavedPassword) == 0;
            }
            if (!byPassword && !byKbdInteractive) {
                r.error = sessionError(bag.session, QStringLiteral("认证失败，请检查用户名与密码"));
                if (r.error.kind == SshError::Kind::Protocol)
                    r.error.kind = SshError::Kind::Auth;
                return r;
            }
        }

        if (!libssh2_userauth_authenticated(bag.session)) {
            r.error.kind = SshError::Kind::Auth;
            r.error.message = QStringLiteral("认证未完成");
            return r;
        }

        if (role == Role::FileSystem) {
            bag.sftp = libssh2_sftp_init(bag.session);
            if (!bag.sftp) {
                r.error = sessionError(bag.session,
                    QStringLiteral("SFTP 子系统启动失败（服务器可能未安装 sftp-server）"));
                return r;
            }
        }

        bag.committed = true;
        _session = bag.session;
        _sftp = bag.sftp;
        _sock = static_cast<long long>(bag.sock);
        _connected.store(true);
        libssh2_session_set_timeout(bag.session, kIdleTimeoutMs);
        Q_EMIT connectionEstablished(_profile.endpointKey());
        return r;
    });
}

QFuture<SshOpResult> SshClient::shutDown()
{
    return dispatch<SshOpResult>([this]() {
        SshOpResult r;
        teardownLocked();
        r.ok = true;
        return r;
    });
}

QFuture<SshOpResult> SshClient::trustPendingHostKey(const QString& fingerprint)
{
    return dispatch<SshOpResult>([this, fingerprint]() {
        SshOpResult r;
        QByteArray blob;
        QString keyType;
        {
            QMutexLocker lk(&_pendingHostKeyMutex);
            // 只认"上一次握手实际收到的那把"：指纹对不上就说明用户确认的不是它
            // （或者那次尝试已经被新的连接覆盖掉了），此时必须拒绝而不是照写。
            if (_pendingHostKey.blob.isEmpty() || _pendingHostKey.fingerprint != fingerprint) {
                r.error.kind = SshError::Kind::InvalidState;
                r.error.message = QStringLiteral("待确认的主机密钥已失效，请重新连接后核对指纹");
                return r;
            }
            blob = _pendingHostKey.blob;
            keyType = _pendingHostKey.type;
            _pendingHostKey = PendingHostKey();   // 一次性：确认过就作废
        }
        const int port = _profile.port > 0 ? _profile.port : 22;
        r.ok = SshKnownHosts::trust(_profile.host, port, blob, keyType);
        if (!r.ok) {
            r.error.kind = SshError::Kind::Local;
            r.error.message = QStringLiteral("写入 known_hosts 失败：%1").arg(SshKnownHosts::storePath());
        }
        return r;
    });
}

// ──────────────────────────────────────────────────────────────────────
//  远程文件系统
//
//  未连接时不自动重连：静默重连会把"连接已死"伪装成"每个操作都很慢"，
//  调用方（含 AI 工具层）需要立刻拿到 NotConnected 去触发一次显式重连。
// ──────────────────────────────────────────────────────────────────────

QFuture<SshListResult> SshClient::listDir(const QString& path)
{
    return dispatch<SshListResult>([this, path]() {
        SshListResult r;
        if (!_connected.load() || !_sftp) {
            r.error.kind = SshError::Kind::NotConnected;
            r.error.message = QStringLiteral("未连接到 %1").arg(endpointKey());
            return r;
        }
        r = doListDir(static_cast<LIBSSH2_SESSION*>(_session),
                      static_cast<LIBSSH2_SFTP*>(_sftp), path);
        handleFatalResult(r.error);
        return r;
    });
}

QFuture<SshStatResult> SshClient::stat(const QString& path, bool followLink)
{
    return dispatch<SshStatResult>([this, path, followLink]() {
        SshStatResult r;
        if (!_connected.load() || !_sftp) {
            r.error.kind = SshError::Kind::NotConnected;
            r.error.message = QStringLiteral("未连接到 %1").arg(endpointKey());
            return r;
        }
        r = doStat(static_cast<LIBSSH2_SFTP*>(_sftp), path, followLink);
        handleFatalResult(r.error);
        return r;
    });
}

QFuture<SshReadResult> SshClient::readFile(const QString& path, qint64 maxBytes)
{
    return dispatch<SshReadResult>([this, path, maxBytes]() {
        SshReadResult r;
        if (!_connected.load() || !_sftp) {
            r.error.kind = SshError::Kind::NotConnected;
            r.error.message = QStringLiteral("未连接到 %1").arg(endpointKey());
            return r;
        }
        auto* sftp = static_cast<LIBSSH2_SFTP*>(_sftp);
        const QString abs = normRemote(path);
        const QByteArray p = abs.toUtf8();
        LIBSSH2_SFTP_HANDLE* h = libssh2_sftp_open_ex(sftp, p.constData(), unsigned(p.size()),
                                                      LIBSSH2_FXF_READ, 0, LIBSSH2_SFTP_OPENFILE);
        if (!h) {
            r.error = sftpError(sftp, libssh2_session_last_errno(static_cast<LIBSSH2_SESSION*>(_session)),
                                QStringLiteral("无法打开文件 %1").arg(abs));
            return r;
        }
        QByteArray chunk;
        constexpr int kChunk = 256 * 1024;
        chunk.resize(kChunk);
        while (true) {
            const ssize_t n = libssh2_sftp_read(h, chunk.data(), size_t(kChunk));
            if (n > 0) {
                r.data.append(chunk.constData(), int(n));
                if (maxBytes > 0 && r.data.size() >= maxBytes) {
                    if (r.data.size() > maxBytes)
                        r.data.resize(int(maxBytes));   // 收尾分块跨过上限时裁齐
                    // 恰好停在上限：文件可能正好结束也可能还有内容，多探测一个
                    // 字节再下结论——否则 4MiB/20MiB 等整块对齐的文件会被误报
                    // "完整"或一律误报 truncated，AI 工具层会据这个标志分支。
                    char probe = 0;
                    const ssize_t pn = libssh2_sftp_read(h, &probe, 1);
                    if (pn > 0)
                        r.truncated = true;
                    else if (pn < 0 && pn != LIBSSH2_ERROR_EAGAIN)
                        // 阻塞模式下只有真正出错（含 SOCKET_TIMEOUT）才会到这；
                        // EAGAIN 理论上不出现，出现也当作"尚未读到"放行。
                        r.error = sftpError(sftp, int(pn),
                                            QStringLiteral("读取 %1 失败").arg(abs));
                    break;
                }
                continue;
            }
            if (n == 0)
                break;   // EOF：文件在限额内读完，truncated 保持 false
            if (n == LIBSSH2_ERROR_EAGAIN || n == LIBSSH2_ERROR_SOCKET_TIMEOUT) {
                r.error = classifySessionError(int(n), QStringLiteral("读取 %1 超时").arg(abs));
            } else {
                r.error = sftpError(sftp, int(n), QStringLiteral("读取 %1 失败").arg(abs));
            }
            break;
        }
        libssh2_sftp_close_handle(h);
        r.size = r.data.size();
        handleFatalResult(r.error);
        return r;
    });
}

QFuture<SshOpResult> SshClient::writeFile(const QString& path, const QByteArray& data, bool append)
{
    return dispatch<SshOpResult>([this, path, data, append]() {
        SshOpResult r;
        if (!_connected.load() || !_sftp) {
            r.error.kind = SshError::Kind::NotConnected;
            r.error.message = QStringLiteral("未连接到 %1").arg(endpointKey());
            return r;
        }
        r = doWriteFile(static_cast<LIBSSH2_SESSION*>(_session),
                        static_cast<LIBSSH2_SFTP*>(_sftp), path, data, append);
        handleFatalResult(r.error);
        return r;
    });
}

QFuture<SshOpResult> SshClient::makeDirectory(const QString& path, bool createParents)
{
    return dispatch<SshOpResult>([this, path, createParents]() {
        SshOpResult r;
        if (!_connected.load() || !_sftp) {
            r.error.kind = SshError::Kind::NotConnected;
            r.error.message = QStringLiteral("未连接到 %1").arg(endpointKey());
            return r;
        }
        auto* sftp = static_cast<LIBSSH2_SFTP*>(_sftp);
        const QString abs = normRemote(path);
        QStringList targets;
        if (createParents) {
            // 逐级 mkdir，等价于 QDir::mkpath / mkdir -p。
            QString acc;
            const QStringList parts = abs.split(QLatin1Char('/'), Qt::SkipEmptyParts);
            for (const QString& part : parts)
                targets << (acc += QLatin1Char('/') + part);
        } else {
            targets << abs;
        }
        for (const QString& dir : targets) {
            const QByteArray d = dir.toUtf8();
            const int rc = libssh2_sftp_mkdir_ex(sftp, d.constData(), unsigned(d.size()), 0755);
            if (rc == 0)
                continue;
            // 目录已存在视作成功：mkpath 的幂等语义，两个并发写同一目录的调用方
            // 不该有一个报错。
            LIBSSH2_SFTP_ATTRIBUTES attr{};
            if (libssh2_sftp_stat_ex(sftp, d.constData(), unsigned(d.size()),
                                     LIBSSH2_SFTP_STAT, &attr) == 0
                && LIBSSH2_SFTP_S_ISDIR(attr.permissions))
                continue;
            r.error = sftpError(sftp, rc, QStringLiteral("创建目录 %1 失败").arg(dir));
            handleFatalResult(r.error);
            return r;
        }
        r.ok = true;
        return r;
    });
}

QFuture<SshOpResult> SshClient::removePath(const QString& path, bool isDir,
                                          bool recursive, bool isSymlink)
{
    return dispatch<SshOpResult>([this, path, isDir, recursive, isSymlink]() {
        if (!_connected.load() || !_sftp) {
            SshOpResult r;
            r.error.kind = SshError::Kind::NotConnected;
            r.error.message = QStringLiteral("未连接到 %1").arg(endpointKey());
            return r;
        }
        SshOpResult r = doRemove(static_cast<LIBSSH2_SESSION*>(_session),
                                 static_cast<LIBSSH2_SFTP*>(_sftp),
                                 path, isDir, recursive, isSymlink);
        handleFatalResult(r.error);
        return r;
    });
}

QFuture<SshOpResult> SshClient::movePath(const QString& from, const QString& to)
{
    return dispatch<SshOpResult>([this, from, to]() {
        SshOpResult r;
        if (!_connected.load() || !_sftp) {
            r.error.kind = SshError::Kind::NotConnected;
            r.error.message = QStringLiteral("未连接到 %1").arg(endpointKey());
            return r;
        }
        auto* sftp = static_cast<LIBSSH2_SFTP*>(_sftp);
        const QByteArray a = normRemote(from).toUtf8();
        const QByteArray b = normRemote(to).toUtf8();
        const int rc = libssh2_sftp_rename_ex(sftp, a.constData(), unsigned(a.size()),
                                              b.constData(), unsigned(b.size()),
                                              LIBSSH2_SFTP_RENAME_OVERWRITE);
        if (rc != 0) {
            r.error = sftpError(sftp, rc, QStringLiteral("移动 %1 → %2 失败").arg(from, to));
            handleFatalResult(r.error);
            return r;
        }
        r.ok = true;
        return r;
    });
}

QFuture<SshStatResult> SshClient::realPath(const QString& path)
{
    return dispatch<SshStatResult>([this, path]() {
        SshStatResult r;
        if (!_connected.load() || !_sftp) {
            r.error.kind = SshError::Kind::NotConnected;
            r.error.message = QStringLiteral("未连接到 %1").arg(endpointKey());
            return r;
        }
        auto* sftp = static_cast<LIBSSH2_SFTP*>(_sftp);
        const QByteArray p = path.trimmed().toUtf8();
        char resolved[4096];
        const int n = libssh2_sftp_realpath(sftp, p.constData(), resolved, sizeof(resolved));
        if (n <= 0) {
            r.error = sftpError(sftp, libssh2_session_last_errno(static_cast<LIBSSH2_SESSION*>(_session)),
                                QStringLiteral("无法解析路径 %1").arg(path));
            handleFatalResult(r.error);
            return r;
        }
        r.info[QStringLiteral("path")] = QString::fromUtf8(resolved, n);
        return r;
    });
}

// ──────────────────────────────────────────────────────────────────────
//  命令执行
// ──────────────────────────────────────────────────────────────────────

QFuture<SshExecResult> SshClient::execute(const QString& command,
                                          const QByteArray& stdinData,
                                          int timeoutMs)
{
    return dispatch<SshExecResult>([this, command, stdinData, timeoutMs]() {
        SshExecResult r;
        if (!_connected.load() || !_session) {
            r.error.kind = SshError::Kind::NotConnected;
            r.error.message = QStringLiteral("未连接到 %1").arg(endpointKey());
            return r;
        }
        r = doExec(static_cast<LIBSSH2_SESSION*>(_session),
                   static_cast<SshSocket>(_sock),
                   command, stdinData, timeoutMs);
        handleFatalResult(r.error);
        return r;
    });
}
