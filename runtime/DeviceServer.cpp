// DeviceServer 实现：Winsock 监听 + LA1 帧解析 + 服务分发到 RuntimeEngine。
// 服务语义按 IEC 61131-5 划分（详见 DeviceServer.h / DeviceProtocol.hpp）。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601  // GetIpForwardTable2 / inet_ntop 需要 Vista+
#endif

#include "DeviceServer.h"

// winsock2 必须先于 windows.h（否则报 SECURITY_ATTRIBUTES 未定义）
#include <winsock2.h>
#include <ws2tcpip.h>
#include <mstcpip.h>
#include <iphlpapi.h>
#include <windows.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <numeric>
#include <sstream>

#include "ladderapp/common/IrModel.hpp"  // FormatIecValueText（强制表的排版文本）
#include "ladderapp/common/Sha256.hpp"   // ConstantTimeEqual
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
        {"logToFile", logToFile},
        {"logDir", logDir},
        {"logPrefix", logPrefix},
        {"logMaxSizeKb", logMaxSizeKb},
        {"logMaxFiles", logMaxFiles},
        {"logMaxEntries", logMaxEntries},
    };
    // 令牌不回传明文：上位机要改只能写新值，读回来只看到"配了/没配"。
    // 把它原样回给所有能连上的客户端，等于把门禁卡贴在门上。
    j["authTokenSet"] = !authToken.empty();
    j["writeTokenSet"] = !writeToken.empty();
    // 用户表不回传（里面有 salt/hash）：只给条数，够上位机判断"要不要登录"。
    // 明细走 GetUsers，那条路要求 Manage 权限。
    j["accessUserCount"] = static_cast<int>(access.users.size());
    return j;
}

json DeviceSettings::ToPersistJson() const {
    json j = ToJson();
    // 持久化专用：保留凭据与用户表，供重启恢复（绝不可用于 GetSettings 响应）
    if (!authToken.empty()) j["authToken"] = authToken;
    if (!writeToken.empty()) j["writeToken"] = writeToken;
    if (!access.users.empty()) j["access"] = access.ToJson();
    return j;
}

namespace {
bool IsSafeLogPrefix(const std::string& p) {
    if (p.empty() || p.size() > 64) return false;
    if (p.find("..") != std::string::npos) return false;
    for (unsigned char c : p) {
        if (!(std::isalnum(c) || c == '_' || c == '-' || c == '.')) return false;
    }
    return true;
}

bool IsSafeLogDir(const std::string& d) {
    if (d.empty()) return true;
    if (d.size() > 260) return false;
    // Reject UNC network paths and control characters
    if (d.size() >= 2 && ((d[0] == '\\' && d[1] == '\\') || (d[0] == '/' && d[1] == '/')))
        return false;
    for (unsigned char c : d) {
        if (c < 0x20u || c == 0x7Fu) return false;
    }
    std::filesystem::path p(d);
    for (const auto& part : p) {
        if (part == "..") return false;
    }
    return true;
}

bool IsStrictIpv4(const std::string& s) {
    if (s.empty() || s.size() > 15) return false;
    for (unsigned char c : s) {
        if (!std::isdigit(c) && c != '.') return false;
    }
    in_addr addr{};
    return ::inet_pton(AF_INET, s.c_str(), &addr) == 1;
}

bool JsonNestingWithinLimit(const std::string& s, int maxDepth) {
    int depth = 0;
    bool inStr = false;
    bool esc = false;
    for (unsigned char c : s) {
        if (inStr) {
            if (esc) {
                esc = false;
            } else if (c == '\\') {
                esc = true;
            } else if (c == '"') {
                inStr = false;
            }
            continue;
        }
        if (c == '"') {
            inStr = true;
        } else if (c == '{' || c == '[') {
            if (++depth > maxDepth) return false;
        } else if (c == '}' || c == ']') {
            if (depth > 0) --depth;
        }
    }
    return true;
}

std::wstring SystemNetshPath() {
    wchar_t sysDir[MAX_PATH] = {};
    const UINT n = ::GetSystemDirectoryW(sysDir, MAX_PATH);
    if (n > 0 && n < MAX_PATH) {
        std::wstring p(sysDir, n);
        if (!p.empty() && p.back() != L'\\' && p.back() != L'/') p.push_back(L'\\');
        return p + L"netsh.exe";
    }
    return L"C:\\Windows\\System32\\netsh.exe";
}
}  // namespace

DeviceSettings DeviceSettings::FromJson(const nlohmann::json& j) {
    DeviceSettings s;
    if (!j.is_object()) return s;
    s.stopOnConfigError = j.value("stopOnConfigError", s.stopOnConfigError);
    s.stopOnSystemError = j.value("stopOnSystemError", s.stopOnSystemError);
    s.stopOnFlashError = j.value("stopOnFlashError", s.stopOnFlashError);
    s.stopOnSdError = j.value("stopOnSdError", s.stopOnSdError);
    s.powerFailSave = j.value("powerFailSave", s.powerFailSave);
    s.timeZone = j.value("timeZone", s.timeZone);
    s.logToFile = j.value("logToFile", s.logToFile);
    {
        const std::string ld = j.value("logDir", s.logDir);
        if (IsSafeLogDir(ld)) s.logDir = ld;
    }
    {
        const std::string lp = j.value("logPrefix", s.logPrefix);
        if (IsSafeLogPrefix(lp)) s.logPrefix = lp;
    }
    s.logMaxSizeKb = j.value("logMaxSizeKb", s.logMaxSizeKb);
    s.logMaxFiles = j.value("logMaxFiles", s.logMaxFiles);
    if (s.logMaxFiles < 1) s.logMaxFiles = 1;
    if (s.logMaxFiles > 100) s.logMaxFiles = 100;
    s.logMaxEntries = j.value("logMaxEntries", s.logMaxEntries);
    if (s.logMaxEntries < 50) s.logMaxEntries = 50;        // 太小的环形缓冲没意义
    if (s.logMaxEntries > 10000) s.logMaxEntries = 10000;  // 内存代价上限（见头注释）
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
    // 用户表（只从**设置文件**读；协议侧改用户走 SetUsers，见 OverlayFromJson）
    if (j.contains("access")) {
        std::string aerr;
        ladderapp::AccessConfig cfg;
        if (ladderapp::AccessConfig::FromJson(j["access"], cfg, aerr)) s.access = std::move(cfg);
        // 文件里的用户表坏了：不因此让整份设置读不进来（那样设备会以默认设置启动，
        // 反而把令牌一起清空）；坏的那份丢掉 = 不做身份校验，日志侧有装载告警。
    }
    return s;
}

void DeviceSettings::OverlayFromJson(const nlohmann::json& j) {
    if (!j.is_object()) return;
    auto has = [&j](const char* k) { return j.contains(k) && !j[k].is_null(); };
    if (has("stopOnConfigError")) stopOnConfigError = j.value("stopOnConfigError", stopOnConfigError);
    if (has("stopOnSystemError")) stopOnSystemError = j.value("stopOnSystemError", stopOnSystemError);
    if (has("stopOnFlashError")) stopOnFlashError = j.value("stopOnFlashError", stopOnFlashError);
    if (has("stopOnSdError")) stopOnSdError = j.value("stopOnSdError", stopOnSdError);
    if (has("powerFailSave")) powerFailSave = j.value("powerFailSave", powerFailSave);
    if (has("timeZone")) timeZone = j.value("timeZone", timeZone);
    if (has("logToFile")) logToFile = j.value("logToFile", logToFile);
    if (has("logDir")) {
        const std::string ld = j.value("logDir", logDir);
        if (IsSafeLogDir(ld)) logDir = ld;
    }
    if (has("logPrefix")) {
        const std::string lp = j.value("logPrefix", logPrefix);
        if (IsSafeLogPrefix(lp)) logPrefix = lp;
    }
    if (has("logMaxSizeKb")) logMaxSizeKb = j.value("logMaxSizeKb", logMaxSizeKb);
    if (has("logMaxFiles")) {
        logMaxFiles = j.value("logMaxFiles", logMaxFiles);
        if (logMaxFiles < 1) logMaxFiles = 1;
        if (logMaxFiles > 100) logMaxFiles = 100;
    }
    if (has("logMaxEntries")) logMaxEntries = j.value("logMaxEntries", logMaxEntries);
    if (logMaxEntries < 50) logMaxEntries = 50;
    if (logMaxEntries > 10000) logMaxEntries = 10000;
    if (has("authToken") && j["authToken"].is_string())
        authToken = j["authToken"].get<std::string>();
    if (has("writeToken") && j["writeToken"].is_string())
        writeToken = j["writeToken"].get<std::string>();
    if (has("allowIps") && j["allowIps"].is_array()) {
        allowIps.clear();
        for (const auto& v : j["allowIps"])
            if (v.is_string()) allowIps.push_back(v.get<std::string>());
    }
    // access 刻意不在这里读：用户表只能走 SetUsers。否则"改个时区"的请求里夹一段
    // access 就能悄悄换掉管理员，或者漏掉 access 就把门禁整个拆了。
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
    // 日志落盘：改了立刻生效，与"出错停机"同一条通道（不用等设备重启）
    LogFileConfig lf;
    lf.enabled = s.logToFile;
    lf.dir = s.logDir;
    lf.prefix = s.logPrefix.empty() ? "ladderapp" : s.logPrefix;
    lf.maxSizeKb = s.logMaxSizeKb;
    lf.maxFiles = s.logMaxFiles;
    engine_.SetLogFileConfig(lf);
    // 缓冲条数（对侧 MaxEntries 可配）：与落盘无关，落盘关着也生效
    engine_.SetLogCapacity(s.logMaxEntries);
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

bool ParseIpv4U32(const std::string& ip, std::uint32_t& out) {
    if (!IsStrictIpv4(ip)) return false;
    in_addr addr{};
    if (::inet_pton(AF_INET, ip.c_str(), &addr) != 1) return false;
    out = ::ntohl(addr.s_addr);
    return true;
}

}  // namespace

// "192.168.1.10" 或 "192.168.1.0/24"（也容忍 "192.168.1.*"）
bool IpMatchesOne(const std::string& ip, const std::string& rule) {
    if (rule.empty()) return false;  // 空规则不放行
    if (rule.find(':') != std::string::npos) return ip == rule;   // IPv6 只做全等
    std::uint32_t addr = 0;
    if (!ParseIpv4U32(ip, addr)) return false;
    const std::size_t slash = rule.find('/');
    if (slash != std::string::npos) {
        std::uint32_t net = 0;
        const std::string bitsStr = rule.substr(slash + 1);
        if (bitsStr.empty()) return false;
        for (unsigned char c : bitsStr)
            if (!std::isdigit(c)) return false;
        const int bits = std::atoi(bitsStr.c_str());
        // 位数非法一律当"不匹配"：把 0/33 当成"全放行"是最危险的失败方向
        if (!ParseIpv4U32(rule.substr(0, slash), net) || bits <= 0 || bits > 32) return false;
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

bool DeviceServer::LookupSession(const std::string& token, Session& out) const
{
    if (token.empty()) return false;
    std::lock_guard<std::mutex> lk(sessionsMtx_);
    const auto it = sessions_.find(token);
    if (it == sessions_.end()) return false;
    const auto now = std::chrono::steady_clock::now();
    constexpr auto kSessionIdleTtl = std::chrono::hours(24);
    if (it->second.lastActive.time_since_epoch().count() != 0 &&
        now - it->second.lastActive > kSessionIdleTtl) {
        const_cast<std::map<std::string, Session>&>(sessions_).erase(it);
        return false;
    }
    const_cast<Session&>(it->second).lastActive = now;
    out = it->second;
    return true;
}

unsigned DeviceServer::RequiredMask(proto::Service svc, bool admin)
{
    if (admin) return ladderapp::kPermManage;
    switch (svc) {
        // 只读：看状态/变量/日志/诊断/Trace/地址表/记忆区/程序文本/报警
        case proto::Service::GetState:
        case proto::Service::GetVars:
        case proto::Service::GetForces:
        case proto::Service::GetTime:
        case proto::Service::GetNet:
        case proto::Service::GetSettings:
        case proto::Service::GetApp:
        case proto::Service::GetTaskStats:
        case proto::Service::GetTrace:
        case proto::Service::GetLog:
        case proto::Service::GetMap:
        case proto::Service::GetMemory:
        case proto::Service::GetDiag:
        case proto::Service::GetDebugStatus:
        case proto::Service::GetSrc:
        case proto::Service::GetProg:
        case proto::Service::GetAlarms:
            return ladderapp::kPermView;

        // 写变量 / 改采样配置 / 诊断与报警确认清除：改的是"数据与记录"，不动程序
        case proto::Service::SetVars:
        case proto::Service::SetTrace:
        case proto::Service::AckDiag:
        case proto::Service::ClearDiag:
        case proto::Service::ResetWarn:
        case proto::Service::AckAlarms:
        case proto::Service::RaiseAlarmEvent:
            return ladderapp::kPermWrite;

        // 强制：能覆盖程序输出，单独一档（现场排故最快、也最容易"让程序看起来正常"）
        case proto::Service::ForceVars:
        case proto::Service::ReleaseForce:
            return ladderapp::kPermForce;

        // 启停 / 断点 / 单步：能把现场钉在一条指令上不放
        case proto::Service::SetState:
        case proto::Service::SetBreakpoints:
        case proto::Service::DebugControl:
            return ladderapp::kPermRunStop;

        case proto::Service::Download:
            return ladderapp::kPermDownload;

        // 改设备设置/网络/时钟、删保持数据、改用户表
        case proto::Service::SetSettings:
        case proto::Service::SetNet:
        case proto::Service::SetTime:
        case proto::Service::ClearPersistent:
        case proto::Service::GetUsers:
        case proto::Service::SetUsers:
            return ladderapp::kPermManage;

        // 未知/未实现的服务按 Manage 处理：权限判定宁可多拦，不可少拦
        default:
            return ladderapp::kPermManage;
    }
}

DeviceServer::AuthDecision DeviceServer::Authorize(const proto::json& req,
                                                   const std::string& peer,
                                                   proto::Service svc, bool write,
                                                   bool admin) {
    const DeviceSettings s = SettingsSnapshot();
    const std::string ip = PeerIpOnly(peer);
    if (!IpAllowed(ip, s.allowIps))
        return {false, proto::kPermission, "IP 不在白名单（" + ip + "）"};

    // ---- 配了用户表：身份 + 组权限 ----
    if (!s.access.IsDefault()) {
        Session sess;
        const std::string tok = req.value("token", std::string());
        if (tok.empty() || !LookupSession(tok, sess))
            return {false, proto::kForbidden, "需要登录（设备已启用用户管理）"};
        // 实时回查当前用户表：用户被删除、停用或降权后旧令牌必须立即失效/受限
        const ladderapp::UserAccount* curUser = s.access.Find(sess.user);
        if (curUser == nullptr || !curUser->enabled)
            return {false, proto::kForbidden, "会话已失效（用户已停用或删除），请重新登录"};
        const unsigned curMask = curUser->Mask();
        const unsigned need = RequiredMask(svc, admin);
        if ((curMask & need) != need)
            return {false, proto::kForbidden,
                    "权限不足：用户 " + curUser->name + " 不能执行 " +
                        proto::ServiceName(svc) + "（需要 " +
                        ladderapp::PermissionListText(need) + "）"};
        return {};
    }

    // ---- 没配用户：退回共享令牌那套语义（既有部署不变，常量时间比较）----
    const std::string givenWrite = req.value("writeToken", std::string());
    const std::string givenRead = req.value("token", std::string());
    if (admin) {
        // 管理级（改设备设置）：任一凭据匹配即通过 —— 见头文件里"别把自己锁死"。
        if (!s.writeToken.empty() && ladderapp::ConstantTimeEqual(givenWrite, s.writeToken)) return {};
        if (!s.authToken.empty() && ladderapp::ConstantTimeEqual(givenRead, s.authToken)) return {};
        if (s.writeToken.empty() && s.authToken.empty()) return {};
        return {false, proto::kPermission,
                "访问控制未通过（需要 authToken 或 writeToken）"};
    }
    if (write) {
        if (!s.writeToken.empty()) {
            if (ladderapp::ConstantTimeEqual(givenWrite, s.writeToken)) return {};
            return {false, proto::kPermission, "访问控制未通过（需要 writeToken）"};
        }
        // 没配写令牌 = 写权限跟随管理令牌（既有部署只配一个令牌也能用）
        if (!s.authToken.empty()) {
            if (ladderapp::ConstantTimeEqual(givenRead, s.authToken)) return {};
            return {false, proto::kPermission, "访问控制未通过（需要 token）"};
        }
        return {};
    }
    if (!s.authToken.empty()) {
        if (ladderapp::ConstantTimeEqual(givenRead, s.authToken)) return {};
        return {false, proto::kPermission, "访问控制未通过（需要 token）"};
    }
    return {};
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
    // 必须持久化完整配置（含凭据与用户表），并经临时文件原子替换避免掉电写坏
    const std::string payload = ToPersistJson().dump(2) + "\n";
    const std::string tmpPath = path + ".tmp";
    {
        std::ofstream f(tmpPath, std::ios::binary | std::ios::trunc);
        if (!f) {
            if (err != nullptr) *err = "无法写入设备设置文件: " + tmpPath;
            return false;
        }
        f.write(payload.data(), static_cast<std::streamsize>(payload.size()));
        f.flush();
        if (!f.good()) {
            if (err != nullptr) *err = "写入设备设置文件失败（可能磁盘空间不足）: " + tmpPath;
            std::error_code ec;
            std::filesystem::remove(tmpPath, ec);
            return false;
        }
    }
    const std::wstring wTmp = Utf8ToWide(tmpPath);
    const std::wstring wDst = Utf8ToWide(path);
    if (!::MoveFileExW(wTmp.c_str(), wDst.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        std::error_code ec;
        std::filesystem::rename(tmpPath, path, ec);
        if (ec) {
            std::filesystem::remove(tmpPath, ec);
            if (err != nullptr) *err = "替换设备设置文件失败: " + path;
            return false;
        }
    }
    return true;
}

// ===========================================================================
// DeviceServer
// ===========================================================================
DeviceServer::DeviceServer(RuntimeEngine& engine) : engine_(engine) {}

DeviceServer::~DeviceServer() { Stop(); }

int DeviceServer::AuthenticateOpcUa(const std::string& user, const std::string& pass,
                                    bool anonymous) const {
    DeviceSettings s;
    s.Load(settingsPath_);
    // 未配置用户表（不设防）→ 允许匿名或任意凭据读写，保持向后兼容
    if (s.access.IsDefault()) return 1;
    if (anonymous || user.empty()) return -1;
    const ladderapp::UserAccount* u = s.access.Find(user);
    bool ok = false;
    if (u != nullptr && u->enabled) {
        ok = ladderapp::VerifyPassword(*u, pass);
    } else {
        static const std::string kDummySalt = "00112233445566778899aabbccddeeff";
        (void)ladderapp::DerivePasswordHash(pass, kDummySalt);
    }
    if (!ok) return -1;
    // Guest 仅可读（0），Operator/Developer/Administrator 具备 kPermWrite 写权限（1）
    return (u->Mask() & ladderapp::kPermWrite) != 0 ? 1 : 0;
}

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
    // 会话一并作废：设备服务停了还留着"已登录"的令牌，等于重启后免登录
    {
        std::lock_guard<std::mutex> lk(sessionsMtx_);
        sessions_.clear();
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
        // 限制发送超时并启用 TCP Keep-Alive，防止慢速客户端或半开连接长期占满 32 槽位
        const DWORD sndTimeoutMs = 15000;
        ::setsockopt(cs, SOL_SOCKET, SO_SNDTIMEO,
                     reinterpret_cast<const char*>(&sndTimeoutMs), sizeof(sndTimeoutMs));
        const BOOL keepAlive = TRUE;
        ::setsockopt(cs, SOL_SOCKET, SO_KEEPALIVE,
                     reinterpret_cast<const char*>(&keepAlive), sizeof(keepAlive));
#ifdef SIO_KEEPALIVE_VALS
        {
            struct tcp_keepalive ka{};
            ka.onoff = 1;
            ka.keepalivetime = 30000;     // 30s 空闲后开始探测
            ka.keepaliveinterval = 5000;  // 5s 探测重试间隔
            DWORD bytesReturned = 0;
            ::WSAIoctl(cs, SIO_KEEPALIVE_VALS, &ka, sizeof(ka), nullptr, 0,
                       &bytesReturned, nullptr, nullptr);
        }
#endif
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
            constexpr std::size_t kMaxClients = 32;
            if (conns_.size() >= kMaxClients) {
                engine_.Log("设备服务: 连接数已达上限（32），拒绝 " + peer);
                ::shutdown(cs, SD_BOTH);
                ::closesocket(cs);
                continue;
            }
            conns_.push_back(conn);
        }
        engine_.Log("设备服务: 上位机接入 " + peer);
        conn->thread = std::thread(&DeviceServer::ClientLoop, this, conn);
    }
}

void DeviceServer::ClientLoop(std::shared_ptr<ClientConn> conn) {
    SOCKET s = INVALID_SOCKET;
    {
        std::lock_guard<std::mutex> lk(clientsMtx_);
        if (conn->sock != static_cast<std::uintptr_t>(~0))
            s = static_cast<SOCKET>(conn->sock);
    }
    if (s == INVALID_SOCKET) {
        conn->finished.store(true);
        return;
    }
    proto::FrameReader reader;
    char buf[8192];

    // 负载解析 + 服务分发（JSON 解析失败必须兜底成错误应答，不能把异常抛出线程）
    auto handle = [this, &conn](const proto::Frame& f) -> json {
        if (!f.payload.empty() && !JsonNestingWithinLimit(f.payload, 64)) {
            engine_.Log("设备服务: 拒绝深层嵌套 JSON（" + conn->peer + "）");
            return proto::MakeErr(proto::kBadRequest, "JSON 嵌套层级过深");
        }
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
        svc == proto::Service::SetUsers || svc == proto::Service::SetTrace ||
        svc == proto::Service::AckDiag || svc == proto::Service::ClearDiag ||
        svc == proto::Service::ResetWarn ||
        svc == proto::Service::ClearPersistent ||
        svc == proto::Service::AckAlarms ||
        svc == proto::Service::RaiseAlarmEvent ||
        svc == proto::Service::SetBreakpoints || svc == proto::Service::DebugControl;
    // 改设备设置属管理级：令牌就住在设置里，若这也要写令牌，配好写令牌之后
    // 就再也改不动设置了（自己把自己锁死，见 Authorized 的头注释）。
    const bool admin = svc == proto::Service::SetSettings;
    // Login/Logout 免检（不然"要令牌才能拿令牌"）：Login 自己在 SvcLogin 里
    // 校验 IP 白名单与口令，Logout 幂等且只撤销令牌。
    const bool open = svc == proto::Service::Hello || svc == proto::Service::Ping ||
                      svc == proto::Service::Identify || svc == proto::Service::Error ||
                      svc == proto::Service::Login || svc == proto::Service::Logout;
    if (!open) {
        const AuthDecision d = Authorize(req, peer, svc, write, admin);
        if (!d.ok) {
            engine_.Log(std::string("[审计] 拒绝 ") + proto::ServiceName(svc) + "（" +
                        peer + "，" + d.message + "）");
            return proto::MakeErr(d.code, d.message);
        }
        const bool auditOp =
            svc == proto::Service::Download || svc == proto::Service::SetState ||
            svc == proto::Service::ForceVars || svc == proto::Service::ReleaseForce ||
            svc == proto::Service::SetSettings || svc == proto::Service::SetNet ||
            svc == proto::Service::SetUsers || svc == proto::Service::ClearPersistent;
        if (auditOp) {
            Session sess;
            const std::string tok = req.value("token", std::string());
            if (!tok.empty() && LookupSession(tok, sess)) {
                engine_.Log(std::string("[审计] 用户「") + sess.user + "」执行 " +
                            proto::ServiceName(svc) + "（" + peer + "）");
            }
        }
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
            case proto::Service::Login:       return SvcLogin(req, peer);
            case proto::Service::Logout:      return SvcLogout(req);
            case proto::Service::GetUsers:    return SvcGetUsers();
            case proto::Service::SetUsers:    return SvcSetUsers(req);
            case proto::Service::GetApp:      return SvcGetApp();
            case proto::Service::GetTaskStats: return SvcGetTaskStats();
            case proto::Service::GetTrace:    return SvcGetTrace(req);
            case proto::Service::SetTrace:    return SvcSetTrace(req);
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
            case proto::Service::GetAlarms:       return SvcGetAlarms(req);
            case proto::Service::AckAlarms:       return SvcAckAlarms(req);
            case proto::Service::RaiseAlarmEvent: return SvcRaiseAlarmEvent(req);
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
    s["project"] = engine_.ProjectPathSnapshot();
    s["pouCount"] = engine_.Loaded() ? engine_.PouCount() : 0;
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
         proto::ServiceName(proto::Service::GetTaskStats),
         proto::ServiceName(proto::Service::GetTrace),
         proto::ServiceName(proto::Service::SetTrace),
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
          proto::ServiceName(proto::Service::GetAlarms),
          proto::ServiceName(proto::Service::AckAlarms),
          proto::ServiceName(proto::Service::RaiseAlarmEvent),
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
                            {"ipWhitelist", !s.allowIps.empty()},
                            // users=true 时上位机必须先 Login（令牌那套此时不生效）
                            {"users", !s.access.IsDefault()},
                            {"userCount", static_cast<int>(s.access.users.size())}};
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
    const std::string want =
        req.value("state", std::string());  // run/pause/stop（容忍全称）
    // IEC 61131-3 的运行模式不止三态：复位（冷/热/出厂）与单周期是一次性动作，
    // 执行完仍回到原状态（origin 会停机），所以不进 RunState 枚举，在这里单独分派。
    std::string low;
    low.reserve(want.size());
    for (char c : want) low += static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (low == "origin" || low == "resetorigin") {
        std::string err;
        if (!engine_.ResetOrigin(&err))
            return proto::MakeErr(proto::kInternal,
                                  "出厂复位失败: " + err);
        json body = proto::MakeOk();
        body["action"] = "originReset";
        body["state"] = StateCode(engine_.State());
        return body;
    }
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded,
                              "工程未装载，无法切换运行状态");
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
    const int rawMax = req.value("max", 200);
    const std::size_t maxN =
        rawMax <= 0 ? 0 : static_cast<std::size_t>((std::min)(rawMax, 10000));
    const bool unackedOnly = req.value("unackedOnly", false);
    // 按档屏蔽：与 GetLog 同一套位掩码口径（DiagSeverity 只有 4 档，共用一个常量）
    const unsigned severityMask = req.value("severityMask", kDiagAllLevels);
    const int category = req.value("category", -1);
    const auto all = engine_.Diagnostics(maxN, severityMask, category, unackedOnly);
    json entries = json::array();
    for (const auto& d : all) {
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
    json vars = json::object();
    if (req.contains("names") && req["names"].is_array()) {
        // 按需点查：只锁一次按名取值，避免整表 VarsSnapshot 深拷贝（N4）
        std::vector<std::string> names;
        names.reserve(req["names"].size());
        for (const auto& n : req["names"]) {
            if (n.is_string()) names.push_back(n.get<std::string>());
        }
        const auto picked = engine_.VarValues(names);
        for (const auto& name : names) {
            const auto it = picked.find(name);
            if (it != picked.end()) vars[name] = it->second.AsInt();
        }
    } else {
        const auto all = engine_.VarsSnapshot();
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
    // Every value travels as **text**: the runtime interprets it by the declared type
    // (CODESYS stores all recipe data as STRING and interprets it on write). A scalar is
    // one text; an array is one text per element (an ARRAY/STRUCT target, row-major).
    // Keeping the conversion here - and the interpretation in RuntimeEngine - means the
    // editor never has to know the IEC type of a variable.
    std::map<std::string, std::vector<std::string>> texts;
    for (auto it = req["vars"].begin(); it != req["vars"].end(); ++it) {
        const json& v = it.value();
        std::vector<std::string>& out = texts[it.key()];
        auto scalarToText = [](const json& e, std::string& out) {
            if (e.is_boolean()) { out = e.get<bool>() ? "TRUE" : "FALSE"; return true; }
            if (e.is_number_integer()) { out = std::to_string(e.get<long long>()); return true; }
            if (e.is_number_unsigned()) {
                out = std::to_string(e.get<unsigned long long>());
                return true;
            }
            if (e.is_number_float()) {
                char buf[40];
                std::snprintf(buf, sizeof buf, "%.17g", e.get<double>());
                out = buf;
                return true;
            }
            if (e.is_string()) { out = e.get<std::string>(); return true; }
            return false;
        };
        if (v.is_array()) {
            for (const json& e : v) {
                std::string one;
                if (!scalarToText(e, one))
                    return proto::MakeErr(proto::kBadRequest,
                                          "变量 " + it.key() +
                                              " 的数组里只能是数字、布尔或字符串");
                out.push_back(std::move(one));
            }
            if (out.empty())
                return proto::MakeErr(proto::kBadRequest,
                                      "变量 " + it.key() + " 的数组是空的");
            continue;
        }
        std::string one;
        if (scalarToText(v, one)) {
            out.push_back(std::move(one));
            continue;
        }
        return proto::MakeErr(
            proto::kBadRequest,
            "变量 " + it.key() + " 的值必须是数字、布尔、字符串或数组");
    }
    std::vector<std::pair<std::string, std::string>> rejected;
    const std::size_t applied = engine_.SetTextValues(texts, &rejected);
    json body = proto::MakeOk();
    body["applied"] = applied;
    json skipped = json::array();
    json reasons = json::array();
    for (const auto& r : rejected) {
        skipped.push_back(r.first);
        reasons.push_back({{"name", r.first}, {"why", r.second}});
    }
    body["skipped"] = std::move(skipped);
    body["rejected"] = std::move(reasons);
    if (applied == 0 && !rejected.empty()) {
        // 一条都没写进去：错误码之外仍把逐条原因带回（只留第一条文本的话，上位机面对
        // "Ghost 不存在 / arr 个数不符"这种两处问题就只能猜）。
        json errBody = proto::MakeErr(proto::kBadRequest,
                                      "变量 " + rejected.front().first +
                                          " 没有写入：" + rejected.front().second);
        errBody["applied"] = applied;
        errBody["skipped"] = body["skipped"];
        errBody["rejected"] = body["rejected"];
        return errBody;
    }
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
    const auto types = engine_.VarTypesSnapshot();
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
        const std::string p = engine_.ProjectPathSnapshot();
        const size_t sep = p.find_last_of("/\\");
        return sep == std::string::npos ? std::string() : p.substr(0, sep);
    }();
    static std::atomic<std::uint64_t> s_dlTmpSeq{0};
    const std::string tmpPath =
        (std::filesystem::temp_directory_path() /
         ("ladderapp_download_" + std::to_string(::GetCurrentProcessId()) + "_" +
          std::to_string(++s_dlTmpSeq) + ".ldproj"))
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
    // 完整下载 = 换应用：旧工程的报警记录对新程序没有意义（报警名可能复用，
    // 语义却已经不同）。内存与文件一起清空，不给重启留下上一版的历史。
    engine_.ClearAlarmHistory();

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
    const std::string path = engine_.ProjectPathSnapshot();
    json body = proto::MakeOk();
    body["name"] = ProjectStem(path);
    body["path"] = path;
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
    const std::string path = engine_.ProjectPathSnapshot();
    json body = proto::MakeOk();
    body["name"] = ProjectStem(path);
    body["path"] = path;
    body["bytes"] = text.size();
    body["taskCount"] = engine_.ScheduleSnapshot().size();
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

    std::wstring cmd = L"\"" + SystemNetshPath() + L"\" interface ipv4 set address name=\"" +
                       wName + L"\" ";
    std::string staticDesc;
    if (dhcp) {
        cmd += L"source=dhcp";
    } else {
        const std::string ip = req.value("ip", target->ip);
        const std::string mask = req.value("mask", target->mask);
        const std::string gw =
            req.contains("gateway") ? req.value("gateway", std::string())
                                    : target->gateway;
        if (!IsStrictIpv4(ip) || !IsStrictIpv4(mask) || (!gw.empty() && !IsStrictIpv4(gw))) {
            return proto::MakeErr(proto::kBadRequest,
                                  "非法的 IPv4 地址、子网掩码或网关格式");
        }
        // IP/掩码/网关已通过严格 IPv4 校验，无注入风险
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

// ---------------------------------------------------------------------------
// 用户与组（身份）
// ---------------------------------------------------------------------------
proto::json DeviceServer::SvcLogin(const proto::json& req, const std::string& peer) {
    const DeviceSettings s = SettingsSnapshot();
    const std::string ip = PeerIpOnly(peer);
    // Login 是"免检"服务里唯一还要过 IP 白名单的：白名单是链路层约束，
    // 与身份无关 —— 不在白名单的机器连登录框都不该看到。
    if (!IpAllowed(ip, s.allowIps))
        return proto::MakeErr(proto::kPermission, "IP 不在白名单（" + ip + "）");
    if (s.access.IsDefault()) {
        // 没配用户 = 不做身份校验。这里如实回 enabled=false，**不**伪造一个登录成功：
        // 上位机据此跳过登录框；伪造成功会让"设备其实不设防"这件事看不出来。
        json body = proto::MakeOk();
        body["enabled"] = false;
        return body;
    }
    const auto now = std::chrono::steady_clock::now();
    {
        std::lock_guard<std::mutex> lk(loginMtx_);
        const auto it = loginFails_.find(ip);
        if (it != loginFails_.end() && now < it->second.lockedUntil) {
            return proto::MakeErr(proto::kForbidden, "登录失败次数过多，请稍后再试");
        }
    }
    const std::string user = req.value("user", std::string());
    const std::string pass = req.value("password", std::string());
    const ladderapp::UserAccount* u = s.access.Find(user);
    bool authed = false;
    if (u != nullptr && u->enabled) {
        authed = ladderapp::VerifyPassword(*u, pass);
    } else {
        // 消除用户名枚举计时侧信道：用户不存在或已禁用时仍做一次等价 PBKDF2 计算
        static const std::string kDummySalt = "00112233445566778899aabbccddeeff";
        (void)ladderapp::DerivePasswordHash(pass, kDummySalt);
    }
    if (!authed) {
        {
            std::lock_guard<std::mutex> lk(loginMtx_);
            auto& st = loginFails_[ip];
            if (++st.fails >= 8) {
                st.lockedUntil = now + std::chrono::seconds(10);
                st.fails = 0;
            }
            if (loginFails_.size() > 256) loginFails_.clear();
        }
        engine_.Log("设备服务: 登录失败（用户「" + user + "」，" + peer + "）");
        // 不区分"用户不存在"与"口令错误"：区分等于告诉攻击者哪些用户名存在。
        return proto::MakeErr(proto::kForbidden, "用户不存在或口令错误");
    }
    {
        std::lock_guard<std::mutex> lk(loginMtx_);
        loginFails_.erase(ip);
    }
    const std::string token = ladderapp::RandomHex(16);
    {
        std::lock_guard<std::mutex> lk(sessionsMtx_);
        constexpr auto kSessionIdleTtl = std::chrono::hours(24);
        for (auto it = sessions_.begin(); it != sessions_.end();) {
            if (it->second.lastActive.time_since_epoch().count() != 0 &&
                now - it->second.lastActive > kSessionIdleTtl) {
                it = sessions_.erase(it);
            } else {
                ++it;
            }
        }
        constexpr std::size_t kMaxSessions = 64;
        while (sessions_.size() >= kMaxSessions) {
            auto oldest = sessions_.begin();
            for (auto it = sessions_.begin(); it != sessions_.end(); ++it) {
                if (it->second.lastActive < oldest->second.lastActive) oldest = it;
            }
            sessions_.erase(oldest);
        }
        sessions_[token] = Session{u->name, u->Mask(), now};
    }
    engine_.Log("设备服务: 登录 " + u->name + "（组 " + u->group + "，" + peer + "）");
    json body = proto::MakeOk();
    body["enabled"] = true;
    body["token"] = token;
    body["user"] = u->name;
    body["group"] = u->group;
    body["mask"] = u->Mask();
    json perms = json::array();
    for (const auto& n : ladderapp::PermissionNames())
        if ((u->Mask() & n.bit) != 0) perms.push_back(n.id);
    body["permissions"] = std::move(perms);
    return body;
}

proto::json DeviceServer::SvcLogout(const proto::json& req) {
    const std::string token = req.value("token", std::string());
    bool released = false;
    std::string user;
    {
        std::lock_guard<std::mutex> lk(sessionsMtx_);
        const auto it = sessions_.find(token);
        if (it != sessions_.end()) {
            user = it->second.user;
            sessions_.erase(it);
            released = true;
        }
    }
    if (released) engine_.Log("[审计] 登出 " + user);
    // 幂等：令牌本来就无效也回 ok（断开重连时重复登出不该报错）
    json body = proto::MakeOk();
    body["released"] = released;
    return body;
}

proto::json DeviceServer::SvcGetUsers() {
    const DeviceSettings s = SettingsSnapshot();
    json body = proto::MakeOk();
    body["enabled"] = !s.access.IsDefault();
    json users = json::array();
    for (const auto& u : s.access.users) {
        json uj;
        uj["name"] = u.name;
        uj["group"] = u.group;
        uj["enabled"] = u.enabled;
        uj["hasPassword"] = u.HasPassword();
        // salt/hash **不出设备**：界面改口令时是"写新口令"，不是"读旧口令"。
        users.push_back(std::move(uj));
    }
    body["users"] = std::move(users);
    json groups = json::array();
    for (const auto& g : ladderapp::BuiltinGroups()) {
        json perms = json::array();
        for (const auto& n : ladderapp::PermissionNames())
            if ((g.mask & n.bit) != 0) perms.push_back(n.id);
        groups.push_back(json{{"id", g.id},
                              {"zh", g.zh},
                              {"mask", g.mask},
                              {"permissions", std::move(perms)}});
    }
    body["groups"] = std::move(groups);
    body["minPasswordLength"] = s.access.policy.minLength;
    body["policy"] = s.access.policy.ToJson();
    {
        std::lock_guard<std::mutex> lk(settingsMtx_);
        body["version"] = usersVersion_;
    }
    return body;
}

proto::json DeviceServer::SvcSetUsers(const proto::json& req) {
    if (!req.contains("users") || !req["users"].is_array())
        return proto::MakeErr(proto::kBadRequest, "缺少 users 数组");

    DeviceSettings cur = SettingsSnapshot();
    ladderapp::AccessConfig next;
    next.policy = cur.access.policy;
    if (req.contains("policy") && !req["policy"].is_null()) {
        std::string perr;
        if (!ladderapp::PasswordPolicy::FromJson(req["policy"], next.policy, perr))
            return proto::MakeErr(proto::kBadRequest, perr);
    }
    for (const auto& uj : req["users"]) {
        if (!uj.is_object())
            return proto::MakeErr(proto::kBadRequest, "users[] 必须是对象");
        ladderapp::UserAccount u;
        u.name = uj.value("name", std::string());
        u.group = uj.value("group", std::string("Guest"));
        u.enabled = uj.value("enabled", true);
        const std::string pass = uj.value("password", std::string());
        if (!pass.empty()) {
            std::string perr;
            if (!ladderapp::ValidatePasswordPolicy(pass, next.policy, perr)) {
                return proto::MakeErr(proto::kBadRequest, "用户 " + u.name + " 的" + perr);
            }
            u = ladderapp::MakeUser(u.name, u.group, pass);
            u.enabled = uj.value("enabled", true);
        } else {
            // 不传口令 = 保留原口令（界面改组/停用时不必知道旧口令）
            const ladderapp::UserAccount* old = cur.access.Find(u.name);
            if (old != nullptr) {
                u.salt = old->salt;
                u.hash = old->hash;
            }
        }
        next.users.push_back(std::move(u));
    }
    ladderapp::AccessConfig cleaned;
    std::string err;
    if (!ladderapp::AccessConfig::ValidateAndReplace(next, cleaned, err))
        return proto::MakeErr(proto::kBadRequest, err);

    DeviceSettings updated;
    ladderapp::AccessConfig prevAccess;
    std::uint64_t newVersion = 0;
    const bool hasExpectedVersion = req.contains("expectedVersion") && req["expectedVersion"].is_number_unsigned();
    const std::uint64_t expectedVersion = hasExpectedVersion ? req["expectedVersion"].get<std::uint64_t>() : 0;
    {
        std::lock_guard<std::mutex> lk(settingsMtx_);
        if (hasExpectedVersion && expectedVersion != usersVersion_) {
            return proto::MakeErr(proto::kBadRequest,
                                  "用户表已被其他客户端修改（版本冲突），请刷新后重试");
        }
        prevAccess = settings_.access;
        settings_.access = cleaned;   // 只覆盖 access，避免并发覆盖 SetSettings 的其他字段
        ++usersVersion_;
        newVersion = usersVersion_;
        updated = settings_;
    }
    // 精准吊销受影响用户的旧会话（被删、停用、改组、改口令）；未变更用户的会话继续有效
    {
        std::lock_guard<std::mutex> lk(sessionsMtx_);
        for (auto it = sessions_.begin(); it != sessions_.end();) {
            const ladderapp::UserAccount* oldU = prevAccess.Find(it->second.user);
            const ladderapp::UserAccount* newU = cleaned.Find(it->second.user);
            const bool unchanged =
                oldU != nullptr && newU != nullptr && newU->enabled &&
                newU->Mask() == oldU->Mask() && newU->hash == oldU->hash;
            if (!unchanged) {
                it = sessions_.erase(it);
            } else {
                ++it;
            }
        }
    }
    std::string serr;
    if (!updated.Save(settingsPath_, &serr))
        return proto::MakeErr(proto::kInternal, serr);
    engine_.Log("设备服务: 用户表已更新（" + std::to_string(cleaned.users.size()) +
                " 个用户）-> " + settingsPath_);
    json body = proto::MakeOk();
    body["count"] = static_cast<int>(cleaned.users.size());
    body["enabled"] = !cleaned.IsDefault();
    body["version"] = newVersion;
    return body;
}

proto::json DeviceServer::SvcSetSettings(const proto::json& req) {
    if (!req.contains("settings") || !req["settings"].is_object())
        return proto::MakeErr(proto::kBadRequest,
                              "缺少 settings 对象（可先 GetSettings 取回再改）");
    // 在单次锁内叠加覆盖，防止与 SetUsers 并发时发生 Lost Update
    DeviceSettings next;
    {
        std::lock_guard<std::mutex> lk(settingsMtx_);
        settings_.OverlayFromJson(req["settings"]);   // 用户表不在这条路上改（见其注释）
        next = settings_;
    }
    std::string err;
    if (!next.Save(settingsPath_, &err)) {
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
    const ProjectDoc p = engine_.ProjectSnapshot();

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

    const std::string path = engine_.ProjectPathSnapshot();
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

proto::json DeviceServer::SvcGetTaskStats() {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载");
    const auto stats = engine_.TaskStatsSnapshot();
    json tasks = json::array();
    for (const auto& s : stats) {
        tasks.push_back(json{
            {"name", s.name},
            {"type", s.type},
            {"state", s.state},
            {"intervalUs", s.intervalUs},
            {"priority", s.priority},
            {"watchdogUs", s.watchdogUs},
            {"watchdogEnable", s.watchdogEnable},
            {"watchdogSensitivity", s.watchdogSensitivity},
            {"lastUs", s.lastUs},
            {"minUs", s.minUs},
            {"maxUs", s.maxUs},
            {"lastIntervalUs", s.lastIntervalUs},
            {"avgIntervalUs", s.avgIntervalUs},
            {"maxJitterUs", s.maxJitterUs},
            {"activations", s.activations},
            {"overruns", s.overruns},
            {"segs", s.segs},
        });
    }
    json body = proto::MakeOk();
    // scheduled=false = 工程没有任务表，运行期每周期全段执行（不是"任务全是 0"）
    body["scheduled"] = engine_.TaskScheduled();
    body["basePeriodUs"] = engine_.BasePeriodUs();
    body["tasks"] = std::move(tasks);
    return body;
}

// ---- Trace 采样记录（GetTrace 0x0052 / SetTrace 0x0053）----

namespace {

// Trace 配置的 JSON 形态：GetTrace 回读与 SetTrace 下发共用一份，字段名不能分叉。
// `name`/`task` 只在非缺省时出现；`trace` 这个名字标识对象，不属于 TraceConfig
//（运行时把它存在通道上），所以由调用方单独带走。
json TraceConfigToJson(const TraceConfig& c) {
    json vars = json::array();
    for (const auto& v : c.vars) vars.push_back(v);
    return json{{"task", c.task},
                {"vars", std::move(vars)},
                {"decimation", c.decimation},
                {"capacity", c.capacity},
                {"triggerVar", c.triggerVar},
                {"triggerEdge", TraceEdgeName(c.triggerEdge)},
                {"triggerExpr", c.triggerExpr},
                {"triggerLevel", c.triggerLevel},
                {"triggerTolerance", c.triggerTolerance},
                {"triggerHysteresis", c.triggerHysteresis},
                {"preTrigger", c.preTrigger},
                {"postTrigger", c.postTrigger},
                {"repeatTrigger", c.repeatTrigger}};
}

// 解析失败（triggerEdge 拼错）返回 false 并给原因：静默退回 rising 会让
// "触发条件写错了"表现成"怎么也不触发"，比报错难查得多。
bool TraceConfigFromJson(const json& j, TraceConfig* out, std::string* err) {
    if (!j.is_object()) {
        if (err != nullptr) *err = "config 必须是对象";
        return false;
    }
    TraceConfig c;
    c.task = j.value("task", std::string());
    if (j.contains("vars")) {
        if (!j["vars"].is_array()) {
            if (err != nullptr) *err = "config.vars 必须是字符串数组";
            return false;
        }
        for (const auto& v : j["vars"])
            if (v.is_string()) c.vars.push_back(v.get<std::string>());
    }
    c.decimation = j.value("decimation", 1);
    c.capacity = j.value("capacity", static_cast<std::size_t>(1024));
    c.triggerVar = j.value("triggerVar", std::string());
    c.triggerExpr = j.value("triggerExpr", std::string());
    c.preTrigger = j.value("preTrigger", 0);
    c.postTrigger = j.value("postTrigger", 0);
    c.repeatTrigger = j.value("repeatTrigger", false);
    if (j.contains("triggerEdge") && j["triggerEdge"].is_string()) {
        if (!TraceEdgeFromName(j["triggerEdge"].get<std::string>(), c.triggerEdge)) {
            if (err != nullptr) *err = "未知的 triggerEdge: " + j["triggerEdge"].get<std::string>();
            return false;
        }
    }
    // Level triggers need a threshold; a wrong type or a non-finite value is refused
    // instead of silently becoming 0 (which would look like "never triggers" or, worse,
    // "triggers on every missing sample").
    if (j.contains("triggerLevel") && !j["triggerLevel"].is_null()) {
        if (!j["triggerLevel"].is_number()) {
            if (err != nullptr) *err = "config.triggerLevel 必须是数值";
            return false;
        }
        c.triggerLevel = j["triggerLevel"].get<double>();
        if (!std::isfinite(c.triggerLevel)) {
            if (err != nullptr) *err = "config.triggerLevel 必须是有限数值";
            return false;
        }
    }
    if (j.contains("triggerTolerance") && !j["triggerTolerance"].is_null()) {
        if (!j["triggerTolerance"].is_number()) {
            if (err != nullptr) *err = "config.triggerTolerance 必须是数值";
            return false;
        }
        c.triggerTolerance = j["triggerTolerance"].get<double>();
        if (!std::isfinite(c.triggerTolerance) || c.triggerTolerance < 0.0) {
            if (err != nullptr) *err = "config.triggerTolerance 必须 >= 0";
            return false;
        }
    }
    if (j.contains("triggerHysteresis") && !j["triggerHysteresis"].is_null()) {
        if (!j["triggerHysteresis"].is_number()) {
            if (err != nullptr) *err = "config.triggerHysteresis 必须是数值";
            return false;
        }
        c.triggerHysteresis = j["triggerHysteresis"].get<double>();
        if (!std::isfinite(c.triggerHysteresis) || c.triggerHysteresis < 0.0) {
            if (err != nullptr) *err = "config.triggerHysteresis 必须 >= 0";
            return false;
        }
    }
    *out = c;
    return true;
}

}  // namespace

proto::json DeviceServer::SvcGetTrace(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载");
    // 名字缺省 = 第一个对象（改造前只有一个对象，老上位机的请求照旧能读）。
    const std::string name = req.value("name", std::string());
    if (!name.empty() && !engine_.TraceState(name, 1).exists)
        return proto::MakeErr(proto::kBadRequest, "没有这个 Trace: " + name);
    // format=csv：直接把整个缓冲导出成文本。上位机的"导出 CSV"走这条，不在编辑器
    // 侧再写一份排版逻辑 —— 两份排版迟早会分叉（列序、精度、空值写法）。
    if (req.value("format", std::string()) == "csv") {
        json body = proto::MakeOk();
        body["name"] = name;
        body["csv"] = engine_.TraceCsv(name);
        body["count"] = engine_.TraceSize(name);
        return body;
    }
    // 0/缺省 = 全部。上限与 recorder 的容量上限同口径，别让一次请求把 8MB 帧塞满。
    std::size_t max = req.value("max", static_cast<std::size_t>(0));
    if (max > TraceRecorder::kMaxCapacity) max = TraceRecorder::kMaxCapacity;

    const auto snap = engine_.TraceState(name, max);
    json pts = json::array();
    for (const auto& p : snap.points) {
        json vals = json::array();
        for (double v : p.values) {
            // 读不到的列给 null（不是 0）：0 会被上位机当成一次真实读数拿去判趋势。
            if (std::isnan(v)) vals.push_back(nullptr);
            else vals.push_back(v);
        }
        pts.push_back(json{{"cycle", p.cycle},
                           {"uptimeUs", p.uptimeUs},
                           {"values", std::move(vals)}});
    }
    json names = json::array();
    for (const auto& n : engine_.TraceNames()) names.push_back(n);
    json body = proto::MakeOk();
    body["name"] = snap.name;
    body["names"] = std::move(names);
    body["exists"] = snap.exists;
    body["armed"] = snap.armed;
    body["triggered"] = snap.triggered;
    body["triggerCycle"] = snap.triggerCycle;
    body["triggerCount"] = snap.triggerCount;
    body["count"] = snap.total;
    body["capacity"] = snap.config.capacity;
    body["config"] = TraceConfigToJson(snap.config);
    body["points"] = std::move(pts);
    return body;
}

proto::json DeviceServer::SvcSetTrace(const proto::json& req) {
    const std::string action = req.value("action", std::string("config"));
    std::string name = req.value("name", std::string());
    if (action == "config") {
        const json cj = req.value("config", json::object());
        // 名字既可以放顶层（与 start/stop/remove 一致），也可以放 config 里
        //（工程对象是 `{name, ...}` 一整份，编辑器直接把它发过来最省事）。
        if (name.empty() && cj.is_object() && cj.contains("name") &&
            cj["name"].is_string())
            name = cj["name"].get<std::string>();
        TraceConfig cfg;
        std::string err;
        if (!TraceConfigFromJson(cj, &cfg, &err))
            return proto::MakeErr(proto::kBadRequest, err);
        if (name.empty()) name = "Trace";
        if (name.size() > 64)
            return proto::MakeErr(proto::kBadRequest, "Trace 名字最长 64 个字符");
        // 配置即清空：改了变量表还留着旧点，列就对不上了（每一列的语义都变了）。
        engine_.ConfigureTrace(name, cfg);
    } else if (action == "start" || action == "stop") {
        if (!name.empty() && !engine_.TraceState(name, 1).exists)
            return proto::MakeErr(proto::kBadRequest, "没有这个 Trace: " + name);
        engine_.SetTraceArmed(name, action == "start");
    } else if (action == "clear") {
        if (!name.empty() && !engine_.TraceState(name, 1).exists)
            return proto::MakeErr(proto::kBadRequest, "没有这个 Trace: " + name);
        engine_.ClearTrace(name);
    } else if (action == "remove") {
        // 删除要明确指名：空名字的含义是"第一个对象"，拿它来删会误删。
        if (name.empty())
            return proto::MakeErr(proto::kBadRequest, "删除 Trace 需要 name");
        if (!engine_.RemoveTrace(name))
            return proto::MakeErr(proto::kBadRequest, "没有这个 Trace: " + name);
    } else {
        return proto::MakeErr(proto::kBadRequest, "未知的 action: " + action);
    }
    // 只取一条点：这一响应用的只有状态与计数，把整段采样点拷一遍（可能是几万点）
    // 是在扫描锁内白花钱。
    const auto snap = engine_.TraceState(name, 1);
    json names = json::array();
    for (const auto& n : engine_.TraceNames()) names.push_back(n);
    json body = proto::MakeOk();
    body["name"] = snap.name.empty() ? name : snap.name;
    body["names"] = std::move(names);
    body["exists"] = snap.exists;
    body["armed"] = snap.armed;
    body["triggered"] = snap.triggered;
    body["count"] = snap.total;
    body["config"] = TraceConfigToJson(snap.config);
    return body;
}

// ---- Alarms (GetAlarms 0x00A0 / AckAlarms 0x00A1) ----
//
// Definitions live in the project (handed to AlarmEngine on load); the state is evaluated
// by the scan thread every cycle. This layer only snapshots and acknowledges - it does not
// judge conditions here, because there must be exactly one judge (AlarmEngine::Evaluate).
proto::json DeviceServer::SvcGetAlarms(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载");
    std::size_t maxEvents = req.value("maxEvents", static_cast<std::size_t>(200));
    // 报警文本列表语言：空 = 缺省列；未知语言由引擎回落缺省列。
    std::string lang;
    if (req.contains("lang")) {
        if (!req.at("lang").is_string())
            return proto::MakeErr(proto::kBadRequest, "lang 必须是字符串");
        lang = req.at("lang").get<std::string>();
    }
    // 上限跟着工程的报警存储口径走（对侧 GetMaxRecordCount 就是存储对象换算出的条数）：
    // 配得比 500 大时，上位机要能真取到那么多，而不是被一个编译期常量夹住。
    const std::size_t cap = engine_.Alarms().Capacity();
    if (maxEvents == 0 || maxEvents > cap) maxEvents = cap;
    const auto snap = engine_.Alarms().Snapshot(maxEvents, lang);

    // 报警列表按优先级排（数值小 = 更紧急，与内建三档 Error10/Warning30/Info100 同向），
    // 同级再按名字（大小写不敏感）—— 现场扫一眼先看到最该处理的。确认仍按名字寻址，
    // 所以排序不影响语义。
    json alarms = json::array();
    {
        const std::size_t rows =
            std::min<std::size_t>(snap.defs.size(), snap.states.size());
        std::vector<std::size_t> order(rows);
        std::iota(order.begin(), order.end(), std::size_t{0});
        const auto lower = [](const std::string& s) {
            std::string out;
            out.reserve(s.size());
            for (unsigned char c : s) out += static_cast<char>(std::tolower(c));
            return out;
        };
        std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) {
            const AlarmRuntime& sa = snap.states[a];
            const AlarmRuntime& sb = snap.states[b];
            if (sa.cls.priority != sb.cls.priority) return sa.cls.priority < sb.cls.priority;
            return lower(snap.defs[a].name) < lower(snap.defs[b].name);
        });
        for (const std::size_t i : order) {
            const AlarmDef& d = snap.defs[i];
            const AlarmRuntime& st = snap.states[i];
            json aj;
            aj["name"] = d.name;
            aj["message"] = d.message.empty() ? d.name : d.message;
            // 主消息 + 附加消息（对侧 ##<报警ID>##_<n> 的那几列）。只有一条时不发，
            // 老上位机看到的回包形状不变。
            if (i < snap.defMessages.size() && snap.defMessages[i].size() > 1)
                aj["messages"] = snap.defMessages[i];
            aj["var"] = d.var;
            aj["kind"] = AlarmKindName(d.kind);
            aj["class"] = st.cls.name;            // 类是对象：等级列直接印类名
            aj["priority"] = st.cls.priority;
            aj["ack"] = AlarmAckMethodName(st.cls.ack);
            aj["archiving"] = st.cls.archiving;
            if (st.cls.acknowledgeSeparately) aj["acknowledgeSeparately"] = true;
            if (!st.cls.minAckGroup.empty()) aj["minAckGroup"] = st.cls.minAckGroup;
            aj["group"] = st.group;   // 归属由容器给出，引擎按同序带出来
            aj["enabled"] = d.enabled;
            aj["limit"] = d.limit;
            if (d.kind == AlarmKind::InArea || d.kind == AlarmKind::OutOfArea)
                aj["limitHigh"] = d.limitHigh;
            aj["deadband"] = d.deadband;
            aj["delayMs"] = d.delayMs;
            if (d.minPendingTimeMs > 0) aj["minPendingTimeMs"] = d.minPendingTimeMs;
            aj["active"] = st.active;
            aj["pending"] = st.pending;
            aj["acked"] = !st.unacked;
            aj["shadowed"] = st.shadowed;   // 被活动中的上级报警自动确认掉（纹波抑制）
            aj["higherPrio"] = d.higherPrioName;
            if (!st.latchValues.empty() || !st.latchTexts.empty()) {
                json lv = json::object();
                for (const auto& kv : st.latchValues) lv[kv.first] = kv.second;
                for (const auto& kv : st.latchTexts) lv[kv.first] = kv.second;
                aj["latchValues"] = std::move(lv);
            }
            aj["readable"] = st.readable;
            // Unreadable -> null, not 0: a below-limit alarm on a mistyped name would
            // otherwise look like a real reading and never clear.
            if (st.readable) aj["value"] = st.value;
            else aj["value"] = nullptr;
            aj["activeSinceMs"] = st.activeSinceMs;
            aj["clearedSinceMs"] = st.clearedSinceMs;
            aj["ackedSinceMs"] = st.ackedSinceMs;
            if (!st.ackUser.empty()) aj["ackUser"] = st.ackUser;
            if (!st.ackComment.empty()) aj["ackComment"] = st.ackComment;
            aj["raises"] = st.raises;
            // Resolve CODESYS class-level DisplayOptions for the alarm's current state
            // ("active" / "acknowledged" / "waiting" / "normal").
            if (!st.cls.displayOptions.empty()) {
                const char* curState = "normal";
                if (st.active && st.unacked) curState = "active";
                else if (st.active && !st.unacked) curState = "acknowledged";
                else if (!st.active && st.unacked) curState = "waiting";
                for (const auto& opt : st.cls.displayOptions) {
                    std::string low = opt.state;
                    for (auto& ch : low)
                        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
                    if (low == curState) {
                        json dj = json::object();
                        if (!opt.fgColor.empty()) dj["fgColor"] = opt.fgColor;
                        if (!opt.bgColor.empty()) dj["bgColor"] = opt.bgColor;
                        if (!opt.fontName.empty()) dj["fontName"] = opt.fontName;
                        if (opt.fontSize > 0) dj["fontSize"] = opt.fontSize;
                        if (opt.bold) dj["bold"] = true;
                        if (opt.italic) dj["italic"] = true;
                        if (!opt.bitmap.empty()) dj["bitmap"] = opt.bitmap;
                        if (opt.transparent) dj["transparent"] = true;
                        if (!opt.transparentColor.empty())
                            dj["transparentColor"] = opt.transparentColor;
                        if (!dj.empty()) aj["display"] = std::move(dj);
                        break;
                    }
                }
            }
            alarms.push_back(std::move(aj));
        }
    }
    json events = json::array();
    for (const auto& e : snap.events) {
        json ej{{"seq", e.seq},
                {"uptimeMs", e.uptimeMs},
                {"wallClock", e.wallClock},
                {"name", e.name},
                {"message", e.message},
                {"class", e.className},
                {"priority", e.priority},
                {"event", e.event},
                {"value", e.value}};
        // 主消息 ID / 组：老历史记录没有这两个字段，就不写（不伪造归属）。
        if (!e.messageId.empty()) ej["messageId"] = e.messageId;
        if (!e.group.empty()) ej["group"] = e.group;
        // 附加消息按请求语言取词；只有主消息时不发，回包形状与改造前一致。
        if (e.messages.size() > 1) ej["messages"] = e.messages;
        if (!e.latchValues.empty() || !e.latchTexts.empty()) {
            json lv = json::object();
            for (const auto& kv : e.latchValues) lv[kv.first] = kv.second;
            for (const auto& kv : e.latchTexts) lv[kv.first] = kv.second;
            ej["latchValues"] = std::move(lv);
        }
        if (!e.ackUser.empty()) ej["ackUser"] = e.ackUser;
        if (!e.ackComment.empty()) ej["ackComment"] = e.ackComment;
        events.push_back(std::move(ej));
    }
    json body = proto::MakeOk();
    body["configured"] = snap.configured;
    body["active"] = snap.active;
    body["unacked"] = snap.unacked;
    // 组名表一起回：上位机的"按组过滤"下拉要能列出**没有报警的组**（对侧的过滤串
    // 就是组名列表或 __All，只看行里的组名会漏掉空组）。
    const ProjectDoc snapDoc = engine_.ProjectSnapshot();
    json groups = json::array();
    for (const auto& g : snapDoc.alarms.groups) groups.push_back(g.name);
    body["groups"] = std::move(groups);
    // 文本列表语言表：上位机的语言下拉按它填；没有文本列表的工程就是空数组。
    json languages = json::array();
    std::string defaultLanguage;
    for (const auto& g : snapDoc.alarms.groups) {
        if (g.textList.IsDefault()) continue;
        if (defaultLanguage.empty()) defaultLanguage = g.textList.defaultLanguage;
        const auto addLang = [&languages](const std::string& code) {
            if (code.empty()) return;
            for (const auto& v : languages)
                if (v.get<std::string>() == code) return;
            languages.push_back(code);
        };
        addLang(g.textList.defaultLanguage);
        for (const auto& code : g.textList.languages) addLang(code);
    }
    std::sort(languages.begin(), languages.end(),
              [](const json& a, const json& b) {
                  return a.get<std::string>() < b.get<std::string>();
              });
    body["languages"] = std::move(languages);
    body["defaultLanguage"] = defaultLanguage;
    body["alarms"] = std::move(alarms);
    body["events"] = std::move(events);
    return body;
}

proto::json DeviceServer::SvcAckAlarms(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载");
    const bool all = req.value("all", false);
    std::vector<std::string> names;
    if (req.contains("names")) {
        if (!req.at("names").is_array())
            return proto::MakeErr(proto::kBadRequest, "names 必须是字符串数组");
        for (const auto& n : req.at("names"))
            if (n.is_string()) names.push_back(n.get<std::string>());
    }
    // Empty request: refuse instead of silently acknowledging everything.
    if (!all && names.empty())
        return proto::MakeErr(proto::kBadRequest, "缺少 names 或 all:true");
    // Per-class acknowledgement permission check when user management is active.
    AlarmEngine::AckFilter allowAck;
    const DeviceSettings s = SettingsSnapshot();
    if (!s.access.IsDefault()) {
        auto groupRank = [](const std::string& g) -> int {
            std::string low;
            low.reserve(g.size());
            for (unsigned char ch : g) low += static_cast<char>(std::tolower(ch));
            if (low == "guest") return 0;
            if (low == "operator") return 1;
            if (low == "developer") return 2;
            if (low == "administrator") return 3;
            return -1;
        };
        int callerRank = -1;
        Session sess;
        const std::string tok = req.value("token", std::string());
        if (!tok.empty() && LookupSession(tok, sess)) {
            if (const ladderapp::UserAccount* u = s.access.Find(sess.user))
                callerRank = groupRank(u->group);
        }
        allowAck = [callerRank, groupRank](const AlarmClassState& cls) {
            if (cls.minAckGroup.empty()) return true;
            const int needRank = groupRank(cls.minAckGroup);
            if (needRank < 0) return true;
            return callerRank >= needRank;
        };
    }
    std::string ackUser;
    {
        Session sess;
        const std::string tok = req.value("token", std::string());
        if (!tok.empty() && LookupSession(tok, sess)) ackUser = sess.user;
    }
    if (ackUser.empty()) ackUser = req.value("user", std::string());
    const std::string ackComment = req.value("comment", std::string());
    std::vector<std::string> unknown;
    std::vector<std::string> denied;
    const int acked = engine_.AcknowledgeAlarms(
        names, all, &unknown, allowAck, &denied, ackUser, ackComment);
    // 确认事件（ack）也属于历史：Acknowledge 只写内存队列，这里补一次落盘。
    // 没有待落盘记录时 Flush 是空操作，不必先判 acked。
    engine_.FlushAlarmHistory();
    if (!denied.empty() && acked == 0 && !all) {
        return proto::MakeErr(proto::kForbidden,
                              "权限不足：当前用户组无权确认所选报警类的报警");
    }
    json body = proto::MakeOk();
    body["acked"] = acked;
    body["unknown"] = unknown;
    if (!denied.empty()) body["denied"] = denied;
    return body;
}

proto::json DeviceServer::SvcRaiseAlarmEvent(const proto::json& req) {
    if (!engine_.Loaded())
        return proto::MakeErr(proto::kNotLoaded, "工程未装载");
    const std::string name = req.value("name", std::string());
    if (name.empty())
        return proto::MakeErr(proto::kBadRequest, "缺少报警名 name");
    if (!engine_.RaiseAlarmEvent(name))
        return proto::MakeErr(proto::kBadRequest, "未找到事件型报警或触发失败: " + name);
    engine_.FlushAlarmHistory();
    json body = proto::MakeOk();
    body["name"] = name;
    return body;
}

proto::json DeviceServer::SvcGetLog(const proto::json& req) {
    std::size_t max = req.value("max", static_cast<std::size_t>(200));
    if (max > 1000) max = 1000;
    // 屏蔽哪几档由上位机决定，服务端只负责按位筛；掩码全开 = 不筛等级。
    const unsigned levelMask = req.value("levelMask", kLogAllLevels);
    const int category = req.value("category", -1);
    // 成分（对侧日志视图第一列）：空串 = 所有组件。
    const std::string source = req.value("source", std::string());
    // 分页游标：非 0 = 只要 seq 比它更旧的（"较旧一页"）。0 = 从最新开始。
    const std::uint64_t beforeSeq = req.value("beforeSeq", static_cast<std::uint64_t>(0));
    const auto entries =
        engine_.RecentLogEntries(max, levelMask, category, source, beforeSeq);
    json body = proto::MakeOk();
    json arr = json::array();
    for (const auto& e : entries) {
        arr.push_back(json{{"seq", e.seq},
                           {"uptimeMs", e.uptimeMs},
                           {"wallClock", e.wallClock},
                           {"level", e.level},
                           {"category", e.category},
                           {"source", e.source},
                           {"text", e.text}});
    }
    body["entries"] = arr;
    body["count"] = entries.size();
    // 每档条数：给日志页的五个严重性按钮印数字用。**不受 levelMask 影响** ——
    // 被点掉的那一档也要显示"它有多少条"，否则点掉之后就再也看不到该恢复了。
    json counts = json::array();
    for (std::size_t n : engine_.LogLevelCounts(category, source)) counts.push_back(n);
    body["counts"] = counts;
    // 成分下拉框的候选项：缓冲区里出现过的模块名（去重）。与 entries 分开给，
    // 否则一加成分过滤，下拉框里就只剩当前选中的那一个。
    json sources = json::array();
    for (const auto& s : engine_.LogSources()) sources.push_back(s);
    body["sources"] = sources;
    // 环形缓冲的首尾序号：上位机据此判"还有没有更旧的一页"，不用试探性多取一条。
    const auto range = engine_.LogSeqRange();
    body["firstSeq"] = range.first;
    body["lastSeq"] = range.second;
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
        modbus["map"] = modbus_->MapSnapshot().ToJson();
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
