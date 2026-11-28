// Modbus 驱动实现，见 NetModbus.h。
// 数据绑定口径（RTU 与 TCP 一致）：
//   主站：读远端输入寄存器（FC04，起始 addr，字长 = inCount/2）-> 设备 %I 段；
//         把设备 %Q 段写进远端保持寄存器（FC10）。映像字节按小端拼字节
//         （解释器映像既有约定），Modbus 线上字大端 —— 转换只在 Big2Native /
//         Native2Big 里做，别处不猜字节序。
//   从站：本控制器当作一个从站网关（单元号按帧匹配，其余也回，方便主站默认
//         配置直连）。线圈 FC01 / 保持寄存器 FC03 读 %Q；离散输入 FC02 /
//         输入寄存器 FC04 读 %I；写（FC05/06/0F/10）落 %Q。
// TCP 线上形态：MBAP(7) = 事务号 + 协议 0 + 长度 + 单元号，其后是 PDU。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include "NetModbus.h"

#include "ModbusServer.h"
#include "RuntimeEngine.h"

#include <cstring>

namespace ladderapp {
namespace rt {

namespace {

constexpr std::uint8_t kExIllegalFunc = 0x01;
constexpr std::uint8_t kExIllegalAddr = 0x02;
constexpr std::uint8_t kExIllegalValue = 0x03;
constexpr std::uint8_t kExSlaveFail = 0x04;

// 规范上限（Modbus 应用协议 V1.1b3）
constexpr int kMaxReadBits = 2000;
constexpr int kMaxReadRegs = 125;
constexpr int kMaxWriteBits = 1968;
constexpr int kMaxWriteRegs = 123;

void PutU16(std::string& s, std::uint16_t v) {
    s.push_back(static_cast<char>((v >> 8) & 0xFF));
    s.push_back(static_cast<char>(v & 0xFF));
}

std::uint16_t U16(const std::string& s, std::size_t off) {
    return static_cast<std::uint16_t>(
        (static_cast<unsigned char>(s[off]) << 8) |
        static_cast<unsigned char>(s[off + 1]));
}

// 设备段能容纳的寄存器字数（奇数尾字节忽略：Modbus 按字编址）
int WordCount(int byteCount) { return byteCount > 0 ? byteCount / 2 : 0; }

std::string ErrReply(std::uint8_t func, std::uint8_t ex) {
    std::string s;
    s.push_back(static_cast<char>(func | 0x80));
    s.push_back(static_cast<char>(ex));
    return s;
}

// 通道字节序号 -> 位数组 helper（映像字节内 LSB 在前）
bool BitAt(const unsigned char* p, int idx) {
    return (p[idx / 8] & (1u << (idx % 8))) != 0;
}

void PutBit(unsigned char* p, int idx, bool v) {
    const unsigned char mask = static_cast<unsigned char>(1u << (idx % 8));
    p[idx / 8] = static_cast<unsigned char>(v ? (p[idx / 8] | mask)
                                              : (p[idx / 8] & ~mask));
}

}  // namespace

std::uint16_t NextMbapTxn() {
    static std::uint16_t txn = 0;
    ++txn;
    return txn;   // 0 是合法事务号，跳过它只为避开"未初始化"的误会
}

std::uint16_t MbCrc16(const unsigned char* data, std::size_t n) {
    std::uint16_t crc = 0xFFFF;
    for (std::size_t i = 0; i < n; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b)
            crc = (crc & 1) != 0 ? static_cast<std::uint16_t>((crc >> 1) ^ 0xA001)
                                 : static_cast<std::uint16_t>(crc >> 1);
    }
    return crc;
}

void AppendCrc(std::string& s) {
    const std::uint16_t crc = MbCrc16(
        reinterpret_cast<const unsigned char*>(s.data()), s.size());
    s.push_back(static_cast<char>(crc & 0xFF));         // 低字节在前（RTU 惯例）
    s.push_back(static_cast<char>((crc >> 8) & 0xFF));
}

std::string Big2Native(const std::string& be, int bytes) {
    // 大端字串 -> 小端字节（字内两字节交换）：线上 "12 34" -> 映像 "34 12"
    std::string out;
    out.reserve(bytes);
    for (int i = 0; i + 1 < bytes; i += 2) {
        out.push_back(be[static_cast<std::size_t>(i) + 1]);
        out.push_back(be[static_cast<std::size_t>(i)]);
    }
    if ((bytes % 2) != 0)  // 奇数尾字节按原样带（组态 half-word 长度时可见）
        out.push_back(be[static_cast<std::size_t>(bytes - 1)]);
    return out;
}

std::string Native2Big(const unsigned char* src, int n) {
    std::string out;
    out.reserve(n);
    for (int i = 0; i + 1 < n; i += 2) {
        out.push_back(static_cast<char>(src[i + 1]));
        out.push_back(static_cast<char>(src[i]));
    }
    if ((n % 2) != 0)
        out.push_back(static_cast<char>(src[n - 1]));
    return out;
}

namespace {

// MBAP + PDU 组帧与解帧（TCP 主站/适配器共用）
std::string MbapFrame(std::uint16_t txn, std::uint8_t unit, const std::string& pdu) {
    std::string f;
    PutU16(f, txn);
    PutU16(f, 0);
    PutU16(f, static_cast<std::uint16_t>(pdu.size() + 1));   // + 单元号
    f.push_back(static_cast<char>(unit));
    f += pdu;
    return f;
}

// 从连接收一帧 MBAP；应答 PDU 回传（含功能码；解不开返回 false + msg）
bool MbapRecv(netsock::TcpClient& sock, int timeoutMs, std::string& pdu,
              std::string& msg) {
    std::string head;
    if (!sock.ReadN(7, head, timeoutMs) || head.size() < 7) {
        msg = sock.Err().empty() ? "MBAP 头超时" : sock.Err();
        return false;
    }
    const int len = U16(head, 4);
    if (len < 2 || len > 260) {
        msg = "MBAP 长度非法: " + std::to_string(len);
        return false;
    }
    std::string body;
    if (!sock.ReadN(static_cast<std::size_t>(len - 1), body, timeoutMs) ||
        body.size() < static_cast<std::size_t>(len - 1)) {
        msg = sock.Err().empty() ? "MBAP 体不完整" : sock.Err();
        return false;
    }
    // MBAP 头的第 7 字节就是单元号，length 计的是"单元号 + PDU"，
    // 所以头之后剩下的(length - 1)字节整个就是应答 PDU，不能再剥一个字节
    pdu = body;
    return !pdu.empty();
}

}  // namespace

// ===================== Modbus TCP 主站 =====================
ModbusTcpMaster::ModbusTcpMaster(const std::string& portId, RuntimeEngine& engine,
                                 std::vector<ladderapp::ResolvedDevice> links)
    : PollingMaster(portId, "modbus_tcp_master", engine, std::move(links)) {}

bool ModbusTcpMaster::Exchange(const ladderapp::ResolvedDevice& link,
                              NetDevChannels* chan, netsock::TcpClient& sock,
                              std::string& msg) {
    // ---- %Q -> 远端保持寄存器（FC16 写多寄存器）----
    if (link.outCount > 0) {
        const int words = WordCount(link.outCount);
        if (words > 0 && words <= kMaxWriteRegs) {
            std::string outBytes;
            if (chan != nullptr)
                chan->ReadOutBytes(0, words * 2, outBytes);   // 通道即本设备段，段内 0 起
            else
                outBytes.assign(static_cast<std::size_t>(words) * 2, '\0');
            if (static_cast<int>(outBytes.size()) < words * 2)
                outBytes.resize(static_cast<std::size_t>(words) * 2, '\0');
            std::string pdu;
            pdu.push_back(static_cast<char>(0x10));
            PutU16(pdu, static_cast<std::uint16_t>(link.addr));
            PutU16(pdu, static_cast<std::uint16_t>(words));
            pdu.push_back(static_cast<char>(words * 2));
            pdu += Native2Big(reinterpret_cast<const unsigned char*>(outBytes.data()),
                              words * 2);
            if (!sock.Send(MbapFrame(NextMbapTxn(), static_cast<std::uint8_t>(link.unit),
                                     pdu)) ||
                !MbapRecv(sock, link.timeoutMs, pdu, msg)) {
                msg = "写 FC16: " + msg;
                return false;
            }
            if (pdu.empty() || (static_cast<unsigned char>(pdu[0]) & 0x80) != 0) {
                msg = "写 FC16 被从站拒绝（异常码 " +
                      std::to_string(pdu.size() > 1 ? static_cast<unsigned char>(pdu[1]) : 0) +
                      "）";
                return false;
            }
        }
    }
    // ---- 远端输入寄存器（FC04 读）-> %I ----
    if (link.inCount > 0) {
        const int words = WordCount(link.inCount);
        if (words > 0 && words <= kMaxReadRegs) {
            std::string pdu;
            pdu.push_back(static_cast<char>(0x04));
            PutU16(pdu, static_cast<std::uint16_t>(link.addr));
            PutU16(pdu, static_cast<std::uint16_t>(words));
            if (!sock.Send(MbapFrame(NextMbapTxn(), static_cast<std::uint8_t>(link.unit),
                                     pdu)) ||
                !MbapRecv(sock, link.timeoutMs, pdu, msg)) {
                msg = "读 FC04: " + msg;
                return false;
            }
            if (pdu.empty() || (static_cast<unsigned char>(pdu[0]) & 0x80) != 0) {
                msg = "读 FC04 被从站拒绝（异常码 " +
                      std::to_string(pdu.size() > 1 ? static_cast<unsigned char>(pdu[1]) : 0) +
                      "）";
                return false;
            }
            if (pdu.size() < 2) {
                msg = "FC04 应答过短";
                return false;
            }
            const int bc = static_cast<unsigned char>(pdu[1]);
            if (bc != words * 2 || pdu.size() < 2u + static_cast<std::size_t>(bc)) {
                msg = "FC04 应答字节数 " + std::to_string(bc) + " != 组态 " +
                      std::to_string(words * 2);
                return false;
            }
            const std::string native = Big2Native(pdu.substr(2), bc);
            if (chan != nullptr) chan->WriteInBytes(0, native);
        }
    }
    return true;
}

// ===================== Modbus RTU 主站 =====================
ModbusRtuMaster::ModbusRtuMaster(const std::string& portId, RuntimeEngine& engine,
                                 std::vector<ladderapp::ResolvedDevice> links)
    : NetworkDriver(portId, "modbus_master", engine), links_(std::move(links)) {}

bool ModbusRtuMaster::Start(std::string& err) {
    if (running_.load(std::memory_order_relaxed)) return true;
    if (links_.empty()) {
        err = "modbus_master[" + portId_ + "]: 没有可轮询的设备";
        return false;
    }
    const ladderapp::ResolvedDevice& l0 = links_.front();
    std::string why;
    h_ = serialport::Open(l0.portId, l0.baud, l0.parity, l0.dataBits, l0.stopBits, why);
    if (h_ == INVALID_HANDLE_VALUE) {
        err = "modbus_master[" + portId_ + "]: " + why;
        return false;
    }
    okCnt_.assign(links_.size(), 0);
    failCnt_.assign(links_.size(), 0);
    lastErr_.assign(links_.size(), {});
    running_.store(true);
    thread_ = std::thread(&ModbusRtuMaster::Loop, this);
    Log("modbus_master 已启动 [" + portId_ + "] " + std::to_string(links_.size()) +
        " 个从站 " + std::to_string(l0.baud) + "bps");
    return true;
}

void ModbusRtuMaster::Stop() {
    if (!running_.exchange(false)) return;
    if (thread_.joinable()) thread_.join();
    if (h_ != INVALID_HANDLE_VALUE) {
        serialport::Close(h_);
        h_ = INVALID_HANDLE_VALUE;
    }
}

bool ModbusRtuMaster::Running() const { return running_.load(std::memory_order_relaxed); }

std::string ModbusRtuMaster::Status() const {
    std::string s = "modbus_master@" + portId_ + ": " + std::to_string(links_.size()) +
                    " 从站" + (h_ != INVALID_HANDLE_VALUE ? "（口已开）" : "（口未开）");
    for (std::size_t i = 0; i < links_.size(); ++i) {
        s += " [";
        if (!links_[i].name.empty()) s += links_[i].name + " ";
        s += "unit" + std::to_string(links_[i].unit);
        s += " ok=" + std::to_string(i < okCnt_.size() ? okCnt_[i] : 0);
        s += "/fail=" + std::to_string(i < failCnt_.size() ? failCnt_[i] : 0);
        if (i < lastErr_.size() && !lastErr_[i].empty()) s += " " + lastErr_[i];
        s += "]";
    }
    return s;
}

bool ModbusRtuMaster::Transact(const ladderapp::ResolvedDevice& link,
                              const std::string& req, std::string& rs,
                              std::string& msg) {
    std::string frame(req);
    AppendCrc(frame);
    if (!serialport::Write(h_, frame.data(), frame.size())) {
        msg = "串口写失败";
        return false;
    }
    // 帧间隔：RTU 从站要求请求之间至少 3.5 字符的静默，工程侧用帧间隔参数兜底
    const int gap = link.interFrameDelayMs > 0 ? link.interFrameDelayMs : 5;
    if (!serialport::ReadFrame(h_, rs, gap, link.responseTimeoutMs)) {
        msg = "串口无应答（" + std::to_string(link.responseTimeoutMs) + "ms）";
        return false;
    }
    if (rs.size() < 4) {
        msg = "应答过短: " + std::to_string(rs.size()) + " 字节";
        return false;
    }
    const std::uint16_t crc = MbCrc16(
        reinterpret_cast<const unsigned char*>(rs.data()), rs.size() - 2);
    const std::uint16_t got = static_cast<std::uint16_t>(
        static_cast<unsigned char>(rs[rs.size() - 2]) |
        (static_cast<unsigned char>(rs[rs.size() - 1]) << 8));
    if (crc != got) {
        msg = "CRC 不符";
        return false;
    }
    if (static_cast<unsigned char>(rs[0]) != link.unit) {
        msg = "应答单元号 " + std::to_string(static_cast<unsigned char>(rs[0])) +
              " != 请求 " + std::to_string(link.unit);
        return false;
    }
    return true;
}

void ModbusRtuMaster::Loop() {
    std::vector<std::chrono::steady_clock::time_point> next(
        links_.size(), std::chrono::steady_clock::time_point{});
    while (running_.load(std::memory_order_relaxed)) {
        for (std::size_t i = 0; i < links_.size(); ++i) {
            if (!running_.load(std::memory_order_relaxed)) break;
            std::string msg;
            if (!Exchange(links_[i], msg)) {
                ++failCnt_[i];
                lastErr_[i] = msg;
            }
        }
        // 一个扫描内全部代价在这里；每链路节拍由各自 pollMs 决定（朴素串行，
        // 一条串口本来也只能一次问一个）
        std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
}

bool ModbusRtuMaster::Exchange(const ladderapp::ResolvedDevice& link, std::string& msg) {
    // 通道与 link 同序：chans_ 由 SetChannels 灌入（NetworkManager::Setup）
    NetDevChannels* chan = chans_.size() > 0 ? nullptr : nullptr;
    // 反查索引：links_ 是 NetworkManager 登记的同一 vector，指针地址可反查
    // （同一 vector 不会被拷贝），比传下标进 loop 更省脑筋
    std::size_t idx = links_.size();
    for (std::size_t k = 0; k < links_.size(); ++k)
        if (&links_[k] == &link) { idx = k; break; }
    if (idx < chans_.size()) chan = chans_[idx];
    if (chan == nullptr) return true;   // 无过程数据绑定的链路：不轮询

    const auto now = std::chrono::steady_clock::now();
    if (nextDue_.size() != links_.size()) nextDue_.assign(links_.size(), {});
    if (link.pollMs > 0 && now < nextDue_[idx]) return true;
    nextDue_[idx] = now + std::chrono::milliseconds(link.pollMs > 0 ? link.pollMs : 1);

    if (link.outCount > 0) {
        const int words = WordCount(link.outCount);
        if (words > 0 && words <= kMaxWriteRegs) {
            std::string outBytes;
            chan->ReadOutBytes(0, words * 2, outBytes);   // 通道即本设备段，段内 0 起
            if (static_cast<int>(outBytes.size()) < words * 2)
                outBytes.resize(static_cast<std::size_t>(words) * 2, '\0');
            std::string pdu;
            pdu.push_back(static_cast<char>(link.unit));
            pdu.push_back(0x10);
            PutU16(pdu, static_cast<std::uint16_t>(link.addr));
            PutU16(pdu, static_cast<std::uint16_t>(words));
            pdu.push_back(static_cast<char>(words * 2));
            pdu += Native2Big(reinterpret_cast<const unsigned char*>(outBytes.data()),
                              words * 2);
            std::string rs;
            if (!Transact(link, pdu, rs, msg)) return false;
            if (rs.size() < 2 || (static_cast<unsigned char>(rs[1]) & 0x80) != 0) {
                msg = "写 FC16 被从站拒绝";
                return false;
            }
        }
    }
    if (link.inCount > 0) {
        const int words = WordCount(link.inCount);
        if (words > 0 && words <= kMaxReadRegs) {
            std::string pdu;
            pdu.push_back(static_cast<char>(link.unit));
            pdu.push_back(0x04);
            PutU16(pdu, static_cast<std::uint16_t>(link.addr));
            PutU16(pdu, static_cast<std::uint16_t>(words));
            std::string rs;
            if (!Transact(link, pdu, rs, msg)) return false;
            if (rs.size() < 3 || (static_cast<unsigned char>(rs[1]) & 0x80) != 0) {
                msg = "读 FC04 被从站拒绝";
                return false;
            }
            const int bc = static_cast<unsigned char>(rs[2]);
            if (bc != words * 2 || static_cast<int>(rs.size()) < 3 + bc) {
                msg = "FC04 应答长度不符";
                return false;
            }
            chan->WriteInBytes(0, Big2Native(rs.substr(3), bc));
        }
    }
    return true;
}

// ===================== Modbus RTU 从站 =====================
ModbusRtuSlave::ModbusRtuSlave(const std::string& portId, RuntimeEngine& engine,
                               const ladderapp::ResolvedDevice& link,
                               NetDevChannels* chan)
    : NetworkDriver(portId, "modbus_slave", engine), link_(link), chan_(chan) {}

bool ModbusRtuSlave::Start(std::string& err) {
    if (running_.load(std::memory_order_relaxed)) return true;
    std::string why;
    h_ = serialport::Open(portId_, link_.baud, link_.parity, link_.dataBits,
                          link_.stopBits, why);
    if (h_ == INVALID_HANDLE_VALUE) {
        err = "modbus_slave[" + portId_ + "]: " + why;
        return false;
    }
    running_.store(true);
    thread_ = std::thread(&ModbusRtuSlave::Loop, this);
    Log("modbus_slave 已启动 [" + portId_ + "] unit=" + std::to_string(link_.unit) +
        " " + std::to_string(link_.baud) + "bps");
    return true;
}

void ModbusRtuSlave::Stop() {
    if (!running_.exchange(false)) return;
    if (thread_.joinable()) thread_.join();
}

bool ModbusRtuSlave::Running() const { return running_.load(std::memory_order_relaxed); }

std::string ModbusRtuSlave::Status() const {
    std::string s = "modbus_slave@" + portId_ + ": unit=" + std::to_string(link_.unit);
    if (chan_ != nullptr)
        s += " 输入 " + std::to_string(chan_->InputBytes()) + "B/输出 " +
             std::to_string(chan_->OutputBytes()) + "B";
    else
        s += "（未绑过程数据）";
    return s;
}

void ModbusRtuSlave::Loop() {
    while (running_.load(std::memory_order_relaxed)) {
        std::string req;
        const int gap = link_.interFrameDelayMs > 0 ? link_.interFrameDelayMs : 5;
        if (!serialport::ReadFrame(h_, req, gap, 200)) continue;   // 2s 无帧 = 没主站在问
        const int crcOk = static_cast<int>(req.size()) >= 6 &&
            MbCrc16(reinterpret_cast<const unsigned char*>(req.data()),
                    req.size() - 2) ==
                static_cast<std::uint16_t>(
                    static_cast<unsigned char>(req[req.size() - 2]) |
                    (static_cast<unsigned char>(req[req.size() - 1]) << 8));
        if (!crcOk) continue;
        std::string diag;
        const std::string ack = HandleFrame(req, diag);
        if (!ack.empty()) serialport::Write(h_, ack.data(), ack.size());
        else if (!diag.empty()) Log("modbus_slave[" + portId_ + "]: " + diag);
    }
}

std::string ModbusRtuSlave::HandleFrame(const std::string& req, std::string& diag) {
    if (req.size() < 6) {
        diag = "帧过短";
        return {};
    }
    // 单元号不匹配：不回帧（让对端主站超时，符合 Modbus 单从站多主站的惯例）
    const std::uint8_t unit = static_cast<unsigned char>(req[0]);
    if (unit != link_.unit) return {};
    const std::uint8_t func = static_cast<unsigned char>(req[1]);
    if (chan_ == nullptr) {
        diag = "未绑定过程数据，无法应答";
        return {};
    }
    const int inB = static_cast<int>(chan_->InputBytes());
    const int outB = static_cast<int>(chan_->OutputBytes());

    std::string pdu;
    auto reply = [&pdu](std::uint8_t f, std::uint8_t ex) {
        pdu = ErrReply(f, ex);
    };

    switch (func) {
    case 0x01:   // 读线圈 -> %Q
    case 0x02: { // 读离散输入 -> %I
        if (req.size() < 10) return reply(func, kExIllegalValue), pdu;
        const int addr = U16(req, 2), qty = U16(req, 4);
        if (qty < 1 || qty > kMaxReadBits) return reply(func, kExIllegalValue), pdu;
        const int total = (func == 0x01 ? outB : inB) * 8;
        if (addr + qty > total) return reply(func, kExIllegalAddr), pdu;
        // 位值一次性取到本地缓冲：%Q 走字节读，%I 走按位读（通道正/反两向接口
        // 不同形，这里各有一次转换，之后统一按位组织响应）
        std::string val(static_cast<std::size_t>((total + 7) / 8), '\0');
        if (func == 0x01) {
            std::string bytes;
            chan_->ReadOutBytes(0, outB, bytes);
            if (static_cast<int>(bytes.size()) == outB) val = bytes;
        } else {
            for (int b = 0; b < total; ++b)
                if (chan_->ReadInputBit(static_cast<std::size_t>(b)))
                    PutBit(reinterpret_cast<unsigned char*>(&val[0]), b, true);
        }
        const int payBytes = (qty + 7) / 8;
        pdu.clear();
        pdu.push_back(static_cast<char>(func));
        pdu.push_back(static_cast<char>(payBytes));
        pdu.append(static_cast<std::size_t>(payBytes), '\0');
        for (int b = 0; b < qty; ++b)
            if (BitAt(reinterpret_cast<const unsigned char*>(val.data()), addr + b))
                PutBit(reinterpret_cast<unsigned char*>(&pdu[2]), b, true);
        return pdu;
    }
    case 0x04: { // 读输入寄存器 -> %I 字
        if (req.size() < 10) return reply(func, kExIllegalValue), pdu;
        const int addr = U16(req, 2), qty = U16(req, 4);
        if (qty < 1 || qty > kMaxReadRegs) return reply(func, kExIllegalValue), pdu;
        if (addr + qty > inB / 2) return reply(func, kExIllegalAddr), pdu;
        std::string val;
        // %I 按位拼字节（通道内部是字节数组）
        val.assign(static_cast<std::size_t>(inB), '\0');
        for (int b = 0; b < inB * 8; ++b)
            if (chan_->ReadInputBit(static_cast<std::size_t>(b)))
                PutBit(reinterpret_cast<unsigned char*>(&val[0]), b, true);
        pdu.clear();
        pdu.push_back(static_cast<char>(func));
        pdu.push_back(static_cast<char>(qty * 2));
        for (int w = 0; w < qty; ++w) {
            const int b0 = addr * 2 + w * 2;
            pdu.push_back(val[static_cast<std::size_t>(b0) + 1]);
            pdu.push_back(val[static_cast<std::size_t>(b0)]);
        }
        return pdu;
    }
    case 0x05: { // 写单线圈 -> %Q
        if (req.size() < 10) return reply(func, kExIllegalValue), pdu;
        const int addr = U16(req, 2);
        const int val = U16(req, 4);
        if (addr >= outB * 8) return reply(func, kExIllegalAddr), pdu;
        std::string cur;
        chan_->ReadOutBytes(0, outB, cur);
        PutBit(reinterpret_cast<unsigned char*>(&cur[0]), addr, val == 0xFF00);
        // 逐位写回（Wi/eOutputBit 是通道接口）
        for (int b = 0; b < outB * 8; ++b)
            chan_->WriteOutputBit(static_cast<std::size_t>(b),
                                  BitAt(reinterpret_cast<const unsigned char*>(cur.data()), b));
        pdu.clear();
        pdu.push_back(static_cast<char>(func));
        pdu += req.substr(2, 4);   // 回显 addr + value
        return pdu;
    }
    case 0x06: { // 写单寄存器 -> %Q
        if (req.size() < 10) return reply(func, kExIllegalValue), pdu;
        const int addr = U16(req, 2), val = U16(req, 4);
        if (addr >= outB / 2) return reply(func, kExIllegalAddr), pdu;
        std::string cur;
        chan_->ReadOutBytes(0, outB, cur);
        cur[static_cast<std::size_t>(addr) * 2] = static_cast<char>(val & 0xFF);
        cur[static_cast<std::size_t>(addr) * 2 + 1] = static_cast<char>((val >> 8) & 0xFF);
        for (int b = 0; b < outB * 8; ++b)
            chan_->WriteOutputBit(static_cast<std::size_t>(b),
                                  BitAt(reinterpret_cast<const unsigned char*>(cur.data()), b));
        pdu.clear();
        pdu.push_back(static_cast<char>(func));
        pdu += req.substr(2, 4);
        return pdu;
    }
    default:
        diag = "不支持的功能码 " + std::to_string(func);
        return {};
    }
}

// ===================== Modbus TCP 从站 =====================
ModbusTcpSlave::ModbusTcpSlave(const std::string& portId, RuntimeEngine& engine,
                               const ladderapp::ResolvedDevice& link)
    : NetworkDriver(portId, "modbus_tcp_slave", engine),
      port_(static_cast<std::uint16_t>(link.tcpPort)) {}

bool ModbusTcpSlave::Start(std::string& err) {
    if (Running()) return true;
    srv_ = std::make_unique<ModbusServer>(engine_);
    if (!srv_->Start(port_, err)) {
        Log("modbus_tcp_slave[" + portId_ + "] " + err);
        srv_.reset();
        return false;
    }
    Log("modbus_tcp_slave 已启动 [" + portId_ + "] :" + std::to_string(srv_->Port()));
    return true;
}

void ModbusTcpSlave::Stop() {
    if (srv_) srv_->Stop();
    srv_.reset();
}

bool ModbusTcpSlave::Running() const { return srv_ != nullptr && srv_->Running(); }

std::string ModbusTcpSlave::Status() const {
    if (srv_ == nullptr) return "modbus_tcp_slave@" + portId_ + ": 未启动";
    return "modbus_tcp_slave@" + portId_ + " :" + std::to_string(srv_->Port()) +
           (srv_->Running() ? "（监听中）" : "（已停止）");
}

}  // namespace rt
}  // namespace ladderapp
