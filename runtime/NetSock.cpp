// Winsock 传输件实现，见 NetSock.h。超时策略统一用 SO_RCVTIMEO/SO_SNDTIMEO
// （阻塞 socket 上的可移植做法），不引入 IOCP/overlapped —— 运行时每个连接
// 一条线程，量级是"几十个从站"，线程模型足够且比事件循环好读。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include "NetSock.h"

#include <array>
#include <atomic>
#include <chrono>
#include <cstring>
#include <mutex>

namespace ladderapp {
namespace rt {
namespace netsock {

bool Init(std::string& err) {
    static std::once_flag once;
    static int rc = -1;
    static std::string why;
    std::call_once(once, [] {
        WSADATA wsa;
        rc = ::WSAStartup(MAKEWORD(2, 2), &wsa);
        if (rc != 0) why = "WSAStartup 失败（错误码 " + std::to_string(rc) + "）";
    });
    if (rc != 0) {
        err = why;
        return false;
    }
    err.clear();
    return true;
}

std::string LastErr(const char* what) {
    return std::string(what) + " 失败（WSA 错误 " +
           std::to_string(::WSAGetLastError()) + "）";
}

// 置单次超时。timeoutMs <= 0 = 清超时（阻塞到天荒地老，仅用于监听 socket）
static void SetTimeout(std::uintptr_t sock, int timeoutMs) {
    if (sock == TcpClient::kInvalid || timeoutMs <= 0) return;
    const DWORD ms = static_cast<DWORD>(timeoutMs);
    ::setsockopt(static_cast<SOCKET>(sock), SOL_SOCKET, SO_RCVTIMEO,
                 reinterpret_cast<const char*>(&ms), sizeof(ms));
    ::setsockopt(static_cast<SOCKET>(sock), SOL_SOCKET, SO_SNDTIMEO,
                 reinterpret_cast<const char*>(&ms), sizeof(ms));
}

// ---- TcpClient ----
bool TcpClient::Connect(const std::string& host, std::uint16_t port, int timeoutMs) {
    Close();
    err_.clear();
    std::string why;
    if (!Init(why)) {
        err_ = why;
        return false;
    }
    const SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        err_ = LastErr("socket");
        return false;
    }
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = ::htons(port);
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) {
        err_ = "对端 IP '" + host + "' 不是点分十进制";
        ::closesocket(s);
        return false;
    }
    if (::connect(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        err_ = "连接 " + host + ":" + std::to_string(port) + " 失败：" + LastErr("connect");
        ::closesocket(s);
        return false;
    }
    SetTimeout(static_cast<std::uintptr_t>(s), timeoutMs);
    sock_ = static_cast<std::uintptr_t>(s);
    peer_ = host + ":" + std::to_string(port);
    return true;
}

void TcpClient::Close() {
    if (sock_ != kInvalid) {
        const SOCKET s = static_cast<SOCKET>(sock_);
        sock_ = kInvalid;
        ::shutdown(s, SD_BOTH);
        ::closesocket(s);
    }
    peer_.clear();
}

bool TcpClient::Send(const void* data, std::size_t n) {
    if (sock_ == kInvalid || n == 0) return false;
    const SOCKET s = static_cast<SOCKET>(sock_);
    const char* p = static_cast<const char*>(data);
    std::size_t sent = 0;
    while (sent < n) {
        const int k = ::send(s, p + sent, static_cast<int>(n - sent), 0);
        if (k <= 0) {
            err_ = LastErr("send");
            return false;
        }
        sent += static_cast<std::size_t>(k);
    }
    return true;
}

bool TcpClient::ReadSome(std::string& buf, int timeoutMs, std::size_t chunk) {
    if (sock_ == kInvalid) return false;
    const SOCKET s = static_cast<SOCKET>(sock_);
    SetTimeout(sock_, timeoutMs);
    std::string tmp(chunk, '\0');
    const int n = ::recv(s, &tmp[0], static_cast<int>(tmp.size()), 0);
    if (n > 0) {
        buf.append(tmp.data(), static_cast<std::size_t>(n));
        return true;
    }
    if (n == 0) {
        err_ = "对端关闭连接";
        Close();
        return false;
    }
    if (::WSAGetLastError() == WSAETIMEDOUT) {
        err_.clear();
        return true;   // 只读也没读到：不算错，buf 原样
    }
    err_ = LastErr("recv");
    Close();
    return false;
}

bool TcpClient::ReadN(std::size_t n, std::string& out, int timeoutMs) {
    out.clear();
    if (sock_ == kInvalid || n == 0) return false;
    out.reserve(n);
    const bool hasDeadline = timeoutMs > 0;
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(hasDeadline ? timeoutMs : 0);
    std::string chunkBuf;
    while (out.size() < n) {
        int remainMs = timeoutMs;
        if (hasDeadline) {
            const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                                  deadline - std::chrono::steady_clock::now())
                                  .count();
            if (left <= 0) {
                err_ = "接收超时";
                return false;
            }
            remainMs = static_cast<int>(left);
        }
        chunkBuf.clear();
        if (!ReadSome(chunkBuf, remainMs, n - out.size())) {
            out += chunkBuf;
            return false;
        }
        if (!chunkBuf.empty()) {
            out += chunkBuf;
        } else if (hasDeadline && std::chrono::steady_clock::now() >= deadline) {
            err_ = "接收超时";
            return false;
        }
    }
    return true;
}

// ---- TcpListener ----
bool TcpListener::Start(std::uint16_t port, ConnHandler onConn, std::string& err) {
    if (running_.load(std::memory_order_relaxed)) return true;
    if (!Init(err)) return false;
    const SOCKET ls = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ls == INVALID_SOCKET) {
        err = LastErr("socket");
        return false;
    }
    // 同 ModbusServer：SO_EXCLUSIVEADDRUSE 防双实例抢同一个端口
    const BOOL exclusive = 1;
    ::setsockopt(ls, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                 reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = ::htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        err = "绑定端口 " + std::to_string(port) + " 失败：" + LastErr("bind");
        ::closesocket(ls);
        return false;
    }
    if (::listen(ls, 8) == SOCKET_ERROR) {
        err = LastErr("listen");
        ::closesocket(ls);
        return false;
    }
    sockaddr_in bound{};
    int blen = sizeof(bound);
    if (::getsockname(ls, reinterpret_cast<sockaddr*>(&bound), &blen) == 0)
        port_ = ::ntohs(bound.sin_port);
    else
        port_ = port;
    onConn_ = std::move(onConn);
    listenSock_ = static_cast<std::uintptr_t>(ls);
    running_.store(true);
    acceptThread_ = std::thread(&TcpListener::AcceptLoop, this);
    return true;
}

void TcpListener::Stop() {
    if (!running_.exchange(false)) {
        if (acceptThread_.joinable()) acceptThread_.join();
        {
            std::lock_guard<std::mutex> lk(connsMtx_);
            conns_.clear();
        }
        return;
    }
    if (listenSock_ != kInvalid) {
        const SOCKET ls = static_cast<SOCKET>(listenSock_);
        listenSock_ = kInvalid;
        ::shutdown(ls, SD_BOTH);
        ::closesocket(ls);
    }
    if (acceptThread_.joinable()) acceptThread_.join();
    {
        std::lock_guard<std::mutex> lk(connsMtx_);
        for (auto& c : conns_) {
            if (c->sock != kInvalid) {
                const SOCKET s = static_cast<SOCKET>(c->sock);
                c->sock = kInvalid;   // 关闭权转移，防双关
                ::shutdown(s, SD_BOTH);
                ::closesocket(s);
            }
        }
    }
    for (auto& c : conns_)
        if (c->thread.joinable()) c->thread.join();
    {
        std::lock_guard<std::mutex> lk(connsMtx_);
        conns_.clear();
    }
}

int TcpListener::ConnectionCount() const {
    std::lock_guard<std::mutex> lk(connsMtx_);
    return static_cast<int>(conns_.size());
}

void TcpListener::AcceptLoop() {
    const SOCKET ls = static_cast<SOCKET>(listenSock_);
    while (running_.load(std::memory_order_relaxed)) {
        sockaddr_in peerAddr{};
        int plen = sizeof(peerAddr);
        const SOCKET cs = ::accept(ls, reinterpret_cast<sockaddr*>(&peerAddr), &plen);
        if (cs == INVALID_SOCKET) {
            if (!running_.load(std::memory_order_relaxed)) break;
            const int wsaerr = ::WSAGetLastError();
            if (wsaerr == WSAENOTSOCK || wsaerr == WSAEINVAL) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        char ip[INET_ADDRSTRLEN] = {0};
        ::inet_ntop(AF_INET, &peerAddr.sin_addr, ip, sizeof(ip));
        auto conn = std::make_shared<Conn>();
        conn->sock = static_cast<std::uintptr_t>(cs);
        conn->peer = std::string(ip) + ":" + std::to_string(::ntohs(peerAddr.sin_port));
        {
            std::lock_guard<std::mutex> lk(connsMtx_);
            // 回收已结束的连接（finished 置位后才会被 join）
            for (auto it = conns_.begin(); it != conns_.end();) {
                if ((*it)->finished.load()) {
                    if ((*it)->thread.joinable()) (*it)->thread.join();
                    it = conns_.erase(it);
                } else {
                    ++it;
                }
            }
            conns_.push_back(conn);
        }
        if (!onConn_) {
            conn->finished.store(true);
            ::closesocket(cs);
            continue;
        }
        conn->thread = std::thread([this, conn] {
            auto done = [this, conn]() {
                {
                    std::lock_guard<std::mutex> lk(connsMtx_);
                    if (conn->sock != kInvalid) {
                        const SOCKET s = static_cast<SOCKET>(conn->sock);
                        conn->sock = kInvalid;
                        ::shutdown(s, SD_BOTH);
                        ::closesocket(s);
                    }
                }
                conn->finished.store(true);
            };
            try {
                onConn_(static_cast<std::uintptr_t>(conn->sock), conn->peer);
            } catch (...) {
                // 连接处理里抛出的异常只能吞：这里在连接线程里，没有上层能接
            }
            done();
        });
    }
}

// ---- UdpSocket ----
bool UdpSocket::Open(std::uint16_t bindPort, std::string& err) {
    Close();
    if (!Init(err)) return false;
    const SOCKET s = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == INVALID_SOCKET) {
        err = LastErr("socket(UDP)");
        return false;
    }
    if (bindPort != 0) {
        const BOOL reuse = 1;   // UDP 广播/多播应答：允许多进程同时收到
        ::setsockopt(s, SOL_SOCKET, SO_REUSEADDR,
                     reinterpret_cast<const char*>(&reuse), sizeof(reuse));
        sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = ::htons(bindPort);
        addr.sin_addr.s_addr = htonl(INADDR_ANY);
        if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
            err = "绑定 UDP 端口 " + std::to_string(bindPort) + " 失败：" + LastErr("bind");
            ::closesocket(s);
            return false;
        }
    }
    sock_ = static_cast<std::uintptr_t>(s);
    return true;
}

void UdpSocket::Close() {
    if (sock_ != kInvalid) {
        const SOCKET s = static_cast<SOCKET>(sock_);
        sock_ = kInvalid;
        ::closesocket(s);
    }
}

bool UdpSocket::SendTo(const std::string& host, std::uint16_t port,
                       const std::string& data) {
    if (sock_ == kInvalid) return false;
    const SOCKET s = static_cast<SOCKET>(sock_);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = ::htons(port);
    if (::inet_pton(AF_INET, host.c_str(), &addr.sin_addr) != 1) return false;
    const int n = ::sendto(s, data.data(), static_cast<int>(data.size()), 0,
                           reinterpret_cast<sockaddr*>(&addr), sizeof(addr));
    return n == static_cast<int>(data.size());
}

bool UdpSocket::RecvFrom(std::string& buf, int timeoutMs, std::string& host,
                         std::uint16_t& port, std::size_t chunk) {
    if (sock_ == kInvalid) return false;
    const SOCKET s = static_cast<SOCKET>(sock_);
    SetTimeout(sock_, timeoutMs);
    std::string tmp(chunk, '\0');
    sockaddr_in from{};
    int flen = sizeof(from);
    const int n = ::recvfrom(s, &tmp[0], static_cast<int>(tmp.size()), 0,
                             reinterpret_cast<sockaddr*>(&from), &flen);
    if (n <= 0) {
        return ::WSAGetLastError() == WSAETIMEDOUT ? true : false;
    }
    buf.append(tmp.data(), static_cast<std::size_t>(n));
    char ip[INET_ADDRSTRLEN] = {0};
    ::inet_ntop(AF_INET, &from.sin_addr, ip, sizeof(ip));
    host = ip;
    port = ::ntohs(from.sin_port);
    return true;
}

}  // namespace netsock
}  // namespace rt
}  // namespace ladderapp
