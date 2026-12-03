#define PLC_RUNTIME_C_EXPORTS
#include "plc_runtime_c.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <nlohmann/json.hpp>

#include "DeviceServer.h"
#include "ModbusServer.h"
#include "OpcUaServer.h"
#include "RuntimeEngine.h"

using json = nlohmann::json;
using namespace ladderapp;
using namespace ladderapp::rt;

namespace {

// SOEM EtherCAT master DLL is process-global single-instance.
std::atomic<bool> g_realEtherCatActive{false};

char* AllocCString(const std::string& s) {
    char* p = static_cast<char*>(std::malloc(s.size() + 1));
    if (!p) return nullptr;
    std::memcpy(p, s.data(), s.size());
    p[s.size()] = '\0';
    return p;
}

plc_run_state_t ToCRunState(RunState s) {
    switch (s) {
        case RunState::Running: return PLC_STATE_RUNNING;
        case RunState::Paused:  return PLC_STATE_PAUSED;
        default:                return PLC_STATE_STOPPED;
    }
}

bool FromCRunState(plc_run_state_t s, RunState& out) {
    switch (s) {
        case PLC_STATE_STOPPED: out = RunState::Stopped; return true;
        case PLC_STATE_RUNNING: out = RunState::Running; return true;
        case PLC_STATE_PAUSED:  out = RunState::Paused;  return true;
        default: return false;
    }
}

plc_status_t MapLoadRc(int rc) {
    switch (rc) {
        case 0: return PLC_OK;
        case 1: return PLC_ERR_PARSE;
        default: return PLC_ERR_COMPILE;
    }
}

json IrValueToJson(const IrValue& v) {
    switch (v.kind) {
        case IrValue::Kind::Real:
            return std::isfinite(v.d) ? json(v.d) : json(nullptr);
        case IrValue::Kind::Str:
            return json(v.s);
        case IrValue::Kind::Int:
        default:
            return json(v.i);
    }
}

bool JsonToIrValue(const json& j, const std::string& typeHint, IrValue& out) {
    const bool wantReal = (typeHint == "REAL" || typeHint == "LREAL");
    const bool wantStr = (typeHint == "STRING" || typeHint == "WSTRING" || typeHint == "CHAR");
    if (j.is_boolean()) {
        out = IrValue(j.get<bool>() ? 1LL : 0LL);
        return true;
    }
    if (j.is_number_integer()) {
        const long long iv = j.get<long long>();
        if (wantReal) out = IrValue::FromReal(static_cast<double>(iv));
        else out = IrValue(iv);
        return true;
    }
    if (j.is_number_float()) {
        const double dv = j.get<double>();
        if (!std::isfinite(dv)) return false;
        out = IrValue::FromReal(dv);
        return true;
    }
    if (j.is_string()) {
        if (wantStr || typeHint.empty()) {
            out = IrValue::FromStr(j.get<std::string>());
            return true;
        }
        return false;
    }
    return false;
}

bool TraceEdgeFromString(const std::string& s, TraceEdge& out) {
    return TraceEdgeFromName(s, out);
}

json TraceConfigToJsonObj(const TraceConfig& c) {
    return json{
        {"task", c.task},
        {"vars", c.vars},
        {"decimation", c.decimation},
        {"capacity", c.capacity},
        {"triggerVar", c.triggerVar},
        {"triggerEdge", TraceEdgeName(c.triggerEdge)},
        {"triggerExpr", c.triggerExpr},
        {"triggerLevel", c.triggerLevel},
        {"triggerTolerance", c.triggerTolerance},
        {"triggerHysteresis", c.triggerHysteresis},
        {"preTrigger", c.preTrigger},
        {"postTrigger", c.postTrigger},
        {"repeatTrigger", c.repeatTrigger}
    };
}

}  // namespace

struct plc_rt_s {
    RuntimeEngine engine;
    std::unique_ptr<DeviceServer> deviceServer;
    std::unique_ptr<ModbusServer> modbusServer;
    std::unique_ptr<OpcUaServer> opcUaServer;

    bool ownsRealEtherCat = false;
    int32_t desiredDevPort = 0;     // -1 = project, 0 = off, >0 = explicit
    int32_t desiredModbusPort = 0;
    int32_t desiredOpcUaPort = 0;

    mutable std::mutex errMtx;
    std::string lastError;

    // Dedicated async callback dispatcher so user callbacks never run inside RuntimeEngine locks/scan thread.
    struct CbEvent {
        enum Kind { Log, Diag, State } kind;
        std::string jsonPayload;
        int32_t oldState = 0;
        int32_t newState = 0;
    };
    std::mutex cbMtx;
    std::condition_variable cbCv;
    std::deque<CbEvent> cbQueue;
    std::thread cbThread;
    bool cbStop = false;
    bool cbStarted = false;

    plc_log_cb logCb = nullptr;
    void* logUserData = nullptr;
    plc_diag_cb diagCb = nullptr;
    void* diagUserData = nullptr;
    plc_state_cb stateCb = nullptr;
    void* stateUserData = nullptr;

    void SetError(std::string msg) {
        std::lock_guard<std::mutex> lk(errMtx);
        lastError = std::move(msg);
    }

    void ClearError() {
        std::lock_guard<std::mutex> lk(errMtx);
        lastError.clear();
    }

    void EnsureCbThreadLocked() {
        if (cbStarted) return;
        cbStarted = true;
        cbStop = false;
        cbThread = std::thread([this] { CallbackLoop(); });
    }

    void EnqueueEvent(CbEvent ev) {
        std::lock_guard<std::mutex> lk(cbMtx);
        if (cbStop) return;
        if (cbQueue.size() >= 4096) cbQueue.pop_front();
        cbQueue.push_back(std::move(ev));
        EnsureCbThreadLocked();
        cbCv.notify_one();
    }

    void StopCbThread() {
        {
            std::lock_guard<std::mutex> lk(cbMtx);
            if (!cbStarted) return;
            cbStop = true;
            cbCv.notify_all();
        }
        if (cbThread.joinable()) cbThread.join();
        std::lock_guard<std::mutex> lk(cbMtx);
        cbQueue.clear();
        cbStarted = false;
    }

    void CallbackLoop() {
        for (;;) {
            CbEvent ev;
            plc_log_cb lcb = nullptr;
            void* lud = nullptr;
            plc_diag_cb dcb = nullptr;
            void* dud = nullptr;
            plc_state_cb scb = nullptr;
            void* sud = nullptr;
            {
                std::unique_lock<std::mutex> lk(cbMtx);
                cbCv.wait(lk, [this] { return cbStop || !cbQueue.empty(); });
                if (cbStop && cbQueue.empty()) break;
                ev = std::move(cbQueue.front());
                cbQueue.pop_front();
                lcb = logCb; lud = logUserData;
                dcb = diagCb; dud = diagUserData;
                scb = stateCb; sud = stateUserData;
            }
            try {
                if (ev.kind == CbEvent::Log && lcb) lcb(lud, ev.jsonPayload.c_str());
                else if (ev.kind == CbEvent::Diag && dcb) dcb(dud, ev.jsonPayload.c_str());
                else if (ev.kind == CbEvent::State && scb) scb(sud, ev.oldState, ev.newState);
            } catch (...) {
                // Never let exceptions escape SDK dispatcher thread.
            }
        }
    }

    void AutoStartConfiguredServers() {
        const auto proj = engine.ProjectSnapshot();
        auto resolvePort = [](int32_t desired, std::uint16_t projPort) -> int32_t {
            if (desired == -1) return static_cast<int32_t>(projPort);
            return desired;
        };
        const int32_t mbPort = resolvePort(desiredModbusPort, proj.network.modbusServerPort);
        const int32_t uaPort = resolvePort(desiredOpcUaPort, proj.network.opcUaServerPort);
        const int32_t devPort = resolvePort(desiredDevPort, proj.network.deviceServerPort);

        if (mbPort > 0 && (!modbusServer || !modbusServer->Running())) {
            modbusServer = std::make_unique<ModbusServer>(engine);
            std::string err;
            modbusServer->Start(static_cast<std::uint16_t>(mbPort), err);
        }
        if (uaPort > 0 && (!opcUaServer || !opcUaServer->Running())) {
            opcUaServer = std::make_unique<OpcUaServer>(engine);
            std::string err;
            opcUaServer->Start(static_cast<std::uint16_t>(uaPort), err);
        }
        if (devPort > 0 && (!deviceServer || !deviceServer->Running())) {
            deviceServer = std::make_unique<DeviceServer>(engine);
            deviceServer->SetInterop(modbusServer.get(), opcUaServer.get());
            std::string err;
            deviceServer->Start(static_cast<std::uint16_t>(devPort), err);
        } else if (deviceServer && deviceServer->Running()) {
            deviceServer->SetInterop(modbusServer.get(), opcUaServer.get());
        }
    }

    ~plc_rt_s() {
        engine.SetLogObserver(nullptr);
        engine.SetDiagObserver(nullptr);
        engine.SetStateObserver(nullptr);
        if (deviceServer) deviceServer->Stop();
        if (opcUaServer) opcUaServer->Stop();
        if (modbusServer) modbusServer->Stop();
        engine.Quit();
        if (ownsRealEtherCat) {
            g_realEtherCatActive.store(false, std::memory_order_release);
            ownsRealEtherCat = false;
        }
        StopCbThread();
    }
};

namespace {

plc_status_t WriteOutputJson(char** out, const json& j) {
    if (!out) return PLC_ERR_INVALID_ARG;
    *out = AllocCString(j.dump());
    return *out ? PLC_OK : PLC_ERR_INTERNAL;
}

}  // namespace

extern "C" {

PLC_RUNTIME_API void PLC_CALL plc_rt_options_init(plc_rt_options_t* opts) {
    if (!opts) return;
    std::memset(opts, 0, sizeof(*opts));
    opts->struct_size = static_cast<uint32_t>(sizeof(plc_rt_options_t));
    opts->cycle_us = 0;
    opts->fake_mode = 0;
    opts->io_mode = nullptr;
    opts->boot_dir = nullptr;
    opts->native_include_dir = nullptr;
    opts->device_server_port = 0;
    opts->modbus_port = 0;
    opts->opcua_port = 0;
    opts->log_capacity = 0;
}

PLC_RUNTIME_API plc_rt_t PLC_CALL plc_rt_create(const plc_rt_options_t* opts) {
    try {
        auto* rt = new plc_rt_s();
        if (opts && opts->struct_size >= sizeof(uint32_t)) {
            if (opts->struct_size >= offsetof(plc_rt_options_t, cycle_us) + sizeof(int32_t) &&
                opts->cycle_us > 0) {
                rt->engine.SetCycleUs(opts->cycle_us);
            }
            if (opts->struct_size >= offsetof(plc_rt_options_t, fake_mode) + sizeof(int32_t)) {
                rt->engine.SetFakeMode(opts->fake_mode != 0);
            }
            if (opts->struct_size >= offsetof(plc_rt_options_t, io_mode) + sizeof(const char*) &&
                opts->io_mode && opts->io_mode[0] != '\0') {
                rt->engine.SetIoMode(opts->io_mode);
            }
            if (opts->struct_size >= offsetof(plc_rt_options_t, boot_dir) + sizeof(const char*) &&
                opts->boot_dir && opts->boot_dir[0] != '\0') {
                rt->engine.SetBootDir(opts->boot_dir);
            }
            if (opts->struct_size >= offsetof(plc_rt_options_t, native_include_dir) + sizeof(const char*) &&
                opts->native_include_dir && opts->native_include_dir[0] != '\0') {
                rt->engine.SetNativeIncludeDirs({opts->native_include_dir});
            }
            if (opts->struct_size >= offsetof(plc_rt_options_t, device_server_port) + sizeof(int32_t)) {
                rt->desiredDevPort = opts->device_server_port;
            }
            if (opts->struct_size >= offsetof(plc_rt_options_t, modbus_port) + sizeof(int32_t)) {
                rt->desiredModbusPort = opts->modbus_port;
            }
            if (opts->struct_size >= offsetof(plc_rt_options_t, opcua_port) + sizeof(int32_t)) {
                rt->desiredOpcUaPort = opts->opcua_port;
            }
            if (opts->struct_size >= offsetof(plc_rt_options_t, log_capacity) + sizeof(uint32_t) &&
                opts->log_capacity > 0) {
                rt->engine.SetLogCapacity(opts->log_capacity);
            }
        }
        return rt;
    } catch (...) {
        return nullptr;
    }
}

PLC_RUNTIME_API void PLC_CALL plc_rt_destroy(plc_rt_t rt) {
    delete rt;
}

PLC_RUNTIME_API const char* PLC_CALL plc_rt_last_error(plc_rt_t rt) {
    if (!rt) return "invalid runtime handle";
    std::lock_guard<std::mutex> lk(rt->errMtx);
    return rt->lastError.c_str();
}

PLC_RUNTIME_API const char* PLC_CALL plc_rt_version(void) {
    return kRuntimeVersion;
}

PLC_RUNTIME_API void PLC_CALL plc_rt_free_string(char* p) {
    std::free(p);
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_load_file(
    plc_rt_t rt, const char* project_path, const char* include_dir) {
    if (!rt || !project_path || project_path[0] == '\0') return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        const int rc = rt->engine.LoadAndCompile(
            project_path, include_dir ? std::string(include_dir) : std::string());
        if (rc != 0) {
            rt->SetError("LoadAndCompile failed with rc=" + std::to_string(rc));
            return MapLoadRc(rc);
        }
        rt->AutoStartConfiguredServers();
        return PLC_OK;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        rt->SetError("unknown exception in plc_rt_load_file");
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_load_json(
    plc_rt_t rt, const char* project_json, const char* include_dir) {
    if (!rt || !project_json || project_json[0] == '\0') return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        const std::string text(project_json);
        const int rc = rt->engine.LoadAndCompileText(
            text, include_dir ? std::string(include_dir) : std::string());
        if (rc != 0) {
            rt->SetError("LoadAndCompileText failed with rc=" + std::to_string(rc));
            return MapLoadRc(rc);
        }
        rt->engine.SetBootProjectText(text);
        rt->AutoStartConfiguredServers();
        return PLC_OK;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        rt->SetError("unknown exception in plc_rt_load_json");
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_load_boot(plc_rt_t rt) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        std::string err;
        if (!rt->engine.LoadBootProject(&err)) {
            rt->SetError(err.empty() ? "LoadBootProject failed" : err);
            return PLC_ERR_IO;
        }
        rt->engine.RestoreAlarmHistory();
        rt->AutoStartConfiguredServers();
        return PLC_OK;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        rt->SetError("unknown exception in plc_rt_load_boot");
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_save_boot(plc_rt_t rt) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        std::string err;
        if (!rt->engine.SaveBootProject(&err)) {
            rt->SetError(err.empty() ? "SaveBootProject failed" : err);
            return PLC_ERR_IO;
        }
        return PLC_OK;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_online_change(
    plc_rt_t rt, const char* project_json, char** out_report_json) {
    if (!rt || !project_json) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        std::vector<std::string> diags;
        double compileMs = 0.0;
        double switchMs = 0.0;
        const int rc = rt->engine.OnlineChange(project_json, &diags, &compileMs, &switchMs);
        json rep = {
            {"ok", rc == 0},
            {"code", rc},
            {"compileMs", compileMs},
            {"switchMs", switchMs},
            {"diagnostics", diags}
        };
        if (out_report_json) {
            *out_report_json = AllocCString(rep.dump());
            if (!*out_report_json) return PLC_ERR_INTERNAL;
        }
        if (rc == 0) {
            rt->engine.SetBootProjectText(project_json);
            return PLC_OK;
        }
        if (!diags.empty()) rt->SetError(diags.front());
        else rt->SetError("OnlineChange failed with rc=" + std::to_string(rc));
        if (rc == 4) return PLC_ERR_NOT_LOADED;
        if (rc == 1) return PLC_ERR_PARSE;
        return PLC_ERR_COMPILE;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_dump_program(
    plc_rt_t rt, char** out_prog_json) {
    if (!rt || !out_prog_json) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        if (!rt->engine.Loaded()) {
            rt->SetError("project not loaded");
            return PLC_ERR_NOT_LOADED;
        }
        std::string err;
        std::string text = rt->engine.DumpProgramFile(err);
        if (text.empty()) {
            rt->SetError(err.empty() ? "DumpProgramFile failed" : err);
            return PLC_ERR_INTERNAL;
        }
        *out_prog_json = AllocCString(text);
        return *out_prog_json ? PLC_OK : PLC_ERR_INTERNAL;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_compile_check(
    const char* project_json, const char* include_dir, char** out_diags_json) {
    if (!project_json || !out_diags_json) return PLC_ERR_INVALID_ARG;
    try {
        RuntimeEngine staging;
        staging.SetFakeMode(true);
        const int rc = staging.LoadAndCompileText(
            project_json, include_dir ? std::string(include_dir) : std::string(),
            /*skipNetwork=*/true);
        json diags = json::array();
        for (const auto& d : staging.Diagnostics(0)) {
            diags.push_back({
                {"code", d.code},
                {"severity", d.severity},
                {"source", d.source},
                {"line", d.line},
                {"col", d.col},
                {"text", d.text}
            });
        }
        for (const auto& ov : staging.MemoryOverflows()) {
            diags.push_back({
                {"code", -1},
                {"severity", kDiagError},
                {"source", "memory"},
                {"line", 0},
                {"col", 0},
                {"text", ov}
            });
        }
        json rep = {
            {"ok", rc == 0},
            {"returnCode", rc},
            {"diagnostics", diags}
        };
        *out_diags_json = AllocCString(rep.dump());
        if (!*out_diags_json) return PLC_ERR_INTERNAL;
        return MapLoadRc(rc);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_list_adapters(
    plc_rt_t rt, char** out_adapters_json) {
    if (!rt || !out_adapters_json) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        std::vector<std::string> adapters;
        std::string err;
        if (!rt->engine.ListAdapters(adapters, err)) {
            rt->SetError(err);
            return PLC_ERR_ETHERCAT;
        }
        return WriteOutputJson(out_adapters_json, json(adapters));
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_ethercat(
    plc_rt_t rt, const char* adapter_name) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        if (!rt->engine.FakeMode()) {
            bool expected = false;
            if (!rt->ownsRealEtherCat &&
                !g_realEtherCatActive.compare_exchange_strong(expected, true, std::memory_order_acq_rel)) {
                rt->SetError("real EtherCAT master is already active in this process");
                return PLC_ERR_BUSY;
            }
            rt->ownsRealEtherCat = true;
        }
        std::string err;
        const std::string adp = adapter_name ? std::string(adapter_name) : std::string();
        if (!rt->engine.StartEtherCat(adp, err)) {
            if (rt->ownsRealEtherCat && !rt->engine.FakeMode()) {
                g_realEtherCatActive.store(false, std::memory_order_release);
                rt->ownsRealEtherCat = false;
            }
            rt->SetError(err.empty() ? "StartEtherCat failed" : err);
            return PLC_ERR_ETHERCAT;
        }
        return PLC_OK;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_scan(plc_rt_t rt) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        rt->engine.StartScanThread();
        rt->engine.SetState(RunState::Running);
        return PLC_OK;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_stop_scan(plc_rt_t rt) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        rt->engine.SetState(RunState::Stopped);
        return PLC_OK;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_set_state(
    plc_rt_t rt, plc_run_state_t state) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    RunState s = RunState::Stopped;
    if (!FromCRunState(state, s)) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        if (s == RunState::Running) {
            rt->engine.StartScanThread();
        }
        rt->engine.SetState(s);
        return PLC_OK;
    } catch (const std::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_INTERNAL;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_state(
    plc_rt_t rt, plc_run_state_t* out_state) {
    if (!rt || !out_state) return PLC_ERR_INVALID_ARG;
    *out_state = ToCRunState(rt->engine.State());
    return PLC_OK;
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_status_json(
    plc_rt_t rt, char** out_status_json) {
    if (!rt || !out_status_json) return PLC_ERR_INVALID_ARG;
    try {
        const RunState st = rt->engine.State();
        const json j = {
            {"state", StateName(st)},
            {"stateCode", static_cast<int>(ToCRunState(st))},
            {"loaded", rt->engine.Loaded()},
            {"fakeMode", rt->engine.FakeMode()},
            {"ioMode", rt->engine.IoMode()},
            {"cycleUs", rt->engine.EffectiveCycleUs()},
            {"basePeriodUs", rt->engine.BasePeriodUs()},
            {"programCount", rt->engine.ProgramCount()},
            {"pouCount", rt->engine.PouCount()},
            {"uptimeMs", rt->engine.UptimeMs()},
            {"loadGeneration", rt->engine.LoadGeneration()},
            {"taskFaulted", rt->engine.TaskFaulted()},
            {"unackedErrors", rt->engine.UnackedErrorCount()},
            {"deviceServerPort", rt->deviceServer ? rt->deviceServer->Port() : 0},
            {"modbusPort", rt->modbusServer ? rt->modbusServer->Port() : 0},
            {"opcUaPort", rt->opcUaServer ? rt->opcUaServer->Port() : 0}
        };
        return WriteOutputJson(out_status_json, j);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_reset(plc_rt_t rt, int32_t cold) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        if (!rt->engine.Loaded()) return PLC_ERR_NOT_LOADED;
        if (!rt->engine.Reset(cold != 0)) {
            rt->SetError("reset rejected in current state");
            return PLC_ERR_STATE;
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_reset_origin(plc_rt_t rt) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        std::string err;
        if (!rt->engine.ResetOrigin(&err)) {
            rt->SetError(err.empty() ? "ResetOrigin failed" : err);
            return PLC_ERR_IO;
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_single_cycle(plc_rt_t rt) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        if (!rt->engine.Loaded()) return PLC_ERR_NOT_LOADED;
        if (!rt->engine.SingleCycle()) {
            rt->SetError("single cycle requires Stopped or Paused state");
            return PLC_ERR_STATE;
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_task_control(
    plc_rt_t rt, const char* task_name, plc_task_action_t action) {
    if (!rt || !task_name || task_name[0] == '\0') return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        bool ok = false;
        if (action == PLC_TASK_START) ok = rt->engine.StartTask(task_name);
        else if (action == PLC_TASK_STOP) ok = rt->engine.StopTask(task_name);
        else if (action == PLC_TASK_RESET) ok = rt->engine.ResetTask(task_name);
        else return PLC_ERR_INVALID_ARG;
        return ok ? PLC_OK : PLC_ERR_NOT_FOUND;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_set_breakpoints_json(
    plc_rt_t rt, const char* bps_json) {
    if (!rt || !bps_json) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        const json j = json::parse(bps_json);
        if (!j.is_array()) return PLC_ERR_PARSE;
        std::vector<std::pair<int, int>> bps;
        bps.reserve(j.size());
        for (const auto& item : j) {
            if (!item.is_object() || !item.contains("seg") || !item.contains("pc"))
                return PLC_ERR_PARSE;
            bps.emplace_back(item.at("seg").get<int>(), item.at("pc").get<int>());
        }
        if (!rt->engine.DebugSetBreakpoints(bps)) {
            rt->SetError("breakpoints unsupported in native execution mode");
            return PLC_ERR_UNSUPPORTED;
        }
        return PLC_OK;
    } catch (const json::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_PARSE;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_step(plc_rt_t rt) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        if (!rt->engine.DebugStep()) return PLC_ERR_UNSUPPORTED;
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_continue(plc_rt_t rt) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        if (!rt->engine.DebugContinue()) return PLC_ERR_UNSUPPORTED;
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_disable(plc_rt_t rt) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->engine.DebugDisable();
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_debug_status_json(
    plc_rt_t rt, char** out_debug_json) {
    if (!rt || !out_debug_json) return PLC_ERR_INVALID_ARG;
    try {
        const DebugStatus st = rt->engine.DebugQuery();
        const json j = {
            {"paused", st.paused},
            {"seg", st.seg},
            {"pc", st.pc},
            {"breakCount", st.breakCount},
            {"native", st.native},
            {"state", StateName(st.state)}
        };
        return WriteOutputJson(out_debug_json, j);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_i64(
    plc_rt_t rt, const char* name, int64_t* out_val) {
    if (!rt || !name || !out_val) return PLC_ERR_INVALID_ARG;
    try {
        IrValue v;
        if (!rt->engine.TryGetValue(name, v)) return PLC_ERR_NOT_FOUND;
        *out_val = v.AsInt();
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_f64(
    plc_rt_t rt, const char* name, double* out_val) {
    if (!rt || !name || !out_val) return PLC_ERR_INVALID_ARG;
    try {
        IrValue v;
        if (!rt->engine.TryGetValue(name, v)) return PLC_ERR_NOT_FOUND;
        *out_val = v.AsReal();
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_str(
    plc_rt_t rt, const char* name, char* out_buf, size_t buf_size, size_t* out_len) {
    if (!rt || !name) return PLC_ERR_INVALID_ARG;
    try {
        IrValue v;
        if (!rt->engine.TryGetValue(name, v)) return PLC_ERR_NOT_FOUND;
        const std::string& s = (v.kind == IrValue::Kind::Str)
                                   ? v.s
                                   : (v.kind == IrValue::Kind::Real ? std::to_string(v.d)
                                                                    : std::to_string(v.i));
        if (out_len) *out_len = s.size();
        if (out_buf && buf_size > 0) {
            const size_t n = std::min(buf_size - 1, s.size());
            std::memcpy(out_buf, s.data(), n);
            out_buf[n] = '\0';
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_i64(
    plc_rt_t rt, const char* name, int64_t val) {
    if (!rt || !name) return PLC_ERR_INVALID_ARG;
    try {
        std::vector<std::string> skipped;
        const auto types = rt->engine.VarTypesSnapshot();
        auto it = types.find(name);
        IrValue iv(static_cast<long long>(val));
        if (it != types.end() && (it->second == "REAL" || it->second == "LREAL")) {
            iv = IrValue::FromReal(static_cast<double>(val));
        }
        const std::size_t n = rt->engine.SetValues({{name, iv}}, &skipped);
        return n > 0 ? PLC_OK : PLC_ERR_NOT_FOUND;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_f64(
    plc_rt_t rt, const char* name, double val) {
    if (!rt || !name || !std::isfinite(val)) return PLC_ERR_INVALID_ARG;
    try {
        std::vector<std::string> skipped;
        const std::size_t n = rt->engine.SetValues({{name, IrValue::FromReal(val)}}, &skipped);
        return n > 0 ? PLC_OK : PLC_ERR_NOT_FOUND;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_str(
    plc_rt_t rt, const char* name, const char* val) {
    if (!rt || !name || !val) return PLC_ERR_INVALID_ARG;
    try {
        std::vector<std::string> skipped;
        const std::size_t n = rt->engine.SetValues({{name, IrValue::FromStr(val)}}, &skipped);
        return n > 0 ? PLC_OK : PLC_ERR_NOT_FOUND;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_batch(
    plc_rt_t rt,
    const char* const* names,
    size_t count,
    plc_value_t* out_vals,
    uint8_t* out_found,
    char* str_arena,
    size_t str_arena_bytes) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    if (count > 0 && (!names || !out_vals)) return PLC_ERR_INVALID_ARG;
    try {
        std::vector<std::string> keys;
        keys.reserve(count);
        for (size_t i = 0; i < count; ++i) {
            keys.emplace_back(names[i] ? names[i] : "");
        }
        const auto snap = rt->engine.VarValues(keys);
        size_t arenaPos = 0;
        for (size_t i = 0; i < count; ++i) {
            auto& ov = out_vals[i];
            std::memset(&ov, 0, sizeof(ov));
            auto it = snap.find(keys[i]);
            if (it == snap.end()) {
                if (out_found) out_found[i] = 0;
                continue;
            }
            if (out_found) out_found[i] = 1;
            const IrValue& v = it->second;
            ov.kind = static_cast<int32_t>(v.kind);
            ov.i64 = v.i;
            ov.f64 = v.d;
            if (v.kind == IrValue::Kind::Str && str_arena && arenaPos < str_arena_bytes) {
                const size_t avail = str_arena_bytes - arenaPos;
                const size_t copyLen = std::min(avail - 1, v.s.size());
                char* dst = str_arena + arenaPos;
                std::memcpy(dst, v.s.data(), copyLen);
                dst[copyLen] = '\0';
                ov.str = dst;
                arenaPos += copyLen + 1;
            }
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_read_vars_json(
    plc_rt_t rt, const char* names_json_or_null, char** out_vars_json) {
    if (!rt || !out_vars_json) return PLC_ERR_INVALID_ARG;
    try {
        std::map<std::string, IrValue> snap;
        if (names_json_or_null && names_json_or_null[0] != '\0') {
            const json nj = json::parse(names_json_or_null);
            if (!nj.is_array()) return PLC_ERR_PARSE;
            std::vector<std::string> names;
            for (const auto& item : nj) {
                if (item.is_string()) names.push_back(item.get<std::string>());
            }
            snap = rt->engine.VarValues(names);
        } else {
            snap = rt->engine.VarValues();
        }
        json vars = json::object();
        for (const auto& [k, v] : snap) {
            vars[k] = IrValueToJson(v);
        }
        return WriteOutputJson(out_vars_json, vars);
    } catch (const json::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_PARSE;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_vars_json(
    plc_rt_t rt, const char* vars_json, char** out_result_json) {
    if (!rt || !vars_json) return PLC_ERR_INVALID_ARG;
    try {
        const json j = json::parse(vars_json);
        if (!j.is_object()) return PLC_ERR_PARSE;
        const auto types = rt->engine.VarTypesSnapshot();
        std::map<std::string, IrValue> vals;
        std::vector<std::string> badType;
        for (auto it = j.begin(); it != j.end(); ++it) {
            auto tit = types.find(it.key());
            const std::string t = (tit != types.end()) ? tit->second : std::string();
            IrValue iv;
            if (JsonToIrValue(it.value(), t, iv)) {
                vals.emplace(it.key(), std::move(iv));
            } else {
                badType.push_back(it.key());
            }
        }
        std::vector<std::string> skipped;
        const std::size_t applied = rt->engine.SetValues(vals, &skipped);
        skipped.insert(skipped.end(), badType.begin(), badType.end());
        if (out_result_json) {
            json res = {{"applied", applied}, {"skipped", skipped}};
            *out_result_json = AllocCString(res.dump());
            if (!*out_result_json) return PLC_ERR_INTERNAL;
        }
        return PLC_OK;
    } catch (const json::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_PARSE;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_write_text_vars_json(
    plc_rt_t rt, const char* vars_text_json, char** out_result_json) {
    if (!rt || !vars_text_json) return PLC_ERR_INVALID_ARG;
    try {
        const json j = json::parse(vars_text_json);
        if (!j.is_object()) return PLC_ERR_PARSE;
        std::map<std::string, std::vector<std::string>> req;
        for (auto it = j.begin(); it != j.end(); ++it) {
            std::vector<std::string> items;
            if (it.value().is_array()) {
                for (const auto& el : it.value()) {
                    if (el.is_string()) items.push_back(el.get<std::string>());
                    else items.push_back(el.dump());
                }
            } else if (it.value().is_string()) {
                items.push_back(it.value().get<std::string>());
            } else {
                items.push_back(it.value().dump());
            }
            req.emplace(it.key(), std::move(items));
        }
        std::vector<std::pair<std::string, std::string>> rejected;
        const std::size_t applied = rt->engine.SetTextValues(req, &rejected);
        if (out_result_json) {
            json rej = json::array();
            for (const auto& [k, why] : rejected) {
                rej.push_back({{"name", k}, {"why", why}});
            }
            json res = {{"applied", applied}, {"rejected", rej}};
            *out_result_json = AllocCString(res.dump());
            if (!*out_result_json) return PLC_ERR_INTERNAL;
        }
        return PLC_OK;
    } catch (const json::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_PARSE;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_force_i64(
    plc_rt_t rt, const char* name, int64_t val) {
    if (!rt || !name) return PLC_ERR_INVALID_ARG;
    try {
        std::vector<std::pair<std::string, std::string>> rej;
        const auto types = rt->engine.VarTypesSnapshot();
        auto it = types.find(name);
        IrValue iv(static_cast<long long>(val));
        if (it != types.end() && (it->second == "REAL" || it->second == "LREAL"))
            iv = IrValue::FromReal(static_cast<double>(val));
        if (rt->engine.ForceValues({{name, iv}}, &rej) == 0) {
            if (!rej.empty()) rt->SetError(rej.front().second);
            return PLC_ERR_NOT_FOUND;
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_force_f64(
    plc_rt_t rt, const char* name, double val) {
    if (!rt || !name || !std::isfinite(val)) return PLC_ERR_INVALID_ARG;
    try {
        std::vector<std::pair<std::string, std::string>> rej;
        if (rt->engine.ForceValues({{name, IrValue::FromReal(val)}}, &rej) == 0) {
            if (!rej.empty()) rt->SetError(rej.front().second);
            return PLC_ERR_TYPE_MISMATCH;
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_force_str(
    plc_rt_t rt, const char* name, const char* val) {
    if (!rt || !name || !val) return PLC_ERR_INVALID_ARG;
    try {
        std::vector<std::pair<std::string, std::string>> rej;
        if (rt->engine.ForceValues({{name, IrValue::FromStr(val)}}, &rej) == 0) {
            if (!rej.empty()) rt->SetError(rej.front().second);
            return PLC_ERR_TYPE_MISMATCH;
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_release_force(
    plc_rt_t rt, const char* name) {
    if (!rt || !name) return PLC_ERR_INVALID_ARG;
    try {
        return rt->engine.ReleaseForce(name) ? PLC_OK : PLC_ERR_NOT_FOUND;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_release_all_forces(
    plc_rt_t rt, size_t* out_released) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        const std::size_t n = rt->engine.ReleaseAllForces();
        if (out_released) *out_released = n;
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_forces_json(
    plc_rt_t rt, char** out_forces_json) {
    if (!rt || !out_forces_json) return PLC_ERR_INVALID_ARG;
    try {
        const auto ft = rt->engine.ForceTable();
        json arr = json::array();
        for (const auto& [k, v] : ft) {
            arr.push_back({{"name", k}, {"value", IrValueToJson(v)}});
        }
        return WriteOutputJson(out_forces_json, arr);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_io_set_input_bit(
    plc_rt_t rt, int32_t slave, int32_t bit_idx, int32_t value) {
    if (!rt || bit_idx < 0) return PLC_ERR_INVALID_ARG;
    try {
        if (!rt->engine.SetVirtualInputBit(slave, static_cast<std::size_t>(bit_idx), value != 0)) {
            return PLC_ERR_NOT_FOUND;
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_io_get_output_bit(
    plc_rt_t rt, int32_t slave, int32_t bit_idx, int32_t* out_value) {
    if (!rt || bit_idx < 0 || !out_value) return PLC_ERR_INVALID_ARG;
    try {
        bool v = false;
        if (!rt->engine.GetVirtualOutputBit(slave, static_cast<std::size_t>(bit_idx), v)) {
            return PLC_ERR_NOT_FOUND;
        }
        *out_value = v ? 1 : 0;
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_io_write_input_bytes(
    plc_rt_t rt, int32_t slave, int32_t start_bit, const uint8_t* data, size_t byte_count) {
    if (!rt || start_bit < 0) return PLC_ERR_INVALID_ARG;
    try {
        return rt->engine.WriteVirtualInputBytes(
                   slave, static_cast<std::size_t>(start_bit), data, byte_count)
                   ? PLC_OK
                   : PLC_ERR_NOT_FOUND;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_io_read_output_bytes(
    plc_rt_t rt, int32_t slave, int32_t start_bit, uint8_t* out_data, size_t byte_count) {
    if (!rt || start_bit < 0) return PLC_ERR_INVALID_ARG;
    try {
        return rt->engine.ReadVirtualOutputBytes(
                   slave, static_cast<std::size_t>(start_bit), out_data, byte_count)
                   ? PLC_OK
                   : PLC_ERR_NOT_FOUND;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_device_server(
    plc_rt_t rt, uint16_t port, uint16_t* out_actual_port) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        if (!rt->deviceServer) rt->deviceServer = std::make_unique<DeviceServer>(rt->engine);
        rt->deviceServer->SetInterop(rt->modbusServer.get(), rt->opcUaServer.get());
        if (!rt->deviceServer->Running()) {
            std::string err;
            if (!rt->deviceServer->Start(port, err)) {
                rt->SetError(err);
                return PLC_ERR_NET;
            }
        }
        if (out_actual_port) *out_actual_port = rt->deviceServer->Port();
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API void PLC_CALL plc_rt_stop_device_server(plc_rt_t rt) {
    if (rt && rt->deviceServer) rt->deviceServer->Stop();
}

PLC_RUNTIME_API uint16_t PLC_CALL plc_rt_device_server_port(plc_rt_t rt) {
    return (rt && rt->deviceServer && rt->deviceServer->Running()) ? rt->deviceServer->Port() : 0;
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_modbus(
    plc_rt_t rt, uint16_t port, uint16_t* out_actual_port) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        if (!rt->modbusServer) rt->modbusServer = std::make_unique<ModbusServer>(rt->engine);
        if (!rt->modbusServer->Running()) {
            std::string err;
            if (!rt->modbusServer->Start(port, err)) {
                rt->SetError(err);
                return PLC_ERR_NET;
            }
        }
        if (rt->deviceServer) rt->deviceServer->SetInterop(rt->modbusServer.get(), rt->opcUaServer.get());
        if (out_actual_port) *out_actual_port = rt->modbusServer->Port();
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API void PLC_CALL plc_rt_stop_modbus(plc_rt_t rt) {
    if (rt && rt->modbusServer) rt->modbusServer->Stop();
}

PLC_RUNTIME_API uint16_t PLC_CALL plc_rt_modbus_port(plc_rt_t rt) {
    return (rt && rt->modbusServer && rt->modbusServer->Running()) ? rt->modbusServer->Port() : 0;
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_start_opcua(
    plc_rt_t rt, uint16_t port, uint16_t* out_actual_port) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        rt->ClearError();
        if (!rt->opcUaServer) rt->opcUaServer = std::make_unique<OpcUaServer>(rt->engine);
        if (!rt->opcUaServer->Running()) {
            std::string err;
            if (!rt->opcUaServer->Start(port, err)) {
                rt->SetError(err);
                return PLC_ERR_NET;
            }
        }
        if (rt->deviceServer) rt->deviceServer->SetInterop(rt->modbusServer.get(), rt->opcUaServer.get());
        if (out_actual_port) *out_actual_port = rt->opcUaServer->Port();
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API void PLC_CALL plc_rt_stop_opcua(plc_rt_t rt) {
    if (rt && rt->opcUaServer) rt->opcUaServer->Stop();
}

PLC_RUNTIME_API uint16_t PLC_CALL plc_rt_opcua_port(plc_rt_t rt) {
    return (rt && rt->opcUaServer && rt->opcUaServer->Running()) ? rt->opcUaServer->Port() : 0;
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_symbols_json(
    plc_rt_t rt, char** out_symbols_json) {
    if (!rt || !out_symbols_json) return PLC_ERR_INVALID_ARG;
    try {
        const auto allTypes = rt->engine.VarTypesSnapshot();
        const auto expTypes = rt->engine.ExportVarTypes();
        json arr = json::array();
        for (const auto& [name, type] : allTypes) {
            arr.push_back({
                {"name", name},
                {"type", type},
                {"exported", expTypes.find(name) != expTypes.end()}
            });
        }
        return WriteOutputJson(out_symbols_json, arr);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_task_stats_json(
    plc_rt_t rt, char** out_stats_json) {
    if (!rt || !out_stats_json) return PLC_ERR_INVALID_ARG;
    try {
        const auto stats = rt->engine.TaskStatsSnapshot();
        json arr = json::array();
        for (const auto& s : stats) {
            arr.push_back({
                {"name", s.name},
                {"type", s.type},
                {"state", s.state},
                {"intervalUs", s.intervalUs},
                {"priority", s.priority},
                {"watchdogUs", s.watchdogUs},
                {"watchdogEnable", s.watchdogEnable},
                {"watchdogSensitivity", s.watchdogSensitivity},
                {"lastUs", s.lastUs},
                {"minUs", s.minUs},
                {"maxUs", s.maxUs},
                {"lastIntervalUs", s.lastIntervalUs},
                {"avgIntervalUs", s.avgIntervalUs},
                {"maxJitterUs", s.maxJitterUs},
                {"activations", s.activations},
                {"overruns", s.overruns},
                {"segs", s.segs}
            });
        }
        const json body = {
            {"scheduled", rt->engine.TaskScheduled()},
            {"basePeriodUs", rt->engine.BasePeriodUs()},
            {"tasks", std::move(arr)}
        };
        return WriteOutputJson(out_stats_json, body);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_memory_json(
    plc_rt_t rt, char** out_memory_json) {
    if (!rt || !out_memory_json) return PLC_ERR_INVALID_ARG;
    try {
        return WriteOutputJson(out_memory_json, rt->engine.MemoryReport().ToJson());
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_alarms_json(
    plc_rt_t rt, size_t max_events, const char* lang, char** out_alarms_json) {
    if (!rt || !out_alarms_json) return PLC_ERR_INVALID_ARG;
    try {
        const std::size_t cap = rt->engine.Alarms().Capacity();
        const std::size_t lim = (max_events == 0 || max_events > cap) ? cap : max_events;
        const auto snap = rt->engine.Alarms().Snapshot(lim, lang ? std::string(lang) : std::string());
        json alarms = json::array();
        const std::size_t rows = std::min(snap.defs.size(), snap.states.size());
        for (std::size_t i = 0; i < rows; ++i) {
            const auto& d = snap.defs[i];
            const auto& st = snap.states[i];
            alarms.push_back({
                {"name", d.name},
                {"message", d.message.empty() ? d.name : d.message},
                {"var", d.var},
                {"kind", AlarmKindName(d.kind)},
                {"class", st.cls.name},
                {"priority", st.cls.priority},
                {"group", st.group},
                {"enabled", d.enabled},
                {"active", st.active},
                {"pending", st.pending},
                {"acked", !st.unacked},
                {"readable", st.readable},
                {"value", st.readable ? json(st.value) : json(nullptr)},
                {"activeSinceMs", st.activeSinceMs},
                {"clearedSinceMs", st.clearedSinceMs},
                {"ackedSinceMs", st.ackedSinceMs},
                {"raises", st.raises}
            });
        }
        json events = json::array();
        for (const auto& e : snap.events) {
            events.push_back({
                {"seq", e.seq},
                {"uptimeMs", e.uptimeMs},
                {"wallClock", e.wallClock},
                {"name", e.name},
                {"message", e.message},
                {"class", e.className},
                {"event", e.event},
                {"value", e.value}
            });
        }
        const json body = {
            {"configured", snap.defs.size()},
            {"active", snap.active},
            {"unacked", snap.unacked},
            {"alarms", std::move(alarms)},
            {"events", std::move(events)}
        };
        return WriteOutputJson(out_alarms_json, body);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_ack_alarms_json(
    plc_rt_t rt, const char* req_json, char** out_resp_json) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        bool all = true;
        std::vector<std::string> names;
        std::string user;
        std::string comment;
        if (req_json && req_json[0] != '\0') {
            const json r = json::parse(req_json);
            all = r.value("all", false);
            if (r.contains("names") && r["names"].is_array()) {
                for (const auto& x : r["names"]) {
                    if (x.is_string()) names.push_back(x.get<std::string>());
                }
            }
            user = r.value("user", std::string());
            comment = r.value("comment", std::string());
        }
        std::vector<std::string> unknown;
        std::vector<std::string> denied;
        const int acked = rt->engine.AcknowledgeAlarms(
            names, all, &unknown, AlarmEngine::AckFilter(), &denied, user, comment);
        if (out_resp_json) {
            const json res = {{"acked", acked}, {"unknown", unknown}, {"denied", denied}};
            *out_resp_json = AllocCString(res.dump());
            if (!*out_resp_json) return PLC_ERR_INTERNAL;
        }
        return PLC_OK;
    } catch (const json::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_PARSE;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_raise_alarm_event(
    plc_rt_t rt, const char* alarm_name) {
    if (!rt || !alarm_name) return PLC_ERR_INVALID_ARG;
    try {
        return rt->engine.RaiseAlarmEvent(alarm_name) ? PLC_OK : PLC_ERR_NOT_FOUND;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_configure_trace_json(
    plc_rt_t rt, const char* name, const char* config_json) {
    if (!rt || !config_json) return PLC_ERR_INVALID_ARG;
    try {
        const json j = json::parse(config_json);
        if (!j.is_object()) return PLC_ERR_PARSE;
        TraceConfig cfg;
        cfg.task = j.value("task", std::string());
        if (j.contains("vars") && j["vars"].is_array()) {
            for (const auto& v : j["vars"]) {
                if (v.is_string()) cfg.vars.push_back(v.get<std::string>());
            }
        }
        cfg.decimation = j.value("decimation", 1);
        cfg.capacity = j.value("capacity", static_cast<std::size_t>(1024));
        cfg.triggerVar = j.value("triggerVar", std::string());
        cfg.triggerExpr = j.value("triggerExpr", std::string());
        cfg.preTrigger = j.value("preTrigger", 0);
        cfg.postTrigger = j.value("postTrigger", 0);
        cfg.repeatTrigger = j.value("repeatTrigger", false);
        cfg.triggerLevel = j.value("triggerLevel", 0.0);
        cfg.triggerTolerance = j.value("triggerTolerance", 0.0);
        cfg.triggerHysteresis = j.value("triggerHysteresis", 0.0);
        if (j.contains("triggerEdge") && j["triggerEdge"].is_string()) {
            if (!TraceEdgeFromString(j["triggerEdge"].get<std::string>(), cfg.triggerEdge)) {
                rt->SetError("invalid triggerEdge");
                return PLC_ERR_INVALID_ARG;
            }
        }
        const std::string tName = (name && name[0] != '\0') ? std::string(name) : std::string("Trace");
        rt->engine.ConfigureTrace(tName, cfg);
        return PLC_OK;
    } catch (const json::exception& ex) {
        rt->SetError(ex.what());
        return PLC_ERR_PARSE;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_trace_control(
    plc_rt_t rt, const char* name, const char* action) {
    if (!rt || !action) return PLC_ERR_INVALID_ARG;
    try {
        const std::string tName = name ? std::string(name) : std::string();
        const std::string act(action);
        if (act == "start") rt->engine.SetTraceArmed(tName, true);
        else if (act == "stop") rt->engine.SetTraceArmed(tName, false);
        else if (act == "clear") rt->engine.ClearTrace(tName);
        else if (act == "remove") {
            if (tName.empty()) return PLC_ERR_INVALID_ARG;
            return rt->engine.RemoveTrace(tName) ? PLC_OK : PLC_ERR_NOT_FOUND;
        } else {
            return PLC_ERR_INVALID_ARG;
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_trace_json(
    plc_rt_t rt, const char* name, size_t max_points, char** out_trace_json) {
    if (!rt || !out_trace_json) return PLC_ERR_INVALID_ARG;
    try {
        const std::string tName = name ? std::string(name) : std::string();
        const auto snap = rt->engine.TraceState(tName, max_points);
        json pts = json::array();
        for (const auto& p : snap.points) {
            json vals = json::array();
            for (double v : p.values) {
                if (std::isnan(v)) vals.push_back(nullptr);
                else vals.push_back(v);
            }
            pts.push_back({{"cycle", p.cycle}, {"uptimeUs", p.uptimeUs}, {"values", std::move(vals)}});
        }
        const json body = {
            {"name", snap.name},
            {"names", rt->engine.TraceNames()},
            {"exists", snap.exists},
            {"armed", snap.armed},
            {"triggered", snap.triggered},
            {"triggerCycle", snap.triggerCycle},
            {"triggerCount", snap.triggerCount},
            {"count", snap.total},
            {"config", TraceConfigToJsonObj(snap.config)},
            {"points", std::move(pts)}
        };
        return WriteOutputJson(out_trace_json, body);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_trace_csv(
    plc_rt_t rt, const char* name, char** out_csv) {
    if (!rt || !out_csv) return PLC_ERR_INVALID_ARG;
    try {
        const std::string csv = rt->engine.TraceCsv(name ? std::string(name) : std::string());
        *out_csv = AllocCString(csv);
        return *out_csv ? PLC_OK : PLC_ERR_INTERNAL;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_logs_json(
    plc_rt_t rt, size_t max_entries, uint32_t level_mask, int32_t category,
    const char* source, uint64_t before_seq, char** out_logs_json) {
    if (!rt || !out_logs_json) return PLC_ERR_INVALID_ARG;
    try {
        const std::size_t maxN = (max_entries == 0) ? 200 : max_entries;
        const unsigned lmask = (level_mask == 0) ? kLogAllLevels : level_mask;
        const std::string src = source ? std::string(source) : std::string();
        const auto entries = rt->engine.RecentLogEntries(maxN, lmask, category, src, before_seq);
        const auto seqRange = rt->engine.LogSeqRange();
        json arr = json::array();
        for (const auto& e : entries) {
            arr.push_back({
                {"seq", e.seq},
                {"uptimeMs", e.uptimeMs},
                {"wallClock", e.wallClock},
                {"level", e.level},
                {"category", e.category},
                {"source", e.source},
                {"text", e.text}
            });
        }
        const json body = {
            {"count", arr.size()},
            {"firstSeq", seqRange.first},
            {"lastSeq", seqRange.second},
            {"entries", std::move(arr)}
        };
        return WriteOutputJson(out_logs_json, body);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_get_diags_json(
    plc_rt_t rt, size_t max_entries, uint32_t severity_mask, int32_t category,
    int32_t unacked_only, char** out_diags_json) {
    if (!rt || !out_diags_json) return PLC_ERR_INVALID_ARG;
    try {
        const unsigned smask = (severity_mask == 0) ? kDiagAllLevels : severity_mask;
        const auto entries = rt->engine.Diagnostics(max_entries, smask, category, unacked_only != 0);
        json arr = json::array();
        for (const auto& d : entries) {
            arr.push_back({
                {"seq", d.seq},
                {"uptimeMs", d.uptimeMs},
                {"wallClock", d.wallClock},
                {"code", d.code},
                {"severity", d.severity},
                {"category", d.category},
                {"text", d.text},
                {"source", d.source},
                {"line", d.line},
                {"col", d.col},
                {"count", d.count},
                {"acknowledged", d.acknowledged}
            });
        }
        const json body = {
            {"count", arr.size()},
            {"unackedErrors", rt->engine.UnackedErrorCount()},
            {"entries", std::move(arr)}
        };
        return WriteOutputJson(out_diags_json, body);
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_ack_diags(plc_rt_t rt, size_t* out_acked) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        const std::size_t n = rt->engine.AckDiagnostics();
        if (out_acked) *out_acked = n;
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_clear_diags(plc_rt_t rt, size_t* out_cleared) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        const std::size_t n = rt->engine.ClearDiagnostics();
        if (out_cleared) *out_cleared = n;
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_set_log_callback(
    plc_rt_t rt, plc_log_cb cb, void* user_data) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        {
            std::lock_guard<std::mutex> lk(rt->cbMtx);
            rt->logCb = cb;
            rt->logUserData = user_data;
        }
        if (cb) {
            rt->engine.SetLogObserver([rt](const LogEntry& e) {
                json j = {
                    {"seq", e.seq},
                    {"uptimeMs", e.uptimeMs},
                    {"wallClock", e.wallClock},
                    {"level", e.level},
                    {"category", e.category},
                    {"source", e.source},
                    {"text", e.text}
                };
                plc_rt_s::CbEvent ev;
                ev.kind = plc_rt_s::CbEvent::Log;
                ev.jsonPayload = j.dump();
                rt->EnqueueEvent(std::move(ev));
            });
        } else {
            rt->engine.SetLogObserver(nullptr);
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_set_diag_callback(
    plc_rt_t rt, plc_diag_cb cb, void* user_data) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        {
            std::lock_guard<std::mutex> lk(rt->cbMtx);
            rt->diagCb = cb;
            rt->diagUserData = user_data;
        }
        if (cb) {
            rt->engine.SetDiagObserver([rt](const DiagEntry& d) {
                json j = {
                    {"seq", d.seq},
                    {"uptimeMs", d.uptimeMs},
                    {"wallClock", d.wallClock},
                    {"code", d.code},
                    {"severity", d.severity},
                    {"category", d.category},
                    {"text", d.text},
                    {"source", d.source},
                    {"line", d.line},
                    {"col", d.col},
                    {"count", d.count},
                    {"acknowledged", d.acknowledged}
                };
                plc_rt_s::CbEvent ev;
                ev.kind = plc_rt_s::CbEvent::Diag;
                ev.jsonPayload = j.dump();
                rt->EnqueueEvent(std::move(ev));
            });
        } else {
            rt->engine.SetDiagObserver(nullptr);
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

PLC_RUNTIME_API plc_status_t PLC_CALL plc_rt_set_state_callback(
    plc_rt_t rt, plc_state_cb cb, void* user_data) {
    if (!rt) return PLC_ERR_INVALID_ARG;
    try {
        {
            std::lock_guard<std::mutex> lk(rt->cbMtx);
            rt->stateCb = cb;
            rt->stateUserData = user_data;
        }
        if (cb) {
            rt->engine.SetStateObserver([rt](RunState oldS, RunState newS) {
                plc_rt_s::CbEvent ev;
                ev.kind = plc_rt_s::CbEvent::State;
                ev.oldState = static_cast<int32_t>(ToCRunState(oldS));
                ev.newState = static_cast<int32_t>(ToCRunState(newS));
                rt->EnqueueEvent(std::move(ev));
            });
        } else {
            rt->engine.SetStateObserver(nullptr);
        }
        return PLC_OK;
    } catch (...) {
        return PLC_ERR_INTERNAL;
    }
}

}  // extern "C"
