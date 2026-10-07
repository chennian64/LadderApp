// VirtualIo 实现：槽位组态对象（0xF050/0xF030）+ DI/DO 通道字 + 默认 PDO 映射。
#include "ladderapp/ethercatsim/VirtualIo.hpp"

#include <algorithm>

namespace ladderapp {
namespace ecsim {

namespace {

constexpr std::uint16_t kOdSlotRead = 0xF050;
constexpr std::uint16_t kOdSlotWrite = 0xF030;
constexpr std::uint16_t kOdInStatus = 0xF100;   // 过程映像开头的状态字
constexpr std::uint16_t kOdOutStatus = 0xF200;  // 过程映像开头的控制字
constexpr std::uint16_t kDiBase = 0x6000;       // DI 字：0x6000 + n*16
constexpr std::uint16_t kDoBase = 0x7000;       // DO 字：0x7000 + n*16

void PutLe(std::vector<std::uint8_t>& out, std::uint32_t v, std::size_t bytes) {
    for (std::size_t i = 0; i < bytes; ++i)
        out.push_back(static_cast<std::uint8_t>((v >> (8 * i)) & 0xFF));
}
std::uint32_t TakeLe(const std::vector<std::uint8_t>& in) {
    std::uint32_t v = 0;
    for (std::size_t i = 0; i < in.size() && i < 4; ++i)
        v |= static_cast<std::uint32_t>(in[i]) << (8 * i);
    return v;
}
std::size_t InputWordsOf(std::uint32_t slot) {
    switch (slot) {
        case VirtualIo::kSlot1616A: return 1;
        case VirtualIo::kSlot3200A: return 2;
        case VirtualIo::kSlot0032A: return 0;
        default: return 0;
    }
}
std::size_t OutputWordsOf(std::uint32_t slot) {
    switch (slot) {
        case VirtualIo::kSlot1616A: return 1;
        case VirtualIo::kSlot3200A: return 0;
        case VirtualIo::kSlot0032A: return 2;
        default: return 0;
    }
}

}  // namespace

bool VirtualIo::Init(const IoConfig& c) {
    Config esc;
    esc.identity.vendorId = c.vendorId;
    esc.identity.productCode = c.productCode;
    esc.identity.revision = 0x00010000;
    esc.identity.serial = 2;
    esc.identity.name = c.name;
    esc.identity.hasMailbox = true;
    esc.identity.hasDc = c.hasDc;
    esc.fmmuCount = 4;
    esc.smCount = 4;
    esc.ramKb = 8;
    SmSetting mbxOut{0x1000, 128, 0x26, 0x00, 0x01, 0x00};
    SmSetting mbxIn{0x1080, 128, 0x22, 0x00, 0x01, 0x00};
    SmSetting pdOut{0x1100, 64, 0x24, 0x00, 0x01, 0x00};
    SmSetting pdIn{0x1180, 64, 0x20, 0x00, 0x01, 0x00};
    esc.sms = {mbxOut, mbxIn, pdOut, pdIn};
    Load(esc);

    slots_ = c.slots;
    inputWords_ = 0;
    outputWords_ = 0;
    for (const auto s : slots_) {
        inputWords_ += InputWordsOf(s);
        outputWords_ += OutputWordsOf(s);
    }
    di_.assign(inputWords_ == 0 ? 1 : inputWords_, 0x0000);
    do_.assign(outputWords_ == 0 ? 1 : outputWords_, 0x0000);
    slotConfig_ = slots_;
    LoadDefaultMapping();
    return true;
}

void VirtualIo::LoadDefaultMapping() {
    // TxPDO：0x1AFF（0xF100 状态字）+ 每个 DI 槽一条 0x1Axx（0x6000+n*16）
    std::uint16_t txCount = 1;
    std::uint8_t diWord = 0;
    std::size_t pdoIdx = 0;
    SdoWrite(0x1AFF, 0, std::vector<std::uint8_t>{1});
    std::vector<std::uint8_t> e;
    PutLe(e, 0xF1000010u, 4);
    SdoWrite(0x1AFF, 1, e);
    SdoWrite(0x1C13, 0, std::vector<std::uint8_t>{0});
    {
        std::vector<std::uint8_t> idxBytes;
        PutLe(idxBytes, 0x1AFF, 2);
        SdoWrite(0x1C13, 1, idxBytes);
    }
    for (std::size_t s = 0; s < slots_.size(); ++s) {
        const std::size_t words = InputWordsOf(slots_[s]);
        if (words == 0) continue;
        const std::uint16_t pdo = static_cast<std::uint16_t>(0x1A00 + pdoIdx);
        SdoWrite(pdo, 0, std::vector<std::uint8_t>{static_cast<std::uint8_t>(words)});
        for (std::size_t k = 0; k < words; ++k) {
            // 第二个字节组按 0x11 放——跟 EtherCatManager::ConfigIO 的写法对齐
            const std::uint8_t sub = k == 0 ? static_cast<std::uint8_t>(1)
                                            : static_cast<std::uint8_t>(0x11);
            const std::uint32_t entry =
                (static_cast<std::uint32_t>(kDiBase + diWord * 16) << 16) | 0x0010;
            std::vector<std::uint8_t> eb;
            PutLe(eb, entry, 4);
            SdoWrite(pdo, sub, eb);
            ++diWord;
        }
        ++txCount;
        std::vector<std::uint8_t> idxBytes;
        PutLe(idxBytes, pdo, 2);
        SdoWrite(0x1C13, txCount, idxBytes);
        ++pdoIdx;
    }
    SdoWrite(0x1C13, 0, std::vector<std::uint8_t>{static_cast<std::uint8_t>(txCount)});

    // RxPDO：0x16FF（0xF200 控制字）+ 每个 DO 槽一条 0x16xx（0x7000+n*16）
    std::uint16_t rxCount = 1;
    std::uint8_t doWord = 0;
    pdoIdx = 0;
    SdoWrite(0x16FF, 0, std::vector<std::uint8_t>{1});
    e.clear();
    PutLe(e, 0xF2000010u, 4);
    SdoWrite(0x16FF, 1, e);
    SdoWrite(0x1C12, 0, std::vector<std::uint8_t>{0});
    {
        std::vector<std::uint8_t> idxBytes;
        PutLe(idxBytes, 0x16FF, 2);
        SdoWrite(0x1C12, 1, idxBytes);
    }
    for (std::size_t s = 0; s < slots_.size(); ++s) {
        const std::size_t words = OutputWordsOf(slots_[s]);
        if (words == 0) continue;
        const std::uint16_t pdo = static_cast<std::uint16_t>(0x1600 + pdoIdx);
        SdoWrite(pdo, 0, std::vector<std::uint8_t>{static_cast<std::uint8_t>(words)});
        for (std::size_t k = 0; k < words; ++k) {
            const std::uint8_t sub = k == 0 ? static_cast<std::uint8_t>(1)
                                            : static_cast<std::uint8_t>(0x11);
            const std::uint32_t entry =
                (static_cast<std::uint32_t>(kDoBase + doWord * 16) << 16) | 0x0010;
            std::vector<std::uint8_t> eb;
            PutLe(eb, entry, 4);
            SdoWrite(pdo, sub, eb);
            ++doWord;
        }
        ++rxCount;
        std::vector<std::uint8_t> idxBytes;
        PutLe(idxBytes, pdo, 2);
        SdoWrite(0x1C12, rxCount, idxBytes);
        ++pdoIdx;
    }
    SdoWrite(0x1C12, 0, std::vector<std::uint8_t>{static_cast<std::uint8_t>(rxCount)});
}

bool VirtualIo::DeviceOdRead(std::uint16_t idx, std::uint8_t sub,
                             std::vector<std::uint8_t>& out) const {
    if (idx == kOdSlotRead) {
        if (sub == 0) {
            PutLe(out, static_cast<std::uint32_t>(slots_.size()), 1);
            return true;
        }
        if (sub >= 1 && sub <= slots_.size()) {
            PutLe(out, slots_[sub - 1], 4);
            return true;
        }
        return false;
    }
    if (idx == kOdOutStatus) {  // 控制字（主站写进来的），可读回
        PutLe(out, do_.empty() ? 0u : static_cast<std::uint32_t>(0), 2);
        return true;
    }
    if (idx == kOdInStatus) {
        PutLe(out, 0u, 2);  // 状态字：0 = 端子正常
        return true;
    }
    if (idx >= kDiBase && idx < kDiBase + 0x1000) {
        const std::size_t word = (idx - kDiBase) / 16;
        if (word >= di_.size()) return false;
        PutLe(out, di_[word], 2);
        return true;
    }
    if (idx >= kDoBase && idx < kDoBase + 0x1000) {
        const std::size_t word = (idx - kDoBase) / 16;
        if (word >= do_.size()) return false;
        PutLe(out, do_[word], 2);
        return true;
    }
    return false;
}

bool VirtualIo::DeviceOdWrite(std::uint16_t idx, std::uint8_t sub,
                              const std::vector<std::uint8_t>& in) {
    if (in.empty()) return false;
    const std::uint32_t v = TakeLe(in);
    if (idx == kOdSlotWrite) {
        // 主站把组态回写给端子（真机据此按顺序把通道排进过程映像）
        if (sub == 0) {
            slotConfig_.assign(static_cast<std::size_t>(v & 0xFF), 0);
            return true;
        }
        if (sub >= 1 && sub <= slotConfig_.size()) {
            slotConfig_[sub - 1] = v;
            return true;
        }
        return false;
    }
    if (idx == kOdOutStatus) return true;  // 控制字接下即可
    if (idx >= kDoBase && idx < kDoBase + 0x1000) {
        const std::size_t word = (idx - kDoBase) / 16;
        if (word >= do_.size()) return false;
        do_[word] = static_cast<std::uint16_t>(v & 0xFFFF);
        return true;
    }
    return false;
}

void VirtualIo::SetInputBit(std::size_t idx, bool on) {
    const std::size_t word = idx / 16;
    if (word >= di_.size()) return;
    const std::uint16_t mask = static_cast<std::uint16_t>(1u << (idx % 16));
    if (on) di_[word] = static_cast<std::uint16_t>(di_[word] | mask);
    else di_[word] = static_cast<std::uint16_t>(di_[word] & static_cast<std::uint16_t>(~mask));
}

bool VirtualIo::InputBit(std::size_t idx) const {
    const std::size_t word = idx / 16;
    if (word >= di_.size()) return false;
    return (di_[word] & static_cast<std::uint16_t>(1u << (idx % 16))) != 0;
}

bool VirtualIo::OutputBit(std::size_t idx) const {
    const std::size_t word = idx / 16;
    if (word >= do_.size()) return false;
    return (do_[word] & static_cast<std::uint16_t>(1u << (idx % 16))) != 0;
}

}  // namespace ecsim
}  // namespace ladderapp
