// 网络驱动框架实现，见 NetworkDriver.h。驱动自己不拥有"什么时候被装载"的
// 知识：NetworkManager 按工程 network 段建驱动，RuntimeEngine 在装载期调用。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include "NetworkDriver.h"
#include "NetEip.h"
#include "NetMelsec.h"
#include "NetModbus.h"
#include "NetRaw.h"
#include "RuntimeEngine.h"

namespace ladderapp {
namespace rt {

// ---- NetDevChannels ----
NetDevChannels::NetDevChannels(int inBytes, int outBytes)
    : in_(inBytes > 0 ? static_cast<std::size_t>(inBytes) : 0, 0),
      out_(outBytes > 0 ? static_cast<std::size_t>(outBytes) : 0, 0) {}

bool NetDevChannels::ReadInputBit(std::size_t idx) const {
    const std::size_t byte = idx / 8;
    std::lock_guard<std::mutex> lk(mtx_);
    if (byte >= in_.size()) return false;
    return (in_[byte] & (1u << (idx % 8))) != 0;
}

void NetDevChannels::WriteOutputBit(std::size_t idx, bool value) {
    const std::size_t byte = idx / 8;
    std::lock_guard<std::mutex> lk(mtx_);
    if (byte >= out_.size()) return;   // 超出组态段丢弃：设备不认的位写了也白写
    const unsigned char mask = static_cast<unsigned char>(1u << (idx % 8));
    out_[byte] = static_cast<unsigned char>(
        value ? (out_[byte] | mask) : (out_[byte] & ~mask));
}

void NetDevChannels::WriteInBytes(int byteOff, const unsigned char* src, int n) {
    if (src == nullptr || n <= 0) return;
    const std::size_t off = static_cast<std::size_t>(byteOff < 0 ? 0 : byteOff);
    const std::size_t cnt = static_cast<std::size_t>(n);
    std::lock_guard<std::mutex> lk(mtx_);
    if (off >= in_.size()) return;
    const std::size_t put = cnt < in_.size() - off ? cnt : in_.size() - off;
    std::memcpy(in_.data() + off, src, put);
}

void NetDevChannels::ReadOutBytes(int byteOff, int n, std::string& dst) const {
    const std::size_t off = static_cast<std::size_t>(byteOff < 0 ? 0 : byteOff);
    const std::size_t cnt = n <= 0 ? 0 : static_cast<std::size_t>(n);
    dst.clear();
    std::lock_guard<std::mutex> lk(mtx_);
    if (off >= out_.size()) return;
    const std::size_t got = cnt < out_.size() - off ? cnt : out_.size() - off;
    dst.assign(reinterpret_cast<const char*>(out_.data() + off), got);
}

// ---- NetworkDriver ----
NetworkDriver::NetworkDriver(std::string portId, std::string protocol,
                             RuntimeEngine& engine)
    : engine_(engine), portId_(std::move(portId)), protocol_(std::move(protocol)) {}

NetworkDriver::~NetworkDriver() = default;

void NetworkDriver::Log(const std::string& msg) {
    engine_.Log(msg, kLogInfo, kDiagComm, protocol_);
}

// ---- PollingMaster ----
namespace {

// 该链路本轮是否到点：pollMs<=0 每次扫描都问；否则按各自节拍。
bool Due(const std::chrono::steady_clock::time_point& now, int pollMs,
         std::chrono::steady_clock::time_point& next) {
    if (pollMs <= 0) {
        next = now;
        return true;
    }
    if (now >= next) {
        next = now + std::chrono::milliseconds(pollMs);
        return true;
    }
    return false;
}

}  // namespace

PollingMaster::PollingMaster(std::string portId, std::string protocol,
                             RuntimeEngine& engine,
                             std::vector<ladderapp::ResolvedDevice> links)
    : NetworkDriver(std::move(portId), std::move(protocol), engine),
      links_(std::move(links)) {}

bool PollingMaster::Start(std::string& err) {
    if (running_.load(std::memory_order_relaxed)) return true;
    if (links_.empty()) {
        err = protocol_ + "[" + portId_ + "]: 没有可轮询的设备";
        return false;
    }
    EnsureChannelPointers();
    running_.store(true);
    thread_ = std::thread(&PollingMaster::PollLoop, this);
    return true;
}

void PollingMaster::Stop() {
    if (!running_.exchange(false)) return;
    if (thread_.joinable()) thread_.join();
}

bool PollingMaster::Running() const { return running_.load(std::memory_order_relaxed); }

std::string PollingMaster::Status() const {
    std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(mtx_));
    std::string s = protocol_ + "@" + portId_ + ": " + std::to_string(links_.size()) +
                    " 链路";
    // 通道指针在 Start 之后才有效；起线程前问状态就只报链路数
    if (chans_.size() == links_.size()) {
        for (std::size_t i = 0; i < links_.size(); ++i) {
            s += " [";
            if (!links_[i].name.empty()) s += links_[i].name + " ";
            s += links_[i].host + ":" + std::to_string(links_[i].tcpPort);
            s += " ok=" + std::to_string(okCnt_.size() > i ? okCnt_[i] : 0);
            s += "/fail=" + std::to_string(failCnt_.size() > i ? failCnt_[i] : 0);
            if (i < lastErr_.size() && !lastErr_[i].empty()) s += " " + lastErr_[i];
            s += "]";
        }
    }
    return s;
}

void PollingMaster::PollLoop() {
    // 每链路一个持久连接：Modbus/Melsec/CIP 都是"连上就一直问"，逐包重连
    // 会在现场抖动时把设备 NAT 表和主站 CPU 一起打满。连接失败按 1s 退避。
    std::vector<netsock::TcpClient> cli(links_.size());
    std::vector<std::chrono::steady_clock::time_point> next(
        links_.size(), std::chrono::steady_clock::time_point{});
    {
        std::lock_guard<std::mutex> lk(mtx_);
        okCnt_.assign(links_.size(), 0);
        failCnt_.assign(links_.size(), 0);
        lastErr_.assign(links_.size(), {});
    }

    while (running_.load(std::memory_order_relaxed)) {
        const auto now = std::chrono::steady_clock::now();
        for (std::size_t i = 0; i < links_.size(); ++i) {
            if (!running_.load(std::memory_order_relaxed)) break;
            const auto& link = links_[i];
            if (link.inByte + link.inCount == 0 && link.outByte + link.outCount == 0) {
                // 只开了监听/服务、没有过程数据绑定的链路：不参与轮询
                if (i == 0)
                    Log(protocol_ + "@" + portId_ + ": 设备未绑定过程数据，跳过轮询");
                continue;
            }
            if (!Due(now, link.pollMs, next[i])) continue;

            if (!cli[i].Connected()) {
                if (!cli[i].Connect(link.host, static_cast<std::uint16_t>(link.tcpPort),
                                    link.timeoutMs)) {
                    const std::string errStr = cli[i].Err();
                    {
                        std::lock_guard<std::mutex> lk(mtx_);
                        ++failCnt_[i];
                        lastErr_[i] = errStr;
                    }
                    // 限频：同一原因不重复打日志（重连风暴期日志会淹掉别的信息）
                    if (i >= lastLogged_.size()) lastLogged_.resize(i + 1);
                    const bool firstTime = lastLogged_[i] != errStr;
                    lastLogged_[i] = errStr;
                    if (firstTime)
                        Log(protocol_ + "@" + portId_ + " " +
                            (link.name.empty() ? link.host : link.name) + ": " +
                            errStr);
                    // 每链路独立退避 1000ms，避免单从站断线连坐阻塞其他从站
                    next[i] = std::chrono::steady_clock::now() + std::chrono::milliseconds(1000);
                    continue;
                }
                {
                    std::lock_guard<std::mutex> lk(mtx_);
                    lastErr_[i].clear();
                }
                Log(protocol_ + "@" + portId_ + " 已连接 " +
                    (link.name.empty() ? link.host : link.name) + " " +
                    cli[i].Peer());
            }
            std::string msg;
            if (Exchange(link, chans_[i], cli[i], msg)) {
                std::lock_guard<std::mutex> lk(mtx_);
                ++okCnt_[i];
            } else {
                {
                    std::lock_guard<std::mutex> lk(mtx_);
                    ++failCnt_[i];
                    lastErr_[i] = msg;
                }
                cli[i].Close();
                // 交换失败也限频报出来：超时/异常码/帧错都会让链路断开重连，
                // 静默的话现场只剩"驱动起着却不干活"，比多打一行日志难查得多
                if (i >= lastLogged_.size()) lastLogged_.resize(i + 1);
                const bool firstTime = lastLogged_[i] != msg;
                lastLogged_[i] = msg;
                if (firstTime)
                    Log(protocol_ + "@" + portId_ + " " +
                        (link.name.empty() ? link.host : link.name) + ": " +
                        msg);
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}

void PollingMaster::EnsureChannelPointers() {
    if (chans_.size() == links_.size()) return;
    // NetworkManager 在 Setup 里把通道指针按 links_ 同序灌进来；这里只兜底。
    chans_.assign(links_.size(), nullptr);
}

// ---- NetworkManager ----
NetworkManager::NetworkManager(RuntimeEngine& engine) : engine_(engine) {}

NetworkManager::~NetworkManager() { StopAll(); }

ladderapp::IoChannelSource* NetworkManager::Channel(int index) const {
    if (index < 0 || index >= static_cast<int>(chans_.size())) return nullptr;
    return chans_[static_cast<std::size_t>(index)].get();
}

bool NetworkManager::Setup(const ladderapp::NetworkConfig& cfg, std::string& err) {
    // 先摘干净再锁：StopAll 内部要锁同一把锁，且驱动 Stop 会 join 自己的线程；
    // oldChans 必须晚于 old->Stop() 释放，否则后台线程会解引用已释放通道（UAF）。
    std::vector<std::unique_ptr<NetworkDriver>> old;
    std::vector<std::unique_ptr<NetDevChannels>> oldChans;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        old.swap(drivers_);
        oldChans.swap(chans_);
        bindings_.clear();
    }
    for (auto& d : old) d->Stop();
    old.clear();
    oldChans.clear();

    // ---- 1) 先把每个数据链接解析成"最终口径"，组不了的直接报装载期错误 ----
    struct Entry {
        ladderapp::ResolvedDevice link;
        ladderapp::NetworkDevice raw;
    };
    std::vector<Entry> entries;
    for (const auto& d : cfg.devices) {
        ladderapp::ResolvedDevice rd;
        std::string why;
        if (!cfg.ResolveDevice(d, rd, &why)) {
            err += (err.empty() ? "" : "\n") + why;
            continue;
        }
        if (!d.enabled) continue;   // 停用的链路不建驱动（但组态仍往返保存）
        entries.push_back({rd, d});
    }
    if (!err.empty()) return false;

    // ---- 2) 通道与绑定：每个生效链路一份，slaveKey = kSlaveBase + 序号 ----
    for (std::size_t i = 0; i < entries.size(); ++i) {
        const auto& l = entries[i].link;
        chans_.push_back(std::make_unique<NetDevChannels>(l.inCount, l.outCount));
        Binding b;
        b.slaveKey = kSlaveBase + static_cast<int>(i);
        b.inByte = l.inByte;
        b.inCount = l.inCount;
        b.outByte = l.outByte;
        b.outCount = l.outCount;
        bindings_.push_back(b);
    }

    // ---- 3) 按 (端口, 协议) 聚成驱动实例 ----
    // 端口勾选是"链路开着"的另一种表达：只勾协议、没写设备也要把服务支起来
    // （从站监听就是这种形态，它不需要主站那种轮询）。
    auto portHas = [](const std::vector<std::string>& protos, const char* p) {
        for (const auto& s : protos)
            if (s == p) return true;
        return false;
    };
    // 附件到端口/协议上的链路索引
    auto linksFor = [&entries, this](const std::string& portId, const std::string& proto,
                                     std::vector<ladderapp::ResolvedDevice>& out,
                                     std::vector<NetDevChannels*>& chans) {
        for (std::size_t i = 0; i < entries.size(); ++i)
            if (entries[i].link.portId == portId && entries[i].link.protocol == proto) {
                out.push_back(entries[i].link);
                chans.push_back(chans_[i].get());
            }
    };

    for (const auto& p : cfg.serial) {
        for (const char* proto : {"modbus_master", "modbus_slave", "free"}) {
            std::vector<ladderapp::ResolvedDevice> links;
            std::vector<NetDevChannels*> chans;
            linksFor(p.id, proto, links, chans);
            const bool star = portHas(p.protocols, proto);
            if (!star && links.empty()) continue;   // 既没勾也没设备：这条链路不存在
            if (proto == std::string("modbus_master")) {
                if (links.empty()) continue;
                auto d = std::make_unique<ModbusRtuMaster>(p.id, engine_, std::move(links));
                d->SetChannels(std::move(chans));
                std::string why;
                if (!d->Start(why)) err += (err.empty() ? "" : "\n") + why;
                else drivers_.push_back(std::move(d));
            } else if (proto == std::string("modbus_slave")) {
                ladderapp::ResolvedDevice link;
                if (!links.empty()) link = links.front();
                else {
                    ladderapp::NetworkDevice nd;
                    nd.port = p.id;
                    nd.protocol = "modbus_slave";
                    if (!cfg.ResolveDevice(nd, link, nullptr)) continue;
                }
                NetDevChannels* chan = chans.empty() ? nullptr : chans.front();
                auto d = std::make_unique<ModbusRtuSlave>(p.id, engine_, link, chan);
                std::string why;
                if (!d->Start(why)) err += (err.empty() ? "" : "\n") + why;
                else drivers_.push_back(std::move(d));
            } else {   // free
                ladderapp::ResolvedDevice link;
                if (!links.empty()) link = links.front();
                else {
                    ladderapp::NetworkDevice nd;
                    nd.port = p.id;
                    nd.protocol = "free";
                    if (!cfg.ResolveDevice(nd, link, nullptr)) continue;
                }
                NetDevChannels* chan = chans.empty() ? nullptr : chans.front();
                auto d = std::make_unique<SerialFree>(p.id, engine_, link, chan);
                std::string why;
                if (!d->Start(why)) err += (err.empty() ? "" : "\n") + why;
                else drivers_.push_back(std::move(d));
            }
        }
    }

    for (const auto& p : cfg.ethernet) {
        for (const char* proto : {"modbus_tcp_master", "modbus_tcp_slave", "melsec_master",
                                  "enip_scanner", "enip_adapter"}) {
            std::vector<ladderapp::ResolvedDevice> links;
            std::vector<NetDevChannels*> chans;
            linksFor(p.id, proto, links, chans);
            const bool star = portHas(p.protocols, proto);
            if (!star && links.empty()) continue;
            if (std::string(proto) == "modbus_tcp_master" ||
                std::string(proto) == "melsec_master") {
                if (links.empty()) continue;   // 主站必须有设备才有意义
                std::unique_ptr<NetworkDriver> d;
                if (std::string(proto) == "modbus_tcp_master")
                    d = std::make_unique<ModbusTcpMaster>(p.id, engine_, std::move(links));
                else
                    d = std::make_unique<MelsecMcMaster>(p.id, engine_, std::move(links));
                auto* master = static_cast<PollingMaster*>(d.get());
                master->SetChannels(std::move(chans));
                std::string why;
                if (!d->Start(why)) err += (err.empty() ? "" : "\n") + why;
                else drivers_.push_back(std::move(d));
            } else if (std::string(proto) == "modbus_tcp_slave") {
                ladderapp::ResolvedDevice link;
                if (!links.empty()) link = links.front();
                else {
                    ladderapp::NetworkDevice nd;
                    nd.port = p.id;
                    nd.protocol = "modbus_tcp_slave";
                    if (!cfg.ResolveDevice(nd, link, nullptr)) continue;
                }
                auto d = std::make_unique<ModbusTcpSlave>(p.id, engine_, link);
                std::string why;
                if (!d->Start(why)) err += (err.empty() ? "" : "\n") + why;
                else drivers_.push_back(std::move(d));
            } else if (std::string(proto) == "enip_scanner") {
                if (links.empty()) continue;
                auto d = std::make_unique<EipScanner>(p.id, engine_, std::move(links));
                d->SetChannels(std::move(chans));
                std::string why;
                if (!d->Start(why)) err += (err.empty() ? "" : "\n") + why;
                else drivers_.push_back(std::move(d));
            } else {   // enip_adapter
                ladderapp::ResolvedDevice link;
                if (!links.empty()) link = links.front();
                else {
                    ladderapp::NetworkDevice nd;
                    nd.port = p.id;
                    nd.protocol = "enip_adapter";
                    if (!cfg.ResolveDevice(nd, link, nullptr)) continue;
                }
                NetDevChannels* chan = chans.empty() ? nullptr : chans.front();
                auto d = std::make_unique<EipAdapter>(p.id, engine_, link, chan);
                std::string why;
                if (!d->Start(why)) err += (err.empty() ? "" : "\n") + why;
                else drivers_.push_back(std::move(d));
            }
        }
    }

    for (const auto& d : drivers_)
        engine_.Log("网络驱动: " + d->Status(), kLogInfo, kDiagComm, "network");
    if (drivers_.empty())
        engine_.Log("网络驱动: 无（工程 network 段没有端口协议或数据链接）", kLogInfo,
                    kDiagComm, "network");
    return true;
}

void NetworkManager::StopAll() {
    // 不持锁逐个 Stop：驱动 Stop 可能 join 自己的线程，线程里可能反过来查状态；
    // oldChans 必须等全部驱动线程退出后再析构，防止后台线程 UAF。
    std::vector<std::unique_ptr<NetworkDriver>> stopped;
    std::vector<std::unique_ptr<NetDevChannels>> oldChans;
    {
        std::lock_guard<std::mutex> lk(mtx_);
        stopped.swap(drivers_);
        oldChans.swap(chans_);
        bindings_.clear();
    }
    for (auto& d : stopped) d->Stop();
    stopped.clear();
    oldChans.clear();
}

std::string NetworkManager::StatusLine() const {
    std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(mtx_));
    if (drivers_.empty()) return "网络驱动: 无（工程未配置端口协议或数据链接）";
    std::string s;
    for (const auto& d : drivers_) {
        if (!s.empty()) s += "\n";
        s += d->Status();
    }
    return s;
}

int NetworkManager::ActiveDriverCount() const {
    std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(mtx_));
    return static_cast<int>(drivers_.size());
}

bool NetworkManager::AnyOnline() const {
    std::lock_guard<std::mutex> lk(const_cast<std::mutex&>(mtx_));
    for (const auto& d : drivers_)
        if (d->Running()) return true;
    return false;
}

}  // namespace rt
}  // namespace ladderapp
