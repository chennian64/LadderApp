// SII 映像构造实现。段布局按主站读取顺序对齐（见 ec_config.c / ec_main.c）：
//   - 标识区：字 0x0008 厂商、0x000A 产品码、0x000C 版本、0x000E 序列号
//   - 字 0x0018/0x0019 写邮箱地址/长度；0x001A/0x001B 读邮箱地址/长度
//   - 字 0x001C 邮箱协议
//   - 字 0x0040（ECT_SII_START）起是段链：STRINGS/GENERAL/FMMU/SM + 0xFFFF
#include "ladderapp/ethercatsim/SiiBuilder.hpp"

#include <algorithm>

namespace ladderapp {
namespace ecsim {

void SiiImage::Ensure(std::size_t bytes) {
    if (bytes_.size() < bytes) bytes_.resize(bytes, 0x00);
}

void SiiImage::SetByte(std::size_t byteAddr, std::uint8_t v) {
    Ensure(byteAddr + 1);
    bytes_[byteAddr] = v;
}

std::uint8_t SiiImage::Byte(std::size_t byteAddr) const {
    return byteAddr < bytes_.size() ? bytes_[byteAddr] : 0xFF;
}

void SiiImage::SetWord(std::uint16_t wordAddr, std::uint16_t v) {
    const std::size_t at = static_cast<std::size_t>(wordAddr) * 2;
    Ensure(at + 2);
    bytes_[at] = static_cast<std::uint8_t>(v & 0xFF);
    bytes_[at + 1] = static_cast<std::uint8_t>(v >> 8);
}

std::uint16_t SiiImage::Word(std::uint16_t wordAddr) const {
    const std::size_t at = static_cast<std::size_t>(wordAddr) * 2;
    if (at + 1 >= bytes_.size()) return 0xFFFF;
    return static_cast<std::uint16_t>(bytes_[at] | (bytes_[at + 1] << 8));
}

void SiiImage::SetDword(std::uint16_t wordAddr, std::uint32_t v) {
    SetWord(wordAddr, static_cast<std::uint16_t>(v & 0xFFFF));
    SetWord(static_cast<std::uint16_t>(wordAddr + 1), static_cast<std::uint16_t>(v >> 16));
}

namespace {

// 往 cursor 位置写一节；返回下一节的**字地址**（各节按字对齐）
std::uint16_t WriteStringSection(SiiImage& s, std::uint16_t w, const std::string& name) {
    if (name.empty()) return w;
    const std::size_t payloadBytes = 1 + 1 + name.size();  // 串数 + (长度,内容)
    const std::uint16_t words = static_cast<std::uint16_t>(2 + (payloadBytes + 1) / 2);
    s.SetWord(w, static_cast<std::uint16_t>(kSiiString));
    s.SetWord(static_cast<std::uint16_t>(w + 1), words);
    // siifind 返回长度字的字节地址，siistring 再 +2 跳过段头
    std::size_t b = static_cast<std::size_t>(w + 2) * 2;
    s.SetByte(b++, 1);                                   // 串数量
    s.SetByte(b++, static_cast<std::uint8_t>(name.size()));
    for (char c : name) s.SetByte(b++, static_cast<std::uint8_t>(c));
    return static_cast<std::uint16_t>(w + words);
}

std::uint16_t WriteGeneralSection(SiiImage& s, std::uint16_t w, const SiiIdentity& id) {
    // 段长 16 字；字段相对段首的字节偏移按 SOEM 的读法排：
    //   +9 CoE 能力（siifind 返回"+0x07"是从长度字算起）
    //   +10 FoE、+11 EoE、+12 SoE、+15 bit1=blockLRW、+16 EbusCurrent
    const std::size_t base = static_cast<std::size_t>(w) * 2;
    s.SetWord(w, static_cast<std::uint16_t>(kSiiGeneral));
    s.SetWord(static_cast<std::uint16_t>(w + 1), 16);
    s.SetByte(base + 4, 0x00);  // 物理层端口等
    s.SetByte(base + 9, id.coeDetails);
    s.SetByte(base + 10, id.foeDetails);
    s.SetByte(base + 11, id.eoeDetails);
    s.SetByte(base + 12, id.soeDetails);
    s.SetByte(base + 15, 0x00);  // 支持 LRW（bit1=0 表示可以用 LRW）
    s.SetWord(static_cast<std::uint16_t>(w + 8), id.ebusCurrent);
    return static_cast<std::uint16_t>(w + 16);
}

std::uint16_t WriteFmmuSection(SiiImage& s, std::uint16_t w) {
    // 首项为"FMMU 数量"字（SOEM 读成 nFMMU 后 *2），随后是各 FMMU 用途字节：
    // 1=输出、2=输入、3=SM0 状态、4=SM1 状态（这里只声明后两个以后再配置）
    const std::size_t base = static_cast<std::size_t>(w) * 2;
    s.SetWord(w, static_cast<std::uint16_t>(kSiiFmmu));
    s.SetWord(static_cast<std::uint16_t>(w + 1), 4);
    s.SetWord(static_cast<std::uint16_t>(w + 2), 1);
    s.SetByte(base + 6, 1);
    s.SetByte(base + 7, 2);
    return static_cast<std::uint16_t>(w + 4);
}

std::uint16_t WriteSmSection(SiiImage& s, std::uint16_t w, const std::vector<SmSetting>& sms) {
    const int n = static_cast<int>(sms.size());
    if (n == 0) return w;
    // 段首一个字 = SM 数据的**字数**（每条 4 字），SOEM 用 nSM = w/4 还原条数
    const std::uint16_t words = static_cast<std::uint16_t>(2 + 1 + 4 * n);
    s.SetWord(w, static_cast<std::uint16_t>(kSiiSm));
    s.SetWord(static_cast<std::uint16_t>(w + 1), words);
    s.SetWord(static_cast<std::uint16_t>(w + 2), static_cast<std::uint16_t>(4 * n));
    std::size_t b = static_cast<std::size_t>(w + 3) * 2;
    for (const auto& sm : sms) {
        s.SetByte(b++, static_cast<std::uint8_t>(sm.physAddr & 0xFF));
        s.SetByte(b++, static_cast<std::uint8_t>(sm.physAddr >> 8));
        s.SetByte(b++, static_cast<std::uint8_t>(sm.length & 0xFF));
        s.SetByte(b++, static_cast<std::uint8_t>(sm.length >> 8));
        s.SetByte(b++, sm.control);
        s.SetByte(b++, sm.status);
        s.SetByte(b++, sm.activate);
        s.SetByte(b++, sm.pdiCtrl);
    }
    return static_cast<std::uint16_t>(w + words);
}

}  // namespace

SiiImage BuildSii(const SiiIdentity& id, const std::vector<SmSetting>& sms) {
    SiiImage s;
    s.Ensure(256);
    // 0. ESC 上电加载区（字 0..7）：寄存器初值，主站不读，置 0
    s.SetDword(0x0008, id.vendorId);
    s.SetDword(0x000A, id.productCode);
    s.SetDword(0x000C, id.revision);
    s.SetDword(0x000E, id.serial);
    if (id.hasMailbox) {
        s.SetWord(0x0018, id.rxMailboxAddr);
        s.SetWord(0x0019, id.rxMailboxSize);
        s.SetWord(0x001A, id.txMailboxAddr);
        s.SetWord(0x001B, id.txMailboxSize);
        s.SetWord(0x001C, id.mailboxProtocols);
    }
    std::uint16_t w = 0x0040;  // ECT_SII_START
    w = WriteStringSection(s, w, id.name);
    w = WriteGeneralSection(s, w, id);
    w = WriteFmmuSection(s, w);
    w = WriteSmSection(s, w, sms);
    s.SetWord(w, static_cast<std::uint16_t>(kSiiEnd));
    return s;
}

}  // namespace ecsim
}  // namespace ladderapp
