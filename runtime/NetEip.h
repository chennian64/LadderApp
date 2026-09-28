#pragma once
// runtime 模块：EtherNet/IP（CIP）驱动。
//   EipScanner —— enip_scanner：站点主动周期访问远端（CIP over TCP + 会话注册
//               + 未连接显式报文）。会话注册/组帧/应答校验在本类，连接、轮询
//               节拍、错误限频、统计都复用 PollingMaster 骨架（每链路一条持久
//               连接，一次失败下轮重连）。
//   EipAdapter —— enip_adapter：本控制器作为 EtherNet/IP 目标设备监听 TCP
//               （默认 44818），每连接一个线程，应答 ListIdentity /
//               RegisterSession / UnregisterSession / SendRRData；CIP 对象
//               最小集 = Identity(0x01) + Assembly(0x04)。
//
// 主要取舍（理由详见 NetEip.cpp 内注释）：
//   1. 只做显式报文（Get/Set_Attribute_Single 读写汇编实例），不实现 Class 1
//      隐式 I/O 连接——那需要 UDP 隐含连接 + 序列号 + 超时管理，工程量翻倍，
//      而"显式 Get/Set 汇编"已被多数组态工具（RSLinx/KEPware/CODESYS）与
//      PLC 的 EIP 堆栈接受。
//   2. 汇编实例按字节流通读：inCount/outCount 直接当字节数用，不按字折算
//      （Modbus 按字是 Modbus 的语义，不是 CIP 的）。
//   3. 多字节字段一律网络字节序（EIP 大端），与映像的小端无关，别混。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <winsock2.h>

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <type_traits>
#include <vector>

#include "NetworkDriver.h"
#include "NetSock.h"
#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {
namespace rt {

class RuntimeEngine;
class EipSockListener;   // 兜底监听（定义在 NetEip.cpp，见那里的说明）

// 监听实现选择：netsock::TcpListener 能默认构造就用真件，否则落到同接口的
// EipSockListener —— NetSock.h 目前只声明了"删拷贝构造"、漏了默认构造（同样
// 的问题让 NetworkDriver.cpp 的 std::vector<netsock::TcpClient> 也编不过），
// 而本驱动不许改别的文件。等 NetSock.h 补上默认构造，这里自动切回真件，
// EipAdapter 其余代码一行不用动。
using EipListener =
    std::conditional_t<std::is_default_constructible<netsock::TcpListener>::value,
                       netsock::TcpListener, EipSockListener>;

// ---- EtherNet/IP 封装（encapsulation）层常量（CIP Networks Library 卷2 第2章）----
// 24 字节封装头：命令(2) + 长度(2) + 会话句柄(4) + 状态(4) + 上下文(8) + 选项(4)
constexpr std::size_t kEipEncapHeaderLen = 24;
constexpr std::uint16_t kEipCmdListIdentity = 0x0004;          // ListIdentity
constexpr std::uint16_t kEipCmdRegisterSession = 0x0065;       // 注册会话
constexpr std::uint16_t kEipCmdUnregisterSession = 0x0066;     // 注销会话
constexpr std::uint16_t kEipCmdSendRrData = 0x006F;            // 未连接显式报文
constexpr std::uint16_t kEipPort = 44818;                      // 标准 EIP 端口
constexpr std::uint16_t kEipDefaultAssembly = 100;             // 未组态 aux 时的汇编实例号

// ---- CIP 常量（共用的最小集，其余按需再加）----
constexpr std::uint16_t kCipClassIdentity = 0x01;     // 标识对象
constexpr std::uint16_t kCipClassAssembly = 0x04;     // 汇编对象（过程数据）
constexpr std::uint8_t kCipSvcSetAttrSingle = 0x10;   // Set_Attribute_Single
constexpr std::uint8_t kCipSvcGetAttrSingle = 0x52;   // Get_Attribute_Single
constexpr std::uint16_t kCipAttrAssemblyData = 0x03;  // 汇编对象的"数据"属性
constexpr std::uint8_t kCipStatusOk = 0x00;                  // 成功
constexpr std::uint8_t kCipStatusConnFailure = 0x01;         // 连接失败
constexpr std::uint8_t kCipStatusServiceNotSupported = 0x08; // 服务不支持
constexpr std::uint8_t kCipStatusObjectMissing = 0x09;       // 对象/实例不存在

// ---- 可单测的纯函数（不碰 socket，协议语义都在这里）----
// 24 字节封装头。sender context 8 字节按索引生成（见实现注释）。
std::string EipEncapHeader(std::uint16_t cmd, std::uint16_t bodyLen,
                           std::uint32_t sessionHandle, std::uint8_t contextIndex);

// 解一整帧（头 + 数据段）。校验长度字段与实收字节数一致，否则 false + err。
bool EipParseEncap(const std::string& frame, std::uint16_t& cmd,
                   std::uint32_t& sessionHandle, std::string& body, std::string& err);

// 封装 SendRRData(0x006F) + 一个未连接显式 CIP 请求的最小组装。
// service 与 path 都由调用方给定（path 可用 EipAssemblyPath 拼属性段）。
std::string EipRrDataRequest(std::uint32_t sessionHandle, std::uint8_t service,
                             const std::string& path, const std::string& data,
                             std::uint8_t contextIndex);

// 汇编实例的逻辑段路径（类段 + 实例段；属性段由调用方补 kCipAttrAssemblyData）。
// 值 >0xFF 时自动用 16 位逻辑段，别让实例号被截断。
std::string EipAssemblyPath(std::uint16_t cls, std::uint16_t instance);

// ---- EtherNet/IP 主站（scanner）----
class EipScanner final : public PollingMaster {
public:
    EipScanner(const std::string& portId, RuntimeEngine& engine,
               std::vector<ladderapp::ResolvedDevice> links);

    // 过程数据通道（与 links_ 同序）：NetworkManager 装载期灌入
    void SetChannels(std::vector<NetDevChannels*> chans);

    bool Exchange(const ladderapp::ResolvedDevice& link, NetDevChannels* chan,
                  netsock::TcpClient& sock, std::string& msg) override;

private:
    // 注册会话，成功时写回对端分配的句柄（0x0000 = 尚未注册）
    bool RegisterSession(netsock::TcpClient& sock, const ladderapp::ResolvedDevice& link,
                         std::uint32_t& handle, std::string& msg);

    std::vector<std::uint32_t> sessionHandles_;   // 与 links_ 同序；0 = 尚未注册
};

// ---- EtherNet/IP 适配器（adapter，本控制器当目标设备）----
class EipAdapter final : public NetworkDriver {
public:
    EipAdapter(const std::string& portId, RuntimeEngine& engine,
               const ladderapp::ResolvedDevice& link, NetDevChannels* chan);
    // 定义放在 .cpp：兜底监听（EipSockListener）在那里才是完整类型
    ~EipAdapter() override;

    bool Start(std::string& err) override;
    void Stop() override;
    bool Running() const override;
    std::string Status() const override;

private:
    // 每连接一个线程：读帧 -> 应答，直到超时/对端关闭
    void OnConn(std::uintptr_t sock, const std::string& peer);
    // 处理一帧（头 + 数据段）。reply 空 = 不应答（该连接结束）；返回 false = 收连接
    bool OnFrame(const std::string& head, const std::string& body,
                 std::vector<std::uint32_t>& connSessions, std::string& reply,
                 std::string& diag);
    std::string HandleCip(const std::string& pdu, std::string& diag);
    // 汇编数据 <-> 过程映像
    std::string AssemblyIn() const;
    void StoreAssemblyOut(const std::string& data);
    // 会话表
    std::uint32_t AllocSession();      // 0 = 会话表已满
    bool SessionRegistered(std::uint32_t h) const;
    void DropSession(std::uint32_t h);
    void DropAllSessions(const std::vector<std::uint32_t>& mine);   // 连接退出时回收
    int SessionCount() const;

    std::uint16_t Port() const {
        return link_.tcpPort > 0 ? static_cast<std::uint16_t>(link_.tcpPort)
                                 : kEipPort;
    }

    ladderapp::ResolvedDevice link_;
    NetDevChannels* chan_;
    mutable std::mutex sessMtx_;
    std::vector<std::uint32_t> sessions_;   // 已注册的会话句柄（跨连接共享）
    std::uint32_t nextSession_ = 1;         // 单调分配，避开 0
    std::atomic<long long> framesOk_{0}, framesBad_{0};
    // 最后声明：析构最先做 -> 先 join 连接线程，再动上面的 link_/chan_/会话表。
    // 用指针是因为监听件禁拷贝且无默认构造（与 ModbusTcpSlave 持 ModbusServer
    // 同一手法）；类型 EipListener 编译期二选一，见文件头说明
    std::unique_ptr<EipListener> listener_;
};

}  // namespace rt
}  // namespace ladderapp
