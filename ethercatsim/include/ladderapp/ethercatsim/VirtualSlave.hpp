// VirtualSlave：一台虚拟 ESC（从站控制器）。
//
// 它是"像硬件的那部分"：寄存器空间、进程数据 RAM、同步管理器（SM）、FMMU、
// AL 状态机、SII EEPROM 访问、CoE 邮箱搬运。具体设备（虚拟伺服、虚拟 IO）
// 在它之上派生，只负责对象字典里的实时对象与每周期的运动/IO 行为。
//
// 关键事实（对照 SOEM 主站源码，不是凭印象）：
//   - 站优先级由主站写 0x0010 分配（ec_config.c：APWRw(slave+EC_NODEOFFSET)）；
//     之后主站用 FPWR/FPRD 按该地址寻址，物理 A/B 地址自增命令要"每过一个
//     从站 +1"，因为主站发的是 -(k-1)。
//   - SII 通过 FPWR(0x0502){cmd,addr} 下命令、FPRD(0x0508) 取 4 字节，
//     一次带宽给你不止一字：必须把字 N 与 N+1 一起放在 EEPDAT 上。
//   - 过程数据走逻辑地址 + FMMU：rk——有效率 FMMU 命中读部分给 WKC +1、
//     写部分 +2（SOEM 的 expectedWKC = outputsWKC*2 + inputsWKC 印证）。
//   - 邮箱：主站 FPWR 整段写 SM0（写邮箱），随后轮询 SM1 状态寄存器 bit3；
//     从站应答前必须先把 bit3 置起。
#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

#include "ladderapp/ethercatsim/CoeServer.hpp"
#include "ladderapp/ethercatsim/SiiBuilder.hpp"

namespace ladderapp {
namespace ecsim {

// ESC 寄存器地址（与 SOEM ethercattype.h 的同名常量一一对应）
enum EscReg : std::uint16_t {
    kRegType = 0x0000,
    kRegRevision = 0x0001,
    kRegBuild = 0x0002,
    kRegFmmuCount = 0x0004,
    kRegSmCount = 0x0005,
    kRegRamSize = 0x0006,
    kRegPortDesc = 0x0007,
    kRegEscSupport = 0x0008,
    kRegStationAddr = 0x0010,
    kRegAliasAddr = 0x0012,
    kRegDlControl = 0x0100,
    kRegDlPort = 0x0101,
    kRegDlAlias = 0x0103,
    kRegDlStatus = 0x0110,
    kRegAlControl = 0x0120,
    kRegAlStatus = 0x0130,
    kRegAlStatusCode = 0x0134,
    kRegPdiControl = 0x0140,
    kRegIrqMask = 0x0200,
    kRegRxErr = 0x0300,
    kRegWatchdog = 0x0442,
    kRegEepCfg = 0x0500,
    kRegEepCtl = 0x0502,
    kRegEepAddr = 0x0504,
    kRegEepData = 0x0508,
    kRegFmmu0 = 0x0600,
    kRegSm0 = 0x0800,
    kRegDcTime0 = 0x0900,
    kRegDcSysTime = 0x0910,
    kRegDcSysOffset = 0x0920,
    kRegDcCuc = 0x0980,
    kRegDcSyncAct = 0x0981,
    kRegDcStart0 = 0x0990,
    kRegDcCycle0 = 0x09A0,
    kRegDcCycle1 = 0x09A4
};

// AL 状态（CiA402 之外的 EtherCAT 从站状态机）
enum AlState : std::uint8_t {
    kAlInit = 0x01,
    kAlPreOp = 0x02,
    kAlSafeOp = 0x04,
    kAlOp = 0x08,
    kAlErrInd = 0x10
};

// SM 用途（0x1C00 里的 SM 通信类型）
enum SmType : std::uint8_t {
    kSmUnused = 0,
    kSmMailboxOut = 1,
    kSmMailboxIn = 2,
    kSmOutputs = 3,
    kSmInputs = 4
};

class VirtualSlave : public OdHost {
public:
    VirtualSlave() = default;
    virtual ~VirtualSlave() = default;

    struct Config {
        SiiIdentity identity;
        std::vector<SmSetting> sms;
        std::uint8_t fmmuCount = 4;
        std::uint8_t smCount = 4;
        std::uint16_t ramKb = 8;  // 0x1000 之后的进程数据空间
    };

    void Load(const Config& cfg);
    const Config& Cfg() const { return cfg_; }
    const std::string& Name() const { return cfg_.identity.name; }

    // ---- 环调度侧 ----
    std::uint16_t StationAddress() const { return stationAddr_; }
    bool HasStationAddress() const { return hasStationAddr_; }
    void SetStationAddress(std::uint16_t a) {
        stationAddr_ = a;
        hasStationAddr_ = true;
    }
    void ClearStationAddress() { hasStationAddr_ = false; }

    // 物理寄存器读写（AP*/FP*/B* 命令）
    void PhysicalRead(std::uint16_t ado, std::uint8_t* dst, std::size_t len);
    void PhysicalWrite(std::uint16_t ado, const std::uint8_t* src, std::size_t len);

    // 逻辑寻址（LRD/LWR/LRW，经 FMMU）：返回本次应叠加的 WKC 增量
    int LogicalAccess(std::uint8_t cmd, std::uint32_t logAddr, std::uint8_t* data,
                      std::size_t len);

    std::uint16_t AlStatus() const { return alStatus_; }
    void SetAlControl(std::uint16_t v);

    // 每总线周期推进一次（frameTag 变化才推进，避免一帧内多次 step）
    void Update(std::uint64_t frameTag, double dt);

    // ---- 对象字典：SDO 访问入口 ----
    // 0x1C00/0x1C12/0x1C13 与 0x16xx/0x1Axx（PDO 映射）由本类托管——主站是
    // **运行时把它们写进来** 的，必须能读回；其余索引交给设备。
    bool SdoRead(std::uint16_t idx, std::uint8_t sub, std::vector<std::uint8_t>& out) const;
    bool SdoWrite(std::uint16_t idx, std::uint8_t sub, const std::vector<std::uint8_t>& in);

    // OdHost 接口（CoE 邮箱就按这两个名字调用）
    bool OdRead(std::uint16_t idx, std::uint8_t sub, std::vector<std::uint8_t>& out) const override {
        return SdoRead(idx, sub, out);
    }
    bool OdWrite(std::uint16_t idx, std::uint8_t sub, const std::vector<std::uint8_t>& in) override {
        return SdoWrite(idx, sub, in);
    }

    // PDO 映像（供派生类与面板读）
    const std::vector<std::uint8_t>& RxImage() const { return rxImage_; }
    const std::vector<std::uint8_t>& TxImage() const { return txImage_; }
    std::size_t RxSize() const { return rxImage_.size(); }
    std::size_t TxSize() const { return txImage_.size(); }

protected:
    // 设备专用对象（false → SDO abort 0x06040043）
    virtual bool DeviceOdRead(std::uint16_t idx, std::uint8_t sub,
                              std::vector<std::uint8_t>& out) const {
        (void)idx; (void)sub; (void)out;
        return false;
    }
    virtual bool DeviceOdWrite(std::uint16_t idx, std::uint8_t sub,
                               const std::vector<std::uint8_t>& in) {
        (void)idx; (void)sub; (void)in;
        return false;
    }
    // 设备每周期行为：dt 秒内推进自身模型（位置积分/输入刷新）
    virtual void Step(double dt) { (void)dt; }

    const SiiImage& Sii() const { return sii_; }
    // 派生类/面板可在需要时直接改自己的非 SDO 状态

private:
    enum : std::uint16_t { kRegSpaceSize = 0x1000 };

    std::uint8_t ReadByte(std::uint16_t ado);
    void WriteByte(std::uint16_t ado, std::uint8_t v);
    void AfterRegisterWrite(std::uint16_t ado, std::size_t len);
    void AfterProcessRead(std::uint16_t ado, std::size_t len);

    // SII
    void SiiCommand(std::uint16_t cmdWord, std::uint16_t addr);
    void SiiLoadData(std::uint16_t wordAddr);

    // 邮箱
    void HandleMailboxWrite(std::uint16_t ado, const std::uint8_t* src, std::size_t len);
    bool MailboxPending() const;
    void ClearMailboxPending();

    // PDO 映射重建 + 拆包/打包
    void RebuildPdoImages();
    void UnpackRx();
    void PackTx();
    bool OdEntryBytes(std::uint16_t idx, std::uint8_t sub, std::size_t wantBytes,
                      std::uint8_t* dst) const;
    void SetOdEntryBytes(std::uint16_t idx, std::uint8_t sub, const std::uint8_t* src,
                         std::size_t bytes);
    static bool IsMappingIndex(std::uint16_t idx);

    // SM/FMMU 当前配置（从寄存器空间解出来）
    struct SmSlot {
        std::uint16_t startAddr = 0;
        std::uint16_t length = 0;
        std::uint8_t control = 0;
        std::uint8_t status = 0;
        std::uint8_t activate = 0;
        std::uint8_t pdiCtrl = 0;
    };
    struct FmmuSlot {
        std::uint32_t logStart = 0;
        std::uint16_t logLength = 0;
        std::uint8_t logStartBit = 0;
        std::uint8_t logEndBit = 0;
        std::uint16_t physStart = 0;
        std::uint8_t physStartBit = 0;
        std::uint8_t type = 0;
        bool active = false;
    };
    SmSlot Sm(int n) const;
    FmmuSlot Fmmu(int n) const;

    // 一条 PDO 映射项（主站写在 0x16xx/0x1Axx 里的 {index,subindex,bitlen}）
    struct MapEntry {
        std::uint16_t index = 0;
        std::uint8_t subindex = 0;
        std::size_t bytes = 0;
    };

    Config cfg_;
    std::vector<std::uint8_t> dpram_;  // 0x0000 起：寄存器区 + 进程数据区
    SiiImage sii_;
    std::uint64_t siiData_ = 0;        // 本次读命中的两个字（放进 EEPDAT）
    std::uint16_t stationAddr_ = 0;
    bool hasStationAddr_ = false;
    std::uint16_t alStatus_ = kAlInit;
    std::uint16_t alStatusCode_ = 0x0000;
    bool mailboxPending_ = false;  // 邮箱应答待取（SM1 status bit3）

    std::vector<std::uint8_t> rxImage_;
    std::vector<std::uint8_t> txImage_;
    std::vector<MapEntry> rxMap_;
    std::vector<MapEntry> txMap_;
    bool pdoDirty_ = true;
    struct ObjKey {
        std::uint16_t idx;
        std::uint8_t sub;
        bool operator<(const ObjKey& o) const {
            return idx != o.idx ? idx < o.idx : sub < o.sub;
        }
    };
    std::map<ObjKey, std::vector<std::uint8_t>> od_;

    std::uint64_t lastFrameTag_ = 0;
    CoeServer coe_{*this};  // 持久 CoE 服务实例，保持跨帧分段 SDO 传输状态
};

}  // namespace ecsim
}  // namespace ladderapp
