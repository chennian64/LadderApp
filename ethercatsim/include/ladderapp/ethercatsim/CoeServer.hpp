// CoE 邮箱服务：把一条 CoE 邮箱请求翻译成对象字典访问，并拼出应答。
//
// 协议要点（对照 ec_coe.c 的 ecx_SDOread/ecx_SDOwrite，命令字节语义一一对应）：
//   邮箱头 6 字节：length(2,LE=头之后的字节数)/address(2)/priority(1)/type(1)
//                  type = 低 4 位协议(CoE=0x03)、高 4 位会话计数（应答要带回）
//   CoE 头 2 字节：number(9bit) | service<<12；SDO 请求=2、应答=3
//   命令字节：0x23+n 快速下载 / 0x21 分段下载起始 / 0x20 或 0x01 + toggle 分段 /
//             0x40 上传请求 / 0x60 + toggle 分段上传请求 / 0x80 中止
//             应答：0x60 下载起始应答、0x20+toggle 分段下载应答、
//                   0x43+n 快速上传、0x41+长度 分段上传起始、0x00/0x01 分段上传数据
#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ladderapp {
namespace ecsim {

// SDO 服务类型（与 ECT_COES_* 一致）
enum CoeService : std::uint16_t {
    kSvcEmergency = 0x01,
    kSvcSdoReq = 0x02,
    kSvcSdoRes = 0x03
};
constexpr std::uint8_t kMbxTypeCoe = 0x03;

class OdHost {
public:
    virtual ~OdHost() = default;
    // 返回 false → 上抛 SDO abort 0x06040043（对象不存在）
    virtual bool OdRead(std::uint16_t idx, std::uint8_t sub,
                        std::vector<std::uint8_t>& out) const = 0;
    virtual bool OdWrite(std::uint16_t idx, std::uint8_t sub,
                         const std::vector<std::uint8_t>& in) = 0;
};

class CoeServer {
public:
    explicit CoeServer(OdHost& host) : host_(host) {}

    // mbx：含 6 字节邮箱头的完整帧；返回应答帧（含头），空向量 = 无需应答
    std::vector<std::uint8_t> HandleMailbox(const std::uint8_t* mbx, std::size_t len);

private:
    struct Session {
        bool active = false;
        bool download = false;
        std::uint16_t index = 0;
        std::uint8_t subindex = 0;
        std::size_t total = 0;      // 分段下载的总长度
        std::vector<std::uint8_t> buffer;  // 下载累积 / 上传剩余
        std::size_t offset = 0;
        std::uint8_t toggle = 0;
    };

    std::vector<std::uint8_t> Wrap(const std::vector<std::uint8_t>& coe,
                                   std::uint8_t counter) const;
    std::vector<std::uint8_t> Abort(std::uint16_t idx, std::uint8_t sub,
                                    std::uint32_t code, std::uint8_t counter) const;

    OdHost& host_;
    Session sess_;
};

}  // namespace ecsim
}  // namespace ladderapp
