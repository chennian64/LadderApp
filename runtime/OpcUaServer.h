#pragma once
// runtime 模块：OPC UA 服务器（IEC 62541，open62541 栈，runtime = 服务器端）
//
// 上位机（UaExpert / Kepware / 各类 OPC UA 客户端、设备管理器"OPC UA"页）作
// 客户端连接本服务，浏览 "Objects -> LadderRuntime" 下的变量节点读写 runtime
// 数据。与 Modbus 侧同一套数据源：变量节点读写直接落到 RuntimeEngine 的
// 变量表，另加一组只读状态节点（运行状态/装载标志/扫描周期/运行时长）。
//
// 线程模型：服务端在独立线程里 run_startup -> run_iterate 循环 -> run_shutdown；
// 数据源回调在该线程触发，RuntimeEngine 的变量表入口本身线程安全。
//
// 地址空间（命名空间 ns = <由 open62541 分配，以 NsIndex() 为准>）：
//   对象   ns=<n>;s=LadderRuntime              根对象（挂在 Objects 之下）
//   变量   ns=<n>;s=var.<变量名>               工程已声明变量（BOOL/整型/实型/字符串）
//   状态   ns=<n>;s=st.<键>                    只读状态项（见 .cpp 的状态表）
//
// 安全策略：只提供 SecurityPolicy#None（本仓库的合并版不含加密源码，
// UA_ENABLE_ENCRYPTION_MBEDTLS 已关闭），明文访问；仅建议在受控网络内开放。
#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <thread>

#include <nlohmann/json.hpp>

namespace ladderapp {
namespace rt {

class RuntimeEngine;

class OpcUaServer {
public:
    static constexpr std::uint16_t kDefaultPort = 4840;        // OPC UA 惯例端口
    static constexpr const char* kNamespaceUri = "urn:ladderapp:runtime";

    explicit OpcUaServer(RuntimeEngine& engine);
    ~OpcUaServer();
    OpcUaServer(const OpcUaServer&) = delete;
    OpcUaServer& operator=(const OpcUaServer&) = delete;

    // port=0 表示自选一个空闲端口（测试用），实际端口以 Port() 为准。
    // 工程装载后调用：变量节点按 VarTypes() 构建（未装载则只建状态节点）。
    // 失败（端口占用/栈初始化失败）返回 false 并写 err。
    bool Start(std::uint16_t port, std::string& err);
    void Stop();  // 幂等：停迭代线程 + 删服务器 + 释放节点上下文
    bool Running() const { return running_.load(std::memory_order_relaxed); }

    std::uint16_t Port() const { return port_; }
    std::uint16_t NsIndex() const { return nsIdx_; }   // 本服务命名空间序号
    // 完整端点 URL（host 传上位机视角的地址，如 LA1 对端 IP；空则回环）
    std::string Endpoint(const std::string& host) const;

    // 节点清单（LA1 GetMap 下发给上位机）：与地址空间同一份数据构造，不会对不上
    nlohmann::json NodesJson() const;

private:
    struct Impl;                       // 节点上下文集合（.cpp 定义）
    void RunThread();
    bool BuildAddressSpace(std::string& err);

    RuntimeEngine& engine_;
    std::unique_ptr<Impl> impl_;
    void* server_ = nullptr;            // UA_Server*（头文件不暴露 open62541）
    std::uint16_t port_ = 0;
    std::uint16_t nsIdx_ = 0;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

}  // namespace rt
}  // namespace ladderapp
