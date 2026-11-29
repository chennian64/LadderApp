// PcapTransport 实现：Npcap 抓 EtherCAT 帧 → 环处理 → 同源把帧发回主站。
//
// 这里不用 ethercatlib 里那种为延迟加载写的冗长包装：模拟器本来就是给 Npcap
// 环境用的，缺库就如实报错让用户去装。
// 先挡掉 winsock v1：windows.h 会连带引 winsock.h，而 pcap.h 走的是 winsock2，
// "struct sockaddr 重定义"会让整个文件编译不过（runtime/main.cpp 同一个坑）。
#ifndef _WINSOCKAPI_
#define _WINSOCKAPI_
#endif
#ifndef HAVE_REMOTE
#define HAVE_REMOTE  // pcap_open/pcap_findalldevs_ex 是 WinPcap/Npcap 扩展
#endif
#include "ladderapp/ethercatsim/PcapTransport.hpp"

#include <windows.h>

#include <cstdio>
#include <cstring>

#include <pcap.h>

#include "ladderapp/ethercatsim/EcFrame.hpp"
#include "ladderapp/ethercatsim/SimRing.hpp"

namespace ladderapp {
namespace ecsim {

PcapTransport::PcapTransport() = default;

PcapTransport::~PcapTransport() { Close(); }

void PcapTransport::Close() {
    if (handle_ != nullptr) {
        pcap_close(handle_);
        handle_ = nullptr;
    }
}

bool PcapTransport::ListAdapters(std::vector<PcapAdapter>& out, std::string& err) {
    out.clear();
    err.clear();
    char pcapErr[PCAP_ERRBUF_SIZE] = {0};
    pcap_if_t* alldevs = nullptr;
    if (pcap_findalldevs_ex(PCAP_SRC_IF_STRING, nullptr, &alldevs, pcapErr) == -1) {
        err = "pcap_findalldevs 失败: ";
        err += pcapErr;
        return false;
    }
    for (pcap_if_t* d = alldevs; d != nullptr; d = d->next) {
        PcapAdapter a;
        a.name = d->name ? d->name : "";
        a.description = d->description ? d->description : "";
        if (a.name.empty()) continue;
        out.push_back(a);
    }
    pcap_freealldevs(alldevs);
    if (out.empty()) {
        err = "未发现网卡（是否已安装 Npcap/WinPcap？）";
        return false;
    }
    return true;
}

bool PcapTransport::Open(const std::string& adapterName, std::string& err) {
    char pcapErr[PCAP_ERRBUF_SIZE] = {0};
    int openFlags = PCAP_OPENFLAG_PROMISCUOUS;
#ifdef PCAP_OPENFLAG_NOCAPTURE_LOCAL
    openFlags |= PCAP_OPENFLAG_NOCAPTURE_LOCAL;
#endif
    pcap_t* h = pcap_open(adapterName.c_str(), 65536, openFlags, 1, nullptr,
                          pcapErr);
    if (h == nullptr) {
        err = "打开网卡失败: ";
        err += pcapErr;
        return false;
    }
    // immediate 模式：收到就立刻交给用户态，别攒着（EtherCAT 主站有超时）
    pcap_setmintocopy(h, 1);
    handle_ = h;
    lastFrameAt_ = std::chrono::steady_clock::now();
    stop_ = false;
    return true;
}

int PcapTransport::PumpOnce(SimRing& ring, std::uint64_t frameTag) {
    if (handle_ == nullptr) return -1;
    struct pcap_pkthdr* hdr = nullptr;
    const std::uint8_t* pkt = nullptr;
    const int r = pcap_next_ex(handle_, &hdr, &pkt);
    if (r <= 0) return 0;  // 超时/出错（出错也不值得向上抛出，下一轮继续等）
    if (pkt == nullptr || hdr == nullptr) return 0;
    if (hdr->caplen < kEthHeaderLen + kEcHeaderLen) return 0;
    if (!IsEtherCatFrame(pkt, hdr->caplen)) return 0;  // 不是 EtherCAT 帧（广播/ARP…）

    // dt 取真实到达间隔：主站 8ms 一拍，位置积分就按 8ms 推进，
    // 这样"用 0.5 秒走到某个位置"在模拟器里和真机上时间一致。
    const auto now = std::chrono::steady_clock::now();
    double dt = std::chrono::duration<double>(now - lastFrameAt_).count();
    if (dt < 0.0) dt = 0.0;
    if (dt > 0.1) dt = 0.1;  // 防止长时间无帧后的单拍位置跳变
    lastFrameAt_ = now;

    work_.assign(pkt, pkt + hdr->caplen);
    if (work_.size() < kMinFrameLen) work_.resize(kMinFrameLen, 0x00);
    ring.ProcessFrame(work_.data(), work_.size(), frameTag, dt);
    if (pcap_sendpacket(handle_, work_.data(), static_cast<int>(work_.size())) != 0) return -2;
    return 1;
}

void PcapTransport::Run(SimRing& ring) {
    if (handle_ == nullptr) return;
    stop_ = false;
    std::printf("Simulator 已开始监听，Ctrl+C 退出；每来一帧 EtherCAT 就处理并回发。\n");
    while (!stop_) {
        const int r = PumpOnce(ring, ++frameTag_);
        if (r < 0) {
            std::fprintf(stderr, "pcap 收发出错，停止。\n");
            break;
        }
    }
}

void PcapTransport::Stop() { stop_ = true; }

}  // namespace ecsim
}  // namespace ladderapp
