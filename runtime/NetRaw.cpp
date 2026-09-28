// 自由协议串口驱动实现，见 NetRaw.h。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include "NetRaw.h"

#include <chrono>
#include <cstring>

#include "RuntimeEngine.h"

namespace ladderapp {
namespace rt {

SerialFree::SerialFree(const std::string& portId, RuntimeEngine& engine,
                       const ladderapp::ResolvedDevice& link, NetDevChannels* chan)
    : NetworkDriver(portId, "free", engine), link_(link), chan_(chan) {}

bool SerialFree::Start(std::string& err) {
    if (running_.load(std::memory_order_relaxed)) return true;
    std::string why;
    h_ = serialport::Open(portId_, link_.baud, link_.parity, link_.dataBits,
                          link_.stopBits, why);
    if (h_ == INVALID_HANDLE_VALUE) {
        err = "free[" + portId_ + "]: " + why;
        return false;
    }
    if (chan_ != nullptr) {
        std::string cur;
        chan_->ReadOutBytes(0, static_cast<int>(chan_->OutputBytes()), cur);
        lastOut_.assign(reinterpret_cast<const unsigned char*>(cur.data()),
                        reinterpret_cast<const unsigned char*>(cur.data()) + cur.size());
    }
    running_.store(true);
    thread_ = std::thread(&SerialFree::Loop, this);
    Log("free 协议已启动 [" + portId_ + "] " + std::to_string(link_.baud) + "bps " +
        (chan_ != nullptr ? "输入 " + std::to_string(chan_->InputBytes()) + "B/输出 " +
                                std::to_string(chan_->OutputBytes()) + "B"
                          : std::string("（未绑过程数据）")));
    return true;
}

void SerialFree::Stop() {
    if (!running_.exchange(false)) return;
    if (thread_.joinable()) thread_.join();
    if (h_ != INVALID_HANDLE_VALUE) {
        serialport::Close(h_);
        h_ = INVALID_HANDLE_VALUE;
    }
}

bool SerialFree::Running() const { return running_.load(std::memory_order_relaxed); }

std::string SerialFree::Status() const {
    std::string s = "free@" + portId_ + ": rx=" + std::to_string(rxBytes_) +
                    "B tx=" + std::to_string(txBytes_) + "B";
    if (chan_ != nullptr)
        s += "（输入 " + std::to_string(chan_->InputBytes()) + "B/输出 " +
             std::to_string(chan_->OutputBytes()) + "B）";
    else
        s += "（未绑过程数据）";
    return s;
}

int SerialFree::PumpOnce(std::string& out, int timeoutMs) {
    if (h_ == INVALID_HANDLE_VALUE) return 0;
    out.clear();
    const int gap = link_.interFrameDelayMs > 0 ? link_.interFrameDelayMs : 20;
    if (serialport::ReadFrame(h_, out, gap, timeoutMs)) return static_cast<int>(out.size());
    // ReadFrame 在超时且无数据时返回 false：这不是错误，只是没有新字节
    return 0;
}

bool SerialFree::PushOnce() {
    if (h_ == INVALID_HANDLE_VALUE || chan_ == nullptr) return false;
    const int outB = static_cast<int>(chan_->OutputBytes());
    if (outB <= 0) return false;
    std::string cur;
    chan_->ReadOutBytes(0, outB, cur);
    if (static_cast<int>(cur.size()) != outB) return false;
    const unsigned char* p = reinterpret_cast<const unsigned char*>(cur.data());
    // 变化检测：与上次逐字节比；只写变了的部分太容易写出半帧错位，整段对比后
    // 整段重写更符合"装置要的是完整当前值"的语义
    if (lastOut_.size() == static_cast<std::size_t>(outB) &&
        std::memcmp(lastOut_.data(), p, static_cast<std::size_t>(outB)) == 0)
        return false;
    if (!serialport::Write(h_, p, static_cast<std::size_t>(outB))) return false;
    lastOut_.assign(p, p + outB);
    txBytes_ += outB;
    return true;
}

void SerialFree::Loop() {
    while (running_.load(std::memory_order_relaxed)) {
        std::string in;
        const int got = PumpOnce(in, 50);
        if (got > 0 && chan_ != nullptr) {
            chan_->WriteInBytes(0,   // 通道即本设备段，段内 0 起
                                reinterpret_cast<const unsigned char*>(in.data()), got);
            rxBytes_ += got;
        }
        PushOnce();
    }
}

}  // namespace rt
}  // namespace ladderapp
