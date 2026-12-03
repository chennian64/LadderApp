#define PLC_CLIENT_C_EXPORTS
#include "plc_client_c.h"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>

#include <nlohmann/json.hpp>

#include "NetSock.h"
#include "ladderapp/common/DeviceProtocol.hpp"

using json = nlohmann::json;
using namespace ladderapp;

namespace {

char* AllocCString(const std::string& s) {
    char* p = static_cast<char*>(std::malloc(s.size() + 1));
    if (!p) return nullptr;
    std::memcpy(p, s.data(), s.size());
    p[s.size()] = '\0';
    return p;
}

plc_status_t MapProtoErr(int code) {
    switch (code) {
        case proto::kOk:          return PLC_OK;
        case proto::kBadRequest:  return PLC_ERR_INVALID_ARG;
        case proto::kUnsupported: return PLC_ERR_UNSUPPORTED;
        case proto::kNotLoaded:   return PLC_ERR_NOT_LOADED;
        case proto::kPermission:  return PLC_ERR_FORBIDDEN;
        case proto::kBusy:        return PLC_ERR_BUSY;
        case proto::kTimeout:     return PLC_ERR_TIMEOUT;
        case proto::kProtocol:    return PLC_ERR_PARSE;
        case proto::kTransport:   return PLC_ERR_NET;
        case proto::kForbidden:   return PLC_ERR_FORBIDDEN;
        default:                  return PLC_ERR_INTERNAL;
    }
}

}  // namespace

struct plc_cli_s {
    rt::netsock::TcpClient tcp;
    proto::FrameReader reader;
    std::uint32_t seq = 1;
    std::string token;
    mutable std::mutex mtx;
    std::string lastError;

    void SetError(std::string msg) {
        lastError = std::move(msg);
    }

    plc_status_t RequestLocked(std::uint16_t svc, json reqBody, int timeoutMs, json& outResp) {
        if (!tcp.Connected()) {
            SetError("client not connected");
            return PLC_ERR_NET;
        }
        if (!reqBody.is_object()) reqBody = json::object();
        if (!token.empty() && !reqBody.contains("token")) {
            reqBody["token"] = token;
        }
        const std::uint32_t mySeq = seq++;
        if (seq == 0) seq = 1;

        proto::Frame f;
        f.service = svc;
        f.seq = mySeq;
        f.payload = reqBody.dump();
        const std::string wire = f.Encode();
        if (!tcp.Send(wire)) {
            tcp.Close();
            reader.Reset();
            SetError("failed to send LA1 frame");
            return PLC_ERR_NET;
        }

        const int waitMs = timeoutMs > 0 ? timeoutMs : 4000;
        const auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(waitMs);
        for (;;) {
            proto::Frame respFrame;
            auto r = reader.Next(respFrame);
            if (r == proto::FrameReader::Result::Error) {
                tcp.Close();
                SetError("protocol error: " + reader.Error());
                reader.Reset();
                return PLC_ERR_PARSE;
            }
            if (r == proto::FrameReader::Result::Frame) {
                if (respFrame.seq != mySeq) {
                    continue;  // stale response
                }
                try {
                    outResp = json::parse(respFrame.payload);
                } catch (const std::exception& ex) {
                    SetError(std::string("invalid JSON response: ") + ex.what());
                    return PLC_ERR_PARSE;
                }
                if (!proto::IsOk(outResp)) {
                    const int code = proto::ReplyCode(outResp);
                    const std::string msg = proto::ReplyMessage(outResp);
                    SetError(msg.empty() ? proto::ErrName(code) : msg);
                    return MapProtoErr(code);
                }
                lastError.clear();
                return PLC_OK;
            }
            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline) {
                SetError("request timeout");
                return PLC_ERR_TIMEOUT;
            }
            const int remMs = static_cast<int>(
                std::chrono::duration_cast<std::chrono::milliseconds>(deadline - now).count());
            std::string chunk;
            if (!tcp.ReadSome(chunk, (std::max)(1, remMs))) {
                if (!tcp.Connected()) {
                    reader.Reset();
                    SetError("connection closed by peer");
                    return PLC_ERR_NET;
                }
                SetError("request timeout");
                return PLC_ERR_TIMEOUT;
            }
            reader.Feed(chunk);
        }
    }
};

extern "C" {

PLC_CLIENT_API plc_cli_t PLC_CALL plc_cli_create(void) {
    try {
        std::string initErr;
        if (!rt::netsock::Init(initErr)) return nullptr;
        return new plc_cli_s();
    } catch (...) {
        return nullptr;
    }
}

PLC_CLIENT_API void PLC_CALL plc_cli_destroy(plc_cli_t cli) {
    delete cli;
}

PLC_CLIENT_API const char* PLC_CALL plc_cli_last_error(plc_cli_t cli) {
    if (!cli) return "invalid client handle";
    std::lock_guard<std::mutex> lk(cli->mtx);
    return cli->lastError.c_str();
}

PLC_CLIENT_API void PLC_CALL plc_cli_free_string(char* p) {
    std::free(p);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_connect(
    plc_cli_t cli, const char* host, uint16_t port, int32_t timeout_ms) {
    if (!cli || !host || host[0] == '\0' || port == 0) return PLC_ERR_INVALID_ARG;
    try {
        std::lock_guard<std::mutex> lk(cli->mtx);
        cli->reader.Reset();
        cli->tcp.Close();
        const int tmo = timeout_ms > 0 ? timeout_ms : 3000;
        if (!cli->tcp.Connect(host, port, tmo)) {
            cli->SetError(std::string("failed to connect to ") + host + ":" + std::to_string(port));
            return PLC_ERR_NET;
        }
        cli->lastError.clear();
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_CLIENT_API void PLC_CALL plc_cli_disconnect(plc_cli_t cli) {
    if (!cli) return;
    std::lock_guard<std::mutex> lk(cli->mtx);
    cli->tcp.Close();
    cli->reader.Reset();
}

PLC_CLIENT_API int32_t PLC_CALL plc_cli_is_connected(plc_cli_t cli) {
    if (!cli) return 0;
    std::lock_guard<std::mutex> lk(cli->mtx);
    return cli->tcp.Connected() ? 1 : 0;
}

PLC_CLIENT_API void PLC_CALL plc_cli_set_token(plc_cli_t cli, const char* token) {
    if (!cli) return;
    std::lock_guard<std::mutex> lk(cli->mtx);
    cli->token = token ? std::string(token) : std::string();
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_login(
    plc_cli_t cli, const char* user, const char* password,
    int32_t timeout_ms, char** out_resp_json) {
    if (!cli || !user || !password) return PLC_ERR_INVALID_ARG;
    try {
        std::lock_guard<std::mutex> lk(cli->mtx);
        json resp;
        const plc_status_t st = cli->RequestLocked(
            static_cast<std::uint16_t>(proto::Service::Login),
            json{{"user", user}, {"password", password}},
            timeout_ms, resp);
        if (st == PLC_OK && resp.contains("token") && resp["token"].is_string()) {
            cli->token = resp["token"].get<std::string>();
        }
        if (out_resp_json && !resp.is_null()) {
            *out_resp_json = AllocCString(resp.dump());
        }
        return st;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_logout(plc_cli_t cli, int32_t timeout_ms) {
    if (!cli) return PLC_ERR_INVALID_ARG;
    try {
        std::lock_guard<std::mutex> lk(cli->mtx);
        json resp;
        const plc_status_t st = cli->RequestLocked(
            static_cast<std::uint16_t>(proto::Service::Logout),
            json::object(), timeout_ms, resp);
        cli->token.clear();
        return st;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_request(
    plc_cli_t cli, uint16_t service_code, const char* req_json,
    int32_t timeout_ms, char** out_resp_json) {
    if (!cli) return PLC_ERR_INVALID_ARG;
    try {
        json req = json::object();
        if (req_json && req_json[0] != '\0') {
            req = json::parse(req_json);
            if (!req.is_object()) return PLC_ERR_PARSE;
        }
        std::lock_guard<std::mutex> lk(cli->mtx);
        json resp;
        const plc_status_t st = cli->RequestLocked(service_code, std::move(req), timeout_ms, resp);
        if (out_resp_json && !resp.is_null()) {
            *out_resp_json = AllocCString(resp.dump());
        }
        return st;
    } catch (const json::exception& ex) {
        std::lock_guard<std::mutex> lk(cli->mtx);
        cli->SetError(ex.what());
        return PLC_ERR_PARSE;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_hello(
    plc_cli_t cli, int32_t timeout_ms, char** out_resp_json) {
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::Hello), "{}", timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_state(
    plc_cli_t cli, int32_t timeout_ms, char** out_resp_json) {
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::GetState), "{}", timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_set_state(
    plc_cli_t cli, const char* state_text, int32_t timeout_ms, char** out_resp_json) {
    if (!state_text) return PLC_ERR_INVALID_ARG;
    const json req = {{"state", state_text}};
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::SetState),
                           req.dump().c_str(), timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_download(
    plc_cli_t cli, int32_t online_change, const char* project_json,
    int32_t timeout_ms, char** out_resp_json) {
    if (!project_json) return PLC_ERR_INVALID_ARG;
    const json req = {{"mode", online_change ? "change" : "full"}, {"text", project_json}};
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::Download),
                           req.dump().c_str(), timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_vars(
    plc_cli_t cli, const char* names_json_or_null,
    int32_t timeout_ms, char** out_resp_json) {
    json req = json::object();
    if (names_json_or_null && names_json_or_null[0] != '\0') {
        try {
            req["names"] = json::parse(names_json_or_null);
        } catch (...) {
            return PLC_ERR_PARSE;
        }
    }
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::GetVars),
                           req.dump().c_str(), timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_set_vars(
    plc_cli_t cli, const char* vars_json,
    int32_t timeout_ms, char** out_resp_json) {
    if (!vars_json) return PLC_ERR_INVALID_ARG;
    try {
        const json req = {{"vars", json::parse(vars_json)}};
        return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::SetVars),
                               req.dump().c_str(), timeout_ms, out_resp_json);
    } catch (...) {
        return PLC_ERR_PARSE;
    }
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_force_vars(
    plc_cli_t cli, const char* vars_json,
    int32_t timeout_ms, char** out_resp_json) {
    if (!vars_json) return PLC_ERR_INVALID_ARG;
    try {
        const json req = {{"vars", json::parse(vars_json)}};
        return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::ForceVars),
                               req.dump().c_str(), timeout_ms, out_resp_json);
    } catch (...) {
        return PLC_ERR_PARSE;
    }
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_release_force(
    plc_cli_t cli, const char* names_json_or_null, int32_t release_all,
    int32_t timeout_ms, char** out_resp_json) {
    json req = json::object();
    if (release_all) {
        req["all"] = true;
    } else if (names_json_or_null && names_json_or_null[0] != '\0') {
        try {
            req["names"] = json::parse(names_json_or_null);
        } catch (...) {
            return PLC_ERR_PARSE;
        }
    } else {
        return PLC_ERR_INVALID_ARG;
    }
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::ReleaseForce),
                           req.dump().c_str(), timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_alarms(
    plc_cli_t cli, size_t max_events, const char* lang,
    int32_t timeout_ms, char** out_resp_json) {
    json req = {{"maxEvents", max_events}};
    if (lang && lang[0] != '\0') req["lang"] = lang;
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::GetAlarms),
                           req.dump().c_str(), timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_ack_alarms(
    plc_cli_t cli, const char* req_json,
    int32_t timeout_ms, char** out_resp_json) {
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::AckAlarms),
                           req_json ? req_json : "{\"all\":true}", timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_diags(
    plc_cli_t cli, size_t max_entries, int32_t timeout_ms, char** out_resp_json) {
    const json req = {{"max", max_entries}};
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::GetDiag),
                           req.dump().c_str(), timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_logs(
    plc_cli_t cli, size_t max_entries, int32_t timeout_ms, char** out_resp_json) {
    const json req = {{"max", max_entries == 0 ? 200 : max_entries}};
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::GetLog),
                           req.dump().c_str(), timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_task_stats(
    plc_cli_t cli, int32_t timeout_ms, char** out_resp_json) {
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::GetTaskStats),
                           "{}", timeout_ms, out_resp_json);
}

PLC_CLIENT_API plc_status_t PLC_CALL plc_cli_get_trace(
    plc_cli_t cli, const char* name, size_t max_points,
    int32_t timeout_ms, char** out_resp_json) {
    json req = {{"max", max_points}};
    if (name && name[0] != '\0') req["name"] = name;
    return plc_cli_request(cli, static_cast<uint16_t>(proto::Service::GetTrace),
                           req.dump().c_str(), timeout_ms, out_resp_json);
}

}  // extern "C"
