#define PLC_UI_C_EXPORTS
#include "plc_ui_c.h"

#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

#include <nlohmann/json.hpp>

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {

char* AllocCString(const std::string& s) {
    char* p = static_cast<char*>(std::malloc(s.size() + 1));
    if (!p) return nullptr;
    std::memcpy(p, s.data(), s.size());
    p[s.size()] = '\0';
    return p;
}

bool WriteExact(HANDLE h, const void* data, DWORD len) {
    const char* p = static_cast<const char*>(data);
    DWORD sent = 0;
    while (sent < len) {
        DWORD w = 0;
        if (!::WriteFile(h, p + sent, len - sent, &w, nullptr) || w == 0) return false;
        sent += w;
    }
    return true;
}

bool ReadExact(HANDLE h, void* data, DWORD len) {
    char* p = static_cast<char*>(data);
    DWORD got = 0;
    while (got < len) {
        DWORD r = 0;
        if (!::ReadFile(h, p + got, len - got, &r, nullptr) || r == 0) return false;
        got += r;
    }
    return true;
}

bool WritePacket(HANDLE h, const std::string& payload) {
    const std::uint32_t len = static_cast<std::uint32_t>(payload.size());
    if (!WriteExact(h, &len, sizeof(len))) return false;
    if (len == 0) return true;
    return WriteExact(h, payload.data(), len);
}

bool ReadPacket(HANDLE h, std::string& out) {
    std::uint32_t len = 0;
    if (!ReadExact(h, &len, sizeof(len))) return false;
    if (len > 32u * 1024u * 1024u) return false;
    out.resize(len);
    if (len == 0) return true;
    return ReadExact(h, &out[0], len);
}

std::wstring Utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int n = ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    if (n <= 0) return {};
    std::wstring w(static_cast<size_t>(n), L'\0');
    ::MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::wstring LocateHostExe(const char* overridePath) {
    std::error_code ec;
    if (overridePath && overridePath[0] != '\0') {
        const fs::path p = fs::path(Utf8ToWide(overridePath));
        if (fs::exists(p, ec)) return p.wstring();
    }
    wchar_t modBuf[MAX_PATH] = {};
    HMODULE hm = nullptr;
    if (::GetModuleHandleExW(
            GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
            reinterpret_cast<LPCWSTR>(&LocateHostExe), &hm)) {
        const DWORD len = ::GetModuleFileNameW(hm, modBuf, MAX_PATH);
        if (len > 0 && len < MAX_PATH) {
            const fs::path modDir = fs::path(std::wstring(modBuf, len)).parent_path();
            const fs::path candidates[] = {
                modDir / L"ladderEditorHost.exe",
                modDir.parent_path() / L"ui_host" / L"Debug" / L"ladderEditorHost.exe",
                modDir.parent_path() / L"ui_host" / L"Release" / L"ladderEditorHost.exe",
                modDir.parent_path() / L"bin" / L"ladderEditorHost.exe",
            };
            for (const auto& c : candidates) {
                if (fs::exists(c, ec)) return c.wstring();
            }
        }
    }
    return L"ladderEditorHost.exe";
}

class HostProcessClient {
public:
    static HostProcessClient& Instance() {
        static HostProcessClient inst;
        return inst;
    }

    bool Acquire(const char* overrideExe, std::string& err) {
        std::lock_guard<std::mutex> lk(mtx_);
        if (started_ && procHandle_ != nullptr) {
            DWORD code = STILL_ACTIVE;
            if (::GetExitCodeProcess(procHandle_, &code) && code == STILL_ACTIVE) {
                ++refCount_;
                return true;
            }
            CleanupLocked();
        }
        if (!StartLocked(overrideExe, err)) {
            return false;
        }
        ++refCount_;
        return true;
    }

    void Release() {
        bool doShutdown = false;
        {
            std::lock_guard<std::mutex> lk(mtx_);
            if (refCount_ > 0) --refCount_;
            if (refCount_ == 0 && started_) {
                doShutdown = true;
            }
        }
        if (doShutdown) {
            json dummy;
            std::string err;
            Rpc("shutdown", json::object(), dummy, err);
            std::lock_guard<std::mutex> lk(mtx_);
            if (refCount_ == 0) {
                CleanupLocked();
            }
        }
    }

    bool Rpc(const std::string& cmd, const json& params, json& outResp, std::string& err) {
        std::lock_guard<std::mutex> lk(rpcMtx_);
        if (hCmdPipe_ == INVALID_HANDLE_VALUE) {
            err = "UI host pipe is not connected";
            return false;
        }
        const int id = nextReqId_++;
        json req = {
            {"id", id},
            {"cmd", cmd},
            {"params", params}
        };
        const std::string reqBytes = req.dump();

        HANDLE doneEv = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!doneEv) {
            err = "CreateEventW failed";
            return false;
        }

        bool ioOk = false;
        std::string ioErr;
        std::string respStr;
        std::thread ioWorker([&]() {
            if (!WritePacket(hCmdPipe_, reqBytes)) {
                ioErr = "failed to write command to UI host";
            } else if (!ReadPacket(hCmdPipe_, respStr)) {
                ioErr = "failed to read response from UI host";
            } else {
                ioOk = true;
            }
            ::SetEvent(doneEv);
        });

        // Pump incoming cross-process SendMessage calls while waiting so SetParent/MoveWindow
        // inside ladderEditorHost.exe never deadlock against a host UI thread.
        for (;;) {
            const DWORD wr = ::MsgWaitForMultipleObjects(1, &doneEv, FALSE, 20000, QS_SENDMESSAGE);
            if (wr == WAIT_OBJECT_0) {
                break;
            }
            if (wr == WAIT_OBJECT_0 + 1) {
                MSG msg;
                ::PeekMessageW(&msg, nullptr, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
                continue;
            }
            // Timeout or error: keep pumping briefly until worker finishes or pipe breaks
            if (wr == WAIT_TIMEOUT) {
                ::CancelSynchronousIo(ioWorker.native_handle());
                ioErr = "timed out waiting for UI host RPC";
                break;
            }
            break;
        }

        if (ioWorker.joinable()) ioWorker.join();
        ::CloseHandle(doneEv);

        if (!ioOk) {
            err = ioErr.empty() ? "UI host RPC failed" : ioErr;
            return false;
        }
        try {
            outResp = json::parse(respStr);
        } catch (const std::exception& ex) {
            err = std::string("invalid JSON from UI host: ") + ex.what();
            return false;
        }
        if (!outResp.value("ok", false)) {
            err = outResp.value("error", std::string("UI host command failed"));
            return false;
        }
        return true;
    }

    void RegisterCallback(int winId, plc_ui_event_cb cb, void* ud) {
        std::lock_guard<std::mutex> lk(cbMtx_);
        if (cb) callbacks_[winId] = {cb, ud};
        else callbacks_.erase(winId);
    }

private:
    HostProcessClient() = default;
    ~HostProcessClient() {
        std::lock_guard<std::mutex> lk(mtx_);
        CleanupLocked();
    }

    bool StartLocked(const char* overrideExe, std::string& err) {
        const std::wstring exe = LocateHostExe(overrideExe);
        const DWORD pid = ::GetCurrentProcessId();
        const unsigned seq = ++pipeSeq_;
        const std::wstring cmdPipe =
            L"\\\\.\\pipe\\ladder_ui_cmd_" + std::to_wstring(pid) + L"_" + std::to_wstring(seq);
        const std::wstring evtPipe =
            L"\\\\.\\pipe\\ladder_ui_evt_" + std::to_wstring(pid) + L"_" + std::to_wstring(seq);

        if (!jobHandle_) {
            jobHandle_ = ::CreateJobObjectW(nullptr, nullptr);
            if (jobHandle_) {
                JOBOBJECT_EXTENDED_LIMIT_INFORMATION info{};
                info.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
                ::SetInformationJobObject(jobHandle_, JobObjectExtendedLimitInformation,
                                          &info, sizeof(info));
            }
        }

        std::wstring cmdLine = L"\"" + exe + L"\" --cmd-pipe \"" + cmdPipe +
                               L"\" --evt-pipe \"" + evtPipe + L"\"";
        STARTUPINFOW si{};
        si.cb = sizeof(si);
        PROCESS_INFORMATION pi{};
        const std::wstring workDir = fs::path(exe).parent_path().wstring();
        const BOOL ok = ::CreateProcessW(
            exe.c_str(),
            &cmdLine[0],
            nullptr,
            nullptr,
            FALSE,
            CREATE_NO_WINDOW,
            nullptr,
            workDir.empty() ? nullptr : workDir.c_str(),
            &si,
            &pi);
        if (!ok) {
            err = "failed to launch ladderEditorHost.exe (win32 err=" +
                  std::to_string(::GetLastError()) + ")";
            return false;
        }
        ::CloseHandle(pi.hThread);
        procHandle_ = pi.hProcess;
        if (jobHandle_) ::AssignProcessToJobObject(jobHandle_, procHandle_);

        const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(15);
        while (std::chrono::steady_clock::now() < deadline) {
            DWORD exitCode = STILL_ACTIVE;
            if (::GetExitCodeProcess(procHandle_, &exitCode) && exitCode != STILL_ACTIVE) {
                err = "ladderEditorHost.exe exited prematurely (code=" + std::to_string(exitCode) + ")";
                CleanupLocked();
                return false;
            }
            if (hCmdPipe_ == INVALID_HANDLE_VALUE) {
                HANDLE h = ::CreateFileW(cmdPipe.c_str(), GENERIC_READ | GENERIC_WRITE,
                                         0, nullptr, OPEN_EXISTING, 0, nullptr);
                if (h != INVALID_HANDLE_VALUE) hCmdPipe_ = h;
            }
            if (hCmdPipe_ != INVALID_HANDLE_VALUE && hEvtPipe_ == INVALID_HANDLE_VALUE) {
                HANDLE h = ::CreateFileW(evtPipe.c_str(), GENERIC_READ,
                                         0, nullptr, OPEN_EXISTING, 0, nullptr);
                if (h != INVALID_HANDLE_VALUE) hEvtPipe_ = h;
            }
            if (hCmdPipe_ != INVALID_HANDLE_VALUE && hEvtPipe_ != INVALID_HANDLE_VALUE) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(15));
        }

        if (hCmdPipe_ == INVALID_HANDLE_VALUE || hEvtPipe_ == INVALID_HANDLE_VALUE) {
            err = "timed out waiting for ladderEditorHost.exe named pipes";
            CleanupLocked();
            return false;
        }

        evtStop_.store(false, std::memory_order_release);
        evtThread_ = std::thread([this]() { EventLoop(); });
        started_ = true;
        return true;
    }

    void EventLoop() {
        std::string pkt;
        while (!evtStop_.load(std::memory_order_acquire)) {
            if (!ReadPacket(hEvtPipe_, pkt)) break;
            try {
                const json j = json::parse(pkt);
                const int winId = j.value("window_id", 0);
                const std::string ev = j.value("event", std::string());
                const std::string payload = j.contains("payload") ? j["payload"].dump() : "{}";
                plc_ui_event_cb cb = nullptr;
                void* ud = nullptr;
                {
                    std::lock_guard<std::mutex> lk(cbMtx_);
                    auto it = callbacks_.find(winId);
                    if (it != callbacks_.end()) {
                        cb = it->second.first;
                        ud = it->second.second;
                    }
                }
                if (cb) cb(ud, ev.c_str(), payload.c_str());
            } catch (...) {
            }
        }
    }

    void CleanupLocked() {
        evtStop_.store(true, std::memory_order_release);
        if (hEvtPipe_ != INVALID_HANDLE_VALUE) {
            ::CancelIoEx(hEvtPipe_, nullptr);
            ::CloseHandle(hEvtPipe_);
            hEvtPipe_ = INVALID_HANDLE_VALUE;
        }
        if (evtThread_.joinable()) evtThread_.join();
        if (hCmdPipe_ != INVALID_HANDLE_VALUE) {
            ::CloseHandle(hCmdPipe_);
            hCmdPipe_ = INVALID_HANDLE_VALUE;
        }
        if (procHandle_) {
            if (::WaitForSingleObject(procHandle_, 1500) == WAIT_TIMEOUT) {
                ::TerminateProcess(procHandle_, 0);
            }
            ::CloseHandle(procHandle_);
            procHandle_ = nullptr;
        }
        started_ = false;
    }

    std::mutex mtx_;
    std::mutex rpcMtx_;
    HANDLE jobHandle_ = nullptr;
    HANDLE procHandle_ = nullptr;
    HANDLE hCmdPipe_ = INVALID_HANDLE_VALUE;
    HANDLE hEvtPipe_ = INVALID_HANDLE_VALUE;
    std::thread evtThread_;
    std::atomic<bool> evtStop_{false};
    std::atomic<unsigned> pipeSeq_{0};
    int nextReqId_ = 1;
    int refCount_ = 0;
    bool started_ = false;

    std::mutex cbMtx_;
    std::map<int, std::pair<plc_ui_event_cb, void*>> callbacks_;
};

}  // namespace

namespace {

std::mutex g_createErrMtx;
std::string g_createErr;

void SetCreateError(const std::string& s) {
    std::lock_guard<std::mutex> lk(g_createErrMtx);
    g_createErr = s;
}

}  // namespace

struct plc_ui_s {
    int windowId = 0;
    uintptr_t hwnd = 0;
    mutable std::mutex errMtx;
    std::string lastError;

    void SetError(std::string s) {
        std::lock_guard<std::mutex> lk(errMtx);
        lastError = std::move(s);
    }
};

extern "C" {

PLC_UI_API void PLC_CALL plc_ui_options_init(plc_ui_options_t* opts) {
    if (!opts) return;
    std::memset(opts, 0, sizeof(*opts));
    opts->struct_size = static_cast<uint32_t>(sizeof(plc_ui_options_t));
    opts->host_mode = PLC_UI_HOST_STANDALONE;
    opts->view_mode = PLC_UI_VIEW_FULL_IDE;
    opts->width = 1280;
    opts->height = 800;
}

PLC_UI_API plc_ui_t PLC_CALL plc_ui_create(const plc_ui_options_t* opts) {
    try {
        std::string err;
        const char* overrideExe =
            (opts && opts->struct_size >= offsetof(plc_ui_options_t, host_exe_path) + sizeof(const char*))
                ? opts->host_exe_path
                : nullptr;
        if (!HostProcessClient::Instance().Acquire(overrideExe, err)) {
            SetCreateError(err);
            return nullptr;
        }

        json params = {
            {"host_mode", opts ? opts->host_mode : 0},
            {"parent_hwnd", opts ? static_cast<double>(opts->parent_or_owner_hwnd) : 0.0},
            {"view_mode", opts ? opts->view_mode : 0},
            {"ui_flags", opts ? opts->ui_flags : 0u},
            {"target_pou", (opts && opts->target_pou) ? opts->target_pou : ""},
            {"theme", (opts && opts->theme) ? opts->theme : "dark"},
            {"language", (opts && opts->language) ? opts->language : ""},
            {"x", opts ? opts->x : 0},
            {"y", opts ? opts->y : 0},
            {"width", (opts && opts->width > 0) ? opts->width : 1280},
            {"height", (opts && opts->height > 0) ? opts->height : 800}
        };

        json resp;
        if (!HostProcessClient::Instance().Rpc("create", params, resp, err)) {
            SetCreateError(err);
            HostProcessClient::Instance().Release();
            return nullptr;
        }

        auto* ui = new plc_ui_s();
        ui->windowId = resp.value("window_id", 0);
        ui->hwnd = static_cast<uintptr_t>(resp.value("hwnd", 0.0));
        return ui;
    } catch (const std::exception& ex) {
        SetCreateError(ex.what());
        return nullptr;
    } catch (...) {
        SetCreateError("unknown exception in plc_ui_create");
        return nullptr;
    }
}

PLC_UI_API void PLC_CALL plc_ui_destroy(plc_ui_t ui) {
    if (!ui) return;
    try {
        HostProcessClient::Instance().RegisterCallback(ui->windowId, nullptr, nullptr);
        json resp;
        std::string err;
        HostProcessClient::Instance().Rpc("destroy", json{{"window_id", ui->windowId}}, resp, err);
        HostProcessClient::Instance().Release();
    } catch (...) {
    }
    delete ui;
}

PLC_UI_API const char* PLC_CALL plc_ui_last_error(plc_ui_t ui) {
    if (!ui) return "invalid UI handle";
    std::lock_guard<std::mutex> lk(ui->errMtx);
    return ui->lastError.c_str();
}

PLC_UI_API const char* PLC_CALL plc_ui_last_create_error(void) {
    std::lock_guard<std::mutex> lk(g_createErrMtx);
    return g_createErr.c_str();
}

PLC_UI_API void PLC_CALL plc_ui_free_string(char* p) {
    std::free(p);
}

PLC_UI_API uintptr_t PLC_CALL plc_ui_get_hwnd(plc_ui_t ui) {
    return ui ? ui->hwnd : 0;
}

namespace {

plc_status_t SimpleUiRpc(plc_ui_t ui, const char* cmd, json params, json* outResp = nullptr) {
    if (!ui) return PLC_ERR_INVALID_ARG;
    params["window_id"] = ui->windowId;
    json resp;
    std::string err;
    if (!HostProcessClient::Instance().Rpc(cmd, params, resp, err)) {
        ui->SetError(err);
        return PLC_ERR_INTERNAL;
    }
    ui->SetError(std::string());
    if (outResp) *outResp = std::move(resp);
    return PLC_OK;
}

}  // namespace

PLC_UI_API plc_status_t PLC_CALL plc_ui_show(plc_ui_t ui, int32_t visible) {
    return SimpleUiRpc(ui, "show", json{{"visible", visible != 0}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_set_bounds(
    plc_ui_t ui, int32_t x, int32_t y, int32_t width, int32_t height) {
    return SimpleUiRpc(ui, "set_bounds", json{{"x", x}, {"y", y}, {"width", width}, {"height", height}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_set_view_mode(
    plc_ui_t ui, int32_t view_mode, const char* target_pou) {
    return SimpleUiRpc(ui, "set_view_mode",
                       json{{"view_mode", view_mode}, {"target_pou", target_pou ? target_pou : ""}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_set_flags(plc_ui_t ui, uint32_t ui_flags) {
    return SimpleUiRpc(ui, "set_flags", json{{"ui_flags", ui_flags}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_set_theme(plc_ui_t ui, const char* theme) {
    return SimpleUiRpc(ui, "set_theme", json{{"theme", theme ? theme : "dark"}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_open_project_file(
    plc_ui_t ui, const char* ldproj_path) {
    if (!ldproj_path) return PLC_ERR_INVALID_ARG;
    return SimpleUiRpc(ui, "open_project_file", json{{"path", ldproj_path}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_open_project_json(
    plc_ui_t ui, const char* project_json) {
    if (!project_json) return PLC_ERR_INVALID_ARG;
    return SimpleUiRpc(ui, "open_project_json", json{{"json", project_json}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_save_project_file(
    plc_ui_t ui, const char* ldproj_path) {
    if (!ldproj_path) return PLC_ERR_INVALID_ARG;
    return SimpleUiRpc(ui, "save_project_file", json{{"path", ldproj_path}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_get_project_json(
    plc_ui_t ui, char** out_project_json) {
    if (!out_project_json) return PLC_ERR_INVALID_ARG;
    json resp;
    const plc_status_t st = SimpleUiRpc(ui, "get_project_json", json::object(), &resp);
    if (st != PLC_OK) return st;
    *out_project_json = AllocCString(resp.value("json", std::string()));
    return *out_project_json ? PLC_OK : PLC_ERR_INTERNAL;
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_open_pou(plc_ui_t ui, const char* pou_name) {
    if (!pou_name) return PLC_ERR_INVALID_ARG;
    return SimpleUiRpc(ui, "open_pou", json{{"pou", pou_name}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_compile_check(
    plc_ui_t ui, char** out_diags_json) {
    if (!out_diags_json) return PLC_ERR_INVALID_ARG;
    json resp;
    const plc_status_t st = SimpleUiRpc(ui, "compile_check", json::object(), &resp);
    if (st != PLC_OK) return st;
    const json res = resp.value("result", json::object());
    *out_diags_json = AllocCString(res.dump());
    return *out_diags_json ? PLC_OK : PLC_ERR_INTERNAL;
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_connect_device(
    plc_ui_t ui, const char* host, uint16_t la1_port) {
    if (!host || la1_port == 0) return PLC_ERR_INVALID_ARG;
    return SimpleUiRpc(ui, "connect_device", json{{"host", host}, {"port", la1_port}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_disconnect_device(plc_ui_t ui) {
    return SimpleUiRpc(ui, "disconnect_device", json::object());
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_download_to_device(
    plc_ui_t ui, int32_t online_change) {
    return SimpleUiRpc(ui, "download_to_device", json{{"online_change", online_change != 0}});
}

PLC_UI_API plc_status_t PLC_CALL plc_ui_set_event_callback(
    plc_ui_t ui, plc_ui_event_cb cb, void* user_data) {
    if (!ui) return PLC_ERR_INVALID_ARG;
    HostProcessClient::Instance().RegisterCallback(ui->windowId, cb, user_data);
    return PLC_OK;
}

}  // extern "C"
