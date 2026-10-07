// EtherCAT 帧与数据报的字节布局 + 解析（ETG1000.4 第 4/5 章）。
//
// 字节序约定：帧内所有多字节字段一律**小端**。依据是主站那边——SOEM 在
// third_party/ethercat/deps/include/soem/ethercattype.h 里给 LE 平台把
// htoes/htoel/etohs/etohl 定义成恒等宏（EC_LITTLE_ENDIAN 分支），所以线上的
// EtherCAT 头、数据报头、EtherCAT 状态机寄存器值都是小端。
//
// 本层只做"把字节切成一个个数据报"，不解释语义；语义在 SimRing/VirtualSlave。
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ladderapp {
namespace ecsim {

constexpr std::uint16_t kEthTypeEtherCat = 0x88A4;
constexpr std::size_t kEthHeaderLen = 14;    // dst MAC(6) + src MAC(6) + type(2)
constexpr std::size_t kEcHeaderLen = 2;      // 11bit 长度 + 保留 + type=1
constexpr std::size_t kDgramHeaderLen = 10;  // cmd/idx/ADP/ADO/len(+more/IRQ)
constexpr std::size_t kDgramTrailerLen = 2;  // WKC
constexpr std::size_t kMinFrameLen = 60;     // 以太网最短帧长（不含 FCS）

// EtherCAT 命令（数据报头第 0 字节）
enum EcCmd : std::uint8_t {
    kCmdNop = 0x00,
    kCmdAprd = 0x01,  // 自增地址读
    kCmdApwr = 0x02,  // 自增地址写
    kCmdArmw = 0x03,  // 自增地址读改写
    kCmdFprd = 0x04,  // 配置地址读
    kCmdFpwr = 0x05,  // 配置地址写
    kCmdFrmw = 0x06,  // 配置地址读改写
    kCmdBrd = 0x07,   // 广播读
    kCmdBwr = 0x08,   // 广播写
    kCmdBrw = 0x09,   // 广播读改写
    kCmdLrd = 0x0A,   // 逻辑地址读
    kCmdLwr = 0x0B,   // 逻辑地址写
    kCmdLrw = 0x0C    // 逻辑地址读写（同一空间既读又写）
};

inline bool IsReadCmd(std::uint8_t c) {
    return c == kCmdAprd || c == kCmdFprd || c == kCmdBrd || c == kCmdLrd ||
           c == kCmdArmw || c == kCmdFrmw || c == kCmdBrw || c == kCmdLrw;
}
inline bool IsWrite(std::uint8_t c) {
    return c == kCmdApwr || c == kCmdFpwr || c == kCmdBwr || c == kCmdLwr ||
           c == kCmdArmw || c == kCmdFrmw || c == kCmdBrw || c == kCmdLrw;
}
inline bool IsReadWriteCmd(std::uint8_t c) {
    return c == kCmdArmw || c == kCmdFrmw || c == kCmdBrw || c == kCmdLrw;
}
inline bool IsLogicalCmd(std::uint8_t c) {
    return c == kCmdLrd || c == kCmdLwr || c == kCmdLrw;
}
inline bool IsPositionCmd(std::uint8_t c) {
    return c == kCmdAprd || c == kCmdApwr || c == kCmdArmw;
}
inline bool IsStationCmd(std::uint8_t c) {
    return c == kCmdFprd || c == kCmdFpwr || c == kCmdFrmw;
}
inline bool IsBroadcastCmd(std::uint8_t c) {
    return c == kCmdBrd || c == kCmdBwr || c == kCmdBrw;
}

// 单个从站处理一个数据报后的工作计数器增量（ETG1000.3 表）：读 +1、写 +2、
// 读改写 +3。与 SOEM 的 expectedWKC = outputsWKC*2 + inputsWKC 一致
// （ec_config.c：每个有输出的从站 +2、有输入的从站 +1）。
inline int WkcIncrement(std::uint8_t cmd) {
    switch (cmd) {
        case kCmdAprd: case kCmdFprd: case kCmdBrd: case kCmdLrd:
            return 1;
        case kCmdApwr: case kCmdFpwr: case kCmdBwr: case kCmdLwr:
            return 2;
        case kCmdArmw: case kCmdFrmw: case kCmdBrw: case kCmdLrw:
            return 3;
        default:
            return 0;
    }
}

inline std::uint16_t RdU16(const std::uint8_t* p) {
    return static_cast<std::uint16_t>(p[0] | (p[1] << 8));
}
inline std::uint32_t RdU32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}
inline void WrU16(std::uint8_t* p, std::uint16_t v) {
    p[0] = static_cast<std::uint8_t>(v & 0xFF);
    p[1] = static_cast<std::uint8_t>(v >> 8);
}
inline void WrU32(std::uint8_t* p, std::uint32_t v) {
    p[0] = static_cast<std::uint8_t>(v & 0xFF);
    p[1] = static_cast<std::uint8_t>((v >> 8) & 0xFF);
    p[2] = static_cast<std::uint8_t>((v >> 16) & 0xFF);
    p[3] = static_cast<std::uint8_t>((v >> 24) & 0xFF);
}

// 数据报视图：指针指向帧缓冲区内部，读/写/改 WKC 都是就地操作——真机就是这样，
// 从站改完还要把帧继续往下游转发。
struct Datagram {
    std::uint8_t* head = nullptr;  // 10 字节头部
    std::uint8_t cmd = 0;
    std::uint8_t idx = 0;
    std::uint16_t adp = 0;   // 地址（自增/站地址/逻辑地址视命令而定）
    std::uint16_t ado = 0;   // 寄存器偏移（逻辑命令时无意义）
    std::uint16_t len = 0;   // 数据长度（bit0..10）
    bool more = false;       // 后面还有数据报
    std::uint8_t* data = nullptr;   // 数据区
    std::uint8_t* wkc = nullptr;    // 2 字节工作计数器（就地累加）

    std::uint16_t Wkc() const { return wkc ? RdU16(wkc) : 0; }
    void AddWkc(int delta) { if (wkc) WrU16(wkc, static_cast<std::uint16_t>(Wkc() + delta)); }
};

// ---- 帧判定与切分 ----
bool IsEtherCatFrame(const std::uint8_t* buf, std::size_t len);
// EtherCAT 负载（数据报序列）长度：取 EtherCAT 头里的 11 位长度字段
std::size_t PayloadLength(const std::uint8_t* buf, std::size_t len);
std::uint8_t* PayloadBegin(std::uint8_t* buf);
const std::uint8_t* PayloadBegin(const std::uint8_t* buf);
// 从负载起逐个切分数据报；缓冲区被修改时所有 Datagram 指针仍然有效
std::vector<Datagram> ParseDatagrams(std::uint8_t* payload, std::size_t payloadLen);

// 测试/工具用：按同样的字节布局拼一帧（SOEM 的 ecx_adddatagram 同构）。
class FrameBuilder {
public:
    FrameBuilder& Reset();
    // 追加一个数据报；data 为 nullptr 时数据区填 0
    FrameBuilder& Add(std::uint8_t cmd, std::uint16_t adp, std::uint16_t ado,
                      const void* data, std::uint16_t len);
    FrameBuilder& AddRead(std::uint8_t cmd, std::uint16_t adp, std::uint16_t ado,
                          std::uint16_t len) {
        return Add(cmd, adp, ado, nullptr, len);
    }
    // 补齐到以太网最短帧长并把 EtherCAT 头长度字段填好
    const std::vector<std::uint8_t>& Frame();
    std::uint16_t WkcOf(std::size_t datagramIndex) const;
    const std::uint8_t* DataOf(std::size_t datagramIndex) const;

private:
    void Patch();  // 写 EtherCAT 头 + 最小长度补齐
    std::vector<std::uint8_t> buf_;
    std::vector<Datagram> dgrams_;
    bool patched_ = true;
};

}  // namespace ecsim
}  // namespace ladderapp
