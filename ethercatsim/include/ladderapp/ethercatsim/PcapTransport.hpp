// PcapTransport：在真实网卡上收发 EtherCAT 帧（Npcap/WinPcap）。
//
// 接线方式：模拟器独占一块网口（B），主站（ladderRuntime）用另一块（A），两块口
// 之间用网线直连（现在网卡都支持 Auto-MDIX，直连线/交叉线都行）。EtherCAT 帧设计
// 上就是要"出来绕总线一圈再回主站"，所以模拟器收到帧后**就地把从站该改的地方
// 改完，再把这一帧从同一块网卡发回去** —— 主站在 A 口等到返回的帧。
//
// 为什么不能用同一块网卡自己收自己的？Npcap 不会把本机注入的帧回环给本机，
// 所以需要两块口（或者两台机器）。
#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct pcap;
struct pcap_pkthdr;

namespace ladderapp {
namespace ecsim {

class SimRing;

struct PcapAdapter {
    std::string name;
    std::string description;
};

class PcapTransport {
public:
    PcapTransport();
    ~PcapTransport();

    // 枚举可用网卡（失败时 err 给出原因，通常是没装 Npcap）
    bool ListAdapters(std::vector<PcapAdapter>& out, std::string& err);

    // 打开指定网卡准备收发（immediate 模式 + EtherCAT 帧过滤）
    bool Open(const std::string& adapterName, std::string& err);
    bool IsOpen() const { return handle_ != nullptr; }
    void Close();

    // 跑一轮：收一帧 → 交给环处理 → 把处理后的同一帧从同一网卡发回去。
    // 返回 0 = 本轮没收到 EtherCAT 帧；>0 = 已转发一帧；<0 = 出错
    // （收帧的等待时长由 pcap_open 的 read timeout 决定，这里不再另设）
    int PumpOnce(SimRing& ring, std::uint64_t frameTag);

    // 一直跑到 Stop()；dt 用相邻两帧的真实间隔算（跟真总线上的行为一致）
    void Run(SimRing& ring);
    void Stop();

private:
    struct FrameInfo {
        const std::uint8_t* data = nullptr;
        std::size_t len = 0;
    };

    pcap* handle_ = nullptr;
    bool stop_ = false;
    std::chrono::steady_clock::time_point lastFrameAt_;
    std::uint64_t frameTag_ = 0;
    std::vector<std::uint8_t> work_;
};

}  // namespace ecsim
}  // namespace ladderapp
