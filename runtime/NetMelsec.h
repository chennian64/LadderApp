#pragma once
// runtime 模块：三菱 Melsec MC 协议 3E 帧（二进制）主站驱动。
//   MelsecMcMaster —— melsec_master：一问一答轮询（重连/节拍/错误限频日志都
//                      在 PollingMaster），批读 0x0401 远端 D 区 -> %I，
//                      批写 0x1401 远端 D 区 <- %Q。
// 3E 二进制帧的多字节字段一律小端，D 区字数据线上就是小端字流，与映像的小端
// 约定天然一致 —— 读/写路径上不做任何字节序转换（Modbus 那边相反，要
// Big2Native/Native2Big；别处也不要"顺手"再转一次，转两次等于没转还错位）。
// 只支持字设备（D 数据寄存器）批读/批写：位设备（X/Y/M）现场一般另接 Modbus
// 或用 M 继电器拼装，本驱动不假装支持，半个实现比没有更危险。
// 无会话状态：3E 二进制不需要登记/握手，连上就能问；一次 Exchange 只做一问
// 一答，收齐应答前绝不发下一帧（对端按序应答，乱序发会串帧到别的链路）。
//
// 下面的 Mc3e* 是纯函数（不碰 socket 也不碰通道）：组帧/解帧的错误路径用单测
// 直接打，现场怀疑帧不通时也能脱离 PLC 独立复现，不用拉一台真机回来。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <winsock2.h>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "NetworkDriver.h"
#include "NetSock.h"
#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {
namespace rt {

class RuntimeEngine;

// ---- 3E 帧"访问目标"四段的通行默认 ----
// 理由：上位（本机）不经中继/远程 I/O、直接访问目标 CPU 时的通用口径，与
// GX Works3 的"直接连接 PLC"默认参数、以及常见开源实现（pymcprotocol 等）
// 一致；跨网络、多 CPU 的现场才需要改网络号或模块 I/O 号。
constexpr std::uint8_t  kMcNetworkNo    = 0x00;    // 网络号：本地上位不指定网络
constexpr std::uint8_t  kMcPcNo         = 0xFF;    // PC 号：0xFF = 不指定 PC
constexpr std::uint16_t kMcModuleIo     = 0x03FF;  // 模块 I/O 号：本站控制 CPU
constexpr std::uint8_t  kMcStationNo    = 0x00;    // 站号：0 = 本站
// 监视定时器默认值。三菱规格按 250ms 一档递增（0x0010 = 4s），它是"设备侧
// 看门狗"的上限；真正的收发超时是 ResolvedDevice::timeoutMs，谁先到谁算。
constexpr std::uint16_t kMcMonitorTimer = 0x0010;
// Mc3eParseReply 的"帧解不开"伪结束码（不是设备返回的结束代码）：调用方看见
// 非 0 都要读 err，别把这个值当业务结束码往上报。
constexpr std::uint16_t kMcBadFrame = 0xFFFF;
// 一次批读/批写的字点数上限。协议本身按 CPU 型号分档（FX5U 512 点、Q/iQ-R
// 960 点），这里取公共安全下限：超了直接报错让工程层拆链路，比让设备回个
// 结束代码、再去猜哪里错了友好。
constexpr int kMcMaxPoints = 512;

// ---- 纯函数：3E 帧组/解（单测直接打，不含 socket/通道依赖） ----

// 组一帧"批读 word 设备"请求（含 subheader 0x0050，返回值即可整帧发送）。
// head：请求目标模块 I/O 号（head I/O No.），一般传 kMcModuleIo（本站控制
//       CPU），多 CPU/远程模块现场才要换成具体 I/O 号；
// monitorTimer：监视定时器，一般传 kMcMonitorTimer；
// addr：D 区起始地址（十进制，0..0xFFFFFF）；
// words：点数（1..kMcMaxPoints）。
// 返回空串 = 参数非法（地址/点数越界），调用方按失败处理。
std::string Mc3eBuildRead(std::uint16_t head, std::uint16_t monitorTimer, int addr,
                          int words);

// 组一帧"批写 word 设备"请求（命令 0x1401 / 子命令 0x0000）。
// wordsLittleEndian：words*2 字节小端字流（映像 %Q 段原样；奇数尾字节忽略）。
// 其余参数与 Mc3eBuildRead 同；返回空串 = 参数非法。
std::string Mc3eBuildWrite(std::uint16_t head, std::uint16_t monitorTimer, int addr,
                           const std::string& wordsLittleEndian);

// 解一帧完整应答（从 subheader 起的整帧）。返回 0 = 成功，data = 应答数据区
// （读命令为 words*2 字节小端字流；写命令为空串）；非 0 = 结束代码，err 是
// 可读原因（帧本身不合法时返回 kMcBadFrame，此时 err 之外没有别的可信信息）。
std::uint16_t Mc3eParseReply(const std::string& reply, std::string& data,
                             std::string& err);

// ---- 主站 ----
class MelsecMcMaster final : public PollingMaster {
public:
    MelsecMcMaster(const std::string& portId, RuntimeEngine& engine,
                   std::vector<ladderapp::ResolvedDevice> links);

    bool Exchange(const ladderapp::ResolvedDevice& link, NetDevChannels* chan,
                  netsock::TcpClient& sock, std::string& msg) override;

    // 与 links_ 同序，Start 前由管理器灌入；数量与 links_ 不一致时按 links_
    // 对齐（多的截断、少的补空：补空的链路当作没绑过程数据，读跳过/写零值）
    void SetChannels(std::vector<NetDevChannels*> chans);
};

}  // namespace rt
}  // namespace ladderapp
