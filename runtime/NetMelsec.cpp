// Melsec MC 3E 二进制主站实现，见 NetMelsec.h。
// 帧形态（所有多字节字段小端）：
//   请求：50 00 | 网络号(1) | PC号(1) | 模块I/O(2) | 站号(1) | 请求数据长度(2)
//         | 监视定时器(2) | 命令(2) | 子命令(2) | 数据区
//   应答：D0 00 | 网络号(1) | PC号(1) | 模块I/O(2) | 站号(1) | 应答数据长度(2)
//         | 结束代码(2) | 数据区
// 两个长度字段口径不同、差 2 字节，抄错就会把下一帧的头吃掉：
//   请求数据长度：从"监视定时器"起算（监视定时器 + 命令 + 子命令 + 数据区）
//   应答数据长度：从"结束代码"起算，且含结束代码本身
// 数据区（字设备 "D*" = 0x44 0x2A）：设备码(2) | 起始软元件号(3 字节小端) |
// 点数(2)，写请求再跟 words*2 字节小端字流；读应答的数据区就是同形字流，
// 直接进 %I（映像小端，见头文件"不转字节序"的说明）。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include "NetMelsec.h"

#include <chrono>
#include <cstddef>

namespace ladderapp {
namespace rt {

namespace {

constexpr std::uint16_t kMcCmdBatchRead  = 0x0401;
constexpr std::uint16_t kMcCmdBatchWrite = 0x1401;

// 3E 应答帧固定段：subheader + 网络号 + PC号 + 模块I/O + 站号 + 应答数据长度 +
// 结束代码，其后才是数据区（写应答无数据区，整帧就这 11 字节）
constexpr std::size_t kMcReplyFixed = 11;

// 设备码 "D*"：D 寄存器带 * 后缀，配合 3 字节软元件号可寻到 0xFFFFFF，覆盖
// Q/iQ-R 系列全程 D 区
constexpr char kMcDevD     = 0x44;  // 'D'
constexpr char kMcDevDStar = 0x2A;  // '*'

void PutU16(std::string& s, std::uint16_t v) {
    s.push_back(static_cast<char>(v & 0xFF));
    s.push_back(static_cast<char>((v >> 8) & 0xFF));
}

// 三字节小端：软元件号字段的专用宽度（D 区编号超 16 位时见长）
void PutU24(std::string& s, int v) {
    s.push_back(static_cast<char>(v & 0xFF));
    s.push_back(static_cast<char>((v >> 8) & 0xFF));
    s.push_back(static_cast<char>((v >> 16) & 0xFF));
}

std::uint16_t U16(const std::string& s, std::size_t off) {
    return static_cast<std::uint16_t>(
        static_cast<unsigned char>(s[off]) |
        (static_cast<unsigned char>(s[off + 1]) << 8));
}

std::string Hex16(std::uint16_t v) {
    static const char kDigits[] = "0123456789ABCDEF";
    std::string s = "0x";
    s.push_back(kDigits[(v >> 12) & 0xF]);
    s.push_back(kDigits[(v >> 8) & 0xF]);
    s.push_back(kDigits[(v >> 4) & 0xF]);
    s.push_back(kDigits[v & 0xF]);
    return s;
}

// 公共头 + 请求数据长度字段。长度由调用方算好传进来：批写的数据区长度随字数
// 变（读固定 13：2 监视定时器 + 2 命令 + 2 子命令 + 2 设备码 + 3 起始号 + 2 点数）。
void AppendHead(std::string& f, std::uint16_t head, std::uint16_t dataLen) {
    f.push_back(static_cast<char>(0x50));
    f.push_back(static_cast<char>(0x00));
    f.push_back(static_cast<char>(kMcNetworkNo));
    f.push_back(static_cast<char>(kMcPcNo));
    PutU16(f, head);
    f.push_back(static_cast<char>(kMcStationNo));
    PutU16(f, dataLen);
}

// D* 字设备数据区（读/写同形，写的数据紧接其后）
void AppendWordDevice(std::string& f, int addr, int words) {
    f.push_back(static_cast<char>(kMcDevD));
    f.push_back(static_cast<char>(kMcDevDStar));
    PutU24(f, addr);
    PutU16(f, static_cast<std::uint16_t>(words));
}

// 精确读满 n 字节，总时限 timeoutMs。为什么不直接用 NetSock::ReadN：它把
// "本次 recv 超时"当成功继续循环，对端发了半帧就哑巴时会无限重试 recv，整个
// 轮询线程卡死；这里按 steady_clock 死线自己收，半帧超时就地失败（连接会被
// PollingMaster 关掉重连）。
bool ReadExact(netsock::TcpClient& sock, std::size_t n, int timeoutMs,
               std::string& out, std::string& msg) {
    out.clear();
    const auto deadline = std::chrono::steady_clock::now() +
                          std::chrono::milliseconds(timeoutMs > 0 ? timeoutMs : 1000);
    while (out.size() < n) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                              deadline - std::chrono::steady_clock::now())
                              .count();
        if (left <= 0) break;   // 死线已到：半帧按超时失败（下面统一报）
        std::string chunk;
        if (!sock.ReadSome(chunk, static_cast<int>(left), n - out.size())) {
            out += chunk;   // ReadSome 失败时已 Close，带上残帧只为日志好看
            msg = sock.Err().empty() ? "接收应答失败" : sock.Err();
            return false;
        }
        if (!chunk.empty()) out += chunk;
    }
    if (out.size() < n) {
        msg = "读应答超时/不足：期望 " + std::to_string(n) + " 字节，实收 " +
              std::to_string(out.size());
        return false;
    }
    return true;
}

}  // namespace

std::string Mc3eBuildRead(std::uint16_t head, std::uint16_t monitorTimer, int addr,
                          int words) {
    if (addr < 0 || addr > 0xFFFFFF || words <= 0 || words > kMcMaxPoints) return {};
    std::string f;
    AppendHead(f, head, 13);
    PutU16(f, monitorTimer);
    PutU16(f, kMcCmdBatchRead);
    PutU16(f, 0x0000);
    AppendWordDevice(f, addr, words);
    return f;
}

std::string Mc3eBuildWrite(std::uint16_t head, std::uint16_t monitorTimer, int addr,
                           const std::string& wordsLittleEndian) {
    const std::size_t words = wordsLittleEndian.size() / 2;   // 奇数尾字节忽略
    if (words == 0) return {};
    if (addr < 0 || addr > 0xFFFFFF || words > static_cast<std::size_t>(kMcMaxPoints))
        return {};
    std::string f;
    AppendHead(f, head, static_cast<std::uint16_t>(13 + words * 2));
    PutU16(f, monitorTimer);
    PutU16(f, kMcCmdBatchWrite);
    PutU16(f, 0x0000);
    AppendWordDevice(f, addr, static_cast<int>(words));
    f.append(wordsLittleEndian, 0, words * 2);
    return f;
}

std::uint16_t Mc3eParseReply(const std::string& reply, std::string& data,
                             std::string& err) {
    data.clear();
    err.clear();
    if (reply.size() < kMcReplyFixed) {
        err = "应答过短：" + std::to_string(reply.size()) + " 字节（3E 应答至少 " +
              std::to_string(kMcReplyFixed) + " 字节）";
        return kMcBadFrame;
    }
    // subheader 0x00D0（小端写入，线上字节 D0 00）；对不上多半是别的协议的帧
    // 串进来了，按解不开处理，别把它的数据区当成 D 区字流
    if (static_cast<unsigned char>(reply[0]) != 0xD0 ||
        static_cast<unsigned char>(reply[1]) != 0x00) {
        err = "不是 3E 二进制应答（subheader 不是 D0 00）";
        return kMcBadFrame;
    }
    const std::uint16_t dataLen = U16(reply, 7);
    if (dataLen < 2) {   // 至少要装得下结束代码
        err = "应答数据长度非法：" + std::to_string(dataLen);
        return kMcBadFrame;
    }
    const std::size_t total = 9 + static_cast<std::size_t>(dataLen);
    if (reply.size() < total) {
        err = "应答不完整：头部声明 " + std::to_string(total) + " 字节，实收 " +
              std::to_string(reply.size());
        return kMcBadFrame;
    }
    const std::uint16_t end = U16(reply, 9);
    if (end != 0) {
        err = "设备结束代码 " + Hex16(end);
        return end;
    }
    data = reply.substr(kMcReplyFixed, static_cast<std::size_t>(dataLen) - 2);
    return 0;
}

// ===================== Melsec MC 3E 主站 =====================
MelsecMcMaster::MelsecMcMaster(const std::string& portId, RuntimeEngine& engine,
                               std::vector<ladderapp::ResolvedDevice> links)
    : PollingMaster(portId, "melsec_master", engine, std::move(links)) {}

void MelsecMcMaster::SetChannels(std::vector<NetDevChannels*> chans) {
    // 轮询骨架按 links_ 下标索引 chans_（PollLoop 里 Exchange(link, chans_[i],
    // ...)），数量必须与 links_ 对齐：多的截断、少的补空（补空的链路在
    // Exchange 里当没绑过程数据：读跳过、写零值）
    chans_ = std::move(chans);
    chans_.resize(links_.size(), nullptr);
}

bool MelsecMcMaster::Exchange(const ladderapp::ResolvedDevice& link,
                              NetDevChannels* chan, netsock::TcpClient& sock,
                              std::string& msg) {
    // ---- %Q -> 远端 D 区（批写 0x1401；先写后读，与 Modbus 主站同序：让
    //      对端先拿到本轮设定值，再取回它按新设定值算出的状态）----
    if (link.outCount > 0) {
        const int words = link.outCount / 2;   // 尾字节忽略：D 区按字编址
        if (words > kMcMaxPoints) {
            msg = "写 D" + std::to_string(link.addr) + " 点数 " +
                  std::to_string(words) + " 超出上限 " + std::to_string(kMcMaxPoints) +
                  "（拆成多条链路）";
            return false;
        }
        if (words > 0) {
            std::string outBytes;
            if (chan != nullptr) chan->ReadOutBytes(0, words * 2, outBytes);   // 段内 0 起
            if (static_cast<int>(outBytes.size()) < words * 2)
                outBytes.resize(static_cast<std::size_t>(words) * 2, '\0');
            const std::string req =
                Mc3eBuildWrite(kMcModuleIo, kMcMonitorTimer, link.addr, outBytes);
            if (req.empty()) {
                msg = "组写请求帧失败：D" + std::to_string(link.addr) + " 地址/点数非法";
                return false;
            }
            if (!sock.Send(req)) {
                msg = "写 D" + std::to_string(link.addr) + ": 发送失败：" + sock.Err();
                return false;
            }
            std::string reply;
            // 写应答无数据区：整帧 11 字节（成功/失败都回这个长度）
            if (!ReadExact(sock, kMcReplyFixed, link.timeoutMs, reply, msg)) {
                msg = "写 D" + std::to_string(link.addr) + ": " + msg;
                return false;
            }
            std::string data;
            if (Mc3eParseReply(reply, data, msg) != 0) {
                msg = "写 D" + std::to_string(link.addr) + ": " + msg;
                return false;
            }
        }
    }
    // ---- 远端 D 区（批读 0x0401）-> %I ----
    if (link.inCount > 0) {
        const int words = link.inCount / 2;
        if (words > kMcMaxPoints) {
            msg = "读 D" + std::to_string(link.addr) + " 点数 " +
                  std::to_string(words) + " 超出上限 " + std::to_string(kMcMaxPoints) +
                  "（拆成多条链路）";
            return false;
        }
        if (words > 0) {
            const std::string req =
                Mc3eBuildRead(kMcModuleIo, kMcMonitorTimer, link.addr, words);
            if (req.empty()) {
                msg = "组读请求帧失败：D" + std::to_string(link.addr) + " 地址/点数非法";
                return false;
            }
            if (!sock.Send(req)) {
                msg = "读 D" + std::to_string(link.addr) + ": 发送失败：" + sock.Err();
                return false;
            }
            std::string reply;
            // 读应答 = 固定段 + words*2 字节数据区，按期望长度精确收满
            if (!ReadExact(sock, kMcReplyFixed + static_cast<std::size_t>(words) * 2,
                           link.timeoutMs, reply, msg)) {
                msg = "读 D" + std::to_string(link.addr) + ": " + msg;
                return false;
            }
            std::string data;
            if (Mc3eParseReply(reply, data, msg) != 0) {
                msg = "读 D" + std::to_string(link.addr) + ": " + msg;
                return false;
            }
            if (static_cast<int>(data.size()) != words * 2) {
                // 长度不符说明对端点数口径与组态不一致（中途改小/改大了），
                // 落进去会把 %I 段的字边界全带偏，宁可报错
                msg = "读 D" + std::to_string(link.addr) + " 应答数据 " +
                      std::to_string(data.size()) + " 字节 != 组态 " +
                      std::to_string(words * 2);
                return false;
            }
            // D 区小端字流与映像小端一致，直接落 %I，不转字节序
            if (chan != nullptr) chan->WriteInBytes(0, data);
        }
    }
    return true;
}

}  // namespace rt
}  // namespace ladderapp
