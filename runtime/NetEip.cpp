// EtherNet/IP（CIP）驱动实现，见 NetEip.h。
//
// ============ 帧格式（多字节字段一律大端：CIP 是网络字节序）============
// 24 字节封装头（字段偏移逐字节注释，别当成一堆魔数）：
//   +0  UINT  command       命令字（RegisterSession / SendRRData / ...）
//   +2  UINT  length        头之后的数据段字节数
//   +4  UDINT session       会话句柄（0 = 尚未注册会话）
//   +8  UDINT status        封装层状态码（0 = 成功；0x68 = 会话句柄无效）
//   +12 8 字节 context      发送方上下文，对端原样回显（认出"应答我这一帧"）
//   +20 UDINT options       选项，规范要求 0
// SendRRData 数据段 = interface handle(4) + timeout(2) + 公共分组格式（CPF）
// 项序列；本驱动固定用两项：空地址项(0x0000, len 0) + 未连接数据项(0x00B2)，
// CIP 请求/应答 PDU 装在后一项里。
// CIP 请求 PDU = service(1) + 路径字数(1) + 路径（每段 2 字节对齐）+ 请求数据；
// CIP 应答 PDU = service|0x80(1) + 保留 0(1) + general status(1) + 附加状态
// 字数(1) + 附加状态（每字 2 字节）+ 应答数据。
// ======================================================================
//
// 取舍（为什么只有显式报文、没有 Class 1 隐式 I/O 连接）：隐式连接要用 UDP
// 的 I/O 通道跑生产/消费报文，还要维护序列号、RPI 超时、丢失连接回退，工程量
// 翻一倍；而"显式 Get/Set_Attribute_Single 读汇编实例"这条路，RSLinx、
// KEPware、CODESYS、三菱/欧姆龙的 EIP 适配器都收，上位机与多数 PLC 的 EIP
// 堆栈也能配，先把可互操作的半边做实。
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif

#include "NetEip.h"

#include <chrono>

namespace ladderapp {
namespace rt {

namespace {

// ---- 封装头字段偏移（CIP 卷2 第2章，encapsulation header）----
constexpr std::size_t kCmdOff = 0;
constexpr std::size_t kLenOff = 2;
constexpr std::size_t kSessionOff = 4;
constexpr std::size_t kStatusOff = 8;
constexpr std::size_t kContextOff = 12;
constexpr std::size_t kOptionsOff = 20;

// ---- 封装命令（0x0063 在规范里是 ListInterfaces，见 OnFrame 的别名说明）----
constexpr std::uint16_t kCmdListInterfaces = 0x0063;
constexpr std::uint16_t kCmdUnregisterAlias = 0x0067;   // 本工程口径的会话注销命令号

// ---- 封装层状态码 ----
constexpr std::uint32_t kEncapStatusOk = 0x00000000;
constexpr std::uint32_t kEncapStatusBadCmd = 0x00000001;     // 命令不认识
constexpr std::uint32_t kEncapStatusNoMemory = 0x00000002;   // 内存不够（会话表满）
constexpr std::uint32_t kEncapStatusBadData = 0x00000003;    // 数据段格式错
constexpr std::uint32_t kEncapStatusBadSession = 0x00000068; // 会话句柄未注册
constexpr std::uint32_t kEncapStatusBadVersion = 0x00000069; // 协议版本不支持

// ---- CIP service / 状态码（未在头文件里露出的那一半）----
constexpr std::uint8_t kSvcForwardClose = 0x4E;
constexpr std::uint8_t kSvcForwardOpen = 0x54;
constexpr std::uint8_t kSvcLargeForwardOpen = 0x5B;
constexpr std::uint8_t kCipStatusResourceUnavailable = 0x02;
constexpr std::uint8_t kCipStatusPathSegmentError = 0x04;
constexpr std::uint8_t kCipStatusAttrNotSettable = 0x0E;
constexpr std::uint8_t kCipStatusAttrNotSupported = 0x14;
constexpr std::uint16_t kExtStatusNoConnType = 0x0114;   // Class 1：连接类型不支持
constexpr std::uint16_t kItemNullAddress = 0x0000;      // 地址项：空地址
constexpr std::uint16_t kItemUnconnectedData = 0x00B2;  // 数据项：未连接显式数据

// ---- 逻辑段首字节：8/16 位值 × 类/实例/属性（编解码两侧同一套常量）----
// 0x20/0x21 = 类段（8/16 位）、0x24/0x25 = 实例段、0x30/0x31 = 属性段。
// 段内只放一个值，路径按 16 位字计长（奇数补 0），属性段是"数据"=0x03。
constexpr unsigned char kSegClass8 = 0x20;
constexpr unsigned char kSegClass16 = 0x21;
constexpr unsigned char kSegInst8 = 0x24;
constexpr unsigned char kSegInst16 = 0x25;
constexpr unsigned char kSegAttr8 = 0x30;
constexpr unsigned char kSegAttr16 = 0x31;

// 会话表上限：一个控制器当目标设备不会有多少个并发主站，设上限只是防对端
// 恶意反复注册把 vector 撑爆
constexpr std::size_t kMaxSessions = 64;
// 每连接空闲多久没帧就收（配置工具可能连上后半天不说话，给 5 分钟）
constexpr int kConnIdleMs = 300000;

// ---- Identity 对象的固定值（运行时标识，写死不随工程变）----
constexpr std::uint16_t kIdentityVendorId = 0x2233;    // 内部自用 vendor id
constexpr std::uint16_t kIdentityDeviceType = 0x0010;  // 0x0010 = PLC
constexpr std::uint16_t kIdentityProductCode = 0x0E00;
constexpr std::uint16_t kIdentityStatus = 0x0000;      // 0 = 无故障
constexpr std::uint32_t kIdentitySerial = 0x00000001;
constexpr unsigned char kIdentityRevMajor = 1;
constexpr unsigned char kIdentityRevMinor = 0;
const char kIdentityProductName[] = "LadderRuntime";   // 控制器型号标识

// 大端读写（EIP 多字节字段全大端，与映像的小端无关）
std::uint16_t BeU16(const std::string& s, std::size_t off) {
    return static_cast<std::uint16_t>(
        (static_cast<unsigned char>(s[off]) << 8) |
        static_cast<unsigned char>(s[off + 1]));
}

std::uint32_t BeU32(const std::string& s, std::size_t off) {
    return (static_cast<std::uint32_t>(static_cast<unsigned char>(s[off])) << 24) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(s[off + 1])) << 16) |
           (static_cast<std::uint32_t>(static_cast<unsigned char>(s[off + 2])) << 8) |
           static_cast<std::uint32_t>(static_cast<unsigned char>(s[off + 3]));
}

void PutBe16(std::string& s, std::uint16_t v) {
    s.push_back(static_cast<char>((v >> 8) & 0xFF));
    s.push_back(static_cast<char>(v & 0xFF));
}

void PutBe32(std::string& s, std::uint32_t v) {
    s.push_back(static_cast<char>((v >> 24) & 0xFF));
    s.push_back(static_cast<char>((v >> 16) & 0xFF));
    s.push_back(static_cast<char>((v >> 8) & 0xFF));
    s.push_back(static_cast<char>(v & 0xFF));
}

// 状态码按十六进制文本化（EIP 文档与抓包里都是十六进制，日志对齐才好查）
std::string Hex(std::uint32_t v) {
    static const char kDigit[] = "0123456789ABCDEF";
    std::string s = "0x";
    bool leading = true;
    for (int shift = 28; shift >= 0; shift -= 4) {
        const unsigned nib = (v >> shift) & 0xF;
        if (nib != 0) leading = false;
        if (!leading || shift == 0) s.push_back(kDigit[nib]);
    }
    return s;
}

// 位操作（映像字节内 LSB 在前，与 NetModbus 的用法一致）
bool BitAt(const unsigned char* p, std::size_t idx) {
    return (p[idx / 8] & (1u << (idx % 8))) != 0;
}

void PutBit(unsigned char* p, std::size_t idx, bool v) {
    const unsigned char mask = static_cast<unsigned char>(1u << (idx % 8));
    p[idx / 8] = static_cast<unsigned char>(v ? (p[idx / 8] | mask) : (p[idx / 8] & ~mask));
}

// 汇编实例号：组态 aux 为 0 时按默认 100（0 不是合法的 CIP 实例号）
std::uint16_t AssemblyInstanceNo(const ladderapp::ResolvedDevice& link) {
    return link.aux > 0 && link.aux <= 0xFFFF
               ? static_cast<std::uint16_t>(link.aux)
               : kEipDefaultAssembly;
}

// 补属性段（汇编的属性恒 3 = 数据）；调用方先拼 EipAssemblyPath 的类/实例段
void AppendAttrSegment(std::string& path, std::uint16_t attr) {
    if (attr <= 0xFF) {
        path.push_back(static_cast<char>(kSegAttr8));
        path.push_back(static_cast<char>(attr));
    } else {
        path.push_back(static_cast<char>(kSegAttr16));
        PutBe16(path, attr);
    }
}

// CIP 应答 PDU（调用方给 service 与 general status；status 非 0 时带 1 个
// 扩展状态字，成功时不带）
std::string CipReply(std::uint8_t service, std::uint8_t status, std::uint16_t extStatus,
                     const std::string& data) {
    std::string p;
    p.push_back(static_cast<char>(static_cast<std::uint8_t>(service | 0x80)));
    p.push_back(0);                       // 保留字节，规范固定 0
    p.push_back(static_cast<char>(status));
    if (status == kCipStatusOk) {
        p.push_back(0);                   // 附加状态字数 0
    } else {
        p.push_back(1);                   // 附加状态字数 1
        PutBe16(p, extStatus);            // 失败的具体原因
    }
    p += data;                            // 应答数据（读属性 = 属性值）
    return p;
}

// 拆 SendRRData 数据段：interface handle(4) + timeout(2) + CPF 项序列，
// 取未连接数据项(0x00B2)里的 CIP PDU（未连接显式报文的唯一承载项）
bool UnwrapRrData(const std::string& body, std::string& pdu, std::string& msg) {
    pdu.clear();
    if (body.size() < 6) {
        msg = "SendRRData 数据段过短（" + std::to_string(body.size()) + " 字节）";
        return false;
    }
    std::size_t p = 6;   // 跳过 interface handle + timeout
    while (p + 4 <= body.size()) {
        const std::uint16_t type = BeU16(body, p);
        const std::uint16_t len = BeU16(body, p + 2);
        p += 4;
        if (p + static_cast<std::size_t>(len) > body.size()) {
            msg = "CPF 项长度越界（项长 " + std::to_string(len) + "）";
            return false;
        }
        if (type == kItemUnconnectedData && pdu.empty())
            pdu = body.substr(p, len);
        p += static_cast<std::size_t>(len);
    }
    if (pdu.empty()) {
        msg = "SendRRData 里没有未连接数据项(0x00B2)";
        return false;
    }
    return true;
}

// 解逻辑段路径（本驱动自己编码的那套常量）。只认 8/16 位的 类-实例-属性
// 段；端口段、符号段、电子钥匙段一律按"路径段错误"拒 —— 先按最小可用集收敛，
// 真需求出现再扩。
bool CipParsePath(const std::string& path, std::uint16_t& cls, std::uint16_t& inst,
                  std::uint16_t& attr, bool& hasInst, bool& hasAttr, std::string& msg) {
    cls = 0;
    inst = 0;
    attr = 0;
    hasInst = false;
    hasAttr = false;
    msg.clear();
    if (path.empty()) {
        msg = "路径为空";
        return false;
    }
    std::size_t p = 0;
    while (p < path.size()) {
        const unsigned char seg = static_cast<unsigned char>(path[p]);
        bool wide = false;   // 16 位值段 = true，8 位值段 = false
        if (seg == kSegClass8 || seg == kSegClass16) {
            wide = (seg == kSegClass16);
        } else if (seg == kSegInst8 || seg == kSegInst16) {
            wide = (seg == kSegInst16);
        } else if (seg == kSegAttr8 || seg == kSegAttr16) {
            wide = (seg == kSegAttr16);
        } else {
            msg = "不支持的路径段首字节 " + Hex(seg);
            return false;
        }
        const std::size_t need = p + 1 + (wide ? 2 : 1);
        if (need > path.size()) {
            msg = "路径段值越界（偏移 " + std::to_string(p) + "）";
            return false;
        }
        const std::uint16_t v = wide ? BeU16(path, p + 1)
                                     : static_cast<std::uint16_t>(
                                           static_cast<unsigned char>(path[p + 1]));
        if (seg == kSegClass8 || seg == kSegClass16) {
            cls = v;
        } else if (seg == kSegInst8 || seg == kSegInst16) {
            inst = v;
            hasInst = true;
        } else {
            attr = v;
            hasAttr = true;
        }
        p = need;
    }
    return true;
}

// Identity 对象的属性值（属性编号按 CIP 对象库定义，写死为运行时标识）
std::string IdentityAttr(std::uint16_t attr, bool& ok) {
    std::string v;
    switch (attr) {
    case 1:                                   // Vendor ID
        PutBe16(v, kIdentityVendorId);
        break;
    case 2:                                   // Device Type
        PutBe16(v, kIdentityDeviceType);
        break;
    case 3:                                   // Product Code
        PutBe16(v, kIdentityProductCode);
        break;
    case 4:                                   // Revision：主版本 + 次版本各 1 字节
        v.push_back(static_cast<char>(kIdentityRevMajor));
        v.push_back(static_cast<char>(kIdentityRevMinor));
        break;
    case 5:                                   // Status
        PutBe16(v, kIdentityStatus);
        break;
    case 6:                                   // Serial Number
        PutBe32(v, kIdentitySerial);
        break;
    case 7: {                                 // Product Name：短字符串（长度字节 + ASCII）
        const std::size_t n = sizeof(kIdentityProductName) - 1;
        v.push_back(static_cast<char>(n > 32 ? 32 : n));
        v.append(kIdentityProductName, n > 32 ? 32 : n);
        break;
    }
    default:
        ok = false;
        return {};
    }
    ok = true;
    return v;
}

// ListIdentity 应答数据段 = 条目数(UINT，1 条) + 条目。条目字段顺序按 CIP 卷2
// List Identity Reply：封装版本(UINT) + Socket 地址(16 字节：协议族 2 + 端口
// 2 + IP 4 + 保留 8) + Vendor/Type/Code/Revision/Status/Serial + 产品名
// (长度字节 + ASCII≤32) + State。
std::string IdentityItems() {
    std::string item;
    PutBe16(item, 0x0001);      // 封装协议版本 1
    PutBe16(item, 0x0002);      // sin_family = AF_INET
    PutBe16(item, kEipPort);    // 端口（大端）
    PutBe32(item, 0);           // IP 地址：0.0.0.0（TCP 连接的真实本端地址可
                                // getsockname 拿到，诊断场景不必较真）
    item.append(8, '\0');       // 保留 8 字节，规范要求 0
    PutBe16(item, kIdentityVendorId);
    PutBe16(item, kIdentityDeviceType);
    PutBe16(item, kIdentityProductCode);
    item.push_back(static_cast<char>(kIdentityRevMajor));
    item.push_back(static_cast<char>(kIdentityRevMinor));
    PutBe16(item, kIdentityStatus);
    PutBe32(item, kIdentitySerial);
    {
        const std::size_t n = sizeof(kIdentityProductName) - 1;
        item.push_back(static_cast<char>(n > 32 ? 32 : n));
        item.append(kIdentityProductName, n > 32 ? 32 : n);
    }
    item.push_back(0);          // State：0 = 非配置/默认

    std::string body;
    PutBe16(body, 1);                          // 条目数 = 1
    PutBe16(body, 0x000C);                     // 条目类型：Common Identity Object
    PutBe16(body, static_cast<std::uint16_t>(item.size()));   // 条目长度
    body += item;
    return body;
}

// 通用封装帧。context 由调用方给定：应答必须回显请求的 8 字节上下文（主站靠
// 它认出"这是我那一帧的应答"），不能用 EipEncapHeader 那种单调计数器。
std::string EncapFrame(std::uint16_t cmd, std::uint32_t sessionHandle,
                       const char* context8, std::uint32_t status,
                       const std::string& body) {
    std::string f;
    f.reserve(kEipEncapHeaderLen + body.size());
    PutBe16(f, cmd);                                       // +0 命令字
    PutBe16(f, static_cast<std::uint16_t>(body.size()));   // +2 数据段长度
    PutBe32(f, sessionHandle);                             // +4 会话句柄
    PutBe32(f, status);                                    // +8 封装层状态
    f.append(context8, 8);                                 // +12 回显上下文
    PutBe32(f, 0);                                         // +20 options 恒 0
    f += body;
    return f;
}

// 主站侧收发件：收正好一个封装帧（头 + 长度字段声明的数据段）。
// 不用 NetSock 的 ReadN：它只有单次超时、对端半帧停发时读循环会一直空转，
// 这里按总时限自己攒，超时即整帧丢弃（协议上一帧没收完，留着只会污染下一轮）。
bool ReadExact(netsock::TcpClient& sock, std::size_t n, int timeoutMs, std::string& out) {
    out.clear();
    if (n == 0) return true;
    const auto deadline =
        std::chrono::steady_clock::now() +
        std::chrono::milliseconds(timeoutMs > 0 ? timeoutMs : 1);
    while (out.size() < n) {
        const auto left = std::chrono::duration_cast<std::chrono::milliseconds>(
                              deadline - std::chrono::steady_clock::now()).count();
        if (left <= 0) {
            out.clear();
            return false;
        }
        std::string chunk;
        if (!sock.ReadSome(chunk, static_cast<int>(left), n - out.size())) return false;
        out += chunk;
    }
    return true;
}

bool RecvEncap(netsock::TcpClient& sock, int timeoutMs, std::string& frame,
               std::string& msg) {
    frame.clear();
    std::string head;
    if (!ReadExact(sock, kEipEncapHeaderLen, timeoutMs, head)) {
        msg = "读封装头失败（超时/断链）";
        return false;
    }
    const std::uint16_t bodyLen = BeU16(head, kLenOff);
    std::string body;
    if (bodyLen > 0 && !ReadExact(sock, bodyLen, timeoutMs, body)) {
        msg = "EIP 数据段不完整（长度字段 " + std::to_string(bodyLen) + "）";
        return false;
    }
    frame = head + body;
    return true;
}

bool SendRecv(netsock::TcpClient& sock, const std::string& req, int timeoutMs,
              std::string& frame, std::string& msg) {
    frame.clear();
    if (!sock.Send(req)) {
        msg = "发送失败（" + sock.Err() + "）";
        return false;
    }
    return RecvEncap(sock, timeoutMs, frame, msg);
}

// 从站侧收发件：TcpListener 给的是 accept 来的裸句柄，netsock::TcpClient 只
// 会自己 connect、不能收养，连接线程只能自己 recv/send（只搬字节，协议语义
// 不在这里）。失败一律返回 false 由调用方结束连接，socket 的关闭权在
// 监听件（TcpListener 或兜底件）的连接线程包装里，这里不碰。失败时 out 保留
// 已收到的部分字节，
// 调用方据此判断"残帧"（该记日志）还是"本来就没数据"（空闲超时，不用记）。
bool ConnReadN(std::uintptr_t sock, std::size_t n, std::string& out) {
    out.clear();
    if (n == 0) return true;
    std::string buf;
    while (out.size() < n) {
        buf.assign(n - out.size(), '\0');
        const int k = ::recv(static_cast<SOCKET>(sock), &buf[0],
                             static_cast<int>(n - out.size()), 0);
        if (k > 0) {
            out.append(buf.data(), static_cast<std::size_t>(k));
            continue;
        }
        return false;   // 0 = 对端关闭；-1 = 超时或错误，分类无谓，都收连接
    }
    return true;
}

bool ConnSend(std::uintptr_t sock, const std::string& bytes) {
    std::size_t sent = 0;
    while (sent < bytes.size()) {
        const int k = ::send(static_cast<SOCKET>(sock), bytes.data() + sent,
                             static_cast<int>(bytes.size() - sent), 0);
        if (k <= 0) return false;
        sent += static_cast<std::size_t>(k);
    }
    return true;
}

}  // namespace

// ---- 兜底监听：accept 循环 + 每连接一个线程 ----
// 为什么会有它：netsock::TcpListener（以及 TcpClient）在 NetSock.h 里只声明
// 了"删拷贝构造/拷贝赋值"、没有补默认构造，于是既不能当成员也不能
// make_unique（这同样让 NetworkDriver.cpp 的 std::vector<netsock::TcpClient>
// 编不过 —— NetSock.h 的漏声明，不是本驱动的用法问题）。本任务不许改别的
// 文件，于是照它的接口自带一个同语义实现兜底：Stop 幂等（关监听 -> join
// accept -> 断并 join 全部连接线程），socket 关闭权在连接线程包装里，驱动侧
// 只负责收发。NetSock.h 补上默认构造后，EipListener 自动切回真件，本类成为
// 死代码（不删：切回与否由编译期决定，留一份对照实现更稳）。
// 注意它必须在匿名命名空间之外定义：头文件按 ladderapp::rt::EipSockListener
// 前向声明了它（conditional_t 要用同一条声明链）。
class EipSockListener {
public:
    using ConnHandler = netsock::ConnHandler;
    static constexpr std::uintptr_t kInvalid = static_cast<std::uintptr_t>(~0);

    ~EipSockListener() { Stop(); }
    EipSockListener() = default;   // 别忘了这个：删了拷贝构造默认构造就没了（正是 NetSock.h 踩的坑）
    EipSockListener(const EipSockListener&) = delete;
    EipSockListener& operator=(const EipSockListener&) = delete;

    bool Start(std::uint16_t port, ConnHandler onConn, std::string& err);
    void Stop();   // 幂等
    bool Running() const { return running_.load(std::memory_order_relaxed); }
    std::uint16_t Port() const { return port_; }
    int ConnectionCount() const;

private:
    struct Conn {
        std::uintptr_t sock = kInvalid;
        std::string peer;
        std::thread thread;
        std::atomic<bool> finished{false};
    };

    void AcceptLoop();

    std::uintptr_t listenSock_ = kInvalid;
    std::uint16_t port_ = 0;
    std::atomic<bool> running_{false};
    std::thread acceptThread_;
    ConnHandler onConn_;
    mutable std::mutex connsMtx_;
    std::vector<std::shared_ptr<Conn>> conns_;
};

bool EipSockListener::Start(std::uint16_t port, ConnHandler onConn, std::string& err) {
    if (running_.load(std::memory_order_relaxed)) return true;
    if (port == 0) {
        err = "监听端口为 0";
        return false;
    }
    if (!netsock::Init(err)) return false;
    const SOCKET ls = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (ls == INVALID_SOCKET) {
        err = netsock::LastErr("socket");
        return false;
    }
    // 同 ModbusServer/NetSock：SO_EXCLUSIVEADDRUSE 防双实例抢同一个端口
    const BOOL exclusive = 1;
    ::setsockopt(ls, SOL_SOCKET, SO_EXCLUSIVEADDRUSE,
                 reinterpret_cast<const char*>(&exclusive), sizeof(exclusive));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = ::htons(port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(ls, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        err = "绑定端口 " + std::to_string(port) + " 失败：" + netsock::LastErr("bind");
        ::closesocket(ls);
        return false;
    }
    if (::listen(ls, 8) == SOCKET_ERROR) {
        err = netsock::LastErr("listen") + "（端口 " + std::to_string(port) + "）";
        ::closesocket(ls);
        return false;
    }
    sockaddr_in bound{};
    int blen = sizeof(bound);
    if (::getsockname(ls, reinterpret_cast<sockaddr*>(&bound), &blen) == 0)
        port_ = ::ntohs(bound.sin_port);
    else
        port_ = port;
    onConn_ = std::move(onConn);
    listenSock_ = static_cast<std::uintptr_t>(ls);
    running_.store(true);
    acceptThread_ = std::thread(&EipSockListener::AcceptLoop, this);
    return true;
}

void EipSockListener::Stop() {
    if (listenSock_ != kInvalid) {
        const SOCKET ls = static_cast<SOCKET>(listenSock_);
        listenSock_ = kInvalid;
        running_.store(false);
        ::shutdown(ls, SD_BOTH);
        ::closesocket(ls);
    } else {
        running_.store(false);
    }
    if (acceptThread_.joinable()) acceptThread_.join();
    {
        std::lock_guard<std::mutex> lk(connsMtx_);
        for (auto& c : conns_) {
            if (c->sock != kInvalid) {
                const SOCKET s = static_cast<SOCKET>(c->sock);
                c->sock = kInvalid;   // 关闭权转移，防双关
                ::shutdown(s, SD_BOTH);
                ::closesocket(s);
            }
        }
    }
    for (auto& c : conns_)
        if (c->thread.joinable()) c->thread.join();
    {
        std::lock_guard<std::mutex> lk(connsMtx_);
        conns_.clear();
    }
}

int EipSockListener::ConnectionCount() const {
    std::lock_guard<std::mutex> lk(connsMtx_);
    return static_cast<int>(conns_.size());
}

void EipSockListener::AcceptLoop() {
    const SOCKET ls = static_cast<SOCKET>(listenSock_);
    while (running_.load(std::memory_order_relaxed)) {
        sockaddr_in peerAddr{};
        int plen = sizeof(peerAddr);
        const SOCKET cs = ::accept(ls, reinterpret_cast<sockaddr*>(&peerAddr), &plen);
        if (cs == INVALID_SOCKET) {
            if (!running_.load(std::memory_order_relaxed)) break;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
            continue;
        }
        char ip[INET_ADDRSTRLEN] = {0};
        ::inet_ntop(AF_INET, &peerAddr.sin_addr, ip, sizeof(ip));
        auto conn = std::make_shared<Conn>();
        conn->sock = static_cast<std::uintptr_t>(cs);
        conn->peer = std::string(ip) + ":" + std::to_string(::ntohs(peerAddr.sin_port));
        {
            std::lock_guard<std::mutex> lk(connsMtx_);
            // 回收已结束的连接（finished 置位后才会被 join）
            for (auto it = conns_.begin(); it != conns_.end();) {
                if ((*it)->finished.load()) {
                    if ((*it)->thread.joinable()) (*it)->thread.join();
                    it = conns_.erase(it);
                } else {
                    ++it;
                }
            }
            conns_.push_back(conn);
        }
        if (!onConn_) {
            conn->finished.store(true);
            ::closesocket(cs);
            continue;
        }
        conn->thread = std::thread([this, conn] {
            const SOCKET s = static_cast<SOCKET>(conn->sock);
            auto done = [conn, s]() {
                if (conn->sock != kInvalid) {
                    ::shutdown(s, SD_BOTH);
                    ::closesocket(s);
                    conn->sock = kInvalid;
                }
                conn->finished.store(true);
            };
            try {
                onConn_(static_cast<std::uintptr_t>(conn->sock), conn->peer);
            } catch (...) {
                // 连接处理里抛出的异常只能吞：这里在连接线程里，没有上层能接
            }
            done();
        });
    }
}

// ===================== 纯函数 =====================
std::string EipEncapHeader(std::uint16_t cmd, std::uint16_t bodyLen,
                           std::uint32_t sessionHandle, std::uint8_t contextIndex) {
    std::string f;
    f.reserve(kEipEncapHeaderLen);
    PutBe16(f, cmd);                          // +0 命令字
    PutBe16(f, bodyLen);                      // +2 数据段字节数（调用方须与实发一致）
    PutBe32(f, sessionHandle);                // +4 会话句柄（0 = 尚未注册）
    PutBe32(f, kEncapStatusOk);               // +8 封装层状态：请求恒 0
    // +12 sender context（8 字节）：对端只原样回显，这里按索引生成一串单调值
    // （第 j 字节 = index*8+j，滚动到 256 归零），用途仅限抓包/日志里认出
    // "第几帧"，不承载语义 —— 帧配对靠"一问一答"的时序而非这个计数器
    for (int j = 0; j < 8; ++j)
        f.push_back(static_cast<char>((contextIndex * 8 + j) & 0xFF));
    PutBe32(f, 0);                            // +20 options：规范要求 0
    return f;
}

bool EipParseEncap(const std::string& frame, std::uint16_t& cmd,
                   std::uint32_t& sessionHandle, std::string& body, std::string& err) {
    body.clear();
    cmd = 0;
    sessionHandle = 0;
    err.clear();
    if (frame.size() < kEipEncapHeaderLen) {
        err = "EIP 帧过短：" + std::to_string(frame.size()) + " 字节（头要 " +
              std::to_string(kEipEncapHeaderLen) + "）";
        return false;
    }
    cmd = BeU16(frame, kCmdOff);
    const std::uint16_t declared = BeU16(frame, kLenOff);
    sessionHandle = BeU32(frame, kSessionOff);
    const std::size_t avail = frame.size() - kEipEncapHeaderLen;
    if (avail != static_cast<std::size_t>(declared)) {
        err = "EIP 长度字段 " + std::to_string(declared) + " != 实收数据段 " +
              std::to_string(avail) + " 字节";
        return false;
    }
    body = frame.substr(kEipEncapHeaderLen);
    return true;
}

std::string EipRrDataRequest(std::uint32_t sessionHandle, std::uint8_t service,
                             const std::string& path, const std::string& data,
                             std::uint8_t contextIndex) {
    // CIP 未连接显式请求 PDU：service(1) + 路径字数(1) + 路径（按 16 位字计长）
    std::string pdu;
    pdu.push_back(static_cast<char>(service));
    const std::size_t words = (path.size() + 1) / 2;
    if (words > 0xFF) {
        pdu.clear();   // 路径超长：单帧放不下，给空串让调用方当组态错误处理
        return pdu;
    }
    pdu.push_back(static_cast<char>(words));
    pdu += path;
    if ((path.size() % 2) != 0) pdu.push_back(0);   // 路径奇数补 1 字节，字对齐
    pdu += data;

    std::string body;
    PutBe32(body, 0);                 // interface handle：0（寻址靠 CIP 路径）
    PutBe16(body, 0);                 // timeout：0 = 用会话默认
    PutBe16(body, kItemNullAddress);  // 地址项类型：空地址（未连接报文惯例）
    PutBe16(body, 0);                 // 地址项长度：0
    PutBe16(body, kItemUnconnectedData);            // 数据项类型：未连接显式数据
    PutBe16(body, static_cast<std::uint16_t>(pdu.size()));   // 数据项长度
    body += pdu;

    std::string f =
        EipEncapHeader(kEipCmdSendRrData, static_cast<std::uint16_t>(body.size()),
                       sessionHandle, contextIndex);
    f += body;
    return f;
}

std::string EipAssemblyPath(std::uint16_t cls, std::uint16_t instance) {
    std::string p;
    if (cls <= 0xFF) {
        p.push_back(static_cast<char>(kSegClass8));
        p.push_back(static_cast<char>(cls));
    } else {
        p.push_back(static_cast<char>(kSegClass16));
        PutBe16(p, cls);
    }
    if (instance <= 0xFF) {
        p.push_back(static_cast<char>(kSegInst8));
        p.push_back(static_cast<char>(instance));
    } else {
        p.push_back(static_cast<char>(kSegInst16));
        PutBe16(p, instance);
    }
    return p;
}

// 校验 SendRRData 应答并取出应答数据。返回 false 的几种情形都写进 msg：
// 长度/命令/会话句柄/封装层状态不对（会话已不可信），或 CIP general status
// 非 0（这次服务被拒，会话本身没坏）。二者的区别只影响日志怎么读，Exchange
// 侧对失败一律作废会话（连接会被 PollingMaster 关掉，会话随之作废）。
bool RrReplyCheck(const std::string& frame, std::uint8_t expectService,
                  std::uint32_t sessionHandle, std::string& data, std::string& msg) {
    data.clear();
    std::uint16_t cmd = 0;
    std::uint32_t rsess = 0;
    std::string body;
    if (!EipParseEncap(frame, cmd, rsess, body, msg)) return false;
    if (cmd != kEipCmdSendRrData) {
        msg = "应答命令 " + Hex(cmd) + " != SendRRData";
        return false;
    }
    const std::uint32_t st = BeU32(frame, kStatusOff);
    if (st != kEncapStatusOk) {
        msg = "封装层状态 " + Hex(st) + "（会话失效或对端拒绝）";
        return false;
    }
    if (rsess != sessionHandle) {
        msg = "应答会话句柄 " + Hex(rsess) + " != " + Hex(sessionHandle);
        return false;
    }
    std::string pdu;
    if (!UnwrapRrData(body, pdu, msg)) return false;
    if (pdu.size() < 4) {
        msg = "CIP 应答过短（" + std::to_string(pdu.size()) + " 字节）";
        return false;
    }
    // 应答 PDU：service|0x80(1) + 保留 0(1) + general status(第 3 字节) +
    // 附加状态字数(第 4 字节) + 附加状态 + 应答数据
    const std::uint8_t svc = static_cast<unsigned char>(pdu[0]);
    const std::uint8_t status = static_cast<unsigned char>(pdu[2]);
    const std::uint8_t addlWords = static_cast<unsigned char>(pdu[3]);
    const std::size_t off = 4 + static_cast<std::size_t>(addlWords) * 2;
    if (off > pdu.size()) {
        msg = "CIP 应答附加状态越界（声明 " + std::to_string(addlWords) + " 字）";
        return false;
    }
    if (svc != static_cast<std::uint8_t>(expectService | 0x80)) {
        msg = "CIP 应答 service " + Hex(svc) + " != " +
              Hex(static_cast<std::uint32_t>(static_cast<std::uint8_t>(expectService | 0x80)));
        return false;
    }
    if (status != kCipStatusOk) {
        msg = "CIP 通用状态 " + Hex(status);
        if (addlWords > 0 && pdu.size() >= 6) {
            const std::uint16_t ext = BeU16(pdu, 4);
            if (ext != 0) msg += "（扩展 " + Hex(ext) + "）";
        }
        return false;   // 组态/属性问题：日志说明原因，别诈尸重连
    }
    data = pdu.substr(off);
    msg.clear();
    return true;
}

// ===================== EtherNet/IP 主站 =====================
EipScanner::EipScanner(const std::string& portId, RuntimeEngine& engine,
                       std::vector<ladderapp::ResolvedDevice> links)
    : PollingMaster(portId, "enip_scanner", engine, std::move(links)) {
    // links 已经 move 进基类，size 只能问基类（构造体里再读形参会是空表）
    sessionHandles_.assign(Links().size(), 0);
}

void EipScanner::SetChannels(std::vector<NetDevChannels*> chans) {
    chans_ = std::move(chans);   // 与 links_ 同序，NetworkManager 装载期灌入
}

bool EipScanner::RegisterSession(netsock::TcpClient& sock,
                                 const ladderapp::ResolvedDevice& link,
                                 std::uint32_t& handle, std::string& msg) {
    handle = 0;
    // 数据段 = 协议版本(UINT) + 选项标志(UINT)，共 4 字节；会话超时不在请求里
    // 出现（服务端自己管），别和封装头的 options 字段（恒 0）混为一谈
    std::string body;
    PutBe16(body, 1);   // 协议版本 1
    PutBe16(body, 0);   // 选项标志 0
    const std::string req =
        EipEncapHeader(kEipCmdRegisterSession, static_cast<std::uint16_t>(body.size()),
                       0, 0) + body;
    std::string frame;
    if (!SendRecv(sock, req, link.timeoutMs, frame, msg)) {
        msg = "RegisterSession: " + msg;
        return false;
    }
    std::uint16_t cmd = 0;
    std::uint32_t rsess = 0;
    std::string rbody;
    if (!EipParseEncap(frame, cmd, rsess, rbody, msg)) {
        msg = "RegisterSession: " + msg;
        return false;
    }
    if (cmd != kEipCmdRegisterSession) {   // 注册会话的应答命令与请求相同
        msg = "RegisterSession: 应答命令 " + Hex(cmd) + " 不符";
        return false;
    }
    if (BeU32(frame, kStatusOff) != kEncapStatusOk) {
        msg = "RegisterSession: 封装层状态 " + Hex(BeU32(frame, kStatusOff));
        return false;
    }
    if (rsess == 0) {
        msg = "RegisterSession: 对端未分配会话句柄";
        return false;
    }
    handle = rsess;
    return true;
}

bool EipScanner::Exchange(const ladderapp::ResolvedDevice& link, NetDevChannels* chan,
                          netsock::TcpClient& sock, std::string& msg) {
    // 索引反查：基类 links_ 是同一 vector，PollLoop 传进来的就是表里的元素，
    // 指针地址可当下标用（与 ModbusRtuMaster 同一手法）。指针匹配不上时按
    // "对端地址+端口"再兜底一次：单测或别的调用方可能拿自己的 vector 副本
    // 进来，指针对不上但语义是同一条链路，别因为认不出来就空转重连。
    std::size_t idx = links_.size();
    for (std::size_t k = 0; k < links_.size(); ++k)
        if (&links_[k] == &link) {
            idx = k;
            break;
        }
    if (idx == links_.size()) {
        for (std::size_t k = 0; k < links_.size(); ++k) {
            if (links_[k].host == link.host && links_[k].tcpPort == link.tcpPort &&
                links_[k].protocol == link.protocol) {
                idx = k;
                break;
            }
        }
    }
    if (idx == links_.size()) {   // 地址也对不上：这条链路不该归本驱动管
        msg = "链路不在本驱动 links_ 表内（" + link.host + ":" +
              std::to_string(link.tcpPort) + "）";
        return false;
    }
    if (idx >= sessionHandles_.size()) sessionHandles_.resize(idx + 1, 0);
    // 会话句柄只有 poll 单线程碰（Exchange 只从 PollLoop 调），不加锁
    std::uint32_t& session = sessionHandles_[idx];

    // ---- 会话注册：句柄 0 = 尚未注册（刚连上）或已判定失效 ----
    if (session == 0 && !RegisterSession(sock, link, session, msg)) {
        // msg 已带 RegisterSession 前缀；连接由 PollingMaster 关闭，下轮重连
        // 后句柄还是 0，会再走一次注册
        return false;
    }

    const std::uint16_t inst = AssemblyInstanceNo(link);
    // 上下文只用链路序号：纯标签用途（见 EipEncapHeader 注释），不参与配对
    const std::uint8_t ctx = static_cast<std::uint8_t>(idx);

    // ---- 写：Set_Attribute_Single(0x10) 汇编实例属性 3 <- %Q ----
    // 汇编是字节流，字节数直接用组态的 outCount，不按字折半（Modbus 按字是
    // Modbus 的语义）
    if (link.outCount > 0) {
        const int n = link.outCount;
        std::string data;
        if (chan != nullptr)
            chan->ReadOutBytes(0, n, data);   // 通道即本设备段，段内 0 起
        if (static_cast<int>(data.size()) < n)   // 通道段比组态短：补 0 别少发
            data.resize(static_cast<std::size_t>(n), '\0');
        std::string path = EipAssemblyPath(kCipClassAssembly, inst);
        AppendAttrSegment(path, kCipAttrAssemblyData);
        const std::string req =
            EipRrDataRequest(session, kCipSvcSetAttrSingle, path, data, ctx);
        std::string frame;
        if (!SendRecv(sock, req, link.timeoutMs, frame, msg)) {
            session = 0;
            msg = "写汇编: " + msg;
            return false;
        }
        std::string rd;
        if (!RrReplyCheck(frame, kCipSvcSetAttrSingle, session, rd, msg)) {
            session = 0;   // 会话与连接同生死：连接会被 PollingMaster 关掉，下轮重注册
            msg = "写汇编: " + msg;
            return false;
        }
    }

    // ---- 读：Get_Attribute_Single(0x52) 汇编实例属性 3 -> %I ----
    if (link.inCount > 0) {
        std::string path = EipAssemblyPath(kCipClassAssembly, inst);
        AppendAttrSegment(path, kCipAttrAssemblyData);
        const std::string req =
            EipRrDataRequest(session, kCipSvcGetAttrSingle, path, {}, ctx);
        std::string frame;
        if (!SendRecv(sock, req, link.timeoutMs, frame, msg)) {
            session = 0;
            msg = "读汇编: " + msg;
            return false;
        }
        std::string data;
        if (!RrReplyCheck(frame, kCipSvcGetAttrSingle, session, data, msg)) {
            session = 0;
            msg = "读汇编: " + msg;
            return false;
        }
        if (static_cast<int>(data.size()) != link.inCount) {
            // 长度不符 = 组态与设备汇编长度对不上，早报早改（别默默搬半截）
            msg = "读汇编: 应答长度 " + std::to_string(data.size()) + " != 组态 " +
                  std::to_string(link.inCount);
            session = 0;   // 同为一次失败：连接会被关，会话随之作废
            return false;
        }
        if (chan != nullptr) chan->WriteInBytes(0, data);
    }
    return true;
}

// ===================== EtherNet/IP 适配器 =====================
EipAdapter::EipAdapter(const std::string& portId, RuntimeEngine& engine,
                       const ladderapp::ResolvedDevice& link, NetDevChannels* chan)
    : NetworkDriver(portId, "enip_adapter", engine), link_(link), chan_(chan) {}

EipAdapter::~EipAdapter() = default;   // 监听件（EipListener）在这里才是完整类型

bool EipAdapter::Start(std::string& err) {
    if (Running()) return true;   // 幂等
    const std::uint16_t port = Port();
    if (port == 0) {
        err = "enip_adapter[" + portId_ + "]: 监听端口未配置";
        return false;
    }
    // TcpListener（或兜底件）：每连接一个线程回调，协议全在 OnConn 里
    auto ls = std::make_unique<EipListener>();
    if (!ls->Start(port, [this](std::uintptr_t s, const std::string& peer) {
            OnConn(s, peer);
        }, err)) {
        err = "enip_adapter[" + portId_ + "]: " + err;
        return false;
    }
    listener_ = std::move(ls);   // 起得来才挂上：起不来不留半个监听
    Log("enip_adapter 已启动 [" + portId_ + "] :" + std::to_string(listener_->Port()) +
        " 汇编实例 " + std::to_string(AssemblyInstanceNo(link_)) +
        (chan_ != nullptr
             ? " 输入 " + std::to_string(chan_->InputBytes()) + "B/输出 " +
                   std::to_string(chan_->OutputBytes()) + "B"
             : "（未绑过程数据）"));
    return true;
}

void EipAdapter::Stop() {
    // listener_->Stop() 幂等：关监听 -> join accept 线程 -> 断并 join 全部
    // 连接线程；join 完再清会话表，连接线程退出时不会再动它
    if (listener_) listener_->Stop();
    listener_.reset();
    std::lock_guard<std::mutex> lk(sessMtx_);
    sessions_.clear();
    nextSession_ = 1;
}

bool EipAdapter::Running() const { return listener_ != nullptr && listener_->Running(); }

std::string EipAdapter::Status() const {
    std::string s = "enip_adapter@" + portId_;
    if (!link_.name.empty()) s += " " + link_.name;
    const std::uint16_t port = listener_ != nullptr ? listener_->Port() : Port();
    s += " :" + std::to_string(port) + (Running() ? " 监听中" : " 未监听");
    s += " 汇编实例 " + std::to_string(AssemblyInstanceNo(link_));
    s += " 会话 " + std::to_string(SessionCount());
    s += " 连接 " + std::to_string(listener_ != nullptr ? listener_->ConnectionCount() : 0);
    s += " 帧 ok=" + std::to_string(framesOk_.load(std::memory_order_relaxed));
    s += "/fail=" + std::to_string(framesBad_.load(std::memory_order_relaxed));
    if (chan_ == nullptr) {
        s += "（未绑过程数据）";
    } else {
        s += " 输入 " + std::to_string(chan_->InputBytes()) + "B/输出 " +
             std::to_string(chan_->OutputBytes()) + "B";
    }
    return s;
}

void EipAdapter::OnConn(std::uintptr_t sock, const std::string& peer) {
    // 空闲超时用固定值，不借 link_.timeoutMs —— 那是主站侧的"对端响应超时"，
    // 与适配器等下一帧是两码事：EIP 会话可能长时间静默（配置工具连上就慢慢
    // 翻参数），等太久只是耗一个线程，等太短会把主站连接无端踢掉
    const int idleMs = kConnIdleMs;
    // 超时一次性设好（阻塞 socket 的惯用做法，同 NetSock 的 SetTimeout）
    const DWORD ms = static_cast<DWORD>(idleMs);
    ::setsockopt(static_cast<SOCKET>(sock), SOL_SOCKET, SO_RCVTIMEO,
                 reinterpret_cast<const char*>(&ms), sizeof(ms));
    ::setsockopt(static_cast<SOCKET>(sock), SOL_SOCKET, SO_SNDTIMEO,
                 reinterpret_cast<const char*>(&ms), sizeof(ms));

    // 本连接自己注册的会话句柄：退出时回收（会话按连接走，别泄漏给下个主站）
    std::vector<std::uint32_t> connSessions;
    for (;;) {
        std::string head;
        if (!ConnReadN(sock, kEipEncapHeaderLen, head)) {
            // 收到一半 = 帧没按封装头对齐（对端乱发或中途掉线），记一条再收连接
            if (!head.empty())
                Log("enip_adapter[" + portId_ + "] " + peer + ": 帧头只收到 " +
                    std::to_string(head.size()) + "/" +
                    std::to_string(kEipEncapHeaderLen) + " 字节，连接作废");
            break;   // 一个字节都没收到 = 空闲超时，静默收连接
        }
        // 按长度字段精确读数据段：不多读一个字节，下一帧的头才会落在正确位置
        const std::uint16_t bodyLen = BeU16(head, kLenOff);
        std::string body;
        if (bodyLen > 0 && !ConnReadN(sock, bodyLen, body)) {
            if (!body.empty())
                Log("enip_adapter[" + portId_ + "] " + peer + ": 数据段只收到 " +
                    std::to_string(body.size()) + "/" + std::to_string(bodyLen) +
                    " 字节（长度字段 " + std::to_string(bodyLen) + "），连接作废");
            break;
        }

        std::string reply;
        std::string diag;
        if (!OnFrame(head, body, connSessions, reply, diag)) {
            if (!diag.empty()) Log("enip_adapter[" + portId_ + "] " + peer + ": " + diag);
            ++framesBad_;
            break;   // 不应答/读坏了：收连接（socket 由监听件的包装线程关闭）
        }
        if (!reply.empty() && !ConnSend(sock, reply)) {
            Log("enip_adapter[" + portId_ + "] " + peer + ": 发送应答失败");
            ++framesBad_;
            break;
        }
        if (!diag.empty()) Log("enip_adapter[" + portId_ + "] " + peer + ": " + diag);
        ++framesOk_;
    }
    DropAllSessions(connSessions);
}

bool EipAdapter::OnFrame(const std::string& head, const std::string& body,
                         std::vector<std::uint32_t>& connSessions,
                         std::string& reply, std::string& diag) {
    reply.clear();
    diag.clear();
    const std::uint16_t cmd = BeU16(head, kCmdOff);
    const std::uint32_t session = BeU32(head, kSessionOff);
    // 应答头：命令字与请求相同（不带 0x80，那是 CIP PDU 层的事）、会话句柄
    // 原样、8 字节上下文原样回显
    auto frame = [&head](std::uint16_t rcmd, std::uint32_t rsess, std::uint32_t st,
                         const std::string& rbody) {
        return EncapFrame(rcmd, rsess, head.data() + kContextOff, st, rbody);
    };

    switch (cmd) {
    case kEipCmdListIdentity:
    case kCmdListInterfaces:
        // 0x0063 在规范里是 ListInterfaces，本工程组态口径把它与 ListIdentity
        // 一并按 identity 条目回：多认一个命令号不影响规范路径（真正的设备
        // 发现走 UDP 广播，本驱动只做 TCP 显式应答，暂不提供 UDP 发现）
        reply = frame(cmd, session, kEncapStatusOk, IdentityItems());
        return true;
    case kEipCmdRegisterSession: {
        if (body.size() != 4) {
            diag = "RegisterSession 数据段 " + std::to_string(body.size()) +
                   " 字节（应为 4）";
            reply = frame(cmd, session, kEncapStatusBadData, {});
            return true;
        }
        if (BeU16(body, 0) != 1) {   // 协议版本只认 1
            diag = "RegisterSession 协议版本 " + std::to_string(BeU16(body, 0));
            reply = frame(cmd, session, kEncapStatusBadVersion, {});
            return true;
        }
        const std::uint32_t h = AllocSession();
        if (h == 0) {
            diag = "会话表已满（上限 " + std::to_string(kMaxSessions) + "）";
            reply = frame(cmd, session, kEncapStatusNoMemory, {});
            return true;
        }
        connSessions.push_back(h);
        reply = frame(cmd, h, kEncapStatusOk, {});   // 句柄分配成功，回给主站
        return true;
    }
    case kEipCmdUnregisterSession:
    case kCmdUnregisterAlias:   // 本工程组态口径的会话注销命令号
        if (session == 0 || !SessionRegistered(session)) {
            reply = frame(cmd, session, kEncapStatusBadSession, {});
            return true;
        }
        DropSession(session);
        for (auto it = connSessions.begin(); it != connSessions.end(); ++it) {
            if (*it == session) {
                connSessions.erase(it);
                break;
            }
        }
        reply = frame(cmd, session, kEncapStatusOk, {});
        return true;
    case kEipCmdSendRrData: {
        if (session == 0 || !SessionRegistered(session)) {
            reply = frame(cmd, session, kEncapStatusBadSession, {});
            return true;
        }
        std::string pdu;
        if (!UnwrapRrData(body, pdu, diag)) {
            reply = frame(cmd, session, kEncapStatusBadData, {});
            return true;
        }
        const std::string rpdu = HandleCip(pdu, diag);
        if (rpdu.empty()) return false;   // 连 service 都读不出来：不应答，收连接
        std::string rbody;
        PutBe32(rbody, 0);                    // interface handle 回 0
        PutBe16(rbody, 0);                    // timeout 回 0
        PutBe16(rbody, kItemNullAddress);     // 地址项：空地址
        PutBe16(rbody, 0);                    // 地址项长度 0
        PutBe16(rbody, kItemUnconnectedData); // 数据项：CIP 应答 PDU
        PutBe16(rbody, static_cast<std::uint16_t>(rpdu.size()));
        rbody += rpdu;
        reply = frame(cmd, session, kEncapStatusOk, rbody);
        return true;
    }
    default:
        diag = "未支持的封装命令 " + Hex(cmd);
        reply = frame(cmd, session, kEncapStatusBadCmd, {});
        return true;
    }
}

std::string EipAdapter::HandleCip(const std::string& pdu, std::string& diag) {
    if (pdu.size() < 2) {
        diag = "CIP 请求过短（" + std::to_string(pdu.size()) + " 字节）";
        return {};   // service 码都读不出来：不应答（发的是垃圾），让对端超时
    }
    const std::uint8_t svc = static_cast<unsigned char>(pdu[0]);
    const auto pathWords = static_cast<std::uint8_t>(static_cast<unsigned char>(pdu[1]));
    const std::size_t pathBytes = static_cast<std::size_t>(pathWords) * 2;
    if (2 + pathBytes > pdu.size()) {
        diag = "CIP 路径字数 " + std::to_string(pathWords) + " 超出报文长度";
        return CipReply(svc, kCipStatusPathSegmentError, 0, {});
    }
    const std::string path = pdu.substr(2, pathBytes);
    const std::string data = pdu.substr(2 + pathBytes);   // Set 的属性值

    std::uint16_t cls = 0, inst = 0, attr = 0;
    bool hasInst = false, hasAttr = false;
    std::string perr;
    if (!CipParsePath(path, cls, inst, attr, hasInst, hasAttr, perr)) {
        diag = perr;
        return CipReply(svc, kCipStatusPathSegmentError, 0, {});
    }

    // ---- Class 1 隐式 I/O 连接：不支持 ----
    // 回 connection failure + 扩展状态码（连接类型不支持），上位机据此改用
    // 显式报文访问汇编实例（缘由见文件头取舍说明）
    if (svc == kSvcForwardOpen || svc == kSvcForwardClose || svc == kSvcLargeForwardOpen) {
        diag = "ForwardOpen/ForwardClose：未实现 Class 1 隐式 I/O 连接";
        return CipReply(svc, kCipStatusConnFailure, kExtStatusNoConnType, {});
    }

    if (svc == kCipSvcGetAttrSingle) {
        if (!hasAttr) return CipReply(svc, kCipStatusPathSegmentError, 0, {});
        if (cls == kCipClassIdentity) {
            bool ok = false;
            const std::string v = IdentityAttr(attr, ok);
            if (!ok) {
                diag = "Identity 属性 " + std::to_string(attr) + " 未实现";
                return CipReply(svc, kCipStatusAttrNotSupported, 0, {});
            }
            return CipReply(svc, kCipStatusOk, 0, v);
        }
        if (cls == kCipClassAssembly) {
            if (!hasInst || inst != AssemblyInstanceNo(link_)) {
                diag = "汇编实例 " + std::to_string(inst) + " 不存在（本控制器只有 " +
                      std::to_string(AssemblyInstanceNo(link_)) + "）";
                return CipReply(svc, kCipStatusObjectMissing, 0, {});
            }
            if (attr != kCipAttrAssemblyData) {
                diag = "汇编属性 " + std::to_string(attr) + " 未实现";
                return CipReply(svc, kCipStatusAttrNotSupported, 0, {});
            }
            const std::string asmData = AssemblyIn();   // asm 是 MSVC 关键字，别拿它当变量名
            if (asmData.empty()) {
                diag = "未绑定输入过程数据，汇编实例取不到数据";
                return CipReply(svc, kCipStatusResourceUnavailable, 0, {});
            }
            return CipReply(svc, kCipStatusOk, 0, asmData);
        }
        diag = "未实现的对象类 " + Hex(cls) + "（本驱动只有 Identity 0x01 / Assembly 0x04）";
        return CipReply(svc, kCipStatusObjectMissing, 0, {});
    }

    if (svc == kCipSvcSetAttrSingle) {
        if (cls == kCipClassAssembly) {
            if (!hasInst || inst != AssemblyInstanceNo(link_)) {
                diag = "汇编实例 " + std::to_string(inst) + " 不存在（本控制器只有 " +
                      std::to_string(AssemblyInstanceNo(link_)) + "）";
                return CipReply(svc, kCipStatusObjectMissing, 0, {});
            }
            if (attr != kCipAttrAssemblyData) {
                diag = "汇编属性 " + std::to_string(attr) + " 未实现";
                return CipReply(svc, kCipStatusAttrNotSupported, 0, {});
            }
            StoreAssemblyOut(data);
            return CipReply(svc, kCipStatusOk, 0, {});
        }
        if (cls == kCipClassIdentity) {
            diag = "Identity 对象只读（运行时标识，不接受写）";
            return CipReply(svc, kCipStatusAttrNotSettable, 0, {});
        }
        diag = "未实现的对象类 " + Hex(cls) + "（本驱动只有 Identity 0x01 / Assembly 0x04）";
        return CipReply(svc, kCipStatusObjectMissing, 0, {});
    }

    // 其余 service（Get_Attributes_All 等）：按"服务不支持"回
    diag = "未支持的 CIP service " + Hex(svc);
    return CipReply(svc, kCipStatusServiceNotSupported, 0, {});
}

std::string EipAdapter::AssemblyIn() const {
    // 通道只有按位读（扫描线程按位取），整段映像靠逐位拼出来再按组态切段
    if (chan_ == nullptr) return {};
    const std::size_t total = chan_->InputBytes();
    if (total == 0) return {};
    std::size_t off = 0;   // 适配器通道即本设备段，段内 0 起
    if (off >= total) return {};
    std::string all(total, '\0');
    const std::size_t bits = total * 8;
    for (std::size_t b = 0; b < bits; ++b)
        if (chan_->ReadInputBit(b)) PutBit(reinterpret_cast<unsigned char*>(&all[0]), b, true);
    std::size_t want = total - off;
    if (link_.inCount > 0 && static_cast<std::size_t>(link_.inCount) < want)
        want = static_cast<std::size_t>(link_.inCount);
    return all.substr(off, want);
}

void EipAdapter::StoreAssemblyOut(const std::string& data) {
    // 通道只有按位写：整段读出来、改完再逐位写回（与 ModbusRtuSlave 写寄存
    // 器的做法一致）；多给少给都按映像实际大小裁剪
    if (chan_ == nullptr || data.empty()) return;
    const std::size_t total = chan_->OutputBytes();
    if (total == 0) return;
    std::size_t off = 0;   // 适配器通道即本设备段，段内 0 起
    if (off >= total) return;
    std::string cur;
    chan_->ReadOutBytes(0, static_cast<int>(total), cur);
    if (cur.size() < total) cur.resize(total, '\0');
    std::size_t n = data.size() < total - off ? data.size() : total - off;
    if (link_.outCount > 0 && static_cast<std::size_t>(link_.outCount) < n)
        n = static_cast<std::size_t>(link_.outCount);
    for (std::size_t i = 0; i < n; ++i)
        cur[off + i] = data[i];
    for (std::size_t b = 0; b < total * 8; ++b)
        chan_->WriteOutputBit(b, BitAt(reinterpret_cast<const unsigned char*>(cur.data()), b));
}

std::uint32_t EipAdapter::AllocSession() {
    std::lock_guard<std::mutex> lk(sessMtx_);
    if (sessions_.size() >= kMaxSessions) return 0;
    if (nextSession_ == 0) nextSession_ = 1;   // 0 在协议里表示"尚未注册会话"
    sessions_.push_back(nextSession_);
    return nextSession_++;
}

bool EipAdapter::SessionRegistered(std::uint32_t h) const {
    std::lock_guard<std::mutex> lk(sessMtx_);
    for (const std::uint32_t s : sessions_)
        if (s == h) return true;
    return false;
}

void EipAdapter::DropSession(std::uint32_t h) {
    std::lock_guard<std::mutex> lk(sessMtx_);
    for (auto it = sessions_.begin(); it != sessions_.end(); ++it) {
        if (*it == h) {
            sessions_.erase(it);
            return;
        }
    }
}

void EipAdapter::DropAllSessions(const std::vector<std::uint32_t>& mine) {
    std::lock_guard<std::mutex> lk(sessMtx_);
    for (const std::uint32_t h : mine)
        for (auto it = sessions_.begin(); it != sessions_.end();) {
            if (*it == h) it = sessions_.erase(it);
            else ++it;
        }
}

int EipAdapter::SessionCount() const {
    std::lock_guard<std::mutex> lk(sessMtx_);
    return static_cast<int>(sessions_.size());
}

}  // namespace rt
}  // namespace ladderapp
