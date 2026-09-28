#pragma once
// common 模块：I/O 板抽象（把解释器的 %I/%Q 字节映像接到"对面"）。
//
// 为什么放在 common：解释器（irvm）要在扫描周期头尾搬运映像，运行期宿主（runtime）
// 与编辑器仿真（editor）都要提供"对面"是谁，三者都只依赖 common，不该反向依赖。
//
// 编址约定：**直线字节映射** —— 映像的第 0 字节对应通道 0，依次类推。
// 真实项目里一个 %I 字节可能来自某个模块的第 3 通道，那是**通道表**（硬件组态）
// 的事，本接口不猜、不在这里发明；VirtualIoBoard 按 1:1 直线映射把整条通路
// （程序 → 映像 → 板 → 回读）先跑成可断言的闭环，物理 EtherCAT 适配同样按这条约定
// 接在 bridge 的位序号上（third_party 的 GetIO(slave, idx) 已经是 idx/8、idx%8 的
// 字节+位形态），将来加通道表时只改适配层，不动解释器与程序语义。
#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

namespace ladderapp {

// 一条字节段映射：映像里连续的 count 个字节 ↔ 某从站 IO 流里从 slaveByte 起的同样长度。
// 用字节而不是位：`%IB3`/`%QB0` 这类字节访问很常见，按位写表会长三倍且更容易错；
// 位形态由"位号 = 字节*8 + 位"的既有约定推出，不单独配。
struct IoMapEntry {
    bool input = true;   // true = %I（读入映像），false = %Q（写出到板）
    int slave = 0;       // 从站位置（虚拟通道只有一个"从站 0"）
    int slaveByte = 0;   // 该从站 IO 流的起始字节
    int imageByte = 0;   // 映像的起始字节
    int count = 1;       // 连续字节数
};

class IoBoard {
public:
    virtual ~IoBoard() = default;
    // 输入：把板上最多 n 个输入字节拷进 dst，返回实际拷贝字节数（不足 dst 的其余部分
    // 由调用侧置 0 —— 没接的通道读作低电平，而不是保留上一次的脏值）。
    virtual size_t ReadInputs(unsigned char* dst, size_t n) const = 0;
    // 输出：把 src 的 n 个字节写到板上；超出板容量的字节丢弃（不扩容：程序不能把
    // 不存在的通道"写出来"）。
    virtual void WriteOutputs(const unsigned char* src, size_t n) = 0;
    virtual size_t InputBytes() const = 0;
    virtual size_t OutputBytes() const = 0;
    virtual const char* Name() const = 0;
};

// 一路从站的数字量通道：位线性编址（idx = 字节*8 + 位，LSB 在前）。
// 这是"现场那一侧"的最小抽象 —— EtherCAT 桥的 GetIO/SetIO(slave, idx) 正好是这个形状，
// 虚拟通道就是一对内存位数组；两者对上层（映射板）完全同形，所以配好的映射表
// 在无硬件环境也能原样验证。
class IoChannelSource {
public:
    virtual ~IoChannelSource() = default;
    virtual bool ReadInputBit(size_t idx) const = 0;
    virtual void WriteOutputBit(size_t idx, bool value) = 0;
    virtual size_t InputBits() const = 0;
    virtual size_t OutputBits() const = 0;
};

// 虚拟通道：无硬件时的"对面"。面板/上位机/测试直接预置输入位、回读输出位。
// 与真通道的差别写死在这里：没有扫描延迟、没有断线与故障注入 —— 时序类问题
// 必须用真板或专门的注入通道验，不能拿它当"已经验过现场行为"。
class VirtualChannels final : public IoChannelSource {
public:
    explicit VirtualChannels(size_t inBits = 128, size_t outBits = 128);

    bool ReadInputBit(size_t idx) const override;
    void WriteOutputBit(size_t idx, bool value) override;
    size_t InputBits() const override { return in_.size(); }
    size_t OutputBits() const override { return out_.size(); }

    // 面板侧（模拟传感器信号 / 回读真实输出）
    void SetInputBit(size_t idx, bool on);
    bool ToggleInputBit(size_t idx);
    bool OutputBit(size_t idx) const;
    void ClearOutputs();

private:
    std::vector<bool> in_;
    std::vector<bool> out_;
};

// 按映射表把过程映像路由到各从站通道的板。三类行为都在这一个实现里：
//   表为空         → 直线 1:1（映像第 n 字节 ↔ 被路由到的那一路的第 n 字节）
//   表覆盖到的字节 → 按表搬运
//   表未覆盖的字节 → 输入读作 0、输出丢弃（不猜默认从站：猜错会把输出打到别的设备）
class MappedIoBoard final : public IoBoard {
public:
    using Resolver = std::function<IoChannelSource*(int slave)>;

    MappedIoBoard(std::vector<IoMapEntry> map, Resolver resolve,
                  size_t inBytes, size_t outBytes);

    size_t ReadInputs(unsigned char* dst, size_t n) const override;
    void WriteOutputs(const unsigned char* src, size_t n) override;
    size_t InputBytes() const override { return inBytes_; }
    size_t OutputBytes() const override { return outBytes_; }
    const char* Name() const override { return "mapped"; }

private:
    std::vector<IoMapEntry> map_;
    Resolver resolve_;
    size_t inBytes_;
    size_t outBytes_;
};

// 虚拟板：内存位数组，1:1 直通（等价于 MappedIoBoard 用空表 + 单路虚拟通道）。
// 保留它是为了让"无硬件、也不需要通道表"的最简用法与监视面板的按位读写有现成出口。
class VirtualIoBoard final : public IoBoard {
public:
    explicit VirtualIoBoard(size_t inBytes = 16, size_t outBytes = 16);

    size_t ReadInputs(unsigned char* dst, size_t n) const override;
    void WriteOutputs(const unsigned char* src, size_t n) override;
    size_t InputBytes() const override { return in_.size(); }
    size_t OutputBytes() const override { return out_.size(); }
    const char* Name() const override { return "virtual"; }

    // 面板/测试侧
    void SetInputBit(size_t bit, bool on);
    bool ToggleInputBit(size_t bit);
    void SetInputByte(size_t byte, unsigned char v);
    bool OutputBit(size_t bit) const;
    unsigned char OutputByte(size_t byte) const;
    void ClearOutputs();

private:
    std::vector<unsigned char> in_;
    std::vector<unsigned char> out_;
};

} // namespace ladderapp
