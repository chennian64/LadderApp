// OPC UA 服务器实现：open62541 地址空间构建 + 数据源回调读写 RuntimeEngine。
// 与 Modbus 侧共用同一批变量（VarTypes()/VarValues()），但用 OPC UA 原生
// 数据类型（Boolean/Int32/Float/String...），不必压缩成 16 位寄存器。
#include "OpcUaServer.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#include <winsock2.h>
#include <ws2tcpip.h>

#include <cctype>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "open62541.h"

#include "RuntimeEngine.h"
#include "ladderapp/st/StTypeLeaves.hpp"

namespace ladderapp {
namespace rt {

namespace {

// ---- OPC UA 节点形态（IEC 类型名 -> OPC UA 标量类型）----
// REAL 按 Float（IEC 单精度）、LREAL 按 Double；WORD/DWORD 等无符号位串按
// UInt32 以免高位 1 被当作负数；TIME/LINT 按 Int64（毫秒值可超 32 位）。
enum class UaShape : unsigned char { Bool, Int32, UInt32, Int64, Float, Double, Str };

struct SessionAuthState {
    RuntimeEngine* engine = nullptr;
    OpcUaServer::AuthCallback auth;
    std::mutex sessMtx;
    std::map<std::uint32_t, bool> sessionCanWrite;
    UA_StatusCode (*origActivateSession)(UA_Server*, UA_AccessControl*,
                                         const UA_EndpointDescription*,
                                         const UA_ByteString*, const UA_NodeId*,
                                         const UA_ExtensionObject*, void**) = nullptr;
    void (*origCloseSession)(UA_Server*, UA_AccessControl*,
                             const UA_NodeId*, void*) = nullptr;
};

static std::mutex& OpcUaServerMapMutex() {
    static std::mutex m;
    return m;
}
static std::map<const UA_Server*, SessionAuthState*>& OpcUaServerMap() {
    static std::map<const UA_Server*, SessionAuthState*> mp;
    return mp;
}

// 数据源回调上下文：随节点常驻（生命周期 = 服务端），回调按 nodeContext 取用
struct NodeCtx {
    RuntimeEngine* engine = nullptr;
    std::string name;        // 变量名 / 状态键（读写按它查槽）
    std::string ident;       // NodeId 标识符部分："var.<名>" / "st.<键>"
    std::string nodeIdStr;   // 完整 NodeId 文本："ns=<n>;s=<ident>"（GetMap 下发）
    std::string type;        // IEC 类型名；状态节点为 "STATUS"
    std::string label;       // 展示说明（状态节点用；变量节点与 name 相同）
    std::string browse;      // BrowseName（结构体/数组子节点用叶子片段："A" / "[0]"）；
                             // 空 = 用 name（顶层符号）
    std::string parent;      // 所属聚合符号名（GetMap 用它重建层级；顶层为空）
    UaShape shape = UaShape::Int32;
    bool status = false;     // true = 只读状态节点（值不来自变量表）
    bool readable = true;    // 只写节点（{attribute 'symbol' := 'write'} / writeOnly）为假
    bool writable = false;
    std::string description; // 声明注释 -> OPC UA Description（可空）
    std::string unionBase;   // 非空 = 联合体成员视图节点（读基槽按位重解释）
    SessionAuthState* authState = nullptr; // 指向所属服务端鉴权态（用于会话写权限校验）
};

// 聚合符号的容器节点（结构体/数组）：只在 GetMap/浏览里出现，没有值。
struct ObjectNode {
    std::string ident;
    std::string nodeIdStr;
    std::string name;
    std::string type;
    std::string description;
    int children = 0;
};

UaShape ShapeOfType(const std::string& t)
{
    if (t.empty()) return UaShape::Int32;
    if (t == "BOOL") return UaShape::Bool;
    if (t == "REAL") return UaShape::Float;
    if (t == "LREAL") return UaShape::Double;
    // 字符串族（含 LSTRING）统一映射成 UTF-8 字符串槽。判据走 common 的
    // IsStringIecType：权限列与形态映射必须认同一份名单，别再各写一遍前缀表。
    if (ladderapp::IsStringIecType(t)) return UaShape::Str;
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
                            static_cast<UA_Int32>(e->ProgramCount()));
    if (k == "uptimeMs") return SetScalarI64(value, static_cast<UA_Int64>(e->UptimeMs()));
    if (k == "projectPath") return SetScalarString(value, e->ProjectPathSnapshot());
    return UA_STATUSCODE_BADNOTFOUND;
}

// 客户端写入的标量 -> IrValue（形态不符直接拒绝，避免把字符串写进数值节点）
bool VariantToIr(const UA_Variant& v, UaShape shape, IrValue* out)
{
    if (v.type == nullptr || v.data == nullptr || !UA_Variant_isScalar(&v)) return false;
    const void* d = v.data;
    const UA_DataType* t = v.type;
    // 字符串节点只收 UA String。能不能写由节点权限决定（符号配置可以点名
    // readWrite），到了这里就只剩形态校验：数值写字符串槽、字符串写数值槽都拒绝。
    if (shape == UaShape::Str) {
        if (t != &UA_TYPES[UA_TYPES_STRING]) return false;
        const UA_String& s = *static_cast<const UA_String*>(d);
        *out = IrValue::FromStr(
            std::string(s.length > 0 && s.data != nullptr
                            ? reinterpret_cast<const char*>(s.data)
                            : "",
                        s.length));
        return true;
    }
    if (t == &UA_TYPES[UA_TYPES_STRING]) return false;
    if (t == &UA_TYPES[UA_TYPES_BOOLEAN]) {
        *out = IrValue(*(const UA_Boolean*)d ? 1LL : 0LL);
        return true;
    }
    if (t == &UA_TYPES[UA_TYPES_FLOAT]) {
        const double fv = static_cast<double>(*(const UA_Float*)d);
        if (!std::isfinite(fv)) return false;
        *out = IrValue::FromReal(fv);
        return true;
    }
    if (t == &UA_TYPES[UA_TYPES_DOUBLE]) {
        const double dv = *(const UA_Double*)d;
        if (!std::isfinite(dv)) return false;
        *out = IrValue::FromReal(dv);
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
    // 只写节点（CODESYS 访问权 write-only / {attribute 'symbol' := 'write'}）：
    // AccessLevel 已去掉读位；读回调也必须拒绝，否则客户端绕过访问位照读。
    if (!ctx->readable) return UA_STATUSCODE_BADNOTREADABLE;
    try {
        if (ctx->status) return FillStatus(ctx, value);
        IrValue v(static_cast<long long>(0));
        if (!ctx->unionBase.empty()) {
            ctx->engine->TryGetValue(ctx->unionBase, v);
            const std::uint64_t rawBits = static_cast<std::uint64_t>(v.AsInt());
            if (ctx->shape == UaShape::Float) {
                std::uint32_t u32 = static_cast<std::uint32_t>(rawBits & 0xFFFFFFFFu);
                float f = 0.0f;
                std::memcpy(&f, &u32, sizeof(f));
                return SetScalarF32(value, f);
            }
            if (ctx->shape == UaShape::Double) {
                double d = 0.0;
                std::memcpy(&d, &rawBits, sizeof(d));
                return SetScalarF64(value, d);
            }
        } else {
            ctx->engine->TryGetValue(ctx->name, v);
        }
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

UA_StatusCode WriteCb(UA_Server*, const UA_NodeId* sessionId, void*, const UA_NodeId*, void* nodeContext,
                      const UA_NumericRange*, const UA_DataValue* value)
{
    NodeCtx* ctx = static_cast<NodeCtx*>(nodeContext);
    if (ctx == nullptr || ctx->engine == nullptr) return UA_STATUSCODE_BADINTERNALERROR;
    if (ctx->status || !ctx->writable) return UA_STATUSCODE_BADNOTWRITABLE;
    if (ctx->authState != nullptr && sessionId != nullptr) {
        std::lock_guard<std::mutex> lk(ctx->authState->sessMtx);
        const auto it = ctx->authState->sessionCanWrite.find(UA_NodeId_hash(sessionId));
        if (it != ctx->authState->sessionCanWrite.end() && !it->second) {
            ctx->engine->Log("[审计] OPC UA 拒绝无写权限会话写入变量「" + ctx->name + "」");
            return UA_STATUSCODE_BADUSERACCESSDENIED;
        }
    }
    if (value == nullptr || !value->hasValue) return UA_STATUSCODE_BADTYPEMISMATCH;
    IrValue iv;
    if (!VariantToIr(value->value, ctx->shape, &iv)) return UA_STATUSCODE_BADTYPEMISMATCH;
    try {
        std::string targetName = ctx->name;
        IrValue writeVal = iv;
        if (!ctx->unionBase.empty()) {
            // 联合体成员视图写入：按位打包回基槽（32 位成员保留基槽高 32 位，64 位成员整槽覆写）
            targetName = ctx->unionBase;
            IrValue cur(static_cast<long long>(0));
            ctx->engine->TryGetValue(ctx->unionBase, cur);
            std::uint64_t rawBits = static_cast<std::uint64_t>(cur.AsInt());
            if (ctx->shape == UaShape::Float) {
                const float f = static_cast<float>(iv.AsReal());
                std::uint32_t u32 = 0;
                std::memcpy(&u32, &f, sizeof(u32));
                rawBits = (rawBits & 0xFFFFFFFF00000000ULL) | static_cast<std::uint64_t>(u32);
            } else if (ctx->shape == UaShape::Double) {
                const double d = iv.AsReal();
                std::memcpy(&rawBits, &d, sizeof(rawBits));
            } else if (ctx->shape == UaShape::Int64) {
                rawBits = static_cast<std::uint64_t>(iv.AsInt());
            } else if (ctx->shape == UaShape::Bool) {
                rawBits = (rawBits & ~1ULL) | (iv.AsInt() != 0 ? 1ULL : 0ULL);
            } else {
                const std::uint32_t u32 = static_cast<std::uint32_t>(iv.AsInt());
                rawBits = (rawBits & 0xFFFFFFFF00000000ULL) | static_cast<std::uint64_t>(u32);
            }
            writeVal = IrValue(static_cast<long long>(rawBits));
        }
        std::map<std::string, IrValue> upd{{targetName, writeVal}};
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
    SessionAuthState authState;
    std::vector<std::unique_ptr<NodeCtx>> ctxs;  // 节点上下文：生命周期随服务端
    std::vector<ObjectNode> objects;             // 聚合符号的容器节点（GetMap kind=object）
};

OpcUaServer::OpcUaServer(RuntimeEngine& engine)
    : engine_(engine), impl_(std::make_unique<Impl>())
{
    impl_->authState.engine = &engine;
}

void OpcUaServer::SetAuthenticator(AuthCallback cb)
{
    std::lock_guard<std::mutex> lk(mtx_);
    impl_->authState.auth = std::move(cb);
}

OpcUaServer::~OpcUaServer() { Stop(); }

std::string OpcUaServer::Endpoint(const std::string& host) const
{
    std::lock_guard<std::mutex> lk(mtx_);
    const std::string h = host.empty() ? "127.0.0.1" : host;
    return "opc.tcp://" + h + ":" + std::to_string(port_);
}

std::uint16_t OpcUaServer::Port() const
{
    std::lock_guard<std::mutex> lk(mtx_);
    return port_;
}

std::uint16_t OpcUaServer::NsIndex() const
{
    std::lock_guard<std::mutex> lk(mtx_);
    return nsIdx_;
}

bool OpcUaServer::AddressSpaceStale() const
{
    if (!running_.load(std::memory_order_relaxed)) return false;
    std::lock_guard<std::mutex> lk(mtx_);   // builtGen_ 在 StartLocked 里写
    return builtGen_ != engine_.LoadGeneration();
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
        ctx->authState = &impl_->authState;
        UA_VariableAttributes a = UA_VariableAttributes_default;
        a.displayName = UA_LOCALIZEDTEXT(const_cast<char*>("zh-CN"),
                                         const_cast<char*>(ctx->label.c_str()));
        a.dataType = UA_NODEID_NUMERIC(0, DataTypeIdOf(ctx->shape));
        a.valueRank = UA_VALUERANK_SCALAR;
        a.accessLevel = (ctx->readable ? UA_ACCESSLEVELMASK_CURRENTREAD : 0) |
                        (ctx->writable ? UA_ACCESSLEVELMASK_CURRENTWRITE : 0);
        a.userAccessLevel = a.accessLevel;
        // 声明注释进 Description：CODESYS 的扩展 OPC UA 信息把注释带进符号表，
        // 客户端浏览节点时能直接看到变量含义（空注释不建空属性）。
        if (!ctx->description.empty())
            a.description = UA_LOCALIZEDTEXT(
                const_cast<char*>("zh-CN"),
                const_cast<char*>(ctx->description.c_str()));
        UA_CallbackValueSource src;
        src.read = &ReadCb;
        src.write = ctx->writable ? &WriteCb : nullptr;  // 写回调为空 = 节点只读
        const std::string& browse = ctx->browse.empty() ? ctx->name : ctx->browse;
        // addNode_finish 会用 useVariableTypeAttributes 做一次**内部读**（取当前值做类型
        // 校验），那不是客户端读：只写节点在这里临时放开读位，建完立刻恢复。AccessLevel
        // 仍按最终权限写死（只写），客户端读仍会被 ReadCb 拒绝。
        const bool readable = ctx->readable;
        ctx->readable = true;
        const UA_StatusCode r = UA_Server_addCallbackValueSourceVariableNode(
            srv, UA_NODEID_STRING(nsIdx_, const_cast<char*>(ctx->ident.c_str())), parent,
            UA_NODEID_NUMERIC(0, UA_NS0ID_HASCOMPONENT),
            UA_QUALIFIEDNAME(nsIdx_, const_cast<char*>(browse.c_str())),
            UA_NODEID_NUMERIC(0, UA_NS0ID_BASEDATAVARIABLETYPE), a, src, ctx, nullptr);
        ctx->readable = readable;
        if (r != UA_STATUSCODE_GOOD) {
            err = std::string("OPC UA: 添加变量节点失败 ") + ctx->name + ": " +
                  UA_StatusCode_name(r);
            return false;
        }
        return true;
    };
    // 聚合符号的容器节点：结构体/数组在地址空间里是一棵子树，不是一个标量节点
    auto addObjectNode = [&](const UA_NodeId& parent, const std::string& ident,
                             const std::string& browseName,
                             const std::string& label,
                             const std::string& description) -> bool {
        UA_ObjectAttributes a = UA_ObjectAttributes_default;
        a.displayName =
            UA_LOCALIZEDTEXT(const_cast<char*>("zh-CN"),
                             const_cast<char*>(label.c_str()));
        if (!description.empty())
            a.description = UA_LOCALIZEDTEXT(
                const_cast<char*>("zh-CN"),
                const_cast<char*>(description.c_str()));
        const UA_StatusCode r = UA_Server_addObjectNode(
            srv, UA_NODEID_STRING(nsIdx_, const_cast<char*>(ident.c_str())), parent,
            UA_NODEID_NUMERIC(0, UA_NS0ID_HASCOMPONENT),
            UA_QUALIFIEDNAME(nsIdx_, const_cast<char*>(browseName.c_str())),
            UA_NODEID_NUMERIC(0, UA_NS0ID_BASEOBJECTTYPE), a, nullptr, nullptr);
        if (r != UA_STATUSCODE_GOOD) {
            err = std::string("OPC UA: 添加对象节点失败 ") + browseName + ": " +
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
    // 用导出集而非全量表：符号配置里取消勾选的符号**不建节点**。地址空间只在
    // Start() 建一次，所以改符号配置后要重启 OPC UA 才生效（设备页"应用"即重起）。
    const UA_NodeId varsParent = UA_NODEID_STRING(nsIdx_, const_cast<char*>("Vars"));
    const auto& types = engine_.ExportVarTypes();
    const StTypeTable& typeTable = engine_.Types();
    const ProjectDoc& proj = engine_.Project();
    auto lowerAscii = [](const std::string& s) {
        std::string out = s;
        for (char& c : out)
            c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        return out;
    };
    // 从 stTypes 原文提取类型定义前的注释（作为对象节点 Description 的回退）
    auto extractTypeComment = [&proj, &lowerAscii](const std::string& typeName) -> std::string {
        if (proj.stTypes.empty() || typeName.empty()) return {};
        const std::string lowSrc = lowerAscii(proj.stTypes);
        const std::string want = lowerAscii(typeName);
        std::size_t pos = 0;
        while ((pos = lowSrc.find(want, pos)) != std::string::npos) {
            std::size_t after = pos + want.size();
            while (after < lowSrc.size() && (lowSrc[after] == ' ' || lowSrc[after] == '\t')) ++after;
            if (after < lowSrc.size() && lowSrc[after] == ':') {
                std::size_t lineStart = proj.stTypes.rfind('\n', pos);
                lineStart = (lineStart == std::string::npos) ? 0 : lineStart + 1;
                if (lineStart > 1) {
                    std::size_t prevEnd = lineStart - 1;
                    while (prevEnd > 0 && (proj.stTypes[prevEnd - 1] == '\r' || proj.stTypes[prevEnd - 1] == ' ' || proj.stTypes[prevEnd - 1] == '\t')) --prevEnd;
                    std::size_t prevStart = proj.stTypes.rfind('\n', prevEnd > 0 ? prevEnd - 1 : 0);
                    prevStart = (prevStart == std::string::npos) ? 0 : prevStart + 1;
                    std::string prevLine = proj.stTypes.substr(prevStart, prevEnd - prevStart);
                    while (!prevLine.empty() && (prevLine.front() == ' ' || prevLine.front() == '\t')) prevLine.erase(0, 1);
                    if (prevLine.size() >= 2 && prevLine.rfind("//", 0) == 0) {
                        std::string c = prevLine.substr(2);
                        while (!c.empty() && c.front() == ' ') c.erase(0, 1);
                        return c;
                    }
                    if (prevLine.size() >= 4 && prevLine.rfind("(*", 0) == 0 && prevLine.substr(prevLine.size() - 2) == "*)") {
                        std::string c = prevLine.substr(2, prevLine.size() - 4);
                        while (!c.empty() && c.front() == ' ') c.erase(0, 1);
                        while (!c.empty() && c.back() == ' ') c.pop_back();
                        return c;
                    }
                }
                break;
            }
            pos += want.size();
        }
        return {};
    };
    // 结构体/数组展开出来的叶子名：工程里可能同时把它们当顶层变量登记过
    // （轴结构体就显式登记了 "AX0.Id"/"AX0.bSim"）。同一个 NodeId 建两次会让
    // 整个地址空间构建失败，所以先记下来，后面同名条目跳过。
    std::set<std::string> expandedLeaves;
    for (const auto& [name, type] : types) {
        if (expandedLeaves.count(lowerAscii(name))) continue;

        // 聚合符号（结构体/数组）：建对象节点 + 每个叶子一个变量子节点。
        // 叶子名就是解释器里的平面槽名（"G_S.A"），上位机按 BrowseName 一路
        // 点下去读的就是那个槽 —— 中间不做名字变换是刻意的。
        std::vector<StTypeLeaf> visible;
        if (StIsAggregateType(typeTable, type)) {
            std::vector<StTypeLeaf> leaves;
            std::string why;
            const bool fullExpanded = StExpandTypeLeaves(typeTable, name, type, leaves, why);
            if (!fullExpanded && leaves.empty()) {
                // 完全展开不了才退回单节点
                engine_.Log("OPC UA: 符号「" + name + "」（" + type +
                            "）按单节点发布，未展开：" + why);
            } else {
                if (!fullExpanded && !leaves.empty()) {
                    // >512 叶子上限：部分展开前 512 个子节点，不退回单节点
                    engine_.Log("OPC UA: 符号「" + name + "」（" + type +
                                "）超过叶子上限，已部分展开前 " + std::to_string(leaves.size()) +
                                " 个子节点（" + why + "）");
                }
                std::size_t attrHidden = 0;
                for (const auto& leaf : leaves) {
                    // 成员级 {attribute 'symbol' := 'none'} = 这个子节点不发布
                    if (SymbolAccessOf(proj, leaf.path, leaf.attrs) ==
                        SymbolAccess::None) {
                        ++attrHidden;
                        continue;
                    }
                    if (IsVarExported(proj, leaf.path)) visible.push_back(leaf);
                }
                if (attrHidden > 0)
                    engine_.Log("OPC UA: 符号「" + name + "」有 " +
                                std::to_string(attrHidden) +
                                " 个子节点声明属性为 none，不发布");
                if (visible.empty()) {
                    engine_.Log("OPC UA: 符号「" + name + "」的子节点全部被取消导出，不建节点");
                    continue;
                }
            }
        } else {
            // UNION 联合体展开：成员作为只读视图子节点挂在对象节点下，读基槽按位重解释
            std::string core = type;
            const std::vector<StStructMember>* unionMembers = nullptr;
            for (const auto& kv : typeTable.unions) {
                if (lowerAscii(kv.first) == lowerAscii(core)) { unionMembers = &kv.second; break; }
            }
            if (unionMembers != nullptr && !unionMembers->empty()) {
                const std::string ident = "var." + name;
                std::string rootComment = SymbolCommentOf(proj, name);
                if (rootComment.empty()) rootComment = extractTypeComment(core);
                if (!addObjectNode(varsParent, ident, name, name, rootComment)) return false;
                ObjectNode obj;
                obj.ident = ident;
                obj.name = name;
                obj.type = type;
                obj.description = rootComment;
                const UA_NodeId objId = UA_NODEID_STRING(nsIdx_, const_cast<char*>(ident.c_str()));
                for (const auto& m : *unionMembers) {
                    const std::string leafPath = name + "." + m.name;
                    if (SymbolAccessOf(proj, leafPath, m.attrs) == SymbolAccess::None) continue;
                    auto ctx = std::make_unique<NodeCtx>();
                    ctx->engine = &engine_;
                    ctx->name = leafPath;
                    ctx->unionBase = name;
                    ctx->browse = m.name;
                    ctx->label = m.name;
                    ctx->parent = name;
                    ctx->type = m.type;
                    ctx->shape = ShapeOfType(m.type);
                    ctx->status = false;
                    ctx->readable = true;
                    ctx->writable = false;
                    ctx->description = SymbolCommentOf(proj, leafPath, m.comment);
                    ctx->ident = "var." + leafPath;
                    NodeCtx* raw = ctx.get();
                    if (!addVarNode(objId, raw)) return false;
                    impl_->ctxs.push_back(std::move(ctx));
                    ++obj.children;
                }
                impl_->objects.push_back(std::move(obj));
                continue;
            }
        }
        if (!visible.empty()) {
            const std::string ident = "var." + name;
            std::string rootComment = SymbolCommentOf(proj, name);
            if (rootComment.empty()) rootComment = extractTypeComment(type);
            if (!addObjectNode(varsParent, ident, name, name, rootComment)) return false;
            ObjectNode obj;
            obj.ident = ident;
            obj.name = name;
            obj.type = type;
            obj.description = rootComment;
            const UA_NodeId objId = UA_NODEID_STRING(nsIdx_, const_cast<char*>(ident.c_str()));
            for (const auto& leaf : visible) {
                auto ctx = std::make_unique<NodeCtx>();
                ctx->engine = &engine_;
                ctx->name = leaf.path;
                std::string browse = leaf.path.size() > name.size()
                                         ? leaf.path.substr(name.size())
                                         : std::string();
                if (!browse.empty() && browse[0] == '.') browse.erase(0, 1);
                ctx->browse = browse;
                ctx->label = browse;
                ctx->parent = name;
                ctx->type = leaf.type;
                ctx->shape = ShapeOfType(leaf.type);
                ctx->status = false;
                // 权限按**完整叶子名**查：符号配置可以点名 "G_S.A" 单独设成只读，
                // 也可以只点名 "G_S"（SymbolAccessOf 会向上找根）；声明属性同理，
                // 且成员级属性（leaf.attrs）比根声明属性更具体、优先。
                const SymbolRights rights =
                    SymbolRightsOf(proj, leaf.path, leaf.type, leaf.attrs);
                ctx->readable = rights.readable;
                ctx->writable = rights.writable;
                // 成员注释优先（CODESYS 扩展 OPC UA 信息的"包含属性"）：成员自己
                // 写了说明就用它，没写才回退根符号的声明注释。
                ctx->description = SymbolCommentOf(proj, leaf.path, leaf.comment);
                ctx->ident = "var." + leaf.path;
                NodeCtx* raw = ctx.get();
                if (!addVarNode(objId, raw)) return false;
                impl_->ctxs.push_back(std::move(ctx));
                expandedLeaves.insert(lowerAscii(leaf.path));
                ++obj.children;
            }
            impl_->objects.push_back(std::move(obj));
            continue;
        }

        auto ctx = std::make_unique<NodeCtx>();
        ctx->engine = &engine_;
        ctx->name = name;
        ctx->label = name;
        ctx->type = type;
        ctx->shape = ShapeOfType(type);
        ctx->status = false;
        // 读写权限来自符号配置与声明属性：默认按类型（字符串族只读），可被
        // readOnly / readWrite / writeOnly 名单或 {attribute 'symbol'} 收窄。
        // 字符串节点在强制可写时真的能写（WriteCb 支持字符串并按声明容量截断），
        // 不是只把 accessLevel 亮出来；只写节点的读回调也会拒绝。
        const SymbolRights rights = SymbolRightsOf(proj, name, type);
        ctx->readable = rights.readable;
        ctx->writable = rights.writable;
        ctx->description = SymbolCommentOf(proj, name);
        ctx->ident = std::string("var.") + name;
        NodeCtx* raw = ctx.get();
        if (!addVarNode(varsParent, raw)) return false;
        impl_->ctxs.push_back(std::move(ctx));
    }

    for (auto& ctx : impl_->ctxs)
        ctx->nodeIdStr = "ns=" + std::to_string(nsIdx_) + ";s=" + ctx->ident;
    for (auto& o : impl_->objects)
        o.nodeIdStr = "ns=" + std::to_string(nsIdx_) + ";s=" + o.ident;
    return true;
}

bool OpcUaServer::Start(std::uint16_t port, std::string& err)
{
    std::lock_guard<std::mutex> lk(mtx_);
    return StartLocked(port, err);
}

bool OpcUaServer::Restart(std::string& err)
{
    std::lock_guard<std::mutex> lk(mtx_);
    // 沿用当前实际端口：客户端记的是 opc.tcp://host:<port>，换端口等于断联。
    // 从未起过（port_ == 0）就无从谈起，如实报错而不是悄悄起在随机端口上。
    const std::uint16_t port = port_;
    if (port == 0) {
        err = "OPC UA 尚未启动过，无法原地重建地址空间";
        return false;
    }
    StopLocked();
    return StartLocked(port, err);
}

bool OpcUaServer::StartLocked(std::uint16_t port, std::string& err)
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
    // 接入设备「用户和组」鉴权：放行 Anonymous 与 UserName 两种 Token 上送，
    // 具体是否允许登录及是否具备写权限由 activateSession 实时回调 impl_->auth 判定。
    {
        static auto uaLoginCb = [](const UA_String*, const UA_ByteString*, size_t,
                                   const UA_UsernamePasswordLogin*, void**, void*) -> UA_StatusCode {
            return UA_STATUSCODE_GOOD;
        };
        const UA_String policyNone = UA_STRING_STATIC("http://opcfoundation.org/UA/SecurityPolicy#None");
        // open62541 当前无 TLS 编译开关（SecurityPolicy#None），需显式开启 allowNonePolicyPassword
        // 才允许在 ActivateSession 中接收 UserNameIdentityToken。
        cfg.allowNonePolicyPassword = UA_TRUE;
        // 传入占位凭据以令 open62541 在 Endpoint 上对外通告 UserName UserTokenPolicy；
        // 真实账号校验全部由 activateSession 中的 impl_->authState.auth 回调完成。
        const UA_UsernamePasswordLogin dummyLogin = {
            UA_STRING_STATIC("__cb__"), UA_STRING_STATIC("__cb__")
        };
        if (cfg.accessControl.clear != nullptr) cfg.accessControl.clear(&cfg.accessControl);
        const UA_StatusCode acRc = UA_AccessControl_defaultWithLoginCallback(
            &cfg, UA_TRUE, &policyNone, 1, &dummyLogin, uaLoginCb, &impl_->authState);
        if (acRc != UA_STATUSCODE_GOOD) {
            UA_ServerConfig_clear(&cfg);
            err = std::string("OPC UA 鉴权插件初始化失败: ") + UA_StatusCode_name(acRc);
            return false;
        }
        impl_->authState.origActivateSession = cfg.accessControl.activateSession;
        impl_->authState.origCloseSession = cfg.accessControl.closeSession;
    }
    UA_Server* srv = UA_Server_newWithConfig(&cfg);
    if (srv == nullptr) {
        UA_ServerConfig_clear(&cfg);
        err = "OPC UA: UA_Server_newWithConfig 失败";
        return false;
    }
    {
        std::lock_guard<std::mutex> lk(OpcUaServerMapMutex());
        OpcUaServerMap()[srv] = &impl_->authState;
    }
    {
        UA_ServerConfig* liveCfg = UA_Server_getConfig(srv);
        liveCfg->accessControl.activateSession =
            [](UA_Server* s, UA_AccessControl* ac, const UA_EndpointDescription* ep,
               const UA_ByteString* secCert, const UA_NodeId* sessionId,
               const UA_ExtensionObject* userIdentityToken, void** sessionContext) -> UA_StatusCode {
                SessionAuthState* im = nullptr;
                {
                    std::lock_guard<std::mutex> lk(OpcUaServerMapMutex());
                    const auto it = OpcUaServerMap().find(s);
                    if (it != OpcUaServerMap().end()) im = it->second;
                }
                if (im != nullptr && im->auth) {
                    bool isAnon = false;
                    std::string user, pass;
                    if (userIdentityToken == nullptr ||
                        userIdentityToken->encoding == UA_EXTENSIONOBJECT_ENCODED_NOBODY ||
                        userIdentityToken->content.decoded.type == &UA_TYPES[UA_TYPES_ANONYMOUSIDENTITYTOKEN]) {
                        isAnon = true;
                    } else if (userIdentityToken->content.decoded.type == &UA_TYPES[UA_TYPES_USERNAMEIDENTITYTOKEN]) {
                        const auto* tok = static_cast<const UA_UserNameIdentityToken*>(
                            userIdentityToken->content.decoded.data);
                        if (tok != nullptr) {
                            if (tok->userName.data != nullptr && tok->userName.length > 0)
                                user.assign(reinterpret_cast<const char*>(tok->userName.data),
                                            tok->userName.length);
                            if (tok->password.data != nullptr && tok->password.length > 0)
                                pass.assign(reinterpret_cast<const char*>(tok->password.data),
                                            tok->password.length);
                        }
                    } else {
                        return UA_STATUSCODE_BADIDENTITYTOKENINVALID;
                    }
                    const int perm = im->auth(user, pass, isAnon);
                    if (perm < 0) {
                        if (im->engine != nullptr)
                            im->engine->Log("[审计] OPC UA 登录拒绝（" +
                                            (isAnon ? std::string("匿名") : ("用户「" + user + "」")) + "）");
                        return UA_STATUSCODE_BADUSERACCESSDENIED;
                    }
                    if (sessionId != nullptr) {
                        std::lock_guard<std::mutex> lk(im->sessMtx);
                        im->sessionCanWrite[UA_NodeId_hash(sessionId)] = (perm > 0);
                    }
                }
                if (im != nullptr && im->origActivateSession != nullptr)
                    return im->origActivateSession(s, ac, ep, secCert, sessionId,
                                                   userIdentityToken, sessionContext);
                return UA_STATUSCODE_GOOD;
            };
        liveCfg->accessControl.closeSession =
            [](UA_Server* s, UA_AccessControl* ac, const UA_NodeId* sessionId, void* sessionContext) {
                SessionAuthState* im = nullptr;
                {
                    std::lock_guard<std::mutex> lk(OpcUaServerMapMutex());
                    const auto it = OpcUaServerMap().find(s);
                    if (it != OpcUaServerMap().end()) im = it->second;
                }
                if (im != nullptr && sessionId != nullptr) {
                    std::lock_guard<std::mutex> lk(im->sessMtx);
                    im->sessionCanWrite.erase(UA_NodeId_hash(sessionId));
                }
                if (im != nullptr && im->origCloseSession != nullptr)
                    im->origCloseSession(s, ac, sessionId, sessionContext);
            };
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
    builtGen_ = engine_.LoadGeneration();  // 地址空间对应的工程代次（LoadAndCompile 与 OnlineChange 均递增，见 AddressSpaceStale）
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
    std::lock_guard<std::mutex> lk(mtx_);
    StopLocked();
}

void OpcUaServer::StopLocked()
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
        {
            std::lock_guard<std::mutex> lk(OpcUaServerMapMutex());
            OpcUaServerMap().erase(static_cast<const UA_Server*>(server_));
        }
        {
            std::lock_guard<std::mutex> lk(impl_->authState.sessMtx);
            impl_->authState.sessionCanWrite.clear();
        }
        UA_Server_delete(static_cast<UA_Server*>(server_));  // 连同配置一并释放
        server_ = nullptr;
    }
    impl_->ctxs.clear();
    impl_->objects.clear();
    engine_.Log("OPC UA 已停止");
}

nlohmann::json OpcUaServer::NodesJson() const
{
    std::lock_guard<std::mutex> lk(mtx_);
    nlohmann::json arr = nlohmann::json::array();
    // 对象节点（结构体/数组的容器）排在前：它们是树的中间层。子节点带 parent，
    // 顶层符号没有这个键 —— 上位机建树时不必自己解析名字里的点/方括号。
    for (const auto& o : impl_->objects) {
        nlohmann::json n = {{"nodeId", o.nodeIdStr},
                            {"name", o.name},
                            {"type", o.type},
                            {"kind", "object"},
                            {"label", o.name},
                            {"children", o.children},
                            {"ro", true},
                            {"read", true},
                            {"write", false}};
        if (!o.description.empty()) n["description"] = o.description;
        arr.push_back(std::move(n));
    }
    for (const auto& ctx : impl_->ctxs) {
        nlohmann::json n = {{"nodeId", ctx->nodeIdStr},
                            {"name", ctx->name},
                            {"type", ctx->type},
                            {"kind", ctx->status ? "status" : "var"},
                            {"label", ctx->label},
                            {"ro", !ctx->writable},
                            {"read", ctx->readable},
                            {"write", ctx->writable}};
        if (!ctx->parent.empty()) n["parent"] = ctx->parent;
        if (!ctx->description.empty()) n["description"] = ctx->description;
        arr.push_back(std::move(n));
    }
    return arr;
}

}  // namespace rt
}  // namespace ladderapp
