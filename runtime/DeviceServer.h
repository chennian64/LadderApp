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
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "ladderapp/common/AccessControl.hpp"
#include "ladderapp/common/DeviceProtocol.hpp"

namespace ladderapp {
namespace rt {

class RuntimeEngine;
class ModbusServer;
class OpcUaServer;

// 与 CMakeLists.txt 的 project VERSION 保持一致（Hello 报文用）
inline constexpr const char* kRuntimeVersion = "0.1.0";

// ---------------------------------------------------------------------------
// IP 白名单匹配（纯函数：不碰 socket，可被单测穷举）。
//   rule 形式："192.168.1.10"（精确）/ "192.168.1.0/24"（CIDR）/ "192.168.1.*"（前缀）
//   rules 为空 = 不限制；IPv6 只做全等（本协议不解析 v6 网段）。
// 放在头文件里是因为"网段算错"这类缺陷用集成测试很难覆盖（本机连本机永远是
// 127.0.0.1），而它一旦错就是"该拦的没拦"或"该放的拦了"。
// ---------------------------------------------------------------------------
bool IpAllowed(const std::string& ip, const std::vector<std::string>& rules);

// ---------------------------------------------------------------------------
// 设备设置：设备管理器"PLC设置 / 系统设置"页读写的持久化参数，
// 存 runtime 工作目录 device_settings.json（掉电不丢，故名"掉电保存"）。
// ---------------------------------------------------------------------------
struct DeviceSettings {
    // 下面四个"错误时停机"以前只是 UI 开关，运行时没有任何代码读它们 ——
    // 于是"系统错误时会停机"这个安全承诺是不成立的。现在由 DeviceServer 在
    // 装载设置后把它们接到 RuntimeEngine::SetStopOnError 上。
    bool stopOnConfigError = false;  // 组态错误时停机
    bool stopOnSystemError = false;  // 系统错误时停机
    bool stopOnFlashError = false;   // Flash 错误时停机（落盘失败）
    bool stopOnSdError = false;      // SD 卡错误时停机（落盘失败）
    // 掉电保存位置：RAM（不落盘）/ Flash / SD。后两者都落到启动目录，
    // 区别只在运维把 --boot-dir 挂到哪里（见 BootProject.h）。
    std::string powerFailSave = "RAM";
    std::string timeZone = "UTC+08:00";   // 时区标识（配置项，非 OS 时区）

    // ---- 日志落盘 ----
    // 默认关：落盘是"多留一份历史"，不该在没人要求的时候往磁盘上写东西。
    // 命名与轮转是**中性方案**（<prefix>.log 写满 → .log.1 → …，超出份数丢最旧），
    // 不是照抄 CODESYS 的 %占位符文件名模式 —— 那套要等实机取证 E3。
    bool logToFile = false;
    std::string logDir;                    // 空 = runtime 工作目录
    std::string logPrefix = "ladderapp";
    unsigned logMaxSizeKb = 1024;          // 单文件上限；0 = 不按大小轮转
    unsigned logMaxFiles = 5;              // 保留份数（含正在写的这一份）
    // 内存环形缓冲条数。对侧 `Logger.N.MaxEntries` 是可配的（E3 的 [CmpLog] 段），
    // 我方以前是编译期常量 500。上限 10000 是内存代价定的：一条 LogEntry 带 4 个
    // std::string，1 万条在嵌入式侧已经是能接受的上限。
    unsigned logMaxEntries = 500;

    // ---- 访问控制（此前完全没有：任何能连到端口的人都能换程序/改时钟/改网卡）----
    // 空串/空表 = 不限制（保持既有部署能连上，不搞强制升级）。一旦配了就生效：
    //   authToken  非空 = 除 Hello/Ping/Identify 外的服务都要求请求里带匹配令牌；
    //   writeToken 非空 = 写类服务（Download/SetState/SetVars/ForceVars/SetTime/
    //                     SetNet/SetSettings/AckDiag/ClearDiag/ResetWarn）要求它，
    //                    只读服务（GetVars/GetState/GetLog/GetDiag/…）仍只需 authToken。
    //   令牌只挡"能不能做"，不区分用户 —— 要审计到"谁做的"得再加会话与身份，
    //   本协议当前不做（YAGNI）。
    std::string authToken;
    std::string writeToken;
    // IP 白名单（"192.168.1.10" 或 "192.168.1.0/24"；空 = 不限制）
    std::vector<std::string> allowIps;

    // ---- 用户与组（身份）----
    // 空表 = 不做身份校验（既有部署照旧）。一旦有用户，除 Hello/Ping/Identify/
    // Login 外的服务都要求会话令牌，并按用户所在组的权限位校验。
    // 与上面两个共享令牌的关系：配了用户，令牌那套就退居二线（仍会校验 IP 白名单）；
    // 没配用户，就还是令牌那套语义。
    AccessConfig access;

    nlohmann::json ToJson() const;
    // 持久化落盘版本：包含 authToken / writeToken / access（仅写本机设置文件，不出设备）
    nlohmann::json ToPersistJson() const;
    static DeviceSettings FromJson(const nlohmann::json& j);
    // 只覆盖 JSON 里**出现过的**字段（以 this 为底）。SetSettings 用它，
    // 免得"只改时区"的请求把令牌/用户表一起清空 —— 这是原来 FromJson 从零开始
    // 造成的真实脚枪（发半份设置 = 顺手把门禁拆了）。
    // 注意：**不读 access** —— 用户表只能走 SetUsers，不能搭设置的车改。
    void OverlayFromJson(const nlohmann::json& j);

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

    // 设备设置文件的落盘位置（缺省 = 工作目录下的 device_settings.json）。
    // 必须能在 Start 之前改：测试要隔离到临时目录，否则会读到开发机上的真实
    // 配置（比如已配好的令牌），让"未配置时应当放行"的用例假失败。
    void SetSettingsPath(const std::string& path) { settingsPath_ = path; }
    const std::string& SettingsPath() const { return settingsPath_; }

    // OPC UA 会话鉴权映射（复用了设备「用户和组」表与 PBKDF2 校验）：
    // 返回 <0 拒绝、0 仅只读（Viewer）、1 可读写（Operator/Engineer/Admin 或未设防）。
    int AuthenticateOpcUa(const std::string& user, const std::string& pass,
                          bool anonymous) const;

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
    // ---- 在线调试：断点 / 单步（协议口径见 DeviceProtocol.hpp 的 0x0090-0x0092）----
    // 断点位置是 (seg,pc)：运行期的 IrOp 没有行字段，"行号↔Op"的映射只在上位机
    // 的编译期产物里，由上位机换算后送来（设备执行的就是这份 IR，段划分天然一致）。
    proto::json SvcSetBreakpoints(const proto::json& req);
    proto::json SvcDebugControl(const proto::json& req);
    proto::json SvcGetDebugStatus();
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
    // ---- 身份（用户与组）----
    proto::json SvcLogin(const proto::json& req, const std::string& peer);
    proto::json SvcLogout(const proto::json& req);
    proto::json SvcGetUsers();
    proto::json SvcSetUsers(const proto::json& req);
    proto::json SvcGetApp();
    // 任务监视快照（GetTaskStats）：每任务一行，含激活次数/耗时/周期抖动/超时次数
    proto::json SvcGetTaskStats();
    // Trace 采样记录：GetTrace 只读快照，SetTrace 配置/开始/停止/清空
    proto::json SvcGetTrace(const proto::json& req);
    proto::json SvcSetTrace(const proto::json& req);
    proto::json SvcGetLog(const proto::json& req);
    proto::json SvcGetMap(const std::string& peer, const std::string& localIp);  // Modbus 地址表 + OPC UA 节点表
    proto::json SvcGetMemory();   // 记忆区划分：各区用量 + 逐条分配清单
    proto::json SvcDownload(const proto::json& req);  // full 停机重装 / change 在线换入
    proto::json SvcGetSrc();   // 取回设备当前装载的工程源码（Download 的反向通道）
    proto::json SvcGetProg();  // 上载可运行程序文件（执行段 + 组态，无源码）
    proto::json SvcGetDiag(const proto::json& req);
    proto::json SvcAckDiag();
    proto::json SvcClearDiag();
    proto::json SvcResetWarn();
    proto::json SvcClearPersistent();
    // 报警：状态/历史快照 + 确认 + 事件触发（定义随工程装载，见 ProjectDoc::alarms）
    proto::json SvcGetAlarms(const proto::json& req);
    proto::json SvcAckAlarms(const proto::json& req);
    proto::json SvcRaiseAlarmEvent(const proto::json& req);

    proto::json StateBody();  // GetState/Hello 共用的状态块
    DeviceSettings SettingsSnapshot() const;
    // 把设置里的"UI 开关"接成运行时真行为：掉电保存 -> 启动工程落盘，
    // 错误停机 -> 诊断触发停机。两处都是以前"设了没用"的地方。
    void ApplySettingsToEngine();
    // 访问控制：未通过返回 false。peer 形如 "ip:port"。
    //   Read（write=false, admin=false）：要 authToken
    //   Write（write=true, admin=false） ：要 writeToken；没配 writeToken 时回落 authToken
    //   Admin（write=true, admin=true）  ：改设备设置，authToken 或 writeToken 任一即可。
    // 为什么 Admin 要单独一档：令牌本身住在设置里，若改设置也非要 writeToken，
    // 配好 writeToken 之后就再也改不动设置了（改设置要 writeToken、拿 writeToken
    // 要改设置）—— 设备被自己的鉴权锁死。
    //
    // 配了用户表之后（access.users 非空）这套令牌退居二线：改由会话令牌 + 组权限位
    // 判定。返回结构带上"为什么没过"，因为"请先登录"与"权限不足"是两种处置
    // （一个去登录、一个去换账号），只回一个 false 会把它们糊成同一句话。
    struct AuthDecision {
        bool ok = true;
        int code = 0;
        std::string message;
    };
    AuthDecision Authorize(const proto::json& req, const std::string& peer,
                           proto::Service svc, bool write, bool admin = false);
    // 服务 -> 需要的权限位（配了用户表时用；未知服务按 Manage 处理，宁可多拦）
    static unsigned RequiredMask(proto::Service svc, bool admin);

    // 会话表：token -> 身份。只在内存里，设备重启即失效（重启后要重新登录，
    // 这是"令牌不可持久化"的有意选择：落盘的口令已经够多了）。
    struct Session {
        std::string user;
        unsigned mask = 0;
        std::chrono::steady_clock::time_point lastActive{};
    };
    bool LookupSession(const std::string& token, Session& out) const;
    struct LoginThrottle {
        int fails = 0;
        std::chrono::steady_clock::time_point lockedUntil{};
    };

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

    mutable     std::mutex settingsMtx_;
    DeviceSettings settings_;
    std::uint64_t usersVersion_ = 1;  // 用户表乐观并发版本号（防多端后写静默覆盖）
    std::string settingsPath_ = DeviceSettings::DefaultPath();

    // 会话（登录后拿到的令牌 -> 身份）。与 settingsMtx_ 分开：登录不改设置，
    // 两者抢一把锁会让"改设置时有人在登录"互相等。
    mutable std::mutex sessionsMtx_;
    std::map<std::string, Session> sessions_;
    mutable std::mutex loginMtx_;
    std::map<std::string, LoginThrottle> loginFails_;

    std::chrono::steady_clock::time_point startedAt_{};
};

}  // namespace rt
}  // namespace ladderapp
