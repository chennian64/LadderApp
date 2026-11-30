// LadderRuntime 入口：纯 C++17 Console（无 Qt）。
// 命令行与键盘交互；扫描在工作线程，EtherCAT PDO 由 ethercatlib 内部线程/定时器处理。
// 先挡掉 winsock（v1）：本进程多处头文件（网络驱动 NetSock.h）直接引
// winsock2.h，而 windows.h 会连带引入 v1 版，"struct sockaddr 重定义"会
// 让主程序整篇编译不过。定义 _WINSOCKAPI_ 后 v1 头自动跳过，v2 照常工作。
#ifndef _WINSOCKAPI_
#define _WINSOCKAPI_
#endif
#include <windows.h>

#include <conio.h>

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "BootProject.h"
#include "DeviceServer.h"
#include "EtherCatBridge.h"
#include "ModbusServer.h"
#include "OpcUaServer.h"
#include "RuntimeEngine.h"

namespace {

void PrintUsage() {
    std::printf(
        "LadderRuntime - 梯形图/ST PLC 运行时（EtherCAT, 纯 C++ Console）\n"
        "用法:\n"
        "  LadderRuntime --project <工程.ldproj> [--adapter <网卡名>] [--fake] [--cycleUs <N>]\n"
        "                [--io <virtual|ethercat|off>] [--devport <N>] [--nodev]\n"
        "                [--modbusport <N>] [--uaport <N>] [--boot-dir <目录>]\n"
        "  LadderRuntime [--boot-dir <目录>]      # 断电重启的正常路径：装载启动工程\n"
        "  LadderRuntime --selftest <工程.ldproj>\n"
        "--boot-dir: 启动工程与保持区（RETAIN）的落盘目录，默认 boot/。\n"
        "      不给 --project 时从该目录装载上次下载的程序 —— 设备断电重启后自动\n"
        "      恢复运行，不必人工重新下载。掉电保存位置（设备设置）设为 RAM 时\n"
        "      不落盘，那种配置下必须给 --project。\n"
        "--fake: 无硬件模拟模式（fake 马达 + fake IO，无需网卡/从站）\n"
        "--io: 覆盖工程 io.mode（缺省跟随工程；virtual=虚拟通道顶替现场总线，\n"
        "      ethercat=打到真实从站，off=%I/%Q 不与外部交换）\n"
        "--devport: 设备服务（上位机 LA1 协议）监听端口，默认 %u，0=关闭\n"
        "--nodev: 不启动设备服务（等价 --devport 0）\n"
        "--modbusport: Modbus TCP 从站端口，默认 %u，0=关闭（绑定失败请改用 1502 等）\n"
        "--uaport: OPC UA 服务器端口，默认 %u，0=关闭\n"
        "以上端口的缺省值先取工程 network 段（编辑器\"网络组态\"），命令行显式指定才覆盖；\n"
        "串口/网口协议（Modbus RTU、ModbusTCP、Melsec、EtherNet/IP、自由协议）同样在那里组态。\n"
        "运行中键盘命令: r=运行 p=暂停 s=停止 w=热复位 C=冷复位 n=单周期 d=诊断\n"
        "                i=I/O 配置 t=任务表 f=强制表 0-9=翻转输入位(fake) q=退出\n",
        static_cast<unsigned>(ladderapp::proto::kDefaultPort),
        static_cast<unsigned>(ladderapp::rt::ModbusServer::kDefaultPort),
        static_cast<unsigned>(ladderapp::rt::OpcUaServer::kDefaultPort));
}

// 面板翻的是"所路由从站的第 chanBit 位"，提示里要报的是程序看得见的那个名字，
// 所以把通道位反查回过程映像字节：空表按直线 1:1，有表却没覆盖到就如实说"不进映像"
//（直接说 %IXn.m 会在有通道表的工程上指错格，比不报更糟）。
bool ImageByteOfPanelChannel(const ladderapp::IoConfig& io, int slave, size_t chanBit,
                             int* imageByte) {
    const int cb = static_cast<int>(chanBit / 8);
    for (const auto& e : io.map) {
        if (!e.input || e.slave != slave || e.count <= 0) continue;
        if (cb >= e.slaveByte && cb < e.slaveByte + e.count) {
            *imageByte = e.imageByte + (cb - e.slaveByte);
            return true;
        }
    }
    if (!io.map.empty()) return false;
    *imageByte = cb;
    return true;
}

// ~1ms 调度粒度（扫描周期 sleep_until 精度）
struct TimePeriodGuard {
    TimePeriodGuard() { timeBeginPeriod(1); }
    ~TimePeriodGuard() { timeEndPeriod(1); }
};

}  // namespace

int main(int argc, char* argv[]) {
    std::string project, adapter, selftestPath, ioMode, bootDir;
    long long cycleUsArg = -1;
    // 端口默认值来自常量；--xxx 显式给了就以命令行为准，否则装载工程后取工程
    // network 段（编辑器"网络组态"里配的那个），"组态可配、CLI 可覆盖"。
    bool devPortGiven = false, modbusPortGiven = false, uaPortGiven = false;
    long long devPort = ladderapp::proto::kDefaultPort;  // 设备服务监听端口
    long long modbusPort = ladderapp::rt::ModbusServer::kDefaultPort;  // Modbus TCP
    long long uaPort = ladderapp::rt::OpcUaServer::kDefaultPort;       // OPC UA
    bool fake = false;
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        auto next = [&](std::string& out) -> bool {
            if (i + 1 < argc) { out = argv[++i]; return true; }
            return false;
        };
        if (a == "--project") { if (!next(project)) { PrintUsage(); return 1; } }
        else if (a == "--adapter") { if (!next(adapter)) { PrintUsage(); return 1; } }
        else if (a == "--selftest") { if (!next(selftestPath)) { PrintUsage(); return 1; } }
        else if (a == "--fake") { fake = true; }
        else if (a == "--io") {
            std::string v;
            if (!next(v)) { PrintUsage(); return 1; }
            // 模式名单只有 ProjectDoc 那一份（IoConfig::IsMode），命令行不另立一套
            if (!ladderapp::IoConfig::IsMode(v)) {
                std::fprintf(stderr, "无效 I/O 模式: %s（可用 %s）\n", v.c_str(),
                             ladderapp::IoConfig::ModesText());
                return 1;
            }
            ioMode = v;
        }
        else if (a == "--devport") {
            std::string v;
            if (!next(v)) { PrintUsage(); return 1; }
            devPort = std::atoll(v.c_str());
            devPortGiven = true;
            if (devPort < 0 || devPort > 65535) {
                std::fprintf(stderr, "无效设备服务端口: %s\n", v.c_str());
                return 1;
            }
        }
        else if (a == "--nodev") { devPort = 0; devPortGiven = true; }
        else if (a == "--modbusport") {
            std::string v;
            if (!next(v)) { PrintUsage(); return 1; }
            modbusPort = std::atoll(v.c_str());
            modbusPortGiven = true;
            if (modbusPort < 0 || modbusPort > 65535) {
                std::fprintf(stderr, "无效 Modbus 端口: %s\n", v.c_str());
                return 1;
            }
        }
        else if (a == "--uaport") {
            std::string v;
            if (!next(v)) { PrintUsage(); return 1; }
            uaPort = std::atoll(v.c_str());
            uaPortGiven = true;
            if (uaPort < 0 || uaPort > 65535) {
                std::fprintf(stderr, "无效 OPC UA 端口: %s\n", v.c_str());
                return 1;
            }
        }
        else if (a == "--boot-dir") {
            if (!next(bootDir)) { PrintUsage(); return 1; }
        }
        else if (a == "--cycleUs") {
            std::string v;
            if (!next(v)) { PrintUsage(); return 1; }
            cycleUsArg = std::atoll(v.c_str());
        } else {
            std::fprintf(stderr, "未知参数: %s\n", a.c_str());
            PrintUsage();
            return 1;
        }
    }
    // 无参数且无 --project/--selftest 时不再是"用法错误"：不带工程启动正是
    // 设备断电重启后的正常路径（装载上次下载的启动工程）。
    if (argc <= 1 && project.empty() && selftestPath.empty() && bootDir.empty()) {
        PrintUsage();
        return 1;
    }

    TimePeriodGuard tp;
    using namespace ladderapp::rt;
    RuntimeEngine engine;
    if (cycleUsArg > 0) engine.SetCycleUs(static_cast<int>(cycleUsArg));
    engine.SetFakeMode(fake);
    engine.SetIoMode(ioMode);   // 空串 = 跟随工程 io.mode
    if (!bootDir.empty()) engine.SetBootDir(bootDir);

    // 自动化验证模式：不触碰 EtherCAT
    if (!selftestPath.empty()) return engine.SelfTest(selftestPath);

    // ---- 系统启动条目 ----
    // 对侧日志视图明列的来源之一就是"系统启动与关闭（加载的组件及版本）"（E1）。
    // 放在自检返回**之后**：--selftest 的输出被别处逐行判，不往里掺日志行。
    // 组件清单只写本进程真实带的模块；各服务自己的启动行在后面逐条打。
    engine.Log("系统启动: LadderRuntime " + std::string(kRuntimeVersion) +
                   "（组件: 运行时核心、设备服务、Modbus TCP、OPC UA、网络驱动）",
               kLogInfo, kDiagSystem, "runtime");

    int rc = 0;
    if (!project.empty()) {
        rc = engine.LoadAndCompile(project);  // 1=加载失败 2=ST 编译失败
        if (rc != 0) return rc;
    } else {
        // ---- 启动工程：断电重启后自动恢复运行 ----
        // 这条路径以前完全不存在，PLC 断电重启后是空的，必须人工重新下载。
        std::string bootErr;
        if (!engine.LoadBootProject(&bootErr)) {
            std::fprintf(stderr, "启动工程装载失败: %s\n", bootErr.c_str());
            std::fprintf(stderr,
                         "  提示: 首次运行请用 --project <工程.ldproj> 装载一次；\n"
                         "        若希望断电后自动保留程序，请在设备设置里把"
                         "“掉电保存位置”设为 Flash 或 SD。\n");
            return 1;
        }
        std::printf("已从启动工程装载（目录 %s）\n",
                    (bootDir.empty() ? BootProject::DefaultDir() : bootDir).c_str());
    }
    // 报警历史跨重启：工程装载后恢复（Configure 在装载期刚清过内存历史）。
    // 历史只是"发生过什么"的台账，不改变重启后的 active/unacked。
    engine.RestoreAlarmHistory();

    // 工程 network 段（编辑器"网络组态"）是服务端口的第一来源；命令行显式给了
    // 就以命令行为准（运维现场临时改端口不该改工程文件）。
    if (!devPortGiven) devPort = engine.Project().network.deviceServerPort;
    if (!modbusPortGiven) modbusPort = engine.Project().network.modbusServerPort;
    if (!uaPortGiven) uaPort = engine.Project().network.opcUaServerPort;

    // 互操作服务：Modbus TCP 从站 + OPC UA 服务器，供上位机按标准协议接入。
    // 地址表/节点表在各自 Start 时按工程构建一次（工程装载后才调用）。
    // 端口 0 = 关闭；绑定失败只如实报告并给出换端口建议，不中断运行时。
    ModbusServer modbusServer(engine);
    OpcUaServer opcUaServer(engine);
    if (modbusPort > 0) {
        std::string mbErr;
        if (!modbusServer.Start(static_cast<std::uint16_t>(modbusPort), mbErr)) {
            std::fprintf(stderr, "Modbus TCP 服务启动失败: %s\n", mbErr.c_str());
            if (modbusPort == ModbusServer::kDefaultPort)
                std::fprintf(
                    stderr,
                    "  提示: 502 是特权端口（Windows 需管理员权限）或已被占用，"
                    "可改用 --modbusport 1502\n");
        } else {
            std::printf("Modbus TCP 从站: 0.0.0.0:%u（单元号 %u）\n",
                        static_cast<unsigned>(modbusServer.Port()),
                        static_cast<unsigned>(ModbusServer::kUnitId));
        }
    } else {
        std::printf("Modbus TCP 服务已关闭（--modbusport 0）\n");
    }
    if (uaPort > 0) {
        std::string uaErr;
        if (!opcUaServer.Start(static_cast<std::uint16_t>(uaPort), uaErr)) {
            std::fprintf(stderr, "OPC UA 服务启动失败: %s\n", uaErr.c_str());
            if (uaPort == OpcUaServer::kDefaultPort)
                std::fprintf(stderr,
                             "  提示: 4840 可能已被占用，可改用 --uaport 14840\n");
        } else {
            std::printf("OPC UA 服务器: %s（ns=%u）\n",
                        opcUaServer.Endpoint("127.0.0.1").c_str(),
                        static_cast<unsigned>(opcUaServer.NsIndex()));
        }
    } else {
        std::printf("OPC UA 服务已关闭（--uaport 0）\n");
    }

    // 设备服务：上位机（编辑器"设备管理器"）经 LA1 协议接入。
    // 工程装载后立即启动（诊断/状态/日志读取不依赖 EtherCAT 硬件）。
    DeviceServer devServer(engine);
    // GetMap 从互操作服务取真实端口/端点/节点表，保证与实际服务端一致
    devServer.SetInterop(&modbusServer, &opcUaServer);
    // OPC UA 实时对接设备「用户和组」鉴权表与写权限映射
    opcUaServer.SetAuthenticator(
        [&devServer](const std::string& u, const std::string& p, bool anon) {
            return devServer.AuthenticateOpcUa(u, p, anon);
        });
    if (devPort > 0) {
        std::string devErr;
        if (!devServer.Start(static_cast<std::uint16_t>(devPort), devErr)) {
            // 上位机（LA1）靠这个端口干活，起不来就是"半死"状态：进程还在扫，
            // 但上位机永远连不上。早先这里只打一行 stderr 继续跑，GUI 侧看到
            // 子进程活着便一直等连接，把整批测试干等满超时。直接退出，让调用方
            // 明确知道起不来（换端口/报错），不留悬念。
            std::fprintf(stderr, "设备服务启动失败: %s\n", devErr.c_str());
            return 1;
        }
    } else {
        std::printf("设备服务已禁用（--nodev）\n");
    }

    // fake 输入位列表（0-9 快捷键翻转）
    std::vector<const ladderapp::IoBitConfig*> inBits;
    if (fake) {
        for (const auto& b : engine.Project().ethercat.ioBits)
            if (b.input) inBits.push_back(&b);
    }

    // 未指定网卡：列出并交互选择（fake 模式跳过，无硬件）
    if (adapter.empty() && !fake) {
        EtherCatBridge listBridge;
        std::vector<std::string> adapters;
        std::string aerr;
        if (!listBridge.ListAdapters(adapters, aerr)) {
            std::fprintf(stderr, "枚举网卡失败: %s\n", aerr.c_str());
            return 1;
        }
        if (adapters.empty()) {
            std::fprintf(stderr, "未发现网卡，请确认已安装 WinPcap/Npcap\n");
            return 1;
        }
        std::printf("可用网卡:\n");
        for (size_t i = 0; i < adapters.size(); ++i)
            std::printf("  [%d] %s\n", static_cast<int>(i), adapters[i].c_str());
        std::printf("输入序号选择网卡: ");
        std::fflush(stdout);
        char line[512] = {0};
        if (!std::fgets(line, sizeof line, stdin)) return 1;
        int idx = std::atoi(line);
        if (idx < 0 || idx >= static_cast<int>(adapters.size())) {
            std::fprintf(stderr, "无效序号: %d\n", idx);
            return 1;
        }
        adapter = adapters[idx];
    }

    std::string err;
    if (!engine.StartEtherCat(adapter, err)) {
        std::fprintf(stderr, "EtherCAT 初始化失败: %s\n", err.c_str());
        return 1;  // 明确错误退出，不崩溃
    }
    engine.StartScanThread();
    std::printf("命令: r=运行 p=暂停 s=停止 i=I/O 配置 t=任务表 f=强制表 q=退出\n");
    if (fake) {
        if (inBits.empty()) {
            std::printf("fake 模拟: 工程无输入位，仅模拟马达/输出位\n");
        } else {
            std::printf("fake 模拟: 输入位（按 0-9 翻转对应位）:\n");
            for (size_t i = 0; i < inBits.size() && i < 10; ++i) {
                const auto& b = *inBits[i];
                std::printf("  %d: %s (slave %d, idx %d)\n", static_cast<int>(i),
                            b.name.c_str(), b.slave, b.idx);
            }
            if (inBits.size() > 10)
                std::printf("  ... 其余 %d 个输入位无快捷键\n",
                            static_cast<int>(inBits.size() - 10));
        }
    }
    std::fflush(stdout);

    std::vector<bool> inState(inBits.size(), false);  // 快捷键维护的输入位状态
    // 地址空间重建的失败只报一次：端口在"停→起"的空隙里被抢走后，每 20ms 重试
    // 一次就会把日志刷满，反而盖住了真正要看的那一行。
    bool uaRebuildGaveUp = false;
    for (;;) {
        // 工程重装后（完整下载 / 换工程）Vars 节点还是旧的：符号配置的"取消导出"
        // 与新增变量都只在 Start 时建一次。这里在主循环（也就是最初调 Start 的
        // 那个线程）里原地重建，设备服务连接线程读节点表时由服务端自身的锁兜住。
        if (!uaRebuildGaveUp && opcUaServer.AddressSpaceStale()) {
            std::string rerr;
            if (opcUaServer.Restart(rerr)) {
                engine.Log("符号配置/变量表已变更：OPC UA 地址空间已按新工程重建（" +
                               std::to_string(opcUaServer.NsIndex()) + " 号命名空间，" +
                               std::to_string(opcUaServer.NodesJson().size()) + " 个节点）",
                           kLogInfo, kDiagSystem, "runtime");
            } else {
                uaRebuildGaveUp = true;
                engine.Log("OPC UA 地址空间重建失败（导出节点仍是旧工程的那一份）: " + rerr,
                           kLogWarning, kDiagSystem, "runtime");
            }
        }
        if (_kbhit()) {
            int c = _getch();
            switch (c) {
            case 'r': case 'R':
                std::printf("命令: r → 运行\n");
                engine.SetState(RunState::Running);
                break;
            case 'p': case 'P':
                std::printf("命令: p → 暂停\n");
                engine.SetState(RunState::Paused);
                break;
            case 's': case 'S':
                std::printf("命令: s → 停止\n");
                engine.SetState(RunState::Stopped);
                break;
            case 'w': case 'W':
                // 热复位：变量回声明初值，RETAIN 保留现值（IEC 61131-3）
                std::printf("命令: w → 热复位（RETAIN 保留）\n");
                if (!engine.Reset(false)) std::printf("  （工程未装载）\n");
                break;
            case 'c': case 'C':
                // 冷复位：连 RETAIN 一起回初值，等同"刚下载完"
                std::printf("命令: C → 冷复位（含 RETAIN）\n");
                if (!engine.Reset(true)) std::printf("  （工程未装载）\n");
                break;
            case 'n': case 'N':
                // 单周期：停止态下跑完整一拍（周期头采输入、周期尾推输出）
                std::printf("命令: n → 单周期\n");
                if (!engine.SingleCycle())
                    std::printf("  （未执行：工程未装载，或当前是运行态）\n");
                break;
            case 'd': case 'D': {
                const auto diags = engine.Diagnostics(20);
                if (diags.empty()) {
                    std::printf("诊断: 无条目\n");
                    break;
                }
                std::printf("诊断: 最近 %zu 条（未确认错误 %zu 条，d → 查看，"
                            "未确认的会在 GetDiag 里带 acknowledged=false）\n",
                            diags.size(), engine.UnackedErrorCount());
                for (const auto& d : diags) {
                    // 诊断缓冲区的第四档：对侧消息侧叫 CriticalError（底账 E8），
                    // 我方以前显示"致命"。这里只改显示词，档位号与语义不动 ——
                    // 日志那五档（含"例外"）是另一套词表，别混进来。
                    static const char* kSev[] = {"信息", "警告", "错误", "严重错误"};
                    static const char* kCat[] = {"系统", "应用", "通信", "运动"};
                    std::printf("  [%s] %s %s/%s code=%d x%d %s%s\n",
                                d.wallClock.c_str(),
                                kSev[d.severity < 4 ? d.severity : 3],
                                kCat[d.category < 4 ? d.category : 3], d.source.c_str(),
                                d.code, d.count, d.text.c_str(),
                                d.acknowledged ? "（已确认）" : "");
                }
                break;
            }
            case '0': case '1': case '2': case '3': case '4':
            case '5': case '6': case '7': case '8': case '9': {
                int idx = c - '0';
                if (idx < static_cast<int>(inState.size())) {
                    inState[idx] = !inState[idx];
                    const auto& b = *inBits[idx];
                    engine.FakeSetInput(b.slave, b.idx, inState[idx]);
                    std::printf("fake 输入: %s = %d\n", b.name.c_str(),
                                inState[idx] ? 1 : 0);
                } else {
                    // 没有命名输入位可翻转时，翻虚拟通道的对应位：用 %IX0.n 一类
                    // 直接寻址的工程按同一套快捷键驱动，两种绑定约定按同一个
                    // "传感器"按键走，不必二选一。io.mode 不是 virtual 时这条通路
                    // 本来就不进映像，提示里如实说，别让按键看着像在现场拉了闸。
                    const bool on = engine.Io().ToggleInputBit(static_cast<size_t>(idx));
                    std::printf("虚拟输入: 从站 %d 位 %d = %d", engine.IoPanelSlave(), idx,
                                on ? 1 : 0);
                    int imgByte = -1;
                    if (engine.IoMode() != "virtual") {
                        std::printf("（io.mode=%s：虚拟通道不在现场通路上，不进映像）",
                                    engine.IoMode().c_str());
                    } else if (ImageByteOfPanelChannel(engine.Project().io,
                                                       engine.IoPanelSlave(),
                                                       static_cast<size_t>(idx), &imgByte)) {
                        std::printf(" → %%IX%d.%d（程序看见的那一格）", imgByte, idx % 8);
                    } else {
                        std::printf("（通道表没覆盖这一格，不进映像）");
                    }
                    std::printf("\n");
                }
                break;
            }
            case 'i': case 'I':
                std::printf("I/O: %s\n", engine.IoSummary().c_str());
                if (engine.IoMode() == "off")
                    std::printf("  off: %%I/%%Q 不与外部交换，直接寻址只在解释器内部自洽\n");
                else if (engine.IoMode() == "ethercat")
                    std::printf("  ethercat: 现场通路 = bridge 的 GetIO/SetIO；"
                                "0-9 键翻的虚拟通道不影响现场\n");
                if (engine.Net().ActiveDriverCount() > 0)
                    std::printf("网络: %s\n", engine.Net().StatusLine().c_str());
                break;
            case 't': case 'T':
                // 任务表要能当场问出来："配了 10ms 慢任务却没生效"这类问题，
                // 没有一条自查入口就只能靠猜
                if (!engine.TaskScheduled()) {
                    std::printf("任务: 工程无任务表 —— 每个扫描周期按段序执行全部 PROGRAM"
                                "（基周期 %lld μs）\n",
                                engine.BasePeriodUs());
                    break;
                }
                std::printf("任务: 基周期 %lld μs（工程扫描周期 %d μs），"
                            "同一拍到期按优先级降序执行\n",
                            engine.BasePeriodUs(), engine.EffectiveCycleUs());
                for (const auto& t : engine.Schedule())
                    std::printf("  %s: interval=%lld μs priority=%d 段数=%zu\n",
                                t.name.c_str(), t.intervalUs, t.priority, t.segIds.size());
                break;
            case 'f': case 'F': {
                // 强制表要能当场问出来：强制值会顶掉程序赋值与输入注入，"这一格
                // 怎么改都不动"最先要排除的就是它还挂在强制表上。
                const auto forces = engine.ForceTable();
                if (forces.empty()) {
                    std::printf("强制: 无（全部值由程序与现场决定）\n");
                    break;
                }
                const auto types = engine.VarTypes();
                std::printf("强制: %zu 处（程序赋值/输入注入/上位机写值都被吞掉，直到撤除）\n",
                            forces.size());
                for (const auto& kv : forces) {
                    const auto vt = types.find(kv.first);
                    std::printf("  %s = %s\n", kv.first.c_str(),
                                FormatIecValueText(
                                    kv.second,
                                    vt != types.end() ? vt->second : std::string())
                                    .c_str());
                }
                break;
            }
            case 'q': case 'Q':
                std::printf("命令: q → 退出\n");
                // 系统关闭条目：与启动那条配对，运维在日志里能看出"这一段跑多久"
                engine.Log("系统关闭: LadderRuntime " + std::string(kRuntimeVersion) +
                               "，运行时长 " +
                               std::to_string(engine.UptimeMs() / 1000) + " 秒",
                           kLogInfo, kDiagSystem, "runtime");
                engine.Quit();
                return 0;
            default:
                std::printf("命令: 未知键 %d\n", c);
                break;
            }
            std::fflush(stdout);
        }
        Sleep(20);
    }
}
