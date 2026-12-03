#pragma once

#include "plc_client_c.h"
#include "plc_runtime_c.h"
#include "plc_ui_c.h"

#include <string>
#include <vector>

namespace ladderapp::sdk {

inline std::string TakeRtString(char* p) {
    if (!p) return {};
    std::string s(p);
    plc_rt_free_string(p);
    return s;
}

inline std::string TakeCliString(char* p) {
    if (!p) return {};
    std::string s(p);
    plc_cli_free_string(p);
    return s;
}

inline std::string TakeUiString(char* p) {
    if (!p) return {};
    std::string s(p);
    plc_ui_free_string(p);
    return s;
}

class PlcRuntime {
public:
    PlcRuntime() = default;
    explicit PlcRuntime(const plc_rt_options_t& opts) : handle_(plc_rt_create(&opts)) {}
    ~PlcRuntime() { Reset(); }

    PlcRuntime(const PlcRuntime&) = delete;
    PlcRuntime& operator=(const PlcRuntime&) = delete;
    PlcRuntime(PlcRuntime&& other) noexcept : handle_(other.handle_) { other.handle_ = nullptr; }
    PlcRuntime& operator=(PlcRuntime&& other) noexcept {
        if (this != &other) {
            Reset();
            handle_ = other.handle_;
            other.handle_ = nullptr;
        }
        return *this;
    }

    bool Create(const plc_rt_options_t& opts) {
        Reset();
        handle_ = plc_rt_create(&opts);
        return handle_ != nullptr;
    }

    void Reset() {
        if (handle_) {
            plc_rt_destroy(handle_);
            handle_ = nullptr;
        }
    }

    plc_rt_t Handle() const { return handle_; }
    explicit operator bool() const { return handle_ != nullptr; }
    std::string LastError() const { return handle_ ? plc_rt_last_error(handle_) : "null handle"; }

    plc_status_t LoadJson(const std::string& json, const char* includeDir = nullptr) {
        return plc_rt_load_json(handle_, json.c_str(), includeDir);
    }
    plc_status_t LoadFile(const std::string& path, const char* includeDir = nullptr) {
        return plc_rt_load_file(handle_, path.c_str(), includeDir);
    }
    plc_status_t StartEtherCat(const std::string& adapter = {}) {
        return plc_rt_start_ethercat(handle_, adapter.c_str());
    }
    plc_status_t StartScan() { return plc_rt_start_scan(handle_); }
    plc_status_t StopScan() { return plc_rt_stop_scan(handle_); }
    plc_status_t StartDeviceServer(uint16_t port, uint16_t* actualPort = nullptr) {
        return plc_rt_start_device_server(handle_, port, actualPort);
    }
    plc_status_t ReadI64(const char* name, int64_t& out) { return plc_rt_read_i64(handle_, name, &out); }
    plc_status_t ReadF64(const char* name, double& out) { return plc_rt_read_f64(handle_, name, &out); }
    plc_status_t WriteI64(const char* name, int64_t v) { return plc_rt_write_i64(handle_, name, v); }
    plc_status_t WriteF64(const char* name, double v) { return plc_rt_write_f64(handle_, name, v); }
    plc_status_t SetInputBit(int32_t slave, int32_t bit, bool v) {
        return plc_rt_io_set_input_bit(handle_, slave, bit, v ? 1 : 0);
    }
    plc_status_t GetOutputBit(int32_t slave, int32_t bit, bool& v) {
        int32_t iv = 0;
        const plc_status_t st = plc_rt_io_get_output_bit(handle_, slave, bit, &iv);
        v = (iv != 0);
        return st;
    }

private:
    plc_rt_t handle_ = nullptr;
};

class PlcClient {
public:
    PlcClient() : handle_(plc_cli_create()) {}
    ~PlcClient() {
        if (handle_) plc_cli_destroy(handle_);
    }
    PlcClient(const PlcClient&) = delete;
    PlcClient& operator=(const PlcClient&) = delete;

    plc_cli_t Handle() const { return handle_; }
    explicit operator bool() const { return handle_ != nullptr; }
    plc_status_t Connect(const std::string& host, uint16_t port, int32_t timeoutMs = 3000) {
        return plc_cli_connect(handle_, host.c_str(), port, timeoutMs);
    }
    void Disconnect() { if (handle_) plc_cli_disconnect(handle_); }
    bool IsConnected() const { return handle_ && plc_cli_is_connected(handle_) != 0; }
    std::string GetStateJson(int32_t timeoutMs = 3000) {
        char* out = nullptr;
        if (plc_cli_get_state(handle_, timeoutMs, &out) != PLC_OK) return {};
        return TakeCliString(out);
    }

private:
    plc_cli_t handle_ = nullptr;
};

class PlcUi {
public:
    PlcUi() = default;
    ~PlcUi() { Reset(); }
    PlcUi(const PlcUi&) = delete;
    PlcUi& operator=(const PlcUi&) = delete;

    bool Create(const plc_ui_options_t& opts) {
        Reset();
        handle_ = plc_ui_create(&opts);
        return handle_ != nullptr;
    }
    void Reset() {
        if (handle_) {
            plc_ui_destroy(handle_);
            handle_ = nullptr;
        }
    }
    plc_ui_t Handle() const { return handle_; }
    uintptr_t Hwnd() const { return handle_ ? plc_ui_get_hwnd(handle_) : 0; }
    plc_status_t SetBounds(int32_t x, int32_t y, int32_t w, int32_t h) {
        return plc_ui_set_bounds(handle_, x, y, w, h);
    }
    plc_status_t OpenProjectJson(const std::string& json) {
        return plc_ui_open_project_json(handle_, json.c_str());
    }
    plc_status_t ConnectDevice(const std::string& host, uint16_t port) {
        return plc_ui_connect_device(handle_, host.c_str(), port);
    }

private:
    plc_ui_t handle_ = nullptr;
};

} // namespace ladderapp::sdk
