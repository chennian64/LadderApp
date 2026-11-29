// SimRing 实现：寻址判定 + WKC 累加 + 每帧一次设备积分。
#include "ladderapp/ethercatsim/SimRing.hpp"

#include <algorithm>

namespace ladderapp {
namespace ecsim {

void SimRing::Clear() { slaves_.clear(); }

void SimRing::Add(VirtualSlave* slave) {
    if (slave != nullptr) slaves_.push_back(slave);
}

void SimRing::Dispatch(Datagram& dg, VirtualSlave& slave) {
    if (dg.cmd == kCmdNop) return;
    if (IsLogicalCmd(dg.cmd)) {
        const std::uint32_t logAddr =
            static_cast<std::uint32_t>(dg.adp) | (static_cast<std::uint32_t>(dg.ado) << 16);
        const int inc = slave.LogicalAccess(dg.cmd, logAddr, dg.data, dg.len);
        dg.AddWkc(inc);
        return;
    }
    switch (dg.cmd) {
        case kCmdAprd: case kCmdFprd: case kCmdBrd:
            if (dg.data != nullptr) slave.PhysicalRead(dg.ado, dg.data, dg.len);
            dg.AddWkc(1);
            break;
        case kCmdApwr: case kCmdFpwr: case kCmdBwr:
            if (dg.data != nullptr) slave.PhysicalWrite(dg.ado, dg.data, dg.len);
            dg.AddWkc(2);
            break;
        case kCmdArmw: case kCmdFrmw: case kCmdBrw:
            // 读改写（RW）：先读旧值暂存，再将报文中的新值写入寄存器，最后把旧值回填至报文数据区
            if (dg.data != nullptr) {
                std::vector<std::uint8_t> oldVal(dg.len);
                slave.PhysicalRead(dg.ado, oldVal.data(), oldVal.size());
                slave.PhysicalWrite(dg.ado, dg.data, dg.len);
                std::copy(oldVal.begin(), oldVal.end(), dg.data);
            }
            dg.AddWkc(3);
            break;
        default:
            break;
    }
}

bool SimRing::ProcessFrame(std::uint8_t* buf, std::size_t len, std::uint64_t frameTag,
                           double dt) {
    if (!IsEtherCatFrame(buf, len)) return false;
    const std::size_t payloadLen = PayloadLength(buf, len);
    if (payloadLen < kDgramHeaderLen + kDgramTrailerLen) return false;
    std::uint8_t* payload = PayloadBegin(buf);
    auto dgrams = ParseDatagrams(payload, payloadLen);
    if (dgrams.empty()) return false;
    ++frames_;

    bool updatedThisFrame = false;
    for (auto& dg : dgrams) {
        ++datagrams_;
        if (dg.cmd == kCmdNop) continue;
        if (IsLogicalCmd(dg.cmd) && !updatedThisFrame) {
            // 过程数据周期：让每个从站取新输出、积分自身模型、刷新输入映像。
            // frameTag 保证同一帧（多个逻辑数据报）只推进一次。
            for (auto* s : slaves_) s->Update(frameTag, dt);
            updatedThisFrame = true;
        }
        if (IsPositionCmd(dg.cmd)) {
            // 自增寻址：走到自己的 AMD==0 才处理，之后 ADP+1 传给后继从站
            std::uint16_t adp = dg.adp;
            for (auto* s : slaves_) {
                if (adp == 0) Dispatch(dg, *s);
                adp = static_cast<std::uint16_t>(adp + 1);
            }
            WrU16(dg.head + 2, adp);  // 帧里的 ADP 被沿途从站改过，真机同样如此
        } else if (IsStationCmd(dg.cmd)) {
            for (auto* s : slaves_) {
                if (s->HasStationAddress() && s->StationAddress() == dg.adp) {
                    Dispatch(dg, *s);
                    break;  // 站地址唯一，找到一个就够
                }
            }
        } else if (IsBroadcastCmd(dg.cmd)) {
            for (auto* s : slaves_) Dispatch(dg, *s);
        } else if (IsLogicalCmd(dg.cmd)) {
            for (auto* s : slaves_) Dispatch(dg, *s);
        }
    }
    return true;
}

}  // namespace ecsim
}  // namespace ladderapp
