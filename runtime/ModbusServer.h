#pragma once
// runtime 模块：Modbus TCP 服务端（标准互操作接入点，runtime = 从站）
//
// 上位机（标准 Modbus 主站工具、SCADA、设备管理器"Modbus"页）按
// Modbus TCP/IP（MBAP + PDU）访问 runtime 数据；地址映射见 ModbusMap.h。
// 支持功能码：
//   0x01 读线圈 / 0x02 读离散输入 / 0x03 读保持寄存器 / 0x04 读输入寄存器
//   0x05 写单线圈 / 0x06 写单寄存器 / 0x0F 写多线圈 / 0x10 写多寄存器
// 异常码：01 非法功能 / 02 非法地址（含写只读区）/ 03 非法值 / 04 从站故障。
//
// 纯 C++17 + Winsock（runtimecore 无 Qt），每连接一个线程（与 DeviceServer
// 同一并发模型）；单元号按 kDefaultUnitId 响应，其余单元号也响应并回显
//（单从站网关语义，方便各类主站工具默认配置直连）。
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "ModbusMap.h"

namespace ladderapp {

struct ProjectDoc;   // ProjectDoc.hpp；这里只持有 shared_ptr

namespace rt {

class RuntimeEngine;

class ModbusServer {
public:
    static constexpr std::uint16_t kDefaultPort = 502;   // 行业惯例端口
    static constexpr std::uint8_t kUnitId = 1;           // 默认从站单元号
    static constexpr int kMaxPdu = 253;                  // 功能码 + 数据上限
    static constexpr int kMaxAdu = 260;                  // MBAP(7) + PDU(253)

    explicit ModbusServer(RuntimeEngine& engine);
    ~ModbusServer();
    ModbusServer(const ModbusServer&) = delete;
    ModbusServer& operator=(const ModbusServer&) = delete;

    // port=0 表示让系统分配空闲端口（测试用），实际端口以 Port() 为准。
    // 成功返回 true；失败（端口占用/Winsock 不可用）返回 false 并写 err。
    // 地址表在此刻按工程构建一次（工程装载后调用，之后只随工程重载变化）。
    bool Start(std::uint16_t port, std::string& err);
    void Stop();  // 幂等：关监听 + 断全部客户端 + join 线程
    bool Running() const { return running_.load(std::memory_order_relaxed); }
    std::uint16_t Port() const { return port_; }

    // 当前地址表（LA1 GetMap 复用同一份，保证上位机拿到的地址与服务端一致）。
    // map_ 会随工程换代在客户端线程里整份替换，引用外泄等于把 vector 交给
    // 另一个线程遍历 —— GetMap 走 MapSnapshot()，锁内拷贝一份。
    const ModbusMap& Map() const { return map_; }
    ModbusMap MapSnapshot() const;

private:
    struct Conn {
        std::uintptr_t sock = static_cast<std::uintptr_t>(~0);
        std::string peer;
        std::thread thread;
        std::atomic<bool> finished{false};
    };

    void AcceptLoop();
    void ClientLoop(std::shared_ptr<Conn> conn);

    // 处理一帧请求 PDU（func + data），返回应答 PDU；内部已含异常码封装
    std::string HandlePdu(const std::string& pdu);

    // 四类读：region 取 ModbusMap 对应区，out = PDU 数据段（不含功能码）；
    // 返回异常码（0 = 成功）
    int ReadBits(const std::vector<ModbusMapEntry>& region, int addr, int qty,
                 std::string& out);
    int ReadRegs(const std::vector<ModbusMapEntry>& region, int addr, int qty,
                 bool statusRegion, std::string& out);
    int WriteBits(int addr, int qty, const std::string& packed, int& echoedQty);
    int WriteRegs(int addr, int qty, const std::string& words, int& echoedQty);

    // 随 OnlineChange / LoadAndCompile 递增 loadGen_ 自动刷新地址映射表
    void RefreshMapIfStale();

    // 输入寄存器区状态块读数（state/loaded/cycleUs/programCount/uptimeSec）
    void FillStatusRegs(std::uint16_t out[kInputRegsStatusCount]);

    RuntimeEngine& engine_;
    mutable std::mutex mapMtx_;
    ModbusMap map_;
    // 与 map_ 同一次换代刷新的工程快照：写帧的符号权限（禁导/只读）从这里读，
    // 不再每帧 ProjectSnapshot()（那是整份 ProjectDoc 深拷贝，包含全部源码文本）。
    std::shared_ptr<const ProjectDoc> projectSnap_;
    std::uint64_t builtGen_ = 0;

    std::uintptr_t listenSock_ = static_cast<std::uintptr_t>(~0);
    std::uint16_t port_ = 0;
    std::atomic<bool> running_{false};
    std::thread acceptThread_;

    mutable std::mutex connsMtx_;
    std::vector<std::shared_ptr<Conn>> conns_;
};

}  // namespace rt
}  // namespace ladderapp
