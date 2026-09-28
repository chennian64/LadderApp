#pragma once
// runtime 模块：自由协议（free）串口驱动 —— 字节流直通映像，不猜协议。
// 现场"厂家自定义帧"的出路：装置发什么就往 %I 段里灌、%Q 段变了就往串口推，
// 字节序一律按线上到达顺序， interprets 交给 PLC 程序（CODESYS 里的
// COM_FREEPROTOCOL / raw 模式同一思路，别在这里发明编解码）。
// 推出口有变化检测：只在 %Q 段相对上次有变化时才写串口（工控现场不少装置
// 对重复包敏感：计数会加两次、流水号会跳）。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include <winsock2.h>

#include <atomic>
#include <cstdint>
#include <string>
#include <thread>
#include <vector>

#include "NetworkDriver.h"
#include "SerialPort.h"
#include "ladderapp/common/ProjectDoc.hpp"

namespace ladderapp {
namespace rt {

class RuntimeEngine;

class SerialFree final : public NetworkDriver {
public:
    SerialFree(const std::string& portId, RuntimeEngine& engine,
               const ladderapp::ResolvedDevice& link, NetDevChannels* chan);

    bool Start(std::string& err) override;
    void Stop() override;
    bool Running() const override;
    std::string Status() const override;

    // 一帧读入（供单测/手动 poke）：返回读到的字节数
    int PumpOnce(std::string& out, int timeoutMs);

    // %Q 段 -> 串口：返回是否写下字节（无变化时不写）
    bool PushOnce();

private:
    void Loop();

    ladderapp::ResolvedDevice link_;
    NetDevChannels* chan_;
    HANDLE h_ = INVALID_HANDLE_VALUE;
    std::atomic<bool> running_{false};
    std::thread thread_;
    std::vector<unsigned char> lastOut_;   // 上次写出去的内容（变化检测）
    long long rxBytes_ = 0;
    long long txBytes_ = 0;
};

}  // namespace rt
}  // namespace ladderapp
