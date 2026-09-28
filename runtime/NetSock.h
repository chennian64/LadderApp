#pragma once
// runtime 模块：最小 Winsock 传输件（ModbusServer / DeviceServer 原有逐行复制
// 样式的公共抽取）。只做"字节搬运 + 超时 + 线程管理"，不含任何协议语义 ——
// 协议驱动自己组帧、自己断语义。为什么不复用 ModbusServer：它的 accept 循环与
// 具体 PDU 分发纠缠在一起，抽出来会让"每端口一个监听"这类需求（网口从站、
// CIP 适配器）变成复制粘贴；这里只搬最稳的那半边。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <winsock2.h>
#include <ws2tcpip.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace ladderapp {
namespace rt {
namespace netsock {

// 进程内一次 WSAStartup（退出不 WSACleanup：静态对象析构次序不可控，泄漏
// 一个 socket 库引用比在析构里踩孤儿线程安全）
bool Init(std::string& err);

// 带 WSA 错误码的错误文本
std::string LastErr(const char* what);

// ---- TCP 客户端：连接 + 阻塞收发（收带超时）----
class TcpClient {
public:
    static constexpr std::uintptr_t kInvalid = static_cast<std::uintptr_t>(~0);

    TcpClient() = default;
    ~TcpClient() { Close(); }
    TcpClient(const TcpClient&) = delete;
    TcpClient& operator=(const TcpClient&) = delete;

    // timeoutMs <= 0 表示系统默认（不设 SO_SNDTIMEO/SO_RCVTIMEO）；
    // 失败原因见 Err()
    bool Connect(const std::string& host, std::uint16_t port, int timeoutMs);
    void Close();
    bool Connected() const { return sock_ != kInvalid; }
    const std::string& Peer() const { return peer_; }
    const std::string& Err() const { return err_; }

    bool Send(const void* data, std::size_t n);            // 全发或失败
    bool Send(const std::string& s) { return Send(s.data(), s.size()); }

    // 收一批：收满 chunk、或超时内没新数据、或对端关闭。buf 追加读到的字节。
    bool ReadSome(std::string& buf, int timeoutMs, std::size_t chunk = 4096);
    // 精确读 n 字节（超时或断链返回 false）
    bool ReadN(std::size_t n, std::string& out, int timeoutMs);

private:
    std::uintptr_t sock_ = kInvalid;
    std::string peer_;
    std::string err_;   // 最近一次失败原因（成功时清空）
};

// ---- TCP 监听：accept 线程 + 每连接一个线程（与 ModbusServer 同一并发模型）----
// onConn 在新线程里被调用，返回即该连接结束（实现自己 recv/send）
using ConnHandler = std::function<void(std::uintptr_t sock, const std::string& peer)>;

class TcpListener {
public:
    static constexpr std::uintptr_t kInvalid = static_cast<std::uintptr_t>(~0);

    TcpListener() = default;
    ~TcpListener() { Stop(); }
    TcpListener(const TcpListener&) = delete;
    TcpListener& operator=(const TcpListener&) = delete;

    bool Start(std::uint16_t port, ConnHandler onConn, std::string& err);
    void Stop();  // 幂等：关监听 -> join -> 断全部连接 -> join
    bool Running() const { return running_.load(std::memory_order_relaxed); }
    std::uint16_t Port() const { return port_; }
    // 当前连接数（诊断用：驱动状态行显示"n 个主站在线"）
    int ConnectionCount() const;

private:
    struct Conn {
        std::uintptr_t sock = kInvalid;
        std::string peer;
        std::thread thread;
        std::atomic<bool> finished{false};
    };

    void AcceptLoop();

    std::uintptr_t listenSock_ = kInvalid;
    std::uint16_t port_ = 0;
    std::atomic<bool> running_{false};
    std::thread acceptThread_;
    ConnHandler onConn_;

    mutable std::mutex connsMtx_;
    std::vector<std::shared_ptr<Conn>> conns_;
};

// ---- UDP：非连接收发（CIP ListIdentity 的广播应答、raw 协议用）----
class UdpSocket {
public:
    static constexpr std::uintptr_t kInvalid = static_cast<std::uintptr_t>(~0);

    UdpSocket() = default;
    ~UdpSocket() { Close(); }
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;

    // bindPort = 0 表示只发不收（不绑定）
    bool Open(std::uint16_t bindPort, std::string& err);
    void Close();
    bool IsOpen() const { return sock_ != kInvalid; }
    bool SendTo(const std::string& host, std::uint16_t port, const std::string& data);
    // 从任一对端收；buf 追加读到的字节，host/port 回传来源。超时返回 false。
    bool RecvFrom(std::string& buf, int timeoutMs, std::string& host,
                  std::uint16_t& port, std::size_t chunk = 4096);

private:
    std::uintptr_t sock_ = kInvalid;
};

}  // namespace netsock
}  // namespace rt
}  // namespace ladderapp
