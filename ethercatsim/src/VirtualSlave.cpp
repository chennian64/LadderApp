// VirtualSlave 实现：寄存器空间、SII 访问、邮箱搬运、PDO 映射与每周期推进。
#include "ladderapp/ethercatsim/VirtualSlave.hpp"

#include <algorithm>
#include <cstring>

#include "ladderapp/ethercatsim/CoeServer.hpp"
#include "ladderapp/ethercatsim/EcFrame.hpp"

namespace ladderapp {
namespace ecsim {

namespace {

// SII 访问命令（EC_ECMD_* 的低字节；值本身是 16 位：READ=0x0100 等）
constexpr std::uint16_t kSiiCmdRead = 0x0100;
constexpr std::uint16_t kSiiCmdWrite = 0x0201;
constexpr std::uint16_t kSiiCmdReload = 0x0300;
constexpr std::uint8_t kSmStatusMailboxFull = 0x08;
constexpr std::uint16_t kPdoRxAssign = 0x1C12;
constexpr std::uint16_t kPdoTxAssign = 0x1C13;
constexpr std::uint16_t kSmCommType = 0x1C00;

bool Overlap(std::uint16_t a, std::size_t aLen, std::uint16_t b, std::size_t bLen) {
    const std::uint32_t a0 = a, a1 = a + static_cast<std::uint32_t>(aLen) - 1;
    const std::uint32_t b0 = b, b1 = b + static_cast<std::uint32_t>(bLen) - 1;
    return a1 >= b0 && a0 <= b1;
}

}  // namespace

void VirtualSlave::Load(const Config& cfg) {
    cfg_ = cfg;
    sii_ = BuildSii(cfg.identity, cfg.sms);
    dpram_.assign(static_cast<std::size_t>(kRegSpaceSize) +
                      static_cast<std::size_t>(cfg.ramKb) * 1024,
                  0x00);
    // 上电缺省寄存器（主站识别必经的那几个）
    dpram_[kRegType] = 0x02;                    // 标准 ESC
    dpram_[kRegRevision] = 0x01;
    dpram_[kRegFmmuCount] = cfg.fmmuCount;
    dpram_[kRegSmCount] = cfg.smCount;
    dpram_[kRegRamSize] = static_cast<std::uint8_t>(cfg.ramKb);
    dpram_[kRegPortDesc] = 0x0F;                // 4 个端口
    dpram_[kRegEscSupport] = 0x05;              // FMMU + DC（SOEM 判 hasdc 看 bit2）
    WrU16(dpram_.data() + kRegDlStatus, 0x0A00);  // 端口 0/1 已建链
    dpram_[kRegAlStatus] = kAlInit;
    WrU16(dpram_.data() + kRegAlStatusCode, 0x0000);
    // SM 上电配置（来自 SII SM 段；主站随后会用映射结果改写长度）
    for (std::size_t n = 0; n < cfg.sms.size() && n < cfg.smCount; ++n) {
        const auto& s = cfg.sms[n];
        const std::size_t at = kRegSm0 + n * 8;
        WrU16(dpram_.data() + at, s.physAddr);
        WrU16(dpram_.data() + at + 2, s.length);
        dpram_[at + 4] = s.control;
        dpram_[at + 5] = s.status;
        dpram_[at + 6] = s.activate;
        dpram_[at + 7] = s.pdiCtrl;
    }
    alStatus_ = kAlInit;
    alStatusCode_ = 0;
    pdoDirty_ = true;
    od_.clear();
    lastFrameTag_ = 0;
    rxImage_.clear();
    txImage_.clear();
}

std::uint8_t VirtualSlave::ReadByte(std::uint16_t ado) {
    switch (ado) {
        case kRegType: return 0x02;
        case kRegRevision: return 0x01;
        case kRegBuild: case kRegBuild + 1: return 0x00;
        case kRegFmmuCount: return cfg_.fmmuCount;
        case kRegSmCount: return cfg_.smCount;
        case kRegRamSize: return static_cast<std::uint8_t>(cfg_.ramKb);
        case kRegPortDesc: return 0x0F;
        case kRegEscSupport: return 0x05;  // FMMU + DC
        case kRegStationAddr:
        case kRegStationAddr + 1:
            return static_cast<std::uint8_t>(stationAddr_ >> (8 * (ado - kRegStationAddr)));
        case kRegAliasAddr: case kRegAliasAddr + 1: return 0x00;
        case kRegDlStatus: case kRegDlStatus + 1:
            return static_cast<std::uint8_t>(0x0A00 >> (8 * (ado - kRegDlStatus)));
        case kRegAlStatus: return static_cast<std::uint8_t>(alStatus_);
        case kRegAlStatusCode: case kRegAlStatusCode + 1:
            return static_cast<std::uint8_t>(alStatusCode_ >> (8 * (ado - kRegAlStatusCode)));
        case kRegEepCtl: case kRegEepCtl + 1:
            return 0x00;  // 从不在忙：SII 访问在本地即时完成
        default:
            break;
    }
    // SM 状态寄存器 bit3 = 读邮箱已满（主站用它判断有没有应答）
    for (int n = 0; n < cfg_.smCount; ++n) {
        const std::size_t at = kRegSm0 + static_cast<std::size_t>(n) * 8;
        if (ado == at + 5) {
            std::uint8_t v = dpram_[at + 5];
            if (n == 1 && mailboxPending_) v |= kSmStatusMailboxFull;
            return v;
        }
    }
    return ado < dpram_.size() ? dpram_[ado] : 0x00;
}

void VirtualSlave::WriteByte(std::uint16_t ado, std::uint8_t v) {
    if (ado >= dpram_.size()) return;
    dpram_[ado] = v;
}

void VirtualSlave::AfterRegisterWrite(std::uint16_t ado, std::size_t len) {
    // 站优先级：主站写 0x0010 分配（APWR/FPWR 都可能）
    if (Overlap(ado, len, kRegStationAddr, 2)) {
        stationAddr_ = RdU16(dpram_.data() + kRegStationAddr);
        hasStationAddr_ = true;
    }
    // AL 控制：这里做"宽松"状态机——请求即切换，不做 PRE-OP 前的 SM 校验。
    // 真机会要求 SM/邮箱先配好；模拟器卡住只会让调试更难，且主站关心的正是
    // "能不能走到 OP"、"RAM/GPIO 有没有通"。
    if (Overlap(ado, len, kRegAlControl, 2)) SetAlControl(RdU16(dpram_.data() + kRegAlControl));
    // SII 访问：写{EPCFG? 0x0502 命令字 + 0x0504 地址} 即触发一次读/写
    if (Overlap(ado, len, kRegEepCtl, 6)) {
        std::uint16_t cmd = RdU16(dpram_.data() + kRegEepCtl);
        std::uint16_t addr = RdU16(dpram_.data() + kRegEepAddr);
        // 有的协议说明按大端排这两字，实现上两种都认：先用小端解释，
        // 解释不出已知命令就换大端（真机上这一位错过就完全读不到 SII）。
        if (cmd != kSiiCmdRead && cmd != kSiiCmdWrite && cmd != kSiiCmdReload && cmd != 0x0000) {
            const std::uint16_t be = static_cast<std::uint16_t>((cmd >> 8) | (cmd << 8));
            if (be == kSiiCmdRead || be == kSiiCmdWrite || be == kSiiCmdReload) {
                cmd = be;
                addr = static_cast<std::uint16_t>((addr >> 8) | (addr << 8));
            }
        }
        SiiCommand(cmd, addr);
    }
}

void VirtualSlave::AfterProcessRead(std::uint16_t ado, std::size_t len) {
    // 读到读邮箱最后一字节 → 硬件会把"满"标志清掉
    const SmSlot out = Sm(1);
    if (out.startAddr != 0 && out.length != 0) {
        if (Overlap(ado, len, static_cast<std::uint16_t>(out.startAddr + out.length - 1), 1))
            mailboxPending_ = false;
    }
}

void VirtualSlave::SetAlControl(std::uint16_t v) {
    const std::uint8_t req = static_cast<std::uint8_t>(v & 0x0F);
    if (req == kAlInit || req == kAlPreOp || req == kAlSafeOp || req == kAlOp) {
        alStatus_ = req;
        alStatusCode_ = 0x0000;
        WrU16(dpram_.data() + kRegAlStatus, static_cast<std::uint16_t>(req | 0x00));
        WrU16(dpram_.data() + kRegAlStatusCode, 0x0000);
    }
}

void VirtualSlave::SiiCommand(std::uint16_t cmdWord, std::uint16_t addr) {
    switch (cmdWord) {
        case kSiiCmdRead: SiiLoadData(addr); break;
        case kSiiCmdWrite: {
            const std::uint16_t v = RdU16(dpram_.data() + kRegEepData);
            sii_.SetWord(addr, v);
            break;
        }
        case kSiiCmdReload:
        default:
            break;
    }
}

void VirtualSlave::SiiLoadData(std::uint16_t wordAddr) {
    // 一次给**两个字**：主站每次读 4 字节（我们不置 R64，所以不会读 8 字节），
    // 把它拷到 EEPDAT 上即可（siigetbyte 缓存时也是这么拼的）。
    const std::uint16_t w0 = sii_.Word(wordAddr);
    const std::uint16_t w1 = sii_.Word(static_cast<std::uint16_t>(wordAddr + 1));
    WrU16(dpram_.data() + kRegEepData, w0);
    WrU16(dpram_.data() + kRegEepData + 2, w1);
    WrU16(dpram_.data() + kRegEepData + 4, sii_.Word(static_cast<std::uint16_t>(wordAddr + 2)));
    WrU16(dpram_.data() + kRegEepData + 6, sii_.Word(static_cast<std::uint16_t>(wordAddr + 3)));
}

void VirtualSlave::PhysicalRead(std::uint16_t ado, std::uint8_t* dst, std::size_t len) {
    for (std::size_t i = 0; i < len; ++i) {
        const std::uint16_t a = static_cast<std::uint16_t>(ado + i);
        dst[i] = ReadByte(a);
    }
    AfterProcessRead(ado, len);
}

void VirtualSlave::PhysicalWrite(std::uint16_t ado, const std::uint8_t* src, std::size_t len) {
    for (std::size_t i = 0; i < len; ++i)
        WriteByte(static_cast<std::uint16_t>(ado + i), src[i]);
    AfterRegisterWrite(ado, len);
    // 写邮箱（SM0）→ 立即处理并给出应答（真机是固件异步处理，这里同步，
    // 主站下一帧就能看见 SM1 状态置起）
    const SmSlot in = Sm(0);
    if (in.startAddr != 0 && in.length != 0 && ado == in.startAddr) {
        HandleMailboxWrite(ado, src, len);
    }
}

void VirtualSlave::HandleMailboxWrite(std::uint16_t /*ado*/, const std::uint8_t* src,
                                      std::size_t len) {
    const std::vector<std::uint8_t> resp = coe_.HandleMailbox(src, len);
    if (resp.empty()) return;
    const SmSlot out = Sm(1);
    if (out.startAddr == 0 || out.length == 0) return;
    const std::size_t n = std::min<std::size_t>(resp.size(), out.length);
    if (static_cast<std::size_t>(out.startAddr) + n <= dpram_.size())
        std::memcpy(dpram_.data() + out.startAddr, resp.data(), n);
    mailboxPending_ = true;
}

VirtualSlave::SmSlot VirtualSlave::Sm(int n) const {
    SmSlot s;
    const std::size_t at = kRegSm0 + static_cast<std::size_t>(n) * 8;
    if (at + 8 > dpram_.size()) return s;
    s.startAddr = RdU16(dpram_.data() + at);
    s.length = RdU16(dpram_.data() + at + 2);
    s.control = dpram_[at + 4];
    s.status = dpram_[at + 5];
    s.activate = dpram_[at + 6];
    s.pdiCtrl = dpram_[at + 7];
    return s;
}

VirtualSlave::FmmuSlot VirtualSlave::Fmmu(int n) const {
    FmmuSlot f;
    const std::size_t at = kRegFmmu0 + static_cast<std::size_t>(n) * 16;
    if (at + 16 > dpram_.size()) return f;
    f.logStart = RdU32(dpram_.data() + at);
    f.logLength = RdU16(dpram_.data() + at + 4);
    f.logStartBit = dpram_[at + 6];
    f.logEndBit = dpram_[at + 7];
    f.physStart = RdU16(dpram_.data() + at + 8);
    f.physStartBit = dpram_[at + 10];
    f.type = dpram_[at + 11];
    f.active = (dpram_[at + 12] & 0x01) != 0;
    return f;
}

int VirtualSlave::LogicalAccess(std::uint8_t cmd, std::uint32_t logAddr, std::uint8_t* data,
                                std::size_t len) {
    const bool wantRead = (cmd == kCmdLrd || cmd == kCmdLrw);
    const bool wantWrite = (cmd == kCmdLwr || cmd == kCmdLrw);
    bool hitRead = false, hitWrite = false;
    if (len == 0) return 0;
    const std::uint64_t dgStart = logAddr;
    const std::uint64_t dgEnd = dgStart + static_cast<std::uint64_t>(len) - 1;
    for (int n = 0; n < cfg_.fmmuCount; ++n) {
        const FmmuSlot f = Fmmu(n);
        if (!f.active || f.logLength == 0) continue;
        const std::uint64_t fStart = f.logStart;
        const std::uint64_t fEnd = fStart + static_cast<std::uint64_t>(f.logLength) - 1;
        if (dgEnd < fStart || dgStart > fEnd) continue;
        const std::uint64_t from = std::max<std::uint64_t>(dgStart, fStart);
        const std::uint64_t to = std::min<std::uint64_t>(dgEnd, fEnd);
        for (std::uint64_t la = from; la <= to; ++la) {
            const std::uint64_t phys =
                static_cast<std::uint64_t>(f.physStart) + (la - fStart);
            if (phys >= dpram_.size()) continue;
            const std::size_t off = static_cast<std::size_t>(la - dgStart);
            if (f.type == 1 && wantRead) {  // FMMU 读：从站把 RAM 交给主站
                data[off] = dpram_[static_cast<std::size_t>(phys)];
                hitRead = true;
            } else if (f.type == 2 && wantWrite) {  // FMMU 写：主站写进 RAM
                dpram_[static_cast<std::size_t>(phys)] = data[off];
                hitWrite = true;
            }
        }
    }
    return (hitRead ? 1 : 0) + (hitWrite ? 2 : 0);
}

// ---- 对象字典 ----

bool VirtualSlave::IsMappingIndex(std::uint16_t idx) {
    if (idx == kPdoRxAssign || idx == kPdoTxAssign) return true;
    return (idx >= 0x1600 && idx <= 0x16FF) || (idx >= 0x1A00 && idx <= 0x1AFF);
}

bool VirtualSlave::SdoRead(std::uint16_t idx, std::uint8_t sub,
                           std::vector<std::uint8_t>& out) const {
    if (idx == kSmCommType) {
        if (sub == 0) {
            out.assign(1, static_cast<std::uint8_t>(cfg_.smCount));
            return true;
        }
        if (sub >= 1 && sub <= cfg_.smCount) {
            const std::uint8_t types[4] = {kSmMailboxOut, kSmMailboxIn, kSmOutputs, kSmInputs};
            out.assign(1, sub <= 4 ? types[sub - 1] : static_cast<std::uint8_t>(0));
            return true;
        }
        return false;
    }
    if (IsMappingIndex(idx)) {
        const ObjKey key{idx, sub};
        const auto it = od_.find(key);
        if (it == od_.end()) {
            out.assign(1, 0x00);  // 没写过的映射/指派对象按 0（空 PDO）
            return true;
        }
        out = it->second;
        return true;
    }
    return DeviceOdRead(idx, sub, out);
}

bool VirtualSlave::SdoWrite(std::uint16_t idx, std::uint8_t sub,
                            const std::vector<std::uint8_t>& in) {
    if (idx == kSmCommType) return false;  // SM 通信类型是只读描述
    if (IsMappingIndex(idx)) {
        od_[ObjKey{idx, sub}] = in;
        pdoDirty_ = true;
        return true;
    }
    return DeviceOdWrite(idx, sub, in);
}

// ---- PDO 映射 ----

void VirtualSlave::RebuildPdoImages() {
    rxMap_.clear();
    txMap_.clear();
    auto build = [this](std::uint16_t assignIdx, std::vector<MapEntry>& out) {
        std::vector<std::uint8_t> tmp;
        if (!SdoRead(assignIdx, 0, tmp) || tmp.empty()) return;
        const std::size_t count = tmp[0];
        for (std::size_t i = 1; i <= count && i <= 255; ++i) {
            if (!SdoRead(assignIdx, static_cast<std::uint8_t>(i), tmp) || tmp.size() < 2) continue;
            const std::uint16_t pdoIdx = static_cast<std::uint16_t>(tmp[0] | (tmp[1] << 8));
            if (pdoIdx == 0) continue;
            std::vector<std::uint8_t> cnt;
            if (!SdoRead(pdoIdx, 0, cnt) || cnt.empty()) continue;
            const std::size_t entries = cnt[0];
            for (std::size_t j = 1; j <= entries && j <= 255; ++j) {
                std::vector<std::uint8_t> e;
                if (!SdoRead(pdoIdx, static_cast<std::uint8_t>(j), e) || e.size() < 4) continue;
                // 映射项编码 = index<<16 | subindex<<8 | bitLength，**小端**存放：
                //   e[0]=位数、e[1]=子索引、e[2..3]=索引
                // （EtherCatManager 那边 htoel(0x60600008) 落到线上就是这么排的）
                auto indexOf = [](const std::vector<std::uint8_t>& v) -> std::uint16_t {
                    return static_cast<std::uint16_t>(v[2] | (v[3] << 8));
                };
                if (indexOf(e) == 0) {
                    // EtherCatManager::ConfigIO 给双字模块配映射时把第二条写在
                    // subindex 0x11 而不是 2（它自己的写法），这里补一手，免得
                    // 32 点模块只映出一个字、GetIO 认不到后 16 个通道。
                    std::vector<std::uint8_t> alt;
                    const bool ok = j >= 2 &&
                                    SdoRead(pdoIdx, static_cast<std::uint8_t>(j + 0x10), alt) &&
                                    alt.size() >= 4 && indexOf(alt) != 0;
                    if (!ok) continue;
                    e = alt;
                }
                MapEntry m;
                m.index = indexOf(e);
                m.subindex = e[1];
                const unsigned bits = e[0];
                m.bytes = static_cast<std::size_t>((bits + 7) / 8);
                out.push_back(m);
            }
        }
    };
    build(kPdoRxAssign, rxMap_);
    build(kPdoTxAssign, txMap_);
    std::size_t rxBytes = 0, txBytes = 0;
    for (const auto& m : rxMap_) rxBytes += m.bytes;
    for (const auto& m : txMap_) txBytes += m.bytes;
    rxImage_.assign(rxBytes, 0x00);
    txImage_.assign(txBytes, 0x00);
    pdoDirty_ = false;
}

void VirtualSlave::UnpackRx() {
    std::size_t off = 0;
    for (const auto& m : rxMap_) {
        if (off + m.bytes > rxImage_.size()) break;
        SdoWrite(m.index, m.subindex,
                 std::vector<std::uint8_t>(
                     rxImage_.begin() + static_cast<std::ptrdiff_t>(off),
                     rxImage_.begin() + static_cast<std::ptrdiff_t>(off + m.bytes)));
        off += m.bytes;
    }
}

void VirtualSlave::PackTx() {
    std::size_t off = 0;
    for (const auto& m : txMap_) {
        if (off + m.bytes > txImage_.size()) break;
        std::vector<std::uint8_t> v;
        SdoRead(m.index, m.subindex, v);
        for (std::size_t i = 0; i < m.bytes; ++i)
            txImage_[off + i] = i < v.size() ? v[i] : static_cast<std::uint8_t>(0);
        off += m.bytes;
    }
}

void VirtualSlave::Update(std::uint64_t frameTag, double dt) {
    if (frameTag == lastFrameTag_) return;  // 同一帧里多个数据报只推进一次
    lastFrameTag_ = frameTag;
    if (pdoDirty_) RebuildPdoImages();

    const SmSlot outs = Sm(2);
    const SmSlot ins = Sm(3);
    if (!rxImage_.empty() && outs.startAddr != 0) {
        const std::size_t n = std::min<std::size_t>(rxImage_.size(), outs.length);
        if (static_cast<std::size_t>(outs.startAddr) + n <= dpram_.size())
            std::memcpy(rxImage_.data(), dpram_.data() + outs.startAddr, n);
    }
    UnpackRx();
    if (dt < 0.0) dt = 0.0;
    if (dt > 0.25) dt = 0.25;  // 掉线/暂停后别把积分爆掉
    Step(dt);
    PackTx();
    if (!txImage_.empty() && ins.startAddr != 0) {
        const std::size_t n = std::min<std::size_t>(txImage_.size(), ins.length);
        if (static_cast<std::size_t>(ins.startAddr) + n <= dpram_.size())
            std::memcpy(dpram_.data() + ins.startAddr, txImage_.data(), n);
    }
}

}  // namespace ecsim
}  // namespace ladderapp
