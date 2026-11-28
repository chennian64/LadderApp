// EcFrame 实现：帧判定、数据报切分、测试用拼帧。
#include "ladderapp/ethercatsim/EcFrame.hpp"

#include <algorithm>
#include <cstring>

namespace ladderapp {
namespace ecsim {

bool IsEtherCatFrame(const std::uint8_t* buf, std::size_t len) {
    if (buf == nullptr || len < kEthHeaderLen + kEcHeaderLen) return false;
    const std::uint16_t type =
        static_cast<std::uint16_t>((buf[12] << 8) | buf[13]);
    return type == kEthTypeEtherCat;
}

std::size_t PayloadLength(const std::uint8_t* buf, std::size_t len) {
    if (!IsEtherCatFrame(buf, len)) return 0;
    // EtherCAT 头 2 字节（小端）：bit0..10 长度，bit12..15 类型(=1)
    const std::uint16_t h = static_cast<std::uint16_t>(buf[14] | (buf[15] << 8));
    std::size_t payload = h & 0x07FF;
    const std::size_t maxPayload = len - kEthHeaderLen - kEcHeaderLen;
    return payload > maxPayload ? maxPayload : payload;
}

std::uint8_t* PayloadBegin(std::uint8_t* buf) { return buf + kEthHeaderLen + kEcHeaderLen; }

const std::uint8_t* PayloadBegin(const std::uint8_t* buf) {
    return buf + kEthHeaderLen + kEcHeaderLen;
}

std::vector<Datagram> ParseDatagrams(std::uint8_t* payload, std::size_t payloadLen) {
    std::vector<Datagram> out;
    if (payload == nullptr) return out;
    std::size_t pos = 0;
    while (pos + kDgramHeaderLen + kDgramTrailerLen <= payloadLen) {
        Datagram d;
        d.head = payload + pos;
        d.cmd = d.head[0];
        d.idx = d.head[1];
        d.adp = RdU16(d.head + 2);
        d.ado = RdU16(d.head + 4);
        const std::uint16_t lenFlags = RdU16(d.head + 6);
        d.len = lenFlags & 0x07FF;
        d.more = (lenFlags & 0x0800) != 0;
        std::uint8_t* cur = d.head + kDgramHeaderLen;
        if (d.len + kDgramTrailerLen > payloadLen - pos - kDgramHeaderLen) break;  // 长度异常
        d.data = d.len > 0 ? cur : nullptr;
        d.wkc = cur + d.len;
        pos += kDgramHeaderLen + d.len + kDgramTrailerLen;
        out.push_back(d);
        if (!d.more) break;
    }
    return out;
}

FrameBuilder& FrameBuilder::Reset() {
    buf_.assign(kEthHeaderLen + kEcHeaderLen, 0x00);
    // 目的 MAC 广播 + EtherCAT 类型（SOEM 的 setupheader 同僵）
    std::memset(buf_.data(), 0xFF, 6);
    buf_[12] = static_cast<std::uint8_t>(kEthTypeEtherCat >> 8);
    buf_[13] = static_cast<std::uint8_t>(kEthTypeEtherCat & 0xFF);
    dgrams_.clear();
    patched_ = false;
    return *this;
}

FrameBuilder& FrameBuilder::Add(std::uint8_t cmd, std::uint16_t adp, std::uint16_t ado,
                                const void* data, std::uint16_t len) {
    if (buf_.empty()) Reset();
    auto rebind = [this](const std::uint8_t* oldBase) {
        if (oldBase == buf_.data()) return;
        for (auto& d : dgrams_) {
            const std::ptrdiff_t hOff = d.head - oldBase;
            d.head = buf_.data() + hOff;
            d.data = d.len > 0 ? d.head + kDgramHeaderLen : nullptr;
            d.wkc = d.head + kDgramHeaderLen + d.len;
        }
    };
    if (!dgrams_.empty()) {
        // 前一个数据报置"后面还有"标志（bit11）
        std::uint8_t* prevHead = dgrams_.back().head;
        WrU16(prevHead + 6, static_cast<std::uint16_t>(RdU16(prevHead + 6) | 0x0800));
    }
    const std::size_t at = buf_.size();
    const std::uint8_t* oldBase = buf_.data();
    buf_.resize(at + kDgramHeaderLen + len + kDgramTrailerLen, 0x00);
    rebind(oldBase);
    std::uint8_t* head = buf_.data() + at;
    head[0] = cmd;
    head[1] = static_cast<std::uint8_t>(dgrams_.size());  // idx
    WrU16(head + 2, adp);
    WrU16(head + 4, ado);
    WrU16(head + 6, len);
    if (data != nullptr && len > 0) std::memcpy(head + kDgramHeaderLen, data, len);
    WrU16(head + kDgramHeaderLen + len, 0);  // WKC
    Datagram d;
    d.head = head;
    d.cmd = cmd;
    d.idx = head[1];
    d.adp = adp;
    d.ado = ado;
    d.len = len;
    d.more = false;
    d.data = len > 0 ? head + kDgramHeaderLen : nullptr;
    d.wkc = head + kDgramHeaderLen + len;
    dgrams_.push_back(d);
    patched_ = false;
    return *this;
}

const std::vector<std::uint8_t>& FrameBuilder::Frame() {
    if (!patched_) Patch();
    return buf_;
}

std::uint16_t FrameBuilder::WkcOf(std::size_t i) const {
    return i < dgrams_.size() ? dgrams_[i].Wkc() : 0;
}

const std::uint8_t* FrameBuilder::DataOf(std::size_t i) const {
    return i < dgrams_.size() ? dgrams_[i].data : nullptr;
}

void FrameBuilder::Patch() {
    // 数据报可能已经被外界（从站）改过 WKC/数据；这里只管头部长度与补齐
    const std::size_t payloadLen = buf_.size() - kEthHeaderLen - kEcHeaderLen;
    WrU16(buf_.data() + kEthHeaderLen, static_cast<std::uint16_t>(payloadLen & 0x07FF));
    if (buf_.size() < kMinFrameLen) {
        const std::uint8_t* oldBase = buf_.data();
        buf_.resize(kMinFrameLen, 0x00);
        if (oldBase != buf_.data()) {
            for (auto& d : dgrams_) {
                const std::ptrdiff_t hOff = d.head - oldBase;
                d.head = buf_.data() + hOff;
                d.data = d.len > 0 ? d.head + kDgramHeaderLen : nullptr;
                d.wkc = d.head + kDgramHeaderLen + d.len;
            }
        }
    }
    patched_ = true;
}

}  // namespace ecsim
}  // namespace ladderapp
