// ethercatSim 入口：在一块真实网卡上扮演一条 EtherCAT 段（虚拟马达 + 虚拟 IO）。
//
// 典型用法（两块网卡 + 一根网线直连，或两台机器各一块）：
//   ethercatSim --list                      # 看本机有哪些网卡
//   ethercatSim --adapter "\\Device\\NPF_{...}" --topology my.topo
//   ladderRuntime --project 工程.ldproj --adapter <另一块网卡>
//
// 面板按键（和 ladderRuntime 一致的那套手感）：
//   0-9 翻转第一个 IO 端子的第 n 路输入 / p 打印现场 / f 给第一台马达注入故障
//   c 清除故障 / q 退出
#ifndef _WINSOCKAPI_
#define _WINSOCKAPI_
#endif
#include <windows.h>

#include <conio.h>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "ladderapp/ethercatsim/PcapTransport.hpp"
#include "ladderapp/ethercatsim/SimRing.hpp"
#include "ladderapp/ethercatsim/Topology.hpp"
#include "ladderapp/ethercatsim/VirtualDrive.hpp"
#include "ladderapp/ethercatsim/VirtualIo.hpp"

namespace {

using namespace ladderapp::ecsim;

void PrintUsage() {
    std::printf(
        "ethercatSim - EtherCAT 虚拟从站（虚拟伺服 + 虚拟 IO 端子）\n"
        "用法:\n"
        "  ethercatSim [--adapter <网卡>] [--topology <文件>] [--list] [--no-panel]\n"
        "  --adapter  : 模拟器独占的网卡（主站要用**另一块**网卡，两块之间网线直连）\n"
        "  --topology : 拓扑文件；不指定则用内建缺省（1 台伺服 + 1 个 16DI/16DO）\n"
        "  --list     : 只列出网卡并退出\n"
        "  --no-panel : 不开交互面板（纯转发，配合外部脚本/自动化测试）\n"
        "面板: 0-9=翻转第一个 IO 的第 n 路输入  p=状态  f=注入故障  c=清故障  q=退出\n");
}

const char* AlStateText(std::uint16_t s) {
    switch (s & 0x0F) {
        case 0x01: return "INIT";
        case 0x02: return "PRE-OP";
        case 0x04: return "SAFE-OP";
        case 0x08: return "OP";
        default: return "?";
    }
}

void PrintStatus(SimRing& ring) {
    std::printf("---- 现场（帧 %llu / 数据报 %llu）----\n",
                static_cast<unsigned long long>(ring.Frames()),
                static_cast<unsigned long long>(ring.Datagrams()));
    for (std::size_t i = 0; i < ring.SlaveCount(); ++i) {
        auto* s = ring.At(i);
        if (s == nullptr) continue;
        std::printf("[%zu] %s  station=0x%04X AL=%s\n", i, s->Name().c_str(),
                    s->StationAddress(), AlStateText(s->AlStatus()));
        if (auto* d = dynamic_cast<VirtualDrive*>(s)) {
            std::printf("     伺服 mode=%u status=0x%04X ctrl=0x%04X pos=%d vel=%d err=0x%04X\n",
                        static_cast<unsigned>(d->Mode()),
                        static_cast<unsigned>(d->StatusWord()),
                        static_cast<unsigned>(d->ControlWord()), d->Position(),
                        d->Velocity(), static_cast<unsigned>(d->ErrorCode()));
        } else if (auto* io = dynamic_cast<VirtualIo*>(s)) {
            std::printf("     IO %zu 入 / %zu 出：", io->InputCount(), io->OutputCount());
            for (std::size_t w = 0; w < io->InputWords().size(); ++w)
                std::printf(" DI%zu=0x%04X", w, static_cast<unsigned>(io->InputWords()[w]));
            for (std::size_t w = 0; w < io->OutputWords().size(); ++w)
                std::printf(" DO%zu=0x%04X", w, static_cast<unsigned>(io->OutputWords()[w]));
            std::printf("\n");
        }
    }
}

bool ReadFileText(const std::string& path, std::string& out, std::string& err) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        err = "读不到拓扑文件: " + path;
        return false;
    }
    std::ostringstream ss;
    ss << f.rdbuf();
    out = ss.str();
    return true;
}

int PickAdapter(PcapTransport& tp, std::string& adapter, std::string& err) {
    std::vector<PcapAdapter> adapters;
    if (!tp.ListAdapters(adapters, err)) return 1;
    if (adapters.empty()) {
        std::printf("未发现网卡，请确认已安装 Npcap。\n");
        return 1;
    }
    std::printf("可用网卡:\n");
    for (std::size_t i = 0; i < adapters.size(); ++i) {
        std::printf("  [%zu] %s\n", i, adapters[i].name.c_str());
        if (!adapters[i].description.empty())
            std::printf("      %s\n", adapters[i].description.c_str());
    }
    std::printf("输入序号选择网卡: ");
    std::fflush(stdout);
    char line[512] = {0};
    if (!std::fgets(line, sizeof line, stdin)) return 1;
    const int idx = std::atoi(line);
    if (idx < 0 || idx >= static_cast<int>(adapters.size())) {
        std::printf("无效序号: %d\n", idx);
        return 1;
    }
    adapter = adapters[idx].name;
    return 0;
}

}  // namespace

int main(int argc, char* argv[]) {
    std::string adapter, topologyPath;
    bool listOnly = false, noPanel = false;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        auto next = [&](std::string& out) -> bool {
            if (i + 1 < argc) { out = argv[++i]; return true; }
            return false;
        };
        if (a == "--adapter") { if (!next(adapter)) { PrintUsage(); return 1; } }
        else if (a == "--topology") { if (!next(topologyPath)) { PrintUsage(); return 1; } }
        else if (a == "--list") { listOnly = true; }
        else if (a == "--no-panel") { noPanel = true; }
        else if (a == "--help" || a == "-h") { PrintUsage(); return 0; }
        else {
            std::fprintf(stderr, "未知参数: %s\n", a.c_str());
            PrintUsage();
            return 1;
        }
    }

    PcapTransport tp;
    if (listOnly) {
        std::string err;
        std::vector<PcapAdapter> adapters;
        if (!tp.ListAdapters(adapters, err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return 1;
        }
        for (const auto& a : adapters) std::printf("%s\t%s\n", a.name.c_str(), a.description.c_str());
        return 0;
    }
    if (argc <= 1) { PrintUsage(); return 0; }

    std::string topoText = DefaultTopologyText();
    if (!topologyPath.empty()) {
        std::string err;
        if (!ReadFileText(topologyPath, topoText, err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            return 1;
        }
    }
    SimRing ring;
    std::vector<std::unique_ptr<VirtualSlave>> owners;
    std::string err;
    if (!BuildRing(topoText, ring, owners, err)) {
        std::fprintf(stderr, "拓扑错误: %s\n", err.c_str());
        return 1;
    }
    std::printf("虚拟从站 %zu 台（顺序 = 离主站由近到远）:\n", ring.SlaveCount());
    for (std::size_t i = 0; i < ring.SlaveCount(); ++i)
        std::printf("  [%zu] %s vendor=0x%08X product=0x%08X\n", i, ring.At(i)->Name().c_str(),
                    static_cast<unsigned>(ring.At(i)->Cfg().identity.vendorId),
                    static_cast<unsigned>(ring.At(i)->Cfg().identity.productCode));

    if (adapter.empty()) {
        if (PickAdapter(tp, adapter, err) != 0) {
            std::fprintf(stderr, "%s\n", err.empty() ? "选择网卡失败" : err.c_str());
            return 1;
        }
    }
    if (!tp.Open(adapter, err)) {
        std::fprintf(stderr, "打开网卡失败: %s\n", err.c_str());
        return 1;
    }
    std::printf("已打开 %s，等待主站发帧（Ctrl+C 退出）\n", adapter.c_str());
    std::printf("命令: 0-9=翻转输入 p=状态 f=注入故障 c=清故障 q=退出\n");
    std::fflush(stdout);

    VirtualIo* firstIo = nullptr;
    VirtualDrive* firstDrive = nullptr;
    for (std::size_t i = 0; i < ring.SlaveCount(); ++i) {
        if (firstIo == nullptr) firstIo = dynamic_cast<VirtualIo*>(ring.At(i));
        if (firstDrive == nullptr) firstDrive = dynamic_cast<VirtualDrive*>(ring.At(i));
    }

    std::uint64_t tag = 0;
    for (;;) {
        tp.PumpOnce(ring, ++tag);
        if (noPanel) continue;
        if (_kbhit()) {
            const int c = _getch();
            if (c >= '0' && c <= '9') {
                const std::size_t bit = static_cast<std::size_t>(c - '0');
                if (firstIo != nullptr && bit < firstIo->InputCount()) {
                    firstIo->SetInputBit(bit, !firstIo->InputBit(bit));
                    std::printf("输入 %zu = %d\n", bit, firstIo->InputBit(bit) ? 1 : 0);
                } else {
                    std::printf("没有可翻转的第 %zu 路输入（IO 端子存在吗？）\n", bit);
                }
            } else if (c == 'p' || c == 'P') {
                PrintStatus(ring);
            } else if (c == 'f' || c == 'F') {
                if (firstDrive != nullptr) {
                    firstDrive->InjectError(0x2340);  // 0x2340：驱动过流一类
                    std::printf("已给 %s 注入故障 0x2340\n", firstDrive->Name().c_str());
                } else {
                    std::printf("拓扑里没有伺服，无从注入故障\n");
                }
            } else if (c == 'c' || c == 'C') {
                if (firstDrive != nullptr) {
                    firstDrive->ClearError();
                    std::printf("已清除 %s 的故障\n", firstDrive->Name().c_str());
                }
            } else if (c == 'q' || c == 'Q') {
                break;
            }
            std::fflush(stdout);
        }
    }
    tp.Close();
    return 0;
}
