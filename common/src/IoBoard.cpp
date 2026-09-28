// I/O 板抽象与虚拟板实现，见 IoBoard.hpp 头注释。
#include "ladderapp/common/IoBoard.hpp"

#include <algorithm>
#include <cstring>

namespace ladderapp {

VirtualIoBoard::VirtualIoBoard(size_t inBytes, size_t outBytes)
    : in_(inBytes, 0), out_(outBytes, 0) {}

size_t VirtualIoBoard::ReadInputs(unsigned char* dst, size_t n) const {
    if (dst == nullptr || n == 0) return 0;
    const size_t got = std::min(n, in_.size());
    std::memcpy(dst, in_.data(), got);
    // 板上没有的通道读作低电平（不留上一次的脏值）
    std::memset(dst + got, 0, n - got);
    return got;
}

void VirtualIoBoard::WriteOutputs(const unsigned char* src, size_t n) {
    if (src == nullptr) return;
    const size_t put = std::min(n, out_.size());
    std::memcpy(out_.data(), src, put);
    // 超出板容量的字节丢弃：程序不能把不存在的通道"写出来"
}

void VirtualIoBoard::SetInputBit(size_t bit, bool on) {
    const size_t byte = bit / 8;
    if (byte >= in_.size()) {
        if (!on) return;
        in_.resize(byte + 1, 0);
    }
    const unsigned char mask = static_cast<unsigned char>(1u << (bit % 8));
    in_[byte] = static_cast<unsigned char>(
        on ? (in_[byte] | mask) : (in_[byte] & ~mask));
}

bool VirtualIoBoard::ToggleInputBit(size_t bit) {
    const size_t byte = bit / 8;
    if (byte >= in_.size()) in_.resize(byte + 1, 0);
    const unsigned char mask = static_cast<unsigned char>(1u << (bit % 8));
    in_[byte] = static_cast<unsigned char>(in_[byte] ^ mask);
    return (in_[byte] & mask) != 0;
}

void VirtualIoBoard::SetInputByte(size_t byte, unsigned char v) {
    if (byte >= in_.size()) in_.resize(byte + 1, 0);
    in_[byte] = v;
}

bool VirtualIoBoard::OutputBit(size_t bit) const {
    const size_t byte = bit / 8;
    if (byte >= out_.size()) return false;
    return (out_[byte] & (1u << (bit % 8))) != 0;
}

unsigned char VirtualIoBoard::OutputByte(size_t byte) const {
    return byte < out_.size() ? out_[byte] : 0;
}

void VirtualIoBoard::ClearOutputs() { std::fill(out_.begin(), out_.end(), 0); }

// ---- 虚拟通道 ----
VirtualChannels::VirtualChannels(size_t inBits, size_t outBits)
    : in_(inBits, false), out_(outBits, false) {}

bool VirtualChannels::ReadInputBit(size_t idx) const {
    return idx < in_.size() ? in_[idx] : false;
}
void VirtualChannels::WriteOutputBit(size_t idx, bool value) {
    if (idx < out_.size()) out_[idx] = value;   // 超容量丢弃：程序不能写出板外
}
void VirtualChannels::SetInputBit(size_t idx, bool on) {
    if (idx >= in_.size()) in_.resize(idx + 1, false);
    in_[idx] = on;
}
bool VirtualChannels::ToggleInputBit(size_t idx) {
    if (idx >= in_.size()) in_.resize(idx + 1, false);
    in_[idx] = !in_[idx];
    return in_[idx];
}
bool VirtualChannels::OutputBit(size_t idx) const {
    return idx < out_.size() ? out_[idx] : false;
}
void VirtualChannels::ClearOutputs() { std::fill(out_.begin(), out_.end(), false); }

// ---- 映射板 ----
MappedIoBoard::MappedIoBoard(std::vector<IoMapEntry> map, Resolver resolve,
                             size_t inBytes, size_t outBytes)
    : map_(std::move(map)), resolve_(std::move(resolve)),
      inBytes_(inBytes), outBytes_(outBytes) {}

// 映像字节 → (通道, 通道字节)。表里有匹配项用表；表为空用直线 1:1；表非空但没覆盖
// 到就是"未绑定"（返回 false，调用侧读 0 / 写丢弃）。
namespace {
bool Route(const std::vector<IoMapEntry>& map, bool input, size_t imageByte,
           int* slave, size_t* chanByte) {
    for (const auto& e : map) {
        if (e.input != input) continue;
        if (e.count <= 0) continue;
        const long long b0 = e.imageByte, b1 = e.imageByte + e.count;
        if (static_cast<long long>(imageByte) >= b0 &&
            static_cast<long long>(imageByte) < b1) {
            *slave = e.slave;
            *chanByte = static_cast<size_t>(e.slaveByte) + (imageByte - b0);
            return true;
        }
    }
    if (!map.empty()) return false;
    *slave = 0;
    *chanByte = imageByte;
    return true;
}
} // namespace

size_t MappedIoBoard::ReadInputs(unsigned char* dst, size_t n) const {
    if (dst == nullptr || n == 0) return 0;
    const size_t cnt = std::min(n, inBytes_);
    for (size_t i = 0; i < cnt; ++i) {
        int slave = 0; size_t cb = 0;
        IoChannelSource* src = nullptr;
        if (Route(map_, true, i, &slave, &cb) && resolve_)
            src = resolve_(slave);
        unsigned char byte = 0;
        if (src != nullptr)
            for (int b = 0; b < 8; ++b)
                if (src->ReadInputBit(cb * 8 + b)) byte |= static_cast<unsigned char>(1u << b);
        dst[i] = byte;      // 未绑定的字节读作 0，不留上一轮的脏值
    }
    if (cnt < n) std::memset(dst + cnt, 0, n - cnt);
    return cnt;
}

void MappedIoBoard::WriteOutputs(const unsigned char* src, size_t n) {
    if (src == nullptr) return;
    const size_t cnt = std::min(n, outBytes_);
    for (size_t i = 0; i < cnt; ++i) {
        int slave = 0; size_t cb = 0;
        IoChannelSource* dst = nullptr;
        if (Route(map_, false, i, &slave, &cb) && resolve_)
            dst = resolve_(slave);
        if (dst == nullptr) continue;               // 未绑定：丢弃，不猜默认从站
        for (int b = 0; b < 8; ++b)
            dst->WriteOutputBit(cb * 8 + b, (src[i] & (1u << b)) != 0);
    }
}

} // namespace ladderapp
