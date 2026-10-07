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
#include <filesystem>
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
    json j{
        {"stopOnConfigError", stopOnConfigError},
        {"stopOnSystemError", stopOnSystemError},
        {"stopOnFlashError", stopOnFlashError},
        {"stopOnSdError", stopOnSdError},
        {"powerFailSave", powerFailSave},
        {"timeZone", timeZone},
        {"allowIps", allowIps},
    };
    // 令牌不回传明文：上位机要改只能写新值，读回来只看到"配了/没配"。
    // 把它原样回给所有能连上的客户端，等于把门禁卡贴在门上。
    j["authTokenSet"] = !authToken.empty();
    j["writeTokenSet"] = !writeToken.empty();
    return j;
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
    // 令牌只有显式给了才覆盖（"authTokenSet" 这类只读标记不能反向进设置）
    if (j.contains("authToken") && j["authToken"].is_string())
        s.authToken = j["authToken"].get<std::string>();
    if (j.contains("writeToken") && j["writeToken"].is_string())
        s.writeToken = j["writeToken"].get<std::string>();
    if (j.contains("allowIps") && j["allowIps"].is_array()) {
        s.allowIps.clear();
        for (const auto& v : j["allowIps"])
            if (v.is_string()) s.allowIps.push_back(v.get<std::string>());
    }
    return s;
}

// 把设置接成运行时行为。此前这些开关只被 JSON 序列化来序列化去，运行时
// 没有任何代码读它们 —— "掉电保存"与"出错停机"因此都是空承诺。
void DeviceServer::ApplySettingsToEngine() {
    const DeviceSettings s = SettingsSnapshot();
    // 掉电保存：RAM = 不落盘；Flash/SD = 落盘到启动目录
    std::string lower;
    lower.reserve(s.powerFailSave.size());
    for (char c : s.powerFailSave)
        lower += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    const bool persist = (lower == "flash" || lower == "sd");
    engine_.SetRetainPersist(persist);
    // 错误停机：系统错误优先（覆盖面更广），组态错误另算一档
    engine_.SetStopOnError(s.stopOnSystemError || s.stopOnFlashError || s.stopOnSdError,
                           s.stopOnConfigError);
}

namespace {
// peer 形如 "192.168.1.10:54321" -> 取出 IP 部分
std::string PeerIpOnly(const std::string& peer) {
    // IPv6 的 [::1]:1234 形态：取方括号内内容
    if (!peer.empty() && peer.front() == '[') {
        const std::size_t rb = peer.find(']');
        return rb == std::string::npos ? peer : peer.substr(1, rb - 1);
    }
    const std::size_t c = peer.rfind(':');
    return c == std::string::npos ? peer : peer.substr(0, c);
}

std::uint32_t IpToU32(const std::string& ip) {
    unsigned a = 0, b = 0, c = 0, d = 0;
    if (std::sscanf(ip.c_str(), "%u.%u.%u.%u", &a, &b, &c, &d) != 4) return 0xFFFFFFFFu;
    if (a > 255 || b > 255 || c > 255 || d > 255) return 0xFFFFFFFFu;
    return (a << 24) | (b << 16) | (c << 8) | d;
}

}  // namespace

// "192.168.1.10" 或 "192.168.1.0/24"（也容忍 "192.168.1.*"）
bool IpMatchesOne(const std::string& ip, const std::string& rule) {
    if (rule.empty()) return true;
    if (rule.find(':') != std::string::npos) return ip == rule;   // IPv6 只做全等
    const std::uint32_t addr = IpToU32(ip);
    if (addr == 0xFFFFFFFFu) return false;
    const std::size_t slash = rule.find('/');
    if (slash != std::string::npos) {
        const std::uint32_t net = IpToU32(rule.substr(0, slash));
        const int bits = std::atoi(rule.substr(slash + 1).c_str());
        // 位数非法一律当"不匹配"：把 0/33 当成"全放行"是最危险的失败方向
        if (net == 0xFFFFFFFFu || bits <= 0 || bits > 32) return false;
        const std::uint32_t mask =
            bits == 32 ? 0xFFFFFFFFu : ~((1u << (32 - bits)) - 1u);
        return (addr & mask) == (net & mask);
    }
    const std::size_t star = rule.find('*');
    if (star != std::string::npos) {
        const std::string pre = rule.substr(0, star);
        return ip.size() >= pre.size() && ip.compare(0, pre.size(), pre) == 0;
    }
    return ip == rule;
}

bool IpAllowed(const std::string& ip, const std::vector<std::string>& rules) {
    if (rules.empty()) return true;   // 未配置 = 不限制（既有部署照常能连）
    for (const auto& r : rules)
        if (IpMatchesOne(ip, r)) return true;
    return false;
}

bool DeviceServer::Authorized(const proto::json& req, const std::string& peer,
                              bool write, bool admin) {
    const DeviceSettings s = SettingsSnapshot();
    const std::string ip = PeerIpOnly(peer);
    if (!IpAllowed(ip, s.allowIps)) return false;
    const std::string givenWrite = req.value("writeToken", std::string());
    const std::string givenRead = req.value("token", std::string());
    if (admin) {
        // 管理级（改设备设置）：任一凭据匹配即通过 —— 见头文件里"别把自己锁死"。
        if (!s.writeToken.empty() && givenWrite == s.writeToken) return true;
        if (!s.authToken.empty() && givenRead == s.authToken) return true;
        return s.writeToken.empty() && s.authToken.empty();
    }
    if (write) {
        if (!s.writeToken.empty()) return givenWrite == s.writeToken;
        // 没配写令牌 = 写权限跟随管理令牌（既有部署只配一个令牌也能用）
        if (!s.authToken.empty()) return givenRead == s.authToken;
        return true;
    }
    if (!s.authToken.empty()) return givenRead == s.authToken;
    return true;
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
    if (!settings_.Load(settingsPath_, &serr) && !serr.empty())
        engine_.Log("设备服务: " + serr);
    // 把设置接成运行时行为（掉电保存 -> 启动工程落盘，出错停机 -> 诊断触发停机）
    ApplySettingsToEngine();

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
    // ---- 访问控制（在分发之前）----
    // 此前设备服务是裸的：绑 0.0.0.0、无令牌、无白名单，能连到端口的人就能
    // Download 换程序、SetTime 改系统时钟、SetNet 改网卡 IP。默认仍不限制
    // （既有部署必须还能连上），一旦在设备设置里配了令牌/IP 段就生效。
    // Hello/Ping/Identify 免检：连不上就没法知道该不该带令牌（先有引导）。
    // 调试控制（SetBreakpoints/DebugControl）归入 write：它改的是"程序什么时候
    // 停下来给人看" —— 能连上就能把现场的 PLC 钉在某个指令上不放，比改一个变量
    // 的影响面大得多。GetDebugStatus 只读，不设防。
    const bool write =
        svc == proto::Service::Download || svc == proto::Service::SetState ||
        svc == proto::Service::SetVars || svc == proto::Service::ForceVars ||
        svc == proto::Service::ReleaseForce || svc == proto::Service::SetTime ||
        svc == proto::Service::SetNet || svc == proto::Service::SetSettings ||
        svc == proto::Service::AckDiag || svc == proto::Service::ClearDiag ||
        svc == proto::Service::ResetWarn ||
        svc == proto::Service::ClearPersistent ||
        svc == proto::Service::SetBreakpoints || svc == proto::Service::DebugControl;
    // 改设备设置属管理级：令牌就住在设置里，若这也要写令牌，配好写令牌之后
    // 就再也改不动设置了（自己把自己锁死，见 Authorized 的头注释）。
    const bool admin = svc == proto::Service::SetSettings;
    const bool open = svc == proto::Service::Hello || svc == proto::Service::Ping ||
                      svc == proto::Service::Identify || svc == proto::Service::Error;
    if (!open && !Authorized(req, peer, write, admin)) {
        engine_.Log(std::string("设备服务: 拒绝 ") + proto::ServiceName(svc) + "（" +
                    peer + "，访问控制未通过）");
        return proto::MakeErr(proto::kPermission,
                              std::string("访问控制未通过（需要 ") +
                                  (admin ? "authToken 或 writeToken"
                                         : (write ? "writeToken" : "token")) +
                                  " 或来自白名单 IP）");
    }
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
            case proto::Service::SetBreakpoints: return SvcSetBreakpoints(req);
            case proto::Service::DebugControl:   return SvcDebugControl(req);
            case proto::Service::GetDebugStatus: return SvcGetDebugStatus();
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
            case proto::Service::Download:    return SvcDownload(req);
            case proto::Service::GetSrc:      return SvcGetSrc();
            case proto::Service::GetProg:     return SvcGetProg();
            case proto::Service::GetDiag:     return SvcGetDiag(req);
            case proto::Service::AckDiag:     return SvcAckDiag();
            case proto::Service::ClearDiag:   return SvcClearDiag();
            case proto::Service::ResetWarn:   return SvcResetWarn();
            case proto::Service::ClearPersistent: return SvcClearPersistent();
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
          proto::ServiceName(proto::Service::GetMemory),
          proto::ServiceName(proto::Service::Download),
          proto::ServiceName(proto::Service::GetSrc),
          proto::ServiceName(proto::Service::GetProg),
          proto::ServiceName(proto::Service::GetDiag),
          proto::ServiceName(proto::Service::AckDiag),
          proto::ServiceName(proto::Service::ClearDiag),
          proto::ServiceName(proto::Service::ResetWarn),
          proto::ServiceName(proto::Service::ClearPersistent),
          // 在线调试（0x0090-0x0092）：服务本身就在这里，通告它，上位机才能凭 Hello
          // 判断"要不要为这个设备点亮调试面板" —— 以前漏登记，上位机只能盲发请求。
          // 原生后端下这三个服务只有 GetDebugStatus 答得出来（带 native:true），
          // 断点/单步返回 kUnsupported —— 那是**运行时开关**的差异，不是能力有无，
          // 所以照常通告，由 native 标志做更细的判断。
          proto::ServiceName(proto::Service::SetBreakpoints),
          proto::ServiceName(proto::Service::DebugControl),
          proto::ServiceName(proto::Service::GetDebugStatus)});
    body["server"] = json{{"peer", peer}, {"port", port_}};
    body["state"] = StateBody();
    // 访问控制能力通告：上位机据此知道该不该带令牌（不必先碰一次壁）
    {
        const DeviceSettings s = SettingsSnapshot();
        body["auth"] = json{{"required", !s.authToken.empty()},
                            {"writeRequired", !s.writeToken.empty()},
                            {"ipWhitelist", !s.allowIps.empty()}};
    }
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

//-----------------------------------------------------------------------------
// 在线调试：断点 / 单步（CODESYS 的 Debug 菜单）。
// 三个服务都只是把 RuntimeEngine 的调试门面透给上位机：真正的闸门在解释器里
// （RunActivation / RunUntilPause 命中断点即置 Paused）。设备侧不解析源码行号 ——
// 运行期的 IrOp 里没有行字段，由上位机把行换算成 (seg,pc) 送来。
//-----------------------------------------------------------------------------
proto::json DeviceServer::SvcSetBreakpoints(const proto::json& req) {
    std::vector<std::pair<int, int>> bps;
    if (req.contains("bps")) {
        if (!req["bps"].is_array())
            return proto::MakeErr(proto::kBadRequest, "bps 必须是数组");
        for (const auto& it : req["bps"]) {
            if (!it.is_object())
                return proto::MakeErr(proto::kBadRequest, "bps 的元素必须是 {seg,pc} 对象");
            const int seg = it.value("seg", -1);
            const int pc = it.value("pc", -1);
            if (seg < 0 || pc < 0)
                return proto::MakeErr(proto::kBadRequest,
                                      "断点位置非法：seg/pc 必须是非负整数");
            bps.emplace_back(seg, pc);
        }
    }
    if (!engine_.DebugSetBreakpoints(bps)) {
        const DebugStatus st = engine_.DebugQuery();
        if (st.native)
            return proto::MakeErr(proto::kUnsupported,
                                  "当前是原生代码后端（不经过解释器），不支持断点");
        return proto::MakeErr(proto::kNotLoaded, "断点未设置（工程未装载）");
    }
    json body = proto::MakeOk();
    body["count"] = static_cast<int>(bps.size());
    return body;
}

proto::json DeviceServer::SvcDebugControl(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载，无法调试");
    std::string cmd;
    const std::string want = req.value("cmd", std::string());
    cmd.reserve(want.size());
    for (char c : want) cmd += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    bool ok = false;
    if (cmd == "continue") {
        ok = engine_.DebugContinue();
    } else if (cmd == "step") {
        ok = engine_.DebugStep();
    } else if (cmd == "cycle") {
        // 与 SetState 的 "single" 同义：跑完一整个扫描周期后仍停着。区别是调试
        // 语境下断点表保留、暂停位置照实回读。
        ok = engine_.SingleCycle();
        if (ok) engine_.DebugQuery();   // 单周期不推进调试位置，状态原样回读
    } else {
        return proto::MakeErr(proto::kBadRequest, "cmd 只能是 continue / step / cycle");
    }
    if (!ok) {
        const DebugStatus st = engine_.DebugQuery();
        if (st.native)
            return proto::MakeErr(proto::kUnsupported,
                                  "当前是原生代码后端（不经过解释器），不支持单步/继续");
        return proto::MakeErr(proto::kBadRequest, "调试控制未执行（状态不允许）");
    }
    const DebugStatus st = engine_.DebugQuery();
    json body = proto::MakeOk();
    body["state"] = StateBody();
    body["paused"] = st.paused;
    body["seg"] = st.seg;
    body["pc"] = st.pc;
    body["breakCount"] = st.breakCount;
    return body;
}

proto::json DeviceServer::SvcGetDebugStatus() {
    const DebugStatus st = engine_.DebugQuery();
    json body = proto::MakeOk();
    body["state"] = StateBody();
    body["paused"] = st.paused;
    body["seg"] = st.seg;
    body["pc"] = st.pc;
    body["breakCount"] = st.breakCount;
    body["native"] = st.native;   // 上位机据此禁用调试 UI，而不是让人设了断点却不生效
    return body;
}

proto::json DeviceServer::SvcSetState(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded,
                              "工程未装载，无法切换运行状态");
    const std::string want =
        req.value("state", std::string());  // run/pause/stop（容忍全称）
    // IEC 61131-3 的运行模式不止三态：复位（冷/热）与单周期是一次性动作，
    // 执行完仍回到原状态，所以不进 RunState 枚举，在这里单独分派。
    std::string low;
    low.reserve(want.size());
    for (char c : want) low += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (low == "reset" || low == "warm" || low == "cold") {
        const bool cold = (low == "cold");
        if (!engine_.Reset(cold))
            return proto::MakeErr(proto::kBadRequest, "复位未执行（工程未装载）");
        json body = proto::MakeOk();
        body["action"] = cold ? "coldReset" : "warmReset";
        body["state"] = StateCode(engine_.State());
        return body;
    }
    if (low == "single" || low == "cycle") {
        if (!engine_.SingleCycle())
            return proto::MakeErr(proto::kBadRequest,
                                  "单周期未执行（工程未装载，或当前是运行态）");
        json body = proto::MakeOk();
        body["action"] = "singleCycle";
        body["state"] = StateCode(engine_.State());
        return body;
    }
    RunState target;
    if (!ParseRunState(want, &target))
        return proto::MakeErr(proto::kBadRequest,
                              "state 必须是 run/pause/stop/reset/cold/single（收到 '" +
                                  want + "'）");
    engine_.SetState(target);
    json body = proto::MakeOk();
    body["state"] = StateCode(target);
    return body;
}

proto::json DeviceServer::SvcGetDiag(const proto::json& req) {
    const std::size_t maxN = req.contains("max")
                                 ? static_cast<std::size_t>(req.value("max", 200))
                                 : 200;
    const bool unackedOnly = req.value("unackedOnly", false);
    auto all = engine_.Diagnostics(maxN);
    json entries = json::array();
    for (const auto& d : all) {
        if (unackedOnly && d.acknowledged) continue;
        entries.push_back(json{
            {"seq", d.seq},
            {"uptimeMs", d.uptimeMs},
            {"wallClock", d.wallClock},
            {"code", d.code},
            {"severity", d.severity},
            {"category", d.category},
            {"text", d.text},
            {"source", d.source},
            {"line", d.line},
            {"col", d.col},
            {"count", d.count},
            {"acknowledged", d.acknowledged},
        });
    }
    json body = proto::MakeOk();
    body["entries"] = entries;
    body["count"] = entries.size();
    body["unackedErrors"] = engine_.UnackedErrorCount();
    return body;
}

proto::json DeviceServer::SvcAckDiag() {
    json body = proto::MakeOk();
    body["acked"] = engine_.AckDiagnostics();
    return body;
}

proto::json DeviceServer::SvcClearDiag() {
    json body = proto::MakeOk();
    body["cleared"] = engine_.ClearDiagnostics();
    return body;
}

proto::json DeviceServer::SvcResetWarn() {
    // 清解释器的 WarnOnce 去重表：那张表按 Op 号永久去重，设备跑几个月之后
    // 同类故障就再也不报了。清完再发生的会重新入诊断缓冲区。
    engine_.ResetWarnHistory();
    json body = proto::MakeOk();
    body["message"] = "告警去重表已清空，同类故障将重新告警";
    return body;
}

proto::json DeviceServer::SvcClearPersistent() {
    // PERSISTENT（IEC 第 3 版）只认这个显式入口：冷复位/下载都不清它。
    // 所以"删除保持数据"必须是一个独立的、要写权限的服务 —— 它是唯一能把
    // "承诺跨一切复位的数据"清掉的操作。
    std::string e;
    const std::size_t n = engine_.ClearPersistent(&e);
    json body = proto::MakeOk();
    body["cleared"] = n;
    if (!e.empty()) body["warning"] = "落盘文件删除失败: " + e;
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

// ---- 程序下载（LA1 0x0017）：full = CODESYS Download，change = Online Change ----
// 请求 {mode:"full"|"change", text:".ldproj 工程文本"}（DeviceManager 程序页发同一个
// 请求体，只改 mode）。回 {mode,name,state,compileMs[,switchMs],diags}。
//
// full：SetState(Stopped)（停机顺带撤掉全部强制、全轴停下）-> LoadAndCompile 重装
//       （装载失败保持停机）-> 恢复装载前状态。
// change：直接从正在扫的引擎上换程序，扫描周期不停。
proto::json DeviceServer::SvcDownload(const proto::json& req) {
    const std::string mode = req.value("mode", std::string("full"));
    if (mode != "full" && mode != "change")
        return proto::MakeErr(proto::kBadRequest,
                              "mode 必须是 full（完整下载）或 change（在线修改），收到 '" +
                                  mode + "'");
    std::string text = req.value("text", std::string());
    if (text.empty())
        return proto::MakeErr(proto::kBadRequest,
                              "缺少 text 字段（.ldproj 工程文本，ProjectDoc JSON）");
    std::string name = req.value("name", std::string());
    if (name.empty()) {
        // 名字只用于回执/日志展示；解析失败不在这里拦，后面的装载流程会给真诊断
        try {
            const json proj = json::parse(text);
            if (proj.is_object()) name = proj.value("name", std::string());
        } catch (const std::exception&) {
        }
        if (name.empty()) name = "(工程名待解析)";
    }

    json diags = json::array();
    if (mode == "change") {
        if (!engine_.Loaded()) {
            json none = proto::MakeErr(proto::kNotLoaded,
                                       "设备还未装载过工程，请先完整下载一次");
            none["mode"] = mode;
            none["name"] = name;
            none["diags"] = diags;
            return none;
        }
        std::vector<std::string> d;
        double compileMs = 0.0;
        double switchMs = 0.0;
        const int rc = engine_.OnlineChange(text, &d, &compileMs, &switchMs);
        for (auto& s : d) diags.push_back(std::move(s));
        json body = proto::MakeOk();
        body["mode"] = mode;
        body["name"] = name;
        body["compileMs"] = compileMs;
        body["switchMs"] = switchMs;
        if (rc != 0) {
            body["ok"] = false;
            body["code"] = proto::kBadRequest;
            body["message"] = "在线修改未换入（rc=" + std::to_string(rc) +
                              "），正在运行的程序原样继续";
            body["diags"] = diags;
            return body;
        }
        // 在线修改换了程序，启动工程要跟着换：否则设备重启后回到修改前的版本，
        // "改了又变回去"是最难归因的那类现场问题。
        engine_.SetBootProjectText(text);
        std::string bootErr;
        if (!engine_.SaveBootProject(&bootErr) && !bootErr.empty())
            diags.push_back("启动工程未落盘: " + bootErr + "（断电重启将回到修改前的版本）");
        body["state"] = StateCode(engine_.State());
        body["diags"] = diags;
        engine_.Log("设备服务: 在线修改完成 " + name + "（编译 " +
                    std::to_string(static_cast<long long>(compileMs)) + "ms / 换入 " +
                    std::to_string(static_cast<long long>(switchMs)) + "ms）");
        return body;
    }

    // ---- full：停机重装 ----
    const RunState was = engine_.State();
    engine_.SetState(RunState::Stopped);  // 停机即撤全部强制 + 全轴停止（CODESYS 同口径）

    // 工程文本落在临时目录，includeDir 用**当前装载工程所在目录**继续解析
    // {#include}，与在线修改同口径
    const std::string projDir = [this] {
        const std::string& p = engine_.ProjectPath();
        const size_t sep = p.find_last_of("/\\");
        return sep == std::string::npos ? std::string() : p.substr(0, sep);
    }();
    const std::string tmpPath =
        (std::filesystem::temp_directory_path() /
         ("ladderapp_download_" + std::to_string(::GetCurrentProcessId()) + ".ldproj"))
            .string();
    {
        std::ofstream f(tmpPath, std::ios::binary | std::ios::trunc);
        if (!f) {
            json bad = proto::MakeErr(proto::kInternal,
                                      "无法写临时工程文件: " + tmpPath);
            bad["mode"] = mode;
            bad["name"] = name;
            bad["diags"] = diags;
            return bad;
        }
        f << text;
        if (!f) {
            std::error_code ec;
            std::filesystem::remove(tmpPath, ec);
            json bad = proto::MakeErr(proto::kInternal,
                                      "写临时工程文件失败: " + tmpPath);
            bad["mode"] = mode;
            bad["name"] = name;
            bad["diags"] = diags;
            return bad;
        }
    }

    const auto t0 = std::chrono::steady_clock::now();
    // LoadAndCompile 返回 int，**0 = 成功**。以前这里存进 bool 再判 `!ok`，
    // 于是装载成功（rc=0→false）被当成失败、装载失败（rc!=0→true）反被当成成功：
    // 完整下载在设备上永远回失败，且下面的状态恢复永远不执行。别再把它塞进 bool。
    const int rc = engine_.LoadAndCompile(tmpPath, projDir);
    const double compileMs =
        std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0)
            .count();
    std::error_code ec;
    std::filesystem::remove(tmpPath, ec);

    json body = proto::MakeOk();
    body["mode"] = mode;
    body["name"] = name;
    body["compileMs"] = compileMs;
    if (rc != 0) {
        body["ok"] = false;
        body["code"] = proto::kBadRequest;
        body["message"] = "工程装载/编译失败（rc=" + std::to_string(rc) +
                          "），设备保持停机（诊断见 runtime 日志）";
        if (diags.empty())
            diags.push_back("装载返回码非 0：工程文本解析或 IR 编译未通过，"
                            "逐条原因已由 runtime 打印到日志");
        body["diags"] = diags;
        body["state"] = StateCode(engine_.State());
        return body;
    }
    // 记住工程源码并落盘成启动工程：否则设备一断电，程序就没了，必须人工重下。
    engine_.SetBootProjectText(text);
    std::string bootErr;
    if (!engine_.SaveBootProject(&bootErr) && !bootErr.empty())
        diags.push_back("启动工程未落盘: " + bootErr + "（断电重启将回到上一个工程）");

    // 恢复装载前状态：**含 Paused**。以前只恢复 Running，于是"在暂停态下载"
    // 会偷偷变成运行态 —— 现场以为自己按了暂停，机器却动起来了。
    if (was != RunState::Stopped) engine_.SetState(was);
    body["state"] = StateCode(engine_.State());
    body["diags"] = diags;
    engine_.Log("设备服务: 完整下载完成 " + name + "，状态恢复为 " + StateName(engine_.State()));
    return body;
}

// 工程文件名（设备侧路径的最后一段）；装载来自上行文本时路径落在临时目录，
// 名字照旧给，上位机另存时按它命名。
namespace {
std::string ProjectStem(const std::string& path) {
    const std::size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}
}  // namespace

proto::json DeviceServer::SvcGetSrc() {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载，没有源代码可取");
    // 锁内拷贝、锁外序列化：序列化要走整个 POU/变量表，别把扫描线程堵在锁外头
    const ProjectDoc doc = engine_.ProjectSnapshot();
    std::string err;
    const std::string text = doc.SaveToString(&err);
    if (text.empty())
        return proto::MakeErr(proto::kInternal,
                              "序列化工程源代码失败: " +
                                  (err.empty() ? std::string("未知原因") : err));
    json body = proto::MakeOk();
    body["name"] = ProjectStem(engine_.ProjectPath());
    body["path"] = engine_.ProjectPath();
    body["format"] = doc.format;
    body["bytes"] = text.size();
    body["pouCount"] = doc.pous.size();
    body["text"] = text;
    engine_.Log("设备服务: 取回工程源代码（" + std::to_string(doc.pous.size()) +
                " 个 POU / " + std::to_string(text.size()) + " 字节）");
    return body;
}

proto::json DeviceServer::SvcGetProg() {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载，没有可上载的程序");
    std::string err;
    const std::string text = engine_.DumpProgramFile(err);
    if (text.empty())
        return proto::MakeErr(proto::kInternal,
                              "上载可运行程序被拒绝: " +
                                  (err.empty() ? std::string("未知原因") : err));
    json body = proto::MakeOk();
    body["name"] = ProjectStem(engine_.ProjectPath());
    body["path"] = engine_.ProjectPath();
    body["bytes"] = text.size();
    body["taskCount"] = engine_.Schedule().size();
    body["text"] = text;
    engine_.Log("设备服务: 上载可运行程序（" + std::to_string(text.size()) +
                " 字节，无源码；下载回设备走 Download）");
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

DeviceSettings DeviceServer::SettingsSnapshot() const {
    std::lock_guard<std::mutex> lk(settingsMtx_);
    return settings_;
}

proto::json DeviceServer::SvcGetSettings() {
    json body = proto::MakeOk();
    body["settings"] = SettingsSnapshot().ToJson();
    body["path"] = settingsPath_;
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
    if (!next.Save(settingsPath_, &err)) {
        std::lock_guard<std::mutex> lk(settingsMtx_);
        settings_ = next;  // 回写失败保留内存态，不谎称已持久化
        return proto::MakeErr(proto::kInternal, err);
    }
    ApplySettingsToEngine();   // 改了就立刻生效，不用等设备重启
    engine_.Log("设备服务: 设备设置已保存 -> " + settingsPath_);
    json body = proto::MakeOk();
    body["settings"] = next.ToJson();
    body["path"] = settingsPath_;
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
