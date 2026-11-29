// Modbus TCP 服务端实现：Winsock 监听 + MBAP 组帧 + 功能码分发到 RuntimeEngine。
// 地址语义、数据形态见 ModbusMap.h；本文件只负责线上协议与读写落地。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include "ModbusServer.h"

// winsock2 必须先于 windows.h（否则报 SECURITY_ATTRIBUTES 未定义）
#include <winsock2.h>
#include <ws2tcpip.h>

#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <map>

#include "RuntimeEngine.h"

namespace ladderapp {
namespace rt {

namespace {

// Modbus 异常码（应答功能码 = 请求功能码 | 0x80，第二字节为异常码）
constexpr std::uint8_t kExIllegalFunc = 0x01;  // 不支持的功能码
constexpr std::uint8_t kExIllegalAddr = 0x02;  // 地址越界 / 写只读区
constexpr std::uint8_t kExIllegalValue = 0x03;  // 数量/取值非法
constexpr std::uint8_t kExSlaveFail = 0x04;    // 从站内部故障

// 各功能码的规格上限（Modbus 应用协议 V1.1b3）
constexpr int kMaxReadBits = 2000;
constexpr int kMaxReadRegs = 125;
constexpr int kMaxWriteBits = 1968;
constexpr int kMaxWriteRegs = 123;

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

int Be16(const std::string& s, std::size_t off) {
    return (static_cast<unsigned char>(s[off]) << 8) |
           static_cast<unsigned char>(s[off + 1]);
}

void PutBe16(std::string& s, int v) {
    s.push_back(static_cast<char>((v >> 8) & 0xFF));
    s.push_back(static_cast<char>(v & 0xFF));
}

// 区域总地址数（线圈/离散 = 位数，寄存器区 = 各条目 count 之和）
int RegionSize(const std::vector<ModbusMapEntry>& region) {
    int total = 0;
    for (const auto& e : region) total += e.count;
    return total;
}

// 找覆盖地址 r 的条目（区域小，线性扫即可；找不到返回 nullptr）
const ModbusMapEntry* EntryAt(const std::vector<ModbusMapEntry>& region, int r) {
    for (const auto& e : region)
        if (r >= e.addr && r < e.addr + e.count) return &e;
    return nullptr;
}

}  // namespace

ModbusServer::ModbusServer(RuntimeEngine& engine) : engine_(engine) {}

ModbusServer::~ModbusServer() { Stop(); }

bool ModbusServer::Start(std::uint16_t port, std::string& err) {
    if (running_.load(std::memory_order_relaxed)) return true;
    if (!EnsureWinsock(err)) return false;

    const SOCKET ls = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ls == INVALID_SOCKET) {
        err = WsaErr("socket");
        return false;
    }
    // 与 DeviceServer 同口径：SO_EXCLUSIVEADDRUSE 防止双实例/端口抢占
    //（Windows 的 SO_REUSEADDR 允许第二个进程强绑同一端口）
    BOOL exclusive = 1;
    ::setsockopt(ls, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                 reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = ::htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) ==
        SOCKET_ERROR) {
        // 502 是保留端口段的常见冲突点：错误信息里带上替代端口建议
        err = "绑定端口 " + std::to_string(port) + " 失败：" + WsaErr("bind") +
              (port == kDefaultPort
                   ? "（502 可能被占用或需管理员权限，可用 --modbusport 换端口，"
                     "如 1502）"
                   : "");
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

    // 地址表按当前工程构建一次；后续随 LoadAndCompile / OnlineChange 递增 loadGen_ 自动刷新
    {
        std::lock_guard<std::mutex> lk(mapMtx_);
        map_ = BuildModbusMap(engine_);
        projectSnap_ = std::make_shared<const ProjectDoc>(engine_.ProjectSnapshot());
        builtGen_ = engine_.LoadGeneration();
    }

    listenSock_ = static_cast<std::uintptr_t>(ls);
    running_.store(true);
    acceptThread_ = std::thread(&ModbusServer::AcceptLoop, this);
    engine_.Log("Modbus TCP 已启动: 0.0.0.0:" + std::to_string(port_) +
                "（单元号 " + std::to_string(kUnitId) +
                "，线圈 " + std::to_string(map_.coils.size()) +
                "，离散输入 " + std::to_string(map_.inputs.size()) +
                "，保持寄存器 " + std::to_string(RegionSize(map_.holding)) +
                "，输入寄存器 " + std::to_string(RegionSize(map_.inputRegs)) + "）");
    return true;
}

void ModbusServer::Stop() {
    if (!running_.exchange(false)) {
        if (acceptThread_.joinable()) acceptThread_.join();
        return;
    }
    if (listenSock_ != static_cast<std::uintptr_t>(~0)) {
        const SOCKET ls = static_cast<SOCKET>(listenSock_);
        listenSock_ = static_cast<std::uintptr_t>(~0);
        ::shutdown(ls, SD_BOTH);
        ::closesocket(ls);
    }
    if (acceptThread_.joinable()) acceptThread_.join();

    {
        std::lock_guard<std::mutex> lk(connsMtx_);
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
        std::lock_guard<std::mutex> lk(connsMtx_);
        conns_.clear();
    }
    engine_.Log("Modbus TCP 已停止");
}

void ModbusServer::AcceptLoop() {
    const SOCKET ls = static_cast<SOCKET>(listenSock_);
    while (running_.load(std::memory_order_relaxed)) {
        sockaddr_in peerAddr{};
        int plen = sizeof(peerAddr);
        const SOCKET cs = ::accept(ls, reinterpret_cast<sockaddr*>(&peerAddr),
                                   &plen);
        if (cs == INVALID_SOCKET) {
            // 同 DeviceServer::AcceptLoop：只有监听套接字关闭才退出，
            // 瞬时错误（如 WSAECONNRESET）记日志后重试
            if (!running_.load(std::memory_order_relaxed))
                break;
            const int wsaerr = ::WSAGetLastError();
            if (wsaerr == WSAENOTSOCK || wsaerr == WSAEINVAL)
                break;
            engine_.Log("Modbus TCP: " + WsaErr("accept"));
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        char ip[INET_ADDRSTRLEN] = {0};
        ::inet_ntop(AF_INET, &peerAddr.sin_addr, ip, sizeof(ip));
        auto conn = std::make_shared<Conn>();
        conn->sock = static_cast<std::uintptr_t>(cs);
        conn->peer = std::string(ip) + ":" +
                     std::to_string(::ntohs(peerAddr.sin_port));
        {
            std::lock_guard<std::mutex> lk(connsMtx_);
            for (auto it = conns_.begin(); it != conns_.end();) {
                if ((*it)->finished.load()) {
                    if ((*it)->thread.joinable()) (*it)->thread.join();
                    it = conns_.erase(it);
                } else {
                    ++it;
                }
            }
            // 限制并发 Modbus TCP 主站数，防止连接耗尽 DoS
            if (conns_.size() >= 32) {
                ::closesocket(cs);
                engine_.Log("Modbus TCP: 连接数已达上限 32，拒绝 " + conn->peer);
                continue;
            }
            conns_.push_back(conn);
        }
        const DWORD ioTimeoutMs = 30000;
        ::setsockopt(cs, SOL_SOCKET, SO_RCVTIMEO,
                     reinterpret_cast<const char*>(&ioTimeoutMs), sizeof(ioTimeoutMs));
        ::setsockopt(cs, SOL_SOCKET, SO_SNDTIMEO,
                     reinterpret_cast<const char*>(&ioTimeoutMs), sizeof(ioTimeoutMs));
        engine_.Log("Modbus TCP: 主站接入 " + conn->peer);
        conn->thread = std::thread(&ModbusServer::ClientLoop, this, conn);
    }
}

void ModbusServer::ClientLoop(std::shared_ptr<Conn> conn) {
    const SOCKET s = static_cast<SOCKET>(conn->sock);
    std::string pending;  // MBAP 分片重组缓冲
    char buf[4096];
    bool alive = true;

    while (alive) {
        const int n = ::recv(s, buf, sizeof(buf), 0);
        if (n <= 0) break;  // 对端关闭 / Stop() 主动断开
        pending.append(buf, static_cast<std::size_t>(n));

        for (;;) {
            if (pending.size() < 6) break;  // 还凑不齐 MBAP 头
            const int tid = Be16(pending, 0);
            const int pid = Be16(pending, 2);
            const int len = Be16(pending, 4);  // 单元号 + PDU 的字节数
            if (len < 2 || len > kMaxAdu - 6) {
                engine_.Log("Modbus TCP: 帧长非法（len=" +
                            std::to_string(len) + "），断开 " + conn->peer);
                alive = false;
                break;
            }
            if (pid != 0) {  // Modbus TCP 协议标识必须为 0
                engine_.Log("Modbus TCP: 协议标识非 0，断开 " + conn->peer);
                alive = false;
                break;
            }
            const std::size_t total = 6 + static_cast<std::size_t>(len);
            if (pending.size() < total) break;  // 等后续分片

            const std::uint8_t unit = static_cast<std::uint8_t>(pending[6]);
            const std::string pdu = pending.substr(7, static_cast<std::size_t>(len) - 1);
            pending.erase(0, total);

            const std::string respdu = HandlePdu(pdu);

            std::string frame;
            PutBe16(frame, tid);
            PutBe16(frame, 0);
            PutBe16(frame, 1 + static_cast<int>(respdu.size()));
            frame.push_back(static_cast<char>(unit));
            frame += respdu;
            if (!SendAll(s, frame)) {
                alive = false;
                break;
            }
        }
    }
    {
        std::lock_guard<std::mutex> lk(connsMtx_);
        if (conn->sock != static_cast<std::uintptr_t>(~0)) {
            const SOCKET own = static_cast<SOCKET>(conn->sock);
            conn->sock = static_cast<std::uintptr_t>(~0);
            ::shutdown(own, SD_BOTH);
            ::closesocket(own);
        }
    }
    conn->finished.store(true);
}

ModbusMap ModbusServer::MapSnapshot() const {
    std::lock_guard<std::mutex> lk(mapMtx_);
    return map_;
}

void ModbusServer::RefreshMapIfStale() {
    const std::uint64_t gen = engine_.LoadGeneration();
    if (gen == builtGen_) return;
    map_ = BuildModbusMap(engine_);
    // 符号权限（禁导/只读）与地址表同源，随同一代刷新；写帧不再逐帧深拷贝工程。
    projectSnap_ = std::make_shared<const ProjectDoc>(engine_.ProjectSnapshot());
    builtGen_ = gen;
    engine_.Log("Modbus TCP 地址映射表已随工程更新（gen=" + std::to_string(gen) +
                "，线圈 " + std::to_string(map_.coils.size()) +
                "，离散输入 " + std::to_string(map_.inputs.size()) +
                "，保持寄存器 " + std::to_string(RegionSize(map_.holding)) +
                "，输入寄存器 " + std::to_string(RegionSize(map_.inputRegs)) + "）");
}

std::string ModbusServer::HandlePdu(const std::string& pdu) {
    if (pdu.empty()) return std::string(1, static_cast<char>(0x80 | 0x01));
    const std::uint8_t func = static_cast<std::uint8_t>(pdu[0]);
    std::string resp;
    int ex = 0;

    std::lock_guard<std::mutex> mapLk(mapMtx_);
    RefreshMapIfStale();

    try {
        switch (func) {
        case 0x01:  // 读线圈
        case 0x02: {  // 读离散输入
            if (pdu.size() != 5) { ex = kExIllegalValue; break; }
            const int addr = Be16(pdu, 1);
            const int qty = Be16(pdu, 3);
            if (qty < 1 || qty > kMaxReadBits) { ex = kExIllegalValue; break; }
            std::string data;
            ex = ReadBits(func == 0x01 ? map_.coils : map_.inputs, addr, qty, data);
            if (ex == 0) {
                resp.push_back(static_cast<char>(func));
                resp += data;
            }
            break;
        }
        case 0x03:  // 读保持寄存器
        case 0x04: {  // 读输入寄存器
            if (pdu.size() != 5) { ex = kExIllegalValue; break; }
            const int addr = Be16(pdu, 1);
            const int qty = Be16(pdu, 3);
            if (qty < 1 || qty > kMaxReadRegs) { ex = kExIllegalValue; break; }
            std::string data;
            ex = ReadRegs(func == 0x03 ? map_.holding : map_.inputRegs, addr,
                          qty, func == 0x04, data);
            if (ex == 0) {
                resp.push_back(static_cast<char>(func));
                resp += data;
            }
            break;
        }
        case 0x05: {  // 写单线圈（值只允许 0x0000 / 0xFF00）
            if (pdu.size() != 5) { ex = kExIllegalValue; break; }
            const int value = Be16(pdu, 3);
            if (value != 0x0000 && value != 0xFF00) {
                ex = kExIllegalValue;
                break;
            }
            int qty = 0;
            ex = WriteBits(Be16(pdu, 1), 1,
                           std::string(1, value == 0xFF00 ? '\x01' : '\x00'), qty);
            if (ex == 0) resp = pdu;  // 原样回显
            break;
        }
        case 0x06: {  // 写单寄存器
            if (pdu.size() != 5) { ex = kExIllegalValue; break; }
            int qty = 0;
            ex = WriteRegs(Be16(pdu, 1), 1, pdu.substr(3, 2), qty);
            if (ex == 0) resp = pdu;  // 原样回显
            break;
        }
        case 0x0F: {  // 写多线圈
            if (pdu.size() < 6) { ex = kExIllegalValue; break; }
            const int addr = Be16(pdu, 1);
            const int qty = Be16(pdu, 3);
            const int byteCount = static_cast<unsigned char>(pdu[5]);
            if (qty < 1 || qty > kMaxWriteBits ||
                byteCount != (qty + 7) / 8 ||
                pdu.size() != 6 + static_cast<std::size_t>(byteCount)) {
                ex = kExIllegalValue;
                break;
            }
            int echoed = 0;
            ex = WriteBits(addr, qty, pdu.substr(6), echoed);
            if (ex == 0) {
                resp.push_back(static_cast<char>(func));
                PutBe16(resp, addr);
                PutBe16(resp, echoed);
            }
            break;
        }
        case 0x10: {  // 写多寄存器
            if (pdu.size() < 6) { ex = kExIllegalValue; break; }
            const int addr = Be16(pdu, 1);
            const int qty = Be16(pdu, 3);
            const int byteCount = static_cast<unsigned char>(pdu[5]);
            if (qty < 1 || qty > kMaxWriteRegs || byteCount != qty * 2 ||
                pdu.size() != 6 + static_cast<std::size_t>(byteCount)) {
                ex = kExIllegalValue;
                break;
            }
            int echoed = 0;
            ex = WriteRegs(addr, qty, pdu.substr(6), echoed);
            if (ex == 0) {
                resp.push_back(static_cast<char>(func));
                PutBe16(resp, addr);
                PutBe16(resp, echoed);
            }
            break;
        }
        default:
            ex = kExIllegalFunc;  // 不在支持清单内
            break;
        }
    } catch (...) {
        ex = kExSlaveFail;  // 内部异常兜底：不能把异常抛出线程
    }

    if (ex != 0) {
        resp.clear();
        resp.push_back(static_cast<char>(func | 0x80));
        resp.push_back(static_cast<char>(ex));
    }
    return resp;
}

int ModbusServer::ReadBits(const std::vector<ModbusMapEntry>& region, int addr,
                           int qty, std::string& out) {
    if (addr < 0 || addr + qty > static_cast<int>(region.size()))
        return kExIllegalAddr;
    // 只取这一帧真正要读的名字：旧实现每帧复制整张变量表（SCADA 10 Hz 轮询
    // 就是每秒 10 次全表拷贝，且与扫描线程共用 varsMtx_）。
    std::vector<std::string> names;
    names.reserve(static_cast<std::size_t>(qty));
    for (int i = 0; i < qty; ++i) names.push_back(region[addr + i].name);
    const auto values = engine_.VarValues(names);
    std::string packed(static_cast<std::size_t>((qty + 7) / 8), '\0');
    for (int i = 0; i < qty; ++i) {
        const ModbusMapEntry& e = region[addr + i];
        bool bit = false;
        const auto it = values.find(e.name);
        if (it != values.end()) bit = it->second.AsInt() != 0;
        if (bit)
            packed[static_cast<std::size_t>(i) / 8] =
                static_cast<char>(static_cast<unsigned char>(
                    packed[static_cast<std::size_t>(i) / 8]) |
                                  (1u << (i % 8)));
    }
    out.clear();
    out.push_back(static_cast<char>(packed.size()));
    out += packed;
    return 0;
}

int ModbusServer::ReadRegs(const std::vector<ModbusMapEntry>& region, int addr,
                           int qty, bool statusRegion, std::string& out) {
    if (addr < 0 || addr + qty > RegionSize(region)) return kExIllegalAddr;

    std::uint16_t status[kInputRegsStatusCount] = {0};
    if (statusRegion) FillStatusRegs(status);
    // 同上：只取本帧要读的变量（状态块那几格不在变量表里）。
    std::vector<std::string> names;
    names.reserve(static_cast<std::size_t>(qty));
    for (int r = addr; r < addr + qty; ++r) {
        if (statusRegion && r < kInputRegsStatusCount) continue;
        const ModbusMapEntry* e = EntryAt(region, r);
        if (e == nullptr) return kExIllegalAddr;
        names.push_back(e->name);
    }
    const auto values = engine_.VarValues(names);

    out.clear();
    out.push_back(static_cast<char>(qty * 2));
    for (int r = addr; r < addr + qty; ++r) {
        int word = 0;
        if (statusRegion && r < kInputRegsStatusCount) {
            word = status[r];  // 状态块按下标直取
        } else {
            const ModbusMapEntry* e = EntryAt(region, r);
            if (e == nullptr) return kExIllegalAddr;  // 区内不应有缺口（防御）
            if (r - e->addr >= kHoldingRegsPerVar) return kExIllegalAddr;
            const bool real = (e->type == "REAL" || e->type == "LREAL");
            const auto it = values.find(e->name);
            const IrValue v =
                it != values.end() ? it->second : IrValue(static_cast<long long>(0));
            std::uint16_t w[kHoldingRegsPerVar] = {0, 0};
            ValueToRegs(v, real, w);
            word = w[r - e->addr];
        }
        PutBe16(out, word);
    }
    return 0;
}

int ModbusServer::WriteBits(int addr, int qty, const std::string& packed,
                            int& echoedQty) {
    if (addr < 0 || addr + qty > static_cast<int>(map_.coils.size()))
        return kExIllegalAddr;
    // 符号权限取自随地址表同代刷新的工程快照（调用方持有 mapMtx_）：
    // 旧实现每帧 ProjectSnapshot()，把整份工程（含全部 POU 源码）深拷贝一次。
    if (!projectSnap_)
        projectSnap_ = std::make_shared<const ProjectDoc>(engine_.ProjectSnapshot());
    const ProjectDoc& proj = *projectSnap_;
    std::map<std::string, long long> updates;
    for (int i = 0; i < qty; ++i) {
        const ModbusMapEntry& e = map_.coils[addr + i];
        if (e.readOnly) return kExIllegalAddr;  // 防御：线圈区不应出现只读项
        // 遵守符号配置权限（禁导或只读符号不允许经 Modbus 写入）
        const SymbolRights rights = SymbolRightsOf(proj, e.name, e.type);
        if (!rights.writable || !IsVarExported(proj, e.name))
            return kExIllegalAddr;
        const bool bit = (static_cast<unsigned char>(
                              packed[static_cast<std::size_t>(i) / 8]) >>
                          (i % 8)) &
                         1u;
        updates[e.name] = bit ? 1 : 0;
    }
    if (!updates.empty()) engine_.SetVars(updates);  // 槽位装载期已预建
    echoedQty = qty;
    return 0;
}

int ModbusServer::WriteRegs(int addr, int qty, const std::string& words,
                            int& echoedQty) {
    if (addr < 0 || addr + qty > RegionSize(map_.holding)) return kExIllegalAddr;

    if (!projectSnap_)
        projectSnap_ = std::make_shared<const ProjectDoc>(engine_.ProjectSnapshot());
    const ProjectDoc& proj = *projectSnap_;
    // 先校验地址与符号权限，按条目收集要覆盖的半字（offset -> value）
    struct PendingEntry {
        const ModbusMapEntry* entry = nullptr;
        std::vector<std::pair<int, std::uint16_t>> halfWords;
    };
    std::map<int, PendingEntry> pending;
    std::vector<int> order;
    std::vector<std::string> names;
    for (int r = addr; r < addr + qty; ++r) {
        const ModbusMapEntry* e = EntryAt(map_.holding, r);
        if (e == nullptr || e->readOnly || e->count != kHoldingRegsPerVar)
            return kExIllegalAddr;
        const SymbolRights rights = SymbolRightsOf(proj, e->name, e->type);
        if (!rights.writable || !IsVarExported(proj, e->name))
            return kExIllegalAddr;
        auto it = pending.find(e->addr);
        if (it == pending.end()) {
            PendingEntry pe;
            pe.entry = e;
            it = pending.emplace(e->addr, std::move(pe)).first;
            order.push_back(e->addr);
            names.push_back(e->name);
        }
        const int off = r - e->addr;
        const std::size_t byteOff =
            static_cast<std::size_t>(r - addr) * 2;
        const std::uint16_t w = static_cast<std::uint16_t>(
            (static_cast<unsigned char>(words[byteOff]) << 8) |
            static_cast<unsigned char>(words[byteOff + 1]));
        it->second.halfWords.emplace_back(off, w);
    }

    // 在 varsMtx_ 内原子完成“读旧 2 寄存器 -> 覆写目标半字 -> 整条写回”，避免扫描线程并发写导致半字撕裂
    bool invalidReal = false;
    if (!order.empty()) {
        engine_.AtomicUpdateValues(
            names,
            [&](const std::map<std::string, IrValue>& current,
                std::map<std::string, IrValue>& updates) -> bool {
                for (const int entryAddr : order) {
                    const auto pit = pending.find(entryAddr);
                    if (pit == pending.end() || pit->second.entry == nullptr) continue;
                    const ModbusMapEntry* e = pit->second.entry;
                    const bool real = (e->type == "REAL" || e->type == "LREAL");
                    const auto vit = current.find(e->name);
                    const IrValue cur = vit != current.end()
                                            ? vit->second
                                            : IrValue(static_cast<long long>(0));
                    std::array<std::uint16_t, kHoldingRegsPerVar> regs{};
                    ValueToRegs(cur, real, regs.data());
                    for (const auto& hw : pit->second.halfWords) {
                        if (hw.first >= 0 && hw.first < kHoldingRegsPerVar)
                            regs[static_cast<std::size_t>(hw.first)] = hw.second;
                    }
                    const IrValue val = RegsToValue(regs.data(), real);
                    if (real && !std::isfinite(val.d)) {
                        invalidReal = true;
                        return false;
                    }
                    updates[e->name] = val;
                }
                return true;
            });
    }
    if (invalidReal) return kExIllegalValue;
    echoedQty = qty;
    return 0;
}

void ModbusServer::FillStatusRegs(std::uint16_t out[kInputRegsStatusCount]) {
    int code = 0;
    switch (engine_.State()) {
    case RunState::Running: code = 1; break;
    case RunState::Paused:  code = 2; break;
    case RunState::Stopped: code = 0; break;
    }
    out[0] = static_cast<std::uint16_t>(code);                 // state
    out[1] = engine_.Loaded() ? 1 : 0;                         // loaded
    const std::uint32_t cyc = static_cast<std::uint32_t>(
        engine_.EffectiveCycleUs());
    out[2] = static_cast<std::uint16_t>(cyc & 0xFFFFu);        // cycleUs 低字
    out[3] = static_cast<std::uint16_t>(cyc >> 16);            // cycleUs 高字
    const auto programs = engine_.ProgramCount();
    out[4] = static_cast<std::uint16_t>(
        programs > 0xFFFF ? 0xFFFF : programs);                // programCount
    const std::uint32_t up = static_cast<std::uint32_t>(
        engine_.UptimeMs() / 1000);                            // uptimeSec
    out[5] = static_cast<std::uint16_t>(up & 0xFFFFu);
    out[6] = static_cast<std::uint16_t>(up >> 16);
    out[7] = 0;                                                // reserved
}

}  // namespace rt
}  // namespace ladderapp
