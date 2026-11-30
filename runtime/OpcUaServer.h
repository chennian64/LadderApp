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
#include <functional>
#include <memory>
#include <mutex>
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

    // 鉴权回调（CODESYS 设备用户与组映射）：
    //   anonymous=true 表示客户端以 AnonymousIdentityToken 登录；
    //   返回值：<0 拒绝登录，0 仅允许只读（Viewer），1 允许读写（Operator/Engineer/Admin 或未设防）。
    // 未设置回调时保持默认匿名全放行（向后兼容既有测试）。
    using AuthCallback = std::function<int(const std::string& user,
                                           const std::string& pass,
                                           bool anonymous)>;
    void SetAuthenticator(AuthCallback cb);

    // port=0 表示自选一个空闲端口（测试用），实际端口以 Port() 为准。
    // 工程装载后调用：变量节点按 ExportVarTypes() 构建（未装载则只建状态节点）。
    // 失败（端口占用/栈初始化失败）返回 false 并写 err。
    bool Start(std::uint16_t port, std::string& err);
    void Stop();  // 幂等：停迭代线程 + 删服务器 + 释放节点上下文
    bool Running() const { return running_.load(std::memory_order_relaxed); }
    // 同端口重建（先停后起）：地址空间只在 Start 时建一次，工程重装后靠它刷新。
    // 端口沿用当前实际端口，避免客户端记下的端点 URL 失效。
    bool Restart(std::string& err);

    std::uint16_t Port() const;
    std::uint16_t NsIndex() const;                     // 本服务命名空间序号
    // 完整端点 URL（host 传上位机视角的地址，如 LA1 对端 IP；空则回环）
    std::string Endpoint(const std::string& host) const;

    // 节点清单（LA1 GetMap 下发给上位机）：与地址空间同一份数据构造，不会对不上。
    // kind: "var" 变量 / "status" 只读状态 / "object" **聚合符号的容器**
    //（结构体、数组；字段 children = 子节点数）。子变量带 "parent" 指回容器名，
    // 顶层符号没有这个键 —— 上位机据此建树，不用自己解析名字里的 '.' / '['。
    nlohmann::json NodesJson() const;

    // 地址空间是否落后于当前工程（装载代次变了）。符号配置的"选择性导出"改了
    // 导出集、或新增/删除了变量，都要重建才反映到 Vars 节点 —— 调用方（main 的
    // 主循环）据此调 Restart()。未运行恒为 false。
    bool AddressSpaceStale() const;

private:
    struct Impl;                       // 节点上下文集合（.cpp 定义）
    void RunThread();
    bool BuildAddressSpace(std::string& err);
    bool StartLocked(std::uint16_t port, std::string& err);
    void StopLocked();

    RuntimeEngine& engine_;
    std::unique_ptr<Impl> impl_;
    void* server_ = nullptr;            // UA_Server*（头文件不暴露 open62541）
    std::uint16_t port_ = 0;
    std::uint16_t nsIdx_ = 0;
    std::uint64_t builtGen_ = 0;        // 建地址空间时的工程代次
    std::atomic<bool> running_{false};
    std::thread thread_;
    // 生命周期与节点清单互斥：GetMap（设备服务连接线程）会在服务重启（主线程）
    // 期间读端口与节点表，不加锁就是"清 ctxs 的同时在遍历 ctxs"。
    mutable std::mutex mtx_;
};

}  // namespace rt
}  // namespace ladderapp
