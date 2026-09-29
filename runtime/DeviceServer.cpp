// DeviceServer 实现：Winsock 监听 + LA1 帧解析 + 服务分发到 RuntimeEngine。
// 服务语义按 IEC 61131-5 划分（详见 DeviceServer.h / DeviceProtocol.hpp）。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601  // GetIpForwardTable2 / inet_ntop 需要 Vista+
#endif

#include "DeviceServer.h"

// winsock2 必须先于 windows.h（否则报 SECURITY_ATTRIBUTES 未定义）
#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <memory>
#include <sstream>

#include "ladderapp/common/IrModel.hpp"  // FormatIecValueText（强制表的排版文本）
#include "ModbusMap.h"
#include "ModbusServer.h"
#include "OpcUaServer.h"
#include "RuntimeEngine.h"

namespace ladderapp {
namespace rt {

namespace {

using proto::json;

// ---- Winsock 一次性初始化（进程内共享，退出时不 WSACleanup） ----
bool EnsureWinsock(std::string& err) {
    static std::once_flag once;
    static int rc = -1;
    std::call_once(once, [] {
        WSADATA wsa;
        rc = ::WSAStartup(MAKEWORD(2, 2), &wsa);
    });
    if (rc != 0) {
        err = "WSAStartup 失败（错误码 " + std::to_string(rc) + "）";
        return false;
    }
    return true;
}

std::string WsaErr(const char* what) {
    return std::string(what) + " 失败（WSA 错误 " +
           std::to_string(::WSAGetLastError()) + "）";
}

bool SendAll(SOCKET s, const std::string& bytes) {
    std::size_t sent = 0;
    while (sent < bytes.size()) {
        const int n = ::send(s, bytes.data() + sent,
                             static_cast<int>(bytes.size() - sent), 0);
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

// ---- 时间 ----
std::string FormatIso(const SYSTEMTIME& st) {
    char b[32];
    std::snprintf(b, sizeof(b), "%04u-%02u-%02uT%02u:%02u:%02u", st.wYear,
                  st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return b;
}

std::string IsoNowLocal() {
    SYSTEMTIME st;
    ::GetLocalTime(&st);
    return FormatIso(st);
}

// 解析 "YYYY-MM-DDTHH:MM:SS" 或 "YYYY-MM-DD HH:MM:SS"（本地时间）
bool ParseLocalIso(const std::string& s, SYSTEMTIME& out) {
    int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0;
    int got = std::sscanf(s.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &d, &h,
                          &mi, &se);
    if (got != 6)
        got = std::sscanf(s.c_str(), "%4d-%2d-%2d %2d:%2d:%2d", &y, &mo, &d, &h,
                          &mi, &se);
    if (got != 6) return false;
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || se > 60)
        return false;
    out = SYSTEMTIME{};
    out.wYear = static_cast<WORD>(y);
    out.wMonth = static_cast<WORD>(mo);
    out.wDay = static_cast<WORD>(d);
    out.wHour = static_cast<WORD>(h);
    out.wMinute = static_cast<WORD>(mi);
    out.wSecond = static_cast<WORD>(se);
    return true;
}

long long EpochMsNow() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::system_clock::now().time_since_epoch())
        .count();
}

std::string WideToUtf8(const wchar_t* w) {
    if (w == nullptr || *w == L'\0') return {};
    const int n = ::WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr,
                                        nullptr);
    if (n <= 1) return {};
    std::string out(static_cast<std::size_t>(n), '\0');  // 含结尾 NUL 的容量
    ::WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), n, nullptr, nullptr);
    out.pop_back();  // 去掉结尾 NUL
    return out;
}

// UTF-8 -> UTF-16（netsh 的网口友好名可能是中文，按字节拉宽会乱码）
std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int n = ::MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    if (n <= 1) return {};
    std::wstring out(static_cast<std::size_t>(n), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, out.data(), n);
    out.pop_back();
    return out;
}

// ---- 网络配置查询（IP 助手 API；设备管理器"网络"组读取） ----
struct NetAdapter {
    unsigned index = 0;
    std::string name;     // 友好名（netsh 的 name= 用它，如"以太网"）
    std::string mac;      // "AA:BB:CC:DD:EE:FF"
    std::string ip;       // IPv4
    std::string mask;     // 子网掩码
    std::string gateway;  // 默认网关（无则空）
    bool dhcp = false;
    bool up = false;
};

std::string PrefixToMask(unsigned prefix) {
    if (prefix > 32) prefix = 32;
    const std::uint32_t m = prefix == 0 ? 0u : (0xFFFFFFFFu << (32 - prefix));
    char b[20];
    std::snprintf(b, sizeof(b), "%u.%u.%u.%u", (m >> 24) & 0xFF,
                  (m >> 16) & 0xFF, (m >> 8) & 0xFF, m & 0xFF);
    return b;
}

std::vector<NetAdapter> QueryAdapters(std::string& err) {
    std::vector<NetAdapter> out;
    ULONG sz = 15000;
    std::vector<char> buf(sz);
    auto* addrs = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
    ULONG rc = ::GetAdaptersAddresses(
        AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                     GAA_FLAG_SKIP_DNS_SERVER,
        nullptr, addrs, &sz);
    if (rc == ERROR_BUFFER_OVERFLOW) {
        buf.assign(static_cast<std::size_t>(sz), '\0');
        addrs = reinterpret_cast<IP_ADAPTER_ADDRESSES*>(buf.data());
        rc = ::GetAdaptersAddresses(
            AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST |
                         GAA_FLAG_SKIP_DNS_SERVER,
            nullptr, addrs, &sz);
    }
    if (rc != NO_ERROR) {
        err = "GetAdaptersAddresses 失败（错误码 " + std::to_string(rc) + "）";
        return out;
    }

    // 默认网关：默认路由表里 Destination=0.0.0.0/0 且 metric 最小的 NextHop
    std::map<unsigned, std::pair<int, std::string>> gws;
    PMIB_IPFORWARD_TABLE2 fwd = nullptr;
    if (::GetIpForwardTable2(AF_INET, &fwd) == NO_ERROR) {
        for (DWORD i = 0; i < fwd->NumEntries; ++i) {
            const MIB_IPFORWARD_ROW2& e = fwd->Table[i];
            if (e.DestinationPrefix.Prefix.si_family != AF_INET ||
                e.DestinationPrefix.PrefixLength != 0 ||
                e.NextHop.si_family != AF_INET)
                continue;
            char ip[INET_ADDRSTRLEN] = {0};
            ::inet_ntop(AF_INET, &e.NextHop.Ipv4.sin_addr, ip, sizeof(ip));
            auto it = gws.find(e.InterfaceIndex);
            if (it == gws.end() || e.Metric < it->second.first)
                gws[e.InterfaceIndex] = {static_cast<int>(e.Metric), ip};
        }
        ::FreeMibTable(fwd);
    }

    for (auto* a = addrs; a != nullptr; a = a->Next) {
        NetAdapter na;
        na.index = a->IfIndex;
        na.name = WideToUtf8(a->FriendlyName);
        char mac[32] = {0};
        for (USHORT i = 0; i < a->PhysicalAddressLength && i < 8; ++i)
            std::snprintf(mac + i * 3, sizeof(mac) - i * 3, "%s%02X",
                          i ? ":" : "", a->PhysicalAddress[i]);
        na.mac = mac;
        na.dhcp = a->Dhcpv4Enabled != 0;
        na.up = a->OperStatus == IfOperStatusUp;
        for (auto* u = a->FirstUnicastAddress; u != nullptr; u = u->Next) {
            if (u->Address.lpSockaddr == nullptr ||
                u->Address.lpSockaddr->sa_family != AF_INET)
                continue;
            const auto* sa =
                reinterpret_cast<const sockaddr_in*>(u->Address.lpSockaddr);
            char ip[INET_ADDRSTRLEN] = {0};
            ::inet_ntop(AF_INET, &sa->sin_addr, ip, sizeof(ip));
            na.ip = ip;
            na.mask = PrefixToMask(u->OnLinkPrefixLength);
            break;  // 取首个 IPv4 地址
        }
        const auto gw = gws.find(na.index);
        if (gw != gws.end()) na.gateway = gw->second.second;
        if (na.ip.empty()) continue;  // 无 IPv4 的网口不列出
        out.push_back(na);
    }
    return out;
}

std::string DeviceSerial() {
    std::string err;
    for (const auto& a : QueryAdapters(err)) {
        if (a.mac.empty()) continue;
        std::string compact;
        for (char c : a.mac)
            if (c != ':') compact.push_back(c);
        return "LA-" + compact;
    }
    return "LA-NOMAC";
}

// ---- 执行外部命令（写网络配置用 netsh；需要管理员权限，失败如实回报） ----
bool RunHiddenCommand(const std::wstring& cmd, DWORD timeoutMs,
                      DWORD& exitCode, std::string& output, std::string& err) {
    SECURITY_ATTRIBUTES sa{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
    HANDLE rd = nullptr, wr = nullptr;
    if (!::CreatePipe(&rd, &wr, &sa, 0)) {
        err = "CreatePipe 失败（错误码 " + std::to_string(::GetLastError()) + "）";
        return false;
    }
    ::SetHandleInformation(rd, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = wr;
    si.hStdError = wr;
    PROCESS_INFORMATION pi{};
    std::wstring mutableCmd = cmd;
    const BOOL ok = ::CreateProcessW(nullptr, mutableCmd.data(), nullptr, nullptr,
                                     TRUE, CREATE_NO_WINDOW, nullptr, nullptr,
                                     &si, &pi);
    ::CloseHandle(wr);
    if (!ok) {
        err = "CreateProcess 失败（错误码 " + std::to_string(::GetLastError()) + "）";
        ::CloseHandle(rd);
        return false;
    }

    // 边等边排空管道：输出超过管道缓冲区时子进程不能被写阻塞
    std::string buf;
    char tmp[1024];
    DWORD waited = 0;
    for (;;) {
        const DWORD st = ::WaitForSingleObject(pi.hProcess, 50);
        DWORD avail = 0;
        if (::PeekNamedPipe(rd, nullptr, 0, nullptr, &avail, nullptr) && avail > 0) {
            DWORD got = 0;
            if (::ReadFile(rd, tmp, static_cast<DWORD>(sizeof(tmp)), &got, nullptr) &&
                got > 0)
                buf.append(tmp, got);
        }
        if (st == WAIT_OBJECT_0) break;
        if ((waited += 50) >= timeoutMs) {
            ::TerminateProcess(pi.hProcess, 1);
            ::WaitForSingleObject(pi.hProcess, 2000);
            err = "命令执行超时（" + std::to_string(timeoutMs) + " ms）";
            break;
        }
    }
    ::GetExitCodeProcess(pi.hProcess, &exitCode);
    ::CloseHandle(pi.hThread);
    ::CloseHandle(pi.hProcess);
    ::CloseHandle(rd);
    // netsh 输出是本地代码页（GBK），按 UTF-8 转不过来就不猜编码，原样保留
    output = buf;
    return true;
}

std::string QuoteNetshName(const std::string& name) {
    std::string out;
    for (char c : name)
        if (c != '"' && c != '\r' && c != '\n') out.push_back(c);
    return out;
}

const char* StateCode(RunState s) {
    switch (s) {
        case RunState::Running: return "run";
        case RunState::Paused:  return "pause";
        case RunState::Stopped: return "stop";
    }
    return "stop";
}

}  // namespace

// ===========================================================================
// DeviceSettings
// ===========================================================================
json DeviceSettings::ToJson() const {
    return json{
        {"stopOnConfigError", stopOnConfigError},
        {"stopOnSystemError", stopOnSystemError},
        {"stopOnFlashError", stopOnFlashError},
        {"stopOnSdError", stopOnSdError},
        {"powerFailSave", powerFailSave},
        {"timeZone", timeZone},
    };
}

DeviceSettings DeviceSettings::FromJson(const nlohmann::json& j) {
    DeviceSettings s;
    if (!j.is_object()) return s;
    s.stopOnConfigError = j.value("stopOnConfigError", s.stopOnConfigError);
    s.stopOnSystemError = j.value("stopOnSystemError", s.stopOnSystemError);
    s.stopOnFlashError = j.value("stopOnFlashError", s.stopOnFlashError);
    s.stopOnSdError = j.value("stopOnSdError", s.stopOnSdError);
    s.powerFailSave = j.value("powerFailSave", s.powerFailSave);
    s.timeZone = j.value("timeZone", s.timeZone);
    return s;
}

std::string DeviceSettings::DefaultPath() { return "device_settings.json"; }

bool DeviceSettings::Load(const std::string& path, std::string* err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) return false;  // 首次运行：无文件 = 保持默认值，不算错误
    std::stringstream ss;
    ss << f.rdbuf();
    const json j = json::parse(ss.str(), nullptr, false);
    if (j.is_discarded()) {
        if (err != nullptr) *err = "设备设置文件解析失败: " + path;
        return false;
    }
    *this = FromJson(j);
    return true;
}

bool DeviceSettings::Save(const std::string& path, std::string* err) const {
    std::ofstream f(path, std::ios::binary | std::ios::trunc);
    if (!f) {
        if (err != nullptr) *err = "无法写入设备设置文件: " + path;
        return false;
    }
    f << ToJson().dump(2) << "\n";
    return true;
}

// ===========================================================================
// DeviceServer
// ===========================================================================
DeviceServer::DeviceServer(RuntimeEngine& engine) : engine_(engine) {}

DeviceServer::~DeviceServer() { Stop(); }

bool DeviceServer::Start(std::uint16_t port, std::string& err) {
    if (running_.load()) {
        err = "设备服务已在运行";
        return false;
    }
    if (!EnsureWinsock(err)) return false;

    const SOCKET ls = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ls == INVALID_SOCKET) {
        err = WsaErr("socket");
        return false;
    }
    // SO_EXCLUSIVEADDRUSE：Windows 上的 SO_REUSEADDR 允许第二个进程强绑同一
    // 端口（连接归属不定、端口可被本机任意进程抢占），必须用互斥绑定。
    // 代价：进程退出后若有本端先关的 TIME_WAIT 连接，约 4 分钟内重绑可能
    // 报 WSAEADDRINUSE —— 对长跑的服务这是可接受的取舍。
    BOOL exclusive = 1;
    ::setsockopt(ls, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                 reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = ::htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) ==
        SOCKET_ERROR) {
        err = "绑定端口 " + std::to_string(port) + " 失败：" + WsaErr("bind");
        ::closesocket(ls);
        return false;
    }
    if (::listen(ls, 8) == SOCKET_ERROR) {
        err = WsaErr("listen");
        ::closesocket(ls);
        return false;
    }
    sockaddr_in bound{};
    int blen = sizeof(bound);
    if (::getsockname(ls, reinterpret_cast<sockaddr*>(&bound), &blen) == 0)
        port_ = ::ntohs(bound.sin_port);

    listenSock_ = static_cast<std::uintptr_t>(ls);
    running_.store(true);
    startedAt_ = std::chrono::steady_clock::now();

    // 设备设置（掉电保存参数）：文件缺失=首次运行，保持默认
    std::string serr;
    if (!settings_.Load(DeviceSettings::DefaultPath(), &serr) && !serr.empty())
        engine_.Log("设备服务: " + serr);

    acceptThread_ = std::thread(&DeviceServer::AcceptLoop, this);
    engine_.Log("设备服务已启动: TCP 0.0.0.0:" + std::to_string(port_) +
                "（LA1 v" + std::to_string(proto::kVersion) + "，上位机可连接）");
    return true;
}

void DeviceServer::Stop() {
    if (!running_.exchange(false)) {
        // Start 从未成功：仍需回收可能残留的半初始化资源
        if (acceptThread_.joinable()) acceptThread_.join();
        return;
    }
    // 1) 关监听：accept 立即返回，accept 线程退出
    if (listenSock_ != static_cast<std::uintptr_t>(~0)) {
        const SOCKET ls = static_cast<SOCKET>(listenSock_);
        listenSock_ = static_cast<std::uintptr_t>(~0);
        ::shutdown(ls, SD_BOTH);
        ::closesocket(ls);
    }
    if (acceptThread_.joinable()) acceptThread_.join();

    // 2) 断全部客户端：各 ClientLoop 的 recv 失败 -> 自己退出并关 socket
    {
        std::lock_guard<std::mutex> lk(clientsMtx_);
        for (auto& c : conns_) {
            if (c->sock != static_cast<std::uintptr_t>(~0)) {
                const SOCKET s = static_cast<SOCKET>(c->sock);
                c->sock = static_cast<std::uintptr_t>(~0);  // 关闭权转移，防双关
                ::shutdown(s, SD_BOTH);
                ::closesocket(s);
            }
        }
    }
    for (auto& c : conns_)
        if (c->thread.joinable()) c->thread.join();
    {
        std::lock_guard<std::mutex> lk(clientsMtx_);
        conns_.clear();
    }
    engine_.Log("设备服务已停止");
}

void DeviceServer::AcceptLoop() {
    const SOCKET ls = static_cast<SOCKET>(listenSock_);
    while (running_.load(std::memory_order_relaxed)) {
        sockaddr_in peerAddr{};
        int plen = sizeof(peerAddr);
        const SOCKET cs = ::accept(ls, reinterpret_cast<sockaddr*>(&peerAddr),
                                   &plen);
        if (cs == INVALID_SOCKET) {
            // 监听套接字已被 Stop 关闭（句柄失效/已关）→ 正常退出；
            // 其余错误（如客户端 connect 后立即 RST 的 WSAECONNRESET）是
            // 瞬时的：记日志、稍候重试，绝不能 break——否则 running_ 仍为
            // true 但服务对新连接永久失联。
            if (!running_.load(std::memory_order_relaxed))
                break;
            const int wsaerr = ::WSAGetLastError();
            if (wsaerr == WSAENOTSOCK || wsaerr == WSAEINVAL)
                break;   // 监听套接字已关（Stop 关闭后的典型错误码）
            engine_.Log("设备服务: " + WsaErr("accept"));
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        char ip[INET_ADDRSTRLEN] = {0};
        ::inet_ntop(AF_INET, &peerAddr.sin_addr, ip, sizeof(ip));
        const std::string peer =
            std::string(ip) + ":" + std::to_string(::ntohs(peerAddr.sin_port));

        // 本端（服务端）地址：GetMap 里拼 OPC UA 端点用 —— 上位机要回连的是
        // runtime 所在的 IP，而不是上位机自己的 IP，所以不能用 peer
        char localIp[INET_ADDRSTRLEN] = {0};
        sockaddr_in la{};
        int lalen = sizeof(la);
        if (::getsockname(cs, reinterpret_cast<sockaddr*>(&la), &lalen) == 0)
            ::inet_ntop(AF_INET, &la.sin_addr, localIp, sizeof(localIp));

        auto conn = std::make_shared<ClientConn>();
        conn->sock = static_cast<std::uintptr_t>(cs);
        conn->peer = peer;
        conn->localIp = localIp;
        {
            std::lock_guard<std::mutex> lk(clientsMtx_);
            // 回收上一轮已结束的连接（std::thread 完成后仍 joinable，须 join 才能析构）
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
        engine_.Log("设备服务: 上位机接入 " + peer);
        conn->thread = std::thread(&DeviceServer::ClientLoop, this, conn);
    }
}

void DeviceServer::ClientLoop(std::shared_ptr<ClientConn> conn) {
    const SOCKET s = static_cast<SOCKET>(conn->sock);
    proto::FrameReader reader;
    char buf[8192];

    // 负载解析 + 服务分发（JSON 解析失败必须兜底成错误应答，不能把异常抛出线程）
    auto handle = [this, &conn](const proto::Frame& f) -> json {
        json req = json::object();
        try {
            req = f.payload.empty() ? json::object()
                                    : json::parse(f.payload);
        } catch (const std::exception& ex) {
            engine_.Log(std::string("设备服务: 请求负载不是合法 JSON：") +
                        ex.what());
            return proto::MakeErr(proto::kBadRequest, "负载不是合法 JSON");
        }
        if (!req.is_object())
            return proto::MakeErr(proto::kBadRequest, "负载必须是 JSON 对象");
        return Dispatch(static_cast<proto::Service>(f.service), req, conn->peer,
                        conn->localIp);
    };

    bool alive = true;
    while (alive) {
        const int n = ::recv(s, buf, sizeof(buf), 0);
        if (n <= 0) break;  // 对端关闭 / Stop() 主动断开
        reader.Feed(buf, static_cast<std::size_t>(n));

        for (;;) {
            proto::Frame frame;
            const auto r = reader.Next(frame);
            if (r == proto::FrameReader::Result::NeedMore) break;
            if (r == proto::FrameReader::Result::Error) {
                engine_.Log("设备服务: 协议错误，断开连接：" + reader.Error());
                SendAll(s, proto::Frame::Make(
                                proto::Service::Error, 0,
                                proto::MakeErr(proto::kProtocol, reader.Error()))
                                .Encode());
                alive = false;
                break;
            }
            const json reply = handle(frame);
            if (!SendAll(s, proto::Frame::Make(
                                static_cast<proto::Service>(frame.service),
                                frame.seq, reply)
                                .Encode())) {
                alive = false;
                break;
            }
        }
    }
    {
        std::lock_guard<std::mutex> lk(clientsMtx_);
        if (conn->sock != static_cast<std::uintptr_t>(~0)) {
            const SOCKET own = static_cast<SOCKET>(conn->sock);
            conn->sock = static_cast<std::uintptr_t>(~0);
            ::shutdown(own, SD_BOTH);
            ::closesocket(own);
        }
    }
    conn->finished.store(true);
}

// ---------------------------------------------------------------------------
// 服务分发
// ---------------------------------------------------------------------------
proto::json DeviceServer::Dispatch(proto::Service svc, const proto::json& req,
                                   const std::string& peer,
                                   const std::string& localIp) {
    try {
        switch (svc) {
            case proto::Service::Hello:       return SvcHello(req, peer);
            case proto::Service::Ping: {
                json body = proto::MakeOk();
                if (req.contains("echo")) body["echo"] = req["echo"];
                body["serverTime"] = IsoNowLocal();
                body["uptimeMs"] = std::chrono::duration_cast<
                                       std::chrono::milliseconds>(
                                       std::chrono::steady_clock::now() -
                                       startedAt_)
                                       .count();
                return body;
            }
            case proto::Service::GetState:    return SvcGetState();
            case proto::Service::SetState:    return SvcSetState(req);
            case proto::Service::GetVars:     return SvcGetVars(req);
            case proto::Service::SetVars:     return SvcSetVars(req);
            case proto::Service::ForceVars:   return SvcForceVars(req);
            case proto::Service::ReleaseForce: return SvcReleaseForce(req);
            case proto::Service::GetForces:   return SvcGetForces();
            case proto::Service::GetTime:     return SvcGetTime();
            case proto::Service::SetTime:     return SvcSetTime(req);
            case proto::Service::GetNet:      return SvcGetNet();
            case proto::Service::SetNet:      return SvcSetNet(req);
            case proto::Service::Identify:    return SvcIdentify(peer);
            case proto::Service::GetSettings: return SvcGetSettings();
            case proto::Service::SetSettings: return SvcSetSettings(req);
            case proto::Service::GetApp:      return SvcGetApp();
            case proto::Service::GetLog:      return SvcGetLog(req);
            case proto::Service::GetMap:      return SvcGetMap(peer, localIp);
            case proto::Service::GetMemory:   return SvcGetMemory();
            default: {
                char hex[8];
                std::snprintf(hex, sizeof(hex), "%04X",
                              static_cast<unsigned>(svc));
                return proto::MakeErr(proto::kUnsupported,
                                      std::string("未知服务码 0x") + hex);
            }
        }
    } catch (const std::exception& ex) {
        engine_.Log(std::string("设备服务: 处理 ") +
                    proto::ServiceName(svc) + " 异常：" + ex.what());
        return proto::MakeErr(proto::kInternal,
                              std::string("服务端异常: ") + ex.what());
    }
}

proto::json DeviceServer::StateBody() {
    json s;
    const RunState st = engine_.State();
    s["state"] = StateCode(st);
    s["stateName"] = StateName(st);
    s["loaded"] = engine_.Loaded();
    s["fake"] = engine_.FakeMode();
    s["cycleUs"] = engine_.EffectiveCycleUs();
    s["project"] = engine_.ProjectPath();
    s["pouCount"] = engine_.Loaded() ? engine_.Project().pous.size() : 0;
    s["uptimeMs"] = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - startedAt_)
                        .count();
    return s;
}

proto::json DeviceServer::SvcHello(const proto::json& req,
                                    const std::string& peer) {
    json body = proto::MakeOk();
    body["protocol"] = json{{"name", "LA1"}, {"version", proto::kVersion}};
    body["device"] = json{
        {"vendor", "LadderApp"},
        {"product", "LadderRuntime"},
        {"model", "LA-RT1"},
        {"serial", DeviceSerial()},
        {"hardware", "x64"},
        {"firmware", kRuntimeVersion},
        {"runtime", kRuntimeVersion},
    };
    body["capabilities"] = json::array(
        {proto::ServiceName(proto::Service::Hello),
         proto::ServiceName(proto::Service::Ping),
         proto::ServiceName(proto::Service::GetState),
         proto::ServiceName(proto::Service::SetState),
         proto::ServiceName(proto::Service::GetVars),
         proto::ServiceName(proto::Service::SetVars),
         proto::ServiceName(proto::Service::ForceVars),
         proto::ServiceName(proto::Service::ReleaseForce),
         proto::ServiceName(proto::Service::GetForces),
         proto::ServiceName(proto::Service::GetTime),
         proto::ServiceName(proto::Service::SetTime),
         proto::ServiceName(proto::Service::GetNet),
         proto::ServiceName(proto::Service::SetNet),
         proto::ServiceName(proto::Service::Identify),
         proto::ServiceName(proto::Service::GetSettings),
         proto::ServiceName(proto::Service::SetSettings),
         proto::ServiceName(proto::Service::GetApp),
         proto::ServiceName(proto::Service::GetLog),
         proto::ServiceName(proto::Service::GetMap),
         proto::ServiceName(proto::Service::GetMemory)});
    body["server"] = json{{"peer", peer}, {"port", port_}};
    body["state"] = StateBody();
    if (req.contains("client")) body["client"] = req["client"];
    engine_.Log("设备服务: 上位机握手 " + peer +
                (engine_.Loaded() ? "（工程已装载）" : "（工程未装载）"));
    return body;
}

proto::json DeviceServer::SvcGetState() {
    // 与 Hello 一致：状态对象嵌在 "state" 下（SetState 的 "state" 是字符串码）
    proto::json body;
    body["state"] = StateBody();
    return proto::MakeOk(std::move(body));
}

proto::json DeviceServer::SvcSetState(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded,
                              "工程未装载，无法切换运行状态");
    const std::string want =
        req.value("state", std::string());  // run/pause/stop（容忍全称）
    RunState target;
    if (want == "run" || want == "running" || want == "start")
        target = RunState::Running;
    else if (want == "pause" || want == "paused")
        target = RunState::Paused;
    else if (want == "stop" || want == "stopped")
        target = RunState::Stopped;
    else
        return proto::MakeErr(proto::kBadRequest,
                              "state 必须是 run/pause/stop（收到 '" + want +
                                  "'）");
    engine_.SetState(target);
    json body = proto::MakeOk();
    body["state"] = StateCode(target);
    return body;
}

proto::json DeviceServer::SvcGetVars(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载，无变量表");
    const auto all = engine_.VarsSnapshot();
    json vars = json::object();
    if (req.contains("names") && req["names"].is_array()) {
        for (const auto& n : req["names"]) {
            if (!n.is_string()) continue;
            const std::string name = n.get<std::string>();
            const auto it = all.find(name);
            if (it != all.end()) vars[name] = it->second;
        }
    } else {
        for (const auto& kv : all) vars[kv.first] = kv.second;
    }
    json body = proto::MakeOk();
    body["vars"] = vars;
    body["count"] = vars.size();
    return body;
}

proto::json DeviceServer::SvcSetVars(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载，无变量表");
    if (!req.contains("vars") || !req["vars"].is_object())
        return proto::MakeErr(proto::kBadRequest,
                              "缺少 vars 对象 {名字: 值}");
    std::map<std::string, long long> values;
    for (auto it = req["vars"].begin(); it != req["vars"].end(); ++it) {
        const json& v = it.value();
        if (v.is_number_integer() || v.is_number_unsigned())
            values[it.key()] = v.get<long long>();
        else if (v.is_boolean())
            values[it.key()] = v.get<bool>() ? 1 : 0;
        else if (v.is_number_float())
            values[it.key()] = static_cast<long long>(v.get<double>());
        else
            return proto::MakeErr(proto::kBadRequest,
                                  "变量 " + it.key() + " 的值必须是数字");
    }
    std::vector<std::string> skipped;
    const std::size_t applied = engine_.SetVars(values, &skipped);
    json body = proto::MakeOk();
    body["applied"] = applied;
    body["skipped"] = skipped;
    if (applied == 0 && !skipped.empty())
        return proto::MakeErr(proto::kBadRequest,
                              "变量不存在: " + skipped.front());
    return body;
}

// ---- 强制三服务（ForceVars / ReleaseForce / GetForces）----
// JSON 值 -> IrValue 的形态判定只有这一处：布尔与整数都是 Int（IEC 的 BOOL 在运行期
// 就是 0/1），带小数点的是 Real，字符串是 Str。"整型槽收小数"这种形态不符不在这里
// 拦，交给 RuntimeEngine::ForceValues 逐条点名原因 —— 判据只有一份。
namespace {
bool JsonToForceValue(const json& v, IrValue& out, std::string& why) {
    if (v.is_boolean()) { out = IrValue(v.get<bool>() ? 1 : 0); return true; }
    if (v.is_number_integer() || v.is_number_unsigned()) { out = IrValue(v.get<long long>()); return true; }
    if (v.is_number_float()) { out = IrValue::FromReal(v.get<double>()); return true; }
    if (v.is_string()) { out = IrValue::FromStr(v.get<std::string>()); return true; }
    why = "值必须是数字、布尔或字符串";
    return false;
}
}  // namespace

proto::json DeviceServer::SvcForceVars(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载，无变量表");
    if (!req.contains("vars") || !req["vars"].is_object())
        return proto::MakeErr(proto::kBadRequest, "缺少 vars 对象 {名字: 值}");
    std::map<std::string, IrValue> values;
    for (auto it = req["vars"].begin(); it != req["vars"].end(); ++it) {
        IrValue v;
        std::string why;
        if (!JsonToForceValue(it.value(), v, why))
            return proto::MakeErr(proto::kBadRequest, "变量 " + it.key() + " 的值不合法：" + why);
        values[it.key()] = std::move(v);
    }
    if (values.empty())
        return proto::MakeErr(proto::kBadRequest, "vars 对象为空，没有要强制的变量");
    std::vector<std::pair<std::string, std::string>> rejected;
    const std::size_t applied = engine_.ForceValues(values, &rejected);
    json body = proto::MakeOk();
    json skips = json::array();
    for (const auto& r : rejected) skips.push_back(json{{"name", r.first}, {"why", r.second}});
    body["applied"] = applied;
    body["skipped"] = skips;
    if (applied == 0) {
        // 一条都没成：错误码之外仍把逐条原因带回（只留第一条文本的话，上位机面对
        // "Ghost 不存在 / N 形态不符"这种两处问题就只能猜）
        json errBody = proto::MakeErr(
            proto::kBadRequest,
            "强制未生效: " + (rejected.empty() ? std::string("没有可强制的变量")
                                                : rejected.front().first + " - " + rejected.front().second));
        errBody["applied"] = applied;
        errBody["skipped"] = skips;
        return errBody;
    }
    return body;
}

proto::json DeviceServer::SvcReleaseForce(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载，无强制表");
    json body = proto::MakeOk();
    if (req.value("all", false)) {
        const std::size_t n = engine_.ReleaseAllForces();
        body["released"] = n;
        body["unknown"] = json::array();
        return body;
    }
    if (!req.contains("names") || !req["names"].is_array())
        return proto::MakeErr(proto::kBadRequest, "缺少 names 数组或 all:true");
    std::size_t released = 0;
    json unknown = json::array();
    for (const auto& n : req["names"]) {
        if (!n.is_string()) continue;
        if (engine_.ReleaseForce(n.get<std::string>())) ++released;
        else unknown.push_back(n);
    }
    body["released"] = released;
    body["unknown"] = unknown;
    return body;
}

proto::json DeviceServer::SvcGetForces() {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载，无强制表");
    const auto forces = engine_.ForceTable();
    const auto types = engine_.VarTypes();
    json arr = json::array();
    for (const auto& kv : forces) {
        const auto vt = types.find(kv.first);
        json item;
        item["name"] = kv.first;
        // 原始值给程序用（与 GetVars 同一形态判读），排版文本给人看
        if (kv.second.IsStr()) item["value"] = kv.second.AsStr();
        else if (kv.second.IsReal()) item["value"] = kv.second.AsReal();
        else item["value"] = kv.second.AsInt();
        item["text"] = FormatIecValueText(kv.second, vt != types.end() ? vt->second : std::string());
        arr.push_back(std::move(item));
    }
    json body = proto::MakeOk();
    body["forces"] = arr;
    body["count"] = forces.size();
    return body;
}

proto::json DeviceServer::SvcGetTime() {
    json body = proto::MakeOk();
    body["dateTime"] = IsoNowLocal();
    body["epochMs"] = EpochMsNow();
    body["uptimeMs"] = std::chrono::duration_cast<std::chrono::milliseconds>(
                           std::chrono::steady_clock::now() - startedAt_)
                           .count();
    body["timeZone"] = SettingsSnapshot().timeZone;
    return body;
}

proto::json DeviceServer::SvcSetTime(const proto::json& req) {
    const std::string text =
        req.value("dateTime", std::string());  // 本地时间 ISO 文本
    SYSTEMTIME local{};
    if (!ParseLocalIso(text, local))
        return proto::MakeErr(
            proto::kBadRequest,
            "dateTime 格式须为 YYYY-MM-DDTHH:MM:SS（本地时间），收到 '" + text +
                "'");
    SYSTEMTIME utc{};
    if (::TzSpecificLocalTimeToSystemTime(nullptr, &local, &utc) == FALSE)
        return proto::MakeErr(proto::kInternal, "本地时间转换 UTC 失败");
    if (::SetSystemTime(&utc) == FALSE) {
        const DWORD e = ::GetLastError();
        return proto::MakeErr(
            proto::kPermission,
            "设置系统时间失败（错误码 " + std::to_string(e) +
                "）：需要管理员权限的账户才能修改设备时钟");
    }
    engine_.Log("设备服务: 系统时间已由上位机设置为 " + text);
    json body = proto::MakeOk();
    body["dateTime"] = IsoNowLocal();
    return body;
}

proto::json DeviceServer::SvcGetNet() {
    std::string err;
    const auto adapters = QueryAdapters(err);
    json list = json::array();
    for (const auto& a : adapters) {
        list.push_back(json{
            {"index", a.index},
            {"name", a.name},
            {"mac", a.mac},
            {"ip", a.ip},
            {"mask", a.mask},
            {"gateway", a.gateway},
            {"dhcp", a.dhcp},
            {"up", a.up},
        });
    }
    json body = proto::MakeOk();
    body["adapters"] = list;
    body["count"] = list.size();
    if (!err.empty()) body["warning"] = err;
    // 工程 network 段的端口协议数据链接状态（编辑器设备管理器的"网络组态"页
    // 直接显示这组字段，不必再自己解析工程文件）
    body["drivers"] = engine_.Net().ActiveDriverCount();
    body["netStatus"] = engine_.Net().StatusLine();
    return body;
}

proto::json DeviceServer::SvcSetNet(const proto::json& req) {
    // 选网口：优先 index（GetNet 返回的稳定值），否则按友好名匹配
    std::string err;
    const auto adapters = QueryAdapters(err);
    if (adapters.empty())
        return proto::MakeErr(proto::kInternal,
                              err.empty() ? "未枚举到可用网口" : err);

    const NetAdapter* target = nullptr;
    if (req.contains("index") && req["index"].is_number_unsigned()) {
        const unsigned idx = req["index"].get<unsigned>();
        for (const auto& a : adapters)
            if (a.index == idx) target = &a;
    }
    if (target == nullptr && req.contains("name")) {
        const std::string name = req.value("name", std::string());
        for (const auto& a : adapters)
            if (a.name == name) target = &a;
    }
    if (target == nullptr)
        return proto::MakeErr(proto::kBadRequest,
                              "未找到匹配的网口（先 GetNet 再按 index/name 写入）");

    const bool dhcp = req.value("dhcp", target->dhcp);
    const std::wstring wName = Utf8ToWide(QuoteNetshName(target->name));

    std::wstring cmd = L"netsh interface ipv4 set address name=\"" + wName +
                       L"\" ";
    std::string staticDesc;
    if (dhcp) {
        cmd += L"source=dhcp";
    } else {
        const std::string ip = req.value("ip", target->ip);
        const std::string mask = req.value("mask", target->mask);
        const std::string gw =
            req.contains("gateway") ? req.value("gateway", std::string())
                                    : target->gateway;
        // IP/掩码/网关是纯 ASCII，可直接按码点拉宽
        staticDesc = "source=static address=" + ip + " mask=" + mask +
                     " gateway=" + (gw.empty() ? std::string("none") : gw);
        cmd += Utf8ToWide(staticDesc);
    }

    DWORD exitCode = 1;
    std::string output, runErr;
    if (!RunHiddenCommand(cmd, 15000, exitCode, output, runErr))
        return proto::MakeErr(proto::kInternal, runErr);
    if (exitCode != 0)
        return proto::MakeErr(
            proto::kPermission,
            "netsh 退出码 " + std::to_string(exitCode) +
                "：写入网络配置需要以管理员身份运行 runtime（网口 " +
                target->name + "）");

    engine_.Log("设备服务: 网络配置已写入 网口=" + target->name +
                (dhcp ? std::string(" DHCP") : " 静态 " + staticDesc));
    json body = proto::MakeOk();
    body["applied"] = true;
    body["name"] = target->name;
    body["dhcp"] = dhcp;
    return body;
}

proto::json DeviceServer::SvcIdentify(const std::string& peer) {
    const std::string serial = DeviceSerial();
    engine_.Log("========== 设备识别 ==========");
    engine_.Log("  序列号: " + serial);
    engine_.Log("  上位机: " + peer);
    engine_.Log("  运行时: LadderRuntime " + std::string(kRuntimeVersion));
    engine_.Log("==============================");
    json body = proto::MakeOk();
    body["identified"] = true;
    body["serial"] = serial;
    body["message"] = "已在 runtime 控制台与日志中标记本设备";
    return body;
}

DeviceSettings DeviceServer::SettingsSnapshot() {
    std::lock_guard<std::mutex> lk(settingsMtx_);
    return settings_;
}

proto::json DeviceServer::SvcGetSettings() {
    json body = proto::MakeOk();
    body["settings"] = SettingsSnapshot().ToJson();
    body["path"] = DeviceSettings::DefaultPath();
    return body;
}

proto::json DeviceServer::SvcSetSettings(const proto::json& req) {
    if (!req.contains("settings") || !req["settings"].is_object())
        return proto::MakeErr(proto::kBadRequest,
                              "缺少 settings 对象（可先 GetSettings 取回再改）");
    DeviceSettings next;
    {
        std::lock_guard<std::mutex> lk(settingsMtx_);
        next = DeviceSettings::FromJson(req["settings"]);  // 未知字段被忽略
        settings_ = next;
    }
    std::string err;
    if (!next.Save(DeviceSettings::DefaultPath(), &err)) {
        std::lock_guard<std::mutex> lk(settingsMtx_);
        settings_ = next;  // 回写失败保留内存态，不谎称已持久化
        return proto::MakeErr(proto::kInternal, err);
    }
    engine_.Log("设备服务: 设备设置已保存 -> " + DeviceSettings::DefaultPath());
    json body = proto::MakeOk();
    body["settings"] = next.ToJson();
    body["path"] = DeviceSettings::DefaultPath();
    return body;
}

proto::json DeviceServer::SvcGetApp() {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载");
    const ProjectDoc& p = engine_.Project();

    json pous = json::array();
    for (const auto& pou : p.pous) {
        pous.push_back(json{
            {"name", pou.name},
            {"kind", PouKindName(pou.kind)},
            {"language", PouLangName(pou.language)},
        });
    }
    json tasks = json::array();
    for (const auto& t : p.tasks) {
        tasks.push_back(json{
            {"name", t.name},
            {"intervalUs", t.intervalUs},
            {"priority", t.priority},
            {"pous", t.pous},
        });
    }
    int nIn = 0, nOut = 0;
    for (const auto& b : p.ethercat.ioBits) (b.input ? nIn++ : nOut++);

    const std::string& path = engine_.ProjectPath();
    const std::size_t slash = path.find_last_of("/\\");
    const std::string stem =
        slash == std::string::npos ? path : path.substr(slash + 1);

    json body = proto::MakeOk();
    body["name"] = stem;
    body["path"] = path;
    body["pous"] = pous;
    body["tasks"] = tasks;
    body["globals"] = p.globals.size();
    body["programOrder"] = p.ProgramOrder();
    body["ethercat"] = json{
        {"cycleUs", p.ethercat.cycleUs},
        {"axes", p.ethercat.axes.size()},
        {"ioInputs", nIn},
        {"ioOutputs", nOut},
    };
    return body;
}

proto::json DeviceServer::SvcGetLog(const proto::json& req) {
    std::size_t max = req.value("max", static_cast<std::size_t>(200));
    if (max > 1000) max = 1000;
    const auto entries = engine_.RecentLog(max);
    json body = proto::MakeOk();
    body["entries"] = entries;
    body["count"] = entries.size();
    return body;
}

proto::json DeviceServer::SvcGetMap(const std::string& peer,
                                    const std::string& localIp) {
    // 下发 Modbus 地址表 + OPC UA 节点表，供上位机直接按名读写：
    //  - Modbus：服务开着取真实端口与真实地址表；没开则按工程现算地址表，
    //    port=0/enabled=false，让上位机先看清映射计划（地址只随工程变化）。
    //  - OPC UA：节点表只有服务活着才存在（命名空间序号是运行期分配的），
    //    所以未启用时 endpoint 置空、nodes 为空数组。
    // 端点主机用 localIp —— 上位机要回连 runtime，而 peer 是上位机自己的地址；
    // 只有在 IPv4 环境拿不到本端地址时才退而用 peer（127.0.0.1 回环场景一致）。
    std::string host = localIp;
    if (host.empty()) host = peer.substr(0, peer.find(':'));

    json modbus;
    if (modbus_ != nullptr) {
        modbus["enabled"] = true;
        modbus["port"] = modbus_->Port();
        modbus["unitId"] = ModbusServer::kUnitId;
        modbus["map"] = modbus_->Map().ToJson();
    } else {
        modbus["enabled"] = false;
        modbus["port"] = 0;
        modbus["unitId"] = ModbusServer::kUnitId;
        modbus["map"] = BuildModbusMap(engine_).ToJson();
    }

    json opcua;
    if (opcUa_ != nullptr && opcUa_->Running()) {
        opcua["enabled"] = true;
        opcua["port"] = opcUa_->Port();
        opcua["endpoint"] = opcUa_->Endpoint(host);
        opcua["namespaceUri"] = OpcUaServer::kNamespaceUri;
        opcua["namespaceIndex"] = opcUa_->NsIndex();
        opcua["rootNodeId"] =
            "ns=" + std::to_string(opcUa_->NsIndex()) + ";s=LadderRuntime";
        opcua["nodes"] = opcUa_->NodesJson();
    } else {
        opcua["enabled"] = false;
        opcua["port"] = 0;
        opcua["endpoint"] = "";
        opcua["namespaceUri"] = OpcUaServer::kNamespaceUri;
        opcua["namespaceIndex"] = -1;
        opcua["rootNodeId"] = "";
        opcua["nodes"] = json::array();
    }

    json body = proto::MakeOk();
    body["modbus"] = modbus;
    body["opcua"] = opcua;
    return body;
}

// 记忆区划分：各区总容量/已用/可用/使用率 + 逐条分配清单
// （对齐 CODESYS 的"编译 → 记忆区"视图，上位机据此画左侧卡片与右侧表）。
// 未装载也返回：这时 areas 是"容量已定、已用 0"，上位机不必为"没加载"写分支。
proto::json DeviceServer::SvcGetMemory() {
    json body = proto::MakeOk();
    body["memory"] = engine_.MemoryReport().ToJson();
    return body;
}

}  // namespace rt
}  // namespace ladderapp
