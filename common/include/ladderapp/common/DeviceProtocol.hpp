#pragma once
// =============================================================================
// LA1 设备通信协议（LadderApp Device Protocol v1）
// IEC 61131-3 runtime <-> 上位机（编辑器"设备管理器"）之间的会话协议。
//
// 一、定位
//   IEC 61131-3 规定语言与运行时语义，不规定线上帧格式；IEC 61131-5 规定了
//   "PLC 与上位系统之间的通信服务"（连接管理 / 程序控制与状态 / 数据访问 /
//   时间 / 诊断）。本协议把这些服务落到一条 TCP 会话上，服务码按 61131-5
//   的分类划分，帧格式自定（小、可流式重组、负载可扩展）。
//
// 二、帧格式（大端；16 字节定长帧头 + 变长 UTF-8 JSON 负载）
//     偏移  长度  字段
//       0    4    magic   = "LA1\0"（C 串 "LA1" 补 NUL 凑满 4 字节）
//       4    2    version u16 = 1（协议版本，不兼容变更时递增）
//       6    2    service u16 服务码（见 Service）
//       8    4    seq     u32 请求序号；应答回填同一 seq
//                         （0 = 单向通知，服务端可主动推送，当前保留未启用）
//      12    4    length  u32 负载字节数（<= kMaxPayload）
//      16    n    payload UTF-8 JSON 文本（空负载按 "{}" 编码）
//
// 三、会话约定
//   1. 客户端连上后先发 Hello 做能力协商，服务端回设备标识 + 能力表 + 当前状态；
//   2. 每个请求恰好一个应答：
//        成功 {"ok":true, ...业务字段}
//        失败 {"ok":false,"code":<Err>,"message":"人类可读原因"}
//   3. 应答 seq 与请求一致；客户端超时后放弃，迟到应答按未知 seq 丢弃；
//   4. 任何帧头/长度/魔数错误 = 协议错误，接收方立即关闭连接（防止错位续传）。
//
// 四、服务码（按 61131-5 分类）
//     会话与连接管理  0x0001 Hello   0x0002 Ping   0x0003 Error
//     程序控制与状态  0x0010 GetState 0x0011 SetState
//     数据访问        0x0012 GetVars  0x0013 SetVars
//     强制访问        0x0014 ForceVars 0x0015 ReleaseForce 0x0016 GetForces
//     时间与时钟      0x0020 GetTime  0x0021 SetTime
//     网络与设备标识  0x0030 GetNet   0x0031 SetNet  0x0032 Identify
//     参数与掉电保存  0x0040 GetSettings 0x0041 SetSettings
//     应用与资源      0x0050 GetApp
//     诊断与日志      0x0060 GetLog
//     互操作映射      0x0070 GetMap（Modbus 地址表 + OPC UA 节点表，见下）
// =============================================================================
#include <cstddef>
#include <cstdint>
#include <string>

#include <nlohmann/json.hpp>

namespace ladderapp {
namespace proto {

using json = nlohmann::json;

// ---- 帧常量 ----
inline constexpr char kMagic[4] = {'L', 'A', '1', '\0'};  // "LA1" + NUL 补齐 4 字节
inline constexpr std::uint16_t kVersion = 1;
inline constexpr std::size_t kHeaderSize = 16;
inline constexpr std::size_t kMaxPayload = 8u * 1024u * 1024u;  // 8 MB
inline constexpr std::uint16_t kDefaultPort = 12111;  // 默认监听/连接端口

// ---- 服务码（见文件头分类） ----
enum class Service : std::uint16_t {
    Hello       = 0x0001,
    Ping        = 0x0002,
    Error       = 0x0003,  // 仅应答用：服务端无法解析请求时的统一错误帧

    GetState    = 0x0010,  // 请求 {} -> {state,loaded,fake,cycleUs,...}
    SetState    = 0x0011,  // 请求 {state:"run"|"pause"|"stop"}
    GetVars     = 0x0012,  // 请求 {} 全量 | {names:[...]} 定向 -> {vars:{..}}
    SetVars     = 0x0013,  // 请求 {vars:{name:value,...}} 写变量

    // 强制（IEC 61131-5 资源管理服务的 force_variable / release_variable）。
    // 与 SetVars 的区别是本质性的：SetVars 只改这一格一次，下一拍程序的赋值或
    // 周期头的输入注入就把它覆盖掉；ForceVars 进运行期的强制表，此后**任何**写到
    // 那一格的值都被吞掉（程序、注入、上位机写值一视同仁），强制值活到撤除为止。
    // 请求 {vars:{name:value,...}}（值为数字/布尔/字符串）->
    //   {applied:N, skipped:[{name:"..",why:".."}]}
    // 被拒的原因逐条带回（不存在 / 形态不符 / 只读访问名），不悄悄少写。
    ForceVars   = 0x0014,
    // 撤强制：{names:[...]} 逐个撤，或 {all:true} 全撤 -> {released:N, unknown:[...]}
    ReleaseForce = 0x0015,
    // 读强制表（监视表/上位机据此显示"这一格是被强制的"）：
    // 请求 {} -> {forces:[{name, value, text}], count:N}
    //   value 是原始值（数字或字符串），text 是按声明类型排版的显示文本
    GetForces   = 0x0016,

    GetTime     = 0x0020,  // -> {dateTime,epochMs,timeZone,uptimeMs}
    SetTime     = 0x0021,  // {dateTime:"YYYY-MM-DDTHH:MM:SS"}（本地时间）

    GetNet      = 0x0030,  // -> {adapters:[{index,name,ip,mask,gateway,dhcp,...}]}
    SetNet      = 0x0031,  // {index|name, dhcp, ip, mask, gateway}
    Identify    = 0x0032,  // 识别设备：runtime 控制台/日志打出标识条目

    GetSettings = 0x0040,  // 错误运行模式 / 掉电保存 / 时区 等设备设置
    SetSettings = 0x0041,

    GetApp      = 0x0050,  // 工程 / POU / 任务 / EtherCAT 组态摘要
    GetLog      = 0x0060,  // {max:N} -> {entries:[...]}

    // 互操作映射：runtime 同时开着 Modbus TCP 与 OPC UA 两个标准服务端，
    // 上位机需要一张"标准地址/节点 <-> runtime 变量"的对照表才知道往哪读写。
    // 请求 {} -> {modbus:{coils,inputs,holding,inputRegs}, opcua:{endpoint,nodes}}
    GetMap      = 0x0070,

    // 记忆区划分：各区总容量/已用/可用/使用率 + 逐条分配清单
    // （对齐 CODESYS 的"编译 → 记忆区"视图）。请求 {} ->
    // {areas:[{area,name,total,used,free,percent}], allocations:[...], overflow}
    GetMemory   = 0x0071,
};

// 服务码 <-> 名称（日志与测试用；未知码返回 "Unknown"）
const char* ServiceName(Service s);
std::string ServiceName(std::uint16_t code);

// ---- 应答错误码（response.code，0 = 成功） ----
enum Err : int {
    kOk = 0,
    kBadRequest = 1,    // 请求 JSON 缺字段/类型错误
    kUnsupported = 2,   // 该 runtime 未提供此服务（能力协商失败）
    kNotLoaded = 3,     // 工程未装载（LoadAndCompile 未成功）
    kPermission = 4,    // 操作系统权限不足（改系统时间/网络需管理员）
    kBusy = 5,          // 资源忙（连接数/执行态冲突）
    kInternal = 6,      // 服务端内部错误
    kTimeout = 7,       // 客户端等待超时（本地生成，不经网络）
    kProtocol = 8,      // 帧格式错误（魔数/长度/版本）
    kTransport = 9,     // 传输层失败：连不上/中途断开（本地生成）
};
const char* ErrName(int code);

// ---- 单帧 ----
struct Frame {
    std::uint16_t service = 0;
    std::uint32_t seq = 0;
    std::string payload;  // UTF-8 JSON

    // 编码为完整字节流（帧头 + 负载）
    std::string Encode() const;
    static Frame Make(Service svc, std::uint32_t seq, const json& body);
};

// 流式解码器：字节可能分片到达/多帧粘连，喂字节后循环取帧。
// 协议错误（魔数不符、版本不符、超长）置 Error 状态并清空缓冲，
// 调用方应关闭连接 —— 帧已错位，继续解析没有意义。
class FrameReader {
public:
    enum class Result { Frame, NeedMore, Error };

    void Feed(const char* data, std::size_t n);
    void Feed(const std::string& bytes) { Feed(bytes.data(), bytes.size()); }
    // 取下一完整帧；未凑够返回 NeedMore；协议错误返回 Error（Error() 给原因）
    Result Next(Frame& out);
    void Reset() { buf_.clear(); error_.clear(); }
    const std::string& Error() const { return error_; }
    std::size_t Buffered() const { return buf_.size(); }

private:
    std::string buf_;
    std::string error_;
};

// ---- 应答构造 / 解析 ----
json MakeOk();                       // {"ok":true}
json MakeOk(json body);              // {"ok":true, ...body}
json MakeErr(int code, const std::string& msg);

inline bool IsOk(const json& r) {
    return r.is_object() && r.value("ok", false);
}
// 失败时返回错误码（成功返回 kOk；非对象/缺字段视为 kProtocol）
int ReplyCode(const json& r);
// 失败时的人类可读消息（成功返回空串）
std::string ReplyMessage(const json& r);

}  // namespace proto
}  // namespace ladderapp
