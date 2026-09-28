#pragma once
// runtime 模块：Modbus 驱动。
//   ModbusTcpMaster —— modbus_tcp_master：一问一答轮询（PollingMaster 骨架），
//                      读 04 输入寄存器 -> %I，写 10 保持寄存器 <- %Q；
//                      MBAP 组帧 + 事务号配对在本类内。
//   ModbusRtuMaster —— modbus_master：串口轮询，一条口上多从站顺序问，帧头
//                      addr+func+CRC16（多项式 0xA001，低位在前）。
//   ModbusRtuSlave  —— modbus_slave：串口从站（按应答请求帧），数据来自映像。
// 过程数据一律"寄存器+字"语义：映像按小端（Modbus 数据是大端字序），字节序
// 在编解码处显式转换，别处不猜。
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
#include "ModbusServer.h"
#include "NetSock.h"
#include "SerialPort.h"
#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {
namespace rt {

class RuntimeEngine;
class ModbusServer;

// 事务号生成（TCP 主站/适配器共用）：1..65535 滚动，避开 0
std::uint16_t NextMbapTxn();

// CRC16/Modbus（RTU 帧校验），返回含两字节小端 CRC 的尾部追加函数
std::uint16_t MbCrc16(const unsigned char* data, std::size_t n);
void AppendCrc(std::string& s);

// 大端 <-> 无符号小端互转（RTU/TCP 通用）
std::string Big2Native(const std::string& be, int bytes);
std::string Native2Big(const unsigned char* src, int n);

// ---- Modbus TCP 主站 ----
class ModbusTcpMaster final : public PollingMaster {
public:
    ModbusTcpMaster(const std::string& portId, RuntimeEngine& engine,
                    std::vector<ladderapp::ResolvedDevice> links);

    bool Exchange(const ladderapp::ResolvedDevice& link, NetDevChannels* chan,
                  netsock::TcpClient& sock, std::string& msg) override;
};

// ---- Modbus RTU 主站（串口，一线程顺序问）----
class ModbusRtuMaster final : public NetworkDriver {
public:
    ModbusRtuMaster(const std::string& portId, RuntimeEngine& engine,
                    std::vector<ladderapp::ResolvedDevice> links);

    bool Start(std::string& err) override;
    void Stop() override;
    bool Running() const override;
    std::string Status() const override;

    // 过程数据通道（与 links_ 同序）：NetworkManager::Setup 灌入后再 Start
    void SetChannels(std::vector<NetDevChannels*> chans) { chans_ = std::move(chans); }

    // 一次请求-应答（rs[3..]=回复数据；返回 false=失败）：独立出来让单测直接打
    bool Transact(const ladderapp::ResolvedDevice& link, const std::string& req,
                  std::string& rs, std::string& msg);

private:
    void Loop();
    bool Exchange(const ladderapp::ResolvedDevice& link, std::string& msg);

    std::vector<ladderapp::ResolvedDevice> links_;
    std::vector<NetDevChannels*> chans_;
    std::vector<long long> okCnt_, failCnt_;
    std::vector<std::string> lastErr_;
    std::vector<std::chrono::steady_clock::time_point> nextDue_;   // 每链路节拍
    HANDLE h_ = INVALID_HANDLE_VALUE;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

// ---- Modbus RTU 从站（串口应答方）----
// 语义：等一帧 -> 处理 -> 回一帧；帧错/超时不回（让对端主站超时）。
// 数据面：读 01/02/03/04、写 05/06/0F/10 打在端口绑定的映像段上
// （多从站在同一端口时按 unit 区分 —— 本控制器只当"一个从站多个单元号"，
// 与 ModbusServer 的单从站网关语义一致，不假装多设备）。
class ModbusRtuSlave final : public NetworkDriver {
public:
    ModbusRtuSlave(const std::string& portId, RuntimeEngine& engine,
                   const ladderapp::ResolvedDevice& link, NetDevChannels* chan);

    bool Start(std::string& err) override;
    void Stop() override;
    bool Running() const override;
    std::string Status() const override;

    // 处理一帧请求 PDU，返回应答帧（不含错误帧时含 CRC）；可单测
    std::string HandleFrame(const std::string& req, std::string& diag);

private:
    void Loop();

    ladderapp::ResolvedDevice link_;
    NetDevChannels* chan_;
    HANDLE h_ = INVALID_HANDLE_VALUE;
    std::atomic<bool> running_{false};
    std::thread thread_;
};

// ---- Modbus TCP 从站（网口）：直接复用 ModbusServer 的控制面与地址表 ----
// 单独一台服务：端口级"监听在哪"与"应答谁"都照旧，NetModbus 只负责按工程
// 多端口拉起多个实例（一个端口一个 ModbusServer，各自地址表共享 BuildModbusMap）。
class ModbusTcpSlave final : public NetworkDriver {
public:
    ModbusTcpSlave(const std::string& portId, RuntimeEngine& engine,
                   const ladderapp::ResolvedDevice& link);

    bool Start(std::string& err) override;
    void Stop() override;
    bool Running() const override;
    std::string Status() const override;

private:
    std::uint16_t port_ = 0;
    std::unique_ptr<ModbusServer> srv_;
};

}  // namespace rt
}  // namespace ladderapp
