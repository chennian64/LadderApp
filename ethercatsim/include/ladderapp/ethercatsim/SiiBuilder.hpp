// SII（Slave Information Interface，ETG1000.6）映像构造。
//
// 主站靠 SII 认设备：EtherCatManager::IsMotorHC 比 eep_man/eep_id；IsIO 则按
// **过程数据拓扑**判定（非运动从站且带 PDO 位即 IO，不再比 ID）。SII 的厂商/产品
// 号（字地址 0x0008/0x000A，ec_config.c 读取）仍是运动从站识别与设备显示的依据，
// 邮箱参数来自 0x0018..0x001C，CoE 能力来自 GENERAL 段。所以虚拟从站想被认定为
// 某种设备，就得把这里填对。
//
// 字节序：ETG 里 SII 每个 **字** 小端存放；32 位值（厂商号等）按正常小端
// 双字排在字 N、N+1 上——因为 SOEM 在 LE 平台把 etohl 定义成恒等
// （ethercattype.h 的 EC_LITTLE_ENDIAN 分支），读回来就是原值。
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace ladderapp {
namespace ecsim {

// SII 段类型
enum SiiCategory : std::uint16_t {
    kSiiString = 10,
    kSiiGeneral = 30,
    kSiiFmmu = 40,
    kSiiSm = 41,
    kSiiEnd = 0xFFFF
};

// SII SM 段里的一条（8 字节）：物理起始地址/长度/控制/状态/激活/PDI 控制
struct SmSetting {
    std::uint16_t physAddr = 0;
    std::uint16_t length = 0;
    std::uint8_t control = 0;
    std::uint8_t status = 0;
    std::uint8_t activate = 0;
    std::uint8_t pdiCtrl = 0;
};

struct SiiIdentity {
    std::uint32_t vendorId = 0;
    std::uint32_t productCode = 0;
    std::uint32_t revision = 0x00010000;
    std::uint32_t serial = 1;
    std::string name;                 // STRINGS 段第 1 串
    bool hasMailbox = true;
    std::uint16_t rxMailboxAddr = 0x1000;   // 写邮箱（主→从）
    std::uint16_t rxMailboxSize = 128;
    std::uint16_t txMailboxAddr = 0x1080;   // 读邮箱（从→主）
    std::uint16_t txMailboxSize = 128;
    std::uint16_t mailboxProtocols = 0x0004;  // ECT_MBXPROT_COE
    bool hasDc = true;
    // CoE 能力位（SOEM 取 GENERAL 段 +9 字节）：SDO + PDO 指派 + 变量 PDO 映射
    std::uint8_t coeDetails = 0x01 | 0x04 | 0x08;
    std::uint8_t foeDetails = 0;
    std::uint8_t eoeDetails = 0;
    std::uint8_t soeDetails = 0;
    std::uint16_t ebusCurrent = 0;
};

// SII 映像（**字节寻址**：字地址 N 的字节地址 = 2N）
class SiiImage {
public:
    void Ensure(std::size_t bytes);
    void SetByte(std::size_t byteAddr, std::uint8_t v);
    std::uint8_t Byte(std::size_t byteAddr) const;
    void SetWord(std::uint16_t wordAddr, std::uint16_t v);
    std::uint16_t Word(std::uint16_t wordAddr) const;
    void SetDword(std::uint16_t wordAddr, std::uint32_t v);  // 小端双字
    std::size_t SizeBytes() const { return bytes_.size(); }
    const std::vector<std::uint8_t>& Bytes() const { return bytes_; }

private:
    std::vector<std::uint8_t> bytes_;
};

// 构造一份 SII：设备标识 + 邮箱参数 + STRINGS/GENERAL/FMMU/SM 段 + 结束字。
// sms 里给的是默认 SM 设置（主站随后会用 CoE 映射结果改写 SM2/SM3 的长度）。
SiiImage BuildSii(const SiiIdentity& id, const std::vector<SmSetting>& sms);

}  // namespace ecsim
}  // namespace ladderapp
