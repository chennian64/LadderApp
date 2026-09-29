#pragma once
// =============================================================================
// DeviceServer —— IEC 61131-3 runtime 的"设备服务"（上位机接入点）
//
// 监听一个 TCP 端口，按 LA1 协议（ladderapp/common/DeviceProtocol.hpp）把
// 上位机（编辑器"设备管理器"）的请求分发到 RuntimeEngine。语义对应
// IEC 61131-5 的服务划分：连接管理 / 程序控制与状态 / 数据访问 / 时间 /
// 网络与设备标识 / 参数与掉电保存 / 应用与资源 / 诊断日志。
//
// 纯 C++17 + Winsock（runtimecore 无 Qt），每连接一个线程（上位机连接数是个
// 位数，线程模型足够；所有 RuntimeEngine 入口本身线程安全）。
// =============================================================================
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "ladderapp/common/DeviceProtocol.hpp"

namespace ladderapp {
namespace rt {

class RuntimeEngine;
class ModbusServer;
class OpcUaServer;

// 与 CMakeLists.txt 的 project VERSION 保持一致（Hello 报文用）
inline constexpr const char* kRuntimeVersion = "0.1.0";

// ---------------------------------------------------------------------------
// 设备设置：设备管理器"PLC设置 / 系统设置"页读写的持久化参数，
// 存 runtime 工作目录 device_settings.json（掉电不丢，故名"掉电保存"）。
// ---------------------------------------------------------------------------
struct DeviceSettings {
    bool stopOnConfigError = false;  // 组态错误时停机
    bool stopOnSystemError = false;  // 系统错误时停机
    bool stopOnFlashError = false;   // Flash 错误时停机
    bool stopOnSdError = false;      // SD 卡错误时停机
    std::string powerFailSave = "RAM";    // 掉电保存位置：RAM / Flash / SD
    std::string timeZone = "UTC+08:00";   // 时区标识（配置项，非 OS 时区）

    nlohmann::json ToJson() const;
    static DeviceSettings FromJson(const nlohmann::json& j);

    static std::string DefaultPath();  // "device_settings.json"
    bool Load(const std::string& path, std::string* err = nullptr);
    bool Save(const std::string& path, std::string* err = nullptr) const;
};

// ---------------------------------------------------------------------------
class DeviceServer {
public:
    explicit DeviceServer(RuntimeEngine& engine);
    ~DeviceServer();
    DeviceServer(const DeviceServer&) = delete;
    DeviceServer& operator=(const DeviceServer&) = delete;

    // port=0 表示让系统分配空闲端口（测试用），实际端口以 Port() 为准。
    // 成功返回 true；失败（端口占用/Winsock 不可用）返回 false 并写 err。
    bool Start(std::uint16_t port, std::string& err);
    void Stop();  // 幂等：关监听 + 断全部客户端 + join 线程
    bool Running() const { return running_.load(std::memory_order_relaxed); }
    std::uint16_t Port() const { return port_; }

    // 互操作服务端（Modbus TCP / OPC UA）：GetMap 应答从这两处取实际端口、
    // 端点与节点清单，保证上位机拿到的地址/节点与真实服务端一致。
    // 未注册（对应服务未启动）时 GetMap 回 enabled=false，地址表按工程现算。
    // 指针只在本对象生存期内有效，由启动顺序保证（先起互操作服务，后起 LA1）。
    void SetInterop(const ModbusServer* modbus, const OpcUaServer* opcUa) {
        modbus_ = modbus;
        opcUa_ = opcUa;
    }

private:
    // 一条上位机连接：socket 关闭权在 Stop() 与 ClientLoop 间用 clientsMtx_
    // 转移，避免双关；finished 置位后由下一次 accept 回收（join + 擦除）。
    struct ClientConn {
        std::uintptr_t sock = static_cast<std::uintptr_t>(~0);
        std::string peer;    // 对端 "ip:port"（上位机）
        std::string localIp; // 本端 IP（GetMap 拼 OPC UA 端点用：上位机回连地址）
        std::thread thread;
        std::atomic<bool> finished{false};
    };

    void AcceptLoop();
    void ClientLoop(std::shared_ptr<ClientConn> conn);
    // 服务分发：构造应答 JSON（含 ok 字段）；未知/未启用服务 -> kUnsupported
    proto::json Dispatch(proto::Service svc, const proto::json& req,
                         const std::string& peer,
                         const std::string& localIp = {});

    // ---- 各服务实现 ----
    proto::json SvcHello(const proto::json& req, const std::string& peer);
    proto::json SvcGetState();
    proto::json SvcSetState(const proto::json& req);
    proto::json SvcGetVars(const proto::json& req);
    proto::json SvcSetVars(const proto::json& req);
    proto::json SvcForceVars(const proto::json& req);
    proto::json SvcReleaseForce(const proto::json& req);
    proto::json SvcGetForces();
    proto::json SvcGetTime();
    proto::json SvcSetTime(const proto::json& req);
    proto::json SvcGetNet();
    proto::json SvcSetNet(const proto::json& req);
    proto::json SvcIdentify(const std::string& peer);
    proto::json SvcGetSettings();
    proto::json SvcSetSettings(const proto::json& req);
    proto::json SvcGetApp();
    proto::json SvcGetLog(const proto::json& req);
    proto::json SvcGetMap(const std::string& peer, const std::string& localIp);  // Modbus 地址表 + OPC UA 节点表
    proto::json SvcGetMemory();   // 记忆区划分：各区用量 + 逐条分配清单

    proto::json StateBody();  // GetState/Hello 共用的状态块
    DeviceSettings SettingsSnapshot();

    RuntimeEngine& engine_;
    const ModbusServer* modbus_ = nullptr;  // 互操作服务端（未启用为 nullptr）
    const OpcUaServer* opcUa_ = nullptr;

    std::uintptr_t listenSock_ = static_cast<std::uintptr_t>(~0);
    std::uint16_t port_ = 0;
    std::atomic<bool> running_{false};
    std::thread acceptThread_;

    // 活动客户端（Stop 时逐个 closesocket 让线程退出）
    mutable std::mutex clientsMtx_;
    std::vector<std::shared_ptr<ClientConn>> conns_;

    std::mutex settingsMtx_;
    DeviceSettings settings_;

    std::chrono::steady_clock::time_point startedAt_{};
};

}  // namespace rt
}  // namespace ladderapp
