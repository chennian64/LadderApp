// SimRing：把若干虚拟从站串成一条 EtherCAT 段，按真机的寻址规则处理帧。
//
// 这一层就是"总线本身"：帧从主站出来，依次穿过每个从站，每个从站按命令类型
// 决定"我该不该处理这一条数据报"，处理后的帧还要继续往下游转发——所以在模拟器
// 里，处理完的同一份缓冲区要原路发回主站（就地改数据、WKC 累加、自增地址
// 每过一个从站 +1，都是在改写同一份在线缓冲）。
//
// 寻址规则（ETG1000.3）：
//   AP*：自增地址。每个从站 AMD==0 时处理，然后**把 ADP +1** 再转给后继。
//        主站给第 k 个从站发的是 -(k-1)，所以第 k 个从站正好看到 0。
//   FP*：站点地址。只有核对该地址等于自己的站地址时才处理。
//   B*：广播。所有从站都处理（WKC 因此等于从站数，主站拿它来数从站）。
//   L*：逻辑地址。每个从站用自己的 FMMU 判断有没有被命中。
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "ladderapp/ethercatsim/EcFrame.hpp"
#include "ladderapp/ethercatsim/VirtualSlave.hpp"

namespace ladderapp {
namespace ecsim {

class SimRing {
public:
    void Clear();
    // 按拓扑顺序添加（第一个加的离主站最近）
    void Add(VirtualSlave* slave);
    std::size_t SlaveCount() const { return slaves_.size(); }
    VirtualSlave* At(std::size_t i) { return i < slaves_.size() ? slaves_[i] : nullptr; }
    const VirtualSlave* At(std::size_t i) const {
        return i < slaves_.size() ? slaves_[i] : nullptr;
    }

    // 处理一帧（就地修改）；返回 false = 不是 EtherCAT 帧/长度异常。
    // frameTag 用于让每个从站每帧只积分一次；dt 是距上一帧的时间（秒）。
    bool ProcessFrame(std::uint8_t* buf, std::size_t len, std::uint64_t frameTag, double dt);

    // 统计：便于面板/测试看总线是不是真在跑
    std::uint64_t Frames() const { return frames_; }
    std::uint64_t Datagrams() const { return datagrams_; }

private:
    void Dispatch(Datagram& dg, VirtualSlave& slave);

    std::vector<VirtualSlave*> slaves_;
    std::uint64_t frames_ = 0;
    std::uint64_t datagrams_ = 0;
};

}  // namespace ecsim
}  // namespace ladderapp
