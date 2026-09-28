// OPC UA 服务器实现：open62541 地址空间构建 + 数据源回调读写 RuntimeEngine。
// 与 Modbus 侧共用同一批变量（VarTypes()/VarValues()），但用 OPC UA 原生
// 数据类型（Boolean/Int32/Float/String...），不必压缩成 16 位寄存器。
#include "OpcUaServer.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include <cstring>
#include <map>
#include <utility>

#include "open62541.h"

#include "RuntimeEngine.h"

namespace ladderapp {
namespace rt {

namespace {

// ---- OPC UA 节点形态（IEC 类型名 -> OPC UA 标量类型）----
// REAL 按 Float（IEC 单精度）、LREAL 按 Double；WORD/DWORD 等无符号位串按
// UInt32 以免高位 1 被当作负数；TIME/LINT 按 Int64（毫秒值可超 32 位）。
enum class UaShape : unsigned char { Bool, Int32, UInt32, Int64, Float, Double, Str };

// 数据源回调上下文：随节点常驻（生命周期 = 服务端），回调按 nodeContext 取用
struct NodeCtx {
    RuntimeEngine* engine = nullptr;
    std::string name;        // 变量名 / 状态键
    std::string ident;       // NodeId 标识符部分："var.<名>" / "st.<键>"
    std::string nodeIdStr;   // 完整 NodeId 文本："ns=<n>;s=<ident>"（GetMap 下发）
    std::string type;        // IEC 类型名；状态节点为 "STATUS"
    std::string label;       // 展示说明（状态节点用；变量节点与 name 相同）
    UaShape shape = UaShape::Int32;
    bool status = false;     // true = 只读状态节点（值不来自变量表）
    bool writable = false;
};

UaShape ShapeOfType(const std::string& t)
{
    if (t.empty()) return UaShape::Int32;
    if (t == "BOOL") return UaShape::Bool;
    if (t == "REAL") return UaShape::Float;
    if (t == "LREAL") return UaShape::Double;
    // 宽字符串族与窄串同为 UTF-8 字符串槽（值模型按码点），节点类型一致
    if (t.compare(0, 6, "STRING") == 0 || t.compare(0, 7, "WSTRING") == 0 ||
        t == "CHAR" || t == "WCHAR")
        return UaShape::Str;
    if (t == "BYTE" || t == "WORD" || t == "DWORD" || t == "USINT" ||
        t == "UINT" || t == "UDINT")
        return UaShape::UInt32;
    if (t == "LINT" || t == "ULINT" || t == "LWORD" || t == "TIME" ||
        t == "DATE" || t == "TOD" || t == "DT")
        return UaShape::Int64;
    return UaShape::Int32;  // SINT/INT/DINT/枚举别名/未知类型
}

UA_UInt32 DataTypeIdOf(UaShape s)
{
    switch (s) {
    case UaShape::Bool:   return UA_NS0ID_BOOLEAN;
    case UaShape::Int32:  return UA_NS0ID_INT32;
    case UaShape::UInt32: return UA_NS0ID_UINT32;
    case UaShape::Int64:  return UA_NS0ID_INT64;
    case UaShape::Float:  return UA_NS0ID_FLOAT;
    case UaShape::Double: return UA_NS0ID_DOUBLE;
    case UaShape::Str:    return UA_NS0ID_STRING;
    }
    return UA_NS0ID_INT32;
}

// 把标量写进 DataValue（堆拷贝由 value 持有，服务器在回调返回后统一释放）
UA_StatusCode SetScalar(UA_DataValue* value, const void* src, int typeIdx)
{
    const UA_StatusCode rc =
        UA_Variant_setScalarCopy(&value->value, src, &UA_TYPES[typeIdx]);
    if (rc != UA_STATUSCODE_GOOD) return rc;
    value->hasValue = true;
    value->hasStatus = true;
    value->status = UA_STATUSCODE_GOOD;
    return UA_STATUSCODE_GOOD;
}

UA_StatusCode SetScalarString(UA_DataValue* value, const std::string& str)
{
    UA_String s;
    s.length = str.size();
    s.data = reinterpret_cast<UA_Byte*>(const_cast<char*>(str.data()));
    return SetScalar(value, &s, UA_TYPES_STRING);  // setScalarCopy 深拷贝，栈串无残留
}

UA_StatusCode SetScalarBool(UA_DataValue* value, bool b)
{
    const UA_Boolean v = b ? UA_TRUE : UA_FALSE;
    return SetScalar(value, &v, UA_TYPES_BOOLEAN);
}

UA_StatusCode SetScalarI32(UA_DataValue* value, UA_Int32 v)
{
    return SetScalar(value, &v, UA_TYPES_INT32);
}

UA_StatusCode SetScalarI64(UA_DataValue* value, UA_Int64 v)
{
    return SetScalar(value, &v, UA_TYPES_INT64);
}

UA_StatusCode SetScalarF32(UA_DataValue* value, UA_Float v)
{
    return SetScalar(value, &v, UA_TYPES_FLOAT);
}

UA_StatusCode SetScalarF64(UA_DataValue* value, UA_Double v)
{
    return SetScalar(value, &v, UA_TYPES_DOUBLE);
}

// 运行状态 -> 0/1/2（Modbus 输入寄存器 state 与 OPC UA st.state 同一口径）
UA_Int32 StateCode(RunState s)
{
    switch (s) {
    case RunState::Running: return 1;
    case RunState::Paused:  return 2;
    case RunState::Stopped: break;
    }
    return 0;
}

// 只读状态节点：键 -> 取值（与状态表一一对应，见 BuildAddressSpace）
UA_StatusCode FillStatus(const NodeCtx* ctx, UA_DataValue* value)
{
    RuntimeEngine* e = ctx->engine;
    const std::string& k = ctx->name;
    if (k == "state") return SetScalarI32(value, StateCode(e->State()));
    if (k == "stateName") return SetScalarString(value, StateName(e->State()));
    if (k == "loaded") return SetScalarBool(value, e->Loaded());
    if (k == "cycleUs") return SetScalarI32(value, static_cast<UA_Int32>(e->EffectiveCycleUs()));
    if (k == "programCount")
        return SetScalarI32(value,
                            static_cast<UA_Int32>(e->Project().ProgramOrder().size()));
    if (k == "uptimeMs") return SetScalarI64(value, static_cast<UA_Int64>(e->UptimeMs()));
    if (k == "projectPath") return SetScalarString(value, e->ProjectPath());
    return UA_STATUSCODE_BADNOTFOUND;
}

// 客户端写入的标量 -> IrValue（形态不符直接拒绝，避免把字符串写进数值节点）
bool VariantToIr(const UA_Variant& v, UaShape shape, IrValue* out)
{
    if (v.type == nullptr || v.data == nullptr || !UA_Variant_isScalar(&v)) return false;
    if (shape == UaShape::Str) return false;
    const void* d = v.data;
    const UA_DataType* t = v.type;
    if (t == &UA_TYPES[UA_TYPES_STRING]) return false;
    if (t == &UA_TYPES[UA_TYPES_BOOLEAN]) {
        *out = IrValue(*(const UA_Boolean*)d ? 1LL : 0LL);
        return true;
    }
    if (t == &UA_TYPES[UA_TYPES_FLOAT]) {
        *out = IrValue::FromReal(*(const UA_Float*)d);
        return true;
    }
    if (t == &UA_TYPES[UA_TYPES_DOUBLE]) {
        *out = IrValue::FromReal(*(const UA_Double*)d);
        return true;
    }
    long long i = 0;
    if (t == &UA_TYPES[UA_TYPES_SBYTE]) i = *(const UA_SByte*)d;
    else if (t == &UA_TYPES[UA_TYPES_BYTE]) i = *(const UA_Byte*)d;
    else if (t == &UA_TYPES[UA_TYPES_INT16]) i = *(const UA_Int16*)d;
    else if (t == &UA_TYPES[UA_TYPES_UINT16]) i = *(const UA_UInt16*)d;
    else if (t == &UA_TYPES[UA_TYPES_INT32]) i = *(const UA_Int32*)d;
    else if (t == &UA_TYPES[UA_TYPES_UINT32]) i = *(const UA_UInt32*)d;
    else if (t == &UA_TYPES[UA_TYPES_INT64]) i = *(const UA_Int64*)d;
    else if (t == &UA_TYPES[UA_TYPES_UINT64]) i = static_cast<long long>(*(const UA_UInt64*)d);
    else return false;
    if (shape == UaShape::Float || shape == UaShape::Double)
        *out = IrValue::FromReal(static_cast<double>(i));  // 整数写实型按 IEC 加宽
    else
        *out = IrValue(i);
    return true;
}

// ---- 数据源回调（在 open62541 迭代线程内触发）----
UA_StatusCode ReadCb(UA_Server*, const UA_NodeId*, void*, const UA_NodeId*, void* nodeContext,
                     UA_Boolean, const UA_NumericRange*, UA_DataValue* value)
{
    const NodeCtx* ctx = static_cast<const NodeCtx*>(nodeContext);
    if (ctx == nullptr || ctx->engine == nullptr || value == nullptr)
        return UA_STATUSCODE_BADINTERNALERROR;
    try {
        if (ctx->status) return FillStatus(ctx, value);
        auto values = ctx->engine->VarValues();
        const auto it = values.find(ctx->name);
        const IrValue v = it != values.end() ? it->second : IrValue(static_cast<long long>(0));
        switch (ctx->shape) {
        case UaShape::Bool:   return SetScalarBool(value, v.AsInt() != 0);
        case UaShape::Int32:  return SetScalarI32(value, static_cast<UA_Int32>(v.AsInt()));
        case UaShape::UInt32: {
            const UA_UInt32 u = static_cast<UA_UInt32>(v.AsInt());
            return SetScalar(value, &u, UA_TYPES_UINT32);
        }
        case UaShape::Int64:  return SetScalarI64(value, static_cast<UA_Int64>(v.AsInt()));
        case UaShape::Float:  return SetScalarF32(value, static_cast<UA_Float>(v.AsReal()));
        case UaShape::Double: return SetScalarF64(value, static_cast<UA_Double>(v.AsReal()));
        case UaShape::Str:    return SetScalarString(value, v.AsStr());
        }
    } catch (...) {
        return UA_STATUSCODE_BADINTERNALERROR;
    }
    return UA_STATUSCODE_BADINTERNALERROR;
}

UA_StatusCode WriteCb(UA_Server*, const UA_NodeId*, void*, const UA_NodeId*, void* nodeContext,
                      const UA_NumericRange*, const UA_DataValue* value)
{
    NodeCtx* ctx = static_cast<NodeCtx*>(nodeContext);
    if (ctx == nullptr || ctx->engine == nullptr) return UA_STATUSCODE_BADINTERNALERROR;
    if (ctx->status || !ctx->writable) return UA_STATUSCODE_BADNOTWRITABLE;
    if (value == nullptr || !value->hasValue) return UA_STATUSCODE_BADTYPEMISMATCH;
    IrValue iv;
    if (!VariantToIr(value->value, ctx->shape, &iv)) return UA_STATUSCODE_BADTYPEMISMATCH;
    try {
        std::map<std::string, IrValue> upd{{ctx->name, iv}};
        std::vector<std::string> skipped;
        if (ctx->engine->SetValues(upd, &skipped) == 0)
            return UA_STATUSCODE_BADNOTWRITABLE;  // 工程未装载 / 字符串槽不收数值
    } catch (...) {
        return UA_STATUSCODE_BADINTERNALERROR;
    }
    return UA_STATUSCODE_GOOD;
}

// ---- 状态节点表（键、展示说明、OPC UA 形态，全部只读）----
struct StatusSpec {
    const char* key;
    const char* label;
    UaShape shape;
};
const StatusSpec kStatusNodes[] = {
    {"state", "运行状态码 0=停止 1=运行 2=暂停", UaShape::Int32},
    {"stateName", "运行状态名", UaShape::Str},
    {"loaded", "工程已装载 0/1", UaShape::Bool},
    {"cycleUs", "扫描周期 (us)", UaShape::Int32},
    {"programCount", "PROGRAM 段数", UaShape::Int32},
    {"uptimeMs", "运行时长 (ms)", UaShape::Int64},
    {"projectPath", "工程文件路径", UaShape::Str},
};

// ---- 测试用空闲端口预选（open62541 也支持端口 0 动态分配，但那样拿不到实际端口）----
std::uint16_t PickFreePort(std::string& err)
{
    static std::once_flag once;
    static int rc = -1;
    std::call_once(once, [] {
        WSADATA wsa;
        rc = ::WSAStartup(MAKEWORD(2, 2), &wsa);
    });
    if (rc != 0) {
        err = "WSAStartup 失败（错误码 " + std::to_string(rc) + "）";
        return 0;
    }
    const SOCKET s = ::socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (s == INVALID_SOCKET) {
        err = "socket 失败（WSA 错误 " + std::to_string(::WSAGetLastError()) + "）";
        return 0;
    }
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = 0;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    if (::bind(s, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == SOCKET_ERROR) {
        err = "bind(0) 失败（WSA 错误 " + std::to_string(::WSAGetLastError()) + "）";
        ::closesocket(s);
        return 0;
    }
    sockaddr_in bound{};
    int blen = sizeof(bound);
    std::uint16_t port = 0;
    if (::getsockname(s, reinterpret_cast<sockaddr*>(&bound), &blen) == 0)
        port = ::ntohs(bound.sin_port);
    ::closesocket(s);  // 立刻释放给 open62541 复用（tcpReuseAddr=true，无 TIME_WAIT 问题）
    if (port == 0) err = "无法获取空闲端口";
    return port;
}

}  // namespace

struct OpcUaServer::Impl {
    std::vector<std::unique_ptr<NodeCtx>> ctxs;  // 节点上下文：生命周期随服务端
};

OpcUaServer::OpcUaServer(RuntimeEngine& engine)
    : engine_(engine), impl_(std::make_unique<Impl>())
{
}

OpcUaServer::~OpcUaServer() { Stop(); }

std::string OpcUaServer::Endpoint(const std::string& host) const
{
    const std::string h = host.empty() ? "127.0.0.1" : host;
    return "opc.tcp://" + h + ":" + std::to_string(port_);
}

bool OpcUaServer::BuildAddressSpace(std::string& err)
{
    auto* srv = static_cast<UA_Server*>(server_);
    nsIdx_ = UA_Server_addNamespace(srv, kNamespaceUri);

    // 根对象 Objects -> LadderRuntime
    const UA_NodeId objId = UA_NODEID_STRING(nsIdx_, const_cast<char*>("LadderRuntime"));
    UA_ObjectAttributes objAttr = UA_ObjectAttributes_default;
    objAttr.displayName =
        UA_LOCALIZEDTEXT(const_cast<char*>("zh-CN"), const_cast<char*>("LadderRuntime"));
    UA_StatusCode rc = UA_Server_addObjectNode(
        srv, objId, UA_NODEID_NUMERIC(0, UA_NS0ID_OBJECTSFOLDER),
        UA_NODEID_NUMERIC(0, UA_NS0ID_ORGANIZES),
        UA_QUALIFIEDNAME(nsIdx_, const_cast<char*>("LadderRuntime")),
        UA_NODEID_NUMERIC(0, UA_NS0ID_BASEOBJECTTYPE), objAttr, nullptr, nullptr);
    if (rc != UA_STATUSCODE_GOOD) {
        err = std::string("OPC UA: 添加根对象失败: ") + UA_StatusCode_name(rc);
        return false;
    }

    // 两个子对象：Vars（工程变量）/ Status（只读状态），避免浏览名撞名
    auto addChildObj = [&](const char* ident, const char* label) -> bool {
        UA_ObjectAttributes a = UA_ObjectAttributes_default;
        a.displayName = UA_LOCALIZEDTEXT(const_cast<char*>("zh-CN"),
                                         const_cast<char*>(label));
        const UA_StatusCode r = UA_Server_addObjectNode(
            srv, UA_NODEID_STRING(nsIdx_, const_cast<char*>(ident)), objId,
            UA_NODEID_NUMERIC(0, UA_NS0ID_HASCOMPONENT),
            UA_QUALIFIEDNAME(nsIdx_, const_cast<char*>(ident)),
            UA_NODEID_NUMERIC(0, UA_NS0ID_BASEOBJECTTYPE), a, nullptr, nullptr);
        if (r != UA_STATUSCODE_GOOD) {
            err = std::string("OPC UA: 添加对象失败 ") + ident + ": " + UA_StatusCode_name(r);
            return false;
        }
        return true;
    };
    if (!addChildObj("Vars", "变量")) return false;
    if (!addChildObj("Status", "状态")) return false;

    auto addVarNode = [&](const UA_NodeId& parent, NodeCtx* ctx) -> bool {
        UA_VariableAttributes a = UA_VariableAttributes_default;
        a.displayName = UA_LOCALIZEDTEXT(const_cast<char*>("zh-CN"),
                                         const_cast<char*>(ctx->label.c_str()));
        a.dataType = UA_NODEID_NUMERIC(0, DataTypeIdOf(ctx->shape));
        a.valueRank = UA_VALUERANK_SCALAR;
        a.accessLevel = UA_ACCESSLEVELMASK_CURRENTREAD |
                        (ctx->writable ? UA_ACCESSLEVELMASK_CURRENTWRITE : 0);
        a.userAccessLevel = a.accessLevel;
        UA_CallbackValueSource src;
        src.read = &ReadCb;
        src.write = ctx->writable ? &WriteCb : nullptr;  // 写回调为空 = 节点只读
        const UA_StatusCode r = UA_Server_addCallbackValueSourceVariableNode(
            srv, UA_NODEID_STRING(nsIdx_, const_cast<char*>(ctx->ident.c_str())), parent,
            UA_NODEID_NUMERIC(0, UA_NS0ID_HASCOMPONENT),
            UA_QUALIFIEDNAME(nsIdx_, const_cast<char*>(ctx->name.c_str())),
            UA_NODEID_NUMERIC(0, UA_NS0ID_BASEDATAVARIABLETYPE), a, src, ctx, nullptr);
        if (r != UA_STATUSCODE_GOOD) {
            err = std::string("OPC UA: 添加变量节点失败 ") + ctx->name + ": " +
                  UA_StatusCode_name(r);
            return false;
        }
        return true;
    };

    // 状态节点（固定一组，只读）
    const UA_NodeId statusParent =
        UA_NODEID_STRING(nsIdx_, const_cast<char*>("Status"));
    for (const auto& s : kStatusNodes) {
        auto ctx = std::make_unique<NodeCtx>();
        ctx->engine = &engine_;
        ctx->name = s.key;
        ctx->label = s.label;
        ctx->type = "STATUS";
        ctx->shape = s.shape;
        ctx->status = true;
        ctx->writable = false;
        ctx->ident = std::string("st.") + s.key;
        NodeCtx* raw = ctx.get();
        if (!addVarNode(statusParent, raw)) return false;
        impl_->ctxs.push_back(std::move(ctx));
    }

    // 工程变量节点（工程装载后才有一张类型表）
    const UA_NodeId varsParent = UA_NODEID_STRING(nsIdx_, const_cast<char*>("Vars"));
    const auto& types = engine_.VarTypes();
    for (const auto& [name, type] : types) {
        auto ctx = std::make_unique<NodeCtx>();
        ctx->engine = &engine_;
        ctx->name = name;
        ctx->label = name;
        ctx->type = type;
        ctx->shape = ShapeOfType(type);
        ctx->status = false;
        ctx->writable = ctx->shape != UaShape::Str;  // 字符串槽不接受数值写入
        ctx->ident = std::string("var.") + name;
        NodeCtx* raw = ctx.get();
        if (!addVarNode(varsParent, raw)) return false;
        impl_->ctxs.push_back(std::move(ctx));
    }

    for (auto& ctx : impl_->ctxs)
        ctx->nodeIdStr = "ns=" + std::to_string(nsIdx_) + ";s=" + ctx->ident;
    return true;
}

bool OpcUaServer::Start(std::uint16_t port, std::string& err)
{
    if (running_.load(std::memory_order_relaxed)) return true;
    if (port == 0) {  // 0 = 自选空闲端口（测试）；实际口以 Port() 为准
        port = PickFreePort(err);
        if (port == 0) return false;
    }

    UA_ServerConfig cfg;
    std::memset(&cfg, 0, sizeof(cfg));
    // 与 UA_Server_new 同一套初始化，只是端口由我们指定（setMinimal = 仅 None 策略）
    const UA_StatusCode rc = UA_ServerConfig_setMinimal(&cfg, port, nullptr);
    if (rc != UA_STATUSCODE_GOOD) {
        err = std::string("OPC UA 配置初始化失败: ") + UA_StatusCode_name(rc);
        return false;  // setMinimal 失败路径内部已清配置，这里不能重复清理
    }
    UA_Server* srv = UA_Server_newWithConfig(&cfg);
    if (srv == nullptr) {
        UA_ServerConfig_clear(&cfg);
        err = "OPC UA: UA_Server_newWithConfig 失败";
        return false;
    }
    server_ = srv;
    port_ = port;

    std::string serr;
    if (!BuildAddressSpace(serr)) {
        UA_Server_delete(srv);
        server_ = nullptr;
        impl_->ctxs.clear();
        err = serr;
        return false;
    }

    const UA_StatusCode src = UA_Server_run_startup(srv);
    if (src != UA_STATUSCODE_GOOD) {
        err = std::string("OPC UA: 启动失败（端口可能被占用）: ") + UA_StatusCode_name(src);
        UA_Server_delete(srv);
        server_ = nullptr;
        impl_->ctxs.clear();
        return false;
    }

    running_.store(true);
    thread_ = std::thread(&OpcUaServer::RunThread, this);
    engine_.Log("OPC UA 已启动: 0.0.0.0:" + std::to_string(port_) +
                "（命名空间 ns=" + std::to_string(nsIdx_) + "，" +
                std::to_string(impl_->ctxs.size()) + " 个节点，SecurityPolicy None）");
    return true;
}

void OpcUaServer::RunThread()
{
    auto* srv = static_cast<UA_Server*>(server_);
    while (running_.load(std::memory_order_relaxed))
        UA_Server_run_iterate(srv, UA_TRUE);  // 阻塞到下一个网络/定时事件（≤200ms）
    UA_Server_run_shutdown(srv);
}

void OpcUaServer::Stop()
{
    if (!running_.exchange(false)) {
        if (thread_.joinable()) thread_.join();  // Start 中途失败的残留线程（防御）
        if (server_ != nullptr) {
            UA_Server_delete(static_cast<UA_Server*>(server_));
            server_ = nullptr;
        }
        return;
    }
    if (thread_.joinable()) thread_.join();
    if (server_ != nullptr) {
        UA_Server_delete(static_cast<UA_Server*>(server_));  // 连同配置一并释放
        server_ = nullptr;
    }
    impl_->ctxs.clear();
    engine_.Log("OPC UA 已停止");
}

nlohmann::json OpcUaServer::NodesJson() const
{
    nlohmann::json arr = nlohmann::json::array();
    for (const auto& ctx : impl_->ctxs) {
        arr.push_back({{"nodeId", ctx->nodeIdStr},
                       {"name", ctx->name},
                       {"type", ctx->type},
                       {"kind", ctx->status ? "status" : "var"},
                       {"label", ctx->label},
                       {"ro", !ctx->writable}});
    }
    return arr;
}

}  // namespace rt
}  // namespace ladderapp
