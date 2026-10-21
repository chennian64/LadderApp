#pragma once
// runtime 模块：网络驱动框架。
//
// 一个驱动 = 某端口上的一个协议实例（CODESYS"设备"下的通信协议对应物），
// 自己起线程、自己管连接、自己记日志；过程数据经 NetDevChannels 与 %I/%Q
// 映像交换（见 NetIo.h），引擎把通道当成一路"从站"挂进映射板（见
// RuntimeEngine::ApplyIoConfig 的有效映射表合成）。
//
// 协议实现分工：
//   NetModbus：RTU 主/从 + TCP 主/从（Modbus TCP 从站直接复用 ModbusServer）
//   NetMelsec：三菱 MC 3E 二进制主站
//   NetEip   ：EtherNet/IP CIP scanner / adapter
//   NetRaw   ：串口自由协议（字节流直通映像）
// 共同底座在本文件：NetworkDriver（接口）、PollingMaster（一问一答轮询
// 主站的线程骨架）、NetworkManager（按工程 network 段起停驱动 + 诊断行）。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <winsock2.h>

#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "NetSock.h"
#include "SerialPort.h"
#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {
namespace rt {

class RuntimeEngine;

// ---- 过程数据通道：驱动侧写/读，扫描线程按位搬进映像 ----
// 每个设备一份（映像段 inCount/outCount 字节）。锁的理由：寄存器是按字整体
// 更新的，扫描线程按位读时不能读到半个字撕裂的值。
class NetDevChannels final : public ladderapp::IoChannelSource {
public:
    NetDevChannels(int inBytes, int outBytes);

    // IoChannelSource（%I/%Q 映像侧，扫描线程调用）
    bool ReadInputBit(std::size_t idx) const override;
    void WriteOutputBit(std::size_t idx, bool value) override;
    std::size_t InputBits() const override { return in_.size() * 8; }
    std::size_t OutputBits() const override { return out_.size() * 8; }

    // 驱动侧（协议线程调用）
    void WriteInBytes(int byteOff, const unsigned char* src, int n);
    void WriteInBytes(int byteOff, const std::string& src) {
        WriteInBytes(byteOff, reinterpret_cast<const unsigned char*>(src.data()),
                     static_cast<int>(src.size()));
    }
    void ReadOutBytes(int byteOff, int n, std::string& dst) const;
    std::size_t InputBytes() const { return in_.size(); }
    std::size_t OutputBytes() const { return out_.size(); }

private:
    mutable std::mutex mtx_;
    std::vector<unsigned char> in_;
    std::vector<unsigned char> out_;
};

// ---- 驱动接口 ----
class NetworkDriver {
public:
    NetworkDriver(std::string portId, std::string protocol, RuntimeEngine& engine);
    virtual ~NetworkDriver();
    NetworkDriver(const NetworkDriver&) = delete;
    NetworkDriver& operator=(const NetworkDriver&) = delete;

    // 启动（幂等）。返回 false = 起不来，err 说明原因；装载期逐驱动报错，
    // 一个驱动起不来不连坐其他驱动与运行时。
    virtual bool Start(std::string& err) = 0;
    virtual void Stop() = 0;              // 幂等
    virtual bool Running() const = 0;
    virtual std::string Status() const = 0;   // 一行诊断（连接数/统计/最近错误）

    const std::string& PortId() const { return portId_; }
    const std::string& Protocol() const { return protocol_; }

protected:
    // 走 RuntimeEngine::Log（环形缓冲 + stdout）：类别固定为通信，source 填协议名，
    // 上位机按类别收口时这些链路日志才分得出来是哪条总线在说话。
    void Log(const std::string& msg);

    RuntimeEngine& engine_;
    std::string portId_;
    std::string protocol_;
};

// ---- 主站轮询骨架：一线程遍历链路，每链路一持久 TCP 连接 ----
// 子类只实现一问一答（或多帧）的 Exchange；重连、轮询节拍、错误限频日志、
// 应答计数都在这里，四个主站驱动不重复写四遍。
class PollingMaster : public NetworkDriver {
public:
    PollingMaster(std::string portId, std::string protocol, RuntimeEngine& engine,
                  std::vector<ladderapp::ResolvedDevice> links);

    bool Start(std::string& err) override;
    void Stop() override;
    bool Running() const override;
    std::string Status() const override;

    // 对一条链路做一次数据交换（chan 是该链路的过程数据通道）。返回 false =
    // 该链路本次失败（连接会被关闭，下轮重连；msg 写原因）。
    virtual bool Exchange(const ladderapp::ResolvedDevice& link, NetDevChannels* chan,
                          netsock::TcpClient& sock, std::string& msg) = 0;

    // 该驱动持有的链路（通道按索引一一对应，NetIo 同序创建）
    const std::vector<ladderapp::ResolvedDevice>& Links() const { return links_; }

    // 过程数据通道（与 links_ 同序）：Setup 灌入后再 Start
    void SetChannels(std::vector<NetDevChannels*> chans) { chans_ = std::move(chans); }

protected:
    // 轮询线程主循环（Start 起的线程）；子类可 override 以支持串口等单一线程
    virtual void PollLoop();

    std::vector<ladderapp::ResolvedDevice> links_;
    std::vector<NetDevChannels*> chans_;    // 与 links_ 同序，由 NetworkManager 填
    std::vector<std::string> lastErr_;      // 每链路最近一次失败原因
    std::vector<std::string> lastLogged_;   // 已记过日志的原因（同原因不重复打）
    std::vector<long long> okCnt_, failCnt_;

private:
    void EnsureChannelPointers();

    std::atomic<bool> running_{false};
    std::thread thread_;
    mutable std::mutex mtx_;
};

// ---- 按工程组态起停驱动 ----
// 装载期 Setup 由 RuntimeEngine::LoadAndCompile 调用；只启动"核对了协议与
// 端口都合法"的链路，非法的给出 err（工程层已校验过，这里是双保险）。
class NetworkManager {
public:
    // 网络设备的"从站号"起始值：避开 EtherCAT 从站号（映射表里用）
    static constexpr int kSlaveBase = 1000;

    explicit NetworkManager(RuntimeEngine& engine);
    ~NetworkManager();

    // 装载期：替换为按 cfg 建的整套驱动（幂等；工程重载与首次装载同一入口）。
    // 返回的 err 收集所有起不来的驱动（不中止装载）。
    bool Setup(const ladderapp::NetworkConfig& cfg, std::string& err);
    void StopAll();

    // 引擎合成有效 I/O 映射表用：每个数据链接一条绑定（slaveKey = kSlaveBase+i）
    struct Binding {
        int slaveKey = 0;
        int inByte = 0, inCount = 0, outByte = 0, outCount = 0;
    };
    const std::vector<Binding>& Bindings() const { return bindings_; }
    // 网络设备通道（按绑定下标）
    ladderapp::IoChannelSource* Channel(int index) const;

    // 每个驱动一行状态（控制台 i / LA1 GetNet / 装载日志共用）
    std::string StatusLine() const;
    int ActiveDriverCount() const;
    bool AnyOnline() const;   // 至少一条主站链路在通信（诊断）

private:
    RuntimeEngine& engine_;
    std::vector<std::unique_ptr<NetworkDriver>> drivers_;
    std::vector<std::unique_ptr<NetDevChannels>> chans_;
    std::vector<Binding> bindings_;
    mutable std::mutex mtx_;
};

}  // namespace rt
}  // namespace ladderapp
