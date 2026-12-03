// LA1 设备通信协议实现：帧编解码 + 应答构造（见 DeviceProtocol.hpp 头注释）。
#include "ladderapp/common/DeviceProtocol.hpp"

#include <cstring>

namespace ladderapp {
namespace proto {

namespace {

void PutU16(std::string& out, std::uint16_t v) {
    out.push_back(static_cast<char>((v >> 8) & 0xFF));
    out.push_back(static_cast<char>(v & 0xFF));
}

void PutU32(std::string& out, std::uint32_t v) {
    out.push_back(static_cast<char>((v >> 24) & 0xFF));
    out.push_back(static_cast<char>((v >> 16) & 0xFF));
    out.push_back(static_cast<char>((v >> 8) & 0xFF));
    out.push_back(static_cast<char>(v & 0xFF));
}

std::uint16_t GetU16(const unsigned char* p) {
    return static_cast<std::uint16_t>((p[0] << 8) | p[1]);
}

std::uint32_t GetU32(const unsigned char* p) {
    return (static_cast<std::uint32_t>(p[0]) << 24) |
           (static_cast<std::uint32_t>(p[1]) << 16) |
           (static_cast<std::uint32_t>(p[2]) << 8) |
           static_cast<std::uint32_t>(p[3]);
}

}  // namespace

const char* ServiceName(Service s) {
    switch (s) {
        case Service::Hello:       return "Hello";
        case Service::Ping:        return "Ping";
        case Service::Error:       return "Error";
        case Service::Login:       return "Login";
        case Service::Logout:      return "Logout";
        case Service::GetState:    return "GetState";
        case Service::SetState:    return "SetState";
        case Service::Download:    return "Download";
        case Service::GetSrc:      return "GetSrc";
        case Service::GetProg:     return "GetProg";
        case Service::GetVars:     return "GetVars";
        case Service::SetVars:     return "SetVars";
        case Service::ForceVars:   return "ForceVars";
        case Service::ReleaseForce: return "ReleaseForce";
        case Service::GetForces:   return "GetForces";
        case Service::GetTime:     return "GetTime";
        case Service::SetTime:     return "SetTime";
        case Service::GetNet:      return "GetNet";
        case Service::SetNet:      return "SetNet";
        case Service::Identify:    return "Identify";
        case Service::GetSettings: return "GetSettings";
        case Service::SetSettings: return "SetSettings";
        case Service::GetUsers:    return "GetUsers";
        case Service::SetUsers:    return "SetUsers";
        case Service::GetApp:      return "GetApp";
        case Service::GetTaskStats: return "GetTaskStats";
        case Service::GetTrace: return "GetTrace";
        case Service::SetTrace: return "SetTrace";
        case Service::GetLog:      return "GetLog";
        case Service::GetMap:      return "GetMap";
        case Service::GetMemory:   return "GetMemory";
        case Service::GetDiag:     return "GetDiag";
        case Service::AckDiag:     return "AckDiag";
        case Service::ClearDiag:   return "ClearDiag";
        case Service::ResetWarn:   return "ResetWarn";
        case Service::ClearPersistent: return "ClearPersistent";
        case Service::GetAlarms:   return "GetAlarms";
        case Service::AckAlarms:   return "AckAlarms";
        case Service::RaiseAlarmEvent: return "RaiseAlarmEvent";
        case Service::SetBreakpoints: return "SetBreakpoints";
        case Service::DebugControl:   return "DebugControl";
        case Service::GetDebugStatus: return "GetDebugStatus";
    }
    return "Unknown";
}

std::string ServiceName(std::uint16_t code) {
    return ServiceName(static_cast<Service>(code));
}

const char* ErrName(int code) {
    switch (code) {
        case kOk:          return "Ok";
        case kBadRequest:  return "BadRequest";
        case kUnsupported: return "Unsupported";
        case kNotLoaded:   return "NotLoaded";
        case kPermission:  return "Permission";
        case kBusy:        return "Busy";
        case kInternal:    return "Internal";
        case kTimeout:     return "Timeout";
        case kProtocol:    return "Protocol";
        case kTransport:   return "Transport";
        case kForbidden:   return "Forbidden";
    }
    return "Unknown";
}

std::string Frame::Encode() const {
    const std::string& body = payload.empty() ? std::string("{}") : payload;
    std::string out;
    out.reserve(kHeaderSize + body.size());
    out.append(kMagic, 4);
    PutU16(out, kVersion);
    PutU16(out, service);
    PutU32(out, seq);
    PutU32(out, static_cast<std::uint32_t>(body.size()));
    out.append(body);
    return out;
}

Frame Frame::Make(Service svc, std::uint32_t seqValue, const json& body) {
    Frame f;
    f.service = static_cast<std::uint16_t>(svc);
    f.seq = seqValue;
    f.payload = body.is_null() ? std::string("{}") : body.dump();
    return f;
}

void FrameReader::Feed(const char* data, std::size_t n) {
    if (n == 0) return;
    buf_.append(data, n);
}

FrameReader::Result FrameReader::Next(Frame& out) {
    if (!error_.empty()) return Result::Error;
    if (buf_.size() < kHeaderSize) return Result::NeedMore;

    const auto* h = reinterpret_cast<const unsigned char*>(buf_.data());
    if (std::memcmp(h, kMagic, 4) != 0) {
        error_ = "帧头 magic 不符（非 LA1 帧）";
        buf_.clear();
        return Result::Error;
    }
    const std::uint16_t ver = GetU16(h + 4);
    if (ver != kVersion) {
        error_ = "协议版本不支持: " + std::to_string(ver) +
                 "（本端要求 " + std::to_string(kVersion) + "）";
        buf_.clear();
        return Result::Error;
    }
    const std::uint32_t len = GetU32(h + 12);
    if (len > kMaxPayload) {
        error_ = "负载超长: " + std::to_string(len);
        buf_.clear();
        return Result::Error;
    }
    if (buf_.size() < kHeaderSize + len) return Result::NeedMore;

    out.service = GetU16(h + 6);
    out.seq = GetU32(h + 8);
    out.payload.assign(buf_.data() + kHeaderSize, len);
    buf_.erase(0, kHeaderSize + len);
    return Result::Frame;
}

json MakeOk() { return json{{"ok", true}}; }

json MakeOk(json body) {
    if (!body.is_object()) body = json::object();
    body["ok"] = true;
    return body;
}

json MakeErr(int code, const std::string& msg) {
    return json{{"ok", false}, {"code", code}, {"message", msg}};
}

int ReplyCode(const json& r) {
    if (!r.is_object()) return kProtocol;
    if (r.value("ok", false)) return kOk;
    return r.value("code", kProtocol);
}

std::string ReplyMessage(const json& r) {
    if (!r.is_object()) return "非对象应答";
    if (r.value("ok", false)) return std::string();
    return r.value("message", std::string());
}

}  // namespace proto
}  // namespace ladderapp
